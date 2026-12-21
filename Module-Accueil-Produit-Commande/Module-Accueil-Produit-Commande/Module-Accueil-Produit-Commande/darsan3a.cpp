// MODULES ACCUEIL + PRODUIT + COMMANDE (un dossier par module) - Dar el san3aa : version autonome (style liquide)
#include "darsan3a.h"
#include "produit.h"
#include "commande.h"
#include "commandechart.h"
#include "accueil.h"
#include "mainwindow.h"
#include "ui_darsan3a.h"

// =============================================================================
//  connection.cpp
// =============================================================================
// (#include "connection.h" : dans ce fichier)

Connection::Connection()
{
    // Vérifier si la connexion par défaut existe déjà pour éviter les doublons
    if (QSqlDatabase::contains(QSqlDatabase::defaultConnection)) {
        db = QSqlDatabase::database(QSqlDatabase::defaultConnection);
    } else {
        db = QSqlDatabase::addDatabase("QODBC");
    }
}

Connection::~Connection()
{
    closeConnection();
}

Connection& Connection::createInstance()
{
    static Connection instance;
    return instance;
}

void Connection::closeConnection()
{
    if (db.isOpen()) {
        db.close();
    }
}

bool Connection::createConnection()
{
    if (db.isOpen()) {
        qDebug() << "Connexion déjà ouverte.";
        return true;
    }

    // Base de l'équipe : DSN ODBC « DS_Projet2A », compte Oracle « projet2a » (sql/01_base_complete.sql y est exécuté).
    // setDatabaseName = le NOM DU DSN ODBC (Panneau ODBC 64 bits), pas le nom de l'utilisateur.
    // Ancien compte de cette version : DSN « RANYME », utilisateur « RANYME ».
    db.setDatabaseName("DS_Projet2A");   // source de données ODBC (64 bits)
    db.setUserName("projet2a");          // utilisateur Oracle commun
    db.setPassword("0000");

    if (db.open()) {
        qDebug() << "Connexion établie avec succès via le DSN : DS_Projet2A";
        return true;
    }

    qDebug() << "Échec de la connexion Oracle :" << db.lastError().text();
    return false;
}


// =============================================================================
//  mainwindow.cpp
// =============================================================================
namespace fichier_mainwindow_cpp {}
using namespace fichier_mainwindow_cpp;
// (#include "mainwindow.h" : dans ce fichier)
#ifdef AVEC_INTRO
#include "intro.h"        // module Intro : animation de fermeture
#endif
#include <QCloseEvent>
#include "ui_darsan3a.h"
// (#include "dialogue.h" : dans ce fichier)
#ifdef AVEC_EMPLOYE
#include "employeinterface.h"
#endif
#ifdef AVEC_CONNEXION
#include "login.h"
#endif
#ifdef AVEC_FOURNISSEUR
#include "fournisseurinterface.h"
#include "stock.h"        // articles du stock + achats (partie métier, dossier fournisseur/)
#endif
#ifdef AVEC_COMMANDE
// (#include "commande.h" : dans ce fichier)
#endif
// (#include "produit.h" : dans ce fichier)
// (#include "produitinterface.h" : dans ce fichier)
// (#include "langue.h" : dans ce fichier)
#ifdef AVEC_AIDE
#include "aideinterface.h"      // module Aide : Darsan3aa chat bot
#endif
// (#include "animations.h" : dans ce fichier)
// (#include "parametresinterface.h" : dans ce fichier)

#include <climits>
#include <memory>
#include <algorithm>

#include <QApplication>
#include <QMouseEvent>
#include <QCoreApplication>
#include <QBrush>
#include <QButtonGroup>
#include <QColor>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDebug>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QVariantAnimation>
#include <QtMath>
// (#include "parametres.h" : dans ce fichier)
#include <QHBoxLayout>
#include <QFontMetrics>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QScrollBar>
#include <QEvent>
#include <QSet>
#include <QShowEvent>
#include <QResizeEvent>
#include <QSpinBox>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QAbstractButton>
#include <QTimer>
#include <QToolTip>
#include <QStyle>
#include <QSignalBlocker>
#include <QToolButton>
#include <QTableWidget>
#include <QStandardItemModel>
#include <QSqlQueryModel>
#include <QLocale>
#include <QPageSize>
#include <QPdfWriter>
#include <QProgressBar>
#include <QTextDocument>
#include <functional>
#include <QDesktopServices>
#include <QDir>
#include <QGraphicsDropShadowEffect>
#include <QPrintDialog>
#include <QPrinter>
#include <QRadioButton>
#include <QUrl>
#include <QCheckBox>
#include <QFont>
#include <QImage>
#include <QLinearGradient>
#include <QPageLayout>
#include <QFileInfo>
// (#include "modules.h" : dans ce fichier)

// =============================================================================
// CONSTRUCTEUR / DESTRUCTEUR (commun)
// =============================================================================

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setMinimumSize(1100, 640);   // en dessous, les éléments se chevaucheraient

    // modules de ce projet (DEFINES += AVEC_... dans le .pro) ; Produits et Commandes sont toujours là
#ifdef AVEC_ACCUEIL
    initialiserModuleAccueil();        // page d'accueil
#endif
    initialiserModuleProduits();
#ifdef AVEC_FOURNISSEUR
    initialiserModuleFournisseurs();   // module Fournisseurs
#endif
#ifdef AVEC_COMMANDE
    initialiserModuleCommandes();      // module Commandes (avec la livraison)
#endif
#ifdef AVEC_CLIENT
    initialiserModuleClients();        // module Clients
#endif
#ifdef AVEC_EQUIPEMENT
    initialiserModuleEquipements();    // module Équipements
#endif
#ifdef AVEC_FOURNISSEUR
    Stock::preparerBase();             // tables ARTICLE_STOCK et ACHAT (achats aux fournisseurs, pièces des équipements)
#endif
    integrerBalanceArduino();          // Arduino : entrée en stock (balance + couleur), Produits et Commandes
#ifdef AVEC_EMPLOYE
    integrerPointageRfid();            // Arduino : pointage des employés par badge RFID
#endif
    // ---- bouton « Déconnexion » (barre du haut) : même dégradé que les boutons « Enregistrer » ----
    m_btnDeconnexion = new QPushButton("  Déconnexion", ui->topBar);
    m_btnDeconnexion->setIcon(DevisUi::iconeQt("sortie", "#FFFDF8"));
    m_btnDeconnexion->setIconSize(QSize(16, 16));
    m_btnDeconnexion->resize(148, 40);
    m_btnDeconnexion->setCursor(Qt::PointingHandCursor);
    m_btnDeconnexion->setToolTip("Quitter la session et revenir à la page de connexion");
    m_btnDeconnexion->setStyleSheet(
        "QPushButton{color:white;border:none;border-radius:12px;font-family:'DS Manrope';font-size:13px;font-weight:bold;"
        "background:#13878A;}"
        "QPushButton:hover{background:#0F6F74;}"
        "QPushButton:pressed{background:#0F6F74;}");
    m_btnDeconnexion->show();
    connect(m_btnDeconnexion, &QPushButton::clicked, this, &MainWindow::deconnecter);
#ifndef AVEC_CONNEXION
    delete m_btnDeconnexion;   // module seul : pas de page de connexion, donc pas de déconnexion
    m_btnDeconnexion = nullptr;
#endif

    initialiserBasculeTheme();  // barre du haut : interrupteur clair / sombre
    initialiserRecherche();     // barre du haut : loupe qui s'ouvre en champ
    initialiserProfil();       // module Paramètres : clic sur le profil -> « Mon profil »
    initialiserNavigation();   // en dernier : affiche le premier module
    initialiserAnimations();   // module Design : bandeau des métiers, sidebar animée, transitions

    // L'application démarre sur la page de connexion
    ui->stackApp->setCurrentWidget(ui->pageLogin);
    setWindowTitle("Dar el San3aa - Connexion");
}

MainWindow::~MainWindow()
{
    delete ui;
}

// Fermeture de l'application : le logo se recompose sur fond pétrole (« À bientôt »), puis on quitte
void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_fermetureJouee || !isVisible()) {
        QMainWindow::closeEvent(event);
        return;
    }
#ifdef AVEC_INTRO
    event->ignore();
    m_fermetureJouee = true;
    auto *fermeture = new Intro(nullptr, Intro::Fermeture);
    connect(fermeture, &Intro::terminee, qApp, [] { QApplication::quit(); });
    fermeture->afficher();
    fermeture->demarrer();
    QTimer::singleShot(420, this, [this] { hide(); });   // l'écran pétrole couvre déjà l'application
#else
    QMainWindow::closeEvent(event);
#endif
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
#ifdef AVEC_EMPLOYE
    if (m_employe)
        m_employe->actualiserTableau();   // (module Employé) relit Oracle à chaque affichage de la fenêtre
#endif
}

// Plein écran / redimensionnement : chaque partie replace ses éléments
void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    placerElementsCommuns();
#ifdef AVEC_EMPLOYE
    placerElementsEmployes();
#endif
    placerElementsProduits();
#ifdef AVEC_COMMANDE
    QTimer::singleShot(0, this, [this] { placerElementsCommandes(); });   // module Commande : plein écran
#endif
#ifdef AVEC_CLIENT
    QTimer::singleShot(0, this, [this] { placerElementsClients(); });     // module Client : plein écran
#endif
#ifdef AVEC_EQUIPEMENT
    QTimer::singleShot(0, this, [this] { placerElementsEquipements(); }); // module Équipements : plein écran
#endif
    if (colonnesCartes() != m_colonnes && moduleActif(ui->pageProduits))
        afficherProduits();   // on ne relit la base que si le nombre de colonnes change
}

// L'interface est dessinée pour 1280 x 820 : la sidebar, la barre du haut et les pages
// suivent la taille réelle de la fenêtre
void MainWindow::placerElementsCommuns()
{
    const int L = ui->centralwidget->width();
    const int H = ui->centralwidget->height();
    ui->stackApp->setGeometry(0, 0, L, H);

    // Page de connexion (code dans login.cpp)
#ifdef AVEC_CONNEXION
    if (m_login)
        m_login->placerElements(L, H);
#endif

    // Application : fond, sidebar (vague en bas), barre du haut, zone des modules
    // navigation en haut : la barre prend toute la largeur, les modules aussi (plus de sidebar)
    const int xs = m_barreNav ? 0 : 190;
    const int HB = m_barreNav ? 78 : 58;    // hauteur de la barre du haut (plus haute avec la navigation en haut)
    const int dy = (HB - 58) / 2;           // les éléments dessinés pour 58 px restent centrés
    ui->fondPage->setGeometry(xs, HB, L - xs, H - HB);
    ui->sidebar->setGeometry(0, 0, 190, H);
    ui->vague->setGeometry(0, qMax(660, H - 220), 190, 230);   // jamais sur les boutons du menu
    ui->topBar->setGeometry(xs, 0, L - xs, HB);
    const int lb = L - xs;   // largeur de la barre du haut
    // à droite : Déconnexion, puis le profil et la cloche
    const int lDeco = m_btnDeconnexion ? m_btnDeconnexion->width() + 12 : 0;
    if (m_btnDeconnexion) m_btnDeconnexion->move(lb - 22 - m_btnDeconnexion->width(), (HB - m_btnDeconnexion->height()) / 2);
    ui->profilFrame->move(lb - 217 - lDeco, 7 + dy);
    ui->btnNotifications->move(lb - 275 - lDeco, 7 + dy);
    ui->badgeNotif->move(lb - 249 - lDeco, 5 + dy);
    // à gauche de la cloche : FR / EN / ع, puis « Aide » ; la recherche s'arrête avant
    int xGauche = lb - 275 - lDeco;
    if (m_choixLangue) {
        xGauche -= 12 + m_choixLangue->width();
        m_choixLangue->move(xGauche, 9 + dy);
    }
    if (m_btnAide) {
        xGauche -= 12 + m_btnAide->width();
        m_btnAide->move(xGauche, 7 + dy);
    }
    if (m_basculeTheme) {   // interrupteur clair / sombre, seul à gauche de « Aide »
        xGauche -= 14 + m_basculeTheme->width();
        m_basculeTheme->move(xGauche, (HB - m_basculeTheme->height()) / 2);
    }
    if (m_fondBarre) m_fondBarre->setGeometry(ui->topBar->rect());
    if (m_fondModules) m_fondModules->setGeometry(xs, HB, L - xs, H - HB);
    if (m_barreNav) {
        // logo + nom à gauche, pilules des modules, puis la recherche dans la place qui reste
        m_logoHaut->move(28, (HB - m_logoHaut->height()) / 2);
        m_marqueHaut->move(m_logoHaut->geometry().right() + 16, (HB - m_marqueHaut->height()) / 2);
        m_barreNav->adjustSize();
        const int xNav = m_marqueHaut->geometry().right() + 30;
        m_barreNav->move(xNav, (HB - m_barreNav->height()) / 2);
        if (m_btnRecherche) {   // loupe ronde à gauche de l'interrupteur ; le champ s'ouvre vers la gauche
            xGauche -= 12 + m_btnRecherche->width();
            m_xLoupe = xGauche;
            m_yRecherche = (HB - m_btnRecherche->height()) / 2;
            m_btnRecherche->move(xGauche, m_yRecherche);
            m_largeurMaxRecherche = qBound(0, xGauche - 10 - (m_barreNav->geometry().right() + 18), 340);
            placerRecherche();
        } else {
            const int xRecherche = m_barreNav->geometry().right() + 18;
            const int lRecherche = qMin(360, xGauche - 18 - xRecherche);
            ui->topSearch->setVisible(lRecherche >= 150);
            ui->topSearch->setGeometry(xRecherche, (HB - ui->topSearch->height()) / 2, qMax(150, lRecherche),
                                       ui->topSearch->height());
        }
    } else {
        ui->topSearch->resize(qBound(180, xGauche - 22 - 18, 400), ui->topSearch->height());
    }
#ifdef AVEC_AIDE
    if (m_panneauAide) m_panneauAide->placer(QRect(xs, HB, L - xs, H - HB));
#endif
    // bandeau des métiers (module Design) entre la barre du haut et les modules
    // (pas sur l'Accueil, qui a déjà son ruban de mots)
    const bool bandeauVisible = m_bandeau && !moduleActif(ui->pageAccueil);
    const int hb = bandeauVisible ? 42 : 0;
    if (m_bandeau) {
        m_bandeau->setGeometry(xs, HB, L - xs, 42);
        m_bandeau->setVisible(bandeauVisible);
    }
    ui->fondPage->setGeometry(xs, HB + hb, L - xs, H - HB - hb);
    ui->stackModules->setGeometry(xs, HB + hb, L - xs, H - HB - hb);
    ui->bgFondAcc->setGeometry(0, 0, L - xs, H - HB - hb);   // fond de l'accueil sur toute la page
    if (m_vagueSidebar) m_vagueSidebar->setGeometry(ui->vague->geometry());
    if (m_bordSidebar) m_bordSidebar->setGeometry(190 - 26, 0, 26, H);
    if (m_indicateur && m_boutonActif) m_indicateur->allerA(m_boutonActif, false);
    if (m_rideau) m_rideau->setGeometry(ui->centralwidget->rect());
#ifdef AVEC_ACCUEIL
    QTimer::singleShot(0, this, [this] { placerElementsAccueil(); });   // module Accueil : plein écran
#endif
}

// =============================================================================
// SLOTS GÉNÉRAUX : NAVIGATION (sidebar)
// =============================================================================

void MainWindow::initialiserNavigation()
{
    QPushButton *menu[] = {ui->btnAccueil, ui->btnEmployes, ui->btnProduits, ui->btnCommandes,
                           ui->btnClients, ui->btnFournisseurs, ui->btnEquipements};
    for (QPushButton *b : menu) {
        b->setCheckable(true);
        b->setChecked(false);
        b->setCursor(Qt::PointingHandCursor);
    }

    // Modules intégrés
#ifdef AVEC_ACCUEIL
    connect(ui->btnAccueil, &QPushButton::clicked, this, [this]() {
        afficherModule(ui->pageAccueil, ui->btnAccueil);
        actualiserAccueil();
    });
#endif

#ifdef AVEC_EMPLOYE
    connect(ui->btnEmployes, &QPushButton::clicked, this, &MainWindow::afficherEmployes);
#endif
    connect(ui->btnProduits, &QPushButton::clicked, this, [this]() {
        afficherModule(ui->pageProduits, ui->btnProduits);
        afficherProduits();
    });

#ifdef AVEC_FOURNISSEUR
    connect(ui->btnFournisseurs, &QPushButton::clicked, this, [this]() {
        afficherModule(m_pageFournisseurs, ui->btnFournisseurs);
        m_fournisseurs->refreshFromDb();
    });
#endif

#ifdef AVEC_COMMANDE
    connect(ui->btnCommandes, &QPushButton::clicked, this, [this]() {
        afficherModule(m_pageCommandes, ui->btnCommandes);
        fermerFormulaireCommande();
        afficherCommandes();
        QTimer::singleShot(0, this, [this] { placerElementsCommandes(); });
    });
#endif

#ifdef AVEC_CLIENT
    connect(ui->btnClients, &QPushButton::clicked, this, [this]() {
        afficherModule(ui->pageClients, ui->btnClients);
        fermerFormulaireClient();
        actualiserClients();
        QTimer::singleShot(0, this, [this] { placerElementsClients(); });
    });
#endif

#ifdef AVEC_EQUIPEMENT
    connect(ui->btnEquipements, &QPushButton::clicked, this, [this]() {
        afficherModule(m_pageEquipements, ui->btnEquipements);
        actualiserEquipements();
        QTimer::singleShot(0, this, [this] { placerElementsEquipements(); });
    });
#endif

    afficherModule(ui->pageAccueil, ui->btnAccueil);   // premier module affiché après la connexion
}

// Affiche une page du stackModules et sélectionne son bouton dans la sidebar
void MainWindow::afficherModule(QWidget *page, QPushButton *bouton)
{
    // module Design : l'ancienne page s'efface derrière un fil qui traverse l'écran
    QWidget *ancienne = ui->stackModules->currentWidget();
    if (m_transition && isVisible() && ancienne && ancienne != page && ui->stackApp->currentWidget() == ui->pageApp)
        m_transition->lancer(ui->stackModules->grab(), ui->stackModules->geometry(), ui->stackModules);
    const bool etaitAccueil = ancienne == ui->pageAccueil;

    if (m_boutonActif)
        m_boutonActif->setChecked(false);
    m_boutonActif = bouton;
    bouton->setChecked(true);
    ui->stackModules->setCurrentWidget(page);
    if (m_indicateur) m_indicateur->allerA(bouton, isVisible());   // la pastille glisse jusqu'au bouton
    if (m_bandeau) m_bandeau->setMots(motsDuModule(page));        // les métiers du module défilent
    if (etaitAccueil != (page == ui->pageAccueil))                 // le bandeau apparaît / disparaît
        placerElementsCommuns();
    if (m_transition && m_transition->isVisible()) m_transition->raise();
#ifdef AVEC_ACCUEIL
    if (page == ui->pageAccueil)   // module Accueil (dossier accueil/) : plein écran
        QTimer::singleShot(0, this, [this] { placerElementsAccueil(); });
#endif

    // La recherche du haut repart vide et s'adapte au module affiché
    {
        QSignalBlocker bloque(ui->topSearch);
        ui->topSearch->clear();
    }
    if (m_btnRecherche && !ui->topSearch->hasFocus()) ouvrirRecherche(false);
    if (page == ui->pageAccueil)
        ui->topSearch->setPlaceholderText("Rechercher...");
    else if (page == m_pageEmployes || page == m_pageFormEmploye || page == m_pageEmploiTempsEmploye || page == m_pageStatsEmploye)
        ui->topSearch->setPlaceholderText("Rechercher un employé...");
    else if (page == ui->pageProduits)
        ui->topSearch->setPlaceholderText("Rechercher un article, une matière, une couleur...");
    else if (page == m_pageFournisseurs)
        ui->topSearch->setPlaceholderText("Rechercher un fournisseur...");
    else if (page == m_pageCommandes)
        ui->topSearch->setPlaceholderText("Rechercher une commande, un client...");
    else if (page == ui->pageClients)
        ui->topSearch->setPlaceholderText("Rechercher un client...");
    else if (page == m_pageEquipements)
        ui->topSearch->setPlaceholderText("Rechercher un équipement, une marque, un n° de série...");
}

bool MainWindow::moduleActif(QWidget *page) const
{
    return ui->stackModules->currentWidget() == page;
}

// =============================================================================
// MODULE ACCUEIL : tout le code est dans le dossier accueil/
//   (accueil = métier / SQL, accueilinterface = graphique / placement)
// =============================================================================

// =============================================================================
// MODULE LOGIN + MODULE EMPLOYE (intégration)
// Tout le code est dans login.cpp / login.h et dans le dossier employe/ (employe = métier,
// employeinterface = graphique).
// main.cpp crée les deux objets et appelle integrerLogin() / integrerEmploye().
// =============================================================================

namespace fichier_mainwindow_cpp {
QString styleDefilementEmploye()
{
    return "QScrollArea { background: transparent; border: none; } "
           "QScrollBar:vertical { background: #FAF6EF; width: 10px; margin: 0px; border-radius: 5px; } "
           "QScrollBar::handle:vertical { background: #13878A; min-height: 30px; border-radius: 5px; } "
           "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; border: none; } "
           "QScrollBar:horizontal { background: #FAF6EF; height: 10px; margin: 0px; border-radius: 5px; } "
           "QScrollBar::handle:horizontal { background: #13878A; min-width: 30px; border-radius: 5px; } "
           "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; border: none; }";
}
}

#ifdef AVEC_CONNEXION
void MainWindow::integrerLogin(Login *login)
{
    m_login = login;
    connect(m_login, &Login::connexionReussie, this, &MainWindow::ouvrirApplication);
    ui->stackApp->setCurrentWidget(ui->pageLogin);
}
#endif // AVEC_CONNEXION

// « Déconnexion » : confirmation (fenêtre au bandeau en dégradé), puis retour à la page de connexion
// =============================================================================
// MODULE PARAMÈTRES : profil de l'utilisateur (dossier parametres/)
//   Clic sur le profil, en haut à droite : photo, informations, langue, sons, mode clair / sombre.
//   Chaque utilisateur retrouve ses réglages à la connexion (Parametres::ouvrirSession).
// =============================================================================
namespace fichier_mainwindow_cpp {
// Le cadre du profil se comporte comme un bouton
class ClicProfil : public QObject
{
public:
    ClicProfil(QWidget *cadre, std::function<void()> action) : QObject(cadre), m_action(std::move(action))
    {
        cadre->installEventFilter(this);
    }
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::MouseButtonRelease) {
            auto *m = static_cast<QMouseEvent *>(e);
            auto *w = static_cast<QWidget *>(o);
            if (m->button() == Qt::LeftButton && w->rect().contains(m->position().toPoint())) {
                m_action();
                return true;
            }
        }
        return QObject::eventFilter(o, e);
    }
private:
    std::function<void()> m_action;
};
} // namespace

void MainWindow::initialiserProfil()
{
    // un clic sur le compte (photo + prénom) ouvre « Mon profil »
    ui->profilFrame->setCursor(Qt::PointingHandCursor);
    ui->profilFrame->setToolTip("Mon profil et mes paramètres (langue, sons, mode sombre)");
    ui->profilFrame->setAttribute(Qt::WA_Hover);
    ui->profilFrame->setStyleSheet(ui->profilFrame->styleSheet()
                                   + "QFrame#profilFrame:hover{background:#F3EDE3;border:1px solid #DCD2C1;}");
    for (QWidget *enfant : {static_cast<QWidget *>(ui->iconCompte), static_cast<QWidget *>(ui->labelNomCompte),
                            static_cast<QWidget *>(ui->labelStatutCompte)})
        enfant->setAttribute(Qt::WA_TransparentForMouseEvents);   // le clic arrive au cadre
    ui->iconCompte->setScaledContents(false);
    new ClicProfil(ui->profilFrame, [this] { ouvrirProfil(); });
    // choix de la langue (FR / EN / ع) : seulement dans « Mon profil », plus dans la barre du haut
#ifdef AVEC_AIDE
    initialiserAide();         // module Aide : bouton « Aide » + chatbot
#endif
}

namespace fichier_mainwindow_cpp {
// Interrupteur clair / sombre de la barre du haut : pastille orange avec un soleil à gauche (clair),
// pastille blanche avec une lune à droite (sombre). Suit aussi le choix fait dans « Mon compte ».
class BasculeTheme : public QAbstractButton
{
public:
    explicit BasculeTheme(QWidget *parent) : QAbstractButton(parent)
    {
        setFixedSize(66, 36);
        setCursor(Qt::PointingHandCursor);
        m_cible = ModeSombre::actif();
        m_pos = m_cible ? 1.0 : 0.0;
        m_anim.setDuration(260);
        m_anim.setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(&m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_pos = v.toDouble();
            update();
        });
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const bool sombre = ModeSombre::actif();
        if (sombre != m_cible) {   // le thème a changé (ici ou dans « Mon compte ») : la pastille glisse
            m_cible = sombre;
            m_anim.stop();
            m_anim.setStartValue(m_pos);
            m_anim.setEndValue(sombre ? 1.0 : 0.0);
            m_anim.start();
        }
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        p.setPen(QPen(QColor(255, 255, 255, underMouse() ? 120 : 70), 1));
        p.setBrush(QColor(255, 255, 255, int(70 - 40 * m_pos)));
        p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
        // petits points du côté libre (étoiles la nuit, lumière le jour)
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 150));
        const qreal xLibre = r.left() + 10 + (1.0 - m_pos) * (r.width() - 30);
        p.drawEllipse(QPointF(xLibre + 4, r.center().y() - 5), 1.4, 1.4);
        p.drawEllipse(QPointF(xLibre + 9, r.center().y() + 4), 1.1, 1.1);
        // pastille
        const qreal d = r.height() - 6;
        const QRectF k(r.left() + 3 + (r.width() - d - 6) * m_pos, r.top() + 3, d, d);
        QColor fond;
        fond.setRgbF(0.886 + (1.0 - 0.886) * m_pos, 0.443 + (1.0 - 0.443) * m_pos, 0.169 + (1.0 - 0.169) * m_pos);
        p.setBrush(QColor(0, 0, 0, 40));
        p.drawEllipse(k.translated(0, 1.5));
        p.setBrush(fond);
        p.drawEllipse(k);
        const QPointF c = k.center();
        if (m_pos < 0.5) {   // soleil blanc
            p.setBrush(Qt::white);
            p.drawEllipse(c, 4.2, 4.2);
            p.setPen(QPen(Qt::white, 1.6, Qt::SolidLine, Qt::RoundCap));
            for (int i = 0; i < 8; ++i) {
                const qreal a = i * M_PI / 4;
                p.drawLine(c + QPointF(qCos(a) * 6.6, qSin(a) * 6.6), c + QPointF(qCos(a) * 9.0, qSin(a) * 9.0));
            }
        } else {             // lune pétrole
            QPainterPath lune;
            lune.addEllipse(c, 7.5, 7.5);
            QPainterPath ombre;
            ombre.addEllipse(c + QPointF(4.2, -3.2), 6.5, 6.5);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#1E5560"));
            p.drawPath(lune.subtracted(ombre));
        }
    }
    void enterEvent(QEnterEvent *e) override { QAbstractButton::enterEvent(e); update(); }
    void leaveEvent(QEvent *e) override { QAbstractButton::leaveEvent(e); update(); }

private:
    bool m_cible = false;
    qreal m_pos = 0;
    QVariantAnimation m_anim;
};
} // namespace

// Recherche du haut : loupe ronde ; un clic ouvre le champ (il glisse vers la gauche), Échap ou un clic
// ailleurs le referme quand il est vide
void MainWindow::initialiserRecherche()
{
    m_btnRecherche = new QToolButton(ui->topBar);
    m_btnRecherche->setObjectName("btnLoupe");
    m_btnRecherche->setFixedSize(42, 42);
    m_btnRecherche->setCursor(Qt::PointingHandCursor);
    m_btnRecherche->setToolTip("Rechercher");
    {
        QPixmap px(QSize(20, 20) * 3);
        px.setDevicePixelRatio(3);
        px.fill(Qt::transparent);
        QPainter p(&px);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor("#13878A"), 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawEllipse(QPointF(8.5, 8.5), 5.5, 5.5);
        p.drawLine(QPointF(12.6, 12.6), QPointF(17, 17));
        p.end();
        m_btnRecherche->setIcon(QIcon(px));
        m_btnRecherche->setIconSize(QSize(20, 20));
    }
    m_btnRecherche->setStyleSheet(
        "QToolButton#btnLoupe{background:#FAF6EF;border:1px solid #EAE2D5;border-radius:21px;}"
        "QToolButton#btnLoupe:hover{background:#C4ECE2;border-color:#13878A;}");
    m_btnRecherche->show();
    ui->topSearch->hide();
    ui->topSearch->setClearButtonEnabled(true);

    m_animRecherche = new QVariantAnimation(this);
    m_animRecherche->setDuration(240);
    m_animRecherche->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_animRecherche, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_ouvertureRecherche = v.toDouble();
        placerRecherche();
    });
    connect(m_btnRecherche, &QToolButton::clicked, this, [this] {
        if (m_ouvertureRecherche > 0.5 && ui->topSearch->text().isEmpty())
            ouvrirRecherche(false);
        else
            ouvrirRecherche(true);
    });
    auto *echap = new QAction(ui->topSearch);
    echap->setShortcut(Qt::Key_Escape);
    echap->setShortcutContext(Qt::WidgetShortcut);
    ui->topSearch->addAction(echap);
    connect(echap, &QAction::triggered, this, [this] {
        ui->topSearch->clear();
        ouvrirRecherche(false);
        setFocus();
    });
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *ancien, QWidget *) {
        if (ancien == ui->topSearch && ui->topSearch->text().isEmpty()) ouvrirRecherche(false);
    });
}

void MainWindow::ouvrirRecherche(bool ouvrir)
{
    if (!m_animRecherche) return;
    const qreal cible = ouvrir ? 1.0 : 0.0;
    if (ouvrir) {
        ui->topSearch->setFocus();
        ui->topSearch->selectAll();
    }
    if (qFuzzyCompare(m_ouvertureRecherche + 1, cible + 1) && m_animRecherche->state() != QAbstractAnimation::Running)
        return;
    m_animRecherche->stop();
    m_animRecherche->setStartValue(m_ouvertureRecherche);
    m_animRecherche->setEndValue(cible);
    m_animRecherche->start();
}

void MainWindow::placerRecherche()
{
    if (!m_btnRecherche) return;
    const int l = int(m_largeurMaxRecherche * m_ouvertureRecherche);
    const int h = ui->topSearch->height();
    ui->topSearch->setVisible(l > 30);
    ui->topSearch->setGeometry(m_xLoupe - 8 - l, m_yRecherche + (m_btnRecherche->height() - h) / 2, qMax(31, l), h);
    if (ui->topSearch->isVisible()) ui->topSearch->raise();
}

void MainWindow::initialiserBasculeTheme()
{
    auto *b = new BasculeTheme(ui->topBar);
    b->setToolTip("Mode clair / mode sombre");
    m_basculeTheme = b;
    connect(b, &QAbstractButton::clicked, this, [this] {
        Parametres::setSombre(!ModeSombre::actif());
        update();
        m_basculeTheme->update();
        if (moduleActif(ui->pageProduits)) afficherProduits();
    });
    b->show();
}

// Choix de la langue dans la barre du haut : FR / EN / ع (toute l'application, gardé pour l'utilisateur)
void MainWindow::initialiserChoixLangue()
{
    m_choixLangue = new QFrame(ui->topBar);
    m_choixLangue->setObjectName("choixLangue");
    m_choixLangue->setStyleSheet(
        "QFrame#choixLangue{background:#FAF6EF;border:1px solid #EAE2D5;border-radius:20px;}"
        "QFrame#choixLangue QPushButton{border:none;border-radius:16px;color:#4B6461;background:transparent;"
        "font-family:'DS Manrope';font-size:12px;font-weight:bold;min-width:38px;min-height:32px;}"
        "QFrame#choixLangue QPushButton:hover{background:#C4ECE2;color:#13878A;}"
        "QFrame#choixLangue QPushButton:checked{background:#13878A;color:#FFFDF8;}");
    auto *h = new QHBoxLayout(m_choixLangue);
    h->setContentsMargins(3, 3, 3, 3);
    h->setSpacing(2);
    const QList<QPair<QString, int>> choix = {{"FR", Langue::Francais}, {"EN", Langue::Anglais},
                                              {QString::fromUtf8("ع"), Langue::Arabe}};
    const QStringList bulles = {"Français", "English", QString::fromUtf8("العربية")};
    for (int i = 0; i < choix.size(); ++i) {
        auto *b = new QPushButton(choix[i].first);
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(bulles[i]);
        b->setChecked(Parametres::langue() == choix[i].second);
        Langue::ignorer(b);
        h->addWidget(b);
        const int code = choix[i].second;
        connect(b, &QPushButton::clicked, this, [this, code] {
            if (code == Parametres::langue()) return;
            Parametres::setLangue(code);
            apresChangementLangue();
        });
    }
    Langue::ignorer(m_choixLangue);
    m_choixLangue->setLayoutDirection(Qt::LeftToRight);
    m_choixLangue->adjustSize();
    m_choixLangue->show();
}

void MainWindow::majProfilBarre()
{
    const ProfilUtilisateur p = Parametres::profil(m_loginCourant);
    QString nom = p.trouve && !p.prenom.isEmpty() ? p.prenom : p.nomComplet();
    ui->labelNomCompte->setText(nom);
    ui->iconCompte->setPixmap(FenetreProfil::photoBarre(p, ui->iconCompte->width()));
}

void MainWindow::ouvrirProfil()
{
    FenetreProfil fenetre(m_loginCourant, this);
    connect(&fenetre, &FenetreProfil::langueChangee, this, &MainWindow::apresChangementLangue);
    connect(&fenetre, &FenetreProfil::photoChangee, this, [this] {
        majProfilBarre();
#ifdef AVEC_EMPLOYE
        if (m_employe) m_employe->actualiserTableau();   // même photo dans la liste des employés
#endif
    });
    connect(&fenetre, &FenetreProfil::themeChange, this, [this] {
        update();
        if (moduleActif(ui->pageProduits)) afficherProduits();
    });
    fenetre.exec();
}

void MainWindow::apresChangementLangue()
{
    // les pages replacent leurs éléments (les textes n'ont plus la même longueur)
    if (m_btnAide) m_btnAide->setText(Langue::arabe() ? QString::fromUtf8("  مساعدة") : Langue::anglais() ? QString("  Help") : QString("  Aide"));
#ifdef AVEC_AIDE
    if (m_panneauAide) m_panneauAide->changerLangue();   // le chatbot suit la langue de l'application
#endif
    if (m_choixLangue) {                       // FR / EN / ع : suit la langue (connexion d'un autre utilisateur)
        const QList<QPushButton *> b = m_choixLangue->findChildren<QPushButton *>();
        const int codes[] = {Langue::Francais, Langue::Anglais, Langue::Arabe};
        for (int i = 0; i < b.size() && i < 3; ++i) b[i]->setChecked(Parametres::langue() == codes[i]);
    }
    majPilules(false);                         // noms des pilules du haut dans la nouvelle langue
    QResizeEvent e(size(), size());
    resizeEvent(&e);
    if (moduleActif(ui->pageProduits)) afficherProduits();
}

// Commande AJOUTÉE (page Commandes) : guirlande de fanions + confettis + son de fête
void MainWindow::celebrer(const QString &titre, const QString &sousTitre)
{
    Sons::jouer(Sons::Fete);
    Confettis::lancer(ui->centralwidget, titre, sousTitre);
}

void MainWindow::deconnecter()
{
#ifdef AVEC_AIDE
    if (m_panneauAide) m_panneauAide->fermer();   // module Aide : le chatbot se ferme avec la session
#endif
    if (!Dialogue::confirmer(this, "Déconnexion", "Vous êtes sûr(e) de vouloir vous déconnecter ?", "Se déconnecter"))
        return;
    auto fermer = [this]() {
        if (m_pageForm) fermerFormulaire();        // page ouverte dans Produits
        ui->formCommande->hide();                  // formulaire de commande
        ui->passwordEdit->clear();                 // le mot de passe n'est jamais gardé
        ui->stackApp->setCurrentWidget(ui->pageLogin);
        setWindowTitle("Dar el San3aa · Connexion");
        ui->passwordEdit->setFocus();
    };
    // module Design : même rideau qu'à la connexion
    if (m_rideau && isVisible())
        m_rideau->lancer("À bientôt,", ui->labelNomCompte->text().trimmed(), "Merci pour votre travail aujourd'hui.", fermer);
    else
        fermer();
}

// Connexion réussie : on passe de la page de connexion à l'application
void MainWindow::ouvrirApplication(const QString &loginUtilisateur)
{
    // module Paramètres : l'utilisateur retrouve sa langue, ses sons et son mode clair / sombre
    m_loginCourant = loginUtilisateur.trimmed();
    const bool etaitArabe = Langue::arabe();
    Parametres::ouvrirSession(m_loginCourant);
    if (etaitArabe != Langue::arabe()) apresChangementLangue();
    majProfilBarre();
    auto ouvrir = [this, loginUtilisateur]() {
        ui->stackApp->setCurrentWidget(ui->pageApp);
        setWindowTitle("Dar el San3aa");
        if (QPushButton *depart = moduleDeDepart(); depart != ui->btnAccueil && !depart->isChecked())
            depart->click();   // exécutable sans Accueil : on ouvre son module
#ifdef AVEC_EMPLOYE
        if (m_employe)
            m_employe->actualiserTableau();
#endif
#ifdef AVEC_ACCUEIL
        if (moduleActif(ui->pageAccueil)) {
            actualiserAccueil();
            QTimer::singleShot(0, this, [this] { placerElementsAccueil(); });
        }
#endif
    };
    // module Design : les vagues montent, « Bonjour, … », puis le rideau se lève sur l'application
    if (m_rideau && isVisible()) {
        QString nom = ui->labelNomCompte->text().trimmed();   // prénom de l'employé (module Paramètres)
        if (nom.isEmpty()) nom = loginUtilisateur.trimmed().isEmpty() ? QString("Admin") : loginUtilisateur.trimmed();
        nom[0] = nom[0].toUpper();
        m_rideau->lancer("Bonjour,", nom, "Votre atelier vous attend.", ouvrir, [this] {
#ifdef AVEC_ACCUEIL
            if (moduleActif(ui->pageAccueil)) actualiserAccueil();   // l'accueil animé repart
#endif
        });
    } else {
        ouvrir();
    }
}

#ifdef AVEC_EMPLOYE
void MainWindow::integrerEmploye(EmployeInterface *employe)
{
    m_employe = employe;

    // Page Employés : zone qui défile (la page est dessinée pour 1090 x 762, comme les Commandes)
    const int index = ui->stackModules->indexOf(ui->pageEmployes);
    ui->stackModules->removeWidget(ui->pageEmployes);
    auto *defilement = new QScrollArea;
    defilement->setFrameShape(QFrame::NoFrame);
    defilement->setWidgetResizable(false);
    defilement->setStyleSheet(styleDefilementEmploye());
    defilement->viewport()->setAutoFillBackground(false);   // garde le fond (fondPage) visible
    defilement->setWidget(ui->pageEmployes);
    m_pageEmployes = defilement;
    ui->stackModules->insertWidget(index, m_pageEmployes);

    const QString styleEmploye = ui->pageEmployes->styleSheet();

    // Pages plein écran fournies par la classe Employe : formulaire, présences, statistiques
    auto envelopper = [this, &styleEmploye](QWidget *(EmployeInterface::*creer)(QWidget *)) {
        auto *sa = new QScrollArea;
        sa->setFrameShape(QFrame::NoFrame);
        sa->setWidgetResizable(true);
        sa->setStyleSheet(styleDefilementEmploye() + styleEmploye);   // mêmes listes / flèches que la page Employés
        sa->viewport()->setAutoFillBackground(false);
        QWidget *contenu = (m_employe->*creer)(sa);
        sa->setWidget(contenu);
        ui->stackModules->addWidget(sa);
        return static_cast<QWidget *>(sa);
    };
    m_pageFormEmploye = envelopper(&EmployeInterface::creerPageFormulaire);
    m_pageEmploiTempsEmploye = envelopper(&EmployeInterface::creerPageEmploiTemps);
    m_pageStatsEmploye = envelopper(&EmployeInterface::creerPageDashboard);

    // La recherche du haut ne filtre les employés que sur la page Employés
    connect(ui->topSearch, &QLineEdit::textChanged, this, [this](const QString &texte) {
        if (moduleActif(m_pageEmployes))
            m_employe->appliquerRecherche(texte);
    });

    // Transitions entre les vues du module Employé
    connect(m_employe, &EmployeInterface::emploisDuTempsDemandees, this, [this] {
        afficherModule(m_pageEmploiTempsEmploye, ui->btnEmployes);
        m_employe->rafraichirPageEmploiTemps();
    });
    connect(m_employe, &EmployeInterface::demandeAjout, this, [this] {
        m_employe->preparerFormulaireAjout();
        afficherModule(m_pageFormEmploye, ui->btnEmployes);
    });
    connect(m_employe, &EmployeInterface::demandeModification, this, [this](int id) {
        m_employe->preparerFormulaireModification(id);
        afficherModule(m_pageFormEmploye, ui->btnEmployes);
    });
    connect(m_employe, &EmployeInterface::formulaireFerme, this, &MainWindow::afficherEmployes);
    connect(m_employe, &EmployeInterface::statistiquesDemandees, this, [this] {
        afficherModule(m_pageStatsEmploye, ui->btnEmployes);
        m_employe->rafraichirPageDashboard();
    });

    placerElementsEmployes();
}

void MainWindow::afficherEmployes()
{
    if (!m_employe || !m_pageEmployes)
        return;
    afficherModule(m_pageEmployes, ui->btnEmployes);
    m_employe->actualiserTableau();
}

// Plein écran : la page Employés suit la taille de la zone des modules
void MainWindow::placerElementsEmployes()
{
    if (!m_employe || !m_pageEmployes)
        return;
    // même taille de base que la page Commandes (1090 x 762)
    const int pageW = qMax(ui->stackModules->width(), 1090);
    const int pageH = qMax(ui->stackModules->height(), 762);
    ui->pageEmployes->resize(pageW, pageH);
    m_employe->redimensionner(pageW, pageH);
    if (m_btnRfid) {   // Arduino : pointage par badge RFID, en haut à droite de la page
        // à gauche de la barre « Planning · Statistiques · Imprimer · Ajouter »
        QWidget *barre = ui->btnEmploiTemps->parentWidget();
        const QPoint coin = barre->mapTo(ui->pageEmployes, QPoint(0, 0));
        m_btnRfid->move(coin.x() - 12 - m_btnRfid->width(), coin.y() + (barre->height() - m_btnRfid->height()) / 2);
        m_btnRfid->raise();
    }
}
#endif // AVEC_EMPLOYE

// =============================================================================
// MODULE PRODUIT : tout le code de la page Produits est dans produit/produitinterface.cpp
// (partie graphique) ; la classe Produit (partie métier) est dans produit/produit.cpp.
// Ici, seulement les appels : initialiserModuleProduits() dans le constructeur,
// afficherProduits() dans la navigation, placerElementsProduits() au redimensionnement.
// =============================================================================

// =============================================================================
// MODULE FOURNISSEUR
// =============================================================================

// La page Fournisseurs est dessinée dans mainwindow.ui (page pageFournisseurs du
// stackModules, promue en classe Fournisseurs) : on relie son code à l'interface commune.
#ifdef AVEC_FOURNISSEUR
void MainWindow::initialiserModuleFournisseurs()
{
    m_fournisseurs = ui->pageFournisseurs;
    m_pageFournisseurs = ui->pageFournisseurs;
    m_fournisseurs->init(ui);
    // Achats aux fournisseurs (onglet « Achats ») : notifications dans la cloche
    m_fournisseurs->notifier = [this](const QString &cle, const QString &titre, const QString &message,
                                      const QString &categorie) {
        if (!m_centreNotifs) return;
        NotificationApp n;
        n.cle = cle + "-" + QString::number(QDateTime::currentSecsSinceEpoch());
        n.categorie = categorie;
        n.titre = titre;
        n.message = message;
        n.module = "achats";
        n.date = QDateTime::currentDateTime();
        m_centreNotifs->ajouter(n);
    };
    m_fournisseurs->initialiserAchats();

    // Plein écran : le tableau prend toute la hauteur libre de la carte (le pied reste en bas)
    // et défile quand il y a plus de fournisseurs que de place.
    ui->listCardLayout->setStretchFactor(ui->tableFournisseurs, 1);
    ui->tableFournisseurs->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    // La recherche du haut pilote la recherche de la page quand le module est affiché
    connect(ui->topSearch, &QLineEdit::textChanged, this, [this](const QString &texte) {
        if (moduleActif(m_pageFournisseurs))
            m_fournisseurs->setSearchText(texte);
    });
}
#endif // AVEC_FOURNISSEUR

// =============================================================================
// MODULE COMMANDE : tout le code est dans commande.cpp (et les graphiques dans commandechart.cpp).
// Ici, seulement les appels : initialiserModuleCommandes() dans le constructeur,
// afficherCommandes() dans la navigation, placerElementsCommandes() au redimensionnement.
// =============================================================================

// =============================================================================
// MODULE CLIENT : tout le code est dans client/moduleclient.cpp (classe Client : client/client.cpp).
// Ici, seulement les appels : initialiserModuleClients() dans le constructeur,
// actualiserClients() dans la navigation, placerElementsClients() au redimensionnement.
// =============================================================================

// =============================================================================
// MODULE EQUIPEMENT : tout le code de la page Équipements est dans equipement/equipementinterface.cpp
// (partie graphique) ; les classes métier (SQL) sont dans equipement/equipement.cpp.
// Ici, seulement les appels : initialiserModuleEquipements() dans le constructeur,
// actualiserEquipements() dans la navigation, placerElementsEquipements() au redimensionnement.
// =============================================================================

// =============================================================================
// MODULE DESIGN : animations communes à tous les modules (design/animations.cpp)
//   - bandeau des métiers qui défile sous la barre du haut (mots du module affiché) ;
//   - bas de la sidebar animé (bobine, fil, vagues) et pastille du module actif qui glisse ;
//   - transition entre modules ; rideau de connexion / déconnexion.
// =============================================================================
void MainWindow::initialiserAnimations()
{
    m_bandeau = new BandeauMetiers(ui->pageApp);
    m_bandeau->setMots(motsDuModule(ui->stackModules->currentWidget()));
    m_bandeau->show();

    ui->vague->hide();                                   // l'image fixe est remplacée par le dessin animé
    m_vagueSidebar = new VagueSidebar(ui->sidebar);
    m_vagueSidebar->setGeometry(ui->vague->geometry());
    m_vagueSidebar->show();

    // la pastille glisse sous les boutons : leur propre fond « coché » devient transparent
    // style liquide : bord ondulé de la sidebar, puis l'onglet du module actif par-dessus, sous les boutons
    m_bordSidebar = new BordSidebar(ui->sidebar);
    m_bordSidebar->show();
    m_bordSidebar->stackUnder(ui->btnAccueil);
    m_indicateur = new IndicateurMenu(ui->sidebar);
    m_indicateur->stackUnder(ui->btnAccueil);
    const QString boutons = "#btnAccueil,#btnEmployes,#btnProduits,#btnCommandes,#btnClients,#btnFournisseurs,#btnEquipements";
    QString style;
    for (const QString &id : boutons.split(',')) {
        style += QString("QPushButton%1{background:transparent;color:rgba(245,239,229,0.80);border:none;border-radius:10px;"
                         "text-align:left;padding-left:16px;font-size:13px;font-weight:600;}"
                         "QPushButton%1:hover{background:rgba(196,236,226,0.07);color:#FFFDF8;}"
                         "QPushButton%1:checked{background:transparent;border:none;color:#13878A;font-weight:700;}").arg(id);
    }
    ui->sidebar->setStyleSheet(style);
    // l'onglet actif est couleur de la page : l'icône du bouton coché passe en pétrole
    for (QPushButton *b : {ui->btnAccueil, ui->btnEmployes, ui->btnProduits, ui->btnCommandes,
                           ui->btnClients, ui->btnFournisseurs, ui->btnEquipements}) {
        const QPixmap claire = b->icon().pixmap(64, 64);
        if (claire.isNull()) continue;
        QPixmap petrole(claire.size());
        petrole.fill(Qt::transparent);
        {
            QPainter q(&petrole);
            q.drawPixmap(0, 0, claire);
            q.setCompositionMode(QPainter::CompositionMode_SourceIn);
            q.fillRect(petrole.rect(), QColor("#13878A"));
        }
        QIcon ic;
        ic.addPixmap(claire, QIcon::Normal, QIcon::Off);
        ic.addPixmap(petrole, QIcon::Normal, QIcon::On);
        b->setIcon(ic);
    }
    if (m_boutonActif) m_indicateur->allerA(m_boutonActif, false);

    m_transition = new TransitionModule(ui->pageApp);
    m_rideau = new Rideau(ui->centralwidget);
    initialiserBarreNavigation();
}

// =============================================================================
// NAVIGATION EN HAUT : la sidebar laisse la place à une barre de pilules dans la barre du haut
//   (logo pétrole + nom à gauche ; chaque module = une pilule ronde avec son icône ;
//    le module affiché devient une pilule pétrole plus large, avec son nom)
// =============================================================================
// Logo d'origine (celui de l'ancienne sidebar : fil menthe et orange, « Dar el san3aa »), net à tout zoom
class LogoCouleur : public QWidget
{
public:
    using QWidget::QWidget;
protected:
    void paintEvent(QPaintEvent *) override
    {
        static const QPixmap logo(":/icons/logo_blanc.png");
        if (logo.isNull()) return;
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.setRenderHint(QPainter::Antialiasing);
        const QSizeF t = QSizeF(logo.size()).scaled(QSizeF(size()), Qt::KeepAspectRatio);
        p.drawPixmap(QRectF(QPointF((width() - t.width()) / 2, (height() - t.height()) / 2), t), logo, QRectF(logo.rect()));
    }
};

// Fond de la barre du haut : dégradé pétrole, reflets doux, points de couture et fil orange en bas
class FondBarreHaut : public QWidget
{
public:
    using QWidget::QWidget;
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = rect();
        QLinearGradient g(r.topLeft(), r.topRight());
        const bool sombre = ModeSombre::actif();
        g.setColorAt(0, QColor(sombre ? "#1E3138" : "#0B5E62"));
        g.setColorAt(0.45, QColor(sombre ? "#2A434B" : "#13878A"));
        g.setColorAt(1, QColor(sombre ? "#243A41" : "#0F6F74"));
        p.fillRect(r, g);
        // reflets
        QRadialGradient halo(QPointF(r.width() * 0.08, 0), r.height() * 2.4);
        halo.setColorAt(0, QColor(255, 255, 255, 46));
        halo.setColorAt(1, QColor(255, 255, 255, 0));
        p.fillRect(r, halo);
        QRadialGradient halo2(QPointF(r.width() * 0.78, r.height()), r.height() * 3);
        halo2.setColorAt(0, QColor(226, 113, 43, 40));
        halo2.setColorAt(1, QColor(226, 113, 43, 0));
        p.fillRect(r, halo2);
        // points de couture en diagonale, très discrets
        p.setPen(QPen(QColor(255, 255, 255, 18), 1.2, Qt::SolidLine, Qt::RoundCap));
        for (qreal x = -r.height(); x < r.width(); x += 22)
            for (qreal t = 0; t < r.height(); t += 7)
                p.drawPoint(QPointF(x + t, t));
        // fil orange ondulé en bas
        QPainterPath fil;
        fil.moveTo(0, r.height() - 2);
        for (qreal x = 0; x <= r.width(); x += 8)
            fil.lineTo(x, r.height() - 2.2 + qSin(x / 60.0) * 1.2);
        p.setPen(QPen(QColor("#E2712B"), 2.2));
        p.drawPath(fil);
    }
};

// Fond de tous les modules : papier crème (fond.png), voile menthe en haut, grandes taches douces
// sarcelle et orange, et deux fils ondulés qui traversent la page
class FondModules : public QWidget
{
public:
    using QWidget::QWidget;
protected:
    void paintEvent(QPaintEvent *) override
    {
        const QPixmap papier = ModeSombre::photoFond();   // fond.png, ou fond_sombre.png en mode sombre
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = rect();
        p.fillRect(r, ModeSombre::fond(QColor("#FAF6EF")));
        if (!papier.isNull()) p.drawPixmap(r, papier, QRectF(papier.rect()));
        // voile menthe en haut de la page
        QLinearGradient voile(QPointF(0, 0), QPointF(0, qMin<qreal>(360, r.height())));
        voile.setColorAt(0, QColor(19, 135, 138, 72));
        voile.setColorAt(1, QColor(19, 135, 138, 0));
        p.fillRect(QRectF(0, 0, r.width(), qMin<qreal>(360, r.height())), voile);
        // taches douces
        auto tache = [&p](QPointF c, qreal rayon, QColor couleur) {
            QRadialGradient g(c, rayon);
            g.setColorAt(0, couleur);
            couleur.setAlpha(0);
            g.setColorAt(1, couleur);
            p.setPen(Qt::NoPen);
            p.setBrush(g);
            p.drawEllipse(c, rayon, rayon);
        };
        tache(QPointF(r.width() - 140, 60), 480, QColor(19, 135, 138, 80));
        tache(QPointF(90, r.height() - 40), 440, QColor(226, 113, 43, 58));
        tache(QPointF(r.width() * 0.32, 30), 260, QColor(226, 113, 43, 26));
        tache(QPointF(r.width() * 0.45, r.height() + 80), 380, QColor(90, 162, 155, 40));
        // fils ondulés (sarcelle plein, orange pointillé)
        auto onde = [&](qreal y0, qreal amp, qreal periode, qreal phase, const QPen &stylo) {
            QPainterPath ch;
            ch.moveTo(0, y0 + qSin(phase) * amp);
            for (qreal x = 0; x <= r.width() + 10; x += 10)
                ch.lineTo(x, y0 + qSin(x / periode + phase) * amp);
            p.setPen(stylo);
            p.setBrush(Qt::NoBrush);
            p.drawPath(ch);
        };
        onde(r.height() * 0.30, 26, 170, 0.6, QPen(QColor(19, 135, 138, 38), 2));
        QPen pointille(QColor(226, 113, 43, 70), 1.6, Qt::CustomDashLine, Qt::RoundCap);
        pointille.setDashPattern({3, 4});
        onde(r.height() * 0.30 + 12, 22, 170, 1.1, pointille);
        onde(r.height() * 0.86, 20, 210, 2.2, QPen(QColor(19, 135, 138, 30), 2));
    }
};

// Exécutables séparés : le nom du programme choisit les modules montrés.
//   DarSan3a_Produit.exe -> Produits seul ; DarSan3a_Commande.exe -> Commandes seul ;
//   DarSan3a_Accueil_Produit_Commande.exe -> les trois ; darsan3a.exe (aucun mot-clé) -> tout.
bool MainWindow::modulePermis(QPushButton *b) const
{
#ifdef DARSAN_MODULES
    static const QString nom = QString(DARSAN_MODULES).toLower();   // modules.h du projet
#else
    static const QString nom = QFileInfo(QCoreApplication::applicationFilePath()).completeBaseName().toLower();
#endif
    static const QList<QPair<QString, QPushButton *>> cles = {
        {"accueil", ui->btnAccueil}, {"employe", ui->btnEmployes}, {"produit", ui->btnProduits},
        {"commande", ui->btnCommandes}, {"client", ui->btnClients}, {"fournisseur", ui->btnFournisseurs},
        {"equipement", ui->btnEquipements}};
    bool filtre = false;
    for (const auto &c : cles)
        if (nom.contains(c.first)) filtre = true;
    if (!filtre) return true;
    for (const auto &c : cles)
        if (c.second == b) return nom.contains(c.first);
    return true;
}

QPushButton *MainWindow::moduleDeDepart() const
{
    for (QPushButton *b : {ui->btnAccueil, ui->btnProduits, ui->btnCommandes, ui->btnEmployes,
                           ui->btnClients, ui->btnFournisseurs, ui->btnEquipements})
        if (modulePermis(b)) return b;
    return ui->btnAccueil;
}

bool MainWindow::eventFilter(QObject *objet, QEvent *e)
{
    // logo ou « Dar el san3aa » : retour à l'Accueil (ou au premier module de cet exécutable)
    if ((objet == m_logoHaut || objet == m_marqueHaut) && e->type() == QEvent::MouseButtonRelease
        && static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton) {
        if (QPushButton *b = moduleDeDepart(); !b->isChecked()) b->click();
        return true;
    }
    return QMainWindow::eventFilter(objet, e);
}

void MainWindow::initialiserBarreNavigation()
{
    ui->sidebar->hide();
    auto teinter = [](const QPixmap &source, const QColor &couleur) {
        QPixmap px(source.size());
        px.fill(Qt::transparent);
        QPainter q(&px);
        q.drawPixmap(0, 0, source);
        q.setCompositionMode(QPainter::CompositionMode_SourceIn);
        q.fillRect(px.rect(), couleur);
        return px;
    };
    // logo en couleurs (sarcelle + orange), dessiné net à toutes les tailles de zoom
    m_logoHaut = new LogoCouleur(ui->topBar);
    m_logoHaut->setFixedSize(72, 56);

    // barre du haut en pétrole (comme l'ancienne sidebar) ; le fond des modules prend des couleurs
    m_fondBarre = new FondBarreHaut(ui->topBar);
    m_fondBarre->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_fondBarre->lower();
    m_fondBarre->show();
    ui->topBar->setStyleSheet(ui->topBar->styleSheet() + "QFrame#topBar{background:transparent;border:none;}");
    m_fondModules = new FondModules(ui->pageApp);
    m_fondModules->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_fondModules->stackUnder(ui->stackModules);
    m_fondModules->show();
    ui->fondPage->hide();
    for (const char *zone : {"zoneCommandes", "zoneClients", "zoneEquipements"})
        if (auto *z = ui->centralwidget->findChild<QWidget *>(zone))
            z->setStyleSheet(z->styleSheet() + QString("QWidget#%1{background:transparent;}").arg(zone));
    if (m_btnDeconnexion) {   // comme la vidéo : rond orange, l'icône seule (le texte reste en info-bulle)
        m_btnDeconnexion->setText(QString());
        m_btnDeconnexion->setIconSize(QSize(20, 20));
        m_btnDeconnexion->setFixedSize(44, 44);
        m_btnDeconnexion->setToolTip("Déconnexion : revenir à la page de connexion");
        Langue::ignorer(m_btnDeconnexion);
    }
    if (m_btnDeconnexion)
        m_btnDeconnexion->setStyleSheet(
            "QPushButton{color:white;border:1px solid rgba(255,255,255,0.25);border-radius:22px;font-family:'DS Manrope';"
            "font-size:13px;font-weight:bold;background:#E2712B;}"
            "QPushButton:hover{background:#C95F1F;}QPushButton:pressed{background:#B9561A;}");
    m_marqueHaut = new QLabel(ui->topBar);
    m_marqueHaut->setStyleSheet("background:transparent;");
    m_marqueHaut->setTextFormat(Qt::RichText);
    m_marqueHaut->setText("<span style=\"font-family:'DS Playfair','Georgia'; font-size:22px; font-weight:700; color:#FFFDF8;\">"
                          "Dar el </span><span style=\"font-family:'DS Playfair Italic','Georgia'; font-size:22px; "
                          "font-weight:700; color:#F59A5B;\">san3aa</span><br><span style=\"font-size:11px; "
                          "letter-spacing:1px; color:#BFE3DA;\">CONNECTER <span style=\"color:#F59A5B;\">·</span> PRODUIRE "
                          "<span style=\"color:#F59A5B;\">·</span> RÉUSSIR</span>");
    Langue::ignorer(m_marqueHaut);
    m_marqueHaut->adjustSize();

    // clic sur le logo ou « Dar el san3aa » : retour à l'Accueil
    for (QWidget *w : {static_cast<QWidget *>(m_logoHaut), static_cast<QWidget *>(m_marqueHaut)}) {
        w->setCursor(Qt::PointingHandCursor);
        w->setToolTip("Accueil");
        w->installEventFilter(this);
    }

    m_barreNav = new QFrame(ui->topBar);
    m_barreNav->setObjectName("barreNav");
    m_barreNav->setStyleSheet(
        "QFrame#barreNav{background:rgba(255,255,255,0.10);border:1px solid rgba(255,255,255,0.20);border-radius:25px;}"
        "QPushButton#piluleNav{background:transparent;border:none;border-radius:21px;color:#0F6F74;font-size:14px;"
        "font-weight:700;text-align:left;padding-left:13px;}"
        "QPushButton#piluleNav:hover:!checked{background:rgba(255,255,255,0.16);}"
        "QPushButton#piluleNav:checked{background:#FFFDF8;border-bottom:2px solid #E2712B;}");
    auto *h = new QHBoxLayout(m_barreNav);
    h->setContentsMargins(8, 4, 8, 4);
    h->setSpacing(20);   // les modules respirent : la barre remplit mieux la place libre
    h->setSizeConstraint(QLayout::SetFixedSize);
    for (QPushButton *b : {ui->btnAccueil, ui->btnEmployes, ui->btnProduits, ui->btnCommandes,
                           ui->btnClients, ui->btnFournisseurs, ui->btnEquipements}) {
        const bool present = modulePermis(b);
        if (!present)   // module absent de cet exécutable : son icône reste dans la barre (barre complète)
            b->hide();
        auto *p = new QPushButton(m_barreNav);
        p->setObjectName("piluleNav");
        p->setCheckable(true);
        p->setCursor(Qt::PointingHandCursor);
        p->setFixedSize(54, 42);
        p->setIconSize(QSize(20, 20));
        const QPixmap blanc = b->icon().pixmap(64, 64, QIcon::Normal, QIcon::Off);
        QIcon ic;
        ic.addPixmap(teinter(blanc, QColor("#E6F4F0")), QIcon::Normal, QIcon::Off);
        ic.addPixmap(teinter(blanc, QColor("#13878A")), QIcon::Normal, QIcon::On);
        p->setIcon(ic);
        Langue::ignorer(p);
        h->addWidget(p);
        if (!present) {   // icône seule : un clic dit que le module n'est pas dans cette version
            p->setCheckable(false);
            const QString nomModule = b->text().trimmed();
            p->setToolTip(nomModule + " : pas inclus dans cette version");
            connect(p, &QPushButton::clicked, this, [p, nomModule] {
                QToolTip::showText(p->mapToGlobal(QPoint(0, p->height() + 4)),
                                   nomModule + " : pas inclus dans cette version", p);
            });
            continue;
        }
        m_pilules << qMakePair(b, p);
        connect(p, &QPushButton::clicked, this, [b, p] {
            p->setChecked(b->isChecked());   // l'état suit la sidebar (afficherModule)
            b->click();
        });
        // après le changement complet de module (l'ancien bouton décoché aussi), une seule mise à jour
        connect(b, &QPushButton::toggled, this, [this] {
            if (m_majPilulesPrevue) return;
            m_majPilulesPrevue = true;
            QTimer::singleShot(0, this, [this] {
                m_majPilulesPrevue = false;
                retirerFondsModules();
                majPilules(true);
            });
        });
    }
    majPilules(false);
    retirerFondsModules();
    m_barreNav->show();
    placerElementsCommuns();
}

// Chaque module avait sa propre image crème (fond.png) en fond : on la retire pour laisser voir
// le fond coloré commun (FondModules). L'Accueil garde le sien.
void MainWindow::retirerFondsModules()
{
    static const QSize tailleFond = QPixmap(":/icons/fond.png").size();
    for (QLabel *l : ui->stackModules->findChildren<QLabel *>()) {
        if (l == ui->bgFondAcc || !l->hasScaledContents()) continue;
        const QPixmap px = l->pixmap();
        if (!px.isNull() && px.size() == tailleFond) l->clear();
    }
    // zones qui défilent (Commandes, Clients, Équipements…) : fond transparent, sauf l'Accueil
    for (QScrollArea *zone : ui->stackModules->findChildren<QScrollArea *>()) {
        if (ui->pageAccueil->isAncestorOf(zone) || zone->property("fondRetire").toBool()) continue;
        QWidget *contenu = zone->widget();
        if (!contenu || contenu->objectName().isEmpty()) continue;
        if (!contenu->styleSheet().contains("#" + contenu->objectName())) continue;   // seulement les pages entières
        zone->setProperty("fondRetire", true);
        zone->viewport()->setAutoFillBackground(false);
        contenu->setStyleSheet(contenu->styleSheet() + QString("QWidget#%1{background:transparent;}").arg(contenu->objectName()));
    }
}

void MainWindow::majPilules(bool anime)
{
    for (const auto &paire : m_pilules) {
        QPushButton *b = paire.first, *p = paire.second;
        const bool actif = b->isChecked();
        const QString nom = b->text().trimmed();
        p->setChecked(actif);
        p->setToolTip(nom);
        p->setText(actif ? "  " + nom : QString());
        QFont f = p->font();
        f.setBold(true);
        f.setPixelSize(14);
        const int cible = actif ? 13 + 20 + QFontMetrics(f).horizontalAdvance("  " + nom) + 18 : 54;
        if (!anime || !isVisible() || p->width() == cible) {
            p->setFixedWidth(cible);
            continue;
        }
        auto *a = new QVariantAnimation(p);
        a->setDuration(280);
        a->setStartValue(p->width());
        a->setEndValue(cible);
        a->setEasingCurve(QEasingCurve::OutCubic);
        connect(a, &QVariantAnimation::valueChanged, p, [this, p](const QVariant &v) {
            p->setFixedWidth(v.toInt());
            placerElementsCommuns();   // la recherche suit le bout de la barre
        });
        a->start(QAbstractAnimation::DeleteWhenStopped);
    }
    if (m_barreNav) placerElementsCommuns();
}

// Les métiers de chaque module : ce qui défile sous la barre du haut
QStringList MainWindow::motsDuModule(QWidget *page) const
{
    if (page == m_pageEmployes || page == m_pageFormEmploye || page == m_pageEmploiTempsEmploye || page == m_pageStatsEmploye)
        return {"Équipe", "Talents", "Présence", "Pointage", "Postes", "Planning", "Primes", "Savoir-faire"};
    if (page == ui->pageProduits)
        return {"Saison", "Tissu", "Coupe", "Couleur", "Matière", "Paquet", "Tendance", "Essayage"};
    if (page == m_pageCommandes)
        return {"Devis", "Commande", "Préparation", "Livraison", "Facture", "Paiement", "Suivi", "Client"};
    if (page == ui->pageClients)
        return {"Fidélité", "Confiance", "Historique", "Sur-mesure", "Crédit", "Boutiques", "Relation", "Conseil"};
    if (page == m_pageFournisseurs)
        return {"Partenaires", "Tissus", "Approvisionnement", "Qualité", "Délais", "Évaluation", "Achats", "Confiance"};
    if (page == m_pageEquipements)
        return {"Machines", "Entretien", "Précision", "Pièces", "Sécurité", "Planning", "Réglages", "Fiabilité"};
    return {"Savoir-faire", "Intelligence", "Boutique", "Équipe", "Saison", "Tissu", "Commandes", "Tendance"};
}

// =============================================================================
// MODULE AIDE : bouton « Aide » (barre du haut) + « Darsan3aa chat bot » (dossier aide/)
// =============================================================================
#ifdef AVEC_AIDE
void MainWindow::initialiserAide()
{
    m_btnAide = new QPushButton(Langue::arabe() ? QString::fromUtf8("  مساعدة") : Langue::anglais() ? QString("  Help") : QString("  Aide"), ui->topBar);
    m_btnAide->setObjectName("btnAide");
    m_btnAide->setIcon(PanneauAide::iconeAide(QColor("#13878A")));
    m_btnAide->setIconSize(QSize(18, 18));
    m_btnAide->resize(104, 44);
    m_btnAide->setCursor(Qt::PointingHandCursor);
    m_btnAide->setToolTip("Darsan3aa chat bot");
    m_btnAide->setStyleSheet(
        "QPushButton#btnAide{color:#13878A;background:#FAF6EF;border:1px solid #EAE2D5;border-radius:22px;"
        "font-family:'DS Manrope';font-size:13px;font-weight:bold;}"
        "QPushButton#btnAide:hover{background:#C4ECE2;border-color:#13878A;}");
    Langue::ignorer(m_btnAide);   // texte « Aide / مساعدة » géré ici
    m_btnAide->show();

    m_panneauAide = new PanneauAide(ui->centralwidget);
    m_panneauAide->setModuleCourant([this] { return moduleCourantAide(); });
    connect(m_btnAide, &QPushButton::clicked, this, [this] {
        placerElementsCommuns();
        m_panneauAide->basculer();
    });
}

QString MainWindow::moduleCourantAide() const
{
    const QPushButton *b = m_boutonActif;
    if (b == ui->btnEmployes) return "employes";
    if (b == ui->btnProduits) return "produits";
    if (b == ui->btnCommandes) return "commandes";
    if (b == ui->btnClients) return "clients";
    if (b == ui->btnFournisseurs) return "fournisseurs";
    if (b == ui->btnEquipements) return "equipements";
    return "accueil";
}
#endif // AVEC_AIDE


// =============================================================================
//  main.cpp
// =============================================================================
// (#include "mainwindow.h" : dans ce fichier)
// (#include "connection.h" : dans ce fichier)
#ifdef AVEC_CONNEXION
#include "login.h"
#endif
#ifdef AVEC_EMPLOYE
#include "employeinterface.h"
#endif
// (#include "langue.h" : dans ce fichier)
#ifdef AVEC_INTRO
#include "intro.h"
#endif
// (#include "parametres.h" : dans ce fichier)
// (#include "design.h" : dans ce fichier)
// (#include "cadre.h" : dans ce fichier)
#include <QApplication>
#include <QIcon>
#include <QColorDialog>
#include <QDialog>
#include <QFileDialog>
#include <QGuiApplication>
#include <QInputDialog>
#include <QMessageBox>
#include <QPrintDialog>
#include <QProgressDialog>
#include <QScreen>
#include <QSqlDatabase>
#include <QSqlError>
#include <QEvent>
#include <QWidget>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
// Barres de titre : claires (même avec le thème sombre de Windows), ou sombres quand l'utilisateur
// a choisi le mode sombre dans « Mon profil » (module Paramètres).
class BarreTitreClaire : public QObject
{
protected:
    bool eventFilter(QObject *objet, QEvent *evenement) override
    {
        if (evenement->type() == QEvent::Show || evenement->type() == QEvent::WinIdChange) {
            auto *w = qobject_cast<QWidget *>(objet);
            if (w && w->isWindow() && w->testAttribute(Qt::WA_WState_Created)) {
                ModeSombre::barreTitre(w);   // claire, ou sombre si l'utilisateur a choisi le mode sombre
            }
        }
        return QObject::eventFilter(objet, evenement);
    }
};
#endif

// Toutes les fenêtres (QDialog) de tous les modules : à l'affichage, elles prennent leur taille voulue
// (propriété « tailleVoulue », sinon la taille donnée par le module), jamais plus petite que leur contenu ni plus
// grande que l'écran, et elles sont recentrées sur la fenêtre parente, entièrement visibles.
// Corrige les fenêtres qui s'ouvraient toutes petites (taille calculée d'après une petite fenêtre parente)
// ou qui dépassaient de l'écran (portable, zoom de Windows à 125 / 150 %).
class FenetresDansEcran : public QObject
{
protected:
    bool eventFilter(QObject *objet, QEvent *evenement) override
    {
        if (evenement->type() != QEvent::Show) return QObject::eventFilter(objet, evenement);
        auto *d = qobject_cast<QDialog *>(objet);
        if (!d || !d->isWindow() || qobject_cast<QMessageBox *>(d) || qobject_cast<QFileDialog *>(d)
            || qobject_cast<QPrintDialog *>(d) || qobject_cast<QColorDialog *>(d) || qobject_cast<QProgressDialog *>(d)
            || qobject_cast<QInputDialog *>(d) || d->property("fenetreAjustee").toBool())
            return QObject::eventFilter(objet, evenement);
        d->setProperty("fenetreAjustee", true);   // une seule fois : l'utilisateur peut ensuite la redimensionner
        QWidget *parent = d->parentWidget() ? d->parentWidget()->window() : nullptr;
        QScreen *ecran = parent && parent->isVisible() && parent->screen() ? parent->screen() : d->screen();
        if (!ecran) ecran = QGuiApplication::primaryScreen();
        if (!ecran) return QObject::eventFilter(objet, evenement);
        const QRect zone = ecran->availableGeometry();
        QSize voulu = d->property("tailleVoulue").toSize();
        if (!voulu.isValid()) voulu = d->size();
        voulu = voulu.expandedTo(d->minimumSizeHint());              // jamais plus petite que le contenu
        const QSize taille(qMin(voulu.width(), zone.width() - 24),   // ni plus grande que l'écran (barre de titre)
                           qMin(voulu.height(), zone.height() - 48));
        if (taille != d->size()) d->resize(taille);
        // centrée sur la fenêtre parente (sinon sur l'écran), entièrement dans l'écran
        const QPoint centre = parent && parent->isVisible() ? parent->frameGeometry().center() : zone.center();
        QRect g(QPoint(0, 0), taille + QSize(0, 32));
        g.moveCenter(centre);
        if (g.right() > zone.right()) g.moveRight(zone.right());
        if (g.bottom() > zone.bottom()) g.moveBottom(zone.bottom());
        if (g.left() < zone.left()) g.moveLeft(zone.left());
        if (g.top() < zone.top()) g.moveTop(zone.top());
        d->move(g.topLeft());
        return QObject::eventFilter(objet, evenement);
    }
};

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    // application claire même si Windows est en thème sombre (pas de fond ni de barre de titre noirs)
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "windows:darkmode=0");
#endif
    QApplication a(argc, argv);
    Parametres::appliquerZoomAuDemarrage();   // dernier zoom choisi (avant toute fenêtre)
    a.setWindowIcon(QIcon(":/icons/icone_app.png"));
    Design::chargerPolices();   // module Design : Manrope (texte), Playfair (titres), Lemonada (arabe)
    {
        QFont texte("DS Manrope");   // police de toute l'application (celle de la carte de visite)
        texte.setPixelSize(13);
        texte.setStyleStrategy(QFont::PreferAntialias);
        a.setFont(texte);
    }   // logo Dar el san3aa : icône de toutes les fenêtres (barre des tâches)
    Langue::initialiser(a);   // module Langue : français / arabe (dernière langue choisie)
    Parametres::initialiser(a);   // module Paramètres : derniers réglages du poste (sons, mode clair / sombre)
    Sons::precharger();           // effets sonores lus une fois (intro, notifications, fête)
    a.installEventFilter(new FenetresDansEcran);   // taille et position des fenêtres de tous les modules
    Cadre::installer(a);                           // mêmes boutons / mêmes positions dans toutes les fenêtres, relief 3D
#ifdef Q_OS_WIN
    a.installEventFilter(new BarreTitreClaire);
#endif

    // 0) Intro animée : l'écran s'affiche tout de suite (fond seul), l'animation démarre
    //    une fois la base ouverte et la fenêtre principale construite (rien ne se fige pendant l'animation)
#ifdef AVEC_INTRO
    Intro *intro = new Intro;
    intro->afficher();
    a.processEvents();
#endif

    // 1) Connexion Oracle (Singleton)
    Connection& c = Connection::createInstance();
    bool test = c.createConnection();
    if (!test)   // plus de boîte de dialogue : l'intro l'indique, le détail reste dans la console
        qWarning("Connexion Oracle impossible (DSN: DS_Projet2A) : %s",
                 qPrintable(QSqlDatabase::database().lastError().text()));

    // 2) Fenêtre unique (mainwindow.ui) : démarre sur la page de connexion
    MainWindow w;

    // 3) Modules branchés sur la fenêtre : appels de fonction faits ici
#ifdef AVEC_CONNEXION
    Login *login = new Login(w.interfaceUtilisateur(), &w);       // login.cpp
    w.integrerLogin(login);
#endif
#ifdef AVEC_EMPLOYE
    EmployeInterface *employe = new EmployeInterface(w.interfaceUtilisateur(), &w); // employe/employeinterface.cpp
    w.integrerEmploye(employe);
#endif
    Parametres::installerRaccourcisZoom(&w);   // zoom comme dans un navigateur : Ctrl + / Ctrl - / Ctrl 0, Ctrl + molette

#ifndef AVEC_INTRO
    if (!test)
        qWarning("Base Oracle non connectée : les listes resteront vides.");
#endif
#ifndef AVEC_CONNEXION
    // module seul, sans page de connexion : il s'ouvre directement (compte administrateur)
    w.showMaximized();
    QMetaObject::invokeMethod(&w, "ouvrirApplication", Qt::QueuedConnection, Q_ARG(QString, QStringLiteral("admin")));
#endif
#ifdef AVEC_INTRO
    // 4) La fenêtre principale apparaît derrière le rideau de vagues, puis l'intro s'efface
    QObject::connect(intro, &Intro::ecranCouvert, &w, [&w]() {
        w.showMaximized();
    });
    QObject::connect(intro, &Intro::terminee, &w, [&w]() {
        w.raise();
        w.activateWindow();
    });
    // rapidité : les feuilles de style de toutes les pages sont appliquées maintenant, avant l'animation,
    // et pas au milieu de la vague (sinon l'intro se fige un instant quand la fenêtre apparaît)
    w.ensurePolished();
    a.processEvents();
    intro->setEtatBase(test);
    intro->demarrer();
#endif

    return a.exec();
}


// =============================================================================
//  design/cadre.cpp
// =============================================================================
namespace fichier_design_cadre_cpp {}
using namespace fichier_design_cadre_cpp;
// =============================================================================
//  MODULE DESIGN - même cadre pour toutes les fenêtres + relief 3D des cartes (voir cadre.h)
// =============================================================================
// (#include "cadre.h" : dans ce fichier)
// (#include "fenetres.h" : dans ce fichier)
// (#include "langue.h" : dans ce fichier)

#include <QAbstractItemView>
#include <QApplication>
#include <QBoxLayout>
#include <QColorDialog>
#include <QComboBox>
#include <QCursor>
#include <QDialog>
#include <QEvent>
#include <QFileDialog>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPrintDialog>
#include <QProgressDialog>
#include <QPushButton>
#include <QRadialGradient>
#include <QRegularExpression>
#include <QTimer>
#include <QScrollBar>
#include <QToolButton>
#include <QToolTip>
#include <QHash>
#include <QAbstractButton>
#include <QPalette>
#include <QtMath>

namespace fichier_design_cadre_cpp {

// -----------------------------------------------------------------------------
//  Boutons du bas des fenêtres
// -----------------------------------------------------------------------------
enum Role_cadre { Aucun, Principal, Secondaire, Danger, Autre };

QString simplifier(QString t)
{
    t.remove('&');
    t = t.normalized(QString::NormalizationForm_D);
    QString r;
    for (const QChar c : t)
        if (c.category() != QChar::Mark_NonSpacing) r += c.toLower();
    return r.simplified();
}

Role_cadre roleDe(const QPushButton *b)
{
    const QString t = simplifier(b->text());
    if (t.isEmpty()) return Aucun;
    static const QStringList secondaires = {"annuler", "fermer", "retour", "precedent", "non", "plus tard", "quitter",
                                            "ignorer", "abandonner", "revenir"};
    static const QStringList dangers = {"supprimer", "refuser", "retirer", "effacer"};
    static const QStringList principaux = {"enregistrer", "valider", "confirmer", "ajouter", "creer", "imprimer",
                                           "envoyer", "suivant", "ok", "oui", "appliquer", "terminer", "generer",
                                           "exporter", "lancer", "commander", "accepter", "sauvegarder", "continuer",
                                           "utiliser", "payer", "encaisser", "signer", "mettre a jour", "telecharger",
                                           "passer", "demarrer", "reserver", "recevoir", "livrer", "expedier",
                                           "programmer", "planifier", "affecter", "verifier", "fabriquer"};
    auto commence = [&t](const QStringList &mots) {
        for (const QString &m : mots) {
            // le mot au début du libellé (après un symbole éventuel : « + Ajouter », « ✓ Valider »)
            static const QRegularExpression debut(QStringLiteral("^[^a-z0-9]*"));
            QString x = t;
            x.remove(debut);
            if (x == m || x.startsWith(m + ' ') || x.startsWith(m + ',') || x.startsWith(m + ':')) return true;
        }
        return false;
    };
    if (commence(secondaires)) return Secondaire;
    if (commence(dangers)) return Danger;
    if (commence(principaux)) return Principal;
    return Autre;
}

QBoxLayout *layoutContenant(QLayout *racine, QWidget *w)
{
    if (!racine) return nullptr;
    if (racine->indexOf(w) >= 0) return qobject_cast<QBoxLayout *>(racine);
    for (int i = 0; i < racine->count(); ++i) {
        QLayoutItem *it = racine->itemAt(i);
        if (QLayout *l = it->layout())
            if (QBoxLayout *r = layoutContenant(l, w)) return r;
        if (QWidget *enfant = it->widget())
            if (enfant->layout())
                if (QBoxLayout *r = layoutContenant(enfant->layout(), w)) return r;
    }
    return nullptr;
}

void appliquerStyle(QPushButton *b, Role_cadre r)
{
    const QString role = r == Principal ? "principal" : (r == Danger ? "danger" : "secondaire");
    b->setProperty("role", role);
    b->setStyleSheet(Fenetre::styleBouton(role));
    b->setFixedHeight(Fenetre::HAUTEUR_BOUTON);
    b->setMinimumWidth(qMax(110, b->minimumWidth()));
    b->setCursor(Qt::PointingHandCursor);
}

// Une rangée de boutons (rien d'autre) : Supprimer | ressort | Autres, Annuler... | principal
void ranger(QBoxLayout *l)
{
    if (!l || (l->direction() != QBoxLayout::LeftToRight && l->direction() != QBoxLayout::RightToLeft)) return;
    QList<QPushButton *> boutons;
    for (int i = 0; i < l->count(); ++i) {
        QLayoutItem *it = l->itemAt(i);
        if (it->spacerItem()) continue;
        auto *b = qobject_cast<QPushButton *>(it->widget());
        if (!b) return;                       // un autre élément (total, case à cocher...) : on ne range pas
        boutons << b;
    }
    if (boutons.size() < 2) return;
    QList<QPushButton *> dangers, autres, secondaires, principaux;
    for (QPushButton *b : boutons) {
        switch (roleDe(b)) {
        case Danger: dangers << b; break;
        case Secondaire: secondaires << b; break;
        case Principal: principaux << b; break;
        default: autres << b; break;
        }
    }
    if (principaux.isEmpty()) return;          // pas de bouton principal : l'ordre du module est gardé
    while (l->count() > 0) {
        QLayoutItem *it = l->takeAt(0);
        if (!it->widget()) delete it;
        else delete it;                        // le widget reste enfant de la fenêtre, on le replace juste après
    }
    for (QPushButton *b : dangers) l->addWidget(b);
    l->addStretch(1);
    for (QPushButton *b : autres) l->addWidget(b);
    for (QPushButton *b : secondaires) l->addWidget(b);
    for (QPushButton *b : principaux) l->addWidget(b);
    l->setSpacing(10);
}

bool fenetreExclue(QDialog *d)
{
    return qobject_cast<QMessageBox *>(d) || qobject_cast<QFileDialog *>(d) || qobject_cast<QPrintDialog *>(d)
           || qobject_cast<QColorDialog *>(d) || qobject_cast<QProgressDialog *>(d) || qobject_cast<QInputDialog *>(d)
           || d->findChild<QFrame *>("boiteFenetre");   // fenêtres de message communes : déjà au bon style
}

void uniformiser(QDialog *d)
{
    if (d->property("_cadreFait").toBool() || fenetreExclue(d)) return;
    d->setProperty("_cadreFait", true);
    if (d->layout()) d->layout()->activate();
    const int h = d->height();
    QList<QBoxLayout *> rangees;
    for (QPushButton *b : d->findChildren<QPushButton *>()) {
        if (b->isHidden() || b->property("role").isValid() || b->isCheckable()) continue;
        const Role_cadre r = roleDe(b);
        if (r == Aucun || r == Autre) continue;
        const int y = b->mapTo(d, QPoint(0, b->height() / 2)).y();
        if (y < h * 0.70) continue;           // seulement les boutons du bas de la fenêtre
        appliquerStyle(b, r);
        if (QBoxLayout *l = layoutContenant(d->layout(), b))
            if (!rangees.contains(l)) rangees << l;
    }
    for (QBoxLayout *l : rangees) {
        // les « autres » boutons de la même rangée prennent le style secondaire
        for (int i = 0; i < l->count(); ++i)
            if (auto *b = qobject_cast<QPushButton *>(l->itemAt(i)->widget()))
                if (!b->property("role").isValid() && roleDe(b) == Autre && !b->isCheckable()) appliquerStyle(b, Secondaire);
        ranger(l);
    }
}

// -----------------------------------------------------------------------------
//  Relief 3D des cartes
// -----------------------------------------------------------------------------
class Reflet : public QWidget
{
public:
    explicit Reflet(QWidget *carte) : QWidget(carte)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        hide();
    }
    QPointF pos01{0.5, 0.5};   // position du curseur dans la carte (0..1)
    double force = 0;          // 0 : rien, 1 : survol complet
    double rayon = 12;

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (force <= 0.01) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath forme;
        forme.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), rayon, rayon);
        p.setClipPath(forme);
        const QPointF c(pos01.x() * width(), pos01.y() * height());
        QRadialGradient g(c, qMax(width(), height()) * 0.85);
        g.setColorAt(0, QColor(255, 253, 248, int(70 * force)));
        g.setColorAt(0.45, QColor(255, 253, 248, int(18 * force)));
        g.setColorAt(1, QColor(255, 253, 248, 0));
        p.fillRect(rect(), g);
        // arête éclairée du côté du curseur (le bord « levé » de la carte)
        QLinearGradient arete(QPointF(width() * (1 - pos01.x()), height() * (1 - pos01.y())), c);
        arete.setColorAt(0, QColor(226, 113, 43, 0));
        arete.setColorAt(1, QColor(226, 113, 43, int(110 * force)));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QBrush(arete), 1.4));
        p.drawPath(forme);
    }
};

class Relief : public QObject
{
public:
    explicit Relief(QWidget *carte) : QObject(carte), m_carte(carte)
    {
        m_reflet = new Reflet(carte);
        const QString s = carte->styleSheet();
        static const QRegularExpression rx(QStringLiteral("border-radius\\s*:\\s*(\\d+)"));
        const auto m = rx.match(s);
        if (m.hasMatch()) m_reflet->rayon = m.captured(1).toDouble();
        // pas d'ombre QGraphicsEffect : elle forçait à redessiner toute la carte hors écran (lent sous Windows)
        m_minuteur.setInterval(16);
        m_minuteur.setTimerType(Qt::PreciseTimer);
        connect(&m_minuteur, &QTimer::timeout, this, [this] { tic(); });
        carte->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::Enter:
            m_minuteur.start();
            break;
        case QEvent::Resize:
            m_reflet->setGeometry(m_carte->rect());
            break;
        case QEvent::Hide:
            m_force = 0;
            m_minuteur.stop();
            appliquer();
            break;
        default:
            break;
        }
        return false;
    }

private:
    void tic()
    {
        const bool dessus = m_carte->isVisible() && m_carte->rect().contains(m_carte->mapFromGlobal(QCursor::pos()));
        QPointF cible(0.5, 0.5);
        if (dessus) {
            const QPointF p = m_carte->mapFromGlobal(QCursor::pos());
            cible = QPointF(qBound(0.0, p.x() / qMax(1, m_carte->width()), 1.0),
                            qBound(0.0, p.y() / qMax(1, m_carte->height()), 1.0));
        }
        const double k = 0.18;   // ressort doux : la carte rattrape le curseur
        m_pos += (cible - m_pos) * k;
        m_force += ((dessus ? 1.0 : 0.0) - m_force) * k;
        appliquer();
        if (!dessus && m_force < 0.01) {
            m_force = 0;
            appliquer();
            m_minuteur.stop();
        }
    }
    void appliquer()
    {
        if (m_ombre) {
            const double dx = (m_pos.x() - 0.5) * 2, dy = (m_pos.y() - 0.5) * 2;
            m_ombre->setBlurRadius(28 * m_force);
            m_ombre->setOffset(-dx * 9 * m_force, (8 - dy * 6) * m_force);
            m_ombre->setColor(QColor(10, 70, 76, int(58 * m_force)));
        }
        m_reflet->pos01 = m_pos;
        m_reflet->force = m_force;
        if (m_force > 0.01) {
            if (!m_reflet->isVisible()) {
                m_reflet->setGeometry(m_carte->rect());
                m_reflet->show();
            }
            m_reflet->raise();
            m_reflet->update();
        } else if (m_reflet->isVisible()) {
            m_reflet->hide();
        }
    }
    QWidget *m_carte;
    Reflet *m_reflet;
    QPointer<QGraphicsDropShadowEffect> m_ombre;
    QTimer m_minuteur;
    QPointF m_pos{0.5, 0.5};
    double m_force = 0;
};

bool estCarteChiffre(QFrame *f)
{
    if (f->isWindow() || f->property("_reliefVu").toBool()) return false;
    f->setProperty("_reliefVu", true);
    if (!qobject_cast<QMainWindow *>(f->window())) return false;
    if (f->objectName() == QLatin1String("carte")) return true;   // cartes des articles (page Produits)
    const QSize s = f->size();
    if (s.width() < 150 || s.width() > 440 || s.height() < 56 || s.height() > 150) return false;
    if (f->findChildren<QLabel *>().size() < 2) return false;
    if (f->findChild<QAbstractItemView *>() || f->findChild<QLineEdit *>() || f->findChild<QComboBox *>()
        || f->findChild<QPushButton *>())
        return false;
    // une carte de chiffres : en haut de sa page (rangée des statistiques)
    QWidget *page = f->parentWidget();
    while (page && page->parentWidget() && !page->parentWidget()->inherits("QStackedWidget")) page = page->parentWidget();
    if (!page) return false;
    const int y = f->mapTo(page, QPoint(0, 0)).y();
    return y >= 40 && y < 300;
}

// Infobulle d'un bouton qui n'en a pas : ce que fait le bouton (d'après son texte)
QString aideBouton(const QAbstractButton *b)
{
    QString t = b->text();
    t.remove('&');
    t = t.trimmed();
    t.remove(QRegularExpression("\\s*\\(\\d+\\)$"));   // « Confirmer (3) » -> « Confirmer »
    if (t.isEmpty() || t.size() < 2)
        return QString();
    static const QHash<QString, QString> aides = {
        {"Imprimer", "Aperçu puis impression : PDF, PNG ou imprimante"},
        {"Exporter", "Enregistrer la liste dans un fichier"},
        {"Modifier", "Modifier cet élément"},
        {"Supprimer", "Supprimer définitivement"},
        {"Annuler", "Fermer sans enregistrer"},
        {"Enregistrer", "Enregistrer les modifications"},
        {"Retour", "Revenir à la page précédente"},
        {"Fermer", "Fermer cette fenêtre"},
        {"Aide", "Ouvrir l'aide et le chatbot de l'application"},
        {"Déconnexion", "Se déconnecter de l'application"},
        {"Confirmer", "Valider et enregistrer"},
        {"Envoyer par e-mail", "Envoyer par e-mail aux personnes concernées"},
        {"Planning", "Ouvrir le planning"},
        {"Pièces", "Voir les pièces d'usure de la machine choisie"},
        {"Cadenas", "Bloquer ou débloquer la machine choisie (code secret)"},
        {"Devis", "Faire un devis pour un client"},
        {"Essayage", "Essayer l'article sur un mannequin (cabine d'essayage)"},
        {"Commander au fournisseur", "Passer une commande d'achat à un fournisseur"},
        {"Accueil", "Ouvrir le tableau de bord"},
        {"Employés", "Ouvrir la page Employés"},
        {"Produits", "Ouvrir la page Produits"},
        {"Commandes", "Ouvrir la page Commandes"},
        {"Clients", "Ouvrir la page Clients"},
        {"Fournisseurs", "Ouvrir la page Fournisseurs"},
        {"Équipements", "Ouvrir la page Équipements"},
        {"Stock", "Ouvrir la page Stock"},
    };
    const auto it = aides.constFind(t);
    if (it != aides.constEnd())
        return Langue::tr(it.value());
    if (t.startsWith('+'))
        return Langue::tr("Ajouter") + " : " + t.mid(1).trimmed();
    return t;   // à défaut, le texte du bouton (toujours mieux que rien)
}

class Filtre : public QObject
{
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        // Chaque bouton dit ce qu'il fait quand la souris passe dessus
        if (e->type() == QEvent::ToolTip) {
            if (auto *b = qobject_cast<QAbstractButton *>(o))
                if (b->toolTip().isEmpty()) {
                    const QString aide = aideBouton(b);
                    if (!aide.isEmpty()) b->setToolTip(aide);
                }
            return false;
        }
        if (e->type() == QEvent::Show && o->isWidgetType()) {
            if (auto *d = qobject_cast<QDialog *>(o)) uniformiser(d);
            else if (auto *s = qobject_cast<QScrollBar *>(o)) {
                // Une seule barre de défilement dans toute l'appli : fine, crème, arrondie, bordée
                // (posée sur la barre elle-même : elle passe avant les styles des pages)
                if (!s->property("_defilement").toBool()) {
                    s->setProperty("_defilement", true);
                    s->setStyleSheet(Cadre::styleDefilement());
                }
            }
            else if (o->metaObject() == &QFrame::staticMetaObject) {   // seulement les vrais cadres (pas les QLabel)
                auto *f = static_cast<QFrame *>(o);
                // les pages placent leurs cartes juste après l'affichage : on regarde un peu plus tard
                if (!f->property("_reliefVu").toBool() && !f->isWindow()) {
                    QPointer<QFrame> g(f);
                    QTimer::singleShot(400, f, [g] { if (g && g->isVisible() && estCarteChiffre(g)) Cadre::relief(g); });
                }
            }
        }
        return false;
    }
};

} // namespace

QString Cadre::styleDefilement()
{
    return QStringLiteral(
        "QScrollBar:vertical{background:#FAF6EF;width:10px;margin:2px 1px;border:1px solid #EAE2D5;border-radius:5px;}"
        "QScrollBar::handle:vertical{background:#FFFFFF;border:1px solid #DCD2C1;border-radius:4px;min-height:36px;}"
        "QScrollBar::handle:vertical:hover,QScrollBar::handle:vertical:pressed{background:#F3EDE3;border-color:#13878A;}"
        "QScrollBar:horizontal{background:#FAF6EF;height:10px;margin:1px 2px;border:1px solid #EAE2D5;border-radius:5px;}"
        "QScrollBar::handle:horizontal{background:#FFFFFF;border:1px solid #DCD2C1;border-radius:4px;min-width:36px;}"
        "QScrollBar::handle:horizontal:hover,QScrollBar::handle:horizontal:pressed{background:#F3EDE3;border-color:#13878A;}"
        "QScrollBar::add-line,QScrollBar::sub-line{width:0;height:0;border:none;background:none;}"
        "QScrollBar::add-page,QScrollBar::sub-page{background:none;}");
}

void Cadre::relief(QWidget *carte)
{
    if (!carte || carte->property("_relief").toBool()) return;
    carte->setProperty("_relief", true);
    new Relief(carte);
}

void Cadre::installer(QApplication &app)
{
    static bool fait = false;
    if (fait) return;
    fait = true;
    auto *f = new Filtre;
    f->setParent(&app);
    app.installEventFilter(f);

    // Infobulles aux couleurs de l'appli (et plus le jaune du système)
    QPalette pal = QToolTip::palette();
    pal.setColor(QPalette::ToolTipBase, QColor("#FFFDF8"));
    pal.setColor(QPalette::ToolTipText, QColor("#0F6F74"));
    pal.setColor(QPalette::Window, QColor("#FFFDF8"));
    pal.setColor(QPalette::WindowText, QColor("#0F6F74"));
    QToolTip::setPalette(pal);
    QFont police("DS Manrope");
    police.setPixelSize(12);
    police.setBold(true);
    QToolTip::setFont(police);
    app.setStyleSheet(app.styleSheet()
                      + "QToolTip{background:#FFFDF8;color:#0F6F74;border:1px solid #13878A;border-radius:8px;"
                        "padding:6px 10px;font-family:'DS Manrope';font-size:12px;font-weight:600;}");
}


// =============================================================================
//  design/calendriersemaine.cpp
// =============================================================================
namespace fichier_design_calendriersemaine_cpp {}
using namespace fichier_design_calendriersemaine_cpp;
// (#include "calendriersemaine.h" : dans ce fichier)
// (#include "langue.h" : dans ce fichier)

#include <QFontMetricsF>
#include <QHelpEvent>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QToolTip>

#include <algorithm>

namespace fichier_design_calendriersemaine_cpp {
const QColor TEAL_calendriersemaine("#13878A"), NUIT("#0F6F74"), TEXTE_calendriersemaine("#16363A"), GRIS_calendriersemaine("#4B6461"), TRAIT_calendriersemaine("#EAE2D5"), CREME("#FAF6EF"),
    ORANGE_calendriersemaine("#E2712B");
const qreal LARGEUR_HEURES = 58, HAUT_JOURS = 58, HAUTEUR_PUCE = 24;

QFont policeCal(int px, bool gras = false)
{
    QFont f("DS Manrope");
    f.setPixelSize(px);
    f.setBold(gras);
    return f;
}
QColor fondDe(const QColor &c) { QColor f = c; f.setAlphaF(1.0); return QColor::fromRgbF(1 - (1 - f.redF()) * 0.16, 1 - (1 - f.greenF()) * 0.16, 1 - (1 - f.blueF()) * 0.16); }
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
        p.setPen(auj ? TEAL_calendriersemaine : GRIS_calendriersemaine);
        Langue::drawText(p, QRectF(c.left(), 6, c.width(), 16), Qt::AlignCenter, nom);
        const QRectF rond(c.center().x() - 16, 24, 32, 28);
        if (auj) {
            QPainterPath r;
            r.addRoundedRect(rond, 10, 10);
            p.fillPath(r, TEAL_calendriersemaine);
        }
        p.setFont(policeCal(17, true));
        p.setPen(auj ? QColor(Qt::white) : TEXTE_calendriersemaine);
        p.drawText(rond, Qt::AlignCenter, QString("%1").arg(d.day(), 2, 10, QChar('0')));
        if (j > 0) {
            p.setPen(QPen(TRAIT_calendriersemaine, 1));
            p.drawLine(QPointF(c.left(), HAUT_JOURS), QPointF(c.left(), height() - 8));
        }
        if (d.dayOfWeek() == 7)   // dimanche : atelier fermé
            p.fillRect(QRectF(c.left() + 1, HAUT_JOURS, lJour - 1, height() - HAUT_JOURS - 8), QColor(243, 237, 227, 140));
    }
    p.setPen(QPen(TRAIT_calendriersemaine, 1));
    p.drawLine(QPointF(margeGauche(), HAUT_JOURS), QPointF(width() - 8, HAUT_JOURS));
    if (m_hauteurBande > 0) {
        p.setFont(policeCal(10, true));
        p.setPen(GRIS_calendriersemaine);
        Langue::drawText(p, QRectF(0, HAUT_JOURS, margeGauche() - 8, m_hauteurBande), Qt::AlignRight | Qt::AlignVCenter,
                         "Journée");
        p.setPen(QPen(TRAIT_calendriersemaine, 1));
        p.drawLine(QPointF(margeGauche(), g.top()), QPointF(width() - 8, g.top()));
    }

    // heures
    for (int h = m_premiere; !m_liste && h <= m_derniere; ++h) {
        const qreal y = yHeure(QTime(h == 24 ? 23 : h, h == 24 ? 59 : 0));
        p.setPen(GRIS_calendriersemaine);
        p.setFont(policeCal(11));
        if (h < m_derniere)
            p.drawText(QRectF(0, y - 8, margeGauche() - 10, 16), Qt::AlignRight | Qt::AlignVCenter, QString("%1:00").arg(h, 2, 10, QChar('0')));
        p.setPen(QPen(h == m_premiere ? TRAIT_calendriersemaine : QColor("#F1EBE1"), 1));
        p.drawLine(QPointF(margeGauche(), y), QPointF(width() - 8, y));
    }

    // créneaux
    for (int k = 0; k < m_places.size(); ++k) {
        const EvenementCalendrier &e = m_ev[m_places[k].index];
        const QRectF r = m_places[k].rect;
        const bool survol = k == m_survol;
        const QColor accent = e.couleur.isValid() ? e.couleur : TEAL_calendriersemaine;
        QPainterPath forme;
        forme.addRoundedRect(r, 8, 8);
        p.fillPath(forme, survol ? fondDe(accent).darker(104) : fondDe(accent));
        p.setPen(QPen(survol ? accent : accent.lighter(150), 1));
        p.drawPath(forme);
        p.fillRect(QRectF(r.left(), r.top() + 6, 3, qMax(4.0, r.height() - 12)), accent);
        const QRectF t = r.adjusted(10, 4, -6, -4);
        if (!e.debut.isValid() && r.height() < 36) {   // bande « journée »
            p.setFont(policeCal(11, true));
            p.setPen(accent.darker(130));
            Langue::drawText(p, t, Qt::AlignLeft | Qt::AlignVCenter, QFontMetricsF(policeCal(11, true)).elidedText(e.titre, Qt::ElideRight, t.width()));
            continue;
        }
        const QString heures = !e.debut.isValid() ? Langue::tr(QStringLiteral("Dans la journée"))
                                                  : e.debut.toString("HH:mm") + " – " + (e.fin.isValid() ? e.fin.toString("HH:mm") : QString());
        p.setFont(policeCal(12, true));
        p.setPen(accent.darker(140));
        const QFontMetricsF fm(policeCal(12, true));
        qreal y = t.top();
        Langue::drawText(p, QRectF(t.left(), y, t.width(), 16), Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(e.titre, Qt::ElideRight, t.width()));
        y += 17;
        if (y + 14 <= t.bottom()) {
            p.setFont(policeCal(10));
            p.setPen(GRIS_calendriersemaine);
            p.drawText(QRectF(t.left(), y, t.width(), 14), Qt::AlignLeft | Qt::AlignVCenter, heures);
            y += 15;
        }
        if (!e.detail.isEmpty() && y + 14 <= t.bottom()) {
            p.setFont(policeCal(10));
            p.setPen(GRIS_calendriersemaine);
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
        p.setPen(QPen(ORANGE_calendriersemaine, 1.5));
        p.drawLine(QPointF(g.left(), y), QPointF(g.right(), y));
        p.setPen(Qt::NoPen);
        p.setBrush(ORANGE_calendriersemaine);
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


// =============================================================================
//  design/cartegps.cpp
// =============================================================================
namespace fichier_design_cartegps_cpp {}
using namespace fichier_design_cartegps_cpp;
// MODULE FOURNISSEURS - partie GRAPHIQUE : carte GPS (OpenStreetMap), voir cartegps.h
// (#include "cartegps.h" : dans ce fichier)

#include <QAbstractItemView>
#include <QCompleter>
#include <QDir>
#include <QLineEdit>
#include <QStandardItemModel>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QStandardPaths>
#include <QToolButton>
#include <QUrlQuery>
#include <QTimer>
#include <QRegularExpression>
#include <QWheelEvent>
#include <QtMath>

namespace fichier_design_cartegps_cpp {
const int TUILE = 256;
const char *AGENT = "DarElSan3aa/1.0 (application de gestion d'atelier, Qt)";

QString dossierCache()
{
    const QString d = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/tuiles_osm2";
    QDir().mkpath(d);
    return d;
}
QString cle(int x, int y, int z) { return QString("%1_%2_%3").arg(z).arg(x).arg(y); }
}

CarteGps::CarteGps(QWidget *parent) : QWidget(parent), m_reseau(new QNetworkAccessManager(this))
{
    setMinimumSize(260, 200);
    setMouseTracking(false);
    setCursor(Qt::OpenHandCursor);
    centrerSur(34.2, 9.6, 6);   // toute la Tunisie par défaut

    auto bouton = [this](const QString &texte) {
        auto *b = new QToolButton(this);
        b->setText(texte);
        b->setFixedSize(30, 30);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet("QToolButton{background:#FFFDF8;color:#13878A;border:1px solid #EAE2D5;border-radius:8px;"
                         "font-size:16px;font-weight:700;}QToolButton:hover{border-color:#13878A;}");
        return b;
    };
    m_plus = bouton("+");
    m_moins = bouton("−");
    connect(m_plus, &QToolButton::clicked, this, [this] { zoomer(1, QPointF(width() / 2.0, height() / 2.0)); });
    connect(m_moins, &QToolButton::clicked, this, [this] { zoomer(-1, QPointF(width() / 2.0, height() / 2.0)); });
}

QString CarteGps::lienItineraire(double lat, double lon)
{
    return QString("https://www.google.com/maps/dir/?api=1&destination=%1,%2")
        .arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6);
}

QString CarteGps::lienCarte(double lat, double lon)
{
    return QString("https://www.google.com/maps/search/?api=1&query=%1,%2").arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6);
}

QPointF CarteGps::versMonde(double lat, double lon) const
{
    const double n = TUILE * std::pow(2.0, m_zoom);
    const double x = (lon + 180.0) / 360.0 * n;
    const double r = qDegreesToRadians(qBound(-85.0, lat, 85.0));
    const double y = (1.0 - std::log(std::tan(r) + 1.0 / std::cos(r)) / M_PI) / 2.0 * n;
    return QPointF(x, y);
}

void CarteGps::versGeo(const QPointF &monde, double &lat, double &lon) const
{
    const double n = TUILE * std::pow(2.0, m_zoom);
    lon = monde.x() / n * 360.0 - 180.0;
    lat = qRadiansToDegrees(std::atan(std::sinh(M_PI * (1 - 2 * monde.y() / n))));
}

void CarteGps::centrerSur(double lat, double lon, int zoom)
{
    m_zoom = qBound(3, zoom, 18);
    m_centre = versMonde(lat, lon);
    update();
}

void CarteGps::setPosition(double lat, double lon, bool centrer)
{
    m_aPosition = true;
    m_lat = lat;
    m_lon = lon;
    if (centrer) centrerSur(lat, lon, qMax(m_zoom, 15));
    update();
}

void CarteGps::effacerPosition()
{
    m_aPosition = false;
    update();
}

void CarteGps::zoomer(int delta, const QPointF &autour)
{
    const int nouveau = qBound(3, m_zoom + delta, 18);
    if (nouveau == m_zoom) return;
    double lat, lon;
    const QPointF coin = m_centre - QPointF(width() / 2.0, height() / 2.0);
    versGeo(coin + autour, lat, lon);   // le point sous la souris reste sous la souris
    m_zoom = nouveau;
    m_centre = versMonde(lat, lon) - autour + QPointF(width() / 2.0, height() / 2.0);
    update();
}

void CarteGps::demanderTuile(int x, int y, int z)
{
    const QString k = cle(x, y, z);
    if (m_enCours.contains(k)) return;
    const QString fichier = dossierCache() + "/" + k + ".png";
    if (QFile::exists(fichier)) {
        QPixmap pm(fichier);
        if (!pm.isNull()) { m_tuiles.insert(k, pm); return; }
    }
    m_enCours.insert(k);
    // fond OpenStreetMap standard (gratuit, sans clé)
    QNetworkRequest req(QUrl(QString("https://tile.openstreetmap.org/%1/%2/%3.png").arg(z).arg(x).arg(y)));
    req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
    QNetworkReply *rep = m_reseau->get(req);
    connect(rep, &QNetworkReply::finished, this, [this, rep, k, fichier] {
        rep->deleteLater();
        m_enCours.remove(k);
        if (rep->error() != QNetworkReply::NoError) return;
        const QByteArray donnees = rep->readAll();
        QPixmap pm;
        if (!pm.loadFromData(donnees)) return;
        QFile f(fichier);
        if (f.open(QIODevice::WriteOnly)) f.write(donnees);
        if (m_tuiles.size() > 400) m_tuiles.clear();
        m_tuiles.insert(k, pm);
        update();
    });
}

void CarteGps::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath forme;
    forme.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
    p.setClipPath(forme);
    p.fillRect(rect(), QColor("#F3EDE3"));

    const QPointF coin = m_centre - QPointF(width() / 2.0, height() / 2.0);
    const int nb = 1 << m_zoom;
    const int x0 = int(std::floor(coin.x() / TUILE)), y0 = int(std::floor(coin.y() / TUILE));
    const int x1 = int(std::floor((coin.x() + width()) / TUILE)), y1 = int(std::floor((coin.y() + height()) / TUILE));
    for (int ty = y0; ty <= y1; ++ty) {
        if (ty < 0 || ty >= nb) continue;
        for (int tx = x0; tx <= x1; ++tx) {
            const int xw = ((tx % nb) + nb) % nb;
            const QString k = cle(xw, ty, m_zoom);
            const QPointF pos(tx * TUILE - coin.x(), ty * TUILE - coin.y());
            if (m_tuiles.contains(k)) p.drawPixmap(pos, m_tuiles.value(k));
            else demanderTuile(xw, ty, m_zoom);
        }
    }

    // épingle orange
    if (m_aPosition) {
        const QPointF c = versMonde(m_lat, m_lon) - coin;
        QPainterPath pin;
        pin.moveTo(c);
        pin.cubicTo(c + QPointF(-4, -10), c + QPointF(-13, -16), c + QPointF(-13, -26));
        pin.arcTo(QRectF(c.x() - 13, c.y() - 39, 26, 26), 180, -180);
        pin.cubicTo(c + QPointF(13, -16), c + QPointF(4, -10), c);
        p.setPen(QPen(QColor("#FFFDF8"), 2));
        p.setBrush(QColor("#E2712B"));
        p.drawPath(pin);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#FFFDF8"));
        p.drawEllipse(c + QPointF(0, -26), 4.5, 4.5);
    }

    // mention obligatoire des données OpenStreetMap
    QFont f = font();
    f.setPixelSize(10);
    p.setFont(f);
    const QString mention = QString::fromUtf8("© OpenStreetMap");
    const QRectF r(width() - 104, height() - 18, 100, 16);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 253, 248, 210));
    p.drawRoundedRect(r, 4, 4);
    p.setPen(QColor("#4B6461"));
    p.drawText(r, Qt::AlignCenter, mention);

    p.setClipping(false);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#EAE2D5"), 1));
    p.drawPath(forme);
}

void CarteGps::resizeEvent(QResizeEvent *)
{
    m_plus->move(width() - 40, 10);
    m_moins->move(width() - 40, 44);
}

void CarteGps::mousePressEvent(QMouseEvent *e)
{
    m_appui = m_dernier = e->position().toPoint();
    m_glisse = false;
    if (!m_choix) setCursor(Qt::ClosedHandCursor);
}

void CarteGps::mouseMoveEvent(QMouseEvent *e)
{
    if (!(e->buttons() & Qt::LeftButton)) return;
    const QPoint pos = e->position().toPoint();
    if ((pos - m_appui).manhattanLength() > 4) m_glisse = true;
    if (m_glisse) {
        m_centre -= QPointF(pos - m_dernier);
        m_dernier = pos;
        update();
    }
}

void CarteGps::mouseReleaseEvent(QMouseEvent *e)
{
    if (!m_choix) setCursor(Qt::OpenHandCursor);
    if (m_glisse || !m_choix || e->button() != Qt::LeftButton) return;
    double lat, lon;
    versGeo(m_centre - QPointF(width() / 2.0, height() / 2.0) + e->position(), lat, lon);
    setPosition(lat, lon, false);
    emit positionChoisie(lat, lon);
    retrouverAdresse(lat, lon);
}

void CarteGps::wheelEvent(QWheelEvent *e)
{
    zoomer(e->angleDelta().y() > 0 ? 1 : -1, e->position());
}

// Lit une position dans un texte collé : lien Google Maps (« @36.75,10.22 », « q=36.75,10.22 », « !3d36.75!4d10.22 »)
// ou simplement « 36.7512, 10.2234 ». Renvoie false s'il n'y a pas de coordonnées.
bool CarteGps::lirePosition(const QString &texte, double &lat, double &lon)
{
    static const QRegularExpression formes[] = {
        QRegularExpression("!3d(-?\\d+\\.\\d+)!4d(-?\\d+\\.\\d+)"),
        QRegularExpression("@(-?\\d+\\.\\d+),\\s*(-?\\d+\\.\\d+)"),
        QRegularExpression("[?&](?:q|query|destination|ll)=(-?\\d+\\.\\d+)(?:,|%2C)\\s*(-?\\d+\\.\\d+)"),
        QRegularExpression("^\\s*(-?\\d{1,2}\\.\\d+)\\s*[,; ]\\s*(-?\\d{1,3}\\.\\d+)\\s*$"),
    };
    for (const QRegularExpression &re : formes) {
        const QRegularExpressionMatch m = re.match(texte);
        if (!m.hasMatch()) continue;
        lat = m.captured(1).toDouble();
        lon = m.captured(2).toDouble();
        if (qAbs(lat) <= 90 && qAbs(lon) <= 180) return true;
    }
    return false;
}

// Adresse -> position. Ordre : coordonnées ou lien Google Maps collés (le plus fiable),
// lien court Google Maps (on suit la redirection), sinon recherche de l'adresse EN TUNISIE (Nominatim).
void CarteGps::chercherAdresse(const QString &adresse)
{
    const QString texte = adresse.trimmed();
    if (texte.isEmpty()) return;
    double lat, lon;
    if (lirePosition(texte, lat, lon)) {
        setPosition(lat, lon, true);
        emit positionChoisie(lat, lon);
        retrouverAdresse(lat, lon);
        return;
    }
    if (texte.startsWith("http", Qt::CaseInsensitive)) {   // lien court maps.app.goo.gl / goo.gl/maps
        QNetworkRequest req{QUrl(texte)};
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
        QNetworkReply *rep = m_reseau->get(req);
        connect(rep, &QNetworkReply::finished, this, [this, rep] {
            rep->deleteLater();
            double la, lo;
            const QString finale = QUrl::fromPercentEncoding(rep->url().toString().toUtf8());
            if (lirePosition(finale, la, lo) || lirePosition(QString::fromUtf8(rep->read(200000)), la, lo)) {
                setPosition(la, lo, true);
                emit positionChoisie(la, lo);
                retrouverAdresse(la, lo);
            } else {
                emit rechercheEchouee("Ce lien ne contient pas de position. Dans Google Maps, faites un clic droit sur "
                                      "l'endroit et copiez les chiffres (ex. 36.7512, 10.2234), puis collez-les ici.");
            }
        });
        return;
    }
    chercherNominatim(texte, 0);
}

void CarteGps::chercherNominatim(const QString &adresse, int essai)
{
    // Les adresses longues (« N° 8 rue ..., zone 1, Saint Gobain, Ben Arous, 2080 ») sont souvent introuvables
    // en entier : on enlève le début petit à petit (rue -> quartier -> ville) jusqu'à trouver.
    QStringList morceaux = adresse.split(',', Qt::SkipEmptyParts);
    for (QString &m : morceaux) m = m.trimmed();
    morceaux.removeAll(QString());
    morceaux.removeIf([](const QString &m) { return m.compare("Tunisie", Qt::CaseInsensitive) == 0
                                                   || m.compare("Tunisia", Qt::CaseInsensitive) == 0; });
    if (essai >= morceaux.size()) {
        emit rechercheEchouee("Adresse introuvable en Tunisie. Collez plutôt la position copiée de Google Maps "
                              "(clic droit sur l'endroit → les chiffres, ex. 36.7512, 10.2234), ou cliquez sur la carte.");
        return;
    }
    const QString q0 = morceaux.mid(essai).join(", ");
    QUrl url("https://nominatim.openstreetmap.org/search");
    QUrlQuery q;
    q.addQueryItem("q", q0);
    q.addQueryItem("format", "json");
    q.addQueryItem("limit", "1");
    q.addQueryItem("countrycodes", "tn");          // seulement en Tunisie
    q.addQueryItem("accept-language", "fr");
    url.setQuery(q);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
    QNetworkReply *rep = m_reseau->get(req);
    connect(rep, &QNetworkReply::finished, this, [this, rep, adresse, essai] {
        rep->deleteLater();
        if (rep->error() != QNetworkReply::NoError) {
            emit rechercheEchouee("Pas de connexion Internet : la carte ne peut pas chercher l'adresse.");
            return;
        }
        const QJsonArray res = QJsonDocument::fromJson(rep->readAll()).array();
        if (res.isEmpty()) {
            QTimer::singleShot(1100, this, [this, adresse, essai] { chercherNominatim(adresse, essai + 1); });  // 1 demande / s
            return;
        }
        const QJsonObject o = res.first().toObject();
        const double lat = o.value("lat").toString().toDouble(), lon = o.value("lon").toString().toDouble();
        setPosition(lat, lon, true);
        emit positionChoisie(lat, lon);
        if (essai > 0)
            emit rechercheEchouee("Seule une partie de l'adresse a été trouvée : vérifiez l'épingle et déplacez-la "
                                  "d'un clic si besoin.");
    });
}

// Position -> adresse (pour remplir le champ quand on clique sur la carte)
void CarteGps::retrouverAdresse(double lat, double lon)
{
    QUrl url("https://nominatim.openstreetmap.org/reverse");
    QUrlQuery q;
    q.addQueryItem("lat", QString::number(lat, 'f', 6));
    q.addQueryItem("lon", QString::number(lon, 'f', 6));
    q.addQueryItem("format", "json");
    q.addQueryItem("accept-language", "fr");
    url.setQuery(q);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
    QNetworkReply *rep = m_reseau->get(req);
    connect(rep, &QNetworkReply::finished, this, [this, rep] {
        rep->deleteLater();
        if (rep->error() != QNetworkReply::NoError) return;
        const QString texte = QJsonDocument::fromJson(rep->readAll()).object().value("display_name").toString();
        if (!texte.isEmpty()) emit adresseTrouvee(texte);
    });
}

// =============================================================================
//  Suggestions d'adresses pendant la frappe (service gratuit Photon, fait pour ça ; limité à la Tunisie)
// =============================================================================
void CarteGps::brancherSuggestions(QLineEdit *champ)
{
    auto *modele = new QStandardItemModel(champ);
    auto *completeur = new QCompleter(modele, champ);
    completeur->setCompletionMode(QCompleter::UnfilteredPopupCompletion);   // la liste vient du service
    completeur->setCaseSensitivity(Qt::CaseInsensitive);
    completeur->setMaxVisibleItems(7);
    completeur->setWidget(champ);
    QAbstractItemView *liste = completeur->popup();
    liste->setStyleSheet("QListView{background:#FFFFFF;border:1px solid #EAE2D5;border-radius:10px;padding:4px;"
                         "font-family:'DS Manrope';font-size:13px;color:#16363A;outline:0;}"
                         "QListView::item{padding:8px 10px;border-radius:6px;}"
                         "QListView::item:selected,QListView::item:hover{background:#F3EDE3;color:#13878A;}");

    auto *attente = new QTimer(champ);
    attente->setSingleShot(true);
    attente->setInterval(350);   // on attend que la personne arrête de taper
    connect(champ, &QLineEdit::textEdited, attente, [attente] { attente->start(); });

    connect(attente, &QTimer::timeout, this, [this, champ, modele, completeur] {
        const QString texte = champ->text().trimmed();
        double la, lo;
        if (texte.size() < 3 || texte.startsWith("http", Qt::CaseInsensitive) || lirePosition(texte, la, lo)) {
            completeur->popup()->hide();
            return;
        }
        if (m_suggestionEnCours) m_suggestionEnCours->abort();
        QUrl url("https://photon.komoot.io/api/");
        QUrlQuery q;
        q.addQueryItem("q", texte);
        q.addQueryItem("limit", "7");
        q.addQueryItem("lang", "fr");
        q.addQueryItem("bbox", "7.5,30.2,11.7,37.6");   // la Tunisie
        url.setQuery(q);
        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
        QNetworkReply *rep = m_reseau->get(req);
        m_suggestionEnCours = rep;
        connect(rep, &QNetworkReply::finished, this, [this, rep, champ, modele, completeur] {
            rep->deleteLater();
            if (m_suggestionEnCours == rep) m_suggestionEnCours = nullptr;
            if (rep->error() != QNetworkReply::NoError) return;
            const QJsonArray res = QJsonDocument::fromJson(rep->readAll()).object().value("features").toArray();
            modele->clear();
            QSet<QString> dejaVu;
            for (const QJsonValue &v : res) {
                const QJsonObject o = v.toObject();
                const QJsonObject pr = o.value("properties").toObject();
                if (pr.value("countrycode").toString().compare("TN", Qt::CaseInsensitive) != 0) continue;
                QStringList morceaux;
                const QString rue = (pr.value("housenumber").toString() + " " + pr.value("street").toString()).trimmed();
                for (const QString &m : {pr.value("name").toString(), rue, pr.value("district").toString(),
                                         pr.value("city").toString(), pr.value("county").toString(),
                                         pr.value("state").toString(), pr.value("postcode").toString()})
                    if (!m.isEmpty() && !morceaux.contains(m)) morceaux << m;
                const QString libelle = morceaux.join(", ");
                if (libelle.isEmpty() || dejaVu.contains(libelle)) continue;
                dejaVu.insert(libelle);
                const QJsonArray c = o.value("geometry").toObject().value("coordinates").toArray();
                auto *item = new QStandardItem(libelle);
                item->setData(c.at(1).toDouble(), Qt::UserRole);       // latitude
                item->setData(c.at(0).toDouble(), Qt::UserRole + 1);   // longitude
                modele->appendRow(item);
            }
            if (modele->rowCount() > 0 && champ->hasFocus()) {
                completeur->setCompletionPrefix(QString());
                completeur->complete(QRect(0, 0, champ->width(), champ->height()));
            } else {
                completeur->popup()->hide();
            }
        });
    });

    connect(completeur, QOverload<const QModelIndex &>::of(&QCompleter::activated), this,
            [this, champ](const QModelIndex &i) {
        const double lat = i.data(Qt::UserRole).toDouble(), lon = i.data(Qt::UserRole + 1).toDouble();
        champ->setText(i.data().toString());
        setPosition(lat, lon, true);
        emit positionChoisie(lat, lon);
    });
}


// =============================================================================
//  design/design.cpp
// =============================================================================
#include <QHash>
// (#include "design.h" : dans ce fichier)
// (#include "langue.h" : dans ce fichier)

#include <QFontDatabase>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QtMath>
#include <cmath>

namespace Design {

// =============================================================================
//  Polices
// =============================================================================
void chargerPolices()
{
    static bool fait = false;
    if (fait) return;
    fait = true;
    for (const char *f : {":/fonts/playfair_bold.ttf", ":/fonts/playfair_italic.ttf", ":/fonts/manrope_extrabold.ttf",
                          ":/fonts/dsmanrope_regular.ttf", ":/fonts/dsmanrope_semibold.ttf", ":/fonts/dsmanrope_bold.ttf",
                          ":/fonts/dsplayfair_regular.ttf", ":/fonts/dsplayfair_bold.ttf", ":/fonts/dslemonada.ttf"})
        QFontDatabase::addApplicationFont(f);
}

QFont police(const QString &famille, double px, double espacement)
{
    QFont f(famille);
    f.setPixelSize(qMax(1, qRound(px)));
    f.setStyleStrategy(QFont::PreferAntialias);
    if (espacement != 100) f.setLetterSpacing(QFont::PercentageSpacing, espacement);
    return f;
}

// =============================================================================
//  Courbes
// =============================================================================
double borne(double v) { return qBound(0.0, v, 1.0); }
double phase(double t, double debut, double duree) { return duree <= 0 ? (t >= debut ? 1 : 0) : borne((t - debut) / duree); }
double sortieCubique(double x) { return 1 - qPow(1 - x, 3); }
double sortieQuartique(double x) { return 1 - qPow(1 - x, 4); }
double entreeSortie(double x) { return x < 0.5 ? 4 * x * x * x : 1 - qPow(-2 * x + 2, 3) / 2; }
double rebond(double x)
{
    const double c1 = 1.50158, c3 = c1 + 1;
    return 1 + c3 * qPow(x - 1, 3) + c1 * qPow(x - 1, 2);
}
QColor alpha(QColor c, double a)
{
    c.setAlphaF(borne(a) * c.alphaF());
    return c;
}

// =============================================================================
//  Icônes au trait : tracées dans une grille 24 x 24 puis mises à l'échelle
// =============================================================================
void icone(QPainter &p, const QString &nom, const QRectF &zone, const QColor &couleur, double epaisseur)
{
    p.save();
    p.translate(zone.topLeft());
    p.scale(zone.width() / 24.0, zone.height() / 24.0);
    p.setPen(QPen(couleur, epaisseur, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    QPainterPath c;
    auto ligne = [&](double x1, double y1, double x2, double y2) { c.moveTo(x1, y1); c.lineTo(x2, y2); };

    if (nom == "utilisateur") {
        c.addEllipse(QPointF(12, 8), 4, 4);
        c.moveTo(4, 21); c.cubicTo(4, 16.5, 7.6, 14, 12, 14); c.cubicTo(16.4, 14, 20, 16.5, 20, 21);
    } else if (nom == "utilisateurs") {
        c.addEllipse(QPointF(9, 8), 3.6, 3.6);
        c.moveTo(2.5, 20); c.cubicTo(2.5, 16, 5.5, 13.8, 9, 13.8); c.cubicTo(12.5, 13.8, 15.5, 16, 15.5, 20);
        c.moveTo(15.5, 4.6); c.cubicTo(17.5, 5, 18.6, 6.5, 18.6, 8); c.cubicTo(18.6, 9.5, 17.5, 11, 15.5, 11.4);
        c.moveTo(17.6, 14.2); c.cubicTo(19.8, 14.9, 21.5, 16.8, 21.5, 20);
    } else if (nom == "cadenas") {
        c.addRoundedRect(QRectF(5, 11, 14, 10), 2.5, 2.5);
        c.moveTo(8, 11); c.lineTo(8, 7.5); c.arcTo(QRectF(8, 3.5, 8, 8), 180, -180); c.lineTo(16, 11);
    } else if (nom == "oeil" || nom == "oeil-barre") {
        c.moveTo(2, 12);
        c.cubicTo(5, 6.5, 8.5, 5, 12, 5); c.cubicTo(15.5, 5, 19, 6.5, 22, 12);
        c.cubicTo(19, 17.5, 15.5, 19, 12, 19); c.cubicTo(8.5, 19, 5, 17.5, 2, 12);
        c.addEllipse(QPointF(12, 12), 3, 3);
        if (nom == "oeil-barre") ligne(3.5, 3.5, 20.5, 20.5);
    } else if (nom == "fleche") {
        ligne(5, 12, 19, 12); c.moveTo(13, 6); c.lineTo(19, 12); c.lineTo(13, 18);
    } else if (nom == "alerte") {
        c.addEllipse(QPointF(12, 12), 9, 9);
        ligne(12, 7.5, 12, 13); ligne(12, 16.5, 12, 16.6);
    } else if (nom == "flocon") {
        for (int k = 0; k < 4; ++k) {
            const double a = qDegreesToRadians(45.0 * k);
            ligne(12 - 9 * qCos(a), 12 - 9 * qSin(a), 12 + 9 * qCos(a), 12 + 9 * qSin(a));
        }
    } else if (nom == "camion") {
        c.addRoundedRect(QRectF(1.5, 6, 12.5, 10), 1.2, 1.2);
        c.moveTo(14, 9); c.lineTo(18, 9); c.lineTo(21.5, 12.5); c.lineTo(21.5, 16); c.lineTo(14, 16);
        c.addEllipse(QPointF(6, 18), 2, 2);
        c.addEllipse(QPointF(17.5, 18), 2, 2);
    } else if (nom == "cle") {
        ligne(4, 20, 12.2, 11.8);
        c.moveTo(12.2, 11.8);
        c.arcTo(QRectF(11, 2.6, 10, 10), 225, 290);
        c.moveTo(18.5, 3.3); c.lineTo(15.6, 6.2); c.lineTo(17.8, 8.4); c.lineTo(20.7, 5.5);
    } else if (nom == "ciseaux") {
        c.addEllipse(QPointF(6, 6), 3, 3);
        c.addEllipse(QPointF(6, 18), 3, 3);
        ligne(20, 4, 8.1, 15.9); ligne(14.5, 14.5, 20, 20); ligne(8.1, 8.1, 12, 12);
    } else if (nom == "tshirt") {
        c.moveTo(8, 3); c.lineTo(3.5, 5.2); c.lineTo(2, 9.5); c.lineTo(5.5, 10.8); c.lineTo(5.5, 21);
        c.lineTo(18.5, 21); c.lineTo(18.5, 10.8); c.lineTo(22, 9.5); c.lineTo(20.5, 5.2); c.lineTo(16, 3);
        c.cubicTo(15.4, 4.6, 13.9, 5.6, 12, 5.6); c.cubicTo(10.1, 5.6, 8.6, 4.6, 8, 3);
    } else if (nom == "panier") {
        c.moveTo(2, 3); c.lineTo(5, 3); c.lineTo(7.6, 15.2); c.lineTo(18.8, 15.2); c.lineTo(21, 7); c.lineTo(6, 7);
        c.addEllipse(QPointF(9, 20), 1.4, 1.4);
        c.addEllipse(QPointF(18, 20), 1.4, 1.4);
    } else if (nom == "boite") {
        c.moveTo(21, 7.5); c.lineTo(12, 3); c.lineTo(3, 7.5); c.lineTo(3, 16.5); c.lineTo(12, 21); c.lineTo(21, 16.5);
        c.closeSubpath();
        c.moveTo(3, 7.5); c.lineTo(12, 12); c.lineTo(21, 7.5);
        ligne(12, 12, 12, 21);
    } else if (nom == "magasin") {
        c.moveTo(3, 9); c.lineTo(5, 4); c.lineTo(19, 4); c.lineTo(21, 9); c.closeSubpath();
        c.moveTo(4.5, 9); c.lineTo(4.5, 20); c.lineTo(19.5, 20); c.lineTo(19.5, 9);
        c.moveTo(10, 20); c.lineTo(10, 14); c.lineTo(14, 14); c.lineTo(14, 20);
    } else if (nom == "tendance") {
        c.moveTo(3, 17); c.lineTo(9, 11); c.lineTo(13, 15); c.lineTo(21, 7);
        c.moveTo(14, 7); c.lineTo(21, 7); c.lineTo(21, 14);
    } else if (nom == "horloge") {
        c.addEllipse(QPointF(12, 12), 9, 9);
        c.moveTo(12, 7); c.lineTo(12, 12); c.lineTo(15.5, 14);
    } else if (nom == "check") {
        c.moveTo(5, 12.5); c.lineTo(9.5, 17); c.lineTo(19, 7);
    } else if (nom == "plus") {
        ligne(12, 5, 12, 19); ligne(5, 12, 19, 12);
    } else if (nom == "telecharger") {
        ligne(12, 4, 12, 15); c.moveTo(7, 10); c.lineTo(12, 15); c.lineTo(17, 10); ligne(5, 20, 19, 20);
    } else if (nom == "calendrier") {
        c.addRoundedRect(QRectF(3, 5, 18, 16), 2.5, 2.5);
        ligne(3, 10, 21, 10); ligne(8, 3, 8, 7); ligne(16, 3, 16, 7);
    } else if (nom == "pouls") {
        c.moveTo(2.5, 12); c.lineTo(7, 12); c.lineTo(10, 5); c.lineTo(14, 19); c.lineTo(17, 12); c.lineTo(21.5, 12);
    } else if (nom == "etoile") {
        for (int k = 0; k < 10; ++k) {
            const double r = (k % 2) ? 4.2 : 9.5, a = qDegreesToRadians(-90.0 + 36.0 * k);
            const QPointF pt(12 + r * qCos(a), 12.6 + r * qSin(a));
            if (k == 0) c.moveTo(pt); else c.lineTo(pt);
        }
        c.closeSubpath();
    } else if (nom == "maison") {
        c.moveTo(3, 11); c.lineTo(12, 3.5); c.lineTo(21, 11);
        c.moveTo(5.5, 9.5); c.lineTo(5.5, 20.5); c.lineTo(18.5, 20.5); c.lineTo(18.5, 9.5);
        c.moveTo(10, 20.5); c.lineTo(10, 14.5); c.lineTo(14, 14.5); c.lineTo(14, 20.5);
    }
    p.drawPath(c);
    p.restore();
}

QIcon iconeQt(const QString &nom, const QColor &couleur, double epaisseur)
{
    QPixmap pix(96, 96);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    icone(p, nom, QRectF(0, 0, 96, 96), couleur, epaisseur);
    p.end();
    return QIcon(pix);
}

// =============================================================================
//  Ombre douce (plusieurs rectangles arrondis très transparents)
// =============================================================================
void ombre(QPainter &p, const QRectF &r, double rayon, double s, double force)
{
    p.save();
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 7; ++i) {
        const double e = (i + 1) * 3.0 * s;
        p.setBrush(QColor(0, 30, 34, int(9 * force)));
        p.drawRoundedRect(r.adjusted(-e * 0.6, 12 * s - e * 0.2, e * 0.6, 12 * s + e), rayon + e, rayon + e);
    }
    p.restore();
}

// =============================================================================
//  Cartes flottantes : un métier de chaque module
// =============================================================================
QVector<Carte> cartesMetiers()
{
    return {
        {"flocon", BLEU_HIVER, BLEU_PALE, "PRODUITS", "Laine → Hiver", false},
        {"camion", TEAL, QColor("#E4EFEA"), "COMMANDES", "Livraison en route", false},
        {"cle", ORANGE_FONCE, CREME_ORANGE, "ÉQUIPEMENTS", "Entretien planifié", false},
        {"utilisateurs", TURQUOISE, QColor("#E4EFEA"), "EMPLOYÉS", "Équipe pointée", false},
        {"ciseaux", ENCRE_FONCEE, QColor(255, 255, 255, 90), "ATELIER", "Production lancée", true},
        {"magasin", BLEU_HIVER, BLEU_PALE, "FOURNISSEURS", "Tissu réceptionné", false},
    };
}

QSizeF tailleCarte(const Carte &c, double s)
{
    const QFontMetricsF fmM(police(GRAS, 10 * s, 112)), fmT(police(GRAS, 13.5 * s));
    const double texte = qMax(fmM.horizontalAdvance(Langue::tr(c.module)), fmT.horizontalAdvance(Langue::tr(c.texte)));
    return QSizeF(12 * s + 34 * s + 11 * s + texte + 16 * s, 56 * s);
}

QRectF dessinerCarte(QPainter &p, const QPointF &origine, const Carte &c, double s, double opacite)
{
    const QRectF r(origine, tailleCarte(c, s));
    if (opacite <= 0) return r;
    p.save();
    p.setOpacity(p.opacity() * opacite);
    ombre(p, r, 14 * s, s);
    p.setPen(Qt::NoPen);
    p.setBrush(c.orange ? ORANGE : QColor(Qt::white));
    p.drawRoundedRect(r, 14 * s, 14 * s);

    const QRectF ic(r.left() + 12 * s, r.center().y() - 17 * s, 34 * s, 34 * s);
    p.setBrush(c.fondIcone);
    p.drawRoundedRect(ic, 10 * s, 10 * s);
    icone(p, c.icone, ic.adjusted(8 * s, 8 * s, -8 * s, -8 * s), c.accent, 2.1);

    const double tx = ic.right() + 11 * s;
    p.setFont(police(GRAS, 10 * s, 112));
    p.setPen(c.orange ? alpha(ENCRE_FONCEE, 0.7) : GRIS);
    p.drawText(QPointF(tx, r.top() + 23 * s), Langue::tr(c.module));
    p.setFont(police(GRAS, 13.5 * s));
    p.setPen(c.orange ? ENCRE_FONCEE : c.accent);
    p.drawText(QPointF(tx, r.top() + 42 * s), Langue::tr(c.texte));
    p.restore();
    return r;
}

// =============================================================================
//  Vagues
// =============================================================================
void dessinerVagues(QPainter &p, const QRectF &zone, const QVector<Vague> &vagues, double t, double s,
                    double montee, double frequence)
{
    const double W = zone.width(), bas = zone.bottom();
    p.save();
    p.setPen(Qt::NoPen);
    for (int i = 0; i < vagues.size(); ++i) {
        const Vague &v = vagues[i];
        const double entree = sortieCubique(borne(montee * 1.25 - i * 0.08));
        const double moyenne = bas - v.hauteur * s + (1 - entree) * (v.hauteur + 2 * v.amplitude + 40) * s;
        const double w = 2 * M_PI * t / v.periode * v.sens;
        QPainterPath chemin(QPointF(zone.left(), bas + 2));
        const double pas = qMax(3.0, 5 * s);
        for (double x = 0; x <= W + pas; x += pas) {
            const double u = x / W * 2 * M_PI * frequence;
            const double y = moyenne + v.amplitude * s * (qSin(u * 1.0 + v.dephasage + w)
                                                          + 0.35 * qSin(u * 2.2 + v.dephasage * 1.7 + w * 1.4));
            chemin.lineTo(zone.left() + x, y);
        }
        chemin.lineTo(zone.left() + W + pas, bas + 2);
        chemin.closeSubpath();
        p.setBrush(v.couleur);
        p.drawPath(chemin);
    }
    p.restore();
}

}   // namespace Design

// =============================================================================
//  Motif de fleurs (fond du logo / carte de visite) : fleurs à 8 pétales, emboîtées, en quinconce
// =============================================================================
namespace Design {
void fleur(QPainterPath &chemin, const QPointF &c, double R)
{
    // 8 pointes, côtés légèrement creusés (courbe vers le centre)
    const double creux = 0.70;
    for (int k = 0; k < 8; ++k) {
        const double a0 = M_PI / 4 * k, a1 = a0 + M_PI / 4, am = (a0 + a1) / 2;
        const QPointF p0 = c + QPointF(R * qCos(a0), R * qSin(a0));
        const QPointF p1 = c + QPointF(R * qCos(a1), R * qSin(a1));
        const QPointF ctrl = c + QPointF(R * creux * qCos(am), R * creux * qSin(am));
        if (k == 0) chemin.moveTo(p0);
        chemin.quadTo(ctrl, p1);
    }
    chemin.closeSubpath();
}

void fleurEmboitee(QPainterPath &chemin, const QPointF &c, double R)
{
    fleur(chemin, c, R);
    fleur(chemin, c, R * 0.62);
    fleur(chemin, c, R * 0.26);
}

void etoile(QPainter &p, const QPointF &centre, double rayon, const QColor &couleur, double epaisseur)
{
    // (nom gardé pour ne rien casser) : petite fleur à 8 pétales
    QPainterPath chemin;
    fleur(chemin, centre, rayon);
    fleur(chemin, centre, rayon * 0.42);
    p.save();
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(couleur, epaisseur, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(chemin);
    p.restore();
}

void motifEtoiles(QPainter &p, const QRectF &zone, const QColor &couleur, double pas, double epaisseur,
                  const QPointF &decalage)
{
    if (pas < 8) return;
    // rapidité : une seule tuile (une étoile + deux losanges) dessinée une fois, puis répétée
    const int n = qRound(pas);
    const double dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
    static QHash<QString, QPixmap> cache;
    const QString cle = QStringLiteral("%1/%2/%3/%4").arg(couleur.rgba()).arg(n).arg(epaisseur).arg(dpr);
    QPixmap tuile = cache.value(cle);
    if (tuile.isNull()) {
        if (cache.size() > 64) cache.clear();
        tuile = QPixmap(qCeil(n * dpr), qCeil(n * dpr));
        tuile.setDevicePixelRatio(dpr);
        tuile.fill(Qt::transparent);
        QPainter t(&tuile);
        t.setRenderHint(QPainter::Antialiasing);
        QPainterPath chemin;
        for (int j = -1; j <= 1; ++j)
            for (int i = -1; i <= 1; ++i) {
                fleurEmboitee(chemin, QPointF(i * n, j * n), n * 0.37);
                fleurEmboitee(chemin, QPointF(i * n + n / 2.0, j * n + n / 2.0), n * 0.37);
            }
        t.setBrush(Qt::NoBrush);
        t.setPen(QPen(couleur, epaisseur));
        t.drawPath(chemin);
        t.end();
        cache.insert(cle, tuile);
    }
    double ox = std::fmod(-decalage.x(), double(n)), oy = std::fmod(-decalage.y(), double(n));
    if (ox < 0) ox += n;
    if (oy < 0) oy += n;
    p.drawTiledPixmap(zone, tuile, QPointF(ox, oy));
}
}   // namespace Design


// =============================================================================
//  design/dialogue.cpp
// =============================================================================
// (#include "dialogue.h" : dans ce fichier)
// (#include "fenetres.h" : dans ce fichier)

#include <QColor>
#include <QPalette>
#include <QWidget>

void Dialogue::paletteClaire(QWidget *w)
{
    QPalette p;
    p.setColor(QPalette::Window, QColor("#FAF6EF"));
    p.setColor(QPalette::WindowText, QColor("#16363A"));
    p.setColor(QPalette::Base, Qt::white);
    p.setColor(QPalette::AlternateBase, QColor("#FAF6EF"));
    p.setColor(QPalette::Text, QColor("#16363A"));
    p.setColor(QPalette::PlaceholderText, QColor("#5AA29B"));
    p.setColor(QPalette::Button, Qt::white);
    p.setColor(QPalette::ButtonText, QColor("#13878A"));
    p.setColor(QPalette::BrightText, Qt::white);
    p.setColor(QPalette::Highlight, QColor("#C4ECE2"));
    p.setColor(QPalette::HighlightedText, QColor("#13878A"));
    p.setColor(QPalette::ToolTipBase, Qt::white);
    p.setColor(QPalette::ToolTipText, QColor("#16363A"));
    p.setColor(QPalette::Light, Qt::white);
    p.setColor(QPalette::Midlight, QColor("#E4EFEA"));
    p.setColor(QPalette::Mid, QColor("#C4ECE2"));
    p.setColor(QPalette::Dark, QColor("#C4ECE2"));
    p.setColor(QPalette::Shadow, QColor("#5AA29B"));
    p.setColor(QPalette::Link, QColor("#13878A"));
    for (QPalette::ColorGroup g : {QPalette::Disabled}) {
        p.setColor(g, QPalette::Text, QColor("#5AA29B"));
        p.setColor(g, QPalette::ButtonText, QColor("#5AA29B"));
        p.setColor(g, QPalette::WindowText, QColor("#5AA29B"));
    }
    w->setPalette(p);
}


// Petites fenêtres (message, confirmation) : une seule fenêtre commune à tous les modules
// (design/fenetres.cpp : bandeau en dégradé, coins arrondis, tailles compactes)
void Dialogue::message(QWidget *parent, const QString &titre, const QString &texte, const QString &type)
{
    Fenetre::Type t = Fenetre::Info;
    if (type == "succes") t = Fenetre::Succes;
    if (type == "alerte") t = Fenetre::Alerte;
    if (type == "erreur") t = Fenetre::Erreur;
    Fenetre::message(parent, titre, texte, t);
}

bool Dialogue::confirmer(QWidget *parent, const QString &titre, const QString &texte, const QString &oui, bool danger)
{
    return Fenetre::confirmer(parent, titre, texte, oui, danger);
}



// =============================================================================
//  design/documentsections.cpp
// =============================================================================
namespace fichier_design_documentsections_cpp {}
using namespace fichier_design_documentsections_cpp;
// (#include "documentsections.h" : dans ce fichier)
// (#include "langue.h" : dans ce fichier)

#include <QDate>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

using namespace ProduitInterface;

namespace fichier_design_documentsections_cpp {
const qreal MARGE_documentsections = 56;
const qreal HAUT_documentsections = 262;
const qreal BAS_documentsections = DocumentImprimable::HAUTEUR - 104;
const qreal LARGEUR_UTILE = DocumentImprimable::LARGEUR - 2 * MARGE_documentsections;
const qreal PAD_documentsections = 12;
QFont policeDoc(int px, bool gras = false) { return dessin::police(px, gras); }

qreal hauteurTexte(const QString &t, const QFont &f, qreal largeur)
{
    const QFontMetricsF fm(f);
    return fm.boundingRect(QRectF(0, 0, qMax<qreal>(20, largeur), 100000), Qt::TextWordWrap, t).height();
}
} // namespace

DocumentSections::DocumentSections(const QString &titre, const QString &sousTitre, const QString &infos)
    : m_titre(titre), m_sousTitre(sousTitre), m_infos(infos)
{
}

void DocumentSections::titreSection(const QString &t)
{
    m_excel << ExcelMaison::Rang{ExcelMaison::Vide, {}} << ExcelMaison::Rang{ExcelMaison::Section, {{t}}};
    m_elements.append({58, [t](QPainter &p, qreal y) {
        p.setPen(dessin::TEAL_CLAIR);
        p.setFont(policeDoc(26, true));
        Langue::drawText(p, QRectF(MARGE_documentsections, y + 14, LARGEUR_UTILE, 34), Qt::AlignLeft | Qt::AlignVCenter, t);
        p.fillRect(QRectF(MARGE_documentsections, y + 50, 60, 4), dessin::ORANGE);
    }});
}

void DocumentSections::cases(const QList<Case> &liste)
{
    if (liste.isEmpty()) return;
    for (const Case &c : liste)
        m_excel << ExcelMaison::Rang{ExcelMaison::Ligne, {ExcelMaison::Cellule{c.etiquette, QColor("#4B6461"), true},
                                                          ExcelMaison::Cellule{QString(c.valeur).replace('\n', " · "), c.couleur, true}}};
    const int n = int(liste.size());
    const qreal ecart = 16, l = (LARGEUR_UTILE - (n - 1) * ecart) / n;
    qreal h = 0;
    for (const Case &c : liste) h = qMax(h, hauteurTexte(c.valeur, policeDoc(22, true), l - 2 * 18));
    const qreal hCase = 40 + h + 22;
    m_elements.append({hCase + 14, [liste, l, ecart, hCase](QPainter &p, qreal y) {
        for (int i = 0; i < liste.size(); ++i) {
            const QRectF r(MARGE_documentsections + i * (l + ecart), y + 6, l, hCase);
            QPainterPath f;
            f.addRoundedRect(r, 12, 12);
            p.fillPath(f, dessin::FOND);
            p.setPen(QPen(dessin::BORD, 1.5));
            p.drawPath(f);
            p.setPen(QColor("#4B6461"));
            p.setFont(policeDoc(16, true));
            Langue::drawText(p, QRectF(r.left() + 18, r.top() + 12, r.width() - 36, 24), Qt::AlignLeft | Qt::AlignVCenter,
                             liste[i].etiquette.toUpper());
            p.setPen(liste[i].couleur.isValid() ? liste[i].couleur : dessin::TEXTE);
            p.setFont(policeDoc(22, true));
            Langue::drawText(p, QRectF(r.left() + 18, r.top() + 40, r.width() - 36, r.height() - 48),
                             Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, liste[i].valeur);
        }
    }});
}

void DocumentSections::puces(const QList<Puce> &liste)
{
    for (const Puce &pu : liste) {
        m_excel << ExcelMaison::Rang{ExcelMaison::Texte, {ExcelMaison::Cellule{QStringLiteral("•  ") + pu.texte, pu.couleur, false}}};
        const qreal h = hauteurTexte(pu.texte, policeDoc(19), LARGEUR_UTILE - 40) + 12;
        m_elements.append({h, [pu, h](QPainter &p, qreal y) {
            p.setPen(Qt::NoPen);
            p.setBrush(pu.couleur.isValid() ? pu.couleur : dessin::TEAL_CLAIR);
            p.drawEllipse(QPointF(MARGE_documentsections + 8, y + 17), 6, 6);
            p.setPen(dessin::TEXTE);
            p.setFont(policeDoc(19));
            Langue::drawText(p, QRectF(MARGE_documentsections + 28, y + 4, LARGEUR_UTILE - 40, h), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                             pu.texte);
        }});
    }
}

void DocumentSections::texte(const QString &t, const QColor &couleur)
{
    m_excel << ExcelMaison::Rang{ExcelMaison::Texte, {ExcelMaison::Cellule{t, couleur, false}}};
    const qreal h = hauteurTexte(t, policeDoc(19), LARGEUR_UTILE) + 14;
    m_elements.append({h, [t, couleur, h](QPainter &p, qreal y) {
        p.setPen(couleur.isValid() ? couleur : QColor("#4B6461"));
        p.setFont(policeDoc(19));
        Langue::drawText(p, QRectF(MARGE_documentsections, y + 4, LARGEUR_UTILE, h), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, t);
    }});
}

void DocumentSections::tableau(const QList<TableauImprimable::Colonne> &colonnesIn,
                               const QList<TableauImprimable::Ligne> &lignes, const QString &siVide)
{
    if (lignes.isEmpty()) {
        if (!siVide.isEmpty()) texte(siVide);
        return;
    }
    {
        ExcelMaison::Rang entete{ExcelMaison::Entete, {}};
        for (const auto &c : colonnesIn) entete.cellules << ExcelMaison::Cellule{c.titre, QColor(), true};
        m_excel << entete;
        for (const auto &l : lignes) m_excel << ExcelMaison::Rang{ExcelMaison::Ligne, TableauImprimable::versExcel(l)};
        m_colonnesExcel = qMax(m_colonnesExcel, int(colonnesIn.size()));
    }
    QList<TableauImprimable::Colonne> colonnes = colonnesIn;
    double total = 0;
    for (const auto &c : colonnes) total += c.part;
    QList<qreal> x;
    qreal cx = MARGE_documentsections;
    for (auto &c : colonnes) {
        c.part /= total;
        x << cx;
        cx += LARGEUR_UTILE * c.part;
    }
    x << cx;
    const int groupe = m_groupe++;
    // ligne de titres (répétée en haut d'une nouvelle page)
    m_elements.append({46, [colonnes, x](QPainter &p, qreal y) {
        QPainterPath f;
        f.addRoundedRect(QRectF(MARGE_documentsections, y, LARGEUR_UTILE, 46), 10, 10);
        p.fillPath(f, dessin::TEAL_CLAIR);
        p.setPen(Qt::white);
        p.setFont(policeDoc(17, true));
        for (int c = 0; c < colonnes.size(); ++c)
            Langue::drawText(p, QRectF(x[c] + PAD_documentsections, y, x[c + 1] - x[c] - 2 * PAD_documentsections, 46),
                             (colonnes[c].centre ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignVCenter, colonnes[c].titre);
    }, groupe, true});
    for (int i = 0; i < lignes.size(); ++i) {
        const TableauImprimable::Ligne l = lignes[i];
        qreal h = 0;
        for (int c = 0; c < colonnes.size() && c < l.size(); ++c)
            h = qMax(h, hauteurTexte(l[c].texte, policeDoc(18, l[c].gras), x[c + 1] - x[c] - 2 * PAD_documentsections));
        h = qMax<qreal>(44, h + 2 * PAD_documentsections + 2);
        m_elements.append({h, [colonnes, x, l, h, i](QPainter &p, qreal y) {
            if (i % 2 == 1) p.fillRect(QRectF(MARGE_documentsections, y, LARGEUR_UTILE, h), dessin::FOND);
            p.setPen(QPen(dessin::BORD, 1.5));
            p.drawLine(QPointF(MARGE_documentsections, y + h), QPointF(MARGE_documentsections + LARGEUR_UTILE, y + h));
            for (int c = 0; c < colonnes.size() && c < l.size(); ++c) {
                p.setFont(policeDoc(18, l[c].gras));
                p.setPen(l[c].couleur.isValid() ? l[c].couleur : dessin::TEXTE);
                Langue::drawText(p, QRectF(x[c] + PAD_documentsections, y + PAD_documentsections, x[c + 1] - x[c] - 2 * PAD_documentsections, h - 2 * PAD_documentsections),
                                 (colonnes[c].centre ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignTop | Qt::TextWordWrap,
                                 l[c].texte);
            }
        }, groupe, false});
    }
    m_elements.append({18, [](QPainter &, qreal) {}});
}

void DocumentSections::fin()
{
    m_pages.clear();
    QList<int> page;
    qreal y = HAUT_documentsections;
    int enteteGroupe = -1;   // indice de la ligne de titres du tableau en cours
    for (int i = 0; i < m_elements.size(); ++i) {
        const Element &e = m_elements[i];
        if (e.repete) enteteGroupe = i;
        else if (e.groupe < 0) enteteGroupe = -1;
        qreal h = e.hauteur;
        // un titre de section ou de tableau ne reste pas seul en bas de page
        const bool seul = (e.repete || (e.groupe < 0 && i + 1 < m_elements.size() && e.hauteur == 58));
        const qreal besoin = seul && i + 1 < m_elements.size() ? h + m_elements[i + 1].hauteur : h;
        if (!page.isEmpty() && y + besoin > BAS_documentsections) {
            m_pages << page;
            page.clear();
            y = HAUT_documentsections;
            if (!e.repete && e.groupe >= 0 && enteteGroupe >= 0) {   // tableau coupé : on reprend ses titres
                page << -(enteteGroupe + 1);
                y += m_elements[enteteGroupe].hauteur;
            }
        }
        page << i;
        y += h;
    }
    if (!page.isEmpty() || m_pages.isEmpty()) m_pages << page;
}

void DocumentSections::dessinerPage(QPainter &p, int page) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);

    QLinearGradient degrade(0, 0, LARGEUR, 0);
    degrade.setColorAt(0, TEAL);
    degrade.setColorAt(1, TEAL_CLAIR);
    p.fillRect(QRect(0, 0, LARGEUR, 220), degrade);
    p.fillRect(QRect(0, 220, LARGEUR, 8), ORANGE);
    QPixmap logo(":/icons/logo_blanc.png");
    if (!logo.isNull())
        p.drawPixmap(QRectF(56, 22, 226, 176), logo, QRectF(logo.rect()));
    p.setPen(Qt::white);
    p.setFont(policeDoc(50, true));
    Langue::drawText(p, QRectF(320, 36, LARGEUR - 380, 70), Qt::AlignLeft | Qt::AlignVCenter,
                     p.fontMetrics().elidedText(m_titre, Qt::ElideRight, LARGEUR - 380));
    p.setFont(policeDoc(22));
    Langue::drawText(p, QRectF(320, 110, LARGEUR - 380, 34), Qt::AlignLeft | Qt::AlignVCenter, m_sousTitre);
    p.setFont(policeDoc(19));
    p.setPen(QColor(255, 255, 255, 215));
    Langue::drawText(p, QRectF(320, 148, LARGEUR - 380, 30), Qt::AlignLeft | Qt::AlignVCenter, m_infos);

    qreal y = HAUT_documentsections;
    for (int i : m_pages.value(page)) {
        const Element &e = m_elements[i < 0 ? -i - 1 : i];
        e.dessiner(p, y);
        y += e.hauteur;
    }

    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(MARGE_documentsections, HAUTEUR - 80), QPointF(LARGEUR - MARGE_documentsections, HAUTEUR - 80));
    p.setFont(policeDoc(18));
    p.setPen(GRIS);
    Langue::drawText(p, QRectF(MARGE_documentsections, HAUTEUR - 74, 700, 50), Qt::AlignLeft | Qt::AlignVCenter,
                     "Dar el san3aa — Connecter • Produire • Réussir");
    Langue::drawText(p, QRectF(LARGEUR - MARGE_documentsections - 300, HAUTEUR - 74, 300, 50), Qt::AlignRight | Qt::AlignVCenter,
                     QString("Page %1 / %2").arg(page + 1).arg(nombrePages()));
    p.restore();
}

QList<ExcelMaison::Feuille> DocumentSections::feuillesExcel() const
{
    ExcelMaison::Feuille f;
    f.nom = m_titre;
    for (int c = 0; c < m_colonnesExcel; ++c) f.largeurs << (c == 0 ? 22 : 24);
    f.rangs << ExcelMaison::Rang{ExcelMaison::Titre, {{m_titre}}} << ExcelMaison::Rang{ExcelMaison::SousTitre, {{m_sousTitre}}}
            << ExcelMaison::Rang{ExcelMaison::SousTitre, {{m_infos}}};
    f.rangs << m_excel;
    return {f};
}


// =============================================================================
//  design/excelmaison.cpp
// =============================================================================
// (#include "excelmaison.h" : dans ce fichier)
// (#include "langue.h" : dans ce fichier)

#include <QFontMetricsF>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <private/qzipwriter_p.h>

namespace ExcelMaison {

namespace {
const QColor TEAL("#13878A"), NUIT("#0F6F74"), TEXTE("#16363A"), GRIS("#4B6461"), CREME("#FAF6EF"), LIN("#F3EDE3"),
    TRAIT("#DCD2C1");

QString xml(const QString &s)
{
    QString t = s.toHtmlEscaped();
    t.remove(QRegularExpression("[\\x00-\\x08\\x0B\\x0C\\x0E-\\x1F]"));
    return t;
}
QString argb(const QColor &c) { return QString("FF%1").arg(c.name().mid(1).toUpper()); }
QString colonne(int c)
{
    QString s;
    ++c;
    while (c > 0) { const int r = (c - 1) % 26; s.prepend(QChar('A' + r)); c = (c - 1) / 26; }
    return s;
}
bool estNombre(const QString &t, double *v)
{
    static const QRegularExpression re("^-?\\d{1,15}([.,]\\d+)?$");
    if (!re.match(t.trimmed()).hasMatch()) return false;
    QString s = t.trimmed();
    s.replace(',', '.');
    bool ok = false;
    *v = s.toDouble(&ok);
    return ok;
}

// styles : une police par (couleur, gras, taille, italique), un fond par genre
struct Styles {
    QStringList polices, xfs;
    QHash<QString, int> indexPolice, indexXf;
    int police(const QColor &c, bool gras, int taille, bool italique)
    {
        const QString cle = QString("%1|%2|%3|%4").arg(c.name()).arg(gras).arg(taille).arg(italique);
        if (!indexPolice.contains(cle)) {
            indexPolice.insert(cle, polices.size());
            polices << QString("<font>%1%2<sz val=\"%3\"/><color rgb=\"%4\"/><name val=\"Calibri\"/></font>")
                           .arg(gras ? "<b/>" : "", italique ? "<i/>" : "").arg(taille).arg(argb(c));
        }
        return indexPolice.value(cle);
    }
    // fond : 0 aucun, 2 pétrole, 3 crème, 4 lin ; bordure : 0 aucune, 1 fine
    int xf(int police, int fond, int bordure, bool retour, bool centre)
    {
        const QString cle = QString("%1|%2|%3|%4|%5").arg(police).arg(fond).arg(bordure).arg(retour).arg(centre);
        if (!indexXf.contains(cle)) {
            indexXf.insert(cle, xfs.size());
            xfs << QString("<xf numFmtId=\"0\" fontId=\"%1\" fillId=\"%2\" borderId=\"%3\" xfId=\"0\" applyFont=\"1\" "
                           "applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"center\"%4%5/></xf>")
                       .arg(police).arg(fond).arg(bordure)
                       .arg(retour ? " wrapText=\"1\"" : "", centre ? " horizontal=\"center\"" : "");
        }
        return indexXf.value(cle);
    }
};

int styleCellule(Styles &s, Genre g, const Cellule &c, int numeroLigne)
{
    switch (g) {
    case Titre: return s.xf(s.police(TEAL, true, 18, false), 0, 0, false, false);
    case SousTitre: return s.xf(s.police(GRIS, false, 11, true), 0, 0, false, false);
    case Section: return s.xf(s.police(TEAL, true, 13, false), 0, 0, false, false);
    case Entete: return s.xf(s.police(Qt::white, true, 11, false), 2, 1, true, false);
    case Texte: return s.xf(s.police(c.couleur.isValid() ? c.couleur : GRIS, c.gras, 11, false), 0, 0, true, false);
    case Vide: return 0;
    case Ligne:
    default:
        return s.xf(s.police(c.couleur.isValid() ? c.couleur : TEXTE, c.gras, 11, false), numeroLigne % 2 ? 3 : 0, 1,
                    true, false);
    }
}

QByteArray feuilleXml(const Feuille &f, Styles &s)
{
    const int nc = qMax(1, f.colonnes());
    QString x = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
                "<sheetViews><sheetView workbookViewId=\"0\" showGridLines=\"0\"/></sheetViews>"
                "<sheetFormatPr defaultRowHeight=\"18\"/><cols>";
    for (int c = 0; c < nc; ++c)
        x += QString("<col min=\"%1\" max=\"%1\" width=\"%2\" customWidth=\"1\"/>").arg(c + 1).arg(qMax(6.0, f.largeurs.value(c, 16)));
    x += "</cols><sheetData>";
    QStringList fusions;
    int numeroLigne = 0;
    for (int r = 0; r < f.rangs.size(); ++r) {
        const Rang &rang = f.rangs[r];
        const int ligne = r + 1;
        int lignesTexte = 1;
        for (const Cellule &c : rang.cellules) lignesTexte = qMax(lignesTexte, int(c.texte.count('\n')) + 1);
        const double h = rang.genre == Titre ? 30 : rang.genre == Section ? 24 : rang.genre == Entete ? 22 : 18 * lignesTexte + 4;
        x += QString("<row r=\"%1\" ht=\"%2\" customHeight=\"1\">").arg(ligne).arg(h);
        if (rang.genre == Ligne) ++numeroLigne;
        const bool fusion = rang.genre == Titre || rang.genre == SousTitre || rang.genre == Section || rang.genre == Texte;
        const int n = fusion ? nc : rang.cellules.size();
        for (int c = 0; c < n; ++c) {
            const Cellule cel = rang.cellules.value(c);
            const int st = styleCellule(s, rang.genre, cel, numeroLigne);
            const QString ref = colonne(c) + QString::number(ligne);
            double v = 0;
            if (cel.texte.isEmpty())
                x += QString("<c r=\"%1\" s=\"%2\"/>").arg(ref).arg(st);
            else if (rang.genre == Ligne && estNombre(cel.texte, &v))
                x += QString("<c r=\"%1\" s=\"%2\"><v>%3</v></c>").arg(ref).arg(st).arg(QString::number(v, 'g', 15));
            else
                x += QString("<c r=\"%1\" s=\"%2\" t=\"inlineStr\"><is><t xml:space=\"preserve\">%3</t></is></c>")
                         .arg(ref).arg(st).arg(xml(cel.texte));
        }
        x += "</row>";
        if (fusion && nc > 1)
            fusions << QString("A%1:%2%3").arg(ligne).arg(colonne(nc - 1)).arg(ligne);
    }
    x += "</sheetData>";
    if (!fusions.isEmpty()) {
        x += QString("<mergeCells count=\"%1\">").arg(fusions.size());
        for (const QString &m : fusions) x += "<mergeCell ref=\"" + m + "\"/>";
        x += "</mergeCells>";
    }
    x += "<pageMargins left=\"0.5\" right=\"0.5\" top=\"0.6\" bottom=\"0.6\" header=\"0.3\" footer=\"0.3\"/>"
         "<pageSetup paperSize=\"9\" orientation=\"landscape\" fitToWidth=\"1\" fitToHeight=\"0\"/></worksheet>";
    return x.toUtf8();
}
} // namespace

int Feuille::colonnes() const
{
    int n = largeurs.size();
    for (const Rang &r : rangs)
        if (r.genre == Ligne || r.genre == Entete) n = qMax(n, int(r.cellules.size()));
    return n;
}

bool ecrire(const QString &chemin, const QList<Feuille> &feuilles, QString *erreur)
{
    Styles s;
    s.police(TEXTE, false, 11, false);   // police 0
    s.xfs << "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>";
    QList<QByteArray> contenus;
    for (const Feuille &f : feuilles) contenus << feuilleXml(f, s);

    const QString styles = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        + QString("<fonts count=\"%1\">%2</fonts>").arg(s.polices.size()).arg(s.polices.join(""))
        + "<fills count=\"5\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
          "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"" + argb(TEAL) + "\"/><bgColor indexed=\"64\"/></patternFill></fill>"
          "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"" + argb(CREME) + "\"/><bgColor indexed=\"64\"/></patternFill></fill>"
          "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"" + argb(LIN) + "\"/><bgColor indexed=\"64\"/></patternFill></fill></fills>"
          "<borders count=\"2\"><border><left/><right/><top/><bottom/><diagonal/></border>"
          "<border><left style=\"thin\"><color rgb=\"" + argb(TRAIT) + "\"/></left><right style=\"thin\"><color rgb=\"" + argb(TRAIT)
        + "\"/></right><top style=\"thin\"><color rgb=\"" + argb(TRAIT) + "\"/></top><bottom style=\"thin\"><color rgb=\""
        + argb(TRAIT) + "\"/></bottom><diagonal/></border></borders>"
          "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        + QString("<cellXfs count=\"%1\">%2</cellXfs>").arg(s.xfs.size()).arg(s.xfs.join(""))
        + "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles></styleSheet>";

    QString types = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                    "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                    "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                    "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
                    "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>";
    QString classeur = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                       "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                       "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><sheets>";
    QString liens = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
    QStringList noms;
    for (int i = 1; i <= feuilles.size(); ++i) {
        QString nom = feuilles[i - 1].nom;
        nom.remove(QRegularExpression("[\\[\\]\\*\\?/\\\\:]"));
        nom = nom.left(31).trimmed();
        if (nom.isEmpty() || noms.contains(nom)) nom = QString("Feuille %1").arg(i);
        noms << nom;
        types += QString("<Override PartName=\"/xl/worksheets/sheet%1.xml\" ContentType=\"application/"
                         "vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>").arg(i);
        classeur += QString("<sheet name=\"%1\" sheetId=\"%2\" r:id=\"rId%2\"/>").arg(xml(nom)).arg(i);
        liens += QString("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/"
                         "relationships/worksheet\" Target=\"worksheets/sheet%1.xml\"/>").arg(i);
    }
    types += "</Types>";
    classeur += "</sheets></workbook>";
    liens += QString("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/"
                     "relationships/styles\" Target=\"styles.xml\"/></Relationships>").arg(feuilles.size() + 1);

    QZipWriter zip(chemin);
    if (zip.status() != QZipWriter::NoError) {
        if (erreur) *erreur = Langue::tr("Impossible de créer le fichier (est-il ouvert dans Excel ?).");
        return false;
    }
    zip.setCompressionPolicy(QZipWriter::AutoCompress);
    zip.addFile("[Content_Types].xml", types.toUtf8());
    zip.addFile("_rels/.rels", QByteArray(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
        "officeDocument\" Target=\"xl/workbook.xml\"/></Relationships>"));
    zip.addFile("xl/workbook.xml", classeur.toUtf8());
    zip.addFile("xl/_rels/workbook.xml.rels", liens.toUtf8());
    zip.addFile("xl/styles.xml", styles.toUtf8());
    for (int i = 0; i < contenus.size(); ++i)
        zip.addFile(QString("xl/worksheets/sheet%1.xml").arg(i + 1), contenus[i]);
    zip.close();
    if (zip.status() != QZipWriter::NoError) {
        if (erreur) *erreur = Langue::tr("Erreur pendant l'écriture du fichier.");
        return false;
    }
    return true;
}

QImage apercu(const QList<Feuille> &feuilles, int indexFeuille, int largeurPx, double dpr)
{
    const Feuille f = feuilles.value(indexFeuille);
    const int nc = qMax(1, f.colonnes());
    const qreal largeurNum = 40, hauteurLettres = 24, hauteurOnglets = 34;
    // colonnes : largeur Excel (caractères) mise à l'échelle de la place disponible
    double total = 0;
    for (int c = 0; c < nc; ++c) total += qMax(6.0, f.largeurs.value(c, 16));
    const qreal echelle = (largeurPx - largeurNum - 2) / total;
    QList<qreal> x{largeurNum};
    for (int c = 0; c < nc; ++c) x << x.last() + qMax(6.0, f.largeurs.value(c, 16)) * echelle;

    QFont police("DS Manrope");
    police.setPixelSize(12);
    QFont policeGras = police;
    policeGras.setBold(true);
    QList<qreal> h;
    for (const Rang &r : f.rangs) {
        qreal hr = 24;
        if (r.genre == Titre) hr = 40;
        else if (r.genre == Section) hr = 32;
        else if (r.genre == Entete) hr = 30;
        else if (r.genre == SousTitre) hr = 24;
        else if (r.genre == Texte) {
            hr = QFontMetricsF(police).boundingRect(QRectF(0, 0, x.last() - largeurNum - 12, 2000), Qt::TextWordWrap,
                                                    r.cellules.value(0).texte).height() + 10;
        } else if (r.genre == Ligne) {
            for (int c = 0; c < r.cellules.size() && c < nc; ++c) {
                const QFontMetricsF fm(r.cellules[c].gras ? policeGras : police);
                hr = qMax(hr, fm.boundingRect(QRectF(0, 0, x[c + 1] - x[c] - 12, 2000), Qt::TextWordWrap,
                                              r.cellules[c].texte).height() + 10);
            }
        }
        h << hr;
    }
    qreal hauteurDonnees = 0;
    for (qreal v : h) hauteurDonnees += v;
    const int lignesVides = 6;
    const qreal hauteur = hauteurLettres + hauteurDonnees + lignesVides * 24 + hauteurOnglets;

    QImage img(QSize(largeurPx, int(hauteur)) * dpr, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    // lettres des colonnes et numéros des lignes (comme dans Excel)
    p.fillRect(QRectF(0, 0, largeurPx, hauteurLettres), LIN);
    p.fillRect(QRectF(0, 0, largeurNum, hauteur - hauteurOnglets), LIN);
    p.setFont(police);
    p.setPen(GRIS);
    for (int c = 0; c < nc; ++c) {
        p.drawText(QRectF(x[c], 0, x[c + 1] - x[c], hauteurLettres), Qt::AlignCenter, colonne(c));
        p.setPen(TRAIT);
        p.drawLine(QPointF(x[c + 1], 0), QPointF(x[c + 1], hauteurLettres));
        p.setPen(GRIS);
    }
    qreal y = hauteurLettres;
    int numeroLigne = 0;
    for (int r = 0; r < f.rangs.size() + lignesVides; ++r) {
        const qreal hr = r < h.size() ? h[r] : 24;
        p.setPen(GRIS);
        p.setFont(police);
        p.drawText(QRectF(0, y, largeurNum, hr), Qt::AlignCenter, QString::number(r + 1));
        p.setPen(QColor("#EFE8DC"));
        p.drawLine(QPointF(largeurNum, y + hr), QPointF(x.last(), y + hr));
        for (int c = 1; c <= nc; ++c) p.drawLine(QPointF(x[c], y), QPointF(x[c], y + hr));
        if (r < f.rangs.size()) {
            const Rang &rang = f.rangs[r];
            const QRectF ligne(largeurNum, y, x.last() - largeurNum, hr);
            switch (rang.genre) {
            case Titre:
            case SousTitre:
            case Section:
            case Texte: {
                QFont fo = police;
                fo.setPixelSize(rang.genre == Titre ? 20 : rang.genre == Section ? 15 : 12);
                fo.setBold(rang.genre == Titre || rang.genre == Section);
                fo.setItalic(rang.genre == SousTitre);
                p.fillRect(ligne.adjusted(1, 1, 0, 0), Qt::white);
                p.setFont(fo);
                p.setPen(rang.genre == SousTitre || rang.genre == Texte ? GRIS : TEAL);
                Langue::drawText(p, ligne.adjusted(6, 0, -6, 0), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                                 rang.cellules.value(0).texte);
                break;
            }
            case Entete:
                for (int c = 0; c < nc; ++c) {
                    const QRectF cel(x[c], y, x[c + 1] - x[c], hr);
                    p.fillRect(cel, TEAL);
                    p.setPen(QColor(255, 255, 255, 90));
                    p.drawLine(cel.topRight(), cel.bottomRight());
                    p.setFont(policeGras);
                    p.setPen(Qt::white);
                    Langue::drawText(p, cel.adjusted(6, 0, -6, 0), Qt::AlignLeft | Qt::AlignVCenter,
                                     QFontMetricsF(policeGras).elidedText(rang.cellules.value(c).texte, Qt::ElideRight, cel.width() - 12));
                }
                break;
            case Ligne:
                ++numeroLigne;
                for (int c = 0; c < nc; ++c) {
                    const QRectF cel(x[c], y, x[c + 1] - x[c], hr);
                    p.fillRect(cel.adjusted(0.5, 0.5, 0, 0), numeroLigne % 2 ? CREME : QColor(Qt::white));
                    p.setPen(TRAIT);
                    p.drawRect(cel);
                    const Cellule cl = rang.cellules.value(c);
                    double v;
                    p.setFont(cl.gras ? policeGras : police);
                    p.setPen(cl.couleur.isValid() ? cl.couleur : TEXTE);
                    Langue::drawText(p, cel.adjusted(6, 5, -6, -5),
                                     (estNombre(cl.texte, &v) ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignTop | Qt::TextWordWrap,
                                     cl.texte);
                }
                break;
            case Vide:
                break;
            }
        }
        y += hr;
    }
    // cadre sélectionné en A1 (comme à l'ouverture d'Excel)
    p.setPen(QPen(QColor("#1F7A4C"), 2));
    p.setBrush(Qt::NoBrush);
    p.drawRect(QRectF(x[0], hauteurLettres, x[1] - x[0], h.value(0, 24)));

    // onglets
    const qreal yo = hauteur - hauteurOnglets;
    p.fillRect(QRectF(0, yo, largeurPx, hauteurOnglets), LIN);
    p.setPen(TRAIT);
    p.drawLine(QPointF(0, yo), QPointF(largeurPx, yo));
    qreal xo = 16;
    for (int i = 0; i < feuilles.size(); ++i) {
        const QString nom = feuilles[i].nom.left(31);
        const qreal l = QFontMetricsF(policeGras).horizontalAdvance(nom) + 28;
        const QRectF onglet(xo, yo, l, hauteurOnglets - 6);
        if (i == indexFeuille) {
            QPainterPath chemin;
            chemin.addRoundedRect(onglet, 6, 6);
            p.fillPath(chemin, Qt::white);
            p.fillRect(QRectF(onglet.left() + 8, onglet.bottom() - 3, onglet.width() - 16, 3), TEAL);
        }
        p.setFont(i == indexFeuille ? policeGras : police);
        p.setPen(i == indexFeuille ? TEAL : GRIS);
        p.drawText(onglet, Qt::AlignCenter, nom);
        xo += l + 6;
    }
    p.end();
    return img;
}

} // namespace ExcelMaison


// =============================================================================
//  design/fenetres.cpp
// =============================================================================
namespace fichier_design_fenetres_cpp {}
using namespace fichier_design_fenetres_cpp;
// =============================================================================
//  MODULE DESIGN - fenêtres de message communes (voir fenetres.h)
// =============================================================================
// (#include "fenetres.h" : dans ce fichier)

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QScreen>
#include <QToolButton>
#include <QVBoxLayout>
#include <QTextDocument>   // Qt::mightBeRichText

namespace fichier_design_fenetres_cpp {

// Couleurs de l'application (sarcelle / turquoise)
const char *DEGRADE = "#13878A";

// Feuille de style de la petite fenêtre : tailles volontairement compactes
//   titre 15 px, texte 13 px, boutons 32 px de haut (comme le reste de l'application)
QString styleBoite()
{
    return QString(R"(
QDialog { background:transparent; }
QFrame#boiteFenetre { background:#FFFDF8; border:1px solid #EAE2D5; border-radius:16px; }
QFrame#enteteFenetre { border:none; border-bottom:1px dashed #DCD2C1; border-top-left-radius:15px;
    border-top-right-radius:15px; background:#FFFDF8; }
QLabel#titreFenetre { color:#13878A; font-family:'DS Playfair'; font-size:19px; font-weight:bold; background:transparent; }
QLabel#texteFenetre { color:#16363A; font-family:'DS Manrope'; font-size:13px; background:transparent; }
QLabel#detailFenetre { color:#4B6461; font-family:'DS Manrope'; font-size:12px; background:transparent; }
QLabel#iconeFenetre { font-family:'DS Manrope'; font-size:16px; font-weight:bold; border-radius:18px; }
QFrame#basFenetre { background:#FAF6EF; border:none; border-top:1px solid #EAE2D5;
    border-bottom-left-radius:15px; border-bottom-right-radius:15px; }
QToolButton#croixFenetre { color:#4B6461; background:transparent; border:none; border-radius:14px; font-size:13px; }
QToolButton#croixFenetre:hover { background:#F3EDE3; color:#13878A; }
)") + Fenetre::styleBoutons();
}

// Le bandeau en dégradé sert de poignée : on déplace la fenêtre en le tirant
class Poignee : public QObject
{
public:
    explicit Poignee(QWidget *fenetre) : QObject(fenetre), m_fenetre(fenetre) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::MouseButtonPress) {
            auto *m = static_cast<QMouseEvent *>(e);
            if (m->button() == Qt::LeftButton) {
                m_ecart = m->globalPosition().toPoint() - m_fenetre->frameGeometry().topLeft();
                m_tire = true;
                return true;
            }
        } else if (e->type() == QEvent::MouseMove && m_tire) {
            m_fenetre->move(static_cast<QMouseEvent *>(e)->globalPosition().toPoint() - m_ecart);
            return true;
        } else if (e->type() == QEvent::MouseButtonRelease) {
            m_tire = false;
        }
        return QObject::eventFilter(o, e);
    }
private:
    QWidget *m_fenetre;
    QPoint m_ecart;
    bool m_tire = false;
};

struct Apparence { QString couleur, symbole; };

Apparence apparence(Fenetre::Type type)
{
    switch (type) {
    case Fenetre::Succes:   return {"#1DA19F", "✓"};
    case Fenetre::Alerte:   return {"#E2712B", "!"};
    case Fenetre::Erreur:   return {"#B4432F", "✕"};
    case Fenetre::Question: return {"#13878A", "?"};
    case Fenetre::Info:
    default:                return {"#13878A", "i"};
    }
}

// Libellés français des boutons standard de QMessageBox
QString libelle(QMessageBox::StandardButton b)
{
    switch (b) {
    case QMessageBox::Ok:       return "OK";
    case QMessageBox::Yes:      return "Oui";
    case QMessageBox::YesToAll: return "Oui pour tout";
    case QMessageBox::No:       return "Non";
    case QMessageBox::NoToAll:  return "Non pour tout";
    case QMessageBox::Cancel:   return "Annuler";
    case QMessageBox::Save:     return "Enregistrer";
    case QMessageBox::SaveAll:  return "Tout enregistrer";
    case QMessageBox::Discard:  return "Ne pas enregistrer";
    case QMessageBox::Close:    return "Fermer";
    case QMessageBox::Apply:    return "Appliquer";
    case QMessageBox::Reset:    return "Réinitialiser";
    case QMessageBox::Retry:    return "Réessayer";
    case QMessageBox::Ignore:   return "Ignorer";
    case QMessageBox::Abort:    return "Abandonner";
    case QMessageBox::Open:     return "Ouvrir";
    case QMessageBox::Help:     return "Aide";
    default:                    return "OK";
    }
}

// Fenêtre de base. Renvoie l'index du bouton cliqué, ou -1 (croix / Échap).
int afficher(QWidget *parent, const QString &titre, const QString &texte, const QString &detail,
             const QStringList &boutons, int principal, bool danger, Fenetre::Type type)
{
    if (!parent) parent = QApplication::activeWindow();
    QDialog f(parent);
    f.setWindowTitle(titre);
    f.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    f.setAttribute(Qt::WA_TranslucentBackground);
    f.setStyleSheet(styleBoite());

    auto *cadre = new QVBoxLayout(&f);
    cadre->setContentsMargins(12, 12, 12, 16);                  // place de l'ombre
    auto *boite = new QFrame;
    boite->setObjectName("boiteFenetre");
    auto *ombre = new QGraphicsDropShadowEffect(boite);
    ombre->setBlurRadius(24);
    ombre->setOffset(0, 5);
    ombre->setColor(QColor(11, 79, 85, 70));
    boite->setGraphicsEffect(ombre);
    cadre->addWidget(boite);

    auto *col = new QVBoxLayout(boite);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(0);

    // ---- bandeau en dégradé : titre + croix ----
    auto *entete = new QFrame;
    entete->setObjectName("enteteFenetre");
    entete->setFixedHeight(54);
    entete->setCursor(Qt::SizeAllCursor);
    entete->installEventFilter(new Poignee(&f));
    auto *le = new QHBoxLayout(entete);
    le->setContentsMargins(20, 0, 10, 0);
    auto *t = new QLabel(titre);
    t->setObjectName("titreFenetre");
    le->addWidget(t);
    le->addStretch();
    auto *croix = new QToolButton;
    croix->setObjectName("croixFenetre");
    croix->setText("✕");
    croix->setToolTip("Fermer");
    croix->setCursor(Qt::PointingHandCursor);
    croix->setFixedSize(28, 28);
    QObject::connect(croix, &QToolButton::clicked, &f, &QDialog::reject);
    le->addWidget(croix);
    col->addWidget(entete);

    // ---- corps : pastille + texte ----
    const Apparence a = apparence(type);
    auto *corps = new QWidget;
    auto *lc = new QHBoxLayout(corps);
    lc->setContentsMargins(22, 18, 22, 16);
    lc->setSpacing(14);
    auto *icone = new QLabel(a.symbole);
    icone->setObjectName("iconeFenetre");
    icone->setFixedSize(36, 36);
    icone->setAlignment(Qt::AlignCenter);
    {
        const QColor c(danger ? QString("#B4432F") : a.couleur);
        icone->setStyleSheet(QString("background:rgba(%1,%2,%3,0.12);color:%4;border:1px solid rgba(%1,%2,%3,0.35);")
                                 .arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.name()));
    }
    lc->addWidget(icone, 0, Qt::AlignTop);
    auto *textes = new QVBoxLayout;
    textes->setSpacing(6);
    auto *txt = new QLabel(texte);
    txt->setObjectName("texteFenetre");
    txt->setWordWrap(true);
    txt->setTextFormat(Qt::AutoText);
    txt->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse);
    txt->setOpenExternalLinks(true);
    txt->setMinimumWidth(280);
    txt->setMaximumWidth(460);
    textes->addWidget(txt);
    if (!detail.isEmpty()) {
        auto *d = new QLabel(detail);
        d->setObjectName("detailFenetre");
        d->setWordWrap(true);
        d->setMaximumWidth(460);
        textes->addWidget(d);
    }
    lc->addLayout(textes, 1);
    col->addWidget(corps, 1);
    // largeur du texte : une phrase courte tient sur une ligne, un long texte passe à la ligne à 460 px
    txt->ensurePolished();
    int large = 0;
    const QString brut = Qt::mightBeRichText(texte) ? QString() : texte;
    for (const QString &ligne : brut.split('\n'))
        large = qMax(large, txt->fontMetrics().horizontalAdvance(ligne) + 8);
    txt->setMinimumWidth(qBound(280, large, 460));

    // ---- bas : boutons à droite ----
    auto *bas = new QFrame;
    bas->setObjectName("basFenetre");
    auto *lb = new QHBoxLayout(bas);
    lb->setContentsMargins(20, 12, 18, 14);
    lb->setSpacing(10);
    lb->addStretch();
    if (principal < 0 || principal >= boutons.size()) principal = boutons.size() - 1;
    int clique = -1;
    for (int i = 0; i < boutons.size(); ++i) {
        auto *b = new QPushButton(boutons[i]);
        b->setProperty("role", i == principal ? (danger ? "danger" : "principal") : "secondaire");
        b->setFixedHeight(Fenetre::HAUTEUR_BOUTON);
        b->setCursor(Qt::PointingHandCursor);
        b->setAutoDefault(false);
        if (i == principal) {
            b->setDefault(true);
            b->setFocus();
        }
        QObject::connect(b, &QPushButton::clicked, &f, [&f, &clique, i] { clique = i; f.accept(); });
        lb->addWidget(b);
    }
    col->addWidget(bas);

    f.adjustSize();
    // centrée sur la fenêtre principale (ou sur l'écran)
    QWidget *ref = parent ? parent->window() : nullptr;
    const QRect zone = ref ? ref->frameGeometry()
                           : (QApplication::primaryScreen() ? QApplication::primaryScreen()->availableGeometry() : QRect());
    if (zone.isValid()) f.move(zone.center() - QPoint(f.width() / 2, f.height() / 2));
    f.exec();
    return clique;
}

QMessageBox::StandardButton standard(QWidget *parent, const QString &titre, const QString &texte,
                                     QMessageBox::StandardButtons boutons, QMessageBox::StandardButton parDefaut,
                                     Fenetre::Type type)
{
    if (boutons == QMessageBox::NoButton) boutons = QMessageBox::Ok;
    // ordre d'affichage : boutons « de retrait » à gauche, bouton d'acceptation à droite
    static const QList<QMessageBox::StandardButton> ordre = {
        QMessageBox::Help,    QMessageBox::Reset,    QMessageBox::Discard, QMessageBox::Abort,
        QMessageBox::Ignore,  QMessageBox::Close,    QMessageBox::Cancel,  QMessageBox::NoToAll,
        QMessageBox::No,      QMessageBox::Retry,    QMessageBox::Apply,   QMessageBox::Open,
        QMessageBox::SaveAll, QMessageBox::Save,     QMessageBox::YesToAll, QMessageBox::Yes,
        QMessageBox::Ok};
    QList<QMessageBox::StandardButton> liste;
    QStringList noms;
    for (QMessageBox::StandardButton b : ordre)
        if (boutons.testFlag(b)) { liste << b; noms << libelle(b); }
    if (liste.isEmpty()) { liste << QMessageBox::Ok; noms << "OK"; }

    int principal = liste.indexOf(parDefaut);
    if (principal < 0) principal = liste.size() - 1;              // Oui / OK / Enregistrer
    const int i = afficher(parent, titre, texte, QString(), noms, principal, false, type);
    if (i >= 0) return liste[i];
    // croix / Échap : comme QMessageBox (Annuler, sinon Non, sinon le seul bouton)
    for (QMessageBox::StandardButton b : {QMessageBox::Cancel, QMessageBox::Close, QMessageBox::No, QMessageBox::Abort})
        if (liste.contains(b)) return b;
    return liste.size() == 1 ? liste.first() : QMessageBox::NoButton;
}

} // namespace

// #############################################################################
int Fenetre::choisir(QWidget *parent, const QString &titre, const QString &texte, const QStringList &boutons,
                     Type type, int principal, const QString &detail)
{
    return afficher(parent, titre, texte, detail, boutons, principal, false, type);
}

void Fenetre::message(QWidget *parent, const QString &titre, const QString &texte, Type type)
{
    afficher(parent, titre, texte, QString(), {"OK"}, 0, false, type);
}

bool Fenetre::confirmer(QWidget *parent, const QString &titre, const QString &texte, const QString &oui, bool danger,
                        const QString &non)
{
    return afficher(parent, titre, texte, QString(), {non, oui}, 1, danger, Question) == 1;
}

QMessageBox::StandardButton Fenetre::information(QWidget *parent, const QString &titre, const QString &texte,
                                                 QMessageBox::StandardButtons boutons,
                                                 QMessageBox::StandardButton parDefaut)
{
    return standard(parent, titre, texte, boutons, parDefaut, Info);
}

QMessageBox::StandardButton Fenetre::warning(QWidget *parent, const QString &titre, const QString &texte,
                                             QMessageBox::StandardButtons boutons, QMessageBox::StandardButton parDefaut)
{
    return standard(parent, titre, texte, boutons, parDefaut, Alerte);
}

QMessageBox::StandardButton Fenetre::critical(QWidget *parent, const QString &titre, const QString &texte,
                                              QMessageBox::StandardButtons boutons, QMessageBox::StandardButton parDefaut)
{
    return standard(parent, titre, texte, boutons, parDefaut, Erreur);
}

QMessageBox::StandardButton Fenetre::question(QWidget *parent, const QString &titre, const QString &texte,
                                              QMessageBox::StandardButtons boutons, QMessageBox::StandardButton parDefaut)
{
    return standard(parent, titre, texte, boutons, parDefaut, Question);
}

// #############################################################################
//  ONGLETS : le style de l'Atelier (« Demandes de production | Mesures des produits »)
// #############################################################################
QString Fenetre::onglet(bool actif)
{
    return actif ? QString("QPushButton{color:#FFFDF8;border:none;border-radius:10px;padding:0 20px;"
                           "font-family:'DS Manrope';font-size:12px;font-weight:700;background:%1;}")
                       .arg(DEGRADE)
                 : QString("QPushButton{color:#13878A;background:#FFFDF8;border:1px solid #EAE2D5;"
                           "border-radius:10px;padding:0 20px;font-family:'DS Manrope';font-size:12px;font-weight:700;}"
                           "QPushButton:hover{background:#F3EDE3;}");
}

QString Fenetre::styleOnglets()
{
    return QString("QTabWidget::pane{border:none;background:transparent;top:6px;}"
                   "QTabBar{qproperty-drawBase:0;background:transparent;}"
                   "QTabBar::tab{color:#13878A;background:#FFFDF8;border:1px solid #EAE2D5;"
                   "border-radius:10px;padding:8px 20px;margin-right:6px;"
                   "font-family:'DS Manrope';font-size:12px;font-weight:700;}"
                   "QTabBar::tab:selected{color:#FFFDF8;border:none;background:%1;}"
                   "QTabBar::tab:hover:!selected{background:#F3EDE3;}")
        .arg(DEGRADE);
}

// #############################################################################
//  BOUTONS DES FENÊTRES : un seul style et une seule taille pour toute l'application
// #############################################################################
QString Fenetre::styleBoutons()
{
    return QString(R"(
QPushButton[role="principal"] { color:#FFFDF8; border:none; border-radius:10px; padding:0 22px; min-width:110px;
    font-family:'DS Manrope'; font-size:13px; font-weight:700; background:#13878A; }
QPushButton[role="principal"]:hover { background:#1DA19F; }
QPushButton[role="principal"]:pressed { background:#0F6F74; }
QPushButton[role="principal"]:disabled { background:#DCD2C1; color:#FFFDF8; }
QPushButton[role="danger"] { color:#FFFDF8; border:none; border-radius:10px; padding:0 22px; min-width:110px;
    font-family:'DS Manrope'; font-size:13px; font-weight:700; background:#B4432F; }
QPushButton[role="danger"]:hover { background:#9C3826; }
QPushButton[role="secondaire"] { color:#13878A; background:#FFFDF8; border:1px solid #DCD2C1; border-radius:10px;
    padding:0 20px; min-width:110px; font-family:'DS Manrope'; font-size:13px; font-weight:700; }
QPushButton[role="secondaire"]:hover { background:#F3EDE3; border-color:#13878A; }
QPushButton[role="secondaire"]:disabled { color:#8C918A; }
)");
}

QString Fenetre::styleBouton(const QString &role)
{
    // même règle que styleBoutons(), sans le sélecteur de propriété (pour un bouton seul)
    QString s = styleBoutons();
    s.replace(QString("QPushButton[role=\"%1\"]").arg(role), "QPushButton");
    QString res;
    for (const QString &bloc : s.split('}', Qt::SkipEmptyParts))
        if (bloc.trimmed().startsWith("QPushButton") && !bloc.contains("[role=")) res += bloc.trimmed() + " }\n";
    return res;
}


// =============================================================================
//  design/gabarit.cpp
// =============================================================================
// Gabarit commun des modules : voir gabarit.h
// (#include "gabarit.h" : dans ce fichier)

#include <QAbstractItemModel>
#include <QBoxLayout>
#include <QComboBox>
#include <QDateEdit>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QIcon>
#include <QLayout>
#include <QPushButton>
#include <QStyle>
#include <QWidget>
#include <QToolButton>
#include <QString>

namespace Gabarit {

namespace {
// Même feuille de style que les 4 listes de la page Produits
const char *STYLE_PILULE =
    "QComboBox{background:#FFFDF8;"
    "border:1px solid #EAE2D5;border-radius:18px;padding:0 34px 0 16px;color:#13878A;"
    "font-family:'DS Manrope';font-size:12px;font-weight:bold;}"
    "QComboBox:hover{border-color:#13878A;background:#FFFDF8;}"
    "QComboBox[actif=\"true\"]{background:#F3EDE3;border:1px solid #13878A;color:#13878A;}"
    "QComboBox::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:24px;height:24px;"
    "margin-right:6px;border:none;border-radius:12px;background:#F3EDE3;}"
    "QComboBox::down-arrow{image:url(:/icons/chevron_bas.png);width:10px;height:10px;}"
    "QComboBox QAbstractItemView{background:white;color:#16363A;border:1px solid #EAE2D5;border-radius:12px;"
    "padding:6px;outline:0;selection-background-color:#F3EDE3;selection-color:#13878A;font-size:12px;}"
    "QComboBox QAbstractItemView::item{min-height:30px;padding:0 10px;border-radius:8px;}";

QLayout *layoutDe(QWidget *w)
{
    // le layout qui contient directement w
    QWidget *p = w ? w->parentWidget() : nullptr;
    if (!p || !p->layout()) return nullptr;
    QList<QLayout *> aVoir{p->layout()};
    while (!aVoir.isEmpty()) {
        QLayout *l = aVoir.takeFirst();
        if (l->indexOf(w) >= 0) return l;
        for (int i = 0; i < l->count(); ++i)
            if (QLayout *sous = l->itemAt(i)->layout()) aVoir << sous;
    }
    return nullptr;
}
}

namespace {
// largeur de la pastille selon le plus long choix (recalculée quand la liste se remplit plus tard)
void ajusterLargeur(QComboBox *c)
{
    QFont f("DS Manrope");
    f.setBold(true);
    f.setPixelSize(12);
    const QFontMetrics fm(f);
    int large = 0;
    for (int i = 0; i < c->count(); ++i) {
        int l = fm.horizontalAdvance(c->itemText(i));
        if (!c->itemIcon(i).isNull()) l += c->iconSize().width() + 6;
        large = qMax(large, l);
    }
    c->setFixedSize(qBound(130, large + 96, 280), HAUTEUR_FILTRE);
}
}

void stylePilule(QComboBox *c)
{
    if (!c) return;
    c->setStyleSheet(STYLE_PILULE);
    c->setCursor(Qt::PointingHandCursor);
    ajusterLargeur(c);
    if (c->property("gabaritPilule").toBool()) return;   // déjà branchée
    c->setProperty("gabaritPilule", true);
    QAbstractItemModel *m = c->model();
    QObject::connect(m, &QAbstractItemModel::rowsInserted, c, [c] { ajusterLargeur(c); });
    QObject::connect(m, &QAbstractItemModel::rowsRemoved, c, [c] { ajusterLargeur(c); });
    QObject::connect(m, &QAbstractItemModel::modelReset, c, [c] { ajusterLargeur(c); });
    QObject::connect(m, &QAbstractItemModel::dataChanged, c, [c] { ajusterLargeur(c); });
    // une pastille qui filtre (autre chose que le 1er choix) se voit tout de suite
    QObject::connect(c, &QComboBox::currentIndexChanged, c, [c](int i) {
        const bool tri = c->itemText(0).startsWith("Tri") || c->itemText(0).startsWith("Nom");
        c->setProperty("actif", i > 0 && !tri);
        c->style()->unpolish(c);
        c->style()->polish(c);
    });
}

void stylePiluleDate(QDateEdit *d)
{
    if (!d) return;
    d->setStyleSheet(
        "QDateEdit{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:18px;padding:0 34px 0 16px;color:#13878A;"
        "font-family:'DS Manrope';font-size:12px;font-weight:bold;}"
        "QDateEdit:hover{border-color:#13878A;}"
        "QDateEdit::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:24px;height:24px;"
        "margin-right:6px;border:none;border-radius:12px;background:#F3EDE3;}"
        "QDateEdit::down-arrow{image:url(:/icons/chevron_bas.png);width:10px;height:10px;}");
    d->setCursor(Qt::PointingHandCursor);
    d->setFixedSize(190, HAUTEUR_FILTRE);
    d->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
}

void stylePiluleBouton(QPushButton *b)
{
    if (!b) return;
    b->setStyleSheet("QPushButton{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:18px;padding:0 16px;"
                     "color:#13878A;font-family:'DS Manrope';font-size:12px;font-weight:bold;}"
                     "QPushButton:hover{border-color:#13878A;}");
    b->setCursor(Qt::PointingHandCursor);
    b->setFixedHeight(HAUTEUR_FILTRE);
}

void styleBoutonHaut(QPushButton *b, bool principal)
{
    if (!b) return;
    b->setIcon(QIcon());   // comme Produits : du texte seulement
    QString t = b->text().trimmed();
    if (principal && !t.startsWith('+')) t = "+  " + t;
    b->setText(t);
    b->setCursor(Qt::PointingHandCursor);
    b->setStyleSheet(principal
        ? "QPushButton{background:#13878A;color:#FFFDF8;border:none;border-radius:8px;font-family:'DS Manrope';"
          "font-size:14px;font-weight:bold;padding:0 22px;}QPushButton:hover{background:#0F6F74;}"
          "QPushButton:disabled{background:#5AA29B;}"
        : "QPushButton{background:#FFFDF8;color:#13878A;border:1px solid #DCD2C1;border-radius:8px;font-family:'DS Manrope';"
          "font-size:14px;font-weight:bold;padding:0 22px;}QPushButton:hover, QPushButton:checked{background:#F3EDE3;border-color:#DCD2C1;}"
          "QPushButton:pressed{background:#EAE2D5;}QPushButton:disabled{color:#5AA29B;}");
    QFont f = b->font();
    f.setBold(true);
    f.setPixelSize(14);
    const int l = QFontMetrics(f).horizontalAdvance(b->text()) + 48;
    b->setMinimumWidth(qMax(principal ? 200 : 140, l));
    b->setMaximumWidth(QWIDGETSIZE_MAX);
    b->setFixedHeight(HAUTEUR_BOUTON);
}

QWidget *barreActions(QWidget *parent, const QList<QPushButton *> &secondaires, QPushButton *principal)
{
    auto *barre = new QWidget(parent);
    barre->setObjectName("barreActionsModule");
    barre->setAttribute(Qt::WA_TranslucentBackground);
    auto *h = new QHBoxLayout(barre);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(12);
    for (QPushButton *b : secondaires) {
        if (!b) continue;
        styleBoutonHaut(b, false);
        b->setParent(barre);
        h->addWidget(b);
        b->show();
    }
    if (principal) {
        styleBoutonHaut(principal, true);
        principal->setParent(barre);
        h->addWidget(principal);
        principal->show();
    }
    barre->adjustSize();
    barre->show();
    barre->raise();
    return barre;
}

void placerBarre(QWidget *barre, int droite, int y)
{
    if (!barre) return;
    barre->adjustSize();
    const QSize s = barre->sizeHint();
    barre->setGeometry(droite - s.width(), y, s.width(), HAUTEUR_BOUTON);
    barre->raise();
}

void rangerFiltres(const QList<QWidget *> &filtres, int x, int y)
{
    for (QWidget *w : filtres) {
        if (!w || !w->isVisibleTo(w->parentWidget())) continue;
        w->setGeometry(x, y, w->width(), HAUTEUR_FILTRE);
        x += w->width() + 10;
    }
}

void finirRangee(QWidget *dernier)
{
    if (auto *l = qobject_cast<QBoxLayout *>(layoutDe(dernier)))
        l->addStretch(1);
}


QWidget *celluleActions(QHBoxLayout **layout)
{
    auto *w = new QWidget;
    w->setAttribute(Qt::WA_TranslucentBackground);
    w->setStyleSheet("QWidget{background:transparent;}");
    auto *lay = new QHBoxLayout(w);
    lay->setContentsMargins(6, 0, 6, 0);
    lay->setSpacing(4);
    lay->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    if (layout) *layout = lay;
    return w;
}

QToolButton *boutonAction(const QString &icone, const QString &aide)
{
    auto *b = new QToolButton;
    b->setProperty("class", "rowAct");
    b->setIcon(QIcon(icone));
    b->setIconSize(QSize(ICONE_ACTION, ICONE_ACTION));
    b->setFixedSize(TAILLE_ACTION, TAILLE_ACTION);
    b->setCursor(Qt::PointingHandCursor);
    b->setToolTip(aide);
    b->setStyleSheet("QToolButton{background:transparent;border:1px solid transparent;border-radius:8px;}"
                     "QToolButton:hover{background:#F3EDE3;border:1px solid #DCD2C1;}"
                     "QToolButton:pressed{background:#EAE2D5;}"
                     "QToolButton:disabled{background:transparent;border:1px solid transparent;}");
    return b;
}

}


// =============================================================================
//  design/pdfmaison.cpp
// =============================================================================
// PDF « maison » : voir pdfmaison.h
// (#include "pdfmaison.h" : dans ce fichier)

#include <QDate>
#include <QStringList>

namespace PdfMaison {

QString entete(const QString &titre, const QString &infos, const QString &sousTitre)
{
    const QString st = sousTitre.isEmpty() ? QString("Dar el san3aa  ·  Atelier de confection") : sousTitre;
    return QString(
        "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"14\" bgcolor=\"#13878A\"><tr>"
        "<td width=\"130\" valign=\"middle\"><img src=\":/icons/logo_blanc.png\" width=\"112\"></td>"
        "<td valign=\"middle\">"
        "<font color=\"#FFFFFF\" size=\"6\"><b>%1</b></font><br>"
        "<font color=\"#FFFFFF\" size=\"3\">%2</font><br>"
        "<font color=\"#D8ECE8\" size=\"2\">%3</font></td></tr></table>"
        "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr><td bgcolor=\"#E2712B\" style=\"font-size:4px;\">&nbsp;</td></tr></table>"
        "<p></p>")
        .arg(titre.toHtmlEscaped(), st.toHtmlEscaped(), infos.toHtmlEscaped());
}

QString debutTableau(const QStringList &colonnes)
{
    QString h = "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"6\"><tr bgcolor=\"#13878A\">";
    for (const QString &c : colonnes)
        h += "<th align=\"left\"><font color=\"#FFFFFF\">" + c.toHtmlEscaped() + "</font></th>";
    return h + "</tr>";
}

QString fondLigne(int ligne) { return ligne % 2 ? "#F7F4EE" : "#FFFFFF"; }

QString pied()
{
    return QString("<p></p><table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr><td bgcolor=\"#EAE2D5\" style=\"font-size:1px;\">&nbsp;</td></tr></table>"
                   "<p><font color=\"#4B6461\" size=\"2\">Dar el san3aa  ·  %2  ·  édité le %1</font></p>")
        .arg(QDate::currentDate().toString("dd/MM/yyyy"), QString::fromUtf8("الصنعة عليك، والباقي علينا"));
}

}


// =============================================================================
//  design/tableauimprimable.cpp
// =============================================================================
namespace fichier_design_tableauimprimable_cpp {}
using namespace fichier_design_tableauimprimable_cpp;
// (#include "tableauimprimable.h" : dans ce fichier)
// (#include "langue.h" : dans ce fichier)

#include <QComboBox>
#include <QDate>
#include <QEvent>
#include <QFontMetricsF>
#include <QFrame>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPointer>

using namespace ProduitInterface;

namespace fichier_design_tableauimprimable_cpp {

const qreal MARGE_tableauimprimable = 56;           // marges gauche / droite
const qreal HAUT_tableauimprimable = 268;           // début du contenu (sous le bandeau)
const qreal BAS_tableauimprimable = DocumentImprimable::HAUTEUR - 104;   // fin du contenu (au-dessus du pied)
const qreal H_ENTETE_TAB = 52;    // ligne de titres du tableau
const qreal PAD_tableauimprimable = 12;             // marge intérieure d'une cellule
const qreal H_RESUME = 70;
const int TAILLE_TEXTE = 18;

QFont policeCellule(bool gras = false) { return dessin::police(TAILLE_TEXTE, gras); }

} // namespace

TableauImprimable::TableauImprimable(const QString &titre, const QString &sousTitre, const QString &infos,
                                     const QList<Colonne> &colonnes, const QList<Ligne> &lignes,
                                     const QString &resume)
    : m_titre(titre), m_sousTitre(sousTitre), m_infos(infos), m_resume(resume), m_colonnes(colonnes),
      m_lignes(lignes)
{
    double total = 0;
    for (const Colonne &c : m_colonnes)
        total += c.part;
    for (Colonne &c : m_colonnes)
        c.part = total > 0 ? c.part / total : 1.0 / m_colonnes.size();

    // Découpage en pages : autant de lignes que la hauteur le permet
    int debut = 0;
    while (debut < m_lignes.size()) {
        qreal y = HAUT_tableauimprimable + H_ENTETE_TAB;
        int n = 0;
        while (debut + n < m_lignes.size()) {
            const qreal h = hauteurLigne(m_lignes[debut + n]);
            if (n > 0 && y + h > BAS_tableauimprimable)
                break;
            y += h;
            ++n;
        }
        m_pages.append({debut, n});
        debut += n;
    }
    if (m_pages.isEmpty())
        m_pages.append({0, 0});
    // Le résumé va sous le tableau ; s'il ne tient pas sur la dernière page, une page de plus
    if (!m_resume.isEmpty()) {
        const auto &der = m_pages.last();
        qreal y = HAUT_tableauimprimable + H_ENTETE_TAB;
        for (int i = der.first; i < der.first + der.second; ++i)
            y += hauteurLigne(m_lignes[i]);
        if (y + 20 + H_RESUME > BAS_tableauimprimable)
            m_pages.append({int(m_lignes.size()), 0});
    }
}

double TableauImprimable::hauteurLigne(const Ligne &l) const
{
    const qreal largeurUtile = DocumentImprimable::LARGEUR - 2 * MARGE_tableauimprimable;
    qreal h = 0;
    for (int c = 0; c < m_colonnes.size() && c < l.size(); ++c) {
        const QFontMetricsF fm(policeCellule(l[c].gras));
        const qreal w = largeurUtile * m_colonnes[c].part - 2 * PAD_tableauimprimable;
        const QRectF r = fm.boundingRect(QRectF(0, 0, qMax<qreal>(20, w), 10000), Qt::TextWordWrap, l[c].texte);
        h = qMax(h, r.height());
    }
    return qMax<qreal>(46, h + 2 * PAD_tableauimprimable + 2);
}

void TableauImprimable::dessinerPage(QPainter &p, int page) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);

    // En-tête : exactement celui du catalogue des produits
    QLinearGradient degrade(0, 0, LARGEUR, 0);
    degrade.setColorAt(0, TEAL);
    degrade.setColorAt(1, TEAL_CLAIR);
    p.fillRect(QRect(0, 0, LARGEUR, 220), degrade);
    p.fillRect(QRect(0, 220, LARGEUR, 8), ORANGE);
    QPixmap logo(":/icons/logo_blanc.png");
    if (!logo.isNull())
        p.drawPixmap(QRectF(56, 22, 226, 176), logo, QRectF(logo.rect()));
    p.setPen(Qt::white);
    p.setFont(police(54, true));
    Langue::drawText(p, QRectF(320, 40, LARGEUR - 380, 70), Qt::AlignLeft | Qt::AlignVCenter, m_titre);
    p.setFont(police(22));
    Langue::drawText(p, QRectF(320, 112, LARGEUR - 380, 34), Qt::AlignLeft | Qt::AlignVCenter, m_sousTitre);
    p.setFont(police(19));
    p.setPen(QColor(255, 255, 255, 215));
    Langue::drawText(p, QRectF(320, 150, LARGEUR - 380, 30), Qt::AlignLeft | Qt::AlignVCenter, m_infos);

    // Tableau
    const qreal largeurUtile = LARGEUR - 2 * MARGE_tableauimprimable;
    QList<qreal> x;
    qreal cx = MARGE_tableauimprimable;
    for (const Colonne &c : m_colonnes) {
        x << cx;
        cx += largeurUtile * c.part;
    }
    x << cx;

    qreal y = HAUT_tableauimprimable;
    QPainterPath titres;
    titres.addRoundedRect(QRectF(MARGE_tableauimprimable, y, largeurUtile, H_ENTETE_TAB), 10, 10);
    p.fillPath(titres, TEAL_CLAIR);
    p.setPen(Qt::white);
    p.setFont(police(17, true));
    for (int c = 0; c < m_colonnes.size(); ++c)
        Langue::drawText(p, QRectF(x[c] + PAD_tableauimprimable, y, x[c + 1] - x[c] - 2 * PAD_tableauimprimable, H_ENTETE_TAB),
                         (m_colonnes[c].centre ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignVCenter,
                         m_colonnes[c].titre);
    y += H_ENTETE_TAB;

    const auto morceau = m_pages.value(page);
    for (int i = morceau.first; i < morceau.first + morceau.second; ++i) {
        const Ligne &l = m_lignes[i];
        const qreal h = hauteurLigne(l);
        if (i % 2 == 1)
            p.fillRect(QRectF(MARGE_tableauimprimable, y, largeurUtile, h), FOND);
        p.setPen(QPen(BORD, 1.5));
        p.drawLine(QPointF(MARGE_tableauimprimable, y + h), QPointF(MARGE_tableauimprimable + largeurUtile, y + h));
        for (int c = 0; c < m_colonnes.size() && c < l.size(); ++c) {
            p.setFont(policeCellule(l[c].gras));
            p.setPen(l[c].couleur.isValid() ? l[c].couleur : TEXTE);
            Langue::drawText(p, QRectF(x[c] + PAD_tableauimprimable, y + PAD_tableauimprimable, x[c + 1] - x[c] - 2 * PAD_tableauimprimable, h - 2 * PAD_tableauimprimable),
                             (m_colonnes[c].centre ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignTop
                                 | Qt::TextWordWrap,
                             l[c].texte);
        }
        y += h;
    }
    if (m_lignes.isEmpty()) {
        p.setPen(GRIS);
        p.setFont(police(24));
        Langue::drawText(p, QRectF(MARGE_tableauimprimable, y + 30, largeurUtile, 80), Qt::AlignCenter, "Aucune ligne à imprimer.");
        y += 110;
    }

    // Résumé sous le tableau, sur la dernière page
    if (!m_resume.isEmpty() && page == nombrePages() - 1) {
        const QRectF zone(MARGE_tableauimprimable, y + 20, largeurUtile, H_RESUME);
        QPainterPath cadre;
        cadre.addRoundedRect(zone, 12, 12);
        p.fillPath(cadre, FOND);
        p.fillRect(QRectF(zone.left(), zone.top() + 12, 6, zone.height() - 24), ORANGE);
        p.setPen(TEAL);
        p.setFont(police(19, true));
        Langue::drawText(p, zone.adjusted(26, 0, -20, 0), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                         m_resume);
    }

    // Pied de page (comme le catalogue)
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(MARGE_tableauimprimable, HAUTEUR - 80), QPointF(LARGEUR - MARGE_tableauimprimable, HAUTEUR - 80));
    p.setFont(police(18));
    p.setPen(GRIS);
    Langue::drawText(p, QRectF(MARGE_tableauimprimable, HAUTEUR - 74, 700, 50), Qt::AlignLeft | Qt::AlignVCenter,
                     "Dar el san3aa — Connecter • Produire • Réussir");
    Langue::drawText(p, QRectF(LARGEUR - MARGE_tableauimprimable - 300, HAUTEUR - 74, 300, 50), Qt::AlignRight | Qt::AlignVCenter,
                     QString("Page %1 / %2").arg(page + 1).arg(nombrePages()));
    p.restore();
}

// ---------- Page « Imprimer » par-dessus la page du module ----------

namespace fichier_design_tableauimprimable_cpp {
// garde la page d'impression à la taille de la page du module
class SuiviTaille : public QObject
{
public:
    SuiviTaille(QWidget *hote, QWidget *page) : QObject(page), m_hote(hote), m_page(page) { hote->installEventFilter(this); }
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_hote && e->type() == QEvent::Resize && m_page)
            m_page->setGeometry(m_hote->rect());
        return false;
    }
private:
    QPointer<QWidget> m_hote, m_page;
};
} // namespace

void ouvrirImpressionListe(QWidget *hote, const QString &titre, const QString &sousTitre, const QString &pastille,
                           const QList<QWidget *> &options, const CreerDocument &creer, const QString &nomFichier)
{
    if (!hote || hote->findChild<QFrame *>("pageImpressionListe", Qt::FindDirectChildrenOnly))
        return;   // déjà ouverte
    auto *page = new QFrame(hote);
    page->setObjectName("pageImpressionListe");
    page->setStyleSheet(QString(STYLE_FORMULAIRE).replace("QFrame#pageForm", "QFrame#pageImpressionListe"));
    page->setGeometry(hote->rect());
    new SuiviTaille(hote, page);
    QPointer<QFrame> garde(page);
    auto rafraichir = pageImpression(page, titre, sousTitre, pastille, options, creer, nomFichier,
                                     [garde]() { if (garde) garde->deleteLater(); });
    for (QWidget *w : options) {
        QList<QComboBox *> listes = w->findChildren<QComboBox *>();
        if (auto *c = qobject_cast<QComboBox *>(w))
            listes << c;
        for (QComboBox *c : std::as_const(listes))
            QObject::connect(c, &QComboBox::currentIndexChanged, page, rafraichir);
    }
    page->show();
    page->raise();
}

// ---------- Version Excel : titre, infos, ligne de titres et lignes, comme le PDF ----------
QList<ExcelMaison::Cellule> TableauImprimable::versExcel(const Ligne &l)
{
    QList<ExcelMaison::Cellule> c;
    for (const Cellule &x : l) c << ExcelMaison::Cellule{x.texte, x.couleur, x.gras};
    return c;
}

QList<ExcelMaison::Feuille> TableauImprimable::feuillesExcel() const
{
    using namespace ExcelMaison;
    Feuille f;
    f.nom = m_titre;
    double total = 0;
    for (const Colonne &c : m_colonnes) total += c.part;
    const double largeurTotale = 14.0 * qMax(4, int(m_colonnes.size()));
    for (const Colonne &c : m_colonnes) f.largeurs << qMax(8.0, largeurTotale * c.part / qMax(1e-9, total));
    f.rangs << Rang{Titre, {{m_titre}}} << Rang{SousTitre, {{m_sousTitre}}} << Rang{SousTitre, {{m_infos}}} << Rang{Vide, {}};
    Rang entete{Entete, {}};
    for (const Colonne &c : m_colonnes) entete.cellules << ExcelMaison::Cellule{c.titre, QColor(), true};
    f.rangs << entete;
    for (const Ligne &l : m_lignes) f.rangs << Rang{ExcelMaison::Ligne, versExcel(l)};
    if (!m_resume.isEmpty()) f.rangs << Rang{Vide, {}} << Rang{Texte, {ExcelMaison::Cellule{m_resume, QColor("#0F6F74"), true}}};
    return {f};
}


// =============================================================================
//  langue/langue.cpp
// =============================================================================
// =============================================================================
//  Module Langue : français / arabe (voir langue.h)
// =============================================================================
// (#include "langue.h" : dans ce fichier)

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFile>
#include <QGroupBox>
#include <QHash>
#include <QHeaderView>
#include <QItemDelegate>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QSpinBox>
#include <QStyleOptionComboBox>
#include <QStylePainter>
#include <QStyledItemDelegate>
#include <QTabBar>
#include <QTextEdit>
#include <QTextStream>
#include <QToolTip>
#include <QAbstractButton>
#include <QWidget>

#include <functional>

#include <QtCharts/QAbstractAxis>
#include <QtCharts/QAbstractBarSeries>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QBarSet>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QPieSeries>
#include <QtCharts/QPieSlice>

namespace Langue {

// En arabe, l'application passe aussi de droite à gauche (listes, formulaires, tableaux, texte aligné à droite).
// Les pages dessinées à des positions fixes gardent leur place (barre latérale à gauche).
static const bool kDroiteAGauche = true;

// Marques invisibles autour d'un texte traduit : le texte arabe se lit de droite à gauche partout
// (même dans un texte français) et on sait qu'il est déjà traduit.
static const QChar kDebutArabe(0x202B);   // RLE
static const QChar kFinArabe(0x202C);     // PDF

namespace {

Code g_langue = Francais;
bool g_initialise = false;

// ---------------------------------------------------------------------------------------------
//  Dictionnaire
// ---------------------------------------------------------------------------------------------
QHash<QString, QString> g_dico;          // dictionnaire de la langue affichée (arabe ou anglais)
int g_motsMax = 1;                       // nombre de mots de la plus longue clé
QHash<QString, QString> g_dicoAr, g_dicoEn;   // clé normalisée (minuscules) -> arabe / anglais
int g_motsMaxAr = 1, g_motsMaxEn = 1;
QSet<QString> g_sortiesEn;               // textes anglais déjà produits (jamais retraduits)
QHash<QString, QString> g_cache;         // texte complet -> texte traduit

bool estArabe(QChar c)
{
    const ushort u = c.unicode();
    return (u >= 0x0600 && u <= 0x06FF) || (u >= 0x0750 && u <= 0x077F) || (u >= 0xFB50 && u <= 0xFDFF)
           || (u >= 0xFE70 && u <= 0xFEFF);
}

// Ponctuation enlevée au début et à la fin des clés et des traductions : elle reste celle du texte d'origine
bool ponctuationBord(QChar c)
{
    if (c.isLetterOrNumber() || c.isMark()) return false;
    return true;
}

QString normaliser(QString s)
{
    s.replace(QChar(0x2019), '\'').replace(QChar(0x2018), '\'').replace(QChar(0x02BC), '\'');
    s.replace(QChar(0x00A0), ' ').replace(QChar(0x202F), ' ').replace(QChar(0x2009), ' ');
    s = s.toLower().simplified();
    int d = 0, f = s.size();
    while (d < f && ponctuationBord(s.at(d))) ++d;
    while (f > d && ponctuationBord(s.at(f - 1))) --f;
    return s.mid(d, f - d);
}

QString nettoyerTraduction(QString s)
{
    s = s.trimmed();
    // même règle que les clés : la ponctuation de début et de fin reste celle du texte d'origine
    int d = 0, f = s.size();
    while (d < f && ponctuationBord(s.at(d))) ++d;
    while (f > d && ponctuationBord(s.at(f - 1))) --f;
    return s.mid(d, f - d);
}

const QHash<QString, QString> &motsOutils();

void chargerDictionnaire(const QString &fichier, QHash<QString, QString> &g_dico, int &g_motsMax)
{
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    QTextStream in(&f);
    in.setEncoding(QStringConverter::Utf8);
    while (!in.atEnd()) {
        const QString ligne = in.readLine();
        if (ligne.trimmed().isEmpty() || ligne.startsWith('#')) continue;
        const int tab = ligne.indexOf('\t');
        if (tab <= 0) continue;
        const QString cle = normaliser(ligne.left(tab));
        const QString ar = nettoyerTraduction(ligne.mid(tab + 1));
        if (cle.isEmpty() || ar.isEmpty() || motsOutils().contains(cle)) continue;   // « de », « la »... : voir motsOutils
        g_dico.insert(cle, ar);
        g_motsMax = qMax(g_motsMax, int(cle.count(' ')) + 1 + int(cle.count('-')) + int(cle.count('\'')));
    }
    g_motsMax = qMin(g_motsMax, 40);
}

// Le dictionnaire actif suit la langue
void choisirDictionnaire()
{
    if (g_langue == Anglais) { g_dico = g_dicoEn; g_motsMax = g_motsMaxEn; }
    else { g_dico = g_dicoAr; g_motsMax = g_motsMaxAr; }
}

// Petits mots seuls (entre deux parties traduites)
const QHash<QString, QString> &motsOutilsAnglais();
const QHash<QString, QString> &motsOutils()
{
    if (g_langue == Anglais) return motsOutilsAnglais();
    static const QHash<QString, QString> m = {
        {"le", ""}, {"la", ""}, {"les", ""}, {"l", ""}, {"un", ""}, {"une", ""}, {"de", ""}, {"du", ""},
        {"des", ""}, {"d", ""}, {"et", "و"}, {"ou", "أو"}, {"avec", "مع"}, {"sans", "بدون"}, {"dans", "في"},
        {"en", "في"}, {"sur", "على"}, {"pour", "لـ"}, {"par", "حسب"}, {"à", "إلى"}, {"au", "إلى"},
        {"aux", "إلى"}, {"ne", ""}, {"pas", "لا"}, {"plus", "أكثر"}, {"est", ""}, {"sont", ""},
        {"ce", ""}, {"cette", "هذه"}, {"ces", "هذه"}, {"son", ""}, {"sa", ""}, {"ses", ""}, {"votre", ""},
        {"vos", ""}, {"qui", "الذي"}, {"que", ""}, {"chez", "عند"}, {"entre", "بين"}, {"vers", "نحو"},
        {"depuis", "منذ"}, {"selon", "حسب"}, {"y", ""}, {"se", ""}, {"s", ""}, {"il", ""}, {"elle", ""},
        {"vous", ""}, {"on", ""}, {"tout", "كل"}, {"tous", "كل"}, {"toutes", "كل"}, {"toute", "كل"},
        {"jusqu", "حتى"}, {"jusqu'à", "حتى"}, {"qu", ""}};
    return m;
}

const QHash<QString, QString> &motsOutilsAnglais()
{
    static const QHash<QString, QString> m = {
        {"le", "the"}, {"la", "the"}, {"les", "the"}, {"l", "the"}, {"un", "a"}, {"une", "a"}, {"de", "of"},
        {"du", "of the"}, {"des", "of the"}, {"d", "of"}, {"et", "and"}, {"ou", "or"}, {"avec", "with"},
        {"sans", "without"}, {"dans", "in"}, {"en", "in"}, {"sur", "on"}, {"pour", "for"}, {"par", "by"},
        {"à", "to"}, {"au", "to the"}, {"aux", "to the"}, {"ne", ""}, {"pas", "not"}, {"plus", "more"},
        {"est", "is"}, {"sont", "are"}, {"ce", "this"}, {"cette", "this"}, {"ces", "these"}, {"son", "its"},
        {"sa", "its"}, {"ses", "its"}, {"votre", "your"}, {"vos", "your"}, {"qui", "who"}, {"que", "that"},
        {"chez", "at"}, {"entre", "between"}, {"vers", "to"}, {"depuis", "since"}, {"selon", "by"},
        {"y", ""}, {"se", ""}, {"s", ""}, {"il", "it"}, {"elle", "it"}, {"vous", "you"}, {"on", "we"},
        {"tout", "all"}, {"tous", "all"}, {"toutes", "all"}, {"toute", "all"}, {"jusqu", "until"},
        {"jusqu'à", "until"}, {"qu", ""}};
    return m;
}

struct Mot {
    int debut = 0, fin = 0;
    bool chiffre = false;     // CMD-006, 12, 2025...
    bool majuscule = false;   // nom propre probable
    bool arabe = false;
};

QList<Mot> decouper(const QString &s)
{
    QList<Mot> mots;
    const int n = s.size();
    int i = 0;
    while (i < n) {
        if (!(s.at(i).isLetterOrNumber() || s.at(i).isMark())) { ++i; continue; }
        Mot m;
        m.debut = i;
        while (i < n) {
            const QChar c = s.at(i);
            if (c.isLetterOrNumber() || c.isMark()) { ++i; continue; }
            // apostrophe ou trait d'union à l'intérieur d'un mot : l'atelier, e-mail, Voulez-vous
            if ((c == '\'' || c == QChar(0x2019) || c == '-') && i + 1 < n && i > m.debut
                && (s.at(i + 1).isLetterOrNumber()) && s.at(i - 1).isLetterOrNumber()) {
                ++i;
                continue;
            }
            break;
        }
        m.fin = i;
        for (int k = m.debut; k < m.fin; ++k) {
            if (s.at(k).isDigit()) m.chiffre = true;
            if (estArabe(s.at(k))) m.arabe = true;
        }
        m.majuscule = s.at(m.debut).isUpper();
        mots.append(m);
    }
    return mots;
}

// Un seul mot : élision (l'atelier, d'achat), pluriel (paquets), féminin (confirmée)
QString chercherMot(const QString &mot)
{
    const QString k = normaliser(mot);
    auto it = g_dico.constFind(k);
    if (it != g_dico.constEnd()) return *it;
    static const QRegularExpression elision("^(l|d|qu|n|s|j|c|m|t|jusqu)'(.+)$");
    const auto e = elision.match(k);
    if (e.hasMatch()) {
        const QString r = chercherMot(e.captured(2));
        if (!r.isNull()) return r;
    }
    if (k.size() > 3) {
        for (const QString &fin : {QStringLiteral("s"), QStringLiteral("x"), QStringLiteral("es"), QStringLiteral("e")}) {
            if (k.endsWith(fin)) {
                auto it2 = g_dico.constFind(k.left(k.size() - fin.size()));
                if (it2 != g_dico.constEnd()) return *it2;
            }
        }
    }
    return QString();
}

// Les nombres écrits avec des espaces (1 250.000) restent dans l'ordre de lecture gauche -> droite
QString isolerNombres(const QString &s)
{
    static const QRegularExpression nombre(QStringLiteral("(\\d{1,3}(?:[ \\x{00A0}\\x{202F}]\\d{3})+(?:[.,]\\d+)?)"));
    if (!nombre.match(s).hasMatch()) return s;
    QString r = s;
    r.replace(nombre, QString(QChar(0x202A)) + "\\1" + QChar(0x202C));
    return r;
}


// Anglais : même casse que le texte français (TITRE -> TITLE, Titre -> Title, texte -> text)
// et ponctuation anglaise (pas d'espace avant « ? ! : ; »)
QString casseAnglaise(const QString &source, QString t)
{
    bool lettreSource = false, toutMajSource = true, lettreT = false, toutMajT = true;
    for (QChar c : source) if (c.isLetter()) { lettreSource = true; if (c.isLower()) { toutMajSource = false; break; } }
    for (QChar c : t) if (c.isLetter()) { lettreT = true; if (c.isLower()) { toutMajT = false; break; } }
    const bool sigle = source.size() <= 4;   // TVA, HT, N° : on garde la traduction telle quelle
    if (lettreSource && toutMajSource && !sigle) return t.toUpper();
    if (lettreT && toutMajT && !(lettreSource && toutMajSource) && t.size() > 4) {
        t = t.toLower();
        if (!source.isEmpty() && source.at(0).isUpper()) t[0] = t[0].toUpper();
    }
    return t;
}

QString ponctuationAnglaise(QString r)
{
    static const QRegularExpression espace(QStringLiteral("[ \\x{00A0}\\x{202F}]+([?!:;])"));
    return r.replace(espace, QStringLiteral("\\1"));
}

QString traduireSimple(const QString &s)
{
    if (s.isEmpty() || s.startsWith(kDebutArabe)) return s;
    const bool ar = g_langue == Arabe;
    if (!ar && g_sortiesEn.contains(s)) return s;   // déjà en anglais
    bool lettres = false;
    for (QChar c : s) if (c.isLetter()) { lettres = true; break; }
    if (!lettres) return s;

    // 1) le texte entier
    {
        int d = 0, f = s.size();
        while (d < f && s.at(d).isSpace()) ++d;
        while (f > d && s.at(f - 1).isSpace()) --f;
        const QString cur = s.mid(d, f - d);
        const QString k = normaliser(cur);
        auto it = g_dico.constFind(k);
        if (it != g_dico.constEnd()) {
            // garde la ponctuation de début et de fin du texte d'origine
            int a = 0, b = cur.size();
            while (a < b && ponctuationBord(cur.at(a))) ++a;
            while (b > a && ponctuationBord(cur.at(b - 1))) --b;
            QString fin = cur.mid(b);
            if (!ar) {   // anglais : pas de marques, majuscule d'origine gardée
                QString t = casseAnglaise(cur.mid(a, b - a), *it);
                if (!t.isEmpty() && a < cur.size() && cur.at(a).isUpper()) t[0] = t[0].toUpper();
                const QString r = ponctuationAnglaise(s.left(d) + cur.left(a) + t + fin + s.mid(f));
                g_sortiesEn.insert(r);
                return r;
            }
            fin.replace('?', QChar(0x061F)).replace(',', QChar(0x060C)).remove(QChar(0x00B0));   // N° -> رقم
            return s.left(d) + kDebutArabe + isolerNombres(cur.left(a)) + *it + isolerNombres(fin) + kFinArabe + s.mid(f);
        }
    }

    // 2) morceau par morceau (le plus long morceau connu d'abord)
    const QList<Mot> mots = decouper(s);
    const int n = mots.size();
    QVector<int> finMorceau(n, -1);         // mot de fin du morceau qui commence ici
    QVector<QString> traduction(n);
    QVector<bool> couvert(n, false);
    // les textes entre « » sont des données (noms d'articles, de clients...) : jamais traduits
    QVector<bool> entreGuillemets(n, false);
    {
        int prof = 0, m = 0;
        for (int i = 0; i < s.size() && m < n; ++i) {
            while (m < n && mots[m].debut < i) ++m;
            if (s.at(i) == QChar(0x00AB)) ++prof;
            else if (s.at(i) == QChar(0x00BB) && prof > 0) --prof;
            if (m < n && mots[m].debut == i) entreGuillemets[m] = prof > 0;
        }
    }

    int i = 0;
    while (i < n) {
        if (mots[i].arabe || entreGuillemets[i]) { ++i; continue; }
        bool trouve = false;
        const int jMax = qMin(n - 1, i + g_motsMax - 1);
        for (int j = jMax; j > i; --j) {
            bool coupe = false;
            for (int k = i; k <= j; ++k) if (entreGuillemets[k] || mots[k].arabe) { coupe = true; break; }
            if (coupe) continue;
            const QString morceau = s.mid(mots[i].debut, mots[j].fin - mots[i].debut);
            if (morceau.contains('\n')) continue;
            auto it = g_dico.constFind(normaliser(morceau));
            if (it != g_dico.constEnd()) {
                finMorceau[i] = j;
                traduction[i] = *it;
                for (int k = i; k <= j; ++k) couvert[k] = true;
                i = j + 1;
                trouve = true;
                break;
            }
        }
        if (trouve) continue;
        if (!mots[i].chiffre) {
            const QString r = chercherMot(s.mid(mots[i].debut, mots[i].fin - mots[i].debut));
            if (!r.isNull()) {
                finMorceau[i] = i;
                traduction[i] = r;
                couvert[i] = true;
            }
        }
        ++i;
    }

    // 3) assez de texte reconnu ? (les noms propres et les codes ne comptent pas)
    int reconnus = 0, inconnus = 0;
    const auto &outils = motsOutils();
    for (int k = 0; k < n; ++k) {
        if (mots[k].chiffre || mots[k].arabe || entreGuillemets[k]) continue;
        const QString m = normaliser(s.mid(mots[k].debut, mots[k].fin - mots[k].debut));
        if (couvert[k]) { ++reconnus; continue; }
        if (outils.contains(m)) continue;
        if (mots[k].majuscule && k > 0) continue;   // nom propre
        ++inconnus;
    }
    if (reconnus == 0 || inconnus > reconnus) return s;

    // 4) on reconstruit le texte
    QString r;
    r.reserve(s.size() * 2);
    int pos = 0;
    for (int k = 0; k < n;) {
        const Mot &m = mots[k];
        QString entre = s.mid(pos, m.debut - pos);
        if (ar) {
            entre.replace('?', QChar(0x061F));
            entre.replace(QStringLiteral(", "), QStringLiteral("، "));
        }
        r += entre;
        if (finMorceau[k] >= 0) {
            QString t = traduction[k];
            if (!ar) t = casseAnglaise(s.mid(m.debut, mots[finMorceau[k]].fin - m.debut), t);
            if (!ar && !t.isEmpty() && m.majuscule) t[0] = t[0].toUpper();
            r += t;
            pos = mots[finMorceau[k]].fin;
            k = finMorceau[k] + 1;
            continue;
        }
        const QString mot = s.mid(m.debut, m.fin - m.debut);
        const QString nm = normaliser(mot);
        if (!m.chiffre && !m.arabe && !entreGuillemets[k] && outils.contains(nm)) {
            const QString o = outils.value(nm);
            if (o.isEmpty()) {
                // mot outil supprimé : on enlève aussi l'espace qui suit
                pos = m.fin;
                while (pos < s.size() && s.at(pos) == ' ' && (r.isEmpty() || r.endsWith(' '))) ++pos;
                ++k;
                continue;
            }
            if (!ar && m.majuscule && !o.isEmpty()) { QString o2 = o; o2[0] = o2[0].toUpper(); r += o2; }
            else r += o;
        } else {
            r += mot;
        }
        pos = m.fin;
        ++k;
    }
    QString fin = s.mid(pos);
    if (ar) fin.replace('?', QChar(0x061F));
    r += fin;
    if (!ar) {
        r.replace(QStringLiteral("  "), QStringLiteral(" "));
        r = ponctuationAnglaise(r);
        if (g_sortiesEn.size() > 50000) g_sortiesEn.clear();
        g_sortiesEn.insert(r);
        return r;
    }
    // espaces de début / fin d'origine gardés, marques arabes autour du reste
    int d = 0, f = r.size();
    while (d < f && r.at(d).isSpace()) ++d;
    while (f > d && r.at(f - 1).isSpace()) --f;
    return r.left(d) + kDebutArabe + isolerNombres(r.mid(d, f - d).replace(QStringLiteral("  "), QStringLiteral(" ")))
           + kFinArabe + r.mid(f);
}

QString traduireHtml(const QString &s)
{
    static const QRegularExpression balise("<[^>]*>");
    static const QRegularExpression entite("&[#A-Za-z0-9]+;");
    QString r;
    r.reserve(s.size() + s.size() / 4);
    int pos = 0;
    bool ignorer = false;   // contenu de <style>, <script>, <head>
    auto traduireNoeud = [&](const QString &t) {
        if (ignorer || t.trimmed().isEmpty()) { r += t; return; }
        int p = 0;
        auto it = entite.globalMatch(t);
        while (it.hasNext()) {
            const auto m = it.next();
            r += traduireSimple(t.mid(p, m.capturedStart() - p));
            r += m.captured();
            p = m.capturedEnd();
        }
        r += traduireSimple(t.mid(p));
    };
    auto it = balise.globalMatch(s);
    while (it.hasNext()) {
        const auto m = it.next();
        traduireNoeud(s.mid(pos, m.capturedStart() - pos));
        const QString b = m.captured().toLower();
        if (b.startsWith("<style") || b.startsWith("<script") || b.startsWith("<head")) ignorer = true;
        else if (b.startsWith("</style") || b.startsWith("</script") || b.startsWith("</head")) ignorer = false;
        r += m.captured();
        pos = m.capturedEnd();
    }
    traduireNoeud(s.mid(pos));
    return r;
}

bool ressembleHtml(const QString &s)
{
    static const QRegularExpression entite("&[#A-Za-z0-9]+;");
    if (s.contains('&') && entite.match(s).hasMatch()) return true;   // ex. « &nbsp;·&nbsp;Aucune évaluation »
    return s.contains('<') && s.contains('>') && Qt::mightBeRichText(s);
}

// ---------------------------------------------------------------------------------------------
//  Traduction des widgets
// ---------------------------------------------------------------------------------------------
struct Memo {
    QString francais;   // dernier texte français donné par le code
    QString affiche;    // texte arabe affiché
};

// clé : objet + propriété (texte, titre, infobulle, texte d'attente, suffixe...)
QHash<QObject *, QHash<int, Memo>> g_memo;
QSet<QObject *> g_suivis;
QSet<const QObject *> g_ignores;
QHash<QAbstractItemView *, QPointer<QAbstractItemDelegate>> g_delegues;   // délégués d'origine

enum Propriete { PTexte, PTitre, PInfobulle, PAttente, PPrefixe, PSuffixe, PSpecial, PFenetre, PAxe,
                 PNom, POnglet = 1000, PEnteteH = 3000, PEnteteV = 6000, PCategorie = 9000 };

void suivre(QObject *o)
{
    if (g_suivis.contains(o)) return;
    g_suivis.insert(o);
    QObject::connect(o, &QObject::destroyed, [o] {
        g_suivis.remove(o);
        g_memo.remove(o);
        g_ignores.remove(o);
        g_delegues.remove(static_cast<QAbstractItemView *>(o));
    });
}

// Traduit une propriété « texte » : lire(), puis écrire(traduction) si besoin
template <typename Lire, typename Ecrire>
void traduirePropriete(QObject *o, int cle, Lire lire, Ecrire ecrire)
{
    const QString actuel = lire();
    if (actuel.isEmpty()) return;
    const QString t = Langue::tr(actuel);
    if (t == actuel) return;
    suivre(o);
    g_memo[o][cle] = Memo{actuel, t};
    ecrire(t);
}

bool estIgnore(const QWidget *w)
{
    for (int i = 0; w && i < 3; ++i, w = w->parentWidget())
        if (g_ignores.contains(w)) return true;
    return false;
}

class DelegueTraduction : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        if (g_langue != Francais && !option->text.isEmpty()) option->text = Langue::tr(option->text);
    }
};

void installerDelegue(QAbstractItemView *v)
{
    if (!v || qobject_cast<QHeaderView *>(v) || g_delegues.contains(v)) return;
    QAbstractItemDelegate *d = v->itemDelegate();
    if (d && dynamic_cast<DelegueTraduction *>(d)) return;
    // seulement les délégués standard de Qt (les délégués du projet dessinent avec Langue::drawText)
    const QByteArray nom = d ? QByteArray(d->metaObject()->className()) : QByteArray();
    if (d && nom != "QStyledItemDelegate" && nom != "QItemDelegate" && nom != "QComboBoxDelegate"
        && nom != "QComboMenuDelegate")
        return;
    suivre(v);
    g_delegues.insert(v, d);
    v->setItemDelegate(new DelegueTraduction(v));
    v->viewport()->update();
}

void traduireEntetes(QHeaderView *h)
{
    QAbstractItemModel *m = h ? h->model() : nullptr;
    if (!m) return;
    const int n = h->orientation() == Qt::Horizontal ? m->columnCount() : m->rowCount();
    const int base = h->orientation() == Qt::Horizontal ? PEnteteH : PEnteteV;
    for (int s = 0; s < n && s < 2900; ++s) {
        traduirePropriete(m, base + s, [&] { return m->headerData(s, h->orientation(), Qt::DisplayRole).toString(); },
                          [&](const QString &t) { m->setHeaderData(s, h->orientation(), t, Qt::DisplayRole); });
    }
}

void traduireGraphique(QChartView *vue)
{
    QChart *c = vue ? vue->chart() : nullptr;
    if (!c) return;
    traduirePropriete(c, PTitre, [c] { return c->title(); }, [c](const QString &t) { c->setTitle(t); });
    const auto axes = c->axes();
    for (QAbstractAxis *a : axes) {
        traduirePropriete(a, PAxe, [a] { return a->titleText(); }, [a](const QString &t) { a->setTitleText(t); });
        if (auto *cat = qobject_cast<QBarCategoryAxis *>(a)) {
            const QStringList liste = cat->categories();
            for (int i = 0; i < liste.size(); ++i) {
                const QString t = Langue::tr(liste[i]);
                if (t != liste[i] && !cat->categories().contains(t)) {
                    suivre(cat);
                    g_memo[cat][PCategorie + i] = Memo{liste[i], t};
                    cat->replace(liste[i], t);
                }
            }
        }
    }
    const auto series = c->series();
    for (QAbstractSeries *s : series) {
        traduirePropriete(s, PNom, [s] { return s->name(); }, [s](const QString &t) { s->setName(t); });
        if (auto *pie = qobject_cast<QPieSeries *>(s)) {
            for (QPieSlice *tr : pie->slices())
                traduirePropriete(tr, PTexte, [tr] { return tr->label(); }, [tr](const QString &t) { tr->setLabel(t); });
        }
        if (auto *barres = qobject_cast<QAbstractBarSeries *>(s)) {
            for (QBarSet *b : barres->barSets())
                traduirePropriete(b, PTexte, [b] { return b->label(); }, [b](const QString &t) { b->setLabel(t); });
        }
    }
}

// Dessine une liste déroulante avec le texte choisi traduit (la valeur reste en français pour le code) :
// même dessin que QComboBox::paintEvent, seul le texte affiché change
void dessinerCombo(QComboBox *cb)
{
    QStylePainter painter(cb);
    painter.setPen(cb->palette().color(QPalette::Text));
    QStyleOptionComboBox opt;
    opt.initFrom(cb);
    opt.editable = false;
    opt.frame = cb->hasFrame();
    if (cb->hasFocus()) opt.state |= QStyle::State_Selected;
    opt.subControls = QStyle::SC_All;
    opt.activeSubControls = cb->underMouse() ? QStyle::SC_ComboBoxArrow : QStyle::SC_None;
    opt.currentText = cb->currentText();
    if (cb->currentIndex() >= 0) opt.currentIcon = cb->itemIcon(cb->currentIndex());
    opt.iconSize = cb->iconSize();
    if (cb->view() && cb->view()->isVisible()) opt.state |= QStyle::State_On;
    painter.drawComplexControl(QStyle::CC_ComboBox, opt);
    if (cb->currentIndex() < 0 && !cb->placeholderText().isEmpty()) {
        opt.palette.setBrush(QPalette::ButtonText, opt.palette.placeholderText());
        opt.currentText = cb->placeholderText();
    }
    opt.currentText = Langue::tr(opt.currentText);
    painter.drawControl(QStyle::CE_ComboBoxLabel, opt);
}

// Traduit un widget (lui seul, pas ses enfants)
void traduireWidget(QWidget *w)
{
    if (!w || estIgnore(w)) return;
    if (w->isWindow())
        traduirePropriete(w, PFenetre, [w] { return w->windowTitle(); }, [w](const QString &t) { w->setWindowTitle(t); });

    if (auto *l = qobject_cast<QLabel *>(w)) {
        traduirePropriete(l, PTexte, [l] { return l->text(); }, [l](const QString &t) { l->setText(t); });
    } else if (auto *b = qobject_cast<QAbstractButton *>(w)) {
        traduirePropriete(b, PTexte, [b] { return b->text(); }, [b](const QString &t) { b->setText(t); });
    } else if (auto *g = qobject_cast<QGroupBox *>(w)) {
        traduirePropriete(g, PTitre, [g] { return g->title(); }, [g](const QString &t) { g->setTitle(t); });
    } else if (auto *e = qobject_cast<QLineEdit *>(w)) {
        traduirePropriete(e, PAttente, [e] { return e->placeholderText(); },
                          [e](const QString &t) { e->setPlaceholderText(t); });
    } else if (auto *te = qobject_cast<QTextEdit *>(w)) {
        traduirePropriete(te, PAttente, [te] { return te->placeholderText(); },
                          [te](const QString &t) { te->setPlaceholderText(t); });
    } else if (auto *pe = qobject_cast<QPlainTextEdit *>(w)) {
        traduirePropriete(pe, PAttente, [pe] { return pe->placeholderText(); },
                          [pe](const QString &t) { pe->setPlaceholderText(t); });
    } else if (auto *tb = qobject_cast<QTabBar *>(w)) {
        for (int i = 0; i < tb->count() && i < 900; ++i) {
            traduirePropriete(tb, POnglet + i, [tb, i] { return tb->tabText(i); },
                              [tb, i](const QString &t) { tb->setTabText(i, t); });
            traduirePropriete(tb, POnglet + 1000 + i, [tb, i] { return tb->tabToolTip(i); },
                              [tb, i](const QString &t) { tb->setTabToolTip(i, t); });
        }
    } else if (auto *sb = qobject_cast<QSpinBox *>(w)) {
        traduirePropriete(sb, PPrefixe, [sb] { return sb->prefix(); }, [sb](const QString &t) { sb->setPrefix(t); });
        traduirePropriete(sb, PSuffixe, [sb] { return sb->suffix(); }, [sb](const QString &t) { sb->setSuffix(t); });
    } else if (auto *ds = qobject_cast<QDoubleSpinBox *>(w)) {
        traduirePropriete(ds, PPrefixe, [ds] { return ds->prefix(); }, [ds](const QString &t) { ds->setPrefix(t); });
        traduirePropriete(ds, PSuffixe, [ds] { return ds->suffix(); }, [ds](const QString &t) { ds->setSuffix(t); });
    }
    if (auto *as = qobject_cast<QAbstractSpinBox *>(w))
        traduirePropriete(as, PSpecial, [as] { return as->specialValueText(); },
                          [as](const QString &t) { as->setSpecialValueText(t); });
    if (auto *v = qobject_cast<QAbstractItemView *>(w)) installerDelegue(v);
    if (auto *h = qobject_cast<QHeaderView *>(w)) traduireEntetes(h);
    if (auto *cv = qobject_cast<QChartView *>(w)) traduireGraphique(cv);
}

void traduireMenu(QMenu *menu)
{
    for (QAction *a : menu->actions()) {
        traduirePropriete(a, PTexte, [a] { return a->text(); }, [a](const QString &t) { a->setText(t); });
        traduirePropriete(a, PInfobulle, [a] { return a->toolTip(); }, [a](const QString &t) { a->setToolTip(t); });
    }
}

// Remet le français partout (texte encore affiché = notre traduction)
void restaurerTout()
{
    const auto objets = g_memo.keys();
    for (QObject *o : objets) {
        const QHash<int, Memo> props = g_memo.value(o);
        for (auto it = props.begin(); it != props.end(); ++it) {
            const int cle = it.key();
            const Memo &m = it.value();
            auto remettre = [&](const QString &actuel, const std::function<void(const QString &)> &ecrire) {
                if (actuel == m.affiche) ecrire(m.francais);
            };
            QWidget *w = qobject_cast<QWidget *>(o);
            if (cle == PFenetre && w) { remettre(w->windowTitle(), [w](const QString &t) { w->setWindowTitle(t); }); continue; }
            if (cle == PInfobulle) {
                if (w) remettre(w->toolTip(), [w](const QString &t) { w->setToolTip(t); });
                else if (auto *a = qobject_cast<QAction *>(o)) remettre(a->toolTip(), [a](const QString &t) { a->setToolTip(t); });
                continue;
            }
            if (auto *l = qobject_cast<QLabel *>(o)) { remettre(l->text(), [l](const QString &t) { l->setText(t); }); continue; }
            if (auto *b = qobject_cast<QAbstractButton *>(o)) { remettre(b->text(), [b](const QString &t) { b->setText(t); }); continue; }
            if (auto *g = qobject_cast<QGroupBox *>(o)) { remettre(g->title(), [g](const QString &t) { g->setTitle(t); }); continue; }
            if (auto *e = qobject_cast<QLineEdit *>(o)) { remettre(e->placeholderText(), [e](const QString &t) { e->setPlaceholderText(t); }); continue; }
            if (auto *te = qobject_cast<QTextEdit *>(o)) { remettre(te->placeholderText(), [te](const QString &t) { te->setPlaceholderText(t); }); continue; }
            if (auto *pe = qobject_cast<QPlainTextEdit *>(o)) { remettre(pe->placeholderText(), [pe](const QString &t) { pe->setPlaceholderText(t); }); continue; }
            if (auto *tb = qobject_cast<QTabBar *>(o)) {
                if (cle >= POnglet + 1000 && cle < POnglet + 2000) {
                    const int i = cle - POnglet - 1000;
                    if (i < tb->count()) remettre(tb->tabToolTip(i), [tb, i](const QString &t) { tb->setTabToolTip(i, t); });
                } else if (cle >= POnglet && cle < POnglet + 1000) {
                    const int i = cle - POnglet;
                    if (i < tb->count()) remettre(tb->tabText(i), [tb, i](const QString &t) { tb->setTabText(i, t); });
                }
                continue;
            }
            if (cle == PSpecial) {
                if (auto *as = qobject_cast<QAbstractSpinBox *>(o)) remettre(as->specialValueText(), [as](const QString &t) { as->setSpecialValueText(t); });
                continue;
            }
            if (auto *sb = qobject_cast<QSpinBox *>(o)) {
                if (cle == PPrefixe) remettre(sb->prefix(), [sb](const QString &t) { sb->setPrefix(t); });
                if (cle == PSuffixe) remettre(sb->suffix(), [sb](const QString &t) { sb->setSuffix(t); });
                continue;
            }
            if (auto *ds = qobject_cast<QDoubleSpinBox *>(o)) {
                if (cle == PPrefixe) remettre(ds->prefix(), [ds](const QString &t) { ds->setPrefix(t); });
                if (cle == PSuffixe) remettre(ds->suffix(), [ds](const QString &t) { ds->setSuffix(t); });
                continue;
            }
            if (auto *m2 = qobject_cast<QAbstractItemModel *>(o)) {
                const Qt::Orientation ori = cle >= PEnteteV ? Qt::Vertical : Qt::Horizontal;
                const int s = cle - (cle >= PEnteteV ? PEnteteV : PEnteteH);
                remettre(m2->headerData(s, ori).toString(), [m2, s, ori](const QString &t) { m2->setHeaderData(s, ori, t); });
                continue;
            }
            if (auto *a = qobject_cast<QAction *>(o)) { remettre(a->text(), [a](const QString &t) { a->setText(t); }); continue; }
            if (auto *c = qobject_cast<QChart *>(o)) { remettre(c->title(), [c](const QString &t) { c->setTitle(t); }); continue; }
            if (auto *cat = qobject_cast<QBarCategoryAxis *>(o); cat && cle >= PCategorie) {
                if (cat->categories().contains(m.affiche)) cat->replace(m.affiche, m.francais);
                continue;
            }
            if (auto *ax = qobject_cast<QAbstractAxis *>(o)) { remettre(ax->titleText(), [ax](const QString &t) { ax->setTitleText(t); }); continue; }
            if (auto *ps = qobject_cast<QPieSlice *>(o)) { remettre(ps->label(), [ps](const QString &t) { ps->setLabel(t); }); continue; }
            if (auto *bs = qobject_cast<QBarSet *>(o)) { remettre(bs->label(), [bs](const QString &t) { bs->setLabel(t); }); continue; }
            if (auto *se = qobject_cast<QAbstractSeries *>(o)) { remettre(se->name(), [se](const QString &t) { se->setName(t); }); continue; }
        }
    }
    g_memo.clear();
    // délégués d'origine des tableaux et des listes
    for (auto it = g_delegues.begin(); it != g_delegues.end(); ++it) {
        QAbstractItemView *v = it.key();
        QAbstractItemDelegate *actuel = v->itemDelegate();
        if (it.value()) v->setItemDelegate(it.value());
        if (actuel && dynamic_cast<DelegueTraduction *>(actuel)) actuel->deleteLater();
    }
    g_delegues.clear();
}

// ---------------------------------------------------------------------------------------------
//  Filtre d'événements de toute l'application
// ---------------------------------------------------------------------------------------------
class Traducteur : public QObject
{
protected:
    bool eventFilter(QObject *o, QEvent *ev) override
    {
        if (g_langue == Francais) return false;
        switch (ev->type()) {
        case QEvent::Show:
        case QEvent::Paint:
        case QEvent::WindowTitleChange: {
            if (!o->isWidgetType()) break;
            auto *w = static_cast<QWidget *>(o);
            if (estIgnore(w)) break;
            if (ev->type() == QEvent::Show) {
                if (auto *menu = qobject_cast<QMenu *>(w)) traduireMenu(menu);
            }
            // zone d'affichage d'un tableau, d'un en-tête ou d'un graphique
            if (QWidget *p = w->parentWidget()) {
                if (auto *h = qobject_cast<QHeaderView *>(p)) { if (h->viewport() == w) traduireEntetes(h); }
                else if (auto *cv = qobject_cast<QChartView *>(p)) { if (cv->viewport() == w) traduireGraphique(cv); }
            }
            traduireWidget(w);
            if (ev->type() == QEvent::Paint) {
                auto *cb = qobject_cast<QComboBox *>(w);
                if (cb && !cb->isEditable()) {
                    dessinerCombo(cb);
                    return true;
                }
            }
            break;
        }
        case QEvent::ToolTip:
            if (o->isWidgetType()) {
                auto *w = static_cast<QWidget *>(o);
                if (!estIgnore(w))
                    traduirePropriete(w, PInfobulle, [w] { return w->toolTip(); }, [w](const QString &t) { w->setToolTip(t); });
            }
            break;
        default:
            break;
        }
        return false;
    }
};

Traducteur *g_traducteur = nullptr;

void appliquerSens()
{
    if (!kDroiteAGauche) return;
    QApplication::setLayoutDirection(g_langue == Arabe ? Qt::RightToLeft : Qt::LeftToRight);
}

}   // namespace

// =============================================================================
//  API
// =============================================================================
void initialiser(QApplication &app)
{
    if (g_initialise) return;
    g_initialise = true;
    chargerDictionnaire(":/langue/fr_ar.tsv", g_dicoAr, g_motsMaxAr);
    chargerDictionnaire(":/langue/fr_en.tsv", g_dicoEn, g_motsMaxEn);
    g_traducteur = new Traducteur;
    g_traducteur->setParent(&app);
    app.installEventFilter(g_traducteur);
    QSettings reglages("DarElSan3aa", "DarElSan3aa");
    const QString l = reglages.value("langue", "fr").toString();
    g_langue = l == "ar" ? Arabe : l == "en" ? Anglais : Francais;
    choisirDictionnaire();
    appliquerSens();
}

Code courante() { return g_langue; }
bool arabe() { return g_langue == Arabe; }
bool anglais() { return g_langue == Anglais; }

void changer(Code langue)
{
    if (langue == g_langue) return;
    // on revient d'abord au français (textes d'origine), puis on traduit dans la nouvelle langue
    if (g_langue != Francais) restaurerTout();
    g_langue = langue;
    QSettings reglages("DarElSan3aa", "DarElSan3aa");
    reglages.setValue("langue", langue == Arabe ? "ar" : langue == Anglais ? "en" : "fr");
    g_cache.clear();
    g_sortiesEn.clear();
    choisirDictionnaire();
    appliquerSens();
    const auto widgets = QApplication::allWidgets();
    for (QWidget *w : widgets) {
        if (langue != Francais && w->isVisible()) traduireWidget(w);
        w->update();
    }
}

QString tr(const QString &texte)
{
    if (g_langue == Francais || texte.isEmpty() || g_dico.isEmpty()) return texte;
    auto it = g_cache.constFind(texte);
    if (it != g_cache.constEnd()) return *it;
    const QString r = ressembleHtml(texte) ? traduireHtml(texte) : traduireSimple(texte);
    if (g_cache.size() > 50000) g_cache.clear();
    g_cache.insert(texte, r);
    return r;
}

QString trSansMarques(const QString &texte)
{
    QString r = tr(texte);
    if (r.size() == texte.size() && r == texte) return r;
    r.remove(QChar(0x202A)).remove(kDebutArabe).remove(kFinArabe);
    return r;
}

QString html(const QString &texte)
{
    if (g_langue == Francais || texte.isEmpty()) return texte;
    return traduireHtml(texte);
}

QString texteOriginal(const QWidget *w)
{
    if (!w) return QString();
    QString actuel;
    if (auto *l = qobject_cast<const QLabel *>(w)) actuel = l->text();
    else if (auto *b = qobject_cast<const QAbstractButton *>(w)) actuel = b->text();
    else return QString();
    const auto it = g_memo.constFind(const_cast<QWidget *>(w));
    if (it != g_memo.constEnd()) {
        const auto m = it->constFind(PTexte);
        if (m != it->constEnd() && m->affiche == actuel) return m->francais;
    }
    return actuel;
}

void ignorer(QWidget *w)
{
    if (!w) return;
    suivre(w);
    g_ignores.insert(w);
}

}   // namespace Langue


// =============================================================================
//  parametres/parametres.cpp
// =============================================================================
namespace fichier_parametres_parametres_cpp {}
using namespace fichier_parametres_parametres_cpp;
// =============================================================================
//  MODULE PARAMÈTRES - partie MÉTIER : réglages par utilisateur, sons, mode sombre
// =============================================================================
// (#include "parametres.h" : dans ce fichier)
#ifdef AVEC_EMPLOYE
#include "employe.h"
#endif
// (#include "langue.h" : dans ce fichier)

#include <QAbstractItemView>
#include <QGuiApplication>
#include <QScreen>
#include <QShortcut>
#include <QToolTip>
#include <QWheelEvent>
#include <QWindow>
#include <QLineF>
#include <QPainterPath>
#include <QPainter>
#include <QCursor>
#include <QVariantAnimation>
#include <QDialog>
#include <QMenu>
#include <QTimer>
#include <qpa/qplatformwindow.h>
#include <qpa/qwindowsysteminterface.h>
#include <QtGui/private/qhighdpiscaling_p.h>   // zoom : facteur d'échelle des écrans, changé pendant l'exécution
#include <QApplication>
#include <QDateTime>
#include <QEvent>
#include <QHash>
#include <QLabel>
#include <QPalette>
#include <QPointer>
#include <QRegularExpression>
#include <QSettings>
#include <QSoundEffect>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStyledItemDelegate>
#include <QTextDocument>
#include <QUrl>
#include <QVariant>
#include <QWidget>

#include <QtCharts/QAbstractAxis>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLegend>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwmapi.h>
#endif

namespace fichier_parametres_parametres_cpp {

const char *ORGANISATION = "DarElSan3aa";
const char *APPLICATION = "DarElSan3aa";

QString g_utilisateur;       // login de la session (minuscules)
bool g_sons = true;
int g_volume = 100;
int g_zoom = 100;            // zoom de l'application, en pourcent

// clé QSettings d'un utilisateur : « utilisateurs/mariem/sons »
QString cleUtilisateur(const QString &login, const QString &cle)
{
    QString l = login.trimmed().toLower();
    l.replace(QRegularExpression("[^a-z0-9_.-]"), "_");
    return QString("utilisateurs/%1/%2").arg(l, cle);
}

} // namespace

// #############################################################################
//  PROFIL
// #############################################################################
QString ProfilUtilisateur::nomComplet() const
{
    const QString n = (prenom + " " + nom).trimmed();
    if (!n.isEmpty()) return n;
    if (login.isEmpty()) return QStringLiteral("Admin");
    QString l = login;
    l[0] = l[0].toUpper();
    return l;
}

ProfilUtilisateur Parametres::profil(const QString &login)
{
    ProfilUtilisateur p;
    p.login = login.trimmed();
    if (!QSqlDatabase::database().isOpen() || p.login.isEmpty()) return p;
    // même règle que la page de connexion : ADMIN et ADMINN désignent le même compte
    QSqlQuery q;
    q.prepare("SELECT ID_EMPLOYE FROM EMPLOYE "
              "WHERE UPPER(LOGIN) = UPPER(:login) "
              "   OR (UPPER(:login) = 'ADMIN' AND UPPER(LOGIN) = 'ADMINN') "
              "   OR (UPPER(:login) = 'ADMINN' AND UPPER(LOGIN) = 'ADMIN')");
    q.bindValue(":login", p.login);
    if (!q.exec() || !q.next()) return p;
#ifdef AVEC_EMPLOYE
    Employe e;                                   // partie métier du module Employés
    if (!e.chargerParId(q.value(0).toInt())) return p;
    p.trouve = true;
    p.id = e.getId();
    p.login = e.getLogin().isEmpty() ? p.login : e.getLogin();
    p.nom = e.getNom();
    p.prenom = e.getPrenom();
    p.poste = e.getPoste();
    p.categorie = e.getCategorie();
    p.cin = e.getCin();
    p.telephone = e.getTelephone();
    p.email = e.getEmail();
    p.adresse = e.getAdresse();
    p.dateEmbauche = e.getDateEmbauche();
#else
    // projet sans le module Employés : la fiche est lue directement dans la table EMPLOYE
    QSqlQuery e;
    e.prepare("SELECT ID_EMPLOYE, LOGIN, NOM, PRENOM, POSTE, CATEGORIE, CIN, TELEPHONE, EMAIL, ADRESSE, "
              "TO_CHAR(DATE_EMBAUCHE, 'YYYY-MM-DD') FROM EMPLOYE WHERE ID_EMPLOYE = :id");
    e.bindValue(":id", q.value(0).toInt());
    if (!e.exec() || !e.next()) return p;
    auto t = [&e](int i) { return e.value(i).toString().trimmed(); };
    p.trouve = true;
    p.id = e.value(0).toInt();
    p.login = t(1).isEmpty() ? p.login : t(1);
    p.nom = t(2);
    p.prenom = t(3);
    p.poste = t(4);
    p.categorie = t(5);
    p.cin = t(6);
    p.telephone = t(7);
    p.email = t(8);
    p.adresse = t(9);
    p.dateEmbauche = QDate::fromString(t(10), "yyyy-MM-dd");
#endif
    return p;
}

// #############################################################################
//  RÉGLAGES
// #############################################################################
void Parametres::initialiser(QApplication &app)
{
    ModeSombre::initialiser(app);
    // avant la connexion : les derniers réglages utilisés sur ce poste
    QSettings s(ORGANISATION, APPLICATION);
    g_sons = s.value("sons", true).toBool();
    g_volume = qBound(0, s.value("volume", 100).toInt(), 100);
    if (s.value("theme", "clair").toString() == "sombre")
        ModeSombre::appliquer(true);
}

void Parametres::ouvrirSession(const QString &login)
{
    g_utilisateur = login.trimmed().toLower();
    QSettings s(ORGANISATION, APPLICATION);
    // premier passage de cet utilisateur : français, sons activés, mode clair
    const QString codeLangue = s.value(cleUtilisateur(g_utilisateur, "langue"), "fr").toString();
    const Langue::Code langue = codeLangue == "ar" ? Langue::Arabe : codeLangue == "en" ? Langue::Anglais : Langue::Francais;
    const bool sonsActifs = s.value(cleUtilisateur(g_utilisateur, "sons"), true).toBool();
    const bool sombre = s.value(cleUtilisateur(g_utilisateur, "theme"), "clair").toString() == "sombre";

    if (langue != Langue::courante()) {
        // les textes reviennent d'abord à leurs couleurs claires (le module Langue retrouve ses textes)
        if (ModeSombre::actif()) ModeSombre::appliquer(false);
        Langue::changer(langue);
    }
    g_sons = sonsActifs;
    g_volume = qBound(0, s.value(cleUtilisateur(g_utilisateur, "volume"), 100).toInt(), 100);
    s.setValue("volume", g_volume);
    if (sombre != ModeSombre::actif()) ModeSombre::appliquer(sombre);
    // derniers réglages du poste (intro et page de connexion au prochain démarrage)
    s.setValue("sons", g_sons);
    s.setValue("theme", sombre ? "sombre" : "clair");
}

QString Parametres::utilisateur() { return g_utilisateur; }

void Parametres::enregistrer(const QString &cle, const QVariant &valeur)
{
    QSettings s(ORGANISATION, APPLICATION);
    if (!g_utilisateur.isEmpty())
        s.setValue(cleUtilisateur(g_utilisateur, cle), valeur);
    if (cle != "langue")                          // la langue du poste est gardée par le module Langue
        s.setValue(cle, valeur);
}

bool Parametres::arabe() { return Langue::arabe(); }

void Parametres::setArabe(bool arabe) { setLangue(arabe ? Langue::Arabe : Langue::Francais); }

int Parametres::langue() { return Langue::courante(); }

void Parametres::setLangue(int code)
{
    const auto l = static_cast<Langue::Code>(code);
    if (l != Langue::courante()) {
        const bool sombre = ModeSombre::actif();
        if (sombre) ModeSombre::appliquer(false);
        Langue::changer(l);
        if (sombre) ModeSombre::appliquer(true);
    }
    enregistrer("langue", l == Langue::Arabe ? "ar" : l == Langue::Anglais ? "en" : "fr");
}

bool Parametres::sons() { return g_sons; }

void Parametres::setSons(bool actifs)
{
    g_sons = actifs;
    enregistrer("sons", actifs);
}

int Parametres::volume() { return g_sons ? g_volume : 0; }

void Parametres::setVolume(int pourcent)
{
    pourcent = qBound(0, pourcent, 100);
    if (pourcent > 0) {
        g_volume = pourcent;
        enregistrer("volume", pourcent);
    }
    if ((pourcent > 0) != g_sons) setSons(pourcent > 0);
}

bool Parametres::sombre() { return ModeSombre::actif(); }

void Parametres::setSombre(bool sombre)
{
    if (sombre != ModeSombre::actif()) ModeSombre::appliquerAnime(sombre, QCursor::pos());
    enregistrer("theme", sombre ? "sombre" : "clair");
}

// #############################################################################
//  ZOOM : comme dans un navigateur, en direct (Ctrl + / Ctrl - / Ctrl 0, Ctrl + molette, Paramètres).
//  Qt multiplie le facteur d'échelle de l'écran ; chaque fenêtre est ensuite prévenue (nouvelle densité
//  de pixels + nouvelle taille logique) : elle se redessine et replace tout, à la même place à l'écran.
//  L'ancienne image de la fenêtre s'efface en fondu par-dessus : le passage est doux.
// #############################################################################
QList<int> Parametres::niveauxZoom() { return {67, 75, 80, 90, 100, 110, 125, 150, 175}; }

int Parametres::zoom() { return g_zoom; }

namespace fichier_parametres_parametres_cpp {
qint64 g_dernierZoom = 0;
// place minimum qu'il faut à l'application (connexion comprise) pour tout afficher sans rien couper
const int ZOOM_LARGEUR_MIN = 1150;
const int ZOOM_HAUTEUR_MIN = 740;

void changerEchelle(int pourcent)
{
    for (QScreen *ecran : QGuiApplication::screens())
        QHighDpiScaling::setScreenFactor(ecran, pourcent / 100.0);
    // chaque fenêtre : nouvelle densité, puis nouvelle géométrie logique (même place physique)
    for (QWindow *w : QGuiApplication::allWindows()) {
        if (!w->handle()) continue;
        QWindowSystemInterface::handleWindowDevicePixelRatioChanged<QWindowSystemInterface::SynchronousDelivery>(w);
        QWindowSystemInterface::handleGeometryChange<QWindowSystemInterface::SynchronousDelivery>(w, w->handle()->geometry());
    }
    // fenêtres ouvertes (Mon profil, fiches…) : jamais plus grandes que l'écran, entièrement visibles
    for (QWidget *w : QApplication::topLevelWidgets()) {
        if (!w->isVisible()) continue;
        if (qobject_cast<QDialog *>(w) && w->screen()) {
            const QRect zone = w->screen()->availableGeometry();
            QRect g = w->frameGeometry();
            const QSize marge = g.size() - w->size();
            const QSize taille = w->size().boundedTo(zone.size() - marge);
            if (taille != w->size()) w->resize(taille);
            g = w->frameGeometry();
            if (g.right() > zone.right()) g.moveRight(zone.right());
            if (g.bottom() > zone.bottom()) g.moveBottom(zone.bottom());
            if (g.left() < zone.left()) g.moveLeft(zone.left());
            if (g.top() < zone.top()) g.moveTop(zone.top());
            if (g.topLeft() != w->frameGeometry().topLeft()) w->move(g.topLeft());
        }
        w->update();
    }
}

// Le plus grand zoom qui laisse la fenêtre principale tenir dans l'écran (taille minimum respectée)
int zoomMaximum()
{
    QScreen *ecran = QGuiApplication::primaryScreen();
    QWidget *principale = nullptr;
    for (QWidget *w : QApplication::topLevelWidgets())
        if (w->isVisible() && !qobject_cast<QDialog *>(w) && w->minimumWidth() > 600) { principale = w; break; }
    if (principale && principale->screen()) ecran = principale->screen();
    if (!ecran) return 175;
    const QSize minimum = principale ? principale->minimumSize() : QSize(1100, 640);
    // place de l'écran à 100 % (la taille logique actuelle remise à l'échelle du zoom en cours)
    const QSizeF a100 = QSizeF(ecran->availableGeometry().size()) * (g_zoom / 100.0);
    int max = 67;
    for (int n : Parametres::niveauxZoom())
        if (a100.width() / (n / 100.0) >= qMax(minimum.width(), ZOOM_LARGEUR_MIN)
            && a100.height() / (n / 100.0) >= qMax(minimum.height() + 30, ZOOM_HAUTEUR_MIN))
            max = n;
    return qMax(100, max);
}
} // namespace

void Parametres::appliquerZoomAuDemarrage()
{
    QSettings s(ORGANISATION, APPLICATION);
    int z = s.value("zoomApp", 100).toInt();
    if (!niveauxZoom().contains(z)) z = 100;
    // à l'ouverture : jamais plus que ce que l'écran permet (fenêtre de 1100 x 640 au minimum)
    if (QScreen *ecran = QGuiApplication::primaryScreen()) {
        const QSize a = ecran->availableGeometry().size();
        while (z > 100 && (a.width() / (z / 100.0) < ZOOM_LARGEUR_MIN || a.height() / (z / 100.0) < ZOOM_HAUTEUR_MIN)) {
            const QList<int> n = niveauxZoom();
            z = n[n.indexOf(z) - 1];
        }
    }
    g_zoom = z;
    if (z != 100) changerEchelle(z);   // avant toute fenêtre
}

void Parametres::setZoom(int pourcent)
{
    const QList<int> niveaux = niveauxZoom();
    pourcent = qBound(niveaux.first(), pourcent, niveaux.last());
    if (pourcent == g_zoom) return;
    g_dernierZoom = QDateTime::currentMSecsSinceEpoch();

    // comme un navigateur : l'écran garde l'image actuelle pendant que tout est replacé,
    // puis la nouvelle taille apparaît d'un coup (pas d'étape intermédiaire ni d'image doublée)
    QList<QPointer<QWidget>> gelees;
    for (QWidget *w : QApplication::topLevelWidgets())
        if (w->isVisible() && w->updatesEnabled()) {
            w->setUpdatesEnabled(false);
            gelees << w;
        }

    g_zoom = pourcent;
    changerEchelle(pourcent);
    QTimer::singleShot(60, [gelees] {
        for (const QPointer<QWidget> &w : gelees)
            if (w) {
                w->setUpdatesEnabled(true);
                w->repaint();
            }
    });
    if (QWidget *active = QApplication::activeWindow())
        QToolTip::showText(active->mapToGlobal(QPoint(active->width() / 2 - 40, 70)),
                           QString("Zoom : %1 %").arg(pourcent), active, QRect(), 1400);

    QSettings s(ORGANISATION, APPLICATION);
    s.setValue("zoomApp", pourcent);
    emit Zoom::instance()->change(pourcent);
}

void Parametres::zoomPlus()
{
    const int max = zoomMaximum();
    for (int n : niveauxZoom())
        if (n > g_zoom) {
            if (n > max) {
                if (QWidget *active = QApplication::activeWindow())
                    QToolTip::showText(active->mapToGlobal(QPoint(active->width() / 2 - 90, 70)),
                                       QString("Zoom maximum pour cet écran : %1 %").arg(g_zoom), active, QRect(), 1800);
                return;
            }
            setZoom(n);
            return;
        }
}

bool Parametres::zoomPlusPossible()
{
    for (int n : niveauxZoom())
        if (n > g_zoom) return n <= zoomMaximum();
    return false;
}

void Parametres::zoomMoins()
{
    const QList<int> niveaux = niveauxZoom();
    for (int i = int(niveaux.size()) - 1; i >= 0; --i)
        if (niveaux[i] < g_zoom) { setZoom(niveaux[i]); return; }
}

void Parametres::zoomNormal() { setZoom(100); }

Zoom *Zoom::instance()
{
    static Zoom *z = new Zoom(QCoreApplication::instance());
    return z;
}

// Ctrl + molette n'importe où (un cran = un niveau, pas plus de 4 changements par seconde)
bool Zoom::eventFilter(QObject *objet, QEvent *evenement)
{
    if (evenement->type() == QEvent::Wheel && objet->isWidgetType()) {
        auto *roue = static_cast<QWheelEvent *>(evenement);
        if (roue->modifiers() & Qt::ControlModifier) {
            m_cumul += roue->angleDelta().y();
            if (qAbs(m_cumul) >= 120 && QDateTime::currentMSecsSinceEpoch() - g_dernierZoom > 250) {
                const bool plus = m_cumul > 0;
                m_cumul = 0;
                QTimer::singleShot(0, [plus] { plus ? Parametres::zoomPlus() : Parametres::zoomMoins(); });
            }
            return true;
        }
    }
    return QObject::eventFilter(objet, evenement);
}

void Parametres::installerRaccourcisZoom(QWidget *fenetre)
{
    auto raccourci = [fenetre](const QKeySequence &touches, void (*action)()) {
        auto *s = new QShortcut(touches, fenetre);
        s->setContext(Qt::ApplicationShortcut);
        QObject::connect(s, &QShortcut::activated, fenetre, [action] { QTimer::singleShot(0, action); });
    };
    raccourci(QKeySequence("Ctrl++"), &Parametres::zoomPlus);
    raccourci(QKeySequence("Ctrl+="), &Parametres::zoomPlus);
    raccourci(QKeySequence("Ctrl+-"), &Parametres::zoomMoins);
    raccourci(QKeySequence("Ctrl+0"), &Parametres::zoomNormal);
    qApp->installEventFilter(Zoom::instance());
}

// #############################################################################
//  SONS
// #############################################################################
namespace fichier_parametres_parametres_cpp {
qint64 g_finFete = 0;   // pendant la fête, pas de son de notification par-dessus

QSoundEffect *effet(Sons::Son son)
{
    static QHash<int, QSoundEffect *> effets;
    if (QSoundEffect *e = effets.value(son)) return e;
    struct Fichier { const char *nom; double volume; };
    static const QHash<int, Fichier> fichiers = {
        {Sons::IntroFil, {"intro_fil", 0.70}},
        {Sons::IntroLogo, {"intro_logo", 0.75}},
        {Sons::IntroTic, {"intro_tic", 0.55}},
        {Sons::IntroCartes, {"intro_cartes", 0.60}},
        {Sons::IntroVagues, {"intro_vagues", 0.80}},
        {Sons::Notification, {"notification", 0.80}},
        {Sons::Commande, {"commande", 0.80}},
        {Sons::Fete, {"fete", 0.90}},
    };
    const Fichier f = fichiers.value(son, Fichier{"notification", 0.8});
    auto *e = new QSoundEffect(QCoreApplication::instance());
    e->setSource(QUrl(QString("qrc:/sounds/%1.wav").arg(f.nom)));
    e->setVolume(f.volume);
    effets.insert(son, e);
    return e;
}
} // namespace

void Sons::precharger()
{
    for (Son s : {IntroFil, IntroLogo, IntroTic, IntroCartes, IntroVagues, Notification, Commande, Fete})
        effet(s);
}

void Sons::jouer(Son son)
{
    if (!g_sons) return;
    const qint64 maintenant = QDateTime::currentMSecsSinceEpoch();
    if (son == Notification && maintenant < g_finFete) return;
    if (son == Fete) g_finFete = maintenant + 2500;
    QSoundEffect *e = effet(son);
    if (!e->property("_volBase").isValid()) e->setProperty("_volBase", e->volume());
    e->setVolume(e->property("_volBase").toDouble() * g_volume / 100.0);   // volume choisi dans Mon profil
    if (e->isPlaying()) e->stop();
    e->play();
}

// #############################################################################
//  MODE SOMBRE
//  Les feuilles de style des modules restent claires dans le code. À l'affichage, chaque
//  couleur est convertie selon son rôle : fond, texte ou bordure. Les couleurs vives
//  (boutons, sidebar, badges) gardent leur teinte : seul ce qui est clair devient foncé.
// #############################################################################
namespace fichier_parametres_parametres_cpp {

bool g_sombre = false;
bool g_enCours = false;                 // notre propre setStyleSheet / setText ne doit pas être retraité
QPalette g_paletteClaire;

const char *P_STYLE_CLAIR = "_msStyleClair";
const char *P_STYLE_SOMBRE = "_msStyleSombre";
const char *P_TEXTE_CLAIR = "_msTexteClair";
const char *P_TEXTE_SOMBRE = "_msTexteSombre";
const char *P_PALETTE = "_msPalette";
const char *P_PHOTO = "_msPhotoFond";
const char *P_DELEGUE = "_msDelegue";
const char *P_GRAPHIQUE = "_msGraphique";

enum Role_parametres { RFond, RTexte, RBordure, RAucun };

QColor convertir(const QColor &c, Role_parametres r)
{
    switch (r) {
    case RFond: return ModeSombre::fond(c);
    case RTexte: return ModeSombre::texte(c);
    case RBordure: return ModeSombre::bordure(c);
    default: return c;
    }
}

Role_parametres roleDe(const QString &propriete)
{
    const QString p = propriete.trimmed().toLower();
    if (p == "background" || p == "background-color" || p == "alternate-background-color"
        || p == "selection-background-color")
        return RFond;
    if (p == "color" || p == "selection-color") return RTexte;
    if (p.startsWith("border") || p == "outline" || p == "gridline-color") return RBordure;
    return RAucun;
}

QString nomCouleur(const QColor &c)
{
    return c.alpha() == 255 ? c.name(QColor::HexRgb) : c.name(QColor::HexArgb);
}

// Remplace chaque couleur d'une valeur CSS (#hex, rgb(), rgba(), white, black)
QString convertirValeur(const QString &valeur, Role_parametres r)
{
    static const QRegularExpression rx(
        R"((#[0-9a-fA-F]{8}(?![0-9a-fA-F])|#[0-9a-fA-F]{6}(?![0-9a-fA-F])|#[0-9a-fA-F]{3}(?![0-9a-fA-F]))|)"
        R"((rgba?)\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*(?:,\s*([\d.]+%?)\s*)?\)|\b(white|black)\b)",
        QRegularExpression::CaseInsensitiveOption);
    QString res;
    int pos = 0;
    auto it = rx.globalMatch(valeur);
    while (it.hasNext()) {
        const auto m = it.next();
        res += valeur.mid(pos, m.capturedStart() - pos);
        if (!m.captured(1).isEmpty()) {
            const QColor c(m.captured(1));
            res += c.isValid() ? nomCouleur(convertir(c, r)) : m.captured(0);
        } else if (!m.captured(2).isEmpty()) {
            const QColor c(m.captured(3).toInt(), m.captured(4).toInt(), m.captured(5).toInt());
            const QColor n = convertir(c, r);
            if (m.captured(6).isEmpty())
                res += QString("rgb(%1, %2, %3)").arg(n.red()).arg(n.green()).arg(n.blue());
            else
                res += QString("rgba(%1, %2, %3, %4)").arg(n.red()).arg(n.green()).arg(n.blue()).arg(m.captured(6));
        } else {
            res += nomCouleur(convertir(QColor(m.captured(7).toLower()), r));
        }
        pos = m.capturedEnd();
    }
    res += valeur.mid(pos);
    return res;
}

QPalette convertirPalette(const QPalette &claire)
{
    QPalette p = claire;
    for (QPalette::ColorGroup g : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        for (QPalette::ColorRole r : {QPalette::Window, QPalette::Base, QPalette::AlternateBase, QPalette::Button,
                                      QPalette::ToolTipBase, QPalette::Light, QPalette::Midlight, QPalette::Highlight})
            p.setColor(g, r, ModeSombre::fond(claire.color(g, r)));
        for (QPalette::ColorRole r : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText,
                                      QPalette::PlaceholderText, QPalette::HighlightedText, QPalette::Link})
            p.setColor(g, r, ModeSombre::texte(claire.color(g, r)));
        for (QPalette::ColorRole r : {QPalette::Mid, QPalette::Dark, QPalette::Shadow})
            p.setColor(g, r, ModeSombre::bordure(claire.color(g, r)));
    }
    return p;
}

const QPixmap &photoClaire()
{
    static const QPixmap p(":/icons/fond.png");
    return p;
}

const QPixmap &photoSombre()
{
    static const QPixmap p(":/icons/fond_sombre.png");
    return p;
}

// Un QLabel qui affiche la photo de fond (icons/fond.png) : même taille et mêmes pixels
bool estPhotoFond(const QLabel *l)
{
    const QPixmap px = l->pixmap();
    if (px.isNull() || photoClaire().isNull() || px.size() != photoClaire().size()) return false;
    if (px.cacheKey() == photoClaire().cacheKey()) return true;
    static const QImage ref = photoClaire().toImage();
    const QImage img = px.toImage();
    for (const QPoint &pt : {QPoint(10, 10), QPoint(545, 381), QPoint(1000, 700), QPoint(200, 600)})
        if (img.pixel(pt) != ref.pixel(pt)) return false;
    return true;
}

// Délégué des tableaux et des listes : couleurs posées case par case (texte, fond)
class DelegueSombre : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        if (!g_sombre) return;
        if (index.data(Qt::ForegroundRole).isValid()) {
            const QColor t = ModeSombre::texte(option->palette.color(QPalette::Text));
            option->palette.setColor(QPalette::Text, t);
            option->palette.setColor(QPalette::HighlightedText, t);
        }
        if (option->backgroundBrush.style() != Qt::NoBrush)
            option->backgroundBrush.setColor(ModeSombre::fond(option->backgroundBrush.color()));
    }
};

void traiterStyle(QWidget *w)
{
    const QString actuel = w->styleSheet();
    if (actuel.isEmpty() || w->property(P_STYLE_SOMBRE).toString() == actuel) return;
    // Un module a complété la feuille déjà convertie (styleSheet() + « ... ») : la version claire
    // à retrouver est l'ancienne claire + ce complément, pas la feuille sombre qu'il a reprise.
    QString claire = actuel;
    const QString ancienneSombre = w->property(P_STYLE_SOMBRE).toString();
    if (!ancienneSombre.isEmpty() && actuel.startsWith(ancienneSombre))
        claire = w->property(P_STYLE_CLAIR).toString() + actuel.mid(ancienneSombre.size());
    const QString sombre = ModeSombre::style(claire);
    w->setProperty(P_STYLE_CLAIR, claire);
    w->setProperty(P_STYLE_SOMBRE, sombre);
    if (sombre != actuel) {
        g_enCours = true;
        w->setStyleSheet(sombre);
        g_enCours = false;
    }
}

void traiterTexte(QLabel *l)
{
    const QString actuel = l->text();
    if (actuel.isEmpty() || l->property(P_TEXTE_SOMBRE).toString() == actuel) return;
    if (l->textFormat() == Qt::PlainText || !Qt::mightBeRichText(actuel)) return;
    const QString sombre = ModeSombre::html(actuel);
    if (sombre == actuel) return;
    l->setProperty(P_TEXTE_CLAIR, actuel);
    l->setProperty(P_TEXTE_SOMBRE, sombre);
    g_enCours = true;
    l->setText(sombre);
    g_enCours = false;
}

void traiterGraphique(QChartView *v)
{
    QChart *c = v->chart();
    if (!c || c->property(P_GRAPHIQUE).isValid()) return;
    QVariantList memo;
    memo << QVariant::fromValue(c->backgroundBrush()) << QVariant::fromValue(c->plotAreaBackgroundBrush())
         << QVariant::fromValue(c->titleBrush()) << QVariant::fromValue(c->legend()->labelColor());
    c->setProperty(P_GRAPHIQUE, memo);
    QBrush b = c->backgroundBrush();
    b.setColor(ModeSombre::fond(b.color()));
    c->setBackgroundBrush(b);
    QBrush pa = c->plotAreaBackgroundBrush();
    pa.setColor(ModeSombre::fond(pa.color()));
    c->setPlotAreaBackgroundBrush(pa);
    QBrush t = c->titleBrush();
    t.setColor(ModeSombre::texte(t.color()));
    c->setTitleBrush(t);
    c->legend()->setLabelColor(ModeSombre::texte(c->legend()->labelColor()));
    for (QAbstractAxis *a : c->axes()) {
        QVariantList ma;
        ma << a->labelsColor() << a->gridLineColor() << a->linePenColor() << QVariant::fromValue(a->titleBrush());
        a->setProperty(P_GRAPHIQUE, ma);
        a->setLabelsColor(ModeSombre::texte(a->labelsColor()));
        a->setGridLineColor(ModeSombre::bordure(a->gridLineColor()));
        a->setLinePenColor(ModeSombre::bordure(a->linePenColor()));
        QBrush tb = a->titleBrush();
        tb.setColor(ModeSombre::texte(tb.color()));
        a->setTitleBrush(tb);
    }
}

void remettreGraphique(QChartView *v)
{
    QChart *c = v->chart();
    if (!c || !c->property(P_GRAPHIQUE).isValid()) return;
    const QVariantList m = c->property(P_GRAPHIQUE).toList();
    if (m.size() == 4) {
        c->setBackgroundBrush(m[0].value<QBrush>());
        c->setPlotAreaBackgroundBrush(m[1].value<QBrush>());
        c->setTitleBrush(m[2].value<QBrush>());
        c->legend()->setLabelColor(m[3].value<QColor>());
    }
    c->setProperty(P_GRAPHIQUE, QVariant());
    for (QAbstractAxis *a : c->axes()) {
        const QVariantList ma = a->property(P_GRAPHIQUE).toList();
        if (ma.size() == 4) {
            a->setLabelsColor(ma[0].value<QColor>());
            a->setGridLineColor(ma[1].value<QColor>());
            a->setLinePenColor(ma[2].value<QColor>());
            a->setTitleBrush(ma[3].value<QBrush>());
        }
        a->setProperty(P_GRAPHIQUE, QVariant());
    }
}

// Tout ce qu'un widget affiche, converti une fois (à l'affichage ou au passage en mode sombre)
void convertirWidget(QWidget *w)
{
    traiterStyle(w);
    if (w->testAttribute(Qt::WA_SetPalette) && !w->property(P_PALETTE).isValid()) {
        w->setProperty(P_PALETTE, QVariant::fromValue(w->palette()));
        w->setPalette(convertirPalette(w->palette()));
    }
    if (auto *l = qobject_cast<QLabel *>(w)) {
        if (!l->property(P_PHOTO).toBool() && estPhotoFond(l)) {
            l->setProperty(P_PHOTO, true);
            l->setPixmap(photoSombre());
        }
        traiterTexte(l);
    }
    if (auto *v = qobject_cast<QAbstractItemView *>(w)) {
        QAbstractItemDelegate *d = v->itemDelegate();
        if (d && !v->property(P_DELEGUE).toBool()
            && qstrcmp(d->metaObject()->className(), "QStyledItemDelegate") == 0) {
            v->setProperty(P_DELEGUE, true);
            v->setItemDelegate(new DelegueSombre(v));
        }
    }
    if (auto *cv = qobject_cast<QChartView *>(w)) traiterGraphique(cv);
    if (w->isWindow()) ModeSombre::barreTitre(w);
}

void remettreWidget(QWidget *w)
{
    const QVariant sombre = w->property(P_STYLE_SOMBRE);
    if (sombre.isValid()) {
        if (w->styleSheet() == sombre.toString()) {
            g_enCours = true;
            w->setStyleSheet(w->property(P_STYLE_CLAIR).toString());
            g_enCours = false;
        }
        w->setProperty(P_STYLE_SOMBRE, QVariant());
        w->setProperty(P_STYLE_CLAIR, QVariant());
    }
    if (w->property(P_PALETTE).isValid()) {
        w->setPalette(w->property(P_PALETTE).value<QPalette>());
        w->setProperty(P_PALETTE, QVariant());
    }
    if (auto *l = qobject_cast<QLabel *>(w)) {
        if (l->property(P_PHOTO).toBool()) {
            l->setPixmap(photoClaire());
            l->setProperty(P_PHOTO, QVariant());
        }
        const QVariant t = l->property(P_TEXTE_SOMBRE);
        if (t.isValid()) {
            if (l->text() == t.toString()) {
                g_enCours = true;
                l->setText(l->property(P_TEXTE_CLAIR).toString());
                g_enCours = false;
            }
            l->setProperty(P_TEXTE_SOMBRE, QVariant());
            l->setProperty(P_TEXTE_CLAIR, QVariant());
        }
    }
    if (auto *v = qobject_cast<QAbstractItemView *>(w)) {
        if (v->property(P_DELEGUE).toBool()) {
            QAbstractItemDelegate *actuel = v->itemDelegate();
            if (dynamic_cast<DelegueSombre *>(actuel)) {
                v->setItemDelegate(new QStyledItemDelegate(v));
                actuel->deleteLater();
            }
            v->setProperty(P_DELEGUE, QVariant());
        }
    }
    if (auto *cv = qobject_cast<QChartView *>(w)) remettreGraphique(cv);
    if (w->isWindow()) ModeSombre::barreTitre(w);
}

class FiltreSombre : public QObject
{
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (!g_sombre || g_enCours || !o->isWidgetType()) return false;
        auto *w = static_cast<QWidget *>(o);
        switch (e->type()) {
        case QEvent::Show:
            convertirWidget(w);
            break;
        case QEvent::StyleChange:            // un module vient de changer la feuille de style
            traiterStyle(w);
            break;
        case QEvent::Paint:                  // texte HTML d'un libellé (couleurs dans le texte)
            if (auto *l = qobject_cast<QLabel *>(w)) traiterTexte(l);
            break;
        default:
            break;
        }
        return false;
    }
};

} // namespace

void ModeSombre::initialiser(QApplication &app)
{
    static bool fait = false;
    if (fait) return;
    fait = true;
    g_paletteClaire = app.palette();
    auto *filtre = new FiltreSombre;
    filtre->setParent(&app);
    app.installEventFilter(filtre);
}

bool ModeSombre::actif() { return g_sombre; }

// Changement de thème animé : l'ancien thème reste affiché par-dessus et un cercle qui grandit
// depuis le bouton cliqué dévoile le nouveau (dans chaque fenêtre ouverte), avec un liseré orange.
namespace fichier_parametres_parametres_cpp {
class VoileTheme : public QWidget
{
public:
    VoileTheme(QWidget *fenetre, const QPixmap &ancien, QPoint centre)
        : QWidget(fenetre), m_ancien(ancien), m_centre(centre)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(fenetre->rect());
        const QPointF coins[] = {QPointF(0, 0), QPointF(width(), 0), QPointF(0, height()), QPointF(width(), height())};
        for (const QPointF &k : coins) m_rayonMax = qMax(m_rayonMax, QLineF(QPointF(centre), k).length());
        m_anim = new QVariantAnimation(this);
        m_anim->setDuration(720);
        m_anim->setStartValue(0.0);
        m_anim->setEndValue(1.0);
        m_anim->setEasingCurve(QEasingCurve::InOutCubic);
        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_t = v.toDouble();
            update();
        });
        connect(m_anim, &QVariantAnimation::finished, this, &QObject::deleteLater);
        show();
        raise();
        m_anim->start();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal r = m_rayonMax * m_t;
        QPainterPath dehors;
        dehors.addRect(rect());
        QPainterPath cercle;
        cercle.addEllipse(QPointF(m_centre), r, r);
        p.setClipPath(dehors.subtracted(cercle));
        p.drawPixmap(rect(), m_ancien);
        p.setClipping(false);
        if (r > 1 && m_t < 1) {
            p.setPen(QPen(QColor(226, 113, 43, int(230 * (1 - m_t))), 3));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(QPointF(m_centre), r, r);
            p.setPen(QPen(QColor(19, 135, 138, int(120 * (1 - m_t))), 10));
            p.drawEllipse(QPointF(m_centre), r + 7, r + 7);
        }
    }
private:
    QPixmap m_ancien;
    QPoint m_centre;
    qreal m_rayonMax = 1, m_t = 0;
    QVariantAnimation *m_anim = nullptr;
};
} // namespace

void ModeSombre::appliquerAnime(bool sombre, QPoint centreGlobal)
{
    if (sombre == g_sombre) return;
    QList<QPair<QPointer<QWidget>, QPixmap>> images;
    for (QWidget *w : QApplication::topLevelWidgets())
        if (w->isVisible() && !w->isMinimized() && w->width() > 100 && !qobject_cast<QMenu *>(w))
            images << qMakePair(QPointer<QWidget>(w), w->grab());
    appliquer(sombre);
    for (const auto &paire : images)
        if (QWidget *w = paire.first)
            new VoileTheme(w, paire.second, w->mapFromGlobal(centreGlobal));
}

void ModeSombre::appliquer(bool sombre)
{
    if (sombre == g_sombre) return;
    g_sombre = sombre;
    QApplication::setPalette(sombre ? convertirPalette(g_paletteClaire) : g_paletteClaire);
    const auto widgets = QApplication::allWidgets();
    if (sombre) {
        // ce qui est affiché change tout de suite ; le reste au moment où il s'affiche
        for (QWidget *w : widgets)
            if (w->isVisible()) convertirWidget(w);
    } else {
        for (QWidget *w : widgets) remettreWidget(w);
    }
    for (QWidget *w : widgets) w->update();
}

QColor ModeSombre::fond(const QColor &c)
{
    if (!g_sombre || !c.isValid()) return c;
    const double l = c.lightnessF();
    if (l < 0.62) return c;                       // couleur vive ou déjà foncée : on la garde
    // blancs, crèmes, gris clairs (peu de couleur) : pétrole profond, du plus clair au plus foncé
    // (comme le thème sombre de la maquette) ; pastels bien colorés : même teinte, foncée
    const int chroma = qMax(c.red(), qMax(c.green(), c.blue())) - qMin(c.red(), qMin(c.green(), c.blue()));
    if (chroma < 26 || c.hslHueF() < 0)
        return QColor::fromHslF(197.0 / 360.0, 0.27, 0.205 + (1.0 - l) * 0.40, c.alphaF());
    return QColor::fromHslF(c.hslHueF(), 0.30, 0.24 + (1.0 - l) * 0.22, c.alphaF());
}

QColor ModeSombre::texte(const QColor &c)
{
    if (!g_sombre || !c.isValid()) return c;
    const double l = c.lightnessF();
    float h = c.hslHueF(), s = c.hslSaturationF();
    if (l >= 0.62 || (s > 0.7f && l >= 0.42)) return c;   // texte déjà clair, ou couleur vive lisible
    const double nl = (s > 0.5f ? 0.72 : 0.80) + (0.62 - l) * 0.25;
    if (h < 0) { h = 0; s = 0; }
    else s = qMin(s, 0.75f);
    return QColor::fromHslF(h, s, qMin(0.97, nl), c.alphaF());
}

QColor ModeSombre::bordure(const QColor &c)
{
    if (!g_sombre || !c.isValid()) return c;
    const double l = c.lightnessF();
    if (l < 0.72) return c;
    const int chroma = qMax(c.red(), qMax(c.green(), c.blue())) - qMin(c.red(), qMin(c.green(), c.blue()));
    if (chroma < 30 || c.hslHueF() < 0)
        return QColor::fromHslF(197.0 / 360.0, 0.24, 0.31 + (1.0 - l) * 0.30, c.alphaF());
    return QColor::fromHslF(c.hslHueF(), qMin(c.hslSaturationF(), 0.4f), 0.31 + (1.0 - l) * 0.3, c.alphaF());
}

QString ModeSombre::style(const QString &feuille)
{
    if (!g_sombre || feuille.isEmpty()) return feuille;
    static QHash<QString, QString> cache;
    const auto it = cache.constFind(feuille);
    if (it != cache.constEnd()) return *it;
    // « propriété : valeur » (dans les accolades ou directement sur le widget)
    static const QRegularExpression rx(R"(([A-Za-z-]+)(\s*:\s*)([^;{}]*))");
    QString res;
    int pos = 0;
    auto m = rx.globalMatch(feuille);
    while (m.hasNext()) {
        const auto x = m.next();
        const Role_parametres r = roleDe(x.captured(1));
        if (r == RAucun) continue;
        res += feuille.mid(pos, x.capturedStart(3) - pos);
        res += convertirValeur(x.captured(3), r);
        pos = x.capturedEnd(3);
    }
    res += feuille.mid(pos);
    if (cache.size() > 20000) cache.clear();
    cache.insert(feuille, res);
    return res;
}

QString ModeSombre::html(const QString &texte)
{
    if (!g_sombre || texte.isEmpty()) return texte;
    if (!texte.contains("color", Qt::CaseInsensitive) && !texte.contains("background", Qt::CaseInsensitive))
        return texte;
    static QHash<QString, QString> cache;
    const auto it = cache.constFind(texte);
    if (it != cache.constEnd()) return *it;
    QString res = texte;
    // style='...' / style="..."
    static const QRegularExpression rxStyle(R"(style\s*=\s*(['"])(.*?)\1)",
                                            QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    QString tmp;
    int pos = 0;
    auto m = rxStyle.globalMatch(res);
    while (m.hasNext()) {
        const auto x = m.next();
        tmp += res.mid(pos, x.capturedStart(2) - pos) + style(x.captured(2));
        pos = x.capturedEnd(2);
    }
    tmp += res.mid(pos);
    res = tmp;
    // <font color="#..."> et bgcolor="#..."
    static const QRegularExpression rxAttr(R"(\b(bgcolor|color)\s*=\s*(['"]?)(#[0-9a-fA-F]{3,8}|[a-zA-Z]+)\2)",
                                           QRegularExpression::CaseInsensitiveOption);
    tmp.clear();
    pos = 0;
    m = rxAttr.globalMatch(res);
    while (m.hasNext()) {
        const auto x = m.next();
        const QColor c(x.captured(3));
        tmp += res.mid(pos, x.capturedStart(3) - pos);
        tmp += c.isValid() ? nomCouleur(x.captured(1).toLower() == "bgcolor" ? fond(c) : ModeSombre::texte(c))
                           : x.captured(3);
        pos = x.capturedEnd(3);
    }
    tmp += res.mid(pos);
    res = tmp;
    if (cache.size() > 20000) cache.clear();
    cache.insert(texte, res);
    return res;
}

QPixmap ModeSombre::photoFond()
{
    return g_sombre && !photoSombre().isNull() ? photoSombre() : photoClaire();
}

void ModeSombre::barreTitre(QWidget *fenetre)
{
#ifdef Q_OS_WIN
    if (!fenetre || !fenetre->isWindow() || !fenetre->testAttribute(Qt::WA_WState_Created)) return;
    const BOOL sombre = g_sombre ? TRUE : FALSE;
    DwmSetWindowAttribute(reinterpret_cast<HWND>(fenetre->winId()), 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */,
                          &sombre, sizeof(sombre));
#else
    Q_UNUSED(fenetre);
#endif
}


// =============================================================================
//  parametres/parametresinterface.cpp
// =============================================================================
namespace fichier_parametres_parametresinterface_cpp {}
using namespace fichier_parametres_parametresinterface_cpp;
// =============================================================================
//  MODULE PARAMÈTRES - partie GRAPHIQUE : fenêtre « Mon compte »
// =============================================================================
// (#include "parametresinterface.h" : dans ce fichier)
// (#include "dialogue.h" : dans ce fichier)
// (#include "design.h" : dans ce fichier)
// (#include "langue.h" : dans ce fichier)
#ifdef AVEC_EMPLOYE
#include "employeinterface.h"
// (#include "langue.h" : dans ce fichier)
// (#include "design.h" : dans ce fichier)
#include "employe.h"
#endif

#include <QAbstractButton>
#include <QFileDialog>
#include <QResizeEvent>
#include <QStackedWidget>
#include <QDateTime>
#include <QDir>
#include <QSqlDatabase>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtMath>
#include <cmath>
#include <QVariantAnimation>
#include <QWheelEvent>

#include <functional>

namespace fichier_parametres_parametresinterface_cpp {


// Petites icônes dessinées (globe, haut-parleur, lune)
QPixmap iconeChoix(const QString &nom, const QColor &c, int t = 20)
{
    QPixmap px(t * 2, t * 2);
    px.fill(Qt::transparent);
    px.setDevicePixelRatio(2.0);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    QPen pen(c, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    const QRectF z(2, 2, t - 4, t - 4);
    if (nom == "globe") {
        p.drawEllipse(z);
        p.drawEllipse(QRectF(z.center().x() - z.width() * 0.22, z.top(), z.width() * 0.44, z.height()));
        p.drawLine(QPointF(z.left(), z.center().y()), QPointF(z.right(), z.center().y()));
        p.drawLine(QPointF(z.left() + 2, z.top() + z.height() * 0.28), QPointF(z.right() - 2, z.top() + z.height() * 0.28));
        p.drawLine(QPointF(z.left() + 2, z.top() + z.height() * 0.72), QPointF(z.right() - 2, z.top() + z.height() * 0.72));
    } else if (nom == "son") {
        QPainterPath hp;
        hp.moveTo(z.left(), z.top() + z.height() * 0.36);
        hp.lineTo(z.left() + z.width() * 0.26, z.top() + z.height() * 0.36);
        hp.lineTo(z.left() + z.width() * 0.52, z.top() + z.height() * 0.12);
        hp.lineTo(z.left() + z.width() * 0.52, z.top() + z.height() * 0.88);
        hp.lineTo(z.left() + z.width() * 0.26, z.top() + z.height() * 0.64);
        hp.lineTo(z.left(), z.top() + z.height() * 0.64);
        hp.closeSubpath();
        p.drawPath(hp);
        p.drawArc(QRectF(z.left() + z.width() * 0.42, z.top() + z.height() * 0.28, z.width() * 0.32, z.height() * 0.44), -50 * 16, 100 * 16);
        p.drawArc(QRectF(z.left() + z.width() * 0.40, z.top() + z.height() * 0.10, z.width() * 0.56, z.height() * 0.80), -50 * 16, 100 * 16);
    } else if (nom == "loupe") {
        const QRectF verre(z.left(), z.top(), z.width() * 0.68, z.height() * 0.68);
        p.setBrush(Design::alpha(c, 0.14));
        p.drawEllipse(verre);
        p.drawLine(verre.center() + QPointF(verre.width() * 0.36, verre.height() * 0.36), z.bottomRight());
        p.drawLine(QPointF(verre.center().x() - verre.width() * 0.2, verre.center().y()),
                   QPointF(verre.center().x() + verre.width() * 0.2, verre.center().y()));
        p.drawLine(QPointF(verre.center().x(), verre.center().y() - verre.height() * 0.2),
                   QPointF(verre.center().x(), verre.center().y() + verre.height() * 0.2));
    } else if (nom == "lune") {
        QPainterPath lune;
        lune.addEllipse(z);
        QPainterPath creux;
        creux.addEllipse(z.translated(z.width() * 0.38, -z.height() * 0.22));
        p.setBrush(Design::alpha(c, 0.18));
        p.drawPath(lune.subtracted(creux));
    }
    p.end();
    return px;
}

// Avatar dessiné quand il n'y a pas de fiche employé : initiales sur un dégradé
QPixmap avatarInitiales(const QString &nom, int d)
{
    QPixmap px(d * 2, d * 2);
    px.fill(Qt::transparent);
    px.setDevicePixelRatio(2.0);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(0, 0, d, d);
    g.setColorAt(0, QColor("#E2712B"));
    g.setColorAt(1, QColor("#E2712B"));
    p.setPen(QPen(Qt::white, qMax(2.0, d / 30.0)));
    p.setBrush(g);
    const qreal m = qMax(2.0, d / 30.0);
    p.drawEllipse(QRectF(m, m, d - 2 * m, d - 2 * m));
    QString ini;
    for (const QString &mot : nom.split(' ', Qt::SkipEmptyParts))
        if (ini.size() < 2) ini += mot.left(1).toUpper();
    if (ini.isEmpty()) ini = "?";
    QFont f("Segoe UI");
    f.setBold(true);
    f.setPixelSize(qRound(d * 0.38));
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRectF(0, 0, d, d), Qt::AlignCenter, ini);
    p.end();
    return px;
}

QString anciennete(const QDate &embauche)
{
    if (!embauche.isValid()) return QStringLiteral("—");
    const QDate auj = QDate::currentDate();
    int mois = (auj.year() - embauche.year()) * 12 + auj.month() - embauche.month();
    if (auj.day() < embauche.day()) --mois;
    if (mois < 1) return QStringLiteral("moins d'un mois");
    const int ans = mois / 12;
    mois %= 12;
    QStringList p;
    if (ans) p << QString("%1 an%2").arg(ans).arg(ans > 1 ? "s" : "");
    if (mois) p << QString("%1 mois").arg(mois);
    return p.join(" et ");
}

} // namespace

namespace fichier_parametres_parametresinterface_cpp {

const char *STYLE_COMPTE = R"(
QFrame#pageProfil { background:#FAF6EF; border:none; border-radius:20px; font-family:'DS Manrope'; }
QFrame#colonneCompte { border:none; border-top-left-radius:20px; border-bottom-left-radius:20px;
    background:qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #1A9C9C, stop:1 #12817F); }
QLabel#nomCompte { color:white; font-family:'DS Playfair'; font-size:22px; font-weight:bold; background:transparent; }
QLabel#posteCompte { color:#CDEDE6; font-size:12px; background:transparent; }
QLabel#enLigne { color:white; background:#E2712B; border-radius:10px; padding:0 10px; min-height:20px; max-height:20px;
    font-size:11px; font-weight:bold; }
QPushButton#ongletCompte { color:#E6F6F2; background:transparent; border:none; border-radius:10px; text-align:left;
    padding:0 18px; min-height:40px; font-size:13px; font-weight:bold; }
QPushButton#ongletCompte:hover:!checked { background:rgba(255,255,255,0.12); }
QPushButton#ongletCompte:checked { color:#13878A; background:#FFFDF8; border-left:4px solid #E2712B; }
QPushButton#photoCompte { color:white; background:rgba(255,255,255,0.10); border:1px solid rgba(255,255,255,0.55);
    border-radius:12px; min-height:36px; font-size:12px; font-weight:bold; }
QPushButton#photoCompte:hover { background:rgba(255,255,255,0.22); }
QLabel#titreOnglet { color:#16363A; font-family:'DS Playfair'; font-size:28px; font-weight:bold; background:transparent; }
QLabel#sousTitreOnglet { color:#8C918A; font-size:12px; background:transparent; }
QToolButton#fermerProfil { color:#4B6461; background:transparent; border:none; border-radius:17px; font-size:16px; }
QToolButton#fermerProfil:hover { background:#F3EDE3; color:#13878A; }
QFrame#carteCompte { background:white; border:1px solid #EAE2D5; border-radius:16px; }
QLabel#cleInfo { color:#8C918A; font-size:11px; background:transparent; }
QLabel#valeurInfo { color:#16363A; font-size:14px; font-weight:bold; background:transparent; }
QFrame#chiffreA { background:#13878A; border:none; border-radius:14px; }
QFrame#chiffreB { background:#D7EFE8; border:none; border-radius:14px; }
QFrame#chiffreC { background:#FBE4D5; border:none; border-radius:14px; }
QLabel#valeurA { color:white; font-size:17px; font-weight:bold; background:transparent; }
QLabel#cleA { color:#CDEDE6; font-size:11px; background:transparent; }
QLabel#valeurB { color:#0F6F74; font-size:17px; font-weight:bold; background:transparent; }
QLabel#cleB { color:#3F6F68; font-size:11px; background:transparent; }
QLabel#valeurC { color:#B4561C; font-size:17px; font-weight:bold; background:transparent; }
QLabel#cleC { color:#9A6A4C; font-size:11px; background:transparent; }
QFrame#ligneChoix { background:transparent; border:none; border-bottom:1px solid #F0E9DE; }
QLabel#titreChoix { color:#16363A; font-size:14px; font-weight:bold; background:transparent; }
QLabel#aideChoix { color:#8C918A; font-size:11px; background:transparent; }
QLabel#iconeChoix { background:#F3EDE3; border-radius:19px; }
QFrame#interrupteur { background:#F3EDE3; border:none; border-radius:17px; }
QFrame#interrupteur QPushButton { color:#4B6461; background:transparent; border:none; border-radius:14px;
    font-size:13px; font-weight:bold; padding:0 14px; min-height:28px; }
QFrame#interrupteur QPushButton:hover:!checked { color:#13878A; background:rgba(255,255,255,0.6); }
QFrame#interrupteur QPushButton:checked { color:white; background:#13878A; }
QLabel#noteProfil { color:#8C918A; font-size:11px; background:transparent; }
QLabel#titreCarte { color:#16363A; font-size:14px; font-weight:bold; background:transparent; }
QPushButton#tailleNormale { color:#13878A; background:white; border:1px solid #DCD2C1; border-radius:10px;
    padding:0 16px; min-height:34px; font-size:12px; font-weight:bold; }
QPushButton#tailleNormale:hover { background:#F3EDE3; }
QLabel#messageProfil { color:#3F7A58; background:#E2EEE4; border:1px solid #BFD9C6; border-radius:12px;
    padding:6px 14px; font-size:12px; font-weight:bold; }
)";

// Interrupteur rond (comme sur un téléphone) : la pastille glisse d'un côté à l'autre
class Bascule : public QAbstractButton
{
public:
    explicit Bascule(bool actif, QWidget *parent = nullptr) : QAbstractButton(parent)
    {
        setCheckable(true);
        setChecked(actif);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(48, 26);
        m_pos = actif ? 1.0 : 0.0;
        m_anim.setDuration(180);
        m_anim.setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(&m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_pos = v.toDouble();
            update();
        });
        QObject::connect(this, &QAbstractButton::toggled, this, [this](bool on) {
            m_anim.stop();
            m_anim.setStartValue(m_pos);
            m_anim.setEndValue(on ? 1.0 : 0.0);
            m_anim.start();
        });
    }
    QSize sizeHint() const override { return {48, 26}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        const QColor eteint = ModeSombre::fond(QColor("#E4DCCF"));
        const QColor allume("#13878A");
        QColor c;
        c.setRgbF(eteint.redF() + (allume.redF() - eteint.redF()) * m_pos,
                  eteint.greenF() + (allume.greenF() - eteint.greenF()) * m_pos,
                  eteint.blueF() + (allume.blueF() - eteint.blueF()) * m_pos);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
        const qreal d = r.height() - 6;
        const qreal x = r.left() + 3 + (r.width() - d - 6) * m_pos;
        p.setBrush(QColor(0, 0, 0, 30));
        p.drawEllipse(QRectF(x, r.top() + 4, d, d));
        p.setBrush(Qt::white);
        p.drawEllipse(QRectF(x, r.top() + 3, d, d));
    }

private:
    qreal m_pos = 0;
    QVariantAnimation m_anim;
};

// Curseur « Taille de l'application » : une barre qu'on tire (comme le volume), crantée sur les tailles du zoom
class CurseurTaille : public QWidget
{
public:
    explicit CurseurTaille(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedHeight(46);
        setMinimumWidth(320);
        setCursor(Qt::PointingHandCursor);
        m_niveaux = Parametres::niveauxZoom();
        m_valeur = Parametres::zoom();
        m_aff = position(m_valeur);
        m_anim.setDuration(220);
        m_anim.setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(&m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_aff = v.toDouble();
            update();
        });
        QObject::connect(Zoom::instance(), &Zoom::change, this, [this](int z) {
            if (m_tire) return;
            m_valeur = z;
            glisserVers(position(z));
        });
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1, 3, -1, -3);
        const qreal rayon = r.height() / 2;
        p.setPen(Qt::NoPen);
        p.setBrush(ModeSombre::fond(QColor("#EFE8DC")));
        p.drawRoundedRect(r, rayon, rayon);
        // partie remplie
        const qreal larg = qMax(r.height() * 2.4, r.width() * (0.12 + 0.88 * m_aff));
        QRectF plein(r.left(), r.top(), larg, r.height());
        QLinearGradient g(plein.topLeft(), plein.topRight());
        g.setColorAt(0, QColor("#12817F"));
        g.setColorAt(1, QColor("#1DA19F"));
        p.setBrush(g);
        p.drawRoundedRect(plein, rayon, rayon);
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(plein.right() - rayon, plein.center().y()), rayon - 7, rayon - 7);
        // « Aa  Taille » dans la partie remplie, le pourcentage à droite
        QFont f = font();
        f.setBold(true);
        f.setPixelSize(13);
        p.setFont(f);
        p.setPen(Qt::white);
        p.drawText(plein.adjusted(18, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, QStringLiteral("Aa   Taille"));
        p.setPen(ModeSombre::texte(QColor("#4B6461")));
        p.drawText(r.adjusted(0, 0, -18, 0), Qt::AlignVCenter | Qt::AlignRight, QString("%1 %").arg(m_valeur));
    }
    void mousePressEvent(QMouseEvent *e) override { m_tire = true; suivre(e->position().x()); }
    void mouseMoveEvent(QMouseEvent *e) override { if (m_tire) suivre(e->position().x()); }
    void mouseReleaseEvent(QMouseEvent *) override
    {
        if (!m_tire) return;
        m_tire = false;
        glisserVers(position(m_valeur));
        if (m_valeur != Parametres::zoom()) Parametres::setZoom(m_valeur);
        m_valeur = Parametres::zoom();   // l'écran a pu limiter la taille
        glisserVers(position(m_valeur));
    }
    void wheelEvent(QWheelEvent *e) override
    {
        if (e->angleDelta().y() > 0) Parametres::zoomPlus(); else Parametres::zoomMoins();
        e->accept();
    }

private:
    qreal position(int z) const
    {
        const int i = qMax(0, m_niveaux.indexOf(z));
        return m_niveaux.size() > 1 ? qreal(i) / (m_niveaux.size() - 1) : 0.0;
    }
    void suivre(qreal x)
    {
        const qreal t = qBound(0.0, (x - 20) / qMax(1.0, width() - 40.0), 1.0);
        const int i = qRound(t * (m_niveaux.size() - 1));
        m_valeur = m_niveaux.value(i, 100);
        m_anim.stop();
        m_aff = t;
        update();
    }
    void glisserVers(qreal t)
    {
        m_anim.stop();
        m_anim.setStartValue(m_aff);
        m_anim.setEndValue(t);
        m_anim.start();
    }

    QList<int> m_niveaux;
    int m_valeur = 100;
    qreal m_aff = 0;
    bool m_tire = false;
    QVariantAnimation m_anim;
};

} // namespace

QPixmap FenetreProfil::photoBarre(const ProfilUtilisateur &p, int diametre)
{
#ifdef AVEC_EMPLOYE
    if (p.trouve)
        return EmployeInterface::photoRondeEmploye(p.id, diametre, QColor("#13878A"), 2);
#endif
    return avatarInitiales(p.nomComplet(), diametre);
}

FenetreProfil::FenetreProfil(const QString &login, QWidget *parent) : QDialog(parent)
{
    m_profil = Parametres::profil(login);
    setWindowTitle("Mon compte");
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setProperty("tailleVoulue", QSize(1076, 672));
    setStyleSheet(QString(STYLE_COMPTE) + "\nQDialog { background:transparent; }");

    auto *racine = new QVBoxLayout(this);
    racine->setContentsMargins(34, 26, 34, 42);   // place de toute l'ombre (flou 34, décalage 8) : sinon Windows refuse de redessiner la fenêtre (UpdateLayeredWindowIndirect)
    auto *page = new QFrame;
    page->setObjectName("pageProfil");
    auto *ombre = new QGraphicsDropShadowEffect(page);
    ombre->setBlurRadius(34);
    ombre->setOffset(0, 8);
    ombre->setColor(QColor(11, 79, 85, 90));
    page->setGraphicsEffect(ombre);
    racine->addWidget(page);

    auto *h = new QHBoxLayout(page);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);
    h->addWidget(creerColonne());

    // à droite : la page de l'onglet choisi, puis le message « enregistré » en bas
    auto *droite = new QWidget;
    droite->installEventFilter(this);   // on déplace la fenêtre en la tirant par le fond
    auto *v = new QVBoxLayout(droite);
    v->setContentsMargins(34, 26, 26, 22);
    v->setSpacing(0);
    m_message = new QLabel;
    m_message->setObjectName("messageProfil");
    m_message->hide();
    m_pages = new QStackedWidget;
    m_pages->addWidget(creerPageCompte());
    m_pages->addWidget(creerPagePreferences());
    m_pages->addWidget(creerPageAffichage());
    v->addWidget(m_pages, 1);
    auto *bas = new QHBoxLayout;
    bas->addStretch();
    bas->addWidget(m_message);
    v->addLayout(bas);
    h->addWidget(droite, 1);

    // la croix, en haut à droite, au-dessus des pages
    auto *croix = new QToolButton(page);
    croix->setObjectName("fermerProfil");
    croix->setText("✕");
    croix->setCursor(Qt::PointingHandCursor);
    croix->setToolTip("Fermer");
    croix->setFixedSize(34, 34);
    connect(croix, &QToolButton::clicked, this, &QDialog::accept);
    m_croix = croix;

    resize(1076, 672);
}

void FenetreProfil::changeEvent(QEvent *e)
{
    QDialog::changeEvent(e);
    if (e->type() == QEvent::LayoutDirectionChange && m_croix && m_croix->parentWidget())
        m_croix->move(isRightToLeft() ? 16 : m_croix->parentWidget()->width() - m_croix->width() - 16, 16);
}

void FenetreProfil::resizeEvent(QResizeEvent *e)
{
    QDialog::resizeEvent(e);
    if (m_croix && m_croix->parentWidget())
        m_croix->move(isRightToLeft() ? 16 : m_croix->parentWidget()->width() - m_croix->width() - 16, 16);   // arabe : à gauche
}

// Colonne pétrole : photo, nom, poste, « En ligne », les trois onglets et « Changer la photo »
QWidget *FenetreProfil::creerColonne()
{
    auto *col = new QFrame;
    col->setObjectName("colonneCompte");
    col->setFixedWidth(250);
    col->installEventFilter(this);
    auto *v = new QVBoxLayout(col);
    v->setContentsMargins(18, 30, 18, 22);
    v->setSpacing(0);

    m_photo = new QLabel;
    m_photo->setFixedSize(104, 104);
    m_photo->setStyleSheet("background:transparent;");
    majPhoto();
    v->addWidget(m_photo, 0, Qt::AlignHCenter);
    v->addSpacing(14);
    auto *nom = new QLabel(m_profil.nomComplet());
    nom->setObjectName("nomCompte");
    nom->setAlignment(Qt::AlignCenter);
    nom->setWordWrap(true);
    nom->setFont(Design::police(Design::TITRE, 21));
    v->addWidget(nom);
    v->addSpacing(4);
    QStringList poste;
    poste << (m_profil.poste.isEmpty() ? QString("Administrateur") : m_profil.poste);
    poste << "@" + (m_profil.login.isEmpty() ? QString("admin") : m_profil.login);
    auto *lp = new QLabel(poste.join("  ·  "));
    lp->setObjectName("posteCompte");
    lp->setAlignment(Qt::AlignCenter);
    lp->setWordWrap(true);
    v->addWidget(lp);
    v->addSpacing(10);
    auto *enLigne = new QLabel("En ligne");
    enLigne->setObjectName("enLigne");
    v->addWidget(enLigne, 0, Qt::AlignHCenter);
    v->addSpacing(30);

    const QStringList noms = {"Mon compte", "Préférences", "Affichage"};
    for (int i = 0; i < noms.size(); ++i) {
        auto *b = new QPushButton(noms[i]);
        b->setObjectName("ongletCompte");
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setChecked(i == 0);
        connect(b, &QPushButton::clicked, this, [this, i] { m_pages->setCurrentIndex(i); });
        v->addWidget(b);
        v->addSpacing(6);
    }
    v->addStretch();

#ifdef AVEC_EMPLOYE
    if (m_profil.trouve) {
        auto *lien = new QPushButton("Changer la photo");
        lien->setObjectName("photoCompte");
        lien->setCursor(Qt::PointingHandCursor);
        lien->setToolTip("Choisir une nouvelle photo pour votre profil");
        connect(lien, &QPushButton::clicked, this, [this] {
            const QString f = QFileDialog::getOpenFileName(this, "Choisir votre photo", QDir::homePath(),
                                                           "Images (*.png *.jpg *.jpeg *.bmp *.webp)");
            if (f.isEmpty()) return;
            QString erreur;
            if (!EmployeInterface::remplacerPhotoEmploye(m_profil.id, f, &erreur)) {
                EmployeInterface::afficherErreur(this, "Photo", erreur);
                return;
            }
            majPhoto();
            emit photoChangee();
            confirmer("Photo enregistrée");
        });
        v->addWidget(lien);
    }
#endif
    return col;
}

QWidget *FenetreProfil::enteteOnglet(const QString &titre, const QString &sousTitre)
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 50, 18);
    v->setSpacing(2);
    auto *t = new QLabel(titre);
    t->setObjectName("titreOnglet");
    t->setFont(Design::police(Design::TITRE, 28));
    auto *s = new QLabel(sousTitre);
    s->setObjectName("sousTitreOnglet");
    v->addWidget(t);
    v->addWidget(s);
    return w;
}

void FenetreProfil::confirmer(const QString &texte)
{
    m_message->setText(texte);
    m_message->show();
    QTimer::singleShot(3500, m_message, &QLabel::hide);
}

// Onglet « Mon compte » : trois chiffres en couleur, puis les informations du compte
QWidget *FenetreProfil::creerPageCompte()
{
    auto *page = new QWidget;
    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(16);
    v->addWidget(enteteOnglet("Mon compte", "Vos informations, telles qu'elles sont enregistrées dans l'atelier"));

    auto *chiffres = new QHBoxLayout;
    chiffres->setSpacing(12);
    auto chiffre = [chiffres](const QString &style, const QString &valeur, const QString &cle) {
        auto *c = new QFrame;
        c->setObjectName("chiffre" + style);
        c->setMinimumHeight(74);
        auto *cv = new QVBoxLayout(c);
        cv->setContentsMargins(18, 12, 18, 12);
        cv->setSpacing(2);
        auto *val = new QLabel(valeur);
        val->setObjectName("valeur" + style);
        auto *k = new QLabel(cle);
        k->setObjectName("cle" + style);
        cv->addWidget(val);
        cv->addWidget(k);
        chiffres->addWidget(c, 1);
    };
    if (m_profil.trouve) {
        double heures = 0;
        QString prochain;
        const QDate auj = QDate::currentDate();
        const QLocale fr(QLocale::French);
#ifdef AVEC_EMPLOYE
        for (int s = 0; s < 2 && (s == 0 || prochain.isEmpty()); ++s) {
            const QDate lundi = Employe::lundiDeSemaine(auj.addDays(7 * s));
            for (const CreneauEmploiTemps &c : Employe::listerEmploiTempsSemaine(lundi)) {
                if (c.idEmploye != m_profil.id) continue;
                if (s == 0) heures += c.heuresTotal;
                const bool repos = c.categorieTemps == "Repos" || c.heureDebut.isEmpty();
                const bool aVenir = c.jourDate > auj || (c.jourDate == auj && QTime::fromString(c.heureFin, "HH:mm") > QTime::currentTime());
                if (!repos && aVenir && prochain.isEmpty())
                    prochain = QString("%1 · %2 – %3").arg(fr.toString(c.jourDate, "ddd d MMM"), c.heureDebut, c.heureFin);
            }
        }
#endif
        chiffre("A", anciennete(m_profil.dateEmbauche), "Ancienneté");
        chiffre("B", QString("%1 h").arg(QString::number(heures, 'f', heures == int(heures) ? 0 : 1)), "Prévues cette semaine");
        chiffre("C", prochain.isEmpty() ? QString("—") : prochain, "Prochain service");
    } else {
        chiffre("A", "Administrateur", "Rôle");
        chiffre("B", "Tous les modules", "Accès");
        chiffre("C", QLocale(QLocale::French).toString(QDate::currentDate(), "d MMMM"), "Aujourd'hui");
    }
    v->addLayout(chiffres);

    auto *carte = new QFrame;
    carte->setObjectName("carteCompte");
    auto *g = new QGridLayout(carte);
    g->setContentsMargins(24, 20, 24, 20);
    g->setHorizontalSpacing(30);
    g->setVerticalSpacing(18);
    auto info = [g](int r, int c, const QString &cle, const QString &valeur) {
        auto *bloc = new QVBoxLayout;
        bloc->setSpacing(3);
        auto *k = new QLabel(cle);
        k->setObjectName("cleInfo");
        auto *val = new QLabel(valeur.trimmed().isEmpty() ? QString("—") : valeur);
        val->setObjectName("valeurInfo");
        val->setWordWrap(true);
        val->setTextInteractionFlags(Qt::TextSelectableByMouse);
        bloc->addWidget(k);
        bloc->addWidget(val);
        g->addLayout(bloc, r, c);
    };
    if (!m_profil.trouve) {
        const QSqlDatabase db = QSqlDatabase::database();
        info(0, 0, "Identifiant", m_profil.login);
        info(0, 1, "Rôle", "Administrateur · accès à tous les modules");
        info(1, 0, "Connecté depuis", QLocale(QLocale::French).toString(QDateTime::currentDateTime(), "d MMMM yyyy · HH:mm"));
        info(1, 1, "Base de données", db.isOpen() ? db.databaseName() + " · " + db.userName() : QString("non connectée"));
    } else {
        info(0, 0, "Identifiant", m_profil.login);
        info(0, 1, "Poste", m_profil.poste);
        info(1, 0, "CIN / Badge", m_profil.cin);
        info(1, 1, "Téléphone", m_profil.telephone);
        info(2, 0, "Email", m_profil.email);
        info(2, 1, "Adresse", m_profil.adresse);
        info(3, 0, "Date d'embauche",
             m_profil.dateEmbauche.isValid() ? QLocale(QLocale::French).toString(m_profil.dateEmbauche, "d MMMM yyyy")
                                             : QString());
        info(3, 1, "Catégorie", m_profil.categorie);
    }
    g->setColumnStretch(0, 1);
    g->setColumnStretch(1, 1);
    v->addWidget(carte);
    v->addStretch();
    return page;
}

QFrame *FenetreProfil::ligneChoix(const QString &icone, const QString &titre, const QString &aide, QWidget *choix)
{
    auto *ligne = new QFrame;
    ligne->setObjectName("ligneChoix");
    auto *h = new QHBoxLayout(ligne);
    h->setContentsMargins(4, 14, 4, 14);
    h->setSpacing(14);
    auto *ic = new QLabel;
    ic->setObjectName("iconeChoix");
    ic->setFixedSize(38, 38);
    ic->setAlignment(Qt::AlignCenter);
    ic->setPixmap(iconeChoix(icone, ModeSombre::texte(QColor("#13878A"))));
    h->addWidget(ic);
    auto *textes = new QVBoxLayout;
    textes->setSpacing(1);
    auto *t = new QLabel(titre);
    t->setObjectName("titreChoix");
    auto *a = new QLabel(aide);
    a->setObjectName("aideChoix");
    a->setWordWrap(true);
    textes->addWidget(t);
    textes->addWidget(a);
    h->addLayout(textes, 1);
    h->addWidget(choix, 0, Qt::AlignVCenter);
    return ligne;
}

// Onglet « Préférences » : langue, sons, mode sombre
QWidget *FenetreProfil::creerPagePreferences()
{
    auto *page = new QWidget;
    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(14);
    v->addWidget(enteteOnglet("Préférences", "Langue, sons et mode sombre, enregistrés pour vous"));

    auto *carte = new QFrame;
    carte->setObjectName("carteCompte");
    auto *cv = new QVBoxLayout(carte);
    cv->setContentsMargins(20, 6, 20, 6);
    cv->setSpacing(0);

    // Langue : « Français », « English » et « العربية » ne sont jamais traduits
    QWidget *langue = new QFrame;
    langue->setObjectName("interrupteur");
    {
        auto *h = new QHBoxLayout(langue);
        h->setContentsMargins(3, 3, 3, 3);
        h->setSpacing(2);
        const QList<QPair<QString, int>> choix = {{"Français", Langue::Francais},
                                                  {"English", Langue::Anglais},
                                                  {QString::fromUtf8("العربية"), Langue::Arabe}};
        for (const auto &c : choix) {
            auto *b = new QPushButton(c.first);
            b->setCheckable(true);
            b->setAutoExclusive(true);
            b->setCursor(Qt::PointingHandCursor);
            b->setChecked(Parametres::langue() == c.second);
            b->setLayoutDirection(Qt::LeftToRight);
            Langue::ignorer(b);
            h->addWidget(b);
            const int code = c.second;
            connect(b, &QPushButton::clicked, this, [this, code] {
                if (code == Parametres::langue()) return;
                Parametres::setLangue(code);
                emit langueChangee();
                confirmer(code == Langue::Arabe ? "Langue : arabe"
                          : code == Langue::Anglais ? "Langue : anglais" : "Langue : français");
            });
        }
    }
    Langue::ignorer(langue);
    langue->setLayoutDirection(Qt::LeftToRight);
    cv->addWidget(ligneChoix("globe", "Langue", "Toute l'application : pages, fenêtres, tableaux, PDF", langue));

    auto *sons = new Bascule(Parametres::sons());
    connect(sons, &QAbstractButton::toggled, this, [this](bool actifs) {
        if (actifs == Parametres::sons()) return;
        Parametres::setSons(actifs);
        if (actifs) Sons::jouer(Sons::Notification);   // petit aperçu du son
        confirmer(actifs ? "Sons activés" : "Sons coupés");
    });
    cv->addWidget(ligneChoix("son", "Sons", "Intro, nouvelles notifications, commandes passées et confirmées", sons));

    auto *sombre = new Bascule(Parametres::sombre());
    connect(sombre, &QAbstractButton::toggled, this, [this](bool actif) {
        if (actif == Parametres::sombre()) return;
        Parametres::setSombre(actif);
        emit themeChange();
        confirmer(actif ? "Mode sombre activé" : "Mode clair activé");
    });
    auto *ligneSombre = ligneChoix("lune", "Mode sombre", "Reposant pour les yeux, sur toute l'application", sombre);
    ligneSombre->setStyleSheet("QFrame#ligneChoix { border-bottom:none; }");
    cv->addWidget(ligneSombre);
    v->addWidget(carte);

    auto *note = new QLabel("Vos préférences sont enregistrées : vous les retrouverez à votre prochaine connexion.");
    note->setObjectName("noteProfil");
    note->setWordWrap(true);
    v->addWidget(note);
    v->addStretch();
    return page;
}

// Onglet « Affichage » : taille de toute l'application (zoom), avec un curseur
QWidget *FenetreProfil::creerPageAffichage()
{
    auto *page = new QWidget;
    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(14);
    v->addWidget(enteteOnglet("Affichage", "La taille de l'application sur cet ordinateur"));

    auto *carte = new QFrame;
    carte->setObjectName("carteCompte");
    auto *cv = new QVBoxLayout(carte);
    cv->setContentsMargins(22, 18, 22, 22);
    cv->setSpacing(4);
    auto *t = new QLabel("Taille de l'application");
    t->setObjectName("titreCarte");
    auto *a = new QLabel("Plus petite ou plus grande selon l'écran. 100 % = taille normale. Aussi : Ctrl +, Ctrl −, Ctrl + molette.");
    a->setObjectName("aideChoix");
    a->setWordWrap(true);
    cv->addWidget(t);
    cv->addWidget(a);
    cv->addSpacing(14);
    cv->addWidget(new CurseurTaille);
    v->addWidget(carte);

    auto *bas = new QHBoxLayout;
    auto *note = new QLabel("La nouvelle taille s'applique tout de suite, sur cet ordinateur seulement.");
    note->setObjectName("noteProfil");
    note->setWordWrap(true);
    auto *normale = new QPushButton("Taille normale");
    normale->setObjectName("tailleNormale");
    normale->setCursor(Qt::PointingHandCursor);
    connect(normale, &QPushButton::clicked, this, [this] {
        Parametres::zoomNormal();
        confirmer("Taille normale : 100 %");
    });
    bas->addWidget(note, 1);
    bas->addWidget(normale);
    v->addLayout(bas);
    v->addStretch();
    return page;
}

void FenetreProfil::majPhoto()
{
#ifdef AVEC_EMPLOYE
    if (m_photo) m_photo->setPixmap(m_profil.trouve
                                        ? EmployeInterface::photoRondeEmploye(m_profil.id, 104, Qt::white, 4)
                                        : avatarInitiales(m_profil.nomComplet(), 104));
#else
    if (m_photo) m_photo->setPixmap(avatarInitiales(m_profil.nomComplet(), 104));
#endif
}

bool FenetreProfil::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::MouseButtonPress) {
        auto *m = static_cast<QMouseEvent *>(e);
        if (m->button() == Qt::LeftButton) {
            m_ecart = m->globalPosition().toPoint() - frameGeometry().topLeft();
            m_tire = true;
            return true;
        }
    } else if (e->type() == QEvent::MouseMove && m_tire) {
        move(static_cast<QMouseEvent *>(e)->globalPosition().toPoint() - m_ecart);
        return true;
    } else if (e->type() == QEvent::MouseButtonRelease) {
        m_tire = false;
    }
    return QDialog::eventFilter(o, e);
}


// =============================================================================
//  arduino/entreestock.cpp
// =============================================================================
// (#include "entreestock.h" : dans ce fichier)
// (#include "produit.h" : dans ce fichier)
#ifdef AVEC_EMPLOYE
#include "pointagerfid.h"   // port du lecteur RFID (à ne pas prendre pour la balance)
#else
namespace PointageRfid { inline bool portReserve(const QString &) { return false; } }   // pas de lecteur RFID
#endif

#include <QSerialPort>
#include <QSerialPortInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QSqlError>
#include <QVariant>
#include <QtMath>
#include <QTimer>

const QStringList EntreeStock::COULEURS = {"ROUGE", "BLEU", "VERT", "JAUNE"};

// Poids d'une pièce proposé pour chaque étiquette (modifiable dans la fenêtre « Balance »)
double EntreeStock::poidsParDefaut(const QString &couleur)
{
    if (couleur == "ROUGE") return 500.0;
    if (couleur == "BLEU") return 250.0;
    return POIDS_DEFAUT;
}

EntreeStock::EntreeStock(QObject *parent)
    : QObject(parent)
    , m_port(new QSerialPort(this))
{
    connect(m_port, &QSerialPort::readyRead, this, &EntreeStock::lire);
    connect(m_port, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError e) {
        if (e == QSerialPort::ResourceError) {      // câble USB débranché
            m_erreur = "Arduino débranché";
            m_port->close();
            emit etatChange(false, m_erreur);
        }
    });
}

EntreeStock::~EntreeStock()
{
    deconnecter();
}

// =============================================================================
//  Liaison série
// =============================================================================
static bool ressembleArduino(const QSerialPortInfo &info)
{
    const QString d = (info.description() + " " + info.manufacturer()).toLower();
    return info.vendorIdentifier() == 0x2341 || info.vendorIdentifier() == 0x2A03   // Arduino
           || info.vendorIdentifier() == 0x1A86                                       // CH340 (clones)
           || d.contains("arduino") || d.contains("ch340") || d.contains("usb-serial");
}

QStringList EntreeStock::portsDisponibles()
{
    QStringList ports;
    for (const QSerialPortInfo &info : QSerialPortInfo::availablePorts()) {
        QString texte = info.portName();
        if (!info.description().isEmpty())
            texte += " (" + info.description() + ")";
        ports << texte;
    }
    return ports;
}

bool EntreeStock::connecter(const QString &port)
{
    deconnecter();
    QString nom = port.section(' ', 0, 0);      // "COM3 (Arduino Uno)" -> "COM3"
    if (nom.isEmpty()) {
        const auto infos = QSerialPortInfo::availablePorts();
        for (const QSerialPortInfo &info : infos)   // (le port du lecteur RFID est laissé de côté)
            if (ressembleArduino(info) && !PointageRfid::portReserve(info.portName())) { nom = info.portName(); break; }
        if (nom.isEmpty() && infos.size() == 1 && !PointageRfid::portReserve(infos.first().portName()))
            nom = infos.first().portName();
    }
    if (nom.isEmpty()) {
        m_erreur = "Aucun Arduino trouvé (câble USB branché ?)";
        emit etatChange(false, m_erreur);
        return false;
    }

    m_port->setPortName(nom);
    m_port->setBaudRate(QSerialPort::Baud9600);
    m_port->setDataBits(QSerialPort::Data8);
    m_port->setParity(QSerialPort::NoParity);
    m_port->setStopBits(QSerialPort::OneStop);
    m_port->setFlowControl(QSerialPort::NoFlowControl);
    if (!m_port->open(QIODevice::ReadWrite)) {
        m_erreur = QString("%1 occupé ou introuvable (fermez le moniteur série de l'IDE Arduino)").arg(nom);
        emit etatChange(false, m_erreur);
        return false;
    }
    m_tampon.clear();
    m_erreur.clear();
    emit etatChange(true, QString("Arduino connecté sur %1").arg(nom));
    // zéro de la balance (plateau vide) : après le redémarrage éventuel de l'Arduino
    QTimer::singleShot(3000, this, [this]() { envoyer("TARE"); });
    return true;
}

void EntreeStock::deconnecter()
{
    if (m_port && m_port->isOpen()) {
        m_port->close();
        emit etatChange(false, "Arduino déconnecté");
    }
}

bool EntreeStock::estConnecte() const
{
    return m_port && m_port->isOpen();
}

QString EntreeStock::port() const
{
    return estConnecte() ? m_port->portName() : QString();
}

void EntreeStock::envoyer(const QString &ligne)
{
    if (estConnecte()) {
        m_port->write((ligne + "\n").toLatin1());
        m_port->flush();
    }
}

// Lit les lignes envoyées par l'Arduino ; seules les lignes « ART:COULEUR;P:poids » sont traitées
void EntreeStock::lire()
{
    m_tampon += m_port->readAll();
    int fin;
    while ((fin = m_tampon.indexOf('\n')) >= 0) {
        const QString ligne = QString::fromLatin1(m_tampon.left(fin)).trimmed();
        m_tampon.remove(0, fin + 1);
        if (ligne.isEmpty())
            continue;
        emit ligneRecue(ligne);
        if (!ligne.startsWith("ART:"))
            continue;                                     // texte de débogage de l'Arduino

        // ART:VERT;P:248
        QString couleur;
        double poids = 0;
        for (const QString &champ : ligne.split(';')) {
            if (champ.startsWith("ART:")) couleur = champ.mid(4).trimmed().toUpper();
            else if (champ.startsWith("P:")) poids = champ.mid(2).trimmed().toDouble();
        }
        const Depot d = traiterDepot(couleur, poids);
        if (!d.ok)
            envoyer(d.idProduit == 0 ? "ERR;ART" : "ERR;POIDS");
        else if (d.paquetComplet)
            envoyer(QString("PACK;%1;%2").arg(d.nomProduit.left(20)).arg(d.stockPaquets));
        else
            envoyer(QString("OK;%1;%2/%3").arg(d.nomProduit.left(20)).arg(d.pieces).arg(d.piecesParPaquet));
    }
}

// =============================================================================
//  Base Oracle
// =============================================================================
bool EntreeStock::preparerBase(QString *erreur)
{
    const QSqlRecord rec = QSqlDatabase::database().record("PRODUIT");
    if (rec.isEmpty()) {
        if (erreur) *erreur = "Table PRODUIT introuvable (base non connectée ?)";
        return false;
    }
    const QList<QPair<QString, QString>> colonnes = {
        {"ETIQUETTE", "VARCHAR2(10)"},
        {"POIDS_PIECE", "NUMBER(7,1) DEFAULT 250"},
        {"PIECES_RECUES", "NUMBER(5) DEFAULT 0"}};
    for (const auto &c : colonnes) {
        if (rec.contains(c.first))
            continue;
        QSqlQuery q;
        if (!q.exec(QString("ALTER TABLE PRODUIT ADD (%1 %2)").arg(c.first, c.second))) {
            if (erreur) *erreur = "Colonne " + c.first + " : " + q.lastError().text();
            return false;
        }
    }
    // L'étiquette NOIR (mal lue par le capteur) a été remplacée par JAUNE : on garde le produit lié
    QSqlQuery q;
    q.exec("UPDATE PRODUIT SET ETIQUETTE = 'JAUNE' WHERE ETIQUETTE = 'NOIR' "
           "AND NOT EXISTS (SELECT 1 FROM PRODUIT WHERE ETIQUETTE = 'JAUNE')");
    return true;
}

QList<EntreeStock::Etiquette> EntreeStock::etiquettes()
{
    QList<Etiquette> liste;
    for (const QString &c : COULEURS) {
        Etiquette e;
        e.couleur = c;
        e.poidsPiece = poidsParDefaut(c);
        liste << e;
    }
    QSqlQuery q;
    if (!q.exec("SELECT ETIQUETTE, ID_PRODUIT, NOM, NVL(POIDS_PIECE, 250), NVL(PIECES_RECUES, 0), "
                "NVL(QUANTITE, 0) FROM PRODUIT WHERE ETIQUETTE IS NOT NULL"))
        return liste;
    while (q.next()) {
        const int i = COULEURS.indexOf(q.value(0).toString().trimmed().toUpper());
        if (i < 0)
            continue;
        Etiquette &e = liste[i];
        e.idProduit = q.value(1).toInt();
        e.nomProduit = q.value(2).toString();
        e.poidsPiece = q.value(3).toDouble();
        e.piecesRecues = q.value(4).toInt();
        e.stockPaquets = q.value(5).toInt();
        Produit p;
        if (p.charger(e.idProduit))
            e.piecesParPaquet = qMax(1, p.totalPieces());
    }
    return liste;
}

// Lie une étiquette à un produit (idProduit = 0 : l'étiquette n'est plus utilisée)
bool EntreeStock::lier(const QString &couleur, int idProduit, double poidsPiece, QString *erreur)
{
    QSqlQuery q;
    q.prepare("UPDATE PRODUIT SET ETIQUETTE = NULL WHERE ETIQUETTE = ?");   // une étiquette = un produit
    q.addBindValue(couleur);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    if (idProduit <= 0)
        return true;
    q.prepare("UPDATE PRODUIT SET ETIQUETTE = ?, POIDS_PIECE = ? WHERE ID_PRODUIT = ?");
    q.addBindValue(couleur);
    q.addBindValue(poidsPiece > 0 ? poidsPiece : poidsParDefaut(couleur));
    q.addBindValue(idProduit);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}

QString EntreeStock::etiquetteDuProduit(int idProduit)
{
    QSqlQuery q;
    q.prepare("SELECT ETIQUETTE FROM PRODUIT WHERE ID_PRODUIT = ?");
    q.addBindValue(idProduit);
    return q.exec() && q.next() ? q.value(0).toString() : QString();
}

// =============================================================================
//  Dépôt d'une pièce sur la balance
// =============================================================================
EntreeStock::Depot EntreeStock::traiterDepot(const QString &couleur, double poids)
{
    Depot d;
    d.date = QDateTime::currentDateTime();
    d.couleur = couleur;
    d.poids = poids;

    auto garder = [this](const Depot &depot) {
        m_journal.prepend(depot);
        while (m_journal.size() > 50)
            m_journal.removeLast();
        emit depotTraite(depot);
        return depot;
    };

    if (!COULEURS.contains(couleur)) {
        d.message = couleur == "AUCUNE" || couleur.isEmpty()
                        ? QString("Pièce de %1 g posée sans étiquette").arg(qRound(poids))
                        : QString("Étiquette %1 non reconnue (%2 g)").arg(couleur).arg(qRound(poids));
        return garder(d);
    }

    QSqlQuery q;
    q.prepare("SELECT ID_PRODUIT, NOM, NVL(POIDS_PIECE, 250), NVL(PIECES_RECUES, 0), NVL(QUANTITE, 0) "
              "FROM PRODUIT WHERE ETIQUETTE = ?");
    q.addBindValue(couleur);
    if (!q.exec() || !q.next()) {
        d.message = QString("Étiquette %1 : aucun produit lié (%2 g)").arg(couleur).arg(qRound(poids));
        return garder(d);
    }
    d.idProduit = q.value(0).toInt();
    d.nomProduit = q.value(1).toString();
    const double attendu = q.value(2).toDouble();
    int pieces = q.value(3).toInt();
    d.stockPaquets = q.value(4).toInt();
    Produit p;
    d.piecesParPaquet = p.charger(d.idProduit) ? qMax(1, p.totalPieces()) : 1;

    if (qAbs(poids - attendu) > attendu * TOLERANCE) {
        d.pieces = pieces;
        d.message = QString("%1 : poids %2 g au lieu de %3 g").arg(d.nomProduit).arg(qRound(poids)).arg(qRound(attendu));
        return garder(d);
    }

    // Pièce acceptée : on la compte ; paquet complet -> +1 paquet dans QUANTITE
    // (le module Produit reporte ce paquet sur la couleur de la photo, voir Produit::lireStocks)
    ++pieces;
    d.ok = true;
    if (pieces >= d.piecesParPaquet) {
        d.paquetComplet = true;
        d.pieces = d.piecesParPaquet;
        q.prepare("UPDATE PRODUIT SET QUANTITE = NVL(QUANTITE, 0) + 1, PIECES_RECUES = 0 WHERE ID_PRODUIT = ?");
        q.addBindValue(d.idProduit);
        d.stockPaquets += 1;
    } else {
        d.pieces = pieces;
        q.prepare("UPDATE PRODUIT SET PIECES_RECUES = ? WHERE ID_PRODUIT = ?");
        q.addBindValue(pieces);
        q.addBindValue(d.idProduit);
    }
    if (!q.exec()) {
        d.ok = false;
        d.paquetComplet = false;
        d.message = "Base : " + q.lastError().text();
        return garder(d);
    }
    d.message = d.paquetComplet
                    ? QString("%1 : paquet complet, stock = %2 paquet(s)").arg(d.nomProduit).arg(d.stockPaquets)
                    : QString("%1 : pièce %2/%3 ajoutée (%4 g)").arg(d.nomProduit).arg(d.pieces)
                          .arg(d.piecesParPaquet).arg(qRound(poids));
    return garder(d);
}


// =============================================================================
//  arduino/entreestockinterface.cpp
// =============================================================================
// =============================================================================
//  Entrée en stock (Arduino) : partie GRAPHIQUE
//    - bouton « Balance » sur la page Produits et dans les Actions rapides des Commandes
//    - fenêtre : connexion à l'Arduino, étiquette -> produit (ROUGE, BLEU, VERT, JAUNE),
//      poids d'une pièce, pièces du paquet en cours, journal des dépôts, essai sans Arduino
//    - après chaque dépôt : pages Produits / Commandes relues, notification (cloche)
//      quand un paquet est complet, avec les commandes en préparation qui attendent ce produit
//  La partie métier (QSerialPort + SQL) est dans entreestock.h / .cpp.
// =============================================================================
// (#include "mainwindow.h" : dans ce fichier)
#include "ui_darsan3a.h"
// (#include "entreestock.h" : dans ce fichier)
// (#include "fenetrearduino.h" : dans ce fichier)
#ifdef AVEC_COMMANDE
// (#include "commande.h" : dans ce fichier)
#endif

#include <QComboBox>
#include <QFont>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlQuery>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>



// Bouton d'une page (Produits, Commandes, Employés) : même style que « Imprimer », pastille d'état à gauche
static const char *STYLE_BOUTON_ARDUINO =
    "QPushButton{background:white;color:#13878A;border:1px solid #DCD2C1;border-radius:10px;"
    "font-family:'DS Manrope';font-size:13px;font-weight:bold;padding:0 14px;}"
    "QPushButton:hover{background:#F3EDE3;border-color:#13878A;}";

static QIcon pastilleEtat(bool connecte)
{
    QPixmap px(QSize(20, 20) * 2);
    px.setDevicePixelRatio(2);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    if (connecte) {
        p.setBrush(QColor(46, 158, 91, 60));
        p.drawEllipse(QPointF(10, 10), 8, 8);
    }
    p.setBrush(connecte ? QColor("#2E9E5B") : QColor("#C9C0B2"));
    p.drawEllipse(QPointF(10, 10), 4.5, 4.5);
    return QIcon(px);
}

// Couleur affichée pour chaque étiquette
static QString codeEtiquette(const QString &couleur)
{
    if (couleur == "ROUGE") return "#D64545";
    if (couleur == "BLEU") return "#2F6FD6";
    if (couleur == "VERT") return "#2E9E5B";
    if (couleur == "JAUNE") return "#D4A017";
    return "#9AA5A6";
}

// Texte du bouton : « ⚖ Balance » + point vert / gris selon la connexion
static void majBoutonBalance(QPushButton *b, bool connecte)
{
    if (!b) return;
    b->setText("  Balance");
    b->setIcon(pastilleEtat(connecte));
    b->setIconSize(QSize(20, 20));
    b->setToolTip(connecte ? "Balance Arduino connectée : étiquettes, poids, journal des dépôts"
                           : "Balance Arduino non connectée : cliquer pour la connecter");
}

void MainWindow::integrerBalanceArduino()
{
    QString erreur;
    if (!EntreeStock::preparerBase(&erreur))
        qWarning("Entree en stock : %s", qPrintable(erreur));

    m_balance = new EntreeStock(this);

    // ---- page Produits : bouton à gauche de « Imprimer » (placé par placerElementsProduits) ----
    m_btnBalanceProd = new QPushButton(ui->pageProduits);
    m_btnBalanceProd->setCursor(Qt::PointingHandCursor);
    m_btnBalanceProd->setStyleSheet(STYLE_BOUTON_ARDUINO);
    m_btnBalanceProd->resize(124, 38);
    m_btnBalanceProd->show();
    connect(m_btnBalanceProd, &QPushButton::clicked, this, &MainWindow::ouvrirBalanceArduino);

    // ---- page Commandes : sous « Exporter » dans les Actions rapides (placé par placerElementsCommandes) ----
    m_btnBalanceCmd = new QPushButton(ui->quickPanel);
    m_btnBalanceCmd->setCursor(Qt::PointingHandCursor);
    m_btnBalanceCmd->setStyleSheet(STYLE_BOUTON_ARDUINO);
    m_btnBalanceCmd->show();
    connect(m_btnBalanceCmd, &QPushButton::clicked, this, &MainWindow::ouvrirBalanceArduino);

    majBoutonBalance(m_btnBalanceProd, false);
    majBoutonBalance(m_btnBalanceCmd, false);
    connect(m_balance, &EntreeStock::etatChange, this, [this](bool connecte, const QString &) {
        majBoutonBalance(m_btnBalanceProd, connecte);
        majBoutonBalance(m_btnBalanceCmd, connecte);
    });
    connect(m_balance, &EntreeStock::depotTraite, this, &MainWindow::apresDepotArduino);

    placerElementsProduits();
#ifdef AVEC_COMMANDE
    placerElementsCommandes();
#endif

    // connexion automatique (silencieuse) un peu après l'ouverture de la fenêtre
    QTimer::singleShot(1500, this, [this]() { m_balance->connecter(); });
}

// Après chaque dépôt : les pages sont relues ; paquet complet -> notification + commandes qui l'attendent
void MainWindow::apresDepotArduino(const EntreeStock::Depot &d)
{
    if (d.ok && moduleActif(ui->pageProduits) && !m_pageForm)
        afficherProduits();
#ifdef AVEC_COMMANDE
    if (d.paquetComplet && moduleActif(ui->pageCommandes))
        afficherCommandes();

    if (!d.paquetComplet || !m_centreNotifs)
        return;

    // Module Commandes : commandes en préparation qui contiennent ce produit
    QStringList enAttente;
    QSqlQuery q;
    q.prepare("SELECT DISTINCT m.ID FROM COMMANDE m JOIN CONTENIR c ON c.ID_COMMANDE = m.ID "
              "WHERE c.ID_PRODUIT = ? AND m.STATUT = 'Préparation' ORDER BY m.ID");
    q.addBindValue(d.idProduit);
    if (q.exec())
        while (q.next())
            enAttente << q.value(0).toString();

    NotificationApp n;
    n.cle = QString("entree-stock-%1-%2").arg(d.idProduit).arg(d.date.toMSecsSinceEpoch());
    n.categorie = "stock";
    n.titre = "Paquet ajouté au stock : " + d.nomProduit;
    n.message = QString("Étiquette %1 · %2 pièce(s) pesée(s) · stock : %3 paquet(s)")
                    .arg(d.couleur).arg(d.piecesParPaquet).arg(d.stockPaquets);
    if (!enAttente.isEmpty())
        n.message += QString(" · en préparation : %1").arg(enAttente.join(", "));
    n.module = enAttente.isEmpty() ? "produits" : "commandes";
    n.cible = enAttente.isEmpty() ? QString::number(d.idProduit) : enAttente.first();
    n.date = d.date;
    m_centreNotifs->ajouter(n);
#endif
}

// =============================================================================
//  Fenêtre « Balance Arduino »
// =============================================================================
void MainWindow::ouvrirBalanceArduino()
{
    QDialog fenetre(this);
    fenetre.setWindowTitle("Entrée en stock : balance Arduino");
    const FenetreArduino::Cadre cadre = FenetreArduino::construire(
        fenetre, "balance", "Entrée en stock", "Balance + capteur de couleur (Arduino)",
        "Passez l'étiquette de couleur devant le capteur, puis posez la pièce sur la balance.\n\n"
        "Bonne étiquette + bon poids : la pièce est comptée. Paquet complet : +1 paquet en stock.",
        QSize(1120, 740));
    auto *racine = cadre.contenu;
    auto *etat = cadre.etat;
    auto *comboPort = cadre.port;
    auto *btnConnecter = cadre.connecter;
    racine->addWidget(FenetreArduino::entete("Étiquettes de couleur",
                                             "Chaque couleur correspond à un produit et au poids d'une pièce"));

    auto majConnexion = [=]() {
        const bool c = m_balance->estConnecte();
        etat->setText(c ? QString("<b style='color:#9BE7B5'>●</b> Arduino connecté sur <b>%1</b>").arg(m_balance->port())
                        : QString("<b style='color:#FFB38A'>●</b> Non connecté %1")
                              .arg(m_balance->derniereErreur().isEmpty() ? "" : "· " + m_balance->derniereErreur()));
        btnConnecter->setText(c ? "Déconnecter" : "Connecter");
        comboPort->setEnabled(!c);
        if (!c) {
            const QString avant = comboPort->currentText();
            comboPort->clear();
            comboPort->addItem("Détection automatique");
            comboPort->addItems(EntreeStock::portsDisponibles());
            const int i = comboPort->findText(avant);
            if (i >= 0) comboPort->setCurrentIndex(i);
        }
    };
    connect(btnConnecter, &QPushButton::clicked, &fenetre, [=]() {
        if (m_balance->estConnecte())
            m_balance->deconnecter();
        else
            m_balance->connecter(comboPort->currentIndex() > 0 ? comboPort->currentText() : QString());
        majConnexion();
    });
    connect(m_balance, &EntreeStock::etatChange, &fenetre, [=](bool, const QString &) { majConnexion(); });
    majConnexion();

    // ---------- Étiquettes : couleur -> produit + poids d'une pièce ----------
    auto *carteEtiquettes = new QFrame;
    carteEtiquettes->setObjectName("carte");
    auto *grille = new QGridLayout(carteEtiquettes);
    grille->setContentsMargins(20, 16, 20, 16);
    grille->setHorizontalSpacing(16);
    grille->setVerticalSpacing(10);
    const QStringList entetes = {"Étiquette", "Produit lié", "Poids d'une pièce", "Paquet en cours", "Stock"};
    for (int c = 0; c < entetes.size(); ++c) {
        auto *l = new QLabel(entetes[c].toUpper());
        l->setObjectName("enteteGrille");
        grille->addWidget(l, 0, c);
    }

    const QList<Produit> produits = Produit::lister();
    QList<QComboBox *> combos;
    QList<QDoubleSpinBox *> poids;
    QList<QLabel *> enCours, stocks;
    for (int i = 0; i < EntreeStock::COULEURS.size(); ++i) {
        const QString couleur = EntreeStock::COULEURS[i];
        auto *pastille = new QLabel(couleur);
        pastille->setAlignment(Qt::AlignCenter);
        pastille->setFixedSize(84, 26);
        pastille->setStyleSheet(QString("background:%1;color:white;border-radius:13px;font-weight:bold;")
                                    .arg(codeEtiquette(couleur)));
        auto *combo = new QComboBox;
        combo->addItem("— aucun produit —", 0);
        for (const Produit &p : produits)
            combo->addItem(QString("PRD-%1 · %2").arg(p.id(), 4, 10, QChar('0')).arg(p.nom()), p.id());
        combo->setMinimumWidth(260);
        auto *spin = new QDoubleSpinBox;
        spin->setRange(10, 20000);
        spin->setDecimals(0);
        spin->setSuffix(" g");
        spin->setValue(EntreeStock::poidsParDefaut(couleur));   // ROUGE 500 g, BLEU 250 g...
        auto *lEnCours = new QLabel("—");
        auto *lStock = new QLabel("—");
        grille->addWidget(pastille, i + 1, 0);
        grille->addWidget(combo, i + 1, 1);
        grille->addWidget(spin, i + 1, 2);
        grille->addWidget(lEnCours, i + 1, 3);
        grille->addWidget(lStock, i + 1, 4);
        combos << combo; poids << spin; enCours << lEnCours; stocks << lStock;
    }
    racine->addWidget(carteEtiquettes);

    // relit les étiquettes dans la base (après un enregistrement ou un dépôt)
    auto relire = [=](bool aussiChoix) {
        const QList<EntreeStock::Etiquette> liste = EntreeStock::etiquettes();
        for (int i = 0; i < liste.size(); ++i) {
            const EntreeStock::Etiquette &e = liste[i];
            if (aussiChoix) {
                const int idx = combos[i]->findData(e.idProduit);
                combos[i]->setCurrentIndex(idx >= 0 ? idx : 0);
                poids[i]->setValue(e.poidsPiece);
            }
            enCours[i]->setText(e.idProduit ? QString("%1 / %2 pièce(s)").arg(e.piecesRecues).arg(e.piecesParPaquet)
                                            : "—");
            stocks[i]->setText(e.idProduit ? QString("%1 paquet(s)").arg(e.stockPaquets) : "—");
        }
    };
    relire(true);

    // ---------- Journal + essai sans Arduino ----------
    auto *journal = new QListWidget;
    journal->setMinimumHeight(120);
    auto ajouterAuJournal = [=](const EntreeStock::Depot &d) {
        const QString icone = !d.ok ? "✕" : (d.paquetComplet ? "■" : "✓");
        auto *item = new QListWidgetItem(QString("%1  %2   %3").arg(d.date.toString("HH:mm:ss"), icone, d.message));
        item->setForeground(QColor(!d.ok ? "#C0392B" : (d.paquetComplet ? "#13878A" : "#3F7A58")));
        journal->insertItem(0, item);
    };
    for (int i = m_balance->journal().size() - 1; i >= 0; --i)
        ajouterAuJournal(m_balance->journal()[i]);
    connect(m_balance, &EntreeStock::depotTraite, &fenetre, [=](const EntreeStock::Depot &d) {
        ajouterAuJournal(d);
        relire(false);
    });
    // Ce que dit l'Arduino (en gris) : étiquette vue, zéro fait, balance muette...
    connect(m_balance, &EntreeStock::ligneRecue, &fenetre, [=](const QString &ligne) {
        if (ligne.startsWith("ART:") || ligne.startsWith(">>>"))
            return;                                   // déjà affiché comme dépôt
        if (!(ligne.startsWith("Etiquette vue") || ligne.startsWith("[ERR]") || ligne.startsWith("Tare")
              || ligne.startsWith("Balance") || ligne.startsWith("Panier") || ligne.startsWith("Pret")
              || ligne.startsWith("=====")))
            return;
        auto *item = new QListWidgetItem(QString("%1  ·  Arduino : %2")
                                             .arg(QTime::currentTime().toString("HH:mm:ss"), ligne));
        item->setForeground(QColor(ligne.startsWith("[ERR]") ? "#C0392B" : "#8C918A"));
        journal->insertItem(0, item);
        while (journal->count() > 200)
            delete journal->takeItem(journal->count() - 1);
    });
    racine->addWidget(FenetreArduino::section("Derniers dépôts"));
    racine->addWidget(journal, 1);

    auto *ligneEssai = new QHBoxLayout;
    ligneEssai->setSpacing(8);
    auto *comboEssai = new QComboBox;
    comboEssai->addItems(EntreeStock::COULEURS);
    comboEssai->addItem("INCONNUE");
    comboEssai->setFixedWidth(130);
    auto *spinEssai = new QDoubleSpinBox;
    spinEssai->setRange(0, 20000);
    spinEssai->setDecimals(0);
    spinEssai->setSuffix(" g");
    spinEssai->setFixedWidth(124);
    spinEssai->setValue(EntreeStock::poidsParDefaut(comboEssai->currentText()));
    connect(comboEssai, &QComboBox::currentTextChanged, &fenetre, [=](const QString &c) {
        spinEssai->setValue(EntreeStock::poidsParDefaut(c));
    });
    auto *btnEssai = new QPushButton("Simuler un dépôt");
    btnEssai->setToolTip("Essai sans Arduino : fait comme si cette étiquette et ce poids avaient été lus");
    ligneEssai->addWidget(new QLabel("Essai :"));
    ligneEssai->addWidget(comboEssai);
    ligneEssai->addWidget(spinEssai);
    ligneEssai->addWidget(btnEssai);
    ligneEssai->addStretch();
    connect(btnEssai, &QPushButton::clicked, &fenetre, [=]() {
        m_balance->traiterDepot(comboEssai->currentText(), spinEssai->value());
    });

    // ---------- Boutons ----------
    auto *ligneBas = ligneEssai;   // l'essai à gauche, « Enregistrer » à droite
    racine->addLayout(ligneBas);
    auto *btnEnregistrer = new QPushButton("Enregistrer les étiquettes");
    btnEnregistrer->setObjectName("principal");
    btnEnregistrer->setMinimumWidth(236);
    ligneBas->addStretch();
    ligneBas->addWidget(btnEnregistrer);
    connect(btnEnregistrer, &QPushButton::clicked, &fenetre, [=, &fenetre]() {
        // un produit ne peut avoir qu'une seule étiquette
        QMap<int, QString> dejaPris;
        for (int i = 0; i < combos.size(); ++i) {
            const int id = combos[i]->currentData().toInt();
            if (id == 0) continue;
            if (dejaPris.contains(id)) {
                QMessageBox::warning(&fenetre, "Étiquettes",
                                     QString("Le même produit est lié à %1 et à %2 : une étiquette par produit.")
                                         .arg(dejaPris[id], EntreeStock::COULEURS[i]));
                return;
            }
            dejaPris[id] = EntreeStock::COULEURS[i];
        }
        QString erreur;
        if (!EntreeStock::preparerBase(&erreur)) {
            QMessageBox::warning(&fenetre, "Étiquettes", "Base : " + erreur);
            return;
        }
        for (int i = 0; i < combos.size(); ++i)
            if (!EntreeStock::lier(EntreeStock::COULEURS[i], combos[i]->currentData().toInt(), poids[i]->value(),
                                   &erreur)) {
                QMessageBox::warning(&fenetre, "Étiquettes", "Base : " + erreur);
                return;
            }
        relire(true);
        QMessageBox::information(&fenetre, "Étiquettes", "Étiquettes enregistrées.");
    });

    fenetre.exec();
}


// =============================================================================
//  design/animations.cpp
// =============================================================================
namespace fichier_design_animations_cpp {}
using namespace fichier_design_animations_cpp;
#include <QHash>
// (#include "animations.h" : dans ce fichier)
#include <cmath>
#include <QMouseEvent>
// (#include "design.h" : dans ce fichier)
// (#include "langue.h" : dans ce fichier)
// (#include "parametres.h" : dans ce fichier)

#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QVariantAnimation>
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
    m_minuteur.setInterval(16);
    // rapidité : rien à redessiner quand la fenêtre est réduite dans la barre des tâches
    connect(&m_minuteur, &QTimer::timeout, this, [this] { if (!window()->isMinimized()) update(); });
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
//  BAS DE LA SIDEBAR : bobine qui tourne, fil qui ondule, vague orange qui respire, vagues
// =============================================================================
VagueSidebar::VagueSidebar(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_minuteur.setInterval(33);
    // rapidité : rien à redessiner quand la fenêtre est réduite dans la barre des tâches
    // rapidité : seule la bande de la vague bouge, le slogan au-dessus n'est pas redessiné
    connect(&m_minuteur, &QTimer::timeout, this, [this] {
        if (!window()->isMinimized()) update(QRect(0, height() - 92 - 30, width(), 130));
    });
    m_horloge.start();
}

void VagueSidebar::showEvent(QShowEvent *) { m_minuteur.start(); }
void VagueSidebar::hideEvent(QHideEvent *) { m_minuteur.stop(); }

void VagueSidebar::paintEvent(QPaintEvent *)
{
    // Bas de la sidebar : le slogan de la carte de visite, puis la vague sombre et son fil orange
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    const double t = m_horloge.elapsed() / 1000.0;
    const double W = width(), H = height();
    const double crete = H - 92;   // hauteur moyenne de la vague

    // slogan (arabe, Lemonada) et sa traduction discrète
    const QString slogan = QString::fromUtf8("الصنعة عليك، والباقي علينا");
    static QHash<int, int> tailles;   // rapidité : la taille du slogan ne se calcule qu'une fois par largeur
    if (!tailles.contains(int(W))) {
        QFont essai(ARABE);
        int px = 14;
        essai.setPixelSize(px);
        while (px > 8 && QFontMetricsF(essai).horizontalAdvance(slogan) > W - 26) essai.setPixelSize(--px);
        tailles.insert(int(W), px);
    }
    QFont ar(ARABE);
    ar.setPixelSize(tailles.value(int(W)));
    p.setFont(ar);
    p.setPen(alpha(PECHE, 0.95));
    p.drawText(QRectF(0, crete - 58, W, 24), Qt::AlignCenter, slogan);

    // vague : surface plus sombre + fil orange sur la crête (comme le bas de la carte)
    auto y = [&](double x, double dephasage, double amp) {
        return crete + amp * qSin(x / W * 2 * M_PI * 0.9 + t * 0.55 + dephasage)
               + amp * 0.45 * qSin(x / W * 2 * M_PI * 1.7 - t * 0.35);
    };
    QPainterPath vague(QPointF(0, H));
    for (double x = 0; x <= W + 4; x += 4) vague.lineTo(x, y(x, 0, 9));
    vague.lineTo(W + 4, H);
    vague.closeSubpath();
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#0D5F63"));
    p.drawPath(vague);
    QPainterPath fil;
    for (double x = -2; x <= W + 4; x += 3) {
        const QPointF pt(x, y(x, 0, 9) - 3.5);
        if (x <= -2) fil.moveTo(pt); else fil.lineTo(pt);
    }
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(ORANGE, 2.2, Qt::SolidLine, Qt::RoundCap));
    p.drawPath(fil);
    // petite étoile qui suit le fil
    const double xe = W * 0.5 + W * 0.32 * qSin(t * 0.4);
    etoile(p, QPointF(xe, y(xe, 0, 9) + 30), 6, alpha(MENTHE, 0.35), 1.0);
}

// =============================================================================
//  PASTILLE DU MODULE ACTIF : glisse d'un bouton à l'autre (le bord avant part en premier)
// =============================================================================
IndicateurMenu::IndicateurMenu(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(420);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        const double x = v.toDouble();
        const bool descend = m_arrivee.top() > m_depart.top();
        const double avant = sortieQuartique(x), arriere = entreeSortie(x);
        const double haut = m_depart.top() + (m_arrivee.top() - m_depart.top()) * (descend ? arriere : avant);
        const double bas = m_depart.bottom() + (m_arrivee.bottom() - m_depart.bottom()) * (descend ? avant : arriere);
        setGeometry(QRect(m_arrivee.left(), qRound(haut), m_arrivee.width(), qMax(10, qRound(bas - haut))));
    });
}

// la pastille déborde du bouton : jusqu'au bord droit de la sidebar (elle rejoint la page) et de
// RAYON_ONGLET au-dessus et au-dessous pour les deux coins arrondis « à l'envers »
static const int RAYON_ONGLET = 16;
static QRect zoneOnglet(const QWidget *bouton)
{
    const QRect b = bouton->geometry();
    const int droite = bouton->parentWidget() ? bouton->parentWidget()->width() : b.right() + 10;
    return QRect(b.left(), b.top() - RAYON_ONGLET, droite - b.left(), b.height() + 2 * RAYON_ONGLET);
}

void IndicateurMenu::allerA(const QWidget *bouton, bool anime)
{
    if (!bouton) return;
    m_arrivee = zoneOnglet(bouton);
    show();
    if (!anime || !isVisible() || geometry().height() < 10) {
        m_anim->stop();
        setGeometry(m_arrivee);
        return;
    }
    m_depart = geometry();
    m_anim->stop();
    m_anim->start();
}

void IndicateurMenu::paintEvent(QPaintEvent *)
{
    // STYLE LIQUIDE : le module actif est un onglet couleur de la page, qui sort de la page et
    // entre dans la sidebar ; pendant le glissement il s'étire comme une goutte (bord avant en premier)
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double W = width(), H = height(), R = RAYON_ONGLET;
    const double hCorps = H - 2 * R;                       // hauteur du bouton (plus grande en route)
    const double etire = qBound(0.0, (hCorps - 40.0) / 120.0, 1.0);
    const double creux = 6 * etire;                        // la goutte s'amincit au milieu quand elle s'étire
    QPainterPath onglet;
    const double r = qMin(14.0, hCorps / 2);
    onglet.moveTo(W + 1, 0);
    onglet.quadTo(W - R, 0, W - R, R);                    // coin à l'envers en haut
    onglet.lineTo(r + 4, R);
    onglet.quadTo(4, R, 4, R + r);
    onglet.cubicTo(4 + creux, R + hCorps * 0.35, 4 + creux, R + hCorps * 0.65, 4, H - R - r);
    onglet.quadTo(4, H - R, r + 4, H - R);
    onglet.lineTo(W - R, H - R);
    onglet.quadTo(W - R, H, W + 1, H);                    // coin à l'envers en bas
    onglet.closeSubpath();
    const QColor page = ModeSombre::actif() ? ModeSombre::fond(QColor("#FAF6EF")) : QColor("#FAF6EF");
    p.setPen(Qt::NoPen);
    p.setBrush(page);
    p.drawPath(onglet);
    // fil orange à gauche de l'onglet (comme le fil de la carte de visite)
    p.setPen(QPen(ORANGE, 3, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(12, R + hCorps * 0.28), QPointF(12, H - R - hCorps * 0.28));
}

// =============================================================================
//  BORD LIQUIDE DE LA SIDEBAR : la page entre dans la sidebar en ondulant doucement,
//  soulignée d'un fil orange (le bord courbe de la carte de visite)
// =============================================================================
BordSidebar::BordSidebar(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_horloge.start();
    m_minuteur.setInterval(50);
    connect(&m_minuteur, &QTimer::timeout, this, [this] {
        if (window()->isMinimized() || !isVisible()) return;
        update();
    });
}

void BordSidebar::showEvent(QShowEvent *) { m_minuteur.start(); }
void BordSidebar::hideEvent(QHideEvent *) { m_minuteur.stop(); }

void BordSidebar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double W = width(), H = height(), t = m_horloge.elapsed() / 1000.0;
    auto x = [&](double y) {
        const double u = y / H;
        return W - 7 - 6 * qSin(M_PI * u) - 3.2 * qSin(2.6 * M_PI * u + t * 0.8) - 1.6 * qSin(6.0 * M_PI * u - t * 0.6);
    };
    QPainterPath creme(QPointF(W + 2, -2));
    QPainterPath fil;
    for (double y = -2; y <= H + 6; y += 6) {
        creme.lineTo(x(y), y);
        if (y <= -2) fil.moveTo(x(y) - 2.5, y); else fil.lineTo(x(y) - 2.5, y);
    }
    creme.lineTo(W + 2, H + 6);
    creme.closeSubpath();
    const QColor page = ModeSombre::actif() ? ModeSombre::fond(QColor("#FAF6EF")) : QColor("#FAF6EF");
    p.setPen(Qt::NoPen);
    p.setBrush(page);
    p.drawPath(creme);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(ORANGE, 2.2, Qt::SolidLine, Qt::RoundCap));
    p.drawPath(fil);
}

// =============================================================================
//  CHANGEMENT DE MODULE : un fil orange traverse la page, l'ancienne page s'efface derrière lui
// =============================================================================
namespace fichier_design_animations_cpp {
// STYLE LIQUIDE : un panneau pétrole coule sur la page (bord avant d'abord, l'arrière suit),
// l'ancienne page disparaît sous lui et la nouvelle apparaît derrière lui
const double DUREE_TRANSITION = 0.72;
double lisseTransition(double x)
{
    x = qBound(0.0, x, 1.0);
    return x < 0.5 ? 4 * x * x * x : 1 - qPow(-2 * x + 2, 3) / 2;
}
QPainterPath bordLiquide(double x0, double H, double houle, double t, double cote)
{
    QPainterPath c(QPointF(x0 + houle * qSin(cote + t * 9.0), -6));
    for (double y = 0; y <= H + 10; y += 8) {
        const double u = y / H;
        c.lineTo(x0 + houle * qSin(2.2 * M_PI * u + t * 9.0 + cote) + houle * 0.35 * qSin(5.0 * M_PI * u - t * 6.0)
                     + cote * 0.0, y);
    }
    return c;
}
}

TransitionModule::TransitionModule(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    // rapidité : la transition est opaque (ancienne + nouvelle page en images) : la vraie page, avec tous ses
    // tableaux et cartes, n'est pas redessinée à chaque image de l'animation (c'était le plus lent sous Windows)
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_minuteur.setTimerType(Qt::PreciseTimer);
    m_minuteur.setInterval(16);
    connect(&m_minuteur, &QTimer::timeout, this, [this] {
        if (!m_horloge.isValid()) {   // la nouvelle page a fini de se charger : une photo, une seule fois
            if (m_source) m_nouvelle = m_source->grab();   // la transition n'est pas dans la photo (widget voisin)
            m_horloge.start();
        }
        if (m_horloge.elapsed() / 1000.0 >= DUREE_TRANSITION) {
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
    p.setRenderHint(QPainter::Antialiasing);
    const double t = m_horloge.isValid() ? m_horloge.elapsed() / 1000.0 : 0.0;
    const double W = width(), H = height(), x = t / DUREE_TRANSITION;
    const double avant = lisseTransition(x / 0.7), arriere = lisseTransition((x - 0.3) / 0.7);
    const double marge = 90;
    const double xAvant = -marge + (W + 2 * marge) * avant, xArriere = -marge + (W + 2 * marge) * arriere;
    const double houle = 10 + 34 * qMax(0.0, avant - arriere);
    const QPainterPath bAvant = bordLiquide(xAvant, H, houle, t, 0.0);
    const QPainterPath bArriere = bordLiquide(xArriere, H, houle * 0.8, t, 2.1);

    // la nouvelle page (photo) dessous ; tant qu'elle n'est pas prête, l'ancienne couvre tout
    if (!m_nouvelle.isNull()) p.drawPixmap(0, 0, m_nouvelle);
    else p.drawPixmap(0, 0, m_ancienne);

    // l'ancienne page, devant le panneau
    QPainterPath reste = bAvant;
    reste.lineTo(W + 6, H + 10);
    reste.lineTo(W + 6, -6);
    reste.closeSubpath();
    p.save();
    p.setClipPath(reste);
    p.drawPixmap(0, 0, m_ancienne);
    p.restore();

    // le panneau liquide entre les deux bords : pétrole, motif d'étoiles, fil orange des deux côtés
    QPainterPath panneau = bArriere;
    panneau.connectPath(bAvant.toReversed());
    panneau.closeSubpath();
    QLinearGradient degrade(0, 0, W, H);
    degrade.setColorAt(0, QColor("#1A9896"));
    degrade.setColorAt(1, QColor("#0F6F74"));
    p.fillPath(panneau, degrade);
    p.save();
    p.setClipPath(panneau);
    Design::motifEtoiles(p, QRectF(rect()), QColor(196, 236, 226, 26), 76, 1.0);
    p.restore();
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(ORANGE, 3, Qt::SolidLine, Qt::RoundCap));
    p.drawPath(bAvant);
    p.drawPath(bArriere);
}

// =============================================================================
//  RIDEAU : connexion / déconnexion
// =============================================================================
namespace fichier_design_animations_cpp {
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
namespace fichier_design_animations_cpp {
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


// #############################################################################
//  CAMION DE COMMANDE (« Buy now » qui part en camion de livraison)
// #############################################################################
namespace fichier_design_animations_cpp {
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

