// The small pure helpers: SseParser, LinkText, ChatJson, FileCache.
#include "core/ChatJson.h"
#include "core/FileCache.h"
#include "core/LinkText.h"
#include "core/SseParser.h"

#include <QFile>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QTest>

class TextTest final : public QObject {
    Q_OBJECT

private:
    static QJsonObject messageJson() {
        return {{"id", 7},
                {"clientId", "c"},
                {"deviceId", "d"},
                {"deviceName", "PC"},
                {"text", "hi"},
                {"createdAt", "2026-12-18T10:00:00.000Z"},
                {"attachment",
                 QJsonObject{{"name", "a.png"},
                             {"mime", "image/png"},
                             {"size", 3},
                             {"sha256", QString(64, u'a')},
                             {"parts", QJsonArray{QJsonObject{
                                           {"fileId", "x"}, {"size", 3}, {"url", "https://f/x"}}}}}}};
    }

private slots:
    void sseParserJoinsEventsCutAnywhere() {
        const QByteArray stream = ": heartbeat\n\nevent: message\nid: 1\ndata: {\"a\":\ndata: 1}\n\n";
        for (qsizetype cut = 0; cut <= stream.size(); ++cut) {
            SseParser parser;
            QList<SseEvent> events = parser.feed(stream.first(cut));
            events += parser.feed(stream.sliced(cut));
            QCOMPARE(events.size(), 1);
            QCOMPARE(events[0].type, "message");
            QCOMPARE(events[0].data, "{\"a\":\n1}");
        }
    }

    void linkTextEscapesHtml() {
        QVERIFY(LinkText::toHtml("<img src=x> & co").contains("&lt;img src=x&gt; &amp; co"));
    }

    void linkTextLinksAddressesWithoutThePunctuationAfterThem() {
        const QString html = LinkText::toHtml("see https://a.example/b?c=1&d=2.\nbye");
        QVERIFY(html.contains(
            "<a href=\"https://a.example/b?c=1&amp;d=2\">https://a.example/b?c=1&amp;d=2</a>.<br>bye"));
    }

    void linkTextDoesNotLinkOtherSchemes() {
        QVERIFY(!LinkText::toHtml("file:///c:/x.exe javascript:alert(1) https://").contains("<a "));
    }

    void parsesAMessage() {
        const auto message = ChatJson::parseMessage(messageJson());
        QVERIFY(message && message->attachment);
        QCOMPARE(message->id, 7);
        QCOMPARE(message->attachment->parts[0].url, QUrl("https://f/x"));
    }

    void refusesAnUnsafeAttachment_data() {
        QTest::addColumn<QString>("field");
        QTest::addColumn<QJsonValue>("value");
        QTest::newRow("digest that is a path") << "sha256" << QJsonValue("../../evil");
        QTest::newRow("wrong size") << "size" << QJsonValue(4);
        QTest::newRow("local part") << "parts"
                                    << QJsonValue(QJsonArray{
                                           QJsonObject{{"size", 3}, {"url", "file:///etc/passwd"}}});
    }
    void refusesAnUnsafeAttachment() {
        QFETCH(QString, field);
        QFETCH(QJsonValue, value);
        QJsonObject json = messageJson();
        QJsonObject attachment = json["attachment"].toObject();
        attachment[field] = value;
        json["attachment"] = attachment;
        QVERIFY(!ChatJson::parseMessage(json));
    }

    void makesNamesSafe_data() {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("safe");
        QTest::newRow("path") << "../a\\b:c.png" << ".._a_b_c.png";
        QTest::newRow("trailing dots") << "film.exe. ." << "film.exe";
        QTest::newRow("device") << "con.txt" << "_con.txt";
        QTest::newRow("nothing left") << "..." << "_";
        QTest::newRow("Polish") << "zażółć gęślą.jpg" << "zażółć gęślą.jpg";
    }
    void makesNamesSafe() {
        QFETCH(QString, name);
        QFETCH(QString, safe);
        QCOMPARE(FileCache::safeName(name), safe);
    }

    void keepsTheExtensionOfALongName() {
        const QString safe = FileCache::safeName(QString(300, u'x') + ".mp4");
        QVERIFY(safe.size() <= 120 && safe.endsWith(".mp4"));
    }

    void kindComesFromTheExtensionThatWindowsWouldUse() {
        QCOMPARE(FileCache::kindOf("a.JPG"), MediaKind::Image);
        QCOMPARE(FileCache::kindOf("a.mp4"), MediaKind::Video);
        QCOMPARE(FileCache::kindOf("a.mp4.exe"), MediaKind::File);
        QCOMPARE(FileCache::kindOf("a.mp4.exe. "), MediaKind::File);
    }
};

QTEST_GUILESS_MAIN(TextTest)
#include "Text.test.moc"
