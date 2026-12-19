#include "ui/Theme.h"

#include <QFont>
#include <QPainter>
#include <QPainterPath>

namespace {

/// The icon is drawn on a grid of this many units.
constexpr double kIconUnits = 64.0;
/// Upwards, as "silly" is written on the icon of SillyNotes.
constexpr double kSlant = -20;

QImage transparent(int side) {
    QImage image(side, side, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    return image;
}

/// "silly" by hand, as an outline: the same shape at every size, and no text engine needed by the icon
/// exporter.
QPainterPath lettering() {
    QFont font;
    font.setFamilies({"Segoe Script", "Snell Roundhand", "Brush Script MT"});
    font.setPixelSize(100);
    font.setBold(true);
    font.setItalic(true);
    QPainterPath word;
    word.setFillRule(Qt::WindingFill); // the letters overlap where they join
    word.addText(0, 0, font, "silly");
    return word;
}

/// The word, and under it a bullet flying the same way.
void drawMark(QPainter& painter) {
    painter.save();
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0x14, 0x16, 0x1a));

    const QPainterPath word = lettering();
    const QRectF bounds = word.boundingRect();
    const double scale = 46 / bounds.width();
    painter.translate(31, 27);
    painter.rotate(kSlant);
    painter.save();
    painter.scale(scale, scale);
    painter.translate(-bounds.center());
    painter.drawPath(word);
    painter.restore();

    QPainterPath bullet;
    bullet.moveTo(2, 14.5);
    bullet.lineTo(11, 14.5);
    bullet.quadTo(19, 15, 21.5, 19);
    bullet.quadTo(19, 23, 11, 23.5);
    bullet.lineTo(2, 23.5);
    bullet.closeSubpath();
    painter.drawPath(bullet);
    painter.drawRoundedRect(QRectF(-11, 15.5, 10, 2.4), 1.2, 1.2);
    painter.drawRoundedRect(QRectF(-7, 20.2, 6, 2.4), 1.2, 1.2);
    painter.restore();
}

} // namespace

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
QToolButton#rowMenu { background: transparent; border: none; border-radius: 8px; color: #9aa0a6; font-size: 18px; padding: 2px 8px; }
QToolButton#rowMenu:hover, QToolButton#rowMenu:open { background: #262a31; color: #e8eaed; }
QToolButton#rowMenu::menu-indicator { image: none; }
QMenu { background: #262a31; border: 1px solid #3a3f48; padding: 4px; }
QMenu::item { background: transparent; padding: 7px 24px; border-radius: 4px; }
QMenu::item:selected { background: #3a3f48; }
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
    QImage image = transparent(side);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(side / kIconUnits, side / kIconUnits);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0x5f, 0xd3, 0x8d));
    painter.drawRoundedRect(QRectF(2, 2, 60, 60), 14, 14);
    drawMark(painter);
    return image;
}

QImage Theme::appMark(int side) {
    QImage image = transparent(side);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(side / kIconUnits, side / kIconUnits);
    drawMark(painter);
    return image;
}
