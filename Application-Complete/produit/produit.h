#ifndef PRODUIT_H
#define PRODUIT_H

#include <QColor>
#include <QObject>
#include <QByteArray>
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
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QPointer>
#include <functional>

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
    void setStockDepart(int paquets) { m_stockDepart = paquets; }   // les ventes faites pendant la saisie restent comptées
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

    static QMap<QString, int> lireComposition(const QString &texte);   // "XS:2;S:4" (colonne TAILLE)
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

    static constexpr double TAUX_TVA = 0.19;         // TVA, taux normal
    static constexpr double TIMBRE_FISCAL = 1.000;   // DT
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
    int m_stockDepart = -1;         // stock lu dans la base avant la modification (-1 = inconnu)
    int m_idFournisseur = 0;
    QMap<QString, int> m_composition;
    QList<Couleur> m_autresCouleurs;
    QList<StockCouleur> m_stocks;   // stock de chaque couleur (vide = ancienne donnée sans STOCK_COULEURS)

    QString couleurPourBase() const;              // "Nom #RRGGBB" -> colonne COULEUR
    QString autresCouleursPourBase() const;       // "Gris #8C918A;Jaune #C2861E" -> colonne COULEURS_DISPO
    void lireAutresCouleurs(const QString &texte);
    QString stocksPourBase() const;               // -> colonne STOCK_COULEURS
    void reporterEcart(int ecart);                // écart de paquets réparti sur les couleurs
    void lireStocks(const QString &texte);        // colonne STOCK_COULEURS -> m_stocks (+ accord avec QUANTITE)
    void lireCouleurDeBase(const QString &texte); // colonne COULEUR -> nom + code
    void lireLigne(const QSqlQuery &q);           // remplit l'objet à partir d'un SELECT complet
    QString compositionPourBase() const;                          // composition -> colonne TAILLE
};

#ifdef AVEC_COMMANDE   // devis -> commande : seulement avec le module Commande
//  DEVIS (remplace la facture pro forma) : métier du devis, des ventes et de la fabrication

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

struct Vente;

//  Une ligne du devis : un produit dans UNE couleur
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

//  VENTE (onglet « Ventes » de la page Commandes) : un devis et / ou sa commande, avec les étapes
//    Devis -> (Fabriquer) -> Bon de commande -> Bon de livraison -> Facture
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

//  FABRICATION : ce qui manque dans le stock pour une commande (COMMANDE.A_FABRIQUER)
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
    static QString texte(const QString &idCommande);                                 // la liste telle qu'elle est en base (corbeille)
    static bool enregistrerTexte(const QString &idCommande, const QString &texte);
    static void preparerColonne(const QString &texte);                              // agrandit A_FABRIQUER si la liste est longue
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

//  Entrée en stock (Arduino) : partie MÉTIER
//
//  Montage Arduino : capteur de couleur TCS34725 (étiquette) + balance HX711
//  + lecteur MP3 DFPlayer (voix) + buzzer.
//
//  Smart box : l'ouvrière pose l'article dans la boîte ; couleur et poids sont lus en même temps.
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

    // ---------- Réglage du capteur et de la balance (gardé dans la mémoire de l'Arduino) ----------
    void capturer(const QString &couleur);    // ROUGE, BLEU... tenue devant le capteur ; BOITE = couleur à ignorer
    void calibrer(int grammes);               // zéro, puis objet de poids connu
    void remettreZero();                      // boîte vide : zéro du poids et couleur de fond
    void peser(bool active);                  // poids en direct, sans rien compter en stock
    void demanderReglages();                  // réponse : signal reglagesRecus

    // ---------- Base Oracle ----------
    static bool preparerBase(QString *erreur = nullptr);   // ajoute ETIQUETTE, POIDS_PIECE, PIECES_RECUES
    static QList<Etiquette> etiquettes();                  // les 4 couleurs et leur produit
    static bool lier(const QString &couleur, int idProduit, double poidsPiece, QString *erreur = nullptr);

    // Traite un dépôt (appelé pour chaque ligne ART: reçue, ou pour un essai sans Arduino)
    Depot traiterDepot(const QString &couleur, double poids);

    const QList<Depot> &journal() const { return m_journal; }   // derniers dépôts, plus récents d'abord

signals:
    void depotTraite(const EntreeStock::Depot &depot);
    void etatChange(bool connecte, const QString &texte);
    void ligneRecue(const QString &ligne);             // tout ce que l'Arduino écrit (débogage)
    void reglageTermine(const QString &quoi, bool ok, const QString &detail);   // quoi : ROUGE, BOITE, POIDS...
    void poserObjet(int grammes);                      // calibration : zéro fait, l'objet peut être posé
    void peseeRecue(const QString &valeur);            // "248" (g), "FIN" ou "MUETTE"
    void reglagesRecus(const QStringList &faits);      // ce qui est déjà réglé dans l'Arduino

private slots:
    void lire();

private:
    void envoyer(const QString &ligne);

    QSerialPort *m_port = nullptr;
    QByteArray m_tampon;
    QString m_erreur;
    QList<Depot> m_journal;
};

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

#endif // PRODUIT_H
