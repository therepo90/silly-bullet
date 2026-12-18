#pragma once

#include <QImage>
#include <QString>

/// Reads pictures scaled down while decoding, the right way up. Safe to call on a worker thread.
class ImageFile final {
public:
    /// Fits into a square of this side. Null for a format Qt cannot read, e.g. HEIC.
    [[nodiscard]] static QImage readFitting(const QString& path, int side);
    /// Fills a square of this side; what sticks out is cut off.
    [[nodiscard]] static QImage readSquare(const QString& path, int side);
};
