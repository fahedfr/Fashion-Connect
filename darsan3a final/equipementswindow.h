#ifndef EQUIPEMENTSWINDOW_H
#define EQUIPEMENTSWINDOW_H

#include <QDate>
#include <QList>
#include <QMainWindow>

class QAbstractButton;
class QFrame;
class QGridLayout;

QT_BEGIN_NAMESPACE
namespace Ui {
class EquipementsWindow;
}
QT_END_NAMESPACE

// Une machine / un poste de l'atelier (données de démonstration, en mémoire)
struct Equipement
{
    int id = -1;
    QString nom;
    QString type;
    QString marque;
    QString numeroSerie;
    QDate dateAchat;
    double prix = 0.0;
    QString etat;
    QDate derniereMaintenance;
    int frequence = 90;   // jours entre deux maintenances
};

// Page "Gestion des équipements" : parc machines en cartes + fiche d'édition.
// Pas de base de données : la liste vit en mémoire le temps de la session.
class EquipementsWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit EquipementsWindow(QWidget *parent = nullptr);
    ~EquipementsWindow() override;

    // Same order as EmployesWindow::navButtons()
    QList<QAbstractButton *> navButtons() const;

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;   // clic sur une carte

private slots:
    void on_btnNouveau_clicked();
    void on_btnEnregistrer_clicked();
    void on_btnSupprimer_clicked();
    void on_btnVider_clicked();
    void on_btnVoirAlerte_clicked();

private:
    void chargerDonneesDemo();
    void rafraichir();               // compteurs + alerte + cartes
    void afficherCartes();
    QFrame *creerCarte(const Equipement &e);
    void majCompteurs();
    void majAlerte();

    void selectionner(int id);
    void remplirFiche(const Equipement &e);
    void viderFiche();
    void majModeFiche();
    void majApercu();
    void confirmer(const QString &message);
    Equipement lireFiche() const;
    bool ficheValide(const Equipement &e);
    int indexDe(int id) const;

    Ui::EquipementsWindow *ui;
    QGridLayout *m_grille = nullptr;
    QList<Equipement> m_equipements;
    QString m_filtreEtat;            // vide = tous les états
    int m_idSelectionne = -1;
    int m_prochainId = 1;
};

#endif // EQUIPEMENTSWINDOW_H
