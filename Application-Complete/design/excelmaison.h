#ifndef EXCELMAISON_H
#define EXCELMAISON_H

// =============================================================================
//  Export Excel commun (.xlsx écrit directement, pas besoin d'Excel) aux couleurs de l'appli,
//  et son aperçu dans la page « Imprimer » : même titre, mêmes colonnes et mêmes couleurs que le PDF.
// =============================================================================

#include <QColor>
#include <QFont>
#include <QImage>
#include <QList>
#include <QString>

namespace ExcelMaison {

struct Cellule {
    QString texte;    // "\n" = retour à la ligne dans la case
    QColor couleur;   // invalide = couleur normale
    bool gras = false;
};

enum Genre { Titre, SousTitre, Section, Entete, Ligne, Texte, Vide };

struct Rang {
    Genre genre = Ligne;
    QList<Cellule> cellules;
};

struct Feuille {
    QString nom;              // nom de l'onglet (31 caractères au plus)
    QList<double> largeurs;   // largeur de chaque colonne, en caractères
    QList<Rang> rangs;
    int colonnes() const;
};

bool ecrire(const QString &chemin, const QList<Feuille> &feuilles, QString *erreur);

// Aperçu d'une feuille telle qu'Excel l'affichera (lettres de colonnes, numéros de lignes, onglets en bas).
// Retour à la ligne d'une cellule : entre les mots, sauf si un mot (un e-mail...) est plus large que la cellule
int retourLigne(const QString &texte, const QFont &police, double largeur);
QImage apercu(const QList<Feuille> &feuilles, int indexFeuille, int largeurPx, double dpr = 1.0);

} // namespace ExcelMaison

#endif // EXCELMAISON_H
