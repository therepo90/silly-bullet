#pragma once

#include <QWidget>

class AccountClient;
class QLabel;
class QLineEdit;
class QPushButton;

/// One small form that changes with the step: sign in, create an account, type the mailed code, reset a
/// password.
class LoginPage final : public QWidget {
    Q_OBJECT

public:
    LoginPage(AccountClient& accounts, const QString& lastEmail, QWidget* parent = nullptr);

    /// Back to signing in, with the password forgotten.
    void reset(const QString& error = {});

private:
    enum class Step { SignIn, SignUp, VerifyEmail, RequestReset, ResetPassword };

    void show(Step step);
    void submit();
    void sendNewCode();
    /// Keeps the form from being sent twice.
    void startWaiting();
    void stopWaiting();
    void showError(const QString& text);

    AccountClient& m_accounts;
    Step m_step = Step::SignIn;
    QLabel* m_hint;
    QLineEdit* m_email;
    QLineEdit* m_code;
    QLineEdit* m_password;
    QPushButton* m_submit;
    QPushButton* m_signUp;
    QPushButton* m_forgot;
    QPushButton* m_newCode;
    QPushButton* m_back;
    QLabel* m_error;
};
