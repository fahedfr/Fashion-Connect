#include "commande.h"
#include "ui_commande.h"

#include <QAbstractButton>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QTableWidget>
#include <QToolButton>

Commande::Commande(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::Commande)
{
    ui->setupUi(this);

    // Les icônes (QLabel) sont posées par-dessus les boutons de la sidebar :
    // on les rend "transparentes" à la souris pour que le clic arrive au bouton.
    const auto labels = findChildren<QLabel *>();
    for (QLabel *l : labels) {
        if (l->objectName().startsWith("icon"))
            l->setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    styliserTableau();
}

Commande::~Commande()
{
    delete ui;
}

QList<QAbstractButton *> Commande::navButtons() const
{
    return { ui->btnAccueil, ui->btnEmployes, ui->btnProduits, ui->btnCommandes,
             ui->btnClients, ui->btnFournisseurs, ui->btnEquipements };
}

// ---------------------------------------------------------------------------
//  Tableau des commandes : badges colorés (statut / paiement) + boutons d'action
// ---------------------------------------------------------------------------
namespace {

QWidget *creerBadge(const QString &texte, const QString &fond, const QString &couleur)
{
    auto *conteneur = new QWidget;
    auto *lay = new QHBoxLayout(conteneur);
    lay->setContentsMargins(4, 0, 4, 0);

    auto *badge = new QLabel(QStringLiteral("● ") + texte);
    badge->setAlignment(Qt::AlignCenter);
    badge->setFixedHeight(20);
    badge->setStyleSheet(QString("background:%1;color:%2;border-radius:10px;"
                                 "padding:0 8px;font-size:10px;font-weight:bold;")
                             .arg(fond, couleur));
    lay->addWidget(badge);
    return conteneur;
}

QWidget *creerBadgeStatut(const QString &t)
{
    if (t == "Livrée")      return creerBadge(t, "#DDF3F1", "#087D82");
    if (t == "En cours")    return creerBadge(t, "#DDEEF9", "#2B7FB0");
    if (t == "Préparation") return creerBadge(t, "#FFEBDD", "#D9640F");
    if (t == "Annulée")     return creerBadge(t, "#FDE3E3", "#C0392B");
    return creerBadge(t, "#EEF3F3", "#50777B");
}

QWidget *creerBadgePaiement(const QString &t)
{
    if (t == "Payé")        return creerBadge(t, "#E1F5EA", "#1E8E5A");
    if (t == "En attente")  return creerBadge(t, "#FFF3D6", "#A87A00");
    if (t == "Remboursé")   return creerBadge(t, "#EDE7F6", "#6A4FA3");
    return creerBadge(t, "#EEF3F3", "#50777B");
}

QWidget *creerActions()
{
    auto *conteneur = new QWidget;
    auto *lay = new QHBoxLayout(conteneur);
    lay->setContentsMargins(4, 0, 4, 0);
    lay->setSpacing(2);

    struct Act { const char *icone; const char *tip; };
    const Act acts[] = { {":/icons/a_eye.png", "Voir"},
                         {":/icons/a_edit.png", "Modifier"},
                         {":/icons/a_trash.png", "Supprimer"} };
    for (const Act &a : acts) {
        auto *b = new QToolButton;
        b->setProperty("class", "rowAct");
        b->setIcon(QIcon(a.icone));
        b->setIconSize(QSize(15, 15));
        b->setFixedSize(24, 24);
        b->setToolTip(a.tip);
        b->setCursor(Qt::PointingHandCursor);
        lay->addWidget(b);
    }
    return conteneur;
}

} // namespace

void Commande::styliserTableau()
{
    QTableWidget *t = ui->ordersTable;

    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(33);
    t->setShowGrid(false);
    t->setFocusPolicy(Qt::NoFocus);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    QHeaderView *h = t->horizontalHeader();
    h->setSectionResizeMode(QHeaderView::Fixed);
    h->setHighlightSections(false);
    h->setFixedHeight(36);
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    const int largeurs[] = {90, 114, 82, 96, 120, 110, 84};
    for (int c = 0; c < 7; ++c)
        t->setColumnWidth(c, largeurs[c]);

    for (int r = 0; r < t->rowCount(); ++r) {
        // N° de commande en gras / couleur du thème
        if (QTableWidgetItem *it = t->item(r, 0)) {
            QFont f = it->font();
            f.setBold(true);
            it->setFont(f);
            it->setForeground(QColor("#087D82"));
        }
        // Montant aligné à droite
        if (QTableWidgetItem *it = t->item(r, 3))
            it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

        // Statut -> badge
        if (QTableWidgetItem *it = t->item(r, 4)) {
            t->setCellWidget(r, 4, creerBadgeStatut(it->text()));
            it->setData(Qt::UserRole, it->text());
            it->setText(QString());
        }
        // Paiement -> badge
        if (QTableWidgetItem *it = t->item(r, 5)) {
            t->setCellWidget(r, 5, creerBadgePaiement(it->text()));
            it->setData(Qt::UserRole, it->text());
            it->setText(QString());
        }
        // Actions -> icônes
        if (QTableWidgetItem *it = t->item(r, 6))
            it->setText(QString());
        t->setCellWidget(r, 6, creerActions());
    }
}
