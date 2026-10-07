#ifndef PLEINECRAN_H
#define PLEINECRAN_H

#include <QGridLayout>
#include <QKeySequence>
#include <QMainWindow>
#include <QShortcut>
#include <QWidget>

// Les pages sont dessinées pour 1280 x 820. L'application les agrandit à l'écran avec
// QT_SCALE_FACTOR (voir main.cpp) ; ici le contenu est simplement centré dans une fenêtre
// fenêtre agrandie dont le fond comble les éventuelles bandes (écran plus large que la maquette).
inline void centrerContenu(QMainWindow *fenetre, const QSize &taille)
{
    QWidget *contenu = fenetre->takeCentralWidget();
    if (!contenu) return;
    contenu->setFixedSize(taille);

    auto *cadre = new QWidget;
    cadre->setObjectName(QStringLiteral("cadrePleinEcran"));
    cadre->setAttribute(Qt::WA_StyledBackground, true);
    cadre->setStyleSheet(QStringLiteral("QWidget#cadrePleinEcran { background:#EAF3F3; }"));
    auto *grille = new QGridLayout(cadre);
    grille->setContentsMargins(0, 0, 0, 0);
    grille->addWidget(contenu, 0, 0, Qt::AlignCenter);
    fenetre->setCentralWidget(cadre);

    // F11 : plein écran facultatif <-> fenêtre agrandie (par défaut : fenêtre agrandie avec réduire / agrandir / fermer)
    new QShortcut(QKeySequence(Qt::Key_F11), fenetre, [fenetre] {
        if (fenetre->isFullScreen()) fenetre->showMaximized();
        else fenetre->showFullScreen();
    });
}

#endif // PLEINECRAN_H
