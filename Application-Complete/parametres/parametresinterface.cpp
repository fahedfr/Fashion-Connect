// =============================================================================
//  MODULE PARAMÈTRES - partie GRAPHIQUE : fenêtre « Mon profil » (v46, refaite)
//
//  À gauche : la personne (photo, nom, poste) et trois rubriques ; la pastille pétrole glisse
//  de l'une à l'autre. À droite, la rubrique choisie monte en apparaissant :
//    - Mon compte   : trois chiffres (ancienneté, heures de la semaine, prochain service)
//                     puis les informations en liste, comme une fiche ;
//    - Préférences  : langue, sons, mode sombre (interrupteurs animés) ;
//    - Affichage    : taille de toute l'application (curseur 75 % - 130 %), pour cet ordinateur.
// =============================================================================
#include "parametresinterface.h"
#ifdef AVEC_EMPLOYE
#include "employeinterface.h"
#include "langue.h"
#include <QApplication>
#include <cmath>
#include "design.h"
#include "employe.h"
#endif
#include "animations.h"   // PastilleOnglet (rubriques), EntreePage (rubrique qui monte)

#include <QAbstractButton>
#include <QFileDialog>
#include <QDateTime>
#include <QDir>
#include <QSqlDatabase>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QtMath>

#include <functional>

namespace {

const char *STYLE_PROFIL = R"(
QFrame#pageProfil { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:20px; font-family:'DS Manrope'; }
QFrame#railProfil { background:#13878A; border:none;
    border-top-left-radius:19px; border-bottom-left-radius:19px; }
QLabel#nomProfil { color:#FFFDF8; font-family:'DS Playfair'; font-size:20px; font-weight:bold; background:transparent; }
QLabel#posteProfil { color:#C4ECE2; font-size:12px; background:transparent; }
QLabel#enLigne { color:#FFFDF8; background:#E2712B; border-radius:10px; padding:2px 10px; font-size:11px; font-weight:bold; }
QPushButton#rubrique { color:rgba(255,253,248,0.86); background:transparent; border:1px solid transparent; border-radius:10px;
    text-align:left; padding:0 14px 0 20px; font-size:13px; font-weight:bold; min-height:42px; max-height:42px; }
QPushButton#rubrique:hover:!checked { background:rgba(255,255,255,0.12); color:#FFFDF8; }
QPushButton#rubrique:checked { color:#0F6F74; }
QPushButton#lienPhoto { color:#FFFDF8; background:transparent; border:1px solid rgba(255,253,248,0.45);
    border-radius:10px; padding:6px 14px; font-size:12px; font-weight:bold; }
QPushButton#lienPhoto:hover { background:rgba(255,255,255,0.12); }
QFrame#chiffreMenthe { background:#C4ECE2; border:none; border-radius:14px; }
QFrame#chiffreOrange { background:#FBEADB; border:none; border-radius:14px; }
QFrame#chiffrePetrole { background:#13878A; border:none; border-radius:14px; }
QFrame#chiffrePetrole QLabel#chiffreValeur { color:#FFFDF8; }
QFrame#chiffrePetrole QLabel#chiffreCle { color:#C4ECE2; }
QFrame#chiffreOrange QLabel#chiffreValeur { color:#B9561A; }
QFrame#chiffreMenthe QLabel#chiffreValeur { color:#0F6F74; }
QFrame#chiffreMenthe QLabel#chiffreCle, QFrame#chiffreOrange QLabel#chiffreCle { color:#4B6461; }
QToolButton#fermerProfil { color:#4B6461; background:transparent; border:none; border-radius:17px; font-size:16px; }
QToolButton#fermerProfil:hover { background:#F3EDE3; color:#13878A; }
QLabel#titreRubrique { color:#16363A; font-family:'DS Playfair'; font-size:24px; font-weight:bold; background:transparent; }
QLabel#sousTitreRubrique { color:#8C918A; font-size:12px; background:transparent; }
QFrame#carteProfil { background:white; border:1px solid #EAE2D5; border-radius:14px; }
QFrame#chiffreProfil { background:white; border:1px solid #EAE2D5; border-radius:14px; }
QLabel#chiffreValeur { color:#13878A; font-size:16px; font-weight:bold; background:transparent; }
QLabel#chiffreCle { color:#8C918A; font-size:11px; background:transparent; }
QLabel#cleInfo { color:#8C918A; font-size:12px; background:transparent; }
QLabel#valeurInfo { color:#16363A; font-size:13px; font-weight:bold; background:transparent; }
QFrame#separateur { background:#F3EDE3; border:none; min-height:1px; max-height:1px; }
QLabel#titreChoix { color:#16363A; font-size:14px; font-weight:bold; background:transparent; }
QLabel#aideChoix { color:#8C918A; font-size:11px; background:transparent; }
QLabel#iconeChoix { background:#F3EDE3; border-radius:18px; }
QFrame#segments { background:#F3EDE3; border:none; border-radius:12px; }
QFrame#segments QPushButton { color:#4B6461; background:transparent; border:1px solid transparent; border-radius:10px;
    font-size:12px; font-weight:bold; padding:0 14px; min-height:30px; max-height:30px; }
QFrame#segments QPushButton:hover:!checked { color:#13878A; }
QFrame#segments QPushButton:checked { color:#FFFDF8; }
QLabel#noteProfil { color:#8C918A; font-size:11px; background:transparent; }
QLabel#messageProfil { color:#0F6F74; background:#E4EFEA; border:1px solid #9FD0C4; border-radius:12px;
    padding:6px 14px; font-size:12px; font-weight:bold; }
QLabel#apercuTitre { color:#13878A; font-family:'DS Playfair'; font-weight:bold; background:transparent; }
QLabel#apercuTexte { color:#4B6461; background:transparent; }
QPushButton#boutonProfil { color:#13878A; background:white; border:1px solid #DCD2C1; border-radius:12px;
    font-size:13px; font-weight:bold; min-height:40px; padding:0 18px; }
QPushButton#boutonProfil:hover { background:#F3EDE3; }
QPushButton#boutonProfil:disabled { color:#B9B3A8; }
QPushButton#principalProfil { color:white; border:none; border-radius:12px; font-size:13px; font-weight:bold;
    min-height:40px; padding:0 22px; background:#13878A; }
QPushButton#principalProfil:hover { background:#0F6F74; }
QPushButton#principalProfil:disabled { background:#C4DCD8; }
)";

// Petites icônes dessinées (globe, haut-parleur, lune)
QPixmap iconeChoix(const QString &nom, const QColor &c, int t = 20)
{
    QPixmap px(t * 2, t * 2);
    px.fill(Qt::transparent);
    px.setDevicePixelRatio(2.0);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    QPen pen(c, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    const QRectF z(2, 2, t - 4, t - 4);
    if (nom == "globe") {
        p.drawEllipse(z);
        p.drawEllipse(QRectF(z.center().x() - z.width() * 0.22, z.top(), z.width() * 0.44, z.height()));
        p.drawLine(QPointF(z.left(), z.center().y()), QPointF(z.right(), z.center().y()));
        p.drawLine(QPointF(z.left() + 2, z.top() + z.height() * 0.28), QPointF(z.right() - 2, z.top() + z.height() * 0.28));
        p.drawLine(QPointF(z.left() + 2, z.top() + z.height() * 0.72), QPointF(z.right() - 2, z.top() + z.height() * 0.72));
    } else if (nom == "son") {
        QPainterPath hp;
        hp.moveTo(z.left(), z.top() + z.height() * 0.36);
        hp.lineTo(z.left() + z.width() * 0.26, z.top() + z.height() * 0.36);
        hp.lineTo(z.left() + z.width() * 0.52, z.top() + z.height() * 0.12);
        hp.lineTo(z.left() + z.width() * 0.52, z.top() + z.height() * 0.88);
        hp.lineTo(z.left() + z.width() * 0.26, z.top() + z.height() * 0.64);
        hp.lineTo(z.left(), z.top() + z.height() * 0.64);
        hp.closeSubpath();
        p.drawPath(hp);
        p.drawArc(QRectF(z.left() + z.width() * 0.42, z.top() + z.height() * 0.28, z.width() * 0.32, z.height() * 0.44), -50 * 16, 100 * 16);
        p.drawArc(QRectF(z.left() + z.width() * 0.40, z.top() + z.height() * 0.10, z.width() * 0.56, z.height() * 0.80), -50 * 16, 100 * 16);
    } else if (nom == "lune") {
        QPainterPath lune;
        lune.addEllipse(z);
        QPainterPath creux;
        creux.addEllipse(z.translated(z.width() * 0.38, -z.height() * 0.22));
        p.setBrush(Design::alpha(c, 0.18));
        p.drawPath(lune.subtracted(creux));
    }
    p.end();
    return px;
}

// Avatar dessiné quand il n'y a pas de fiche employé : initiales sur un dégradé
QPixmap avatarInitiales(const QString &nom, int d)
{
    QPixmap px(d * 2, d * 2);
    px.fill(Qt::transparent);
    px.setDevicePixelRatio(2.0);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(0, 0, d, d);
    g.setColorAt(0, QColor("#E2712B"));
    g.setColorAt(1, QColor("#E2712B"));
    p.setPen(QPen(Qt::white, qMax(2.0, d / 30.0)));
    p.setBrush(g);
    const qreal m = qMax(2.0, d / 30.0);
    p.drawEllipse(QRectF(m, m, d - 2 * m, d - 2 * m));
    QString ini;
    for (const QString &mot : nom.split(' ', Qt::SkipEmptyParts))
        if (ini.size() < 2) ini += mot.left(1).toUpper();
    if (ini.isEmpty()) ini = "?";
    QFont f("Segoe UI");
    f.setBold(true);
    f.setPixelSize(qRound(d * 0.38));
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRectF(0, 0, d, d), Qt::AlignCenter, ini);
    p.end();
    return px;
}

QString anciennete(const QDate &embauche)
{
    if (!embauche.isValid()) return QStringLiteral("—");
    const QDate auj = QDate::currentDate();
    int mois = (auj.year() - embauche.year()) * 12 + auj.month() - embauche.month();
    if (auj.day() < embauche.day()) --mois;
    if (mois < 1) return QStringLiteral("moins d'un mois");
    const int ans = mois / 12;
    mois %= 12;
    QStringList p;
    if (ans) p << QString("%1 an%2").arg(ans).arg(ans > 1 ? "s" : "");
    if (mois) p << QString("%1 mois").arg(mois);
    return p.join(" et ");
}


// -----------------------------------------------------------------------------
//  Interrupteur (comme sur un téléphone) : la pastille glisse, le fond passe au pétrole
// -----------------------------------------------------------------------------
class Interrupteur : public QAbstractButton
{
public:
    explicit Interrupteur(bool actif, QWidget *parent = nullptr) : QAbstractButton(parent)
    {
        setCheckable(true);
        setChecked(actif);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(48, 28);
        m_t = actif ? 1 : 0;
        m_anim = new QVariantAnimation(this);
        m_anim->setDuration(240);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_t = v.toDouble(); update(); });
        connect(this, &QAbstractButton::toggled, this, [this](bool on) {
            m_anim->stop();                    // repart de là où il est : un double clic ne saute pas
            m_anim->setStartValue(m_t);
            m_anim->setEndValue(on ? 1.0 : 0.0);
            m_anim->start();
        });
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        const QColor off = ModeSombre::bordure(QColor("#DCD2C1")), on = ModeSombre::actif() ? Design::MENTHE : Design::PETROLE;
        QColor fond;
        fond.setRgbF(off.redF() + (on.redF() - off.redF()) * m_t, off.greenF() + (on.greenF() - off.greenF()) * m_t,
                     off.blueF() + (on.blueF() - off.blueF()) * m_t);
        p.setPen(Qt::NoPen);
        p.setBrush(fond);
        p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
        const double d = r.height() - 6;
        const double x = r.left() + 3 + (r.width() - 6 - d) * m_t;
        // pastille : s'étire un peu pendant le trajet (comme sous le doigt)
        const double etire = 4 * qSin(M_PI * m_t);
        p.setBrush(QColor(0, 0, 0, 30));
        p.drawRoundedRect(QRectF(x - etire / 2, r.top() + 4, d + etire, d), d / 2, d / 2);
        p.setBrush(QColor("#FFFDF8"));
        p.drawRoundedRect(QRectF(x - etire / 2, r.top() + 3, d + etire, d), d / 2, d / 2);
    }

private:
    double m_t = 0;
    QVariantAnimation *m_anim = nullptr;
};

// -----------------------------------------------------------------------------
//  v48 : curseur de la taille en « volume élastique » (reel ali.builds.things) : une pilule qui se
//  remplit de pétrole, « Aa  Taille » à gauche, le % à droite. Tirée au-delà d'un bout, la pilule
//  s'étire comme un élastique puis revient en rebondissant quand on la lâche.
// -----------------------------------------------------------------------------
class CurseurTaille : public QWidget
{
public:
    std::function<void(int)> changement;
    std::function<void(int)> pose;   // valeur lâchée (fin du glissement)

    explicit CurseurTaille(int valeur, QWidget *parent = nullptr) : QWidget(parent), m_valeur(valeur)
    {
        setFixedHeight(64);
        setMinimumWidth(320);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        m_anim = new QVariantAnimation(this);
        m_anim->setDuration(260);
        m_anim->setEasingCurve(QEasingCurve::OutBack);
        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_affiche = v.toDouble(); update(); });
        m_ressort = new QVariantAnimation(this);   // retour de l'élastique
        m_ressort->setDuration(650);
        m_ressort->setEasingCurve(QEasingCurve(QEasingCurve::OutElastic));
        m_ressort->setEndValue(0.0);
        connect(m_ressort, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_etire = v.toDouble(); update(); });
        m_appuiAnim = new QVariantAnimation(this);   // la pilule gonfle un peu sous le doigt
        m_appuiAnim->setDuration(160);
        m_appuiAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_appuiAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_gonfle = v.toDouble(); update(); });
        m_affiche = valeur;
    }
    int valeur() const { return m_valeur; }
    void setValeur(int v, bool anime = true)
    {
        v = qBound(MIN, int(qRound(v / 5.0) * 5), MAX);
        if (v == m_valeur) { if (anime) elastique(v < 100 ? -1 : 1); return; }
        m_valeur = v;
        m_anim->stop();
        if (anime) { m_anim->setStartValue(m_affiche); m_anim->setEndValue(double(v)); m_anim->start(); }
        else { m_affiche = v; update(); }
        if (changement) changement(v);
        if (!m_appui && pose) pose(v);   // clavier, « Taille normale » : appliqué tout de suite
    }

protected:
    // le plus petit dépend de l'écran : Qt ne sait pas dessiner plus petit que les vrais pixels
    const int MIN = qRound(Parametres::zoomMinimum() * 100);
    // v50 : jamais plus grand que ce que l'écran affiche entièrement (sinon la fenêtre déborde)
    const int MAX = qBound(100, qRound(Parametres::zoomMaximum() * 100), qRound(Parametres::ZOOM_MAX * 100));
    QRectF pilule() const { return QRectF(8, 12, width() - 16, 42); }
    // la partie remplie va d'un cercle (à MIN) jusqu'au bout de la pilule (à MAX)
    double xDe(double v) const
    {
        const QRectF r = pilule();
        const double t = MAX > MIN ? (v - MIN) / double(MAX - MIN) : 1.0;
        return r.left() + r.height() + (r.width() - r.height()) * qBound(0.0, t, 1.0);
    }
    double valeurReelle(double x) const
    {
        const QRectF r = pilule();
        return MIN + (x - r.left() - r.height()) / qMax(1.0, r.width() - r.height()) * (MAX - MIN);
    }
    // un coup d'élastique quand on bute sur un bout (clavier)
    void elastique(int sens)
    {
        m_ressort->stop();
        m_ressort->setStartValue(8.0 * sens);
        m_ressort->start();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool sombre = ModeSombre::actif();
        const QColor accent = sombre ? Design::MENTHE : Design::PETROLE;
        const QColor surAccent = sombre ? Design::ENCRE_FONCEE : QColor("#FFFDF8");
        // forme : étirée du côté tiré, un peu plus fine en hauteur (comme un élastique)
        QRectF r = pilule();
        const double g = m_gonfle * 3;
        r.adjust(-g, -g / 2, g, g / 2);
        if (m_etire > 0) r.setRight(r.right() + m_etire);
        else r.setLeft(r.left() + m_etire);
        const double aminci = qAbs(m_etire) * 0.22;
        r.adjust(0, aminci, 0, -aminci);
        const double rayon = r.height() / 2;
        QPainterPath forme;
        forme.addRoundedRect(r, rayon, rayon);

        // fond (verre crème) + bord
        p.setPen(QPen(ModeSombre::bordure(QColor("#DCD2C1")), 1));
        p.setBrush(sombre ? QColor(255, 255, 255, 18) : QColor("#F3EDE3"));
        p.drawPath(forme);

        // partie remplie
        double xf = xDe(m_affiche);
        if (m_etire > 0 && m_affiche >= MAX - 0.01) xf = r.right();
        xf = qMax(xf, r.left() + r.height());
        QPainterPath plein;
        plein.addRoundedRect(QRectF(r.left(), r.top(), xf - r.left(), r.height()), rayon, rayon);
        plein = plein.intersected(forme);
        p.setPen(Qt::NoPen);
        p.setBrush(accent);
        p.drawPath(plein);
        // petit reflet de verre en haut de la partie remplie
        p.setBrush(QColor(255, 255, 255, 34));
        p.drawPath(plein.intersected([&] { QPainterPath h; h.addRect(QRectF(r.left(), r.top(), r.width(), r.height() * 0.42)); return h; }()));

        // repère « 100 % » quand on peut aller plus petit
        if (MIN < 100) {
            const double x100 = xDe(100);
            p.setBrush(x100 <= xf - 4 ? QColor(255, 255, 255, 120) : ModeSombre::bordure(QColor("#DCD2C1")));
            p.drawEllipse(QPointF(x100, r.bottom() - 7), 2, 2);
        }

        // textes : « Aa  Taille » à gauche, le % à droite ; crème sur le plein, pétrole ailleurs
        const QFont petit = Design::police(Design::GRAS, 11), grand = Design::police(Design::GRAS, 16),
                    texte = Design::police(Design::GRAS, 13);
        const QString pourcent = QString("%1 %").arg(qRound(m_affiche));
        const double xIcone = r.left() + r.height() / 2;
        auto ecrire = [&](const QColor &c) {
            p.setPen(c);
            p.setFont(grand);
            p.drawText(QRectF(xIcone - 14, r.top(), 18, r.height()), Qt::AlignVCenter | Qt::AlignRight, "A");
            p.setFont(petit);
            p.drawText(QRectF(xIcone + 4, r.top() + 2, 14, r.height()), Qt::AlignVCenter | Qt::AlignLeft, "a");
            p.setFont(texte);
            p.drawText(QRectF(r.left() + r.height() + 6, r.top(), 140, r.height()), Qt::AlignVCenter | Qt::AlignLeft,
                       Langue::tr("Taille"));
            p.drawText(QRectF(r.right() - 90, r.top(), 72, r.height()), Qt::AlignVCenter | Qt::AlignRight, pourcent);
        };
        p.save();
        p.setClipPath(plein);
        ecrire(surAccent);
        p.restore();
        p.save();
        QPainterPath reste = forme.subtracted(plein);
        p.setClipPath(reste);
        ecrire(accent);
        p.restore();

        if (hasFocus()) {   // clavier : contour doux
            p.setPen(QPen(QColor(Design::ORANGE.red(), Design::ORANGE.green(), Design::ORANGE.blue(), 120), 1.5));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r.adjusted(-3, -3, 3, 3), rayon + 3, rayon + 3);
        }
    }
    void suivreSouris(double x)
    {
        const double brut = valeurReelle(x);
        // au-delà des bouts : la pilule s'étire, de moins en moins (racine), 14 px au plus
        double depasse = 0;
        if (brut > MAX) depasse = x - xDe(MAX);
        else if (brut < MIN) depasse = x - xDe(MIN);
        m_etire = depasse == 0 ? 0 : (depasse > 0 ? 1 : -1) * qMin(14.0, std::sqrt(qAbs(depasse)) * 2.0);
        m_affiche = qBound(double(MIN), brut, double(MAX));
        const int v = qBound(MIN, int(qRound(brut / 5.0) * 5), MAX);
        if (v != m_valeur) { m_valeur = v; if (changement) changement(v); }
        update();
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        m_appui = true;
        m_anim->stop();
        m_ressort->stop();
        m_appuiAnim->stop(); m_appuiAnim->setStartValue(m_gonfle); m_appuiAnim->setEndValue(1.0); m_appuiAnim->start();
        // la pilule glisse vers le clic (animée), puis suit la souris
        const double cible = qBound(double(MIN), valeurReelle(e->position().x()), double(MAX));
        m_anim->setStartValue(m_affiche); m_anim->setEndValue(cible); m_anim->start();
        const int v = qBound(MIN, int(qRound(cible / 5.0) * 5), MAX);
        if (v != m_valeur) { m_valeur = v; if (changement) changement(v); }
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!m_appui) return;
        m_anim->stop();
        suivreSouris(e->position().x());
    }
    void mouseReleaseEvent(QMouseEvent *) override
    {
        if (m_appui && pose) QTimer::singleShot(260, this, [this] { if (pose) pose(m_valeur); });   // posée : on applique
        m_appui = false;
        m_appuiAnim->stop(); m_appuiAnim->setStartValue(m_gonfle); m_appuiAnim->setEndValue(0.0); m_appuiAnim->start();
        if (qAbs(m_etire) > 0.1) { m_ressort->stop(); m_ressort->setStartValue(m_etire); m_ressort->start(); }
        m_anim->stop();
        m_anim->setStartValue(m_affiche);   // se pose sur le pas de 5 % le plus proche
        m_anim->setEndValue(double(m_valeur));
        m_anim->start();
    }
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Left || e->key() == Qt::Key_Down) setValeur(m_valeur - 5);
        else if (e->key() == Qt::Key_Right || e->key() == Qt::Key_Up) setValeur(m_valeur + 5);
        else QWidget::keyPressEvent(e);
    }
    void focusInEvent(QFocusEvent *e) override { QWidget::focusInEvent(e); update(); }
    void focusOutEvent(QFocusEvent *e) override { QWidget::focusOutEvent(e); update(); }

private:
    int m_valeur = 100;
    double m_affiche = 100;
    double m_etire = 0;    // px d'étirement (négatif = tiré à gauche)
    double m_gonfle = 0;   // 0..1 pendant l'appui
    bool m_appui = false;
    QVariantAnimation *m_anim = nullptr, *m_ressort = nullptr, *m_appuiAnim = nullptr;
};

QFrame *separateur()
{
    auto *f = new QFrame;
    f->setObjectName("separateur");
    return f;
}

// Groupe de boutons côte à côte dans un fond lin, la pastille pétrole glisse sous le bouton choisi
QFrame *segments(const QStringList &noms, int actif, const std::function<void(int)> &choisir, QList<QPushButton *> *boutons = nullptr)
{
    auto *cadre = new QFrame;
    cadre->setObjectName("segments");
    auto *h = new QHBoxLayout(cadre);
    h->setContentsMargins(3, 3, 3, 3);
    h->setSpacing(2);
    QList<QPushButton *> liste;
    for (int i = 0; i < noms.size(); ++i) {
        auto *b = new QPushButton(noms[i]);
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setChecked(i == actif);
        h->addWidget(b);
        liste << b;
        QObject::connect(b, &QPushButton::clicked, cadre, [b, i, choisir] {
            PastilleOnglet::suivre(b);
            choisir(i);
        });
    }
    if (actif >= 0 && actif < liste.size()) {
        QPushButton *b = liste[actif];
        QTimer::singleShot(0, b, [b] { PastilleOnglet::suivre(b, false); });
    }
    if (boutons) *boutons = liste;
    return cadre;
}


} // namespace

QPixmap FenetreProfil::photoBarre(const ProfilUtilisateur &p, int diametre)
{
#ifdef AVEC_EMPLOYE
    if (p.trouve)
        return EmployeInterface::photoRondeEmploye(p.id, diametre, QColor("#13878A"), 2);
#endif
    return avatarInitiales(p.nomComplet(), diametre);
}

FenetreProfil::FenetreProfil(const QString &login, QWidget *parent) : QDialog(parent)
{
    m_profil = Parametres::profil(login);
    setWindowTitle("Mon profil");
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setProperty("tailleVoulue", QSize(1040, 680));
    setStyleSheet(QString(STYLE_PROFIL) + "\nQDialog { background:transparent; }");

    auto *racine = new QVBoxLayout(this);
    racine->setContentsMargins(16, 16, 16, 20);   // place de l'ombre
    auto *page = new QFrame;
    page->setObjectName("pageProfil");
    auto *ombre = new QGraphicsDropShadowEffect(page);   // une seule ombre, sur la fenêtre (pas sur les cartes)
    ombre->setBlurRadius(30);
    ombre->setOffset(0, 6);
    ombre->setColor(QColor(11, 79, 85, 80));
    page->setGraphicsEffect(ombre);
    racine->addWidget(page);

    auto *h = new QHBoxLayout(page);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);
    h->addWidget(creerRail());

    // ---- à droite : titre de la rubrique + croix, puis la rubrique ----
    auto *droite = new QWidget;
    auto *col = new QVBoxLayout(droite);
    col->setContentsMargins(30, 22, 22, 22);
    col->setSpacing(0);
    auto *haut = new QHBoxLayout;
    auto *textes = new QVBoxLayout;
    textes->setSpacing(2);
    m_titre = new QLabel;
    m_titre->setObjectName("titreRubrique");
    m_sousTitre = new QLabel;
    m_sousTitre->setObjectName("sousTitreRubrique");
    textes->addWidget(m_titre);
    textes->addWidget(m_sousTitre);
    haut->addLayout(textes, 1);
    auto *croix = new QToolButton;
    croix->setObjectName("fermerProfil");
    croix->setText(QString::fromUtf8("\u2715"));
    croix->setCursor(Qt::PointingHandCursor);
    croix->setToolTip("Fermer");
    croix->setFixedSize(34, 34);
    connect(croix, &QToolButton::clicked, this, &QDialog::accept);
    haut->addWidget(croix, 0, Qt::AlignTop);
    col->addLayout(haut);
    col->addSpacing(20);
    m_pages = new QStackedWidget;
    m_pages->addWidget(creerCompte());
    m_pages->addWidget(creerPreferences());
    m_pages->addWidget(creerAffichage());
    col->addWidget(m_pages, 1);
    m_message = new QLabel(droite);   // petit message « enregistré », en bas à droite
    m_message->setObjectName("messageProfil");
    m_message->hide();
    h->addWidget(droite, 1);

    // déplacer la fenêtre : en tirant le haut de la colonne de gauche ou le titre
    for (QWidget *w : {static_cast<QWidget *>(m_titre), static_cast<QWidget *>(m_sousTitre)}) {
        w->installEventFilter(this);
        w->setCursor(Qt::SizeAllCursor);
    }
    choisirRubrique(0, false);
    // grande fenêtre : presque toute la fenêtre de l'appli (au moins 960 x 620)
    QSize t(1040, 680);
    if (parent && parent->window()) t = t.boundedTo(parent->window()->size() - QSize(40, 40)).expandedTo(QSize(960, 620));
    resize(t);
}

// Colonne de gauche : la personne, puis les trois rubriques
QFrame *FenetreProfil::creerRail()
{
    auto *rail = new QFrame;
    rail->setObjectName("railProfil");
    rail->setFixedWidth(260);
    auto *v = new QVBoxLayout(rail);
    v->setContentsMargins(22, 28, 22, 22);
    v->setSpacing(0);
    m_photo = new QLabel;
    m_photo->setFixedSize(88, 88);
    m_photo->setStyleSheet("background:transparent;");
    majPhoto();
    v->addWidget(m_photo, 0, Qt::AlignHCenter);
    v->addSpacing(14);
    auto *nom = new QLabel(m_profil.nomComplet().trimmed().isEmpty() ? QString("Administrateur") : m_profil.nomComplet());
    nom->setObjectName("nomProfil");
    nom->setAlignment(Qt::AlignCenter);
    nom->setWordWrap(true);
    nom->setFont(Design::police(Design::TITRE, 20));
    v->addWidget(nom);
    v->addSpacing(4);
    QStringList poste;
    if (!m_profil.poste.isEmpty()) poste << m_profil.poste;
    poste << "@" + (m_profil.login.isEmpty() ? QString("admin") : m_profil.login);
    auto *lp = new QLabel(poste.join("  ·  "));
    lp->setObjectName("posteProfil");
    lp->setAlignment(Qt::AlignCenter);
    lp->setWordWrap(true);
    Langue::ignorer(lp);
    v->addWidget(lp);
    v->addSpacing(10);
    auto *enLigne = new QLabel("En ligne");
    enLigne->setObjectName("enLigne");
    v->addWidget(enLigne, 0, Qt::AlignHCenter);
    v->addSpacing(26);

    // rubriques : la pastille pétrole glisse de l'une à l'autre
    auto *liste = new QWidget;
    liste->setProperty("pastilleClaire", true);   // pastille crème sur la colonne pétrole
    auto *lv = new QVBoxLayout(liste);
    lv->setContentsMargins(0, 0, 0, 0);
    lv->setSpacing(4);
    const QStringList noms = {"Mon compte", "Préférences", "Affichage"};
    for (int i = 0; i < noms.size(); ++i) {
        auto *b = new QPushButton(noms[i]);
        b->setObjectName("rubrique");
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setCursor(Qt::PointingHandCursor);
        lv->addWidget(b);
        m_rubriques << b;
        connect(b, &QPushButton::clicked, this, [this, i] { choisirRubrique(i, true); });
    }
    v->addWidget(liste);
    v->addStretch();

#ifdef AVEC_EMPLOYE
    if (m_profil.trouve) {
        auto *lien = new QPushButton("Changer la photo");
        lien->setObjectName("lienPhoto");
        lien->setCursor(Qt::PointingHandCursor);
        lien->setToolTip("Choisir une nouvelle photo pour votre profil");
        connect(lien, &QPushButton::clicked, this, [this] {
            const QString f = QFileDialog::getOpenFileName(this, "Choisir votre photo", QDir::homePath(),
                                                           "Images (*.png *.jpg *.jpeg *.bmp *.webp)");
            if (f.isEmpty()) return;
            QString erreur;
            if (!EmployeInterface::remplacerPhotoEmploye(m_profil.id, f, &erreur)) {
                EmployeInterface::afficherErreur(this, "Photo", erreur);
                return;
            }
            majPhoto();
            emit photoChangee();
            confirmer("Photo enregistrée");
        });
        v->addWidget(lien);
    }
#endif
    return rail;
}

void FenetreProfil::choisirRubrique(int i, bool anime)
{
    static const char *titres[] = {"Mon compte", "Préférences", "Affichage"};
    static const char *sous[] = {"Vos informations, telles qu'elles sont dans votre fiche employé",
                                 "Langue, sons et mode sombre : enregistrés pour vous",
                                 "La taille de l'application sur cet ordinateur"};
    m_titre->setText(titres[i]);       // en français : traduit à l'affichage, donc il suit les changements de langue
    m_sousTitre->setText(sous[i]);
    m_rubriques[i]->setChecked(true);
    QPushButton *b = m_rubriques[i];
    if (anime) PastilleOnglet::suivre(b);
    else QTimer::singleShot(0, b, [b] { PastilleOnglet::suivre(b, false); });
    if (m_pages->currentIndex() == i) return;
    m_pages->setCurrentIndex(i);
    if (anime) EntreePage::jouer(m_pages->currentWidget());
}

void FenetreProfil::confirmer(const QString &texte)
{
    m_message->setText(Langue::tr(texte));
    m_message->adjustSize();
    QWidget *zone = m_message->parentWidget();
    m_message->move(zone->width() - m_message->width() - 24, zone->height() - m_message->height() - 20);
    m_message->show();
    m_message->raise();
    QTimer::singleShot(3000, m_message, &QLabel::hide);
}

// ---- Mon compte : 3 chiffres, puis la fiche en liste ----
QWidget *FenetreProfil::creerCompte()
{
    auto *page = new QWidget;
    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(14);

    auto *chiffres = new QHBoxLayout;
    chiffres->setSpacing(12);
    auto chiffre = [chiffres](const QString &valeur, const QString &cle) {
        static const char *couleurs[] = {"chiffrePetrole", "chiffreMenthe", "chiffreOrange"};   // une touche de couleur par tuile
        auto *c = new QFrame;
        c->setObjectName(couleurs[chiffres->count() % 3]);
        auto *cv = new QVBoxLayout(c);
        cv->setContentsMargins(16, 12, 16, 12);
        cv->setSpacing(2);
        auto *val = new QLabel(valeur);
        val->setObjectName("chiffreValeur");
        auto *k = new QLabel(cle);
        k->setObjectName("chiffreCle");
        cv->addWidget(val);
        cv->addWidget(k);
        chiffres->addWidget(c, 1);
    };
    if (m_profil.trouve) {
        double heures = 0;
        QString prochain;
        const QDate auj = QDate::currentDate();
        const QLocale fr(QLocale::French);
#ifdef AVEC_EMPLOYE
        for (int s = 0; s < 2 && (s == 0 || prochain.isEmpty()); ++s) {
            const QDate lundi = Employe::lundiDeSemaine(auj.addDays(7 * s));
            for (const CreneauEmploiTemps &c : Employe::listerEmploiTempsSemaine(lundi)) {
                if (c.idEmploye != m_profil.id) continue;
                if (s == 0) heures += c.heuresTotal;
                const bool repos = c.categorieTemps == "Repos" || c.heureDebut.isEmpty();
                const bool aVenir = c.jourDate > auj || (c.jourDate == auj && QTime::fromString(c.heureFin, "HH:mm") > QTime::currentTime());
                if (!repos && aVenir && prochain.isEmpty())
                    prochain = QString("%1 · %2 – %3").arg(fr.toString(c.jourDate, "ddd d MMM"), c.heureDebut, c.heureFin);
            }
        }
#endif
        chiffre(anciennete(m_profil.dateEmbauche), "Ancienneté");
        chiffre(QString("%1 h").arg(QString::number(heures, 'f', heures == int(heures) ? 0 : 1)), "Prévues cette semaine");
        chiffre(prochain.isEmpty() ? QString("—") : prochain, "Prochain service");
    } else {
        chiffre("Toute l'application", "Accès");
        chiffre(QLocale(QLocale::French).toString(QDate::currentDate(), "dddd d MMMM"), "Aujourd'hui");
    }
    v->addLayout(chiffres);

    auto *carte = new QFrame;
    carte->setObjectName("carteProfil");
    auto *g = new QGridLayout(carte);
    g->setContentsMargins(20, 6, 20, 6);
    g->setHorizontalSpacing(28);
    g->setVerticalSpacing(0);
    int n = 0;
    auto ligne = [&](const QString &cle, const QString &valeur) {
        const int r = (n / 2) * 2, c = (n % 2) * 2;
        if (r > 0) g->addWidget(separateur(), r - 1, c, 1, 2);
        auto *k = new QLabel(cle);
        k->setObjectName("cleInfo");
        auto *val = new QLabel(valeur.trimmed().isEmpty() ? QString::fromUtf8("\u2014") : valeur);
        val->setObjectName("valeurInfo");
        val->setWordWrap(true);
        val->setTextInteractionFlags(Qt::TextSelectableByMouse);
        auto *bloc = new QVBoxLayout;
        bloc->setContentsMargins(0, 12, 0, 12);
        bloc->setSpacing(3);
        bloc->addWidget(k);
        bloc->addWidget(val);
        g->addLayout(bloc, r, c, 1, 2);
        ++n;
    };
    const QLocale fr(QLocale::French);
    if (m_profil.trouve) {
        ligne("Identifiant", m_profil.login);
        ligne("Poste", m_profil.poste);
        ligne("CIN / Badge", m_profil.cin);
        ligne("Téléphone", m_profil.telephone);
        ligne("Email", m_profil.email);
        ligne("Adresse", m_profil.adresse);
        ligne("Date d'embauche", m_profil.dateEmbauche.isValid() ? fr.toString(m_profil.dateEmbauche, "d MMMM yyyy") : QString());
        ligne("Catégorie", m_profil.categorie);
    } else {   // compte sans fiche employé : le compte lui-même
        ligne("Identifiant", m_profil.login);
        ligne("Rôle", "Administrateur · accès à tous les modules");
        ligne("Connecté depuis", fr.toString(QDateTime::currentDateTime(), "d MMMM yyyy · HH:mm"));
    }
    g->setColumnStretch(0, 1);
    g->setColumnStretch(2, 1);
    v->addWidget(carte);
    v->addStretch();
    return page;
}

// Une ligne de réglage : icône ronde, titre + aide, et le choix à droite
QFrame *FenetreProfil::ligneChoix(const QString &icone, const QString &titre, const QString &aide, QWidget *choix)
{
    auto *ligne = new QFrame;
    auto *h = new QHBoxLayout(ligne);
    h->setContentsMargins(0, 14, 0, 14);
    h->setSpacing(14);
    auto *ic = new QLabel;
    ic->setObjectName("iconeChoix");
    ic->setFixedSize(36, 36);
    ic->setAlignment(Qt::AlignCenter);
    ic->setPixmap(iconeChoix(icone, ModeSombre::texte(QColor("#13878A"))));
    h->addWidget(ic);
    auto *textes = new QVBoxLayout;
    textes->setSpacing(1);
    auto *t = new QLabel(titre);
    t->setObjectName("titreChoix");
    auto *a = new QLabel(aide);
    a->setObjectName("aideChoix");
    a->setWordWrap(true);
    textes->addWidget(t);
    textes->addWidget(a);
    h->addLayout(textes, 1);
    h->addWidget(choix, 0, Qt::AlignVCenter);
    return ligne;
}

// ---- Préférences : langue, sons, mode sombre ----
QWidget *FenetreProfil::creerPreferences()
{
    auto *page = new QWidget;
    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(12);
    auto *carte = new QFrame;
    carte->setObjectName("carteProfil");
    auto *c = new QVBoxLayout(carte);
    c->setContentsMargins(20, 4, 20, 4);
    c->setSpacing(0);

    // Langue : « Français », « English » et « العربية » ne sont jamais traduits
    const QList<int> codes = {Langue::Francais, Langue::Anglais, Langue::Arabe};
    QList<QPushButton *> boutons;
    QFrame *langue = segments({"Français", "English", QString::fromUtf8("العربية")}, codes.indexOf(Parametres::langue()),
                              [this, codes](int i) {
                                  const int code = codes[i];
                                  if (code == Parametres::langue()) return;
                                  // tout est changé d'abord, puis redessiné une seule fois (pas de page à moitié traduite)
                                  QList<QWidget *> figees;
                                  const auto fenetres = QApplication::topLevelWidgets();
                                  for (QWidget *f : fenetres)
                                      if (f->isVisible() && f->updatesEnabled()) { f->setUpdatesEnabled(false); figees << f; }
                                  Parametres::setLangue(code);
                                  emit langueChangee();
                                  QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
                                  Langue::traduireVisibles();
                                  for (QWidget *f : figees) f->setUpdatesEnabled(true);
                                  confirmer(code == Langue::Arabe ? "Langue : arabe"
                                            : code == Langue::Anglais ? "Langue : anglais" : "Langue : français");
                              }, &boutons);
    for (QPushButton *b : boutons) Langue::ignorer(b);
    Langue::ignorer(langue);
    langue->setLayoutDirection(Qt::LeftToRight);
    c->addWidget(ligneChoix("globe", "Langue", "Toute l'application : pages, fenêtres, tableaux, PDF", langue));
    c->addWidget(separateur());

    auto *sons = new Interrupteur(Parametres::sons());
    connect(sons, &QAbstractButton::toggled, this, [this](bool actifs) {
        Parametres::setSons(actifs);
        if (actifs) Sons::jouer(Sons::Notification);   // petit aperçu du son
        confirmer(actifs ? "Sons activés" : "Sons coupés");
    });
    c->addWidget(ligneChoix("son", "Sons", "Intro, nouvelles notifications, commandes passées et confirmées", sons));
    c->addWidget(separateur());

    auto *sombre = new Interrupteur(Parametres::sombre());
    connect(sombre, &QAbstractButton::toggled, this, [this](bool s) {
        if (s == Parametres::sombre()) return;
        Parametres::setSombre(s);
        emit themeChange();
        confirmer(s ? "Mode sombre activé" : "Mode clair activé");
    });
    c->addWidget(ligneChoix("lune", "Mode sombre", "Pétrole nuit pour toute l'application, reposant le soir", sombre));
    v->addWidget(carte);
    auto *note = new QLabel("Vos préférences sont enregistrées : vous les retrouverez à votre prochaine connexion.");
    note->setObjectName("noteProfil");
    note->setWordWrap(true);
    v->addWidget(note);
    v->addStretch();
    return page;
}

// ---- Affichage : taille de toute l'application (pour les petits et les grands écrans) ----
QWidget *FenetreProfil::creerAffichage()
{
    auto *page = new QWidget;
    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(12);
    auto *carte = new QFrame;
    carte->setObjectName("carteProfil");
    auto *c = new QVBoxLayout(carte);
    c->setContentsMargins(22, 18, 22, 20);
    c->setSpacing(8);
    auto *t = new QLabel("Taille de l'application");
    t->setObjectName("titreChoix");
    auto *a = new QLabel(Parametres::zoomMinimum() < 0.999
                             ? QString("Plus petite ou plus grande selon l'écran. 100 % = taille normale.")
                             : QString("Plus grande sur cet écran (il est déjà à sa plus petite taille). 100 % = taille normale."));
    a->setObjectName("aideChoix");
    a->setWordWrap(true);
    c->addWidget(t);
    c->addWidget(a);
    c->addSpacing(6);
    const int depart = qRound(qMax(Parametres::zoom(), Parametres::zoomMinimum()) * 100);
    auto *curseur = new CurseurTaille(depart);
    c->addWidget(curseur);

    v->addWidget(carte);

    auto *ligne = new QHBoxLayout;
    ligne->setSpacing(10);
    auto *note = new QLabel("La nouvelle taille s'applique tout de suite, sur cet ordinateur seulement.");
    note->setObjectName("noteProfil");
    note->setWordWrap(true);
    auto *normale = new QPushButton("Taille normale");
    normale->setObjectName("boutonProfil");
    normale->setCursor(Qt::PointingHandCursor);
    ligne->addWidget(note, 1);
    ligne->addWidget(normale);
    v->addLayout(ligne);
    v->addStretch();

    curseur->changement = [normale](int pourcent) { normale->setEnabled(pourcent != 100); };
    curseur->pose = [](int pourcent) {
        Parametres::setZoom(pourcent / 100.0);
        Parametres::appliquerZoom();   // toute l'application change de taille, sans redémarrer
    };
    normale->setEnabled(depart != 100);
    connect(normale, &QPushButton::clicked, curseur, [curseur] { curseur->setValeur(100); });
    return page;
}

void FenetreProfil::majPhoto()
{
#ifdef AVEC_EMPLOYE
    if (m_photo) m_photo->setPixmap(m_profil.trouve
                                        ? EmployeInterface::photoRondeEmploye(m_profil.id, 88, QColor("#C4ECE2"), 3)
                                        : avatarInitiales(m_profil.nomComplet(), 88));
#else
    if (m_photo) m_photo->setPixmap(avatarInitiales(m_profil.nomComplet(), 88));
#endif
}

bool FenetreProfil::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::MouseButtonPress) {
        auto *m = static_cast<QMouseEvent *>(e);
        if (m->button() == Qt::LeftButton) {
            m_ecart = m->globalPosition().toPoint() - frameGeometry().topLeft();
            m_tire = true;
            return true;
        }
    } else if (e->type() == QEvent::MouseMove && m_tire) {
        move(static_cast<QMouseEvent *>(e)->globalPosition().toPoint() - m_ecart);
        return true;
    } else if (e->type() == QEvent::MouseButtonRelease) {
        m_tire = false;
    }
    return QDialog::eventFilter(o, e);
}
