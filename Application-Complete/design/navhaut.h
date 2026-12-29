#ifndef NAVHAUT_H
#define NAVHAUT_H

// =============================================================================
//  Module Design : barre de navigation du haut (v45 ; v47 : barre pétrole, pastille crème, lentille de verre)
//
//  Remplace la sidebar verticale (référence : vidéo « Talmo » de mariem) :
//    - en haut à gauche, la marque : logo dans son médaillon + « Dar el San3aa » ;
//    - à côté, la pilule des modules : la pastille du module actif GLISSE d'un module à
//      l'autre en s'étirant (le bord avant part le premier, le bord arrière suit) ;
//      quand la place manque, les modules inactifs ne montrent que leur icône et le module
//      actif s'ouvre (son nom apparaît pendant que la pastille arrive) ;
//    - BoutonTheme : soleil / lune ; VoileTheme : le nouveau thème s'étend en CERCLE à
//      partir du bouton (« dark mode wipe » de la 2e vidéo).
//
//  Tout est dessiné en code (aucune image redessinée à chaque image, aucun minuteur au repos).
// =============================================================================

#include <QElapsedTimer>
#include <QPixmap>
#include <QPointF>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>
#include <functional>

class QVariantAnimation;

class NavHaut : public QWidget
{
public:
    struct Element { QString texte; QString icone; };

    explicit NavHaut(QWidget *parent = nullptr);
    void setElements(const QVector<Element> &elements);
    void activer(int index, bool anime = true);   // la pastille glisse jusqu'à ce module
    int actif() const { return m_actif; }
    // x de départ de la pilule et largeur disponible (entre la marque et les boutons de droite)
    void setZone(int x, int largeur);
    int finMarque() const;                        // x où la marque s'arrête
    void relire();                                // langue changée : les noms n'ont plus la même largeur

    std::function<void(int)> clic;                // clic sur un module (index)

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;

private:
    double largeurPleine(int i) const;
    QVector<double> largeursCibles(int actif) const;
    QVector<double> largeursCourantes() const;
    QRectF rectElement(const QVector<double> &largeurs, int i) const;
    int elementSous(const QPointF &pos) const;
    bool compact() const;

    QVector<Element> m_elements;
    int m_actif = 0, m_ancien = 0, m_survol = -1;
    int m_x = 220, m_largeur = 600;
    QVector<double> m_depart, m_cible;   // largeurs des modules avant / après le changement
    double m_progres = 1.0;              // 0 -> 1 pendant le glissement
    QVariantAnimation *m_anim = nullptr;
    QPixmap m_logo;

    // v46 : « lentille » de verre qui suit la souris d'un module à l'autre (vidéo « Glassy Sidebar »)
    void viserLentille(int index);
    void basculerOuverture();                      // « < / > » : icônes seules ou icônes + noms (gardé sur ce PC)
    QRectF rectBascule(const QVector<double> &largeurs) const;
    bool m_ouvert = true;
    double m_angle = 180, m_angleDepart = 180;     // flèche du bouton
    QRectF m_lentille, m_lentilleDepart, m_lentilleCible;
    double m_lentilleOpacite = 0, m_opaciteDepart = 0, m_opaciteCible = 0;
    double m_curseurX = 0;
    QVariantAnimation *m_animLentille = nullptr;
};

// -----------------------------------------------------------------------------
class BoutonTheme : public QWidget
{
public:
    explicit BoutonTheme(QWidget *parent = nullptr);
    void synchroniser(bool anime);       // icône soleil (mode sombre) ou lune (mode clair)
    std::function<void()> clic;
    QPointF centreBoule(double etat) const;   // centre de la boule (0 = clair, 1 = sombre)

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;

private:
    double m_etat = 0;      // 0 = lune (on est en clair), 1 = soleil (on est en sombre)
    bool m_survol = false;
    QVariantAnimation *m_anim = nullptr;
};

// -----------------------------------------------------------------------------
//  Photo de l'ancien thème posée sur la fenêtre ; un trou rond s'agrandit à partir du
//  bouton et montre la vraie fenêtre, déjà dans le nouveau thème. Se cache tout seul.
class VoileTheme : public QWidget
{
public:
    explicit VoileTheme(QWidget *parent);
    void couvrir(const QPixmap &ancienne);   // tout de suite : la fenêtre ne « saute » pas
    void ouvrir(const QPointF &centre);      // puis le cercle s'étend (~0,7 s)

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QPixmap m_ancienne;
    QPointF m_centre;
    double m_rayon = 0, m_rayonMax = 1;
    QVariantAnimation *m_anim = nullptr;
};

#endif   // NAVHAUT_H
