#pragma once

#include "core/ChatModels.h"

#include <QCryptographicHash>
#include <QObject>
#include <QPointer>
#include <memory>

class ApiClient;
class QNetworkReply;

/// Sends one file, byte for byte, to upload-api. The file travels in parts (ADR 0002), each read and hashed
/// on a worker thread, so a film of any size needs the memory of one part.
class FileUpload final : public QObject {
    Q_OBJECT

public:
    FileUpload(ApiClient& api, QString path, TransferOptions options = {}, QObject* parent = nullptr);
    /// Cancels the upload.
    ~FileUpload() override;
    Q_DISABLE_COPY_MOVE(FileUpload)

    void start();

signals:
    void progressed(qint64 sentBytes, qint64 totalBytes);
    void finished(const Attachment& attachment);
    void failed(const QString& reason);

private:
    struct Grant {
        QUrl uploadUrl;
        QByteArray token;
    };
    struct ReadPart {
        QByteArray bytes;
        QString error;
    };

    /// A fresh token for every part: a long upload outlives any single one.
    void requestGrant();
    void readPart(const Grant& grant, qint64 partBytes);
    void sendPart(const Grant& grant);
    void retryOrFail(const QString& reason);
    void fail(const QString& reason);

    ApiClient& m_api;
    QString m_path;
    TransferOptions m_options;
    Attachment m_attachment;
    qint64 m_sentBytes = 0;
    QPointer<QNetworkReply> m_reply;
    int m_failures = 0;
    /// The part being sent; kept until upload-api has it.
    std::optional<QByteArray> m_part;
    std::shared_ptr<QCryptographicHash> m_hash;
};
