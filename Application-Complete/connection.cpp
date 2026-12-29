#include "connection.h"
#include <QSet>
#include <QSqlQuery>
#include <QVariant>

Connection::Connection()
{
    // Vérifier si la connexion par défaut existe déjà pour éviter les doublons
    if (QSqlDatabase::contains(QSqlDatabase::defaultConnection)) {
        db = QSqlDatabase::database(QSqlDatabase::defaultConnection);
    } else {
        db = QSqlDatabase::addDatabase("QODBC");
    }
}

Connection::~Connection()
{
    closeConnection();
}

Connection& Connection::createInstance()
{
    static Connection instance;
    return instance;
}

void Connection::closeConnection()
{
    if (db.isOpen()) {
        db.close();
    }
}

bool Connection::createConnection()
{
    if (db.isOpen()) {
        qDebug() << "Connexion déjà ouverte.";
        return true;
    }

    // Base de l'équipe : DSN ODBC « DS_Projet2A », compte Oracle « projet2a » (sql/01_base_complete.sql y est exécuté).
    // setDatabaseName = le NOM DU DSN ODBC (Panneau ODBC 64 bits), pas le nom de l'utilisateur.
    // Ancien compte de cette version : DSN « RANYME », utilisateur « RANYME ».
    db.setDatabaseName("DS_Projet2A");   // source de données ODBC (64 bits)
    db.setUserName("projet2a");          // utilisateur Oracle commun
    db.setPassword("0000");

    if (db.open()) {
        qDebug() << "Connexion établie avec succès via le DSN : DS_Projet2A";
        creerIndex();
        return true;
    }

    qDebug() << "Échec de la connexion Oracle :" << db.lastError().text();
    return false;
}

// Index sur les colonnes les plus cherchées et triées (clés étrangères, dates, statuts) : Oracle va droit
// aux bonnes lignes au lieu de lire toute la table. Les clés primaires ont déjà le leur.
// Créés une seule fois : aux démarrages suivants, une seule requête voit qu'ils existent.
void Connection::creerIndex()
{
    const QList<QStringList> index = {
        // nom                      table            colonnes
        {"IX_COMMANDE_CLIENT",      "COMMANDE",      "ID_CLIENT"},
        {"IX_COMMANDE_DATE",        "COMMANDE",      "DATE_COMMANDE"},
        {"IX_COMMANDE_STATUT",      "COMMANDE",      "STATUT, DATE_LIVRAISON"},
        {"IX_CONTENIR_PRODUIT",     "CONTENIR",      "ID_PRODUIT"},
        {"IX_LIVRER_EMPLOYE",       "LIVRER",        "ID_EMPLOYE"},
        {"IX_PRODUIT_FOURNISSEUR",  "PRODUIT",       "ID_FOURNISSEUR"},
        {"IX_EQUIPEMENT_EMPLOYE",   "EQUIPEMENT",    "ID_EMPLOYE"},
        {"IX_ACHAT_ARTICLE",        "ACHAT",         "ID_ARTICLE"},
        {"IX_ACHAT_FOURNISSEUR",    "ACHAT",         "ID_FOURNISSEUR"},
        {"IX_DEVIS_CLIENT",         "DEVIS",         "ID_CLIENT"},
    };
    QSet<QString> existants;
    QSqlQuery q(db);
    if (!q.exec("SELECT INDEX_NAME FROM USER_INDEXES")) return;
    while (q.next()) existants.insert(q.value(0).toString().toUpper());
    for (const QStringList &i : index)
        if (!existants.contains(i[0]) && !q.exec(QString("CREATE INDEX %1 ON %2 (%3)").arg(i[0], i[1], i[2])))
            qDebug() << "Index" << i[0] << ":" << q.lastError().text();   // table absente ou colonne déjà indexée : sans gravité
}
