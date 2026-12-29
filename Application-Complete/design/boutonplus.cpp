// Module Design : bouton « + » flottant et ses actions (voir boutonplus.h)
#include "boutonplus.h"
#include "design.h"
#include "langue.h"
#include "parametres.h"   // ModeSombre

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QVariantAnimation>
#include <QtMath>

using namespace Design;

namespace {
constexpr double H = 46, ECART = 9, ECART_PART = 20;   // une pastille, l'écart entre deux, l'écart avant « Ma liste »
constexpr double ROND = 32;                            // rond de l'icône
constexpr double OMBRE = 14;                           // place de l'ombre autour des pastilles
constexpr double HAUT = 22;                            // fil visible sous le bouton
constexpr double DECALAGE = 38, ARRIVEE = 260;         // ms : entre deux pastilles, arrivée d'une pastille

QFont policeAction()
{
    QFont f = police(TEXTE, 14);
    f.setWeight(QFont::DemiBold);
    return f;
}
}

// -----------------------------------------------------------------------------
//  Le rond « + »
// -----------------------------------------------------------------------------
BoutonPlus::BoutonPlus(QWidget *parent, QWidget *hote) : QWidget(parent)
{
    setFixedSize(40, 40);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setAccessibleName("Créer");
    m_fil = new FilActions(hote, this);
    m_attenteOuvrir.setSingleShot(true);
    m_attenteOuvrir.setInterval(70);      // un simple passage de souris n'ouvre rien
    m_attenteFermer.setSingleShot(true);
    m_attenteFermer.setInterval(260);     // le temps de descendre du bouton aux pastilles
    connect(&m_attenteOuvrir, &QTimer::timeout, this, [this] { ouvrir(); });
    connect(&m_attenteFermer, &QTimer::timeout, this, [this] { fermer(); });
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(220);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_t = v.toDouble();
        update();
    });
}

void BoutonPlus::ouvrir(bool clavier)
{
    m_attenteOuvrir.stop();
    m_attenteFermer.stop();
    if (m_ouvert || !actions) return;
    const QList<ActionPlus> liste = actions();
    if (liste.isEmpty()) return;
    m_ouvert = true;
    m_depuis.start();
    m_fil->montrer(liste);
    if (clavier) m_fil->viser(0);
    m_anim->stop();
    m_anim->setStartValue(m_t);
    m_anim->setEndValue(1.0);
    m_anim->start();
}

void BoutonPlus::fermer()
{
    m_attenteOuvrir.stop();
    m_attenteFermer.stop();
    if (!m_ouvert) return;
    m_ouvert = false;
    m_fil->cacher();
    m_anim->stop();
    m_anim->setStartValue(m_t);
    m_anim->setEndValue(0.0);
    m_anim->start();
}

void BoutonPlus::lancer(int i)
{
    const QList<ActionPlus> liste = actions ? actions() : QList<ActionPlus>();
    fermer();
    if (i < 0 || i >= liste.size() || !liste[i].action) return;
    QTimer::singleShot(0, window(), liste[i].action);   // après la fermeture : l'action peut ouvrir une fenêtre
}

void BoutonPlus::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(hasFocus() ? QPen(PAPIER, 2) : QPen(Qt::NoPen));
    p.setBrush(m_survol || m_ouvert ? PAPIER : MENTHE);   // menthe : à part des boutons crème et de l'orange « Déconnexion »
    p.drawEllipse(hasFocus() ? r.adjusted(1, 1, -1, -1) : r);
    p.translate(r.center());
    p.rotate(45 * m_t);
    p.setPen(QPen(NUIT, 2.6, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(-7, 0), QPointF(7, 0));
    p.drawLine(QPointF(0, -7), QPointF(0, 7));
}

void BoutonPlus::enterEvent(QEnterEvent *)
{
    m_survol = true;
    m_attenteFermer.stop();
    if (!m_ouvert) m_attenteOuvrir.start();
    update();
}

void BoutonPlus::leaveEvent(QEvent *)
{
    m_survol = false;
    m_attenteOuvrir.stop();
    if (m_ouvert) m_attenteFermer.start();
    update();
}

void BoutonPlus::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton) return;
    if (!m_ouvert) ouvrir();
    else if (m_depuis.elapsed() > 600) fermer();   // sinon : il vient de s'ouvrir au survol, on le laisse
}

void BoutonPlus::keyPressEvent(QKeyEvent *e)
{
    const int k = e->key();
    if (!m_ouvert) {
        if (k == Qt::Key_Return || k == Qt::Key_Enter || k == Qt::Key_Space || k == Qt::Key_Down) ouvrir(true);
        else QWidget::keyPressEvent(e);
        return;
    }
    const int n = m_fil->nombre(), i = m_fil->vise();
    if (k == Qt::Key_Down) m_fil->viser((i + 1) % n);
    else if (k == Qt::Key_Up) m_fil->viser(i <= 0 ? n - 1 : i - 1);
    else if (k == Qt::Key_Escape) fermer();
    else if ((k == Qt::Key_Return || k == Qt::Key_Enter || k == Qt::Key_Space) && i >= 0) lancer(i);
    else QWidget::keyPressEvent(e);
}

void BoutonPlus::focusOutEvent(QFocusEvent *e)
{
    if (!m_survol) fermer();
    QWidget::focusOutEvent(e);
}

void BoutonPlus::hideEvent(QHideEvent *)
{
    fermer();
}

// -----------------------------------------------------------------------------
//  Les pastilles accrochées au fil
// -----------------------------------------------------------------------------
FilActions::FilActions(QWidget *hote, BoutonPlus *bouton) : QWidget(hote), m_bouton(bouton)
{
    setMouseTracking(true);
    hide();
    m_anim = new QVariantAnimation(this);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        if (m_ferme) m_opacite = v.toDouble();
        else m_t = v.toDouble();
        update();
    });
    connect(m_anim, &QVariantAnimation::finished, this, [this] { if (m_ferme) hide(); });
}

void FilActions::montrer(const QList<ActionPlus> &liste)
{
    m_pastilles.clear();
    m_vise = -1;
    const QFontMetricsF fm(policeAction());
    double texte = 0;
    for (const ActionPlus &a : liste)
        texte = qMax(texte, fm.horizontalAdvance(Langue::tr(a.texte)) + (a.nombre > 0 ? 34 : 0));
    const double largeur = 18 + texte + 14 + ROND + 7;
    double y = HAUT;
    for (const ActionPlus &a : liste) {
        if (a.aPart && !m_pastilles.isEmpty()) y += ECART_PART - ECART;
        m_pastilles << Pastille{a, QRectF(OMBRE, y, largeur, H), {}, {}};
        y += H + ECART;
    }
    for (Pastille &p : m_pastilles) {
        p.normale = dessiner(p, false);
        p.survolee = dessiner(p, true);
    }
    // les icônes sont exactement sous le « + »
    const QPoint bas = m_bouton->mapTo(parentWidget(), QPoint(m_bouton->width() / 2, m_bouton->height()));
    const double centreIcone = OMBRE + largeur - 7 - ROND / 2;
    setGeometry(qRound(bas.x() - centreIcone), bas.y(), qCeil(largeur + 2 * OMBRE), qCeil(y - ECART + OMBRE + 4));
    m_ferme = false;
    m_opacite = 1;
    m_t = 0;
    raise();
    show();
    const double fin = ARRIVEE + DECALAGE * m_pastilles.size();
    m_anim->stop();
    m_anim->setEasingCurve(QEasingCurve::Linear);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(fin);
    m_anim->setDuration(int(fin));
    m_anim->start();
}

void FilActions::cacher()
{
    if (!isVisible()) return;
    m_anim->stop();
    m_ferme = true;
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    m_anim->setStartValue(m_opacite);
    m_anim->setEndValue(0.0);
    m_anim->setDuration(130);
    m_anim->start();
}

void FilActions::viser(int i)
{
    if (i == m_vise) return;
    m_vise = i;
    update();
}

int FilActions::sous(const QPointF &p) const
{
    for (int i = 0; i < m_pastilles.size(); ++i)
        if (m_pastilles[i].r.adjusted(0, -ECART / 2, 0, ECART / 2).contains(p)) return i;
    return -1;
}

QPixmap FilActions::dessiner(const Pastille &pa, bool survol) const
{
    const double dpr = devicePixelRatioF(), l = pa.r.width();
    QPixmap px(qCeil((l + 2 * OMBRE) * dpr), qCeil((H + 2 * OMBRE) * dpr));
    px.setDevicePixelRatio(dpr);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.translate(OMBRE, OMBRE);
    const bool nuit = ModeSombre::actif();
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(10, 45, 48, nuit ? 20 : 6));
    for (int i = 0; i < 9; ++i) {
        const double e = i * 1.25;
        p.drawRoundedRect(QRectF(-e, 3 - e, l + 2 * e, H + 2 * e), H / 2 + e, H / 2 + e);
    }
    const QColor papier = nuit ? QColor("#123F43") : PAPIER, papierVise = nuit ? QColor("#1B565B") : MENTHE;
    p.setPen(QPen(nuit ? QColor("#2A6A6F") : TRAIT, 1));
    p.setBrush(survol ? papierVise : papier);
    p.drawRoundedRect(QRectF(0.5, 0.5, l - 1, H - 1), H / 2 - 0.5, H / 2 - 0.5);

    const QRectF rond(l - 7 - ROND, (H - ROND) / 2, ROND, ROND);
    p.setPen(Qt::NoPen);
    p.setBrush(pa.a.couleur);
    p.drawEllipse(rond);
    icone(p, pa.a.icone, rond.adjusted(7.5, 7.5, -7.5, -7.5), PAPIER, 2.2);

    QRectF zone(18, 0, rond.left() - 14 - 18, H);
    if (pa.a.nombre > 0) {   // combien il en reste
        const QString n = pa.a.nombre > 99 ? QString("99+") : QString::number(pa.a.nombre);
        QFont f = police(GRAS, 11);
        const double ln = qMax(20.0, QFontMetricsF(f).horizontalAdvance(n) + 11);
        const QRectF c(zone.right() - ln + 4, (H - 20) / 2, ln, 20);
        p.setBrush(ORANGE_FONCE);
        p.drawRoundedRect(c, 10, 10);
        p.setPen(Qt::white);
        p.setFont(f);
        p.drawText(c, Qt::AlignCenter, n);
        zone.setRight(c.left() - 6);
    }
    p.setFont(policeAction());
    p.setPen(nuit ? QColor("#EAF4F1") : ENCRE);
    p.drawText(zone, Qt::AlignRight | Qt::AlignAbsolute | Qt::AlignVCenter, Langue::tr(pa.a.texte));
    return px;
}

void FilActions::paintEvent(QPaintEvent *)
{
    if (m_pastilles.isEmpty()) return;
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.setOpacity(m_opacite);
    // le fil : cousu en pointillés orange, il se déroule devant les pastilles
    const double x = m_pastilles[0].r.right() - 7 - ROND / 2;
    const double bas = m_pastilles.last().r.center().y();
    const double u = sortieCubique(qBound(0.0, m_t / (ARRIVEE + DECALAGE * m_pastilles.size()) * 1.25, 1.0));
    p.setPen(QPen(ORANGE, 2.2, Qt::CustomDashLine, Qt::RoundCap));
    QPen fil = p.pen();
    fil.setDashPattern({2.6, 2.4});
    p.setPen(fil);
    p.drawLine(QPointF(x, 1), QPointF(x, 1 + (bas - 1) * u));
    for (int i = 0; i < m_pastilles.size(); ++i) {
        const Pastille &pa = m_pastilles[i];
        const double k = sortieCubique(qBound(0.0, (m_t - i * DECALAGE) / ARRIVEE, 1.0));
        if (k <= 0) continue;
        p.setOpacity(m_opacite * k);
        p.drawPixmap(QPointF(pa.r.left() - OMBRE, pa.r.top() - OMBRE - (1 - k) * 16), i == m_vise ? pa.survolee : pa.normale);
    }
}

void FilActions::mouseMoveEvent(QMouseEvent *e)
{
    const int i = m_ferme ? -1 : sous(e->position());
    viser(i);
    setCursor(i >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

void FilActions::mousePressEvent(QMouseEvent *e)
{
    if (sous(e->position()) < 0) m_bouton->fermer();
}

void FilActions::mouseReleaseEvent(QMouseEvent *e)
{
    const int i = sous(e->position());
    if (e->button() == Qt::LeftButton && i >= 0 && !m_ferme) m_bouton->lancer(i);
}

void FilActions::enterEvent(QEnterEvent *)
{
    m_bouton->m_attenteFermer.stop();
}

void FilActions::leaveEvent(QEvent *)
{
    viser(-1);
    if (m_bouton->m_ouvert) m_bouton->m_attenteFermer.start();
}
