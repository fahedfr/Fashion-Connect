#include "dialogue.h"
#include "fenetres.h"      // fenêtres de message communes (module Design)

#include <QColor>
#include <QPalette>
#include <QWidget>

void Dialogue::paletteClaire(QWidget *w)
{
    QPalette p;
    p.setColor(QPalette::Window, QColor("#FAF6EF"));
    p.setColor(QPalette::WindowText, QColor("#16363A"));
    p.setColor(QPalette::Base, Qt::white);
    p.setColor(QPalette::AlternateBase, QColor("#FAF6EF"));
    p.setColor(QPalette::Text, QColor("#16363A"));
    p.setColor(QPalette::PlaceholderText, QColor("#5AA29B"));
    p.setColor(QPalette::Button, Qt::white);
    p.setColor(QPalette::ButtonText, QColor("#13878A"));
    p.setColor(QPalette::BrightText, Qt::white);
    p.setColor(QPalette::Highlight, QColor("#C4ECE2"));
    p.setColor(QPalette::HighlightedText, QColor("#13878A"));
    p.setColor(QPalette::ToolTipBase, Qt::white);
    p.setColor(QPalette::ToolTipText, QColor("#16363A"));
    p.setColor(QPalette::Light, Qt::white);
    p.setColor(QPalette::Midlight, QColor("#E4EFEA"));
    p.setColor(QPalette::Mid, QColor("#C4ECE2"));
    p.setColor(QPalette::Dark, QColor("#C4ECE2"));
    p.setColor(QPalette::Shadow, QColor("#5AA29B"));
    p.setColor(QPalette::Link, QColor("#13878A"));
    for (QPalette::ColorGroup g : {QPalette::Disabled}) {
        p.setColor(g, QPalette::Text, QColor("#5AA29B"));
        p.setColor(g, QPalette::ButtonText, QColor("#5AA29B"));
        p.setColor(g, QPalette::WindowText, QColor("#5AA29B"));
    }
    w->setPalette(p);
    w->setProperty("paletteModule", true);   // convertie par le mode sombre (module Paramètres)
}


// Petites fenêtres (message, confirmation) : une seule fenêtre commune à tous les modules
// (design/fenetres.cpp : bandeau en dégradé, coins arrondis, tailles compactes)
void Dialogue::message(QWidget *parent, const QString &titre, const QString &texte, const QString &type)
{
    Fenetre::Type t = Fenetre::Info;
    if (type == "succes") t = Fenetre::Succes;
    if (type == "alerte") t = Fenetre::Alerte;
    if (type == "erreur") t = Fenetre::Erreur;
    Fenetre::message(parent, titre, texte, t);
}

bool Dialogue::confirmer(QWidget *parent, const QString &titre, const QString &texte, const QString &oui, bool danger)
{
    return Fenetre::confirmer(parent, titre, texte, oui, danger);
}

