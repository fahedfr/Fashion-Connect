#ifndef DROITS_H
#define DROITS_H
// =============================================================================
//  Module Paramètres : DROITS D'ACCÈS selon le poste de l'employé connecté (EMPLOYE.POSTE)
//
//                 Accueil  Employés   Produits  Commandes    Clients   Fournisseurs  Équipements
//  Administrateur  tout     tout       tout      tout         tout      tout          tout
//  Vendeur          -       planning   voir      modifier     modifier   -             -
//  Magasinier       -       planning   modifier   -            -        modifier       -
//  Couturier        -       planning   voir       -            -         -            voir + entretien
//  Livreur          -       planning    -        ses livraisons -        -             -
//  autre poste      -       planning   voir       -            -         -             -
//
//  Seul un administrateur supprime, voit les salaires et les chiffres (page Accueil).
//  Tout se règle dans le tableau de droits.cpp.
// =============================================================================
#include <QString>

class QWidget;

namespace Droits {
enum Niveau { Aucun = 0, Voir = 1, Modifier = 2, Supprimer = 3 };

void ouvrirSession(const QString &login);   // à la connexion : lit le poste dans Oracle
bool sessionOuverte();
bool admin();
bool livreur();                             // ne voit que SES livraisons
int idEmploye();

// module : accueil employe produit commande client fournisseur equipement
bool peut(const QString &module, Niveau niveau);
// pareil, avec un message « Accès réservé » si c'est non
bool exiger(QWidget *parent, const QString &module, Niveau niveau);

bool saLivraison(const QString &idCommande);                             // livreur : la commande lui est affectée
bool notification(const QString &moduleNotif, const QString &cible);     // cette notification le concerne
}

#endif // DROITS_H
