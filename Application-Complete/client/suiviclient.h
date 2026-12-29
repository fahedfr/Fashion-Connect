#ifndef SUIVICLIENT_H
#define SUIVICLIENT_H

// =============================================================================
//  MODULE CLIENT - SUIVI DES BOUTIQUES (partie métier)
//  Tout est calculé à partir des tables existantes (CLIENTS, COMMANDE, CONTENIR, PRODUIT) :
//    - le rythme d'achat d'une boutique (« commande tous les 28 jours ») et sa prochaine commande ;
//    - ce qu'il faut faire : à encaisser, plafond dépassé, à relancer ;
//    - ses articles préférés et ceux à lui proposer.
//  Seule colonne ajoutée : CLIENTS.RELANCES (dernier e-mail ou appel, voir Client::preparerBase).
// =============================================================================
#include "client.h"
#include "commande.h"
#include <QDate>
#include <QHash>
#include <QList>
#include <QString>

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

#endif // SUIVICLIENT_H
