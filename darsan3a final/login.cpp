#include "login.h"
#include "ui_login.h"
#include "appwindow.h"
#include "authentification.h"
#include "employedialogs.h"
#include "pleinecran.h"

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

Login::Login(Authentification *auth, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::Login)
    , m_auth(auth)
{
    ui->setupUi(this);
    centrerContenu(this, size());       // plein écran : la maquette reste centrée
    ui->passwordEdit->setEchoMode(QLineEdit::Password);

    // Message d'état sous le champ du mot de passe (erreur en rouge, succès en vert)
    m_message = new QLabel(ui->connectButton->parentWidget());
    m_message->setGeometry(108, 403, 610, 26);
    m_message->setStyleSheet("font-size:13px; font-weight:600; color:#C0392B; background:transparent;");
    m_message->hide();

    connect(ui->usernameEdit, &QLineEdit::returnPressed, ui->passwordEdit, qOverload<>(&QWidget::setFocus));
    connect(ui->passwordEdit, &QLineEdit::returnPressed, ui->connectButton, &QPushButton::click);
    connect(ui->usernameEdit, &QLineEdit::textEdited, m_message, &QLabel::hide);
    connect(ui->passwordEdit, &QLineEdit::textEdited, m_message, &QLabel::hide);
}

Login::~Login()
{
    delete ui;
}

void Login::afficher(const QString &message, bool succes)
{
    m_message->setStyleSheet(QStringLiteral("font-size:13px; font-weight:600; background:transparent; color:%1;")
                             .arg(succes ? "#1E8E5A" : "#C0392B"));
    m_message->setText(message);
    m_message->show();
}

void Login::on_passwordEye_clicked()
{
    const bool visible = ui->passwordEdit->echoMode() == QLineEdit::Normal;
    ui->passwordEdit->setEchoMode(visible ? QLineEdit::Password : QLineEdit::Normal);
    ui->passwordEye->setText(visible ? QStringLiteral("◉") : QStringLiteral("◎"));
}

void Login::on_connectButton_clicked()
{
    const QString identifiant = ui->usernameEdit->text().trimmed();
    const QString motDePasse = ui->passwordEdit->text();

    if (identifiant.isEmpty()) { afficher(QString::fromUtf8("Saisissez votre identifiant.")); ui->usernameEdit->setFocus(); return; }
    if (motDePasse.isEmpty())  { afficher(QString::fromUtf8("Saisissez votre mot de passe.")); ui->passwordEdit->setFocus(); return; }

    int restants = 0;
    switch (m_auth->connecter(identifiant, motDePasse, &restants)) {
    case Authentification::Connexion::IdentifiantInconnu:
        afficher(QString::fromUtf8("Identifiant inconnu."));
        return;
    case Authentification::Connexion::MotDePasseIncorrect:
        afficher(restants == 1 ? QString::fromUtf8("Mot de passe incorrect. Dernier essai avant le blocage !")
                               : QString::fromUtf8("Mot de passe incorrect. Il vous reste %1 essais.").arg(restants));
        ui->passwordEdit->selectAll();
        ui->passwordEdit->setFocus();
        return;
    case Authentification::Connexion::CompteBloque:
        afficher(QString::fromUtf8("Compte bloqué (%1 échecs). Utilisez « Mot de passe oublié ? ».")
                 .arg(Authentification::ESSAIS_MAX));
        return;
    case Authentification::Connexion::Ok:
        break;
    }

    // le compte est reconnu par son identifiant : l'application s'ouvre sur son module
    const FicheEmploye *compte = m_auth->trouver(identifiant);
    if (!compte) return;
    auto *app = new AppWindow(m_auth, compte->identifiant);
    app->setAttribute(Qt::WA_DeleteOnClose);
    app->showMaximized();
    close();
}

void Login::on_forgotButton_clicked()
{
    QString email;
    if (const FicheEmploye *f = m_auth->trouver(ui->usernameEdit->text()))
        email = f->email;                       // l'adresse du compte saisi est proposée

    MotDePasseOublieDialog dialogue(*m_auth, email, this);
    if (dialogue.exec() == QDialog::Accepted) {
        ui->passwordEdit->clear();
        ui->passwordEdit->setFocus();
        afficher(QString::fromUtf8("Mot de passe modifié : connectez-vous avec le nouveau."), true);
    }
}
