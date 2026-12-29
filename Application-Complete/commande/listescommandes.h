#ifndef LISTESCOMMANDES_H
#define LISTESCOMMANDES_H

// =============================================================================
//  MODULE COMMANDE - les 3 listes de la page Commandes : Commandes | Ventes | Livraisons
//  Un seul tableau, un seul style : chaque onglet donne seulement ses lignes (LigneListe).
// =============================================================================
#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>

// Une étape cliquable d'une vente ou d'une livraison
struct EtapeListe
{
    QString texte, etat;               // fait, courant, encours, alerte, refus ou attente (DevisUi::etapeVente)
    QString icone, aide;
    std::function<void()> action;
};

// Une ligne, quel que soit l'onglet
struct LigneListe
{
    QString commande, devis;           // CMD-012 (vide : devis pas encore confirmé), DV-004
    QString numero, sousNumero;        // 1re colonne
    QString client, adresse;
    QString statut, paiement, livreur, livraison, fabrication;
    QString bulleMontant, gps;
    QDate date;                        // date de la commande, du devis ou de la livraison prévue
    double montantHt = 0;
    bool alerte = false;               // livraison en retard : 2e ligne en rouge
    QStringList filtres;               // choix du filtre (« En cours », « À fabriquer », « En retard »...)
    QList<EtapeListe> etapes;
    QString recherche() const
    {
        return QStringList{numero, sousNumero, commande, client, adresse, statut, livreur, livraison}.join(' ');
    }
};

#endif // LISTESCOMMANDES_H
