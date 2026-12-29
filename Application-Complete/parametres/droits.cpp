// Module Paramètres : droits d'accès selon le poste (voir droits.h)
#include "droits.h"
#include "fenetres.h"
#include <QHash>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {
bool g_ouverte = false;
bool g_admin = false;
bool g_livreur = false;
int g_id = 0;
QString g_poste;
QString g_login;
QHash<QString, Droits::Niveau> g_droits;

QHash<QString, Droits::Niveau> droitsDuPoste(const QString &poste)
{
    using namespace Droits;
    const QString p = poste.toLower();
    QHash<QString, Niveau> d = {{"employe", Voir}};                // tout le monde : le planning, en lecture
    if (p.contains("vendeu")) {
        d["produit"] = Voir;
        d["commande"] = Modifier;
        d["client"] = Modifier;
    } else if (p.contains("magasinier")) {
        d["produit"] = Modifier;
        d["fournisseur"] = Modifier;
    } else if (p.contains("coutur")) {
        d["produit"] = Voir;
        d["equipement"] = Voir;
    } else if (p.contains("livreu")) {
        d["commande"] = Voir;
    } else {
        d["produit"] = Voir;                                       // poste inconnu : le minimum
    }
    return d;
}
}

namespace Droits {

void ouvrirSession(const QString &login)
{
    g_ouverte = true;
    g_admin = g_livreur = false;
    g_id = 0;
    g_poste.clear();
    g_login = login.trimmed();

    QSqlQuery q;
    q.prepare("SELECT ID_EMPLOYE, POSTE FROM EMPLOYE "
              "WHERE (UPPER(LOGIN) = UPPER(:login) "
              "       OR (UPPER(:login) = 'ADMIN' AND UPPER(LOGIN) = 'ADMINN') "
              "       OR (UPPER(:login) = 'ADMINN' AND UPPER(LOGIN) = 'ADMIN'))");
    q.bindValue(":login", login.trimmed());
    if (q.exec() && q.next()) {
        g_id = q.value(0).toInt();
        g_poste = q.value(1).toString().trimmed();
        g_admin = g_poste.contains("admin", Qt::CaseInsensitive);
        g_livreur = !g_admin && g_poste.contains("livreu", Qt::CaseInsensitive);
    } else {
        qWarning("Droits : poste introuvable (%s)", qPrintable(q.lastError().text()));
#ifndef AVEC_CONNEXION
        g_admin = true;   // module seul, sans page de connexion : tout est ouvert
#endif
    }
    g_droits = droitsDuPoste(g_poste);
}

bool sessionOuverte() { return g_ouverte; }
bool admin() { return !g_ouverte || g_admin; }   // avant la connexion : l'application se construit
bool livreur() { return g_ouverte && g_livreur; }
int idEmploye() { return g_id; }

bool peut(const QString &module, Niveau niveau)
{
    return admin() || g_droits.value(module, Aucun) >= niveau;
}

bool exiger(QWidget *parent, const QString &module, Niveau niveau)
{
    if (peut(module, niveau)) return true;
    Fenetre::information(parent, "Accès réservé", "Votre poste ne permet pas cette action. Demandez à un administrateur.");
    return false;
}

bool saLivraison(const QString &idCommande)
{
    QSqlQuery q;
    q.prepare("SELECT COUNT(*) FROM LIVRER WHERE ID_COMMANDE = :id AND ID_EMPLOYE = :emp");
    q.bindValue(":id", idCommande);
    q.bindValue(":emp", g_id);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

bool notification(const QString &m, const QString &cible)
{
    if (m == "rappels") return cible.compare(g_login, Qt::CaseInsensitive) == 0;   // seulement à la personne qui l'a demandé
    if (admin()) return true;
    if (m == "commandes" || m.isEmpty())
        return peut("commande", Voir) && (!g_livreur || saLivraison(cible));
    if (m == "devis" || m == "fabriquer" || m == "corbeille") return peut("commande", Modifier);
    if (m == "clients") return peut("client", Voir);
    if (m == "produits") return peut("produit", Voir);
    if (m == "achats" || m == "fournisseurs") return peut("fournisseur", Voir);
    if (m == "equipements" || m == "entretiens") return peut("equipement", Voir);
    return false;   // employés, production : administrateur
}

} // namespace Droits
