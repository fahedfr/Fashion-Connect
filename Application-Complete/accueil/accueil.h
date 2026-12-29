#ifndef ACCUEIL_H
#define ACCUEIL_H

#include <QDate>
#include <QList>
#include <QMap>
#include <QString>
#include <QDateTime>
#include <QStringList>

//  MODULE ACCUEIL - partie MÉTIER (code)
//  Toutes les requêtes SQL de la page d'accueil : chiffres du tableau de bord
//  (employés, produits, commandes, chiffre d'affaires) et activité récente.
//  La partie graphique (cartes, placement plein écran) est dans
//  accueilinterface.h / accueilinterface.cpp.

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

//  MODULE ACCUEIL - partie MÉTIER : le mur de notes « à faire »
//
//  Les notes viennent des tables des modules (aucune table, aucune colonne en plus) :
//    - Réparer     : machines « En panne » ou « En maintenance »               (EQUIPEMENT)
//    - Entretien   : entretien dû dans 7 jours ou en retard, demandes en attente (EQUIPEMENT)
//    - Livrer      : commandes à expédier / à livrer dans les 7 jours           (COMMANDE)
//    - Livreur     : commandes qui n'ont pas encore de livreur                  (COMMANDE)
//    - Fabriquer   : paquets qui manquent à une commande, articles presque épuisés
//    - Fournisseur : demandes d'achat à envoyer, à recevoir ou à payer, matières sous leur seuil
//    - Perso       : les notes écrites à la main par l'utilisateur
//
//  Une commande ne donne qu'UNE note : sa prochaine étape (fabriquer, puis livreur, puis livraison).
//
//  Jeter une note ne change rien dans la base : la note est « faite » et va dans la corbeille du mur.
//  Quand la fiche est vraiment réglée, la note jetée est classée : si la même machine retombe en panne,
//  une nouvelle note apparaît. Notes perso, ordre et corbeille : QSettings, pour chaque utilisateur.
//  La partie graphique est dans murnotes.h / murnotes.cpp.
//
//  « Ma liste à faire » (maliste.h, après la connexion) lit les mêmes notes pour TOUS les postes :
//  maListe() ne garde que ce que le poste a le droit de voir (parametres/droits.h) et ajoute
//    - Devis       : à envoyer, sans réponse ou bientôt expiré                  (DEVIS)
//    - Client      : boutiques à encaisser ou à relancer                        (module Client)
//    - Planning    : plannings des employés à valider                           (administrateur)
//    - Encaisser   : livraisons faites, pas encore payées                       (livreur : les siennes)
//  Un « Fait » coché dans la liste est aussi fait sur le mur, et l'inverse.

struct NoteAFaire
{
    enum Genre { Reparer, Entretien, Livrer, Livreur, Fabriquer, Fournisseur, Perso, NB_GENRES,
                 // seulement dans « Ma liste à faire », jamais sur le mur
                 Devis = NB_GENRES, Client, Planning, Encaisser, NB_TOUS };
    enum Urgence { Calme, Bientot, Urgent };
    // ce que le bouton « Mettre à jour la fiche » fait vraiment (MainWindow::mettreAJourFicheNote)
    enum Suite { Aucune, MachineEnMarche, NoterEntretien, AvancerCommande, ChoisirLivreur, MarquerFabrique,
                 LancerProduction, AvancerAchat, OuvrirAchats, EncaisserCommande };

    QString cle;               // unique, contient l'état : « reparer:3:En panne »
    Genre genre = Perso;
    Urgence urgence = Calme;
    QString reference;         // CMD-004, EQP-003... (vide : note perso)
    QString titre, detail;
    QDate echeance;            // peut être vide
    QString cible;             // identifiant dans la base
    Suite suite = Aucune;
    QString texteSuite;        // texte du bouton : « Marquer livrée »
    bool demande = false;      // entretien demandé par un employé
    int papier = 0;            // note perso : couleur choisie

    QString quand() const;     // « Retard 3 jours », « Aujourd'hui », « Dans 4 jours »
    bool perso() const { return genre == Perso; }
};

// Une note de la corbeille du mur
struct NoteJetee
{
    NoteAFaire note;
    QDateTime date;
    bool reglee = false;       // la fiche est réglée dans la base : la note n'a plus à revenir
};

// Le planning du jour de l'employé connecté
struct MaJournee
{
    bool prevue = false;       // un créneau existe pour aujourd'hui
    bool repos = false;
    QString debut, fin;        // « 09:00 », « 17:00 »
    QString tache;             // « Couture des robes »
};

struct RappelNote
{
    QString cle, titre, detail;
    QDateTime quand;
};

class NotesAFaire
{
public:
    static const int JOURS_AVANT = 7;          // livraisons et entretiens montrés 7 jours avant
    static const int SEUIL_STOCK_FAIBLE = 2;   // paquets (même seuil que les notifications)
    static const int JOURS_CORBEILLE = 30;     // comme les autres corbeilles de l'application
    static const int LONGUEUR_PERSO = 140;
    static const int JOURS_CLIENT = 7;         // une boutique cochée revient après 7 jours si rien n'a changé
    static const int MAX_CLIENTS = 5;          // boutiques montrées dans « Ma liste à faire »

    static QList<NoteAFaire> lister();                    // le mur : sans les notes jetées, dans l'ordre
    static QString nomGenre(NoteAFaire::Genre genre);     // « Réparer », « Entretien »...

    static void jeter(const NoteAFaire &n);
    static void remettre(const QString &cle);
    static QList<NoteJetee> jetees();                     // la plus récente d'abord

    // ---- « Ma liste à faire » (tous les postes) ----
    static QList<NoteAFaire> maListe();                   // les plus urgentes d'abord
    static bool suitePermise(const NoteAFaire &n);        // le poste a le droit de faire cette mise à jour
    static MaJournee maJournee();
    static void rappeler(const NoteAFaire &n, const QDateTime &quand);   // quand vide : plus de rappel
    static QList<RappelNote> rappels();                   // le plus proche d'abord
    static QList<NoteJetee> faitesAujourdhui();           // « Fait » coché aujourd'hui (mur et liste)
    static bool ouvrirALaConnexion();                     // « Ne plus l'ouvrir aujourd'hui » n'est pas coché
    static void pasAujourdhui(bool oui);

    static void enregistrerPerso(NoteAFaire &n);          // cle vide : nouvelle note
    static void garderOrdre(const QStringList &cles);     // notes déplacées à la main
};

#endif // ACCUEIL_H
