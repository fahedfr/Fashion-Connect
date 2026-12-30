#include "accueilinterface.h"
#include <QScrollBar>
#include "parametres.h"
#include "designinterface.h"
#include "langue.h"
#include "design.h"
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QElapsedTimer>
#include <QPointer>
#include <QPropertyAnimation>
#include <QRadialGradient>
#include <QTimer>
#include <QVariantAnimation>
#include <cmath>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QScrollArea>
#include <QTime>
#include <QDateTime>
#include <QButtonGroup>
#include <QEnterEvent>
#include <QResizeEvent>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QHeaderView>
#include <QTabWidget>
#include <QTableWidget>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QCursor>
#include <QPushButton>
#include <QVBoxLayout>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QValueAxis>
#include <functional>
#include <QCheckBox>
#include <QDateEdit>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QPlainTextEdit>
#include <QRandomGenerator>
#include <QTextLayout>
#include <QToolTip>
#include <algorithm>
#include <QLineEdit>
#include <QMenu>
#ifdef AVEC_EMPLOYE
#include "employeinterface.h"
#endif
#ifdef AVEC_EQUIPEMENT
#include "equipementinterface.h"
#endif
#ifdef AVEC_FOURNISSEUR
#include "fournisseurinterface.h"
#endif
#ifdef AVEC_CLIENT
#include "client.h"
#endif

//  MODULE ACCUEIL - partie GRAPHIQUE (interface)
//  Page pageAccueil de mainwindow.ui : cartes des chiffres, accès aux modules, accès rapide,
//  activité récente, et placement plein écran. Les requêtes SQL sont dans accueil.cpp.

namespace {
// v46 : les animations de l'accueil s'arrêtent quand on ne les voit pas (fenêtre réduite ou derrière une autre)
bool animationVue(const QWidget *w) { return w->isVisible() && !w->window()->isMinimized() && w->window()->isActiveWindow(); }

QString dtAccueil(double v) { return QLocale(QLocale::French).toString(v, 'f', 3) + " DT"; }

} // namespace

// La page Accueil est dessinée dans mainwindow.ui (page pageAccueil du stackModules)
void MainWindow::initialiserModuleAccueil()
{
    Accueil::preparerBase();                   // attribut PRODUIT.PRIX_ACHAT (prix d'achat d'une pièce)
    construireTableauAccueil();
}

// Le tableau de bord prend toute la page
void MainWindow::placerElementsAccueil()
{
    if (m_tableauAccueil) m_tableauAccueil->setGeometry(ui->pageAccueil->rect());
}

//  Clic sur les cartes « Chiffre d'affaires », « Chiffre d'achats », « Taux de bénéfice » :
//  une fenêtre à 4 onglets.
//    1) Chiffre d'affaires   : aujourd'hui / semaine / mois / année + comparaison + graphique par mois
//    2) Chiffre d'achats     : coût d'achat des pièces vendues, mêmes périodes et comparaisons
//    3) Taux de bénéfice     : (CA - achats) / CA par période, évolution en points
//    4) Prix d'achat         : saisie du prix d'achat d'une pièce de chaque article (PRODUIT.PRIX_ACHAT)
//  Chaque période est comparée à la même durée de la période précédente (hier, semaine dernière...).
void MainWindow::afficherChiffreAffaires(int onglet)
{
    const QDate aujourdhui = QDate::currentDate();
    const VentesParJour ventes = VentesParJour::lire();
    const QList<PeriodeCA> periodes = ventes.periodes(aujourdhui);
    const QLocale fr(QLocale::French);
    const int annee = aujourdhui.year();
    bool relancer = false;                       // après « Enregistrer les prix » : on rouvre la fenêtre

    QDialog fenetre(this);
    fenetre.setWindowTitle("Chiffre d'affaires, achats et bénéfice");
    fenetre.resize(980, 760);
    fenetre.setStyleSheet(
        "QDialog{background:#FAF6EF;}"
        + Fenetre::styleOnglets() +   // même style d'onglets dans tous les modules
        "QFrame[class=\"carteCA\"]{background:white;border:1px solid #EAE2D5;border-radius:14px;}"
        "QLabel{font-family:'DS Manrope';color:#16363A;background:transparent;}"
        "QLabel[class=\"titreCA\"]{font-size:13px;font-weight:bold;color:#4B6461;}"
        "QLabel[class=\"valeurCA\"]{font-family:'DS Playfair'; font-size:26px;font-weight:bold;color:#13878A;}"
        "QLabel[class=\"petitCA\"]{font-size:11px;color:#4B6461;}"
        "QTableWidget{background:white;border:1px solid #EAE2D5;border-radius:10px;gridline-color:#EAE2D5;}"
        "QHeaderView::section{background:#F3EDE3;color:#13878A;border:none;padding:6px;font-weight:bold;}"
        "QPushButton{background:#13878A;color:white;border:none;border-radius:8px;padding:9px 24px;font-weight:bold;}"
        "QPushButton:hover{background:#13878A;}");
    auto *racine = new QVBoxLayout(&fenetre);
    racine->setContentsMargins(22, 18, 22, 16);
    racine->setSpacing(12);

    // ---------- éléments communs ----------
    auto pourcent = [&fr](double v) { return fr.toString(v, 'f', 1) + " %"; };
    // badge d'évolution : hausse / baisse ; « hausseBonne » = false pour les achats (une hausse coûte)
    auto badge = [&](bool comparable, double variation, bool hausseBonne, const QString &unite, bool rienAvant,
                     QString &texte, QString &fond, QString &couleur) {
        if (!comparable) {
            texte = rienAvant ? QString("Nouveau") : QString("—");
            fond = "#E4EFEA";
            couleur = "#1DA19F";
            return;
        }
        const bool hausse = variation >= 0;
        texte = QString("%1 %2%3").arg(hausse ? "▲" : "▼", fr.toString(qAbs(variation), 'f', 1), unite);
        const bool bonne = hausse == hausseBonne;
        fond = bonne ? "#E2EEE4" : "#F6E1DA";
        couleur = bonne ? "#13878A" : "#B4432F";
    };
    // une carte de période (titre, dates, grande valeur, détail, badge, comparaison)
    auto carte = [&](const PeriodeCA &p, const QString &valeur, const QString &detail, const QString &texteBadge,
                     const QString &fond, const QString &couleur, const QString &comparaison) {
        auto *f = new QFrame;
        f->setProperty("class", "carteCA");
        auto *v = new QVBoxLayout(f);
        v->setContentsMargins(18, 14, 18, 14);
        v->setSpacing(4);
        auto *nom = new QLabel(p.nom.toUpper());
        nom->setProperty("class", "titreCA");
        auto *dates = new QLabel(p.debut == p.fin ? p.debut.toString("dd/MM/yyyy")
                                                  : QString("%1 → %2").arg(p.debut.toString("dd/MM"),
                                                                           p.fin.toString("dd/MM/yyyy")));
        dates->setProperty("class", "petitCA");
        auto *entete = new QHBoxLayout;
        entete->addWidget(nom);
        entete->addStretch();
        entete->addWidget(dates);
        v->addLayout(entete);
        auto *grand = new QLabel(valeur);
        grand->setProperty("class", "valeurCA");
        v->addWidget(grand);
        auto *petit = new QLabel(detail);
        petit->setProperty("class", "petitCA");
        petit->setWordWrap(true);
        v->addWidget(petit);
        auto *comp = new QLabel(QString("<span style='background:%1;color:%2;font-weight:bold;'>&nbsp;%3&nbsp;</span>"
                                        "&nbsp;&nbsp;<span style='color:#4B6461'>%4</span>")
                                    .arg(fond, couleur, texteBadge, comparaison));
        comp->setTextFormat(Qt::RichText);
        comp->setWordWrap(true);
        comp->setToolTip(QString("%1 : du %2 au %3").arg(p.nomPrecedent, p.debutPrec.toString("dd/MM/yyyy"),
                                                         p.finPrec.toString("dd/MM/yyyy")));
        v->addSpacing(4);
        v->addWidget(comp);
        return f;
    };
    // graphique en barres par mois (deux séries)
    auto graphique = [&](const QString &titre, const QString &nomA, const QList<double> &a, const QString &couleurA,
                         const QString &nomB, const QList<double> &b, const QString &couleurB) {
        auto *setA = new QBarSet(nomA);
        auto *setB = new QBarSet(nomB);
        setA->setColor(QColor(couleurA));
        setB->setColor(QColor(couleurB));
        double maximum = 0;
        QStringList mois;
        for (int m = 0; m < 12; ++m) {
            *setA << a.value(m);
            *setB << b.value(m);
            maximum = qMax(maximum, qMax(a.value(m), b.value(m)));
            mois << fr.standaloneMonthName(m + 1, QLocale::ShortFormat);
        }
        auto *series = new QBarSeries;
        series->append(setA);
        series->append(setB);
        auto *chart = new QChart;
        chart->addSeries(series);
        chart->setTitle(titre);
        QFont police = chart->titleFont();
        police.setPointSize(10);
        police.setBold(true);
        chart->setTitleFont(police);
        chart->setTitleBrush(QColor("#0F6F74"));
        auto *axeMois = new QBarCategoryAxis;
        axeMois->append(mois);
        chart->addAxis(axeMois, Qt::AlignBottom);
        series->attachAxis(axeMois);
        auto *axeDt = new QValueAxis;
        axeDt->setRange(0, maximum > 0 ? maximum * 1.15 : 100);
        axeDt->setLabelFormat("%.0f");
        axeDt->setTitleText("DT");
        chart->addAxis(axeDt, Qt::AlignLeft);
        series->attachAxis(axeDt);
        chart->legend()->setAlignment(Qt::AlignBottom);
        chart->setAnimationOptions(QChart::SeriesAnimations);
        chart->setBackgroundRoundness(14);
        auto *vue = new QChartView(chart);
        vue->setRenderHint(QPainter::Antialiasing);
    vue->setFrameShape(QFrame::NoFrame);
        vue->setMinimumHeight(260);
        return vue;
    };
    auto page = [](QWidget *haut, QWidget *grille, QWidget *bas) {
        auto *w = new QWidget;
        auto *v = new QVBoxLayout(w);
        v->setContentsMargins(0, 12, 0, 0);
        v->setSpacing(12);
        if (haut) v->addWidget(haut);
        v->addWidget(grille);
        if (bas) v->addWidget(bas, 1);
        return w;
    };
    auto grille2x2 = [](const QList<QFrame *> &cartes) {
        auto *w = new QWidget;
        auto *g = new QGridLayout(w);
        g->setContentsMargins(0, 0, 0, 0);
        g->setSpacing(14);
        for (int i = 0; i < cartes.size(); ++i) g->addWidget(cartes[i], i / 2, i % 2);
        return w;
    };
    auto parMois = [&ventes](int an, double TotalVentes::*valeur) {
        QList<double> l;
        for (const TotalVentes &t : ventes.parMois(an)) l << t.*valeur;
        return l;
    };
    const QList<double> caAnnee = parMois(annee, &TotalVentes::ca), caAvant = parMois(annee - 1, &TotalVentes::ca);
    const QList<double> achatAnnee = parMois(annee, &TotalVentes::achat), achatAvant = parMois(annee - 1, &TotalVentes::achat);
    auto jusquAujourdhui = [&](QList<double> l) {          // les mois à venir restent vides
        for (int m = aujourdhui.month(); m < 12; ++m) l[m] = 0;
        return l;
    };
    auto plurielCmd = [](int n) { return QString("%1 commande%2").arg(n).arg(n > 1 ? "s" : ""); };

    auto *onglets = new QTabWidget;

    // ========== 1) CHIFFRE D'AFFAIRES ==========
    {
        QList<QFrame *> cartes;
        for (const PeriodeCA &p : periodes) {
            double pct = 0;
            const bool comparable = p.evolution(&pct);
            QString t, fond, couleur;
            badge(comparable, pct, true, " %", p.ca > 0, t, fond, couleur);
            cartes << carte(p, dtAccueil(p.ca), plurielCmd(p.nb), t, fond, couleur,
                            QString("%1 : %2 (%3)").arg(p.nomPrecedent, dtAccueil(p.caPrec), plurielCmd(p.nbPrec)));
        }
        onglets->addTab(page(nullptr, grille2x2(cartes),
                             graphique(QString("Chiffre d'affaires par mois : %1 comparé à %2").arg(annee).arg(annee - 1),
                                       QString::number(annee - 1), caAvant, "#C4ECE2",
                                       QString::number(annee), jusquAujourdhui(caAnnee), "#13878A")),
                        "Chiffre d'affaires");
    }

    // ========== 2) CHIFFRE D'ACHATS ==========
    {
        const int sansPrix = ventes.total().sansPrix;
        auto *note = new QLabel(
            sansPrix > 0
                ? QString("<span style='color:#B4432F;font-weight:bold'>%1 ligne(s) de commande ont des articles sans prix "
                          "d'achat</span> : elles ne sont pas comptées. Saisissez les prix dans l'onglet "
                          "« Prix d'achat des articles ».").arg(sansPrix)
                : QString("Coût d'achat des pièces vendues : paquets × pièces par paquet × prix d'achat d'une pièce "
                          "(onglet « Prix d'achat des articles »)."));
        note->setTextFormat(Qt::RichText);
        note->setWordWrap(true);
        QList<QFrame *> cartes;
        for (const PeriodeCA &p : periodes) {
            const bool comparable = p.achatPrec > 0;
            const double pct = comparable ? (p.achat - p.achatPrec) * 100.0 / p.achatPrec : 0;
            QString t, fond, couleur;
            badge(comparable, pct, false, " %", p.achat > 0, t, fond, couleur);   // une hausse des achats coûte
            cartes << carte(p, dtAccueil(p.achat),
                            p.sansPrix > 0 ? QString("%1 · %2 ligne(s) sans prix d'achat").arg(plurielCmd(p.nb)).arg(p.sansPrix)
                                           : plurielCmd(p.nb),
                            t, fond, couleur, QString("%1 : %2").arg(p.nomPrecedent, dtAccueil(p.achatPrec)));
        }
        onglets->addTab(page(note, grille2x2(cartes),
                             graphique(QString("Chiffre d'achats par mois : %1 comparé à %2").arg(annee).arg(annee - 1),
                                       QString::number(annee - 1), achatAvant, "#F4C29F",
                                       QString::number(annee), jusquAujourdhui(achatAnnee), "#E2712B")),
                        "Chiffre d'achats");
    }

    // ========== 3) TAUX DE BÉNÉFICE ==========
    {
        auto *note = new QLabel("Taux de bénéfice = (chiffre d'affaires − chiffre d'achats) ÷ chiffre d'affaires. "
                                "L'évolution est donnée en points (pts) par rapport à la période précédente.");
        note->setWordWrap(true);
        QList<QFrame *> cartes;
        for (const PeriodeCA &p : periodes) {
            double taux = 0, tauxAvant = 0;
            const bool aTaux = p.taux(&taux), aAvant = p.tauxPrec(&tauxAvant);
            QString t, fond, couleur;
            badge(aTaux && aAvant, taux - tauxAvant, true, " pts", aTaux, t, fond, couleur);
            cartes << carte(p, aTaux ? pourcent(taux) : QString("—"),
                            QString("Bénéfice %1  (CA %2 − achats %3)")
                                .arg(dtAccueil(p.benefice()), dtAccueil(p.ca), dtAccueil(p.achat)),
                            t, fond, couleur,
                            QString("%1 : %2 · bénéfice %3").arg(p.nomPrecedent, aAvant ? pourcent(tauxAvant) : QString("—"),
                                                                dtAccueil(p.beneficePrec())));
        }
        onglets->addTab(page(note, grille2x2(cartes),
                             graphique(QString("%1 : chiffre d'affaires et achats par mois (l'écart = bénéfice)").arg(annee),
                                       "Chiffre d'affaires", jusquAujourdhui(caAnnee), "#13878A",
                                       "Chiffre d'achats", jusquAujourdhui(achatAnnee), "#E2712B")),
                        "Taux de bénéfice");
    }

    // ========== 4) PRIX D'ACHAT DES ARTICLES ==========
    {
        const QList<PrixAchatProduit> produits = Accueil::prixAchat();
        auto *w = new QWidget;
        auto *v = new QVBoxLayout(w);
        v->setContentsMargins(0, 12, 0, 0);
        auto *aide = new QLabel("Prix payé au fournisseur pour <b>une pièce</b> de chaque article. "
                                "Laissez 0 si vous ne le connaissez pas encore.");
        aide->setTextFormat(Qt::RichText);
        v->addWidget(aide);
        auto *table = new QTableWidget(produits.size(), 4);
        table->setHorizontalHeaderLabels({"Article", "Prix de vente (pièce)", "Prix d'achat (pièce)", "Marge"});
        table->verticalHeader()->hide();
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->setSelectionMode(QAbstractItemView::NoSelection);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        QList<QDoubleSpinBox *> champs;
        for (int r = 0; r < produits.size(); ++r) {
            const PrixAchatProduit &p = produits[r];
            table->setItem(r, 0, new QTableWidgetItem(p.nom));
            auto *vente = new QTableWidgetItem(dtAccueil(p.prixVente));
            vente->setTextAlignment(Qt::AlignCenter);
            table->setItem(r, 1, vente);
            auto *champ = new QDoubleSpinBox;
            champ->setRange(0, 100000);
            champ->setDecimals(3);
            champ->setSuffix(" DT");
            champ->setValue(qMax(0.0, p.prixAchat));
            table->setCellWidget(r, 2, champ);
            champs << champ;
            auto *marge = new QTableWidgetItem;
            marge->setTextAlignment(Qt::AlignCenter);
            table->setItem(r, 3, marge);
            auto majMarge = [=, &fr]() {
                const double achat = champ->value();
                if (achat <= 0 || p.prixVente <= 0) {
                    marge->setText(achat <= 0 ? QString("prix d'achat à saisir") : QString("—"));
                    marge->setForeground(QColor("#B4432F"));
                    return;
                }
                const double taux = (p.prixVente - achat) * 100.0 / p.prixVente;
                marge->setText(fr.toString(taux, 'f', 1) + " %");
                marge->setForeground(taux >= 0 ? QColor("#13878A") : QColor("#B4432F"));
            };
            majMarge();
            connect(champ, &QDoubleSpinBox::valueChanged, table, majMarge);
        }
        v->addWidget(table, 1);
        auto *enregistrer = new QPushButton("Enregistrer les prix d'achat");
        enregistrer->setCursor(Qt::PointingHandCursor);
        connect(enregistrer, &QPushButton::clicked, &fenetre, [&, produits, champs] {
            int erreurs = 0;
            for (int r = 0; r < produits.size(); ++r) {
                const double prix = champs[r]->value() > 0 ? champs[r]->value() : -1;   // 0 = pas de prix
                if (prix == produits[r].prixAchat || (prix < 0 && produits[r].prixAchat < 0)) continue;
                if (!Accueil::enregistrerPrixAchat(produits[r].id, prix)) ++erreurs;
            }
            if (erreurs)
                Fenetre::warning(&fenetre, "Prix d'achat", QString("%1 prix n'ont pas pu être enregistrés.").arg(erreurs));
            relancer = true;                   // les chiffres sont recalculés avec les nouveaux prix
            fenetre.accept();
        });
        v->addWidget(enregistrer, 0, Qt::AlignRight);
        onglets->addTab(w, "Prix d'achat des articles");
    }

    onglets->setCurrentIndex(qBound(0, onglet, onglets->count() - 1));
    racine->addWidget(onglets, 1);

    // ---- bas : totaux + fermer ----
    const TotalVentes tout = ventes.total();
    auto *bas = new QHBoxLayout;
    const double tauxTotal = tout.ca > 0 ? (tout.ca - tout.achat) * 100.0 / tout.ca : 0;
    auto *total = new QLabel(QString("Depuis le début : CA <b>%1</b> · achats <b>%2</b> · bénéfice <b>%3</b> (%4)")
                                 .arg(dtAccueil(tout.ca), dtAccueil(tout.achat),
                                      dtAccueil(tout.ca - tout.achat), pourcent(tauxTotal)));
    total->setTextFormat(Qt::RichText);
    bas->addWidget(total);
    bas->addStretch();
    auto *fermer = new QPushButton("Fermer");
    fermer->setCursor(Qt::PointingHandCursor);
    connect(fermer, &QPushButton::clicked, &fenetre, &QDialog::accept);
    bas->addWidget(fermer);
    racine->addLayout(bas);
    fenetre.exec();

    if (relancer) {
        actualiserAccueil();                   // cartes de l'accueil à jour
        afficherChiffreAffaires(3);
    }
}

//  TABLEAU DE BORD ANIMÉ (remplace l'ancien contenu de la page Accueil, garde le fond d'origine)
//  Mélange du style du site Dar el San3aa et du tableau de bord « chiffres » :
//    - bandeau de grands mots en italique qui défile (points orange) ;
//    - héros sarcelle : date / heure en direct, « Bonjour, nom. » qui glisse (trait orange sous le nom),
//      points à surveiller, puces cochées, étincelles, fils, vagues ;
//      à droite le « Pouls de l'atelier » : 3 anneaux qui se remplissent (commandes livrées,
//      articles en stock, machines en marche) avec tête lumineuse, halo qui respire, pointillés qui tournent ;
//    - 6 tuiles colorées (employés, produits, commandes, CA, achats, bénéfice) : chiffre qui monte,
//      grande icône qui flotte, reflet qui passe ;
//    - chiffre d'affaires 14 jours / 12 mois : barres qui poussent en vague, courbe, moyenne, bulle au survol ;
//    - mur de notes « à faire » (murnotes.h) : machines à réparer, entretiens, livraisons, articles à
//      fabriquer, fournisseurs. On détache une note et on la jette dans le panier quand c'est fait ;
//    - panneau sarcelle « Votre progression ».
//  Les animations s'arrêtent quand la page est cachée. Seules les notes mènent vers un autre module
//  (un clic ouvre la fiche concernée).
namespace {

const QColor SARCELLE_FONCE("#0F6F74"), SARCELLE("#0F6F74"), SARCELLE_HEROS("#0F6F74"), ORANGE_APP("#E2712B"),
    PECHE_ACCUEIL("#E2712B"), TEXTE_DOUX_ACCUEIL("#4B6461");

const char *const STYLE_TABLEAU = R"(
QFrame#tableauAccueil { background:transparent; border:none; font-family:'DS Manrope'; }
QLabel { background:transparent; }
QFrame#carteGlobale { background:rgba(255,255,255,0.97); border:none; border-radius:30px; }
QFrame#panneauSombre { border:none; border-radius:28px;
    background:#0F6F74; }
QLabel[class="surTitre"] { color:#B9561A; font-size:11px; font-weight:800; letter-spacing:2px; }
QLabel[class="surTitreClair"] { color:#E2712B; font-size:11px; font-weight:800; letter-spacing:2px; }
QLabel[class="titreSite"] { color:#13878A; font-family:'DS Playfair'; font-size:24px; font-weight:800; }
QLabel[class="titreSiteClair"] { color:white; font-family:'DS Playfair'; font-size:22px; font-weight:800; }
QLabel#dateJour { color:#4B6461; font-size:13px; }
QFrame[class="carteI"] { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:22px; }
QFrame[class="carteII"] { background:#0F6F74; border:none; border-radius:22px; }
QFrame[class="carteIII"] { background:#FBEADB; border:1px solid #F4C29F; border-radius:22px; }
QFrame[class="tuilePeche"] { background:#FBEADB; border:1px solid #F4C29F; border-radius:22px; }
QFrame[class="progression"] { background:white; border:none; border-radius:20px; }
QLabel[class="titreProg"] { color:#13878A; font-size:13px; font-weight:800; }
QLabel[class="montantProg"] { color:#13878A; font-size:14px; font-weight:800; }
QLabel[class="infoProg"] { color:#4B6461; font-size:11px; }
QProgressBar { background:#F3EDE3; border:none; border-radius:4px; max-height:8px; min-height:8px; }
QProgressBar::chunk { border-radius:4px;
    background:#E2712B; }
QFrame[class="basculeFond"] { background:#F3EDE3; border:none; border-radius:16px; }
QPushButton[class="bascule"] { background:transparent; color:#4B6461; border:none; border-radius:12px;
    padding:5px 14px; font-size:11px; font-weight:700; }
QPushButton[class="bascule"]:hover { color:#13878A; }
QPushButton[class="bascule"]:checked { background:#0F6F74; color:white; }
QScrollBar:vertical { background:transparent; width:10px; margin:2px; }
QScrollBar::handle:vertical { background:rgba(0,107,112,0.35); border-radius:4px; min-height:30px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
)";

QString compact(double v)                          // 21078 -> « 21,1k »
{
    const QLocale fr(QLocale::French);
    if (qAbs(v) >= 1000000) return fr.toString(v / 1000000.0, 'f', 1) + "M";
    if (qAbs(v) >= 1000) return fr.toString(v / 1000.0, 'f', 1) + "k";
    return fr.toString(v, 'f', 0);
}

// Titre du site : « debut » en gras sarcelle + « accent » en italique (Georgia) + « fin »
QString titreHtml(const QString &debut, const QString &accent, const QString &fin, const QString &couleurAccent)
{
    return QString("%1<span style=\"font-family:'DS Playfair'; font-style:italic; font-weight:500; color:%2;\">%3</span>%4")
        .arg(debut.toHtmlEscaped(), couleurAccent, accent.toHtmlEscaped(), fin.toHtmlEscaped());
}

QWidget *enteteSection(const QString &surTitre, const QString &debut, const QString &accent, const QString &fin,
                       bool clair = false)
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(4);
    auto *s = new QLabel(surTitre.toUpper());
    s->setProperty("class", clair ? "surTitreClair" : "surTitre");
    auto *t = new QLabel(titreHtml(debut, accent, fin, clair ? "#E2712B" : "#0F6F74"));
    t->setTextFormat(Qt::RichText);
    t->setProperty("class", clair ? "titreSiteClair" : "titreSite");
    v->addWidget(s);
    v->addWidget(t);
    return w;
}

// ---------- bandeau du site : grands mots en italique qui défilent, séparés par des points orange ----------
class RubanMots : public QWidget
{
public:
    explicit RubanMots(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedHeight(56);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        m_minuteur.setInterval(30);
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] { if (!animationVue(this)) return; m_decalage += 1.0; update(); });
    }
    void setMots(const QStringList &mots) { m_mots = mots; update(); }

protected:
    void showEvent(QShowEvent *) override { m_minuteur.start(); }
    void hideEvent(QHideEvent *) override { m_minuteur.stop(); }
    void paintEvent(QPaintEvent *) override
    {
        if (m_mots.isEmpty()) return;
        QPainter p(this);
        p.setLayoutDirection(Qt::LeftToRight);   // places calculées de gauche à droite, même en arabe
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        QFont f("DS Manrope");
        f.setPixelSize(12);
        f.setWeight(QFont::DemiBold);
        f.setCapitalization(QFont::AllUppercase);
        f.setLetterSpacing(QFont::AbsoluteSpacing, 2.6);
        const QFontMetricsF m(f);
        const qreal ecart = 20, rayon = 5;
        qreal longueur = 0;
        QStringList mots;                         // ruban dans la langue de l'application
        for (const QString &s : m_mots) mots << Langue::tr(s);
        for (const QString &s : mots) longueur += m.horizontalAdvance(s) + ecart * 2 + rayon * 2;
        const qreal debut = -std::fmod(m_decalage, longueur);
        const qreal y = height() / 2.0 + m.ascent() / 2.0 - 3;
        p.setFont(f);
        for (qreal base = debut; base < width(); base += longueur) {
            qreal x = base;
            for (const QString &s : mots) {
                p.setPen(ModeSombre::texte(QColor("#4B6461")));
                p.drawText(QPointF(x, y), s);
                x += m.horizontalAdvance(s) + ecart;
                {   // étoile à 8 branches entre les mots (motif de la carte de visite)
                    const QPointF c(x + rayon, height() / 2.0);
                    QPointF v[8];
                    for (int k = 0; k < 8; ++k)
                        v[k] = c + QPointF(rayon * std::cos(M_PI / 4 * k + M_PI / 8), rayon * std::sin(M_PI / 4 * k + M_PI / 8));
                    QPainterPath et;
                    int i = 0;
                    et.moveTo(v[0]);
                    for (int n = 0; n < 8; ++n) { i = (i + 3) % 8; et.lineTo(v[i]); }
                    p.setBrush(Qt::NoBrush);
                    p.setPen(QPen(ORANGE_APP, 1.1));
                    p.drawPath(et);
                }
                x += rayon * 2 + ecart;
            }
        }
        // fondu sur les bords
        QLinearGradient g(0, 0, width(), 0);
        const QColor bord = ModeSombre::fond(QColor(255, 253, 248));   // v45 : même fondu en mode sombre
        auto avecAlpha = [&](int a) { QColor c = bord; c.setAlpha(a); return c; };
        g.setColorAt(0, avecAlpha(250));
        g.setColorAt(0.06, avecAlpha(0));
        g.setColorAt(0.94, avecAlpha(0));
        g.setColorAt(1, avecAlpha(250));
        p.fillRect(rect(), g);
        QPen couture(ModeSombre::bordure(QColor("#DCD2C1")), 1.2, Qt::CustomDashLine, Qt::FlatCap);   // points de couture
        couture.setDashPattern({5, 4});
        p.setPen(couture);
        p.drawLine(QPointF(0, 6.5), QPointF(width(), 6.5));
        p.drawLine(QPointF(0, height() - 6.5), QPointF(width(), height() - 6.5));
    }

private:
    QTimer m_minuteur;
    qreal m_decalage = 0;
    QStringList m_mots;
};

// ---------- survol : la carte se soulève (comme « .lift » sur le site) ----------
class SurvolCarte : public QObject
{
public:
    explicit SurvolCarte(QWidget *carte) : QObject(carte) { carte->installEventFilter(this); }

protected:
    bool eventFilter(QObject *objet, QEvent *e) override
    {
        auto *w = static_cast<QWidget *>(objet);
        if (e->type() == QEvent::Enter && !qobject_cast<QGraphicsOpacityEffect *>(w->graphicsEffect())) {
            auto *ombre = new QGraphicsDropShadowEffect(w);
            ombre->setBlurRadius(44);
            ombre->setOffset(0, 16);
            ombre->setColor(QColor(10, 79, 84, 85));
            w->setGraphicsEffect(ombre);
        } else if (e->type() == QEvent::Leave && qobject_cast<QGraphicsDropShadowEffect *>(w->graphicsEffect())) {
            w->setGraphicsEffect(nullptr);
        }
        return QObject::eventFilter(objet, e);
    }
};

// ---------- animations d'entrée ----------
void apparaitre(QWidget *w, int delai)
{
    auto *effet = new QGraphicsOpacityEffect(w);
    effet->setOpacity(0.0);
    w->setGraphicsEffect(effet);
    auto *anim = new QPropertyAnimation(effet, "opacity", effet);
    anim->setDuration(700);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    QPointer<QWidget> pw(w);
    QPointer<QGraphicsOpacityEffect> pe(effet);
    QObject::connect(anim, &QPropertyAnimation::finished, w, [pw, pe] {
        if (pw && pe && pw->graphicsEffect() == pe) pw->setGraphicsEffect(nullptr);
    });
    QTimer::singleShot(delai, effet, [anim] { anim->start(); });
}

void compter(QLabel *l, double cible, const std::function<QString(double)> &format, int delai = 0)
{
    for (QVariantAnimation *ancienne : l->findChildren<QVariantAnimation *>(QString(), Qt::FindDirectChildrenOnly))
        delete ancienne;
    l->setText(format(0));
    auto *anim = new QVariantAnimation(l);
    anim->setStartValue(0.0);
    anim->setEndValue(cible);
    anim->setDuration(1300);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(anim, &QVariantAnimation::valueChanged, l, [l, format](const QVariant &v) {
        l->setText(format(v.toDouble()));
    });
    QTimer::singleShot(delai, anim, [anim] { anim->start(QAbstractAnimation::DeleteWhenStopped); });
}

void remplir(QProgressBar *b, int cible, int delai)
{
    b->setValue(0);
    auto *anim = new QPropertyAnimation(b, "value", b);
    anim->setDuration(1100);
    anim->setStartValue(0);
    anim->setEndValue(qBound(0, cible, b->maximum()));
    anim->setEasingCurve(QEasingCurve::OutCubic);
    QTimer::singleShot(delai, anim, [anim] { anim->start(QAbstractAnimation::DeleteWhenStopped); });
}

QPixmap iconeTeinte(const QString &chemin, int taille, const QColor &couleur, qreal dpr)
{
    QPixmap source = QPixmap(chemin).scaled(QSize(taille, taille) * dpr, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QPixmap teinte(source.size());
    teinte.fill(Qt::transparent);
    QPainter p(&teinte);
    p.drawPixmap(0, 0, source);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(teinte.rect(), couleur);
    p.end();
    teinte.setDevicePixelRatio(dpr);
    return teinte;
}

void viderTableau(QLayout *l)
{
    while (QLayoutItem *it = l->takeAt(0)) {
        if (QWidget *w = it->widget())
            w->deleteLater();
        else if (QLayout *sous = it->layout())
            viderTableau(sous);
        delete it;
    }
}

qreal adoucir(qreal x)                            // 0..1 -> 0..1, départ rapide puis freinage (OutCubic)
{
    x = qBound(0.0, x, 1.0);
    return 1 - std::pow(1 - x, 3);
}

// ---------- héros : sarcelle foncé, date en direct, « Bonjour, nom. », pouls de l'atelier (3 anneaux) ----------
class HerosAtelier : public QWidget
{
public:
    struct Anneau
    {
        QString titre;
        int n = 0, total = 0;
        QColor couleur;
    };

    explicit HerosAtelier(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(256);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        m_horloge.start();
        m_minuteur.setInterval(33);
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] {
            // l'arrivée des anneaux va jusqu'au bout, même si « Ma liste à faire » s'ouvre par-dessus
            if (animationVue(this) || (isVisible() && m_horloge.elapsed() - m_debut < 3500)) update();
        });
    }
    void setDonnees(const QString &nom, const QString &sousTitre, const QStringList &puces, const QList<Anneau> &anneaux)
    {
        m_nom = nom;
        m_sousTitre = sousTitre;
        m_puces = puces;
        m_anneaux = anneaux;
        update();
    }
    void rejouer() { m_debut = m_horloge.elapsed(); }

protected:
    void showEvent(QShowEvent *) override { m_minuteur.start(); }
    void hideEvent(QHideEvent *) override { m_minuteur.stop(); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setLayoutDirection(Qt::LeftToRight);   // places calculées de gauche à droite, même en arabe
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        const qreal t = m_horloge.elapsed() / 1000.0;
        const qreal ms = m_horloge.elapsed() - m_debut;          // temps depuis l'actualisation
        const qreal W = width(), H = height();

        // ---- fond : dégradé + halo qui se promène ----
        QPainterPath forme;
        forme.addRoundedRect(QRectF(rect()), 26, 26);
        QLinearGradient fond(0, 0, W, H);
        fond.setColorAt(0, QColor("#0F6F74"));
        fond.setColorAt(0.55, SARCELLE_HEROS);
        fond.setColorAt(1, QColor("#13878A"));
        p.fillPath(forme, fond);
        {   // motif d'étoiles de la carte de visite, en parallaxe avec le curseur (effet de profondeur)
            const QPointF souris = mapFromGlobal(QCursor::pos());
            const QPointF d = rect().contains(souris.toPoint()) ? (souris - QPointF(W / 2, H / 2)) * -0.035 : QPointF();
            m_parallaxe += (d - m_parallaxe) * 0.12;
            p.save();
            p.setClipPath(forme);
            const qreal pas = 72;
            // rapidité : le motif est dessiné une seule fois dans une image, puis seulement déplacé
            const qreal dpr = devicePixelRatioF();
            if (m_motif.isNull() || m_motif.width() != qCeil((W + 2 * pas) * dpr) || m_motif.height() != qCeil((H + 2 * pas) * dpr)) {
                m_motif = QPixmap(qCeil((W + 2 * pas) * dpr), qCeil((H + 2 * pas) * dpr));
                m_motif.setDevicePixelRatio(dpr);
                m_motif.fill(Qt::transparent);
                QPainter m(&m_motif);
                m.setRenderHint(QPainter::Antialiasing);
                QPainterPath chemin;
                for (qreal cy = 0; cy < H + 2 * pas + pas; cy += pas)
                    for (qreal cx = 0; cx < W + 2 * pas + pas; cx += pas) {
                        Design::fleurEmboitee(chemin, QPointF(cx, cy), pas * 0.37);
                        Design::fleurEmboitee(chemin, QPointF(cx + pas / 2, cy + pas / 2), pas * 0.37);
                    }
                QLinearGradient voile(0, 0, W + 2 * pas, 0);   // le motif s'efface sous le texte, apparaît à droite
                voile.setColorAt(0, QColor(196, 236, 226, 6));
                voile.setColorAt(1, QColor(196, 236, 226, 34));
                m.setPen(QPen(QBrush(voile), 1));
                m.setBrush(Qt::NoBrush);
                m.drawPath(chemin);
            }
            const qreal ox = std::fmod(m_parallaxe.x() + t * 3.0, pas), oy = std::fmod(m_parallaxe.y(), pas);
            p.drawPixmap(QPointF(-pas + ox, -pas + oy), m_motif);
            p.restore();
        }
        p.setClipPath(forme);
        QRadialGradient halo(QPointF(W * 0.62 + 90 * std::sin(t * 0.35), H * 0.15 + 30 * std::cos(t * 0.5)), H * 1.3);
        halo.setColorAt(0, QColor(143, 217, 214, 75));
        halo.setColorAt(1, QColor(143, 217, 214, 0));
        p.fillRect(rect(), halo);
        QRadialGradient halo2(QPointF(W * 0.15, H * 1.1), H);
        halo2.setColorAt(0, QColor(255, 117, 31, 50 + int(20 * std::sin(t * 1.1))));
        halo2.setColorAt(1, QColor(255, 117, 31, 0));
        p.fillRect(rect(), halo2);

        // ---- étincelles qui montent ----
        p.setPen(Qt::NoPen);
        for (int i = 0; i < 34; ++i) {
            const qreal graine = std::fmod(i * 0.6180339 + 0.13, 1.0);
            const qreal vitesse = 14 + (i % 5) * 7;
            const qreal y = H + 10 - std::fmod(t * vitesse + graine * (H + 20) * 3, H + 20);
            const qreal x = graine * W + 10 * std::sin(t * 0.8 + i);
            const qreal vie = qBound(0.0, y / H, 1.0);
            QColor c = (i % 3 == 0) ? QColor(255, 178, 127) : QColor(143, 217, 214);
            c.setAlphaF(0.15 + 0.55 * vie * (0.5 + 0.5 * std::sin(t * 3 + i)));
            p.setBrush(c);
            p.drawEllipse(QPointF(x, y), 1.2 + (i % 3) * 0.7, 1.2 + (i % 3) * 0.7);
        }

        // ---- placement : texte à gauche, panneau « pouls » à droite ----
        const qreal lPanneau = qBound(330.0, W * 0.42, 500.0);
        const QRectF panneau(W - lPanneau - 22, 22, lPanneau, H - 56);
        const qreal x0 = 34;

        // ---- fils qui se dessinent (derrière le panneau) ----
        const qreal a = adoucir(ms / 3200.0);
        auto fil = [&](const QPainterPath &chemin, const QColor &c, qreal ep) {
            QPolygonF pts;
            const int n = 220;
            for (int i = 0; i <= int(n * a); ++i) pts << chemin.pointAtPercent(double(i) / n);
            p.setPen(QPen(c, ep, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            p.drawPolyline(pts);
        };
        const qreal x0f = panneau.left() - 140, lf = W - x0f;
        QPainterPath c1;
        c1.moveTo(x0f - 60, H + 10);
        c1.cubicTo(x0f, H * 0.5, x0f + lf * 0.2, H * 1.05, x0f + lf * 0.4, H * 0.6);
        c1.cubicTo(x0f + lf * 0.6, H * 0.18, x0f + lf * 0.8, H * 0.1, W + 20, H * 0.3);
        QPainterPath c2;
        c2.moveTo(x0f - 10, H + 10);
        c2.cubicTo(x0f + 40, H * 0.3, x0f + lf * 0.35, H * 0.65, x0f + lf * 0.55, H * 0.3);
        c2.cubicTo(x0f + lf * 0.72, H * 0.05, x0f + lf * 0.88, H * 0.25, W + 20, H * 0.12);
        p.save();                                   // les fils passent derrière le panneau, pas sur les anneaux
        QPainterPath horsPanneau;
        horsPanneau.addRect(QRectF(rect()));
        QPainterPath trou;
        trou.addRoundedRect(panneau.adjusted(-4, -4, 4, 4), 24, 24);
        p.setClipPath(forme.intersected(horsPanneau.subtracted(trou)));
        fil(c1, QColor(255, 117, 31, 150), 2.5);
        fil(c2, QColor(143, 217, 214, 120), 1.5);
        p.restore();

        // ---- vagues ----
        auto vague = [&](qreal base, qreal amp, qreal lg, qreal vit, const QColor &c) {
            QPainterPath v;
            v.moveTo(0, H);
            for (qreal x = 0; x <= W + 8; x += 8) v.lineTo(x, base + amp * std::sin(x / lg + t * vit));
            v.lineTo(W, H);
            v.closeSubpath();
            p.fillPath(v, c);
        };
        vague(H - 28, 7, 95, 1.0, QColor(255, 255, 255, 16));
        vague(H - 18, 5, 70, -1.5, QColor(143, 217, 214, 40));
        vague(H - 9, 4, 52, 2.1, QColor(255, 117, 31, 60));

        // ---- pastille date / heure en direct, point qui bat ----
        const QLocale fr = Langue::arabe() ? QLocale(QLocale::Arabic, QLocale::Tunisia)
                                           : QLocale(Langue::anglais() ? QLocale::English : QLocale::French);
        QString quand = fr.toString(QDateTime::currentDateTime(), "dddd d MMMM · HH:mm");
        if (!quand.isEmpty()) quand[0] = quand[0].toUpper();
        QFont fPastille("Segoe UI", 9, QFont::DemiBold);
        p.setFont(fPastille);
        const QRectF rPastille(x0, 24, QFontMetricsF(fPastille).horizontalAdvance(quand) + 48, 30);
        p.setPen(QPen(QColor(255, 255, 255, 60), 1));
        p.setBrush(QColor(255, 255, 255, 26));
        p.drawRoundedRect(rPastille, 15, 15);
        const QPointF centrePoint(x0 + 17, rPastille.center().y());
        const qreal onde = std::fmod(t, 1.6) / 1.6;                // onde qui s'élargit autour du point
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 117, 31, int(150 * (1 - onde))));
        p.drawEllipse(centrePoint, 4 + 9 * onde, 4 + 9 * onde);
        p.setBrush(ORANGE_APP);
        p.drawEllipse(centrePoint, 4, 4);
        p.setPen(Qt::white);
        p.drawText(rPastille.adjusted(30, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, quand);

        // ---- « Bonjour, nom. » : glisse depuis la gauche ----
        const qreal eT = adoucir((ms - 150) / 900.0);
        const QString salut = Langue::tr(QTime::currentTime().hour() >= 18 ? "Bonsoir" : "Bonjour") + ", ";
        QFont fTitre("Segoe UI", 27, QFont::ExtraBold);
        QFont fNom("Georgia", 28);
        fNom.setItalic(true);
        const qreal yT = 106;
        p.save();
        p.setOpacity(eT);
        p.translate(-40 * (1 - eT), 0);
        p.setFont(fTitre);
        p.setPen(Qt::white);
        p.drawText(QPointF(x0, yT), salut);
        qreal x = x0 + QFontMetricsF(fTitre).horizontalAdvance(salut);
        p.setFont(fNom);
        p.setPen(PECHE_ACCUEIL);
        p.drawText(QPointF(x, yT), m_nom);
        const qreal lNom = QFontMetricsF(fNom).horizontalAdvance(m_nom);
        // trait orange sous le nom, qui se trace
        const qreal eTrait = adoucir((ms - 700) / 800.0);
        if (eTrait > 0) {
            QPainterPath trait;
            trait.moveTo(x, yT + 10);
            trait.cubicTo(x + lNom * 0.3, yT + 15, x + lNom * 0.7, yT + 5, x + lNom, yT + 11);
            QPolygonF pts;
            for (int i = 0; i <= int(60 * eTrait); ++i) pts << trait.pointAtPercent(i / 60.0);
            p.setPen(QPen(ORANGE_APP, 3, Qt::SolidLine, Qt::RoundCap));
            p.drawPolyline(pts);
        }
        p.setFont(fTitre);
        p.setPen(Qt::white);
        p.drawText(QPointF(x + lNom + 2, yT), ".");
        p.restore();

        // ---- sous-titre puis puces, l'un après l'autre ----
        const qreal lTexte = qMax(220.0, panneau.left() - x0 - 24);
        p.save();
        p.setOpacity(adoucir((ms - 450) / 700.0));
        p.setFont(QFont("DS Manrope", 11, QFont::DemiBold));
        p.setPen(QColor("#E4EFEA"));
        p.drawText(QRectF(x0, yT + 20, lTexte, 24), Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetricsF(p.font()).elidedText(Langue::tr(m_sousTitre), Qt::ElideRight, lTexte));
        p.restore();
        qreal xp = x0, yP = yT + 66;
        const QFont fPuce("Segoe UI", 10);
        for (int i = 0; i < m_puces.size(); ++i) {
            const QString puce = Langue::tr(m_puces[i]);
            const qreal lPuce = 18 + QFontMetricsF(fPuce).horizontalAdvance(puce);
            if (xp > x0 && xp + lPuce > x0 + lTexte) { xp = x0; yP += 24; }
            const qreal e = adoucir((ms - 650 - i * 160) / 600.0);
            p.save();
            p.setOpacity(e);
            p.translate(0, 8 * (1 - e));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 178, 127, 50));
            p.drawEllipse(QPointF(xp + 6, yP - 5), 8, 8);
            p.setFont(QFont("DS Manrope", 9, QFont::Bold));
            p.setPen(PECHE_ACCUEIL);
            p.drawText(QRectF(xp - 2, yP - 13, 16, 16), Qt::AlignCenter, "✓");
            p.setFont(fPuce);
            p.setPen(QColor("#C4ECE2"));
            p.drawText(QPointF(xp + 20, yP), puce);
            p.restore();
            xp += lPuce + 30;
        }

        // ---- panneau vitré « Pouls de l'atelier » ----
        const qreal eP = adoucir((ms - 250) / 800.0);
        p.save();
        p.setOpacity(eP);
        p.translate(30 * (1 - eP), 0);
        p.setPen(QPen(QColor(255, 255, 255, 45), 1));
        p.setBrush(QColor(255, 255, 255, 20));
        p.drawRoundedRect(panneau, 22, 22);
        QFont fSur("Segoe UI", 8, QFont::Bold);
        fSur.setLetterSpacing(QFont::AbsoluteSpacing, Langue::arabe() ? 0 : 1.6);   // les lettres arabes restent liées
        p.setFont(fSur);
        p.setPen(PECHE_ACCUEIL);
        Langue::drawText(p, QRectF(panneau.left() + 20, panneau.top() + 12, panneau.width() - 40, 20),
                   Qt::AlignLeft | Qt::AlignVCenter, "POULS DE LA BOUTIQUE");
        // « EN DIRECT » qui clignote
        QColor vert("#5AA29B");
        vert.setAlphaF(0.4 + 0.6 * std::abs(std::sin(t * 2.4)));
        p.setPen(Qt::NoPen);
        p.setBrush(vert);
        p.drawEllipse(QPointF(panneau.right() - 88, panneau.top() + 22), 3.5, 3.5);
        p.setPen(QColor(255, 255, 255, 190));
        Langue::drawText(p, QRectF(panneau.right() - 80, panneau.top() + 12, 70, 20), Qt::AlignLeft | Qt::AlignVCenter, "EN DIRECT");

        const int n = m_anneaux.size();
        const qreal lCase = panneau.width() / qMax(1, n);
        const qreal r = qMin(lCase * 0.33, (panneau.height() - 92) / 2.0);
        const qreal yC = panneau.top() + 44 + r + 4;
        for (int i = 0; i < n; ++i) {
            const Anneau &an = m_anneaux[i];
            const QPointF c(panneau.left() + lCase * (i + 0.5), yC);
            const qreal part = an.total > 0 ? qBound(0.0, double(an.n) / an.total, 1.0) : 0.0;
            const qreal e = adoucir((ms - 500 - i * 260) / 1500.0);
            const qreal balayage = 360.0 * part * e;
            // halo qui respire
            QRadialGradient respire(c, r * 1.5);
            QColor h = an.couleur;
            h.setAlpha(int(40 + 30 * std::sin(t * 1.8 + i)));
            respire.setColorAt(0.55, h);
            respire.setColorAt(1, QColor(h.red(), h.green(), h.blue(), 0));
            p.setPen(Qt::NoPen);
            p.setBrush(respire);
            p.drawEllipse(c, r * 1.5, r * 1.5);
            // anneau pointillé qui tourne autour
            QPen pointille(QColor(255, 255, 255, 70), 1.2, Qt::DashLine, Qt::RoundCap);
            pointille.setDashPattern({2, 5});
            p.setPen(pointille);
            p.setBrush(Qt::NoBrush);
            p.save();
            p.translate(c);
            p.rotate((i % 2 ? -1 : 1) * t * 25);
            p.drawEllipse(QPointF(0, 0), r + 10, r + 10);
            p.restore();
            // piste + progression
            const QRectF rr(c.x() - r, c.y() - r, 2 * r, 2 * r);
            p.setPen(QPen(QColor(255, 255, 255, 35), 9, Qt::SolidLine, Qt::RoundCap));
            p.drawEllipse(rr);
            if (balayage > 0.5) {
                p.setPen(QPen(an.couleur, 9, Qt::SolidLine, Qt::RoundCap));
                p.drawArc(rr, 90 * 16, -int(balayage * 16));
                p.setPen(QPen(QColor(255, 255, 255, 90), 2.5, Qt::SolidLine, Qt::RoundCap));
                p.drawArc(rr.adjusted(2, 2, -2, -2), 90 * 16, -int(balayage * 16));
                // tête lumineuse au bout de l'arc
                const qreal ang = qDegreesToRadians(90.0 - balayage);
                const QPointF tete(c.x() + r * std::cos(ang), c.y() - r * std::sin(ang));
                QRadialGradient lueur(tete, 11);
                lueur.setColorAt(0, QColor(255, 255, 255, int(200 + 55 * std::sin(t * 4 + i))));
                lueur.setColorAt(1, QColor(255, 255, 255, 0));
                p.setPen(Qt::NoPen);
                p.setBrush(lueur);
                p.drawEllipse(tete, 11, 11);
            }
            // pourcentage qui compte + n / total
            p.setPen(Qt::white);
            p.setFont(QFont("DS Manrope", r > 40 ? 15 : 12, QFont::ExtraBold));
            p.drawText(QRectF(c.x() - r, c.y() - r * 0.55, 2 * r, r * 0.8), Qt::AlignCenter,
                       an.total > 0 ? QString("%1 %").arg(qRound(part * 100 * e)) : QString("—"));
            p.setPen(QColor(255, 255, 255, 170));
            p.setFont(QFont("DS Manrope", 8));
            p.drawText(QRectF(c.x() - r, c.y() + r * 0.18, 2 * r, r * 0.45), Qt::AlignCenter,
                       QString("%1 / %2").arg(an.n).arg(an.total));
            p.setPen(QColor("#E4EFEA"));
            p.setFont(QFont("DS Manrope", 9, QFont::Bold));
            Langue::drawText(p, QRectF(c.x() - lCase / 2 + 6, c.y() + r + 14, lCase - 12, 34),
                       Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, an.titre);
        }
        p.restore();
    }

private:
    QPointF m_parallaxe;   // relief : décalage du motif selon le curseur
    QPixmap m_motif;       // motif d'étoiles déjà dessiné (rapidité)
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
    qint64 m_debut = 0;
    QString m_nom, m_sousTitre;
    QStringList m_puces;
    QList<Anneau> m_anneaux;
};

// ---------- tuile colorée (6 chiffres clés) : le chiffre monte, grande icône qui flotte, reflet qui passe ----------
class TuileKpi : public QWidget
{
public:
    TuileKpi(const QString &titre, const QString &icone, const QColor &couleur, bool texteSombre, int rang,
             QWidget *parent = nullptr)
        : QWidget(parent), m_titre(titre), m_couleur(couleur), m_sombre(texteSombre), m_rang(rang)
    {
        setMinimumSize(150, 132);
        setFixedHeight(132);
        m_icone = iconeTeinte(icone, 70, rang == 0 ? QColor("#C4ECE2") : QColor("#13878A"), 2.0);
        m_horloge.start();
        m_minuteur.setInterval(16);
        // rapidité : on ne redessine en continu que pendant le survol (et le retour au repos)
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] {
            if (!m_survol && m_force < 0.004) { m_force = 0; m_incl = QPointF(0.5, 0.5); m_minuteur.stop(); }
            update();
        });
        m_anim.setDuration(1500);
        m_anim.setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(&m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_valeur = v.toDouble();
            update();
        });
    }
    void setValeur(double cible, const std::function<QString(double)> &format, const QString &detail, bool hausse,
                   int delai)
    {
        m_cible = cible;
        m_format = format;
        m_detail = detail;
        m_hausse = hausse;
        m_valeur = 0;
        m_anim.stop();
        m_anim.setStartValue(0.0);
        m_anim.setEndValue(cible);
        QTimer::singleShot(delai, this, [this] { m_anim.start(); });
        update();
    }

protected:
    void hideEvent(QHideEvent *) override { m_survol = false; m_force = 0; m_minuteur.stop(); }
    void enterEvent(QEnterEvent *) override { m_survol = true; setMouseTracking(true); m_minuteur.start(); }
    void leaveEvent(QEvent *) override { m_survol = false; }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        m_souris = QPointF(qBound(0.0, e->position().x() / qMax(1, width()), 1.0),
                           qBound(0.0, e->position().y() / qMax(1, height()), 1.0));
    }
    // Carte « Atelier » : papier, chiffre en Playfair, fil orange qui avance avec le chiffre.
    // Relief 3D : la carte s'incline vers le curseur (vraie perspective), un reflet suit la souris.
    void paintEvent(QPaintEvent *) override
    {
        // inclinaison : ressort doux vers la position du curseur
        const QPointF cible = m_survol ? m_souris : QPointF(0.5, 0.5);
        m_incl += (cible - m_incl) * 0.16;
        m_force += ((m_survol ? 1.0 : 0.0) - m_force) * 0.16;

        const qreal W = width(), H = height();
        const qreal dpr = devicePixelRatioF();
        QPixmap carte(qCeil(W * dpr), qCeil(H * dpr));
        carte.setDevicePixelRatio(dpr);
        carte.fill(Qt::transparent);
        {
            QPainter p(&carte);
            p.setRenderHint(QPainter::Antialiasing);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.setRenderHint(QPainter::TextAntialiasing);
            const QRectF r = QRectF(0, 0, W, H).adjusted(6, 4, -6, -6);
            QPainterPath forme;
            forme.addRoundedRect(r, 18, 18);
            const bool fonce = m_rang == 0;   // la première carte en pétrole (comme le verso de la carte de visite)
            // v45 : couleurs du mode sombre (ModeSombre) pour les cartes claires
            const QColor fond = fonce ? QColor("#13878A") : ModeSombre::fond(QColor("#FFFDF8"));
            const QColor encre = fonce ? QColor("#FFFDF8") : ModeSombre::texte(QColor("#16363A"));
            const QColor doux = fonce ? QColor(196, 236, 226, 190) : ModeSombre::texte(QColor("#4B6461"));
            p.fillPath(forme, fond);
            p.setClipPath(forme);
            if (fonce) motifEtoilesAccueil(p, r, QColor(196, 236, 226, 26));
            // reflet qui suit la souris
            if (m_force > 0.02) {
                const QPointF c(r.left() + m_incl.x() * r.width(), r.top() + m_incl.y() * r.height());
                QRadialGradient g(c, r.width() * 0.9);
                g.setColorAt(0, QColor(255, 253, 248, int((fonce ? 40 : 120) * m_force)));
                g.setColorAt(1, QColor(255, 253, 248, 0));
                p.fillRect(r, g);
            }
            // icône au trait, discrète, à droite
            p.save();
            p.setOpacity(fonce ? 0.30 : 0.16 + 0.10 * m_force);
            p.drawPixmap(QRectF(r.right() - 66, r.center().y() - 26, 52, 52), m_icone, QRectF(m_icone.rect()));
            p.restore();
            // pastille de couleur du module + titre
            p.setPen(Qt::NoPen);
            p.setBrush(m_couleur == QColor("#0F6F74") && fonce ? QColor("#E2712B") : m_couleur);
            p.drawEllipse(QPointF(r.left() + 22, r.top() + 24), 3.5, 3.5);
            QFont fTitre("DS Manrope");
            fTitre.setPixelSize(11);
            fTitre.setWeight(QFont::Bold);
            fTitre.setLetterSpacing(QFont::AbsoluteSpacing, Langue::arabe() ? 0 : 1.6);
            p.setFont(fTitre);
            p.setPen(doux);
            p.drawText(QRectF(r.left() + 32, r.top() + 14, r.width() - 50, 20), Qt::AlignLeft | Qt::AlignVCenter,
                       Langue::tr(m_titre).toUpper());
            // chiffre en Playfair (rétrécit s'il est trop large)
            const QString val = m_format ? m_format(m_valeur) : QString("—");
            int taille = 34;
            QFont fVal("DS Playfair");
            fVal.setWeight(QFont::Bold);
            fVal.setPixelSize(taille);
            while (taille > 16 && QFontMetricsF(fVal).horizontalAdvance(val) > r.width() - 100) fVal.setPixelSize(--taille);
            p.setFont(fVal);
            p.setPen(encre);
            p.drawText(QRectF(r.left() + 18, r.top() + 34, r.width() - 36, 46), Qt::AlignLeft | Qt::AlignVCenter, val);
            // le fil : pointillés de couture, la partie orange avance avec le chiffre
            const qreal avance = m_cible > 0 ? qBound(0.0, m_valeur / m_cible, 1.0) : 1.0;
            const qreal y = r.top() + 86, x0 = r.left() + 18, lg = 90;
            QPen pointilles(fonce ? QColor(196, 236, 226, 90) : ModeSombre::bordure(QColor("#DCD2C1")), 1.4, Qt::CustomDashLine, Qt::FlatCap);
            pointilles.setDashPattern({3, 3});
            p.setPen(pointilles);
            p.drawLine(QPointF(x0, y), QPointF(x0 + lg, y));
            p.setPen(QPen(QColor("#E2712B"), 2.2, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(x0, y), QPointF(x0 + lg * avance, y));
            // détail
            QFont fDet("DS Manrope");
            fDet.setPixelSize(12);
            fDet.setWeight(QFont::DemiBold);
            p.setFont(fDet);
            p.setPen(doux);
            const QString det = (m_hausse ? QStringLiteral("↗ ") : QString()) + Langue::tr(m_detail);
            p.drawText(QRectF(x0, y + 6, r.width() - 36, 22), Qt::AlignLeft | Qt::AlignVCenter,
                       QFontMetricsF(fDet).elidedText(det, Qt::ElideRight, r.width() - 36));
            p.setClipping(false);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(fonce ? QColor(15, 111, 116) : ModeSombre::bordure(QColor("#EAE2D5")), 1));
            p.drawPath(forme);
        }
        // dessin final : la carte inclinée en perspective
        QPainter p(this);
        p.setLayoutDirection(Qt::LeftToRight);   // places calculées de gauche à droite, même en arabe
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        if (m_force < 0.004) { p.drawPixmap(QPointF(0, 0), carte); return; }   // au repos : pas de perspective
        const qreal ax = (m_incl.y() - 0.5) * -8.0 * m_force;   // haut / bas
        const qreal ay = (m_incl.x() - 0.5) * 10.0 * m_force;   // gauche / droite
        QTransform tr;
        tr.translate(W / 2, H / 2);
        tr.rotate(ax, Qt::XAxis);
        tr.rotate(ay, Qt::YAxis);
        tr.scale(1 - 0.015 * m_force, 1 - 0.015 * m_force);
        tr.translate(-W / 2, -H / 2);
        p.setTransform(tr);
        p.drawPixmap(QPointF(0, 0), carte);
    }

    static void motifEtoilesAccueil(QPainter &p, const QRectF &r, const QColor &c)
    {
        const qreal pas = 54;
        QPainterPath chemin;
        for (qreal cy = r.top(); cy < r.bottom() + pas; cy += pas)
            for (qreal cx = r.left(); cx < r.right() + pas; cx += pas) {
                Design::fleurEmboitee(chemin, QPointF(cx, cy), pas * 0.37);
                Design::fleurEmboitee(chemin, QPointF(cx + pas / 2, cy + pas / 2), pas * 0.37);
            }
        p.save();
        p.setPen(QPen(c, 1));
        p.setBrush(Qt::NoBrush);
        p.drawPath(chemin);
        p.restore();
    }

private:
    QString m_titre, m_detail;
    QColor m_couleur;
    bool m_sombre = false, m_hausse = false, m_survol = false;
    int m_rang = 0;
    QPixmap m_icone;
    QPointF m_souris{0.5, 0.5}, m_incl{0.5, 0.5};   // relief 3D : position du curseur, inclinaison actuelle
    qreal m_force = 0;
    double m_valeur = 0, m_cible = 0;
    std::function<QString(double)> m_format;
    QVariantAnimation m_anim;
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
};

// ---------- graphique du chiffre d'affaires : barres qui poussent en vague, courbe, moyenne, bulle au survol ----------
class GraphCA : public QWidget
{
public:
    explicit GraphCA(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(250);
        setMouseTracking(true);
        m_horloge.start();
        m_minuteur.setInterval(33);
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] { if (animationVue(this)) update(); });
    }
    void setDonnees(const QList<double> &valeurs, const QStringList &etiquettes, const QStringList &bulles)
    {
        m_val = valeurs;
        m_etiq = etiquettes;
        m_bulles = bulles;
        m_survol = -1;
        m_debut = m_horloge.elapsed();
        update();
    }

protected:
    void showEvent(QShowEvent *) override { m_minuteur.start(); }
    void hideEvent(QHideEvent *) override { m_minuteur.stop(); }
    void leaveEvent(QEvent *) override { m_survol = -1; }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const QRectF z = zone();
        const int n = m_val.size();
        if (n == 0 || !z.contains(e->position())) { m_survol = -1; return; }
        m_survol = qBound(0, int((e->position().x() - z.left()) / (z.width() / n)), n - 1);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setLayoutDirection(Qt::LeftToRight);   // places calculées de gauche à droite, même en arabe
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        const qreal t = m_horloge.elapsed() / 1000.0;
        const qreal ms = m_horloge.elapsed() - m_debut;
        const QRectF z = zone();
        const int n = m_val.size();
        double maxi = 0, somme = 0;
        int iMax = -1;
        for (int i = 0; i < n; ++i) {
            somme += m_val[i];
            if (m_val[i] > maxi) { maxi = m_val[i]; iMax = i; }
        }
        // échelle « ronde » : 1, 2, 2.5, 5 x 10^k
        double pas = 1;
        if (maxi > 0) {
            const double brut = maxi / 4.0;
            const double puissance = std::pow(10.0, std::floor(std::log10(brut)));
            for (double m : {1.0, 2.0, 2.5, 5.0, 10.0})
                if (m * puissance >= brut) { pas = m * puissance; break; }
        }
        const double haut = pas * 4;

        // grille + valeurs
        p.setFont(QFont("DS Manrope", 8));
        for (int k = 0; k <= 4; ++k) {
            const qreal y = z.bottom() - z.height() * k / 4.0;
            QPen grille(QColor(10, 79, 84, k == 0 ? 60 : 25), 1, k == 0 ? Qt::SolidLine : Qt::DashLine);
            p.setPen(grille);
            p.drawLine(QPointF(z.left(), y), QPointF(z.right(), y));
            p.setPen(TEXTE_DOUX_ACCUEIL);
            p.drawText(QRectF(0, y - 9, z.left() - 8, 18), Qt::AlignRight | Qt::AlignVCenter, compact(pas * k));
        }
        if (n == 0 || maxi <= 0) {
            p.setPen(TEXTE_DOUX_ACCUEIL);
            p.setFont(QFont("DS Manrope", 10));
            Langue::drawText(p, z, Qt::AlignCenter, "Pas encore de vente sur cette période");
            return;
        }

        const qreal slot = z.width() / n, lBarre = qMin(slot * 0.56, 46.0);
        QList<QPointF> sommets;
        for (int i = 0; i < n; ++i) {
            const qreal e = adoucir((ms - i * 55) / 750.0);
            const qreal h = z.height() * m_val[i] / haut * e;
            const QRectF barre(z.left() + slot * i + (slot - lBarre) / 2, z.bottom() - h, lBarre, h);
            sommets << QPointF(barre.center().x(), barre.top());
            if (h < 0.5) continue;
            QLinearGradient g(barre.topLeft(), barre.bottomLeft());
            if (i == m_survol || i == iMax) {
                g.setColorAt(0, ORANGE_APP);
                g.setColorAt(1, PECHE_ACCUEIL);
            } else {
                g.setColorAt(0, QColor("#0F6F74"));
                g.setColorAt(1, QColor("#1DA19F"));
            }
            const qreal rayon = qMin(7.0, lBarre / 2);
            QPainterPath forme;
            forme.addRoundedRect(barre.adjusted(0, 0, 0, rayon), rayon, rayon);
            p.save();
            p.setClipRect(QRectF(z.left(), z.top() - 40, z.width(), z.height() + 40));
            p.fillPath(forme, g);
            p.restore();
            if (i == n - 1) {                       // période en cours : contour qui pulse
                QColor c = ORANGE_APP;
                c.setAlphaF(0.25 + 0.5 * std::abs(std::sin(t * 2.2)));
                p.setPen(QPen(c, 2));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(barre.adjusted(-3, -3, 3, 0), rayon + 2, rayon + 2);
            }
        }

        // courbe lissée qui suit le haut des barres
        if (sommets.size() > 1) {
            QPainterPath courbe(sommets.first());
            for (int i = 1; i < sommets.size(); ++i) {
                const QPointF a = sommets[i - 1], b = sommets[i];
                const qreal dx = (b.x() - a.x()) / 2;
                courbe.cubicTo(a + QPointF(dx, 0), b - QPointF(dx, 0), b);
            }
            p.setPen(QPen(QColor(255, 117, 31, 140), 2, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            p.drawPath(courbe);
            p.setPen(QPen(Qt::white, 2));
            p.setBrush(ORANGE_APP);
            for (const QPointF &s : sommets) p.drawEllipse(s, 3, 3);
        }

        // ligne de la moyenne, tracée de gauche à droite
        const double moyenne = somme / n;
        const qreal eM = adoucir((ms - 600) / 900.0);
        const qreal yM = z.bottom() - z.height() * moyenne / haut;
        p.setPen(QPen(QColor(194, 80, 10, 170), 1.4, Qt::DashLine));
        p.drawLine(QPointF(z.left(), yM), QPointF(z.left() + z.width() * eM, yM));
        if (eM > 0.95) {
            const QString lib = "moy. " + compact(moyenne);
            p.setFont(QFont("DS Manrope", 8, QFont::Bold));
            const qreal lLib = QFontMetricsF(p.font()).horizontalAdvance(lib) + 14;
            const QRectF r(z.right() - lLib, yM - 22, lLib, 18);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#FBEADB"));
            p.drawRoundedRect(r, 9, 9);
            p.setPen(QColor("#B9561A"));
            p.drawText(r, Qt::AlignCenter, lib);
        }

        // étiquettes du bas
        p.setFont(QFont("DS Manrope", 8));
        for (int i = 0; i < n && i < m_etiq.size(); ++i) {
            p.setPen(i == m_survol ? QColor(ORANGE_APP) : QColor(TEXTE_DOUX_ACCUEIL));
            p.drawText(QRectF(z.left() + slot * i, z.bottom() + 6, slot, 18), Qt::AlignCenter, m_etiq[i]);
        }

        // bulle au survol
        if (m_survol >= 0 && m_survol < sommets.size()) {
            const QPointF s = sommets[m_survol];
            const QString l1 = m_survol < m_bulles.size() ? m_bulles[m_survol] : QString();
            const QString l2 = QLocale(QLocale::French).toString(m_val[m_survol], 'f', 0) + " DT";
            const QFont f1("Segoe UI", 8), f2("Segoe UI", 10, QFont::Bold);
            const qreal lB = qMax(QFontMetricsF(f1).horizontalAdvance(l1), QFontMetricsF(f2).horizontalAdvance(l2)) + 24;
            QRectF b(s.x() - lB / 2, s.y() - 54, lB, 42);
            if (b.left() < 0) b.moveLeft(0);
            if (b.right() > width()) b.moveRight(width());
            if (b.top() < 0) b.moveTop(0);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(10, 79, 84, 235));
            p.drawRoundedRect(b, 10, 10);
            p.setPen(QColor("#C4ECE2"));
            p.setFont(f1);
            p.drawText(b.adjusted(0, 4, 0, -20), Qt::AlignCenter, l1);
            p.setPen(Qt::white);
            p.setFont(f2);
            p.drawText(b.adjusted(0, 18, 0, -3), Qt::AlignCenter, l2);
        }
    }

private:
    QRectF zone() const { return QRectF(48, 30, width() - 58, height() - 58); }
    QList<double> m_val;
    QStringList m_etiq, m_bulles;
    int m_survol = -1;
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
    qint64 m_debut = 0;
};

struct CarteProgression
{
    QFrame *cadre = nullptr;
    QLabel *titre = nullptr, *montant = nullptr, *info = nullptr, *badge = nullptr;
    QProgressBar *barre = nullptr;
};

// Les éléments qui changent à chaque actualisation (une seule fenêtre principale)
struct ElementsTableau
{
    RubanMots *ruban = nullptr;
    HerosAtelier *heros = nullptr;
    TuileKpi *kpi[6] = {};
    QGridLayout *grilleKpi = nullptr;
    QBoxLayout *ligneGraph = nullptr;   // graphique et progression : côte à côte, ou l'une sous l'autre si étroit
    int colonnesKpi = 0;
    GraphCA *graph = nullptr;
    QPushButton *bouton14 = nullptr, *bouton12 = nullptr;
    QLabel *totalCA = nullptr, *infoCA = nullptr;
    QList<double> ca14, ca12;
    QStringList etiq14, etiq12, bulles14, bulles12;
    MurNotes *mur = nullptr;                       // notes « à faire »
    QLabel *infoMur = nullptr;
    QLabel *titreClients = nullptr;
    QHBoxLayout *lyAvatars = nullptr;
    CarteProgression prog[3];
    QList<QWidget *> cartes;                       // apparaissent l'une après l'autre
};
ElementsTableau T;

QFrame *cadreClasse(const char *classe)
{
    auto *f = new QFrame;
    f->setProperty("class", classe);
    return f;
}

// 6 tuiles sur une ligne quand il y a de la place, sinon 3 x 2
void placerTuiles(int largeur)
{
    const QBoxLayout::Direction sens = largeur >= 1250 ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
    if (T.ligneGraph && T.ligneGraph->direction() != sens) T.ligneGraph->setDirection(sens);
    const int colonnes = largeur >= 1250 ? 6 : 3;
    if (colonnes == T.colonnesKpi) return;
    T.colonnesKpi = colonnes;
    for (TuileKpi *k : T.kpi) T.grilleKpi->removeWidget(k);
    for (int i = 0; i < 6; ++i) T.grilleKpi->addWidget(T.kpi[i], i / colonnes, i % colonnes);
    for (int c = 0; c < 6; ++c) T.grilleKpi->setColumnStretch(c, c < colonnes ? 1 : 0);
}

class SuiviLargeur : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Resize) placerTuiles(static_cast<QWidget *>(o)->width());
        return QObject::eventFilter(o, e);
    }
};

// Les barres du graphique : 14 derniers jours ou 12 mois de l'année
void montrerCA(bool mois)
{
    const QLocale fr(QLocale::French);
    const QList<double> &v = mois ? T.ca12 : T.ca14;
    double total = 0;
    for (double x : v) total += x;
    T.graph->setDonnees(v, mois ? T.etiq12 : T.etiq14, mois ? T.bulles12 : T.bulles14);
    compter(T.totalCA, total, [fr](double x) { return fr.toString(x, 'f', 0) + " DT"; });
    T.infoCA->setText(mois ? QString("de janvier à décembre %1").arg(QDate::currentDate().year())
                           : QString("sur les 14 derniers jours"));
}

} // namespace

void MainWindow::construireTableauAccueil()
{
    ui->bgFondAcc->lower();

    auto *tableau = new QFrame;
    tableau->setObjectName("tableauAccueil");
    tableau->setStyleSheet(STYLE_TABLEAU);
    auto *defile = new QScrollArea(ui->pageAccueil);
    defile->setFrameShape(QFrame::NoFrame);
    defile->setWidgetResizable(true);
    defile->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    defile->setStyleSheet("QScrollArea{background:transparent;border:none;}");
    defile->viewport()->setAutoFillBackground(false);
    defile->setWidget(tableau);
    m_tableauAccueil = defile;
    auto *marge = new QVBoxLayout(tableau);
    marge->setContentsMargins(28, 22, 28, 26);
    T.cartes.clear();
    const qreal dpr = devicePixelRatioF();

    auto *globale = new QFrame;
    globale->setObjectName("carteGlobale");
    marge->addWidget(globale, 1);
    auto *v = new QVBoxLayout(globale);
    v->setContentsMargins(28, 16, 28, 26);
    v->setSpacing(18);

    // ---- bandeau de mots + héros ----
    T.ruban = new RubanMots;
    v->addWidget(T.ruban);
    T.cartes << T.ruban;
    T.heros = new HerosAtelier;
    v->addWidget(T.heros);
    T.cartes << T.heros;

    // ---- 6 tuiles colorées ----
    T.grilleKpi = new QGridLayout;
    T.grilleKpi->setHorizontalSpacing(14);
    T.grilleKpi->setVerticalSpacing(14);
    T.colonnesKpi = 0;
    const struct { const char *titre, *icone, *couleur; bool sombre; } tuiles[6] = {
        {"Employés", ":/icons/n_employes.png", "#0F6F74", false},
        {"Produits", ":/icons/n_produits.png", "#1DA19F", false},
        {"Commandes", ":/icons/n_commandes.png", "#E2712B", false},
        {"Chiffre d'affaires", ":/icons/e_trend.png", "#0F6F74", false},
        {"Chiffre d'achats", ":/icons/e_box.png", "#1DA19F", false},
        {"Taux de bénéfice", ":/icons/chart_donut.png", "#E2712B", true}};
    for (int i = 0; i < 6; ++i) {
        T.kpi[i] = new TuileKpi(tuiles[i].titre, tuiles[i].icone, QColor(tuiles[i].couleur), tuiles[i].sombre, i);
        new SurvolCarte(T.kpi[i]);
        T.cartes << T.kpi[i];
    }
    placerTuiles(1920);
    tableau->installEventFilter(new SuiviLargeur(tableau));
    v->addLayout(T.grilleKpi);

    // ---- mur de notes « à faire » (pas de SurvolCarte ni d'opacité animée : les notes bougent déjà) ----
    QFrame *carteMur = cadreClasse("carteI");
    auto *vMur = new QVBoxLayout(carteMur);
    vMur->setContentsMargins(24, 18, 24, 22);
    vMur->setSpacing(12);
    auto *hautMur = new QHBoxLayout;
    hautMur->addWidget(enteteSection("02 — À faire", "Ce qu'il reste ", "à faire", "."), 0, Qt::AlignTop);
    hautMur->addStretch();
    auto *nouvelle = new QPushButton("+ Nouvelle note");
    nouvelle->setCursor(Qt::PointingHandCursor);
    nouvelle->setToolTip("Écrire une note à soi et l'épingler au mur");
    nouvelle->setStyleSheet("QPushButton{background:#E2712B;color:white;border:none;border-radius:12px;padding:0 20px;"
                            "min-height:38px;font-size:13px;font-weight:700;}"
                            "QPushButton:hover{background:#C95F1F;}");
    hautMur->addWidget(nouvelle, 0, Qt::AlignTop);
    vMur->addLayout(hautMur);
    T.infoMur = new QLabel;
    T.infoMur->setStyleSheet("color:#4B6461;font-size:13px;");
    vMur->addWidget(T.infoMur);
    T.mur = new MurNotes;
    vMur->addWidget(T.mur);
    T.mur->compte = [](int total, int urgentes) {
        T.infoMur->setText(total == 0 ? QString("Rien à faire pour le moment.")
                           : urgentes > 0
                               ? QString("%1 note(s), dont %2 urgente(s). Attrapez une note et lancez-la quand c'est fait.")
                                     .arg(total).arg(urgentes)
                               : QString("%1 note(s). Attrapez une note et lancez-la quand c'est fait.").arg(total));
    };
    T.mur->ouvrirFiche = [this](const NoteAFaire &n) { ouvrirFicheNote(n); };
    T.mur->mettreAJourFiche = [this](const NoteAFaire &n) { mettreAJourFicheNote(n); };
    T.mur->murVide = [this] { celebrer("Tout est fait !", "Il ne reste aucune note sur le mur."); };
    QObject::connect(nouvelle, &QPushButton::clicked, this, [] { T.mur->nouvelleNote(); });
    v->addWidget(carteMur);

    // ---- chiffre d'affaires (14 jours / 12 mois) + panneau sarcelle « Votre progression » ----
    auto *ligneGraph = new QHBoxLayout;
    T.ligneGraph = ligneGraph;
    ligneGraph->setSpacing(18);
    QFrame *carteCA = cadreClasse("carteI");
    auto *vCA = new QVBoxLayout(carteCA);
    vCA->setContentsMargins(24, 18, 22, 14);
    vCA->setSpacing(4);
    auto *hautCA = new QHBoxLayout;
    hautCA->addWidget(enteteSection("03 — Ventes", "Chiffre ", "d'affaires", "."), 0, Qt::AlignTop);
    hautCA->addStretch();
    auto *bascule = cadreClasse("basculeFond");
    auto *hB = new QHBoxLayout(bascule);
    hB->setContentsMargins(4, 4, 4, 4);
    hB->setSpacing(2);
    T.bouton14 = new QPushButton("14 jours");
    T.bouton12 = new QPushButton("12 mois");
    auto *groupe = new QButtonGroup(bascule);
    for (QPushButton *b : {T.bouton14, T.bouton12}) {
        b->setProperty("class", "bascule");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        groupe->addButton(b);
        hB->addWidget(b);
    }
    T.bouton14->setChecked(true);
    QObject::connect(T.bouton14, &QPushButton::clicked, this, [] { montrerCA(false); });
    QObject::connect(T.bouton12, &QPushButton::clicked, this, [] { montrerCA(true); });
    // achats, bénéfice et prix d'achat des articles : la fenêtre complète
    auto *detailsCA = new QPushButton("Détails");
    detailsCA->setProperty("class", "bascule");
    detailsCA->setCursor(Qt::PointingHandCursor);
    detailsCA->setToolTip("Chiffre d'affaires, achats, taux de bénéfice et prix d'achat des articles");
    QObject::connect(detailsCA, &QPushButton::clicked, this, [this] { afficherChiffreAffaires(); });
    hB->addWidget(detailsCA);
    hautCA->addWidget(bascule, 0, Qt::AlignTop);
    vCA->addLayout(hautCA);
    auto *ligneTotal = new QHBoxLayout;
    T.totalCA = new QLabel("—");
    T.totalCA->setStyleSheet("color:#13878A;font-family:'DS Playfair'; font-size:24px;font-weight:800;");
    T.infoCA = new QLabel;
    T.infoCA->setStyleSheet("color:#4B6461;font-size:12px;");
    ligneTotal->addWidget(T.totalCA);
    ligneTotal->addSpacing(10);
    ligneTotal->addWidget(T.infoCA, 0, Qt::AlignBottom);
    ligneTotal->addStretch();
    vCA->addLayout(ligneTotal);
    T.graph = new GraphCA;
    vCA->addWidget(T.graph, 1);
    new SurvolCarte(carteCA);
    T.cartes << carteCA;
    ligneGraph->addWidget(carteCA, 3);

    auto *sombre = new QFrame;
    sombre->setObjectName("panneauSombre");
    sombre->setMinimumWidth(340);
    auto *vs = new QVBoxLayout(sombre);
    vs->setContentsMargins(24, 22, 24, 22);
    vs->setSpacing(14);
    vs->addWidget(enteteSection("04 — Performance", "Votre ", "progression", ".", true));
    auto *ligneClients = new QHBoxLayout;
    T.titreClients = new QLabel;
    T.titreClients->setStyleSheet("color:white;font-size:13px;font-weight:700;");
    auto *periode = new QLabel("30 derniers jours");
    periode->setStyleSheet("color:rgba(255,255,255,0.75);font-size:11px;");
    ligneClients->addWidget(T.titreClients);
    ligneClients->addStretch();
    ligneClients->addWidget(periode);
    vs->addLayout(ligneClients);
    T.lyAvatars = new QHBoxLayout;
    T.lyAvatars->setSpacing(10);
    vs->addLayout(T.lyAvatars);
    for (int i = 0; i < 3; ++i) {
        CarteProgression &c = T.prog[i];
        c.cadre = cadreClasse("progression");
        auto *vc = new QVBoxLayout(c.cadre);
        vc->setContentsMargins(18, 14, 18, 14);
        vc->setSpacing(10);
        auto *haut = new QHBoxLayout;
        c.titre = new QLabel;
        c.titre->setProperty("class", "titreProg");
        c.titre->setMaximumWidth(230);
        c.montant = new QLabel;
        c.montant->setProperty("class", "montantProg");
        haut->addWidget(c.titre);
        haut->addStretch();
        haut->addWidget(c.montant);
        c.barre = new QProgressBar;
        c.barre->setRange(0, 1000);
        c.barre->setTextVisible(false);
        auto *bas = new QHBoxLayout;
        auto *sac = new QLabel;
        sac->setPixmap(iconeTeinte(":/icons/bag_teal.png", 14, SARCELLE, dpr));
        c.info = new QLabel;
        c.info->setProperty("class", "infoProg");
        c.badge = new QLabel;
        bas->addWidget(sac);
        bas->addWidget(c.info);
        bas->addStretch();
        bas->addWidget(c.badge);
        vc->addLayout(haut);
        vc->addWidget(c.barre);
        vc->addLayout(bas);
        new SurvolCarte(c.cadre);
        T.cartes << c.cadre;
        vs->addWidget(c.cadre);
    }
    vs->addStretch();
    ligneGraph->addWidget(sombre, 2);
    v->addLayout(ligneGraph, 1);

    defile->setGeometry(ui->pageAccueil->rect());
    defile->show();
}

void MainWindow::majTableauAccueil(const ChiffresAccueil &c)
{
    if (!m_tableauAccueil)
        return;
    const QLocale fr(QLocale::French);
    auto nombre = [fr](double v) { return fr.toString(v, 'f', 0); };
    const QDate aujourdhui = QDate::currentDate();

    // ---------- héros : salut, à surveiller, pouls de l'atelier ----------
    QString nom = ui->labelNomCompte->text().trimmed();
    if (nom.isEmpty()) nom = "Admin";
    const int machinesArret = c.machines - c.machinesOk;
    T.heros->setDonnees(
        nom,
        QString("%1 commande(s) en préparation · %2 point(s) à surveiller")
            .arg(nombre(c.enPreparation)).arg(c.stockFaible + machinesArret),
        {QString("%1 commande(s) aujourd'hui").arg(c.commandesDuJour),
         QString("%1 livraison(s) prévue(s)").arg(c.aLivrer),
         QString("%1 article(s) presque épuisé(s)").arg(c.stockFaible),
         QString("%1 machine(s) à l'arrêt").arg(machinesArret)},
        {{"Commandes livrées", c.livrees, c.commandes, QColor("#E2712B")},
         {"Produits disponibles", c.enStock, c.produits, QColor("#C4ECE2")},
         {"Machines en marche", c.machinesOk, c.machines, QColor("#E2712B")}});
    T.heros->rejouer();

    // ---------- ventes (pour le ruban et la progression) ----------
    const QList<VenteArticle> &ventes = c.ventes;
    QMap<QString, QPair<int, double>> categories;          // catégorie -> (paquets, montant)
    for (const VenteArticle &va : ventes) {
        categories[va.categorie].first += va.paquets;
        categories[va.categorie].second += va.montant;
    }
    QStringList ordreCat = categories.keys();
    std::sort(ordreCat.begin(), ordreCat.end(), [&](const QString &a, const QString &b) {
        return categories[a].second > categories[b].second;
    });
    const TotalVentes mois30 = c.jours.entre(aujourdhui.addDays(-29), aujourdhui);
    const double ca30 = mois30.ca;

    // ---------- ruban de mots ----------
    QStringList mots;
    mots << QString("%1 DT en 30 jours").arg(compact(ca30));
    if (!ventes.isEmpty()) mots << ventes.first().nom;
    for (const QString &cat : ordreCat.mid(0, 3)) mots << cat;
    mots << QString("%1 commandes").arg(nombre(c.commandes)) << QString("%1 paquets en stock").arg(nombre(c.paquetsStock));
    if (!c.meilleureBoutique.isEmpty()) mots << c.meilleureBoutique;
    mots << "Dar el San3aa";
    T.ruban->setMots(mots);

    // ---------- 6 tuiles : les chiffres montent ----------
    auto entier = [fr](double x) { return fr.toString(x, 'f', 0); };
    auto dinars = [](double x) { return compact(x) + " DT"; };
    const TotalVentes tout = c.jours.total();
    const PeriodeCA ceMois = c.jours.periodes(aujourdhui).at(2);
    const double benefice = tout.ca - tout.achat;
    const double taux = tout.ca > 0 ? benefice * 100.0 / tout.ca : 0;
    double evol = 0;
    const bool comparable = ceMois.evolution(&evol);
    T.kpi[0]->setValeur(c.employes, entier, QString("+%1 ce mois").arg(nombre(c.nouveauxEmployes)),
                        c.nouveauxEmployes > 0, 500);
    T.kpi[1]->setValeur(c.produits, entier, QString("%1 paquets en stock").arg(nombre(c.paquetsStock)), false, 620);
    T.kpi[2]->setValeur(c.commandes, entier, QString("%1 en préparation").arg(nombre(c.enPreparation)), false, 740);
    T.kpi[3]->setValeur(tout.ca, dinars,
                        comparable ? QString("%1 %2 % ce mois").arg(evol >= 0 ? "+" : "−", nombre(qAbs(evol)))
                                   : QString("%1 DT ce mois").arg(compact(ceMois.ca)),
                        comparable && evol >= 0, 860);
    T.kpi[4]->setValeur(tout.achat, dinars, QString("%1 DT ce mois").arg(compact(ceMois.achat)), false, 980);
    T.kpi[5]->setValeur(taux, [fr](double x) { return fr.toString(x, 'f', 1) + " %"; },
                        tout.sansPrix > 0 ? QString("%1 vente(s) sans prix d'achat").arg(tout.sansPrix)
                                             : QString("Bénéfice %1 DT").arg(compact(benefice)),
                        benefice > 0 && tout.sansPrix == 0, 1100);

    // ---------- chiffre d'affaires : 14 jours et 12 mois ----------
    T.ca14.clear();
    T.ca12.clear();
    for (int i = 13; i >= 0; --i) T.ca14 << c.jours.entre(aujourdhui.addDays(-i), aujourdhui.addDays(-i)).ca;
    for (const TotalVentes &t : c.jours.parMois(aujourdhui.year())) T.ca12 << t.ca;
    T.etiq14.clear();
    T.bulles14.clear();
    for (int i = 13; i >= 0; --i) {
        const QDate d = aujourdhui.addDays(-i);
        T.etiq14 << QString::number(d.day());
        QString b = fr.toString(d, "dddd d MMMM");
        if (!b.isEmpty()) b[0] = b[0].toUpper();
        T.bulles14 << b;
    }
    T.etiq12.clear();
    T.bulles12.clear();
    for (int m = 1; m <= 12; ++m) {
        QString court = fr.monthName(m, QLocale::ShortFormat);
        if (!court.isEmpty()) court[0] = court[0].toUpper();
        T.etiq12 << court.remove('.');
        QString b = fr.monthName(m) + " " + QString::number(aujourdhui.year());
        b[0] = b[0].toUpper();
        T.bulles12 << b;
    }
    montrerCA(T.bouton12->isChecked());

    // ---------- nouveaux clients ----------
    T.titreClients->setText(QString("Nouveaux clients (%1)").arg(c.nouveauxClients));
    viderTableau(T.lyAvatars);
    static const char *couleursAvatar[] = {"#E2712B", "#1DA19F", "#E2712B", "#C4ECE2"};
    for (int i = 0; i < c.derniersClients.size(); ++i) {
        const ClientRecent &r = c.derniersClients[i];
        auto *bloc = new QWidget;
        auto *vb = new QVBoxLayout(bloc);
        vb->setContentsMargins(0, 0, 0, 0);
        vb->setSpacing(4);
        const QStringList motsNom = r.nom.split(' ', Qt::SkipEmptyParts);
        QString initiales;
        for (const QString &m : motsNom.mid(0, 2)) initiales += m.left(1).toUpper();
        auto *avatar = new QLabel(initiales.isEmpty() ? "?" : initiales);
        avatar->setFixedSize(52, 52);
        avatar->setAlignment(Qt::AlignCenter);
        avatar->setStyleSheet(QString("background:%1;color:#13878A;border:3px solid rgba(255,255,255,0.9);"
                                      "border-radius:26px;font-size:15px;font-weight:800;").arg(couleursAvatar[i % 4]));
        avatar->setToolTip(r.nom + (r.ville.isEmpty() ? QString() : " · " + r.ville));
        auto *prenom = new QLabel(motsNom.isEmpty() ? r.nom : motsNom.first());
        prenom->setAlignment(Qt::AlignCenter);
        prenom->setStyleSheet("color:white;font-size:11px;");
        vb->addWidget(avatar, 0, Qt::AlignHCenter);
        vb->addWidget(prenom);
        T.lyAvatars->addWidget(bloc);
        apparaitre(bloc, 1300 + i * 150);
    }
    T.lyAvatars->addStretch();

    // ---------- votre progression ----------
    auto badge = [](QLabel *l, const QString &texte, bool bon) {
        l->setText(texte);
        l->setStyleSheet(QString("background:%1;color:%2;border-radius:9px;padding:2px 10px;font-size:11px;font-weight:bold;")
                             .arg(bon ? "#E4EFEA" : "#F6E1DA", bon ? "#13878A" : "#B4432F"));
    };
    const double caAvant = c.jours.entre(aujourdhui.addDays(-59), aujourdhui.addDays(-30)).ca;
    T.prog[0].titre->setText("Ventes · 30 derniers jours");
    T.prog[0].montant->setText(nombre(ca30) + " DT");
    T.prog[0].info->setText(QString("%1 commande(s)").arg(mois30.nb));
    const double reference = qMax(ca30, caAvant);
    remplir(T.prog[0].barre, reference > 0 ? qRound(1000 * ca30 / reference) : 0, 1400);
    if (caAvant > 0) {
        const double pct = (ca30 - caAvant) * 100.0 / caAvant;
        badge(T.prog[0].badge, QString("%1 %2 %").arg(pct >= 0 ? "↗" : "↘", nombre(qAbs(pct))), pct >= 0);
    } else {
        badge(T.prog[0].badge, ca30 > 0 ? "Nouveau" : "—", true);
    }
    double totalVentes = 0;
    for (const VenteArticle &va : ventes) totalVentes += va.montant;
    const double plusHaut = ventes.isEmpty() ? 0 : ventes.first().montant;
    const VenteArticle *cas[2] = {ventes.isEmpty() ? nullptr : &ventes.last(),
                                  ventes.isEmpty() ? nullptr : &ventes.first()};
    const QString titres[2] = {"Moins vendu", "Meilleure vente"};
    for (int k = 0; k < 2; ++k) {
        CarteProgression &cp = T.prog[k + 1];
        const VenteArticle *va = cas[k];
        cp.titre->setText(va ? QString("%1 · %2").arg(titres[k], va->nom) : titres[k]);
        cp.titre->setToolTip(cp.titre->text());
        cp.montant->setText(va ? nombre(va->montant) + " DT" : QString("—"));
        cp.info->setText(va ? QString("%1 paquet(s)").arg(va->paquets) : QString("Aucune vente"));
        remplir(cp.barre, va && plusHaut > 0 ? qRound(1000 * va->montant / plusHaut) : 0, 1550 + k * 150);
        const int part = va && totalVentes > 0 ? qRound(100 * va->montant / totalVentes) : 0;
        badge(cp.badge, QString("%1 %2 %").arg(k == 0 ? "↘" : "↗").arg(part), k == 1);
    }

    // ---------- entrée : les cartes apparaissent l'une après l'autre ----------
    for (int i = 0; i < T.cartes.size(); ++i)
        apparaitre(T.cartes[i], 80 + i * 70);
}

// relire = false : les derniers chiffres lus sont remis en scène, sans nouvelle requête (fin du rideau de connexion)
void MainWindow::actualiserAccueil(bool relire)
{
    static ChiffresAccueil chiffres;
    if (relire) chiffres = Accueil::chiffres();
    majTableauAccueil(chiffres);
    if (T.mur) T.mur->recharger(true, relire);   // les notes se piquent l'une après l'autre
}

//  Mur de notes : clic sur une note, on ouvre la vraie fiche
void MainWindow::ouvrirFicheNote(const NoteAFaire &n)
{
    const int id = n.cible.toInt();
    switch (n.genre) {
#ifdef AVEC_EQUIPEMENT
    case NoteAFaire::Reparer:
        ui->btnEquipements->click();
        if (!Droits::peut("equipement", Droits::Modifier)) break;   // couturier : la page, pas le formulaire
        QTimer::singleShot(80, this, [this, id] { modifierEquipement(id); });
        break;
    case NoteAFaire::Entretien:
        if (n.demande) {
            NotificationApp demande;               // planning d'entretien, la demande en évidence
            demande.module = "entretiens";
            demande.cible = n.cible;
            ouvrirNotification(demande);
            break;
        }
        ui->btnEquipements->click();
        QTimer::singleShot(80, this, [this] { on_btnPlanningEq_clicked(); });
        break;
#endif
    case NoteAFaire::Fournisseur: {
        NotificationApp achat;
        achat.module = "achats";
        ouvrirNotification(achat);
        break;
    }
    case NoteAFaire::Livrer:
    case NoteAFaire::Livreur:
    case NoteAFaire::Fabriquer:
        if (n.cible.startsWith("CMD-")) {
            NotificationApp commande;
            commande.module = "commandes";
            commande.cible = n.cible;
            ouvrirNotification(commande);
        } else {                                   // article presque épuisé
            ui->btnProduits->click();
            if (id > 0) QTimer::singleShot(80, this, [this, id] { detail(id); });
        }
        break;
    // seulement dans « Ma liste à faire »
    case NoteAFaire::Devis:
    case NoteAFaire::Client:
    case NoteAFaire::Encaisser: {
        NotificationApp fiche;
        fiche.module = n.genre == NoteAFaire::Devis ? "devis" : n.genre == NoteAFaire::Client ? "clients" : "commandes";
        fiche.cible = n.cible;
        ouvrirNotification(fiche);
        break;
    }
#ifdef AVEC_EMPLOYE
    case NoteAFaire::Planning:
        if (m_employe) emit m_employe->emploisDuTempsDemandees();
        break;
#endif
    default:
        break;
    }
}

//  Mur de notes : bouton du message après une note jetée. La vraie fiche est mise à jour avec les
//  mêmes fonctions (et les mêmes questions) que dans son module, puis le mur est relu.
void MainWindow::mettreAJourFicheNote(const NoteAFaire &n)
{
    QString erreur;
    switch (n.suite) {
#ifdef AVEC_EQUIPEMENT
    case NoteAFaire::MachineEnMarche:
    case NoteAFaire::NoterEntretien: {
        // noter un entretien : aussi le couturier (droits.h)
        if (!Droits::exiger(this, "equipement", n.suite == NoteAFaire::NoterEntretien ? Droits::Voir : Droits::Modifier)) return;
        const int id = n.cible.toInt();
        const QList<Equipement> machines = Equipement::lister(&erreur);
        const auto m = std::find_if(machines.cbegin(), machines.cend(), [id](const Equipement &e) { return e.id() == id; });
        if (m == machines.cend()) {
            Fenetre::warning(this, "Machine", erreur.isEmpty() ? QString("Cette machine n'existe plus.") : erreur);
            break;
        }
        if (n.suite == NoteAFaire::NoterEntretien) {
            QString resume;
            if (!noterEntretien(this, *m, QDate::currentDate(), &resume)) break;
            if (n.demande) DemandeEntretien::effacer(id);
            if (!resume.isEmpty()) Fenetre::information(this, "Entretien", resume);
            break;
        }
        if (Cadenas::actifs().contains(id)) {
            Fenetre::warning(this, "Machine sous cadenas",
                             QString("« %1 » est sous cadenas : retirez-le d'abord dans la page Équipements.").arg(m->nom()));
            break;
        }
        if (!Confirmation::confirmerAction(this, "Remettre en marche ?",
                                           QString("« %1 » passera à l'état « Fonctionnel ».").arg(m->nom()),
                                           "Remettre en marche", false))
            break;
        Equipement machine = *m;
        machine.setEtat("Fonctionnel");
        if (!machine.modifier()) Fenetre::warning(this, "Machine", machine.derniereErreur());
        break;
    }
#endif
    case NoteAFaire::AvancerCommande: {
        Commande c;
        if (!c.chercher(n.cible)) break;
        changerStatutCommande(n.cible, Commande::etapeSuivante(c.getStatut()));
        break;
    }
    case NoteAFaire::ChoisirLivreur:
        affecterLivreur(n.cible);
        break;
    case NoteAFaire::EncaisserCommande:
        encaisserCommande(n.cible);
        break;
    case NoteAFaire::MarquerFabrique:
        fabriquerCommande(n.cible);
        break;
    case NoteAFaire::LancerProduction:
        lancerProduction(n.cible.toInt());
        break;
#ifdef AVEC_FOURNISSEUR
    case NoteAFaire::AvancerAchat:
        if (m_fournisseurs) m_fournisseurs->avancerAchat(n.cible);   // mêmes questions que la page Achats
        break;
#endif
    case NoteAFaire::OuvrirAchats:
        ouvrirFicheNote(n);
        return;
    default:
        return;
    }
    if (T.mur && Droits::peut("accueil", Droits::Voir)) T.mur->recharger();
}

//  « Ma liste à faire » : après la connexion et dans le bouton « + », pour tous les postes
void MainWindow::lireMaListe()
{
    m_maListe = NotesAFaire::maListe();
}

void MainWindow::ouvrirMaListe(bool connexion)
{
    if (ui->stackApp->currentWidget() != ui->pageApp || findChild<QDialog *>("maListe")) return;
    if (connexion) {
        // rien à dire, déjà fermée pour aujourd'hui, ou une autre fenêtre est ouverte : on ne dérange pas
        if (m_maListe.isEmpty() || !NotesAFaire::ouvrirALaConnexion() || QApplication::activeModalWidget()) return;
    } else {
        lireMaListe();
    }
    QString prenom = ui->labelNomCompte->text().trimmed().section(' ', 0, 0);
    if (!prenom.isEmpty()) prenom[0] = prenom[0].toUpper();
    auto *liste = new MaListe(this, prenom, m_maListe, connexion);
    liste->setObjectName("maListe");
    auto touchee = std::make_shared<bool>(false);
    liste->ouvrirFiche = [this](const NoteAFaire &n) { ouvrirFicheNote(n); };
    liste->mettreAJourFiche = [this](const NoteAFaire &n) { mettreAJourFicheNote(n); };
    liste->change = [touchee] { *touchee = true; };
    liste->rappelsChanges = [this] { armerRappels(); };
    liste->toutFait = [this] { celebrer("Tout est fait !", "Votre liste est vide."); };
    // le mur et le nombre du bouton « + » suivent, une seule fois, à la fermeture
    connect(liste, &QDialog::finished, this, [this, touchee] {
        if (!*touchee) return;
        lireMaListe();
        if (T.mur && Droits::peut("accueil", Droits::Voir)) T.mur->recharger();
    });
    liste->open();
}

// Une seule minuterie, pour le prochain rappel ; ceux qui sont passés pendant l'absence sonnent tout de suite
void MainWindow::armerRappels()
{
    if (!m_minuterieRappel) {
        m_minuterieRappel = new QTimer(this);
        m_minuterieRappel->setSingleShot(true);
        connect(m_minuterieRappel, &QTimer::timeout, this, [this] {
            const QDateTime maintenant = QDateTime::currentDateTime();
            for (const RappelNote &r : NotesAFaire::rappels()) {
                if (r.quand > maintenant) break;
                NoteAFaire n;
                n.cle = r.cle;
                NotesAFaire::rappeler(n, QDateTime());
#ifdef AVEC_COMMANDE
                NotificationApp rappel;
                rappel.cle = "rappel:" + r.cle + ':' + r.quand.toString(Qt::ISODate);
                rappel.categorie = "commande";
                rappel.titre = "Rappel : " + r.titre;
                rappel.message = r.detail.isEmpty() ? QString("À faire maintenant") : r.detail;
                rappel.module = "rappels";
                rappel.cible = m_loginCourant;
                if (m_centreNotifs) m_centreNotifs->ajouter(rappel);
#endif
            }
            armerRappels();
        });
    }
    m_minuterieRappel->stop();
    const QList<RappelNote> rappels = NotesAFaire::rappels();
    if (rappels.isEmpty()) return;
    // au plus une heure : l'horloge de l'ordinateur a pu changer (veille)
    m_minuterieRappel->start(int(qBound(qint64(500), QDateTime::currentDateTime().msecsTo(rappels.first().quand), qint64(3600 * 1000))));
}

//  MODULE ACCUEIL - partie GRAPHIQUE : mur de notes « à faire » (voir murnotes.h)

namespace {

// ---- mesures d'une note ----
constexpr double LARGEUR = 212, HAUTEUR = 172;       // le papier
constexpr double MARGE = 30;                         // autour du papier, dans l'image : la place de l'ombre
constexpr double PLI = 20;                           // coin corné, en bas à droite
constexpr double HAUT_MUR = 34, BAS_MUR = 30, BORD_MUR = 34, ECART_L = 24, ECART_H = 30;
constexpr double LARGEUR_PANIER = 116, HAUTEUR_PANIER = 104;
constexpr double PLACE_PANIER = LARGEUR_PANIER + 44; // colonne du mur gardée pour le panier
constexpr int RANGS_REPLIES = 2;                     // au-delà : « Voir les n autres »
constexpr double VITESSE_LANCER = 850;               // px/s : en dessous, la note est reposée

struct Papier { QColor papier, encre; const char *icone; };

// Une couleur de papier par genre (les notes perso ont la leur : PAPIERS_PERSO)
const Papier &papierDuGenre(NoteAFaire::Genre g)
{
    static const Papier liste[NoteAFaire::NB_GENRES] = {
        {QColor("#F6CFC2"), QColor("#9A3421"), "cle"},          // Réparer
        {QColor("#C4ECE2"), QColor("#0F6F74"), "calendrier"},   // Entretien
        {QColor("#FBD3B1"), QColor("#9C4714"), "camion"},       // Livrer
        {QColor("#CFE1EC"), QColor("#34597A"), "utilisateur"},  // Livreur
        {QColor("#FBE59C"), QColor("#7A5600"), "ciseaux"},      // Fabriquer
        {QColor("#D3E7C9"), QColor("#356645"), "magasin"},      // Fournisseur
        {QColor("#FFFDF8"), QColor("#4B6461"), "etoile"}};      // Mes notes
    return liste[qBound(0, int(g), NoteAFaire::NB_GENRES - 1)];
}

const QList<QColor> &papiersPerso()
{
    static const QList<QColor> liste = {QColor("#FFFDF8"), QColor("#FBE59C"), QColor("#FBD3B1"), QColor("#F6CFC2"),
                                        QColor("#C4ECE2"), QColor("#CFE1EC")};
    return liste;
}

QColor couleurPapier(const NoteAFaire &n)
{
    QColor c = n.perso() ? papiersPerso().value(n.papier, papiersPerso().first()) : papierDuGenre(n.genre).papier;
    if (ModeSombre::actif()) c = QColor::fromRgbF(c.redF() * 0.9f, c.greenF() * 0.9f, c.blueF() * 0.9f);   // moins éblouissant
    return c;
}

QFont policeMur(double px, int graisse, double espacement = 0)
{
    QFont f("DS Manrope");
    f.setPixelSize(qRound(px));
    f.setWeight(QFont::Weight(graisse));
    if (espacement > 0 && !Langue::arabe()) f.setLetterSpacing(QFont::AbsoluteSpacing, espacement);   // lettres arabes liées
    return f;
}

// Texte coupé en « max » lignes, la dernière avec « … »
QStringList enLignes(const QString &texte, const QFont &f, double largeur, int max)
{
    QStringList lignes;
    QTextLayout disposition(texte, f);
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    disposition.setTextOption(option);
    disposition.beginLayout();
    while (true) {
        QTextLine l = disposition.createLine();
        if (!l.isValid()) break;
        l.setLineWidth(largeur);
        if (lignes.size() == max - 1) {
            lignes << QFontMetricsF(f).elidedText(texte.mid(l.textStart()), Qt::ElideRight, largeur);
            break;
        }
        lignes << texte.mid(l.textStart(), l.textLength()).trimmed();
    }
    disposition.endLayout();
    return lignes;
}

double ressort(double x) { return Design::sortieCubique(qBound(0.0, x, 1.0)); }

QPixmap image(const QSizeF &taille, double dpr)
{
    QPixmap px(qCeil(taille.width() * dpr), qCeil(taille.height() * dpr));
    px.setDevicePixelRatio(dpr);
    px.fill(Qt::transparent);
    return px;
}

// Le papier : bords droits en haut (collés au mur), bas à peine bombé, coin corné
QPainterPath contourPapier()
{
    const double w = LARGEUR, h = HAUTEUR;
    QPainterPath c;
    c.moveTo(0, 0);
    c.lineTo(w, 0);
    c.lineTo(w, h - PLI);
    c.lineTo(w - PLI, h);
    c.quadTo(w * 0.45, h - 2.5, 0, h);
    c.closeSubpath();
    return c;
}

// La note entière (papier, ombre, textes), dessinée une seule fois
QPixmap dessinerNote(const NoteAFaire &n, double dpr)
{
    QPixmap px = image({LARGEUR + 2 * MARGE, HAUTEUR + 2 * MARGE}, dpr);
    QPainter p(&px);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.translate(MARGE, MARGE);
    const QColor fond = couleurPapier(n);
    const Papier &style = papierDuGenre(n.genre);

    // ombre : plus marquée aux deux coins du bas, là où le papier se décolle
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 6; ++i) {
        const double e = 2.0 + i * 2.2;
        QPainterPath o;
        o.moveTo(4, HAUTEUR * 0.5);
        o.lineTo(LARGEUR - 4, HAUTEUR * 0.5);
        o.lineTo(LARGEUR + e * 0.5, HAUTEUR - PLI * 0.6 + e);
        o.quadTo(LARGEUR * 0.5, HAUTEUR - 2 + e * 0.35, -e * 0.5, HAUTEUR + e);
        o.closeSubpath();
        p.fillPath(o, QColor(20, 48, 50, 13));
    }
    p.setBrush(QColor(20, 48, 50, 16));
    p.drawRect(QRectF(-1, 1, LARGEUR + 2, HAUTEUR - PLI));

    const QPainterPath papier = contourPapier();
    p.fillPath(papier, fond);
    // bande de colle en haut, plus foncée d'un rien, comme un vrai bloc de notes
    p.save();
    p.setClipPath(papier);
    p.fillRect(QRectF(0, 0, LARGEUR, 30), QColor(20, 48, 50, 10));
    if (n.perso()) {                                  // notes perso : papier ligné
        p.setPen(QPen(QColor(20, 48, 50, 22), 1));
        for (double y = 62; y < HAUTEUR - 12; y += 21) p.drawLine(QPointF(14, y), QPointF(LARGEUR - 14, y));
    }
    p.restore();
    // coin corné : le dos du papier, plus clair, et son ombre
    QPainterPath pli;
    pli.moveTo(LARGEUR - PLI, HAUTEUR);
    pli.quadTo(LARGEUR - PLI * 0.92, HAUTEUR - PLI * 0.7, LARGEUR - PLI * 0.98, HAUTEUR - PLI * 0.98);
    pli.quadTo(LARGEUR - PLI * 0.5, HAUTEUR - PLI * 0.92, LARGEUR, HAUTEUR - PLI);
    pli.closeSubpath();
    p.fillPath(pli.translated(-1.5, -1.5), QColor(20, 48, 50, 26));
    p.fillPath(pli, fond.lighter(106));

    // ---- textes (de droite à gauche en arabe) ----
    const bool arabe = Langue::arabe();
    p.setLayoutDirection(arabe ? Qt::RightToLeft : Qt::LeftToRight);
    auto place = [arabe](double x, double y, double w, double h) {   // même place, en miroir pour l'arabe
        return QRectF(arabe ? LARGEUR - x - w : x, y, w, h);
    };
    const double x0 = 16, utile = LARGEUR - 2 * x0;
    const Qt::Alignment debut = Qt::AlignLeft | Qt::AlignVCenter, fin = Qt::AlignRight | Qt::AlignVCenter;
    const QColor encre = Design::ENCRE, doux(22, 54, 58, 205);

    Design::icone(p, n.demande ? "utilisateur" : style.icone, place(x0, 22, 15, 15), style.encre, 2.2);
    p.setPen(style.encre);
    p.setFont(policeMur(11, QFont::ExtraBold, 0.3));
    p.drawText(place(x0 + 21, 20, 100, 19), debut, Langue::tr(NotesAFaire::nomGenre(n.genre)));
    p.setFont(policeMur(11, QFont::DemiBold));
    p.setPen(doux);
    p.drawText(place(LARGEUR - x0 - 80, 20, 80, 19), fin, n.reference);

    double y = 46;
    p.setPen(encre);
    const QFont fTitre = policeMur(n.perso() ? 14.5 : 16, n.perso() ? QFont::DemiBold : QFont::ExtraBold);
    p.setFont(fTitre);
    const int lignesTitre = n.perso() ? 4 : n.detail.isEmpty() ? 3 : 2;
    const double hTitre = 21;
    for (const QString &l : enLignes(n.perso() ? n.titre : Langue::tr(n.titre), fTitre, utile, lignesTitre)) {
        p.drawText(place(x0, y, utile, hTitre), debut, l);
        y += hTitre;
    }
    if (!n.detail.isEmpty()) {
        y += 3;
        const QFont fDetail = policeMur(12, QFont::Medium);
        p.setFont(fDetail);
        p.setPen(doux);
        const int reste = qMax(1, int((HAUTEUR - 42 - y) / 16));
        for (const QString &l : enLignes(Langue::tr(n.detail), fDetail, utile, qMin(3, reste))) {
            p.drawText(place(x0, y, utile, 16), debut, l);
            y += 16;
        }
    }
    // échéance, en bas : pastille pleine quand c'est urgent
    const bool urgent = n.urgence == NoteAFaire::Urgent;
    QString quand = Langue::tr(n.quand());
    if (quand.isEmpty() && urgent) quand = Langue::tr("Urgent");
    if (!quand.isEmpty()) {
        const QFont fQuand = policeMur(11, QFont::Bold);
        const double l = QFontMetricsF(fQuand).horizontalAdvance(quand) + 34;
        const QRectF r = place(arabe ? x0 + 8 : x0, HAUTEUR - 36, qMin(l, utile - 30), 22);
        p.setPen(Qt::NoPen);
        p.setBrush(urgent ? Design::BRIQUE : QColor(255, 255, 255, 150));
        p.drawRoundedRect(r, 11, 11);
        const QColor c = urgent ? QColor(Qt::white) : encre;
        Design::icone(p, urgent ? "alerte" : "horloge", QRectF(arabe ? r.right() - 21 : r.left() + 8, r.top() + 5, 12, 12), c, 2.4);
        p.setPen(c);
        p.setFont(fQuand);
        p.drawText(arabe ? r.adjusted(8, 0, -25, 0) : r.adjusted(25, 0, -4, 0), debut, quand);
    }
    return px;
}

// Ombre d'une note tenue en l'air : large et douce
QPixmap dessinerOmbreLevee(double dpr)
{
    QPixmap px = image({LARGEUR + 80, HAUTEUR + 80}, dpr);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(15, 42, 45, 7));
    for (int i = 0; i < 12; ++i) {
        const double e = i * 2.6;
        p.drawRoundedRect(QRectF(40 - e, 40 - e, LARGEUR + 2 * e, HAUTEUR + 2 * e), 4 + e, 4 + e);
    }
    return px;
}

// Épingle de couturière à tête ronde
void dessinerEpingle(QPainter &p, const QPointF &c, const QColor &couleur, double opacite = 1.0, bool piquee = true)
{
    p.save();
    p.setOpacity(p.opacity() * opacite);
    if (piquee) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(20, 48, 50, 45));
        p.drawEllipse(c + QPointF(3, 5), 7, 5.5);
    } else {
        p.setPen(QPen(QColor("#8FA3A4"), 1.8, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(c, c + QPointF(4, 22));
    }
    p.setPen(Qt::NoPen);
    p.setBrush(couleur.darker(118));
    p.drawEllipse(c, 7.5, 7.5);
    p.setBrush(couleur);
    p.drawEllipse(c + QPointF(-0.7, -0.9), 6.4, 6.4);
    p.setBrush(QColor(255, 255, 255, 165));
    p.drawEllipse(c + QPointF(-2.6, -2.9), 1.9, 1.6);
    p.restore();
}

QColor couleurEpingle(const NoteAFaire &n)
{
    static const QColor liste[NoteAFaire::NB_GENRES] = {QColor("#B4432F"), QColor("#13878A"), QColor("#E2712B"), QColor("#4A7391"),
                                                       QColor("#D79A1E"), QColor("#3F7A58"), QColor("#E2712B")};
    return liste[int(n.genre)];
}

// Boule de papier froissé : facettes de la couleur de la note
QPixmap dessinerBoule(const QColor &papier, double dpr)
{
    const double R = 27;
    QPixmap px = image({2 * R + 8, 2 * R + 8}, dpr);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(R + 4, R + 4);
    QRandomGenerator g(papier.rgb());                // toujours la même boule pour une même couleur
    auto hasard = [&g](double a, double b) { return a + (b - a) * g.generateDouble(); };
    const int n = 11;
    QPolygonF dehors, dedans;
    for (int i = 0; i < n; ++i) {
        const double a = 2 * M_PI * i / n + hasard(-0.12, 0.12), b = a + M_PI / n;
        const double r = R * hasard(0.86, 1.0), s = R * hasard(0.36, 0.62);
        dehors << QPointF(std::cos(a) * r, std::sin(a) * r);
        dedans << QPointF(std::cos(b) * s, std::sin(b) * s);
    }
    const QPointF centre(hasard(-5, 5), hasard(-5, 5));
    auto facette = [&](const QPolygonF &poly) {
        QPointF m;
        for (const QPointF &q : poly) m += q / poly.size();
        const int clair = 100 + qRound(-(m.x() + 1.3 * m.y()) / R * 9 + hasard(-7, 7));   // lumière en haut à gauche
        const QColor c = clair >= 100 ? papier.lighter(clair) : papier.darker(200 - clair);
        p.setPen(QPen(c, 0.7));
        p.setBrush(c);
        p.drawPolygon(poly);
    };
    for (int i = 0; i < n; ++i) {
        const int j = (i + 1) % n;
        facette(QPolygonF{dehors[i], dehors[j], dedans[i]});
        facette(QPolygonF{dedans[i], dehors[j], dedans[j]});
        facette(QPolygonF{dedans[i], dedans[j], centre});
    }
    p.setPen(QPen(QColor(20, 48, 50, 40), 0.8));
    for (int i = 0; i < n; i += 2) p.drawLine(dedans[i], centre);
    return px;
}

// Panier à chutes en osier : le fond (derrière les boules) et le devant tressé
constexpr double BORD_PANIER = 22;                   // hauteur de l'ouverture (ellipse) en haut du panier
QPixmap dessinerPanier(bool devant, double dpr)
{
    const double w = LARGEUR_PANIER, h = HAUTEUR_PANIER, b = BORD_PANIER;
    QPixmap px = image({w + 20, h + 20}, dpr);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(10, 4);
    const QColor osier("#E3C79B"), osierFonce("#C9A877"), bord("#B98F5A");
    const QRectF ouverture(0, 0, w, b);
    if (!devant) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(20, 48, 50, 26));
        p.drawEllipse(QRectF(6, h - 9, w - 12, 16));
        p.setBrush(QColor("#8E6B3F"));
        p.drawEllipse(ouverture);
        p.setBrush(QColor("#7A5A33"));
        p.drawEllipse(ouverture.adjusted(6, 5, -6, 1));
        return px;
    }
    QPainterPath corps;                              // sous le bord avant de l'ouverture
    corps.moveTo(0, b / 2);
    corps.arcTo(ouverture, 180, 180);
    corps.lineTo(w - 14, h - 6);
    corps.quadTo(w / 2, h + 5, 14, h - 6);
    corps.closeSubpath();
    p.setClipPath(corps);
    p.fillPath(corps, osier);
    const int montants = 9;
    const double pasY = 10;
    int rang = 0;
    for (double y = b * 0.6; y < h + 6; y += pasY, ++rang) {   // brins tressés, un rang sur deux décalé
        const double serre = 14 * y / h, lb = (w - 2 * serre) / montants;
        for (int i = -1; i <= montants; ++i) {
            const double x = serre + (i + (rang % 2 ? 0.5 : 0.0)) * lb;
            const double creux = 9 * std::sqrt(qMax(0.0, 1 - std::pow((x + lb / 2 - w / 2) / (w / 2), 2)));
            const QRectF brin(x + 0.8, y + creux - 5, lb * 1.02, pasY - 1.2);
            p.setPen(Qt::NoPen);
            p.setBrush((i + rang) % 2 ? osierFonce : osier.lighter(106));
            p.drawRoundedRect(brin, 4, 4);
        }
    }
    p.setClipping(false);
    p.setBrush(Qt::NoBrush);                         // rebord
    p.setPen(QPen(bord, 6, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(ouverture.adjusted(1, 1, -1, 1), 180 * 16, 180 * 16);
    p.setPen(QPen(osier.lighter(108), 1.6, Qt::DashLine));
    p.drawArc(ouverture.adjusted(1, 0, -1, 0), 180 * 16, 180 * 16);
    return px;
}

} // namespace

//  La feuille transparente posée sur l'accueil : la note tenue, celles qui volent, les épingles qui
//  tombent. Affichée seulement pendant un mouvement.
class CoucheVol : public QWidget
{
public:
    explicit CoucheVol(QWidget *hote, std::function<void(QPainter &)> dessin) : QWidget(hote), m_dessin(std::move(dessin))
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        hide();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        m_dessin(p);
    }

private:
    std::function<void(QPainter &)> m_dessin;
};

//  Le mur
class ToileNotes : public QWidget
{
public:
    explicit ToileNotes(MurNotes *mur) : QWidget(mur), m_mur(mur)
    {
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setAccessibleName("Notes à faire");
        m_minuteur.setInterval(16);
        m_minuteur.setTimerType(Qt::PreciseTimer);
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] { tic(); });

        // ---- message après une note jetée ----
        m_message = new QFrame(mur);              // sous le mur, à côté du panier : ne cache aucune note
        m_message->setObjectName("messageNote");
        m_message->setStyleSheet(
            "QFrame#messageNote{background:#0F6F74;border:none;border-radius:14px;}"
            "QLabel{color:white;font-family:'DS Manrope';font-size:13px;font-weight:600;background:transparent;}"
            "QPushButton{font-family:'DS Manrope';font-size:12px;font-weight:700;border-radius:10px;padding:0 14px;min-height:32px;}"
            "QPushButton#annuler{background:transparent;color:white;border:1px solid rgba(255,255,255,0.45);}"
            "QPushButton#annuler:hover{background:rgba(255,255,255,0.14);}"
            "QPushButton#suite{background:#C4ECE2;color:#0E2A2D;border:none;}"
            "QPushButton#suite:hover{background:#FFFDF8;}");
        auto *h = new QHBoxLayout(m_message);
        h->setContentsMargins(18, 9, 10, 9);
        h->setSpacing(8);
        m_texteMessage = new QLabel;
        m_annuler = new QPushButton("Annuler");
        m_annuler->setObjectName("annuler");
        m_annuler->setToolTip("Remettre la note au mur");
        m_suite = new QPushButton;
        m_suite->setObjectName("suite");
        for (QPushButton *b : {m_annuler, m_suite}) b->setCursor(Qt::PointingHandCursor);
        h->addWidget(m_texteMessage);
        h->addSpacing(8);
        h->addWidget(m_annuler);
        h->addWidget(m_suite);
        m_message->hide();
        m_finMessage.setSingleShot(true);
        QObject::connect(&m_finMessage, &QTimer::timeout, this, [this] {
            if (m_message->underMouse()) m_finMessage.start(2000);   // on le lit encore
            else m_message->hide();
        });
        QObject::connect(m_annuler, &QPushButton::clicked, this, [this] { annulerJet(); });
        QObject::connect(m_suite, &QPushButton::clicked, this, [this] {
            m_message->hide();
            const NoteAFaire n = m_derniere;
            if (m_mur->mettreAJourFiche) m_mur->mettreAJourFiche(n);
        });
    }

    ~ToileNotes() override
    {
        if (m_couche) delete m_couche;
    }

    const QList<NoteAFaire> notes() const
    {
        QList<NoteAFaire> l;
        for (const Piece &x : m_pieces) l << x.note;
        return l;
    }

    // ---- données ----
    void setNotes(const QList<NoteAFaire> &notes, bool rejouer)
    {
        reposerSansJeter();
        QHash<QString, Piece> avant;
        for (const Piece &x : std::as_const(m_pieces)) avant.insert(x.note.cle, x);
        QList<Piece> pieces;
        for (const NoteAFaire &n : notes) {
            Piece x = avant.value(n.cle);
            if (x.note.cle.isEmpty()) x.aPlacer = true;
            x.note = n;
            x.image = QPixmap();
            if (rejouer || x.aPlacer) x.entree = 0;
            pieces << x;
        }
        m_pieces = pieces;
        m_corbeille = NotesAFaire::jetees();
        m_survol = m_choisie = -1;
        disposer(true);
    }

    void setFiltre(int genre)
    {
        m_filtre = genre;
        m_etendu = false;
        m_choisie = -1;
        disposer(false);
    }
    void basculerEtendu()
    {
        m_etendu = !m_etendu;
        disposer(false);
    }
    QWidget *message() const { return m_message; }

    // La note perso qui vient d'être créée passe en premier
    void montrer(const QString &cle)
    {
        for (int i = 0; i < m_pieces.size(); ++i)
            if (m_pieces[i].note.cle == cle && i > 0) {
                m_pieces.move(i, 0);
                garderOrdre();
                disposer(false);
                return;
            }
    }

    // Une note qui ne revient pas toute seule : retirée du mur, elle vole vers le panier
    void jeter(int i, const QPointF &vitesse = QPointF())
    {
        if (i < 0 || i >= m_pieces.size()) return;
        Piece x = m_pieces.takeAt(i);
        Vol v;
        v.note = x.note;
        v.image = x.image.isNull() ? dessinerNote(x.note, dpr()) : x.image;
        v.boule = boule(couleurPapier(x.note));
        v.depart = m_tenue ? m_centreTenue : x.pos;
        v.angle = m_tenue ? m_angle : x.angle;
        const QPointF arrivee = bouchePanier();
        const double distance = QLineF(v.depart, arrivee).length();
        // la courbe part dans le sens du geste, passe au-dessus du panier et tombe dedans
        QPointF elan = vitesse * 0.24;
        const double l = std::hypot(elan.x(), elan.y());
        if (l > 420) elan *= 420 / l;
        v.c1 = v.depart + elan + QPointF(0, vitesse.isNull() ? -90 : -30);
        v.c2 = arrivee + QPointF(0, -150 - distance * 0.10);
        v.arrivee = arrivee;
        v.duree = qBound(0.62, 0.50 + distance / 2600.0, 0.95);
        if (!m_tenue) tomberEpingle(x);
        m_vols << v;
        m_tenue = false;
        m_survol = -1;
        m_choisie = qMin(m_choisie, int(visibles().size()) - 1);
        NotesAFaire::jeter(x.note);
        m_corbeille = NotesAFaire::jetees();
        montrerMessage(x.note);
        disposer(false);
        m_mur->majFiltres();
        demarrer();
        update();
    }

protected:
    struct Piece
    {
        NoteAFaire note;
        QPixmap image;
        QPointF pos, cible;         // centre de la note (position actuelle, place voulue)
        double angle = 0;           // chaque note est un peu de travers, toujours pareil
        double survol = 0;          // 0 -> 1 : la note se redresse et se soulève
        double entree = 1;          // 0 -> 1 : elle arrive et l'épingle la fixe
        double retard = 0;          // avant l'entrée (s)
        bool aPlacer = false;       // nouvelle : va directement à sa place
        bool visible = true;        // sur le mur en ce moment (filtre, mur replié, en vol)
        bool vue = false;           // y était déjà à la dernière disposition
    };
    struct Vol                      // note jetée, ou (retour) reprise dans le panier
    {
        NoteAFaire note;
        QPixmap image, boule;
        QPointF depart, c1, c2, arrivee;
        double angle = 0, t = 0, duree = 0.7;
        bool retour = false;
    };
    struct Epingle { QPointF pos, vitesse; double angle = 0, age = 0; QColor couleur; };

    double dpr() const { return devicePixelRatioF(); }

    // ---- places ----
    int colonnes() const
    {
        const double utile = width() - 2 * BORD_MUR - PLACE_PANIER;
        return qMax(1, int((utile + ECART_L) / (LARGEUR + ECART_L)));
    }
    QPointF centreCase(int k) const
    {
        const int cols = colonnes();
        const double utile = width() - 2 * BORD_MUR - PLACE_PANIER;
        const double pas = cols > 1 ? qMin((utile - LARGEUR) / (cols - 1), LARGEUR + 64) : 0;
        return {BORD_MUR + LARGEUR / 2 + (k % cols) * pas, HAUT_MUR + HAUTEUR / 2 + (k / cols) * (HAUTEUR + ECART_H)};
    }
    QRectF zonePanier() const
    {
        return {width() - BORD_MUR - LARGEUR_PANIER + 6, height() - BAS_MUR - HAUTEUR_PANIER - 20, LARGEUR_PANIER, HAUTEUR_PANIER};
    }
    QPointF bouchePanier() const { return zonePanier().topLeft() + QPointF(LARGEUR_PANIER / 2, BORD_PANIER / 2 + 8); }

    QList<int> visibles() const              // numéros dans m_pieces, dans l'ordre du mur
    {
        QList<int> l;
        for (int i = 0; i < m_pieces.size(); ++i)
            if (m_filtre < 0 || int(m_pieces[i].note.genre) == m_filtre) l << i;
        return l;
    }

    void disposer(bool entrees)
    {
        const QList<int> v = visibles();
        const int cols = colonnes();
        const int places = m_etendu ? int(v.size()) : qMin(int(v.size()), cols * RANGS_REPLIES);
        m_cachees = int(v.size()) - places;
        for (Piece &x : m_pieces) x.visible = false;
        for (int k = 0; k < places; ++k) {
            Piece &x = m_pieces[v[k]];
            const bool nouvelle = x.aPlacer || !x.vue;
            x.visible = true;
            x.cible = centreCase(k);
            x.angle = angleDe(x.note.cle);
            if (nouvelle) {                  // pas de glissade depuis le coin : elle se pique à sa place
                x.pos = x.cible;
                x.entree = 0;
                x.retard = entrees ? 0.15 + k * 0.045 : 0.04 * (k % cols);
                x.aPlacer = false;
            } else if (entrees && x.entree == 0) {
                x.pos = x.cible;
                x.retard = 0.15 + k * 0.045;
            }
        }
        for (Piece &x : m_pieces) x.vue = x.visible;
        const int rangs = qMax(1, (places + cols - 1) / cols);
        const int h = qRound(HAUT_MUR + rangs * HAUTEUR + (rangs - 1) * ECART_H + BAS_MUR + 14);
        if (minimumHeight() != h) setFixedHeight(h);
        m_mur->m_autres->setVisible(m_cachees > 0 || m_etendu);
        m_mur->m_autres->setText(m_etendu ? QString("Replier le mur")
                                          : m_cachees == 1 ? QString("Voir 1 autre note")
                                                           : QString("Voir %1 autres notes").arg(m_cachees));
        demarrer();
        update();
    }

    static double angleDe(const QString &cle)
    {
        const uint h = qHash(cle, 7u);
        return ((h % 1000) / 999.0 - 0.5) * 4.8;     // entre -2,4 et +2,4 degrés
    }

    // ---- dessin ----
    void preparerImages()
    {
        const QString etat = QString("%1|%2|%3").arg(Langue::courante()).arg(ModeSombre::actif()).arg(dpr());
        if (etat != m_etatImages) {                  // langue, thème ou zoom changé : tout est redessiné
            m_etatImages = etat;
            for (Piece &x : m_pieces) x.image = QPixmap();
            m_boules.clear();
            m_fond = QPixmap();
            m_panierFond = dessinerPanier(false, dpr());
            m_panierDevant = dessinerPanier(true, dpr());
            m_ombreLevee = dessinerOmbreLevee(dpr());
        }
    }
    QPixmap boule(const QColor &c)
    {
        QPixmap &b = m_boules[c.rgb()];
        if (b.isNull()) b = dessinerBoule(c, dpr());
        return b;
    }

    void dessinerFond()
    {
        if (!m_fond.isNull() && m_fond.size() == (QSizeF(size()) * dpr()).toSize()) return;
        m_fond = QPixmap((QSizeF(size()) * dpr()).toSize());
        m_fond.setDevicePixelRatio(dpr());
        m_fond.fill(Qt::transparent);
        QPainter p(&m_fond);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath mur;
        mur.addRoundedRect(QRectF(rect()), 20, 20);
        p.fillPath(mur, ModeSombre::fond(QColor("#FFFDF8")));
        p.setClipPath(mur);                          // papier de patronage : un point tous les 22 px
        p.setPen(Qt::NoPen);
        QColor point = ModeSombre::bordure(QColor("#B9D5CF"));
        point.setAlphaF(0.75f);
        p.setBrush(point);
        for (double y = 11; y < height(); y += 22)
            for (double x = 11; x < width(); x += 22) p.drawEllipse(QPointF(x, y), 1.1, 1.1);
        p.setClipping(false);                        // couture tout autour, comme le ruban de l'accueil
        QPen couture(ModeSombre::bordure(QColor("#5AA29B")), 1.4, Qt::CustomDashLine, Qt::FlatCap);
        couture.setDashPattern({6, 4});
        p.setPen(couture);
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(rect()).adjusted(7, 7, -7, -7), 14, 14);
    }

    QTransform placeDe(const Piece &x) const         // repère de la note (0,0 = son centre) -> mur
    {
        const double e = ressort(x.entree), s = 1 + 0.035 * x.survol + 0.22 * (1 - e);
        QTransform t;
        t.translate(x.pos.x(), x.pos.y() - 3 * x.survol);
        t.rotate(x.angle * (1 - x.survol));
        t.scale(s, s);
        return t;
    }
    QRectF zoneDe(const Piece &x) const
    {
        return placeDe(x).mapRect(QRectF(-LARGEUR / 2 - MARGE, -HAUTEUR / 2 - MARGE, LARGEUR + 2 * MARGE, HAUTEUR + 2 * MARGE))
            .adjusted(-3, -3, 3, 3);
    }
    static QPointF centreCoche()                    // du côté opposé à l'échéance
    {
        return {(LARGEUR / 2 - 24) * (Langue::arabe() ? -1 : 1), HAUTEUR / 2 - 25};
    }

    void dessinerPiece(QPainter &p, Piece &x, bool choisie)
    {
        if (x.image.isNull()) x.image = dessinerNote(x.note, dpr());
        const double e = ressort(x.entree);
        p.save();
        p.setOpacity(qMin(1.0, e * 1.6));
        p.setTransform(placeDe(x), true);
        if (x.survol > 0.01) {
            p.save();
            p.setOpacity(p.opacity() * 0.55 * x.survol);
            p.drawPixmap(QPointF(-LARGEUR / 2 - 40, -HAUTEUR / 2 - 40 + 12 * x.survol), m_ombreLevee);
            p.restore();
        }
        p.drawPixmap(QPointF(-LARGEUR / 2 - MARGE, -HAUTEUR / 2 - MARGE), x.image);
        const double c = qMax(x.survol, choisie ? 1.0 : 0.0);
        if (c > 0.01) {                              // rond « c'est fait »
            const bool dessus = m_surCoche && m_survol >= 0 && &x == &m_pieces[m_survol];
            p.save();
            p.setOpacity(p.opacity() * c);
            p.setPen(QPen(Design::PETROLE_FONCE, 1.8));
            p.setBrush(dessus ? Design::PETROLE_FONCE : QColor(255, 255, 255, 215));
            p.drawEllipse(centreCoche(), 14, 14);
            Design::icone(p, "check", QRectF(centreCoche() - QPointF(8, 8), QSizeF(16, 16)),
                          dessus ? QColor(Qt::white) : Design::PETROLE_FONCE, 2.8);
            p.restore();
        }
        if (choisie && hasFocus()) {
            p.setPen(QPen(ModeSombre::actif() ? Design::MENTHE : Design::PETROLE, 2.5));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRectF(-LARGEUR / 2 - 5, -HAUTEUR / 2 - 5, LARGEUR + 10, HAUTEUR + 10), 6, 6);
        }
        // l'épingle se plante à la fin de l'arrivée
        const double pique = qBound(0.0, (x.entree - 0.55) / 0.45, 1.0);
        if (pique > 0) dessinerEpingle(p, QPointF(0, -HAUTEUR / 2 + 9 - 26 * (1 - ressort(pique))), couleurEpingle(x.note), pique);
        p.restore();
    }

    void dessinerPanierEntier(QPainter &p, bool devantSeul)
    {
        const QRectF z = zonePanier();
        p.save();
        // il s'ouvre quand une note approche, et s'écrase un peu quand une boule tombe dedans
        const double choc = std::exp(-m_choc * 7) * std::sin(m_choc * 26) * (m_choc < 1.2 ? 1 : 0);
        const QPointF base(z.center().x(), z.bottom());
        p.translate(base);
        p.scale(1 + 0.10 * m_appel + 0.06 * choc, 1 + 0.10 * m_appel - 0.08 * choc);
        p.translate(-base);
        if (!devantSeul) {
            p.drawPixmap(z.topLeft() - QPointF(10, 4), m_panierFond);
            int n = 0;                               // les dernières notes jetées dépassent du panier
            static const QPointF places[5] = {{34, 13}, {80, 12}, {57, 6}, {44, -5}, {72, -7}};
            for (const NoteJetee &j : m_corbeille) {
                if (n >= 5 || (n == 0 && !m_vols.isEmpty() && !m_vols.last().retour && m_vols.last().note.cle == j.note.cle)) {
                    if (n >= 5) break;
                    continue;                        // celle-là est encore en l'air
                }
                const QPixmap b = boule(couleurPapier(j.note));
                p.save();
                p.translate(z.topLeft() + places[n]);
                p.rotate(n * 67);
                p.scale(0.72, 0.72);
                p.drawPixmap(QPointF(-31, -31), b);
                p.restore();
                ++n;
            }
        }
        p.drawPixmap(z.topLeft() - QPointF(10, 4), m_panierDevant);
        p.restore();
    }

    void paintEvent(QPaintEvent *e) override
    {
        preparerImages();
        dessinerFond();
        QPainter p(this);
        p.setLayoutDirection(Qt::LeftToRight);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
        p.drawPixmap(0, 0, m_fond);

        // ---- mur vide ----
        const QList<int> v = visibles();
        if (v.isEmpty()) dessinerVide(p);

        // ---- notes (celle du dessous de la souris en dernier) ----
        const int choisie = m_choisie >= 0 && m_choisie < v.size() ? v[m_choisie] : -1;
        for (int i : v) {
            Piece &x = m_pieces[i];
            if (!x.visible) continue;
            if (m_tenue && i == m_tenueIndex) {      // sa place l'attend, en pointillé
                p.save();
                p.translate(x.pos);
                p.rotate(x.angle);
                QPen vide(ModeSombre::actif() ? QColor(196, 236, 226, 130) : QColor(75, 100, 97, 130), 1.6, Qt::CustomDashLine);
                vide.setDashPattern({5, 4});
                p.setPen(vide);
                p.setBrush(QColor(20, 48, 50, 10));
                p.drawRoundedRect(QRectF(-LARGEUR / 2, -HAUTEUR / 2, LARGEUR, HAUTEUR), 4, 4);
                p.restore();
                continue;
            }
            if (i != m_survol && zoneDe(x).intersects(QRectF(e->rect()))) dessinerPiece(p, x, i == choisie);
        }
        if (m_survol >= 0 && m_survol < m_pieces.size() && !(m_tenue && m_survol == m_tenueIndex) && m_pieces[m_survol].visible)
            dessinerPiece(p, m_pieces[m_survol], m_survol == choisie);

        // ---- panier ----
        dessinerPanierEntier(p, false);
        const QRectF z = zonePanier();
        const int n = int(std::count_if(m_corbeille.cbegin(), m_corbeille.cend(), [](const NoteJetee &j) {
            return j.date.date() == QDate::currentDate(); }));
        p.setFont(policeMur(11.5, QFont::Bold));
        p.setPen(ModeSombre::texte(m_surPanier ? Design::PETROLE_FONCE : Design::TEXTE_DOUX));
        const QString texte = m_tenue ? (m_surBouche ? Langue::tr("Lâchez : c'est fait") : Langue::tr("Lancez-la ici"))
                              : n == 0 ? Langue::tr("Panier")
                              : n == 1 ? Langue::tr("1 faite aujourd'hui")
                                       : Langue::tr(QString("%1 faites aujourd'hui").arg(n));
        p.drawText(QRectF(z.center().x() - 90, z.bottom() + 4, 180, 20), Qt::AlignCenter, texte);
    }

    void dessinerVide(QPainter &p)
    {
        const QPointF c((width() - PLACE_PANIER) / 2.0, height() / 2.0 - 22);
        QPainterPath fleur;
        Design::fleurEmboitee(fleur, c - QPointF(0, 26), 26);
        p.setPen(QPen(ModeSombre::texte(Design::PETROLE), 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawPath(fleur);
        QFont f("DS Playfair");
        f.setPixelSize(22);
        f.setBold(true);
        p.setFont(f);
        p.setPen(ModeSombre::texte(Design::PETROLE_FONCE));
        const bool tout = m_filtre < 0;
        p.drawText(QRectF(c.x() - 300, c.y() + 10, 600, 32), Qt::AlignCenter,
                   Langue::tr(tout ? "Tout est fait." : "Rien à faire de ce côté."));
        p.setFont(policeMur(13, QFont::Medium));
        p.setPen(ModeSombre::texte(Design::TEXTE_DOUX));
        p.drawText(QRectF(c.x() - 300, c.y() + 42, 600, 22), Qt::AlignCenter,
                   Langue::tr(tout ? "Les prochaines notes arriveront toutes seules." : "Les autres notes sont dans « Tout »."));
    }

    // Ce que montre la feuille transparente (coordonnées du mur)
    void dessinerVol(QPainter &p)
    {
        const QPoint o = m_couche->mapFromGlobal(mapToGlobal(QPoint(0, 0)));
        p.translate(o);
        if (m_tenue && m_tenueIndex >= 0 && m_tenueIndex < m_pieces.size()) {
            const Piece &x = m_pieces[m_tenueIndex];
            p.save();
            p.setTransform(placeTenue(), true);
            p.save();
            p.setOpacity(0.9 * m_leve);
            p.drawPixmap(QPointF(-LARGEUR / 2 - 34, -HAUTEUR / 2 - 40 + 20 * m_leve), m_ombreLevee);
            p.restore();
            p.drawPixmap(QPointF(-LARGEUR / 2 - MARGE, -HAUTEUR / 2 - MARGE), x.image);
            p.restore();
        }
        for (const Vol &v : std::as_const(m_vols)) {
            const double t = v.retour ? 1 - v.t : v.t;
            const QPointF c = pointVol(v, t);
            // le papier se froisse dans le premier tiers, en tournant, puis c'est une boule
            const double k = Design::entreeSortie(qBound(0.0, t / 0.42, 1.0));
            p.save();
            p.translate(c);
            p.rotate(v.angle + 420 * t * (v.arrivee.x() >= v.depart.x() ? 1 : -1) * k);
            if (k < 1) {
                p.save();
                p.setOpacity(1 - k * k);
                p.scale(1 - 0.76 * k, 1 - 0.70 * k);
                p.shear(0.22 * std::sin(k * 9), 0.16 * std::sin(k * 7));
                p.drawPixmap(QPointF(-LARGEUR / 2 - MARGE, -HAUTEUR / 2 - MARGE), v.image);
                p.restore();
            }
            if (k > 0) {
                p.setOpacity(k);
                const double s = 1.55 - 0.70 * k - 0.10 * t;
                p.scale(s, s);
                p.drawPixmap(QPointF(-31, -31), v.boule);
            }
            p.restore();
        }
        if (!m_vols.isEmpty()) dessinerPanierEntier(p, true);   // la boule passe derrière le devant du panier
        for (const Epingle &e : std::as_const(m_epingles)) {
            p.save();
            p.translate(e.pos);
            p.rotate(e.angle);
            dessinerEpingle(p, QPointF(0, 0), e.couleur, qBound(0.0, 1.5 - e.age * 2, 1.0), false);
            p.restore();
        }
    }
    QTransform placeTenue() const                    // la note pend au point où on la tient
    {
        QTransform t;
        t.translate(m_souris.x(), m_souris.y());
        t.rotate(m_angle);
        const double s = 1 + 0.06 * m_leve;
        t.scale(s, s);
        t.translate(-m_prise.x(), -m_prise.y());
        return t;
    }
    static QPointF pointVol(const Vol &v, double t)
    {
        const double u = 1 - t;
        return u * u * u * v.depart + 3 * u * u * t * v.c1 + 3 * u * t * t * v.c2 + t * t * t * v.arrivee;
    }
    QRectF zoneVol() const                           // tout ce qui bouge sur la feuille transparente
    {
        QRectF r;
        const double grand = std::hypot(LARGEUR, HAUTEUR) + 60;
        if (m_tenue)                                 // le papier et son ombre, au plus juste
            r |= placeTenue().mapRect(QRectF(-LARGEUR / 2 - 42, -HAUTEUR / 2 - 48, LARGEUR + 88, HAUTEUR + 112));
        for (const Vol &v : m_vols) {
            const double t = v.retour ? 1 - v.t : v.t, d = t > 0.42 ? 50 : grand / 2 + 10;
            const QPointF c = pointVol(v, t);
            r |= QRectF(c.x() - d, c.y() - d, 2 * d, 2 * d);
            r |= zonePanier().adjusted(-24, -30, 24, 16);
        }
        for (const Epingle &e : m_epingles) r |= QRectF(e.pos.x() - 30, e.pos.y() - 30, 60, 60);
        return r;
    }

    // ---- mouvement ----
    void demarrer()
    {
        if (m_minuteur.isActive() || !isVisible()) return;
        m_horloge.start();
        m_minuteur.start();
    }

    void tic()
    {
        const double dt = qMin(0.034, m_horloge.restart() / 1000.0);
        bool bouge = false;
        if (m_couche && m_zoneCouche.isValid()) rafraichirCouche(m_zoneCouche);

        // notes posées : glissent vers leur place, se redressent sous la souris, arrivent
        for (int i = 0; i < m_pieces.size(); ++i) {
            Piece &x = m_pieces[i];
            if (!x.visible) continue;
            const QRectF avant = zoneDe(x);
            bool change = false;
            if (x.entree < 1) {
                bouge = true;
                if (x.retard > 0) { x.retard -= dt; continue; }
                x.entree = qMin(1.0, x.entree + dt / 0.42);
                change = true;
            }
            const QPointF reste = x.cible - x.pos;
            if (std::abs(reste.x()) + std::abs(reste.y()) > 0.3) {
                x.pos += reste * (1 - std::exp(-dt * 13));
                change = true;
            } else if (x.pos != x.cible) {
                x.pos = x.cible;
                change = true;
            }
            const double vise = i == m_survol && !m_tenue ? 1 : 0;
            if (std::abs(vise - x.survol) > 0.004) {
                x.survol += (vise - x.survol) * (1 - std::exp(-dt * 18));
                change = true;
            } else if (x.survol != vise) {
                x.survol = vise;
                change = true;
            }
            if (change) {
                bouge = true;
                update((avant | zoneDe(x)).toAlignedRect());
            }
        }

        // note tenue : elle pend au curseur comme un pendule et se balance quand on la déplace
        if (m_tenue) {
            bouge = true;
            m_leve += (1 - m_leve) * (1 - std::exp(-dt * 16));
            const QPointF v = (m_souris - m_sourisAvant) / qMax(dt, 0.001);
            const QPointF acc = (v - m_vitesseTenue) / qMax(dt, 0.001);
            m_vitesseTenue += (v - m_vitesseTenue) * 0.5;
            m_sourisAvant = m_souris;
            const double bras = qMax(60.0, HAUTEUR / 2 - m_prise.y());     // prise en haut : grand balancier
            const double repos = qBound(-16.0, m_vitesseTenue.x() * -0.012, 16.0) - m_prise.x() * 0.05;
            m_vitesseAngle += ((repos - m_angle) * 95 - m_vitesseAngle * 11 + qBound(-9000.0, acc.x(), 9000.0) * 0.018 * 60 / bras) * dt;
            m_angle = qBound(-32.0, m_angle + m_vitesseAngle * dt, 32.0);
            QTransform t;
            t.rotate(m_angle);
            m_centreTenue = m_souris - t.map(m_prise);
            // les voisines ne se décalent que si la main ralentit : pas quand la note file vers le panier
            if (!m_surBouche && std::hypot(m_vitesseTenue.x(), m_vitesseTenue.y()) < 380) echanger(m_souris);
        }

        // panier : s'ouvre à l'approche, rebondit quand une boule arrive
        const double vise = m_tenue ? (m_surBouche ? 1.0 : 0.35) : m_surPanier ? 0.35 : 0.0;
        if (std::abs(vise - m_appel) > 0.005 || m_choc < 1.2) {
            m_appel += (vise - m_appel) * (1 - std::exp(-dt * 14));
            m_choc = qMin(2.0, m_choc + dt);
            bouge = true;
            update(zonePanier().adjusted(-40, -44, 40, 30).toAlignedRect());
        }

        for (int i = int(m_vols.size()) - 1; i >= 0; --i) {
            Vol &v = m_vols[i];
            bouge = true;
            v.t += dt / v.duree;
            if (v.t < 1) continue;
            const Vol fini = v;
            m_vols.removeAt(i);
            if (fini.retour) {                       // elle est revenue : l'épingle la fixe
                for (Piece &x : m_pieces)
                    if (x.note.cle == fini.note.cle) { x.visible = true; x.vue = true; x.entree = 0.55; }
            } else {
                m_choc = 0;
                if (m_pieces.isEmpty() && m_vols.isEmpty() && m_mur->murVide)
                    QTimer::singleShot(250, m_mur, [mur = m_mur] { mur->murVide(); });
            }
            update();
        }
        for (int i = int(m_epingles.size()) - 1; i >= 0; --i) {
            Epingle &e = m_epingles[i];
            bouge = true;
            e.age += dt;
            e.vitesse.ry() += 1500 * dt;
            e.pos += e.vitesse * dt;
            e.angle += 380 * dt;
            if (e.age > 0.75) m_epingles.removeAt(i);
        }

        const bool enVol = m_tenue || !m_vols.isEmpty() || !m_epingles.isEmpty();
        if (enVol) {
            preparerCouche();
            m_zoneCouche = zoneVol();
            rafraichirCouche(m_zoneCouche);
        } else if (m_couche && m_couche->isVisible()) {
            m_couche->hide();
            m_zoneCouche = QRectF();
        }
        if (!bouge) m_minuteur.stop();               // plus rien ne bouge : le processeur se repose
    }

    // La feuille transparente couvre tout le contenu de l'accueil : une note lancée peut sortir du mur
    void preparerCouche()
    {
        if (!m_couche) {
            QWidget *hote = m_mur;
            while (hote->parentWidget() && !hote->isWindow()) {
                auto *zone = qobject_cast<QScrollArea *>(hote->parentWidget()->parentWidget());
                if (zone && zone->widget() == hote) break;
                hote = hote->parentWidget();
            }
            m_couche = new CoucheVol(hote, [this](QPainter &p) { dessinerVol(p); });
        }
        if (m_couche->geometry() != m_couche->parentWidget()->rect()) m_couche->setGeometry(m_couche->parentWidget()->rect());
        if (!m_couche->isVisible()) {
            m_couche->show();
            m_couche->raise();
        }
    }
    void rafraichirCouche(const QRectF &r)
    {
        const QPoint o = m_couche->mapFromGlobal(mapToGlobal(QPoint(0, 0)));
        m_couche->update(r.translated(o).toAlignedRect().adjusted(-2, -2, 2, 2));
    }

    void tomberEpingle(const Piece &x)
    {
        QTransform t;
        t.translate(x.pos.x(), x.pos.y());
        t.rotate(x.angle);
        Epingle e;
        e.pos = t.map(QPointF(0, -HAUTEUR / 2 + 9));
        e.vitesse = QPointF(x.angle > 0 ? 70 : -70, -230);
        e.couleur = couleurEpingle(x.note);
        m_epingles << e;
    }

    // ---- souris ----
    int noteSous(const QPointF &pt) const
    {
        const QRectF papier(-LARGEUR / 2, -HAUTEUR / 2, LARGEUR, HAUTEUR);
        if (m_survol >= 0 && m_survol < m_pieces.size() && m_pieces[m_survol].visible
            && papier.contains(placeDe(m_pieces[m_survol]).inverted().map(pt)))
            return m_survol;
        const QList<int> v = visibles();
        for (int k = int(v.size()) - 1; k >= 0; --k)
            if (m_pieces[v[k]].visible && papier.contains(placeDe(m_pieces[v[k]]).inverted().map(pt))) return v[k];
        return -1;
    }
    bool surCoche(const QPointF &pt) const
    {
        return m_survol >= 0 && QLineF(placeDe(m_pieces[m_survol]).inverted().map(pt), centreCoche()).length() <= 17;
    }
    void suivreSurvol(const QPointF &pt)
    {
        const int avant = m_survol;
        const bool coche = m_surCoche, panier = m_surPanier;
        m_survol = noteSous(pt);
        m_surCoche = surCoche(pt);
        m_surPanier = zonePanier().adjusted(-6, -14, 6, 26).contains(pt);
        setCursor(m_surCoche || m_surPanier ? Qt::PointingHandCursor : m_survol >= 0 ? Qt::OpenHandCursor : Qt::ArrowCursor);
        if (avant != m_survol || coche != m_surCoche || panier != m_surPanier) {
            if (m_survol >= 0) update(zoneDe(m_pieces[m_survol]).toAlignedRect());
            demarrer();
        }
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton) return;
        m_appui = e->position();
        suivreSurvol(m_appui);
        m_appuiNote = m_survol;
        m_appuiCoche = m_surCoche;
        m_appuiPanier = m_surPanier && m_survol < 0;
        m_gestes.clear();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const QPointF pt = e->position();
        if (!(e->buttons() & Qt::LeftButton)) {
            suivreSurvol(pt);
            return;
        }
        m_gestes.append({m_temps.isValid() ? m_temps.elapsed() : (m_temps.start(), 0), pt});
        while (m_gestes.size() > 1 && m_gestes.last().first - m_gestes.first().first > 90) m_gestes.removeFirst();
        if (!m_tenue && m_appuiNote >= 0 && !m_appuiCoche && QLineF(pt, m_appui).length() > 6) attraper(pt);
        if (!m_tenue) return;
        m_souris = pt;
        const bool avant = m_surBouche;
        m_surBouche = zonePanier().adjusted(-46, -70, 60, 50).contains(pt);
        if (avant != m_surBouche) update(zonePanier().adjusted(-60, -50, 60, 40).toAlignedRect());
    }
    void attraper(const QPointF &pt)
    {
        const Piece &x = m_pieces[m_appuiNote];
        if (x.entree < 1) return;
        m_prise = placeDe(x).inverted().map(m_appui);
        m_angle = x.angle * (1 - x.survol);
        m_vitesseAngle = x.angle >= 0 ? 60 : -60;    // l'épingle part : la note bascule
        m_leve = 0;
        m_ordreAvant.clear();
        for (const Piece &y : std::as_const(m_pieces)) m_ordreAvant << y.note.cle;
        m_tenue = true;
        m_tenueIndex = m_appuiNote;
        m_souris = m_sourisAvant = pt;
        m_vitesseTenue = QPointF();
        m_centreTenue = x.pos;
        m_survol = -1;
        m_choisie = -1;
        m_message->hide();
        tomberEpingle(x);
        setCursor(Qt::ClosedHandCursor);
        update();
        demarrer();
    }
    // La note tenue passe au-dessus d'une autre place : les voisines se décalent
    void echanger(const QPointF &pt)
    {
        const QList<int> v = visibles();
        int k = -1;
        for (int i = 0; i < v.size(); ++i) {
            if (!m_pieces[v[i]].visible) continue;
            const QPointF c = centreCase(i);
            if (std::abs(pt.x() - c.x()) < LARGEUR * 0.42 && std::abs(pt.y() - c.y()) < HAUTEUR * 0.46) k = i;
        }
        if (k < 0 || v[k] == m_tenueIndex) return;
        m_pieces.move(m_tenueIndex, v[k]);
        m_tenueIndex = v[k];
        m_deplacee = true;
        disposer(false);
    }
    void garderOrdre()
    {
        QStringList cles;
        for (const Piece &x : std::as_const(m_pieces)) cles << x.note.cle;
        NotesAFaire::garderOrdre(cles);
    }
    void remettreOrdre()
    {
        const QString tenue = m_pieces[m_tenueIndex].note.cle;
        std::stable_sort(m_pieces.begin(), m_pieces.end(), [this](const Piece &a, const Piece &b) {
            return m_ordreAvant.indexOf(a.note.cle) < m_ordreAvant.indexOf(b.note.cle);
        });
        m_tenueIndex = int(m_ordreAvant.indexOf(tenue));
    }
    QPointF vitesseGeste() const
    {
        if (m_gestes.size() < 2) return QPointF();
        // main arrêtée avant de lâcher : ce n'est pas un lancer
        if (m_temps.elapsed() - m_gestes.last().first > 60) return QPointF();
        const double ms = qMax<qint64>(8, m_gestes.last().first - m_gestes.first().first);
        return (m_gestes.last().second - m_gestes.first().second) * 1000.0 / ms;
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton) return;
        const QPointF pt = e->position();
        if (m_tenue) {
            const QPointF v = vitesseGeste();
            if (m_surBouche || std::hypot(v.x(), v.y()) > VITESSE_LANCER) {
                m_surBouche = false;
                if (m_deplacee) remettreOrdre();     // jetée : les autres reprennent leur place d'avant
                jeter(m_tenueIndex, v);
            } else {
                echanger(pt);
                if (m_deplacee) garderOrdre();
                reposerSansJeter();
            }
            m_deplacee = false;
            suivreSurvol(pt);
            return;
        }
        suivreSurvol(pt);
        const int i = m_appuiNote;
        m_appuiNote = -1;
        if (m_appuiPanier && m_surPanier) {
            m_mur->ouvrirCorbeille();
        } else if (i >= 0 && i == m_survol) {
            if (m_appuiCoche && m_surCoche) jeter(i);
            else if (!m_appuiCoche && m_mur->ouvrirFiche) ouvrir(i);
        }
    }
    void ouvrir(int i)
    {
        const NoteAFaire n = m_pieces[i].note;
        QTimer::singleShot(0, m_mur, [mur = m_mur, n] {   // après l'événement : la page peut changer
            if (n.perso()) mur->modifierPerso(n);
            else if (mur->ouvrirFiche) mur->ouvrirFiche(n);
        });
    }
    // Lâchée sur le mur : elle glisse jusqu'à sa place et l'épingle la fixe
    void reposerSansJeter()
    {
        if (!m_tenue) return;
        m_tenue = false;
        m_surBouche = false;
        m_appuiNote = -1;
        if (m_tenueIndex >= 0 && m_tenueIndex < m_pieces.size()) {
            Piece &x = m_pieces[m_tenueIndex];
            x.pos = m_centreTenue;
            x.survol = 0;
            x.entree = 0.6;
        }
        m_tenueIndex = -1;
        update();
        demarrer();
    }
    void leaveEvent(QEvent *) override
    {
        if (m_tenue) return;
        m_survol = -1;
        m_surCoche = m_surPanier = false;
        demarrer();
    }
    void hideEvent(QHideEvent *) override            // page quittée : tout est fini, sans attendre
    {
        reposerSansJeter();
        m_minuteur.stop();
        m_vols.clear();
        m_epingles.clear();
        for (Piece &x : m_pieces) { x.pos = x.cible; x.survol = 0; x.entree = 1; x.visible = x.vue; }
        m_message->hide();
        if (m_couche) m_couche->hide();
        m_survol = -1;
    }
    void showEvent(QShowEvent *) override { demarrer(); }
    void resizeEvent(QResizeEvent *e) override
    {
        if (e->oldSize().width() == e->size().width()) return;
        disposer(false);
        for (Piece &x : m_pieces) x.pos = x.cible;   // fenêtre agrandie : à leur place tout de suite
    }

    // ---- clavier ----
    void keyPressEvent(QKeyEvent *e) override
    {
        const QList<int> v = visibles();
        const int places = int(v.size()) - m_cachees, cols = colonnes();
        int k = m_choisie;
        switch (e->key()) {
        case Qt::Key_Right: k = k < 0 ? 0 : k + 1; break;
        case Qt::Key_Left:  k = k < 0 ? 0 : k - 1; break;
        case Qt::Key_Down:  k = k < 0 ? 0 : k + cols; break;
        case Qt::Key_Up:    k = k < 0 ? 0 : k - cols; break;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (k >= 0 && k < places) ouvrir(v[k]);
            return;
        case Qt::Key_Delete:
        case Qt::Key_Backspace:
            if (k >= 0 && k < places) jeter(v[k]);
            return;
        case Qt::Key_Escape:
            if (m_tenue) reposerSansJeter();
            else m_choisie = -1;
            update();
            return;
        default:
            QWidget::keyPressEvent(e);
            return;
        }
        if (k >= 0 && k < places) m_choisie = k;
        update();
    }
    void focusInEvent(QFocusEvent *e) override
    {
        if (e->reason() == Qt::TabFocusReason && m_choisie < 0 && !visibles().isEmpty()) m_choisie = 0;
        update();
    }
    void focusOutEvent(QFocusEvent *) override
    {
        m_choisie = -1;
        update();
    }

    bool event(QEvent *e) override
    {
        if (e->type() == QEvent::ToolTip) {
            QString aide;
            if (m_surCoche) aide = "C'est fait : jeter la note";
            else if (m_survol >= 0) {
                const NoteAFaire &n = m_pieces[m_survol].note;
                aide = Langue::tr(n.perso() ? n.titre : n.detail);
                aide = (aide.isEmpty() ? QString() : aide.toHtmlEscaped() + "<br>")
                       + Langue::tr(n.perso() ? "Clic : modifier la note. Glisser : la détacher."
                                              : "Clic : ouvrir la fiche. Glisser : la détacher.");
            } else if (m_surPanier) aide = "Voir les notes jetées";
            if (aide.isEmpty()) QToolTip::hideText();
            else QToolTip::showText(static_cast<QHelpEvent *>(e)->globalPos(), Langue::tr(aide), this);
            return true;
        }
        return QWidget::event(e);
    }

    // ---- message « c'est fait » ----
    void montrerMessage(const NoteAFaire &n)
    {
        m_derniere = n;
        const QString nom = QFontMetrics(m_texteMessage->font()).elidedText(n.titre, Qt::ElideRight, 210);
        Langue::nomPropre(nom);
        m_texteMessage->setText(Langue::tr("Note jetée") + " : " + nom);
        m_suite->setVisible(n.suite != NoteAFaire::Aucune);
        m_suite->setText(n.texteSuite);
        m_suite->setToolTip("Met à jour la vraie fiche, après confirmation");
        m_message->show();
        m_finMessage.start(9000);
    }
    void annulerJet()
    {
        m_message->hide();
        const NoteAFaire n = m_derniere;
        NotesAFaire::remettre(n.cle);
        m_corbeille = NotesAFaire::jetees();
        for (int i = int(m_vols.size()) - 1; i >= 0; --i)
            if (m_vols[i].note.cle == n.cle) m_vols.removeAt(i);
        // elle ressort du panier, se défroisse et reprend sa place
        m_mur->recharger();
        for (int k = 0; k < m_pieces.size(); ++k) {
            Piece &x = m_pieces[k];
            if (x.note.cle != n.cle || !x.visible) continue;
            Vol v;
            v.note = x.note;
            v.image = dessinerNote(x.note, dpr());
            v.boule = boule(couleurPapier(x.note));
            v.depart = x.cible;
            v.angle = x.angle;
            v.arrivee = bouchePanier();
            v.c1 = v.depart + QPointF(0, -60);
            v.c2 = v.arrivee + QPointF(0, -190);
            v.duree = 0.62;
            v.retour = true;
            m_vols << v;
            x.visible = false;                       // montrée à la fin du vol
        }
        m_choc = 0;
        demarrer();
        update();
    }

private:
    MurNotes *m_mur;
    QList<Piece> m_pieces;
    QList<Vol> m_vols;
    QList<Epingle> m_epingles;
    QList<NoteJetee> m_corbeille;
    int m_filtre = -1, m_cachees = 0;
    bool m_etendu = false;

    QTimer m_minuteur, m_finMessage;
    QElapsedTimer m_horloge, m_temps;
    QPointer<CoucheVol> m_couche;
    QRectF m_zoneCouche;

    int m_survol = -1, m_choisie = -1;               // m_choisie : rang parmi les notes visibles (clavier)
    bool m_surCoche = false, m_surPanier = false, m_surBouche = false;
    double m_appel = 0, m_choc = 2;                  // panier : 0 -> 1 ouvert ; temps depuis la dernière boule

    QPointF m_appui;
    int m_appuiNote = -1;
    bool m_appuiCoche = false, m_appuiPanier = false;
    QList<QPair<qint64, QPointF>> m_gestes;          // dernières positions : vitesse du lancer
    bool m_tenue = false, m_deplacee = false;
    int m_tenueIndex = -1;
    QStringList m_ordreAvant;                        // ordre du mur quand la note a été attrapée
    QPointF m_souris, m_sourisAvant, m_prise, m_centreTenue, m_vitesseTenue;
    double m_angle = 0, m_vitesseAngle = 0, m_leve = 0;

    QString m_etatImages;
    QPixmap m_fond, m_panierFond, m_panierDevant, m_ombreLevee;
    QHash<QRgb, QPixmap> m_boules;

    QFrame *m_message = nullptr;
    QLabel *m_texteMessage = nullptr;
    QPushButton *m_annuler = nullptr, *m_suite = nullptr;
    NoteAFaire m_derniere;
};

//  Fenêtre d'une note perso (nouvelle ou modifiée)
namespace {

const char *const STYLE_FENETRE =
    "QDialog{background:#FAF6EF;font-family:'DS Manrope';}"
    "QLabel#titre{color:#13878A;font-family:'DS Playfair';font-size:22px;font-weight:bold;}"
    "QLabel#aide{color:#4B6461;font-size:12px;}"
    "QCheckBox{color:#16363A;font-size:13px;font-weight:600;}"
    "QDateEdit{background:white;color:#16363A;border:1px solid #DCD2C1;border-radius:10px;padding:0 10px;min-height:34px;font-size:13px;}"
    "QDateEdit:disabled{color:#8C918A;background:#F3EDE3;}"
    "QDateEdit::drop-down{border:none;width:24px;}"
    "QDateEdit::down-arrow{image:url(:/icons/chevron_bas.png);width:12px;height:12px;}";

bool editerNote(QWidget *parent, NoteAFaire &n)
{
    const bool nouvelle = n.cle.isEmpty();
    QDialog f(parent);
    f.setWindowTitle(nouvelle ? "Nouvelle note" : "Modifier la note");
    f.setStyleSheet(QString(STYLE_FENETRE) + Fenetre::styleBoutons());
    auto *v = new QVBoxLayout(&f);
    v->setContentsMargins(26, 22, 26, 20);
    v->setSpacing(12);
    auto *titre = new QLabel(nouvelle ? "Nouvelle note" : "Modifier la note");
    titre->setObjectName("titre");
    v->addWidget(titre);

    int papier = n.papier;
    auto *texte = new QPlainTextEdit;                // on écrit directement sur le papier choisi
    texte->setPlainText(n.titre);
    texte->setPlaceholderText("Par exemple : appeler le menuisier");
    texte->setFixedSize(340, 150);
    auto peindre = [texte](int k) {
        texte->setStyleSheet(QString("QPlainTextEdit{background:%1;color:#16363A;border:1px solid rgba(22,54,58,0.16);"
                                     "border-radius:4px;padding:14px;font-size:16px;font-weight:600;}")
                                 .arg(papiersPerso().value(k, papiersPerso().first()).name()));
    };
    peindre(papier);
    v->addWidget(texte);
    auto *reste = new QLabel;
    reste->setObjectName("aide");
    v->addWidget(reste);

    auto *couleurs = new QHBoxLayout;
    couleurs->setSpacing(10);
    auto *groupe = new QButtonGroup(&f);
    static const char *const noms[] = {"Papier blanc", "Papier jaune", "Papier pêche", "Papier rose", "Papier menthe", "Papier bleu"};
    for (int k = 0; k < papiersPerso().size(); ++k) {
        auto *b = new QPushButton;
        b->setCheckable(true);
        b->setChecked(k == papier);
        b->setFixedSize(34, 34);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(noms[k]);
        b->setAccessibleName(noms[k]);
        b->setStyleSheet(QString("QPushButton{background:%1;border:1px solid #C9B794;border-radius:6px;}"
                                 "QPushButton:hover{border:2px solid #5AA29B;}"
                                 "QPushButton:checked{border:3px solid #13878A;}").arg(papiersPerso()[k].name()));
        groupe->addButton(b, k);
        couleurs->addWidget(b);
    }
    couleurs->addStretch();
    QObject::connect(groupe, &QButtonGroup::idClicked, &f, [&papier, peindre](int k) { papier = k; peindre(k); });
    v->addLayout(couleurs);

    auto *ligneDate = new QHBoxLayout;
    auto *avecDate = new QCheckBox("Pour le");
    auto *date = new QDateEdit(n.echeance.isValid() ? n.echeance : QDate::currentDate().addDays(1));
    date->setCalendarPopup(true);
    date->setMinimumWidth(140);
    date->setDisplayFormat("dd/MM/yyyy");
    avecDate->setChecked(n.echeance.isValid());
    date->setEnabled(avecDate->isChecked());
    QObject::connect(avecDate, &QCheckBox::toggled, date, &QWidget::setEnabled);
    ligneDate->addWidget(avecDate);
    ligneDate->addWidget(date);
    ligneDate->addStretch();
    v->addLayout(ligneDate);
    v->addSpacing(4);

    auto *bas = new QHBoxLayout;
    auto *annuler = new QPushButton("Annuler");
    annuler->setProperty("role", "secondaire");
    auto *ok = new QPushButton(nouvelle ? "Épingler au mur" : "Enregistrer");
    ok->setProperty("role", "principal");
    ok->setDefault(true);
    for (QPushButton *b : {annuler, ok}) {
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumHeight(40);
    }
    bas->addStretch();
    bas->addWidget(annuler);
    bas->addWidget(ok);
    v->addLayout(bas);
    auto verifier = [texte, ok, reste] {
        const int l = int(texte->toPlainText().simplified().size());
        ok->setEnabled(l > 0 && l <= NotesAFaire::LONGUEUR_PERSO);
        reste->setText(l > NotesAFaire::LONGUEUR_PERSO ? QString("Trop long de %1 caractères").arg(l - NotesAFaire::LONGUEUR_PERSO)
                                                       : QString("Encore %1 caractères").arg(NotesAFaire::LONGUEUR_PERSO - l));
    };
    QObject::connect(texte, &QPlainTextEdit::textChanged, &f, verifier);
    verifier();
    QObject::connect(annuler, &QPushButton::clicked, &f, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &f, &QDialog::accept);
    texte->setFocus();
    texte->moveCursor(QTextCursor::End);
    if (f.exec() != QDialog::Accepted) return false;
    n.titre = texte->toPlainText();
    n.papier = papier;
    n.echeance = avecDate->isChecked() ? date->date() : QDate();
    return true;
}

} // namespace

//  MurNotes : filtres + mur
MurNotes::MurNotes(QWidget *parent) : QWidget(parent)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);

    // ---- filtres : la couleur de chaque pastille est celle de ses notes ----
    m_lyFiltres = new QHBoxLayout;
    m_lyFiltres->setSpacing(8);
    m_groupe = new QButtonGroup(this);
    for (int g = -1; g < NoteAFaire::NB_GENRES; ++g) {
        auto *b = new QPushButton;
        b->setCheckable(true);
        b->setChecked(g < 0);
        b->setCursor(Qt::PointingHandCursor);
        const QColor fond = g < 0 ? QColor("#F3EDE3") : papierDuGenre(NoteAFaire::Genre(g)).papier;
        const QColor encre = g < 0 ? QColor("#16363A") : papierDuGenre(NoteAFaire::Genre(g)).encre;
        b->setStyleSheet(QString("QPushButton{background:%1;color:%2;border:1px solid rgba(22,54,58,0.14);border-radius:16px;padding:0 14px;"
                                 "min-height:30px;font-family:'DS Manrope';font-size:12px;font-weight:700;}"
                                 "QPushButton:hover{border-color:%2;}"
                                 "QPushButton:checked{background:#0F6F74;color:white;border-color:#0F6F74;}")
                             .arg(fond.name(), encre.name()));
        m_groupe->addButton(b, g + 1);
        m_filtres << b;
        m_lyFiltres->addWidget(b);
    }
    m_lyFiltres->addStretch();
    v->addLayout(m_lyFiltres);

    m_autres = new QPushButton;
    m_autres->setCursor(Qt::PointingHandCursor);
    m_autres->setStyleSheet("QPushButton{background:transparent;color:#13878A;border:1px solid #DCD2C1;border-radius:12px;padding:0 18px;"
                            "min-height:34px;font-family:'DS Manrope';font-size:12px;font-weight:700;}"
                            "QPushButton:hover{background:#F3EDE3;}");
    m_toile = new ToileNotes(this);
    v->addWidget(m_toile);
    auto *dessous = new QWidget;                 // hauteur fixe : la page ne bouge pas quand le message arrive
    dessous->setFixedHeight(52);
    auto *h = new QHBoxLayout(dessous);
    h->setContentsMargins(0, 0, 0, 0);
    h->addWidget(m_autres);
    h->addStretch();
    h->addWidget(m_toile->message());
    v->addWidget(dessous);
    m_autres->hide();

    QObject::connect(m_groupe, &QButtonGroup::idClicked, this, [this](int id) {
        m_filtre = id - 1;
        m_toile->setFiltre(m_filtre);
    });
    QObject::connect(m_autres, &QPushButton::clicked, this, [this] { m_toile->basculerEtendu(); });
}

void MurNotes::recharger(bool rejouer, bool relire)
{
    m_toile->setNotes(relire ? NotesAFaire::lister() : m_toile->notes(), rejouer);
    majFiltres();
}

void MurNotes::majFiltres()
{
    int parGenre[NoteAFaire::NB_GENRES] = {};
    int urgentes = 0, total = 0;
    for (const NoteAFaire &n : m_toile->notes()) {
        ++parGenre[n.genre];
        ++total;
        if (n.urgence == NoteAFaire::Urgent) ++urgentes;
    }
    m_filtres[0]->setText(QString("Tout · %1").arg(total));
    for (int g = 0; g < NoteAFaire::NB_GENRES; ++g) {
        m_filtres[g + 1]->setText(QString("%1 · %2").arg(NotesAFaire::nomGenre(NoteAFaire::Genre(g))).arg(parGenre[g]));
        m_filtres[g + 1]->setVisible(parGenre[g] > 0 || m_filtre == g);
    }
    if (compte) compte(total, urgentes);
}

void MurNotes::nouvelleNote()
{
    NoteAFaire n;
    n.papier = 1;
    if (!editerNote(window(), n)) return;
    NotesAFaire::enregistrerPerso(n);
    if (m_filtre >= 0 && m_filtre != NoteAFaire::Perso) {   // sinon la nouvelle note serait cachée par le filtre
        m_filtre = -1;
        m_filtres[0]->setChecked(true);
        m_toile->setFiltre(-1);
    }
    recharger();
    m_toile->montrer(n.cle);
}

void MurNotes::modifierPerso(NoteAFaire n)
{
    if (!editerNote(window(), n)) return;
    NotesAFaire::enregistrerPerso(n);
    recharger();
}

// Le panier : notes jetées, à remettre au mur
void MurNotes::ouvrirCorbeille()
{
    QDialog f(window());
    f.setWindowTitle("Notes jetées");
    f.setStyleSheet(QString(STYLE_FENETRE) + Fenetre::styleBoutons()
                    + "QScrollArea,QWidget#liste{background:transparent;border:none;}"
                      "QFrame#ligne{background:white;border:1px solid #EAE2D5;border-radius:12px;}"
                      "QLabel#nom{color:#16363A;font-size:13px;font-weight:700;}"
                      "QLabel#reglee{color:#3F7A58;font-size:12px;font-weight:700;}");
    f.resize(560, 520);
    auto *v = new QVBoxLayout(&f);
    v->setContentsMargins(26, 22, 26, 20);
    v->setSpacing(10);
    auto *titre = new QLabel("Notes jetées");
    titre->setObjectName("titre");
    auto *aide = new QLabel("Elles restent ici 30 jours. Une fiche pas encore mise à jour garde sa note : vous pouvez la remettre au mur.");
    aide->setObjectName("aide");
    aide->setWordWrap(true);
    v->addWidget(titre);
    v->addWidget(aide);
    auto *zone = new QScrollArea;
    zone->setWidgetResizable(true);
    auto *liste = new QWidget;
    liste->setObjectName("liste");
    auto *vl = new QVBoxLayout(liste);
    vl->setContentsMargins(0, 4, 6, 4);
    vl->setSpacing(8);
    const QList<NoteJetee> jetees = NotesAFaire::jetees();
    if (jetees.isEmpty()) {
        auto *vide = new QLabel("Le panier est vide.");
        vide->setObjectName("aide");
        vide->setAlignment(Qt::AlignCenter);
        vl->addSpacing(60);
        vl->addWidget(vide);
    }
    for (const NoteJetee &j : jetees) {
        auto *ligne = new QFrame;
        ligne->setObjectName("ligne");
        auto *h = new QHBoxLayout(ligne);
        h->setContentsMargins(12, 10, 12, 10);
        h->setSpacing(12);
        auto *carre = new QLabel;
        carre->setFixedSize(30, 30);
        carre->setStyleSheet(QString("background:%1;border:1px solid rgba(22,54,58,0.14);border-radius:4px;")
                                 .arg((j.note.perso() ? papiersPerso().value(j.note.papier, papiersPerso().first())
                                                      : papierDuGenre(j.note.genre).papier).name()));
        auto *textes = new QVBoxLayout;
        textes->setSpacing(2);
        auto *nom = new QLabel;
        nom->setObjectName("nom");
        nom->setText(QFontMetrics(nom->font()).elidedText(j.note.titre, Qt::ElideRight, 270));
        nom->setToolTip(j.note.titre);
        const bool aujourdhui = j.date.date() == QDate::currentDate();
        QStringList infos{Langue::tr(NotesAFaire::nomGenre(j.note.genre))};
        if (!j.note.reference.isEmpty()) infos << j.note.reference;
        infos << (aujourdhui ? j.date.toString("HH:mm") : j.date.toString("dd/MM/yyyy"));
        auto *info = new QLabel(infos.join(" · "));
        info->setObjectName("aide");
        textes->addWidget(nom);
        textes->addWidget(info);
        h->addWidget(carre);
        h->addLayout(textes, 1);
        if (j.reglee) {
            auto *r = new QLabel("Fiche réglée");
            r->setObjectName("reglee");
            h->addWidget(r);
        } else {
            auto *b = new QPushButton("Remettre au mur");
            b->setProperty("role", "secondaire");
            b->setCursor(Qt::PointingHandCursor);
            b->setMinimumHeight(34);
            QObject::connect(b, &QPushButton::clicked, &f, [this, b, ligne, cle = j.note.cle] {
                NotesAFaire::remettre(cle);
                b->setEnabled(false);
                ligne->hide();
                recharger();
            });
            h->addWidget(b);
        }
        vl->addWidget(ligne);
    }
    vl->addStretch();
    zone->setWidget(liste);
    v->addWidget(zone, 1);
    auto *bas = new QHBoxLayout;
    auto *fermer = new QPushButton("Fermer");
    fermer->setProperty("role", "principal");
    fermer->setCursor(Qt::PointingHandCursor);
    fermer->setMinimumHeight(40);
    QObject::connect(fermer, &QPushButton::clicked, &f, &QDialog::accept);
    bas->addStretch();
    bas->addWidget(fermer);
    v->addLayout(bas);
    f.exec();
}

//  MODULE ACCUEIL - partie GRAPHIQUE : « Ma liste à faire » (voir maliste.h)

using namespace Design;

namespace {
constexpr int MARGE_LISTE = 22;        // place de l'ombre autour de la fenêtre
constexpr int RAYON = 18;
constexpr int MAX_LIGNES = 8;    // au-delà : « Voir les n autres »

struct Allure { QString icone; QColor couleur; };

Allure allure(NoteAFaire::Genre g)
{
    switch (g) {
    case NoteAFaire::Reparer:     return {"alerte", BRIQUE};
    case NoteAFaire::Entretien:   return {"cle", PETROLE};
    case NoteAFaire::Livrer:      return {"camion", ORANGE_FONCE};
    case NoteAFaire::Livreur:     return {"utilisateur", BLEU_HIVER};
    case NoteAFaire::Fabriquer:   return {"ciseaux", PETROLE_FONCE};
    case NoteAFaire::Fournisseur: return {"boite", VERT};
    case NoteAFaire::Devis:       return {"telecharger", BLEU_HIVER};
    case NoteAFaire::Client:      return {"magasin", ORANGE_FONCE};
    case NoteAFaire::Planning:    return {"calendrier", PETROLE};
    case NoteAFaire::Encaisser:   return {"panier", VERT};
    default:                      return {"etoile", PETROLE};
    }
}

// « lundi 28 décembre »
QString jourEcrit(const QDate &d)
{
    const QLocale l = Langue::arabe()     ? QLocale(QLocale::Arabic, QLocale::Tunisia)
                      : Langue::anglais() ? QLocale(QLocale::English)
                                          : QLocale(QLocale::French);
    QString s = l.toString(d, Langue::anglais() ? "dddd, MMMM d" : "dddd d MMMM");
    if (!s.isEmpty()) s[0] = s[0].toUpper();
    return s;
}

// « 14:30 » aujourd'hui, « Demain 08:00 », « 02/01 08:00 »
QString heureRappel(const QDateTime &q)
{
    const qint64 j = QDate::currentDate().daysTo(q.date());
    const QString h = q.toString("HH:mm");
    return j <= 0 ? h : j == 1 ? Langue::tr("Demain") + ' ' + h : q.toString("dd/MM") + ' ' + h;
}

void cloche(QPainter &p, const QRectF &r, const QColor &c, bool pleine)
{
    p.save();
    p.translate(r.center());
    p.scale(r.width() / 20, r.width() / 20);
    QPainterPath corps;
    corps.moveTo(-6.5, 4.5);
    corps.cubicTo(-4.6, 2.6, -5, 0.5, -5, -2);
    corps.cubicTo(-5, -5, -2.8, -7, 0, -7);
    corps.cubicTo(2.8, -7, 5, -5, 5, -2);
    corps.cubicTo(5, 0.5, 4.6, 2.6, 6.5, 4.5);
    corps.closeSubpath();
    p.setPen(QPen(c, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(pleine ? QBrush(c) : QBrush(Qt::NoBrush));
    p.drawPath(corps);
    p.setBrush(Qt::NoBrush);
    p.drawArc(QRectF(-2.2, 4.4, 4.4, 4), 200 * 16, 140 * 16);
    p.restore();
}

QString styleMenu()
{
    return "QMenu{background:#FFFDF8;border:1px solid #DCD2C1;padding:5px;}"
           "QMenu::item{color:#16363A;font-family:'DS Manrope';font-size:13px;padding:8px 22px 8px 14px;border-radius:7px;}"
           "QMenu::item:selected{background:#C4ECE2;}"
           "QMenu::separator{height:1px;background:#EAE2D5;margin:4px 8px;}";
}
}

//  En-tête pétrole : le prénom, le jour, les horaires, et le mètre ruban de l'avancement
class EnteteListe : public QWidget
{
public:
    explicit EnteteListe(QWidget *parent) : QWidget(parent)
    {
        setFixedHeight(168);
        m_anim.setDuration(520);
        m_anim.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_part = v.toDouble(); update(); });
    }
    void definir(const QString &titre, const QString &ligne)
    {
        m_titre = titre;
        m_ligne = ligne;
        update();
    }
    void avancer(int faites, int total)
    {
        m_faites = faites;
        m_total = total;
        const double cible = total > 0 ? double(faites) / total : 0;
        m_anim.stop();
        if (!isVisible()) { m_part = cible; update(); return; }
        m_anim.setStartValue(m_part);
        m_anim.setEndValue(cible);
        m_anim.start();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        QPainterPath forme;
        forme.addRoundedRect(QRectF(0, 0, width(), height() + RAYON), RAYON, RAYON);
        p.setClipRect(rect());
        p.fillPath(forme, PETROLE);
        // une grande fleur du logo, brodée ton sur ton
        QPainterPath fleurs;
        fleurEmboitee(fleurs, QPointF(Langue::arabe() ? 84 : width() - 84, 58), 92);
        p.save();
        p.setClipPath(forme);
        p.strokePath(fleurs, QPen(alpha(MENTHE, 0.20), 1.4));
        p.restore();

        const Qt::Alignment debut = (Langue::arabe() ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignAbsolute | Qt::AlignVCenter;
        const QRectF zone(28, 0, width() - 56, height());
        p.setPen(PAPIER);
        QFont f = police(TITRE, 27);
        QString titre = m_titre;
        const double utile = zone.width() - 44;      // la croix
        while (QFontMetricsF(f).horizontalAdvance(titre) > utile && f.pixelSize() > 18) f.setPixelSize(f.pixelSize() - 1);
        p.setFont(f);
        p.drawText(QRectF(zone.left() + (Langue::arabe() ? 44 : 0), 24, utile, 40), debut,
                   QFontMetricsF(f).elidedText(titre, Qt::ElideRight, utile));
        p.setFont(police(TEXTE, 13.5));
        p.setPen(QColor("#E4F4EF"));
        p.drawText(QRectF(zone.left(), 64, zone.width(), 22), debut,
                   QFontMetricsF(p.font()).elidedText(m_ligne, Qt::ElideRight, zone.width()));

        // ---- mètre ruban ----
        const QRectF ruban(28, 104, width() - 56, 30);
        QPainterPath bande;
        bande.addRoundedRect(ruban, 5, 5);
        p.fillPath(bande, PAPIER);
        p.save();
        p.setClipPath(bande);
        const double fin = ruban.width() * m_part;
        if (fin > 0) p.fillRect(Langue::arabe() ? QRectF(ruban.right() - fin, ruban.top(), fin, 30) : QRectF(ruban.left(), ruban.top(), fin, 30), QColor("#F7CDAE"));
        const int n = qMax(1, m_total);
        const double pas = ruban.width() / n;
        const int parGrande = n > 24 ? 5 : 1;        // très longue liste : un nombre sur cinq
        p.setFont(police(GRAS, 11));
        for (int i = 0; i < n; ++i) {
            const double x = Langue::arabe() ? ruban.right() - (i + 1) * pas : ruban.left() + (i + 1) * pas;
            p.setPen(QPen(alpha(ENCRE, 0.45), 1));
            if (pas > 34)
                for (int k = 1; k < 5; ++k) {
                    const double xk = x + (Langue::arabe() ? 1 : -1) * k * pas / 5;
                    p.drawLine(QPointF(xk, ruban.top()), QPointF(xk, ruban.top() + 6));
                }
            if ((i + 1) % parGrande) continue;
            p.setPen(QPen(ENCRE, 1.3));
            if (i + 1 < n) p.drawLine(QPointF(x, ruban.top()), QPointF(x, ruban.top() + 11));
            if (m_total > 0) {
                p.setPen(i < m_faites ? ORANGE_FONCE : TEXTE_DOUX);
                const double l = pas * parGrande;
                p.drawText(QRectF(Langue::arabe() ? x + 4 : x - l, ruban.top() + 9, l - 4, 20),
                           (Langue::arabe() ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignAbsolute | Qt::AlignVCenter,
                           QString::number(i + 1));
            }
        }
        p.restore();
        // l'embout métallique du ruban, là où l'on en est
        const double xe = Langue::arabe() ? ruban.right() - fin : ruban.left() + fin;
        p.setPen(Qt::NoPen);
        p.setBrush(ORANGE);
        p.drawRoundedRect(QRectF(qBound(ruban.left(), xe - 3, ruban.right() - 6), ruban.top() - 4, 6, 38), 3, 3);

        p.setFont(police(TEXTE, 12.5));
        p.setPen(QColor("#E4F4EF"));
        const QString etat = m_total == 0 ? QString("Rien à faire pour le moment")
                             : m_faites >= m_total ? QString("Tout est fait")
                             : m_faites == 0 ? QString("%1 à faire").arg(m_total)
                                             : QString("%1 sur %2 déjà faits").arg(m_faites).arg(m_total);
        p.drawText(QRectF(28, 139, width() - 56, 20), debut, Langue::tr(etat));
    }

private:
    QString m_titre, m_ligne;
    int m_faites = 0, m_total = 0;
    double m_part = 0;
    QVariantAnimation m_anim;
};

//  Une ligne : rond « fait », icône du genre, titre et détail, échéance, cloche
class LigneTache : public QWidget
{
public:
    LigneTache(const NoteAFaire &n, bool fait, bool reglee, QWidget *parent) : QWidget(parent), note(n), m_fait(fait), m_reglee(reglee)
    {
        setFixedHeight(66);
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
        setAccessibleName(n.titre);
        m_trait = fait ? 1 : 0;
        m_anim.setDuration(260);
        m_anim.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_trait = v.toDouble(); update(); });
        // après « Fait » : la vraie mise à jour de la fiche, ou « Annuler »
        m_suite = bouton(n.texteSuite, "QPushButton{color:#FFFDF8;background:#13878A;border:none;border-radius:15px;padding:0 14px;"
                                       "font-family:'DS Manrope';font-size:12.5px;font-weight:700;}QPushButton:hover{background:#1DA19F;}");
        m_annuler = bouton("Annuler", "QPushButton{color:#13878A;background:transparent;border:none;border-radius:15px;padding:0 10px;"
                                      "font-family:'DS Manrope';font-size:12.5px;font-weight:700;}QPushButton:hover{background:#F3EDE3;}");
        connect(m_suite, &QPushButton::clicked, this, [this] { if (suite) suite(); });
        connect(m_annuler, &QPushButton::clicked, this, [this] { if (coche) coche(false); });
        placer();
    }
    NoteAFaire note;
    std::function<void(bool)> coche;
    std::function<void()> ouvre, suite, rappel;
    std::function<void(int)> voisine;      // flèches : la ligne d'après (1) ou d'avant (-1)

    bool fait() const { return m_fait; }
    void definirRappel(const QDateTime &q) { m_rappel = q; update(); }
    QDateTime heure() const { return m_rappel; }
    QPoint sousCloche() const { return mapToGlobal(zoneCloche().bottomLeft().toPoint() + QPoint(0, 2)); }
    void definirFait(bool f)
    {
        if (f == m_fait) return;
        m_fait = f;
        m_anim.stop();
        m_anim.setStartValue(m_trait);
        m_anim.setEndValue(f ? 1.0 : 0.0);
        m_anim.start();
        placer();
    }

protected:
    void resizeEvent(QResizeEvent *) override { placer(); }
    void changeEvent(QEvent *e) override
    {
        QWidget::changeEvent(e);
        if (e->type() == QEvent::LanguageChange) placer();
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const bool arabe = Langue::arabe();
        const Allure a = allure(note.genre);
        const QColor encre = ModeSombre::texte(ENCRE), doux = ModeSombre::texte(TEXTE_DOUX);
        const QRectF carte = QRectF(rect()).adjusted(1, 2, -1, -3);
        const bool vise = m_dessus && !m_fait;
        p.setPen(QPen(hasFocus() ? PETROLE_CLAIR : ModeSombre::bordure(vise ? QColor("#DCD2C1") : TRAIT), hasFocus() ? 1.8 : 1));
        p.setBrush(ModeSombre::fond(vise ? LIN : m_fait ? CREME : PAPIER));
        p.drawRoundedRect(carte, 13, 13);

        // rond « fait »
        const QRectF rond = zoneRond();
        p.setPen(QPen(m_fait ? PETROLE : m_survolRond ? PETROLE_CLAIR : ModeSombre::bordure(QColor("#B9AE9A")), 1.8));
        p.setBrush(m_fait ? QBrush(PETROLE) : m_survolRond ? QBrush(alpha(PETROLE_CLAIR, 0.16)) : QBrush(Qt::NoBrush));
        p.drawEllipse(rond);
        if (m_fait || m_survolRond) {
            QPainterPath v;
            v.moveTo(rond.left() + 6.2, rond.center().y() + 0.4);
            v.lineTo(rond.left() + 10, rond.center().y() + 4);
            v.lineTo(rond.left() + 16.4, rond.center().y() - 3.6);
            p.strokePath(v, QPen(m_fait ? PAPIER : PETROLE_CLAIR, 2.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        }
        // icône du genre
        const QRectF ico = miroir(QRectF(52, (height() - 34) / 2.0 - 0.5, 34, 34));
        p.setPen(Qt::NoPen);
        p.setOpacity(m_fait ? 0.45 : 1);
        p.setBrush(a.couleur);
        p.drawEllipse(ico);
        icone(p, a.icone, ico.adjusted(8.5, 8.5, -8.5, -8.5), PAPIER, 2.1);
        p.setOpacity(1);

        // échéance et cloche
        double droite = width() - 14;
        if (m_fait) {
            droite = finTexte();
        } else {
            const QRectF c = zoneCloche();
            if (m_survolCloche) {
                p.setBrush(ModeSombre::fond(MENTHE));
                p.setPen(Qt::NoPen);
                p.drawEllipse(c);
            }
            cloche(p, c.adjusted(7, 7, -7, -7), m_rappel.isValid() ? ORANGE : doux, m_rappel.isValid());
            droite = width() - 14 - 36;
            const QString quand = m_rappel.isValid() ? heureRappel(m_rappel) : Langue::tr(note.quand());
            if (!quand.isEmpty()) {
                QFont f = police(TEXTE, 12);
                f.setWeight(QFont::Bold);
                p.setFont(f);
                const double l = QFontMetricsF(f).horizontalAdvance(quand) + 20;
                const QRectF pilule = miroir(QRectF(droite - l, (height() - 25) / 2.0 - 0.5, l, 25));
                const bool tard = !m_rappel.isValid() && note.urgence == NoteAFaire::Urgent;
                p.setPen(Qt::NoPen);
                p.setBrush(m_rappel.isValid() ? alpha(ORANGE, 0.16) : tard ? alpha(BRIQUE, ModeSombre::actif() ? 0.45 : 0.12) : ModeSombre::fond(LIN));
                p.drawRoundedRect(pilule, 12.5, 12.5);
                p.setPen(m_rappel.isValid() ? (ModeSombre::actif() ? PECHE : ORANGE_FONCE)
                         : tard ? (ModeSombre::actif() ? QColor("#FFD9CF") : BRIQUE) : doux);
                p.drawText(pilule, Qt::AlignCenter, quand);
                droite -= l;
            }
            droite -= 12;
        }

        // titre et détail
        const Qt::Alignment debut = (arabe ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignAbsolute | Qt::AlignVCenter;
        const double x = 100, utile = qMax(40.0, droite - x);
        const QString detail = note.perso() ? QString() : Langue::tr(note.detail);
        QFont ft = police(TEXTE, 14.5);
        ft.setWeight(QFont::Bold);
        const QFontMetricsF mt(ft);
        const QString titre = mt.elidedText(titreAffiche(), Qt::ElideRight, utile);
        const QRectF rt = miroir(detail.isEmpty() ? QRectF(x, 0, utile, height() - 1) : QRectF(x, 11, utile, 23));
        p.setFont(ft);
        p.setPen(m_fait ? doux : encre);
        p.drawText(rt, debut, titre);
        if (!detail.isEmpty()) {
            p.setFont(police(TEXTE, 12.5));
            p.setPen(doux);
            // la référence d'abord : un long détail peut être coupé, pas elle
            const QString d = note.reference.isEmpty() ? detail : note.reference + "  ·  " + detail;
            p.drawText(miroir(QRectF(x, 34, utile, 19)), debut, QFontMetricsF(p.font()).elidedText(d, Qt::ElideRight, utile));
        }
        if (m_trait > 0) {   // barrée d'un fil cousu
            QPen fil(ORANGE, 2, Qt::CustomDashLine, Qt::RoundCap);
            fil.setDashPattern({3, 2.4});
            p.setPen(fil);
            const double l = qMin(mt.horizontalAdvance(titre), utile) * m_trait, y = rt.center().y() + 1;
            p.drawLine(QPointF(arabe ? rt.right() : rt.left(), y), QPointF(arabe ? rt.right() - l : rt.left() + l, y));
        }
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const bool r = zoneRond().adjusted(-10, -14, 10, 14).contains(e->position());
        const bool c = !m_fait && zoneCloche().contains(e->position());
        if (r != m_survolRond || c != m_survolCloche) {
            m_survolRond = r;
            m_survolCloche = c;
            update();
            const QString aide = r ? (m_fait ? "Remettre dans la liste" : "C'est fait")
                                 : c ? "Me le rappeler plus tard" : ouvrable() ? "Ouvrir la fiche" : "";
            setToolTip(Langue::tr(aide));
        }
        setCursor(r || c || (ouvrable() && !m_fait) ? Qt::PointingHandCursor : Qt::ArrowCursor);
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton || !rect().contains(e->position().toPoint())) return;
        if (zoneRond().adjusted(-10, -14, 10, 14).contains(e->position())) { if (coche) coche(!m_fait); }
        else if (m_fait) return;
        else if (zoneCloche().contains(e->position())) { if (rappel) rappel(); }
        else if (ouvrable() && ouvre) ouvre();
    }
    void mousePressEvent(QMouseEvent *) override {}
    void enterEvent(QEnterEvent *) override { m_dessus = true; update(); }
    void leaveEvent(QEvent *) override { m_dessus = m_survolRond = m_survolCloche = false; update(); }
    void focusInEvent(QFocusEvent *e) override { QWidget::focusInEvent(e); update(); }
    void focusOutEvent(QFocusEvent *e) override { QWidget::focusOutEvent(e); update(); }
    void keyPressEvent(QKeyEvent *e) override
    {
        const int k = e->key();
        if (k == Qt::Key_Space) { if (coche) coche(!m_fait); }
        else if ((k == Qt::Key_Return || k == Qt::Key_Enter) && !m_fait && ouvrable()) { if (ouvre) ouvre(); }
        else if (k == Qt::Key_R && !m_fait) { if (rappel) rappel(); }
        else if ((k == Qt::Key_Down || k == Qt::Key_Up) && voisine) voisine(k == Qt::Key_Down ? 1 : -1);
        else QWidget::keyPressEvent(e);
    }

private:
    bool ouvrable() const { return !note.perso(); }
    // « Livrer · Boutique Yasmine » : on sait quoi faire sans lire le détail
    QString titreAffiche() const
    {
        if (note.perso()) return note.titre;
        const QString quoi = note.genre == NoteAFaire::Livreur ? QString("Choisir le livreur") : NotesAFaire::nomGenre(note.genre);
        return Langue::tr(quoi) + "  ·  " + Langue::tr(note.titre);
    }
    QRectF miroir(const QRectF &r) const { return Langue::arabe() ? QRectF(width() - r.right(), r.top(), r.width(), r.height()) : r; }
    QRectF zoneRond() const { return miroir(QRectF(16, (height() - 23) / 2.0 - 0.5, 23, 23)); }
    QRectF zoneCloche() const { return miroir(QRectF(width() - 44, (height() - 34) / 2.0 - 0.5, 34, 34)); }
    double finTexte() const
    {
        double l = 14;
        if (!m_annuler->isHidden()) l += m_annuler->width() + 4;
        if (!m_suite->isHidden()) l += m_suite->width() + 4;
        return width() - l - 8;
    }
    QPushButton *bouton(const QString &texte, const QString &style)
    {
        auto *b = new QPushButton(texte, this);
        b->setStyleSheet(style);
        b->setCursor(Qt::PointingHandCursor);
        b->hide();
        return b;
    }
    void placer()
    {
        const bool suiteVisible = m_fait && !m_reglee && note.suite != NoteAFaire::Aucune;
        m_annuler->setVisible(m_fait);
        m_suite->setVisible(suiteVisible);
        double x = width() - 12;
        for (QPushButton *b : {m_suite, m_annuler}) {
            if (b->isHidden()) continue;
            b->ensurePolished();
            b->resize(b->sizeHint().width(), 30);
            x -= b->width();
            b->move(miroir(QRectF(x, (height() - 31) / 2.0, b->width(), 30)).topLeft().toPoint());
            x -= 4;
        }
        update();
    }
    bool m_fait, m_reglee;
    bool m_dessus = false, m_survolRond = false, m_survolCloche = false;
    double m_trait = 0;
    QDateTime m_rappel;
    QVariantAnimation m_anim;
    QPushButton *m_suite, *m_annuler;
};

//  La fenêtre
MaListe::MaListe(QWidget *parent, const QString &prenom, const QList<NoteAFaire> &notes, bool connexion)
    : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint), m_prenom(prenom), m_notes(notes)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle("Ma liste à faire");
    setProperty("_cadreFait", true);         // déjà au style de l'application (design/cadre.cpp)
    setProperty("fenetreAjustee", true);     // taille calculée ici (main.cpp)
    construire(connexion);
    remplir();

    const QRect ecran = (parent ? parent->screen() : screen())->availableGeometry();
    const QRect autour = parent ? parent->window()->frameGeometry() : ecran;
    m_contenu->adjustSize();
    const int besoin = 2 * MARGE_LISTE + 168 + m_contenu->sizeHint().height() + 122;
    const int h = qMin(qBound(480, besoin, 780), qMin(ecran.height(), autour.height()) - 8);
    resize(qMin(LARGEUR + 2 * MARGE_LISTE, ecran.width() - 16), h);
    move(qBound(ecran.left(), autour.center().x() - width() / 2, ecran.right() - width()),
         qBound(ecran.top(), autour.center().y() - height() / 2, ecran.bottom() - height()));
}

void MaListe::construire(bool connexion)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(MARGE_LISTE, MARGE_LISTE, MARGE_LISTE, MARGE_LISTE);
    v->setSpacing(0);

    m_entete = new EnteteListe(this);
    v->addWidget(m_entete);
    const MaJournee j = NotesAFaire::maJournee();
    QString ligne = jourEcrit(QDate::currentDate());
    if (j.prevue && j.repos) ligne += "  ·  " + Langue::tr("Jour de repos");
    else if (j.prevue) {
        ligne += "  ·  " + j.debut + " – " + j.fin;
        if (!j.tache.isEmpty()) ligne += "  ·  " + j.tache;
    }
    m_entete->definir(m_prenom.isEmpty() ? Langue::tr("Votre journée") : Langue::tr("Votre journée") + (Langue::arabe() ? "، " : ", ") + m_prenom,
                      ligne);

    auto *fermer = new QPushButton(this);
    fermer->setIcon(iconeQt("plus", PAPIER, 2.2));
    // une croix : le « + » tourné, dessiné une fois
    {
        QPixmap px(QSize(20, 20) * devicePixelRatioF());
        px.setDevicePixelRatio(devicePixelRatioF());
        px.fill(Qt::transparent);
        QPainter p(&px);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(PAPIER, 2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(5, 5), QPointF(15, 15));
        p.drawLine(QPointF(15, 5), QPointF(5, 15));
        p.end();
        fermer->setIcon(QIcon(px));
    }
    fermer->setIconSize(QSize(20, 20));
    fermer->setFixedSize(34, 34);
    fermer->setObjectName("croixListe");
    fermer->setProperty("role", "croix");
    fermer->setToolTip("Fermer");
    fermer->setFocusPolicy(Qt::NoFocus);
    fermer->setCursor(Qt::PointingHandCursor);
    fermer->setStyleSheet("QPushButton{background:#0F6F74;border:none;border-radius:17px;}QPushButton:hover{background:#E2712B;}");
    connect(fermer, &QPushButton::clicked, this, &QDialog::reject);

    m_defilement = new QScrollArea(this);
    m_defilement->setWidgetResizable(true);
    m_defilement->setFrameShape(QFrame::NoFrame);
    m_defilement->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_defilement->setFocusPolicy(Qt::NoFocus);
    m_defilement->setStyleSheet("QScrollArea{background:transparent;border:none;}"
                                "QScrollBar:vertical{background:transparent;width:8px;margin:6px 0;}"
                                "QScrollBar::handle:vertical{background:#DCD2C1;border-radius:4px;min-height:40px;}"
                                "QScrollBar::add-line,QScrollBar::sub-line{height:0;}"
                                "QScrollBar::add-page,QScrollBar::sub-page{background:transparent;}");
    m_defilement->viewport()->setAutoFillBackground(false);
    v->addWidget(m_defilement, 1);

    // ---- un rappel écrit à la main ----
    auto *ajout = new QHBoxLayout;
    ajout->setContentsMargins(24, 10, 24, 0);
    ajout->setSpacing(8);
    m_saisie = new QLineEdit;
    m_saisie->setPlaceholderText("Ajouter un rappel pour moi...");
    m_saisie->setMaxLength(NotesAFaire::LONGUEUR_PERSO);
    m_saisie->setFixedHeight(38);
    m_saisie->setStyleSheet("QLineEdit{background:#FFFDF8;border:1px solid #DCD2C1;border-radius:10px;padding:0 12px;color:#16363A;"
                            "font-family:'DS Manrope';font-size:13px;}QLineEdit:focus{border:1.5px solid #13878A;}");
    connect(m_saisie, &QLineEdit::returnPressed, this, &MaListe::ajouterRappelPerso);
    static const QStringList JOURS = {"Aujourd'hui", "Demain", "Dans une semaine", "Sans date"};
    m_jour = new QPushButton(JOURS[0]);
    m_jour->setProperty("role", "secondaire");
    m_jour->setIcon(iconeQt("calendrier", PETROLE, 2));
    m_jour->setToolTip("Pour quel jour ?");
    auto *menu = new QMenu(m_jour);
    menu->setStyleSheet(styleMenu());
    for (int i = 0; i < JOURS.size(); ++i)
        menu->addAction(JOURS[i], this, [this, i] {
            m_choixJour = i;
            m_jour->setText(JOURS[i]);
            m_saisie->setFocus();
        });
    // pas de setMenu : la petite flèche de Windows casserait le style commun des boutons
    connect(m_jour, &QPushButton::clicked, this, [this, menu] { menu->popup(m_jour->mapToGlobal(QPoint(0, m_jour->height() + 4))); });
    auto *ajouter = new QPushButton("Ajouter");
    ajouter->setProperty("role", "secondaire");
    connect(ajouter, &QPushButton::clicked, this, &MaListe::ajouterRappelPerso);
    ajout->addWidget(m_saisie, 1);
    ajout->addWidget(m_jour);
    ajout->addWidget(ajouter);
    v->addLayout(ajout);

    auto *bas = new QHBoxLayout;
    bas->setContentsMargins(24, 14, 24, 20);
    if (connexion) {
        auto *plus = new QCheckBox("Ne plus l'ouvrir aujourd'hui");
        plus->setCursor(Qt::PointingHandCursor);
        plus->setStyleSheet("QCheckBox{color:#4B6461;font-family:'DS Manrope';font-size:13px;spacing:8px;background:transparent;}"
                            "QCheckBox::indicator{width:16px;height:16px;border:1px solid #DCD2C1;border-radius:5px;background:white;}"
                            "QCheckBox::indicator:hover{border-color:#13878A;}"
                            "QCheckBox::indicator:checked{background:#13878A;border:1px solid #13878A;image:url(:/icons/coche.png);}");
        connect(plus, &QCheckBox::toggled, this, [](bool oui) { NotesAFaire::pasAujourdhui(oui); });
        bas->addWidget(plus);
    }
    bas->addStretch();
    auto *commencer = new QPushButton(connexion ? "Commencer" : "Fermer");
    commencer->setProperty("role", "principal");
    connect(commencer, &QPushButton::clicked, this, &QDialog::accept);
    bas->addWidget(commencer);
    v->addLayout(bas);
    for (QPushButton *b : {m_jour, ajouter, commencer}) {
        b->setFixedHeight(Fenetre::HAUTEUR_BOUTON);
        b->setCursor(Qt::PointingHandCursor);
        b->setAutoDefault(b == commencer);   // Entrée : seulement si « Commencer » a le focus
    }
    commencer->setFocus();
    setStyleSheet(Fenetre::styleBoutons());
    fermer->raise();

    connect(this, &QDialog::finished, this, [this] {
        const bool tout = m_coche && std::all_of(m_lignes.cbegin(), m_lignes.cend(), [](LigneTache *l) { return l->fait(); });
        if (tout && toutFait) toutFait();
    });
}

void MaListe::titreSection(const QString &texte, int nombre)
{
    auto *l = new QLabel(QString("%1  <span style='color:#8C918A;font-weight:600;'>%2</span>").arg(texte).arg(nombre));
    l->setTextFormat(Qt::RichText);
    l->setStyleSheet("color:#16363A;font-family:'DS Playfair Bold';font-size:17px;background:transparent;");
    l->setContentsMargins(2, m_pile->count() ? 12 : 0, 2, 2);
    m_pile->addWidget(l);
}

LigneTache *MaListe::ajouterLigne(const NoteAFaire &n, bool fait, bool reglee)
{
    auto *l = new LigneTache(n, fait, reglee, m_contenu);
    l->coche = [this, l](bool f) { cocher(l, f); };
    l->rappel = [this, l] { choisirRappel(l); };
    l->voisine = [this, l](int sens) {
        LigneTache *v = m_lignes.value(m_lignes.indexOf(l) + sens);
        if (!v) return;
        v->setFocus();
        m_defilement->ensureWidgetVisible(v, 0, 40);
    };
    l->ouvre = [this, n] {
        const auto f = ouvrirFiche;
        accept();
        if (f) f(n);
    };
    l->suite = [this, n] {
        if (!mettreAJourFiche) return;
        if (n.suite == NoteAFaire::OuvrirAchats) {   // ouvre une page : la liste laisse la place
            const auto f = mettreAJourFiche;
            accept();
            f(n);
            return;
        }
        mettreAJourFiche(n);
        if (change) change();
        QTimer::singleShot(0, this, [this] { relire(); });   // plus tard : le bouton cliqué est dans la ligne remplacée
    };
    m_pile->addWidget(l);
    m_lignes << l;
    return l;
}

void MaListe::remplir()
{
    const int haut = m_defilement->verticalScrollBar()->value();
    m_lignes.clear();
    m_contenu = new QWidget;
    m_contenu->setObjectName("contenuListe");
    m_contenu->setStyleSheet("QWidget#contenuListe{background:transparent;}");
    m_pile = new QVBoxLayout(m_contenu);
    m_pile->setContentsMargins(24, 18, 24, 8);
    m_pile->setSpacing(5);

    QHash<QString, QDateTime> rappels;
    for (const RappelNote &r : NotesAFaire::rappels()) rappels.insert(r.cle, r.quand);

    // les notes cochées depuis l'ouverture passent en bas, dans « Fait aujourd'hui »
    const QList<NoteJetee> faites = NotesAFaire::faitesAujourdhui();
    m_notes.removeIf([&faites](const NoteAFaire &n) {
        return std::any_of(faites.cbegin(), faites.cend(), [&n](const NoteJetee &j) { return j.note.cle == n.cle; });
    });

    static const QList<QPair<NoteAFaire::Urgence, QString>> SECTIONS = {
        {NoteAFaire::Urgent, "À faire maintenant"}, {NoteAFaire::Bientot, "Bientôt"}, {NoteAFaire::Calme, "Quand vous aurez le temps"}};
    const int limite = m_toutVoir || m_notes.size() <= MAX_LIGNES + 1 ? int(m_notes.size()) : MAX_LIGNES;
    int montrees = 0;
    for (const auto &s : SECTIONS) {
        const int combien = int(std::count_if(m_notes.cbegin(), m_notes.cend(), [&s](const NoteAFaire &n) { return n.urgence == s.first; }));
        if (combien == 0 || montrees >= limite) continue;
        titreSection(s.second, combien);
        for (const NoteAFaire &n : std::as_const(m_notes)) {
            if (n.urgence != s.first || montrees >= limite) continue;
            ajouterLigne(n, false, false)->definirRappel(rappels.value(n.cle));
            ++montrees;
        }
    }
    if (montrees < m_notes.size()) {
        auto *voir = new QPushButton(QString("Voir les %1 autres").arg(m_notes.size() - montrees));
        voir->setProperty("role", "secondaire");
        voir->setFixedHeight(Fenetre::HAUTEUR_BOUTON);
        voir->setCursor(Qt::PointingHandCursor);
        voir->setAutoDefault(false);
        connect(voir, &QPushButton::clicked, this, [this] { m_toutVoir = true; QTimer::singleShot(0, this, [this] { remplir(); }); });
        m_pile->addSpacing(4);
        m_pile->addWidget(voir, 0, Qt::AlignHCenter);
    }
    if (m_notes.isEmpty()) {
        const QStringList phrases = faites.isEmpty()
                                        ? QStringList{"Rien à faire pour le moment.", "Écrivez un rappel ci-dessous si vous voulez garder quelque chose en tête."}
                                        : QStringList{"Tout est fait pour aujourd'hui."};
        m_pile->addSpacing(faites.isEmpty() ? 40 : 14);
        for (const QString &phrase : phrases) {
            auto *l = new QLabel(phrase);
            l->setAlignment(Qt::AlignCenter);
            l->setWordWrap(true);
            l->setStyleSheet("color:#4B6461;font-family:'DS Manrope';font-size:14px;background:transparent;");
            m_pile->addWidget(l);
        }
        m_pile->addSpacing(14);
    }
    if (!faites.isEmpty()) {
        titreSection("Fait aujourd'hui", int(faites.size()));
        for (const NoteJetee &j : faites) ajouterLigne(j.note, true, j.reglee);
    }
    m_pile->addStretch();
    m_defilement->setWidget(m_contenu);      // l'ancien contenu est supprimé
    m_contenu->setAutoFillBackground(false);
    m_defilement->viewport()->setAutoFillBackground(false);
    QTimer::singleShot(0, this, [this, haut] { m_defilement->verticalScrollBar()->setValue(haut); });
    majAvancement();
}

void MaListe::relire()
{
    m_notes = NotesAFaire::maListe();
    remplir();
}

void MaListe::majAvancement()
{
    int faites = 0;
    for (LigneTache *l : std::as_const(m_lignes)) faites += l->fait();
    const int cachees = int(m_notes.size()) - int(std::count_if(m_lignes.cbegin(), m_lignes.cend(), [this](LigneTache *l) {
        return std::any_of(m_notes.cbegin(), m_notes.cend(), [l](const NoteAFaire &n) { return n.cle == l->note.cle; }); }));
    m_entete->avancer(faites, int(m_lignes.size()) + cachees);
}

void MaListe::cocher(LigneTache *l, bool fait)
{
    if (l->fait() == fait) return;
    if (fait) {
        NotesAFaire::jeter(l->note);
        m_coche = true;
        if (l->heure().isValid()) {          // faite : plus besoin de la rappeler
            NotesAFaire::rappeler(l->note, QDateTime());
            l->definirRappel(QDateTime());
            if (rappelsChanges) rappelsChanges();
        }
    } else {
        NotesAFaire::remettre(l->note.cle);
        if (std::none_of(m_notes.cbegin(), m_notes.cend(), [l](const NoteAFaire &n) { return n.cle == l->note.cle; }))
            m_notes << l->note;              // remise depuis « Fait aujourd'hui »
    }
    l->definirFait(fait);
    majAvancement();
    if (change) change();
}

void MaListe::choisirRappel(LigneTache *l)
{
    QMenu menu(this);
    menu.setStyleSheet(styleMenu());
    const QDateTime maintenant = QDateTime::currentDateTime();
    auto choix = [&](const QString &texte, const QDateTime &quand) {
        menu.addAction(texte, this, [this, l, quand] {
            NotesAFaire::rappeler(l->note, quand);
            l->definirRappel(quand);
            if (rappelsChanges) rappelsChanges();
        });
    };
    choix("Dans 1 heure", maintenant.addSecs(3600));
    choix("Dans 3 heures", maintenant.addSecs(3 * 3600));
    choix("Demain matin", QDateTime(maintenant.date().addDays(1), QTime(8, 30)));
    if (l->heure().isValid()) {
        menu.addSeparator();
        choix("Enlever le rappel", QDateTime());
    }
    menu.exec(l->sousCloche());
}

void MaListe::ajouterRappelPerso()
{
    if (m_saisie->text().trimmed().isEmpty()) {
        m_saisie->setFocus();
        return;
    }
    const QDate aujourdhui = QDate::currentDate();
    NoteAFaire n;
    n.titre = m_saisie->text();
    n.echeance = m_choixJour == 0 ? aujourdhui : m_choixJour == 1 ? aujourdhui.addDays(1) : m_choixJour == 2 ? aujourdhui.addDays(7) : QDate();
    NotesAFaire::enregistrerPerso(n);
    n.urgence = m_choixJour == 0 ? NoteAFaire::Urgent : m_choixJour == 1 ? NoteAFaire::Bientot : NoteAFaire::Calme;
    // en tête de sa section, et visible tout de suite
    m_notes.prepend(n);
    std::stable_sort(m_notes.begin(), m_notes.end(), [](const NoteAFaire &a, const NoteAFaire &b) { return a.urgence > b.urgence; });
    m_saisie->clear();
    remplir();
    for (LigneTache *l : std::as_const(m_lignes))
        if (l->note.cle == n.cle) QTimer::singleShot(30, l, [this, l] { m_defilement->ensureWidgetVisible(l, 0, 40); });
    m_saisie->setFocus();
    if (change) change();
}

void MaListe::resizeEvent(QResizeEvent *e)
{
    QDialog::resizeEvent(e);
    m_fond = QPixmap();
    if (auto *croix = findChild<QPushButton *>("croixListe"))
        croix->move(Langue::arabe() ? MARGE_LISTE + 16 : width() - MARGE_LISTE - 16 - croix->width(), MARGE_LISTE + 16);
}

void MaListe::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Down && !m_lignes.isEmpty()) m_lignes.first()->setFocus();
    else if (e->key() != Qt::Key_Return && e->key() != Qt::Key_Enter) QDialog::keyPressEvent(e);   // Échap ferme
}

void MaListe::paintEvent(QPaintEvent *)
{
    if (m_fond.isNull()) {
        const double dpr = devicePixelRatioF();
        m_fond = QPixmap(size() * dpr);
        m_fond.setDevicePixelRatio(dpr);
        m_fond.fill(Qt::transparent);
        QPainter p(&m_fond);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        const QRectF carte = QRectF(rect()).adjusted(MARGE_LISTE, MARGE_LISTE, -MARGE_LISTE, -MARGE_LISTE);
        p.setBrush(QColor(8, 40, 43, 5));
        for (int i = 1; i <= 16; ++i) {
            const double k = i * 1.15;
            p.drawRoundedRect(carte.adjusted(-k, -k + 4, k, k + 3), RAYON + k, RAYON + k);
        }
        if (ModeSombre::actif()) p.setPen(QPen(ModeSombre::bordure(QColor("#DCD2C1")), 1));   // l'ombre ne se voit pas sur un fond sombre
        p.setBrush(ModeSombre::fond(CREME));
        p.drawRoundedRect(carte, RAYON, RAYON);
    }
    QPainter(this).drawPixmap(0, 0, m_fond);
}
