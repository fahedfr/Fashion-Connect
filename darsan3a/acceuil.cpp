#include "acceuil.h"
#include "ui_acceuil.h"

#include <QAbstractButton>
#include <QLabel>

Accueil::Accueil(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::Accueil)
{
    ui->setupUi(this);

    // La vague / le logo / le halo (QLabel "icon...") ne doivent pas bloquer les clics
    const auto labels = findChildren<QLabel *>();
    for (QLabel *l : labels) {
        if (l->objectName().startsWith("icon"))
            l->setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    // Cartes "modules" et accès rapides -> mêmes pages que la sidebar
    connect(ui->modEmployes,     &QPushButton::clicked, this, [this] { emit pageDemandee(1); });
    connect(ui->modProduits,     &QPushButton::clicked, this, [this] { emit pageDemandee(2); });
    connect(ui->modCommandes,    &QPushButton::clicked, this, [this] { emit pageDemandee(3); });
    connect(ui->modClients,      &QPushButton::clicked, this, [this] { emit pageDemandee(4); });
    connect(ui->modFournisseurs, &QPushButton::clicked, this, [this] { emit pageDemandee(5); });
    connect(ui->modEquipements,  &QPushButton::clicked, this, [this] { emit pageDemandee(6); });
    connect(ui->btnQuickNew,      &QPushButton::clicked, this, [this] { emit pageDemandee(3); });
    connect(ui->btnQuickProduits, &QPushButton::clicked, this, [this] { emit pageDemandee(2); });
}

Accueil::~Accueil()
{
    delete ui;
}

QList<QAbstractButton *> Accueil::navButtons() const
{
    return { ui->btnAccueil, ui->btnEmployes, ui->btnProduits, ui->btnCommandes,
             ui->btnClients, ui->btnFournisseurs, ui->btnEquipements };
}
