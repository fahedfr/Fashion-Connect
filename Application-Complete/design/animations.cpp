#include <cmath>
#include <QMouseEvent>
#include <QElapsedTimer>
#include <QTimer>
#include <QHash>
#include "animations.h"
#include "design.h"
#include "langue.h"
#include "parametres.h"   // module Paramètres : couleurs du mode sombre

#include <QFontMetricsF>
#include <QEvent>
#include <QLayout>
#include <QPushButton>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QVariantAnimation>
#include <QRegion>
#include <cmath>
#include <QtMath>
#include <cstdlib>

using namespace Design;

// =============================================================================
//  BANDEAU DES MÉTIERS : « • Savoir-faire • Saison • Tissu • Coupe ... » qui défile
// =============================================================================
BandeauMetiers::BandeauMetiers(QWidget *parent) : QWidget(parent)
{
    chargerPolices();
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_minuteur.setTimerType(Qt::PreciseTimer);
    m_minuteur.setInterval(33);   // v46 : 30 images/s suffisent pour un texte qui défile lentement
    // rapidité : rien à redessiner quand la fenêtre est réduite ou qu'une autre application est devant
    connect(&m_minuteur, &QTimer::timeout, this, [this] {
        if (!window()->isMinimized() && window()->isActiveWindow()) update();
    });
    m_horloge.start();
}

void BandeauMetiers::showEvent(QShowEvent *) { m_minuteur.start(); }
void BandeauMetiers::hideEvent(QHideEvent *) { m_minuteur.stop(); }
void BandeauMetiers::resizeEvent(QResizeEvent *) { if (!m_mots.isEmpty()) m_bande = rendre(m_mots); }

void BandeauMetiers::setMots(const QStringList &mots)
{
    if (mots == m_mots) return;
    m_ancienne = m_bande;
    m_mots = mots;
    m_bande = rendre(mots);
    m_changement = m_horloge.elapsed() / 1000.0;
    update();
}

// Une séquence de mots dessinée une fois dans une image (défilement très léger ensuite)
// Style « ruban de couture » : petites capitales espacées, une étoile à 8 branches entre les mots
QPixmap BandeauMetiers::rendre(const QStringList &mots) const
{
    const double h = qMax(30, height());
    QFont f = police(TEXTE, 11, 100);
    f.setWeight(QFont::DemiBold);
    f.setCapitalization(QFont::AllUppercase);
    f.setLetterSpacing(QFont::AbsoluteSpacing, 2.4);
    const QFontMetricsF fm(f);
    double largeur = 0;
    QStringList textes;
    for (const QString &m : mots) {
        textes << Langue::tr(m);
        largeur += 22 + fm.horizontalAdvance(textes.last()) + 22;
    }
    largeur = qMax(largeur, 200.0);
    const double dpr = devicePixelRatioF();
    QPixmap pix(qCeil(largeur * dpr), qCeil(h * dpr));
    pix.setDevicePixelRatio(dpr);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    double x = 0;
    const double cy = h / 2;
    for (const QString &m : textes) {
        etoile(p, QPointF(x + 11, cy), 4.6, ORANGE, 1.1);
        x += 22;
        p.setFont(f);
        p.setPen(ModeSombre::texte(TEXTE_DOUX));
        p.drawText(QPointF(x, cy + fm.ascent() / 2 - fm.descent() / 2), m);
        x += fm.horizontalAdvance(m) + 22;
    }
    return pix;
}

void BandeauMetiers::paintEvent(QPaintEvent *)
{
    if (m_sombre != ModeSombre::actif()) {   // mode clair / sombre changé : les mots sont redessinés
        m_sombre = ModeSombre::actif();
        if (!m_mots.isEmpty()) m_bande = rendre(m_mots);
        m_ancienne = QPixmap();
    }
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor blanc = ModeSombre::fond(PAPIER);
    p.fillRect(rect(), blanc);
    const double t = m_horloge.elapsed() / 1000.0;
    const double decalage = t * 22.0;   // px / s : lent, comme un ruban qui passe sous l'aiguille

    auto dessiner = [&](const QPixmap &bande, double opacite) {
        if (bande.isNull() || opacite <= 0) return;
        const double l = bande.width() / bande.devicePixelRatio();
        p.setOpacity(opacite);
        for (double x = -std::fmod(decalage, l); x < width(); x += l) p.drawPixmap(QPointF(x, 0), bande);
    };
    const double f = sortieCubique(phase(t, m_changement, 0.5));
    dessiner(m_ancienne, 1 - f);
    dessiner(m_bande, f);
    p.setOpacity(1);

    // fondu sur les bords
    QColor transparent = blanc;
    transparent.setAlpha(0);
    QLinearGradient g(0, 0, 90, 0);
    g.setColorAt(0, blanc);
    g.setColorAt(1, transparent);
    p.fillRect(QRectF(0, 0, 90, height()), g);
    QLinearGradient d(width() - 90, 0, width(), 0);
    d.setColorAt(0, transparent);
    d.setColorAt(1, blanc);
    p.fillRect(QRectF(width() - 90, 0, 90, height()), d);
    // points de couture en haut et en bas (les tirets de la carte de visite)
    QPen couture(ModeSombre::bordure(QColor("#DCD2C1")), 1.2, Qt::CustomDashLine, Qt::FlatCap);
    couture.setDashPattern({5, 4});
    p.setPen(couture);
    p.drawLine(QPointF(0, 4.5), QPointF(width(), 4.5));
    p.drawLine(QPointF(0, height() - 4.5), QPointF(width(), height() - 4.5));
}

// =============================================================================
//  CHANGEMENT DE MODULE (v46, vidéo « Lucent ») : l'ancienne page s'efface en reculant un peu,
//  la nouvelle monte par bandes, l'une après l'autre (en-tête d'abord, puis le contenu).
//  Tout se fait sur deux photos : la vraie page n'est pas redessinée pendant l'animation.
// =============================================================================
namespace {
const double DUREE_TRANSITION = 0.42;   // s
const int BANDES = 4;                   // la nouvelle page arrive en 4 bandes horizontales
const double DECALAGE_BANDE = 0.045;    // s entre deux bandes
const double MONTEE = 18;               // px
}

TransitionModule::TransitionModule(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);   // les clics passent : la vraie page est déjà là
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_minuteur.setTimerType(Qt::PreciseTimer);
    m_minuteur.setInterval(16);
    connect(&m_minuteur, &QTimer::timeout, this, [this] {
        if (!m_horloge.isValid()) {   // la nouvelle page a fini de se charger : une photo, une seule fois
            if (m_source) m_nouvelle = photo(m_source);
            m_horloge.start();
        }
        if (m_horloge.elapsed() / 1000.0 >= DUREE_TRANSITION + DECALAGE_BANDE * (BANDES - 1)) {
            m_minuteur.stop();
            m_ancienne = QPixmap();
            m_nouvelle = QPixmap();
            hide();
            return;
        }
        update();
    });
    hide();
}

QPixmap TransitionModule::photo(QWidget *source)
{
    const double dpr = source->devicePixelRatioF();
    QPixmap px(source->size() * dpr);
    px.setDevicePixelRatio(dpr);
    px.fill(Qt::transparent);
    QPainter p(&px);
    if (QWidget *parent = source->parentWidget())
        if (auto *fond = parent->findChild<QWidget *>("fondPage", Qt::FindDirectChildrenOnly))
            fond->render(&p, fond->pos() - source->pos());
    source->render(&p, QPoint(), QRegion(), QWidget::DrawChildren);
    return px;
}

void TransitionModule::lancer(const QPixmap &ancienne, const QRect &zone, QWidget *source)
{
    if (ancienne.isNull()) return;
    m_ancienne = ancienne;
    m_nouvelle = QPixmap();
    m_source = source;
    setGeometry(zone);
    raise();
    show();
    m_horloge.invalidate();
    m_minuteur.start();
    repaint();
}

void TransitionModule::paintEvent(QPaintEvent *)
{
    if (m_ancienne.isNull()) return;
    QPainter p(this);
    const double t = m_horloge.isValid() ? m_horloge.elapsed() / 1000.0 : 0.0;
    p.fillRect(rect(), ModeSombre::fond(CREME));
    // l'ancienne page recule (98 %) et s'efface pendant le premier tiers
    const double s = sortieCubique(phase(t, 0, DUREE_TRANSITION * 0.45));
    if (s < 1.0) {
        p.save();
        p.setOpacity(1.0 - s);
        const double e = 1.0 - 0.02 * s;
        p.translate(width() / 2.0, height() / 2.0);
        p.scale(e, e);
        p.translate(-width() / 2.0, -height() / 2.0);
        p.drawPixmap(0, 0, m_ancienne);
        p.restore();
    }
    if (m_nouvelle.isNull()) return;
    const double dpr = m_nouvelle.devicePixelRatioF();
    const double hb = height() / double(BANDES);
    for (int i = 0; i < BANDES; ++i) {
        const double e = sortieCubique(phase(t, 0.06 + i * DECALAGE_BANDE, DUREE_TRANSITION * 0.8));
        if (e <= 0) continue;
        const QRectF cible(0, i * hb, width(), hb + 1);
        p.setOpacity(e);
        p.drawPixmap(cible.translated(0, (1 - e) * MONTEE),
                     m_nouvelle, QRectF(0, i * hb * dpr, width() * dpr, (hb + 1) * dpr));
    }
}

// =============================================================================
//  ENTRÉE D'UNE PAGE (v46) : pour les onglets à l'intérieur des modules
// =============================================================================
void EntreePage::jouer(QWidget *page)
{
    if (!page || !page->isVisible() || !page->parentWidget() || page->width() < 20 || page->height() < 20) return;
    if (page->window()->isMinimized()) return;
    // une entrée déjà en cours sur cette page : elle repart de zéro (photo à jour)
    for (QObject *o : page->parentWidget()->children())
        if (auto *e = dynamic_cast<EntreePage *>(o)) if (e->m_page == page) e->deleteLater();
    auto *e = new EntreePage(page);
    e->show();
}

EntreePage::EntreePage(QWidget *page) : QWidget(page->parentWidget()), m_page(page)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    if (page->layout()) page->layout()->activate();
    m_photo = page->grab();
    setGeometry(page->geometry());
    raise();
    m_anim = new QVariantAnimation(this);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    m_anim->setDuration(300);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_t = v.toDouble();
        update();
    });
    connect(m_anim, &QVariantAnimation::finished, this, &QObject::deleteLater);
    m_anim->start();
}

void EntreePage::paintEvent(QPaintEvent *)
{
    if (m_photo.isNull()) return;
    QPainter p(this);
    // le fond de la page apparaît d'abord, puis le contenu monte de 12 px en s'éclaircissant
    p.setOpacity(1.0 - m_t);
    p.fillRect(rect(), ModeSombre::fond(CREME));
    p.setOpacity(m_t);
    p.drawPixmap(QPointF(0, (1 - m_t) * 12), m_photo);
}

// =============================================================================
//  PASTILLE DES ONGLETS (v46) : glisse d'un onglet à l'autre en s'étirant
// =============================================================================
PastilleOnglet::PastilleOnglet(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(360);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        const double x = v.toDouble();
        const double avant = sortieQuartique(x), arriere = entreeSortie(x);   // le bord avant part en premier
        auto bords = [&](double a0, double a1, double b0, double b1, bool positif, double &debut, double &fin) {
            debut = a0 + (b0 - a0) * (positif ? arriere : avant);
            fin = a1 + (b1 - a1) * (positif ? avant : arriere);
        };
        double g, d, h, b;
        // onglets côte à côte : étirement horizontal ; onglets les uns sous les autres : vertical
        bords(m_depart.left(), m_depart.right(), m_arrivee.left(), m_arrivee.right(),
              m_arrivee.center().x() > m_depart.center().x(), g, d);
        bords(m_depart.top(), m_depart.bottom(), m_arrivee.top(), m_arrivee.bottom(),
              m_arrivee.center().y() > m_depart.center().y(), h, b);
        setGeometry(QRect(qRound(g), qRound(h), qMax(10, qRound(d - g)), qMax(10, qRound(b - h))));
    });
}

void PastilleOnglet::suivre(QPushButton *actif, bool anime)
{
    if (!actif || !actif->parentWidget()) return;
    PastilleOnglet *p = nullptr;   // (pas de Q_OBJECT : dynamic_cast, pas findChild)
    for (QObject *o : actif->parentWidget()->children())
        if ((p = dynamic_cast<PastilleOnglet *>(o))) break;
    if (!p) { p = new PastilleOnglet(actif->parentWidget()); anime = false; }
    p->aller(actif, anime);
}

void PastilleOnglet::aller(QPushButton *b, bool anime)
{
    if (m_bouton) m_bouton->removeEventFilter(this);
    m_bouton = b;
    b->installEventFilter(this);   // le bouton bouge (plein écran) : la pastille le suit
    m_arrivee = b->geometry();
    lower();
    show();
    if (!anime || !isVisible() || !b->isVisible() || m_arrivee.width() < 10 || width() < 10 || geometry() == m_arrivee) {
        m_anim->stop();
        setGeometry(m_arrivee);
        return;
    }
    m_depart = geometry();
    m_anim->stop();
    m_anim->start();
}

bool PastilleOnglet::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_bouton && (e->type() == QEvent::Move || e->type() == QEvent::Resize || e->type() == QEvent::Show)) {
        m_arrivee = m_bouton->geometry();
        if (m_anim->state() != QAbstractAnimation::Running) setGeometry(m_arrivee);
    }
    return QWidget::eventFilter(o, e);
}

void PastilleOnglet::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    // sur un fond pétrole (colonne de « Mon profil ») : pastille crème avec une touche orange
    const bool claire = parentWidget() && parentWidget()->property("pastilleClaire").toBool();
    p.setBrush(claire ? (ModeSombre::actif() ? QColor("#123F43") : CREME)   // en sombre le texte devient clair
                           : ModeSombre::actif() ? QColor("#1DA19F") : PETROLE);
    p.drawRoundedRect(QRectF(rect()), 10, 10);
    if (claire) {
        p.setBrush(ORANGE);
        p.drawRoundedRect(QRectF(6, height() / 2.0 - 8, 3.5, 16), 1.75, 1.75);
    }
}

// =============================================================================
//  RIDEAU : connexion / déconnexion
// =============================================================================
namespace {
const double COUVERT = 0.72, LEVER = 1.45, FIN = 2.05;
}

Rideau::Rideau(QWidget *parent) : QWidget(parent)
{
    chargerPolices();
    m_minuteur.setTimerType(Qt::PreciseTimer);
    m_minuteur.setInterval(15);
    connect(&m_minuteur, &QTimer::timeout, this, &Rideau::tic);
    hide();
}

void Rideau::lancer(const QString &titre, const QString &accent, const QString &sousTitre,
                    std::function<void()> auMilieu, std::function<void()> aLaFin)
{
    m_titre = titre;
    m_accent = accent;
    m_sousTitre = sousTitre;
    m_auMilieu = std::move(auMilieu);
    m_aLaFin = std::move(aLaFin);
    m_milieuFait = false;
    m_debut = 0;
    const QPixmap logo(":/icons/logo_blanc.png");
    if (!logo.isNull()) {
        const double dpr = devicePixelRatioF();
        m_logo = logo.scaledToHeight(qRound(150 * dpr), Qt::SmoothTransformation);
        m_logo.setDevicePixelRatio(dpr);
    }
    setGeometry(parentWidget()->rect());
    raise();
    show();
    m_horloge.start();
    m_minuteur.start();
}

void Rideau::tic()
{
    double t = m_horloge.elapsed() / 1000.0;
    if (!m_milieuFait && t >= COUVERT) {
        m_milieuFait = true;
        repaint();                         // l'écran est entièrement couvert
        if (m_auMilieu) m_auMilieu();      // changement de page (peut lire la base)
        raise();
        // le temps passé à charger ne fait pas sauter l'animation : on repart de COUVERT
        m_horloge.restart();
        m_debut = qint64(COUVERT * 1000);
    }
    t = (m_horloge.elapsed() + m_debut) / 1000.0;
    if (m_aLaFin && t >= LEVER) {   // le rideau commence à se lever : l'application peut s'animer
        auto f = std::move(m_aLaFin);
        m_aLaFin = nullptr;
        f();
    }
    if (t >= FIN) {
        m_minuteur.stop();
        hide();
        return;
    }
    update();
}

void Rideau::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const double t = (m_horloge.elapsed() + m_debut) / 1000.0;
    const double W = width(), H = height();
    const double s = qBound(0.7, qMin(W / 1440.0, H / 900.0), 1.4);

    // ---- 1) les vagues montent et couvrent l'écran (la dernière est pétrole) ----
    if (t < COUVERT) {
        const QColor couleurs[] = {ORANGE, TURQUOISE, TURQUOISE_CLAIR, PETROLE};
        for (int i = 0; i < 4; ++i) {
            const double m = entreeSortie(phase(t, i * 0.07, COUVERT - 0.24));
            const double amp = 26 * s * (1 + 0.8 * qSin(M_PI * m));
            const double moyenne = H + amp + 10 - (H + 3 * amp + 30) * m;
            QPainterPath v(QPointF(0, H + 4));
            for (double x = 0; x <= W + 8; x += 8)
                v.lineTo(x, moyenne + amp * qSin(x / W * 2 * M_PI * 1.1 + i * 1.3 + t * 5));
            v.lineTo(W + 8, H + 4);
            v.closeSubpath();
            p.setPen(Qt::NoPen);
            p.setBrush(couleurs[i]);
            p.drawPath(v);
        }
        return;
    }

    // ---- 2) écran pétrole avec message, puis 3) le rideau se lève (bord en vague) ----
    const double leve = entreeSortie(phase(t, LEVER, FIN - LEVER));
    const double dy = -(H + 120 * s) * leve;
    p.translate(0, dy);

    const double amp = 22 * s;
    QPainterPath bas;   // fine vague orange sous le rideau pendant qu'il monte
    QPainterPath rideau(QPointF(0, -4));
    rideau.lineTo(W, -4);
    for (double x = W; x >= -8; x -= 8) {
        const double y = H + amp * leve * 2 + amp * leve * qSin(x / W * 2 * M_PI * 1.1 + t * 4);
        rideau.lineTo(x, y);
    }
    rideau.closeSubpath();
    if (leve > 0) {
        p.setPen(Qt::NoPen);
        p.setBrush(ORANGE);
        p.drawPath(rideau.translated(0, 14 * s * leve));
    }
    QRadialGradient halo(QPointF(W / 2, H * 0.45), W * 0.6);
    halo.setColorAt(0, PETROLE_CLAIR);
    halo.setColorAt(1, PETROLE);
    p.setPen(Qt::NoPen);
    p.setBrush(halo);
    p.drawPath(rideau);

    // message : logo, « Bonjour, admin. », sous-titre, fil orange qui se dessine
    const double apparition = sortieQuartique(phase(t, COUVERT, 0.5));
    const double cy = H * 0.42;
    if (!m_logo.isNull()) {
        const QSizeF tl = QSizeF(m_logo.size()) / m_logo.devicePixelRatio();
        p.setOpacity(apparition);
        const double e = 0.9 + 0.1 * rebond(apparition);
        p.save();
        p.translate(W / 2, cy - 70 * s);
        p.scale(e * s, e * s);
        p.drawPixmap(QPointF(-tl.width() / 2, -tl.height() / 2), m_logo);
        p.restore();
    }
    const double txt = sortieQuartique(phase(t, COUVERT + 0.12, 0.55));
    const QFont normal = police(GRAS, 46 * s), italique = police(ITALIQUE, 52 * s);
    const QFontMetricsF fmN(normal), fmI(italique);
    const QString debut = Langue::tr(m_titre) + " ";
    const double l = fmN.horizontalAdvance(debut) + fmI.horizontalAdvance(m_accent);
    double x = (W - l) / 2;
    const double base = cy + 64 * s + (1 - txt) * 30 * s;
    p.setOpacity(txt);
    p.setFont(normal);
    p.setPen(Qt::white);
    p.drawText(QPointF(x, base), debut);
    x += fmN.horizontalAdvance(debut);
    p.setFont(italique);
    p.setPen(PECHE);
    p.drawText(QPointF(x, base), m_accent);
    const double trait = entreeSortie(phase(t, COUVERT + 0.35, 0.45));
    if (trait > 0) {
        const double la = fmI.horizontalAdvance(m_accent), y = base + 12 * s;
        QPainterPath c(QPointF(x, y));
        for (int k = 1; k <= int(30 * trait); ++k) {
            const double u = k / 30.0;
            c.lineTo(x + la * u, y + 5 * s * qSin(u * M_PI * 2));
        }
        p.setPen(QPen(ORANGE, 3 * s, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(c);
    }
    p.setOpacity(sortieQuartique(phase(t, COUVERT + 0.25, 0.5)));
    p.setFont(police(TEXTE, 17 * s));
    p.setPen(QColor("#C4ECE2"));
    p.drawText(QRectF(0, base + 26 * s, W, 30 * s), Qt::AlignCenter, Langue::tr(m_sousTitre));
}

// =============================================================================
//  FÊTE : guirlande de fanions + confettis (commande passée / confirmée)
// =============================================================================
namespace {
const double DUREE_FETE = 4.6;   // secondes
const QVector<QColor> &couleursFete()
{
    static const QVector<QColor> c = {QColor("#13878A"), QColor("#E2712B"), QColor("#E2712B"), QColor("#13878A"),
                                      QColor("#E2712B"), QColor("#5AA29B"), QColor("#FFFDF8"), QColor("#B4432F")};
    return c;
}
double hasard(double a, double b) { return a + (b - a) * (std::rand() / double(RAND_MAX)); }
} // namespace

void Confettis::lancer(QWidget *parent, const QString &titre, const QString &sousTitre)
{
    if (!parent) return;
    auto *f = new Confettis(parent);
    f->m_titre = titre;
    f->m_sousTitre = sousTitre;
    f->setGeometry(parent->rect());
    f->raise();
    f->show();
    f->m_horloge.start();
    f->m_minuteur.start();
}

Confettis::Confettis(QWidget *parent) : QWidget(parent)
{
    chargerPolices();
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_TranslucentBackground);
    m_minuteur.setTimerType(Qt::PreciseTimer);
    m_minuteur.setInterval(16);
    connect(&m_minuteur, &QTimer::timeout, this, &Confettis::tic);

    const double W = qMax(400, parent->width()), H = qMax(300, parent->height());
    const double s = H / 900.0;
    const auto &cs = couleursFete();
    // deux canons dans les coins du bas, qui tirent vers le haut et vers le centre
    for (int cote = 0; cote < 2; ++cote) {
        for (int i = 0; i < 95; ++i) {
            Piece p;
            p.pos = QPointF(cote == 0 ? -10 : W + 10, H + 10);
            const double vx = hasard(260, 820) * s * (cote == 0 ? 1 : -1);
            p.vitesse = QPointF(vx, -hasard(950, 1600) * s);
            p.depart = hasard(0.0, 0.35);
            p.angle = hasard(0, 360);
            p.vAngle = hasard(-540, 540);
            p.bascule = hasard(0, 6.28);
            p.vBascule = hasard(4, 11);
            p.taille = hasard(7, 13) * qMax(0.8, s);
            p.couleur = cs[std::rand() % cs.size()];
            p.forme = std::rand() % 4;
            m_pieces << p;
        }
    }
    // une pluie légère depuis le haut, derrière la guirlande
    for (int i = 0; i < 70; ++i) {
        Piece p;
        p.pos = QPointF(hasard(0, W), hasard(-H * 0.5, -20));
        p.vitesse = QPointF(hasard(-60, 60) * s, hasard(80, 220) * s);
        p.depart = hasard(0.35, 1.2);
        p.angle = hasard(0, 360);
        p.vAngle = hasard(-360, 360);
        p.bascule = hasard(0, 6.28);
        p.vBascule = hasard(3, 8);
        p.taille = hasard(6, 11) * qMax(0.8, s);
        p.couleur = cs[std::rand() % cs.size()];
        p.forme = std::rand() % 3;
        m_pieces << p;
    }
}

void Confettis::tic()
{
    const double t = m_horloge.elapsed() / 1000.0;
    if (t > DUREE_FETE) {
        m_minuteur.stop();
        deleteLater();
        return;
    }
    if (parentWidget() && geometry() != parentWidget()->rect()) setGeometry(parentWidget()->rect());
    const double dt = qBound(0.0, t - m_tPrecedent, 0.05);
    m_tPrecedent = t;
    const double s = qMax(300, height()) / 900.0;
    const double gravite = 1250 * s;
    for (Piece &p : m_pieces) {
        if (t < p.depart) continue;
        p.vitesse.ry() += gravite * dt;
        // le papier freine dans l'air : chute lente qui flotte
        const double frein = p.vitesse.y() > 0 ? 3.2 : 0.9;
        p.vitesse *= (1.0 - qMin(0.5, frein * dt));
        p.vitesse.rx() += std::sin(p.bascule) * 40 * s * dt;
        p.pos += p.vitesse * dt;
        p.angle += p.vAngle * dt;
        p.bascule += p.vBascule * dt;
    }
    update();
}

// Fanions triangulaires sur un fil qui pend (chaînette), qui tombe du haut puis se balance
void Confettis::dessinerGuirlande(QPainter &p, double t, double y0, double creux, double echelle, double dephasage,
                                  double opacite)
{
    const double W = width();
    const double chute = sortieCubique(phase(t, 0.0 + dephasage * 0.15, 0.7));
    const double rebondi = rebond(chute);
    const double y = y0 - (1 - rebondi) * (creux + 120 * echelle);
    const double balance = std::sin(t * 2.6 + dephasage) * 7 * echelle * (1 - 0.5 * phase(t, 1.0, 3.0));
    const double c = creux + balance;
    auto fil = [&](double u) { return QPointF(-20 + (W + 40) * u, y + 4 * c * u * (1 - u)); };
    p.save();
    p.setOpacity(opacite);
    QPainterPath chemin;
    chemin.moveTo(fil(0));
    for (int i = 1; i <= 60; ++i) chemin.lineTo(fil(i / 60.0));
    p.setPen(QPen(QColor(255, 255, 255, 220), 2.2 * echelle));
    p.setBrush(Qt::NoBrush);
    p.drawPath(chemin);
    p.setPen(QPen(QColor(11, 79, 85, 120), 1.0 * echelle));
    p.drawPath(chemin.translated(0, 1.2 * echelle));

    const auto &cs = couleursFete();
    const int n = qMax(8, int(W / (58 * echelle)));
    const double l = 34 * echelle, h = 46 * echelle;
    for (int i = 0; i < n; ++i) {
        const double u = (i + 0.5) / n;
        const QPointF a = fil(u - 0.45 / n), b = fil(u + 0.45 / n);
        const QPointF m = (a + b) / 2;
        const double pente = qRadiansToDegrees(std::atan2(b.y() - a.y(), b.x() - a.x()));
        const double oscille = std::sin(t * 4.0 + i * 0.9 + dephasage) * 6 * (1 - 0.6 * phase(t, 0.8, 3.0));
        p.save();
        p.translate(m);
        p.rotate(pente + oscille);
        QPainterPath fanion;
        fanion.moveTo(-l / 2, 0);
        fanion.lineTo(l / 2, 0);
        fanion.lineTo(0, h);
        fanion.closeSubpath();
        QColor coul = cs[(i + int(dephasage * 3)) % cs.size()];
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 35));
        p.drawPath(fanion.translated(2 * echelle, 3 * echelle));
        QLinearGradient g(0, 0, 0, h);
        g.setColorAt(0, coul.lighter(112));
        g.setColorAt(1, coul.darker(108));
        p.setBrush(g);
        p.setPen(coul == QColor("#FFFDF8") ? QPen(QColor("#C4ECE2"), 1) : Qt::NoPen);
        p.drawPath(fanion);
        // petit motif : point blanc au centre du fanion
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, coul == QColor("#FFFDF8") ? 0 : 150));
        p.drawEllipse(QPointF(0, h * 0.34), 3.2 * echelle, 3.2 * echelle);
        p.restore();
    }
    p.restore();
}

void Confettis::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double t = m_horloge.elapsed() / 1000.0;
    const double W = width(), H = height();
    const double s = qMax(300.0, H) / 900.0;
    const double fin = 1.0 - phase(t, DUREE_FETE - 0.7, 0.7);   // tout s'efface à la fin

    // confettis
    for (const Piece &c : m_pieces) {
        if (t < c.depart || c.pos.y() > H + 40) continue;
        p.save();
        p.setOpacity(fin);
        p.translate(c.pos);
        p.rotate(c.angle);
        p.scale(1.0, 0.25 + 0.75 * std::fabs(std::cos(c.bascule)));   // le papier tourne sur lui-même
        p.setPen(Qt::NoPen);
        QColor coul = c.couleur;
        if (std::cos(c.bascule) < 0) coul = coul.darker(118);          // face arrière un peu plus foncée
        p.setBrush(coul);
        const double z = c.taille;
        switch (c.forme) {
        case 0: p.drawRect(QRectF(-z / 2, -z * 0.28, z, z * 0.56)); break;
        case 1: p.drawEllipse(QPointF(0, 0), z * 0.38, z * 0.38); break;
        case 2: {
            QPainterPath tri;
            tri.moveTo(0, -z * 0.45);
            tri.lineTo(z * 0.42, z * 0.32);
            tri.lineTo(-z * 0.42, z * 0.32);
            tri.closeSubpath();
            p.drawPath(tri);
            break;
        }
        default: {
            QPainterPath serp;
            serp.moveTo(-z, 0);
            serp.cubicTo(-z * 0.5, -z * 0.6, 0, z * 0.6, z * 0.5, 0);
            serp.cubicTo(z * 0.8, -z * 0.4, z, -z * 0.2, z * 1.2, 0);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(coul, qMax(2.0, z * 0.22), Qt::SolidLine, Qt::RoundCap));
            p.drawPath(serp);
            break;
        }
        }
        p.restore();
    }

    // deux guirlandes en haut de l'écran
    dessinerGuirlande(p, t, 0, 70 * s, s, 0.0, fin);
    dessinerGuirlande(p, t, -6 * s, 130 * s, s * 0.82, 1.7, fin * 0.95);

    // message : pastille en dégradé, juste sous les guirlandes
    if (!m_titre.isEmpty()) {
        const double x = sortieQuartique(phase(t, 0.35, 0.6));
        const double op = x * (1.0 - phase(t, DUREE_FETE - 1.1, 0.6));
        if (op > 0.01) {
            const QFont fT = police(TITRE, 30 * s);
            const QFont fS = police(TEXTE, 15 * s);
            const QString titre = Langue::tr(m_titre), sous = Langue::tr(m_sousTitre);
            const double lT = QFontMetricsF(fT).horizontalAdvance(titre);
            const double lS = sous.isEmpty() ? 0 : QFontMetricsF(fS).horizontalAdvance(sous);
            const double l = qMax(lT, lS) + 80 * s, h = (sous.isEmpty() ? 74 : 104) * s;
            const double echelle = 0.85 + 0.15 * rebond(qMin(1.0, x * 1.05));
            QRectF r(-l / 2, -h / 2, l, h);
            p.save();
            p.translate(W / 2, H * 0.24);
            p.scale(echelle, echelle);
            p.setOpacity(op);
            ombre(p, r, h / 2, s, 1.2);
            QLinearGradient g(r.topLeft(), r.topRight());
            g.setColorAt(0, QColor("#13878A"));
            g.setColorAt(1, QColor("#1DA19F"));
            p.setPen(QPen(QColor(255, 255, 255, 120), 1.5));
            p.setBrush(g);
            p.drawRoundedRect(r, h / 2, h / 2);
            p.setPen(Qt::white);
            p.setFont(fT);
            p.drawText(QRectF(r.left(), r.top() + 10 * s, r.width(), (sous.isEmpty() ? h - 20 * s : 52 * s)),
                       Qt::AlignCenter, titre);
            if (!sous.isEmpty()) {
                p.setFont(fS);
                p.setPen(QColor(255, 255, 255, 215));
                p.drawText(QRectF(r.left(), r.top() + 58 * s, r.width(), 34 * s), Qt::AlignCenter, sous);
            }
            p.restore();
        }
    }
}

// =============================================================================
//  Cascade::ouvrir : dépliage depuis le haut (masque qui descend) + lignes en fondu décalé
// =============================================================================
#include <QGraphicsOpacityEffect>
#include <QPointer>
namespace Cascade {
void ouvrir(QWidget *fenetre, const QList<QWidget *> &lignes, int decalage)
{
    if (!fenetre) return;
    QPointer<QWidget> f(fenetre);
    // les lignes commencent transparentes ; l'effet est retiré à la fin (pas d'effet permanent)
    QList<QPointer<QWidget>> liste;
    for (QWidget *l : lignes) {
        auto *e = new QGraphicsOpacityEffect(l);
        e->setOpacity(0.0);
        l->setGraphicsEffect(e);
        liste << l;
    }
    const int n = int(liste.size());
    const int duree = 380 + decalage * qMin(n, 8);
    auto *a = new QVariantAnimation(fenetre);
    a->setStartValue(0.0);
    a->setEndValue(double(duree));
    a->setDuration(duree);
    QObject::connect(a, &QVariantAnimation::valueChanged, fenetre, [f, liste, decalage](const QVariant &v) {
        if (!f) return;
        const double ms = v.toDouble();
        const double t = qBound(0.0, ms / 300.0, 1.0);
        const double e = 1 - std::pow(1 - t, 3);   // sortie cubique
        f->setWindowOpacity(0.35 + 0.65 * e);
        f->setMask(QRegion(0, 0, f->width(), qMax(1, int(f->height() * e) + 1)));
        for (int i = 0; i < liste.size(); ++i) {
            if (!liste[i]) continue;
            auto *ef = qobject_cast<QGraphicsOpacityEffect *>(liste[i]->graphicsEffect());
            if (!ef) continue;
            const double ti = qBound(0.0, (ms - 90 - i * decalage) / 220.0, 1.0);
            ef->setOpacity(ti);
        }
    });
    QObject::connect(a, &QVariantAnimation::finished, fenetre, [f, liste] {
        if (!f) return;
        f->clearMask();
        f->setWindowOpacity(1.0);
        for (const auto &l : liste) if (l) l->setGraphicsEffect(nullptr);
    });
    f->setMask(QRegion(0, 0, f->width(), 1));
    a->start(QAbstractAnimation::DeleteWhenStopped);
}
}


// #############################################################################
//  CAMION DE COMMANDE (« Buy now » qui part en camion de livraison)
// #############################################################################
namespace {
double borne01(double x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
double etape(double t, double debut, double duree) { return borne01((t - debut) / duree); }
double douxEntree(double x) { return x * x * x; }
double douxSortie(double x) { return 1 - std::pow(1 - x, 3); }
double rebondCamion(double x) { const double c1 = 1.70158, c3 = c1 + 1; return 1 + c3 * std::pow(x - 1, 3) + c1 * std::pow(x - 1, 2); }
const double DUREE_CAMION = 4.9;
} // namespace

void CamionCommande::lancer(QWidget *parent, const QString &numero, const QString &detail, const QString &arrivee)
{
    if (!parent) return;
    auto *c = new CamionCommande(parent, numero, detail, arrivee);
    c->show();
    c->raise();
}

CamionCommande::CamionCommande(QWidget *parent, const QString &numero, const QString &detail, const QString &arrivee)
    : QWidget(parent), m_numero(numero), m_detail(detail), m_arrivee(arrivee)
{
    setGeometry(parent->rect());
    setAttribute(Qt::WA_DeleteOnClose);
    setCursor(Qt::PointingHandCursor);
    m_horloge.start();
    m_tic.setInterval(15);
    connect(&m_tic, &QTimer::timeout, this, [this] {
        if (parentWidget() && geometry() != parentWidget()->rect()) setGeometry(parentWidget()->rect());
        const double t = m_horloge.elapsed() / 1000.0;
        if (!m_sonJoue && t > 2.25) { m_sonJoue = true; Sons::jouer(Sons::Fete); }
        const double fin = m_finForcee >= 0 ? m_finForcee : DUREE_CAMION;
        if (t > fin + 0.4) { m_tic.stop(); close(); return; }
        update();
    });
    m_tic.start();
    Sons::jouer(Sons::Commande);
}

void CamionCommande::mousePressEvent(QMouseEvent *)
{
    const double t = m_horloge.elapsed() / 1000.0;
    if (m_finForcee < 0) m_finForcee = qMin(t, DUREE_CAMION);
}

void CamionCommande::paintEvent(QPaintEvent *)
{
    const double t = m_horloge.elapsed() / 1000.0;
    const double fin = m_finForcee >= 0 ? m_finForcee : DUREE_CAMION;
    const double entree = douxSortie(etape(t, 0, 0.35));
    const double sortie = etape(t, fin, 0.4);
    const double opacite = entree * (1 - sortie);
    if (opacite <= 0.001) return;

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setOpacity(opacite);
    p.fillRect(rect(), QColor(8, 30, 33, 120));   // voile

    const QColor creme = ModeSombre::fond(QColor("#FFFDF8"));
    const QColor encre = ModeSombre::texte(QColor("#16363A"));
    const QColor gris = ModeSombre::texte(QColor("#4B6461"));
    const QColor petrole("#13878A"), petroleFonce("#0F6F74"), orange("#E2712B"), menthe("#BFE3DA");

    // carte (petit zoom d'entrée)
    const double echelle = 0.92 + 0.08 * rebondCamion(etape(t, 0, 0.45));
    const QSizeF taille(560, 220);
    const QPointF centre = QRectF(rect()).center();
    p.translate(centre);
    p.scale(echelle, echelle);
    p.translate(-centre);
    const QRectF carte(centre.x() - taille.width() / 2, centre.y() - taille.height() / 2, taille.width(), taille.height());
    for (int i = 6; i >= 1; --i) {   // ombre douce
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 10));
        p.drawRoundedRect(carte.adjusted(-i * 2, -i * 2 + 6, i * 2, i * 2 + 6), 26 + i, 26 + i);
    }
    p.setBrush(creme);
    p.setPen(QPen(ModeSombre::bordure(QColor("#EAE2D5")), 1));
    p.drawRoundedRect(carte, 24, 24);
    QPainterPath clip;
    clip.addRoundedRect(carte, 24, 24);
    p.setClipPath(clip);

    // route : pointillés qui défilent
    const double yRoute = carte.bottom() - 46;
    const double roule = etape(t, 1.15, 1.25);
    {
        QColor cr = ModeSombre::bordure(QColor("#DCD2C1"));
        cr.setAlphaF(1 - etape(t, 2.0, 0.4));   // la route s'efface quand le message arrive
        QPen pr(cr, 2, Qt::CustomDashLine, Qt::RoundCap);
        pr.setDashPattern({6, 6});
        pr.setDashOffset(-t * 30);
        p.setPen(pr);
        p.drawLine(QPointF(carte.left() + 20, yRoute + 26), QPointF(carte.right() - 20, yRoute + 26));
    }

    // 1) bouton « Passer la commande » qui se resserre en caisse de camion
    const double serre = douxSortie(etape(t, 0.35, 0.55));
    const double lBouton = 320 - (320 - 170) * serre;
    const double hBouton = 56 + (66 - 56) * serre;
    const double depart = carte.center().x() - 20;
    // 2) cabine qui arrive, puis le camion part vers la droite
    const double cabine = douxSortie(etape(t, 0.85, 0.35));
    const double avance = douxEntree(roule) * (carte.width() * 0.9 + 260);
    const double xCaisse = depart - lBouton / 2 + avance;
    const QRectF caisse(xCaisse, yRoute - hBouton + 10, lBouton, hBouton);

    // traits de vitesse et poussière derrière le camion
    if (roule > 0 && roule < 1) {
        for (int i = 0; i < 4; ++i) {
            const double y = caisse.top() + 12 + i * 13;
            const double l = 30 + 40 * roule + (i % 2) * 18;
            p.setPen(QPen(QColor(petrole.red(), petrole.green(), petrole.blue(), int(150 * (1 - roule))), 2.2, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(caisse.left() - 14 - i * 6, y), QPointF(caisse.left() - 14 - i * 6 - l, y));
        }
        for (int i = 0; i < 5; ++i) {
            const double k = std::fmod(t * 2.2 + i * 0.2, 1.0);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(200, 190, 170, int(90 * (1 - k))));
            p.drawEllipse(QPointF(caisse.left() - 6 - k * 50, yRoute + 16 - k * 10), 4 + k * 8, 4 + k * 8);
        }
    }

    // cabine (orange) devant la caisse
    if (cabine > 0) {
        const double lc = 64 * cabine;
        const QRectF cab(caisse.right() + 4, caisse.top() + 14, lc, caisse.height() - 14);
        QPainterPath pc;
        pc.moveTo(cab.left(), cab.bottom());
        pc.lineTo(cab.left(), cab.top() + 6);
        pc.quadTo(cab.left(), cab.top(), cab.left() + 6, cab.top());
        pc.lineTo(cab.left() + lc * 0.55, cab.top());
        pc.lineTo(cab.right(), cab.top() + cab.height() * 0.45);
        pc.lineTo(cab.right(), cab.bottom() - 6);
        pc.quadTo(cab.right(), cab.bottom(), cab.right() - 6, cab.bottom());
        pc.closeSubpath();
        QLinearGradient gc(cab.topLeft(), cab.bottomLeft());
        gc.setColorAt(0, QColor("#F59A5B"));
        gc.setColorAt(1, orange);
        p.setPen(Qt::NoPen);
        p.setBrush(gc);
        p.drawPath(pc);
        if (lc > 30) {   // vitre
            QPainterPath vitre;
            vitre.moveTo(cab.left() + lc * 0.45, cab.top() + 7);
            vitre.lineTo(cab.left() + lc * 0.56, cab.top() + 7);
            vitre.lineTo(cab.right() - 5, cab.top() + cab.height() * 0.45);
            vitre.lineTo(cab.left() + lc * 0.45, cab.top() + cab.height() * 0.45);
            vitre.closeSubpath();
            p.setBrush(QColor(226, 244, 240, 235));
            p.drawPath(vitre);
            p.setBrush(QColor(255, 236, 150));
            p.drawEllipse(QPointF(cab.right() - 3, cab.bottom() - 10), 3, 3);   // phare
        }
    }

    // caisse (le bouton) : pétrole, brillance, nom de l'atelier
    {
        QLinearGradient gb(caisse.topLeft(), caisse.bottomLeft());
        gb.setColorAt(0, QColor("#1DA19F"));
        gb.setColorAt(1, petroleFonce);
        p.setPen(Qt::NoPen);
        p.setBrush(gb);
        const double ray = (1 - serre) * hBouton / 2 + serre * 10;
        p.drawRoundedRect(caisse, ray, ray);
        p.setBrush(QColor(255, 255, 255, 40));
        p.drawRoundedRect(QRectF(caisse.left() + 8, caisse.top() + 4, caisse.width() - 16, caisse.height() * 0.32), ray * 0.7, ray * 0.7);
        QFont f("DS Manrope");
        f.setBold(true);
        f.setPixelSize(15);
        p.setFont(f);
        p.setPen(QColor(255, 255, 255, int(255 * (1 - serre))));
        p.drawText(caisse, Qt::AlignCenter, QString::fromUtf8("Passer la commande  ›"));
        if (serre > 0) {
            QFont fm("DS Playfair");
            fm.setBold(true);
            fm.setPixelSize(16);
            p.setFont(fm);
            p.setPen(QColor(255, 253, 248, int(255 * serre)));
            p.drawText(caisse.adjusted(0, 6, 0, -caisse.height() / 2 + 6), Qt::AlignCenter, "Dar el san3aa");
            QFont fn("DS Manrope");
            fn.setPixelSize(11);
            fn.setBold(true);
            p.setFont(fn);
            p.setPen(QColor(menthe.red(), menthe.green(), menthe.blue(), int(255 * serre)));
            p.drawText(caisse.adjusted(0, caisse.height() / 2 - 2, 0, -4), Qt::AlignCenter, m_numero);
        }
    }

    // roues (elles tournent pendant la course)
    if (cabine > 0.2) {
        const double a = (cabine - 0.2) / 0.8;
        for (double xr : {caisse.left() + 30, caisse.right() - 22, caisse.right() + 4 + 64 * cabine - 18}) {
            const QPointF c(xr, yRoute + 12);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(22, 54, 58, int(255 * a)));
            p.drawEllipse(c, 11, 11);
            p.setBrush(QColor(230, 230, 225, int(255 * a)));
            p.drawEllipse(c, 4.5, 4.5);
            p.setPen(QPen(QColor(120, 130, 128, int(255 * a)), 1.6));
            const double ang = avance / 11.0;
            for (int k = 0; k < 3; ++k) {
                const double b = ang + k * 2.094;
                p.drawLine(c, c + QPointF(std::cos(b) * 8, std::sin(b) * 8));
            }
        }
    }

    // 3) « Commande passée ✓ »
    const double ok = etape(t, 2.15, 0.55);
    if (ok > 0) {
        const QPointF cc(carte.left() + 70, carte.top() + 92);
        const double r = 30 * rebondCamion(ok);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(19, 135, 138, int(40 * ok)));
        p.drawEllipse(cc, r + 10, r + 10);
        p.setBrush(petrole);
        p.drawEllipse(cc, r, r);
        const double trace = etape(t, 2.4, 0.35);
        if (trace > 0) {
            QPainterPath coche;
            coche.moveTo(cc + QPointF(-12, 1));
            coche.lineTo(cc + QPointF(-3, 10));
            coche.lineTo(cc + QPointF(14, -9));
            QPainterPath partiel;
            const int n = 30;
            for (int i = 0; i <= int(n * trace); ++i) {
                const QPointF q = coche.pointAtPercent(double(i) / n);
                if (i == 0) partiel.moveTo(q); else partiel.lineTo(q);
            }
            p.setPen(QPen(Qt::white, 4.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPath(partiel);
        }
        const double txt = douxSortie(etape(t, 2.35, 0.45));
        const double dx = 18 * (1 - txt);
        p.setOpacity(opacite * txt);
        QFont ft("DS Playfair");
        ft.setBold(true);
        ft.setPixelSize(26);
        p.setFont(ft);
        p.setPen(encre);
        p.drawText(QRectF(carte.left() + 120 + dx, carte.top() + 52, carte.width() - 280, 36), Qt::AlignLeft | Qt::AlignVCenter,
                   QString::fromUtf8("Commande passée"));
        QFont fs("DS Manrope");
        fs.setPixelSize(13);
        p.setFont(fs);
        p.setPen(gris);
        p.drawText(QRectF(carte.left() + 120 + dx, carte.top() + 90, carte.width() - 280, 22), Qt::AlignLeft | Qt::AlignVCenter,
                   m_arrivee);
        p.drawText(QRectF(carte.left() + 32, carte.top() + 140, carte.width() - 64, 22), Qt::AlignCenter,
                   QFontMetrics(fs).elidedText(m_detail, Qt::ElideRight, int(carte.width() - 64)));
        QFont fc("DS Manrope");
        fc.setPixelSize(10);
        fc.setBold(true);
        fc.setLetterSpacing(QFont::AbsoluteSpacing, 1.5);
        p.setFont(fc);
        p.setPen(gris);
        p.drawText(QRectF(carte.right() - 160, carte.top() + 56, 130, 16), Qt::AlignRight, "COMMANDE");
        QFont fnum("DS Manrope");
        fnum.setPixelSize(17);
        fnum.setBold(true);
        p.setFont(fnum);
        p.setPen(orange);
        p.drawText(QRectF(carte.right() - 190, carte.top() + 74, 160, 24), Qt::AlignRight, m_numero);
        // marque de l'atelier en bas
        QFont fm("DS Playfair Italic");
        fm.setPixelSize(13);
        p.setFont(fm);
        p.setPen(petrole);
        p.drawText(QRectF(carte.left(), carte.bottom() - 34, carte.width(), 20), Qt::AlignCenter,
                   QString::fromUtf8("Merci · Dar el san3aa prépare votre livraison"));
    }
}
