#ifndef TABLEAUIMPRIMABLE_H
#define TABLEAUIMPRIMABLE_H

// =============================================================================
//  Liste imprimable (clients, fournisseurs, équipements) : même page que le catalogue des produits
//  (bandeau pétrole, logo blanc, ligne orange, page blanche, pied de page), avec un tableau découpé
//  en pages A4. Elle s'imprime avec la même page « Imprimer » que Produits : aperçu à gauche,
//  Réglages à droite (contenu, exemplaires, format PDF / PNG / imprimante), Annuler / Imprimer en bas.
// =============================================================================

#include "produitinterface.h"

#include <QColor>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

class QWidget;

class TableauImprimable : public ProduitInterface::DocumentImprimable
{
public:
    struct Colonne {
        QString titre;
        double part;          // part de la largeur (les parts sont normalisées)
        bool centre = false;
    };
    struct Cellule {
        QString texte;        // "\n" pour plusieurs lignes
        QColor couleur;       // invalide = couleur du texte normale
        bool gras = false;
    };
    using Ligne = QList<Cellule>;

    TableauImprimable(const QString &titre, const QString &sousTitre, const QString &infos,
                      const QList<Colonne> &colonnes, const QList<Ligne> &lignes,
                      const QString &resume = QString());

    int nombrePages() const override { return int(m_pages.size()); }
    QString titreDocument() const override { return m_titre; }
    void dessinerPage(QPainter &p, int page) const override;
    QList<ExcelMaison::Feuille> feuillesExcel() const override;
    // conversion commune (aussi utilisée par les documents en sections)
    static QList<ExcelMaison::Cellule> versExcel(const Ligne &l);

private:
    double hauteurLigne(const Ligne &l) const;
    QString m_titre, m_sousTitre, m_infos, m_resume;
    QList<Colonne> m_colonnes;
    QList<Ligne> m_lignes;
    QList<QPair<int, int>> m_pages;   // première ligne, nombre de lignes
};

// Ouvre la page « Imprimer » par-dessus « hote » (toute sa surface), comme « Imprimer le catalogue ».
// options : widgets de la carte Réglages (ex : « Contenu ») ; chaque changement d'une QComboBox d'options
// recalcule l'aperçu. aGauche (facultatif) : carte posée à gauche de l'aperçu (ex : clients à choisir).
// Renvoie la fonction qui recalcule l'aperçu (vide si la page est déjà ouverte).
std::function<void()> ouvrirImpressionListe(QWidget *hote, const QString &titre, const QString &sousTitre, const QString &pastille,
                           const QList<QWidget *> &options, const ProduitInterface::CreerDocument &creer,
                           const QString &nomFichier, QWidget *aGauche = nullptr);

#endif // TABLEAUIMPRIMABLE_H
