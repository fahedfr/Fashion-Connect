/********************************************************************************
** Form generated from reading UI file 'produitswindow.ui'
**
** Created by: Qt User Interface Compiler version 6.7.3
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_PRODUITSWINDOW_H
#define UI_PRODUITSWINDOW_H

#include <QtCore/QVariant>
#include <QtGui/QIcon>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFrame>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_ProduitsWindow
{
public:
    QWidget *centralwidget;
    QLabel *fondPage;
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
    QLabel *title;
    QLabel *subtitle;
    QPushButton *btnPdf;
    QPushButton *btnAjouter;
    QPushButton *chip1;
    QPushButton *chip2;
    QPushButton *chip3;
    QPushButton *chip4;
    QPushButton *chip5;
    QComboBox *comboMatiere;
    QComboBox *comboTaille;
    QComboBox *comboTri;
    QLabel *groupe1;
    QLabel *groupe2;
    QLabel *compteur;
    QFrame *card1;
    QLabel *tile1;
    QLabel *badgeSaison1;
    QLabel *nom1;
    QLabel *dot1;
    QLabel *detail1;
    QLabel *ventes1;
    QPushButton *btnEssayer1;
    QPushButton *btnModif1;
    QPushButton *btnSuppr1;
    QFrame *card2;
    QLabel *tile2;
    QLabel *badgeSaison2;
    QLabel *nom2;
    QLabel *dot2;
    QLabel *detail2;
    QLabel *ventes2;
    QPushButton *btnEssayer2;
    QPushButton *btnModif2;
    QPushButton *btnSuppr2;
    QFrame *card3;
    QLabel *tile3;
    QLabel *badgeSaison3;
    QLabel *badgeTendance3;
    QLabel *nom3;
    QLabel *dot3;
    QLabel *detail3;
    QLabel *ventes3;
    QPushButton *btnEssayer3;
    QPushButton *btnModif3;
    QPushButton *btnSuppr3;
    QFrame *card4;
    QLabel *tile4;
    QLabel *badgeSaison4;
    QLabel *nom4;
    QLabel *dot4;
    QLabel *detail4;
    QLabel *ventes4;
    QPushButton *btnEssayer4;
    QPushButton *btnModif4;
    QPushButton *btnSuppr4;
    QFrame *card5;
    QLabel *tile5;
    QLabel *badgeSaison5;
    QLabel *nom5;
    QLabel *dot5;
    QLabel *detail5;
    QLabel *ventes5;
    QPushButton *btnEssayer5;
    QPushButton *btnModif5;
    QPushButton *btnSuppr5;
    QFrame *panneau;
    QLabel *trendTitre;
    QLabel *trendSous;
    QLabel *trendSection68;
    QLabel *trendNom1;
    QLabel *trendVal1;
    QProgressBar *trendBar1;
    QLabel *trendNom2;
    QLabel *trendVal2;
    QProgressBar *trendBar2;
    QLabel *trendNom3;
    QLabel *trendVal3;
    QProgressBar *trendBar3;
    QLabel *trendNom4;
    QLabel *trendVal4;
    QProgressBar *trendBar4;
    QLabel *trendNom5;
    QLabel *trendVal5;
    QProgressBar *trendBar5;
    QLabel *trendSection276;
    QLabel *trendNom6;
    QLabel *trendVal6;
    QProgressBar *trendBar6;
    QLabel *trendNom7;
    QLabel *trendVal7;
    QProgressBar *trendBar7;
    QLabel *trendNom8;
    QLabel *trendVal8;
    QProgressBar *trendBar8;
    QLabel *trendSection412;
    QLabel *trendNom9;
    QLabel *trendVal9;
    QProgressBar *trendBar9;
    QLabel *trendNom10;
    QLabel *trendVal10;
    QProgressBar *trendBar10;
    QLabel *trendNom11;
    QLabel *trendVal11;
    QProgressBar *trendBar11;

    void setupUi(QMainWindow *ProduitsWindow)
    {
        if (ProduitsWindow->objectName().isEmpty())
            ProduitsWindow->setObjectName("ProduitsWindow");
        ProduitsWindow->resize(1280, 820);
        ProduitsWindow->setStyleSheet(QString::fromUtf8("QMainWindow { background-color:#FFFFFF; }"));
        centralwidget = new QWidget(ProduitsWindow);
        centralwidget->setObjectName("centralwidget");
        centralwidget->setStyleSheet(QString::fromUtf8("\n"
"QWidget#centralwidget { background-color:#FFFFFF; font-family:\"Segoe UI\"; color:#164F55; }\n"
"QFrame#sidebar { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #0A6770,stop:1 #138A91); border:none; }\n"
"QLabel#vague, QLabel#logoLabel { background:transparent; }\n"
"QLabel#logoSubText { color:#D6EEEE; font-size:10px; background:transparent; }\n"
"QPushButton#btnAccueil, QPushButton#btnEmployes, QPushButton#btnProduits, QPushButton#btnCommandes, QPushButton#btnClients, QPushButton#btnFournisseurs, QPushButton#btnEquipements { background:transparent; color:white; border:none; border-radius:8px; text-align:left; padding-left:14px; font-size:14px; }\n"
"QPushButton#btnAccueil:hover, QPushButton#btnEmployes:hover, QPushButton#btnProduits:hover, QPushButton#btnCommandes:hover, QPushButton#btnClients:hover, QPushButton#btnFournisseurs:hover, QPushButton#btnEquipements:hover { background:#087D82; }\n"
"QPushButton#btnAccueil:checked, QPushButton#btnEmployes:checked, QPushButton#btnProduits:checked, QPushB"
                        "utton#btnCommandes:checked, QPushButton#btnClients:checked, QPushButton#btnFournisseurs:checked, QPushButton#btnEquipements:checked { background:#15999A; border-left:4px solid #FF751F; }\n"
"QFrame#topBar { background-color:#FFFFFF; border:none; border-bottom:1px solid #D8EEEE; }\n"
"QLineEdit#topSearch { background:#F1F9FA; border:1px solid #D6ECEE; border-radius:18px; padding-left:15px; color:#49757A; }\n"
"QPushButton#btnNotifications { background:#F1F9FA; border:none; border-radius:22px; }\n"
"QLabel#badgeNotif { background:#FF751F; color:white; border-radius:9px; font-size:10px; font-weight:bold; }\n"
"QFrame#profilFrame { background:#F1F9FA; border:1px solid #D6ECEE; border-radius:22px; }\n"
"QLabel#iconCompte { background:transparent; }\n"
"QLabel#labelNomCompte { background:transparent; color:#164F55; font-size:13px; font-weight:bold; }\n"
"QLabel#labelStatutCompte { background:transparent; color:#2E9E6B; font-size:10px; }\n"
"QLabel#title { color:#006B70; font-size:27px; font-weight:bold; }\n"
"QLabel"
                        "#subtitle { color:#4F7478; font-size:13px; }\n"
"QPushButton#btnAjouter { background:#006B70; color:white; border:none; border-radius:8px; font-weight:bold; }\n"
"QPushButton#btnPdf { background:white; color:#19767B; border:1px solid #BFE0E0; border-radius:8px; font-weight:bold; }\n"
"QPushButton#chip1, QPushButton#chip2, QPushButton#chip3, QPushButton#chip4, QPushButton#chip5 { background:white; border:1px solid #D6E9EB; border-radius:17px; color:#386A70; font-size:12px; font-weight:bold; }\n"
"QPushButton#chip1:checked, QPushButton#chip2:checked, QPushButton#chip3:checked, QPushButton#chip4:checked, QPushButton#chip5:checked { background:#006B70; color:white; border-color:#006B70; }\n"
"QComboBox#comboMatiere, QComboBox#comboTaille, QComboBox#comboTri { background:white; border:1px solid #D6E9EB; border-radius:8px; padding-left:8px; color:#386A70; }\n"
"QLabel#groupe1, QLabel#groupe2 { background:transparent; }\n"
"QLabel#compteur { color:#5F8084; font-size:12px; background:transparent; }\n"
"QFrame#card1, Q"
                        "Frame#card2, QFrame#card3, QFrame#card4, QFrame#card5 { background:white; border:1px solid #DCEEEF; border-radius:12px; }\n"
"QLabel#nom1, QLabel#nom2, QLabel#nom3, QLabel#nom4, QLabel#nom5 { font-size:14px; font-weight:bold; color:#164F55; background:transparent; }\n"
"QLabel#detail1, QLabel#detail2, QLabel#detail3, QLabel#detail4, QLabel#detail5 { font-size:12px; color:#456; background:transparent; }\n"
"QLabel#ventes1, QLabel#ventes2, QLabel#ventes3, QLabel#ventes4, QLabel#ventes5 { font-size:11px; color:#6D9297; background:transparent; }\n"
"QPushButton#btnEssayer1, QPushButton#btnEssayer2, QPushButton#btnEssayer3, QPushButton#btnEssayer4, QPushButton#btnEssayer5 { background:#E7F8F7; color:#006B70; border:none; border-radius:7px; font-size:12px; font-weight:bold; }\n"
"QPushButton#btnModif1, QPushButton#btnModif2, QPushButton#btnModif3, QPushButton#btnModif4, QPushButton#btnModif5 { background:transparent; border:none; color:#19767B; font-size:17px; }\n"
"QPushButton#btnSuppr1, QPushButton#btnSuppr2, QPus"
                        "hButton#btnSuppr3, QPushButton#btnSuppr4, QPushButton#btnSuppr5 { background:transparent; border:none; color:#D63B3B; font-size:15px; font-weight:bold; }\n"
"QLabel#badgeTendance3 { background:#FF751F; color:white; border-radius:11px; font-size:11px; font-weight:bold; }\n"
"QLabel#badgeSaison1 { background:rgba(255,255,255,0.88); color:#B5501A; border-radius:11px; font-size:11px; font-weight:bold; }\n"
"QLabel#tile1 { background:#FFE6D5; border-top-left-radius:11px; border-top-right-radius:11px; }\n"
"QLabel#dot1 { background:#2E9E5B; border:1px solid #C8D8DA; border-radius:6px; }\n"
"QLabel#badgeSaison2 { background:rgba(255,255,255,0.88); color:#B5501A; border-radius:11px; font-size:11px; font-weight:bold; }\n"
"QLabel#tile2 { background:#FFE6D5; border-top-left-radius:11px; border-top-right-radius:11px; }\n"
"QLabel#dot2 { background:#7C8087; border:1px solid #C8D8DA; border-radius:6px; }\n"
"QLabel#badgeSaison3 { background:rgba(255,255,255,0.88); color:#A66A00; border-radius:11px; font-size:11px; font-wei"
                        "ght:bold; }\n"
"QLabel#tile3 { background:#FFF1CC; border-top-left-radius:11px; border-top-right-radius:11px; }\n"
"QLabel#dot3 { background:#FFFFFF; border:1px solid #C8D8DA; border-radius:6px; }\n"
"QLabel#badgeSaison4 { background:rgba(255,255,255,0.88); color:#A66A00; border-radius:11px; font-size:11px; font-weight:bold; }\n"
"QLabel#tile4 { background:#FFF1CC; border-top-left-radius:11px; border-top-right-radius:11px; }\n"
"QLabel#dot4 { background:#F58A2E; border:1px solid #C8D8DA; border-radius:6px; }\n"
"QLabel#badgeSaison5 { background:rgba(255,255,255,0.88); color:#A66A00; border-radius:11px; font-size:11px; font-weight:bold; }\n"
"QLabel#tile5 { background:#FFF1CC; border-top-left-radius:11px; border-top-right-radius:11px; }\n"
"QLabel#dot5 { background:#1BB5B0; border:1px solid #C8D8DA; border-radius:6px; }\n"
"QFrame#panneau { background:white; border:1px solid #DCEEEF; border-radius:12px; }\n"
"QLabel#trendTitre { font-size:16px; font-weight:bold; color:#006B70; background:transparent; }\n"
"QLab"
                        "el#trendSous { font-size:11px; color:#9AB4B7; background:transparent; }\n"
"QLabel#trendNom1 { font-size:12px; color:#164F55; background:transparent; }\n"
"QLabel#trendVal1 { font-size:11px; color:#6D9297; background:transparent; }\n"
"QProgressBar#trendBar1 { border:none; background:#EAF7F8; border-radius:3px; }\n"
"QProgressBar#trendBar1::chunk { background:#15999A; border-radius:3px; }\n"
"QLabel#trendNom2 { font-size:12px; color:#164F55; background:transparent; }\n"
"QLabel#trendVal2 { font-size:11px; color:#6D9297; background:transparent; }\n"
"QProgressBar#trendBar2 { border:none; background:#EAF7F8; border-radius:3px; }\n"
"QProgressBar#trendBar2::chunk { background:#15999A; border-radius:3px; }\n"
"QLabel#trendNom3 { font-size:12px; color:#164F55; background:transparent; }\n"
"QLabel#trendVal3 { font-size:11px; color:#6D9297; background:transparent; }\n"
"QProgressBar#trendBar3 { border:none; background:#EAF7F8; border-radius:3px; }\n"
"QProgressBar#trendBar3::chunk { background:#15999A; border-radius:"
                        "3px; }\n"
"QLabel#trendNom4 { font-size:12px; color:#164F55; background:transparent; }\n"
"QLabel#trendVal4 { font-size:11px; color:#6D9297; background:transparent; }\n"
"QProgressBar#trendBar4 { border:none; background:#EAF7F8; border-radius:3px; }\n"
"QProgressBar#trendBar4::chunk { background:#15999A; border-radius:3px; }\n"
"QLabel#trendNom5 { font-size:12px; color:#164F55; background:transparent; }\n"
"QLabel#trendVal5 { font-size:11px; color:#6D9297; background:transparent; }\n"
"QProgressBar#trendBar5 { border:none; background:#EAF7F8; border-radius:3px; }\n"
"QProgressBar#trendBar5::chunk { background:#15999A; border-radius:3px; }\n"
"QLabel#trendNom6 { font-size:12px; color:#164F55; background:transparent; }\n"
"QLabel#trendVal6 { font-size:11px; color:#6D9297; background:transparent; }\n"
"QProgressBar#trendBar6 { border:none; background:#EAF7F8; border-radius:3px; }\n"
"QProgressBar#trendBar6::chunk { background:#15999A; border-radius:3px; }\n"
"QLabel#trendNom7 { font-size:12px; color:#164F55; back"
                        "ground:transparent; }\n"
"QLabel#trendVal7 { font-size:11px; color:#6D9297; background:transparent; }\n"
"QProgressBar#trendBar7 { border:none; background:#EAF7F8; border-radius:3px; }\n"
"QProgressBar#trendBar7::chunk { background:#15999A; border-radius:3px; }\n"
"QLabel#trendNom8 { font-size:12px; color:#164F55; background:transparent; }\n"
"QLabel#trendVal8 { font-size:11px; color:#6D9297; background:transparent; }\n"
"QProgressBar#trendBar8 { border:none; background:#EAF7F8; border-radius:3px; }\n"
"QProgressBar#trendBar8::chunk { background:#15999A; border-radius:3px; }\n"
"QLabel#trendNom9 { font-size:12px; color:#164F55; background:transparent; }\n"
"QLabel#trendVal9 { font-size:11px; color:#6D9297; background:transparent; }\n"
"QProgressBar#trendBar9 { border:none; background:#EAF7F8; border-radius:3px; }\n"
"QProgressBar#trendBar9::chunk { background:#15999A; border-radius:3px; }\n"
"QLabel#trendNom10 { font-size:12px; color:#164F55; background:transparent; }\n"
"QLabel#trendVal10 { font-size:11px; co"
                        "lor:#6D9297; background:transparent; }\n"
"QProgressBar#trendBar10 { border:none; background:#EAF7F8; border-radius:3px; }\n"
"QProgressBar#trendBar10::chunk { background:#15999A; border-radius:3px; }\n"
"QLabel#trendNom11 { font-size:12px; color:#164F55; background:transparent; }\n"
"QLabel#trendVal11 { font-size:11px; color:#6D9297; background:transparent; }\n"
"QProgressBar#trendBar11 { border:none; background:#EAF7F8; border-radius:3px; }\n"
"QProgressBar#trendBar11::chunk { background:#15999A; border-radius:3px; }\n"
"QLabel#trendSection68 { font-size:12px; font-weight:bold; color:#006B70; background:transparent; }\n"
"QLabel#trendSection276 { font-size:12px; font-weight:bold; color:#006B70; background:transparent; }\n"
"QLabel#trendSection412 { font-size:12px; font-weight:bold; color:#006B70; background:transparent; }\n"
""));
        fondPage = new QLabel(centralwidget);
        fondPage->setObjectName("fondPage");
        fondPage->setGeometry(QRect(190, 58, 1090, 762));
        fondPage->setPixmap(QPixmap(QString::fromUtf8(":/images/fond.png")));
        fondPage->setScaledContents(true);
        sidebar = new QFrame(centralwidget);
        sidebar->setObjectName("sidebar");
        sidebar->setGeometry(QRect(0, 0, 190, 820));
        sidebar->setStyleSheet(QString::fromUtf8("QFrame#sidebar{background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #075F68,stop:1 #0D8389);border:none;} QPushButton[class=\"side\"]{background:transparent;color:white;border:none;border-radius:8px;text-align:left;padding-left:14px;font-size:14px;} QPushButton[class=\"side\"]:hover{background:#087D82;} QPushButton[class=\"side\"]:checked{background:#15999A;border-left:4px solid #FF751F;}"));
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
        btnCommandes->setChecked(true);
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
        icon7.addFile(QString::fromUtf8(":/images/notification.png"), QSize(), QIcon::Mode::Normal, QIcon::State::Off);
        btnNotifications->setIcon(icon7);
        btnNotifications->setIconSize(QSize(24, 24));
        badgeNotif = new QLabel(topBar);
        badgeNotif->setObjectName("badgeNotif");
        badgeNotif->setGeometry(QRect(841, 5, 18, 18));
        badgeNotif->setAlignment(Qt::AlignmentFlag::AlignCenter);
        profilFrame = new QFrame(topBar);
        profilFrame->setObjectName("profilFrame");
        profilFrame->setGeometry(QRect(873, 7, 195, 44));
        iconCompte = new QLabel(profilFrame);
        iconCompte->setObjectName("iconCompte");
        iconCompte->setGeometry(QRect(8, 5, 34, 34));
        iconCompte->setPixmap(QPixmap(QString::fromUtf8(":/images/compte_teal.png")));
        iconCompte->setScaledContents(true);
        labelNomCompte = new QLabel(profilFrame);
        labelNomCompte->setObjectName("labelNomCompte");
        labelNomCompte->setGeometry(QRect(52, 5, 135, 20));
        labelStatutCompte = new QLabel(profilFrame);
        labelStatutCompte->setObjectName("labelStatutCompte");
        labelStatutCompte->setGeometry(QRect(52, 23, 135, 16));
        title = new QLabel(centralwidget);
        title->setObjectName("title");
        title->setGeometry(QRect(214, 72, 600, 42));
        subtitle = new QLabel(centralwidget);
        subtitle->setObjectName("subtitle");
        subtitle->setGeometry(QRect(216, 116, 700, 22));
        btnPdf = new QPushButton(centralwidget);
        btnPdf->setObjectName("btnPdf");
        btnPdf->setGeometry(QRect(846, 76, 230, 38));
        btnAjouter = new QPushButton(centralwidget);
        btnAjouter->setObjectName("btnAjouter");
        btnAjouter->setGeometry(QRect(1088, 76, 168, 38));
        chip1 = new QPushButton(centralwidget);
        chip1->setObjectName("chip1");
        chip1->setGeometry(QRect(214, 158, 100, 34));
        chip1->setCheckable(true);
        chip1->setChecked(true);
        chip2 = new QPushButton(centralwidget);
        chip2->setObjectName("chip2");
        chip2->setGeometry(QRect(322, 158, 120, 34));
        chip2->setCheckable(true);
        chip3 = new QPushButton(centralwidget);
        chip3->setObjectName("chip3");
        chip3->setGeometry(QRect(450, 158, 86, 34));
        chip3->setCheckable(true);
        chip4 = new QPushButton(centralwidget);
        chip4->setObjectName("chip4");
        chip4->setGeometry(QRect(544, 158, 116, 34));
        chip4->setCheckable(true);
        chip5 = new QPushButton(centralwidget);
        chip5->setObjectName("chip5");
        chip5->setGeometry(QRect(668, 158, 96, 34));
        chip5->setCheckable(true);
        comboMatiere = new QComboBox(centralwidget);
        comboMatiere->addItem(QString());
        comboMatiere->addItem(QString());
        comboMatiere->addItem(QString());
        comboMatiere->addItem(QString());
        comboMatiere->addItem(QString());
        comboMatiere->setObjectName("comboMatiere");
        comboMatiere->setGeometry(QRect(806, 156, 130, 36));
        comboTaille = new QComboBox(centralwidget);
        comboTaille->addItem(QString());
        comboTaille->addItem(QString());
        comboTaille->addItem(QString());
        comboTaille->addItem(QString());
        comboTaille->addItem(QString());
        comboTaille->addItem(QString());
        comboTaille->addItem(QString());
        comboTaille->setObjectName("comboTaille");
        comboTaille->setGeometry(QRect(946, 156, 130, 36));
        comboTri = new QComboBox(centralwidget);
        comboTri->addItem(QString());
        comboTri->addItem(QString());
        comboTri->addItem(QString());
        comboTri->setObjectName("comboTri");
        comboTri->setGeometry(QRect(1086, 156, 170, 36));
        groupe1 = new QLabel(centralwidget);
        groupe1->setObjectName("groupe1");
        groupe1->setGeometry(QRect(214, 206, 500, 26));
        groupe1->setTextFormat(Qt::TextFormat::RichText);
        groupe2 = new QLabel(centralwidget);
        groupe2->setObjectName("groupe2");
        groupe2->setGeometry(QRect(214, 486, 500, 26));
        groupe2->setTextFormat(Qt::TextFormat::RichText);
        compteur = new QLabel(centralwidget);
        compteur->setObjectName("compteur");
        compteur->setGeometry(QRect(214, 778, 300, 20));
        card1 = new QFrame(centralwidget);
        card1->setObjectName("card1");
        card1->setGeometry(QRect(214, 238, 226, 236));
        tile1 = new QLabel(card1);
        tile1->setObjectName("tile1");
        tile1->setGeometry(QRect(1, 1, 224, 100));
        tile1->setPixmap(QPixmap(QString::fromUtf8(":/images/tile_pantalon.png")));
        tile1->setScaledContents(true);
        badgeSaison1 = new QLabel(card1);
        badgeSaison1->setObjectName("badgeSaison1");
        badgeSaison1->setGeometry(QRect(10, 10, 78, 22));
        badgeSaison1->setAlignment(Qt::AlignmentFlag::AlignCenter);
        nom1 = new QLabel(card1);
        nom1->setObjectName("nom1");
        nom1->setGeometry(QRect(12, 108, 205, 22));
        dot1 = new QLabel(card1);
        dot1->setObjectName("dot1");
        dot1->setGeometry(QRect(12, 139, 12, 12));
        detail1 = new QLabel(card1);
        detail1->setObjectName("detail1");
        detail1->setGeometry(QRect(30, 135, 185, 20));
        ventes1 = new QLabel(card1);
        ventes1->setObjectName("ventes1");
        ventes1->setGeometry(QRect(12, 158, 185, 18));
        btnEssayer1 = new QPushButton(card1);
        btnEssayer1->setObjectName("btnEssayer1");
        btnEssayer1->setGeometry(QRect(12, 190, 134, 30));
        btnModif1 = new QPushButton(card1);
        btnModif1->setObjectName("btnModif1");
        btnModif1->setGeometry(QRect(152, 190, 30, 30));
        btnSuppr1 = new QPushButton(card1);
        btnSuppr1->setObjectName("btnSuppr1");
        btnSuppr1->setGeometry(QRect(184, 190, 30, 30));
        card2 = new QFrame(centralwidget);
        card2->setObjectName("card2");
        card2->setGeometry(QRect(454, 238, 226, 236));
        tile2 = new QLabel(card2);
        tile2->setObjectName("tile2");
        tile2->setGeometry(QRect(1, 1, 224, 100));
        tile2->setPixmap(QPixmap(QString::fromUtf8(":/images/tile_pull.png")));
        tile2->setScaledContents(true);
        badgeSaison2 = new QLabel(card2);
        badgeSaison2->setObjectName("badgeSaison2");
        badgeSaison2->setGeometry(QRect(10, 10, 78, 22));
        badgeSaison2->setAlignment(Qt::AlignmentFlag::AlignCenter);
        nom2 = new QLabel(card2);
        nom2->setObjectName("nom2");
        nom2->setGeometry(QRect(12, 108, 205, 22));
        dot2 = new QLabel(card2);
        dot2->setObjectName("dot2");
        dot2->setGeometry(QRect(12, 139, 12, 12));
        detail2 = new QLabel(card2);
        detail2->setObjectName("detail2");
        detail2->setGeometry(QRect(30, 135, 185, 20));
        ventes2 = new QLabel(card2);
        ventes2->setObjectName("ventes2");
        ventes2->setGeometry(QRect(12, 158, 185, 18));
        btnEssayer2 = new QPushButton(card2);
        btnEssayer2->setObjectName("btnEssayer2");
        btnEssayer2->setGeometry(QRect(12, 190, 134, 30));
        btnModif2 = new QPushButton(card2);
        btnModif2->setObjectName("btnModif2");
        btnModif2->setGeometry(QRect(152, 190, 30, 30));
        btnSuppr2 = new QPushButton(card2);
        btnSuppr2->setObjectName("btnSuppr2");
        btnSuppr2->setGeometry(QRect(184, 190, 30, 30));
        card3 = new QFrame(centralwidget);
        card3->setObjectName("card3");
        card3->setGeometry(QRect(214, 518, 226, 236));
        tile3 = new QLabel(card3);
        tile3->setObjectName("tile3");
        tile3->setGeometry(QRect(1, 1, 224, 100));
        tile3->setPixmap(QPixmap(QString::fromUtf8(":/images/tile_robe.png")));
        tile3->setScaledContents(true);
        badgeSaison3 = new QLabel(card3);
        badgeSaison3->setObjectName("badgeSaison3");
        badgeSaison3->setGeometry(QRect(10, 10, 78, 22));
        badgeSaison3->setAlignment(Qt::AlignmentFlag::AlignCenter);
        badgeTendance3 = new QLabel(card3);
        badgeTendance3->setObjectName("badgeTendance3");
        badgeTendance3->setGeometry(QRect(138, 10, 76, 22));
        badgeTendance3->setAlignment(Qt::AlignmentFlag::AlignCenter);
        nom3 = new QLabel(card3);
        nom3->setObjectName("nom3");
        nom3->setGeometry(QRect(12, 108, 205, 22));
        dot3 = new QLabel(card3);
        dot3->setObjectName("dot3");
        dot3->setGeometry(QRect(12, 139, 12, 12));
        detail3 = new QLabel(card3);
        detail3->setObjectName("detail3");
        detail3->setGeometry(QRect(30, 135, 185, 20));
        ventes3 = new QLabel(card3);
        ventes3->setObjectName("ventes3");
        ventes3->setGeometry(QRect(12, 158, 185, 18));
        btnEssayer3 = new QPushButton(card3);
        btnEssayer3->setObjectName("btnEssayer3");
        btnEssayer3->setGeometry(QRect(12, 190, 134, 30));
        btnModif3 = new QPushButton(card3);
        btnModif3->setObjectName("btnModif3");
        btnModif3->setGeometry(QRect(152, 190, 30, 30));
        btnSuppr3 = new QPushButton(card3);
        btnSuppr3->setObjectName("btnSuppr3");
        btnSuppr3->setGeometry(QRect(184, 190, 30, 30));
        card4 = new QFrame(centralwidget);
        card4->setObjectName("card4");
        card4->setGeometry(QRect(454, 518, 226, 236));
        tile4 = new QLabel(card4);
        tile4->setObjectName("tile4");
        tile4->setGeometry(QRect(1, 1, 224, 100));
        tile4->setPixmap(QPixmap(QString::fromUtf8(":/images/tile_jupe.png")));
        tile4->setScaledContents(true);
        badgeSaison4 = new QLabel(card4);
        badgeSaison4->setObjectName("badgeSaison4");
        badgeSaison4->setGeometry(QRect(10, 10, 78, 22));
        badgeSaison4->setAlignment(Qt::AlignmentFlag::AlignCenter);
        nom4 = new QLabel(card4);
        nom4->setObjectName("nom4");
        nom4->setGeometry(QRect(12, 108, 205, 22));
        dot4 = new QLabel(card4);
        dot4->setObjectName("dot4");
        dot4->setGeometry(QRect(12, 139, 12, 12));
        detail4 = new QLabel(card4);
        detail4->setObjectName("detail4");
        detail4->setGeometry(QRect(30, 135, 185, 20));
        ventes4 = new QLabel(card4);
        ventes4->setObjectName("ventes4");
        ventes4->setGeometry(QRect(12, 158, 185, 18));
        btnEssayer4 = new QPushButton(card4);
        btnEssayer4->setObjectName("btnEssayer4");
        btnEssayer4->setGeometry(QRect(12, 190, 134, 30));
        btnModif4 = new QPushButton(card4);
        btnModif4->setObjectName("btnModif4");
        btnModif4->setGeometry(QRect(152, 190, 30, 30));
        btnSuppr4 = new QPushButton(card4);
        btnSuppr4->setObjectName("btnSuppr4");
        btnSuppr4->setGeometry(QRect(184, 190, 30, 30));
        card5 = new QFrame(centralwidget);
        card5->setObjectName("card5");
        card5->setGeometry(QRect(694, 518, 226, 236));
        tile5 = new QLabel(card5);
        tile5->setObjectName("tile5");
        tile5->setGeometry(QRect(1, 1, 224, 100));
        tile5->setPixmap(QPixmap(QString::fromUtf8(":/images/tile_kaftan.png")));
        tile5->setScaledContents(true);
        badgeSaison5 = new QLabel(card5);
        badgeSaison5->setObjectName("badgeSaison5");
        badgeSaison5->setGeometry(QRect(10, 10, 78, 22));
        badgeSaison5->setAlignment(Qt::AlignmentFlag::AlignCenter);
        nom5 = new QLabel(card5);
        nom5->setObjectName("nom5");
        nom5->setGeometry(QRect(12, 108, 205, 22));
        dot5 = new QLabel(card5);
        dot5->setObjectName("dot5");
        dot5->setGeometry(QRect(12, 139, 12, 12));
        detail5 = new QLabel(card5);
        detail5->setObjectName("detail5");
        detail5->setGeometry(QRect(30, 135, 185, 20));
        ventes5 = new QLabel(card5);
        ventes5->setObjectName("ventes5");
        ventes5->setGeometry(QRect(12, 158, 185, 18));
        btnEssayer5 = new QPushButton(card5);
        btnEssayer5->setObjectName("btnEssayer5");
        btnEssayer5->setGeometry(QRect(12, 190, 134, 30));
        btnModif5 = new QPushButton(card5);
        btnModif5->setObjectName("btnModif5");
        btnModif5->setGeometry(QRect(152, 190, 30, 30));
        btnSuppr5 = new QPushButton(card5);
        btnSuppr5->setObjectName("btnSuppr5");
        btnSuppr5->setGeometry(QRect(184, 190, 30, 30));
        panneau = new QFrame(centralwidget);
        panneau->setObjectName("panneau");
        panneau->setGeometry(QRect(966, 206, 290, 566));
        trendTitre = new QLabel(panneau);
        trendTitre->setObjectName("trendTitre");
        trendTitre->setGeometry(QRect(16, 12, 250, 26));
        trendSous = new QLabel(panneau);
        trendSous->setObjectName("trendSous");
        trendSous->setGeometry(QRect(16, 38, 250, 18));
        trendSection68 = new QLabel(panneau);
        trendSection68->setObjectName("trendSection68");
        trendSection68->setGeometry(QRect(16, 68, 250, 20));
        trendNom1 = new QLabel(panneau);
        trendNom1->setObjectName("trendNom1");
        trendNom1->setGeometry(QRect(16, 92, 170, 18));
        trendVal1 = new QLabel(panneau);
        trendVal1->setObjectName("trendVal1");
        trendVal1->setGeometry(QRect(186, 92, 88, 18));
        trendVal1->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        trendBar1 = new QProgressBar(panneau);
        trendBar1->setObjectName("trendBar1");
        trendBar1->setGeometry(QRect(16, 113, 258, 6));
        trendBar1->setMaximum(24);
        trendBar1->setValue(24);
        trendBar1->setTextVisible(false);
        trendNom2 = new QLabel(panneau);
        trendNom2->setObjectName("trendNom2");
        trendNom2->setGeometry(QRect(16, 128, 170, 18));
        trendVal2 = new QLabel(panneau);
        trendVal2->setObjectName("trendVal2");
        trendVal2->setGeometry(QRect(186, 128, 88, 18));
        trendVal2->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        trendBar2 = new QProgressBar(panneau);
        trendBar2->setObjectName("trendBar2");
        trendBar2->setGeometry(QRect(16, 149, 258, 6));
        trendBar2->setMaximum(24);
        trendBar2->setValue(18);
        trendBar2->setTextVisible(false);
        trendNom3 = new QLabel(panneau);
        trendNom3->setObjectName("trendNom3");
        trendNom3->setGeometry(QRect(16, 164, 170, 18));
        trendVal3 = new QLabel(panneau);
        trendVal3->setObjectName("trendVal3");
        trendVal3->setGeometry(QRect(186, 164, 88, 18));
        trendVal3->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        trendBar3 = new QProgressBar(panneau);
        trendBar3->setObjectName("trendBar3");
        trendBar3->setGeometry(QRect(16, 185, 258, 6));
        trendBar3->setMaximum(24);
        trendBar3->setValue(14);
        trendBar3->setTextVisible(false);
        trendNom4 = new QLabel(panneau);
        trendNom4->setObjectName("trendNom4");
        trendNom4->setGeometry(QRect(16, 200, 170, 18));
        trendVal4 = new QLabel(panneau);
        trendVal4->setObjectName("trendVal4");
        trendVal4->setGeometry(QRect(186, 200, 88, 18));
        trendVal4->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        trendBar4 = new QProgressBar(panneau);
        trendBar4->setObjectName("trendBar4");
        trendBar4->setGeometry(QRect(16, 221, 258, 6));
        trendBar4->setMaximum(24);
        trendBar4->setValue(12);
        trendBar4->setTextVisible(false);
        trendNom5 = new QLabel(panneau);
        trendNom5->setObjectName("trendNom5");
        trendNom5->setGeometry(QRect(16, 236, 170, 18));
        trendVal5 = new QLabel(panneau);
        trendVal5->setObjectName("trendVal5");
        trendVal5->setGeometry(QRect(186, 236, 88, 18));
        trendVal5->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        trendBar5 = new QProgressBar(panneau);
        trendBar5->setObjectName("trendBar5");
        trendBar5->setGeometry(QRect(16, 257, 258, 6));
        trendBar5->setMaximum(24);
        trendBar5->setValue(9);
        trendBar5->setTextVisible(false);
        trendSection276 = new QLabel(panneau);
        trendSection276->setObjectName("trendSection276");
        trendSection276->setGeometry(QRect(16, 276, 250, 20));
        trendNom6 = new QLabel(panneau);
        trendNom6->setObjectName("trendNom6");
        trendNom6->setGeometry(QRect(16, 300, 170, 18));
        trendVal6 = new QLabel(panneau);
        trendVal6->setObjectName("trendVal6");
        trendVal6->setGeometry(QRect(186, 300, 88, 18));
        trendVal6->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        trendBar6 = new QProgressBar(panneau);
        trendBar6->setObjectName("trendBar6");
        trendBar6->setGeometry(QRect(16, 321, 258, 6));
        trendBar6->setMaximum(32);
        trendBar6->setValue(32);
        trendBar6->setTextVisible(false);
        trendNom7 = new QLabel(panneau);
        trendNom7->setObjectName("trendNom7");
        trendNom7->setGeometry(QRect(16, 336, 170, 18));
        trendVal7 = new QLabel(panneau);
        trendVal7->setObjectName("trendVal7");
        trendVal7->setGeometry(QRect(186, 336, 88, 18));
        trendVal7->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        trendBar7 = new QProgressBar(panneau);
        trendBar7->setObjectName("trendBar7");
        trendBar7->setGeometry(QRect(16, 357, 258, 6));
        trendBar7->setMaximum(32);
        trendBar7->setValue(27);
        trendBar7->setTextVisible(false);
        trendNom8 = new QLabel(panneau);
        trendNom8->setObjectName("trendNom8");
        trendNom8->setGeometry(QRect(16, 372, 170, 18));
        trendVal8 = new QLabel(panneau);
        trendVal8->setObjectName("trendVal8");
        trendVal8->setGeometry(QRect(186, 372, 88, 18));
        trendVal8->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        trendBar8 = new QProgressBar(panneau);
        trendBar8->setObjectName("trendBar8");
        trendBar8->setGeometry(QRect(16, 393, 258, 6));
        trendBar8->setMaximum(32);
        trendBar8->setValue(23);
        trendBar8->setTextVisible(false);
        trendSection412 = new QLabel(panneau);
        trendSection412->setObjectName("trendSection412");
        trendSection412->setGeometry(QRect(16, 412, 250, 20));
        trendNom9 = new QLabel(panneau);
        trendNom9->setObjectName("trendNom9");
        trendNom9->setGeometry(QRect(16, 436, 170, 18));
        trendVal9 = new QLabel(panneau);
        trendVal9->setObjectName("trendVal9");
        trendVal9->setGeometry(QRect(186, 436, 88, 18));
        trendVal9->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        trendBar9 = new QProgressBar(panneau);
        trendBar9->setObjectName("trendBar9");
        trendBar9->setGeometry(QRect(16, 457, 258, 6));
        trendBar9->setMaximum(24);
        trendBar9->setValue(24);
        trendBar9->setTextVisible(false);
        trendNom10 = new QLabel(panneau);
        trendNom10->setObjectName("trendNom10");
        trendNom10->setGeometry(QRect(16, 472, 170, 18));
        trendVal10 = new QLabel(panneau);
        trendVal10->setObjectName("trendVal10");
        trendVal10->setGeometry(QRect(186, 472, 88, 18));
        trendVal10->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        trendBar10 = new QProgressBar(panneau);
        trendBar10->setObjectName("trendBar10");
        trendBar10->setGeometry(QRect(16, 493, 258, 6));
        trendBar10->setMaximum(24);
        trendBar10->setValue(18);
        trendBar10->setTextVisible(false);
        trendNom11 = new QLabel(panneau);
        trendNom11->setObjectName("trendNom11");
        trendNom11->setGeometry(QRect(16, 508, 170, 18));
        trendVal11 = new QLabel(panneau);
        trendVal11->setObjectName("trendVal11");
        trendVal11->setGeometry(QRect(186, 508, 88, 18));
        trendVal11->setAlignment(Qt::AlignmentFlag::AlignRight|Qt::AlignmentFlag::AlignVCenter);
        trendBar11 = new QProgressBar(panneau);
        trendBar11->setObjectName("trendBar11");
        trendBar11->setGeometry(QRect(16, 529, 258, 6));
        trendBar11->setMaximum(24);
        trendBar11->setValue(14);
        trendBar11->setTextVisible(false);
        ProduitsWindow->setCentralWidget(centralwidget);

        retranslateUi(ProduitsWindow);

        QMetaObject::connectSlotsByName(ProduitsWindow);
    } // setupUi

    void retranslateUi(QMainWindow *ProduitsWindow)
    {
        ProduitsWindow->setWindowTitle(QCoreApplication::translate("ProduitsWindow", "Dar el san3aa - Gestion des produits", nullptr));
        btnAccueil->setText(QCoreApplication::translate("ProduitsWindow", "  Accueil", nullptr));
        btnAccueil->setProperty("class", QVariant(QCoreApplication::translate("ProduitsWindow", "side", nullptr)));
        btnEmployes->setText(QCoreApplication::translate("ProduitsWindow", "  Employ\303\251s", nullptr));
        btnEmployes->setProperty("class", QVariant(QCoreApplication::translate("ProduitsWindow", "side", nullptr)));
        btnProduits->setText(QCoreApplication::translate("ProduitsWindow", "  Produits", nullptr));
        btnProduits->setProperty("class", QVariant(QCoreApplication::translate("ProduitsWindow", "side", nullptr)));
        btnCommandes->setText(QCoreApplication::translate("ProduitsWindow", "  Commandes", nullptr));
        btnCommandes->setProperty("class", QVariant(QCoreApplication::translate("ProduitsWindow", "side", nullptr)));
        btnClients->setText(QCoreApplication::translate("ProduitsWindow", "  Clients", nullptr));
        btnClients->setProperty("class", QVariant(QCoreApplication::translate("ProduitsWindow", "side", nullptr)));
        btnFournisseurs->setText(QCoreApplication::translate("ProduitsWindow", "  Fournisseurs", nullptr));
        btnFournisseurs->setProperty("class", QVariant(QCoreApplication::translate("ProduitsWindow", "side", nullptr)));
        btnEquipements->setText(QCoreApplication::translate("ProduitsWindow", "  \303\211quipements", nullptr));
        btnEquipements->setProperty("class", QVariant(QCoreApplication::translate("ProduitsWindow", "side", nullptr)));
        topSearch->setPlaceholderText(QCoreApplication::translate("ProduitsWindow", "Rechercher un article, une mati\303\250re, une couleur...", nullptr));
        badgeNotif->setText(QCoreApplication::translate("ProduitsWindow", "2", nullptr));
        labelNomCompte->setText(QCoreApplication::translate("ProduitsWindow", "Admin", nullptr));
        labelStatutCompte->setText(QCoreApplication::translate("ProduitsWindow", "\342\227\217 Connect\303\251", nullptr));
        title->setText(QCoreApplication::translate("ProduitsWindow", "Gestion des produits", nullptr));
        subtitle->setText(QCoreApplication::translate("ProduitsWindow", "Catalogue class\303\251 par saison, tendances de vente et essayage virtuel par IA.", nullptr));
        btnPdf->setText(QCoreApplication::translate("ProduitsWindow", "Imprimer le catalogue (PDF)", nullptr));
        btnAjouter->setText(QCoreApplication::translate("ProduitsWindow", "+  Ajouter un article", nullptr));
        chip1->setText(QCoreApplication::translate("ProduitsWindow", "Toutes (5)", nullptr));
        chip2->setText(QCoreApplication::translate("ProduitsWindow", "Printemps (0)", nullptr));
        chip3->setText(QCoreApplication::translate("ProduitsWindow", "\303\211t\303\251 (3)", nullptr));
        chip4->setText(QCoreApplication::translate("ProduitsWindow", "Automne (2)", nullptr));
        chip5->setText(QCoreApplication::translate("ProduitsWindow", "Hiver (0)", nullptr));
        comboMatiere->setItemText(0, QCoreApplication::translate("ProduitsWindow", "Toutes mati\303\250res", nullptr));
        comboMatiere->setItemText(1, QCoreApplication::translate("ProduitsWindow", "Lin", nullptr));
        comboMatiere->setItemText(2, QCoreApplication::translate("ProduitsWindow", "Laine", nullptr));
        comboMatiere->setItemText(3, QCoreApplication::translate("ProduitsWindow", "Coton", nullptr));
        comboMatiere->setItemText(4, QCoreApplication::translate("ProduitsWindow", "Soie", nullptr));

        comboTaille->setItemText(0, QCoreApplication::translate("ProduitsWindow", "Toutes tailles", nullptr));
        comboTaille->setItemText(1, QCoreApplication::translate("ProduitsWindow", "XS", nullptr));
        comboTaille->setItemText(2, QCoreApplication::translate("ProduitsWindow", "S", nullptr));
        comboTaille->setItemText(3, QCoreApplication::translate("ProduitsWindow", "M", nullptr));
        comboTaille->setItemText(4, QCoreApplication::translate("ProduitsWindow", "L", nullptr));
        comboTaille->setItemText(5, QCoreApplication::translate("ProduitsWindow", "XL", nullptr));
        comboTaille->setItemText(6, QCoreApplication::translate("ProduitsWindow", "XXL", nullptr));

        comboTri->setItemText(0, QCoreApplication::translate("ProduitsWindow", "Trier : Nom (A \342\206\222 Z)", nullptr));
        comboTri->setItemText(1, QCoreApplication::translate("ProduitsWindow", "Trier : Plus vendus", nullptr));
        comboTri->setItemText(2, QCoreApplication::translate("ProduitsWindow", "Trier : Plus r\303\251cents", nullptr));

        groupe1->setText(QCoreApplication::translate("ProduitsWindow", "<span style='font-size:15px;font-weight:bold;color:#006B70;'>Automne</span> &nbsp; <span style='color:#2E9E6B;'>\342\227\217 De saison</span> &nbsp; <span style='color:#6D8A8E;'>2 articles</span>", nullptr));
        groupe2->setText(QCoreApplication::translate("ProduitsWindow", "<span style='font-size:15px;font-weight:bold;color:#006B70;'>\303\211t\303\251</span> &nbsp; <span style='color:#E07A1F;'>\342\227\217 Fin de saison</span> &nbsp; <span style='color:#6D8A8E;'>3 articles</span>", nullptr));
        compteur->setText(QCoreApplication::translate("ProduitsWindow", "Affichage de 5 articles", nullptr));
        badgeSaison1->setText(QCoreApplication::translate("ProduitsWindow", "Automne", nullptr));
        nom1->setText(QCoreApplication::translate("ProduitsWindow", "Pantalon \302\267 Coton", nullptr));
        detail1->setText(QCoreApplication::translate("ProduitsWindow", "Vert \302\267 Taille M", nullptr));
        ventes1->setText(QCoreApplication::translate("ProduitsWindow", "9 ventes", nullptr));
        btnEssayer1->setText(QCoreApplication::translate("ProduitsWindow", "Essayer avec l'IA", nullptr));
        btnModif1->setText(QCoreApplication::translate("ProduitsWindow", "\342\234\216", nullptr));
        btnSuppr1->setText(QCoreApplication::translate("ProduitsWindow", "\342\234\225", nullptr));
        badgeSaison2->setText(QCoreApplication::translate("ProduitsWindow", "Automne", nullptr));
        nom2->setText(QCoreApplication::translate("ProduitsWindow", "Pull \302\267 Laine", nullptr));
        detail2->setText(QCoreApplication::translate("ProduitsWindow", "Gris \302\267 Taille L", nullptr));
        ventes2->setText(QCoreApplication::translate("ProduitsWindow", "6 ventes", nullptr));
        btnEssayer2->setText(QCoreApplication::translate("ProduitsWindow", "Essayer avec l'IA", nullptr));
        btnModif2->setText(QCoreApplication::translate("ProduitsWindow", "\342\234\216", nullptr));
        btnSuppr2->setText(QCoreApplication::translate("ProduitsWindow", "\342\234\225", nullptr));
        badgeSaison3->setText(QCoreApplication::translate("ProduitsWindow", "\303\211t\303\251", nullptr));
        badgeTendance3->setText(QCoreApplication::translate("ProduitsWindow", "Tendance", nullptr));
        nom3->setText(QCoreApplication::translate("ProduitsWindow", "Robe \302\267 Lin", nullptr));
        detail3->setText(QCoreApplication::translate("ProduitsWindow", "Blanc \302\267 Taille M", nullptr));
        ventes3->setText(QCoreApplication::translate("ProduitsWindow", "24 ventes", nullptr));
        btnEssayer3->setText(QCoreApplication::translate("ProduitsWindow", "Essayer avec l'IA", nullptr));
        btnModif3->setText(QCoreApplication::translate("ProduitsWindow", "\342\234\216", nullptr));
        btnSuppr3->setText(QCoreApplication::translate("ProduitsWindow", "\342\234\225", nullptr));
        badgeSaison4->setText(QCoreApplication::translate("ProduitsWindow", "\303\211t\303\251", nullptr));
        nom4->setText(QCoreApplication::translate("ProduitsWindow", "Jupe \302\267 Soie", nullptr));
        detail4->setText(QCoreApplication::translate("ProduitsWindow", "Orange \302\267 Taille S", nullptr));
        ventes4->setText(QCoreApplication::translate("ProduitsWindow", "14 ventes", nullptr));
        btnEssayer4->setText(QCoreApplication::translate("ProduitsWindow", "Essayer avec l'IA", nullptr));
        btnModif4->setText(QCoreApplication::translate("ProduitsWindow", "\342\234\216", nullptr));
        btnSuppr4->setText(QCoreApplication::translate("ProduitsWindow", "\342\234\225", nullptr));
        badgeSaison5->setText(QCoreApplication::translate("ProduitsWindow", "\303\211t\303\251", nullptr));
        nom5->setText(QCoreApplication::translate("ProduitsWindow", "Kaftan \302\267 Lin", nullptr));
        detail5->setText(QCoreApplication::translate("ProduitsWindow", "Turquoise \302\267 Taille M", nullptr));
        ventes5->setText(QCoreApplication::translate("ProduitsWindow", "8 ventes", nullptr));
        btnEssayer5->setText(QCoreApplication::translate("ProduitsWindow", "Essayer avec l'IA", nullptr));
        btnModif5->setText(QCoreApplication::translate("ProduitsWindow", "\342\234\216", nullptr));
        btnSuppr5->setText(QCoreApplication::translate("ProduitsWindow", "\342\234\225", nullptr));
        trendTitre->setText(QCoreApplication::translate("ProduitsWindow", "Tendances", nullptr));
        trendSous->setText(QCoreApplication::translate("ProduitsWindow", "D'apr\303\250s les articles vendus", nullptr));
        trendSection68->setText(QCoreApplication::translate("ProduitsWindow", "Articles les plus vendus", nullptr));
        trendNom1->setText(QCoreApplication::translate("ProduitsWindow", "Robe \302\267 Lin", nullptr));
        trendVal1->setText(QCoreApplication::translate("ProduitsWindow", "24 ventes", nullptr));
        trendNom2->setText(QCoreApplication::translate("ProduitsWindow", "Chemise \302\267 Coton", nullptr));
        trendVal2->setText(QCoreApplication::translate("ProduitsWindow", "18 ventes", nullptr));
        trendNom3->setText(QCoreApplication::translate("ProduitsWindow", "Jupe \302\267 Soie", nullptr));
        trendVal3->setText(QCoreApplication::translate("ProduitsWindow", "14 ventes", nullptr));
        trendNom4->setText(QCoreApplication::translate("ProduitsWindow", "Veste \302\267 Laine", nullptr));
        trendVal4->setText(QCoreApplication::translate("ProduitsWindow", "12 ventes", nullptr));
        trendNom5->setText(QCoreApplication::translate("ProduitsWindow", "Pantalon \302\267 Coton", nullptr));
        trendVal5->setText(QCoreApplication::translate("ProduitsWindow", "9 ventes", nullptr));
        trendSection276->setText(QCoreApplication::translate("ProduitsWindow", "Mati\303\250res populaires", nullptr));
        trendNom6->setText(QCoreApplication::translate("ProduitsWindow", "Lin", nullptr));
        trendVal6->setText(QCoreApplication::translate("ProduitsWindow", "32 ventes", nullptr));
        trendNom7->setText(QCoreApplication::translate("ProduitsWindow", "Coton", nullptr));
        trendVal7->setText(QCoreApplication::translate("ProduitsWindow", "27 ventes", nullptr));
        trendNom8->setText(QCoreApplication::translate("ProduitsWindow", "Laine", nullptr));
        trendVal8->setText(QCoreApplication::translate("ProduitsWindow", "23 ventes", nullptr));
        trendSection412->setText(QCoreApplication::translate("ProduitsWindow", "Couleurs populaires", nullptr));
        trendNom9->setText(QCoreApplication::translate("ProduitsWindow", "Blanc", nullptr));
        trendVal9->setText(QCoreApplication::translate("ProduitsWindow", "24 ventes", nullptr));
        trendNom10->setText(QCoreApplication::translate("ProduitsWindow", "Bleu", nullptr));
        trendVal10->setText(QCoreApplication::translate("ProduitsWindow", "18 ventes", nullptr));
        trendNom11->setText(QCoreApplication::translate("ProduitsWindow", "Orange", nullptr));
        trendVal11->setText(QCoreApplication::translate("ProduitsWindow", "14 ventes", nullptr));
    } // retranslateUi

};

namespace Ui {
    class ProduitsWindow: public Ui_ProduitsWindow {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_PRODUITSWINDOW_H
