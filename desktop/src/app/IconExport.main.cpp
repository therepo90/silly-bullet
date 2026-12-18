// Writes assets/sillybullet.ico from the icon drawn in code: sillybullet-icon-export <out.ico>
#include "ui/Theme.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDataStream>
#include <QFile>
#include <array>

int main(int argc, char* argv[]) {
    const QCoreApplication app(argc, argv);
    if (QCoreApplication::arguments().size() != 2) {
        qCritical("Usage: sillybullet-icon-export <out.ico>");
        return 1;
    }
    // An .ico is a small directory followed by PNG pictures.
    constexpr std::array sides{16, 24, 32, 48, 64, 128, 256};
    constexpr qsizetype kHeaderSize = 6;
    constexpr qsizetype kEntrySize = 16;
    QByteArray directory;
    QByteArray pictures;
    QDataStream out(&directory, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    out << quint16{0} << quint16{1} << static_cast<quint16>(sides.size());
    for (const int side : sides) {
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        Theme::appIcon(side).save(&buffer, "PNG");
        const auto offset = kHeaderSize + kEntrySize * static_cast<qsizetype>(sides.size()) + pictures.size();
        // A side of 256 is written as 0.
        const auto writtenSide = static_cast<quint8>(side % 256);
        out << writtenSide << writtenSide << quint8{0} << quint8{0} << quint16{1} << quint16{32}
            << static_cast<quint32>(png.size()) << static_cast<quint32>(offset);
        pictures += png;
    }
    QFile file(QCoreApplication::arguments().at(1));
    if (!file.open(QIODevice::WriteOnly) || file.write(directory + pictures) < 0) {
        qCritical("Cannot write %s", qPrintable(file.fileName()));
        return 1;
    }
    return 0;
}
