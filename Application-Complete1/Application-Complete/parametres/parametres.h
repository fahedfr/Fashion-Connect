#ifndef PARAMETRES_H
#define PARAMETRES_H

#include <QColor>
#include <QDate>
#include <QPixmap>
#include <QString>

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
    static void appliquerTheme();                 // l'application s'affiche : clair ou sombre selon l'utilisateur
    static void themeConnexion();                 // page de connexion : toujours claire
    static QString utilisateur();                 // login de la session ouverte ("" avant la connexion)

    // Chaque changement est appliqué tout de suite et enregistré pour cet utilisateur
    static bool arabe();
    static int langue();                 // Langue::Code : Francais, Arabe ou Anglais
    static void setLangue(int code);
    static bool sons();
    static void setSons(bool actifs);
    static bool sombre();
    static void setSombre(bool sombre);

    static ProfilUtilisateur profil(const QString &login);   // lecture dans EMPLOYE

    // Taille de toute l'application (zoom), gardée pour CET ordinateur (pas pour l'utilisateur) :
    // chaque portable a son écran. Appliquée dans main.cpp avant la première fenêtre, puis
    // changée en direct depuis « Mon profil > Affichage ».
    static constexpr double ZOOM_MIN = 0.70, ZOOM_MAX = 1.75;
    static double zoom();                // 1.0 = taille normale
    static void setZoom(double facteur); // garde le réglage
    static void appliquerZoomAuDemarrage();   // main.cpp, juste après QApplication
    static double zoomMinimum();         // le plus petit zoom (70 %)
    static void appliquerZoom();         // en direct : toutes les fenêtres changent de taille
    static double &zoomApplique();       // facteur en service en ce moment
    static double zoomMaximum();         // v50 : le plus grand qui laisse la fenêtre entière dans l'écran
    static void zoomPas(int sens);       // v50 : +1 / -1 (5 %), 0 = taille normale (Ctrl + / - / 0)
    static void installerRaccourcisZoom(QWidget *fenetre);   // v50 : Ctrl + / - / 0 et Ctrl + molette

private:
    static void enregistrer(const QString &cle, const QVariant &valeur);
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

    // conversions (identiques en mode clair)
    static QString style(const QString &feuilleDeStyle);
    static QString html(const QString &texteHtml);
    static QColor fond(const QColor &c);          // fond clair -> fond foncé (les couleurs vives restent)
    static QColor texte(const QColor &c);         // texte foncé -> texte clair
    static QColor bordure(const QColor &c);
    static void barreTitre(QWidget *fenetre);     // Windows : barre de titre claire ou sombre
};

//  Module Paramètres : DROITS D'ACCÈS selon le poste de l'employé connecté (EMPLOYE.POSTE)
//
//                 Accueil  Employés   Produits  Commandes    Clients   Fournisseurs  Équipements
//  Administrateur  tout     tout       tout      tout         tout      tout          tout
//  Vendeur          -       planning   voir      modifier     modifier   -             -
//  Magasinier       -       planning   modifier   -            -        modifier       -
//  Couturier        -       planning   voir       -            -         -            voir + entretien
//  Livreur          -       planning    -        ses livraisons -        -             -
//  autre poste      -       planning   voir       -            -         -             -
//
//  Seul un administrateur supprime, voit les salaires et les chiffres (page Accueil).
//  Tout se règle dans le tableau de droits.cpp.

class QWidget;

namespace Droits {
enum Niveau { Aucun = 0, Voir = 1, Modifier = 2, Supprimer = 3 };

void ouvrirSession(const QString &login);   // à la connexion : lit le poste dans Oracle
bool sessionOuverte();
bool admin();
bool livreur();                             // ne voit que SES livraisons
int idEmploye();

// module : accueil employe produit commande client fournisseur equipement
bool peut(const QString &module, Niveau niveau);
// pareil, avec un message « Accès réservé » si c'est non
bool exiger(QWidget *parent, const QString &module, Niveau niveau);

bool saLivraison(const QString &idCommande);                             // livreur : la commande lui est affectée
bool notification(const QString &moduleNotif, const QString &cible);     // cette notification le concerne
}

#endif // PARAMETRES_H
