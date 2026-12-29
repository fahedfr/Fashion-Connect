#ifndef CALENDRIERSEMAINE_H
#define CALENDRIERSEMAINE_H

// =============================================================================
//  Calendrier de la semaine (plannings Employés et Équipements) : jours en colonnes, heures en lignes,
//  chaque créneau est une carte de couleur unie (pas de dégradé) avec son titre, ses heures et les
//  initiales de la personne. En haut de chaque jour, une bande « journée » pour ce qui n'a pas d'heure
//  (entretien prévu, livraison). Le trait orange marque l'heure actuelle.
//  Clic sur une carte : action ; double-clic sur une case vide : ajouter à ce jour / cette heure.
// =============================================================================

#include <QColor>
#include <QDate>
#include <QList>
#include <QPointer>
#include <QString>
#include <QTime>
#include <QVariant>
#include <QWidget>

#include <functional>

class QTimer;

struct EvenementCalendrier {
    QDate jour;
    QTime debut, fin;          // invalides = toute la journée (bande du haut)
    QString titre, detail;     // titre en gras, détail en dessous (heures ajoutées automatiquement)
    QStringList initiales;     // pastilles rondes (une par personne)
    QColor couleur;            // couleur d'accent ; le fond est la même couleur, très claire
    QString infobulle;
    QVariant donnee;           // rendu au clic
};

class CalendrierSemaine : public QWidget
{
public:
    explicit CalendrierSemaine(QWidget *parent = nullptr);

    void setSemaine(const QDate &lundi, int nbJours = 6);   // lundi -> samedi
    void setHeures(int premiere, int derniere);              // ex : 7 -> 20
    void setEvenements(const QList<EvenementCalendrier> &evenements);
    QDate lundi() const { return m_lundi; }
    // Mode liste : pas d'axe des heures, les cartes de chaque jour sont empilées dans l'ordre des heures
    // (vue de toute l'équipe, où tout le monde travaille en même temps)
    void setModeListe(bool liste);

    std::function<void(const EvenementCalendrier &)> clicEvenement;
    std::function<void(const QDate &, const QTime &)> doubleClicVide;

    QSize sizeHint() const override { return {900, 640}; }

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;
    bool event(QEvent *e) override;

private:
    struct Place { int index; QRectF rect; };
    void calculer();
    QRectF zoneGrille() const;
    qreal margeGauche() const;
    qreal yHeure(const QTime &t) const;
    int evenementSous(const QPointF &p) const;

    QDate m_lundi;
    bool m_liste = false;
    int m_nbJours = 6, m_premiere = 7, m_derniere = 20;
    QList<EvenementCalendrier> m_ev;
    QList<Place> m_places;
    int m_survol = -1;
    qreal m_hauteurBande = 0;
    QTimer *m_minuteur = nullptr;   // trait de l'heure actuelle (une fois par minute, seulement affiché)
};

#endif // CALENDRIERSEMAINE_H
