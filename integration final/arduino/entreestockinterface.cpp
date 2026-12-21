// =============================================================================
//  Entrée en stock (Arduino) : partie GRAPHIQUE
//    - bouton « Balance » sur la page Produits et dans les Actions rapides des Commandes
//    - fenêtre : connexion à l'Arduino, étiquette -> produit (ROUGE, BLEU, VERT, JAUNE),
//      poids d'une pièce, pièces du paquet en cours, journal des dépôts, essai sans Arduino
//    - après chaque dépôt : pages Produits / Commandes relues, notification (cloche)
//      quand un paquet est complet, avec les commandes en préparation qui attendent ce produit
//  La partie métier (QSerialPort + SQL) est dans entreestock.h / .cpp.
// =============================================================================
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "entreestock.h"
#include "fenetrearduino.h"
#ifdef AVEC_COMMANDE
#include "commande.h"
#endif

#include <QComboBox>
#include <QFont>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlQuery>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>



// Bouton d'une page (Produits, Commandes, Employés) : même style que « Imprimer », pastille d'état à gauche
static const char *STYLE_BOUTON_ARDUINO =
    "QPushButton{background:white;color:#13878A;border:1px solid #DCD2C1;border-radius:10px;"
    "font-family:'DS Manrope';font-size:13px;font-weight:bold;padding:0 14px;}"
    "QPushButton:hover{background:#F3EDE3;border-color:#13878A;}";

static QIcon pastilleEtat(bool connecte)
{
    QPixmap px(QSize(20, 20) * 2);
    px.setDevicePixelRatio(2);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    if (connecte) {
        p.setBrush(QColor(46, 158, 91, 60));
        p.drawEllipse(QPointF(10, 10), 8, 8);
    }
    p.setBrush(connecte ? QColor("#2E9E5B") : QColor("#C9C0B2"));
    p.drawEllipse(QPointF(10, 10), 4.5, 4.5);
    return QIcon(px);
}

// Couleur affichée pour chaque étiquette
static QString codeEtiquette(const QString &couleur)
{
    if (couleur == "ROUGE") return "#D64545";
    if (couleur == "BLEU") return "#2F6FD6";
    if (couleur == "VERT") return "#2E9E5B";
    if (couleur == "JAUNE") return "#D4A017";
    return "#9AA5A6";
}

// Texte du bouton : « ⚖ Balance » + point vert / gris selon la connexion
static void majBoutonBalance(QPushButton *b, bool connecte)
{
    if (!b) return;
    b->setText("  Balance");
    b->setIcon(pastilleEtat(connecte));
    b->setIconSize(QSize(20, 20));
    b->setToolTip(connecte ? "Balance Arduino connectée : étiquettes, poids, journal des dépôts"
                           : "Balance Arduino non connectée : cliquer pour la connecter");
}

void MainWindow::integrerBalanceArduino()
{
    QString erreur;
    if (!EntreeStock::preparerBase(&erreur))
        qWarning("Entree en stock : %s", qPrintable(erreur));

    m_balance = new EntreeStock(this);

    // ---- page Produits : bouton à gauche de « Imprimer » (placé par placerElementsProduits) ----
    m_btnBalanceProd = new QPushButton(ui->pageProduits);
    m_btnBalanceProd->setCursor(Qt::PointingHandCursor);
    m_btnBalanceProd->setStyleSheet(STYLE_BOUTON_ARDUINO);
    m_btnBalanceProd->resize(124, 38);
    m_btnBalanceProd->show();
    connect(m_btnBalanceProd, &QPushButton::clicked, this, &MainWindow::ouvrirBalanceArduino);

    // ---- page Commandes : sous « Exporter » dans les Actions rapides (placé par placerElementsCommandes) ----
    m_btnBalanceCmd = new QPushButton(ui->quickPanel);
    m_btnBalanceCmd->setCursor(Qt::PointingHandCursor);
    m_btnBalanceCmd->setStyleSheet(STYLE_BOUTON_ARDUINO);
    m_btnBalanceCmd->show();
    connect(m_btnBalanceCmd, &QPushButton::clicked, this, &MainWindow::ouvrirBalanceArduino);

    majBoutonBalance(m_btnBalanceProd, false);
    majBoutonBalance(m_btnBalanceCmd, false);
    connect(m_balance, &EntreeStock::etatChange, this, [this](bool connecte, const QString &) {
        majBoutonBalance(m_btnBalanceProd, connecte);
        majBoutonBalance(m_btnBalanceCmd, connecte);
    });
    connect(m_balance, &EntreeStock::depotTraite, this, &MainWindow::apresDepotArduino);

    placerElementsProduits();
#ifdef AVEC_COMMANDE
    placerElementsCommandes();
#endif

    // connexion automatique (silencieuse) un peu après l'ouverture de la fenêtre
    QTimer::singleShot(1500, this, [this]() { m_balance->connecter(); });
}

// Après chaque dépôt : les pages sont relues ; paquet complet -> notification + commandes qui l'attendent
void MainWindow::apresDepotArduino(const EntreeStock::Depot &d)
{
    if (d.ok && moduleActif(ui->pageProduits) && !m_pageForm)
        afficherProduits();
#ifdef AVEC_COMMANDE
    if (d.paquetComplet && moduleActif(ui->pageCommandes))
        afficherCommandes();

    if (!d.paquetComplet || !m_centreNotifs)
        return;

    // Module Commandes : commandes en préparation qui contiennent ce produit
    QStringList enAttente;
    QSqlQuery q;
    q.prepare("SELECT DISTINCT m.ID FROM COMMANDE m JOIN CONTENIR c ON c.ID_COMMANDE = m.ID "
              "WHERE c.ID_PRODUIT = ? AND m.STATUT = 'Préparation' ORDER BY m.ID");
    q.addBindValue(d.idProduit);
    if (q.exec())
        while (q.next())
            enAttente << q.value(0).toString();

    NotificationApp n;
    n.cle = QString("entree-stock-%1-%2").arg(d.idProduit).arg(d.date.toMSecsSinceEpoch());
    n.categorie = "stock";
    n.titre = "Paquet ajouté au stock : " + d.nomProduit;
    n.message = QString("Étiquette %1 · %2 pièce(s) pesée(s) · stock : %3 paquet(s)")
                    .arg(d.couleur).arg(d.piecesParPaquet).arg(d.stockPaquets);
    if (!enAttente.isEmpty())
        n.message += QString(" · en préparation : %1").arg(enAttente.join(", "));
    n.module = enAttente.isEmpty() ? "produits" : "commandes";
    n.cible = enAttente.isEmpty() ? QString::number(d.idProduit) : enAttente.first();
    n.date = d.date;
    m_centreNotifs->ajouter(n);
#endif
}

// =============================================================================
//  Fenêtre « Balance Arduino »
// =============================================================================
void MainWindow::ouvrirBalanceArduino()
{
    QDialog fenetre(this);
    fenetre.setWindowTitle("Entrée en stock : balance Arduino");
    const FenetreArduino::Cadre cadre = FenetreArduino::construire(
        fenetre, "balance", "Entrée en stock", "Balance + capteur de couleur (Arduino)",
        "Passez l'étiquette de couleur devant le capteur, puis posez la pièce sur la balance.\n\n"
        "Bonne étiquette + bon poids : la pièce est comptée. Paquet complet : +1 paquet en stock.",
        QSize(1120, 740));
    auto *racine = cadre.contenu;
    auto *etat = cadre.etat;
    auto *comboPort = cadre.port;
    auto *btnConnecter = cadre.connecter;
    racine->addWidget(FenetreArduino::entete("Étiquettes de couleur",
                                             "Chaque couleur correspond à un produit et au poids d'une pièce"));

    auto majConnexion = [=]() {
        const bool c = m_balance->estConnecte();
        etat->setText(c ? QString("<b style='color:#9BE7B5'>●</b> Arduino connecté sur <b>%1</b>").arg(m_balance->port())
                        : QString("<b style='color:#FFB38A'>●</b> Non connecté %1")
                              .arg(m_balance->derniereErreur().isEmpty() ? "" : "· " + m_balance->derniereErreur()));
        btnConnecter->setText(c ? "Déconnecter" : "Connecter");
        comboPort->setEnabled(!c);
        if (!c) {
            const QString avant = comboPort->currentText();
            comboPort->clear();
            comboPort->addItem("Détection automatique");
            comboPort->addItems(EntreeStock::portsDisponibles());
            const int i = comboPort->findText(avant);
            if (i >= 0) comboPort->setCurrentIndex(i);
        }
    };
    connect(btnConnecter, &QPushButton::clicked, &fenetre, [=]() {
        if (m_balance->estConnecte())
            m_balance->deconnecter();
        else
            m_balance->connecter(comboPort->currentIndex() > 0 ? comboPort->currentText() : QString());
        majConnexion();
    });
    connect(m_balance, &EntreeStock::etatChange, &fenetre, [=](bool, const QString &) { majConnexion(); });
    majConnexion();

    // ---------- Étiquettes : couleur -> produit + poids d'une pièce ----------
    auto *carteEtiquettes = new QFrame;
    carteEtiquettes->setObjectName("carte");
    auto *grille = new QGridLayout(carteEtiquettes);
    grille->setContentsMargins(20, 16, 20, 16);
    grille->setHorizontalSpacing(16);
    grille->setVerticalSpacing(10);
    const QStringList entetes = {"Étiquette", "Produit lié", "Poids d'une pièce", "Paquet en cours", "Stock"};
    for (int c = 0; c < entetes.size(); ++c) {
        auto *l = new QLabel(entetes[c].toUpper());
        l->setObjectName("enteteGrille");
        grille->addWidget(l, 0, c);
    }

    const QList<Produit> produits = Produit::lister();
    QList<QComboBox *> combos;
    QList<QDoubleSpinBox *> poids;
    QList<QLabel *> enCours, stocks;
    for (int i = 0; i < EntreeStock::COULEURS.size(); ++i) {
        const QString couleur = EntreeStock::COULEURS[i];
        auto *pastille = new QLabel(couleur);
        pastille->setAlignment(Qt::AlignCenter);
        pastille->setFixedSize(84, 26);
        pastille->setStyleSheet(QString("background:%1;color:white;border-radius:13px;font-weight:bold;")
                                    .arg(codeEtiquette(couleur)));
        auto *combo = new QComboBox;
        combo->addItem("— aucun produit —", 0);
        for (const Produit &p : produits)
            combo->addItem(QString("PRD-%1 · %2").arg(p.id(), 4, 10, QChar('0')).arg(p.nom()), p.id());
        combo->setMinimumWidth(260);
        auto *spin = new QDoubleSpinBox;
        spin->setRange(10, 20000);
        spin->setDecimals(0);
        spin->setSuffix(" g");
        spin->setValue(EntreeStock::poidsParDefaut(couleur));   // ROUGE 500 g, BLEU 250 g...
        auto *lEnCours = new QLabel("—");
        auto *lStock = new QLabel("—");
        grille->addWidget(pastille, i + 1, 0);
        grille->addWidget(combo, i + 1, 1);
        grille->addWidget(spin, i + 1, 2);
        grille->addWidget(lEnCours, i + 1, 3);
        grille->addWidget(lStock, i + 1, 4);
        combos << combo; poids << spin; enCours << lEnCours; stocks << lStock;
    }
    racine->addWidget(carteEtiquettes);

    // relit les étiquettes dans la base (après un enregistrement ou un dépôt)
    auto relire = [=](bool aussiChoix) {
        const QList<EntreeStock::Etiquette> liste = EntreeStock::etiquettes();
        for (int i = 0; i < liste.size(); ++i) {
            const EntreeStock::Etiquette &e = liste[i];
            if (aussiChoix) {
                const int idx = combos[i]->findData(e.idProduit);
                combos[i]->setCurrentIndex(idx >= 0 ? idx : 0);
                poids[i]->setValue(e.poidsPiece);
            }
            enCours[i]->setText(e.idProduit ? QString("%1 / %2 pièce(s)").arg(e.piecesRecues).arg(e.piecesParPaquet)
                                            : "—");
            stocks[i]->setText(e.idProduit ? QString("%1 paquet(s)").arg(e.stockPaquets) : "—");
        }
    };
    relire(true);

    // ---------- Journal + essai sans Arduino ----------
    auto *journal = new QListWidget;
    journal->setMinimumHeight(120);
    auto ajouterAuJournal = [=](const EntreeStock::Depot &d) {
        const QString icone = !d.ok ? "✕" : (d.paquetComplet ? "■" : "✓");
        auto *item = new QListWidgetItem(QString("%1  %2   %3").arg(d.date.toString("HH:mm:ss"), icone, d.message));
        item->setForeground(QColor(!d.ok ? "#C0392B" : (d.paquetComplet ? "#13878A" : "#3F7A58")));
        journal->insertItem(0, item);
    };
    for (int i = m_balance->journal().size() - 1; i >= 0; --i)
        ajouterAuJournal(m_balance->journal()[i]);
    connect(m_balance, &EntreeStock::depotTraite, &fenetre, [=](const EntreeStock::Depot &d) {
        ajouterAuJournal(d);
        relire(false);
    });
    // Ce que dit l'Arduino (en gris) : étiquette vue, zéro fait, balance muette...
    connect(m_balance, &EntreeStock::ligneRecue, &fenetre, [=](const QString &ligne) {
        if (ligne.startsWith("ART:") || ligne.startsWith(">>>"))
            return;                                   // déjà affiché comme dépôt
        if (!(ligne.startsWith("Etiquette vue") || ligne.startsWith("[ERR]") || ligne.startsWith("Tare")
              || ligne.startsWith("Balance") || ligne.startsWith("Panier") || ligne.startsWith("Pret")
              || ligne.startsWith("=====")))
            return;
        auto *item = new QListWidgetItem(QString("%1  ·  Arduino : %2")
                                             .arg(QTime::currentTime().toString("HH:mm:ss"), ligne));
        item->setForeground(QColor(ligne.startsWith("[ERR]") ? "#C0392B" : "#8C918A"));
        journal->insertItem(0, item);
        while (journal->count() > 200)
            delete journal->takeItem(journal->count() - 1);
    });
    racine->addWidget(FenetreArduino::section("Derniers dépôts"));
    racine->addWidget(journal, 1);

    auto *ligneEssai = new QHBoxLayout;
    ligneEssai->setSpacing(8);
    auto *comboEssai = new QComboBox;
    comboEssai->addItems(EntreeStock::COULEURS);
    comboEssai->addItem("INCONNUE");
    comboEssai->setFixedWidth(130);
    auto *spinEssai = new QDoubleSpinBox;
    spinEssai->setRange(0, 20000);
    spinEssai->setDecimals(0);
    spinEssai->setSuffix(" g");
    spinEssai->setFixedWidth(124);
    spinEssai->setValue(EntreeStock::poidsParDefaut(comboEssai->currentText()));
    connect(comboEssai, &QComboBox::currentTextChanged, &fenetre, [=](const QString &c) {
        spinEssai->setValue(EntreeStock::poidsParDefaut(c));
    });
    auto *btnEssai = new QPushButton("Simuler un dépôt");
    btnEssai->setToolTip("Essai sans Arduino : fait comme si cette étiquette et ce poids avaient été lus");
    ligneEssai->addWidget(new QLabel("Essai :"));
    ligneEssai->addWidget(comboEssai);
    ligneEssai->addWidget(spinEssai);
    ligneEssai->addWidget(btnEssai);
    ligneEssai->addStretch();
    connect(btnEssai, &QPushButton::clicked, &fenetre, [=]() {
        m_balance->traiterDepot(comboEssai->currentText(), spinEssai->value());
    });

    // ---------- Boutons ----------
    auto *ligneBas = ligneEssai;   // l'essai à gauche, « Enregistrer » à droite
    racine->addLayout(ligneBas);
    auto *btnEnregistrer = new QPushButton("Enregistrer les étiquettes");
    btnEnregistrer->setObjectName("principal");
    btnEnregistrer->setMinimumWidth(236);
    ligneBas->addStretch();
    ligneBas->addWidget(btnEnregistrer);
    connect(btnEnregistrer, &QPushButton::clicked, &fenetre, [=, &fenetre]() {
        // un produit ne peut avoir qu'une seule étiquette
        QMap<int, QString> dejaPris;
        for (int i = 0; i < combos.size(); ++i) {
            const int id = combos[i]->currentData().toInt();
            if (id == 0) continue;
            if (dejaPris.contains(id)) {
                QMessageBox::warning(&fenetre, "Étiquettes",
                                     QString("Le même produit est lié à %1 et à %2 : une étiquette par produit.")
                                         .arg(dejaPris[id], EntreeStock::COULEURS[i]));
                return;
            }
            dejaPris[id] = EntreeStock::COULEURS[i];
        }
        QString erreur;
        if (!EntreeStock::preparerBase(&erreur)) {
            QMessageBox::warning(&fenetre, "Étiquettes", "Base : " + erreur);
            return;
        }
        for (int i = 0; i < combos.size(); ++i)
            if (!EntreeStock::lier(EntreeStock::COULEURS[i], combos[i]->currentData().toInt(), poids[i]->value(),
                                   &erreur)) {
                QMessageBox::warning(&fenetre, "Étiquettes", "Base : " + erreur);
                return;
            }
        relire(true);
        QMessageBox::information(&fenetre, "Étiquettes", "Étiquettes enregistrées.");
    });

    fenetre.exec();
}
