#include "design.h"
#include <QImageReader>
#include <QImageWriter>
#include <QImage>
#include <QPainter>
#include <QFileInfo>
#include <QtMath>

bool prepareImage(const QString &path, int maxSide, const QString &destination, QString *error) {
    if (error) error->clear();
    const auto fail = [error](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (QFileInfo(path).size() > 15 * 1024 * 1024)
        return fail(QStringLiteral("Image file must be 15 MB or smaller."));
    QImageReader reader(path);
    reader.setAutoTransform(true);
    QImage image = reader.read();
    if (image.isNull()) return fail(QStringLiteral("Could not read the image: %1").arg(reader.errorString()));
    if (image.width() < 8 || image.width() > 2048 || image.height() < 8 || image.height() > 2048 || maxSide < 8 || maxSide > 512)
        return fail(QStringLiteral("Image dimensions or computation size are outside the allowed range (8-2048 px)."));
    const int side = qMin(maxSide, qMax(image.width(), image.height()));
    if (image.width() != side || image.height() != side)
        image = image.scaled(side, side, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QImage gray(side, side, QImage::Format_RGB32);
    gray.fill(Qt::white);
    {
        QPainter painter(&gray);
        painter.drawImage(0, 0, image);
    }
    int maximum = 0;
    for (int y = 0; y < side; ++y) {
        auto *pixels = reinterpret_cast<QRgb *>(gray.scanLine(y));
        for (int x = 0; x < side; ++x) {
            const int value = qBound(0, qRound(0.2126 * qRed(pixels[x]) + 0.7152 * qGreen(pixels[x]) + 0.0722 * qBlue(pixels[x])), 255);
            maximum = qMax(maximum, value);
            pixels[x] = qRgb(value, value, value);
        }
    }
    if (maximum == 0) return fail(QStringLiteral("An all-black image has zero optical power."));
    QImageWriter writer(destination, "png");
    if (!writer.write(gray)) return fail(QStringLiteral("Could not save the prepared image: %1").arg(writer.errorString()));
    return true;
}

QStringList solverArguments(const DesignSettings &settings, const QString &target,
                            const QString &source, const QString &output) {
    QStringList args{QStringLiteral("-in_trg"), target,
                     QStringLiteral("-res"), QString::number(settings.resolution),
                     QStringLiteral("-focal_l"), QString::number(settings.focalLength, 'g', 16),
                     QStringLiteral("-thickness"), QString::number(settings.thickness, 'g', 16),
                     QStringLiteral("-mesh_width"), QString::number(settings.lensWidth, 'g', 16),
                     QStringLiteral("-mesh_height"), QString::number(settings.lensHeight, 'g', 16),
                     QStringLiteral("-shape"), settings.shape.isEmpty() ? QStringLiteral("rect") : settings.shape,
                     QStringLiteral("-mode"), settings.opticalMode.isEmpty() ? QStringLiteral("refractive") : settings.opticalMode,
                     QStringLiteral("-reflect_angle"), QString::number(settings.reflectAngleDeg, 'g', 16),
                     QStringLiteral("-reflect_azimuth"), QString::number(settings.reflectAzimuthDeg, 'g', 16),
                     QStringLiteral("-ior"), QString::number(settings.refractiveIndex, 'g', 16),
                     QStringLiteral("-wavelength"), QString::number(settings.wavelengthNm, 'g', 16),
                     QStringLiteral("-src_dist"), QString::number(settings.sourceDistance, 'g', 16),
                     QStringLiteral("-trg_width"), QString::number(settings.targetWidth, 'g', 16),
                     QStringLiteral("-trg_height"), QString::number(settings.targetHeight, 'g', 16),
                     QStringLiteral("-trg_off_x"), QString::number(settings.targetOffsetX, 'g', 16),
                     QStringLiteral("-trg_off_y"), QString::number(settings.targetOffsetY, 'g', 16),
                     QStringLiteral("-outer_itr"), QString::number(settings.outerIterations),
                     QStringLiteral("-itr"), QString::number(settings.iterations),
                     QStringLiteral("-ratio"), QString::number(settings.contrastLimit, 'g', 16),
                     QStringLiteral("-output"), output, QStringLiteral("-v"), QStringLiteral("1")};
    if (!settings.materialName.isEmpty()) args << QStringLiteral("-material") << settings.materialName;
    if (settings.centerXY) args << QStringLiteral("-center_xy");
    if (!settings.stlOutput.isEmpty()) args << QStringLiteral("-stl_output") << settings.stlOutput;
    if (!settings.zemaxDatOutput.isEmpty()) args << QStringLiteral("-zemax_dat") << settings.zemaxDatOutput;
    if (!settings.detectorPrefix.isEmpty()) args << QStringLiteral("-detector") << settings.detectorPrefix;
    if (!source.isEmpty()) args << QStringLiteral("-in_src") << source;
    return args;
}
