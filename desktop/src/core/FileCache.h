#pragma once

#include "core/ChatModels.h"

#include <utility>

/// Where downloaded originals live: <root>/<sha256>/<file name>.
class FileCache final {
public:
    explicit FileCache(QString root) : m_root(std::move(root)) {}

    [[nodiscard]] QString pathFor(const Attachment& attachment) const;
    [[nodiscard]] bool contains(const Attachment& attachment) const;

    /// A name another computer chose, made safe to create on this one.
    [[nodiscard]] static QString safeName(const QString& name);
    /// By the file extension, which is also what decides the program that opens it: a sender's claim that
    /// "film.exe" is a video must not count.
    [[nodiscard]] static MediaKind kindOf(const QString& name);

private:
    QString m_root;
};
