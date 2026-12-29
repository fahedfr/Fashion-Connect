#ifndef EQUIPEMENTINTERFACE_H
#define EQUIPEMENTINTERFACE_H

// MODULE ÉQUIPEMENTS - partie GRAPHIQUE (interface)
//   MachineDessin · CalendrierPlanning (dessins QPainter) · CadenasDialog · PiecesDialog ·
//   PlanningDialog (fenêtres) · DonutRepartition (graphique « Répartition par état »)
// Les méthodes de la page Équipements (MainWindow, déclarées dans mainwindow.h) sont dans
// equipementinterface.cpp. La partie métier (SQL) est dans equipement.h / equipement.cpp.

#include "equipement.h"

#include <QDate>
#include <QDateTime>
#include <QDialog>
#include <QHash>
#include <QList>
#include <QMap>
#include <QPainterPath>
#include <QPair>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QWidget>
#include <functional>

// =============================================================================
// MachineDessin
// =============================================================================

// Dessin d'une machine (QPainter) dont les pièces d'usure sont colorées selon leur niveau :
// vert / orange / rouge (le rouge clignote). Trois dessins : couture, fer à repasser, coupe.
// Chaque pièce est placée sur le dessin d'après son nom (« Aiguille gauche » -> emplacement des aiguilles).
// Survol : l'emplacement s'éclaire ; clic : signal pieceCliquee().
// Le dessin est fait dans un repère fixe de 720 x 430, mis à l'échelle du widget.
class MachineDessin : public QWidget
{
    Q_OBJECT

public:
    enum Forme { Couture, Fer, Coupe };

    explicit MachineDessin(QWidget *parent = nullptr);

    static Forme formePourType(const QString &typeEquipement);
    void setForme(Forme forme);
    void setPieces(const QList<Piece> &pieces);
    void setMarque(const QString &marque);          // écrite sur le bras de la machine à coudre
    void setSelection(const QString &nomPiece);
    QString selection() const { return m_selection; }
    // Emplacement du dessin d'une pièce (vide : la pièce n'est que dans la liste)
    QString emplacementDe(const QString &nomPiece) const;

signals:
    void pieceCliquee(const QString &nomPiece);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    struct Emplacement {
        QString cle;            // nom affiché quand il y a plusieurs pièces (« Aiguilles »)
        QStringList motsCles;   // une pièce va ici si son nom contient un de ces mots
        bool toujours;          // dessiné même sans pièce (partie de la silhouette)
        QPainterPath forme;     // ce qui est dessiné
        QPainterPath clic;      // forme élargie : plus facile à viser
        QRectF etiquette;       // pastille avec le nom
        QPointF ancre;          // point de la forme relié à l'étiquette
    };

    void ajouter(const QString &cle, const QStringList &motsCles, bool toujours, const QPainterPath &forme,
                 const QRectF &etiquette, const QPointF &ancre);
    void construireEmplacements();
    void dessinerFond(QPainter &p);      // silhouette, derrière les pièces
    void dessinerDevant(QPainter &p);    // détails par-dessus les pièces
    QTransform repere() const;           // repère du dessin -> pixels du widget
    QString emplacementSous(const QPointF &posWidget) const;
    QStringList piecesDe(const QString &cle) const;
    QColor couleurDe(const QString &cle) const;

    Forme m_forme = Couture;
    QList<Emplacement> m_emplacements;
    QList<Piece> m_listePieces;
    QString m_marque;
    QString m_survol;       // emplacement survolé
    QString m_selection;    // pièce choisie
    bool m_clignote = false;
    QTimer m_minuterie;
};

// =============================================================================
// QComboBox
// =============================================================================

class QComboBox;
class QLabel;
class QLineEdit;

// Petite fenêtre « Poser un cadenas » : technicien, raison, code secret (4 chiffres, saisi deux fois).
// Elle ne touche pas à la base : la page Équipements lit les valeurs puis appelle Cadenas::poser().
class CadenasDialog : public QDialog
{
    Q_OBJECT

public:
    CadenasDialog(const QString &nomMachine, const QList<QPair<int, QString>> &techniciens,
                  QWidget *parent = nullptr);
    // Retrait : seulement le code secret (même fenêtre, même cadenas 3D)
    CadenasDialog(const QString &nomMachine, const QString &details, QWidget *parent = nullptr);

    int idTechnicien() const;
    QString raison() const;
    QString code() const;

    static void ajouterBoutonVoirCode(QLineEdit *champ);   // bouton « œil » : montrer / cacher le code

private slots:
    void valider();   // contrôle de saisie avant de fermer avec « Accepted »

private:
    void construire(const QString &titre, const QString &aide, const QList<QWidget *> &champs,
                     const QString &texteValider);
    bool m_retrait = false;
    QComboBox *m_technicien = nullptr;
    QLineEdit *m_raison = nullptr;
    QLineEdit *m_code = nullptr;
    QLineEdit *m_confirmation = nullptr;
    QLabel *m_erreur = nullptr;
};

// =============================================================================
// MachineDessin
// =============================================================================

class MachineDessin;
class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;
class QSpinBox;

// Fenêtre « Pièces » d'une machine : le dessin à gauche ; à droite la liste de toutes ses pièces
// et le détail de la pièce choisie. On peut ajouter / supprimer des pièces et, si le modèle
// n'est pas dans le catalogue, l'y enregistrer avec ses pièces.
// Elle relit la table PIECE après chaque opération.
class PiecesDialog : public QDialog
{
    Q_OBJECT

public:
    // modele : nullptr si inconnu ; modeleSaisi : référence tapée dans la fiche mais pas reconnue
    PiecesDialog(const Equipement &equipement, const Modele *modele, bool sousCadenas,
                 const QString &modeleSaisi = QString(), QWidget *parent = nullptr);

    QString erreur() const { return m_erreur; }   // vide si les pièces ont pu être lues

private slots:
    void pieceChangee();
    void enregistrerDuree();
    void ajouterPiece();
    void supprimerPiece();
    void enregistrerModele();

private:
    bool charger();            // relit les pièces de la machine
    void remplirListe();
    void majResume();
    void majDetail();
    void choisir(const QString &nomPiece);
    int indexSelection() const;

    Equipement m_equipement;
    QString m_libelleModele;   // « Juki DDL-8700 » ou vide
    QString m_modeleSaisi;
    QList<Piece> m_pieces;
    QString m_erreur;

    MachineDessin *m_dessin;
    QLabel *m_resume;
    QLabel *m_avis;
    QListWidget *m_liste;
    QLabel *m_nomPiece;
    QLabel *m_statut;
    QProgressBar *m_barre;
    QLabel *m_dates;
    QSpinBox *m_duree;
    QPushButton *m_btnDuree;
    QPushButton *m_btnChangee;
    QPushButton *m_btnSupprimer;
    QPushButton *m_btnModele;
};

class QLabel;
class QVBoxLayout;
class CalendrierSemaine;
struct EvenementCalendrier;

// Fenêtre « Planning d'entretien » : calendrier des 30 prochains jours,
// génération automatique, déplacement par glisser-déposer, entretien fait.
// Elle relit la base (machines, cadenas, planning) après chaque opération.
class PlanningDialog : public QDialog
{
    Q_OBJECT

public:
    explicit PlanningDialog(QWidget *parent = nullptr);
    void ouvrirDemande(int idEquipement);   // depuis une notification « Demande d'entretien »

private slots:
    void generer();
    void deplacer(int idPlanning, const QDate &jour);
    void afficherMenu(int idPlanning, const QPoint &positionEcran);

private:
    static constexpr int NB_JOURS = 30;

    bool charger();
    void afficherSemaine();
    void afficherDemandes();
    void signaler();
    void accepter(int idEquipement);
    void refuser(int idEquipement);
    void cliquerEvenement(const EvenementCalendrier &e);
    void informer(const QString &html);
    const Equipement *machine(int idEquipement) const;
    int indexDe(int idPlanning) const;

    QDate m_debut;
    QDate m_lundi;
    QList<Equipement> m_machines;
    QSet<int> m_sousCadenas;
    QList<Planning> m_planning;
    QList<DemandeEntretien> m_demandes;

    CalendrierSemaine *m_semaine;
    QLabel *m_lblSemaine;
    QVBoxLayout *m_listeDemandes;
    QLabel *m_resume;
    QLabel *m_info;
};

// =============================================================================
// DonutRepartition
// =============================================================================

// Graphique en anneau (QPainter) « Répartition par état », comme les autres modules :
// l'anneau à gauche avec le total au centre, la légende (part en % et nombre) à droite.
class DonutRepartition : public QWidget
{
public:
    struct Part { QString libelle; int valeur; QColor couleur; };

    explicit DonutRepartition(QWidget *parent = nullptr);
    void setParts(const QList<Part> &parts);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;   // infobulle : état, nombre et pourcentage
    void leaveEvent(QEvent *event) override;

private:
    int partSous(const QPointF &pos) const;
    QList<Part> m_parts;
    int m_survol = -1;
};

// Fenêtre « Entretien fait » : qui, quand, ce qui a été réparé, pièces changées, articles pris dans le stock
// (le manque peut être commandé au fournisseur). Enregistre tout ; resume = texte à montrer.
bool noterEntretien(QWidget *parent, const Equipement &machine, const QDate &dateDefaut, QString *resume = nullptr);

#endif // EQUIPEMENTINTERFACE_H
