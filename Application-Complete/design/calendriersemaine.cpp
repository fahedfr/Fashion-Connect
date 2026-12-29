#include "calendriersemaine.h"
#include "langue.h"
#include "parametres.h"   // ModeSombre : textes dessinés lisibles en mode sombre

#include <QFontMetricsF>
#include <QHelpEvent>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QToolTip>

#include <algorithm>

namespace {
const QColor TEAL("#13878A"), NUIT("#0F6F74"), TEXTE("#16363A"), GRIS("#4B6461"), TRAIT("#EAE2D5"), CREME("#FAF6EF"),
    ORANGE("#E2712B");
const qreal LARGEUR_HEURES = 58, HAUT_JOURS = 58, HAUTEUR_PUCE = 24;

QFont policeCal(int px, bool gras = false)
{
    QFont f("DS Manrope");
    f.setPixelSize(px);
    f.setBold(gras);
    return f;
}
// fond d'un créneau : sa couleur en très clair, ou en très foncé en mode sombre
QColor fondDe(const QColor &c)
{
    if (ModeSombre::actif())
        return QColor::fromRgbF(0.08 + c.redF() * 0.22, 0.15 + c.greenF() * 0.18, 0.16 + c.blueF() * 0.18);
    return QColor::fromRgbF(1 - (1 - c.redF()) * 0.16, 1 - (1 - c.greenF()) * 0.16, 1 - (1 - c.blueF()) * 0.16);
}
// titre d'un créneau, lisible sur ce fond
QColor titreDe(const QColor &c) { return ModeSombre::actif() ? c.lighter(c.lightnessF() < 0.4 ? 210 : 150) : c.darker(140); }
} // namespace

CalendrierSemaine::CalendrierSemaine(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumSize(640, 460);
    m_lundi = QDate::currentDate().addDays(1 - QDate::currentDate().dayOfWeek());
    m_minuteur = new QTimer(this);
    m_minuteur->setInterval(60000);
    connect(m_minuteur, &QTimer::timeout, this, qOverload<>(&QWidget::update));
}

void CalendrierSemaine::setSemaine(const QDate &lundi, int nbJours)
{
    m_lundi = lundi;
    m_nbJours = qBound(1, nbJours, 7);
    calculer();
    update();
}

void CalendrierSemaine::setHeures(int premiere, int derniere)
{
    m_premiere = qBound(0, premiere, 23);
    m_derniere = qBound(m_premiere + 1, derniere, 24);
    calculer();
    update();
}

void CalendrierSemaine::setEvenements(const QList<EvenementCalendrier> &evenements)
{
    m_ev = evenements;
    m_survol = -1;
    calculer();
    update();
}

void CalendrierSemaine::showEvent(QShowEvent *) { m_minuteur->start(); calculer(); }
void CalendrierSemaine::hideEvent(QHideEvent *) { m_minuteur->stop(); }

QRectF CalendrierSemaine::zoneGrille() const
{
    return QRectF(margeGauche(), HAUT_JOURS + m_hauteurBande, width() - margeGauche() - 8,
                  height() - HAUT_JOURS - m_hauteurBande - 16);
}

qreal CalendrierSemaine::margeGauche() const
{
    return m_liste ? 10 : LARGEUR_HEURES;   // en liste, pas de colonne des heures
}

void CalendrierSemaine::setModeListe(bool liste)
{
    if (m_liste == liste) return;
    m_liste = liste;
    calculer();
    update();
}

qreal CalendrierSemaine::yHeure(const QTime &t) const
{
    const QRectF g = zoneGrille();
    const qreal minutes = (t.hour() - m_premiere) * 60 + t.minute();
    return g.top() + g.height() * qBound(0.0, minutes / ((m_derniere - m_premiere) * 60.0), 1.0);
}

void CalendrierSemaine::calculer()
{
    m_places.clear();
    // bande « journée » : autant de lignes que le jour le plus chargé (au plus 3)
    int maxJournee = 0;
    for (int j = 0; j < m_nbJours; ++j) {
        const QDate d = m_lundi.addDays(j);
        int n = 0;
        for (const auto &e : m_ev) if (!m_liste && e.jour == d && !e.debut.isValid()) ++n;   // en liste : tout est empilé
        maxJournee = qMax(maxJournee, n);
    }
    m_hauteurBande = maxJournee ? 8 + qMin(maxJournee, 3) * (HAUTEUR_PUCE + 4) : 0;
    const QRectF g = zoneGrille();
    const qreal lJour = g.width() / m_nbJours;
    for (int j = 0; j < m_nbJours; ++j) {
        const QDate d = m_lundi.addDays(j);
        const qreal x = g.left() + j * lJour;
        // journée
        int k = 0;
        for (int i = 0; i < m_ev.size(); ++i) {
            if (m_liste || m_ev[i].jour != d || m_ev[i].debut.isValid()) continue;
            if (k < 3) m_places << Place{i, QRectF(x + 4, HAUT_JOURS + 4 + k * (HAUTEUR_PUCE + 4), lJour - 8, HAUTEUR_PUCE)};
            ++k;
        }
        // créneaux avec heures : colonnes côte à côte quand ils se chevauchent
        QList<int> idx;
        for (int i = 0; i < m_ev.size(); ++i)
            if (m_ev[i].jour == d && (m_liste || m_ev[i].debut.isValid())) idx << i;
        std::stable_sort(idx.begin(), idx.end(), [this](int a, int b) {
            const bool ja = !m_ev[a].debut.isValid(), jb = !m_ev[b].debut.isValid();
            if (ja != jb) return ja;   // la journée d'abord
            return m_ev[a].debut < m_ev[b].debut;
        });
        if (m_liste) {   // cartes empilées, toute la largeur du jour
            const qreal ecart = 6;
            const qreal h = idx.isEmpty() ? 0 : qBound<qreal>(40, (g.height() - 6 - ecart * idx.size()) / idx.size(), 96);
            qreal y = g.top() + 6;
            for (int i : idx) {
                m_places << Place{i, QRectF(x + 4, y, lJour - 8, h)};
                y += h + ecart;
            }
            continue;
        }
        int debutGroupe = 0;
        while (debutGroupe < idx.size()) {
            // groupe de créneaux qui se chevauchent
            QTime finGroupe = m_ev[idx[debutGroupe]].fin;
            int finIdx = debutGroupe + 1;
            while (finIdx < idx.size() && m_ev[idx[finIdx]].debut < finGroupe) {
                finGroupe = qMax(finGroupe, m_ev[idx[finIdx]].fin);
                ++finIdx;
            }
            QList<QTime> colonnes;   // fin du dernier créneau de chaque colonne
            QList<int> colonneDe;
            for (int k2 = debutGroupe; k2 < finIdx; ++k2) {
                const auto &e = m_ev[idx[k2]];
                int c = 0;
                while (c < colonnes.size() && colonnes[c] > e.debut) ++c;
                if (c == colonnes.size()) colonnes << e.fin; else colonnes[c] = e.fin;
                colonneDe << c;
            }
            const int nc = qMax(1, int(colonnes.size()));
            for (int k2 = debutGroupe; k2 < finIdx; ++k2) {
                const auto &e = m_ev[idx[k2]];
                const qreal lc = (lJour - 8) / nc;
                const qreal y1 = yHeure(e.debut), y2 = qMax(y1 + 22, yHeure(e.fin.isValid() ? e.fin : e.debut.addSecs(3600)));
                m_places << Place{idx[k2], QRectF(x + 4 + colonneDe[k2 - debutGroupe] * lc, y1 + 2, lc - 4, y2 - y1 - 4)};
            }
            debutGroupe = finIdx;
        }
    }
}

int CalendrierSemaine::evenementSous(const QPointF &p) const
{
    for (int i = m_places.size() - 1; i >= 0; --i)
        if (m_places[i].rect.contains(p)) return i;
    return -1;
}

void CalendrierSemaine::paintEvent(QPaintEvent *)
{
    if (m_places.isEmpty() && !m_ev.isEmpty()) calculer();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    const QRectF g = zoneGrille();
    const qreal lJour = g.width() / m_nbJours;
    const QDate aujourdhui = QDate::currentDate();
    const QLocale loc(Langue::arabe() ? QLocale::Arabic : Langue::anglais() ? QLocale::English : QLocale::French);

    // en-tête des jours : « Lun » + numéro ; aujourd'hui en pastille pétrole
    for (int j = 0; j < m_nbJours; ++j) {
        const QDate d = m_lundi.addDays(j);
        const QRectF c(g.left() + j * lJour, 0, lJour, HAUT_JOURS);
        const bool auj = d == aujourdhui;
        QString nom = loc.toString(d, "ddd");
        if (!nom.isEmpty()) nom[0] = nom[0].toUpper();
        nom.remove('.');
        p.setFont(policeCal(11, true));
        p.setPen(auj ? TEAL : ModeSombre::texte(GRIS));
        Langue::drawText(p, QRectF(c.left(), 6, c.width(), 16), Qt::AlignCenter, nom);
        const QRectF rond(c.center().x() - 16, 24, 32, 28);
        if (auj) {
            QPainterPath r;
            r.addRoundedRect(rond, 10, 10);
            p.fillPath(r, TEAL);
        }
        p.setFont(policeCal(17, true));
        p.setPen(auj ? QColor(Qt::white) : ModeSombre::texte(TEXTE));
        p.drawText(rond, Qt::AlignCenter, QString("%1").arg(d.day(), 2, 10, QChar('0')));
        if (j > 0) {
            p.setPen(QPen(ModeSombre::bordure(TRAIT), 1));
            p.drawLine(QPointF(c.left(), HAUT_JOURS), QPointF(c.left(), height() - 8));
        }
        if (d.dayOfWeek() == 7)   // dimanche : atelier fermé
            p.fillRect(QRectF(c.left() + 1, HAUT_JOURS, lJour - 1, height() - HAUT_JOURS - 8), QColor(243, 237, 227, 140));
    }
    p.setPen(QPen(ModeSombre::bordure(TRAIT), 1));
    p.drawLine(QPointF(margeGauche(), HAUT_JOURS), QPointF(width() - 8, HAUT_JOURS));
    if (m_hauteurBande > 0) {
        p.setFont(policeCal(10, true));
        p.setPen(ModeSombre::texte(GRIS));
        Langue::drawText(p, QRectF(0, HAUT_JOURS, margeGauche() - 8, m_hauteurBande), Qt::AlignRight | Qt::AlignVCenter,
                         "Journée");
        p.setPen(QPen(ModeSombre::bordure(TRAIT), 1));
        p.drawLine(QPointF(margeGauche(), g.top()), QPointF(width() - 8, g.top()));
    }

    // heures
    for (int h = m_premiere; !m_liste && h <= m_derniere; ++h) {
        const qreal y = yHeure(QTime(h == 24 ? 23 : h, h == 24 ? 59 : 0));
        p.setPen(ModeSombre::texte(GRIS));
        p.setFont(policeCal(11));
        if (h < m_derniere)
            p.drawText(QRectF(0, y - 8, margeGauche() - 10, 16), Qt::AlignRight | Qt::AlignVCenter, QString("%1:00").arg(h, 2, 10, QChar('0')));
        p.setPen(QPen(ModeSombre::bordure(h == m_premiere ? TRAIT : QColor("#F1EBE1")), 1));
        p.drawLine(QPointF(margeGauche(), y), QPointF(width() - 8, y));
    }

    // créneaux
    for (int k = 0; k < m_places.size(); ++k) {
        const EvenementCalendrier &e = m_ev[m_places[k].index];
        const QRectF r = m_places[k].rect;
        const bool survol = k == m_survol;
        const QColor accent = e.couleur.isValid() ? e.couleur : TEAL;
        QPainterPath forme;
        forme.addRoundedRect(r, 8, 8);
        p.fillPath(forme, survol ? (ModeSombre::actif() ? fondDe(accent).lighter(118) : fondDe(accent).darker(104)) : fondDe(accent));
        p.setPen(QPen(survol ? accent : ModeSombre::actif() ? accent.darker(140) : accent.lighter(150), 1));
        p.drawPath(forme);
        p.fillRect(QRectF(r.left(), r.top() + 6, 3, qMax(4.0, r.height() - 12)), accent);
        const QRectF t = r.adjusted(10, 4, -6, -4);
        if (!e.debut.isValid() && r.height() < 36) {   // bande « journée »
            p.setFont(policeCal(11, true));
            p.setPen(titreDe(accent));
            Langue::drawText(p, t, Qt::AlignLeft | Qt::AlignVCenter, QFontMetricsF(policeCal(11, true)).elidedText(e.titre, Qt::ElideRight, t.width()));
            continue;
        }
        const QString heures = !e.debut.isValid() ? Langue::tr(QStringLiteral("Dans la journée"))
                                                  : e.debut.toString("HH:mm") + " – " + (e.fin.isValid() ? e.fin.toString("HH:mm") : QString());
        p.setFont(policeCal(12, true));
        p.setPen(titreDe(accent));
        const QFontMetricsF fm(policeCal(12, true));
        qreal y = t.top();
        Langue::drawText(p, QRectF(t.left(), y, t.width(), 16), Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(e.titre, Qt::ElideRight, t.width()));
        y += 17;
        if (y + 14 <= t.bottom()) {
            p.setFont(policeCal(10));
            p.setPen(ModeSombre::texte(GRIS));
            p.drawText(QRectF(t.left(), y, t.width(), 14), Qt::AlignLeft | Qt::AlignVCenter, heures);
            y += 15;
        }
        if (!e.detail.isEmpty() && y + 14 <= t.bottom()) {
            p.setFont(policeCal(10));
            p.setPen(ModeSombre::texte(GRIS));
            Langue::drawText(p, QRectF(t.left(), y, t.width(), 14), Qt::AlignLeft | Qt::AlignVCenter,
                             QFontMetricsF(policeCal(10)).elidedText(e.detail, Qt::ElideRight, t.width()));
            y += 15;
        }
        // pastilles des personnes, en bas à gauche
        if (!e.initiales.isEmpty() && y + 20 <= t.bottom() + 2) {
            qreal x = t.left();
            const int nbMax = qMax(1, int((t.width() - 6) / 17) - 1);   // ce qui tient dans la largeur
            const int nb = e.initiales.size();
            for (int i = 0; i < nb && i < nbMax; ++i) {
                const bool reste = (i == nbMax - 1 && nb > nbMax);
                const QRectF rond(x, t.bottom() - 20, 20, 20);
                p.setPen(QPen(Qt::white, 1.5));
                p.setBrush(reste ? QColor("#4B6461") : (i % 2 == 0 ? accent : accent.darker(118)));
                p.drawEllipse(rond);
                p.setPen(Qt::white);
                p.setFont(policeCal(reste ? 8 : 9, true));
                p.drawText(rond, Qt::AlignCenter, reste ? QString("+%1").arg(nb - nbMax + 1) : e.initiales[i].left(2).toUpper());
                x += 17;
            }
            p.setBrush(Qt::NoBrush);
        }
    }

    // heure actuelle : trait orange avec un point (seulement si aujourd'hui est affiché)
    const int jAuj = m_lundi.daysTo(aujourdhui);
    const QTime maintenant = QTime::currentTime();
    if (!m_liste && jAuj >= 0 && jAuj < m_nbJours && maintenant.hour() >= m_premiere && maintenant.hour() < m_derniere) {
        const qreal y = yHeure(maintenant);
        p.setPen(QPen(ORANGE, 1.5));
        p.drawLine(QPointF(g.left(), y), QPointF(g.right(), y));
        p.setPen(Qt::NoPen);
        p.setBrush(ORANGE);
        p.drawEllipse(QPointF(g.left() + jAuj * lJour + 2, y), 4.5, 4.5);
    }
}

bool CalendrierSemaine::event(QEvent *e)
{
    if (e->type() == QEvent::ToolTip) {
        auto *he = static_cast<QHelpEvent *>(e);
        const int k = evenementSous(he->pos());
        if (k >= 0) {
            const EvenementCalendrier &ev = m_ev[m_places[k].index];
            QString t = "<b>" + ev.titre.toHtmlEscaped() + "</b>";
            if (ev.debut.isValid()) t += "<br>" + ev.debut.toString("HH:mm") + " – " + ev.fin.toString("HH:mm");
            if (!ev.infobulle.isEmpty()) t += "<br>" + ev.infobulle;
            else if (!ev.detail.isEmpty()) t += "<br>" + ev.detail.toHtmlEscaped();
            QToolTip::showText(he->globalPos(), t, this);
        } else {
            QToolTip::hideText();
        }
        return true;
    }
    return QWidget::event(e);
}

void CalendrierSemaine::mouseMoveEvent(QMouseEvent *e)
{
    const int k = evenementSous(e->position());
    if (k != m_survol) {
        m_survol = k;
        setCursor(k >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
}

void CalendrierSemaine::leaveEvent(QEvent *)
{
    m_survol = -1;
    update();
}

void CalendrierSemaine::mousePressEvent(QMouseEvent *e)
{
    const int k = evenementSous(e->position());
    if (k >= 0 && e->button() == Qt::LeftButton && clicEvenement)
        clicEvenement(m_ev[m_places[k].index]);
}

void CalendrierSemaine::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (evenementSous(e->position()) >= 0 || !doubleClicVide) return;
    const QRectF g = zoneGrille();
    if (e->position().x() < g.left() || e->position().y() < HAUT_JOURS) return;
    const int j = qBound(0, int((e->position().x() - g.left()) / (g.width() / m_nbJours)), m_nbJours - 1);
    QTime t;
    if (e->position().y() >= g.top()) {
        const int minutes = int((e->position().y() - g.top()) / g.height() * (m_derniere - m_premiere) * 60);
        t = QTime(m_premiere, 0).addSecs((minutes / 30) * 30 * 60);
    }
    doubleClicVide(m_lundi.addDays(j), t);
}
