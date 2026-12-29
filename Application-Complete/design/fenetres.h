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
#include <QList>
#include <QShortcut>
#include <QComboBox>
#include <QDialog>
#include <QFont>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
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

// =============================================================================
//  Fenêtres Arduino (balance, badges RFID) : même cadre que « Mon compte »
//  colonne pétrole à gauche (icône, titre, état de la connexion, port),
//  contenu à droite sur papier crème, croix en haut à droite, fenêtre qu'on tire.
// =============================================================================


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

} // namespace FenetreArduino

#endif // FENETRES_H
