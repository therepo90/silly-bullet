#pragma once

#include "core/AccountClient.h"
#include "core/ApiClient.h"
#include "platform/TokenStore.h"

#include <QMainWindow>
#include <QSettings>

class ChatPage;
struct Message;
class LoginPage;
class QStackedWidget;
class QSystemTrayIcon;

struct MainWindowOptions {
    QUrl server;
    QString settingsFile;
    QString cacheFolder;
    QString deviceName;
    /// Off in tests: they must not show anything on the desktop.
    bool notifications = true;
};

/// Shows the login until somebody is signed in, then the chat.
class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(const MainWindowOptions& options, std::unique_ptr<TokenStore> tokens,
               QWidget* parent = nullptr);
    ~MainWindow() override;
    Q_DISABLE_COPY_MOVE(MainWindow)

signals:
    /// A web page or a local picture or film to open outside the app.
    void openRequested(const QUrl& url);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    static QString deviceId(QSettings& settings);
    void showChat();
    void showLogin(const QString& error = {});
    void notifyAbout(const Message& message);

    MainWindowOptions m_options;
    QSettings m_settings;
    QString m_deviceId;
    std::unique_ptr<TokenStore> m_tokens;
    ApiClient m_api;
    AccountClient m_accounts;
    QStackedWidget* m_pages;
    LoginPage* m_loginPage;
    ChatPage* m_chatPage = nullptr;
    QSystemTrayIcon* m_tray = nullptr;
};
