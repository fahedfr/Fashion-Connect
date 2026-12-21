// MODULES ACCUEIL + PRODUIT + COMMANDE (un dossier par module) - Dar el san3aa : version autonome (style liquide)
#include "darsan3a.h"
#include "produit.h"
#include "commande.h"
#include "commandechart.h"
#include "accueil.h"
#include "mainwindow.h"
#include "ui_darsan3a.h"

// =============================================================================
//  commande/commandechart.cpp
// =============================================================================
namespace fichier_commande_commandechart_cpp {}
using namespace fichier_commande_commandechart_cpp;
// (#include "survolanneau.h" : dans ce fichier)
// =============================================================================
//  MODULE COMMANDE : les graphiques
//    1. CommandeChart : « Répartition des commandes » (anneau dessiné avec QPainter)
//    2. afficherStatistiquesCmd() : statistiques par statut (Qt Charts)
// =============================================================================
// (#include "commandechart.h" : dans ce fichier)
// (#include "fenetres.h" : dans ce fichier)
// (#include "langue.h" : dans ce fichier)
// (#include "mainwindow.h" : dans ce fichier)
#include "ui_darsan3a.h"
// (#include "commande.h" : dans ce fichier)

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMap>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QPrinter>
#include <QPushButton>
#include <QRadioButton>
#include <QSqlQueryModel>
#include <QStandardPaths>
#include <QTextDocument>
#include <QToolTip>
#include <QUrl>
#include <QVBoxLayout>
#include <QVariant>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QPieSeries>
#include <QtCharts/QPieSlice>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QBarSet>
#include <QtCharts/QHorizontalBarSeries>
#include <QtCharts/QValueAxis>
#include <QHeaderView>
#include <QTabWidget>
#include <QTableWidget>
#include <QtMath>
#include <private/qzipwriter_p.h>

// #############################################################################
//  PARTIE 1 : CommandeChart
// #############################################################################


// =============================================================================
//  GRAPHIQUE DU MODULE COMMANDE : anneau « Répartition des commandes »
// =============================================================================

namespace fichier_commande_commandechart_cpp {
const qreal EPAISSEUR = 14.0;          // épaisseur de l'anneau
const qreal ECART = 2.0;               // espace (en degrés) entre deux parts
}

// =============================================================================
//  GRAPHIQUE « RÉPARTITION DES COMMANDES » (page Commandes, colonne de droite)
// -----------------------------------------------------------------------------
//  Anneau dessiné avec QPainter : une part par statut (Livrées, Préparation, En cours,
//  Annulées), le total au centre et la légende avec les pourcentages. Les valeurs viennent
//  de Commande::statistiquesParStatut(). Survol : info-bulle ; clic : statistiques détaillées.
// =============================================================================
CommandeChart::CommandeChart(QWidget *parent) : QWidget(parent)
{
    m_parts = { {"Livrées", QColor("#13878A"), 0},
                {"Préparation", QColor("#E2712B"), 0},
                {"En cours", QColor("#5AA29B"), 0},
                {"Annulées", QColor("#B4432F"), 0} };
    setMouseTracking(true);
    setAttribute(Qt::WA_TranslucentBackground);
}

void CommandeChart::setData(int livrees, int preparation, int enCours, int annulees)
{
    m_parts[0].n = livrees;
    m_parts[1].n = preparation;
    m_parts[2].n = enCours;
    m_parts[3].n = annulees;
    m_survol = -1;
    update();
}

int CommandeChart::total() const
{
    int t = 0;
    for (const Part &p : m_parts) t += p.n;
    return t;
}

QString CommandeChart::legendeHtml() const
{
    const int t = total();
    QStringList lignes;
    for (const Part &p : m_parts) {
        const int pct = t > 0 ? qRound(100.0 * p.n / t) : 0;
        lignes << QString("<span style=\"color:%1;font-size:13px;\">●</span>&nbsp;<b>%2</b>"
                          "&nbsp;&nbsp;<span style=\"color:#5AA29B;\">%3% · %4</span>")
                      .arg(p.couleur.name(), p.nom).arg(pct).arg(p.n);
    }
    return lignes.join("<br/>");
}

// Carré centré dans le widget, avec la marge de l'anneau (et de la part agrandie)
QRectF CommandeChart::zoneAnneau() const
{
    const qreal cote = qMin(width(), height()) - EPAISSEUR - 6;
    return QRectF((width() - cote) / 2.0, (height() - cote) / 2.0, cote, cote);
}

// Part sous la souris : distance au centre (sur l'anneau) puis angle
int CommandeChart::partSous(const QPointF &pos) const
{
    const int t = total();
    if (t <= 0) return -1;
    const QRectF r = zoneAnneau();
    const QPointF c = r.center();
    const qreal dx = pos.x() - c.x(), dy = c.y() - pos.y();
    const qreal dist = qSqrt(dx * dx + dy * dy);
    const qreal rayon = r.width() / 2.0;
    if (dist < rayon - EPAISSEUR || dist > rayon + EPAISSEUR) return -1;

    // angle mesuré depuis midi, dans le sens des aiguilles d'une montre (comme le dessin)
    qreal angle = qRadiansToDegrees(qAtan2(dx, dy));
    if (angle < 0) angle += 360;
    qreal debut = 0;
    for (int i = 0; i < m_parts.size(); ++i) {
        const qreal span = 360.0 * m_parts[i].n / t;
        if (m_parts[i].n > 0 && angle >= debut && angle < debut + span) return i;
        debut += span;
    }
    return -1;
}

void CommandeChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = zoneAnneau();
    const int t = total();

    // fond de l'anneau
    QPen pen(QColor("#E4EFEA"), EPAISSEUR);
    pen.setCapStyle(Qt::FlatCap);
    p.setPen(pen);
    p.drawEllipse(r);

    // parts : drawArc compte en 1/16 de degré, à partir de 3 h, sens inverse des aiguilles
    if (t > 0) {
        int nonVides = 0;
        for (const Part &part : m_parts) if (part.n > 0) ++nonVides;
        const qreal ecart = nonVides > 1 ? ECART : 0;
        qreal debut = 90.0;                            // midi
        for (int i = 0; i < m_parts.size(); ++i) {
            const Part &part = m_parts[i];
            if (part.n <= 0) continue;
            const qreal span = 360.0 * part.n / t;
            const bool survol = (i == m_survol);
            QPen pp(part.couleur, survol ? EPAISSEUR + 5 : EPAISSEUR);
            pp.setCapStyle(Qt::FlatCap);
            p.setPen(pp);
            p.drawArc(r, qRound((debut - ecart / 2) * 16), -qRound((span - ecart) * 16));
            debut -= span;
        }
    }

    // texte du centre : total, ou la part survolée
    QString grand = QString::number(t), petit = t > 1 ? "commandes" : "commande";
    QColor couleur("#0F6F74");
    if (m_survol >= 0) {
        const Part &part = m_parts[m_survol];
        grand = QString("%1%").arg(qRound(100.0 * part.n / t));
        petit = part.nom;
        couleur = part.couleur;
    }
    QFont f = font();
    f.setFamily("DS Manrope");
    f.setBold(true);
    f.setPixelSize(qMax(14, int(r.height() / 4.2)));
    p.setFont(f);
    p.setPen(couleur);
    const QRectF haut(r.left(), r.center().y() - r.height() / 4.0, r.width(), r.height() / 3.2);
    Langue::drawText(p, haut, Qt::AlignHCenter | Qt::AlignBottom, grand);
    f.setBold(false);
    f.setPixelSize(qMax(9, int(r.height() / 10.0)));
    p.setFont(f);
    p.setPen(QColor("#5AA29B"));
    Langue::drawText(p, QRectF(r.left(), haut.bottom(), r.width(), r.height() / 5.0), Qt::AlignHCenter | Qt::AlignTop, petit);
}

void CommandeChart::mouseMoveEvent(QMouseEvent *event)
{
    const int i = partSous(event->position());
    if (i != m_survol) {
        m_survol = i;
        setCursor(i >= 0 || m_clic ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
    if (i >= 0) {
        int total = 0;
        for (const Part &part : std::as_const(m_parts)) total += part.n;
        QToolTip::showText(event->globalPosition().toPoint(),
                           SurvolAnneau::texte(m_parts[i].nom, m_parts[i].n, total,
                                               m_parts[i].n > 1 ? QStringLiteral("commandes") : QStringLiteral("commande")),
                           this);
    }
    else
        QToolTip::hideText();
}

void CommandeChart::leaveEvent(QEvent *)
{
    m_survol = -1;
    unsetCursor();
    update();
}

void CommandeChart::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_clic)
        m_clic();
}

// #############################################################################
//  PARTIE 2 : statistiques (Qt Charts)
// #############################################################################

// #############################################################################
//  STATISTIQUES : nombre de commandes par statut (Qt Charts)
//  (le nombre de commandes par mois est dans l'export Excel)
// #############################################################################
//  STATISTIQUES (clic sur le graphique) : camembert Qt Charts (QPieSeries) du nombre de
//  commandes par statut, avec le pourcentage de chaque part.
void MainWindow::afficherStatistiquesCmd()
{
    const QMap<QString, int> parStatut = Commande::statistiquesParStatut();
    int total = 0;
    for (int n : parStatut) total += n;
    if (total == 0) {
        Fenetre::information(this, "Statistiques", "Aucune commande enregistrée.");
        return;
    }

    // ---- commandes par statut (anneau) ----
    auto *series = new QPieSeries;
    series->setHoleSize(0.38);
    const QList<QPair<QString, QString>> couleurs = {
        {"Livrée", "#087D82"}, {"En cours", "#7BCFCB"}, {"Préparation", "#FF751F"}, {"Annulée", "#C0392B"}};
    QStringList dejaVus;
    auto ajouterPart = [&](const QString &statut, const QString &couleur) {
        const int n = parStatut.value(statut);
        if (n <= 0) return;
        QPieSlice *part = series->append(QString("%1 : %2 (%3 %)").arg(statut).arg(n).arg(qRound(100.0 * n / total)), n);
        part->setColor(QColor(couleur));
        part->setLabelVisible(true);
        part->setLabelColor(QColor("#0F6F74"));
        dejaVus << statut;
    };
    for (const auto &c : couleurs) ajouterPart(c.first, c.second);
    for (auto it = parStatut.cbegin(); it != parStatut.cend(); ++it)   // statut inattendu : en gris
        if (!dejaVus.contains(it.key())) ajouterPart(it.key().isEmpty() ? QString("—") : it.key(), "#5AA29B");

    auto *chartStatut = new QChart;
    chartStatut->addSeries(series);
    chartStatut->setTitle(QString("Nombre de commandes par statut (total : %1)").arg(total));
    chartStatut->legend()->setAlignment(Qt::AlignBottom);
    chartStatut->setAnimationOptions(QChart::SeriesAnimations);

    // ---- fenetre ----
    QDialog fenetre(this);
    fenetre.setWindowTitle("Statistiques des commandes");
    fenetre.resize(780, 600);
    fenetre.setStyleSheet("QDialog{background:#FAF6EF;}"
                          + Fenetre::styleOnglets()   // même style d'onglets dans tous les modules
                          + "QTabWidget::pane{border:1px solid #EAE2D5;border-radius:8px;background:white;top:6px;}");
    auto *lay = new QVBoxLayout(&fenetre);
    QFont f = chartStatut->titleFont();
    f.setPointSize(11);
    f.setBold(true);
    chartStatut->setTitleFont(f);
    chartStatut->setTitleBrush(QColor("#0F6F74"));
    auto *vue = new QChartView(chartStatut);
    vue->setRenderHint(QPainter::Antialiasing);
    vue->setMinimumSize(480, 420);
    auto *onglets = new QTabWidget;
    onglets->addTab(vue, "Par statut");

    // ---- nouveaux métiers : répartition géographique (commandes + chiffre d'affaires par ville) ----
    const QVector<StatVille> villes = Commande::statistiquesParVille();
    if (!villes.isEmpty()) {
        auto *nb = new QBarSet("Commandes");
        auto *ca = new QBarSet("Chiffre d'affaires (x 100 DT)");
        nb->setColor(QColor("#5AA29B"));
        ca->setColor(QColor("#13878A"));
        QStringList noms;
        int maxNb = 0;
        double maxCa = 0;
        for (int i = villes.size() - 1; i >= 0; --i) {   // la première ville en haut
            noms << villes[i].ville;
            *nb << villes[i].nbCommandes;
            *ca << villes[i].montant / 100.0;
            maxNb = qMax(maxNb, villes[i].nbCommandes);
            maxCa = qMax(maxCa, villes[i].montant / 100.0);
        }
        auto *barres = new QHorizontalBarSeries;
        barres->append(nb);
        barres->append(ca);
        barres->setLabelsVisible(true);
        barres->setLabelsPosition(QAbstractBarSeries::LabelsOutsideEnd);
        barres->setLabelsFormat("@value");
        barres->setLabelsPrecision(4);
        auto *chartVilles = new QChart;
        chartVilles->addSeries(barres);
        const StatVille &top = villes.first();
        chartVilles->setTitle(QString("Commandes par ville · 1re ville : %1 (%2 commande(s), %3 DT)")
                                  .arg(top.ville).arg(top.nbCommandes)
                                  .arg(QLocale(QLocale::French).toString(top.montant, 'f', 0)));
        chartVilles->setTitleFont(f);
        chartVilles->setTitleBrush(QColor("#0F6F74"));
        auto *axeVilles = new QBarCategoryAxis;
        axeVilles->append(noms);
        chartVilles->addAxis(axeVilles, Qt::AlignLeft);
        barres->attachAxis(axeVilles);
        auto *axeValeurs = new QValueAxis;
        axeValeurs->setRange(0, qMax<double>(maxNb, maxCa) * 1.2 + 1);
        axeValeurs->setLabelFormat("%d");
        chartVilles->addAxis(axeValeurs, Qt::AlignBottom);
        barres->attachAxis(axeValeurs);
        chartVilles->legend()->setAlignment(Qt::AlignBottom);
        chartVilles->setAnimationOptions(QChart::SeriesAnimations);
        auto *vueVilles = new QChartView(chartVilles);
        vueVilles->setRenderHint(QPainter::Antialiasing);
        onglets->addTab(vueVilles, "Par ville");
    }

    // ---- nouveaux métiers : prévision de rupture de stock ----
    const QVector<PrevisionStock> previsions = Commande::previsionsStock(30);
    auto *tableau = new QTableWidget(previsions.size(), 6);
    tableau->setHorizontalHeaderLabels({"Produit", "Stock (paquets)", "Vendus (30 j)", "Rythme / jour",
                                        "Rupture prévue", "À commander"});
    tableau->verticalHeader()->hide();
    tableau->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableau->setSelectionMode(QAbstractItemView::NoSelection);
    tableau->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    tableau->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    tableau->setStyleSheet("QTableWidget{border:none;gridline-color:#EAE2D5;color:#16363A;}"
                           "QHeaderView::section{background:#F3EDE3;color:#13878A;border:none;padding:6px;"
                           "font-weight:bold;}");
    const QLocale fr(QLocale::French);
    for (int r = 0; r < previsions.size(); ++r) {
        const PrevisionStock &p = previsions[r];
        QString rupture = "Aucune vente";
        QColor couleur("#5AA29B");
        if (p.joursRestants >= 0) {
            rupture = p.stock <= 0 ? QString("En rupture")
                                   : QString("dans %1 j (%2)").arg(p.joursRestants).arg(p.dateRupture.toString("dd/MM"));
            couleur = p.joursRestants <= 7 ? QColor("#B4432F")
                      : p.joursRestants <= CentreNotifications::SEUIL_JOURS_RUPTURE ? QColor("#E2712B")
                                                                                     : QColor("#13878A");
        }
        const QStringList valeurs = {p.nom, QString::number(p.stock), QString::number(p.vendus),
                                     fr.toString(p.parJour, 'f', 2), rupture,
                                     p.aCommander > 0 ? QString::number(p.aCommander) : QString("—")};
        for (int c = 0; c < valeurs.size(); ++c) {
            auto *item = new QTableWidgetItem(valeurs[c]);
            item->setTextAlignment(c == 0 ? (Qt::AlignLeft | Qt::AlignVCenter) : Qt::AlignCenter);
            if (c == 4 || (c == 5 && p.aCommander > 0)) {
                item->setForeground(couleur);
                QFont gras = item->font();
                gras.setBold(true);
                item->setFont(gras);
            }
            tableau->setItem(r, c, item);
        }
    }
    auto *pagePrev = new QWidget;
    auto *layPrev = new QVBoxLayout(pagePrev);
    auto *explication = new QLabel("Au rythme de vente des 30 derniers jours : date à laquelle le stock sera épuisé "
                                   "et paquets à commander pour tenir encore 30 jours.");
    explication->setWordWrap(true);
    explication->setStyleSheet("color:#4B6461;padding:4px;");
    layPrev->addWidget(explication);
    layPrev->addWidget(tableau);
    onglets->addTab(pagePrev, "Prévisions de stock");

    lay->addWidget(onglets);
    auto *fermer = new QPushButton("Fermer");
    fermer->setCursor(Qt::PointingHandCursor);
    fermer->setStyleSheet("QPushButton{background:#13878A;color:white;border:none;border-radius:7px;"
                          "padding:7px 22px;font-weight:bold;}");
    connect(fermer, &QPushButton::clicked, &fenetre, &QDialog::accept);
    lay->addWidget(fermer, 0, Qt::AlignRight);
    fenetre.exec();
}

