#ifndef INTRO_H
#define INTRO_H

// =============================================================================
//  Module Intro : ouverture et fermeture animées de Dar el San3aa (« logo reveal »)
//
//  Univers de la carte de visite : fond pétrole, motif d'étoiles à 8 branches,
//  logo menthe et fil orange, « Dar el san3aa » en Playfair, slogan arabe
//  « الصنعة عليك، والباقي علينا », vague avec son fil orange.
//
//  OUVERTURE (≈ 5 s) :
//    1. le motif d'étoiles se dessine en onde depuis le centre ;
//    2. une aiguille tire le fil orange depuis le bord et coud un cercle autour du logo ;
//    3. le logo pivote en 3D et se pose (corps menthe), puis son fil orange se coud
//       en balayage circulaire ; un reflet de lumière le traverse ;
//    4. les lettres de « Dar el san3aa » montent une à une, le slogan arabe apparaît
//       au-dessus d'une ligne de points de couture ;
//    5. sortie : la vague crème (couleur des pages) monte avec son fil orange et couvre
//       l'écran, l'application apparaît derrière, puis l'intro s'efface.
//  Pendant tout ce temps, le logo s'incline vers le curseur et le motif part à l'opposé
//  (effet de profondeur 3D).
//
//  FERMETURE (≈ 3 s, quand on ferme l'application) : l'écran pétrole se pose sur
//  l'application, le logo se recompose, « À bientôt » + slogan, puis tout s'éteint.
//
//  Un clic, Échap, Entrée ou Espace passe directement à la fin.
//  Tout est dessiné avec QPainter (aucun .ui), à partir du temps écoulé.
// =============================================================================

#include <QElapsedTimer>
#include <QPixmap>
#include <QPointF>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>

class QPainter;

class Intro : public QWidget
{
    Q_OBJECT

public:
    enum Mode { Ouverture, Fermeture };
    explicit Intro(QWidget *parent = nullptr, Mode mode = Ouverture);

    // Affiche l'écran (plein écran, première image = fond seul).
    // L'animation ne démarre qu'avec demarrer() : on peut ouvrir la base et
    // construire la fenêtre principale entre les deux sans figer l'animation.
    void afficher();
    void demarrer();

    // Résultat de la connexion Oracle, affiché discrètement en bas
    void setEtatBase(bool connectee);

signals:
    void ecranCouvert();   // ouverture : la vague couvre l'écran -> montrer la fenêtre principale maintenant
    void terminee();       // l'intro a disparu (fenêtre fermée)

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;

private:
    void tic();
    void lancerSortie();
    void preparerGeometrie();

    // dessin, couche par couche
    void dessinerFond(QPainter &p, double t);
    void dessinerFondComplet(QPainter &p);
    void dessinerMotif(QPainter &p, double t);
    void dessinerFil(QPainter &p, double t);
    void dessinerLogo(QPainter &p, double t);
    void dessinerNom(QPainter &p, double t);
    void dessinerSlogan(QPainter &p, double t);
    void dessinerEtat(QPainter &p, double t);
    void dessinerPasser(QPainter &p, double t);
    void dessinerVague(QPainter &p, double sortie);

    double fin() const;          // instant où la sortie démarre seule
    double tLogo() const;        // décalages de la chronologie (la fermeture est plus rapide)

    Mode m_mode;
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
    bool m_demarree = false;
    double m_tSortie = -1;     // instant (s) où la sortie a commencé, -1 = pas encore
    bool m_couvertEmis = false;
    int m_etatBase = -1;       // -1 inconnu, 0 mode local, 1 connectée
    int m_sonsJoues = 0;       // module Paramètres : effets sonores déjà joués (un bit par moment)

    double m_s = 1.0;          // échelle (référence 1440 x 900)
    QPointF m_centre;          // centre du logo
    QPixmap m_corps, m_fil;    // logo : corps menthe, fil orange (à la bonne taille)
    QVector<QPointF> m_chemin; // le fil qui entre et coud le cercle (pas constant)
    QVector<QPointF> m_noeuds; // centres des étoiles du motif
    QPixmap m_fondCache, m_motifCache;   // rapidité : fond et motif complet dessinés une seule fois
    bool m_fondMotif = false;            // le motif est déjà collé dans m_fondCache
    QPixmap m_logoFini, m_halo;          // logo composé (une fois fini) et halo, prêts à copier
    double m_opacite = -1;               // dernière opacité donnée à la fenêtre
    void preparerMotif();
    void opacite(double o);
    QPointF m_inclinaison;     // relief 3D : inclinaison actuelle (-1..1), suit le curseur
};

#endif   // INTRO_H
