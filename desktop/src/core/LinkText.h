#pragma once

#include <QString>

/// Turns a plain message into HTML that shows exactly the same characters, with web addresses clickable.
class LinkText final {
public:
    [[nodiscard]] static QString toHtml(const QString& text);
};
