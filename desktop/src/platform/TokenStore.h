#pragma once

#include <QString>
#include <QtClassHelperMacros>
#include <memory>

/// Keeps the session token between starts of the app.
class TokenStore {
public:
    TokenStore() = default;
    virtual ~TokenStore() = default;
    Q_DISABLE_COPY_MOVE(TokenStore)

    /// Empty when there is none.
    [[nodiscard]] virtual QString load() const = 0;
    virtual void save(const QString& token) = 0;
    virtual void clear() = 0;

    /// The system's protected storage: Credential Manager on Windows, Keychain on macOS. One token per
    /// server.
    [[nodiscard]] static std::unique_ptr<TokenStore> forServer(const QString& server);
};
