#ifndef COMMANDE_H
#define COMMANDE_H

#include "produit.h"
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
#include <QImage>
#include <QPair>
#include <QByteArray>

// MODULE COMMANDE : classe Commande, métiers avancés, centre de notifications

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

// Ce que la liste des livraisons ajoute à une commande
struct LivraisonPrevue
{
    QDate date;
    QString gps;                       // « lat,lon » (vide : adresse pas encore placée sur la carte)
    int idLivreur = 0;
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
    double credit = 0.0;               // commandes « A credit » (colonne CLIENTS.CREDIT)
    double attente = 0.0;              // commandes « En attente » : pas encore payees non plus
    double du() const { return credit + attente; }              // tout ce que le client doit
    double disponible() const { return plafond - du(); }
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

    // Export Excel / PDF et statistiques
    static QSqlQueryModel *listerPourExport(QString statut);  // statut vide = toutes les commandes
    static QMap<QString, int> statistiquesParStatut();        // statut -> nombre de commandes

    // Metiers avances (commande.cpp)
    static QString emailClient(QString idClient);             // table CLIENTS, colonne EMAIL (e-mail)
    static QString telephoneClient(QString idClient);         // table CLIENTS, colonne TEL
    static QHash<QString, LivraisonPrevue> livraisonsPrevues();     // onglet Livraisons : toutes en une requête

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
    static double impactDu(const QString &paiement, const QString &statut, double montant);   // A credit OU En attente
    static QString sqlAttente(const QString &colonneClient);   // sous-requete : total TTC « En attente » d'un client
    QString verifierCredit(const Commande *ancienne = nullptr) const;   // "" si le plafond est respecte
    bool encaisser(QString *erreur = nullptr);       // reglement : En attente / A credit -> Paye

    // 2) Fidelite : niveau du client et remise automatique
    static FideliteClient fideliteClient(const QString &idClient, const QDate &date = QDate::currentDate());
    static FideliteClient fidelitePour(int commandesLivrees, double totalAchats);   // même règle, sans requête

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
class ServeurSuivi
{
public:
    static ServeurSuivi &instance();
    bool demarrer(quint16 port = 8088);
    bool actif() const { return m_serveur != nullptr; }
    QString adresse() const { return m_ip; }
    QString lien(const QString &idCommande) const;     // "" si le serveur ne tourne pas
    QString lienPaiement(const QString &idCommande) const;   // page « Glisser pour payer », /p/CMD-001/<jeton>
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
    static QString annoncerPaiement(const QString &idCommande, const QByteArray &json);   // "" si OK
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
    void attendreAdresse(QProcess *tunnel, const QString &url, int essai);   // adresse visible dans le DNS
    QString m_urlPublique;                     // https://... sans « / » final ("" = réseau local seulement)
    bool m_tunnelLance = false;                // cloudflared en route
};

//  QR CODE (norme ISO 18004) ecrit pour le module, sans bibliotheque (PARTIE 6 de commande.cpp)
//  mode octets (UTF-8), correction niveau M, versions 1 a 10 (jusqu'a 213 octets)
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

//  IDENTITÉ LÉGALE DE L'ENTREPRISE  (À REMPLIR avec les vraies informations)
//  Obligatoire sur les documents commerciaux en Tunisie : raison sociale + forme juridique,
//  adresse du siège, matricule fiscal (MF), identifiant RNE (Registre National des Entreprises).
//  Imprimée sur le bon de commande, le bon de livraison, la facture et la page de suivi.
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
double resteDuCmd(const Commande &c);               // total TTC moins les avoirs déjà faits sur la facture

// ---- PAIEMENT, FACTURE, LIVREUR, CLIENT (commande.cpp, dernière partie) ----
// mode de règlement : « Espèces », « Chèque · n° … · banque », « Virement … », « Traite … »
QString modePaiementCommande(const QString &idCommande);
bool enregistrerModePaiement(const QString &idCommande, const QString &mode);
QStringList modesPaiement();
QString paiementAnnonce(const QString &idCommande);   // moyen choisi par le client sur la page de paiement ("" = aucun)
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
QString genererBonDeCommandePdf(const Commande &c, const QString &chemin = QString());   // chemin du PDF ("" si echec)
QString genererImageQr(const Commande &c);                                           // PNG du QR (pour l'e-mail)
void bonDeCommandePdf(QWidget *parent, const Commande &c);                      // « Enregistrer sous » + ouvrir

class QPainter;
class QTimer;

//  METIERS AVANCES du module Gestion des commandes
//   1) saisie a la voix   2) OCR d'un bon   3) etiquette + code-barres
//   4) notifications Windows   5) e-mail au client
//
//  Les produits viennent de la table PRODUIT (classe Produit),
//  les clients de la table CLIENTS : aucune requete SQL ici, uniquement des
//  appels aux methodes de la classe Commande / Produit.
//  Les metiers sont branches dans la fenetre principale (commande.cpp).

//  METIER 1 : SAISIE DE LA COMMANDE A LA VOIX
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
    void pret();                                  // le micro est ouvert : on peut parler
    void texteReconnu(const QString &texte);
    void erreur(const QString &message);

private:
    void termine(int code, QProcess::ExitStatus statut);

    QProcess *m_process = nullptr;
    QByteArray m_sortie;                          // ce que l'écoute a écrit
};

//  METIER 2 : COMMANDE A PARTIR D'UNE IMAGE (OCR)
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

//  METIER 3 : ETIQUETTE D'EXPEDITION + CODE-BARRES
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

//  METIER 4 : NOTIFICATIONS WINDOWS
//  Icône à côté de l'horloge : les alertes de la cloche s'affichent aussi en notification Windows.
class NotificationsCommandes : public QObject
{
    Q_OBJECT

public:
    explicit NotificationsCommandes(QWidget *fenetre);

    void notifier(const QString &titre, const QString &message,
                  QSystemTrayIcon::MessageIcon icone = QSystemTrayIcon::Information);
    bool disponible() const { return m_tray != nullptr; }

signals:
    void verificationDemandee();                  // menu « Vérifier maintenant »

private:
    void afficherFenetre();

    QWidget *m_fenetre;
    QSystemTrayIcon *m_tray = nullptr;
};

//  METIER 5 : E-MAIL AU CLIENT QUAND LA LIVRAISON EST PLANIFIEE
//  A l'enregistrement d'une commande (ou si la date, le livreur, l'adresse ou les
//  produits changent), le client recoit un e-mail (colonne EMAIL de CLIENTS) :
//  produits, date de livraison, livreur, adresse, total.
//  Envoi par le SMTP d'un compte Gmail (EXPEDITEUR + mot de passe d'application,
//  dans metierscommande.cpp) via PowerShell, sans bibliotheque a installer.
QString corpsMailLivreur(const Commande &c, const QString &prenom, int idLivreur, bool anime);   // e-mail du livreur
QString corpsMailPlafond(const QString &contact, double montant, double dette, double plafond);   // e-mail « plafond de crédit dépassé »

class MailLivraison : public QObject
{
    Q_OBJECT

public:
    explicit MailLivraison(QObject *parent = nullptr);
    ~MailLivraison() override;

    void envoyer(const Commande &c, bool modification = false, const QStringList &changements = {});
    void expedier(const Commande &c, bool modification, const QStringList &changements,
                  const QString &animation, const QString &gif);   // après la fabrication du reçu animé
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

//  Métier 6 : SMS au client (Tunisie SMS - API Rest JSON, compte MyStudents)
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

//  CENTRE DE NOTIFICATIONS de l'application (cloche de la barre du haut)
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
    void sauver();
    QString chemin() const;
    QByteArray m_dernierFichier;            // contenu déjà écrit : le fichier n'est réécrit que s'il change

    QList<NotificationApp> m_liste;
    QSet<QString> m_retirees;               // situations retirées par l'utilisateur
    QHash<QString, QString> m_instantane;   // dernier état lu : "cmd:CMD-001" -> statut, "prd:3" -> stock...
};

// Position GPS de l'adresse de livraison ("lat,lon", colonne COMMANDE.GPS_LIVRAISON) : commande/livraisons.cpp
QString gpsLivraison(const QString &idCommande);
bool enregistrerGpsLivraison(const QString &idCommande, const QString &gps);

// mot de passe d'application Gmail du compte d'envoi (fichier cle_mail.txt, hors du code)
QString motDePasseMail();

//  REÇU ANIMÉ des e-mails de paiement
//    la carte glisse dans le terminal -> traitement -> coche -> le reçu s'imprime et s'enroule.
//    Un e-mail n'exécute aucun script : l'animation est une image GIF, dessinée pour CHAQUE client
//    (son nom, sa commande, ses articles, son total), puis affichée dans l'e-mail (« cid:recu »).

class QObject;
class Commande;

struct DonneesRecu
{
    QString client, commande, facture;      // facture vide = pas encore de facture
    QString paiement;                       // « Payé », « À crédit », « En attente »
    QString mode;                           // « Espèces », « Chèque »... (vide = inconnu)
    double total = 0;                       // net à payer TTC
    QDate date;
    QList<QPair<QString, QString>> lignes;  // « Robe × 2 », « 240,000 »
    bool paye() const { return paiement == QStringLiteral("Payé"); }
};

namespace RecuAnime {

constexpr int LARGEUR = 480, HAUTEUR = 600;

bool ecrireGif(const DonneesRecu &d, const QString &chemin);
// Fabrique le GIF en arrière-plan (la fenêtre ne se fige pas), puis appelle « pret » avec son chemin ("" = échec)
void preparer(QObject *parent, const DonneesRecu &d, const std::function<void(const QString &)> &pret);
// <img cid:recu> avec le texte de remplacement ; lien : page « Glisser pour payer » (bouton sous l'image)
QString baliseHtml(const DonneesRecu &d, const QString &lien = QString());

// ---- e-mail du LIVREUR : le camion part de l'atelier et arrive chez le client (« cid:trajet ») ----
struct Trajet { QString commande, client, adresse, montant; bool aEncaisser = true; };
constexpr int HAUTEUR_TRAJET = 300;
bool ecrireGifTrajet(const Trajet &d, const QString &chemin);
void preparerTrajet(QObject *parent, const Trajet &d, const std::function<void(const QString &)> &pret);

} // namespace RecuAnime

DonneesRecu donneesRecu(const Commande &c);                      // commande.cpp : lit la commande enregistrée

//  PAGE « GLISSER POUR PAYER » : ouverte sur le téléphone du client par le bouton de l'e-mail
//    /p/CMD-001/<jeton>  ->  il choisit son moyen de paiement, glisse le bouton, son reçu s'imprime.
//    L'application n'encaisse PAS d'argent en ligne : le choix est transmis à la boutique, qui encaisse
//    puis passe la commande à « Payé ». Aucun numéro de carte n'est demandé.

namespace PagePaiement {
QString polices(const QString &texte, const QString &titre);       // CSS : polices de l'application, dans la page
QString signature(const QString &lien);                            // bouton animé : cachet et signature du client
QStringList modes();                                               // moyens proposés au client
// annonce : moyen déjà choisi par le client ("" = pas encore)
QString html(const DonneesRecu &d, const QString &adresse, const QString &annonce, double seuilEspeces);
// ---- pages du LIVREUR (même style) ----
QString entete(const QString &titre, const QString &sousTitre);    // bandeau, zellige, polices ; à finir par « </main></body></html> »
// remise du colis : encaissement, nom de la personne, signature. modePrevu : moyen annoncé par le client
QString livraison(const DonneesRecu &d, const QString &adresse, const QString &retour, const QStringList &modes,
                  const QString &modePrevu, double seuilEspeces);
// vérifie la réponse du client ; "" + texte à enregistrer (« Chèque · 123 BIAT ») si OK, sinon le message
QString lireChoix(const QByteArray &json, double total, double seuilEspeces, QString *choix);
}

// Aides de commande.cpp utilisées aussi par commandeinterface.cpp
QPixmap vignetteCmd(const QString &image, int taille);
struct FeuilleExcel
{
    QString nom;
    QStringList entetes;
    QList<int> largeurs;
    QList<QVariantList> lignes;     // QString, double (montant), int (nombre) ou QDate
    bool parMois = false;           // feuille « Commandes par mois » : total = SUM(B) et SUM(C)
};
FeuilleExcel feuilleCommandes(const QString &nom, const QString &statut);
QString dtCmd(double v);
inline constexpr double SEUIL_ESPECES_CMD = 5000.0;   // espèces : au-delà, identité du payeur obligatoire
DonneesRecu donneesRecu(const Commande &c);
QString texteModePaiement(const QString &mode, const QString &reference, const QString &identite);
QString nomEmploye(int idEmploye);
bool changerLivreur(const QString &idCommande, int idEmploye, const QString &nom, QString *erreur);
RecuAnime::Trajet trajetLivreur(const Commande &c);
bool executerCmd(const QString &sql);
bool existeCmd(const QString &sqlCompte);
double dejaAvoirHt(const QString &idCommande);
QMap<int, int> dejaRendus(const QString &idCommande);
QString nouveauNumeroAvoir();

#endif // COMMANDE_H
