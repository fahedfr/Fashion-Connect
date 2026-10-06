/********************************************************************************
** Form generated from reading UI file 'login.ui'
**
** Created by: Qt User Interface Compiler version 6.7.3
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_LOGIN_H
#define UI_LOGIN_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFrame>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_Login
{
public:
    QWidget *centralwidget;
    QFrame *leftPanel;
    QLabel *topTeal;
    QLabel *topOrange;
    QLabel *brandLogo;
    QLabel *brandTag;
    QLabel *threadDecoration;
    QLabel *bottomOrange;
    QLabel *bottomTeal;
    QFrame *rightPanel;
    QLabel *welcomeTitle;
    QLabel *welcomeSubtitle;
    QLabel *questionLabel;
    QPushButton *roleEmployee;
    QPushButton *roleAtelier;
    QPushButton *roleCommande;
    QLabel *userIcon;
    QLineEdit *usernameEdit;
    QLabel *lockIcon;
    QLineEdit *passwordEdit;
    QPushButton *passwordEye;
    QPushButton *connectButton;
    QPushButton *forgotButton;
    QStatusBar *statusbar;

    void setupUi(QMainWindow *Login)
    {
        if (Login->objectName().isEmpty())
            Login->setObjectName("Login");
        Login->resize(1280, 800);
        Login->setMinimumSize(QSize(1000, 650));
        centralwidget = new QWidget(Login);
        centralwidget->setObjectName("centralwidget");
        centralwidget->setStyleSheet(QString::fromUtf8("QWidget#centralwidget {\n"
" background-color:#F9FBFC;\n"
" font-family:\"Segoe UI\";\n"
" color:#244B54;\n"
"}\n"
"QFrame#leftPanel { background-color:#FFFFFF; border:none; }\n"
"QFrame#rightPanel { background-color:#F9FBFC; border:none; }\n"
"QLabel#brandTag { color:#168B89; font-size:15px; font-weight:600; }\n"
"QLabel#welcomeTitle { color:#176D78; font-size:38px; font-weight:700; }\n"
"QLabel#welcomeSubtitle { color:#71859A; font-size:18px; }\n"
"QLabel#questionLabel { color:#304854; font-size:16px; font-weight:600; }\n"
"QLineEdit#usernameEdit,QLineEdit#passwordEdit {\n"
" background:#FFFFFF;\n"
" border:1px solid #CDD8E2;\n"
" border-radius:10px;\n"
" color:#314B59;\n"
" font-size:15px;\n"
"}\n"
"QLineEdit#usernameEdit { padding-left:58px; }\n"
"QLineEdit#passwordEdit { padding-left:58px; padding-right:55px; }\n"
"QLineEdit#usernameEdit:focus,QLineEdit#passwordEdit:focus { border:2px solid #238F91; }\n"
"QPushButton#connectButton {\n"
" background:#269793;\n"
" color:#FFFFFF;\n"
" border:none;\n"
" borde"
                        "r-radius:11px;\n"
" font-size:16px;\n"
" font-weight:700;\n"
"}\n"
"QPushButton#connectButton:hover { background:#20847F; }\n"
"QPushButton#forgotButton {\n"
" background:transparent;\n"
" border:none;\n"
" color:#6C7E91;\n"
" font-size:13px;\n"
"}\n"
"QPushButton#forgotButton:hover { color:#168B89; }\n"
"QPushButton#passwordEye {\n"
" background:transparent;\n"
" border:none;\n"
" color:#687A8E;\n"
" font-size:19px;\n"
"}\n"
"QLabel#brandName {\n"
" color:#167B7D;\n"
" font-family:\"Georgia\";\n"
" font-size:34px;\n"
" font-weight:bold;\n"
"}\n"
"QLabel#brandTag {\n"
" color:#168B89;\n"
" font-size:15px;\n"
" font-weight:600;\n"
"}\n"
"QPushButton#roleEmployee,QPushButton#roleAtelier,QPushButton#roleCommande {\n"
" background:#FFFFFF;\n"
" border:1px solid #D5DEE7;\n"
" border-radius:10px;\n"
" color:#61748A;\n"
" font-size:14px;\n"
" font-weight:600;\n"
"}\n"
"QPushButton#roleEmployee:hover,QPushButton#roleAtelier:hover,QPushButton#roleCommande:hover {\n"
" background:#F2FAFA;\n"
" border:1px solid #238F91;\n"
""
                        " color:#197B80;\n"
"}\n"
"QPushButton#roleEmployee:checked,QPushButton#roleAtelier:checked,QPushButton#roleCommande:checked {\n"
" background:#F1FBFB;\n"
" border:2px solid #238F91;\n"
" color:#16777D;\n"
"}\n"
"QLabel#userIcon,QLabel#lockIcon {\n"
" color:#5E7387;\n"
" font-size:20px;\n"
" background:transparent;\n"
"}\n"
""));
        leftPanel = new QFrame(centralwidget);
        leftPanel->setObjectName("leftPanel");
        leftPanel->setGeometry(QRect(0, 0, 460, 800));
        topTeal = new QLabel(leftPanel);
        topTeal->setObjectName("topTeal");
        topTeal->setGeometry(QRect(-100, -90, 245, 230));
        topTeal->setStyleSheet(QString::fromUtf8("background-color:#55B9B1;border-radius:115px;"));
        topOrange = new QLabel(leftPanel);
        topOrange->setObjectName("topOrange");
        topOrange->setGeometry(QRect(155, -55, 175, 115));
        topOrange->setStyleSheet(QString::fromUtf8("background-color:#F79442;border-radius:58px;"));
        brandLogo = new QLabel(leftPanel);
        brandLogo->setObjectName("brandLogo");
        brandLogo->setGeometry(QRect(30, 180, 321, 271));
        brandLogo->setPixmap(QPixmap(QString::fromUtf8(":/images/logo.png")));
        brandLogo->setScaledContents(true);
        brandLogo->setAlignment(Qt::AlignmentFlag::AlignCenter);
        brandTag = new QLabel(leftPanel);
        brandTag->setObjectName("brandTag");
        brandTag->setGeometry(QRect(0, 380, 380, 30));
        brandTag->setAlignment(Qt::AlignmentFlag::AlignCenter);
        threadDecoration = new QLabel(leftPanel);
        threadDecoration->setObjectName("threadDecoration");
        threadDecoration->setGeometry(QRect(20, 665, 420, 80));
        threadDecoration->setStyleSheet(QString::fromUtf8("color:#78BDBA;font-size:50px;background:transparent;"));
        threadDecoration->setAlignment(Qt::AlignmentFlag::AlignCenter);
        bottomOrange = new QLabel(leftPanel);
        bottomOrange->setObjectName("bottomOrange");
        bottomOrange->setGeometry(QRect(-90, 735, 180, 150));
        bottomOrange->setStyleSheet(QString::fromUtf8("background-color:#F79442;border-radius:75px;"));
        bottomTeal = new QLabel(leftPanel);
        bottomTeal->setObjectName("bottomTeal");
        bottomTeal->setGeometry(QRect(-130, 770, 310, 190));
        bottomTeal->setStyleSheet(QString::fromUtf8("background-color:#269C98;border-radius:120px;"));
        rightPanel = new QFrame(centralwidget);
        rightPanel->setObjectName("rightPanel");
        rightPanel->setGeometry(QRect(380, -40, 901, 800));
        welcomeTitle = new QLabel(rightPanel);
        welcomeTitle->setObjectName("welcomeTitle");
        welcomeTitle->setGeometry(QRect(105, 105, 610, 55));
        welcomeSubtitle = new QLabel(rightPanel);
        welcomeSubtitle->setObjectName("welcomeSubtitle");
        welcomeSubtitle->setGeometry(QRect(108, 162, 650, 35));
        questionLabel = new QLabel(rightPanel);
        questionLabel->setObjectName("questionLabel");
        questionLabel->setGeometry(QRect(108, 220, 200, 30));
        roleEmployee = new QPushButton(rightPanel);
        roleEmployee->setObjectName("roleEmployee");
        roleEmployee->setGeometry(QRect(108, 258, 215, 86));
        roleEmployee->setCheckable(true);
        roleEmployee->setChecked(true);
        roleEmployee->setAutoExclusive(true);
        roleAtelier = new QPushButton(rightPanel);
        roleAtelier->setObjectName("roleAtelier");
        roleAtelier->setGeometry(QRect(340, 258, 215, 86));
        roleAtelier->setCheckable(true);
        roleAtelier->setAutoExclusive(true);
        roleCommande = new QPushButton(rightPanel);
        roleCommande->setObjectName("roleCommande");
        roleCommande->setGeometry(QRect(572, 258, 201, 86));
        roleCommande->setCheckable(true);
        roleCommande->setAutoExclusive(true);
        userIcon = new QLabel(rightPanel);
        userIcon->setObjectName("userIcon");
        userIcon->setGeometry(QRect(125, 377, 30, 40));
        userIcon->setAlignment(Qt::AlignmentFlag::AlignCenter);
        usernameEdit = new QLineEdit(rightPanel);
        usernameEdit->setObjectName("usernameEdit");
        usernameEdit->setGeometry(QRect(108, 365, 610, 58));
        lockIcon = new QLabel(rightPanel);
        lockIcon->setObjectName("lockIcon");
        lockIcon->setGeometry(QRect(125, 452, 30, 40));
        lockIcon->setAlignment(Qt::AlignmentFlag::AlignCenter);
        passwordEdit = new QLineEdit(rightPanel);
        passwordEdit->setObjectName("passwordEdit");
        passwordEdit->setGeometry(QRect(108, 440, 610, 58));
        passwordEdit->setEchoMode(QLineEdit::EchoMode::Password);
        passwordEye = new QPushButton(rightPanel);
        passwordEye->setObjectName("passwordEye");
        passwordEye->setGeometry(QRect(665, 450, 42, 38));
        connectButton = new QPushButton(rightPanel);
        connectButton->setObjectName("connectButton");
        connectButton->setGeometry(QRect(108, 535, 610, 58));
        forgotButton = new QPushButton(rightPanel);
        forgotButton->setObjectName("forgotButton");
        forgotButton->setGeometry(QRect(525, 610, 193, 35));
        Login->setCentralWidget(centralwidget);
        statusbar = new QStatusBar(Login);
        statusbar->setObjectName("statusbar");
        Login->setStatusBar(statusbar);

        retranslateUi(Login);

        QMetaObject::connectSlotsByName(Login);
    } // setupUi

    void retranslateUi(QMainWindow *Login)
    {
        Login->setWindowTitle(QCoreApplication::translate("Login", "Dar el san3aa - Connexion", nullptr));
        topTeal->setText(QString());
        topOrange->setText(QString());
        brandTag->setText(QCoreApplication::translate("Login", "Connecter  \342\200\242  Produire  \342\200\242  R\303\251ussir", nullptr));
        threadDecoration->setText(QCoreApplication::translate("Login", "\343\200\260\343\200\260\343\200\260\343\200\260\343\200\260", nullptr));
        bottomOrange->setText(QString());
        bottomTeal->setText(QString());
        welcomeTitle->setText(QCoreApplication::translate("Login", "Bienvenue !", nullptr));
        welcomeSubtitle->setText(QCoreApplication::translate("Login", "Connectez-vous pour acc\303\251der \303\240 votre espace", nullptr));
        questionLabel->setText(QCoreApplication::translate("Login", "Vous \303\252tes :", nullptr));
        roleEmployee->setText(QCoreApplication::translate("Login", "\360\237\221\244   Employ\303\251", nullptr));
        roleAtelier->setText(QCoreApplication::translate("Login", "\360\237\217\255   Responsable Atelier", nullptr));
        roleCommande->setText(QCoreApplication::translate("Login", "\360\237\223\213   Responsable Commande", nullptr));
        userIcon->setText(QCoreApplication::translate("Login", "\360\237\221\244", nullptr));
        usernameEdit->setPlaceholderText(QCoreApplication::translate("Login", "Nom d'utilisateur", nullptr));
        lockIcon->setText(QCoreApplication::translate("Login", "\360\237\224\222", nullptr));
        passwordEdit->setPlaceholderText(QCoreApplication::translate("Login", "Mot de passe", nullptr));
#if QT_CONFIG(tooltip)
        passwordEye->setToolTip(QCoreApplication::translate("Login", "Afficher / masquer le mot de passe", nullptr));
#endif // QT_CONFIG(tooltip)
        passwordEye->setText(QCoreApplication::translate("Login", "\342\227\211", nullptr));
        connectButton->setText(QCoreApplication::translate("Login", "\342\207\245   Se connecter", nullptr));
        forgotButton->setText(QCoreApplication::translate("Login", "\360\237\224\222  Mot de passe oubli\303\251 ?", nullptr));
    } // retranslateUi

};

namespace Ui {
    class Login: public Ui_Login {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_LOGIN_H
