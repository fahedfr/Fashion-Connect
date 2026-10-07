#ifndef EMPLOYEDIALOGS_H
#define EMPLOYEDIALOGS_H

#include "authentification.h"

#include <QDialog>
#include <QPointer>

class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPushButton;
class QTimer;

// Petit message animé (succès / erreur) affiché en haut de la fenêtre puis qui s'efface.
void afficherMessage(QWidget *fenetre, const QString &texte, bool succes = true);

// Style commun des boîtes de dialogue (couleurs de l'application).
QString styleDialogue();

// -----------------------------------------------------------------------------
//  Fiche employé : ajout, modification ou consultation (+ compte et droits d'accès)
// -----------------------------------------------------------------------------
class EmployeDialog : public QDialog
{
    Q_OBJECT
public:
    enum Mode { Ajout, Modification, Consultation };

    // droitsModifiables : le compte connecté peut régler le rôle et les droits de cette fiche
    EmployeDialog(Mode mode, const FicheEmploye &fiche, const Authentification &auth,
                  bool droitsModifiables, QWidget *parent = nullptr);

    FicheEmploye fiche() const;      // la fiche saisie (valable après accept())
    QString motDePasse() const;      // vide en modification si le mot de passe n'est pas changé
    void bloquerIdentifiant();       // son propre compte : l'identifiant de session ne change pas

private slots:
    void valider();
    void roleChange();
    void majIdentifiant();

private:
    QWidget *champ(const QString &titre, QWidget *w);
    QWidget *champMotDePasse(QLineEdit *edit);
    void erreur(const QString &message, QWidget *fautif);
    void effacerErreur();
    void afficherDroits(const QVector<int> &droits);

    Mode mode;
    const Authentification &auth;
    FicheEmploye original;
    bool droitsModifiables;
    bool identifiantTouche = false;
    bool emailTouche = false;
    bool initialisation = true;

    QLineEdit *leNom, *lePrenom, *leTel, *leEmail, *leIdentifiant, *lePwd, *lePwd2;
    QComboBox *cbPoste, *cbDepartement, *cbStatut, *cbRole;
    QComboBox *cbDroits[NB_MODULES];
    QDateEdit *deDate;
    QLabel *lbErreur;
    QWidget *fautifCourant = nullptr;
    FicheEmploye resultat;
    QString mdpSaisi;
};

// -----------------------------------------------------------------------------
//  Mot de passe oublié : e-mail -> code à 6 chiffres -> nouveau mot de passe
// -----------------------------------------------------------------------------
class MotDePasseOublieDialog : public QDialog
{
    Q_OBJECT
public:
    MotDePasseOublieDialog(Authentification &auth, const QString &emailInitial, QWidget *parent = nullptr);

private slots:
    void envoyerCode();
    void reinitialiser();
    void tictac();

private:
    QWidget *champMotDePasse(QLineEdit *edit);

    Authentification &auth;
    QLineEdit *leEmail, *leCode, *lePwd, *lePwd2;
    QPushButton *btnEnvoyer, *btnValider;
    QLabel *lbInfo, *lbCompte, *lbErreur;
    QWidget *panneauCode;
    QTimer *minuteur;
    QString emailEnvoye;
};

#endif // EMPLOYEDIALOGS_H
