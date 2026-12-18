#include "ui/LoginPage.h"

#include "core/AccountClient.h"
#include "ui/Theme.h"

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

constexpr int kIconSide = 72;
constexpr int kFormWidth = 300;

QPushButton* createLink(const QString& text, QWidget* parent) {
    auto* link = new QPushButton(text, parent);
    link->setObjectName("link");
    link->setCursor(Qt::PointingHandCursor);
    return link;
}

} // namespace

LoginPage::LoginPage(AccountClient& accounts, const QString& lastEmail, QWidget* parent)
    : QWidget(parent), m_accounts(accounts), m_hint(new QLabel(this)),
      m_email(new QLineEdit(lastEmail, this)), m_code(new QLineEdit(this)), m_password(new QLineEdit(this)),
      m_submit(new QPushButton(this)), m_signUp(createLink(tr("Create an account"), this)),
      m_forgot(createLink(tr("Forgot password?"), this)), m_newCode(createLink(tr("Send a new code"), this)),
      m_back(createLink(tr("Back to sign in"), this)), m_error(new QLabel(this)) {
    auto* icon = new QLabel(this);
    QPixmap pixmap = QPixmap::fromImage(Theme::appIcon(qRound(kIconSide * devicePixelRatioF())));
    pixmap.setDevicePixelRatio(devicePixelRatioF());
    icon->setPixmap(pixmap);
    auto* title = new QLabel("SillyBullet", this);
    title->setObjectName("title");
    m_hint->setObjectName("muted");
    m_hint->setWordWrap(true);
    m_hint->setTextFormat(Qt::PlainText);
    m_email->setPlaceholderText(tr("E-mail"));
    m_code->setPlaceholderText(tr("Code from the e-mail"));
    m_password->setEchoMode(QLineEdit::Password);
    m_submit->setObjectName("primary");
    m_submit->setCursor(Qt::PointingHandCursor);
    m_error->setObjectName("error");
    m_error->setWordWrap(true);
    m_error->setTextFormat(Qt::PlainText);

    auto* form = new QWidget(this);
    form->setFixedWidth(kFormWidth);
    auto* fields = new QVBoxLayout(form);
    fields->setContentsMargins(0, 0, 0, 0);
    fields->setSpacing(10);
    for (QWidget* field :
         std::initializer_list<QWidget*>{m_hint, m_email, m_code, m_password, m_submit, m_error}) {
        fields->addWidget(field);
    }
    auto* links = new QHBoxLayout;
    links->addWidget(m_signUp);
    links->addWidget(m_back);
    links->addStretch();
    links->addWidget(m_forgot);
    links->addWidget(m_newCode);
    fields->addLayout(links);

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(16);
    layout->addStretch(2);
    layout->addWidget(icon, 0, Qt::AlignHCenter);
    layout->addWidget(title, 0, Qt::AlignHCenter);
    // Centred by stretches: an alignment would ignore that wrapped texts make the form taller.
    auto* centred = new QHBoxLayout;
    centred->addStretch();
    centred->addWidget(form);
    centred->addStretch();
    layout->addLayout(centred);
    layout->addStretch(3);

    connect(m_submit, &QPushButton::clicked, this, &LoginPage::submit);
    for (const QLineEdit* field : {m_email, m_code, m_password}) {
        connect(field, &QLineEdit::returnPressed, this, &LoginPage::submit);
    }
    connect(m_signUp, &QPushButton::clicked, this, [this] { show(Step::SignUp); });
    connect(m_forgot, &QPushButton::clicked, this, [this] { show(Step::RequestReset); });
    connect(m_back, &QPushButton::clicked, this, [this] { show(Step::SignIn); });
    connect(m_newCode, &QPushButton::clicked, this, &LoginPage::sendNewCode);
    connect(&m_accounts, &AccountClient::verificationNeeded, this, [this] { show(Step::VerifyEmail); });
    connect(&m_accounts, &AccountClient::resetCodeSent, this, [this] { show(Step::ResetPassword); });
    connect(&m_accounts, &AccountClient::failed, this, &LoginPage::showError);
    show(Step::SignIn);
}

void LoginPage::reset(const QString& error) {
    m_password->clear();
    show(Step::SignIn);
    showError(error);
}

void LoginPage::show(Step step) {
    stopWaiting();
    m_step = step;
    const bool hasCode = step == Step::VerifyEmail || step == Step::ResetPassword;
    const bool hasPassword = step == Step::SignIn || step == Step::SignUp || step == Step::ResetPassword;
    m_email->setVisible(!hasCode);
    m_code->setVisible(hasCode);
    m_password->setVisible(hasPassword);
    m_signUp->setVisible(step == Step::SignIn);
    m_forgot->setVisible(step == Step::SignIn);
    m_back->setVisible(step != Step::SignIn);
    m_newCode->setVisible(hasCode);
    m_code->clear();
    m_error->clear();
    // The confirmation needs the password typed when registering; a reset asks for a new one.
    if (step == Step::ResetPassword)
        m_password->clear();

    const QString sentTo = tr("We have sent a code to %1. Look in spam too.").arg(m_email->text().trimmed());
    m_password->setPlaceholderText(step == Step::SignIn ? tr("Password")
                                                        : tr("New password, at least 10 characters"));
    switch (step) {
    case Step::SignIn:
        m_hint->clear();
        m_submit->setText(tr("Sign in"));
        break;
    case Step::SignUp:
        m_hint->setText(tr("Create an account. We will send you a code to confirm your e-mail."));
        m_submit->setText(tr("Create account"));
        break;
    case Step::VerifyEmail:
        m_hint->setText(sentTo);
        m_submit->setText(tr("Confirm"));
        break;
    case Step::RequestReset:
        m_hint->setText(tr("We will send you a code to set a new password."));
        m_submit->setText(tr("Send the code"));
        break;
    case Step::ResetPassword:
        m_hint->setText(sentTo);
        m_submit->setText(tr("Set password and sign in"));
        break;
    }
    m_hint->setVisible(!m_hint->text().isEmpty());
    const bool emailKnown = !m_email->text().isEmpty() && hasPassword;
    setFocusProxy(hasCode ? m_code : emailKnown ? m_password : m_email);
    setFocus();
}

void LoginPage::submit() {
    if (!m_submit->isEnabled())
        return;
    const QString email = m_email->text().trimmed();
    const QString password = m_password->text();
    const QString code = m_code->text().trimmed();
    const auto missing = [](const QLineEdit* field) {
        return field->isVisible() && field->text().trimmed().isEmpty();
    };
    if (missing(m_email) || missing(m_password) || missing(m_code)) {
        showError(tr("Fill in every field"));
        return;
    }
    startWaiting();
    switch (m_step) {
    case Step::SignIn:
        m_accounts.signIn(email, password);
        break;
    case Step::SignUp:
        m_accounts.signUp(email, password);
        break;
    case Step::VerifyEmail:
        m_accounts.verifyEmail(email, password, code);
        break;
    case Step::RequestReset:
        m_accounts.requestPasswordReset(email);
        break;
    case Step::ResetPassword:
        m_accounts.resetPassword(email, code, password);
        break;
    }
}

void LoginPage::sendNewCode() {
    startWaiting();
    if (m_step == Step::VerifyEmail) {
        m_accounts.signUp(m_email->text().trimmed(), m_password->text());
    } else {
        m_accounts.requestPasswordReset(m_email->text().trimmed());
    }
}

void LoginPage::startWaiting() {
    m_error->clear();
    m_submit->setEnabled(false);
    m_newCode->setEnabled(false);
}

void LoginPage::stopWaiting() {
    m_submit->setEnabled(true);
    m_newCode->setEnabled(true);
}

void LoginPage::showError(const QString& text) {
    stopWaiting();
    m_error->setText(text);
}
