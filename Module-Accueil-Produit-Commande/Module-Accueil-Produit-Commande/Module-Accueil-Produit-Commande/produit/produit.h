// MODULES ACCUEIL + PRODUIT + COMMANDE (un dossier par module) - Dar el san3aa : version autonome (style liquide)
#ifndef FUSION_PRODUIT_PRODUIT_H_DARSAN3A
#define FUSION_PRODUIT_PRODUIT_H_DARSAN3A
#include "darsan3a.h"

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

#endif // FUSION_PRODUIT_PRODUIT_H_DARSAN3A
