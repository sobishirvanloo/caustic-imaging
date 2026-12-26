#include "zemax_export.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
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
    if (s.opticalMode == QStringLiteral("reflective")) return 0.0;
    return s.sourceDistance > 0 ? -(s.sourceDistance + s.thickness)/2 : -s.thickness-10;
}

QString generateZplMacro() {
    return QStringLiteral(R"ZPL(! Keep the complete export in the configured Zemax Macros directory.
launcher$ = $MACROPATH() + "\RunCaustic.cmd"
dq$ = $QUOTE() + $QUOTE()
args$ = "/d /v:off /s /c " + dq$ + launcher$ + dq$
COMMAND "C:\Windows\System32\cmd.exe", args$
PRINT "Standalone build requested. See the console for results."
PRINT "If no console opens, double-click RunCaustic.cmd in the export folder."
END
)ZPL");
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
    obj[QStringLiteral("opticalMode")] = s.opticalMode;
    obj[QStringLiteral("reflectAngleDeg")] = s.reflectAngleDeg;
    obj[QStringLiteral("reflectAzimuthDeg")] = s.reflectAzimuthDeg;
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
    const bool isReflective = (opt.settings.opticalMode == QStringLiteral("reflective"));
    opt.weightedSource = isReflective
        ? (opt.weightedSource || opt.settings.reflectAngleDeg > 0.0 || opt.settings.sourceDistance > 0.0 || run.exists("source.png"))
        : (opt.weightedSource || opt.settings.sourceDistance > 0.0 || run.exists("source.png"));
    opt.detectorPixels = target.width();
    opt.analysisRays = qMax(250000, qMin(1000000, 32 * target.width() * target.width()));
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
        "Automatic Zemax OpticStudio workflow (Windows):\n"
        "  1. Choose 'Yes' when Caustic Lens Designer offers to run Zemax after export,\n"
        "     OR double-click RunCaustic.cmd in this folder.\n"
        "  2. First run automatically finds 64-bit Python 3.10-3.14 and installs zospy, numpy, and Pillow locally.\n"
        "  3. build_caustic_project.py automatically:\n"
        "       - installs uniquely named STL/source copies into Zemax Objects folders,\n"
        "       - creates a clean Non-Sequential system (mm, design wavelength, exact n(lambda)),\n"
        "       - runs the full Non-Sequential ray trace and saves caustic_project.zmx WITH detector data,\n"
        "       - creates zemax_comparison.png, zemax_report.html, zemax_detector.csv, and latest_trace.txt,\n"
        "       - opens the HTML verification report and caustic_project.zmx automatically.\n"
        "Set CAUSTIC_NO_OPEN=1 to skip auto-opening windows (useful for batch scripts).\n\n"
        "Alternative (from inside OpticStudio):\n"
        "  Put the entire export directly in the configured Zemax Macros folder and run build_caustic_project.ZPL.\n"
        "  ZPL only requests launch; check the console and zemax_report.html for results.\n\n"
        "Notes:\n"
        "  Requires licensed OpticStudio with ZOS-API and 64-bit Python 3.10-3.14.\n"
        "  Uses a monochromatic model glass matched at the design wavelength, not a dispersion fit.\n"
        "  Open caustic_project.zmx and inspect detector 3 (linear, no smoothing).\n"
        "  target.png is the prepared grayscale input. detector.* is a direct STL prediction only.\n"
        "  TV = half the absolute difference sum after normalizing both images to unit power.\n"
        "  No diffraction, scattering, polarization, ghosts or fabrication errors are modeled in the prediction.\n"
        "  Do not use Grid Sag as a second lens. Source File DAT contains launch rays, not surface data.\n");
    return copyFileAtomic(opt.stlSourcePath,dir.filePath("caustic_lens.stl"),error)
        && copyFileAtomic(opt.objSourcePath,dir.filePath("caustic_lens.obj"),error)
        && copyFileAtomic(opt.datSourcePath,dir.filePath("caustic_lens_grid_sag.dat"),error)
        && copyFileAtomic(":/build_caustic_project.py",dir.filePath("build_caustic_project.py"),error)
        && writeTextAtomic(dir.filePath("build_caustic_project.ZPL"),generateZplMacro(),error)
        && copyFileAtomic(":/RunCaustic.cmd",dir.filePath("RunCaustic.cmd"),error)
        && writeTextAtomic(dir.filePath("README_ZEMAX.txt"),help,error)
        && writeTextAtomic(dir.filePath("caustic_project_config.json"),generateConfigJson(opt),error);
}
