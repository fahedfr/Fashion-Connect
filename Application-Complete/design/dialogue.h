#ifndef DIALOGUE_H
#define DIALOGUE_H

// Petites fenêtres communes (message, confirmation) et palette claire des pages.
// Avant dans le module Atelier (AtelierUi) ; gardées ici pour les modules qui les utilisent.

#include <QString>

class QWidget;

namespace Dialogue {
void paletteClaire(QWidget *w);              // fond clair partout (thème sombre de Windows)
// type : "info", "succes", "alerte", "erreur"
void message(QWidget *parent, const QString &titre, const QString &texte, const QString &type = "info");
bool confirmer(QWidget *parent, const QString &titre, const QString &texte, const QString &oui = "Confirmer",
               bool danger = false);
}

#endif // DIALOGUE_H
