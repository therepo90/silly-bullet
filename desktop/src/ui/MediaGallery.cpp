#include "ui/MediaGallery.h"

#include "core/ApiClient.h"
#include "core/FileCache.h"
#include "core/FileDownload.h"
#include "ui/ImageFile.h"
#include "ui/PhotoViewer.h"

#include <QGuiApplication>
#include <QLabel>
#include <QListWidget>
#include <QScreen>
#include <QScrollBar>
#include <QtConcurrentRun>
#include <algorithm>
#include <ranges>

namespace {

constexpr int kTileSide = 150;
constexpr int kGap = 8;
constexpr int kIdRole = Qt::UserRole;
/// Bigger photos are fetched only when clicked.
constexpr qint64 kMaxAutomaticDownload = 30'000'000;
constexpr int kLoadOlderWithin = 400;

} // namespace

MediaGallery::MediaGallery(ApiClient& api, const FileCache& cache, QWidget* parent)
    : QStackedWidget(parent), m_api(api), m_cache(cache), m_finder(api), m_grid(new QListWidget(this)),
      m_viewer(new PhotoViewer(this)), m_notice(new QLabel(this)) {
    m_grid->setObjectName("gallery");
    m_grid->setViewMode(QListView::IconMode);
    m_grid->setResizeMode(QListView::Adjust);
    m_grid->setMovement(QListView::Static);
    m_grid->setUniformItemSizes(true);
    m_grid->setIconSize({kTileSide, kTileSide});
    m_grid->setGridSize({kTileSide + kGap, kTileSide + kGap});
    m_grid->setSelectionMode(QAbstractItemView::SingleSelection);
    m_grid->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_grid->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    m_grid->setTextElideMode(Qt::ElideMiddle);
    m_notice->setObjectName("muted");
    m_notice->setAlignment(Qt::AlignCenter);
    m_notice->setTextFormat(Qt::PlainText);
    m_notice->setWordWrap(true);
    for (QWidget* page : std::initializer_list<QWidget*>{m_grid, m_viewer, m_notice})
        addWidget(page);

    connect(&m_finder, &MessageFinder::found, this, &MediaGallery::showNewest);
    connect(&m_finder, &MessageFinder::olderFound, this, &MediaGallery::addOlder);
    connect(&m_finder, &MessageFinder::failed, this, [this](const QString& reason) {
        if (m_grid->count() > 0)
            return; // scrolling asks again
        m_notice->setText(reason);
        setCurrentWidget(m_notice);
    });
    connect(m_grid, &QListWidget::itemClicked, this, &MediaGallery::open);
    connect(m_grid, &QListWidget::itemActivated, this, &MediaGallery::open);
    const QScrollBar* bar = m_grid->verticalScrollBar();
    connect(bar, &QScrollBar::valueChanged, this, &MediaGallery::loadVisible);
    connect(bar, &QScrollBar::rangeChanged, this, &MediaGallery::loadVisible);
    connect(m_viewer, &PhotoViewer::newerWanted, this, [this] { showNeighbour(-1); });
    connect(m_viewer, &PhotoViewer::olderWanted, this, [this] { showNeighbour(1); });
    connect(m_viewer, &PhotoViewer::closed, this, [this] {
        m_shownId = 0;
        setCurrentWidget(m_grid);
        m_grid->setFocus();
    });
    connect(m_viewer, &PhotoViewer::openWanted, this, [this] {
        const Attachment shown = m_attachments.value(m_shownId);
        if (m_cache.contains(shown))
            emit openRequested(QUrl::fromLocalFile(m_cache.pathFor(shown)));
    });
}

void MediaGallery::refresh() {
    m_grid->clear();
    m_tiles.clear();
    m_attachments.clear();
    m_requested.clear();
    m_shownId = 0;
    m_notice->setText(tr("Loading…"));
    setCurrentWidget(m_notice);
    m_finder.start(MessageFinder::media());
}

void MediaGallery::showNewest(const QList<Message>& messages) {
    addOlder(messages);
    m_notice->setText(tr("No photos or films yet"));
    setCurrentWidget(m_grid->count() > 0 ? static_cast<QWidget*>(m_grid) : m_notice);
    m_grid->setFocus();
}

void MediaGallery::addOlder(const QList<Message>& messages) {
    // Pages come oldest first; the gallery starts with the newest.
    for (const Message& message : messages | std::views::reverse) {
        if (!message.attachment || FileCache::kindOf(message.attachment->name) == MediaKind::File)
            continue;
        const bool film = FileCache::kindOf(message.attachment->name) == MediaKind::Video;
        const QString name = message.attachment->name;
        auto* tile = new QListWidgetItem(film ? "▶ " + name : name, m_grid);
        tile->setData(kIdRole, message.id);
        tile->setTextAlignment(Qt::AlignCenter);
        tile->setSizeHint({kTileSide, kTileSide});
        tile->setToolTip(name + u'\n' + message.createdAt.toLocalTime().toString("yyyy-MM-dd HH:mm"));
        m_tiles.insert(message.id, tile);
        m_attachments.insert(message.id, *message.attachment);
    }
    // After the grid has laid the new tiles out.
    QMetaObject::invokeMethod(this, &MediaGallery::loadVisible, Qt::QueuedConnection);
}

void MediaGallery::resizeEvent(QResizeEvent* event) {
    QStackedWidget::resizeEvent(event);
    QMetaObject::invokeMethod(this, &MediaGallery::loadVisible, Qt::QueuedConnection);
}

void MediaGallery::loadVisible() {
    if (!m_grid->isVisible())
        return;
    const QScrollBar* bar = m_grid->verticalScrollBar();
    if (bar->maximum() - bar->value() < kLoadOlderWithin)
        m_finder.loadOlder();
    const QRect screen = m_grid->viewport()->rect();
    for (int row = 0; row < m_grid->count(); ++row) {
        QListWidgetItem* tile = m_grid->item(row);
        if (m_grid->visualItemRect(tile).intersects(screen))
            loadTile(tile);
    }
}

void MediaGallery::loadTile(QListWidgetItem* tile) {
    const qint64 id = tile->data(kIdRole).toLongLong();
    const Attachment attachment = attachmentOf(tile);
    const bool photo = FileCache::kindOf(attachment.name) == MediaKind::Image;
    if (!photo || m_requested.contains(id) ||
        (attachment.size > kMaxAutomaticDownload && !m_cache.contains(attachment))) {
        return;
    }
    m_requested.insert(id);
    const qreal ratio = devicePixelRatioF();
    const auto show = [this, id, ratio](const QString& path) {
        QtConcurrent::run(&ImageFile::readSquare, path, qRound(kTileSide * ratio))
            .then(this, [this, id, ratio](const QImage& image) {
                QListWidgetItem* loaded = m_tiles.value(id);
                if (!loaded || image.isNull())
                    return; // keeps showing the name
                QPixmap pixmap = QPixmap::fromImage(image);
                pixmap.setDevicePixelRatio(ratio);
                loaded->setIcon(pixmap);
                loaded->setText({});
            });
    };
    fetch(attachment, show, [this, id](const QString&) { m_requested.remove(id); });
}

void MediaGallery::open(QListWidgetItem* tile) {
    const Attachment attachment = attachmentOf(tile);
    if (FileCache::kindOf(attachment.name) == MediaKind::Image) {
        showPhoto(tile);
        return;
    }
    const qint64 id = tile->data(kIdRole).toLongLong();
    if (m_requested.contains(id))
        return; // already on its way
    m_requested.insert(id);
    const QString text = tile->text();
    tile->setText(tr("Loading…"));
    const auto restore = [this, id, text] {
        m_requested.remove(id);
        if (QListWidgetItem* film = m_tiles.value(id))
            film->setText(text);
    };
    fetch(
        attachment,
        [this, restore](const QString& path) {
            restore();
            emit openRequested(QUrl::fromLocalFile(path));
        },
        [restore](const QString&) { restore(); });
}

void MediaGallery::showPhoto(QListWidgetItem* tile) {
    const qint64 id = tile->data(kIdRole).toLongLong();
    const Attachment attachment = attachmentOf(tile);
    m_shownId = id;
    m_grid->setCurrentItem(tile);
    m_viewer->showLoading(attachment.name);
    setCurrentWidget(m_viewer);
    m_viewer->setFocus();

    const QSize screen = QGuiApplication::primaryScreen()->size() * devicePixelRatioF();
    const int side = std::max(screen.width(), screen.height());
    const auto show = [this, id, side](const QString& path) {
        QtConcurrent::run(&ImageFile::readFitting, path, side).then(this, [this, id](const QImage& image) {
            if (id != m_shownId)
                return; // the user has moved on
            if (image.isNull()) {
                m_viewer->showError(tr("This app cannot show this kind of picture. Try Open."));
            } else {
                m_viewer->showPhoto(image);
            }
        });
    };
    fetch(attachment, show, [this, id](const QString& reason) {
        if (id == m_shownId)
            m_viewer->showError(reason);
    });
}

void MediaGallery::showNeighbour(int step) {
    const QListWidgetItem* shown = m_tiles.value(m_shownId);
    if (!shown)
        return;
    for (int row = m_grid->row(shown) + step; row >= 0 && row < m_grid->count(); row += step) {
        if (FileCache::kindOf(attachmentOf(m_grid->item(row)).name) == MediaKind::Image) {
            showPhoto(m_grid->item(row));
            return;
        }
    }
    if (step > 0)
        m_finder.loadOlder(); // the next press finds them
}

void MediaGallery::fetch(const Attachment& attachment, const std::function<void(const QString&)>& done,
                         const std::function<void(const QString&)>& failed) {
    if (m_cache.contains(attachment)) {
        done(m_cache.pathFor(attachment));
        return;
    }
    auto* download = new FileDownload(m_api.network(), attachment, m_cache.pathFor(attachment), {}, this);
    connect(download, &FileDownload::finished, this, [download, done](const QString& path) {
        download->deleteLater();
        done(path);
    });
    connect(download, &FileDownload::failed, this, [download, failed](const QString& reason) {
        download->deleteLater();
        failed(reason);
    });
    download->start();
}

Attachment MediaGallery::attachmentOf(const QListWidgetItem* tile) const {
    return m_attachments.value(tile->data(kIdRole).toLongLong());
}
