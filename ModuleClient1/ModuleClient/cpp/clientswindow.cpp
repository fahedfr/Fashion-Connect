#include "clientswindow.h"
#include "ui_clientswindow.h"
#include "client.h"
#include "clientdialog.h"
#include "barchart.h"

#include <QAbstractButton>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPrinter>
#include <QProgressBar>
#include <QPushButton>
#include <QSqlQueryModel>
#include <QTextDocument>
#include <QToolButton>
#include <QVBoxLayout>
#include <memory>

namespace {
void vider(QLayout *l)
{
    while (QLayoutItem *it = l->takeAt(0)) {
        if (QWidget *w = it->widget()) w->deleteLater();
        delete it;
    }
}
}

ClientsWindow::ClientsWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::ClientsWindow)
{
    ui->setupUi(this);

    // Même comportement que les autres pages : sidebar cochable, icônes transparentes à la souris
    for (QAbstractButton *b : navButtons())
        b->setCheckable(true);
    const auto labels = findChildren<QLabel *>();
    for (QLabel *l : labels)
        if (l->objectName().startsWith("icon"))
            l->setAttribute(Qt::WA_TransparentForMouseEvents);

    if (!Client::initialiserBase())
        QMessageBox::critical(this, "Base de données", "Connexion à la base impossible.");

    // Tableau
    auto *t = ui->clientsTable;
    t->setColumnCount(7);
    t->setHorizontalHeaderLabels({"ID", "Nom complet", "Email", "Téléphone", "Ville", "Statut", "Actions"});
    t->verticalHeader()->hide();
    t->verticalHeader()->setDefaultSectionSize(44);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->setShowGrid(false);
    t->setFocusPolicy(Qt::NoFocus);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    const int largeurs[] = {58, 118, 136, 92, 68, 82, 56};
    for (int i = 0; i < 7; ++i) t->setColumnWidth(i, largeurs[i]);

    ui->cbTri->addItem("Nom", "NOM");
    ui->cbTri->addItem("Ville", "VILLE");
    ui->cbTri->addItem("Crédit utilisé", "CREDIT");
    ui->cbTri->addItem("Plafond", "PLAFOND");
    ui->cbStat->addItem("Selon le statut", "STATUT");
    ui->cbStat->addItem("Selon la ville", "VILLE");

    m_chart = new BarChart(ui->wStats);
    ui->lyStats->addWidget(m_chart);

    connect(ui->filterSearch, &QLineEdit::textChanged, this, &ClientsWindow::rafraichir);
    connect(ui->filterStatut, &QComboBox::currentIndexChanged, this, &ClientsWindow::rafraichir);
    connect(ui->cbTri, &QComboBox::currentIndexChanged, this, &ClientsWindow::rafraichir);
    connect(ui->cbStat, &QComboBox::currentIndexChanged, this, &ClientsWindow::rafraichirStats);

    rafraichir();
}

ClientsWindow::~ClientsWindow() { delete ui; }

QList<QAbstractButton *> ClientsWindow::navButtons() const
{
    return { ui->btnAccueil, ui->btnEmployes, ui->btnProduits, ui->btnCommandes,
             ui->btnClients, ui->btnFournisseurs, ui->btnEquipements };
}

QSqlQueryModel *ClientsWindow::modeleCourant()
{
    const QString statut = ui->filterStatut->currentIndex() == 0 ? QString() : ui->filterStatut->currentText();
    return Client::afficher(ui->filterSearch->text(), statut,
                            ui->cbTri->currentData().toString(), m_croissant);
}

void ClientsWindow::rafraichir()
{
    std::unique_ptr<QSqlQueryModel> m(modeleCourant());
    while (m->canFetchMore()) m->fetchMore();

    auto *t = ui->clientsTable;
    t->setRowCount(m->rowCount());
    for (int r = 0; r < m->rowCount(); ++r) {
        const QString id = m->data(m->index(r, 0)).toString();
        for (int c = 0; c < 5; ++c)
            t->setItem(r, c, new QTableWidgetItem(m->data(m->index(r, c)).toString()));

        const bool actif = m->data(m->index(r, 5)).toString() == "Actif";
        auto *badge = new QLabel(actif ? "● Actif" : "● Inactif");
        badge->setAlignment(Qt::AlignCenter);
        badge->setFixedHeight(20);
        badge->setStyleSheet(actif ? "background:#E1F5EA;color:#1E8E5A;border-radius:10px;padding:0 8px;font-size:10px;font-weight:bold;"
                                   : "background:#FDE3E3;color:#C0392B;border-radius:10px;padding:0 8px;font-size:10px;font-weight:bold;");
        auto *wb = new QWidget; auto *hb = new QHBoxLayout(wb);
        hb->setContentsMargins(4, 0, 4, 0); hb->addWidget(badge);
        t->setCellWidget(r, 5, wb);

        auto *btnM = new QToolButton; btnM->setIcon(QIcon(":/icons/a_edit.png")); btnM->setToolTip("Modifier");
        auto *btnS = new QToolButton; btnS->setIcon(QIcon(":/icons/a_trash.png")); btnS->setToolTip("Supprimer");
        for (auto *b : {btnM, btnS}) { b->setIconSize(QSize(16, 16)); b->setCursor(Qt::PointingHandCursor); }
        if (m_lectureSeule) {
            btnM->setEnabled(false); btnS->setEnabled(false);
            btnM->setToolTip("Lecture seule"); btnS->setToolTip("Lecture seule");
        }
        connect(btnM, &QToolButton::clicked, this, [this, id] { modifierClient(id); });
        connect(btnS, &QToolButton::clicked, this, [this, id] { supprimerClient(id); });
        auto *wa = new QWidget; auto *ha = new QHBoxLayout(wa);
        ha->setContentsMargins(2, 0, 2, 0); ha->setSpacing(0); ha->addWidget(btnM); ha->addWidget(btnS);
        t->setCellWidget(r, 6, wa);
    }
    ui->emptyLabel->setText(QString("Affichage de %1 client(s) sur %2").arg(m->rowCount()).arg(Client::compter()));

    ui->lblTotal->setText(QString::number(Client::compter()));
    ui->lblNouveaux->setText(QString::number(Client::nouveaux(30)));
    ui->lblActifs->setText(QString::number(Client::compter("Actif")));
    ui->lblInactifs->setText(QString::number(Client::compter("Inactif")));
    rafraichirOffres();
    rafraichirCredit();
    rafraichirStats();
}

// ---------------- CRUD ----------------
void ClientsWindow::on_addButton_clicked()
{
    Client vide(Client::prochainId(), "", "", "", "", "Actif", QDate(2000, 1, 1), 0, 0);
    ClientDialog d(this, vide);
    if (d.exec() != QDialog::Accepted) return;
    if (!d.client().ajouter()) QMessageBox::critical(this, "Erreur", "Ajout échoué.");
    rafraichir();
}

void ClientsWindow::modifierClient(const QString &id)
{
    Client c;
    if (!Client::lire(id, c)) return;
    ClientDialog d(this, c);
    if (d.exec() != QDialog::Accepted) return;
    if (!d.client().modifier()) QMessageBox::critical(this, "Erreur", "Modification échouée.");
    rafraichir();
}

void ClientsWindow::supprimerClient(const QString &id)
{
    if (QMessageBox::question(this, "Confirmation", "Supprimer le client " + id + " ?") != QMessageBox::Yes) return;
    Client::supprimer(id);
    rafraichir();
}

// ---------------- Tri / export ----------------
void ClientsWindow::on_btnOrdre_clicked()
{
    m_croissant = !m_croissant;
    ui->btnOrdre->setText(m_croissant ? "↑ Croissant" : "↓ Décroissant");
    rafraichir();
}

void ClientsWindow::on_btnExport_clicked()
{
    const QString f = QFileDialog::getSaveFileName(this, "Exporter en PDF", "clients.pdf", "PDF (*.pdf)");
    if (f.isEmpty()) return;
    std::unique_ptr<QSqlQueryModel> m(modeleCourant());
    while (m->canFetchMore()) m->fetchMore();

    QString html = "<h2 align='center'>Liste des clients</h2>"
                   "<table border='1' cellspacing='0' cellpadding='5' width='100%'><tr>";
    for (int c = 0; c < m->columnCount(); ++c)
        html += "<th bgcolor='#EAF7F8'>" + m->headerData(c, Qt::Horizontal).toString() + "</th>";
    html += "</tr>";
    for (int r = 0; r < m->rowCount(); ++r) {
        html += "<tr>";
        for (int c = 0; c < m->columnCount(); ++c)
            html += "<td>" + m->data(m->index(r, c)).toString().toHtmlEscaped() + "</td>";
        html += "</tr>";
    }
    html += "</table>";
    QTextDocument doc; doc.setHtml(html);
    QPrinter p(QPrinter::HighResolution);
    p.setOutputFormat(QPrinter::PdfFormat);
    p.setOutputFileName(f);
    doc.print(&p);
    QMessageBox::information(this, "Export", "PDF créé avec succès.");
}

// ---------------- Statistiques ----------------
void ClientsWindow::rafraichirStats()
{
    m_chart->setData(Client::statistiques(ui->cbStat->currentData().toString()));
}

// ---------------- Métier innovant 1 : anniversaires & offres ----------------
void ClientsWindow::rafraichirOffres()
{
    vider(ui->lyOffres);
    const auto liste = Client::anniversaires(30);
    int n = 0;
    for (const Anniv &a : liste) {
        if (n++ == 3) break;
        auto *w = new QWidget; w->setFixedHeight(42);
        auto *h = new QHBoxLayout(w); h->setContentsMargins(0, 0, 0, 0);
        auto *v = new QVBoxLayout; v->setSpacing(0);
        auto *nom = new QLabel(a.nom); nom->setStyleSheet("font-weight:bold;font-size:12px;color:#164F55;");
        auto *info = new QLabel(QString("%1  ·  dans %2 jours").arg(a.date.toString("dd/MM")).arg(a.jours));
        info->setStyleSheet("color:#6D9297;font-size:11px;");
        v->addWidget(nom); v->addWidget(info);
        auto *b = new QPushButton("🎁 Offre"); b->setObjectName("btnOffre");
        b->setFixedSize(84, 28); b->setCursor(Qt::PointingHandCursor);
        const QString nomClient = a.nom;
        connect(b, &QPushButton::clicked, this, [this, nomClient] {
            QMessageBox::information(this, "Offre", "Offre d'anniversaire envoyée à " + nomClient + " 🎉");
        });
        h->addLayout(v, 1); h->addWidget(b);
        ui->lyOffres->addWidget(w);
    }
    if (liste.isEmpty()) {
        auto *l = new QLabel("Aucun anniversaire proche");
        l->setStyleSheet("color:#9AB4B7;font-size:12px;");
        ui->lyOffres->addWidget(l);
    }
    ui->lyOffres->addStretch();
}

// ---------------- Métier innovant 2 : plafond de crédit ----------------
void ClientsWindow::rafraichirCredit()
{
    vider(ui->lyCredit);
    int n = 0;
    for (const Client &c : Client::tous()) {
        if (n++ == 5) break;
        const double ratio = c.getPlafond() > 0 ? c.getCredit() / c.getPlafond() : 0;
        const bool depasse = c.getCredit() > c.getPlafond();
        const QString couleur = depasse ? "#E53935" : (ratio >= 0.7 ? "#F39C2D" : "#2E9E5B");

        auto *w = new QWidget; auto *v = new QVBoxLayout(w);
        v->setContentsMargins(0, 2, 0, 2); v->setSpacing(3);
        auto *h = new QHBoxLayout;
        auto *nom = new QLabel(c.getNom()); nom->setStyleSheet("font-weight:bold;font-size:12px;color:#164F55;");
        auto *val = new QLabel(QString("%1 DT / %2 DT").arg(c.getCredit(), 0, 'f', 0).arg(c.getPlafond(), 0, 'f', 0));
        val->setAlignment(Qt::AlignRight); val->setStyleSheet("font-size:11px;color:#57858A;");
        h->addWidget(nom); h->addWidget(val);
        auto *bar = new QProgressBar;
        bar->setRange(0, 100); bar->setValue(qMin(100, int(ratio * 100))); bar->setTextVisible(false);
        bar->setStyleSheet(QString("QProgressBar::chunk{background:%1;border-radius:4px;}").arg(couleur));
        v->addLayout(h); v->addWidget(bar);
        if (depasse) {
            auto *al = new QLabel("⛔ Dépassé : commandes à crédit bloquées");
            al->setStyleSheet("color:#E53935;font-size:10px;");
            v->addWidget(al);
        }
        ui->lyCredit->addWidget(w);
    }
    ui->lyCredit->addStretch();
}

void ClientsWindow::on_btnVerifier_clicked()
{
    QStringList items;
    for (const Client &c : Client::tous()) items << c.getId() + " - " + c.getNom();
    if (items.isEmpty()) return;
    bool ok;
    const QString choix = QInputDialog::getItem(this, "Commande à crédit", "Client :", items, 0, false, &ok);
    if (!ok) return;
    const double montant = QInputDialog::getDouble(this, "Commande à crédit", "Montant (DT) :", 0, 0, 1e7, 2, &ok);
    if (!ok) return;
    QString msg;
    const bool accepte = Client::verifierCredit(choix.section(" - ", 0, 0), montant, msg);
    accepte ? QMessageBox::information(this, "Crédit", msg) : QMessageBox::warning(this, "Crédit", msg);
}

void ClientsWindow::setLectureSeule(bool lectureSeule)
{
    m_lectureSeule = lectureSeule;
    ui->addButton->setEnabled(!lectureSeule);
    ui->addButton->setToolTip(lectureSeule ? QString::fromUtf8("Lecture seule : vous n'avez pas le droit de modifier les clients.") : QString());
    rafraichir();
}
