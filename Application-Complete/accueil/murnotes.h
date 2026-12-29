#ifndef MURNOTES_H
#define MURNOTES_H

// =============================================================================
//  MODULE ACCUEIL - partie GRAPHIQUE : le mur de notes « à faire »
//
//  Des notes en papier épinglées sur un tableau de patronage, une couleur par sorte de travail.
//    - attraper une note   : l'épingle tombe, la note pend sous le curseur et se balance ;
//    - la lâcher sur le mur : elle se repique (sa nouvelle place est gardée) ;
//    - la lancer, ou la lâcher sur le panier : elle se froisse et tombe dedans = « c'est fait » ;
//    - cocher le rond (ou touche Suppr)      : pareil, sans la souris ;
//    - cliquer dessus (ou touche Entrée)     : ouvre la fiche ;
//    - cliquer sur le panier                 : les notes jetées, à remettre au mur.
//  Après chaque note jetée, un message propose « Annuler » et la vraie mise à jour de la fiche.
//
//  Rapidité : chaque note est dessinée une seule fois (image), le minuteur ne tourne que pendant
//  un mouvement et seule la zone qui bouge est redessinée. Rien ne bouge quand on ne touche à rien.
//  Les données sont dans notesafaire.h / notesafaire.cpp.
// =============================================================================

#include "notesafaire.h"

#include <QWidget>
#include <functional>

class QButtonGroup;
class QHBoxLayout;
class QPushButton;
class ToileNotes;

class MurNotes : public QWidget
{
public:
    explicit MurNotes(QWidget *parent = nullptr);

    // rejouer : les notes se piquent l'une après l'autre ; relire = false : les mêmes notes, sans relire la base
    void recharger(bool rejouer = false, bool relire = true);
    void nouvelleNote();                       // bouton « + Nouvelle note »

    std::function<void(const NoteAFaire &)> ouvrirFiche;        // clic sur une note
    std::function<void(const NoteAFaire &)> mettreAJourFiche;   // bouton du message (« Marquer livrée »...)
    std::function<void()> murVide;                              // la dernière note vient d'être jetée
    std::function<void(int total, int urgentes)> compte;        // sous-titre de la carte

private:
    friend class ToileNotes;
    void majFiltres();
    void ouvrirCorbeille();
    void modifierPerso(NoteAFaire n);

    ToileNotes *m_toile = nullptr;
    QHBoxLayout *m_lyFiltres = nullptr;
    QButtonGroup *m_groupe = nullptr;
    QList<QPushButton *> m_filtres;            // Tout, puis un par genre
    QPushButton *m_autres = nullptr;           // « Voir les 6 autres »
    int m_filtre = -1;                         // -1 : tout
};

#endif // MURNOTES_H
