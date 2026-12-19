// Writes the icon drawn in code: sillybullet-icon-export <out.ico> [<icon.png> <mark.png>]
// The .ico goes to assets/; the pictures are the source of the mobile app's icons (its assets/ folder).
#include "ui/Theme.h"

#include <QBuffer>
#include <QDataStream>
#include <QFile>
#include <QGuiApplication>
#include <array>

int main(int argc, char* argv[]) {
    const QGuiApplication app(argc, argv);
    const QStringList files = QCoreApplication::arguments().sliced(1);
    if (files.size() != 1 && files.size() != 3) {
        qCritical("Usage: sillybullet-icon-export <out.ico> [<icon.png> <mark.png>]");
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
    QFile file(files[0]);
    if (!file.open(QIODevice::WriteOnly) || file.write(directory + pictures) < 0) {
        qCritical("Cannot write %s", qPrintable(file.fileName()));
        return 1;
    }
    constexpr int kPictureSide = 1024;
    if (files.size() == 3 &&
        !(Theme::appIcon(kPictureSide).save(files[1]) && Theme::appMark(kPictureSide).save(files[2]))) {
        qCritical("Cannot write the pictures");
        return 1;
    }
    return 0;
}
