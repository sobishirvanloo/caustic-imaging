#pragma once
#include <QString>
#include <QStringList>
struct DesignSettings {
    int resolution = 257;
    double focalLength = 100.0;
    double thickness = 5.0;
    double lensWidth = 50.0;
    double lensHeight = 50.0;
    double refractiveIndex = 1.55;
    double wavelengthNm = 587.6;
    QString materialName;
    double sourceDistance = 0.0;
    double targetWidth = 50.0;
    double targetHeight = 50.0;
    double targetOffsetX = 0.0;
    double targetOffsetY = 0.0;
    int outerIterations = 10;
    bool centerXY = true;
    QString shape = QStringLiteral("rect");
    QString opticalMode = QStringLiteral("refractive"); // "refractive" or "reflective"
    double reflectAngleDeg = 30.0;
    double reflectAzimuthDeg = 0.0;
    int iterations = 200;
    double contrastLimit = 200.0;
    QString stlOutput;
    QString zemaxDatOutput;
    QString detectorPrefix;
};
bool prepareImage(const QString &path, int maxSide, const QString &destination, QString *error);
QStringList solverArguments(const DesignSettings &settings, const QString &target,
                            const QString &source, const QString &output);
