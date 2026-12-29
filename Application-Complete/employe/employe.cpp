// =============================================================================
//  MODULE EMPLOYÉS - partie MÉTIER (code) : classe Employe
//  Un employé (une ligne de la table EMPLOYE), le CRUD, les règles métier (salaire selon
//  le poste, salaire net), les contrôles d'unicité (CIN, e-mail, login) et TOUTES les
//  requêtes SQL du module (emplois du temps, statistiques, export).
//  La partie graphique (pages, graphiques, boîtes de dialogue) est dans employeinterface.cpp.
// =============================================================================
#include "employe.h"
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QSqlRecord>
#include <QTimer>
#include <QDate>

#include <QCryptographicHash>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTime>
#include <QVariant>
#include <algorithm>

// -----------------------------------------------------------------------------
// Salaires selon poste & listes
// -----------------------------------------------------------------------------
double Employe::salaireSelonPoste(const QString &poste)
{
    const QString p = poste.trimmed().toLower();
    if (p == "vendeur") return 1200.000;
    if (p == "livreur") return 900.000;
    if (p == "administrateur" || p == "admin") return 1800.000;
    if (p == "couturier" || p == "couturiere") return 1100.000;
    if (p == "magasinier") return 1000.000;
    return 1000.000;
}

QStringList Employe::postesDisponibles()
{
    return {"Administrateur", "Couturier", "Vendeur", "Livreur", "Magasinier"};
}

QStringList Employe::categoriesDisponibles()
{
    return {"Plein temps", "Temps partiel", "Permanent", "Contractuel", "Stagiaire", "Cadre"};
}

// -----------------------------------------------------------------------------
// Constructeurs
// -----------------------------------------------------------------------------
Employe::Employe()
    : m_id(0)
    , m_salaire(1000.0)
    , m_prime(0.0)
    , m_dateEmbauche(QDate::currentDate())
{
}

Employe::Employe(int id,
                 const QString &cin,
                 const QString &nom,
                 const QString &prenom,
                 const QString &poste,
                 const QString &categorie,
                 const QString &telephone,
                 const QString &email,
                 const QString &adresse,
                 double salaire,
                 double prime,
                 const QDate &dateEmbauche,
                 const QString &login,
                 const QString &motDePasse)
    : m_id(id)
    , m_cin(cin)
    , m_nom(nom)
    , m_prenom(prenom)
    , m_poste(poste)
    , m_categorie(categorie)
    , m_telephone(telephone)
    , m_email(email)
    , m_adresse(adresse)
    , m_salaire(salaire)
    , m_prime(prime)
    , m_dateEmbauche(dateEmbauche)
    , m_login(login)
    , m_motDePasse(motDePasse)
{
}

// -----------------------------------------------------------------------------
// Vérification Oracle (sans modifier la structure de la base de données)
// -----------------------------------------------------------------------------
bool Employe::assurerSchema()
{
    QSqlDatabase db = QSqlDatabase::database();
    return db.isOpen();
}

// -----------------------------------------------------------------------------
// Calcul du salaire net
// -----------------------------------------------------------------------------
double Employe::calculerSalaireNet(int idEmploye) const
{
    const int targetId = (idEmploye > 0) ? idEmploye : m_id;
    if (targetId <= 0) return m_salaire + m_prime;

    double base = m_salaire;
    double primeVal = m_prime;

    QSqlDatabase db = QSqlDatabase::database();
    if (db.isOpen()) {
        QSqlQuery qEmp(db);
        qEmp.prepare("SELECT NVL(SALAIRE, 0), NVL(PRIME, 0) FROM EMPLOYE WHERE ID_EMPLOYE = :id");
        qEmp.bindValue(":id", targetId);
        if (qEmp.exec() && qEmp.next()) {
            base = qEmp.value(0).toDouble();
            primeVal = qEmp.value(1).toDouble();
            const double net = base + primeVal;
            return (net > 0.0) ? net : 0.0;
        }
    }

    return base + primeVal;
}

// -----------------------------------------------------------------------------
// Méthodes CRUD directes
// -----------------------------------------------------------------------------
// 3 + 16 + 1 + 43 = 63 caractères : tient dans EMPLOYE.MOT_DE_PASSE (VARCHAR2(64))
static QString empreinteMotDePasse(const QString &motDePasse, const QByteArray &sel)
{
    const QByteArray cle = QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, motDePasse.toUtf8(),
                                                              sel, 120000, 32);
    return "p2$" + QString::fromLatin1(sel) + "$"
           + QString::fromLatin1(cle.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

QString Employe::hacherMotDePasse(const QString &motDePasse)
{
    quint32 hasard[3];
    QRandomGenerator::system()->fillRange(hasard);
    const QByteArray sel = QByteArray(reinterpret_cast<const char *>(hasard), sizeof hasard)
                               .toBase64(QByteArray::Base64UrlEncoding);
    return empreinteMotDePasse(motDePasse, sel);
}

bool Employe::motDePasseHache(const QString &enBase)
{
    static const QRegularExpression forme("^p2\\$[A-Za-z0-9_-]{16}\\$[A-Za-z0-9_-]{43}$");
    return forme.match(enBase).hasMatch();
}

bool Employe::motDePasseCorrect(const QString &saisi, const QString &enBase)
{
    if (saisi.isEmpty() || enBase.isEmpty()) return false;
    if (!motDePasseHache(enBase)) return saisi == enBase;
    return empreinteMotDePasse(saisi, enBase.mid(3, 16).toLatin1()) == enBase;
}

bool Employe::ajouter()
{
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return false;

    QSqlQuery q(db);
    q.prepare("INSERT INTO EMPLOYE (ID_EMPLOYE, CIN, NOM, PRENOM, POSTE, CATEGORIE, TELEPHONE, EMAIL, ADRESSE, SALAIRE, PRIME, DATE_EMBAUCHE, LOGIN, MOT_DE_PASSE) "
              "VALUES (:id, :cin, :nom, :prenom, :poste, :cat, :tel, :email, :adresse, :salaire, :prime, TO_DATE(:date_emb, 'YYYY-MM-DD'), :login, :mdp)");
    q.bindValue(":id", m_id);
    q.bindValue(":cin", m_cin);
    q.bindValue(":nom", m_nom);
    q.bindValue(":prenom", m_prenom);
    q.bindValue(":poste", m_poste);
    q.bindValue(":cat", m_categorie.isEmpty() ? "Plein temps" : m_categorie);
    q.bindValue(":tel", m_telephone);
    q.bindValue(":email", m_email);
    q.bindValue(":adresse", m_adresse.isEmpty() ? QVariant() : QVariant(m_adresse));
    q.bindValue(":salaire", m_salaire);
    q.bindValue(":prime", m_prime);
    q.bindValue(":date_emb", m_dateEmbauche.toString("yyyy-MM-dd"));
    q.bindValue(":login", m_login);
    q.bindValue(":mdp", hacherMotDePasse(m_motDePasse));

    if (q.exec()) {
        db.commit();
        return true;
    }
    return false;
}

bool Employe::modifier(int id)
{
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return false;

    // mot de passe laissé vide : l'actuel est gardé
    const bool nouveauMdp = !m_motDePasse.isEmpty();
    QSqlQuery q(db);
    q.prepare(QString("UPDATE EMPLOYE SET "
              "CIN = :cin, NOM = :nom, PRENOM = :prenom, POSTE = :poste, CATEGORIE = :cat, "
              "TELEPHONE = :tel, EMAIL = :email, ADRESSE = :adresse, SALAIRE = :salaire, PRIME = :prime, "
              "DATE_EMBAUCHE = TO_DATE(:date_emb, 'YYYY-MM-DD'), LOGIN = :login%1 "
              "WHERE ID_EMPLOYE = :id").arg(nouveauMdp ? ", MOT_DE_PASSE = :mdp" : ""));
    q.bindValue(":cin", m_cin);
    q.bindValue(":nom", m_nom);
    q.bindValue(":prenom", m_prenom);
    q.bindValue(":poste", m_poste);
    q.bindValue(":cat", m_categorie);
    q.bindValue(":tel", m_telephone);
    q.bindValue(":email", m_email);
    q.bindValue(":adresse", m_adresse.isEmpty() ? QVariant() : QVariant(m_adresse));
    q.bindValue(":salaire", m_salaire);
    q.bindValue(":prime", m_prime);
    q.bindValue(":date_emb", m_dateEmbauche.toString("yyyy-MM-dd"));
    q.bindValue(":login", m_login);
    if (nouveauMdp) q.bindValue(":mdp", hacherMotDePasse(m_motDePasse));
    q.bindValue(":id", id);

    if (q.exec()) {
        db.commit();
        return true;
    }
    return false;
}

bool Employe::supprimer(int id, QString *erreur)
{
    auto refus = [erreur](const QString &m) { if (erreur) *erreur = m; return false; };
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return refus("La base Oracle n'est pas disponible.");

    // LIVRER suit par ON DELETE CASCADE : ses livraisons disparaîtraient des commandes
    QSqlQuery q(db);
    q.prepare("SELECT COUNT(*) FROM LIVRER WHERE ID_EMPLOYE = :id");
    q.bindValue(":id", id);
    if (!q.exec() || !q.next()) return refus("Ses livraisons n'ont pas pu être vérifiées : rien n'a été supprimé.");
    if (q.value(0).toInt() > 0)
        return refus(QString("Cet employé est le livreur de %1 commande(s) : le supprimer effacerait ces livraisons. "
                             "Donnez-les d'abord à un autre livreur.").arg(q.value(0).toInt()));

    // l'application doit toujours garder un compte administrateur
    q.prepare("SELECT COUNT(CASE WHEN ID_EMPLOYE = :id THEN 1 END), COUNT(*) FROM EMPLOYE "
              "WHERE UPPER(LOGIN) IN ('ADMIN', 'ADMINN') OR UPPER(POSTE) LIKE '%ADMIN%'");
    q.bindValue(":id", id);
    if (!q.exec() || !q.next()) return refus("Son compte n'a pas pu être vérifié : rien n'a été supprimé.");
    if (q.value(0).toInt() > 0 && q.value(1).toInt() <= 1)
        return refus("C'est le dernier compte administrateur : il ne peut pas être supprimé.");

    q.prepare("DELETE FROM EMPLOYE WHERE ID_EMPLOYE = :id");
    q.bindValue(":id", id);
    if (q.exec()) {
        db.commit();
        return true;
    }
    return refus("Impossible de supprimer cet employé de la base de données.");
}

bool Employe::chargerParId(int id)
{
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return false;

    QSqlQuery q(db);
    q.prepare("SELECT ID_EMPLOYE, CIN, NOM, PRENOM, POSTE, CATEGORIE, TELEPHONE, EMAIL, ADRESSE, SALAIRE, NVL(PRIME, 0) AS PRIME, "
              "TO_CHAR(DATE_EMBAUCHE, 'YYYY-MM-DD') AS DATE_EMB, LOGIN "
              "FROM EMPLOYE WHERE ID_EMPLOYE = :id");
    q.bindValue(":id", id);
    if (q.exec() && q.next()) {
        m_id = q.value("ID_EMPLOYE").toInt();
        m_cin = q.value("CIN").toString().trimmed();
        m_nom = q.value("NOM").toString().trimmed();
        m_prenom = q.value("PRENOM").toString().trimmed();
        m_poste = q.value("POSTE").toString().trimmed();
        m_categorie = q.value("CATEGORIE").toString().trimmed();
        m_telephone = q.value("TELEPHONE").toString().trimmed();
        m_email = q.value("EMAIL").toString().trimmed();
        m_adresse = q.value("ADRESSE").toString().trimmed();
        m_salaire = q.value("SALAIRE").toDouble();
        m_prime = q.value("PRIME").toDouble();
        m_dateEmbauche = QDate::fromString(q.value("DATE_EMB").toString(), "yyyy-MM-dd");
        m_login = q.value("LOGIN").toString().trimmed();
        m_motDePasse.clear();   // jamais relu : vide = inchangé
        return true;
    }
    return false;
}

int Employe::genererProchainID()
{
    QSqlQuery q("SELECT NVL(MAX(ID_EMPLOYE), 0) + 1 FROM EMPLOYE");
    if (q.next()) {
        return q.value(0).toInt();
    }
    return 1;
}

bool Employe::cinExiste(const QString &cin, int idExclu)
{
    QSqlQuery q;
    if (idExclu > 0) {
        q.prepare("SELECT COUNT(*) FROM EMPLOYE WHERE CIN = :cin AND ID_EMPLOYE <> :id");
        q.bindValue(":cin", cin);
        q.bindValue(":id", idExclu);
    } else {
        q.prepare("SELECT COUNT(*) FROM EMPLOYE WHERE CIN = :cin");
        q.bindValue(":cin", cin);
    }
    if (q.exec() && q.next()) {
        return q.value(0).toInt() > 0;
    }
    return false;
}

bool Employe::emailExiste(const QString &email, int idExclu)
{
    QSqlQuery q;
    if (idExclu > 0) {
        q.prepare("SELECT COUNT(*) FROM EMPLOYE WHERE UPPER(EMAIL) = UPPER(:email) AND ID_EMPLOYE <> :id");
        q.bindValue(":email", email);
        q.bindValue(":id", idExclu);
    } else {
        q.prepare("SELECT COUNT(*) FROM EMPLOYE WHERE UPPER(EMAIL) = UPPER(:email)");
        q.bindValue(":email", email);
    }
    if (q.exec() && q.next()) {
        return q.value(0).toInt() > 0;
    }
    return false;
}

bool Employe::loginExiste(const QString &login, int idExclu)
{
    QSqlQuery q;
    if (idExclu > 0) {
        q.prepare("SELECT COUNT(*) FROM EMPLOYE WHERE UPPER(LOGIN) = UPPER(:login) AND ID_EMPLOYE <> :id");
        q.bindValue(":login", login);
        q.bindValue(":id", idExclu);
    } else {
        q.prepare("SELECT COUNT(*) FROM EMPLOYE WHERE UPPER(LOGIN) = UPPER(:login)");
        q.bindValue(":login", login);
    }
    if (q.exec() && q.next()) {
        return q.value(0).toInt() > 0;
    }
    return false;
}

// -----------------------------------------------------------------------------
// Salaire net d'un employé lu dans Oracle (0 si l'employé n'est pas trouvé)
// -----------------------------------------------------------------------------
double Employe::salaireNetEmploye(int idEmploye)
{
    Employe e;
    e.m_salaire = 0.0;
    e.m_prime = 0.0;
    return e.calculerSalaireNet(idEmploye);
}

bool Employe::utilisateurParLogin(const QString &login, int *idOut, QString *nomOut, QString *posteOut)
{
    if (idOut) *idOut = 0;
    if (nomOut) *nomOut = login.trimmed();
    if (posteOut) *posteOut = QString();

    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen() || login.trimmed().isEmpty()) {
        if (login.trimmed().compare("admin", Qt::CaseInsensitive) == 0
            || login.trimmed().compare("adminn", Qt::CaseInsensitive) == 0) {
            if (posteOut) *posteOut = QStringLiteral("Administrateur");
            return true;
        }
        return false;
    }

    QSqlQuery q(db);
    q.prepare("SELECT ID_EMPLOYE, PRENOM, NOM, POSTE FROM EMPLOYE "
              "WHERE (UPPER(LOGIN) = UPPER(:login) "
              "       OR (UPPER(:login) = 'ADMIN' AND UPPER(LOGIN) = 'ADMINN') "
              "       OR (UPPER(:login) = 'ADMINN' AND UPPER(LOGIN) = 'ADMIN'))");
    q.bindValue(":login", login.trimmed());
    if (q.exec() && q.next()) {
        if (idOut) *idOut = q.value(0).toInt();
        if (nomOut) {
            const QString complet = (q.value(1).toString().trimmed() + " " + q.value(2).toString().trimmed()).trimmed();
            *nomOut = complet.isEmpty() ? login.trimmed() : complet;
        }
        if (posteOut) *posteOut = q.value(3).toString().trimmed();
        return true;
    }
    return false;
}

// -----------------------------------------------------------------------------
// Lectures pour les pages (la page parcourt le résultat avec next() / value())
// Le résultat est actif (isActive()) si la requête a réussi ; sinon lastError() donne l'erreur.
// -----------------------------------------------------------------------------
QSqlQuery Employe::listerTous()
{
    QSqlQuery query;
    query.exec("SELECT ID_EMPLOYE, CIN, NOM, PRENOM, POSTE, NVL(CATEGORIE, 'Plein temps') AS CATEGORIE, "
               "TELEPHONE, EMAIL, NVL(ADRESSE, '') AS ADRESSE, SALAIRE, NVL(PRIME, 0) AS PRIME, "
               "TO_CHAR(DATE_EMBAUCHE, 'YYYY-MM-DD') AS DATE_EMB, LOGIN "
               "FROM EMPLOYE ORDER BY ID_EMPLOYE ASC");
    return query;
}

QSqlQuery Employe::listerPourChoix()
{
    QSqlQuery q(QSqlDatabase::database());
    q.exec("SELECT ID_EMPLOYE, NOM, PRENOM, CIN, POSTE, NVL(EMAIL, '') AS EMAIL FROM EMPLOYE ORDER BY POSTE, NOM, PRENOM");
    return q;
}

QSqlQuery Employe::statistiquesSalaires()
{
    QSqlQuery q(QSqlDatabase::database());
    q.exec("SELECT COUNT(*), NVL(SUM(SALAIRE + NVL(PRIME,0)), 0), NVL(AVG(SALAIRE + NVL(PRIME,0)), 0) FROM EMPLOYE");
    return q;
}

QSqlQuery Employe::statistiquesParPoste()
{
    QSqlQuery q(QSqlDatabase::database());
    q.exec("SELECT NVL(POSTE, 'Autre') AS P, COUNT(*) AS NB, "
           "NVL(SUM(SALAIRE + NVL(PRIME,0)), 0) AS MASSE, "
           "NVL(AVG(SALAIRE + NVL(PRIME,0)), 0) AS MOY, "
           "NVL(MIN(SALAIRE + NVL(PRIME,0)), 0) AS VMIN, "
           "NVL(MAX(SALAIRE + NVL(PRIME,0)), 0) AS VMAX "
           "FROM EMPLOYE GROUP BY POSTE ORDER BY COUNT(*) DESC");
    return q;
}

QSqlQuery Employe::prenomNom(int idEmploye)
{
    QSqlQuery queryEmp;
    queryEmp.prepare("SELECT PRENOM, NOM FROM EMPLOYE WHERE ID_EMPLOYE = :id");
    queryEmp.bindValue(":id", idEmploye);
    queryEmp.exec();
    return queryEmp;
}

QSqlQuery Employe::listerPourExport()
{
    QSqlQuery q;
    q.exec("SELECT ID_EMPLOYE, CIN, NOM, PRENOM, POSTE, CATEGORIE, TELEPHONE, EMAIL, ADRESSE, SALAIRE, PRIME, "
           "TO_CHAR(DATE_EMBAUCHE, 'YYYY-MM-DD'), LOGIN "
           "FROM EMPLOYE ORDER BY ID_EMPLOYE");
    return q;
}

// -----------------------------------------------------------------------------
// Emplois du temps (génération administrateur, classement horaire, acceptation, e-mail)
// -----------------------------------------------------------------------------
QDate Employe::lundiDeSemaine(const QDate &date)
{
    const QDate ref = date.isValid() ? date : QDate::currentDate();
    return ref.addDays(1 - ref.dayOfWeek());
}

QStringList Employe::modesClassementTemps()
{
    return {
        "Classement automatique par poste",
        "Journée complète (08:00 - 16:00)",
        "Matin (08:00 - 12:00)",
        "Après-midi (13:00 - 17:00)",
        "Équipe Soir (14:00 - 20:00)",
        "Personnalisé"
    };
}

QStringList Employe::categoriesTempsDisponibles()
{
    return {"Journée complète", "Matin", "Après-midi", "Équipe Soir", "Repos", "Personnalisé"};
}

QStringList Employe::joursSemaineDisponibles()
{
    return {"Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi"};
}

double Employe::calculerDureeHeures(const QString &heureDebut, const QString &heureFin)
{
    const QTime d = QTime::fromString(heureDebut.trimmed(), "HH:mm");
    const QTime f = QTime::fromString(heureFin.trimmed(), "HH:mm");
    if (!d.isValid() || !f.isValid() || f <= d)
        return 0.0;
    return d.secsTo(f) / 3600.0;
}

QString Employe::classerCreneauHoraire(const QString &heureDebut, const QString &heureFin, const QString &categorieChoisie)
{
    if (!categorieChoisie.trimmed().isEmpty() && categorieChoisie != "Personnalisé")
        return categorieChoisie.trimmed();

    const QTime d = QTime::fromString(heureDebut.trimmed(), "HH:mm");
    const QTime f = QTime::fromString(heureFin.trimmed(), "HH:mm");
    if (!d.isValid() || !f.isValid() || f <= d)
        return QStringLiteral("Repos");

    const double heures = d.secsTo(f) / 3600.0;
    if (f <= QTime(13, 30))
        return QStringLiteral("Matin");
    if (d >= QTime(12, 30) && f <= QTime(18, 30))
        return QStringLiteral("Après-midi");
    if (d >= QTime(13, 0) && f > QTime(18, 30))
        return QStringLiteral("Équipe Soir");
    if (heures >= 6.5)
        return QStringLiteral("Journée complète");
    return QStringLiteral("Personnalisé");
}

namespace {

QString cheminFichierEmploiTemps()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty())
        base = QDir::homePath() + QStringLiteral("/.darsan3a");
    QDir().mkpath(base);
    return base + QStringLiteral("/emplois_du_temps.json");
}

QList<CreneauEmploiTemps> lireTousCreneauxJson()
{
    QList<CreneauEmploiTemps> liste;
    QFile f(cheminFichierEmploiTemps());
    if (!f.exists() || !f.open(QIODevice::ReadOnly))
        return liste;

    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isArray())
        return liste;

    const QJsonArray arr = doc.array();
    liste.reserve(arr.size());
    for (const QJsonValue &val : arr) {
        if (!val.isObject()) continue;
        const QJsonObject o = val.toObject();
        CreneauEmploiTemps c;
        c.id = o.value("id").toInt();
        c.idEmploye = o.value("idEmploye").toInt();
        c.semaineDebut = QDate::fromString(o.value("semaineDebut").toString(), "yyyy-MM-dd");
        c.jourDate = QDate::fromString(o.value("jourDate").toString(), "yyyy-MM-dd");
        c.jourSemaine = o.value("jourSemaine").toString();
        c.poste = o.value("poste").toString();
        c.categorieTemps = o.value("categorieTemps").toString();
        c.heureDebut = o.value("heureDebut").toString();
        c.heureFin = o.value("heureFin").toString();
        c.heuresTotal = o.value("heuresTotal").toDouble();
        c.tache = o.value("tache").toString();
        c.statut = o.value("statut").toString("EN_ATTENTE");
        c.generePar = o.value("generePar").toString();
        c.dateGeneration = o.value("dateGeneration").toString();
        c.acceptePar = o.value("acceptePar").toString();
        c.dateAcceptation = o.value("dateAcceptation").toString();
        c.dateEnvoiEmail = o.value("dateEnvoiEmail").toString();
        liste.append(c);
    }
    return liste;
}

bool ecrireTousCreneauxJson(const QList<CreneauEmploiTemps> &liste, QString *erreur = nullptr)
{
    QJsonArray arr;
    for (const CreneauEmploiTemps &c : liste) {
        QJsonObject o;
        o.insert("id", c.id);
        o.insert("idEmploye", c.idEmploye);
        o.insert("semaineDebut", c.semaineDebut.toString("yyyy-MM-dd"));
        o.insert("jourDate", c.jourDate.toString("yyyy-MM-dd"));
        o.insert("jourSemaine", c.jourSemaine);
        o.insert("poste", c.poste);
        o.insert("categorieTemps", c.categorieTemps);
        o.insert("heureDebut", c.heureDebut);
        o.insert("heureFin", c.heureFin);
        o.insert("heuresTotal", c.heuresTotal);
        o.insert("tache", c.tache);
        o.insert("statut", c.statut);
        o.insert("generePar", c.generePar);
        o.insert("dateGeneration", c.dateGeneration);
        o.insert("acceptePar", c.acceptePar);
        o.insert("dateAcceptation", c.dateAcceptation);
        o.insert("dateEnvoiEmail", c.dateEnvoiEmail);
        arr.append(o);
    }

    QSaveFile f(cheminFichierEmploiTemps());   // l'ancien fichier reste si l'écriture échoue
    if (!f.open(QIODevice::WriteOnly)) {
        if (erreur) *erreur = f.errorString();
        return false;
    }
    f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (erreur) *erreur = f.errorString();
        return false;
    }
    return true;
}

int prochainIdEmploiJson(const QList<CreneauEmploiTemps> &liste)
{
    int maxId = 0;
    for (const CreneauEmploiTemps &c : liste) {
        if (c.id > maxId) maxId = c.id;
    }
    return maxId + 1;
}

struct InfoEmployeLecture {
    int id = 0;
    QString nomComplet;
    QString cin;
    QString poste;
    QString categorie;
    QString email;
};

QMap<int, InfoEmployeLecture> chargerInfosEmployesOracle()
{
    QMap<int, InfoEmployeLecture> map;
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return map;

    QSqlQuery q(db);
    if (q.exec("SELECT ID_EMPLOYE, PRENOM, NOM, CIN, POSTE, NVL(CATEGORIE, 'Plein temps'), NVL(EMAIL, '') FROM EMPLOYE")) {
        while (q.next()) {
            InfoEmployeLecture info;
            info.id = q.value(0).toInt();
            info.nomComplet = (q.value(1).toString().trimmed() + " " + q.value(2).toString().trimmed()).trimmed();
            info.cin = q.value(3).toString().trimmed();
            info.poste = q.value(4).toString().trimmed();
            info.categorie = q.value(5).toString().trimmed();
            info.email = q.value(6).toString().trimmed();
            map.insert(info.id, info);
        }
    }
    return map;
}

struct ModeleJour {
    QString categorie;
    QString debut;
    QString fin;
    QString tache;
};

ModeleJour calculerModeleAuto(const QString &poste, const QString &categorieEmp, int jourIdx)
{
    const QString p = poste.trimmed().toLower();
    const bool partiel = categorieEmp.contains("partiel", Qt::CaseInsensitive)
                      || categorieEmp.contains("stagiaire", Qt::CaseInsensitive);

    if (p.contains("admin") || p.contains("cadre")) {
        if (jourIdx == 6)
            return {"Repos", "", "", "Repos hebdomadaire"};
        return {"Journée complète", "08:30", "17:00", "Gestion & supervision générale"};
    }
    if (p.contains("coutur")) {
        if (partiel)
            return {"Matin", "08:00", "13:00", "Atelier confection — Équipe Matin"};
        if (jourIdx == 6)
            return {"Matin", "08:00", "13:00", "Atelier confection — Samedi matin"};
        return {"Journée complète", "08:00", "16:30", "Atelier de confection"};
    }
    if (p.contains("vendeur")) {
        if (partiel)
            return {"Après-midi", "13:00", "18:00", "Showroom & accueil clients"};
        if (jourIdx == 6)
            return {"Journée complète", "09:00", "16:00", "Showroom & ventes week-end"};
        return {"Journée complète", "09:00", "17:30", "Showroom & suivi commandes"};
    }
    if (p.contains("livreur")) {
        if (jourIdx == 6)
            return {"Matin", "08:00", "13:00", "Livraisons prioritaires"};
        return {"Journée complète", "08:00", "16:00", "Tournées de livraison & expéditions"};
    }
    if (p.contains("magasin")) {
        if (jourIdx == 6)
            return {"Matin", "07:30", "12:30", "Inventaire & rangement stock"};
        return {"Journée complète", "07:30", "15:30", "Stock & préparation paquets"};
    }

    if (jourIdx == 6)
        return {"Repos", "", "", "Repos hebdomadaire"};
    return {"Journée complète", "08:30", "16:30", "Activité générale"};
}

} // namespace

QList<CreneauEmploiTemps> Employe::listerEmploiTempsSemaine(const QDate &semaineDebut, QString *erreur)
{
    if (erreur) erreur->clear();
    const QDate lundi = lundiDeSemaine(semaineDebut);
    const QMap<int, InfoEmployeLecture> infos = chargerInfosEmployesOracle();
    const QList<CreneauEmploiTemps> tous = lireTousCreneauxJson();

    QList<CreneauEmploiTemps> liste;
    for (CreneauEmploiTemps c : tous) {
        if (c.semaineDebut != lundi)
            continue;
        if (!infos.isEmpty()) {
            if (!infos.contains(c.idEmploye))
                continue;
            const InfoEmployeLecture &info = infos[c.idEmploye];
            c.nomComplet = info.nomComplet;
            c.cin = info.cin;
            c.poste = info.poste;
            c.categorieEmploye = info.categorie;
            c.emailEmploye = info.email;
        }
        liste.append(c);
    }

    std::sort(liste.begin(), liste.end(), [](const CreneauEmploiTemps &a, const CreneauEmploiTemps &b) {
        if (a.poste != b.poste) return a.poste < b.poste;
        if (a.nomComplet != b.nomComplet) return a.nomComplet < b.nomComplet;
        return a.jourDate < b.jourDate;
    });
    return liste;
}

QList<QDate> Employe::semainesDisponibles()
{
    QList<QDate> semaines;
    for (const CreneauEmploiTemps &c : lireTousCreneauxJson()) {
        if (c.semaineDebut.isValid() && !semaines.contains(c.semaineDebut))
            semaines.append(c.semaineDebut);
    }
    std::sort(semaines.begin(), semaines.end());
    return semaines;
}

bool Employe::semaineContientEmplois(const QDate &semaineDebut, const QString &posteCible, int idEmployeCible)
{
    const QDate lundi = lundiDeSemaine(semaineDebut);
    const QMap<int, InfoEmployeLecture> infos = chargerInfosEmployesOracle();
    const QList<CreneauEmploiTemps> tous = lireTousCreneauxJson();

    for (const CreneauEmploiTemps &c : tous) {
        if (c.semaineDebut != lundi) continue;
        if (idEmployeCible > 0) {
            if (c.idEmploye == idEmployeCible) return true;
        } else if (!posteCible.isEmpty() && posteCible != "Tous les postes") {
            const QString p = infos.contains(c.idEmploye) ? infos[c.idEmploye].poste : c.poste;
            if (p.compare(posteCible, Qt::CaseInsensitive) == 0) return true;
        } else {
            return true;
        }
    }
    return false;
}

bool Employe::genererEmploiTempsSemaine(const QDate &semaineDebut,
                                         const QString &posteCible,
                                         int idEmployeCible,
                                         const QString &modeClassement,
                                         const QString &heureDebutPerso,
                                         const QString &heureFinPerso,
                                         const QList<int> &joursActifs,
                                         const QString &tachePerso,
                                         const QString &adminLogin,
                                         int *nbCreneauxCrees,
                                         QString *erreur)
{
    if (nbCreneauxCrees) *nbCreneauxCrees = 0;
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) {
        if (erreur) *erreur = QStringLiteral("Connexion Oracle fermée.");
        return false;
    }

    const QDate lundi = lundiDeSemaine(semaineDebut);

    // Lecture seule sur EMPLOYE
    QString sqlEmp = "SELECT ID_EMPLOYE, POSTE, NVL(CATEGORIE, 'Plein temps') FROM EMPLOYE";
    if (idEmployeCible > 0) {
        sqlEmp += " WHERE ID_EMPLOYE = :idEmp";
    } else if (!posteCible.isEmpty() && posteCible != "Tous les postes") {
        sqlEmp += " WHERE UPPER(POSTE) = UPPER(:poste)";
    }
    sqlEmp += " ORDER BY POSTE, NOM, PRENOM";

    QSqlQuery qEmp(db);
    qEmp.prepare(sqlEmp);
    if (idEmployeCible > 0)
        qEmp.bindValue(":idEmp", idEmployeCible);
    else if (!posteCible.isEmpty() && posteCible != "Tous les postes")
        qEmp.bindValue(":poste", posteCible);

    if (!qEmp.exec()) {
        if (erreur) *erreur = qEmp.lastError().text();
        return false;
    }

    struct EmpCible { int id; QString poste; QString cat; };
    QList<EmpCible> cibles;
    QSet<int> idsCibles;
    while (qEmp.next()) {
        const int id = qEmp.value(0).toInt();
        cibles.append({id, qEmp.value(1).toString().trimmed(), qEmp.value(2).toString().trimmed()});
        idsCibles.insert(id);
    }

    if (cibles.isEmpty()) {
        if (erreur) *erreur = QStringLiteral("Aucun employé trouvé pour cette sélection.");
        return false;
    }

    QList<CreneauEmploiTemps> tous = lireTousCreneauxJson();
    tous.erase(std::remove_if(tous.begin(), tous.end(), [&](const CreneauEmploiTemps &c) {
        return c.semaineDebut == lundi && idsCibles.contains(c.idEmploye);
    }), tous.end());

    const QStringList joursNoms = joursSemaineDisponibles();
    const QString genPar = adminLogin.trimmed().isEmpty() ? QStringLiteral("Administrateur") : adminLogin.trimmed();
    const QString nowStr = QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm");
    int prochainId = prochainIdEmploiJson(tous);
    int totalCrees = 0;

    for (const EmpCible &emp : cibles) {
        for (int j = 1; j <= 6; ++j) {
            const QDate dateJour = lundi.addDays(j - 1);
            const QString jourNom = joursNoms.value(j - 1);

            QString catTemps = QStringLiteral("Repos");
            QString hDeb;
            QString hFin;
            QString tache = QStringLiteral("Repos hebdomadaire");

            if (modeClassement.startsWith("Classement automatique", Qt::CaseInsensitive)) {
                const ModeleJour m = calculerModeleAuto(emp.poste, emp.cat, j);
                catTemps = m.categorie;
                hDeb = m.debut;
                hFin = m.fin;
                tache = m.tache;
            } else {
                const bool travaille = joursActifs.isEmpty() ? (j <= 5) : joursActifs.contains(j);
                if (travaille) {
                    if (modeClassement.startsWith("Matin")) {
                        catTemps = "Matin"; hDeb = "08:00"; hFin = "12:00";
                    } else if (modeClassement.startsWith("Après-midi")) {
                        catTemps = "Après-midi"; hDeb = "13:00"; hFin = "17:00";
                    } else if (modeClassement.startsWith("Journée complète")) {
                        catTemps = "Journée complète"; hDeb = "08:00"; hFin = "16:00";
                    } else if (modeClassement.startsWith("Équipe Soir")) {
                        catTemps = "Équipe Soir"; hDeb = "14:00"; hFin = "20:00";
                    } else {
                        hDeb = heureDebutPerso;
                        hFin = heureFinPerso;
                        catTemps = classerCreneauHoraire(hDeb, hFin);
                    }
                    tache = tachePerso.trimmed().isEmpty()
                            ? QString("Service %1").arg(emp.poste)
                            : tachePerso.trimmed();
                }
            }

            CreneauEmploiTemps c;
            c.id = prochainId++;
            c.idEmploye = emp.id;
            c.semaineDebut = lundi;
            c.jourDate = dateJour;
            c.jourSemaine = jourNom;
            c.poste = emp.poste;
            c.categorieTemps = catTemps;
            c.heureDebut = hDeb;
            c.heureFin = hFin;
            c.heuresTotal = calculerDureeHeures(hDeb, hFin);
            c.tache = tache;
            c.statut = QStringLiteral("EN_ATTENTE");
            c.generePar = genPar;
            c.dateGeneration = nowStr;
            tous.append(c);
            ++totalCrees;
        }
    }

    if (!ecrireTousCreneauxJson(tous, erreur))
        return false;

    if (nbCreneauxCrees) *nbCreneauxCrees = totalCrees;
    return true;
}

bool Employe::sauvegarderCreneau(const CreneauEmploiTemps &c, QString *erreur)
{
    const QDate lundi = lundiDeSemaine(c.semaineDebut.isValid() ? c.semaineDebut : c.jourDate);
    const QString cat = (c.categorieTemps == "Repos")
                        ? QStringLiteral("Repos")
                        : classerCreneauHoraire(c.heureDebut, c.heureFin, c.categorieTemps);
    const double heures = (cat == "Repos") ? 0.0 : calculerDureeHeures(c.heureDebut, c.heureFin);
    const QString hd = (cat == "Repos") ? QString() : c.heureDebut.trimmed();
    const QString hf = (cat == "Repos") ? QString() : c.heureFin.trimmed();

    QList<CreneauEmploiTemps> tous = lireTousCreneauxJson();
    bool trouve = false;

    for (CreneauEmploiTemps &ex : tous) {
        if ((c.id > 0 && ex.id == c.id) || (ex.idEmploye == c.idEmploye && ex.jourDate == c.jourDate)) {
            ex.categorieTemps = cat;
            ex.heureDebut = hd;
            ex.heureFin = hf;
            ex.heuresTotal = heures;
            ex.tache = c.tache.trimmed();
            ex.statut = QStringLiteral("EN_ATTENTE");
            ex.acceptePar.clear();
            ex.dateAcceptation.clear();
            ex.dateEnvoiEmail.clear();
            trouve = true;
            break;
        }
    }

    if (!trouve) {
        CreneauEmploiTemps n = c;
        n.id = prochainIdEmploiJson(tous);
        n.semaineDebut = lundi;
        if (n.jourSemaine.isEmpty())
            n.jourSemaine = joursSemaineDisponibles().value(qBound(0, c.jourDate.dayOfWeek() - 1, 5));
        n.categorieTemps = cat;
        n.heureDebut = hd;
        n.heureFin = hf;
        n.heuresTotal = heures;
        n.statut = QStringLiteral("EN_ATTENTE");
        n.dateGeneration = QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm");
        if (n.generePar.isEmpty()) n.generePar = QStringLiteral("Administrateur");
        tous.append(n);
    }

    // Toute modification repasse la semaine de cet employé en EN_ATTENTE pour ré-acceptation
    for (CreneauEmploiTemps &ex : tous) {
        if (ex.idEmploye == c.idEmploye && ex.semaineDebut == lundi) {
            ex.statut = QStringLiteral("EN_ATTENTE");
            ex.acceptePar.clear();
            ex.dateAcceptation.clear();
            ex.dateEnvoiEmail.clear();
        }
    }

    return ecrireTousCreneauxJson(tous, erreur);
}

bool Employe::supprimerEmploisEmploye(int idEmploye)
{
    QList<CreneauEmploiTemps> tous = lireTousCreneauxJson();
    const int avant = tous.size();
    tous.erase(std::remove_if(tous.begin(), tous.end(), [idEmploye](const CreneauEmploiTemps &c) {
        return c.idEmploye == idEmploye;
    }), tous.end());
    if (tous.size() == avant) return true;
    return ecrireTousCreneauxJson(tous);
}

bool Employe::accepterEmploiEmploye(int idEmploye, const QDate &semaineDebut, const QString &adminNom, QString *erreur)
{
    const QDate lundi = lundiDeSemaine(semaineDebut);
    const QString adm = adminNom.trimmed().isEmpty() ? QStringLiteral("Administrateur") : adminNom.trimmed();
    const QString nowStr = QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm");

    QList<CreneauEmploiTemps> tous = lireTousCreneauxJson();
    bool modifie = false;
    for (CreneauEmploiTemps &c : tous) {
        if (c.idEmploye == idEmploye && c.semaineDebut == lundi) {
            c.statut = QStringLiteral("ACCEPTE");
            c.acceptePar = adm;
            c.dateAcceptation = nowStr;
            modifie = true;
        }
    }
    if (!modifie) return false;
    return ecrireTousCreneauxJson(tous, erreur);
}

bool Employe::marquerEmploiEnvoye(int idEmploye, const QDate &semaineDebut, QString *erreur)
{
    const QDate lundi = lundiDeSemaine(semaineDebut);
    const QString nowStr = QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm");

    QList<CreneauEmploiTemps> tous = lireTousCreneauxJson();
    bool modifie = false;
    for (CreneauEmploiTemps &c : tous) {
        if (c.idEmploye == idEmploye && c.semaineDebut == lundi
            && (c.statut == "ACCEPTE" || c.statut == "ENVOYE")) {
            c.statut = QStringLiteral("ENVOYE");
            c.dateEnvoiEmail = nowStr;
            modifie = true;
        }
    }
    if (!modifie) return false;
    return ecrireTousCreneauxJson(tous, erreur);
}

QMap<QString, int> Employe::statistiquesEmploiTemps(const QDate &semaineDebut)
{
    QMap<QString, int> stats;
    const QList<CreneauEmploiTemps> creneaux = listerEmploiTempsSemaine(semaineDebut);
    QMap<int, QString> statutParEmp;
    for (const CreneauEmploiTemps &c : creneaux) {
        if (!statutParEmp.contains(c.idEmploye)) {
            statutParEmp.insert(c.idEmploye, c.statut);
        } else {
            QString &st = statutParEmp[c.idEmploye];
            if (c.statut == "REFUSE") st = QStringLiteral("REFUSE");
            else if (c.statut == "EN_ATTENTE" && st != "REFUSE") st = QStringLiteral("EN_ATTENTE");
            else if (c.statut == "ACCEPTE" && st == "ENVOYE") st = QStringLiteral("ACCEPTE");
        }
    }
    for (const QString &st : statutParEmp) {
        stats[st]++;
    }
    return stats;
}

bool Employe::enregistrerPointage(int idEmploye,
                                  const QString &statut,
                                  const QString &heureArrivee,
                                  const QString &heureDepart,
                                  const QString &dateStr,
                                  QString *erreur)
{
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) {
        if (erreur) *erreur = QStringLiteral("Base de données non ouverte.");
        return false;
    }

    const QString dateEffective = dateStr.trimmed().isEmpty()
                                        ? QDate::currentDate().toString("yyyy-MM-dd")
                                        : dateStr.trimmed();

    QSqlQuery maj(db);
    maj.prepare("UPDATE EMPLOYE SET "
                "DATE_PRESENCE = TO_DATE(:date_pres, 'YYYY-MM-DD'), "
                "STATUT_PRESENCE = :statut, "
                "HEURE_ARRIVEE = :arr, "
                "HEURE_DEPART = :dep "
                "WHERE ID_EMPLOYE = :id");
    maj.bindValue(":date_pres", dateEffective);
    maj.bindValue(":statut", statut);
    maj.bindValue(":arr", heureArrivee.trimmed().isEmpty() ? QVariant() : QVariant(heureArrivee.trimmed()));
    maj.bindValue(":dep", heureDepart.trimmed().isEmpty() ? QVariant() : QVariant(heureDepart.trimmed()));
    maj.bindValue(":id", idEmploye);
    if (maj.exec()) {
        db.commit();
        return true;
    }
    if (erreur)
        *erreur = maj.lastError().text();
    return false;
}

// =============================================================================
//  Pointage RFID (Arduino) : partie MÉTIER
// =============================================================================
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
