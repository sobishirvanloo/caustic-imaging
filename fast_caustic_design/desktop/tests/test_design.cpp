#include <QtTest>
#include <QImage>
#include <QTemporaryDir>
#include "design.h"
#include "materials.h"
#include "zemax_export.h"

class DesignTest : public QObject {
    Q_OBJECT
private slots:
    void convertsSquareImageToSmallGrayscalePng();
    void acceptsRectangularAndRejectsZeroPowerImages();
    void treatsTransparentPixelsAsWhiteBackground();
    void forwardsSettingsAsSeparateArguments();
    void computesDispersionForBuiltinMaterials();
    void parsesZemaxAgfCatalogAndSavesCustomJson();
    void exportsCompleteZemaxProjectPackage();
};

void DesignTest::convertsSquareImageToSmallGrayscalePng() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QImage input(16, 16, QImage::Format_RGB32);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            input.setPixelColor(x, y, QColor(x * 12, y * 10, 30));
    QVERIFY(input.save(dir.filePath("input.jpg")));
    QString error;
    QVERIFY2(prepareImage(dir.filePath("input.jpg"), 8, dir.filePath("prepared.png"), &error), qPrintable(error));
    QImage prepared(dir.filePath("prepared.png"));
    QCOMPARE(prepared.size(), QSize(8, 8));
    QCOMPARE(prepared.pixelColor(2, 3).red(), prepared.pixelColor(2, 3).green());
    QCOMPARE(prepared.pixelColor(2, 3).green(), prepared.pixelColor(2, 3).blue());
}

void DesignTest::acceptsRectangularAndRejectsZeroPowerImages() {
    QTemporaryDir dir;
    QImage rectangle(16, 8, QImage::Format_RGB32);
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 16; ++x)
            rectangle.setPixelColor(x, y, QColor(x * 15, y * 25, 100));
    QVERIFY(rectangle.save(dir.filePath("rectangle.png")));
    QString error;
    QVERIFY2(prepareImage(dir.filePath("rectangle.png"), 8, dir.filePath("rect_out.png"), &error), qPrintable(error));
    QCOMPARE(QImage(dir.filePath("rect_out.png")).size(), QSize(8, 8));
    QImage tiny(4, 4, QImage::Format_RGB32);
    tiny.fill(Qt::white);
    QVERIFY(tiny.save(dir.filePath("tiny.png")));
    QVERIFY(!prepareImage(dir.filePath("tiny.png"), 8, dir.filePath("output.png"), &error));
    QImage flat(16, 16, QImage::Format_RGB32);
    flat.fill(Qt::white);
    QVERIFY(flat.save(dir.filePath("flat.png")));
    QVERIFY(prepareImage(dir.filePath("flat.png"), 8, dir.filePath("output.png"), &error));
    flat.fill(Qt::black);
    QVERIFY(flat.save(dir.filePath("black.png")));
    QVERIFY(!prepareImage(dir.filePath("black.png"), 8, dir.filePath("output.png"), &error));
    QVERIFY(error.contains(QStringLiteral("power")));
}

void DesignTest::treatsTransparentPixelsAsWhiteBackground() {
    QTemporaryDir dir;
    QImage image(16, 16, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    image.setPixelColor(8, 8, Qt::black);
    QVERIFY(image.save(dir.filePath("transparent.png")));
    QString error;
    QVERIFY2(prepareImage(dir.filePath("transparent.png"), 16, dir.filePath("prepared.png"), &error), qPrintable(error));
    const QImage prepared(dir.filePath("prepared.png"));
    QCOMPARE(prepared.pixelColor(0, 0), QColor(Qt::white));
    QCOMPARE(prepared.pixelColor(8, 8), QColor(Qt::black));
}

void DesignTest::forwardsSettingsAsSeparateArguments() {
    DesignSettings settings;
    settings.resolution = 12;
    settings.focalLength = 100.0;
    settings.thickness = 5.0;
    settings.lensWidth = 50.0;
    settings.lensHeight = 40.0;
    settings.shape = QStringLiteral("circle");
    settings.opticalMode = QStringLiteral("reflective");
    settings.reflectAngleDeg = 35.0;
    settings.reflectAzimuthDeg = 45.0;
    settings.refractiveIndex = 1.491;
    settings.wavelengthNm = 532.0;
    settings.materialName = QStringLiteral("N-BK7");
    settings.sourceDistance = 200.0;
    settings.targetWidth = 60.0;
    settings.targetHeight = 48.0;
    settings.targetOffsetX = 2.0;
    settings.targetOffsetY = -1.5;
    settings.outerIterations = 6;
    settings.centerXY = true;
    settings.stlOutput = QStringLiteral("output.stl");
    settings.zemaxDatOutput = QStringLiteral("zemax_grid_sag.dat");
    settings.iterations = 40;
    settings.contrastLimit = 200;
    const QStringList args = solverArguments(settings, QStringLiteral("target.png"),
                                              QStringLiteral("source.png"), QStringLiteral("output.obj"));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-res")), 2), QStringList({QStringLiteral("-res"), QStringLiteral("12")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-mesh_width")), 2), QStringList({QStringLiteral("-mesh_width"), QStringLiteral("50")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-mesh_height")), 2), QStringList({QStringLiteral("-mesh_height"), QStringLiteral("40")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-shape")), 2), QStringList({QStringLiteral("-shape"), QStringLiteral("circle")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-mode")), 2), QStringList({QStringLiteral("-mode"), QStringLiteral("reflective")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-reflect_angle")), 2), QStringList({QStringLiteral("-reflect_angle"), QStringLiteral("35")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-reflect_azimuth")), 2), QStringList({QStringLiteral("-reflect_azimuth"), QStringLiteral("45")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-ior")), 2), QStringList({QStringLiteral("-ior"), QStringLiteral("1.491")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-wavelength")), 2), QStringList({QStringLiteral("-wavelength"), QStringLiteral("532")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-material")), 2), QStringList({QStringLiteral("-material"), QStringLiteral("N-BK7")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-src_dist")), 2), QStringList({QStringLiteral("-src_dist"), QStringLiteral("200")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-trg_width")), 2), QStringList({QStringLiteral("-trg_width"), QStringLiteral("60")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-trg_height")), 2), QStringList({QStringLiteral("-trg_height"), QStringLiteral("48")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-trg_off_x")), 2), QStringList({QStringLiteral("-trg_off_x"), QStringLiteral("2")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-trg_off_y")), 2), QStringList({QStringLiteral("-trg_off_y"), QStringLiteral("-1.5")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-outer_itr")), 2), QStringList({QStringLiteral("-outer_itr"), QStringLiteral("6")}));
    QVERIFY(args.contains(QStringLiteral("-center_xy")));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-stl_output")), 2), QStringList({QStringLiteral("-stl_output"), QStringLiteral("output.stl")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-zemax_dat")), 2), QStringList({QStringLiteral("-zemax_dat"), QStringLiteral("zemax_grid_sag.dat")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-itr")), 2), QStringList({QStringLiteral("-itr"), QStringLiteral("40")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-in_src")), 2), QStringList({QStringLiteral("-in_src"), QStringLiteral("source.png")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-output")), 2), QStringList({QStringLiteral("-output"), QStringLiteral("output.obj")}));
}

void DesignTest::computesDispersionForBuiltinMaterials() {
    const auto list = builtinMaterials();
    QVERIFY(list.size() >= 15);
    double nBk7 = 0.0;
    bool foundBk7 = false;
    bool foundFs = false;
    double nFs = 0.0;
    for (const auto &m : list) {
        if (m.name == QStringLiteral("N-BK7")) {
            foundBk7 = m.refractiveIndexAt(587.5618, &nBk7);
            QVERIFY(m.isWavelengthInRange(532.0));
            QVERIFY(!m.isWavelengthInRange(5000.0));
        } else if (m.name == QStringLiteral("FUSED SILICA")) {
            foundFs = m.refractiveIndexAt(587.5618, &nFs);
        }
    }
    QVERIFY(foundBk7);
    QVERIFY(foundFs);
    QVERIFY(qAbs(nBk7 - 1.51680) < 1e-4);
    QVERIFY(qAbs(nFs - 1.45846) < 1e-4);
}

void DesignTest::parsesZemaxAgfCatalogAndSavesCustomJson() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString agfPath = dir.filePath("SAMPLE.AGF");
    QFile f(agfPath);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
    f.write(
        "! Sample Zemax AGF catalog\n"
        "NM TEST_SELLMEIER 2 517642 1.51680 64.17 0 0 0 0 0 0\n"
        "CD 1.03961212 0.00600069867 0.231792344 0.0200179144 1.01046945 103.560653\n"
        "LD 0.30 2.50\n"
        "NM TEST_SCHOTT 1 517642 1.51680 64.17 0 0 0 0 0 0\n"
        "CD 2.271176 -0.009700709 0.0110971 4.622809E-05 1.616105E-05 -8.285043E-07\n"
        "LD 0.31 2.50\n"
    );
    f.close();
    QVector<OpticalMaterial> parsed;
    QString err;
    QVERIFY2(loadZemaxAgfCatalog(agfPath, &parsed, &err), qPrintable(err));
    QCOMPARE(parsed.size(), 2);
    QCOMPARE(parsed[0].catalog, QStringLiteral("SAMPLE"));
    double n1 = 0.0, n2 = 0.0;
    QVERIFY(parsed[0].refractiveIndexAt(587.5618, &n1));
    QVERIFY(parsed[1].refractiveIndexAt(587.5618, &n2));
    QVERIFY(qAbs(n1 - 1.51680) < 1e-4);
    QVERIFY(qAbs(n2 - 1.51680) < 1e-3);

    const QString jsonPath = dir.filePath("custom.json");
    QVERIFY2(saveCustomMaterials(jsonPath, parsed, &err), qPrintable(err));
    const auto reloaded = loadCustomMaterials(jsonPath);
    QCOMPARE(reloaded.size(), 2);
    QCOMPARE(reloaded[0].name, QStringLiteral("TEST_SELLMEIER"));
}

void DesignTest::exportsCompleteZemaxProjectPackage() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString obj = dir.filePath("src.obj");
    const QString stl = dir.filePath("src.stl");
    const QString dat = dir.filePath("src.dat");
    for (const QString &p : {obj, stl, dat}) {
        QFile f(p);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("dummy");
    }
    ZemaxExportOptions opts;
    opts.settings.shape = QStringLiteral("circle");
    opts.settings.lensWidth = 50.0;
    opts.settings.lensHeight = 50.0;
    opts.settings.thickness = 5.0;
    opts.settings.focalLength = 100.0;
    opts.settings.wavelengthNm = 532.0;
    opts.settings.refractiveIndex = 1.54;
    opts.settings.materialName = QStringLiteral("SLA_CLEAR");
    opts.settings.targetWidth = 60.0;
    opts.settings.targetHeight = 60.0;
    opts.abbeNumber = 45.0;
    opts.materialCatalog = QStringLiteral("3D_PRINT");
    QImage target(32, 32, QImage::Format_Grayscale8);
    target.fill(90);
    QVERIFY(target.save(dir.filePath("target.png")));
    opts.objSourcePath = obj;
    opts.stlSourcePath = stl;
    opts.datSourcePath = dat;
    const QString outDir = dir.filePath("zemax_proj");
    QString err;
    QVERIFY2(exportZemaxProjectPackage(outDir, opts, &err), qPrintable(err));
    for (const QString &name : {QStringLiteral("caustic_lens.stl"),
                                QStringLiteral("caustic_lens.obj"),
                                QStringLiteral("caustic_lens_grid_sag.dat"),
                                QStringLiteral("build_caustic_project.ZPL"),
                                QStringLiteral("build_caustic_project.py"),
                                QStringLiteral("caustic_project_config.json"),
                                QStringLiteral("README_ZEMAX.txt")}) {
        QVERIFY2(QFileInfo::exists(QDir(outDir).filePath(name)), qPrintable(name));
    }
    QVERIFY(QFileInfo::exists(QDir(outDir).filePath("target.png")));
    QFile zpl(QDir(outDir).filePath("build_caustic_project.ZPL"));
    QVERIFY(zpl.open(QIODevice::ReadOnly));
    const QByteArray zplText = zpl.readAll();
    QVERIFY(!zplText.contains("NOBJ("));
    QVERIFY(zplText.contains("COMMAND "));
    QVERIFY(zplText.contains("RunCaustic.cmd"));
    QFile launcher(QDir(outDir).filePath("RunCaustic.cmd"));
    QVERIFY(launcher.open(QIODevice::ReadOnly));
    QVERIFY(launcher.readAll().contains("build_caustic_project.py"));
    QFile config(QDir(outDir).filePath("caustic_project_config.json"));
    QVERIFY(config.open(QIODevice::ReadOnly));
    const auto c = QJsonDocument::fromJson(config.readAll()).object();
    QCOMPARE(c["wavelengthNm"].toDouble(), 532.0);
    QCOMPARE(c["detectorPixels"].toInt(), 32);
    QCOMPARE(c["focalLengthMm"].toDouble(), 100.0);
    QCOMPARE(c["shape"].toString(), QStringLiteral("circle"));
    QCOMPARE(c["sourceZMm"].toDouble(), -15.0);
}
QTEST_MAIN(DesignTest)
#include "test_design.moc"
