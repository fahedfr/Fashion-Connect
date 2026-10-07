#ifndef AUTHENTIFICATION_H
#define AUTHENTIFICATION_H

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

// =============================================================================
//  Identification + employés de "Dar el san3aa"
//  (repris du module Employé de Caserne Connectée, adapté à l'atelier)
//
//  - mot de passe jamais conservé : sel aléatoire + empreinte PBKDF2-HMAC-SHA256
//  - 5 échecs de connexion => compte bloqué
//  - mot de passe oublié : code à 6 chiffres, 15 minutes, usage unique
//  - droits d'accès par page : Complet / Lecture / Aucun (propres à chaque employé)
//  - données enregistrées dans un fichier JSON local (charger() / enregistrer()
//    sont les deux seules fonctions à réécrire pour passer à Oracle)
// =============================================================================

// Pages de l'application soumises aux droits (même ordre que la barre latérale, sans l'accueil)
enum Module { M_EMPLOYES, M_PRODUITS, M_COMMANDES, M_CLIENTS, M_FOURNISSEURS, M_EQUIPEMENTS, NB_MODULES };
enum Droit  { DROIT_AUCUN = 0, DROIT_LECTURE = 1, DROIT_COMPLET = 2 };

// Une fiche employé = l'employé + son compte de connexion
struct FicheEmploye
{
    int id = 0;
    QString nom, prenom, poste, departement, telephone, statut, role, email, identifiant;
    QDate dateEmbauche;

    // Compte (le mot de passe lui-même n'est jamais conservé)
    QByteArray sel, empreinte;
    int essaisEchoues = 0;
    bool bloque = false;
    QVector<int> droits;                 // un Droit par module (vide : droits par défaut du rôle)

    // Réinitialisation « mot de passe oublié »
    QByteArray empreinteCode;
    QDateTime expirationCode;
    bool codeUtilise = true;
    int essaisCode = 0;

    QString nomComplet() const { return (prenom + QLatin1Char(' ') + nom).trimmed(); }
};

// Une connexion d'un compte (qui est entré, depuis quand, est-il encore là ?)
struct SessionConnexion
{
    QString id, identifiant, nomComplet, role, moduleNom;
    QDateTime debut, dernierSignal, fin;
    bool enLigne = false;
};

class Authentification
{
public:
    static constexpr int ESSAIS_MAX = 5;           // essais avant blocage
    static constexpr int DUREE_CODE_MINUTES = 15;  // validité du code de réinitialisation
    static constexpr int ESSAIS_CODE_MAX = 5;      // un code est annulé après 5 saisies fausses

    explicit Authentification(const QString &fichier = QString());

    // ---- Connexion ----
    enum class Connexion { Ok, IdentifiantInconnu, MotDePasseIncorrect, CompteBloque };
    Connexion connecter(const QString &identifiant, const QString &motDePasse, int *essaisRestants = nullptr);

    // ---- Mot de passe oublié ----
    enum class Reinitialisation { Ok, EmailInconnu, AucunCode, CodeIncorrect, CodeExpire, CodeDejaUtilise, MotDePasseInvalide };
    Reinitialisation genererCode(const QString &email, QString *code);   // code en clair renvoyé une seule fois
    Reinitialisation reinitialiser(const QString &email, const QString &code, const QString &nouveauMotDePasse);
    QDateTime expirationCode(const QString &email) const;

    // ---- Employés et comptes ----
    const QVector<FicheEmploye> &employes() const { return liste; }
    const FicheEmploye *trouver(const QString &identifiant) const;
    const FicheEmploye *trouverParEmail(const QString &email) const;
    int prochainId() const;
    bool ajouter(FicheEmploye fiche, const QString &motDePasse);
    bool modifier(const QString &identifiant, const FicheEmploye &nouvelle, const QString &nouveauMotDePasse);
    bool supprimer(const QString &identifiant);
    int nombreComptesBloques() const;
    int nombreAdministrateurs() const;          // comptes « Responsable Employés »

    // ---- Sessions : qui est connecté ? (fichier partagé entre toutes les fenêtres ouvertes) ----
    static constexpr int DELAI_PRESENCE_SECONDES = 45;   // sans signal depuis 45 s : considéré déconnecté
    QString ouvrirSession(const QString &identifiant);   // renvoie l'identifiant de la session
    void signalerPresence(const QString &idSession) const;
    void fermerSession(const QString &idSession) const;
    QVector<SessionConnexion> sessions() const;          // de la plus récente à la plus ancienne

    // ---- Droits d'accès ----
    Droit droit(const FicheEmploye &compte, int module) const;
    static QVector<int> droitsParDefaut(const QString &role);
    static QStringList roles();                 // un rôle par module + Employé
    static QString roleAdministrateur();        // « Responsable Employés » : gère comptes, rôles et droits
    static int moduleDuRole(const QString &role); // module dont le rôle est responsable (-1 : aucun)
    static QStringList statuts();               // Actif, En congé, Absent
    static QString nomModule(int module);       // « Employés », « Produits »…

    // Règle commune : 8 caractères minimum, au moins une lettre et un chiffre
    static bool motDePasseValide(const QString &motDePasse, QString *raison = nullptr);

private:
    QString fichier;
    QString fichierSessions;
    QVector<FicheEmploye> liste;

    static QByteArray hacher(const QString &secret, const QByteArray &sel);
    static bool egales(const QByteArray &a, const QByteArray &b);   // comparaison à temps constant
    static void definirMotDePasse(FicheEmploye &f, const QString &motDePasse);
    FicheEmploye *trouverModifiable(const QString &identifiant);
    FicheEmploye *trouverParEmailModifiable(const QString &email);
    void donneesDeDemonstration();
    void charger();
    void enregistrer() const;
};

#endif // AUTHENTIFICATION_H
