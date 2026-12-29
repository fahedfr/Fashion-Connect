// =============================================================================
//  Module Design : barre de navigation du haut, bouton du thème et voile du thème (v45, lentille v46)
//  (voir navhaut.h)
// =============================================================================
#include "navhaut.h"
#include "design.h"
#include "parametres.h"   // ModeSombre : couleurs du mode sombre
#include "langue.h"       // noms des modules traduits (arabe, anglais)

#include <QEnterEvent>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSettings>
#include <QToolTip>
#include <QVariantAnimation>
#include <cmath>
#include <QtMath>

using namespace Design;

namespace {
const double HAUTEUR_PILULE = 46;   // pilule qui contient les modules
const double HAUTEUR_ELEMENT = 36;  // un module (et la pastille)
const double MARGE = 5;             // entre la pilule et les modules
const double ECART = 2;             // entre deux modules
const double ICONE = 17;
const double COMPACT = 40;          // largeur d'un module réduit à son icône
const double LARGEUR_MARQUE = 182;

double lerp(double a, double b, double t) { return a + (b - a) * t; }
double sortieQuint(double x) { return 1 - qPow(1 - borne(x), 5); }

QFont policeModule(bool gras)
{
    QFont f = police(gras ? GRAS : TEXTE, 13);
    if (!gras) f.setWeight(QFont::DemiBold);
    return f;
}

// couleurs (claires, ou du mode sombre)
QColor cFond() { return ModeSombre::actif() ? QColor("#0D3F43") : PETROLE; }   // v47 : la barre est la touche de couleur
QColor cPilule() { return ModeSombre::actif() ? QColor("#0A3236") : PETROLE_FONCE; }
QColor cBordPilule() { return QColor(196, 236, 226, 60); }
QColor cTexte() { return QColor(255, 253, 248, 210); }
QColor cTexteActif() { return ModeSombre::actif() ? ENCRE_FONCEE : PETROLE_FONCE; }
QColor cPastille() { return ModeSombre::actif() ? MENTHE : CREME; }
}   // namespace

// =============================================================================
//  NavHaut
// =============================================================================
NavHaut::NavHaut(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_logo = QPixmap(":/icons/embleme_clair.png");   // le « DS » du logo (menthe + orange)
    if (!m_logo.isNull())   // une seule fois : le logo à la taille du médaillon (net, sans recalcul)
        m_logo = m_logo.scaled(68, 68, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    m_anim = new QVariantAnimation(this);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    m_anim->setDuration(460);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_progres = v.toDouble();
        m_angle = lerp(m_angleDepart, m_ouvert ? 180 : 0, sortieQuint(m_progres));
        update();
    });

    m_animLentille = new QVariantAnimation(this);
    m_animLentille->setStartValue(0.0);
    m_animLentille->setEndValue(1.0);
    m_animLentille->setDuration(420);   // linéaire : les deux bords ont chacun leur courbe
    connect(m_animLentille, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        // v47 (vidéo « Glassy Sidebar ») : la lentille S'ÉTIRE comme une goutte : le bord du côté où
        // elle va part le premier, l'autre bord la rattrape ensuite
        const double t = v.toDouble();
        const QRectF &a = m_lentilleDepart, &b = m_lentilleCible;
        const bool versDroite = b.center().x() >= a.center().x();
        const double avant = sortieQuint(t / 0.62), arriere = sortieQuint((t - 0.2) / 0.8);
        const double e = 1 - qPow(1 - t, 3);
        const double g = lerp(a.left(), b.left(), versDroite ? arriere : avant);
        const double d = lerp(a.right(), b.right(), versDroite ? avant : arriere);
        const double h = lerp(a.top(), b.top(), e), bas = lerp(a.bottom(), b.bottom(), e);
        m_lentille = QRectF(g, h, qMax(0.0, d - g), qMax(0.0, bas - h));
        m_lentilleOpacite = lerp(m_opaciteDepart, m_opaciteCible, e);
        update();
    });
    m_ouvert = QSettings(QSettings::IniFormat, QSettings::UserScope, "DarElSan3aa", "affichage").value("menuOuvert", true).toBool();
    m_angle = m_angleDepart = m_ouvert ? 180 : 0;
}

// Bouton « < / > » au bout de la pilule : la barre se replie sur ses icônes ou s'ouvre en glissant
void NavHaut::basculerOuverture()
{
    m_depart = largeursCourantes();
    m_angleDepart = m_angle;
    m_ouvert = !m_ouvert;
    QSettings(QSettings::IniFormat, QSettings::UserScope, "DarElSan3aa", "affichage").setValue("menuOuvert", m_ouvert);
    m_ancien = m_actif;   // la pastille ne voyage pas : elle s'ouvre ou se replie avec son module
    m_cible = largeursCibles(m_actif);
    m_anim->stop();
    m_progres = 0.0;
    m_anim->start();
    viserLentille(-1);
}

QRectF NavHaut::rectBascule(const QVector<double> &largeurs) const
{
    const QRectF dernier = rectElement(largeurs, int(largeurs.size()) - 1);
    return QRectF(dernier.right() + ECART + 3, height() / 2.0 - 15, 30, 30);
}

// La lentille part de là où elle est (même au milieu d'un mouvement) : jamais de saut
void NavHaut::viserLentille(int index)
{
    m_lentilleDepart = m_lentille;
    m_opaciteDepart = m_lentilleOpacite;
    if (index >= 0) {
        m_lentilleCible = rectElement(largeursCourantes(), index);
        m_opaciteCible = 1.0;
        if (m_lentilleOpacite < 0.05) m_lentilleDepart = m_lentilleCible.adjusted(6, 4, -6, -4);   // apparaît sur place
    } else {
        m_lentilleCible = m_lentille.adjusted(4, 3, -4, -3);   // se resserre en s'effaçant
        m_opaciteCible = 0.0;
    }
    m_animLentille->stop();
    m_animLentille->start();
}

void NavHaut::setElements(const QVector<Element> &elements)
{
    m_elements = elements;
    m_actif = m_ancien = 0;
    m_cible = m_depart = largeursCibles(0);
    m_progres = 1.0;
    update();
}

int NavHaut::finMarque() const { return int(18 + LARGEUR_MARQUE); }

void NavHaut::relire()
{
    m_anim->stop();
    m_progres = 1.0;
    m_cible = m_depart = largeursCibles(m_actif);
    update();
}

void NavHaut::setZone(int x, int largeur)
{
    if (x == m_x && qMax(0, largeur) == m_largeur && !m_cible.isEmpty()) return;   // rien ne change : le glissement continue
    m_x = x;
    m_largeur = qMax(0, largeur);
    m_anim->stop();
    m_progres = 1.0;
    m_cible = m_depart = largeursCibles(m_actif);
    update();
}

double NavHaut::largeurPleine(int i) const
{
    const QFontMetricsF fm(policeModule(true));
    return 12 + ICONE + 7 + fm.horizontalAdvance(Langue::tr(m_elements[i].texte)) + 14;
}

bool NavHaut::compact() const
{
    double total = 2 * MARGE + 36;   // + le bouton « < / > »
    for (int i = 0; i < m_elements.size(); ++i) total += largeurPleine(i) + ECART;
    return total > m_largeur;
}

QVector<double> NavHaut::largeursCibles(int actif) const
{
    QVector<double> l(m_elements.size());
    const bool c = compact();
    for (int i = 0; i < l.size(); ++i)   // repliée : rien que les icônes
        l[i] = m_ouvert && (!c || i == actif) ? largeurPleine(i) : COMPACT;
    return l;
}

QVector<double> NavHaut::largeursCourantes() const
{
    if (m_depart.size() != m_cible.size()) return m_cible;
    const double e = sortieQuint(m_progres);
    QVector<double> l(m_cible.size());
    for (int i = 0; i < l.size(); ++i) l[i] = lerp(m_depart[i], m_cible[i], e);
    return l;
}

QRectF NavHaut::rectElement(const QVector<double> &largeurs, int i) const
{
    double x = m_x + MARGE;
    for (int k = 0; k < i && k < largeurs.size(); ++k) x += largeurs[k] + ECART;
    const double w = i < largeurs.size() ? largeurs[i] : COMPACT;
    return QRectF(x, (height() - HAUTEUR_ELEMENT) / 2.0, w, HAUTEUR_ELEMENT);
}

int NavHaut::elementSous(const QPointF &pos) const
{
    const QVector<double> l = largeursCourantes();
    for (int i = 0; i < m_elements.size(); ++i)
        if (rectElement(l, i).adjusted(-1, -4, 1, 4).contains(pos)) return i;
    if (!m_elements.isEmpty() && rectBascule(l).adjusted(-3, -6, 3, 6).contains(pos)) return -3;   // ouvrir / replier
    if (QRectF(18, 0, LARGEUR_MARQUE, height()).contains(pos)) return -2;   // la marque : retour à l'accueil
    return -1;
}

void NavHaut::activer(int index, bool anime)
{
    if (index < 0 || index >= m_elements.size()) return;
    const QVector<double> maintenant = largeursCourantes();
    // pastille actuelle (même au milieu d'un glissement) : point de départ du nouveau glissement
    m_depart = maintenant;
    m_ancien = m_actif;
    m_actif = index;
    m_cible = largeursCibles(index);
    m_anim->stop();
    if (!anime || !isVisible() || m_ancien == m_actif) {
        m_progres = 1.0;
        m_depart = m_cible;
        m_ancien = m_actif;
        update();
        return;
    }
    m_progres = 0.0;
    m_anim->start();
}

void NavHaut::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setLayoutDirection(Qt::LeftToRight);   // les places sont calculées de gauche à droite, même en arabe
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), cFond());
    p.setPen(QPen(ORANGE, 2));   // fil orange sous la barre
    p.drawLine(QPointF(0, height() - 1), QPointF(width(), height() - 1));

    // ---- marque : médaillon + nom ----
    {
        const QRectF med(18, (height() - 42) / 2.0, 42, 42);
        p.setPen(Qt::NoPen);
        p.setBrush(PETROLE_FONCE);
        p.drawEllipse(med);
        p.setPen(QPen(ORANGE, 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(med.adjusted(-2.5, -2.5, 2.5, 2.5));
        if (!m_logo.isNull()) {
            const QSizeF t = QSizeF(m_logo.size()) / m_logo.devicePixelRatioF() * (32.0 / 68.0);
            const QRectF r(med.center().x() - t.width() / 2, med.center().y() - t.height() / 2, t.width(), t.height());
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawPixmap(r, m_logo, m_logo.rect());
        }
        p.setPen(PAPIER);
        p.setFont(police(TITRE, 17));
        p.drawText(QRectF(med.right() + 12, med.top() - 1, 140, 24), Qt::AlignLeft | Qt::AlignVCenter, "Dar el San3aa");
        p.setPen(MENTHE);
        p.setFont(police(TEXTE, 10.5, 104));
        p.drawText(QRectF(med.right() + 12, med.top() + 22, 150, 18), Qt::AlignLeft | Qt::AlignVCenter,
                   Langue::tr("Atelier de confection"));
    }
    if (m_elements.isEmpty()) return;

    // ---- pilule des modules ----
    const QVector<double> l = largeursCourantes();
    const QRectF bascule = rectBascule(l);
    const QRectF pilule(m_x, (height() - HAUTEUR_PILULE) / 2.0, bascule.right() + MARGE + 3 - m_x, HAUTEUR_PILULE);
    p.setPen(QPen(cBordPilule(), 1));
    p.setBrush(cPilule());
    p.drawRoundedRect(pilule, HAUTEUR_PILULE / 2, HAUTEUR_PILULE / 2);
    // pilule de verre : un reflet clair sur le haut
    p.setPen(QPen(QColor(255, 255, 255, 46), 1.2, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(pilule.left() + 22, pilule.top() + 1.6), QPointF(pilule.right() - 22, pilule.top() + 1.6));
    // bouton « < / > » : la flèche tourne quand la barre s'ouvre ou se replie
    {
        const bool survole = m_survol == -3;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, survole ? 60 : 30));
        p.drawEllipse(bascule);
        p.save();
        p.translate(bascule.center());
        p.rotate(m_angle);
        p.setPen(QPen(PAPIER, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF({QPointF(-2.5, -5), QPointF(2.5, 0), QPointF(-2.5, 5)}));
        p.restore();
    }

    // ---- lentille de verre (survol) : elle glisse de module en module et penche vers la souris ----
    if (m_lentilleOpacite > 0.01 && !m_lentille.isEmpty()) {
        QRectF r = m_lentille;
        if (r.contains(QPointF(m_curseurX, r.center().y())))   // petit aimant : 3 px vers le curseur
            r.translate(qBound(-3.0, (m_curseurX - r.center().x()) * 0.08, 3.0), 0);
        const double o = m_lentilleOpacite;
        // verre : blanc transparent, bord clair, reflet en haut et ombre douce en bas
        p.setPen(QPen(QColor(255, 255, 255, int(85 * o)), 1));
        p.setBrush(QColor(255, 255, 255, int(38 * o)));
        p.drawRoundedRect(r, HAUTEUR_ELEMENT / 2, HAUTEUR_ELEMENT / 2);
        p.setPen(QPen(QColor(255, 255, 255, int(160 * o)), 1.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(r.left() + r.height() / 2, r.top() + 1.6), QPointF(r.right() - r.height() / 2, r.top() + 1.6));
        p.setPen(QPen(QColor(8, 60, 64, int(80 * o)), 1.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(r.left() + r.height() / 2, r.bottom() - 1.2), QPointF(r.right() - r.height() / 2, r.bottom() - 1.2));
    }

    // ---- pastille : elle s'étire (bord avant en premier, bord arrière ensuite) ----
    QRectF pastille = rectElement(l, m_actif);
    if (m_progres < 1.0 && m_ancien != m_actif) {
        const QRectF a = rectElement(m_depart, m_ancien), b = rectElement(m_cible, m_actif);
        const bool versDroite = b.center().x() > a.center().x();
        const double avant = sortieQuint(m_progres / 0.78);
        const double arriere = sortieQuint((m_progres - 0.16) / 0.84);
        const double gauche = lerp(a.left(), b.left(), versDroite ? arriere : avant);
        const double droite = lerp(a.right(), b.right(), versDroite ? avant : arriere);
        pastille = QRectF(gauche, b.top(), droite - gauche, b.height());
    }
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(8, 60, 64, 70));   // petite ombre sous la pastille
    p.drawRoundedRect(pastille.translated(0, 2), HAUTEUR_ELEMENT / 2, HAUTEUR_ELEMENT / 2);
    p.setBrush(cPastille());
    p.drawRoundedRect(pastille, HAUTEUR_ELEMENT / 2, HAUTEUR_ELEMENT / 2);

    // ---- modules : icône + nom (le nom s'efface quand le module se réduit) ----
    for (int i = 0; i < m_elements.size(); ++i) {
        const QRectF r = rectElement(l, i);
        const bool dedans = pastille.intersects(r) && (i == m_actif || pastille.contains(r.center()));
        const QColor c = dedans ? cTexteActif() : (i == m_survol ? PAPIER : cTexte());
        const double pleine = largeurPleine(i);
        const double ouverture = borne((r.width() - COMPACT) / qMax(1.0, pleine - COMPACT));
        const double xIcone = lerp(r.left() + (COMPACT - ICONE) / 2, r.left() + 12, ouverture);
        icone(p, m_elements[i].icone, QRectF(xIcone, r.center().y() - ICONE / 2, ICONE, ICONE), c, 1.9);
        if (ouverture > 0.02) {
            p.save();
            p.setClipRect(r.adjusted(0, 0, -6, 0));
            QColor ct = c;
            ct.setAlphaF(ouverture * ouverture);
            p.setPen(ct);
            p.setFont(policeModule(i == m_actif));
            p.drawText(QRectF(xIcone + ICONE + 7, r.top(), 200, r.height()), Qt::AlignLeft | Qt::AlignVCenter,
                       Langue::tr(m_elements[i].texte));
            p.restore();
        }
    }
}

void NavHaut::mouseMoveEvent(QMouseEvent *e)
{
    const int s = elementSous(e->position());
    const int survol = s >= 0 || s == -3 ? s : -1;
    setCursor(s == -1 ? Qt::ArrowCursor : Qt::PointingHandCursor);
    m_curseurX = e->position().x();
    if (survol == m_survol && m_lentilleOpacite > 0.01) update();   // l'aimant suit la souris
    if (survol != m_survol) {
        m_survol = survol;
        viserLentille(survol >= 0 && survol != m_actif ? survol : -1);
        // module réduit à son icône : son nom en infobulle
        const QVector<double> l = largeursCourantes();
        if (survol >= 0 && rectElement(l, survol).width() < largeurPleine(survol) - 2)
            QToolTip::showText(mapToGlobal(rectElement(l, survol).bottomLeft().toPoint() + QPoint(0, 10)),
                               Langue::tr(m_elements[survol].texte), this);
        else if (survol == -3)
            QToolTip::showText(mapToGlobal(rectBascule(l).bottomLeft().toPoint() + QPoint(0, 10)),
                               Langue::tr(m_ouvert ? "Replier le menu" : "Ouvrir le menu"), this);
        else
            QToolTip::hideText();
        update();
    }
}

void NavHaut::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton) return;
    int s = elementSous(e->position());
    if (s == -3) { basculerOuverture(); return; }
    if (s == -2) s = 0;   // la marque ramène à l'accueil
    if (s >= 0) viserLentille(-1);   // la pastille prend le relais de la lentille
    if (s >= 0 && clic) clic(s);
}

void NavHaut::leaveEvent(QEvent *)
{
    m_survol = -1;
    viserLentille(-1);
    QToolTip::hideText();
    update();
}

// =============================================================================
//  BoutonTheme : lune (passer en sombre) <-> soleil (passer en clair)
// =============================================================================
BoutonTheme::BoutonTheme(QWidget *parent) : QWidget(parent)
{
    setFixedSize(72, 38);   // v48 : pilule
    setCursor(Qt::PointingHandCursor);
    setToolTip("Mode sombre");
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(560);
    {
        QEasingCurve c(QEasingCurve::OutBack);
        c.setOvershoot(1.4);
        m_anim->setEasingCurve(c);
    }
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_etat = v.toDouble();
        update();
    });
    m_etat = ModeSombre::actif() ? 1 : 0;
}

void BoutonTheme::synchroniser(bool anime)
{
    const double cible = ModeSombre::actif() ? 1 : 0;
    setToolTip(ModeSombre::actif() ? "Mode clair" : "Mode sombre");
    m_anim->stop();
    if (!anime) { m_etat = cible; update(); return; }
    m_anim->setStartValue(m_etat);
    m_anim->setEndValue(cible);
    m_anim->start();
}

// v48 : interrupteur en pilule (reel « Lunar / Solar ») : en clair, un soleil orange à gauche sur
// fond crème ; en sombre, une lune à droite sur fond nuit avec des étoiles. La boule glisse en
// s'étirant comme une goutte, puis le nouveau thème s'étend en cercle depuis elle (VoileTheme).
static QColor melange(const QColor &a, const QColor &b, double t)
{
    t = qBound(0.0, t, 1.0);
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t, a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

QPointF BoutonTheme::centreBoule(double e) const
{
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    const double d = r.height() - 6;
    return QPointF(lerp(r.left() + 3 + d / 2, r.right() - 3 - d / 2, e), r.center().y());
}

void BoutonTheme::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setLayoutDirection(Qt::LeftToRight);   // les places sont calculées de gauche à droite, même en arabe
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    const double e = m_etat;                 // peut dépasser 0..1 (OutBack) : petit rebond au bout
    const double eb = borne(e);
    const double rayonPiste = r.height() / 2;

    // piste : crème -> nuit
    const QColor fondClair = m_survol ? QColor("#FFFDF8") : CREME, fondSombre = m_survol ? QColor("#0F4448") : QColor("#0A3236");
    p.setPen(QPen(melange(QColor(255, 255, 255, 140), QColor("#1D5A5F"), eb), 1));
    p.setBrush(melange(fondClair, fondSombre, eb));
    p.drawRoundedRect(r, rayonPiste, rayonPiste);

    // étoiles (sombre) à gauche, petits nuages (clair) à droite
    p.setPen(Qt::NoPen);
    if (eb > 0.05) {
        p.setBrush(alpha(CREME, eb));
        const QPointF etoiles[] = {{r.left() + 12, r.top() + 10}, {r.left() + 21, r.top() + 22}, {r.left() + 30, r.top() + 12},
                                   {r.left() + 14, r.top() + 27}};
        const double tailles[] = {1.6, 1.2, 1.0, 0.9};
        for (int k = 0; k < 4; ++k) p.drawEllipse(etoiles[k] + QPointF(0, (1 - eb) * 6), tailles[k] * (0.6 + 0.4 * eb), tailles[k] * (0.6 + 0.4 * eb));
    }
    if (eb < 0.95) {
        p.setBrush(alpha(QColor("#C4ECE2"), 1 - eb));
        const double dy = eb * 6;
        p.drawEllipse(QPointF(r.right() - 22, r.center().y() + 3 + dy), 6, 4.2);
        p.drawEllipse(QPointF(r.right() - 15, r.center().y() + 1 + dy), 5, 5);
        p.drawEllipse(QPointF(r.right() - 10, r.center().y() + 4 + dy), 4, 3.2);
    }

    // la boule : s'étire pendant le trajet (goutte), revient ronde au bout
    const double d = r.height() - 6;
    const double etire = 14 * std::sin(M_PI * eb);
    const QPointF c = centreBoule(e);
    const QRectF boule(c.x() - d / 2 - etire / 2, c.y() - d / 2 + etire * 0.08, d + etire, d - etire * 0.16);
    p.setBrush(QColor(0, 0, 0, 40));
    p.drawRoundedRect(boule.translated(0, 1.5), boule.height() / 2, boule.height() / 2);
    const QColor soleil = ORANGE, lune = QColor("#F3EDE3");
    p.setBrush(melange(soleil, lune, eb));
    p.drawRoundedRect(boule, boule.height() / 2, boule.height() / 2);

    p.save();
    p.translate(c);
    if (eb < 0.6) {   // rayons du soleil : rentrent dans la boule quand elle part
        const double v = 1 - eb / 0.6;
        p.setPen(QPen(alpha(QColor("#FFFDF8"), v), 1.6, Qt::SolidLine, Qt::RoundCap));
        p.rotate(eb * 90);
        for (int k = 0; k < 8; ++k) {
            p.save();
            p.rotate(k * 45);
            p.drawLine(QPointF(0, -4.8), QPointF(0, -4.8 - 2.6 * v));
            p.restore();
        }
        p.setPen(Qt::NoPen);
        p.setBrush(alpha(QColor("#FFFDF8"), v));
        p.drawEllipse(QPointF(0, 0), 3.2, 3.2);
    }
    if (eb > 0.4) {   // cratères de la lune
        const double v = (eb - 0.4) / 0.6;
        p.setPen(Qt::NoPen);
        p.setBrush(alpha(QColor("#C9BFAE"), v));
        p.drawEllipse(QPointF(-3.5, -3), 3, 3);
        p.drawEllipse(QPointF(4, 2), 2.2, 2.2);
        p.drawEllipse(QPointF(-1.5, 5), 1.5, 1.5);
    }
    p.restore();
}

void BoutonTheme::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && clic) clic();
}

void BoutonTheme::enterEvent(QEnterEvent *) { m_survol = true; update(); }
void BoutonTheme::leaveEvent(QEvent *) { m_survol = false; update(); }

// =============================================================================
//  VoileTheme : « dark mode wipe »
// =============================================================================
VoileTheme::VoileTheme(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    hide();
    m_anim = new QVariantAnimation(this);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    m_anim->setDuration(720);
    m_anim->setEasingCurve(QEasingCurve::InOutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_rayon = v.toDouble() * m_rayonMax;
        update();
    });
    connect(m_anim, &QVariantAnimation::finished, this, [this] {
        hide();
        m_ancienne = QPixmap();   // la photo n'est gardée que pendant l'animation
    });
}

void VoileTheme::couvrir(const QPixmap &ancienne)
{
    m_anim->stop();
    m_ancienne = ancienne;
    m_rayon = 0;
    setGeometry(parentWidget()->rect());
    show();
    raise();
    repaint();
}

void VoileTheme::ouvrir(const QPointF &centre)
{
    m_centre = centre;
    double m = 0;
    for (const QPointF &coin : {QPointF(0, 0), QPointF(width(), 0), QPointF(0, height()), QPointF(width(), height())})
        m = qMax(m, QLineF(centre, coin).length());
    m_rayonMax = m + 4;
    raise();
    m_anim->start();
}

void VoileTheme::paintEvent(QPaintEvent *)
{
    if (m_ancienne.isNull()) return;
    QPainter p(this);
    p.setLayoutDirection(Qt::LeftToRight);   // les places sont calculées de gauche à droite, même en arabe
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath reste;
    reste.addRect(rect());
    QPainterPath trou;
    trou.addEllipse(m_centre, m_rayon, m_rayon);
    p.setClipPath(reste.subtracted(trou));
    p.drawPixmap(rect(), m_ancienne);
    // bord du cercle : un fil orange très fin (rappel de la couture)
    if (m_rayon > 1) {
        p.setClipping(false);
        p.setPen(QPen(alpha(ORANGE, 0.55), 1.4));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(m_centre, m_rayon, m_rayon);
    }
}
