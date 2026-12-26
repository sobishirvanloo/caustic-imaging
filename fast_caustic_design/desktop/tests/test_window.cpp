#include <QtTest>
#include <QApplication>
#include <QFile>
#include <QImage>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QRegularExpression>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QLabel>
#include "window.h"

class WindowTest : public QObject {
    Q_OBJECT
private slots:
    void brandingAssets();
    void interfaceIsEntirelyEnglish();
    void runsSolverAndSavesObj();
    void adaptsLensSizeToRectangularTarget();
    void runsRealSolverWhenAvailable();
    void runsRealSolverWithDefaultsWhenAvailable();
    void reportsSolverErrorAndLogPath();
};

void WindowTest::brandingAssets() {
    QTemporaryDir dir;
    MainWindow window(QCoreApplication::applicationFilePath(), dir.path(), QString());
    QVERIFY(!window.windowIcon().pixmap(32,32).isNull());
    auto *logo = window.findChild<QLabel *>("brandLogo");
    QVERIFY(logo && !logo->pixmap(Qt::ReturnByValue).isNull());
    QCOMPARE(QImage(":/assets/splash.png").size(), QSize(1440,800));
}

void WindowTest::interfaceIsEntirelyEnglish() {
    QTemporaryDir dir;
    MainWindow window(QCoreApplication::applicationFilePath(), dir.filePath("runs"), QString());
    QCOMPARE(window.layoutDirection(), Qt::LeftToRight);
    QStringList text{window.windowTitle()};
    for (const auto *item : window.findChildren<QLabel *>()) text << item->text();
    for (const auto *item : window.findChildren<QPushButton *>()) text << item->text() << item->toolTip();
    for (const auto *item : window.findChildren<QGroupBox *>()) text << item->title();
    for (const auto *item : window.findChildren<QLineEdit *>()) text << item->placeholderText();
    for (const auto *item : window.findChildren<QTextEdit *>()) text << item->placeholderText();
    const QRegularExpression persian(QStringLiteral("[\\x{0600}-\\x{06FF}]"));
    QVERIFY2(!text.join(' ').contains(persian), qPrintable(text.join(" | ")));
    QCOMPARE(window.findChild<QPushButton *>("runButton")->text(), QStringLiteral("Build lens model"));
}

void WindowTest::runsSolverAndSavesObj() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QImage target(16, 16, QImage::Format_RGB32);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) target.setPixelColor(x, y, QColor(x * 12, y * 10, 25));
    QVERIFY(target.save(dir.filePath("target.png")));
    MainWindow window(QCoreApplication::applicationFilePath(), dir.filePath("runs"), QString());
    window.show();
    QTest::qWait(50);
    auto *visibleRun = window.findChild<QPushButton *>("runButton");
    QVERIFY(visibleRun->mapTo(&window, QPoint(0, 0)).y() + visibleRun->height() <= window.height());
    if (qEnvironmentVariableIsSet("CAUSTIC_SCREENSHOT_PATH")) {
        QTest::qWait(100);
        QVERIFY(window.grab().save(qEnvironmentVariable("CAUSTIC_SCREENSHOT_PATH")));
    }
    window.findChild<QLineEdit *>("targetPath")->setText(dir.filePath("target.png"));
    window.findChild<QSpinBox *>("resolution")->setValue(8);
    window.findChild<QSpinBox *>("iterations")->setValue(40);
    window.findChild<QPushButton *>("runButton")->click();
    QTRY_COMPARE_WITH_TIMEOUT(window.findChild<QLabel *>("runStatus")->text(), QStringLiteral("Model is ready"), 10000);
    QVERIFY(window.findChild<QTextEdit *>("solverLog")->toPlainText().contains(QStringLiteral("solver started")));
    QVERIFY(!window.findChild<QPushButton *>("exportZemaxButton")->isEnabled());
    const QString out = dir.filePath("saved.obj");
    QVERIFY(window.saveModel(out));
    QFile saved(out);
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QCOMPARE(saved.readAll(), QByteArray("v 0 0 0\nf 1 1 1\n"));
    saved.close();
    QVERIFY(saved.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(saved.write("old obj"), qint64(7));
    saved.close();
    QVERIFY(window.saveModel(out));
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QCOMPARE(saved.readAll(), QByteArray("v 0 0 0\nf 1 1 1\n"));
}

void WindowTest::adaptsLensSizeToRectangularTarget() {
    QTemporaryDir dir;
    QImage target(160, 80, QImage::Format_RGB32);
    for (int y = 0; y < 80; ++y)
        for (int x = 0; x < 160; ++x)
            target.setPixelColor(x, y, QColor(x, y * 2, 120));
    QVERIFY(target.save(dir.filePath("wide.png")));
    MainWindow window(QCoreApplication::applicationFilePath(), dir.filePath("runs"), QString());
    window.findChild<QLineEdit *>("targetPath")->setText(dir.filePath("wide.png"));
    QVERIFY(qAbs(window.findChild<QDoubleSpinBox *>("lensWidth")->value() - 50.0) < 1e-4);
    QVERIFY(qAbs(window.findChild<QDoubleSpinBox *>("lensHeight")->value() - 25.0) < 1e-4);
    QVERIFY(qAbs(window.findChild<QDoubleSpinBox *>("targetWidth")->value() - 50.0) < 1e-4);
    QVERIFY(qAbs(window.findChild<QDoubleSpinBox *>("targetHeight")->value() - 25.0) < 1e-4);
    QVERIFY(window.findChild<QLabel *>("runStatus")->text().contains(QStringLiteral("50.0 x 25.0 mm")));
}

void WindowTest::runsRealSolverWhenAvailable() {
    const QString binary = qEnvironmentVariable("CAUSTIC_TEST_SOLVER");
    if (binary.isEmpty()) QSKIP("Set CAUSTIC_TEST_SOLVER to exercise the real C++ engine");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString sample = QString::fromUtf8(PROJECT_SAMPLE_RING);
    MainWindow window(binary, dir.filePath("runs"), QString());
    window.findChild<QLineEdit *>("targetPath")->setText(sample);
    auto *combo = window.findChild<QComboBox *>();
    QVERIFY(combo);
    combo->setCurrentIndex(0);
    window.findChild<QSpinBox *>("resolution")->setValue(8);
    window.findChild<QSpinBox *>("iterations")->setValue(40);
    window.findChild<QPushButton *>("runButton")->click();
    QTRY_COMPARE_WITH_TIMEOUT(window.findChild<QLabel *>("runStatus")->text(), QStringLiteral("Model is ready"), 60000);
    const QString path = dir.filePath("real.obj");
    QVERIFY(window.saveModel(path));
    QFile saved(path);
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QVERIFY(saved.readAll().contains("\nv "));
}

void WindowTest::runsRealSolverWithDefaultsWhenAvailable() {
    const QString binary = qEnvironmentVariable("CAUSTIC_TEST_SOLVER");
    if (binary.isEmpty()) QSKIP("Set CAUSTIC_TEST_SOLVER to test the default GUI settings");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    MainWindow window(binary, dir.filePath("runs"), QString());
    window.findChild<QLineEdit *>("targetPath")->setText(QString::fromUtf8(PROJECT_SAMPLE_RING));
    auto *run = window.findChild<QPushButton *>("runButton");
    run->click();
    QTRY_VERIFY_WITH_TIMEOUT(run->isEnabled(), 60000);
    QCOMPARE(window.findChild<QLabel *>("runStatus")->text(), QStringLiteral("Model is ready"));
    QVERIFY(window.findChild<QPushButton *>("exportZemaxButton")->isEnabled());
    QVERIFY(window.findChild<QTextEdit *>("solverLog")->toPlainText().contains("DETECTOR:"));
    auto *preview = window.findChild<QComboBox *>("previewMode");
    QVERIFY(preview && preview->isEnabled());
    QCOMPARE(preview->currentIndex(), 1);
}

void WindowTest::reportsSolverErrorAndLogPath() {
    QTemporaryDir dir;
    QImage target(16, 16, QImage::Format_RGB32);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) target.setPixelColor(x, y, QColor(x * 12, y * 10, 25));
    QVERIFY(target.save(dir.filePath("target.png")));
    MainWindow window(QCoreApplication::applicationFilePath(), dir.filePath("runs"), QString());
    window.findChild<QLineEdit *>("targetPath")->setText(dir.filePath("target.png"));
    window.findChild<QSpinBox *>("resolution")->setValue(13);
    window.findChild<QPushButton *>("runButton")->click();
    auto *status = window.findChild<QLabel *>("runStatus");
    QTRY_VERIFY_WITH_TIMEOUT(status->text().contains(QStringLiteral("Failed to load input")), 10000);
    const auto labels = window.findChildren<QLabel *>();
    bool logPathVisible = false;
    for (const auto *label : labels)
        if (label->text().contains(QStringLiteral("run.log"))) logPathVisible = true;
    QVERIFY(logPathVisible);
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    if (app.arguments().contains(QStringLiteral("-in_trg"))) {
        if (app.arguments().contains(QStringLiteral("13"))) {
            QTextStream(stdout) << "Failed to load input target.png -> abort.\n";
            return 3;
        }
        QTextStream(stdout) << "solver started\n";
        QFile obj("output.obj");
        if (!obj.open(QIODevice::WriteOnly)) return 2;
        obj.write("v 0 0 0\nf 1 1 1\n");
        return 0;
    }
    WindowTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "test_window.moc"
