#ifndef FENETRES_H
#define FENETRES_H

// =============================================================================
//  MODULE DESIGN - fenêtres de message communes à TOUS les modules
//  Une seule petite fenêtre au style de l'application (bandeau en dégradé,
//  page claire, coins arrondis, jamais de fond noir) à la place des boîtes
//  grises de Windows (QMessageBox).
//
//  Fenetre::information / warning / critical / question ont la même forme que
//  QMessageBox::information / ... : on remplace seulement « QMessageBox:: » par
//  « Fenetre:: » dans le code des modules, la logique ne change pas.
//
//  Fenetre::onglet / Fenetre::styleOnglets : même style d'onglets partout
//  (celui de l'Atelier : « Demandes de production | Mesures des produits »).
// =============================================================================

#include <QMessageBox>
#include <QString>
#include <QStringList>

class QWidget;

namespace Fenetre {

enum Type { Info, Succes, Alerte, Erreur, Question };

// Fenêtre à plusieurs boutons : renvoie l'index du bouton cliqué, -1 si fermée (croix / Échap).
// principal = bouton en dégradé (-1 : le dernier) ; les autres sont blancs.
int choisir(QWidget *parent, const QString &titre, const QString &texte, const QStringList &boutons,
            Type type = Question, int principal = -1, const QString &detail = QString());

// Message simple (un bouton OK)
void message(QWidget *parent, const QString &titre, const QString &texte, Type type = Info);

// Confirmation : true si l'utilisateur clique sur « oui »
bool confirmer(QWidget *parent, const QString &titre, const QString &texte, const QString &oui = "Confirmer",
               bool danger = false, const QString &non = "Annuler");

// Remplaçants directs de QMessageBox::information / warning / critical / question
QMessageBox::StandardButton information(QWidget *parent, const QString &titre, const QString &texte,
                                        QMessageBox::StandardButtons boutons = QMessageBox::Ok,
                                        QMessageBox::StandardButton parDefaut = QMessageBox::NoButton);
QMessageBox::StandardButton warning(QWidget *parent, const QString &titre, const QString &texte,
                                    QMessageBox::StandardButtons boutons = QMessageBox::Ok,
                                    QMessageBox::StandardButton parDefaut = QMessageBox::NoButton);
QMessageBox::StandardButton critical(QWidget *parent, const QString &titre, const QString &texte,
                                     QMessageBox::StandardButtons boutons = QMessageBox::Ok,
                                     QMessageBox::StandardButton parDefaut = QMessageBox::NoButton);
QMessageBox::StandardButton question(QWidget *parent, const QString &titre, const QString &texte,
                                     QMessageBox::StandardButtons boutons = QMessageBox::Yes | QMessageBox::No,
                                     QMessageBox::StandardButton parDefaut = QMessageBox::NoButton);

// ---- Onglets : même style dans tous les modules ----
QString styleOnglets();           // règles QTabWidget / QTabBar à ajouter à une feuille de style

// ---- Boutons des fenêtres : même style, même hauteur partout ----
//  propriété « role » : principal (pétrole), secondaire (contour), danger (brique)
const int HAUTEUR_BOUTON = 38;
QString styleBoutons();                    // règles QPushButton[role="..."]
QString styleBouton(const QString &role);  // style d'un seul bouton (sans sélecteur de propriété)

} // namespace Fenetre

#endif // FENETRES_H
