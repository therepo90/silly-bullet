#include "core/FileCache.h"

#include <QFileInfo>
#include <QMimeDatabase>
#include <QStringList>

namespace {

constexpr qsizetype kMaxNameLength = 120;
constexpr QStringView kForbidden = u"<>:\"/\\|?*";

bool isReservedOnWindows(const QString& baseName) {
    static const QStringList devices{"CON",  "PRN",  "AUX",  "NUL",  "COM1", "COM2", "COM3", "COM4",
                                     "COM5", "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3",
                                     "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"};
    return devices.contains(baseName, Qt::CaseInsensitive);
}

} // namespace

QString FileCache::pathFor(const Attachment& attachment) const {
    return m_root + u'/' + attachment.sha256 + u'/' + safeName(attachment.name);
}

bool FileCache::contains(const Attachment& attachment) const {
    const QFileInfo file(pathFor(attachment));
    return file.isFile() && file.size() == attachment.size;
}

QString FileCache::safeName(const QString& name) {
    QString safe;
    for (const QChar c : name)
        safe += c.unicode() < 0x20 || kForbidden.contains(c) ? QChar(u'_') : c;
    // Windows drops trailing dots and spaces, which would change the extension.
    while (safe.endsWith(u'.') || safe.endsWith(u' '))
        safe.chop(1);
    if (safe.size() > kMaxNameLength) {
        const QString extension = QFileInfo(safe).suffix().left(16);
        safe = safe.left(kMaxNameLength - extension.size() - 1) + u'.' + extension;
    }
    if (safe.isEmpty() || isReservedOnWindows(safe.section(u'.', 0, 0)))
        safe.prepend(u'_');
    return safe;
}

MediaKind FileCache::kindOf(const QString& name) {
    const QString mime =
        QMimeDatabase().mimeTypeForFile(safeName(name), QMimeDatabase::MatchExtension).name();
    if (mime.startsWith(u"image/"))
        return MediaKind::Image;
    if (mime.startsWith(u"video/"))
        return MediaKind::Video;
    return MediaKind::File;
}
