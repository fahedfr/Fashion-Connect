#ifndef COMMANDEINTERFACE_H
#define COMMANDEINTERFACE_H

#include <QColor>
#include <QString>
#include <QVector>
#include <QWidget>
#include <functional>
#include <QDate>
#include <QList>
#include <QStringList>

//  CommandeChart : graphique « Répartition des commandes » du module Commande
//
//  Anneau dessiné avec QPainter (aucune dépendance à QtCharts) :
//    - une part par statut (Livrées, Préparation, En cours, Annulées)
//    - le total au centre, la part survolée s'agrandit et s'affiche au centre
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

//  MODULE COMMANDE - les 3 listes de la page Commandes : Commandes | Ventes | Livraisons
//  Un seul tableau, un seul style : chaque onglet donne seulement ses lignes (LigneListe).

// Une étape cliquable d'une vente ou d'une livraison
struct EtapeListe
{
    QString texte, etat;               // fait, courant, encours, alerte, refus ou attente (DevisUi::etapeVente)
    QString icone, aide;
    std::function<void()> action;
};

// Une ligne, quel que soit l'onglet
struct LigneListe
{
    QString commande, devis;           // CMD-012 (vide : devis pas encore confirmé), DV-004
    QString numero, sousNumero;        // 1re colonne
    QString client, adresse;
    QString statut, paiement, livreur, livraison, fabrication;
    QString bulleMontant, gps;
    QDate date;                        // date de la commande, du devis ou de la livraison prévue
    double montantHt = 0;
    bool alerte = false;               // livraison en retard : 2e ligne en rouge
    QStringList filtres;               // choix du filtre (« En cours », « À fabriquer », « En retard »...)
    QList<EtapeListe> etapes;
    QString recherche() const
    {
        return QStringList{numero, sousNumero, commande, client, adresse, statut, livreur, livraison}.join(' ');
    }
};

#endif // COMMANDEINTERFACE_H
