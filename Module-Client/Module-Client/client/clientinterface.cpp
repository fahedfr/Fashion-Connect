#include "clientinterface.h"
#include <QScreen>
#include <QDebug>
#include <QSqlRecord>
#include <QScrollBar>
#include <QSqlError>
#include "designinterface.h"
#include "design.h"
#include "langue.h"
#include "parametres.h"
#include "client.h"
#include "commande.h"
#include "mainwindow.h"
#include "produit.h"
#include "ui_mainwindow.h"
#include "produitinterface.h"
#include <QApplication>
#include <QHash>
#include <QHeaderView>
#include <QLayout>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QTableWidget>
#include <QToolTip>
#include <QVBoxLayout>
#include <QtMath>
#include <QComboBox>
#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSqlQuery>
#include <algorithm>
#include <functional>
#include <QEventLoop>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QTimer>
#include <QUrlQuery>
#include <QLineEdit>
#include <QSqlDatabase>
#include <QAbstractButton>
#include <QKeyEvent>
#include <QAbstractSpinBox>
#include <QDateEdit>
#include <QDateTime>
#include <QDesktopServices>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QMessageBox>
#include <QPageSize>
#include <QPdfWriter>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QSet>
#include <QSettings>
#include <QSpinBox>
#include <QStyleFactory>
#include <QTextDocument>
#include <QUrl>
#include <memory>
#include <QBarCategoryAxis>
#include <QBarSet>
#include <QChart>
#include <QChartView>
#include <QHorizontalBarSeries>
#include <QBarSeries>
#include <QPieSeries>
#include <QPieSlice>
#include <QValueAxis>
#include <QTabWidget>
#include <QSignalBlocker>
#include <QColor>
#include <QDate>
#include <QSqlQueryModel>
#include <QStyle>
#include <QToolButton>
#include <QShortcut>
#include <QMenu>
#include <QGuiApplication>
#include <QPointer>

//  MODULE CLIENT - petits éléments graphiques : voir clientgraphique.h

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

// Téléphone tunisien toujours écrit pareil : « 20597908 » ou « +216 20 597908 » -> « 20 597 908 »
QString telephone(const QString &tel)
{
    const QString n = SmsCommande::numeroInternational(tel).mid(3);   // sans l'indicatif 216
    return n.isEmpty() ? tel.trimmed() : QString("%1 %2 %3").arg(n.left(2), n.mid(2, 3), n.mid(5));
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

//  ANNEAU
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

//  LE FIL DES COMMANDES : 12 mois cousus d'une fleur par commande.
//  La taille de la fleur suit le montant ; brique = facture en retard ; contour = pas encore livrée ;
//  la fleur orange en pointillés est la prochaine commande attendue d'après le rythme de la boutique.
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

//  MODULE CLIENT - historique complet d'une boutique (bouton « Historique » de la fiche)
//    1. lecture : commandes avec leurs articles, livraison, paiement, facture, avoirs et événements ;
//       devis, dépôt-vente, ajout du client. Rien n'est écrit dans la base.
//    2. fenêtre : onglet « Commandes » (une ligne par commande, elle s'ouvre avec tous ses détails) et
//       onglet « Journal » (tout ce qui s'est passé, du plus récent au plus ancien) ; période et type au choix
//    3. impression / PDF / Excel du même historique

namespace {

const char *STYLE_HISTO = R"(
QDialog{background:#FAF6EF;font-family:'DS Manrope';color:#16363A;}
QLabel{background:transparent;}
QFrame#enteteHisto{background:#0F6F74;border:none;}
QLabel#titreHisto{color:#FFFDF8;font-family:'DS Playfair';font-size:23px;font-weight:bold;}
QLabel#sousTitreHisto{color:rgba(255,255,255,0.88);font-size:12px;}
QPushButton#boutonEntete{background:transparent;color:#FFFDF8;border:1px solid rgba(255,255,255,0.55);border-radius:10px;min-height:34px;padding:0 16px;font-size:12px;font-weight:bold;}
QPushButton#boutonEntete:hover{background:rgba(255,255,255,0.14);}
QFrame#chiffresHisto,QFrame#blocCmd{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:14px;}
QFrame#traitHisto{background:#EAE2D5;border:none;}
QLabel[class="chiffre"]{color:#0F6F74;font-family:'DS Playfair';font-size:22px;font-weight:bold;}
QLabel[class="cle"]{color:#4B6461;font-size:12px;}
QLabel[class="petit"]{color:#4B6461;font-size:11px;}
QLabel[class="valeur"]{color:#16363A;font-size:12px;}
QLabel[class="fort"]{color:#16363A;font-size:12px;font-weight:bold;}
QLabel[class="section"]{color:#13878A;font-size:12px;font-weight:bold;}
QLabel[class="mois"]{color:#0F6F74;font-family:'DS Playfair';font-size:16px;font-weight:bold;}
QLabel#numCmd{color:#13878A;font-size:14px;font-weight:bold;}
QLabel#totalCmd{color:#16363A;font-size:14px;font-weight:bold;}
QWidget#teteCmd{background:transparent;border-radius:13px;}
QWidget#teteCmd:hover{background:#F6F0E6;}
QScrollArea,QWidget#listeHisto{background:transparent;border:none;}
QPushButton#lienHisto{background:transparent;color:#13878A;border:none;padding:0;font-size:12px;font-weight:bold;text-align:left;}
QPushButton#lienHisto:hover{text-decoration:underline;}
QPushButton#principalHisto{background:#13878A;color:#FFFDF8;border:none;border-radius:10px;min-height:36px;padding:0 22px;font-size:12px;font-weight:bold;}
QPushButton#principalHisto:hover{background:#0F6F74;}
QPushButton#secondaireHisto{background:#FFFDF8;color:#13878A;border:1px solid #DCD2C1;border-radius:10px;min-height:36px;padding:0 20px;font-size:12px;font-weight:bold;}
QPushButton#secondaireHisto:hover{background:#F3EDE3;}
)";

// ---------------------------------------------------------------- lecture ----
struct Evenement
{
    QDateTime date;
    QString type, detail, commande;
};
struct Avoir { QString numero, motif; QDate date; double ttc = 0; };
struct CommandeDetaillee
{
    Commande c;
    QString mode, facture;
    QDate dateFacture, relance;
    QList<Avoir> avoirs;
    QList<Evenement> evenements;
    bool annulee() const { return c.getStatut() == "Annulée"; }
    double ttc() const { return totalTtcCmd(c); }
    int paquets() const { int n = 0; for (const LigneCommande &l : c.getLignes()) n += l.quantite; return n; }
    int pieces() const { int n = 0; for (const LigneCommande &l : c.getLignes()) n += l.quantite * l.pieces(); return n; }
};
struct Historique
{
    Client client;
    QDate ajoute;
    CreditClient credit;
    QList<CommandeDetaillee> commandes;     // la plus récente d'abord
    QList<Evenement> journal;               // tout, le plus récent d'abord
    int nombre = 0, annulees = 0;
    double achats = 0, paye = 0;
};

QString dt(double v) { return QLocale(QLocale::French).toString(v, 'f', 3) + " DT"; }
QString jour(const QDate &d) { return d.isValid() ? d.toString("dd/MM/yyyy") : QString(); }
QString tailles(const LigneCommande &l)
{
    QStringList s;
    for (const QString &t : Produit::TAILLES)
        if (l.composition.value(t) > 0) s << QString("%1 × %2").arg(t).arg(l.composition.value(t));
    return s.join("   ");
}

QList<Evenement> evenementsCommande(const CommandeDetaillee &d)
{
    QList<Evenement> l;
    const Commande &c = d.c;
    for (const EvenementCommande &e : Commande::historique(c.getId())) l.append({e.date, e.action, e.detail, c.getId()});
    if (l.isEmpty()) {                       // commande plus ancienne que le journal : ce que la base sait d'elle
        const auto le = [](const QDate &x) { return QDateTime(x, QTime(0, 0)); };
        l.append({le(c.getDate()), "Création", "Commande enregistrée", c.getId()});
        if (c.getStatut() == "Livrée" && c.getDateLivraison().isValid())
            l.append({le(c.getDateLivraison()), "Livraison", "Commande livrée au client", c.getId()});
        if (!d.facture.isEmpty() && d.dateFacture.isValid())
            l.append({le(d.dateFacture), "Facture", "Facture " + d.facture + " émise", c.getId()});
    }
    if (d.relance.isValid()) l.append({QDateTime(d.relance, QTime(0, 0)), "Paiement", "Relance de paiement envoyée", c.getId()});
    for (const Avoir &a : d.avoirs) {
        bool deja = false;
        for (const Evenement &e : std::as_const(l)) if (e.type == "Avoir" && e.detail.contains(a.numero)) deja = true;
        if (!deja) l.append({QDateTime(a.date, QTime(0, 0)), "Avoir", QString("%1 · %2 TTC · %3").arg(a.numero, dt(a.ttc), a.motif), c.getId()});
    }
    std::stable_sort(l.begin(), l.end(), [](const Evenement &a, const Evenement &b) { return a.date < b.date; });
    return l;
}

bool lireHistorique(const QString &id, Historique &h)
{
    if (!Client::lire(id, h.client)) return false;
    h.credit = Commande::creditClient(id);
    QSqlQuery q;
    q.prepare("SELECT DATE_AJOUT FROM CLIENTS WHERE ID = :id");
    q.bindValue(":id", id);
    if (q.exec() && q.next()) h.ajoute = q.value(0).toDate();

    QHash<QString, QList<Avoir>> avoirs;     // (table créée au premier avoir : absente = aucun)
    QSqlQuery qa;
    qa.prepare("SELECT A.ID_COMMANDE, A.NUM_AVOIR, A.DATE_AVOIR, A.MONTANT_TTC, A.MOTIF FROM AVOIR A "
               "JOIN COMMANDE C ON C.ID = A.ID_COMMANDE WHERE C.ID_CLIENT = :id ORDER BY A.DATE_AVOIR");
    qa.bindValue(":id", id);
    if (qa.exec())
        while (qa.next())
            avoirs[qa.value(0).toString()].append({qa.value(1).toString(), qa.value(4).toString(), qa.value(2).toDate(), qa.value(3).toDouble()});

    QSqlQuery qc;
    qc.prepare("SELECT ID, MODE_PAIEMENT, NUM_FACTURE, DATE_FACTURE, DATE_RELANCE FROM COMMANDE "
               "WHERE ID_CLIENT = :id AND ID LIKE 'CMD-%' ORDER BY DATE_COMMANDE DESC, ID DESC");
    qc.bindValue(":id", id);
    if (qc.exec())
        while (qc.next()) {
            CommandeDetaillee d;
            if (!d.c.chercher(qc.value(0).toString())) continue;
            d.mode = qc.value(1).toString();
            d.facture = qc.value(2).toString();
            d.dateFacture = qc.value(3).toDate();
            d.relance = qc.value(4).toDate();
            d.avoirs = avoirs.value(d.c.getId());
            d.evenements = evenementsCommande(d);
            if (!d.c.getAdresse().isEmpty()) Langue::nomPropre(d.c.getAdresse());
            h.commandes.append(d);
            h.journal += d.evenements;
            if (d.annulee()) { ++h.annulees; continue; }
            ++h.nombre;
            double net = d.ttc();
            for (const Avoir &a : d.avoirs) net -= a.ttc;
            h.achats += qMax(0.0, net);
            if (d.c.getPaiement() == "Payé") h.paye += qMax(0.0, net);
        }

    for (const Devis &v : Devis::lister()) {
        if (v.idClient != id) continue;
        h.journal.append({v.date, "Devis", QString("%1 · %2 HT · %3").arg(v.numero, dt(v.total()), v.resumeArticles()), v.idCommande});
        if (v.dateReponse.isValid()) h.journal.append({v.dateReponse, "Devis", v.numero + " · " + v.statutAffiche(), v.idCommande});
    }
    for (const ClotureDepot &x : Client::historiqueDepot(id))
        h.journal.append({QDateTime(x.date, QTime(0, 0)), "Dépôt-vente",
                          QString("%1 paquet(s) vendu(s) · %2 · %3 paquet(s) rendu(s) au stock").arg(x.vendus).arg(dt(x.montant)).arg(x.retour), QString()});
    if (h.ajoute.isValid()) h.journal.append({QDateTime(h.ajoute, QTime(0, 0)), "Client", "Boutique ajoutée aux clients", QString()});
    // du plus récent au plus ancien ; à la même minute, le dernier écrit d'abord
    std::reverse(h.journal.begin(), h.journal.end());
    std::stable_sort(h.journal.begin(), h.journal.end(), [](const Evenement &a, const Evenement &b) { return a.date > b.date; });
    return true;
}

QString famille(const QString &type)         // pour le choix « Tous les événements »
{
    if (type == "Livraison" || type == "Signature") return "livraison";
    if (type == "Paiement" || type == "Avoir") return "paiement";
    if (type == "Facture") return "facture";
    if (type == "Client" || type == "Dépôt-vente") return "autre";
    return "commande";
}
QString couleurType(const QString &type)
{
    const QString f = famille(type);
    return f == "livraison" ? "#A8640A" : f == "paiement" ? "#2F7D55" : f == "facture" ? "#6A4FA3" : f == "autre" ? "#4B6461" : "#13878A";
}

// ---------------------------------------------------------------- affichage ----
QLabel *texte(const QString &t, const char *classe, bool plusieursLignes = false)
{
    auto *l = new QLabel(t);
    l->setProperty("class", classe);
    l->setTextFormat(Qt::PlainText);
    l->setWordWrap(plusieursLignes);
    if (QApplication::isRightToLeft()) l->setAlignment(Qt::AlignRight | Qt::AlignAbsolute | (plusieursLignes ? Qt::AlignTop : Qt::AlignVCenter));
    else if (plusieursLignes) l->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    return l;
}
QLabel *aDroite(QLabel *l) { l->setAlignment(Qt::AlignTrailing | Qt::AlignVCenter); return l; }

QLabel *pastille(const QString &t)
{
    static const QHash<QString, QPair<QString, QString>> C = {
        {"Livrée", {"#E2EEE4", "#2F6B4B"}}, {"Payé", {"#E2EEE4", "#2F6B4B"}}, {"En cours", {"#E4EFEA", "#0F6F74"}},
        {"Préparation", {"#FBEADB", "#A34C12"}}, {"En attente", {"#FBEADB", "#A34C12"}}, {"À crédit", {"#FBEADB", "#A34C12"}},
        {"Annulée", {"#F6E1DA", "#9E3625"}}, {"Inactif", {"#F6E1DA", "#9E3625"}}};
    const auto c = C.value(t, {"#E4EFEA", "#0F6F74"});
    auto *l = new QLabel(t);
    l->setAlignment(Qt::AlignCenter);
    l->setFixedHeight(22);
    l->setStyleSheet(QString("background:%1;color:%2;border-radius:11px;padding:0 10px;font-size:11px;font-weight:bold;").arg(c.first, c.second));
    return l;
}
QFrame *trait(bool vertical = false)
{
    auto *f = new QFrame;
    f->setObjectName("traitHisto");
    if (vertical) f->setFixedWidth(1); else f->setFixedHeight(1);
    return f;
}

class TeteCliquable : public QWidget
{
public:
    std::function<void()> clic;
    TeteCliquable() { setObjectName("teteCmd"); setAttribute(Qt::WA_StyledBackground); setCursor(Qt::PointingHandCursor); setFocusPolicy(Qt::TabFocus); }
protected:
    void mouseReleaseEvent(QMouseEvent *e) override { if (e->button() == Qt::LeftButton && rect().contains(e->pos()) && clic) clic(); }
    void keyPressEvent(QKeyEvent *e) override
    {
        if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Space) && clic) clic();
        else QWidget::keyPressEvent(e);
    }
};

// une ligne du journal : quand, un point de couleur, ce qui s'est passé
QWidget *ligneEvenement(const Evenement &e, bool avecCommande, bool dernier, const std::function<void(QString)> &ouvrir)
{
    auto *w = new QWidget;
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(12);
    const bool heure = e.date.time() != QTime(0, 0);
    auto *quand = texte(e.date.isValid() ? e.date.toString(heure ? "dd/MM/yyyy  HH:mm" : "dd/MM/yyyy") : QString("—"), "petit");
    quand->setFixedWidth(108);
    h->addWidget(quand, 0, Qt::AlignTop);
    auto *col = new QVBoxLayout;
    col->setSpacing(0);
    col->addSpacing(3);
    auto *point = new QLabel;
    point->setFixedSize(10, 10);
    point->setStyleSheet(QString("background:%1;border-radius:5px;").arg(couleurType(e.type)));
    col->addWidget(point, 0, Qt::AlignHCenter);
    auto *fil = new QFrame;
    fil->setFixedWidth(1);
    fil->setStyleSheet(dernier ? "background:transparent;" : "background:#DCD2C1;");
    col->addWidget(fil, 1, Qt::AlignHCenter);
    h->addLayout(col);
    auto *v = new QVBoxLayout;
    v->setContentsMargins(0, 0, 0, 12);
    v->setSpacing(2);
    auto *ht = new QHBoxLayout;
    ht->setSpacing(10);
    ht->addWidget(texte(e.type, "fort"));
    if (avecCommande && !e.commande.isEmpty()) {
        auto *b = new QPushButton(e.commande);
        b->setObjectName("lienHisto");
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip("Voir la commande");
        QObject::connect(b, &QPushButton::clicked, b, [ouvrir, id = e.commande] { ouvrir(id); });
        ht->addWidget(b);
    }
    ht->addStretch(1);
    v->addLayout(ht);
    v->addWidget(texte(e.detail, "valeur", true));
    h->addLayout(v, 1);
    return w;
}

// tout ce qu'on sait d'une commande (construit seulement quand on l'ouvre)
QWidget *detailCommande(const CommandeDetaillee &d, const std::function<void(QString)> &ouvrir)
{
    const Commande &c = d.c;
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(18, 2, 18, 16);
    v->setSpacing(0);
    v->addWidget(trait());
    v->addSpacing(12);

    // ---- articles ----
    auto *g = new QGridLayout;
    g->setHorizontalSpacing(18);
    g->setVerticalSpacing(7);
    const QStringList titres = {"Article", "Tailles d'un paquet", "Paquets", "Pièces", "Prix du paquet", "Total HT"};
    for (int i = 0; i < titres.size(); ++i) {
        auto *t = texte(titres[i], "petit");
        g->addWidget(i >= 2 ? aDroite(t) : t, 0, i);
    }
    int r = 1;
    for (const LigneCommande &l : c.getLignes()) {
        g->addWidget(texte(l.nom.isEmpty() ? QString("Article supprimé") : l.nom, "fort", true), r, 0);
        g->addWidget(texte(tailles(l), "valeur", true), r, 1);
        g->addWidget(aDroite(texte(QString::number(l.quantite), "valeur")), r, 2);
        g->addWidget(aDroite(texte(QString::number(l.quantite * l.pieces()), "valeur")), r, 3);
        g->addWidget(aDroite(texte(dt(l.prix), "valeur")), r, 4);
        g->addWidget(aDroite(texte(dt(l.prix * l.quantite), "fort")), r, 5);
        ++r;
    }
    g->setColumnStretch(0, 3);
    g->setColumnStretch(1, 3);
    v->addLayout(g);
    if (c.getLignes().isEmpty()) v->addWidget(texte("Aucun article enregistré", "cle"));
    v->addSpacing(12);
    v->addWidget(trait());
    v->addSpacing(12);

    // ---- livraison | paiement | total ----
    auto *colonnes = new QHBoxLayout;
    colonnes->setSpacing(28);
    auto bloc = [colonnes](const QString &titre, const QList<QPair<QString, QString>> &lignes, int etire) {
        auto *b = new QGridLayout;
        b->setHorizontalSpacing(12);
        b->setVerticalSpacing(5);
        b->addWidget(texte(titre, "section"), 0, 0, 1, 2);
        int r = 1;
        for (const auto &x : lignes) {
            if (x.second.trimmed().isEmpty()) continue;
            b->addWidget(texte(x.first, "cle"), r, 0, Qt::AlignTop);
            b->addWidget(texte(x.second, "valeur", true), r++, 1);
        }
        b->setColumnStretch(1, 1);
        b->setRowStretch(r, 1);
        colonnes->addLayout(b, etire);
    };
    bloc("Livraison", {{"Numéro", c.getNumLivraison()}, {"Statut", c.getStatutLivraison()}, {"Date", jour(c.getDateLivraison())},
                       {"Livreur", c.getLivreur()}, {"Adresse", c.getAdresse()}}, 5);
    QStringList av;
    for (const Avoir &a : d.avoirs) av << QString("%1 : %2").arg(a.numero, dt(a.ttc));
    bloc("Paiement", {{"Statut", c.getPaiement()}, {"Mode", d.mode},
                      {"Facture", d.facture.isEmpty() ? QString("Pas encore faite") : d.facture + (d.dateFacture.isValid() ? "  ·  " + jour(d.dateFacture) : QString())},
                      {"Relance", jour(d.relance)}, {"Avoir", av.join("\n")}}, 5);
    auto *t = new QGridLayout;
    t->setHorizontalSpacing(16);
    t->setVerticalSpacing(5);
    int rt = 0;
    auto total = [&](const QString &cle, const QString &val, bool fort) {
        t->addWidget(texte(cle, fort ? "fort" : "cle"), rt, 0);
        t->addWidget(aDroite(texte(val, fort ? "fort" : "valeur")), rt++, 1);
    };
    if (c.getRemise() > 0) {
        total("Total des articles", dt(c.getTotalBrut()), false);
        total(QString("Remise %1 %").arg(QLocale(QLocale::French).toString(c.getRemise())), "− " + dt(c.getMontantRemise()), false);
    }
    total("Total HT", dt(c.getTotal()), false);
    total(QString("TVA %1 %").arg(qRound(Produit::TAUX_TVA * 100)), dt(c.getTotal() * Produit::TAUX_TVA), false);
    total("Timbre fiscal", dt(d.ttc() - c.getTotal() * (1 + Produit::TAUX_TVA)), false);
    total("Total TTC", dt(d.ttc()), true);
    t->setRowStretch(rt, 1);
    t->setColumnStretch(1, 1);
    colonnes->addLayout(t, 4);
    v->addLayout(colonnes);
    v->addSpacing(12);
    v->addWidget(trait());
    v->addSpacing(12);

    // ---- ce qui s'est passé ----
    auto *ht = new QHBoxLayout;
    ht->addWidget(texte("Ce qui s'est passé", "section"));
    ht->addStretch(1);
    auto *b = new QPushButton("Ouvrir la commande");
    b->setObjectName("lienHisto");
    b->setCursor(Qt::PointingHandCursor);
    QObject::connect(b, &QPushButton::clicked, b, [ouvrir, id = c.getId()] { ouvrir(id); });
    ht->addWidget(b);
    v->addLayout(ht);
    v->addSpacing(8);
    for (int i = 0; i < d.evenements.size(); ++i)
        v->addWidget(ligneEvenement(d.evenements[i], false, i + 1 == d.evenements.size(), ouvrir));
    return w;
}

QWidget *blocCommande(const CommandeDetaillee &d, bool ouverte, const std::function<void(QString)> &ouvrir)
{
    auto *f = new QFrame;
    f->setObjectName("blocCmd");
    auto *v = new QVBoxLayout(f);
    v->setContentsMargins(1, 1, 1, 1);
    v->setSpacing(0);
    auto *tete = new TeteCliquable;
    tete->setFixedHeight(54);
    auto *h = new QHBoxLayout(tete);
    h->setContentsMargins(17, 0, 17, 0);
    h->setSpacing(14);
    auto *fleche = new QLabel;
    fleche->setFixedSize(14, 14);
    const auto orienter = [fleche](bool ouvert) {
        fleche->setPixmap(QIcon(ouvert ? ":/icons/chevron_haut.png" : ":/icons/chevron_bas.png").pixmap(14, 14));
    };
    h->addWidget(fleche);
    auto *num = texte(d.c.getId(), "");
    num->setObjectName("numCmd");
    num->setFixedWidth(74);
    h->addWidget(num);
    auto *date = texte(jour(d.c.getDate()), "valeur");
    date->setFixedWidth(76);
    h->addWidget(date);
    auto *resume = texte(QString("%1 paquet(s), %2 pièce(s)").arg(d.paquets()).arg(d.pieces()), "cle");
    resume->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    h->addWidget(resume, 1);
    h->addWidget(pastille(d.c.getStatut()));
    if (!d.annulee() || d.c.getPaiement() != "En attente") h->addWidget(pastille(d.c.getPaiement()));
    auto *tot = aDroite(texte(dt(d.ttc()), ""));
    tot->setObjectName("totalCmd");
    tot->setMinimumWidth(112);
    h->addWidget(tot);
    for (QLabel *l : tete->findChildren<QLabel *>()) l->setAttribute(Qt::WA_TransparentForMouseEvents);
    v->addWidget(tete);
    auto basculer = [f, v, orienter, d, ouvrir] {
        QWidget *detail = f->findChild<QWidget *>("detailCmd", Qt::FindDirectChildrenOnly);
        if (!detail) {
            detail = detailCommande(d, ouvrir);
            detail->setObjectName("detailCmd");
            v->addWidget(detail);
            detail->show();
        } else detail->setVisible(detail->isHidden());
        orienter(!detail->isHidden());
    };
    orienter(false);
    tete->clic = basculer;
    f->setProperty("ouverte", ouverte);
    if (ouverte) basculer();
    return f;
}

QDate debutPeriode(int choix)
{
    const QDate a = QDate::currentDate();
    return choix == 1 ? a.addDays(-30) : choix == 2 ? a.addMonths(-3) : choix == 3 ? QDate(a.year(), 1, 1) : QDate();
}
QComboBox *choixPeriode()
{
    auto *c = new QComboBox;
    c->addItems({"Depuis le début", "30 derniers jours", "3 derniers mois", "Cette année"});
    return c;
}
}   // namespace

//  Fenêtre
void MainWindow::voirHistoriqueClient(const QString &id)
{
    Historique h;
    if (!lireHistorique(id, h)) {
        Fenetre::warning(this, "Client introuvable", QString("Le client %1 n'existe plus dans la base.").arg(id));
        actualiserClients();
        return;
    }
    const Client &c = h.client;
    QDialog dlg(this);
    dlg.setObjectName("historiqueClient");
    dlg.setWindowTitle("Historique du client");
    dlg.setStyleSheet(STYLE_HISTO);
    const QSize ecran = screen() ? screen()->availableSize() : QSize(1366, 728);
    dlg.resize(qMin(1040, ecran.width() - 60), qMin(760, ecran.height() - 60));
    auto *racine = new QVBoxLayout(&dlg);
    racine->setContentsMargins(0, 0, 0, 16);
    racine->setSpacing(0);
    QString action, commandeChoisie;
    auto ouvrir = [&](const QString &cmd) { action = "commande"; commandeChoisie = cmd; dlg.accept(); };
    auto bouton = [&](const QString &t, const char *nom, const QString &faire) {
        auto *b = new QPushButton(t);
        b->setObjectName(nom);
        b->setCursor(Qt::PointingHandCursor);
        b->setAutoDefault(false);
        connect(b, &QPushButton::clicked, &dlg, [&dlg, &action, faire] { action = faire; dlg.accept(); });
        return b;
    };

    // ---- en-tête : qui, comment le joindre ----
    auto *entete = new QFrame;
    entete->setObjectName("enteteHisto");
    entete->setFixedHeight(82);
    auto *he = new QHBoxLayout(entete);
    he->setContentsMargins(26, 10, 26, 10);
    he->setSpacing(12);
    auto *noms = new QVBoxLayout;
    noms->setSpacing(3);
    noms->addStretch();
    auto *titre = texte(c.getNom(), "");
    titre->setObjectName("titreHisto");
    QStringList infos;
    const QString ville = c.getVille().trimmed();
    for (const QString &x : {c.getResponsable().trimmed(), ville.left(1).toUpper() + ville.mid(1), ClientUi::telephone(c.getTel()), c.getEmail().trimmed()})
        if (!x.isEmpty()) infos << x;
    auto *sous = texte(infos.join("  ·  "), "");
    sous->setObjectName("sousTitreHisto");
    sous->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    noms->addWidget(titre);
    noms->addWidget(sous);
    noms->addStretch();
    he->addLayout(noms, 1);
    if (c.getStatut() != "Actif") he->addWidget(pastille("Inactif"));
    he->addWidget(bouton("Imprimer ou PDF", "boutonEntete", "imprimer"));
    racine->addWidget(entete);

    // ---- l'essentiel ----
    auto *chiffres = new QFrame;
    chiffres->setObjectName("chiffresHisto");
    auto *hc = new QHBoxLayout(chiffres);
    hc->setContentsMargins(20, 12, 20, 12);
    hc->setSpacing(20);
    auto chiffre = [hc](const QString &valeur, const QString &cle, const QString &couleur = QString()) {
        if (hc->count()) hc->addWidget(trait(true));
        auto *v = new QVBoxLayout;
        v->setSpacing(1);
        auto *n = texte(valeur, "chiffre");
        if (!couleur.isEmpty()) n->setStyleSheet("color:" + couleur + ";");
        v->addWidget(n);
        v->addWidget(texte(cle, "cle"));
        hc->addLayout(v, 1);
    };
    chiffre(QString::number(h.nombre), QString(h.nombre > 1 ? "commandes" : "commande") + (h.annulees ? QString(", et %1 annulée(s)").arg(h.annulees) : QString()));
    chiffre(dt(h.achats), "achetés TTC");
    chiffre(dt(h.paye), "déjà payés");
    chiffre(dt(h.credit.du()), h.credit.plafond > 0 ? QString("à payer, plafond %1").arg(dt(h.credit.plafond)) : QString("à payer"),
            h.credit.du() <= 0 ? QString() : h.credit.plafond > 0 && h.credit.du() > h.credit.plafond ? "#B4432F" : "#D0621F");
    auto *marge = new QVBoxLayout;
    marge->setContentsMargins(24, 16, 24, 0);
    marge->setSpacing(14);
    marge->addWidget(chiffres);

    // ---- onglets, période, type ----
    auto *ongletCmd = new QPushButton("Commandes"), *ongletJournal = new QPushButton("Journal");
    QFrame *onglets = Gabarit::barreOnglets({ongletCmd, ongletJournal});
    for (QPushButton *b : {ongletCmd, ongletJournal}) b->setAutoDefault(false);
    auto *periode = choixPeriode();
    auto *type = new QComboBox;
    type->addItem("Tous les événements", "");
    type->addItem("Commandes et devis", "commande");
    type->addItem("Livraisons", "livraison");
    type->addItem("Paiements", "paiement");
    type->addItem("Factures", "facture");
    type->addItem("Autres", "autre");
    Gabarit::stylePilule(periode);
    Gabarit::stylePilule(type);
    auto *toutOuvrir = new QPushButton("Tout ouvrir");
    toutOuvrir->setObjectName("lienHisto");
    toutOuvrir->setCursor(Qt::PointingHandCursor);
    toutOuvrir->setAutoDefault(false);
    auto *hf = new QHBoxLayout;
    hf->setSpacing(10);
    hf->addWidget(onglets);
    hf->addWidget(periode);
    hf->addWidget(type);
    hf->addStretch(1);
    hf->addWidget(toutOuvrir);
    marge->addLayout(hf);

    auto *defile = new QScrollArea;
    defile->setWidgetResizable(true);
    defile->setFrameShape(QFrame::NoFrame);
    defile->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    marge->addWidget(defile, 1);
    racine->addLayout(marge, 1);

    auto remplir = [&, ouvrir] {
        const bool journal = ongletJournal->isChecked();
        type->setVisible(journal);
        const QDate debut = debutPeriode(periode->currentIndex());
        auto *liste = new QWidget;
        liste->setObjectName("listeHisto");
        auto *v = new QVBoxLayout(liste);
        v->setContentsMargins(0, 0, 8, 4);
        v->setSpacing(journal ? 0 : 10);
        int n = 0;
        if (!journal) {
            for (const CommandeDetaillee &d : std::as_const(h.commandes)) {
                if (debut.isValid() && d.c.getDate() < debut) continue;
                v->addWidget(blocCommande(d, n == 0, ouvrir));
                ++n;
            }
        } else {
            QList<Evenement> l;
            for (const Evenement &e : std::as_const(h.journal))
                if ((!debut.isValid() || e.date.date() >= debut)
                    && (type->currentData().toString().isEmpty() || famille(e.type) == type->currentData().toString())) l << e;
            const QLocale loc = Langue::arabe() ? QLocale(QLocale::Arabic, QLocale::Tunisia) : Langue::anglais() ? QLocale(QLocale::English) : QLocale(QLocale::French);
            QString mois;
            for (int i = 0; i < l.size(); ++i) {
                const QString m = l[i].date.isValid() ? loc.toString(l[i].date.date(), "MMMM yyyy") : QString();
                if (m != mois) {
                    v->addSpacing(mois.isEmpty() ? 0 : 8);
                    mois = m;
                    v->addWidget(texte(m.left(1).toUpper() + m.mid(1), "mois"));
                    v->addSpacing(10);
                }
                const bool dernier = i + 1 == l.size() || (l[i + 1].date.isValid() && loc.toString(l[i + 1].date.date(), "MMMM yyyy") != m);
                v->addWidget(ligneEvenement(l[i], true, dernier, ouvrir));
                ++n;
            }
        }
        toutOuvrir->setVisible(!journal && n > 1);
        toutOuvrir->setText("Tout ouvrir");
        if (n == 0) {
            auto *vide = texte(h.commandes.isEmpty() && !journal ? QString("Cette boutique n'a encore rien commandé.")
                                                                 : QString("Rien sur cette période. Choisissez « Depuis le début »."), "cle");
            vide->setAlignment(Qt::AlignCenter);
            v->addSpacing(50);
            v->addWidget(vide);
        }
        v->addStretch(1);
        defile->setWidget(liste);
        defile->verticalScrollBar()->setValue(0);
    };
    connect(ongletCmd, &QPushButton::toggled, &dlg, [&](bool) { QTimer::singleShot(0, &dlg, remplir); });
    connect(periode, &QComboBox::currentIndexChanged, &dlg, [&](int) { remplir(); });
    connect(type, &QComboBox::currentIndexChanged, &dlg, [&](int) { remplir(); });
    connect(toutOuvrir, &QPushButton::clicked, &dlg, [&] {
        const auto blocs = defile->widget()->findChildren<QFrame *>("blocCmd", Qt::FindDirectChildrenOnly);
        auto ferme = [](QFrame *f) { auto *d = f->findChild<QWidget *>("detailCmd", Qt::FindDirectChildrenOnly); return !d || d->isHidden(); };
        const bool ouvrirTout = std::any_of(blocs.begin(), blocs.end(), ferme);
        for (QFrame *f : blocs)
            if (ferme(f) == ouvrirTout)
                static_cast<TeteCliquable *>(f->findChild<QWidget *>("teteCmd", Qt::FindDirectChildrenOnly))->clic();
        toutOuvrir->setText(ouvrirTout ? "Tout fermer" : "Tout ouvrir");
    });
    remplir();

    // ---- pied ----
    auto *pied = new QHBoxLayout;
    pied->setContentsMargins(24, 14, 24, 0);
    pied->setSpacing(10);
    if (h.ajoute.isValid()) pied->addWidget(texte(QString("Client depuis le %1").arg(jour(h.ajoute)), "cle"));
    pied->addStretch(1);
    if (Droits::peut("client", Droits::Modifier)) pied->addWidget(bouton("Modifier", "secondaireHisto", "modifier"));
    if (Droits::peut("commande", Droits::Modifier)) {
        auto *commander = bouton("Nouvelle commande", "principalHisto", "commander");
        commander->setProperty("role", "principal");   // garde sa couleur (les autres boutons du bas sont blancs)
        pied->addWidget(commander);
    }
    auto *fermer = new QPushButton("Fermer");
    fermer->setObjectName("secondaireHisto");
    fermer->setCursor(Qt::PointingHandCursor);
    connect(fermer, &QPushButton::clicked, &dlg, &QDialog::reject);
    pied->addWidget(fermer);
    racine->addLayout(pied);

    if (dlg.exec() != QDialog::Accepted) return;
    if (action == "modifier") ouvrirFormulaireClient(id);
    else if (action == "commander") commanderPourClient(id);
    else if (action == "imprimer") imprimerHistoriqueClient(id);
    else if (action == "commande") voirCommande(commandeChoisie);
}

//  Impression, PDF, PNG, Excel : même page « Imprimer » que les autres listes
void MainWindow::imprimerHistoriqueClient(const QString &id)
{
    auto h = std::make_shared<Historique>();
    if (!lireHistorique(id, *h)) return;
    auto *contenu = new QComboBox;
    contenu->addItems({"Tout l'historique", "Commandes seulement"});
    auto *periode = choixPeriode();
    const QString nom = h->client.getNom();

    auto creer = [h, contenu, periode, nom](QString *resume) -> std::shared_ptr<ProduitInterface::DocumentImprimable> {
        using C = DocumentSections::Case;
        const QDate debut = debutPeriode(periode->currentIndex());
        const bool tout = contenu->currentIndex() == 0;
        const Client &c = h->client;
        auto doc = std::make_shared<DocumentSections>(
            "Historique du client", "Dar el san3aa  ·  " + nom,
            QString("Édité le %1").arg(jour(QDate::currentDate())) + (debut.isValid() ? QString("   ·   depuis le %1").arg(jour(debut)) : QString()));
        doc->titreSection(nom);
        QStringList coord;
        for (const QString &x : {c.getResponsable().trimmed(), c.getVille().trimmed(), c.getTel().trimmed(), c.getEmail().trimmed()})
            if (!x.isEmpty()) coord << x;
        doc->texte(coord.join("   ·   "));
        doc->cases({C{"Commandes", QString::number(h->nombre), QColor("#13878A")}, C{"Achetés TTC", dt(h->achats), QColor("#13878A")},
                    C{"Déjà payés", dt(h->paye), QColor("#13878A")},
                    C{"À payer", dt(h->credit.du()), h->credit.du() > 0 ? QColor("#B9561A") : QColor("#13878A")}});
        int n = 0;
        for (const CommandeDetaillee &d : std::as_const(h->commandes)) {
            const Commande &k = d.c;
            if (debut.isValid() && k.getDate() < debut) continue;
            ++n;
            doc->titreSection(QString("%1  ·  %2").arg(k.getId(), jour(k.getDate())));
            QString liv = k.getStatutLivraison();
            if (k.getDateLivraison().isValid()) liv += "\n" + jour(k.getDateLivraison());
            if (!k.getLivreur().isEmpty()) liv += "\n" + k.getLivreur();
            doc->cases({C{"Statut", k.getStatut(), QColor()}, C{"Paiement", k.getPaiement() + (d.mode.isEmpty() ? QString() : "\n" + d.mode), QColor()},
                        C{"Livraison", liv.trimmed().isEmpty() ? QString("—") : liv.trimmed(), QColor()},
                        C{"Facture", d.facture.isEmpty() ? QString("—") : d.facture + "\n" + jour(d.dateFacture), QColor()}});
            QList<TableauImprimable::Ligne> lignes;
            for (const LigneCommande &l : k.getLignes())
                lignes << TableauImprimable::Ligne{{l.nom, QColor(), true}, {tailles(l)}, {QString::number(l.quantite)},
                                                   {QString::number(l.quantite * l.pieces())}, {dt(l.prix)}, {dt(l.prix * l.quantite), QColor(), true}};
            doc->tableau({{"Article", 24}, {"Tailles d'un paquet", 28}, {"Paquets", 9, true}, {"Pièces", 9, true}, {"Prix du paquet", 15}, {"Total HT", 15}}, lignes,
                         "Aucun article enregistré");
            QStringList tot;
            if (k.getRemise() > 0) tot << QString("Remise %1 %").arg(QLocale(QLocale::French).toString(k.getRemise())) + " : " + dt(k.getMontantRemise());
            tot << "Total HT : " + dt(k.getTotal()) << "Total TTC : " + dt(d.ttc());
            for (const Avoir &a : d.avoirs) tot << QString("%1 : %2").arg(a.numero, dt(a.ttc));
            doc->texte(tot.join("   ·   "), QColor("#13878A"));
            if (tout) {
                QList<DocumentSections::Puce> p;
                for (const Evenement &e : d.evenements)
                    p << DocumentSections::Puce{e.date.toString(e.date.time() == QTime(0, 0) ? "dd/MM/yyyy" : "dd/MM/yyyy HH:mm") + "  ·  " + e.type + "  ·  " + e.detail,
                                                QColor(couleurType(e.type))};
                doc->puces(p);
            }
        }
        if (tout) {
            QList<DocumentSections::Puce> autres;           // devis, dépôt-vente, ajout du client
            for (const Evenement &e : std::as_const(h->journal))
                if ((e.commande.isEmpty() || e.type == "Devis") && (!debut.isValid() || e.date.date() >= debut))
                    autres << DocumentSections::Puce{jour(e.date.date()) + "  ·  " + e.type + "  ·  " + e.detail, QColor(couleurType(e.type))};
            if (!autres.isEmpty()) {
                doc->titreSection("Autres événements");
                doc->puces(autres);
            }
        }
        if (n == 0) doc->texte("Aucune commande sur cette période.");
        doc->fin();
        *resume = QString("<b>%1 commande(s)</b> · %2 page(s) A4").arg(n).arg(doc->nombrePages());
        return doc;
    };
    QString fichier = nom.normalized(QString::NormalizationForm_D).toLower();
    fichier.remove(QRegularExpression("[^a-z0-9 ]"));
    ouvrirImpressionListe(ui->pageClients, "Imprimer l'historique",
                          "Aperçu de l'historique, nombre d'exemplaires et format : PDF, PNG ou imprimante.", nom,
                          {ProduitInterface::creerChamp("Contenu", contenu), ProduitInterface::creerChamp("Période", periode)}, creer,
                          "historique_" + fichier.simplified().replace(' ', '_'));
}

//  MODULE CLIENTS - adresse du client sur la carte (comme le formulaire Fournisseur)
//  Carte « Adresse et localisation » du formulaire client : écrire l'adresse (recherche en Tunisie,
//  suggestions pendant la frappe) ou cliquer sur la carte pour poser l'épingle.
//  Base : CLIENTS.ADRESSE, CLIENTS.LATITUDE, CLIENTS.LONGITUDE (ajoutées toutes seules au démarrage).
//  La page Commandes s'en sert : en choisissant le client, son adresse et sa position sont reprises.

//  Partie métier
static void preparerBaseAdresseClient()
{
    static bool fait = false;
    if (fait || !QSqlDatabase::database().isOpen()) return;
    fait = true;
    const QList<QPair<QString, QString>> colonnes = {
        {"ADRESSE", "VARCHAR2(250)"}, {"LATITUDE", "NUMBER(10,6)"}, {"LONGITUDE", "NUMBER(10,6)"}};
    for (const auto &c : colonnes) {
        QSqlQuery test;
        test.prepare("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'CLIENTS' AND COLUMN_NAME = :c");
        test.bindValue(":c", c.first);
        if (test.exec() && test.next() && test.value(0).toInt() == 0) {
            QSqlQuery q;
            if (!q.exec(QString("ALTER TABLE CLIENTS ADD (%1 %2)").arg(c.first, c.second)))
                qWarning("CLIENTS.%s : %s", qPrintable(c.first), qPrintable(q.lastError().text()));
        }
    }
}

bool adresseClient(const QString &idClient, QString *adresse, double *lat, double *lon)
{
    preparerBaseAdresseClient();
    QSqlQuery q;
    q.prepare("SELECT ADRESSE, LATITUDE, LONGITUDE FROM CLIENTS WHERE ID = :id");
    q.bindValue(":id", idClient);
    if (!q.exec() || !q.next()) return false;
    if (adresse) *adresse = q.value(0).toString();
    const bool aPosition = !q.value(1).isNull() && !q.value(2).isNull();
    if (lat) *lat = aPosition ? q.value(1).toDouble() : 0;
    if (lon) *lon = aPosition ? q.value(2).toDouble() : 0;
    return aPosition;
}

static bool enregistrerAdresseClient(const QString &idClient, const QString &adresse, bool aPosition, double lat, double lon)
{
    preparerBaseAdresseClient();
    QSqlQuery q;
    q.prepare("UPDATE CLIENTS SET ADRESSE = :a, LATITUDE = :la, LONGITUDE = :lo WHERE ID = :id");
    const QVariant nul(QMetaType::fromType<double>());
    q.bindValue(":a", adresse.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(adresse.left(250)));
    q.bindValue(":la", aPosition ? QVariant(lat) : nul);
    q.bindValue(":lo", aPosition ? QVariant(lon) : nul);
    q.bindValue(":id", idClient);
    if (!q.exec()) {
        qWarning("Adresse du client %s : %s", qPrintable(idClient), qPrintable(q.lastError().text()));
        return false;
    }
    return true;
}

//  Ville écrite <-> position sur la carte : les deux doivent désigner le même endroit
static QString nomSimple(const QString &nom)   // « Ez-Zahra » -> « ezzahra »
{
    QString r;
    const QString d = nom.normalized(QString::NormalizationForm_D).toLower();
    for (QChar c : d) if (c.isLetterOrNumber()) r += c;
    return r;
}

static int ecartLettres(const QString &a, const QString &b)   // nombre de fautes de frappe entre deux noms
{
    QList<int> ligne(b.size() + 1);
    for (int j = 0; j <= b.size(); ++j) ligne[j] = j;
    for (int i = 1; i <= a.size(); ++i) {
        int diag = ligne[0];
        ligne[0] = i;
        for (int j = 1; j <= b.size(); ++j) {
            const int haut = ligne[j];
            ligne[j] = qMin(qMin(haut, ligne[j - 1]) + 1, diag + (a[i - 1] == b[j - 1] ? 0 : 1));
            diag = haut;
        }
    }
    return ligne[b.size()];
}

bool villeCorrespond(const QString &ville, const QStringList &lieux)
{
    const QString v = nomSimple(ville);
    if (v.isEmpty()) return true;
    for (const QString &lieu : lieux) {
        const QString l = nomSimple(lieu);
        if (l.isEmpty()) continue;
        if (l == v) return true;
        if (qMin(l.size(), v.size()) >= 4 && (l.contains(v) || v.contains(l))) return true;   // « Ariana » et « Ariana Ville »
        if (qMin(l.size(), v.size()) >= 6 && ecartLettres(l, v) <= 1) return true;             // « Ezahra »
    }
    return false;
}

bool positionVille(const QString &ville, double *lat, double *lon)
{
    struct Ville { const char *nom; double lat, lon; };
    static const Ville VILLES[] = {
        {"Tunis", 36.8008, 10.1800}, {"Ariana", 36.8625, 10.1956}, {"La Soukra", 36.8780, 10.2470}, {"Raoued", 36.9300, 10.1700},
        {"La Marsa", 36.8782, 10.3247}, {"Carthage", 36.8545, 10.3306}, {"La Goulette", 36.8183, 10.3050}, {"Le Bardo", 36.8092, 10.1406},
        {"Manouba", 36.8081, 10.0972}, {"Ettadhamen", 36.8378, 10.1056}, {"Ben Arous", 36.7531, 10.2189}, {"Mégrine", 36.7667, 10.2333},
        {"El Mourouj", 36.7350, 10.2100}, {"Radès", 36.7667, 10.2833}, {"Ezzahra", 36.7439, 10.3083}, {"Hammam Lif", 36.7300, 10.3333},
        {"Mohamedia", 36.6767, 10.1561}, {"Nabeul", 36.4561, 10.7376}, {"Hammamet", 36.4000, 10.6167}, {"Kélibia", 36.8475, 11.0939},
        {"Korba", 36.5786, 10.8586}, {"Menzel Temime", 36.7814, 10.9875}, {"Grombalia", 36.6000, 10.5000}, {"Soliman", 36.6967, 10.4922},
        {"Zaghouan", 36.4029, 10.1429}, {"Bizerte", 37.2744, 9.8739}, {"Menzel Bourguiba", 37.1536, 9.7856}, {"Mateur", 37.0403, 9.6656},
        {"Béja", 36.7256, 9.1817}, {"Jendouba", 36.5011, 8.7803}, {"Tabarka", 36.9544, 8.7581}, {"Le Kef", 36.1742, 8.7049},
        {"Siliana", 36.0850, 9.3708}, {"Hammam Sousse", 35.8589, 10.5939}, {"Sousse", 35.8256, 10.6369}, {"Msaken", 35.7333, 10.5833},
        {"Monastir", 35.7780, 10.8262}, {"Moknine", 35.6333, 10.9000}, {"Ksar Hellal", 35.6431, 10.8903}, {"Mahdia", 35.5047, 11.0622},
        {"El Jem", 35.3000, 10.7167}, {"Kairouan", 35.6781, 10.0963}, {"Kasserine", 35.1676, 8.8365}, {"Sidi Bouzid", 35.0382, 9.4849},
        {"Sfax", 34.7406, 10.7603}, {"Gafsa", 34.4250, 8.7842}, {"Tozeur", 33.9197, 8.1335}, {"Kébili", 33.7044, 8.9690},
        {"Douz", 33.4664, 9.0203}, {"Gabès", 33.8815, 10.0982}, {"Médenine", 33.3549, 10.5055}, {"Djerba", 33.8758, 10.8575},
        {"Houmt Souk", 33.8758, 10.8575}, {"Zarzis", 33.5040, 11.1122}, {"Ben Gardane", 33.1378, 11.2197}, {"Tataouine", 32.9297, 10.4518}};
    const QString v = nomSimple(ville);
    if (v.isEmpty()) return false;
    const Ville *trouvee = nullptr;
    for (const Ville &x : VILLES)                    // le même nom d'abord (« Sousse » n'est pas « Hammam Sousse »)
        if (nomSimple(QString::fromUtf8(x.nom)) == v) { trouvee = &x; break; }
    if (!trouvee)
        for (const Ville &x : VILLES)
            if (villeCorrespond(ville, {QString::fromUtf8(x.nom)})) { trouvee = &x; break; }
    if (!trouvee) return false;
    *lat = trouvee->lat;
    *lon = trouvee->lon;
    return true;
}

static QString lieuLisible(const QString &commune, const QStringList &lieux)   // « Raoued, Ariana »
{
    return lieux.size() > 1 && lieux.last() != commune ? commune + ", " + lieux.last() : commune;
}

// Autre écriture du nom : on demande à la carte comment elle appelle cette ville (en arabe : comment elle appelle le point)
static bool autreNomDuLieu(const QString &ville, const QStringList &lieux, double lat, double lon)
{
    static const QRegularExpression lettreArabe("[\\x{0600}-\\x{06FF}]");
    const bool enArabe = ville.contains(lettreArabe);
    QNetworkAccessManager reseau;
    QUrl url(enArabe ? "https://nominatim.openstreetmap.org/reverse" : "https://nominatim.openstreetmap.org/search");
    QUrlQuery q;
    q.addQueryItem("format", "json");
    q.addQueryItem("accept-language", enArabe ? "ar" : "fr");
    if (enArabe) {
        q.addQueryItem("lat", QString::number(lat, 'f', 6));
        q.addQueryItem("lon", QString::number(lon, 'f', 6));
        q.addQueryItem("zoom", "14");
        q.addQueryItem("addressdetails", "1");
    } else {
        q.addQueryItem("q", ville);
        q.addQueryItem("limit", "5");
        q.addQueryItem("countrycodes", "tn");
    }
    url.setQuery(q);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, "AtelierConfection/1.0");
    req.setTransferTimeout(4000);
    QNetworkReply *rep = reseau.get(req);
    QEventLoop boucle;
    QObject::connect(rep, &QNetworkReply::finished, &boucle, &QEventLoop::quit);
    boucle.exec(QEventLoop::ExcludeUserInputEvents);
    if (rep->error() != QNetworkReply::NoError) return true;   // pas de réponse : on ne bloque pas à tort
    const QJsonDocument doc = QJsonDocument::fromJson(rep->readAll());
    if (enArabe) {
        QStringList noms;
        const QJsonObject a = doc.object().value("address").toObject();
        for (auto it = a.begin(); it != a.end(); ++it)
            if (!it.key().startsWith("country") && it.key() != "road" && it.key() != "postcode") noms << it.value().toString();
        return villeCorrespond(ville, noms);
    }
    const QJsonArray res = doc.array();
    for (const QJsonValue &v : res) {
        const QJsonObject o = v.toObject();
        const int rang = o.value("place_rank").toInt();
        if (rang < 8 || rang > 20) continue;   // du gouvernorat au quartier : ni le pays, ni une rue, ni un magasin
        QString nom = o.value("name").toString();
        nom.remove(QStringLiteral("Délégation ")).remove(QStringLiteral("Gouvernorat "));
        if (!nom.isEmpty() && villeCorrespond(nom, lieux)) return true;
    }
    return false;
}

// Ligne sous la carte : position, et en rouge si la ville écrite n'est pas celle du point
void MainWindow::majVilleCarteClient()
{
    if (!m_carteGpsCli) return;
    QString texte = "Aucune position choisie";
    bool faux = false;
    if (m_carteGpsCli->aPosition()) {
        texte = QString("Position GPS : %1, %2").arg(m_carteGpsCli->latitude(), 0, 'f', 6).arg(m_carteGpsCli->longitude(), 0, 'f', 6);
        if (!m_lieuxCli.isEmpty()) {
            const QString ville = ui->lineVilleCli->text().trimmed();
            faux = !villeCorrespond(ville, m_lieuxCli);
            texte = faux ? QString("La position est à %1, mais la ville écrite est « %2 ».").arg(lieuLisible(m_communeCli, m_lieuxCli), ville)
                         : texte + "  ·  " + lieuLisible(m_communeCli, m_lieuxCli);
        }
    }
    m_coordsCli->setText(texte);
    m_coordsCli->setStyleSheet(faux ? "color:#B4432F;font-weight:bold;" : "");
}

// À l'enregistrement : true si la ville et la carte vont ensemble (ou si on ne peut pas vérifier)
bool MainWindow::verifierVilleClient()
{
    if (!m_carteGpsCli || !m_carteGpsCli->aPosition()) return true;
    const double lat = m_carteGpsCli->latitude(), lon = m_carteGpsCli->longitude();
    if (m_lieuxCli.isEmpty()) {   // réponse de la carte pas encore arrivée : on l'attend un peu
        ui->btnEnregistrerCli->setEnabled(false);
        QEventLoop boucle;
        connect(m_carteGpsCli, &CarteGps::lieuTrouve, &boucle, &QEventLoop::quit);
        QTimer::singleShot(4000, &boucle, &QEventLoop::quit);
        m_carteGpsCli->retrouverAdresse(lat, lon);
        boucle.exec(QEventLoop::ExcludeUserInputEvents);
        ui->btnEnregistrerCli->setEnabled(true);
        if (m_lieuxCli.isEmpty()) return true;   // pas d'Internet : impossible de vérifier, on n'empêche pas le travail
    }
    const QString ville = ui->lineVilleCli->text().trimmed();
    if (ville.isEmpty()) {
        ui->lineVilleCli->setText(m_communeCli);
        return true;
    }
    if (villeCorrespond(ville, m_lieuxCli)) return true;
    ui->btnEnregistrerCli->setEnabled(false);
    const bool dedans = autreNomDuLieu(ville, m_lieuxCli, lat, lon);
    ui->btnEnregistrerCli->setEnabled(true);
    if (dedans) return true;
    majVilleCarteClient();
    if (Fenetre::question(this, "Ville et carte différentes",
                          QString("La ville écrite est « %1 », mais l'épingle sur la carte est à %3.\n\n"
                                  "Oui : mettre « %2 » comme ville et enregistrer.\n"
                                  "Non : revenir au formulaire pour corriger la ville ou l'épingle.")
                              .arg(ville, m_communeCli, lieuLisible(m_communeCli, m_lieuxCli))) == QMessageBox::Yes) {
        ui->lineVilleCli->setText(m_communeCli);
        return true;
    }
    ui->lineVilleCli->setFocus();
    return false;
}

//  Partie graphique : carte « Adresse et localisation » du formulaire client
void MainWindow::initialiserCarteClient()
{
    preparerBaseAdresseClient();

    m_carteAdresseCli = new QFrame(ui->formClient);
    m_carteAdresseCli->setObjectName("carteAdresseCli");
    m_carteAdresseCli->setStyleSheet(
        "QFrame#carteAdresseCli{background:white;border:1px solid #EAE2D5;border-radius:16px;}"
        "QLabel{background:transparent;}"
        "QLabel#titreAdresseCli{color:#13878A;font-size:15px;font-weight:bold;}"
        "QLabel#aideAdresseCli,QLabel#coordsAdresseCli{color:#4B6461;font-size:12px;}"
        "QLineEdit{background:#FAF6EF;border:1px solid #DCD2C1;border-radius:10px;padding:0 12px;color:#16363A;}"
        "QPushButton#chercherAdresseCli{background:#13878A;color:white;border:none;border-radius:10px;padding:0 16px;"
        "font-weight:bold;}QPushButton#chercherAdresseCli:hover{background:#0F6F71;}"
        "QPushButton#effacerAdresseCli{background:#FAF6EF;color:#13878A;border:1px solid #DCD2C1;border-radius:10px;"
        "padding:0 14px;font-weight:bold;}");
    auto *v = new QVBoxLayout(m_carteAdresseCli);
    v->setContentsMargins(22, 12, 22, 14);
    v->setSpacing(8);
    auto *titre = new QLabel("Adresse et localisation");
    titre->setObjectName("titreAdresseCli");
    v->addWidget(titre);
    auto *aide = new QLabel("Écrivez l'adresse du client (recherche en Tunisie) ou cliquez directement sur la carte. "
                            "Elle sera reprise dans ses commandes et sur l'itinéraire du livreur.");
    aide->setObjectName("aideAdresseCli");
    aide->setWordWrap(true);
    v->addWidget(aide);
    auto *h = new QHBoxLayout;
    h->setSpacing(8);
    m_lineAdresseCli = new QLineEdit;
    m_lineAdresseCli->setPlaceholderText("Adresse, lien Google Maps ou position (ex. 36.8065, 10.1815)");
    m_lineAdresseCli->setFixedHeight(38);
    auto *chercher = new QPushButton("Chercher sur la carte");
    chercher->setObjectName("chercherAdresseCli");
    chercher->setFixedHeight(38);
    chercher->setCursor(Qt::PointingHandCursor);
    auto *effacer = new QPushButton("Effacer la position");
    effacer->setObjectName("effacerAdresseCli");
    effacer->setFixedHeight(38);
    effacer->setCursor(Qt::PointingHandCursor);
    h->addWidget(m_lineAdresseCli, 1);
    h->addWidget(chercher);
    h->addWidget(effacer);
    v->addLayout(h);
    m_carteGpsCli = new CarteGps(m_carteAdresseCli);
    m_carteGpsCli->setChoixPossible(true);
    m_carteGpsCli->setMinimumHeight(300);
    v->addWidget(m_carteGpsCli, 1);
    m_coordsCli = new QLabel("Aucune position choisie");
    m_coordsCli->setObjectName("coordsAdresseCli");
    v->addWidget(m_coordsCli);

    m_carteGpsCli->brancherSuggestions(m_lineAdresseCli);   // adresses proposées pendant la frappe
    connect(chercher, &QPushButton::clicked, this, [this] { m_carteGpsCli->chercherAdresse(m_lineAdresseCli->text()); });
    connect(m_lineAdresseCli, &QLineEdit::returnPressed, this, [this] { m_carteGpsCli->chercherAdresse(m_lineAdresseCli->text()); });
    connect(effacer, &QPushButton::clicked, this, [this] {
        m_carteGpsCli->effacerPosition();
        m_lieuxCli.clear();
        majVilleCarteClient();
    });
    // l'épingle a bougé : on redemande dans quelle ville elle se trouve
    auto *lieu = new QTimer(m_carteGpsCli);
    lieu->setSingleShot(true);
    lieu->setInterval(1200);   // une demande par seconde au plus (règle du service de carte)
    connect(lieu, &QTimer::timeout, this, [this] {
        if (m_carteGpsCli->aPosition() && m_lieuxCli.isEmpty())
            m_carteGpsCli->retrouverAdresse(m_carteGpsCli->latitude(), m_carteGpsCli->longitude());
    });
    connect(m_carteGpsCli, &CarteGps::positionChoisie, this, [this, lieu](double, double) {
        m_lieuxCli.clear();
        m_communeCli.clear();
        majVilleCarteClient();
        lieu->start();
    });
    connect(m_carteGpsCli, &CarteGps::lieuTrouve, this,
            [this](double lat, double lon, const QStringList &lieux, const QString &commune) {
        if (!m_carteGpsCli->aPosition() || qAbs(lat - m_carteGpsCli->latitude()) > 1e-5
            || qAbs(lon - m_carteGpsCli->longitude()) > 1e-5) return;   // réponse d'une ancienne épingle
        m_lieuxCli = lieux;
        m_communeCli = commune;
        if (ui->lineVilleCli->text().trimmed().isEmpty()) ui->lineVilleCli->setText(commune);   // ville vide : celle de la carte
        majVilleCarteClient();
    });
    connect(ui->lineVilleCli, &QLineEdit::textChanged, this, [this] { majVilleCarteClient(); });
    connect(m_carteGpsCli, &CarteGps::adresseTrouvee, this, [this](const QString &texte) {
        double la, lo;   // un lien ou des chiffres collés sont remplacés par l'adresse écrite
        const QString t = m_lineAdresseCli->text().trimmed();
        // l'adresse remplie par la carte suit l'épingle ; celle écrite à la main n'est jamais remplacée
        if (t.isEmpty() || t == m_adresseCarteCli || t.startsWith("http", Qt::CaseInsensitive)
            || CarteGps::lirePosition(t, la, lo)) {
            m_lineAdresseCli->setText(texte);
            m_adresseCarteCli = m_lineAdresseCli->text().trimmed();
        }
    });
    connect(m_carteGpsCli, &CarteGps::rechercheEchouee, this, [this](const QString &msg) { m_coordsCli->setText(msg); });
}

// ouverture du formulaire : l'adresse et la position du client (ou rien pour un nouveau client)
void MainWindow::chargerAdresseClientForm(const QString &idClient)
{
    if (!m_carteGpsCli) return;
    QString adresse;
    double lat = 0, lon = 0;
    const bool aPosition = !idClient.isEmpty() && adresseClient(idClient, &adresse, &lat, &lon);
    m_lineAdresseCli->setText(adresse);
    m_adresseCarteCli.clear();
    m_lieuxCli.clear();
    m_communeCli.clear();
    m_lineMfCli->setText(idClient.isEmpty() ? QString() : matriculeFiscalClient(idClient));
    if (aPosition) {
        m_carteGpsCli->setPosition(lat, lon, true);
        m_carteGpsCli->retrouverAdresse(lat, lon);   // montre tout de suite si la ville enregistrée ne va pas
    } else {
        m_carteGpsCli->effacerPosition();
        m_carteGpsCli->centrerSur(36.8065, 10.1815, 11);   // Tunis
    }
    majVilleCarteClient();
}

// après l'enregistrement du client
void MainWindow::enregistrerAdresseClientForm(const QString &idClient)
{
    if (!m_carteGpsCli) return;
    enregistrerAdresseClient(idClient, m_lineAdresseCli->text().trimmed(), m_carteGpsCli->aPosition(),
                             m_carteGpsCli->latitude(), m_carteGpsCli->longitude());
    enregistrerMatriculeFiscalClient(idClient, m_lineMfCli->text());
}

//  MODULE CLIENT - MÉTIERS DE LA VENTE EN GROS (partie graphique)
//  Les clients sont des boutiques. Onglet « Vente en gros » de la page Clients : une ligne par boutique
//    1. Grille tarifaire      : remise selon le niveau de la boutique et la quantité (facture pro forma)
//    2. Contrat de saison     : X paquets à prix fixé, livrés en plusieurs fois (livré / reste à livrer)
//    3. Pré-commande          : réservations d'un modèle ; au seuil, demande de production à l'Atelier
//    4. Dépôt-vente           : paquets laissés chez la boutique, facture du vendu, retour du reste au stock
//    5. Ristourne annuelle    : avoir de fin d'année, à accorder en remise sur le prochain devis
//  Chaque fenêtre a le même style que les fenêtres du module Produit (bandeau en dégradé, cartes
//  blanches, barre du bas). Toute la partie métier (requêtes Oracle) est dans la classe Client.

namespace {
// ---------- Style : le même que les fenêtres du module Produit (STYLE_FORMULAIRE) ----------
const char *const STYLE_METIERS = R"(
QFrame#pageForm { background:#FAF6EF; border:none; font-family:'DS Manrope'; }
QFrame#entete { border:none; background:#0F6F74; }
QLabel#titreEntete { color:white; font-family:'DS Playfair'; font-size:24px; font-weight:bold; background:transparent; }
QLabel#sousTitreEntete { color:rgba(255,255,255,0.88); font-size:13px; background:transparent; }
QLabel#pastilleId { color:white; font-size:14px; font-weight:bold; background:transparent;
                    border:1px solid rgba(255,255,255,0.75); border-radius:20px; }
QScrollArea#defileForm, QWidget#contenuForm { background:#FAF6EF; border:none; }
QFrame#carte { background:white; border:1px solid #EAE2D5; border-radius:16px; }
QFrame#carte QLabel { background:transparent; border:none; }
QLabel#titreCarte { color:#13878A; font-size:16px; font-weight:bold; }
QLabel#infoCarte { color:#13878A; font-size:12px; font-weight:bold; }
QLabel#libelle { color:#16363A; font-size:13px; }
QLabel#valeur { color:#13878A; font-size:14px; font-weight:bold; }
QLabel#texte { color:#16363A; font-size:13px; }
QLabel#aide { color:#4B6461; font-size:12px; }
QLabel#entetesColonnes { color:#4B6461; font-size:11px; font-weight:bold; }
QLabel#totalLigne { color:#13878A; font-size:14px; font-weight:bold; }
QFrame#ligneProduit { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:14px; }
QFrame#tuile { background:white; border:1px solid #EAE2D5; border-radius:16px; }
QFrame#tuile QLabel { background:transparent; border:none; }
QLabel#titreTuile { color:#4B6461; font-size:11px; font-weight:bold; }
QLabel#valeurTuile { color:#13878A; font-family:'DS Playfair'; font-size:22px; font-weight:bold; }
QLabel#sousTuile { color:#4B6461; font-size:12px; }
QLabel#badge { color:#13878A; background:#F3EDE3; border:1px solid #EAE2D5; border-radius:10px;
    padding:2px 10px; font-size:11px; font-weight:bold; }
QFrame#carte QLabel#badge { background:#F3EDE3; border:1px solid #EAE2D5; }
QDateEdit { background:white; border:1px solid #EAE2D5; border-radius:12px; padding:0 12px; min-height:40px;
    color:#16363A; font-size:13px; }
QDateEdit:focus { border:1px solid #13878A; }
QDateEdit::drop-down { border:none; width:36px; subcontrol-origin:padding; subcontrol-position:center right; }
QDateEdit::down-arrow { image:url(:/icons/chevron_bas.png); width:13px; height:13px; }
QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox {
    background:white; border:1px solid #EAE2D5; border-radius:12px; padding:0 12px; min-height:40px;
    color:#16363A; font-size:13px; selection-background-color:#E4EFEA; selection-color:#13878A; }
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus { border:1px solid #13878A; }
QComboBox::drop-down { border:none; width:36px; subcontrol-origin:padding; subcontrol-position:center right; }
QComboBox::down-arrow { image:url(:/icons/chevron_bas.png); width:13px; height:13px; }
QComboBox QAbstractItemView { background:white; color:#16363A; border:1px solid #EAE2D5; outline:0;
                              selection-background-color:#F3EDE3; selection-color:#13878A; padding:4px; }
QSpinBox, QDoubleSpinBox { padding-right:30px; }
QSpinBox::up-button, QDoubleSpinBox::up-button { subcontrol-origin:border; subcontrol-position:top right;
    width:26px; border:none; background:transparent; margin-top:5px; margin-right:4px; }
QSpinBox::down-button, QDoubleSpinBox::down-button { subcontrol-origin:border; subcontrol-position:bottom right;
    width:26px; border:none; background:transparent; margin-bottom:5px; margin-right:4px; }
QSpinBox::up-arrow, QDoubleSpinBox::up-arrow { image:url(:/icons/chevron_haut.png); width:10px; height:10px; }
QSpinBox::down-arrow, QDoubleSpinBox::down-arrow { image:url(:/icons/chevron_bas.png); width:10px; height:10px; }
QTableWidget#tableMetier QSpinBox { min-height:34px; border-radius:10px; }
QPushButton#secondaire { background:#FAF6EF; color:#13878A; border:1px dashed #DCD2C1; border-radius:12px;
                         padding:8px 18px; font-size:13px; font-weight:bold; min-height:24px; }
QPushButton#secondaire:hover { background:#F3EDE3; }
QPushButton#lienLigne { background:transparent; border:none; color:#B4432F; font-size:12px; font-weight:bold; padding:0 6px; }
QPushButton#lienLigne:hover { text-decoration:underline; }
QPushButton#lienVert { background:transparent; border:none; color:#13878A; font-size:12px; font-weight:bold; padding:0 6px; }
QPushButton#lienVert:hover { text-decoration:underline; }
QFrame#barreBas { background:white; border:none; border-top:1px solid #EAE2D5; }
QFrame#barreBas QLabel { background:transparent; }
QLabel#libelleTotal { color:#4B6461; font-size:11px; font-weight:bold; }
QLabel#totalBas { color:#13878A; font-family:'DS Playfair'; font-size:24px; font-weight:bold; }
QPushButton#annulerBas, QPushButton#dangerBas { background:white; color:#13878A; border:1px solid #EAE2D5;
    border-radius:12px; min-height:46px; padding:0 22px; font-size:14px; font-weight:bold; }
QPushButton#annulerBas:hover { background:#F3EDE3; }
QPushButton#dangerBas { color:#B4432F; border:1px solid #F6E1DA; }
QPushButton#dangerBas:hover { background:#F6E1DA; }
QPushButton#enregistrerBas { color:white; border:none; border-radius:12px; min-height:46px; padding:0 28px;
    font-size:14px; font-weight:bold; background:#13878A; }
QPushButton#enregistrerBas:hover { background:#13878A; }
QPushButton#enregistrerBas:disabled { background:#E4EFEA; }
QTableWidget#tableMetier { background:white; border:1px solid #EAE2D5; border-radius:12px; color:#16363A;
    font-size:13px; outline:0; gridline-color:transparent; }
QTableWidget#tableMetier::item { padding-left:8px; border-bottom:1px solid #EAE2D5; }
QTableWidget#tableMetier::item:selected { background:#F3EDE3; color:#13878A; }
QTableWidget#tableMetier QHeaderView::section { background:#F3EDE3; color:#16363A; border:none; padding:0 8px;
    font-size:11px; font-weight:bold; }
QProgressBar { background:#F3EDE3; border:none; border-radius:5px; max-height:10px; min-height:10px; }
QScrollBar:vertical { background:transparent; width:10px; margin:4px; }
QScrollBar::handle:vertical { background:#E4EFEA; border-radius:4px; min-height:40px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
)";

QString mcDt(double v)
{
    return QLocale(QLocale::French).toString(v, 'f', 3) + " DT";
}

// Bandeau du haut : titre, sous-titre et pastille à droite (ex : "CLI003")
QFrame *mcEntete(const QString &titre, const QString &sousTitre, const QString &pastille)
{
    auto *entete = new QFrame;
    entete->setObjectName("entete");
    entete->setFixedHeight(96);
    auto *ligne = new QHBoxLayout(entete);
    ligne->setContentsMargins(36, 14, 28, 14);
    auto *textes = new QVBoxLayout;
    textes->setSpacing(4);
    auto *t = new QLabel(titre);
    t->setObjectName("titreEntete");
    auto *s = new QLabel(sousTitre);
    s->setObjectName("sousTitreEntete");
    s->setWordWrap(true);
    textes->addWidget(t);
    textes->addWidget(s);
    ligne->addLayout(textes, 1);
    auto *p = new QLabel(pastille);
    p->setObjectName("pastilleId");
    p->setAlignment(Qt::AlignCenter);
    p->setMinimumSize(150, 40);
    p->setContentsMargins(18, 0, 18, 0);
    p->setVisible(!pastille.isEmpty());
    ligne->addWidget(p, 0, Qt::AlignVCenter);
    return entete;
}

// Carte blanche avec son titre (et un petit élément à droite du titre)
QFrame *mcCarte(const QString &titre, QWidget *aDroite = nullptr)
{
    auto *c = new QFrame;
    c->setObjectName("carte");
    auto *col = new QVBoxLayout(c);
    col->setContentsMargins(24, 16, 24, 20);
    col->setSpacing(12);
    auto *haut = new QHBoxLayout;
    auto *t = new QLabel(titre);
    t->setObjectName("titreCarte");
    haut->addWidget(t);
    haut->addStretch();
    if (aDroite)
        haut->addWidget(aDroite);
    col->addLayout(haut);
    return c;
}

QVBoxLayout *mcCorps(QFrame *carte)
{
    return static_cast<QVBoxLayout *>(carte->layout());
}

// Champ avec son libellé au-dessus
QWidget *mcChamp(const QString &libelle, QWidget *w)
{
    auto *bloc = new QWidget;
    auto *col = new QVBoxLayout(bloc);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(6);
    auto *l = new QLabel(libelle);
    l->setObjectName("libelle");
    col->addWidget(l);
    col->addWidget(w);
    return bloc;
}

QLabel *mcTexte(const QString &texte, const char *style = "aide")
{
    auto *l = new QLabel(texte);
    l->setObjectName(style);
    l->setWordWrap(true);
    return l;
}

QPushButton *mcBouton(const QString &texte, const char *style)
{
    auto *b = new QPushButton(texte);
    b->setObjectName(style);   // "annulerBas" (blanc), "enregistrerBas" (dégradé), "dangerBas" (rouge), "secondaire"
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

// Petite case de chiffres en haut d'une fenêtre (comme les cartes de statistiques des pages)
QFrame *mcTuile(const QString &titre, QLabel *valeur, QLabel *sous)
{
    auto *f = new QFrame;
    f->setObjectName("tuile");
    auto *col = new QVBoxLayout(f);
    col->setContentsMargins(18, 12, 18, 14);
    col->setSpacing(2);
    auto *t = new QLabel(titre.toUpper());
    t->setObjectName("titreTuile");
    valeur->setObjectName("valeurTuile");
    sous->setObjectName("sousTuile");
    sous->setWordWrap(true);
    col->addWidget(t);
    col->addWidget(valeur);
    col->addWidget(sous);
    return f;
}

QProgressBar *mcBarre(int pourcent, const QString &couleur)
{
    auto *b = new QProgressBar;
    b->setRange(0, 100);
    b->setValue(qBound(0, pourcent, 100));
    b->setTextVisible(false);
    b->setStyleSheet(QString("QProgressBar::chunk{background:%1;border-radius:5px;}").arg(couleur));
    return b;
}

QLabel *mcBadge(const QString &texte, const QString &fond, const QString &couleur)
{
    auto *l = new QLabel(texte);
    l->setAlignment(Qt::AlignCenter);
    l->setStyleSheet(QString("background:%1;color:%2;border-radius:11px;padding:3px 10px;font-size:11px;font-weight:bold;")
                         .arg(fond, couleur));
    return l;
}

// Widget centré verticalement dans une cellule de tableau
QWidget *mcCellule(QWidget *w, int marge = 6)
{
    auto *c = new QWidget;
    auto *h = new QHBoxLayout(c);
    h->setContentsMargins(marge, 4, marge, 4);
    h->addWidget(w);
    return c;
}

QTableWidget *mcTable(const QStringList &entetes)
{
    auto *t = new QTableWidget(0, entetes.size());
    t->setObjectName("tableMetier");
    t->setHorizontalHeaderLabels(entetes);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(48);
    t->horizontalHeader()->setFixedHeight(34);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->horizontalHeader()->setHighlightSections(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setShowGrid(false);
    t->setFocusPolicy(Qt::NoFocus);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    return t;
}

// Hauteur du tableau selon le nombre de lignes (le défilement est celui de la fenêtre)
void mcAjusterTable(QTableWidget *t, int lignesMin = 3)
{
    const int n = qMax(lignesMin, t->rowCount());
    t->setFixedHeight(36 + n * t->verticalHeader()->defaultSectionSize() + 4);
}

QTableWidgetItem *mcItem(const QString &texte, bool gras = false, const QString &couleur = QString())
{
    auto *it = new QTableWidgetItem(texte);
    if (gras) {
        QFont f = it->font();
        f.setBold(true);
        it->setFont(f);
    }
    if (!couleur.isEmpty())
        it->setForeground(QColor(couleur));
    return it;
}

// Même rendu sur tous les PC pour les champs à flèches et les listes déroulantes (comme le module Produit)
void mcFusion(QWidget *racine)
{
    static QStyle *fusion = QStyleFactory::create("Fusion");
    if (!fusion)
        return;
    for (QWidget *w : racine->findChildren<QWidget *>())
        if (qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QComboBox *>(w))
            w->setStyle(fusion);
}

// Fenêtre complète : bandeau, zone qui défile (les cartes) et barre du bas (total + boutons)
QVBoxLayout *mcPage(QDialog &fenetre, const QSize &taille, const QString &titre, const QString &sousTitre,
                    const QString &libelleTotal, QLabel *total, const QList<QPushButton *> &boutons)
{
    fenetre.setWindowTitle(titre);
    fenetre.resize(taille);
    fenetre.setProperty("tailleVoulue", taille);   // sinon, dès la 2e ouverture, Windows la crée toute petite (voir main.cpp)
    auto *page = new QFrame;
    page->setObjectName("pageForm");
    page->setStyleSheet(STYLE_METIERS);
    auto *cadre = new QVBoxLayout(&fenetre);
    cadre->setContentsMargins(0, 0, 0, 0);
    cadre->addWidget(page);

    auto *contenu = new QWidget;
    contenu->setObjectName("contenuForm");
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(28, 20, 24, 20);
    pile->setSpacing(16);
    auto *defile = new QScrollArea;
    defile->setObjectName("defileForm");
    defile->setWidget(contenu);
    defile->setWidgetResizable(true);
    defile->setFrameShape(QFrame::NoFrame);
    defile->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *barre = new QFrame;
    barre->setObjectName("barreBas");
    auto *ligne = new QHBoxLayout(barre);
    ligne->setContentsMargins(34, 12, 28, 12);
    ligne->setSpacing(12);
    auto *col = new QVBoxLayout;
    col->setSpacing(0);
    auto *l = new QLabel(libelleTotal);
    l->setObjectName("libelleTotal");
    total->setObjectName("totalBas");
    col->addWidget(l);
    col->addWidget(total);
    ligne->addLayout(col);
    ligne->addStretch();
    for (QPushButton *b : boutons)
        ligne->addWidget(b);

    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(mcEntete(titre, sousTitre, "CLI"));
    principal->addWidget(defile, 1);
    principal->addWidget(barre);
    return pile;
}

// Les métiers s'ouvrent en page entière, à la place de la page Clients (comme « Nouvel article »).
// Depuis un autre module, la page Clients n'est pas affichée : c'est alors une fenêtre.
class SuitLaPage : public QObject
{
public:
    SuitLaPage(QDialog *fenetre, QWidget *page) : QObject(fenetre), m_fenetre(fenetre), m_page(page)
    {
        page->installEventFilter(this);
        qApp->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_page && e->type() == QEvent::Resize) m_fenetre->setGeometry(m_page->rect());
        else if (o == m_page->window() && e->type() == QEvent::Hide && !e->spontaneous()) m_fenetre->reject();   // déconnexion
        else if (e->type() == QEvent::KeyPress || e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonRelease)
            suivreSaisie(o, e);
        return false;
    }

    // saisie en cours : noter qu'il y a quelque chose à perdre (« modifie »), y compris dans les lignes ajoutées après l'ouverture
    void suivreSaisie(QObject *o, QEvent *e)
    {
        auto *w = qobject_cast<QWidget *>(o);
        if (!w || !m_fenetre->isAncestorOf(w)) return;
        const bool relache = e->type() == QEvent::MouseButtonRelease;
        if (e->type() == QEvent::KeyPress) {
            const int touche = static_cast<QKeyEvent *>(e)->key();
            const bool champ = qobject_cast<QLineEdit *>(w) || qobject_cast<QAbstractSpinBox *>(w);
            if (champ && (!static_cast<QKeyEvent *>(e)->text().trimmed().isEmpty() || touche == Qt::Key_Up || touche == Qt::Key_Down)
                && touche != Qt::Key_Escape && touche != Qt::Key_Return && touche != Qt::Key_Enter && touche != Qt::Key_Tab)
                m_fenetre->setProperty("modifie", true);
        } else if (auto *nombre = qobject_cast<QAbstractSpinBox *>(w)) {      // flèches du champ : la valeur a changé ?
            if (!relache) m_texte = nombre->text();
            else if (nombre->text() != m_texte) m_fenetre->setProperty("modifie", true);
        } else if (auto *bouton = qobject_cast<QAbstractButton *>(w); bouton && relache) {
            const QString t = bouton->text();
            if (t.contains("Retirer") || t.contains("Ajouter un ")) m_fenetre->setProperty("modifie", true);
            else if (t.startsWith("Enregistrer")) m_fenetre->setProperty("modifie", false);
        }
    }

private:
    QDialog *m_fenetre;
    QWidget *m_page;
    QString m_texte;
};

int mcOuvrir(QDialog &fenetre, QWidget *page)
{
    if (!page->isVisible()) return fenetre.exec();
    fenetre.setObjectName("metierOuvertCli");
    fenetre.setParent(page, Qt::Widget);
    fenetre.setProperty("tailleVoulue", page->size());
    fenetre.setGeometry(page->rect());
    fenetre.setAutoFillBackground(true);
    new SuitLaPage(&fenetre, page);
    fenetre.show();
    fenetre.setGeometry(page->rect());
    fenetre.raise();
    fenetre.setFocus();
    return fenetre.exec();
}

QLabel *mcPastille(QDialog &fenetre)
{
    return fenetre.findChild<QLabel *>("pastilleId");
}

// Liste déroulante des boutiques (un petit texte à droite du nom : contrat, dépôt...)
void mcRemplirBoutiques(QComboBox *combo, const QList<Client> &clients, const QString &idChoisi,
                        const std::function<QString(const Client &)> &suffixe = nullptr)
{
    combo->clear();
    for (const Client &c : clients) {
        QString texte = c.getNom() + (c.getVille().isEmpty() ? QString() : "  ·  " + c.getVille());
        const QString s = suffixe ? suffixe(c) : QString();
        if (!s.isEmpty())
            texte += "  —  " + s;
        combo->addItem(texte, c.getId());
    }
    const int i = combo->findData(idChoisi);
    combo->setCurrentIndex(i >= 0 ? i : 0);
}

void mcRemplirProduits(QComboBox *combo, const QList<Produit> &produits, bool avecStock)
{
    combo->clear();
    for (const Produit &p : produits)
        combo->addItem(QString("%1  ·  %2").arg(p.nom(), avecStock ? QString("%1 paquet(s) en stock").arg(p.stockPaquets())
                                                                     : mcDt(p.prixPaquet()) + " le paquet"),
                       p.id());
}

QSize mcTaille(const QWidget *fenetre, int l, int h)
{
    return QSize(qMin(l, fenetre->width() - 40), qMin(h, fenetre->height() - 30));
}

QSettings &mcReglages()
{
    static QSettings s("DarSan3a", "MetiersClients");
    return s;
}
} // namespace

//  ONGLET « VENTE EN GROS » : une ligne par boutique, une colonne par métier.
//  Chaque case ouvre son métier pour cette boutique (clics branchés dans suiviclientinterface.cpp).
bool MainWindow::fermerMetierClients()
{
    auto *metier = ui->pageClients->findChild<QDialog *>("metierOuvertCli", Qt::FindDirectChildrenOnly);
    if (!metier) return true;
    if (metier->property("modifie").toBool()
        && Fenetre::question(this, metier->windowTitle(), "Fermer cette page sans enregistrer ?") != QMessageBox::Yes)
        return false;
    metier->reject();
    return true;
}

// Points qui demandent une action (contrat en retard, modèle au seuil) : nombre écrit sur l'onglet
int MainWindow::alertesVenteEnGros()
{
    int aVoir = 0;
    for (const auto &c : Client::contratsEnCours())
        if (c.second.enRetard()) ++aVoir;
    for (const ModelePrecommande &m : Client::precommandes())
        if (m.seuilAtteint() && !m.demandeEnvoyee.isValid()) ++aVoir;
    return aVoir;
}

void MainWindow::actualiserVenteEnGrosClients()
{
    QHash<QString, ContratSaison> contrats;
    for (const auto &c : Client::contratsEnCours()) contrats[c.first.getId()] = c.second;
    QSet<QString> auSeuil;                                           // un modèle réservé a atteint son seuil : production à lancer
    QHash<QString, QPair<int, int>> reservations;                    // paquets, modèles
    for (const ModelePrecommande &m : Client::precommandes())
        for (const Reservation &r : m.reservations) {
            reservations[r.idClient].first += r.paquets;
            ++reservations[r.idClient].second;
            if (m.seuilAtteint() && !m.demandeEnvoyee.isValid()) auSeuil << r.idClient;
        }
    QHash<QString, QPair<int, QDate>> depots;                        // paquets, premier dépôt
    for (const auto &d : Client::boutiquesEnDepot())
        for (const LigneDepot &l : d.second) {
            auto &x = depots[d.first.getId()];
            x.first += l.paquets;
            if (!x.second.isValid() || l.date < x.second) x.second = l.date;
        }

    QList<const SuiviClient *> lignes;
    for (const SuiviClient &s : std::as_const(m_suivisCli))
        if (chercheClient(s)) lignes << &s;
    const auto convenu = [&](const SuiviClient *s) {
        const QString id = s->client.getId();
        return !s->grille.isEmpty() || s->avoir > 0 || contrats.contains(id) || reservations.contains(id) || depots.contains(id);
    };
    const auto aVoir = [&](const SuiviClient *s) {
        const auto c = contrats.constFind(s->client.getId());
        return auSeuil.contains(s->client.getId()) || (c != contrats.cend() && c->enRetard());
    };
    const int filtre = m_filtreGrosCli->currentData().toInt();
    lignes.removeIf([&](const SuiviClient *s) { return (filtre == 1 && !convenu(s)) || (filtre == 2 && !aVoir(s)); });
    // les boutiques qui ont déjà une condition particulière d'abord
    std::sort(lignes.begin(), lignes.end(), [&](const SuiviClient *a, const SuiviClient *b) {
        if (convenu(a) != convenu(b)) return convenu(a);
        return QString::localeAwareCompare(a->client.getNom(), b->client.getNom()) < 0;
    });

    QTableWidget *t = m_tableGrosCli;
    t->setUpdatesEnabled(false);
    t->setRowCount(0);
    t->setRowCount(int(lignes.size()));
    for (int r = 0; r < lignes.size(); ++r) {
        const SuiviClient &s = *lignes[r];
        const QString id = s.client.getId();
        // un clic sur la case ouvre le métier : l'infobulle le dit
        const auto poser = [&](int colonne, const QString &haut, const QString &bas, const QString &couleur, const QString &aide) {
            auto *it = new QTableWidgetItem;
            it->setToolTip(aide);
            t->setItem(r, colonne, it);
            t->setCellWidget(r, colonne, ClientUi::cellule(haut, bas, couleur, haut != "—"));
        };
        auto *boutique = new QWidget;
        boutique->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *h = new QHBoxLayout(boutique);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(10);
        h->addWidget(ClientUi::rond(s.client.getNom(), 34, s.actif()));
        h->addWidget(ClientUi::cellule(s.client.getNom(), Identifiant::formater("CLI", id) + "  ·  " + ClientUi::villePropre(s.client.getVille()), "#0F6F74", true), 1);
        auto *it = new QTableWidgetItem;
        it->setData(Qt::UserRole, id);
        it->setToolTip("Voir la fiche");
        t->setItem(r, 0, it);
        t->setCellWidget(r, 0, boutique);

        poser(1, s.fidelite.niveau, s.fidelite.remise() > 0 ? QString("remise %1 %").arg(s.fidelite.remise()) : QString("sans remise"),
              "#0F6F74", "Niveau : " + s.fidelite.prochainNiveau());

        const QStringList paliers = s.grille.split(';', Qt::SkipEmptyParts);
        poser(2, paliers.isEmpty() ? QString("Par défaut") : QString("Sa grille"),
              paliers.isEmpty() ? QString()
                                : QString("dès %1 paquets : -%2 %").arg(paliers.first().section(':', 0, 0), paliers.first().section(':', 1, 1)),
              paliers.isEmpty() ? "#4B6461" : "#0F6F74", "Ouvrir la grille tarifaire");

        const ContratSaison contrat = contrats.value(id);
        const bool retard = contrat.existe() && contrat.enRetard();
        poser(3, contrat.existe() ? contrat.saison : QString("—"),
              contrat.existe() ? QString("%1 / %2 livrés").arg(contrat.totalLivres()).arg(contrat.totalPaquets()) + (retard ? " · en retard" : "")
                               : QString(),
              retard ? "#B9561A" : "#0F6F74", contrat.existe() ? "Ouvrir le contrat de saison" : "Créer un contrat de saison");

        const auto reserve = reservations.value(id);
        poser(4, reserve.first > 0 ? QString("%1 paquet(s)").arg(reserve.first) : QString("—"),
              reserve.first > 0 ? auSeuil.contains(id) ? QString("seuil atteint") : QString("%1 modèle(s)").arg(reserve.second) : QString(),
              auSeuil.contains(id) ? "#B9561A" : "#0F6F74",
              reserve.first > 0 ? "Ouvrir les pré-commandes" : "Réserver un modèle");

        const auto depot = depots.value(id);
        poser(5, depot.first > 0 ? QString("%1 paquet(s)").arg(depot.first) : QString("—"),
              depot.first > 0 && depot.second.isValid() ? QString("depuis le %1").arg(depot.second.toString("dd/MM")) : QString(), "#0F6F74",
              depot.first > 0 ? "Ouvrir le dépôt-vente" : "Déposer des paquets");

        poser(6, s.avoir > 0 ? ClientUi::montantCourt(s.avoir) + " DT" : QString("—"), s.avoir > 0 ? QString("à utiliser") : QString(),
              "#3F7A58", "Ouvrir la ristourne annuelle");
    }
    t->setUpdatesEnabled(true);
    m_videCli->setText(m_suivisCli.isEmpty() ? "Aucune boutique pour l'instant.\nAjoutez la première avec « Nouveau client »."
                                             : "Aucune boutique ne correspond.\nChangez les filtres ou la recherche.");
    m_videCli->setVisible(lignes.isEmpty());
    ui->tableFooterCli->setText(QString("Affichage de %1 sur %2 client(s)").arg(lignes.size()).arg(m_totalClients));
}

// Colonne de droite de l'onglet : les 5 métiers, avec leur chiffre clé
void MainWindow::remplirMetiersClients(QVBoxLayout *liste)
{
    int grilles = 0;
    double avoirs = 0;
    for (const SuiviClient &s : std::as_const(m_suivisCli)) {
        if (!s.grille.isEmpty()) ++grilles;
        avoirs += s.avoir;
    }
    const auto contrats = Client::contratsEnCours();
    int retards = 0;
    for (const auto &c : contrats)
        if (c.second.enRetard()) ++retards;
    const auto modeles = Client::precommandes();
    int reserves = 0, seuils = 0;
    for (const ModelePrecommande &m : modeles) {
        reserves += m.total;
        if (m.seuilAtteint() && !m.demandeEnvoyee.isValid()) ++seuils;
    }
    const auto depots = Client::boutiquesEnDepot();
    int paquetsDepot = 0;
    for (const auto &d : depots)
        for (const LigneDepot &l : d.second) paquetsDepot += l.paquets;

    // une ligne par métier : couleur du métier, titre, résumé et chiffre clé dans une pastille
    struct Ligne {
        const char *icone;
        QString couleur, fond;       // couleur du métier et sa teinte claire
        QString titre, resume, chiffre;
        bool alerte;                 // quelque chose demande une action (pastille orange)
        std::function<void()> action;
    };
    const QList<Ligne> lignes = {
        {":/icons/e_tag_teal.png", "#13878A", "#E4EFEA", "Grille tarifaire",
         grilles > 0 ? QString("Boutiques avec leur grille") : QString("Remise selon niveau et quantité"),
         QString::number(grilles), false, [this] { grilleTarifaireClients(); }},
        {":/icons/e_clock_teal.png", "#1DA19F", "#E4EFEA", "Contrat de saison",
         contrats.isEmpty() ? QString("Aucun contrat en cours")
                            : (retards > 0 ? QString("%1 en retard de livraison").arg(retards)
                                           : QString("Contrats dans les temps")),
         QString::number(contrats.size()), retards > 0, [this] { contratSaisonClients(); }},
        {":/icons/e_box_teal.png", "#1DA19F", "#E4EFEA", "Pré-commande",
         modeles.isEmpty() ? QString("Aucune réservation")
                           : (seuils > 0 ? QString("%1 modèle(s) au seuil").arg(seuils)
                                         : QString("Paquets réservés · %1 modèle(s)").arg(modeles.size())),
         QString::number(reserves), seuils > 0, [this] { precommandesClients(); }},
        {":/icons/bag_teal.png", "#E2712B", "#FBEADB", "Dépôt-vente",
         depots.isEmpty() ? QString("Aucun paquet en dépôt")
                          : QString("Paquets chez %1 boutique(s)").arg(depots.size()),
         QString::number(paquetsDepot), false, [this] { depotVenteClients(); }},
        {":/icons/c_gift.png", "#13878A", "#E2EEE4", "Ristourne annuelle",
         avoirs > 0 ? QString("Avoirs à utiliser (DT)") : QString("Avoir de fin d'année"),
         QLocale(QLocale::French).toString(qRound(avoirs)), false, [this] { ristourneClients(); }}};

    const qreal dpr = devicePixelRatioF();
    for (const Ligne &l : lignes) {
        // une ligne par métier : toute la ligne est cliquable
        auto *b = new QPushButton;
        b->setFixedHeight(62);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(l.titre + " : " + l.resume);
        b->setStyleSheet(QString("QPushButton{background:transparent;border:none;border-radius:12px;}"
                                 "QPushButton:hover,QPushButton:focus{background:#F3EDE3;}QPushButton:pressed{background:#EAE2D5;}"));
        auto *h = new QHBoxLayout(b);
        h->setContentsMargins(8, 8, 8, 8);
        h->setSpacing(10);

        // icône teintée dans la couleur du métier, sur un carré arrondi de la teinte claire
        QPixmap source = QPixmap(l.icone).scaled(QSize(20, 20) * dpr, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        QPixmap teinte(source.size());
        teinte.fill(Qt::transparent);
        {
            QPainter p(&teinte);
            p.drawPixmap(0, 0, source);
            p.setCompositionMode(QPainter::CompositionMode_SourceIn);
            p.fillRect(teinte.rect(), QColor(l.couleur));
        }
        teinte.setDevicePixelRatio(dpr);
        auto *icone = new QLabel;
        icone->setFixedSize(40, 40);
        icone->setAlignment(Qt::AlignCenter);
        icone->setPixmap(teinte);
        icone->setStyleSheet(QString("background:%1;border-radius:12px;").arg(l.fond));

        auto *textes = new QVBoxLayout;
        textes->setSpacing(2);
        auto *titre = new QLabel(l.titre);
        titre->setStyleSheet("font-weight:bold;font-size:13px;color:#0E4A4E;background:transparent;");
        auto *resume = new QLabel(l.resume);
        resume->setWordWrap(true);
        resume->setStyleSheet(QString("font-size:11px;color:%1;background:transparent;")
                                  .arg(l.alerte ? "#C2560F" : "#4B6461"));
        textes->addStretch();
        textes->addWidget(titre);
        textes->addWidget(resume);
        textes->addStretch();

        // chiffre clé : montré seulement quand il y a quelque chose à voir
        auto *chiffre = new QLabel(l.chiffre);
        chiffre->setAlignment(Qt::AlignCenter);
        chiffre->setMinimumWidth(28);
        chiffre->setFixedHeight(24);
        chiffre->setStyleSheet(QString("background:%1;color:%2;border-radius:12px;padding:0 8px;"
                                       "font-size:12px;font-weight:bold;")
                                   .arg(l.alerte ? "#FBEADB" : l.fond, l.alerte ? "#C2560F" : l.couleur));
        for (QLabel *lab : {icone, titre, resume, chiffre})
            lab->setAttribute(Qt::WA_TransparentForMouseEvents);
        h->addWidget(icone);
        h->addLayout(textes, 1);
        h->addWidget(chiffre, 0, Qt::AlignVCenter);
        chiffre->setVisible(l.chiffre != "0");
        const auto action = l.action;
        connect(b, &QPushButton::clicked, this, [this, action] {
            action();
            actualiserClients();             // crédit, dépôts, avoirs... ont pu changer
        });
        liste->addWidget(b);
    }
}

//  MÉTIER 1 : GRILLE TARIFAIRE PAR BOUTIQUE
//  Paliers de quantité de la boutique (« dès 20 paquets -5 % ») + remise de son niveau de fidélité.
//  Le simulateur montre le prix du paquet ; la remise s'applique toute seule dans la facture pro forma
//  (page Produits › détail d'un article › Imprimer la facture pro forma › choix de la boutique).
void MainWindow::grilleTarifaireClients(const QString &idClient)
{
    const QList<Client> clients = Client::tous();
    if (clients.isEmpty()) {
        Fenetre::information(this, "Grille tarifaire", "Ajoutez d'abord une boutique.");
        return;
    }
    const QList<Produit> produits = Produit::lister();

    QDialog fenetre(this);
    QDialog *const dlg = &fenetre;          // pour les lambdas (copie du pointeur)
    auto *totalBas = new QLabel("0 %");
    auto *btnFermer = mcBouton("Fermer", "annulerBas");
    auto *btnDefaut = mcBouton("Revenir à la grille par défaut", "annulerBas");
    auto *btnEnregistrer = mcBouton("Enregistrer la grille", "enregistrerBas");
    QVBoxLayout *pile = mcPage(fenetre, mcTaille(this, 1060, 820), "Grille tarifaire",
                               "Le prix du paquet baisse selon le niveau de la boutique et la quantité commandée.",
                               "REMISE DU SIMULATEUR", totalBas, {btnFermer, btnDefaut, btnEnregistrer});
    QLabel *pastille = mcPastille(fenetre);

    // ---------- Carte boutique ----------
    auto *badgeGrille = new QLabel;
    badgeGrille->setObjectName("badge");
    auto *carteBoutique = mcCarte("Boutique", badgeGrille);
    auto *combo = new QComboBox;
    mcRemplirBoutiques(combo, clients, idClient, [](const Client &c) {
        bool perso = false;
        Client::grilleTarif(c.getId(), &perso);
        return perso ? QString("grille personnalisée") : QString();
    });
    auto *niveau = new QLabel;
    niveau->setObjectName("valeur");
    auto *grilleBoutique = new QGridLayout;
    grilleBoutique->setHorizontalSpacing(16);
    grilleBoutique->addWidget(mcChamp("Boutique", combo), 0, 0);
    grilleBoutique->addWidget(mcChamp("Niveau de fidélité (module Commandes)", niveau), 0, 1);
    grilleBoutique->setColumnStretch(0, 3);
    grilleBoutique->setColumnStretch(1, 2);
    mcCorps(carteBoutique)->addLayout(grilleBoutique);
    pile->addWidget(carteBoutique);

    // ---------- Carte paliers ----------
    auto *cartePaliers = mcCarte("Paliers de quantité");
    mcCorps(cartePaliers)->addWidget(mcTexte(
        "Dès ce nombre de paquets dans une commande, le prix du paquet baisse de ce pourcentage. "
        "Le palier le plus haut atteint s'applique, en plus de la remise du niveau de fidélité."));
    auto *entetes = new QHBoxLayout;
    entetes->setContentsMargins(14, 0, 14, 0);
    entetes->setSpacing(16);
    for (const auto &e : QList<QPair<QString, int>>{{"À PARTIR DE", 1}, {"REMISE SUR LE PAQUET", 1}, {"", 0}}) {
        auto *l = new QLabel(e.first);
        l->setObjectName("entetesColonnes");
        if (e.second == 0) l->setFixedWidth(80);
        entetes->addWidget(l, e.second);
    }
    mcCorps(cartePaliers)->addLayout(entetes);
    auto *lyLignes = new QVBoxLayout;
    lyLignes->setSpacing(8);
    mcCorps(cartePaliers)->addLayout(lyLignes);
    auto *btnAjouter = mcBouton("+  Ajouter un palier", "secondaire");
    mcCorps(cartePaliers)->addWidget(btnAjouter, 0, Qt::AlignLeft);
    pile->addWidget(cartePaliers);

    // ---------- Carte simulateur ----------
    auto *carteSimu = mcCarte("Simulateur de prix");
    auto *comboProduit = new QComboBox;
    mcRemplirProduits(comboProduit, produits, false);
    auto *paquetsSimu = new QSpinBox;
    paquetsSimu->setRange(1, 9999);
    paquetsSimu->setValue(50);
    paquetsSimu->setSuffix(" paquet(s)");
    auto *grilleSimu = new QGridLayout;
    grilleSimu->setHorizontalSpacing(16);
    grilleSimu->setVerticalSpacing(12);
    grilleSimu->addWidget(mcChamp("Article", comboProduit), 0, 0, 1, 2);
    grilleSimu->addWidget(mcChamp("Quantité commandée", paquetsSimu), 0, 2);
    auto *prixNormal = new QLabel, *remise = new QLabel, *prixRemise = new QLabel, *totalSimu = new QLabel;
    for (QLabel *l : {prixNormal, remise, prixRemise, totalSimu})
        l->setObjectName("valeur");
    grilleSimu->addWidget(mcChamp("Prix normal du paquet", prixNormal), 1, 0);
    grilleSimu->addWidget(mcChamp("Remise de la boutique", remise), 1, 1);
    grilleSimu->addWidget(mcChamp("Prix du paquet pour elle", prixRemise), 1, 2);
    grilleSimu->addWidget(mcChamp("Total HT de la commande", totalSimu), 2, 0, 1, 3);
    for (int c = 0; c < 3; ++c) grilleSimu->setColumnStretch(c, 1);
    mcCorps(carteSimu)->addLayout(grilleSimu);
    mcCorps(carteSimu)->addWidget(mcTexte("Cette remise est appliquée toute seule dans la facture pro forma "
                                          "(page Produits › détail d'un article › Imprimer la facture pro forma)."));
    pile->addWidget(carteSimu);
    pile->addStretch();

    // ---------- Lignes de paliers (ajout / retrait) ----------
    struct LignePalier { QWidget *ligne; QSpinBox *paquets; QDoubleSpinBox *remise; };
    auto lignes = std::make_shared<QList<LignePalier>>();
    auto recalculer = std::make_shared<std::function<void()>>();
    auto fidelite = std::make_shared<FideliteClient>();

    auto ajouterLigne = [=](int paquets, double pct) {
        auto *ligne = new QFrame;
        ligne->setObjectName("ligneProduit");
        auto *h = new QHBoxLayout(ligne);
        h->setContentsMargins(14, 8, 14, 8);
        h->setSpacing(16);
        auto *sp = new QSpinBox;
        sp->setRange(1, 9999);
        sp->setValue(paquets);
        sp->setPrefix("dès ");
        sp->setSuffix(" paquets");
        auto *ds = new QDoubleSpinBox;
        ds->setRange(0.5, 50);
        ds->setDecimals(1);
        ds->setSingleStep(0.5);
        ds->setValue(pct);
        ds->setPrefix("- ");
        ds->setSuffix(" %");
        auto *retirer = new QPushButton("Retirer");
        retirer->setObjectName("lienLigne");
        retirer->setCursor(Qt::PointingHandCursor);
        retirer->setFixedWidth(80);
        h->addWidget(sp, 1);
        h->addWidget(ds, 1);
        h->addWidget(retirer);
        lyLignes->addWidget(ligne);
        lignes->append({ligne, sp, ds});
        mcFusion(ligne);
        connect(sp, &QSpinBox::valueChanged, dlg, [=](int) { (*recalculer)(); });
        connect(ds, &QDoubleSpinBox::valueChanged, dlg, [=](double) { (*recalculer)(); });
        connect(retirer, &QPushButton::clicked, dlg, [=] {
            for (int i = 0; i < lignes->size(); ++i)
                if ((*lignes)[i].ligne == ligne) lignes->removeAt(i);
            ligne->deleteLater();
            (*recalculer)();
        });
    };
    auto paliersSaisis = [=]() {
        QList<PalierTarif> l;
        for (const LignePalier &lp : *lignes)
            l.append({lp.paquets->value(), lp.remise->value()});
        std::sort(l.begin(), l.end(), [](const PalierTarif &a, const PalierTarif &b) { return a.paquets < b.paquets; });
        return l;
    };
    *recalculer = [=]() {
        double palier = 0;
        int seuil = 0;
        for (const PalierTarif &p : paliersSaisis())
            if (paquetsSimu->value() >= p.paquets) { palier = p.remise; seuil = p.paquets; }
        const double pct = fidelite->remiseNiveau + palier;
        double prix = 0;
        for (const Produit &p : produits)
            if (p.id() == comboProduit->currentData().toInt()) prix = p.prixPaquet();
        const double prixR = prix * (100.0 - pct) / 100.0;
        prixNormal->setText(mcDt(prix));
        QStringList detail;
        if (fidelite->remiseNiveau > 0) detail << QString("niveau %1 %").arg(QString::number(fidelite->remiseNiveau));
        if (palier > 0) detail << QString("dès %1 paquets %2 %").arg(seuil).arg(QString::number(palier));
        remise->setText(QString("- %1 %").arg(QString::number(pct)) +
                        (detail.isEmpty() ? QString() : "  (" + detail.join(" + ") + ")"));
        prixRemise->setText(mcDt(prixR));
        totalSimu->setText(QString("%1 × %2 = %3").arg(paquetsSimu->value()).arg(mcDt(prixR), mcDt(prixR * paquetsSimu->value())));
        totalBas->setText(QString("- %1 %").arg(QString::number(pct)));
    };
    auto charger = [=]() {
        const QString id = combo->currentData().toString();
        for (const LignePalier &lp : *lignes) lp.ligne->deleteLater();
        lignes->clear();
        bool perso = false;
        for (const PalierTarif &p : Client::grilleTarif(id, &perso))
            ajouterLigne(p.paquets, p.remise);
        *fidelite = Commande::fideliteClient(id);
        niveau->setText(QString("%1  ·  - %2 %").arg(fidelite->niveau, QString::number(fidelite->remiseNiveau)));
        badgeGrille->setText(perso ? "Grille personnalisée" : "Grille par défaut");
        pastille->setText(Identifiant::formater("CLI", id));
        (*recalculer)();
    };

    connect(combo, &QComboBox::currentIndexChanged, dlg, [=](int) { charger(); });
    connect(comboProduit, &QComboBox::currentIndexChanged, dlg, [=](int) { (*recalculer)(); });
    connect(paquetsSimu, &QSpinBox::valueChanged, dlg, [=](int) { (*recalculer)(); });
    connect(btnAjouter, &QPushButton::clicked, dlg, [=] {
        const QList<PalierTarif> l = paliersSaisis();
        ajouterLigne(l.isEmpty() ? 20 : l.last().paquets + 30, l.isEmpty() ? 5.0 : qMin(50.0, l.last().remise + 5));
        (*recalculer)();
    });
    connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::reject);
    connect(btnDefaut, &QPushButton::clicked, dlg, [=] {
        if (Fenetre::question(dlg, "Grille tarifaire",
                                  "Remettre la grille par défaut (dès 20 paquets -5 %, dès 50 paquets -10 %) ?")
            != QMessageBox::Yes)
            return;
        Client::enregistrerGrille(combo->currentData().toString(), {});
        charger();
    });
    connect(btnEnregistrer, &QPushButton::clicked, dlg, [=] {
        const QList<PalierTarif> l = paliersSaisis();
        if (l.isEmpty()) {
            Fenetre::warning(dlg, "Grille tarifaire", "Ajoutez au moins un palier.");
            return;
        }
        for (int i = 1; i < l.size(); ++i) {
            if (l[i].paquets == l[i - 1].paquets) {
                Fenetre::warning(dlg, "Grille tarifaire",
                                     QString("Deux paliers commencent à %1 paquets.").arg(l[i].paquets));
                return;
            }
            if (l[i].remise <= l[i - 1].remise) {
                Fenetre::warning(dlg, "Grille tarifaire",
                                     "Un palier plus haut doit donner une remise plus grande.");
                return;
            }
        }
        if (!Client::enregistrerGrille(combo->currentData().toString(), l)) {
            Fenetre::critical(dlg, "Grille tarifaire", "Enregistrement impossible dans Oracle.");
            return;
        }
        Fenetre::information(dlg, "Grille tarifaire",
                                 "Grille enregistrée : elle s'applique dans la facture pro forma de cette boutique.");
        const int index = combo->currentIndex();
        const QSignalBlocker bloque(combo);
        mcRemplirBoutiques(combo, Client::tous(), combo->itemData(index).toString(), [](const Client &c) {
            bool perso = false;
            Client::grilleTarif(c.getId(), &perso);
            return perso ? QString("grille personnalisée") : QString();
        });
        charger();
    });

    charger();
    mcFusion(fenetre.findChild<QFrame *>("pageForm"));
    mcOuvrir(fenetre, ui->pageClients);
}

//  MÉTIER 2 : CONTRAT DE SAISON
//  La boutique s'engage sur X paquets à un prix fixé d'avance, livrés en plusieurs fois.
//  Les paquets livrés sont comptés dans ses commandes « Livrée » de la saison (module Commandes).
void MainWindow::contratSaisonClients(const QString &idClient)
{
    const QList<Client> clients = Client::tous();
    const QList<Produit> produits = Produit::lister();
    if (clients.isEmpty() || produits.isEmpty()) {
        Fenetre::information(this, "Contrat de saison", "Il faut au moins une boutique et un article.");
        return;
    }
    QString idDepart = idClient;
    if (idDepart.isEmpty()) {                  // la première boutique qui a un contrat
        const auto contrats = Client::contratsEnCours();
        if (!contrats.isEmpty()) idDepart = contrats.first().first.getId();
    }

    QDialog fenetre(this);
    QDialog *const dlg = &fenetre;          // pour les lambdas (copie du pointeur)
    auto *totalBas = new QLabel;
    auto *btnSupprimer = mcBouton("Supprimer le contrat", "dangerBas");
    auto *btnLivrer = mcBouton("Nouvelle livraison", "annulerBas");
    auto *btnFermer = mcBouton("Fermer", "annulerBas");
    auto *btnEnregistrer = mcBouton("Enregistrer le contrat", "enregistrerBas");
    QVBoxLayout *pile = mcPage(fenetre, mcTaille(this, 1180, 860), "Contrat de saison",
                               "La boutique s'engage à prendre des paquets sur la saison, à un prix fixé d'avance, "
                               "livrés en plusieurs fois.",
                               "MONTANT DU CONTRAT", totalBas, {btnSupprimer, btnLivrer, btnFermer, btnEnregistrer});
    QLabel *pastille = mcPastille(fenetre);

    // ---------- Tuiles : avancement ----------
    auto *vLivre = new QLabel, *sLivre = new QLabel, *vTemps = new QLabel, *sTemps = new QLabel;
    auto *vMontant = new QLabel, *sMontant = new QLabel, *vEtat = new QLabel, *sEtat = new QLabel;
    auto *tuiles = new QHBoxLayout;
    tuiles->setSpacing(14);
    tuiles->addWidget(mcTuile("Paquets livrés", vLivre, sLivre), 1);
    tuiles->addWidget(mcTuile("Saison écoulée", vTemps, sTemps), 1);
    tuiles->addWidget(mcTuile("Montant livré", vMontant, sMontant), 1);
    tuiles->addWidget(mcTuile("État du contrat", vEtat, sEtat), 1);
    pile->addLayout(tuiles);

    // ---------- Carte contrat ----------
    auto *badgeContrat = new QLabel;
    badgeContrat->setObjectName("badge");
    auto *carteContrat = mcCarte("Contrat", badgeContrat);
    auto *combo = new QComboBox;
    auto suffixeContrat = [](const Client &c) {
        const ContratSaison s = Client::contrat(c.getId());
        return s.existe() ? QString("%1 · %2 % livré").arg(s.saison).arg(s.avancement()) : QString();
    };
    mcRemplirBoutiques(combo, clients, idDepart, suffixeContrat);
    auto *saison = new QLineEdit;
    saison->setPlaceholderText("Ex : Hiver 2026");
    saison->setMaxLength(40);
    auto *debut = new QDateEdit;
    auto *fin = new QDateEdit;
    for (QDateEdit *d : {debut, fin}) {
        d->setCalendarPopup(true);
        d->setDisplayFormat("dd/MM/yyyy");
    }
    auto *grilleContrat = new QGridLayout;
    grilleContrat->setHorizontalSpacing(16);
    grilleContrat->addWidget(mcChamp("Boutique", combo), 0, 0);
    grilleContrat->addWidget(mcChamp("Saison", saison), 0, 1);
    grilleContrat->addWidget(mcChamp("Début", debut), 0, 2);
    grilleContrat->addWidget(mcChamp("Fin", fin), 0, 3);
    grilleContrat->setColumnStretch(0, 3);
    for (int c = 1; c < 4; ++c) grilleContrat->setColumnStretch(c, 2);
    mcCorps(carteContrat)->addLayout(grilleContrat);
    pile->addWidget(carteContrat);

    // ---------- Carte articles ----------
    auto *infoArticles = new QLabel;
    infoArticles->setObjectName("infoCarte");
    auto *carteArticles = mcCarte("Articles du contrat", infoArticles);
    mcCorps(carteArticles)->addWidget(mcTexte(
        "Paquets promis et prix fixé pour la saison. « Livrés » compte les commandes livrées de la boutique "
        "pendant la saison ; « en route » celles en préparation ou en cours de livraison."));
    auto *entetes = new QHBoxLayout;
    entetes->setContentsMargins(14, 0, 14, 0);
    entetes->setSpacing(12);
    const QList<QPair<QString, int>> colonnes = {{"ARTICLE", 0}, {"PAQUETS PROMIS", 140}, {"PRIX FIXÉ DU PAQUET", 170},
                                                 {"MONTANT", 130}, {"LIVRÉS", 200}, {"", 70}};
    for (const auto &c : colonnes) {
        auto *l = new QLabel(c.first);
        l->setObjectName("entetesColonnes");
        if (c.second > 0) l->setFixedWidth(c.second);
        entetes->addWidget(l, c.second == 0 ? 1 : 0);
    }
    mcCorps(carteArticles)->addLayout(entetes);
    auto *lyLignes = new QVBoxLayout;
    lyLignes->setSpacing(8);
    mcCorps(carteArticles)->addLayout(lyLignes);
    auto *btnAjouter = mcBouton("+  Ajouter un article", "secondaire");
    mcCorps(carteArticles)->addWidget(btnAjouter, 0, Qt::AlignLeft);
    pile->addWidget(carteArticles);

    // ---------- Carte reste à livrer ----------
    auto *carteReste = mcCarte("Reste à livrer");
    auto *reste = mcTexte(QString(), "texte");
    reste->setTextFormat(Qt::RichText);
    mcCorps(carteReste)->addWidget(reste);
    pile->addWidget(carteReste);
    pile->addStretch();

    struct LigneArticle { QWidget *ligne; QComboBox *produit; QSpinBox *paquets; QDoubleSpinBox *prix; QLabel *montant; };
    auto lignes = std::make_shared<QList<LigneArticle>>();
    auto contrat = std::make_shared<ContratSaison>();      // contrat enregistré (avec les livraisons)
    auto recalculer = std::make_shared<std::function<void()>>();

    auto ajouterLigne = [=](int idProduit, int paquets, double prix) {
        auto *ligne = new QFrame;
        ligne->setObjectName("ligneProduit");
        auto *h = new QHBoxLayout(ligne);
        h->setContentsMargins(14, 8, 14, 8);
        h->setSpacing(12);
        auto *cp = new QComboBox;
        mcRemplirProduits(cp, produits, false);
        cp->setMinimumWidth(180);   // un nom long n'élargit plus la ligne au-delà de la fenêtre (« Retirer » restait coupé)
        const int i = cp->findData(idProduit);
        if (i >= 0) cp->setCurrentIndex(i);
        auto *sp = new QSpinBox;
        sp->setRange(1, 99999);
        sp->setValue(paquets);
        sp->setFixedWidth(140);
        auto *dp = new QDoubleSpinBox;
        dp->setRange(0, 1e7);
        dp->setDecimals(3);
        dp->setSuffix(" DT");
        dp->setFixedWidth(170);
        double prixDefaut = prix;
        if (prixDefaut <= 0)
            for (const Produit &p : produits)
                if (p.id() == cp->currentData().toInt()) prixDefaut = p.prixPaquet();
        dp->setValue(prixDefaut);
        auto *montant = new QLabel;
        montant->setObjectName("totalLigne");
        montant->setFixedWidth(130);
        // livraisons (seulement pour un article déjà enregistré dans le contrat)
        auto *livres = new QWidget;
        livres->setFixedWidth(200);
        auto *colLivres = new QVBoxLayout(livres);
        colLivres->setContentsMargins(0, 0, 0, 0);
        colLivres->setSpacing(4);
        LigneContrat enregistree;
        for (const LigneContrat &lc : contrat->lignes)
            if (lc.idProduit == idProduit) enregistree = lc;
        if (enregistree.idProduit > 0) {
            const int pct = enregistree.paquets > 0 ? qRound(100.0 * qMin(enregistree.livres, enregistree.paquets)
                                                             / enregistree.paquets) : 0;
            auto *texte = new QLabel(QString("<b>%1 / %2</b>%3").arg(enregistree.livres).arg(enregistree.paquets)
                                         .arg(enregistree.enRoute > 0 ? QString(" · %1 en route").arg(enregistree.enRoute)
                                                                      : QString()));
            texte->setObjectName("texte");
            colLivres->addWidget(texte);
            colLivres->addWidget(mcBarre(pct, pct >= 100 ? "#3F7A58" : "#13878A"));
        } else {
            auto *texte = new QLabel("— nouvel article");
            texte->setObjectName("aide");
            colLivres->addWidget(texte);
        }
        auto *retirer = new QPushButton("Retirer");
        retirer->setObjectName("lienLigne");
        retirer->setCursor(Qt::PointingHandCursor);
        retirer->setFixedWidth(70);
        h->addWidget(cp, 1);
        h->addWidget(sp);
        h->addWidget(dp);
        h->addWidget(montant);
        h->addWidget(livres);
        h->addWidget(retirer);
        lyLignes->addWidget(ligne);
        lignes->append({ligne, cp, sp, dp, montant});
        mcFusion(ligne);
        connect(cp, &QComboBox::currentIndexChanged, dlg, [=](int) {
            for (const Produit &p : produits)
                if (p.id() == cp->currentData().toInt()) dp->setValue(p.prixPaquet());
            (*recalculer)();
        });
        connect(sp, &QSpinBox::valueChanged, dlg, [=](int) { (*recalculer)(); });
        connect(dp, &QDoubleSpinBox::valueChanged, dlg, [=](double) { (*recalculer)(); });
        connect(retirer, &QPushButton::clicked, dlg, [=] {
            for (int k = 0; k < lignes->size(); ++k)
                if ((*lignes)[k].ligne == ligne) lignes->removeAt(k);
            ligne->deleteLater();
            (*recalculer)();
        });
    };

    *recalculer = [=]() {
        double total = 0;
        int paquets = 0;
        for (const LigneArticle &l : *lignes) {
            const double m = l.paquets->value() * l.prix->value();
            l.montant->setText(mcDt(m));
            total += m;
            paquets += l.paquets->value();
        }
        totalBas->setText(mcDt(total));
        infoArticles->setText(QString("%1 article(s) · %2 paquet(s)").arg(lignes->size()).arg(paquets));
    };

    auto afficherSuivi = [=]() {
        const ContratSaison &c = *contrat;
        if (!c.existe()) {
            vLivre->setText("—");
            sLivre->setText("Pas encore de contrat");
            vTemps->setText("—");
            sTemps->setText("Choisissez les dates");
            vMontant->setText("—");
            sMontant->setText(" ");
            vEtat->setText("Nouveau");
            sEtat->setText("À enregistrer");
            reste->setText("Enregistrez le contrat pour suivre les livraisons.");
            badgeContrat->setText("Nouveau contrat");
            return;
        }
        vLivre->setText(QString("%1 / %2").arg(c.totalLivres()).arg(c.totalPaquets()));
        sLivre->setText(QString("%1 % des paquets promis").arg(c.avancement()));
        vTemps->setText(QString("%1 %").arg(c.avancementAttendu()));
        sTemps->setText(QString("du %1 au %2").arg(c.debut.toString("dd/MM/yyyy"), c.fin.toString("dd/MM/yyyy")));
        vMontant->setText(mcDt(c.montantLivre()));
        sMontant->setText("sur " + mcDt(c.montantTotal()));
        const bool fini = c.avancement() >= 100;
        vEtat->setText(fini ? "Terminé" : (c.enRetard() ? "En retard" : "Dans les temps"));
        vEtat->setStyleSheet(QString("color:%1;").arg(fini ? "#3F7A58" : (c.enRetard() ? "#E2712B" : "#13878A")));
        sEtat->setText(c.enRetard() ? QString("Livré %1 % alors que %2 % de la saison est passée")
                                          .arg(c.avancement()).arg(c.avancementAttendu())
                                    : QString("Livraisons au rythme de la saison"));
        QStringList lignesReste;
        for (const LigneContrat &l : c.lignes)
            lignesReste << (l.reste() > 0
                                ? QString("• <b>%1</b> : encore <b>%2 paquet(s)</b> à livrer (%3)")
                                      .arg(l.nom.toHtmlEscaped()).arg(l.reste()).arg(mcDt(l.reste() * l.prixPaquet))
                                : QString("• <b>%1</b> : <span style='color:#3F7A58;'>tout est livré</span>")
                                      .arg(l.nom.toHtmlEscaped()));
        reste->setText(lignesReste.join("<br>"));
        badgeContrat->setText(c.saison);
    };

    auto charger = [=]() {
        const QString id = combo->currentData().toString();
        pastille->setText(Identifiant::formater("CLI", id));
        *contrat = Client::contrat(id);
        for (const LigneArticle &l : *lignes) l.ligne->deleteLater();
        lignes->clear();
        if (contrat->existe()) {
            saison->setText(contrat->saison);
            debut->setDate(contrat->debut);
            fin->setDate(contrat->fin);
            for (const LigneContrat &l : contrat->lignes)
                ajouterLigne(l.idProduit, l.paquets, l.prixPaquet);
        } else {
            const QDate aujourdhui = QDate::currentDate();
            const int m = aujourdhui.month();
            const QString nom = (m == 12 || m <= 2) ? "Hiver" : (m <= 5 ? "Printemps" : (m <= 8 ? "Été" : "Automne"));
            saison->setText(QString("%1 %2").arg(nom).arg(aujourdhui.year()));
            debut->setDate(aujourdhui);
            fin->setDate(aujourdhui.addMonths(3));
            ajouterLigne(produits.first().id(), 20, 0);
        }
        btnSupprimer->setEnabled(contrat->existe());
        btnLivrer->setEnabled(contrat->existe());
        afficherSuivi();
        (*recalculer)();
    };

    connect(combo, &QComboBox::currentIndexChanged, dlg, [=](int) { charger(); });
    connect(btnAjouter, &QPushButton::clicked, dlg, [=] {
        ajouterLigne(produits.first().id(), 10, 0);
        (*recalculer)();
    });
    connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::reject);
    connect(btnEnregistrer, &QPushButton::clicked, dlg, [=] {
        ContratSaison c;
        c.saison = saison->text().trimmed();
        c.debut = debut->date();
        c.fin = fin->date();
        if (c.saison.isEmpty()) {
            Fenetre::warning(dlg, "Contrat de saison", "Donnez un nom à la saison (ex : Hiver 2026).");
            saison->setFocus();
            return;
        }
        if (c.fin <= c.debut) {
            Fenetre::warning(dlg, "Contrat de saison", "La fin de la saison doit être après son début.");
            return;
        }
        QSet<int> vus;
        for (const LigneArticle &l : *lignes) {
            const int idP = l.produit->currentData().toInt();
            if (vus.contains(idP)) {
                Fenetre::warning(dlg, "Contrat de saison",
                                     "Un article est choisi deux fois : regroupez ses paquets sur une seule ligne.");
                return;
            }
            vus.insert(idP);
            LigneContrat lc;
            lc.idProduit = idP;
            lc.paquets = l.paquets->value();
            lc.prixPaquet = l.prix->value();
            c.lignes.append(lc);
        }
        if (c.lignes.isEmpty()) {
            Fenetre::warning(dlg, "Contrat de saison", "Ajoutez au moins un article au contrat.");
            return;
        }
        if (!Client::enregistrerContrat(combo->currentData().toString(), c)) {
            Fenetre::critical(dlg, "Contrat de saison",
                                  "Enregistrement impossible (trop d'articles pour la colonne CONTRAT_SAISON ?).");
            return;
        }
        const QSignalBlocker bloque(combo);
        mcRemplirBoutiques(combo, Client::tous(), combo->currentData().toString(), suffixeContrat);
        charger();
        Fenetre::information(dlg, "Contrat de saison", "Contrat enregistré.");
    });
    connect(btnSupprimer, &QPushButton::clicked, dlg, [=] {
        if (Fenetre::question(dlg, "Contrat de saison", "Supprimer le contrat de cette boutique ?")
            != QMessageBox::Yes)
            return;
        Client::supprimerContrat(combo->currentData().toString());
        const QSignalBlocker bloque(combo);
        mcRemplirBoutiques(combo, Client::tous(), combo->currentData().toString(), suffixeContrat);
        charger();
    });
    QString aCommander;
    connect(btnLivrer, &QPushButton::clicked, dlg, [&, combo] {
        aCommander = combo->currentData().toString();
        fenetre.accept();
    });

    charger();
    mcFusion(fenetre.findChild<QFrame *>("pageForm"));
    mcOuvrir(fenetre, ui->pageClients);
    if (!aCommander.isEmpty())
        commanderPourClient(aCommander);       // « Nouvelle commande » avec cette boutique
}

//  MÉTIER 3 : PRÉ-COMMANDE SUR COLLECTION
//  Les boutiques réservent un modèle avant sa fabrication. Quand le total des réservations atteint
//  le seuil du modèle, l'application envoie toute seule une demande de production à l'Atelier
//  (notifications de l'application : cloche + Windows, comme la demande de production du module Produit).
void MainWindow::precommandesClients()
{
    QList<Client> actifs;
    for (const Client &c : Client::tous())
        if (c.getStatut() == "Actif") actifs.append(c);
    const QList<Produit> produits = Produit::lister();
    if (actifs.isEmpty() || produits.isEmpty()) {
        Fenetre::information(this, "Pré-commande", "Il faut au moins une boutique active et un modèle.");
        return;
    }

    QDialog fenetre(this);
    QDialog *const dlg = &fenetre;          // pour les lambdas (copie du pointeur)
    auto *totalBas = new QLabel;
    auto *btnFermer = mcBouton("Fermer", "annulerBas");
    QVBoxLayout *pile = mcPage(fenetre, mcTaille(this, 1180, 860), "Pré-commande sur collection",
                               "Les boutiques réservent un modèle avant sa fabrication ; au seuil, la demande de "
                               "production part toute seule à l'Atelier.",
                               "PAQUETS RÉSERVÉS", totalBas, {btnFermer});
    mcPastille(fenetre)->setText("COLLECTION");

    // ---------- Nouvelle réservation ----------
    auto *carteReserver = mcCarte("Nouvelle réservation");
    auto *comboBoutique = new QComboBox;
    mcRemplirBoutiques(comboBoutique, actifs, QString());
    auto *comboModele = new QComboBox;
    mcRemplirProduits(comboModele, produits, true);
    auto *paquets = new QSpinBox;
    paquets->setRange(1, 9999);
    paquets->setValue(10);
    paquets->setSuffix(" paquet(s)");
    auto *btnReserver = mcBouton("Réserver", "secondaire");
    btnReserver->setFixedHeight(42);          // même hauteur que les champs
    auto *grille = new QGridLayout;
    grille->setHorizontalSpacing(16);
    grille->addWidget(mcChamp("Boutique", comboBoutique), 0, 0);
    grille->addWidget(mcChamp("Modèle de la collection", comboModele), 0, 1);
    grille->addWidget(mcChamp("Paquets", paquets), 0, 2);
    grille->addWidget(btnReserver, 0, 3, Qt::AlignBottom);
    grille->setColumnStretch(0, 3);
    grille->setColumnStretch(1, 3);
    grille->setColumnStretch(2, 2);
    mcCorps(carteReserver)->addLayout(grille);
    pile->addWidget(carteReserver);

    // ---------- Modèles réservés ----------
    auto *infoModeles = new QLabel;
    infoModeles->setObjectName("infoCarte");
    auto *carteModeles = mcCarte("Modèles réservés", infoModeles);
    mcCorps(carteModeles)->addWidget(mcTexte(
        "Seuil = nombre de paquets réservés à partir duquel la production vaut le coup. Quand il est atteint, "
        "la demande de production est envoyée dans les notifications. « Production lancée » vide les réservations "
        "du modèle (les boutiques passent ensuite leurs commandes)."));
    auto *tableModeles = mcTable({"Modèle", "Réservé", "Seuil", "Avancement", "Boutiques", "État", ""});
    tableModeles->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    const int largeurs[] = {0, 90, 140, 170, 90, 210, 150};
    for (int c = 1; c < 7; ++c) {
        tableModeles->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
        tableModeles->setColumnWidth(c, largeurs[c]);
    }
    mcCorps(carteModeles)->addWidget(tableModeles);
    pile->addWidget(carteModeles);

    // ---------- Réservations du modèle choisi ----------
    auto *titreDetail = new QLabel;
    titreDetail->setObjectName("infoCarte");
    auto *carteDetail = mcCarte("Réservations du modèle", titreDetail);
    auto *tableDetail = mcTable({"Boutique", "Paquets", "Réservé le", ""});
    tableDetail->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int c = 1; c < 4; ++c) {
        tableDetail->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
        tableDetail->setColumnWidth(c, c == 3 ? 150 : 140);
    }
    mcCorps(carteDetail)->addWidget(tableDetail);
    pile->addWidget(carteDetail);
    pile->addStretch();

    auto modeleChoisi = std::make_shared<int>(0);
    auto rafraichir = std::make_shared<std::function<void()>>();

    // Seuils atteints : demande de production envoyée à l'Atelier (une seule fois par modèle)
    auto verifierSeuils = [this, dlg]() {
        QStringList envoyees;
        for (const ModelePrecommande &m : Client::precommandes()) {
            if (!m.seuilAtteint() || m.demandeEnvoyee.isValid())
                continue;
            if (m_centreNotifs) {
                NotificationApp n;
                n.cle = QString("precommande-%1-%2").arg(m.idProduit).arg(QDateTime::currentMSecsSinceEpoch());
                n.categorie = "production";
                n.titre = "Demande de production (pré-commandes) : " + m.nom;
                n.message = QString("%1 paquet(s) réservé(s) par %2 boutique(s) · seuil de %3 atteint")
                                .arg(m.total).arg(m.reservations.size()).arg(m.seuil);
                n.module = "produits";
                n.cible = QString::number(m.idProduit);
                n.date = QDateTime::currentDateTime();
                m_centreNotifs->ajouter(n);    // cloche + notification Windows
            }
            Client::marquerDemandeEnvoyee(m.idProduit);
            envoyees << QString("• %1 : %2 paquet(s) réservé(s) (seuil %3)").arg(m.nom).arg(m.total).arg(m.seuil);
        }
        if (!envoyees.isEmpty())
            Fenetre::information(dlg, "Seuil atteint",
                                     "Demande de production envoyée à l'Atelier (notifications) :\n\n"
                                         + envoyees.join("\n"));
    };

    *rafraichir = [=]() {
        const QList<ModelePrecommande> modeles = Client::precommandes();
        int total = 0;
        tableModeles->setRowCount(modeles.size());
        int ligneChoisie = modeles.isEmpty() ? -1 : 0;
        for (int r = 0; r < modeles.size(); ++r) {
            const ModelePrecommande &m = modeles[r];
            total += m.total;
            if (m.idProduit == *modeleChoisi) ligneChoisie = r;
            auto *nom = mcItem(m.nom, true, "#0F6F74");
            nom->setData(Qt::UserRole, m.idProduit);
            tableModeles->setItem(r, 0, nom);
            tableModeles->setItem(r, 1, mcItem(QString("%1 paquet(s)").arg(m.total), true));
            auto *seuil = new QSpinBox;
            seuil->setRange(1, 9999);
            seuil->setValue(m.seuil);
            seuil->setSuffix(" paq.");
            mcFusion(seuil);
            const int idP = m.idProduit;
            connect(seuil, &QSpinBox::editingFinished, dlg, [=] {
                if (seuil->value() == Client::seuilPrecommande(idP)) return;
                Client::setSeuilPrecommande(idP, seuil->value());
                QTimer::singleShot(0, dlg, [=] {   // le tableau est reconstruit après le signal
                    verifierSeuils();
                    (*rafraichir)();
                });
            });
            tableModeles->setCellWidget(r, 2, mcCellule(seuil, 4));
            const int pct = m.seuil > 0 ? qRound(100.0 * m.total / m.seuil) : 0;
            tableModeles->setCellWidget(r, 3, mcCellule(mcBarre(pct, m.seuilAtteint() ? "#3F7A58" : "#13878A"), 10));
            tableModeles->setItem(r, 4, mcItem(QString::number(m.reservations.size())));
            QLabel *etat = m.demandeEnvoyee.isValid()
                               ? mcBadge("Demande envoyée le " + m.demandeEnvoyee.toString("dd/MM"), "#E2EEE4", "#13878A")
                               : (m.seuilAtteint() ? mcBadge("Seuil atteint", "#FBEADB", "#E2712B")
                                                   : mcBadge(QString("Encore %1 paquet(s)").arg(m.seuil - m.total),
                                                             "#E4EFEA", "#1DA19F"));
            tableModeles->setCellWidget(r, 5, mcCellule(etat));
            auto *lancer = new QPushButton("Production lancée");
            lancer->setObjectName("lienVert");
            lancer->setCursor(Qt::PointingHandCursor);
            lancer->setToolTip("Vide les réservations de ce modèle");
            connect(lancer, &QPushButton::clicked, dlg, [=] {
                if (Fenetre::question(dlg, "Production lancée",
                                          QString("La production de « %1 » est lancée ?\n"
                                                  "Les %2 réservation(s) du modèle seront vidées.")
                                              .arg(m.nom).arg(m.reservations.size())) != QMessageBox::Yes)
                    return;
                Client::cloturerPrecommande(idP);
                QTimer::singleShot(0, dlg, [=] { (*rafraichir)(); });
            });
            tableModeles->setCellWidget(r, 6, mcCellule(lancer));
        }
        mcAjusterTable(tableModeles, 2);
        totalBas->setText(QString("%1 paquet(s)").arg(total));
        infoModeles->setText(QString("%1 modèle(s)").arg(modeles.size()));

        // détail du modèle choisi
        *modeleChoisi = ligneChoisie >= 0 ? modeles[ligneChoisie].idProduit : 0;
        {
            const QSignalBlocker bloque(tableModeles);
            if (ligneChoisie >= 0) tableModeles->selectRow(ligneChoisie);
        }
        const ModelePrecommande m = ligneChoisie >= 0 ? modeles[ligneChoisie] : ModelePrecommande();
        titreDetail->setText(ligneChoisie >= 0 ? m.nom : QString("Aucune réservation"));
        tableDetail->setRowCount(m.reservations.size());
        for (int r = 0; r < m.reservations.size(); ++r) {
            const Reservation &res = m.reservations[r];
            tableDetail->setItem(r, 0, mcItem(res.nomClient, true, "#0F6F74"));
            tableDetail->setItem(r, 1, mcItem(QString("%1 paquet(s)").arg(res.paquets)));
            tableDetail->setItem(r, 2, mcItem(res.date.toString("dd/MM/yyyy")));
            auto *annuler = new QPushButton("Annuler");
            annuler->setObjectName("lienLigne");
            annuler->setCursor(Qt::PointingHandCursor);
            const QString idC = res.idClient;
            const int idP = res.idProduit;
            connect(annuler, &QPushButton::clicked, dlg, [=] {
                if (Fenetre::question(dlg, "Pré-commande",
                                          QString("Annuler la réservation de %1 ?").arg(res.nomClient))
                    != QMessageBox::Yes)
                    return;
                Client::annulerReservation(idC, idP);
                QTimer::singleShot(0, dlg, [=] { (*rafraichir)(); });
            });
            tableDetail->setCellWidget(r, 3, mcCellule(annuler));
        }
        mcAjusterTable(tableDetail, 2);
    };

    connect(tableModeles, &QTableWidget::currentCellChanged, dlg, [=](int ligne, int, int, int) {
        if (ligne < 0 || !tableModeles->item(ligne, 0)) return;
        const int idP = tableModeles->item(ligne, 0)->data(Qt::UserRole).toInt();
        if (idP == *modeleChoisi) return;
        *modeleChoisi = idP;
        QTimer::singleShot(0, dlg, [=] { (*rafraichir)(); });
    });
    connect(btnReserver, &QPushButton::clicked, dlg, [=] {
        const int idP = comboModele->currentData().toInt();
        if (!Client::reserver(comboBoutique->currentData().toString(), idP, paquets->value())) {
            Fenetre::critical(dlg, "Pré-commande", "Réservation impossible (trop de réservations ?).");
            return;
        }
        *modeleChoisi = idP;
        verifierSeuils();                       // la demande part toute seule si le seuil est atteint
        (*rafraichir)();
    });
    connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::reject);

    verifierSeuils();
    (*rafraichir)();
    mcFusion(fenetre.findChild<QFrame *>("pageForm"));
    mcOuvrir(fenetre, ui->pageClients);
}

//  MÉTIER 4 : DÉPÔT-VENTE
//  Des paquets sont laissés chez la boutique (ils sortent du stock). À la fin du mois, on note ce qu'elle
//  a vendu : c'est facturé (ajouté à son crédit) et le reste revient dans le Stock.
void MainWindow::depotVenteClients(const QString &idClient)
{
    const QList<Client> clients = Client::tous();
    if (clients.isEmpty()) {
        Fenetre::information(this, "Dépôt-vente", "Ajoutez d'abord une boutique.");
        return;
    }
    QString idDepart = idClient;
    if (idDepart.isEmpty()) {
        const auto depots = Client::boutiquesEnDepot();
        if (!depots.isEmpty()) idDepart = depots.first().first.getId();
    }

    QDialog fenetre(this);
    QDialog *const dlg = &fenetre;          // pour les lambdas (copie du pointeur)
    auto *totalBas = new QLabel;
    auto *btnFermer = mcBouton("Fermer", "annulerBas");
    auto *btnCloturer = mcBouton("Clôturer le mois", "enregistrerBas");
    QVBoxLayout *pile = mcPage(fenetre, mcTaille(this, 1180, 880), "Dépôt-vente",
                               "Des paquets restent chez la boutique ; en fin de mois, on facture ce qui est vendu "
                               "et le reste revient dans le stock.",
                               "À FACTURER CE MOIS", totalBas, {btnFermer, btnCloturer});
    QLabel *pastille = mcPastille(fenetre);

    // ---------- Tuiles ----------
    auto *vDepot = new QLabel, *sDepot = new QLabel, *vValeur = new QLabel, *sValeur = new QLabel;
    auto *vCredit = new QLabel, *sCredit = new QLabel;
    auto *tuiles = new QHBoxLayout;
    tuiles->setSpacing(14);
    tuiles->addWidget(mcTuile("Paquets en dépôt", vDepot, sDepot), 1);
    tuiles->addWidget(mcTuile("Valeur du dépôt", vValeur, sValeur), 1);
    tuiles->addWidget(mcTuile("Crédit de la boutique", vCredit, sCredit), 1);
    pile->addLayout(tuiles);

    // ---------- Boutique + dépôt ----------
    auto *carteDeposer = mcCarte("Déposer des paquets");
    auto *combo = new QComboBox;
    auto suffixeDepot = [](const Client &c) {
        int n = 0;
        for (const LigneDepot &l : Client::depots(c.getId())) n += l.paquets;
        return n > 0 ? QString("%1 paquet(s) en dépôt").arg(n) : QString();
    };
    mcRemplirBoutiques(combo, clients, idDepart, suffixeDepot);
    auto *comboProduit = new QComboBox;
    auto *paquets = new QSpinBox;
    paquets->setRange(1, 9999);
    paquets->setValue(5);
    paquets->setSuffix(" paquet(s)");
    auto *btnDeposer = mcBouton("Déposer", "secondaire");
    btnDeposer->setFixedHeight(42);           // même hauteur que les champs
    auto *grille = new QGridLayout;
    grille->setHorizontalSpacing(16);
    grille->addWidget(mcChamp("Boutique", combo), 0, 0);
    grille->addWidget(mcChamp("Article (sort du stock)", comboProduit), 0, 1);
    grille->addWidget(mcChamp("Paquets", paquets), 0, 2);
    grille->addWidget(btnDeposer, 0, 3, Qt::AlignBottom);
    grille->setColumnStretch(0, 3);
    grille->setColumnStretch(1, 3);
    grille->setColumnStretch(2, 2);
    mcCorps(carteDeposer)->addLayout(grille);
    pile->addWidget(carteDeposer);

    // ---------- Fin du mois : vendus ----------
    auto *infoDepot = new QLabel;
    infoDepot->setObjectName("infoCarte");
    auto *carteVendus = mcCarte("Fin du mois : paquets vendus", infoDepot);
    mcCorps(carteVendus)->addWidget(mcTexte(
        "Indiquez combien de paquets la boutique a vendus. À la clôture, le vendu est facturé (ajouté à son "
        "crédit) et les paquets restants reviennent dans le stock de l'article."));
    auto *table = mcTable({"Article", "Déposé le", "Déposés", "Prix du paquet", "Vendus", "Facturé", "Retour au stock"});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    const int largeurs[] = {0, 110, 90, 140, 140, 130, 130};
    for (int c = 1; c < 7; ++c) {
        table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
        table->setColumnWidth(c, largeurs[c]);
    }
    mcCorps(carteVendus)->addWidget(table);
    pile->addWidget(carteVendus);

    // ---------- Historique ----------
    auto *carteHisto = mcCarte("Clôtures précédentes");
    auto *histo = mcTexte(QString(), "texte");
    histo->setTextFormat(Qt::RichText);
    mcCorps(carteHisto)->addWidget(histo);
    pile->addWidget(carteHisto);
    pile->addStretch();

    auto vendus = std::make_shared<QList<QSpinBox *>>();
    auto lignesDepot = std::make_shared<QList<LigneDepot>>();
    auto recalculer = std::make_shared<std::function<void()>>();

    *recalculer = [=]() {
        double facture = 0;
        int retour = 0;
        for (int r = 0; r < lignesDepot->size() && r < vendus->size(); ++r) {
            const LigneDepot &l = (*lignesDepot)[r];
            const int v = (*vendus)[r]->value();
            facture += v * l.prixPaquet;
            retour += l.paquets - v;
            if (QTableWidgetItem *it = table->item(r, 5)) it->setText(mcDt(v * l.prixPaquet));
            if (QTableWidgetItem *it = table->item(r, 6)) it->setText(QString("%1 paquet(s)").arg(l.paquets - v));
        }
        totalBas->setText(mcDt(facture));
        infoDepot->setText(lignesDepot->isEmpty() ? QString("Rien en dépôt")
                                                  : QString("%1 paquet(s) reviendront au stock").arg(retour));
        btnCloturer->setEnabled(!lignesDepot->isEmpty());
    };

    auto charger = [=]() {
        const QString id = combo->currentData().toString();
        pastille->setText(Identifiant::formater("CLI", id));
        {
            const QSignalBlocker bloque(comboProduit);
            const int idP = comboProduit->currentData().toInt();
            mcRemplirProduits(comboProduit, Produit::lister(), true);   // stock à jour
            const int i = comboProduit->findData(idP);
            if (i >= 0) comboProduit->setCurrentIndex(i);
        }
        *lignesDepot = Client::depots(id);
        vendus->clear();
        table->setRowCount(lignesDepot->size());
        int n = 0;
        double valeur = 0;
        for (int r = 0; r < lignesDepot->size(); ++r) {
            const LigneDepot &l = (*lignesDepot)[r];
            n += l.paquets;
            valeur += l.paquets * l.prixPaquet;
            table->setItem(r, 0, mcItem(l.nom, true, "#0F6F74"));
            table->setItem(r, 1, mcItem(l.date.toString("dd/MM/yyyy")));
            table->setItem(r, 2, mcItem(QString::number(l.paquets), true));
            table->setItem(r, 3, mcItem(mcDt(l.prixPaquet)));
            auto *sp = new QSpinBox;
            sp->setRange(0, l.paquets);
            sp->setValue(0);
            mcFusion(sp);
            connect(sp, &QSpinBox::valueChanged, dlg, [=](int) { (*recalculer)(); });
            vendus->append(sp);
            table->setCellWidget(r, 4, mcCellule(sp, 4));
            table->setItem(r, 5, mcItem(QString(), true, "#13878A"));
            table->setItem(r, 6, mcItem(QString()));
        }
        mcAjusterTable(table, 2);
        vDepot->setText(QString::number(n));
        sDepot->setText(QString("%1 article(s)").arg(lignesDepot->size()));
        vValeur->setText(mcDt(valeur));
        sValeur->setText("si tout est vendu");
        Client c;
        if (Client::lire(id, c)) {
            const CreditClient cc = Commande::creditClient(id);     // même total que la page Clients
            vCredit->setText(mcDt(cc.du()));
            sCredit->setText(cc.plafond > 0 ? "plafond " + mcDt(cc.plafond) : QString("Pas de crédit accordé"));
            vCredit->setStyleSheet(cc.plafond > 0 && cc.du() > cc.plafond ? "color:#B4432F;" : QString());
        }
        QStringList h;
        for (const ClotureDepot &cl : Client::historiqueDepot(id))
            h << QString("• <b>%1</b> : %2 paquet(s) vendu(s), <b>%3</b> facturés, %4 paquet(s) revenu(s) au stock")
                     .arg(cl.date.toString("dd/MM/yyyy")).arg(cl.vendus).arg(mcDt(cl.montant)).arg(cl.retour);
        histo->setText(h.isEmpty() ? QString("Aucune clôture pour cette boutique.") : h.join("<br>"));
        (*recalculer)();
    };

    connect(combo, &QComboBox::currentIndexChanged, dlg, [=](int) { charger(); });
    connect(btnDeposer, &QPushButton::clicked, dlg, [=] {
        QString erreur;
        if (!Client::deposer(combo->currentData().toString(), comboProduit->currentData().toInt(), paquets->value(),
                             &erreur)) {
            Fenetre::warning(dlg, "Dépôt-vente", erreur);
            return;
        }
        const QSignalBlocker bloque(combo);
        mcRemplirBoutiques(combo, Client::tous(), combo->currentData().toString(), suffixeDepot);
        charger();
    });
    connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::reject);
    connect(btnCloturer, &QPushButton::clicked, dlg, [=] {
        QList<int> v;
        int nbVendus = 0;
        for (QSpinBox *sp : *vendus) {
            v << sp->value();
            nbVendus += sp->value();
        }
        if (Fenetre::question(dlg, "Clôturer le mois",
                                  QString("%1 paquet(s) vendu(s) : %2 à facturer.\n"
                                          "Les paquets non vendus reviennent dans le stock.\n\nClôturer le mois ?")
                                      .arg(nbVendus).arg(totalBas->text())) != QMessageBox::Yes)
            return;
        const QString id = combo->currentData().toString();
        const QList<LigneDepot> avant = *lignesDepot;
        ClotureDepot res;
        QString erreur;
        if (!Client::cloturerDepot(id, v, &res, &erreur)) {
            Fenetre::critical(dlg, "Dépôt-vente", erreur);
            return;
        }
        Client c;
        Client::lire(id, c);
        QString message = QString("Mois clôturé :\n• %1 paquet(s) vendu(s) : %2 HT, soit %3 TTC ajoutés au crédit de la boutique\n"
                                  "• %4 paquet(s) revenu(s) dans le stock")
                              .arg(res.vendus).arg(mcDt(res.montant), mcDt(res.montantTtc)).arg(res.retour);
        const CreditClient cc = Commande::creditClient(id);
        if (cc.plafond > 0 && cc.du() > cc.plafond)
            message += QString("\n\nAttention : le crédit (%1) dépasse le plafond (%2).")
                           .arg(mcDt(cc.du()), mcDt(cc.plafond));
        message += "\n\nEnregistrer le relevé en PDF ?";
        if (Fenetre::question(dlg, "Dépôt-vente", message) == QMessageBox::Yes) {
            const QString f = QFileDialog::getSaveFileName(dlg, "Relevé de dépôt-vente",
                                                           QString("releve_depot_%1_%2.pdf")
                                                               .arg(id, res.date.toString("yyyyMM")),
                                                           "PDF (*.pdf)");
            if (!f.isEmpty()) {
                QString html = PdfMaison::entete("Relevé de dépôt-vente",
                                                 QString("%1 · %2 · clôture du %3")
                                                     .arg(c.getNom(), id, res.date.toString("dd/MM/yyyy")));
                html += PdfMaison::debutTableau({"Article", "Déposés", "Vendus", "Prix du paquet", "Facturé", "Retour au stock"});
                for (int i = 0; i < avant.size(); ++i) {
                    const int vi = qBound(0, v.value(i), avant[i].paquets);
                    html += QString("<tr bgcolor=\"" + PdfMaison::fondLigne(i) + "\"><td>%1</td><td align='center'>%2</td><td align='center'>%3</td>"
                                    "<td align='right'>%4</td><td align='right'>%5</td><td align='center'>%6</td></tr>")
                                .arg(avant[i].nom.toHtmlEscaped()).arg(avant[i].paquets).arg(vi)
                                .arg(mcDt(avant[i].prixPaquet), mcDt(vi * avant[i].prixPaquet))
                                .arg(avant[i].paquets - vi);
                }
                html += QString("</table><h3 align='right' style='color:#13878A;'>Total facturé : %1</h3>")
                            .arg(mcDt(res.montant));
                html += PdfMaison::pied();
                QTextDocument doc;
                doc.setDefaultFont(QFont("DS Manrope", 8));
                doc.setHtml(html);
                QPdfWriter pdf(f);
                pdf.setPageSize(QPageSize(QPageSize::A4));
                doc.print(&pdf);
            }
        }
        const QSignalBlocker bloque(combo);
        mcRemplirBoutiques(combo, Client::tous(), id, suffixeDepot);
        charger();
    });

    charger();
    mcFusion(fenetre.findChild<QFrame *>("pageForm"));
    mcOuvrir(fenetre, ui->pageClients);
}

//  MÉTIER 5 : RISTOURNE ANNUELLE
//  Au-dessus d'un montant d'achats sur l'année (commandes livrées), la boutique reçoit un avoir
//  (ex : 3 %) ; il est gardé dans CLIENTS.AVOIR et s'accorde en remise sur son prochain devis.
void MainWindow::ristourneClients()
{
    QDialog fenetre(this);
    QDialog *const dlg = &fenetre;          // pour les lambdas (copie du pointeur)
    auto *totalBas = new QLabel;
    auto *btnFermer = mcBouton("Fermer", "annulerBas");
    auto *btnAttribuer = mcBouton("Attribuer les avoirs", "enregistrerBas");
    QVBoxLayout *pile = mcPage(fenetre, mcTaille(this, 1120, 860), "Ristourne annuelle",
                               "Au-dessus d'un montant d'achats sur l'année, la boutique reçoit un avoir "
                               "à déduire de sa prochaine commande.",
                               "AVOIRS À ATTRIBUER", totalBas, {btnFermer, btnAttribuer});
    QLabel *pastille = mcPastille(fenetre);

    // ---------- Règle ----------
    auto *carteRegle = mcCarte("Règle de la ristourne");
    const QDate aujourdhui = QDate::currentDate();
    auto *annee = new QSpinBox;
    annee->setRange(2020, aujourdhui.year());
    annee->setValue(aujourdhui.month() == 12 ? aujourdhui.year() : aujourdhui.year() - 1);
    auto *seuil = new QDoubleSpinBox;
    seuil->setRange(0, 1e8);
    seuil->setDecimals(0);
    seuil->setSingleStep(1000);
    seuil->setSuffix(" DT");
    seuil->setValue(mcReglages().value("ristourne/seuil", 10000).toDouble());
    auto *taux = new QDoubleSpinBox;
    taux->setRange(0.5, 20);
    taux->setDecimals(1);
    taux->setSingleStep(0.5);
    taux->setSuffix(" %");
    taux->setValue(mcReglages().value("ristourne/taux", 3).toDouble());
    auto *grille = new QGridLayout;
    grille->setHorizontalSpacing(16);
    grille->addWidget(mcChamp("Année des achats", annee), 0, 0);
    grille->addWidget(mcChamp("Seuil d'achats de l'année", seuil), 0, 1);
    grille->addWidget(mcChamp("Taux de la ristourne", taux), 0, 2);
    for (int c = 0; c < 3; ++c) grille->setColumnStretch(c, 1);
    mcCorps(carteRegle)->addLayout(grille);
    mcCorps(carteRegle)->addWidget(mcTexte(
        "Achats = commandes « Livrée » de la boutique pendant l'année. Une ristourne n'est donnée qu'une fois par année. "
        "L'avoir est gardé sur la fiche de la boutique. Il n'est pas déduit automatiquement : accordez-le en remise "
        "sur son prochain devis."));
    pile->addWidget(carteRegle);

    // ---------- Tuiles ----------
    auto *vEligibles = new QLabel, *sEligibles = new QLabel, *vAttribuer = new QLabel, *sAttribuer = new QLabel;
    auto *vDispo = new QLabel, *sDispo = new QLabel;
    auto *tuiles = new QHBoxLayout;
    tuiles->setSpacing(14);
    tuiles->addWidget(mcTuile("Boutiques au-dessus du seuil", vEligibles, sEligibles), 1);
    tuiles->addWidget(mcTuile("Avoirs à attribuer", vAttribuer, sAttribuer), 1);
    tuiles->addWidget(mcTuile("Avoirs pas encore utilisés", vDispo, sDispo), 1);
    pile->addLayout(tuiles);

    // ---------- Boutiques ----------
    auto *carteBoutiques = mcCarte("Achats de l'année par boutique");
    auto *table = mcTable({"Boutique", "Achats de l'année", "Vers le seuil", "Avoir calculé", "État", "Avoir disponible"});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    const int largeurs[] = {0, 160, 170, 140, 170, 150};
    for (int c = 1; c < 6; ++c) {
        table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
        table->setColumnWidth(c, largeurs[c]);
    }
    mcCorps(carteBoutiques)->addWidget(table);
    pile->addWidget(carteBoutiques);
    pile->addStretch();

    auto rafraichir = [=]() {
        const QList<LigneRistourne> lignes = Client::ristournes(annee->value(), seuil->value(), taux->value());
        pastille->setText(QString::number(annee->value()));
        table->setRowCount(lignes.size());
        int eligibles = 0, aAttribuer = 0;
        double total = 0, dispo = 0;
        for (int r = 0; r < lignes.size(); ++r) {
            const LigneRistourne &l = lignes[r];
            dispo += l.avoirActuel;
            if (l.eligible) ++eligibles;
            if (l.eligible && !l.dejaAttribuee) {
                ++aAttribuer;
                total += l.avoirCalcule;
            }
            table->setItem(r, 0, mcItem(l.nom, true, "#0F6F74"));
            table->setItem(r, 1, mcItem(mcDt(l.achats)));
            const int pct = seuil->value() > 0 ? qRound(100.0 * l.achats / seuil->value()) : 0;
            table->setCellWidget(r, 2, mcCellule(mcBarre(pct, l.eligible ? "#3F7A58" : "#13878A"), 10));
            table->setItem(r, 3, mcItem(l.eligible ? mcDt(l.avoirCalcule) : QString("—"), l.eligible, "#13878A"));
            QLabel *etat = l.dejaAttribuee ? mcBadge("Déjà attribuée", "#E2EEE4", "#13878A")
                                           : (l.eligible ? mcBadge("À attribuer", "#FBEADB", "#E2712B")
                                                         : mcBadge(QString("Manque %1").arg(mcDt(seuil->value() - l.achats)),
                                                                   "#FAF6EF", "#8C918A"));
            table->setCellWidget(r, 4, mcCellule(etat));
            table->setItem(r, 5, mcItem(l.avoirActuel > 0 ? mcDt(l.avoirActuel) : QString("—")));
        }
        mcAjusterTable(table, 3);
        vEligibles->setText(QString::number(eligibles));
        sEligibles->setText(QString("sur %1 boutique(s)").arg(lignes.size()));
        vAttribuer->setText(mcDt(total));
        sAttribuer->setText(QString("%1 boutique(s) à récompenser").arg(aAttribuer));
        vDispo->setText(mcDt(dispo));
        sDispo->setText("à déduire de leurs prochaines commandes");
        totalBas->setText(mcDt(total));
        btnAttribuer->setEnabled(aAttribuer > 0);
    };

    connect(annee, &QSpinBox::valueChanged, dlg, [=](int) { rafraichir(); });
    connect(seuil, &QDoubleSpinBox::valueChanged, dlg, [=](double) { rafraichir(); });
    connect(taux, &QDoubleSpinBox::valueChanged, dlg, [=](double) { rafraichir(); });
    connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::reject);
    connect(btnAttribuer, &QPushButton::clicked, dlg, [=] {
        if (Fenetre::question(dlg, "Ristourne annuelle",
                                  QString("Attribuer les avoirs de l'année %1 (%2 du montant d'achats au-dessus de %3) ?\n"
                                          "Total : %4")
                                      .arg(annee->value()).arg(QString::number(taux->value()) + " %",
                                                               mcDt(seuil->value()), totalBas->text()))
            != QMessageBox::Yes)
            return;
        mcReglages().setValue("ristourne/seuil", seuil->value());
        mcReglages().setValue("ristourne/taux", taux->value());
        double total = 0;
        const int n = Client::attribuerRistournes(annee->value(), seuil->value(), taux->value(), &total);
        Fenetre::information(dlg, "Ristourne annuelle",
                                 QString("%1 boutique(s) ont reçu un avoir (%2 au total).\n"
                                         "Accordez-le en remise sur leur prochain devis.").arg(n).arg(mcDt(total)));
        rafraichir();
    });

    rafraichir();
    mcFusion(fenetre.findChild<QFrame *>("pageForm"));
    mcOuvrir(fenetre, ui->pageClients);
}

//  E-MAIL À UNE BOUTIQUE (onglet « À suivre » et fiche)
//  Le message est déjà écrit selon la raison ; il part seulement après « Envoyer ».
void MainWindow::ecrireAuClient(const ActionClient &action)
{
    const SuiviClient suivi = m_suivisCli.value(action.idClient);
    QDialog fenetre(this);
    QDialog *const dlg = &fenetre;
    const bool parServeur = MailLivraison::configure();
    auto *infoBas = new QLabel(suivi.client.getNom());
    auto *btnAnnuler = mcBouton("Annuler", "annulerBas");
    auto *btnEnvoyer = mcBouton(parServeur ? "Envoyer l'e-mail" : "Envoyer par ma messagerie", "enregistrerBas");
    QVBoxLayout *pile = mcPage(fenetre, mcTaille(this, 760, 680), "Écrire à la boutique", action.pourquoi, "Boutique", infoBas,
                               {btnAnnuler, btnEnvoyer});
    if (QLabel *p = mcPastille(fenetre)) p->setText(Identifiant::formater("CLI", action.idClient));

    QFrame *carte = new QFrame;
    carte->setObjectName("carte");
    carte->setStyleSheet("QPlainTextEdit{background:white;border:1px solid #EAE2D5;border-radius:12px;padding:8px 10px;color:#16363A;"
                         "font-size:13px;selection-background-color:#E4EFEA;selection-color:#13878A;}"
                         "QPlainTextEdit:focus{border:1px solid #13878A;}");
    auto *v = new QVBoxLayout(carte);
    v->setContentsMargins(20, 16, 20, 18);
    v->setSpacing(8);
    auto *mail = new QLineEdit(suivi.client.getEmail().trimmed());
    mail->setPlaceholderText("adresse@boutique.tn");
    auto *sujet = new QLineEdit(Suivi::sujetMail(action));
    auto *texte = new QPlainTextEdit(Suivi::texteMail(action, suivi));
    texte->setMinimumHeight(240);
    v->addWidget(mcTexte("À", "libelle"));
    v->addWidget(mail);
    v->addWidget(mcTexte("Objet", "libelle"));
    v->addWidget(sujet);
    v->addWidget(mcTexte("Message", "libelle"));
    v->addWidget(texte, 1);
    if (action.ecritLe.isValid())
        v->addWidget(mcTexte(QString("Dernier contact pour cette raison : le %1").arg(action.ecritLe.toString("dd/MM/yyyy"))));
    pile->addWidget(carte, 1);

    connect(btnAnnuler, &QPushButton::clicked, dlg, &QDialog::reject);
    connect(btnEnvoyer, &QPushButton::clicked, dlg, [=] {
        if (!DevisUi::emailValide(mail->text().trimmed())) {
            Fenetre::warning(dlg, "E-mail", "Cette adresse e-mail n'est pas correcte.");
            mail->setFocus();
            return;
        }
        if (texte->toPlainText().trimmed().isEmpty()) {
            Fenetre::warning(dlg, "E-mail", "Le message est vide.");
            texte->setFocus();
            return;
        }
        dlg->accept();
    });
    if (mail->text().isEmpty()) mail->setFocus();
    if (dlg->exec() != QDialog::Accepted) return;

    const QString a = mail->text().trimmed(), objet = sujet->text().trimmed(), message = texte->toPlainText().trimmed();
    const QString id = action.idClient;
    const auto raison = action.raison;
    const auto note = [this, id, raison] {
        Suivi::noterRelance(id, raison);
        rafraichirClients();
    };
    if (!parServeur) {                         // pas d'envoi configuré dans l'application : la messagerie du PC
        QUrl lien;
        lien.setScheme("mailto");
        lien.setPath(a);
        QUrlQuery q;
        q.addQueryItem("subject", QString::fromLatin1(QUrl::toPercentEncoding(objet)));
        q.addQueryItem("body", QString::fromLatin1(QUrl::toPercentEncoding(message)));
        lien.setQuery(q);
        if (!QDesktopServices::openUrl(lien)) {
            Fenetre::warning(this, "E-mail", "Aucune messagerie n'est installée sur cet ordinateur.");
            return;
        }
        if (Fenetre::choisir(this, "E-mail", "Avez-vous envoyé l'e-mail depuis votre messagerie ?", {"Pas encore", "Oui, envoyé"},
                             Fenetre::Question, 1) == 1)
            note();
        return;
    }
    const QString corps = "<p>" + message.toHtmlEscaped().replace("\n\n", "</p><p>").replace("\n", "<br>") + "</p>";
    MailLivraison::envoyerMessage(this, a, objet, DevisUi::gabaritMail("ic_facture", objet.section(" : ", -1), corps), QString(), QString(),
                                  DevisUi::iconesMail(), [this, a, note](bool ok, const QString &erreur) {
        if (!ok) {
            Fenetre::warning(this, "E-mail non envoyé", erreur);
            return;
        }
        note();
        Fenetre::information(this, "E-mail envoyé", QString("Le message est parti à %1.").arg(a));
    });
}

//  MODULE CLIENT - la page Clients (même organisation que commande.cpp)
//    1. initialisation de la page (tableau, filtres, onglets)
//    2. plein écran : positions des éléments
//    3. READ : la liste des boutiques, recherche / filtre / tri
//    4. formulaire (ajout / modification) : formClient dans mainwindow.ui
//    5. DELETE, impression
//    6. statistiques
//  La page a le même gabarit que les autres modules : 4 cartes, onglets et filtres, tableau, colonne de
//  droite (anneau + liste courte). Les autres fichiers de la page :
//    - client/suiviclientinterface.cpp   onglet « À suivre », colonne de droite, e-mails de relance
//    - client/metiersclientinterface.cpp onglet « Vente en gros » : grille tarifaire, contrat de saison,
//                                        pré-commande, dépôt-vente et ristourne annuelle
//    - client/ficheclient.cpp            la fiche d'une boutique, en page entière
//    - client/clientgraphique.cpp        badges, jauge, anneau, fil des commandes
//  La couche métier (requêtes Oracle) : client/client.cpp et client/suiviclient.cpp.
//  La page est dessinée dans mainwindow.ui (pageClients) : aucun autre fichier .ui.
//  Dans mainwindow.cpp il n'y a que les appels : initialiserModuleClients(),
//  actualiserClients() dans la navigation et placerElementsClients() au redimensionnement.

using namespace ClientUi;

namespace {

// Une carte du haut se clique : elle montre dans la liste les boutiques qu'elle compte
class ClicCarte : public QObject
{
public:
    ClicCarte(QWidget *carte, std::function<void()> action) : QObject(carte), m_action(std::move(action))
    {
        carte->setCursor(Qt::PointingHandCursor);
        carte->installEventFilter(this);
    }
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::MouseButtonRelease) m_action();
        return QObject::eventFilter(o, e);
    }
private:
    std::function<void()> m_action;
};

// colonnes de la liste
enum ColonneCli { ColNumero, ColBoutique, ColContact, ColVille, ColStatut, ColProchaine, ColAPayer, ColActions, NbColonnes };
}

// 1. INITIALISATION (appelée une seule fois dans le constructeur de MainWindow)
void MainWindow::initialiserModuleClients()
{
    ui->formClient->hide();                    // la liste est affichée au départ

    // Formulaire : coordonnées d'une BOUTIQUE (vente en gros) + facturation.
    // Champs ajoutés ici (avant le « polish » plus bas, pour qu'ils prennent le style champCli).
    ui->carteInfosCliSection->setText("Coordonnées de la boutique");
    ui->carteStatutCliSection->setText("Facturation et crédit");
    ui->labelNomCli->setText("Nom de la boutique");
    ui->lineNomCli->setPlaceholderText("Ex. Lina Boutique");
    ui->labelEmailCli->setText("E-mail");
    auto champCli = [](QWidget *parent, const QString &texte) {
        auto *l = new QLabel(texte, parent);
        l->setProperty("class", "champCli");
        return l;
    };
    m_labelResponsableCli = champCli(ui->carteInfosCli, "Responsable");
    m_lineResponsableCli = new QLineEdit(ui->carteInfosCli);
    m_lineResponsableCli->setPlaceholderText("Personne de contact");
    m_labelMfCli = champCli(ui->carteStatutCli, "Matricule fiscal");
    m_lineMfCli = new QLineEdit(ui->carteStatutCli);
    m_lineMfCli->setPlaceholderText("Ex. 1234567/A/B/M/000");
    m_lineMfCli->setToolTip("Obligatoire sur la facture d'une boutique (client professionnel).");
    m_labelDelaiCli = champCli(ui->carteStatutCli, "Délai de paiement");
    m_comboDelaiCli = new QComboBox(ui->carteStatutCli);
    for (int jours : Client::DELAIS)
        m_comboDelaiCli->addItem(Client::texteDelai(jours), jours);
    m_comboDelaiCli->setToolTip("Nombre de jours accordés à la boutique pour payer une facture.");

    initialiserCarteClient();                  // carte « Adresse et localisation » du formulaire

    ui->subtitleCli->setText("Qui commande, qui doit payer, qui relancer : toutes vos boutiques.");
    ui->btnOrdreCli->hide();                   // le sens du tri est dans la liste « Tri : ... »
    ui->filterSearchCli->hide();               // la recherche est celle de la barre du haut
    ui->quickPanelCli->hide();                 // ses boutons sont en haut de la page

    // onglets de la page
    const QStringList noms = {"Clients", "À suivre", "Vente en gros"};
    for (int i = 0; i < 3; ++i) m_btnOngletCli[i] = new QPushButton(noms[i]);
    m_ongletsCli = Gabarit::barreOnglets({m_btnOngletCli[0], m_btnOngletCli[1], m_btnOngletCli[2]}, ui->zoneClients);
    for (int i = 0; i < 3; ++i)
        connect(m_btnOngletCli[i], &QPushButton::clicked, this, [this, i] { choisirOngletClients(i); });

    m_filtreVilleCli = new QComboBox(ui->zoneClients);
    m_filtreRaisonCli = new QComboBox(ui->zoneClients);
    m_filtreGrosCli = new QComboBox(ui->zoneClients);
    initialiserSuiviClients();                 // onglet « À suivre » + colonne de droite
    m_videCli = new QLabel(ui->clientsPanel);
    m_videCli->setAlignment(Qt::AlignCenter);
    m_videCli->setWordWrap(true);
    m_videCli->setStyleSheet("background:transparent;color:#4B6461;font-size:13px;");
    m_videCli->hide();

    // Les styles [class="stat"], [class="panel"]... dépendent d'une propriété dynamique
    // posée par setupUi() après le premier polish : on réapplique le style (comme la page Commandes).
    const auto widgets = ui->zoneClients->findChildren<QWidget *>();
    for (QWidget *w : widgets) {
        w->style()->unpolish(w);
        w->style()->polish(w);
    }

    for (QLabel *l : ui->zoneClients->findChildren<QLabel *>())   // icônes des titres : transparentes à la souris
        if (l->objectName().endsWith("Icon"))
            l->setAttribute(Qt::WA_TransparentForMouseEvents);
    for (QPushButton *b : {ui->btnNouveauCli, ui->quickNewCli, ui->quickExportCli})
        b->setCursor(Qt::PointingHandCursor);

    if (!Client::initialiserBase())
        qDebug() << "Module Client : base Oracle non connectée";

    // ---- cartes du haut : cliquer sur l'une d'elles montre ses boutiques dans la liste ----
    ui->statTotalCliIcon->setPixmap(Gabarit::iconeRonde("#E4EFEA", ":/icons/t_clients.png", "#13878A"));
    ui->statActifsCliIcon->setPixmap(Gabarit::iconeRonde("#E4EFEA", ":/icons/c_card.png", "#13878A"));
    ui->statNouveauxCliIcon->setPixmap(Gabarit::iconeRonde("#FBEADB", ":/icons/e_clock_teal.png", "#E2712B"));
    ui->statCreditCliIcon->setPixmap(Gabarit::iconeRonde("#F6E1DA", ":/icons/c_warning.png", "#B4432F"));
    ui->statActifsCliTitle->setText("À payer (DT)");
    ui->statNouveauxCliTitle->setText("À relancer");
    ui->statNouveauxCliTrend->setText("ne commandent plus comme d'habitude");
    ui->statNouveauxCliTitle->setStyleSheet("color:#B9561A;font-weight:bold;font-size:11px;");
    ui->statCreditCliTitle->setStyleSheet("color:#B4432F;font-weight:bold;font-size:11px;");
    ui->statCreditCliTrend->setText("70 % du plafond ou plus");
    ui->statTotalCli->setToolTip("Voir toutes les boutiques");
    ui->statActifsCli->setToolTip("Voir les boutiques qui ont quelque chose à payer");
    ui->statNouveauxCli->setToolTip("Voir les boutiques en retard sur leur rythme de commande");
    ui->statCreditCli->setToolTip("Voir les boutiques qui utilisent au moins 70 % de leur plafond de crédit");
    const QList<QPair<QWidget *, QString>> cartes = {{ui->statTotalCli, ""}, {ui->statActifsCli, "Payer"},
                                                     {ui->statNouveauxCli, "Relancer"}, {ui->statCreditCli, "Credit"}};
    for (const auto &c : cartes)
        new ClicCarte(c.first, [this, filtre = c.second] { filtrerListeClients(filtre); });

    // ---- liste des boutiques : mêmes colonnes et mêmes actions que les autres tableaux ----
    QTableWidget *t = ui->clientsTable;
    t->setColumnCount(NbColonnes);
    t->setHorizontalHeaderLabels({"N°", "Boutique", "Contact", "Ville", "Statut", "Prochaine commande", "À payer", "Actions"});
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(52);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->setFocusPolicy(Qt::NoFocus);
    t->setShowGrid(false);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->setMouseTracking(true);
    t->setStyleSheet("QHeaderView::section{font-size:11px;}");
    connect(t, &QTableWidget::cellEntered, this, [t](int, int colonne) {
        t->viewport()->setCursor(colonne <= ColBoutique ? Qt::PointingHandCursor : Qt::ArrowCursor);
    });
    connect(t, &QTableWidget::cellClicked, this, [this](int ligne, int colonne) {   // le numéro et le nom ouvrent la fiche
        QTableWidgetItem *it = ui->clientsTable->item(ligne, 0);
        if (it && colonne <= ColBoutique) voirClient(it->data(Qt::UserRole).toString());
    });
    QHeaderView *h = t->horizontalHeader();
    h->setSectionResizeMode(QHeaderView::Fixed);
    h->setHighlightSections(false);
    h->setSectionsClickable(false);
    h->setFixedHeight(36);
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    h->setStretchLastSection(false);

    // Filtres et tri (pastilles, comme les autres pages)
    const QList<QPair<QString, QString>> statuts = {
        {"Tous les clients", ""}, {"Actif", "Actif"}, {"Inactif", "Inactif"}, {"Nouveaux clients", "Nouveaux"},
        {"À payer", "Payer"}, {"À relancer", "Relancer"}, {"Crédit élevé", "Credit"}};
    for (const auto &s : statuts) ui->filterStatutCli->addItem(s.first, s.second);
    m_filtreVilleCli->addItem("Toutes les villes", "");
    const QList<QPair<QString, QString>> tris = {
        {"Tri : À suivre d'abord", "SUIVRE"}, {"Tri : Nom", "NOM"}, {"Tri : Ville", "VILLE"}, {"Tri : Montant à payer", "PAYER"},
        {"Tri : Achats sur 12 mois", "ACHATS"}, {"Tri : Dernière commande", "DERNIERE"},
        {"Tri : Prochaine commande", "PROCHAINE"}};
    for (const auto &tri : tris) ui->comboTriCli->addItem(tri.first, tri.second);

    // Boutons du haut
    m_btnStatsCli = new QPushButton("Statistiques", ui->zoneClients);
    connect(m_btnStatsCli, &QPushButton::clicked, this, &MainWindow::afficherStatistiquesClients);
    m_btnCarteCli = new QPushButton("Carte", ui->zoneClients);
    connect(m_btnCarteCli, &QPushButton::clicked, this, &MainWindow::ouvrirCarteClients);
    ui->formClient->raise();                   // le formulaire reste au-dessus de la page

    // Formulaire : crédit disponible mis à jour en direct
    connect(ui->spinPlafondCli, &QDoubleSpinBox::valueChanged, this, &MainWindow::majCreditFormClient);
    connect(ui->spinCreditCli, &QDoubleSpinBox::valueChanged, this, &MainWindow::majCreditFormClient);

    // Recherche / filtres / tri : seul l'onglet affiché se redessine. Rapidité : les boutiques et leurs commandes
    // sont déjà en mémoire (m_suivisCli) ; pendant la frappe on attend 250 ms de pause.
    auto *attenteRechercheCli = new QTimer(this);
    attenteRechercheCli->setSingleShot(true);
    attenteRechercheCli->setInterval(250);
    connect(attenteRechercheCli, &QTimer::timeout, this, &MainWindow::actualiserOngletClients);
    connect(ui->filterSearchCli, &QLineEdit::textChanged, attenteRechercheCli, qOverload<>(&QTimer::start));
    for (QComboBox *c : {ui->comboTriCli, ui->filterStatutCli, m_filtreVilleCli, m_filtreRaisonCli, m_filtreGrosCli})
        connect(c, &QComboBox::currentIndexChanged, this, &MainWindow::actualiserOngletClients);

    // La recherche du haut est commune : elle ne filtre les clients que sur la page Clients
    connect(ui->topSearch, &QLineEdit::textChanged, this, [this](const QString &texte) {
        if (!moduleActif(ui->pageClients)) return;
        if (!texte.isEmpty() && !fermerMetierClients()) return;
        fermerFicheClient();                   // chercher, c'est revenir à la liste
        ui->filterSearchCli->setText(texte);
    });
}

// Toutes les boutiques sur la carte : la couleur dit ce qu'elles doivent, un clic ouvre la fiche
void MainWindow::ouvrirCarteClients()
{
    static const QColor COULEURS[] = {QColor("#13878A"), QColor("#E2712B"), QColor("#B4432F")};
    adresseClient(QString(), nullptr, nullptr, nullptr);   // colonnes ADRESSE / LATITUDE / LONGITUDE prêtes
    QHash<QString, QPointF> positions;
    QSqlQuery q("SELECT ID, LATITUDE, LONGITUDE FROM CLIENTS WHERE LATITUDE IS NOT NULL AND LONGITUDE IS NOT NULL");
    while (q.next()) positions[q.value(0).toString()] = QPointF(q.value(1).toDouble(), q.value(2).toDouble());

    QVector<RepereCarte> reperes;
    QStringList sansPosition;
    for (auto it = m_suivisCli.cbegin(); it != m_suivisCli.cend(); ++it) {
        const SuiviClient &s = *it;
        const double du = s.du();
        RepereCarte r;
        r.id = it.key();
        r.nom = s.client.getNom();
        r.couleur = COULEURS[du <= 0 ? 0 : s.plafond > 0 && du > s.plafond ? 2 : 1];
        r.detail = du > 0 ? Langue::tr("À payer") + QString(" : %1 DT").arg(QLocale(QLocale::French).toString(du, 'f', 0)) : Langue::tr("Rien à payer");
        if (positions.contains(r.id)) { r.lat = positions[r.id].x(); r.lon = positions[r.id].y(); }
        else if (positionVille(s.client.getVille(), &r.lat, &r.lon)) r.approximatif = true;
        else { sansPosition << r.nom; continue; }
        reperes << r;
    }

    QDialog dlg(this);
    dlg.setWindowTitle("Carte des clients");
    dlg.setStyleSheet("QDialog{background:#FAF6EF;}QLabel{color:#4B6461;font-family:'DS Manrope';font-size:12px;background:transparent;}");
    dlg.resize(qMin(1100, width() - 80), qMin(700, height() - 80));
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(20, 16, 20, 16);
    v->setSpacing(10);
    auto *carte = new CarteGps;
    carte->setFondDoux(true);
    v->addWidget(carte, 1);
    auto *legende = new QLabel(QString("<span style='color:%1'>●</span> %4 &nbsp;&nbsp; <span style='color:%2'>●</span> %5 &nbsp;&nbsp; "
                                       "<span style='color:%3'>●</span> %6 &nbsp;&nbsp; ○ %7")
                                   .arg(COULEURS[0].name(), COULEURS[1].name(), COULEURS[2].name(), Langue::tr("Rien à payer"), Langue::tr("À payer"),
                                        Langue::tr("Plafond dépassé"), Langue::tr("Placée au centre de sa ville")));
    v->addWidget(legende);
    if (!sansPosition.isEmpty()) {
        auto *l = new QLabel(Langue::tr("Sans position sur la carte") + " : " + sansPosition.join(", "));
        l->setWordWrap(true);
        v->addWidget(l);
    }
    carte->setReperes(reperes);
    QString choisi;
    connect(carte, &CarteGps::repereClique, &dlg, [&](const QString &id) { choisi = id; dlg.accept(); });
    if (dlg.exec() == QDialog::Accepted && !choisi.isEmpty()) voirClient(choisi);
}

// Clients | À suivre | Vente en gros
void MainWindow::choisirOngletClients(int onglet)
{
    m_ongletCli = onglet;
    Gabarit::choisirOnglet(m_btnOngletCli[onglet]);
    ui->clientsTable->setVisible(onglet == OngletListeCli);
    m_tableSuiviCli->setVisible(onglet == OngletSuiviCli);
    m_tableGrosCli->setVisible(onglet == OngletGrosCli);
    for (QComboBox *c : {ui->filterStatutCli, m_filtreVilleCli, ui->comboTriCli}) c->setVisible(onglet == OngletListeCli);
    m_filtreRaisonCli->setVisible(onglet == OngletSuiviCli);
    m_filtreGrosCli->setVisible(onglet == OngletGrosCli);
    ui->clientsPanelTitle->setText(onglet == OngletListeCli   ? "Liste des clients"
                                   : onglet == OngletSuiviCli ? "Ce qu'il y a à faire, le plus urgent en premier"
                                                              : "Ce qui est convenu avec chaque boutique");
    actualiserOngletClients();
    actualiserColonneClients();
    placerElementsClients();
}

void MainWindow::filtrerListeClients(const QString &filtre)
{
    {
        const QSignalBlocker a(m_filtreVilleCli), b(ui->comboTriCli);
        if (filtre.isEmpty()) m_filtreVilleCli->setCurrentIndex(0);
        ui->comboTriCli->setCurrentIndex(qMax(0, ui->comboTriCli->findData(
            filtre == "Payer" || filtre == "Credit" ? "PAYER" : filtre == "Relancer" ? "PROCHAINE" : "SUIVRE")));
    }
    ui->filterStatutCli->setCurrentIndex(qMax(0, ui->filterStatutCli->findData(filtre)));
    if (filtre.isEmpty()) ui->topSearch->clear();
    choisirOngletClients(OngletListeCli);
}

// 2. PLEIN ÉCRAN : la page suit la taille de la fenêtre (même principe que placerElementsEquipements)
void MainWindow::placerElementsClients()
{
    // la fiche couvre toute la page, avec son propre défilement
    if (m_ficheCli) m_ficheCli->setGeometry(ui->pageClients->rect());

    // la page tient dans la fenêtre : seul le tableau défile (le formulaire, lui, a sa grande carte en bas)
    const QSize vue = ui->scrollClients->maximumViewportSize();
    const int hCarte = qBound(500, vue.height() - 40, 680);     // carte du formulaire : presque toute la hauteur visible
    const int H = qMax(ui->formClient->isHidden() ? 640 : 470 + hCarte + 12 + 86, vue.height());
    const int barre = H > vue.height() ? ui->scrollClients->verticalScrollBar()->sizeHint().width() : 0;
    const int W = qMax(1090, vue.width() - barre);
    ui->zoneClients->setFixedSize(W, H);
    ui->bgFondCli->setGeometry(0, 0, W, H);

    // ---- en-tête : boutons d'action en haut à droite (gabarit commun) ----
    if (!m_barreCli) {
        ui->quickExportCli->setText("Imprimer");   // même mot que Produits
        m_barreCli = Gabarit::barreActions(ui->btnNouveauCli->parentWidget(),
                                           {m_btnCarteCli, m_btnStatsCli, ui->quickExportCli}, ui->btnNouveauCli);
        for (QComboBox *c : {ui->filterStatutCli, m_filtreVilleCli, ui->comboTriCli, m_filtreRaisonCli, m_filtreGrosCli}) Gabarit::stylePilule(c);
        ui->formClient->raise();
    }
    ui->btnNouveauCli->setVisible(Droits::peut("client", Droits::Modifier));
    Gabarit::placerBarre(m_barreCli, W - 24);
    ui->formClient->raise();

    // ---- cartes, onglets et filtres : mêmes places que Commandes, Employés et Équipements ----
    const int largStat = (W - 48 - 3 * 14) / 4;
    QFrame *stats[] = {ui->statTotalCli, ui->statActifsCli, ui->statNouveauxCli, ui->statCreditCli};
    for (int i = 0; i < 4; ++i) {
        stats[i]->setGeometry(24 + i * (largStat + 14), 96, largStat, 86);
        for (QLabel *l : stats[i]->findChildren<QLabel *>())
            if (!l->objectName().endsWith("Icon")) l->resize(largStat - 88, l->height());
    }
    m_ongletsCli->adjustSize();
    m_ongletsCli->move(24, 198 - (Gabarit::HAUTEUR_ONGLETS - Gabarit::HAUTEUR_FILTRE) / 2);
    Gabarit::rangerFiltres({ui->filterStatutCli, m_filtreVilleCli, ui->comboTriCli, m_filtreRaisonCli, m_filtreGrosCli},
                           24 + m_ongletsCli->width() + 12, 198);

    // ---- le tableau et, à droite, la colonne de 290 px (comme Équipements, Stock et Commandes) ----
    const int y = 248, hT = H - y - 24, colD = 290;
    const int lT = W - 48 - 16 - colD;
    ui->clientsPanel->setGeometry(24, y, lT, hT);
    ui->clientsPanelTitle->resize(lT - 60, 22);
    ui->tableFooterCli->move(16, hT - 28);
    const QRect tableau(12, 46, lT - 24, hT - 80);
    ui->clientsTable->setGeometry(tableau);
    m_videCli->setGeometry(tableau.adjusted(40, 40, -40, 0));
    placerSuiviClients(tableau, QRect(W - 24 - colD, y, colD, hT));

    const bool large = tableau.width() > 1080;
    if (ui->clientsTable->isColumnHidden(ColContact) == large) {
        ui->clientsTable->setColumnHidden(ColContact, !large); // petite fenêtre : le téléphone passe sous le nom
        QTimer::singleShot(0, this, [this] { if (m_ongletCli == OngletListeCli) actualiserTableClients(); });
    }
    ui->clientsTable->setColumnHidden(ColVille, tableau.width() < 930);     // très petite fenêtre : les actions restent visibles
    ui->clientsTable->setColumnHidden(ColStatut, tableau.width() < 830);
    const int larg[NbColonnes] = {82, 0, 186, 104, 104, 156, 160, Gabarit::LARGEUR_ACTIONS + 8};
    int reste = tableau.width() - 14;                           // 14 : la barre de défilement
    for (int c = 0; c < NbColonnes; ++c)
        if (c != ColBoutique && !ui->clientsTable->isColumnHidden(c)) {
            ui->clientsTable->setColumnWidth(c, larg[c]);
            reste -= larg[c];
        }
    ui->clientsTable->setColumnWidth(ColBoutique, qMax(150, reste));

    // ---- formulaire (ajout / modification) : mêmes positions que « Nouvelle commande » ----
    ui->formClient->setGeometry(0, 0, W, H);
    ui->enteteFormCli->setGeometry(0, 0, W, 88);
    ui->labelNumeroCli->move(W - 170, 27);
    const int lC = W - 48;                     // largeur des cartes
    auto placerLigne = [lC](QFrame *carte, const QList<QPair<QWidget *, QWidget *>> &champs) {
        carte->resize(lC, carte->height());
        const int n = int(champs.size());
        const int colF = (lC - 44 - (n - 1) * 16) / n;   // champs répartis sur toute la largeur
        for (int i = 0; i < n; ++i) {
            const int x = 22 + i * (colF + 16);
            champs[i].first->setGeometry(x, 42, colF, 18);
            champs[i].second->setGeometry(x, 64, colF, 38);
        }
    };
    placerLigne(ui->carteInfosCli, {{ui->labelNomCli, ui->lineNomCli},
                                    {m_labelResponsableCli, m_lineResponsableCli},
                                    {ui->labelEmailCli, ui->lineEmailCli},
                                    {ui->labelTelCli, ui->lineTelCli},
                                    {ui->labelVilleCli, ui->lineVilleCli}});
    placerLigne(ui->carteStatutCli, {{m_labelMfCli, m_lineMfCli},
                                     {m_labelDelaiCli, m_comboDelaiCli},
                                     {ui->labelPlafondCli, ui->spinPlafondCli},
                                     {ui->labelCreditCli, ui->spinCreditCli},
                                     {ui->labelStatutCli, ui->comboStatutFormCli}});
    ui->carteResumeCli->resize(lC, ui->carteResumeCli->height());
    if (m_carteAdresseCli)                     // sous « Utilisation du crédit », jusqu'au pied du formulaire
        m_carteAdresseCli->setGeometry(24, 470, lC, H - 86 - 12 - 470);
    ui->barreCreditCli->setGeometry(22, 52, lC - 44, 10);
    ui->labelResumeCli->setGeometry(22, 72, lC - 44, 24);
    ui->piedFormCli->setGeometry(0, H - 86, W, 86);
    ui->btnAnnulerCli->move(W - 390, 20);
    ui->btnEnregistrerCli->move(W - 248, 20);
}

// 3. READ : relit Oracle et reconstruit tout l'affichage du module
void MainWindow::actualiserClients()
{
    QString erreur;
    m_suivisCli = Suivi::charger(&erreur);     // boutiques + commandes : trois requêtes pour toute la page
    m_erreurCli = erreur;
    m_totalClients = int(m_suivisCli.size());

    int actifs = 0, nouveaux = 0, relancer = 0, credit = 0;
    double du = 0, retard = 0;
    QStringList villes;
    const QDate mois = QDate::currentDate().addDays(-30);
    for (const SuiviClient &s : std::as_const(m_suivisCli)) {
        if (s.actif()) ++actifs;
        if (s.depuis >= mois) ++nouveaux;
        if (s.aRelancer()) ++relancer;
        if (s.creditEleve()) ++credit;
        du += s.du();
        retard += s.enRetard();
        const QString ville = villePropre(s.client.getVille());
        if (!ville.isEmpty() && !villes.contains(ville, Qt::CaseInsensitive)) villes << ville;
    }
    ui->statTotalCliValue->setText(QString::number(m_totalClients));
    ui->statTotalCliTrend->setText(nouveaux > 0 ? QString("%1 actifs · %2 nouveaux ce mois").arg(actifs).arg(nouveaux)
                                                : QString("%1 actifs").arg(actifs));
    ui->statActifsCliValue->setText(montantRond(du));
    ui->statActifsCliTrend->setText(retard > 0.5 ? QString("dont %1 DT en retard").arg(montantRond(retard)) : QString("aucun retard"));
    ui->statNouveauxCliValue->setText(QString::number(relancer));
    ui->statCreditCliValue->setText(QString::number(credit));

    // villes du filtre (le choix est gardé)
    std::sort(villes.begin(), villes.end(), [](const QString &a, const QString &b) { return QString::localeAwareCompare(a, b) < 0; });
    {
        const QSignalBlocker silence(m_filtreVilleCli);
        const QString choix = m_filtreVilleCli->currentData().toString();
        while (m_filtreVilleCli->count() > 1) m_filtreVilleCli->removeItem(1);
        for (const QString &v : villes) m_filtreVilleCli->addItem(v, v);
        m_filtreVilleCli->setCurrentIndex(qMax(0, m_filtreVilleCli->findData(choix)));
    }

    const int aFaire = int(Suivi::actions(m_suivisCli).size()), alertes = alertesVenteEnGros();
    m_btnOngletCli[OngletSuiviCli]->setText(aFaire > 0 ? QString("À suivre (%1)").arg(aFaire) : QString("À suivre"));
    m_btnOngletCli[OngletGrosCli]->setText(alertes > 0 ? QString("Vente en gros (%1)").arg(alertes) : QString("Vente en gros"));
    choisirOngletClients(m_ongletCli);
}

void MainWindow::actualiserOngletClients()
{
    if (m_ongletCli == OngletSuiviCli) actualiserSuiviClients();
    else if (m_ongletCli == OngletGrosCli) actualiserVenteEnGrosClients();
    else actualiserTableClients();
}

// Recherche par les premières lettres (même règle que Client::afficher) : nom, responsable, e-mail, téléphone, ville
bool MainWindow::chercheClient(const SuiviClient &s) const
{
    const QString r = ui->filterSearchCli->text().trimmed();
    if (r.isEmpty()) return true;
    const Client &c = s.client;
    for (const QString &x : {c.getNom(), c.getResponsable(), c.getEmail(), c.getTel(), telephone(c.getTel()), c.getVille()})
        if (x.startsWith(r, Qt::CaseInsensitive)) return true;
    return false;
}

QStringList MainWindow::idsClientsAffiches()
{
    // recherche et statut : requête SQL de la couche métier ; le reste vient des commandes déjà lues
    const QString filtre = ui->filterStatutCli->currentData().toString();
    const bool calcule = filtre == "Payer" || filtre == "Relancer";
    std::unique_ptr<QSqlQueryModel> m(Client::afficher(ui->filterSearchCli->text().trimmed(), calcule ? QString() : filtre, "NOM", true));
    while (m->canFetchMore()) m->fetchMore();
    const QString ville = m_filtreVilleCli->currentData().toString();
    QStringList ids;
    for (int r = 0; r < m->rowCount(); ++r) {
        const QString id = m->data(m->index(r, 0)).toString();
        const auto s = m_suivisCli.constFind(id);
        if (s == m_suivisCli.cend()) continue;
        if (filtre == "Payer" && s->du() <= 0.0005) continue;
        if (filtre == "Relancer" && !s->aRelancer()) continue;
        if (!ville.isEmpty() && villePropre(s->client.getVille()).compare(ville, Qt::CaseInsensitive) != 0) continue;
        ids << id;
    }
    const QString tri = ui->comboTriCli->currentData().toString();
    QHash<QString, int> rangSuivi;             // place dans l'onglet « À suivre » (les autres : à la fin, par nom)
    if (tri == "SUIVRE")
        for (const ActionClient &a : Suivi::actions(m_suivisCli)) rangSuivi.insert(a.idClient, int(rangSuivi.size()));
    std::stable_sort(ids.begin(), ids.end(), [&](const QString &x, const QString &y) {
        const SuiviClient &a = m_suivisCli[x], &b = m_suivisCli[y];
        if (tri == "SUIVRE" && rangSuivi.value(x, 9999) != rangSuivi.value(y, 9999)) return rangSuivi.value(x, 9999) < rangSuivi.value(y, 9999);
        if (tri == "PAYER") return a.du() > b.du();
        if (tri == "ACHATS") return a.achats() > b.achats();
        if (tri == "DERNIERE") return a.derniere().toJulianDay() > b.derniere().toJulianDay();
        if (tri == "PROCHAINE") {              // les plus en retard d'abord ; sans rythme connu : à la fin
            const auto rang = [](const SuiviClient &s) { return s.actif() && s.rythme > 0 ? s.joursAttendue() : s.aRelancer() ? 5000 : 9999; };
            return rang(a) < rang(b);
        }
        const QString ka = tri == "VILLE" ? a.client.getVille() : a.client.getNom();
        const QString kb = tri == "VILLE" ? b.client.getVille() : b.client.getNom();
        return QString::localeAwareCompare(ka, kb) < 0;
    });
    return ids;
}

// Liste des boutiques (recherche, filtre, tri)
void MainWindow::actualiserTableClients()
{
    const QStringList ids = idsClientsAffiches();
    QTableWidget *t = ui->clientsTable;
    t->setUpdatesEnabled(false);               // un seul dessin à la fin, pas un par cellule
    t->setRowCount(0);
    t->setRowCount(int(ids.size()));
    const bool peutModifier = Droits::peut("client", Droits::Modifier), peutSupprimer = Droits::peut("client", Droits::Supprimer),
               peutCommander = Droits::peut("commande", Droits::Modifier);
    const bool contactVisible = !t->isColumnHidden(ColContact);        // petit écran : le téléphone passe sous le nom
    for (int r = 0; r < ids.size(); ++r) {
        const QString id = ids[r];
        const SuiviClient &s = m_suivisCli[id];
        const Client &c = s.client;
        for (int k = 0; k < NbColonnes; ++k) t->setItem(r, k, new QTableWidgetItem);

        // N° : même style que CMD-013, EQP-004
        t->item(r, ColNumero)->setData(Qt::UserRole, id);
        t->setCellWidget(r, ColNumero, cellule(Identifiant::formater("CLI", id), QString(), "#13878A", true));

        // boutique : initiales, nom, responsable
        auto *b = new QWidget;
        b->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *h = new QHBoxLayout(b);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(10);
        h->addWidget(rond(c.getNom(), 34, s.actif()));
        h->addWidget(cellule(c.getNom(), contactVisible ? c.getResponsable() : telephone(c.getTel()), "#0F6F74", true), 1);
        t->setCellWidget(r, ColBoutique, b);

        const QString tel = telephone(c.getTel()), mail = c.getEmail().trimmed();
        t->setCellWidget(r, ColContact, cellule(tel.isEmpty() ? QString("—") : tel, mail));
        const QString ville = villePropre(c.getVille());
        t->setCellWidget(r, ColVille, cellule(ville.isEmpty() ? QString("—") : ville));
        auto *statut = new QWidget;
        statut->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *hs = new QHBoxLayout(statut);
        hs->setContentsMargins(0, 0, 12, 0);
        hs->addWidget(badge(s.actif() ? "Actif" : "Inactif"));
        t->setCellWidget(r, ColStatut, statut);

        // prochaine commande, d'après le rythme de la boutique
        const QString derniere = s.commandes.isEmpty() ? QString() : QString("Dernière le %1").arg(s.derniere().toString("dd/MM/yyyy"));
        QWidget *prochaine;
        if (const QString x = attendue(s); !x.isEmpty()) prochaine = cellule(x, derniere, couleurAttendue(s), true);
        else if (s.commandes.isEmpty()) prochaine = cellule("Aucune commande", QString(), "#4B6461");
        else prochaine = cellule(s.aRelancer() ? QString("À relancer") : s.actif() ? QString("Moins de 3 commandes") : QString("—"),
                                 derniere, s.aRelancer() ? "#B4432F" : "#4B6461", s.aRelancer());
        t->setCellWidget(r, ColProchaine, prochaine);

        // à payer : montant sur plafond + jauge (sans plafond : la boutique paie à la livraison)
        const int pct = s.pourcentCredit();
        const bool aLaLivraison = s.plafond <= 0;
        auto *w = new QWidget;
        w->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *v = new QVBoxLayout(w);
        v->setContentsMargins(0, 0, 14, 0);
        v->setSpacing(5);
        v->addStretch();
        auto *texte = new TexteCoupe(s.du() <= 0.0005 ? QString("Rien à payer")
                                     : aLaLivraison   ? montantRond(s.du()) + " DT"
                                                      : QString("%1 / %2 DT").arg(montantRond(s.du()), montantRond(s.plafond)));
        texte->setStyleSheet(QString("background:transparent;font-size:12px;color:%1;%2")
                                 .arg(s.du() <= 0.0005 ? "#4B6461" : pct > 100 ? "#B4432F" : "#16363A",
                                      s.du() > 0.0005 ? "font-weight:bold;" : ""));
        v->addWidget(aligner(texte));
        if (s.du() > 0.0005 && !aLaLivraison) v->addWidget(jauge(pct, 6));
        v->addStretch();
        t->setCellWidget(r, ColAPayer, w);

        // Actions : Voir, Modifier, Nouvelle commande, Supprimer (mêmes boutons que tous les tableaux)
        QHBoxLayout *lay = nullptr;
        QWidget *actions = Gabarit::celluleActions(&lay);
        const auto action = [&](const char *icone, const QString &aide, auto faire) {
            auto *a = Gabarit::boutonAction(icone, aide);
            connect(a, &QToolButton::clicked, this, [faire, id] { faire(id); });
            lay->addWidget(a);
        };
        action(":/icons/c_eye.png", "Voir la fiche", [this](const QString &i) { voirClient(i); });
        if (peutModifier) action(":/icons/c_edit.png", "Modifier", [this](const QString &i) { ouvrirFormulaireClient(i); });
        if (peutCommander)
            action(":/icons/bag_teal.png", "Nouvelle commande pour ce client", [this](const QString &i) { commanderPourClient(i); });
        if (peutSupprimer) action(":/icons/c_trash.png", "Supprimer", [this](const QString &i) { supprimerClient(i); });
        lay->addStretch();
        t->setCellWidget(r, ColActions, actions);
    }
    t->setUpdatesEnabled(true);
    m_videCli->setText(!m_erreurCli.isEmpty() ? Langue::tr("La liste n'a pas pu être lue dans la base :") + "\n" + m_erreurCli
                       : m_totalClients == 0 ? "Aucune boutique pour l'instant.\nAjoutez la première avec « Nouveau client »."
                                           : "Aucune boutique ne correspond.\nChangez les filtres ou la recherche.");
    m_videCli->setVisible(ids.isEmpty());
    ui->tableFooterCli->setText(QString("Affichage de %1 sur %2 client(s)").arg(ids.size()).arg(m_totalClients));
    ui->tableFooterCli->show();
}

// 4. FORMULAIRE (mainwindow.ui : formClient) : ajout et modification
void MainWindow::on_btnNouveauCli_clicked()
{
    ouvrirFormulaireClient();
}

void MainWindow::ouvrirFormulaireClient(const QString &id)
{
    Client c(Client::prochainId(), "", "", "", "", "Actif", "", 0, 0, 0);
    m_modificationCli = !id.isEmpty();
    if (m_modificationCli && !Client::lire(id, c)) {
        Fenetre::warning(this, "Client introuvable", QString("Le client %1 n'existe plus dans la base.").arg(id));
        actualiserClients();
        return;
    }

    ui->labelTitreFormCli->setText(m_modificationCli ? "Modifier le client" : "Nouveau client");
    ui->labelSousTitreFormCli->setText(m_modificationCli
                                           ? "Mettez à jour les informations de " + c.getNom() + "."
                                           : QString("Renseignez les informations du client puis enregistrez."));
    ui->btnEnregistrerCli->setText(m_modificationCli ? "Enregistrer les modifications" : "Enregistrer le client");
    ui->formClient->setProperty("idCli", c.getId());
    ui->labelNumeroCli->setText(Identifiant::formater("CLI", c.getId()));
    ui->lineNomCli->setText(c.getNom());
    ui->lineEmailCli->setText(c.getEmail());
    ui->lineTelCli->setText(c.getTel());
    ui->lineVilleCli->setText(c.getVille());
    ui->comboStatutFormCli->setCurrentText(c.getStatut());
    m_lineResponsableCli->setText(c.getResponsable());
    m_comboDelaiCli->setCurrentIndex(qMax(0, m_comboDelaiCli->findData(c.getDelaiPaiement())));
    ui->formClient->setProperty("attenteCli", m_modificationCli ? Commande::creditClient(c.getId()).attente : 0.0);
    ui->spinPlafondCli->setValue(c.getPlafond());
    ui->spinCreditCli->setValue(c.getCredit());
    chargerAdresseClientForm(m_modificationCli ? c.getId() : QString());
    majCreditFormClient();

    m_retourFicheCli = m_modificationCli && m_clientFiche == id ? id : QString();
    fermerFicheClient();
    ui->formClient->show();
    placerElementsClients();                   // le formulaire a besoin de plus de hauteur que la liste
    ui->scrollClients->verticalScrollBar()->setValue(0);
    ui->formClient->raise();
    QTimer::singleShot(0, ui->formClient, [this] { EntreePage::jouer(ui->formClient); });   // v46 : la page monte en apparaissant
    ui->lineNomCli->setFocus();
}

void MainWindow::fermerFormulaireClient()
{
    fermerMetierClients();
    fermerFicheClient();
    ui->formClient->hide();
    ui->scrollClients->verticalScrollBar()->setValue(0);   // la liste reprend depuis le haut
    placerElementsClients();
}

void MainWindow::on_btnAnnulerCli_clicked()
{
    fermerFormulaireClient();
    if (!m_retourFicheCli.isEmpty()) voirClient(m_retourFicheCli);
}

// « Crédit disponible » en bas à gauche (comme « Total de la commande ») + barre d'utilisation
void MainWindow::majCreditFormClient()
{
    const double plafond = ui->spinPlafondCli->value();
    // + les commandes « En attente » de cette boutique : elles comptent aussi dans le plafond
    const double attente = ui->formClient->property("attenteCli").toDouble();
    const double credit = ui->spinCreditCli->value() + attente;
    const double dispo = plafond - credit;
    const int pct = plafond > 0 ? qRound(100.0 * credit / plafond) : (credit > 0 ? 100 : 0);
    const QString couleur = dispo < 0 ? "#B4432F" : (pct >= 70 ? "#E2712B" : "#3F7A58");

    ui->labelDispoCli->setText(montant3(dispo));
    ui->labelDispoCli->setStyleSheet(dispo < 0 ? "color:#B4432F;" : QString());
    ui->barreCreditCli->setValue(qBound(0, pct, 100));
    ui->barreCreditCli->setStyleSheet(QString("QProgressBar::chunk{background:%1;border-radius:5px;}").arg(couleur));
    ui->labelResumeCli->setText(dispo < 0
        ? QString("%1 % du plafond utilisé : plafond dépassé, les commandes à crédit seront bloquées.").arg(pct)
        : QString("%1 % du plafond utilisé · %2 encore disponibles.").arg(pct).arg(montant3(dispo)));
    if (plafond <= 0) {                            // pas de crédit accordé : pas de « plafond dépassé »
        ui->labelResumeCli->setText("Pas de crédit accordé");
        ui->labelDispoCli->setText(montant3(0));
        ui->labelDispoCli->setStyleSheet(QString());
        ui->barreCreditCli->setValue(0);
    }
}

// Contrôle de saisie puis CREATE / UPDATE
void MainWindow::on_btnEnregistrerCli_clicked()
{
    const QString nom = ui->lineNomCli->text().trimmed();
    const QString email = ui->lineEmailCli->text().trimmed();
    const QString tel = ui->lineTelCli->text().trimmed();
    static const QRegularExpression mail("^[\\w.+-]+@[\\w-]+\\.[\\w.]+$");
    static const QRegularExpression chiffres("^\\+?[0-9 ]{8,}$");

    QString erreur;
    QWidget *champ = nullptr;
    if (nom.isEmpty()) { erreur = "Le nom est obligatoire."; champ = ui->lineNomCli; }
    else if (!mail.match(email).hasMatch()) { erreur = "L'adresse e-mail n'est pas valide."; champ = ui->lineEmailCli; }
    else if (!chiffres.match(tel).hasMatch()) { erreur = "Le téléphone doit contenir au moins 8 chiffres."; champ = ui->lineTelCli; }
    if (erreur.isEmpty()) {                    // e-mail unique (contrainte UQ_CLIENTS_EMAIL) : dire à qui il est déjà
        QSqlQuery q;
        q.prepare("SELECT ID, NOM FROM CLIENTS WHERE LOWER(EMAIL) = LOWER(:e) AND ID <> :id");
        q.bindValue(":e", email);
        q.bindValue(":id", ui->formClient->property("idCli").toString());
        if (q.exec() && q.next()) {
            erreur = QString("L'adresse e-mail %1 est déjà celle du client %2 (%3).\n"
                             "Chaque client doit avoir sa propre adresse e-mail.")
                         .arg(email, q.value(1).toString(), q.value(0).toString());
            champ = ui->lineEmailCli;
        }
    }
    if (!erreur.isEmpty()) {
        Fenetre::warning(this, "Saisie", erreur);
        champ->setFocus();
        return;
    }
    // même numéro que chez un autre client : souvent une boutique ajoutée deux fois, on demande avant d'enregistrer
    QSqlQuery meme;
    meme.prepare("SELECT ID, NOM FROM CLIENTS WHERE SUBSTR(REGEXP_REPLACE(TEL, '[^0-9]', ''), -8) = :t AND ID <> :id");
    meme.bindValue(":t", QString(tel).remove(QRegularExpression("[^0-9]")).right(8));
    meme.bindValue(":id", ui->formClient->property("idCli").toString());
    if (meme.exec() && meme.next()
        && Fenetre::question(this, "Téléphone déjà utilisé",
                             QString("Le numéro %1 est déjà celui du client %2 (%3).\nEnregistrer quand même ?")
                                 .arg(ClientUi::telephone(tel), meme.value(1).toString(), meme.value(0).toString())) != QMessageBox::Yes) {
        ui->lineTelCli->setFocus();
        return;
    }
    if (!verifierVilleClient()) return;        // la ville écrite et l'épingle de la carte doivent aller ensemble

    Client c(ui->formClient->property("idCli").toString(), nom, email, tel, ui->lineVilleCli->text().trimmed(),
             ui->comboStatutFormCli->currentText(), m_lineResponsableCli->text().trimmed(),
             m_comboDelaiCli->currentData().toInt(),
             ui->spinPlafondCli->value(), ui->spinCreditCli->value());
    const bool ok = m_modificationCli ? c.modifier() : c.ajouter();
    if (!ok) {
        Fenetre::critical(this, "Erreur", m_modificationCli ? "Modification échouée (email déjà utilisé ?)."
                                                                : "Ajout échoué (email déjà utilisé ?).");
        return;
    }
    enregistrerAdresseClientForm(c.getId());   // adresse + position sur la carte
    fermerFormulaireClient();
    actualiserClients();
    if (!m_retourFicheCli.isEmpty()) voirClient(m_retourFicheCli);
}

// Ouvre « Nouvelle commande » (module Commande) avec ce client déjà choisi
void MainWindow::commanderPourClient(const QString &id, int idProduit)
{
    Client c;
    if (Client::lire(id, c) && c.getStatut() == "Inactif"
        && Fenetre::question(this, "Client inactif",
                                 c.getNom() + " est inactif. Passer quand même une commande ?") != QMessageBox::Yes)
        return;
    afficherModule(m_pageCommandes, ui->btnCommandes);
    afficherCommandes();
    ouvrirFormulaireCommande();
    const int idx = ui->comboClientCmd->findData(id);
    ui->comboClientCmd->setProperty("depuisFiche", true);
    if (idx >= 0)
        ui->comboClientCmd->setCurrentIndex(idx);   // l'adresse se remplit avec la ville du client
    ui->comboClientCmd->setProperty("depuisFiche", false);
    if (idProduit > 0 && !m_modificationCmd) { // article choisi dans la fiche : il remplace la première ligne vide
        for (const LigneProduitCmd &l : std::as_const(m_lignesCmd)) delete l.cadre;
        m_lignesCmd.clear();
        ajouterLigneProduitCommande(idProduit);
        recalculerTotalCommande();
    }
    QTimer::singleShot(0, this, [this] {
        placerElementsCommandes();             // première visite de Commandes : ses boutons viennent d'être créés
        ui->formCommande->raise();             // le formulaire reste devant
    });
}

// 5. DELETE (l'impression est dans client/impressionclient.cpp)
void MainWindow::supprimerClient(const QString &id)
{
    if (!Droits::exiger(this, "client", Droits::Supprimer)) return;
    Client c;
    const QString nom = Client::lire(id, c) ? c.getNom() : id;
    if (!Confirmation::supprimer(this, "le client", nom)) return;
    QString erreur;
    if (!Client::supprimer(id, &erreur))
        Fenetre::warning(this, "Suppression impossible", erreur);
    else
        fermerFicheClient();
    actualiserClients();
}

void MainWindow::on_quickNewCli_clicked()
{
    ouvrirFormulaireClient();
}

// 6. STATISTIQUES
// Bouton « Statistiques » : fenêtre « Statistiques des clients » (Qt Charts), même présentation que
// « Statistiques des commandes » : anneau avec étiquettes « Nom : n (x %) », légende en bas, bouton Fermer.
// Quatre onglets : ventes par mois, meilleures boutiques, par ville et par statut.
void MainWindow::afficherStatistiquesClients()
{
    auto anneau = [](const QMap<QString, int> &donnees, const QString &titre, int &total) -> QChart * {
        total = 0;
        for (int n : donnees) total += n;
        if (total == 0) return nullptr;

        // le plus grand d'abord
        QList<QPair<QString, int>> parts;
        for (auto it = donnees.cbegin(); it != donnees.cend(); ++it)
            if (it.value() > 0) parts.append({it.key().isEmpty() ? QString("Non renseignée") : it.key(), it.value()});
        std::sort(parts.begin(), parts.end(), [](const auto &a, const auto &b) { return a.second > b.second; });

        static const QStringList palette = {"#13878A", "#E2712B", "#5AA29B", "#F4C29F", "#0F6F74", "#DCD2C1", "#B9561A", "#C4ECE2"};
        auto *serie = new QPieSeries;
        serie->setHoleSize(0.38);
        for (int i = 0; i < parts.size(); ++i) {
            const QString &nom = parts[i].first;
            const int n = parts[i].second;
            QPieSlice *part = serie->append(QString("%1 : %2 (%3 %)").arg(nom).arg(n).arg(qRound(100.0 * n / total)), n);
            QColor c(palette[i % palette.size()]);
            if (nom == "Actif") c = QColor("#13878A");
            else if (nom == "Inactif") c = QColor("#E2712B");
            part->setColor(c);
            part->setBorderColor(Qt::white);
            part->setLabelVisible(true);
            part->setLabelColor(QColor("#0F6F74"));
        }
        auto *chart = new QChart;
        chart->addSeries(serie);
        chart->setTitle(titre.arg(total));
        QFont f = chart->titleFont();
        f.setPointSize(11);
        f.setBold(true);
        chart->setTitleFont(f);
        chart->setTitleBrush(QColor("#0F6F74"));
        chart->legend()->hide();                 // chaque part porte déjà son nom
        chart->setAnimationOptions(QChart::SeriesAnimations);
        return chart;
    };

    int totalStatut = 0, totalVille = 0;
    QChart *chartStatut = anneau(Client::statistiques("STATUT"), "Nombre de clients par statut (total : %1)", totalStatut);
    QChart *chartVille = anneau(Client::statistiques("VILLE"), "Nombre de clients par ville (total : %1)", totalVille);
    if (!chartStatut && !chartVille) {
        Fenetre::information(this, "Statistiques", "Aucun client enregistré.");
        return;
    }

    // barres : ventes des 12 derniers mois (debout) et meilleures boutiques (couchées)
    const auto barres = [](const QStringList &noms, const QList<double> &valeurs, const QString &titre, bool debout) -> QChart * {
        if (std::all_of(valeurs.cbegin(), valeurs.cend(), [](double v) { return v <= 0; })) return nullptr;
        auto *barre = new QBarSet("DT");
        for (double v : valeurs) *barre << v;
        barre->setColor(QColor("#13878A"));
        barre->setBorderColor(QColor("#13878A"));
        QAbstractBarSeries *serie = debout ? static_cast<QAbstractBarSeries *>(new QBarSeries) : new QHorizontalBarSeries;
        serie->append(barre);
        serie->setBarWidth(0.62);
        connect(serie, &QAbstractBarSeries::hovered, serie, [barre, noms](bool dessus, int i, QBarSet *) {
            if (dessus) QToolTip::showText(QCursor::pos(), QString("<b>%1</b><br>%2 DT").arg(Langue::tr(noms.value(i)).toHtmlEscaped(), montantRond(barre->at(i))));
            else QToolTip::hideText();
        });
        auto *chart = new QChart;
        chart->addSeries(serie);
        chart->setTitle(titre);
        QFont f = chart->titleFont();
        f.setPointSize(11);
        f.setBold(true);
        chart->setTitleFont(f);
        chart->setTitleBrush(QColor("#0F6F74"));
        chart->legend()->hide();
        chart->setAnimationOptions(QChart::SeriesAnimations);
        auto *categories = new QBarCategoryAxis;
        for (const QString &n : noms) categories->append(Langue::tr(n));
        auto *montants = new QValueAxis;
        montants->setRange(0, *std::max_element(valeurs.cbegin(), valeurs.cend()));
        montants->applyNiceNumbers();
        montants->setLabelFormat("%.0f");
        for (QAbstractAxis *axe : {static_cast<QAbstractAxis *>(categories), static_cast<QAbstractAxis *>(montants)}) {
            axe->setLabelsColor(QColor("#4B6461"));
            axe->setLinePenColor(QColor("#DCD2C1"));
            axe->setGridLineColor(QColor("#EAE2D5"));
        }
        categories->setGridLineVisible(false);
        chart->addAxis(categories, debout ? Qt::AlignBottom : Qt::AlignLeft);
        chart->addAxis(montants, debout ? Qt::AlignLeft : Qt::AlignBottom);
        serie->attachAxis(categories);
        serie->attachAxis(montants);
        return chart;
    };
    QStringList nomsMois, nomsTop;
    QList<double> ventes, top;
    const QDate premier = QDate(QDate::currentDate().year(), QDate::currentDate().month(), 1).addMonths(-11);
    for (int i = 0; i < 12; ++i) {
        nomsMois << nomMois(premier.addMonths(i).month());
        ventes << 0;
    }
    QList<const SuiviClient *> parAchats;
    for (const SuiviClient &s : std::as_const(m_suivisCli)) {
        if (s.achats() > 0) parAchats << &s;
        for (const CommandeSuivie &c : s.commandes) {
            const int i = (c.date.year() - premier.year()) * 12 + c.date.month() - premier.month();
            if (i >= 0 && i < 12) ventes[i] += c.ht;
        }
    }
    std::sort(parAchats.begin(), parAchats.end(), [](const SuiviClient *a, const SuiviClient *b) { return a->achats() > b->achats(); });
    for (int i = qMin<int>(8, int(parAchats.size())) - 1; i >= 0; --i) {      // la première en haut
        nomsTop << parAchats[i]->client.getNom();
        top << parAchats[i]->achats();
    }

    QDialog fenetre(this);
    fenetre.setWindowTitle("Statistiques des clients");
    fenetre.resize(780, 600);
    fenetre.setStyleSheet("QDialog{background:#FAF6EF;}"
                          + Fenetre::styleOnglets()   // v48 : mêmes onglets partout
                          + "QTabWidget::pane{border:1px solid #EAE2D5;border-radius:8px;background:white;top:6px;}"
                          "QPushButton{background:#13878A;color:white;border:none;border-radius:7px;"
                          "padding:9px 22px;font-weight:bold;}QPushButton:hover{background:#0F6F74;}");
    auto *lay = new QVBoxLayout(&fenetre);
    auto *onglets = new QTabWidget;
    auto ajouterOnglet = [&](QChart *chart, const QString &nom) {
        if (!chart) return;
        auto *vue = new QChartView(chart);
        vue->setRenderHint(QPainter::Antialiasing);
        vue->setFrameShape(QFrame::NoFrame);
        vue->setBackgroundBrush(Qt::white);
        vue->setMinimumSize(480, 420);
        onglets->addTab(vue, nom);
    };
    ajouterOnglet(barres(nomsMois, ventes, "Commandes de toutes les boutiques, par mois (DT HT)", true), "Ventes par mois");
    ajouterOnglet(barres(nomsTop, top, "Achats des 12 derniers mois (DT HT)", false), "Meilleures boutiques");
    ajouterOnglet(chartVille, "Par ville");
    ajouterOnglet(chartStatut, "Par statut");
    lay->addWidget(onglets);

    auto *fermer = new QPushButton("Fermer");
    fermer->setCursor(Qt::PointingHandCursor);
    connect(fermer, &QPushButton::clicked, &fenetre, &QDialog::accept);
    auto *bas = new QHBoxLayout;
    bas->addStretch();
    bas->addWidget(fermer);
    lay->addLayout(bas);
    fenetre.exec();
}

//  MODULE CLIENT - LA FICHE D'UNE BOUTIQUE, en page entière (même présentation que la fiche fournisseur)
//  De haut en bas : ce qu'il y a à faire, les coordonnées / l'argent / les achats, le fil des commandes,
//  ses articles préférés et ceux à lui proposer, ses commandes, ses conditions de vente en gros.
//  Les calculs sont dans client/suiviclient.cpp.

using namespace ClientUi;

namespace {
const QString STYLE_FICHE =
    "QFrame#ficheClient{background:#FAF6EF;font-family:'DS Manrope';color:#16363A;font-size:13px;}"
    "QFrame#ficheClient QLabel{background:transparent;border:none;}"
    "QFrame#enteteFicheCli{background:#0F6F74;border:none;}"
    "QLabel#titreFicheCli{color:white;font-family:'DS Playfair';font-size:27px;font-weight:bold;}"
    "QLabel#sousTitreFicheCli{color:rgba(255,255,255,0.88);font-size:13px;}"
    "QFrame#carteFicheCli{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:16px;}"
    "QLabel#sectionFicheCli{color:#13878A;font-size:15px;font-weight:bold;}"
    "QLabel#cleFicheCli{color:#4B6461;font-size:12px;font-weight:600;}"
    "QLabel#valeurFicheCli{color:#16363A;font-size:13px;font-weight:600;}"
    "QLabel#grandFicheCli{color:#13878A;font-family:'DS Playfair';font-size:24px;font-weight:bold;}"
    "QLabel#aideFicheCli{color:#4B6461;font-size:12px;}"
    "QFrame#separateurFicheCli{background:#EAE2D5;border:none;}";

QLabel *texteFicheclient(const QString &t, const char *style, bool retour = false)
{
    auto *l = new QLabel(t);
    l->setObjectName(style);
    l->setWordWrap(retour);
    return l;
}

QFrame *carte(const QString &titre, QVBoxLayout **v, QWidget *aDroite = nullptr)
{
    auto *f = new QFrame;
    f->setObjectName("carteFicheCli");
    *v = new QVBoxLayout(f);
    (*v)->setContentsMargins(20, 16, 20, 18);
    (*v)->setSpacing(10);
    auto *h = new QHBoxLayout;
    h->addWidget(texteFicheclient(titre, "sectionFicheCli"));
    h->addStretch();
    if (aDroite) h->addWidget(aDroite);
    (*v)->addLayout(h);
    return f;
}

// valeur : texte simple, ou lien (mailto:, tel:, https:) cliquable
void ligne(QGridLayout *g, const QString &cle, const QString &valeur, const QString &lien = QString(), const QString &couleur = QString())
{
    const int r = g->rowCount();
    g->addWidget(texteFicheclient(cle, "cleFicheCli"), r, 0, Qt::AlignTop);
    auto *v = texteFicheclient(valeur.isEmpty() ? QString("—") : valeur, "valeurFicheCli", true);
    if (!lien.isEmpty() && !valeur.isEmpty()) {
        v->setText(QString("<a href=\"%1\" style=\"color:#13878A;text-decoration:none;\">%2</a>").arg(lien.toHtmlEscaped(), valeur.toHtmlEscaped()));
        v->setOpenExternalLinks(true);
    } else {
        v->setTextInteractionFlags(Qt::TextSelectableByMouse);
        if (!couleur.isEmpty()) v->setStyleSheet(QString("color:%1;").arg(couleur));
    }
    g->addWidget(aligner(v), r, 1);
    g->setColumnStretch(1, 1);
}

QGridLayout *grille(QVBoxLayout *v)
{
    auto *g = new QGridLayout;
    g->setHorizontalSpacing(14);
    g->setVerticalSpacing(9);
    v->addLayout(g);
    return g;
}

// bouton du bandeau (principal = blanc)
QPushButton *boutonEntete(const QString &t, bool principal = false)
{
    auto *b = new QPushButton(t);
    b->setCursor(Qt::PointingHandCursor);
    b->setFixedHeight(40);
    b->setStyleSheet("QPushButton{background:#FFFDF8;color:#13878A;border:1px solid #EAE2D5;border-radius:10px;font-weight:bold;"
                     "font-size:13px;padding:0 18px;}QPushButton:hover{background:#F3EDE3;border-color:#DCD2C1;}"
                     "QPushButton:pressed{background:#EAE2D5;}");
    if (!principal)                            // les autres : un simple contour, l'action principale ressort
        b->setStyleSheet("QPushButton{background:transparent;color:white;border:1px solid rgba(255,255,255,0.55);border-radius:10px;"
                         "font-weight:bold;font-size:13px;padding:0 18px;}QPushButton:hover{background:rgba(255,255,255,0.14);"
                         "border-color:white;}QPushButton:pressed{background:rgba(255,255,255,0.24);}");
    return b;
}

// Un article : photo sur le fond commun, nom, deux lignes de texte
class VignetteArticle : public QWidget
{
public:
    VignetteArticle(const ArticleClient &a, const QString &bas, const QString &bas2) : m_article(ProduitInterface::articleDetoure(a.image))
    {
        auto *v = new QVBoxLayout(this);
        v->setContentsMargins(0, PHOTO + 8, 0, 0);
        v->setSpacing(1);
        auto *nom = new TexteCoupe(a.nom);
        nom->setStyleSheet("color:#0F6F74;font-size:12px;font-weight:bold;");
        v->addWidget(aligner(nom));
        for (const QString &t : {bas, bas2}) {
            auto *l = new TexteCoupe(t);
            l->setStyleSheet("color:#4B6461;font-size:11px;");
            v->addWidget(aligner(l));
        }
        v->addStretch();
        setMinimumWidth(96);
    }
    std::function<void()> clic;                // à lui proposer : commander cet article
    void cliquable(std::function<void()> f, const QString &aide)
    {
        clic = std::move(f);
        setCursor(Qt::PointingHandCursor);
        setToolTip(aide);
        setAttribute(Qt::WA_Hover);
    }
protected:
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (clic && e->button() == Qt::LeftButton && rect().contains(e->position().toPoint())) clic();
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const QRectF r(0, 0, width(), PHOTO);
        p.setPen(Qt::NoPen);
        p.setBrush(ProduitInterface::FOND_PHOTO);
        p.drawRoundedRect(r, 12, 12);
        ProduitInterface::dessinerArticle(p, r, m_article);
        if (clic && underMouse()) {
            p.setPen(QPen(QColor("#13878A"), 1.5));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 12, 12);
        }
    }
private:
    static constexpr int PHOTO = 116;
    QImage m_article;
};
} // namespace

void MainWindow::fermerFicheClient()
{
    if (!m_ficheCli) return;
    m_ficheCli->hide();
    m_ficheCli->deleteLater();                 // un de ses boutons peut être en train d'appeler
    m_ficheCli = nullptr;
    m_clientFiche.clear();
}

void MainWindow::voirClient(const QString &id)
{
    if (!fermerMetierClients()) return;        // ouverte depuis une notification, un métier encore à l'écran
    if (!m_suivisCli.contains(id)) m_suivisCli = Suivi::charger();       // ouverte depuis une notification
    if (!m_suivisCli.contains(id)) {
        Fenetre::warning(this, "Client introuvable", QString("Le client %1 n'existe plus dans la base.").arg(Identifiant::formater("CLI", id)));
        actualiserClients();
        return;
    }
    const SuiviClient s = m_suivisCli[id];
    const Client &c = s.client;
    const bool peutModifier = Droits::peut("client", Droits::Modifier), peutCommander = Droits::peut("commande", Droits::Modifier);

    // même boutique : la fiche se met à jour sans perdre l'endroit où l'on était
    const bool memeFiche = m_ficheCli && m_clientFiche == id;
    int defilement = 0;
    if (memeFiche)
        if (auto *z = m_ficheCli->findChild<QScrollArea *>()) defilement = z->verticalScrollBar()->value();
    fermerFicheClient();
    m_clientFiche = id;
    m_ficheCli = new QFrame(ui->pageClients);
    m_ficheCli->setObjectName("ficheClient");
    m_ficheCli->setStyleSheet(STYLE_FICHE);
    auto *racine = new QVBoxLayout(m_ficheCli);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(0);
    // après une fenêtre (commande, encaissement, métier) : on relit la base, la page et la fiche se mettent à jour
    const auto rafraichir = [this] { rafraichirClients(); };

    // ---- bandeau ----
    auto *entete = new QFrame;
    entete->setObjectName("enteteFicheCli");
    entete->setFixedHeight(88);
    auto *he = new QHBoxLayout(entete);
    he->setContentsMargins(36, 14, 32, 14);
    he->setSpacing(10);
    auto *titres = new QVBoxLayout;
    titres->setSpacing(4);
    auto *titre = new TexteCoupe(c.getNom());
    titre->setObjectName("titreFicheCli");
    QStringList sous{Identifiant::formater("CLI", id)};
    if (!c.getVille().isEmpty()) sous << villePropre(c.getVille());
    sous << Langue::tr(c.getStatut()) << Langue::tr("Niveau " + s.fidelite.niveau);
    titres->addWidget(aligner(titre));
    titres->addWidget(aligner(texteFicheclient(sous.join("  ·  "), "sousTitreFicheCli")));
    he->addLayout(titres, 1);
    auto *retour = boutonEntete("Retour à la liste");
    connect(retour, &QPushButton::clicked, this, [this] { fermerFicheClient(); });
    he->addWidget(retour);
    {
        auto *b = boutonEntete("Historique");
        b->setToolTip("Toutes ses commandes en détail et le journal de ce qui s'est passé");
        connect(b, &QPushButton::clicked, this, [this, id] { voirHistoriqueClient(id); });
        he->addWidget(b);
    }
    {
        auto *b = boutonEntete("Imprimer");
        b->setToolTip("Imprimer la fiche de ce client");
        connect(b, &QPushButton::clicked, this, [this, id] { imprimerClients({id}); });
        he->addWidget(b);
    }
    if (peutModifier) {
        auto *b = boutonEntete("Modifier");
        connect(b, &QPushButton::clicked, this, [this, id] { ouvrirFormulaireClient(id); });
        he->addWidget(b);
    }
    if (peutCommander) {
        auto *b = boutonEntete("Nouvelle commande", true);
        connect(b, &QPushButton::clicked, this, [this, id] { commanderPourClient(id); });
        he->addWidget(b);
    }
    racine->addWidget(entete);

    auto *zone = new QScrollArea;
    zone->setWidgetResizable(true);
    zone->setFrameShape(QFrame::NoFrame);
    zone->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    zone->setStyleSheet("QScrollArea{background:transparent;border:none;}");
    barreDefilement(zone);
    auto *contenu = new QWidget;
    contenu->setObjectName("contenuFicheCli");
    contenu->setStyleSheet("QWidget#contenuFicheCli{background:transparent;}");
    zone->setWidget(contenu);
    zone->viewport()->setAutoFillBackground(false);
    racine->addWidget(zone, 1);
    auto *page = new QVBoxLayout(contenu);
    page->setContentsMargins(36, 24, 36, 24);
    page->setSpacing(16);

    // ---- 1) ce qu'il y a à faire ----
    const QList<ActionClient> actions = s.actif() || s.du() > 0 ? s.actions() : QList<ActionClient>();
    if (!actions.isEmpty()) {
        QVBoxLayout *v;
        QFrame *f = carte("À faire", &v);
        auto *g = new QGridLayout;             // badges, phrases, montants et boutons alignés d'une ligne à l'autre
        g->setHorizontalSpacing(16);
        g->setVerticalSpacing(12);
        g->setColumnStretch(1, 1);
        for (const ActionClient &a : actions) {
            const int r = g->rowCount();
            g->addWidget(badge(a.titre), r, 0);
            g->addWidget(cellule(a.pourquoi, a.rappel.isValid()    ? QString("Rappeler le %1").arg(a.rappel.toString("dd/MM/yyyy"))
                                 : a.ecritLe.isValid() ? QString("Dernier e-mail le %1").arg(a.ecritLe.toString("dd/MM/yyyy")) : a.detail,
                                 QString(), true), r, 1);
            auto *m = texteFicheclient(a.montant > 0 ? montant3(a.montant) : QString(), "valeurFicheCli");
            m->setStyleSheet("color:#B4432F;font-size:14px;font-weight:bold;");
            g->addWidget(m, r, 2, Qt::AlignVCenter | Qt::AlignTrailing);
            auto *h = new QHBoxLayout;
            h->setSpacing(8);
            boutonsAction(h, a);
            h->addStretch();
            g->addLayout(h, r, 3);
        }
        v->addLayout(g);
        page->addWidget(f);
    }

    // ---- 2) coordonnées | argent | achats ----
    auto *trois = new QHBoxLayout;
    trois->setSpacing(16);
    {
        QVBoxLayout *v;
        trois->addWidget(carte("Coordonnées", &v), 5);
        QGridLayout *g = grille(v);
        ligne(g, "Responsable", c.getResponsable());
        QString chiffres = c.getTel();
        chiffres.remove(QRegularExpression("[^0-9+]"));
        ligne(g, "Téléphone", telephone(c.getTel()), "tel:" + chiffres);
        ligne(g, "E-mail", c.getEmail(), "mailto:" + c.getEmail());
        QString adresse;
        double lat = 0, lon = 0;
        const bool position = adresseClient(id, &adresse, &lat, &lon);
        Langue::nomPropre(adresse);
        Langue::nomPropre(c.getResponsable());
        ligne(g, "Adresse", adresse.isEmpty() ? villePropre(c.getVille()) : adresse, position ? CarteGps::lienCarte(lat, lon) : QString());
        ligne(g, "Matricule fiscal", matriculeFiscalClient(id));
        ligne(g, "Client depuis", s.depuis.isValid() ? s.depuis.toString("dd/MM/yyyy") : QString());
        if (position) {
            auto *itineraire = texteFicheclient(QString("<a href=\"%1\" style=\"color:#13878A;text-decoration:none;font-weight:bold;\">%2</a>")
                                         .arg(CarteGps::lienItineraire(lat, lon), Langue::tr("Itinéraire avec Google Maps")), "aideFicheCli");
            itineraire->setOpenExternalLinks(true);
            v->addWidget(itineraire);
        }
        v->addStretch();
    }
    {
        QVBoxLayout *v;
        trois->addWidget(carte("Crédit et paiement", &v), 4);
        auto *grand = texteFicheclient(montant3(s.du()), "grandFicheCli");
        const double retard = s.enRetard();
        if (retard > 0) grand->setStyleSheet("color:#B4432F;");
        v->addWidget(grand);
        v->addWidget(texteFicheclient(s.plafond > 0 ? QString("à payer TTC, sur un plafond de %1 DT").arg(montantRond(s.plafond))
                                         : QString("à payer TTC, sans crédit autorisé"), "aideFicheCli", true));
        if (s.plafond > 0) v->addWidget(jauge(s.pourcentCredit(), 8));
        QGridLayout *g = grille(v);
        if (s.plafond > 0) {
            const double libre = s.plafond - s.du();
            ligne(g, libre >= 0 ? "Encore disponible" : "Plafond dépassé de", montant3(qAbs(libre)), QString(), libre < 0 ? "#B4432F" : QString());
        }
        ligne(g, "En retard", retard > 0 ? montant3(retard) : QString("Rien"), QString(), retard > 0 ? "#B4432F" : "#3F7A58");
        if (s.horsCommande > 0) ligne(g, "Dépôt-vente et autres", montant3(s.horsCommande));
        ligne(g, "Délai de paiement", Client::texteDelai(c.getDelaiPaiement()));
        if (s.avoir > 0) ligne(g, "Avoir à utiliser", montant3(s.avoir), QString(), "#3F7A58");
        v->addStretch();
    }
    {
        QVBoxLayout *v;
        trois->addWidget(carte("Achats", &v), 4);
        const double total = s.achats();
        const int nb = s.nbCommandes();
        v->addWidget(texteFicheclient(montant3(total), "grandFicheCli"));
        v->addWidget(texteFicheclient(nb == 1 ? QString("HT sur 12 mois, en 1 commande") : QString("HT sur 12 mois, en %1 commandes").arg(nb), "aideFicheCli", true));
        QGridLayout *g = grille(v);
        ligne(g, "Commande moyenne", nb > 0 ? montant3(total / nb) : QString());
        ligne(g, "Rythme", s.rythme > 0 ? QString("tous les %1 jours").arg(s.rythme) : QString("moins de 3 commandes"));
        if (const QString x = attendue(s); !x.isEmpty()) ligne(g, "Prochaine commande", x, QString(), couleurAttendue(s));
        ligne(g, "Niveau", s.fidelite.remise() > 0 ? QString("%1, remise %2 %").arg(s.fidelite.niveau).arg(s.fidelite.remise())
                                                   : Langue::tr(s.fidelite.niveau));
        if (s.fidelite.niveau != "Or") ligne(g, "Prochain niveau", s.fidelite.prochainNiveau());
        v->addStretch();
    }
    page->addLayout(trois);

    // ---- 3) le fil des commandes ----
    {
        QVBoxLayout *v;
        // légende du fil
        auto *legende = new QWidget;
        auto *hl = new QHBoxLayout(legende);
        hl->setContentsMargins(0, 0, 0, 0);
        hl->setSpacing(18);
        for (const auto &l : {qMakePair("● Commande", "#13878A"), qMakePair("● Paiement en retard", "#B4432F"),
                              qMakePair("Contour seul : pas encore livrée", "#4B6461"), qMakePair("○ Prochaine attendue", "#B9561A")}) {
            auto *x = texteFicheclient(l.first, "aideFicheCli");
            x->setStyleSheet(QString("color:%1;font-size:11px;font-weight:bold;").arg(l.second));
            hl->addWidget(x);
        }
        QFrame *f = carte("Le fil des commandes", &v, legende);
        legende->setVisible(!s.commandes.isEmpty());
        if (s.commandes.isEmpty()) {
            v->addWidget(texteFicheclient("Pas encore de commande. La première apparaîtra ici.", "aideFicheCli"));
        } else {
            auto *fil = new FilCommandes(s);
            fil->clic = [this, rafraichir](const QString &cmd) {
                voirCommande(cmd);
                rafraichir();
            };
            v->addWidget(fil);
        }
        page->addWidget(f);
    }

    // ---- 4) ses articles | à lui proposer ----
    if (!s.commandes.isEmpty()) {
        auto *deux = new QHBoxLayout;
        deux->setSpacing(16);
        const auto articles = [&](const QString &nom, const QList<ArticleClient> &liste, const QString &vide, bool aProposer) {
            QVBoxLayout *v;
            QFrame *f = carte(nom, &v);
            if (liste.isEmpty()) v->addWidget(texteFicheclient(vide, "aideFicheCli", true));
            auto *h = new QHBoxLayout;
            h->setSpacing(12);
            for (const ArticleClient &a : liste) {
                auto *vignette = new VignetteArticle(a, aProposer ? QString("Acheté par %1 boutique(s)").arg(a.boutiques)
                                                              : QString("%1 paquet(s) achetés").arg(a.paquets),
                                                 a.stock > 0 ? QString("%1 en stock").arg(a.stock) : QString("Stock épuisé"));
                if (peutCommander && a.stock > 0)
                    vignette->cliquable([this, id, article = a.id] {
                        QTimer::singleShot(0, this, [this, id, article] { commanderPourClient(id, article); });
                    }, "Commander cet article pour cette boutique");
                h->addWidget(vignette, 1);
            }
            const int places = qBound(2, int(liste.size()), 4);        // la carte prend la place de ses articles
            for (int i = int(liste.size()); i < places && !liste.isEmpty(); ++i) h->addStretch(1);
            v->addLayout(h);
            v->addStretch();
            deux->addWidget(f, places);
        };
        articles("Ses articles préférés", Suivi::articlesPreferes(id), "Aucun article trouvé dans ses commandes.", false);
        articles("À lui proposer", Suivi::articlesAProposer(id), "Cette boutique achète déjà tout ce que les autres commandent.", true);
        page->addLayout(deux);
    }

    // ---- 5) ses commandes | ses conditions de vente en gros ----
    auto *bas = new QHBoxLayout;
    bas->setSpacing(16);
    {
        QVBoxLayout *v;
        QFrame *f = carte(QString("Commandes (%1)").arg(s.commandes.size()), &v);
        if (s.commandes.isEmpty()) {
            v->addWidget(texteFicheclient("Aucune commande pour ce client", "aideFicheCli"));
        } else {
            const QHash<QString, QString> articles = Suivi::articlesParCommande(id);
            auto *t = tableau({"N°", "Date", "Articles", "Total TTC (DT)", "Statut", "Paiement"}, f);
            t->verticalHeader()->setDefaultSectionSize(44);
            t->setRowCount(int(s.commandes.size()));
            for (int r = 0; r < s.commandes.size(); ++r) {
                const CommandeSuivie &cmd = s.commandes[s.commandes.size() - 1 - r];        // la plus récente en haut
                auto *it = new QTableWidgetItem;
                it->setData(Qt::UserRole, cmd.id);
                t->setItem(r, 0, it);
                t->setCellWidget(r, 0, cellule(cmd.id, QString(), "#13878A", true));
                t->setCellWidget(r, 1, cellule(cmd.date.toString("dd/MM/yyyy")));
                t->setCellWidget(r, 2, cellule(articles.value(cmd.id, "—")));
                t->setCellWidget(r, 3, cellule(QLocale(QLocale::French).toString(ttcDepuisHt(cmd.ht), 'f', 3), QString(), QString(), true));
                auto *b = new QWidget;
                b->setAttribute(Qt::WA_TransparentForMouseEvents);
                auto *hb = new QHBoxLayout(b);
                hb->setContentsMargins(0, 0, 6, 0);
                hb->addWidget(badge(cmd.statut));
                hb->addStretch();
                t->setCellWidget(r, 4, b);
                const int j = cmd.joursRetard();
                t->setCellWidget(r, 5, cellule(j > 0 ? QString("Retard %1 jours").arg(j) : cmd.paiement, QString(),
                                               j > 0 ? "#B4432F" : cmd.reste > 0 ? "#B9561A" : "#3F7A58", true));
            }
            const int visibles = qMin(8, t->rowCount());
            t->setFixedHeight(36 + visibles * 44 + 2);
            QHeaderView *h = t->horizontalHeader();
            const int larg[] = {90, 92, 0, 112, 118, 120};
            for (int k = 0; k < 6; ++k)
                if (k != 2) t->setColumnWidth(k, larg[k]);
            h->setSectionResizeMode(2, QHeaderView::Stretch);
            t->viewport()->setCursor(Qt::PointingHandCursor);
            t->setToolTip("Voir la commande");
            connect(t, &QTableWidget::cellClicked, this, [this, t, rafraichir](int r, int) {
                const QString cmd = t->item(r, 0)->data(Qt::UserRole).toString();
                QTimer::singleShot(0, this, [this, cmd, rafraichir] { voirCommande(cmd); rafraichir(); });
            });
            v->addWidget(t);
        }
        v->addStretch();
        bas->addWidget(f, 9);
    }
    {
        QVBoxLayout *v;
        QFrame *f = carte("Vente en gros", &v);
        const auto metier = [&](const QString &nom, const QString &etat, const QString &aide, std::function<void()> ouvrir) {
            auto *h = new QHBoxLayout;
            h->setSpacing(8);
            auto *txt = cellule(nom, etat, "#0F6F74", true);
            txt->layout()->setContentsMargins(0, 0, 0, 0);
            txt->setFixedHeight(40);
            h->addWidget(txt, 1);
            v->addLayout(h);
            if (!peutModifier) return;
            auto *b = boutonLigne("Ouvrir");
            b->setToolTip(aide);
            connect(b, &QPushButton::clicked, this, [ouvrir, rafraichir] { ouvrir(); rafraichir(); });
            h->addWidget(b);
        };
        const QStringList paliers = s.grille.split(';', Qt::SkipEmptyParts);
        metier("Grille tarifaire", paliers.isEmpty() ? QString("Grille par défaut")
                                                     : QString("dès %1 paquets : -%2 %").arg(paliers.first().section(':', 0, 0), paliers.first().section(':', 1, 1)),
               "Ouvrir la grille tarifaire", [this, id] { grilleTarifaireClients(id); });
        const ContratSaison contrat = Client::contrat(id);
        metier("Contrat de saison", contrat.existe() ? QString("%1 / %2 livrés").arg(contrat.totalLivres()).arg(contrat.totalPaquets())
                                                     : QString("Aucun contrat en cours"),
               "Ouvrir le contrat de saison", [this, id] { contratSaisonClients(id); });
        int reserves = 0;
        for (const ModelePrecommande &m : Client::precommandes())
            for (const Reservation &r : m.reservations)
                if (r.idClient == id) reserves += r.paquets;
        metier("Pré-commande", reserves > 0 ? QString("%1 paquet(s) réservés").arg(reserves) : QString("Aucune réservation"),
               "Ouvrir les pré-commandes", [this] { precommandesClients(); });
        int deposes = 0;
        for (const LigneDepot &l : Client::depots(id)) deposes += l.paquets;
        metier("Dépôt-vente", deposes > 0 ? QString("%1 paquet(s) chez elle").arg(deposes) : QString("Aucun paquet en dépôt"),
               "Ouvrir le dépôt-vente", [this, id] { depotVenteClients(id); });
        metier("Ristourne annuelle", s.avoir > 0 ? QString("Avoir de %1 DT").arg(montantCourt(s.avoir)) : QString("Pas d'avoir en attente"),
               "Ouvrir la ristourne annuelle", [this] { ristourneClients(); });
        v->addStretch();
        bas->addWidget(f, 4);
    }
    page->addLayout(bas);
    page->addStretch();

    auto *echap = new QShortcut(Qt::Key_Escape, m_ficheCli);
    echap->setContext(Qt::WidgetWithChildrenShortcut);
    connect(echap, &QShortcut::activated, this, [this] { fermerFicheClient(); });

    m_ficheCli->setGeometry(ui->pageClients->rect());
    m_ficheCli->show();
    m_ficheCli->raise();
    m_ficheCli->setFocusPolicy(Qt::StrongFocus);
    m_ficheCli->setFocus();
    if (defilement > 0)
        QTimer::singleShot(0, zone, [zone, defilement] { zone->verticalScrollBar()->setValue(defilement); });
    else if (!memeFiche)
        EntreePage::jouer(m_ficheCli);
}

//  MODULE CLIENT - SUIVI (partie graphique)
//    - onglet « À suivre » : une ligne par boutique, avec la raison la plus pressante (encaisser, plafond, relancer) ;
//    - colonne de droite de la page : un anneau et une liste courte, selon l'onglet ;
//    - e-mail à la boutique : écrit d'avance, relu et modifié avant l'envoi.
//  Les règles (rythme, échéances, textes) sont dans client/suiviclient.cpp.

using namespace ClientUi;

namespace {
enum ColonneSuivi { SuiviBoutique, SuiviRaison, SuiviPourquoi, SuiviMontant, SuiviEcrit, SuiviActions, NbSuivi };
const char *const COULEURS_PARTS[] = {"#13878A", "#E2712B", "#5AA29B", "#F4C29F"};
const char *const COULEUR_AUTRES = "#DCD2C1";
const char *const STYLE_MENU = "QMenu{background:#FFFDF8;border:1px solid #DCD2C1;padding:4px;}"
                               "QMenu::item{padding:7px 18px;border-radius:6px;color:#16363A;font-size:12px;}"
                               "QMenu::item:selected{background:#F3EDE3;color:#13878A;}"
                               "QMenu::item:disabled{color:#13878A;font-size:14px;font-weight:bold;}"
                               "QMenu::separator{height:1px;background:#EAE2D5;margin:4px 8px;}";
}

void MainWindow::initialiserSuiviClients()
{
    // onglet « À suivre » : dans le même panneau que la liste
    m_tableSuiviCli = tableau({"Boutique", "À faire", "Pourquoi", "Montant (DT)", "Dernier contact", "Actions"}, ui->clientsPanel);
    m_tableGrosCli = tableau({"Boutique", "Niveau", "Grille tarifaire", "Contrat de saison", "Pré-commandes", "Dépôt-vente", "Avoir"},
                             ui->clientsPanel);
    m_tableSuiviCli->hide();
    m_tableGrosCli->hide();
    connect(m_tableSuiviCli, &QTableWidget::cellClicked, this, [this](int ligne, int colonne) {
        QTableWidgetItem *it = m_tableSuiviCli->item(ligne, 0);
        if (it && colonne <= SuiviMontant) voirClient(it->data(Qt::UserRole).toString());
    });
    m_tableSuiviCli->setMouseTracking(true);
    connect(m_tableSuiviCli, &QTableWidget::cellEntered, this, [this](int, int colonne) {
        m_tableSuiviCli->viewport()->setCursor(colonne <= SuiviMontant ? Qt::PointingHandCursor : Qt::ArrowCursor);
    });
    // colonnes de l'onglet « Vente en gros » : chacune ouvre son métier pour la boutique
    m_tableGrosCli->setMouseTracking(true);
    m_tableGrosCli->setStyleSheet(m_tableGrosCli->styleSheet() + "QTableWidget::item:hover{background:#F3EDE3;}");
    m_tableGrosCli->viewport()->setCursor(Qt::PointingHandCursor);
    connect(m_tableGrosCli, &QTableWidget::cellClicked, this, [this](int ligne, int colonne) {
        QTableWidgetItem *it = m_tableGrosCli->item(ligne, 0);
        if (!it) return;
        const QString id = it->data(Qt::UserRole).toString();
        if (colonne == 0) { voirClient(id); return; }
        if (!Droits::exiger(this, "client", Droits::Modifier)) return;
        if (colonne <= 2) grilleTarifaireClients(id);
        else if (colonne == 3) contratSaisonClients(id);
        else if (colonne == 4) precommandesClients();
        else if (colonne == 5) depotVenteClients(id);
        else ristourneClients();
        actualiserClients();                   // crédit, dépôts, avoirs... ont pu changer
    });

    m_filtreRaisonCli->addItem("Tout ce qu'il y a à faire", -1);
    m_filtreRaisonCli->addItem("À encaisser", int(ActionClient::Encaisser));
    m_filtreRaisonCli->addItem("Plafond dépassé", int(ActionClient::Plafond));
    m_filtreRaisonCli->addItem("À relancer", int(ActionClient::Relancer));
    m_filtreGrosCli->addItem("Toutes les boutiques", 0);
    m_filtreGrosCli->addItem("Avec des conditions", 1);
    m_filtreGrosCli->addItem("À voir : contrat en retard, seuil", 2);

    // colonne de droite : un anneau, puis une liste courte
    const auto panneau = [this](QLabel **titre) {
        auto *f = new QFrame(ui->zoneClients);
        f->setProperty("class", "panel");
        *titre = new QLabel(f);
        (*titre)->setProperty("class", "panelTitle");
        return f;
    };
    m_panneauAnneauCli = panneau(&m_titreAnneauCli);
    auto *va = new QVBoxLayout(m_panneauAnneauCli);
    va->setContentsMargins(16, 12, 10, 10);
    va->setSpacing(4);
    va->addWidget(m_titreAnneauCli);
    m_anneauCli = new AnneauClients;
    va->addWidget(m_anneauCli, 1);
    m_anneauCli->clic = [this](const QString &id) { voirClient(id); };

    m_panneauDroiteCli = panneau(&m_titreDroiteCli);
    auto *vd = new QVBoxLayout(m_panneauDroiteCli);
    vd->setContentsMargins(8, 12, 8, 8);
    vd->setSpacing(4);
    m_titreDroiteCli->setContentsMargins(8, 0, 0, 0);
    vd->addWidget(m_titreDroiteCli);
    m_listeDroiteCli = new QVBoxLayout;
    m_listeDroiteCli->setSpacing(2);
    vd->addLayout(m_listeDroiteCli);
    vd->addStretch();
}

void MainWindow::placerSuiviClients(const QRect &panneau, const QRect &colonne)
{
    m_tableSuiviCli->setGeometry(panneau);
    m_tableGrosCli->setGeometry(panneau);
    const int l = panneau.width() - 14;        // 14 : la barre de défilement

    const int actions = 206;
    int larg[NbSuivi] = {0, 136, 0, 104, 124, actions};
    m_tableSuiviCli->setColumnHidden(SuiviRaison, l < 900);    // petite fenêtre : le bouton dit déjà ce qu'il faut faire
    m_tableSuiviCli->setColumnHidden(SuiviEcrit, l < 840);
    for (int c : {int(SuiviRaison), int(SuiviEcrit)})
        if (m_tableSuiviCli->isColumnHidden(c)) larg[c] = 0;
    const int reste = l - larg[SuiviRaison] - larg[SuiviMontant] - larg[SuiviEcrit] - actions;
    larg[SuiviBoutique] = qMax(150, reste * 44 / 100);
    larg[SuiviPourquoi] = qMax(170, reste - larg[SuiviBoutique]);
    for (int c = 0; c < NbSuivi; ++c)
        if (larg[c] > 0) m_tableSuiviCli->setColumnWidth(c, larg[c]);

    const int metier = qMin(150, (l - 190) / 6);
    for (int c = 1; c < 7; ++c) m_tableGrosCli->setColumnWidth(c, metier);
    m_tableGrosCli->setColumnWidth(0, l - 6 * metier);

    const bool avecAnneau = m_ongletCli != OngletGrosCli;
    const int hAnneau = avecAnneau ? 176 : 0;
    m_panneauAnneauCli->setVisible(avecAnneau);
    m_panneauAnneauCli->setGeometry(colonne.x(), colonne.y(), colonne.width(), hAnneau);
    const int y = avecAnneau ? hAnneau + 10 : 0;
    m_panneauDroiteCli->setGeometry(colonne.x(), colonne.y() + y, colonne.width(), colonne.height() - y);

    // la liste courte montre ce qui tient dans la carte, jamais une ligne coupée
    int place = m_panneauDroiteCli->height() - 46;
    for (int i = 0; i < m_listeDroiteCli->count(); ++i)
        if (QWidget *w = m_listeDroiteCli->itemAt(i)->widget()) {
            place -= qMax(w->minimumHeight(), w->sizeHint().height()) + 2;
            w->setVisible(place >= 0);
        }
}

// Après une fenêtre ouverte depuis la page ou la fiche : tout ce qui est affiché est relu
void MainWindow::rafraichirClients()
{
    actualiserClients();
    if (!m_clientFiche.isEmpty()) voirClient(m_clientFiche);
}

// « Encaisser » ou « Commander » selon la raison, puis écrire et noter un appel (tableau À suivre et fiche)
void MainWindow::boutonsAction(QHBoxLayout *lay, const ActionClient &a)
{
    const bool commandes = Droits::peut("commande", Droits::Modifier);
    if (commandes && !a.commandes.isEmpty()) {
        auto *encaisser = boutonLigne("Encaisser", !a.dejaFait());
        encaisser->setFixedWidth(102);
        encaisser->setToolTip("Noter le paiement reçu");
        connect(encaisser, &QPushButton::clicked, this, [this, a, encaisser] {
            QString id = a.commandes.first();
            if (a.commandes.size() > 1) {      // plusieurs commandes : laquelle est payée ?
                QMenu menu(encaisser);
                menu.setStyleSheet(STYLE_MENU);
                for (const CommandeSuivie &c : std::as_const(m_suivisCli[a.idClient].commandes))
                    if (a.commandes.contains(c.id)) menu.addAction(c.id + "  ·  " + montant3(c.reste))->setData(c.id);
                QAction *choix = menu.exec(encaisser->mapToGlobal(QPoint(0, encaisser->height() + 4)));
                if (!choix) return;
                id = choix->data().toString();
            }
            encaisserCommande(id);
            rafraichirClients();
        });
        lay->addWidget(encaisser);
    } else if (commandes && a.raison == ActionClient::Relancer) {
        auto *commander = boutonLigne("Commander", !a.dejaFait());
        commander->setFixedWidth(102);
        commander->setToolTip("Nouvelle commande pour ce client");
        connect(commander, &QPushButton::clicked, this, [this, id = a.idClient] { commanderPourClient(id); });
        lay->addWidget(commander);
    }
    if (!Droits::peut("client", Droits::Modifier)) return;

    auto *ecrire = Gabarit::boutonAction(QString(), "Écrire un e-mail : le message est prêt, vous le relisez avant l'envoi");
    ecrire->setIcon(DevisUi::iconeQt("mail", "#13878A"));
    connect(ecrire, &QToolButton::clicked, this, [this, a] { ecrireAuClient(a); });
    lay->addWidget(ecrire);

    // après un appel : la boutique remonte en haut de la liste le jour choisi
    auto *appel = Gabarit::boutonAction(QString(), "Noter un appel et choisir quand rappeler");
    appel->setIcon(DevisUi::iconeQt("telephone", "#13878A"));
    connect(appel, &QToolButton::clicked, this, [this, a, appel] {
        QMenu menu(appel);
        menu.setStyleSheet(STYLE_MENU);
        const QString tel = m_suivisCli[a.idClient].client.getTel().trimmed();
        QAction *numero = menu.addAction(tel.isEmpty() ? QString("Aucun numéro dans la fiche") : isoler(tel));
        numero->setEnabled(false);
        menu.addSeparator();
        const QList<QPair<QString, int>> delais = {{"Appelé, rappeler demain", 1}, {"Appelé, rappeler dans 3 jours", 3},
                                                   {"Appelé, rappeler dans 7 jours", 7}, {"Appelé, rappeler dans 15 jours", 15}};
        for (const auto &d : delais) menu.addAction(d.first)->setData(d.second);
        QAction *choix = menu.exec(appel->mapToGlobal(QPoint(0, appel->height() + 4)));
        if (!choix || choix == numero) return;
        Suivi::noterRelance(a.idClient, a.raison, QDate::currentDate().addDays(choix->data().toInt()));
        rafraichirClients();
    });
    lay->addWidget(appel);
}

// Onglet « À suivre »
void MainWindow::actualiserSuiviClients()
{
    QTableWidget *t = m_tableSuiviCli;
    const int raison = m_filtreRaisonCli->currentData().toInt();
    const QList<ActionClient> toutes = Suivi::actions(m_suivisCli);
    QList<ActionClient> lignes;
    for (const ActionClient &a : toutes)
        if ((raison < 0 || a.raison == raison || (raison == ActionClient::Plafond && a.plafondDepasse)) && chercheClient(m_suivisCli[a.idClient])) lignes << a;

    t->setUpdatesEnabled(false);
    t->setRowCount(0);
    t->setRowCount(int(lignes.size()));
    for (int r = 0; r < lignes.size(); ++r) {
        const ActionClient a = lignes[r];
        const SuiviClient &s = m_suivisCli[a.idClient];
        for (int c = 0; c < NbSuivi; ++c) t->setItem(r, c, new QTableWidgetItem);
        t->item(r, 0)->setData(Qt::UserRole, a.idClient);

        auto *b = new QWidget;
        b->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *h = new QHBoxLayout(b);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(10);
        h->addWidget(rond(s.client.getNom(), 34));
        const QString tel = s.client.getTel().trimmed();            // c'est la liste des appels : le numéro est sous le nom
        h->addWidget(cellule(s.client.getNom(), Identifiant::formater("CLI", a.idClient) + (tel.isEmpty() ? QString() : "  ·  " + tel),
                             "#0F6F74", true), 1);
        t->setCellWidget(r, SuiviBoutique, b);

        auto *cb = new QWidget;
        cb->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *hb = new QHBoxLayout(cb);
        hb->setContentsMargins(0, 0, 8, 0);
        hb->addWidget(badge(a.titre));
        hb->addStretch();
        t->setCellWidget(r, SuiviRaison, cb);

        t->setCellWidget(r, SuiviPourquoi, cellule(a.pourquoi, a.detail));
        t->setCellWidget(r, SuiviMontant, cellule(a.montant > 0 ? montantRond(a.montant) : QString("—"), QString(),
                                                  a.montant > 0 ? "#B4432F" : "#4B6461", a.montant > 0));
        t->setCellWidget(r, SuiviEcrit, cellule(a.ecritLe.isValid() ? a.ecritLe.toString("dd/MM/yyyy") : QString("Jamais"),
                                                a.rappel.isValid()    ? QString("Rappeler le %1").arg(a.rappel.toString("dd/MM"))
                                                : a.ecritLe.isValid() ? QString("E-mail envoyé") : QString(),
                                                a.dejaFait() ? "#3F7A58" : "#4B6461"));

        QHBoxLayout *lay = nullptr;
        QWidget *actions = Gabarit::celluleActions(&lay);
        boutonsAction(lay, a);
        lay->addStretch();
        t->setCellWidget(r, SuiviActions, actions);
    }
    t->setUpdatesEnabled(true);
    m_videCli->setText(toutes.isEmpty() ? "Rien à faire pour l'instant.\nTout est payé et chaque boutique commande à son rythme."
                                        : "Aucune boutique ne correspond.\nChangez les filtres ou la recherche.");
    m_videCli->setVisible(lignes.isEmpty());
    ui->tableFooterCli->setText(QString("Affichage de %1 sur %2 boutique(s) à suivre").arg(lignes.size()).arg(toutes.size()));
}

// Colonne de droite : l'anneau et la liste courte changent avec l'onglet
void MainWindow::actualiserColonneClients()
{
    vider(m_listeDroiteCli);
    if (m_ongletCli == OngletGrosCli) {
        m_titreDroiteCli->setText("Conditions de vente en gros");
        remplirMetiersClients(m_listeDroiteCli);
        return;
    }

    // une ligne : toute la ligne ouvre la fiche
    const auto ligne = [this](const QString &id, const QString &nom, const QString &texte, const QString &couleur, const QString &droite) {
        auto *b = new QPushButton;
        b->setFixedHeight(46);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip("Voir la fiche");
        b->setStyleSheet("QPushButton{background:transparent;border:1px solid transparent;border-radius:10px;}"
                         "QPushButton:hover,QPushButton:focus{background:#F3EDE3;border-color:#DCD2C1;}"
                         "QPushButton:pressed{background:#EAE2D5;}");
        auto *h = new QHBoxLayout(b);
        h->setContentsMargins(6, 0, 6, 0);
        h->setSpacing(10);
        h->addWidget(rond(nom, 30));
        h->addWidget(cellule(nom, texte, "#0F6F74", true), 1);
        auto *d = new QLabel(droite);
        d->setAttribute(Qt::WA_TransparentForMouseEvents);
        d->setStyleSheet(QString("background:transparent;font-size:12px;font-weight:bold;color:%1;").arg(couleur));
        h->addWidget(d);
        connect(b, &QPushButton::clicked, this, [this, id] { voirClient(id); });
        m_listeDroiteCli->addWidget(b);
    };
    const auto vide = [this](const QString &texte) {
        auto *l = new QLabel(texte);
        l->setWordWrap(true);
        l->setContentsMargins(8, 6, 8, 6);
        l->setStyleSheet("background:transparent;color:#4B6461;font-size:12px;");
        m_listeDroiteCli->addWidget(l);
    };

    QList<AnneauClients::Part> parts;
    if (m_ongletCli == OngletListeCli) {
        // qui achète : les 4 premières boutiques sur 12 mois, puis les autres
        QList<const SuiviClient *> parAchats;
        double total = 0;
        for (const SuiviClient &s : std::as_const(m_suivisCli))
            if (s.achats() > 0) { parAchats << &s; total += s.achats(); }
        std::sort(parAchats.begin(), parAchats.end(), [](const SuiviClient *a, const SuiviClient *b) { return a->achats() > b->achats(); });
        double autres = total;
        for (int i = 0; i < qMin<int>(4, int(parAchats.size())); ++i) {
            parts << AnneauClients::Part{parAchats[i]->client.getNom(), parAchats[i]->achats(), QColor(COULEURS_PARTS[i]), parAchats[i]->client.getId()};
            autres -= parAchats[i]->achats();
        }
        if (parAchats.size() > 4) parts << AnneauClients::Part{"Autres", autres, QColor(COULEUR_AUTRES), QString()};
        m_titreAnneauCli->setText("Achats des 12 derniers mois");
        m_anneauCli->setParts(parts, montantRond(total), "DT HT");

        // à suivre : une ligne par boutique, la raison la plus urgente
        m_titreDroiteCli->setText("À suivre en premier");
        QStringList deja;
        for (const ActionClient &a : Suivi::actions(m_suivisCli)) {
            if (deja.size() >= 8) break;
            deja << a.idClient;
            ligne(a.idClient, m_suivisCli[a.idClient].client.getNom(), a.pourquoi, a.raison == ActionClient::Relancer ? "#B9561A" : "#B4432F",
                  a.montant > 0 ? montantRond(a.montant) + " DT" : QString());
        }
        if (deja.isEmpty()) vide("Rien à faire : tout est payé et chaque boutique commande à son rythme.");
        return;
    }

    // « À suivre » : l'argent à recevoir, selon son âge
    double tranches[5] = {0, 0, 0, 0, 0};
    for (const SuiviClient &s : std::as_const(m_suivisCli)) {
        for (const CommandeSuivie &c : s.commandes) {
            const int j = c.joursRetard();
            tranches[j <= 0 ? 0 : j <= 30 ? 1 : j <= 60 ? 2 : 3] += c.reste;
        }
        tranches[4] += s.horsCommande;          // sans échéance connue : dépôt-vente clôturé, montant saisi dans la fiche
    }
    const char *const noms[] = {"Pas encore dû", "1 à 30 jours", "31 à 60 jours", "Plus de 60 jours", "Dépôt-vente et autres"};
    const char *const teintes[] = {"#13878A", "#F4C29F", "#E2712B", "#B4432F", "#DCD2C1"};
    double total = 0;
    for (int i = 0; i < 5; ++i) {
        if (i == 4 && tranches[i] < 0.5) continue;
        parts << AnneauClients::Part{noms[i], tranches[i], QColor(teintes[i]), QString()};
        total += tranches[i];
    }
    m_titreAnneauCli->setText("Argent à recevoir, par retard");
    m_anneauCli->setParts(parts, montantRond(total), "DT");

    m_titreDroiteCli->setText("Prochaines commandes attendues");
    QList<const SuiviClient *> attendues;
    for (const SuiviClient &s : std::as_const(m_suivisCli))
        if (s.actif() && s.rythme > 0 && !s.aRelancer()) attendues << &s;
    std::sort(attendues.begin(), attendues.end(), [](const SuiviClient *a, const SuiviClient *b) { return a->prochaine < b->prochaine; });
    for (int i = 0; i < qMin<int>(8, int(attendues.size())); ++i) {
        const SuiviClient &s = *attendues[i];
        ligne(s.client.getId(), s.client.getNom(), attendue(s), couleurAttendue(s), s.prochaine.toString("dd/MM"));
    }
    if (attendues.isEmpty()) vide("Il faut trois commandes d'une boutique pour connaître son rythme.");
}

//  MODULE CLIENT - IMPRIMER
//  Même page que « Imprimer le catalogue » des produits, avec en plus, à gauche, les clients à choisir.
//  Deux contenus :
//    - une fiche par client : chaque client commence sur sa propre page, avec son nom en titre et toutes ses
//      informations (coordonnées, crédit, achats, à faire, articles, commandes, vente en gros) ;
//    - la liste : une ligne par client.
//  En PDF, les fiches vont dans un seul fichier ou dans un fichier par client ; en Excel, une feuille par client.

using namespace ClientUi;

namespace {
const QColor ROUGE("#B4432F"), ORANGE_FONCE("#B9561A"), VERT("#3F7A58"), PETROLE("#13878A");

QString jourImpressionclient(const QDate &d) { return d.isValid() ? d.toString("dd/MM/yyyy") : QString("—"); }
QString ouTiret(const QString &t) { return t.trimmed().isEmpty() ? QString("—") : t.trimmed(); }
QString nombre3(double v) { return QLocale(QLocale::French).toString(v, 'f', 3); }

//  La fiche imprimée d'un client
std::shared_ptr<DocumentSections> ficheImprimee(const SuiviClient &s, const QList<ModelePrecommande> &precommandes)
{
    const Client &c = s.client;
    const QString id = c.getId();
    QStringList sous{Identifiant::formater("CLI", id)};
    if (!c.getVille().trimmed().isEmpty()) sous << villePropre(c.getVille());
    sous << Langue::tr(c.getStatut()) << Langue::tr("Niveau " + s.fidelite.niveau);
    auto doc = std::make_shared<DocumentSections>(c.getNom(), sous.join("  ·  "),
                                                  QString("Fiche client éditée le %1").arg(jourImpressionclient(QDate::currentDate())));

    // ---- coordonnées ----
    QString adresse;
    double lat = 0, lon = 0;
    adresseClient(id, &adresse, &lat, &lon);
    Langue::nomPropre(c.getNom());
    Langue::nomPropre(adresse);
    Langue::nomPropre(c.getResponsable());
    doc->titreSection("Coordonnées");
    doc->cases({{"Responsable", ouTiret(c.getResponsable()), {}}, {"Téléphone", ouTiret(isoler(c.getTel())), {}},
                {"Matricule fiscal", ouTiret(matriculeFiscalClient(id)), {}}, {"Client depuis", jourImpressionclient(s.depuis), {}}});
    doc->cases({{"E-mail", ouTiret(c.getEmail()), {}},
                {"Adresse", ouTiret(adresse.isEmpty() ? villePropre(c.getVille()) : adresse), {}}});

    // ---- crédit et paiement ----
    const double libre = s.plafond - s.du(), retard = s.enRetard();
    doc->titreSection("Crédit et paiement");
    doc->cases({{"À payer TTC", montant3(s.du()), retard > 0 ? ROUGE : QColor()},
                {"En retard", retard > 0 ? montant3(retard) : QString("Rien"), retard > 0 ? ROUGE : VERT},
                {"Délai de paiement", Client::texteDelai(c.getDelaiPaiement()), {}}});
    doc->cases({{"Plafond de crédit", s.plafond > 0 ? montant3(s.plafond) : QString("Aucun crédit autorisé"), {}},
                {libre < 0 && s.plafond > 0 ? "Plafond dépassé de" : "Encore disponible",
                 s.plafond > 0 ? montant3(qAbs(libre)) : QString("—"), libre < 0 && s.plafond > 0 ? ROUGE : QColor()},
                {"Avoir à utiliser", s.avoir > 0 ? montant3(s.avoir) : QString("—"), s.avoir > 0 ? VERT : QColor()}});
    if (s.horsCommande > 0)
        doc->texte(QString("Dont %1 DT en dehors des commandes (dépôt-vente et autres).").arg(nombre3(s.horsCommande)));

    // ---- achats ----
    const double achats = s.achats();
    const int nb = s.nbCommandes();
    const QString prochaine = attendue(s);
    doc->titreSection("Achats");
    doc->cases({{"Achats sur 12 mois (HT)", montant3(achats), {}}, {"Commandes sur 12 mois", QString::number(nb), {}},
                {"Commande moyenne (HT)", nb > 0 ? montant3(achats / nb) : QString("—"), {}}});
    doc->cases({{"Dernière commande", jourImpressionclient(s.derniere()), {}},
                {"Prochaine commande", prochaine.isEmpty() ? QString("—") : prochaine,
                 prochaine.isEmpty() ? QColor() : QColor(couleurAttendue(s))},
                {"Rythme", s.rythme > 0 ? QString("tous les %1 jours").arg(s.rythme) : QString("—"), {}},
                {"Niveau", s.fidelite.remise() > 0 ? QString("%1, remise %2 %").arg(s.fidelite.niveau).arg(s.fidelite.remise())
                                                   : s.fidelite.niveau, {}}});

    // ---- à faire ----
    const QList<ActionClient> actions = s.actif() || s.du() > 0 ? s.actions() : QList<ActionClient>();
    if (!actions.isEmpty()) {
        doc->titreSection("À faire");
        QList<TableauImprimable::Ligne> lignes;
        for (const ActionClient &a : actions)
            lignes << TableauImprimable::Ligne{{a.titre, a.raison == ActionClient::Relancer ? ORANGE_FONCE : ROUGE, true},
                                               {a.pourquoi, {}, false}, {ouTiret(a.detail), {}, false},
                                               {a.rappel.isValid() ? QString("Rappeler le %1").arg(jourImpressionclient(a.rappel))
                                                : a.ecritLe.isValid() ? jourImpressionclient(a.ecritLe) : QString("Jamais"), {}, false}};
        doc->tableau({{"À faire", 18}, {"Pourquoi", 34}, {"Détail", 30}, {"Dernier contact", 18}}, lignes);
    }

    // ---- commandes : toutes, la plus récente en haut ----
    doc->titreSection(QString("Commandes (%1)").arg(s.commandes.size()));
    if (s.commandes.isEmpty()) {
        doc->texte("Aucune commande pour ce client");
    } else {
        const QHash<QString, QString> articles = Suivi::articlesParCommande(id);
        QList<TableauImprimable::Ligne> lignes;
        double total = 0;
        for (auto it = s.commandes.crbegin(); it != s.commandes.crend(); ++it) {
            const int j = it->joursRetard();
            const double ttc = ttcDepuisHt(it->ht);
            total += ttc;
            lignes << TableauImprimable::Ligne{{it->id, PETROLE, true}, {jourImpressionclient(it->date), {}, false},
                                               {articles.value(it->id, "—"), {}, false}, {nombre3(ttc), {}, true},
                                               {it->statut, {}, false},
                                               {j > 0 ? QString("Retard %1 jours").arg(j) : it->paiement,
                                                j > 0 ? ROUGE : it->reste > 0 ? ORANGE_FONCE : VERT, true},
                                               {it->reste > 0 ? jourImpressionclient(it->echeance) : QString("—"), {}, false}};
        }
        doc->tableau({{"N°", 11}, {"Date", 12}, {"Articles", 25}, {"Total TTC (DT)", 13}, {"Statut", 11}, {"Paiement", 16},
                      {"Échéance", 12}}, lignes);
        doc->texte(QString("Total des commandes : %1 DT TTC").arg(nombre3(total)), QColor("#0F6F74"));
    }

    // ---- articles achetés ----
    if (const QList<ArticleClient> preferes = Suivi::articlesPreferes(id, 100); !preferes.isEmpty()) {
        doc->titreSection("Articles achetés");
        QList<TableauImprimable::Ligne> lignes;
        for (const ArticleClient &a : preferes)
            lignes << TableauImprimable::Ligne{{a.nom, {}, true}, {QString::number(a.paquets), {}, false}, {jourImpressionclient(a.dernier), {}, false},
                                               {a.stock > 0 ? QString("%1 en stock").arg(a.stock) : QString("Stock épuisé"),
                                                a.stock > 0 ? QColor() : ROUGE, false}};
        doc->tableau({{"Article", 46}, {"Paquets achetés", 18, true}, {"Dernier achat", 18}, {"Stock", 18}}, lignes);
    }

    // ---- vente en gros ----
    doc->titreSection("Vente en gros");
    bool personnalisee = false;
    QStringList paliers;
    for (const PalierTarif &p : Client::grilleTarif(id, &personnalisee))
        paliers << QString("dès %1 paquets : -%2 %").arg(p.paquets).arg(QLocale(QLocale::French).toString(p.remise, 'g', 4));
    doc->cases({{personnalisee ? "Grille tarifaire de la boutique" : "Grille par défaut", ouTiret(paliers.join("\n")), {}}});
    if (const ContratSaison contrat = Client::contrat(id); contrat.existe()) {
        doc->texte(QString("Contrat de saison %1 : du %2 au %3, %4 % des paquets livrés")
                       .arg(contrat.saison, jourImpressionclient(contrat.debut), jourImpressionclient(contrat.fin)).arg(contrat.avancement()), QColor("#0F6F74"));
        QList<TableauImprimable::Ligne> lignes;
        for (const LigneContrat &l : contrat.lignes)
            lignes << TableauImprimable::Ligne{{l.nom, {}, true}, {QString::number(l.paquets), {}, false}, {QString::number(l.livres), {}, false},
                                               {QString::number(l.reste()), l.reste() > 0 ? ORANGE_FONCE : VERT, true}, {nombre3(l.prixPaquet), {}, false}};
        doc->tableau({{"Article du contrat", 40}, {"Promis", 13, true}, {"Livrés", 13, true}, {"Reste", 13, true}, {"Prix du paquet (DT)", 21}}, lignes);
    }
    QList<TableauImprimable::Ligne> reserves, deposes;
    for (const ModelePrecommande &m : precommandes)
        for (const Reservation &r : m.reservations)
            if (r.idClient == id) reserves << TableauImprimable::Ligne{{m.nom, {}, true}, {QString::number(r.paquets), {}, false}, {jourImpressionclient(r.date), {}, false}};
    if (!reserves.isEmpty()) doc->tableau({{"Article pré-commandé", 58}, {"Paquets réservés", 21, true}, {"Réservé le", 21}}, reserves);
    for (const LigneDepot &l : Client::depots(id))
        deposes << TableauImprimable::Ligne{{l.nom, {}, true}, {QString::number(l.paquets), {}, false}, {jourImpressionclient(l.date), {}, false}};
    if (!deposes.isEmpty()) doc->tableau({{"Article en dépôt-vente", 58}, {"Paquets en dépôt", 21, true}, {"Déposé le", 21}}, deposes);
    doc->fin();
    return doc;
}

//  Les fiches des clients choisis, l'une après l'autre : chacune garde son en-tête et sa numérotation
class FichesClients : public ProduitInterface::DocumentImprimable
{
public:
    void ajouter(const QString &nom, const std::shared_ptr<DocumentSections> &fiche) { m_noms << nom; m_fiches << fiche; }
    int premierePage(int fiche) const
    {
        int n = 0;
        for (int i = 0; i < fiche && i < m_fiches.size(); ++i) n += m_fiches[i]->nombrePages();
        return n;
    }
    int nombrePages() const override { return premierePage(int(m_fiches.size())); }
    QString titreDocument() const override { return m_fiches.size() == 1 ? m_noms.first() : QString("Fiches des clients"); }
    QString siVide() const override { return "Choisissez à gauche le ou les clients à imprimer."; }
    void dessinerPage(QPainter &p, int page) const override
    {
        for (const auto &f : m_fiches) {
            if (page < f->nombrePages()) { f->dessinerPage(p, page); return; }
            page -= f->nombrePages();
        }
    }
    QList<ExcelMaison::Feuille> feuillesExcel() const override       // une feuille par client
    {
        QList<ExcelMaison::Feuille> r;
        for (int i = 0; i < m_fiches.size(); ++i)
            for (ExcelMaison::Feuille f : m_fiches[i]->feuillesExcel()) { f.nom = m_noms[i]; r << f; }
        return r;
    }
    QList<Partie> parties() const override
    {
        QList<Partie> r;
        for (int i = 0; i < m_fiches.size(); ++i) r << Partie{m_noms[i], m_fiches[i]};
        return r;
    }

private:
    QStringList m_noms;                                  // « CLI-003 Gharbi Prêt-à-porter »
    QList<std::shared_ptr<DocumentSections>> m_fiches;
};

//  Une ligne de la liste « Clients à imprimer » : un clic la choisit (la pastille devient pétrole avec une coche)
class LigneChoix : public QAbstractButton
{
public:
    LigneChoix(const QString &id, const QString &nom, const QString &detail) : m_id(id), m_nom(nom), m_detail(detail)
    {
        setCheckable(true);
        setFixedHeight(46);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        setToolTip(nom + "\n" + Langue::tr("Choisir ce client, ou le retirer"));   // nom entier, même s'il est coupé
        setAccessibleName(nom);
    }
    QString id() const { return m_id; }
    bool contient(const QString &t) const { return (m_nom + " " + m_detail).contains(t, Qt::CaseInsensitive); }
    QSize sizeHint() const override { return {240, 46}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool arabe = layoutDirection() == Qt::RightToLeft;
        const QRectF r = QRectF(rect()).adjusted(1, 1.5, -1, -1.5);
        if (isChecked() || underMouse() || hasFocus()) {
            p.setPen(isChecked() || hasFocus() ? QPen(ModeSombre::bordure(QColor("#DCD2C1")), 1) : QPen(Qt::NoPen));
            p.setBrush(ModeSombre::fond(QColor("#F3EDE3")));
            p.drawRoundedRect(r, 10, 10);
        }
        const QRectF rond(arabe ? width() - 38 : 8, (height() - 30) / 2.0, 30, 30);
        p.setPen(Qt::NoPen);
        p.setBrush(isChecked() ? PETROLE : ModeSombre::fond(QColor("#E3EFEA")));
        p.drawEllipse(rond);
        QFont f = font();
        f.setPixelSize(11);
        f.setBold(true);
        if (isChecked()) {
            QPainterPath coche;
            coche.moveTo(rond.center() + QPointF(-5.5, 0.5));
            coche.lineTo(rond.center() + QPointF(-1.5, 4.5));
            coche.lineTo(rond.center() + QPointF(6, -4));
            p.setPen(QPen(Qt::white, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPath(coche);
        } else {
            p.setPen(ModeSombre::texte(QColor("#0F6F74")));
            p.setFont(f);
            p.drawText(rond, Qt::AlignCenter, initiales(m_nom));
        }
        const QRectF zone = arabe ? QRectF(8, 0, width() - 54, height()) : QRectF(46, 0, width() - 54, height());
        const Qt::Alignment cote = Qt::AlignAbsolute | (arabe ? Qt::AlignRight : Qt::AlignLeft);
        f.setPixelSize(13);
        p.setFont(f);
        p.setPen(ModeSombre::texte(QColor("#0F6F74")));
        p.drawText(QRectF(zone.x(), 6, zone.width(), 18), int(cote | Qt::AlignVCenter),
                   p.fontMetrics().elidedText(m_nom, Qt::ElideRight, int(zone.width())));
        f.setPixelSize(11);
        f.setBold(false);
        p.setFont(f);
        p.setPen(ModeSombre::texte(QColor("#4B6461")));
        p.drawText(QRectF(zone.x(), 24, zone.width(), 16), int(cote | Qt::AlignVCenter),
                   p.fontMetrics().elidedText(m_detail, Qt::ElideRight, int(zone.width())));
    }

private:
    QString m_id, m_nom, m_detail;
};
} // namespace

// « Imprimer » (page Clients) : si la liste est filtrée, les clients affichés sont déjà choisis
void MainWindow::on_quickExportCli_clicked()
{
    const QStringList affiches = idsClientsAffiches();
    imprimerClients(affiches.size() < m_suivisCli.size() ? affiches : QStringList());
}

void MainWindow::imprimerClients(const QStringList &dejaChoisis)
{
    struct Etat {
        QList<LigneChoix *> lignes;
        QHash<QString, std::shared_ptr<DocumentSections>> fiches;    // une fiche n'est préparée qu'une fois
        QList<ModelePrecommande> precommandes;
        bool precommandesLues = false;
        QString dernier;                                             // dernier client ajouté : l'aperçu y va
        std::function<void()> rafraichir;
    };
    auto etat = std::make_shared<Etat>();

    // ---- carte de gauche : les clients à choisir ----
    auto *compte = new QLabel;
    compte->setObjectName("infoCarte");
    QFrame *carte = ProduitInterface::creerCarte("Clients à imprimer", compte);
    carte->setFixedWidth(300);
    QVBoxLayout *col = ProduitInterface::corpsCarte(carte);
    auto *raccourcis = new QHBoxLayout;
    raccourcis->setSpacing(8);
    QPushButton *tous = boutonLigne("Tous"), *aucun = boutonLigne("Aucun");
    tous->setToolTip("Choisir tous les clients de cette liste");
    aucun->setToolTip("Ne garder aucun client");
    raccourcis->addWidget(tous, 1);
    raccourcis->addWidget(aucun, 1);
    col->addLayout(raccourcis);
    auto *chercher = new QLineEdit;
    chercher->setPlaceholderText("Trouver un client dans la liste");
    chercher->setClearButtonEnabled(true);
    chercher->setVisible(m_suivisCli.size() > 8);
    col->addWidget(chercher);

    auto *zone = new QScrollArea;
    zone->setWidgetResizable(true);
    zone->setFrameShape(QFrame::NoFrame);
    zone->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    zone->setStyleSheet("QScrollArea{background:transparent;border:none;}");
    barreDefilement(zone);
    auto *contenuListe = new QWidget;
    contenuListe->setObjectName("listeChoixCli");
    contenuListe->setStyleSheet("QWidget#listeChoixCli{background:transparent;}");
    auto *pile = new QVBoxLayout(contenuListe);
    pile->setContentsMargins(0, 0, 4, 0);   // la barre de défilement ne touche pas les lignes
    pile->setSpacing(2);
    QStringList ids = m_suivisCli.keys();
    std::sort(ids.begin(), ids.end(), [this](const QString &a, const QString &b) {
        return QString::localeAwareCompare(m_suivisCli[a].client.getNom(), m_suivisCli[b].client.getNom()) < 0;
    });
    for (const QString &id : std::as_const(ids)) {
        const Client &c = m_suivisCli[id].client;
        const QString ville = villePropre(c.getVille());
        auto *l = new LigneChoix(id, c.getNom(), Identifiant::formater("CLI", id) + (ville.isEmpty() ? QString() : "  ·  " + Langue::tr(ville)));
        l->setChecked(dejaChoisis.contains(id));
        pile->addWidget(l);
        etat->lignes << l;
    }
    pile->addStretch();
    zone->setWidget(contenuListe);
    zone->viewport()->setAutoFillBackground(false);
    col->addWidget(zone, 1);

    // ---- réglages : ce qu'on imprime ----
    auto *contenu = new QComboBox;
    contenu->addItem("Une fiche complète par client");
    contenu->addItem("La liste, une ligne par client");

    auto creer = [this, etat, contenu](QString *resume) -> std::shared_ptr<ProduitInterface::DocumentImprimable> {
        QStringList choisis;
        for (LigneChoix *l : std::as_const(etat->lignes))
            if (l->isChecked() && m_suivisCli.contains(l->id())) choisis << l->id();
        if (choisis.isEmpty() || contenu->currentIndex() == 0) {
            auto doc = std::make_shared<FichesClients>();
            QGuiApplication::setOverrideCursor(Qt::WaitCursor);
            for (const QString &id : std::as_const(choisis)) {
                if (!etat->precommandesLues) { etat->precommandes = Client::precommandes(); etat->precommandesLues = true; }
                auto &fiche = etat->fiches[id];
                if (!fiche) fiche = ficheImprimee(m_suivisCli[id], etat->precommandes);
                doc->ajouter(Identifiant::formater("CLI", id) + " " + m_suivisCli[id].client.getNom(), fiche);
            }
            QGuiApplication::restoreOverrideCursor();
            *resume = choisis.isEmpty() ? QString("<b>Aucun client choisi</b><br>Cliquez sur les clients dans la liste de gauche.")
                                        : QString("<b>%1 fiche(s)</b> · %2 page(s) A4<br>Chaque client commence sur sa propre page.")
                                              .arg(choisis.size()).arg(doc->nombrePages());
            return doc;
        }
        const QList<TableauImprimable::Colonne> colonnes = {{"ID", 10}, {"Boutique", 16}, {"Responsable", 14}, {"E-mail", 25},
                                                            {"Téléphone", 13}, {"Ville", 10}, {"Dernier achat", 14}, {"À payer (DT)", 13}};
        QList<TableauImprimable::Ligne> lignes;
        int actifs = 0;
        double du = 0;
        for (const QString &id : std::as_const(choisis)) {
            const SuiviClient &s = m_suivisCli[id];
            const Client &c = s.client;
            lignes << TableauImprimable::Ligne{{Identifiant::formater("CLI", id), PETROLE, true}, {c.getNom(), {}, true},
                                               {c.getResponsable(), {}, false}, {c.getEmail(), {}, false}, {c.getTel(), {}, false},
                                               {villePropre(c.getVille()), {}, false}, {jourImpressionclient(s.derniere()), {}, false},
                                               {s.du() > 0.0005 ? nombre3(s.du()) : QString("—"), s.enRetard() > 0 ? ROUGE : QColor(), s.du() > 0.0005}};
            if (s.actif()) ++actifs;
            du += s.du();
        }
        const int n = int(lignes.size());
        auto doc = std::make_shared<TableauImprimable>(
            "Liste des clients", "Dar el san3aa  ·  Atelier de confection — boutiques clientes",
            QString("Édité le %1   ·   %2 client(s)").arg(jourImpressionclient(QDate::currentDate())).arg(n), colonnes, lignes,
            QString("Résumé : %1 client(s) · %2 actif(s) · %3 inactif(s) · %4 DT à encaisser")
                .arg(n).arg(actifs).arg(n - actifs).arg(nombre3(du)));
        *resume = QString("<b>%1 client(s)</b> · %2 page(s) A4<br>Coordonnées, dernière commande et montant à payer.")
                      .arg(n).arg(doc->nombrePages());
        return doc;
    };
    auto rafraichir = ouvrirImpressionListe(ui->pageClients, "Imprimer les clients",
                                            "Choisissez les clients à gauche, puis le format : PDF, Excel, PNG ou imprimante.",
                                            QString("%1 client(s)").arg(m_suivisCli.size()),
                                            {ProduitInterface::creerChamp("Contenu", contenu)}, creer, "clients_dar_el_san3aa", carte);
    if (!rafraichir) { delete carte; return; }           // la page est déjà ouverte

    // ---- choix : l'aperçu suit après une courte pause, et montre le dernier client ajouté ----
    auto *attente = new QTimer(carte);
    attente->setSingleShot(true);
    attente->setInterval(180);
    const auto compter = [etat, compte] {
        const int n = int(std::count_if(etat->lignes.cbegin(), etat->lignes.cend(), [](LigneChoix *l) { return l->isChecked(); }));
        compte->setText(QString("%1 choisi(s)").arg(n));
    };
    compter();
    connect(attente, &QTimer::timeout, carte, [etat, rafraichir, contenu, page = QPointer<QWidget>(carte->window()), carte, this] {
        rafraichir();
        auto *apercu = carte->parentWidget()->findChild<QScrollArea *>("apercuImpression");
        if (etat->dernier.isEmpty() || contenu->currentIndex() != 0 || !apercu || !apercu->widget()) return;
        int feuille = 0;
        for (LigneChoix *l : std::as_const(etat->lignes)) {
            if (l->id() == etat->dernier) break;
            if (l->isChecked() && etat->fiches.contains(l->id())) feuille += etat->fiches[l->id()]->nombrePages();
        }
        etat->dernier.clear();
        QTimer::singleShot(0, apercu, [apercu, feuille] {
            const QList<QLabel *> feuilles = apercu->widget()->findChildren<QLabel *>("feuilleApercu");
            if (feuille < feuilles.size()) apercu->verticalScrollBar()->setValue(feuilles[feuille]->y() - 24);
        });
    });
    for (LigneChoix *l : std::as_const(etat->lignes))
        connect(l, &QAbstractButton::toggled, carte, [etat, l, attente, compter](bool choisi) {
            etat->dernier = choisi ? l->id() : QString();
            compter();
            attente->start();
        });
    const auto choisirTous = [etat](bool oui) {
        for (LigneChoix *l : std::as_const(etat->lignes))
            if (!l->isHidden()) l->setChecked(oui);
        etat->dernier.clear();                           // le haut de l'aperçu
    };
    connect(tous, &QPushButton::clicked, carte, [choisirTous] { choisirTous(true); });
    connect(aucun, &QPushButton::clicked, carte, [choisirTous] { choisirTous(false); });
    connect(chercher, &QLineEdit::textChanged, carte, [etat](const QString &t) {
        for (LigneChoix *l : std::as_const(etat->lignes)) l->setVisible(l->contient(t.trimmed()));
    });
    // le premier client choisi est visible dans la liste
    for (LigneChoix *l : std::as_const(etat->lignes))
        if (l->isChecked()) {
            QTimer::singleShot(0, zone, [zone, l] { zone->ensureWidgetVisible(l, 0, 60); });
            break;
        }
}
