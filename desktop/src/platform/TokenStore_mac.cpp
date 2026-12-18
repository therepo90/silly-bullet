// Not built or tried on a Mac yet.
#include "platform/TokenStore.h"

#include <QtGlobal>
#include <Security/Security.h>

namespace {

constexpr auto kService = "SillyBullet";

template <typename Ref> class CfOwner final {
public:
    explicit CfOwner(Ref ref) : m_ref(ref) {}
    ~CfOwner() {
        if (m_ref)
            CFRelease(m_ref);
    }
    Q_DISABLE_COPY_MOVE(CfOwner)
    Ref get() const { return m_ref; }

private:
    Ref m_ref;
};

class KeychainStore final : public TokenStore {
public:
    explicit KeychainStore(const QString& server) : m_account(server.toCFString()) {}

    QString load() const override {
        const CfOwner query(this->query());
        CFDictionarySetValue(query.get(), kSecReturnData, kCFBooleanTrue);
        CFTypeRef found = nullptr;
        if (SecItemCopyMatching(query.get(), &found) != errSecSuccess)
            return {};
        const CfOwner data(static_cast<CFDataRef>(found));
        return QString::fromUtf8(QByteArray::fromCFData(data.get()));
    }

    void save(const QString& token) override {
        clear();
        const CfOwner query(this->query());
        const CfOwner data(token.toUtf8().toCFData());
        CFDictionarySetValue(query.get(), kSecValueData, data.get());
        if (SecItemAdd(query.get(), nullptr) != errSecSuccess) {
            qWarning("Cannot save the session; you will have to sign in again");
        }
    }

    void clear() override {
        const CfOwner query(this->query());
        SecItemDelete(query.get());
    }

private:
    CFMutableDictionaryRef query() const {
        CFMutableDictionaryRef query = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks,
                                                                 &kCFTypeDictionaryValueCallBacks);
        const CfOwner service(QString(kService).toCFString());
        CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
        CFDictionarySetValue(query, kSecAttrService, service.get());
        CFDictionarySetValue(query, kSecAttrAccount, m_account.get());
        return query;
    }

    CfOwner<CFStringRef> m_account;
};

} // namespace

std::unique_ptr<TokenStore> TokenStore::forServer(const QString& server) {
    return std::make_unique<KeychainStore>(server);
}
