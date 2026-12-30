#ifndef DESIGN_H
#define DESIGN_H

#include <QPainterPath>
#include <QColor>
#include <QFont>
#include <QIcon>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVector>
#include <QLabel>
#include <QList>
#include <QPixmap>
#include <QImage>

//  Module Design : l'identité visuelle commune de Dar el San3aa
//
//  Une seule source pour l'intro, la connexion, l'accueil et les animations
//  de l'application (sidebar, bandeau des métiers, transitions) :
//    - la palette (pétrole, orange, turquoise...) ;
//    - les polices du site (Playfair Display, Manrope) ;
//    - les icônes au trait (grille 24 x 24, aucun emoji) ;
//    - les cartes flottantes des métiers (un exemple par module) ;
//    - les vagues animées ;
//    - les courbes d'animation (entrée, sortie...).

class QPainter;
class QApplication;

namespace Design {

// ---- Palette ----
inline const QColor PETROLE{"#13878A"};
inline const QColor PETROLE_CLAIR{"#1DA19F"};
inline const QColor PETROLE_FONCE{"#0F6F74"};
inline const QColor MEDAILLON{"#13878A"};
inline const QColor TEAL{"#13878A"};
inline const QColor TEAL_VIF{"#1DA19F"};
inline const QColor TURQUOISE{"#5AA29B"};
inline const QColor TURQUOISE_CLAIR{"#C4ECE2"};
inline const QColor FIL_CLAIR{"#C4ECE2"};
inline const QColor ORANGE{"#E2712B"};
inline const QColor ORANGE_FONCE{"#B9561A"};
inline const QColor PECHE{"#F4C29F"};
inline const QColor CREME_ORANGE{"#FBEADB"};
inline const QColor ENCRE{"#16363A"};
inline const QColor ENCRE_FONCEE{"#0E2A2D"};
inline const QColor TEXTE_DOUX{"#4B6461"};
inline const QColor GRIS{"#8C918A"};
inline const QColor BORDURE{"#EAE2D5"};
inline const QColor FOND_CLAIR{"#FAF6EF"};
inline const QColor BLEU_HIVER{"#4A7391"};
inline const QColor BLEU_PALE{"#E6EDF1"};
inline const QColor VERT{"#3F7A58"};
// ---- Identité « Atelier » (carte de visite) ----
inline const QColor NUIT{"#0F6F74"};      // sidebar, surfaces sombres
inline const QColor MENTHE{"#C4ECE2"};    // menthe du logo
inline const QColor SAUGE{"#5AA29B"};
inline const QColor CREME{"#FAF6EF"};     // fond des pages
inline const QColor LIN{"#F3EDE3"};
inline const QColor PAPIER{"#FFFDF8"};    // cartes
inline const QColor TRAIT{"#EAE2D5"};     // bordures
inline const QColor BRIQUE{"#B4432F"};
inline const QString TITRE_SERIF = "DS Playfair";   // Playfair Display (regular / bold)
// slogan arabe de la carte de visite : Childos Arabic si elle est installée sur l'ordinateur
// (police payante, non fournie), sinon Baloo Bhaijaan 2 Medium (gratuite, fournie). Fixé par chargerPolices().
inline QString ARABE = "DS Baloo Bhaijaan";

// ---- Polices (fichiers fonts/, déclarés dans resources.qrc) ----
inline const QString TITRE    = "DS Playfair Bold";
inline const QString ITALIQUE = "DS Playfair Italic";
inline const QString TEXTE    = "DS Manrope";
inline const QString GRAS     = "DS Manrope ExtraBold";
void chargerPolices();   // une seule fois, avant le premier dessin
// tableaux, menus et bulles : Windows leur donne sa propre police (et la remet à chaque changement de thème)
void policesTableaux(QApplication &app);
QFont police(const QString &famille, double px, double espacement = 100);

// ---- Courbes d'animation ----
double borne(double v);
double phase(double t, double debut, double duree);   // 0 -> 1 entre debut et debut + duree
double sortieCubique(double x);
double sortieQuartique(double x);                      // ~ cubic-bezier(.2,.7,.2,1) du site
double entreeSortie(double x);
double rebond(double x);
QColor alpha(QColor c, double a);

// ---- Icônes au trait (grille 24 x 24) ----
// utilisateur, utilisateurs, cadenas, oeil, oeil-barre, fleche, alerte, flocon, camion, cle, ciseaux,
// tshirt, panier, boite, magasin, tendance, horloge, check, plus, telecharger, calendrier, pouls, etoile
void icone(QPainter &p, const QString &nom, const QRectF &zone, const QColor &couleur, double epaisseur = 2.0);
QIcon iconeQt(const QString &nom, const QColor &couleur, double epaisseur = 2.0);

// ---- Motif d'étoiles à 8 branches (fond de la carte de visite) ----
void fleur(QPainterPath &chemin, const QPointF &centre, double rayon);          // fleur à 8 pétales du logo
void fleurEmboitee(QPainterPath &chemin, const QPointF &centre, double rayon);  // 3 fleurs l'une dans l'autre
void etoile(QPainter &p, const QPointF &centre, double rayon, const QColor &couleur, double epaisseur = 1.0);
void motifEtoiles(QPainter &p, const QRectF &zone, const QColor &couleur, double pas = 96, double epaisseur = 1.0,
                  const QPointF &decalage = QPointF());

// ---- Ombre douce sous une carte ----
void ombre(QPainter &p, const QRectF &r, double rayon, double echelle = 1.0, double force = 1.0);

}   // namespace Design

// Identifiant affiché, même format dans tous les modules que les achats : « DA-011 »
// (les lettres du module, un tiret, le numéro sur 3 chiffres). Seulement l'affichage : la base ne change pas.
// Un code qui a déjà ses lettres les garde (« FOU004 » -> « FOU-004 », « CLI001 » -> « CLI-001 »).
//   CMD commandes · CLI clients · FOU fournisseurs · EQP équipements · EMP employés · ART stock · DA achats

namespace Identifiant {

inline QString formater(const QString &prefixe, const QString &id)
{
    const QString brut = id.trimmed();
    if (brut.isEmpty()) return QStringLiteral("—");
    if (brut.startsWith(prefixe + '-', Qt::CaseInsensitive)) return brut.toUpper();
    bool ok = false;
    const int n = brut.toInt(&ok);
    if (ok) return QString("%1-%2").arg(prefixe).arg(n, 3, 10, QChar('0'));
    // un code (ex. « FOU004 ») : ses lettres, un tiret, ses chiffres
    QString lettres, chiffres;
    for (const QChar c : brut) {
        if (c.isDigit()) chiffres += c;
        else if (c.isLetter() && chiffres.isEmpty()) lettres += c.toUpper();
    }
    if (!chiffres.isEmpty())
        return QString("%1-%2").arg(lettres.isEmpty() ? prefixe : lettres).arg(chiffres.toInt(), 3, 10, QChar('0'));
    return brut.toUpper();
}

inline QString formater(const QString &prefixe, int id) { return formater(prefixe, QString::number(id)); }

} // namespace Identifiant

//  GABARIT COMMUN DES MODULES (même place, même taille, même style partout, comme la page Produits)
//   - en haut à droite : les boutons d'action du module (secondaires blancs + le bouton principal pétrole)
//   - la recherche se fait dans la barre du haut de l'application (plus de 2e barre dans la page)
//   - les filtres sont des pastilles (comme « Genre : tous », « Stock : tout » de Produits)

class QAbstractScrollArea;

class QBoxLayout;
class QComboBox;
class QDateEdit;
class QFrame;
class QPushButton;
class QToolButton;
class QTableWidget;
class QHBoxLayout;
class QWidget;

namespace Gabarit {

constexpr int HAUTEUR_BOUTON = 38;    // boutons du haut (Essayage, Devis, Imprimer, + Ajouter un article)
constexpr int HAUTEUR_FILTRE = 36;    // pastilles de filtre
constexpr int Y_BOUTONS = 18;         // ligne du titre

// ---- Plan commun des pages : mêmes positions et mêmes tailles dans tous les modules ----
constexpr int MARGE = 24;             // bords gauche, droit et bas
constexpr int Y_STATS = 96;           // cartes de chiffres (4 sur une ligne)
constexpr int H_STATS = 86;
constexpr int Y_FILTRES = 198;        // onglets + filtres, sous les cartes de chiffres
constexpr int Y_CONTENU = 248;        // tableau et colonne de droite
constexpr int COLONNE = 290;          // largeur de la colonne de droite
constexpr int ECART = 16;             // entre le tableau et la colonne de droite
constexpr int H_REPARTITION = 176;    // carte « Répartition », en haut de la colonne de droite
constexpr int H_LIGNE = 52;           // ligne de tableau
constexpr int H_ENTETE = 40;          // en-tête de tableau
constexpr int LARGEUR_CONFORT = 1600; // assez large pour garder la colonne à droite des étapes (Ventes, Livraisons, Achats)

QWidget *titrePanneau(const QString &texte, const QString &icone, const QList<QWidget *> &aDroite = {});   // hauteur 30
void styleTableau(QTableWidget *t);   // en-tête, lignes et texte : même taille dans tous les modules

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

//  PDF « maison » : même en-tête que le catalogue des produits dans tous les PDF faits en HTML
//  (bandeau pétrole avec le logo blanc, titre, ligne orange, page blanche, pied de page).

namespace PdfMaison {

// bandeau du haut : logo, titre, sous-titre (« Dar el san3aa · ... »), infos (« Édité le ... · 12 fournisseur(s) »)
QString entete(const QString &titre, const QString &infos, const QString &sousTitre = QString());
// début d'un tableau : ligne d'en-tête pétrole, texte blanc
QString debutTableau(const QStringList &colonnes);
// couleur d'une ligne (une sur deux, très légère sur fond blanc)
QString fondLigne(int ligne);
// pied de page
QString pied();

}

//  Export Excel commun (.xlsx écrit directement, pas besoin d'Excel) aux couleurs de l'appli,
//  et son aperçu dans la page « Imprimer » : même titre, mêmes colonnes et mêmes couleurs que le PDF.

namespace ExcelMaison {

struct Cellule {
    QString texte;    // "\n" = retour à la ligne dans la case
    QColor couleur;   // invalide = couleur normale
    bool gras = false;
};

enum Genre { Titre, SousTitre, Section, Entete, Ligne, Texte, Vide };

struct Rang {
    Genre genre = Ligne;
    QList<Cellule> cellules;
};

struct Feuille {
    QString nom;              // nom de l'onglet (31 caractères au plus)
    QList<double> largeurs;   // largeur de chaque colonne, en caractères
    QList<Rang> rangs;
    int colonnes() const;
};

bool ecrire(const QString &chemin, const QList<Feuille> &feuilles, QString *erreur);

// Aperçu d'une feuille telle qu'Excel l'affichera (lettres de colonnes, numéros de lignes, onglets en bas).
// Retour à la ligne d'une cellule : entre les mots, sauf si un mot (un e-mail...) est plus large que la cellule
int retourLigne(const QString &texte, const QFont &police, double largeur);
QImage apercu(const QList<Feuille> &feuilles, int indexFeuille, int largeurPx, double dpr = 1.0);

} // namespace ExcelMaison

#endif // DESIGN_H
