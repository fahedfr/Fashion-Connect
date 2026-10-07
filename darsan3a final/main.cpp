#include "authentification.h"
#include "login.h"

#include <QApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QScreen>
#include <QtGlobal>

// Les pages font 1280 x 820 : on calcule le facteur qui les fait remplir l'écran (agrandi ou réduit),
// proportions gardées. Il doit être connu avant la création de QApplication, d'où la petite
// application « sonde » qui lit la taille de l'écran. QT_SCALE_FACTOR déjà défini = choix de l'utilisateur.
static void ajusterEchelle(int &argc, char **argv)
{
    if (qEnvironmentVariableIsSet("QT_SCALE_FACTOR")) return;

    QSize ecran;
    {
        QGuiApplication sonde(argc, argv);
        if (const QScreen *s = QGuiApplication::primaryScreen())
            ecran = s->availableSize() - QSize(0, 40);   // zone utile : sans barre des tâches ni barre de titre
    }
    if (ecran.isEmpty()) return;

    const double facteur = qMin(ecran.width() / 1280.0, ecran.height() / 820.0);
    qputenv("QT_SCALE_FACTOR", QByteArray::number(facteur, 'f', 3));
}

int main(int argc, char *argv[])
{
    ajusterEchelle(argc, argv);

    QApplication a(argc, argv);
    QCoreApplication::setOrganizationName("ESPRIT");
    QCoreApplication::setApplicationName("DarElSan3aa");   // dossier des données : %APPDATA%/ESPRIT/DarElSan3aa
    a.setWindowIcon(QIcon(":/icons/app_icon.png"));        // icône de toutes les fenêtres

    Authentification auth;                                  // comptes + employés (fichier JSON)

    Login w(&auth);
    w.showMaximized();

    return a.exec();
}
