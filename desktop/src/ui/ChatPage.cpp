#include "ui/ChatPage.h"

#include "core/ApiClient.h"
#include "ui/Composer.h"
#include "ui/ConversationView.h"

#include <QDateTime>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMimeData>
#include <QPushButton>
#include <QVBoxLayout>
#include <QtConcurrentRun>

ChatPage::ChatPage(ApiClient& api, const QString& deviceId, const QString& email, const QString& cacheFolder,
                   QWidget* parent)
    : QWidget(parent), m_session(api), m_cache(cacheFolder), m_status(new QLabel(tr("Connecting…"), this)),
      m_error(new QLabel(this)), m_conversation(new ConversationView(deviceId, m_cache, api.network(), this)),
      m_composer(new Composer(this)) {
    setAcceptDrops(true);
    m_status->setObjectName("muted");
    m_error->setObjectName("error");
    m_error->setWordWrap(true);
    m_error->hide();
    auto* account = new QLabel(email, this);
    account->setObjectName("muted");
    account->setTextFormat(Qt::PlainText);
    auto* logout = new QPushButton(tr("Sign out"), this);
    logout->setObjectName("link");
    logout->setCursor(Qt::PointingHandCursor);
    auto* attach = new QPushButton("+", this);
    attach->setToolTip(tr("Send files"));
    attach->setAccessibleName(tr("Send files"));
    auto* send = new QPushButton(tr("Send"), this);
    send->setObjectName("primary");

    auto* header = new QHBoxLayout;
    header->setContentsMargins(14, 8, 14, 0);
    header->setSpacing(14);
    header->addWidget(m_status);
    header->addStretch();
    header->addWidget(account);
    header->addWidget(logout);
    auto* footer = new QHBoxLayout;
    footer->setContentsMargins(14, 0, 14, 14);
    footer->addWidget(attach, 0, Qt::AlignBottom);
    footer->addWidget(m_composer);
    footer->addWidget(send, 0, Qt::AlignBottom);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(header);
    layout->addWidget(m_conversation, 1);
    layout->addWidget(m_error);
    layout->addLayout(footer);

    connect(logout, &QPushButton::clicked, this, &ChatPage::logoutRequested);
    connect(attach, &QPushButton::clicked, this, &ChatPage::chooseFiles);
    connect(send, &QPushButton::clicked, m_composer, &Composer::submit);
    connect(m_composer, &Composer::textSubmitted, &m_session, &ChatSession::sendText);
    connect(m_composer, &Composer::filesPasted, this, &ChatPage::sendFiles);
    connect(m_composer, &Composer::imagePasted, this, &ChatPage::sendImage);

    connect(&m_session, &ChatSession::historyLoaded, m_conversation, &ConversationView::prepend);
    connect(&m_session, &ChatSession::messageReceived, m_conversation, &ConversationView::append);
    connect(&m_session, &ChatSession::messageReceived, this, &ChatPage::messageReceived);
    connect(&m_session, &ChatSession::outgoingChanged, m_conversation, &ConversationView::showOutgoing);
    connect(&m_session, &ChatSession::outgoingRemoved, m_conversation, &ConversationView::removeOutgoing);
    connect(&m_session, &ChatSession::connectedChanged, this,
            [this](bool connected) { m_status->setText(connected ? tr("Connected") : tr("Reconnecting…")); });
    connect(m_conversation, &ConversationView::olderWanted, &m_session, &ChatSession::loadOlder);
    connect(m_conversation, &ConversationView::retryRequested, &m_session, &ChatSession::retry);
    connect(m_conversation, &ConversationView::discardRequested, &m_session, &ChatSession::discard);
    connect(m_conversation, &ConversationView::openRequested, this, &ChatPage::openRequested);
    setFocusProxy(m_composer);
}

void ChatPage::start() {
    m_session.start();
}

void ChatPage::sendFiles(const QStringList& paths) {
    QStringList folders;
    for (const QString& path : paths) {
        if (QFileInfo(path).isDir()) {
            folders.append(QFileInfo(path).fileName());
        } else {
            m_session.sendFile(path);
        }
    }
    m_error->setText(tr("Folders cannot be sent: %1").arg(folders.join(", ")));
    m_error->setVisible(!folders.isEmpty());
}

void ChatPage::sendImage(const QImage& image) {
    // PNG keeps every pixel of the picture.
    const QString path =
        m_pasted.filePath(QDateTime::currentDateTime().toString("'pasted-'yyyyMMdd-HHmmss-zzz'.png'"));
    QtConcurrent::run([image, path] { return image.save(path, "PNG"); }).then(this, [this, path](bool saved) {
        m_error->setText(tr("The pasted picture could not be read"));
        m_error->setVisible(!saved);
        if (saved)
            m_session.sendFile(path);
    });
}

void ChatPage::chooseFiles() {
    sendFiles(QFileDialog::getOpenFileNames(this, tr("Send files")));
}

void ChatPage::dragEnterEvent(QDragEnterEvent* event) {
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void ChatPage::dropEvent(QDropEvent* event) {
    QStringList paths;
    for (const QUrl& url : event->mimeData()->urls()) {
        if (url.isLocalFile())
            paths.append(url.toLocalFile());
    }
    if (paths.isEmpty())
        return;
    event->acceptProposedAction();
    sendFiles(paths);
}
