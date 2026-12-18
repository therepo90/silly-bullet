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
constexpr auto kBinary = "application/octet-stream";
constexpr qsizetype kMaxExtension = 10;

/// What upload-api, and so MinIO's browser, is told about the uploaded bytes. Never the real name: it would
/// be in an address anyone can open.
struct StoredAs {
    QString fileName;
    QString type;
};

/// A piece of a bigger file cannot be shown by anything.
StoredAs storedPart() {
    return {.fileName = "sillybullet-part.bin", .type = kBinary};
}

StoredAs storedWhole(const Attachment& attachment) {
    const QString extension = QFileInfo(attachment.name).suffix().toLower();
    const bool plain = !extension.isEmpty() && extension.size() <= kMaxExtension &&
                       std::ranges::all_of(extension, [](QChar c) {
                           return (c >= u'a' && c <= u'z') || (c >= u'0' && c <= u'9');
                       });
    // Only types that are safe to open from upload-api's address: a page or an SVG could run scripts there.
    const QString& mime = attachment.mime;
    const bool media = mime.startsWith(u"image/") || mime.startsWith(u"video/") || mime.startsWith(u"audio/");
    const bool viewable = (media && !mime.startsWith(u"image/svg")) || mime == u"application/pdf";
    return {.fileName = "sillybullet." + (plain ? extension : QString("bin")),
            .type = viewable ? mime : kBinary};
}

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
    if (!m_part)
        return;
    const bool whole = m_part->size() == m_attachment.size;
    const StoredAs stored = whole ? storedWhole(m_attachment) : storedPart();
    QHttpPart file;
    file.setHeader(QNetworkRequest::ContentDispositionHeader,
                   QString("form-data; name=\"file\"; filename=\"%1\"").arg(stored.fileName));
    file.setHeader(QNetworkRequest::ContentTypeHeader, stored.type);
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
