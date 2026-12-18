#pragma once

#include <QImage>
#include <QWidget>

class QLabel;

/// One photo as big as the window allows, with buttons and keys to the neighbours (← →) and back (Esc).
class PhotoViewer final : public QWidget {
    Q_OBJECT

public:
    explicit PhotoViewer(QWidget* parent = nullptr);

    void showLoading(const QString& name);
    void showPhoto(const QImage& photo);
    void showError(const QString& reason);

signals:
    void newerWanted();
    void olderWanted();
    /// In the system's own program for photos.
    void openWanted();
    void closed();

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void fitPhoto();

    QLabel* m_photo;
    QLabel* m_name;
    QImage m_image;
};
