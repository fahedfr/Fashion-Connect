#ifndef DESIGN_H
#define DESIGN_H

// =============================================================================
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
// =============================================================================

#include <QPainterPath>
#include <QColor>
#include <QFont>
#include <QIcon>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVector>

class QPainter;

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

#endif   // DESIGN_H
