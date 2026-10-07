#ifndef ACCUEIL_H
#define ACCUEIL_H

#include <QList>
#include <QMainWindow>

class QAbstractButton;

QT_BEGIN_NAMESPACE
namespace Ui {
class Accueil;
}
QT_END_NAMESPACE

// Page "Accueil" : hébergée dans la pile de AppWindow.
class Accueil : public QMainWindow
{
    Q_OBJECT

public:
    explicit Accueil(QWidget *parent = nullptr);
    ~Accueil() override;

    // Boutons de la sidebar dans l'ordre :
    // Accueil, Employés, Produits, Commandes, Clients, Fournisseurs, Équipements
    QList<QAbstractButton *> navButtons() const;

signals:
    // émis quand on clique sur une carte "module" / un accès rapide
    // (index = même ordre que la sidebar : 0 Accueil ... 6 Équipements)
    void pageDemandee(int index);

private:
    Ui::Accueil *ui;
};

#endif // ACCUEIL_H
