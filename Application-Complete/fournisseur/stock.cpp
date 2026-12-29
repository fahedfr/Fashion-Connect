// =============================================================================
//  MODULE STOCK - partie MÉTIER (code) : toutes les requêtes SQL du module
//  (articles achetés, achats au fournisseur, stock des produits par couleur et par taille)
// =============================================================================
#include "stock.h"
#include "produit.h"

#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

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

// -----------------------------------------------------------------------------
//  Tables du module (créées une seule fois, sans toucher aux autres tables)
// -----------------------------------------------------------------------------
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

// -----------------------------------------------------------------------------
//  1) ARTICLES
// -----------------------------------------------------------------------------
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

// -----------------------------------------------------------------------------
//  2) ACHATS AU FOURNISSEUR
// -----------------------------------------------------------------------------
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

// -----------------------------------------------------------------------------
//  Listes et outils
// -----------------------------------------------------------------------------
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

