/********************************************************************************
** Form generated from reading UI file 'acceuil.ui'
**
** Created by: Qt User Interface Compiler version 6.7.3
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_ACCEUIL_H
#define UI_ACCEUIL_H

#include <QtCore/QVariant>
#include <QtGui/QIcon>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFrame>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_Accueil
{
public:
    QWidget *centralwidget;
    QFrame *sidebar;
    QLabel *iconLogo;
    QPushButton *btnAccueil;
    QPushButton *btnEmployes;
    QPushButton *btnProduits;
    QPushButton *btnCommandes;
    QPushButton *btnClients;
    QPushButton *btnFournisseurs;
    QPushButton *btnEquipements;
    QLabel *iconVague;
    QFrame *topBar;
    QLineEdit *topSearch;
    QPushButton *btnNotifications;
    QLabel *badgeNotif;
    QFrame *profilFrame;
    QLabel *iconCompte;
    QLabel *labelNomCompte;
    QLabel *labelStatutCompte;
    QLabel *bgFond;
    QLabel *title;
    QLabel *subtitle;
    QLabel *quote;
    QFrame *kpiEmployes;
    QFrame *circ_Employes;
    QLabel *ic_Employes;
    QLabel *kt_Employes;
    QLabel *kv_Employes;
    QLabel *ks_Employes;
    QFrame *kpiProduits;
    QFrame *circ_Produits;
    QLabel *ic_Produits;
    QLabel *kt_Produits;
    QLabel *kv_Produits;
    QLabel *ks_Produits;
    QFrame *kpiCommandes;
    QFrame *circ_Commandes;
    QLabel *ic_Commandes;
    QLabel *kt_Commandes;
    QLabel *kv_Commandes;
    QLabel *ks_Commandes;
    QFrame *kpiCA;
    QFrame *circ_CA;
    QLabel *ic_CA;
    QLabel *kt_CA;
    QLabel *kv_CA;
    QLabel *ks_CA;
    QFrame *bar_modules;
    QLabel *sec_modules;
    QFrame *cardEmployes;
    QFrame *circ_mEmployes;
    QLabel *ic_mEmployes;
    QLabel *mt_Employes;
    QLabel *md_Employes;
    QLabel *mc_Employes;
    QPushButton *modEmployes;
    QFrame *cardProduits;
    QFrame *circ_mProduits;
    QLabel *ic_mProduits;
    QLabel *mt_Produits;
    QLabel *md_Produits;
    QLabel *mc_Produits;
    QPushButton *modProduits;
    QFrame *cardCommandes;
    QFrame *circ_mCommandes;
    QLabel *ic_mCommandes;
    QLabel *mt_Commandes;
    QLabel *md_Commandes;
    QLabel *mc_Commandes;
    QPushButton *modCommandes;
    QFrame *cardClients;
    QFrame *circ_mClients;
    QLabel *ic_mClients;
    QLabel *mt_Clients;
    QLabel *md_Clients;
    QLabel *mc_Clients;
    QPushButton *modClients;
    QFrame *cardFournisseurs;
    QFrame *circ_mFournisseurs;
    QLabel *ic_mFournisseurs;
    QLabel *mt_Fournisseurs;
    QLabel *md_Fournisseurs;
    QLabel *mc_Fournisseurs;
    QPushButton *modFournisseurs;
    QFrame *cardEquipements;
    QFrame *circ_mEquipements;
    QLabel *ic_mEquipements;
    QLabel *mt_Equipements;
    QLabel *md_Equipements;
    QLabel *mc_Equipements;
    QPushButton *modEquipements;
    QFrame *quickPanel;
    QLabel *quickTitle;
    QPushButton *btnQuickNew;
    QPushButton *btnQuickProduits;
    QPushButton *btnQuickExport;
    QFrame *activityPanel;
    QLabel *actTitle;
    QFrame *adot0;
    QLabel *at0;
    QLabel *atm0;
    QFrame *adot1;
    QLabel *at1;
    QLabel *atm1;
    QFrame *adot2;
    QLabel *at2;
    QLabel *atm2;
    QFrame *adot3;
    QLabel *at3;
    QLabel *atm3;

    void setupUi(QMainWindow *Accueil)
    {
        if (Accueil->objectName().isEmpty())
            Accueil->setObjectName("Accueil");
        Accueil->resize(1280, 820);
        Accueil->setStyleSheet(QString::fromUtf8("QMainWindow{background:#F8FCFD;} QWidget#centralwidget{background:#F8FCFD;font-family:\"Segoe UI\";color:#164F55;} QFrame#sidebar{background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #075F68,stop:1 #0D8389);border:none;} QFrame#logoCard{background:rgba(255,255,255,0.97);border:none;border-radius:16px;} QPushButton[class=\"side\"]{background:transparent;color:white;border:none;border-radius:8px;text-align:left;padding-left:14px;font-size:14px;} QPushButton[class=\"side\"]:hover{background:#087D82;} QPushButton[class=\"side\"]:checked{background:#15999A;border-left:4px solid #FF751F;} QFrame#topBar{background:#FFFFFF;border:none;border-bottom:1px solid #D8EEEE;} QLineEdit#topSearch{background:#F1F9FA;border:1px solid #D6ECEE;border-radius:18px;padding-left:15px;color:#49757A;} QPushButton#btnNotifications{background:#F1F9FA;border:none;border-radius:22px;} QFrame#profilFrame{background:#F1F9FA;border:1px solid #D6ECEE;border-radius:22px;} QLabel#title{color:#006B70;font-size:27px;font-weight:bold;} QLabel#subti"
                        "tle{color:#4F7478;font-size:13px;} QFrame[class=\"stat\"]{background:#FFFFFF;border:1px solid #D9ECEE;border-radius:9px;} QLabel[class=\"statTitle\"]{font-size:11px;font-weight:bold;color:#006B70;} QLabel[class=\"statValue\"]{font-size:22px;font-weight:bold;color:#006B70;} QLabel[class=\"statTrend\"]{font-size:10px;color:#43808A;} QLineEdit.filter,QComboBox.filter,QDateEdit.filter{background:#FFFFFF;border:1px solid #D6E8EA;border-radius:6px;padding:7px;color:#50777B;} QPushButton#btnNew{background:#087D82;color:white;border:none;border-radius:7px;font-weight:bold;} QFrame[class=\"panel\"]{background:#FFFFFF;border:1px solid #D9E9EB;border-radius:7px;} QLabel.panelTitle{font-size:13px;font-weight:bold;color:#006B70;} QTableWidget#ordersTable{background:white;border:none;gridline-color:#E6F0F1;color:#23646A;font-size:10px;} QTableWidget#ordersTable::item{padding:5px;} QHeaderView::section{background:#EAF7F8;color:#27656B;border:none;padding:7px;font-size:10px;font-weight:bold;} QPushButton[class=\"action\"]{bac"
                        "kground:transparent;border:none;color:#007A82;font-size:15px;} QPushButton[class=\"quick\"]{background:#F1F9FA;border:none;border-radius:7px;color:#287078;font-size:10px;} QLabel[class=\"badge\"]{border-radius:10px;padding:3px 8px;font-size:9px;font-weight:bold;} \n"
"QFrame[class=\"glass\"]{background:rgba(255,255,255,0.80);border:1px solid rgba(255,255,255,0.95);border-radius:16px;}\n"
"QPushButton[class=\"mod\"]{background:transparent;border:none;border-left:4px solid transparent;border-radius:16px;}\n"
"QPushButton[class=\"mod\"]:hover{background:rgba(21,153,154,0.08);border-left:4px solid #FF751F;}\n"
"QLabel[class=\"h1\"]{color:#006B70;font-size:28px;font-weight:bold;}\n"
"QLabel[class=\"h2\"]{color:#006B70;font-size:15px;font-weight:bold;}\n"
"QLabel[class=\"sub\"]{color:#4F7478;font-size:13px;}\n"
"QLabel[class=\"quote\"]{color:#15999A;font-size:12px;font-style:italic;}\n"
"QLabel[class=\"kTitle\"]{color:#4F7478;font-size:11px;font-weight:bold;}\n"
"QLabel[class=\"kVal\"]{color:#006B70;font-size:26px;f"
                        "ont-weight:bold;}\n"
"QLabel[class=\"kSub\"]{color:#15999A;font-size:10px;font-weight:bold;}\n"
"QLabel[class=\"modTitle\"]{color:#00585D;font-size:14px;font-weight:bold;}\n"
"QLabel[class=\"modDesc\"]{color:#5E8488;font-size:10px;}\n"
"QLabel[class=\"chev\"]{color:#15999A;font-size:22px;font-weight:bold;}\n"
"QLabel[class=\"legend\"]{color:#35656A;font-size:11px;}\n"
"QLabel[class=\"legendPct\"]{color:#006B70;font-size:11px;font-weight:bold;}\n"
"QLabel[class=\"actText\"]{color:#2C6A70;font-size:11px;}\n"
"QLabel[class=\"actTime\"]{color:#7FA3A6;font-size:10px;}\n"
"QPushButton[class=\"quickRow\"]{background:rgba(241,249,250,0.9);border:none;border-radius:10px;color:#287078;font-size:12px;text-align:left;padding-left:16px;}\n"
"QPushButton[class=\"quickRow\"]:hover{background:#DDF3F1;border-left:4px solid #FF751F;}\n"
""));
        centralwidget = new QWidget(Accueil);
        centralwidget->setObjectName("centralwidget");
        sidebar = new QFrame(centralwidget);
        sidebar->setObjectName("sidebar");
        sidebar->setGeometry(QRect(0, 0, 190, 820));
        iconLogo = new QLabel(sidebar);
        iconLogo->setObjectName("iconLogo");
        iconLogo->setGeometry(QRect(15, 14, 160, 125));
        iconLogo->setPixmap(QPixmap(QString::fromUtf8(":/icons/logo_blanc.png")));
        iconLogo->setScaledContents(true);
        iconLogo->setAlignment(Qt::AlignmentFlag::AlignCenter);
        btnAccueil = new QPushButton(sidebar);
        btnAccueil->setObjectName("btnAccueil");
        btnAccueil->setGeometry(QRect(10, 160, 170, 46));
        QIcon icon;
        icon.addFile(QString::fromUtf8(":/icons/n_accueil.png"), QSize(), QIcon::Mode::Normal, QIcon::State::Off);
        btnAccueil->setIcon(icon);
        btnAccueil->setIconSize(QSize(22, 22));
        btnAccueil->setCheckable(true);
        btnAccueil->setAutoExclusive(true);
        btnAccueil->setChecked(true);
        btnEmployes = new QPushButton(sidebar);
        btnEmployes->setObjectName("btnEmployes");
        btnEmployes->setGeometry(QRect(10, 214, 170, 46));
        QIcon icon1;
        icon1.addFile(QString::fromUtf8(":/icons/n_employes.png"), QSize(), QIcon::Mode::Normal, QIcon::State::Off);
        btnEmployes->setIcon(icon1);
        btnEmployes->setIconSize(QSize(22, 22));
        btnEmployes->setCheckable(true);
        btnEmployes->setAutoExclusive(true);
        btnProduits = new QPushButton(sidebar);
        btnProduits->setObjectName("btnProduits");
        btnProduits->setGeometry(QRect(10, 268, 170, 46));
        QIcon icon2;
        icon2.addFile(QString::fromUtf8(":/icons/n_produits.png"), QSize(), QIcon::Mode::Normal, QIcon::State::Off);
        btnProduits->setIcon(icon2);
        btnProduits->setIconSize(QSize(22, 22));
        btnProduits->setCheckable(true);
        btnProduits->setAutoExclusive(true);
        btnCommandes = new QPushButton(sidebar);
        btnCommandes->setObjectName("btnCommandes");
        btnCommandes->setGeometry(QRect(10, 322, 170, 46));
        QIcon icon3;
        icon3.addFile(QString::fromUtf8(":/icons/n_commandes.png"), QSize(), QIcon::Mode::Normal, QIcon::State::Off);
        btnCommandes->setIcon(icon3);
        btnCommandes->setIconSize(QSize(22, 22));
        btnCommandes->setCheckable(true);
        btnCommandes->setAutoExclusive(true);
        btnClients = new QPushButton(sidebar);
        btnClients->setObjectName("btnClients");
        btnClients->setGeometry(QRect(10, 376, 170, 46));
        QIcon icon4;
        icon4.addFile(QString::fromUtf8(":/icons/n_clients.png"), QSize(), QIcon::Mode::Normal, QIcon::State::Off);
        btnClients->setIcon(icon4);
        btnClients->setIconSize(QSize(22, 22));
        btnClients->setCheckable(true);
        btnClients->setAutoExclusive(true);
        btnFournisseurs = new QPushButton(sidebar);
        btnFournisseurs->setObjectName("btnFournisseurs");
        btnFournisseurs->setGeometry(QRect(10, 430, 170, 46));
        QIcon icon5;
        icon5.addFile(QString::fromUtf8(":/icons/n_fournisseurs.png"), QSize(), QIcon::Mode::Normal, QIcon::State::Off);
        btnFournisseurs->setIcon(icon5);
        btnFournisseurs->setIconSize(QSize(22, 22));
        btnFournisseurs->setCheckable(true);
        btnFournisseurs->setAutoExclusive(true);
        btnEquipements = new QPushButton(sidebar);
        btnEquipements->setObjectName("btnEquipements");
        btnEquipements->setGeometry(QRect(10, 484, 170, 46));
        QIcon icon6;
        icon6.addFile(QString::fromUtf8(":/icons/n_equipements.png"), QSize(), QIcon::Mode::Normal, QIcon::State::Off);
        btnEquipements->setIcon(icon6);
        btnEquipements->setIconSize(QSize(22, 22));
        btnEquipements->setCheckable(true);
        btnEquipements->setAutoExclusive(true);
        iconVague = new QLabel(sidebar);
        iconVague->setObjectName("iconVague");
        iconVague->setGeometry(QRect(0, 590, 190, 230));
        iconVague->setPixmap(QPixmap(QString::fromUtf8(":/icons/vague.png")));
        iconVague->setScaledContents(true);
        topBar = new QFrame(centralwidget);
        topBar->setObjectName("topBar");
        topBar->setGeometry(QRect(190, 0, 1090, 58));
        topSearch = new QLineEdit(topBar);
        topSearch->setObjectName("topSearch");
        topSearch->setGeometry(QRect(22, 11, 400, 36));
        btnNotifications = new QPushButton(topBar);
        btnNotifications->setObjectName("btnNotifications");
        btnNotifications->setGeometry(QRect(815, 7, 44, 44));
        QIcon icon7;
        icon7.addFile(QString::fromUtf8(":/icons/notification.png"), QSize(), QIcon::Mode::Normal, QIcon::State::Off);
        btnNotifications->setIcon(icon7);
        btnNotifications->setIconSize(QSize(24, 24));
        badgeNotif = new QLabel(topBar);
        badgeNotif->setObjectName("badgeNotif");
        badgeNotif->setGeometry(QRect(840, 5, 18, 18));
        badgeNotif->setAlignment(Qt::AlignmentFlag::AlignCenter);
        profilFrame = new QFrame(topBar);
        profilFrame->setObjectName("profilFrame");
        profilFrame->setGeometry(QRect(873, 7, 195, 44));
        iconCompte = new QLabel(profilFrame);
        iconCompte->setObjectName("iconCompte");
        iconCompte->setGeometry(QRect(8, 5, 34, 34));
        iconCompte->setPixmap(QPixmap(QString::fromUtf8(":/icons/compte_teal.png")));
        iconCompte->setScaledContents(true);
        labelNomCompte = new QLabel(profilFrame);
        labelNomCompte->setObjectName("labelNomCompte");
        labelNomCompte->setGeometry(QRect(52, 5, 135, 20));
        labelStatutCompte = new QLabel(profilFrame);
        labelStatutCompte->setObjectName("labelStatutCompte");
        labelStatutCompte->setGeometry(QRect(52, 23, 135, 16));
        bgFond = new QLabel(centralwidget);
        bgFond->setObjectName("bgFond");
        bgFond->setGeometry(QRect(190, 58, 1090, 762));
        bgFond->setPixmap(QPixmap(QString::fromUtf8(":/icons/fond.png")));
        bgFond->setScaledContents(true);
        title = new QLabel(centralwidget);
        title->setObjectName("title");
        title->setGeometry(QRect(214, 70, 400, 44));
        subtitle = new QLabel(centralwidget);
        subtitle->setObjectName("subtitle");
        subtitle->setGeometry(QRect(216, 114, 600, 22));
        quote = new QLabel(centralwidget);
        quote->setObjectName("quote");
        quote->setGeometry(QRect(800, 76, 456, 52));
        quote->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        kpiEmployes = new QFrame(centralwidget);
        kpiEmployes->setObjectName("kpiEmployes");
        kpiEmployes->setGeometry(QRect(214, 146, 250, 92));
        circ_Employes = new QFrame(kpiEmployes);
        circ_Employes->setObjectName("circ_Employes");
        circ_Employes->setGeometry(QRect(14, 24, 44, 44));
        circ_Employes->setStyleSheet(QString::fromUtf8("QFrame#circ_Employes{background:rgba(21,153,154,0.16);border:none;border-radius:22px;}"));
        ic_Employes = new QLabel(circ_Employes);
        ic_Employes->setObjectName("ic_Employes");
        ic_Employes->setGeometry(QRect(11, 11, 22, 22));
        ic_Employes->setPixmap(QPixmap(QString::fromUtf8(":/icons/t_employes.png")));
        ic_Employes->setScaledContents(true);
        kt_Employes = new QLabel(kpiEmployes);
        kt_Employes->setObjectName("kt_Employes");
        kt_Employes->setGeometry(QRect(70, 14, 176, 18));
        kv_Employes = new QLabel(kpiEmployes);
        kv_Employes->setObjectName("kv_Employes");
        kv_Employes->setGeometry(QRect(70, 32, 176, 34));
        ks_Employes = new QLabel(kpiEmployes);
        ks_Employes->setObjectName("ks_Employes");
        ks_Employes->setGeometry(QRect(70, 66, 176, 16));
        kpiProduits = new QFrame(centralwidget);
        kpiProduits->setObjectName("kpiProduits");
        kpiProduits->setGeometry(QRect(478, 146, 250, 92));
        circ_Produits = new QFrame(kpiProduits);
        circ_Produits->setObjectName("circ_Produits");
        circ_Produits->setGeometry(QRect(14, 24, 44, 44));
        circ_Produits->setStyleSheet(QString::fromUtf8("QFrame#circ_Produits{background:rgba(255,117,31,0.16);border:none;border-radius:22px;}"));
        ic_Produits = new QLabel(circ_Produits);
        ic_Produits->setObjectName("ic_Produits");
        ic_Produits->setGeometry(QRect(11, 11, 22, 22));
        ic_Produits->setPixmap(QPixmap(QString::fromUtf8(":/icons/t_produits.png")));
        ic_Produits->setScaledContents(true);
        kt_Produits = new QLabel(kpiProduits);
        kt_Produits->setObjectName("kt_Produits");
        kt_Produits->setGeometry(QRect(70, 14, 176, 18));
        kv_Produits = new QLabel(kpiProduits);
        kv_Produits->setObjectName("kv_Produits");
        kv_Produits->setGeometry(QRect(70, 32, 176, 34));
        ks_Produits = new QLabel(kpiProduits);
        ks_Produits->setObjectName("ks_Produits");
        ks_Produits->setGeometry(QRect(70, 66, 176, 16));
        kpiCommandes = new QFrame(centralwidget);
        kpiCommandes->setObjectName("kpiCommandes");
        kpiCommandes->setGeometry(QRect(742, 146, 250, 92));
        circ_Commandes = new QFrame(kpiCommandes);
        circ_Commandes->setObjectName("circ_Commandes");
        circ_Commandes->setGeometry(QRect(14, 24, 44, 44));
        circ_Commandes->setStyleSheet(QString::fromUtf8("QFrame#circ_Commandes{background:rgba(8,125,130,0.16);border:none;border-radius:22px;}"));
        ic_Commandes = new QLabel(circ_Commandes);
        ic_Commandes->setObjectName("ic_Commandes");
        ic_Commandes->setGeometry(QRect(11, 11, 22, 22));
        ic_Commandes->setPixmap(QPixmap(QString::fromUtf8(":/icons/t_commandes.png")));
        ic_Commandes->setScaledContents(true);
        kt_Commandes = new QLabel(kpiCommandes);
        kt_Commandes->setObjectName("kt_Commandes");
        kt_Commandes->setGeometry(QRect(70, 14, 176, 18));
        kv_Commandes = new QLabel(kpiCommandes);
        kv_Commandes->setObjectName("kv_Commandes");
        kv_Commandes->setGeometry(QRect(70, 32, 176, 34));
        ks_Commandes = new QLabel(kpiCommandes);
        ks_Commandes->setObjectName("ks_Commandes");
        ks_Commandes->setGeometry(QRect(70, 66, 176, 16));
        kpiCA = new QFrame(centralwidget);
        kpiCA->setObjectName("kpiCA");
        kpiCA->setGeometry(QRect(1006, 146, 250, 92));
        circ_CA = new QFrame(kpiCA);
        circ_CA->setObjectName("circ_CA");
        circ_CA->setGeometry(QRect(14, 24, 44, 44));
        circ_CA->setStyleSheet(QString::fromUtf8("QFrame#circ_CA{background:rgba(255,117,31,0.16);border:none;border-radius:22px;}"));
        ic_CA = new QLabel(circ_CA);
        ic_CA->setObjectName("ic_CA");
        ic_CA->setGeometry(QRect(0, 0, 44, 44));
        ic_CA->setAlignment(Qt::AlignmentFlag::AlignCenter);
        ic_CA->setStyleSheet(QString::fromUtf8("color:#FF751F;font-size:12px;font-weight:bold;"));
        kt_CA = new QLabel(kpiCA);
        kt_CA->setObjectName("kt_CA");
        kt_CA->setGeometry(QRect(70, 14, 176, 18));
        kv_CA = new QLabel(kpiCA);
        kv_CA->setObjectName("kv_CA");
        kv_CA->setGeometry(QRect(70, 32, 176, 34));
        ks_CA = new QLabel(kpiCA);
        ks_CA->setObjectName("ks_CA");
        ks_CA->setGeometry(QRect(70, 66, 176, 16));
        bar_modules = new QFrame(centralwidget);
        bar_modules->setObjectName("bar_modules");
        bar_modules->setGeometry(QRect(214, 255, 4, 18));
        bar_modules->setStyleSheet(QString::fromUtf8("QFrame#bar_modules{background:#FF751F;border:none;border-radius:2px;}"));
        sec_modules = new QLabel(centralwidget);
        sec_modules->setObjectName("sec_modules");
        sec_modules->setGeometry(QRect(228, 252, 320, 24));
        cardEmployes = new QFrame(centralwidget);
        cardEmployes->setObjectName("cardEmployes");
        cardEmployes->setGeometry(QRect(214, 286, 336, 120));
        circ_mEmployes = new QFrame(cardEmployes);
        circ_mEmployes->setObjectName("circ_mEmployes");
        circ_mEmployes->setGeometry(QRect(22, 38, 44, 44));
        circ_mEmployes->setStyleSheet(QString::fromUtf8("QFrame#circ_mEmployes{background:rgba(21,153,154,0.14);border:none;border-radius:22px;}"));
        ic_mEmployes = new QLabel(circ_mEmployes);
        ic_mEmployes->setObjectName("ic_mEmployes");
        ic_mEmployes->setGeometry(QRect(11, 11, 22, 22));
        ic_mEmployes->setPixmap(QPixmap(QString::fromUtf8(":/icons/t_employes.png")));
        ic_mEmployes->setScaledContents(true);
        mt_Employes = new QLabel(cardEmployes);
        mt_Employes->setObjectName("mt_Employes");
        mt_Employes->setGeometry(QRect(84, 30, 200, 22));
        md_Employes = new QLabel(cardEmployes);
        md_Employes->setObjectName("md_Employes");
        md_Employes->setGeometry(QRect(84, 56, 220, 34));
        md_Employes->setWordWrap(true);
        mc_Employes = new QLabel(cardEmployes);
        mc_Employes->setObjectName("mc_Employes");
        mc_Employes->setGeometry(QRect(294, 40, 22, 40));
        mc_Employes->setAlignment(Qt::AlignmentFlag::AlignCenter);
        modEmployes = new QPushButton(cardEmployes);
        modEmployes->setObjectName("modEmployes");
        modEmployes->setGeometry(QRect(0, 0, 336, 120));
        modEmployes->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));
        cardProduits = new QFrame(centralwidget);
        cardProduits->setObjectName("cardProduits");
        cardProduits->setGeometry(QRect(567, 286, 336, 120));
        circ_mProduits = new QFrame(cardProduits);
        circ_mProduits->setObjectName("circ_mProduits");
        circ_mProduits->setGeometry(QRect(22, 38, 44, 44));
        circ_mProduits->setStyleSheet(QString::fromUtf8("QFrame#circ_mProduits{background:rgba(21,153,154,0.14);border:none;border-radius:22px;}"));
        ic_mProduits = new QLabel(circ_mProduits);
        ic_mProduits->setObjectName("ic_mProduits");
        ic_mProduits->setGeometry(QRect(11, 11, 22, 22));
        ic_mProduits->setPixmap(QPixmap(QString::fromUtf8(":/icons/t_produits.png")));
        ic_mProduits->setScaledContents(true);
        mt_Produits = new QLabel(cardProduits);
        mt_Produits->setObjectName("mt_Produits");
        mt_Produits->setGeometry(QRect(84, 30, 200, 22));
        md_Produits = new QLabel(cardProduits);
        md_Produits->setObjectName("md_Produits");
        md_Produits->setGeometry(QRect(84, 56, 220, 34));
        md_Produits->setWordWrap(true);
        mc_Produits = new QLabel(cardProduits);
        mc_Produits->setObjectName("mc_Produits");
        mc_Produits->setGeometry(QRect(294, 40, 22, 40));
        mc_Produits->setAlignment(Qt::AlignmentFlag::AlignCenter);
        modProduits = new QPushButton(cardProduits);
        modProduits->setObjectName("modProduits");
        modProduits->setGeometry(QRect(0, 0, 336, 120));
        modProduits->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));
        cardCommandes = new QFrame(centralwidget);
        cardCommandes->setObjectName("cardCommandes");
        cardCommandes->setGeometry(QRect(920, 286, 336, 120));
        circ_mCommandes = new QFrame(cardCommandes);
        circ_mCommandes->setObjectName("circ_mCommandes");
        circ_mCommandes->setGeometry(QRect(22, 38, 44, 44));
        circ_mCommandes->setStyleSheet(QString::fromUtf8("QFrame#circ_mCommandes{background:rgba(21,153,154,0.14);border:none;border-radius:22px;}"));
        ic_mCommandes = new QLabel(circ_mCommandes);
        ic_mCommandes->setObjectName("ic_mCommandes");
        ic_mCommandes->setGeometry(QRect(11, 11, 22, 22));
        ic_mCommandes->setPixmap(QPixmap(QString::fromUtf8(":/icons/t_commandes.png")));
        ic_mCommandes->setScaledContents(true);
        mt_Commandes = new QLabel(cardCommandes);
        mt_Commandes->setObjectName("mt_Commandes");
        mt_Commandes->setGeometry(QRect(84, 30, 200, 22));
        md_Commandes = new QLabel(cardCommandes);
        md_Commandes->setObjectName("md_Commandes");
        md_Commandes->setGeometry(QRect(84, 56, 220, 34));
        md_Commandes->setWordWrap(true);
        mc_Commandes = new QLabel(cardCommandes);
        mc_Commandes->setObjectName("mc_Commandes");
        mc_Commandes->setGeometry(QRect(294, 40, 22, 40));
        mc_Commandes->setAlignment(Qt::AlignmentFlag::AlignCenter);
        modCommandes = new QPushButton(cardCommandes);
        modCommandes->setObjectName("modCommandes");
        modCommandes->setGeometry(QRect(0, 0, 336, 120));
        modCommandes->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));
        cardClients = new QFrame(centralwidget);
        cardClients->setObjectName("cardClients");
        cardClients->setGeometry(QRect(214, 422, 336, 120));
        circ_mClients = new QFrame(cardClients);
        circ_mClients->setObjectName("circ_mClients");
        circ_mClients->setGeometry(QRect(22, 38, 44, 44));
        circ_mClients->setStyleSheet(QString::fromUtf8("QFrame#circ_mClients{background:rgba(21,153,154,0.14);border:none;border-radius:22px;}"));
        ic_mClients = new QLabel(circ_mClients);
        ic_mClients->setObjectName("ic_mClients");
        ic_mClients->setGeometry(QRect(11, 11, 22, 22));
        ic_mClients->setPixmap(QPixmap(QString::fromUtf8(":/icons/t_clients.png")));
        ic_mClients->setScaledContents(true);
        mt_Clients = new QLabel(cardClients);
        mt_Clients->setObjectName("mt_Clients");
        mt_Clients->setGeometry(QRect(84, 30, 200, 22));
        md_Clients = new QLabel(cardClients);
        md_Clients->setObjectName("md_Clients");
        md_Clients->setGeometry(QRect(84, 56, 220, 34));
        md_Clients->setWordWrap(true);
        mc_Clients = new QLabel(cardClients);
        mc_Clients->setObjectName("mc_Clients");
        mc_Clients->setGeometry(QRect(294, 40, 22, 40));
        mc_Clients->setAlignment(Qt::AlignmentFlag::AlignCenter);
        modClients = new QPushButton(cardClients);
        modClients->setObjectName("modClients");
        modClients->setGeometry(QRect(0, 0, 336, 120));
        modClients->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));
        cardFournisseurs = new QFrame(centralwidget);
        cardFournisseurs->setObjectName("cardFournisseurs");
        cardFournisseurs->setGeometry(QRect(567, 422, 336, 120));
        circ_mFournisseurs = new QFrame(cardFournisseurs);
        circ_mFournisseurs->setObjectName("circ_mFournisseurs");
        circ_mFournisseurs->setGeometry(QRect(22, 38, 44, 44));
        circ_mFournisseurs->setStyleSheet(QString::fromUtf8("QFrame#circ_mFournisseurs{background:rgba(21,153,154,0.14);border:none;border-radius:22px;}"));
        ic_mFournisseurs = new QLabel(circ_mFournisseurs);
        ic_mFournisseurs->setObjectName("ic_mFournisseurs");
        ic_mFournisseurs->setGeometry(QRect(11, 11, 22, 22));
        ic_mFournisseurs->setPixmap(QPixmap(QString::fromUtf8(":/icons/t_fournisseurs.png")));
        ic_mFournisseurs->setScaledContents(true);
        mt_Fournisseurs = new QLabel(cardFournisseurs);
        mt_Fournisseurs->setObjectName("mt_Fournisseurs");
        mt_Fournisseurs->setGeometry(QRect(84, 30, 200, 22));
        md_Fournisseurs = new QLabel(cardFournisseurs);
        md_Fournisseurs->setObjectName("md_Fournisseurs");
        md_Fournisseurs->setGeometry(QRect(84, 56, 220, 34));
        md_Fournisseurs->setWordWrap(true);
        mc_Fournisseurs = new QLabel(cardFournisseurs);
        mc_Fournisseurs->setObjectName("mc_Fournisseurs");
        mc_Fournisseurs->setGeometry(QRect(294, 40, 22, 40));
        mc_Fournisseurs->setAlignment(Qt::AlignmentFlag::AlignCenter);
        modFournisseurs = new QPushButton(cardFournisseurs);
        modFournisseurs->setObjectName("modFournisseurs");
        modFournisseurs->setGeometry(QRect(0, 0, 336, 120));
        modFournisseurs->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));
        cardEquipements = new QFrame(centralwidget);
        cardEquipements->setObjectName("cardEquipements");
        cardEquipements->setGeometry(QRect(920, 422, 336, 120));
        circ_mEquipements = new QFrame(cardEquipements);
        circ_mEquipements->setObjectName("circ_mEquipements");
        circ_mEquipements->setGeometry(QRect(22, 38, 44, 44));
        circ_mEquipements->setStyleSheet(QString::fromUtf8("QFrame#circ_mEquipements{background:rgba(21,153,154,0.14);border:none;border-radius:22px;}"));
        ic_mEquipements = new QLabel(circ_mEquipements);
        ic_mEquipements->setObjectName("ic_mEquipements");
        ic_mEquipements->setGeometry(QRect(11, 11, 22, 22));
        ic_mEquipements->setPixmap(QPixmap(QString::fromUtf8(":/icons/t_equipements.png")));
        ic_mEquipements->setScaledContents(true);
        mt_Equipements = new QLabel(cardEquipements);
        mt_Equipements->setObjectName("mt_Equipements");
        mt_Equipements->setGeometry(QRect(84, 30, 200, 22));
        md_Equipements = new QLabel(cardEquipements);
        md_Equipements->setObjectName("md_Equipements");
        md_Equipements->setGeometry(QRect(84, 56, 220, 34));
        md_Equipements->setWordWrap(true);
        mc_Equipements = new QLabel(cardEquipements);
        mc_Equipements->setObjectName("mc_Equipements");
        mc_Equipements->setGeometry(QRect(294, 40, 22, 40));
        mc_Equipements->setAlignment(Qt::AlignmentFlag::AlignCenter);
        modEquipements = new QPushButton(cardEquipements);
        modEquipements->setObjectName("modEquipements");
        modEquipements->setGeometry(QRect(0, 0, 336, 120));
        modEquipements->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));
        quickPanel = new QFrame(centralwidget);
        quickPanel->setObjectName("quickPanel");
        quickPanel->setGeometry(QRect(214, 572, 500, 224));
        quickTitle = new QLabel(quickPanel);
        quickTitle->setObjectName("quickTitle");
        quickTitle->setGeometry(QRect(20, 14, 300, 22));
        btnQuickNew = new QPushButton(quickPanel);
        btnQuickNew->setObjectName("btnQuickNew");
        btnQuickNew->setGeometry(QRect(20, 52, 460, 44));
        QIcon icon8;
        icon8.addFile(QString::fromUtf8(":/icons/plus_teal.png"), QSize(), QIcon::Mode::Normal, QIcon::State::Off);
        btnQuickNew->setIcon(icon8);
        btnQuickNew->setIconSize(QSize(16, 16));
        btnQuickProduits = new QPushButton(quickPanel);
        btnQuickProduits->setObjectName("btnQuickProduits");
        btnQuickProduits->setGeometry(QRect(20, 104, 460, 44));
        QIcon icon9;
        icon9.addFile(QString::fromUtf8(":/icons/t_produits.png"), QSize(), QIcon::Mode::Normal, QIcon::State::Off);
        btnQuickProduits->setIcon(icon9);
        btnQuickProduits->setIconSize(QSize(16, 16));
        btnQuickExport = new QPushButton(quickPanel);
        btnQuickExport->setObjectName("btnQuickExport");
        btnQuickExport->setGeometry(QRect(20, 156, 460, 44));
        QIcon icon10;
        icon10.addFile(QString::fromUtf8(":/icons/download_teal.png"), QSize(), QIcon::Mode::Normal, QIcon::State::Off);
        btnQuickExport->setIcon(icon10);
        btnQuickExport->setIconSize(QSize(16, 16));
        activityPanel = new QFrame(centralwidget);
        activityPanel->setObjectName("activityPanel");
        activityPanel->setGeometry(QRect(730, 572, 526, 224));
        actTitle = new QLabel(activityPanel);
        actTitle->setObjectName("actTitle");
        actTitle->setGeometry(QRect(20, 14, 300, 22));
        adot0 = new QFrame(activityPanel);
        adot0->setObjectName("adot0");
        adot0->setGeometry(QRect(20, 60, 10, 10));
        adot0->setStyleSheet(QString::fromUtf8("QFrame#adot0{background:#087D82;border:none;border-radius:5px;}"));
        at0 = new QLabel(activityPanel);
        at0->setObjectName("at0");
        at0->setGeometry(QRect(40, 52, 340, 26));
        atm0 = new QLabel(activityPanel);
        atm0->setObjectName("atm0");
        atm0->setGeometry(QRect(386, 52, 120, 26));
        atm0->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        adot1 = new QFrame(activityPanel);
        adot1->setObjectName("adot1");
        adot1->setGeometry(QRect(20, 100, 10, 10));
        adot1->setStyleSheet(QString::fromUtf8("QFrame#adot1{background:#FF751F;border:none;border-radius:5px;}"));
        at1 = new QLabel(activityPanel);
        at1->setObjectName("at1");
        at1->setGeometry(QRect(40, 92, 340, 26));
        atm1 = new QLabel(activityPanel);
        atm1->setObjectName("atm1");
        atm1->setGeometry(QRect(386, 92, 120, 26));
        atm1->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        adot2 = new QFrame(activityPanel);
        adot2->setObjectName("adot2");
        adot2->setGeometry(QRect(20, 140, 10, 10));
        adot2->setStyleSheet(QString::fromUtf8("QFrame#adot2{background:#15999A;border:none;border-radius:5px;}"));
        at2 = new QLabel(activityPanel);
        at2->setObjectName("at2");
        at2->setGeometry(QRect(40, 132, 340, 26));
        atm2 = new QLabel(activityPanel);
        atm2->setObjectName("atm2");
        atm2->setGeometry(QRect(386, 132, 120, 26));
        atm2->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        adot3 = new QFrame(activityPanel);
        adot3->setObjectName("adot3");
        adot3->setGeometry(QRect(20, 180, 10, 10));
        adot3->setStyleSheet(QString::fromUtf8("QFrame#adot3{background:#087D82;border:none;border-radius:5px;}"));
        at3 = new QLabel(activityPanel);
        at3->setObjectName("at3");
        at3->setGeometry(QRect(40, 172, 340, 26));
        atm3 = new QLabel(activityPanel);
        atm3->setObjectName("atm3");
        atm3->setGeometry(QRect(386, 172, 120, 26));
        atm3->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        Accueil->setCentralWidget(centralwidget);

        retranslateUi(Accueil);

        QMetaObject::connectSlotsByName(Accueil);
    } // setupUi

    void retranslateUi(QMainWindow *Accueil)
    {
        Accueil->setWindowTitle(QCoreApplication::translate("Accueil", "Dar el san3aa - Accueil", nullptr));
        btnAccueil->setText(QCoreApplication::translate("Accueil", "  Accueil", nullptr));
        btnAccueil->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "side", nullptr)));
        btnEmployes->setText(QCoreApplication::translate("Accueil", "  Employ\303\251s", nullptr));
        btnEmployes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "side", nullptr)));
        btnProduits->setText(QCoreApplication::translate("Accueil", "  Produits", nullptr));
        btnProduits->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "side", nullptr)));
        btnCommandes->setText(QCoreApplication::translate("Accueil", "  Commandes", nullptr));
        btnCommandes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "side", nullptr)));
        btnClients->setText(QCoreApplication::translate("Accueil", "  Clients", nullptr));
        btnClients->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "side", nullptr)));
        btnFournisseurs->setText(QCoreApplication::translate("Accueil", "  Fournisseurs", nullptr));
        btnFournisseurs->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "side", nullptr)));
        btnEquipements->setText(QCoreApplication::translate("Accueil", "  \303\211quipements", nullptr));
        btnEquipements->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "side", nullptr)));
        topSearch->setPlaceholderText(QCoreApplication::translate("Accueil", "Rechercher dans l'application...", nullptr));
        badgeNotif->setText(QCoreApplication::translate("Accueil", "3", nullptr));
        labelNomCompte->setText(QCoreApplication::translate("Accueil", "Admin", nullptr));
        labelStatutCompte->setText(QCoreApplication::translate("Accueil", "\342\227\217 Connect\303\251", nullptr));
        title->setText(QCoreApplication::translate("Accueil", "Bonjour !", nullptr));
        title->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "h1", nullptr)));
        subtitle->setText(QCoreApplication::translate("Accueil", "Voici un aper\303\247u de votre atelier Dar el san3aa", nullptr));
        subtitle->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "sub", nullptr)));
        quote->setText(QCoreApplication::translate("Accueil", "Chaque fil, chaque point, chaque d\303\251tail\n"
"compte pour votre r\303\251ussite.", nullptr));
        quote->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "quote", nullptr)));
        kpiEmployes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "glass", nullptr)));
        kt_Employes->setText(QCoreApplication::translate("Accueil", "Total employ\303\251s", nullptr));
        kt_Employes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "kTitle", nullptr)));
        kv_Employes->setText(QCoreApplication::translate("Accueil", "24", nullptr));
        kv_Employes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "kVal", nullptr)));
        ks_Employes->setText(QCoreApplication::translate("Accueil", "\342\226\262 2 ce mois", nullptr));
        ks_Employes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "kSub", nullptr)));
        kpiProduits->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "glass", nullptr)));
        kt_Produits->setText(QCoreApplication::translate("Accueil", "Produits", nullptr));
        kt_Produits->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "kTitle", nullptr)));
        kv_Produits->setText(QCoreApplication::translate("Accueil", "128", nullptr));
        kv_Produits->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "kVal", nullptr)));
        ks_Produits->setText(QCoreApplication::translate("Accueil", "\342\226\262 12 nouveaut\303\251s", nullptr));
        ks_Produits->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "kSub", nullptr)));
        kpiCommandes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "glass", nullptr)));
        kt_Commandes->setText(QCoreApplication::translate("Accueil", "Commandes", nullptr));
        kt_Commandes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "kTitle", nullptr)));
        kv_Commandes->setText(QCoreApplication::translate("Accueil", "48", nullptr));
        kv_Commandes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "kVal", nullptr)));
        ks_Commandes->setText(QCoreApplication::translate("Accueil", "\342\227\217 10 en pr\303\251paration", nullptr));
        ks_Commandes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "kSub", nullptr)));
        kpiCA->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "glass", nullptr)));
        ic_CA->setText(QCoreApplication::translate("Accueil", "DT", nullptr));
        kt_CA->setText(QCoreApplication::translate("Accueil", "Chiffre d'affaires", nullptr));
        kt_CA->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "kTitle", nullptr)));
        kv_CA->setText(QCoreApplication::translate("Accueil", "28 770 DT", nullptr));
        kv_CA->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "kVal", nullptr)));
        ks_CA->setText(QCoreApplication::translate("Accueil", "\342\226\262 12 % ce mois", nullptr));
        ks_CA->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "kSub", nullptr)));
        sec_modules->setText(QCoreApplication::translate("Accueil", "Acc\303\250s aux modules", nullptr));
        sec_modules->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "h2", nullptr)));
        cardEmployes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "glass", nullptr)));
        mt_Employes->setText(QCoreApplication::translate("Accueil", "Employ\303\251s", nullptr));
        mt_Employes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "modTitle", nullptr)));
        md_Employes->setText(QCoreApplication::translate("Accueil", "\303\211quipe, postes et planning", nullptr));
        md_Employes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "modDesc", nullptr)));
        mc_Employes->setText(QCoreApplication::translate("Accueil", "\342\200\272", nullptr));
        mc_Employes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "chev", nullptr)));
        modEmployes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "mod", nullptr)));
#if QT_CONFIG(tooltip)
        modEmployes->setToolTip(QCoreApplication::translate("Accueil", "Ouvrir Employ\303\251s", nullptr));
#endif // QT_CONFIG(tooltip)
        cardProduits->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "glass", nullptr)));
        mt_Produits->setText(QCoreApplication::translate("Accueil", "Produits", nullptr));
        mt_Produits->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "modTitle", nullptr)));
        md_Produits->setText(QCoreApplication::translate("Accueil", "Catalogue et niveaux de stock", nullptr));
        md_Produits->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "modDesc", nullptr)));
        mc_Produits->setText(QCoreApplication::translate("Accueil", "\342\200\272", nullptr));
        mc_Produits->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "chev", nullptr)));
        modProduits->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "mod", nullptr)));
#if QT_CONFIG(tooltip)
        modProduits->setToolTip(QCoreApplication::translate("Accueil", "Ouvrir Produits", nullptr));
#endif // QT_CONFIG(tooltip)
        cardCommandes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "glass", nullptr)));
        mt_Commandes->setText(QCoreApplication::translate("Accueil", "Commandes", nullptr));
        mt_Commandes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "modTitle", nullptr)));
        md_Commandes->setText(QCoreApplication::translate("Accueil", "Suivi et statut des commandes", nullptr));
        md_Commandes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "modDesc", nullptr)));
        mc_Commandes->setText(QCoreApplication::translate("Accueil", "\342\200\272", nullptr));
        mc_Commandes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "chev", nullptr)));
        modCommandes->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "mod", nullptr)));
#if QT_CONFIG(tooltip)
        modCommandes->setToolTip(QCoreApplication::translate("Accueil", "Ouvrir Commandes", nullptr));
#endif // QT_CONFIG(tooltip)
        cardClients->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "glass", nullptr)));
        mt_Clients->setText(QCoreApplication::translate("Accueil", "Clients", nullptr));
        mt_Clients->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "modTitle", nullptr)));
        md_Clients->setText(QCoreApplication::translate("Accueil", "Fiches et historique clients", nullptr));
        md_Clients->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "modDesc", nullptr)));
        mc_Clients->setText(QCoreApplication::translate("Accueil", "\342\200\272", nullptr));
        mc_Clients->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "chev", nullptr)));
        modClients->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "mod", nullptr)));
#if QT_CONFIG(tooltip)
        modClients->setToolTip(QCoreApplication::translate("Accueil", "Ouvrir Clients", nullptr));
#endif // QT_CONFIG(tooltip)
        cardFournisseurs->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "glass", nullptr)));
        mt_Fournisseurs->setText(QCoreApplication::translate("Accueil", "Fournisseurs", nullptr));
        mt_Fournisseurs->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "modTitle", nullptr)));
        md_Fournisseurs->setText(QCoreApplication::translate("Accueil", "Partenaires et approvisionnement", nullptr));
        md_Fournisseurs->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "modDesc", nullptr)));
        mc_Fournisseurs->setText(QCoreApplication::translate("Accueil", "\342\200\272", nullptr));
        mc_Fournisseurs->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "chev", nullptr)));
        modFournisseurs->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "mod", nullptr)));
#if QT_CONFIG(tooltip)
        modFournisseurs->setToolTip(QCoreApplication::translate("Accueil", "Ouvrir Fournisseurs", nullptr));
#endif // QT_CONFIG(tooltip)
        cardEquipements->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "glass", nullptr)));
        mt_Equipements->setText(QCoreApplication::translate("Accueil", "\303\211quipements", nullptr));
        mt_Equipements->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "modTitle", nullptr)));
        md_Equipements->setText(QCoreApplication::translate("Accueil", "Machines et maintenance", nullptr));
        md_Equipements->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "modDesc", nullptr)));
        mc_Equipements->setText(QCoreApplication::translate("Accueil", "\342\200\272", nullptr));
        mc_Equipements->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "chev", nullptr)));
        modEquipements->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "mod", nullptr)));
#if QT_CONFIG(tooltip)
        modEquipements->setToolTip(QCoreApplication::translate("Accueil", "Ouvrir \303\211quipements", nullptr));
#endif // QT_CONFIG(tooltip)
        quickPanel->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "glass", nullptr)));
        quickTitle->setText(QCoreApplication::translate("Accueil", "Acc\303\250s rapide", nullptr));
        quickTitle->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "h2", nullptr)));
        btnQuickNew->setText(QCoreApplication::translate("Accueil", "  Nouvelle commande", nullptr));
        btnQuickNew->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "quickRow", nullptr)));
        btnQuickProduits->setText(QCoreApplication::translate("Accueil", "  Consulter le stock", nullptr));
        btnQuickProduits->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "quickRow", nullptr)));
        btnQuickExport->setText(QCoreApplication::translate("Accueil", "  Exporter le rapport (PDF/Excel)", nullptr));
        btnQuickExport->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "quickRow", nullptr)));
        activityPanel->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "glass", nullptr)));
        actTitle->setText(QCoreApplication::translate("Accueil", "Activit\303\251 r\303\251cente", nullptr));
        actTitle->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "h2", nullptr)));
        at0->setText(QCoreApplication::translate("Accueil", "CMD-001 livr\303\251e \342\200\224 Amina Ben Ali", nullptr));
        at0->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "actText", nullptr)));
        atm0->setText(QCoreApplication::translate("Accueil", "Il y a 12 min", nullptr));
        atm0->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "actTime", nullptr)));
        at1->setText(QCoreApplication::translate("Accueil", "Stock faible : tissu lin beige", nullptr));
        at1->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "actText", nullptr)));
        atm1->setText(QCoreApplication::translate("Accueil", "Il y a 1 h", nullptr));
        atm1->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "actTime", nullptr)));
        at2->setText(QCoreApplication::translate("Accueil", "CMD-003 en pr\303\251paration \342\200\224 Ines Mbarek", nullptr));
        at2->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "actText", nullptr)));
        atm2->setText(QCoreApplication::translate("Accueil", "Il y a 3 h", nullptr));
        atm2->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "actTime", nullptr)));
        at3->setText(QCoreApplication::translate("Accueil", "CMD-004 en livraison \342\200\224 Hichem Jouini", nullptr));
        at3->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "actText", nullptr)));
        atm3->setText(QCoreApplication::translate("Accueil", "Hier", nullptr));
        atm3->setProperty("class", QVariant(QCoreApplication::translate("Accueil", "actTime", nullptr)));
    } // retranslateUi

};

namespace Ui {
    class Accueil: public Ui_Accueil {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_ACCEUIL_H
