#ifndef CONFIRMATION_H
#define CONFIRMATION_H

// =============================================================================
//  Module Design : fenêtre de confirmation commune (« Supprimer le client ? », « Se déconnecter ? »)
//  Le titre dit l'action, le nom de l'élément est surligné, Annuler à gauche, l'action nommée à droite.
// =============================================================================
#include <QString>

class QWidget;

namespace Confirmation {

// « Supprimer le client ? » : quoi = « le client », nom = « Boutique Yasmine ». true = l'utilisateur confirme
bool supprimer(QWidget *parent, const QString &quoi, const QString &nom);
bool confirmerDeconnexion(QWidget *parent, const QString &utilisateur);
bool confirmerAction(QWidget *parent, const QString &titre, const QString &texte, const QString &action, bool danger);

} // namespace Confirmation

#endif // CONFIRMATION_H
