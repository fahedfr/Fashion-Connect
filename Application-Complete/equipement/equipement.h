#ifndef EQUIPEMENT_H
#define EQUIPEMENT_H

// MODULE ÉQUIPEMENTS - partie MÉTIER (code) : classes de la base de données
//   Equipement (CRUD) · Cadenas · Piece · Modele · Planning (requêtes SQL Oracle)
// La partie graphique (dessins, fenêtres, graphique) est dans equipementinterface.h / .cpp.

#include <QDate>
#include <QTime>
#include <QDateTime>
#include <QDialog>
#include <QHash>
#include <QList>
#include <QMap>
#include <QPainterPath>
#include <QPair>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QWidget>
#include <functional>

// =============================================================================
// Equipement
// =============================================================================

// Classe métier : une ligne de la table EQUIPEMENT + les opérations CRUD.
// Toutes les requêtes sont préparées (prepare + bindValue) et passent par
// la connexion unique ouverte par le Singleton Connection.
class Equipement
{
public:
    Equipement();
    Equipement(const QString &nom, const QString &type, const QString &marque,
               const QString &numeroSerie, const QDate &dateAchat, double prixAchat,
               const QString &etat, const QDate &derniereMaintenance, int frequence);

    // Getters
    int id() const { return m_id; }
    QString nom() const { return m_nom; }
    QString type() const { return m_type; }
    QString marque() const { return m_marque; }
    QString numeroSerie() const { return m_numeroSerie; }
    QDate dateAchat() const { return m_dateAchat; }
    double prixAchat() const { return m_prixAchat; }
    QString etat() const { return m_etat; }
    QDate derniereMaintenance() const { return m_derniereMaintenance; }
    int frequence() const { return m_frequence; }
    QString modele() const { return m_modele; }   // colonne MODELE, ex. « Juki DDL-8700 » (vide = inconnu)
    int idModele() const { return m_idModele; }   // numéro dans Modele::lister() (-1 = modèle inconnu)
    int idEmploye() const { return m_idEmploye; } // employé responsable (-1 = aucun)

    // Setters
    void setId(int id) { m_id = id; }
    void setNom(const QString &v) { m_nom = v; }
    void setType(const QString &v) { m_type = v; }
    void setMarque(const QString &v) { m_marque = v; }
    void setNumeroSerie(const QString &v) { m_numeroSerie = v; }
    void setDateAchat(const QDate &v) { m_dateAchat = v; }
    void setPrixAchat(double v) { m_prixAchat = v; }
    void setEtat(const QString &v) { m_etat = v; }
    void setDerniereMaintenance(const QDate &v) { m_derniereMaintenance = v; }
    void setFrequence(int v) { m_frequence = v; }
    void setModele(const QString &v) { m_modele = v; }
    void setIdModele(int v) { m_idModele = v; }
    void setIdEmploye(int v) { m_idEmploye = v; }

    // CRUD
    bool ajouter();            // l'id est généré par la séquence (trigger EQUIPEMENT_TRG), puis relu dans m_id ;
                               // les pièces de départ (modèle ou type) sont écrites dans la colonne PIECES
    bool modifier();           // met à jour la ligne d'id m_id
    bool supprimer(int id);
    static QList<Equipement> lister(QString *erreur = nullptr);   // toute la table

    // Texte de la dernière erreur SQL (vide si tout s'est bien passé)
    QString derniereErreur() const { return m_erreur; }

private:
    int m_id = -1;
    QString m_nom;
    QString m_type;
    QString m_marque;
    QString m_numeroSerie;
    QDate m_dateAchat;
    double m_prixAchat = 0.0;
    QString m_etat;
    QDate m_derniereMaintenance;
    int m_frequence = 90;      // jours entre deux maintenances
    QString m_modele;          // colonne MODELE
    int m_idModele = -1;       // modèle reconnu dans le catalogue
    int m_idEmploye = -1;      // responsable (table EMPLOYE, association UTILISER)

    QString m_erreur;
};

// =============================================================================
// Cadenas
// =============================================================================

// Classe métier : cadenas de sécurité posé par un technicien sur une machine
// (colonnes CADENAS_CODE, CADENAS_RAISON, CADENAS_DATE, CADENAS_TECHNICIEN de EQUIPEMENT).
// Tant qu'un cadenas est posé (CADENAS_CODE rempli), la machine ne peut être ni modifiée ni supprimée.
// Le code secret n'est jamais enregistré : seule son empreinte SHA-256 va dans la base.
class Cadenas
{
public:
    Cadenas();
    Cadenas(int idEquipement, int idEmploye, const QString &raison);

    // Getters
    int id() const { return m_id; }
    int idEquipement() const { return m_idEquipement; }
    int idEmploye() const { return m_idEmploye; }
    QString raison() const { return m_raison; }
    QString technicien() const { return m_technicien; }   // « Prénom Nom », lu par jointure avec EMPLOYE
    QDateTime datePose() const { return m_datePose; }

    // Opérations
    bool poser(const QString &code);      // INSERT : bloque la machine
    bool retirer(const QString &code);    // UPDATE DATE_RETRAIT, seulement si le code est bon

    // Cadenas actifs, rangés par id de machine
    static QMap<int, Cadenas> actifs(QString *erreur = nullptr);
    // Employés pouvant poser un cadenas : (id, « Prénom Nom · Poste »)
    static QList<QPair<int, QString>> techniciens(QString *erreur = nullptr);
    // Empreinte SHA-256 du code, en hexadécimal (64 caractères)
    static QString empreinte(const QString &code);

    QString derniereErreur() const { return m_erreur; }

private:
    int m_id = -1;
    int m_idEquipement = -1;
    int m_idEmploye = -1;
    QString m_raison;
    QString m_technicien;
    QDateTime m_datePose;

    QString m_erreur;
};

// =============================================================================
// Piece
// =============================================================================

// Classe métier : une pièce d'usure d'une machine (colonne PIECES de EQUIPEMENT,
// texte « nom|durée de vie|O ou N|date de changement » séparé par « ; »).
// L'usure est un simple calcul : jours écoulés depuis le dernier changement / durée de vie.
// Les pièces d'une nouvelle machine viennent de son modèle ou, à défaut, de son type.
class Piece
{
public:
    enum Niveau { Bon, Bientot, AChanger };   // vert (< 70 %), orange (70-99 %), rouge (>= 100 %)

    Piece();
    Piece(int idEquipement, const QString &nom, const QDate &dateChangement, int dureeVie,
          bool aChaqueEntretien = false);

    // Getters
    int id() const { return m_id; }
    int idEquipement() const { return m_idEquipement; }
    QString nom() const { return m_nom; }
    QDate dateChangement() const { return m_dateChangement; }
    int dureeVie() const { return m_dureeVie; }
    bool aChaqueEntretien() const { return m_aChaqueEntretien; }   // remise à neuf à chaque entretien fait

    // Calculs d'usure
    int joursEcoules() const;
    int joursRestants() const { return m_dureeVie - joursEcoules(); }   // négatif = en retard
    int usure() const;                                                   // en %, peut dépasser 100
    Niveau niveau() const;

    // Opérations
    bool ajouter();                      // pièce propre à une machine
    bool supprimer();
    bool marquerChangee();               // date de changement = aujourd'hui
    bool modifierDureeVie(int jours);

    // Pièces d'une machine (idEquipement < 0 : toutes les pièces de l'atelier)
    static QList<Piece> lister(int idEquipement, QString *erreur = nullptr);
    // Réécrit toute la colonne PIECES d'une machine
    static bool enregistrer(int idEquipement, const QList<Piece> &pieces, QString *erreur = nullptr);
    // Pièces de départ d'une machine : celles de son modèle, sinon celles de son type
    static QList<Piece> piecesInitiales(const Equipement &machine);
    // Conversion texte de la colonne PIECES <-> liste
    static QList<Piece> depuisTexte(int idEquipement, const QString &texte);
    static QString versTexte(const QList<Piece> &pieces);

    QString derniereErreur() const { return m_erreur; }

private:
    int m_id = -1;
    int m_idEquipement = -1;
    QString m_nom;
    QDate m_dateChangement;
    int m_dureeVie = 1;
    bool m_aChaqueEntretien = false;

    QString m_erreur;
};

// =============================================================================
// Modele
// =============================================================================

// Classe d'aide (pas un métier) : un modèle de machine du catalogue, avec ses pièces.
// Elle aide le métier « Pièces d'usure » : remplir les pièces toutes seules à la saisie.
// Pas de table et aucune liste dans le code : les modèles sont lus dans la base
// (colonnes MARQUE, MODELE, TYPE_EQUIPEMENT, PIECES des machines de EQUIPEMENT).
// La reconnaissance est une simple comparaison de textes « normalisés » : pas d'IA.
class Modele
{
public:
    Modele();
    Modele(const QString &marque, const QString &reference, const QString &type, const QString &description = QString());

    // Getters
    int id() const { return m_id; }
    QString marque() const { return m_marque; }
    QString reference() const { return m_reference; }
    QString type() const { return m_type; }
    QString description() const { return m_description; }
    QString libelle() const { return m_marque + " " + m_reference; }   // « Juki DDL-8700 »
    QString pieces() const { return m_pieces; }   // « nom|durée de vie|O ou N » séparés par « ; »

    // Tout le catalogue, trié par marque puis référence
    static QList<Modele> lister(QString *erreur = nullptr);
    // « ddl 8700 », « DDL-8700 » -> « DDL8700 »
    static QString normaliser(const QString &texte);
    // Modèle correspondant au texte saisi (référence seule ou « marque référence »), nullptr si aucun
    static const Modele *reconnaitre(const QString &saisie, const QString &marque, const QList<Modele> &catalogue);
    // Modèle dont le libellé correspond exactement (colonne MODELE), nullptr si aucun
    static const Modele *parLibelle(const QString &libelle, const QList<Modele> &catalogue);
    // Pièces d'une machine du même type déjà dans la base (même format que pieces()), vide si aucune
    static QString piecesDuType(const QString &type);

    // Enregistre le modèle dans la colonne MODELE de la machine : ses pièces deviennent celles du modèle
    bool creerDepuisMachine(int idEquipement);

    QString derniereErreur() const { return m_erreur; }

private:
    int m_id = -1;
    QString m_marque;
    QString m_reference;
    QString m_type;
    QString m_description;
    QString m_pieces;

    QString m_erreur;
};

// =============================================================================
// Planning
// =============================================================================

// Classe métier : un entretien prévu pour une machine, un jour donné
// (colonne DATE_ENTRETIEN_PREVU de EQUIPEMENT ; les entretiens faits = DATE_DERNIERE_MAINTENANCE).
// Règles du planning :
//   1. pas d'entretien dans le passé ;
//   2. pas d'entretien le dimanche (atelier fermé) ;
//   3. jamais deux machines du même type en entretien le même jour (l'atelier continue à produire).
class Planning
{
public:
    Planning();
    Planning(int idEquipement, const QDate &datePrevue);

    // Getters
    int id() const { return m_id; }
    int idEquipement() const { return m_idEquipement; }
    QDate datePrevue() const { return m_datePrevue; }
    bool fait() const { return m_fait; }

    // Opérations
    bool deplacer(const QDate &nouvelleDate);
    bool marquerFait();   // FAIT = 'O' + date de dernière maintenance = date prévue
                          // + pièces « changées à chaque entretien » remises à neuf

    // Entretiens prévus entre deux dates (incluses)
    static QList<Planning> lister(const QDate &debut, const QDate &fin, QString *erreur = nullptr);
    // Remplace les entretiens non faits par ceux du nouveau planning (transaction)
    static bool enregistrer(const QList<Planning> &nouveaux, QString *erreur = nullptr);

    // Règle violée si la machine est placée ce jour-là (texte vide = autorisé).
    // idIgnore : l'entretien qu'on est en train de déplacer.
    static QString regleViolee(const Equipement &machine, const QDate &jour, const QList<Planning> &planning,
                               const QList<Equipement> &machines, int idIgnore = -1);
    // Calcule un nouveau planning sur [debut, debut + nbJours - 1] sans toucher à la base.
    // dejaPlaces : entretiens à garder (faits) ; nonPlanifiees : explications pour les machines écartées.
    static QList<Planning> generer(const QList<Equipement> &machines, const QSet<int> &sousCadenas,
                                   const QList<Planning> &dejaPlaces, const QDate &debut, int nbJours,
                                   QStringList *nonPlanifiees = nullptr);

    QString derniereErreur() const { return m_erreur; }

private:
    int m_id = -1;
    int m_idEquipement = -1;
    QDate m_datePrevue;
    bool m_fait = false;

    QString m_erreur;
};

// =============================================================================
// Entretien (historique)
// =============================================================================

// Un entretien fait sur une machine : qui, quand, ce qui a été réparé, les pièces changées et ce qui a été
// pris dans le stock (articles du module Stock). Rangé dans la colonne HISTORIQUE_ENTRETIEN de EQUIPEMENT
// (une ligne par entretien, les plus anciens sont retirés si la colonne est pleine) : aucune table en plus.
struct ArticleUtilise
{
    int idArticle = 0;
    QString nom;
    double quantite = 0;
    QString unite;
};

class Entretien
{
public:
    QDate date;
    int idTechnicien = -1;
    QString technicien;           // « Prénom Nom »
    QString travaux;              // ce qui a été réparé / vérifié
    QStringList piecesChangees;
    QList<ArticleUtilise> articles;

    // Ajoute la colonne HISTORIQUE_ENTRETIEN si elle n'existe pas (aucune donnée effacée)
    static bool preparerBase(QString *erreur = nullptr);
    // Historique d'une machine, le plus récent d'abord
    static QList<Entretien> historique(int idEquipement, QString *erreur = nullptr);
    // Enregistre l'entretien + date de dernière maintenance = date de l'entretien
    static bool ajouter(int idEquipement, const Entretien &e, QString *erreur = nullptr);

    QString versTexte() const;
    static Entretien depuisTexte(const QString &ligne);
};

// -----------------------------------------------------------------------------
// Demande d'entretien : un employé signale qu'une machine a besoin d'un entretien (avec la raison).
// Elle arrive dans les notifications ; acceptée, l'IA du planning choisit le jour, l'heure et un
// technicien du bon domaine, libre pendant son service, et l'entretien apparaît dans son planning.
// Une demande par machine, gardée dans la colonne EQUIPEMENT.DEMANDE_ENTRETIEN (pas de nouvelle table).
// -----------------------------------------------------------------------------
class DemandeEntretien
{
public:
    int idEquipement = -1;
    QString machine;                 // nom (lecture)
    QString statut = "En attente";   // En attente, Planifiée, Refusée
    QDateTime dateDemande;
    int idDemandeur = -1;
    QString demandeur;
    QString description;             // pourquoi la machine a besoin d'un entretien
    bool urgente = false;
    QDate jour;                      // planifiée : quand
    QTime debut, fin;
    int idTechnicien = -1;
    QString technicien;
    QString explication;             // pourquoi ce créneau et ce technicien (affichée)

    static const int DUREE_MINUTES = 120;

    static bool preparerBase(QString *erreur = nullptr);
    static QList<DemandeEntretien> lister(QString *erreur = nullptr);       // toutes les demandes (machines qui en ont une)
    static bool enregistrer(const DemandeEntretien &d, QString *erreur = nullptr);
    static bool effacer(int idEquipement, QString *erreur = nullptr);      // entretien fait : la demande s'efface

    // IA du planning : remplit jour / debut / fin / technicien / explication. false = aucun créneau trouvé.
    struct Technicien {
        int id = -1;
        QString nom, poste;
        QMap<QDate, QPair<QTime, QTime>> service;   // heures de travail de chaque jour (planning des employés)
        QSet<QDate> repos;
        bool domaine = false;                        // technicien / mécanicien / maintenance
    };
    static bool planifier(DemandeEntretien &d, const QList<Technicien> &techniciens,
                          const QList<DemandeEntretien> &dejaPlanifiees, const QDate &aPartirDe);
    static bool estDuDomaine(const QString &poste);

    QString versTexte() const;
    static DemandeEntretien depuisTexte(int idEquipement, const QString &texte);
};

#endif // EQUIPEMENT_H
