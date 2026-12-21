// MODULES ACCUEIL + PRODUIT + COMMANDE (un dossier par module) - Dar el san3aa : version autonome (style liquide)
#ifndef FUSION_COMMANDE_COMMANDECHART_H_DARSAN3A
#define FUSION_COMMANDE_COMMANDECHART_H_DARSAN3A
#include "darsan3a.h"
#include "produit.h"
#include "commande.h"

// =============================================================================
//  commande/commandechart.h
// =============================================================================
#ifndef COMMANDECHART_H
#define COMMANDECHART_H

#include <QColor>
#include <QString>
#include <QVector>
#include <QWidget>

#include <functional>

// =============================================================================
//  CommandeChart : graphique « Répartition des commandes » du module Commande
//
//  Anneau dessiné avec QPainter (aucune dépendance à QtCharts) :
//    - une part par statut (Livrées, Préparation, En cours, Annulées)
//    - le total au centre, la part survolée s'agrandit et s'affiche au centre
// =============================================================================
class CommandeChart : public QWidget
{
public:
    explicit CommandeChart(QWidget *parent = nullptr);

    void setData(int livrees, int preparation, int enCours, int annulees);
    int total() const;

    // Légende HTML (couleur, nom, pourcentage, nombre) pour un QLabel
    QString legendeHtml() const;

    // clic sur le graphique (statistiques détaillées)
    void setClic(std::function<void()> f) { m_clic = std::move(f); }

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    struct Part
    {
        QString nom;
        QColor couleur;
        int n = 0;
    };
    QVector<Part> m_parts;
    int m_survol = -1;                 // part sous la souris (-1 = aucune)
    std::function<void()> m_clic;

    QRectF zoneAnneau() const;
    int partSous(const QPointF &pos) const;
};

#endif // COMMANDECHART_H

#endif // FUSION_COMMANDE_COMMANDECHART_H_DARSAN3A
