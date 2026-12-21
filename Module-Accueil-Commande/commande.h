// MODULES ACCUEIL + COMMANDE - Dar el san3aa : version autonome (style liquide)
#ifndef FUSION_COMMANDE_H_DARSAN3A
#define FUSION_COMMANDE_H_DARSAN3A

// =============================================================================
//  connection.h
// =============================================================================
#ifndef CONNECTION_H
#define CONNECTION_H

#include <QSqlDatabase>
#include <QSqlError>
#include <QDebug>
#include <QStringList>

/*
 * Classe Connection
 * Implémentation du pattern Singleton (Meyers Singleton) pour gérer
 * la connexion unique à la base de données Oracle via le pilote QODBC.
 */
class Connection
{
public:
    // Accès à l'instance unique du Singleton
    static Connection& createInstance();

    // Méthode pour établir la connexion avec Oracle
    bool createConnection();

    // Alias souvent utilisé dans les ateliers ESPRIT
    bool createconnect() { return createConnection(); }

    // Fermeture de la connexion
    void closeConnection();

    // Récupérer la base de données
    QSqlDatabase getDatabase() const { return db; }

    // Constructeur public autorisé si instanciation directe (compatibilité)
    Connection();
    ~Connection();

private:
    QSqlDatabase db;

    // Suppression de la copie pour respecter le Singleton
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
};

#endif // CONNECTION_H


// =============================================================================
//  modules.h
// =============================================================================
// =============================================================================
//  MODULES DE CE PROJET
//  Les modules compilés sont choisis dans le .pro (DEFINES += AVEC_...).
//  DARSAN_MODULES (facultatif) : modules montrés dans la barre ; absent = tous.
//  mots-clés : accueil employe produit commande client fournisseur equipement
// =============================================================================

#define DARSAN_MODULES "accueil commande"


// =============================================================================
//  design/animations.h
// =============================================================================
#ifndef ANIMATIONS_H
#define ANIMATIONS_H

// =============================================================================
//  Module Design : les animations communes à toute l'application
//
//  - BandeauMetiers  : bande de mots qui défilent sous la barre du haut (comme sur le site),
//                      avec les métiers du module affiché ;
//  - VagueSidebar    : le bas de la sidebar (bobine, fil, vague orange, vagues) en mouvement ;
//  - IndicateurMenu  : la pastille du module actif glisse d'un bouton à l'autre ;
//  - TransitionModule: changement de module : l'ancienne page s'efface derrière un fil qui coud ;
//  - Rideau          : connexion / déconnexion : les vagues montent, message, puis le rideau se lève.
//
//  Toutes les animations ne tournent que lorsque leur widget est visible.
// =============================================================================

#include <QElapsedTimer>
#include <QPixmap>
#include <QStringList>
#include <QTimer>
#include <QVector>
#include <QPointer>
#include <QWidget>
#include <functional>

class QVariantAnimation;

// -----------------------------------------------------------------------------
class BandeauMetiers : public QWidget
{
public:
    explicit BandeauMetiers(QWidget *parent = nullptr);
    void setMots(const QStringList &mots);   // fondu enchaîné vers les nouveaux mots

protected:
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;
    void resizeEvent(QResizeEvent *) override;

private:
    QPixmap rendre(const QStringList &mots) const;
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
    QStringList m_mots;
    QPixmap m_bande, m_ancienne;
    double m_changement = -10;   // instant (s) du dernier changement de mots
    bool m_sombre = false;       // mode sombre au moment du dernier dessin des mots
};

// -----------------------------------------------------------------------------
class VagueSidebar : public QWidget
{
public:
    explicit VagueSidebar(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;

private:
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
};

// -----------------------------------------------------------------------------
// Bord droit de la sidebar : la page y entre en ondulant (style liquide), avec un fil orange
class BordSidebar : public QWidget
{
public:
    explicit BordSidebar(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;

private:
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
};

// -----------------------------------------------------------------------------
class IndicateurMenu : public QWidget
{
public:
    explicit IndicateurMenu(QWidget *parent = nullptr);
    void allerA(const QWidget *bouton, bool anime = true);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QVariantAnimation *m_anim = nullptr;
    QRect m_depart, m_arrivee;
};

// -----------------------------------------------------------------------------
class TransitionModule : public QWidget
{
public:
    explicit TransitionModule(QWidget *parent = nullptr);
    // source : la zone des pages ; la nouvelle page y est photographiée une fois chargée
    void lancer(const QPixmap &ancienne, const QRect &zone, QWidget *source = nullptr);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QPixmap m_ancienne, m_nouvelle;
    QPointer<QWidget> m_source;
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
};

// -----------------------------------------------------------------------------
class Rideau : public QWidget
{
public:
    explicit Rideau(QWidget *parent);
    // auMilieu : appelé quand l'écran est couvert (changer de page) ; aLaFin : le rideau commence à se lever
    void lancer(const QString &titre, const QString &accent, const QString &sousTitre,
                std::function<void()> auMilieu, std::function<void()> aLaFin = {});

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override {}

private:
    void tic();
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
    QString m_titre, m_accent, m_sousTitre;
    std::function<void()> m_auMilieu, m_aLaFin;
    bool m_milieuFait = false;
    qint64 m_debut = 0;   // ms déjà jouées avant le dernier redémarrage de l'horloge
    QPixmap m_logo;
};


// -----------------------------------------------------------------------------
//  Fête (commande passée ou confirmée) : une guirlande de fanions tombe du haut en se
//  balançant, des confettis jaillissent des deux coins du bas et pleuvent sur l'écran,
//  avec un petit message. Ne bloque pas la souris ; disparaît seule après ~4,5 s.
// -----------------------------------------------------------------------------
// Commande passée : le bouton devient un camion « Dar el San3aa » qui part livrer, puis
// « Commande passée ✓ » avec le numéro et la date de livraison. Se détruit seul (clic : passe).
class CamionCommande : public QWidget
{
public:
    static void lancer(QWidget *parent, const QString &numero, const QString &detail, const QString &arrivee);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;

private:
    CamionCommande(QWidget *parent, const QString &numero, const QString &detail, const QString &arrivee);
    QString m_numero, m_detail, m_arrivee;
    QElapsedTimer m_horloge;
    QTimer m_tic;
    double m_finForcee = -1;
    bool m_sonJoue = false;
};

class Confettis : public QWidget
{
public:
    // crée la fête par-dessus « parent » (la zone centrale de la fenêtre) ; elle se détruit seule
    static void lancer(QWidget *parent, const QString &titre, const QString &sousTitre = QString());

protected:
    void paintEvent(QPaintEvent *) override;

private:
    explicit Confettis(QWidget *parent);
    void tic();
    void dessinerGuirlande(QPainter &p, double t, double y0, double creux, double echelle, double dephasage,
                           double opacite);
    struct Piece {
        QPointF pos, vitesse;
        double angle = 0, vAngle = 0, bascule = 0, vBascule = 0, taille = 8, depart = 0;
        QColor couleur;
        int forme = 0;   // 0 ruban, 1 rond, 2 triangle, 3 serpentin
    };
    QVector<Piece> m_pieces;
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
    double m_tPrecedent = 0;
    QString m_titre, m_sousTitre;
};

#endif   // ANIMATIONS_H


// =============================================================================
//  design/cadre.h
// =============================================================================
#ifndef CADRE_H
#define CADRE_H

// =============================================================================
//  MODULE DESIGN - le même cadre pour toute l'application (rien à changer dans les modules)
//
//  Cadre::installer(app) pose un filtre d'événements sur toute l'application :
//
//  1. FENÊTRES (QDialog de tous les modules) : à la première ouverture,
//     - les boutons du bas (Annuler, Fermer, Enregistrer, Valider, Supprimer...) prennent
//       le même style, la même hauteur (38 px) et la même police que les fenêtres de message ;
//     - ils sont rangés au même endroit partout : « Supprimer » à gauche, puis à droite
//       les boutons de retrait (Annuler, Fermer...) et enfin le bouton principal tout à droite.
//     La logique des fenêtres ne change pas : mêmes boutons, mêmes signaux.
//
//  2. RELIEF 3D : les cartes de chiffres (en haut de chaque module) et les cartes des articles
//     suivent le curseur : un reflet de lumière se place sous la souris et l'ombre part à
//     l'opposé, comme une carte qui s'incline vers vous.
// =============================================================================

#include <QString>

class QApplication;
class QWidget;

namespace Cadre {
void installer(QApplication &app);
void relief(QWidget *carte);   // donner le relief 3D à une carte précise (sinon : détection automatique)
QString styleDefilement();     // barre de défilement commune (fine, crème, arrondie)
}

#endif   // CADRE_H


// =============================================================================
//  design/calendriersemaine.h
// =============================================================================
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


// =============================================================================
//  design/cartegps.h
// =============================================================================
#ifndef CARTEGPS_H
#define CARTEGPS_H

// =============================================================================
//  MODULE FOURNISSEURS - partie GRAPHIQUE : carte GPS (OpenStreetMap)
//  Les tuiles de la carte sont téléchargées sur tile.openstreetmap.org (gardées en cache sur le disque).
//   - glisser : déplacer la carte ; molette ou boutons + / - : zoom
//   - en mode « choisir » : un clic pose l'épingle -> positionChoisie(lat, lon)
//   - chercherAdresse() : trouve une adresse (Nominatim) et y pose l'épingle
//   - l'adresse du point cliqué est retrouvée toute seule -> adresseTrouvee(texte)
//   - brancherSuggestions() : adresses proposées pendant la frappe (service gratuit Photon, en Tunisie)
// =============================================================================

#include <QHash>
#include <QPixmap>
#include <QPointF>
#include <QSet>
#include <QWidget>

class QNetworkAccessManager;
class QNetworkReply;
class QToolButton;
class QLineEdit;
class QCompleter;
class QStandardItemModel;

class CarteGps : public QWidget
{
    Q_OBJECT

public:
    explicit CarteGps(QWidget *parent = nullptr);

    void setChoixPossible(bool oui) { m_choix = oui; setCursor(oui ? Qt::CrossCursor : Qt::OpenHandCursor); }
    void setPosition(double lat, double lon, bool centrer = true);   // pose l'épingle
    void effacerPosition();
    bool aPosition() const { return m_aPosition; }
    double latitude() const { return m_lat; }
    double longitude() const { return m_lon; }
    void centrerSur(double lat, double lon, int zoom);
    void chercherAdresse(const QString &adresse);   // adresse en Tunisie, coordonnées ou lien Google Maps
    static bool lirePosition(const QString &texte, double &lat, double &lon);
    // Suggestions d'adresses en Tunisie pendant la frappe (liste sous le champ, comme un navigateur) :
    // choisir une suggestion pose l'épingle.
    void brancherSuggestions(QLineEdit *champ);

    static QString lienItineraire(double lat, double lon);   // Google Maps : itinéraire jusqu'au point
    static QString lienCarte(double lat, double lon);         // Google Maps : le point sur la carte

signals:
    void positionChoisie(double lat, double lon);
    void adresseTrouvee(const QString &adresse);
    void rechercheEchouee(const QString &message);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void resizeEvent(QResizeEvent *) override;

private:
    void chercherNominatim(const QString &adresse, int essai);
    QPointF versMonde(double lat, double lon) const;   // pixels du monde au zoom actuel
    void versGeo(const QPointF &monde, double &lat, double &lon) const;
    void zoomer(int delta, const QPointF &autour);
    void demanderTuile(int x, int y, int z);
    void retrouverAdresse(double lat, double lon);

    QNetworkAccessManager *m_reseau;
    QHash<QString, QPixmap> m_tuiles;
    QSet<QString> m_enCours;
    int m_zoom = 12;
    QPointF m_centre;              // centre de la vue, en pixels du monde
    bool m_aPosition = false;
    double m_lat = 0, m_lon = 0;
    bool m_choix = false;
    QPoint m_appui, m_dernier;
    bool m_glisse = false;
    QToolButton *m_plus, *m_moins;
    QNetworkReply *m_suggestionEnCours = nullptr;
};

#endif // CARTEGPS_H


// =============================================================================
//  design/design.h
// =============================================================================
#ifndef DESIGN_H
#define DESIGN_H

// =============================================================================
//  Module Design : l'identité visuelle commune de Dar el San3aa
//
//  Une seule source pour l'intro, la connexion, l'accueil et les animations
//  de l'application (sidebar, bandeau des métiers, transitions) :
//    - la palette (pétrole, orange, turquoise...) ;
//    - les polices du site (Playfair Display, Manrope) ;
//    - les icônes au trait (grille 24 x 24, aucun emoji) ;
//    - les cartes flottantes des métiers (un exemple par module) ;
//    - les vagues animées ;
//    - les courbes d'animation (entrée, sortie...).
// =============================================================================

#include <QPainterPath>
#include <QColor>
#include <QFont>
#include <QIcon>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVector>

class QPainter;

namespace Design {

// ---- Palette ----
inline const QColor PETROLE{"#13878A"};
inline const QColor PETROLE_CLAIR{"#1DA19F"};
inline const QColor PETROLE_FONCE{"#0F6F74"};
inline const QColor MEDAILLON{"#13878A"};
inline const QColor TEAL{"#13878A"};
inline const QColor TEAL_VIF{"#1DA19F"};
inline const QColor TURQUOISE{"#5AA29B"};
inline const QColor TURQUOISE_CLAIR{"#C4ECE2"};
inline const QColor FIL_CLAIR{"#C4ECE2"};
inline const QColor ORANGE{"#E2712B"};
inline const QColor ORANGE_FONCE{"#B9561A"};
inline const QColor PECHE{"#F4C29F"};
inline const QColor CREME_ORANGE{"#FBEADB"};
inline const QColor ENCRE{"#16363A"};
inline const QColor ENCRE_FONCEE{"#0E2A2D"};
inline const QColor TEXTE_DOUX{"#4B6461"};
inline const QColor GRIS{"#8C918A"};
inline const QColor BORDURE{"#EAE2D5"};
inline const QColor FOND_CLAIR{"#FAF6EF"};
inline const QColor BLEU_HIVER{"#4A7391"};
inline const QColor BLEU_PALE{"#E6EDF1"};
inline const QColor VERT{"#3F7A58"};
// ---- Identité « Atelier » (carte de visite) ----
inline const QColor NUIT{"#0F6F74"};      // sidebar, surfaces sombres
inline const QColor MENTHE{"#C4ECE2"};    // menthe du logo
inline const QColor SAUGE{"#5AA29B"};
inline const QColor CREME{"#FAF6EF"};     // fond des pages
inline const QColor LIN{"#F3EDE3"};
inline const QColor PAPIER{"#FFFDF8"};    // cartes
inline const QColor TRAIT{"#EAE2D5"};     // bordures
inline const QColor BRIQUE{"#B4432F"};
inline const QString TITRE_SERIF = "DS Playfair";   // Playfair Display (regular / bold)
inline const QString ARABE = "DS Lemonada";        // slogan arabe de la carte de visite

// ---- Polices (fichiers fonts/, déclarés dans resources.qrc) ----
inline const QString TITRE    = "DS Playfair Bold";
inline const QString ITALIQUE = "DS Playfair Italic";
inline const QString TEXTE    = "DS Manrope";
inline const QString GRAS     = "DS Manrope ExtraBold";
void chargerPolices();   // une seule fois, avant le premier dessin
QFont police(const QString &famille, double px, double espacement = 100);

// ---- Courbes d'animation ----
double borne(double v);
double phase(double t, double debut, double duree);   // 0 -> 1 entre debut et debut + duree
double sortieCubique(double x);
double sortieQuartique(double x);                      // ~ cubic-bezier(.2,.7,.2,1) du site
double entreeSortie(double x);
double rebond(double x);
QColor alpha(QColor c, double a);

// ---- Icônes au trait (grille 24 x 24) ----
// utilisateur, utilisateurs, cadenas, oeil, oeil-barre, fleche, alerte, flocon, camion, cle, ciseaux,
// tshirt, panier, boite, magasin, tendance, horloge, check, plus, telecharger, calendrier, pouls, etoile
void icone(QPainter &p, const QString &nom, const QRectF &zone, const QColor &couleur, double epaisseur = 2.0);
QIcon iconeQt(const QString &nom, const QColor &couleur, double epaisseur = 2.0);

// ---- Motif d'étoiles à 8 branches (fond de la carte de visite) ----
void fleur(QPainterPath &chemin, const QPointF &centre, double rayon);          // fleur à 8 pétales du logo
void fleurEmboitee(QPainterPath &chemin, const QPointF &centre, double rayon);  // 3 fleurs l'une dans l'autre
void etoile(QPainter &p, const QPointF &centre, double rayon, const QColor &couleur, double epaisseur = 1.0);
void motifEtoiles(QPainter &p, const QRectF &zone, const QColor &couleur, double pas = 96, double epaisseur = 1.0,
                  const QPointF &decalage = QPointF());

// ---- Ombre douce sous une carte ----
void ombre(QPainter &p, const QRectF &r, double rayon, double echelle = 1.0, double force = 1.0);

// ---- Cartes flottantes des métiers (un exemple par module) ----
struct Carte
{
    QString icone;
    QColor accent;      // couleur de l'icône et du texte en couleur
    QColor fondIcone;   // carré derrière l'icône
    QString module;     // « PRODUITS », « COMMANDES »...
    QString texte;      // « Laine → Hiver »...
    bool orange = false;   // carte pleine orange (mise en avant)
};
QVector<Carte> cartesMetiers();                     // Produits, Commandes, Équipements, Employés, Atelier, Fournisseurs
QSizeF tailleCarte(const Carte &c, double s);
QRectF dessinerCarte(QPainter &p, const QPointF &origine, const Carte &c, double s, double opacite = 1.0);

// ---- Vagues (bas de l'intro, de la connexion, de la sidebar, du bandeau d'accueil) ----
struct Vague
{
    QColor couleur;
    double hauteur;     // hauteur moyenne au-dessus du bas de la zone (px, avant échelle)
    double amplitude;   // px, avant échelle
    double periode;     // secondes pour un tour complet
    double sens;        // 1 ou -1
    double dephasage;   // radians
};
// dessine les vagues dans « zone » ; montee = 0 (sous la zone) -> 1 (à leur place)
void dessinerVagues(QPainter &p, const QRectF &zone, const QVector<Vague> &vagues, double t, double s,
                    double montee = 1.0, double frequence = 1.0);

}   // namespace Design

#endif   // DESIGN_H


// =============================================================================
//  design/dialogue.h
// =============================================================================
#ifndef DIALOGUE_H
#define DIALOGUE_H

// Petites fenêtres communes (message, confirmation) et palette claire des pages.
// Avant dans le module Atelier (AtelierUi) ; gardées ici pour les modules qui les utilisent.

#include <QString>

class QWidget;

namespace Dialogue {
void paletteClaire(QWidget *w);              // fond clair partout (thème sombre de Windows)
// type : "info", "succes", "alerte", "erreur"
void message(QWidget *parent, const QString &titre, const QString &texte, const QString &type = "info");
bool confirmer(QWidget *parent, const QString &titre, const QString &texte, const QString &oui = "Confirmer",
               bool danger = false);
}

#endif // DIALOGUE_H


// =============================================================================
//  design/excelmaison.h
// =============================================================================
#ifndef EXCELMAISON_H
#define EXCELMAISON_H

// =============================================================================
//  Export Excel commun (.xlsx écrit directement, pas besoin d'Excel) aux couleurs de l'appli,
//  et son aperçu dans la page « Imprimer » : même titre, mêmes colonnes et mêmes couleurs que le PDF.
// =============================================================================

#include <QColor>
#include <QImage>
#include <QList>
#include <QString>

namespace ExcelMaison {

struct Cellule {
    QString texte;    // "\n" = retour à la ligne dans la case
    QColor couleur;   // invalide = couleur normale
    bool gras = false;
};

enum Genre { Titre, SousTitre, Section, Entete, Ligne, Texte, Vide };

struct Rang {
    Genre genre = Ligne;
    QList<Cellule> cellules;
};

struct Feuille {
    QString nom;              // nom de l'onglet (31 caractères au plus)
    QList<double> largeurs;   // largeur de chaque colonne, en caractères
    QList<Rang> rangs;
    int colonnes() const;
};

bool ecrire(const QString &chemin, const QList<Feuille> &feuilles, QString *erreur);

// Aperçu d'une feuille telle qu'Excel l'affichera (lettres de colonnes, numéros de lignes, onglets en bas).
QImage apercu(const QList<Feuille> &feuilles, int indexFeuille, int largeurPx, double dpr = 1.0);

} // namespace ExcelMaison

#endif // EXCELMAISON_H


// =============================================================================
//  produit/produit.h
// =============================================================================
#ifndef PRODUIT_H
#define PRODUIT_H

#include <QColor>
#include <QDate>
#include <QDateTime>
#include <QStringList>
#include <QImage>
#include <QList>
#include <QMap>
#include <QPair>
#include <QString>
#include <QSqlQuery>
#include <QSqlQueryModel>

/* Classe Produit (Modèle) : un produit = un PAQUET de grossiste, toutes tailles.
 *
 *   PRODUIT(ID_PRODUIT, NOM, CATEGORIE, MATIERE, COULEUR, TAILLE, PRIX, QUANTITE,
 *           IMAGE, #ID_FOURNISSEUR, DESCRIPTION [, TYPE_TISSU, SAISON])
 *
 *   - PRIX      = prix d'UNE pièce ; le prix du paquet = PRIX x nombre de pièces du paquet
 *   - QUANTITE  = nombre de paquets en stock
 *   - TAILLE    = composition du paquet, une taille et son nombre de pièces : "XS:5;S:5;M:5;L:5;XL:5;XXL:5"
 *   - COULEUR   = nom + code hexadécimal : "Bordeaux #B4432F"
 *   - ID_FOURNISSEUR = clé étrangère vers FOURNISSEUR (NULL = aucun fournisseur)
 *   - COULEURS_DISPO = autres couleurs disponibles du même article : "Gris #8C918A;Jaune #C2861E"
 *                 (COULEUR reste la couleur de l'article SUR LA PHOTO ; les autres couleurs n'ont pas
 *                 de photo : l'IA de recoloration les fabrique à partir de cette photo).
 *                 Colonne créée par sql/darsan3a_base.sql (sans elle : une seule couleur).
 *   - STOCK_COULEURS = stock de CHAQUE couleur : paquets en stock, prix d'une pièce et composition du paquet,
 *                 ex : "#16363A=3|6.000|XS:5,S:5,M:5;#8C918A=2|6.500|XS:4,S:4,M:4"
 *                 (la couleur de la photo en premier). Les colonnes communes restent remplies pour les
 *                 autres modules : QUANTITE = total des paquets de toutes les couleurs, PRIX et TAILLE =
 *                 ceux de la couleur de la photo. Colonne créée par sql/maj_sans_perte.sql
 *                 (sans elle : un seul stock, un seul prix et une seule composition pour toutes les couleurs).
 *   - TYPE_TISSU, SAISON : 2 colonnes créées par sql/darsan3a_base.sql.
 *                 SAISON = saison proposée par l'IA (predireSaison), modifiable par l'utilisateur.
 *                 Sans ces 2 colonnes l'application marche aussi : la saison est recalculée par l'IA
 *                 à chaque lecture, mais le type de tissu et une saison forcée ne sont pas gardés.
 *
 * Organisation du module Produits (dossier produit/) :
 *   - produit.h / produit.cpp                   : tout le "métier" (SQL, IA saison, IA de recoloration,
 *                                                 tendances, stock par couleur, facture pro forma,
 *                                                 demande de production envoyée en notification)
 *   - produitinterface.h / produitinterface.cpp : toute la partie graphique (cartes, formulaire,
 *                                                 couleurs disponibles, dessin et impression)
 *
 * Toutes les requêtes SQL de l'application sont ici (architecture Modèle-Vue).
 * Les requêtes sont préparées (prepare + addBindValue) et passent par la connexion
 * unique ouverte par le Singleton Connection.
 */
class Produit;

/* Résultat de l'IA qui détecte la saison (Produit::predireSaison).
 *
 * L'IA combine deux sources :
 *  1) Connaissances textiles (système expert) : chaque caractéristique donne un "indice de chaleur"
 *     de 0 (très léger) à 10 (très chaud) : matière 45 %, type de tissu 30 %, coupe 15 %, couleur 10 %.
 *     L'indice est comparé au centre de chaque saison (Été 2, Printemps 4, Automne 6, Hiver 8.5) :
 *     plus il est proche, plus la saison est probable (courbe en cloche, puis pourcentages).
 *  2) Apprentissage (k plus proches voisins) : les paquets déjà enregistrés avec la même matière,
 *     le même tissu ou la même catégorie votent pour leur saison (jusqu'à 40 % du résultat).
 */
struct PredictionSaison
{
    QString saison;                       // "Printemps", "Ete", "Automne", "Hiver" ("" si rien n'est connu)
    QMap<QString, double> pourcentages;   // saison -> 0..100
    double confiance = 0;                 // pourcentage de la saison choisie
    double indiceChaleur = -1;            // 0..10 (-1 = inconnu)
    int voisins = 0;                      // articles similaires trouvés dans la base
    QStringList raisons;                  // explications lisibles
};

/* Photo préparée pour l'IA de recoloration (Produit::preparerPhoto puis Produit::recolorer).
 *
 * On n'enregistre qu'UNE photo par article. Pour montrer l'article dans une autre couleur :
 *  1) Segmentation (vision par ordinateur) : le fond est trouvé par "croissance de région" à partir
 *     des bords de la photo (pixels proches de la couleur du fond, de proche en proche) ; les zones
 *     transparentes d'un PNG détouré comptent aussi comme fond. Tout le reste = l'article.
 *     Le masque est adouci sur les contours pour que la nouvelle couleur ne "bave" pas.
 *  2) Transfert de couleur : chaque pixel de l'article prend la teinte et la saturation de la couleur
 *     choisie ; sa luminosité garde l'écart du pixel par rapport à la luminosité moyenne de l'article
 *     (plis, ombres, texture du tissu, coutures). La moyenne de l'article = exactement la couleur choisie.
 * La préparation (masque, statistiques) est faite une seule fois ; chaque couleur est ensuite rapide.
 */
struct PhotoIa
{
    QImage image;                    // photo (réduite si elle est très grande), format ARGB32
    QVector<float> masque;           // un nombre par pixel : 1 = article, 0 = fond (contours adoucis)
    double luminanceMoyenne = 0.5;   // luminosité moyenne de l'article (0..1)
    double luminanceEcart = 0.1;     // écart-type de la luminosité (contraste des plis)
    double partArticle = 0;          // part de la photo occupée par l'article (0..1)
    QColor couleurDetectee;          // couleur dominante de l'article sur la photo
    bool estValide() const { return !image.isNull(); }
};

class Produit
{
public:
    using Couleur = QPair<QString, QString>;   // (nom, code hexadécimal), ex : ("Gris", "#8C918A")
    Produit() = default;
    Produit(int id, const QString &nom, const QString &categorie, const QString &matiere,
            const QString &couleur, const QString &couleurCode, double prixPiece, int stockPaquets,
            const QString &image, int idFournisseur, const QString &description,
            const QMap<QString, int> &composition, const QString &typeTissu = QString(),
            const QString &saison = QString());

    // Getters
    int id() const { return m_id; }
    QString nom() const { return m_nom; }
    QString categorie() const { return m_categorie; }
    QString matiere() const { return m_matiere; }
    QString couleur() const { return m_couleur; }          // nom de la couleur (ex : "Bordeaux")
    QString couleurCode() const { return m_couleurCode; }  // code hexadécimal (ex : "#B4432F"), peut être vide
    double prixPiece() const { return m_prixPiece; }
    int stockPaquets() const { return m_stockPaquets; }
    QString image() const { return m_image; }
    int idFournisseur() const { return m_idFournisseur; }  // 0 = aucun fournisseur
    QString description() const { return m_description; }
    QMap<QString, int> composition() const { return m_composition; }   // taille -> nombre de pièces
    QString typeTissu() const { return m_typeTissu; }      // ex : "Maille", "Toile"
    QString saison() const { return m_saison; }            // "Printemps", "Ete", "Automne", "Hiver" ou ""
    bool saisonCalculee() const { return m_saisonCalculee; }   // true = pas en base, recalculée par l'IA
    // Genre : "Femme", "Homme", "Mixte" ou "Enfant" (colonne GENRE, sql/maj_genre_produit.sql).
    // Sans la colonne (ou vide) : déduit de la catégorie (Robe, Jupe -> Femme ; Costume -> Homme ; sinon Mixte).
    QString genre() const { return m_genre; }
    bool genreCalcule() const { return m_genreCalcule; }   // true = pas en base, déduit de la catégorie
    void setGenre(const QString &genre) { m_genre = genre; m_genreCalcule = false; }
    static const QStringList GENRES;                       // Femme, Homme, Mixte, Enfant
    static QString deduireGenre(const QString &categorie, const QString &nom = QString());
    static bool baseAvecGenre();                           // la colonne GENRE existe-t-elle ?

    int totalPieces() const;                                   // pièces dans un paquet
    double prixPaquet() const { return m_prixPiece * totalPieces(); }

    // Couleurs disponibles : la couleur de la photo (COULEUR) + les autres (COULEURS_DISPO)
    QList<Couleur> autresCouleurs() const { return m_autresCouleurs; }
    QList<Couleur> couleursDisponibles() const;   // couleur de la photo en premier, puis les autres
    static constexpr int MAX_AUTRES_COULEURS = 7; // COULEURS_DISPO = VARCHAR2(250)

    // ---------- Stock par couleur ----------
    // Chaque couleur a ses propres paquets en stock, son prix d'une pièce et la composition de son paquet.
    struct StockCouleur {
        QString code;                     // code hexadécimal de la couleur (clé), ex : "#16363A"
        int paquets = 0;                  // paquets en stock dans cette couleur
        double prixPiece = 0;             // prix d'une pièce dans cette couleur
        QMap<QString, int> composition;   // taille -> nombre de pièces dans un paquet
        int totalPieces() const;
        double prixPaquet() const { return prixPiece * totalPieces(); }
    };
    bool stockParCouleur() const { return !m_stocks.isEmpty(); }   // false = ancienne donnée : un seul stock
    QList<StockCouleur> stocksCouleurs() const { return m_stocks; }
    StockCouleur stockCouleur(const QString &code) const;   // stock d'une couleur (celui du paquet si inconnu)
    // Remplace les stocks (couleur de la photo en premier) : met aussi à jour PRIX, TAILLE et QUANTITE (total)
    void setStocksCouleurs(const QList<StockCouleur> &stocks);
    Produit pourCouleur(const Couleur &couleur) const;   // le même paquet dans cette couleur (détail, pro forma)
    QString nomDeCouleur(const QString &code) const;     // "#16363A" -> "Noir" (couleurs de l'article)
    static bool baseAvecStockCouleurs();                 // la colonne STOCK_COULEURS existe-t-elle ?
    static constexpr int MAX_STOCK_COULEURS = 1000;      // STOCK_COULEURS = VARCHAR2(1000)

    // Setters
    void setId(int id) { m_id = id; }
    void setSaison(const QString &saison) { m_saison = saison; }
    void setAutresCouleurs(const QList<Couleur> &couleurs) { m_autresCouleurs = couleurs; }

    // Fonctionnalités de base relatives à l'entité Produit (CRUD)
    bool ajouter(QString *erreur = nullptr);             // Create
    QSqlQueryModel *afficher();                          // Read : modèle pour un QTableView
    bool modifier(QString *erreur = nullptr);            // Update
    bool supprimer(int id, QString *erreur = nullptr);   // Delete
    static QList<Produit> lister(QString *erreur = nullptr);   // Read : tous les paquets (cartes)
    bool charger(int id, QString *erreur = nullptr);     // Read : un seul paquet (détail, formulaire)
    static int prochainId();                             // identifiant du prochain paquet (affiché "PRD-0007")

    // Divers
    static QList<QPair<int, QString>> listerFournisseurs();   // (ID_FOURNISSEUR, nom) pour la liste déroulante
    static QString nomFournisseur(int idFournisseur);
    static QMap<int, int> ventesParProduit();   // ID_PRODUIT -> pièces vendues (table CONTENIR)
    static QStringList listerCategories();   // catégories déjà enregistrées dans PRODUIT
    static QStringList listerMatieres();     // matières déjà enregistrées dans PRODUIT
    static QStringList listerTypesTissu();   // types de tissu déjà enregistrés dans PRODUIT
    QString verifier() const;   // contrôle de saisie : "" si tout est correct, sinon le message d'erreur

    // Statistiques de ventes (métier "Tendances") : lignes de commande CONTENIR + PRODUIT
    struct Stat { QString nom; int ventes = 0; QString couleur; };
    struct Tendances {
        QList<Stat> articles;   // "Robe · Lin"   (catégorie · matière)
        QList<Stat> matieres;   // "Lin"
        QList<Stat> couleurs;   // "Blanc"  (+ code hexadécimal pour la pastille)
        int totalPieces = 0;    // quantités vendues au total
        int commandes = 0;      // nombre de commandes prises en compte
        QString source;         // "CONTENIR" ou "COMMANDE" (colonne PRODUITS)
        QString erreur;
    };
    static Tendances tendances();

    // ---------- Métier innovant : IA qui détecte la saison ----------
    static const QStringList SAISONS;   // Printemps, Ete, Automne, Hiver (valeurs de la colonne SAISON)
    // historique = paquets déjà enregistrés (exemples) ; idIgnore = article en cours de modification
    static PredictionSaison predireSaison(const QString &matiere, const QString &typeTissu,
                                          const QString &categorie, const QString &couleurHex,
                                          const QList<Produit> &historique = {}, int idIgnore = 0);
    static QString nomSaison(const QString &code);   // "Ete" -> "Été"
    static QStringList tissusConnus();              // types de tissu proposés dans le formulaire
    static void trierParSaison(QList<Produit> &liste);   // Printemps, Été, Automne, Hiver, puis à définir

    // ---------- Métier innovant : IA qui recolore la photo (une seule photo pour toutes les couleurs) ----------
    static PhotoIa preparerPhoto(const QImage &photo, int tailleMax = 900);   // segmentation + statistiques
    static QImage recolorer(const PhotoIa &photo, const QColor &cible);        // article dans la couleur cible
    static bool baseAvecCouleurs();   // la colonne COULEURS_DISPO existe-t-elle ?

    // ---------- Métier : facture pro forma ----------
    // Document remis au client AVANT la confirmation de la commande (devis chiffré, sans valeur comptable) :
    // il devient une facture quand la commande est confirmée. Le client choisit les paquets voulus dans
    // chaque couleur ; chaque couleur a son prix d'une pièce et la composition de son paquet.
    static constexpr double TAUX_TVA = 0.19;         // TVA, taux normal
    static constexpr double TIMBRE_FISCAL = 1.000;   // DT
    struct LigneFacture {                // une couleur de la facture pro forma
        Couleur couleur;                 // (nom, code hexadécimal)
        QMap<QString, int> composition;  // pièces par taille dans un paquet
        int piecesParPaquet = 0;
        double prixPiece = 0, prixPaquet = 0;
        int paquets = 0;                 // paquets voulus
        int stockDisponible = 0;         // paquets en stock dans cette couleur
        double montant = 0;              // prixPaquet x paquets
    };
    struct FactureProForma {
        QString numero;              // PF-AAAAMMJJ-0004
        QDate date, validite;        // valable 15 jours
        QList<LigneFacture> lignes;  // seulement les couleurs voulues (paquets > 0)
        int totalPaquets = 0, totalPieces = 0;
        double totalHt = 0, tva = 0, timbre = 0, totalTtc = 0;
        bool avecTva = true;
        QString fournisseur;
    };
    // paquetsParCouleur : code hexadécimal de la couleur -> paquets voulus
    FactureProForma factureProForma(const QMap<QString, int> &paquetsParCouleur, bool avecTva) const;

    // ---------- Métier : demande de production (envoyée à l'atelier) ----------
    // Pour chaque couleur : le stock actuel, les paquets à produire et la composition des paquets.
    // La demande est enregistrée pour l'atelier (module Atelier, une demande par couleur) et notifiée (cloche).
    struct BesoinCouleur {
        Couleur couleur;                  // (nom, code hexadécimal)
        int stockActuel = 0;              // paquets déjà en stock
        int paquets = 0;                  // paquets à produire
        QMap<QString, int> composition;   // pièces par taille dans un paquet
        int piecesParPaquet() const;
        int pieces() const { return paquets * piecesParPaquet(); }   // pièces à produire
    };
    struct DemandeProduction {
        QString numero;                       // DP-AAAAMMJJ-0006
        QDate date, dateSouhaitee;
        QString priorite;                     // "Normale", "Urgente", "Faible"
        QString note;
        QList<BesoinCouleur> besoins;         // seulement les couleurs à produire (paquets > 0)
        QMap<QString, int> piecesParTaille;   // total à couper / coudre pour chaque taille
        int totalPaquets = 0, totalPieces = 0;
        QString resume() const;   // texte de la notification : "6 paquet(s) · marron 2, Violet 2 · pour le 29/11/2026"
    };
    static const QStringList PRIORITES;   // Normale, Urgente, Faible
    // Besoins proposés : chaque couleur est complétée jusqu'à "objectif" paquets en stock
    QList<BesoinCouleur> besoinsProposes(int objectif) const;
    DemandeProduction demandeProduction(const QList<BesoinCouleur> &besoins, const QDate &dateSouhaitee,
                                        const QString &priorite, const QString &note) const;

    static const QStringList TAILLES;   // XS, S, M, L, XL, XXL
    static const QList<QPair<QString, QString>> COULEURS;   // couleurs proposées (nom, code hexadécimal)
    static QString codeCouleur(const QString &nom);         // code connu d'une couleur, sinon gris
    QString codeAffiche() const { return m_couleurCode.isEmpty() ? codeCouleur(m_couleur) : m_couleurCode; }

private:
    int m_id = 0;
    QString m_nom, m_categorie, m_matiere, m_couleur, m_couleurCode, m_image, m_description, m_saison;
    QString m_typeTissu;
    bool m_saisonCalculee = false;
    QString m_genre;
    bool m_genreCalcule = true;
    double m_prixPiece = 0;
    int m_stockPaquets = 0;
    int m_idFournisseur = 0;
    QMap<QString, int> m_composition;
    QList<Couleur> m_autresCouleurs;
    QList<StockCouleur> m_stocks;   // stock de chaque couleur (vide = ancienne donnée sans STOCK_COULEURS)

    QString couleurPourBase() const;              // "Nom #RRGGBB" -> colonne COULEUR
    QString autresCouleursPourBase() const;       // "Gris #8C918A;Jaune #C2861E" -> colonne COULEURS_DISPO
    void lireAutresCouleurs(const QString &texte);
    QString stocksPourBase() const;               // -> colonne STOCK_COULEURS
    void lireStocks(const QString &texte);        // colonne STOCK_COULEURS -> m_stocks (+ accord avec QUANTITE)
    void lireCouleurDeBase(const QString &texte); // colonne COULEUR -> nom + code
    void lireLigne(const QSqlQuery &q);           // remplit l'objet à partir d'un SELECT complet
    QString compositionPourBase() const;                          // composition -> colonne TAILLE
    static QMap<QString, int> lireComposition(const QString &texte);   // colonne TAILLE -> composition
};


#ifdef AVEC_COMMANDE   // devis -> commande : seulement avec le module Commande
// #############################################################################
//  DEVIS (remplace la facture pro forma) : métier du devis, des ventes et de la fabrication
// #############################################################################

// =============================================================================
//  MODULE PRODUIT - DEVIS (partie MÉTIER)
//
//  Le devis remplace la facture pro forma. Cycle complet :
//
//   1) DEVIS (page Produits) : on choisit le client (son e-mail, son téléphone et son adresse se
//      remplissent seuls), les articles (produit + couleur + paquets), une remise (% ou DT) : le total
//      se recalcule. « Imprimer / envoyer » : PDF avec le cachet de Dar el San3aa, la date et l'heure,
//      envoyé par e-mail au client avec deux boutons : Confirmer / Refuser (page web du serveur de suivi).
//                                                                  -> table DEVIS
//   2) CONFIRMATION : par le lien (le client clique), ou dans l'application (« Confirmé par téléphone »,
//      « Confirmé par e-mail »). Le devis devient une COMMANDE (page Commandes) :
//      client, articles, remise du devis, adresse, livreur choisi automatiquement.
//   3) VÉRIFICATION DU STOCK (couleur par couleur) : ex. 10 robes demandées, 9 en stock.
//      Ce qui manque est noté dans COMMANDE.A_FABRIQUER ; la commande affiche « Fabriquer »
//      (tableau + détail) et une notification arrive dans la cloche.
//   4) FABRIQUER : un ORDRE DE FABRICATION par couleur part à l'Atelier (table DEMANDE_PRODUCTION,
//      numéro OF-CMD-006, ID_COMMANDE = la commande). Quand l'atelier le marque « Prête », les paquets
//      vont directement dans la commande (pas dans le stock) : la commande est complète.
//   5) BON DE LIVRAISON : dès que la commande est complète, « Imprimer le bon de livraison ».
//   6) FACTURE : quand le client confirme la réception (lien de suivi + signature avec le doigt),
//      la facture est faite avec sa signature et le cachet, puis envoyée par e-mail.
//
//  Stock : à la confirmation, la commande prend tout ce qui est en stock. Les paquets qui manquent
//  sont « réservés d'avance » (QUANTITE est augmentée du manque juste avant que la commande les retire) :
//  le stock reste à 0, jamais négatif. Si la commande est annulée ou supprimée avant la fabrication,
//  ces paquets qui n'existent pas encore sont retirés (Fabrication::retirerStockAvance).
//
//  La partie graphique (fenêtre du devis, liste, PDF, fenêtre « Fabriquer », facture) est dans
//  devisinterface.h / devisinterface.cpp.
// =============================================================================


struct Vente;

// ---------------------------------------------------------------------------
//  Une ligne du devis : un produit dans UNE couleur
// ---------------------------------------------------------------------------
struct LigneDevis
{
    int idProduit = 0;
    QString couleurNom;               // « Blanc »
    QString couleurCode;              // « #FFFDF8 »
    int paquets = 0;
    double prixPiece = 0;             // prix d'une pièce dans cette couleur
    QMap<QString, int> composition;   // pièces par taille dans un paquet

    // lus dans PRODUIT (affichage, PDF) : pas enregistrés dans le devis
    QString produit, categorie, matiere, typeTissu, saison, image;
    int stock = 0;                    // paquets en stock dans cette couleur (au moment de la lecture)

    int piecesParPaquet() const;
    double prixPaquet() const { return prixPiece * piecesParPaquet(); }
    double montant() const { return prixPaquet() * paquets; }
    int manque() const { return qMax(0, paquets - stock); }
};

// Un client de la table CLIENTS (coordonnées remplies toutes seules)
struct ClientDevis
{
    QString id, nom, email, tel, ville;
};

class Devis
{
public:
    static const QStringList STATUTS;            // Brouillon, Envoyé, Confirmé, Refusé
    static constexpr int JOURS_VALIDITE = 15;

    QString numero;                              // DV-001
    QString idClient, client, email, tel, adresse;
    QDateTime date;                              // date et heure du devis (cachet)
    QDate validite;                              // valable jusqu'au
    QDate dateLivraison;                         // livraison souhaitée
    QList<LigneDevis> lignes;
    double remise = 0;                           // valeur saisie
    bool remiseEnPourcent = true;                // true : %, false : DT
    QString note;
    QString statut = "Brouillon";
    QString canal;                               // réponse : Lien, E-mail, Téléphone
    QDateTime dateReponse;
    QString idCommande;                          // commande créée à la confirmation

    // calculs
    double sousTotal() const;
    double montantRemise() const;                // en DT, jamais plus que le sous-total
    double remisePourcent() const;               // remise exprimée en %
    double total() const;                        // à payer
    int totalPaquets() const;
    int totalPieces() const;
    bool expire() const { return statut == "Envoyé" && validite.isValid() && validite < QDate::currentDate(); }
    QString statutAffiche() const { return expire() ? QString("Expiré") : statut; }
    QString verifier() const;                    // "" si le devis peut être enregistré
    QString resumeArticles() const;              // « Robe brodée (Blanc) ×3, Kaftan ×1 »

    // CRUD (table DEVIS)
    static bool preparerBase(QString *erreur = nullptr);   // table DEVIS + COMMANDE.A_FABRIQUER
    static QString prochainNumero();
    bool enregistrer(QString *erreur = nullptr);            // ajout ou mise à jour
    bool charger(const QString &numero);
    static QList<Devis> lister();                           // les plus récents d'abord
    static bool supprimer(const QString &numero, QString *erreur = nullptr);
    void completerLignes();                                 // nom, photo, stock... lus dans PRODUIT

    // clients
    static QList<ClientDevis> clients();
    static ClientDevis infosClient(const QString &id);

    // réponse du client
    //  confirmer : le devis devient une commande (*idCommande) ; le stock est vérifié couleur par couleur
    static bool confirmer(const QString &numero, const QString &canal, QString *idCommande, QString *erreur);
    static bool refuser(const QString &numero, const QString &canal, QString *erreur = nullptr);
    static bool marquerEnvoye(const QString &numero);
    static QString devisDeCommande(const QString &idCommande);   // numéro du devis d'une commande ("" sinon)
    static QList<Vente> ventes();                                // devis + commandes, les plus récents d'abord

    // page web ouverte par le lien de l'e-mail (serveur de suivi, adresse /d/DV-001/<jeton>)
    static QString pageWeb(const Devis &d, const QString &lienAction, const QString &message);
    static QString texteLignes(const QList<LigneDevis> &l);       // -> colonne LIGNES
    static QList<LigneDevis> lireLignes(const QString &texte);
};

// ---------------------------------------------------------------------------
//  VENTE (onglet « Ventes » de la page Commandes) : un devis et / ou sa commande, avec les étapes
//    Devis -> (Fabriquer) -> Bon de commande -> Bon de livraison -> Facture
// ---------------------------------------------------------------------------
struct Vente
{
    QString devis, statutDevis, canal;   // devis vide = commande passée sans devis
    QDateTime dateDevis;
    QString idCommande, idClient, client, statutCommande, paiement;
    QDate dateCommande;
    QString fabrication;                 // "" rien à fabriquer, "A" à fabriquer, "F" à l'atelier, "P" fabriqué
    double brut = 0, montantRemise = 0, total = 0;
    QString remise;                      // « 5 % », « 50,000 DT » ("" = pas de remise)
    QStringList calcul;                  // « Robe brodée (Blanc) : 10 × 2 268,000 = 22 680,000 DT »
    QDateTime date() const { return dateDevis.isValid() ? dateDevis : QDateTime(dateCommande, QTime(0, 0)); }
};

// ---------------------------------------------------------------------------
//  FABRICATION : ce qui manque dans le stock pour une commande (COMMANDE.A_FABRIQUER)
// ---------------------------------------------------------------------------
struct ArticleAFabriquer
{
    int idProduit = 0;
    QString produit;
    QString couleurNom, couleurCode;
    int paquets = 0;
    QMap<QString, int> composition;
    QString etat = "A";               // A = à fabriquer, F = ordre envoyé à l'atelier, P = fabriqué
    int idDemande = 0;                // ordre de fabrication (DEMANDE_PRODUCTION)

    int pieces() const;
};

class Fabrication
{
public:
    static QList<ArticleAFabriquer> articles(const QString &idCommande);
    static bool enregistrer(const QString &idCommande, const QList<ArticleAFabriquer> &articles);
    // "" : rien à fabriquer (ou tout est fabriqué) ; "A" : bouton « Fabriquer » ; "F" : en fabrication
    static QString etat(const QString &idCommande);
    static QMap<QString, QString> etats();       // toutes les commandes qui attendent (tableau des commandes)
    static bool attend(const QString &idCommande) { return !etat(idCommande).isEmpty(); }
    static QString resume(const QList<ArticleAFabriquer> &articles, bool seulementAFaire = true);

    // « Fabriquer » : la boutique fabrique ce qui manque ; les paquets sont marqués fabriqués
    static bool lancer(const QString &idCommande, QString *erreur);
    // commande annulée / supprimée : les paquets réservés d'avance (pas encore fabriqués) sont retirés
    static void retirerStockAvance(const QList<ArticleAFabriquer> &articles);
    static void commandeAnnulee(const QString &idCommande);
};


#endif // AVEC_COMMANDE
#endif // PRODUIT_H


// =============================================================================
//  produit/produitinterface.h
// =============================================================================
#ifndef PRODUITINTERFACE_H
#define PRODUITINTERFACE_H

// =============================================================================
//  MODULE PRODUIT - partie GRAPHIQUE (interface)
//
//  Organisation du module Produits (dossier produit/) :
//    - produit.h / produit.cpp                   : partie MÉTIER, classe Produit
//                                                  (SQL Oracle, IA saison, tendances, stock par couleur,
//                                                   facture pro forma, demande de production)
//    - produitinterface.h / produitinterface.cpp : partie GRAPHIQUE
//                                                  (cartes, formulaire, détail, dessin et impression
//                                                   du catalogue et de la facture pro forma,
//                                                   demande de production envoyée en notification)
//
//  Les méthodes de la page Produits (on_btnAjouter_clicked, afficherProduits, formulaire, detail...)
//  sont déclarées dans mainwindow.h (zone MODULE PRODUIT) et écrites dans produitinterface.cpp.
//  Ce fichier déclare les outils graphiques qu'elles utilisent.
// =============================================================================
// (#include "excelmaison.h" : dans ce fichier)
// (#include "produit.h" : dans ce fichier)

#include <QColor>
#include <QWidget>
#include <QDateTime>
#include <QIcon>
#include <QPointF>
#include <QFont>
#include <QImage>
#include <QList>
#include <QMap>
#include <QPixmap>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

class QComboBox;
class QEvent;
class QMouseEvent;
class QPaintEvent;
class QFrame;
class QLabel;
class QPainter;
class QDialog;
class QPushButton;
class QRectF;
class QPrinter;
class QPushButton;
class QRectF;
class QScrollArea;
class QVBoxLayout;

namespace ProduitInterface {

// =============================================================================
// OUTILS DE L'INTERFACE
// =============================================================================

// Couleurs proposées : Produit::COULEURS (nom affiché, code de la pastille)
inline const auto &COULEURS = Produit::COULEURS;

// Saisons : code enregistré dans SAISON (sans accent, proposé par Produit::predireSaison), nom affiché, couleur du badge
struct Saison { QString code, nom, couleur; };
inline const QList<Saison> SAISONS = {{"Printemps", "Printemps", "#3F7A58"},
                                      {"Ete", "Été", "#B9561A"},
                                      {"Automne", "Automne", "#B9561A"},
                                      {"Hiver", "Hiver", "#1DA19F"}};

QColor lireCouleur(QString texte);                     // "#13878A" ou "1A8F8A" -> couleur (invalide si incorrect)
QString nomProche(const QColor &c);                    // nom d'une couleur d'après sa teinte : "Vert foncé"...
QString codeCouleur(const QString &nom);               // code connu d'une couleur (Produit::codeCouleur)
QString cheminImage(const QString &image);             // chemin complet ou fichier des ressources (":/icons/...")
QPixmap vignette(const QString &chemin, int l, int h); // image recadrée, coins du haut arrondis
// Photos des articles : fond retiré par l'IA (même masque que la recoloration), article plus petit et centré
// sur un fond uni, pareil pour toutes les cartes (Produits, catalogue, Atelier).
inline const QColor FOND_PHOTO("#F3EDE3");
QImage sansFond(const PhotoIa &ia, const QImage &img);   // img = ia.image ou sa version recolorée
QImage recadrerSurArticle(const QImage &img);         // partie visible de l'image (sans le fond transparent)
QImage articleDetoure(const QString &image);             // photo sans fond, recadrée sur l'article (en cache)
void dessinerArticle(QPainter &p, const QRectF &zone, const QImage &article, double part = 0.82);
QString sansAccents(const QString &texte);             // "Été" -> "ete" (recherche sans accents)
void choisirDansListe(QComboBox *liste, const QString &valeur);
// Liste déroulante : valeurs de base + valeurs de la base Oracle + "+ Nouvelle …" en dernier
void preparerListe(QComboBox *liste, QStringList valeurs, const QStringList &deLaBase,
                   const QString &quoi, QWidget *page);

// =============================================================================
// DESSIN ET IMPRESSION (catalogue, facture pro forma)
// =============================================================================

namespace dessin {

inline const QColor TEAL("#0F6F74");
inline const QColor TEAL_CLAIR("#13878A");
inline const QColor TEXTE("#16363A");
inline const QColor GRIS("#1DA19F");
inline const QColor BORD("#EAE2D5");
inline const QColor FOND("#FAF6EF");
inline const QColor ORANGE("#E2712B");

QFont police(int taillePx, bool gras = false);
QString couper(const QPainter &p, const QString &t, qreal largeur);   // texte coupé avec "…"
QString dt(double v);                                                  // 12.5 -> "12.500 DT"
QColor fondSaison(const QString &s);
QColor couleurSaison(const QString &code);
void dessinerPhoto(QPainter &p, const QRectF &zone, const QString &image);
void dessinerPhoto(QPainter &p, const QRectF &zone, const QImage &image);   // image déjà chargée (recolorée par l'IA)

} // namespace dessin

// ---------- Classe de base : un document imprimable ----------
// Chaque document dessine ses pages dans un repère fixe LARGEUR x HAUTEUR (feuille A4 à 150 ppp).
// Sorties : aperçu, PDF, PNG et imprimante.
class DocumentImprimable
{
public:
    static constexpr int LARGEUR = 1240;
    static constexpr int HAUTEUR = 1754;

    virtual ~DocumentImprimable() = default;
    virtual int nombrePages() const = 0;
    virtual void dessinerPage(QPainter &p, int page) const = 0;
    virtual QString titreDocument() const = 0;
    // Version Excel du document (vide = pas de choix « Excel » dans la page Imprimer)
    virtual QList<ExcelMaison::Feuille> feuillesExcel() const { return {}; }

    QImage imagePage(int page, double echelle = 1.0) const;
    bool exporterPdf(const QString &fichier, int copies, QString *erreur) const;
    QStringList exporterPng(const QString &fichier, int copies, QString *erreur) const;
    bool imprimer(QPrinter &imprimante, int copies, QString *erreur) const;

private:
    void dessinerToutesLesPages(QPainter &p, int copies, const std::function<bool()> &nouvellePage) const;
};

// ---------- Catalogue : 9 paquets par page A4 (3 x 3) ----------
class CatalogueImprimable : public DocumentImprimable
{
public:
    static constexpr int PAR_PAGE = 9;

    CatalogueImprimable(const QList<Produit> &produits, const QString &titre);

    int nombrePages() const override { return qMax(1, (int(m_produits.size()) + PAR_PAGE - 1) / PAR_PAGE); }
    QString titreDocument() const override { return m_titre; }
    void dessinerPage(QPainter &p, int page) const override;

private:
    void dessinerCarte(QPainter &p, const QRectF &r, const Produit &prod) const;

    QList<Produit> m_produits;
    QString m_titre;
    QMap<int, QString> m_fournisseurs;   // ID_FOURNISSEUR -> nom
};

// ---------- Facture pro forma : une page A4 ----------
// facture = calculée par Produit::factureProForma (paquets voulus dans chaque couleur) ;
// photo = photo de la couleur choisie (recolorée par l'IA), sinon la photo enregistrée.
class ProFormaImprimable : public DocumentImprimable
{
public:
    ProFormaImprimable(const Produit &produit, const Produit::FactureProForma &facture, const QImage &photo = QImage())
        : m_produit(produit), m_f(facture), m_photo(photo) {}

    const Produit::FactureProForma &facture() const { return m_f; }
    int nombrePages() const override { return 1; }
    QString titreDocument() const override { return "Facture pro forma " + m_f.numero + " — " + m_produit.nom(); }
    void dessinerPage(QPainter &p, int) const override;

private:
    Produit m_produit;
    Produit::FactureProForma m_f;
    QImage m_photo;
};

// =============================================================================
// ÉLÉMENTS COMMUNS DES PAGES (même style que « Nouvelle commande »)
// =============================================================================

QFrame *creerEntete(const QString &titre, const QString &sousTitre, const QString &pastille);
QFrame *creerCarte(const QString &titre, QWidget *aDroite = nullptr);
QVBoxLayout *corpsCarte(QFrame *carte);
QWidget *creerChamp(const QString &libelle, QWidget *w);
QFrame *creerBarreBas(const QString &libelle, QLabel *valeur, const QList<QPushButton *> &boutons);
QPushButton *creerBouton(const QString &texte, const char *style);   // "annulerBas", "enregistrerBas", "dangerBas"
QScrollArea *creerDefilement(QWidget *contenu);

// Page d'impression commune (catalogue, facture pro forma) : aperçu des feuilles A4 + carte « Réglages ».
// Renvoie la fonction qui recalcule l'aperçu (à appeler quand une option change).
using CreerDocument = std::function<std::shared_ptr<DocumentImprimable>(QString *resume)>;
std::function<void()> pageImpression(QWidget *page, const QString &titreTexte, const QString &sousTitre,
                                     const QString &pastille, const QList<QWidget *> &options,
                                     const CreerDocument &creer, const QString &nomFichier,
                                     const std::function<void()> &fermer);

// Taille d'une fenêtre : la taille voulue, réduite seulement si l'ÉCRAN est plus petit (jamais d'après la taille
// de la fenêtre parente : ouverte depuis une petite fenêtre, elle devenait minuscule). La taille voulue est
// gardée (propriété « tailleVoulue ») : main.cpp la réapplique et recentre la fenêtre à l'affichage.
void tailleFenetre(QWidget *fenetre, int largeur, int hauteur);

// Même rendu sur tous les PC pour les champs à flèches et les listes déroulantes (style Fusion)
void styleFusion(QWidget *racine);

// Feuille de style des pages du module (formulaire, détail, impression)
extern const char *const STYLE_FORMULAIRE;

// =============================================================================
// COULEURS DISPONIBLES (métier innovant : une seule photo, l'IA la recolore)
// Le calcul est dans Produit::preparerPhoto / Produit::recolorer (produit.cpp).
// =============================================================================

struct ApercuCouleurs;   // photo préparée pour l'IA + images déjà recolorées (défini dans produitinterface.cpp)

// Rangée de vignettes, une par couleur (comme sur les sites des boutiques)
// quandChoisi(i) : clic sur une vignette ; retirer : petit lien sous chaque couleur ajoutée (formulaire)
QWidget *creerRangeeCouleurs(ApercuCouleurs &apercu, const QList<Produit::Couleur> &couleurs, int choisi,
                             int l, int h, const std::function<void(int)> &quandChoisi,
                             const std::function<void(int)> &retirer = nullptr, QWidget *aLaFin = nullptr);
// Fenêtre « Ajouter une couleur » : palette, code hexadécimal, nom, aperçu recoloré. false = annulé
bool demanderCouleur(QWidget *parent, ApercuCouleurs &apercu, Produit::Couleur &resultat);

// =============================================================================
// TENDANCES : anneau en pourcentages (même style que « Répartition des commandes »)
// Anneau à gauche, légende à droite (pastille, nom, pourcentage).
// Au centre : la part la plus vendue, ou la part survolée (anneau ou légende).
// =============================================================================
class AnneauTendance : public QWidget
{
public:
    explicit AnneauTendance(QWidget *parent = nullptr);

    // liste = classement (Produit::Stat) ; couleursReelles = pastilles avec le code hexadécimal de la couleur
    // maxParts = parts affichées, le reste est regroupé dans « Autres »
    void setDonnees(const QList<Produit::Stat> &liste, bool couleursReelles, int maxParts);
    void setMessageVide(const QString &message) { m_vide = message; update(); }

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *) override;

private:
    struct Part { QString nom; int n = 0; QColor couleur; };
    QList<Part> m_parts;
    int m_total = 0;
    int m_survol = -1;
    QString m_vide = "Aucune vente pour le moment";

    QRectF zoneAnneau() const;
    QRectF ligneLegende(int i) const;
    int partSous(const QPointF &pos) const;
    int pourcentage(int i) const;
};

} // namespace ProduitInterface


// #############################################################################
//  DEVIS, VENTES, FACTURE : documents, e-mails, icônes (fenêtres : méthodes de MainWindow)
// #############################################################################

// =============================================================================
//  MODULE PRODUIT - DEVIS (partie GRAPHIQUE)
//
//    - DevisImprimable   : le devis en A4 (même présentation que le catalogue : bandeau turquoise,
//                          logo, cartes des articles avec la photo dans la couleur choisie), coordonnées
//                          du client, remise, total, CACHET de Dar el San3aa (date et heure) et QR code
//                          qui ouvre la page « Confirmer / Refuser ».
//    - FactureImprimable : la facture de la commande livrée (signature du client + cachet).
//    - e-mails du devis et de la facture (HTML), PDF enregistrés dans le dossier devis/ et factures/.
//
//  Les fenêtres (devis, liste des devis, « Fabriquer », facture) sont des méthodes de MainWindow
//  (déclarées dans mainwindow.h, zone MODULE PRODUIT) écrites dans devisinterface.cpp.
//  Le métier (table DEVIS, confirmation -> commande, fabrication) est dans devis.h / devis.cpp.
// =============================================================================




class Commande;
class QPainter;

#ifdef AVEC_COMMANDE
// Ce que le client paie, et comment c'est calculé (lignes par couleur, total avant / après remise)
struct CalculVente
{
    QList<LigneDevis> lignes;
    double brut = 0, remisePct = 0, montantRemise = 0, total = 0;
    QString remise;                 // « 5 % » ("" = pas de remise)
    QString devis;                  // devis d'origine ("" = commande sans devis)
};
#endif

namespace DevisUi {

// Icônes dessinées dans le thème (check, croix, e-mail, document, facture, camion, roue dentée, lien...)
QPixmap icone(const QString &nom, const QColor &couleur, int taille);
QIcon iconeQt(const QString &nom, const QString &couleur);
QStringList iconesMail();                               // « cid|chemin.png » pour les e-mails (pas d'émoji)
#ifdef AVEC_COMMANDE
QString tableCalculHtml(const QList<LigneDevis> &lignes, double brut, const QString &remise, double montantRemise,
                        double total);                  // e-mails
QString calculTexteRiche(const QList<LigneDevis> &lignes, double brut, const QString &remise, double montantRemise,
                         double total);                 // fenêtres de l'application
CalculVente calculCommande(const QString &idCommande);
QString corpsMailDocument(const QString &type, const Commande &c);   // « bc » / « bl »
#endif

#ifdef AVEC_COMMANDE
// Outils partagés avec le module Fournisseurs (achats : même présentation que les ventes)
void enTeteDocument(QPainter &p, const QString &titre, const QString &ligne2, const QString &ligne3);
void cadreDocument(QPainter &p, const QRectF &r, const QString &titre, const QStringList &lignes, bool premiereEnGras);
void piedDocument(QPainter &p, const QString &texte, int page, int pages);
QPushButton *etapeVente(const QString &texte, const QString &style, const QString &icone, const QString &aide);
QString styleOnglet(bool actif);                     // onglets « Commandes | Ventes », « Fournisseurs | Achats »
QString gabaritMail(const char *cidIcone, const QString &titre, const QString &corps);
QString boutonMail(const QString &lien, const QString &texte, const char *cid, bool plein, const QString &couleur);
QString montant(double v);                           // 1 140,000
bool emailValide(const QString &email);
#endif

// Cachet rond de Dar el San3aa (encre bleue, légèrement penché) : texte autour, mot, date et heure au centre
void dessinerCachet(QPainter &p, const QPointF &centre, qreal rayon, const QString &mot, const QDateTime &quand,
                    qreal angle = -12);
// Photo de l'article dans la couleur demandée (IA de recoloration de Produit, gardée en mémoire)
QImage photoCouleur(int idProduit, const QString &couleurCode);
QString dossierDocuments(const QString &sousDossier);   // devis/ ou factures/ à côté de l'exécutable
QFrame *fenetreDocument(QDialog &f, const QString &titre, int largeur, int hauteur, QWidget *parent);   // style Produits

#ifdef AVEC_COMMANDE
QString sujetMailDevis(const Devis &d);
QString corpsMailDevis(const Devis &d, const QString &lien);
QString numeroFacture(const QString &idCommande);       // CMD-006 -> FAC-006
QString corpsMailFacture(const Commande &c, const QString &numero);
#endif

} // namespace DevisUi

#ifdef AVEC_COMMANDE
// ---------- Devis : cartes des articles (2 rangées sur la 1re page, 3 ensuite), totaux et cachet ----------
class DevisImprimable : public ProduitInterface::DocumentImprimable
{
public:
    explicit DevisImprimable(const Devis &d, const QString &lien = QString());

    int nombrePages() const override { return int(m_pages.size()); }
    QString titreDocument() const override { return "Devis " + m_d.numero + " — " + m_d.client; }
    void dessinerPage(QPainter &p, int page) const override;
    bool exporterPdfSilencieux(const QString &fichier) const;   // pour l'e-mail

private:
    struct Page { int debut = 0, nombre = 0; bool coordonnees = false, totaux = false; };
    static constexpr qreal H_CARTE = 380;   // hauteur d'une carte d'article
    void dessinerCarte(QPainter &p, const QRectF &r, int index) const;
    qreal dessinerTotaux(QPainter &p, qreal y) const;

    Devis m_d;
    QString m_lien;
    QList<Page> m_pages;
    QList<QImage> m_photos;   // une par ligne
    qreal m_hLigneCalcul = 32;  // hauteur d'une ligne du « Détail du calcul »
    qreal m_hBloc = 300;        // hauteur du bloc du bas (calcul, cachet, QR code)
};

// ---------- Bon de commande / bon de livraison (dessins du module Commandes) dans l'aperçu commun ----------
class DocumentCommande : public ProduitInterface::DocumentImprimable
{
public:
    DocumentCommande(const QString &type, const QString &idCommande);   // type : « bc » ou « bl »
    bool estValide() const { return m_valide; }
    int nombrePages() const override { return 1; }
    QString titreDocument() const override;
    void dessinerPage(QPainter &p, int page) const override;

private:
    QString m_type;
    bool m_valide = false;
    std::shared_ptr<Commande> m_commande;
};

// ---------- Facture : une page A4 ----------
class FactureImprimable : public ProduitInterface::DocumentImprimable
{
public:
    explicit FactureImprimable(const QString &idCommande);
    bool estValide() const { return m_valide; }

    int nombrePages() const override { return 1; }
    QString titreDocument() const override { return "Facture " + m_numero + " — " + m_client; }
    void dessinerPage(QPainter &p, int page) const override;

private:
    bool m_valide = false;
    QString m_numero, m_idCommande, m_numLivraison, m_devis, m_client, m_email, m_tel, m_adresse;
    QString m_paiement, m_livreur, m_statut;
    QString m_mfClient, m_mode;   // matricule fiscal du client (professionnel), mode de règlement
    QDate m_date, m_dateCommande;
    QDateTime m_quand;            // date et heure du cachet (signature de réception)
    QList<LigneDevis> m_lignes;   // une ligne par produit et couleur
    double m_brut = 0, m_remisePct = 0, m_total = 0;
    QImage m_signature;
};

// ---------- Facture d'avoir : une page A4, même présentation que la facture (commande/avoirs.cpp) ----------
class AvoirImprimable : public ProduitInterface::DocumentImprimable
{
public:
    struct Ligne { QString produit; int paquets = 0; double prixHt = 0; };
    QString numero, numFacture, idCommande, client, adresse, telephone, mfClient, motif, remboursement;
    QDate date, dateFacture;
    QList<Ligne> lignes;               // paquets rendus (vide : avoir sur montant)
    double ht = 0, totalFactureHt = 0;
    bool remisEnStock = false;

    int nombrePages() const override { return 1; }
    QString titreDocument() const override { return "Facture d'avoir " + numero + " — " + client; }
    void dessinerPage(QPainter &p, int page) const override;
};


#endif
#endif // PRODUITINTERFACE_H


// =============================================================================
//  design/tableauimprimable.h
// =============================================================================
#ifndef TABLEAUIMPRIMABLE_H
#define TABLEAUIMPRIMABLE_H

// =============================================================================
//  Liste imprimable (clients, fournisseurs, équipements) : même page que le catalogue des produits
//  (bandeau pétrole, logo blanc, ligne orange, page blanche, pied de page), avec un tableau découpé
//  en pages A4. Elle s'imprime avec la même page « Imprimer » que Produits : aperçu à gauche,
//  Réglages à droite (contenu, exemplaires, format PDF / PNG / imprimante), Annuler / Imprimer en bas.
// =============================================================================
// (#include "produitinterface.h" : dans ce fichier)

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
// recalcule l'aperçu.
void ouvrirImpressionListe(QWidget *hote, const QString &titre, const QString &sousTitre, const QString &pastille,
                           const QList<QWidget *> &options, const ProduitInterface::CreerDocument &creer,
                           const QString &nomFichier);

#endif // TABLEAUIMPRIMABLE_H


// =============================================================================
//  design/documentsections.h
// =============================================================================
#ifndef DOCUMENTSECTIONS_H
#define DOCUMENTSECTIONS_H

// =============================================================================
//  Document imprimable en sections (ex : fiche diagnostic d'une machine) : même page que le catalogue
//  des produits (bandeau pétrole, logo, ligne orange, page blanche, pied), puis des sections les unes sous
//  les autres : titre, cases « étiquette / valeur », liste à puces, tableau. Découpé en pages A4 tout seul
//  (un tableau coupé reprend sa ligne de titres sur la page suivante).
// =============================================================================
// (#include "tableauimprimable.h" : dans ce fichier)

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


// =============================================================================
//  design/fenetres.h
// =============================================================================
#ifndef FENETRES_H
#define FENETRES_H

// =============================================================================
//  MODULE DESIGN - fenêtres de message communes à TOUS les modules
//  Une seule petite fenêtre au style de l'application (bandeau en dégradé,
//  page claire, coins arrondis, jamais de fond noir) à la place des boîtes
//  grises de Windows (QMessageBox).
//
//  Fenetre::information / warning / critical / question ont la même forme que
//  QMessageBox::information / ... : on remplace seulement « QMessageBox:: » par
//  « Fenetre:: » dans le code des modules, la logique ne change pas.
//
//  Fenetre::onglet / Fenetre::styleOnglets : même style d'onglets partout
//  (celui de l'Atelier : « Demandes de production | Mesures des produits »).
// =============================================================================

#include <QMessageBox>
#include <QString>
#include <QStringList>

class QWidget;

namespace Fenetre {

enum Type { Info, Succes, Alerte, Erreur, Question };

// Fenêtre à plusieurs boutons : renvoie l'index du bouton cliqué, -1 si fermée (croix / Échap).
// principal = bouton en dégradé (-1 : le dernier) ; les autres sont blancs.
int choisir(QWidget *parent, const QString &titre, const QString &texte, const QStringList &boutons,
            Type type = Question, int principal = -1, const QString &detail = QString());

// Message simple (un bouton OK)
void message(QWidget *parent, const QString &titre, const QString &texte, Type type = Info);

// Confirmation : true si l'utilisateur clique sur « oui »
bool confirmer(QWidget *parent, const QString &titre, const QString &texte, const QString &oui = "Confirmer",
               bool danger = false, const QString &non = "Annuler");

// Remplaçants directs de QMessageBox::information / warning / critical / question
QMessageBox::StandardButton information(QWidget *parent, const QString &titre, const QString &texte,
                                        QMessageBox::StandardButtons boutons = QMessageBox::Ok,
                                        QMessageBox::StandardButton parDefaut = QMessageBox::NoButton);
QMessageBox::StandardButton warning(QWidget *parent, const QString &titre, const QString &texte,
                                    QMessageBox::StandardButtons boutons = QMessageBox::Ok,
                                    QMessageBox::StandardButton parDefaut = QMessageBox::NoButton);
QMessageBox::StandardButton critical(QWidget *parent, const QString &titre, const QString &texte,
                                     QMessageBox::StandardButtons boutons = QMessageBox::Ok,
                                     QMessageBox::StandardButton parDefaut = QMessageBox::NoButton);
QMessageBox::StandardButton question(QWidget *parent, const QString &titre, const QString &texte,
                                     QMessageBox::StandardButtons boutons = QMessageBox::Yes | QMessageBox::No,
                                     QMessageBox::StandardButton parDefaut = QMessageBox::NoButton);

// ---- Onglets : même style dans tous les modules ----
QString onglet(bool actif);       // bouton-onglet (QPushButton) : dégradé si actif, sinon blanc
QString styleOnglets();           // règles QTabWidget / QTabBar à ajouter à une feuille de style

// ---- Boutons des fenêtres : même style, même hauteur partout ----
//  propriété « role » : principal (pétrole), secondaire (contour), danger (brique)
const int HAUTEUR_BOUTON = 38;
QString styleBoutons();                    // règles QPushButton[role="..."]
QString styleBouton(const QString &role);  // style d'un seul bouton (sans sélecteur de propriété)

} // namespace Fenetre

#endif // FENETRES_H


// =============================================================================
//  design/gabarit.h
// =============================================================================
#ifndef GABARIT_H
#define GABARIT_H

// =============================================================================
//  GABARIT COMMUN DES MODULES (même place, même taille, même style partout, comme la page Produits)
//   - en haut à droite : les boutons d'action du module (secondaires blancs + le bouton principal pétrole)
//   - la recherche se fait dans la barre du haut de l'application (plus de 2e barre dans la page)
//   - les filtres sont des pastilles (comme « Genre : tous », « Stock : tout » de Produits)
// =============================================================================

#include <QList>

class QBoxLayout;
class QComboBox;
class QDateEdit;
class QPushButton;
class QToolButton;
class QHBoxLayout;
class QWidget;
class QString;

namespace Gabarit {

constexpr int HAUTEUR_BOUTON = 38;    // boutons du haut (Essayage, Devis, Imprimer, + Ajouter un article)
constexpr int HAUTEUR_FILTRE = 36;    // pastilles de filtre
constexpr int Y_BOUTONS = 18;         // ligne du titre

void stylePilule(QComboBox *c);                       // pastille + largeur selon le texte
void stylePiluleDate(QDateEdit *d);                     // même pastille pour un choix de date
void stylePiluleBouton(QPushButton *b);               // bouton dans la rangée des filtres (ex. « Croissant »)
void styleBoutonHaut(QPushButton *b, bool principal);

// Crée la barre des boutons du haut (enfant de parent) et y range les boutons (leurs signaux sont gardés)
QWidget *barreActions(QWidget *parent, const QList<QPushButton *> &secondaires, QPushButton *principal);
void placerBarre(QWidget *barre, int droite, int y = Y_BOUTONS);    // pages placées à la main
void rangerFiltres(const QList<QWidget *> &filtres, int x, int y); // pages placées à la main
void finirRangee(QWidget *dernier);                                 // pages en layouts : pousse le reste à gauche

// Boutons d'action des lignes de tableau : même taille, même survol, même place dans tous les modules.
// Ordre partout : Voir, Modifier, (actions du module), Supprimer en dernier ; collés à gauche de la colonne.
constexpr int TAILLE_ACTION = 28;     // bouton carré
constexpr int ICONE_ACTION = 17;      // icône
constexpr int LARGEUR_ACTIONS = 4 * TAILLE_ACTION + 3 * 4 + 12;   // colonne « Actions » (4 boutons)
QWidget *celluleActions(QHBoxLayout **layout);                       // conteneur de la cellule
QToolButton *boutonAction(const QString &icone, const QString &aide); // un bouton (icône :/icons/...)

}

#endif // GABARIT_H


// =============================================================================
//  design/identifiant.h
// =============================================================================
#ifndef IDENTIFIANT_H
#define IDENTIFIANT_H

// Identifiant affiché, même format dans tous les modules que les achats : « DA-011 »
// (les lettres du module, un tiret, le numéro sur 3 chiffres). Seulement l'affichage : la base ne change pas.
// Un code qui a déjà ses lettres les garde (« FOU004 » -> « FOU-004 », « CLI001 » -> « CLI-001 »).
//   CMD commandes · CLI clients · FOU fournisseurs · EQP équipements · EMP employés · ART stock · DA achats

#include <QString>

namespace Identifiant {

inline QString formater(const QString &prefixe, const QString &id)
{
    const QString brut = id.trimmed();
    if (brut.isEmpty()) return QStringLiteral("—");
    if (brut.startsWith(prefixe + '-', Qt::CaseInsensitive)) return brut.toUpper();
    bool ok = false;
    const int n = brut.toInt(&ok);
    if (ok) return QString("%1-%2").arg(prefixe).arg(n, 3, 10, QChar('0'));
    // un code (ex. « FOU004 ») : ses lettres, un tiret, ses chiffres
    QString lettres, chiffres;
    for (const QChar c : brut) {
        if (c.isDigit()) chiffres += c;
        else if (c.isLetter() && chiffres.isEmpty()) lettres += c.toUpper();
    }
    if (!chiffres.isEmpty())
        return QString("%1-%2").arg(lettres.isEmpty() ? prefixe : lettres).arg(chiffres.toInt(), 3, 10, QChar('0'));
    return brut.toUpper();
}

inline QString formater(const QString &prefixe, int id) { return formater(prefixe, QString::number(id)); }

} // namespace Identifiant

#endif // IDENTIFIANT_H


// =============================================================================
//  design/pdfmaison.h
// =============================================================================
#ifndef PDFMAISON_H
#define PDFMAISON_H

// =============================================================================
//  PDF « maison » : même en-tête que le catalogue des produits dans tous les PDF faits en HTML
//  (bandeau pétrole avec le logo blanc, titre, ligne orange, page blanche, pied de page).
// =============================================================================

#include <QString>

namespace PdfMaison {

// bandeau du haut : logo, titre, sous-titre (« Dar el san3aa · ... »), infos (« Édité le ... · 12 fournisseur(s) »)
QString entete(const QString &titre, const QString &infos, const QString &sousTitre = QString());
// début d'un tableau : ligne d'en-tête pétrole, texte blanc
QString debutTableau(const QStringList &colonnes);
// couleur d'une ligne (une sur deux, très légère sur fond blanc)
QString fondLigne(int ligne);
// pied de page
QString pied();

}

#endif // PDFMAISON_H


// =============================================================================
//  design/survolanneau.h
// =============================================================================
#ifndef SURVOLANNEAU_H
#define SURVOLANNEAU_H

// Survol des graphiques en anneau : quelle part est sous la souris, et l'infobulle commune
// « Nom — 12 commandes · 40 % » (mêmes couleurs que les autres infobulles de l'appli).

#include <QList>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QtMath>

namespace SurvolAnneau {

// arc : rectangle du cercle au milieu du trait ; epaisseur : épaisseur du trait.
// Les parts commencent à midi et tournent dans le sens des aiguilles d'une montre. -1 = rien.
inline int partSous(const QPointF &pos, const QRectF &arc, qreal epaisseur, const QList<double> &valeurs)
{
    const QPointF c = arc.center();
    const qreal dx = pos.x() - c.x(), dy = pos.y() - c.y();
    const qreal dist = qSqrt(dx * dx + dy * dy);
    const qreal r = arc.width() / 2.0;
    if (dist < r - epaisseur / 2.0 - 3 || dist > r + epaisseur / 2.0 + 3)
        return -1;
    double total = 0;
    for (double v : valeurs) total += qMax(0.0, v);
    if (total <= 0)
        return -1;
    qreal angle = qRadiansToDegrees(qAtan2(dx, -dy));   // 0 = midi, sens des aiguilles
    if (angle < 0) angle += 360;
    double cumul = 0;
    for (int i = 0; i < valeurs.size(); ++i) {
        cumul += 360.0 * qMax(0.0, valeurs[i]) / total;
        if (angle <= cumul && valeurs[i] > 0)
            return i;
    }
    return -1;
}

inline QString texte(const QString &libelle, double valeur, double total, const QString &unite)
{
    const int pct = total > 0 ? qRound(100.0 * valeur / total) : 0;
    return QString("<b>%1</b><br>%2 %3 · %4 %").arg(libelle.toHtmlEscaped(),
                                                   QString::number(valeur, 'g', 8), unite).arg(pct);
}

} // namespace SurvolAnneau

#endif // SURVOLANNEAU_H


// =============================================================================
//  langue/langue.h
// =============================================================================
#ifndef LANGUE_H
#define LANGUE_H

// =============================================================================
//  Module Langue : français / arabe / anglais pour TOUTE l'application
//
//  - Le code de tous les modules reste écrit en français (aucun texte à changer).
//  - En arabe, chaque texte affiché est traduit au moment où il s'affiche, grâce au
//    dictionnaire langue/fr_ar.tsv (une ligne = « texte français <TAB> traduction arabe »).
//    Pour corriger ou ajouter une traduction : modifier ce fichier, puis recompiler.
//  - Ce qui est traduit : libellés, boutons, cases, onglets, titres des fenêtres, messages,
//    infobulles, listes déroulantes, tableaux, menus, graphiques, textes dessinés (cartes,
//    badges, PDF, impressions, catalogue, devis, factures...).
//  - Les données (valeurs lues dans les tableaux, listes déroulantes) gardent leur texte
//    français dans le code : seule l'AFFICHAGE change. Aucune requête SQL n'est touchée.
//  - Le choix est gardé (QSettings) : l'application redémarre dans la dernière langue choisie.
// =============================================================================

#include <QString>
#include <type_traits>
#include <utility>

class QApplication;
class QPainter;
class QWidget;

namespace Langue {

enum Code { Francais, Arabe, Anglais };   // anglais : dictionnaire langue/fr_en.tsv

void initialiser(QApplication &app);   // main.cpp : charge le dictionnaire et la langue enregistrée
Code courante();
bool arabe();
bool anglais();
void changer(Code langue);             // change la langue de toute l'application (fenêtres ouvertes comprises)

QString tr(const QString &texte);      // traduit un texte (simple ou HTML) dans la langue courante
QString html(const QString &texte);    // traduit seulement le texte d'un document HTML (pas les balises)
QString trSansMarques(const QString &texte);   // tr() sans les marques de sens d'écriture (Excel, noms de fichiers)

// Texte français d'origine d'un libellé / bouton (pour le code qui relit le texte affiché)
QString texteOriginal(const QWidget *w);
// Ne jamais traduire ce widget (ni ses enfants) : ex. boutons FR / عربي
void ignorer(QWidget *w);

// ---- Textes dessinés avec QPainter (cartes, graphiques, PDF, impressions) ----
// Langue::drawText(p, ...) = p.drawText(...) avec le texte traduit (mêmes paramètres que QPainter::drawText)
namespace detail {
template <typename T>
decltype(auto) argument(T &&valeur)
{
    using D = std::decay_t<T>;
    if constexpr (std::is_convertible_v<T, QString> && !std::is_same_v<D, std::nullptr_t>
                  && !std::is_arithmetic_v<D> && !std::is_enum_v<D>)
        return QString(Langue::tr(QString(std::forward<T>(valeur))));
    else
        return std::forward<T>(valeur);
}
}   // namespace detail

template <typename Peintre, typename... A>
void drawText(Peintre &p, A &&...arguments)
{
    p.drawText(detail::argument(std::forward<A>(arguments))...);
}

}   // namespace Langue

#endif   // LANGUE_H


// =============================================================================
//  parametres/parametres.h
// =============================================================================
#ifndef PARAMETRES_H
#define PARAMETRES_H

// =============================================================================
//  MODULE PARAMÈTRES - partie MÉTIER
//
//  - Parametres : réglages de CHAQUE utilisateur (langue, sons, mode clair / sombre),
//                 gardés dans QSettings sous son login. À la connexion, l'utilisateur
//                 retrouve l'application exactement comme il l'a laissée.
//                 Profil de l'utilisateur connecté (table EMPLOYE).
//  - Sons       : effets sonores de toute l'application (intro, nouvelle notification,
//                 commande, fête), coupés quand l'utilisateur retire les sons.
//  - ModeSombre : thème sombre de toute l'application. Les modules gardent leurs
//                 feuilles de style claires : elles sont converties à l'affichage
//                 (fonds clairs -> foncés, textes foncés -> clairs, mêmes teintes).
//
//  La partie graphique (fenêtre « Mon profil ») est dans parametresinterface.h / .cpp.
// =============================================================================

#include <QColor>
#include <QList>
#include <QObject>
#include <QDate>
#include <QPixmap>
#include <QPoint>
#include <QString>

class QApplication;
class QWidget;

// L'utilisateur connecté (une ligne de la table EMPLOYE)
struct ProfilUtilisateur
{
    bool trouve = false;   // false : login sans fiche employé (ex : admin)
    int id = 0;
    QString login, nom, prenom, poste, categorie, cin, telephone, email, adresse;
    QDate dateEmbauche;
    QString nomComplet() const;   // « Prénom Nom », sinon le login
};

class Parametres
{
public:
    // main.cpp : derniers réglages utilisés (avant toute connexion : intro, page de connexion)
    static void initialiser(QApplication &app);

    // Connexion : charge les réglages de cet utilisateur et les applique (langue, sons, thème)
    static void ouvrirSession(const QString &login);
    static QString utilisateur();                 // login de la session ouverte ("" avant la connexion)

    // Chaque changement est appliqué tout de suite et enregistré pour cet utilisateur
    static bool arabe();
    static void setArabe(bool arabe);
    static int langue();                 // Langue::Code : Francais, Arabe ou Anglais
    static void setLangue(int code);
    static bool sons();
    static void setSons(bool actifs);
    static int volume();                 // 0..100 (0 : sons coupés)
    static void setVolume(int pourcent);
    static bool sombre();
    static void setSombre(bool sombre);

    // Zoom de toute l'application (67 % à 175 %), en direct comme dans un navigateur :
    // Ctrl + / Ctrl - / Ctrl 0, Ctrl + molette, ou la ligne « Zoom » des paramètres
    static void appliquerZoomAuDemarrage();  // main.cpp, juste après QApplication (dernier zoom choisi)
    static int zoom();
    static void setZoom(int pourcent);
    static void zoomPlus();
    static bool zoomPlusPossible();          // l'écran laisse-t-il encore grandir ?
    static void zoomMoins();
    static void zoomNormal();
    static QList<int> niveauxZoom();
    static void installerRaccourcisZoom(QWidget *fenetre);

    static ProfilUtilisateur profil(const QString &login);   // lecture dans EMPLOYE

private:
    static void enregistrer(const QString &cle, const QVariant &valeur);
};

// Prévient la ligne « Zoom » des paramètres quand le zoom choisi change
class Zoom : public QObject
{
    Q_OBJECT
public:
    static Zoom *instance();
signals:
    void change(int pourcent);
protected:
    bool eventFilter(QObject *objet, QEvent *evenement) override;
private:
    using QObject::QObject;
    int m_cumul = 0;
};

class Sons
{
public:
    enum Son { IntroFil, IntroLogo, IntroTic, IntroCartes, IntroVagues, Notification, Commande, Fete };
    static void precharger();       // main.cpp : les fichiers sont lus une fois, sans attente au premier son
    static void jouer(Son son);     // rien si l'utilisateur a retiré les sons
};

class ModeSombre
{
public:
    static void initialiser(QApplication &app);   // filtre d'événements de toute l'application
    static bool actif();
    static void appliquer(bool sombre);           // toutes les fenêtres ouvertes changent tout de suite
    // même chose avec un cercle qui grandit depuis centreGlobal (le bouton cliqué) et dévoile le thème
    static void appliquerAnime(bool sombre, QPoint centreGlobal);

    // conversions (identiques en mode clair)
    static QString style(const QString &feuilleDeStyle);
    static QString html(const QString &texteHtml);
    static QColor fond(const QColor &c);          // fond clair -> fond foncé (les couleurs vives restent)
    static QColor texte(const QColor &c);         // texte foncé -> texte clair
    static QColor bordure(const QColor &c);
    static QPixmap photoFond();                   // icons/fond.png, ou icons/fond_sombre.png
    static void barreTitre(QWidget *fenetre);     // Windows : barre de titre claire ou sombre
};

#endif // PARAMETRES_H


// =============================================================================
//  parametres/parametresinterface.h
// =============================================================================
#ifndef PARAMETRESINTERFACE_H
#define PARAMETRESINTERFACE_H

// =============================================================================
//  MODULE PARAMÈTRES - partie GRAPHIQUE : fenêtre « Mon compte »
//  (clic sur le profil, en haut à droite)
//    - photo de l'utilisateur (dossier photos_employes, remplaçable), nom, poste, login
//    - ses informations (fiche EMPLOYE)
//    - ses paramètres : langue (français / arabe), sons, mode clair / sombre
//  Chaque paramètre s'applique tout de suite et reste enregistré pour cet utilisateur.
//  La partie métier (réglages, sons, mode sombre) est dans parametres.h / .cpp.
// =============================================================================
// (#include "parametres.h" : dans ce fichier)

#include <QDialog>
#include <functional>

class QLabel;
class QPushButton;
class QFrame;

class FenetreProfil : public QDialog
{
    Q_OBJECT

public:
    FenetreProfil(const QString &login, QWidget *parent = nullptr);

    // Petite photo ronde de l'utilisateur pour la barre du haut (silhouette s'il n'a pas de fiche)
    static QPixmap photoBarre(const ProfilUtilisateur &p, int diametre);

signals:
    void langueChangee();        // la fenêtre principale replace ses éléments (textes plus longs / plus courts)
    void photoChangee();         // la barre du haut et la liste des employés reprennent la photo
    void themeChange();

protected:
    bool eventFilter(QObject *o, QEvent *e) override;   // on déplace la fenêtre en la tirant
    void resizeEvent(QResizeEvent *e) override;          // la croix reste en haut à droite
    void changeEvent(QEvent *e) override;   // arabe <-> français : la croix change de côté

private:
    // fenêtre « Mon compte » : colonne pétrole à gauche (photo, nom, onglets), page de l'onglet à droite
    QWidget *creerColonne();
    QWidget *enteteOnglet(const QString &titre, const QString &sousTitre);
    QWidget *creerPageCompte();
    QWidget *creerPagePreferences();
    QWidget *creerPageAffichage();
    QFrame *ligneChoix(const QString &icone, const QString &titre, const QString &aide, QWidget *choix);
    void confirmer(const QString &texte);
    void majPhoto();

    ProfilUtilisateur m_profil;
    QLabel *m_photo = nullptr;
    QLabel *m_message = nullptr;
    class QStackedWidget *m_pages = nullptr;
    class QToolButton *m_croix = nullptr;
    QPoint m_ecart;
    bool m_tire = false;
};

#endif // PARAMETRESINTERFACE_H


// =============================================================================
//  arduino/entreestock.h
// =============================================================================
#ifndef ENTREESTOCK_H
#define ENTREESTOCK_H

// =============================================================================
//  Module Entrée en stock (Arduino) : partie MÉTIER
//
//  Montage Arduino : capteur de couleur TCS34725 (étiquette) + balance HX711
//  + lecteur MP3 DFPlayer (voix) + buzzer.
//
//  L'ouvrière passe l'étiquette devant le capteur puis pose la pièce sur la balance.
//  L'Arduino envoie une ligne :           ART:VERT;P:248
//  L'application cherche le produit lié à l'étiquette VERT (colonne PRODUIT.ETIQUETTE),
//  vérifie le poids d'une pièce (PRODUIT.POIDS_PIECE, 250 g par défaut, ± 25 %),
//  compte la pièce (PRODUIT.PIECES_RECUES) et, quand le paquet est complet,
//  ajoute 1 paquet au stock (PRODUIT.QUANTITE + 1). Réponse envoyée à l'Arduino :
//      OK;Nom;3/12        pièce acceptée   -> bip court + « Produit ajouté avec succès »
//      PACK;Nom;7         paquet complet   -> 2 bips + « Pack complet ajouté au stock »
//      ERR;ART / ERR;POIDS                 -> gros bip grave + « Erreur »
//
//  Étiquettes : ROUGE, BLEU, VERT, JAUNE (une étiquette = un produit ; NOIR remplacé par JAUNE).
//  Les 3 colonnes sont ajoutées toutes seules dans PRODUIT si elles manquent
//  (voir aussi sql/arduino_entree_stock.sql).
// =============================================================================

#include <QObject>
#include <QStringList>
#include <QByteArray>
#include <QDateTime>

class QSerialPort;

class EntreeStock : public QObject
{
    Q_OBJECT

public:
    static const QStringList COULEURS;              // ROUGE, BLEU, VERT, JAUNE
    static constexpr double POIDS_DEFAUT = 250.0;   // poids d'une pièce (g) tant qu'il n'est pas connu
    static constexpr double TOLERANCE = 0.25;       // poids accepté à ± 25 %
    static double poidsParDefaut(const QString &couleur);   // ROUGE 500 g, BLEU 250 g, autres 250 g

    // Une étiquette de couleur et le produit qui lui est lié
    struct Etiquette {
        QString couleur;                 // "VERT"
        int idProduit = 0;               // 0 = aucun produit lié
        QString nomProduit;
        double poidsPiece = POIDS_DEFAUT;
        int piecesRecues = 0;            // pièces déjà posées pour le paquet en cours
        int piecesParPaquet = 0;         // pièces dans un paquet (composition du produit)
        int stockPaquets = 0;
    };

    // Résultat d'un dépôt sur la balance
    struct Depot {
        QDateTime date;
        QString couleur;                 // couleur lue par le capteur (INCONNUE, AUCUNE...)
        double poids = 0;                // poids posé (g)
        bool ok = false;                 // pièce acceptée
        bool paquetComplet = false;      // un paquet a été ajouté au stock
        int idProduit = 0;
        QString nomProduit;
        int pieces = 0, piecesParPaquet = 0, stockPaquets = 0;
        QString message;                 // texte lisible (journal, notification)
    };

    explicit EntreeStock(QObject *parent = nullptr);
    ~EntreeStock();

    // ---------- Liaison série ----------
    static QStringList portsDisponibles();          // "COM3 (Arduino Uno)"...
    bool connecter(const QString &port = QString()); // port vide = détection automatique de l'Arduino
    void deconnecter();
    bool estConnecte() const;
    QString port() const;
    QString derniereErreur() const { return m_erreur; }

    // ---------- Base Oracle ----------
    static bool preparerBase(QString *erreur = nullptr);   // ajoute ETIQUETTE, POIDS_PIECE, PIECES_RECUES
    static QList<Etiquette> etiquettes();                  // les 4 couleurs et leur produit
    static bool lier(const QString &couleur, int idProduit, double poidsPiece, QString *erreur = nullptr);
    static QString etiquetteDuProduit(int idProduit);      // "VERT" ou ""

    // Traite un dépôt (appelé pour chaque ligne ART: reçue, ou pour un essai sans Arduino)
    Depot traiterDepot(const QString &couleur, double poids);

    const QList<Depot> &journal() const { return m_journal; }   // derniers dépôts, plus récents d'abord

signals:
    void depotTraite(const EntreeStock::Depot &depot);
    void etatChange(bool connecte, const QString &texte);
    void ligneRecue(const QString &ligne);             // tout ce que l'Arduino écrit (débogage)

private slots:
    void lire();

private:
    void envoyer(const QString &ligne);

    QSerialPort *m_port = nullptr;
    QByteArray m_tampon;
    QString m_erreur;
    QList<Depot> m_journal;
};

#endif // ENTREESTOCK_H


// =============================================================================
//  arduino/fenetrearduino.h
// =============================================================================
#ifndef FENETREARDUINO_H
#define FENETREARDUINO_H

// =============================================================================
//  Fenêtres Arduino (balance, badges RFID) : même cadre que « Mon compte »
//  colonne pétrole à gauche (icône, titre, état de la connexion, port),
//  contenu à droite sur papier crème, croix en haut à droite, fenêtre qu'on tire.
// =============================================================================

#include <QComboBox>
#include <QDialog>
#include <QFont>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QApplication>
#include <cmath>
#include <QtMath>
#include <QElapsedTimer>
#include <QTimer>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

namespace FenetreArduino {

inline const char *STYLE =
    "QDialog{background:transparent;}"
    "QFrame#pageArduino{background:#FAF6EF;border:none;border-radius:20px;font-family:'DS Manrope';}"
    "QFrame#colonneArduino{border:none;border-top-left-radius:20px;border-bottom-left-radius:20px;"
    "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #1A9C9C,stop:1 #12817F);}"
    "QFrame#colonneArduino QLabel{color:white;background:transparent;}"
    "QLabel#titreArduino{font-family:'DS Playfair';font-size:24px;font-weight:bold;}"
    "QLabel#sousTitreArduino{color:#CDEDE6;font-size:12px;}"
    "QLabel#aideArduino{color:#DDF3EE;font-size:12px;}"
    "QLabel#cleColonne{color:#CDEDE6;font-size:11px;font-weight:bold;letter-spacing:1px;}"
    "QFrame#etatArduino{background:rgba(255,255,255,0.12);border:1px solid rgba(255,255,255,0.25);border-radius:12px;}"
    "QFrame#etatArduino QLabel{font-size:12px;}"
    "QFrame#colonneArduino QComboBox{background:#FFFDF8;color:#13878A;border:1px solid #FFFDF8;border-radius:18px;}"
    "QPushButton#connecter{background:white;color:#13878A;border:none;border-radius:18px;min-height:36px;"
    "font-size:13px;font-weight:bold;}"
    "QPushButton#connecter:hover{background:#FBE4D5;color:#B4561C;}"
    "QPushButton#connecter:disabled{background:rgba(255,255,255,0.4);color:#13878A;}"
    "QToolButton#fermerArduino{color:#4B6461;background:transparent;border:none;border-radius:17px;font-size:16px;}"
    "QToolButton#fermerArduino:hover{background:#F3EDE3;color:#13878A;}"
    // à droite : comme « Mon compte »
    "QLabel{color:#16363A;font-size:13px;background:transparent;}"
    "QLabel#titreOngletArduino{font-family:'DS Playfair';font-size:26px;font-weight:bold;color:#16363A;}"
    "QLabel#sousTitreOngletArduino{color:#8C918A;font-size:12px;}"
    "QLabel#sectionArduino{color:#16363A;font-size:14px;font-weight:bold;}"
    "QLabel#enteteGrille{color:#8C918A;font-size:11px;font-weight:bold;}"
    "QFrame#carte{background:white;border:1px solid #EAE2D5;border-radius:16px;}"
    // listes et champs en pilule, comme les filtres « Genre / Stock / Matière » de la page Produits
    "QComboBox,QDoubleSpinBox,QLineEdit{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:18px;"
    "min-height:34px;max-height:34px;color:#13878A;font-family:'DS Manrope';font-size:12px;font-weight:bold;}"
    "QComboBox{padding:0 38px 0 16px;}"
    "QLineEdit{padding:0 16px;color:#16363A;font-weight:normal;}"
    "QDoubleSpinBox{padding:0 34px 0 16px;}"
    "QComboBox:hover,QDoubleSpinBox:hover,QLineEdit:hover{border-color:#13878A;}"
    "QComboBox:focus,QDoubleSpinBox:focus,QLineEdit:focus{border-color:#13878A;}"
    "QComboBox:disabled{color:#8C918A;background:#F3EDE3;}"
    "QComboBox::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:24px;height:24px;"
    "margin-right:6px;border:none;border-radius:12px;background:#F3EDE3;}"
    "QComboBox::down-arrow{image:url(:/icons/chevron_bas.png);width:10px;height:10px;}"
    "QComboBox QAbstractItemView{background:white;color:#16363A;border:1px solid #EAE2D5;border-radius:12px;"
    "padding:6px;outline:0;selection-background-color:#F3EDE3;selection-color:#13878A;font-size:12px;}"
    "QComboBox QAbstractItemView::item{min-height:30px;padding:0 10px;border-radius:8px;}"
    "QDoubleSpinBox::up-button,QDoubleSpinBox::down-button{subcontrol-origin:border;width:22px;height:13px;"
    "border:none;background:#F3EDE3;margin-right:7px;}"
    "QDoubleSpinBox::up-button{subcontrol-position:top right;margin-top:4px;border-top-left-radius:6px;border-top-right-radius:6px;}"
    "QDoubleSpinBox::down-button{subcontrol-position:bottom right;margin-bottom:4px;border-bottom-left-radius:6px;border-bottom-right-radius:6px;}"
    "QDoubleSpinBox::up-button:hover,QDoubleSpinBox::down-button:hover{background:#C4ECE2;}"
    "QDoubleSpinBox::up-arrow{image:url(:/icons/chevron_haut.png);width:8px;height:8px;}"
    "QDoubleSpinBox::down-arrow{image:url(:/icons/chevron_bas.png);width:8px;height:8px;}"
    "QPushButton{background:#FFFDF8;color:#13878A;border:1px solid #EAE2D5;border-radius:18px;"
    "padding:0 16px;min-height:34px;font-weight:bold;font-size:12px;}"
    "QPushButton:hover{background:#F3EDE3;border-color:#13878A;}"
    "QPushButton:disabled{color:#B9B2A6;border-color:#EAE2D5;}"
    "QPushButton#principal{background:#13878A;color:white;border:none;}"
    "QPushButton#principal:hover{background:#0F6F74;}"
    "QPushButton#principal:disabled{background:#A9CFCD;}"
    "QListWidget{background:white;border:1px solid #EAE2D5;border-radius:16px;padding:8px;color:#16363A;}"
    "QListWidget::item{padding:7px 6px;border-bottom:1px solid #F3EDE3;}"
    "QLabel#cadranChrono{font-family:'DS Playfair';font-size:72px;font-weight:bold;color:#13878A;}"
    "QLabel#etatChrono{color:#E2712B;font-size:12px;font-weight:bold;letter-spacing:2px;}"
    "QLabel#noteChrono{color:#8C918A;font-size:12px;}";

// Icône au trait blanc : « balance » (plateau + étiquette), « chrono » ou « badge » (carte + ondes).
// t (0..1, en boucle) anime l'icône : l'étiquette tombe sur la balance, l'aiguille tourne, les ondes partent.
inline QPixmap icone(const QString &nom, int taille = 92, qreal t = 0.0)
{
    auto rampe = [](qreal x, qreal a, qreal b) { return qBound(0.0, (x - a) / (b - a), 1.0); };
    QPixmap px(QSize(taille, taille) * 2);
    px.setDevicePixelRatio(2);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    // le boîtier de l'Arduino (concept du projet) : coque arrondie, vis aux coins, voyant qui clignote
    const qreal souffle = 0.5 - 0.5 * qCos(t * 2 * M_PI);
    const QRectF coque(3, 3, taille - 6, taille - 6);
    p.setBrush(QColor(0, 0, 0, 30));                               // ombre sous la coque
    p.drawRoundedRect(coque.translated(0, 3), 20, 20);
    p.setBrush(QColor(255, 255, 255, 40));
    p.setPen(QPen(QColor(255, 255, 255, 150), 1.6));
    p.drawRoundedRect(coque, 20, 20);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, int(14 + 14 * souffle)));     // face avant
    p.drawRoundedRect(coque.adjusted(9, 9, -9, -9), 13, 13);
    p.setBrush(QColor(255, 255, 255, 120));                        // 4 vis
    for (const QPointF &v : {coque.topLeft() + QPointF(8.5, 8.5), coque.topRight() + QPointF(-8.5, 8.5),
                             coque.bottomLeft() + QPointF(8.5, -8.5), coque.bottomRight() + QPointF(-8.5, -8.5)})
        p.drawEllipse(v, 2.1, 2.1);
    const bool allume = std::fmod(t * 4, 1.0) < 0.55;              // voyant : clignote 4 fois par boucle
    p.setBrush(allume ? QColor("#9BE7B5") : QColor(255, 255, 255, 60));
    p.drawEllipse(QPointF(taille / 2.0, coque.top() + 5.5), 2.4, 2.4);
    p.translate(taille / 2.0, taille / 2.0 + 2);
    p.scale(taille / 92.0 * 0.74, taille / 92.0 * 0.74);   // le dessin tient dans la face avant
    QPen trait(Qt::white, 3.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(trait);
    p.setBrush(Qt::NoBrush);
    if (nom == "balance") {
        // l'étiquette tombe (0 → 0.35), le plateau plonge un peu puis remonte, l'aiguille du cadran suit
        const qreal chute = rampe(t, 0.0, 0.32);
        const qreal choc = (t > 0.32 && t < 0.6) ? qSin((t - 0.32) / 0.28 * M_PI) : 0.0;
        const qreal pose = t < 0.32 ? 0.0 : (t < 0.85 ? 1.0 : 1.0 - rampe(t, 0.85, 1.0));
        const qreal yEtiq = -46 + 20 * chute * chute + 2.5 * choc;
        const qreal plonge = 2.5 * choc;
        p.drawRoundedRect(QRectF(-22, 4, 44, 18), 5, 5);               // socle
        p.drawLine(QPointF(0, 4), QPointF(0, -6 + plonge));              // pied
        p.drawLine(QPointF(-24, -8 + plonge), QPointF(24, -8 + plonge)); // plateau
        p.setOpacity(t < 0.85 ? qMin(1.0, t / 0.08 + 0.2) : 1.0 - rampe(t, 0.9, 1.0));
        p.setBrush(QColor("#E2712B"));                                   // étiquette de couleur
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(-12, yEtiq, 24, 15), 3, 3);
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(-6, yEtiq + 7.5), 2.2, 2.2);
        p.setOpacity(1.0);
        p.setPen(trait);
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(-7, 9, 14, 14), 30 * 16, 120 * 16);           // cadran
        const qreal a = qDegreesToRadians(150.0 - 120.0 * pose);         // aiguille du cadran
        p.setPen(QPen(QColor("#E2712B"), 2.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(0, 16), QPointF(5.5 * qCos(a), 16 - 5.5 * qSin(a)));
    } else if (nom == "chrono") {
        p.drawEllipse(QPointF(0, 4), 22, 22);                            // cadran
        const qreal appui = (t < 0.1) ? 2.5 * qSin(t / 0.1 * M_PI) : 0.0;   // le bouton s'enfonce
        p.drawLine(QPointF(-5, -24 + appui), QPointF(5, -24 + appui));   // bouton du haut
        p.drawLine(QPointF(0, -24 + appui), QPointF(0, -18));
        for (int k = 0; k < 12; ++k) {                                   // graduations
            const qreal g = k * M_PI / 6;
            p.setPen(QPen(QColor(255, 255, 255, k % 3 ? 110 : 230), k % 3 ? 1.6 : 2.4, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(17 * qSin(g), 4 - 17 * qCos(g)), QPointF(19.5 * qSin(g), 4 - 19.5 * qCos(g)));
        }
        const qreal ang = t * 2 * M_PI;                                  // un tour par boucle
        p.setPen(QPen(QColor("#E2712B"), 3.6, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(0, 4), QPointF(14 * qSin(ang), 4 - 14 * qCos(ang)));   // aiguille
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(0, 4), 3, 3);
    } else {
        p.drawRoundedRect(QRectF(-24, -16, 34, 40), 6, 6);              // badge
        p.drawLine(QPointF(-15, 12), QPointF(1, 12));
        p.drawLine(QPointF(-15, 18), QPointF(-4, 18));
        p.drawEllipse(QPointF(-7, -1), 6, 6);                            // photo
        for (int k = 0; k < 3; ++k) {                                    // ondes qui partent de la carte
            const qreal o = std::fmod(t + k / 3.0, 1.0);
            const qreal r = 6 + 22 * o;
            QColor c("#E2712B");
            c.setAlphaF(qBound(0.0, 1.0 - o, 1.0) * qMin(1.0, o * 6));
            p.setPen(QPen(c, 3.2, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(QRectF(14 - r, -12 - r, 2 * r, 2 * r), -50 * 16, 100 * 16);
        }
    }
    return px;
}

// Déplace la fenêtre quand on la tire par la colonne ou le fond
class Tirer : public QObject
{
public:
    explicit Tirer(QDialog *f) : QObject(f), m_f(f) {}
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::MouseButtonPress) {
            auto *m = static_cast<QMouseEvent *>(e);
            if (m->button() == Qt::LeftButton) {
                m_ecart = m->globalPosition().toPoint() - m_f->pos();
                m_tire = true;
            }
        } else if (e->type() == QEvent::MouseMove && m_tire) {
            m_f->move(static_cast<QMouseEvent *>(e)->globalPosition().toPoint() - m_ecart);
        } else if (e->type() == QEvent::MouseButtonRelease) {
            m_tire = false;
        }
        return false;
    }

private:
    QDialog *m_f;
    QPoint m_ecart;
    bool m_tire = false;
};

struct Cadre
{
    QVBoxLayout *contenu = nullptr;     // à droite : ce que la fenêtre affiche
    QLabel *etat = nullptr;             // colonne : état de la connexion (texte riche)
    QComboBox *port = nullptr;          // colonne : port série
    QPushButton *connecter = nullptr;   // colonne : Connecter / Déconnecter
};

inline Cadre construire(QDialog &f, const QString &nomIcone, const QString &titre, const QString &sousTitre,
                        const QString &aide, const QSize &taille)
{
    Cadre c;
    f.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    f.setAttribute(Qt::WA_TranslucentBackground);
    f.setStyleSheet(STYLE);
    f.setFont(QFont("DS Manrope"));
    f.setFixedSize(taille + QSize(36, 32));   // + la place de l'ombre
    auto *tirer = new Tirer(&f);

    auto *racine = new QVBoxLayout(&f);
    racine->setContentsMargins(34, 26, 34, 42);   // place de toute l'ombre (flou 34, décalage 8) : sinon Windows refuse de redessiner la fenêtre (UpdateLayeredWindowIndirect)
    auto *page = new QFrame;
    page->setObjectName("pageArduino");
    auto *ombre = new QGraphicsDropShadowEffect(page);
    ombre->setBlurRadius(34);
    ombre->setOffset(0, 8);
    ombre->setColor(QColor(11, 79, 85, 90));
    page->setGraphicsEffect(ombre);
    racine->addWidget(page);
    auto *h = new QHBoxLayout(page);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);

    // ---------- colonne pétrole ----------
    auto *col = new QFrame;
    col->setObjectName("colonneArduino");
    col->setFixedWidth(290);
    col->installEventFilter(tirer);
    auto *v = new QVBoxLayout(col);
    v->setContentsMargins(24, 30, 24, 24);
    v->setSpacing(0);
    auto *ic = new QLabel;
    ic->setPixmap(icone(nomIcone));
    {   // l'icône bouge en boucle (2,4 s)
        auto *horloge = new QElapsedTimer;
        horloge->start();
        auto *anim = new QTimer(ic);
        QObject::connect(anim, &QTimer::timeout, ic, [ic, nomIcone, horloge] {
            ic->setPixmap(icone(nomIcone, 92, std::fmod(horloge->elapsed() / 2400.0, 1.0)));
        });
        QObject::connect(ic, &QObject::destroyed, [horloge] { delete horloge; });
        anim->start(33);
    }
    v->addWidget(ic, 0, Qt::AlignLeft);
    v->addSpacing(18);
    auto *t = new QLabel(titre);
    t->setObjectName("titreArduino");
    t->setWordWrap(true);
    v->addWidget(t);
    v->addSpacing(4);
    auto *st = new QLabel(sousTitre);
    st->setObjectName("sousTitreArduino");
    st->setWordWrap(true);
    v->addWidget(st);
    v->addSpacing(18);
    auto *a = new QLabel(aide);
    a->setObjectName("aideArduino");
    a->setWordWrap(true);
    v->addWidget(a);
    v->addStretch();

    auto *cle = new QLabel("CONNEXION");
    cle->setObjectName("cleColonne");
    v->addWidget(cle);
    v->addSpacing(8);
    auto *cadreEtat = new QFrame;
    cadreEtat->setObjectName("etatArduino");
    auto *ve = new QVBoxLayout(cadreEtat);
    ve->setContentsMargins(12, 10, 12, 10);
    c.etat = new QLabel;
    c.etat->setWordWrap(true);
    ve->addWidget(c.etat);
    v->addWidget(cadreEtat);
    v->addSpacing(10);
    c.port = new QComboBox;
    v->addWidget(c.port);
    v->addSpacing(8);
    c.connecter = new QPushButton;
    c.connecter->setObjectName("connecter");
    c.connecter->setCursor(Qt::PointingHandCursor);
    v->addWidget(c.connecter);
    h->addWidget(col);

    // ---------- contenu ----------
    auto *droite = new QWidget;
    droite->installEventFilter(tirer);
    c.contenu = new QVBoxLayout(droite);
    c.contenu->setContentsMargins(34, 28, 30, 24);
    c.contenu->setSpacing(14);
    h->addWidget(droite, 1);

    auto *croix = new QToolButton(page);
    croix->setObjectName("fermerArduino");
    croix->setText("✕");
    croix->setCursor(Qt::PointingHandCursor);
    croix->setToolTip("Fermer");
    croix->setFixedSize(34, 34);
    croix->move(QApplication::isRightToLeft() ? 14 : taille.width() - 32 - 34 - 14, 14);   // arabe : à gauche
    QObject::connect(croix, &QToolButton::clicked, &f, &QDialog::accept);
    return c;
}

// Titre Playfair + sous-titre gris, comme les onglets de « Mon compte »
inline QWidget *entete(const QString &titre, const QString &sousTitre)
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 50, 4);
    v->setSpacing(2);
    auto *t = new QLabel(titre);
    t->setObjectName("titreOngletArduino");
    auto *s = new QLabel(sousTitre);
    s->setObjectName("sousTitreOngletArduino");
    s->setWordWrap(true);
    v->addWidget(t);
    v->addWidget(s);
    return w;
}

inline QLabel *section(const QString &texte)
{
    auto *l = new QLabel(texte);
    l->setObjectName("sectionArduino");
    return l;
}

} // namespace FenetreArduino

#endif // FENETREARDUINO_H


// =============================================================================
//  produit/clientgradio.h
// =============================================================================
#ifndef CLIENTGRADIO_H
#define CLIENTGRADIO_H

// =============================================================================
//  MODULE PRODUIT - ESSAYAGE VIRTUEL : appel des IA GRATUITES de Hugging Face
//
//  Les IA d'essayage open source (FASHN VTON 1.5, IDM-VTON, OOTDiffusion) et l'IA qui crée le
//  mannequin (FLUX.1 schnell) tournent gratuitement sur Hugging Face Spaces. Chaque Space est une
//  application « Gradio » qui s'appelle par HTTPS, sans bibliothèque à installer :
//    1) POST {hote}{prefixe}/upload          : envoi des photos (mannequin, article) -> chemins sur le serveur
//    2) POST {hote}{prefixe}/call/{fonction} : lancement du calcul -> numéro de la demande (event_id)
//    3) GET  {hote}{prefixe}/call/{fonction}/{event_id} : attente du résultat (flux « event: complete »)
//    4) GET  l'URL de la photo produite (souvent au format WebP, lu par lireImage)
//  Le préfixe vaut "/gradio_api" (Gradio 5 et 6) ou "" (Gradio 4) : il est lu dans {hote}/config.
//
//  Quota : sans compte, Hugging Face n'autorise que quelques photos par jour et par connexion.
//  Avec un compte gratuit (jeton « Read »), environ 5 minutes de calcul par jour (10 à 15 photos).
// =============================================================================

#include <QHash>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>

#include <functional>

class QNetworkAccessManager;
class QNetworkReply;
class QNetworkRequest;

class ClientGradio : public QObject
{
public:
    explicit ClientGradio(QNetworkAccessManager *reseau, QObject *parent = nullptr);

    // Jeton Hugging Face (facultatif) : plus de quota gratuit par jour
    void setJeton(const QString &jeton) { m_jeton = jeton.trimmed(); }

    // Appelle la fonction « fonction » du Space « hote » (ex. https://fashn-ai-fashn-vton-1-5.hf.space).
    // Dans « donnees », un objet {"__image": n} est remplacé par la n-ième photo de « images » (envoyée avant).
    // « fin » reçoit la première photo du résultat, ou un message d'erreur (photo nulle).
    using Fin = std::function<void(const QImage &image, const QString &erreur)>;
    void appeler(const QString &hote, const QString &fonction, const QJsonArray &donnees,
                 const QList<QImage> &images, Fin fin);
    void annuler();   // la réponse d'une demande annulée est ignorée
    bool enCours() const { return !m_reponse.isNull(); }

    // Lit une photo (PNG, JPEG... et WebP, même sans le module « Qt Image Formats »)
    static QImage lireImage(const QByteArray &donnees);
    static QJsonObject image(int numero) { return QJsonObject{{"__image", numero}}; }

private:
    QNetworkRequest requete(const QString &url) const;
    void suivre(QNetworkReply *r, std::function<void(QNetworkReply *)> suite);
    void etapePrefixe(int tour, const QString &hote, const QString &fonction, const QJsonArray &donnees,
                      const QList<QImage> &images, Fin fin);
    void etapeEnvoi(int tour, const QString &base, const QString &fonction, const QJsonArray &donnees,
                    const QList<QImage> &images, QStringList chemins, Fin fin);
    void etapeCalcul(int tour, const QString &base, const QString &fonction, const QJsonArray &donnees, Fin fin);

    QNetworkAccessManager *m_reseau;
    QPointer<QNetworkReply> m_reponse;
    QString m_jeton;
    QHash<QString, QString> m_prefixes;   // hôte -> préfixe de l'API (lu une fois)
    int m_tour = 0;
};

#endif // CLIENTGRADIO_H


// =============================================================================
//  produit/essayage.h
// =============================================================================
#ifndef ESSAYAGE_H
#define ESSAYAGE_H

// =============================================================================
//  MODULE PRODUIT - ESSAYAGE VIRTUEL (partie MÉTIER)
//
//  Métier innovant « Essayage » : une photo réaliste d'un corps (sans visage) qui porte les articles
//  de la collection, pour le catalogue et le marketing.
//
//   1) Tailles du marché : tableaux femme / homme (hauts en XS..XXL, pantalons femme en tailles EU
//      34..46, pantalons homme en tour de taille W28..W40) d'après les guides des grandes enseignes.
//      La taille choisie donne les mesures du corps (poitrine, taille, hanches, stature).
//   2) IA GRATUITE (par défaut, v32) : IA open source hébergées gratuitement sur Hugging Face.
//      a) FLUX.1 schnell crée le mannequin aux mesures de la taille (tenue de base blanche, fond studio),
//         une seule fois par corps et par vue (même graine : toute la collection sur LE MÊME corps) ;
//      b) FASHN VTON 1.5 habille ce mannequin avec la photo de chaque article (haut, bas ou robe), un
//         article après l'autre ; si elle est saturée : IDM-VTON (hauts) ou OOTDiffusion (bas, robes) ;
//      c) en dernier secours, Try-On Diffusion (RapidAPI) si une clé est enregistrée.
//      Les photos des articles sont recolorées par l'IA « autres couleurs » si une autre couleur est choisie.
//      Services payants possibles : Gemini Flash Image (consigne + photos, une requête).
//   3) Économie : chaque photo est gardée en cache (même corps + même tenue + même vue = aucune
//      nouvelle requête). Les photos VALIDÉES par l'utilisateur sont gardées à part pour le marketing.
//   4) Fiabilité : aucune IA d'essayage n'est sûre à 100 % ; la photo n'est utilisée qu'après
//      validation humaine (« Valider » / « Refaire »).
//
//  La partie graphique (fenêtre, studio photo, collection) est dans essayageinterface.h / .cpp.
// =============================================================================
// (#include "produit.h" : dans ce fichier)

#include <QColor>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

class ClientGradio;
class QNetworkAccessManager;
class QNetworkReply;

class Essayage
{
public:
    // Où l'article se porte sur le corps (et quelle pièce de la tenue il remplace)
    enum class Zone { Haut, Bas, Short, Jupe, Robe, Longue, Dessus };
    enum class Vue { Face, TroisQuarts, Dos };

    // Une taille du guide des tailles (mesures du corps en cm)
    struct Taille {
        QString libelle;      // ce qui est affiché : "M", "38", "W32"
        QString lettre;       // taille du paquet correspondante : "M"
        double poitrine = 0, tourTaille = 0, hanches = 0;
    };

    // Le corps : genre + taille des hauts + taille des pantalons
    struct Morphologie {
        QString genre = "Femme";   // "Femme" ou "Homme"
        Taille haut, bas;
        double stature = 165;
        // mesures retenues : poitrine de la taille du haut, taille et hanches de la taille du pantalon
        double poitrine() const { return haut.poitrine; }
        double tourTaille() const { return bas.tourTaille > 0 ? bas.tourTaille : haut.tourTaille; }
        double hanches() const { return bas.hanches > 0 ? bas.hanches : haut.hanches; }
    };

    // Un article porté
    struct Piece {
        Produit produit;
        QString couleurCode;   // couleur essayée (code hexadécimal)
        QString couleurNom;
        Zone zone = Zone::Haut;
    };

    // ---------- Guide des tailles ----------
    static QList<Taille> taillesHauts(const QString &genre);
    static QList<Taille> taillesPantalons(const QString &genre);
    static Taille taille(const QList<Taille> &liste, const QString &libelle);   // par son libellé
    static QString pantalonPourHaut(const QString &genre, const QString &lettre);   // "M" -> "38" / "W33"
    static bool estPantalon(const Produit &p);   // pantalon, jean, short... : taille en chiffres
    static Morphologie morphologie(const QString &genre, const QString &tailleHaut, const QString &tailleBas);

    // ---------- Zone du corps ----------
    static Zone zoneDe(const Produit &p);
    static QString nomZone(Zone z);
    static bool zoneBas(Zone z) { return z == Zone::Bas || z == Zone::Short || z == Zone::Jupe; }
    static bool convientA(const Produit &p, const QString &genreCorps);   // Femme / Homme / Mixte (pas Enfant)
    // Taille du paquet à vérifier pour cet article : celle du pantalon pour un bas, sinon celle du haut
    static Taille tailleDe(const Morphologie &m, const Piece &piece);
    static int piecesDeLaTaille(const Produit &p, const QString &couleurCode, const QString &lettre);

    // ---------- IA générative ----------
    // Consigne envoyée à l'IA (en anglais : le modèle la suit plus fidèlement)
    static QString consigne(const Morphologie &m, const QList<Piece> &tenue, Vue vue);
    // Identifiant de la photo (cache) : corps + tenue + vue + modèle
    static QString cle(const Morphologie &m, const QList<Piece> &tenue, Vue vue);
    static QString dossierCache();      // photos déjà générées (AppData)
    static QString dossierValidees();   // photos validées pour le marketing (à côté de l'application)
    static QImage lireCache(const QString &cle);
    static void ecrireCache(const QString &cle, const QImage &image);
    static QString enregistrerValidee(const QString &cle, const QImage &image, const QString &nom);
    static bool estValidee(const QString &cle);

    // Try-On Diffusion : description du mannequin (corps aux mesures, tenue de base blanche) et graine
    // fixe par corps, pour que toute la collection soit essayée sur LE MÊME corps
    static QString descriptionCorps(const Morphologie &m, Vue vue);
    static int graine(const Morphologie &m, Vue vue);
    // Retire le visage : la photo est recadrée sous le menton (visage détecté par le module Visage)
    static QImage sansVisage(const QImage &photo);

    // Mannequin : une autre graine après « Refaire » sur le corps seul (gardée pour ce corps et cette vue)
    static int decalageMannequin(const Morphologie &m, Vue vue);
    static void changerMannequin(const Morphologie &m, Vue vue);
    static QString cleMannequin(const Morphologie &m, Vue vue);   // photo du mannequin en cache
    static QString consigneMannequin(const Morphologie &m, Vue vue);   // pour FLUX.1 schnell

    // Réglages (gardés par Windows pour l'utilisateur, jamais dans le code ni sur GitHub)
    enum class Service { Gratuit, TryOn, Gemini };
    static Service service();                 // Gratuit (Hugging Face) par défaut
    static bool pret();                       // le service choisi peut générer (gratuit : toujours)
    static void setService(Service s);
    static QString cleApi();                  // clé du service choisi (gratuit : jeton Hugging Face, facultatif)
    static QString cleApi(Service s);
    static void setCleApi(Service s, const QString &cle);
    static QString modele();   // Gemini : "gemini-3.1-flash-image" par défaut
    static void setModele(const QString &modele);
};

// ---------- Appel de l'IA (une requête HTTPS, réponse asynchrone) ----------
class GenerateurEssayage : public QObject
{
    Q_OBJECT
public:
    explicit GenerateurEssayage(QObject *parent = nullptr);
    // Lance la génération ; une génération en cours est annulée (la dernière demande gagne).
    // Gemini : une requête (consigne + photos). Try-On Diffusion : une requête par article,
    // chaque article est posé sur la photo précédente (cache par étape : rien n'est refait).
    // zones : zone du corps de chaque référence (haut, bas, robe...) ; refaire : la dernière étape est
    // recalculée avec une autre graine (le mannequin et les étapes précédentes sont gardés)
    void generer(const QString &cle, const QString &consigne, const QList<QImage> &references,
                 const QList<Essayage::Zone> &zones, const Essayage::Morphologie &corps, Essayage::Vue vue,
                 const QStringList &clesEtapes, bool refaire = false);
    void annuler();
    bool enCours() const;

signals:
    void termine(const QString &cle, const QImage &image);
    void echec(const QString &cle, const QString &message);
    void progression(const QString &cle, int fait, int total);   // Try-On : article n sur total
    void avancement(const QString &cle, const QString &texte);   // texte affiché pendant le calcul

private:
    void genererGemini(const QString &cle, const QString &consigne, const QList<QImage> &references);
    void etapeTryOn(const QString &cle, const QList<QImage> &references, const QStringList &clesEtapes, int etape,
                    const QImage &precedente, const QString &corps, int graine);
    // IA gratuites (Hugging Face) : mannequin puis un article après l'autre, avec IA de secours
    void genererGratuit(const QString &cle, const QList<QImage> &references, const QList<Essayage::Zone> &zones,
                        const Essayage::Morphologie &corps, Essayage::Vue vue, const QStringList &clesEtapes,
                        bool refaire);
    void etapeGratuite(const QString &cle, const QList<QImage> &references, const QList<Essayage::Zone> &zones,
                       const Essayage::Morphologie &corps, Essayage::Vue vue, const QStringList &clesEtapes,
                       int etape, const QImage &precedente, int essai, int graine, const QStringList &erreurs);
    QNetworkAccessManager *m_reseau = nullptr;
    ClientGradio *m_gradio = nullptr;
    QPointer<QNetworkReply> m_reponse;
    int m_tour = 0;   // numéro de la demande (une réponse d'une ancienne demande est ignorée)
};

#endif // ESSAYAGE_H


// =============================================================================
//  produit/essayageinterface.h
// =============================================================================
#ifndef ESSAYAGEINTERFACE_H
#define ESSAYAGEINTERFACE_H

// =============================================================================
//  MODULE PRODUIT - ESSAYAGE VIRTUEL (partie GRAPHIQUE)
//
//  Fenêtre « Essayage » (bouton « Essayage » de la page Produits et de la fiche d'un article) :
//    1) Corps : Femme / Homme, taille des hauts (XS..XXL) et des pantalons (34..46 ou W28..W40),
//       avec le guide des tailles et les mesures du corps ;
//    2) Studio : à gauche la collection (un clic ajoute l'article à la tenue), au centre la photo
//       réaliste générée par l'IA (face, trois-quarts, dos ; on peut aussi faire glisser la photo
//       pour tourner autour du corps), à droite « Ma tenue » (couleur, taille dans le paquet, stock).
//       Chaque photo se valide (« Valider ») avant d'être gardée pour le marketing, ou se refait.
//  Ouverte depuis la page Produits, AUCUN article n'est choisi d'avance.
//
//  Le calcul (tailles, consigne de l'IA, cache, appel réseau) est dans essayage.h / essayage.cpp.
// =============================================================================
// (#include "essayage.h" : dans ce fichier)

#include <QImage>
#include <QWidget>

#include <functional>

class QVariantAnimation;

namespace EssayageUi {

// Ce que l'utilisateur a demandé en fermant la fenêtre (MainWindow s'en occupe après)
struct Resultat {
    enum Action { Aucune, Devis, Fiche } action = Aucune;
    int idProduit = 0;
    QString couleurCode;
};

// Ouvre la fenêtre d'essayage. idProduit = 0 : depuis la page Produits (tenue vide).
Resultat ouvrir(QWidget *parent, int idProduit = 0, const QString &couleurCode = QString());

// ---------- Le studio : la photo générée ----------
// Fondu enchaîné entre deux photos, fine barre de progression pendant la génération (l'ancienne
// photo reste visible, atténuée), et glisser horizontal pour changer de vue (suit la souris 1:1,
// revient en douceur si le geste est trop court).
class Studio : public QWidget
{
public:
    explicit Studio(QWidget *parent = nullptr);
    void setPhoto(const QImage &photo);        // fondu enchaîné depuis la photo actuelle
    void setChargement(bool enCours, const QString &texte = QString());
    void setMessage(const QString &message);   // pas de photo : texte au centre
    QImage photo() const { return m_photo; }
    std::function<void(int sens)> quandGlisse;  // -1 : vue précédente, +1 : vue suivante
    std::function<void()> quandDoubleClic;      // double-clic sur la photo : plein écran
    QSize sizeHint() const override { return QSize(480, 640); }

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;

private:
    QImage m_photo, m_ancienne;
    QImage m_fondPhoto, m_fondAncienne;
    QImage m_douxPhoto, m_douxAncienne;   // photo aux bords gauche et droit fondus   // photo réduite à quelques pixels : fond flou qui prolonge le décor
    double m_fondu = 1.0;          // 0 -> 1 : apparition de la nouvelle photo
    bool m_chargement = false;
    QString m_texteChargement, m_message;
    double m_phase = 0;            // barre de progression (mouvement continu, linéaire)
    double m_decalage = 0;         // glisser : décalage horizontal de la photo
    double m_departX = 0, m_dernierX = 0;
    qint64 m_dernierT = 0;
    double m_vitesse = 0;
    bool m_glisse = false;
    QVariantAnimation *m_animFondu = nullptr, *m_animBarre = nullptr, *m_animRetour = nullptr;
};

// Photo en plein écran (Échap, clic ou double-clic pour revenir)
void pleinEcran(QWidget *parent, const QImage &photo);

} // namespace EssayageUi

#endif // ESSAYAGEINTERFACE_H


// =============================================================================
//  commande/commande.h
// =============================================================================
#ifndef COMMANDE_H
#define COMMANDE_H

// MODULE COMMANDE : classe Commande, métiers avancés, centre de notifications
// (#include "produit.h" : dans ce fichier)
#include <QDate>
#include <QDateTime>
#include <QDialog>
#include <QHash>
#include <QList>
#include <QMap>
#include <QObject>
#include <QProcess>
#include <QRectF>
#include <QSet>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QString>
#include <QStringList>
#include <QSystemTrayIcon>
#include <QVariant>
#include <QVector>
#include <functional>



// =============================================================================
//  Classe Commande (MODELE) : toutes les requetes SQL du module Commande
//
//    COMMANDE(ID, #ID_CLIENT, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, MONTANT,
//             NUM_LIVRAISON, ADRESSE, LIVREUR, DATE_LIVRAISON, STATUT_LIVRAISON, REMISE)
//    COMMANDE.HISTORIQUE : timeline de la commande (une ligne par evenement : date|action|detail)
//    CONTENIR(#ID_COMMANDE, #ID_PRODUIT, QUANTITE, COMPOSITION) : produits de la commande
//    LIVRER(#ID_COMMANDE, #ID_EMPLOYE)                : employe (livreur) de la commande
//
//  Les produits viennent du module Produit (table PRODUIT) : la quantite commandee
//  est un nombre de PAQUETS et elle sort du stock du produit.
//  Paquet personnalise : le client peut changer le nombre de pieces par taille
//  (COMPOSITION = "XS:5;S:10;..." ; vide = composition standard du produit).
//  Le prix du paquet = prix d'une piece x nombre de pieces du paquet.
//  Les clients viennent de la table CLIENTS (module Clients).
//
//  Statut de la commande et statut de la livraison sont synchronises :
//    Preparation <-> Planifiee,  En cours <-> En cours (ou Retardee),
//    Livree <-> Livree,          Annulee <-> Annulee (STATUT_LIVRAISON = NULL en base)
// =============================================================================

// Une ligne de la commande : un produit (table PRODUIT), sa quantite et son prix
struct LigneCommande
{
    int idProduit = 0;
    QString nom;
    int quantite = 0;                  // nombre de paquets
    double prix = 0.0;                 // prix d'un paquet (DT)
    QMap<QString, int> composition;    // pieces par taille (vide = paquet standard du produit)

    int pieces() const { int n = 0; for (int v : composition) n += v; return n; }
};

// Un client de la table CLIENTS (liste deroulante du formulaire)
struct ClientCommande
{
    QString id, nom, ville;
};

// Resume d'une commande deja passee par un client
struct ResumeCommande
{
    QString id, statut, statutLivraison;
    QDate date;
};

// Une livraison dont la date prevue est depassee (metier : notifications Windows)
struct LivraisonEnRetard
{
    QString idCommande, numLivraison, client;
    QDate datePrevue;
};

// Une alerte de la cloche (notifications du module Commande)
struct NotificationCommande
{
    enum Type { Retard, Aujourdhui, Demain, AExpedier, Impaye };
    Type type = Retard;
    QString id, client, titre, detail;
};

// Un livreur : employe dont le poste est « Livreur » (table EMPLOYE)
struct LivreurCommande
{
    int id = 0;
    QString nom;
    QString zone;   // ADRESSE de l'employé : la ville où il livre (ex. « Tunis »)
};

// Livreur proposé automatiquement pour une adresse (voir Commande::livreurAutomatique)
struct LivreurPropose
{
    int id = 0;          // 0 = aucun livreur dans la base
    QString nom;
    QString raison;      // ex. « même ville (Tunis) · 1 livraison ce jour-là »
};

// ---------------- Nouveaux metiers (PARTIE 9 de commande.cpp) ----------------

// Credit du client (table CLIENTS : PLAFOND et CREDIT, en DT)
struct CreditClient
{
    double plafond = 0.0;              // 0 = paiement a credit non autorise
    double credit = 0.0;               // montant deja du par le client
    double disponible() const { return plafond - credit; }
};

// Fidelite du client : calculee sur ses commandes livrees
struct FideliteClient
{
    QString niveau = "Bronze";         // Bronze, Argent, Or
    int nbCommandes = 0;               // commandes livrees
    double totalAchats = 0.0;          // DT
    double remiseNiveau = 0.0;         // % accorde par le niveau
    double remise() const { return remiseNiveau; }
    QString prochainNiveau() const;    // « encore 3 commandes pour le niveau Or »
};

// Une ligne de l'historique d'une commande (colonne COMMANDE.HISTORIQUE)
struct EvenementCommande
{
    QDateTime date;
    QString action;                    // Creation, Statut, Paiement, Livraison, Produits, Signature
    QString detail;
};

// Prevision de rupture de stock d'un produit (ventes des 30 derniers jours)
struct PrevisionStock
{
    int idProduit = 0;
    QString nom;
    int stock = 0;                     // paquets
    int vendus = 0;                    // paquets vendus sur la periode
    double parJour = 0.0;              // rythme de vente
    int joursRestants = -1;            // -1 = aucune vente : pas de rupture prevue
    QDate dateRupture;
    int aCommander = 0;                // paquets a commander pour tenir 30 jours
};

// Statistiques d'une ville (repartition geographique)
struct StatVille
{
    QString ville;
    int nbCommandes = 0;
    double montant = 0.0;
};

// Une commande supprimee, gardee dans la CORBEILLE (fichier corbeille/CMD-012.json, pas de table)
struct CommandeCorbeille
{
    QString id, client, statut, paiement;
    QDate date;
    double montant = 0;
    int nbProduits = 0;
    QDateTime supprimeeLe;
};

class Commande
{
    // Attributs : la commande
    QString id, idClient, client, statut, paiement;
    QDate dateCommande;
    QVector<LigneCommande> lignes;

    // Attributs : la livraison de la commande
    QString adresse, livreur, statutLivraison;
    int idLivreur = 0;
    QDate dateLivraison;

    // Remise de fidelite (%) : calculee a l'enregistrement (niveau du client)
    double remise = 0.0;
    // Remise imposée (%) : commande créée à partir d'un DEVIS confirmé (module Produits) ; -1 = fidélité
    double remiseImposee = -1.0;

public:
    // Constructeurs
    Commande() {}
    Commande(QString id, QString idClient, QString client, QDate dateCommande, QString statut,
             QString paiement, QVector<LigneCommande> lignes);

    // Getters
    QString getId() const { return id; }
    QString getIdClient() const { return idClient; }
    QString getClient() const { return client; }
    QDate getDate() const { return dateCommande; }
    QString getStatut() const { return statut; }
    QString getPaiement() const { return paiement; }
    QVector<LigneCommande> getLignes() const { return lignes; }
    QString getAdresse() const { return adresse; }
    int getIdLivreur() const { return idLivreur; }
    QString getLivreur() const { return livreur; }
    QDate getDateLivraison() const { return dateLivraison; }
    QString getStatutLivraison() const { return statutLivraison; }
    QString getNumLivraison() const;                 // LIV-001 pour CMD-001
    double getTotalBrut() const;                     // somme des lignes
    double getTotal() const;                         // a payer : brut - remise de fidelite
    double getRemise() const { return remise; }      // %
    double getMontantRemise() const { return getTotalBrut() - getTotal(); }
    void setRemise(double r) { remise = r; }
    void setRemiseImposee(double r) { remiseImposee = r; }   // devis confirmé : la remise du devis

    // Setters
    void setId(QString i) { id = i; }
    void setClient(QString idC, QString nom) { idClient = idC; client = nom; }
    void setDate(QDate d) { dateCommande = d; }
    void setStatut(QString s) { statut = s; }
    void setPaiement(QString p) { paiement = p; }
    void setLignes(QVector<LigneCommande> l) { lignes = l; }
    void setLivraison(QString adr, int idLiv, QString nomLiv, QDate date, QString stat)
    {
        adresse = adr; idLivreur = idLiv; livreur = nomLiv; dateLivraison = date; statutLivraison = stat;
    }

    // Fonctionnalites de base (CRUD)
    bool ajouter(QString *erreur = nullptr);                 // Create
    QSqlQueryModel *afficher();                              // Read
    bool modifier(QString *erreur = nullptr);                // Update
    bool supprimer(QString id, QString *erreur = nullptr);   // Delete (la commande va dans la corbeille)

    // ---- Corbeille : une commande supprimee peut etre restauree ----
    static QString dossierCorbeille();                       // corbeille/ a cote de l'executable
    static QVector<CommandeCorbeille> corbeille();           // les plus recemment supprimees d'abord
    // remet la commande dans la base (stock, credit, livreur, historique) ; si son numero a ete
    // repris entre-temps, elle recoit un nouveau numero (*nouvelId)
    static bool restaurer(const QString &id, QString *nouvelId = nullptr, QString *erreur = nullptr);
    static bool supprimerDefinitivement(const QString &id); // retire le fichier de la corbeille
    bool chercher(QString id);                               // Read d'une seule commande

    // Listes pour le formulaire
    static QString prochainNumero();                         // CMD-004, CMD-005...
    static QVector<ClientCommande> listerClients();          // table CLIENTS
    static QVector<LivreurCommande> listerLivreurs();        // table EMPLOYE (poste Livreur)
    // Choix automatique du livreur selon l'adresse de livraison :
    //   1) le livreur de la même ville, sinon de la même région (Grand Tunis, Sahel, Cap Bon...) ;
    //   2) à égalité, celui qui a le moins de livraisons non terminées ce jour-là, puis en tout.
    // idCommandeIgnoree : la commande en cours de modification (sa livraison ne compte pas).
    static LivreurPropose livreurAutomatique(const QString &adresse, const QDate &dateLivraison,
                                             const QString &idCommandeIgnoree = QString());
    static QVector<ResumeCommande> listerCommandesClient(QString idClient);   // commandes d'un client
    static QVector<NotificationCommande> notifications();   // alertes de la cloche (les plus urgentes d'abord)

    // Export Excel / PDF et statistiques
    static QSqlQueryModel *listerPourExport(QString statut);  // statut vide = toutes les commandes
    static QMap<QString, int> statistiquesParStatut();        // statut -> nombre de commandes

    // Metiers avances (commande.cpp)
    static QString emailClient(QString idClient);             // table CLIENTS, colonne EMAIL (e-mail)
    static QString telephoneClient(QString idClient);         // table CLIENTS, colonne TEL
    static QVector<LivraisonEnRetard> listerLivraisonsEnRetard();   // notifications Windows

    // Synchronisation statut de la commande <-> statut de la livraison
    static QString statutLivraisonPour(const QString &statut, const QString &livraisonActuelle = QString());
    static QString statutPour(const QString &statutLivraison, const QString &statutActuel = QString());

    // Ajoute la colonne CONTENIR.COMPOSITION si la base ne l'a pas encore (une seule fois)
    static void preparerBase();

    // ---------------- Regles metier (cycle de vie d'une commande) ----------------
    //   Preparation --> En cours --> Livree        (on n'avance que dans ce sens)
    //        \______________\______> Annulee       (tant qu'elle n'est pas livree)
    //   - Livree et Annulee sont des etats FINAUX : la commande est verrouillee (lecture seule)
    //   - produits et client ne changent plus une fois la commande partie (En cours)
    //   - on ne supprime qu'une commande en Preparation ou Annulee (une livree reste dans l'historique)
    //   - Rembourse seulement pour une commande annulee ; une commande annulee deja payee est remboursee
    static bool estVerrouillee(const QString &statut) { return statut == "Livrée" || statut == "Annulée"; }
    static bool produitsModifiables(const QString &statut) { return statut.isEmpty() || statut == "Préparation"; }
    static bool peutSupprimer(const QString &statut) { return statut == "Préparation" || statut == "Annulée"; }
    static QStringList statutsAutorises(const QString &statutActuel);   // "" = nouvelle commande
    static QString etapeSuivante(const QString &statut);                // Preparation -> En cours -> Livree
    QString verifier(const QString &statutPrecedent = QString()) const; // "" si la commande respecte les regles

    // Change seulement le statut (et la livraison qui va avec) : expedier, livrer, annuler
    bool changerStatut(const QString &nouveau, QString *erreur = nullptr, QString *info = nullptr);

    // ---------------- Nouveaux metiers (PARTIE 9 de commande.cpp) ----------------
    // 1) Paiement a credit : le montant s'ajoute a CLIENTS.CREDIT, sans depasser CLIENTS.PLAFOND
    static CreditClient creditClient(const QString &idClient);
    static double impactCredit(const QString &paiement, const QString &statut, double montant);
    QString verifierCredit(const Commande *ancienne = nullptr) const;   // "" si le plafond est respecte
    bool encaisser(QString *erreur = nullptr);       // reglement : En attente / A credit -> Paye

    // 2) Fidelite : niveau du client et remise automatique
    static FideliteClient fideliteClient(const QString &idClient, const QDate &date = QDate::currentDate());

    // 3) Historique (timeline) de la commande
    static void journaliser(const QString &id, const QString &action, const QString &detail);
    static QVector<EvenementCommande> historique(const QString &id);

    // 4) Prevision de rupture de stock
    static QVector<PrevisionStock> previsionsStock(int jours = 30);

    // 5) Composition habituelle du client (paquets personnalises deja commandes)
    static QMap<QString, int> compositionHabituelle(const QString &idClient, int idProduit,
                                                    const QMap<QString, int> &paquetStandard,
                                                    int *nbCommandes = nullptr);

    // 6) Repartition geographique (ville du client)
    static QVector<StatVille> statistiquesParVille();


    // 8) Signature du client a la livraison (PNG dans le dossier « signatures »)
    static QString cheminSignature(const QString &id);
    static bool aSignature(const QString &id);
    // cachet + signature du BON DE COMMANDE (image televersee par l'entreprise cliente)
    static QString cheminSignatureBon(const QString &id);
    static bool aSignatureBon(const QString &id);

    // Texte du QR code de suivi (etiquette, bon de livraison)
    QByteArray texteSuivi() const;

private:
    static bool changerCredit(const QString &idClient, double delta);
    bool enregistrerLignesEtLivreur(QString *erreur);        // CONTENIR + LIVRER + sortie du stock
    static bool changerStock(int idProduit, int quantite);   // + : remise en stock, - : sortie du stock
    static bool reserveStock(const QString &statut) { return statut != "Annulée"; }
    QVariant statutLivraisonPourBase() const;                // « Annulée » n'existe pas en base : NULL
};





// Journal des envois au client (e-mail) : envois_clients.log a cote de l'executable
void journalEnvoi(const QString &ligne);

// Nouveaux metiers (PARTIE 9 de commande.cpp)
class QWidget;
class QTcpServer;
class QTcpSocket;
class QPainter;
class QImage;

// -----------------------------------------------------------------------------
//  SERVEUR DE SUIVI : le QR code de l'etiquette / du bon de livraison contient un lien
//    http://<adresse du PC>:8088/s/CMD-004/<jeton>
//  Le telephone (meme Wi-Fi que la boutique) ouvre une page qui lit la commande EN DIRECT
//  dans Oracle : etapes, livraison, produits, total, paiement, historique.
//  Le jeton (SHA-256 du numero + d'un secret garde dans suivi_secret.txt) empeche de
//  voir les autres commandes en changeant juste le numero dans l'adresse.
//
//  CONFIRMATION DE RECEPTION : quand la commande est « En cours », la page propose au client
//  de signer avec le doigt puis « Confirmer la réception ». Le serveur enregistre la signature,
//  passe la commande à « Livrée » (historique) et previent la boutique (cloche + Windows + SMS).
// -----------------------------------------------------------------------------
class ServeurSuivi
{
public:
    static ServeurSuivi &instance();
    bool demarrer(quint16 port = 8088);
    bool actif() const { return m_serveur != nullptr; }
    QString adresse() const { return m_ip; }
    QString lien(const QString &idCommande) const;     // "" si le serveur ne tourne pas
    // devis (module Produits) : page où le client confirme ou refuse le devis, /d/DV-001/<jeton>
    QString lienDevis(const QString &numeroDevis) const;
    // demande d'achat (module Fournisseurs) : le fournisseur accepte ou refuse, /a/DA-001/<jeton>
    QString lienAchat(const QString &numeroDemande) const;
    // adresse internet (téléphone en 4G / autre Wi-Fi) : cloudflared.exe lancé mais adresse pas encore reçue
    bool tunnelEnDemarrage() const { return m_tunnelLance && m_urlPublique.isEmpty(); }
    void activerTunnel();                              // (re)lance cloudflared s'il est là
    static QString cheminTunnel();                     // cloudflared.exe trouvé ("" sinon)
    quint16 port() const { return m_port; }
    // pare-feu Windows : règle « DarElSan3aa_suivi » (téléphones du même Wi-Fi)
    static bool pareFeuAutorise();
    static void autoriserPareFeu();

    // ---- PAGE DU LIVREUR (sur son téléphone) : /l/<id employé>/<jeton> ----
    // Le livreur voit ses commandes « En cours », fait signer le client devant lui (preuve de
    // livraison), note qui a reçu le colis, les réserves et le paiement encaissé (mode + référence).
    static QString jetonLivreur(int idEmploye);
    QString lienLivreur(int idEmploye) const;          // "" si le serveur ne tourne pas
    static QString pageLivreur(int idEmploye, const QString &base, const QString &message = QString());
    static QString pageLivraison(int idEmploye, const Commande &c, const QString &base);
    // corps JSON envoyé par la page du livreur ; "" si OK, sinon le message affiché au livreur
    static QString livrerParLivreur(int idEmploye, const QString &idCommande, const QByteArray &json);
    // adresse INTERNET (tunnel) : le client peut scanner de chez lui, hors du Wi-Fi de la boutique
    //   1) suivi_url.txt (adresse fixe, ex. https://darsan3a.ngrok-free.app) sinon
    //   2) cloudflared.exe (tunnel gratuit, adresse https://xxxx.trycloudflare.com qui change a chaque lancement)
    bool estPublic() const { return !m_urlPublique.isEmpty(); }
    QString urlPublique() const { return m_urlPublique; }
    static QString jeton(const QString &idCommande);
    static QString pageHtml(const Commande &c, const QVector<EvenementCommande> &historique,
                            const QString &lienConfirmation = QString(), const QString &message = QString());
    static QString pageErreur(const QString &message);
    // la boutique est prevenue (branche par la fenetre) : evenement = "reception" ou "bon"
    void setSurEvenement(std::function<void(const QString &idCommande, const QString &evenement)> f)
    {
        m_surEvenement = std::move(f);
    }
    // confirmation par le client : signature PNG (peut etre vide) -> « Livrée » ; "" si OK, sinon le message
    static QString confirmerReception(const QString &idCommande, const QByteArray &signaturePng);
    // bon de commande : l'entreprise cliente televerse l'IMAGE de son cachet + signature (PNG / JPEG
    // seulement, controlee) ; "" si acceptee, sinon le message affiche au client
    static QString signerBonDeCommande(const QString &idCommande, const QByteArray &fichier);
    // controle seul (sans la base) : "" + image propre si c'est bien un cachet / une signature
    static QString verifierImageSignature(const QByteArray &fichier, QImage *sortie = nullptr);
    static constexpr int TAILLE_MAX_SIGNATURE = 2 * 1024 * 1024;   // octets

private:
    ServeurSuivi() = default;
    void repondre(QTcpSocket *socket, const QByteArray &requete);
    QTcpServer *m_serveur = nullptr;
    QString m_ip;
    quint16 m_port = 0;
    std::function<void(const QString &, const QString &)> m_surEvenement;
    void demarrerTunnel();
    QString m_urlPublique;                     // https://... sans « / » final ("" = réseau local seulement)
    bool m_tunnelLance = false;                // cloudflared en route
};

// -----------------------------------------------------------------------------
//  QR CODE (norme ISO 18004) ecrit pour le module, sans bibliotheque (PARTIE 6 de commande.cpp)
//  mode octets (UTF-8), correction niveau M, versions 1 a 10 (jusqu'a 213 octets)
// -----------------------------------------------------------------------------
namespace QrCode {
QVector<QVector<bool>> encoder(const QByteArray &donnees);          // true = module noir ; vide si trop long
void dessiner(QPainter &p, const QRectF &zone, const QByteArray &donnees);   // avec la marge blanche
}
// Signature du client a la reception (souris / stylet) : true si elle a ete enregistree
bool demanderSignatureClient(QWidget *parent, const Commande &c);
// Bon de livraison A4 en PDF : produits, remise, total, QR code de suivi, signature
void bonDeLivraisonPdf(QWidget *parent, const Commande &c);
void dessinerBonLivraison(QPainter &p, const QSizeF &page, const Commande &c);   // page A4 (PDF ou image)
// Bon de commande (meme presentation que la pre-facture du module Produits) + QR code de suivi +
// cadre « Cachet et signature » (image televersee par le client). Joint en PDF a l'e-mail.
void dessinerBonDeCommande(QPainter &p, const QSizeF &page, const Commande &c);

// =============================================================================
//  IDENTITÉ LÉGALE DE L'ENTREPRISE  (À REMPLIR avec les vraies informations)
//  Obligatoire sur les documents commerciaux en Tunisie : raison sociale + forme juridique,
//  adresse du siège, matricule fiscal (MF), identifiant RNE (Registre National des Entreprises).
//  Imprimée sur le bon de commande, le bon de livraison, la facture et la page de suivi.
// =============================================================================
namespace Entreprise {
inline const QString RAISON_SOCIALE = QStringLiteral("Dar el San3aa SARL");          // nom + forme juridique
inline const QString ACTIVITE       = QStringLiteral("Atelier de confection · vente en gros");
inline const QString ADRESSE        = QStringLiteral("Adresse du siège, Code postal Tunis, Tunisie");
inline const QString MATRICULE      = QStringLiteral("0000000/X/A/M/000");          // matricule fiscal
inline const QString RNE            = QStringLiteral("0000000X");                   // identifiant unique RNE
inline const QString TELEPHONE      = QStringLiteral("+216 00 000 000");
inline const QString EMAIL          = QStringLiteral("darsan3aa@gmail.com");
inline const QString RIB            = QStringLiteral("RIB : 00 000 0000000000000 00");
QString mentionsLegales();                         // ligne légale du pied de page des documents
}

// Les prix des produits sont HORS TAXES (HT). Tous les documents remis au client (bon de commande,
// bon de livraison, facture, étiquette, e-mail, page de suivi) affichent le même « Net à payer TTC ».
double ttcDepuisHt(double ht);                     // HT + TVA 19 % + timbre fiscal 1 DT
double totalTtcCmd(const Commande &c);

// ---- PAIEMENT, FACTURE, LIVREUR, CLIENT (commande.cpp, dernière partie) ----
// mode de règlement : « Espèces », « Chèque · n° … · banque », « Virement … », « Traite … »
QString modePaiementCommande(const QString &idCommande);
bool enregistrerModePaiement(const QString &idCommande, const QString &mode);
QStringList modesPaiement();
// fenêtre « Encaisser » : mode + référence (+ identité du payeur si espèces > seuil) ; false = annulé
bool choisirModePaiement(QWidget *parent, const Commande &c, QString *mode);
QString controleEspeces(const QString &mode, double montantTtc, const QString &identite);   // "" si OK
QString montantEnLettres(double montant);          // « Mille deux cents dinars et cinq cents millimes »
// facture : numéro chronologique FA-AAAA-NNNN (jamais réutilisé) ; creer = l'attribuer s'il manque
QString numeroFacture(const QString &idCommande, bool creer, QDate *date = nullptr);
QString matriculeFiscalClient(const QString &idClient);
void enregistrerMatriculeFiscalClient(const QString &idClient, const QString &mf);
int livreurDeCommande(const QString &idCommande);  // ID_EMPLOYE (LIVRER) ou 0
void afficherLienLivreur(QWidget *parent, const Commande &c);   // QR + lien pour le téléphone du livreur
bool accordMarketingClient(const QString &idClient);
void enregistrerAccordMarketing(const QString &idClient, bool accord);
QString genererBonDeCommandePdf(const Commande &c, const QString &chemin = QString());   // chemin du PDF ("" si echec)
QString genererImageQr(const Commande &c);                                           // PNG du QR (pour l'e-mail)
void bonDeCommandePdf(QWidget *parent, const Commande &c);                      // « Enregistrer sous » + ouvrir

class QPainter;
class QTimer;

// =============================================================================
//  METIERS AVANCES du module Gestion des commandes
//   1) saisie a la voix   2) OCR d'un bon   3) etiquette + code-barres
//   4) notifications Windows   5) e-mail au client
//
//  Les produits viennent de la table PRODUIT (classe Produit),
//  les clients de la table CLIENTS : aucune requete SQL ici, uniquement des
//  appels aux methodes de la classe Commande / Produit.
//  Les metiers sont branches dans la fenetre principale (commande.cpp).
// =============================================================================


// #############################################################################
//  METIER 1 : SAISIE DE LA COMMANDE A LA VOIX
// #############################################################################
//  1) ecouter()  : enregistre la voix au micro et la transforme en texte
//                  (reconnaissance vocale de Windows, sans Internet).
//  2) analyser() : comprend le texte et en tire le client, les produits,
//                  les quantites, le statut et le paiement
//  Exemple : « client Amira Ben Salah, deux robes et un kaftan, payé »

// Ce que l'analyse a compris dans la phrase
struct CommandeDictee
{
    QString client;                 // vide si non dit
    QString statut;                 // Préparation / En cours / Livrée / Annulée (vide si non dit)
    QString paiement;               // En attente / Payé / Remboursé (vide si non dit)
    QVector<LigneCommande> lignes;  // idProduit + quantite des produits reconnus
};

class CommandeVocale : public QObject
{
    Q_OBJECT

public:
    explicit CommandeVocale(QObject *parent = nullptr);
    ~CommandeVocale() override;

    // demarre l'ecoute (resultat : signal texteReconnu ou erreur)
    void ecouter(const QStringList &clients, const QList<Produit> &produits);
    bool enEcoute() const;

    // analyse du texte (independante du micro : on peut la tester avec un texte ecrit)
    static CommandeDictee analyser(const QString &texte, const QList<Produit> &produits);
    // retrouve le client dicte parmi les clients de la table CLIENTS (index dans la liste, -1 si aucun)
    static int trouverClient(const QString &texte, const QString &nomDicte, const QStringList &clients);

signals:
    void texteReconnu(const QString &texte);
    void erreur(const QString &message);

private:
    void termine(int code, QProcess::ExitStatus statut);

    QProcess *m_process = nullptr;
};


// #############################################################################
//  METIER 2 : COMMANDE A PARTIR D'UNE IMAGE (OCR)
// #############################################################################
//  On glisse la photo d'un bon de commande sur la page (ou bouton « Lire un bon »).
//  L'OCR integre a Windows lit le texte de l'image, sans Internet, puis le texte
//  est analyse comme une phrase dictee (CommandeVocale::analyser).
class LecteurOCR : public QObject
{
    Q_OBJECT

public:
    explicit LecteurOCR(QObject *parent = nullptr);
    ~LecteurOCR() override;

    void lire(const QString &cheminImage);        // resultat : signal texteLu ou erreur
    bool enCours() const;

    static bool estImage(const QString &chemin);  // .png .jpg .jpeg .bmp .gif .tif

signals:
    void texteLu(const QString &texte);
    void erreur(const QString &message);

private:
    void termine(int code, QProcess::ExitStatus statut);

    QProcess *m_process = nullptr;
};


// #############################################################################
//  METIER 3 : ETIQUETTE D'EXPEDITION + CODE-BARRES
// #############################################################################
//  Etiquette a coller sur le colis (10 x 15 cm) : client, adresse, livreur, date,
//  produits, total, paiement et code-barres du numero (Code 128). Impression ou PDF.
class EtiquetteCommande : public QDialog
{
    Q_OBJECT

public:
    EtiquetteCommande(const QString &idCommande, QWidget *parent = nullptr);
    bool estValide() const { return m_valide; }     // false si la commande n'existe plus

    // motif du code-barres Code 128 (jeu B) : suite de '1' (barre) et '0' (espace)
    static QString codeBarres128(const QString &texte);
    // dessine l'etiquette dans la zone (ecran, imprimante ou PDF)
    static void dessiner(QPainter &p, const QRectF &zone, const Commande &c);

private:
    void imprimer();
    void enregistrerPdf();

    Commande m_commande;
    bool m_valide = false;
};


// #############################################################################
//  METIER 4 : NOTIFICATIONS WINDOWS
// #############################################################################
//  Icone dans la zone de notification (a cote de l'horloge) qui previent :
//    - produits en rupture ou en stock faible (table PRODUIT)
//    - livraisons en retard (date prevue depassee, pas encore livree)
//    - commandes en preparation qui attendent depuis plus de 2 jours
//  Verification au demarrage puis toutes les 5 minutes.
class NotificationsCommandes : public QObject
{
    Q_OBJECT

public:
    explicit NotificationsCommandes(QWidget *fenetre);

    void verifier(bool afficherSiRien = false);   // true = verification demandee : on montre tout
    // juste apres l'enregistrement d'une commande : stock des produits de cette commande
    void verifierStockCommande(const QString &idCommande, const QSet<int> &idsProduits);
    void prevenirFermeture();                     // message « l'application reste ouverte ici »
    void notifier(const QString &titre, const QString &message,
                  QSystemTrayIcon::MessageIcon icone = QSystemTrayIcon::Information);
    bool disponible() const { return m_tray != nullptr; }

private:
    void afficherFenetre();

    static const int SEUIL_STOCK_FAIBLE = 2;      // paquets : en dessous (ou egal) -> « stock faible »

    QWidget *m_fenetre;
    QSystemTrayIcon *m_tray = nullptr;
    QTimer *m_timer = nullptr;
    Commande Ctmp;
    QSet<QString> m_dejaSignales;                 // pour ne pas repeter la meme alerte
    bool m_fermetureSignalee = false;
};


// #############################################################################
//  METIER 5 : E-MAIL AU CLIENT QUAND LA LIVRAISON EST PLANIFIEE
// #############################################################################
//  A l'enregistrement d'une commande (ou si la date, le livreur, l'adresse ou les
//  produits changent), le client recoit un e-mail (colonne EMAIL de CLIENTS) :
//  produits, date de livraison, livreur, adresse, total.
//  Envoi par le SMTP d'un compte Gmail (EXPEDITEUR + mot de passe d'application,
//  dans metierscommande.cpp) via PowerShell, sans bibliotheque a installer.
class MailLivraison : public QObject
{
    Q_OBJECT

public:
    explicit MailLivraison(QObject *parent = nullptr);
    ~MailLivraison() override;

    void envoyer(const Commande &c, bool modification = false, const QStringList &changements = {});
    static bool configure();                         // true si EXPEDITEUR et cle_mail.txt sont remplis

    // e-mail libre (devis, facture du module Produits) : même compte Gmail, même envoi en arrière-plan,
    // un PDF joint (facultatif). fini(true, "") si l'e-mail est parti, sinon fini(false, message).
    static void envoyerMessage(QObject *parent, const QString &destinataire, const QString &sujet,
                               const QString &html, const QString &pieceJointe, const QString &nomPieceJointe,
                               const QStringList &imagesInline,   // « cid|chemin.png » (icônes dans le HTML)
                               const std::function<void(bool ok, const QString &erreur)> &fini);

    static QString sujet(const Commande &c, bool modification);
    static QString corpsHtml(const Commande &c, bool modification, const QStringList &changements);
    static QString blocSuivi(const Commande &c);     // QR code + bouton « Suivre ma commande » + bon de commande

signals:
    void envoye(const QString &client, const QString &adresse);
    void erreur(const QString &message);

private:
    // compte Gmail d'envoi (valeurs dans metierscommande.cpp)
    static const QString EXPEDITEUR, NOM_EXPEDITEUR, SERVEUR_SMTP;   // mot de passe : fichier cle_mail.txt
    static const int PORT_SMTP;

    QProcess *m_process = nullptr;
};

// #############################################################################
//  Métier 6 : SMS au client (Tunisie SMS - API Rest JSON, compte MyStudents)
// #############################################################################
//  A l'enregistrement d'une commande et à chaque changement de statut (expédiée,
//  livrée, annulée), le client reçoit un SMS au numéro de la colonne TEL de CLIENTS.
//  Envoi : POST https://mystudents.tunisiesms.tn/api/sms (JSON, autorisation Bearer)
//      {"type":"55","sender":"...","sms":[{"mobile":"216XXXXXXXX","sms":"texte"}]}
//  Réponse : [{"mobile":"...","status":200,"message_id":...}]  (200 = Data OK)
//  La clé est dans cle_sms.txt (hors GitHub) ; SENDER en haut de la partie SMS de commande.cpp.

class QNetworkAccessManager;
class QNetworkRequest;

class SmsCommande : public QObject
{
    Q_OBJECT

public:
    explicit SmsCommande(QObject *parent = nullptr);

    // evenement : "ajout", "modification", "En cours", "Livrée", "Annulée"
    void envoyer(const Commande &c, const QString &evenement);
    // SMS libre a un client (ex. message libre)
    void envoyerTexte(const QString &idClient, const QString &nomClient, const QString &texte,
                      const QString &evenement);
    static bool configure();                          // true si la clé et SENDER sont remplis
    static QString cleApi();                          // clé lue dans cle_sms.txt
    static QString texte(const Commande &c, const QString &evenement);
    static QString numeroInternational(const QString &tel);   // 22 123 456 -> 21622123456 ("" si invalide)
    static QString messageStatut(int status);         // codes de l'API (400, 401, 402...)

signals:
    void envoye(const QString &client, const QString &mobile);
    void erreur(const QString &message);

private:
    // compte Tunisie SMS (valeurs dans commande.cpp, partie SMS)
    static const QString URL_API, SENDER;
    QNetworkAccessManager *m_reseau = nullptr;
    void poster(const QNetworkRequest &requete, const QByteArray &json, const QString &client,
                const QString &mobile, int essai);   // réessaie 3 fois si le réseau ne répond pas
};





// =============================================================================
//  CENTRE DE NOTIFICATIONS de l'application (cloche de la barre du haut)
// =============================================================================
//  Toutes les notifications viennent de la base Oracle : le centre relit les tables
//  régulièrement et compare avec ce qu'il a vu la dernière fois.
//
//  Événements (une seule fois) :
//    - nouvelle commande, commande qui change de statut
//    - nouveau client, nouveau fournisseur, nouveau produit, nouvel équipement
//    - livraison d'un fournisseur : le stock d'un produit augmente
//  Situations (tant qu'elles durent) :
//    - commandes : en retard, à livrer aujourd'hui / demain, à expédier, impayées
//    - stock : produit en rupture ou presque épuisé
//    - équipement en panne, maintenance en retard ou dans moins de 7 jours
//    - article très demandé : il faut lancer la production (affecter un employé)
//
//  Le badge de la cloche compte les notifications pas encore vues : il disparaît quand on
//  ouvre la liste puis qu'on la ferme. Les notifications restent dans la liste ; « × » en retire
//  une (une situation retirée ne revient pas tant qu'elle dure).
//  Tout est gardé dans notifications.json (dossier des données de l'application).
// =============================================================================

struct NotificationApp
{
    QString cle;          // identifiant unique (évite les doublons)
    QString categorie;    // commande, client, produit, fournisseur, livraison, stock, equipement, vente, production
    QString titre;
    QString message;
    QString module;       // module à ouvrir au clic : commandes, clients, produits, fournisseurs, equipements, production
    QString cible;        // identifiant de l'élément (ex : CMD-004, id du produit)
    QDateTime date;
    bool situation = false;   // true = situation (disparaît seule quand elle est réglée)
    bool vue = false;         // false = nouvelle (comptée dans le badge de la cloche)
};

class CentreNotifications : public QObject
{
    Q_OBJECT

public:
    explicit CentreNotifications(QObject *parent = nullptr);

    void verifier();                                   // relit la base et ajoute les nouvelles notifications
    const QList<NotificationApp> &liste() const { return m_liste; }   // plus récentes d'abord
    int nombre() const { return m_liste.size(); }
    int nombreNonVues() const;                         // badge de la cloche
    void toutMarquerVu();                              // la liste a été ouverte puis fermée
    void retirer(const QString &cle);                  // clic sur la notification
    void toutRetirer();
    void ajouter(const NotificationApp &n);            // événement venant de l'application

    // apparence d'une catégorie : fond et couleur de la pastille, icône
    static void style(const QString &categorie, QString &fond, QString &couleur, QString &icone);
    static QString depuis(const QDateTime &date);      // « à l'instant », « il y a 5 min », « hier »...

    static const int SEUIL_STOCK_FAIBLE = 2;           // paquets
    static const int SEUIL_TRES_DEMANDE = 3;           // paquets vendus en 30 jours
    static const int SEUIL_JOURS_RUPTURE = 14;         // prévision : rupture dans 14 jours ou moins

signals:
    void nouvelles(const QList<NotificationApp> &notifications);   // pour les notifications Windows
    void changee();                                                  // la liste a changé (badge)

private:
    void charger();
    void sauver() const;
    QString chemin() const;

    QList<NotificationApp> m_liste;
    QSet<QString> m_retirees;               // situations retirées par l'utilisateur
    QHash<QString, QString> m_instantane;   // dernier état lu : "cmd:CMD-001" -> statut, "prd:3" -> stock...
};


// Position GPS de l'adresse de livraison ("lat,lon", colonne COMMANDE.GPS_LIVRAISON) : commande/livraisons.cpp
QString gpsLivraison(const QString &idCommande);
bool enregistrerGpsLivraison(const QString &idCommande, const QString &gps);


// mot de passe d'application Gmail du compte d'envoi (fichier cle_mail.txt, hors du code)
QString motDePasseMail();

#endif // COMMANDE_H

#endif // FUSION_COMMANDE_H_DARSAN3A
