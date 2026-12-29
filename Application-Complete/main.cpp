#include "mainwindow.h"
#include "connection.h"
#ifdef AVEC_CONNEXION
#include "login.h"
#endif
#ifdef AVEC_EMPLOYE
#include "employeinterface.h"
#endif
#include "langue.h"
#ifdef AVEC_INTRO
#include "intro.h"
#endif
#include "parametres.h"   // module Paramètres : réglages par utilisateur, sons, mode sombre
#include "design.h"       // module Design : polices et palette « Atelier »
#include "cadre.h"        // module Design : même cadre pour toutes les fenêtres + relief 3D des cartes
#include <QApplication>
#include <QIcon>
#include <QColorDialog>
#include <QDialog>
#include <QFileDialog>
#include <QGuiApplication>
#include <QInputDialog>
#include <QMessageBox>
#include <QPrintDialog>
#include <QProgressDialog>
#include <QScreen>
#include <QSqlDatabase>
#include <QSqlError>
#include <QEvent>
#include <QWidget>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
// Barres de titre : claires (même avec le thème sombre de Windows), ou sombres quand l'utilisateur
// a choisi le mode sombre dans « Mon profil » (module Paramètres).
class BarreTitreClaire : public QObject
{
protected:
    bool eventFilter(QObject *objet, QEvent *evenement) override
    {
        if (evenement->type() == QEvent::Show || evenement->type() == QEvent::WinIdChange) {
            auto *w = qobject_cast<QWidget *>(objet);
            if (w && w->isWindow() && w->testAttribute(Qt::WA_WState_Created)) {
                ModeSombre::barreTitre(w);   // claire, ou sombre si l'utilisateur a choisi le mode sombre
            }
        }
        return QObject::eventFilter(objet, evenement);
    }
};
#endif

// Toutes les fenêtres (QDialog) de tous les modules : à l'affichage, elles prennent leur taille voulue
// (propriété « tailleVoulue », sinon la taille donnée par le module), jamais plus petite que leur contenu ni plus
// grande que l'écran, et elles sont recentrées sur la fenêtre parente, entièrement visibles.
// Corrige les fenêtres qui s'ouvraient toutes petites (taille calculée d'après une petite fenêtre parente)
// ou qui dépassaient de l'écran (portable, zoom de Windows à 125 / 150 %).
class FenetresDansEcran : public QObject
{
protected:
    bool eventFilter(QObject *objet, QEvent *evenement) override
    {
        if (evenement->type() != QEvent::Show) return QObject::eventFilter(objet, evenement);
        auto *d = qobject_cast<QDialog *>(objet);
        if (!d || !d->isWindow() || qobject_cast<QMessageBox *>(d) || qobject_cast<QFileDialog *>(d)
            || qobject_cast<QPrintDialog *>(d) || qobject_cast<QColorDialog *>(d) || qobject_cast<QProgressDialog *>(d)
            || qobject_cast<QInputDialog *>(d) || d->property("fenetreAjustee").toBool())
            return QObject::eventFilter(objet, evenement);
        d->setProperty("fenetreAjustee", true);   // une seule fois : l'utilisateur peut ensuite la redimensionner
        QWidget *parent = d->parentWidget() ? d->parentWidget()->window() : nullptr;
        QScreen *ecran = parent && parent->isVisible() && parent->screen() ? parent->screen() : d->screen();
        if (!ecran) ecran = QGuiApplication::primaryScreen();
        if (!ecran) return QObject::eventFilter(objet, evenement);
        const QRect zone = ecran->availableGeometry();
        QSize voulu = d->property("tailleVoulue").toSize();
        if (!voulu.isValid()) voulu = d->size();
        voulu = voulu.expandedTo(d->minimumSizeHint());              // jamais plus petite que le contenu
        const QSize taille(qMin(voulu.width(), zone.width() - 24),   // ni plus grande que l'écran (barre de titre)
                           qMin(voulu.height(), zone.height() - 48));
        if (taille != d->size()) d->resize(taille);
        // centrée sur la fenêtre parente (sinon sur l'écran), entièrement dans l'écran
        const QPoint centre = parent && parent->isVisible() ? parent->frameGeometry().center() : zone.center();
        QRect g(QPoint(0, 0), taille + QSize(0, 32));
        g.moveCenter(centre);
        if (g.right() > zone.right()) g.moveRight(zone.right());
        if (g.bottom() > zone.bottom()) g.moveBottom(zone.bottom());
        if (g.left() < zone.left()) g.moveLeft(zone.left());
        if (g.top() < zone.top()) g.moveTop(zone.top());
        d->move(g.topLeft());
        return QObject::eventFilter(objet, evenement);
    }
};

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    // application claire même si Windows est en thème sombre (pas de fond ni de barre de titre noirs)
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "windows:darkmode=0");
#endif
    QApplication a(argc, argv);
    Parametres::appliquerZoomAuDemarrage();   // dernier zoom choisi (avant toute fenêtre)
    a.setWindowIcon(QIcon(":/icons/icone_app.png"));
    Design::chargerPolices();   // module Design : Manrope (texte), Playfair (titres), Lemonada (arabe)
    {
        QFont texte("DS Manrope");   // police de toute l'application (celle de la carte de visite)
        texte.setPixelSize(13);
        texte.setStyleStrategy(QFont::PreferAntialias);
        a.setFont(texte);
    }   // logo Dar el san3aa : icône de toutes les fenêtres (barre des tâches)
    Langue::initialiser(a);   // module Langue : français / arabe (dernière langue choisie)
    Parametres::initialiser(a);   // module Paramètres : derniers réglages du poste (sons, mode clair / sombre)
    Sons::precharger();           // effets sonores lus une fois (intro, notifications, fête)
    a.installEventFilter(new FenetresDansEcran);   // taille et position des fenêtres de tous les modules
    Cadre::installer(a);                           // mêmes boutons / mêmes positions dans toutes les fenêtres, relief 3D
#ifdef Q_OS_WIN
    a.installEventFilter(new BarreTitreClaire);
#endif

    // 0) Intro animée : l'écran s'affiche tout de suite (fond seul), l'animation démarre
    //    une fois la base ouverte et la fenêtre principale construite (rien ne se fige pendant l'animation)
#ifdef AVEC_INTRO
    Intro *intro = new Intro;
    intro->afficher();
    a.processEvents();
#endif

    // 1) Connexion Oracle (Singleton)
    Connection& c = Connection::createInstance();
    bool test = c.createConnection();
    if (!test)   // plus de boîte de dialogue : l'intro l'indique, le détail reste dans la console
        qWarning("Connexion Oracle impossible (DSN: DS_Projet2A) : %s",
                 qPrintable(QSqlDatabase::database().lastError().text()));

    // 2) Fenêtre unique (mainwindow.ui) : démarre sur la page de connexion
    MainWindow w;

    // 3) Modules branchés sur la fenêtre : appels de fonction faits ici
#ifdef AVEC_CONNEXION
    Login *login = new Login(w.interfaceUtilisateur(), &w);       // login.cpp
    w.integrerLogin(login);
#endif
#ifdef AVEC_EMPLOYE
    EmployeInterface *employe = new EmployeInterface(w.interfaceUtilisateur(), &w); // employe/employeinterface.cpp
    w.integrerEmploye(employe);
#endif
    Parametres::installerRaccourcisZoom(&w);   // zoom comme dans un navigateur : Ctrl + / Ctrl - / Ctrl 0, Ctrl + molette

#ifndef AVEC_INTRO
    if (!test)
        qWarning("Base Oracle non connectée : les listes resteront vides.");
#endif
#ifndef AVEC_CONNEXION
    // module seul, sans page de connexion : il s'ouvre directement (compte administrateur)
    w.showMaximized();
    QMetaObject::invokeMethod(&w, "ouvrirApplication", Qt::QueuedConnection, Q_ARG(QString, QStringLiteral("admin")));
#endif
#ifdef AVEC_INTRO
    // 4) La fenêtre principale apparaît derrière le rideau de vagues, puis l'intro s'efface
    QObject::connect(intro, &Intro::ecranCouvert, &w, [&w]() {
        w.showMaximized();
    });
    QObject::connect(intro, &Intro::terminee, &w, [&w]() {
        w.raise();
        w.activateWindow();
    });
    // rapidité : les feuilles de style de toutes les pages sont appliquées maintenant, avant l'animation,
    // et pas au milieu de la vague (sinon l'intro se fige un instant quand la fenêtre apparaît)
    w.ensurePolished();
    a.processEvents();
    intro->setEtatBase(test);
    intro->demarrer();
#endif

    return a.exec();
}
