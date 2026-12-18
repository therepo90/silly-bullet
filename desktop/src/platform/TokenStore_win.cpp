#include "platform/TokenStore.h"

#include <QtGlobal>

#include <string>

// clang-format off: windows.h must come before wincred.h
#define NOMINMAX
#include <windows.h>
#include <wincred.h>
// clang-format on

namespace {

class CredentialManagerStore final : public TokenStore {
public:
    explicit CredentialManagerStore(const QString& server)
        : m_target(("SillyBullet:" + server).toStdWString()) {}

    [[nodiscard]] QString load() const override {
        PCREDENTIALW credential = nullptr;
        if (!CredReadW(m_target.c_str(), CRED_TYPE_GENERIC, 0, &credential))
            return {};
        const QString token = QString::fromUtf8(reinterpret_cast<const char*>(credential->CredentialBlob),
                                                static_cast<qsizetype>(credential->CredentialBlobSize));
        CredFree(credential);
        return token;
    }

    void save(const QString& token) override {
        // The API takes writable pointers, so it gets its own copies.
        QByteArray bytes = token.toUtf8();
        std::wstring target = m_target;
        CREDENTIALW credential{};
        credential.Type = CRED_TYPE_GENERIC;
        credential.TargetName = target.data();
        credential.CredentialBlob = reinterpret_cast<LPBYTE>(bytes.data());
        credential.CredentialBlobSize = static_cast<DWORD>(bytes.size());
        credential.Persist = CRED_PERSIST_LOCAL_MACHINE;
        if (!CredWriteW(&credential, 0)) {
            qWarning("Cannot save the session (error %lu); you will have to sign in again", GetLastError());
        }
    }

    void clear() override { CredDeleteW(m_target.c_str(), CRED_TYPE_GENERIC, 0); }

private:
    std::wstring m_target;
};

} // namespace

std::unique_ptr<TokenStore> TokenStore::forServer(const QString& server) {
    return std::make_unique<CredentialManagerStore>(server);
}
