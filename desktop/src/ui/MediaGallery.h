#pragma once

#include "core/MessageFinder.h"

#include <QHash>
#include <QSet>
#include <QStackedWidget>
#include <functional>

class FileCache;
class PhotoViewer;
class QLabel;
class QListWidget;
class QListWidgetItem;

/// All photos and films ever sent, newest first. A click shows a photo here, a film in the system's player.
/// Only the tiles on screen fetch their files.
class MediaGallery final : public QStackedWidget {
    Q_OBJECT

public:
    MediaGallery(ApiClient& api, const FileCache& cache, QWidget* parent = nullptr);

    /// Starts again with the newest ones.
    void refresh();

signals:
    void openRequested(const QUrl& file);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void showNewest(const QList<Message>& messages);
    void addOlder(const QList<Message>& messages);
    void loadVisible();
    void loadTile(QListWidgetItem* tile);
    void open(QListWidgetItem* tile);
    void showPhoto(QListWidgetItem* tile);
    /// The nearest photo in this direction, skipping films.
    void showNeighbour(int step);
    /// Calls `done` with the original file, fetched when it is not on this computer yet, or `failed` with a
    /// reason.
    void fetch(const Attachment& attachment, const std::function<void(const QString& path)>& done,
               const std::function<void(const QString& reason)>& failed);
    [[nodiscard]] Attachment attachmentOf(const QListWidgetItem* tile) const;

    ApiClient& m_api;
    const FileCache& m_cache;
    MessageFinder m_finder;
    QListWidget* m_grid;
    PhotoViewer* m_viewer;
    QLabel* m_notice;
    QHash<qint64, Attachment> m_attachments;
    /// By message id; answers look their tile up here, because a refresh may have removed it.
    QHash<qint64, QListWidgetItem*> m_tiles;
    QSet<qint64> m_requested;
    /// The message whose photo is shown big.
    qint64 m_shownId = 0;
};
