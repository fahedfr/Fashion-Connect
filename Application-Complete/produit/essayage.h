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
//      Les photos des articles sont recolorées par l'IA « autres couleurs » si une autre couleur est choisie.
//      c) si le dossier « darsan3a_essayage_ia » est installé sur ce PC (moteur.py), la même IA FASHN tourne sur la
//         carte graphique : aucun quota, aucun Internet, photo agrandie et recadrée (MoteurLocal). Sinon : a, b.
//   3) Économie : chaque photo est gardée en cache (même corps + même tenue + même vue = aucune
//      nouvelle requête). Les photos VALIDÉES par l'utilisateur sont gardées à part pour le marketing.
//   4) Fiabilité : aucune IA d'essayage n'est sûre à 100 % ; la photo n'est utilisée qu'après
//      validation humaine (« Valider » / « Refaire »).
//
//  La partie graphique (fenêtre, studio photo, collection) est dans essayageinterface.h / .cpp.
// =============================================================================

#include "produit.h"

#include <QColor>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

#include <functional>
#include <QHash>
#include <QJsonObject>

class ClientGradio;
class QProcess;
class QTimer;
class QNetworkAccessManager;
class QNetworkReply;

class Essayage
{
public:
    // Où l'article se porte sur le corps (et quelle pièce de la tenue il remplace)
    enum class Zone { Haut, Bas, Short, Jupe, Robe, Longue, Dessus, Ensemble };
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
    static int graine(const Morphologie &m, Vue vue);
    // Retire le visage : la photo est recadrée sous le menton (visage détecté par le module Visage)
    static QImage sansVisage(const QImage &photo);

    // Mannequin : une autre graine après « Refaire » sur le corps seul (gardée pour ce corps et cette vue)
    static int decalageMannequin(const Morphologie &m, Vue vue);
    static void changerMannequin(const Morphologie &m, Vue vue);
    static QString cleMannequin(const Morphologie &m, Vue vue);   // photo du mannequin en cache
    static QString consigneMannequin(const Morphologie &m, Vue vue);   // pour FLUX.1 schnell

    // Réglages (gardés par Windows pour l'utilisateur, jamais dans le code ni sur GitHub)
    static QString jeton();                   // jeton Hugging Face (gratuit, facultatif)
    static void setJeton(const QString &jeton);
};

// ---------- IA installée sur ce PC : moteur.py, lancé une seule fois, une ligne JSON par demande ----------
class MoteurLocal : public QObject
{
    Q_OBJECT
public:
    static MoteurLocal &instance();
    static QString dossier();      // dossier d'installation ("" : IA absente de ce PC)
    static bool disponible();      // installée, et pas en panne depuis l'ouverture de l'application
    static QString mannequin(const QString &genre, Essayage::Vue vue);   // photo de base ("" : à créer)
    static bool enregistrerMannequin(const QString &genre, Essayage::Vue vue, const QImage &photo);
    void preparer();               // charge l'IA en avance (une dizaine de secondes)
    bool pret() const { return m_pret; }
    // fin(photo recadrée, photo entière pour l'article suivant, erreur) ; suivi(pourcentage)
    using Fin = std::function<void(const QImage &, const QImage &, const QString &)>;
    void demander(QJsonObject demande, const QImage &mannequin, const QImage &article,
                  const std::function<void(int)> &suivi, const Fin &fin);
    void annuler();                // la demande en cours est abandonnée
    static bool tourDisponible();  // modèle 3D installé
    // Vue 3D : images prises tout autour de la tenue, écrites dans « dossier » ; fin(erreur, vide si c'est bon)
    void demanderTour(const QImage &face, const QImage &dos, const QString &dossier, int graine,
                      const std::function<void(int)> &suivi, const std::function<void(const QString &)> &fin);

private:
    explicit MoteurLocal(QObject *parent);
    void lire();
    void panne(const QString &message);
    struct Attente { std::function<void(int)> suivi; Fin fin; QString base; };
    QProcess *m_programme = nullptr;
    QTimer *m_repos = nullptr;     // l'IA est fermée après 4 minutes sans demande (elle occupe la carte graphique)
    QHash<int, Attente> m_attentes;
    bool m_pret = false;
    int m_numero = 0;
};

// ---------- Appel de l'IA (une requête HTTPS, réponse asynchrone) ----------
class GenerateurEssayage : public QObject
{
    Q_OBJECT
public:
    explicit GenerateurEssayage(QObject *parent = nullptr);
    // Lance la génération ; une génération en cours est annulée (la dernière demande gagne).
    // Chaque article est posé sur la photo précédente (cache par étape : rien n'est refait).
    // zones : zone du corps de chaque référence (haut, bas, robe...) ; refaire : la dernière étape est
    // recalculée avec une autre graine (le mannequin et les étapes précédentes sont gardés)
    void generer(const QString &cle, const QList<QImage> &references,
                 const QList<Essayage::Zone> &zones, const Essayage::Morphologie &corps, Essayage::Vue vue,
                 const QStringList &clesEtapes, bool refaire = false);
    void tour3d(const QString &dossier, const QImage &face, const QImage &dos, int graine);   // vue 3D (IA de ce PC)
    void annuler();
    bool enCours() const;

signals:
    void termine(const QString &cle, const QImage &image);
    void echec(const QString &cle, const QString &message);
    void tourPret(const QString &dossier);
    void progression(const QString &cle, int fait, int total);   // article n sur total
    void avancement(const QString &cle, const QString &texte);   // texte affiché pendant le calcul

private:
    // IA gratuites (Hugging Face) : mannequin puis un article après l'autre, avec IA de secours
    void genererGratuit(const QString &cle, const QList<QImage> &references, const QList<Essayage::Zone> &zones,
                        const Essayage::Morphologie &corps, Essayage::Vue vue, const QStringList &clesEtapes,
                        bool refaire);
    void etapeGratuite(const QString &cle, const QList<QImage> &references, const QList<Essayage::Zone> &zones,
                       const Essayage::Morphologie &corps, Essayage::Vue vue, const QStringList &clesEtapes,
                       int etape, const QImage &precedente, int essai, int graine, const QStringList &erreurs);
    // IA de ce PC : etape = article à poser (-1 : seulement la photo finale du corps ou de la dernière étape)
    void etapeLocale(const QString &cle, const QList<QImage> &references, const QList<Essayage::Zone> &zones,
                     const Essayage::Morphologie &corps, Essayage::Vue vue, const QStringList &clesEtapes, int etape,
                     const QImage &precedente, int graine);
    QNetworkAccessManager *m_reseau = nullptr;
    ClientGradio *m_gradio = nullptr;
    bool m_local = false;   // calcul en cours sur ce PC
    int m_tour = 0;   // numéro de la demande (une réponse d'une ancienne demande est ignorée)
};

#endif // ESSAYAGE_H
