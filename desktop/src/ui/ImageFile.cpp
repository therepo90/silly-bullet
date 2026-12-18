#include "ui/ImageFile.h"

#include <QImageReader>

namespace {

QImage readScaled(const QString& path, int side, Qt::AspectRatioMode mode) {
    QImageReader reader(path);
    reader.setAutoTransform(true); // phone photos are stored rotated
    const QSize size = reader.size();
    const QSize scaled = size.scaled(side, side, mode);
    if (size.isValid() && scaled.width() < size.width())
        reader.setScaledSize(scaled);
    return reader.read();
}

} // namespace

QImage ImageFile::readFitting(const QString& path, int side) {
    return readScaled(path, side, Qt::KeepAspectRatio);
}

QImage ImageFile::readSquare(const QString& path, int side) {
    const QImage image = readScaled(path, side, Qt::KeepAspectRatioByExpanding);
    const int shorter = std::min(image.width(), image.height());
    return image.copy((image.width() - shorter) / 2, (image.height() - shorter) / 2, shorter, shorter);
}
