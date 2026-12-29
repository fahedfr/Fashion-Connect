#ifndef ESSAYAGEINTERFACE_H
#define ESSAYAGEINTERFACE_H

// =============================================================================
//  MODULE PRODUIT - ESSAYAGE VIRTUEL (partie GRAPHIQUE)
//
//  Fenêtre « Essayage » (bouton « Essayage » de la page Produits et de la fiche d'un article) :
//    1) Corps : Femme / Homme, taille des hauts (XS..XXL) et des pantalons (34..46 ou W28..W40),
//       avec le guide des tailles et les mesures du corps ;
//    2) Studio : à gauche la collection (un clic ajoute l'article à la tenue), au centre la photo
//       réaliste générée par l'IA (face, trois-quarts, dos ; on peut aussi faire glisser la photo
//       pour tourner autour du corps), à droite « Ma tenue » (couleur, taille dans le paquet, stock).
//       Chaque photo se valide (« Valider ») avant d'être gardée pour le marketing, ou se refait.
//  Ouverte depuis la page Produits, AUCUN article n'est choisi d'avance.
//
//  Le calcul (tailles, consigne de l'IA, cache, appel réseau) est dans essayage.h / essayage.cpp.
// =============================================================================

#include "essayage.h"

#include <QImage>
#include <QWidget>

#include <functional>

class QVariantAnimation;

namespace EssayageUi {

// Ce que l'utilisateur a demandé en fermant la fenêtre (MainWindow s'en occupe après)
struct Resultat {
    enum Action { Aucune, Devis, Fiche } action = Aucune;
    int idProduit = 0;
    QString couleurCode;
};

// Ouvre la fenêtre d'essayage. idProduit = 0 : depuis la page Produits (tenue vide).
Resultat ouvrir(QWidget *parent, int idProduit = 0, const QString &couleurCode = QString());

// ---------- Le studio : la photo générée ----------
// Fondu enchaîné entre deux photos, fine barre de progression pendant la génération (l'ancienne
// photo reste visible, atténuée), et glisser horizontal pour changer de vue (suit la souris 1:1,
// revient en douceur si le geste est trop court).
class Studio : public QWidget
{
public:
    explicit Studio(QWidget *parent = nullptr);
    void setPhoto(const QImage &photo);        // fondu enchaîné depuis la photo actuelle
    void setChargement(bool enCours, const QString &texte = QString());
    void setMessage(const QString &message);   // pas de photo : texte au centre
    QImage photo() const { return m_photo; }
    // Vue 3D : images prises tout autour de la tenue (000.jpg, 001.jpg...), que la souris fait tourner
    bool setTour(const QString &dossier, bool presenter = true, double angle = 0);   // presenter : un tour au début
    bool enTour() const { return !m_tour.isEmpty(); }
    QString dossierTour() const { return m_dossierTour; }
    double angle() const { return m_angle; }
    void tourner(double images);   // + : vers la droite
    std::function<void(int sens)> quandGlisse;  // -1 : vue précédente, +1 : vue suivante
    std::function<void()> quandDoubleClic;      // double-clic sur la photo : plein écran
    QSize sizeHint() const override { return QSize(480, 640); }

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private:
    QImage m_photo, m_ancienne;
    QImage m_fondPhoto, m_fondAncienne;
    QImage m_douxPhoto, m_douxAncienne;   // photo aux bords gauche et droit fondus   // photo réduite à quelques pixels : fond flou qui prolonge le décor
    double m_fondu = 1.0;          // 0 -> 1 : apparition de la nouvelle photo
    bool m_chargement = false;
    QString m_texteChargement, m_message;
    double m_phase = 0;            // barre de progression (mouvement continu, linéaire)
    double m_decalage = 0;         // glisser : décalage horizontal de la photo
    double m_departX = 0, m_dernierX = 0;
    qint64 m_dernierT = 0;
    double m_vitesse = 0;
    bool m_glisse = false;
    void arreterTour();
    void montrerImage();
    QList<QByteArray> m_tour;      // JPEG, décodés au moment de les montrer (sinon 500 Mo en mémoire)
    QString m_dossierTour;
    double m_angle = 0;            // numéro d'image, avec décimales
    double m_departAngle = 0;
    int m_imageMontree = -1;
    bool m_aTourne = false;        // l'utilisateur a compris : l'aide « Glissez » disparaît
    QVariantAnimation *m_animTour = nullptr;   // présentation (un tour) puis élan après le geste
    QVariantAnimation *m_animFondu = nullptr, *m_animBarre = nullptr, *m_animRetour = nullptr;
};

// Photo en plein écran (Échap, clic ou double-clic pour revenir)
void pleinEcran(QWidget *parent, const QImage &photo);
void pleinEcranTour(QWidget *parent, const QString &dossier, double angle);   // vue 3D, à faire tourner

} // namespace EssayageUi

#endif // ESSAYAGEINTERFACE_H
