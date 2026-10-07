#ifndef COMMANDE_H
#define COMMANDE_H

#include <QList>
#include <QMainWindow>

class QAbstractButton;

QT_BEGIN_NAMESPACE
namespace Ui {
class Commande;
}
QT_END_NAMESPACE

class Commande : public QMainWindow
{
    Q_OBJECT

public:
    explicit Commande(QWidget *parent = nullptr);
    ~Commande() override;

    // Boutons de la sidebar (Accueil, Employés, Produits, Commandes, Clients, Fournisseurs, Équipements)
    QList<QAbstractButton *> navButtons() const;

private:
    void styliserTableau();   // badges de statut + icônes d'actions

    Ui::Commande *ui;
};

#endif // COMMANDE_H