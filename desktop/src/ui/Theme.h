#pragma once

#include <QImage>
#include <QString>

/// The look of the app: one dark style sheet and the icon, drawn in code.
class Theme final {
public:
    static QString styleSheet();
    static QImage appIcon(int side);
};
