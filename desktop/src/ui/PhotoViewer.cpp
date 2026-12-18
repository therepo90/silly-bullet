#include "ui/PhotoViewer.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>

PhotoViewer::PhotoViewer(QWidget* parent)
    : QWidget(parent), m_photo(new QLabel(this)), m_name(new QLabel(this)) {
    m_photo->setAlignment(Qt::AlignCenter);
    m_photo->setTextFormat(Qt::PlainText);
    m_photo->setWordWrap(true);
    // The photo follows the window, never the other way round.
    m_photo->setMinimumSize(1, 1);
    m_photo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    m_name->setObjectName("muted");
    m_name->setTextFormat(Qt::PlainText);
    m_name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    auto* bar = new QHBoxLayout;
    const auto addButton = [this, bar](const QString& text, const QString& hint, const QKeySequence& key,
                                       auto signal) {
        auto* button = new QPushButton(text, this);
        button->setToolTip(hint);
        button->setAccessibleName(hint);
        connect(button, &QPushButton::clicked, this, signal);
        bar->addWidget(button);
        if (key.isEmpty())
            return;
        auto* shortcut = new QShortcut(key, this, nullptr, nullptr, Qt::WidgetWithChildrenShortcut);
        connect(shortcut, &QShortcut::activated, this, signal);
    };
    addButton(tr("Back"), tr("Back to the gallery (Esc)"), QKeySequence(Qt::Key_Escape),
              &PhotoViewer::closed);
    bar->addWidget(m_name, 1);
    addButton(tr("Open"), tr("Open the original"), {}, &PhotoViewer::openWanted);
    addButton("‹", tr("Newer (←)"), QKeySequence(Qt::Key_Left), &PhotoViewer::newerWanted);
    addButton("›", tr("Older (→)"), QKeySequence(Qt::Key_Right), &PhotoViewer::olderWanted);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 8, 14, 8);
    layout->addLayout(bar);
    layout->addWidget(m_photo, 1);
    setFocusPolicy(Qt::StrongFocus);
}

void PhotoViewer::showLoading(const QString& name) {
    m_image = {};
    m_name->setText(name);
    m_photo->setText(tr("Loading…"));
}

void PhotoViewer::showPhoto(const QImage& photo) {
    m_image = photo;
    fitPhoto();
}

void PhotoViewer::showError(const QString& reason) {
    m_image = {};
    m_photo->setText(reason);
}

void PhotoViewer::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    fitPhoto();
}

void PhotoViewer::fitPhoto() {
    if (m_image.isNull())
        return;
    const qreal ratio = devicePixelRatioF();
    const QSize available = m_photo->size() * ratio;
    // A small picture is not blown up.
    const QSize size = m_image.size().scaled(available, Qt::KeepAspectRatio).boundedTo(m_image.size());
    QPixmap pixmap = QPixmap::fromImage(m_image.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    pixmap.setDevicePixelRatio(ratio);
    m_photo->setPixmap(pixmap);
}
