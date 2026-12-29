#ifndef FOURNISSEUR_H
#define FOURNISSEUR_H

#include <QDate>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtNumeric>
#include <QDateTime>
#include <QList>
#include <QPair>
#include <QMap>

//  MODULE FOURNISSEURS - partie MÉTIER (code) : table FOURNISSEUR (Oracle)
//  Toutes les requêtes SQL du module sont ici (classe Fournisseur).
//  La partie graphique (page Fournisseurs, étoiles, statistiques) est dans
//  fournisseurinterface.h / fournisseurinterface.cpp.

// One supplier row (loaded from / saved to the Oracle table FOURNISSEUR).
struct SupplierData
{
    QString id;
    QString name;
    QString type;
    QString contact;
    QString country;
    QString status;
    QString flag;
    QDate date;
    // Localisation (colonnes ADRESSE, LATITUDE, LONGITUDE ; vides si pas encore renseignées)
    QString adresse;
    double latitude = qQNaN();
    double longitude = qQNaN();
    bool aPosition() const { return !qIsNaN(latitude) && !qIsNaN(longitude); }
    QString tempsProd;   // Chrono Arduino : dernier temps de production « MM:SS » (colonne TEMPS_PROD)
};

// Indicatif et nombre de chiffres du téléphone pour chaque pays.
// Même ordre que la liste « Pays » du formulaire : Tunisie, France, Chine.
struct PhoneRule
{
    const char *country;
    const char *dial;
    int digits;
    const char *example;
};
inline constexpr PhoneRule kPhoneRules[] = {
    {"Tunisie", "+216", 8,  "12345678"},
    {"France",  "+33",  9,  "612345678"},   // sans le 0 du début
    {"Chine",   "+86",  11, "13800138000"}
};

// Accès à la table FOURNISSEUR : chaque fonction renvoie false et remplit *err en cas d'erreur.
class Fournisseur
{
public:
    static bool emailValide(const QString &email);                                        // contrôle de saisie
    static bool lister(QVector<SupplierData> &out, QVector<int> &ratings, QString *err);   // Read (+ évaluations)
    static bool ajouter(const SupplierData &s, int rating, QString *err);                 // Create
    static bool modifier(const SupplierData &s, QString *err);                            // Update
    static bool modifierEvaluation(const QString &code, int rating, QString *err);        // Update (étoiles)
    static bool supprimer(const QString &code, QString *err);                             // Delete
    static bool modifierTempsProd(const QString &code, const QString &temps, QString *err);  // Chrono Arduino
    static QString drapeauPays(const QString &country);                                   // "tn", "fr", "cn"

    // Colonnes ADRESSE / LATITUDE / LONGITUDE (ajoutées une fois si la base ne les a pas encore)
    static void preparerBase();
    static bool modifierLocalisation(const QString &code, const QString &adresse, double lat, double lon, QString *err);

    // CONTACT garde son format : « e-mail / +216 12345678 / +216 71234567 (Fixe) »
    // (les autres modules lisent l'e-mail et le téléphone dans cette colonne)
    static QString emailDe(const QString &contact);
    static QStringList telephonesDe(const QString &contact);                              // « +216 12345678 (Fixe) »
    static QString composerContact(const QString &email, const QStringList &telephones);
};

//  ACHATS AUX FOURNISSEURS (même parcours que les ventes, dans l'autre sens : on REÇOIT)
//
//   1) DEMANDE D'ACHAT (DA-001) : fournisseur (e-mail rempli tout seul), articles du stock (tissu, fil,
//      boutons...) + quantité + prix unitaire, remise -> total. Envoyée par e-mail en PDF avec
//      « Accepter » / « Refuser » (page web du serveur de suivi : /a/DA-001/<jeton>).
//      À l'envoi, chaque article devient une ligne de la table ACHAT (« En attente », module Stock).
//   2) BON DE COMMANDE : le fournisseur a accepté (lien, téléphone ou e-mail) -> ACHAT « Acceptée ».
//   3) BON DE RÉCEPTION : « Réceptionner » quand la marchandise arrive -> ACHAT « Reçue » :
//      les quantités entrent dans le stock (ARTICLE_STOCK), l'Atelier revérifie ses demandes.
//   4) FACTURE D'ACHAT : à payer, puis « Payée ».
//   Les achats créés ailleurs (Atelier quand il manque du tissu, page Stock) reçoivent aussi leur
//   demande d'achat : tout est dans le même parcours.
//                                   -> table DEMANDE_ACHAT + ACHAT.NUMERO_DEMANDE

struct LigneAchat
{
    int idArticle = 0;
    QString article, type, couleur, unite;   // lus dans ARTICLE_STOCK
    double quantite = 0;
    double prixUnitaire = 0;
    int idAchat = 0;                         // ligne de la table ACHAT (0 = demande pas encore envoyée)
    QString statutAchat;                     // En attente, Acceptée, Refusée, Reçue

    double montant() const { return quantite * prixUnitaire; }
};

class DemandeAchat
{
public:
    QString numero;                          // DA-001
    int idFournisseur = 0;
    QString fournisseur, email, contact;
    QDateTime date;                          // date et heure de la demande (cachet)
    QDate dateLivraison;                     // livraison souhaitée
    QList<LigneAchat> lignes;
    double remise = 0;
    bool remiseEnPourcent = true;
    QString note;
    QString statut = "Brouillon";            // Brouillon, Envoyée, Acceptée, Refusée, Reçue
    QString canal;                           // réponse : Lien, Téléphone, E-mail
    QDateTime dateReponse;
    QDate dateReception;
    bool payee = false;
    QDate datePaiement;
    QString origine;                         // « Atelier : demande DP-003 », « Page Stock »...

    // calculs (prix unitaire x quantité, total avant / après remise)
    double sousTotal() const;
    double montantRemise() const;
    double total() const;
    QString remiseTexte() const;             // « 5 % », « 20,000 DT » ("" = pas de remise)
    QString verifier() const;
    QString numeroDocument(const QString &prefixe) const { return prefixe + numero.mid(2); }   // BC / BR / FA

    static bool preparerBase(QString *erreur = nullptr);
    static QString prochainNumero();
    bool enregistrer(QString *erreur = nullptr);              // brouillon seulement
    bool charger(const QString &numero);
    static QList<DemandeAchat> lister();                      // + rattache les achats créés ailleurs
    static bool supprimer(const QString &numero, QString *erreur = nullptr);

    // parcours
    static bool envoyer(const QString &numero, QString *erreur = nullptr);    // lignes -> ACHAT « En attente »
    static bool accepter(const QString &numero, const QString &canal, QString *erreur = nullptr);
    static bool refuser(const QString &numero, const QString &canal, QString *erreur = nullptr);
    static bool receptionner(const QString &numero, QString *erreur = nullptr);   // stock +
    static bool payer(const QString &numero, QString *erreur = nullptr);

    // listes
    static QList<QPair<int, QString>> fournisseurs();         // (ID_FOURNISSEUR, nom)
    static QString contactFournisseur(int idFournisseur);
    static QString emailFournisseur(int idFournisseur);
    struct Article { int id = 0; QString nom, type, couleur, unite; double prix = 0, stock = 0, seuil = 0; int idFournisseur = 0; };
    static QList<Article> articles();

    // page web ouverte par le fournisseur (lien de l'e-mail)
    static QString pageWeb(const DemandeAchat &d, const QString &lienAction, const QString &message);
};

//  MODULE STOCK - partie MÉTIER (code)
//
//  1) Articles achetés chez les fournisseurs (tissus, fils, boutons, fermetures...) :
//     quoi, chez qui, combien, à quel prix, seuil d'alerte          -> table ARTICLE_STOCK
//  2) Achats / commandes au fournisseur : En attente -> Acceptée / Refusée -> Reçue
//     (à la réception, la quantité entre dans le stock)                -> table ACHAT
//  3) Stock des produits finis PAR COULEUR et PAR TAILLE : lu dans la page Produits
//     (colonne PRODUIT.STOCK_COULEURS : paquets, prix et composition de chaque couleur) -> aucune table en plus
//
//  La partie graphique (page Stock) est dans stockinterface.h / stockinterface.cpp.

// Un article acheté chez un fournisseur (matière première, fourniture)
struct ArticleStock
{
    int id = 0;
    QString nom;                 // ex : « Lin lavé », « Fil polyester », « Bouton nacre 12 mm »
    QString type;                // Tissu, Fil, Bouton, Fermeture, Accessoire, Emballage
    QString couleur;
    QString unite;               // m, pièce, bobine, kg
    double quantite = 0;         // en stock
    double seuil = 0;            // alerte quand la quantité descend à ce niveau
    double prixUnitaire = 0;     // DT (dernier prix d'achat)
    int idFournisseur = 0;
    QString fournisseur;         // nom (lecture)

    bool enAlerte() const { return quantite <= seuil; }
};

// Un achat (une commande passée au fournisseur)
struct AchatFournisseur
{
    int id = 0;
    int idArticle = 0;
    int idFournisseur = 0;
    QString article, unite, fournisseur;
    double quantite = 0;
    double prixUnitaire = 0;
    QDate date;
    QDate dateReception;
    QString statut;              // En attente, Acceptée, Refusée, Reçue
    QString origine;             // ex : « Atelier : demande DP-3 » (commande créée automatiquement)

    double montant() const { return quantite * prixUnitaire; }
};

class Stock
{
public:
    static const QStringList TYPES;          // types d'articles
    static const QStringList UNITES;
    static const QStringList TAILLES;        // XS, S, M, L, XL, XXL
    static const QStringList STATUTS_ACHAT;  // En attente, Acceptée, Refusée, Reçue

    // crée les tables du module si elles n'existent pas (aucune donnée effacée)
    static bool preparerBase(QString *erreur = nullptr);

    // ---- 1) articles ----
    static QVector<ArticleStock> articles();
    static bool changerQuantite(int idArticle, double delta, QString *erreur = nullptr);   // + entrée / - sortie

    // ---- 2) achats au fournisseur ----
    static QVector<AchatFournisseur> achats();
    static int creerAchat(const AchatFournisseur &a, QString *erreur = nullptr);   // id créé (0 si échec)
    // règles : En attente -> Acceptée / Refusée ; Acceptée -> Reçue (la quantité entre en stock)
    static QStringList statutsSuivants(const QString &statut);
    static bool changerStatutAchat(int idAchat, const QString &statut, QString *erreur = nullptr);
    static bool supprimerAchat(int idAchat, QString *erreur = nullptr);   // seulement En attente / Refusée

    // ---- listes et outils ----
    static QList<QPair<int, QString>> fournisseurs();
    static QString emailFournisseur(int idFournisseur);
};

#endif // FOURNISSEUR_H
