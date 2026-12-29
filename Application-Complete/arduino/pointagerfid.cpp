#include "pointagerfid.h"
#include "employe.h"

#include <QSerialPort>
#include <QSerialPortInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QSqlError>
#include <QVariant>
#include <QTimer>
#include <QTime>
#include <QDate>

QStringList PointageRfid::s_portsReserves;

static const int DELAI_RECONNAISSANCE = 4500;   // ms : l'Arduino redémarre à l'ouverture du port (~2 s)
static const int ECART_MIN_DEPART = 120;        // s : deux passages trop proches = un seul pointage

PointageRfid::PointageRfid(QObject *parent)
    : QObject(parent)
    , m_port(new QSerialPort(this))
    , m_delai(new QTimer(this))
{
    m_delai->setSingleShot(true);
    connect(m_port, &QSerialPort::readyRead, this, &PointageRfid::lire);
    connect(m_port, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError e) {
        if (e == QSerialPort::ResourceError) {      // câble USB débranché
            m_port->close();
            m_reconnu = false;
            s_portsReserves.clear();
            m_erreur = "Lecteur RFID débranché";
            emit etatChange(false, m_erreur);
        }
    });
    // Pas de RFID:PRET à temps : ce n'est pas le lecteur RFID, on essaie le port suivant
    connect(m_delai, &QTimer::timeout, this, [this]() {
        if (m_reconnu)
            return;
        m_port->close();
        s_portsReserves.removeAll(m_port->portName());
        essayerSuivant();
    });
}

PointageRfid::~PointageRfid()
{
    deconnecter();
}

// =============================================================================
//  Liaison série
// =============================================================================
static bool ressembleArduino(const QSerialPortInfo &info)
{
    const QString d = (info.description() + " " + info.manufacturer()).toLower();
    return info.vendorIdentifier() == 0x2341 || info.vendorIdentifier() == 0x2A03   // Arduino
           || info.vendorIdentifier() == 0x1A86                                       // CH340 (clones)
           || d.contains("arduino") || d.contains("ch340") || d.contains("usb-serial");
}

QStringList PointageRfid::portsDisponibles()
{
    QStringList ports;
    for (const QSerialPortInfo &info : QSerialPortInfo::availablePorts()) {
        QString texte = info.portName();
        if (!info.description().isEmpty())
            texte += " (" + info.description() + ")";
        ports << texte;
    }
    return ports;
}

bool PointageRfid::portReserve(const QString &nomPort)
{
    return s_portsReserves.contains(nomPort);
}

// Ouvre le port choisi, ou essaie chaque Arduino l'un après l'autre jusqu'à recevoir RFID:PRET.
// Pendant la recherche, les ports essayés sont réservés : la balance (EntreeStock) ne les prend pas.
void PointageRfid::connecter(const QString &port)
{
    deconnecter();
    m_candidats.clear();
    const QString nom = port.section(' ', 0, 0);      // "COM3 (Arduino Uno)" -> "COM3"
    if (!nom.isEmpty()) {
        m_candidats << nom;
    } else {
        const auto infos = QSerialPortInfo::availablePorts();
        for (const QSerialPortInfo &info : infos)
            if (ressembleArduino(info))
                m_candidats << info.portName();
        if (m_candidats.isEmpty() && infos.size() == 1)
            m_candidats << infos.first().portName();
    }
    m_enRecherche = true;
    s_portsReserves = m_candidats;
    essayerSuivant();
}

void PointageRfid::essayerSuivant()
{
    while (!m_candidats.isEmpty()) {
        const QString nom = m_candidats.takeFirst();
        m_port->setPortName(nom);
        m_port->setBaudRate(QSerialPort::Baud9600);
        m_port->setDataBits(QSerialPort::Data8);
        m_port->setParity(QSerialPort::NoParity);
        m_port->setStopBits(QSerialPort::OneStop);
        m_port->setFlowControl(QSerialPort::NoFlowControl);
        if (!m_port->open(QIODevice::ReadWrite)) {    // port occupé (balance, moniteur série...)
            s_portsReserves.removeAll(nom);
            continue;
        }
        m_tampon.clear();
        m_reconnu = false;
        const int essai = ++m_essai;
        emit etatChange(false, QString("Recherche du lecteur RFID sur %1...").arg(nom));
        // l'Arduino écrit RFID:PRET en démarrant ; s'il ne redémarre pas, on lui demande
        QTimer::singleShot(2500, this, [this, essai]() {
            if (essai == m_essai && !m_reconnu && m_port->isOpen())
                envoyer("QUI");
        });
        m_delai->start(DELAI_RECONNAISSANCE);
        return;
    }
    finRecherche(false, "Aucun lecteur RFID trouvé (câble USB branché ? moniteur série fermé ?)");
}

void PointageRfid::finRecherche(bool trouve, const QString &texte)
{
    m_delai->stop();
    m_enRecherche = false;
    m_candidats.clear();
    if (trouve) {
        s_portsReserves = QStringList{m_port->portName()};
        m_erreur.clear();
    } else {
        s_portsReserves.clear();
        m_erreur = texte;
    }
    emit etatChange(trouve, texte);
    emit rechercheTerminee(trouve);
}

void PointageRfid::deconnecter()
{
    ++m_essai;
    m_delai->stop();
    const bool etaitConnecte = estConnecte();
    if (m_port && m_port->isOpen())
        m_port->close();
    m_reconnu = false;
    m_enRecherche = false;
    m_candidats.clear();
    s_portsReserves.clear();
    if (etaitConnecte)
        emit etatChange(false, "Lecteur RFID déconnecté");
}

bool PointageRfid::estConnecte() const
{
    return m_port && m_port->isOpen() && m_reconnu;
}

QString PointageRfid::port() const
{
    return estConnecte() ? m_port->portName() : QString();
}

void PointageRfid::envoyer(const QString &ligne)
{
    if (m_port && m_port->isOpen()) {
        m_port->write((ligne + "\n").toLatin1());
        m_port->flush();
    }
}

// Lit les lignes envoyées par l'Arduino : RFID:PRET (lecteur reconnu) et UID:... (badge)
void PointageRfid::lire()
{
    m_tampon += m_port->readAll();
    int fin;
    while ((fin = m_tampon.indexOf('\n')) >= 0) {
        const QString ligne = QString::fromLatin1(m_tampon.left(fin)).trimmed();
        m_tampon.remove(0, fin + 1);
        if (ligne.isEmpty())
            continue;
        emit ligneRecue(ligne);

        const bool lecteur = ligne == "RFID:PRET" || ligne.startsWith("UID:");
        if (lecteur && !m_reconnu) {
            m_reconnu = true;
            finRecherche(true, QString("Lecteur RFID connecté sur %1").arg(m_port->portName()));
        }
        if (!m_reconnu || !ligne.startsWith("UID:"))
            continue;                                     // autre texte de l'Arduino

        const QString uid = ligne.mid(4).trimmed().toUpper();
        if (uid.isEmpty())
            continue;
        const Passage p = traiterBadge(uid);
        if (p.type == "ARRIVEE")      envoyer("OK;" + texteLcd(p.nomEmploye));
        else if (p.type == "DEPART")  envoyer("BYE;" + texteLcd(p.nomEmploye));
        else if (p.type == "DEJA")    envoyer("DEJA;" + texteLcd(p.nomEmploye));
        else if (p.type == "INCONNU") envoyer("NO");
        else                          envoyer("ERR");
    }
}

// L'écran LCD n'a pas d'accents : « Hédi Ben Salah » -> « Hedi Ben Salah »
QString PointageRfid::texteLcd(const QString &texte)
{
    QString resultat;
    for (const QChar c : texte.normalized(QString::NormalizationForm_D))
        if (c.unicode() >= 32 && c.unicode() < 127 && c != ';')
            resultat += c;
    return resultat.left(16);
}

// =============================================================================
//  Base Oracle
// =============================================================================
bool PointageRfid::preparerBase(QString *erreur)
{
    const QSqlRecord rec = QSqlDatabase::database().record("EMPLOYE");
    if (rec.isEmpty()) {
        if (erreur) *erreur = "Table EMPLOYE introuvable (base non connectée ?)";
        return false;
    }
    if (rec.contains("RFID_UID"))
        return true;
    QSqlQuery q;
    if (!q.exec("ALTER TABLE EMPLOYE ADD (RFID_UID VARCHAR2(20) CONSTRAINT UQ_EMPLOYE_RFID UNIQUE)")) {
        if (erreur) *erreur = "Colonne RFID_UID : " + q.lastError().text();
        return false;
    }
    return true;
}

QList<PointageRfid::Badge> PointageRfid::badges()
{
    QList<Badge> liste;
    QSqlQuery q;
    if (!q.exec("SELECT ID_EMPLOYE, PRENOM, NOM, RFID_UID FROM EMPLOYE ORDER BY NOM, PRENOM"))
        return liste;
    while (q.next()) {
        Badge b;
        b.idEmploye = q.value(0).toInt();
        b.nomEmploye = q.value(1).toString() + " " + q.value(2).toString();
        b.uid = q.value(3).toString();
        liste << b;
    }
    return liste;
}

// Lie un badge à un employé (un badge = un employé) ; uid vide : l'employé n'a plus de badge
bool PointageRfid::associer(int idEmploye, const QString &uid, QString *erreur)
{
    QSqlDatabase db = QSqlDatabase::database();
    QSqlQuery q(db);
    if (!uid.isEmpty()) {
        q.prepare("UPDATE EMPLOYE SET RFID_UID = NULL WHERE RFID_UID = ?");
        q.addBindValue(uid.toUpper());
        if (!q.exec()) {
            if (erreur) *erreur = q.lastError().text();
            return false;
        }
    }
    q.prepare("UPDATE EMPLOYE SET RFID_UID = ? WHERE ID_EMPLOYE = ?");
    q.addBindValue(uid.isEmpty() ? QVariant() : QVariant(uid.toUpper()));
    q.addBindValue(idEmploye);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    db.commit();
    return true;
}

// =============================================================================
//  Passage d'un badge : arrivée, départ ou déjà pointé
// =============================================================================
PointageRfid::Passage PointageRfid::traiterBadge(const QString &uid)
{
    Passage p;
    p.date = QDateTime::currentDateTime();
    p.uid = uid.trimmed().toUpper();
    p.heure = p.date.time().toString("HH:mm");
    m_dernierUid = p.uid;

    auto garder = [this](const Passage &passage) {
        m_journal.prepend(passage);
        while (m_journal.size() > 50)
            m_journal.removeLast();
        emit badgeTraite(passage);
        return passage;
    };

    QSqlQuery q;
    q.prepare("SELECT ID_EMPLOYE, PRENOM, NOM, TO_CHAR(DATE_PRESENCE, 'YYYY-MM-DD'), "
              "HEURE_ARRIVEE, HEURE_DEPART FROM EMPLOYE WHERE RFID_UID = ?");
    q.addBindValue(p.uid);
    if (!q.exec()) {
        p.type = "ERREUR";
        p.message = "Base : " + q.lastError().text();
        return garder(p);
    }
    if (!q.next()) {
        p.type = "INCONNU";
        p.message = QString("Badge %1 inconnu (associez-le à un employé)").arg(p.uid);
        return garder(p);
    }
    p.idEmploye = q.value(0).toInt();
    p.nomEmploye = q.value(1).toString() + " " + q.value(2).toString();
    const QString jour = q.value(3).toString();
    const QString arrivee = q.value(4).toString();
    const QString depart = q.value(5).toString();
    const QString aujourdhui = p.date.date().toString("yyyy-MM-dd");

    QString erreur;
    bool ok = true;
    if (jour != aujourdhui || arrivee.isEmpty()) {
        // 1er passage de la journée : arrivée
        p.type = "ARRIVEE";
        ok = Employe::enregistrerPointage(p.idEmploye, "PRESENT", p.heure, QString(), aujourdhui, &erreur);
        p.message = QString("%1 : arrivée à %2").arg(p.nomEmploye, p.heure);
    } else if (depart.isEmpty()
               && QTime::fromString(arrivee, "HH:mm").secsTo(p.date.time()) >= ECART_MIN_DEPART) {
        // passage suivant : départ
        p.type = "DEPART";
        ok = Employe::enregistrerPointage(p.idEmploye, "PRESENT", arrivee, p.heure, aujourdhui, &erreur);
        p.message = QString("%1 : départ à %2 (arrivée à %3)").arg(p.nomEmploye, p.heure, arrivee);
    } else {
        p.type = "DEJA";
        p.message = depart.isEmpty()
                        ? QString("%1 : déjà pointé à %2").arg(p.nomEmploye, arrivee)
                        : QString("%1 : journée déjà terminée (%2 - %3)").arg(p.nomEmploye, arrivee, depart);
    }
    if (!ok) {
        p.type = "ERREUR";
        p.message = "Base : " + erreur;
    }
    return garder(p);
}
