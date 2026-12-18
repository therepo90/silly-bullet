#include "ui/MessageText.h"

#include "core/LinkText.h"

#include <QTextOption>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <memory>

MessageText::MessageText(const QString& text, QWidget* parent) : QTextBrowser(parent) {
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    setOpenLinks(false);
    document()->setDocumentMargin(0);
    document()->setDefaultStyleSheet("a { color: #8fd8ff; }");
    setHtml(LinkText::toHtml(text));
}

void MessageText::fitInto(int maxWidth) {
    ensurePolished();
    // Measured on a copy: the widget lays its own document out to its current width whenever it changes.
    const std::unique_ptr<QTextDocument> copy(document()->clone());
    copy->setDefaultFont(font());
    copy->setDefaultTextOption(document()->defaultTextOption());
    copy->setTextWidth(-1);
    const int width = std::min(static_cast<int>(std::ceil(copy->idealWidth())) + 1, maxWidth);
    copy->setTextWidth(width);
    setFixedSize(width, static_cast<int>(std::ceil(copy->size().height())));
}

void MessageText::wheelEvent(QWheelEvent* event) {
    event->ignore();
}
