// =============================================================================
//  Pointage RFID (Arduino) : partie GRAPHIQUE
//    - bouton « Badges RFID » dans la barre du haut (à gauche de la cloche)
//    - fenêtre : connexion au lecteur, badge -> employé, journal des passages, essai sans Arduino
//    - après chaque passage : page Présences relue (module Employés), notification (cloche)
//  La partie métier (QSerialPort + SQL) est dans pointagerfid.h / .cpp.
// =============================================================================
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "pointagerfid.h"
#include "fenetrearduino.h"
#include "commande.h"
#include "employeinterface.h"

#include <QComboBox>
#include <QFont>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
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

// Texte du bouton : « Badges RFID » + point vert / gris selon la connexion
static void majBoutonRfid(QPushButton *b, bool connecte)
{
    if (!b) return;
    b->setText("  Badges RFID");
    b->setIcon(pastilleEtat(connecte));
    b->setIconSize(QSize(20, 20));
    b->setToolTip(connecte ? "Lecteur RFID connecté : badges des employés, journal des passages"
                           : "Lecteur RFID non connecté : cliquer pour le connecter");
}

void MainWindow::integrerPointageRfid()
{
    QString erreur;
    if (!PointageRfid::preparerBase(&erreur))
        qWarning("Pointage RFID : %s", qPrintable(erreur));

    m_rfid = new PointageRfid(this);

    m_btnRfid = new QPushButton(ui->pageEmployes);   // page Employés, en haut à droite (placé par placerElementsEmployes)
    m_btnRfid->setCursor(Qt::PointingHandCursor);
    m_btnRfid->setStyleSheet(STYLE_BOUTON_ARDUINO);
    m_btnRfid->resize(150, 38);
    majBoutonRfid(m_btnRfid, false);
    m_btnRfid->show();
    connect(m_btnRfid, &QPushButton::clicked, this, &MainWindow::ouvrirPointageRfid);

    connect(m_rfid, &PointageRfid::etatChange, this, [this](bool connecte, const QString &) {
        majBoutonRfid(m_btnRfid, connecte);
    });
    connect(m_rfid, &PointageRfid::badgeTraite, this, &MainWindow::apresPointageRfid);

    // Pendant la recherche, les Arduino essayés sont réservés : si la balance n'a pas pu
    // se connecter à ce moment-là, elle réessaie quand la recherche est finie
    connect(m_rfid, &PointageRfid::rechercheTerminee, this, [this](bool) {
        if (m_balance && !m_balance->estConnecte())
            m_balance->connecter();
    });

    // connexion automatique (silencieuse), avant celle de la balance (1,5 s)
    QTimer::singleShot(300, this, [this]() { m_rfid->connecter(); });
}

// Après chaque passage : page Présences relue, notification (cloche)
void MainWindow::apresPointageRfid(const PointageRfid::Passage &p)
{
    if (m_employe && moduleActif(ui->pageEmployes))   // page Employés affichée : présences relues
        m_employe->actualiserTableau();

    if (!m_centreNotifs || (p.type != "ARRIVEE" && p.type != "DEPART" && p.type != "INCONNU"))
        return;
    NotificationApp n;
    n.cle = QString("rfid-%1-%2").arg(p.uid).arg(p.date.toMSecsSinceEpoch());
    n.categorie = "employe";
    n.titre = p.type == "ARRIVEE" ? "Arrivée : " + p.nomEmploye
              : p.type == "DEPART" ? "Départ : " + p.nomEmploye
                                   : "Badge inconnu : " + p.uid;
    n.message = p.message;
    n.module = "employes";
    n.cible = QString::number(p.idEmploye);
    n.date = p.date;
    m_centreNotifs->ajouter(n);
}

// =============================================================================
//  Fenêtre « Badges RFID »
// =============================================================================
void MainWindow::ouvrirPointageRfid()
{
    QDialog fenetre(this);
    fenetre.setWindowTitle("Pointage des employés : badges RFID");
    const FenetreArduino::Cadre cadre = FenetreArduino::construire(
        fenetre, "badge", "Pointage par badge", "Lecteur RFID RC522 + écran LCD (Arduino)",
        "L'employé passe son badge devant le lecteur.\n\n"
        "1er passage de la journée = arrivée, passage suivant = départ. L'écran du lecteur affiche la réponse.",
        QSize(1060, 700));
    auto *racine = cadre.contenu;
    auto *etat = cadre.etat;
    auto *comboPort = cadre.port;
    auto *btnConnecter = cadre.connecter;
    racine->addWidget(FenetreArduino::entete("Badges des employés",
                                             "Associez un badge à un employé : ses arrivées et départs se notent tout seuls"));

    auto majConnexion = [=]() {
        const bool c = m_rfid->estConnecte();
        if (c)
            etat->setText(QString("<b style='color:#9BE7B5'>●</b> Lecteur connecté sur <b>%1</b>").arg(m_rfid->port()));
        else if (m_rfid->enRecherche())
            etat->setText("<b style='color:#FFE08A'>●</b> Recherche du lecteur...");
        else
            etat->setText(QString("<b style='color:#FFB38A'>●</b> Non connecté %1")
                              .arg(m_rfid->derniereErreur().isEmpty() ? "" : "· " + m_rfid->derniereErreur()));
        btnConnecter->setText(c ? "Déconnecter" : "Connecter");
        btnConnecter->setEnabled(!m_rfid->enRecherche());
        comboPort->setEnabled(!c && !m_rfid->enRecherche());
        if (!c) {
            const QString avant = comboPort->currentText();
            comboPort->clear();
            comboPort->addItem("Détection automatique");
            comboPort->addItems(PointageRfid::portsDisponibles());
            const int i = comboPort->findText(avant);
            if (i >= 0) comboPort->setCurrentIndex(i);
        }
    };
    connect(btnConnecter, &QPushButton::clicked, &fenetre, [=]() {
        if (m_rfid->estConnecte())
            m_rfid->deconnecter();
        else
            m_rfid->connecter(comboPort->currentIndex() > 0 ? comboPort->currentText() : QString());
        majConnexion();
    });
    connect(m_rfid, &PointageRfid::etatChange, &fenetre, [=](bool, const QString &) { majConnexion(); });
    majConnexion();

    // ---------- Badge -> employé ----------
    auto *carteBadges = new QFrame;
    carteBadges->setObjectName("carte");
    auto *colBadges = new QVBoxLayout(carteBadges);
    colBadges->setContentsMargins(20, 16, 20, 16);
    colBadges->setSpacing(12);
    auto *dernier = new QLabel;
    colBadges->addWidget(dernier);
    auto *ligneAssoc = new QHBoxLayout;
    auto *comboEmploye = new QComboBox;
    comboEmploye->setMinimumWidth(200);
    comboEmploye->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    ligneAssoc->setSpacing(8);
    auto *btnAssocier = new QPushButton("Associer le badge lu");
    btnAssocier->setObjectName("principal");
    auto *btnRetirer = new QPushButton("Retirer");
    ligneAssoc->addWidget(new QLabel("Employé :"));
    ligneAssoc->addWidget(comboEmploye, 1);
    ligneAssoc->addWidget(btnAssocier);
    ligneAssoc->addWidget(btnRetirer);
    colBadges->addLayout(ligneAssoc);
    racine->addWidget(carteBadges);

    auto majDernier = [=]() {
        const QString uid = m_rfid->dernierUid();
        dernier->setText(uid.isEmpty()
                             ? "Dernier badge lu : <i>aucun</i> (passez un badge devant le lecteur)"
                             : QString("Dernier badge lu : <b>%1</b>").arg(uid));
        btnAssocier->setEnabled(!uid.isEmpty() && comboEmploye->count() > 0);
    };
    auto remplirEmployes = [=]() {
        const int avant = comboEmploye->currentData().toInt();
        comboEmploye->clear();
        for (const PointageRfid::Badge &b : PointageRfid::badges())
            comboEmploye->addItem(QString("%1  ·  %2").arg(b.nomEmploye,
                                                           b.uid.isEmpty() ? "sans badge" : "badge " + b.uid),
                                  b.idEmploye);
        const int i = comboEmploye->findData(avant);
        if (i >= 0) comboEmploye->setCurrentIndex(i);
        majDernier();
    };
    connect(btnAssocier, &QPushButton::clicked, &fenetre, [=, &fenetre]() {
        QString err;
        if (!PointageRfid::associer(comboEmploye->currentData().toInt(), m_rfid->dernierUid(), &err))
            QMessageBox::warning(&fenetre, "Badge RFID", "Association impossible :\n" + err);
        remplirEmployes();
    });
    connect(btnRetirer, &QPushButton::clicked, &fenetre, [=, &fenetre]() {
        QString err;
        if (!PointageRfid::associer(comboEmploye->currentData().toInt(), QString(), &err))
            QMessageBox::warning(&fenetre, "Badge RFID", "Impossible de retirer le badge :\n" + err);
        remplirEmployes();
    });
    remplirEmployes();

    // ---------- Journal des passages ----------
    racine->addWidget(FenetreArduino::section("Derniers passages"));
    auto *journal = new QListWidget;
    journal->setMinimumHeight(120);
    racine->addWidget(journal, 1);
    auto ajouterAuJournal = [=](const PointageRfid::Passage &p) {
        const QString icone = p.type == "ARRIVEE" ? "→" : p.type == "DEPART" ? "←" : p.type == "DEJA" ? "·" : "✕";
        auto *item = new QListWidgetItem(QString("%1   %2   %3").arg(p.date.toString("HH:mm:ss"), icone, p.message));
        item->setForeground(QColor(p.type == "ARRIVEE" ? "#3F7A58" : p.type == "DEPART" ? "#13878A"
                                   : p.type == "DEJA" ? "#8C918A" : "#C0392B"));
        journal->insertItem(0, item);
    };
    for (int i = m_rfid->journal().size() - 1; i >= 0; --i)
        ajouterAuJournal(m_rfid->journal()[i]);
    connect(m_rfid, &PointageRfid::badgeTraite, &fenetre, [=](const PointageRfid::Passage &p) {
        ajouterAuJournal(p);
        remplirEmployes();
    });

    // ---------- Essai sans Arduino ----------
    auto *ligneEssai = new QHBoxLayout;
    auto *uidEssai = new QLineEdit;
    uidEssai->setPlaceholderText("UID d'un badge, ex : A34F129B");
    auto *btnEssai = new QPushButton("Simuler un passage");
    auto *texteEssai = new QLabel("Essai sans lecteur :");
    ligneEssai->addWidget(texteEssai);
    ligneEssai->addWidget(uidEssai, 1);
    ligneEssai->addWidget(btnEssai);
    FenetreArduino::cacherEssai(&fenetre, {texteEssai, uidEssai, btnEssai});
    racine->addLayout(ligneEssai);
    connect(btnEssai, &QPushButton::clicked, &fenetre, [=]() {
        const QString uid = uidEssai->text().trimmed().toUpper();
        if (!uid.isEmpty())
            m_rfid->traiterBadge(uid);
    });


    fenetre.exec();
}
