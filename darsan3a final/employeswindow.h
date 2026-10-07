#ifndef EMPLOYESWINDOW_H
#define EMPLOYESWINDOW_H

#include "authentification.h"

#include <QList>
#include <QMainWindow>

class QAbstractButton;

QT_BEGIN_NAMESPACE
namespace Ui {
class EmployesWindow;
}
QT_END_NAMESPACE

// Page « Gestion des employés » : liste, recherche, filtres, tri, ajout / modification /
// suppression, consultation, présences, statistiques et export PDF — selon les droits du compte.
class EmployesWindow : public QMainWindow
{
    Q_OBJECT

public:
    EmployesWindow(Authentification *auth, const QString &identifiant, QWidget *parent = nullptr);
    ~EmployesWindow() override;

    // Sidebar buttons in visual order:
    // Accueil, Employés, Produits, Commandes, Clients, Fournisseurs, Équipements
    QList<QAbstractButton *> navButtons() const;

signals:
    void deconnexionDemandee();

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void ajouter();
    void exporterPdf();
    void afficherStatistiques();
    void afficherPresences();
    void afficherConnexions();               // qui est connecté, avec son rôle et son module

private:
    void modifier(const QString &identifiant);
    void consulter(const QString &identifiant);
    void supprimer(const QString &identifiant);
    void trier(int colonne);
    void actualiser();                       // filtres + tableau + compteurs
    void remplirFiltres();
    void remplirTableau();
    void appliquerDroits();
    void menuProfil();
    QVector<FicheEmploye> listeAffichee() const;
    bool peutEcrire() const { return m_droit == DROIT_COMPLET; }

    Ui::EmployesWindow *ui;
    Authentification *m_auth;
    QString m_user;                          // identifiant du compte connecté
    Droit m_droit = DROIT_AUCUN;             // droit du compte sur cette page
    int m_triColonne = 0;
    bool m_triCroissant = true;
    QString m_surbrillance;                  // dernière ligne ajoutée / modifiée (éclairée en vert)
    QString m_sousTitre;
};

#endif // EMPLOYESWINDOW_H
