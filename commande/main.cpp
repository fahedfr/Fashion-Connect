#include "commande.h"
#include "pleinecran.h"

#include <QApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QScreen>
#include <QtGlobal>

// La page fait 1280 x 820 : on calcule le facteur qui la fait remplir l'écran (agrandie ou réduite),
// proportions gardées. Il doit être connu avant la création de QApplication.
// QT_SCALE_FACTOR déjà défini = choix de l'utilisateur.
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
    a.setWindowIcon(QIcon(":/icons/app_icon.png"));

    Commande w;
    centrerContenu(&w, QSize(1280, 820));   // la page reste centrée, le fond comble les bandes
    w.showMaximized();

    return a.exec();
}
