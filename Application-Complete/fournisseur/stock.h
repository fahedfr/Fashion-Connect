#ifndef STOCK_H
#define STOCK_H

// =============================================================================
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
// =============================================================================

#include <QDate>
#include <QList>
#include <QMap>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QVector>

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

#endif // STOCK_H
