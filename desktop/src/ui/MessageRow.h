#pragma once

#include <QWidget>

class QFrame;
class QToolButton;

/// A bubble at one edge of the conversation, with a "⋯" menu beside it that appears under the mouse.
class MessageRow final : public QWidget {
    Q_OBJECT

public:
    enum class Side { Left, Right };

    MessageRow(QFrame* bubble, Side side, QWidget* parent = nullptr);

signals:
    void editRequested();
    void deleteRequested();

protected:
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    QToolButton* m_menuButton;
};
