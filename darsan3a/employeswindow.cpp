#include "employeswindow.h"
#include "ui_employeswindow.h"

#include <QAbstractButton>
#include <QLabel>

EmployesWindow::EmployesWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::EmployesWindow)
{
    ui->setupUi(this);

    // Only btnEmployes is checkable in the .ui; make the whole sidebar behave the same.
    for (QAbstractButton *b : navButtons())
        b->setCheckable(true);

    // logo / vague / icônes posés sur la sidebar : ne pas bloquer les clics
    const auto labels = findChildren<QLabel *>();
    for (QLabel *l : labels)
        if (l->objectName().startsWith("icon"))
            l->setAttribute(Qt::WA_TransparentForMouseEvents);
}

EmployesWindow::~EmployesWindow()
{
    delete ui;
}

QList<QAbstractButton *> EmployesWindow::navButtons() const
{
    return { ui->btnAccueil, ui->btnEmployes, ui->btnProduits, ui->btnCommandes,
             ui->btnClients, ui->btnFournisseurs, ui->btnEquipements };
}
