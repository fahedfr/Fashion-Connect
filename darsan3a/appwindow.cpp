#include "appwindow.h"
#include "acceuil.h"
#include "commande.h"
#include "employeswindow.h"
#include "produitswindow.h"

#include <QAbstractButton>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
#include <QStackedWidget>

AppWindow::AppWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_stack(new QStackedWidget(this))
{
    setWindowTitle(QStringLiteral("Dar el san3aa"));
    setFixedSize(1280, 820);   // même taille pour toutes les pages
    setCentralWidget(m_stack);

    auto *accueil   = new ::Accueil;
    auto *employes  = new EmployesWindow;
    auto *produits  = new ProduitsWindow;
    auto *commandes = new Commande;

    registerPage(Accueil,   accueil,   accueil->navButtons());
    registerPage(Employes,  employes,  employes->navButtons());
    registerPage(Produits,  produits,  produits->navButtons());
    registerPage(Commandes, commandes, commandes->navButtons());

    // Cartes "modules" / accès rapides de l'accueil
    connect(accueil, &::Accueil::pageDemandee, this, &AppWindow::showPage);

    // To add a page later: create it, give it the same 7 sidebar buttons,
    // then call registerPage(AppWindow::Clients, clientsPage, clientsPage->navButtons());

    showPage(Accueil); // première page après le login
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
