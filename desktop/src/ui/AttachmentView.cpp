#include "ui/AttachmentView.h"

#include "core/FileCache.h"
#include "core/FileDownload.h"

#include <QFileDialog>
#include <QImageReader>
#include <QLabel>
#include <QLocale>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <QtConcurrentRun>

namespace {

constexpr int kPreviewSide = 340;
constexpr int kProgressSteps = 1000;
constexpr qint64 kMaxAutomaticDownload = 30'000'000;

QImage readPreview(const QString& path, int side) {
    QImageReader reader(path);
    reader.setAutoTransform(true); // phone photos are stored rotated
    const QSize size = reader.size();
    if (size.isValid() && (size.width() > side || size.height() > side)) {
        reader.setScaledSize(size.scaled(side, side, Qt::KeepAspectRatio));
    }
    return reader.read();
}

} // namespace

AttachmentView::AttachmentView(const Attachment& attachment, const FileCache& cache,
                               QNetworkAccessManager& network, QWidget* parent)
    : QWidget(parent), m_attachment(attachment), m_cache(cache), m_network(network),
      m_kind(FileCache::kindOf(attachment.name)), m_preview(new QPushButton(this)),
      m_save(new QPushButton(this)), m_progress(new QProgressBar(this)), m_error(new QLabel(this)) {
    const QString shortName = fontMetrics().elidedText(attachment.name, Qt::ElideMiddle, kPreviewSide - 60);
    m_preview->setObjectName("media");
    m_preview->setText(m_kind == MediaKind::Video ? QString("▶  %1").arg(shortName) : shortName);
    m_preview->setToolTip(m_kind == MediaKind::File ? tr("Save as…") : tr("Open"));
    m_preview->setCursor(Qt::PointingHandCursor);
    m_save->setObjectName("link");
    m_save->setText(tr("Save original · %1").arg(QLocale::c().formattedDataSize(attachment.size)));
    m_save->setCursor(Qt::PointingHandCursor);
    m_progress->setRange(0, kProgressSteps);
    m_progress->setTextVisible(false);
    m_progress->hide();
    m_error->setObjectName("error");
    m_error->setWordWrap(true);
    m_error->hide();

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    layout->addWidget(m_preview, 0, Qt::AlignLeft);
    layout->addWidget(m_progress);
    layout->addWidget(m_error);
    layout->addWidget(m_save, 0, Qt::AlignLeft);

    connect(m_preview, &QPushButton::clicked, this,
            [this] { m_kind == MediaKind::File ? saveAs() : open(); });
    connect(m_save, &QPushButton::clicked, this, &AttachmentView::saveAs);

    if (m_kind == MediaKind::Image &&
        (attachment.size <= kMaxAutomaticDownload || cache.contains(attachment))) {
        withFile([this](const QString& path) { showPreview(path); });
    }
}

void AttachmentView::withFile(std::function<void(const QString&)> then) {
    if (m_cache.contains(m_attachment)) {
        then(m_cache.pathFor(m_attachment));
        return;
    }
    m_waiting.append(std::move(then));
    if (m_download)
        return;

    m_error->hide();
    m_progress->setValue(0);
    m_progress->show();
    m_download = new FileDownload(m_network, m_attachment, m_cache.pathFor(m_attachment), {}, this);
    const auto finish = [this] {
        m_download->deleteLater();
        m_download = nullptr;
        m_progress->hide();
        emit resized();
        return std::exchange(m_waiting, {});
    };
    connect(m_download, &FileDownload::progressed, this, [this](qint64 received, qint64 total) {
        if (total > 0)
            m_progress->setValue(static_cast<int>(received * kProgressSteps / total));
    });
    connect(m_download, &FileDownload::finished, this, [finish](const QString& path) {
        for (const auto& waiting : finish())
            waiting(path);
    });
    connect(m_download, &FileDownload::failed, this, [this, finish](const QString& reason) {
        finish();
        m_error->setText(reason);
        m_error->show();
        emit resized();
    });
    m_download->start();
}

void AttachmentView::showPreview(const QString& path) {
    const qreal ratio = devicePixelRatioF();
    QtConcurrent::run(readPreview, path, qRound(kPreviewSide * ratio))
        .then(this, [this, ratio](const QImage& image) {
            if (image.isNull())
                return; // a format Qt cannot read, e.g. HEIC: stays a named file
            QPixmap pixmap = QPixmap::fromImage(image);
            pixmap.setDevicePixelRatio(ratio);
            const QSize size = pixmap.deviceIndependentSize().toSize();
            m_preview->setObjectName("preview");
            m_preview->setText({});
            m_preview->setIcon(pixmap);
            m_preview->setIconSize(size);
            m_preview->setFixedSize(size);
            m_preview->setToolTip(m_attachment.name);
            emit resized();
        });
}

void AttachmentView::open() {
    withFile([this](const QString& path) { emit openRequested(QUrl::fromLocalFile(path)); });
}

void AttachmentView::saveAs() {
    withFile([this](const QString& path) {
        const QString folder = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        const QString target = QFileDialog::getSaveFileName(
            this, tr("Save original"), folder + u'/' + FileCache::safeName(m_attachment.name));
        if (target.isEmpty())
            return;
        m_save->setEnabled(false);
        QtConcurrent::run([path, target] {
            // The dialog has already asked about replacing an existing file.
            QFile::remove(target);
            return QFile::copy(path, target);
        }).then(this, [this](bool copied) {
            m_save->setEnabled(true);
            m_error->setText(tr("Cannot save the file there"));
            m_error->setVisible(!copied);
        });
    });
}
