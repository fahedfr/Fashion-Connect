#include "login.h"
#include <QApplication>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setWindowIcon(QIcon(":/icons/app_icon.png"));   // icône de toutes les fenêtres

    Login w;
    w.show();

    return a.exec();
}
