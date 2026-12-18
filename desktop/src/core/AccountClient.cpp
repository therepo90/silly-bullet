#include "core/AccountClient.h"

#include <utility>

namespace {
constexpr auto kEmailNotVerified = "email_not_verified";
} // namespace

AccountClient::AccountClient(ApiClient& api, QString deviceId, QString deviceName, QObject* parent)
    : QObject(parent), m_api(api), m_deviceId(std::move(deviceId)), m_deviceName(std::move(deviceName)) {}

void AccountClient::signIn(const QString& email, const QString& password) {
    openSession("/auth/login", {{"email", email}, {"password", password}});
}

void AccountClient::signUp(const QString& email, const QString& password) {
    m_api.post("/auth/register", {{"email", email}, {"password", password}}, this,
               [this](const ApiResult& result) {
                   if (result.ok()) {
                       emit verificationNeeded();
                   } else {
                       emit failed(result.error);
                   }
               });
}

void AccountClient::verifyEmail(const QString& email, const QString& password, const QString& code) {
    openSession("/auth/verify", {{"email", email}, {"password", password}, {"code", code}});
}

void AccountClient::requestPasswordReset(const QString& email) {
    m_api.post("/auth/password-reset/request", {{"email", email}}, this, [this](const ApiResult& result) {
        if (result.ok()) {
            emit resetCodeSent();
        } else {
            emit failed(result.error);
        }
    });
}

void AccountClient::resetPassword(const QString& email, const QString& code, const QString& newPassword) {
    openSession("/auth/password-reset", {{"email", email}, {"code", code}, {"password", newPassword}});
}

void AccountClient::openSession(const QString& path, QJsonObject body) {
    body["deviceId"] = m_deviceId;
    body["deviceName"] = m_deviceName;
    m_api.post(path, body, this, [this](const ApiResult& result) {
        const QString token = result.body["token"].toString();
        if (result.ok() && !token.isEmpty()) {
            emit signedIn(token, result.body["user"].toObject()["email"].toString());
        } else if (result.body["code"].toString() == QLatin1String(kEmailNotVerified)) {
            emit verificationNeeded();
        } else {
            emit failed(result.ok() ? tr("The server sent an answer this app does not understand")
                                    : result.error);
        }
    });
}
