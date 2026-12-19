#pragma once

#include <QImage>
#include <QString>

/// The look of the app: one dark style sheet and the icon, drawn in code.
class Theme final {
public:
    static QString styleSheet();
    static QImage appIcon(int side);
    /// Only the drawing, without the green square: Android puts it on a background of any shape.
    static QImage appMark(int side);
};
