#include "client.h"
#include <QSqlQuery>
#include <QSqlDatabase>
#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>
#include <QVariant>
#include <algorithm>

Client::Client(const QString &i, const QString &n, const QString &e, const QString &t,
               const QString &v, const QString &s, const QDate &dn, double p, double c)
    : id(i), nom(n), email(e), tel(t), ville(v), statut(s), dateNaiss(dn), plafond(p), credit(c) {}

bool Client::ajouter()
{
    QSqlQuery q;
    q.prepare("INSERT INTO CLIENTS (ID,NOM,EMAIL,TEL,VILLE,STATUT,DATE_NAISS,PLAFOND,CREDIT,DATE_AJOUT) "
              "VALUES (:id,:nom,:email,:tel,:ville,:statut,TO_DATE(:dn,'YYYY-MM-DD'),:p,:c,TO_DATE(:da,'YYYY-MM-DD'))");
    q.bindValue(":id", id);       q.bindValue(":nom", nom);
    q.bindValue(":email", email); q.bindValue(":tel", tel);
    q.bindValue(":ville", ville); q.bindValue(":statut", statut);
    q.bindValue(":dn", dateNaiss.toString("yyyy-MM-dd"));
    q.bindValue(":p", plafond);   q.bindValue(":c", credit);
    q.bindValue(":da", QDate::currentDate().toString("yyyy-MM-dd"));
    return q.exec();
}

bool Client::modifier()
{
    QSqlQuery q;
    q.prepare("UPDATE CLIENTS SET NOM=:nom,EMAIL=:email,TEL=:tel,VILLE=:ville,STATUT=:statut,"
              "DATE_NAISS=TO_DATE(:dn,'YYYY-MM-DD'),PLAFOND=:p,CREDIT=:c WHERE ID=:id");
    q.bindValue(":id", id);       q.bindValue(":nom", nom);
    q.bindValue(":email", email); q.bindValue(":tel", tel);
    q.bindValue(":ville", ville); q.bindValue(":statut", statut);
    q.bindValue(":dn", dateNaiss.toString("yyyy-MM-dd"));
    q.bindValue(":p", plafond);   q.bindValue(":c", credit);
    return q.exec();
}

bool Client::supprimer(const QString &id)
{
    QSqlQuery q;
    q.prepare("DELETE FROM CLIENTS WHERE ID=:id");
    q.bindValue(":id", id);
    return q.exec();
}

static Client depuisRequete(QSqlQuery &q)
{
    return Client(q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                  q.value(3).toString(), q.value(4).toString(), q.value(5).toString(),
                  QDate::fromString(q.value(6).toString(), "yyyy-MM-dd"),
                  q.value(7).toDouble(), q.value(8).toDouble());
}
static const char *COLS = "ID,NOM,EMAIL,TEL,VILLE,STATUT,TO_CHAR(DATE_NAISS,'YYYY-MM-DD'),PLAFOND,CREDIT";

bool Client::lire(const QString &id, Client &c)
{
    QSqlQuery q;
    q.prepare(QString("SELECT %1 FROM CLIENTS WHERE ID=:id").arg(COLS));
    q.bindValue(":id", id);
    if (!q.exec() || !q.next()) return false;
    c = depuisRequete(q);
    return true;
}

QList<Client> Client::tous()
{
    QList<Client> l;
    QSqlQuery q(QString("SELECT %1 FROM CLIENTS ORDER BY ID").arg(COLS));
    while (q.next()) l.append(depuisRequete(q));
    return l;
}

QString Client::prochainId()
{
    QSqlQuery q("SELECT COUNT(*) FROM CLIENTS");
    int n = q.next() ? q.value(0).toInt() + 1 : 1;
    for (;; ++n) {
        QString id = QString("CLI%1").arg(n, 3, 10, QChar('0'));
        QSqlQuery t;
        t.prepare("SELECT 1 FROM CLIENTS WHERE ID=:id");
        t.bindValue(":id", id);
        t.exec();
        if (!t.next()) return id;
    }
}

QSqlQueryModel *Client::afficher(const QString &recherche, const QString &statut,
                                 const QString &colonneTri, bool croissant)
{
    // colonneTri vient d'une liste fixe (combobox) => pas d'injection
    QString sql = "SELECT ID,NOM,EMAIL,TEL,VILLE,STATUT FROM CLIENTS "
                  "WHERE (UPPER(NOM) LIKE UPPER(:r) OR UPPER(EMAIL) LIKE UPPER(:r) OR TEL LIKE :r OR UPPER(VILLE) LIKE UPPER(:r))";
    if (!statut.isEmpty()) sql += " AND STATUT=:s";
    sql += " ORDER BY " + colonneTri + (croissant ? " ASC" : " DESC");

    QSqlQuery q;
    q.prepare(sql);
    q.bindValue(":r", "%" + recherche + "%");
    if (!statut.isEmpty()) q.bindValue(":s", statut);
    q.exec();

    auto *model = new QSqlQueryModel;
    model->setQuery(std::move(q));
    const QStringList h = {"ID", "Nom complet", "Email", "Téléphone", "Ville", "Statut"};
    for (int i = 0; i < h.size(); ++i) model->setHeaderData(i, Qt::Horizontal, h[i]);
    return model;
}

QMap<QString, int> Client::statistiques(const QString &critere)
{
    QMap<QString, int> res;
    const QString col = (critere == "VILLE") ? "VILLE" : "STATUT";
    QSqlQuery q("SELECT " + col + ", COUNT(*) FROM CLIENTS GROUP BY " + col);
    while (q.next()) res[q.value(0).toString()] = q.value(1).toInt();
    return res;
}

int Client::compter(const QString &statut)
{
    QSqlQuery q;
    q.prepare(statut.isEmpty() ? "SELECT COUNT(*) FROM CLIENTS"
                               : "SELECT COUNT(*) FROM CLIENTS WHERE STATUT=:s");
    if (!statut.isEmpty()) q.bindValue(":s", statut);
    q.exec();
    return q.next() ? q.value(0).toInt() : 0;
}

int Client::nouveaux(int jours)
{
    QSqlQuery q;
    q.prepare("SELECT COUNT(*) FROM CLIENTS WHERE DATE_AJOUT >= TO_DATE(:d,'YYYY-MM-DD')");
    q.bindValue(":d", QDate::currentDate().addDays(-jours).toString("yyyy-MM-dd"));
    q.exec();
    return q.next() ? q.value(0).toInt() : 0;
}

QList<Anniv> Client::anniversaires(int joursMax)
{
    QList<Anniv> res;
    const QDate today = QDate::currentDate();
    QSqlQuery q("SELECT NOM, TO_CHAR(DATE_NAISS,'YYYY-MM-DD') FROM CLIENTS");
    while (q.next()) {
        QDate dn = QDate::fromString(q.value(1).toString(), "yyyy-MM-dd");
        if (!dn.isValid()) continue;
        QDate next(today.year(), dn.month(), dn.day());
        if (!next.isValid()) continue;
        if (next < today) next = next.addYears(1);
        int jours = today.daysTo(next);
        if (jours <= joursMax) res.append({q.value(0).toString(), dn, jours});
    }
    std::sort(res.begin(), res.end(), [](const Anniv &a, const Anniv &b){ return a.jours < b.jours; });
    return res;
}

bool Client::verifierCredit(const QString &id, double montant, QString &message)
{
    Client c;
    if (!lire(id, c)) { message = "Client introuvable."; return false; }
    const double apres = c.credit + montant;
    if (apres > c.plafond) {
        message = QString("Commande REFUSÉE pour %1 : %2 DT dépasse le plafond de %3 DT.")
                      .arg(c.nom).arg(apres).arg(c.plafond);
        return false;
    }
    message = QString("Commande ACCEPTÉE pour %1. Crédit après commande : %2 / %3 DT.")
                  .arg(c.nom).arg(apres).arg(c.plafond);
    return true;
}

bool Client::initialiserBase()
{
    // La connexion Oracle (QODBC) est ouverte une seule fois dans main()
    // par le Singleton Connection : on utilise la connexion par defaut.
    // La table CLIENTS est creee avec le script clients_oracle.sql (SQL Developer).
    QSqlDatabase db = QSqlDatabase::database();
    return db.isValid() && db.isOpen();
}
