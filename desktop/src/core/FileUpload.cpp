#include "core/FileUpload.h"

#include "core/ApiClient.h"

#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QJsonDocument>
#include <QMimeDatabase>
#include <QNetworkReply>
#include <QTimer>
#include <QtConcurrentRun>
#include <algorithm>
#include <utility>

using namespace std::chrono_literals;

namespace {
constexpr auto kStalled = 60s;
// upload-api requires an extension; the real name travels in the message.
constexpr auto kPartDisposition = "form-data; name=\"file\"; filename=\"sillybullet-part.bin\"";
} // namespace

FileUpload::FileUpload(ApiClient& api, QString path, TransferOptions options, QObject* parent)
    : QObject(parent), m_api(api), m_path(std::move(path)), m_options(options),
      m_hash(std::make_shared<QCryptographicHash>(QCryptographicHash::Sha256)) {}

FileUpload::~FileUpload() {
    if (!m_reply)
        return;
    m_reply->disconnect(this);
    m_reply->abort();
}

void FileUpload::start() {
    const QFileInfo file(m_path);
    if (!file.isFile() || !file.isReadable()) {
        fail(tr("Cannot read %1").arg(file.fileName()));
        return;
    }
    m_attachment.name = file.fileName();
    m_attachment.size = file.size();
    m_attachment.mime = QMimeDatabase().mimeTypeForFile(file, QMimeDatabase::MatchExtension).name();
    requestGrant();
}

void FileUpload::requestGrant() {
    m_api.post("/api/upload-token", {}, this, [this](const ApiResult& result) {
        if (!result.ok()) {
            retryOrFail(result.error);
            return;
        }
        const Grant grant{.uploadUrl = QUrl(result.body["uploadUrl"].toString()),
                          .token = result.body["token"].toString().toLatin1()};
        const qint64 partBytes = result.body["partBytes"].toInteger();
        if (!grant.uploadUrl.isValid() || partBytes <= 0) {
            fail(tr("The server does not say where to send files"));
        } else if (m_part) {
            sendPart(grant);
        } else {
            readPart(grant, partBytes);
        }
    });
}

void FileUpload::readPart(const Grant& grant, qint64 partBytes) {
    const qint64 length = std::min(partBytes, m_attachment.size - m_sentBytes);
    QtConcurrent::run([path = m_path, offset = m_sentBytes, length, hash = m_hash]() -> ReadPart {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly) || !file.seek(offset))
            return {.bytes = {}, .error = file.errorString()};
        QByteArray bytes = file.read(length);
        if (bytes.size() != length)
            return {.bytes = {}, .error = tr("The file changed while it was being sent")};
        hash->addData(bytes);
        return {.bytes = std::move(bytes), .error = {}};
    }).then(this, [this, grant](const ReadPart& part) {
        if (!part.error.isEmpty()) {
            fail(part.error);
            return;
        }
        m_part = part.bytes;
        sendPart(grant);
    });
}

void FileUpload::sendPart(const Grant& grant) {
    QHttpPart file;
    file.setHeader(QNetworkRequest::ContentDispositionHeader, kPartDisposition);
    file.setHeader(QNetworkRequest::ContentTypeHeader, "application/octet-stream");
    file.setBody(*m_part);
    auto* form = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    form->append(file);

    QNetworkRequest request(grant.uploadUrl);
    request.setRawHeader("Authorization", "Bearer " + grant.token);
    request.setTransferTimeout(kStalled);
    QNetworkReply* reply = m_api.network().post(request, form);
    form->setParent(reply);
    m_reply = reply;

    connect(reply, &QNetworkReply::uploadProgress, this, [this](qint64 sent, qint64) {
        emit progressed(m_sentBytes + std::min<qint64>(sent, m_part ? m_part->size() : 0), m_attachment.size);
    });
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        const QJsonObject saved = QJsonDocument::fromJson(reply->readAll()).object();
        const QString fileId = saved["id"].toString();
        if (reply->error() != QNetworkReply::NoError || fileId.isEmpty() ||
            saved["size"].toInteger(-1) != m_part->size()) {
            qWarning("upload-api refused a part: %s", qPrintable(reply->errorString()));
            retryOrFail(tr("Sending the file failed"));
            return;
        }
        m_failures = 0;
        m_attachment.parts.append({.fileId = fileId, .size = m_part->size(), .url = {}});
        m_sentBytes += m_part->size();
        m_part.reset();
        emit progressed(m_sentBytes, m_attachment.size);
        if (m_sentBytes < m_attachment.size) {
            requestGrant();
            return;
        }
        m_attachment.sha256 = QString::fromLatin1(m_hash->result().toHex());
        emit finished(m_attachment);
    });
}

void FileUpload::retryOrFail(const QString& reason) {
    if (++m_failures >= m_options.attempts) {
        fail(reason);
        return;
    }
    QTimer::singleShot(m_options.retryDelay * m_failures, this, &FileUpload::requestGrant);
}

void FileUpload::fail(const QString& reason) {
    emit failed(reason);
}
