// =============================================================================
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
// =============================================================================
#include "droits.h"   // droits d'accès selon le poste (module Paramètres)
#include "animations.h"   // v46 : la page monte en apparaissant
#include "clientgraphique.h"
#include "identifiant.h"
#include "pdfmaison.h"
#include "gabarit.h"
#include "mainwindow.h"
#include "fenetres.h"      // fenêtres de message communes (module Design)
#include "confirmation.h"
#include "langue.h"   // module Langue : français / arabe
#include "ui_mainwindow.h"
#include "client.h"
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
#include <QVBoxLayout>
#include <QApplication>
#include <algorithm>
#include <QSignalBlocker>

#include <QColor>
#include <QDate>
#include <QDebug>
#include <QDialog>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QSqlRecord>
#include <QScrollBar>
#include <QStyle>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <functional>
#include <memory>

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

// -----------------------------------------------------------------------------
// 1. INITIALISATION (appelée une seule fois dans le constructeur de MainWindow)
// -----------------------------------------------------------------------------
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

// -----------------------------------------------------------------------------
// 2. PLEIN ÉCRAN : la page suit la taille de la fenêtre (même principe que placerElementsEquipements)
// -----------------------------------------------------------------------------
void MainWindow::placerElementsClients()
{
    // la fiche couvre toute la page, avec son propre défilement
    if (m_ficheCli) m_ficheCli->setGeometry(ui->pageClients->rect());

    // la page tient dans la fenêtre : seul le tableau défile (le formulaire, lui, a besoin de 860)
    const QSize vue = ui->scrollClients->maximumViewportSize();
    const int H = qMax(ui->formClient->isHidden() ? 640 : 860, vue.height());
    const int barre = H > vue.height() ? ui->scrollClients->verticalScrollBar()->sizeHint().width() : 0;
    const int W = qMax(1090, vue.width() - barre);
    ui->zoneClients->setFixedSize(W, H);
    ui->bgFondCli->setGeometry(0, 0, W, H);

    // ---- en-tête : boutons d'action en haut à droite (gabarit commun) ----
    if (!m_barreCli) {
        ui->quickExportCli->setText("Imprimer");   // même mot que Produits
        m_barreCli = Gabarit::barreActions(ui->btnNouveauCli->parentWidget(),
                                           {m_btnStatsCli, ui->quickExportCli}, ui->btnNouveauCli);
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
        m_carteAdresseCli->setGeometry(24, 470, lC, qMax(190, H - 86 - 12 - 470));
    ui->barreCreditCli->setGeometry(22, 52, lC - 44, 10);
    ui->labelResumeCli->setGeometry(22, 72, lC - 44, 24);
    ui->piedFormCli->setGeometry(0, H - 86, W, 86);
    ui->btnAnnulerCli->move(W - 390, 20);
    ui->btnEnregistrerCli->move(W - 248, 20);
}

// -----------------------------------------------------------------------------
// 3. READ : relit Oracle et reconstruit tout l'affichage du module
// -----------------------------------------------------------------------------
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
    for (const QString &x : {c.getNom(), c.getResponsable(), c.getEmail(), c.getTel(), c.getVille()})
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
        h->addWidget(cellule(c.getNom(), contactVisible ? c.getResponsable() : c.getTel().trimmed(), "#0F6F74", true), 1);
        t->setCellWidget(r, ColBoutique, b);

        const QString tel = c.getTel().trimmed(), mail = c.getEmail().trimmed();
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

// -----------------------------------------------------------------------------
// 4. FORMULAIRE (mainwindow.ui : formClient) : ajout et modification
// -----------------------------------------------------------------------------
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

// -----------------------------------------------------------------------------
// 5. DELETE (l'impression est dans client/impressionclient.cpp)
// -----------------------------------------------------------------------------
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

// -----------------------------------------------------------------------------
// 6. STATISTIQUES
// -----------------------------------------------------------------------------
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

