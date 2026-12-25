#include "window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QLocale>
#include <QStandardPaths>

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
    parser.process(app);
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
    MainWindow window(QFileInfo(solver).absoluteFilePath(), runs, samples);
    window.show();
    return app.exec();
}
