#ifndef DESIGNINTERFACE_H
#define DESIGNINTERFACE_H

#include "produitinterface.h"
#include <QMessageBox>
#include <QList>
#include <QShortcut>
#include <QComboBox>
#include <QDialog>
#include <QFont>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QApplication>
#include <cmath>
#include <QtMath>
#include <QElapsedTimer>
#include <QTimer>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>
#include <QString>
#include <QStringList>
#include <QColor>
#include <QHash>
#include <QPointF>
#include <QSet>
#include <QVector>
#include <QWidget>
#include <QDate>
#include <QPointer>
#include <QTime>
#include <QVariant>
#include <functional>
#include <QObject>
#include <QRectF>
#include <memory>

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

//  Fenêtres Arduino (balance, badges RFID) : même cadre que « Mon compte »
//  colonne pétrole à gauche (icône, titre, état de la connexion, port),
//  contenu à droite sur papier crème, croix en haut à droite, fenêtre qu'on tire.

namespace FenetreArduino {

inline const char *STYLE =
    "QDialog{background:transparent;}"
    "QFrame#pageArduino{background:#FAF6EF;border:none;border-radius:20px;font-family:'DS Manrope';}"
    "QFrame#colonneArduino{border:none;border-top-left-radius:20px;border-bottom-left-radius:20px;"
    "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #1A9C9C,stop:1 #12817F);}"
    "QFrame#colonneArduino QLabel{color:white;background:transparent;}"
    "QLabel#titreArduino{font-family:'DS Playfair';font-size:24px;font-weight:bold;}"
    "QLabel#sousTitreArduino{color:#CDEDE6;font-size:12px;}"
    "QLabel#aideArduino{color:#DDF3EE;font-size:12px;}"
    "QLabel#cleColonne{color:#CDEDE6;font-size:11px;font-weight:bold;letter-spacing:1px;}"
    "QFrame#etatArduino{background:rgba(255,255,255,0.12);border:1px solid rgba(255,255,255,0.25);border-radius:12px;}"
    "QFrame#etatArduino QLabel{font-size:12px;}"
    "QFrame#colonneArduino QComboBox{background:#FFFDF8;color:#13878A;border:1px solid #FFFDF8;border-radius:18px;}"
    "QPushButton#connecter{background:white;color:#13878A;border:none;border-radius:18px;min-height:36px;"
    "font-size:13px;font-weight:bold;}"
    "QPushButton#connecter:hover{background:#FBE4D5;color:#B4561C;}"
    "QPushButton#connecter:disabled{background:rgba(255,255,255,0.4);color:#13878A;}"
    "QToolButton#fermerArduino{color:#4B6461;background:transparent;border:none;border-radius:17px;font-size:16px;}"
    "QToolButton#fermerArduino:hover{background:#F3EDE3;color:#13878A;}"
    // à droite : comme « Mon compte »
    "QLabel{color:#16363A;font-size:13px;background:transparent;}"
    "QLabel#titreOngletArduino{font-family:'DS Playfair';font-size:26px;font-weight:bold;color:#16363A;}"
    "QLabel#sousTitreOngletArduino{color:#8C918A;font-size:12px;}"
    "QLabel#sectionArduino{color:#16363A;font-size:14px;font-weight:bold;}"
    "QLabel#enteteGrille{color:#8C918A;font-size:11px;font-weight:bold;}"
    "QFrame#carte{background:white;border:1px solid #EAE2D5;border-radius:16px;}"
    // listes et champs en pilule, comme les filtres « Genre / Stock / Matière » de la page Produits
    "QComboBox,QDoubleSpinBox,QLineEdit{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:18px;"
    "min-height:34px;max-height:34px;color:#13878A;font-family:'DS Manrope';font-size:12px;font-weight:bold;}"
    "QComboBox{padding:0 38px 0 16px;}"
    "QLineEdit{padding:0 16px;color:#16363A;font-weight:normal;}"
    "QDoubleSpinBox{padding:0 34px 0 16px;}"
    "QComboBox:hover,QDoubleSpinBox:hover,QLineEdit:hover{border-color:#13878A;}"
    "QComboBox:focus,QDoubleSpinBox:focus,QLineEdit:focus{border-color:#13878A;}"
    "QComboBox:disabled{color:#8C918A;background:#F3EDE3;}"
    "QComboBox::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:24px;height:24px;"
    "margin-right:6px;border:none;border-radius:12px;background:#F3EDE3;}"
    "QComboBox::down-arrow{image:url(:/icons/chevron_bas.png);width:10px;height:10px;}"
    "QComboBox QAbstractItemView{background:white;color:#16363A;border:1px solid #EAE2D5;border-radius:12px;"
    "padding:6px;outline:0;selection-background-color:#F3EDE3;selection-color:#13878A;font-size:12px;}"
    "QComboBox QAbstractItemView::item{min-height:30px;padding:0 10px;border-radius:8px;}"
    "QDoubleSpinBox::up-button,QDoubleSpinBox::down-button{subcontrol-origin:border;width:22px;height:13px;"
    "border:none;background:#F3EDE3;margin-right:7px;}"
    "QDoubleSpinBox::up-button{subcontrol-position:top right;margin-top:4px;border-top-left-radius:6px;border-top-right-radius:6px;}"
    "QDoubleSpinBox::down-button{subcontrol-position:bottom right;margin-bottom:4px;border-bottom-left-radius:6px;border-bottom-right-radius:6px;}"
    "QDoubleSpinBox::up-button:hover,QDoubleSpinBox::down-button:hover{background:#C4ECE2;}"
    "QDoubleSpinBox::up-arrow{image:url(:/icons/chevron_haut.png);width:8px;height:8px;}"
    "QDoubleSpinBox::down-arrow{image:url(:/icons/chevron_bas.png);width:8px;height:8px;}"
    "QPushButton{background:#FFFDF8;color:#13878A;border:1px solid #EAE2D5;border-radius:18px;"
    "padding:0 16px;min-height:34px;font-weight:bold;font-size:12px;}"
    "QPushButton:hover{background:#F3EDE3;border-color:#13878A;}"
    "QPushButton:disabled{color:#B9B2A6;border-color:#EAE2D5;}"
    "QPushButton#principal{background:#13878A;color:white;border:none;}"
    "QPushButton#principal:hover{background:#0F6F74;}"
    "QPushButton#principal:disabled{background:#A9CFCD;}"
    "QListWidget{background:white;border:1px solid #EAE2D5;border-radius:16px;padding:8px;color:#16363A;}"
    "QListWidget::item{padding:7px 6px;border-bottom:1px solid #F3EDE3;}"
    "QLabel#cadranChrono{font-family:'DS Playfair';font-size:72px;font-weight:bold;color:#13878A;}"
    "QLabel#etatChrono{color:#E2712B;font-size:12px;font-weight:bold;letter-spacing:2px;}"
    "QLabel#noteChrono{color:#8C918A;font-size:12px;}";

// Icône au trait blanc : « balance » (plateau + étiquette), « chrono » ou « badge » (carte + ondes).
// t (0..1, en boucle) anime l'icône : l'étiquette tombe sur la balance, l'aiguille tourne, les ondes partent.
inline QPixmap icone(const QString &nom, int taille = 92, qreal t = 0.0)
{
    auto rampe = [](qreal x, qreal a, qreal b) { return qBound(0.0, (x - a) / (b - a), 1.0); };
    QPixmap px(QSize(taille, taille) * 2);
    px.setDevicePixelRatio(2);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    // le boîtier de l'Arduino (concept du projet) : coque arrondie, vis aux coins, voyant qui clignote
    const qreal souffle = 0.5 - 0.5 * qCos(t * 2 * M_PI);
    const QRectF coque(3, 3, taille - 6, taille - 6);
    p.setBrush(QColor(0, 0, 0, 30));                               // ombre sous la coque
    p.drawRoundedRect(coque.translated(0, 3), 20, 20);
    p.setBrush(QColor(255, 255, 255, 40));
    p.setPen(QPen(QColor(255, 255, 255, 150), 1.6));
    p.drawRoundedRect(coque, 20, 20);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, int(14 + 14 * souffle)));     // face avant
    p.drawRoundedRect(coque.adjusted(9, 9, -9, -9), 13, 13);
    p.setBrush(QColor(255, 255, 255, 120));                        // 4 vis
    for (const QPointF &v : {coque.topLeft() + QPointF(8.5, 8.5), coque.topRight() + QPointF(-8.5, 8.5),
                             coque.bottomLeft() + QPointF(8.5, -8.5), coque.bottomRight() + QPointF(-8.5, -8.5)})
        p.drawEllipse(v, 2.1, 2.1);
    const bool allume = std::fmod(t * 4, 1.0) < 0.55;              // voyant : clignote 4 fois par boucle
    p.setBrush(allume ? QColor("#9BE7B5") : QColor(255, 255, 255, 60));
    p.drawEllipse(QPointF(taille / 2.0, coque.top() + 5.5), 2.4, 2.4);
    p.translate(taille / 2.0, taille / 2.0 + 2);
    p.scale(taille / 92.0 * 0.74, taille / 92.0 * 0.74);   // le dessin tient dans la face avant
    QPen trait(Qt::white, 3.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(trait);
    p.setBrush(Qt::NoBrush);
    if (nom == "balance") {
        // l'étiquette tombe (0 → 0.35), le plateau plonge un peu puis remonte, l'aiguille du cadran suit
        const qreal chute = rampe(t, 0.0, 0.32);
        const qreal choc = (t > 0.32 && t < 0.6) ? qSin((t - 0.32) / 0.28 * M_PI) : 0.0;
        const qreal pose = t < 0.32 ? 0.0 : (t < 0.85 ? 1.0 : 1.0 - rampe(t, 0.85, 1.0));
        const qreal yEtiq = -46 + 20 * chute * chute + 2.5 * choc;
        const qreal plonge = 2.5 * choc;
        p.drawRoundedRect(QRectF(-22, 4, 44, 18), 5, 5);               // socle
        p.drawLine(QPointF(0, 4), QPointF(0, -6 + plonge));              // pied
        p.drawLine(QPointF(-24, -8 + plonge), QPointF(24, -8 + plonge)); // plateau
        p.setOpacity(t < 0.85 ? qMin(1.0, t / 0.08 + 0.2) : 1.0 - rampe(t, 0.9, 1.0));
        p.setBrush(QColor("#E2712B"));                                   // étiquette de couleur
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(-12, yEtiq, 24, 15), 3, 3);
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(-6, yEtiq + 7.5), 2.2, 2.2);
        p.setOpacity(1.0);
        p.setPen(trait);
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(-7, 9, 14, 14), 30 * 16, 120 * 16);           // cadran
        const qreal a = qDegreesToRadians(150.0 - 120.0 * pose);         // aiguille du cadran
        p.setPen(QPen(QColor("#E2712B"), 2.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(0, 16), QPointF(5.5 * qCos(a), 16 - 5.5 * qSin(a)));
    } else if (nom == "chrono") {
        p.drawEllipse(QPointF(0, 4), 22, 22);                            // cadran
        const qreal appui = (t < 0.1) ? 2.5 * qSin(t / 0.1 * M_PI) : 0.0;   // le bouton s'enfonce
        p.drawLine(QPointF(-5, -24 + appui), QPointF(5, -24 + appui));   // bouton du haut
        p.drawLine(QPointF(0, -24 + appui), QPointF(0, -18));
        for (int k = 0; k < 12; ++k) {                                   // graduations
            const qreal g = k * M_PI / 6;
            p.setPen(QPen(QColor(255, 255, 255, k % 3 ? 110 : 230), k % 3 ? 1.6 : 2.4, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(17 * qSin(g), 4 - 17 * qCos(g)), QPointF(19.5 * qSin(g), 4 - 19.5 * qCos(g)));
        }
        const qreal ang = t * 2 * M_PI;                                  // un tour par boucle
        p.setPen(QPen(QColor("#E2712B"), 3.6, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(0, 4), QPointF(14 * qSin(ang), 4 - 14 * qCos(ang)));   // aiguille
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(0, 4), 3, 3);
    } else {
        p.drawRoundedRect(QRectF(-24, -16, 34, 40), 6, 6);              // badge
        p.drawLine(QPointF(-15, 12), QPointF(1, 12));
        p.drawLine(QPointF(-15, 18), QPointF(-4, 18));
        p.drawEllipse(QPointF(-7, -1), 6, 6);                            // photo
        for (int k = 0; k < 3; ++k) {                                    // ondes qui partent de la carte
            const qreal o = std::fmod(t + k / 3.0, 1.0);
            const qreal r = 6 + 22 * o;
            QColor c("#E2712B");
            c.setAlphaF(qBound(0.0, 1.0 - o, 1.0) * qMin(1.0, o * 6));
            p.setPen(QPen(c, 3.2, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(QRectF(14 - r, -12 - r, 2 * r, 2 * r), -50 * 16, 100 * 16);
        }
    }
    return px;
}

// Déplace la fenêtre quand on la tire par la colonne ou le fond
class Tirer : public QObject
{
public:
    explicit Tirer(QDialog *f) : QObject(f), m_f(f) {}
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::MouseButtonPress) {
            auto *m = static_cast<QMouseEvent *>(e);
            if (m->button() == Qt::LeftButton) {
                m_ecart = m->globalPosition().toPoint() - m_f->pos();
                m_tire = true;
            }
        } else if (e->type() == QEvent::MouseMove && m_tire) {
            m_f->move(static_cast<QMouseEvent *>(e)->globalPosition().toPoint() - m_ecart);
        } else if (e->type() == QEvent::MouseButtonRelease) {
            m_tire = false;
        }
        return false;
    }

private:
    QDialog *m_f;
    QPoint m_ecart;
    bool m_tire = false;
};

struct Cadre
{
    QVBoxLayout *contenu = nullptr;     // à droite : ce que la fenêtre affiche
    QLabel *etat = nullptr;             // colonne : état de la connexion (texte riche)
    QComboBox *port = nullptr;          // colonne : port série
    QPushButton *connecter = nullptr;   // colonne : Connecter / Déconnecter
};

inline Cadre construire(QDialog &f, const QString &nomIcone, const QString &titre, const QString &sousTitre,
                        const QString &aide, const QSize &taille)
{
    Cadre c;
    f.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    f.setAttribute(Qt::WA_TranslucentBackground);
    f.setStyleSheet(STYLE);
    f.setFont(QFont("DS Manrope"));
    f.setFixedSize(taille + QSize(36, 32));   // + la place de l'ombre
    auto *tirer = new Tirer(&f);

    auto *racine = new QVBoxLayout(&f);
    racine->setContentsMargins(34, 26, 34, 42);   // place de toute l'ombre (flou 34, décalage 8) : sinon Windows refuse de redessiner la fenêtre (UpdateLayeredWindowIndirect)
    auto *page = new QFrame;
    page->setObjectName("pageArduino");
    auto *ombre = new QGraphicsDropShadowEffect(page);
    ombre->setBlurRadius(34);
    ombre->setOffset(0, 8);
    ombre->setColor(QColor(11, 79, 85, 90));
    page->setGraphicsEffect(ombre);
    racine->addWidget(page);
    auto *h = new QHBoxLayout(page);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);

    // ---------- colonne pétrole ----------
    auto *col = new QFrame;
    col->setObjectName("colonneArduino");
    col->setFixedWidth(290);
    col->installEventFilter(tirer);
    auto *v = new QVBoxLayout(col);
    v->setContentsMargins(24, 30, 24, 24);
    v->setSpacing(0);
    auto *ic = new QLabel;
    ic->setPixmap(icone(nomIcone));
    {   // l'icône bouge en boucle (2,4 s)
        auto *horloge = new QElapsedTimer;
        horloge->start();
        auto *anim = new QTimer(ic);
        QObject::connect(anim, &QTimer::timeout, ic, [ic, nomIcone, horloge] {
            ic->setPixmap(icone(nomIcone, 92, std::fmod(horloge->elapsed() / 2400.0, 1.0)));
        });
        QObject::connect(ic, &QObject::destroyed, [horloge] { delete horloge; });
        anim->start(33);
    }
    v->addWidget(ic, 0, Qt::AlignLeft);
    v->addSpacing(18);
    auto *t = new QLabel(titre);
    t->setObjectName("titreArduino");
    t->setWordWrap(true);
    v->addWidget(t);
    v->addSpacing(4);
    auto *st = new QLabel(sousTitre);
    st->setObjectName("sousTitreArduino");
    st->setWordWrap(true);
    v->addWidget(st);
    v->addSpacing(18);
    auto *a = new QLabel(aide);
    a->setObjectName("aideArduino");
    a->setWordWrap(true);
    v->addWidget(a);
    v->addStretch();

    auto *cle = new QLabel("CONNEXION");
    cle->setObjectName("cleColonne");
    v->addWidget(cle);
    v->addSpacing(8);
    auto *cadreEtat = new QFrame;
    cadreEtat->setObjectName("etatArduino");
    auto *ve = new QVBoxLayout(cadreEtat);
    ve->setContentsMargins(12, 10, 12, 10);
    c.etat = new QLabel;
    c.etat->setWordWrap(true);
    ve->addWidget(c.etat);
    v->addWidget(cadreEtat);
    v->addSpacing(10);
    c.port = new QComboBox;
    v->addWidget(c.port);
    v->addSpacing(8);
    c.connecter = new QPushButton;
    c.connecter->setObjectName("connecter");
    c.connecter->setCursor(Qt::PointingHandCursor);
    v->addWidget(c.connecter);
    h->addWidget(col);

    // ---------- contenu ----------
    auto *droite = new QWidget;
    droite->installEventFilter(tirer);
    c.contenu = new QVBoxLayout(droite);
    c.contenu->setContentsMargins(34, 28, 30, 24);
    c.contenu->setSpacing(14);
    h->addWidget(droite, 1);

    auto *croix = new QToolButton(page);
    croix->setObjectName("fermerArduino");
    croix->setText("✕");
    croix->setCursor(Qt::PointingHandCursor);
    croix->setToolTip("Fermer");
    croix->setFixedSize(34, 34);
    croix->move(QApplication::isRightToLeft() ? 14 : taille.width() - 32 - 34 - 14, 14);   // arabe : à gauche
    QObject::connect(croix, &QToolButton::clicked, &f, &QDialog::accept);
    return c;
}

// Titre Playfair + sous-titre gris, comme les onglets de « Mon compte »
inline QWidget *entete(const QString &titre, const QString &sousTitre)
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 50, 4);
    v->setSpacing(2);
    auto *t = new QLabel(titre);
    t->setObjectName("titreOngletArduino");
    auto *s = new QLabel(sousTitre);
    s->setObjectName("sousTitreOngletArduino");
    s->setWordWrap(true);
    v->addWidget(t);
    v->addWidget(s);
    return w;
}

inline QLabel *section(const QString &texte)
{
    auto *l = new QLabel(texte);
    l->setObjectName("sectionArduino");
    return l;
}

// Essai sans Arduino : caché au client ; Ctrl + Maj + E le montre (démonstration sans carte)
inline void cacherEssai(QDialog *f, const QList<QWidget *> &essai)
{
    for (QWidget *w : essai) w->hide();
    auto *raccourci = new QShortcut(QKeySequence("Ctrl+Shift+E"), f);
    QObject::connect(raccourci, &QShortcut::activated, f, [essai] {
        for (QWidget *w : essai) w->setVisible(w->isHidden());
    });
}

// Bouton d'une page (Produits, Commandes, Employés) : même style que « Imprimer », pastille d'état à gauche
inline const char *STYLE_BOUTON_ARDUINO =
    "QPushButton{background:white;color:#13878A;border:1px solid #DCD2C1;border-radius:10px;"
    "font-family:'DS Manrope';font-size:13px;font-weight:bold;padding:0 14px;}"
    "QPushButton:hover{background:#F3EDE3;border-color:#13878A;}";

inline QIcon pastilleEtat(bool connecte)
{
    QPixmap px(QSize(20, 20) * 2);
    px.setDevicePixelRatio(2);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    if (connecte) {
        p.setBrush(QColor(46, 158, 91, 60));
        p.drawEllipse(QPointF(10, 10), 8, 8);
    }
    p.setBrush(connecte ? QColor("#2E9E5B") : QColor("#C9C0B2"));
    p.drawEllipse(QPointF(10, 10), 4.5, 4.5);
    return QIcon(px);
}

} // namespace FenetreArduino

// Petites fenêtres communes (message, confirmation) et palette claire des pages.
// Avant dans le module Atelier (AtelierUi) ; gardées ici pour les modules qui les utilisent.

class QWidget;

namespace Dialogue {
void paletteClaire(QWidget *w);              // fond clair partout (thème sombre de Windows)
// type : "info", "succes", "alerte", "erreur"
void message(QWidget *parent, const QString &titre, const QString &texte, const QString &type = "info");
bool confirmer(QWidget *parent, const QString &titre, const QString &texte, const QString &oui = "Confirmer",
               bool danger = false);
}

//  Module Design : fenêtre de confirmation commune (« Supprimer le client ? », « Se déconnecter ? »)
//  Le titre dit l'action, le nom de l'élément est surligné, Annuler à gauche, l'action nommée à droite.

class QWidget;

namespace Confirmation {

// « Supprimer le client ? » : quoi = « le client », nom = « Boutique Yasmine ». true = l'utilisateur confirme
bool supprimer(QWidget *parent, const QString &quoi, const QString &nom);
bool confirmerDeconnexion(QWidget *parent, const QString &utilisateur);
bool confirmerAction(QWidget *parent, const QString &titre, const QString &texte, const QString &action, bool danger);

} // namespace Confirmation

//  MODULE DESIGN - le même cadre pour toute l'application (rien à changer dans les modules)
//
//  Cadre::installer(app) pose un filtre d'événements sur toute l'application :
//
//  1. FENÊTRES (QDialog de tous les modules) : à la première ouverture,
//     - les boutons du bas (Annuler, Fermer, Enregistrer, Valider, Supprimer...) prennent
//       le même style, la même hauteur (38 px) et la même police que les fenêtres de message ;
//     - ils sont rangés au même endroit partout : « Supprimer » à gauche, puis à droite
//       les boutons de retrait (Annuler, Fermer...) et enfin le bouton principal tout à droite.
//     La logique des fenêtres ne change pas : mêmes boutons, mêmes signaux.
//
//  2. RELIEF 3D : les cartes de chiffres (en haut de chaque module) et les cartes des articles
//     suivent le curseur : un reflet de lumière se place sous la souris et l'ombre part à
//     l'opposé, comme une carte qui s'incline vers vous.

class QApplication;
class QWidget;

namespace Cadre {
void installer(QApplication &app);
void relief(QWidget *carte);   // donner le relief 3D à une carte précise (sinon : détection automatique)
QString styleDefilement();     // barre de défilement commune (fine, crème, arrondie)
}

//  MODULE FOURNISSEURS - partie GRAPHIQUE : carte GPS (OpenStreetMap)
//  Les tuiles de la carte sont téléchargées sur tile.openstreetmap.org (gardées en cache sur le disque).
//   - glisser : déplacer la carte ; molette ou boutons + / - : zoom
//   - en mode « choisir » : un clic pose l'épingle -> positionChoisie(lat, lon)
//   - chercherAdresse() : trouve une adresse (Nominatim) et y pose l'épingle
//   - l'adresse du point cliqué est retrouvée toute seule -> adresseTrouvee(texte)
//   - setReperes() : plusieurs lieux à la fois, chacun avec son nom et sa couleur (page Clients)
//   - brancherSuggestions() : adresses proposées pendant la frappe (service gratuit Photon, en Tunisie)

class QNetworkAccessManager;
class QNetworkReply;
class QToolButton;
class QLineEdit;
class QCompleter;
class QStandardItemModel;

// Un lieu nommé sur la carte (ex : une boutique cliente)
struct RepereCarte
{
    QString id, nom, detail;       // detail : infobulle
    double lat = 0, lon = 0;
    QColor couleur;
    bool approximatif = false;     // on ne connaît que la ville : point creux
};

class CarteGps : public QWidget
{
    Q_OBJECT

public:
    explicit CarteGps(QWidget *parent = nullptr);

    void setChoixPossible(bool oui) { m_choix = oui; setCursor(oui ? Qt::CrossCursor : Qt::OpenHandCursor); }
    void setPosition(double lat, double lon, bool centrer = true);   // pose l'épingle
    void effacerPosition();
    bool aPosition() const { return m_aPosition; }
    double latitude() const { return m_lat; }
    double longitude() const { return m_lon; }
    void centrerSur(double lat, double lon, int zoom);
    void chercherAdresse(const QString &adresse);   // adresse en Tunisie, coordonnées ou lien Google Maps
    void retrouverAdresse(double lat, double lon);   // -> adresseTrouvee + lieuTrouve
    static bool lirePosition(const QString &texte, double &lat, double &lon);
    // Suggestions d'adresses en Tunisie pendant la frappe (liste sous le champ, comme un navigateur) :
    // choisir une suggestion pose l'épingle.
    void brancherSuggestions(QLineEdit *champ);

    // Plusieurs lieux : une étiquette par lieu, jamais l'une sur l'autre. La vue se cadre toute seule quand la liste change.
    void setReperes(const QVector<RepereCarte> &reperes);
    void choisirRepere(const QString &id);           // le met en valeur ; la carte bouge s'il est hors de la vue
    void cadrerReperes();
    void setFondDoux(bool oui) { m_fondDoux = oui; m_tuiles.clear(); update(); }   // rues discrètes, aux couleurs de l'application

    static QString lienItineraire(double lat, double lon);   // Google Maps : itinéraire jusqu'au point
    static QString lienRecherche(const QString &adresse);    // Google Maps : cherche l'adresse écrite (Tunisie)
    static QString lienCarte(double lat, double lon);         // Google Maps : le point sur la carte

signals:
    void repereClique(const QString &id);
    void repereDoubleClic(const QString &id);
    void positionChoisie(double lat, double lon);
    void adresseTrouvee(const QString &adresse);
    // ville, délégation, gouvernorat... du point (lieux) ; commune : le nom à mettre dans « Ville »
    void lieuTrouve(double lat, double lon, const QStringList &lieux, const QString &commune);
    void rechercheEchouee(const QString &message);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void resizeEvent(QResizeEvent *) override;

private:
    void dessinerReperes(QPainter &p, const QPointF &coin);
    QString repereSous(const QPointF &pos) const;
    void ajouterTuile(const QString &cle, const QPixmap &image);
    QVector<RepereCarte> m_reperes;
    QHash<QString, QRectF> m_zones;        // étiquettes dessinées
    QHash<QString, QPointF> m_points;      // points dessinés
    QString m_choisi, m_survol;
    bool m_fondDoux = false, m_fondSombre = false, m_aCadrer = false;
    bool m_vueLibre = false;               // la personne a bougé la carte : on ne la recadre plus toute seule
    void chercherNominatim(const QString &adresse, int essai);
    QPointF versMonde(double lat, double lon) const;   // pixels du monde au zoom actuel
    void versGeo(const QPointF &monde, double &lat, double &lon) const;
    void zoomer(int delta, const QPointF &autour);
    void demanderTuile(int x, int y, int z);

    QNetworkAccessManager *m_reseau;
    QHash<QString, QPixmap> m_tuiles;
    QSet<QString> m_enCours;
    int m_zoom = 12;
    QPointF m_centre;              // centre de la vue, en pixels du monde
    bool m_aPosition = false;
    double m_lat = 0, m_lon = 0;
    bool m_choix = false;
    QPoint m_appui, m_dernier;
    bool m_glisse = false;
    QToolButton *m_plus, *m_moins;
    QNetworkReply *m_suggestionEnCours = nullptr;
};

//  Calendrier de la semaine (plannings Employés et Équipements) : jours en colonnes, heures en lignes,
//  chaque créneau est une carte de couleur unie (pas de dégradé) avec son titre, ses heures et les
//  initiales de la personne. En haut de chaque jour, une bande « journée » pour ce qui n'a pas d'heure
//  (entretien prévu, livraison). Le trait orange marque l'heure actuelle.
//  Clic sur une carte : action ; double-clic sur une case vide : ajouter à ce jour / cette heure.

class QTimer;

struct EvenementCalendrier {
    QDate jour;
    QTime debut, fin;          // invalides = toute la journée (bande du haut)
    QString titre, detail;     // titre en gras, détail en dessous (heures ajoutées automatiquement)
    QStringList initiales;     // pastilles rondes (une par personne)
    QColor couleur;            // couleur d'accent ; le fond est la même couleur, très claire
    QString infobulle;
    QVariant donnee;           // rendu au clic
};

class CalendrierSemaine : public QWidget
{
public:
    explicit CalendrierSemaine(QWidget *parent = nullptr);

    void setSemaine(const QDate &lundi, int nbJours = 6);   // lundi -> samedi
    void setHeures(int premiere, int derniere);              // ex : 7 -> 20
    void setEvenements(const QList<EvenementCalendrier> &evenements);
    QDate lundi() const { return m_lundi; }
    // Mode liste : pas d'axe des heures, les cartes de chaque jour sont empilées dans l'ordre des heures
    // (vue de toute l'équipe, où tout le monde travaille en même temps)
    void setModeListe(bool liste);

    std::function<void(const EvenementCalendrier &)> clicEvenement;
    std::function<void(const QDate &, const QTime &)> doubleClicVide;

    QSize sizeHint() const override { return {900, 640}; }

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;
    bool event(QEvent *e) override;

private:
    struct Place { int index; QRectF rect; };
    void calculer();
    QRectF zoneGrille() const;
    qreal margeGauche() const;
    qreal yHeure(const QTime &t) const;
    int evenementSous(const QPointF &p) const;

    QDate m_lundi;
    bool m_liste = false;
    int m_nbJours = 6, m_premiere = 7, m_derniere = 20;
    QList<EvenementCalendrier> m_ev;
    QList<Place> m_places;
    int m_survol = -1;
    qreal m_hauteurBande = 0;
    QTimer *m_minuteur = nullptr;   // trait de l'heure actuelle (une fois par minute, seulement affiché)
};

//  v48 : recherche du haut « élastique » (reel ali.builds.things « Search ») :
//    - repliée = un rond avec la loupe ; au clic elle s'ouvre en s'étirant (petit
//      dépassement puis retour, comme un élastique) ; vide et sans focus, elle se replie ;
//    - recherche en direct : sous le champ, une bulle « 3 résultats » (ou « Aucun résultat »)
//      apparaît en rebondissant et suit le nombre de lignes trouvées dans le module ouvert.
//  Le QLineEdit reste celui de l'interface (ui->topSearch) : les modules n'ont rien à changer.

class QLabel;
class QLineEdit;
class QVariantAnimation;

class BulleResultats : public QWidget
{
public:
    explicit BulleResultats(QWidget *parent);
    void montrer(int nombre, const QPoint &centreHaut);   // nombre < 0 : cache
    void cacher();

protected:
    void paintEvent(QPaintEvent *) override;

private:
    int m_nombre = 0;
    double m_t = 0;   // 0..1 (+ dépassement) : apparition
    QVariantAnimation *m_anim = nullptr;
};

class RechercheElastique : public QObject
{
public:
    RechercheElastique(QLineEdit *champ, QWidget *coucheBulle);
    // place le champ : bord droit, haut, largeur ouverte (le rond replié garde ce bord droit)
    void placer(int droite, int haut, int largeurOuverte);
    void vider();                          // changement de module : bulle cachée, champ replié s'il est vide
    std::function<int()> compter;          // nombre de résultats dans le module ouvert (-1 = inconnu)

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void appliquer();
    void ouvrir();
    void fermer();
    void recompter();

    QLineEdit *m_champ = nullptr;
    QLabel *m_loupe = nullptr;
    BulleResultats *m_bulle = nullptr;
    QVariantAnimation *m_anim = nullptr;
    QTimer m_attente;
    double m_t = 0;   // 0 = rond, 1 = ouvert
    int m_droite = 0, m_haut = 0, m_largeur = 180;
};

// Survol des graphiques en anneau : quelle part est sous la souris, et l'infobulle commune
// « Nom — 12 commandes · 40 % » (mêmes couleurs que les autres infobulles de l'appli).

namespace SurvolAnneau {

// arc : rectangle du cercle au milieu du trait ; epaisseur : épaisseur du trait.
// Les parts commencent à midi et tournent dans le sens des aiguilles d'une montre. -1 = rien.
inline int partSous(const QPointF &pos, const QRectF &arc, qreal epaisseur, const QList<double> &valeurs)
{
    const QPointF c = arc.center();
    const qreal dx = pos.x() - c.x(), dy = pos.y() - c.y();
    const qreal dist = qSqrt(dx * dx + dy * dy);
    const qreal r = arc.width() / 2.0;
    if (dist < r - epaisseur / 2.0 - 3 || dist > r + epaisseur / 2.0 + 3)
        return -1;
    double total = 0;
    for (double v : valeurs) total += qMax(0.0, v);
    if (total <= 0)
        return -1;
    qreal angle = qRadiansToDegrees(qAtan2(dx, -dy));   // 0 = midi, sens des aiguilles
    if (angle < 0) angle += 360;
    double cumul = 0;
    for (int i = 0; i < valeurs.size(); ++i) {
        cumul += 360.0 * qMax(0.0, valeurs[i]) / total;
        if (angle <= cumul && valeurs[i] > 0)
            return i;
    }
    return -1;
}

inline QString texte(const QString &libelle, double valeur, double total, const QString &unite)
{
    const int pct = total > 0 ? qRound(100.0 * valeur / total) : 0;
    return QString("<b>%1</b><br>%2 %3 · %4 %").arg(libelle.toHtmlEscaped(),
                                                   QString::number(valeur, 'g', 8), unite).arg(pct);
}

} // namespace SurvolAnneau

//  v49 : « Command Palette » (reel crownzdesigns, 20 menu animations, n° 10) : Ctrl + K
//  ouvre une petite fenêtre de recherche au centre : on tape « stock », « archives »,
//  « sombre »... et Entrée ouvre le module ou lance l'action. Flèches haut / bas pour choisir.

class QWidget;

namespace PaletteCommandes {
struct Commande
{
    QString titre, groupe, motsCles;
    std::function<void()> action;
};
void ouvrir(QWidget *fenetre, const QList<Commande> &commandes);
}

//  Module Design : les animations communes à toute l'application
//
//  - BandeauMetiers  : bande de mots qui défilent sous la barre du haut (comme sur le site),
//                      avec les métiers du module affiché ;
//  - TransitionModule: changement de module : l'ancienne page recule, la nouvelle monte par bandes ;
//  - EntreePage      : onglet ouvert à l'intérieur d'un module : la page monte en apparaissant ;
//  - Rideau          : connexion / déconnexion : les vagues montent, message, puis le rideau se lève.
//
//  Toutes les animations ne tournent que lorsque leur widget est visible.

class QVariantAnimation;
class QPushButton;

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

//  Fête (commande passée ou confirmée) : une guirlande de fanions tombe du haut en se
//  balançant, des confettis jaillissent des deux coins du bas et pleuvent sur l'écran,
//  avec un petit message. Ne bloque pas la souris ; disparaît seule après ~4,5 s.
//  avec un petit message. Ne bloque pas la souris ; disparaît seule après ~4,5 s.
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

//  Module Design : bouton « + » flottant de la barre du haut
//
//  La souris passe dessus : un fil se déroule sous le bouton et les actions y pendent
//  (Nouveau produit, Nouvelle commande, Nouveau client, Nouveau fournisseur, Nouvel équipement,
//  puis « Ma liste à faire »). La souris s'en va : le fil remonte.
//    - BoutonPlus : le rond « + » (il devient une croix quand le fil est déroulé) ;
//    - FilActions : les pastilles accrochées au fil, par-dessus la page.
//
//  Clavier : Entrée ou flèche bas ouvre, flèches pour choisir, Entrée lance, Échap ferme.
//  Rapidité : chaque pastille est dessinée une fois (image) à l'ouverture ; rien ne tourne une fois ouvert.
//  Les actions (et les droits de chaque poste) sont dans MainWindow::actionsPlus().

class QVariantAnimation;
class FilActions;

struct ActionPlus
{
    QString texte;                 // « Nouveau produit »
    QString icone;                 // Design::icone
    QColor couleur;                // rond de l'icône
    std::function<void()> action;
    bool aPart = false;            // séparée des autres (Ma liste à faire)
    int nombre = 0;                // pastille orange (0 = aucune)
};

class BoutonPlus : public QWidget
{
public:
    // hote : la page qui porte les pastilles (toute l'application)
    BoutonPlus(QWidget *parent, QWidget *hote);
    std::function<QList<ActionPlus>()> actions;   // relues à chaque ouverture (droits, nombre de tâches)

    void ouvrir(bool clavier = false);
    void fermer();
    bool ouvert() const { return m_ouvert; }

protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void focusOutEvent(QFocusEvent *) override;
    void hideEvent(QHideEvent *) override;

private:
    friend class FilActions;
    void lancer(int i);
    FilActions *m_fil = nullptr;
    QTimer m_attenteOuvrir, m_attenteFermer;
    QElapsedTimer m_depuis;        // depuis l'ouverture : un clic juste après ne referme pas
    QVariantAnimation *m_anim = nullptr;
    double m_t = 0;                // 0 = « + », 1 = croix
    bool m_ouvert = false, m_survol = false;
};

// Les pastilles accrochées au fil
class FilActions : public QWidget
{
public:
    FilActions(QWidget *hote, BoutonPlus *bouton);
    void montrer(const QList<ActionPlus> &liste);
    void cacher();
    void viser(int i);
    int vise() const { return m_vise; }
    int nombre() const { return int(m_pastilles.size()); }

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;

private:
    struct Pastille { ActionPlus a; QRectF r; QPixmap normale, survolee; };
    QPixmap dessiner(const Pastille &p, bool survol) const;
    int sous(const QPointF &p) const;
    BoutonPlus *m_bouton;
    QList<Pastille> m_pastilles;
    QVariantAnimation *m_anim = nullptr;
    double m_t = 0;                // ms écoulées de l'ouverture
    double m_opacite = 1;
    bool m_ferme = false;
    int m_vise = -1;
};

//  Liste imprimable (clients, fournisseurs, équipements) : même page que le catalogue des produits
//  (bandeau pétrole, logo blanc, ligne orange, page blanche, pied de page), avec un tableau découpé
//  en pages A4. Elle s'imprime avec la même page « Imprimer » que Produits : aperçu à gauche,
//  Réglages à droite (contenu, exemplaires, format PDF / PNG / imprimante), Annuler / Imprimer en bas.

class QWidget;

class TableauImprimable : public ProduitInterface::DocumentImprimable
{
public:
    struct Colonne {
        QString titre;
        double part;          // part de la largeur (les parts sont normalisées)
        bool centre = false;
    };
    struct Cellule {
        QString texte;        // "\n" pour plusieurs lignes
        QColor couleur;       // invalide = couleur du texte normale
        bool gras = false;
    };
    using Ligne = QList<Cellule>;

    TableauImprimable(const QString &titre, const QString &sousTitre, const QString &infos,
                      const QList<Colonne> &colonnes, const QList<Ligne> &lignes,
                      const QString &resume = QString());

    int nombrePages() const override { return int(m_pages.size()); }
    QString titreDocument() const override { return m_titre; }
    void dessinerPage(QPainter &p, int page) const override;
    QList<ExcelMaison::Feuille> feuillesExcel() const override;
    // conversion commune (aussi utilisée par les documents en sections)
    static QList<ExcelMaison::Cellule> versExcel(const Ligne &l);

private:
    double hauteurLigne(const Ligne &l) const;
    QString m_titre, m_sousTitre, m_infos, m_resume;
    QList<Colonne> m_colonnes;
    QList<Ligne> m_lignes;
    QList<QPair<int, int>> m_pages;   // première ligne, nombre de lignes
};

// Ouvre la page « Imprimer » par-dessus « hote » (toute sa surface), comme « Imprimer le catalogue ».
// options : widgets de la carte Réglages (ex : « Contenu ») ; chaque changement d'une QComboBox d'options
// recalcule l'aperçu. aGauche (facultatif) : carte posée à gauche de l'aperçu (ex : clients à choisir).
// Renvoie la fonction qui recalcule l'aperçu (vide si la page est déjà ouverte).
std::function<void()> ouvrirImpressionListe(QWidget *hote, const QString &titre, const QString &sousTitre, const QString &pastille,
                           const QList<QWidget *> &options, const ProduitInterface::CreerDocument &creer,
                           const QString &nomFichier, QWidget *aGauche = nullptr);

//  Document imprimable en sections (ex : fiche diagnostic d'une machine) : même page que le catalogue
//  des produits (bandeau pétrole, logo, ligne orange, page blanche, pied), puis des sections les unes sous
//  les autres : titre, cases « étiquette / valeur », liste à puces, tableau. Découpé en pages A4 tout seul
//  (un tableau coupé reprend sa ligne de titres sur la page suivante).

class DocumentSections : public ProduitInterface::DocumentImprimable
{
public:
    struct Case { QString etiquette, valeur; QColor couleur; };
    struct Puce { QString texte; QColor couleur; };

    DocumentSections(const QString &titre, const QString &sousTitre, const QString &infos);

    void titreSection(const QString &texte);
    void cases(const QList<Case> &liste);                                       // une rangée de cases
    void puces(const QList<Puce> &liste);
    void texte(const QString &t, const QColor &couleur = QColor());
    void tableau(const QList<TableauImprimable::Colonne> &colonnes, const QList<TableauImprimable::Ligne> &lignes,
                 const QString &siVide = QString());
    void fin();   // à appeler après le dernier ajout : découpe en pages

    int nombrePages() const override { return qMax(1, int(m_pages.size())); }
    QString titreDocument() const override { return m_titre; }
    void dessinerPage(QPainter &p, int page) const override;
    QList<ExcelMaison::Feuille> feuillesExcel() const override;

private:
    QList<ExcelMaison::Rang> m_excel;   // la même chose, rang par rang, pour la version Excel
    int m_colonnesExcel = 2;
    struct Element { qreal hauteur; std::function<void(QPainter &, qreal y)> dessiner; int groupe = -1; bool repete = false; };
    QString m_titre, m_sousTitre, m_infos;
    QList<Element> m_elements;
    QList<QList<int>> m_pages;   // indices d'éléments (un indice négatif = titres de tableau répétés : -(i+1))
    int m_groupe = 0;
};

#endif // DESIGNINTERFACE_H
