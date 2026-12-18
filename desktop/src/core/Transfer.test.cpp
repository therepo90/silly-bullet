// FileUpload and FileDownload against a fake upload-api.
#include "core/ApiClient.h"
#include "core/FileDownload.h"
#include "core/FileUpload.h"
#include "testing/FakeHttpServer.h"

#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

constexpr int kPartBytes = 1000;
constexpr TransferOptions kFast{.attempts = 3, .retryDelay = std::chrono::milliseconds(1)};

QByteArray json(const QJsonObject& object) {
    return QJsonDocument(object).toJson();
}

QString sha256(const QByteArray& bytes) {
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

QByteArray sampleBytes(qsizetype size) {
    QByteArray bytes(size, Qt::Uninitialized);
    for (qsizetype i = 0; i < size; ++i)
        bytes[i] = static_cast<char>((i * 31 + i / 256) % 256);
    return bytes;
}

/// Cuts the file out of a multipart/form-data body.
QByteArray uploadedBytes(const FakeRequest& request) {
    const qsizetype start = request.body.indexOf("\r\n\r\n") + 4;
    return request.body.sliced(start, request.body.lastIndexOf("\r\n--") - start);
}

} // namespace

class TransferTest final : public QObject {
    Q_OBJECT

    QTemporaryDir m_folder;
    /// What upload-api holds, by file id.
    QHash<QString, QByteArray> m_stored;
    QByteArrayList m_headers;
    int m_failuresLeft = 0;
    std::unique_ptr<FakeHttpServer> m_server;

    QString writeFile(const QByteArray& bytes) {
        QFile file(m_folder.filePath("film.mp4"));
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size())
            qFatal("Cannot write a test file");
        return file.fileName();
    }

    FakeResponse handle(const FakeRequest& request) {
        if (request.url.path() == u"/api/upload-token") {
            return {.body = json({{"uploadUrl", m_server->url("/upload").toString()},
                                  {"token", "upload-token"},
                                  {"partBytes", kPartBytes}})};
        }
        if (m_failuresLeft > 0) {
            --m_failuresLeft;
            return {.status = 500, .body = "broken"};
        }
        if (request.url.path() == u"/upload") {
            m_headers.append(request.headers);
            const QString id = QString("part%1.bin").arg(m_stored.size());
            m_stored[id] = uploadedBytes(request);
            return {.body = json({{"id", id}, {"size", m_stored[id].size()}})};
        }
        return {.body = m_stored[request.url.fileName()]};
    }

    Attachment storedAttachment(const QByteArray& first, const QByteArray& second) {
        m_stored = {{"a", first}, {"b", second}};
        return {.name = "film.mp4",
                .mime = "video/mp4",
                .size = first.size() + second.size(),
                .sha256 = sha256(first + second),
                .parts = {{.fileId = "a", .size = first.size(), .url = m_server->url("/file/a")},
                          {.fileId = "b", .size = second.size(), .url = m_server->url("/file/b")}}};
    }

private slots:
    void init() {
        m_stored.clear();
        m_headers.clear();
        m_failuresLeft = 0;
        m_server =
            std::make_unique<FakeHttpServer>([this](const FakeRequest& request) { return handle(request); });
    }

    void uploadsEveryByteInParts_data() {
        QTest::addColumn<int>("size");
        QTest::addColumn<int>("parts");
        QTest::newRow("empty file") << 0 << 1;
        QTest::newRow("one part") << 1000 << 1;
        QTest::newRow("three parts") << 2001 << 3;
    }
    void uploadsEveryByteInParts() {
        QFETCH(int, size);
        QFETCH(int, parts);
        const QByteArray original = sampleBytes(size);
        ApiClient api(m_server->url());
        api.setToken("session-token");
        FileUpload upload(api, writeFile(original), kFast);
        QSignalSpy finished(&upload, &FileUpload::finished);
        upload.start();
        QVERIFY(finished.wait());

        const auto attachment = finished[0][0].value<Attachment>();
        QByteArray joined;
        for (const AttachmentPart& part : attachment.parts)
            joined += m_stored[part.fileId];
        QCOMPARE(attachment.parts.size(), parts);
        QCOMPARE(joined, original);
        QCOMPARE(attachment.sha256, sha256(original));
        QCOMPARE(attachment.mime, "video/mp4");
        QVERIFY(m_headers[0].contains("Bearer upload-token"));
        QVERIFY(!m_headers[0].contains("session-token"));
    }

    void uploadSurvivesPassingFailures() {
        m_failuresLeft = 2;
        const QByteArray original = sampleBytes(1500);
        ApiClient api(m_server->url());
        FileUpload upload(api, writeFile(original), kFast);
        QSignalSpy finished(&upload, &FileUpload::finished);
        upload.start();
        QVERIFY(finished.wait());
        QCOMPARE(finished[0][0].value<Attachment>().sha256, sha256(original));
    }

    void uploadGivesUpWhenItKeepsFailing() {
        m_failuresLeft = 1000;
        ApiClient api(m_server->url());
        FileUpload upload(api, writeFile(sampleBytes(10)), kFast);
        QSignalSpy failed(&upload, &FileUpload::failed);
        upload.start();
        QVERIFY(failed.wait());
    }

    void uploadCanBeCancelledAtAnyMoment() {
        ApiClient api(m_server->url());
        for (int step = 0; step < 12; ++step) {
            auto upload = std::make_unique<FileUpload>(api, writeFile(sampleBytes(3000)), kFast);
            upload->start();
            for (int i = 0; i < step; ++i)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        }
        QTest::qWait(20);
    }

    void downloadJoinsThePartsAfterAFailure() {
        m_failuresLeft = 1;
        const Attachment attachment = storedAttachment(sampleBytes(1000), sampleBytes(500));
        const QString target = m_folder.filePath("new/film.mp4");
        QNetworkAccessManager network;
        FileDownload download(network, attachment, target, kFast);
        QSignalSpy finished(&download, &FileDownload::finished);
        download.start();
        QVERIFY(finished.wait());
        QFile file(target);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), sampleBytes(1000) + sampleBytes(500));
        QCOMPARE(QDir(m_folder.filePath("new")).entryList(QDir::Files), QStringList{"film.mp4"});
    }

    void downloadRefusesAChangedFile() {
        Attachment attachment = storedAttachment(sampleBytes(10), sampleBytes(10));
        attachment.sha256 = sha256("something else");
        const QString target = m_folder.filePath("changed/film.mp4");
        QNetworkAccessManager network;
        FileDownload download(network, attachment, target, kFast);
        QSignalSpy failed(&download, &FileDownload::failed);
        download.start();
        QVERIFY(failed.wait());
        QVERIFY(!QFile::exists(target));
    }

    void downloadGivesUpOnAPartOfAnotherSize() {
        const Attachment attachment = storedAttachment(sampleBytes(10), sampleBytes(10));
        m_stored["b"] = sampleBytes(11);
        QNetworkAccessManager network;
        FileDownload download(network, attachment, m_folder.filePath("size/film.mp4"), kFast);
        QSignalSpy failed(&download, &FileDownload::failed);
        download.start();
        QVERIFY(failed.wait());
    }
};

QTEST_GUILESS_MAIN(TransferTest)
#include "Transfer.test.moc"
