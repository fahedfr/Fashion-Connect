// MODULES ACCUEIL + PRODUIT + COMMANDE (un dossier par module) - Dar el san3aa : version autonome (style liquide)
#ifndef FUSION_DARSAN3A_H_DARSAN3A
#define FUSION_DARSAN3A_H_DARSAN3A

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

#define DARSAN_MODULES "accueil produit commande"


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

#endif // FUSION_DARSAN3A_H_DARSAN3A
