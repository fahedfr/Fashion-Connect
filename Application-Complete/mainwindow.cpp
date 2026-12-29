#include "mainwindow.h"
#include "design.h"
#include "boutonplus.h"   // bouton « + » de la barre du haut
#include "confirmation.h"
#include "droits.h"       // module Paramètres : droits d'accès selon le poste
#include <QFontMetrics>
#ifdef AVEC_INTRO
#include "intro.h"        // module Intro : animation de fermeture
#endif
#include <QCloseEvent>
#include "ui_mainwindow.h"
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
#include "commande.h"
#endif
#include "produit.h"
#include "produitinterface.h"
#include "langue.h"             // module Langue : français / arabe
#ifdef AVEC_AIDE
#include "aideinterface.h"      // module Aide : Darsan3aa chat bot
#endif
#include "animations.h"         // module Design : animations communes
#include "parametresinterface.h" // module Paramètres : profil, langue, sons, mode sombre

#include <climits>
#include <memory>
#include <algorithm>

#include <QApplication>
#include <QMouseEvent>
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
#include <QTableView>
#include <QListView>
#include <QAbstractItemView>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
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
#include <QPropertyAnimation>
#include "navhaut.h"
#include "rechercheelastique.h"
#include "confirmation.h"
#include <QToolTip>
#include <QCoreApplication>
#include "palettecommandes.h"
#include <QShortcut>   // v45 : navigation du haut, bouton du thème

// =============================================================================
// CONSTRUCTEUR / DESTRUCTEUR (commun)
// =============================================================================

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setMinimumSize(1140, 700);   // en dessous, les éléments se chevaucheraient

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

#ifdef AVEC_AIDE
    initialiserAide();         // module Aide : bouton « Aide » + chatbot
#endif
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
    // v50 : préparé UNE seule fois (avant : à chaque redimensionnement -> plusieurs raccourcis Ctrl + K
    // identiques, que Qt n'exécute jamais car ambigus)
    if (!property("raccourcisPrets").toBool()) {
    setProperty("raccourcisPrets", true);
    // v49 : Ctrl + K = palette de commandes (modules + actions)
    {
        auto *raccourci = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_K), this);
        connect(raccourci, &QShortcut::activated, this, [this] {
            if (ui->stackApp->currentWidget() != ui->pageApp) return;   // pas sur la page de connexion
            const QHash<QPushButton *, QString> noms = {
                {ui->btnAccueil, "Accueil"}, {ui->btnEmployes, Droits::admin() ? "Employés" : "Planning"},
                {ui->btnProduits, "Produits"}, {ui->btnCommandes, "Commandes"}, {ui->btnClients, "Clients"},
                {ui->btnFournisseurs, "Fournisseurs"}, {ui->btnEquipements, "Équipements"}};
            QList<PaletteCommandes::Commande> l;
            for (QPushButton *b : m_boutonsNav) {
                if (!modulePermis(b)) continue;
                l << PaletteCommandes::Commande{noms.value(b), "Module", "aller ouvrir page", [b] { if (b) b->click(); }};
            }
            for (const ActionPlus &a : actionsPlus())      // « Nouveau produit »... comme le bouton « + »
                l << PaletteCommandes::Commande{a.texte, "Action", "creer ajouter plus nouveau nouvelle", a.action};
            l << PaletteCommandes::Commande{"Changer de thème (clair / sombre)", "Action", "mode nuit sombre clair theme",
                                            [this] { basculerTheme(); }};
            l << PaletteCommandes::Commande{"Notifications", "Action", "cloche alertes", [this] { afficherNotificationsCmd(); }};
            l << PaletteCommandes::Commande{"Rechercher dans le module", "Action", "recherche chercher",
                                            [this] { ui->topSearch->setFocus(); }};
            l << PaletteCommandes::Commande{"Se déconnecter", "Action", "deconnexion quitter sortir", [this] { deconnecter(); }};
            PaletteCommandes::ouvrir(this, l);
        });
    }
    }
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

    // Application (v45) : barre du haut sur toute la largeur (marque + modules + boutons), puis les modules.
    // La sidebar verticale est remplacée par la pilule des modules en haut à gauche (design/navhaut.cpp).
    const int HH = HAUTEUR_BARRE;
    ui->sidebar->hide();
    if (m_nav) m_nav->setGeometry(0, 0, L, HH);
    // boutons de droite, placés de droite à gauche : Déconnexion, profil, cloche, Aide, thème, « + », recherche
    int x = L - 18;
    auto placer = [&](QWidget *w) {
        if (!w) return;
        x -= w->width();
        w->move(x, (HH - w->height()) / 2);
        x -= 10;
    };
    placer(m_btnDeconnexion);
    placer(ui->profilFrame);
    placer(ui->btnNotifications);
    ui->badgeNotif->move(ui->btnNotifications->x() + 26, ui->btnNotifications->y() - 2);
    placer(m_btnAide);
    placer(m_btnTheme);
    placer(m_btnPlus);
    // recherche : compacte (comme dans la vidéo), à gauche des boutons ronds
    const int lRecherche = L >= 1500 ? 220 : 190;   // v48 : place gardée pour la recherche ouverte
    x -= lRecherche;
    const int xDroite = x;
    if (m_recherche) m_recherche->placer(x + lRecherche, (HH - 38) / 2, lRecherche);
    else ui->topSearch->setGeometry(x, (HH - 38) / 2, lRecherche, 38);
    // topBar : toute la barre (fond transparent), au-dessus de la pilule ; seule sa partie droite capte la souris
    ui->topBar->setGeometry(0, 0, L, HH);
    ui->topBar->setMask(QRegion(xDroite - 6, 0, L, HH));
    if (m_nav) m_nav->setZone(m_nav->finMarque() + 12, xDroite - 16 - (m_nav->finMarque() + 12));

    if (m_panneauAide) m_panneauAide->placer(QRect(0, HH, L, H - HH));
    // bandeau des métiers (module Design) entre la barre du haut et les modules
    // (pas sur l'Accueil, qui a déjà son ruban de mots)
    const bool bandeauVisible = m_bandeau && !moduleActif(ui->pageAccueil);
    const int hb = bandeauVisible ? 42 : 0;
    if (m_bandeau) {
        m_bandeau->setGeometry(0, HH, L, 42);
        m_bandeau->setVisible(bandeauVisible);
    }
    ui->fondPage->setGeometry(0, HH + hb, L, H - HH - hb);
    ui->stackModules->setGeometry(0, HH + hb, L, H - HH - hb);
    ui->bgFondAcc->setGeometry(0, 0, L, H - HH - hb);   // fond de l'accueil sur toute la page
    if (m_rideau) m_rideau->setGeometry(ui->centralwidget->rect());
    if (m_voileTheme && m_voileTheme->isVisible()) m_voileTheme->setGeometry(ui->centralwidget->rect());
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
    if (!Droits::peut(cleModule(bouton), Droits::Voir)) return;   // module fermé à ce poste
    // module Design : l'ancienne page s'efface derrière un fil qui traverse l'écran
    QWidget *ancienne = ui->stackModules->currentWidget();
    if (m_transition && isVisible() && ancienne && ancienne != page && ui->stackApp->currentWidget() == ui->pageApp)
        m_transition->lancer(TransitionModule::photo(ui->stackModules), ui->stackModules->geometry(), ui->stackModules);
    const bool etaitAccueil = ancienne == ui->pageAccueil;

    if (m_boutonActif)
        m_boutonActif->setChecked(false);
    m_boutonActif = bouton;
    bouton->setChecked(true);
    ui->stackModules->setCurrentWidget(page);
    if (m_nav) m_nav->activer(m_boutonsNav.indexOf(bouton), isVisible());   // la pastille glisse jusqu'au module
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
        if (m_recherche) m_recherche->vider();
    }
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

namespace {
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
namespace {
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

// le motif du fond (icons/fond.png, 1090 x 762) n'est plus ÉTIRÉ quand la fenêtre est plus large :
// il est agrandi en gardant ses proportions (et recadré au centre). Mis en cache : calculé une fois par taille.
class FondSansEtirement : public QObject
{
public:
    explicit FondSansEtirement(QLabel *l) : QObject(l) { l->installEventFilter(this); }
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() != QEvent::Paint) return false;
        auto *l = static_cast<QLabel *>(o);
        const QPixmap src = l->pixmap();
        if (src.isNull()) return false;
        const QSize taille = l->size() * l->devicePixelRatioF();
        if (m_cle != src.cacheKey() || m_cache.size() != taille) {
            const QPixmap grand = src.scaled(taille, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            m_cache = grand.copy((grand.width() - taille.width()) / 2, (grand.height() - taille.height()) / 2,
                                 taille.width(), taille.height());
            m_cache.setDevicePixelRatio(l->devicePixelRatioF());
            m_cle = src.cacheKey();
        }
        QPainter p(l);
        p.drawPixmap(0, 0, m_cache);
        return true;
    }
private:
    QPixmap m_cache;
    qint64 m_cle = 0;
};

void MainWindow::initialiserProfil()
{
    new FondSansEtirement(ui->fondPage);
    new FondSansEtirement(ui->bgFondAcc);

    // un clic sur le compte (photo + prénom) ouvre « Mon profil »
    ui->profilFrame->setCursor(Qt::PointingHandCursor);
    ui->profilFrame->setToolTip("Mon profil et mes paramètres (langue, sons, mode sombre)");
    ui->profilFrame->setAttribute(Qt::WA_Hover);
    ui->profilFrame->setStyleSheet("QFrame#profilFrame{background:#FAF6EF;border:1px solid #EAE2D5;border-radius:20px;}"
                                   "QFrame#profilFrame:hover{background:#C4ECE2;border-color:#13878A;}"
                                   "QLabel#labelNomCompte{color:#16363A;background:transparent;border:none;}");
    for (QWidget *enfant : {static_cast<QWidget *>(ui->iconCompte), static_cast<QWidget *>(ui->labelNomCompte),
                            static_cast<QWidget *>(ui->labelStatutCompte)})
        enfant->setAttribute(Qt::WA_TransparentForMouseEvents);   // le clic arrive au cadre
    ui->iconCompte->setScaledContents(false);
    new ClicProfil(ui->profilFrame, [this] { ouvrirProfil(); });
}

void MainWindow::majProfilBarre()
{
    const ProfilUtilisateur p = Parametres::profil(m_loginCourant);
    QString nom = p.trouve && !p.prenom.isEmpty() ? p.prenom : p.nomComplet();
    ui->labelNomCompte->setText(nom);
    // compte plus discret, à la hauteur des autres boutons ronds : photo + prénom, sur une ligne
    // (« Connecté » est dans l'infobulle et dans Mon profil)
    ui->labelStatutCompte->hide();
    ui->iconCompte->setGeometry(4, 4, 32, 32);
    ui->iconCompte->setPixmap(FenetreProfil::photoBarre(p, 32));
    QFont f = Design::police(Design::GRAS, 13);
    ui->labelNomCompte->setFont(f);
    const int ln = qMin(120, QFontMetrics(f).horizontalAdvance(nom) + 4);
    ui->labelNomCompte->setGeometry(44, 10, ln, 20);
    ui->profilFrame->resize(44 + ln + 16, 40);
    ui->profilFrame->setToolTip("Mon profil · " + nom + " · Connecté");
    placerElementsCommuns();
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
    connect(&fenetre, &FenetreProfil::themeChange, this, [this] { apresChangementTheme(); });
    fenetre.exec();
}

void MainWindow::apresChangementLangue()
{
    // les pages replacent leurs éléments (les textes n'ont plus la même longueur)
    if (m_btnAide) m_btnAide->setToolTip("Aide : Darsan3aa chat bot");   // v45 : bouton rond, sans texte
    if (m_nav) m_nav->relire();                                                       // noms des modules traduits
#ifdef AVEC_AIDE
    if (m_panneauAide) m_panneauAide->changerLangue();   // le chatbot suit la langue de l'application
#endif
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
    if (!Confirmation::confirmerDeconnexion(this, m_loginCourant.isEmpty() ? QString("vous") : m_loginCourant))   // v49
        return;
    auto fermer = [this]() {
        if (m_pageForm) fermerFormulaire();        // page ouverte dans Produits
        fermerFormulaireCommande();
#ifdef AVEC_ACCUEIL
        if (m_minuterieRappel) m_minuterieRappel->stop();   // les rappels sont ceux de la personne connectée
        m_maListe.clear();
#endif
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
    const auto langueAvant = Langue::courante();
    Parametres::ouvrirSession(m_loginCourant);
    if (langueAvant != Langue::courante()) apresChangementLangue();
    majProfilBarre();
    Droits::ouvrirSession(m_loginCourant);     // poste de l'employé : ce qu'il peut voir et faire
    appliquerDroits();
    auto ouvrir = [this, loginUtilisateur]() {
        ui->stackApp->setCurrentWidget(ui->pageApp);
        setWindowTitle("Dar el San3aa");
        // premier module permis : la page laissée ouverte par l'utilisateur d'avant n'est jamais montrée
        // (le clic remplit déjà l'accueil ; sinon il est relu ici : une seule lecture dans les deux cas)
        if (QPushButton *depart = moduleDeDepart(); depart != ui->btnAccueil || !depart->isChecked())
            depart->click();
#ifdef AVEC_ACCUEIL
        else
            actualiserAccueil();
#endif
        if (m_btnTheme) m_btnTheme->synchroniser(false);   // lune / soleil selon le thème de cet utilisateur
#ifdef AVEC_COMMANDE
        // notification Windows : ce qui est arrivé en son absence (seulement ce que son poste peut voir)
        QTimer::singleShot(1500, this, [this] {
            if (!m_centreNotifs) return;
            QList<NotificationApp> manquees = m_centreNotifs->liste();
            manquees.removeIf([](const NotificationApp &n) { return n.vue; });
            notifierWindows(manquees);
        });
#endif
#ifdef AVEC_EMPLOYE
        if (m_employe)
            m_employe->actualiserTableau();
#endif
#ifdef AVEC_ACCUEIL
        if (moduleActif(ui->pageAccueil))
            QTimer::singleShot(0, this, [this] { placerElementsAccueil(); });
        lireMaListe();                             // pendant que le rideau cache la page
        armerRappels();
#endif
    };
    // sa liste à faire s'ouvre une fois l'application visible
    auto montrerMaListe = [this] {
#ifdef AVEC_ACCUEIL
        QTimer::singleShot(700, this, [this] { ouvrirMaListe(true); });
#endif
    };
    // module Design : les vagues montent, « Bonjour, … », puis le rideau se lève sur l'application
    if (m_rideau && isVisible()) {
        QString nom = ui->labelNomCompte->text().trimmed();   // prénom de l'employé (module Paramètres)
        if (nom.isEmpty()) nom = loginUtilisateur.trimmed().isEmpty() ? QString("Admin") : loginUtilisateur.trimmed();
        nom[0] = nom[0].toUpper();
        m_rideau->lancer("Bonjour,", nom, "Votre atelier vous attend.", ouvrir, [this, montrerMaListe] {
#ifdef AVEC_ACCUEIL
            if (moduleActif(ui->pageAccueil)) actualiserAccueil(false);   // l'accueil animé repart (chiffres déjà lus)
#endif
            montrerMaListe();
        });
    } else {
        ouvrir();
        montrerMaListe();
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
    animerPilesInternes();   // vues du planning (semaine / tableau)
}

void MainWindow::afficherEmployes()
{
    if (!m_employe || !m_pageEmployes)
        return;
    if (!Droits::admin()) {                    // les autres postes : seulement le planning, en consultation
        afficherModule(m_pageEmploiTempsEmploye, ui->btnEmployes);
        m_employe->rafraichirPageEmploiTemps();
        return;
    }
    afficherModule(m_pageEmployes, ui->btnEmployes);
    m_employe->actualiserTableau();
}

// Plein écran : la page Employés suit la taille de la zone des modules
void MainWindow::placerElementsEmployes()
{
    if (!m_employe || !m_pageEmployes)
        return;
    // même taille de base que la page Commandes (1090 x 762)
    // si la page est plus haute que la fenêtre, la barre verticale prend sa place (sinon : barre horizontale inutile)
    auto *zone = qobject_cast<QScrollArea *>(m_pageEmployes);
    const int pageH = qMax(ui->stackModules->height(), 762);
    const int barreV = zone && pageH > ui->stackModules->height() ? zone->verticalScrollBar()->sizeHint().width() : 0;
    const int pageW = qMax(ui->stackModules->width() - barreV, 1090);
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

    // v45 : la sidebar verticale est remplacée par la barre de navigation du haut
    initialiserNavHaut();

    m_transition = new TransitionModule(ui->pageApp);
    animerPilesInternes();
    m_rideau = new Rideau(ui->centralwidget);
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

// Exécutables séparés : le nom du programme choisit les modules montrés.
//   DarSan3a_Produit.exe -> Produits seul ; DarSan3a_Commande.exe -> Commandes seul ;
//   DarSan3a_Accueil_Produit_Commande.exe -> les trois ; darsan3a.exe (aucun mot-clé) -> tout.
bool MainWindow::modulePermis(QPushButton *b) const
{
    if (!Droits::peut(cleModule(b), Droits::Voir)) return false;   // poste de l'employé connecté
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

QString MainWindow::cleModule(QPushButton *b) const
{
    return b == ui->btnEmployes       ? "employe"
           : b == ui->btnProduits     ? "produit"
           : b == ui->btnCommandes    ? "commande"
           : b == ui->btnClients      ? "client"
           : b == ui->btnFournisseurs ? "fournisseur"
           : b == ui->btnEquipements  ? "equipement"
                                      : "accueil";
}

// Connexion : la barre ne montre que les modules du poste, chaque page cache les boutons interdits
void MainWindow::appliquerDroits()
{
    const QList<QPair<QPushButton *, NavHaut::Element>> tous = {
        {ui->btnAccueil, {"Accueil", "maison"}},
        {ui->btnEmployes, Droits::admin() ? NavHaut::Element{"Employés", "utilisateurs"}
                                          : NavHaut::Element{"Planning", "calendrier"}},
        {ui->btnProduits, {"Produits", "tshirt"}},
        {ui->btnCommandes, {"Commandes", "panier"}},
        {ui->btnClients, {"Clients", "utilisateur"}},
        {ui->btnFournisseurs, {"Fournisseurs", "camion"}},
        {ui->btnEquipements, {"Équipements", "cle"}}};
    m_boutonsNav.clear();
    QVector<NavHaut::Element> elements;
    for (const auto &m : tous) {
        if (!Droits::peut(cleModule(m.first), Droits::Voir)) continue;
        m_boutonsNav << m.first;
        elements << m.second;
    }
    if (m_nav) {
        m_nav->setElements(elements);
        m_nav->activer(m_boutonsNav.indexOf(m_boutonActif), false);
    }
#ifdef AVEC_EMPLOYE
    if (m_employe) m_employe->definirUtilisateurConnecte(m_loginCourant);   // planning : consultation si pas admin
#endif
    placerElementsProduits();
#ifdef AVEC_COMMANDE
    fermerFormulaireCommande();
    if (m_ongletsCmd) m_ongletsCmd->setVisible(!Droits::livreur());
    basculerOngletCmd(Droits::livreur() ? 2 : 0);
    majBadgeNotifs();
#endif
#ifdef AVEC_CLIENT
    fermerFormulaireClient();
#endif
#ifdef AVEC_EQUIPEMENT
    fermerFormulaireEquipement();
    placerElementsEquipements();
#endif
    placerElementsCommuns();
}

// Bouton « + » de la barre du haut (et Ctrl + K) : seulement ce que le poste a le droit de créer
QList<ActionPlus> MainWindow::actionsPlus()
{
    QList<ActionPlus> l;
    auto creer = [&](QPushButton *module, const QString &texte, const QString &icone, const QColor &couleur) {
        const QString cle = cleModule(module);
        if (modulePermis(module) && Droits::peut(cle, Droits::Modifier))
            l << ActionPlus{texte, icone, couleur, [this, cle] { creerDepuisPlus(cle); }};
    };
    creer(ui->btnProduits, "Nouveau produit", "tshirt", Design::PETROLE);
#ifdef AVEC_COMMANDE
    creer(ui->btnCommandes, "Nouvelle commande", "panier", Design::ORANGE_FONCE);
#endif
#ifdef AVEC_CLIENT
    creer(ui->btnClients, "Nouveau client", "utilisateur", Design::BLEU_HIVER);
#endif
#ifdef AVEC_FOURNISSEUR
    creer(ui->btnFournisseurs, "Nouveau fournisseur", "camion", Design::VERT);
#endif
#ifdef AVEC_EQUIPEMENT
    creer(ui->btnEquipements, "Nouvel équipement", "cle", Design::PETROLE_FONCE);
#endif
#ifdef AVEC_ACCUEIL
    ActionPlus liste{"Ma liste à faire", "check", Design::ORANGE, [this] { ouvrirMaListe(); }};
    liste.aPart = true;
    liste.nombre = int(m_maListe.size());
    l << liste;
#endif
    return l;
}

void MainWindow::creerDepuisPlus(const QString &module)
{
    // une saisie est peut-être déjà commencée dans ce module : on demande avant de la remplacer
    auto libre = [this](bool ouverte) {
        return !ouverte || Confirmation::confirmerAction(this, "Quitter cette saisie ?",
                                                         "Un formulaire est déjà ouvert : ce que vous y avez écrit sera perdu.",
                                                         "Quitter la saisie", true);
    };
    // la page place encore ses boutons juste après son ouverture : le formulaire arrive ensuite, au-dessus d'eux
    [[maybe_unused]] auto apres = [this](std::function<void()> ouvrir) { QTimer::singleShot(120, this, std::move(ouvrir)); };
    if (module == "produit") {
        if (!libre(m_pageForm && m_pageForm->property("saisie").toBool())) return;
        ui->btnProduits->click();
        if (m_pageForm) fermerFormulaire();
        formulaire();
    }
#ifdef AVEC_COMMANDE
    else if (module == "commande") {
        if (!libre(!ui->formCommande->isHidden())) return;
        ui->btnCommandes->click();
        fermerFormulaireCommande();
        basculerOngletCmd(0);
        apres([this] { ouvrirFormulaireCommande(); });
    }
#endif
#ifdef AVEC_CLIENT
    else if (module == "client") {
        if (!libre(!ui->formClient->isHidden())) return;
        ui->btnClients->click();
        if (!fermerMetierClients()) return;        // page « Vente en gros »... pas encore enregistrée
        fermerFormulaireClient();
        apres([this] { on_btnNouveauCli_clicked(); });
    }
#endif
#ifdef AVEC_FOURNISSEUR
    else if (module == "fournisseur") {
        auto *form = findChild<QFrame *>("formFournisseur");
        if (!libre(form && !form->isHidden())) return;
        ui->btnFournisseurs->click();
        if (m_fournisseurs) m_fournisseurs->basculerAchats(false);
        apres([this] { ui->btnAjouterFournisseur->click(); });
    }
#endif
#ifdef AVEC_EQUIPEMENT
    else if (module == "equipement") {
        if (!libre(!ui->formEquipement->isHidden())) return;
        ui->btnEquipements->click();
        fermerFormulaireEquipement();
        apres([this] { on_btnNouveauEq_clicked(); });
    }
#endif
}

QPushButton *MainWindow::moduleDeDepart() const
{
    if (!Droits::admin() && modulePermis(ui->btnCommandes)) return ui->btnCommandes;   // vendeur, livreur
    for (QPushButton *b : {ui->btnAccueil, ui->btnProduits, ui->btnCommandes, ui->btnEmployes,
                           ui->btnClients, ui->btnFournisseurs, ui->btnEquipements})
        if (modulePermis(b)) return b;
    return ui->btnAccueil;
}

// =============================================================================
// v45 : NAVIGATION EN HAUT (style « Talmo ») + MODE SOMBRE EN CERCLE
//   design/navhaut.h / .cpp : NavHaut (marque + pilule des modules), BoutonTheme, VoileTheme.
//   Les anciens boutons de la sidebar restent (cachés) : la pilule les « clique », donc toute
//   la logique des modules (afficherModule, notifications, chatbot...) ne change pas.
// =============================================================================
void MainWindow::initialiserNavHaut()
{
    m_boutonsNav = {ui->btnAccueil, ui->btnEmployes, ui->btnProduits, ui->btnCommandes, ui->btnClients,
                    ui->btnFournisseurs, ui->btnEquipements};
    ui->sidebar->hide();

    m_nav = new NavHaut(ui->pageApp);
    m_nav->setElements({{"Accueil", "maison"}, {"Employés", "utilisateurs"}, {"Produits", "tshirt"},
                        {"Commandes", "panier"}, {"Clients", "utilisateur"}, {"Fournisseurs", "camion"},
                        {"Équipements", "cle"}});
    m_nav->clic = [this](int i) {
        if (i < 0 || i >= m_boutonsNav.size() || !m_boutonsNav[i]) return;
        if (!modulePermis(m_boutonsNav[i])) {   // module absent de cet exécutable
            QToolTip::showText(QCursor::pos(), m_boutonsNav[i]->text().trimmed() + " : pas inclus dans cette version", this);
            return;
        }
        m_boutonsNav[i]->click();
    };
    m_nav->show();
    m_nav->lower();
    ui->fondPage->lower();

    // la barre du haut devient transparente : elle ne garde que ses boutons, à droite de la pilule (fond pétrole de NavHaut)
    ui->topBar->setStyleSheet("QFrame#topBar{background:transparent;border:none;}");
    ui->topBar->raise();

    // Aide et Déconnexion : boutons ronds (le nom en infobulle), pour laisser la place aux modules
    if (m_btnAide) {
        m_btnAide->setText(QString());
        m_btnAide->resize(40, 40);
        m_btnAide->setToolTip("Aide : Darsan3aa chat bot");
        m_btnAide->setStyleSheet(
            "QPushButton#btnAide{background:#FAF6EF;border:1px solid #EAE2D5;border-radius:20px;}"
            "QPushButton#btnAide:hover{background:#C4ECE2;border-color:#13878A;}");
    }
    if (m_btnDeconnexion) {
        m_btnDeconnexion->setText(QString());
        m_btnDeconnexion->resize(40, 40);
        m_btnDeconnexion->setIconSize(QSize(17, 17));
        m_btnDeconnexion->setToolTip("Déconnexion");
        m_btnDeconnexion->setStyleSheet(
            "QPushButton{border:none;border-radius:20px;background:#E2712B;}"   // orange : visible sur la barre pétrole
            "QPushButton:hover{background:#B9561A;}"
            "QPushButton:pressed{background:#B9561A;}");
    }
    ui->btnNotifications->resize(40, 40);
    ui->btnNotifications->setStyleSheet("QPushButton#btnNotifications{background:#FAF6EF;border:1px solid #EAE2D5;"
                                        "border-radius:20px;}"
                                        "QPushButton#btnNotifications:hover{background:#C4ECE2;border-color:#13878A;}");
    ui->topSearch->setStyleSheet("QLineEdit#topSearch{background:#FAF6EF;border:1px solid #EAE2D5;border-radius:19px;"
                                 "padding:0 8px 0 2px;color:#16363A;font-size:13px;}"
                                 "QLineEdit#topSearch:focus{background:#FFFDF8;border:1.5px solid #13878A;}");

    // bouton lune / soleil
    m_btnTheme = new BoutonTheme(ui->topBar);
    m_btnTheme->clic = [this] { basculerTheme(); };
    m_btnTheme->show();
    // bouton « + » : Nouveau produit, Nouvelle commande... selon les droits du poste
    m_btnPlus = new BoutonPlus(ui->topBar, ui->pageApp);
    m_btnPlus->actions = [this] { return actionsPlus(); };
    m_btnPlus->show();
    m_voileTheme = new VoileTheme(ui->centralwidget);

    ui->topSearch->setFocusPolicy(Qt::ClickFocus);   // pas de focus automatique après la connexion
    // v48 : recherche élastique (ronde, s'ouvre en s'étirant) + bulle « n résultats » en direct
    m_recherche = new RechercheElastique(ui->topSearch, ui->centralwidget);
    m_recherche->compter = [this]() -> int {
        // le module ouvert : on compte les lignes visibles de son plus grand tableau / sa plus grande liste
        QWidget *page = ui->stackModules->currentWidget();
        if (!page) return -1;
        QAbstractItemView *meilleure = nullptr;
        int aire = 0;
        for (QAbstractItemView *v : page->findChildren<QAbstractItemView *>()) {
            if (!v->isVisible() || !v->model() || qobject_cast<QHeaderView *>(v) || v->window() != window()) continue;
            if (v->inherits("QComboBoxListView") || v->inherits("QCalendarView")) continue;
            const int a = v->width() * v->height();
            if (a > aire) { aire = a; meilleure = v; }
        }
        if (!meilleure) return -1;
        int n = 0;
        const int lignes = meilleure->model()->rowCount(meilleure->rootIndex());
        auto *table = qobject_cast<QTableView *>(meilleure);
        auto *liste = qobject_cast<QListView *>(meilleure);
        for (int r = 0; r < lignes; ++r) {
            if (table && table->isRowHidden(r)) continue;
            if (liste && liste->isRowHidden(r)) continue;
            ++n;
        }
        return n;
    };
    placerElementsCommuns();

    const int i = m_boutonsNav.indexOf(m_boutonActif);
    m_nav->activer(i < 0 ? 0 : i, false);
}

// Bouton lune / soleil : photo de l'écran actuel, changement de thème, puis le nouveau thème
// apparaît dans un cercle qui part du bouton et couvre toute la fenêtre (« dark mode wipe »).
void MainWindow::basculerTheme()
{
    if (!m_voileTheme || !m_btnTheme) return;
    // si un changement est encore en cours, la photo le prend tel quel : le nouveau cercle repart de là
    const QPixmap avant = ui->centralwidget->grab();
    m_voileTheme->couvrir(avant);
    Parametres::setSombre(!ModeSombre::actif());   // gardé pour cet utilisateur (comme dans « Mon profil »)
    apresChangementTheme();
    const QPointF centre = m_btnTheme->mapTo(ui->centralwidget, m_btnTheme->centreBoule(ModeSombre::actif() ? 1 : 0));   // v48 : depuis la boule
    QTimer::singleShot(30, this, [this, centre] { m_voileTheme->ouvrir(centre); });
}

void MainWindow::apresChangementTheme()
{
    if (m_btnTheme) m_btnTheme->synchroniser(true);
    if (m_nav) m_nav->update();
    ModeSombre::barreTitre(this);
    update();
    if (moduleActif(ui->pageProduits)) afficherProduits();
}

// Onglets internes de tous les modules (QStackedWidget) : la nouvelle page monte en apparaissant
void MainWindow::animerPilesInternes()
{
    for (QStackedWidget *pile : findChildren<QStackedWidget *>()) {
        if (pile == ui->stackApp || pile == ui->stackModules || pile->property("v46_anime").toBool()) continue;
        pile->setProperty("v46_anime", true);
        connect(pile, &QStackedWidget::currentChanged, pile, [pile](int i) {
            if (pile->isVisible()) EntreePage::jouer(pile->widget(i));
        });
    }
}
