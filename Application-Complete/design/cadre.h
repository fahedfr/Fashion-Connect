#ifndef CADRE_H
#define CADRE_H

// =============================================================================
//  MODULE DESIGN - le même cadre pour toute l'application (rien à changer dans les modules)
//
//  Cadre::installer(app) pose un filtre d'événements sur toute l'application :
//
//  1. FENÊTRES (QDialog de tous les modules) : à la première ouverture,
//     - les boutons du bas (Annuler, Fermer, Enregistrer, Valider, Supprimer...) prennent
//       le même style, la même hauteur (38 px) et la même police que les fenêtres de message ;
//     - ils sont rangés au même endroit partout : « Supprimer » à gauche, puis à droite
//       les boutons de retrait (Annuler, Fermer...) et enfin le bouton principal tout à droite.
//     La logique des fenêtres ne change pas : mêmes boutons, mêmes signaux.
//
//  2. RELIEF 3D : les cartes de chiffres (en haut de chaque module) et les cartes des articles
//     suivent le curseur : un reflet de lumière se place sous la souris et l'ombre part à
//     l'opposé, comme une carte qui s'incline vers vous.
// =============================================================================

#include <QString>

class QApplication;
class QWidget;

namespace Cadre {
void installer(QApplication &app);
void relief(QWidget *carte);   // donner le relief 3D à une carte précise (sinon : détection automatique)
QString styleDefilement();     // barre de défilement commune (fine, crème, arrondie)
}

#endif   // CADRE_H
