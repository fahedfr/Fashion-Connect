#ifndef EMPLOYEINTERFACE_H
#define EMPLOYEINTERFACE_H

// MODULE EMPLOYÉS - partie GRAPHIQUE (interface) : graphiques (anneau, barres) et la classe
// EmployeInterface qui pilote la page Employés de mainwindow.ui et ses pages plein écran.
// La partie métier (données, CRUD, SQL) est dans employe.h / employe.cpp (classe Employe).

#include "employe.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QDate>
#include <QTime>
#include <QMap>
#include <QList>
#include <QPair>
#include <QColor>
#include <QPixmap>
#include <QWidget>

namespace Ui {
class MainWindow;
}
class QLabel;
class QFrame;
class QComboBox;
class QPushButton;
class QVBoxLayout;
class QHBoxLayout;
class QTableWidget;
class QDateEdit;
class QTimeEdit;
class QLineEdit;
class QRadioButton;
class QButtonGroup;
class QProcess;
class QCalendarWidget;
class QCheckBox;
class QStackedWidget;
class CalendrierSemaine;

// -----------------------------------------------------------------------------
// Structures pour les composants graphiques (Charts modernes)
// -----------------------------------------------------------------------------
struct SliceData {
    QString label;
    double value;
    QColor color;
};

struct BarData {
    QString label;
    double value;
    QString valueStr;
    QColor color;
};

// -----------------------------------------------------------------------------
// Widget Graphique : Donut Chart moderne (Dessiné avec QPainter) avec Hover
// -----------------------------------------------------------------------------
class DonutChartWidget : public QWidget
{
    Q_OBJECT
public:
    explicit DonutChartWidget(QWidget *parent = nullptr);
    void setData(const QList<SliceData> &data, const QString &centerText = "");

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QList<SliceData> m_data;
    QString m_centerText;
    int m_hoveredSlice = -1;   // index de la tranche survolée (-1 = aucune)
};

// -----------------------------------------------------------------------------
// Widget Graphique : Bar Chart moderne (Barres horizontales avec pourcentages)
// -----------------------------------------------------------------------------
class BarChartWidget : public QWidget
{
    Q_OBJECT
public:
    explicit BarChartWidget(QWidget *parent = nullptr);
    void setData(const QList<BarData> &data);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QList<BarData> m_data;
};

// -----------------------------------------------------------------------------
// Widget Graphique : courbes en aires lissées (statistiques)
// -----------------------------------------------------------------------------
class AreaChartWidget : public QWidget
{
public:
    struct Serie {
        QString nom;
        QColor couleur;
        QList<double> valeurs;
    };
    explicit AreaChartWidget(QWidget *parent = nullptr);
    void setData(const QStringList &categories, const QList<Serie> &series);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QStringList m_cats;
    QList<Serie> m_series;
};

/*
 * ============================================================================
 * CLASSE EmployeInterface : partie graphique du module Employé
 * Pilote la page Employés de mainwindow.ui, les pages plein écran (formulaire, présences,
 * statistiques) et les boîtes de dialogue. Les données et le SQL : classe Employe.
 * ============================================================================
 */
class EmployeInterface : public QObject
{
    Q_OBJECT

public:
    // Constructeur contrôleur lié à l'interface principale
    explicit EmployeInterface(Ui::MainWindow *uiWindow, QWidget *parent = nullptr);

    // Survol / clic sur les « Employés récents » (aperçu affiché dans la même page)
    bool eventFilter(QObject *obj, QEvent *event) override;
    ~EmployeInterface() override;

    // --- Contrôle d'affichage de la page Employé ---
    void show();
    void hide();
    void raise();
    bool isVisible() const;

    // Recherche globale depuis la barre supérieure
    void appliquerRecherche(const QString &texte);

    // Adaptation réactive du layout au redimensionnement
    void redimensionner(int contentW, int contentH);

    // Utilisateur connecté (permet de contrôler les droits Administrateur)
    void definirUtilisateurConnecte(const QString &login);
    // e-mail envoyé au nouvel employé : son identifiant et son mot de passe
    static QString mailCompte(const QString &prenom, const QString &poste, const QString &login, const QString &motDePasse);
    bool estAdministrateurConnecte() const { return m_estAdmin; }

    // --- Pages Plein Écran (Full Screen Views) ---
    QWidget *creerPageFormulaire(QWidget *parent);
    void preparerFormulaireAjout();
    void preparerFormulaireModification(int id);

    QWidget *creerPageEmploiTemps(QWidget *parent);
    void rafraichirPageEmploiTemps();

    QWidget *creerPageDashboard(QWidget *parent);
    void rafraichirPageDashboard();
    void changerSemaineDashboard(int jours);

    // --- Boîtes de dialogue sombres harmonisées (Fond noir, texte blanc, coins arrondis) ---
    static void afficherSucces(QWidget *parent, const QString &titre, const QString &message);
    static void afficherErreur(QWidget *parent, const QString &titre, const QString &message, const QString &detailsSql = "");
    static void afficherAvertissement(QWidget *parent, const QString &titre, const QString &message);
    static bool confirmerSuppression(QWidget *parent, const QString &titre, const QString &question);
    static void afficherInformation(QWidget *parent, const QString &titre, const QString &message);

    // Photo des employés (dossier photos_employes) : barre du haut et fenêtre « Mon profil » (module Paramètres)
    static QPixmap photoRondeEmploye(int id, int diametre, const QColor &anneau, qreal epaisseur);
    static bool remplacerPhotoEmploye(int id, const QString &fichierImage, QString *erreur = nullptr);

signals:
    void emploisDuTempsDemandees();
    void employesModifies();
    void demandeAjout();
    void demandeModification(int id);
    void statistiquesDemandees();
    void formulaireFerme();

public slots:
    void actualiserTableau();
    void filtrer();
    void ajouterEmploye();
    void modifierEmploye(int id);
    void supprimerEmploye(int id);
    void afficherEmploye(int id);
    void afficherStatistiques();
    void exporterEmployes();
    void ouvrirEmploisDuTemps();

private:
    void configurerTableau();
    void construireComposantsGraphiques();

    Ui::MainWindow *ui = nullptr;
    QWidget *m_parent = nullptr;

    // Bouton supérieur Impression / Export (style Nouvel article / Produits)
    QPushButton *m_btnImprimerTop = nullptr;

    // Filter Chips
    QPushButton *m_chipTous = nullptr;
    QPushButton *m_chipCadres = nullptr;
    QPushButton *m_chipCouture = nullptr;
    QPushButton *m_chipVente = nullptr;
    QPushButton *m_chipAutres = nullptr;
    QString m_chipActif = "Tous";

    // 4 cartes métriques supérieures
    QFrame *m_cardCadres = nullptr;
    QLabel *m_valCadres = nullptr;
    QLabel *m_subCadres = nullptr;

    QFrame *m_cardTech = nullptr;
    QLabel *m_valTech = nullptr;
    QLabel *m_subTech = nullptr;

    QFrame *m_cardTerrain = nullptr;
    QLabel *m_valTerrain = nullptr;
    QLabel *m_subTerrain = nullptr;

    // Filtre Catégorie dynamique
    QComboBox *m_filterCategorie = nullptr;

    // --- Page Employés : mêmes éléments que la page Commandes ---
    struct CarteStat {
        QFrame *carte = nullptr;
        QLabel *icone = nullptr;
        QLabel *titre = nullptr;
        QLabel *valeur = nullptr;
        QLabel *tendance = nullptr;
    };
    CarteStat m_cartes[4];                 // Total, Cadres & Admin, Couture & Atelier, Vente & Logistique
    QLabel *m_bgFond = nullptr;            // image de fond (icons/fond.png)
    QWidget *m_barreActions = nullptr;   // boutons du haut (gabarit commun)
    QFrame *m_banniere = nullptr;          // bannière en haut à droite
    QLabel *m_banniereTexte = nullptr;
    QLabel *m_banniereSacs = nullptr;
    QLabel *m_iconeListe = nullptr;        // icône du titre « Liste des employés »
    DonutChartWidget *m_donut = nullptr;   // anneau de la répartition
    QLabel *m_iconeRepart = nullptr;
    QLabel *m_titreRepart = nullptr;
    QFrame *m_cardRecents = nullptr;       // « Employés récents »
    QLabel *m_iconeRecents = nullptr;
    QLabel *m_titreRecents = nullptr;
    QLabel *m_lblRecents[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
    int m_recentIds[5] = {-1, -1, -1, -1, -1};   // id de l'employé affiché sur chaque ligne « récents »
    QFrame *m_apercuRecent = nullptr;            // fiche d'aperçu (dans la page, pas une fenêtre)
    QLabel *m_apercuRecentTexte = nullptr;
    void montrerApercuRecent(int index);
    void masquerApercuRecent();
    void ouvrirRecentDansPage(int id);
    QLabel *m_iconeActions = nullptr;
    QLabel *m_titreActions = nullptr;
    void ajusterColonnesTableau();

    // Colonne droite (Répartition Donut / Barres, Actions rapides)
    QFrame *m_cardRepartition = nullptr;
    QLabel *m_repartLegend = nullptr;

    QFrame *m_cardActions = nullptr;

    // --- Widgets pour la Page Formulaire Plein Écran ---
    QWidget *m_pageFormWidget = nullptr;
    int m_formIdEnCours = -1;
    QLabel *m_lblFormTitre = nullptr;
    QLabel *m_lblFormSousTitre = nullptr;
    QLabel *m_lblFormMatricule = nullptr;
    QLineEdit *m_formNom = nullptr;
    QLineEdit *m_formPrenom = nullptr;
    QLineEdit *m_formCin = nullptr;
    QLineEdit *m_formTel = nullptr;
    QLineEdit *m_formEmail = nullptr;
    QLineEdit *m_formAdresse = nullptr;
    QComboBox *m_formPoste = nullptr;
    QComboBox *m_formCategorie = nullptr;
    QDateEdit *m_formDateEmb = nullptr;
    class QDoubleSpinBox *m_formSalaire = nullptr;
    class QDoubleSpinBox *m_formPrime = nullptr;
    QLineEdit *m_formLogin = nullptr;
    QLineEdit *m_formMdp = nullptr;
    QString m_formPhoto;                    // v49 : photo choisie dans le formulaire (copiée à l'enregistrement)
    class QLabel *m_formPhotoApercu = nullptr;
    QWidget *m_formMdpRetour = nullptr;     // v49 : force du mot de passe en direct
    QLabel *m_formSalaireAffiche = nullptr;
    QPushButton *m_btnFormEnregistrer = nullptr;

    // --- Utilisateur connecté ---
    QString m_utilisateurLogin;
    QString m_utilisateurNom = "Administrateur";
    QString m_utilisateurPoste = "Administrateur";
    bool m_estAdmin = true;

    // --- Widgets pour la Page Emplois du temps Plein Écran ---
    struct TacheEnvoiEmail {
        int idEmploye = 0;
        QString nomComplet;
        QString poste;
        QString email;
        QString sujet;
        QString html;
        QString texte;
    };

    QWidget *m_pageEmploiTempsWidget = nullptr;
    QLabel *m_edtRoleBadge = nullptr;
    QLabel *m_edtSemaineBadge = nullptr;
    QLabel *m_edtBandeauConsultation = nullptr;
    QDateEdit *m_edtSemaineEdit = nullptr;
    QComboBox *m_edtFiltrePoste = nullptr;
    QComboBox *m_edtFiltreStatut = nullptr;
    QLineEdit *m_edtFiltreRecherche = nullptr;
    QTableWidget *m_edtTableEmployes = nullptr;
    QLabel *m_edtSemaineLabel = nullptr;        // « 7 – 12 décembre 2026 »
    QCalendarWidget *m_edtMiniCal = nullptr;    // mini-calendrier (choix de la semaine)
    QLabel *m_edtResumeNb = nullptr;            // carte résumé de la semaine
    QLabel *m_edtResumeHeures = nullptr;
    QLabel *m_edtResumeAttente = nullptr;
    QLabel *m_edtResumeOk = nullptr;
    QCheckBox *m_edtCatChecks[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};   // filtres par type de créneau
    QStackedWidget *m_edtVues = nullptr;          // 0 = semaine (calendrier), 1 = tableau par employé
    CalendrierSemaine *m_edtCalendrier = nullptr;
    QComboBox *m_edtFiltreEmploye = nullptr;      // « Tous les employés » ou un seul
    QPushButton *m_edtBtnVue[2] = {nullptr, nullptr};
    void remplirCalendrierEmploiTemps();
    QWidget *m_edtGenCarte = nullptr;
    QVBoxLayout *m_edtLayFiltres = nullptr;
    QPushButton *m_edtGenBouton = nullptr;

    QPushButton *m_edtBtnConfirmer = nullptr;
    QPushButton *m_edtBtnEnvoyerEmail = nullptr;
    QLabel *m_edtStatutEnvoi = nullptr;
    QLabel *m_edtResumeTotal = nullptr;

    QComboBox *m_edtGenPoste = nullptr;
    QComboBox *m_edtGenEmploye = nullptr;
    QComboBox *m_edtGenMode = nullptr;
    QTimeEdit *m_edtGenDebut = nullptr;
    QTimeEdit *m_edtGenFin = nullptr;
    QLineEdit *m_edtGenTache = nullptr;
    QPushButton *m_edtGenJours[6] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    QPushButton *m_edtBtnGenerer = nullptr;

    QList<CreneauEmploiTemps> m_creneauxSemaine;
    QList<TacheEnvoiEmail> m_fileEmails;
    QProcess *m_mailProcess = nullptr;
    bool m_envoiEnCours = false;
    QDate m_semaineEnvoi;
    int m_emailsTotalFile = 0;
    int m_emailsEnvoyesOk = 0;
    int m_emailsIgnores = 0;
    QStringList m_emailsErreurs;

    // --- Widgets pour la Page Dashboard Plein Écran ---
    QWidget *m_pageDashboardWidget = nullptr;
    QLabel *m_dashTotalEmp = nullptr;
    QLabel *m_dashActifs = nullptr;
    QLabel *m_dashAbsents = nullptr;
    QLabel *m_dashMasseSal = nullptr;
    QLabel *m_dashSalMoyen = nullptr;
    DonutChartWidget *m_dashDonut = nullptr;
    BarChartWidget *m_dashBarEmplois = nullptr;
    AreaChartWidget *m_dashArea = nullptr;
    QLabel *m_dashNbPostes = nullptr;
    QLabel *m_dashLegende = nullptr;
    QLabel *m_dashTotalPied = nullptr;
    QLabel *m_dashSemaineLbl = nullptr;
    QDate m_dashSemaine;
    bool m_dashSemaineManuelle = false;
    QLabel *m_dashMini[3] = {nullptr, nullptr, nullptr};
    QVBoxLayout *m_dashRecentsLay = nullptr;
    QTableWidget *m_dashTablePostes = nullptr;

    void mettreAJourChips(int total, int cadres, int couture, int vente, int autres);
    void selectionnerChip(const QString &groupe);
    void enregistrerFormulaire();

    // --- Helpers Emplois du temps ---
    void chargerCombosEmploiTemps();
    void remplirTableauEmploiTemps();
    void synchroniserMiniCalendrier();
    void exporterEmploisDuTempsPdf();
    void filtrerEmploiTemps();
    void mettreAJourBarreActionsEmploiTemps();
    void mettreAJourDroitsAdminEmploiTemps();
    void genererEmploiTemps();
    void editerCreneauDialog(int idEmploye, const QDate &jourDate, const CreneauEmploiTemps *existant);
    void confirmerSelectionOuPoste();
    void envoyerEmailsSelectionOuPoste();
    void lancerProchainEmail();
};

#endif // EMPLOYEINTERFACE_H
