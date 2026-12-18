#include "ui/Theme.h"

#include <QPainter>
#include <QPainterPath>

QString Theme::styleSheet() {
    return QStringLiteral(R"(
QWidget { background: #14161a; color: #e8eaed; font-size: 14px; }
QLabel, QTextBrowser { background: transparent; }
QToolTip { background: #262a31; color: #e8eaed; border: 1px solid #3a3f48; }
QLabel#title { font-size: 30px; font-weight: 600; }
QLabel#muted, QLabel#meta { color: #9aa0a6; }
QLabel#meta { font-size: 11px; }
QLabel#error { color: #ff8a80; }
QPushButton { background: #262a31; border: none; border-radius: 8px; padding: 8px 14px; }
QPushButton:hover { background: #323741; }
QPushButton:focus { outline: none; border: 1px solid #5fd38d; }
QPushButton:disabled { color: #6b7078; }
QPushButton#primary { background: #5fd38d; color: #0e1511; font-weight: 600; }
QPushButton#primary:hover { background: #78e0a2; }
QPushButton#link { background: transparent; color: #9fdcb8; padding: 2px 0; text-align: left; }
QPushButton#link:hover { text-decoration: underline; }
QFrame#ownBubble QPushButton#media, QFrame#otherBubble QPushButton#media { background: #14161a; }
QPushButton#preview { background: transparent; padding: 0; }
QFrame#ownBubble { background: #21402f; border-radius: 12px; }
QFrame#otherBubble { background: #23272e; border-radius: 12px; }
QFrame#ownBubble QWidget, QFrame#otherBubble QWidget { background: transparent; }
QPlainTextEdit, QLineEdit { background: #1d2025; border: 1px solid #30353d; border-radius: 10px; padding: 6px 8px; }
QPlainTextEdit:focus, QLineEdit:focus { border-color: #5fd38d; }
QFrame QProgressBar, QFrame#ownBubble QProgressBar { background: #14161a; border: none; border-radius: 3px; max-height: 6px; }
QProgressBar::chunk { background: #5fd38d; border-radius: 3px; }
QListWidget#gallery { border: none; outline: none; padding: 10px; }
QListWidget#gallery::item { background: #1d2025; border: 2px solid transparent; color: #9aa0a6; }
QListWidget#gallery::item:hover, QListWidget#gallery::item:selected { border-color: #5fd38d; }
QPushButton#link:checked { color: #ffffff; font-weight: 600; }
QScrollArea { border: none; }
QScrollBar:vertical { background: transparent; width: 10px; }
QScrollBar::handle:vertical { background: #3a3f48; border-radius: 5px; min-height: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
)");
}

QImage Theme::appIcon(int side) {
    QImage image(side, side, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(side / 64.0, side / 64.0);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0x5f, 0xd3, 0x8d));
    painter.drawRoundedRect(QRectF(2, 2, 60, 60), 14, 14);

    // A bullet flying to the right, with two speed lines.
    QPainterPath bullet;
    bullet.moveTo(24, 22);
    bullet.lineTo(37, 22);
    bullet.quadTo(50, 23, 54, 32);
    bullet.quadTo(50, 41, 37, 42);
    bullet.lineTo(24, 42);
    bullet.closeSubpath();
    painter.setBrush(QColor(0x14, 0x16, 0x1a));
    painter.drawPath(bullet);
    painter.drawRoundedRect(QRectF(9, 25, 11, 4), 2, 2);
    painter.drawRoundedRect(QRectF(13, 35, 7, 4), 2, 2);
    return image;
}
