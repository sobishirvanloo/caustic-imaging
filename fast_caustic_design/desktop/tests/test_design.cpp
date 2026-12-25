#include <QtTest>
#include <QImage>
#include <QTemporaryDir>
#include "design.h"

class DesignTest : public QObject {
    Q_OBJECT
private slots:
    void convertsSquareImageToSmallGrayscalePng();
    void rejectsNonSquareAndFlatImages();
    void treatsTransparentPixelsAsWhiteBackground();
    void forwardsSettingsAsSeparateArguments();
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

void DesignTest::rejectsNonSquareAndFlatImages() {
    QTemporaryDir dir;
    QImage rectangle(16, 8, QImage::Format_RGB32);
    rectangle.fill(Qt::black);
    QVERIFY(rectangle.save(dir.filePath("rectangle.png")));
    QString error;
    QVERIFY(!prepareImage(dir.filePath("rectangle.png"), 8, dir.filePath("output.png"), &error));
    QVERIFY(error.contains(QStringLiteral("square")));
    QImage flat(16, 16, QImage::Format_RGB32);
    flat.fill(Qt::white);
    QVERIFY(flat.save(dir.filePath("flat.png")));
    QVERIFY(!prepareImage(dir.filePath("flat.png"), 8, dir.filePath("output.png"), &error));
    QVERIFY(error.contains(QStringLiteral("uniform")));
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
    settings.focalLength = 1.5;
    settings.thickness = 0.3;
    settings.lensWidth = 2.5;
    settings.lensHeight = 1.8;
    settings.shape = QStringLiteral("circle");
    settings.iterations = 40;
    settings.contrastLimit = 200;
    const QStringList args = solverArguments(settings, QStringLiteral("target.png"),
                                              QStringLiteral("source.png"), QStringLiteral("output.obj"));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-res")), 2), QStringList({QStringLiteral("-res"), QStringLiteral("12")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-mesh_width")), 2), QStringList({QStringLiteral("-mesh_width"), QStringLiteral("2.5")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-mesh_height")), 2), QStringList({QStringLiteral("-mesh_height"), QStringLiteral("1.8")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-shape")), 2), QStringList({QStringLiteral("-shape"), QStringLiteral("circle")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-itr")), 2), QStringList({QStringLiteral("-itr"), QStringLiteral("40")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-in_src")), 2), QStringList({QStringLiteral("-in_src"), QStringLiteral("source.png")}));
    QCOMPARE(args.mid(args.indexOf(QStringLiteral("-output")), 2), QStringList({QStringLiteral("-output"), QStringLiteral("output.obj")}));
}
QTEST_MAIN(DesignTest)
#include "test_design.moc"
