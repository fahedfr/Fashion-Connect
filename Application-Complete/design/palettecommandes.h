#ifndef PALETTECOMMANDES_H
#define PALETTECOMMANDES_H
// =============================================================================
//  v49 : « Command Palette » (reel crownzdesigns, 20 menu animations, n° 10) : Ctrl + K
//  ouvre une petite fenêtre de recherche au centre : on tape « stock », « archives »,
//  « sombre »... et Entrée ouvre le module ou lance l'action. Flèches haut / bas pour choisir.
// =============================================================================
#include <QList>
#include <QString>
#include <functional>

class QWidget;

namespace PaletteCommandes {
struct Commande
{
    QString titre, groupe, motsCles;
    std::function<void()> action;
};
void ouvrir(QWidget *fenetre, const QList<Commande> &commandes);
}

#endif // PALETTECOMMANDES_H
