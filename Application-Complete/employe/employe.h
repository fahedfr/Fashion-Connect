#ifndef EMPLOYE_H
#define EMPLOYE_H

// =============================================================================
//  MODULE EMPLOYÉS - partie MÉTIER (code) : classe Employe
//  Un employé = une ligne de la table EMPLOYE. CRUD, règles métier (salaire selon le poste,
//  salaire net), contrôles d'unicité, gestion des emplois du temps (EMPLOI_TEMPS)
//  et toutes les requêtes SQL du module.
//  La partie graphique est dans employeinterface.h / employeinterface.cpp.
// =============================================================================

#include <QDate>
#include <QList>
#include <QMap>
#include <QSqlQuery>
#include <QString>
#include <QStringList>

struct CreneauEmploiTemps {
    int id = 0;
    int idEmploye = 0;
    QString nomComplet;
    QString cin;
    QString poste;
    QString categorieEmploye;
    QString emailEmploye;
    QDate semaineDebut;       // Lundi de la semaine
    QDate jourDate;           // Date précise du créneau
    QString jourSemaine;      // Lundi .. Samedi
    QString categorieTemps;   // Matin, Après-midi, Journée complète, Équipe Soir, Repos, Personnalisé
    QString heureDebut;       // HH:mm (vide si Repos)
    QString heureFin;         // HH:mm (vide si Repos)
    double heuresTotal = 0.0;
    QString tache;            // Affectation / note
    QString statut;           // EN_ATTENTE, ACCEPTE, REFUSE, ENVOYE
    QString generePar;
    QString dateGeneration;
    QString acceptePar;
    QString dateAcceptation;
    QString dateEnvoiEmail;
};

class Employe
{
public:
    // Constructeur par défaut
    Employe();

    // Constructeur avec tous les attributs métier
    Employe(int id,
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
            const QString &motDePasse);

    // --- Getters / Setters ---
    int getId() const { return m_id; }
    void setId(int id) { m_id = id; }

    QString getCin() const { return m_cin; }
    void setCin(const QString &cin) { m_cin = cin; }

    QString getNom() const { return m_nom; }
    void setNom(const QString &nom) { m_nom = nom; }

    QString getPrenom() const { return m_prenom; }
    void setPrenom(const QString &prenom) { m_prenom = prenom; }

    QString getPoste() const { return m_poste; }
    void setPoste(const QString &poste) { m_poste = poste; }

    QString getCategorie() const { return m_categorie; }
    void setCategorie(const QString &categorie) { m_categorie = categorie; }

    QString getTelephone() const { return m_telephone; }
    void setTelephone(const QString &telephone) { m_telephone = telephone; }

    QString getEmail() const { return m_email; }
    void setEmail(const QString &email) { m_email = email; }

    QString getAdresse() const { return m_adresse; }
    void setAdresse(const QString &adresse) { m_adresse = adresse; }

    double getSalaire() const { return m_salaire; }
    void setSalaire(double salaire) { m_salaire = salaire; }

    double getPrime() const { return m_prime; }
    void setPrime(double prime) { m_prime = prime; }

    QDate getDateEmbauche() const { return m_dateEmbauche; }
    void setDateEmbauche(const QDate &date) { m_dateEmbauche = date; }

    QString getLogin() const { return m_login; }
    void setLogin(const QString &login) { m_login = login; }

    QString getMotDePasse() const { return m_motDePasse; }
    void setMotDePasse(const QString &mdp) { m_motDePasse = mdp; }

    // Les mots de passe ne sont jamais écrits en clair dans Oracle : « p2$sel$empreinte » (PBKDF2-SHA256).
    // On ne peut pas retrouver le mot de passe à partir de l'empreinte, seulement vérifier une saisie.
    static QString hacherMotDePasse(const QString &motDePasse);
    static bool motDePasseHache(const QString &enBase);
    static bool motDePasseCorrect(const QString &saisi, const QString &enBase);   // accepte aussi une ancienne fiche en clair

    // --- CRUD ---
    bool ajouter();                // Create
    bool modifier(int id);         // Update
    bool supprimer(int id, QString *erreur = nullptr);   // Delete (refusé s'il a des livraisons ou si c'est le dernier administrateur)
    bool chargerParId(int id);     // Read (un employé)

    // --- Règles métier ---
    static double salaireSelonPoste(const QString &poste);
    static QStringList postesDisponibles();
    static QStringList categoriesDisponibles();
    // Salaire net : salaire + prime
    double calculerSalaireNet(int idEmploye = -1) const;
    static double salaireNetEmploye(int idEmploye);   // même calcul, à partir de l'identifiant seul

    // --- Contrôles et identifiants ---
    static bool assurerSchema();   // vérifie la présence des colonnes EMPLOYE sans modifier le schéma de la base
    static int genererProchainID();
    static bool cinExiste(const QString &cin, int idExclu = -1);
    static bool emailExiste(const QString &email, int idExclu = -1);
    static bool loginExiste(const QString &login, int idExclu = -1);
    static bool utilisateurParLogin(const QString &login, int *idOut, QString *nomOut, QString *posteOut);

    // --- Lectures pour les pages (résultat actif si la requête a réussi) ---
    static QSqlQuery listerTous();              // tableau des employés
    static QSqlQuery listerPourChoix();         // listes déroulantes
    static QSqlQuery statistiquesSalaires();    // tableau de bord
    static QSqlQuery statistiquesParPoste();
    static QSqlQuery prenomNom(int idEmploye);
    static QSqlQuery listerPourExport();        // export CSV / PDF

    // --- Emplois du temps (génération admin, classement, acceptation, envoi e-mail) ---
    static QDate lundiDeSemaine(const QDate &date);
    static QStringList modesClassementTemps();
    static QStringList categoriesTempsDisponibles();
    static QStringList joursSemaineDisponibles();
    static double calculerDureeHeures(const QString &heureDebut, const QString &heureFin);
    static QString classerCreneauHoraire(const QString &heureDebut, const QString &heureFin, const QString &categorieChoisie = "");
    static QList<CreneauEmploiTemps> listerEmploiTempsSemaine(const QDate &semaineDebut, QString *erreur = nullptr);
    static QList<QDate> semainesDisponibles();   // lundis ayant des emplois du temps, triés
    static bool semaineContientEmplois(const QDate &semaineDebut, const QString &posteCible, int idEmployeCible);
    static bool genererEmploiTempsSemaine(const QDate &semaineDebut,
                                          const QString &posteCible,
                                          int idEmployeCible,
                                          const QString &modeClassement,
                                          const QString &heureDebutPerso,
                                          const QString &heureFinPerso,
                                          const QList<int> &joursActifs,
                                          const QString &tachePerso,
                                          const QString &adminLogin,
                                          int *nbCreneauxCrees = nullptr,
                                          QString *erreur = nullptr);
    static bool sauvegarderCreneau(const CreneauEmploiTemps &creneau, QString *erreur = nullptr);
    static bool supprimerEmploisEmploye(int idEmploye);
    static bool accepterEmploiEmploye(int idEmploye, const QDate &semaineDebut, const QString &adminNom, QString *erreur = nullptr);
    static bool marquerEmploiEnvoye(int idEmploye, const QDate &semaineDebut, QString *erreur = nullptr);
    static QMap<QString, int> statistiquesEmploiTemps(const QDate &semaineDebut);
    static bool enregistrerPointage(int idEmploye,
                                    const QString &statut,
                                    const QString &heureArrivee,
                                    const QString &heureDepart,
                                    const QString &dateStr = QString(),
                                    QString *erreur = nullptr);

private:
    // Structure interne de données
    int m_id = 0;
    QString m_cin;
    QString m_nom;
    QString m_prenom;
    QString m_poste;
    QString m_categorie;
    QString m_telephone;
    QString m_email;
    QString m_adresse;
    double m_salaire = 0.0;
    double m_prime = 0.0;
    QDate m_dateEmbauche;
    QString m_login;
    QString m_motDePasse;

};

#endif // EMPLOYE_H
