#ifndef APPWINDOW_H
#define APPWINDOW_H

#include <QHash>
#include <QList>
#include <QMainWindow>

class QAbstractButton;
class QStackedWidget;
class EmployesWindow;
class ProduitsWindow;

// Shell hosting every page in a QStackedWidget. The sidebar of each page
// switches pages. Page indexes follow the sidebar order:
// 0 Accueil, 1 Employés, 2 Produits, 3 Commandes, 4 Clients, 5 Fournisseurs, 6 Équipements
class AppWindow : public QMainWindow
{
    Q_OBJECT

public:
    enum Page { Accueil, Employes, Produits, Commandes, Clients, Fournisseurs, Equipements };

    explicit AppWindow(QWidget *parent = nullptr);

public slots:
    void showPage(int index);

private:
    void registerPage(int index, QWidget *page, const QList<QAbstractButton *> &nav);
    void syncNavState();

    QStackedWidget *m_stack;
    QList<QList<QAbstractButton *>> m_navPerPage; // sidebar buttons of every registered page
    QList<int> m_pageIndexes;                     // sidebar index of every registered page
    QHash<int, QWidget *> m_pages;
    int m_current = Accueil;
};

#endif // APPWINDOW_H
