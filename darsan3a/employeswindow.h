#ifndef EMPLOYESWINDOW_H
#define EMPLOYESWINDOW_H

#include <QList>
#include <QMainWindow>

class QAbstractButton;

QT_BEGIN_NAMESPACE
namespace Ui {
class EmployesWindow;
}
QT_END_NAMESPACE

class EmployesWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit EmployesWindow(QWidget *parent = nullptr);
    ~EmployesWindow() override;

    // Sidebar buttons in visual order:
    // Accueil, Employés, Produits, Commandes, Clients, Fournisseurs, Équipements
    QList<QAbstractButton *> navButtons() const;

private:
    Ui::EmployesWindow *ui;
};

#endif // EMPLOYESWINDOW_H
