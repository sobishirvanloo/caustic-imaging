#include "materials.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTextStream>
#include <QtMath>
#include <cmath>

namespace {
OpticalMaterial makeSellmeier1(const QString &name, const QString &catalog,
                               double nd, double vd,
                               double minUm, double maxUm,
                               double k1, double l1,
                               double k2, double l2,
                               double k3, double l3) {
    OpticalMaterial m;
    m.name = name;
    m.catalog = catalog;
    m.dispersionFormula = 2;
    m.nd = nd;
    m.vd = vd;
    m.minWavelengthUm = minUm;
    m.maxWavelengthUm = maxUm;
    m.coeffs = {k1, l1, k2, l2, k3, l3};
    return m;
}

OpticalMaterial makeAbbe(const QString &name, const QString &catalog,
                         double nd, double vd,
                         double minUm, double maxUm) {
    OpticalMaterial m;
    m.name = name;
    m.catalog = catalog;
    m.dispersionFormula = 0;
    m.nd = nd;
    m.vd = vd;
    m.minWavelengthUm = minUm;
    m.maxWavelengthUm = maxUm;
    return m;
}

double coefAt(const QVector<double> &c, int idx) {
    return (idx >= 0 && idx < c.size()) ? c[idx] : 0.0;
}

bool cauchyFromAbbe(double nd, double vd, double wlUm, double *outN) {
    if (nd <= 1.0 || vd <= 1.0 || wlUm <= 0.0) {
        *outN = nd;
        return nd > 1.0 && std::isfinite(nd);
    }
    // Two-term Cauchy approximation matching n_d (0.58756 um) and
    // n_F - n_C = (n_d - 1) / V_d (0.48613 um and 0.65627 um).
    constexpr double wlD = 0.5875618;
    constexpr double wlF = 0.4861327;
    constexpr double wlC = 0.6562725;
    const double invF2 = 1.0 / (wlF * wlF);
    const double invC2 = 1.0 / (wlC * wlC);
    const double invD2 = 1.0 / (wlD * wlD);
    const double b = ((nd - 1.0) / vd) / (invF2 - invC2);
    const double a = nd - b * invD2;
    const double n = a + b / (wlUm * wlUm);
    if (!std::isfinite(n) || n <= 1.0 || n >= 10.0) return false;
    *outN = n;
    return true;
}
} // namespace

QString OpticalMaterial::displayLabel() const {
    if (catalog.isEmpty()) return name;
    return QStringLiteral("%1 [%2]").arg(name, catalog);
}

bool OpticalMaterial::isWavelengthInRange(double wavelengthNm) const {
    if (minWavelengthUm <= 0.0 || maxWavelengthUm <= 0.0) return true;
    const double wlUm = wavelengthNm * 1e-3;
    return wlUm >= minWavelengthUm - 1e-6 && wlUm <= maxWavelengthUm + 1e-6;
}

bool OpticalMaterial::refractiveIndexAt(double wavelengthNm, double *outN) const {
    if (!outN || wavelengthNm <= 0.0) return false;
    const double l = wavelengthNm * 1e-3; // micrometers
    const double l2 = l * l;
    const auto &c = coeffs;
    double n2 = 0.0;

    switch (dispersionFormula) {
    case 0:
        return cauchyFromAbbe(nd, vd, l, outN);
    case 1: { // Schott
        if (c.size() < 2) return cauchyFromAbbe(nd, vd, l, outN);
        n2 = coefAt(c, 0) + coefAt(c, 1) * l2;
        double inv = 1.0 / l2;
        for (int i = 2; i < c.size() && i < 10; ++i) {
            n2 += coefAt(c, i) * inv;
            inv /= l2;
        }
        break;
    }
    case 2: { // Sellmeier 1
        if (c.size() < 6) return cauchyFromAbbe(nd, vd, l, outN);
        n2 = 1.0
           + coefAt(c, 0) * l2 / (l2 - coefAt(c, 1))
           + coefAt(c, 2) * l2 / (l2 - coefAt(c, 3))
           + coefAt(c, 4) * l2 / (l2 - coefAt(c, 5));
        break;
    }
    case 3: { // Herzberger
        if (c.size() < 6) return cauchyFromAbbe(nd, vd, l, outN);
        const double L = 1.0 / (l2 - 0.028);
        const double n = coefAt(c, 0) + coefAt(c, 1) * L + coefAt(c, 2) * L * L
                       + coefAt(c, 3) * l2 + coefAt(c, 4) * l2 * l2
                       + coefAt(c, 5) * l2 * l2 * l2;
        if (!std::isfinite(n) || n <= 1.0 || n >= 10.0) return false;
        *outN = n;
        return true;
    }
    case 4: { // Sellmeier 2
        if (c.size() < 5) return cauchyFromAbbe(nd, vd, l, outN);
        const double l1sq = coefAt(c, 2);
        const double l2sq = coefAt(c, 4);
        n2 = 1.0 + coefAt(c, 0)
           + coefAt(c, 1) * l2 / (l2 - l1sq * l1sq)
           + coefAt(c, 3) * l2 / (l2 - l2sq * l2sq);
        break;
    }
    case 5: { // Conrady
        if (c.size() < 3) return cauchyFromAbbe(nd, vd, l, outN);
        const double n = coefAt(c, 0) + coefAt(c, 1) / l + coefAt(c, 2) / std::pow(l, 3.5);
        if (!std::isfinite(n) || n <= 1.0 || n >= 10.0) return false;
        *outN = n;
        return true;
    }
    case 6: { // Sellmeier 3
        if (c.size() < 8) return cauchyFromAbbe(nd, vd, l, outN);
        n2 = 1.0
           + coefAt(c, 0) * l2 / (l2 - coefAt(c, 1))
           + coefAt(c, 2) * l2 / (l2 - coefAt(c, 3))
           + coefAt(c, 4) * l2 / (l2 - coefAt(c, 5))
           + coefAt(c, 6) * l2 / (l2 - coefAt(c, 7));
        break;
    }
    case 7: { // Handbook of Optics 1
        if (c.size() < 4) return cauchyFromAbbe(nd, vd, l, outN);
        n2 = coefAt(c, 0) + coefAt(c, 1) / (l2 - coefAt(c, 2)) - coefAt(c, 3) * l2;
        break;
    }
    case 8: { // Handbook of Optics 2
        if (c.size() < 4) return cauchyFromAbbe(nd, vd, l, outN);
        n2 = coefAt(c, 0) + coefAt(c, 1) * l2 / (l2 - coefAt(c, 2)) - coefAt(c, 3) * l2;
        break;
    }
    case 9: { // Sellmeier 4
        if (c.size() < 5) return cauchyFromAbbe(nd, vd, l, outN);
        n2 = coefAt(c, 0)
           + coefAt(c, 1) * l2 / (l2 - coefAt(c, 2))
           + coefAt(c, 3) * l2 / (l2 - coefAt(c, 4));
        break;
    }
    case 10: { // Extended
        if (c.size() < 8) return cauchyFromAbbe(nd, vd, l, outN);
        n2 = coefAt(c, 0) + coefAt(c, 1) * l2
           + coefAt(c, 2) / l2 + coefAt(c, 3) / (l2 * l2)
           + coefAt(c, 4) / std::pow(l2, 3) + coefAt(c, 5) / std::pow(l2, 4)
           + coefAt(c, 6) / std::pow(l2, 5) + coefAt(c, 7) / std::pow(l2, 6);
        break;
    }
    case 12: { // Extended 2
        if (c.size() < 8) return cauchyFromAbbe(nd, vd, l, outN);
        n2 = coefAt(c, 0) + coefAt(c, 1) * l2
           + coefAt(c, 2) / l2 + coefAt(c, 3) / (l2 * l2)
           + coefAt(c, 4) / std::pow(l2, 3) + coefAt(c, 5) / std::pow(l2, 4)
           + coefAt(c, 6) * l2 * l2 + coefAt(c, 7) * l2 * l2 * l2;
        break;
    }
    default:
        return cauchyFromAbbe(nd, vd, l, outN);
    }

    if (!std::isfinite(n2) || n2 <= 1.0) {
        return cauchyFromAbbe(nd, vd, l, outN);
    }
    const double n = std::sqrt(n2);
    if (!std::isfinite(n) || n <= 1.0 || n >= 10.0) return false;
    *outN = n;
    return true;
}

QVector<OpticalMaterial> builtinMaterials() {
    return {
        // Default: 3D-printable clear resin & common plastics
        makeAbbe(QStringLiteral("SLA_CLEAR"), QStringLiteral("3D_PRINT"), 1.5400, 45.0, 0.40, 1.00),
        makeAbbe(QStringLiteral("PMMA"), QStringLiteral("PLASTICS"), 1.4917, 57.4, 0.38, 1.10),
        makeAbbe(QStringLiteral("POLYCARB"), QStringLiteral("PLASTICS"), 1.5855, 29.9, 0.40, 1.10),
        makeAbbe(QStringLiteral("POLYSTYR"), QStringLiteral("PLASTICS"), 1.5916, 30.8, 0.40, 1.10),
        makeAbbe(QStringLiteral("ZEONEX_E48R"), QStringLiteral("PLASTICS"), 1.5311, 56.0, 0.38, 1.10),
        makeAbbe(QStringLiteral("CR-39"), QStringLiteral("PLASTICS"), 1.4980, 59.3, 0.38, 1.10),

        // SCHOTT optical glasses (exact Sellmeier 1 coefficients)
        makeSellmeier1(QStringLiteral("N-BK7"), QStringLiteral("SCHOTT"), 1.51680, 64.17, 0.30, 2.50,
                       1.03961212, 0.00600069867, 0.231792344, 0.0200179144, 1.01046945, 103.560653),
        makeSellmeier1(QStringLiteral("N-FK51A"), QStringLiteral("SCHOTT"), 1.48656, 84.47, 0.32, 2.50,
                       0.971247817, 0.00472301995, 0.216901417, 0.0153575612, 0.904651666, 168.68133),
        makeSellmeier1(QStringLiteral("N-SK16"), QStringLiteral("SCHOTT"), 1.62041, 60.32, 0.32, 2.50,
                       1.34317774, 0.00704687339, 0.241144399, 0.0229005, 0.994317969, 92.7508526),
        makeSellmeier1(QStringLiteral("N-LAK9"), QStringLiteral("SCHOTT"), 1.69100, 54.71, 0.35, 2.50,
                       1.46231905, 0.00724270156, 0.344399589, 0.0243353131, 1.15508372, 85.4686868),
        makeSellmeier1(QStringLiteral("N-BAF10"), QStringLiteral("SCHOTT"), 1.67003, 47.11, 0.35, 2.50,
                       1.5851495, 0.00926681282, 0.143559385, 0.0424489805, 1.08521269, 105.613573),
        makeSellmeier1(QStringLiteral("N-F2"), QStringLiteral("SCHOTT"), 1.62004, 36.37, 0.35, 2.50,
                       1.39757037, 0.00995906143, 0.159201403, 0.0546931752, 1.2686543, 119.248346),
        makeSellmeier1(QStringLiteral("N-SF11"), QStringLiteral("SCHOTT"), 1.78472, 25.68, 0.37, 2.50,
                       1.73759695, 0.013188707, 0.313747346, 0.0623068142, 1.89878101, 155.23629),
        makeSellmeier1(QStringLiteral("N-SF6"), QStringLiteral("SCHOTT"), 1.80518, 25.36, 0.38, 2.50,
                       1.77931763, 0.0133714182, 0.338149866, 0.0617533621, 2.08734474, 174.01759),

        // Fused silica, crystals, and IR materials
        makeSellmeier1(QStringLiteral("FUSED SILICA"), QStringLiteral("MISC"), 1.45846, 67.82, 0.21, 3.71,
                       0.6961663, 0.00467914826, 0.4079426, 0.0135120631, 0.8974794, 97.9340025),
        makeSellmeier1(QStringLiteral("CAF2"), QStringLiteral("MISC"), 1.43385, 95.23, 0.15, 9.00,
                       0.5675888, 0.002526430, 0.4710914, 0.01007833, 3.8484723, 1200.5560),
        makeSellmeier1(QStringLiteral("BAF2"), QStringLiteral("MISC"), 1.47443, 81.6, 0.20, 11.00,
                       0.643356, 0.0033392, 0.506762, 0.0120286, 3.8261, 2147.8),
        makeSellmeier1(QStringLiteral("MGF2"), QStringLiteral("MISC"), 1.3777, 106.2, 0.12, 7.00,
                       0.48755108, 0.001882178, 0.39875031, 0.008951888, 2.3120353, 566.13559),
        makeSellmeier1(QStringLiteral("SAPPHIRE"), QStringLiteral("MISC"), 1.7682, 72.2, 0.20, 5.00,
                       1.4313493, 0.0052799261, 0.65054713, 0.0142382647, 5.3414021, 325.017834),
        makeSellmeier1(QStringLiteral("ZNSE"), QStringLiteral("INFRARED"), 2.40, 0.0, 0.60, 16.00,
                       4.45813734, 0.040328496, 0.467216334, 0.146013895, 2.8956629, 2214.0846),
        makeSellmeier1(QStringLiteral("SI"), QStringLiteral("INFRARED"), 3.42, 0.0, 1.20, 8.00,
                       10.6684293, 0.090912191, 0.0030434748, 1.28766018, 1.54133408, 1218816.0),
        makeSellmeier1(QStringLiteral("GE"), QStringLiteral("INFRARED"), 4.00, 0.0, 2.00, 14.00,
                       9.28156, 0.440804, 6.72880, 0.440804, 0.21307, 3870.1),
    };
}

bool loadZemaxAgfCatalog(const QString &filePath,
                         QVector<OpticalMaterial> *outMaterials,
                         QString *error) {
    if (!outMaterials) return false;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = QStringLiteral("Could not open AGF file: %1").arg(file.errorString());
        return false;
    }

    const QString catalogName = QFileInfo(filePath).completeBaseName().toUpper();
    QVector<OpticalMaterial> parsed;
    OpticalMaterial current;
    bool hasCurrent = false;

    auto flushCurrent = [&]() {
        if (hasCurrent && !current.name.isEmpty()) {
            parsed.push_back(current);
        }
        current = OpticalMaterial{};
        hasCurrent = false;
    };

    const QRegularExpression ws(QStringLiteral("\\s+"));
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('!')) continue;
        const QStringList parts = line.split(ws, Qt::SkipEmptyParts);
        if (parts.isEmpty()) continue;
        const QString tag = parts[0];

        if (tag == QStringLiteral("NM") && parts.size() >= 6) {
            flushCurrent();
            current.name = parts[1];
            current.catalog = catalogName;
            current.dispersionFormula = parts[2].toInt();
            // parts[3] = MIL number
            current.nd = parts[4].toDouble();
            current.vd = parts[5].toDouble();
            hasCurrent = true;
        } else if (tag == QStringLiteral("CD") && hasCurrent) {
            current.coeffs.clear();
            for (int i = 1; i < parts.size(); ++i) {
                bool ok = false;
                const double val = parts[i].toDouble(&ok);
                if (ok) current.coeffs.push_back(val);
            }
        } else if (tag == QStringLiteral("LD") && hasCurrent && parts.size() >= 3) {
            current.minWavelengthUm = parts[1].toDouble();
            current.maxWavelengthUm = parts[2].toDouble();
        }
    }
    flushCurrent();

    if (parsed.isEmpty()) {
        if (error) *error = QStringLiteral("No valid glass entries found in AGF catalog.");
        return false;
    }

    for (const auto &m : parsed) {
        outMaterials->push_back(m);
    }
    return true;
}

bool saveCustomMaterials(const QString &filePath,
                         const QVector<OpticalMaterial> &materials,
                         QString *error) {
    QJsonArray arr;
    for (const auto &m : materials) {
        QJsonObject obj;
        obj[QStringLiteral("name")] = m.name;
        obj[QStringLiteral("catalog")] = m.catalog;
        obj[QStringLiteral("formula")] = m.dispersionFormula;
        obj[QStringLiteral("nd")] = m.nd;
        obj[QStringLiteral("vd")] = m.vd;
        obj[QStringLiteral("minUm")] = m.minWavelengthUm;
        obj[QStringLiteral("maxUm")] = m.maxWavelengthUm;
        QJsonArray coeffs;
        for (double v : m.coeffs) coeffs.append(v);
        obj[QStringLiteral("coeffs")] = coeffs;
        arr.append(obj);
    }
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = QStringLiteral("Could not save custom materials: %1").arg(file.errorString());
        return false;
    }
    file.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
    return true;
}

QVector<OpticalMaterial> loadCustomMaterials(const QString &filePath) {
    QVector<OpticalMaterial> result;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return result;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isArray()) return result;
    for (const auto &val : doc.array()) {
        if (!val.isObject()) continue;
        const QJsonObject obj = val.toObject();
        OpticalMaterial m;
        m.name = obj[QStringLiteral("name")].toString();
        m.catalog = obj[QStringLiteral("catalog")].toString(QStringLiteral("CUSTOM"));
        m.dispersionFormula = obj[QStringLiteral("formula")].toInt(0);
        m.nd = obj[QStringLiteral("nd")].toDouble(1.55);
        m.vd = obj[QStringLiteral("vd")].toDouble(50.0);
        m.minWavelengthUm = obj[QStringLiteral("minUm")].toDouble(0.0);
        m.maxWavelengthUm = obj[QStringLiteral("maxUm")].toDouble(0.0);
        for (const auto &cv : obj[QStringLiteral("coeffs")].toArray()) {
            m.coeffs.push_back(cv.toDouble());
        }
        if (!m.name.isEmpty()) result.push_back(m);
    }
    return result;
}
