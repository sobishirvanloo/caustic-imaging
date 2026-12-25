#pragma once
#include <QString>
#include <QVector>

struct OpticalMaterial {
    QString name;        // Exact Zemax catalog name (e.g. "N-BK7", "PMMA")
    QString catalog;     // Source catalog (e.g. "SCHOTT", "PLASTICS", "CUSTOM")
    int dispersionFormula = 0; // 0 = constant/Abbe fallback, 1..12 = Zemax AGF formula ID
    double nd = 1.55;    // Index at d-line (587.56 nm)
    double vd = 50.0;    // Abbe number V_d
    double minWavelengthUm = 0.0; // 0 = unspecified
    double maxWavelengthUm = 0.0; // 0 = unspecified
    QVector<double> coeffs;       // Dispersion coefficients (Zemax CD line)

    // Compute refractive index n at wavelength in nanometers.
    // Returns false if the wavelength is outside the formula domain or yields invalid n.
    bool refractiveIndexAt(double wavelengthNm, double *outN) const;
    bool isWavelengthInRange(double wavelengthNm) const;
    QString displayLabel() const;
};

// Built-in catalog of well-known optical glasses, polymers, crystals, and IR materials.
QVector<OpticalMaterial> builtinMaterials();

// Parse a Zemax OpticStudio .AGF (ASCII Glass File) catalog.
// Returns true on success and appends parsed materials to outMaterials.
bool loadZemaxAgfCatalog(const QString &filePath,
                         QVector<OpticalMaterial> *outMaterials,
                         QString *error = nullptr);

// Save and load user-defined custom materials (JSON).
bool saveCustomMaterials(const QString &filePath,
                         const QVector<OpticalMaterial> &materials,
                         QString *error = nullptr);
QVector<OpticalMaterial> loadCustomMaterials(const QString &filePath);
