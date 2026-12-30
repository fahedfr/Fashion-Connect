#include "clientswindow.h"
#include "connection.h"

#include <QAbstractButton>
#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QMainWindow>
#include <QMessageBox>
#include <QStackedWidget>

// Page vide : une copie de ClientsWindow dont on cache tout le contenu
// (on garde seulement le fond, la barre laterale et la barre du haut).
static ClientsWindow *creerPageVide()
{
    auto *page = new ClientsWindow;
    QWidget *centre = page->centralWidget();
    const auto enfants = centre->children();
    for (QObject *o : enfants) {
        auto *w = qobject_cast<QWidget *>(o);
        if (!w) continue;
        const QString nom = w->objectName();
        if (nom != "pageBackground" && nom != "sidebar" && nom != "topBar")
            w->hide();
    }
    return page;
}

// Coche uniquement le bouton "index" dans la barre laterale de la page
static void cocher(ClientsWindow *page, int index)
{
    const auto boutons = page->navButtons();
    for (int i = 0; i < boutons.size(); ++i)
        boutons[i]->setChecked(i == index);
}

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QCoreApplication::setOrganizationName("ESPRIT");
    QCoreApplication::setApplicationName("DarElSan3aa");

    // ---- Connexion Oracle : instance unique (Singleton) ----
    Connection &c = Connection::createInstance();
    const bool test = c.createConnection();
    if (!test) {
        qDebug() << "Echec de la connexion";
        QMessageBox::critical(nullptr, QObject::tr("Base de données"),
            QObject::tr("Échec de la connexion.\n") + c.erreur(), QMessageBox::Cancel);
        return 1;
    }
    qDebug() << "Connexion reussie";
    QMessageBox::information(nullptr, QObject::tr("Base de données"),
                             QObject::tr("Connexion réussie."), QMessageBox::Ok);

    const int CLIENTS = 4;   // ordre : Accueil, Employes, Produits, Commandes, Clients, Fournisseurs, Equipements

    QMainWindow fenetre;
    fenetre.setWindowTitle("Dar el san3aa - Module Client");
    auto *pile = new QStackedWidget;
    fenetre.setCentralWidget(pile);

    auto *clients = new ClientsWindow;      // vraie page Clients
    auto *vide    = creerPageVide();        // page vide pour les autres modules
    pile->addWidget(clients);
    pile->addWidget(vide);

    auto brancher = [&](ClientsWindow *page) {
        const auto boutons = page->navButtons();
        for (int i = 0; i < boutons.size(); ++i) {
            QObject::connect(boutons[i], &QAbstractButton::clicked, pile, [=] {
                if (i == CLIENTS) {
                    cocher(clients, CLIENTS);
                    pile->setCurrentWidget(clients);
                } else {
                    cocher(vide, i);
                    pile->setCurrentWidget(vide);
                }
            });
        }
    };
    brancher(clients);
    brancher(vide);

    cocher(clients, CLIENTS);
    pile->setCurrentWidget(clients);

    fenetre.resize(1280, 820);
    fenetre.show();

    return a.exec();
}
