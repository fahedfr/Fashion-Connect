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
#include <QMap>
#include <QString>

// Prix d'achat d'un article (onglet « Prix d'achat des articles »)
struct PrixAchatProduit
{
    int id = 0;
    QString nom;
    double prixVente = 0;         // PRODUIT.PRIX (une pièce)
    double prixAchat = -1;        // PRODUIT.PRIX_ACHAT (une pièce) ; -1 = pas encore saisi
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

// Une boutique ajoutée récemment (« Nouveaux clients »)
struct ClientRecent
{
    QString nom, ville;
    QDate date;
};

// Ventes (commandes non annulées) d'une période
struct TotalVentes
{
    double ca = 0;                // DT
    int nb = 0;                   // nombre de commandes
    double achat = 0;             // DT : coût d'achat des pièces vendues (PRODUIT.PRIX_ACHAT)
    int sansPrix = 0;             // lignes vendues dont l'article n'a pas encore de prix d'achat
};

// Les ventes de chaque jour, lues en 2 requêtes : tous les totaux de l'accueil en sont tirés
class VentesParJour
{
public:
    static VentesParJour lire();
    TotalVentes entre(const QDate &debut, const QDate &fin) const;
    TotalVentes total() const;
    QList<TotalVentes> parMois(int annee) const;                // 12 totaux (janvier -> décembre)
    // aujourd'hui / semaine / mois / année, comparés à la période précédente
    QList<PeriodeCA> periodes(const QDate &aujourdhui = QDate::currentDate()) const;

private:
    QMap<QDate, TotalVentes> m_jours;
};

// Ventes d'un article (commandes non annulées) : ruban de mots et « Votre progression »
struct VenteArticle
{
    QString nom, categorie;
    int paquets = 0;              // paquets vendus
    double montant = 0;           // DT (paquets x prix d'un paquet)
};

// Tous les chiffres de la page d'accueil
struct ChiffresAccueil
{
    VentesParJour jours;
    int employes = 0, nouveauxEmployes = 0;              // embauchés depuis le début du mois
    int produits = 0, paquetsStock = 0;                  // articles, paquets en stock
    int enStock = 0, stockFaible = 0;                    // articles disponibles, presque épuisés
    int commandes = 0, enPreparation = 0, livrees = 0;
    int commandesDuJour = 0, aLivrer = 0;                // passées aujourd'hui, à livrer aujourd'hui
    int machines = 0, machinesOk = 0;                    // équipements, équipements « Fonctionnel »
    QString meilleureBoutique;
    int nouveauxClients = 0;                             // boutiques ajoutées ces 30 derniers jours
    QList<ClientRecent> derniersClients;                 // les 4 dernières
    QList<VenteArticle> ventes;                          // du plus vendu au moins vendu
};

class Accueil
{
public:
    static constexpr int SEUIL_STOCK_FAIBLE = 2;                // paquets
    static ChiffresAccueil chiffres();
    // ---- prix d'achat d'une pièce (PRODUIT.PRIX_ACHAT) ----
    static void preparerBase();                                 // ajoute PRODUIT.PRIX_ACHAT si besoin (attribut)
    static QList<PrixAchatProduit> prixAchat();
    static bool enregistrerPrixAchat(int idProduit, double prix);   // prix < 0 : effacer
};

#endif // ACCUEIL_H
