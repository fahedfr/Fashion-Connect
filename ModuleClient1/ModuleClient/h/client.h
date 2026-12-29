#ifndef CLIENT_H
#define CLIENT_H
#include <QString>
#include <QDate>
#include <QList>
#include <QMap>
#include <QSqlQueryModel>

struct Anniv { QString nom; QDate date; int jours; };

class Client {
public:
    Client() {}
    Client(const QString &id, const QString &nom, const QString &email, const QString &tel,
           const QString &ville, const QString &statut, const QDate &dn, double plafond, double credit);

    QString getId() const { return id; }       QString getNom() const { return nom; }
    QString getEmail() const { return email; } QString getTel() const { return tel; }
    QString getVille() const { return ville; } QString getStatut() const { return statut; }
    QDate getDateNaiss() const { return dateNaiss; }
    double getPlafond() const { return plafond; } double getCredit() const { return credit; }

    // Connexion + table (+ données de test si vide). Réutilise la connexion par défaut si l'équipe en a déjà ouvert une.
    static bool initialiserBase();

    // CRUD
    bool ajouter();
    bool modifier();
    static bool supprimer(const QString &id);
    static bool lire(const QString &id, Client &c);
    static QList<Client> tous();
    static QString prochainId();

    // Métiers basiques
    static QSqlQueryModel *afficher(const QString &recherche, const QString &statut,
                                    const QString &colonneTri, bool croissant);   // recherche + tri
    static QMap<QString, int> statistiques(const QString &critere);               // "STATUT" ou "VILLE"
    static int compter(const QString &statut = "");
    static int nouveaux(int jours);

    // Métiers innovants
    static QList<Anniv> anniversaires(int joursMax);
    static bool verifierCredit(const QString &id, double montant, QString &message);

private:
    QString id, nom, email, tel, ville, statut;
    QDate dateNaiss;
    double plafond = 0, credit = 0;
};
#endif
