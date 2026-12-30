#ifndef LOGIN_H
#define LOGIN_H

#include <QObject>
#include <QDateTime>
#include <QPoint>
#include <QString>

namespace Ui {
class MainWindow;
}
class QAction;
class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedLayout;
class QVariantAnimation;
class QWidget;

/*
 * Module LOGIN : pilote la page de connexion (pageLogin) du mainwindow.ui unique.
 * Vérifie le login / mot de passe dans la table EMPLOYE d'Oracle, gère l'oeil du mot de passe
 * et la réinitialisation du mot de passe oublié.
 *
 * Design (même univers que l'intro et le site) :
 *  - à gauche, une vitrine animée dessinée en code (fils, logo dans son médaillon, couture qui
 *    tourne, cartes flottantes, slogan, vagues) ;
 *  - à droite, le formulaire : champs avec icônes dessinées (aucun emoji), bouton orange,
 *    erreurs affichées dans la page (le formulaire tremble) au lieu de boîtes de dialogue,
 *    état de la base Oracle en bas.
 * Les champs et boutons de mainwindow.ui sont réutilisés (usernameEdit, passwordEdit,
 * connectButton, forgotButton) : la logique et les requêtes SQL ne changent pas.
 */
class Login : public QObject
{
    Q_OBJECT

public:
    explicit Login(Ui::MainWindow *uiWindow, QWidget *parent = nullptr);

    // Plein écran : replace les éléments de la page de connexion (L x H = taille de la fenêtre)
    void placerElements(int L, int H);

signals:
    void connexionReussie(const QString &login);

protected:
    bool eventFilter(QObject *objet, QEvent *evenement) override;

private slots:
    void on_connectButton_clicked();
    void on_passwordEye_clicked();
    void on_forgotButton_clicked();
    void connexionVisage();            // module Visage : « Se connecter avec le visage »
    void enregistrerVisage();          // module Visage : identifiants vérifiés, puis prise du visage
    void gererVisages();               // module Visage : page « Gérer les Face ID » (administrateur)

private:
    // vérifie login + mot de passe dans EMPLOYE ; idEmploye rempli si trouvé
    bool verifierIdentifiants(const QString &login, const QString &motDePasse, int *idEmploye, bool *erreurBase);
    void construireInterface();
    void afficherErreurLocale(const QString &message);
    void masquerErreurLocale();
    void animerEntree();
    void secouer();
    void majPiste();

    // ---- Mot de passe oublié : code à 6 chiffres envoyé par e-mail (carte liquide) ----
    void construireOubli();
    void basculer(bool versOubli);          // le panneau liquide coule vers l'autre côté
    void envoyerCodeOubli();                // étape 1 : identifiant + e-mail / téléphone de la fiche -> code par e-mail
    void validerCodeOubli();                // étape 2 : code + nouveau mot de passe
    void erreurOubli(const QString &message);
    void allerEtapeOubli(int etape);        // v46 : 0 identité, 1 code + mot de passe, 2 terminé
    void secouerWidget(QWidget *w, QPoint repos);

    Ui::MainWindow *ui = nullptr;
    QWidget *m_parent = nullptr;

    QWidget *m_vitrine = nullptr;      // panneau animé de gauche
    QWidget *m_formulaire = nullptr;   // colonne du formulaire
    QFrame *m_erreur = nullptr;        // message d'erreur dans la page
    QLabel *m_erreurTexte = nullptr;
    QAction *m_oeil = nullptr;         // oeil dans le champ mot de passe
    class PisteConnexion *m_piste = nullptr;   // v48 : bouton « Se connecter » qui s'échappe
    QLabel *m_indice = nullptr;                // « Remplissez les deux champs... »
    QAction *m_cocheIdent = nullptr, *m_cocheMdp = nullptr;
    QVariantAnimation *m_animEntree = nullptr;
    QVariantAnimation *m_animSecousse = nullptr;
    QPoint m_posFormulaire;            // position de repos du formulaire

    QWidget *m_formOubli = nullptr;    // formulaire « mot de passe oublié » (2 étapes)
    QStackedLayout *m_etapesOubli = nullptr;
    QLineEdit *m_oubliIdent = nullptr, *m_oubliContact = nullptr, *m_oubliCode = nullptr, *m_oubliMdp = nullptr, *m_oubliConfirm = nullptr;
    QLabel *m_oubliInfo = nullptr;     // « Code envoyé à r•••@gmail.com »
    QFrame *m_oubliErreur[2] = {nullptr, nullptr};
    QLabel *m_oubliErreurTexte[2] = {nullptr, nullptr};
    QPushButton *m_btnEnvoyerCode = nullptr, *m_btnRenvoyer = nullptr;
    QPoint m_posOubli;
    QWidget *m_barreEtapes = nullptr, *m_coche = nullptr;   // v46 : étapes en haut, coche de la fin
    QLabel *m_oubliFin = nullptr;
    bool m_modeOubli = false;
    QVariantAnimation *m_animBascule = nullptr;
    QVariantAnimation *m_animSecousseOubli = nullptr;
    // le code n'est gardé qu'en mémoire (jamais dans la base), 10 minutes, 5 essais
    QString m_code, m_codeLogin, m_codeEmail;
    int m_codeIdEmploye = 0, m_codeEssais = 0;
    QDateTime m_codeExpire, m_codeEnvoye;
};

#endif // LOGIN_H
