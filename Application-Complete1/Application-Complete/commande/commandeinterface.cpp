#include "commandeinterface.h"
#include <QMimeData>
#include <QClipboard>
#include "parametres.h"
#include "designinterface.h"
#include "design.h"
#include "mainwindow.h"
#include "langue.h"
#include "ui_mainwindow.h"
#include "commande.h"
#include "produit.h"
#include "produitinterface.h"
#include <QElapsedTimer>
#include <QVariantAnimation>
#include <QApplication>
#include <QCalendarWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMap>
#include <QMenu>
#include <QMessageBox>
#include <QPageSize>
#include <QPainter>
#include <QPainterPath>
#include <QPdfWriter>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QStandardItemModel>
#include <QTableWidget>
#include <QTime>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QVariant>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QPieSeries>
#include <QtCharts/QPieSlice>
#include <algorithm>
#include <private/qzipwriter_p.h>
#include <cmath>
#include <vector>
#include <cstdlib>
#include <QImage>
#include <QMouseEvent>
#include <QProgressBar>
#include <QTabWidget>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGuiApplication>
#include <QAction>
#include <QInputDialog>
#include <QDoubleSpinBox>
#include <QToolTip>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QBarSet>
#include <QtCharts/QHorizontalBarSeries>
#include <QtCharts/QValueAxis>
#include <QtMath>
#ifdef AVEC_EQUIPEMENT
#include "equipementinterface.h"
#endif
#ifdef AVEC_FOURNISSEUR
#include "fournisseurinterface.h"
#endif
#ifdef AVEC_CLIENT
#include "client.h"   // adresseClient : adresse et position du client
#else
// projet sans le module Clients : les deux lectures utiles de la table CLIENTS
#include <QSqlQuery>
struct Client
{
    static QString contact(const QString &id, const QString &nomBoutique)
    {
        QSqlQuery q;
        q.prepare("SELECT RESPONSABLE FROM CLIENTS WHERE ID = :id");
        q.bindValue(":id", id);
        const QString r = q.exec() && q.next() ? q.value(0).toString().trimmed() : QString();
        return r.isEmpty() ? nomBoutique : r;
    }
};
static bool adresseClient(const QString &idClient, QString *adresse, double *lat, double *lon)
{
    QSqlQuery q;
    q.prepare("SELECT ADRESSE, LATITUDE, LONGITUDE FROM CLIENTS WHERE ID = :id");
    q.bindValue(":id", idClient);
    if (!q.exec() || !q.next()) return false;
    if (adresse) *adresse = q.value(0).toString();
    const bool aPosition = !q.value(1).isNull() && !q.value(2).isNull();
    if (lat) *lat = aPosition ? q.value(1).toDouble() : 0;
    if (lon) *lon = aPosition ? q.value(2).toDouble() : 0;
    return aPosition;
}
#endif

namespace {

//  PARTIE 4 : page Commandes

// MODULE COMMANDE : page de la liste + formulaire (ajout / modification) + détail
// Page « pageCommandes » de mainwindow.ui : liste des commandes + formulaire (formCommande).
// Toutes les requêtes SQL sont dans la classe métier Commande (commande.h / commande.cpp) ;
// le graphique « Répartition des commandes » est la classe CommandeChart (commandechart.cpp) ;
// les produits viennent de la classe Produit (module Produits), les clients de la table CLIENTS
// et les livreurs des employés dont le poste est « Livreur ».

QString montantCmd(double v) { return QLocale(QLocale::French).toString(v, 'f', 3); }

// Calendrier du filtre de date : s'ouvre sur le mois en cours quand aucune date n'est choisie
class OuvertureCalendrier : public QObject
{
public:
    explicit OuvertureCalendrier(QDateEdit *date) : QObject(date), m_date(date) {}
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (event->type() == QEvent::Show && m_date->date() == m_date->minimumDate())
            if (auto *cal = qobject_cast<QCalendarWidget *>(obj))
                cal->setCurrentPage(QDate::currentDate().year(), QDate::currentDate().month());
        return QObject::eventFilter(obj, event);
    }
private:
    QDateEdit *m_date;
};

// Icône « étiquette » des lignes du tableau et du menu
QIcon iconeEtiquette()
{
    return QIcon(QStringLiteral(":/icons/e_tag_teal.png"));
}

// Icône du module recolorée (pastilles des notifications)
QPixmap iconeTeinte(const QString &chemin, const QColor &couleur, int taille)
{
    QPixmap pix = QIcon(chemin).pixmap(taille, taille);
    QPainter p(&pix);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(pix.rect(), couleur);
    p.end();
    return pix;
}

// Texte précédé d'une icône du module (QLabel en texte riche)
QString texteIcone(const QString &icone, const QString &texte, int taille = 15)
{
    return QString("<img src=\"%1\" width=\"%2\" height=\"%2\" align=\"middle\">&nbsp;&nbsp;%3")
        .arg(icone).arg(taille).arg(texte.toHtmlEscaped());
}

// Ce qui change entre deux versions d'une commande (pour l'e-mail au client)
QStringList changementsCommande(const Commande &avant, const Commande &apres)
{
    const QLocale fr(QLocale::French);
    auto date = [](const QDate &d) { return d.isValid() ? d.toString("dd/MM/yyyy") : QString("—"); };
    auto texte = [](const QString &t) { return t.trimmed().isEmpty() ? QString("—") : t.trimmed(); };
    QStringList ch;
    auto comparer = [&ch](const QString &quoi, const QString &a, const QString &b) {
        if (a != b) ch << QString("%1 : %2 → %3").arg(quoi, a, b);
    };

    comparer("Statut de la commande", texte(avant.getStatut()), texte(apres.getStatut()));
    comparer("Paiement", texte(avant.getPaiement()), texte(apres.getPaiement()));

    // produits : ajoutés, retirés, quantité ou composition changée
    for (const LigneCommande &n : apres.getLignes()) {
        const LigneCommande *a = nullptr;
        for (const LigneCommande &l : avant.getLignes())
            if (l.idProduit == n.idProduit) a = &l;
        if (!a) ch << QString("Produit ajouté : %1 × %2 paquet(s)").arg(n.nom).arg(n.quantite);
        else if (a->quantite != n.quantite)
            ch << QString("%1 : %2 → %3 paquet(s)").arg(n.nom).arg(a->quantite).arg(n.quantite);
        else if (qAbs(a->prix - n.prix) > 0.0005)
            ch << QString("%1 : composition du paquet modifiée").arg(n.nom);
    }
    for (const LigneCommande &a : avant.getLignes()) {
        bool garde = false;
        for (const LigneCommande &n : apres.getLignes())
            if (n.idProduit == a.idProduit) garde = true;
        if (!garde) ch << QString("Produit retiré : %1").arg(a.nom);
    }
    if (qAbs(avant.getTotal() - apres.getTotal()) > 0.0005)
        ch << QString("Total : %1 DT → %2 DT").arg(fr.toString(avant.getTotal(), 'f', 3),
                                                   fr.toString(apres.getTotal(), 'f', 3));

    comparer("Date de livraison", date(avant.getDateLivraison()), date(apres.getDateLivraison()));
    comparer("Livreur", texte(avant.getLivreur()), texte(apres.getLivreur()));
    comparer("Adresse de livraison", texte(avant.getAdresse()), texte(apres.getAdresse()));
    comparer("Statut de la livraison", texte(avant.getStatutLivraison()), texte(apres.getStatutLivraison()));
    return ch;
}

// "XS 5 · S 10 · M 5" pour le détail d'une commande
QString compositionLisible(const QMap<QString, int> &compo)
{
    QStringList parties;
    for (const QString &t : Produit::TAILLES)
        if (compo.value(t) > 0)
            parties << QString("%1 %2").arg(t).arg(compo.value(t));
    return parties.isEmpty() ? QStringLiteral("—") : parties.join("  ·  ");
}

// Styles ajoutés au formulaire (lignes de produits avec composition du paquet)
const char *STYLE_LIGNES_CMD = R"(
QFrame[class="ligneCmd"]{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:14px;}
QFrame[class="ligneCmd"]:hover{border:1px solid #DCD2C1;}
QFrame[class="compoCmd"]{background:#FAF6EF;border:none;border-radius:10px;}
QLabel[class="compoTitreCmd"]{color:#13878A;font-size:11px;font-weight:bold;}
QLabel[class="tailleCmd"]{color:#5AA29B;font-size:10px;font-weight:bold;}
QFrame[class="compoCmd"] QSpinBox{background:white;border:1px solid #EAE2D5;border-radius:8px;padding:2px 4px;font-size:12px;}
QLabel[class="piecesCmd"]{color:#4B6461;font-size:11px;}
QLabel[class="etatStandardCmd"]{background:#F3EDE3;color:#13878A;border-radius:9px;padding:0 8px;font-size:10px;font-weight:bold;}
QLabel[class="etatPersoCmd"]{background:#FBEADB;color:#E2712B;border-radius:9px;padding:0 8px;font-size:10px;font-weight:bold;}
QToolButton[class="reinitCmd"]{background:transparent;color:#13878A;border:1px solid #DCD2C1;border-radius:8px;font-size:11px;font-weight:bold;padding:0 8px;}
QToolButton[class="reinitCmd"]:hover{background:#F3EDE3;}
QToolButton[class="reinitCmd"]:disabled{color:#7C9A96;border-color:#EAE2D5;}
)";

// Fenêtre « détail d'une commande »
const char *STYLE_DETAIL_CMD = R"(
QDialog{background:#FAF6EF;font-family:'DS Manrope';color:#16363A;}
QFrame#enteteDetail{background:#0F6F74;border:none;}
QLabel#titreDetail{color:white;font-size:20px;font-weight:bold;}
QLabel#sousTitreDetail{color:rgba(255,255,255,0.85);font-size:12px;}
QFrame[class="carteDetail"]{background:white;border:1px solid #EAE2D5;border-radius:14px;}
QLabel[class="sectionDetail"]{color:#13878A;font-size:13px;font-weight:bold;}
QLabel[class="cleDetail"]{color:#5AA29B;font-size:11px;font-weight:bold;}
QLabel[class="valeurDetail"]{color:#16363A;font-size:12px;}
QLabel[class="nomProduitDetail"]{color:#16363A;font-size:13px;font-weight:bold;}
QLabel[class="compoDetail"]{color:#4B6461;font-size:11px;}
QLabel[class="totalDetail"]{color:#13878A;font-size:13px;font-weight:bold;}
QLabel#grandTotalDetail{color:#13878A;font-family:'DS Playfair'; font-size:24px;font-weight:bold;}
QPushButton{background:#13878A;color:white;border:none;border-radius:10px;font-weight:bold;padding:9px 26px;}
QPushButton#modifierDetail{background:white;color:#13878A;border:1px solid #DCD2C1;}
QPushButton#annulerDetail{background:white;color:#B4432F;border:1px solid #F6E1DA;}
QPushButton#annulerDetail:hover{background:#F6E1DA;}
QLabel#verrouDetail{background:#F3EDE3;color:#4B6461;border-radius:10px;padding:8px 14px;font-size:12px;font-weight:bold;}
QScrollArea,QWidget#listeDetail{background:transparent;border:none;}
)";
} // namespace

void MainWindow::initialiserModuleCommandes()
{
    Commande::preparerBase();                  // colonne CONTENIR.COMPOSITION (paquet personnalisé)
    ServeurSuivi::instance().demarrer();       // nouveaux métiers : page de suivi ouverte par le QR code
    // le client agit depuis la page de suivi -> la boutique est prévenue (cloche + Windows + son)
    //   « bon »       : l'entreprise cliente a téléversé le cachet + la signature du bon de commande
    //   « reception » : le client a confirmé la réception (+ SMS de remerciement)
    ServeurSuivi::instance().setSurEvenement([this](const QString &id, const QString &evenement) {
        if (id.startsWith("DV-")) {               // devis confirmé / refusé par le client (module Produits)
            reponseDevisRecue(id, evenement);
            return;
        }
#ifdef AVEC_FOURNISSEUR
        if (id.startsWith("DA-")) {               // demande d'achat acceptée / refusée par le fournisseur
            if (m_fournisseurs) m_fournisseurs->reponseAchatRecue(id, evenement);
            QApplication::alert(this);
            return;
        }
#endif
        Commande c;
        const bool trouvee = c.chercher(id);
        if (evenement == "paiement") {            // moyen de paiement choisi par le client : à encaisser
            if (m_centreNotifs) {
                NotificationApp n;
                n.cle = "cmd-paiement-" + id + "-" + QString::number(QDateTime::currentMSecsSinceEpoch());
                n.categorie = "commande";
                n.titre = "Le client veut payer : " + id;
                n.message = QString("%1 · %2 DT · %3 : à encaisser")
                                .arg(c.getClient(), QLocale(QLocale::French).toString(resteDuCmd(c), 'f', 3), paiementAnnonce(id));
                n.module = "commandes";
                n.cible = id;
                n.date = QDateTime::currentDateTime();
                m_centreNotifs->ajouter(n);
            }
            Sons::jouer(Sons::Commande);
            QApplication::alert(this);
            return;
        }
        const bool bon = evenement == "bon";
        if (m_centreNotifs) {
            NotificationApp n;
            n.cle = (bon ? "cmd-bon-signe-" : "cmd-recue-") + id;
            n.categorie = bon ? "commande" : "livraison";
            const bool parLivreur = evenement == "livreur";
            n.titre = (bon ? "Bon de commande signé : " : parLivreur ? "Livrée et signée : " : "Réception confirmée : ") + id;
            const QString montant = QLocale(QLocale::French).toString(resteDuCmd(c), 'f', 3);
            if (bon)
                n.message = trouvee ? QString("%1 a téléversé son cachet et sa signature · commande confirmée (%2 DT)")
                                          .arg(c.getClient(), montant)
                                    : QString("Le client a signé le bon de commande");
            else if (parLivreur && trouvee) {
                // livré par le livreur : reçu par qui, et l'argent est-il encaissé ?
                const QString mode = modePaiementCommande(id);
                const QString paiement = c.getPaiement() == "Payé"
                                             ? QString("PAYÉE %1 DT%2").arg(montant, mode.isEmpty() ? QString() : " · " + mode)
                                         : c.getPaiement() == "À crédit"
                                             ? QString("à crédit : %1 DT ajoutés à son crédit").arg(montant)
                                             : QString("NON PAYÉE : %1 DT à encaisser").arg(montant);
                n.message = QString("%1 a reçu et signé sa commande · %2").arg(c.getClient(), paiement);
            } else
                n.message = trouvee ? QString("%1 a signé sur son téléphone · commande livrée (%2 DT)").arg(c.getClient(), montant)
                                    : QString("Le client a signé à la livraison");
            n.module = "commandes";
            n.cible = id;
            n.date = QDateTime::currentDateTime();
            m_centreNotifs->ajouter(n);        // cloche + notification Windows
        }
        if (!bon && trouvee && m_sms) m_sms->envoyer(c, "Livrée");   // métier 6 : SMS « commande livrée, merci »
        if (!bon && trouvee) envoyerFacture(id, true);   // facture signée : envoyée au client (module Produits)
        Sons::jouer(Sons::Commande);   // la guirlande est réservée à l'ajout d'une commande
        if (moduleActif(m_pageCommandes)) afficherCommandes();
        QApplication::alert(this);             // la barre des tâches clignote
    });
    m_pageCommandes = ui->pageCommandes;
    ui->formCommande->hide();                  // la liste est affichée au départ

    // Les styles [class="stat"], [class="panel"]... dépendent d'une propriété dynamique
    // posée par setupUi() après le premier polish : on réapplique le style de la page.
    const auto widgets = ui->zoneCommandes->findChildren<QWidget *>();
    for (QWidget *w : widgets) {
        w->style()->unpolish(w);
        w->style()->polish(w);
    }
    // Icônes posées par-dessus les cartes : transparentes à la souris
    for (QLabel *l : ui->zoneCommandes->findChildren<QLabel *>())
        if (l->objectName().startsWith("icon"))
            l->setAttribute(Qt::WA_TransparentForMouseEvents);

    // Graphique « Répartition des commandes »
    m_chartCmd = new CommandeChart(ui->distributionPanel);
    m_chartCmd->setGeometry(10, 34, 108, 108);
    m_chartCmd->show();
    m_chartCmd->setToolTip("Cliquez pour voir les statistiques");
    m_chartCmd->setClic([this] { afficherStatistiquesCmd(); });

    // recherche + filtres du tableau
    connect(ui->filterSearchCmd, &QLineEdit::textChanged, this, [this] { filtrerCommandes(); });
    connect(ui->filterStatus, &QComboBox::currentIndexChanged, this, [this] { filtrerCommandes(); });
    connect(ui->filterClient, &QComboBox::currentIndexChanged, this, [this] { filtrerCommandes(); });

    ui->filterClient->setToolTip("Commandes d'un seul client");

    // date : « Toutes les dates » ou « Depuis le ... » (calendrier)
    QDateEdit *dateFiltre = ui->filterDateCmd;
    dateFiltre->setCalendarPopup(true);
    dateFiltre->setMinimumDate(QDate(2000, 1, 1));
    dateFiltre->setSpecialValueText("Toutes les dates");
    dateFiltre->setDisplayFormat("'Depuis le' dd/MM/yyyy");
    dateFiltre->setDate(dateFiltre->minimumDate());
    dateFiltre->setToolTip("Afficher les commandes passées à partir de cette date");
    dateFiltre->calendarWidget()->setGridVisible(false);
    dateFiltre->calendarWidget()->installEventFilter(new OuvertureCalendrier(dateFiltre));
    auto *effacerDate = new QToolButton(dateFiltre);
    effacerDate->setText(QStringLiteral("×"));
    effacerDate->setToolTip("Toutes les dates");
    effacerDate->setCursor(Qt::PointingHandCursor);
    effacerDate->setStyleSheet("QToolButton{background:transparent;border:none;color:#5AA29B;font-size:15px;font-weight:bold;}"
                               "QToolButton:hover{color:#B4432F;}");
    effacerDate->setGeometry(dateFiltre->width() - 56, (dateFiltre->height() - 22) / 2, 22, 22);
    effacerDate->hide();
    connect(effacerDate, &QToolButton::clicked, this, [dateFiltre] { dateFiltre->setDate(dateFiltre->minimumDate()); });
    connect(dateFiltre, &QDateEdit::dateChanged, this, [this, dateFiltre, effacerDate](const QDate &d) {
        effacerDate->setVisible(d > dateFiltre->minimumDate());
        filtrerCommandes();
    });

    // La recherche du haut pilote la recherche des commandes quand le module est affiché
    connect(ui->topSearch, &QLineEdit::textChanged, this, [this](const QString &texte) {
        if (moduleActif(m_pageCommandes))
            ui->filterSearchCmd->setText(texte);
    });

    // Formulaire
    ui->formCommande->setStyleSheet(ui->formCommande->styleSheet() + STYLE_LIGNES_CMD);
    ui->dateCommandeCmd->setCalendarPopup(true);
    ui->dateLivraisonCmd->setCalendarPopup(true);
    ui->comboClientCmd->setPlaceholderText("Choisir un client...");
    ui->comboLivreurCmd->setPlaceholderText("Choisir un livreur...");

    // Livreur automatique : dès que l'adresse ou la date de livraison change, on choisit le livreur
    // de la même ville (sinon de la même région), le moins chargé ce jour-là (Commande::livreurAutomatique).
    // Si l'utilisateur choisit lui-même un livreur dans la liste, on ne le change plus.
    auto proposerLivreur = [this]() {
        if (m_modificationCmd || ui->comboLivreurCmd->property("choixManuel").toBool())
            return;
        const QString adresse = ui->lineAdresseCmd->text().trimmed();
        if (adresse.isEmpty())
            return;
        const LivreurPropose p = Commande::livreurAutomatique(adresse, ui->dateLivraisonCmd->date());
        const int index = ui->comboLivreurCmd->findData(p.id);
        if (p.id <= 0 || index < 0)
            return;
        ui->comboLivreurCmd->setCurrentIndex(index);
        ui->comboLivreurCmd->setToolTip("Choisi automatiquement : " + p.raison);
    };
    connect(ui->lineAdresseCmd, &QLineEdit::textChanged, this, proposerLivreur);
    connect(ui->dateLivraisonCmd, &QDateEdit::dateChanged, this, proposerLivreur);
    connect(ui->comboLivreurCmd, qOverload<int>(&QComboBox::activated), this, [this](int) {
        ui->comboLivreurCmd->setProperty("choixManuel", true);   // choix de l'utilisateur : on le garde
        ui->comboLivreurCmd->setToolTip("Livreur choisi à la main");
    });

    for (QPushButton *b : {ui->btnAjouterProduitCmd, ui->btnAnnulerCmd, ui->btnEnregistrerCmd})
        b->setCursor(Qt::PointingHandCursor);
    ui->labelColQuantiteCmd->setText("PAQUETS");
    ui->labelPaiementCmd->setText(texteIcone(":/icons/c_card.png", "Paiement", 14));

    // Boutons du bandeau du tableau : statistiques, historique, œil (masquer les commandes terminées)
    auto boutonBandeau = [this](const QString &texte, const QIcon &icone, int largeur, const QString &aide) {
        auto *b = new QToolButton(ui->ordersPanel);
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        b->setText(texte);
        b->setIcon(icone);
        b->setIconSize(QSize(16, 16));
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(aide);
        b->resize(largeur, 30);
        b->setStyleSheet("QToolButton{background:transparent;border:1px solid #EAE2D5;border-radius:8px;color:#13878A;"
                         "font-size:12px;font-weight:600;padding:0 8px;}"
                         "QToolButton:hover,QToolButton:checked{background:#F3EDE3;}");
        return b;
    };
    m_btnStatsCmd = boutonBandeau("Statistiques", QIcon(":/icons/p_pie.png"), 130, "Répartition des commandes et ventes par mois");
    connect(m_btnStatsCmd, &QToolButton::clicked, this, [this] { afficherStatistiquesCmd(); });
    m_btnCorbeilleCmd = boutonBandeau("Historique", DevisUi::iconeQt("historique", "#13878A"), 120,
                                      "Historique : ventes terminées (facture faite) et commandes supprimées");
    connect(m_btnCorbeilleCmd, &QToolButton::clicked, this, [this] { afficherCorbeilleCmd(true); });
    m_btnMasquerTermineesCmd = boutonBandeau("Masquer les terminées", QIcon(":/icons/c_eye_open.png"), 190,
                                             "Cacher les commandes livrées / annulées");
    m_btnMasquerTermineesCmd->setCheckable(true);
    connect(m_btnMasquerTermineesCmd, &QToolButton::toggled, this, [this](bool masque) {
        m_btnMasquerTermineesCmd->setIcon(QIcon(masque ? ":/icons/c_eye_off.png" : ":/icons/c_eye_open.png"));
        m_btnMasquerTermineesCmd->setText(masque ? "Terminées masquées" : "Masquer les terminées");
        filtrerCommandes();
    });

    // Cloche : notifications de toute l'application (commandes, clients, produits, stock, fournisseurs,
    // équipements, ventes). Relues chaque minute et juste après chaque opération.
    m_centreNotifs = new CentreNotifications(this);
    connect(m_centreNotifs, &CentreNotifications::changee, this, [this] { majBadgeNotifs(); });
    connect(m_centreNotifs, &CentreNotifications::nouvelles, this, [this](const QList<NotificationApp> &n) {
        if (!n.isEmpty()) Sons::jouer(Sons::Notification);   // nouvelle notification : petit son (module Paramètres)
        notifierWindows(n);
    });
    ui->btnNotifications->setCursor(Qt::PointingHandCursor);
    ui->badgeNotif->setAttribute(Qt::WA_TransparentForMouseEvents);
    connect(ui->btnNotifications, &QPushButton::clicked, this, [this] { afficherNotificationsCmd(); });
    auto *minuterie = new QTimer(this);
    connect(minuterie, &QTimer::timeout, this, [this] { actualiserNotificationsCmd(); });
    minuterie->start(60 * 1000);
    majBadgeNotifs();
    QTimer::singleShot(1500, this, [this] { actualiserNotificationsCmd(); });   // après la création de l'icône Windows

    // Statut de la commande <-> statut de la livraison : toujours synchronisés
    if (ui->comboStatutLivraisonCmd->findText("Annulée") < 0)
        ui->comboStatutLivraisonCmd->addItem("Annulée");
    ui->comboStatutCmd->setToolTip("Synchronisé avec le statut de la livraison");
    ui->comboStatutLivraisonCmd->setToolTip("Synchronisé avec le statut de la commande");
    connect(ui->comboStatutCmd, &QComboBox::currentTextChanged, this, [this] { synchroniserStatutsCmd(false); });
    connect(ui->comboStatutLivraisonCmd, &QComboBox::currentTextChanged, this, [this] { synchroniserStatutsCmd(true); });

    // ---- nouveaux métiers : paiement à crédit, remise de fidélité (pied du formulaire) ----
    if (ui->comboPaiementCmd->findText("À crédit") < 0)
        ui->comboPaiementCmd->addItem("À crédit");
    ui->comboPaiementCmd->setToolTip("« À crédit » : le montant s'ajoute au crédit du client, dans la limite de son plafond");
    m_infoClientCmd = new QLabel(ui->piedFormCmd);
    m_infoClientCmd->setTextFormat(Qt::RichText);
    m_infoClientCmd->setWordWrap(true);
    m_infoClientCmd->setStyleSheet("color:#16363A;font-family:'DS Manrope';font-size:12px;");
    connect(ui->comboPaiementCmd, &QComboBox::currentTextChanged, this, [this] { recalculerTotalCommande(); });

    initialiserMetiersCmd();                   // voix, OCR, étiquette, e-mail, notifications Windows
    initialiserListesCmd();                    // Commandes | Ventes | Livraisons (listescommandes.cpp)
    initialiserAdresseCarte();
}

namespace {

//  MÉTIERS AVANCÉS dans la fenêtre principale (classes : commande.h)

//  Bouton « Dicter » en note vocale : pilule de verre ; pendant l'écoute elle s'allonge,
//  un point rouge bat, des ondes bougent et un chrono tourne ; à la fin « ✓ Reçu · 0:04 ».
//  Le widget est large (LARGEUR_VOIX) mais seule la pilule dessinée (à droite) se clique.

const int LARGEUR_VOIX = 230, LARGEUR_VOIX_REPOS = 120;

class BoutonVoix : public QPushButton
{
public:
    explicit BoutonVoix(QWidget *parent) : QPushButton(parent)
    {
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_TranslucentBackground);
        m_anim = new QVariantAnimation(this);
        m_anim->setEasingCurve(QEasingCurve::OutBack);
        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_ouvert = v.toDouble(); update(); });
        m_tic.setInterval(33);
        connect(&m_tic, &QTimer::timeout, this, [this] { update(); });
    }
    void ecoute()   // le micro s'ouvre
    {
        m_etat = Ecoute;
        m_chrono.start();
        m_tic.start();
        ouvrir(1.0, 520);
    }
    void fini(bool recu)   // texte reconnu (true) ou erreur (false)
    {
        const int sec = m_etat == Ecoute ? int(m_chrono.elapsed() / 1000) : 0;
        m_duree = QString("%1:%2").arg(sec / 60).arg(sec % 60, 2, 10, QChar('0'));
        if (!recu) { m_etat = Repos; m_tic.stop(); ouvrir(0.0, 380); return; }
        m_etat = Recu;
        ouvrir(0.55, 420);
        QTimer::singleShot(1800, this, [this] {
            if (m_etat != Recu) return;
            m_etat = Repos;
            m_tic.stop();
            ouvrir(0.0, 420);
        });
    }
protected:
    bool hitButton(const QPoint &pos) const override { return pilule().contains(pos); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = pilule();
        const double ray = r.height() / 2;
        const double t = m_chrono.isValid() ? m_chrono.elapsed() / 1000.0 : 0;
        const bool survol = underMouse() && m_etat == Repos;
        // verre : clair sur le bandeau pétrole au repos, fumé et teinté de rouge pendant l'écoute
        const double k = m_etat == Repos ? qBound(0.0, m_ouvert, 1.0) : 1.0;
        QLinearGradient verre(r.topLeft(), r.bottomLeft());
        if (m_etat == Recu) {
            verre.setColorAt(0, QColor(29, 161, 159, 235));
            verre.setColorAt(1, QColor(15, 111, 116, 235));
        } else {
            // blanc translucide au repos -> pétrole profond (couleur de l'application) en écoute
            auto vers = [k](double a, double b) { return a + (b - a) * k; };
            verre.setColorAt(0, QColor::fromRgbF(vers(1, 0.06), vers(1, 0.36), vers(1, 0.38), survol ? 0.30 : vers(0.18, 0.92)));
            verre.setColorAt(1, QColor::fromRgbF(vers(1, 0.03), vers(1, 0.22), vers(1, 0.24), survol ? 0.24 : vers(0.12, 0.95)));
        }
        if (m_etat == Ecoute) {   // halo rouge qui respire
            const double pulse = 0.5 + 0.5 * std::sin(t * 4);
            for (int i = 4; i >= 1; --i) {
                p.setPen(QPen(QColor(245, 154, 91, int(22 * pulse)), i * 2.0));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(r, ray, ray);
            }
        }
        p.setPen(QPen(m_etat == Ecoute ? QColor(245, 154, 91, 170) : QColor(255, 255, 255, 128), 1));
        p.setBrush(verre);
        p.drawRoundedRect(r, ray, ray);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 34));   // reflet
        p.drawRoundedRect(QRectF(r.left() + 10, r.top() + 3, r.width() - 20, r.height() * 0.36), ray * 0.5, ray * 0.5);

        QFont f = font();
        f.setPixelSize(12);
        f.setBold(true);
        p.setFont(f);
        if (m_etat == Repos) {
            // micro + « Dicter »
            const QPointF c(r.left() + 22, r.center().y());
            p.setPen(Qt::NoPen);
            p.setBrush(Qt::white);
            p.drawRoundedRect(QRectF(c.x() - 4, c.y() - 9, 8, 12), 4, 4);
            p.setPen(QPen(Qt::white, 1.6, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            p.drawArc(QRectF(c.x() - 7, c.y() - 7, 14, 12), 200 * 16, 140 * 16);
            p.drawLine(c + QPointF(0, 5), c + QPointF(0, 9));
            p.setPen(Qt::white);
            p.drawText(r.adjusted(36, 0, -10, 0), Qt::AlignVCenter | Qt::AlignLeft, Langue::tr(QStringLiteral("Dicter")));
            return;
        }
        if (m_etat == Recu) {
            p.setPen(QPen(Qt::white, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const QPointF c(r.left() + 20, r.center().y());
            QPainterPath coche;
            coche.moveTo(c + QPointF(-5, 0));
            coche.lineTo(c + QPointF(-1, 4));
            coche.lineTo(c + QPointF(6, -4));
            p.drawPath(coche);
            p.setPen(Qt::white);
            p.drawText(r.adjusted(32, 0, -8, 0), Qt::AlignVCenter | Qt::AlignLeft, QString::fromUtf8("Reçu · %1").arg(m_duree));
            return;
        }
        // écoute : point rouge qui bat, ondes, chrono
        const double pulse = 0.5 + 0.5 * std::sin(t * 6);
        const QPointF point(r.left() + 18, r.center().y());
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(226, 113, 43, int(80 * pulse)));
        p.drawEllipse(point, 8, 8);
        p.setBrush(QColor("#F59A5B"));
        p.drawEllipse(point, 4.5, 4.5);
        const QRectF zone(r.left() + 34, r.top() + 6, r.width() - 34 - 50, r.height() - 12);
        if (zone.width() > 20) {
            const int n = int(zone.width() / 5);
            for (int i = 0; i < n; ++i) {
                const double x = zone.left() + i * 5 + 2;
                const double milieu = 1 - std::abs((i - n / 2.0) / (n / 2.0));   // plus haut au centre
                const double a = 0.25 + 0.75 * std::abs(std::sin(t * 7.3 + i * 0.9) * std::sin(t * 3.1 + i * 0.37));
                const double h = qMax(2.0, zone.height() * a * (0.35 + 0.65 * milieu));
                // centre orange de l'atelier, bords menthe
                const QColor bord("#BFE3DA"), coeur("#F59A5B");
                QColor c = QColor::fromRgbF(bord.redF() + (coeur.redF() - bord.redF()) * milieu,
                                            bord.greenF() + (coeur.greenF() - bord.greenF()) * milieu,
                                            bord.blueF() + (coeur.blueF() - bord.blueF()) * milieu, 0.6 + 0.4 * milieu);
                p.setPen(QPen(c, 2.4, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(QPointF(x, zone.center().y() - h / 2), QPointF(x, zone.center().y() + h / 2));
            }
        }
        const int sec = int(t);
        p.setPen(QColor("#FFFDF8"));
        p.drawText(QRectF(r.right() - 50, r.top(), 40, r.height()), Qt::AlignVCenter | Qt::AlignRight,
                   QString("%1:%2").arg(sec / 60).arg(sec % 60, 2, 10, QChar('0')));
    }
private:
    enum Etat { Repos, Ecoute, Recu };
    QRectF pilule() const
    {
        const double l = LARGEUR_VOIX_REPOS + (width() - 4 - LARGEUR_VOIX_REPOS) * qMax(0.0, m_ouvert);
        return QRectF(width() - 2 - l, 1, l, height() - 2);
    }
    void ouvrir(double cible, int ms)
    {
        m_anim->stop();
        m_anim->setDuration(ms);
        m_anim->setStartValue(m_ouvert);
        m_anim->setEndValue(cible);
        m_anim->start();
    }
    Etat m_etat = Repos;
    double m_ouvert = 0;
    QString m_duree;
    QElapsedTimer m_chrono;
    QTimer m_tic;
    QVariantAnimation *m_anim = nullptr;
};
} // namespace

void MainWindow::initialiserMetiersCmd()
{
    // ---- Métiers 1 et 2 : boutons « Dicter » et « Lire un bon » dans l'en-tête du formulaire ----
    const QString styleEntete = QStringLiteral(
        "QPushButton{background:rgba(255,255,255,0.18);border:1px solid rgba(255,255,255,0.5);border-radius:16px;"
        "color:white;font-size:12px;font-weight:bold;}"
        "QPushButton:hover{background:rgba(255,255,255,0.30);}"
        "QPushButton:disabled{color:rgba(255,255,255,0.7);}");
    m_btnVoix = new BoutonVoix(ui->enteteFormCmd);   // note vocale (dessinée)
    m_btnVoix->setGeometry(630, 27, LARGEUR_VOIX, 34);
    m_btnVoix->setToolTip(QStringLiteral("Dicter la commande au micro, ex. : « client Amira, deux robes et un kaftan, payé »"));
    m_btnOcr = new QPushButton(QIcon(":/icons/e_camera.png"), QStringLiteral(" Lire un bon"), ui->enteteFormCmd);
    m_btnOcr->setGeometry(770, 27, 140, 34);
    m_btnOcr->setToolTip(QStringLiteral("Lire la photo d'un bon de commande (vous pouvez aussi glisser l'image sur la page)"));
    m_btnOcr->setStyleSheet(styleEntete);
    m_btnOcr->setCursor(Qt::PointingHandCursor);
    connect(m_btnVoix, &QPushButton::clicked, this, [this] { ecouterCommande(); });
    connect(m_btnOcr, &QPushButton::clicked, this, [this] { choisirImageBon(); });

    m_voix = new CommandeVocale(this);
    connect(m_voix, &CommandeVocale::pret, this, [this] {       // les ondes ne bougent que quand le micro écoute
        static_cast<BoutonVoix *>(m_btnVoix)->ecoute();
        ui->labelSousTitreFormCmd->setText("Parlez maintenant, ex. : " + exempleDictee());
    });
    connect(m_voix, &CommandeVocale::texteReconnu, this, [this](const QString &texte) {
        m_btnVoix->setEnabled(true);
        static_cast<BoutonVoix *>(m_btnVoix)->fini(true);
        appliquerDictee(texte, QStringLiteral("<img src=\":/icons/e_mic.png\" width=\"14\" height=\"14\">"));
    });
    connect(m_voix, &CommandeVocale::erreur, this, [this](const QString &message) {
        m_btnVoix->setEnabled(true);
        static_cast<BoutonVoix *>(m_btnVoix)->fini(false);
        appliquerReglesFormulaireCmd();        // remet le texte d'aide de l'en-tête
        Fenetre::warning(this, QStringLiteral("Saisie vocale"), message);
    });

    m_ocr = new LecteurOCR(this);
    connect(m_ocr, &LecteurOCR::texteLu, this, [this](const QString &texte) {
        m_btnOcr->setEnabled(true);
        m_btnOcr->setText(QStringLiteral(" Lire un bon"));
        appliquerDictee(texte, QStringLiteral("<img src=\":/icons/e_camera.png\" width=\"14\" height=\"14\">"));
    });
    connect(m_ocr, &LecteurOCR::erreur, this, [this](const QString &message) {
        m_btnOcr->setEnabled(true);
        m_btnOcr->setText(QStringLiteral(" Lire un bon"));
        appliquerReglesFormulaireCmd();
        Fenetre::warning(this, QStringLiteral("Lecture du bon"), message);
    });
    setAcceptDrops(true);

    // ---- Métier 4 : notifications Windows (icône à côté de l'horloge) ----
    m_notifWindows = new NotificationsCommandes(this);
    // « Vérifier maintenant » : les mêmes alertes que la cloche (stock, retards, commandes qui attendent...)
    connect(m_notifWindows, &NotificationsCommandes::verificationDemandee, this, [this] {
        m_centreNotifs->verifier();
        QStringList alertes;
        for (const NotificationApp &n : m_centreNotifs->liste())
            if (n.situation) alertes << n.titre;
        if (alertes.isEmpty()) {
            m_notifWindows->notifier("Dar el san3aa", "Rien à signaler : stock, livraisons et commandes à jour.");
            return;
        }
        QString message = alertes.mid(0, 4).join('\n');   // Windows n'affiche qu'une notification à la fois
        if (alertes.size() > 4) message += QString("\n… et %1 autre(s)").arg(alertes.size() - 4);
        m_notifWindows->notifier(QString("Dar el san3aa : %1 alerte(s)").arg(alertes.size()), message, QSystemTrayIcon::Warning);
    });

    // message de réussite : notification Windows si possible, sinon fenêtre
    auto informer = [this](const QString &titre, const QString &message) {
        if (m_notifWindows && m_notifWindows->disponible()) m_notifWindows->notifier(titre, message);
        else Fenetre::information(this, titre, message);
    };

    // ---- Métier 5 : e-mail au client ----
    m_mail = new MailLivraison(this);
    connect(m_mail, &MailLivraison::envoye, this, [informer](const QString &client, const QString &adresse) {
        informer(QStringLiteral("E-mail envoyé"),
                 QStringLiteral("%1 a été prévenu(e) par e-mail (%2).").arg(client, adresse));
    });
    connect(m_mail, &MailLivraison::erreur, this, [this](const QString &message) {
        Fenetre::warning(this, QStringLiteral("E-mail non envoyé"), message);
    });

    // ---- Métier 6 : SMS au client (Tunisie SMS) ----
    m_sms = new SmsCommande(this);
    connect(m_sms, &SmsCommande::envoye, this, [informer](const QString &client, const QString &mobile) {
        informer(QStringLiteral("SMS envoyé"),
                 QStringLiteral("%1 a été prévenu(e) par SMS (+%2).").arg(client, mobile));
    });
    connect(m_sms, &SmsCommande::erreur, this, [this](const QString &message) {
        Fenetre::warning(this, QStringLiteral("SMS non envoyé"), message);
    });

    journalEnvoi("--- demarrage : e-mail " + QString(MailLivraison::configure() ? "configure" : "NON configure")
                 + ", SMS " + QString(SmsCommande::configure() ? "configure" : "NON configure"));
}

//  Métier 1 : saisie à la voix (bouton « Dicter ») -> CommandeVocale, puis appliquerDictee()
// Exemple fait avec un vrai client et de vrais produits en stock : la phrase montrée marche telle quelle
QString MainWindow::exempleDictee() const
{
    QString client = "Amira";
    for (int i = 0; i < ui->comboClientCmd->count(); ++i)
        if (!ui->comboClientCmd->itemData(i).toString().isEmpty()) { client = ui->comboClientCmd->itemText(i).section("  (", 0, 0); break; }
    QStringList noms;
    for (const Produit &p : m_produitsCmd)
        if (p.stockPaquets() >= 2 && noms.size() < 2) noms << p.nom().toLower();
    if (noms.size() < 2) return QString("« client %1, deux paquets, payé »").arg(client);
    return QString("« client %1, deux %2 et un %3, payé »").arg(client, noms[0], noms[1]);
}

void MainWindow::ecouterCommande()
{
    if (m_voix->enEcoute()) return;
    if (ui->formCommande->isHidden())
        ouvrirFormulaireCommande();
    if (!Commande::produitsModifiables(m_statutInitialCmd)) {
        Fenetre::information(this, "Saisie vocale", "Cette commande est expédiée : ses produits ne changent plus.");
        return;
    }
    m_btnVoix->setEnabled(false);
    ui->labelSousTitreFormCmd->setText(QStringLiteral("Ouverture du micro, un instant…"));

    QStringList clients;                       // clients de la table CLIENTS (liste du formulaire)
    for (int i = 0; i < ui->comboClientCmd->count(); ++i) {
        const QString t = ui->comboClientCmd->itemText(i);
        clients << (t.contains("  (") ? t.left(t.lastIndexOf("  (")) : t);
    }
    m_voix->ecouter(clients, m_produitsCmd);
}

//  Métier 2 : lecture d'un bon de commande en image (OCR) -> LecteurOCR, puis appliquerDictee()
void MainWindow::choisirImageBon()
{
    const QString chemin = QFileDialog::getOpenFileName(this, Langue::tr(QStringLiteral("Image du bon de commande")), QString(),
                                                        QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp *.gif *.tif *.tiff)"));
    if (!chemin.isEmpty())
        lireImage(chemin);
}

void MainWindow::lireImage(const QString &chemin)
{
    if (m_ocr->enCours() || !m_btnOcr->isEnabled()) return;
    if (ui->formCommande->isHidden())
        ouvrirFormulaireCommande();
    if (!Commande::produitsModifiables(m_statutInitialCmd)) {
        Fenetre::information(this, "Lecture du bon", "Cette commande est expédiée : ses produits ne changent plus.");
        return;
    }
    m_btnOcr->setEnabled(false);
    m_btnOcr->setText(QStringLiteral(" Lecture…"));
    ui->labelSousTitreFormCmd->setText(QStringLiteral("Lecture du bon de commande en cours…"));
    m_ocr->lire(chemin);
}

// glisser l'image d'un bon sur la fenêtre, quand le module Commandes est affiché
void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (moduleActif(m_pageCommandes) && Droits::peut("commande", Droits::Modifier) && !urls.isEmpty() && LecteurOCR::estImage(urls.first().toLocalFile()))
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (urls.isEmpty() || !moduleActif(m_pageCommandes) || !Droits::peut("commande", Droits::Modifier)) return;
    event->acceptProposedAction();
    const QString chemin = urls.first().toLocalFile();
    QTimer::singleShot(0, this, [this, chemin] { lireImage(chemin); });   // après la fin du glisser-déposer
}

// Texte dicté ou lu sur l'image -> client, produits, paiement du formulaire
// (le statut n'est pas pris : une nouvelle commande commence toujours en « Préparation »)
void MainWindow::appliquerDictee(const QString &texte, const QString &source)
{
    const CommandeDictee d = CommandeVocale::analyser(texte, m_produitsCmd);

    // ---- client : on le cherche dans la liste (table CLIENTS) ----
    QStringList noms;
    for (int i = 0; i < ui->comboClientCmd->count(); ++i) {
        const QString t = ui->comboClientCmd->itemText(i);
        noms << (t.contains("  (") ? t.left(t.lastIndexOf("  (")) : t);
    }
    const int indexClient = CommandeVocale::trouverClient(texte, d.client, noms);
    if (indexClient >= 0) {
        const QSignalBlocker bloc(ui->comboClientCmd);   // pas de question « client déjà connu » ici
        ui->comboClientCmd->setCurrentIndex(indexClient);
        const QString ville = m_villesClientsCmd.value(ui->comboClientCmd->itemData(indexClient).toString());
        if (!ville.isEmpty() && (ui->lineAdresseCmd->text().isEmpty() || !m_modificationCmd))
            { ui->lineAdresseCmd->setText(ville); m_gpsCmd.clear(); }
    }
    if (!d.paiement.isEmpty() && d.paiement != "Remboursé") ui->comboPaiementCmd->setCurrentText(d.paiement);

    // ---- produits : quantité limitée au stock disponible ----
    QStringList pasAssez;
    if (!d.lignes.isEmpty()) {
        for (const LigneProduitCmd &l : std::as_const(m_lignesCmd))
            delete l.cadre;
        m_lignesCmd.clear();
        for (const LigneCommande &l : d.lignes) {
            int dispo = 0;
            for (const Produit &p : std::as_const(m_produitsCmd))
                if (p.id() == l.idProduit) dispo = p.stockPaquets() + m_reserveCmd.value(p.id());
            if (dispo <= 0) {
                pasAssez << QString("%1 (rupture de stock)").arg(l.nom);
                continue;
            }
            if (l.quantite > dispo)
                pasAssez << QString("%1 (%2 demandé(s), %3 disponible(s))").arg(l.nom).arg(l.quantite).arg(dispo);
            ajouterLigneProduitCommande(l.idProduit, qMin(l.quantite, dispo));
        }
        if (m_lignesCmd.isEmpty())
            ajouterLigneProduitCommande();
        recalculerTotalCommande();
    }

    QString court = texte.simplified();               // texte long (image) : on n'affiche que le début
    if (court.size() > 60) court = court.left(60) + QStringLiteral("…");
    ui->labelSousTitreFormCmd->setText(QStringLiteral("%1 Compris : « %2 » — vérifiez puis enregistrez.").arg(source, court.toHtmlEscaped()));
    ui->labelSousTitreFormCmd->setToolTip(texte);

    if (!pasAssez.isEmpty())
        Fenetre::warning(this, QStringLiteral("Stock insuffisant"),
                             QStringLiteral("Quantité ajustée au stock disponible :\n• ") + pasAssez.join("\n• "));
    if (indexClient < 0 && !d.client.isEmpty())
        Fenetre::information(this, QStringLiteral("Client"),
                                 QStringLiteral("Le client « %1 » n'est pas dans la table CLIENTS.\n"
                                                "Choisissez-le dans la liste (ou ajoutez-le dans le module Clients).")
                                     .arg(d.client));
    else if (indexClient < 0 && d.lignes.isEmpty())
        Fenetre::information(this, QStringLiteral("Saisie"),
                                 QStringLiteral("Je n'ai reconnu ni client ni produit dans :\n« %1 »\n\n"
                                                "Essayez : %2.").arg(texte, exempleDictee()));
}

//  Métier 3 : étiquette d'expédition + code-barres (icône étiquette du tableau, menu clic droit,
//             bouton « Étiquette » de la fiche détail) -> classe EtiquetteCommande
void MainWindow::imprimerEtiquette(const QString &idCommande)
{
    EtiquetteCommande e(idCommande, this);
    if (!e.estValide()) {
        Fenetre::warning(this, QStringLiteral("Commande introuvable"), QStringLiteral("Cette commande n'existe plus."));
        afficherCommandes();
        return;
    }
    e.exec();
}

//  Métier 5 : le client est prévenu par e-mail (classe MailLivraison)
//             rien n'est envoyé si la modification ne change rien pour le client
// adresse internet en train de démarrer : on l'attend (90 s au plus) pour que les liens de l'e-mail marchent partout
static void quandLienPret(QObject *parent, const std::function<void()> &action, int attente = 0)
{
    if (!ServeurSuivi::instance().tunnelEnDemarrage() || attente >= 90) {
        action();
        return;
    }
    QTimer::singleShot(1000, parent, [parent, action, attente] { quandLienPret(parent, action, attente + 1); });
}

// Après « Enregistrer » dans le formulaire (ajout ou modification)
void MainWindow::prevenirClient(const Commande &C, const Commande &ancienne, bool modification)
{
    const QStringList changements = modification ? changementsCommande(ancienne, C) : QStringList();
    journalEnvoi(QString("Enregistrement %1 (%2) : %3 changement(s)").arg(C.getId(), modification ? "modification" : "ajout").arg(changements.size()));
    if (modification && changements.isEmpty()) return;          // rien n'a changé : on ne dérange pas le client
    // seul le statut avance : la page de suivi le montre déjà, pas de deuxième e-mail
    const bool seulementStatut = modification && changements.size() == changements.filter(QRegularExpression("^Statut ")).size();

    // métier 6 : SMS (court) au client
    if (C.getStatut() != "Annulée" && C.getStatut() != "Livrée")
        m_sms->envoyer(C, modification ? "modification" : "ajout");
    else if (!modification || ancienne.getStatut() != C.getStatut())
        m_sms->envoyer(C, C.getStatut());

    // e-mail détaillé : commande annulée ou déjà livrée -> rien à annoncer par e-mail
    if (C.getStatut() == "Annulée" || C.getStatut() == "Livrée" || seulementStatut)
        return;
    if (!MailLivraison::configure()) {
        Fenetre::warning(this, QStringLiteral("E-mail non envoyé"),
                             QStringLiteral("Le client %1 n'a pas été prévenu par e-mail : le compte Gmail "
                                            "d'envoi n'est pas rempli (MailLivraison::EXPEDITEUR et "
                                            "le fichier cle_mail.txt).").arg(C.getClient()));
        return;
    }
    quandLienPret(this, [this, C, modification, changements] { m_mail->envoyer(C, modification, changements); });
}

// Préparation <-> Planifiée, En cours <-> En cours / Retardée, Livrée <-> Livrée, Annulée <-> Annulée
void MainWindow::synchroniserStatutsCmd(bool depuisLivraison)
{
    const QSignalBlocker b1(ui->comboStatutCmd);
    const QSignalBlocker b2(ui->comboStatutLivraisonCmd);
    if (depuisLivraison) {
        const QString s = Commande::statutPour(ui->comboStatutLivraisonCmd->currentText(),
                                               ui->comboStatutCmd->currentText());
        ui->comboStatutCmd->setCurrentText(s);
    } else {
        const QString s = Commande::statutLivraisonPour(ui->comboStatutCmd->currentText(),
                                                        ui->comboStatutLivraisonCmd->currentText());
        ui->comboStatutLivraisonCmd->setCurrentText(s);
    }
    // une commande livrée a sa date de livraison au plus tard aujourd'hui
    if (ui->comboStatutCmd->currentText() == "Livrée" && ui->dateLivraisonCmd->date() > QDate::currentDate()
        && QDate::currentDate() >= ui->dateCommandeCmd->date())
        ui->dateLivraisonCmd->setDate(QDate::currentDate());

    // paiement : « Remboursé » seulement pour une commande annulée (déjà payée -> remboursée)
    const bool annulee = ui->comboStatutCmd->currentText() == "Annulée";
    if (auto *m = qobject_cast<QStandardItemModel *>(ui->comboPaiementCmd->model())) {
        const int i = ui->comboPaiementCmd->findText("Remboursé");
        if (i >= 0) m->item(i)->setEnabled(annulee);
    }
    if (annulee && ui->comboPaiementCmd->currentText() == "Payé")
        ui->comboPaiementCmd->setCurrentText("Remboursé");
    else if (!annulee && ui->comboPaiementCmd->currentText() == "Remboursé")
        ui->comboPaiementCmd->setCurrentText("Payé");
}

// Règles de gestion dans le formulaire : seuls les statuts autorisés sont proposés,
// et une commande déjà partie (En cours) garde ses produits et son client.
void MainWindow::appliquerReglesFormulaireCmd()
{
    const QStringList autorises = Commande::statutsAutorises(m_statutInitialCmd);
    auto activer = [](QComboBox *liste, auto permis) {
        auto *m = qobject_cast<QStandardItemModel *>(liste->model());
        if (!m) return;
        for (int i = 0; i < liste->count(); ++i)
            m->item(i)->setEnabled(permis(liste->itemText(i)));
    };
    activer(ui->comboStatutCmd, [&](const QString &s) { return autorises.contains(s); });
    activer(ui->comboStatutLivraisonCmd, [&](const QString &s) {
        return autorises.contains(Commande::statutPour(s));
    });
    ui->comboStatutCmd->setEnabled(autorises.size() > 1);
    ui->comboStatutLivraisonCmd->setEnabled(autorises.size() > 1);

    const bool produits = Commande::produitsModifiables(m_statutInitialCmd);
    ui->comboClientCmd->setEnabled(produits);
    ui->btnAjouterProduitCmd->setVisible(produits);
    for (const LigneProduitCmd &l : std::as_const(m_lignesCmd))
        l.cadre->setEnabled(produits);

    // la date de la commande est celle de sa création
    ui->dateCommandeCmd->setEnabled(!m_modificationCmd);
    ui->dateCommandeCmd->setMaximumDate(m_modificationCmd ? QDate(9999, 12, 31) : QDate::currentDate());

    QString aide;
    if (!m_modificationCmd)
        aide = "Une nouvelle commande commence en « Préparation » : les paquets sont réservés dans le stock.";
    else if (produits)
        aide = "Commande en préparation : tout est modifiable. Étape suivante : « En cours » (expédiée).";
    else
        aide = "Commande expédiée : client et produits sont verrouillés. Vous pouvez la livrer ou l'annuler.";
    ui->labelSousTitreFormCmd->setText(aide);
}

//  Plein écran : la page Commandes (liste + formulaire) occupe toute la place disponible.
//  L'interface est dessinée pour 1090 x 762 ; en plus grand, les colonnes s'élargissent.
void MainWindow::placerElementsCommandes()
{
    const QSize vue = ui->scrollCommandes->maximumViewportSize();
    // la liste tient dans l'écran (seul le tableau défile) ; le formulaire a besoin de 762 px
    const int H = qMax(ui->formCommande->isHidden() ? 560 : 762, vue.height());
    // si la page défile, la barre prend sa place à droite
    const int W = qMax(1090, vue.width() - (H > vue.height() ? ui->scrollCommandes->verticalScrollBar()->sizeHint().width() : 0));
    ui->zoneCommandes->setFixedSize(W, H);
    ui->bgFond->setGeometry(0, 0, W, H);

    const int droite = W - 24;                 // marge de droite

    // ---- en-tête : les boutons d'action en haut à droite (gabarit commun, comme Produits) ----
    if (!m_barreCmd) {
        ui->quickExportCmd->setText("Imprimer");   // même mot que Produits
        ui->titleCmd->setText("Gestion des commandes");
        m_barreCmd = Gabarit::barreActions(ui->btnNew->parentWidget(), {ui->quickExportCmd}, ui->btnNew);
        for (QComboBox *c : {ui->filterStatus, ui->filterClient}) Gabarit::stylePilule(c);
        Gabarit::stylePiluleDate(ui->filterDateCmd);
    }
    ui->btnNew->setVisible(Droits::peut("commande", Droits::Modifier));
    Gabarit::placerBarre(m_barreCmd, droite);
    const int largStat = (W - 48 - 3 * 14) / 4;
    QFrame *stats[] = {ui->statTotal, ui->statPrep, ui->statLiv, ui->statDone};
    for (int i = 0; i < 4; ++i)
        stats[i]->setGeometry(24 + i * (largStat + 14), Gabarit::Y_STATS, largStat, Gabarit::H_STATS);

    // ---- filtres en pastilles, à gauche (la recherche est celle de la barre du haut) ----
    ui->filterSearchCmd->hide();
    // v48 : les onglets Commandes | Ventes au début de la rangée, puis les filtres
    int xFiltres = 24;
    if (m_ongletsCmd) {
        m_ongletsCmd->adjustSize();
        m_ongletsCmd->move(24, Gabarit::Y_FILTRES - (Gabarit::HAUTEUR_ONGLETS - Gabarit::HAUTEUR_FILTRE) / 2);
        m_ongletsCmd->raise();
        xFiltres += m_ongletsCmd->width() + 12;
    }
    Gabarit::rangerFiltres({ui->filterStatus, ui->filterClient, ui->filterDateCmd}, xFiltres, Gabarit::Y_FILTRES);

    placerListeCmd(W, H);                      // tableau et colonne de droite (listescommandes.cpp)

    // ---- formulaire (ajout / modification) ----
    ui->formCommande->setGeometry(0, 0, W, H);
    ui->enteteFormCmd->setGeometry(0, 0, W, 88);
    ui->labelNumeroCmd->move(W - 170, 27);
    // « Dicter » et « Lire un bon » : à droite, collés au numéro de la commande (plus au milieu du titre)
    if (m_btnVoix && m_btnOcr) {
        const int y = ui->labelNumeroCmd->y() + (ui->labelNumeroCmd->height() - 34) / 2;
        m_btnOcr->setGeometry(ui->labelNumeroCmd->x() - 14 - 140, y, 140, 34);
        m_btnVoix->setGeometry(m_btnOcr->x() - 10 - LARGEUR_VOIX, y, LARGEUR_VOIX, 34);   // s'allonge vers la gauche en écoute
        ui->labelSousTitreFormCmd->setFixedWidth(qMax(300, m_btnVoix->x() + LARGEUR_VOIX - LARGEUR_VOIX_REPOS - ui->labelSousTitreFormCmd->x() - 24));
    }
    const int lC = W - 48;                     // largeur des cartes
    const int colF = (lC - 44 - 3 * 16) / 4;   // 4 champs par ligne
    auto placerLigne = [colF](QFrame *carte, int largeur, const QList<QPair<QWidget *, QWidget *>> &champs) {
        carte->resize(largeur, carte->height());
        for (int i = 0; i < champs.size(); ++i) {
            const int x = 22 + i * (colF + 16);
            champs[i].first->setProperty("sensArabe", true);   // en arabe : à droite, au-dessus du texte du champ
            champs[i].first->setGeometry(x, 42, colF, 18);
            champs[i].second->setGeometry(x, 64, colF, 38);
        }
    };
    placerLigne(ui->carteInfosCmd, lC, {{ui->labelClientCmd, ui->comboClientCmd},
                                        {ui->labelDateCmd, ui->dateCommandeCmd},
                                        {ui->labelStatutCmd, ui->comboStatutCmd},
                                        {ui->labelPaiementCmd, ui->comboPaiementCmd}});
    placerLigne(ui->carteLivraisonCmd, lC, {{ui->labelAdresseCmd, ui->lineAdresseCmd},
                                            {ui->labelLivreurCmd, ui->comboLivreurCmd},
                                            {ui->labelDateLivraisonCmd, ui->dateLivraisonCmd},
                                            {ui->labelStatutLivraisonCmd, ui->comboStatutLivraisonCmd}});
    const int hP = H - 338 - 96;
    ui->carteProduitsCmd->setGeometry(24, 338, lC, hP);
    // en arabe les lignes de produits sont retournées : les titres et les en-têtes suivent
    const bool arabe = Langue::arabe();
    auto placerX = [lC, arabe](QLabel *l, int x, int y) {
        l->setProperty("sensArabe", true);
        l->move(arabe ? lC - x - l->width() : x, y);
    };
    placerX(ui->labelSectionInfosCmd, 22, 12);
    placerX(ui->labelSectionLivraisonCmd, 22, 12);
    placerX(ui->labelSectionProduitsCmd, 22, 12);
    placerX(ui->labelNbArticlesCmd, lC - 162, 12);
    placerX(ui->labelColProduitCmd, 82, 44);
    placerX(ui->labelColQuantiteCmd, lC - 434, 44);   // mêmes colonnes que les lignes (largeurs fixes à droite)
    placerX(ui->labelColPrixCmd, lC - 312, 44);
    placerX(ui->labelColTotalCmd, lC - 190, 44);
    ui->scrollProduitsCmd->setGeometry(12, 66, lC - 24, hP - 116);
    ui->btnAjouterProduitCmd->move(12, hP - 42);
    ui->piedFormCmd->setGeometry(0, H - 86, W, 86);
    ui->btnAnnulerCmd->move(W - 390, 20);
    ui->btnEnregistrerCmd->move(W - 248, 20);
    if (m_infoClientCmd)                       // entre le total et les boutons
        m_infoClientCmd->setGeometry(300, 8, qMax(200, W - 390 - 20 - 300), 70);
}

// NOTIFICATIONS (cloche de la barre du haut) : toute l'application (notifications.cpp)
void MainWindow::actualiserNotificationsCmd()
{
    // La page s'affiche d'abord ; la cloche relit la base une seconde après, une seule fois même si
    // plusieurs écrans l'ont demandé entre-temps.
    if (!m_attenteNotifs) {
        m_attenteNotifs = new QTimer(this);
        m_attenteNotifs->setSingleShot(true);
        m_attenteNotifs->setInterval(1000);
        connect(m_attenteNotifs, &QTimer::timeout, this, [this] {
            if (m_centreNotifs) m_centreNotifs->verifier();   // relit la base (toute l'application)
            majBadgeNotifs();
        });
    }
    m_attenteNotifs->start();
}

// Badge rouge sur la cloche : nombre de notifications
void MainWindow::majBadgeNotifs()
{
    const int n = m_centreNotifs ? m_centreNotifs->nombreNonVues() : 0;   // seulement les nouvelles (du poste connecté)
    ui->badgeNotif->setText(n > 9 ? QString("9+") : QString::number(n));
    ui->badgeNotif->setVisible(n > 0);
    ui->btnNotifications->setToolTip(n == 0 ? QString("Notifications : rien de nouveau")
                                            : QString("%1 nouvelle(s) notification(s)").arg(n));
}

// Liste déroulante sous la cloche : les notifications restent ; en la fermant, elles sont « vues »
// et le nombre au-dessus de la cloche disparaît. Un clic ouvre l'élément concerné, « × » en retire une.
void MainWindow::afficherNotificationsCmd()
{
    // la liste connue s'ouvre tout de suite (relue il y a moins d'une minute)
    QList<NotificationApp> notifs = m_centreNotifs ? m_centreNotifs->liste() : QList<NotificationApp>();
    notifs.removeIf([](const NotificationApp &n) { return !Droits::notification(n.module, n.cible); });

    // fenêtre « popup » : se ferme seule quand on clique ailleurs
    auto *popup = new QFrame(this, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    popup->setAttribute(Qt::WA_DeleteOnClose);
    popup->setAttribute(Qt::WA_TranslucentBackground);
    popup->setStyleSheet(R"(
        QFrame#carteNotif{background:white;border:1px solid #EAE2D5;border-radius:16px;font-family:'DS Manrope';}
        QLabel{background:transparent;}
        QLabel#titreNotif{color:#13878A;font-size:16px;font-weight:bold;}
        QLabel#sousTitreNotif{color:#5AA29B;font-size:11px;}
        QLabel#compteNotif{background:#E2712B;color:white;border-radius:10px;padding:0 8px;font-size:11px;font-weight:bold;}
        QPushButton[class="notifItem"]{background:white;border:none;border-radius:10px;text-align:left;}
        QPushButton[class="notifItem"]:hover{background:#FAF6EF;}
        QPushButton[class="notifItem"][nonLue="true"]{background:#FAF6EF;}
        QLabel[class="notifPoint"]{background:#E2712B;border-radius:4px;}
        QLabel[class="notifTitre"]{font-size:12px;font-weight:bold;}
        QLabel[class="notifDetail"]{color:#4B6461;font-size:11px;}
        QLabel[class="notifHeure"]{color:#5AA29B;font-size:10px;}
        QToolButton[class="notifFermer"]{background:transparent;border:none;color:#5AA29B;font-size:14px;font-weight:bold;border-radius:10px;}
        QToolButton[class="notifFermer"]:hover{background:#F3EDE3;color:#B4432F;}
        QLabel#videNotif{color:#5AA29B;font-size:12px;}
        QFrame#filetNotif{background:#F3EDE3;border:none;}
        QPushButton#toutNotif{background:#F3EDE3;color:#13878A;border:none;border-radius:10px;font-weight:bold;padding:9px;}
        QPushButton#toutNotif:hover{background:#F3EDE3;}
        QScrollArea,QWidget#listeNotif{background:transparent;border:none;}
    )");
    auto *ext = new QVBoxLayout(popup);
    ext->setContentsMargins(0, 0, 0, 0);
    auto *carte = new QFrame;
    carte->setObjectName("carteNotif");
    ext->addWidget(carte);
    auto *lay = new QVBoxLayout(carte);
    lay->setContentsMargins(16, 14, 16, 14);
    lay->setSpacing(10);
    QList<QWidget *> lignesCascade;   // v49 : apparaissent l'une après l'autre

    // en-tête
    auto *entete = new QHBoxLayout;
    auto *textes = new QVBoxLayout;
    textes->setSpacing(0);
    auto *titre = new QLabel("Notifications");
    titre->setObjectName("titreNotif");
    auto *sousTitre = new QLabel("Toute l'application · mis à jour à " + QTime::currentTime().toString("HH:mm"));
    sousTitre->setObjectName("sousTitreNotif");
    textes->addWidget(titre);
    textes->addWidget(sousTitre);
    entete->addLayout(textes);
    entete->addStretch();
    const int nouvelles = m_centreNotifs ? m_centreNotifs->nombreNonVues() : 0;
    if (nouvelles > 0) {
        auto *compte = new QLabel(QString("%1 nouvelle%2").arg(nouvelles).arg(nouvelles > 1 ? "s" : ""));
        compte->setObjectName("compteNotif");
        compte->setFixedHeight(20);
        entete->addWidget(compte);
    }
    // fermeture de la liste : tout est « vu », le badge de la cloche disparaît
    connect(popup, &QObject::destroyed, this, [this] { if (m_centreNotifs) m_centreNotifs->toutMarquerVu(); });
    lay->addLayout(entete);
    auto *filet = new QFrame;
    filet->setObjectName("filetNotif");
    filet->setFixedHeight(1);
    lay->addWidget(filet);

    if (notifs.isEmpty()) {
        auto *vide = new QLabel(QStringLiteral("<img src=\":/icons/e_check_teal.png\" width=\"16\" height=\"16\">"
                                               "&nbsp; Tout est à jour<br>Aucune nouvelle notification."));
        vide->setObjectName("videNotif");
        vide->setAlignment(Qt::AlignCenter);
        vide->setMinimumHeight(90);
        lay->addWidget(vide);
        lignesCascade << vide;
    } else {
        auto *defilement = new QScrollArea;
        defilement->setWidgetResizable(true);
        defilement->setFrameShape(QFrame::NoFrame);
        defilement->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *liste = new QWidget;
        liste->setObjectName("listeNotif");
        auto *layListe = new QVBoxLayout(liste);
        layListe->setContentsMargins(0, 0, 4, 0);
        layListe->setSpacing(4);

        for (const NotificationApp &n : notifs) {
            QString fond, couleur, icone;
            CentreNotifications::style(n.categorie, fond, couleur, icone);
            auto *item = new QPushButton;
            item->setProperty("class", "notifItem");
            item->setCursor(Qt::PointingHandCursor);
            item->setFixedHeight(62);
            item->setToolTip(n.message);
            item->setProperty("nonLue", !n.vue);
            auto *layItem = new QHBoxLayout(item);
            layItem->setContentsMargins(8, 6, 4, 6);
            layItem->setSpacing(10);
            auto *pastille = new QLabel;
            pastille->setFixedSize(36, 36);
            pastille->setAlignment(Qt::AlignCenter);
            pastille->setStyleSheet(QString("background:%1;border-radius:18px;").arg(fond));
            pastille->setPixmap(iconeTeinte(icone, QColor(couleur), 18));
            auto *col = new QVBoxLayout;
            col->setSpacing(1);
            auto *ligne1 = new QHBoxLayout;
            ligne1->setSpacing(6);
            auto *t = new QLabel;
            t->setProperty("class", "notifTitre");
            t->setStyleSheet(QString("color:%1;").arg(couleur));
            t->setText(t->fontMetrics().elidedText(n.titre, Qt::ElideRight, 205));
            auto *heure = new QLabel(CentreNotifications::depuis(n.date));
            heure->setProperty("class", "notifHeure");
            if (!n.vue) {                          // nouvelle : point orange
                auto *point = new QLabel;
                point->setProperty("class", "notifPoint");
                point->setFixedSize(8, 8);
                point->setAttribute(Qt::WA_TransparentForMouseEvents);
                ligne1->addWidget(point, 0, Qt::AlignVCenter);
            }
            ligne1->addWidget(t);
            ligne1->addStretch();
            ligne1->addWidget(heure);
            auto *detail = new QLabel;
            detail->setProperty("class", "notifDetail");
            detail->setText(detail->fontMetrics().elidedText(n.message, Qt::ElideRight, 270));
            col->addLayout(ligne1);
            col->addWidget(detail);
            auto *fermer = new QToolButton;
            fermer->setProperty("class", "notifFermer");
            fermer->setText(QStringLiteral("×"));
            fermer->setFixedSize(20, 20);
            fermer->setCursor(Qt::PointingHandCursor);
            fermer->setToolTip("Retirer cette notification");
            layItem->addWidget(pastille);
            layItem->addLayout(col, 1);
            layItem->addWidget(fermer, 0, Qt::AlignTop);
            for (QLabel *l : {pastille, t, heure, detail})
                l->setAttribute(Qt::WA_TransparentForMouseEvents);
            layListe->addWidget(item);
            if (lignesCascade.size() < 8) lignesCascade << item;

            const QString cle = n.cle;
            connect(fermer, &QToolButton::clicked, this, [this, cle, item] {   // retirer sans ouvrir
                m_centreNotifs->retirer(cle);
                item->hide();
            });
            connect(item, &QPushButton::clicked, this, [this, n, popup] {      // ouvrir (la notification reste)
                popup->close();
                QTimer::singleShot(0, this, [this, n] { ouvrirNotification(n); });
            });
        }
        layListe->addStretch();
        defilement->setWidget(liste);
        defilement->setFixedHeight(qMin(int(notifs.size()) * 66, 66 * 6));
        lay->addWidget(defilement);
    }

    auto *tout = new QPushButton("Voir toutes les commandes");
    tout->setObjectName("toutNotif");
    tout->setCursor(Qt::PointingHandCursor);
    lay->addWidget(tout);
    tout->setVisible(Droits::peut("commande", Droits::Modifier));
    connect(tout, &QPushButton::clicked, this, [this, popup] {
        popup->close();
        NotificationApp n;
        n.module = "commandes";
        ouvrirNotification(n);
    });

    // sous la cloche, aligné sur son bord droit
    popup->setFixedWidth(410);
    popup->adjustSize();
    const QPoint bas = ui->btnNotifications->mapToGlobal(QPoint(ui->btnNotifications->width(),
                                                                ui->btnNotifications->height() + 6));
    popup->move(bas.x() - popup->width(), bas.y());
    lignesCascade << tout;
    popup->show();
    Cascade::ouvrir(popup, lignesCascade);   // v49 : se déplie depuis la cloche, lignes en cascade
}

// Notifications Windows (à côté de l'horloge) pour les nouvelles notifications
void MainWindow::notifierWindows(const QList<NotificationApp> &toutes)
{
    QList<NotificationApp> nouvelles = toutes;
    nouvelles.removeIf([](const NotificationApp &n) { return !Droits::notification(n.module, n.cible); });
    if (!m_notifWindows || !m_notifWindows->disponible() || nouvelles.isEmpty()) return;
    if (nouvelles.size() == 1) {
        m_notifWindows->notifier(nouvelles.first().titre, nouvelles.first().message);
        return;
    }
    QStringList lignes;
    for (int i = 0; i < qMin(4, int(nouvelles.size())); ++i) lignes << "• " + nouvelles[i].titre;
    if (nouvelles.size() > 4) lignes << QString("… et %1 autre(s)").arg(nouvelles.size() - 4);
    m_notifWindows->notifier(QString("%1 nouvelles notifications").arg(nouvelles.size()), lignes.join("\n"));
}

//  Article très demandé : lancer la production (affecter un employé)
//  Métier 7 : un article se vend beaucoup (3 paquets ou plus en 30 jours) -> on affecte un
//  employé de l'atelier (les couturiers d'abord) et la quantité de paquets à produire.
void MainWindow::lancerProduction(int idProduit)
{
    if (!Droits::exiger(this, "employe", Droits::Modifier)) return;
    QSqlQuery q;
    q.prepare("SELECT p.NOM, p.QUANTITE, NVL((SELECT SUM(c.QUANTITE) FROM CONTENIR c JOIN COMMANDE m "
              "ON m.ID = c.ID_COMMANDE WHERE c.ID_PRODUIT = p.ID_PRODUIT AND m.STATUT <> ? "
              "AND m.DATE_COMMANDE >= TRUNC(SYSDATE) - 30), 0) FROM PRODUIT p WHERE p.ID_PRODUIT = ?");
    q.addBindValue(QStringLiteral("Annulée"));
    q.addBindValue(idProduit);
    if (!q.exec() || !q.next()) {
        Fenetre::warning(this, "Production", "Ce produit n'existe plus.");
        return;
    }
    const QString nomProduit = q.value(0).toString();
    const int stock = q.value(1).toInt(), vendus = q.value(2).toInt();

    // employés de l'atelier (les couturiers d'abord, pas les livreurs)
    QList<QPair<QString, QString>> employes;   // (nom complet, poste)
    QSqlQuery e;
    e.prepare("SELECT PRENOM, NOM, POSTE FROM EMPLOYE WHERE POSTE <> ? "
              "ORDER BY CASE WHEN POSTE = ? THEN 0 ELSE 1 END, NOM");
    e.addBindValue(QStringLiteral("Livreur"));
    e.addBindValue(QStringLiteral("Couturier"));
    if (e.exec())
        while (e.next())
            employes.append({e.value(0).toString() + " " + e.value(1).toString(), e.value(2).toString()});
    if (employes.isEmpty()) {
        Fenetre::warning(this, "Production", "Aucun employé de l'atelier dans la base.");
        return;
    }

    QDialog dlg(this);
    dlg.setWindowTitle("Lancer la production");
    dlg.setStyleSheet(R"(
        QDialog{background:white;font-family:'DS Manrope';}
        QLabel{color:#4B6461;font-size:12px;}
        QLabel#titre{color:#13878A;font-size:18px;font-weight:bold;}
        QLabel#info{background:#FBEADB;color:#B9561A;border-radius:10px;padding:10px 12px;}
        QComboBox,QSpinBox{background:#FAF6EF;border:1px solid #EAE2D5;border-radius:10px;padding:6px 10px;color:#16363A;min-height:24px;}
        QComboBox::drop-down{border:none;width:28px;}
        QComboBox::down-arrow{image:url(:/images/ic_chev_down.png);width:12px;height:12px;}
        QPushButton{background:#13878A;color:white;border:none;border-radius:10px;padding:9px 22px;font-weight:bold;}
        QPushButton:hover{background:#0F6F74;}
        QPushButton#annuler{background:#F3EDE3;color:#13878A;}
    )");
    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(22, 20, 22, 18);
    lay->setSpacing(10);
    auto *titre = new QLabel("Lancer la production : " + nomProduit);
    titre->setObjectName("titre");
    auto *info = new QLabel(QString("Cet article est très demandé : %1 paquet(s) vendu(s) en 30 jours, "
                                    "il reste %2 paquet(s) en stock.").arg(vendus).arg(stock));
    info->setObjectName("info");
    info->setWordWrap(true);
    auto *choixEmploye = new QComboBox;
    for (const auto &emp : employes) choixEmploye->addItem(emp.first + "  ·  " + emp.second, emp.first);
    auto *paquets = new QSpinBox;
    paquets->setRange(1, 999);
    paquets->setValue(qMax(1, vendus - stock));
    paquets->setSuffix(" paquet(s)");
    lay->addWidget(titre);
    lay->addWidget(info);
    lay->addWidget(new QLabel("Employé qui va travailler sur cet article"));
    lay->addWidget(choixEmploye);
    lay->addWidget(new QLabel("Quantité à produire"));
    lay->addWidget(paquets);
    auto *boutons = new QHBoxLayout;
    auto *annuler = new QPushButton("Annuler");
    annuler->setObjectName("annuler");
    auto *valider = new QPushButton(QIcon(":/icons/e_check.png"), "  Affecter l'employé");
    for (QPushButton *b : {annuler, valider}) b->setCursor(Qt::PointingHandCursor);
    boutons->addStretch();
    boutons->addWidget(annuler);
    boutons->addWidget(valider);
    lay->addLayout(boutons);
    connect(annuler, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(valider, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.resize(440, dlg.sizeHint().height());
    if (dlg.exec() != QDialog::Accepted) return;

    const QString employe = choixEmploye->currentData().toString();
    NotificationApp n;
    n.cle = QString("production-%1-%2").arg(idProduit).arg(QDateTime::currentMSecsSinceEpoch());
    n.categorie = "production";
    n.titre = "Production lancée : " + nomProduit;
    n.message = QString("%1 travaille sur %2 paquet(s)").arg(employe).arg(paquets->value());
    n.module = "produits";
    n.cible = QString::number(idProduit);
    m_centreNotifs->ajouter(n);
    journalEnvoi(QString("Production : %1 affecté(e) à %2 (%3 paquets)").arg(employe, nomProduit).arg(paquets->value()));
}

// Formulaire (mainwindow.ui : formCommande) : ajout et modification
void MainWindow::on_btnNew_clicked()
{
    if (m_ongletCmd == 1) {                    // onglet Ventes : une vente commence par un devis
        editerDevis();
        afficherCommandes();
        return;
    }
    ouvrirFormulaireCommande();
}

void MainWindow::ouvrirFormulaireCommande(const QString &id)
{
    if (!Droits::exiger(this, "commande", Droits::Modifier)) return;
    placerElementsCommandes();                 // la langue a pu changer depuis la dernière fois
    Commande C;
    m_modificationCmd = !id.isEmpty();
    if (m_modificationCmd && !C.chercher(id)) {
        Fenetre::warning(this, "Commande introuvable",
                             QString("La commande %1 n'existe plus dans la base.").arg(id));
        afficherCommandes();
        return;
    }
    if (m_modificationCmd && Commande::estVerrouillee(C.getStatut())) {   // livrée / annulée
        Fenetre::information(this, "Commande en lecture seule",
                                 QString("La commande %1 est %2 : elle ne peut plus être modifiée.\n"
                                         "Son détail va s'afficher.").arg(id, C.getStatut().toLower()));
        voirCommande(id);
        return;
    }
    m_statutInitialCmd = m_modificationCmd ? C.getStatut() : QString();
    m_idCommandeForm = m_modificationCmd ? id : Commande::prochainNumero();
    // nouveaux métiers : remise et crédit déjà enregistrés pour cette commande
    m_idClientInitialCmd = m_modificationCmd ? C.getIdClient() : QString();
    m_remiseInitialeCmd = m_modificationCmd ? C.getRemise() : 0.0;
    m_creditDejaCompteCmd = m_modificationCmd ? Commande::impactDu(C.getPaiement(), C.getStatut(), C.getTotal()) : 0.0;

    // produits du module Produits (paquets, prix du paquet, stock)
    QString erreur;
    m_produitsCmd = Produit::lister(&erreur);
    m_reserveCmd.clear();
    if (m_modificationCmd && C.getStatut() != "Annulée")   // ce que la commande a déjà sorti du stock
        for (const LigneCommande &l : C.getLignes())
            m_reserveCmd[l.idProduit] += l.quantite;

    // clients (table CLIENTS)
    {
        const QSignalBlocker bloc(ui->comboClientCmd);
        ui->comboClientCmd->clear();
        m_villesClientsCmd.clear();
        for (const ClientCommande &c : Commande::listerClients()) {
            ui->comboClientCmd->addItem(QString("%1  (%2)").arg(c.nom, c.id), c.id);
            m_villesClientsCmd[c.id] = c.ville;
        }
        if (m_modificationCmd && ui->comboClientCmd->findData(C.getIdClient()) < 0 && !C.getClient().isEmpty())
            ui->comboClientCmd->addItem(C.getClient(), C.getIdClient());   // client supprimé entre-temps
        ui->comboClientCmd->setCurrentIndex(m_modificationCmd ? ui->comboClientCmd->findData(C.getIdClient()) : -1);
    }

    // livreurs (employés « Livreur ») ; nouvelle commande : choisi automatiquement avec l'adresse
    ui->comboLivreurCmd->setProperty("choixManuel", false);
    ui->comboLivreurCmd->setToolTip(m_modificationCmd ? QString()
                                    : QString("Choisi automatiquement selon la ville de livraison"));
    ui->comboLivreurCmd->clear();
    for (const LivreurCommande &l : Commande::listerLivreurs())
        ui->comboLivreurCmd->addItem(l.nom, l.id);
    if (m_modificationCmd && ui->comboLivreurCmd->findData(C.getIdLivreur()) < 0 && !C.getLivreur().isEmpty())
        ui->comboLivreurCmd->addItem(C.getLivreur(), C.getIdLivreur());
    ui->comboLivreurCmd->setCurrentIndex(m_modificationCmd ? ui->comboLivreurCmd->findData(C.getIdLivreur()) : -1);

    // en-tête et champs
    ui->labelTitreFormCmd->setText(m_modificationCmd ? "Modifier la commande" : "Nouvelle commande");
    ui->labelNumeroCmd->setText(m_idCommandeForm);
    ui->btnEnregistrerCmd->setText(m_modificationCmd ? "Enregistrer les modifications" : "Enregistrer la commande");
    const QDate aujourdhui = QDate::currentDate();
    ui->dateCommandeCmd->setDate(m_modificationCmd ? C.getDate() : aujourdhui);
    ui->comboPaiementCmd->setCurrentText(m_modificationCmd ? C.getPaiement() : "En attente");
    ui->lineAdresseCmd->setText(m_modificationCmd ? C.getAdresse() : QString());
    m_gpsCmd = m_modificationCmd ? gpsLivraison(m_idCommandeForm) : QString();   // position sur la carte (onglet Livraisons)
    ui->lineAdresseCmd->setToolTip(m_gpsCmd.isEmpty() ? QString() : "Position GPS : " + m_gpsCmd);
    ui->dateLivraisonCmd->setDate(m_modificationCmd && C.getDateLivraison().isValid() ? C.getDateLivraison()
                                                                                       : aujourdhui.addDays(2));
    {
        // les deux statuts ensemble, puis on les accorde (anciennes commandes non synchronisées)
        const QSignalBlocker b1(ui->comboStatutCmd);
        const QSignalBlocker b2(ui->comboStatutLivraisonCmd);
        ui->comboStatutCmd->setCurrentText(m_modificationCmd ? C.getStatut() : "Préparation");
        ui->comboStatutLivraisonCmd->setCurrentText(m_modificationCmd && !C.getStatutLivraison().isEmpty()
                                                        ? C.getStatutLivraison() : "Planifiée");
    }
    synchroniserStatutsCmd(false);

    // lignes de produits
    for (const LigneProduitCmd &l : std::as_const(m_lignesCmd))
        delete l.cadre;
    m_lignesCmd.clear();
    if (m_modificationCmd)
        for (const LigneCommande &l : C.getLignes()) {
            ajouterLigneProduitCommande(l.idProduit, l.quantite);
            LigneProduitCmd &ligne = m_lignesCmd.last();      // composition enregistrée (paquet personnalisé)
            for (auto it = ligne.tailles.begin(); it != ligne.tailles.end(); ++it) {
                const QSignalBlocker bloc(it.value());
                it.value()->setValue(l.composition.value(it.key(), 0));
            }
            majCompositionLigneCmd(ligne);
        }
    if (m_lignesCmd.isEmpty())
        ajouterLigneProduitCommande();
    majInfosClientCmd();                       // fidélité, remise et crédit du client
    recalculerTotalCommande();
    appliquerReglesFormulaireCmd();

    if (!erreur.isEmpty())
        Fenetre::warning(this, "Produits", "Impossible de lire les produits :\n" + erreur);

    ui->formCommande->show();
    placerElementsCommandes();
    ui->formCommande->raise();
    QTimer::singleShot(0, ui->formCommande, [this] { EntreePage::jouer(ui->formCommande); });   // v46 : la page monte en apparaissant
}

void MainWindow::fermerFormulaireCommande()
{
    if (ui->formCommande->isHidden()) return;
    ui->formCommande->hide();
    placerElementsCommandes();
}

void MainWindow::on_btnAnnulerCmd_clicked()
{
    fermerFormulaireCommande();
}

// L'adresse proposée est la ville du client (elle reste modifiable)
// Si le client a déjà des commandes, on propose de modifier l'une d'elles
// (par exemple pour changer sa livraison) au lieu d'en créer une nouvelle.
void MainWindow::on_comboClientCmd_currentIndexChanged(int index)
{
    // nouveaux métiers : remise de fidélité, crédit, compositions habituelles du client
    majInfosClientCmd();
    for (LigneProduitCmd &l : m_lignesCmd) majSuggestionLigneCmd(l);
    recalculerTotalCommande();

    if (index < 0) return;
    const QString idClient = ui->comboClientCmd->itemData(index).toString();
    // adresse du client (page Clients, choisie sur la carte) ; sinon sa ville
    QString adresse;
    double lat = 0, lon = 0;
    const bool aPosition = adresseClient(idClient, &adresse, &lat, &lon);
    if (adresse.isEmpty()) adresse = m_villesClientsCmd.value(idClient);
    if (!adresse.isEmpty() && (ui->lineAdresseCmd->text().isEmpty() || !m_modificationCmd)) {
        ui->lineAdresseCmd->setText(adresse);
        m_gpsCmd = aPosition ? QString("%1,%2").arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6) : QString();
        ui->lineAdresseCmd->setToolTip(m_gpsCmd.isEmpty() ? QString() : "Position GPS : " + m_gpsCmd);
    }

    if (m_modificationCmd) return;
    if (ui->comboClientCmd->property("depuisFiche").toBool()) return;   // page Clients : « Nouvelle commande » est déjà choisi
    const QVector<ResumeCommande> existantes = Commande::listerCommandesClient(idClient);
    if (existantes.isEmpty()) return;

    QString texte = QString("%1 a déjà %2 commande(s) :\n\n").arg(ui->comboClientCmd->itemText(index))
                        .arg(existantes.size());
    for (const ResumeCommande &r : existantes)
        texte += QString("  •  %1 du %2 — %3 — livraison : %4\n")
                     .arg(r.id, r.date.toString("dd/MM/yyyy"), r.statut,
                          r.statutLivraison.isEmpty() ? QString("aucune") : r.statutLivraison);
    texte += "\nVoulez-vous modifier une commande existante (produits, livraison...) "
             "ou créer une nouvelle commande ?";

    // fenêtre commune (design/fenetres.cpp) : « Nouvelle commande » puis « Modifier CMD-... » (3 plus récentes)
    QStringList boutons = {"Nouvelle commande"};
    for (int i = 0; i < existantes.size() && i < 3; ++i)
        boutons << "Modifier " + existantes[i].id;
    const int rep = Fenetre::choisir(this, "Client déjà connu", texte, boutons, Fenetre::Question, 0);
    const QString id = rep >= 1 ? existantes[rep - 1].id : QString();
    if (!id.isEmpty())   // après le signal en cours : le formulaire recharge la liste des clients
        QTimer::singleShot(0, this, [this, id] { ouvrirFormulaireCommande(id); });
}

void MainWindow::on_btnAjouterProduitCmd_clicked()
{
    ajouterLigneProduitCommande();
    recalculerTotalCommande();
    // la nouvelle ligne est visible
    QTimer::singleShot(0, this, [this] {
        ui->scrollProduitsCmd->verticalScrollBar()->setValue(ui->scrollProduitsCmd->verticalScrollBar()->maximum());
    });
}

// Une ligne :
//   photo | produit (liste du module Produits) | quantité | prix du paquet | total | supprimer
//   composition du paquet : XS S M L XL XXL (paquet du produit, modifiable = paquet personnalisé)
void MainWindow::ajouterLigneProduitCommande(int idProduit, int quantite)
{
    LigneProduitCmd l;
    l.cadre = new QFrame;
    l.cadre->setProperty("class", "ligneCmd");
    auto *colonne = new QVBoxLayout(l.cadre);
    colonne->setContentsMargins(10, 8, 10, 10);
    colonne->setSpacing(8);
    auto *lay = new QHBoxLayout;
    lay->setSpacing(12);
    colonne->addLayout(lay);

    l.vignette = new QLabel;
    l.vignette->setFixedSize(48, 48);
    l.vignette->setPixmap(vignetteCmd(QString(), 48));

    l.produit = new QComboBox;
    l.produit->setIconSize(QSize(34, 34));
    l.produit->setPlaceholderText("Choisir un produit...");
    l.produit->setMinimumHeight(40);
    l.produit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *modele = qobject_cast<QStandardItemModel *>(l.produit->model());
    for (int i = 0; i < m_produitsCmd.size(); ++i) {
        const Produit &p = m_produitsCmd[i];
        const int dispo = p.stockPaquets() + m_reserveCmd.value(p.id());
        l.produit->addItem(QIcon(vignetteCmd(p.image(), 34)),
                           QString("%1 · %2 · %3   (%4 paquet%5)").arg(p.nom(), p.matiere(), p.couleur())
                               .arg(dispo).arg(dispo > 1 ? "s" : ""),
                           p.id());
        if (dispo <= 0 && p.id() != idProduit && modele)   // rupture de stock : non sélectionnable
            modele->item(i)->setEnabled(false);
    }
    l.produit->setCurrentIndex(idProduit > 0 ? l.produit->findData(idProduit) : -1);

    l.quantite = new QSpinBox;
    l.quantite->setFixedSize(110, 40);
    l.quantite->setRange(1, 1);

    l.prix = new QLabel("—");
    l.prix->setProperty("class", "prixCmd");
    l.prix->setFixedWidth(110);
    l.prix->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    l.total = new QLabel("—");
    l.total->setProperty("class", "totalLigneCmd");
    l.total->setFixedWidth(110);
    l.total->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    auto *supprimer = new QToolButton;
    supprimer->setProperty("class", "supprimerLigneCmd");
    supprimer->setText("✕");
    supprimer->setFixedSize(34, 34);
    supprimer->setCursor(Qt::PointingHandCursor);
    supprimer->setToolTip("Retirer ce produit");

    lay->addWidget(l.vignette);
    lay->addWidget(l.produit);
    lay->addWidget(l.quantite);
    lay->addWidget(l.prix);
    lay->addWidget(l.total);
    lay->addWidget(supprimer);

    // ---- composition du paquet (comme dans le module Produits) ----
    auto *compo = new QFrame;
    compo->setProperty("class", "compoCmd");
    auto *layCompo = new QHBoxLayout(compo);
    layCompo->setContentsMargins(12, 6, 12, 6);
    layCompo->setSpacing(10);
    auto *titre = new QLabel("Composition\ndu paquet");
    titre->setProperty("class", "compoTitreCmd");
    titre->setFixedWidth(84);
    titre->setWordWrap(true);                 // en anglais : « Package composition » sur deux lignes
    layCompo->addWidget(titre);
    for (const QString &taille : Produit::TAILLES) {
        auto *case_ = new QVBoxLayout;
        case_->setSpacing(2);
        auto *nom = new QLabel(taille);
        nom->setProperty("class", "tailleCmd");
        nom->setAlignment(Qt::AlignCenter);
        auto *spin = new QSpinBox;
        spin->setRange(0, 999);
        spin->setFixedSize(66, 28);
        spin->setAlignment(Qt::AlignCenter);
        spin->setButtonSymbols(QAbstractSpinBox::PlusMinus);
        spin->setToolTip(QString("Nombre de pièces en taille %1 dans un paquet").arg(taille));
        case_->addWidget(nom);
        case_->addWidget(spin);
        layCompo->addLayout(case_);
        l.tailles[taille] = spin;
    }
    layCompo->addSpacing(6);
    l.pieces = new QLabel("—");
    l.pieces->setProperty("class", "piecesCmd");
    l.pieces->setMinimumWidth(120);
    layCompo->addWidget(l.pieces);
    layCompo->addStretch();
    l.etat = new QLabel("Paquet standard");
    l.etat->setProperty("class", "etatStandardCmd");
    l.etat->setFixedHeight(20);
    layCompo->addWidget(l.etat);
    l.reinitialiser = new QToolButton;
    l.reinitialiser->setProperty("class", "reinitCmd");
    l.reinitialiser->setText("↺ Paquet du produit");
    l.reinitialiser->setFixedHeight(26);
    l.reinitialiser->setCursor(Qt::PointingHandCursor);
    l.reinitialiser->setToolTip("Revenir à la composition du paquet définie dans le module Produits");
    layCompo->addWidget(l.reinitialiser);
    // nouveaux métiers : composition habituelle du client (paquets personnalisés déjà commandés)
    l.suggestion = new QToolButton;
    l.suggestion->setFixedHeight(26);
    l.suggestion->setCursor(Qt::PointingHandCursor);
    l.suggestion->setStyleSheet("QToolButton{background:#F6EACB;color:#C2861E;border:1px solid #C2861E;"
                                "border-radius:6px;padding:0 8px;font-weight:bold;font-size:11px;}"
                                "QToolButton:hover{background:#C2861E;}");
    l.suggestion->hide();
    layCompo->addWidget(l.suggestion);
    colonne->addWidget(compo);

    QFrame *cadre = l.cadre;
    m_lignesCmd.append(l);
    ui->layoutLignesCmd->insertWidget(ui->layoutLignesCmd->count() - 1, cadre);   // avant le ressort
    majLigneProduitCommande(cadre);
    if (quantite > 0)
        l.quantite->setValue(quantite);

    connect(l.produit, &QComboBox::currentIndexChanged, this, [this, cadre] {
        majLigneProduitCommande(cadre);
        recalculerTotalCommande();
    });
    connect(l.quantite, &QSpinBox::valueChanged, this, [this] { recalculerTotalCommande(); });
    for (QSpinBox *spin : std::as_const(l.tailles))
        connect(spin, &QSpinBox::valueChanged, this, [this, cadre] {
            for (LigneProduitCmd &ligne : m_lignesCmd)
                if (ligne.cadre == cadre) majCompositionLigneCmd(ligne);
            recalculerTotalCommande();
        });
    connect(l.reinitialiser, &QToolButton::clicked, this, [this, cadre] {
        majLigneProduitCommande(cadre);                  // recharge la composition du produit
        recalculerTotalCommande();
    });
    connect(l.suggestion, &QToolButton::clicked, this, [this, cadre] {   // applique la composition habituelle
        for (LigneProduitCmd &ligne : m_lignesCmd) {
            if (ligne.cadre != cadre) continue;
            for (auto it = ligne.tailles.begin(); it != ligne.tailles.end(); ++it) {
                const QSignalBlocker bloc(it.value());
                it.value()->setValue(ligne.compositionSuggeree.value(it.key(), 0));
            }
            majCompositionLigneCmd(ligne);
        }
        recalculerTotalCommande();
    });
    connect(supprimer, &QToolButton::clicked, this, [this, cadre] {
        for (int i = 0; i < m_lignesCmd.size(); ++i)
            if (m_lignesCmd[i].cadre == cadre) {
                m_lignesCmd.removeAt(i);
                break;
            }
        cadre->deleteLater();
        recalculerTotalCommande();
    });
}

// Composition saisie dans une ligne (tailles à 0 non comprises)
QMap<QString, int> MainWindow::compositionLigneCmd(const LigneProduitCmd &l) const
{
    QMap<QString, int> compo;
    for (auto it = l.tailles.cbegin(); it != l.tailles.cend(); ++it)
        if (it.value()->value() > 0)
            compo[it.key()] = it.value()->value();
    return compo;
}

// Nombre de pièces du paquet + badge « standard » (paquet du produit) ou « personnalisé »
void MainWindow::majCompositionLigneCmd(LigneProduitCmd &l)
{
    const int i = l.produit->currentIndex();
    const bool produitChoisi = i >= 0 && i < m_produitsCmd.size();
    const QMap<QString, int> compo = compositionLigneCmd(l);
    int pieces = 0;
    for (int n : compo) pieces += n;

    for (QSpinBox *spin : std::as_const(l.tailles))
        spin->setEnabled(produitChoisi);
    if (l.suggestion)                          // composition habituelle : utile seulement si différente
        l.suggestion->setVisible(produitChoisi && !l.compositionSuggeree.isEmpty() && compo != l.compositionSuggeree);
    if (!produitChoisi) {
        l.pieces->setText("Choisissez un produit");
        l.etat->hide();
        l.reinitialiser->setEnabled(false);
        return;
    }
    const Produit &p = m_produitsCmd[i];
    const bool perso = compo != p.composition();
    l.pieces->setText(QString("= <b>%1</b> pièce%2 × %3 DT").arg(pieces).arg(pieces > 1 ? "s" : "")
                          .arg(montantCmd(p.prixPiece())));
    l.etat->setText(perso ? "Personnalisé" : "Paquet standard");
    l.etat->setProperty("class", perso ? "etatPersoCmd" : "etatStandardCmd");
    l.etat->style()->unpolish(l.etat);
    l.etat->style()->polish(l.etat);
    l.etat->show();
    l.reinitialiser->setEnabled(perso);
}

// Produit choisi : photo, composition du paquet, quantité maximale (stock disponible)
void MainWindow::majLigneProduitCommande(QFrame *cadre)
{
    for (LigneProduitCmd &l : m_lignesCmd) {
        if (l.cadre != cadre) continue;
        const int i = l.produit->currentIndex();
        if (i < 0 || i >= m_produitsCmd.size()) {
            l.vignette->setPixmap(vignetteCmd(QString(), 48));
            l.quantite->setRange(1, 1);
            l.quantite->setEnabled(false);
            l.prix->setText("—");
            for (QSpinBox *spin : std::as_const(l.tailles)) {
                const QSignalBlocker bloc(spin);
                spin->setValue(0);
            }
            majCompositionLigneCmd(l);
            return;
        }
        const Produit &p = m_produitsCmd[i];
        const int dispo = p.stockPaquets() + m_reserveCmd.value(p.id());
        l.vignette->setPixmap(vignetteCmd(p.image(), 48));
        l.quantite->setEnabled(dispo > 0);
        l.quantite->setRange(1, qMax(1, dispo));
        l.quantite->setToolTip(QString("Stock disponible : %1 paquet(s)").arg(dispo));
        // le paquet tel qu'il est défini dans le module Produits
        const QMap<QString, int> compo = p.composition();
        for (auto it = l.tailles.begin(); it != l.tailles.end(); ++it) {
            const QSignalBlocker bloc(it.value());
            it.value()->setValue(compo.value(it.key(), 0));
        }
        majSuggestionLigneCmd(l);              // nouveaux métiers : habitude du client
        majCompositionLigneCmd(l);
        return;
    }
}

void MainWindow::recalculerTotalCommande()
{
    double total = 0;
    int nb = 0, pieces = 0, persos = 0;
    for (const LigneProduitCmd &l : std::as_const(m_lignesCmd)) {
        const int i = l.produit->currentIndex();
        if (i < 0 || i >= m_produitsCmd.size()) {
            l.total->setText("—");
            continue;
        }
        const Produit &p = m_produitsCmd[i];
        const QMap<QString, int> compo = compositionLigneCmd(l);
        int piecesPaquet = 0;
        for (int n : compo) piecesPaquet += n;
        const double prixPaquet = p.prixPiece() * piecesPaquet;
        l.prix->setText(montantCmd(prixPaquet));
        l.prix->setToolTip(QString("%1 pièces × %2 DT").arg(piecesPaquet).arg(montantCmd(p.prixPiece())));
        const double t = prixPaquet * l.quantite->value();
        l.total->setText(montantCmd(t));
        total += t;
        nb += l.quantite->value();
        pieces += piecesPaquet * l.quantite->value();
        if (compo != p.composition()) ++persos;
    }
    // ---- nouveaux métiers : remise de fidélité + contrôle du crédit ----
    const double net = qRound64(total * (100.0 - m_remiseCmd) * 10.0) / 1000.0;
    ui->labelTotalCmd->setText(montantCmd(net) + " DT HT");
    ui->labelTotalCmd->resize(qMax(260, ui->labelTotalCmd->fontMetrics().horizontalAdvance(Langue::tr(montantCmd(net) + " DT HT")) + 12),
                              ui->labelTotalCmd->height());   // le texte est plus long en arabe
    ui->labelTotalCmd->setToolTip(QString("Net à payer TTC : %1 DT (TVA %2 % + timbre fiscal)")
                                      .arg(montantCmd(ttcDepuisHt(net))).arg(qRound(Produit::TAUX_TVA * 100)));
    if (m_infoClientCmd) {
        QString info;
        if (m_remiseCmd > 0)
            info = QString("Sous-total %1 DT &nbsp;−&nbsp; <span style='color:#13878A;font-weight:bold;'>remise %2 %</span>"
                           " (%3) = <b>%4 DT</b>")
                       .arg(montantCmd(total)).arg(m_remiseCmd).arg(m_infoRemiseCmd, montantCmd(net));
        else
            info = m_infoRemiseCmd;
        const bool clientChoisi = ui->comboClientCmd->currentIndex() >= 0;
        const CreditClient &cc = m_creditClientCmd;
        const double dejaDu = qMax(0.0, cc.du() - (ui->comboClientCmd->currentData().toString() == m_idClientInitialCmd
                                                       ? m_creditDejaCompteCmd : 0.0));
        const QString paiement = ui->comboPaiementCmd->currentText();
        if (clientChoisi && (paiement == "À crédit" || (paiement == "En attente" && cc.plafond > 0))) {   // pas payée : compte dans le plafond
            QString ligne;
            if (cc.plafond <= 0)
                ligne = "<span style='color:#B4432F;font-weight:bold;'>Pas de crédit autorisé pour ce client (plafond = 0)</span>";
            else {
                const double apres = dejaDu + ttcDepuisHt(net);   // le crédit est dû TTC
                const bool depasse = apres > cc.plafond + 0.0005;
                ligne = QString("<span style='color:%1;font-weight:bold;'>%2 À payer : %3 + %4 = %5 DT / plafond %6 DT</span>")
                            .arg(depasse ? "#B4432F" : "#1DA19F", depasse ? "" : "",
                                 montantCmd(dejaDu), montantCmd(ttcDepuisHt(net)), montantCmd(apres), montantCmd(cc.plafond));
            }
            info += (info.isEmpty() ? QString() : QString("<br>")) + ligne;
        } else if (clientChoisi && cc.plafond > 0) {
            info += (info.isEmpty() ? QString() : QString("<br>"))
                    + QString("<span style='color:#4B6461;'>Crédit disponible : %1 DT sur %2 DT</span>")
                          .arg(montantCmd(qMax(0.0, cc.plafond - dejaDu)), montantCmd(cc.plafond));
        }
        m_infoClientCmd->setText(info);
    }
    QString resume = nb == 0 ? QString("Aucun article")
                             : QString("%1 paquet%2 · %3 pcs").arg(nb).arg(nb > 1 ? "s" : "").arg(pieces);
    ui->labelNbArticlesCmd->setText(resume);
    ui->labelNbArticlesCmd->setToolTip(persos > 0 ? QString("%1 paquet(s) personnalisé(s)").arg(persos) : QString());
}

// Create (ajouter) ou Update (modifier) selon le mode du formulaire
// --- CRUD (interface) - CREATE / UPDATE : bouton « Enregistrer la commande ».
//     1) contrôles de saisie du formulaire (message clair pour chaque erreur) :
//        client choisi, adresse saisie, livreur choisi, date de livraison >= date de commande,
//        au moins un produit, pas deux fois le même produit, paquet non vide, stock suffisant ;
//     2) on remplit un objet Commande puis ajouter() (nouvelle) ou modifier() (existante) ;
//     3) on rafraîchit le tableau (Refresh) et on prévient le client par e-mail (métier 5).
void MainWindow::on_btnEnregistrerCmd_clicked()
{
    // ---- contrôle de saisie ----
    if (ui->comboClientCmd->currentIndex() < 0) {
        Fenetre::warning(this, "Client", "Choisissez le client de la commande.");
        return;
    }
    if (ui->lineAdresseCmd->text().trimmed().isEmpty()) {
        Fenetre::warning(this, "Livraison", "Saisissez l'adresse de livraison.");
        return;
    }
    if (ui->comboLivreurCmd->currentIndex() < 0) {
        Fenetre::warning(this, "Livraison", "Choisissez le livreur.\n"
                             "(Les livreurs sont les employés dont le poste est « Livreur ».)");
        return;
    }
    if (ui->dateLivraisonCmd->date() < ui->dateCommandeCmd->date()) {
        Fenetre::warning(this, "Livraison", "La date de livraison doit être après la date de la commande.");
        return;
    }
    QVector<LigneCommande> lignes;
    QSet<int> dejaChoisis;
    for (const LigneProduitCmd &l : std::as_const(m_lignesCmd)) {
        const int i = l.produit->currentIndex();
        if (i < 0 || i >= m_produitsCmd.size()) continue;
        const Produit &p = m_produitsCmd[i];
        if (dejaChoisis.contains(p.id())) {
            Fenetre::warning(this, "Produits", QString("« %1 » est choisi deux fois : "
                                 "regroupez les quantités sur une seule ligne.").arg(p.nom()));
            return;
        }
        dejaChoisis.insert(p.id());
        LigneCommande lc;
        lc.idProduit = p.id();
        lc.nom = p.nom();
        lc.quantite = l.quantite->value();
        lc.composition = compositionLigneCmd(l);
        if (lc.pieces() <= 0) {
            Fenetre::warning(this, "Composition du paquet",
                                 QString("Le paquet de « %1 » ne contient aucune pièce.").arg(p.nom()));
            return;
        }
        lc.prix = p.prixPiece() * lc.pieces();
        if (lc.composition == p.composition())
            lc.composition.clear();            // paquet standard : rien à enregistrer
        lignes.append(lc);
    }
    if (lignes.isEmpty()) {
        Fenetre::warning(this, "Produits", "Ajoutez au moins un produit à la commande.");
        return;
    }

    // ---- instancier un objet Commande avec la saisie ----
    const QString idClient = ui->comboClientCmd->currentData().toString();
    QString nomClient = ui->comboClientCmd->currentText();
    nomClient = nomClient.left(nomClient.lastIndexOf("  (")).trimmed().isEmpty()
                    ? nomClient : nomClient.left(nomClient.lastIndexOf("  (")).trimmed();
    Commande C(m_idCommandeForm, idClient, nomClient, ui->dateCommandeCmd->date(),
               ui->comboStatutCmd->currentText(), ui->comboPaiementCmd->currentText(), lignes);
    C.setLivraison(ui->lineAdresseCmd->text().trimmed(), ui->comboLivreurCmd->currentData().toInt(),
                   ui->comboLivreurCmd->currentText(), ui->dateLivraisonCmd->date(),
                   ui->comboStatutLivraisonCmd->currentText());
    C.setRemise(m_remiseCmd);                  // remise de fidélité (recalculée par la classe Commande)

    Commande ancienne;                         // e-mail : la commande avant la modification
    if (m_modificationCmd)
        ancienne.chercher(m_idCommandeForm);

    QString regle = C.verifier(m_statutInitialCmd);   // règles de gestion (classe Commande)
    if (regle.isEmpty()) {                            // plafond de crédit du client
        const Commande *avant = m_modificationCmd ? &ancienne : nullptr;
        const QString refus = C.verifierCredit(avant);
        if (!refus.isEmpty()) {
            refuserPlafond(C, avant, refus);          // message + « Prévenir le client » (e-mail)
            return;
        }
    }
    if (!regle.isEmpty()) {
        Fenetre::warning(this, "Règle de gestion", regle);
        return;
    }
    if (C.getStatut() != m_statutInitialCmd && Commande::estVerrouillee(C.getStatut())) {
        const auto rep = Fenetre::question(
            this, "Confirmer", QString("La commande passera à « %1 » et ne pourra plus être modifiée.\n"
                                       "Continuer ?").arg(C.getStatut()));
        if (rep != QMessageBox::Yes) return;
    }

    const bool modification = m_modificationCmd;

    QString erreur;
    const bool test = modification ? C.modifier(&erreur) : C.ajouter(&erreur);
    if (!test) {
        Fenetre::critical(this, modification ? "Modification impossible" : "Commande non enregistrée",
                              "Opération non effectuée dans Oracle.\n\n" + erreur);
        return;
    }
    enregistrerGpsLivraison(C.getId(), m_gpsCmd);   // adresse choisie sur la carte (ou effacée si retapée)

    fermerFormulaireCommande();
    afficherCommandes();                       // Refresh (Actualiser)

    if (modification) {
        Sons::jouer(Sons::Commande);           // son : la commande est modifiée
        Fenetre::message(this, "Commande modifiée",
                         QString("La commande %1 de %2 a été modifiée.\nNet à payer : %3 DT TTC\nLivraison %4 : %5")
                             .arg(C.getId(), C.getClient(), montantCmd(totalTtcCmd(C)), C.getNumLivraison(), C.getLivreur()),
                         Fenetre::Succes);
    } else {
        // nouvelle commande ajoutée : UNIQUEMENT la guirlande + confettis + son (pas de fenêtre par-dessus)
        QString detail = QString("%1 · %2 · %3 DT TTC").arg(C.getId(), C.getClient(), montantCmd(totalTtcCmd(C)));
        if (!C.getLivreur().isEmpty()) detail += QString(" · livraison %1 : %2").arg(C.getNumLivraison(), C.getLivreur());
        const QDate jour = C.getDateLivraison();
        const QString arrivee = jour.isValid()
            ? QString::fromUtf8("Livraison prévue le %1").arg(QLocale(QLocale::French).toString(jour, "dddd d MMMM"))
            : QString::fromUtf8("Livraison à planifier");
        CamionCommande::lancer(ui->centralwidget, C.getId(), detail, arrivee);   // le camion Dar el san3aa part livrer
    }

    prevenirClient(C, ancienne, modification); // métier 5 : e-mail au client

    // nouveaux métiers : livrée depuis le formulaire -> signature du client
    if (C.getStatut() == "Livrée" && ancienne.getStatut() != "Livrée")
        signerCommande(C.getId());
}

// READ (détail) et DELETE
// --- CRUD (interface) - READ d'une commande : fiche détail (Commande::chercher()) avec la
//     livraison, les produits et leurs compositions ; boutons Modifier / Expédier / Étiquette.
void MainWindow::voirCommande(const QString &id)
{
    Commande C;
    if (!C.chercher(id)) {
        Fenetre::warning(this, "Commande introuvable",
                             QString("La commande %1 n'existe plus dans la base.").arg(id));
        afficherCommandes();
        return;
    }
    if (Droits::livreur() && !Droits::saLivraison(id)) return;
    const bool gestion = Droits::peut("commande", Droits::Modifier);   // le livreur consulte, livre et encaisse

    QDialog dlg(this);
    dlg.setWindowTitle(QString("Commande %1").arg(id));
    dlg.setStyleSheet(STYLE_DETAIL_CMD);
    dlg.resize(1120, 700);
    auto *racine = new QVBoxLayout(&dlg);
    racine->setContentsMargins(0, 0, 0, 16);
    racine->setSpacing(12);

    // en-tête
    auto *entete = new QFrame;
    entete->setObjectName("enteteDetail");
    entete->setFixedHeight(76);
    auto *layEntete = new QHBoxLayout(entete);
    layEntete->setContentsMargins(24, 10, 24, 10);
    auto *textes = new QVBoxLayout;
    auto *titre = new QLabel(QString("Commande %1").arg(id));
    titre->setObjectName("titreDetail");
    auto *sousTitre = new QLabel(QString("%1  ·  %2").arg(C.getClient(), C.getDate().toString("dd/MM/yyyy")));
    sousTitre->setObjectName("sousTitreDetail");
    textes->addWidget(titre);
    textes->addWidget(sousTitre);
    layEntete->addLayout(textes);
    layEntete->addStretch();
    layEntete->addWidget(Gabarit::badge(C.getStatut()));
    layEntete->addWidget(Gabarit::badge(C.getPaiement()));
    racine->addWidget(entete);

    // carte d'informations (clé / valeur)
    auto carte = [](const QString &section, const QList<QPair<QString, QWidget *>> &champs) {
        auto *f = new QFrame;
        f->setProperty("class", "carteDetail");
        auto *g = new QGridLayout(f);
        g->setContentsMargins(18, 12, 18, 14);
        g->setHorizontalSpacing(16);
        g->setVerticalSpacing(6);
        auto *t = new QLabel(section);
        t->setProperty("class", "sectionDetail");
        g->addWidget(t, 0, 0, 1, 2);
        int r = 1;
        for (const auto &c : champs) {
            auto *cle = new QLabel(c.first);
            cle->setProperty("class", "cleDetail");
            g->addWidget(cle, r, 0);
            g->addWidget(c.second, r, 1);
            ++r;
        }
        g->setColumnStretch(1, 1);
        return f;
    };
    auto valeur = [](const QString &texte) {
        auto *l = new QLabel(texte.isEmpty() ? QStringLiteral("—") : texte);
        l->setProperty("class", "valeurDetail");
        return l;
    };

    // corps : à gauche livraison + produits, à droite client + historique (nouveaux métiers)
    auto *corps = new QHBoxLayout;
    corps->setContentsMargins(0, 0, 20, 0);
    corps->setSpacing(0);
    auto *gauche = new QVBoxLayout;
    gauche->setSpacing(12);
    corps->addLayout(gauche, 3);

    auto *cartes = new QHBoxLayout;
    cartes->setContentsMargins(20, 0, 20, 0);
    cartes->setSpacing(12);
    cartes->addWidget(carte("Livraison " + C.getNumLivraison(),
                            { {"Adresse", valeur(C.getAdresse())},
                              {"Livreur", valeur(C.getLivreur())},
                              {"Date prévue", valeur(C.getDateLivraison().toString("dd/MM/yyyy"))},
                              {"Statut", Gabarit::badge(C.getStatutLivraison())} }));
    gauche->addLayout(cartes);

    // produits (avec la composition de chaque paquet)
    auto *carteProduits = new QFrame;
    carteProduits->setProperty("class", "carteDetail");
    auto *layProduits = new QVBoxLayout(carteProduits);
    layProduits->setContentsMargins(18, 12, 18, 14);
    layProduits->setSpacing(8);
    auto *sectionProduits = new QLabel(texteIcone(":/icons/c_gift.png", QString("Produits (%1)").arg(C.getLignes().size())));
    sectionProduits->setProperty("class", "sectionDetail");
    layProduits->addWidget(sectionProduits);

    auto *defilement = new QScrollArea;
    defilement->setWidgetResizable(true);
    defilement->setFrameShape(QFrame::NoFrame);
    defilement->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *liste = new QWidget;
    liste->setObjectName("listeDetail");
    auto *layListe = new QVBoxLayout(liste);
    layListe->setContentsMargins(0, 0, 0, 0);
    layListe->setSpacing(10);
    for (const LigneCommande &l : C.getLignes()) {
        Produit p;
        const bool connu = p.charger(l.idProduit);
        const bool perso = connu && l.composition != p.composition();
        auto *ligne = new QHBoxLayout;
        ligne->setSpacing(12);
        auto *photo = new QLabel;
        photo->setFixedSize(44, 44);
        photo->setPixmap(vignetteCmd(connu ? p.image() : QString(), 44));
        auto *infos = new QVBoxLayout;
        infos->setSpacing(2);
        auto *nom = new QLabel(QString("%1  ×  %2 paquet(s)%3").arg(l.nom.toHtmlEscaped()).arg(l.quantite)
                                   .arg(perso ? "  <span style=\"color:#E2712B;font-size:11px;\">● personnalisé</span>"
                                              : QString()));
        nom->setProperty("class", "nomProduitDetail");
        auto *compo = new QLabel(QString("%1   (%2 pièces / paquet · %3 DT le paquet)")
                                     .arg(compositionLisible(l.composition)).arg(l.pieces())
                                     .arg(montantCmd(l.prix)));
        compo->setProperty("class", "compoDetail");
        infos->addWidget(nom);
        infos->addWidget(compo);
        auto *total = new QLabel(montantCmd(l.quantite * l.prix) + " DT");
        total->setProperty("class", "totalDetail");
        ligne->addWidget(photo);
        ligne->addLayout(infos, 1);
        ligne->addWidget(total);
        layListe->addLayout(ligne);
    }
    layListe->addStretch();
    defilement->setWidget(liste);
    layProduits->addWidget(defilement, 1);

    if (C.getRemise() > 0) {                   // nouveaux métiers : remise de fidélité
        auto *layRemise = new QHBoxLayout;
        auto *cleRemise = new QLabel(QString("Sous-total %1 DT  ·  remise fidélité %2 %")
                                         .arg(montantCmd(C.getTotalBrut())).arg(C.getRemise()));
        cleRemise->setProperty("class", "compoDetail");
        auto *valRemise = new QLabel("− " + montantCmd(C.getMontantRemise()) + " DT");
        valRemise->setStyleSheet("color:#13878A;font-weight:bold;");
        layRemise->addWidget(cleRemise);
        layRemise->addStretch();
        layRemise->addWidget(valRemise);
        layProduits->addLayout(layRemise);
    }
    auto *layTotal = new QHBoxLayout;
    auto *legende = new QLabel(QString("NET À PAYER TTC  (HT %1 DT + TVA %2 % + timbre)")
                                   .arg(montantCmd(C.getTotal())).arg(qRound(Produit::TAUX_TVA * 100)));
    legende->setProperty("class", "cleDetail");
    auto *grandTotal = new QLabel(montantCmd(totalTtcCmd(C)) + " DT");
    grandTotal->setObjectName("grandTotalDetail");
    layTotal->addWidget(legende);
    layTotal->addStretch();
    layTotal->addWidget(grandTotal);
    layProduits->addLayout(layTotal);

    // devis confirmé : ce qui manquait dans le stock (à fabriquer / à l'atelier / fabriqué)
    const QList<ArticleAFabriquer> aFabriquer = Fabrication::articles(id);
    const QString etatFabrication = Fabrication::etat(id);
    const QString numeroDevis = Devis::devisDeCommande(id);
    if (!aFabriquer.isEmpty() || !numeroDevis.isEmpty()) {
        QString texte;
        QString fond = "#E2EEE4", bord = "#3F7A58", couleur = "#3F7A58";
        if (!numeroDevis.isEmpty()) texte = QString("Commande créée à partir du devis <b>%1</b>. ").arg(numeroDevis);
        if (etatFabrication == "A") {
            fond = "#FBEADB"; bord = "#F4C29F"; couleur = "#B9561A";
            texte += QString("<b>Stock insuffisant</b> : il manque %1. Cliquez sur « Fabriquer » pour l'ordre de fabrication.")
                         .arg(Fabrication::resume(aFabriquer).toHtmlEscaped());
        } else if (etatFabrication == "F") {
            fond = "#F6EACB"; bord = "#C2861E"; couleur = "#C2861E";
            texte += QString("<b>En fabrication</b> à l'atelier (OF-%1) : %2. Le bon de livraison sera prêt quand l'atelier "
                             "aura fini.").arg(id, Fabrication::resume(aFabriquer).toHtmlEscaped());
        } else if (!aFabriquer.isEmpty()) {
            texte += QString("Fabriqué par l'atelier : %1. <b>Commande complète</b>.")
                         .arg(Fabrication::resume(aFabriquer, false).toHtmlEscaped());
        } else {
            texte += "Tous les paquets étaient en stock.";
        }
        auto *bandeau = new QLabel(texte);
        bandeau->setWordWrap(true);
        bandeau->setTextFormat(Qt::RichText);
        bandeau->setStyleSheet(QString("background:%1;border:1px solid %2;border-radius:10px;padding:8px 12px;color:%3;"
                                       "font-size:12px;").arg(fond, bord, couleur));
        auto *margeBandeau = new QHBoxLayout;
        margeBandeau->setContentsMargins(20, 0, 20, 0);
        margeBandeau->addWidget(bandeau);
        gauche->addLayout(margeBandeau);
    }

    auto *margeProduits = new QHBoxLayout;
    margeProduits->setContentsMargins(20, 0, 20, 0);
    margeProduits->addWidget(carteProduits);
    gauche->addLayout(margeProduits, 1);

    auto *droite = new QVBoxLayout;
    droite->setSpacing(12);
    if (gestion) droite->addWidget(carteClientDetail(C));   // crédit et remise du client
    droite->addWidget(timelineDetail(C), 1);
    corps->addLayout(droite, 2);
    racine->addLayout(corps, 1);

    // boutons : cycle de vie (annuler, étape suivante), modifier, fermer
    const QString statut = C.getStatut();
    const bool verrouillee = Commande::estVerrouillee(statut);
    QString action;                                    // choisie dans la fenêtre, exécutée après
    auto *boutons = new QHBoxLayout;
    boutons->setContentsMargins(20, 0, 20, 0);
    if (verrouillee) {
        auto *cadenas = new QLabel(statut == "Livrée"
                                       ? texteIcone(":/icons/c_lock.png", QString("Commande livrée le %1 : lecture seule")
                                             .arg(C.getDateLivraison().toString("dd/MM/yyyy")))
                                       : texteIcone(":/icons/c_lock.png", "Commande annulée : lecture seule"));
        cadenas->setObjectName("verrouDetail");
        boutons->addWidget(cadenas);
    } else {
        auto *annuler = new QPushButton("Annuler la commande");
        annuler->setObjectName("annulerDetail");
        annuler->setCursor(Qt::PointingHandCursor);
        boutons->addWidget(annuler);
        annuler->setVisible(gestion);
        connect(annuler, &QPushButton::clicked, &dlg, [&] { action = "Annulée"; dlg.accept(); });
    }
    boutons->addStretch();
    if (!verrouillee) {
        auto *modifier = new QPushButton("Modifier");
        modifier->setObjectName("modifierDetail");
        modifier->setCursor(Qt::PointingHandCursor);
        boutons->addWidget(modifier);
        modifier->setVisible(gestion);
        connect(modifier, &QPushButton::clicked, &dlg, [&] { action = "modifier"; dlg.accept(); });
        const QString suivante = Commande::etapeSuivante(statut);
        if (etatFabrication == "A") {             // devis confirmé, stock insuffisant
            auto *fabriquer = new QPushButton("  Fabriquer");
            fabriquer->setCursor(Qt::PointingHandCursor);
            fabriquer->setToolTip("Envoyer l'ordre de fabrication de ce qui manque à l'atelier");
            fabriquer->setStyleSheet("QPushButton{background:#E2712B;color:white;border:none;border-radius:8px;"
                                     "padding:7px 16px;font-weight:bold;}QPushButton:hover{background:#E2712B;}");
            boutons->addWidget(fabriquer);
            fabriquer->setVisible(gestion);
            connect(fabriquer, &QPushButton::clicked, &dlg, [&] { action = "fabriquer"; dlg.accept(); });
        }
        auto *avancer = new QPushButton(suivante == "Livrée" ? "  Marquer livrée" : "  Expédier (En cours)");
        avancer->setIcon(QIcon(suivante == "Livrée" ? ":/icons/e_check.png" : ":/icons/e_arrow.png"));
        avancer->setCursor(Qt::PointingHandCursor);
        if (suivante == "En cours" && !etatFabrication.isEmpty()) {
            avancer->setEnabled(false);
            avancer->setToolTip("La commande attend la fabrication : elle partira quand l'atelier aura fini");
        }
        boutons->addWidget(avancer);
        connect(avancer, &QPushButton::clicked, &dlg, [&, suivante] { action = suivante; dlg.accept(); });
    }
    auto *etiquette = new QPushButton(iconeEtiquette(), "  Étiquette");
    etiquette->setObjectName("modifierDetail");
    etiquette->setCursor(Qt::PointingHandCursor);
    etiquette->setToolTip("Étiquette d'expédition avec code-barres (impression ou PDF)");
    boutons->insertWidget(1, etiquette);
    connect(etiquette, &QPushButton::clicked, &dlg, [&] { action = "etiquette"; dlg.accept(); });

    // ---- nouveaux métiers : bon de livraison PDF, signature, encaissement ----
    auto *bon = new QPushButton(QIcon(":/icons/e_pdf_teal.png"), "  Imprimer le bon de livraison");
    bon->setObjectName("modifierDetail");
    bon->setCursor(Qt::PointingHandCursor);
    bon->setToolTip("Bon de livraison A4 (PDF) avec QR code de suivi et signature du client");
    if (!etatFabrication.isEmpty() && statut == "Préparation") {   // devis confirmé : stock pas encore complet
        bon->setEnabled(false);
        bon->setToolTip("Le bon de livraison sera prêt quand les paquets qui manquent seront fabriqués");
    }
    if (statut == "Livrée") {                  // facture (cachet + signature de réception du client)
        auto *facture = new QPushButton(QIcon(":/icons/e_pdf_teal.png"), "  Facture");
        facture->setObjectName("modifierDetail");
        facture->setCursor(Qt::PointingHandCursor);
        facture->setToolTip(Commande::aSignature(id) ? "Facture A4 avec la signature du client et le cachet"
                                                     : "Facture A4 avec le cachet (pas encore de signature du client)");
        boutons->insertWidget(1, facture);
        facture->setVisible(gestion);
        connect(facture, &QPushButton::clicked, &dlg, [&] { action = "facture"; dlg.accept(); });
        auto *avoir = new QPushButton(QIcon(":/icons/e_pdf_teal.png"), "  Avoir");
        avoir->setObjectName("modifierDetail");
        avoir->setCursor(Qt::PointingHandCursor);
        avoir->setToolTip("Facture d'avoir AV-AAAA-NNNN : annuler tout ou partie de la facture\n"
                          "(retour de marchandise, erreur, remise accordée après la facture)");
        boutons->insertWidget(2, avoir);
        avoir->setVisible(gestion);
        connect(avoir, &QPushButton::clicked, &dlg, [&] { action = "avoir"; dlg.accept(); });
    }
    boutons->insertWidget(2, bon);
    connect(bon, &QPushButton::clicked, &dlg, [&] { action = "bon"; dlg.accept(); });
    auto *preFacture = new QPushButton(QIcon(":/icons/e_pdf_teal.png"), "  Bon de commande");
    preFacture->setObjectName("modifierDetail");
    preFacture->setCursor(Qt::PointingHandCursor);
    preFacture->setToolTip("Bon de commande A4 (PDF) avec le QR code de suivi et le cachet du client : celui qui est envoyé par e-mail");
    boutons->insertWidget(2, preFacture);
    preFacture->setVisible(gestion);
    connect(preFacture, &QPushButton::clicked, &dlg, [&] { action = "prefacture"; dlg.accept(); });
    if ((statut == "Préparation" || statut == "En cours") && livreurDeCommande(id) > 0) {
        auto *livreur = new QPushButton(QIcon(":/icons/c_edit.png"), "  Page du livreur");
        livreur->setObjectName("modifierDetail");
        livreur->setCursor(Qt::PointingHandCursor);
        livreur->setToolTip("QR code pour le téléphone du livreur : il fait signer le client et note le paiement");
        boutons->insertWidget(3, livreur);
        connect(livreur, &QPushButton::clicked, &dlg, [&] { action = "livreur"; dlg.accept(); });
    }
    if (statut == "Livrée" && !Commande::aSignature(id)) {
        auto *signer = new QPushButton("  Faire signer");
        signer->setIcon(QIcon(":/icons/c_edit.png"));
        signer->setObjectName("modifierDetail");
        signer->setCursor(Qt::PointingHandCursor);
        boutons->insertWidget(3, signer);
        connect(signer, &QPushButton::clicked, &dlg, [&] { action = "signer"; dlg.accept(); });
    }
    if (statut != "Annulée" && (C.getPaiement() == "En attente" || C.getPaiement() == "À crédit")) {
        auto *encaisser = new QPushButton(QIcon(":/icons/c_card.png"),
                                          C.getPaiement() == "À crédit" ? "  Régler le crédit" : "  Encaisser");
        encaisser->setObjectName("modifierDetail");
        encaisser->setCursor(Qt::PointingHandCursor);
        encaisser->setToolTip(QString("Le client paie %1 DT TTC : le paiement passe à « Payé »").arg(montantCmd(resteDuCmd(C))));
        boutons->insertWidget(boutons->count() - 1, encaisser);   // avant le ressort / les actions
        connect(encaisser, &QPushButton::clicked, &dlg, [&] { action = "encaisser"; dlg.accept(); });
    }
    auto *fermer = new QPushButton("Fermer");
    fermer->setObjectName(verrouillee ? QString() : QString("modifierDetail"));
    fermer->setCursor(Qt::PointingHandCursor);
    boutons->addWidget(fermer);
    racine->addLayout(boutons);
    connect(fermer, &QPushButton::clicked, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted || action.isEmpty()) return;
    if (action == "modifier") ouvrirFormulaireCommande(id);
    else if (action == "etiquette") imprimerEtiquette(id);
    else if (action == "bon") bonDeLivraisonPdf(this, C);
    else if (action == "fabriquer") fabriquerCommande(id);
    else if (action == "facture") imprimerFacture(id);
    else if (action == "avoir") etablirAvoir(id);
    else if (action == "prefacture") bonDeCommandePdf(this, C);
    else if (action == "signer") signerCommande(id);
    else if (action == "encaisser") encaisserCommande(id);
    else if (action == "livreur") afficherLienLivreur(this, C);
    else changerStatutCommande(id, action);
}

// Expédier (En cours), marquer livrée ou annuler, avec confirmation
// --- UPDATE du statut : Expédier, Marquer livrée ou Annuler (Commande::changerStatut()).
//     Le cycle de vie est contrôlé par la classe ; une annulation remet les paquets en stock.
void MainWindow::changerStatutCommande(const QString &id, const QString &nouveau)
{
    if (nouveau == "Annulée" && !Droits::exiger(this, "commande", Droits::Modifier)) return;
    Commande C;
    if (!C.chercher(id)) {
        afficherCommandes();
        return;
    }
    QString question;
    if (nouveau == "En cours")
        question = QString("Expédier la commande %1 de %2 ?\n\n"
                           "Le client et les produits ne pourront plus être modifiés.").arg(id, C.getClient());
    else if (nouveau == "Livrée")
        question = QString("Confirmer la livraison de la commande %1 de %2 ?\n\n"
                           "La commande sera verrouillée (lecture seule).").arg(id, C.getClient());
    else
        question = QString("Annuler la commande %1 de %2 ?\n\n"
                           "Les paquets reviennent dans le stock. Cette action est définitive.").arg(id, C.getClient());
    // fenêtre commune (design/fenetres.cpp)
    if (!Fenetre::confirmer(this, "Statut de la commande", question,
                            nouveau == "Annulée" ? "Annuler la commande" : "Confirmer", nouveau == "Annulée", "Retour"))
        return;

    QString erreur, info;
    if (!C.changerStatut(nouveau, &erreur, &info)) {
        Fenetre::warning(this, "Statut non modifié", erreur);
        return;
    }
    afficherCommandes();
    if (C.chercher(id))                        // métier 6 : SMS au client (expédiée, livrée, annulée)
        m_sms->envoyer(C, nouveau);
    // le client garde UN seul e-mail (animation, QR de suivi, bon de commande) : pas de bon de livraison ici,
    // il s'envoie à la main depuis son aperçu
    if (nouveau == "En cours")                 // expédiée : le livreur reçoit sa livraison par e-mail
        prevenirLivreur(id);
    Fenetre::information(this, "Statut de la commande",
                             QString("La commande %1 est maintenant « %2 ».%3")
                                 .arg(id, nouveau, info.isEmpty() ? QString() : "\n" + info));
    if (nouveau == "Livrée")                   // nouveaux métiers : le client signe à la réception
        signerCommande(id);
}

// Clic droit sur une commande : voir, modifier, étape suivante, annuler, supprimer
void MainWindow::menuCommande(const QPoint &pos)
{
    QTableWidget *t = ui->ordersTable;
    const int r = t->rowAt(pos.y());
    const LigneListe ligne = m_listeCmd.value(r);
    const QString id = ligne.commande, statut = ligne.statut, paiement = ligne.paiement;
    if (id.isEmpty()) return;                  // devis pas encore confirmé : pas de commande

    QMenu menu(this);
    menu.setStyleSheet("QMenu{background:white;border:1px solid #EAE2D5;border-radius:8px;padding:6px;"
                       "font-family:'DS Manrope';font-size:12px;color:#16363A;}"
                       "QMenu::item{padding:7px 22px;border-radius:6px;}"
                       "QMenu::item:selected{background:#F3EDE3;color:#13878A;}"
                       "QMenu::item:disabled{color:#7C9A96;}"
                       "QMenu::separator{height:1px;background:#F3EDE3;margin:4px 8px;}");
    menu.addAction("Voir le détail", this, [this, id] { voirCommande(id); });
    menu.addAction(iconeEtiquette(), "Étiquette d'expédition", this, [this, id] { imprimerEtiquette(id); });
    menu.addAction(QIcon(":/icons/e_pdf_teal.png"), "Bon de commande (PDF)", this, [this, id] {
        Commande c;
        if (c.chercher(id)) bonDeCommandePdf(this, c);
    });
    menu.addAction("Envoyer le bon de commande au client (e-mail)", this, [this, id] {
        Commande c;
        if (c.chercher(id)) m_mail->envoyer(c);   // bon de commande PDF joint + QR code de suivi
    });
    menu.addAction(QIcon(":/icons/e_pdf_teal.png"), "Bon de livraison (PDF)", this, [this, id] {
        Commande c;
        if (c.chercher(id)) bonDeLivraisonPdf(this, c);
    });
    if (statut != "Annulée" && (paiement == "En attente" || paiement == "À crédit"))
        menu.addAction(QIcon(":/icons/c_card.png"), paiement == "À crédit" ? "Régler le crédit" : "Encaisser le paiement",
                       this, [this, id] { encaisserCommande(id); });
    QAction *modifier = menu.addAction("Modifier", this, [this, id] { ouvrirFormulaireCommande(id); });
    modifier->setEnabled(!Commande::estVerrouillee(statut));
    menu.addSeparator();
    const QString suivante = Commande::etapeSuivante(statut);
    if (!suivante.isEmpty())
        menu.addAction(QIcon(suivante == "Livrée" ? ":/icons/e_check_teal.png" : ":/icons/e_arrow_teal.png"),
                       suivante == "Livrée" ? "Marquer livrée" : "Expédier (En cours)", this,
                       [this, id, suivante] { changerStatutCommande(id, suivante); });
    QAction *annuler = menu.addAction("Annuler la commande", this, [this, id] { changerStatutCommande(id, "Annulée"); });
    annuler->setEnabled(!Commande::estVerrouillee(statut));
    menu.addSeparator();
    QAction *supprimer = menu.addAction("Supprimer", this, [this, id] { supprimerCommande(id); });
    supprimer->setEnabled(Commande::peutSupprimer(statut));
    supprimer->setVisible(Droits::peut("commande", Droits::Supprimer));
    menu.exec(t->viewport()->mapToGlobal(pos));
}

// --- CRUD (interface) - DELETE : demande de confirmation, puis Commande::supprimer().
//     Le bouton Supprimer est grisé pour une commande En cours ou Livrée.
void MainWindow::supprimerCommande(const QString &id)
{
    if (!Droits::exiger(this, "commande", Droits::Supprimer)) return;
    Commande C;
    if (!C.chercher(id)) {
        afficherCommandes();
        return;
    }
    if (!Commande::peutSupprimer(C.getStatut())) {
        Fenetre::warning(this, "Suppression impossible",
                             C.getStatut() == "Livrée"
                                 ? QString("Une commande livrée reste dans l'historique : elle ne peut pas être supprimée.")
                                 : QString("La commande %1 est en cours de livraison : annulez-la d'abord.").arg(id));
        return;
    }
    // v49 : même fenêtre que partout (titre « Supprimer la commande ? », le nom surligné, action nommée)
    QString texte = QString("<span style=\"background:#C4ECE2;color:#0F6F74;font-weight:700;\">&nbsp;%1 · %2&nbsp;</span> "
                            "ira dans la corbeille des commandes : vous pourrez la restaurer.")
                        .arg(id, C.getClient().toHtmlEscaped());
    if (C.getStatut() != "Livrée" && C.getStatut() != "Annulée")
        texte += "<br><br>Les paquets commandés sont remis en stock (ils seront repris si vous la restaurez).";
    if (!Confirmation::confirmerAction(this, "Supprimer la commande ?", texte, "Supprimer la commande", true))
        return;

    QString erreur;
    bool test = Ctmp.supprimer(id, &erreur);   // appel de supprimer() via l'attribut Ctmp
    if (!test) {
        Fenetre::critical(this, "Suppression impossible",
                              "Suppression non effectuée dans Oracle.\n\n" + erreur);
        return;
    }
    afficherCommandes();                       // Refresh (Actualiser)

    // notification « supprimée » : un clic dessus ouvre la corbeille pour la restaurer
    if (m_centreNotifs) {
        NotificationApp n;
        n.cle = QString("cmd-supprimee-%1-%2").arg(id).arg(QDateTime::currentSecsSinceEpoch());
        n.categorie = "alerte";
        n.titre = "Commande supprimée : " + id;
        n.message = QString("%1 · dans la corbeille, cliquer pour la restaurer").arg(C.getClient());
        n.module = "corbeille";
        n.cible = id;
        n.date = QDateTime::currentDateTime();
        m_centreNotifs->ajouter(n);
    }

    // on peut revenir en arrière tout de suite
    if (Fenetre::choisir(this, "Commande supprimée",
                         QString("La commande %1 de %2 est dans la corbeille.").arg(id, C.getClient()),
                         {"Annuler la suppression", "OK"}, Fenetre::Succes, 1) == 0)
        restaurerCommande(id);
}

// Restaure une commande de la corbeille (bouton, notification, « Annuler la suppression »)
bool MainWindow::restaurerCommande(const QString &id)
{
    QString nouvelId, erreur;
    if (!Commande::restaurer(id, &nouvelId, &erreur)) {
        Fenetre::warning(this, "Restauration impossible", erreur);
        return false;
    }
    afficherCommandes();
    Fenetre::information(this, "Commande restaurée",
                             nouvelId == id
                                 ? QString("La commande %1 est revenue, exactement comme avant.").arg(id)
                                 : QString("La commande est revenue sous le numéro %1 (son ancien numéro %2 "
                                           "a été donné à une autre commande).").arg(nouvelId, id));
    return true;
}

// HISTORIQUE (ancienne « Corbeille ») : deux onglets
//   « Ventes terminées » : commandes livrées dont la facture est faite (voir, imprimer / envoyer la facture)
//   « Supprimées »       : les commandes supprimées, avec « Restaurer » et « Supprimer définitivement ».
// Même présentation que la fiche détail d'une commande : bandeau dégradé, cartes blanches, badges.
void MainWindow::afficherCorbeilleCmd(bool terminees)
{
    auto mode = std::make_shared<bool>(terminees);
    QDialog dlg(this);
    dlg.setWindowTitle("Historique des commandes");
    dlg.resize(1000, 620);
    dlg.setStyleSheet(QString(STYLE_DETAIL_CMD) + R"(
        QFrame[class="ligneCorbeille"]{background:white;border:1px solid #EAE2D5;border-radius:14px;}
        QFrame[class="ligneCorbeille"]:hover{border:1px solid #DCD2C1;}
        QLabel[class="idCorbeille"]{color:#13878A;font-size:15px;font-weight:bold;}
        QLabel[class="clientCorbeille"]{color:#16363A;font-size:12px;}
        QLabel[class="infoCorbeille"]{color:#5AA29B;font-size:11px;}
        QLabel[class="montantCorbeille"]{color:#13878A;font-size:14px;font-weight:bold;}
        QPushButton#restaurerCorbeille{padding:7px 16px;border-radius:9px;}
        QPushButton#supprimerCorbeille{background:white;color:#B4432F;border:1px solid #F6E1DA;padding:7px 12px;
                                       border-radius:9px;}
        QPushButton#supprimerCorbeille:hover{background:#F6E1DA;}
        QPushButton:disabled{background:#F3EDE3;color:#5AA29B;border:1px solid #EAE2D5;}
        QLabel#videCorbeille{color:#5AA29B;font-size:14px;}
        QPushButton#factureHisto{background:white;color:#13878A;border:1px solid #DCD2C1;padding:7px 14px;border-radius:9px;
                                 font-weight:bold;}
        QPushButton#factureHisto:hover{background:#F3EDE3;}
    )");
    auto *racine = new QVBoxLayout(&dlg);
    racine->setContentsMargins(0, 0, 0, 16);
    racine->setSpacing(14);

    // ---- bandeau ----
    auto *entete = new QFrame;
    entete->setObjectName("enteteDetail");
    entete->setFixedHeight(80);
    auto *layEntete = new QHBoxLayout(entete);
    layEntete->setContentsMargins(24, 10, 24, 10);
    auto *icone = new QLabel;
    icone->setPixmap(DevisUi::icone("historique", Qt::white, 30));
    layEntete->addWidget(icone);
    layEntete->addSpacing(8);
    auto *textes = new QVBoxLayout;
    auto *titre = new QLabel("Historique des commandes");
    titre->setObjectName("titreDetail");
    auto *sousTitre = new QLabel;
    sousTitre->setObjectName("sousTitreDetail");
    textes->addWidget(titre);
    textes->addWidget(sousTitre);
    layEntete->addLayout(textes);
    layEntete->addStretch();
    racine->addWidget(entete);
    auto *onglets = new QHBoxLayout;
    onglets->setContentsMargins(20, 0, 20, 0);
    onglets->setSpacing(8);
    auto *ongletTerminees = new QPushButton;
    auto *ongletSupprimees = new QPushButton;
    onglets->addWidget(Gabarit::barreOnglets({ongletTerminees, ongletSupprimees}));   // v48 : même barre partout
    onglets->addStretch();
    racine->addLayout(onglets);

    // ---- liste (une carte par commande) ----
    auto *defilement = new QScrollArea;
    defilement->setWidgetResizable(true);
    defilement->setFrameShape(QFrame::NoFrame);
    auto *liste = new QWidget;
    liste->setObjectName("listeDetail");
    auto *layListe = new QVBoxLayout(liste);
    layListe->setContentsMargins(20, 0, 20, 0);
    layListe->setSpacing(10);
    defilement->setWidget(liste);
    racine->addWidget(defilement, 1);

    // ---- bas ----
    auto *bas = new QHBoxLayout;
    bas->setContentsMargins(20, 0, 20, 0);
    auto *vider = new QPushButton(QIcon(":/icons/c_trash.png"), "  Vider les supprimées");
    vider->setObjectName("annulerDetail");
    auto *fermer = new QPushButton("Fermer");
    fermer->setObjectName("modifierDetail");
    for (QPushButton *b : {vider, fermer}) b->setCursor(Qt::PointingHandCursor);
    bas->addWidget(vider);
    bas->addStretch();
    bas->addWidget(fermer);
    racine->addLayout(bas);
    connect(fermer, &QPushButton::clicked, &dlg, &QDialog::accept);

    // une carte de l'historique : n° et client, montant et détails, statut, paiement, puis les boutons
    auto ajouterCarte = [layListe](const QString &id, const QString &client, double montant, const QString &details,
                                   const QString &aide, const QString &statut, const QString &paiement,
                                   const QList<QPushButton *> &boutons) {
        auto texte = [](const QString &t, const char *classe) {
            auto *l = new QLabel(t);
            l->setProperty("class", classe);
            return l;
        };
        auto *carte = new QFrame;
        carte->setProperty("class", "ligneCorbeille");
        auto *h = new QHBoxLayout(carte);
        h->setContentsMargins(18, 12, 14, 12);
        h->setSpacing(14);
        auto *gauche = new QVBoxLayout;
        gauche->setSpacing(2);
        gauche->addWidget(texte(id, "idCorbeille"));
        gauche->addWidget(texte(client.toHtmlEscaped(), "clientCorbeille"));
        h->addLayout(gauche);
        auto *milieu = new QVBoxLayout;
        milieu->setSpacing(2);
        milieu->addWidget(texte(montantCmd(ttcDepuisHt(montant)) + " DT", "montantCorbeille"));
        QLabel *infos = texte(details, "infoCorbeille");
        infos->setToolTip(aide);
        milieu->addWidget(infos);
        h->addLayout(milieu, 1);
        h->addWidget(Gabarit::badge(statut));
        h->addWidget(Gabarit::badge(paiement));
        for (QPushButton *b : boutons) {
            b->setCursor(Qt::PointingHandCursor);
            h->addWidget(b);
        }
        layListe->addWidget(carte);
    };
    auto bouton = [](const QIcon &icone, const QString &texte, const char *style, const QString &aide) {
        auto *b = new QPushButton(icone, texte);
        b->setObjectName(style);
        b->setToolTip(aide);
        return b;
    };
    auto messageVide = [layListe](const QString &texte) {
        auto *vide = new QLabel(texte);
        vide->setObjectName("videCorbeille");
        vide->setAlignment(Qt::AlignCenter);
        layListe->addSpacing(60);
        layListe->addWidget(vide);
    };

    std::function<void()> remplir;
    remplir = [&, layListe, sousTitre, vider, mode, ongletTerminees, ongletSupprimees] {
        while (QLayoutItem *item = layListe->takeAt(0)) {     // on vide la liste
            if (item->widget()) item->widget()->deleteLater();
            delete item;
        }
        const QVector<CommandeCorbeille> commandes = Commande::corbeille();
        QList<Vente> finies;                                  // ventes terminées : livrées, facture faite
        for (const Vente &v : Devis::ventes())
            if (v.statutCommande == "Livrée" && !v.idCommande.isEmpty()) finies << v;
        std::sort(finies.begin(), finies.end(), [](const Vente &a, const Vente &b) { return a.idCommande > b.idCommande; });
        const bool peutSupprimer = Droits::peut("commande", Droits::Supprimer);
        ongletTerminees->setText(QString("Ventes terminées (%1)").arg(finies.size()));
        ongletSupprimees->setText(QString("Supprimées (%1)").arg(commandes.size()));
        Gabarit::choisirOnglet(*mode ? ongletTerminees : ongletSupprimees);
        vider->setVisible(!*mode && peutSupprimer);
        vider->setEnabled(!commandes.isEmpty());

        if (*mode) {
            double total = 0;
            for (const Vente &v : finies) total += ttcDepuisHt(v.total);   // TTC, comme dans la liste
            sousTitre->setText(finies.isEmpty() ? QString("Aucune vente terminée pour l'instant")
                                : !Droits::admin() ? QString("%1 vente(s) livrée(s) et facturée(s)").arg(finies.size())
                                                : QString("%1 vente(s) livrée(s) et facturée(s) · %2 DT")
                                                      .arg(finies.size()).arg(montantCmd(total)));
            if (finies.isEmpty()) messageVide("Les ventes arrivées à la facture apparaîtront ici.");
            // les numéros de facture en une seule requête (et pas une par vente)
            QHash<QString, QString> factures;
            QSqlQuery q;
            if (q.exec("SELECT ID, NUM_FACTURE FROM COMMANDE WHERE NUM_FACTURE IS NOT NULL"))
                while (q.next()) factures.insert(q.value(0).toString(), q.value(1).toString());
            for (const Vente &v : finies) {
                const QString idCmd = v.idCommande;
                QPushButton *facture = bouton(DevisUi::iconeQt("facture", "#13878A"), "  Facture", "factureHisto",
                                              "Voir, imprimer ou envoyer la facture");
                QPushButton *avoir = bouton(DevisUi::iconeQt("facture", "#E2712B"), "  Avoir", "factureHisto",
                                            "Facture d'avoir : annuler tout ou partie de la facture\n"
                                            "(retour de marchandise, erreur, remise accordée après la facture)");
                QPushButton *voir = bouton(QIcon(), "Voir", "restaurerCorbeille", QString());
                ajouterCarte(idCmd, v.client, v.total,
                             QString("%1Commandée le %2 · facture %3%4")
                                 .arg(v.devis.isEmpty() ? QString() : "Devis " + v.devis + " · ",
                                      v.dateCommande.toString("dd/MM/yyyy"),
                                      factures.contains(idCmd) ? factures.value(idCmd) : DevisUi::numeroFacture(idCmd),
                                      v.remise.isEmpty() ? QString() : " · remise " + v.remise),
                             QString(), v.statutCommande, v.paiement, {facture, avoir, voir});
                connect(facture, &QPushButton::clicked, &dlg, [this, idCmd] { imprimerFacture(idCmd); });
                connect(avoir, &QPushButton::clicked, &dlg, [this, idCmd] { etablirAvoir(idCmd); });
                connect(voir, &QPushButton::clicked, &dlg, [this, &dlg, idCmd] { dlg.accept(); voirCommande(idCmd); });
            }
            layListe->addStretch();
            return;
        }

        sousTitre->setText(commandes.isEmpty()
                               ? QString("Aucune commande supprimée")
                               : QString("%1 commande%2 supprimée%2 · « Restaurer » la remet comme avant "
                                         "(stock, crédit, livreur, historique)")
                                     .arg(commandes.size()).arg(commandes.size() > 1 ? "s" : ""));
        if (commandes.isEmpty()) messageVide("Aucune commande supprimée.\nLes commandes supprimées apparaîtront ici.");
        for (const CommandeCorbeille &e : commandes) {
            const QString idCmd = e.id;
            QPushButton *restaurer = bouton(QIcon(), "Restaurer", "restaurerCorbeille", QString());
            QPushButton *supprimer = bouton(QIcon(":/icons/c_trash.png"), "", "supprimerCorbeille",
                                            "Supprimer définitivement (elle ne pourra plus être restaurée)");
            ajouterCarte(idCmd, e.client, e.montant,
                         QString("Commandée le %1 · %2 article%3 · supprimée %4")
                             .arg(e.date.toString("dd/MM/yyyy")).arg(e.nbProduits)
                             .arg(e.nbProduits > 1 ? "s" : "")
                             .arg(CentreNotifications::depuis(e.supprimeeLe)),
                         "Supprimée le " + e.supprimeeLe.toString("dd/MM/yyyy à HH:mm"), e.statut, e.paiement,
                         {restaurer, supprimer});
            if (!peutSupprimer) supprimer->hide();
            connect(restaurer, &QPushButton::clicked, &dlg, [&, idCmd] {
                if (restaurerCommande(idCmd)) QTimer::singleShot(0, &dlg, remplir);
            });
            connect(supprimer, &QPushButton::clicked, &dlg, [&, idCmd] {
                if (Fenetre::question(&dlg, "Supprimer définitivement",
                                          QString("Supprimer définitivement la commande %1 ?\n"
                                                  "Elle ne pourra plus être restaurée.").arg(idCmd))
                    != QMessageBox::Yes)
                    return;
                Commande::supprimerDefinitivement(idCmd);
                QTimer::singleShot(0, &dlg, remplir);
            });
        }
        layListe->addStretch();
    };
    connect(vider, &QPushButton::clicked, &dlg, [&] {
        const QVector<CommandeCorbeille> commandes = Commande::corbeille();
        if (Fenetre::question(&dlg, "Vider les supprimées",
                                  QString("Supprimer définitivement les %1 commande(s) supprimée(s) ?\n"
                                          "Elles ne pourront plus être restaurées.").arg(commandes.size()))
            != QMessageBox::Yes)
            return;
        for (const CommandeCorbeille &e : commandes) Commande::supprimerDefinitivement(e.id);
        QTimer::singleShot(0, &dlg, remplir);
    });
    connect(ongletTerminees, &QPushButton::clicked, &dlg, [&, mode] { *mode = true; remplir(); });
    connect(ongletSupprimees, &QPushButton::clicked, &dlg, [&, mode] { *mode = false; remplir(); });
    remplir();
    dlg.exec();
}

//  Clic sur une notification : on ouvre le module (et l'élément) concerné
void MainWindow::ouvrirNotification(const NotificationApp &n)
{
    if (!Droits::admin() && !n.cible.isEmpty() && !Droits::notification(n.module, n.cible)) return;
#ifdef AVEC_ACCUEIL
    if (n.module == "rappels") {               // rappel demandé dans « Ma liste à faire »
        ouvrirMaListe();
        return;
    }
#endif
    if (n.module == "fabriquer") {             // devis confirmé, stock insuffisant : ordre de fabrication
        afficherModule(m_pageCommandes, ui->btnCommandes);
        fermerFormulaireCommande();
        afficherCommandes();
        const QString id = n.cible;
        QTimer::singleShot(50, this, [this, id] { fabriquerCommande(id); });
        return;
    }
#ifdef AVEC_FOURNISSEUR
    if (n.module == "achats") {                // achats aux fournisseurs : onglet « Achats » (page Fournisseurs)
        ui->btnFournisseurs->click();
        if (m_fournisseurs) QTimer::singleShot(0, this, [this] { m_fournisseurs->basculerAchats(true); });
        return;
    }
#endif
    if (n.module == "devis") {                 // devis envoyé / refusé : liste des devis (page Produits)
        ui->btnProduits->click();
        QTimer::singleShot(0, this, [this] { ouvrirListeDevis(); });
        return;
    }
    if (n.module == "production") {            // article très demandé : affecter un employé
        lancerProduction(n.cible.toInt());
        return;
    }
#ifdef AVEC_EQUIPEMENT
    if (n.module == "entretiens") {           // demande d'entretien : planning d'entretien, la demande en évidence
        ui->btnEquipements->click();
        const int id = n.cible.toInt();
        QTimer::singleShot(80, this, [this, id] {
            PlanningDialog dialogue(this);
            dialogue.ouvrirDemande(id);
            dialogue.exec();
            actualiserEquipements();
        });
        return;
    }
#endif
    if (n.module == "corbeille") {             // commande supprimée : on ouvre la corbeille
        afficherModule(m_pageCommandes, ui->btnCommandes);
        QTimer::singleShot(0, this, [this] { afficherCorbeilleCmd(); });
        return;
    }
    if (n.module == "commandes" || n.module.isEmpty()) {
        afficherModule(m_pageCommandes, ui->btnCommandes);
        fermerFormulaireCommande();
        afficherCommandes();
        QTimer::singleShot(0, this, [this] { placerElementsCommandes(); });
        const QString id = n.cible;
        if (id.startsWith("CMD-"))
            QTimer::singleShot(50, this, [this, id] { voirCommande(id); });
        return;
    }
    // autres modules : même effet qu'un clic dans la sidebar
    const QHash<QString, QPushButton *> boutons = {
        {"clients", ui->btnClients},           {"produits", ui->btnProduits},
        {"fournisseurs", ui->btnFournisseurs}, {"equipements", ui->btnEquipements},
        {"employes", ui->btnEmployes}};
    if (QPushButton *b = boutons.value(n.module))
        b->click();
#ifdef AVEC_CLIENT
    if (n.module == "clients" && n.cible.startsWith("CLI"))
        QTimer::singleShot(50, this, [this, id = n.cible] { voirClient(id); });   // directement la fiche de la boutique
#endif
}

namespace {

// Feuille « Commandes par mois » faite a partir des commandes exportees
// (meme statut que l'export ; les mois sans commande sont a 0)
FeuilleExcel feuilleParMois(const FeuilleExcel &commandes)
{
    FeuilleExcel f;
    f.nom = "Commandes par mois";
    f.entetes = QStringList{"Mois", "Nombre de commandes", "Montant total (DT)"};
    f.largeurs = {18, 22, 20};
    f.parMois = true;

    QMap<QDate, QPair<int, double>> parMois;      // 1er du mois -> (nombre, montant), trie par date
    for (const QVariantList &l : commandes.lignes) {
        const QDate d = l.value(2).toDate();
        if (!d.isValid()) continue;
        auto &m = parMois[QDate(d.year(), d.month(), 1)];
        m.first += 1;
        m.second += l.value(3).toDouble();
    }
    if (parMois.isEmpty()) return f;

    const QLocale fr(QLocale::French);
    for (QDate d = parMois.firstKey(); d <= parMois.lastKey(); d = d.addMonths(1)) {
        const auto m = parMois.value(d);
        QString nomMois = fr.toString(d, "MMMM yyyy");
        nomMois[0] = nomMois[0].toUpper();
        f.lignes.append(QVariantList{nomMois, m.first, m.second});
    }
    return f;
}
} // namespace

//  METIER 8 : EXPORT EXCEL / PDF (action rapide « Exporter »)
//  L'utilisateur choisit les statuts à exporter et le format :
//    - Excel (.xlsx) : une feuille par statut + une feuille « commandes par mois », écrite
//      directement (un .xlsx est un zip de fichiers XML) : Excel n'a pas besoin d'être installé ;
//    - PDF : le même contenu mis en page (QPdfWriter).
void MainWindow::on_quickExportCmd_clicked()
{
    // Même page « Imprimer » que Produits : aperçu à gauche, Réglages à droite, format PDF / PNG /
    // imprimante / Excel (l'aperçu montre le fichier Excel tel qu'il s'ouvrira).
    auto *contenu = new QComboBox;
    contenu->addItem("Toutes les commandes", QString());
    for (const char *statut : {"Préparation", "En cours", "Livrée", "Annulée"}) contenu->addItem(statut, QString(statut));
    contenu->addItem("Nombre de commandes par mois", QStringLiteral("__mois__"));
    contenu->setCurrentIndex(qMax(0, contenu->findText(ui->filterStatus->currentText())));   // le statut déjà filtré

    auto creer = [contenu](QString *resume) -> std::shared_ptr<ProduitInterface::DocumentImprimable> {
        const QLocale fr(QLocale::French);
        auto montant = [&fr](double v) { return fr.toString(v, 'f', 3); };
        const QString choix = contenu->currentData().toString();
        const QString date = QDate::currentDate().toString("dd/MM/yyyy");
        if (choix == "__mois__") {
            const FeuilleExcel f = feuilleParMois(feuilleCommandes("Toutes les commandes", QString()));
            QList<TableauImprimable::Ligne> lignes;
            int n = 0;
            double somme = 0;
            for (const QVariantList &l : f.lignes) {
                n += l.value(1).toInt();
                somme += l.value(2).toDouble();
                lignes << TableauImprimable::Ligne{{l.value(0).toString(), QColor("#13878A"), true},
                                                   {QString::number(l.value(1).toInt())},
                                                   {montant(l.value(2).toDouble())}};
            }
            auto doc = std::make_shared<TableauImprimable>(
                "Commandes par mois", "Dar el san3aa  ·  Atelier de confection — commandes et ventes",
                QString("Édité le %1").arg(date), QList<TableauImprimable::Colonne>{{"Mois", 40}, {"Commandes", 25, true}, {"Montant (DT)", 35, true}},
                lignes, QString("Total : %1 commande(s) · %2 DT").arg(n).arg(montant(somme)));
            *resume = QString("<b>%1 mois</b> · %2 page(s) A4").arg(lignes.size()).arg(doc->nombrePages());
            return doc;
        }
        const FeuilleExcel f = feuilleCommandes(contenu->currentText(), choix);
        QList<TableauImprimable::Ligne> lignes;
        double somme = 0;
        for (const QVariantList &l : f.lignes) {
            somme += l.value(3).toDouble();
            const QString statut = l.value(4).toString();
            const QColor c = statut == "Annulée" ? QColor("#B4432F") : statut == "Livrée" ? QColor("#13878A") : QColor("#E2712B");
            lignes << TableauImprimable::Ligne{{l.value(0).toString(), QColor("#13878A"), true},
                                               {l.value(1).toString()},
                                               {l.value(2).toDate().toString("dd/MM/yyyy")},
                                               {montant(l.value(3).toDouble())},
                                               {statut, c, true},
                                               {l.value(5).toString()},
                                               {l.value(7).toString().isEmpty() ? QStringLiteral("—") : l.value(7).toString()},
                                               {l.value(8).toDate().isValid() ? l.value(8).toDate().toString("dd/MM/yyyy") + "\n" + l.value(9).toString()
                                                                              : l.value(9).toString()}};
        }
        auto doc = std::make_shared<TableauImprimable>(
            contenu->currentText(), "Dar el san3aa  ·  Atelier de confection — commandes et ventes",
            QString("Édité le %1   ·   %2 commande(s)").arg(date).arg(lignes.size()),
            QList<TableauImprimable::Colonne>{{"N°", 10}, {"Client", 18}, {"Date", 11}, {"Montant (DT)", 13},
                                              {"Statut", 12}, {"Paiement", 11}, {"Livreur", 12}, {"Livraison", 13}},
            lignes, QString("Total : %1 commande(s) · %2 DT").arg(lignes.size()).arg(montant(somme)));
        *resume = QString("<b>%1 commande(s)</b> · %2 page(s) A4<br>Client, date, montant, statut, paiement et livraison.")
                      .arg(lignes.size()).arg(doc->nombrePages());
        return doc;
    };
    ouvrirImpressionListe(ui->pageCommandes, "Imprimer les commandes",
                          "Aperçu, nombre d'exemplaires et format : PDF, PNG, imprimante ou Excel.",
                          QString("%1 commande(s)").arg(m_chartCmd->total()),
                          {ProduitInterface::creerChamp("Contenu", contenu)}, creer, "commandes_dar_el_san3aa");
}

namespace {

// Zone où le client signe avec la souris (ou un stylet)
class ZoneSignature : public QWidget
{
public:
    explicit ZoneSignature(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedSize(560, 220);
        setCursor(Qt::CrossCursor);
        setAttribute(Qt::WA_StaticContents);
    }
    bool vide() const { return m_trait.isEmpty(); }
    void effacer()
    {
        m_trait = QPainterPath();
        update();
    }
    // image de la signature (fond blanc), pour le PDF
    QImage image() const
    {
        QImage img(size() * 2, QImage::Format_ARGB32);
        img.fill(Qt::white);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(2, 2);
        p.setPen(QPen(QColor("#0F6F74"), 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(m_trait);
        return img;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), Qt::white);
        p.setPen(QPen(QColor("#C4ECE2"), 1, Qt::DashLine));
        p.drawLine(30, height() - 50, width() - 30, height() - 50);   // ligne de signature
        p.setPen(QColor("#5AA29B"));
        Langue::drawText(p, QRect(30, height() - 44, width() - 60, 20), Qt::AlignLeft, "Signez ici");
        p.setPen(QPen(QColor("#E4EFEA"), 1));
        p.drawRect(rect().adjusted(0, 0, -1, -1));
        p.setPen(QPen(QColor("#0F6F74"), 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(m_trait);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        m_trait.moveTo(e->position());
        m_trait.lineTo(e->position() + QPointF(0.1, 0.1));   // un point si on ne bouge pas
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!(e->buttons() & Qt::LeftButton)) return;
        m_trait.lineTo(e->position());
        update();
    }

private:
    QPainterPath m_trait;
};
} // namespace

bool demanderSignatureClient(QWidget *parent, const Commande &c)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(QString("Signature du client - %1").arg(c.getId()));
    dlg.setStyleSheet("QDialog{background:#FAF6EF;}"
                      "QLabel{color:#16363A;font-family:'DS Manrope';}"
                      "QPushButton{background:#13878A;color:white;border:none;border-radius:7px;padding:9px 18px;"
                      "font-weight:bold;}"
                      "QPushButton:hover{background:#13878A;}"
                      "QPushButton[secondaire=\"true\"]{background:#F3EDE3;color:#13878A;}");
    int paquets = 0;
    for (const LigneCommande &l : c.getLignes()) paquets += l.quantite;

    auto *titre = new QLabel("<b style='font-size:16px;'>Réception de la commande</b>");
    auto *texte = new QLabel(QString("Je soussigné(e) <b>%1</b> reconnais avoir reçu la commande <b>%2</b> "
                                     "(%3 paquet%4, %5 DT) en bon état.")
                                 .arg(c.getClient().toHtmlEscaped(), c.getId()).arg(paquets)
                                 .arg(paquets > 1 ? "s" : "").arg(dtCmd(totalTtcCmd(c)) + " TTC"));
    texte->setWordWrap(true);
    auto *zone = new ZoneSignature;
    auto *effacer = new QPushButton("Effacer");
    auto *plusTard = new QPushButton("Plus tard");
    auto *valider = new QPushButton("Valider la signature");
    effacer->setProperty("secondaire", true);
    plusTard->setProperty("secondaire", true);
    for (QPushButton *b : {effacer, plusTard, valider}) b->setCursor(Qt::PointingHandCursor);

    auto *boutons = new QHBoxLayout;
    boutons->addWidget(effacer);
    boutons->addStretch();
    boutons->addWidget(plusTard);
    boutons->addWidget(valider);
    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(22, 18, 22, 16);
    lay->setSpacing(12);
    lay->addWidget(titre);
    lay->addWidget(texte);
    lay->addWidget(zone, 0, Qt::AlignHCenter);
    lay->addLayout(boutons);

    QObject::connect(effacer, &QPushButton::clicked, &dlg, [zone] { zone->effacer(); });
    QObject::connect(plusTard, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(valider, &QPushButton::clicked, &dlg, [&] {
        if (zone->vide()) {
            Fenetre::warning(&dlg, "Signature", "Le client n'a pas encore signé.");
            return;
        }
        dlg.accept();
    });
    if (dlg.exec() != QDialog::Accepted) return false;

    const QString chemin = Commande::cheminSignature(c.getId());
    QDir().mkpath(QFileInfo(chemin).absolutePath());
    if (!zone->image().save(chemin, "PNG")) {
        Fenetre::warning(parent, "Signature", "La signature n'a pas pu être enregistrée :\n" + chemin);
        return false;
    }
    Commande::journaliser(c.getId(), "Signature", "Bon de livraison signé par " + c.getClient());
    return true;
}

//  8 bis) BON DE LIVRAISON (PDF A4)
void bonDeLivraisonPdf(QWidget *parent, const Commande &c)
{
    const QString chemin = QFileDialog::getSaveFileName(parent, Langue::tr("Enregistrer le bon de livraison"),
                                                        QString("bon_livraison_%1.pdf").arg(c.getId()),
                                                        "PDF (*.pdf)");
    if (chemin.isEmpty()) return;

    QPdfWriter pdf(chemin);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
    pdf.setResolution(300);
    pdf.setTitle(QString("Bon de livraison %1").arg(c.getNumLivraison()));
    {
        QPainter p(&pdf);
        dessinerBonLivraison(p, QSizeF(pdf.width(), pdf.height()), c);
    }

    if (Fenetre::question(parent, "Bon de livraison",
                              QString("Bon de livraison enregistré :\n%1\n\nL'ouvrir maintenant ?").arg(chemin))
        == QMessageBox::Yes)
        QDesktopServices::openUrl(QUrl::fromLocalFile(chemin));
}

void bonDeCommandePdf(QWidget *parent, const Commande &c)
{
    const QString chemin = QFileDialog::getSaveFileName(parent, Langue::tr("Enregistrer le bon de commande"),
                                                        QString("bon_de_commande_%1.pdf").arg(c.getId()), "PDF (*.pdf)");
    if (chemin.isEmpty()) return;
    if (genererBonDeCommandePdf(c, chemin).isEmpty()) {
        Fenetre::warning(parent, "Bon de commande", "Le PDF n'a pas pu être créé :\n" + chemin);
        return;
    }
    if (Fenetre::question(parent, "Bon de commande",
                              QString("Bon de commande enregistré :\n%1\n\nL'ouvrir maintenant ?").arg(chemin))
        == QMessageBox::Yes)
        QDesktopServices::openUrl(QUrl::fromLocalFile(chemin));
}

namespace {

//  FENÊTRE : branchement des nouveaux métiers dans la page Commandes

QString compositionCourte(const QMap<QString, int> &compo)
{
    QStringList morceaux;
    for (const QString &taille : Produit::TAILLES)
        if (compo.value(taille) > 0) morceaux << QString("%1 %2").arg(taille).arg(compo.value(taille));
    return morceaux.join(" · ");
}

QString couleurNiveau(const QString &niveau)
{
    if (niveau == "Or") return "#C2861E";
    if (niveau == "Argent") return "#8C918A";
    return "#E2712B";                                   // Bronze
}
} // namespace

// ---- 1) encaisser : En attente / À crédit -> Payé ----
void MainWindow::encaisserCommande(const QString &id)
{
    Commande c;
    if (!c.chercher(id)) {
        afficherCommandes();
        return;
    }
    const bool credit = c.getPaiement() == "À crédit";
    QString mode;                               // Espèces / Chèque · n° ... / Virement ... / Traite ...
    if (!choisirModePaiement(this, c, &mode)) return;

    QString erreur;
    if (!c.encaisser(&erreur)) {
        Fenetre::warning(this, "Paiement", erreur);
        return;
    }
    enregistrerModePaiement(id, mode);
    Commande::journaliser(id, "Paiement", "Mode de règlement : " + mode);
    envoyerRecuPaiement(id);                    // le client reçoit son reçu animé par e-mail
    afficherCommandes();
    const CreditClient cc = Commande::creditClient(c.getIdClient());
    Fenetre::information(this, "Paiement",
                             QString("Commande %1 : paiement « Payé ».%2").arg(id,
                                 credit ? QString("\nCrédit restant de %1 : %2 DT sur %3 DT.")
                                              .arg(c.getClient(), dtCmd(cc.du()), dtCmd(cc.plafond))
                                        : QString()));
}

// ---- 1 bis) e-mail « paiement reçu » : la carte passe dans le terminal et le reçu s'imprime (image animée) ----
void MainWindow::envoyerRecuPaiement(const QString &id)
{
    Commande c;
    if (!c.chercher(id) || c.getPaiement() != "Payé") return;
    const QString mail = Commande::emailClient(c.getIdClient());
    if (!DevisUi::emailValide(mail)) return;    // pas d'e-mail : le paiement est enregistré quand même
    const DonneesRecu d = donneesRecu(c);
    const QString client = c.getClient();
    RecuAnime::preparer(this, d, [this, d, id, mail, client](const QString &gif) {
        QStringList images = DevisUi::iconesMail();
        if (!gif.isEmpty()) images << "recu|" + gif;
        const QString corps =
            QString("%1<p>Bonjour <b>%2</b>,</p><p>Nous avons bien reçu votre paiement de <b>%3 DT TTC</b> pour la commande "
                    "<b>%4</b>%5.</p>")
                .arg(gif.isEmpty() ? QString() : RecuAnime::baliseHtml(d), d.client.toHtmlEscaped(), dtCmd(d.total), id,
                     d.mode.isEmpty() ? QString() : " (" + d.mode.toHtmlEscaped() + ")");
        MailLivraison::envoyerMessage(this, mail, QString("Dar el San3aa : paiement reçu, commande %1").arg(id),
                                      DevisUi::gabaritMail("ic_ok", "Paiement reçu", corps), QString(), QString(), images,
                                      [this, id, mail, client](bool ok, const QString &erreur) {
            if (ok) Commande::journaliser(id, "Paiement", QString("Reçu de paiement envoyé par e-mail (%1)").arg(mail));
            if (!m_centreNotifs) return;
            NotificationApp n;
            n.cle = "recu-" + id + "-" + QString::number(QDateTime::currentMSecsSinceEpoch());
            n.categorie = ok ? "commande" : "alerte";
            n.titre = ok ? QString("Reçu de paiement envoyé") : QString("Reçu de paiement non envoyé");
            n.message = ok ? QString("%1 a reçu le reçu de la commande %2 (%3)").arg(client, id, mail) : erreur;
            n.module = "commandes";
            n.cible = id;
            m_centreNotifs->ajouter(n);
        });
    });
}

void MainWindow::refuserPlafond(const Commande &c, const Commande *ancienne, const QString &regle)
{
    const CreditClient cc = Commande::creditClient(c.getIdClient());
    if (cc.plafond <= 0) {                      // crédit non autorisé : rien à annoncer au client
        Fenetre::warning(this, "Règle de gestion", regle);
        return;
    }
    const QString mail = Commande::emailClient(c.getIdClient()).trimmed();
    if (!DevisUi::emailValide(mail)) {
        Fenetre::warning(this, "Plafond de crédit", regle + "\n\nCe client n'a pas d'adresse e-mail.");
        return;
    }
    if (Fenetre::choisir(this, "Plafond de crédit", regle + "\n\nE-mail du client : " + mail,
                         {"Fermer", "Prévenir le client"}, Fenetre::Alerte, 1) != 1)
        return;

    const double montant = Commande::impactDu(c.getPaiement(), c.getStatut(), c.getTotal());
    const double dejaCompte = (ancienne && ancienne->getIdClient() == c.getIdClient())
        ? Commande::impactDu(ancienne->getPaiement(), ancienne->getStatut(), ancienne->getTotal()) : 0.0;
    const QString id = c.getIdClient(), client = c.getClient();
    MailLivraison::envoyerMessage(this, mail, "Dar el San3aa : votre plafond de crédit est dépassé",
                                  DevisUi::gabaritMail("ic_facture", "Plafond de crédit dépassé",
                                                       corpsMailPlafond(Client::contact(id, client), montant,
                                                                        qMax(0.0, cc.du() - dejaCompte), cc.plafond)),
                                  QString(), QString(), DevisUi::iconesMail(),
                                  [this, id, client, mail](bool ok, const QString &erreur) {
        if (!m_centreNotifs) return;
        NotificationApp n;
        n.cle = "plafond-" + id + "-" + QString::number(QDateTime::currentMSecsSinceEpoch());
        n.categorie = ok ? "commande" : "alerte";
        n.titre = ok ? QString("Client prévenu du plafond de crédit") : QString("E-mail du plafond non envoyé");
        n.message = ok ? QString("%1 (%2)").arg(client, mail) : erreur;
        n.module = "clients";
        n.cible = id;
        m_centreNotifs->ajouter(n);
    });
}

// ---- 8) signature du client, puis bon de livraison signé ----
void MainWindow::signerCommande(const QString &id)
{
    Commande c;
    if (!c.chercher(id)) return;
    if (!demanderSignatureClient(this, c)) return;
    envoyerFacture(id, true);                  // facture signée envoyée au client (module Produits)
    // fenêtre commune (design/fenetres.cpp) : 0 = Plus tard, 1 = Bon de livraison, 2 = Facture
    const int rep = Fenetre::choisir(this, "Signature enregistrée",
                                     QString("La signature de %1 est enregistrée.\nLa facture signée est envoyée au client "
                                             "par e-mail.\n\nImprimer maintenant ?").arg(c.getClient()),
                                     {"Plus tard", "Bon de livraison", "Facture"}, Fenetre::Succes, 2);
    if (rep == 2) imprimerFacture(id);
    else if (rep == 1) bonDeLivraisonPdf(this, c);
}

// ---- 1 + 5) formulaire : fidélité, remise et crédit du client choisi ----
void MainWindow::majInfosClientCmd()
{
    const QString idClient = ui->comboClientCmd->currentIndex() >= 0 ? ui->comboClientCmd->currentData().toString()
                                                                     : QString();
    m_creditClientCmd = idClient.isEmpty() ? CreditClient() : Commande::creditClient(idClient);
    if (idClient.isEmpty()) {
        m_remiseCmd = 0;
        m_infoRemiseCmd.clear();
        if (m_infoClientCmd) m_infoClientCmd->setToolTip(QString());
        return;
    }
    const FideliteClient f = Commande::fideliteClient(idClient, ui->dateCommandeCmd->date());
    // mêmes règles que Commande::modifier : la remise ne change pas si le client reste le même
    const bool figee = m_modificationCmd
                       && (!Commande::produitsModifiables(m_statutInitialCmd) || idClient == m_idClientInitialCmd);
    m_remiseCmd = figee ? m_remiseInitialeCmd : f.remise();

    const QString niveau = QString("<span style='color:%1;font-weight:bold;'>%2</span>")
                               .arg(couleurNiveau(f.niveau), f.niveau);
    if (figee && m_remiseCmd > 0)
        m_infoRemiseCmd = "fixée à la création";
    else if (m_remiseCmd > 0)
        m_infoRemiseCmd = QString("fidélité %1").arg(niveau);
    else
        m_infoRemiseCmd = QString("Fidélité %1 · %2").arg(niveau, f.prochainNiveau());
    if (m_infoClientCmd)
        m_infoClientCmd->setToolTip(QString("%1 commande(s) livrée(s) · %2 DT d'achats\n%3")
                                        .arg(f.nbCommandes).arg(dtCmd(f.totalAchats), f.prochainNiveau()));
}

// ---- 4) ligne du formulaire : composition habituelle du client ----
void MainWindow::majSuggestionLigneCmd(LigneProduitCmd &l)
{
    l.compositionSuggeree.clear();
    if (!l.suggestion) return;
    const int i = l.produit->currentIndex();
    const QString idClient = ui->comboClientCmd->currentIndex() >= 0 ? ui->comboClientCmd->currentData().toString()
                                                                     : QString();
    if (i >= 0 && i < m_produitsCmd.size() && !idClient.isEmpty()) {
        const Produit &p = m_produitsCmd[i];
        int nb = 0;
        const QMap<QString, int> reco = Commande::compositionHabituelle(idClient, p.id(), p.composition(), &nb);
        if (!reco.isEmpty() && reco != p.composition()) {
            int pieces = 0;
            for (int v : reco) pieces += v;
            l.compositionSuggeree = reco;
            l.suggestion->setText("✦ Habitude du client : " + compositionCourte(reco));
            l.suggestion->setToolTip(QString("Calculé sur %1 paquet(s) personnalisé(s) déjà commandé(s) par ce client\n"
                                             "(même produit ou même catégorie), ramené à %2 pièces.\n"
                                             "Cliquer pour appliquer cette composition.").arg(nb).arg(pieces));
        }
    }
    l.suggestion->setVisible(!l.compositionSuggeree.isEmpty() && compositionLigneCmd(l) != l.compositionSuggeree);
}

// ---- 1 + 5) détail : carte « Client » (fidélité + crédit) ----
QWidget *MainWindow::carteClientDetail(const Commande &C)
{
    auto *f = new QFrame;
    f->setProperty("class", "carteDetail");
    auto *lay = new QVBoxLayout(f);
    lay->setContentsMargins(18, 12, 18, 14);
    lay->setSpacing(6);
    auto *titre = new QLabel("Client");
    titre->setProperty("class", "sectionDetail");
    lay->addWidget(titre);

    const FideliteClient fid = Commande::fideliteClient(C.getIdClient());
    auto *niveau = new QLabel(QString("<span style='color:%1;font-size:15px;font-weight:bold;'>%2</span>"
                                      "&nbsp;&nbsp;<span style='color:#4B6461;'>%3 commande(s) livrée(s) · %4 DT</span>")
                                  .arg(couleurNiveau(fid.niveau), fid.niveau).arg(fid.nbCommandes).arg(dtCmd(fid.totalAchats)));
    niveau->setTextFormat(Qt::RichText);
    lay->addWidget(niveau);
    auto *prochain = new QLabel("Prochain palier : " + fid.prochainNiveau());
    prochain->setProperty("class", "compoDetail");
    prochain->setWordWrap(true);
    lay->addWidget(prochain);

    const CreditClient cc = Commande::creditClient(C.getIdClient());
    if (cc.plafond > 0) {
        auto *cle = new QLabel(QString("Crédit : %1 DT sur %2 DT").arg(dtCmd(cc.du()), dtCmd(cc.plafond)));
        cle->setProperty("class", "cleDetail");
        auto *barre = new QProgressBar;
        barre->setRange(0, 1000);
        const double taux = cc.du() / cc.plafond;
        barre->setValue(int(qBound(0.0, taux, 1.0) * 1000));
        barre->setTextVisible(false);
        barre->setFixedHeight(8);
        barre->setStyleSheet(QString("QProgressBar{background:#F3EDE3;border:none;border-radius:4px;}"
                                     "QProgressBar::chunk{background:%1;border-radius:4px;}")
                                 .arg(taux >= 0.9 ? "#B4432F" : taux >= 0.7 ? "#E2712B" : "#13878A"));
        lay->addSpacing(4);
        lay->addWidget(cle);
        lay->addWidget(barre);
    } else {
        auto *sans = new QLabel("Pas de crédit autorisé (plafond = 0)");
        sans->setProperty("class", "compoDetail");
        lay->addWidget(sans);
    }
    return f;
}

// ---- 7) détail : historique (timeline) de la commande + signature ----
QWidget *MainWindow::timelineDetail(const Commande &C)
{
    auto *f = new QFrame;
    f->setProperty("class", "carteDetail");
    auto *lay = new QVBoxLayout(f);
    lay->setContentsMargins(18, 12, 18, 14);
    lay->setSpacing(8);
    auto *titre = new QLabel("Historique de la commande");
    titre->setProperty("class", "sectionDetail");
    lay->addWidget(titre);

    QVector<EvenementCommande> evts = Commande::historique(C.getId());
    if (evts.isEmpty()) {                     // commande créée avant l'historique : on reconstitue l'essentiel
        evts.append({QDateTime(C.getDate(), QTime(0, 0)), "Création", "Commande enregistrée"});
        if (C.getStatut() != "Préparation")
            evts.append({QDateTime(), "Statut", "Statut actuel : " + C.getStatut()});
    }
    static const QHash<QString, QString> couleurs = {
        {"Création", "#087D82"}, {"Statut", "#2B7FB0"}, {"Paiement", "#1E8E5A"},
        {"Livraison", "#A87A00"}, {"Produits", "#D9640F"}, {"Signature", "#6A4FA3"},
        {"Devis", "#FF751F"}, {"Stock", "#C0392B"}, {"Atelier", "#2E8B57"}, {"Facture", "#006B70"}};   // devis (module Produits)

    auto *defilement = new QScrollArea;
    defilement->setWidgetResizable(true);
    defilement->setFrameShape(QFrame::NoFrame);
    auto *liste = new QWidget;
    liste->setObjectName("listeDetail");
    auto *layListe = new QVBoxLayout(liste);
    layListe->setContentsMargins(0, 0, 4, 0);
    layListe->setSpacing(0);
    for (int i = 0; i < evts.size(); ++i) {
        const EvenementCommande &e = evts[i];
        const QString couleur = couleurs.value(e.action, "#1DA19F");
        QString quand;
        if (e.date.isValid())
            quand = e.date.time() == QTime(0, 0) ? e.date.toString("dd/MM/yyyy") : e.date.toString("dd/MM/yyyy HH:mm");
        // pastille + trait vertical (sauf pour le dernier événement)
        auto *ligne = new QWidget;
        auto *h = new QHBoxLayout(ligne);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(10);
        auto *colonne = new QVBoxLayout;
        colonne->setSpacing(0);
        auto *point = new QLabel;
        point->setFixedSize(12, 12);
        point->setStyleSheet(QString("background:%1;border-radius:6px;").arg(couleur));
        colonne->addWidget(point, 0, Qt::AlignHCenter);
        auto *trait = new QFrame;
        trait->setFixedWidth(2);
        trait->setStyleSheet(i + 1 < evts.size() ? "background:#F3EDE3;" : "background:transparent;");
        colonne->addWidget(trait, 1, Qt::AlignHCenter);
        h->addLayout(colonne);
        auto *texte = new QLabel(QString("<b style='color:%1;'>%2</b>&nbsp;&nbsp;"
                                         "<span style='color:#5AA29B;font-size:11px;'>%3</span><br>"
                                         "<span style='color:#16363A;'>%4</span>")
                                     .arg(couleur, e.action.toHtmlEscaped(), quand, e.detail.toHtmlEscaped()));
        texte->setTextFormat(Qt::RichText);
        texte->setWordWrap(true);
        texte->setContentsMargins(0, 0, 0, 10);
        texte->setAlignment(Qt::AlignLeft | Qt::AlignTop);   // à côté de sa pastille, même quand la liste est courte
        h->addWidget(texte, 1);
        layListe->addWidget(ligne);
    }
    layListe->addStretch();
    defilement->setWidget(liste);
    lay->addWidget(defilement, 1);

    // cachet du bon de commande + signature à la réception (si le client les a donnés)
    const QList<QPair<QString, QString>> signatures = {
        {"Bon de commande : cachet et signature", Commande::cheminSignatureBon(C.getId())},
        {"Signature à la réception", Commande::cheminSignature(C.getId())}};
    for (const auto &s : signatures) {
        const QPixmap image(s.second);
        if (image.isNull()) continue;
        auto *cle = new QLabel(s.first);
        cle->setProperty("class", "cleDetail");
        auto *vue = new QLabel;
        vue->setPixmap(image.scaled(240, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        vue->setStyleSheet("background:white;border:1px solid #EAE2D5;border-radius:6px;padding:4px;");
        lay->addWidget(cle);
        lay->addWidget(vue, 0, Qt::AlignLeft);
    }
    return f;
}

bool choisirModePaiement(QWidget *parent, const Commande &c, QString *mode)
{
    const double ttc = resteDuCmd(c);
    QDialog dlg(parent);
    dlg.setWindowTitle(c.getPaiement() == "À crédit" ? "Régler le crédit" : "Encaisser le paiement");
    dlg.setMinimumWidth(480);
    dlg.setStyleSheet("QDialog{background:#FAF6EF;}QLabel{color:#16363A;font-size:13px;}"
                      "QComboBox,QLineEdit{min-height:38px;padding:0 12px;background:#FFFDF8;border:1px solid #DCD2C1;"
                      "border-radius:10px;color:#16363A;font-size:13px;}"
                      "QComboBox:focus,QLineEdit:focus{border-color:#13878A;}"
                      "QLineEdit:disabled{background:#F3EDE3;color:#4B6461;}"
                      "QComboBox::drop-down{border:none;width:30px;}"
                      "QComboBox::down-arrow{image:url(:/icons/chevron_bas.png);width:12px;height:12px;}");
    auto *form = new QFormLayout(&dlg);
    form->setContentsMargins(24, 20, 24, 20);
    form->setSpacing(12);
    auto *titre = new QLabel(QString("<b>%1</b> paie <b>%2 DT TTC</b> pour la commande %3.")
                                 .arg(c.getClient().toHtmlEscaped(), dtCmd(ttc), c.getId()));
    titre->setWordWrap(true);
    form->addRow(titre);
    auto *combo = new QComboBox;
    combo->addItems(modesPaiement());
    form->addRow("Mode de règlement :", combo);
    auto *reference = new QLineEdit;
    form->addRow("Référence :", reference);
    auto *identite = new QLineEdit;
    identite->setPlaceholderText("n° de CIN ou matricule fiscal du payeur");
    auto *labelIdentite = new QLabel("Identité du payeur :");
    form->addRow(labelIdentite, identite);
    auto *aide = new QLabel;
    aide->setWordWrap(true);
    aide->setStyleSheet("color:#A85A00;");
    form->addRow(aide);
    auto maj = [=] {
        const QString m = combo->currentText();
        reference->setEnabled(m != "Espèces");
        reference->setPlaceholderText(m == "Chèque" ? "n° du chèque · banque"
                                      : m.startsWith("Virement") ? "référence du virement · banque"
                                      : m.startsWith("Traite") ? "n° de la traite · échéance (jj/mm/aaaa)"
                                      : m.startsWith("Carte") ? "n° de transaction" : "");
        const bool especesFortes = m == "Espèces" && ttc > SEUIL_ESPECES_CMD;
        labelIdentite->setVisible(especesFortes);
        identite->setVisible(especesFortes);
        aide->setText(especesFortes
                          ? QString("Plus de %1 DT en espèces : l'identité du payeur est obligatoire. "
                                    "Un chèque ou un virement est préférable.").arg(dtCmd(SEUIL_ESPECES_CMD))
                      : m.startsWith("Traite") ? QString("La commande passe à « Payé » quand la traite est remise ; "
                                                         "vérifiez son paiement à l'échéance.")
                                               : QString());
        aide->setVisible(!aide->text().isEmpty());
    };
    QObject::connect(combo, &QComboBox::currentTextChanged, &dlg, maj);
    const QString annonce = paiementAnnonce(c.getId());                 // déjà choisi par le client : on préremplit
    if (!annonce.isEmpty()) {
        combo->setCurrentText(annonce.section(" · ", 0, 0));
        reference->setText(annonce.section(" · ", 1));
    }
    maj();
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    boutons->button(QDialogButtonBox::Ok)->setText("Encaisser");
    boutons->button(QDialogButtonBox::Cancel)->setText("Annuler");
    form->addRow(boutons);
    QObject::connect(boutons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(boutons, &QDialogButtonBox::accepted, &dlg, [&] {
        const QString m = combo->currentText();
        if (m != "Espèces" && reference->text().trimmed().isEmpty()) {
            Fenetre::warning(&dlg, "Paiement", "Indiquez la référence du paiement (" + reference->placeholderText() + ").");
            return;
        }
        const QString refus = controleEspeces(m, ttc, identite->text());
        if (!refus.isEmpty()) {
            Fenetre::warning(&dlg, "Paiement en espèces", refus);
            return;
        }
        dlg.accept();
    });
    if (dlg.exec() != QDialog::Accepted) return false;
    if (mode) *mode = texteModePaiement(combo->currentText(), reference->text(),
                                        identite->isVisible() ? identite->text() : QString());
    return true;
}

// ---- fenêtre : QR code + lien de la page du livreur ----
void afficherLienLivreur(QWidget *parent, const Commande &c)
{
    const int idLivreur = livreurDeCommande(c.getId());
    if (idLivreur <= 0) {
        Fenetre::warning(parent, "Livreur", "Aucun livreur n'est affecté à cette commande.");
        return;
    }
    const QString lien = ServeurSuivi::instance().lienLivreur(idLivreur);
    if (lien.isEmpty()) {
        Fenetre::warning(parent, "Livreur", "Le serveur de suivi ne tourne pas (pas de réseau) : "
                                                "le livreur ne peut pas ouvrir sa page.");
        return;
    }
    QDialog dlg(parent);
    dlg.setWindowTitle("Page du livreur");
    auto *lay = new QVBoxLayout(&dlg);
    auto *texte = new QLabel(QString("<b>%1</b> scanne ce QR code avec son téléphone (une seule fois, "
                                     "puis il garde la page en favori).<br>Il y voit ses livraisons en cours, "
                                     "fait signer le client et note le paiement encaissé.")
                                 .arg(nomEmploye(idLivreur).toHtmlEscaped()));
    texte->setWordWrap(true);
    lay->addWidget(texte);
    QPixmap qr(300, 300);
    qr.fill(Qt::white);
    {
        QPainter p(&qr);
        QrCode::dessiner(p, QRectF(0, 0, 300, 300), lien.toUtf8());
    }
    auto *image = new QLabel;
    image->setPixmap(qr);
    image->setAlignment(Qt::AlignCenter);
    lay->addWidget(image);
    auto *champ = new QLineEdit(lien);
    champ->setReadOnly(true);
    lay->addWidget(champ);
    auto *copier = new QPushButton("Copier le lien");
    QObject::connect(copier, &QPushButton::clicked, &dlg, [lien] { QGuiApplication::clipboard()->setText(lien); });
    lay->addWidget(copier);
    dlg.exec();
}

static QString texteGps(double lat, double lon)
{
    return QString("%1,%2").arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6);
}

//  Partie graphique

// Fenêtre « Adresse de livraison » : chercher l'adresse ou cliquer sur la carte (comme le formulaire
// Fournisseur). true si l'utilisateur valide une position ; *adresse reçoit l'adresse écrite.
bool MainWindow::choisirAdresseSurCarte(QString *adresse, double *lat, double *lon, QWidget *parent)
{
    QDialog dlg(parent ? parent : this);
    dlg.setWindowTitle("Adresse de livraison");
    dlg.resize(760, 600);
    Dialogue::paletteClaire(&dlg);
    dlg.setStyleSheet("QDialog{background:#FAF6EF;}QLabel{color:#16363A;}"
                      "QLineEdit{background:white;border:1px solid #DCD2C1;border-radius:8px;padding:0 10px;color:#16363A;}"
                      "QPushButton{background:#13878A;color:white;border:none;border-radius:8px;padding:0 16px;font-weight:bold;}"
                      "QPushButton#secondaire{background:#FAF6EF;color:#13878A;border:1px solid #DCD2C1;}");
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(18, 16, 18, 16);
    v->setSpacing(10);
    auto *aide = new QLabel("Écrivez l'adresse du client (recherche en Tunisie) ou cliquez directement sur la carte "
                            "pour poser l'épingle au bon endroit.");
    aide->setWordWrap(true);
    v->addWidget(aide);
    auto *h = new QHBoxLayout;
    auto *champ = new QLineEdit(adresse ? *adresse : QString());
    champ->setPlaceholderText("Adresse, lien Google Maps ou position (ex. 36.8065, 10.1815)");
    champ->setFixedHeight(38);
    auto *chercher = new QPushButton("Chercher sur la carte");
    chercher->setFixedHeight(38);
    chercher->setCursor(Qt::PointingHandCursor);
    h->addWidget(champ, 1);
    h->addWidget(chercher);
    v->addLayout(h);
    auto *carte = new CarteGps(&dlg);
    carte->setChoixPossible(true);
    carte->setMinimumHeight(380);
    v->addWidget(carte, 1);
    auto *coords = new QLabel("Aucune position choisie");
    v->addWidget(coords);
    auto *boutons = new QDialogButtonBox;
    QPushButton *ok = boutons->addButton("Valider l'adresse", QDialogButtonBox::AcceptRole);
    QPushButton *annuler = boutons->addButton("Annuler", QDialogButtonBox::RejectRole);
    annuler->setObjectName("secondaire");
    for (QPushButton *b : {ok, annuler}) {
        b->setFixedHeight(38);
        b->setCursor(Qt::PointingHandCursor);
    }
    ok->setEnabled(false);
    v->addWidget(boutons);

    carte->brancherSuggestions(champ);           // adresses proposées pendant la frappe
    connect(chercher, &QPushButton::clicked, &dlg, [carte, champ] { carte->chercherAdresse(champ->text()); });
    connect(champ, &QLineEdit::returnPressed, &dlg, [carte, champ] { carte->chercherAdresse(champ->text()); });
    connect(carte, &CarteGps::positionChoisie, &dlg, [coords, ok](double la, double lo) {
        coords->setText(QString("Position GPS : %1, %2").arg(la, 0, 'f', 6).arg(lo, 0, 'f', 6));
        ok->setEnabled(true);
    });
    connect(carte, &CarteGps::adresseTrouvee, &dlg, [champ](const QString &texte) {
        double la, lo;   // un lien ou des chiffres collés sont remplacés par l'adresse écrite
        const QString t = champ->text().trimmed();
        if (t.isEmpty() || t.startsWith("http", Qt::CaseInsensitive) || CarteGps::lirePosition(t, la, lo)) champ->setText(texte);
    });
    connect(carte, &CarteGps::rechercheEchouee, &dlg, [coords](const QString &msg) { coords->setText(msg); });
    connect(boutons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    // position déjà connue : l'épingle est posée ; sinon on cherche l'adresse écrite
    if (lat && lon && (*lat != 0 || *lon != 0)) {
        carte->setPosition(*lat, *lon, true);
        coords->setText(QString("Position GPS : %1, %2").arg(*lat, 0, 'f', 6).arg(*lon, 0, 'f', 6));
        ok->setEnabled(true);
    } else if (adresse && !adresse->trimmed().isEmpty()) {
        carte->chercherAdresse(*adresse);
    } else {
        carte->centrerSur(36.8065, 10.1815, 11);   // Tunis
    }

    if (dlg.exec() != QDialog::Accepted || !carte->aPosition()) return false;
    if (adresse) *adresse = champ->text().trimmed();
    if (lat) *lat = carte->latitude();
    if (lon) *lon = carte->longitude();
    return true;
}

// Étape « Adresse » de l'onglet Livraisons : placer (ou corriger) l'adresse de la commande sur la carte
void MainWindow::placerLivraisonSurCarte(const QString &idCommande)
{
    Commande c;
    if (!c.chercher(idCommande)) return;
    QString adresse = c.getAdresse();
    double lat = 0, lon = 0;
    CarteGps::lirePosition(gpsLivraison(idCommande), lat, lon);
    if (!choisirAdresseSurCarte(&adresse, &lat, &lon)) return;
    if (!enregistrerGpsLivraison(idCommande, texteGps(lat, lon))) {
        Dialogue::message(this, "Adresse de livraison", "La position n'a pas pu être enregistrée.", "erreur");
        return;
    }
    if (!adresse.isEmpty() && adresse != c.getAdresse() && !Commande::estVerrouillee(c.getStatut())) {
        QSqlQuery q;
        q.prepare("UPDATE COMMANDE SET ADRESSE = :a WHERE ID = :id");
        q.bindValue(":a", adresse.left(250));
        q.bindValue(":id", idCommande);
        q.exec();
    }
    Commande::journaliser(idCommande, "Livraison", "Adresse placée sur la carte : " + adresse);
    afficherCommandes();
}

// Étape « Livreur » : choisir le livreur (employés dont le poste est « Livreur »)
void MainWindow::affecterLivreur(const QString &idCommande)
{
    Commande c;
    if (!c.chercher(idCommande)) return;
    if (Commande::estVerrouillee(c.getStatut())) {
        Dialogue::message(this, "Livreur", QString("La commande %1 est « %2 » : le livreur ne change plus.")
                                               .arg(idCommande, c.getStatut()));
        return;
    }
    const QVector<LivreurCommande> livreurs = Commande::listerLivreurs();
    if (livreurs.isEmpty()) {
        Dialogue::message(this, "Livreur", "Aucun livreur : ajoutez un employé avec le poste « Livreur » (page Employés).", "alerte");
        return;
    }
    QStringList noms;
    int actuel = 0;
    for (int i = 0; i < livreurs.size(); ++i) {
        noms << (livreurs[i].zone.isEmpty() ? livreurs[i].nom : QString("%1  (%2)").arg(livreurs[i].nom, livreurs[i].zone));
        if (livreurs[i].id == c.getIdLivreur()) actuel = i;
    }
    bool ok = false;
    const QString choix = QInputDialog::getItem(this, "Livreur", "Livreur de la commande " + idCommande + " :",
                                                noms, actuel, false, &ok);
    if (!ok) return;
    const int i = noms.indexOf(choix);
    if (i < 0) return;
    QString erreur;
    if (!changerLivreur(idCommande, livreurs[i].id, livreurs[i].nom, &erreur)) {
        Dialogue::message(this, "Livreur", "Le livreur n'a pas pu être changé :\n" + erreur, "erreur");
        return;
    }
    if (c.getStatut() == "En cours") prevenirLivreur(idCommande);   // déjà en route : le nouveau livreur est prévenu
    afficherCommandes();
}

// L'adresse de livraison du formulaire se choisit aussi sur la carte
void MainWindow::initialiserAdresseCarte()
{
    QAction *surCarte = ui->lineAdresseCmd->addAction(DevisUi::iconeQt("lien", "#13878A"), QLineEdit::TrailingPosition);
    surCarte->setToolTip("Choisir l'adresse sur la carte");
    connect(surCarte, &QAction::triggered, this, [this] {
        QString adresse = ui->lineAdresseCmd->text().trimmed();
        double lat = 0, lon = 0;
        CarteGps::lirePosition(m_gpsCmd, lat, lon);
        if (!choisirAdresseSurCarte(&adresse, &lat, &lon)) return;
        ui->lineAdresseCmd->setText(adresse);   // le livreur est reproposé selon la ville
        m_gpsCmd = texteGps(lat, lon);
        ui->lineAdresseCmd->setToolTip(QString("Position GPS : %1").arg(m_gpsCmd));
    });
    // adresse retapée à la main : la position de la carte ne correspond plus
    connect(ui->lineAdresseCmd, &QLineEdit::textEdited, this, [this] {
        m_gpsCmd.clear();
        ui->lineAdresseCmd->setToolTip(QString());
    });
}

void MainWindow::prevenirLivreur(const QString &idCommande)
{
    Commande c;
    if (!c.chercher(idCommande) || c.getStatut() != "En cours") return;
    const int idLivreur = livreurDeCommande(idCommande);
    if (idLivreur <= 0) return;
    QSqlQuery q;
    q.prepare("SELECT EMAIL, PRENOM FROM EMPLOYE WHERE ID_EMPLOYE = :id");
    q.bindValue(":id", idLivreur);
    if (!q.exec() || !q.next()) return;
    const QString email = q.value(0).toString().trimmed(), prenom = q.value(1).toString();
    if (email.isEmpty()) {
        Commande::journaliser(idCommande, "Livraison", c.getLivreur() + " n'a pas d'e-mail : donnez-lui le QR de sa page");
        return;
    }

    const RecuAnime::Trajet trajet = trajetLivreur(c);
    const QString nomLivreur = c.getLivreur();
    RecuAnime::preparerTrajet(this, trajet, [this, c, idCommande, idLivreur, prenom, email, nomLivreur](const QString &gif) {
        quandLienPret(this, [this, c, idCommande, idLivreur, prenom, email, nomLivreur, gif] {
            QStringList images = DevisUi::iconesMail();
            if (!gif.isEmpty()) images << "trajet|" + gif;
            MailLivraison::envoyerMessage(this, email, QString("Livraison %1 · %2 · %3").arg(idCommande, c.getClient(), c.getAdresse()),
                                          corpsMailLivreur(c, prenom, idLivreur, !gif.isEmpty()), QString(), QString(), images,
                                          [idCommande, nomLivreur, email](bool ok, const QString &erreur) {
                Commande::journaliser(idCommande, "Livraison",
                                      ok ? QString("Livraison envoyée par e-mail à %1 (%2)").arg(nomLivreur, email)
                                         : QString("E-mail au livreur non envoyé : %1").arg(erreur.left(150)));
            });
        });
    });
}

namespace {

//  FACTURES D'AVOIR (module Commande)
//    Une facture émise ne se supprime pas et ne se modifie pas (numérotation chronologique).
//    Retour de marchandise, marchandise défectueuse, erreur, geste commercial après facture :
//    on établit un AVOIR qui annule tout ou partie de la facture.
//      - numéro chronologique propre : AV-AAAA-NNNN (table AVOIR, unique)
//      - paquets rendus par produit (table AVOIR_LIGNE) : jamais plus que ce qui a été livré
//      - paquets rendus remis en stock (PRODUIT.QUANTITE) sauf marchandise défectueuse
//      - remboursement : espèces / chèque / virement / à déduire de la prochaine commande ;
//        commande à crédit -> le crédit du client diminue du montant TTC
//      - PDF (dossier avoirs/ à côté de l'exécutable) + envoi par e-mail au client

QString dtAv(double x) { return QLocale(QLocale::French).toString(x, 'f', 3); }

bool preparerBaseAvoirs()
{
    static bool pret = false;
    if (pret) return true;
    if (!existeCmd("SELECT COUNT(*) FROM USER_TABLES WHERE TABLE_NAME = 'AVOIR'")
        && !executerCmd("CREATE TABLE AVOIR ("
                     " NUM_AVOIR VARCHAR2(20) CONSTRAINT PK_AVOIR PRIMARY KEY,"
                     " ID_COMMANDE VARCHAR2(30) NOT NULL CONSTRAINT FK_AVOIR_COMMANDE REFERENCES COMMANDE (ID),"
                     " NUM_FACTURE VARCHAR2(20) NOT NULL,"
                     " DATE_AVOIR DATE DEFAULT TRUNC(SYSDATE) NOT NULL,"
                     " MONTANT_HT NUMBER(12,3) NOT NULL CONSTRAINT CK_AVOIR_MONTANT CHECK (MONTANT_HT > 0),"
                     " MONTANT_TVA NUMBER(12,3) NOT NULL,"
                     " MONTANT_TTC NUMBER(12,3) NOT NULL,"
                     " MOTIF VARCHAR2(400) NOT NULL)"))
        return false;
    if (!existeCmd("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'AVOIR' AND COLUMN_NAME = 'REMBOURSEMENT'"))
        executerCmd("ALTER TABLE AVOIR ADD (REMBOURSEMENT VARCHAR2(200))");
    if (!existeCmd("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'AVOIR' AND COLUMN_NAME = 'REMIS_EN_STOCK'"))
        executerCmd("ALTER TABLE AVOIR ADD (REMIS_EN_STOCK NUMBER(1) DEFAULT 0 NOT NULL)");
    if (!existeCmd("SELECT COUNT(*) FROM USER_TABLES WHERE TABLE_NAME = 'AVOIR_LIGNE'")
        && !executerCmd("CREATE TABLE AVOIR_LIGNE ("
                     " NUM_AVOIR VARCHAR2(20) NOT NULL CONSTRAINT FK_AVOIR_LIGNE_AVOIR REFERENCES AVOIR (NUM_AVOIR) ON DELETE CASCADE,"
                     " ID_PRODUIT NUMBER NOT NULL,"
                     " PAQUETS NUMBER(6) NOT NULL CONSTRAINT CK_AVOIR_LIGNE_PAQUETS CHECK (PAQUETS > 0),"
                     " CONSTRAINT PK_AVOIR_LIGNE PRIMARY KEY (NUM_AVOIR, ID_PRODUIT))"))
        return false;
    pret = true;
    return true;
}

// un produit de la commande (les lignes du même produit sont regroupées)
struct ProduitRendu
{
    int idProduit = 0;
    QString nom;
    int livres = 0, dejaRendus = 0;
    double prixNet = 0.0;              // prix d'un paquet, remise de la commande déduite (HT)
    QSpinBox *saisie = nullptr;
    int rendus() const { return saisie ? saisie->value() : 0; }
};
} // namespace

void MainWindow::etablirAvoir(const QString &idCommande)
{
    Commande c;
    if (!c.chercher(idCommande)) return;
    QDate dateFacture;
    const QString numFacture = numeroFacture(idCommande, false, &dateFacture);
    if (numFacture.isEmpty()) {
        Fenetre::message(this, "Facture d'avoir", "Cette commande n'a pas encore de facture : un avoir n'est possible "
                                                  "qu'après la facture (commande livrée).\n"
                                                  "Avant la livraison, annulez simplement la commande.", Fenetre::Alerte);
        return;
    }
    if (!preparerBaseAvoirs()) {
        Fenetre::message(this, "Facture d'avoir", "Impossible de créer les tables AVOIR dans la base.", Fenetre::Erreur);
        return;
    }
    const double totalHt = c.getTotal(), deja = dejaAvoirHt(idCommande), reste = totalHt - deja;
    if (reste < 0.001) {
        Fenetre::message(this, "Facture d'avoir", QString("La facture %1 est déjà entièrement annulée par des avoirs.").arg(numFacture),
                         Fenetre::Info);
        return;
    }

    // produits de la commande, lignes du même produit regroupées
    QList<ProduitRendu> produits;
    const QMap<int, int> rendusAvant = dejaRendus(idCommande);
    const double coefRemise = (100.0 - c.getRemise()) / 100.0;
    for (const LigneCommande &l : c.getLignes()) {
        auto it = std::find_if(produits.begin(), produits.end(), [&](const ProduitRendu &p) { return p.idProduit == l.idProduit; });
        if (it == produits.end()) {
            ProduitRendu p;
            p.idProduit = l.idProduit;
            p.nom = l.nom;
            p.prixNet = l.prix * coefRemise;
            p.dejaRendus = rendusAvant.value(l.idProduit);
            produits << p;
            it = produits.end() - 1;
        }
        it->livres += l.quantite;
    }

    // ---- fenêtre de saisie : en-tête sarcelle, cartes, résumé HT / TVA / TTC ----
    QDialog d(this);
    d.setWindowTitle("Facture d'avoir · " + numFacture);
    d.setStyleSheet(
        "QDialog{background:#FAF6EF;}"
        "QLabel{color:#16363A;font-size:13px;background:transparent;}"
        "QFrame#enteteAvoir{background:#13878A;}"
        "QFrame#enteteAvoir QLabel{color:#FFFDF8;}"
        "QFrame#carteAvoir{background:#FFFFFF;border:1px solid #EAE2D5;border-radius:12px;}"
        "QLabel#titreCarte{color:#13878A;font-size:14px;font-weight:bold;}"
        "QLabel#cle{color:#4B6461;font-size:12px;font-weight:bold;}"
        // champs en pastilles, comme les filtres de l'application (« Tous les statuts »)
        "QComboBox,QDoubleSpinBox,QSpinBox,QLineEdit{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:18px;"
        "min-height:34px;max-height:34px;padding:0 16px;color:#13878A;font-family:'DS Manrope';font-size:12px;font-weight:bold;}"
        "QLineEdit{color:#16363A;font-weight:normal;}"
        "QComboBox:hover,QDoubleSpinBox:hover,QSpinBox:hover,QLineEdit:hover,"
        "QComboBox:focus,QDoubleSpinBox:focus,QSpinBox:focus,QLineEdit:focus{border-color:#13878A;}"
        "QComboBox{padding-right:40px;}"
        "QComboBox::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:24px;height:24px;"
        "margin-right:6px;border:none;border-radius:12px;background:#F3EDE3;}"
        "QComboBox::down-arrow{image:url(:/icons/chevron_bas.png);width:10px;height:10px;}"
        "QComboBox QAbstractItemView{background:white;color:#16363A;border:1px solid #EAE2D5;border-radius:12px;"
        "padding:6px;outline:0;selection-background-color:#F3EDE3;selection-color:#13878A;font-size:12px;}"
        "QComboBox QAbstractItemView::item{min-height:30px;padding:0 10px;border-radius:8px;}"
        "QSpinBox,QDoubleSpinBox{padding-right:62px;}"
        "QSpinBox::up-button,QDoubleSpinBox::up-button{subcontrol-origin:border;subcontrol-position:center right;"
        "width:24px;height:24px;margin-right:34px;border:none;border-radius:12px;background:#F3EDE3;}"
        "QSpinBox::down-button,QDoubleSpinBox::down-button{subcontrol-origin:border;subcontrol-position:center right;"
        "width:24px;height:24px;margin-right:6px;border:none;border-radius:12px;background:#F3EDE3;}"
        "QSpinBox::up-button:hover,QDoubleSpinBox::up-button:hover,QSpinBox::down-button:hover,"
        "QDoubleSpinBox::down-button:hover{background:#C4ECE2;}"
        "QSpinBox::up-arrow,QDoubleSpinBox::up-arrow{image:url(:/icons/chevron_haut.png);width:10px;height:10px;}"
        "QSpinBox::down-arrow,QDoubleSpinBox::down-arrow{image:url(:/icons/chevron_bas.png);width:10px;height:10px;}"
        "QSpinBox:disabled{color:#8AA6A2;background:#F3EDE3;}"
        "QFrame#resumeAvoir{background:#E4EFEA;border:none;border-radius:10px;}"
        "QCheckBox{color:#16363A;font-size:13px;}"
        "QPushButton#annulerAvoir{background:#FFFFFF;color:#13878A;border:1px solid #DCD2C1;border-radius:10px;"
        "font-size:13px;font-weight:bold;padding:0 22px;min-height:40px;}"
        "QPushButton#annulerAvoir:hover{background:#F3EDE3;}"
        "QPushButton#validerAvoir{background:#13878A;color:#FFFDF8;border:none;border-radius:10px;"
        "font-size:13px;font-weight:bold;padding:0 26px;min-height:40px;}"
        "QPushButton#validerAvoir:hover{background:#0F6F74;}");
    auto *racine = new QVBoxLayout(&d);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(0);
    racine->setSizeConstraint(QLayout::SetFixedSize);   // la fenêtre suit son contenu (pas de vide)

    auto *entete = new QFrame;
    entete->setObjectName("enteteAvoir");
    auto *le = new QVBoxLayout(entete);
    le->setContentsMargins(24, 16, 24, 16);
    le->setSpacing(4);
    auto *titre = new QLabel(QString("<span style='font-size:19px;font-weight:bold;'>Avoir sur la facture %1</span>").arg(numFacture));
    auto *sousTitre = new QLabel(QString("%1 · commande %2 · facture %3 DT HT (%4 DT TTC)%5")
                                     .arg(c.getClient().toHtmlEscaped(), idCommande, dtAv(totalHt), dtAv(ttcDepuisHt(totalHt)),
                                          deja > 0 ? QString(" · déjà %1 DT HT en avoirs").arg(dtAv(deja)) : QString()));
    sousTitre->setStyleSheet("font-size:12px;");
    le->addWidget(titre);
    le->addWidget(sousTitre);
    racine->addWidget(entete);

    auto *corps = new QVBoxLayout;
    corps->setContentsMargins(20, 16, 20, 16);
    corps->setSpacing(12);
    racine->addLayout(corps);
    auto carte = [corps](const QString &texte, QVBoxLayout **interieur) {
        auto *f = new QFrame;
        f->setObjectName("carteAvoir");
        auto *v = new QVBoxLayout(f);
        v->setContentsMargins(16, 12, 16, 14);
        v->setSpacing(10);
        auto *t = new QLabel(texte);
        t->setObjectName("titreCarte");
        v->addWidget(t);
        corps->addWidget(f);
        *interieur = v;
        return f;
    };
    auto cle = [](const QString &t) {
        auto *l = new QLabel(t);
        l->setObjectName("cle");
        l->setFixedWidth(120);
        return l;
    };

    // 1) motif
    QVBoxLayout *vMotif = nullptr;
    carte("Pourquoi cet avoir ?", &vMotif);
    auto *motif = new QComboBox;
    motif->addItems({"Retour de marchandise", "Marchandise défectueuse", "Annulation de la vente",
                     "Erreur de facturation", "Remise accordée après facture", "Autre"});
    motif->setCursor(Qt::PointingHandCursor);
    auto *hMotif = new QHBoxLayout;
    hMotif->addWidget(cle("Motif"));
    hMotif->addWidget(motif, 1);
    vMotif->addLayout(hMotif);
    auto *detail = new QLineEdit;
    detail->setPlaceholderText("Précisions (état de la marchandise, raison...)");
    auto *hDetail = new QHBoxLayout;
    hDetail->addWidget(cle("Précisions"));
    hDetail->addWidget(detail, 1);
    vMotif->addLayout(hDetail);

    // 2) paquets rendus (retour / défectueuse / annulation)
    QVBoxLayout *vRendus = nullptr;
    QFrame *cadre = carte("Paquets rendus par le client", &vRendus);
    auto *g = new QGridLayout;
    g->setHorizontalSpacing(14);
    g->setVerticalSpacing(8);
    for (int i = 0; i < produits.size(); ++i) {
        ProduitRendu &p = produits[i];
        const int maxi = qMax(0, p.livres - p.dejaRendus);
        g->addWidget(new QLabel(QString("<b>%1</b><br><span style='color:#4B6461;font-size:12px;'>%2 DT HT / paquet · livrés %3%4</span>")
                                    .arg(p.nom.toHtmlEscaped(), dtAv(p.prixNet)).arg(p.livres)
                                    .arg(p.dejaRendus ? QString(" · déjà rendus %1").arg(p.dejaRendus) : QString())),
                     i, 0);
        p.saisie = new QSpinBox;
        p.saisie->setRange(0, maxi);
        p.saisie->setSuffix(QString(" / %1").arg(maxi));
        p.saisie->setFixedWidth(130);
        p.saisie->setEnabled(maxi > 0);
        g->addWidget(p.saisie, i, 1, Qt::AlignRight);
    }
    g->setColumnStretch(0, 1);
    vRendus->addLayout(g);
    auto *enStock = new QCheckBox("Remettre les paquets rendus en stock");
    enStock->setChecked(true);
    vRendus->addWidget(enStock);

    // 3) montant + remboursement
    QVBoxLayout *vMontant = nullptr;
    carte("Montant et remboursement", &vMontant);
    auto *montant = new QDoubleSpinBox;
    montant->setDecimals(3);
    montant->setRange(0.000, reste);
    montant->setSuffix(" DT HT");
    montant->setFixedWidth(220);
    auto *hMontant = new QHBoxLayout;
    hMontant->addWidget(cle("Montant HT"));
    hMontant->addWidget(montant);
    auto *aide = new QLabel(QString("max %1 DT HT").arg(dtAv(reste)));
    aide->setStyleSheet("color:#4B6461;font-size:12px;");
    hMontant->addWidget(aide);
    hMontant->addStretch();
    vMontant->addLayout(hMontant);

    auto *remb = new QComboBox;
    const QString paiement = c.getPaiement();
    if (paiement == "À crédit")
        remb->addItem("Déduit du crédit du client");
    else if (paiement == "Payé")
        remb->addItems({"Remboursé en espèces", "Remboursé par chèque", "Remboursé par virement",
                        "À déduire de la prochaine commande"});
    else
        remb->addItem("Déduit du montant restant à payer");
    remb->setCursor(Qt::PointingHandCursor);
    auto *reference = new QLineEdit;
    reference->setPlaceholderText("N° du chèque / référence du virement");
    auto *hRemb = new QHBoxLayout;
    hRemb->addWidget(cle("Remboursement"));
    hRemb->addWidget(remb, 1);
    hRemb->addWidget(reference, 1);
    vMontant->addLayout(hRemb);

    auto *cadreResume = new QFrame;
    cadreResume->setObjectName("resumeAvoir");
    auto *hRes = new QHBoxLayout(cadreResume);
    hRes->setContentsMargins(16, 10, 16, 10);
    auto *lHt = new QLabel, *lTva = new QLabel, *lTtc = new QLabel;
    hRes->addWidget(lHt);
    hRes->addSpacing(18);
    hRes->addWidget(lTva);
    hRes->addStretch();
    hRes->addWidget(lTtc);
    vMontant->addWidget(cadreResume);
    auto majTtc = [=] {
        const double x = montant->value();
        lHt->setText(QString("<span style='color:#4B6461'>HT</span> <b>%1 DT</b>").arg(dtAv(x)));
        lTva->setText(QString("<span style='color:#4B6461'>TVA %1 %</span> <b>%2 DT</b>")
                          .arg(qRound(Produit::TAUX_TVA * 100)).arg(dtAv(x * Produit::TAUX_TVA)));
        lTtc->setText(QString("<span style='color:#0F6F74;font-size:13px;'>Net de l'avoir TTC</span> "
                              "<span style='color:#0F6F74;font-size:18px;font-weight:bold;'>%1 DT</span>")
                          .arg(dtAv(x * (1 + Produit::TAUX_TVA))));
    };
    connect(montant, &QDoubleSpinBox::valueChanged, &d, majTtc);
    // le montant suit les paquets rendus (on peut encore le corriger à la main)
    auto recalculer = [&produits, montant, reste] {
        double s = 0;
        for (const ProduitRendu &p : produits) s += p.prixNet * p.rendus();
        montant->setValue(qMin(reste, qRound64(s * 1000.0) / 1000.0));
    };
    for (ProduitRendu &p : produits) connect(p.saisie, &QSpinBox::valueChanged, &d, recalculer);
    auto majRemb = [=] {
        const QString t = remb->currentText();
        reference->setVisible(t.contains("chèque") || t.contains("virement"));
    };
    connect(remb, &QComboBox::currentIndexChanged, &d, majRemb);

    // le motif règle les paquets : retour / défectueuse / annulation -> paquets ; sinon montant libre
    auto majMotif = [&produits, motif, cadre, enStock, montant, recalculer, reste] {
        const QString m = motif->currentText();
        const bool avecPaquets = m == "Retour de marchandise" || m == "Marchandise défectueuse" || m == "Annulation de la vente";
        cadre->setVisible(avecPaquets);
        enStock->setChecked(m != "Marchandise défectueuse");   // marchandise abîmée : pas remise en vente
        for (ProduitRendu &p : produits) {
            if (m == "Annulation de la vente") p.saisie->setValue(p.saisie->maximum());
            else if (!avecPaquets) p.saisie->setValue(0);
        }
        if (avecPaquets) recalculer();
        else if (montant->value() <= 0) montant->setValue(reste);
    };
    connect(motif, &QComboBox::currentIndexChanged, &d, majMotif);
    majMotif();
    majTtc();
    majRemb();

    // boutons
    auto *h = new QHBoxLayout;
    h->setContentsMargins(20, 0, 20, 18);
    h->addStretch();
    auto *annuler = new QPushButton("Annuler");
    annuler->setObjectName("annulerAvoir");
    auto *valider = new QPushButton("Établir l'avoir");
    valider->setObjectName("validerAvoir");
    valider->setDefault(true);
    for (QPushButton *b : {annuler, valider}) b->setCursor(Qt::PointingHandCursor);
    // style posé sur le bouton lui-même : la feuille de style générale des boutons ne le remplace pas
    annuler->setStyleSheet("QPushButton{background:#FFFDF8;color:#13878A;border:1px solid #EAE2D5;border-radius:20px;"
                           "font-family:'DS Manrope';font-size:13px;font-weight:bold;padding:0 26px;min-height:40px;}"
                           "QPushButton:hover{border-color:#13878A;}");
    valider->setStyleSheet("QPushButton{background:#13878A;color:#FFFDF8;border:none;border-radius:20px;"
                           "font-family:'DS Manrope';font-size:13px;font-weight:bold;padding:0 28px;min-height:40px;}"
                           "QPushButton:hover{background:#0F6F74;}");
    h->addWidget(annuler);
    h->addSpacing(8);
    h->addWidget(valider);
    racine->addLayout(h);
    for (QFrame *f : d.findChildren<QFrame *>("carteAvoir")) f->setFixedWidth(620);
    connect(annuler, &QPushButton::clicked, &d, &QDialog::reject);
    connect(valider, &QPushButton::clicked, &d, [&] {
        if (montant->value() < 0.001) {
            Fenetre::message(&d, "Facture d'avoir", cadre->isVisible() ? "Indiquez les paquets rendus par le client."
                                                                       : "Indiquez le montant de l'avoir.", Fenetre::Alerte);
            return;
        }
        if (reference->isVisible() && reference->text().trimmed().isEmpty()) {
            Fenetre::message(&d, "Facture d'avoir", "Indiquez le n° du chèque ou la référence du virement.", Fenetre::Alerte);
            reference->setFocus();
            return;
        }
        d.accept();
    });
    if (d.exec() != QDialog::Accepted) return;

    const double ht = montant->value();
    const double tva = ht * Produit::TAUX_TVA, total = ht + tva;
    QString texteMotif = motif->currentText();
    if (!detail->text().trimmed().isEmpty()) texteMotif += " : " + detail->text().trimmed();
    texteMotif = texteMotif.left(400);
    QString remboursement = remb->currentText();
    if (reference->isVisible()) remboursement += " n° " + reference->text().trimmed();
    remboursement = remboursement.left(200);
    const bool avecPaquets = cadre->isVisible();
    const bool remettre = avecPaquets && enStock->isChecked();

    // ---- enregistrement (transaction : avoir + paquets + stock + crédit) ----
    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();
    QString numero;
    for (int essai = 0; essai < 3 && numero.isEmpty(); ++essai) {
        const QString n = nouveauNumeroAvoir();
        QSqlQuery q;
        q.prepare("INSERT INTO AVOIR (NUM_AVOIR, ID_COMMANDE, NUM_FACTURE, DATE_AVOIR, MONTANT_HT, MONTANT_TVA, MONTANT_TTC, "
                  "MOTIF, REMBOURSEMENT, REMIS_EN_STOCK) VALUES (:n, :c, :f, TRUNC(SYSDATE), :ht, :tva, :ttc, :m, :r, :s)");
        q.bindValue(":n", n);
        q.bindValue(":c", idCommande);
        q.bindValue(":f", numFacture);
        q.bindValue(":ht", ht);
        q.bindValue(":tva", tva);
        q.bindValue(":ttc", total);
        q.bindValue(":m", texteMotif);
        q.bindValue(":r", remboursement);
        q.bindValue(":s", remettre ? 1 : 0);
        if (q.exec()) numero = n;
    }
    bool ok = !numero.isEmpty();
    QStringList rendusTexte;
    for (const ProduitRendu &p : produits) {
        if (!ok || !avecPaquets || p.rendus() <= 0) continue;
        QSqlQuery q;
        q.prepare("INSERT INTO AVOIR_LIGNE (NUM_AVOIR, ID_PRODUIT, PAQUETS) VALUES (:n, :p, :q)");
        q.bindValue(":n", numero);
        q.bindValue(":p", p.idProduit);
        q.bindValue(":q", p.rendus());
        ok = q.exec();
        if (ok && remettre) {                  // retour en stock (PRODUIT.QUANTITE = paquets)
            QSqlQuery s;
            s.prepare("UPDATE PRODUIT SET QUANTITE = NVL(QUANTITE, 0) + :q WHERE ID_PRODUIT = :id");
            s.bindValue(":q", p.rendus());
            s.bindValue(":id", p.idProduit);
            ok = s.exec() && s.numRowsAffected() > 0;
        }
        rendusTexte << QString("%1 × %2").arg(p.rendus()).arg(p.nom);
    }
    if (ok && paiement == "À crédit") {
        QSqlQuery q;
        q.prepare("UPDATE CLIENTS SET CREDIT = ROUND(GREATEST(0, NVL(CREDIT, 0) - :m), 3) WHERE ID = :id");
        q.bindValue(":m", total);
        q.bindValue(":id", c.getIdClient());
        ok = q.exec();
    }
    if (!ok || !db.commit()) {
        db.rollback();
        Fenetre::message(this, "Facture d'avoir", "L'avoir n'a pas pu être enregistré dans la base (rien n'a été changé).",
                         Fenetre::Erreur);
        return;
    }
    Commande::journaliser(idCommande, "Avoir",
                          QString("Avoir %1 sur la facture %2 : %3 DT TTC (%4) · %5%6")
                              .arg(numero, numFacture, dtAv(total), texteMotif, remboursement,
                                   rendusTexte.isEmpty() ? QString()
                                                         : QString(" · rendus : %1%2").arg(rendusTexte.join(", "),
                                                                                           remettre ? " (remis en stock)" : "")));

    // ---- PDF : même présentation que la facture (AvoirImprimable, module Produits) ----
    AvoirImprimable doc;
    doc.numero = numero;
    doc.numFacture = numFacture;
    doc.idCommande = idCommande;
    doc.client = c.getClient();
    doc.adresse = c.getAdresse();
    doc.telephone = Commande::telephoneClient(c.getIdClient());
    doc.mfClient = matriculeFiscalClient(c.getIdClient());
    doc.motif = texteMotif;
    doc.remboursement = remboursement;
    doc.date = QDate::currentDate();
    doc.dateFacture = dateFacture;
    doc.ht = ht;
    doc.totalFactureHt = totalHt;
    doc.remisEnStock = remettre;
    for (const ProduitRendu &pr : produits)
        if (avecPaquets && pr.rendus() > 0) doc.lignes << AvoirImprimable::Ligne{pr.nom, pr.rendus(), pr.prixNet};
    const QString pdf = DevisUi::dossierDocuments("avoirs") + "/" + numero + ".pdf";
    QString erreurPdf;
    if (doc.exporterPdf(pdf, 1, &erreurPdf)) QDesktopServices::openUrl(QUrl::fromLocalFile(pdf));
    if (moduleActif(m_pageCommandes)) afficherCommandes();

    // ---- e-mail au client : envoyé tout de suite (avoir en PDF, somme remboursée, comment) ----
    const QString mail = Commande::emailClient(c.getIdClient());
    QString resume = QString("Avoir %1 établi : %2 DT TTC.\n%3").arg(numero, dtAv(total), remboursement);
    if (remettre && !rendusTexte.isEmpty()) resume += "\nPaquets remis en stock : " + rendusTexte.join(", ");
    if (!DevisUi::emailValide(mail)) {
        Fenetre::message(this, "Facture d'avoir", resume + QString("\n\n%1 n'a pas d'adresse e-mail : remettez-lui le PDF imprimé.")
                                                               .arg(c.getClient()), Fenetre::Succes);
        return;
    }
    const QString paiementTexte =
        remboursement.startsWith("Remboursé en espèces") ? QString("Nous vous remboursons <b>%1 DT</b> en espèces.").arg(dtAv(total))
        : remboursement.startsWith("Remboursé par chèque") ? QString("Nous vous remboursons <b>%1 DT</b> par chèque (%2).").arg(dtAv(total), remboursement.section("n° ", 1).isEmpty() ? QString("chèque") : "n° " + remboursement.section("n° ", 1).toHtmlEscaped())
        : remboursement.startsWith("Remboursé par virement") ? QString("Nous vous remboursons <b>%1 DT</b> par virement bancaire (%2).").arg(dtAv(total), remboursement.section("n° ", 1).toHtmlEscaped())
        : remboursement.startsWith("À déduire") ? QString("Ce montant de <b>%1 DT</b> sera déduit de votre prochaine commande.").arg(dtAv(total))
        : remboursement.startsWith("Déduit du crédit") ? QString("Ce montant de <b>%1 DT</b> est déduit de votre crédit chez nous.").arg(dtAv(total))
        : QString("Ce montant de <b>%1 DT</b> est déduit de ce qu'il vous reste à payer.").arg(dtAv(total));
    QString rendusHtml;
    for (const ProduitRendu &pr : produits)
        if (avecPaquets && pr.rendus() > 0)
            rendusHtml += QString("<tr><td style=\"padding:7px 10px;border-bottom:1px solid #EAE2D5\">%1</td>"
                                  "<td style=\"padding:7px 10px;border-bottom:1px solid #EAE2D5;text-align:center\">%2 paquet(s)</td>"
                                  "<td style=\"padding:7px 10px;border-bottom:1px solid #EAE2D5;text-align:right\">%3 DT HT</td></tr>")
                              .arg(pr.nom.toHtmlEscaped()).arg(pr.rendus()).arg(dtAv(pr.prixNet * pr.rendus()));
    if (!rendusHtml.isEmpty())
        rendusHtml = "<p style=\"margin:14px 0 6px\"><b>Articles rendus</b></p>"
                     "<table style=\"border-collapse:collapse;width:100%\">" + rendusHtml + "</table>";
    const QString corpsMail =
        QString("<p>Bonjour <b>%1</b>,</p>"
                "<p>Nous avons établi la <b>facture d'avoir %2</b> sur votre facture <b>%3</b> (commande %4).<br>"
                "Motif : %5.</p>%6"
                "<table style=\"border-collapse:collapse;width:100%;margin-top:14px\">"
                "<tr><td style=\"padding:6px 10px;text-align:right\">Montant HT</td><td style=\"padding:6px 10px;text-align:right;width:160px\">%7 DT</td></tr>"
                "<tr><td style=\"padding:6px 10px;text-align:right\">TVA %8 %</td><td style=\"padding:6px 10px;text-align:right\">%9 DT</td></tr>"
                "<tr><td style=\"padding:10px;text-align:right;background:#0F6F74;color:#FFFDF8;font-size:17px;border-radius:8px 0 0 8px\">"
                "<b>Montant remboursé TTC</b></td><td style=\"padding:10px;text-align:right;background:#0F6F74;color:#FFFDF8;"
                "font-size:17px;border-radius:0 8px 8px 0\"><b>%10 DT</b></td></tr></table>"
                "<p style=\"margin-top:16px;padding:12px 14px;background:#E4EFEA;border-radius:10px;color:#0F6F74\">%11</p>"
                "<p>L'avoir est joint à cet e-mail (PDF). Merci pour votre confiance.</p>")
            .arg(Client::contact(c.getIdClient(), c.getClient()).toHtmlEscaped(), numero, numFacture, idCommande, texteMotif.toHtmlEscaped(), rendusHtml, dtAv(ht))
            .arg(qRound(Produit::TAUX_TVA * 100)).arg(dtAv(tva), dtAv(total), paiementTexte);
    const QString nomClient = c.getClient();
    MailLivraison::envoyerMessage(this, mail, QString("Dar el San3aa : avoir %1 · %2 DT remboursés").arg(numero, dtAv(total)),
                                  DevisUi::gabaritMail("ic_facture", "Votre avoir " + numero, corpsMail), pdf,
                                  QString("avoir_%1.pdf").arg(numero), DevisUi::iconesMail(),
                                  [this, idCommande, numero, mail, nomClient](bool ok, const QString &erreur) {
                                      Commande::journaliser(idCommande, "Avoir",
                                                            ok ? QString("Avoir %1 envoyé par e-mail (%2)").arg(numero, mail)
                                                               : QString("Avoir %1 non envoyé : %2").arg(numero, erreur.left(150)));
                                      if (!ok) Fenetre::message(this, "Facture d'avoir",
                                                                QString("L'avoir %1 n'a pas pu être envoyé à %2 :\n%3")
                                                                    .arg(numero, nomClient, erreur.left(300)), Fenetre::Alerte);
                                  });
    Fenetre::message(this, "Facture d'avoir", resume + QString("\n\nEnvoyé à %1 (%2).").arg(nomClient, mail), Fenetre::Succes);
}

//  MODULE COMMANDE : les graphiques
//    1. CommandeChart : « Répartition des commandes » (anneau dessiné avec QPainter)
//    2. afficherStatistiquesCmd() : statistiques par statut (Qt Charts)

//  PARTIE 1 : CommandeChart

//  GRAPHIQUE DU MODULE COMMANDE : anneau « Répartition des commandes »

namespace {
const qreal EPAISSEUR = 14.0;          // épaisseur de l'anneau
const qreal ECART = 2.0;               // espace (en degrés) entre deux parts
}

//  GRAPHIQUE « RÉPARTITION DES COMMANDES » (page Commandes, colonne de droite)
//  Anneau dessiné avec QPainter : une part par statut (Livrées, Préparation, En cours,
//  Annulées), le total au centre et la légende avec les pourcentages. Les valeurs viennent
//  de Commande::statistiquesParStatut(). Survol : info-bulle ; clic : statistiques détaillées.
CommandeChart::CommandeChart(QWidget *parent) : QWidget(parent)
{
    m_parts = { {"Livrées", QColor("#13878A"), 0},
                {"Préparation", QColor("#E2712B"), 0},
                {"En cours", QColor("#5AA29B"), 0},
                {"Annulées", QColor("#B4432F"), 0} };
    setMouseTracking(true);
    setAttribute(Qt::WA_TranslucentBackground);
}

void CommandeChart::setData(int livrees, int preparation, int enCours, int annulees)
{
    m_parts[0].n = livrees;
    m_parts[1].n = preparation;
    m_parts[2].n = enCours;
    m_parts[3].n = annulees;
    m_survol = -1;
    update();
}

int CommandeChart::total() const
{
    int t = 0;
    for (const Part &p : m_parts) t += p.n;
    return t;
}

QString CommandeChart::legendeHtml() const
{
    const int t = total();
    QStringList lignes;
    for (const Part &p : m_parts) {
        const int pct = t > 0 ? qRound(100.0 * p.n / t) : 0;
        lignes << QString("<span style=\"color:%1;font-size:13px;\">●</span>&nbsp;<b>%2</b>"
                          "&nbsp;&nbsp;<span style=\"color:#5AA29B;\">%3% · %4</span>")
                      .arg(p.couleur.name(), p.nom).arg(pct).arg(p.n);
    }
    return lignes.join("<br/>");
}

// Carré centré dans le widget, avec la marge de l'anneau (et de la part agrandie)
QRectF CommandeChart::zoneAnneau() const
{
    const qreal cote = qMin(width(), height()) - EPAISSEUR - 6;
    return QRectF((width() - cote) / 2.0, (height() - cote) / 2.0, cote, cote);
}

// Part sous la souris : distance au centre (sur l'anneau) puis angle
int CommandeChart::partSous(const QPointF &pos) const
{
    const int t = total();
    if (t <= 0) return -1;
    const QRectF r = zoneAnneau();
    const QPointF c = r.center();
    const qreal dx = pos.x() - c.x(), dy = c.y() - pos.y();
    const qreal dist = qSqrt(dx * dx + dy * dy);
    const qreal rayon = r.width() / 2.0;
    if (dist < rayon - EPAISSEUR || dist > rayon + EPAISSEUR) return -1;

    // angle mesuré depuis midi, dans le sens des aiguilles d'une montre (comme le dessin)
    qreal angle = qRadiansToDegrees(qAtan2(dx, dy));
    if (angle < 0) angle += 360;
    qreal debut = 0;
    for (int i = 0; i < m_parts.size(); ++i) {
        const qreal span = 360.0 * m_parts[i].n / t;
        if (m_parts[i].n > 0 && angle >= debut && angle < debut + span) return i;
        debut += span;
    }
    return -1;
}

void CommandeChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = zoneAnneau();
    const int t = total();

    // fond de l'anneau
    QPen pen(ModeSombre::fond(QColor("#E4EFEA")), EPAISSEUR);
    pen.setCapStyle(Qt::FlatCap);
    p.setPen(pen);
    p.drawEllipse(r);

    // parts : drawArc compte en 1/16 de degré, à partir de 3 h, sens inverse des aiguilles
    if (t > 0) {
        int nonVides = 0;
        for (const Part &part : m_parts) if (part.n > 0) ++nonVides;
        const qreal ecart = nonVides > 1 ? ECART : 0;
        qreal debut = 90.0;                            // midi
        for (int i = 0; i < m_parts.size(); ++i) {
            const Part &part = m_parts[i];
            if (part.n <= 0) continue;
            const qreal span = 360.0 * part.n / t;
            const bool survol = (i == m_survol);
            QPen pp(part.couleur, survol ? EPAISSEUR + 5 : EPAISSEUR);
            pp.setCapStyle(Qt::FlatCap);
            p.setPen(pp);
            p.drawArc(r, qRound((debut - ecart / 2) * 16), -qRound((span - ecart) * 16));
            debut -= span;
        }
    }

    // texte du centre : total, ou la part survolée
    QString grand = QString::number(t), petit = t > 1 ? "commandes" : "commande";
    QColor couleur = ModeSombre::texte(QColor("#0F6F74"));
    if (m_survol >= 0) {
        const Part &part = m_parts[m_survol];
        grand = QString("%1%").arg(qRound(100.0 * part.n / t));
        petit = part.nom;
        couleur = ModeSombre::texte(part.couleur);
    }
    QFont f = font();
    f.setFamily("DS Manrope");
    f.setBold(true);
    f.setPixelSize(qMax(14, int(r.height() / 4.2)));
    p.setFont(f);
    p.setPen(couleur);
    const QRectF haut(r.left(), r.center().y() - r.height() / 4.0, r.width(), r.height() / 3.2);
    Langue::drawText(p, haut, Qt::AlignHCenter | Qt::AlignBottom, grand);
    f.setBold(false);
    f.setPixelSize(qMax(9, int(r.height() / 10.0)));
    p.setFont(f);
    p.setPen(ModeSombre::texte(QColor("#5AA29B")));
    Langue::drawText(p, QRectF(r.left(), haut.bottom(), r.width(), r.height() / 5.0), Qt::AlignHCenter | Qt::AlignTop, petit);
}

void CommandeChart::mouseMoveEvent(QMouseEvent *event)
{
    const int i = partSous(event->position());
    if (i != m_survol) {
        m_survol = i;
        setCursor(i >= 0 || m_clic ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
    if (i >= 0) {
        int total = 0;
        for (const Part &part : std::as_const(m_parts)) total += part.n;
        QToolTip::showText(event->globalPosition().toPoint(),
                           SurvolAnneau::texte(m_parts[i].nom, m_parts[i].n, total,
                                               m_parts[i].n > 1 ? QStringLiteral("commandes") : QStringLiteral("commande")),
                           this);
    }
    else
        QToolTip::hideText();
}

void CommandeChart::leaveEvent(QEvent *)
{
    m_survol = -1;
    unsetCursor();
    update();
}

void CommandeChart::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_clic)
        m_clic();
}

//  PARTIE 2 : statistiques (Qt Charts)

//  STATISTIQUES : nombre de commandes par statut (Qt Charts)
//  (le nombre de commandes par mois est dans l'export Excel)
//  STATISTIQUES (clic sur le graphique) : camembert Qt Charts (QPieSeries) du nombre de
//  commandes par statut, avec le pourcentage de chaque part.
void MainWindow::afficherStatistiquesCmd()
{
    if (!Droits::exiger(this, "accueil", Droits::Voir)) return;   // chiffre d'affaires : administrateur
    const QMap<QString, int> parStatut = Commande::statistiquesParStatut();
    int total = 0;
    for (int n : parStatut) total += n;
    if (total == 0) {
        Fenetre::information(this, "Statistiques", "Aucune commande enregistrée.");
        return;
    }

    // ---- commandes par statut (anneau) ----
    auto *series = new QPieSeries;
    series->setHoleSize(0.38);
    const QList<QPair<QString, QString>> couleurs = {
        {"Livrée", "#087D82"}, {"En cours", "#7BCFCB"}, {"Préparation", "#FF751F"}, {"Annulée", "#C0392B"}};
    QStringList dejaVus;
    auto ajouterPart = [&](const QString &statut, const QString &couleur) {
        const int n = parStatut.value(statut);
        if (n <= 0) return;
        QPieSlice *part = series->append(QString("%1 : %2 (%3 %)").arg(statut).arg(n).arg(qRound(100.0 * n / total)), n);
        part->setColor(QColor(couleur));
        part->setLabelVisible(true);
        part->setLabelColor(QColor("#0F6F74"));
        dejaVus << statut;
    };
    for (const auto &c : couleurs) ajouterPart(c.first, c.second);
    for (auto it = parStatut.cbegin(); it != parStatut.cend(); ++it)   // statut inattendu : en gris
        if (!dejaVus.contains(it.key())) ajouterPart(it.key().isEmpty() ? QString("—") : it.key(), "#5AA29B");

    auto *chartStatut = new QChart;
    chartStatut->addSeries(series);
    chartStatut->setTitle(QString("Nombre de commandes par statut (total : %1)").arg(total));
    chartStatut->legend()->setAlignment(Qt::AlignBottom);
    chartStatut->setAnimationOptions(QChart::SeriesAnimations);

    // ---- fenetre ----
    QDialog fenetre(this);
    fenetre.setWindowTitle("Statistiques des commandes");
    fenetre.resize(780, 600);
    fenetre.setStyleSheet("QDialog{background:#FAF6EF;}"
                          + Fenetre::styleOnglets()   // même style d'onglets dans tous les modules
                          + "QTabWidget::pane{border:1px solid #EAE2D5;border-radius:8px;background:white;top:6px;}");
    auto *lay = new QVBoxLayout(&fenetre);
    QFont f = chartStatut->titleFont();
    f.setPointSize(11);
    f.setBold(true);
    chartStatut->setTitleFont(f);
    chartStatut->setTitleBrush(QColor("#0F6F74"));
    auto *vue = new QChartView(chartStatut);
    vue->setRenderHint(QPainter::Antialiasing);
    vue->setFrameShape(QFrame::NoFrame);
    vue->setMinimumSize(480, 420);
    auto *onglets = new QTabWidget;
    onglets->addTab(vue, "Par statut");

    // ---- nouveaux métiers : répartition géographique (commandes + chiffre d'affaires par ville) ----
    const QVector<StatVille> villes = Commande::statistiquesParVille();
    if (!villes.isEmpty()) {
        auto *nb = new QBarSet("Commandes");
        auto *ca = new QBarSet("Chiffre d'affaires (x 100 DT)");
        nb->setColor(QColor("#5AA29B"));
        ca->setColor(QColor("#13878A"));
        QStringList noms;
        int maxNb = 0;
        double maxCa = 0;
        for (int i = villes.size() - 1; i >= 0; --i) {   // la première ville en haut
            noms << villes[i].ville;
            *nb << villes[i].nbCommandes;
            *ca << villes[i].montant / 100.0;
            maxNb = qMax(maxNb, villes[i].nbCommandes);
            maxCa = qMax(maxCa, villes[i].montant / 100.0);
        }
        auto *barres = new QHorizontalBarSeries;
        barres->append(nb);
        barres->append(ca);
        barres->setLabelsVisible(true);
        barres->setLabelsPosition(QAbstractBarSeries::LabelsOutsideEnd);
        barres->setLabelsFormat("@value");
        barres->setLabelsPrecision(4);
        auto *chartVilles = new QChart;
        chartVilles->addSeries(barres);
        const StatVille &top = villes.first();
        chartVilles->setTitle(QString("Commandes par ville · 1re ville : %1 (%2 commande(s), %3 DT)")
                                  .arg(top.ville).arg(top.nbCommandes)
                                  .arg(QLocale(QLocale::French).toString(top.montant, 'f', 0)));
        chartVilles->setTitleFont(f);
        chartVilles->setTitleBrush(QColor("#0F6F74"));
        auto *axeVilles = new QBarCategoryAxis;
        axeVilles->append(noms);
        chartVilles->addAxis(axeVilles, Qt::AlignLeft);
        barres->attachAxis(axeVilles);
        auto *axeValeurs = new QValueAxis;
        axeValeurs->setRange(0, qMax<double>(maxNb, maxCa) * 1.2 + 1);
        axeValeurs->setLabelFormat("%d");
        chartVilles->addAxis(axeValeurs, Qt::AlignBottom);
        barres->attachAxis(axeValeurs);
        chartVilles->legend()->setAlignment(Qt::AlignBottom);
        chartVilles->setAnimationOptions(QChart::SeriesAnimations);
        auto *vueVilles = new QChartView(chartVilles);
        vueVilles->setRenderHint(QPainter::Antialiasing);
    vueVilles->setFrameShape(QFrame::NoFrame);
        onglets->addTab(vueVilles, "Par ville");
    }

    // ---- nouveaux métiers : prévision de rupture de stock ----
    const QVector<PrevisionStock> previsions = Commande::previsionsStock(30);
    auto *tableau = new QTableWidget(previsions.size(), 6);
    tableau->setHorizontalHeaderLabels({"Produit", "Stock (paquets)", "Vendus (30 j)", "Rythme / jour",
                                        "Rupture prévue", "À commander"});
    tableau->verticalHeader()->hide();
    tableau->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableau->setSelectionMode(QAbstractItemView::NoSelection);
    tableau->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    tableau->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    tableau->setStyleSheet("QTableWidget{border:none;gridline-color:#EAE2D5;color:#16363A;}"
                           "QHeaderView::section{background:#F3EDE3;color:#13878A;border:none;padding:6px;"
                           "font-weight:bold;}");
    const QLocale fr(QLocale::French);
    for (int r = 0; r < previsions.size(); ++r) {
        const PrevisionStock &p = previsions[r];
        QString rupture = "Aucune vente";
        QColor couleur("#5AA29B");
        if (p.joursRestants >= 0) {
            rupture = p.stock <= 0 ? QString("En rupture")
                                   : QString("dans %1 j (%2)").arg(p.joursRestants).arg(p.dateRupture.toString("dd/MM"));
            couleur = p.joursRestants <= 7 ? QColor("#B4432F")
                      : p.joursRestants <= CentreNotifications::SEUIL_JOURS_RUPTURE ? QColor("#E2712B")
                                                                                     : QColor("#13878A");
        }
        const QStringList valeurs = {p.nom, QString::number(p.stock), QString::number(p.vendus),
                                     fr.toString(p.parJour, 'f', 2), rupture,
                                     p.aCommander > 0 ? QString::number(p.aCommander) : QString("—")};
        for (int c = 0; c < valeurs.size(); ++c) {
            auto *item = new QTableWidgetItem(valeurs[c]);
            item->setTextAlignment(c == 0 ? (Qt::AlignLeft | Qt::AlignVCenter) : Qt::AlignCenter);
            if (c == 4 || (c == 5 && p.aCommander > 0)) {
                item->setForeground(couleur);
                QFont gras = item->font();
                gras.setBold(true);
                item->setFont(gras);
            }
            tableau->setItem(r, c, item);
        }
    }
    auto *pagePrev = new QWidget;
    auto *layPrev = new QVBoxLayout(pagePrev);
    auto *explication = new QLabel("Au rythme de vente des 30 derniers jours : date à laquelle le stock sera épuisé "
                                   "et paquets à commander pour tenir encore 30 jours.");
    explication->setWordWrap(true);
    explication->setStyleSheet("color:#4B6461;padding:4px;");
    layPrev->addWidget(explication);
    layPrev->addWidget(tableau);
    onglets->addTab(pagePrev, "Prévisions de stock");

    lay->addWidget(onglets);
    auto *fermer = new QPushButton("Fermer");
    fermer->setCursor(Qt::PointingHandCursor);
    fermer->setStyleSheet("QPushButton{background:#13878A;color:white;border:none;border-radius:7px;"
                          "padding:7px 22px;font-weight:bold;}");
    connect(fermer, &QPushButton::clicked, &fenetre, &QDialog::accept);
    lay->addWidget(fermer, 0, Qt::AlignRight);
    fenetre.exec();
}

//  MODULE COMMANDE - interface des 3 listes : Commandes | Ventes | Livraisons
//    1. ce qui change d'un onglet à l'autre (textes, colonnes, cartes, filtre)
//    2. les lignes : Commande::afficher(), Devis::ventes() ; une seule lecture de la base par onglet
//    3. le tableau commun : cellules, badges, étapes, boutons d'action, filtres
//  Rapidité : seules les lignes visibles à l'écran sont dessinées (garnirListe), les autres le sont
//  quand on descend dans le tableau.

namespace {

enum { Commandes, Ventes, Livraisons };

//  1. Ce qui change d'un onglet à l'autre
struct Carte { QString titre, filtre, detail, icone, fond, couleur; };   // detail vide : pourcentage du total
struct Onglet
{
    QString titre, vide, compte, nouveau, recherche;
    QStringList colonnes, filtres;
    QList<Carte> cartes;
};

const Onglet &onglet(int i)
{
    static const QString vert = "#E4EFEA", petrole = "#13878A", abricot = "#FBEADB", orange = "#B9561A",
                         rose = "#F6E1DA", rouge = "#B4432F";
    static const Onglet liste[] = {
        {"Liste des commandes", "Aucune commande ne correspond.", "Affichage de %1 sur %2 commande(s)",
         "+  Nouvelle commande", "Rechercher une commande...",
         {"Commande", "Client", "Statut", "Paiement", "Livraison", "Livreur", "Montant TTC", "Actions"},
         {"Tous les statuts", "Préparation", "En cours", "Livrée", "Annulée"},
         {{"Total des commandes", "", "Toutes les commandes", "panier", vert, petrole},
          {"En préparation", "Préparation", "", "colis", abricot, orange},
          {"En livraison", "En cours", "", "camion", vert, petrole},
          {"Livrées", "Livrée", "", "ok", vert, petrole}}},
        {"Ventes en cours", "Aucune vente ne correspond.", "Affichage de %1 sur %2 vente(s)",
         "+  Nouveau devis", "Rechercher une vente : devis, commande, client...",
         {"Vente", "Client", "Étapes", "Montant TTC", "Actions"},
         {"Toutes les ventes", "À fabriquer", "Devis en attente", "En livraison"},
         {{"Ventes en cours", "", "du devis à la facture", "panier", vert, petrole},
          {"À fabriquer", "À fabriquer", "stock insuffisant", "fabriquer", abricot, orange},
          {"Devis en attente", "Devis en attente", "réponse du client attendue", "mail", vert, petrole},
          {"En livraison", "En livraison", "avec le livreur", "camion", vert, petrole}}},
        {"Livraisons", "Aucune livraison ne correspond.", "Affichage de %1 sur %2 livraison(s)",
         "+  Nouvelle commande", "Rechercher une livraison : client, adresse, livreur...",
         {"Livraison", "Client", "Étapes", "Montant TTC", "Actions"},
         {"Toutes les livraisons", "Sans livreur", "En route", "En retard", "Livrées aujourd'hui", "Sans position sur la carte"},
         {{"Sans livreur", "Sans livreur", "livreur à choisir", "utilisateur", abricot, orange},
          {"En route", "En route", "avec le livreur", "camion", vert, petrole},
          {"En retard", "En retard", "date prévue dépassée", "historique", rose, rouge},
          {"Livrées aujourd'hui", "Livrées aujourd'hui", "reçues par le client", "ok", vert, petrole}}}};
    return liste[i];
}

const int LARGEUR_NUMERO = 158, LARGEUR_CLIENT = 168, LARGEUR_MONTANT = 124;   // mêmes colonnes dans les 3 onglets
const int LARGEUR_AVEC_COTE = 1480;    // en dessous, la colonne de droite laisse sa place au tableau

QString dt(double v) { return QLocale(QLocale::French).toString(v, 'f', 3); }
QString jour(const QDate &d) { return d.toString("dd/MM/yyyy"); }

// Carte de statistiques ou libellé cliquable (main au survol, info-bulle, action au clic gauche)
class ZoneCliquable : public QObject
{
public:
    ZoneCliquable(QWidget *w, const QString &aide, std::function<void()> action) : QObject(w), m_action(std::move(action))
    {
        w->setCursor(Qt::PointingHandCursor);
        w->setToolTip(aide);
        w->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        const bool appui = e->type() == QEvent::MouseButtonPress, relache = e->type() == QEvent::MouseButtonRelease;
        if ((!appui && !relache) || static_cast<QMouseEvent *>(e)->button() != Qt::LeftButton) return QObject::eventFilter(o, e);
        if (relache && static_cast<QWidget *>(o)->rect().contains(static_cast<QMouseEvent *>(e)->position().toPoint())) m_action();
        return true;
    }

private:
    std::function<void()> m_action;
};

// Badge ou bouton rangé à gauche de sa cellule
QWidget *dansCellule(QWidget *contenu)
{
    auto *w = new QWidget;
    auto *l = new QHBoxLayout(w);
    l->setContentsMargins(0, 0, 8, 0);
    l->addWidget(contenu);
    l->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    return w;
}

} // namespace

//  2. Les lignes de chaque onglet
// Une ligne par commande : la base est lue par Commande::afficher() (les plus récentes en premier)
QList<LigneListe> MainWindow::lignesCommandes()
{
    m_etatsFabrication = Fabrication::etats();   // devis confirmés : commandes qui attendent la fabrication
    const std::unique_ptr<QSqlQueryModel> model(Ctmp.afficher());
    while (model->canFetchMore()) model->fetchMore();
    QList<LigneListe> lignes;
    for (int k = 0; k < model->rowCount(); ++k) {
        auto valeur = [&model, k](int c) { return model->index(k, c).data(); };
        LigneListe l;
        l.commande = l.numero = valeur(0).toString();
        l.client = valeur(1).toString();
        l.date = valeur(2).toDate();
        l.sousNumero = jour(l.date);
        l.montantHt = valeur(3).toDouble();
        l.statut = valeur(4).toString();
        l.paiement = valeur(5).toString();
        l.livreur = valeur(6).toString();
        l.livraison = l.statut == "Annulée" ? l.statut : valeur(7).toString();   // NULL en base
        l.adresse = valeur(8).toString();
        l.fabrication = l.statut == "Préparation" ? m_etatsFabrication.value(l.commande) : QString();
        l.filtres << l.statut;
        lignes << l;
    }
    return lignes;
}

// Une ligne par vente : devis › (fabrication) › bon de commande › bon de livraison › facture
QList<LigneListe> MainWindow::lignesVentes()
{
    Devis::preparerBase();
    QList<LigneListe> lignes;
    for (const Vente &v : Devis::ventes()) {
        const QString st = v.statutCommande, id = v.idCommande, dv = v.devis;
        if (st == "Livrée") continue;                       // facture faite : la vente est dans l'Historique
        LigneListe l;
        l.commande = id;
        l.devis = dv;
        l.numero = id.isEmpty() ? dv : id;
        l.date = v.date().date();
        l.sousNumero = id.isEmpty() ? "Devis du " + jour(l.date) : (dv.isEmpty() ? QString("Sans devis") : dv) + " · " + jour(l.date);
        l.client = v.client;
        l.statut = st;
        l.montantHt = v.total;
        if (v.fabrication == "A") l.filtres << "À fabriquer";
        if (v.statutDevis == "Envoyé") l.filtres << "Devis en attente";
        if (st == "En cours") l.filtres << "En livraison";

        // -- devis
        auto devis = [&](const QString &texte, const QString &etat, const QString &icone, const QString &aide) {
            l.etapes << EtapeListe{texte, etat, icone, aide, [this, dv, brouillon = v.statutDevis == "Brouillon"] {
                if (brouillon) editerDevis(dv);
                else imprimerDevis(dv);
            }};
        };
        if (dv.isEmpty()) devis("Sans devis", "attente", "doc", "Commande passée directement (page Commandes)");
        else if (v.statutDevis == "Confirmé")
            devis("Devis " + dv, "fait", "doc", QString("Confirmé %1 · cliquez pour voir, imprimer ou envoyer")
                                                    .arg(v.canal.isEmpty() ? QString() : "par " + v.canal.toLower()));
        else if (v.statutDevis == "Refusé") devis("Devis refusé", "refus", "non", "Le client a refusé le devis " + dv);
        else if (v.statutDevis == "Expiré") devis("Devis expiré", "refus", "doc", "Plus valable : renvoyez un devis à jour");
        else if (v.statutDevis == "Brouillon") devis("Devis " + dv, "courant", "doc", "Brouillon : à compléter puis envoyer au client");
        else devis("Devis envoyé", "encours", "mail", "En attente de la réponse du client · cliquez pour renvoyer");

        if (st == "Annulée")
            l.etapes << EtapeListe{"Commande annulée", "refus", "non", "Commande " + id + " annulée", [this, id] { voirCommande(id); }};
        else if (v.statutDevis != "Refusé") {
            // -- fabrication (seulement s'il manquait du stock)
            const bool fabriquee = v.fabrication == "P";
            if (!v.fabrication.isEmpty())
                l.etapes << EtapeListe{fabriquee ? "Fabriqué" : "Fabriquer", fabriquee ? "fait" : "alerte", "fabriquer",
                                       fabriquee ? "Ce qui manquait a été fabriqué"
                                                 : "Stock insuffisant : fabriquer ce qui manque, puis le marquer fabriqué",
                                       [this, id, fabriquee] { if (!fabriquee) fabriquerCommande(id); }};
            // -- bon de commande, bon de livraison, facture
            const bool prete = !id.isEmpty() && (v.fabrication.isEmpty() || fabriquee), partie = st == "En cours";
            l.etapes << EtapeListe{"Bon de commande", !prete ? "attente" : partie ? "fait" : "courant", "doc",
                                   id.isEmpty() ? "Après la confirmation du devis" : !prete ? "Après la fabrication"
                                       : partie ? "Cliquez pour voir, imprimer ou envoyer"
                                                : "Imprimer / envoyer · puis « Expédier la commande »",
                                   [this, id] { ouvrirDocumentVente("bc", id); }}
                     << EtapeListe{"Bon de livraison", partie ? "courant" : "attente", "camion",
                                   partie ? "En livraison · le livreur fait signer le client sur son téléphone (page du livreur)"
                                          : prete ? "Expédiez la commande (page du bon de commande)" : "",
                                   [this, id] { ouvrirDocumentVente("bl", id); }}
                     << EtapeListe{"Facture", "attente", "facture", "Après la réception par le client", {}};
        }

        // détail du calcul (info-bulle du montant)
        l.bulleMontant = "<b>Détail du calcul</b><br>";
        for (const QString &c : v.calcul) l.bulleMontant += c.toHtmlEscaped() + "<br>";
        l.bulleMontant += QString("Total avant remise : <b>%1 DT</b><br>").arg(dt(v.brut));
        if (!v.remise.isEmpty())
            l.bulleMontant += QString("Remise %1 : − %2 DT<br>").arg(v.remise.toHtmlEscaped(), dt(v.montantRemise));
        l.bulleMontant += QString("Total HT après remise : <b>%1 DT</b><br>").arg(dt(v.total))
                          + QString("Net à payer TTC (TVA %1 % + timbre) : <b>%2 DT</b>")
                                .arg(qRound(Produit::TAUX_TVA * 100)).arg(dt(ttcDepuisHt(v.total)));
        lignes << l;
    }
    return lignes;
}

// Une ligne par livraison : adresse › livreur › expédiée › livrée › encaissée.
// À livrer d'abord (par date prévue), puis celles livrées cette semaine ou pas encore encaissées.
QList<LigneListe> MainWindow::lignesLivraisons(const QList<LigneListe> &commandes)
{
    const QDate aujourdhui = QDate::currentDate();
    const QHash<QString, LivraisonPrevue> prevues = Commande::livraisonsPrevues();   // date et position de chaque livraison
    const bool peutAffecter = Droits::peut("commande", Droits::Modifier);
    QList<LigneListe> lignes;
    for (LigneListe l : commandes) {
        const LivraisonPrevue prevue = prevues.value(l.commande);
        const QString id = l.commande, st = l.statut;
        const QDate date = prevue.date;
        const bool livree = st == "Livrée", payee = l.paiement == "Payé";
        if (st == "Annulée" || (Droits::livreur() && prevue.idLivreur != Droits::idEmploye())
            || (livree && payee && date.isValid() && date < aujourdhui.addDays(-7))) continue;
        l.gps = prevue.gps;
        l.date = date;
        l.numero = "LIV-" + id.mid(4);
        l.alerte = !livree && date.isValid() && date < aujourdhui;
        l.sousNumero = id + " · " + (!date.isValid() ? QString("date à fixer")
                                     : livree ? "livrée le " + date.toString("dd/MM") : l.alerte ? "retard, " + date.toString("dd/MM")
                                              : "prévue le " + date.toString("dd/MM"));
        const bool surCarte = !l.gps.isEmpty(), sansLivreur = l.livreur.isEmpty();
        if (!livree && sansLivreur) l.filtres << "Sans livreur";
        if (st == "En cours") l.filtres << "En route";
        if (l.alerte) l.filtres << "En retard";
        if (livree && date == aujourdhui) l.filtres << "Livrées aujourd'hui";
        if (!livree && !surCarte) l.filtres << "Sans position sur la carte";

        l.etapes
            << EtapeListe{surCarte ? "Sur la carte" : "Placer sur la carte", surCarte ? "fait" : "option", "epingle",
                          surCarte ? "Position GPS " + l.gps + " · cliquez pour la voir ou la corriger"
                                   : "Choisir l'adresse du client sur la carte (itinéraire du livreur)",
                          [this, id] { placerLivraisonSurCarte(id); }}
            << EtapeListe{sansLivreur ? "Affecter un livreur" : l.livreur, !sansLivreur ? "fait" : livree ? "attente" : "courant",
                          "utilisateur",
                          sansLivreur ? "Choisir le livreur de la commande" : livree ? "A livré la commande"
                              : peutAffecter ? "Cliquez pour changer de livreur" : "Livreur de la commande",
                          peutAffecter ? std::function<void()>([this, id] { affecterLivreur(id); }) : nullptr}
            << (st == "Préparation"
                    ? EtapeListe{"Expédier", sansLivreur ? "attente" : "courant", "camion", "La commande part avec le livreur",
                                 [this, id] { changerStatutCommande(id, "En cours"); }}
                    : EtapeListe{"Expédiée", "fait", "camion", "Commande expédiée", {}})
            << (st == "En cours"
                    ? EtapeListe{"Livrer", l.alerte ? "alerte" : "courant", "ok", "Le client a reçu sa commande : la marquer livrée",
                                 [this, id] { changerStatutCommande(id, "Livrée"); }}
                    : EtapeListe{livree ? "Livrée" : "Livrer", livree ? "fait" : "attente", "ok",
                                 livree ? "Livrée le " + jour(date) : "Après l'expédition", {}})
            << (payee ? EtapeListe{"Encaissée", "fait", "facture", "Paiement reçu", {}}
                      : EtapeListe{l.paiement == "À crédit" ? "Régler le crédit" : "Encaisser", livree ? "courant" : "attente", "facture",
                                   "Paiement : " + l.paiement, [this, id] { encaisserCommande(id); }});
        lignes << l;
    }
    std::stable_sort(lignes.begin(), lignes.end(), [](const LigneListe &a, const LigneListe &b) {
        const bool la = a.statut == "Livrée", lb = b.statut == "Livrée";
        if (la != lb) return lb;
        if (a.date.isValid() != b.date.isValid()) return a.date.isValid();
        return a.date != b.date ? a.date < b.date : a.commande < b.commande;
    });
    return lignes;
}

//  3. Le tableau commun
void MainWindow::initialiserListesCmd()
{
    QTableWidget *t = ui->ordersTable;
    t->setRowCount(0);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(52);
    t->setShowGrid(false);
    t->setFocusPolicy(Qt::NoFocus);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->setMouseTracking(true);
    t->setContextMenuPolicy(Qt::CustomContextMenu);          // clic droit : actions de la commande
    t->setStyleSheet("QHeaderView::section{font-size:11px;}");
    QHeaderView *h = t->horizontalHeader();
    h->setHighlightSections(false);
    h->setSectionsClickable(false);
    h->setFixedHeight(36);
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    h->setStretchLastSection(false);
    connect(t, &QWidget::customContextMenuRequested, this, &MainWindow::menuCommande);
    connect(t->verticalScrollBar(), &QScrollBar::valueChanged, this, &MainWindow::garnirListe);
    connect(t, &QTableWidget::cellEntered, this, [t](int, int c) { t->viewport()->setCursor(c <= 1 ? Qt::PointingHandCursor : Qt::ArrowCursor); });
    connect(t, &QTableWidget::cellClicked, this, [this](int r, int c) {   // le numéro et le client ouvrent la fiche
        if (c <= 1) voirLigneListe(m_listeCmd.value(r));
    });
    m_videCmd = new QLabel(t->viewport());                    // « Aucune commande ne correspond. »
    m_videCmd->setStyleSheet("color:#4B6461;font-size:12px;background:transparent;");
    m_videCmd->setGeometry(10, 14, 600, 24);

    m_ongletCommandes = new QPushButton("Commandes");
    m_ongletVentes = new QPushButton("Ventes");
    m_ongletLivraisons = new QPushButton("Livraisons");
    m_ongletVentes->setToolTip("Une ligne par vente : devis, fabrication, bon de commande, bon de livraison, facture");
    m_ongletLivraisons->setToolTip("Une ligne par livraison : adresse sur la carte, livreur, en route, livrée, encaissée");
    const QList<QPushButton *> onglets = {m_ongletCommandes, m_ongletVentes, m_ongletLivraisons};
    m_ongletsCmd = Gabarit::barreOnglets(onglets, ui->zoneCommandes);
    for (int i = 0; i < 3; ++i)
        connect(onglets[i], &QPushButton::clicked, this, [this, i] { basculerOngletCmd(i); afficherCommandes(); });

    // les 4 cartes du haut filtrent la liste affichée
    QFrame *const cartes[] = {ui->statTotal, ui->statPrep, ui->statLiv, ui->statDone};
    for (int i = 0; i < 4; ++i)
        new ZoneCliquable(cartes[i], "Afficher seulement ces lignes", [this, i] {
            const QString filtre = onglet(m_ongletCmd).cartes[i].filtre;
            if (filtre == "Livrée") m_btnMasquerTermineesCmd->setChecked(false);   // les livrées doivent être visibles
            const int n = filtre.isEmpty() ? 0 : ui->filterStatus->findText(filtre);
            ui->filterStatus->setCurrentIndex(n == ui->filterStatus->currentIndex() ? 0 : qMax(0, n));   // 2e clic : tout revient
        });
    // « Commandes récentes » : un clic ouvre la commande, « Voir tout » enlève les filtres
    for (QLabel *recente : {ui->recent0, ui->recent1, ui->recent2, ui->recent3, ui->recent4})
        new ZoneCliquable(recente, "Voir le détail de cette commande", [this, recente] {
            const QString id = recente->property("idCommande").toString();
            if (!id.isEmpty()) voirCommande(id);
        });
    new ZoneCliquable(ui->viewAll, "Afficher toutes les commandes", [this] {
        m_btnMasquerTermineesCmd->setChecked(false);
        ui->filterSearchCmd->clear();
        basculerOngletCmd(Commandes);
        afficherCommandes();
        ui->ordersTable->scrollToTop();
    });
    ui->formCommande->raise();                                // le formulaire de commande reste au-dessus
    basculerOngletCmd(Commandes);
}

// 0 = Commandes, 1 = Ventes, 2 = Livraisons : mêmes éléments aux mêmes places, seuls les textes changent
void MainWindow::basculerOngletCmd(int numero)
{
    m_ongletCmd = Droits::livreur() ? int(Livraisons) : numero;   // le livreur n'a que ses livraisons
    const Onglet &o = onglet(m_ongletCmd);
    Gabarit::choisirOnglet(QList<QPushButton *>{m_ongletCommandes, m_ongletVentes, m_ongletLivraisons}[m_ongletCmd]);
    ui->ordersTitle->setText(o.titre);
    ui->btnNew->setText(o.nouveau);
    ui->filterSearchCmd->setPlaceholderText(o.recherche);
    QLabel *const icones[] = {ui->statTotalIcon, ui->iconPrep, ui->iconLiv, ui->iconDone};
    QLabel *const titres[] = {ui->statTotalTitle, ui->labelPrep, ui->labelLiv, ui->labelDone};
    for (int i = 0; i < 4; ++i) {
        const Carte &c = o.cartes[i];
        icones[i]->setPixmap(Gabarit::iconeRonde(c.fond, DevisUi::icone(c.icone, QColor(c.couleur), 88), c.couleur));
        titres[i]->setText(c.titre);
        titres[i]->setStyleSheet(QString("color:%1;font-size:11px;font-weight:bold;").arg(c.couleur));
    }
    {
        const QSignalBlocker b1(ui->filterStatus), b2(ui->filterClient), b3(ui->filterDateCmd);
        ui->filterStatus->clear();
        ui->filterStatus->addItems(o.filtres);
        ui->filterClient->setCurrentIndex(0);
        ui->filterDateCmd->setDate(ui->filterDateCmd->minimumDate());
    }
    emit ui->filterStatus->currentIndexChanged(0);            // la pastille redevient claire
    m_listeCmd.clear();
    QTableWidget *t = ui->ordersTable;
    t->setRowCount(0);
    t->setColumnCount(int(o.colonnes.size()));
    t->setHorizontalHeaderLabels(o.colonnes);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    placerElementsCommandes();
    EntreePage::jouer(ui->ordersPanel);
}

// READ : relit la base, puis le tableau de l'onglet, les cartes, la répartition et les commandes récentes
void MainWindow::afficherCommandes()
{
    const QList<LigneListe> commandes = lignesCommandes();
    m_listeCmd = m_ongletCmd == Ventes ? lignesVentes() : m_ongletCmd == Livraisons ? lignesLivraisons(commandes) : commandes;

    // cartes du haut
    QLabel *const valeurs[] = {ui->statTotalValue, ui->valuePrep, ui->valueLiv, ui->valueDone};
    QLabel *const details[] = {ui->statTotalTrend, ui->trendPrep, ui->trendLiv, ui->trendDone};
    const Onglet &o = onglet(m_ongletCmd);
    const int total = int(m_listeCmd.size());
    for (int i = 0; i < 4; ++i) {
        const Carte &c = o.cartes[i];
        const int n = int(std::count_if(m_listeCmd.cbegin(), m_listeCmd.cend(), [&c](const LigneListe &l) {
            return c.filtre.isEmpty() || l.filtres.contains(c.filtre);
        }));
        valeurs[i]->setText(QString::number(n));
        details[i]->setText(!c.detail.isEmpty() ? c.detail
                            : total > 0 ? QString("%1 % du total").arg(qRound(100.0 * n / total)) : QStringLiteral("—"));
    }

    // répartition (commandechart.cpp) et commandes récentes : les mêmes dans les 3 onglets
    QMap<QString, int> parStatut;
    double vendu = 0;
    for (const LigneListe &l : commandes) {
        ++parStatut[l.statut];
        if (l.statut != "Annulée") vendu += l.montantHt;
    }
    if (m_ongletCmd == Ventes && Droits::admin()) details[0]->setText(dt(ttcDepuisHt(vendu)) + " DT vendus en tout");
    m_chartCmd->setData(parStatut["Livrée"], parStatut["Préparation"], parStatut["En cours"], parStatut["Annulée"]);
    ui->legend->setText(m_chartCmd->legendeHtml());
    QLabel *const recentes[] = {ui->recent0, ui->recent1, ui->recent2, ui->recent3, ui->recent4};
    for (int i = 0; i < 5; ++i) {
        const LigneListe l = commandes.value(i);
        recentes[i]->setProperty("idCommande", l.commande);
        recentes[i]->setText(l.commande.isEmpty() ? QString("Aucune commande enregistrée")
                                                  : QString("<b style=\"color:#13878A;\">%1</b>&nbsp;&nbsp;%2"
                                                            "&nbsp;&nbsp;<span style=\"color:#4B6461;\">%3</span>")
                                                        .arg(l.commande, l.client.toHtmlEscaped(), l.date.toString("dd/MM")));
        recentes[i]->setVisible(i == 0 || !l.commande.isEmpty());
    }

    // liste des clients du filtre (on garde le choix en cours)
    {
        QStringList clients;
        for (const LigneListe &l : std::as_const(m_listeCmd)) clients << l.client;
        clients.removeDuplicates();
        clients.sort();
        const QString choix = ui->filterClient->currentText();
        const QSignalBlocker bloc(ui->filterClient);
        ui->filterClient->clear();
        ui->filterClient->addItem("Tous les clients");
        ui->filterClient->addItems(clients);
        ui->filterClient->setCurrentIndex(qMax(0, ui->filterClient->findText(choix)));
    }

    QTableWidget *t = ui->ordersTable;
    const int position = t->verticalScrollBar()->value();     // la liste ne saute pas quand elle se relit
    t->setRowCount(0);
    t->setRowCount(total);
    filtrerCommandes();
    t->verticalScrollBar()->setValue(position);
    garnirListe();
    actualiserNotificationsCmd();                             // la cloche suit les changements
}

// READ (recherche) : filtre les lignes sans relire la base
void MainWindow::filtrerCommandes()
{
    QTableWidget *t = ui->ordersTable;
    const QString recherche = ui->filterSearchCmd->text().trimmed();
    const QString filtre = ui->filterStatus->currentIndex() > 0 ? ui->filterStatus->currentText() : QString();
    const QString client = ui->filterClient->currentIndex() > 0 ? ui->filterClient->currentText() : QString();
    const QDate depuis = ui->filterDateCmd->date();
    const bool parDate = depuis > ui->filterDateCmd->minimumDate();
    const bool masquer = m_ongletCmd == Commandes && m_btnMasquerTermineesCmd->isChecked();
    int visibles = 0;
    for (int r = 0; r < m_listeCmd.size(); ++r) {
        const LigneListe &l = m_listeCmd[r];
        const bool ok = (filtre.isEmpty() || l.filtres.contains(filtre)) && (client.isEmpty() || l.client == client)
                        && (!parDate || l.date >= depuis) && !(masquer && Commande::estVerrouillee(l.statut))
                        && (recherche.isEmpty() || l.recherche().contains(recherche, Qt::CaseInsensitive));
        t->setRowHidden(r, !ok);
        visibles += ok;
    }
    const Onglet &o = onglet(m_ongletCmd);
    ui->tableFooterCmd->setText(o.compte.arg(visibles).arg(m_listeCmd.size()));
    m_videCmd->setText(o.vide);
    m_videCmd->setVisible(visibles == 0);
    garnirListe();
}

// Dessine les lignes visibles qui ne le sont pas encore (les autres attendent d'être à l'écran)
void MainWindow::garnirListe()
{
    QTableWidget *t = ui->ordersTable;
    const int bas = t->viewport()->height();
    for (int r = qMax(0, t->rowAt(1)); r < m_listeCmd.size() && t->rowViewportPosition(r) < bas; ++r)
        if (!t->isRowHidden(r) && !t->cellWidget(r, 0)) garnirLigne(r);
}

void MainWindow::garnirLigne(int r)
{
    QTableWidget *t = ui->ordersTable;
    const LigneListe &l = m_listeCmd[r];
    const QString id = l.commande;
    Langue::nomPropre(l.client);                              // nom et adresse du client : jamais traduits mot à mot
    Langue::nomPropre(l.adresse);
    auto poser = [t, r, c = 0](QWidget *w) mutable {
        t->setItem(r, c, new QTableWidgetItem);
        t->setCellWidget(r, c++, w);
    };
    QWidget *numero = Gabarit::cellule(l.numero, l.sousNumero, l.statut == "Annulée" ? "#4B6461" : "#13878A", true);
    if (l.alerte) numero->findChildren<QLabel *>().last()->setStyleSheet("background:transparent;font-size:11px;color:#B4432F;");
    poser(numero);
    poser(Gabarit::cellule(l.client, m_ongletCmd == Ventes ? QString() : l.adresse.isEmpty() ? QString("adresse à compléter") : l.adresse,
                  "#16363A", true));

    if (m_ongletCmd == Commandes) {
        QWidget *statut = Gabarit::badge(l.fabrication.isEmpty() ? l.statut : QString("En fabrication"));
        if (!l.fabrication.isEmpty()) {                       // stock insuffisant : « Fabriquer » à la place du statut
            const QString manque = Fabrication::resume(Fabrication::articles(id));
            if (l.fabrication == "A") {
                delete statut;
                auto *fab = DevisUi::etapeVente("Fabriquer", "alerte", "fabriquer",
                                                QString("Stock insuffisant : il manque %1.\nCliquez pour envoyer l'ordre de "
                                                        "fabrication à l'atelier.").arg(manque));
                connect(fab, &QPushButton::clicked, this, [this, id] { fabriquerCommande(id); });
                statut = fab;
            } else {
                statut->setAttribute(Qt::WA_TransparentForMouseEvents, false);
                statut->setToolTip(QString("Ordre de fabrication OF-%1 à l'atelier : %2").arg(id, manque));
            }
        }
        poser(dansCellule(statut));
        poser(dansCellule(Gabarit::badge(l.paiement)));
        poser(dansCellule(Gabarit::badge(l.livraison.isEmpty() ? QStringLiteral("—") : l.livraison)));
        poser(Gabarit::cellule(l.livreur.isEmpty() ? QStringLiteral("—") : l.livreur, QString(), "#16363A", false));
    } else {
        poser(celluleEtapes(l.etapes, t->columnWidth(2)));
    }

    QWidget *montant = Gabarit::cellule(dt(ttcDepuisHt(l.montantHt)), "HT " + dt(l.montantHt), "#16363A", true);
    montant->setAttribute(Qt::WA_TransparentForMouseEvents, l.bulleMontant.isEmpty());
    montant->setToolTip(l.bulleMontant);
    poser(montant);
    poser(celluleActions(l));
}

// Les étapes d'une vente ou d'une livraison. Colonne étroite : les étapes faites ou à venir gardent
// seulement leur icône (le texte est dans l'info-bulle), l'étape à faire reste écrite en entier.
QWidget *MainWindow::celluleEtapes(const QList<EtapeListe> &etapes, int place)
{
    auto *w = new QWidget;
    auto *l = new QHBoxLayout(w);
    l->setContentsMargins(0, 0, 8, 0);
    l->setSpacing(6);
    l->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    QList<QPushButton *> boutons;
    int largeur = 16;
    for (const EtapeListe &e : etapes) {
        QPushButton *b = DevisUi::etapeVente(e.texte, e.etat, e.icone, e.aide);
        if (e.action) connect(b, &QPushButton::clicked, this, [this, action = e.action] { action(); afficherCommandes(); });
        else b->setCursor(Qt::ArrowCursor);
        l->addWidget(b);
        boutons << b;
        largeur += b->sizeHint().width() + l->spacing();
    }
    for (const char *etat : {"attente", "fait"})
        for (int i = int(etapes.size()) - 1; i >= 0 && largeur > place; --i) {
            if (etapes[i].etat != etat) continue;
            const int avant = boutons[i]->sizeHint().width();
            boutons[i]->setToolTip(etapes[i].texte + "\n" + etapes[i].aide);
            boutons[i]->setText(QString());
            largeur += boutons[i]->sizeHint().width() - avant;
        }
    return w;
}

// Mêmes boutons que tous les tableaux de l'appli : Voir, Modifier, (action du module), Supprimer en dernier
QWidget *MainWindow::celluleActions(const LigneListe &l)
{
    QHBoxLayout *lay = nullptr;
    QWidget *cellule = Gabarit::celluleActions(&lay);
    const QString id = l.commande;
    auto bouton = [this, lay](const QIcon &icone, const QString &aide, bool actif, std::function<void()> action) {
        auto *b = Gabarit::boutonAction(QString(), aide);
        b->setIcon(icone);
        b->setEnabled(actif);
        lay->addWidget(b);
        connect(b, &QToolButton::clicked, this, action);
    };
    bouton(QIcon(":/icons/c_eye.png"), "Voir", true, [this, l] { voirLigneListe(l); });
    // règles de gestion : une commande livrée / annulée est en lecture seule,
    // seule une commande en préparation ou annulée peut être supprimée
    if (Droits::peut("commande", Droits::Modifier)) {
        const bool verrouillee = !id.isEmpty() && Commande::estVerrouillee(l.statut);
        bouton(QIcon(":/icons/c_edit.png"),
               verrouillee ? QString("Commande %1 : lecture seule").arg(l.statut.toLower()) : QString("Modifier"), !verrouillee,
               [this, id, dv = l.devis] {
                   if (!id.isEmpty()) { ouvrirFormulaireCommande(id); return; }
                   editerDevis(dv);
                   afficherCommandes();
               });
    }
    if (m_ongletCmd == Livraisons) {
        double lat = 0, lon = 0;
        const bool surCarte = CarteGps::lirePosition(l.gps, lat, lon);
        const QUrl lien(surCarte ? CarteGps::lienItineraire(lat, lon) : CarteGps::lienRecherche(l.adresse));
        bouton(DevisUi::iconeQt("itineraire", "#0F6F74"),
               surCarte ? "Ouvrir l'itinéraire jusqu'au client (Google Maps)" : "Chercher l'adresse écrite dans Google Maps",
               surCarte || !l.adresse.isEmpty(), [lien] { QDesktopServices::openUrl(lien); });
    }
    if (!id.isEmpty()) bouton(QIcon(":/icons/e_tag_teal.png"), "Étiquette d'expédition", true, [this, id] { imprimerEtiquette(id); });
    if (m_ongletCmd == Commandes && Droits::peut("commande", Droits::Supprimer))   // réservé à l'administrateur
        bouton(QIcon(":/icons/c_trash.png"),
               Commande::peutSupprimer(l.statut) ? "Supprimer"
               : l.statut == "Livrée" ? "Une commande livrée reste dans l'historique" : "Annulez la commande avant de la supprimer",
               Commande::peutSupprimer(l.statut), [this, id] { supprimerCommande(id); });
    return cellule;
}

void MainWindow::voirLigneListe(const LigneListe &l)
{
    if (!l.commande.isEmpty()) voirCommande(l.commande);
    else if (!l.devis.isEmpty()) imprimerDevis(l.devis);
}

// Place du tableau et de la colonne de droite : la même dans les 3 onglets
void MainWindow::placerListeCmd(int W, int H)
{
    const int colD = 250, xD = W - 24 - colD, hT = H - 242 - 24;
    const bool cote = W >= LARGEUR_AVEC_COTE && !Droits::livreur();
    const int lT = (cote ? xD - 16 : W - 24) - 24;
    ui->ordersPanel->setGeometry(24, 242, lT, hT);
    QTableWidget *t = ui->ordersTable;
    t->setGeometry(12, 48, lT - 24, hT - 48 - 40);
    ui->tableFooterCmd->move(16, hT - 30);
    ui->distributionPanel->setVisible(cote);
    ui->recentPanel->setVisible(cote);
    ui->distributionPanel->move(xD, 242);
    ui->recentPanel->setGeometry(xD, 397, colD, H - 24 - 397);

    // boutons du bandeau du tableau, à droite
    const bool commandes = m_ongletCmd == Commandes;
    m_btnStatsCmd->setVisible(!cote && !Droits::livreur());   // le graphique est caché : ses statistiques restent accessibles
    m_btnCorbeilleCmd->setVisible(!Droits::livreur());
    m_btnMasquerTermineesCmd->setVisible(commandes);
    int x = lT - 12;
    for (QToolButton *b : {m_btnMasquerTermineesCmd, m_btnCorbeilleCmd, m_btnStatsCmd}) {
        if (b->isHidden()) continue;
        x -= b->width();
        b->move(x, 9);
        x -= 8;
    }

    // colonnes : numéro, client, montant et actions ont la même largeur partout, le milieu prend le reste
    const int libre = t->width() - 12 - LARGEUR_NUMERO - LARGEUR_CLIENT - LARGEUR_MONTANT - Gabarit::LARGEUR_ACTIONS;
    const int client = LARGEUR_CLIENT + qMax(0, (libre - 600) / 4), milieu = libre - (client - LARGEUR_CLIENT);
    const QList<int> largeurs = commandes ? QList<int>{LARGEUR_NUMERO, client, milieu / 4, milieu / 4, milieu / 4, milieu - milieu / 4 * 3,
                                                       LARGEUR_MONTANT, Gabarit::LARGEUR_ACTIONS}
                                          : QList<int>{LARGEUR_NUMERO, client, milieu, LARGEUR_MONTANT, Gabarit::LARGEUR_ACTIONS};
    const int avant = t->columnWidth(2);
    for (int c = 0; c < largeurs.size() && c < t->columnCount(); ++c) t->setColumnWidth(c, largeurs[c]);
    if (!commandes && avant != t->columnWidth(2) && t->rowCount() > 0) {   // les étapes se resserrent ou s'écrivent en entier
        t->setRowCount(0);
        t->setRowCount(int(m_listeCmd.size()));
        filtrerCommandes();
    }
    garnirListe();
}
