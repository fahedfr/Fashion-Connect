#include "intro.h"
#include "parametres.h"   // module Paramètres : effets sonores (coupés si l'utilisateur les retire)
#include "langue.h"
#include "design.h"

#include <QCursor>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QScreen>
#include <QtMath>

// ---------------------------------------------------------------------------
//  Palette de la carte de visite
// ---------------------------------------------------------------------------
namespace {
const QColor NUIT("#0F6F74");
const QColor PETROLE("#13878A");
const QColor MENTHE("#C4ECE2");
const QColor ORANGE("#E2712B");
const QColor ORANGE_CLAIR("#F2A06B");
const QColor CREME("#FAF6EF");
const QColor PAPIER("#FFFDF8");

// ---- Chronologie (secondes) ----
const double COUVERT = 0.95;    // ouverture : montée de la vague crème
const double FONDU = 0.45;      // ouverture : fondu final de la fenêtre
const double FONDU_FERMETURE = 0.6;
const double ENTREE_FERMETURE = 0.35;   // fermeture : l'écran pétrole se pose sur l'application

double borne(double v) { return qBound(0.0, v, 1.0); }
double phase(double t, double debut, double duree) { return borne((t - debut) / duree); }
double sortieCubique(double x) { return 1 - qPow(1 - x, 3); }
double sortieQuintique(double x) { return 1 - qPow(1 - x, 5); }
double entreeSortie(double x) { return x < 0.5 ? 4 * x * x * x : 1 - qPow(-2 * x + 2, 3) / 2; }
double rebondDoux(double x)   // dépasse un peu puis se pose (comme un ressort amorti)
{
    const double c1 = 1.20, c3 = c1 + 1;
    return 1 + c3 * qPow(x - 1, 3) + c1 * qPow(x - 1, 2);
}
QColor alpha(QColor c, double a) { c.setAlphaF(borne(a) * c.alphaF()); return c; }

QFont police(const QString &famille, double px, bool gras = false)
{
    QFont f(famille);
    f.setPixelSize(qMax(1, qRound(px)));
    f.setStyleStrategy(QFont::PreferAntialias);
    if (gras) f.setWeight(QFont::Bold);
    return f;
}

// Courbe de Bézier cubique échantillonnée
void bezier(QVector<QPointF> &v, QPointF p0, QPointF c1, QPointF c2, QPointF p1)
{
    for (int i = 1; i <= 60; ++i) {
        const double u = i / 60.0, m = 1 - u;
        v << m * m * m * p0 + 3 * m * m * u * c1 + 3 * m * u * u * c2 + u * u * u * p1;
    }
}

// Ré-échantillonne une polyligne à pas constant (le fil avance à vitesse régulière)
QVector<QPointF> pasConstant(const QVector<QPointF> &v, int n)
{
    QVector<double> cumul{0};
    for (int i = 1; i < v.size(); ++i) cumul << cumul.last() + QLineF(v[i - 1], v[i]).length();
    QVector<QPointF> r;
    int j = 1;
    for (int k = 0; k <= n; ++k) {
        const double d = cumul.last() * k / n;
        while (j < v.size() - 1 && cumul[j] < d) ++j;
        const double seg = cumul[j] - cumul[j - 1];
        const double u = seg > 0 ? (d - cumul[j - 1]) / seg : 0;
        r << v[j - 1] + (v[j] - v[j - 1]) * u;
    }
    return r;
}

// Fleurs à 8 pétales emboîtées (motif du fond du logo)
void etoile(QPainterPath &chemin, const QPointF &c, double r)
{
    Design::fleurEmboitee(chemin, c, r * 0.925);
}
}   // namespace

// ===========================================================================
Intro::Intro(QWidget *parent, Mode mode)
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint), m_mode(mode)
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAttribute(Qt::WA_NoSystemBackground);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setMouseTracking(true);
    setWindowTitle("Dar el San3aa");
    Design::chargerPolices();

    m_minuteur.setTimerType(Qt::PreciseTimer);
    m_minuteur.setInterval(16);
    connect(&m_minuteur, &QTimer::timeout, this, &Intro::tic);
}

// La fermeture joue la même histoire, plus vite et sans le fil qui entre
double Intro::tLogo() const { return m_mode == Ouverture ? 1.15 : 0.25; }
double Intro::fin() const { return m_mode == Ouverture ? 4.9 : 2.9; }

void Intro::afficher()
{
    QScreen *ecran = QGuiApplication::primaryScreen();
    if (ecran) setGeometry(ecran->geometry());
    else resize(1440, 900);
    if (m_mode == Fermeture) setWindowOpacity(0.0);
    show();
    raise();
    activateWindow();
    repaint();   // première image (fond seul) tout de suite, avant l'ouverture de la base
}

void Intro::demarrer()
{
    if (m_demarree) return;
    m_demarree = true;
    // Toujours au premier plan seulement maintenant : pendant l'ouverture de la base et la construction
    // de la fenêtre principale, un module peut afficher un message (base absente) qui doit rester visible.
    setWindowFlag(Qt::WindowStaysOnTopHint, true);
    show();
    raise();
    activateWindow();
    m_horloge.start();
    m_minuteur.start();
    setFocus();
}

void Intro::setEtatBase(bool connectee)
{
    m_etatBase = connectee ? 1 : 0;
    update();
}

void Intro::lancerSortie()
{
    if (!m_demarree || m_tSortie >= 0) return;
    m_tSortie = m_horloge.elapsed() / 1000.0;
    m_sonsJoues = ~0;                                       // les sons qui restaient ne sont plus joués
    if (m_mode == Ouverture) Sons::jouer(Sons::IntroVagues);   // la vague monte
}

void Intro::tic()
{
    const double t = m_horloge.elapsed() / 1000.0;
    // effets sonores, calés sur l'animation : le fil, le logo, les lettres, le slogan
    struct Moment { double t; Sons::Son son; };
    static const Moment ouverture[] = {
        {0.25, Sons::IntroFil}, {1.15, Sons::IntroLogo}, {1.80, Sons::IntroTic},
        {2.40, Sons::IntroCartes}, {3.05, Sons::IntroTic},
    };
    static const Moment fermeture[] = {{0.25, Sons::IntroLogo}, {1.20, Sons::IntroTic}};
    const Moment *moments = m_mode == Ouverture ? ouverture : fermeture;
    const int n = m_mode == Ouverture ? 5 : 2;
    for (int i = 0; i < n; ++i) {
        if ((m_sonsJoues & (1 << i)) || t < moments[i].t) continue;
        m_sonsJoues |= (1 << i);
        if (t - moments[i].t < 0.3) Sons::jouer(moments[i].son);   // pas de son en retard (machine lente)
    }

    // relief 3D : le logo s'incline vers le curseur (ressort doux)
    QPointF cible;
    const QPointF souris = mapFromGlobal(QCursor::pos());
    if (rect().contains(souris.toPoint()) && width() > 0 && height() > 0)
        cible = QPointF(qBound(-1.0, (souris.x() - m_centre.x()) / (width() * 0.5), 1.0),
                        qBound(-1.0, (souris.y() - m_centre.y()) / (height() * 0.5), 1.0));
    m_inclinaison += (cible - m_inclinaison) * 0.07;

    if (m_mode == Fermeture && m_tSortie < 0) opacite(sortieCubique(phase(t, 0, ENTREE_FERMETURE)));
    if (m_tSortie < 0 && t >= fin()) lancerSortie();

    if (m_tSortie >= 0) {
        const double s = t - m_tSortie;
        if (m_mode == Ouverture) {
            if (!m_couvertEmis && s >= COUVERT) {
                m_couvertEmis = true;
                emit ecranCouvert();   // main.cpp montre la fenêtre principale derrière la vague
                raise();
            }
            if (s >= COUVERT + 0.05) {
                const double f = phase(s, COUVERT + 0.05, FONDU);
                opacite(1 - entreeSortie(f));
                if (f >= 1) {
                    m_minuteur.stop();
                    emit terminee();
                    close();
                    deleteLater();
                    return;
                }
            }
        } else {
            const double f = phase(s, 0, FONDU_FERMETURE);
            opacite(1 - entreeSortie(f));
            if (f >= 1) {
                m_minuteur.stop();
                emit terminee();
                close();
                deleteLater();
                return;
            }
        }
    }
    update();
}

void Intro::opacite(double o)
{
    o = qBound(0.0, o, 1.0);
    if (qAbs(o - m_opacite) < 0.004) return;
    m_opacite = o;
    setWindowOpacity(o);
}

void Intro::mousePressEvent(QMouseEvent *) { lancerSortie(); }

void Intro::keyPressEvent(QKeyEvent *e)
{
    switch (e->key()) {
    case Qt::Key_Escape: case Qt::Key_Return: case Qt::Key_Enter: case Qt::Key_Space:
        lancerSortie();
        break;
    default:
        QWidget::keyPressEvent(e);
    }
}

void Intro::resizeEvent(QResizeEvent *)
{
    m_fondCache = QPixmap();
    m_motifCache = QPixmap();
    m_logoFini = QPixmap();
    m_halo = QPixmap();
    m_fondMotif = false;
    preparerGeometrie();
}

void Intro::preparerGeometrie()
{
    const double W = width(), H = height();
    m_s = qMin(W / 1440.0, H / 900.0);
    m_centre = QPointF(W / 2, H * 0.37);

    // Logo en deux couches (corps menthe + fil orange), net sur les écrans à zoom 125 / 150 %
    const double dpr = devicePixelRatioF();
    const int hauteur = qRound(270 * m_s * dpr);
    const QPixmap corps(":/icons/embleme_corps.png"), fil(":/icons/embleme_fil.png");
    if (!corps.isNull()) {
        m_corps = corps.scaledToHeight(hauteur, Qt::SmoothTransformation);
        m_corps.setDevicePixelRatio(dpr);
    }
    if (!fil.isNull()) {
        m_fil = fil.scaledToHeight(hauteur, Qt::SmoothTransformation);
        m_fil.setDevicePixelRatio(dpr);
    }

    // Le fil : il entre par le bas à gauche, ondule, puis coud un cercle autour du logo
    const double R = 196 * m_s;
    const QPointF depart(m_centre.x() - R, m_centre.y());
    QVector<QPointF> v{QPointF(-60 * m_s, H * 0.86)};
    bezier(v, v.first(), QPointF(W * 0.16, H * 0.62), QPointF(W * 0.20, H * 0.98), QPointF(W * 0.30, H * 0.70));
    bezier(v, QPointF(W * 0.30, H * 0.70), QPointF(W * 0.36, H * 0.52), depart + QPointF(-90 * m_s, 90 * m_s), depart);
    for (int i = 1; i <= 120; ++i) {   // un tour complet, sens horaire, en partant de la gauche
        const double a = M_PI + 2 * M_PI * i / 120.0;
        v << m_centre + QPointF(R * qCos(a), R * qSin(a));
    }
    m_chemin = pasConstant(v, 700);

    // centres des étoiles du motif
    m_noeuds.clear();
    const double pas = 88 * m_s;
    for (double y = -pas; y < H + pas; y += pas)
        for (double x = -pas; x < W + pas; x += pas) {
            m_noeuds << QPointF(x, y);
            m_noeuds << QPointF(x + pas / 2, y + pas / 2);   // fleurs en quinconce
        }
}

// ===========================================================================
//  Dessin
// ===========================================================================
void Intro::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    const double t = m_demarree ? m_horloge.elapsed() / 1000.0 : 0.0;
    const double sortie = m_tSortie >= 0 ? t - m_tSortie : -1.0;

    dessinerFond(p, t);
    if (!m_demarree) return;   // première image : fond seul
    if (m_mode == Fermeture && sortie >= 0) {   // fermeture : tout se resserre vers le logo en s'éteignant
        const double k = entreeSortie(phase(sortie, 0, FONDU_FERMETURE));
        p.translate(m_centre);
        p.scale(1 - 0.10 * k, 1 - 0.10 * k);
        p.translate(-m_centre);
    }

    dessinerMotif(p, t);
    dessinerFil(p, t);
    dessinerLogo(p, t);
    dessinerNom(p, t);
    dessinerSlogan(p, t);
    dessinerEtat(p, t);
    dessinerPasser(p, sortie >= 0 ? -1 : t);
    if (m_mode == Ouverture) dessinerVague(p, sortie);
}

void Intro::dessinerFond(QPainter &p, double)
{
    // rapidité : deux dégradés plein écran coûtent cher à chaque image ; on les dessine une fois
    const double dpr = devicePixelRatioF();
    if (m_fondCache.isNull() || m_fondCache.size() != (QSizeF(size()) * dpr).toSize()) {
        m_fondCache = QPixmap((QSizeF(size()) * dpr).toSize());
        m_fondCache.setDevicePixelRatio(dpr);
        QPainter q(&m_fondCache);
        q.setRenderHint(QPainter::Antialiasing);
        dessinerFondComplet(q);
        m_fondMotif = false;
    }
    p.drawPixmap(0, 0, m_fondCache);
}

void Intro::dessinerFondComplet(QPainter &p)
{
    const double W = width(), H = height();
    p.fillRect(rect(), NUIT);
    // halo pétrole derrière le logo
    const QPointF c = m_centre;
    QRadialGradient halo(c, qMax(W, H) * 0.62);
    halo.setColorAt(0, QColor("#1C9C9B"));
    halo.setColorAt(0.45, PETROLE);
    halo.setColorAt(1, alpha(NUIT, 0));
    p.fillRect(rect(), halo);
    // vignette
    QRadialGradient v(QPointF(W / 2, H / 2), qMax(W, H) * 0.75);
    v.setColorAt(0.6, QColor(0, 0, 0, 0));
    v.setColorAt(1, QColor(4, 30, 33, 120));
    p.fillRect(rect(), v);
}

// 1. Le motif de fleurs apparaît en onde depuis le centre.
//    Rapidité (Windows) : le motif est dessiné UNE fois dans une image ; l'onde est un cercle qui s'agrandit ;
//    l'onde finie, fond + motif ne font plus qu'une image opaque (une seule copie par image, sans mélange).
void Intro::preparerMotif()
{
    const double dpr = devicePixelRatioF();
    m_motifCache = QPixmap((QSizeF(size()) * dpr).toSize());
    m_motifCache.setDevicePixelRatio(dpr);
    m_motifCache.fill(Qt::transparent);
    QPainter q(&m_motifCache);
    q.setRenderHint(QPainter::Antialiasing);
    const double r = 88 * m_s * 0.40;
    QPainterPath tout;
    for (const QPointF &n : m_noeuds) etoile(tout, n, r);
    q.setBrush(Qt::NoBrush);
    q.setPen(QPen(alpha(MENTHE, 0.10), 1.0 * qMax(0.8, m_s)));
    q.drawPath(tout);
}

void Intro::dessinerMotif(QPainter &p, double t)
{
    if (m_fondMotif) return;   // déjà dans le fond
    if (m_motifCache.isNull()) preparerMotif();
    const double diag = qSqrt(width() * width() + height() * height()) * 0.5;
    const double finOnde = 1.6;
    const double f = m_mode == Fermeture ? 1.0 : sortieCubique(phase(t, 0.05, finOnde - 0.05));
    if (f >= 1) {
        // l'onde est finie : on colle le motif dans le fond une fois pour toutes
        {
            QPainter q(&m_fondCache);
            q.drawPixmap(0, 0, m_motifCache);
        }
        m_fondMotif = true;
        m_motifCache = QPixmap();
        p.drawPixmap(0, 0, m_fondCache);
        return;
    }
    if (f <= 0) return;
    QPainterPath onde;
    const double R = diag * 1.05 * f;
    onde.addEllipse(m_centre, R, R);
    p.save();
    p.setClipPath(onde);
    p.drawPixmap(0, 0, m_motifCache);
    p.restore();
}

// 2. L'aiguille tire le fil orange et coud un cercle autour du logo
void Intro::dessinerFil(QPainter &p, double t)
{
    if (m_chemin.size() < 2) return;
    const bool fermeture = m_mode == Fermeture;
    const double f = fermeture ? sortieCubique(phase(t, 0.05, 0.7)) : entreeSortie(phase(t, 0.25, 1.45));
    if (f <= 0) return;
    const int debutCercle = m_chemin.size() - qRound(m_chemin.size() * 0.52);   // ~ part du cercle dans le chemin
    const int n = qMax(2, int(f * (m_chemin.size() - 1)));
    const int premier = fermeture ? debutCercle : 0;
    const double effacement = fermeture ? 0 : sortieCubique(phase(t, 2.2, 0.9));   // le fil d'entrée s'efface

    // le fil d'entrée (avant le cercle) s'efface, le cercle devient une ligne de points de couture
    p.save();
    p.setBrush(Qt::NoBrush);
    if (!fermeture && effacement < 1) {
        QPainterPath entree(m_chemin[0]);
        for (int i = 1; i < qMin(n, debutCercle); ++i) entree.lineTo(m_chemin[i]);
        p.setPen(QPen(alpha(ORANGE, 1 - effacement), 2.4 * m_s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(entree);
    }
    if (n > debutCercle) {
        QPainterPath cercle(m_chemin[qMax(premier, debutCercle)]);
        for (int i = qMax(premier, debutCercle) + 1; i < n; ++i) cercle.lineTo(m_chemin[i]);
        const double pointilles = fermeture ? f : sortieCubique(phase(t, 2.0, 0.8));
        p.setPen(QPen(alpha(ORANGE, 1 - 0.65 * pointilles), 2.2 * m_s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(cercle);
        if (pointilles > 0) {   // points de couture qui tournent lentement
            QPen pp(alpha(ORANGE_CLAIR, 0.75 * pointilles), 2.0 * m_s, Qt::CustomDashLine, Qt::FlatCap);
            pp.setDashPattern({4, 3});
            pp.setDashOffset(-t * 6);
            p.setPen(pp);
            const double R = 214 * m_s;
            p.drawEllipse(m_centre, R, R);
        }
    }
    // l'aiguille au bout du fil (tant qu'il avance)
    if (f < 1 && !fermeture) {
        const QPointF a = m_chemin[n - 1], b = m_chemin[qMax(0, n - 6)];
        QLineF dir(b, a);
        dir.setLength(30 * m_s);
        const QPointF pointe = a + (dir.p2() - dir.p1());
        QLineF norm = dir.normalVector();
        norm.setLength(2.2 * m_s);
        const QPointF d = norm.p2() - norm.p1();
        QPainterPath aiguille(b - d);
        aiguille.lineTo(pointe);
        aiguille.lineTo(b + d);
        aiguille.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(PAPIER);
        p.drawPath(aiguille);
        p.setBrush(QColor(255, 255, 255, 60));
        p.drawEllipse(pointe, 6 * m_s, 6 * m_s);
    }
    p.restore();
}

// 3. Le logo pivote en 3D et se pose, son fil orange se coud en balayage, un reflet le traverse
void Intro::dessinerLogo(QPainter &p, double t)
{
    if (m_corps.isNull()) return;
    const double t0 = tLogo();
    const double fCorps = phase(t, t0, 1.0);
    if (fCorps <= 0) return;
    const double fFil = sortieCubique(phase(t, t0 + 0.55, 0.85));
    const double fReflet = phase(t, t0 + 1.35, 0.7);

    const double dpr = m_corps.devicePixelRatio();
    const QSizeF taille = QSizeF(m_corps.size()) / dpr;

    // composition du logo dans une image (corps + fil cousu + reflet) ; une fois finie, gardée
    const bool fini = fFil >= 1 && (fReflet <= 0 || fReflet >= 1);
    QPixmap logo = fini ? m_logoFini : QPixmap();
    if (logo.isNull()) {
    logo = QPixmap(m_corps.size());
    logo.setDevicePixelRatio(dpr);
    logo.fill(Qt::transparent);
    {
        QPainter q(&logo);
        q.setRenderHint(QPainter::Antialiasing);
        q.setRenderHint(QPainter::SmoothPixmapTransform);
        q.drawPixmap(0, 0, m_corps);
        if (fFil > 0 && !m_fil.isNull()) {   // balayage circulaire, comme une aiguille qui tourne
            QPainterPath part;
            const QPointF c(taille.width() / 2, taille.height() / 2);
            part.moveTo(c);
            part.arcTo(QRectF(c - QPointF(taille.width(), taille.width()), QSizeF(taille.width() * 2, taille.width() * 2)),
                       90, -360 * fFil);
            part.closeSubpath();
            q.save();
            q.setClipPath(part);
            q.drawPixmap(0, 0, m_fil);
            q.restore();
        }
        if (fReflet > 0 && fReflet < 1) {   // reflet de lumière en diagonale, seulement sur le dessin du logo
            q.setCompositionMode(QPainter::CompositionMode_SourceAtop);
            const double x = -taille.width() * 0.6 + entreeSortie(fReflet) * taille.width() * 2.2;
            QLinearGradient g(QPointF(x - 60, 0), QPointF(x + 60, taille.height() * 0.6));
            g.setColorAt(0, QColor(255, 255, 255, 0));
            g.setColorAt(0.5, QColor(255, 255, 255, 190));
            g.setColorAt(1, QColor(255, 255, 255, 0));
            q.fillRect(QRectF(QPointF(0, 0), taille), g);
        }
    }
    if (fini) m_logoFini = logo;
    }

    // halo doux derrière le logo
    const double rh = 230 * m_s;
    if (m_halo.isNull()) {
        const double d2 = devicePixelRatioF();
        m_halo = QPixmap(QSize(qCeil(2 * rh * d2), qCeil(2 * rh * d2)));
        m_halo.setDevicePixelRatio(d2);
        m_halo.fill(Qt::transparent);
        QPainter q(&m_halo);
        q.setRenderHint(QPainter::Antialiasing);
        QRadialGradient halo(QPointF(rh, rh), rh);
        halo.setColorAt(0, alpha(MENTHE, 0.10));
        halo.setColorAt(1, alpha(MENTHE, 0));
        q.setPen(Qt::NoPen);
        q.setBrush(halo);
        q.drawEllipse(QPointF(rh, rh), rh, rh);
    }
    p.save();
    p.setOpacity(sortieCubique(fCorps));
    p.drawPixmap(m_centre - QPointF(rh, rh), m_halo);
    p.restore();

    // pivot 3D (-70° -> 0°, avec un petit dépassement) + inclinaison vers le curseur
    const double pose = rebondDoux(sortieQuintique(fCorps) * 0.999 + 0.001);
    const double angleY = -70 * (1 - pose) + m_inclinaison.x() * 14;
    const double angleX = -m_inclinaison.y() * 10;
    const double echelle = 0.86 + 0.14 * pose;
    QTransform tr;
    tr.translate(m_centre.x(), m_centre.y() + (1 - sortieCubique(fCorps)) * 26 * m_s);
    tr.rotate(angleY, Qt::YAxis);
    tr.rotate(angleX, Qt::XAxis);
    tr.scale(echelle, echelle);
    tr.translate(-taille.width() / 2, -taille.height() / 2);
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);   // seulement pour le logo qui pivote
    p.setTransform(tr, false);
    p.setOpacity(sortieCubique(phase(t, t0, 0.45)));
    p.drawPixmap(QPointF(0, 0), logo);
    p.restore();
}

// 4. « Dar el san3aa » : les lettres montent une à une
void Intro::dessinerNom(QPainter &p, double t)
{
    const double t0 = tLogo() + (m_mode == Ouverture ? 1.2 : 0.55);
    if (t < t0) return;
    const QFont f = police(Design::TITRE_SERIF, 66 * m_s, true);
    const QFontMetricsF fm(f);
    const QString debut = "Dar el ", fin = "san3aa";
    const QString tout = debut + fin;
    const double largeur = fm.horizontalAdvance(tout);
    const QPointF decal(m_inclinaison.x() * 8 * m_s, m_inclinaison.y() * 5 * m_s);   // suit un peu le logo
    const double y = m_centre.y() + 214 * m_s + 78 * m_s + decal.y();
    double x = width() / 2.0 - largeur / 2 + decal.x();
    p.save();
    p.setFont(f);
    for (int i = 0; i < tout.size(); ++i) {
        const QString c = tout.mid(i, 1);
        const double a = sortieQuintique(phase(t, t0 + i * 0.045, 0.6));
        if (a > 0 && c != " ") {
            p.setOpacity(a);
            p.setPen(i < debut.size() ? PAPIER : MENTHE);
            p.drawText(QPointF(x, y + (1 - a) * 34 * m_s), c);
        }
        x += fm.horizontalAdvance(tout.left(i + 1)) - fm.horizontalAdvance(tout.left(i));
    }
    p.restore();
}

// 5. Le slogan arabe de la carte de visite, au-dessus d'une ligne de points de couture
void Intro::dessinerSlogan(QPainter &p, double t)
{
    const bool fermeture = m_mode == Fermeture;
    const double t0 = tLogo() + (fermeture ? 0.95 : 1.85);
    const double a = sortieCubique(phase(t, t0, 0.7));
    if (a <= 0) return;
    const double y = m_centre.y() + 214 * m_s + 78 * m_s + 64 * m_s;
    const QPointF decal(m_inclinaison.x() * 6 * m_s, m_inclinaison.y() * 4 * m_s);
    p.save();
    // ligne de points de couture qui part du centre
    const double l = 210 * m_s * sortieCubique(phase(t, t0 + 0.1, 0.8));
    QPen couture(alpha(MENTHE, 0.45), 1.6 * m_s, Qt::CustomDashLine, Qt::FlatCap);
    couture.setDashPattern({4, 3});
    p.setPen(couture);
    p.drawLine(QPointF(width() / 2.0 - l, y - 30 * m_s) + decal, QPointF(width() / 2.0 + l, y - 30 * m_s) + decal);
    // slogan
    p.setOpacity(a);
    p.setFont(police(Design::ARABE, 32 * m_s));
    p.setPen(ORANGE_CLAIR);
    const QString slogan = QString::fromUtf8("الصنعة عليك، والباقي علينا");
    p.drawText(QRectF(0, y - 18 * m_s + (1 - a) * 14 * m_s, width(), 46 * m_s).translated(decal), Qt::AlignCenter,
               slogan);
    // fermeture : « À bientôt »
    if (fermeture) {
        p.setFont(police(Design::ITALIQUE, 22 * m_s));
        p.setPen(alpha(MENTHE, 0.85));
        p.drawText(QRectF(0, y + 36 * m_s, width(), 34 * m_s).translated(decal), Qt::AlignCenter, Langue::tr("À bientôt."));
    }
    p.restore();
}

void Intro::dessinerEtat(QPainter &p, double t)
{
    if (m_mode != Ouverture || m_etatBase != 0) return;
    const double a = phase(t, 3.2, 0.6);
    if (a <= 0) return;
    p.save();
    p.setOpacity(a * 0.75);
    p.setFont(police(Design::TEXTE, 12 * qMax(0.9, m_s)));
    p.setPen(MENTHE);
    p.drawText(QRectF(0, height() - 70 * m_s, width(), 24), Qt::AlignCenter,
               Langue::tr("Base Oracle indisponible — démarrage en mode local"));
    p.restore();
}

void Intro::dessinerPasser(QPainter &p, double t)
{
    if (t < 0) return;
    const double a = phase(t, 0.9, 0.6);
    if (a <= 0) return;
    p.save();
    p.setOpacity(a * 0.55);
    QFont f = police(Design::TEXTE, 11 * qMax(0.9, m_s));
    f.setCapitalization(QFont::AllUppercase);
    f.setLetterSpacing(QFont::AbsoluteSpacing, 2.0);
    p.setFont(f);
    p.setPen(MENTHE);
    p.drawText(QRectF(0, 24 * m_s, width() - 36 * m_s, 20), Qt::AlignRight | Qt::AlignVCenter,
               Langue::tr("Cliquez pour passer"));
    p.restore();
}

// Sortie de l'ouverture : la vague crème (couleur des pages) monte avec son fil orange
void Intro::dessinerVague(QPainter &p, double sortie)
{
    if (sortie < 0) return;
    const double W = width(), H = height();
    const double f = entreeSortie(phase(sortie, 0, COUVERT));
    const double haut = H + 40 * m_s - f * (H + 160 * m_s);   // hauteur moyenne de la crête
    auto crete = [&](double x, double dec) {
        return haut + 28 * m_s * qSin(x / W * 2 * M_PI * 1.1 + sortie * 5 + dec) + 12 * m_s * qSin(x / W * 2 * M_PI * 2.3 - sortie * 3);
    };
    // une vague pétrole plus claire juste devant, puis la vague crème
    for (int couche = 0; couche < 2; ++couche) {
        const double d = couche == 0 ? -60 * m_s : 0;
        QPainterPath v(QPointF(-4, H + 4));
        for (double x = -4; x <= W + 8; x += 8) v.lineTo(x, crete(x, couche * 1.3) + d);
        v.lineTo(W + 8, H + 4);
        v.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(couche == 0 ? QColor("#0E6A72") : CREME);
        p.drawPath(v);
        if (couche == 1) {   // le fil orange sur la crête (comme le bas de la carte de visite)
            QPainterPath fil;
            for (double x = -4; x <= W + 8; x += 6) {
                const QPointF pt(x, crete(x, 1.3) - 5 * m_s);
                if (x <= -4) fil.moveTo(pt); else fil.lineTo(pt);
            }
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(ORANGE, 3 * m_s, Qt::SolidLine, Qt::RoundCap));
            p.drawPath(fil);
        }
    }
}
