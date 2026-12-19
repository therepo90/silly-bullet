#include "ui/MessageRow.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QMenu>
#include <QToolButton>

MessageRow::MessageRow(QFrame* bubble, Side side, QWidget* parent)
    : QWidget(parent), m_menuButton(new QToolButton(this)) {
    auto* menu = new QMenu(m_menuButton);
    connect(menu->addAction(tr("Edit")), &QAction::triggered, this, &MessageRow::editRequested);
    connect(menu->addAction(tr("Delete")), &QAction::triggered, this, &MessageRow::deleteRequested);
    // The mouse may have left the row while the menu was open.
    connect(menu, &QMenu::aboutToHide, this, [this] { m_menuButton->setVisible(underMouse()); });

    m_menuButton->setObjectName("rowMenu");
    m_menuButton->setText("⋯");
    m_menuButton->setToolTip(tr("Edit or delete"));
    m_menuButton->setAccessibleName(tr("Edit or delete"));
    m_menuButton->setCursor(Qt::PointingHandCursor);
    m_menuButton->setPopupMode(QToolButton::InstantPopup);
    m_menuButton->setMenu(menu);
    // Appearing must not move the bubble.
    QSizePolicy policy = m_menuButton->sizePolicy();
    policy.setRetainSizeWhenHidden(true);
    m_menuButton->setSizePolicy(policy);
    m_menuButton->hide();

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    if (side == Side::Right) {
        layout->addStretch(1);
        layout->addWidget(m_menuButton);
        layout->addWidget(bubble);
    } else {
        layout->addWidget(bubble);
        layout->addWidget(m_menuButton);
        layout->addStretch(1);
    }
}

void MessageRow::enterEvent(QEnterEvent* event) {
    QWidget::enterEvent(event);
    m_menuButton->show();
}

void MessageRow::leaveEvent(QEvent* event) {
    QWidget::leaveEvent(event);
    if (!m_menuButton->menu()->isVisible())
        m_menuButton->hide();
}
