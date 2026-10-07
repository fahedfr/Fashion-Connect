#include "produitswindow.h"
#include "ui_produitswindow.h"

#include <QAbstractButton>
#include <QLabel>

ProduitsWindow::ProduitsWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::ProduitsWindow)
{
    ui->setupUi(this);

    // logo / vague / icônes posés sur la sidebar : ne pas bloquer les clics
    const auto labels = findChildren<QLabel *>();
    for (QLabel *l : labels)
        if (l->objectName().startsWith("icon"))
            l->setAttribute(Qt::WA_TransparentForMouseEvents);
}

ProduitsWindow::~ProduitsWindow()
{
    delete ui;
}

QList<QAbstractButton *> ProduitsWindow::navButtons() const
{
    return { ui->btnAccueil, ui->btnEmployes, ui->btnProduits, ui->btnCommandes,
             ui->btnClients, ui->btnFournisseurs, ui->btnEquipements };
}
