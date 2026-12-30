#ifndef ACCUEILINTERFACE_H
#define ACCUEILINTERFACE_H

#include "accueil.h"
#include <QWidget>
#include <functional>
#include <QDialog>
#include <QPixmap>

//  MODULE ACCUEIL - partie GRAPHIQUE (interface)
//
//  Organisation du module Accueil (dossier accueil/) :
//    - accueil.h / accueil.cpp                   : partie MÉTIER, classe Accueil
//                                                  (requêtes SQL : chiffres du tableau de bord, activité récente)
//    - accueilinterface.h / accueilinterface.cpp : partie GRAPHIQUE
//                                                  (cartes, liens vers les modules, placement plein écran)
//
//  Les méthodes de la page (initialiserModuleAccueil, actualiserAccueil, placerElementsAccueil)
//  sont déclarées dans mainwindow.h (zone MODULE ACCUEIL) et écrites dans accueilinterface.cpp.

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

//  MODULE ACCUEIL - partie GRAPHIQUE : « Ma liste à faire »
//
//  Fenêtre qui s'ouvre après la connexion, pour TOUS les postes : le planning du jour, ce que la
//  personne a à faire (selon ses droits), et les rappels qu'elle s'est écrits.
//    - rond à gauche : « Fait » (la note passe en bas, « Annuler » la remet) ;
//      un bouton propose alors la vraie mise à jour : « Marquer livrée », « Noter l'entretien »...
//    - clic sur la ligne : la fiche s'ouvre dans son module ;
//    - cloche : « Dans 1 heure », « Demain matin »... l'application prévient à l'heure dite ;
//    - le mètre ruban du haut avance avec ce qui est fait.
//  Clavier : Tab et flèches pour les lignes, Espace = fait, Entrée = ouvrir, R = rappel, Échap = fermer.
//
//  Les notes viennent de NotesAFaire::maListe() (notesafaire.h). Ouverte par MainWindow::ouvrirMaListe().

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QVBoxLayout;
class EnteteListe;
class LigneTache;

class MaListe : public QDialog
{
public:
    // connexion : ouverte toute seule (« Commencer », « Ne plus l'ouvrir aujourd'hui »)
    MaListe(QWidget *parent, const QString &prenom, const QList<NoteAFaire> &notes, bool connexion);

    std::function<void(const NoteAFaire &)> ouvrirFiche;        // la fenêtre se ferme, la fiche s'ouvre
    std::function<void(const NoteAFaire &)> mettreAJourFiche;   // « Marquer livrée »... puis la liste est relue
    std::function<void()> change;                               // note faite, remise ou ajoutée : le mur suit
    std::function<void()> rappelsChanges;                       // la minuterie des rappels est remise à l'heure
    std::function<void()> toutFait;                             // fermée avec une liste entièrement faite

    static const int LARGEUR = 620;

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void keyPressEvent(QKeyEvent *) override;

private:
    void construire(bool connexion);
    void remplir();                    // lignes : à faire maintenant, bientôt, ensuite, fait aujourd'hui
    void relire();                     // relit la base, puis remplir()
    void majAvancement();
    void cocher(LigneTache *ligne, bool fait);
    void choisirRappel(LigneTache *ligne);
    void ajouterRappelPerso();
    void titreSection(const QString &texte, int nombre);
    LigneTache *ajouterLigne(const NoteAFaire &n, bool fait, bool reglee);

    QString m_prenom;
    QList<NoteAFaire> m_notes;
    QList<LigneTache *> m_lignes;
    EnteteListe *m_entete = nullptr;
    QScrollArea *m_defilement = nullptr;
    QWidget *m_contenu = nullptr;
    QVBoxLayout *m_pile = nullptr;
    QLineEdit *m_saisie = nullptr;
    QPushButton *m_jour = nullptr;
    int m_choixJour = 0;               // 0 aujourd'hui, 1 demain, 2 dans une semaine, 3 sans date
    bool m_toutVoir = false;
    bool m_coche = false;              // une note au moins cochée ici : la fête, une seule fois
    QPixmap m_fond;                    // ombre et carte, dessinées une fois
};

#endif // ACCUEILINTERFACE_H
