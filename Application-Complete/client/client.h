#ifndef CLIENT_H
#define CLIENT_H
#include <QString>
#include <QDate>
#include <QList>
#include <QMap>
#include <QSqlQueryModel>

// =============================================================================
//  MÉTIERS DE LA VENTE EN GROS (les clients sont des boutiques)
//  Aucune nouvelle table : chaque métier est un attribut de CLIENTS (colonnes ajoutées
//  automatiquement par Client::preparerBase(), voir aussi sql/maj_sans_perte.sql).
// =============================================================================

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

#endif
