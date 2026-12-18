#include "ui/MainWindow.h"

#include "ui/ChatPage.h"
#include "ui/LoginPage.h"
#include "ui/Theme.h"

#include <QStackedWidget>
#include <QSystemTrayIcon>
#include <QUuid>

namespace {
constexpr auto kDeviceIdKey = "deviceId";
constexpr auto kEmailKey = "email";
constexpr auto kGeometryKey = "geometry";
constexpr qsizetype kNotificationLength = 200;
} // namespace

MainWindow::MainWindow(const MainWindowOptions& options, std::unique_ptr<TokenStore> tokens, QWidget* parent)
    : QMainWindow(parent), m_options(options), m_settings(options.settingsFile, QSettings::IniFormat),
      m_deviceId(deviceId(m_settings)), m_tokens(std::move(tokens)), m_api(options.server),
      m_accounts(m_api, m_deviceId, options.deviceName), m_pages(new QStackedWidget(this)),
      m_loginPage(new LoginPage(m_accounts, m_settings.value(kEmailKey).toString(), m_pages)) {
    setWindowTitle("SillyBullet");
    setStyleSheet(Theme::styleSheet());
    setCentralWidget(m_pages);
    setMinimumSize(380, 420);
    resize(560, 760);
    restoreGeometry(m_settings.value(kGeometryKey).toByteArray());
    m_pages->addWidget(m_loginPage);

    if (options.notifications && QSystemTrayIcon::isSystemTrayAvailable()) {
        m_tray = new QSystemTrayIcon(QPixmap::fromImage(Theme::appIcon(64)), this);
        m_tray->setToolTip("SillyBullet");
        m_tray->show();
        const auto raiseWindow = [this] {
            setWindowState(windowState() & ~Qt::WindowMinimized);
            raise();
            activateWindow();
        };
        connect(m_tray, &QSystemTrayIcon::messageClicked, this, raiseWindow);
        connect(m_tray, &QSystemTrayIcon::activated, this, raiseWindow);
    }

    connect(&m_accounts, &AccountClient::signedIn, this, [this](const QString& token, const QString& email) {
        m_tokens->save(token);
        m_settings.setValue(kEmailKey, email);
        m_api.setToken(token);
        m_loginPage->reset(); // forgets the password
        showChat();
    });
    connect(&m_api, &ApiClient::unauthorized, this, [this] { showLogin(tr("Please sign in again.")); });

    const QString token = m_tokens->load();
    if (!token.isEmpty()) {
        m_api.setToken(token);
        showChat();
    }
}

/// The pages use m_api, which as a member would die before them.
MainWindow::~MainWindow() {
    const std::unique_ptr<QWidget> pages(takeCentralWidget());
}

QString MainWindow::deviceId(QSettings& settings) {
    if (!settings.contains(kDeviceIdKey)) {
        settings.setValue(kDeviceIdKey, QUuid::createUuid().toString(QUuid::WithoutBraces));
    }
    return settings.value(kDeviceIdKey).toString();
}

void MainWindow::showChat() {
    m_chatPage = new ChatPage(m_api, m_deviceId, m_settings.value(kEmailKey).toString(),
                              m_options.cacheFolder, m_pages);
    connect(m_chatPage, &ChatPage::openRequested, this, &MainWindow::openRequested);
    connect(m_chatPage, &ChatPage::messageReceived, this, &MainWindow::notifyAbout);
    connect(m_chatPage, &ChatPage::logoutRequested, this, [this] {
        m_api.post("/auth/logout", {}, this, [](const ApiResult&) {});
        showLogin();
    });
    m_pages->addWidget(m_chatPage);
    m_pages->setCurrentWidget(m_chatPage);
    m_chatPage->setFocus();
    m_chatPage->start();
}

void MainWindow::showLogin(const QString& error) {
    m_api.setToken({});
    m_tokens->clear();
    m_loginPage->reset(error);
    m_pages->setCurrentWidget(m_loginPage);
    if (!m_chatPage)
        return;
    m_pages->removeWidget(m_chatPage);
    m_chatPage->deleteLater();
    m_chatPage = nullptr;
}

void MainWindow::notifyAbout(const Message& message) {
    if (!m_tray || isActiveWindow() || message.deviceId == m_deviceId)
        return;
    const QString text = message.attachment ? message.attachment->name : message.text;
    m_tray->showMessage(message.deviceName, text.left(kNotificationLength));
}

void MainWindow::closeEvent(QCloseEvent* event) {
    m_settings.setValue(kGeometryKey, saveGeometry());
    QMainWindow::closeEvent(event);
}
