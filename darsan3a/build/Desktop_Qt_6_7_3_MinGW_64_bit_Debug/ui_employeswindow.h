/********************************************************************************
** Form generated from reading UI file 'employeswindow.ui'
**
** Created by: Qt User Interface Compiler version 6.7.3
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_EMPLOYESWINDOW_H
#define UI_EMPLOYESWINDOW_H

#include <QtCore/QVariant>
#include <QtGui/QIcon>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFrame>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_EmployesWindow
{
public:
    QWidget *centralwidget;
    QLabel *pageBackground;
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
    QPushButton *notificationButton;
    QLabel *notificationIcon;
    QPushButton *profileButton;
    QLabel *accountIcon;
    QLabel *pageTitle;
    QLabel *pageSubtitle;
    QFrame *statCard;
    QLabel *statIcon;
    QLabel *statTitle;
    QLabel *statValue;
    QLineEdit *filterSearch;
    QComboBox *filterPoste;
    QComboBox *filterStatut;
    QPushButton *addButton;
    QFrame *tableCard;
    QLabel *sectionTitle;
    QTableWidget *employeesTable;
    QLabel *emptyLabel;
    QFrame *rightCard;
    QPushButton *btnAddEmployee;
    QPushButton *btnPresence;
    QPushButton *btnStats;
    QPushButton *btnExport;
    QStatusBar *statusbar;

    void setupUi(QMainWindow *EmployesWindow)
    {
        if (EmployesWindow->objectName().isEmpty())
            EmployesWindow->setObjectName("EmployesWindow");
        EmployesWindow->resize(1280, 820);
        centralwidget = new QWidget(EmployesWindow);
        centralwidget->setObjectName("centralwidget");
        centralwidget->setStyleSheet(QString::fromUtf8("\n"
"QWidget#centralwidget {\n"
"    background-color:#F4FAFA;\n"
"    font-family:\"Segoe UI\";\n"
"    color:#164F55;\n"
"}\n"
"\n"
"QFrame#sidebar {\n"
"    background-color:#006B70;\n"
"    border:none;\n"
"}\n"
"\n"
"QFrame#topBar {\n"
"    background-color:#FFFFFF;\n"
"    border:none;\n"
"    border-bottom:1px solid #D8EEEE;\n"
"}\n"
"\n"
"QLabel#pageTitle {\n"
"    color:#006B70;\n"
"    font-size:27px;\n"
"    font-weight:bold;\n"
"}\n"
"\n"
"QLabel#pageSubtitle {\n"
"    color:#6D9297;\n"
"    font-size:13px;\n"
"}\n"
"\n"
"QLineEdit#topSearch {\n"
"    background:#F1F9FA;\n"
"    border:1px solid #D6ECEE;\n"
"    border-radius:18px;\n"
"    padding-left:15px;\n"
"    color:#49757A;\n"
"}\n"
"\n"
"QLineEdit#filterSearch,\n"
"QComboBox#filterPoste,\n"
"QComboBox#filterStatut {\n"
"    background:white;\n"
"    border:1px solid #D6E9EB;\n"
"    border-radius:6px;\n"
"    min-height:32px;\n"
"    padding-left:8px;\n"
"    color:#386A70;\n"
"}\n"
"\n"
"QPushButton#addButton {\n"
"    background:#008B88;\n"
""
                        "    color:white;\n"
"    border:none;\n"
"    border-radius:7px;\n"
"    font-weight:bold;\n"
"}\n"
"\n"
"QPushButton#addButton:hover {\n"
"    background:#006F70;\n"
"}\n"
"\n"
"QFrame#statCard {\n"
"    background:#E7F8F7;\n"
"    border:1px solid #D6E9EB;\n"
"    border-radius:10px;\n"
"}\n"
"\n"
"QLabel#statTitle {\n"
"    color:#57858A;\n"
"    font-size:11px;\n"
"    font-weight:bold;\n"
"}\n"
"\n"
"QLabel#statValue {\n"
"    color:#006B70;\n"
"    font-size:23px;\n"
"    font-weight:bold;\n"
"}\n"
"\n"
"QFrame#tableCard,\n"
"QFrame#rightCard {\n"
"    background:#FFFFFF;\n"
"    border:1px solid #D6E9EB;\n"
"    border-radius:10px;\n"
"}\n"
"\n"
"QLabel#sectionTitle {\n"
"    color:#006B70;\n"
"    font-size:13px;\n"
"    font-weight:bold;\n"
"}\n"
"\n"
"QTableWidget#employeesTable {\n"
"    background:white;\n"
"    border:none;\n"
"    gridline-color:#E5F0F1;\n"
"    selection-background-color:#E3F4F4;\n"
"    selection-color:#006B70;\n"
"}\n"
"\n"
"QTableWidget#employeesTable QHeaderView::section {\n"
""
                        "    background:#EAF7F8;\n"
"    color:#176B72;\n"
"    border:none;\n"
"    border-bottom:1px solid #D5E9EA;\n"
"    padding:7px;\n"
"    font-size:10px;\n"
"    font-weight:bold;\n"
"}\n"
"\n"
"QLabel#emptyLabel {\n"
"    color:#9AB4B7;\n"
"    font-size:12px;\n"
"}\n"
"\n"
"QLabel#logoSubText {\n"
"    color:#FFFFFF;\n"
"    font-size:10px;\n"
"}\n"
"    "));
        pageBackground = new QLabel(centralwidget);
        pageBackground->setObjectName("pageBackground");
        pageBackground->setGeometry(QRect(190, 58, 1090, 762));
        pageBackground->setPixmap(QPixmap(QString::fromUtf8(":/images/fond.png")));
        pageBackground->setScaledContents(true);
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
        topBar->setStyleSheet(QString::fromUtf8("\n"
"QPushButton {\n"
"    background:transparent;\n"
"    border:none;\n"
"    color:#164F55;\n"
"    font-size:13px;\n"
"}\n"
"     \n"
"\n"
"QPushButton#profileButton { text-align:left; padding-left:48px; }"));
        topBar->setGeometry(QRect(190, 0, 1090, 58));
        topSearch = new QLineEdit(topBar);
        topSearch->setObjectName("topSearch");
        topSearch->setGeometry(QRect(22, 12, 385, 35));
        notificationButton = new QPushButton(topBar);
        notificationButton->setObjectName("notificationButton");
        notificationButton->setGeometry(QRect(900, 9, 44, 44));
        notificationIcon = new QLabel(notificationButton);
        notificationIcon->setObjectName("notificationIcon");
        notificationIcon->setGeometry(QRect(10, 10, 24, 24));
        notificationIcon->setPixmap(QPixmap(QString::fromUtf8(":/images/notification.png")));
        notificationIcon->setScaledContents(true);
        notificationIcon->setAlignment(Qt::AlignmentFlag::AlignCenter);
        profileButton = new QPushButton(topBar);
        profileButton->setObjectName("profileButton");
        profileButton->setGeometry(QRect(950, 9, 120, 40));
        accountIcon = new QLabel(profileButton);
        accountIcon->setObjectName("accountIcon");
        accountIcon->setGeometry(QRect(8, 5, 34, 34));
        accountIcon->setPixmap(QPixmap(QString::fromUtf8(":/images/compte_teal.png")));
        accountIcon->setScaledContents(true);
        accountIcon->setAlignment(Qt::AlignmentFlag::AlignCenter);
        pageTitle = new QLabel(centralwidget);
        pageTitle->setObjectName("pageTitle");
        pageTitle->setGeometry(QRect(220, 74, 430, 38));
        pageSubtitle = new QLabel(centralwidget);
        pageSubtitle->setObjectName("pageSubtitle");
        pageSubtitle->setGeometry(QRect(222, 114, 650, 25));
        statCard = new QFrame(centralwidget);
        statCard->setObjectName("statCard");
        statCard->setGeometry(QRect(900, 80, 195, 105));
        statIcon = new QLabel(statCard);
        statIcon->setObjectName("statIcon");
        statIcon->setGeometry(QRect(15, 22, 42, 55));
        statIcon->setStyleSheet(QString::fromUtf8("\n"
"font-size:28px;\n"
"color:#008B88;\n"
"background:#DDF3F2;\n"
"border-radius:10px;\n"
"      "));
        statIcon->setAlignment(Qt::AlignmentFlag::AlignCenter);
        statTitle = new QLabel(statCard);
        statTitle->setObjectName("statTitle");
        statTitle->setGeometry(QRect(68, 25, 115, 20));
        statValue = new QLabel(statCard);
        statValue->setObjectName("statValue");
        statValue->setGeometry(QRect(68, 47, 100, 35));
        filterSearch = new QLineEdit(centralwidget);
        filterSearch->setObjectName("filterSearch");
        filterSearch->setGeometry(QRect(205, 205, 290, 38));
        filterPoste = new QComboBox(centralwidget);
        filterPoste->addItem(QString());
        filterPoste->setObjectName("filterPoste");
        filterPoste->setGeometry(QRect(505, 205, 180, 38));
        filterStatut = new QComboBox(centralwidget);
        filterStatut->addItem(QString());
        filterStatut->setObjectName("filterStatut");
        filterStatut->setGeometry(QRect(695, 205, 180, 38));
        addButton = new QPushButton(centralwidget);
        addButton->setObjectName("addButton");
        addButton->setGeometry(QRect(885, 205, 210, 38));
        tableCard = new QFrame(centralwidget);
        tableCard->setObjectName("tableCard");
        tableCard->setGeometry(QRect(205, 260, 750, 475));
        sectionTitle = new QLabel(tableCard);
        sectionTitle->setObjectName("sectionTitle");
        sectionTitle->setGeometry(QRect(18, 12, 260, 25));
        employeesTable = new QTableWidget(tableCard);
        if (employeesTable->columnCount() < 7)
            employeesTable->setColumnCount(7);
        QTableWidgetItem *__qtablewidgetitem = new QTableWidgetItem();
        employeesTable->setHorizontalHeaderItem(0, __qtablewidgetitem);
        QTableWidgetItem *__qtablewidgetitem1 = new QTableWidgetItem();
        employeesTable->setHorizontalHeaderItem(1, __qtablewidgetitem1);
        QTableWidgetItem *__qtablewidgetitem2 = new QTableWidgetItem();
        employeesTable->setHorizontalHeaderItem(2, __qtablewidgetitem2);
        QTableWidgetItem *__qtablewidgetitem3 = new QTableWidgetItem();
        employeesTable->setHorizontalHeaderItem(3, __qtablewidgetitem3);
        QTableWidgetItem *__qtablewidgetitem4 = new QTableWidgetItem();
        employeesTable->setHorizontalHeaderItem(4, __qtablewidgetitem4);
        QTableWidgetItem *__qtablewidgetitem5 = new QTableWidgetItem();
        employeesTable->setHorizontalHeaderItem(5, __qtablewidgetitem5);
        QTableWidgetItem *__qtablewidgetitem6 = new QTableWidgetItem();
        employeesTable->setHorizontalHeaderItem(6, __qtablewidgetitem6);
        employeesTable->setObjectName("employeesTable");
        employeesTable->setGeometry(QRect(10, 42, 730, 365));
        employeesTable->setHorizontalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
        employeesTable->setEditTriggers(QAbstractItemView::EditTrigger::NoEditTriggers);
        employeesTable->setAlternatingRowColors(true);
        employeesTable->setSelectionBehavior(QAbstractItemView::SelectionBehavior::SelectRows);
        employeesTable->setRowCount(0);
        employeesTable->setColumnCount(7);
        emptyLabel = new QLabel(tableCard);
        emptyLabel->setObjectName("emptyLabel");
        emptyLabel->setGeometry(QRect(18, 420, 400, 25));
        rightCard = new QFrame(centralwidget);
        rightCard->setObjectName("rightCard");
        rightCard->setStyleSheet(QString::fromUtf8("\n"
"QPushButton {\n"
"    background:#F1FAFA;\n"
"    border:1px solid #DCEEEF;\n"
"    border-radius:7px;\n"
"    color:#19767B;\n"
"    padding:6px;\n"
"}\n"
"\n"
"QPushButton:hover {\n"
"    background:#E1F3F3;\n"
"}\n"
"     "));
        rightCard->setGeometry(QRect(975, 260, 120, 210));
        btnAddEmployee = new QPushButton(rightCard);
        btnAddEmployee->setObjectName("btnAddEmployee");
        btnAddEmployee->setGeometry(QRect(10, 12, 100, 42));
        btnPresence = new QPushButton(rightCard);
        btnPresence->setObjectName("btnPresence");
        btnPresence->setGeometry(QRect(10, 65, 100, 42));
        btnStats = new QPushButton(rightCard);
        btnStats->setObjectName("btnStats");
        btnStats->setGeometry(QRect(10, 118, 100, 42));
        btnExport = new QPushButton(rightCard);
        btnExport->setObjectName("btnExport");
        btnExport->setGeometry(QRect(10, 171, 100, 28));
        EmployesWindow->setCentralWidget(centralwidget);
        statusbar = new QStatusBar(EmployesWindow);
        statusbar->setObjectName("statusbar");
        EmployesWindow->setStatusBar(statusbar);

        retranslateUi(EmployesWindow);

        QMetaObject::connectSlotsByName(EmployesWindow);
    } // setupUi

    void retranslateUi(QMainWindow *EmployesWindow)
    {
        EmployesWindow->setWindowTitle(QCoreApplication::translate("EmployesWindow", "Dar el san3aa - Gestion des employ\303\251s", nullptr));
        btnAccueil->setText(QCoreApplication::translate("EmployesWindow", "  Accueil", nullptr));
        btnAccueil->setProperty("class", QVariant(QCoreApplication::translate("EmployesWindow", "side", nullptr)));
        btnEmployes->setText(QCoreApplication::translate("EmployesWindow", "  Employ\303\251s", nullptr));
        btnEmployes->setProperty("class", QVariant(QCoreApplication::translate("EmployesWindow", "side", nullptr)));
        btnProduits->setText(QCoreApplication::translate("EmployesWindow", "  Produits", nullptr));
        btnProduits->setProperty("class", QVariant(QCoreApplication::translate("EmployesWindow", "side", nullptr)));
        btnCommandes->setText(QCoreApplication::translate("EmployesWindow", "  Commandes", nullptr));
        btnCommandes->setProperty("class", QVariant(QCoreApplication::translate("EmployesWindow", "side", nullptr)));
        btnClients->setText(QCoreApplication::translate("EmployesWindow", "  Clients", nullptr));
        btnClients->setProperty("class", QVariant(QCoreApplication::translate("EmployesWindow", "side", nullptr)));
        btnFournisseurs->setText(QCoreApplication::translate("EmployesWindow", "  Fournisseurs", nullptr));
        btnFournisseurs->setProperty("class", QVariant(QCoreApplication::translate("EmployesWindow", "side", nullptr)));
        btnEquipements->setText(QCoreApplication::translate("EmployesWindow", "  \303\211quipements", nullptr));
        btnEquipements->setProperty("class", QVariant(QCoreApplication::translate("EmployesWindow", "side", nullptr)));
        topSearch->setPlaceholderText(QCoreApplication::translate("EmployesWindow", "Rechercher un employ\303\251...", nullptr));
        notificationButton->setText(QString());
        profileButton->setText(QCoreApplication::translate("EmployesWindow", "Admin \342\214\204", nullptr));
        pageTitle->setText(QCoreApplication::translate("EmployesWindow", "\360\237\221\245  Gestion des employ\303\251s", nullptr));
        pageSubtitle->setText(QCoreApplication::translate("EmployesWindow", "Consultez et g\303\251rez facilement les informations de vos employ\303\251s.", nullptr));
        statIcon->setText(QCoreApplication::translate("EmployesWindow", "\360\237\221\245", nullptr));
        statTitle->setText(QCoreApplication::translate("EmployesWindow", "Total des employ\303\251s", nullptr));
        statValue->setText(QCoreApplication::translate("EmployesWindow", "0", nullptr));
        filterSearch->setPlaceholderText(QCoreApplication::translate("EmployesWindow", "\342\214\225  Rechercher un employ\303\251...", nullptr));
        filterPoste->setItemText(0, QCoreApplication::translate("EmployesWindow", "Tous les postes", nullptr));

        filterStatut->setItemText(0, QCoreApplication::translate("EmployesWindow", "Tous les statuts", nullptr));

        addButton->setText(QCoreApplication::translate("EmployesWindow", "\357\274\213  Ajouter un employ\303\251", nullptr));
        sectionTitle->setText(QCoreApplication::translate("EmployesWindow", "\342\226\243  Liste des employ\303\251s", nullptr));
        QTableWidgetItem *___qtablewidgetitem = employeesTable->horizontalHeaderItem(0);
        ___qtablewidgetitem->setText(QCoreApplication::translate("EmployesWindow", "ID", nullptr));
        QTableWidgetItem *___qtablewidgetitem1 = employeesTable->horizontalHeaderItem(1);
        ___qtablewidgetitem1->setText(QCoreApplication::translate("EmployesWindow", "Nom complet", nullptr));
        QTableWidgetItem *___qtablewidgetitem2 = employeesTable->horizontalHeaderItem(2);
        ___qtablewidgetitem2->setText(QCoreApplication::translate("EmployesWindow", "Poste", nullptr));
        QTableWidgetItem *___qtablewidgetitem3 = employeesTable->horizontalHeaderItem(3);
        ___qtablewidgetitem3->setText(QCoreApplication::translate("EmployesWindow", "D\303\251partement", nullptr));
        QTableWidgetItem *___qtablewidgetitem4 = employeesTable->horizontalHeaderItem(4);
        ___qtablewidgetitem4->setText(QCoreApplication::translate("EmployesWindow", "T\303\251l\303\251phone", nullptr));
        QTableWidgetItem *___qtablewidgetitem5 = employeesTable->horizontalHeaderItem(5);
        ___qtablewidgetitem5->setText(QCoreApplication::translate("EmployesWindow", "Statut", nullptr));
        QTableWidgetItem *___qtablewidgetitem6 = employeesTable->horizontalHeaderItem(6);
        ___qtablewidgetitem6->setText(QCoreApplication::translate("EmployesWindow", "Actions", nullptr));
        emptyLabel->setText(QCoreApplication::translate("EmployesWindow", "Affichage de 0 \303\240 0 sur 0 employ\303\251s", nullptr));
        btnAddEmployee->setText(QCoreApplication::translate("EmployesWindow", "\360\237\221\244\357\274\213  Ajouter", nullptr));
        btnPresence->setText(QCoreApplication::translate("EmployesWindow", "\342\226\243  Pr\303\251sences", nullptr));
        btnStats->setText(QCoreApplication::translate("EmployesWindow", "\342\226\245  Statistiques", nullptr));
        btnExport->setText(QCoreApplication::translate("EmployesWindow", "\342\206\223 Exporter", nullptr));
    } // retranslateUi

};

namespace Ui {
    class EmployesWindow: public Ui_EmployesWindow {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_EMPLOYESWINDOW_H
