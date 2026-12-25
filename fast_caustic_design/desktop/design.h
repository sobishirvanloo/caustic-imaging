#pragma once
#include <QString>
#include <QStringList>
struct DesignSettings {
    int resolution = 64;
    double focalLength = 1.5;
    double thickness = 0.3;
    double lensWidth = 1.0;
    double lensHeight = 1.0;
    QString shape = QStringLiteral("rect");
    int iterations = 200;
    double contrastLimit = 200.0;
};
bool prepareImage(const QString &path, int maxSide, const QString &destination, QString *error);
QStringList solverArguments(const DesignSettings &settings, const QString &target,
                            const QString &source, const QString &output);
