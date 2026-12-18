#pragma once

#include <QPlainTextEdit>

/// The box a message is typed in. Enter sends, Shift+Enter starts a new line, pasted files and pictures are
/// sent.
class Composer final : public QPlainTextEdit {
    Q_OBJECT

public:
    explicit Composer(QWidget* parent = nullptr);

    /// Sends what is typed, if anything.
    void submit();

signals:
    void textSubmitted(const QString& text);
    void filesPasted(const QStringList& paths);
    void imagePasted(const QImage& image);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool canInsertFromMimeData(const QMimeData* source) const override;
    void insertFromMimeData(const QMimeData* source) override;

private:
    void fitHeight();
};
