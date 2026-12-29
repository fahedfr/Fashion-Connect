#ifndef CLIENTGRAPHIQUE_H
#define CLIENTGRAPHIQUE_H

// =============================================================================
//  MODULE CLIENT - petits éléments graphiques partagés par la page, la fiche et le suivi
//    - badges, montants, initiales, jauge de crédit, texte coupé proprement ;
//    - AnneauClients : anneau + légende (même dessin que « Répartition par état » d'Équipements) ;
//    - FilCommandes  : le fil des commandes d'une boutique sur 12 mois (une couture, une fleur par commande).
// =============================================================================
#include "gabarit.h"
#include "suiviclient.h"
#include <QAbstractScrollArea>
#include <QColor>
#include <QLabel>
#include <QList>
#include <QPushButton>
#include <QWidget>
#include <functional>

class QProgressBar;
class QTableWidget;
class QVBoxLayout;

namespace ClientUi {

// communs à tous les modules (design/gabarit.h)
using Gabarit::aligner;
using Gabarit::badge;
using Gabarit::barreDefilement;
using Gabarit::cellule;
using Gabarit::isoler;
using Gabarit::TexteCoupe;

QString montant3(double v);                  // 8097.76 -> « 8 097,760 DT »
QString montantCourt(double v);              // 8097.76 -> « 8 097,76 » (les millimes seulement s'il y en a)
QString montantRond(double v);               // 129948  -> « 129 948 »
QString initiales(const QString &nom);       // « Lina Boutique » -> « LB »
QString villePropre(const QString &ville);   // « tunis » -> « Tunis »
QString attendue(const SuiviClient &s);      // « Dans 12 jours », « Retard 8 jours »
QString couleurAttendue(const SuiviClient &s);
QString nomMois(int mois);                   // 1 à 12 : « janv », « févr »...

QLabel *rond(const QString &nom, int cote, bool actif = true);
QProgressBar *jauge(int pourcent, int hauteur);
void vider(QLayout *l);

QTableWidget *tableau(const QStringList &colonnes, QWidget *parent);   // même tableau que « Liste des clients »
QPushButton *boutonLigne(const QString &texte, bool principal = false);   // petit bouton dans une ligne

} // namespace ClientUi

// -----------------------------------------------------------------------------
class AnneauClients : public QWidget
{
public:
    struct Part { QString libelle; double valeur; QColor couleur; QString cible; };
    explicit AnneauClients(QWidget *parent = nullptr);
    void setParts(const QList<Part> &parts, const QString &centre, const QString &sousCentre);
    std::function<void(const QString &)> clic;      // cible de la part cliquée

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;

private:
    QRectF cercle() const;
    int partSous(const QPointF &pos) const;
    double total() const;
    QList<Part> m_parts;
    QString m_centre, m_sousCentre;
    int m_survol = -1;
};

// -----------------------------------------------------------------------------
class FilCommandes : public QWidget
{
public:
    explicit FilCommandes(const SuiviClient &suivi, QWidget *parent = nullptr);
    std::function<void(const QString &)> clic;      // numéro de la commande cliquée

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
    void resizeEvent(QResizeEvent *) override;

private:
    struct Noeud { QPointF centre; double rayon; int commande; };    // commande = -1 : la prochaine attendue
    void placer();
    double abscisse(const QDate &d) const;
    int noeudSous(const QPointF &pos) const;
    SuiviClient m_suivi;
    QDate m_debut, m_fin;
    QList<Noeud> m_noeuds;
    int m_survol = -1;
};

#endif // CLIENTGRAPHIQUE_H
