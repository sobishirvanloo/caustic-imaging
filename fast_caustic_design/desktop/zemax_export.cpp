#include "zemax_export.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTextStream>
#include <QImage>
#include <climits>

namespace {
bool copyFileAtomic(const QString &src, const QString &dst, QString *error) {
    QFile in(src);
    if (!in.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Could not read %1: %2").arg(src, in.errorString());
        return false;
    }
    QSaveFile out(dst);
    if (!out.open(QIODevice::WriteOnly)) {
        if (error) *error = QStringLiteral("Could not write %1: %2").arg(dst, out.errorString());
        return false;
    }
    while (!in.atEnd()) {
        const QByteArray chunk = in.read(65536);
        if (chunk.isEmpty() || out.write(chunk) != chunk.size()) {
            out.cancelWriting();
            if (error) *error = QStringLiteral("Failed while copying %1").arg(dst);
            return false;
        }
    }
    if (!out.commit()) {
        if (error) *error = QStringLiteral("Could not finalize %1").arg(dst);
        return false;
    }
    return true;
}

bool writeTextAtomic(const QString &dst, const QString &content, QString *error) {
    QSaveFile out(dst);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (error) *error = QStringLiteral("Could not write %1: %2").arg(dst, out.errorString());
        return false;
    }
    const QByteArray bytes = content.toUtf8();
    if (out.write(bytes) != bytes.size() || !out.commit()) {
        out.cancelWriting();
        if (error) *error = QStringLiteral("Could not finish writing %1").arg(dst);
        return false;
    }
    return true;
}

double launchZ(const DesignSettings &s) {
    return s.sourceDistance > 0 ? -(s.sourceDistance + s.thickness)/2 : -s.thickness-10;
}

QString generateZplMacro(const ZemaxExportOptions &opt) {
    const auto &s = opt.settings;
    if (opt.weightedSource) return QStringLiteral("PRINT \"Use build_caustic_project.py for weighted Source File rays.\"\nEND\n");
    QString out;
    QTextStream ts(&out);
    ts.setRealNumberPrecision(15);
    ts << "! Only for a fresh three-row NSC setup with CAD Part: STL (NSC_STLO)\n"
          "! already loaded as row 2, caustic_lens.stl, matching glass, no tilts.\n"
          "num_obj = NOBJ(1)\nIF (num_obj != 3)\nPRINT \"Expected three NSC rows.\"\nEND\nENDIF\n"
          "SYSP 30, 0\nSYSP 201, 1\nSYSP 202, 1, " << QString::number(s.wavelengthNm/1000,'f',6)
       << "\nSYSP 200, 1\nSETNSCPROPERTY 1, 1, 0, 0, \"" << (s.shape=="circle" ? "NSC_SRCE" : "NSC_SRCR")
       << "\"\nSETNSCPOSITION 1, 1, 3, " << launchZ(s)
       << "\nSETNSCPARAMETER 1, 1, 1, " << opt.layoutRays
       << "\nSETNSCPARAMETER 1, 1, 2, " << opt.analysisRays
       << "\nSETNSCPARAMETER 1, 1, 3, 1\nSETNSCPARAMETER 1, 1, 4, 1"
       << "\nSETNSCPARAMETER 1, 1, 6, " << s.lensWidth/2
       << "\nSETNSCPARAMETER 1, 1, 7, " << s.lensHeight/2
       << "\nSETNSCPARAMETER 1, 1, 8, 0\nSETNSCPARAMETER 1, 1, 9, 0"
          "\nSETNSCPARAMETER 1, 2, 1, 1\nSETNSCPARAMETER 1, 2, 2, 1\nUPDATE ALL\n"
          "IF (ABSO(NPRO(1, 2, 200, 1) - " << s.refractiveIndex << ") > 0.000001)\n"
          "PRINT \"Check row 2 material at design wavelength.\"\nEND\nENDIF\n"
          "SETNSCPROPERTY 1, 3, 0, 0, \"NSC_DETE\"\nSETNSCPOSITION 1, 3, 1, " << s.targetOffsetX
       << "\nSETNSCPOSITION 1, 3, 2, " << s.targetOffsetY
       << "\nSETNSCPOSITION 1, 3, 3, " << s.focalLength
       << "\nSETNSCPARAMETER 1, 3, 1, " << s.targetWidth/2
       << "\nSETNSCPARAMETER 1, 3, 2, " << s.targetHeight/2
       << "\nSETNSCPARAMETER 1, 3, 3, " << opt.detectorPixels
       << "\nSETNSCPARAMETER 1, 3, 4, " << opt.detectorPixels
       << "\nUPDATE ALL\ncleared = NSDD(1, 0, 0, 0)\nNSTR 1, 0, 0, 0, 0, 0, 37411, 0\n";
    return out;
}

QString generateConfigJson(const ZemaxExportOptions &opt) {
    const DesignSettings &s = opt.settings;
    const double aperture = qMin(s.lensWidth, s.lensHeight);
    QJsonObject obj;
    obj["sourceZMm"] = launchZ(s);
    obj["layoutRays"] = opt.layoutRays;
    obj["weightedSource"] = opt.weightedSource;
    obj[QStringLiteral("units")] = QStringLiteral("mm");
    obj[QStringLiteral("shape")] = s.shape;
    obj[QStringLiteral("lensWidthMm")] = s.lensWidth;
    obj[QStringLiteral("lensHeightMm")] = s.lensHeight;
    obj[QStringLiteral("minThicknessMm")] = s.thickness;
    obj[QStringLiteral("focalLengthMm")] = s.focalLength;
    obj[QStringLiteral("fNumber")] = aperture > 0.0 ? s.focalLength / aperture : 0.0;
    obj[QStringLiteral("wavelengthNm")] = s.wavelengthNm;
    obj[QStringLiteral("materialName")] = s.materialName.isEmpty() ? QStringLiteral("SLA_CLEAR") : s.materialName;
    obj[QStringLiteral("materialCatalog")] = opt.materialCatalog;
    obj[QStringLiteral("refractiveIndex")] = s.refractiveIndex;
    obj[QStringLiteral("abbeVd")] = opt.abbeNumber;
    obj[QStringLiteral("sourceDistanceMm")] = s.sourceDistance;
    obj[QStringLiteral("targetWidthMm")] = s.targetWidth;
    obj[QStringLiteral("targetHeightMm")] = s.targetHeight;
    obj[QStringLiteral("targetOffsetXMm")] = s.targetOffsetX;
    obj[QStringLiteral("targetOffsetYMm")] = s.targetOffsetY;
    obj[QStringLiteral("meshResolution")] = s.resolution;
    obj[QStringLiteral("analysisRays")] = opt.analysisRays;
    obj[QStringLiteral("detectorPixels")] = opt.detectorPixels;
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Indented));
}

} // namespace

bool exportZemaxProjectPackage(const QString &destinationDir,
                               const ZemaxExportOptions &options,
                               QString *error) {
    if (error) error->clear();
    if (destinationDir.trimmed().isEmpty()) {
        if (error) *error = QStringLiteral("Destination folder is empty.");
        return false;
    }
    QDir dir(destinationDir);
    if (!dir.exists() && !QDir().mkpath(destinationDir)) {
        if (error) *error = QStringLiteral("Could not create project folder: %1").arg(destinationDir);
        return false;
    }
    auto fail = [error](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (!dir.isEmpty()) return fail("Choose an empty folder to avoid mixing different designs.");
    const QDir run = QFileInfo(options.stlSourcePath).absoluteDir();
    const QImage target(run.filePath("target.png"));
    if (target.isNull() || target.width()!=target.height() || target.width()>2048)
        return fail("Missing or invalid prepared target.png. Rebuild the lens.");
    auto opt = options;
    opt.weightedSource |= opt.settings.sourceDistance > 0 || run.exists("source.png");
    opt.detectorPixels = target.width();
    opt.analysisRays = qMax(opt.analysisRays, qMin(32000000, 256*target.width()*target.width()));
    for (const auto &file : {opt.stlSourcePath, opt.objSourcePath, opt.datSourcePath})
        if (QFileInfo(file).size() <= 0) return fail("Missing lens file: " + file);
    QStringList files{"target.png"};
    if (!opt.settings.detectorPrefix.isEmpty())
        files << "detector.png" << "detector_error.png" << "detector.csv" << "detector.json";
    if (opt.weightedSource) {
        files << "detector_source.DAT";
        const qint64 bytes = QFileInfo(run.filePath(files.last())).size()-208;
        if (bytes <= 0 || bytes%28 || bytes/28 > INT_MAX) return fail("Missing or invalid weighted source rays.");
        opt.analysisRays = int(bytes/28);
    }
    if (run.exists("source.png")) files << "source.png";
    for (const auto &name : files)
        if (QFileInfo(run.filePath(name)).size()<=0) return fail("Missing run file: " + name);
    for (const auto &name : files)
        if (!copyFileAtomic(run.filePath(name),dir.filePath(name),error)) return false;
    Q_INIT_RESOURCE(zemax_builder);
    const QString help = QStringLiteral(
        "Windows, licensed OpticStudio with ZOS-API, Python. Run from this folder:\n"
        "python -m pip install zospy==2.2.0 pillow numpy\npython build_caustic_project.py\n"
        "The standalone builder installs uniquely named copies in the Zemax Objects folders.\n"
        "It uses a monochromatic model glass matched at the design wavelength, not a dispersion fit.\n"
        "Check trace_*/zemax_metrics.json, zemax_detector.csv and zemax_error.png.\n"
        "Open caustic_project.zmx and retrace with detectors cleared. Inspect detector 3, linear, no smoothing.\n"
        "target.png is the prepared grayscale input. detector.* is a direct STL prediction only.\n"
        "TV = half the absolute difference sum after normalizing both images to unit power.\n"
        "No diffraction, scattering, polarization, ghosts or fabrication errors are modeled in the prediction.\n"
        "Optional ZPL for uniform parallel input only: new NSC system, three rows. Leave rows 1 and 3 blank.\n"
        "Load caustic_lens.stl as CAD Part: STL at origin, row 2, mm, zero tilts. Assign matching glass first.\n"
        "Do not use Grid Sag as a second lens. Source File DAT contains launch rays, not surface data.\n");
    return copyFileAtomic(opt.stlSourcePath,dir.filePath("caustic_lens.stl"),error)
        && copyFileAtomic(opt.objSourcePath,dir.filePath("caustic_lens.obj"),error)
        && copyFileAtomic(opt.datSourcePath,dir.filePath("caustic_lens_grid_sag.dat"),error)
        && copyFileAtomic(":/build_caustic_project.py",dir.filePath("build_caustic_project.py"),error)
        && writeTextAtomic(dir.filePath("build_caustic_project.ZPL"),generateZplMacro(opt),error)
        && writeTextAtomic(dir.filePath("README_ZEMAX.txt"),help,error)
        && writeTextAtomic(dir.filePath("caustic_project_config.json"),generateConfigJson(opt),error);
}
