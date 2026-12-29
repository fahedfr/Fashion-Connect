#ifndef MALISTE_H
#define MALISTE_H

// =============================================================================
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
// =============================================================================

#include "notesafaire.h"

#include <QDialog>
#include <QPixmap>
#include <functional>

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

#endif // MALISTE_H
