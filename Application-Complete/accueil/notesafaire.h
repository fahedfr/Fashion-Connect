#ifndef NOTESAFAIRE_H
#define NOTESAFAIRE_H

// =============================================================================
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
// =============================================================================

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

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

#endif // NOTESAFAIRE_H
