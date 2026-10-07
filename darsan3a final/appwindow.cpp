#include "appwindow.h"
#include "acceuil.h"
#include "commande.h"
#include "employeswindow.h"
#include "equipementswindow.h"
#include "fournisseurs.h"
#include "produitswindow.h"
#include "authentification.h"
#include "employedialogs.h"
#include "login.h"
#include "clientswindow.h"
#include "pleinecran.h"

#include <QAbstractButton>
#include <QCloseEvent>
#include <QLabel>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
#include <QStackedWidget>
#include <QTimer>

AppWindow::AppWindow(Authentification *auth, const QString &identifiant, QWidget *parent)
    : QMainWindow(parent)
    , m_auth(auth)
    , m_user(identifiant)
    , m_stack(new QStackedWidget(this))
{
    setWindowTitle(QStringLiteral("Dar el san3aa"));
    setMinimumSize(640, 410);
    setCentralWidget(m_stack);
    centrerContenu(this, QSize(1280, 820));   // plein écran : toutes les pages gardent la même maquette 1280 x 820

    auto *accueil   = new ::Accueil;
    auto *employes  = new EmployesWindow(m_auth, m_user);
    auto *produits  = new ProduitsWindow;
    auto *commandes = new Commande;
    auto *fournisseurs = new ::Fournisseurs;
    auto *equipements = new EquipementsWindow;
    auto *clients   = new ClientsWindow;

    registerPage(Accueil,   accueil,   accueil->navButtons());
    registerPage(Employes,  employes,  employes->navButtons());
    registerPage(Produits,  produits,  produits->navButtons());
    registerPage(Commandes, commandes, commandes->navButtons());
    registerPage(Clients,   clients,   clients->navButtons());
    registerPage(Fournisseurs, fournisseurs, fournisseurs->navButtons());
    registerPage(Equipements, equipements, equipements->navButtons());

    // Cartes "modules" / accès rapides de l'accueil
    connect(accueil, &::Accueil::pageDemandee, this, &AppWindow::showPage);
    connect(employes, &EmployesWindow::deconnexionDemandee, this, &AppWindow::deconnecter);

    // Le nom du compte connecté remplace le « Admin » écrit en dur dans l'en-tête des pages
    if (const FicheEmploye *moi = m_auth->trouver(m_user)) {
        for (QWidget *page : std::as_const(m_pages)) {
            for (QLabel *l : page->findChildren<QLabel *>())
                if (l->text().trimmed().startsWith("Admin")) l->setText(moi->prenom);
            for (QAbstractButton *b : page->findChildren<QAbstractButton *>())
                if (b->objectName() != "profileButton" && b->text().trimmed().startsWith("Admin")) b->setText(moi->prenom);
        }
    }

    // Pages interdites au compte connecté : info-bulle sur le bouton de la barre latérale
    if (const FicheEmploye *moi = m_auth->trouver(m_user)) {
        for (const auto &nav : std::as_const(m_navPerPage))
            for (int i = 1; i < nav.size() && i <= NB_MODULES; ++i)
                if (m_auth->droit(*moi, i - 1) == DROIT_AUCUN)
                    nav[i]->setToolTip(QString::fromUtf8("Accès non autorisé pour votre compte"));
    }

    // Responsable Client : droit Complet ; les autres comptes : Lecture seule (pas d'ajout / modification / suppression)
    if (const FicheEmploye *moi = m_auth->trouver(m_user))
        clients->setLectureSeule(m_auth->droit(*moi, M_CLIENTS) != DROIT_COMPLET);

    // Le compte est reconnu à son identifiant : il arrive directement sur son module
    // (Employés, Produits, Commandes, Clients, Fournisseurs ou Équipements).
    int depart = Accueil;
    QString bienvenue;
    if (const FicheEmploye *moi = m_auth->trouver(m_user)) {
        const int module = Authentification::moduleDuRole(moi->role);
        if (module >= 0 && m_pages.contains(module + 1)) depart = module + 1;
        bienvenue = module >= 0
            ? QString::fromUtf8("Bienvenue %1 — %2 · module %3").arg(moi->prenom, moi->role, Authentification::nomModule(module))
            : QString::fromUtf8("Bienvenue %1").arg(moi->prenom);
    }
    showPage(depart);

    // Session visible par l'administrateur (page Employés > Connexions) : qui est connecté, depuis quand
    m_session = m_auth->ouvrirSession(m_user);
    m_battement = new QTimer(this);
    connect(m_battement, &QTimer::timeout, this, [this] { m_auth->signalerPresence(m_session); });
    m_battement->start(15000);
    if (!bienvenue.isEmpty())
        QTimer::singleShot(500, this, [this, bienvenue] { afficherMessage(this, bienvenue); });
}

void AppWindow::registerPage(int index, QWidget *page, const QList<QAbstractButton *> &nav)
{
    m_stack->addWidget(page);
    m_pages.insert(index, page);
    m_navPerPage.append(nav);
    m_pageIndexes.append(index);

    // Button i of this page's sidebar opens page i (if that page exists yet).
    for (int i = 0; i < nav.size(); ++i)
        connect(nav[i], &QAbstractButton::clicked, this, [this, i] { showPage(i); });
}

void AppWindow::showPage(int index)
{
    // Les pages (sauf l'accueil) s'ouvrent selon les droits du compte connecté
    if (index >= 1 && index <= NB_MODULES) {
        const FicheEmploye *moi = m_auth->trouver(m_user);
        if (!moi || m_auth->droit(*moi, index - 1) == DROIT_AUCUN) {
            afficherMessage(this, QString::fromUtf8("Accès refusé : la page « %1 » n'est pas autorisée pour votre compte.")
                            .arg(Authentification::nomModule(index - 1)), false);
            syncNavState();
            return;
        }
    }
    if (m_pages.contains(index))
        m_current = index;
    else {
        // Page not built yet: stay where we are, just restore the button state.
        syncNavState();
        return;
    }
    QWidget *page = m_pages.value(m_current);
    if (m_stack->currentWidget() != page) {
        m_stack->setCurrentWidget(page);

        // petit fondu pour que le passage d'une page à l'autre soit doux
        auto *fx = new QGraphicsOpacityEffect(page);
        page->setGraphicsEffect(fx);
        auto *anim = new QPropertyAnimation(fx, "opacity", page);
        anim->setDuration(180);
        anim->setStartValue(0.0);
        anim->setEndValue(1.0);
        connect(anim, &QPropertyAnimation::finished, page, [page]() { page->setGraphicsEffect(nullptr); });
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    }
    syncNavState();
}

// Highlight the active page's button in every sidebar, and only that one.
void AppWindow::syncNavState()
{
    for (const auto &nav : std::as_const(m_navPerPage))
        for (int i = 0; i < nav.size(); ++i)
            nav[i]->setChecked(i == m_current);
}

void AppWindow::deconnecter()
{
    auto *login = new Login(m_auth);
    login->setAttribute(Qt::WA_DeleteOnClose);
    login->showMaximized();
    close();
}

void AppWindow::closeEvent(QCloseEvent *event)
{
    if (m_battement) m_battement->stop();
    m_auth->fermerSession(m_session);          // déconnexion ou fermeture de l'application
    QMainWindow::closeEvent(event);
}
