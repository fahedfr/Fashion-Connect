#ifndef CLIENT_H
#define CLIENT_H

#include "commande.h"
#include <QString>
#include <QDate>
#include <QList>
#include <QMap>
#include <QSqlQueryModel>
#include <QHash>

//  MÉTIERS DE LA VENTE EN GROS (les clients sont des boutiques)
//  Aucune nouvelle table : chaque métier est un attribut de CLIENTS (colonnes ajoutées
//  automatiquement par Client::preparerBase(), voir aussi sql/maj_sans_perte.sql).

// ---- 1) Grille tarifaire : « dès N paquets : -x % » (colonne CLIENTS.GRILLE_TARIF = "20:5;50:10") ----
struct PalierTarif
{
    int paquets = 0;        // à partir de ce nombre de paquets
    double remise = 0.0;    // remise en %
};

// ---- 2) Contrat de saison (colonne CLIENTS.CONTRAT_SAISON) ----
struct LigneContrat
{
    int idProduit = 0;
    QString nom;              // nom du produit (lu dans PRODUIT)
    int paquets = 0;          // paquets promis sur la saison
    double prixPaquet = 0.0;  // prix fixé d'avance
    int livres = 0;           // paquets déjà livrés (commandes « Livrée » de la saison)
    int enRoute = 0;          // paquets en préparation ou en cours de livraison
    int reste() const { return qMax(0, paquets - livres); }
    double montant() const { return paquets * prixPaquet; }
};
struct ContratSaison
{
    QString saison;                  // ex : "Hiver 2026"
    QDate debut, fin;
    QList<LigneContrat> lignes;
    bool existe() const { return !lignes.isEmpty(); }
    int totalPaquets() const;
    int totalLivres() const;
    double montantTotal() const;
    double montantLivre() const;
    int avancement() const;          // % des paquets livrés
    int avancementAttendu() const;   // % de la saison déjà passée
    bool enRetard() const { return avancement() + 15 < avancementAttendu(); }
};

// ---- 3) Pré-commande sur collection (colonne CLIENTS.PRECOMMANDES = "12:10:2026-12-01;...") ----
struct Reservation
{
    QString idClient, nomClient;
    int idProduit = 0;
    int paquets = 0;
    QDate date;
};
struct ModelePrecommande
{
    int idProduit = 0;
    QString nom;
    int total = 0;                    // paquets réservés par toutes les boutiques
    int seuil = 0;                    // à partir de ce total : demande de production à l'Atelier
    QDate demandeEnvoyee;             // invalide = pas encore envoyée
    QList<Reservation> reservations;
    bool seuilAtteint() const { return seuil > 0 && total >= seuil; }
};

// ---- 4) Dépôt-vente (colonnes CLIENTS.DEPOT_VENTE et CLIENTS.HISTO_DEPOT) ----
struct LigneDepot
{
    int idProduit = 0;
    QString nom;
    int paquets = 0;          // paquets laissés chez la boutique
    double prixPaquet = 0.0;  // prix au moment du dépôt
    QDate date;
};
struct ClotureDepot           // une fin de mois : ce qui est vendu, facturé, et ce qui revient au stock
{
    QDate date;
    int vendus = 0;
    double montant = 0.0;
    int retour = 0;
    double montantTtc = 0.0;   // ajouté au crédit de la boutique
};

// ---- 5) Ristourne annuelle (colonnes CLIENTS.AVOIR et CLIENTS.ANNEE_RISTOURNE) ----
struct LigneRistourne
{
    QString id, nom;
    double achats = 0.0;        // commandes livrées de l'année
    double avoirCalcule = 0.0;  // achats x taux (0 sous le seuil)
    double avoirActuel = 0.0;   // avoir pas encore utilisé
    bool eligible = false;      // achats >= seuil
    bool dejaAttribuee = false; // la ristourne de cette année est déjà donnée
};

class Client {
public:
    Client() {}
    Client(const QString &id, const QString &nom, const QString &email, const QString &tel,
           const QString &ville, const QString &statut, const QString &responsable, int delaiPaiement,
           double plafond, double credit);

    QString getId() const { return id; }       QString getNom() const { return nom; }
    QString getEmail() const { return email; } QString getTel() const { return tel; }
    QString getVille() const { return ville; } QString getStatut() const { return statut; }
    QString getResponsable() const { return responsable; }     // personne de contact dans la boutique
    int getDelaiPaiement() const { return delaiPaiement; }      // jours : 0 = comptant, 30, 60, 90
    static QString texteDelai(int jours);                       // "Comptant", "30 jours"...
    static const QList<int> DELAIS;                             // 0, 30, 60, 90
    // nom à mettre après « Bonjour » dans un e-mail : le responsable, sinon le nom de la boutique
    static QString contact(const QString &id, const QString &nomBoutique);
    double getPlafond() const { return plafond; } double getCredit() const { return credit; }

    // Connexion + colonnes des métiers de la vente en gros (ajoutées si la base est ancienne)
    static bool initialiserBase();
    static void preparerBase();

    // CRUD
    bool ajouter();
    bool modifier();
    static bool supprimer(const QString &id, QString *erreur = nullptr);   // refusé s'il reste une dette, un dépôt, un contrat...
    static bool lire(const QString &id, Client &c);
    static QList<Client> tous();
    static QString prochainId();

    // Métiers basiques
    static QSqlQueryModel *afficher(const QString &recherche, const QString &statut,
                                    const QString &colonneTri, bool croissant);   // recherche + tri
    // filtre : "", "Actif", "Inactif", "Nouveaux" (30 jours) ou "Credit" (70 % du plafond utilisé ou plus)
    static QMap<QString, int> statistiques(const QString &critere);               // "STATUT" ou "VILLE"
    // Les 4 chiffres des cartes du haut en UNE seule requête (au lieu de 4 allers-retours vers Oracle)

    // ---- Métier 1 : grille tarifaire ----
    static const QList<PalierTarif> GRILLE_DEFAUT;              // dès 20 paquets -5 %, dès 50 paquets -10 %
    static QList<PalierTarif> grilleTarif(const QString &id, bool *personnalisee = nullptr);
    static bool enregistrerGrille(const QString &id, const QList<PalierTarif> &paliers);   // vide = grille par défaut

    // ---- Métier 2 : contrat de saison ----
    static ContratSaison contrat(const QString &id);            // avec les paquets livrés / en route
    static bool enregistrerContrat(const QString &id, const ContratSaison &c);
    static bool supprimerContrat(const QString &id);
    static QList<QPair<Client, ContratSaison>> contratsEnCours();

    // ---- Métier 3 : pré-commande sur collection ----
    static const int SEUIL_PRECOMMANDE_DEFAUT = 30;             // paquets
    static QList<ModelePrecommande> precommandes();             // un élément par modèle réservé
    static ModelePrecommande precommande(int idProduit);
    static bool reserver(const QString &idClient, int idProduit, int paquets);   // ajoute aux réservations
    static bool annulerReservation(const QString &idClient, int idProduit);
    static int seuilPrecommande(int idProduit);
    static void setSeuilPrecommande(int idProduit, int seuil);
    static void marquerDemandeEnvoyee(int idProduit, bool envoyee = true);
    static bool cloturerPrecommande(int idProduit);              // production lancée : on vide les réservations

    // ---- Métier 4 : dépôt-vente ----
    static QList<LigneDepot> depots(const QString &id);
    static bool deposer(const QString &id, int idProduit, int paquets, QString *erreur);   // sort du stock
    // fin du mois : vendus[i] = paquets vendus de la ligne i ; facturé -> CLIENTS.CREDIT, le reste revient au stock
    static bool cloturerDepot(const QString &id, const QList<int> &vendus, ClotureDepot *resultat,
                              QString *erreur);
    static QList<ClotureDepot> historiqueDepot(const QString &id);
    static QList<QPair<Client, QList<LigneDepot>>> boutiquesEnDepot();

    // ---- Métier 5 : ristourne annuelle ----
    static QList<LigneRistourne> ristournes(int annee, double seuil, double taux);
    static int attribuerRistournes(int annee, double seuil, double taux, double *total);

private:
    QString id, nom, email, tel, ville, statut, responsable;
    int delaiPaiement = 0;
    double plafond = 0, credit = 0;

    static QString lireTexte(const QString &id, const char *colonne);
    static bool ecrireTexte(const QString &id, const char *colonne, const QString &valeur);
    static QString nomProduit(int idProduit);
};

// Adresse du client et sa position sur la carte (CLIENTS.ADRESSE / LATITUDE / LONGITUDE) : client/clientcarte.cpp
// true si une position GPS est enregistrée
bool adresseClient(const QString &idClient, QString *adresse, double *lat, double *lon);
// Centre d'une ville de Tunisie (carte de la page Clients, quand la boutique n'a pas encore d'épingle)
bool positionVille(const QString &ville, double *lat, double *lon);

//  MODULE CLIENT - SUIVI DES BOUTIQUES (partie métier)
//  Tout est calculé à partir des tables existantes (CLIENTS, COMMANDE, CONTENIR, PRODUIT) :
//    - le rythme d'achat d'une boutique (« commande tous les 28 jours ») et sa prochaine commande ;
//    - ce qu'il faut faire : à encaisser, plafond dépassé, à relancer ;
//    - ses articles préférés et ceux à lui proposer.
//  Seule colonne ajoutée : CLIENTS.RELANCES (dernier e-mail ou appel, voir Client::preparerBase).

// Une commande d'une boutique (jamais les annulées)
struct CommandeSuivie
{
    QString id, statut, paiement;
    QDate date, livraison;
    double ht = 0.0;                 // montant de la commande (page Commandes)
    double reste = 0.0;              // TTC encore à payer (avoirs déduits) ; 0 = payée
    QDate echeance;                  // livraison + délai de paiement ; invalide tant qu'elle n'est pas livrée
    int joursRetard() const;         // jours après l'échéance (0 = pas en retard)
};

// Ce qu'il y a à faire pour une boutique : une seule ligne par boutique, la raison la plus pressante.
// Une boutique qui a un paiement en retard n'est pas invitée à recommander : on encaisse d'abord.
struct ActionClient
{
    enum Raison { Encaisser, Plafond, Relancer };
    Raison raison = Relancer;
    QString idClient;
    QString titre;                   // « À encaisser », « Plafond dépassé », « À relancer »
    QString pourquoi;                // la phrase qui l'explique
    QString detail;                  // une précision (commandes concernées, dernière commande)
    double montant = 0.0;            // DT TTC (0 = pas d'argent en jeu)
    int jours = 0;                   // retard en jours
    double enjeu = 0.0;              // pour le classement : argent en jeu, plus lourd quand il attend depuis longtemps
    bool plafondDepasse = false;     // en plus de la raison principale
    bool perdue = false;             // silence très long : à la fin de la liste
    QStringList commandes;           // commandes à encaisser
    QDate ecritLe;                   // dernier contact (e-mail ou appel) pour cette raison
    QDate rappel;                    // appel : le jour choisi pour rappeler
    bool dejaFait() const            // plus rien à faire pour le moment : en bas de la liste
    {
        const QDate auj = QDate::currentDate();
        return rappel.isValid() ? rappel > auj : ecritLe.isValid() && ecritLe.daysTo(auj) < 7;
    }
};

struct SuiviClient
{
    Client client;
    QDate depuis;                    // CLIENTS.DATE_AJOUT
    double credit = 0.0, plafond = 0.0, avoir = 0.0;
    double commandesDues = 0.0;      // TTC restant sur les commandes (en attente ou à crédit)
    double horsCommande = 0.0;       // crédit sans commande : dépôt-vente clôturé, montant saisi dans la fiche
    QList<CommandeSuivie> commandes; // de la plus ancienne à la plus récente
    FideliteClient fidelite;
    int rythme = 0;                  // jours entre deux commandes (0 = pas encore assez de commandes)
    QDate prochaine;                 // prochaine commande attendue
    QString relances;                // CLIENTS.RELANCES
    QString grille;                  // CLIENTS.GRILLE_TARIF ("" = grille par défaut)

    bool actif() const { return client.getStatut() == "Actif"; }
    double du() const { return commandesDues + horsCommande; }   // le même montant partout dans le module
    int pourcentCredit() const;      // part du plafond utilisée (> 100 = dépassé)
    bool creditEleve() const;        // même règle que la carte « Crédit élevé » (70 % du plafond)
    QDate derniere() const { return commandes.isEmpty() ? QDate() : commandes.last().date; }
    double achats(int jours = 365) const;      // HT
    int nbCommandes(int jours = 365) const;
    double enRetard() const;         // TTC dont l'échéance est passée
    int joursAttendue() const;       // jours avant la prochaine commande (négatif = en retard)
    bool aRelancer() const;
    bool perdue() const;             // silence de plus de 4 rythmes et 6 mois (ou un an sans rythme connu)
    QList<ActionClient> actions() const;
};

// Un article acheté par une boutique, ou à lui proposer
struct ArticleClient
{
    int id = 0;
    QString nom, image;
    int paquets = 0;                 // paquets achetés (par elle, ou par les autres boutiques)
    int boutiques = 0;               // à proposer : nombre de boutiques qui l'achètent
    int stock = 0;
    QDate dernier;
};

namespace Suivi {
QHash<QString, SuiviClient> charger(QString *erreur = nullptr);   // toutes les boutiques, en trois requêtes
QList<ActionClient> actions(const QHash<QString, SuiviClient> &suivis);   // les plus urgentes d'abord
QList<ArticleClient> articlesPreferes(const QString &idClient, int nombre = 4);
QList<ArticleClient> articlesAProposer(const QString &idClient, int nombre = 4);   // les plus vendus aux autres, en stock
QHash<QString, QString> articlesParCommande(const QString &idClient);     // CMD-012 -> « Robe volantée × 2 »
QString sujetMail(const ActionClient &action);
QString texteMail(const ActionClient &action, const SuiviClient &suivi);   // proposé dans la fenêtre, modifiable avant l'envoi
// e-mail envoyé, ou appel si « rappel » est donné (le jour où la boutique remonte en haut de la liste)
void noterRelance(const QString &idClient, ActionClient::Raison raison, const QDate &rappel = QDate());
// RELANCES = "E:2026-12-27;R:2026-12-20:T:2027-01-03" (raison : date, puis T = appel : jour du rappel)
QDate relanceLe(const QString &relances, ActionClient::Raison raison, QDate *rappel = nullptr);
}

#endif // CLIENT_H
