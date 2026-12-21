#include "entreestock.h"
#include "produit.h"
#ifdef AVEC_EMPLOYE
#include "pointagerfid.h"   // port du lecteur RFID (à ne pas prendre pour la balance)
#else
namespace PointageRfid { inline bool portReserve(const QString &) { return false; } }   // pas de lecteur RFID
#endif

#include <QSerialPort>
#include <QSerialPortInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QSqlError>
#include <QVariant>
#include <QtMath>
#include <QTimer>

const QStringList EntreeStock::COULEURS = {"ROUGE", "BLEU", "VERT", "JAUNE"};

// Poids d'une pièce proposé pour chaque étiquette (modifiable dans la fenêtre « Balance »)
double EntreeStock::poidsParDefaut(const QString &couleur)
{
    if (couleur == "ROUGE") return 500.0;
    if (couleur == "BLEU") return 250.0;
    return POIDS_DEFAUT;
}

EntreeStock::EntreeStock(QObject *parent)
    : QObject(parent)
    , m_port(new QSerialPort(this))
{
    connect(m_port, &QSerialPort::readyRead, this, &EntreeStock::lire);
    connect(m_port, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError e) {
        if (e == QSerialPort::ResourceError) {      // câble USB débranché
            m_erreur = "Arduino débranché";
            m_port->close();
            emit etatChange(false, m_erreur);
        }
    });
}

EntreeStock::~EntreeStock()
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

QStringList EntreeStock::portsDisponibles()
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

bool EntreeStock::connecter(const QString &port)
{
    deconnecter();
    QString nom = port.section(' ', 0, 0);      // "COM3 (Arduino Uno)" -> "COM3"
    if (nom.isEmpty()) {
        const auto infos = QSerialPortInfo::availablePorts();
        for (const QSerialPortInfo &info : infos)   // (le port du lecteur RFID est laissé de côté)
            if (ressembleArduino(info) && !PointageRfid::portReserve(info.portName())) { nom = info.portName(); break; }
        if (nom.isEmpty() && infos.size() == 1 && !PointageRfid::portReserve(infos.first().portName()))
            nom = infos.first().portName();
    }
    if (nom.isEmpty()) {
        m_erreur = "Aucun Arduino trouvé (câble USB branché ?)";
        emit etatChange(false, m_erreur);
        return false;
    }

    m_port->setPortName(nom);
    m_port->setBaudRate(QSerialPort::Baud9600);
    m_port->setDataBits(QSerialPort::Data8);
    m_port->setParity(QSerialPort::NoParity);
    m_port->setStopBits(QSerialPort::OneStop);
    m_port->setFlowControl(QSerialPort::NoFlowControl);
    if (!m_port->open(QIODevice::ReadWrite)) {
        m_erreur = QString("%1 occupé ou introuvable (fermez le moniteur série de l'IDE Arduino)").arg(nom);
        emit etatChange(false, m_erreur);
        return false;
    }
    m_tampon.clear();
    m_erreur.clear();
    emit etatChange(true, QString("Arduino connecté sur %1").arg(nom));
    // zéro de la balance (plateau vide) : après le redémarrage éventuel de l'Arduino
    QTimer::singleShot(3000, this, [this]() { envoyer("TARE"); });
    return true;
}

void EntreeStock::deconnecter()
{
    if (m_port && m_port->isOpen()) {
        m_port->close();
        emit etatChange(false, "Arduino déconnecté");
    }
}

bool EntreeStock::estConnecte() const
{
    return m_port && m_port->isOpen();
}

QString EntreeStock::port() const
{
    return estConnecte() ? m_port->portName() : QString();
}

void EntreeStock::envoyer(const QString &ligne)
{
    if (estConnecte()) {
        m_port->write((ligne + "\n").toLatin1());
        m_port->flush();
    }
}

// Lit les lignes envoyées par l'Arduino ; seules les lignes « ART:COULEUR;P:poids » sont traitées
void EntreeStock::lire()
{
    m_tampon += m_port->readAll();
    int fin;
    while ((fin = m_tampon.indexOf('\n')) >= 0) {
        const QString ligne = QString::fromLatin1(m_tampon.left(fin)).trimmed();
        m_tampon.remove(0, fin + 1);
        if (ligne.isEmpty())
            continue;
        emit ligneRecue(ligne);
        if (!ligne.startsWith("ART:"))
            continue;                                     // texte de débogage de l'Arduino

        // ART:VERT;P:248
        QString couleur;
        double poids = 0;
        for (const QString &champ : ligne.split(';')) {
            if (champ.startsWith("ART:")) couleur = champ.mid(4).trimmed().toUpper();
            else if (champ.startsWith("P:")) poids = champ.mid(2).trimmed().toDouble();
        }
        const Depot d = traiterDepot(couleur, poids);
        if (!d.ok)
            envoyer(d.idProduit == 0 ? "ERR;ART" : "ERR;POIDS");
        else if (d.paquetComplet)
            envoyer(QString("PACK;%1;%2").arg(d.nomProduit.left(20)).arg(d.stockPaquets));
        else
            envoyer(QString("OK;%1;%2/%3").arg(d.nomProduit.left(20)).arg(d.pieces).arg(d.piecesParPaquet));
    }
}

// =============================================================================
//  Base Oracle
// =============================================================================
bool EntreeStock::preparerBase(QString *erreur)
{
    const QSqlRecord rec = QSqlDatabase::database().record("PRODUIT");
    if (rec.isEmpty()) {
        if (erreur) *erreur = "Table PRODUIT introuvable (base non connectée ?)";
        return false;
    }
    const QList<QPair<QString, QString>> colonnes = {
        {"ETIQUETTE", "VARCHAR2(10)"},
        {"POIDS_PIECE", "NUMBER(7,1) DEFAULT 250"},
        {"PIECES_RECUES", "NUMBER(5) DEFAULT 0"}};
    for (const auto &c : colonnes) {
        if (rec.contains(c.first))
            continue;
        QSqlQuery q;
        if (!q.exec(QString("ALTER TABLE PRODUIT ADD (%1 %2)").arg(c.first, c.second))) {
            if (erreur) *erreur = "Colonne " + c.first + " : " + q.lastError().text();
            return false;
        }
    }
    // L'étiquette NOIR (mal lue par le capteur) a été remplacée par JAUNE : on garde le produit lié
    QSqlQuery q;
    q.exec("UPDATE PRODUIT SET ETIQUETTE = 'JAUNE' WHERE ETIQUETTE = 'NOIR' "
           "AND NOT EXISTS (SELECT 1 FROM PRODUIT WHERE ETIQUETTE = 'JAUNE')");
    return true;
}

QList<EntreeStock::Etiquette> EntreeStock::etiquettes()
{
    QList<Etiquette> liste;
    for (const QString &c : COULEURS) {
        Etiquette e;
        e.couleur = c;
        e.poidsPiece = poidsParDefaut(c);
        liste << e;
    }
    QSqlQuery q;
    if (!q.exec("SELECT ETIQUETTE, ID_PRODUIT, NOM, NVL(POIDS_PIECE, 250), NVL(PIECES_RECUES, 0), "
                "NVL(QUANTITE, 0) FROM PRODUIT WHERE ETIQUETTE IS NOT NULL"))
        return liste;
    while (q.next()) {
        const int i = COULEURS.indexOf(q.value(0).toString().trimmed().toUpper());
        if (i < 0)
            continue;
        Etiquette &e = liste[i];
        e.idProduit = q.value(1).toInt();
        e.nomProduit = q.value(2).toString();
        e.poidsPiece = q.value(3).toDouble();
        e.piecesRecues = q.value(4).toInt();
        e.stockPaquets = q.value(5).toInt();
        Produit p;
        if (p.charger(e.idProduit))
            e.piecesParPaquet = qMax(1, p.totalPieces());
    }
    return liste;
}

// Lie une étiquette à un produit (idProduit = 0 : l'étiquette n'est plus utilisée)
bool EntreeStock::lier(const QString &couleur, int idProduit, double poidsPiece, QString *erreur)
{
    QSqlQuery q;
    q.prepare("UPDATE PRODUIT SET ETIQUETTE = NULL WHERE ETIQUETTE = ?");   // une étiquette = un produit
    q.addBindValue(couleur);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    if (idProduit <= 0)
        return true;
    q.prepare("UPDATE PRODUIT SET ETIQUETTE = ?, POIDS_PIECE = ? WHERE ID_PRODUIT = ?");
    q.addBindValue(couleur);
    q.addBindValue(poidsPiece > 0 ? poidsPiece : poidsParDefaut(couleur));
    q.addBindValue(idProduit);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}

QString EntreeStock::etiquetteDuProduit(int idProduit)
{
    QSqlQuery q;
    q.prepare("SELECT ETIQUETTE FROM PRODUIT WHERE ID_PRODUIT = ?");
    q.addBindValue(idProduit);
    return q.exec() && q.next() ? q.value(0).toString() : QString();
}

// =============================================================================
//  Dépôt d'une pièce sur la balance
// =============================================================================
EntreeStock::Depot EntreeStock::traiterDepot(const QString &couleur, double poids)
{
    Depot d;
    d.date = QDateTime::currentDateTime();
    d.couleur = couleur;
    d.poids = poids;

    auto garder = [this](const Depot &depot) {
        m_journal.prepend(depot);
        while (m_journal.size() > 50)
            m_journal.removeLast();
        emit depotTraite(depot);
        return depot;
    };

    if (!COULEURS.contains(couleur)) {
        d.message = couleur == "AUCUNE" || couleur.isEmpty()
                        ? QString("Pièce de %1 g posée sans étiquette").arg(qRound(poids))
                        : QString("Étiquette %1 non reconnue (%2 g)").arg(couleur).arg(qRound(poids));
        return garder(d);
    }

    QSqlQuery q;
    q.prepare("SELECT ID_PRODUIT, NOM, NVL(POIDS_PIECE, 250), NVL(PIECES_RECUES, 0), NVL(QUANTITE, 0) "
              "FROM PRODUIT WHERE ETIQUETTE = ?");
    q.addBindValue(couleur);
    if (!q.exec() || !q.next()) {
        d.message = QString("Étiquette %1 : aucun produit lié (%2 g)").arg(couleur).arg(qRound(poids));
        return garder(d);
    }
    d.idProduit = q.value(0).toInt();
    d.nomProduit = q.value(1).toString();
    const double attendu = q.value(2).toDouble();
    int pieces = q.value(3).toInt();
    d.stockPaquets = q.value(4).toInt();
    Produit p;
    d.piecesParPaquet = p.charger(d.idProduit) ? qMax(1, p.totalPieces()) : 1;

    if (qAbs(poids - attendu) > attendu * TOLERANCE) {
        d.pieces = pieces;
        d.message = QString("%1 : poids %2 g au lieu de %3 g").arg(d.nomProduit).arg(qRound(poids)).arg(qRound(attendu));
        return garder(d);
    }

    // Pièce acceptée : on la compte ; paquet complet -> +1 paquet dans QUANTITE
    // (le module Produit reporte ce paquet sur la couleur de la photo, voir Produit::lireStocks)
    ++pieces;
    d.ok = true;
    if (pieces >= d.piecesParPaquet) {
        d.paquetComplet = true;
        d.pieces = d.piecesParPaquet;
        q.prepare("UPDATE PRODUIT SET QUANTITE = NVL(QUANTITE, 0) + 1, PIECES_RECUES = 0 WHERE ID_PRODUIT = ?");
        q.addBindValue(d.idProduit);
        d.stockPaquets += 1;
    } else {
        d.pieces = pieces;
        q.prepare("UPDATE PRODUIT SET PIECES_RECUES = ? WHERE ID_PRODUIT = ?");
        q.addBindValue(pieces);
        q.addBindValue(d.idProduit);
    }
    if (!q.exec()) {
        d.ok = false;
        d.paquetComplet = false;
        d.message = "Base : " + q.lastError().text();
        return garder(d);
    }
    d.message = d.paquetComplet
                    ? QString("%1 : paquet complet, stock = %2 paquet(s)").arg(d.nomProduit).arg(d.stockPaquets)
                    : QString("%1 : pièce %2/%3 ajoutée (%4 g)").arg(d.nomProduit).arg(d.pieces)
                          .arg(d.piecesParPaquet).arg(qRound(poids));
    return garder(d);
}
