#pragma once

#include "core/ApiClient.h"

#include <QObject>

/// Signing in, registering and resetting a password with the server (ADR 0004).
class AccountClient final : public QObject {
    Q_OBJECT

public:
    AccountClient(ApiClient& api, QString deviceId, QString deviceName, QObject* parent = nullptr);

    void signIn(const QString& email, const QString& password);
    /// Also sends a new code to an address that is registered but not confirmed yet.
    void signUp(const QString& email, const QString& password);
    void verifyEmail(const QString& email, const QString& password, const QString& code);
    void requestPasswordReset(const QString& email);
    void resetPassword(const QString& email, const QString& code, const QString& newPassword);

signals:
    void signedIn(const QString& token, const QString& email);
    /// The server has mailed a code that confirms the address.
    void verificationNeeded();
    void resetCodeSent();
    void failed(const QString& reason);

private:
    /// Sends a request that answers with a session.
    void openSession(const QString& path, QJsonObject body);

    ApiClient& m_api;
    QString m_deviceId;
    QString m_deviceName;
};
