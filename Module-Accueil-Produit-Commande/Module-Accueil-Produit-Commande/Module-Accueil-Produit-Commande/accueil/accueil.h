// MODULES ACCUEIL + PRODUIT + COMMANDE (un dossier par module) - Dar el san3aa : version autonome (style liquide)
#ifndef FUSION_ACCUEIL_ACCUEIL_H_DARSAN3A
#define FUSION_ACCUEIL_ACCUEIL_H_DARSAN3A
#include "darsan3a.h"
#include "produit.h"
#include "commande.h"
#include "commandechart.h"

// =============================================================================
//  accueil/accueil.h
// =============================================================================
#ifndef ACCUEIL_H
#define ACCUEIL_H

// =============================================================================
//  MODULE ACCUEIL - partie MÉTIER (code)
//  Toutes les requêtes SQL de la page d'accueil : chiffres du tableau de bord
//  (employés, produits, commandes, chiffre d'affaires) et activité récente.
//  La partie graphique (cartes, placement plein écran) est dans
//  accueilinterface.h / accueilinterface.cpp.
// =============================================================================

#include <QDate>
#include <QList>
#include <QString>

// Chiffres des 4 cartes du haut de l'accueil
struct ChiffresAccueil
{
    double employes = 0;          // nombre d'employés
    double nouveauxEmployes = 0;  // embauchés depuis le début du mois
    double produits = 0;          // nombre d'articles
    double paquetsStock = 0;      // somme des quantités en stock
    double commandes = 0;         // nombre de commandes
    double enPreparation = 0;     // commandes au statut « Préparation »
    double chiffreAffaires = 0;   // total des commandes non annulées
    double caMois = 0;            // chiffre d'affaires du mois en cours
    double caMoisPrecedent = 0;   // chiffre d'affaires du mois dernier
    // ---- chiffre d'achats et bénéfice (prix d'achat des pièces vendues, PRODUIT.PRIX_ACHAT) ----
    double achats = 0;            // coût d'achat de tout ce qui a été vendu
    double achatsMois = 0;
    double achatsMoisPrecedent = 0;
    int lignesSansPrix = 0;       // lignes de commande dont le produit n'a pas encore de prix d'achat
};

// Prix d'achat d'un article (onglet « Prix d'achat des articles »)
struct PrixAchatProduit
{
    int id = 0;
    QString nom;
    double prixVente = 0;         // PRODUIT.PRIX (une pièce)
    double prixAchat = -1;        // PRODUIT.PRIX_ACHAT (une pièce) ; -1 = pas encore saisi
};

// Une ligne de l'activité récente (une commande)
struct ActiviteAccueil
{
    QString idCommande;
    QString statut;
    QString client;
    QDate date;
    double montant = 0;           // DT (tableau de bord : tableau des dernières commandes)
};

// Chiffre d'affaires d'une période, comparé à la même durée de la période précédente
// (ex : « cette semaine » du lundi à aujourd'hui  <->  la semaine dernière du lundi au même jour)
struct PeriodeCA
{
    QString nom;                   // « Aujourd'hui », « Cette semaine », « Ce mois », « Cette année »
    QString nomPrecedent;          // « Hier », « Semaine dernière »...
    QDate debut, fin;              // période en cours (fin = aujourd'hui)
    QDate debutPrec, finPrec;      // période de comparaison
    double ca = 0, caPrec = 0;     // DT (commandes non annulées)
    int nb = 0, nbPrec = 0;        // nombre de commandes
    double achat = 0, achatPrec = 0;   // DT : coût d'achat des pièces vendues
    int sansPrix = 0;                  // lignes vendues sans prix d'achat (période en cours)

    double benefice() const { return ca - achat; }
    double beneficePrec() const { return caPrec - achatPrec; }
    // taux de bénéfice (marge) en % du chiffre d'affaires ; false si pas de vente
    bool taux(double *pct) const { if (ca <= 0) return false; *pct = benefice() * 100.0 / ca; return true; }
    bool tauxPrec(double *pct) const { if (caPrec <= 0) return false; *pct = beneficePrec() * 100.0 / caPrec; return true; }

    // évolution en % ; false si la période précédente est à 0 (pas de comparaison possible)
    bool evolution(double *pct) const
    {
        if (caPrec <= 0) return false;
        *pct = (ca - caPrec) * 100.0 / caPrec;
        return true;
    }
};

// Une boutique du classement « Meilleures boutiques » (tableau de bord)
struct BoutiqueTop
{
    QString nom;
    double montant = 0;           // DT (commandes non annulées)
    int commandes = 0;
};

// Ventes d'un article (commandes non annulées) : « Ventes récentes » et « Votre progression »
struct VenteArticle
{
    int id = 0;
    QString nom, categorie, image;
    int paquets = 0;              // paquets vendus
    double montant = 0;           // DT (paquets x prix d'un paquet)
};

// Une boutique ajoutée récemment (« Nouveaux clients »)
struct ClientRecent
{
    QString nom, ville;
    QDate date;
};

// « Pouls de l'atelier » (héros de l'accueil) : 3 anneaux
struct PoulsAtelier
{
    int livrees = 0, commandes = 0;      // commandes livrées / toutes les commandes
    int enStock = 0, produits = 0;       // articles avec au moins 1 paquet / tous les articles
    int machinesOk = 0, machines = 0;    // équipements « Fonctionnel » / tous les équipements
};

class Accueil
{
public:
    static PoulsAtelier pouls();
    static QList<double> caParJour(int nbJours);                // CA des nbJours derniers jours (le plus ancien d'abord)
    static QList<VenteArticle> ventesArticles();                // du plus vendu au moins vendu
    static QList<ClientRecent> derniersClients(int nb);         // les nb boutiques ajoutées en dernier
    static int nouveauxClients(int jours);                      // boutiques ajoutées ces derniers jours
    // ---- tableau de bord ----
    static QList<BoutiqueTop> meilleuresBoutiques(int nb);      // les nb boutiques qui achètent le plus
    static int articlesStockFaible(int seuil = 2);              // articles avec <= seuil paquets en stock
    static int commandesDuJour();                               // commandes passées aujourd'hui

    static ChiffresAccueil chiffres();                          // une requête par chiffre (0 si erreur)
    // chiffre d'affaires : aujourd'hui / semaine / mois / année, comparés à la période précédente
    static QList<PeriodeCA> chiffreAffairesParPeriode(const QDate &aujourdhui = QDate::currentDate());
    static QList<double> caParMois(int annee);                  // 12 montants (janvier -> décembre)
    static double caEntre(const QDate &debut, const QDate &fin, int *nbCommandes = nullptr);

    // ---- chiffre d'achats : prix d'achat d'une pièce (PRODUIT.PRIX_ACHAT) x pièces vendues ----
    static void preparerBase();                                 // ajoute PRODUIT.PRIX_ACHAT si besoin (attribut)
    static double achatsEntre(const QDate &debut, const QDate &fin, int *lignesSansPrix = nullptr);
    static QList<double> achatsParMois(int annee);
    static QList<PrixAchatProduit> prixAchat();
    static bool enregistrerPrixAchat(int idProduit, double prix);   // prix < 0 : effacer
    static QList<ActiviteAccueil> dernieresCommandes(int nb);   // les nb commandes les plus récentes
    static QString anciennete(const QDate &date);               // « Aujourd'hui », « Hier », « Il y a 3 jours »
};

#endif // ACCUEIL_H


// =============================================================================
//  accueil/accueilinterface.h
// =============================================================================
#ifndef ACCUEILINTERFACE_H
#define ACCUEILINTERFACE_H

// =============================================================================
//  MODULE ACCUEIL - partie GRAPHIQUE (interface)
//
//  Organisation du module Accueil (dossier accueil/) :
//    - accueil.h / accueil.cpp                   : partie MÉTIER, classe Accueil
//                                                  (requêtes SQL : chiffres du tableau de bord, activité récente)
//    - accueilinterface.h / accueilinterface.cpp : partie GRAPHIQUE
//                                                  (cartes, liens vers les modules, placement plein écran)
//
//  Les méthodes de la page (initialiserModuleAccueil, actualiserAccueil, placerElementsAccueil)
//  sont déclarées dans mainwindow.h (zone MODULE ACCUEIL) et écrites dans accueilinterface.cpp.
// =============================================================================
// (#include "accueil.h" : dans ce fichier)

#endif // ACCUEILINTERFACE_H

#endif // FUSION_ACCUEIL_ACCUEIL_H_DARSAN3A
