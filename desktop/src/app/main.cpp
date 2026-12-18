#include "ui/MainWindow.h"
#include "ui/Theme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDesktopServices>
#include <QIcon>
#include <QStandardPaths>
#include <QSysInfo>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("SillyBullet");
    QApplication::setApplicationVersion(SILLYBULLET_VERSION);
    QApplication::setStyle("Fusion");
    QApplication::setWindowIcon(QPixmap::fromImage(Theme::appIcon(256)));

    QCommandLineParser parser;
    const QCommandLineOption server("server", "Address of the SillyBullet server.", "url",
                                    SILLYBULLET_SERVER_URL);
    const QCommandLineOption profile("profile", "Separate settings and login, to run a second copy.", "name");
    parser.addOptions({server, profile});
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(app);

    const QUrl serverUrl(parser.value(server));
    const bool local = serverUrl.host() == u"localhost" || serverUrl.host() == u"127.0.0.1";
    const bool secure = serverUrl.scheme() == u"https" || (serverUrl.scheme() == u"http" && local);
    if (!serverUrl.isValid() || !secure) {
        qCritical("--server must be an https address (http only for localhost)");
        return 1;
    }
    const QString name = parser.value(profile);
    const QString suffix = name.isEmpty() ? QString() : u'-' + name;
    const QString data = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    MainWindow window({.server = serverUrl,
                       .settingsFile = data + "/settings" + suffix + ".ini",
                       .cacheFolder = data + "/files",
                       .deviceName = QSysInfo::machineHostName() + suffix},
                      TokenStore::forServer(serverUrl.toString() + suffix));
    QObject::connect(&window, &MainWindow::openRequested, &app, &QDesktopServices::openUrl);
    window.show();
    return QApplication::exec();
}
