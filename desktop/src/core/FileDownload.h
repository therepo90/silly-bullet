#pragma once

#include "core/ChatModels.h"

#include <QObject>
#include <QPointer>
#include <QTemporaryFile>

class QNetworkAccessManager;
class QNetworkReply;

/// Joins the parts of an attachment back into the original file and checks its SHA-256 before giving it out.
class FileDownload final : public QObject {
    Q_OBJECT

public:
    FileDownload(QNetworkAccessManager& network, Attachment attachment, QString targetPath,
                 TransferOptions options = {}, QObject* parent = nullptr);
    /// Cancels the download.
    ~FileDownload() override;
    Q_DISABLE_COPY_MOVE(FileDownload)

    void start();

signals:
    void progressed(qint64 receivedBytes, qint64 totalBytes);
    void finished(const QString& path);
    void failed(const QString& reason);

private:
    void downloadPart();
    void nextPart();
    void retryOrFail();
    void verify();

    QNetworkAccessManager& m_network;
    Attachment m_attachment;
    QString m_targetPath;
    TransferOptions m_options;
    /// Next to the target, so that the finished file only has to be renamed.
    QTemporaryFile m_file;
    QPointer<QNetworkReply> m_reply;
    qsizetype m_part = 0;
    qint64 m_partStart = 0;
    int m_failures = 0;
};
