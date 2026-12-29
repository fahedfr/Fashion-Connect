#ifndef PDFMAISON_H
#define PDFMAISON_H

// =============================================================================
//  PDF « maison » : même en-tête que le catalogue des produits dans tous les PDF faits en HTML
//  (bandeau pétrole avec le logo blanc, titre, ligne orange, page blanche, pied de page).
// =============================================================================

#include <QString>

namespace PdfMaison {

// bandeau du haut : logo, titre, sous-titre (« Dar el san3aa · ... »), infos (« Édité le ... · 12 fournisseur(s) »)
QString entete(const QString &titre, const QString &infos, const QString &sousTitre = QString());
// début d'un tableau : ligne d'en-tête pétrole, texte blanc
QString debutTableau(const QStringList &colonnes);
// couleur d'une ligne (une sur deux, très légère sur fond blanc)
QString fondLigne(int ligne);
// pied de page
QString pied();

}

#endif // PDFMAISON_H
