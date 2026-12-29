#ifndef ENTREESTOCK_H
#define ENTREESTOCK_H

// =============================================================================
//  Module Entrée en stock (Arduino) : partie MÉTIER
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

#endif // ENTREESTOCK_H
