#ifndef POINTAGERFID_H
#define POINTAGERFID_H

// =============================================================================
//  Pointage RFID (Arduino) : partie MÉTIER
//
//  Montage Arduino : lecteur RC522 (IN) + écran LCD 16x2 et LED (OUT)
//  (sketch : arduino/Pointage_RFID/Pointage_RFID.ino).
//
//  L'employé passe son badge devant le lecteur. L'Arduino envoie une ligne :
//      UID:A34F129B
//  L'application cherche l'employé lié à ce badge (colonne EMPLOYE.RFID_UID)
//  et enregistre sa présence du jour (colonnes déjà utilisées par le module Employés) :
//      1er passage de la journée -> arrivée  (STATUT_PRESENCE = PRESENT, HEURE_ARRIVEE)
//      passage suivant           -> départ   (HEURE_DEPART)
//  Réponse envoyée à l'Arduino (affichée sur le LCD) :
//      OK;Prénom Nom     arrivée         BYE;Prénom Nom   départ
//      DEJA;Prénom Nom   déjà pointé     NO               badge inconnu      ERR  erreur base
//
//  Au démarrage, l'Arduino écrit RFID:PRET : c'est ainsi que l'application le
//  distingue de l'Arduino de la balance (classe EntreeStock) quand les deux sont branchés.
//  La colonne RFID_UID est ajoutée toute seule dans EMPLOYE si elle manque (toujours 8 tables).
// =============================================================================

#include <QObject>
#include <QStringList>
#include <QByteArray>
#include <QDateTime>

class QSerialPort;
class QTimer;

class PointageRfid : public QObject
{
    Q_OBJECT

public:
    // Résultat d'un passage de badge
    struct Passage {
        QDateTime date;
        QString uid;                     // "A34F129B"
        int idEmploye = 0;               // 0 = badge inconnu
        QString nomEmploye;              // "Prénom Nom"
        QString type;                    // ARRIVEE, DEPART, DEJA, INCONNU, ERREUR
        QString heure;                   // "08:12"
        QString message;                 // texte lisible (journal, notification)
    };

    // Un employé et son badge (fenêtre d'association)
    struct Badge {
        int idEmploye = 0;
        QString nomEmploye;
        QString uid;                     // vide = aucun badge
    };

    explicit PointageRfid(QObject *parent = nullptr);
    ~PointageRfid();

    // ---------- Liaison série ----------
    static QStringList portsDisponibles();           // "COM3 (Arduino Uno)"...
    void connecter(const QString &port = QString());  // port vide = recherche du lecteur sur chaque Arduino
    void deconnecter();
    bool estConnecte() const;                         // port ouvert ET lecteur reconnu (RFID:PRET)
    bool enRecherche() const { return m_enRecherche; }
    QString port() const;
    QString derniereErreur() const { return m_erreur; }
    static bool portReserve(const QString &nomPort);  // port pris (ou en cours d'essai) par le lecteur RFID

    // ---------- Base Oracle ----------
    static bool preparerBase(QString *erreur = nullptr);   // ajoute EMPLOYE.RFID_UID
    static QList<Badge> badges();                          // tous les employés et leur badge
    static bool associer(int idEmploye, const QString &uid, QString *erreur = nullptr);   // uid vide = retirer

    // Traite un passage de badge (appelé pour chaque ligne UID: reçue, ou pour un essai sans Arduino)
    Passage traiterBadge(const QString &uid);

    QString dernierUid() const { return m_dernierUid; }
    const QList<Passage> &journal() const { return m_journal; }   // derniers passages, plus récents d'abord

signals:
    void badgeTraite(const PointageRfid::Passage &passage);
    void etatChange(bool connecte, const QString &texte);
    void rechercheTerminee(bool trouve);               // fin de la recherche automatique du lecteur
    void ligneRecue(const QString &ligne);             // tout ce que l'Arduino écrit (débogage)

private slots:
    void lire();

private:
    void essayerSuivant();
    void finRecherche(bool trouve, const QString &texte);
    void envoyer(const QString &ligne);
    static QString texteLcd(const QString &texte);     // sans accents, 16 caractères max

    QSerialPort *m_port = nullptr;
    QTimer *m_delai = nullptr;                         // délai pour reconnaître le lecteur
    QByteArray m_tampon;
    QString m_erreur;
    QStringList m_candidats;                           // ports encore à essayer
    bool m_enRecherche = false;
    bool m_reconnu = false;
    int m_essai = 0;                                   // numéro de l'essai en cours
    QString m_dernierUid;
    QList<Passage> m_journal;

    static QStringList s_portsReserves;
};

#endif // POINTAGERFID_H
