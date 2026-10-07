#ifndef LOGIN_H
#define LOGIN_H

#include <QMainWindow>

class Authentification;
class QLabel;

QT_BEGIN_NAMESPACE
namespace Ui {
class Login;
}
QT_END_NAMESPACE

class Login : public QMainWindow
{
    Q_OBJECT

public:
    explicit Login(Authentification *auth, QWidget *parent = nullptr);
    ~Login() override;

private slots:
    void on_connectButton_clicked();
    void on_forgotButton_clicked();
    void on_passwordEye_clicked();

private:
    void afficher(const QString &message, bool succes = false);

    Ui::Login *ui;
    Authentification *m_auth;
    QLabel *m_message;
};

#endif // LOGIN_H
