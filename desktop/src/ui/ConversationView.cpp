#include "ui/ConversationView.h"

#include "ui/AttachmentView.h"
#include "ui/MessageRow.h"
#include "ui/MessageText.h"

#include <QFileInfo>
#include <QLabel>
#include <QLocale>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollBar>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>
#include <utility>

namespace {

constexpr int kBottomTolerance = 40;
constexpr int kLoadOlderBelow = 200;
constexpr int kProgressSteps = 1000;
constexpr double kBubbleShare = 0.72;

QString timeText(const QDateTime& utc) {
    const QDateTime local = utc.toLocalTime();
    const bool today = local.date() == QDate::currentDate();
    return local.toString(today ? "HH:mm" : "yyyy-MM-dd HH:mm");
}

QLabel* createMeta(const QString& text) {
    auto* label = new QLabel(text);
    label->setObjectName("meta");
    label->setTextFormat(Qt::PlainText);
    return label;
}

} // namespace

ConversationView::ConversationView(QString ownDeviceId, const FileCache& cache,
                                   QNetworkAccessManager& network, QWidget* parent)
    : QScrollArea(parent), m_ownDeviceId(std::move(ownDeviceId)), m_cache(cache), m_network(network) {
    auto* content = new QWidget;
    m_rows = new QVBoxLayout(content);
    m_rows->setContentsMargins(14, 12, 14, 12);
    m_rows->setSpacing(8);
    m_rows->addStretch(1); // few messages sit at the bottom
    setWidget(content);
    setWidgetResizable(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // A bar that comes and goes changes the width, which wraps the text anew and can hide the bar again.
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);

    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int value) {
        m_distanceFromBottom = verticalScrollBar()->maximum() - value;
        m_atBottom = m_distanceFromBottom <= kBottomTolerance;
        if (value < kLoadOlderBelow && verticalScrollBar()->maximum() > 0)
            emit olderWanted();
    });
    connect(verticalScrollBar(), &QScrollBar::rangeChanged, this, &ConversationView::keepPosition);
}

/// New rows and arriving pictures change the height; what the user reads must not jump.
void ConversationView::keepPosition() {
    QScrollBar* bar = verticalScrollBar();
    bar->setValue(m_atBottom ? bar->maximum() : bar->maximum() - m_distanceFromBottom);
}

void ConversationView::prepend(const QList<Message>& messages) {
    int index = 1; // after the stretch
    for (const Message& message : messages)
        m_rows->insertWidget(index++, createRow(message));
}

void ConversationView::append(const Message& message) {
    // While the user reads older messages, growing at the bottom means being further from it.
    const bool reading = !m_atBottom;
    QWidget* row = createRow(message);
    m_rows->insertWidget(m_rows->count() - static_cast<int>(m_outgoing.size()), row);
    if (reading)
        m_distanceFromBottom += row->sizeHint().height() + m_rows->spacing();
}

void ConversationView::replace(const Message& message) {
    MessageRow* row = m_messages.value(message.id);
    if (!row)
        return;
    const std::unique_ptr<QLayoutItem> replaced(m_rows->replaceWidget(row, createRow(message)));
    row->hide();
    row->deleteLater();
}

void ConversationView::remove(qint64 id) {
    MessageRow* row = m_messages.take(id);
    if (!row)
        return;
    m_rows->removeWidget(row);
    row->hide();
    row->deleteLater();
}

void ConversationView::clear() {
    // The stretch at the top stays.
    while (m_rows->count() > 1) {
        const std::unique_ptr<QLayoutItem> item(m_rows->takeAt(1));
        item->widget()->hide();
        item->widget()->deleteLater();
    }
    m_messages.clear();
    m_outgoing.clear();
    m_atBottom = true;
}

void ConversationView::showOutgoing(const Outgoing& outgoing) {
    QWidget*& row = m_outgoing[outgoing.clientId];
    auto* progress = row ? row->findChild<QProgressBar*>() : nullptr;
    if (progress && outgoing.error.isEmpty()) {
        if (outgoing.totalBytes > 0) {
            progress->setValue(static_cast<int>(outgoing.sentBytes * kProgressSteps / outgoing.totalBytes));
        }
        return;
    }
    QWidget* replacement = createOutgoingRow(outgoing);
    if (row) {
        const std::unique_ptr<QLayoutItem> replaced(m_rows->replaceWidget(row, replacement));
        row->deleteLater();
    } else {
        m_rows->addWidget(replacement);
        m_atBottom = true; // the user has just sent it and wants to see it
    }
    row = replacement;
}

void ConversationView::removeOutgoing(const QString& clientId) {
    QWidget* row = m_outgoing.take(clientId);
    if (!row)
        return;
    m_rows->removeWidget(row);
    row->hide();
    row->deleteLater();
}

QFrame* ConversationView::createBubble(Sender sender) {
    auto* bubble = new QFrame(widget());
    bubble->setObjectName(sender == Sender::ThisDevice ? "ownBubble" : "otherBubble");
    auto* layout = new QVBoxLayout(bubble);
    layout->setContentsMargins(12, 9, 12, 8);
    layout->setSpacing(5);
    return bubble;
}

MessageRow* ConversationView::createRow(const Message& message) {
    const Sender sender = message.deviceId == m_ownDeviceId ? Sender::ThisDevice : Sender::OtherDevice;
    QFrame* bubble = createBubble(sender);
    if (message.attachment) {
        auto* view = new AttachmentView(*message.attachment, m_cache, m_network, bubble);
        connect(view, &AttachmentView::openRequested, this, &ConversationView::openRequested);
        bubble->layout()->addWidget(view);
    }
    if (!message.text.isEmpty())
        bubble->layout()->addWidget(createText(message.text, bubble));
    const QString time =
        timeText(message.createdAt) + (message.editedAt.isValid() ? tr(", edited") : QString());
    bubble->layout()->addWidget(
        createMeta(sender == Sender::ThisDevice ? time : message.deviceName + u", " + time));
    auto* row = new MessageRow(
        bubble, sender == Sender::ThisDevice ? MessageRow::Side::Right : MessageRow::Side::Left, widget());
    connect(row, &MessageRow::editRequested, this, [this, message] { emit editRequested(message); });
    connect(row, &MessageRow::deleteRequested, this, [this, message] { emit deleteRequested(message); });
    m_messages.insert(message.id, row);
    return row;
}

QWidget* ConversationView::createOutgoingRow(const Outgoing& outgoing) {
    QFrame* bubble = createBubble(Sender::ThisDevice);
    const bool isFile = !outgoing.filePath.isEmpty();
    const QString text = isFile ? QFileInfo(outgoing.filePath).fileName() : outgoing.text;
    bubble->layout()->addWidget(createText(text, bubble));
    if (outgoing.error.isEmpty() && isFile) {
        auto* progress = new QProgressBar;
        progress->setRange(0, kProgressSteps);
        progress->setTextVisible(false);
        progress->setMinimumWidth(200);
        bubble->layout()->addWidget(progress);
    }
    if (outgoing.error.isEmpty()) {
        bubble->layout()->addWidget(
            createMeta(isFile ? tr("Sending · %1").arg(QLocale::c().formattedDataSize(outgoing.totalBytes))
                              : tr("Sending…")));
    } else {
        auto* error = new QLabel(outgoing.error);
        error->setObjectName("error");
        error->setTextFormat(Qt::PlainText);
        error->setWordWrap(true);
        bubble->layout()->addWidget(error);
    }

    auto* actionBar = new QWidget(bubble);
    auto* actions = new QHBoxLayout(actionBar);
    actions->setContentsMargins(0, 0, 0, 0);
    const auto addAction = [&](const QString& label, auto signal) {
        auto* button = new QPushButton(label);
        button->setObjectName("link");
        button->setCursor(Qt::PointingHandCursor);
        connect(button, &QPushButton::clicked, this,
                [this, signal, id = outgoing.clientId] { (this->*signal)(id); });
        actions->addWidget(button);
    };
    if (!outgoing.error.isEmpty())
        addAction(tr("Try again"), &ConversationView::retryRequested);
    if (!outgoing.error.isEmpty() || isFile)
        addAction(tr("Cancel"), &ConversationView::discardRequested);
    actions->setSpacing(16);
    actions->addStretch();
    bubble->layout()->addWidget(actionBar);
    return wrap(bubble, Sender::ThisDevice);
}

QWidget* ConversationView::wrap(QFrame* bubble, Sender sender) {
    auto* row = new QWidget(widget());
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    if (sender == Sender::ThisDevice)
        layout->addStretch(1);
    layout->addWidget(bubble);
    if (sender == Sender::OtherDevice)
        layout->addStretch(1);
    return row;
}

MessageText* ConversationView::createText(const QString& text, QWidget* parent) {
    auto* widget = new MessageText(text, parent);
    connect(widget, &QTextBrowser::anchorClicked, this, &ConversationView::openRequested);
    widget->fitInto(textWidth());
    return widget;
}

int ConversationView::textWidth() const {
    return std::max(160, static_cast<int>(viewport()->width() * kBubbleShare));
}

void ConversationView::resizeEvent(QResizeEvent* event) {
    QScrollArea::resizeEvent(event);
    for (MessageText* text : widget()->findChildren<MessageText*>())
        text->fitInto(textWidth());
    keepPosition();
}
