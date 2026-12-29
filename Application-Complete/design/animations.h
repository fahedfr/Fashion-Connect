#ifndef ANIMATIONS_H
#define ANIMATIONS_H

// =============================================================================
//  Module Design : les animations communes à toute l'application
//
//  - BandeauMetiers  : bande de mots qui défilent sous la barre du haut (comme sur le site),
//                      avec les métiers du module affiché ;
//  - TransitionModule: changement de module : l'ancienne page recule, la nouvelle monte par bandes ;
//  - EntreePage      : onglet ouvert à l'intérieur d'un module : la page monte en apparaissant ;
//  - Rideau          : connexion / déconnexion : les vagues montent, message, puis le rideau se lève.
//
//  Toutes les animations ne tournent que lorsque leur widget est visible.
// =============================================================================

#include <QElapsedTimer>
#include <QPixmap>
#include <QStringList>
#include <QTimer>
#include <QVector>
#include <QPointer>
#include <QWidget>
#include <functional>

class QVariantAnimation;
class QPushButton;

// -----------------------------------------------------------------------------
class BandeauMetiers : public QWidget
{
public:
    explicit BandeauMetiers(QWidget *parent = nullptr);
    void setMots(const QStringList &mots);   // fondu enchaîné vers les nouveaux mots

protected:
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;
    void resizeEvent(QResizeEvent *) override;

private:
    QPixmap rendre(const QStringList &mots) const;
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
    QStringList m_mots;
    QPixmap m_bande, m_ancienne;
    double m_changement = -10;   // instant (s) du dernier changement de mots
    bool m_sombre = false;       // mode sombre au moment du dernier dessin des mots
};

// -----------------------------------------------------------------------------
class TransitionModule : public QWidget
{
public:
    explicit TransitionModule(QWidget *parent = nullptr);
    // source : la zone des pages ; la nouvelle page y est photographiée une fois chargée
    void lancer(const QPixmap &ancienne, const QRect &zone, QWidget *source = nullptr);
    // photo de la zone des pages AVEC le fond de l'application (les pages sont transparentes : sinon, gris)
    static QPixmap photo(QWidget *source);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QPixmap m_ancienne, m_nouvelle;
    QPointer<QWidget> m_source;
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
};

// -----------------------------------------------------------------------------
//  v46 : EntreePage::jouer(page) juste après avoir affiché un onglet / une sous-page.
//  Photo de la page, qui monte de 12 px en apparaissant (0,3 s) ; les clics passent dessous.
class EntreePage : public QWidget
{
public:
    static void jouer(QWidget *page);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    explicit EntreePage(QWidget *page);
    QPointer<QWidget> m_page;
    QPixmap m_photo;
    double m_t = 0;
    QVariantAnimation *m_anim = nullptr;
};

// -----------------------------------------------------------------------------
//  v46 : onglets d'un module (Commandes | Ventes | Livraisons, Fournisseurs | Achats...) :
//  la pastille pétrole GLISSE sous l'onglet choisi, toujours à la taille exacte du bouton
//  (avant, l'onglet actif dépassait de son cadre). PastilleOnglet::suivre(bouton) après
//  avoir mis les styles Fenetre::onglet(...).
class PastilleOnglet : public QWidget
{
public:
    static void suivre(QPushButton *actif, bool anime = true);

protected:
    void paintEvent(QPaintEvent *) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    explicit PastilleOnglet(QWidget *parent);
    void aller(QPushButton *b, bool anime);
    QPointer<QPushButton> m_bouton;
    QRect m_depart, m_arrivee;
    QVariantAnimation *m_anim = nullptr;
};
// v48+ : « cascade dropdown » (reel crownzdesigns) : une fenêtre qui s'ouvre se déplie depuis
// le haut, puis ses lignes apparaissent l'une après l'autre. Rien ne tourne une fois ouverte.
namespace Cascade {
void ouvrir(QWidget *fenetre, const QList<QWidget *> &lignes, int decalage = 45);
}


// -----------------------------------------------------------------------------
class Rideau : public QWidget
{
public:
    explicit Rideau(QWidget *parent);
    // auMilieu : appelé quand l'écran est couvert (changer de page) ; aLaFin : le rideau commence à se lever
    void lancer(const QString &titre, const QString &accent, const QString &sousTitre,
                std::function<void()> auMilieu, std::function<void()> aLaFin = {});

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override {}

private:
    void tic();
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
    QString m_titre, m_accent, m_sousTitre;
    std::function<void()> m_auMilieu, m_aLaFin;
    bool m_milieuFait = false;
    qint64 m_debut = 0;   // ms déjà jouées avant le dernier redémarrage de l'horloge
    QPixmap m_logo;
};


// -----------------------------------------------------------------------------
//  Fête (commande passée ou confirmée) : une guirlande de fanions tombe du haut en se
//  balançant, des confettis jaillissent des deux coins du bas et pleuvent sur l'écran,
//  avec un petit message. Ne bloque pas la souris ; disparaît seule après ~4,5 s.
// -----------------------------------------------------------------------------
//  avec un petit message. Ne bloque pas la souris ; disparaît seule après ~4,5 s.
// -----------------------------------------------------------------------------
// Commande passée : le bouton devient un camion « Dar el San3aa » qui part livrer, puis
// « Commande passée ✓ » avec le numéro et la date de livraison. Se détruit seul (clic : passe).
class CamionCommande : public QWidget
{
public:
    static void lancer(QWidget *parent, const QString &numero, const QString &detail, const QString &arrivee);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;

private:
    CamionCommande(QWidget *parent, const QString &numero, const QString &detail, const QString &arrivee);
    QString m_numero, m_detail, m_arrivee;
    QElapsedTimer m_horloge;
    QTimer m_tic;
    double m_finForcee = -1;
    bool m_sonJoue = false;
};

class Confettis : public QWidget
{
public:
    // crée la fête par-dessus « parent » (la zone centrale de la fenêtre) ; elle se détruit seule
    static void lancer(QWidget *parent, const QString &titre, const QString &sousTitre = QString());

protected:
    void paintEvent(QPaintEvent *) override;

private:
    explicit Confettis(QWidget *parent);
    void tic();
    void dessinerGuirlande(QPainter &p, double t, double y0, double creux, double echelle, double dephasage,
                           double opacite);
    struct Piece {
        QPointF pos, vitesse;
        double angle = 0, vAngle = 0, bascule = 0, vBascule = 0, taille = 8, depart = 0;
        QColor couleur;
        int forme = 0;   // 0 ruban, 1 rond, 2 triangle, 3 serpentin
    };
    QVector<Piece> m_pieces;
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
    double m_tPrecedent = 0;
    QString m_titre, m_sousTitre;
};

#endif   // ANIMATIONS_H
