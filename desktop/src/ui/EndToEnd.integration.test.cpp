// Two app windows talking through the real local stack: server, Postgres, upload-api; only the mailer is
// fake. Runs only with SILLYBULLET_E2E_SERVER and SILLYBULLET_E2E_INBOX set (scripts/selftest.sh).
// SILLYBULLET_E2E_SCREENSHOTS=<folder> keeps pictures.
#include "ui/AttachmentView.h"
#include "ui/ChatPage.h"
#include "ui/Composer.h"
#include "ui/ConversationView.h"
#include "ui/MainWindow.h"
#include "ui/MessageRow.h"
#include "ui/MessageText.h"
#include "ui/PhotoViewer.h"

#include <QCryptographicHash>
#include <QDirIterator>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QNetworkReply>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolButton>
#include <algorithm>
#include <functional>

namespace {

constexpr auto kPassword = "correct horse battery";
constexpr int kTimeoutMs = 15'000;
// Over the 50 MB upload-api takes in one piece.
constexpr qsizetype kFilmBytes = 60'000'000;

class MemoryTokenStore final : public TokenStore {
public:
    QString load() const override { return m_token; }
    void save(const QString& token) override { m_token = token; }
    void clear() override { m_token.clear(); }

private:
    QString m_token;
};

} // namespace

class EndToEndTest final : public QObject {
    Q_OBJECT

    QTemporaryDir m_folder;
    QUrl m_server;
    QNetworkAccessManager m_network;

    std::unique_ptr<MainWindow> createWindow(const QString& device) {
        auto window =
            std::make_unique<MainWindow>(MainWindowOptions{.server = m_server,
                                                           .settingsFile = m_folder.filePath(device + ".ini"),
                                                           .cacheFolder = m_folder.filePath(device),
                                                           .deviceName = device,
                                                           .notifications = false},
                                         std::make_unique<MemoryTokenStore>());
        window->show();
        return window;
    }

    QNetworkReply* wait(QNetworkReply* reply) {
        QSignalSpy finished(reply, &QNetworkReply::finished);
        finished.wait(kTimeoutMs);
        reply->deleteLater();
        return reply;
    }

    static QPushButton* button(const MainWindow& window, const QString& text) {
        for (QPushButton* candidate : window.findChildren<QPushButton*>()) {
            if (candidate->text() == text && candidate->isVisible())
                return candidate;
        }
        return nullptr;
    }

    static void type(const MainWindow& window, const QString& placeholder, const QString& text) {
        for (QLineEdit* field : window.findChildren<QLineEdit*>()) {
            if (field->isVisible() && field->placeholderText().startsWith(placeholder))
                field->setText(text);
        }
    }

    /// The code in the newest mail the fake mailer got for this address.
    QString mailedCode(const QString& email) {
        QUrl inbox(qEnvironmentVariable("SILLYBULLET_E2E_INBOX"));
        inbox.setQuery({{"to", email}});
        QNetworkReply* reply = wait(m_network.get(QNetworkRequest(inbox)));
        const QJsonObject answer = QJsonDocument::fromJson(reply->readAll()).object();
        static const QRegularExpression digits("\\d{8}");
        return digits.match(answer["mails"][0]["body"].toString()).captured();
    }

    void signUp(MainWindow& window, const QString& email) {
        QTest::mouseClick(button(window, "Create an account"), Qt::LeftButton);
        type(window, "E-mail", email);
        type(window, "New password", kPassword);
        keepScreenshot(window, "sign-up");
        QTest::mouseClick(button(window, "Create account"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(button(window, "Confirm"), kTimeoutMs);
        const QString code = mailedCode(email);
        QCOMPARE(code.size(), 8);
        type(window, "Code", code);
        keepScreenshot(window, "code");
        QTest::mouseClick(button(window, "Confirm"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(window.findChild<Composer*>(), kTimeoutMs);
    }

    void signIn(MainWindow& window, const QString& email) {
        type(window, "E-mail", email);
        type(window, "Password", "not the password");
        QTest::mouseClick(button(window, "Sign in"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(shownError(window).contains("Wrong e-mail or password"), kTimeoutMs);
        type(window, "Password", kPassword);
        QTest::mouseClick(button(window, "Sign in"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(window.findChild<Composer*>(), kTimeoutMs);
    }

    static QString shownError(const MainWindow& window) {
        for (const QLabel* label : window.findChildren<QLabel*>("error")) {
            if (label->isVisible() && !label->text().isEmpty())
                return label->text();
        }
        return {};
    }

    /// QTRY_* sleeps between looks, which starves an upload fed from this thread; this runs the app's normal
    /// loop.
    static bool waitUntil(const std::function<bool()>& condition) {
        QEventLoop loop;
        QTimer poll;
        connect(&poll, &QTimer::timeout, &loop, [&loop, &condition] {
            if (condition())
                loop.exit(0);
        });
        poll.start(20);
        QTimer::singleShot(kTimeoutMs, &loop, [&loop] { loop.exit(1); });
        return loop.exec() == 0;
    }

    static void drop(MainWindow& window, const QString& path) {
        QMimeData data;
        data.setUrls({QUrl::fromLocalFile(path)});
        QWidget* page = window.findChild<Composer*>()->parentWidget();
        // Qt delivers a drop only to the widget that accepted the drag.
        QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(page, &enter);
        QVERIFY(enter.isAccepted());
        QDropEvent event(QPointF(10, 10), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(page, &event);
    }

    static bool shows(const MainWindow& window, const QString& text) {
        const auto texts = window.findChildren<MessageText*>();
        return std::ranges::any_of(texts,
                                   [&](const MessageText* item) { return item->toPlainText() == text; });
    }

    /// The button of the attachment with this file name.
    static QPushButton* attachmentButton(const MainWindow& window, const QString& name) {
        for (const AttachmentView* view : window.findChildren<AttachmentView*>()) {
            for (QPushButton* button : view->findChildren<QPushButton*>()) {
                if (button->text().contains(name) || button->toolTip() == name)
                    return button;
            }
        }
        return nullptr;
    }

    static QByteArray digest(const QString& path) {
        QFile file(path);
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file))
            return {};
        return hash.result();
    }

    static void keepScreenshot(MainWindow& window, const QString& name) {
        const QString folder = qEnvironmentVariable("SILLYBULLET_E2E_SCREENSHOTS");
        if (!folder.isEmpty())
            window.grab().save(folder + u'/' + name + ".png");
    }

private slots:
    void initTestCase() {
        m_server = QUrl(qEnvironmentVariable("SILLYBULLET_E2E_SERVER"));
        if (m_server.isEmpty())
            QSKIP("SILLYBULLET_E2E_SERVER is not set");
    }

    void textPhotoAndFilmReachTheOtherComputerUnchanged() {
        const QString run = QString::number(QRandomGenerator::global()->generate(), 16);
        const auto pc = createWindow("PC");
        const auto laptop = createWindow("Laptop");
        keepScreenshot(*pc, "login");
        const QString email = "e2e-" + run + "@example.com";
        signUp(*pc, email);
        if (QTest::currentTestFailed())
            return;
        signIn(*laptop, email);
        if (QTest::currentTestFailed())
            return;

        // Text
        const QString text = "Zażółć gęślą jaźń " + run + " https://example.com/a?b=1";
        auto* composer = pc->findChild<Composer*>();
        composer->setPlainText(text);
        QTest::keyClick(composer, Qt::Key_Return);
        QTRY_VERIFY_WITH_TIMEOUT(shows(*laptop, text), kTimeoutMs);
        QTRY_VERIFY(shows(*pc, text));
        laptop->findChild<Composer*>()->setPlainText("Got it on the laptop " + run);
        QTest::keyClick(laptop->findChild<Composer*>(), Qt::Key_Return);
        QTRY_VERIFY_WITH_TIMEOUT(shows(*pc, "Got it on the laptop " + run), kTimeoutMs);

        // Edit, then delete, through the menu beside the message; the other computer follows
        const auto rowOf = [](const MainWindow& window, const QString& shown) -> MessageRow* {
            for (MessageRow* row : window.findChildren<MessageRow*>()) {
                const auto* content = row->findChild<MessageText*>();
                if (row->isVisible() && content && content->toPlainText() == shown)
                    return row;
            }
            return nullptr;
        };
        composer->setPlainText("tpyo " + run);
        QTest::keyClick(composer, Qt::Key_Return);
        QTRY_VERIFY_WITH_TIMEOUT(rowOf(*pc, "tpyo " + run), kTimeoutMs);
        composer->setPlainText("half-written");
        MessageRow* row = rowOf(*pc, "tpyo " + run);
        auto* menuButton = row->findChild<QToolButton*>();
        QVERIFY(!menuButton->isVisible());
        QEnterEvent enter(QPointF(5, 5), QPointF(5, 5), QPointF(5, 5));
        QApplication::sendEvent(row, &enter);
        QVERIFY(menuButton->isVisible());
        keepScreenshot(*pc, "row-menu");
        menuButton->menu()->actions()[0]->trigger();
        QCOMPARE(composer->toPlainText(), "tpyo " + run);
        composer->setPlainText("typo " + run);
        keepScreenshot(*pc, "editing");
        QTest::keyClick(composer, Qt::Key_Return);
        QCOMPARE(composer->toPlainText(), "half-written");
        composer->clear();
        QTRY_VERIFY_WITH_TIMEOUT(rowOf(*laptop, "typo " + run), kTimeoutMs);
        QVERIFY(!rowOf(*laptop, "tpyo " + run));
        QTRY_VERIFY_WITH_TIMEOUT(rowOf(*pc, "typo " + run), kTimeoutMs);
        rowOf(*pc, "typo " + run)->findChild<QToolButton*>()->menu()->actions()[1]->trigger();
        for (QAbstractButton* choice : pc->findChild<QMessageBox*>()->buttons()) {
            if (choice->text() == "Delete")
                choice->click();
        }
        QTRY_VERIFY_WITH_TIMEOUT(!rowOf(*laptop, "typo " + run), kTimeoutMs);
        QTRY_VERIFY(!rowOf(*pc, "typo " + run));

        // Photo: the preview appears by itself
        const QString photoName = "photo-" + run + ".png";
        QImage photo(1600, 1000, QImage::Format_RGB32);
        QPainter painter(&photo);
        QLinearGradient sky(0, 0, 0, 1000);
        sky.setColorAt(0, QColor(0x2b, 0x4c, 0x7e));
        sky.setColorAt(1, QColor(0xf2, 0xa6, 0x5a));
        painter.fillRect(photo.rect(), sky);
        painter.setFont(QFont("Segoe UI", 60));
        painter.drawText(photo.rect(), Qt::AlignCenter, run);
        painter.end();
        QVERIFY(photo.save(m_folder.filePath(photoName)));
        drop(*pc, m_folder.filePath(photoName));
        QTRY_VERIFY_WITH_TIMEOUT(attachmentButton(*laptop, photoName), kTimeoutMs);
        QTRY_VERIFY_WITH_TIMEOUT(!attachmentButton(*laptop, photoName)->icon().isNull(), kTimeoutMs);

        // Film: over upload-api's limit, random so that nothing can be deduplicated or squeezed
        const QString filmName = "film-" + run + ".mp4";
        {
            QByteArray bytes(kFilmBytes, Qt::Uninitialized);
            QRandomGenerator random(QRandomGenerator::global()->generate());
            std::ranges::generate(bytes, [&random] { return static_cast<char>(random.generate()); });
            QFile film(m_folder.filePath(filmName));
            QVERIFY(film.open(QIODevice::WriteOnly) && film.write(bytes) == bytes.size());
        }
        drop(*pc, m_folder.filePath(filmName));
        QTRY_VERIFY(pc->findChild<QProgressBar*>());
        QElapsedTimer elapsed;
        elapsed.start();
        QTest::qWait(60);
        keepScreenshot(*pc, "sending");
        QVERIFY(waitUntil([&] { return attachmentButton(*laptop, filmName) != nullptr; }));
        qInfo("Film sent in %lld ms", elapsed.restart());
        QSignalSpy opened(laptop.get(), &MainWindow::openRequested);
        QTest::mouseClick(attachmentButton(*laptop, filmName), Qt::LeftButton);
        QVERIFY(waitUntil([&] { return opened.size() == 1; }));
        qInfo("Film received in %lld ms", elapsed.elapsed());
        const QString received = opened[0][0].toUrl().toLocalFile();
        QCOMPARE(QFileInfo(received).fileName(), filmName);
        QCOMPARE(QFileInfo(received).size(), kFilmBytes);
        QCOMPARE(digest(received), digest(m_folder.filePath(filmName)));

        QTest::qWait(100);
        keepScreenshot(*pc, "chat-pc");
        keepScreenshot(*laptop, "chat-laptop");

        // Search: text in another letter case, then a file name, then back to everything
        auto* search = pc->findChild<ChatPage*>()->findChild<QLineEdit*>();
        auto* matches = pc->findChild<ConversationView*>("matches");
        search->setText(QString::fromUtf8("GĘŚLĄ"));
        QTRY_VERIFY_WITH_TIMEOUT(matches->isVisible(), kTimeoutMs);
        QTRY_COMPARE(matches->findChildren<MessageText*>().size(), 1);
        QCOMPARE(matches->findChildren<AttachmentView*>().size(), 0);
        QTest::qWait(50);
        keepScreenshot(*pc, "search");
        search->setText("photo-");
        QTRY_COMPARE_WITH_TIMEOUT(matches->findChildren<AttachmentView*>().size(), 1, kTimeoutMs);
        search->setText("100%_nothing");
        QTRY_VERIFY_WITH_TIMEOUT(!matches->isVisible(), kTimeoutMs);
        // Shortcuts need the focus a user would have put there.
        pc->activateWindow();
        search->setFocus();
        QTRY_VERIFY(search->hasFocus());
        QTest::keyClick(search, Qt::Key_Escape);
        QVERIFY(search->text().isEmpty());
        QVERIFY(pc->findChild<ConversationView*>("conversation")->isVisible());

        // Gallery on the other computer: newest first, only this account's photo and film; the photo opens
        // big
        QTest::mouseClick(button(*laptop, "Media"), Qt::LeftButton);
        auto* grid = laptop->findChild<QListWidget*>();
        QTRY_COMPARE_WITH_TIMEOUT(grid->count(), 2, kTimeoutMs);
        QVERIFY(grid->item(0)->text().contains(filmName));
        QTRY_VERIFY_WITH_TIMEOUT(!grid->item(1)->icon().isNull(), kTimeoutMs);
        keepScreenshot(*laptop, "gallery");
        QTest::mouseClick(grid->viewport(), Qt::LeftButton, {}, grid->visualItemRect(grid->item(1)).center());
        auto* viewer = laptop->findChild<PhotoViewer*>();
        QTRY_VERIFY(viewer->isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(
            std::ranges::any_of(viewer->findChildren<QLabel*>(),
                                [](const QLabel* label) { return !label->pixmap().isNull(); }),
            kTimeoutMs);
        keepScreenshot(*laptop, "photo");
        QTest::mouseClick(button(*laptop, "Back"), Qt::LeftButton);
        QTRY_VERIFY(grid->isVisible());
        QTest::mouseClick(button(*laptop, "Media"), Qt::LeftButton);
        QVERIFY(laptop->findChild<ConversationView*>("conversation")->isVisible());

        // A new window of the same account finds the history; signing out ends at the login.
        const auto third = createWindow("Third");
        signIn(*third, email);
        if (QTest::currentTestFailed())
            return;
        QTRY_VERIFY_WITH_TIMEOUT(shows(*third, text), kTimeoutMs);
        for (QPushButton* button : third->findChildren<QPushButton*>()) {
            if (button->text() == "Sign out")
                QTest::mouseClick(button, Qt::LeftButton);
        }
        QTRY_VERIFY(!third->findChild<Composer*>());
    }

    /// Signs in to an account prepared with made-up messages, as the device "Desktop", and takes the
    /// pictures.
    void picturesForTheReadme() {
        const QString email = qEnvironmentVariable("SILLYBULLET_DEMO_EMAIL");
        if (email.isEmpty())
            QSKIP("SILLYBULLET_DEMO_EMAIL is not set");
        QApplication::setFont(QFont("Segoe UI"));
        QSettings(m_folder.filePath("Desktop.ini"), QSettings::IniFormat)
            .setValue("deviceId", "11111111-1111-4111-8111-111111111111");
        const auto window = createWindow("Desktop");
        window->resize(640, 860);
        type(*window, "E-mail", email);
        type(*window, "Password", kPassword);
        QTest::mouseClick(button(*window, "Sign in"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(window->findChild<Composer*>(), kTimeoutMs);
        QTRY_VERIFY_WITH_TIMEOUT(shows(*window, "Saved, thanks!"), kTimeoutMs);
        QTest::qWait(1500); // photos arrive
        for (MessageRow* row : window->findChildren<MessageRow*>()) {
            const auto* content = row->findChild<MessageText*>();
            if (!content || !content->toPlainText().startsWith("Shopping"))
                continue;
            QEnterEvent enter(QPointF(5, 5), QPointF(5, 5), QPointF(5, 5));
            QApplication::sendEvent(row, &enter);
        }
        keepScreenshot(*window, "desktop-chat");
        QTest::mouseClick(button(*window, "Media"), Qt::LeftButton);
        auto* grid = window->findChild<QListWidget*>();
        QTRY_VERIFY_WITH_TIMEOUT(grid->count() > 0, kTimeoutMs);
        QTest::qWait(1500);
        keepScreenshot(*window, "desktop-media");
    }
};

QTEST_MAIN(EndToEndTest)
#include "EndToEnd.integration.test.moc"
