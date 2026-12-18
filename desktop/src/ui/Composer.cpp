#include "ui/Composer.h"

#include <QImage>
#include <QKeyEvent>
#include <QMimeData>
#include <QUrl>
#include <algorithm>

namespace {

constexpr int kMaxLines = 8;
constexpr int kVerticalPadding = 24;

QStringList localFiles(const QMimeData* source) {
    QStringList paths;
    for (const QUrl& url : source->urls()) {
        if (url.isLocalFile())
            paths.append(url.toLocalFile());
    }
    return paths;
}

} // namespace

Composer::Composer(QWidget* parent) : QPlainTextEdit(parent) {
    setPlaceholderText(tr("Write a message, or drop files here"));
    setTabChangesFocus(true);
    setAcceptDrops(false); // the whole chat takes drops
    connect(this, &QPlainTextEdit::textChanged, this, &Composer::fitHeight);
    fitHeight();
}

void Composer::submit() {
    const QString text = toPlainText();
    if (text.trimmed().isEmpty())
        return;
    clear();
    emit textSubmitted(text);
}

void Composer::keyPressEvent(QKeyEvent* event) {
    const bool enter = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter;
    if (enter && !(event->modifiers() & Qt::ShiftModifier)) {
        submit();
        return;
    }
    QPlainTextEdit::keyPressEvent(event);
}

void Composer::resizeEvent(QResizeEvent* event) {
    QPlainTextEdit::resizeEvent(event);
    fitHeight();
}

bool Composer::canInsertFromMimeData(const QMimeData* source) const {
    return source->hasImage() || !localFiles(source).isEmpty() ||
           QPlainTextEdit::canInsertFromMimeData(source);
}

void Composer::insertFromMimeData(const QMimeData* source) {
    // Files first: a file copied in Explorer may come with its icon as a picture. Text before a picture:
    // a copied spreadsheet cell comes with both.
    if (const QStringList paths = localFiles(source); !paths.isEmpty()) {
        emit filesPasted(paths);
    } else if (source->hasImage() && !source->hasText()) {
        emit imagePasted(qvariant_cast<QImage>(source->imageData()));
    } else {
        QPlainTextEdit::insertFromMimeData(source);
    }
}

void Composer::fitHeight() {
    // For a plain text document the height is counted in lines.
    const int lines = std::clamp(static_cast<int>(document()->size().height()), 1, kMaxLines);
    setFixedHeight(lines * fontMetrics().lineSpacing() + kVerticalPadding);
}
