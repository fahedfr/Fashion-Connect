#include "connection.h"

// Ctor
// Initialise l'attribut `db` avec le driver ODBC.
// On le fait dans le constructeur pour que `db` soit stocké dans le Singleton.
// Cela signifie que la même instance de `QSqlDatabase` sera utilisée partout dans l'application
// via le Singleton, au lieu de créer une nouvelle connexion à chaque fois.
Connection::Connection() {
    db = QSqlDatabase::addDatabase("QODBC");
}

//Dtor
// Ferme la connexion si elle est encore ouverte lorsque l'objet est détruit
Connection::~Connection() {
    if (db.isOpen())
        db.close(); // Libère proprement les ressources
}

// --- Accès à l'instance unique du Singleton ---
// Utilise la technique "Meyers Singleton" : instance statique locale
// Elle est créée la première fois qu'on appelle createInstance()
// et reste vivante pendant toute la durée du programme (thread-safe en C++11+)
Connection& Connection::createInstance() {
    static Connection instance;  // Instance unique du Singleton
    return instance; // Retourne une référence à cette instance
}


bool Connection::createConnection() {
    // ==================== A MODIFIER (3 lignes) ====================
    const QString SOURCE_ODBC  = "projet2A";  // nom de la source de donnees ODBC (DSN) creee sous Windows
    const QString UTILISATEUR  = "ali";    // login Oracle (ex: system ou le user cree pour le projet)
    const QString MOT_DE_PASSE = "123456";      // mot de passe Oracle
    // ===============================================================

    db.setDatabaseName(SOURCE_ODBC);
    db.setUserName(UTILISATEUR);
    db.setPassword(MOT_DE_PASSE);

    if (db.open()) {
        qDebug() << "Connexion etablie";
        return true;
    }

    qDebug() << "Echec de la connexion :" << db.lastError().text();
    return false;
}
