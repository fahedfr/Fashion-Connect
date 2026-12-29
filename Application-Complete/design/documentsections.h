#ifndef DOCUMENTSECTIONS_H
#define DOCUMENTSECTIONS_H

// =============================================================================
//  Document imprimable en sections (ex : fiche diagnostic d'une machine) : même page que le catalogue
//  des produits (bandeau pétrole, logo, ligne orange, page blanche, pied), puis des sections les unes sous
//  les autres : titre, cases « étiquette / valeur », liste à puces, tableau. Découpé en pages A4 tout seul
//  (un tableau coupé reprend sa ligne de titres sur la page suivante).
// =============================================================================

#include "tableauimprimable.h"

#include <functional>

class DocumentSections : public ProduitInterface::DocumentImprimable
{
public:
    struct Case { QString etiquette, valeur; QColor couleur; };
    struct Puce { QString texte; QColor couleur; };

    DocumentSections(const QString &titre, const QString &sousTitre, const QString &infos);

    void titreSection(const QString &texte);
    void cases(const QList<Case> &liste);                                       // une rangée de cases
    void puces(const QList<Puce> &liste);
    void texte(const QString &t, const QColor &couleur = QColor());
    void tableau(const QList<TableauImprimable::Colonne> &colonnes, const QList<TableauImprimable::Ligne> &lignes,
                 const QString &siVide = QString());
    void fin();   // à appeler après le dernier ajout : découpe en pages

    int nombrePages() const override { return qMax(1, int(m_pages.size())); }
    QString titreDocument() const override { return m_titre; }
    void dessinerPage(QPainter &p, int page) const override;
    QList<ExcelMaison::Feuille> feuillesExcel() const override;

private:
    QList<ExcelMaison::Rang> m_excel;   // la même chose, rang par rang, pour la version Excel
    int m_colonnesExcel = 2;
    struct Element { qreal hauteur; std::function<void(QPainter &, qreal y)> dessiner; int groupe = -1; bool repete = false; };
    QString m_titre, m_sousTitre, m_infos;
    QList<Element> m_elements;
    QList<QList<int>> m_pages;   // indices d'éléments (un indice négatif = titres de tableau répétés : -(i+1))
    int m_groupe = 0;
};

#endif // DOCUMENTSECTIONS_H
