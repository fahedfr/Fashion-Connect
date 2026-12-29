// =============================================================================
//  MODULE CLIENT - petits éléments graphiques : voir clientgraphique.h
// =============================================================================
#include "clientgraphique.h"
#include "cadre.h"
#include "design.h"
#include "langue.h"
#include "parametres.h"      // ModeSombre
#include "survolanneau.h"
#include <QApplication>
#include <QHash>
#include <QHeaderView>
#include <QLayout>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QScrollBar>
#include <QTableWidget>
#include <QToolTip>
#include <QVBoxLayout>
#include <QtMath>

namespace ClientUi {

QString montant3(double v) { return QLocale(QLocale::French).toString(v, 'f', 3) + " DT"; }

QString montantCourt(double v)
{
    QString s = QLocale(QLocale::French).toString(v, 'f', 3);
    while (s.endsWith('0')) s.chop(1);
    if (s.endsWith(',')) s.chop(1);
    return s;
}

QString montantRond(double v) { return QLocale(QLocale::French).toString(qRound64(v)); }

QString initiales(const QString &nom)
{
    QString s;
    for (const QString &mot : nom.split(' ', Qt::SkipEmptyParts))
        if (s.size() < 2 && mot.at(0).isLetterOrNumber()) s += mot.at(0).toUpper();
    return s;
}

QString villePropre(const QString &ville)
{
    const QString v = ville.trimmed();
    return v.left(1).toUpper() + v.mid(1);
}

QString attendue(const SuiviClient &s)
{
    if (!s.actif() || s.rythme <= 0) return QString();
    const int j = s.joursAttendue();
    if (j == 0) return "Aujourd'hui";
    if (j > 0) return j == 1 ? QString("Demain") : QString("Dans %1 jours").arg(j);
    return j == -1 ? QString("Retard 1 jour") : QString("Retard %1 jours").arg(-j);
}

QString couleurAttendue(const SuiviClient &s)
{
    return s.aRelancer() ? "#B4432F" : s.joursAttendue() <= 7 ? "#B9561A" : "#13878A";
}

QString nomMois(int mois)
{
    static const QStringList noms = {"janv", "févr", "mars", "avr", "mai", "juin", "juil", "août", "septembre", "oct", "nov", "déc"};
    const QString nom = Langue::tr(noms[mois - 1]);        // « sept » seul serait traduit comme le chiffre 7
    return mois == 9 && !Langue::arabe() ? nom.left(Langue::anglais() ? 3 : 4) : nom;
}

QLabel *rond(const QString &nom, int cote, bool actif)
{
    auto *l = new QLabel(initiales(nom));
    l->setFixedSize(cote, cote);
    l->setAlignment(Qt::AlignCenter);
    l->setAttribute(Qt::WA_TransparentForMouseEvents);
    l->setStyleSheet(QString("background:%1;color:%2;border-radius:%3px;font-size:%4px;font-weight:bold;")
                         .arg(actif ? "#E4EFEA" : "#EAE2D5", actif ? "#0F6F74" : "#4B6461").arg(cote / 2).arg(cote >= 40 ? 15 : 11));
    return l;
}

QProgressBar *jauge(int pourcent, int hauteur)
{
    auto *b = new QProgressBar;
    b->setRange(0, 100);
    b->setValue(qBound(0, pourcent, 100));
    b->setTextVisible(false);
    b->setFixedHeight(hauteur);
    b->setAttribute(Qt::WA_TransparentForMouseEvents);
    b->setStyleSheet(QString("QProgressBar{background:#F3EDE3;border:none;border-radius:%1px;min-height:%2px;max-height:%2px;}"
                             "QProgressBar::chunk{background:%3;border-radius:%1px;}")
                         .arg(hauteur / 2).arg(hauteur)
                         .arg(pourcent > 100 ? "#B4432F" : pourcent >= 70 ? "#E2712B" : "#13878A"));
    return b;
}

void vider(QLayout *l)
{
    while (QLayoutItem *it = l->takeAt(0)) {
        if (QWidget *w = it->widget()) {
            w->hide();
            w->deleteLater();                  // un de ses boutons peut être en train d'appeler
        } else if (QLayout *sous = it->layout()) {
            vider(sous);
        }
        delete it;
    }
}

QTableWidget *tableau(const QStringList &colonnes, QWidget *parent)
{
    auto *t = new QTableWidget(0, int(colonnes.size()), parent);
    t->setHorizontalHeaderLabels(colonnes);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(52);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->setFocusPolicy(Qt::NoFocus);
    t->setShowGrid(false);
    t->setFrameShape(QFrame::NoFrame);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    barreDefilement(t);
    QHeaderView *h = t->horizontalHeader();
    h->setSectionResizeMode(QHeaderView::Fixed);
    h->setHighlightSections(false);
    h->setSectionsClickable(false);
    h->setFixedHeight(36);
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->setStyleSheet("QTableWidget{background:rgba(255,255,255,0.55);border:none;border-radius:10px;color:#16363A;font-size:12px;outline:0;}"
                     "QTableWidget::item{padding-left:8px;border-bottom:1px solid #EAE2D5;}"
                     "QHeaderView{background:transparent;}"
                     "QHeaderView::section{background:#F3EDE3;color:#16363A;border:none;padding:0 8px;font-size:11px;font-weight:bold;}");
    return t;
}

QPushButton *boutonLigne(const QString &texte, bool principal)
{
    auto *b = new QPushButton(texte);
    b->setCursor(Qt::PointingHandCursor);
    b->setFixedHeight(30);
    b->setStyleSheet(principal
        ? "QPushButton{background:#13878A;color:#FFFDF8;border:1px solid #13878A;border-radius:8px;font-weight:bold;font-size:12px;padding:0 12px;}"
          "QPushButton:hover{background:#0F6F74;}QPushButton:pressed{background:#0F6F74;}"
        : "QPushButton{background:#FFFDF8;color:#13878A;border:1px solid #DCD2C1;border-radius:8px;font-weight:bold;font-size:12px;padding:0 12px;}"
          "QPushButton:hover{background:#F3EDE3;}QPushButton:pressed{background:#EAE2D5;}"
          "QPushButton:disabled{color:#8C918A;border-color:#EAE2D5;}");
    return b;
}

} // namespace ClientUi

namespace {
QFont policePx(int pixels, bool gras = false)
{
    QFont f("DS Manrope");
    f.setPixelSize(pixels);
    f.setBold(gras);
    return f;
}
const qreal EPAISSEUR_ANNEAU = 18;
const int LIGNE_LEGENDE = 22;
}

// =============================================================================
//  ANNEAU
// =============================================================================
AnneauClients::AnneauClients(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setMouseTracking(true);
}

void AnneauClients::setParts(const QList<Part> &parts, const QString &centre, const QString &sousCentre)
{
    m_parts = parts;
    m_centre = centre;
    m_sousCentre = sousCentre;
    m_survol = -1;
    update();
}

double AnneauClients::total() const
{
    double t = 0;
    for (const Part &p : m_parts) t += p.valeur;
    return t;
}

QRectF AnneauClients::cercle() const
{
    const qreal d = qMin<qreal>(height() - 8, 104);
    return QRectF(2, (height() - d) / 2, d, d);
}

int AnneauClients::partSous(const QPointF &pos) const
{
    const QRectF c = cercle();
    QList<double> valeurs;
    for (const Part &p : m_parts) valeurs << p.valeur;
    const qreal e = EPAISSEUR_ANNEAU / 2;
    const int i = SurvolAnneau::partSous(pos, c.adjusted(e, e, -e, -e), EPAISSEUR_ANNEAU, valeurs);
    if (i >= 0) return i;
    const qreal y0 = (height() - m_parts.size() * LIGNE_LEGENDE) / 2.0;
    if (pos.x() < c.right() + 14 || pos.y() < y0) return -1;
    const int l = int((pos.y() - y0) / LIGNE_LEGENDE);
    return l < m_parts.size() ? l : -1;
}

void AnneauClients::mouseMoveEvent(QMouseEvent *e)
{
    const int i = partSous(e->position());
    if (i != m_survol) { m_survol = i; update(); }
    if (i < 0) { QToolTip::hideText(); unsetCursor(); return; }
    setCursor(clic && !m_parts[i].cible.isEmpty() ? Qt::PointingHandCursor : Qt::ArrowCursor);
    const double t = total();
    QToolTip::showText(e->globalPosition().toPoint(),
                       QString("<b>%1</b><br>%2 DT · %3 %").arg(Langue::tr(m_parts[i].libelle).toHtmlEscaped(),
                                                                ClientUi::montantRond(m_parts[i].valeur))
                           .arg(t > 0 ? qRound(100.0 * m_parts[i].valeur / t) : 0), this);
}

void AnneauClients::mousePressEvent(QMouseEvent *e)
{
    const int i = partSous(e->position());
    if (e->button() == Qt::LeftButton && i >= 0 && clic && !m_parts[i].cible.isEmpty()) clic(m_parts[i].cible);
}

void AnneauClients::leaveEvent(QEvent *)
{
    m_survol = -1;
    QToolTip::hideText();
    update();
}

void AnneauClients::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF c = cercle();
    const qreal e = EPAISSEUR_ANNEAU;
    const QRectF arc = c.adjusted(e / 2, e / 2, -e / 2, -e / 2);
    const double t = total();
    p.setPen(QPen(ModeSombre::fond(QColor("#E4EFEA")), e));
    p.drawEllipse(arc);
    int debut = 90 * 16;
    for (int k = 0; t > 0 && k < m_parts.size(); ++k) {
        if (m_parts[k].valeur <= 0) continue;
        const int angle = -qRound(360.0 * 16 * m_parts[k].valeur / t);
        p.setPen(QPen(m_parts[k].couleur, k == m_survol ? e + 5 : e, Qt::SolidLine, Qt::FlatCap));
        p.drawArc(arc, debut, angle);
        debut += angle;
    }
    p.setPen(ModeSombre::texte(QColor("#0F6F74")));
    p.setFont(policePx(m_centre.size() > 5 ? 15 : 20, true));
    Langue::drawText(p, c.adjusted(0, -10, 0, -10), Qt::AlignCenter, m_centre);
    p.setPen(ModeSombre::texte(QColor("#4B6461")));
    p.setFont(policePx(10));
    Langue::drawText(p, c.adjusted(0, 16, 0, 16), Qt::AlignCenter, m_sousCentre);

    const qreal x = c.right() + 14;
    qreal y = (height() - m_parts.size() * LIGNE_LEGENDE) / 2.0;
    for (const Part &part : std::as_const(m_parts)) {
        p.setPen(Qt::NoPen);
        p.setBrush(part.couleur);
        p.drawEllipse(QPointF(x + 4, y + 11), 4, 4);
        const QFont gras = policePx(11, true);
        p.setFont(gras);
        p.setPen(ModeSombre::texte(QColor("#0F6F74")));
        const QString nom = QFontMetrics(gras).elidedText(Langue::tr(part.libelle), Qt::ElideRight, int(width() - x - 14 - 34));
        p.drawText(QRectF(x + 14, y, width() - x - 14 - 32, LIGNE_LEGENDE), Qt::AlignVCenter | Qt::AlignLeft | Qt::AlignAbsolute, ClientUi::isoler(nom));
        p.setFont(policePx(11));
        p.setPen(ModeSombre::texte(QColor("#4B6461")));
        p.drawText(QRectF(width() - 38, y, 36, LIGNE_LEGENDE), Qt::AlignVCenter | Qt::AlignRight | Qt::AlignAbsolute,
                   QString("%1 %").arg(t > 0 ? qRound(100.0 * part.valeur / t) : 0));
        y += LIGNE_LEGENDE;
    }
}

// =============================================================================
//  LE FIL DES COMMANDES : 12 mois cousus d'une fleur par commande.
//  La taille de la fleur suit le montant ; brique = facture en retard ; contour = pas encore livrée ;
//  la fleur orange en pointillés est la prochaine commande attendue d'après le rythme de la boutique.
// =============================================================================
FilCommandes::FilCommandes(const SuiviClient &suivi, QWidget *parent) : QWidget(parent), m_suivi(suivi)
{
    setMinimumHeight(134);
    setMouseTracking(true);
    const QDate auj = QDate::currentDate();
    m_debut = auj.addMonths(-12);
    m_fin = auj.addDays(30);
    if (m_suivi.actif() && m_suivi.prochaine.isValid()) m_fin = qMax(m_fin, m_suivi.prochaine.addDays(15));
}

double FilCommandes::abscisse(const QDate &d) const
{
    const double part = double(m_debut.daysTo(d)) / qMax<qint64>(1, m_debut.daysTo(m_fin));
    const double x = 18 + part * (width() - 36);
    return isRightToLeft() ? width() - x : x;       // en arabe, le temps va de droite à gauche
}

void FilCommandes::placer()
{
    m_noeuds.clear();
    double maximum = 1;
    for (const CommandeSuivie &c : m_suivi.commandes)
        if (c.date >= m_debut) maximum = qMax(maximum, c.ht);
    const double y = height() / 2.0 - 4;
    for (int i = 0; i < m_suivi.commandes.size(); ++i) {
        const CommandeSuivie &c = m_suivi.commandes[i];
        if (c.date < m_debut) continue;
        Noeud n{QPointF(abscisse(c.date), y), 9.0 + 10.0 * qSqrt(qMax(0.0, c.ht) / maximum), i};
        // deux commandes du même jour (ou presque) : l'une au-dessus de l'autre
        for (int k = m_noeuds.size() - 1, cote = -1; k >= 0; --k) {
            const QPointF e = m_noeuds[k].centre - n.centre;
            if (qHypot(e.x(), e.y()) < (n.rayon + m_noeuds[k].rayon) * 0.75) {
                n.centre.ry() = y + cote * (n.rayon + m_noeuds[k].rayon) * 0.9;
                if (cote > 0) break;
                cote = 1;
                k = int(m_noeuds.size());
            }
        }
        m_noeuds << n;
    }
    if (m_suivi.actif() && m_suivi.prochaine.isValid())
        m_noeuds << Noeud{QPointF(abscisse(qMax(m_suivi.prochaine, m_debut)), y), 14.0, -1};
}

void FilCommandes::resizeEvent(QResizeEvent *) { placer(); }

int FilCommandes::noeudSous(const QPointF &pos) const
{
    for (int i = int(m_noeuds.size()) - 1; i >= 0; --i)
        if (QLineF(pos, m_noeuds[i].centre).length() <= m_noeuds[i].rayon + 3) return i;
    return -1;
}

void FilCommandes::mouseMoveEvent(QMouseEvent *e)
{
    const int i = noeudSous(e->position());
    if (i != m_survol) { m_survol = i; update(); }
    if (i < 0) { QToolTip::hideText(); unsetCursor(); return; }
    const int n = m_noeuds[i].commande;
    setCursor(n >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    QString texte;
    if (n < 0) {
        texte = QString("<b>%1</b><br>%2 · %3").arg(Langue::tr("Prochaine commande attendue"), m_suivi.prochaine.toString("dd/MM/yyyy"),
                                                    Langue::tr(ClientUi::attendue(m_suivi)));
    } else {
        const CommandeSuivie &c = m_suivi.commandes[n];
        const QString paiement = c.reste <= 0.0005 ? QString("Payée")
                                 : c.joursRetard() > 0 ? QString("Paiement en retard de %1 jours").arg(c.joursRetard()) : QString("À payer");
        texte = QString("<b>%1</b> · %2<br>%3 · %4<br>%5").arg(c.id, c.date.toString("dd/MM/yyyy"), ClientUi::montant3(ttcDepuisHt(c.ht)) + " TTC",
                                                               Langue::tr(c.statut), Langue::tr(paiement));
    }
    QToolTip::showText(e->globalPosition().toPoint(), texte, this);
}

void FilCommandes::mousePressEvent(QMouseEvent *e)
{
    const int i = noeudSous(e->position());
    if (e->button() == Qt::LeftButton && i >= 0 && m_noeuds[i].commande >= 0 && clic) clic(m_suivi.commandes[m_noeuds[i].commande].id);
}

void FilCommandes::leaveEvent(QEvent *)
{
    m_survol = -1;
    QToolTip::hideText();
    update();
}

void FilCommandes::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double y = height() / 2.0 - 4;
    const QDate auj = QDate::currentDate();
    const double xAuj = abscisse(auj);

    // mois : un petit repère sous le fil
    p.setFont(policePx(11));
    for (QDate d(m_debut.year(), m_debut.month(), 1); d <= m_fin; d = d.addMonths(1)) {
        if (d < m_debut) continue;
        const double x = abscisse(d);
        p.setPen(QPen(ModeSombre::bordure(QColor("#DCD2C1")), 1));
        p.drawLine(QPointF(x, height() - 26), QPointF(x, height() - 20));
        p.setPen(ModeSombre::texte(QColor("#4B6461")));
        const QString nom = ClientUi::nomMois(d.month()) + (d.month() == 1 ? " " + QString::number(d.year()) : QString());
        const QRectF zone(x - 40, height() - 18, 80, 16);
        if (zone.left() > -20 && zone.right() < width() + 20) p.drawText(zone, Qt::AlignCenter, nom);
    }

    // le fil : points de couture pétrole jusqu'à aujourd'hui, plus clairs ensuite
    QPen fil(QColor("#5AA29B"), 2, Qt::CustomDashLine, Qt::RoundCap);
    fil.setDashPattern({4.5, 3.5});
    p.setPen(fil);
    p.drawLine(QPointF(abscisse(m_debut), y), QPointF(xAuj, y));
    fil.setColor(ModeSombre::bordure(QColor("#DCD2C1")));
    p.setPen(fil);
    p.drawLine(QPointF(xAuj, y), QPointF(abscisse(m_fin), y));

    // aujourd'hui
    p.setPen(QPen(QColor("#E2712B"), 1.5));
    p.drawLine(QPointF(xAuj, 18), QPointF(xAuj, height() - 24));
    p.setPen(ModeSombre::actif() ? QColor("#F4C29F") : QColor("#B9561A"));
    p.setFont(policePx(11, true));
    p.drawText(QRectF(xAuj - 60, 0, 120, 16), Qt::AlignCenter, Langue::tr("Aujourd'hui"));

    const QColor papier = ModeSombre::fond(QColor("#FFFDF8"));
    for (int i = 0; i < m_noeuds.size(); ++i) {
        const Noeud &n = m_noeuds[i];
        QPainterPath fleur;
        Design::fleur(fleur, n.centre, n.rayon + (i == m_survol ? 2 : 0));
        QPainterPath coeur;
        Design::fleur(coeur, n.centre, n.rayon * 0.34);
        QPainterPath milieu;                           // fleurs emboîtées, comme le motif du logo
        Design::fleur(milieu, n.centre, n.rayon * 0.66);
        if (n.commande < 0) {                          // la prochaine attendue
            const bool retard = m_suivi.aRelancer();
            QPen tirets(retard ? QColor("#B4432F") : QColor("#E2712B"), 1.6, Qt::CustomDashLine, Qt::RoundCap);
            tirets.setDashPattern({2.2, 2.2});
            p.setPen(tirets);
            p.setBrush(papier);
            p.drawPath(fleur);
            continue;
        }
        const CommandeSuivie &c = m_suivi.commandes[n.commande];
        const QColor couleur = c.joursRetard() > 0 ? QColor("#B4432F") : QColor("#13878A");
        const bool livree = c.statut == "Livrée";
        p.setPen(QPen(couleur, livree ? 0.8 : 1.8));
        p.setBrush(livree ? couleur : papier);
        p.drawPath(fleur);
        p.setPen(QPen(livree ? papier : couleur, 1.1));
        p.setBrush(Qt::NoBrush);
        p.drawPath(milieu);
        p.setPen(Qt::NoPen);
        p.setBrush(livree ? papier : couleur);
        p.drawPath(coeur);
    }
}
