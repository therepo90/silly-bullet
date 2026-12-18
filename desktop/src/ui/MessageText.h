#pragma once

#include <QTextBrowser>

/// The text of a message: selectable, links clickable, exactly as big as it needs to be.
class MessageText final : public QTextBrowser {
    Q_OBJECT

public:
    explicit MessageText(const QString& text, QWidget* parent = nullptr);

    void fitInto(int maxWidth);

protected:
    /// The conversation scrolls, not the message.
    void wheelEvent(QWheelEvent* event) override;
};
