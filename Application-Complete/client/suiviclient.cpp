// =============================================================================
//  MODULE CLIENT - SUIVI DES BOUTIQUES (partie métier) : voir suiviclient.h
// =============================================================================
#include "suiviclient.h"
#include "langue.h"
#include <QLocale>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <algorithm>

namespace {
const char *const NON_ANNULEE = "C.STATUT <> UNISTR('Annul\\00E9e') AND C.ID LIKE 'CMD-%'";
const int RELANCE_SANS_RYTHME = 90;      // jours sans commande quand le rythme n'est pas connu
const int RELANCE_JAMAIS = 30;           // jours après l'inscription, si rien n'a été commandé

QString montant(double v)
{
    QString s = QLocale(QLocale::French).toString(v, 'f', 3);
    while (s.endsWith('0')) s.chop(1);
    if (s.endsWith(',')) s.chop(1);
    return s;
}

const char *cleRaison(ActionClient::Raison r)
{
    return r == ActionClient::Encaisser ? "E" : r == ActionClient::Plafond ? "P" : "R";
}

// Rythme = écart habituel entre deux jours de commande (la médiane : une longue pause ne le fausse pas)
int rythmeDe(const QList<CommandeSuivie> &commandes)
{
    QList<QDate> jours;
    for (const CommandeSuivie &c : commandes)
        if (c.date.isValid() && (jours.isEmpty() || jours.last() != c.date)) jours << c.date;
    if (jours.size() < 3) return 0;
    QList<int> ecarts;
    for (int i = qMax(1, int(jours.size()) - 8); i < jours.size(); ++i)      // les 8 derniers écarts
        ecarts << int(jours[i - 1].daysTo(jours[i]));
    std::sort(ecarts.begin(), ecarts.end());
    const int n = int(ecarts.size());
    return qMax(7, n % 2 ? ecarts[n / 2] : (ecarts[n / 2 - 1] + ecarts[n / 2] + 1) / 2);
}
} // namespace

int CommandeSuivie::joursRetard() const
{
    return reste > 0.0005 && echeance.isValid() ? qMax(0, int(echeance.daysTo(QDate::currentDate()))) : 0;
}

int SuiviClient::pourcentCredit() const
{
    return plafond > 0 ? qRound(100.0 * du() / plafond) : (credit > 0 ? 101 : 0);
}

bool SuiviClient::creditEleve() const
{
    return du() >= 0.7 * plafond && (credit > 0 || (plafond > 0 && du() > 0));
}

double SuiviClient::achats(int jours) const
{
    const QDate debut = QDate::currentDate().addDays(-jours);
    double total = 0;
    for (const CommandeSuivie &c : commandes)
        if (c.date > debut) total += c.ht;
    return total;
}

int SuiviClient::nbCommandes(int jours) const
{
    const QDate debut = QDate::currentDate().addDays(-jours);
    return int(std::count_if(commandes.cbegin(), commandes.cend(), [&](const CommandeSuivie &c) { return c.date > debut; }));
}

double SuiviClient::enRetard() const
{
    double total = 0;
    for (const CommandeSuivie &c : commandes)
        if (c.joursRetard() > 0) total += c.reste;
    return total;
}

int SuiviClient::joursAttendue() const
{
    return prochaine.isValid() ? int(QDate::currentDate().daysTo(prochaine)) : 0;
}

bool SuiviClient::aRelancer() const
{
    if (!actif()) return false;
    const QDate auj = QDate::currentDate();
    if (rythme > 0) return -joursAttendue() > qMax(5, rythme / 4);          // une petite avance ou un petit retard est normal
    if (!commandes.isEmpty()) return derniere().daysTo(auj) >= RELANCE_SANS_RYTHME;
    return depuis.isValid() && depuis.daysTo(auj) >= RELANCE_JAMAIS;
}

bool SuiviClient::perdue() const
{
    if (commandes.isEmpty()) return false;
    const int silence = int(derniere().daysTo(QDate::currentDate()));
    return rythme > 0 ? silence > qMax(180, 4 * rythme) : silence >= 365;
}

QList<ActionClient> SuiviClient::actions() const
{
    const QDate auj = QDate::currentDate();
    ActionClient a;
    a.idClient = client.getId();
    const double depassement = du() - plafond;
    a.plafondDepasse = depassement > 0.0005 && (plafond > 0 || credit > 0.0005);

    // 1) l'argent : commandes livrées dont l'échéance est passée
    double pese = 0;
    for (const CommandeSuivie &c : commandes)
        if (const int j = c.joursRetard(); j > 0) {
            a.montant += c.reste;
            pese += c.reste * (j > 60 ? 3 : j > 30 ? 2 : 1);
            a.jours = qMax(a.jours, j);
            a.commandes << c.id;
        }
    if (!a.commandes.isEmpty()) {
        a.raison = ActionClient::Encaisser;
        a.titre = "À encaisser";
        a.enjeu = pese;
        a.pourquoi = a.jours > 1 ? QString("Paiement en retard de %1 jours").arg(a.jours) : QString("Paiement attendu hier");
        a.detail = a.plafondDepasse         ? QString("Plafond dépassé de %1 DT").arg(montant(depassement))
                   : aRelancer()            ? QString("Rien commandé depuis %1 jours").arg(derniere().daysTo(auj))
                   : a.commandes.size() == 1 ? a.commandes.first()
                                             : QString("%1 commandes").arg(a.commandes.size());
    } else if (a.plafondDepasse) {
        // 2) rien en retard, mais ses prochaines commandes à crédit sont refusées
        a.raison = ActionClient::Plafond;
        a.titre = "Plafond dépassé";
        a.montant = a.enjeu = depassement;
        a.pourquoi = QString("Doit %1 DT pour un plafond de %2 DT").arg(montant(du()), montant(plafond));
        a.detail = "Ses commandes à crédit sont bloquées";
        for (const CommandeSuivie &c : commandes)
            if (c.reste > 0.0005) a.commandes << c.id;
    } else if (aRelancer()) {
        // 3) la boutique ne commande plus comme d'habitude : les meilleures clientes d'abord
        a.raison = ActionClient::Relancer;
        a.titre = "À relancer";
        a.enjeu = achats();
        a.perdue = perdue();
        if (commandes.isEmpty()) {
            a.jours = int(depuis.daysTo(auj));
            a.pourquoi = "N'a encore rien commandé";
            a.detail = QString("Cliente depuis %1 jours").arg(a.jours);
        } else if (rythme > 0 && !a.perdue) {
            a.jours = -joursAttendue();
            a.pourquoi = QString("Commande en retard de %1 jours").arg(a.jours);
            a.detail = QString("D'habitude tous les %1 jours").arg(rythme);
        } else {
            a.jours = int(derniere().daysTo(auj));
            a.pourquoi = QString("Rien commandé depuis %1 jours").arg(a.jours);
            a.detail = QString("Dernière commande le %1").arg(derniere().toString("dd/MM/yyyy"));
        }
    } else {
        return {};
    }
    a.ecritLe = Suivi::relanceLe(relances, a.raison, &a.rappel);
    return {a};
}

namespace Suivi {

QDate relanceLe(const QString &relances, ActionClient::Raison raison, QDate *rappel)
{
    for (const QString &partie : relances.split(';', Qt::SkipEmptyParts))
        if (partie.section(':', 0, 0) == QLatin1String(cleRaison(raison))) {
            if (rappel) *rappel = QDate::fromString(partie.section(':', 3, 3), "yyyy-MM-dd");
            return QDate::fromString(partie.section(':', 1, 1), "yyyy-MM-dd");
        }
    return QDate();
}

QString sujetMail(const ActionClient &action)
{
    if (action.raison == ActionClient::Encaisser)
        return action.commandes.size() == 1 ? QString("Dar el San3aa : règlement de la commande %1").arg(action.commandes.first())
                                            : QString("Dar el San3aa : règlement de vos commandes");
    if (action.raison == ActionClient::Plafond) return "Dar el San3aa : votre plafond de crédit est dépassé";
    return "Dar el San3aa : votre prochaine commande";
}

QString texteMail(const ActionClient &action, const SuiviClient &suivi)
{
    QStringList l{QString("Bonjour %1,").arg(Client::contact(action.idClient, suivi.client.getNom())), QString()};
    if (action.raison == ActionClient::Encaisser) {
        l << "Sauf erreur de notre part, il reste à régler :";
        for (const CommandeSuivie &c : suivi.commandes)
            if (action.commandes.contains(c.id))
                l << QString("- commande %1 : %2 DT TTC, échéance du %3").arg(c.id, montant(c.reste), c.echeance.toString("dd/MM/yyyy"));
        if (action.commandes.size() > 1) l << QString("Total : %1 DT TTC").arg(montant(action.montant));
        l << QString() << "Pouvez-vous nous indiquer la date de votre règlement ? S'il est déjà parti, ne tenez pas compte de ce message.";
    } else if (action.raison == ActionClient::Plafond) {
        l << QString("Vos commandes non payées atteignent %1 DT TTC, pour un plafond de crédit de %2 DT.")
                 .arg(montant(suivi.du()), montant(suivi.plafond))
          << QString("Un règlement de %1 DT suffit pour que vos prochaines commandes à crédit soient de nouveau acceptées.")
                 .arg(montant(action.montant));
    } else {
        l << (suivi.commandes.isEmpty()
                  ? QString("Votre boutique est inscrite chez nous et nous serions heureux de préparer votre première commande.")
                  : QString("Votre dernière commande date du %1. Souhaitez-vous que nous préparions la prochaine ?")
                        .arg(suivi.derniere().toString("dd/MM/yyyy")));
        QStringList noms;
        for (const ArticleClient &a : articlesAProposer(action.idClient, 3)) noms << a.nom;
        if (!noms.isEmpty()) l << QString() << QString("En stock et demandés par d'autres boutiques : %1.").arg(noms.join(", "));
        l << QString() << "Répondez simplement à cet e-mail, nous nous occupons du reste.";
    }
    l << QString() << "Cordialement," << "Dar el San3aa";
    return l.join('\n');
}

void noterRelance(const QString &idClient, ActionClient::Raison raison, const QDate &rappel)
{
    QSqlQuery q;
    q.prepare("SELECT RELANCES FROM CLIENTS WHERE ID = :id");
    q.bindValue(":id", idClient);
    const QString avant = q.exec() && q.next() ? q.value(0).toString() : QString();
    QStringList parts{QString("%1:%2").arg(cleRaison(raison), QDate::currentDate().toString("yyyy-MM-dd"))};
    if (rappel.isValid()) parts[0] += ":T:" + rappel.toString("yyyy-MM-dd");
    for (const QString &partie : avant.split(';', Qt::SkipEmptyParts))
        if (partie.section(':', 0, 0) != QLatin1String(cleRaison(raison))) parts << partie;
    q.prepare("UPDATE CLIENTS SET RELANCES = :r WHERE ID = :id");
    q.bindValue(":r", parts.join(';'));
    q.bindValue(":id", idClient);
    if (!q.exec()) qWarning("CLIENTS.RELANCES : %s", qPrintable(q.lastError().text()));
}

QHash<QString, SuiviClient> charger(QString *erreur)
{
    QHash<QString, SuiviClient> res;
    QSqlQuery q;
    q.setForwardOnly(true);
    // si la colonne RELANCES n'a pas pu être ajoutée (droits, table verrouillée), la page marche quand même sans elle
    const QString boutiques = "SELECT ID, NOM, EMAIL, TEL, VILLE, STATUT, RESPONSABLE, NVL(DELAI_PAIEMENT,0), NVL(PLAFOND,0), "
                              "NVL(CREDIT,0), DATE_AJOUT, NVL(AVOIR,0), GRILLE_TARIF%1 FROM CLIENTS";
    if (!q.exec(boutiques.arg(", RELANCES")) && !q.exec(boutiques.arg(""))) {
        if (erreur) *erreur = q.lastError().text();
        qWarning("Clients : %s", qPrintable(q.lastError().text()));
        return res;
    }
    const bool avecRelances = q.record().count() > 13;
    while (q.next()) {
        SuiviClient s;
        const QString id = q.value(0).toString();
        s.plafond = q.value(8).toDouble();
        s.credit = q.value(9).toDouble();
        s.client = Client(id, q.value(1).toString(), q.value(2).toString(), q.value(3).toString(), q.value(4).toString(),
                          q.value(5).toString(), q.value(6).toString(), q.value(7).toInt(), s.plafond, s.credit);
        s.depuis = q.value(10).toDate();
        s.avoir = q.value(11).toDouble();
        s.grille = q.value(12).toString();
        if (avecRelances) s.relances = q.value(13).toString();
        Langue::nomPropre(s.client.getNom());
        res.insert(id, s);
    }

    // avoirs sur factures (table créée au premier avoir : absente = aucun)
    QHash<QString, double> avoirs;
    if (q.exec("SELECT ID_COMMANDE, SUM(MONTANT_TTC) FROM AVOIR GROUP BY ID_COMMANDE"))
        while (q.next()) avoirs[q.value(0).toString()] = q.value(1).toDouble();

    if (!q.exec(QString("SELECT C.ID, C.ID_CLIENT, C.DATE_COMMANDE, C.STATUT, C.PAIEMENT, NVL(C.MONTANT,0), C.DATE_LIVRAISON "
                        "FROM COMMANDE C WHERE %1 ORDER BY C.DATE_COMMANDE, C.ID").arg(NON_ANNULEE))) {
        if (erreur) *erreur = q.lastError().text();
        qWarning("Commandes des clients : %s", qPrintable(q.lastError().text()));
    }
    while (q.next()) {
        const auto it = res.find(q.value(1).toString());
        if (it == res.end()) continue;
        CommandeSuivie c;
        c.id = q.value(0).toString();
        c.date = q.value(2).toDate();
        c.statut = q.value(3).toString();
        c.paiement = q.value(4).toString();
        c.ht = q.value(5).toDouble();
        c.livraison = q.value(6).toDate();
        if (c.paiement == "En attente" || c.paiement == "À crédit")
            c.reste = qMax(0.0, ttcDepuisHt(c.ht) - avoirs.value(c.id));
        if (c.statut == "Livrée")            // la facture part avec la livraison : le délai court à partir de là
            c.echeance = (c.livraison.isValid() ? c.livraison : c.date).addDays(it->client.getDelaiPaiement());
        it->commandes << c;
    }

    for (SuiviClient &s : res) {
        int livrees = 0;
        double achats = 0, aCredit = 0;
        for (const CommandeSuivie &c : s.commandes) {
            if (c.statut == "Livrée") { ++livrees; achats += c.ht; }
            s.commandesDues += c.reste;
            if (c.paiement == "À crédit") aCredit += c.reste;
        }
        // CLIENTS.CREDIT contient aussi ce qui ne vient pas d'une commande (0,01 : les arrondis)
        if (s.credit - aCredit > 0.01) s.horsCommande = s.credit - aCredit;
        s.fidelite = Commande::fidelitePour(livrees, achats);
        s.rythme = rythmeDe(s.commandes);
        if (s.rythme > 0) s.prochaine = s.derniere().addDays(s.rythme);
    }
    return res;
}

QList<ActionClient> actions(const QHash<QString, SuiviClient> &suivis)
{
    QList<ActionClient> res;
    for (const SuiviClient &s : suivis) res << s.actions();
    // déjà contactée : en bas ; ensuite l'argent (montant x ancienneté), puis les boutiques qui achètent le plus
    std::sort(res.begin(), res.end(), [](const ActionClient &a, const ActionClient &b) {
        if (a.dejaFait() != b.dejaFait()) return b.dejaFait();
        if (a.perdue != b.perdue) return b.perdue;
        if (a.raison != b.raison) return a.raison < b.raison;
        if (a.enjeu != b.enjeu) return a.enjeu > b.enjeu;
        if (a.jours != b.jours) return a.jours > b.jours;
        return a.idClient < b.idClient;
    });
    return res;
}

static QList<ArticleClient> lireArticles(QSqlQuery &q, int nombre)
{
    QList<ArticleClient> res;
    if (!q.exec()) {
        qWarning("Articles du client : %s", qPrintable(q.lastError().text()));
        return res;
    }
    while (res.size() < nombre && q.next()) {
        ArticleClient a;
        a.id = q.value(0).toInt();
        a.nom = q.value(1).toString();
        a.image = q.value(2).toString();
        a.stock = q.value(3).toInt();
        a.paquets = q.value(4).toInt();
        a.boutiques = q.value(5).toInt();
        a.dernier = q.value(6).toDate();
        Langue::nomPropre(a.nom);
        res << a;
    }
    return res;
}

QList<ArticleClient> articlesPreferes(const QString &idClient, int nombre)
{
    QSqlQuery q;
    q.prepare(QString("SELECT P.ID_PRODUIT, P.NOM, P.IMAGE, P.QUANTITE, SUM(K.QUANTITE), COUNT(DISTINCT C.ID), MAX(C.DATE_COMMANDE) "
                      "FROM CONTENIR K JOIN COMMANDE C ON C.ID = K.ID_COMMANDE JOIN PRODUIT P ON P.ID_PRODUIT = K.ID_PRODUIT "
                      "WHERE C.ID_CLIENT = :id AND %1 "
                      "GROUP BY P.ID_PRODUIT, P.NOM, P.IMAGE, P.QUANTITE ORDER BY 5 DESC, 7 DESC").arg(NON_ANNULEE));
    q.bindValue(":id", idClient);
    return lireArticles(q, nombre);
}

QList<ArticleClient> articlesAProposer(const QString &idClient, int nombre)
{
    QSqlQuery q;
    q.prepare(QString("SELECT P.ID_PRODUIT, P.NOM, P.IMAGE, P.QUANTITE, SUM(K.QUANTITE), COUNT(DISTINCT C.ID_CLIENT), MAX(C.DATE_COMMANDE) "
                      "FROM CONTENIR K JOIN COMMANDE C ON C.ID = K.ID_COMMANDE JOIN PRODUIT P ON P.ID_PRODUIT = K.ID_PRODUIT "
                      "WHERE %1 AND C.DATE_COMMANDE >= TRUNC(SYSDATE) - 180 AND P.QUANTITE > 0 AND P.ID_PRODUIT NOT IN "
                      "(SELECT K2.ID_PRODUIT FROM CONTENIR K2 JOIN COMMANDE C2 ON C2.ID = K2.ID_COMMANDE "
                      "WHERE C2.ID_CLIENT = :id AND C2.STATUT <> UNISTR('Annul\\00E9e')) "
                      "GROUP BY P.ID_PRODUIT, P.NOM, P.IMAGE, P.QUANTITE ORDER BY 5 DESC, 6 DESC").arg(NON_ANNULEE));
    q.bindValue(":id", idClient);
    return lireArticles(q, nombre);
}

QHash<QString, QString> articlesParCommande(const QString &idClient)
{
    QHash<QString, QStringList> parts;
    QSqlQuery q;
    q.setForwardOnly(true);
    q.prepare("SELECT K.ID_COMMANDE, P.NOM, K.QUANTITE FROM CONTENIR K JOIN COMMANDE C ON C.ID = K.ID_COMMANDE "
              "JOIN PRODUIT P ON P.ID_PRODUIT = K.ID_PRODUIT WHERE C.ID_CLIENT = :id ORDER BY K.QUANTITE DESC");
    q.bindValue(":id", idClient);
    if (q.exec())
        while (q.next()) {
            const QString nom = q.value(1).toString();
            Langue::nomPropre(nom);
            const int n = q.value(2).toInt();
            parts[q.value(0).toString()] << (n > 1 ? QString("%1 × %2").arg(nom).arg(n) : nom);
        }
    QHash<QString, QString> res;
    for (auto it = parts.cbegin(); it != parts.cend(); ++it) {
        res[it.key()] = it.value().join(", ");
        Langue::nomPropre(res[it.key()]);
    }
    return res;
}

} // namespace Suivi
