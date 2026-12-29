#ifndef CONNECTION_H
#define CONNECTION_H

#include <QSqlDatabase>
#include <QSqlError>
#include <QDebug>
#include <QStringList>

/*
 * Classe Connection
 * Implémentation du pattern Singleton (Meyers Singleton) pour gérer
 * la connexion unique à la base de données Oracle via le pilote QODBC.
 */
class Connection
{
public:
    // Accès à l'instance unique du Singleton
    static Connection& createInstance();

    // Méthode pour établir la connexion avec Oracle
    bool createConnection();

    // Alias souvent utilisé dans les ateliers ESPRIT
    bool createconnect() { return createConnection(); }

    // Fermeture de la connexion
    void closeConnection();

    // Récupérer la base de données
    QSqlDatabase getDatabase() const { return db; }

    // Constructeur public autorisé si instanciation directe (compatibilité)
    Connection();
    ~Connection();

private:
    QSqlDatabase db;
    void creerIndex();   // recherches et tris plus rapides

    // Suppression de la copie pour respecter le Singleton
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
};

#endif // CONNECTION_H
