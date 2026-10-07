#include "authentification.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QUuid>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

static constexpr int ITERATIONS_PBKDF2 = 60000;
// Numéro de version du fichier : un fichier d'une ancienne version (autres comptes de démonstration)
// est remplacé par les employés de démonstration actuels au démarrage.
static constexpr int VERSION_DONNEES = 3;

Authentification::Authentification(const QString &f) : fichier(f)
{
    if (fichier.isEmpty()) {
        const QString dossier = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dossier);
        fichier = dossier + "/darsan3a_employes.json";
    }
    fichierSessions = QFileInfo(fichier).absolutePath() + "/darsan3a_connexions.json";
    charger();
    if (liste.isEmpty())              // 1er lancement : employés de démonstration
        donneesDeDemonstration();
}

// =============================================================================
// Hachage
// =============================================================================
QByteArray Authentification::hacher(const QString &secret, const QByteArray &sel)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, secret.toUtf8(), sel, ITERATIONS_PBKDF2, 32);
}

bool Authentification::egales(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size() || a.isEmpty()) return false;
    unsigned char diff = 0;
    for (int i = 0; i < a.size(); ++i) diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}

static QByteArray selAleatoire()
{
    QByteArray sel(16, Qt::Uninitialized);
    for (int i = 0; i < sel.size(); ++i) sel[i] = char(QRandomGenerator::system()->bounded(256));
    return sel;
}

void Authentification::definirMotDePasse(FicheEmploye &f, const QString &motDePasse)
{
    f.sel = selAleatoire();
    f.empreinte = hacher(motDePasse, f.sel);
    f.essaisEchoues = 0;
    f.bloque = false;
}

bool Authentification::motDePasseValide(const QString &mdp, QString *raison)
{
    QString r;
    if (mdp.length() < 8) r = QString::fromUtf8("Le mot de passe doit contenir au moins 8 caractères.");
    else if (!mdp.contains(QRegularExpression("[A-Za-z]")) || !mdp.contains(QRegularExpression("[0-9]")))
        r = QString::fromUtf8("Le mot de passe doit contenir au moins une lettre et un chiffre.");
    if (raison) *raison = r;
    return r.isEmpty();
}

// =============================================================================
// Connexion : le mot de passe saisi est haché avec le sel du compte puis comparé
// =============================================================================
Authentification::Connexion Authentification::connecter(const QString &identifiant, const QString &motDePasse, int *essaisRestants)
{
    if (essaisRestants) *essaisRestants = ESSAIS_MAX;
    FicheEmploye *f = trouverModifiable(identifiant);
    if (!f) return Connexion::IdentifiantInconnu;
    if (f->bloque) { if (essaisRestants) *essaisRestants = 0; return Connexion::CompteBloque; }

    if (egales(hacher(motDePasse, f->sel), f->empreinte)) {
        f->essaisEchoues = 0;
        enregistrer();
        return Connexion::Ok;
    }
    f->essaisEchoues++;
    if (f->essaisEchoues >= ESSAIS_MAX) f->bloque = true;
    if (essaisRestants) *essaisRestants = qMax(0, ESSAIS_MAX - f->essaisEchoues);
    enregistrer();
    return f->bloque ? Connexion::CompteBloque : Connexion::MotDePasseIncorrect;
}

// =============================================================================
// Mot de passe oublié : code à 6 chiffres, 15 minutes, usage unique
// =============================================================================
Authentification::Reinitialisation Authentification::genererCode(const QString &email, QString *code)
{
    FicheEmploye *f = trouverParEmailModifiable(email);
    if (!f) return Reinitialisation::EmailInconnu;
    const QString c = QString("%1").arg(QRandomGenerator::system()->bounded(1000000), 6, 10, QChar('0'));
    f->empreinteCode = hacher(c, f->sel);      // seule l'empreinte du code est gardée
    f->expirationCode = QDateTime::currentDateTimeUtc().addSecs(DUREE_CODE_MINUTES * 60);
    f->codeUtilise = false;
    f->essaisCode = 0;
    enregistrer();
    if (code) *code = c;
    return Reinitialisation::Ok;
}

Authentification::Reinitialisation Authentification::reinitialiser(const QString &email, const QString &code,
                                                                   const QString &nouveauMotDePasse)
{
    FicheEmploye *f = trouverParEmailModifiable(email);
    if (!f) return Reinitialisation::EmailInconnu;
    if (f->empreinteCode.isEmpty()) return Reinitialisation::AucunCode;
    if (f->codeUtilise) return Reinitialisation::CodeDejaUtilise;
    if (QDateTime::currentDateTimeUtc() > f->expirationCode) return Reinitialisation::CodeExpire;
    if (!egales(hacher(code.trimmed(), f->sel), f->empreinteCode)) {
        if (++f->essaisCode >= ESSAIS_CODE_MAX) f->codeUtilise = true;   // trop d'essais : le code est annulé
        enregistrer();
        return f->codeUtilise ? Reinitialisation::CodeDejaUtilise : Reinitialisation::CodeIncorrect;
    }
    if (!motDePasseValide(nouveauMotDePasse)) return Reinitialisation::MotDePasseInvalide;

    definirMotDePasse(*f, nouveauMotDePasse);  // nouveau sel + nouvelle empreinte, compte débloqué
    f->codeUtilise = true;                     // le code ne peut plus servir
    f->empreinteCode.clear();
    enregistrer();
    return Reinitialisation::Ok;
}

QDateTime Authentification::expirationCode(const QString &email) const
{
    const FicheEmploye *f = trouverParEmail(email);
    return f && !f->codeUtilise ? f->expirationCode : QDateTime();
}

// =============================================================================
// Employés et comptes
// =============================================================================
const FicheEmploye *Authentification::trouver(const QString &identifiant) const
{
    for (const FicheEmploye &f : liste)
        if (f.identifiant.compare(identifiant.trimmed(), Qt::CaseInsensitive) == 0) return &f;
    return nullptr;
}

const FicheEmploye *Authentification::trouverParEmail(const QString &email) const
{
    for (const FicheEmploye &f : liste)
        if (f.email.compare(email.trimmed(), Qt::CaseInsensitive) == 0) return &f;
    return nullptr;
}

FicheEmploye *Authentification::trouverModifiable(const QString &identifiant)
{
    return const_cast<FicheEmploye *>(trouver(identifiant));
}

FicheEmploye *Authentification::trouverParEmailModifiable(const QString &email)
{
    return const_cast<FicheEmploye *>(trouverParEmail(email));
}

int Authentification::prochainId() const
{
    int m = 0;
    for (const FicheEmploye &f : liste) m = qMax(m, f.id);
    return m + 1;
}

bool Authentification::ajouter(FicheEmploye fiche, const QString &motDePasse)
{
    if (trouver(fiche.identifiant) || trouverParEmail(fiche.email)) return false;
    fiche.id = prochainId();
    definirMotDePasse(fiche, motDePasse);
    if (fiche.droits.size() != NB_MODULES) fiche.droits = droitsParDefaut(fiche.role);
    liste.append(fiche);
    enregistrer();
    return true;
}

bool Authentification::modifier(const QString &identifiant, const FicheEmploye &n, const QString &nouveauMotDePasse)
{
    FicheEmploye *f = trouverModifiable(identifiant);
    if (!f) return false;
    const FicheEmploye *autre = trouver(n.identifiant);
    if (autre && autre != f) return false;
    autre = trouverParEmail(n.email);
    if (autre && autre != f) return false;

    f->nom = n.nom; f->prenom = n.prenom; f->poste = n.poste; f->departement = n.departement;
    f->telephone = n.telephone; f->statut = n.statut; f->role = n.role; f->email = n.email;
    f->identifiant = n.identifiant; f->dateEmbauche = n.dateEmbauche;
    if (n.droits.size() == NB_MODULES) f->droits = n.droits;
    if (!nouveauMotDePasse.isEmpty()) definirMotDePasse(*f, nouveauMotDePasse);
    else { f->essaisEchoues = 0; f->bloque = false; }   // la fiche a été revue : compte débloqué
    enregistrer();
    return true;
}

bool Authentification::supprimer(const QString &identifiant)
{
    for (int i = 0; i < liste.size(); ++i)
        if (liste[i].identifiant.compare(identifiant, Qt::CaseInsensitive) == 0) {
            liste.removeAt(i);
            enregistrer();
            return true;
        }
    return false;
}

int Authentification::nombreComptesBloques() const
{
    int n = 0;
    for (const FicheEmploye &f : liste) n += f.bloque ? 1 : 0;
    return n;
}

int Authentification::nombreAdministrateurs() const
{
    int n = 0;
    for (const FicheEmploye &f : liste) n += f.role == roleAdministrateur() ? 1 : 0;
    return n;
}

// =============================================================================
// Rôles et droits : rôle x page -> Complet / Lecture / Aucun
// =============================================================================
QStringList Authentification::roles()
{
    return {QString::fromUtf8("Responsable Employés"), QString::fromUtf8("Responsable Atelier"),
            QString::fromUtf8("Responsable Commande"), QString::fromUtf8("Responsable Client"),
            QString::fromUtf8("Responsable Fournisseur"), QString::fromUtf8("Responsable Équipement"),
            QString::fromUtf8("Employé")};
}

QString Authentification::roleAdministrateur() { return QString::fromUtf8("Responsable Employés"); }

// Module dont chaque rôle est responsable : à la connexion, le compte arrive directement dessus.
int Authentification::moduleDuRole(const QString &role)
{
    const QStringList r = roles();
    switch (r.indexOf(role)) {
    case 0: return M_EMPLOYES;
    case 1: return M_PRODUITS;       // atelier = produits fabriqués
    case 2: return M_COMMANDES;
    case 3: return M_CLIENTS;
    case 4: return M_FOURNISSEURS;
    case 5: return M_EQUIPEMENTS;
    default: return -1;
    }
}

QStringList Authentification::statuts()
{
    return {QString::fromUtf8("Actif"), QString::fromUtf8("En congé"), QString::fromUtf8("Absent")};
}

QString Authentification::nomModule(int module)
{
    static const char *noms[] = {"Employés", "Produits", "Commandes", "Clients", "Fournisseurs", "Équipements"};
    return module >= 0 && module < NB_MODULES ? QString::fromUtf8(noms[module]) : QString();
}

// Droits proposés selon le rôle (le responsable des employés les ajuste ensuite dans la fiche) :
QVector<int> Authentification::droitsParDefaut(const QString &role)
{
    // Un responsable a le droit Complet sur son module et Lecture sur les autres ; seul le
    // « Responsable Employés » gère les comptes. Un simple employé n'ouvre pas la page Employés.
    QVector<int> d(NB_MODULES, DROIT_LECTURE);
    const int module = moduleDuRole(role);
    if (module >= 0) d[module] = DROIT_COMPLET;
    else d[M_EMPLOYES] = DROIT_AUCUN;
    return d;
}

Droit Authentification::droit(const FicheEmploye &compte, int module) const
{
    if (module < 0 || module >= NB_MODULES) return DROIT_AUCUN;
    // la gestion des employés n'est jamais retirée au « Responsable Employés »
    if (compte.role == roleAdministrateur() && module == M_EMPLOYES) return DROIT_COMPLET;
    const QVector<int> d = compte.droits.size() == NB_MODULES ? compte.droits : droitsParDefaut(compte.role);
    return Droit(qBound(0, d[module], 2));
}

// =============================================================================
// Employés de démonstration (1er lancement) : chaque compte a SON mot de passe ;
// le code ne contient que le sel et l'empreinte PBKDF2, jamais le mot de passe.
// =============================================================================
void Authentification::donneesDeDemonstration()
{
    struct Graine {
        int id; const char *identifiant, *nom, *prenom, *poste, *departement, *telephone, *statut, *email, *role, *date;
        const char *selB64, *empreinteB64;
    };
    static const Graine graines[] = {
    {1, "molka", "Nasri", "Molka", "Responsable employés", "Administration", "20123456", "Actif", "molka@darelsan3aa.tn", "Responsable Employés", "2019-03-04",
     "n7241uFwAYPeM7m1G9Fe/A==",
     "IQPc64KPqIOln6fmR+8XuyXrhM9AL+1bKvDGWA59FG4="},
    {2, "mariem", "Trabelsi", "Mariem", "Responsable atelier", "Atelier", "21234567", "Actif", "mariem@darelsan3aa.tn", "Responsable Atelier", "2019-09-16",
     "zoXh2QF+NtVIU7w3QaEDLg==",
     "XshLtBKFeiRcHsgPXd2aowp/d79RHZg7SA7+v7tPpi4="},
    {3, "ranyme", "Gharbi", "Ranyme", "Responsable commandes", "Commandes", "22345678", "Actif", "ranyme@darelsan3aa.tn", "Responsable Commande", "2020-09-14",
     "LBicZvPza/TnqqP9cZ32yw==",
     "tu3v+eLuUGdPLxpHKVVj/f59depGqwOtu2KGva03CTc="},
    {4, "akrem", "Jebali", "Akrem", "Responsable fournisseurs", "Approvisionnement", "23456789", "Actif", "akrem@darelsan3aa.tn", "Responsable Fournisseur", "2020-11-02",
     "//sWE58BjFMf94iYUh6/kw==",
     "GAMw7+oXGRLEZ9TaNzIYj56hVe98CmRG7gWj90sAWIU="},
    {5, "ali", "Mejri", "Ali", "Responsable clients", "Vente", "24567890", "Actif", "ali@darelsan3aa.tn", "Responsable Client", "2021-02-15",
     "n2HtgdOu0g2LhPrDVYOZ+w==",
     "pYYi5a5sBB/TobSAqBF/AA5WR88WOleKTb1e4TPou40="},
    {6, "fahed", "Khlifi", "Fahed", "Responsable équipements", "Maintenance", "25678901", "Actif", "fahed@darelsan3aa.tn", "Responsable Équipement", "2021-05-24",
     "kfAfYGAd1578eYo+l+Pidg==",
     "XwfYVQpDSWCb3/FfP6f+Vk+6VI24zq5CKYiE9NZr4ho="},
    {7, "a.trabelsi", "Trabelsi", "Amine", "Coupeur", "Atelier", "26789012", "En congé", "a.trabelsi@darelsan3aa.tn", "Employé", "2021-06-01",
     "s1j0h9pfDJkj1DL+ZHbSOQ==",
     "c1zsM1KUacf3Qy3rLaN14NRHmay1IO+ViloZIm6OVuo="},
    {8, "r.nasri", "Nasri", "Rim", "Brodeuse", "Atelier", "27890123", "Actif", "r.nasri@darelsan3aa.tn", "Employé", "2022-02-21",
     "ZOicIdejlk3Ztx05F3gePA==",
     "nSEwKeTtg9AKbbeOit94JPm1/wElLtiCbi6TjLTceM8="},
    {9, "k.hamdi", "Hamdi", "Karim", "Magasinier", "Stock", "28901234", "Absent", "k.hamdi@darelsan3aa.tn", "Employé", "2022-10-03",
     "a5Cd2aJpNB1UlDVt/G5Ddg==",
     "LeQmgZjJZ28DzDhVu8PFBu7GozHmGs9dsXVgRFhbAf8="},
    {10, "l.bensalah", "Ben Salah", "Leila", "Modéliste", "Atelier", "29012345", "Actif", "l.bensalah@darelsan3aa.tn", "Employé", "2023-04-17",
     "T9vCrRFmco5SzRYFipupqQ==",
     "PPb3r3f4Y9vUX7m/FJ54+/0CCqFX3jOut57OO9r0gk0="},
    {11, "y.ayari", "Ayari", "Yosra", "Chargée de commandes", "Commandes", "20234567", "Actif", "y.ayari@darelsan3aa.tn", "Employé", "2024-01-08",
     "rFwH5w7J5IIdY8kp1VXj9g==",
     "h/pL5HSYI+9rHGXFltUlKMjCJPJlvzHq0tdMVDaqx+I="}
    };

    liste.clear();
    for (const Graine &g : graines) {
        FicheEmploye f;
        f.id = g.id;
        f.identifiant = QString::fromUtf8(g.identifiant);
        f.nom = QString::fromUtf8(g.nom);
        f.prenom = QString::fromUtf8(g.prenom);
        f.poste = QString::fromUtf8(g.poste);
        f.departement = QString::fromUtf8(g.departement);
        f.telephone = QString::fromLatin1(g.telephone);
        f.statut = QString::fromUtf8(g.statut);
        f.email = QString::fromLatin1(g.email);
        f.role = QString::fromUtf8(g.role);
        f.dateEmbauche = QDate::fromString(QString::fromLatin1(g.date), Qt::ISODate);
        f.sel = QByteArray::fromBase64(g.selB64);
        f.empreinte = QByteArray::fromBase64(g.empreinteB64);
        f.droits = droitsParDefaut(f.role);
        liste.append(f);
    }
    enregistrer();
}

// =============================================================================
// Enregistrement (fichier JSON local)
// =============================================================================
void Authentification::charger()
{
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject racine = QJsonDocument::fromJson(f.readAll()).object();

    liste.clear();
    if (racine.value("version").toInt() != VERSION_DONNEES) return;   // ancien fichier : démonstration reconstruite
    for (const QJsonValue &v : racine.value("employes").toArray()) {
        const QJsonObject o = v.toObject();
        FicheEmploye e;
        e.id = o.value("id").toInt();
        e.nom = o.value("nom").toString();
        e.prenom = o.value("prenom").toString();
        e.poste = o.value("poste").toString();
        e.departement = o.value("departement").toString();
        e.telephone = o.value("telephone").toString();
        e.statut = o.value("statut").toString();
        e.role = o.value("role").toString();
        e.email = o.value("email").toString();
        e.identifiant = o.value("identifiant").toString();
        e.dateEmbauche = QDate::fromString(o.value("dateEmbauche").toString(), Qt::ISODate);
        e.sel = QByteArray::fromBase64(o.value("sel").toString().toLatin1());
        e.empreinte = QByteArray::fromBase64(o.value("empreinte").toString().toLatin1());
        e.essaisEchoues = o.value("essaisEchoues").toInt();
        e.bloque = o.value("bloque").toBool();
        e.empreinteCode = QByteArray::fromBase64(o.value("empreinteCode").toString().toLatin1());
        e.expirationCode = QDateTime::fromString(o.value("expirationCode").toString(), Qt::ISODate);
        e.codeUtilise = o.value("codeUtilise").toBool(true);
        e.essaisCode = o.value("essaisCode").toInt();
        for (const QJsonValue &d : o.value("droits").toArray()) e.droits.append(qBound(0, d.toInt(), 2));
        if (e.droits.size() != NB_MODULES) e.droits = droitsParDefaut(e.role);
        if (!e.identifiant.isEmpty() && !e.empreinte.isEmpty()) liste.append(e);
    }
}

void Authentification::enregistrer() const
{
    QJsonArray employes;
    for (const FicheEmploye &e : liste) {
        QJsonObject o;
        o["id"] = e.id;
        o["nom"] = e.nom;
        o["prenom"] = e.prenom;
        o["poste"] = e.poste;
        o["departement"] = e.departement;
        o["telephone"] = e.telephone;
        o["statut"] = e.statut;
        o["role"] = e.role;
        o["email"] = e.email;
        o["identifiant"] = e.identifiant;
        o["dateEmbauche"] = e.dateEmbauche.toString(Qt::ISODate);
        o["sel"] = QString::fromLatin1(e.sel.toBase64());
        o["empreinte"] = QString::fromLatin1(e.empreinte.toBase64());   // empreinte uniquement, jamais le mot de passe
        o["essaisEchoues"] = e.essaisEchoues;
        o["bloque"] = e.bloque;
        o["empreinteCode"] = QString::fromLatin1(e.empreinteCode.toBase64());
        o["expirationCode"] = e.expirationCode.toString(Qt::ISODate);
        o["codeUtilise"] = e.codeUtilise;
        o["essaisCode"] = e.essaisCode;
        QJsonArray droits;
        for (int d : e.droits) droits.append(d);
        o["droits"] = droits;
        employes.append(o);
    }
    QJsonObject racine;
    racine["version"] = VERSION_DONNEES;
    racine["employes"] = employes;

    QSaveFile sortie(fichier);                 // écriture atomique : pas de fichier à moitié écrit
    if (!sortie.open(QIODevice::WriteOnly)) return;
    sortie.write(QJsonDocument(racine).toJson());
    sortie.commit();
}

// =============================================================================
// Sessions : qui est connecté ? (l'administrateur les consulte dans la page Employés)
// =============================================================================
namespace {

QJsonArray lireSessions(const QString &chemin)
{
    QFile f(chemin);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll()).object().value("sessions").toArray();
}

void ecrireSessions(const QString &chemin, const QJsonArray &sessions)
{
    QJsonObject racine;
    racine["sessions"] = sessions;
    QSaveFile sortie(chemin);
    if (!sortie.open(QIODevice::WriteOnly)) return;
    sortie.write(QJsonDocument(racine).toJson(QJsonDocument::Compact));
    sortie.commit();
}

QString maintenantUtc() { return QDateTime::currentDateTimeUtc().toString(Qt::ISODate); }

} // namespace

QString Authentification::ouvrirSession(const QString &identifiant)
{
    const FicheEmploye *f = trouver(identifiant);
    if (!f) return QString();

    QJsonArray tout = lireSessions(fichierSessions);
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QJsonObject o;
    o["id"] = id;
    o["identifiant"] = f->identifiant;
    o["debut"] = maintenantUtc();
    o["dernierSignal"] = maintenantUtc();
    o["fin"] = QString();
    tout.prepend(o);
    while (tout.size() > 200) tout.removeLast();      // historique limité aux 200 dernières connexions
    ecrireSessions(fichierSessions, tout);
    return id;
}

void Authentification::signalerPresence(const QString &idSession) const
{
    if (idSession.isEmpty()) return;
    QJsonArray tout = lireSessions(fichierSessions);
    for (int i = 0; i < tout.size(); ++i) {
        QJsonObject o = tout[i].toObject();
        if (o.value("id").toString() != idSession) continue;
        o["dernierSignal"] = maintenantUtc();
        tout[i] = o;
        ecrireSessions(fichierSessions, tout);
        return;
    }
}

void Authentification::fermerSession(const QString &idSession) const
{
    if (idSession.isEmpty()) return;
    QJsonArray tout = lireSessions(fichierSessions);
    for (int i = 0; i < tout.size(); ++i) {
        QJsonObject o = tout[i].toObject();
        if (o.value("id").toString() != idSession) continue;
        o["fin"] = maintenantUtc();
        tout[i] = o;
        ecrireSessions(fichierSessions, tout);
        return;
    }
}

QVector<SessionConnexion> Authentification::sessions() const
{
    QVector<SessionConnexion> resultat;
    const QDateTime maintenant = QDateTime::currentDateTimeUtc();
    for (const QJsonValue &v : lireSessions(fichierSessions)) {
        const QJsonObject o = v.toObject();
        SessionConnexion s;
        s.id = o.value("id").toString();
        s.identifiant = o.value("identifiant").toString();
        s.debut = QDateTime::fromString(o.value("debut").toString(), Qt::ISODate);
        s.dernierSignal = QDateTime::fromString(o.value("dernierSignal").toString(), Qt::ISODate);
        s.fin = QDateTime::fromString(o.value("fin").toString(), Qt::ISODate);

        if (const FicheEmploye *f = trouver(s.identifiant)) {
            s.nomComplet = f->nomComplet();
            s.role = f->role;
            const int module = moduleDuRole(f->role);
            s.moduleNom = module >= 0 ? nomModule(module) : QString::fromUtf8("Accueil");
        } else {
            s.nomComplet = s.identifiant;
            s.role = QString::fromUtf8("(compte supprimé)");
        }
        s.enLigne = !s.fin.isValid() && s.dernierSignal.isValid()
                    && s.dernierSignal.secsTo(maintenant) <= DELAI_PRESENCE_SECONDES;
        resultat.append(s);
    }
    return resultat;
}
