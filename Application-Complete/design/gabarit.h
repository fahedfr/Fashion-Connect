#ifndef GABARIT_H
#define GABARIT_H

// =============================================================================
//  GABARIT COMMUN DES MODULES (même place, même taille, même style partout, comme la page Produits)
//   - en haut à droite : les boutons d'action du module (secondaires blancs + le bouton principal pétrole)
//   - la recherche se fait dans la barre du haut de l'application (plus de 2e barre dans la page)
//   - les filtres sont des pastilles (comme « Genre : tous », « Stock : tout » de Produits)
// =============================================================================

#include <QLabel>
#include <QList>
#include <QPixmap>
#include <QString>

class QAbstractScrollArea;

class QBoxLayout;
class QComboBox;
class QDateEdit;
class QFrame;
class QPushButton;
class QToolButton;
class QHBoxLayout;
class QWidget;

namespace Gabarit {

constexpr int HAUTEUR_BOUTON = 38;    // boutons du haut (Essayage, Devis, Imprimer, + Ajouter un article)
constexpr int HAUTEUR_FILTRE = 36;    // pastilles de filtre
constexpr int Y_BOUTONS = 18;         // ligne du titre

void stylePilule(QComboBox *c);                       // pastille + largeur selon le texte
void stylePiluleDate(QDateEdit *d);                     // même pastille pour un choix de date
void styleBoutonHaut(QPushButton *b, bool principal);

// Crée la barre des boutons du haut (enfant de parent) et y range les boutons (leurs signaux sont gardés)
QWidget *barreActions(QWidget *parent, const QList<QPushButton *> &secondaires, QPushButton *principal);
void placerBarre(QWidget *barre, int droite, int y = Y_BOUTONS);    // pages placées à la main
void rangerFiltres(const QList<QWidget *> &filtres, int x, int y); // pages placées à la main
void finirRangee(QWidget *dernier);                                 // pages en layouts : pousse le reste à gauche

// Onglets des « mini modules » (Commandes | Ventes, Fournisseurs | Achats, Stock, Atelier...) : UN seul style
// (celui de l'Atelier) et une seule place (au début de la rangée des filtres). Les boutons deviennent
// cochables et exclusifs ; la pastille pétrole glisse sous l'onglet coché (PastilleOnglet).
QFrame *barreOnglets(const QList<QPushButton *> &onglets, QWidget *parent = nullptr);
void choisirOnglet(QPushButton *onglet);   // coche l'onglet (la pastille glisse), sans émettre clicked
constexpr int HAUTEUR_ONGLETS = 40;

// Boutons d'action des lignes de tableau : même taille, même survol, même place dans tous les modules.
// Ordre partout : Voir, Modifier, (actions du module), Supprimer en dernier ; collés à gauche de la colonne.
constexpr int TAILLE_ACTION = 28;     // bouton carré
constexpr int ICONE_ACTION = 17;      // icône
constexpr int LARGEUR_ACTIONS = 4 * TAILLE_ACTION + 3 * 4 + 12;   // colonne « Actions » (4 boutons)
QWidget *celluleActions(QHBoxLayout **layout);                       // conteneur de la cellule
QToolButton *boutonAction(const QString &icone, const QString &aide); // un bouton (icône :/icons/...)

// Cellules des tableaux : même taille de texte dans tous les modules (12 px, et 11 px pour la 2e ligne)
QWidget *cellule(const QString &haut, const QString &bas = QString(), const QString &couleurHaut = QString(), bool gras = false);
QLabel *badge(const QString &texte);          // Livrée, En cours, Payé, Actif... : la couleur suit le mot
QPixmap iconeRonde(const QString &fond, const QPixmap &dessin, const QString &teinte);   // icône des cartes du haut
inline QPixmap iconeRonde(const QString &fond, const QString &fichier, const QString &teinte) { return iconeRonde(fond, QPixmap(fichier), teinte); }
void barreDefilement(QAbstractScrollArea *zone);   // la barre crème de l'appli, posée avant l'affichage (mode sombre)
QLabel *aligner(QLabel *l);                   // en arabe, un nom en lettres latines se range à droite
QString isoler(const QString &texte);         // en arabe : un nom ou un téléphone garde son sens de lecture

// Libellé d'une ligne : coupé par « … » s'il manque de place (le texte entier dans l'infobulle)
class TexteCoupe : public QLabel
{
public:
    explicit TexteCoupe(const QString &texte = QString(), QWidget *parent = nullptr);
protected:
    void paintEvent(QPaintEvent *) override;
    QSize minimumSizeHint() const override;
};

}

#endif // GABARIT_H
