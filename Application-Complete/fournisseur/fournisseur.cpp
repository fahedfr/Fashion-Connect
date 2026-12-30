#include "fournisseur.h"
#include "connection.h"
#include "langue.h"
#include "produit.h"
#include <QMap>
#include <QRegularExpression>
#include <QSqlQuery>
#include <QVariant>
#include <cmath>
#include <QHash>
#include <QLocale>
#include <QSqlDatabase>

//  MODULE FOURNISSEURS - partie MÉTIER (code) : requêtes SQL de la table FOURNISSEUR

bool Fournisseur::emailValide(const QString &email)
{
    static const QRegularExpression re(
        QStringLiteral("^[A-Za-z0-9._%+\\-]+@[A-Za-z0-9\\-]+(\\.[A-Za-z0-9\\-]+)*\\.[A-Za-z]{2,}$"));
    return re.match(email).hasMatch();
}

QString Fournisseur::drapeauPays(const QString &country)
{
    return country == "Tunisie" ? "tn" : (country == "France" ? "fr" : "cn");
}

namespace {
bool colonneFournisseurExiste(const QString &colonne)
{
    QSqlQuery q(Connection::createInstance().getDatabase());
    q.prepare("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'FOURNISSEUR' AND COLUMN_NAME = ?");
    q.addBindValue(colonne);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}
bool g_localisation = false;   // les colonnes ADRESSE / LATITUDE / LONGITUDE existent
}

void Fournisseur::preparerBase()
{
    QSqlQuery q(Connection::createInstance().getDatabase());
    if (!colonneFournisseurExiste("ADRESSE"))
        q.exec("ALTER TABLE FOURNISSEUR ADD (ADRESSE VARCHAR2(250), LATITUDE NUMBER(10,6), LONGITUDE NUMBER(10,6))");
    // plusieurs numéros dans CONTACT : on laisse plus de place (sans rien perdre)
    q.exec("ALTER TABLE FOURNISSEUR MODIFY (CONTACT VARCHAR2(400))");
    g_localisation = colonneFournisseurExiste("ADRESSE");
}

bool Fournisseur::modifierLocalisation(const QString &code, const QString &adresse, double lat, double lon, QString *err)
{
    if (!g_localisation) preparerBase();
    if (!g_localisation) {
        if (err) *err = "Les colonnes ADRESSE, LATITUDE et LONGITUDE n'existent pas dans la table FOURNISSEUR "
                        "(voir sql/maj_fournisseur_localisation.sql).";
        return false;
    }
    QSqlQuery q(Connection::createInstance().getDatabase());
    q.prepare("UPDATE FOURNISSEUR SET ADRESSE = ?, LATITUDE = ?, LONGITUDE = ? WHERE CODE = ?");
    q.addBindValue(adresse.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(adresse.left(250)));
    q.addBindValue(qIsNaN(lat) ? QVariant(QMetaType::fromType<double>()) : QVariant(lat));
    q.addBindValue(qIsNaN(lon) ? QVariant(QMetaType::fromType<double>()) : QVariant(lon));
    q.addBindValue(code);
    if (!q.exec()) {
        if (err) *err = q.lastError().text();
        return false;
    }
    return true;
}

QString Fournisseur::emailDe(const QString &contact)
{
    static const QRegularExpression reMail("[^@\\s/;,]+@[^@\\s/;,]+\\.[^@\\s/;,]+");
    return reMail.match(contact).captured(0);
}

QStringList Fournisseur::telephonesDe(const QString &contact)
{
    QStringList tels;
    for (const QString &morceau : contact.split('/', Qt::SkipEmptyParts)) {
        const QString t = morceau.trimmed();
        if (t.isEmpty() || t.contains('@')) continue;
        tels << t;
    }
    return tels;
}

QString Fournisseur::composerContact(const QString &email, const QStringList &telephones)
{
    QStringList morceaux;
    if (!email.trimmed().isEmpty()) morceaux << email.trimmed();
    for (const QString &t : telephones)
        if (!t.trimmed().isEmpty()) morceaux << t.trimmed();
    return morceaux.join(" / ");
}

bool Fournisseur::lister(QVector<SupplierData> &out, QVector<int> &ratings, QString *err)
{
    QSqlQuery q(Connection::createInstance().getDatabase());
    const QString colonnesLoc = g_localisation ? ", ADRESSE, LATITUDE, LONGITUDE" : "";
    if (!q.exec("SELECT CODE, NOM, TYPE_FOURNISSEUR, CONTACT, PAYS, STATUT, EVALUATION, DATE_AJOUT" + colonnesLoc +
                " FROM FOURNISSEUR ORDER BY CODE")) {
        if (err) *err = q.lastError().text();
        return false;
    }
    while (q.next()) {
        SupplierData s;
        s.id      = q.value(0).toString();
        s.name    = q.value(1).toString();
        Langue::nomPropre(s.name);
        s.type    = q.value(2).toString();
        s.contact = q.value(3).toString();
        s.country = q.value(4).toString();
        s.status  = q.value(5).toString();
        s.flag    = drapeauPays(s.country);
        s.date    = q.value(7).toDateTime().date();
        if (g_localisation) {
            s.adresse = q.value(8).toString();
            if (!q.value(9).isNull() && !q.value(10).isNull()) {
                s.latitude = q.value(9).toDouble();
                s.longitude = q.value(10).toDouble();
            }
        }
        out.push_back(s);
        ratings.push_back(q.value(6).toInt());
    }
    // Chrono Arduino : temps de production (colonne ajoutée au besoin, lue à part)
    QSqlQuery t(Connection::createInstance().getDatabase());
    if (!t.exec("SELECT CODE, TEMPS_PROD FROM FOURNISSEUR")) {
        QSqlQuery a(Connection::createInstance().getDatabase());
        a.exec("ALTER TABLE FOURNISSEUR ADD (TEMPS_PROD VARCHAR2(8))");
    } else {
        QMap<QString, QString> temps;
        while (t.next()) temps[t.value(0).toString()] = t.value(1).toString();
        for (SupplierData &s : out) s.tempsProd = temps.value(s.id);
    }
    return true;
}

bool Fournisseur::modifierTempsProd(const QString &code, const QString &temps, QString *err)
{
    QSqlQuery q(Connection::createInstance().getDatabase());
    q.prepare("UPDATE FOURNISSEUR SET TEMPS_PROD = ? WHERE CODE = ?");
    q.addBindValue(temps);
    q.addBindValue(code);
    if (!q.exec()) {
        if (err) *err = q.lastError().text();
        return false;
    }
    return true;
}

bool Fournisseur::ajouter(const SupplierData &s, int rating, QString *err)
{
    QSqlQuery q(Connection::createInstance().getDatabase());
    // La table commune n'a ni sequence ni trigger : l'ID est calcule ici (MAX + 1).
    q.prepare("INSERT INTO FOURNISSEUR (ID_FOURNISSEUR, CODE, NOM, TYPE_FOURNISSEUR, CONTACT, PAYS, STATUT, EVALUATION, DATE_AJOUT) "
              "VALUES ((SELECT NVL(MAX(ID_FOURNISSEUR), 0) + 1 FROM FOURNISSEUR), "
              "?, ?, ?, ?, ?, ?, ?, TO_DATE(?, 'YYYY-MM-DD'))");
    q.addBindValue(s.id);
    q.addBindValue(s.name);
    q.addBindValue(s.type);
    q.addBindValue(s.contact);
    q.addBindValue(s.country);
    q.addBindValue(s.status);
    q.addBindValue(rating);
    q.addBindValue(s.date.toString("yyyy-MM-dd"));
    if (!q.exec()) {
        if (err) *err = q.lastError().text();
        return false;
    }
    return true;
}

bool Fournisseur::modifier(const SupplierData &s, QString *err)
{
    QSqlQuery q(Connection::createInstance().getDatabase());
    q.prepare("UPDATE FOURNISSEUR SET NOM = ?, TYPE_FOURNISSEUR = ?, CONTACT = ?, PAYS = ?, STATUT = ? "
              "WHERE CODE = ?");
    q.addBindValue(s.name);
    q.addBindValue(s.type);
    q.addBindValue(s.contact);
    q.addBindValue(s.country);
    q.addBindValue(s.status);
    q.addBindValue(s.id);
    if (!q.exec()) {
        if (err) *err = q.lastError().text();
        return false;
    }
    return true;
}

bool Fournisseur::modifierEvaluation(const QString &code, int rating, QString *err)
{
    QSqlQuery q(Connection::createInstance().getDatabase());
    q.prepare("UPDATE FOURNISSEUR SET EVALUATION = ? WHERE CODE = ?");
    q.addBindValue(rating);
    q.addBindValue(code);
    if (!q.exec()) {
        if (err) *err = q.lastError().text();
        return false;
    }
    return true;
}

bool Fournisseur::supprimer(const QString &code, QString *err)
{
    QSqlQuery q(Connection::createInstance().getDatabase());
    q.prepare("DELETE FROM FOURNISSEUR WHERE CODE = ?");
    q.addBindValue(code);
    if (!q.exec()) {
        if (err) *err = q.lastError().text();
        return false;
    }
    return true;
}

//  ACHATS AUX FOURNISSEURS : table DEMANDE_ACHAT (+ ACHAT.NUMERO_DEMANDE)

namespace {

QVariant texteOuNullAchat(const QString &t)
{
    return t.trimmed().isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(t.trimmed());
}

QString montantAchat(double v) { return QLocale(QLocale::French).toString(v, 'f', 3); }

QString nombreAchat(double v)   // 12 ou 12,5
{
    return QLocale(QLocale::French).toString(v, 'f', v == std::floor(v) ? 0 : 2);
}

bool colonneAchatExiste(const QString &table, const QString &colonne)
{
    QSqlQuery q;
    q.prepare("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = ? AND COLUMN_NAME = ?");
    q.addBindValue(table);
    q.addBindValue(colonne);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

// statut d'une demande d'après ses lignes ACHAT
QString statutDepuisAchats(const QList<LigneAchat> &lignes, const QString &statutEnregistre)
{
    int n = 0, refusees = 0, recues = 0, attente = 0;
    for (const LigneAchat &l : lignes) {
        if (l.idAchat <= 0) continue;
        ++n;
        if (l.statutAchat == "Refusée") ++refusees;
        else if (l.statutAchat == "Reçue") ++recues;
        else if (l.statutAchat == "En attente") ++attente;
    }
    if (n == 0) return statutEnregistre;
    if (refusees == n) return "Refusée";
    if (recues == n - refusees) return "Reçue";
    if (attente == n - refusees) return "Envoyée";
    return "Acceptée";
}

QString statutDemandePour(const QString &statutAchat)
{
    if (statutAchat == "En attente") return "Envoyée";
    return statutAchat;                              // Acceptée, Refusée, Reçue
}

} // namespace

double DemandeAchat::sousTotal() const
{
    double s = 0;
    for (const LigneAchat &l : lignes) s += l.montant();
    return qRound64(s * 1000.0) / 1000.0;
}

double DemandeAchat::montantRemise() const
{
    const double brut = sousTotal();
    const double r = remiseEnPourcent ? brut * qBound(0.0, remise, 100.0) / 100.0 : qBound(0.0, remise, brut);
    return qRound64(r * 1000.0) / 1000.0;
}

double DemandeAchat::total() const
{
    return qRound64((sousTotal() - montantRemise()) * 1000.0) / 1000.0;
}

QString DemandeAchat::remiseTexte() const
{
    if (montantRemise() <= 0) return QString();
    return remiseEnPourcent ? nombreAchat(remise) + " %" : montantAchat(remise) + " DT";
}

QString DemandeAchat::verifier() const
{
    if (idFournisseur <= 0) return "Choisissez le fournisseur.";
    if (lignes.isEmpty()) return "Ajoutez au moins un article à la demande d'achat.";
    for (const LigneAchat &l : lignes) {
        if (l.idArticle <= 0) return "Choisissez l'article de chaque ligne.";
        if (l.quantite <= 0) return QString("Indiquez la quantité de « %1 ».").arg(l.article);
        if (l.prixUnitaire < 0) return QString("Le prix de « %1 » ne peut pas être négatif.").arg(l.article);
    }
    if (remise < 0) return "La remise ne peut pas être négative.";
    if (remiseEnPourcent && remise > 100) return "La remise ne peut pas dépasser 100 %.";
    if (!remiseEnPourcent && remise > sousTotal() + 0.0005) return "La remise ne peut pas dépasser le total.";
    if (!email.trimmed().isEmpty() && !Fournisseur::emailValide(email.trimmed()))
        return "L'adresse e-mail du fournisseur n'est pas valide.";
    if (lignes.size() > 60) return "Trop d'articles dans une seule demande (faites-en deux).";
    return QString();
}

//  Base : DEMANDE_ACHAT + ACHAT.NUMERO_DEMANDE (créées toutes seules si elles manquent)
bool DemandeAchat::preparerBase(QString *erreur)
{
    static bool fait = false;
    if (fait) return true;
    if (!QSqlDatabase::database().isOpen()) return false;
    Stock::preparerBase();                           // ARTICLE_STOCK et ACHAT doivent exister
    fait = true;
    bool ok = true;
    QSqlQuery test;
    if (!test.exec("SELECT NUMERO FROM DEMANDE_ACHAT WHERE 1 = 0")) {
        QSqlQuery c;
        ok = c.exec("CREATE TABLE DEMANDE_ACHAT ("
                    " NUMERO         VARCHAR2(20)  CONSTRAINT PK_DEMANDE_ACHAT PRIMARY KEY,"
                    " ID_FOURNISSEUR NUMBER(10)    CONSTRAINT FK_DEMANDE_ACHAT_FOURN REFERENCES FOURNISSEUR (ID_FOURNISSEUR)"
                    "                              ON DELETE SET NULL,"
                    " FOURNISSEUR    VARCHAR2(100) NOT NULL,"
                    " EMAIL          VARCHAR2(100),"
                    " DATE_DEMANDE   DATE          DEFAULT SYSDATE NOT NULL,"
                    " DATE_LIVRAISON DATE,"
                    " LIGNES         VARCHAR2(2000),"
                    " REMISE         NUMBER(12,3)  DEFAULT 0 NOT NULL,"
                    " REMISE_TYPE    VARCHAR2(2)   DEFAULT '%' NOT NULL,"
                    " TOTAL          NUMBER(12,3)  DEFAULT 0 NOT NULL,"
                    " NOTE           VARCHAR2(400),"
                    " STATUT         VARCHAR2(20)  DEFAULT 'Brouillon' NOT NULL,"
                    " CANAL          VARCHAR2(20),"
                    " DATE_REPONSE   DATE,"
                    " DATE_RECEPTION DATE,"
                    " PAYEE          NUMBER(1)     DEFAULT 0 NOT NULL,"
                    " DATE_PAIEMENT  DATE,"
                    " ORIGINE        VARCHAR2(100),"
                    " CONSTRAINT CK_DEMANDE_ACHAT_REMISE CHECK (REMISE >= 0),"
                    " CONSTRAINT CK_DEMANDE_ACHAT_TYPE CHECK (REMISE_TYPE IN ('%', 'DT')),"
                    " CONSTRAINT CK_DEMANDE_ACHAT_STATUT CHECK (STATUT IN ('Brouillon', UNISTR('Envoy\\00E9e'),"
                    "   UNISTR('Accept\\00E9e'), UNISTR('Refus\\00E9e'), UNISTR('Re\\00E7ue'))))");
        if (!ok) {
            if (erreur) *erreur = c.lastError().text();
            qWarning("DEMANDE_ACHAT : %s", qPrintable(c.lastError().text()));
        }
    }
    if (!colonneAchatExiste("ACHAT", "NUMERO_DEMANDE")) {
        QSqlQuery c;
        if (!c.exec("ALTER TABLE ACHAT ADD (NUMERO_DEMANDE VARCHAR2(20))")) {
            ok = false;
            if (erreur) *erreur = c.lastError().text();
        }
    }
    return ok;
}

QString DemandeAchat::prochainNumero()
{
    QSqlQuery q;
    int n = 1;
    if (q.exec("SELECT NVL(MAX(TO_NUMBER(SUBSTR(NUMERO, 4))), 0) + 1 FROM DEMANDE_ACHAT "
               "WHERE REGEXP_LIKE(NUMERO, '^DA-[0-9]+$')") && q.next())
        n = q.value(0).toInt();
    return QString("DA-%1").arg(n, 3, 10, QChar('0'));
}

//  Listes
QList<QPair<int, QString>> DemandeAchat::fournisseurs()
{
    return Stock::fournisseurs();
}

QString DemandeAchat::contactFournisseur(int idFournisseur)
{
    QSqlQuery q;
    q.prepare("SELECT CONTACT FROM FOURNISSEUR WHERE ID_FOURNISSEUR = ?");
    q.addBindValue(idFournisseur);
    return q.exec() && q.next() ? q.value(0).toString() : QString();
}

QString DemandeAchat::emailFournisseur(int idFournisseur)
{
    return Stock::emailFournisseur(idFournisseur);
}

QList<DemandeAchat::Article> DemandeAchat::articles()
{
    QList<Article> liste;
    QSqlQuery q;
    if (q.exec("SELECT ID_ARTICLE, NOM, TYPE_ARTICLE, COULEUR, UNITE, PRIX_UNITAIRE, QUANTITE, SEUIL, "
               "NVL(ID_FOURNISSEUR, 0) FROM ARTICLE_STOCK ORDER BY TYPE_ARTICLE, NOM"))
        while (q.next())
            liste << Article{q.value(0).toInt(), q.value(1).toString(), q.value(2).toString(), q.value(3).toString(),
                             q.value(4).toString(), q.value(5).toDouble(), q.value(6).toDouble(), q.value(7).toDouble(),
                             q.value(8).toInt()};
    return liste;
}

//  Lecture : les demandes, leurs lignes (ACHAT si envoyée, sinon colonne LIGNES), leur statut
namespace {

// Les achats créés ailleurs (Atelier, page Stock) reçoivent leur demande d'achat : un seul parcours
void rattacherAchats()
{
    QSqlQuery q;
    if (!q.exec("SELECT A.ID_ACHAT, NVL(A.ID_FOURNISSEUR, 0), TO_CHAR(A.DATE_ACHAT, 'YYYY-MM-DD HH24:MI:SS'), A.STATUT, "
                "A.ORIGINE, F.NOM, A.DATE_RECEPTION FROM ACHAT A LEFT JOIN FOURNISSEUR F ON F.ID_FOURNISSEUR = A.ID_FOURNISSEUR "
                "WHERE A.NUMERO_DEMANDE IS NULL ORDER BY A.ID_ACHAT"))
        return;
    struct A { int id, idF; QString date, statut, origine, nom; QDate reception; };
    QList<A> liste;
    while (q.next())
        liste << A{q.value(0).toInt(), q.value(1).toInt(), q.value(2).toString(), q.value(3).toString(),
                   q.value(4).toString(), q.value(5).toString(), q.value(6).toDate()};
    for (const A &a : liste) {
        const QString numero = DemandeAchat::prochainNumero();
        QSqlQuery ins;
        ins.prepare("INSERT INTO DEMANDE_ACHAT (NUMERO, ID_FOURNISSEUR, FOURNISSEUR, EMAIL, DATE_DEMANDE, STATUT, "
                    "DATE_RECEPTION, PAYEE, ORIGINE) VALUES (?, ?, ?, ?, TO_DATE(?, 'YYYY-MM-DD HH24:MI:SS'), ?, "
                    "TO_DATE(?, 'YYYY-MM-DD'), ?, ?)");
        ins.addBindValue(numero);
        ins.addBindValue(a.idF > 0 ? QVariant(a.idF) : QVariant(QMetaType::fromType<int>()));
        ins.addBindValue(a.nom.isEmpty() ? QString("Fournisseur à préciser") : a.nom);
        ins.addBindValue(texteOuNullAchat(a.idF > 0 ? Stock::emailFournisseur(a.idF) : QString()));
        ins.addBindValue(a.date);
        ins.addBindValue(statutDemandePour(a.statut));
        ins.addBindValue(a.reception.isValid() ? QVariant(a.reception.toString("yyyy-MM-dd")) : QVariant(QMetaType::fromType<QString>()));
        ins.addBindValue(a.statut == "Reçue" ? 1 : 0);   // achats déjà reçus avant : réglés
        ins.addBindValue(texteOuNullAchat(a.origine.isEmpty() ? QString("Page Stock") : a.origine.left(100)));
        if (!ins.exec()) continue;
        QSqlQuery up;
        up.prepare("UPDATE ACHAT SET NUMERO_DEMANDE = ? WHERE ID_ACHAT = ?");
        up.addBindValue(numero);
        up.addBindValue(a.id);
        up.exec();
    }
}

QList<DemandeAchat> lireDemandes(const QString &numero)
{
    QHash<int, DemandeAchat::Article> articles;
    for (const DemandeAchat::Article &a : DemandeAchat::articles()) articles.insert(a.id, a);

    // lignes déjà envoyées (table ACHAT)
    QHash<QString, QList<LigneAchat>> lignesAchat;
    {
        QSqlQuery q;
        q.prepare(QString("SELECT ID_ACHAT, ID_ARTICLE, QUANTITE, PRIX_UNITAIRE, STATUT, NUMERO_DEMANDE FROM ACHAT "
                          "WHERE NUMERO_DEMANDE IS NOT NULL%1 ORDER BY ID_ACHAT").arg(numero.isEmpty() ? "" : " AND NUMERO_DEMANDE = ?"));
        if (!numero.isEmpty()) q.addBindValue(numero);
        if (q.exec())
            while (q.next()) {
                LigneAchat l;
                l.idAchat = q.value(0).toInt();
                l.idArticle = q.value(1).toInt();
                l.quantite = q.value(2).toDouble();
                l.prixUnitaire = q.value(3).toDouble();
                l.statutAchat = q.value(4).toString();
                const DemandeAchat::Article a = articles.value(l.idArticle);
                l.article = a.nom.isEmpty() ? QString("Article supprimé") : a.nom;
                l.type = a.type;
                l.couleur = a.couleur;
                l.unite = a.unite;
                lignesAchat[q.value(5).toString()] << l;
            }
    }

    QList<DemandeAchat> liste;
    QSqlQuery q;
    q.prepare(QString("SELECT NUMERO, NVL(ID_FOURNISSEUR, 0), FOURNISSEUR, EMAIL, TO_CHAR(DATE_DEMANDE, 'YYYY-MM-DD HH24:MI:SS'), "
                      "DATE_LIVRAISON, LIGNES, REMISE, REMISE_TYPE, NOTE, STATUT, CANAL, "
                      "TO_CHAR(DATE_REPONSE, 'YYYY-MM-DD HH24:MI:SS'), DATE_RECEPTION, PAYEE, DATE_PAIEMENT, ORIGINE "
                      "FROM DEMANDE_ACHAT%1 ORDER BY DATE_DEMANDE DESC, NUMERO DESC")
                  .arg(numero.isEmpty() ? "" : " WHERE NUMERO = ?"));
    if (!numero.isEmpty()) q.addBindValue(numero);
    if (!q.exec()) return liste;
    while (q.next()) {
        DemandeAchat d;
        d.numero = q.value(0).toString();
        d.idFournisseur = q.value(1).toInt();
        d.fournisseur = q.value(2).toString();
        d.email = q.value(3).toString();
        d.date = QDateTime::fromString(q.value(4).toString(), "yyyy-MM-dd HH:mm:ss");
        d.dateLivraison = q.value(5).toDate();
        d.remise = q.value(7).toDouble();
        d.remiseEnPourcent = q.value(8).toString() != "DT";
        d.note = q.value(9).toString();
        d.statut = q.value(10).toString();
        d.canal = q.value(11).toString();
        d.dateReponse = QDateTime::fromString(q.value(12).toString(), "yyyy-MM-dd HH:mm:ss");
        d.dateReception = q.value(13).toDate();
        d.payee = q.value(14).toInt() != 0;
        d.datePaiement = q.value(15).toDate();
        d.origine = q.value(16).toString();
        if (d.idFournisseur > 0) d.contact = DemandeAchat::contactFournisseur(d.idFournisseur);
        if (lignesAchat.contains(d.numero)) {
            d.lignes = lignesAchat.value(d.numero);
        } else {                                     // brouillon : colonne LIGNES « idArticle|quantité|prix;... »
            for (const QString &partie : q.value(6).toString().split(';', Qt::SkipEmptyParts)) {
                const QStringList c = partie.split('|');
                if (c.size() < 3) continue;
                LigneAchat l;
                l.idArticle = c[0].toInt();
                l.quantite = c[1].toDouble();
                l.prixUnitaire = c[2].toDouble();
                const DemandeAchat::Article a = articles.value(l.idArticle);
                l.article = a.nom.isEmpty() ? QString("Article supprimé") : a.nom;
                l.type = a.type;
                l.couleur = a.couleur;
                l.unite = a.unite;
                if (l.idArticle > 0) d.lignes << l;
            }
        }
        if (d.statut != "Brouillon") d.statut = statutDepuisAchats(d.lignes, d.statut);
        liste << d;
    }
    return liste;
}

bool majStatut(const QString &numero, const QString &statut, const QString &canal, const QString &champDate)
{
    QSqlQuery q;
    q.prepare(QString("UPDATE DEMANDE_ACHAT SET STATUT = ?%1%2 WHERE NUMERO = ?")
                  .arg(canal.isEmpty() ? QString() : QString(", CANAL = ?"),
                       champDate.isEmpty() ? QString() : QString(", %1 = SYSDATE").arg(champDate)));
    q.addBindValue(statut);
    if (!canal.isEmpty()) q.addBindValue(canal.left(20));
    q.addBindValue(numero);
    return q.exec();
}

} // namespace

QList<DemandeAchat> DemandeAchat::lister()
{
    preparerBase();
    rattacherAchats();
    return lireDemandes(QString());
}

bool DemandeAchat::charger(const QString &num)
{
    const QList<DemandeAchat> l = lireDemandes(num);
    if (l.isEmpty()) return false;
    *this = l.first();
    return true;
}

bool DemandeAchat::enregistrer(QString *erreur)
{
    const QString regle = verifier();
    if (!regle.isEmpty()) {
        if (erreur) *erreur = regle;
        return false;
    }
    if (statut != "Brouillon") {
        if (erreur) *erreur = "Cette demande est déjà envoyée au fournisseur : elle ne peut plus être modifiée "
                              "(refusez-la et faites une nouvelle demande).";
        return false;
    }
    if (!date.isValid()) date = QDateTime::currentDateTime();
    if (numero.isEmpty()) numero = prochainNumero();
    QStringList l;
    for (const LigneAchat &x : lignes)
        l << QString("%1|%2|%3").arg(x.idArticle).arg(x.quantite, 0, 'f', 2).arg(x.prixUnitaire, 0, 'f', 3);
    QSqlQuery existe;
    existe.prepare("SELECT COUNT(*) FROM DEMANDE_ACHAT WHERE NUMERO = ?");
    existe.addBindValue(numero);
    const bool dejaLa = existe.exec() && existe.next() && existe.value(0).toInt() > 0;
    QSqlQuery q;
    q.prepare(dejaLa ? "UPDATE DEMANDE_ACHAT SET ID_FOURNISSEUR = ?, FOURNISSEUR = ?, EMAIL = ?, "
                       "DATE_DEMANDE = TO_DATE(?, 'YYYY-MM-DD HH24:MI:SS'), DATE_LIVRAISON = TO_DATE(?, 'YYYY-MM-DD'), "
                       "LIGNES = ?, REMISE = ?, REMISE_TYPE = ?, TOTAL = ?, NOTE = ?, STATUT = 'Brouillon' WHERE NUMERO = ?"
                     : "INSERT INTO DEMANDE_ACHAT (ID_FOURNISSEUR, FOURNISSEUR, EMAIL, DATE_DEMANDE, DATE_LIVRAISON, LIGNES, "
                       "REMISE, REMISE_TYPE, TOTAL, NOTE, STATUT, NUMERO) VALUES (?, ?, ?, TO_DATE(?, 'YYYY-MM-DD HH24:MI:SS'), "
                       "TO_DATE(?, 'YYYY-MM-DD'), ?, ?, ?, ?, ?, 'Brouillon', ?)");
    q.addBindValue(idFournisseur);
    q.addBindValue(fournisseur.left(100));
    q.addBindValue(texteOuNullAchat(email.left(100)));
    q.addBindValue(date.toString("yyyy-MM-dd HH:mm:ss"));
    q.addBindValue(dateLivraison.isValid() ? QVariant(dateLivraison.toString("yyyy-MM-dd")) : QVariant(QMetaType::fromType<QString>()));
    q.addBindValue(l.join(';'));
    q.addBindValue(remise);
    q.addBindValue(remiseEnPourcent ? QString("%") : QString("DT"));
    q.addBindValue(total());
    q.addBindValue(texteOuNullAchat(note.left(400)));
    q.addBindValue(numero);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}

bool DemandeAchat::supprimer(const QString &num, QString *erreur)
{
    DemandeAchat d;
    if (!d.charger(num)) { if (erreur) *erreur = "Demande introuvable."; return false; }
    if (d.statut != "Brouillon" && d.statut != "Refusée") {
        if (erreur) *erreur = "Seule une demande en brouillon ou refusée peut être supprimée.";
        return false;
    }
    for (const LigneAchat &l : d.lignes)
        if (l.idAchat > 0 && !Stock::supprimerAchat(l.idAchat, erreur)) return false;
    QSqlQuery q;
    q.prepare("DELETE FROM DEMANDE_ACHAT WHERE NUMERO = ?");
    q.addBindValue(num);
    if (!q.exec()) { if (erreur) *erreur = q.lastError().text(); return false; }
    return true;
}

//  Parcours : envoyer -> accepter / refuser -> réceptionner -> payer
bool DemandeAchat::envoyer(const QString &num, QString *erreur)
{
    DemandeAchat d;
    if (!d.charger(num)) { if (erreur) *erreur = "Demande introuvable."; return false; }
    if (d.statut != "Brouillon") return true;        // déjà envoyée (nouvel envoi de l'e-mail)
    const QString regle = d.verifier();
    if (!regle.isEmpty()) { if (erreur) *erreur = regle; return false; }
    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();                                // tout ou rien : sinon un nouvel essai doublerait les achats
    for (const LigneAchat &l : d.lignes) {
        AchatFournisseur a;
        a.idArticle = l.idArticle;
        a.idFournisseur = d.idFournisseur;
        a.quantite = l.quantite;
        a.prixUnitaire = l.prixUnitaire;
        a.origine = "Demande d'achat " + num;
        const int id = Stock::creerAchat(a, erreur);
        if (id <= 0) { db.rollback(); return false; }
        QSqlQuery up;
        up.prepare("UPDATE ACHAT SET NUMERO_DEMANDE = ? WHERE ID_ACHAT = ?");
        up.addBindValue(num);
        up.addBindValue(id);
        if (!up.exec()) {
            if (erreur) *erreur = up.lastError().text();
            db.rollback();
            return false;
        }
    }
    if (!majStatut(num, "Envoyée", QString(), QString()) || !db.commit()) {
        if (erreur) *erreur = "La base n'a pas confirmé l'enregistrement : rien n'a été changé. Réessayez.";
        db.rollback();
        return false;
    }
    return true;
}

bool DemandeAchat::accepter(const QString &num, const QString &canalReponse, QString *erreur)
{
    DemandeAchat d;
    if (!d.charger(num)) { if (erreur) *erreur = "Demande introuvable."; return false; }
    if (d.statut == "Acceptée" || d.statut == "Reçue") return true;
    if (d.statut == "Refusée") { if (erreur) *erreur = "Cette demande a été refusée."; return false; }
    if (d.statut == "Brouillon" && (!envoyer(num, erreur) || !d.charger(num))) return false;
    for (const LigneAchat &l : d.lignes)
        if (l.statutAchat == "En attente" && !Stock::changerStatutAchat(l.idAchat, "Acceptée", erreur)) return false;
    return majStatut(num, "Acceptée", canalReponse, "DATE_REPONSE");
}

bool DemandeAchat::refuser(const QString &num, const QString &canalReponse, QString *erreur)
{
    DemandeAchat d;
    if (!d.charger(num)) { if (erreur) *erreur = "Demande introuvable."; return false; }
    if (d.statut == "Refusée") return true;
    if (d.statut == "Acceptée" || d.statut == "Reçue") {
        if (erreur) *erreur = "Cette demande est déjà acceptée par le fournisseur.";
        return false;
    }
    for (const LigneAchat &l : d.lignes)
        if (l.statutAchat == "En attente" && !Stock::changerStatutAchat(l.idAchat, "Refusée", erreur)) return false;
    return majStatut(num, "Refusée", canalReponse, "DATE_REPONSE");
}

bool DemandeAchat::receptionner(const QString &num, QString *erreur)
{
    DemandeAchat d;
    if (!d.charger(num)) { if (erreur) *erreur = "Demande introuvable."; return false; }
    if (d.statut == "Reçue") return true;
    if (d.statut != "Acceptée") {
        if (erreur) *erreur = "La marchandise se réceptionne quand le fournisseur a accepté la commande.";
        return false;
    }
    for (const LigneAchat &l : d.lignes)
        if (l.statutAchat == "Acceptée" && !Stock::changerStatutAchat(l.idAchat, "Reçue", erreur)) return false;
    return majStatut(num, "Reçue", QString(), "DATE_RECEPTION");
}

bool DemandeAchat::payer(const QString &num, QString *erreur)
{
    DemandeAchat d;
    if (!d.charger(num)) { if (erreur) *erreur = "Demande introuvable."; return false; }
    if (d.statut != "Reçue") { if (erreur) *erreur = "La facture se règle après la réception."; return false; }
    QSqlQuery q;
    q.prepare("UPDATE DEMANDE_ACHAT SET PAYEE = 1, DATE_PAIEMENT = SYSDATE WHERE NUMERO = ?");
    q.addBindValue(num);
    if (!q.exec()) { if (erreur) *erreur = q.lastError().text(); return false; }
    return true;
}

//  Page web ouverte par le fournisseur (lien de l'e-mail) : accepter ou refuser la commande
QString DemandeAchat::pageWeb(const DemandeAchat &d, const QString &lienAction, const QString &message)
{
    const QString ok = "<svg width='18' height='18' viewBox='0 0 24 24' style='vertical-align:-3px;margin-right:8px'>"
                       "<path d='M4 12.5l5 5L20 6.5' fill='none' stroke='currentColor' stroke-width='3' stroke-linecap='round' "
                       "stroke-linejoin='round'/></svg>";
    const QString non = "<svg width='16' height='16' viewBox='0 0 24 24' style='vertical-align:-2px;margin-right:8px'>"
                        "<path d='M6 6l12 12M18 6L6 18' fill='none' stroke='currentColor' stroke-width='3' stroke-linecap='round'/></svg>";
    QString lignes;
    for (const LigneAchat &l : d.lignes)
        lignes += QString("<div class='ligne'><div><b>%1</b><br><span class='gris'>%2</span></div>"
                          "<div class='droite'>%3 %4 × %5 DT<br><b>%6 DT</b></div></div>")
                      .arg(l.article.toHtmlEscaped(), QStringList{l.type, l.couleur}.filter(QRegularExpression("\\S")).join(" · ").toHtmlEscaped(),
                           nombreAchat(l.quantite), l.unite.toHtmlEscaped(), montantAchat(l.prixUnitaire), montantAchat(l.montant()));
    QString remiseHtml;
    if (d.montantRemise() > 0)
        remiseHtml = QString("<div class='tot'><span>Remise %1</span><span class='vert'>&minus; %2 DT</span></div>")
                         .arg(d.remiseTexte().toHtmlEscaped(), montantAchat(d.montantRemise()));
    QString etat;
    if (d.statut == "Acceptée" || d.statut == "Reçue")
        etat = QString("<div class='ok'>%1Commande acceptée%2. Merci !</div>")
                   .arg(ok, d.dateReponse.isValid() ? " le " + d.dateReponse.toString("dd/MM/yyyy à HH:mm") : QString());
    else if (d.statut == "Refusée")
        etat = "<div class='non'>Cette commande a été refusée.</div>";
    else
        etat = QString("<p>Pouvez-vous livrer cette commande%1 ?</p>"
                       "<button class='b oui' onclick=\"rep('accepter')\">%2Accepter la commande</button>"
                       "<button class='b non2' onclick=\"rep('refuser')\">%3Refuser</button>")
                   .arg(d.dateLivraison.isValid() ? " pour le <b>" + d.dateLivraison.toString("dd/MM/yyyy") + "</b>" : QString(), ok, non);
    return QString(
        "<!doctype html><html lang='fr'><head><meta charset='utf-8'>"
        "<meta name='viewport' content='width=device-width,initial-scale=1'><title>Demande d'achat %1</title><style>"
        "body{margin:0;font-family:'DS Manrope','Segoe UI',Roboto,Arial,sans-serif;background:#FAF6EF;color:#16363A}"
        "header{background:linear-gradient(90deg,#0F6F74,#13878A);color:#fff;padding:20px 18px;border-bottom:5px solid #E2712B}"
        "h1{margin:0;font-family:'DS Playfair',Georgia,serif;font-size:22px}main{padding:16px;max-width:620px;margin:auto}"
        ".carte{background:#fff;border:1px solid #EAE2D5;border-radius:14px;padding:14px 16px;margin-bottom:14px}"
        ".ligne{display:flex;justify-content:space-between;gap:10px;padding:10px 0;border-bottom:1px solid #EAE2D5}"
        ".droite{text-align:right;white-space:nowrap}.gris{color:#4B6461;font-size:14px}.vert{color:#13878A;font-weight:bold}"
        ".tot{display:flex;justify-content:space-between;padding:6px 0}"
        ".grand{background:#0F6F74;color:#fff;border-radius:12px;padding:14px 16px;display:flex;justify-content:space-between;"
        "font-size:20px;font-weight:bold;margin-top:8px}"
        ".b{display:block;width:100%;border:0;border-radius:12px;padding:15px;font-size:17px;font-weight:bold;margin:10px 0;cursor:pointer}"
        ".oui{background:#13878A;color:#fff}.non2{background:#fff;color:#B4432F;border:2px solid #B4432F}"
        ".ok{background:#E2EEE4;border-radius:12px;padding:14px;color:#3F7A58}"
        ".non{background:#F6E1DA;border-radius:12px;padding:14px;color:#B4432F}"
        ".msg{background:#FBEADB;border-left:4px solid #E2712B;padding:12px;border-radius:8px;margin-bottom:14px}"
        "</style></head><body><header><h1>DAR EL SAN3AA</h1>Demande d'achat %1 · %2</header><main>%3"
        "<div class='carte'>Pour : <b>%4</b></div>"
        "<div class='carte'>%5<div class='tot'><span>Total avant remise</span><span>%6 DT</span></div>%7"
        "<div class='grand'><span>Total après remise</span><span>%8 DT</span></div></div>"
        "<div class='carte'>%9</div></main>"
        "<script>function rep(a){if(a=='refuser'&&!confirm('Refuser cette commande ?'))return;"
        "document.querySelectorAll('.b').forEach(function(b){b.disabled=true});"
        "fetch('%10/'+a,{method:'POST',body:a}).then(function(r){return r.text()}).then(function(t){"
        "if(t=='OK')location.href='%10?ok='+a;else{alert(t);location.reload()}})"
        ".catch(function(){alert('Connexion impossible, réessayez.');location.reload()})}</script></body></html>")
        .arg(d.numero.toHtmlEscaped(), d.date.toString("dd/MM/yyyy HH:mm"),
             message.isEmpty() ? QString() : "<div class='msg'>" + message + "</div>", d.fournisseur.toHtmlEscaped(), lignes,
             montantAchat(d.sousTotal()), remiseHtml, montantAchat(d.total()), etat)
        .arg(lienAction);
}

//  MODULE STOCK - partie MÉTIER (code) : toutes les requêtes SQL du module
//  (articles achetés, achats au fournisseur, stock des produits par couleur et par taille)

const QStringList Stock::TYPES = {"Tissu", "Fil", "Bouton", "Fermeture", "Accessoire", "Emballage",
                                  "Fourniture", "Produit d'entretien", "Pièce d'équipement"};
const QStringList Stock::UNITES = {"m", "pièce", "bobine", "kg", "litre"};
const QStringList Stock::TAILLES = {"XS", "S", "M", "L", "XL", "XXL"};
const QStringList Stock::STATUTS_ACHAT = {"En attente", "Acceptée", "Refusée", "Reçue"};

namespace {

bool executer(const QString &sql, QString *erreur)
{
    QSqlQuery q;
    if (q.exec(sql)) return true;
    if (erreur) *erreur = q.lastError().text();
    qWarning("Stock : %s", qPrintable(q.lastError().text()));
    return false;
}

bool tableExiste(const QString &table)
{
    QSqlQuery q;
    return q.exec("SELECT 1 FROM " + table + " WHERE 1 = 0");
}

int prochainId(const QString &table, const QString &colonne)
{
    QSqlQuery q;
    if (q.exec(QString("SELECT NVL(MAX(%1), 0) + 1 FROM %2").arg(colonne, table)) && q.next())
        return q.value(0).toInt();
    return 1;
}

QVariant entierOuNull(int v) { return v > 0 ? QVariant(v) : QVariant(QMetaType::fromType<int>()); }

} // namespace

//  Tables du module (créées une seule fois, sans toucher aux autres tables)
bool Stock::preparerBase(QString *erreur)
{
    static bool fait = false;
    if (fait) return true;
    if (!QSqlDatabase::database().isOpen()) return false;
    fait = true;
    bool ok = true;
    if (!tableExiste("ARTICLE_STOCK"))
        ok &= executer("CREATE TABLE ARTICLE_STOCK ("
                       " ID_ARTICLE     NUMBER(10)    CONSTRAINT PK_ARTICLE_STOCK PRIMARY KEY,"
                       " NOM            VARCHAR2(100) NOT NULL,"
                       " TYPE_ARTICLE   VARCHAR2(30)  NOT NULL,"
                       " COULEUR        VARCHAR2(40),"
                       " UNITE          VARCHAR2(15)  NOT NULL,"
                       " QUANTITE       NUMBER(12,2)  DEFAULT 0 NOT NULL,"
                       " SEUIL          NUMBER(12,2)  DEFAULT 0 NOT NULL,"
                       " PRIX_UNITAIRE  NUMBER(10,3)  DEFAULT 0 NOT NULL,"
                       " ID_FOURNISSEUR NUMBER(10),"
                       " CONSTRAINT FK_ARTICLE_FOURNISSEUR FOREIGN KEY (ID_FOURNISSEUR)"
                       "   REFERENCES FOURNISSEUR (ID_FOURNISSEUR) ON DELETE SET NULL,"
                       " CONSTRAINT CK_ARTICLE_QUANTITE CHECK (QUANTITE >= 0),"
                       " CONSTRAINT CK_ARTICLE_SEUIL CHECK (SEUIL >= 0),"
                       " CONSTRAINT CK_ARTICLE_PRIX CHECK (PRIX_UNITAIRE >= 0))", erreur);
    if (!tableExiste("ACHAT"))
        ok &= executer("CREATE TABLE ACHAT ("
                       " ID_ACHAT       NUMBER(10)    CONSTRAINT PK_ACHAT PRIMARY KEY,"
                       " ID_ARTICLE     NUMBER(10)    NOT NULL,"
                       " ID_FOURNISSEUR NUMBER(10),"
                       " QUANTITE       NUMBER(12,2)  NOT NULL,"
                       " PRIX_UNITAIRE  NUMBER(10,3)  DEFAULT 0 NOT NULL,"
                       " DATE_ACHAT     DATE          DEFAULT SYSDATE NOT NULL,"
                       " DATE_RECEPTION DATE,"
                       " STATUT         VARCHAR2(20)  NOT NULL,"
                       " ORIGINE        VARCHAR2(100),"
                       " CONSTRAINT FK_ACHAT_ARTICLE FOREIGN KEY (ID_ARTICLE)"
                       "   REFERENCES ARTICLE_STOCK (ID_ARTICLE) ON DELETE CASCADE,"
                       " CONSTRAINT FK_ACHAT_FOURNISSEUR FOREIGN KEY (ID_FOURNISSEUR)"
                       "   REFERENCES FOURNISSEUR (ID_FOURNISSEUR) ON DELETE SET NULL,"
                       " CONSTRAINT CK_ACHAT_QUANTITE CHECK (QUANTITE > 0),"
                       " CONSTRAINT CK_ACHAT_STATUT CHECK (STATUT IN ('En attente', UNISTR('Accept\\00E9e'),"
                       "   UNISTR('Refus\\00E9e'), UNISTR('Re\\00E7ue'))))", erreur);
    return ok;
}

//  1) ARTICLES
QVector<ArticleStock> Stock::articles()
{
    QVector<ArticleStock> liste;
    QSqlQuery q;
    if (!q.exec("SELECT a.ID_ARTICLE, a.NOM, a.TYPE_ARTICLE, a.COULEUR, a.UNITE, a.QUANTITE, a.SEUIL, "
                "a.PRIX_UNITAIRE, NVL(a.ID_FOURNISSEUR, 0), f.NOM FROM ARTICLE_STOCK a "
                "LEFT JOIN FOURNISSEUR f ON f.ID_FOURNISSEUR = a.ID_FOURNISSEUR ORDER BY a.TYPE_ARTICLE, a.NOM"))
        return liste;
    while (q.next()) {
        ArticleStock a;
        a.id = q.value(0).toInt();
        a.nom = q.value(1).toString();
        a.type = q.value(2).toString();
        a.couleur = q.value(3).toString();
        a.unite = q.value(4).toString();
        a.quantite = q.value(5).toDouble();
        a.seuil = q.value(6).toDouble();
        a.prixUnitaire = q.value(7).toDouble();
        a.idFournisseur = q.value(8).toInt();
        a.fournisseur = q.value(9).toString();
        liste.append(a);
    }
    return liste;
}

bool Stock::changerQuantite(int idArticle, double delta, QString *erreur)
{
    QSqlQuery q;
    q.prepare("UPDATE ARTICLE_STOCK SET QUANTITE = QUANTITE + ? WHERE ID_ARTICLE = ? AND QUANTITE + ? >= 0");
    q.addBindValue(delta);
    q.addBindValue(idArticle);
    q.addBindValue(delta);
    if (q.exec() && q.numRowsAffected() > 0) return true;
    if (erreur) *erreur = q.lastError().text().isEmpty() ? QString("Quantité insuffisante dans le stock.")
                                                        : q.lastError().text();
    return false;
}

//  2) ACHATS AU FOURNISSEUR
QVector<AchatFournisseur> Stock::achats()
{
    QVector<AchatFournisseur> liste;
    QSqlQuery q;
    if (!q.exec("SELECT h.ID_ACHAT, h.ID_ARTICLE, NVL(h.ID_FOURNISSEUR, 0), a.NOM, a.UNITE, f.NOM, h.QUANTITE, "
                "h.PRIX_UNITAIRE, h.DATE_ACHAT, h.DATE_RECEPTION, h.STATUT, h.ORIGINE FROM ACHAT h "
                "JOIN ARTICLE_STOCK a ON a.ID_ARTICLE = h.ID_ARTICLE "
                "LEFT JOIN FOURNISSEUR f ON f.ID_FOURNISSEUR = h.ID_FOURNISSEUR "
                "ORDER BY h.DATE_ACHAT DESC, h.ID_ACHAT DESC"))
        return liste;
    while (q.next()) {
        AchatFournisseur a;
        a.id = q.value(0).toInt();
        a.idArticle = q.value(1).toInt();
        a.idFournisseur = q.value(2).toInt();
        a.article = q.value(3).toString();
        a.unite = q.value(4).toString();
        a.fournisseur = q.value(5).toString();
        a.quantite = q.value(6).toDouble();
        a.prixUnitaire = q.value(7).toDouble();
        a.date = q.value(8).toDate();
        a.dateReception = q.value(9).toDate();
        a.statut = q.value(10).toString();
        a.origine = q.value(11).toString();
        liste.append(a);
    }
    return liste;
}

int Stock::creerAchat(const AchatFournisseur &a, QString *erreur)
{
    if (a.idArticle <= 0) {
        if (erreur) *erreur = "Choisissez l'article à commander.";
        return 0;
    }
    if (a.quantite <= 0) {
        if (erreur) *erreur = "La quantité commandée doit être positive.";
        return 0;
    }
    const int id = prochainId("ACHAT", "ID_ACHAT");
    QSqlQuery q;
    q.prepare("INSERT INTO ACHAT (ID_ACHAT, ID_ARTICLE, ID_FOURNISSEUR, QUANTITE, PRIX_UNITAIRE, DATE_ACHAT, "
              "STATUT, ORIGINE) VALUES (?, ?, ?, ?, ?, SYSDATE, ?, ?)");
    q.addBindValue(id);
    q.addBindValue(a.idArticle);
    q.addBindValue(entierOuNull(a.idFournisseur));
    q.addBindValue(a.quantite);
    q.addBindValue(a.prixUnitaire);
    q.addBindValue(QString("En attente"));
    q.addBindValue(a.origine);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return 0;
    }
    return id;
}

QStringList Stock::statutsSuivants(const QString &statut)
{
    if (statut == "En attente") return {"Acceptée", "Refusée"};
    if (statut == "Acceptée") return {"Reçue"};
    return {};                                       // Refusée, Reçue : terminé
}

bool Stock::changerStatutAchat(int idAchat, const QString &statut, QString *erreur)
{
    AchatFournisseur achat;
    for (const AchatFournisseur &a : achats())
        if (a.id == idAchat) achat = a;
    if (achat.id == 0) {
        if (erreur) *erreur = "Achat introuvable.";
        return false;
    }
    if (!statutsSuivants(achat.statut).contains(statut)) {
        if (erreur) *erreur = QString("Un achat « %1 » ne peut pas passer à « %2 ».").arg(achat.statut, statut);
        return false;
    }
    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();
    QSqlQuery q;
    q.prepare("UPDATE ACHAT SET STATUT = ?, DATE_RECEPTION = CASE WHEN ? = 1 THEN SYSDATE ELSE DATE_RECEPTION END "
              "WHERE ID_ACHAT = ? AND STATUT = ?");   // pas déjà traité ailleurs (sinon stock compté deux fois)
    q.addBindValue(statut);
    q.addBindValue(statut == "Reçue" ? 1 : 0);
    q.addBindValue(idAchat);
    q.addBindValue(achat.statut);
    if (!q.exec() || q.numRowsAffected() <= 0) {
        if (erreur) *erreur = q.lastError().isValid() ? q.lastError().text() : QString("Achat introuvable.");
        db.rollback();
        return false;
    }
    if (statut == "Reçue") {                         // la marchandise entre dans le stock (+ dernier prix)
        QSqlQuery s;
        s.prepare("UPDATE ARTICLE_STOCK SET QUANTITE = QUANTITE + ?, "
                  "PRIX_UNITAIRE = CASE WHEN ? > 0 THEN ? ELSE PRIX_UNITAIRE END WHERE ID_ARTICLE = ?");
        s.addBindValue(achat.quantite);
        s.addBindValue(achat.prixUnitaire);
        s.addBindValue(achat.prixUnitaire);
        s.addBindValue(achat.idArticle);
        if (!s.exec()) {
            if (erreur) *erreur = s.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

bool Stock::supprimerAchat(int idAchat, QString *erreur)
{
    QSqlQuery q;
    q.prepare("DELETE FROM ACHAT WHERE ID_ACHAT = ? AND STATUT IN (?, ?)");
    q.addBindValue(idAchat);
    q.addBindValue(QString("En attente"));
    q.addBindValue(QString("Refusée"));
    if (q.exec() && q.numRowsAffected() > 0) return true;
    if (erreur) *erreur = "Seul un achat en attente ou refusé peut être supprimé (un achat accepté ou reçu reste dans l'historique).";
    return false;
}

//  Listes et outils
QList<QPair<int, QString>> Stock::fournisseurs()
{
    QList<QPair<int, QString>> liste;
    QSqlQuery q;
    if (q.exec("SELECT ID_FOURNISSEUR, NOM FROM FOURNISSEUR ORDER BY NOM"))
        while (q.next()) liste.append({q.value(0).toInt(), q.value(1).toString()});
    return liste;
}

QString Stock::emailFournisseur(int idFournisseur)
{
    QSqlQuery q;
    q.prepare("SELECT CONTACT FROM FOURNISSEUR WHERE ID_FOURNISSEUR = ?");
    q.addBindValue(idFournisseur);
    if (!q.exec() || !q.next()) return QString();
    static const QRegularExpression reMail("[^@\\s/;,]+@[^@\\s/;,]+\\.[^@\\s/;,]+");
    return reMail.match(q.value(0).toString()).captured(0);
}
