#include "core/FileDownload.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <QtConcurrentRun>
#include <utility>

using namespace std::chrono_literals;

namespace {
constexpr auto kStalled = 60s;
constexpr int kOk = 200;
} // namespace

FileDownload::FileDownload(QNetworkAccessManager& network, Attachment attachment, QString targetPath,
                           TransferOptions options, QObject* parent)
    : QObject(parent), m_network(network), m_attachment(std::move(attachment)),
      m_targetPath(std::move(targetPath)), m_options(options) {}

FileDownload::~FileDownload() {
    if (!m_reply)
        return;
    m_reply->disconnect(this);
    m_reply->abort();
}

void FileDownload::start() {
    const QString folder = QFileInfo(m_targetPath).path();
    m_file.setFileTemplate(folder + "/download-XXXXXX.part");
    if (!QDir().mkpath(folder) || !m_file.open()) {
        emit failed(tr("Cannot write to %1").arg(QDir::toNativeSeparators(folder)));
        return;
    }
    downloadPart();
}

void FileDownload::downloadPart() {
    if (m_part == m_attachment.parts.size()) {
        verify();
        return;
    }
    // A retry writes over whatever the failed attempt left.
    if (!m_file.resize(m_partStart) || !m_file.seek(m_partStart)) {
        emit failed(m_file.errorString());
        return;
    }
    QNetworkRequest request(m_attachment.parts[m_part].url);
    request.setTransferTimeout(kStalled);
    request.setRawHeader("Accept-Encoding", "identity"); // the bytes exactly as stored
    QNetworkReply* reply = m_network.get(request);
    m_reply = reply;

    const auto save = [this, reply] {
        if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != kOk)
            return;
        const QByteArray bytes = reply->readAll();
        if (m_file.pos() + bytes.size() > m_partStart + m_attachment.parts[m_part].size ||
            m_file.write(bytes) != bytes.size()) {
            reply->abort(); // more than announced, or the disk is full
            return;
        }
        emit progressed(m_file.pos(), m_attachment.size);
    };
    connect(reply, &QNetworkReply::readyRead, this, save);
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        const bool complete = m_file.pos() == m_partStart + m_attachment.parts[m_part].size;
        if (reply->error() == QNetworkReply::NoError && complete) {
            nextPart();
        } else {
            retryOrFail();
        }
    });
}

void FileDownload::nextPart() {
    m_failures = 0;
    m_partStart += m_attachment.parts[m_part].size;
    ++m_part;
    downloadPart();
}

void FileDownload::retryOrFail() {
    if (++m_failures >= m_options.attempts) {
        emit failed(tr("Downloading the file failed"));
        return;
    }
    QTimer::singleShot(m_options.retryDelay * m_failures, this, &FileDownload::downloadPart);
}

void FileDownload::verify() {
    if (!m_file.flush()) {
        emit failed(m_file.errorString());
        return;
    }
    QtConcurrent::run([path = m_file.fileName()] {
        QFile file(path);
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file))
            return QString();
        return QString::fromLatin1(hash.result().toHex());
    }).then(this, [this](const QString& digest) {
        if (digest != m_attachment.sha256) {
            emit failed(tr("The downloaded file differs from the original"));
            return;
        }
        // Another download of the same file may have finished first; its result is identical.
        m_file.setAutoRemove(false);
        m_file.close();
        if (!m_file.rename(m_targetPath)) {
            m_file.remove();
            if (QFileInfo(m_targetPath).size() != m_attachment.size) {
                emit failed(tr("Cannot save %1").arg(QDir::toNativeSeparators(m_targetPath)));
                return;
            }
        }
        emit finished(m_targetPath);
    });
}
