#pragma once

#include "core/ChatModels.h"

#include <QWidget>
#include <functional>

class FileCache;
class FileDownload;
class QLabel;
class QNetworkAccessManager;
class QProgressBar;
class QPushButton;

/// A file in a message. Pictures show themselves; a click opens pictures and films in the system's program
/// for them. Anything else can only be saved: the app never runs what somebody sent.
class AttachmentView final : public QWidget {
    Q_OBJECT

public:
    AttachmentView(const Attachment& attachment, const FileCache& cache, QNetworkAccessManager& network,
                   QWidget* parent = nullptr);

protected:
    /// The first paint means the photo has been scrolled into view: only then it is fetched.
    void paintEvent(QPaintEvent* event) override;

signals:
    void openRequested(const QUrl& file);
    /// The preview arrived and changed the height of the message.
    void resized();

private:
    /// Calls `then` with the original file, downloading it first when needed.
    void withFile(std::function<void(const QString& path)> then);
    void showPreview(const QString& path);
    void open();
    void saveAs();

    Attachment m_attachment;
    const FileCache& m_cache;
    QNetworkAccessManager& m_network;
    MediaKind m_kind;
    QPushButton* m_preview;
    QPushButton* m_save;
    QProgressBar* m_progress;
    QLabel* m_error;
    bool m_previewWanted;
    FileDownload* m_download = nullptr;
    QList<std::function<void(const QString& path)>> m_waiting;
};
