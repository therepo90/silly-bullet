#include "ui/ChatPage.h"

#include "core/ApiClient.h"
#include "ui/Composer.h"
#include "ui/ConversationView.h"
#include "ui/MediaGallery.h"

#include <QDateTime>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QtConcurrentRun>
#include <utility>

using namespace std::chrono_literals;

namespace {
constexpr auto kSearchDelay = 250ms;
constexpr int kSearchWidth = 170;
} // namespace

ChatPage::ChatPage(ApiClient& api, const QString& deviceId, const QString& email, const QString& cacheFolder,
                   QWidget* parent)
    : QWidget(parent), m_session(api), m_search(api), m_cache(cacheFolder),
      m_status(new QLabel(tr("Connecting…"), this)), m_error(new QLabel(this)), m_editBar(new QWidget(this)),
      m_searchField(new QLineEdit(this)), m_views(new QStackedWidget(this)),
      m_conversation(new ConversationView(deviceId, m_cache, api.network(), m_views)),
      m_matches(new ConversationView(deviceId, m_cache, api.network(), m_views)),
      m_noMatches(new QLabel(m_views)), m_gallery(new MediaGallery(api, m_cache, m_views)),
      m_media(new QPushButton(tr("Media"), this)), m_composer(new Composer(this)) {
    setAcceptDrops(true);
    m_status->setObjectName("muted");
    m_error->setObjectName("error");
    m_error->setWordWrap(true);
    m_error->hide();
    m_searchField->setPlaceholderText(tr("Search"));
    m_searchField->setToolTip(tr("Find messages and files (Ctrl+F)"));
    m_searchField->setClearButtonEnabled(true);
    m_searchField->setMaximumWidth(kSearchWidth);
    m_conversation->setObjectName("conversation");
    m_matches->setObjectName("matches");
    m_noMatches->setObjectName("muted");
    m_noMatches->setAlignment(Qt::AlignCenter);
    m_noMatches->setTextFormat(Qt::PlainText);
    m_noMatches->setWordWrap(true);
    for (QWidget* view : std::initializer_list<QWidget*>{m_conversation, m_matches, m_noMatches, m_gallery})
        m_views->addWidget(view);
    m_searchDelay.setSingleShot(true);
    m_searchDelay.setInterval(kSearchDelay);
    m_media->setObjectName("link");
    m_media->setCheckable(true);
    m_media->setCursor(Qt::PointingHandCursor);
    m_media->setToolTip(tr("All photos and films"));
    auto* logout = new QPushButton(tr("Sign out"), this);
    logout->setObjectName("link");
    logout->setToolTip(tr("Signed in as %1").arg(email));
    logout->setCursor(Qt::PointingHandCursor);
    auto* attach = new QPushButton("+", this);
    attach->setToolTip(tr("Send files"));
    attach->setAccessibleName(tr("Send files"));
    auto* send = new QPushButton(tr("Send"), this);
    send->setObjectName("primary");

    auto* editHint = new QLabel(tr("Editing a message"), m_editBar);
    editHint->setObjectName("muted");
    auto* cancelEdit = new QPushButton(tr("Cancel"), m_editBar);
    cancelEdit->setObjectName("link");
    cancelEdit->setToolTip(tr("Leave the message as it was (Esc)"));
    cancelEdit->setCursor(Qt::PointingHandCursor);
    auto* editLayout = new QHBoxLayout(m_editBar);
    editLayout->setContentsMargins(16, 0, 16, 0);
    editLayout->addWidget(editHint);
    editLayout->addWidget(cancelEdit);
    editLayout->addStretch();
    m_editBar->hide();

    auto* header = new QHBoxLayout;
    header->setContentsMargins(14, 8, 14, 0);
    header->setSpacing(14);
    header->addWidget(m_status);
    header->addWidget(m_searchField, 1);
    header->addStretch();
    header->addWidget(m_media);
    header->addWidget(logout);
    auto* footer = new QHBoxLayout;
    footer->setContentsMargins(14, 0, 14, 14);
    footer->addWidget(attach, 0, Qt::AlignBottom);
    footer->addWidget(m_composer);
    footer->addWidget(send, 0, Qt::AlignBottom);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(header);
    layout->addWidget(m_views, 1);
    layout->addWidget(m_error);
    layout->addWidget(m_editBar);
    layout->addLayout(footer);

    connect(logout, &QPushButton::clicked, this, &ChatPage::logoutRequested);
    connect(attach, &QPushButton::clicked, this, &ChatPage::chooseFiles);
    connect(send, &QPushButton::clicked, m_composer, &Composer::submit);
    connect(m_composer, &Composer::textSubmitted, this, [this](const QString& text) {
        m_error->hide();
        if (m_edited) {
            m_session.edit(*m_edited, text);
            endEdit();
            return;
        }
        showConversation(); // so that the sent message is seen
        m_session.sendText(text);
    });
    connect(m_searchField, &QLineEdit::textChanged, this, [this](const QString& text) {
        // Going back to the conversation needs no waiting.
        if (text.trimmed().isEmpty()) {
            updateSearch();
        } else {
            m_searchDelay.start();
        }
    });
    connect(&m_searchDelay, &QTimer::timeout, this, &ChatPage::updateSearch);
    connect(&m_search, &MessageFinder::found, this, &ChatPage::showFound);
    connect(&m_search, &MessageFinder::olderFound, m_matches, &ConversationView::prepend);
    connect(&m_search, &MessageFinder::failed, this, [this](const QString& reason) {
        m_noMatches->setText(reason);
        m_views->setCurrentWidget(m_noMatches);
    });
    connect(m_matches, &ConversationView::olderWanted, &m_search, &MessageFinder::loadOlder);
    connect(m_matches, &ConversationView::openRequested, this, &ChatPage::openRequested);
    connect(m_media, &QPushButton::clicked, this, &ChatPage::toggleGallery);
    connect(m_gallery, &MediaGallery::openRequested, this, &ChatPage::openRequested);
    auto* find = new QShortcut(QKeySequence::Find, this);
    connect(find, &QShortcut::activated, this, [this] {
        m_searchField->setFocus();
        m_searchField->selectAll();
    });
    auto* leave = new QShortcut(QKeySequence::Cancel, m_searchField, nullptr, nullptr, Qt::WidgetShortcut);
    connect(leave, &QShortcut::activated, this, [this] {
        m_searchField->clear();
        m_composer->setFocus();
    });
    connect(cancelEdit, &QPushButton::clicked, this, &ChatPage::endEdit);
    auto* leaveEdit = new QShortcut(QKeySequence::Cancel, m_composer, nullptr, nullptr, Qt::WidgetShortcut);
    connect(leaveEdit, &QShortcut::activated, this, &ChatPage::endEdit);
    for (const ConversationView* view : {m_conversation, m_matches}) {
        connect(view, &ConversationView::editRequested, this, &ChatPage::beginEdit);
        connect(view, &ConversationView::deleteRequested, this, &ChatPage::askToDelete);
        connect(&m_session, &ChatSession::messageEdited, view, &ConversationView::replace);
        connect(&m_session, &ChatSession::messageDeleted, view, &ConversationView::remove);
    }
    connect(&m_session, &ChatSession::messageDeleted, this, [this](qint64 id) {
        if (m_edited && m_edited->id == id)
            endEdit();
    });
    connect(&m_session, &ChatSession::editFailed, this,
            [this](const Message& attempted, const QString& reason) {
                // The text comes back, unless something else is being edited by now.
                if (!m_edited)
                    beginEdit(attempted);
                showError(reason);
            });
    connect(&m_session, &ChatSession::eraseFailed, this, &ChatPage::showError);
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

void ChatPage::beginEdit(const Message& message) {
    if (!m_edited)
        m_draft = m_composer->toPlainText();
    m_edited = message;
    m_error->hide();
    m_editBar->show();
    m_composer->setPlainText(message.text);
    m_composer->moveCursor(QTextCursor::End);
    m_composer->setFocus();
}

void ChatPage::endEdit() {
    if (!m_edited)
        return;
    m_edited.reset();
    m_editBar->hide();
    m_composer->setPlainText(std::exchange(m_draft, {}));
    m_composer->moveCursor(QTextCursor::End);
}

void ChatPage::askToDelete(const Message& message) {
    auto* question =
        new QMessageBox(QMessageBox::Question, tr("Delete message"),
                        tr("Delete this message on all your devices?"), QMessageBox::Cancel, this);
    const QPushButton* confirm = question->addButton(tr("Delete"), QMessageBox::AcceptRole);
    question->setAttribute(Qt::WA_DeleteOnClose);
    connect(confirm, &QPushButton::clicked, this, [this, id = message.id] { m_session.erase(id); });
    question->open();
}

void ChatPage::showError(const QString& text) {
    m_error->setText(text);
    m_error->show();
}

void ChatPage::updateSearch() {
    m_searchDelay.stop();
    m_media->setChecked(false);
    const QString text = m_searchField->text().trimmed();
    if (text.isEmpty()) {
        m_search.stop();
        m_views->setCurrentWidget(m_conversation);
        m_matches->clear();
    } else {
        m_search.start(MessageFinder::byText(text));
    }
}

void ChatPage::toggleGallery() {
    const bool wanted = m_media->isChecked();
    showConversation();
    if (!wanted)
        return;
    m_media->setChecked(true);
    m_views->setCurrentWidget(m_gallery);
    m_gallery->refresh();
}

void ChatPage::showConversation() {
    m_searchField->clear();
    updateSearch();
}

void ChatPage::showFound(const QList<Message>& messages) {
    m_matches->clear();
    m_matches->prepend(messages);
    m_noMatches->setText(tr("Nothing found for “%1”").arg(m_searchField->text().trimmed()));
    m_views->setCurrentWidget(messages.isEmpty() ? static_cast<QWidget*>(m_noMatches) : m_matches);
}

void ChatPage::sendFiles(const QStringList& paths) {
    showConversation();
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
