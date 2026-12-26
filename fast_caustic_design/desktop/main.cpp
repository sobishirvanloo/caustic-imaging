#include "window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QPainter>
#include <QScreen>
#include <QSplashScreen>
#include <QVariantAnimation>
#include <QLocale>
#include <QStandardPaths>
#include <memory>

class LensSplash final : public QSplashScreen {
public:
    explicit LensSplash(const QPixmap &image) : QSplashScreen(image) {
        setAccessibleName(QStringLiteral("Opening Caustic Lens Designer"));
        sweep.setDuration(1200);
        sweep.setStartValue(0.0);
        sweep.setEndValue(1.0);
        connect(&sweep, &QVariantAnimation::valueChanged, this, [this] { update(); });
    }
    QVariantAnimation sweep;

protected:
    void mousePressEvent(QMouseEvent *) override { sweep.setCurrentTime(sweep.duration()); }
    void drawContents(QPainter *p) override {
        p->scale(width()/720., height()/400.);
        const double x = 44 + 632*sweep.currentValue().toDouble();
        QLinearGradient beam(x-120, 0, x, 0);
        beam.setColorAt(0, Qt::transparent);
        beam.setColorAt(1, QColor("#91fcff"));
        p->fillRect(QRectF(44,319,x-44,2), beam);
    }
};

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    app.setLayoutDirection(Qt::LeftToRight);
    QCoreApplication::setApplicationName(QStringLiteral("Caustic Desktop"));
    QCoreApplication::setOrganizationName(QStringLiteral("Fast Caustic Design"));
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Desktop application for caustic lens design"));
    parser.addHelpOption();
    parser.addOption({QStringLiteral("solver"), QStringLiteral("Path to the caustic_design executable"), QStringLiteral("file")});
    parser.addOption({QStringLiteral("runs-dir"), QStringLiteral("Directory for solver runs"), QStringLiteral("directory")});
    parser.addOption({QStringLiteral("samples-dir"), QStringLiteral("Directory containing sample images"), QStringLiteral("directory")});
    parser.addOption(QCommandLineOption(QStringLiteral("no-splash"), QStringLiteral("Skip the startup screen")));
    parser.process(app);
    app.setWindowIcon(QIcon(QStringLiteral(":/assets/caustic.png")));
    const QString appDir = QCoreApplication::applicationDirPath();
#ifdef Q_OS_WIN
    const QString solverName = QStringLiteral("caustic_design.exe");
#else
    const QString solverName = QStringLiteral("caustic_design");
#endif
    const QString solver = parser.isSet(QStringLiteral("solver")) ? parser.value(QStringLiteral("solver"))
                            : QDir(appDir).filePath(solverName);
    const QString runs = parser.isSet(QStringLiteral("runs-dir")) ? parser.value(QStringLiteral("runs-dir"))
                          : QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(QStringLiteral("runs"));
    const QString samples = parser.isSet(QStringLiteral("samples-dir")) ? parser.value(QStringLiteral("samples-dir"))
                             : QDir(appDir).filePath(QStringLiteral("samples"));
    std::unique_ptr<LensSplash> splash;
    if (!parser.isSet(QStringLiteral("no-splash"))) {
        QPixmap image(QStringLiteral(":/assets/splash.png"));
        const QSize space = app.primaryScreen()->availableGeometry().size();
        image.setDevicePixelRatio(qMax(2., qMax(1440./space.width(), 800./space.height())));
        splash = std::make_unique<LensSplash>(image);
        splash->show();
    }
    MainWindow window(QFileInfo(solver).absoluteFilePath(), runs, samples);
    if (splash) {
        QObject::connect(&splash->sweep, &QVariantAnimation::finished, &window, [&] {
            window.show();
            splash->hide();
            splash.release()->deleteLater();
        });
        splash->sweep.start();
    } else {
        window.show();
    }
    return app.exec();
}
