// v48 : recherche élastique de la barre du haut (voir rechercheelastique.h)
#include "rechercheelastique.h"
#include "design.h"
#include "langue.h"
#include "parametres.h"   // ModeSombre

#include <QEasingCurve>
#include <QEvent>
#include <QFocusEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QVariantAnimation>

namespace {
const int ROND = 38;    // diamètre replié (= hauteur du champ)
const int LOUPE = 18;   // taille du dessin de la loupe

QPixmap loupe()
{
    QPixmap px(2 * LOUPE, 2 * LOUPE);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#13878A"), 3.2, Qt::SolidLine, Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QPointF(15.8, 15.8), 8.5, 8.5);   // rond + manche : centrés dans l'image
    p.drawLine(QPointF(22.3, 22.3), QPointF(28.8, 28.8));
    p.end();
    px.setDevicePixelRatio(2);
    return px;
}
}

// -----------------------------------------------------------------------------
BulleResultats::BulleResultats(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_TranslucentBackground);
    hide();
    m_anim = new QVariantAnimation(this);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_t = v.toDouble();
        update();
    });
    connect(m_anim, &QVariantAnimation::finished, this, [this] { if (m_t <= 0.01) hide(); });
}

void BulleResultats::montrer(int nombre, const QPoint &centreHaut)
{
    if (nombre < 0) { cacher(); return; }
    const bool change = nombre != m_nombre;
    m_nombre = nombre;
    resize(190, 46);
    move(centreHaut.x() - width() / 2, centreHaut.y());
    raise();
    if (!isVisible() || m_t < 0.5) {   // apparition : la bulle sort du champ en rebondissant
        show();
        m_anim->stop();
        m_anim->setDuration(480);
        QEasingCurve c(QEasingCurve::OutBack);
        c.setOvershoot(2.2);
        m_anim->setEasingCurve(c);
        m_anim->setStartValue(m_t);
        m_anim->setEndValue(1.0);
        m_anim->start();
    } else if (change) {               // nouveau nombre : petit « pouls »
        m_anim->stop();
        m_anim->setDuration(320);
        QEasingCurve c(QEasingCurve::OutBack);
        c.setOvershoot(3.0);
        m_anim->setEasingCurve(c);
        m_anim->setStartValue(0.82);
        m_anim->setEndValue(1.0);
        m_anim->start();
    }
    update();
}

void BulleResultats::cacher()
{
    if (!isVisible()) return;
    m_anim->stop();
    m_anim->setDuration(180);
    m_anim->setEasingCurve(QEasingCurve::InCubic);
    m_anim->setStartValue(m_t);
    m_anim->setEndValue(0.0);
    m_anim->start();
}

void BulleResultats::paintEvent(QPaintEvent *)
{
    if (m_t <= 0.01) return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QString texte = m_nombre == 0 ? Langue::tr("Aucun résultat")
                        : m_nombre == 1 ? Langue::tr("1 résultat")
                                        : QString::number(m_nombre) + " " + Langue::tr("résultats");
    QFont f = Design::police(Design::GRAS, 12);
    p.setFont(f);
    const double l = QFontMetricsF(f).horizontalAdvance(texte) + 40;
    const double t = qMax(0.0, m_t);
    // grandit depuis la pointe (en haut au centre), un peu plus large que haute (élastique)
    p.translate(width() / 2.0, 2);
    p.scale(qMin(1.25, 0.55 + 0.45 * t), qMin(1.3, t));
    p.setOpacity(qBound(0.0, t * 1.6, 1.0));
    const QRectF bulle(-l / 2, 6, l, 30);
    QPainterPath chemin;
    chemin.addRoundedRect(bulle, 15, 15);
    QPainterPath pointe;
    pointe.moveTo(-6, 6.5);
    pointe.lineTo(0, 0);
    pointe.lineTo(6, 6.5);
    pointe.closeSubpath();
    const QColor fond = m_nombre == 0 ? Design::ORANGE : (ModeSombre::actif() ? QColor("#1DA19F") : Design::PETROLE);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 30));
    p.drawRoundedRect(bulle.translated(0, 2), 15, 15);
    p.setBrush(fond);
    p.drawPath(chemin.united(pointe));
    // petite coche (trouvé) ou trait (rien) dans un rond crème
    const QPointF c(bulle.left() + 16, bulle.center().y());
    p.setBrush(QColor("#FFFDF8"));
    p.drawEllipse(c, 8, 8);
    p.setPen(QPen(fond, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (m_nombre == 0) p.drawLine(c + QPointF(-3.5, 0), c + QPointF(3.5, 0));
    else {
        QPainterPath coche;
        coche.moveTo(c + QPointF(-3.8, 0.2));
        coche.lineTo(c + QPointF(-1.0, 3.0));
        coche.lineTo(c + QPointF(4.0, -2.8));
        p.setBrush(Qt::NoBrush);
        p.drawPath(coche);
    }
    p.setPen(QColor("#FFFDF8"));
    p.drawText(bulle.adjusted(30, 0, -10, 0), Qt::AlignVCenter | Qt::AlignLeft, texte);
}

// -----------------------------------------------------------------------------
RechercheElastique::RechercheElastique(QLineEdit *champ, QWidget *coucheBulle)
    : QObject(champ), m_champ(champ)
{
    m_bulle = new BulleResultats(coucheBulle);
    // la loupe est posée par nous (et pas par QLineEdit, qui la colle au bord) : au centre du rond quand
    // le champ est replié, à gauche du texte quand il est ouvert
    m_loupe = new QLabel(m_champ);
    m_loupe->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_loupe->setStyleSheet("background:transparent;border:none;");
    m_loupe->setPixmap(loupe());
    m_loupe->setFixedSize(LOUPE, LOUPE);
    m_champ->setClearButtonEnabled(true);
    m_champ->installEventFilter(this);
    m_champ->setCursor(Qt::PointingHandCursor);
    m_anim = new QVariantAnimation(this);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_t = v.toDouble();
        appliquer();
    });
    m_attente.setSingleShot(true);
    connect(&m_attente, &QTimer::timeout, this, [this] { recompter(); });
    connect(m_champ, &QLineEdit::textChanged, this, [this](const QString &t) {
        if (t.trimmed().isEmpty()) { m_attente.stop(); m_bulle->cacher(); return; }
        if (m_t < 0.5) ouvrir();
        m_champ->setProperty("nbResultats", -1);   // le module peut donner le nombre exact (Produits)
        m_attente.start(380);                       // les modules filtrent parfois avec un délai
    });
}

void RechercheElastique::placer(int droite, int haut, int largeurOuverte)
{
    m_droite = droite;
    m_haut = haut;
    m_largeur = largeurOuverte;
    appliquer();
}

void RechercheElastique::appliquer()
{
    const int l = qMax(ROND, qRound(ROND + (m_largeur - ROND) * m_t));   // dépasse un peu pendant le rebond
    m_champ->setGeometry(m_droite - l, m_haut, l, ROND);
    const double ouvert = qBound(0.0, m_t, 1.0);
    const int bord = qRound((ROND - LOUPE) / 2.0 + 3 * ouvert);   // replié : exactement au centre
    const bool droiteGauche = m_champ->isRightToLeft();           // arabe : la loupe est à droite
    m_loupe->move(droiteGauche ? l - bord - LOUPE : bord, (ROND - LOUPE) / 2);
    const int marge = bord + LOUPE + 4;
    m_champ->setTextMargins(droiteGauche ? 0 : marge, 0, droiteGauche ? marge : 0, 0);
    // replié : pas de texte d'aide, seulement la loupe
    QPalette pal = m_champ->palette();
    QColor aide("#7A8C8E");
    aide.setAlphaF(qBound(0.0, (m_t - 0.55) / 0.45, 1.0));
    pal.setColor(QPalette::PlaceholderText, aide);
    m_champ->setPalette(pal);
    m_champ->setCursor(m_t < 0.5 ? Qt::PointingHandCursor : Qt::IBeamCursor);
    if (m_bulle->isVisible())   // la bulle reste sous le centre du champ pendant qu'il bouge
        m_bulle->move(m_champ->mapTo(m_bulle->parentWidget(), QPoint(m_champ->width() / 2, 0)).x() - m_bulle->width() / 2,
                      m_bulle->y());
}

void RechercheElastique::ouvrir()
{
    m_anim->stop();
    m_anim->setDuration(620);
    QEasingCurve c(QEasingCurve::OutBack);   // dépasse puis revient : l'élastique
    c.setOvershoot(1.9);
    m_anim->setEasingCurve(c);
    m_anim->setStartValue(m_t);
    m_anim->setEndValue(1.0);
    m_anim->start();
}

void RechercheElastique::fermer()
{
    m_bulle->cacher();
    m_anim->stop();
    m_anim->setDuration(320);
    QEasingCurve c(QEasingCurve::InOutBack);
    c.setOvershoot(1.2);
    m_anim->setEasingCurve(c);
    m_anim->setStartValue(m_t);
    m_anim->setEndValue(0.0);
    m_anim->start();
}

void RechercheElastique::recompter()
{
    if (m_champ->text().trimmed().isEmpty() || !m_champ->isVisible()) { m_bulle->cacher(); return; }
    int n = -1;
    bool ok = false;
    const int donne = m_champ->property("nbResultats").toInt(&ok);
    if (ok && donne >= 0) n = donne;
    else if (compter) n = compter();
    const QPoint bas = m_champ->mapTo(m_bulle->parentWidget(),
                                      QPoint(m_champ->width() / 2, m_champ->height() + 4));
    m_bulle->montrer(n, bas);
}

void RechercheElastique::vider()
{
    m_attente.stop();
    m_bulle->cacher();
    if (m_champ->text().isEmpty() && !m_champ->hasFocus() && m_t > 0) fermer();
}

bool RechercheElastique::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_champ) {
        if (e->type() == QEvent::FocusIn) ouvrir();
        else if (e->type() == QEvent::FocusOut) {
            if (m_champ->text().isEmpty()) fermer();
            else m_bulle->cacher();
        }
    }
    return QObject::eventFilter(o, e);
}
