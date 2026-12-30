#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QFrame>
#include <QList>
#include <QMap>
#include <QMainWindow>
#include <QString>
#include <functional>

#include "produit.h"

class QTableWidget;
namespace ProduitInterface { class AnneauTendance; }   // module Produit : produit/produitinterface.h
class QLabel;
#ifdef AVEC_COMMANDE
#include "commande.h"
#include "commandeinterface.h"
#endif
#ifdef AVEC_CLIENT
#include "client.h"
#endif
#ifdef AVEC_EQUIPEMENT
#include "equipement.h"
#endif

#ifdef AVEC_EMPLOYE
#include "employe.h"   // PointageRfid : badges Arduino
#endif

class QPushButton;
class Login;
class EmployeInterface;   // module Employés : employe/employeinterface.h
class Fournisseurs;
class QComboBox;
class QGridLayout;
class QLabel;
class QSpinBox;
class QShowEvent;
class QResizeEvent;
class QCloseEvent;
class QSqlQueryModel;
class QToolButton;
class CommandeChart;
class CommandeVocale;
class LecteurOCR;
class MailLivraison;
class SmsCommande;
class NotificationsCommandes;
class PanneauAide;
class CentreNotifications;
struct NotificationApp;
#ifdef AVEC_ACCUEIL
#include "accueil.h"
#else
struct NoteAFaire;
#endif
struct ChiffresAccueil;    // module Accueil : accueil/accueil.h
class BoutonPlus;           // bouton « + » de la barre du haut (design/boutonplus.h)
struct ActionPlus;
class QDragEnterEvent;
class QDropEvent;
class DonutRepartition;   // module Équipements : equipement/equipementinterface.h
class QScrollArea;
class BandeauMetiers;     // module Design : design/animations.h
class TransitionModule;
class Rideau;
class NavHaut;            // barre du haut des modules (design/navhaut.h)
class BoutonTheme;
class VoileTheme;
class QPropertyAnimation;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

/*
 * Fenêtre unique de l'application "Dar el San3aa".
 * Un seul fichier .ui (mainwindow.ui) contient toutes les pages :
 *   stackApp      : pageLogin (connexion)  |  pageApp (sidebar + barre du haut + modules)
 *   stackModules  : pageEmployes  |  pageProduits  |  pageFournisseurs  |  pageCommandes  |  pageClients
 *                   |  pageEquipements  (les autres modules s'ajoutent ici)
 *
 * Règle d'équipe (guide d'intégration) : chacun travaille UNIQUEMENT dans la zone de son module.
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // Accès à l'interface unique (mainwindow.ui) pour les classes Login et Employe
    Ui::MainWindow *interfaceUtilisateur() const { return ui; }

    // Appelés depuis main.cpp : branchent les modules Login et Employe sur cette fenêtre
#ifdef AVEC_CONNEXION
    void integrerLogin(Login *login);
#endif
#ifdef AVEC_EMPLOYE
    void integrerEmploye(EmployeInterface *employe);
#endif

protected:
    void showEvent(QShowEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;   // plein écran : replace les éléments
    void closeEvent(QCloseEvent *event) override;     // module Design : animation de fermeture (logo), puis on quitte
#ifdef AVEC_COMMANDE
    void dragEnterEvent(QDragEnterEvent *event) override;   // module Commande : glisser l'image d'un bon (OCR)
    void dropEvent(QDropEvent *event) override;
#endif

    // ======================== SLOTS GÉNÉRAUX (navigation) ========================
private:
    void initialiserNavigation();
    void afficherModule(QWidget *page, QPushButton *bouton);   // affiche une page du stackModules
    bool moduleActif(QWidget *page) const;                     // true si cette page est affichée
    void placerElementsCommuns();                              // sidebar, barre du haut, pages, connexion
    QPushButton *m_boutonActif = nullptr;                      // bouton de la sidebar sélectionné

    // ======================== MODULE LOGIN ========================
    // Code dans login.cpp : la classe Login pilote la page pageLogin de mainwindow.ui
private slots:
    void ouvrirApplication(const QString &loginUtilisateur);   // connexion réussie
    void deconnecter();             // « Déconnexion » (barre du haut) : confirmation, puis page de connexion
private:
    Login *m_login = nullptr;

#ifdef AVEC_ACCUEIL
    // ======================== MODULE ACCUEIL ========================
private:
    void initialiserModuleAccueil();   // page pageAccueil du stackModules (mainwindow.ui)
    void actualiserAccueil(bool relire = true);   // relit les chiffres (Accueil::chiffres) et remplit la page
    void placerElementsAccueil();      // plein écran : la page Accueil suit la taille de la fenêtre
    void construireTableauAccueil();   // tableau de bord animé (repris de « darsan3a final »)
    void majTableauAccueil(const ChiffresAccueil &c);
    void ouvrirMaListe(bool connexion = false);       // « Ma liste à faire » de la personne connectée (accueil/maliste.h)
    void lireMaListe();                               // relit sa liste (derrière le rideau, à la connexion)
    void armerRappels();                              // minuterie du prochain rappel, notification à l'heure dite
    QList<NoteAFaire> m_maListe;
    class QTimer *m_minuterieRappel = nullptr;
    void ouvrirFicheNote(const NoteAFaire &n);        // mur « à faire » : clic sur une note
    void mettreAJourFicheNote(const NoteAFaire &n);   // note jetée : « Marquer livrée », « Noter l'entretien »...
    QWidget *m_tableauAccueil = nullptr;   // le tableau de bord (remplace l'ancien contenu de pageAccueil)
    // clic sur les cartes Chiffre d'affaires (0), Chiffre d'achats (1), Taux de bénéfice (2) ;
    // onglet 3 : prix d'achat des articles
    void afficherChiffreAffaires(int onglet = 0);

#endif // AVEC_ACCUEIL
private:
    // ---- MODULE DESIGN : animations communes (design/animations.cpp) ----
    void initialiserAnimations();               // bandeau des métiers, sidebar animée, transitions
    QStringList motsDuModule(QWidget *page) const;   // les métiers qui défilent sous la barre du haut
    BandeauMetiers *m_bandeau = nullptr;
    TransitionModule *m_transition = nullptr;
    Rideau *m_rideau = nullptr;
    bool m_fermetureJouee = false;              // l'animation de fermeture n'est jouée qu'une fois

    // ---- v45 : navigation en haut (style « Talmo ») + mode sombre en cercle (design/navhaut.cpp) ----
    static constexpr int HAUTEUR_BARRE = 66;    // barre du haut : marque, pilule des modules, boutons
    void initialiserNavHaut();
    void animerPilesInternes();                 // onglets internes : la nouvelle page monte en apparaissant
    void basculerTheme();                       // bouton lune / soleil : le nouveau thème s'étend en cercle
    void apresChangementTheme();                // pages qui redessinent leurs couleurs elles-mêmes
    bool modulePermis(QPushButton *b) const;     // exécutables séparés (nom du programme) + droits du poste
    QString cleModule(QPushButton *b) const;     // « produit », « commande »... (droits : parametres/droits.h)
    void appliquerDroits();                     // à la connexion : modules et boutons selon le poste
    QPushButton *moduleDeDepart() const;        // premier module de cet exécutable
    NavHaut *m_nav = nullptr;
    BoutonTheme *m_btnTheme = nullptr;
    BoutonPlus *m_btnPlus = nullptr;
    QList<ActionPlus> actionsPlus();            // bouton « + » : ce que le poste a le droit de créer
    void creerDepuisPlus(const QString &module);   // ouvre la page, puis son formulaire « Nouveau... »
    VoileTheme *m_voileTheme = nullptr;
    class RechercheElastique *m_recherche = nullptr;   // v48 : recherche du haut qui s'étire + nombre de résultats
    QList<QPushButton *> m_boutonsNav;          // anciens boutons de la sidebar (cachés), dans l'ordre de la pilule

#ifdef AVEC_EMPLOYE
    // ======================== MODULE EMPLOYE ========================
    // Code dans employe.cpp : la classe Employe pilote pageEmployes de mainwindow.ui
    // (+ pages plein écran : formulaire, présences, statistiques)
private:
    void afficherEmployes();
    void placerElementsEmployes();   // plein écran : positions de la page Employés

#endif // AVEC_EMPLOYE
    // ======================== MODULE PRODUIT ========================
private slots:
    void on_btnAjouter_clicked();   // bouton "+ Ajouter un article"
    void on_btnPdf_clicked();       // bouton "Imprimer" : aperçu du catalogue, copies, PDF / PNG / imprimante

private:
    void initialiserModuleProduits();
    void afficherProduits();        // lit les paquets (classe Produit) et (re)construit les cartes
    QList<Produit> filtrerEtTrier(const QList<Produit> &tous) const;   // recherche, saison, matière, tri
    void remplirMatieres(const QList<Produit> &tous);                  // liste "Toutes matières"
    QFrame *ouvrirPage(bool pleinePage = false);   // page affichée à la place du catalogue
                                                  // (pleinePage : toute la page Produits)
    void formulaire(int id = 0);    // formulaire : id = 0 ajout, id > 0 modification
    void detail(int id);            // page détaillée d'un article : photo à gauche, détails à droite
    void fermerFormulaire();        // ferme la page ouverte et réaffiche le catalogue
    void basculerCatalogue(bool visible);
    void supprimer(int id);
    void afficherTendances();       // panneau de droite : ventes lues dans les commandes (CONTENIR)
    void imprimerCatalogue();       // page d'impression du catalogue
    // facture pro forma : fenêtre « paquets voulus par couleur », puis aperçu d'impression
#ifdef AVEC_COMMANDE
#endif // AVEC_COMMANDE
    // essayage IA (produit/essayageinterface.cpp) : corps généré, collection ; idProduit = 0 depuis la page Produits
    void ouvrirEssayage(int idProduit = 0, const QString &couleurCode = QString());
    QPushButton *m_btnEssayage = nullptr;           // bouton « Essayage » en haut de la page Produits
    QComboBox *m_comboGenre = nullptr;              // filtre Genre (Femme, Homme, Mixte, Enfant)
    QComboBox *m_comboStock = nullptr;              // filtre Disponibilité au stock

#ifdef AVEC_COMMANDE
    // ---- Devis (produit/devis.h + produit/devisinterface.cpp) : remplace la facture pro forma ----
    //  devis -> e-mail (Confirmer / Refuser) -> commande -> stock vérifié -> Fabriquer (atelier)
    //  -> bon de livraison -> réception signée -> facture
    void ouvrirListeDevis();              // bouton « Devis » de la page Produits
    // fenêtre du devis : numero vide = nouveau (avec ce produit / cette couleur sur la 1re ligne)
    void editerDevis(const QString &numero = QString(), int idProduit = 0, const QString &couleurCode = QString());
    void imprimerDevis(const QString &numero);    // aperçu, PDF / PNG / imprimante + envoi par e-mail
    void envoyerDevis(const QString &numero, int attente = 0);   // PDF joint + boutons Confirmer / Refuser
    void repondreDevis(const QString &numero, bool confirme);   // réponse par téléphone / e-mail
    void reponseDevisRecue(const QString &numero, const QString &evenement);   // réponse par le lien
    void annoncerCommandeDevis(const QString &numero, const QString &idCommande, bool parLien);
    void fabriquerCommande(const QString &idCommande);   // la boutique fabrique ce qui manque
    void imprimerFacture(const QString &idCommande);     // facture (cachet + signature du client)
    void envoyerFacture(const QString &idCommande, bool automatique);
    void ouvrirDocumentVente(const QString &type, const QString &idCommande);   // « bc » / « bl » : imprimer, e-mail
    // automatique : envoyé tout seul quand le document est prêt (pas de fenêtre ; notification si erreur)
    void envoyerDocumentVente(const QString &type, const QString &idCommande, bool automatique = false, int attente = 0);
    void configurerLienTelephone();               // adresse internet (cloudflared) + pare-feu : liens sur le téléphone
    QWidget *m_ongletsCmd = nullptr;
    QWidget *m_barreCmd = nullptr, *m_barreCli = nullptr, *m_barreEq = nullptr;   // boutons du haut (gabarit commun)
    void placerLivraisonSurCarte(const QString &idCommande);
    void affecterLivreur(const QString &idCommande);
    void prevenirLivreur(const QString &idCommande);   // e-mail au livreur : la livraison + le lien de sa page
    void etablirAvoir(const QString &idCommande);      // facture d'avoir AV-AAAA-NNNN (commande/avoirs.cpp)
    bool choisirAdresseSurCarte(QString *adresse, double *lat, double *lon, QWidget *parent = nullptr);
    QString m_gpsCmd;                             // formulaire : position GPS de l'adresse ("lat,lon")
#endif // AVEC_COMMANDE
    QPushButton *m_btnDevis = nullptr;
    QPushButton *m_btnDeconnexion = nullptr;      // barre du haut, à droite du profil
    // module Aide : bouton « Aide » (barre du haut) + panneau « Darsan3aa chat bot » à droite
    QPushButton *m_btnAide = nullptr;
    PanneauAide *m_panneauAide = nullptr;
    void initialiserAide();
    QString moduleCourantAide() const;            // id du module affiché (questions préparées du chatbot)

    // ======================== MODULE PARAMÈTRES (dossier parametres/) ========================
    // Clic sur le profil (barre du haut) : fenêtre « Mon profil » (photo, informations, langue, sons,
    // mode clair / sombre). Les réglages sont gardés pour chaque utilisateur (retrouvés à la connexion).
    // Le choix FR / عربي n'est plus dans la barre du haut : il est dans les paramètres.
    void initialiserProfil();
    void ouvrirProfil();
    void majProfilBarre();                        // photo et prénom de l'utilisateur dans la barre du haut
    void apresChangementLangue();                 // les pages replacent leurs éléments (textes plus longs / courts)
    void celebrer(const QString &titre, const QString &sousTitre = QString());   // guirlande + confettis + son
    QString m_loginCourant;
    std::function<void()> m_rafraichirDevis;      // liste des devis ouverte : la relire
    QMap<QString, QString> m_etatsFabrication;    // commandes qui attendent la fabrication (A / F)
    void placerElementsProduits();  // positions qui dépendent de la taille de la fenêtre
    QFrame *m_banniereProduits = nullptr;   // bannière en haut à droite (même place que les autres modules)
    ProduitInterface::AnneauTendance *m_anneauxTendance[3] = {};   // articles, matières, couleurs (en %)
    void placerTendances();         // sections du panneau « Tendances » selon sa hauteur
    int colonnesCartes() const;     // nombre de cartes par ligne selon la largeur disponible

    QFrame *m_pageForm = nullptr;   // page ouverte (formulaire ou détail), nullptr = catalogue
    int m_colonnes = 3;             // cartes par ligne actuellement affichées
    bool m_pagePleine = false;      // la page ouverte couvre aussi le titre et les filtres

#ifdef AVEC_FOURNISSEUR
    // ======================== MODULE FOURNISSEUR ========================
private:
    void initialiserModuleFournisseurs();   // ajoute la page Fournisseurs dans le stackModules

#endif // AVEC_FOURNISSEUR
#ifdef AVEC_EQUIPEMENT
    // ======================== MODULE EQUIPEMENT ========================
private slots:
    void on_btnNouveauEq_clicked();            // « + Nouvel équipement » : ouvre le formulaire (Create)
    void on_btnEnregistrerEq_clicked();        // formulaire : ajout ou modification
    void on_btnAnnulerEq_clicked();            // formulaire : retour à la liste
    void on_btnPlanningEq_clicked();           // action rapide : planning d'entretien automatique (métier)
    void on_btnExportEq_clicked();             // action rapide : export PDF de la liste affichée
    void on_btnPiecesEq_clicked();             // action rapide : pièces d'usure de la machine choisie (métier)
    void on_btnCadenasEq_clicked();            // action rapide : cadenas de la machine choisie (métier)
private:
    void initialiserModuleEquipements();       // page pageEquipements de mainwindow.ui
    void placerElementsEquipements();          // plein écran : la page Équipements suit la taille de la fenêtre
    void actualiserEquipements();              // Read : relit la base, puis statistiques + tableau
    void afficherEquipements();                // tableau : recherche, filtres état / type, tri
    void majStatistiquesEquipements();         // cartes du haut, répartition par état, prochaines maintenances
    void ouvrirFormulaireEquipement(int id = -1);   // formEquipement : -1 = ajout, sinon modification
    void fermerFormulaireEquipement();
    void reconnaitreModeleEq(bool remplir);    // formulaire : modèle du catalogue reconnu pendant la frappe
    void majApercuFormEq();                    // formulaire : dessin, modèle et prochaine maintenance
    Equipement lireFormulaireEquipement() const;
    QStringList erreursFormulaireEquipement(const Equipement &e) const;   // contrôle de saisie
    void modifierEquipement(int id);           // Update (formulaire en modification)
    void supprimerEquipement(int id);          // Delete (avec confirmation)
    void cadenasEquipement(int id);            // métier : poser / retirer le cadenas
    void ouvrirPiecesEquipement(int id, const QString &modeleSaisi);   // métier : pièces d'usure
    int indexEquipement(int id) const;
    int equipementSelectionne() const;         // id de la ligne choisie dans le tableau (-1 = aucune)
    bool equipementVerrouille(int id) const { return m_cadenasEq.contains(id); }
    const Modele *modeleDeEquipement(int idModele) const;
    DonutRepartition *m_donutEq = nullptr;     // graphique « Répartition par état »
    QList<Equipement> m_listeEquipements;      // copie de la table, rechargée après chaque opération
    QString m_erreurEquipements;               // erreur de la dernière lecture (vide si OK)
    QMap<int, Cadenas> m_cadenasEq;            // cadenas actifs, par id de machine
    QMap<int, int> m_piecesAChangerEq;         // nombre de pièces à changer, par id de machine
    QList<Modele> m_modelesEq;                 // catalogue des modèles connus
    QList<QPair<int, QString>> m_employesEq;   // responsables possibles (table EMPLOYE)
    int m_idFormEq = -1;                       // formulaire : machine modifiée (-1 = ajout)
    int m_idModeleFormEq = -1;                 // formulaire : modèle reconnu (-1 = inconnu)

#endif // AVEC_EQUIPEMENT
#ifdef AVEC_COMMANDE
    // ======================== MODULE COMMANDE ========================
private slots:
    void on_btnNew_clicked();                  // « + Nouvelle commande » : ouvre le formulaire (ajout)
    void on_quickExportCmd_clicked();          // action rapide « Exporter » : Excel / PDF (commandechart.cpp)
    void on_btnAjouterProduitCmd_clicked();    // formulaire : « + Ajouter un produit »
    void on_btnEnregistrerCmd_clicked();       // formulaire : Create (ajouter) ou Update (modifier)
    void on_btnAnnulerCmd_clicked();           // formulaire : retour à la liste des commandes
    void on_comboClientCmd_currentIndexChanged(int index);   // adresse = ville du client choisi

private:
    void initialiserModuleCommandes();
    // ---- les 3 listes Commandes | Ventes | Livraisons : même tableau (commande/listescommandes.cpp) ----
    void initialiserListesCmd();
    void basculerOngletCmd(int onglet);        // 0 Commandes, 1 Ventes, 2 Livraisons
    void afficherCommandes();                  // Read : relit la base, puis l'onglet affiché, les cartes et la répartition
    QList<LigneListe> lignesCommandes();
    QList<LigneListe> lignesVentes();
    QList<LigneListe> lignesLivraisons(const QList<LigneListe> &commandes);
    void placerListeCmd(int largeur, int hauteur);
    void garnirListe();                        // dessine les lignes visibles à l'écran
    void garnirLigne(int ligne);
    QWidget *celluleEtapes(const QList<EtapeListe> &etapes, int place);
    QWidget *celluleActions(const LigneListe &ligne);
    void voirLigneListe(const LigneListe &ligne);
    int m_ongletCmd = 0;
    QList<LigneListe> m_listeCmd;              // lignes de l'onglet affiché
    QLabel *m_videCmd = nullptr;               // « Aucune commande ne correspond. »
    QPushButton *m_ongletCommandes = nullptr, *m_ongletVentes = nullptr, *m_ongletLivraisons = nullptr;
    QToolButton *m_btnStatsCmd = nullptr;      // statistiques, quand la colonne de droite est cachée
    void initialiserAdresseCarte();            // formulaire : adresse choisie sur la carte
    void placerElementsCommandes();            // plein écran : la page Commandes suit la taille de la fenêtre
    void filtrerCommandes();                   // recherche + filtres statut / client
    void ouvrirFormulaireCommande(const QString &id = QString());   // id vide = ajout
    void fermerFormulaireCommande();
    void ajouterLigneProduitCommande(int idProduit = 0, int quantite = 1);
    void majLigneProduitCommande(QFrame *cadre);
    void recalculerTotalCommande();
    void synchroniserStatutsCmd(bool depuisLivraison);   // statut commande <-> statut livraison
    void changerStatutCommande(const QString &id, const QString &nouveau);   // expédier / livrer / annuler
    void menuCommande(const QPoint &pos);      // clic droit sur une ligne du tableau
    void appliquerReglesFormulaireCmd();       // statuts autorisés, champs verrouillés
    void afficherStatistiquesCmd();            // clic sur le graphique : statistiques Qt Charts (commandechart.cpp)

    // ---- Métiers avancés (classes dans commande.h) ----
    void initialiserMetiersCmd();              // boutons Dicter / Lire un bon, e-mail, notifications Windows
    void ecouterCommande();                    // métier 1 : saisie à la voix
    QString exempleDictee() const;   // phrase d'exemple avec un vrai client et de vrais produits
    void choisirImageBon();                    // métier 2 : choisir l'image d'un bon de commande
    void lireImage(const QString &chemin);     // métier 2 : OCR de l'image
    void appliquerDictee(const QString &texte, const QString &source);   // remplit le formulaire
    void imprimerEtiquette(const QString &idCommande);   // métier 3 : étiquette + code-barres
    void prevenirClient(const Commande &C, const Commande &ancienne, bool modification);  // e-mail + SMS

    // ---- Nouveaux métiers (nouveauxmetiers.cpp + commande.cpp) ----
    void encaisserCommande(const QString &id);         // crédit / en attente -> payé
    void envoyerRecuPaiement(const QString &id);       // e-mail « paiement reçu » avec le reçu animé
    void refuserPlafond(const Commande &c, const Commande *ancienne, const QString &regle);   // plafond dépassé : e-mail au client
    void signerCommande(const QString &id);            // signature du client à la livraison
    void majInfosClientCmd();                          // formulaire : fidélité, remise, crédit du client
    QWidget *carteClientDetail(const Commande &C);     // détail : fidélité + crédit du client
    QWidget *timelineDetail(const Commande &C);        // détail : historique de la commande
    QLabel *m_infoClientCmd = nullptr;                 // pied du formulaire : remise + crédit
    double m_remiseCmd = 0.0;                          // remise (%) de la commande du formulaire
    QString m_infoRemiseCmd;                           // « Or · 5 % » (texte du pied du formulaire)
    CreditClient m_creditClientCmd;                    // plafond + crédit du client choisi
    double m_creditDejaCompteCmd = 0.0;                // modification : crédit déjà pris par cette commande
    QString m_idClientInitialCmd;                      // modification : client et remise en base
    double m_remiseInitialeCmd = 0.0;

    CommandeVocale *m_voix = nullptr;
    LecteurOCR *m_ocr = nullptr;
    MailLivraison *m_mail = nullptr;
    SmsCommande *m_sms = nullptr;              // métier 6 : SMS au client (Tunisie SMS)
    NotificationsCommandes *m_notifWindows = nullptr;
    QPushButton *m_btnVoix = nullptr;
    QPushButton *m_btnOcr = nullptr;
    QToolButton *m_btnMasquerTermineesCmd = nullptr;   // œil : masquer les commandes livrées / annulées
    // ---- Corbeille : commandes supprimées (restaurer / supprimer définitivement) ----
    QToolButton *m_btnCorbeilleCmd = nullptr;
    void afficherCorbeilleCmd(bool terminees = false); // Historique : ventes terminées (facture) + commandes supprimées
    bool restaurerCommande(const QString &id);

    void actualiserNotificationsCmd();         // cloche : relit les alertes juste après (une seule fois si plusieurs demandes)
    QTimer *m_attenteNotifs = nullptr;
    void afficherNotificationsCmd();           // cloche : liste déroulante des alertes
    void majBadgeNotifs();                     // cloche : badge = nombre de notifications
    void notifierWindows(const QList<NotificationApp> &nouvelles);   // notifications Windows
    void ouvrirNotification(const NotificationApp &n);   // clic : ouvre le module / l'élément concerné
    void lancerProduction(int idProduit);      // article très demandé : affecter un employé
    CentreNotifications *m_centreNotifs = nullptr;   // notifications de toute l'application (commande.cpp)
    void voirCommande(const QString &id);      // Read d'une commande (détail)
    void supprimerCommande(const QString &id); // Delete

    struct LigneProduitCmd                     // une ligne « produit » du formulaire
    {
        QFrame *cadre = nullptr;
        QLabel *vignette = nullptr;
        QComboBox *produit = nullptr;
        QSpinBox *quantite = nullptr;
        QLabel *prix = nullptr;
        QLabel *total = nullptr;
        // paquet personnalisé : pièces par taille (XS ... XXL), pré-remplies avec le paquet du produit
        QMap<QString, QSpinBox *> tailles;
        QLabel *pieces = nullptr;
        QLabel *etat = nullptr;                // « Paquet standard » / « Personnalisé »
        QToolButton *reinitialiser = nullptr;
        QToolButton *suggestion = nullptr;     // nouveaux métiers : composition habituelle du client
        QMap<QString, int> compositionSuggeree;
    };
    QMap<QString, int> compositionLigneCmd(const LigneProduitCmd &l) const;
    void majCompositionLigneCmd(LigneProduitCmd &l);   // pièces, badge standard / personnalisé
    void majSuggestionLigneCmd(LigneProduitCmd &l);    // composition habituelle du client choisi
    QList<LigneProduitCmd> m_lignesCmd;
    QList<Produit> m_produitsCmd;              // produits proposés (classe Produit du module Produit)
    QMap<int, int> m_reserveCmd;               // modification : paquets déjà réservés par la commande
    QMap<QString, QString> m_villesClientsCmd; // ID client -> ville (adresse proposée)
    QString m_idCommandeForm;                  // numéro de la commande ouverte dans le formulaire
    bool m_modificationCmd = false;            // false = ajout, true = modification
    QString m_statutInitialCmd;                // statut en base de la commande ouverte ("" = ajout)
    Commande Ctmp;                             // objet de la classe Commande : afficher() / supprimer()
    CommandeChart *m_chartCmd = nullptr;       // graphique « Répartition des commandes » (commandechart.cpp)

#endif // AVEC_COMMANDE
#ifdef AVEC_CLIENT
    // ======================== MODULE CLIENT ========================
    // Tout le code est dans client/moduleclient.cpp ; la page est pageClients dans mainwindow.ui.
private slots:
    void on_btnNouveauCli_clicked();       // « + Nouveau client » : ouvre le formulaire
    void on_btnEnregistrerCli_clicked();   // formulaire : ajout / modification
    void on_btnAnnulerCli_clicked();       // formulaire : retour à la liste
    void on_quickNewCli_clicked();         // actions rapides : nouveau client
    void on_quickExportCli_clicked();      // « Imprimer » : client/impressionclient.cpp

private:
    void initialiserModuleClients();
    void placerElementsClients();          // plein écran : positions de la page Clients
    // adresse du client sur la carte (client/clientcarte.cpp)
    void initialiserCarteClient();
    void chargerAdresseClientForm(const QString &idClient);
    void enregistrerAdresseClientForm(const QString &idClient);
    QFrame *m_carteAdresseCli = nullptr;
    class QLineEdit *m_lineAdresseCli = nullptr;
    class QLineEdit *m_lineMfCli = nullptr;     // matricule fiscal (facture d'un professionnel)
    class QLineEdit *m_lineResponsableCli = nullptr;   // personne de contact dans la boutique
    class QComboBox *m_comboDelaiCli = nullptr;        // délai de paiement (comptant, 30, 60, 90 jours)
    QLabel *m_labelResponsableCli = nullptr, *m_labelMfCli = nullptr, *m_labelDelaiCli = nullptr;
    class CarteGps *m_carteGpsCli = nullptr;
    QLabel *m_coordsCli = nullptr;
    QStringList m_lieuxCli;       // ville, délégation, gouvernorat de l'épingle (vide = pas encore connu)
    QString m_communeCli, m_adresseCarteCli;
    void majVilleCarteClient();
    bool verifierVilleClient();
    void actualiserClients();              // Read : relit les boutiques, puis cartes, onglet affiché et colonne de droite
    void actualiserTableClients();         // onglet Clients : la liste (recherche / filtre / tri : rapide)
    void imprimerClients(const QStringList &dejaChoisis);   // une fiche complète par client, ou la liste
    QStringList idsClientsAffiches();      // boutiques affichées, dans l'ordre du tri
    int m_totalClients = 0;                // nombre total de clients (pied du tableau)
    void afficherStatistiquesClients();    // bouton « Statistiques » : fenêtre Qt Charts (par ville / par statut)
    // Métiers de la vente en gros (client/metiersclientinterface.cpp) : onglet « Vente en gros »
    void actualiserVenteEnGrosClients();                // une ligne par boutique, une colonne par métier
    void remplirMetiersClients(class QVBoxLayout *l);   // colonne de droite : les 5 métiers
    int alertesVenteEnGros();                            // contrats en retard, modèles au seuil
    void grilleTarifaireClients(const QString &idClient = QString());   // 1. grille tarifaire par boutique
    void contratSaisonClients(const QString &idClient = QString());     // 2. contrat de saison
    void precommandesClients();                                          // 3. pré-commande sur collection
    void depotVenteClients(const QString &idClient = QString());        // 4. dépôt-vente
    void ristourneClients();                                             // 5. ristourne annuelle
    void ouvrirFormulaireClient(const QString &id = QString());   // "" = ajout
    void fermerFormulaireClient();
    void majCreditFormClient();            // formulaire : crédit disponible
    void supprimerClient(const QString &id);
    // Fiche de la boutique, en page entière (client/ficheclient.cpp)
    void voirClient(const QString &id);
    void fermerFicheClient();
    void voirHistoriqueClient(const QString &id);           // tout ce qui s'est passé avec la boutique (client/historiqueclient.cpp)
    void imprimerHistoriqueClient(const QString &id);
    void ouvrirCarteClients();                              // toutes les boutiques sur la carte de Tunisie
    QFrame *m_ficheCli = nullptr;
    QString m_clientFiche;                 // boutique de la fiche ouverte ("" = fermée)
    QString m_retourFicheCli;              // « Modifier » depuis la fiche : on y revient ensuite
    bool fermerMetierClients();            // page d'un métier ouverte : la ferme (demande s'il y a une saisie en cours)
    void commanderPourClient(const QString &id, int idProduit = 0); // « Nouvelle commande » avec ce client

    // ---- onglets de la page : Clients | À suivre | Vente en gros ----
    enum OngletCli { OngletListeCli, OngletSuiviCli, OngletGrosCli };
    void choisirOngletClients(int onglet);
    void actualiserOngletClients();        // redessine l'onglet affiché (sans relire les boutiques)
    void filtrerListeClients(const QString &filtre);       // cartes du haut : filtrent la liste
    int m_ongletCli = OngletListeCli;
    QFrame *m_ongletsCli = nullptr;
    QPushButton *m_btnOngletCli[3] = {};
    QHash<QString, SuiviClient> m_suivisCli;               // toutes les boutiques et leurs commandes
    QComboBox *m_filtreVilleCli = nullptr, *m_filtreRaisonCli = nullptr, *m_filtreGrosCli = nullptr;
    QString m_erreurCli;                   // lecture impossible : message de la base
    QLabel *m_videCli = nullptr;           // « Aucune boutique ne correspond »
    // onglet « À suivre » et colonne de droite (client/suiviclientinterface.cpp)
    void initialiserSuiviClients();
    void actualiserSuiviClients();
    void actualiserColonneClients();       // anneau + liste courte (selon l'onglet)
    void placerSuiviClients(const QRect &panneau, const QRect &colonne);
    void ecrireAuClient(const ActionClient &action);        // e-mail de relance, à relire avant l'envoi
    void boutonsAction(class QHBoxLayout *l, const ActionClient &action);
    void rafraichirClients();              // relit la page et la fiche ouverte
    bool chercheClient(const SuiviClient &s) const;         // recherche de la barre du haut
    QTableWidget *m_tableSuiviCli = nullptr, *m_tableGrosCli = nullptr;
    QFrame *m_panneauAnneauCli = nullptr, *m_panneauDroiteCli = nullptr;
    class AnneauClients *m_anneauCli = nullptr;
    QLabel *m_titreAnneauCli = nullptr, *m_titreDroiteCli = nullptr;
    class QVBoxLayout *m_listeDroiteCli = nullptr;
    QPushButton *m_btnStatsCli = nullptr, *m_btnCarteCli = nullptr;
    bool m_modificationCli = false;        // formulaire : false = ajout, true = modification

#endif // AVEC_CLIENT
    // ======================== COMMUN ========================
private:
    // pages des modules : restent nullptr quand le module n'est pas dans ce projet (modules.h / .pro)
    EmployeInterface *m_employe = nullptr;
    QWidget *m_pageEmployes = nullptr;          // zone qui défile autour de pageEmployes
    QWidget *m_pageFormEmploye = nullptr;       // formulaire Ajouter / Modifier
    QWidget *m_pageEmploiTempsEmploye = nullptr;    // emplois du temps
    QWidget *m_pageStatsEmploye = nullptr;      // statistiques
    Fournisseurs *m_fournisseurs = nullptr;   // page du module (classe Fournisseurs)
    QWidget *m_pageFournisseurs = nullptr;    // page du stackModules qui la contient
    QWidget *m_pageEquipements = nullptr;      // page du stackModules (ui->pageEquipements)
    QWidget *m_pageCommandes = nullptr;        // page du stackModules (ui->pageCommandes)
    // ======================== ARDUINO ========================
    // Entrée en stock : balance + capteur de couleur (modules Produits et Commandes)
    void integrerBalanceArduino();
    void ouvrirBalanceArduino();
    void apresDepotArduino(const EntreeStock::Depot &d);
    EntreeStock *m_balance = nullptr;
    QPushButton *m_btnBalanceProd = nullptr;   // page Produits (à gauche de « Imprimer »)
#ifdef AVEC_EMPLOYE
    // Pointage RFID : lecteur RC522 + écran LCD (présences du module Employés)
    void integrerPointageRfid();
    void ouvrirPointageRfid();
    void apresPointageRfid(const PointageRfid::Passage &p);
    PointageRfid *m_rfid = nullptr;
    QPushButton *m_btnRfid = nullptr;          // barre du haut (à gauche de la cloche)

#endif // AVEC_EMPLOYE
    Ui::MainWindow *ui;
};

#endif // MAINWINDOW_H
