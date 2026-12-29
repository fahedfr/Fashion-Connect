#include "login.h"
#include <QCursor>
#include "ui_mainwindow.h"   // interface unique de l'application
#ifdef AVEC_EMPLOYE
#include "employeinterface.h"
#else
#include "fenetres.h"
namespace EmployeInterface {   // projet sans le module Employés : mêmes messages, fenêtres communes
inline void afficherErreur(QWidget *p, const QString &t, const QString &m, const QString &d = QString())
{ Fenetre::critical(p, t, d.isEmpty() ? m : m + "\n\n" + d); }
inline void afficherSucces(QWidget *p, const QString &t, const QString &m) { Fenetre::information(p, t, m); }
}
#endif
#include "langue.h"
#include "visageinterface.h"   // module Visage : connexion avec le visage (webcam)
#include "design.h"
#include "parametres.h"   // ModeSombre : la carte de connexion suit le mode sombre

#include <QAction>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QEvent>
#include <QFontDatabase>
#include <QFormLayout>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QRadialGradient>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStackedLayout>
#include <QRandomGenerator>
#include <QRegularExpressionValidator>
#include "commande.h"   // MailLivraison : e-mail du code (compte Gmail de l'atelier)
#include <QTimer>
#include <QMouseEvent>
#include <QStyle>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QtMath>

// =============================================================================
//  Palette et polices (identiques à l'intro et au site)
// =============================================================================
namespace {
const QColor PETROLE("#0F6F74");
const QColor PETROLE_CLAIR("#13878A");
const QColor MEDAILLON("#13878A");
const QColor ORANGE("#E2712B");
const QColor PECHE("#E2712B");
const QColor TURQUOISE("#13878A");
const QColor TURQUOISE_CLAIR("#5AA29B");
const QColor FIL_CLAIR("#C4ECE2");
const QColor ENCRE_FONCEE("#13878A");
const QColor GRIS_ICONE("#1DA19F");

// Familles des polices de fonts/ (noms fixés dans les fichiers .ttf)
const QString TITRE    = "DS Playfair Bold";
const QString ITALIQUE = "DS Playfair Italic";
const QString TEXTE    = "DS Manrope";
const QString GRAS     = "DS Manrope ExtraBold";

void chargerPolices()
{
    static bool fait = false;
    if (fait) return;
    fait = true;
    for (const char *f : {":/fonts/playfair_bold.ttf", ":/fonts/playfair_italic.ttf",
                          ":/fonts/manrope_medium.ttf", ":/fonts/manrope_extrabold.ttf"})
        QFontDatabase::addApplicationFont(f);
}

double borne(double v) { return qBound(0.0, v, 1.0); }
double phase(double t, double debut, double duree) { return borne((t - debut) / duree); }
double sortieCubique(double x) { return 1 - qPow(1 - x, 3); }
QColor alpha(QColor c, double a) { c.setAlphaF(borne(a) * c.alphaF()); return c; }

// ---- Icônes au trait (grille 24 x 24, comme les icônes du site) : plus aucun emoji ----
QIcon icone(const QString &nom, const QColor &couleur)
{
    const int taille = 96;
    QPixmap pix(taille, taille);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(taille / 24.0, taille / 24.0);
    p.setPen(QPen(couleur, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    QPainterPath c;
    if (nom == "utilisateur") {
        p.drawEllipse(QPointF(12, 8), 4, 4);
        c.moveTo(4, 21);
        c.cubicTo(4, 16.5, 7.6, 14, 12, 14);
        c.cubicTo(16.4, 14, 20, 16.5, 20, 21);
    } else if (nom == "cadenas") {
        p.drawRoundedRect(QRectF(5, 11, 14, 10), 2.5, 2.5);
        c.moveTo(8, 11);
        c.lineTo(8, 7.5);
        c.arcTo(QRectF(8, 3.5, 8, 8), 180, -180);
        c.lineTo(16, 11);
        p.drawPoint(QPointF(12, 16));
    } else if (nom == "oeil" || nom == "oeil-barre") {
        c.moveTo(2, 12);
        c.cubicTo(5, 6.5, 8.5, 5, 12, 5);
        c.cubicTo(15.5, 5, 19, 6.5, 22, 12);
        c.cubicTo(19, 17.5, 15.5, 19, 12, 19);
        c.cubicTo(8.5, 19, 5, 17.5, 2, 12);
        p.drawEllipse(QPointF(12, 12), 3, 3);
        if (nom == "oeil-barre") p.drawLine(QPointF(3.5, 3.5), QPointF(20.5, 20.5));
    } else if (nom == "coche") {   // v48 : champ rempli
        p.setPen(QPen(couleur, 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        c.moveTo(5, 12.5); c.lineTo(10, 17); c.lineTo(19, 7);
    } else if (nom == "fleche") {
        c.moveTo(5, 12); c.lineTo(19, 12);
        c.moveTo(13, 6); c.lineTo(19, 12); c.lineTo(13, 18);
    } else if (nom == "enveloppe") {
        p.drawRoundedRect(QRectF(3, 5.5, 18, 13), 2, 2);
        c.moveTo(3.8, 7); c.lineTo(12, 13); c.lineTo(20.2, 7);
    } else if (nom == "alerte") {
        p.drawEllipse(QPointF(12, 12), 9, 9);
        c.moveTo(12, 7.5); c.lineTo(12, 13);
        p.drawPoint(QPointF(12, 16.5));
    }
    p.drawPath(c);
    return QIcon(pix);
}

// =============================================================================
//  Carte liquide : la page de connexion est une grande carte crème ; un panneau pétrole
//  aux bords « liquides » (ondulations lentes, fil orange) occupe un côté.
//  « Mot de passe oublié ? » : le panneau coule jusqu'à l'autre côté (le bord de devant part
//  le premier, celui de derrière suit : la goutte s'étire puis se reforme) et découvre le
//  formulaire de réinitialisation. « Retour à la connexion » le ramène.
//  Couleurs : la charte de Dar el San3aa (pétrole, orange, crème), rien d'autre.
// =============================================================================
class CarteLiquide : public QWidget
{
public:
    static constexpr double MARGE = 0;     // plein écran : la carte occupe toute la page
    static constexpr double PART = 0.44;   // largeur du panneau (part de la carte)
    static constexpr double RAYON = 0;

    explicit CarteLiquide(QWidget *parent) : QWidget(parent)
    {
        m_horloge.start();
        m_minuteur.setInterval(40);   // respiration lente des bords : 25 images/s, seulement autour du panneau
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] {
            if (window()->isMinimized() || !isVisible()) return;
            double g, d;
            bords(g, d);
            const QRectF c = carte();
            update(QRectF(g - 70 * m_s, c.top() - 2, d - g + 140 * m_s, c.height() + 4).toAlignedRect());
        });
    }

    // 0 : panneau à gauche (connexion) · 1 : panneau à droite (mot de passe oublié)
    // sens : +1 quand il part vers la droite, -1 vers la gauche (le bord de devant mène)
    void setPosition(double c, int sens) { m_c = qBound(0.0, c, 1.0); m_sens = sens; update(); }

    QRectF carte() const { return QRectF(rect()).adjusted(MARGE, MARGE * 0.5, -MARGE, -MARGE * 1.5); }

    // partie crème libre, où l'on centre le formulaire
    QRect zoneFormulaire(bool panneauADroite) const
    {
        const QRectF c = carte();
        const double lp = c.width() * PART;
        return (panneauADroite ? QRectF(c.left(), c.top(), c.width() - lp, c.height())
                               : QRectF(c.left() + lp, c.top(), c.width() - lp, c.height())).toRect();
    }

protected:
    void showEvent(QShowEvent *) override { m_minuteur.start(); }
    void hideEvent(QHideEvent *) override { m_minuteur.stop(); }

    void resizeEvent(QResizeEvent *) override
    {
        const QRectF c = carte();
        m_s = qBound(0.62, qMin(c.width() / 1150.0, c.height() / 730.0), 1.2);
        const QPixmap source(":/icons/embleme_clair.png");
        const double dpr = devicePixelRatioF();
        if (!source.isNull()) {
            m_logo = source.scaledToHeight(qRound(176 * m_s * dpr), Qt::SmoothTransformation);
            m_logo.setDevicePixelRatio(dpr);
        }
        m_fond = QPixmap();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.setRenderHint(QPainter::TextAntialiasing);
        const QRectF c = carte();
        const double t = m_horloge.elapsed() / 1000.0;

        // carte crème et son ombre (image gardée : elle ne bouge jamais)
        const double dpr = devicePixelRatioF();
        if (m_fond.isNull() || m_sombre != ModeSombre::actif() || m_fond.size() != (QSizeF(size()) * dpr).toSize()) {
            m_sombre = ModeSombre::actif();   // la carte suit le mode clair / sombre, comme les champs
            m_fond = QPixmap((QSizeF(size()) * dpr).toSize());
            m_fond.setDevicePixelRatio(dpr);
            m_fond.fill(Qt::transparent);
            QPainter f(&m_fond);
            f.setRenderHint(QPainter::Antialiasing);
            Design::ombre(f, c, RAYON, 1.4, 1.3);
            QPainterPath forme;
            forme.addRoundedRect(c, RAYON, RAYON);
            f.fillPath(forme, ModeSombre::fond(QColor("#FFFDF8")));
            f.setClipPath(forme);
            Design::motifEtoiles(f, c, m_sombre ? QColor(196, 236, 226, 16) : QColor(241, 232, 220), 86 * m_s, 1.0);
        }
        p.drawPixmap(0, 0, m_fond);

        QPainterPath forme;
        forme.addRoundedRect(c, RAYON, RAYON);
        p.setClipPath(forme);

        double g, d;
        bords(g, d);
        const double etire = qMax(0.0, (d - g) - c.width() * PART) / (c.width() * (1 - PART));   // 0 au repos
        const QPainterPath liquide = cheminLiquide(c, g, d, t, etire);

        QLinearGradient degrade(c.topLeft(), c.bottomRight());
        degrade.setColorAt(0, QColor("#1A9896"));
        degrade.setColorAt(0.55, QColor("#13878A"));
        degrade.setColorAt(1, QColor("#0F6F74"));
        p.fillPath(liquide, degrade);

        p.save();
        p.setClipPath(liquide, Qt::IntersectClip);
        Design::motifEtoiles(p, c, QColor(196, 236, 226, 24), 76 * m_s, 1.0, QPointF(g * 0.08, 0));
        dessinerVague(p, c, t);
        dessinerContenu(p, c, g, d, etire);
        p.restore();

        // fil orange le long des bords intérieurs (comme le bord de la carte de visite)
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(ORANGE, 3.2 * m_s, Qt::SolidLine, Qt::RoundCap));
        if (g > c.left() + 1) p.drawPath(bord(c, g, +1, t, etire, -3 * m_s));
        if (d < c.right() - 1) p.drawPath(bord(c, d, -1, t, etire, 3 * m_s));
    }

private:
    static double lisse(double x)
    {
        x = qBound(0.0, x, 1.0);
        return x < 0.5 ? 4 * x * x * x : 1 - qPow(-2 * x + 2, 3) / 2;
    }

    // position des bords gauche (g) et droit (d) du panneau : le bord de devant part le premier
    void bords(double &g, double &d) const
    {
        const QRectF c = carte();
        const double lp = c.width() * PART, course = c.width() - lp;
        const double avance = 0.72, retard = 1 - avance;
        if (m_sens >= 0) {
            d = c.left() + lp + course * lisse(m_c / avance);
            g = c.left() + course * lisse((m_c - retard) / avance);
        } else {
            g = c.left() + course * (1 - lisse((1 - m_c) / avance));
            d = c.left() + lp + course * (1 - lisse((1 - m_c - retard) / avance));
        }
    }

    // un bord ondulé ; cote = +1 pour un bord gauche (le panneau est à sa droite), -1 pour un bord droit
    QPainterPath bord(const QRectF &c, double x0, int cote, double t, double etire, double decalage = 0) const
    {
        const double H = c.height(), s = m_s;
        const double ventre = (30 - 12 * etire) * s;               // la crème entre en douceur dans le panneau
        const double houle = (7 + 30 * etire) * s;                 // ondulation : forte pendant la coulée
        QPainterPath chemin;
        for (double y = c.top() - 4; y <= c.bottom() + 6; y += 5) {
            const double u = (y - c.top()) / H;
            const double x = x0 + cote * ventre * qSin(M_PI * u)
                             + houle * qSin(2.3 * M_PI * u + t * 0.75 + cote)
                             + 3.5 * s * qSin(5.2 * M_PI * u - t * 0.55)
                             + decalage;
            if (y <= c.top() - 4) chemin.moveTo(x, y); else chemin.lineTo(x, y);
        }
        return chemin;
    }

    QPainterPath cheminLiquide(const QRectF &c, double g, double d, double t, double etire) const
    {
        QPainterPath gauche = g > c.left() + 1 ? bord(c, g, +1, t, etire)
                                               : QPainterPath(QPointF(c.left() - 4, c.top() - 4));
        if (g <= c.left() + 1) gauche.lineTo(c.left() - 4, c.bottom() + 6);
        QPainterPath droite = d < c.right() - 1 ? bord(c, d, -1, t, etire)
                                                : QPainterPath(QPointF(c.right() + 4, c.top() - 4));
        if (d >= c.right() - 1) droite.lineTo(c.right() + 4, c.bottom() + 6);
        QPainterPath forme = gauche;
        forme.connectPath(droite.toReversed());
        forme.closeSubpath();
        return forme;
    }

    // vague sombre + fil orange en bas du panneau (le bas de la carte de visite)
    void dessinerVague(QPainter &p, const QRectF &c, double t)
    {
        const double s = m_s, base = c.bottom() - 58 * s;
        auto y = [&](double x) {
            const double u = (x - c.left()) / c.width() * 2 * M_PI;
            return base + 18 * s * qSin(u * 1.1 + t * 0.45) + 7 * s * qSin(u * 2.6 - t * 0.3);
        };
        QPainterPath v(QPointF(c.left() - 4, c.bottom() + 4));
        for (double x = c.left() - 4; x <= c.right() + 8; x += 6) v.lineTo(x, y(x));
        v.lineTo(c.right() + 8, c.bottom() + 4);
        v.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#0D5F63"));
        p.drawPath(v);
        QPainterPath fil;
        for (double x = c.left() - 4; x <= c.right() + 8; x += 5) {
            const QPointF pt(x, y(x) - 6 * s);
            if (x <= c.left() - 4) fil.moveTo(pt); else fil.lineTo(pt);
        }
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(ORANGE, 2.4 * s, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(fil);
    }

    // logo, nom et slogan, au centre du panneau ; ils s'effacent pendant que le panneau coule
    void dessinerContenu(QPainter &p, const QRectF &c, double g, double d, double etire)
    {
        const double opacite = qBound(0.0, 1 - etire * 2.6, 1.0);
        if (opacite <= 0.01) return;
        const double s = m_s, cx = (qMax(g, c.left()) + qMin(d, c.right())) / 2;
        const double cy = c.top() + c.height() * 0.36;
        p.save();
        p.setOpacity(opacite);
        if (!m_logo.isNull()) {
            const QSizeF taille = QSizeF(m_logo.size()) / m_logo.devicePixelRatio();
            p.drawPixmap(QPointF(cx - taille.width() / 2, cy - taille.height() / 2), m_logo);
        }
        QPen couture(alpha(ORANGE, 0.85), 2.0 * s, Qt::CustomDashLine, Qt::FlatCap);
        couture.setDashPattern({4.0, 3.0});
        p.setPen(couture);
        p.setBrush(Qt::NoBrush);
        const double R = 124 * s;
        p.drawEllipse(QPointF(cx, cy), R, R);

        QFont f(Design::TITRE_SERIF);
        f.setPixelSize(qRound(44 * s));
        f.setWeight(QFont::Bold);
        const QFontMetricsF fm(f);
        const QString a = "Dar el ", b = "san3aa";
        const double l = fm.horizontalAdvance(a + b), y = cy + R + 64 * s;
        p.setFont(f);
        p.setPen(QColor("#FFFDF8"));
        p.drawText(QPointF(cx - l / 2, y), a);
        p.setPen(FIL_CLAIR);
        p.drawText(QPointF(cx - l / 2 + fm.horizontalAdvance(a), y), b);

        QFont ar(Design::ARABE);
        ar.setPixelSize(qRound(20 * s));
        p.setFont(ar);
        p.setPen(QColor("#F2A06B"));
        p.drawText(QRectF(cx - 260 * s, y + 14 * s, 520 * s, 40 * s), Qt::AlignCenter,
                   QString::fromUtf8("الصنعة عليك، والباقي علينا"));

        QFont dv(Design::TEXTE);
        dv.setPixelSize(qRound(11 * s));
        dv.setWeight(QFont::DemiBold);
        dv.setLetterSpacing(QFont::AbsoluteSpacing, 2.6 * s);
        p.setFont(dv);
        p.setOpacity(opacite * 0.75);
        p.setPen(FIL_CLAIR);
        p.drawText(QRectF(cx - 260 * s, y + 58 * s, 520 * s, 22 * s), Qt::AlignCenter,
                   Langue::tr("CONNECTER · PRODUIRE · RÉUSSIR"));
        p.restore();
    }

    QTimer m_minuteur;
    QElapsedTimer m_horloge;
    double m_s = 1, m_c = 0;
    int m_sens = 1;
    QPixmap m_logo, m_fond;
    bool m_sombre = false;   // mode de l'image gardée dans m_fond
};

// Feuille de style de toute la page de connexion (remplace celle de mainwindow.ui)
const char *STYLE_PAGE = R"(
QWidget#pageLogin { background:#F3EDE3; }
QWidget#formConnexion { background:transparent; }
QWidget#formConnexion QLabel { background:transparent; }
QLabel#surtitreConnexion { color:#B9561A; font-family:'DS Manrope ExtraBold','Segoe UI'; font-size:12px; letter-spacing:2px; }
QLabel#titreConnexion { color:#13878A; font-family:'DS Playfair'; font-weight:700; font-size:42px; }
QLabel#sousTitreConnexion { color:#4B6461; font-family:'DS Manrope','Segoe UI'; font-size:15px; }
QLabel#etiquetteConnexion { color:#16363A; font-family:'DS Manrope ExtraBold','Segoe UI'; font-size:13px; }
QLineEdit#usernameEdit, QLineEdit#passwordEdit {
  background:#FAF6EF; border:1.5px solid #EAE2D5; border-radius:14px; padding:0 12px 0 6px;
  min-height:52px; max-height:52px; color:#16363A; font-family:'DS Manrope','Segoe UI'; font-size:15px;
  selection-background-color:#13878A; selection-color:#FFFDF8; }
QLineEdit#usernameEdit:hover, QLineEdit#passwordEdit:hover { border-color:#DCD2C1; }
QLineEdit#usernameEdit:focus, QLineEdit#passwordEdit:focus { background:#FFFDF8; border:2px solid #13878A; }
QPushButton#forgotButton { background:transparent; border:none; color:#13878A; padding:0;
  font-family:'DS Manrope ExtraBold','Segoe UI'; font-size:13px; text-align:right; }
QPushButton#forgotButton:hover { color:#B9561A; text-decoration:underline; }
QPushButton#connectButton { background:#13878A; color:#FFFDF8; border:none; border-radius:14px;
  min-height:54px; max-height:54px; font-family:'DS Manrope'; font-weight:700; font-size:16px; padding:0 24px; }
QPushButton#connectButton:hover { background:#1DA19F; }
QPushButton#connectButton[attrapable="false"] { background:#E9E2D6; color:#9AA9A7; }
QPushButton#connectButton[attrapable="false"]:hover { background:#E9E2D6; }
QLabel#indiceConnexion { color:#4B6461; font-family:'DS Manrope','Segoe UI'; font-size:12px; background:transparent; }
QPushButton#connectButton:pressed { background:#0F6F74; }
QLineEdit[class="champOubli"] {
  background:#FAF6EF; border:1.5px solid #EAE2D5; border-radius:14px; padding:0 12px 0 6px;
  min-height:50px; max-height:50px; color:#16363A; font-family:'DS Manrope','Segoe UI'; font-size:15px;
  selection-background-color:#13878A; selection-color:#FFFDF8; }
QLineEdit[class="champOubli"]:hover { border-color:#DCD2C1; }
QLineEdit[class="champOubli"]:focus { background:#FFFDF8; border:2px solid #13878A; }
QLineEdit#champCode { font-family:'DS Manrope ExtraBold','Segoe UI'; font-size:24px; letter-spacing:10px; color:#13878A; }
QPushButton[class="btnPrincipal"] { background:#13878A; color:#FFFDF8; border:none; border-radius:14px;
  min-height:54px; max-height:54px; font-family:'DS Manrope'; font-weight:700; font-size:16px; padding:0 24px; }
QPushButton[class="btnPrincipal"]:hover { background:#1DA19F; }
QPushButton[class="btnPrincipal"]:pressed { background:#0F6F74; }
QPushButton[class="btnPrincipal"]:disabled { background:#5AA29B; }
QPushButton[class="lienOubli"] { background:transparent; border:none; color:#13878A; padding:4px;
  font-family:'DS Manrope ExtraBold','Segoe UI'; font-size:13px; }
QPushButton[class="lienOubli"]:hover { color:#B9561A; text-decoration:underline; }
QPushButton[class="lienOubli"]:disabled { color:#9DB3AF; }
QFrame#erreurConnexion { background:#FBEADB; border:1px solid #F4C29F; border-radius:12px; }
QLabel#erreurTexteConnexion { color:#B9561A; font-family:'DS Manrope','Segoe UI'; font-size:13px; }
)";
}   // namespace

// =============================================================================
// =============================================================================
//  v48 : « runaway login » (reel Dg4gey1BATI). Tant que les deux champs ne sont pas
//  remplis, le bouton « Se connecter » est gris et s'échappe d'un bout à l'autre de sa
//  piste quand la souris s'approche (plus lentement quand un champ est rempli), au lieu
//  de faire trembler la page. Les deux champs remplis : il redevient pétrole, s'élargit
//  et se laisse attraper.
// =============================================================================
class PisteConnexion : public QWidget
{
public:
    PisteConnexion(QPushButton *bouton, QWidget *parent) : QWidget(parent), m_bouton(bouton)
    {
        bouton->setParent(this);
        setFixedHeight(62);
        setMouseTracking(true);
        bouton->setMouseTracking(true);
        bouton->installEventFilter(this);
        m_animPos = new QVariantAnimation(this);
        connect(m_animPos, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_pos = v.toDouble(); placer(); });
        m_animLarg = new QVariantAnimation(this);
        m_animLarg->setDuration(520);
        QEasingCurve c(QEasingCurve::OutBack);
        c.setOvershoot(1.3);
        m_animLarg->setEasingCurve(c);
        connect(m_animLarg, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_larg = v.toDouble(); placer(); });
    }
    // 0 = deux champs vides, 1 = un champ rempli, 2 = prêt
    void setEtat(int etat)
    {
        if (etat == m_etat) return;
        const bool pret = etat == 2, etaitPret = m_etat == 2;
        m_etat = etat;
        m_bouton->setProperty("attrapable", pret);
        m_bouton->style()->unpolish(m_bouton);
        m_bouton->style()->polish(m_bouton);
        m_bouton->setIcon(icone("fleche", pret ? QColor("#FFFDF8") : QColor("#9AA9A7")));
        m_bouton->setCursor(pret ? Qt::PointingHandCursor : Qt::ForbiddenCursor);
        if (pret != etaitPret) {
            m_animLarg->stop();
            m_animLarg->setStartValue(m_larg);
            m_animLarg->setEndValue(pret ? 1.0 : 0.0);
            m_animLarg->start();
            if (pret) aller(0.5, 520);   // revient au centre, pleine largeur
        }
        update();
    }
    int etat() const { return m_etat; }
    // le bouton saute de l'autre côté (Entrée, clic attrapé de justesse, souris trop près)
    void esquiver()
    {
        if (m_etat == 2) return;
        if (m_animPos->state() == QAbstractAnimation::Running) return;
        const double cible = m_pos > 0.5 ? 0.0 : 1.0;
        if (m_etat == 1) aller(m_pos > 0.5 ? m_pos - 0.6 : m_pos + 0.6, 900);   // il ralentit
        else aller(cible, 420);
    }

protected:
    double largeurBouton() const
    {
        const double petite = width() * 0.58, grande = width() - 8;
        return petite + (grande - petite) * m_larg;
    }
    QRectF rectBouton(double pos) const
    {
        const double bw = largeurBouton();
        return QRectF(4 + qBound(0.0, pos, 1.0) * (width() - 8 - bw) + (pos - qBound(0.0, pos, 1.0)) * 30, 4, bw, height() - 8);
    }
    void aller(double cible, int duree)
    {
        cible = qBound(0.0, cible, 1.0);
        m_depart = m_pos;
        m_animPos->stop();
        m_animPos->setDuration(duree);
        QEasingCurve c(QEasingCurve::OutBack);
        c.setOvershoot(m_etat == 0 ? 2.0 : 1.2);
        m_animPos->setEasingCurve(c);
        m_animPos->setStartValue(m_pos);
        m_animPos->setEndValue(cible);
        m_animPos->start();
    }
    void placer()
    {
        m_bouton->setGeometry(rectBouton(m_pos).toRect());
        update();
    }
    void approche(const QPoint &p)
    {
        if (m_etat == 2) return;
        const QRectF b = rectBouton(m_pos);
        if (b.adjusted(-36, -14, 36, 14).contains(p)) esquiver();
    }
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_bouton && m_etat < 2) {
            if (e->type() == QEvent::Enter) esquiver();
            else if (e->type() == QEvent::MouseMove)
                approche(m_bouton->mapToParent(static_cast<QMouseEvent *>(e)->position().toPoint()));
        }
        return QWidget::eventFilter(o, e);
    }
    void mouseMoveEvent(QMouseEvent *e) override { approche(e->position().toPoint()); }
    void resizeEvent(QResizeEvent *) override { placer(); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        if (m_larg < 0.98) {   // la piste n'apparaît que tant qu'il faut « l'attraper »
            p.setPen(QPen(alpha(ModeSombre::bordure(QColor("#DCD2C1")), 1 - m_larg), 1, Qt::DashLine));
            p.setBrush(alpha(ModeSombre::fond(QColor("#F3EDE3")), 1 - m_larg));
            p.drawRoundedRect(r, 18, 18);
        }
        // traînée élastique entre l'ancienne et la nouvelle place pendant le saut
        if (m_animPos->state() == QAbstractAnimation::Running && m_etat < 2) {
            const double t = m_animPos->currentTime() / double(qMax(1, m_animPos->duration()));
            const QRectF a = rectBouton(m_depart), b = rectBouton(m_pos);
            const QRectF trainee = a.united(b).adjusted(0, 10 + 8 * t, 0, -10 - 8 * t);
            p.setPen(Qt::NoPen);
            p.setBrush(alpha(QColor("#13878A"), 0.16 * (1 - t)));
            p.drawRoundedRect(trainee, trainee.height() / 2, trainee.height() / 2);
        }
    }

private:
    QPushButton *m_bouton;
    QVariantAnimation *m_animPos = nullptr, *m_animLarg = nullptr;
    double m_pos = 0.5, m_depart = 0.5, m_larg = 0;
    int m_etat = -1;
};

Login::Login(Ui::MainWindow *uiWindow, QWidget *parent)
    : QObject(parent)
    , ui(uiWindow)
    , m_parent(parent)
{
    chargerPolices();
    construireInterface();

    connect(ui->connectButton, &QPushButton::clicked, this, &Login::on_connectButton_clicked);
    connect(ui->passwordEye, &QPushButton::clicked, this, &Login::on_passwordEye_clicked);
    connect(ui->forgotButton, &QPushButton::clicked, this, &Login::on_forgotButton_clicked);
    connect(ui->usernameEdit, &QLineEdit::returnPressed, this, &Login::on_connectButton_clicked);
    connect(ui->passwordEdit, &QLineEdit::returnPressed, this, &Login::on_connectButton_clicked);
    connect(ui->usernameEdit, &QLineEdit::textEdited, this, &Login::masquerErreurLocale);
    connect(ui->usernameEdit, &QLineEdit::textChanged, this, &Login::majPiste);   // v48
    connect(ui->passwordEdit, &QLineEdit::textChanged, this, &Login::majPiste);
    connect(ui->passwordEdit, &QLineEdit::textEdited, this, &Login::masquerErreurLocale);
}

void Login::construireInterface()
{
    QWidget *page = ui->pageLogin;
    page->setStyleSheet(STYLE_PAGE);

    // panneau animé de gauche
    m_vitrine = new CarteLiquide(page);

    // colonne du formulaire (les champs et boutons du .ui y sont déplacés)
    m_formulaire = new QWidget(m_vitrine);
    m_formulaire->setObjectName("formConnexion");
    m_formulaire->setFixedWidth(440);
    auto *col = new QVBoxLayout(m_formulaire);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(0);

    auto *surtitre = new QLabel("ESPACE ATELIER", m_formulaire);
    surtitre->setObjectName("surtitreConnexion");
    auto *ligneSurtitre = new QHBoxLayout;
    ligneSurtitre->setSpacing(12);
    auto *trait = new QFrame(m_formulaire);
    trait->setFixedSize(28, 2);
    trait->setStyleSheet("background:#E2712B; border:none;");
    ligneSurtitre->addWidget(trait, 0, Qt::AlignVCenter);
    ligneSurtitre->addWidget(surtitre);
    ligneSurtitre->addStretch();
    col->addLayout(ligneSurtitre);
    col->addSpacing(18);

    auto *titre = new QLabel(m_formulaire);
    titre->setObjectName("titreConnexion");
    titre->setTextFormat(Qt::RichText);
    titre->setText("Bienvenue<br>à <span style=\"font-family:'DS Playfair Italic','Georgia'; color:#13878A;\">l'atelier</span>.");
    col->addWidget(titre);
    col->addSpacing(14);

    auto *sousTitre = new QLabel("Produits, commandes, clients, équipes et machines : "
                                 "tout l'atelier vous attend.", m_formulaire);
    sousTitre->setObjectName("sousTitreConnexion");
    sousTitre->setWordWrap(true);
    col->addWidget(sousTitre);
    col->addSpacing(26);

    // --- identifiant ---
    auto *etiquetteLogin = new QLabel("Nom d'utilisateur", m_formulaire);
    etiquetteLogin->setObjectName("etiquetteConnexion");
    col->addWidget(etiquetteLogin);
    col->addSpacing(8);
    ui->usernameEdit->setParent(m_formulaire);
    ui->usernameEdit->setPlaceholderText("Votre identifiant");
    ui->usernameEdit->addAction(icone("utilisateur", GRIS_ICONE), QLineEdit::LeadingPosition);
    col->addWidget(ui->usernameEdit);
    col->addSpacing(20);

    // --- mot de passe (+ « oublié ? » sur la même ligne que l'étiquette) ---
    auto *ligneMdp = new QHBoxLayout;
    auto *etiquetteMdp = new QLabel("Mot de passe", m_formulaire);
    etiquetteMdp->setObjectName("etiquetteConnexion");
    ui->forgotButton->setParent(m_formulaire);
    ui->forgotButton->setText("Mot de passe oublié ?");
    ui->forgotButton->setIcon(QIcon());
    ui->forgotButton->setCursor(Qt::PointingHandCursor);
    ui->forgotButton->setFlat(true);
    ui->forgotButton->setMinimumSize(0, 0);
    ui->forgotButton->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    ligneMdp->addWidget(etiquetteMdp);
    ligneMdp->addStretch();
    ligneMdp->addWidget(ui->forgotButton);
    col->addLayout(ligneMdp);
    col->addSpacing(8);

    ui->passwordEdit->setParent(m_formulaire);
    ui->passwordEdit->setEchoMode(QLineEdit::Password);
    ui->passwordEdit->setPlaceholderText("Votre mot de passe");
    ui->passwordEdit->addAction(icone("cadenas", GRIS_ICONE), QLineEdit::LeadingPosition);
    m_oeil = ui->passwordEdit->addAction(icone("oeil", GRIS_ICONE), QLineEdit::TrailingPosition);
    m_oeil->setToolTip("Afficher le mot de passe");
    connect(m_oeil, &QAction::triggered, this, &Login::on_passwordEye_clicked);
    ui->passwordEye->hide();   // remplacé par l'oeil dans le champ
    // v48 : petite coche dans chaque champ rempli
    m_cocheIdent = ui->usernameEdit->addAction(icone("coche", PETROLE), QLineEdit::TrailingPosition);
    m_cocheMdp = ui->passwordEdit->addAction(icone("coche", PETROLE), QLineEdit::TrailingPosition);
    m_cocheIdent->setVisible(false);
    m_cocheMdp->setVisible(false);
    col->addWidget(ui->passwordEdit);
    col->addSpacing(16);

    // --- message d'erreur (caché tant qu'il n'y a rien à dire) ---
    m_erreur = new QFrame(m_formulaire);
    m_erreur->setObjectName("erreurConnexion");
    auto *ligneErreur = new QHBoxLayout(m_erreur);
    ligneErreur->setContentsMargins(14, 10, 14, 10);
    ligneErreur->setSpacing(10);
    auto *iconeErreur = new QLabel(m_erreur);
    iconeErreur->setPixmap(icone("alerte", QColor("#B9561A")).pixmap(18, 18));
    m_erreurTexte = new QLabel(m_erreur);
    m_erreurTexte->setObjectName("erreurTexteConnexion");
    m_erreurTexte->setWordWrap(true);
    ligneErreur->addWidget(iconeErreur, 0, Qt::AlignTop);
    ligneErreur->addWidget(m_erreurTexte, 1);
    m_erreur->hide();
    col->addWidget(m_erreur);
    col->addSpacing(16);

    // --- bouton principal (flèche à droite du texte) ---
    ui->connectButton->setParent(m_formulaire);
    ui->connectButton->setText("Se connecter");
    ui->connectButton->setIcon(icone("fleche", ENCRE_FONCEE));
    ui->connectButton->setIconSize(QSize(18, 18));
    ui->connectButton->setLayoutDirection(Qt::RightToLeft);
    ui->connectButton->setCursor(Qt::PointingHandCursor);
    ui->connectButton->setMinimumSize(0, 0);
    ui->connectButton->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    m_piste = new PisteConnexion(ui->connectButton, m_formulaire);   // v48 : bouton qui s'échappe
    col->addWidget(m_piste);
    m_indice = new QLabel(m_formulaire);
    m_indice->setObjectName("indiceConnexion");
    m_indice->setAlignment(Qt::AlignCenter);
    col->addSpacing(6);
    col->addWidget(m_indice);
    col->addSpacing(8);

    // --- module Visage : se connecter avec le visage (webcam) ---
    auto *btnVisage = new QPushButton("  Se connecter avec le visage", m_formulaire);
    btnVisage->setObjectName("btnVisage");
    btnVisage->setIcon(FenetreVisage::icone(QColor("#0F6F74")));
    btnVisage->setIconSize(QSize(22, 22));
    btnVisage->setCursor(Qt::PointingHandCursor);
    btnVisage->setStyleSheet(
        "QPushButton#btnVisage{background:#FFFDF8;color:#13878A;border:2px solid #13878A;border-radius:27px;"
        "min-height:50px;font-family:'DS Manrope ExtraBold','Segoe UI';font-size:14px;}"
        "QPushButton#btnVisage:hover{background:#F3EDE3;}"
        "QPushButton#btnVisage:pressed{background:#F3EDE3;}");
    connect(btnVisage, &QPushButton::clicked, this, &Login::connexionVisage);
    col->addWidget(btnVisage);
    col->addSpacing(8);
    auto *btnEnregistrer = new QPushButton("Enregistrer mon visage", m_formulaire);
    btnEnregistrer->setObjectName("btnEnregistrerVisage");
    btnEnregistrer->setCursor(Qt::PointingHandCursor);
    btnEnregistrer->setToolTip("Saisissez d'abord votre nom d'utilisateur et votre mot de passe");
    btnEnregistrer->setStyleSheet(
        "QPushButton#btnEnregistrerVisage{background:transparent;border:none;color:#4B6461;"
        "font-family:'DS Manrope','Segoe UI';font-size:12px;text-decoration:underline;padding:4px;}"
        "QPushButton#btnEnregistrerVisage:hover{color:#B9561A;}");
    connect(btnEnregistrer, &QPushButton::clicked, this, &Login::enregistrerVisage);
    // « Gérer les Face ID » : voir tous les visages enregistrés et en supprimer un (administrateur)
    auto *btnGerer = new QPushButton("Gérer les Face ID", m_formulaire);
    btnGerer->setObjectName("btnGererVisages");
    btnGerer->setCursor(Qt::PointingHandCursor);
    btnGerer->setToolTip("Administrateur : saisissez d'abord votre nom d'utilisateur et votre mot de passe");
    btnGerer->setStyleSheet(
        "QPushButton#btnGererVisages{background:transparent;border:none;color:#4B6461;"
        "font-family:'DS Manrope','Segoe UI';font-size:12px;text-decoration:underline;padding:4px;}"
        "QPushButton#btnGererVisages:hover{color:#B9561A;}");
    connect(btnGerer, &QPushButton::clicked, this, &Login::gererVisages);
    auto *ligneVisage = new QHBoxLayout;
    ligneVisage->setSpacing(6);
    ligneVisage->addStretch();
    ligneVisage->addWidget(btnEnregistrer);
    auto *point = new QLabel("·", m_formulaire);
    point->setStyleSheet("color:#5AA29B;background:transparent;");
    ligneVisage->addWidget(point);
    ligneVisage->addWidget(btnGerer);
    ligneVisage->addStretch();
    col->addLayout(ligneVisage);
    col->addSpacing(22);

    for (QWidget *w : std::initializer_list<QWidget *>{ui->usernameEdit, ui->passwordEdit, ui->forgotButton, ui->connectButton})
        w->show();

    // l'ancien décor du .ui n'est plus utilisé
    ui->rightPanel->hide();

    construireOubli();
    majPiste();   // v48 : bouton gris + indice tant que les champs sont vides
    page->installEventFilter(this);
}

bool Login::eventFilter(QObject *objet, QEvent *evenement)
{
    if (objet == ui->pageLogin && evenement->type() == QEvent::Show) {
        if (m_modeOubli) {                     // retour sur la page (déconnexion) : toujours la connexion
            if (m_animBascule) m_animBascule->stop();
            m_modeOubli = false;
            m_formOubli->hide();
            m_formOubli->setGraphicsEffect(nullptr);
            m_formulaire->show();
            static_cast<CarteLiquide *>(m_vitrine)->setPosition(0, -1);
        }
        masquerErreurLocale();
        animerEntree();
        QTimer::singleShot(0, ui->usernameEdit->text().isEmpty() ? ui->usernameEdit : ui->passwordEdit,
                           qOverload<>(&QWidget::setFocus));
    }
    return QObject::eventFilter(objet, evenement);
}

// Le formulaire arrive en glissant (après la vitrine)
void Login::animerEntree()
{
    if (!m_animEntree) {
        m_animEntree = new QVariantAnimation(this);
        m_animEntree->setDuration(750);
        m_animEntree->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_animEntree, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            const double x = v.toDouble();
            m_formulaire->move(m_posFormulaire + QPoint(0, qRound((1 - x) * 28)));
            if (auto *effet = qobject_cast<QGraphicsOpacityEffect *>(m_formulaire->graphicsEffect()))
                effet->setOpacity(x);
        });
        connect(m_animEntree, &QVariantAnimation::finished, this, [this] {
            m_formulaire->setGraphicsEffect(nullptr);   // texte net une fois arrivé
            m_formulaire->move(m_posFormulaire);
        });
    }
    m_animEntree->stop();
    auto *effet = new QGraphicsOpacityEffect(m_formulaire);
    effet->setOpacity(0);
    m_formulaire->setGraphicsEffect(effet);
    m_animEntree->setStartValue(0.0);
    m_animEntree->setEndValue(1.0);
    QTimer::singleShot(250, m_animEntree, [this] { m_animEntree->start(); });
}

// Petit tremblement horizontal du formulaire (mauvais identifiants, champs vides)
void Login::secouer()
{
    if (!m_animSecousse) {
        m_animSecousse = new QVariantAnimation(this);
        m_animSecousse->setDuration(420);
        m_animSecousse->setStartValue(0.0);
        m_animSecousse->setEndValue(1.0);
        connect(m_animSecousse, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            const double x = v.toDouble();
            m_formulaire->move(m_posFormulaire + QPoint(qRound(qSin(x * M_PI * 6) * 10 * (1 - x)), 0));
        });
        connect(m_animSecousse, &QVariantAnimation::finished, this, [this] { m_formulaire->move(m_posFormulaire); });
    }
    if (m_animEntree && m_animEntree->state() == QAbstractAnimation::Running) return;
    m_animSecousse->stop();
    m_animSecousse->start();
}

void Login::afficherErreurLocale(const QString &message)
{
    m_erreur->setStyleSheet(QString());   // rouge (le vert sert au « mot de passe changé »)
    m_erreurTexte->setText(message);
    m_erreur->show();
    m_formulaire->adjustSize();
    secouer();
}

void Login::masquerErreurLocale()
{
    if (!m_erreur || m_erreur->isHidden()) return;
    m_erreur->hide();
    m_formulaire->adjustSize();
}

void Login::majPiste()
{
    if (!m_piste) return;
    const bool a = !ui->usernameEdit->text().trimmed().isEmpty(), b = !ui->passwordEdit->text().isEmpty();
    m_piste->setEtat(int(a) + int(b));
    if (m_cocheIdent) m_cocheIdent->setVisible(a);
    if (m_cocheMdp) m_cocheMdp->setVisible(b);
    if (m_indice) {
        const int n = int(a) + int(b);
        m_indice->setText(n == 0 ? Langue::tr("Remplissez les deux champs pour l'attraper.")
                        : n == 1 ? Langue::tr("Encore un champ... il ralentit.")
                                 : Langue::tr("C'est bon, il vous attend."));
        m_indice->setStyleSheet(n == 2 ? "color:#13878A;font-weight:700;" : QString());
    }
}

void Login::on_connectButton_clicked()
{
    const QString login = ui->usernameEdit->text().trimmed();
    const QString motDePasse = ui->passwordEdit->text();

    if (login.isEmpty() || motDePasse.isEmpty()) {
        // v48 : plus de tremblement : le bouton s'échappe et le petit texte dit quoi remplir
        if (m_piste) m_piste->esquiver();
        majPiste();
        (login.isEmpty() ? ui->usernameEdit : ui->passwordEdit)->setFocus();
        return;
    }

    int idEmploye = 0;
    bool erreurBase = false;
    if (!verifierIdentifiants(login, motDePasse, &idEmploye, &erreurBase)) {
        if (erreurBase) return;
        afficherErreurLocale("Nom d'utilisateur ou mot de passe incorrect.");
        ui->passwordEdit->clear();
        ui->passwordEdit->setFocus();
        return;
    }

    masquerErreurLocale();
    ui->passwordEdit->clear();
    emit connexionReussie(login);   // MainWindow ouvre l'application
}

// Vérifie le login et le mot de passe dans la table EMPLOYE (mots de passe hachés : voir Employe)
bool Login::verifierIdentifiants(const QString &login, const QString &motDePasse, int *idEmploye, bool *erreurBase)
{
    *erreurBase = false;
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) {
        afficherErreurLocale("La base Oracle n'est pas disponible : connexion impossible pour le moment.");
        *erreurBase = true;
        return false;
    }

    QSqlQuery q(db);
    q.prepare("SELECT ID_EMPLOYE, MOT_DE_PASSE FROM EMPLOYE "
              "WHERE (UPPER(LOGIN) = UPPER(:login) "
              "       OR (UPPER(:login) = 'ADMIN' AND UPPER(LOGIN) = 'ADMINN') "
              "       OR (UPPER(:login) = 'ADMINN' AND UPPER(LOGIN) = 'ADMIN'))");
    q.bindValue(":login", login);

    if (!q.exec()) {
        EmployeInterface::afficherErreur(m_parent, "Erreur Oracle",
                                "Vérification impossible des identifiants.", q.lastError().text());
        *erreurBase = true;
        return false;
    }
    while (q.next()) {
        if (!Employe::motDePasseCorrect(motDePasse, q.value(1).toString())) continue;
        *idEmploye = q.value(0).toInt();
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
//  MODULE VISAGE (Face ID)
// ---------------------------------------------------------------------------
// « Se connecter avec le visage » : la webcam cherche le visage parmi les employés enregistrés
void Login::connexionVisage()
{
    if (!QSqlDatabase::database().isOpen()) {
        afficherErreurLocale("La base Oracle n'est pas disponible : connexion impossible pour le moment.");
        return;
    }
    masquerErreurLocale();
    FenetreVisage fenetre(FenetreVisage::Connexion, m_parent);
    if (fenetre.exec() != QDialog::Accepted || fenetre.loginReconnu().isEmpty())
        return;
    ui->passwordEdit->clear();
    emit connexionReussie(fenetre.loginReconnu());   // même suite qu'avec le mot de passe (rideau « Bonjour »)
}

// « Enregistrer mon visage » : on vérifie d'abord le login + mot de passe saisis, puis la webcam prend le visage
void Login::enregistrerVisage()
{
    const QString login = ui->usernameEdit->text().trimmed();
    const QString motDePasse = ui->passwordEdit->text();
    if (login.isEmpty() || motDePasse.isEmpty()) {
        afficherErreurLocale("Pour enregistrer votre visage, saisissez d'abord votre nom d'utilisateur "
                             "et votre mot de passe.");
        (login.isEmpty() ? ui->usernameEdit : ui->passwordEdit)->setFocus();
        return;
    }
    int idEmploye = 0;
    bool erreurBase = false;
    if (!verifierIdentifiants(login, motDePasse, &idEmploye, &erreurBase)) {
        if (!erreurBase) afficherErreurLocale("Nom d'utilisateur ou mot de passe incorrect.");
        return;
    }
    masquerErreurLocale();
    const bool remplacer = Visage::aUnVisage(idEmploye);
    FenetreVisage fenetre(FenetreVisage::Enregistrement, m_parent, login, idEmploye);
    if (fenetre.exec() != QDialog::Accepted || fenetre.empreinte().isEmpty())
        return;
    if (!Visage::enregistrer(idEmploye, fenetre.empreinte())) {
        EmployeInterface::afficherErreur(m_parent, "Visage", "Le visage n'a pas pu être enregistré dans Oracle.");
        return;
    }
    EmployeInterface::afficherSucces(m_parent, "Visage enregistré",
                                     remplacer ? "Votre nouveau visage remplace l'ancien.\n"
                                                 "Vous pouvez maintenant vous connecter avec le visage."
                                               : "Vous pouvez maintenant vous connecter avec le visage.");
}

// « Gérer les Face ID » : réservé à un administrateur (login + mot de passe saisis),
// ouvre la page qui liste tous les visages enregistrés et permet d'en supprimer un
void Login::gererVisages()
{
    const QString login = ui->usernameEdit->text().trimmed();
    const QString motDePasse = ui->passwordEdit->text();
    if (login.isEmpty() || motDePasse.isEmpty()) {
        afficherErreurLocale("Pour gérer les Face ID, saisissez d'abord le nom d'utilisateur "
                             "et le mot de passe d'un administrateur.");
        (login.isEmpty() ? ui->usernameEdit : ui->passwordEdit)->setFocus();
        return;
    }
    int idEmploye = 0;
    bool erreurBase = false;
    if (!verifierIdentifiants(login, motDePasse, &idEmploye, &erreurBase)) {
        if (!erreurBase) afficherErreurLocale("Nom d'utilisateur ou mot de passe incorrect.");
        return;
    }
    if (!Visage::estAdministrateur(idEmploye)) {
        afficherErreurLocale("Seul un administrateur peut gérer les Face ID.");
        return;
    }
    masquerErreurLocale();
    FenetreGestionVisages fenetre(m_parent);
    fenetre.exec();
}

void Login::on_passwordEye_clicked()
{
    const bool cache = ui->passwordEdit->echoMode() == QLineEdit::Password;
    ui->passwordEdit->setEchoMode(cache ? QLineEdit::Normal : QLineEdit::Password);
    m_oeil->setIcon(icone(cache ? "oeil-barre" : "oeil", GRIS_ICONE));
    m_oeil->setToolTip(cache ? "Masquer le mot de passe" : "Afficher le mot de passe");
}

// =============================================================================
//  MOT DE PASSE OUBLIÉ (carte liquide)
//  v46 : 3 étapes visibles en haut (Identité, Code et mot de passe, Terminé), jauge de solidité,
//  coche animée à la fin. Le code par e-mail reste (c'est ce qui prouve que c'est bien l'employé).
//  1) l'employé donne son login ou son CIN : un code à 6 chiffres part vers l'e-mail de sa fiche
//     (compte Gmail de Dar el San3aa, comme les e-mails des commandes) ;
//  2) il saisit le code + son nouveau mot de passe : la fiche EMPLOYE est mise à jour ;
//  3) « C'est fait » : coche animée, bouton « Se connecter ».
//  Le code reste en mémoire seulement : 10 minutes, 5 essais, nouvel envoi après 30 s.
// =============================================================================
namespace {
QLabel *etiquette(const QString &texte, QWidget *parent)
{
    auto *l = new QLabel(texte, parent);
    l->setObjectName("etiquetteConnexion");
    return l;
}

QLineEdit *champOubli(const QString &aide, const QString &nomIcone, QWidget *parent)
{
    auto *e = new QLineEdit(parent);
    e->setProperty("class", "champOubli");
    e->setPlaceholderText(aide);
    if (!nomIcone.isEmpty()) e->addAction(icone(nomIcone, GRIS_ICONE), QLineEdit::LeadingPosition);
    return e;
}

QPushButton *lienOubli(const QString &texte, QWidget *parent)
{
    auto *b = new QPushButton(texte, parent);
    b->setProperty("class", "lienOubli");
    b->setCursor(Qt::PointingHandCursor);
    b->setFlat(true);
    return b;
}

// ---- v46 : les étapes, la jauge et la coche du mot de passe oublié (reprises de la v45) ----
// Les 3 étapes en haut du formulaire : Identité, Code et mot de passe, Terminé.
// La ligne orange se remplit d'une étape à l'autre.
class EtapesOubli : public QWidget
{
public:
    explicit EtapesOubli(QWidget *parent) : QWidget(parent)
    {
        setFixedHeight(54);
        m_anim = new QVariantAnimation(this);
        m_anim->setDuration(520);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_avance = v.toDouble();
            update();
        });
    }
    void setEtape(int e, bool anime = true)
    {
        m_etape = e;
        m_anim->stop();
        if (!anime) { m_avance = e; update(); return; }
        m_anim->setStartValue(m_avance);
        m_anim->setEndValue(double(e));
        m_anim->start();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QStringList noms = {Langue::tr("Identité"), Langue::tr("Code et mot de passe"), Langue::tr("Terminé")};
        const double W = width(), r = 13, y = 15;
        auto xDe = [&](int i) { return r + 1 + i * (W - 2 * r - 2) / 2.0; };
        // ligne de fond puis ligne orange qui avance
        p.setPen(QPen(ModeSombre::bordure(QColor("#EAE2D5")), 3, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(xDe(0), y), QPointF(xDe(2), y));
        p.setPen(QPen(ORANGE, 3, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(xDe(0), y), QPointF(xDe(0) + (xDe(2) - xDe(0)) * m_avance / 2.0, y));
        for (int i = 0; i < 3; ++i) {
            const double x = xDe(i);
            const double atteint = borne(m_avance - i + 1);   // 0 -> 1 quand la ligne arrive
            const bool fait = m_avance >= i + 0.999 || (i < m_etape && m_avance > i);
            QColor fond = ModeSombre::fond(QColor("#FFFDF8")), bord = ModeSombre::bordure(QColor("#DCD2C1")),
                   texte = ModeSombre::texte(QColor("#8C918A"));
            if (i == m_etape) { fond = ORANGE; bord = ORANGE; texte = QColor("#FFFDF8"); }
            else if (fait) { fond = QColor("#13878A"); bord = QColor("#13878A"); texte = QColor("#FFFDF8"); }
            const double rr = r * (i == m_etape ? 1.0 + 0.12 * qSin(M_PI * atteint) : 1.0);
            p.setPen(QPen(bord, 1.6));
            p.setBrush(fond);
            p.drawEllipse(QPointF(x, y), rr, rr);
            if (fait && i != m_etape) {   // coche
                QPainterPath c;
                c.moveTo(x - 5, y + 0.5); c.lineTo(x - 1.5, y + 4); c.lineTo(x + 5.5, y - 4);
                p.setPen(QPen(texte, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.setBrush(Qt::NoBrush);
                p.drawPath(c);
            } else {
                p.setPen(texte);
                p.setFont(Design::police(Design::GRAS, 12));
                p.drawText(QRectF(x - r, y - r, 2 * r, 2 * r), Qt::AlignCenter, QString::number(i + 1));
            }
            p.setPen(ModeSombre::texte(i == m_etape ? QColor("#B9561A") : QColor("#4B6461")));
            p.setFont(Design::police(i == m_etape ? Design::GRAS : Design::TEXTE, 11.5));
            const Qt::Alignment al = i == 0 ? Qt::AlignLeft : (i == 2 ? Qt::AlignRight : Qt::AlignHCenter);
            QRectF zone(x - 90, y + r + 5, 180, 18);
            if (i == 0) zone.moveLeft(0);
            if (i == 2) zone.moveRight(W);
            p.drawText(zone, al | Qt::AlignVCenter, noms[i]);
        }
    }

private:
    int m_etape = 0;
    double m_avance = 0;
    QVariantAnimation *m_anim = nullptr;
};

// Jauge de solidité du nouveau mot de passe (4 traits qui se remplissent)
class JaugeForce : public QWidget
{
public:
    explicit JaugeForce(QWidget *parent) : QWidget(parent) { setFixedHeight(26); }
    void evaluer(const QString &mdp)
    {
        int n = 0;
        if (mdp.size() >= 6) ++n;
        if (mdp.size() >= 10) ++n;
        bool min = false, maj = false, chiffre = false, autre = false;
        for (const QChar c : mdp) {
            if (c.isLower()) min = true;
            else if (c.isUpper()) maj = true;
            else if (c.isDigit()) chiffre = true;
            else autre = true;
        }
        if (min && maj) ++n;
        if (chiffre || autre) ++n;
        if (mdp.size() < 6) n = qMin(n, 1);
        m_score = mdp.isEmpty() ? 0 : qMax(1, n);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        static const QColor couleurs[5] = {QColor("#EAE2D5"), QColor("#B4432F"), QColor("#E2712B"),
                                           QColor("#5AA29B"), QColor("#13878A")};
        const QStringList noms = {"", Langue::tr("Trop faible"), Langue::tr("Moyen"), Langue::tr("Bon"),
                                  Langue::tr("Excellent")};
        const double lt = 120;   // place du mot à droite
        const double w = (width() - lt - 3 * 6) / 4.0;
        for (int i = 0; i < 4; ++i) {
            p.setPen(Qt::NoPen);
            p.setBrush(i < m_score ? couleurs[m_score] : ModeSombre::bordure(couleurs[0]));
            p.drawRoundedRect(QRectF(i * (w + 6), 8, w, 5), 2.5, 2.5);
        }
        p.setPen(ModeSombre::texte(couleurs[m_score == 0 ? 0 : m_score].darker(m_score == 0 ? 160 : 110)));
        p.setFont(Design::police(Design::GRAS, 11.5));
        p.drawText(QRectF(width() - lt + 10, 0, lt - 10, height()), Qt::AlignRight | Qt::AlignVCenter,
                   m_score == 0 ? Langue::tr("6 caractères minimum") : noms[m_score]);
    }

private:
    int m_score = 0;
};

// Coche animée de la dernière étape : le cercle se trace, puis la coche (« checkmark draw »)
class CocheAnimee : public QWidget
{
public:
    explicit CocheAnimee(QWidget *parent) : QWidget(parent)
    {
        setFixedSize(92, 92);
        m_anim = new QVariantAnimation(this);
        m_anim->setStartValue(0.0);
        m_anim->setEndValue(1.0);
        m_anim->setDuration(950);
        QObject::connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_t = v.toDouble();
            update();
        });
    }
    void jouer() { m_t = 0; m_anim->stop(); m_anim->start(); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QPointF c(46, 46);
        const double cercle = sortieCubique(phase(m_t, 0.0, 0.55));
        const double coche = sortieCubique(phase(m_t, 0.45, 0.45));
        const double pop = phase(m_t, 0.45, 0.55);
        const double r = 34 * (1 + 0.07 * qSin(M_PI * pop));
        p.setPen(Qt::NoPen);
        p.setBrush(alpha(QColor("#C4ECE2"), cercle));
        p.drawEllipse(c, r, r);
        p.setPen(QPen(QColor("#13878A"), 3.2, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), 90 * 16, int(-360 * 16 * cercle));
        if (coche > 0) {
            QPainterPath chemin;
            chemin.moveTo(c + QPointF(-14, 1));
            chemin.lineTo(c + QPointF(-4, 11));
            chemin.lineTo(c + QPointF(16, -10));
            QPen pen(ORANGE, 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            const double longueur = 14.2 + 29.0;   // longueur du chemin (en unités du trait)
            pen.setDashPattern({longueur * coche / 5.0, 1000});
            p.setPen(pen);
            p.drawPath(chemin);
        }
    }

private:
    double m_t = 0;
    QVariantAnimation *m_anim = nullptr;
};

// r•••••@gmail.com : on montre assez pour reconnaître son adresse, pas plus
QString emailMasque(const QString &email)
{
    const int a = email.indexOf('@');
    if (a <= 1) return email;
    return email.left(1) + QString(qMin(a - 1, 6), QChar(0x2022)) + email.mid(a);
}
}   // namespace

static void hauteurEtapeCourante(QStackedLayout *pile);

void Login::construireOubli()
{
    m_formOubli = new QWidget(m_vitrine);
    m_formOubli->setObjectName("formConnexion");
    m_formOubli->setFixedWidth(440);
    auto *colonneOubli = new QVBoxLayout(m_formOubli);
    colonneOubli->setContentsMargins(0, 0, 0, 0);
    colonneOubli->setSpacing(22);
    auto *etapes = new EtapesOubli(m_formOubli);
    m_barreEtapes = etapes;
    colonneOubli->addWidget(etapes);
    auto *pile = new QWidget(m_formOubli);
    pile->setFixedWidth(440);   // les textes se coupent toujours à la même largeur (hauteur juste)
    colonneOubli->addWidget(pile);
    m_etapesOubli = new QStackedLayout(pile);

    // en-tête commun aux deux étapes : trait orange + surtitre, grand titre, explication
    auto entete = [this](QVBoxLayout *col, QWidget *parent, const QString &surtitre, const QString &titre,
                         const QString &explication) -> QLabel * {
        auto *ligne = new QHBoxLayout;
        ligne->setSpacing(12);
        auto *trait = new QFrame(parent);
        trait->setFixedSize(28, 2);
        trait->setStyleSheet("background:#E2712B; border:none;");
        auto *st = new QLabel(surtitre, parent);
        st->setObjectName("surtitreConnexion");
        ligne->addWidget(trait, 0, Qt::AlignVCenter);
        ligne->addWidget(st);
        ligne->addStretch();
        col->addLayout(ligne);
        col->addSpacing(16);
        auto *t = new QLabel(titre, parent);
        t->setObjectName("titreConnexion");
        t->setTextFormat(Qt::RichText);
        col->addWidget(t);
        col->addSpacing(12);
        auto *e = new QLabel(explication, parent);
        e->setObjectName("sousTitreConnexion");
        e->setWordWrap(true);
        col->addWidget(e);
        col->addSpacing(26);
        return e;
    };
    auto cadreErreur = [this](QVBoxLayout *col, QWidget *parent, int i) {
        m_oubliErreur[i] = new QFrame(parent);
        m_oubliErreur[i]->setObjectName("erreurConnexion");
        auto *h = new QHBoxLayout(m_oubliErreur[i]);
        h->setContentsMargins(14, 10, 14, 10);
        h->setSpacing(10);
        auto *ic = new QLabel(m_oubliErreur[i]);
        ic->setPixmap(icone("alerte", QColor("#B9561A")).pixmap(18, 18));
        m_oubliErreurTexte[i] = new QLabel(m_oubliErreur[i]);
        m_oubliErreurTexte[i]->setObjectName("erreurTexteConnexion");
        m_oubliErreurTexte[i]->setWordWrap(true);
        h->addWidget(ic, 0, Qt::AlignTop);
        h->addWidget(m_oubliErreurTexte[i], 1);
        m_oubliErreur[i]->hide();
        col->addWidget(m_oubliErreur[i]);
        col->addSpacing(14);
    };
    const QString titreItalique = "<span style=\"font-family:'DS Playfair Italic','Georgia'; color:#13878A;\">%1</span>";

    // ---------------- étape 1 : identifiant ----------------
    auto *etape1 = new QWidget(m_formOubli);
    auto *c1 = new QVBoxLayout(etape1);
    c1->setContentsMargins(0, 0, 0, 0);
    c1->setSpacing(0);
    entete(c1, etape1, "MOT DE PASSE OUBLIÉ", "Pas de<br>" + titreItalique.arg("panique") + ".",
           "Donnez votre identifiant et l'e-mail (ou le téléphone) de votre fiche employé : nous envoyons "
           "un code à 6 chiffres à votre adresse e-mail.");
    c1->addWidget(etiquette("Identifiant (login ou CIN)", etape1));
    c1->addSpacing(8);
    m_oubliIdent = champOubli("Votre login ou votre CIN", "utilisateur", etape1);
    c1->addWidget(m_oubliIdent);
    c1->addSpacing(16);
    c1->addWidget(etiquette("E-mail ou téléphone de votre fiche", etape1));
    c1->addSpacing(8);
    m_oubliContact = champOubli("Celui enregistré dans votre fiche", "enveloppe", etape1);
    c1->addWidget(m_oubliContact);
    c1->addSpacing(18);
    cadreErreur(c1, etape1, 0);
    m_btnEnvoyerCode = new QPushButton("Envoyer le code", etape1);
    m_btnEnvoyerCode->setProperty("class", "btnPrincipal");
    m_btnEnvoyerCode->setCursor(Qt::PointingHandCursor);
    m_btnEnvoyerCode->setIcon(icone("fleche", QColor("#FFFDF8")));
    m_btnEnvoyerCode->setIconSize(QSize(18, 18));
    m_btnEnvoyerCode->setLayoutDirection(Qt::RightToLeft);
    c1->addWidget(m_btnEnvoyerCode);
    c1->addSpacing(14);
    auto *retour1 = lienOubli("←  Retour à la connexion", etape1);
    c1->addWidget(retour1, 0, Qt::AlignHCenter);
    c1->addStretch();
    etape1->setMinimumWidth(440);
    m_etapesOubli->addWidget(etape1);

    // ---------------- étape 2 : code + nouveau mot de passe ----------------
    auto *etape2 = new QWidget(m_formOubli);
    auto *c2 = new QVBoxLayout(etape2);
    c2->setContentsMargins(0, 0, 0, 0);
    c2->setSpacing(0);
    m_oubliInfo = entete(c2, etape2, "VÉRIFICATION", "Regardez<br>vos " + titreItalique.arg("e-mails") + ".", QString());
    c2->addWidget(etiquette("Code reçu", etape2));
    c2->addSpacing(8);
    m_oubliCode = champOubli("_ _ _ _ _ _", QString(), etape2);
    m_oubliCode->setObjectName("champCode");
    m_oubliCode->setMaxLength(6);
    m_oubliCode->setAlignment(Qt::AlignCenter);
    m_oubliCode->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,6}"), m_oubliCode));
    c2->addWidget(m_oubliCode);
    c2->addSpacing(16);
    c2->addWidget(etiquette("Nouveau mot de passe", etape2));
    c2->addSpacing(8);
    m_oubliMdp = champOubli("6 caractères minimum", "cadenas", etape2);
    m_oubliMdp->setEchoMode(QLineEdit::Password);
    {   // œil : voir ce qu'on tape (les deux champs)
        QAction *oeil = m_oubliMdp->addAction(icone("oeil", GRIS_ICONE), QLineEdit::TrailingPosition);
        connect(oeil, &QAction::triggered, this, [this, oeil] {
            const bool cache = m_oubliMdp->echoMode() == QLineEdit::Password;
            m_oubliMdp->setEchoMode(cache ? QLineEdit::Normal : QLineEdit::Password);
            m_oubliConfirm->setEchoMode(m_oubliMdp->echoMode());
            oeil->setIcon(icone(cache ? "oeil-barre" : "oeil", GRIS_ICONE));
        });
    }
    c2->addWidget(m_oubliMdp);
    auto *jauge = new JaugeForce(etape2);
    c2->addWidget(jauge);
    connect(m_oubliMdp, &QLineEdit::textChanged, jauge, [jauge](const QString &t) { jauge->evaluer(t); });
    c2->addSpacing(6);
    m_oubliConfirm = champOubli("Retapez le nouveau mot de passe", "cadenas", etape2);
    m_oubliConfirm->setEchoMode(QLineEdit::Password);
    c2->addWidget(m_oubliConfirm);
    c2->addSpacing(18);
    cadreErreur(c2, etape2, 1);
    auto *btnValider = new QPushButton("Changer le mot de passe", etape2);
    btnValider->setProperty("class", "btnPrincipal");
    btnValider->setCursor(Qt::PointingHandCursor);
    btnValider->setIcon(icone("fleche", QColor("#FFFDF8")));
    btnValider->setIconSize(QSize(18, 18));
    btnValider->setLayoutDirection(Qt::RightToLeft);
    c2->addWidget(btnValider);
    c2->addSpacing(14);
    auto *liens = new QHBoxLayout;
    liens->setSpacing(6);
    m_btnRenvoyer = lienOubli("Renvoyer le code", etape2);
    auto *point = new QLabel("·", etape2);
    point->setStyleSheet("color:#5AA29B;background:transparent;");
    auto *retour2 = lienOubli("Retour à la connexion", etape2);
    liens->addStretch();
    liens->addWidget(m_btnRenvoyer);
    liens->addWidget(point);
    liens->addWidget(retour2);
    liens->addStretch();
    c2->addLayout(liens);
    c2->addStretch();
    etape2->setMinimumWidth(440);
    m_etapesOubli->addWidget(etape2);

    // ---------------- étape 3 : c'est fait ----------------
    auto *etape3 = new QWidget(m_formOubli);
    auto *c3 = new QVBoxLayout(etape3);
    c3->setContentsMargins(0, 10, 0, 0);
    c3->setSpacing(0);
    auto *coche = new CocheAnimee(etape3);
    m_coche = coche;
    c3->addWidget(coche, 0, Qt::AlignHCenter);
    c3->addSpacing(18);
    auto *tFin = new QLabel("C'est " + titreItalique.arg("fait") + ".", etape3);
    tFin->setObjectName("titreConnexion");
    tFin->setTextFormat(Qt::RichText);
    tFin->setAlignment(Qt::AlignHCenter);
    c3->addWidget(tFin);
    c3->addSpacing(12);
    m_oubliFin = new QLabel(etape3);
    m_oubliFin->setObjectName("sousTitreConnexion");
    m_oubliFin->setWordWrap(true);
    m_oubliFin->setTextFormat(Qt::RichText);
    m_oubliFin->setAlignment(Qt::AlignHCenter);
    c3->addWidget(m_oubliFin);
    c3->addSpacing(26);
    auto *btnConnexion = new QPushButton("Se connecter", etape3);
    btnConnexion->setProperty("class", "btnPrincipal");
    btnConnexion->setCursor(Qt::PointingHandCursor);
    btnConnexion->setIcon(icone("fleche", QColor("#FFFDF8")));
    btnConnexion->setIconSize(QSize(18, 18));
    btnConnexion->setLayoutDirection(Qt::RightToLeft);
    c3->addWidget(btnConnexion);
    c3->addStretch();
    etape3->setMinimumWidth(440);
    m_etapesOubli->addWidget(etape3);
    connect(btnConnexion, &QPushButton::clicked, this, [this] { basculer(false); });

    hauteurEtapeCourante(m_etapesOubli);
    m_formOubli->hide();

    connect(m_btnEnvoyerCode, &QPushButton::clicked, this, &Login::envoyerCodeOubli);
    connect(m_oubliIdent, &QLineEdit::returnPressed, this, [this] { m_oubliContact->setFocus(); });
    connect(m_oubliContact, &QLineEdit::returnPressed, this, &Login::envoyerCodeOubli);
    connect(m_btnRenvoyer, &QPushButton::clicked, this, &Login::envoyerCodeOubli);
    connect(btnValider, &QPushButton::clicked, this, &Login::validerCodeOubli);
    connect(m_oubliConfirm, &QLineEdit::returnPressed, this, &Login::validerCodeOubli);
    connect(retour1, &QPushButton::clicked, this, [this] { basculer(false); });
    connect(retour2, &QPushButton::clicked, this, [this] { basculer(false); });
    for (QLineEdit *e : {m_oubliIdent, m_oubliContact, m_oubliCode, m_oubliMdp, m_oubliConfirm})
        connect(e, &QLineEdit::textEdited, this, [this] {
            for (QFrame *f : m_oubliErreur) if (f) f->hide();
            hauteurEtapeCourante(m_etapesOubli);
    m_formOubli->adjustSize();
        });
}

// Le panneau liquide coule d'un côté à l'autre ; les formulaires s'effacent puis réapparaissent
void Login::basculer(bool versOubli)
{
    if (versOubli == m_modeOubli) return;
    if (m_animBascule && m_animBascule->state() == QAbstractAnimation::Running) return;
    if (m_animEntree) m_animEntree->stop();
    m_modeOubli = versOubli;
    masquerErreurLocale();
    for (QFrame *f : m_oubliErreur) if (f) f->hide();

    QWidget *avant = versOubli ? m_formulaire : m_formOubli;
    QWidget *apres = versOubli ? m_formOubli : m_formulaire;
    if (versOubli) {
        m_etapesOubli->setCurrentIndex(0);
        static_cast<EtapesOubli *>(m_barreEtapes)->setEtape(0, false);
        hauteurEtapeCourante(m_etapesOubli);
        m_oubliIdent->setText(ui->usernameEdit->text().trimmed());
        m_oubliContact->clear();
    }
    apres->adjustSize();
    const QRect zone = static_cast<CarteLiquide *>(m_vitrine)->zoneFormulaire(versOubli);
    const QPoint repos(zone.center().x() - apres->width() / 2, zone.center().y() - apres->height() / 2 - 6);
    (versOubli ? m_posOubli : m_posFormulaire) = repos;
    const QPoint departAvant = avant->pos();

    auto *effetAvant = new QGraphicsOpacityEffect(avant);
    avant->setGraphicsEffect(effetAvant);
    auto *effetApres = new QGraphicsOpacityEffect(apres);
    effetApres->setOpacity(0);
    apres->setGraphicsEffect(effetApres);
    apres->move(repos + QPoint(0, 24));
    apres->show();
    apres->raise();

    if (!m_animBascule) {
        m_animBascule = new QVariantAnimation(this);
        m_animBascule->setDuration(1350);
        m_animBascule->setStartValue(0.0);
        m_animBascule->setEndValue(1.0);
    }
    m_animBascule->disconnect(this);
    auto *carte = static_cast<CarteLiquide *>(m_vitrine);
    const int sens = versOubli ? 1 : -1;
    connect(m_animBascule, &QVariantAnimation::valueChanged, this,
            [=](const QVariant &v) {
                const double x = v.toDouble();
                // 0 -> 0.18 : le formulaire part en glissant vers le panneau qui arrive
                const double sortie = borne(x / 0.18);
                effetAvant->setOpacity(1 - sortie);
                avant->move(departAvant + QPoint(qRound(-sens * 30 * sortieCubique(sortie)), 0));
                // 0.08 -> 0.86 : le panneau coule
                const double coulee = borne((x - 0.08) / 0.78);
                carte->setPosition(versOubli ? coulee : 1 - coulee, sens);
                // 0.78 -> 1 : le nouveau formulaire monte et apparaît
                const double entree = sortieCubique(borne((x - 0.78) / 0.22));
                effetApres->setOpacity(entree);
                apres->move(repos + QPoint(0, qRound((1 - entree) * 24)));
            });
    connect(m_animBascule, &QVariantAnimation::finished, this, [=] {
        avant->hide();
        avant->setGraphicsEffect(nullptr);
        avant->move(departAvant);
        apres->setGraphicsEffect(nullptr);   // texte net une fois arrivé
        apres->move(repos);
        carte->setPosition(versOubli ? 1 : 0, sens);
        QLineEdit *focus = versOubli ? m_oubliIdent
                                     : (ui->usernameEdit->text().isEmpty() ? ui->usernameEdit : ui->passwordEdit);
        focus->setFocus();
    });
    m_animBascule->start();
}

// Seule l'étape affichée compte pour la hauteur du formulaire (il reste centré, quelle que soit l'étape)
static void hauteurEtapeCourante(QStackedLayout *pile)
{
    for (int i = 0; i < pile->count(); ++i)
        pile->widget(i)->setSizePolicy(i == pile->currentIndex() ? QSizePolicy::Preferred : QSizePolicy::Ignored,
                                       i == pile->currentIndex() ? QSizePolicy::Preferred : QSizePolicy::Ignored);
    // QStackedLayout prend la plus grande hauteur de TOUTES les étapes (textes coupés) : on fixe celle de l'étape affichée
    if (QWidget *c = pile->currentWidget()) {
        const int l = pile->parentWidget() ? pile->parentWidget()->width() : c->width();
        pile->parentWidget()->setFixedHeight(c->hasHeightForWidth() ? c->heightForWidth(l) : c->sizeHint().height());
    }
}

// Passage d'une étape à l'autre : la barre d'étapes avance, la nouvelle étape glisse depuis la droite
void Login::allerEtapeOubli(int etape)
{
    m_etapesOubli->setCurrentIndex(etape);
    hauteurEtapeCourante(m_etapesOubli);
    static_cast<EtapesOubli *>(m_barreEtapes)->setEtape(etape);
    for (QFrame *f : m_oubliErreur) if (f) f->hide();
    hauteurEtapeCourante(m_etapesOubli);
    m_formOubli->adjustSize();
    const QRect zone = static_cast<CarteLiquide *>(m_vitrine)->zoneFormulaire(true);
    m_posOubli = QPoint(zone.center().x() - m_formOubli->width() / 2, zone.center().y() - m_formOubli->height() / 2 - 6);
    m_formOubli->move(m_posOubli);
    QWidget *w = m_etapesOubli->currentWidget();
    auto *effet = new QGraphicsOpacityEffect(w);
    effet->setOpacity(0);
    w->setGraphicsEffect(effet);
    auto *anim = new QVariantAnimation(w);
    anim->setDuration(340);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    const QPoint repos = w->pos();
    connect(anim, &QVariantAnimation::valueChanged, w, [w, effet, repos](const QVariant &v) {
        const double t = v.toDouble();
        effet->setOpacity(t);
        w->move(repos + QPoint(qRound((1 - t) * 28), 0));
    });
    connect(anim, &QVariantAnimation::finished, w, [w, repos] {
        w->move(repos);
        w->setGraphicsEffect(nullptr);   // texte net une fois arrivé
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
    if (etape == 2) static_cast<CocheAnimee *>(m_coche)->jouer();
    else if (etape == 1) m_oubliCode->setFocus();
}

void Login::on_forgotButton_clicked()
{
    basculer(true);
}

void Login::erreurOubli(const QString &message)
{
    const int i = qMin(1, m_etapesOubli->currentIndex());
    m_oubliErreurTexte[i]->setText(message);
    m_oubliErreur[i]->show();
    hauteurEtapeCourante(m_etapesOubli);
    m_formOubli->adjustSize();
    secouerWidget(m_formOubli, m_posOubli);
}

void Login::secouerWidget(QWidget *w, QPoint repos)
{
    if (!m_animSecousseOubli) {
        m_animSecousseOubli = new QVariantAnimation(this);
        m_animSecousseOubli->setDuration(420);
        m_animSecousseOubli->setStartValue(0.0);
        m_animSecousseOubli->setEndValue(1.0);
    }
    m_animSecousseOubli->stop();
    m_animSecousseOubli->disconnect(this);
    connect(m_animSecousseOubli, &QVariantAnimation::valueChanged, this, [w, repos](const QVariant &v) {
        const double x = v.toDouble();
        w->move(repos + QPoint(qRound(qSin(x * M_PI * 6) * 10 * (1 - x)), 0));
    });
    connect(m_animSecousseOubli, &QVariantAnimation::finished, this, [w, repos] { w->move(repos); });
    m_animSecousseOubli->start();
}

// Étape 1 : on retrouve l'employé, on tire un code au hasard et on l'envoie par e-mail
void Login::envoyerCodeOubli()
{
    const bool renvoi = m_etapesOubli->currentIndex() == 1;
    const QString identifiant = renvoi ? m_codeLogin : m_oubliIdent->text().trimmed();
    const QString contact = m_oubliContact->text().trimmed();
    if (identifiant.isEmpty()) {
        erreurOubli("Saisissez votre login ou votre CIN.");
        m_oubliIdent->setFocus();
        return;
    }
    if (!renvoi && contact.isEmpty()) {
        erreurOubli("Saisissez l'e-mail ou le téléphone enregistré dans votre fiche employé.");
        m_oubliContact->setFocus();
        return;
    }
    if (m_codeEnvoye.isValid() && m_codeEnvoye.secsTo(QDateTime::currentDateTime()) < 30
        && identifiant.compare(m_codeLogin, Qt::CaseInsensitive) == 0) {
        erreurOubli(QString("Un code vient d'être envoyé. Patientez encore %1 s avant d'en demander un autre.")
                        .arg(30 - m_codeEnvoye.secsTo(QDateTime::currentDateTime())));
        return;
    }
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) {
        erreurOubli("La base Oracle n'est pas disponible pour le moment.");
        return;
    }
    QSqlQuery q(db);
    q.prepare("SELECT ID_EMPLOYE, PRENOM, LOGIN, EMAIL, TELEPHONE FROM EMPLOYE "
              "WHERE UPPER(LOGIN) = UPPER(:ident) OR CIN = :ident");
    q.bindValue(":ident", identifiant);
    if (!q.exec()) {
        erreurOubli("Vérification impossible dans la base Oracle.");
        return;
    }
    if (!q.next()) {
        erreurOubli("L'identifiant et l'e-mail (ou le téléphone) ne correspondent pas à la même fiche employé.");
        return;
    }
    const int id = q.value(0).toInt();
    const QString prenom = q.value(1).toString();
    const QString login = q.value(2).toString();
    const QString email = q.value(3).toString().trimmed();
    if (!renvoi) {
        // l'e-mail ou le téléphone donné doit être celui de la fiche (même message dans les deux cas d'erreur)
        QString chiffres = contact;
        chiffres.remove(QRegularExpression("[^0-9]"));
        QString telFiche = q.value(4).toString();
        telFiche.remove(QRegularExpression("[^0-9]"));
        const bool okMail = contact.contains('@') && contact.compare(email, Qt::CaseInsensitive) == 0;
        const bool okTel = !contact.contains('@') && chiffres.size() >= 8 && !telFiche.isEmpty()
                           && telFiche.right(8) == chiffres.right(8);
        if (!okMail && !okTel) {
            erreurOubli("L'identifiant et l'e-mail (ou le téléphone) ne correspondent pas à la même fiche employé.");
            return;
        }
    }
    if (email.isEmpty()) {
        erreurOubli("Aucune adresse e-mail n'est enregistrée dans votre fiche : demandez à un administrateur "
                    "de changer votre mot de passe.");
        return;
    }

    const QString code = QString::number(QRandomGenerator::system()->bounded(100000, 1000000));
    const QString html = QString(
        "<div style=\"font-family:'Segoe UI',Arial,sans-serif;color:#16363A;max-width:520px\">"
        "<div style=\"background:#13878A;color:white;padding:16px 20px;border-radius:12px 12px 0 0\">"
        "<b style=\"font-size:20px\">Dar el San3aa</b><br>Réinitialisation du mot de passe</div>"
        "<div style=\"border:1px solid #EAE2D5;border-top:none;padding:20px;border-radius:0 0 12px 12px;background:#FFFDF8\">"
        "<p>Bonjour <b>%1</b>,</p>"
        "<p>Voici votre code pour choisir un nouveau mot de passe (compte <b>%2</b>) :</p>"
        "<p style=\"font-size:34px;letter-spacing:10px;font-weight:bold;color:#13878A;text-align:center;"
        "background:#E4EFEA;border-radius:12px;padding:14px 0;margin:18px 0\">%3</p>"
        "<p style=\"color:#4B6461\">Il est valable 10 minutes. Si vous n'avez rien demandé, ignorez ce message : "
        "votre mot de passe ne change pas.</p>"
        "<p style=\"border-top:2px solid #E2712B;padding-top:10px;color:#4B6461;font-size:12px\">"
        "Dar el San3aa · atelier de confection</p></div></div>")
        .arg(prenom.toHtmlEscaped(), login.toHtmlEscaped(), code);

    m_btnEnvoyerCode->setEnabled(false);
    m_btnEnvoyerCode->setText("Envoi en cours…");
    m_btnRenvoyer->setEnabled(false);
    MailLivraison::envoyerMessage(this, email, "Dar el San3aa : votre code " + code, html, QString(), QString(), {},
        [this, id, login, email, code, renvoi](bool ok, const QString &erreur) {
            m_btnEnvoyerCode->setEnabled(true);
            m_btnEnvoyerCode->setText("Envoyer le code");
            m_btnRenvoyer->setEnabled(true);
            if (!ok) {
                erreurOubli("L'e-mail n'a pas pu être envoyé : " + erreur.left(160));
                return;
            }
            m_code = code;
            m_codeLogin = login;
            m_codeEmail = email;
            m_codeIdEmploye = id;
            m_codeEssais = 0;
            m_codeEnvoye = QDateTime::currentDateTime();
            m_codeExpire = m_codeEnvoye.addSecs(600);
            m_oubliInfo->setText(QString("Un code à 6 chiffres vient d'être envoyé à <b>%1</b>. "
                                         "Il est valable 10 minutes.").arg(emailMasque(email).toHtmlEscaped()));
            m_oubliInfo->setTextFormat(Qt::RichText);
            for (QFrame *f : m_oubliErreur) f->hide();
            if (!renvoi) {
                m_oubliCode->clear();
                m_oubliMdp->clear();
                m_oubliConfirm->clear();
                allerEtapeOubli(1);
            }
            hauteurEtapeCourante(m_etapesOubli);
    m_formOubli->adjustSize();
            const QRect zone = static_cast<CarteLiquide *>(m_vitrine)->zoneFormulaire(true);
            m_posOubli = QPoint(zone.center().x() - m_formOubli->width() / 2,
                                zone.center().y() - m_formOubli->height() / 2 - 6);
            m_formOubli->move(m_posOubli);
            m_oubliCode->setFocus();
        });
}

// Étape 2 : code juste et pas expiré -> nouveau mot de passe dans la fiche EMPLOYE
void Login::validerCodeOubli()
{
    const QString code = m_oubliCode->text().trimmed();
    const QString mdp = m_oubliMdp->text(), confirm = m_oubliConfirm->text();
    if (m_code.isEmpty() || QDateTime::currentDateTime() > m_codeExpire) {
        erreurOubli("Ce code a expiré. Cliquez sur « Renvoyer le code » pour en recevoir un nouveau.");
        m_code.clear();
        return;
    }
    if (code.size() != 6) {
        erreurOubli("Saisissez les 6 chiffres du code reçu par e-mail.");
        m_oubliCode->setFocus();
        return;
    }
    if (code != m_code) {
        if (++m_codeEssais >= 5) {
            m_code.clear();
            erreurOubli("Trop d'essais : ce code n'est plus valable. Demandez-en un nouveau.");
        } else {
            erreurOubli(QString("Code incorrect. Encore %1 essai(s).").arg(5 - m_codeEssais));
        }
        m_oubliCode->selectAll();
        m_oubliCode->setFocus();
        return;
    }
    if (mdp.size() < 6) {
        erreurOubli("Le nouveau mot de passe doit comporter au moins 6 caractères.");
        m_oubliMdp->setFocus();
        return;
    }
    if (mdp != confirm) {
        erreurOubli("Les deux mots de passe ne sont pas identiques.");
        m_oubliConfirm->setFocus();
        return;
    }
    QSqlDatabase db = QSqlDatabase::database();
    QSqlQuery maj(db);
    maj.prepare("UPDATE EMPLOYE SET MOT_DE_PASSE = :mdp WHERE ID_EMPLOYE = :id");
    maj.bindValue(":mdp", Employe::hacherMotDePasse(mdp));
    maj.bindValue(":id", m_codeIdEmploye);
    if (!maj.exec()) {
        erreurOubli("La mise à jour a échoué dans Oracle.");
        return;
    }
    db.commit();
    m_code.clear();
    m_oubliCode->clear();
    m_oubliMdp->clear();
    m_oubliConfirm->clear();
    ui->usernameEdit->setText(m_codeLogin);
    ui->passwordEdit->clear();
    // étape 3 : la coche se dessine ; « Se connecter » ramène à la connexion, identifiant déjà rempli
    m_oubliFin->setText(QString("Votre mot de passe est changé. Connectez-vous avec l'identifiant "
                                "<b style=\"color:#13878A;\">%1</b>.").arg(m_codeLogin.toHtmlEscaped()));
    allerEtapeOubli(2);
}

// Plein écran : la carte liquide est centrée ; le formulaire est au milieu de la partie crème
void Login::placerElements(int L, int H)
{
    m_vitrine->setGeometry(0, 0, L, H);   // plein écran, comme l'ancienne page de connexion
    m_vitrine->lower();
    auto *carte = static_cast<CarteLiquide *>(m_vitrine);
    m_formulaire->adjustSize();
    const QRect zone = carte->zoneFormulaire(false);
    m_posFormulaire = QPoint(zone.center().x() - m_formulaire->width() / 2,
                             zone.center().y() - m_formulaire->height() / 2 - 6);
    if (m_formOubli) {
        hauteurEtapeCourante(m_etapesOubli);
    m_formOubli->adjustSize();
        const QRect z2 = carte->zoneFormulaire(true);
        m_posOubli = QPoint(z2.center().x() - m_formOubli->width() / 2, z2.center().y() - m_formOubli->height() / 2 - 6);
        if (!(m_animBascule && m_animBascule->state() == QAbstractAnimation::Running)) m_formOubli->move(m_posOubli);
    }
    const bool anime = (m_animEntree && m_animEntree->state() == QAbstractAnimation::Running)
                       || (m_animSecousse && m_animSecousse->state() == QAbstractAnimation::Running)
                       || (m_animBascule && m_animBascule->state() == QAbstractAnimation::Running);
    if (!anime) m_formulaire->move(m_posFormulaire);
}
