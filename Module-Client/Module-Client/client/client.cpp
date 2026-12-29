#include "client.h"
#include <QSqlError>
#include <QSqlRecord>
#include "commande.h"
#include "produit.h"
#include "langue.h"
#include <QLocale>
#include <QSqlQuery>
#include <QSqlDatabase>
#include <QSettings>
#include <QVariant>
#include <algorithm>

Client::Client(const QString &i, const QString &n, const QString &e, const QString &t,
               const QString &v, const QString &s, const QString &r, int d, double p, double c)
    : id(i), nom(n), email(e), tel(t), ville(v), statut(s), responsable(r), delaiPaiement(d), plafond(p), credit(c) {}

// Un numéro supprimé n'est jamais redonné : ses anciens liens et documents ne doivent pas ouvrir ceux d'un autre
static void retenirNumero(const QString &id)
{
    QSettings s("DarElSanaa", "Numeros");
    s.setValue("client", qMax(s.value("client", 0).toInt(), id.mid(3).toInt()));
}

const QList<int> Client::DELAIS = {0, 30, 60, 90};

QString Client::texteDelai(int jours)
{
    return jours <= 0 ? QStringLiteral("Comptant") : QString("%1 jours").arg(jours);
}

QString Client::contact(const QString &id, const QString &nomBoutique)
{
    QSqlQuery q;
    q.prepare("SELECT RESPONSABLE FROM CLIENTS WHERE ID = :id");
    q.bindValue(":id", id);
    const QString r = q.exec() && q.next() ? q.value(0).toString().trimmed() : QString();
    return r.isEmpty() ? nomBoutique : r;
}

bool Client::ajouter()
{
    QSqlQuery q;
    q.prepare("INSERT INTO CLIENTS (ID,NOM,EMAIL,TEL,VILLE,STATUT,RESPONSABLE,DELAI_PAIEMENT,PLAFOND,CREDIT,DATE_AJOUT) "
              "VALUES (:id,:nom,:email,:tel,:ville,:statut,:resp,:delai,:p,:c,TO_DATE(:da,'YYYY-MM-DD'))");
    q.bindValue(":id", id);       q.bindValue(":nom", nom);
    q.bindValue(":email", email); q.bindValue(":tel", tel);
    q.bindValue(":ville", ville); q.bindValue(":statut", statut);
    q.bindValue(":resp", responsable); q.bindValue(":delai", delaiPaiement);
    q.bindValue(":p", plafond);   q.bindValue(":c", credit);
    q.bindValue(":da", QDate::currentDate().toString("yyyy-MM-dd"));
    return q.exec();
}

bool Client::modifier()
{
    QSqlQuery q;
    q.prepare("UPDATE CLIENTS SET NOM=:nom,EMAIL=:email,TEL=:tel,VILLE=:ville,STATUT=:statut,"
              "RESPONSABLE=:resp,DELAI_PAIEMENT=:delai,PLAFOND=:p,CREDIT=:c WHERE ID=:id");
    q.bindValue(":id", id);       q.bindValue(":nom", nom);
    q.bindValue(":email", email); q.bindValue(":tel", tel);
    q.bindValue(":ville", ville); q.bindValue(":statut", statut);
    q.bindValue(":resp", responsable); q.bindValue(":delai", delaiPaiement);
    q.bindValue(":p", plafond);   q.bindValue(":c", credit);
    return q.exec();
}

bool Client::supprimer(const QString &id, QString *erreur)
{
    Client c;
    if (!lire(id, c)) {
        if (erreur) *erreur = "Client introuvable.";
        return false;
    }
    // ce qui serait perdu avec lui : on refuse et on dit quoi régler d'abord
    QStringList reste;
    if (c.getCredit() > 0.0005) reste << QString("un crédit de %1 DT à régler").arg(QLocale(QLocale::French).toString(c.getCredit(), 'f', 3));
    if (const double attente = Commande::creditClient(id).attente; attente > 0.0005)     // même livrées : pas encore payées
        reste << QString("%1 DT de commandes en attente de paiement").arg(QLocale(QLocale::French).toString(attente, 'f', 3));
    QSqlQuery q;
    q.prepare("SELECT NVL(AVOIR, 0) FROM CLIENTS WHERE ID=:id");
    q.bindValue(":id", id);
    if (q.exec() && q.next() && q.value(0).toDouble() > 0.0005)
        reste << QString("un avoir de %1 DT à lui rendre").arg(q.value(0).toDouble(), 0, 'f', 3);
    int paquets = 0;
    for (const LigneDepot &l : depots(id)) paquets += l.paquets;
    if (paquets > 0) reste << QString("%1 paquet(s) en dépôt-vente").arg(paquets);
    if (contrat(id).existe()) reste << QString("un contrat de saison");
    q.prepare("SELECT COUNT(*) FROM COMMANDE WHERE ID_CLIENT=:id AND STATUT IN (UNISTR('Pr\\00E9paration'), 'En cours')");
    q.bindValue(":id", id);
    if (q.exec() && q.next() && q.value(0).toInt() > 0)
        reste << QString("%1 commande(s) non terminée(s)").arg(q.value(0).toInt());
    if (!reste.isEmpty()) {
        if (erreur) *erreur = QString("%1 a encore : %2. Réglez cela avant de supprimer ce client.").arg(c.getNom(), reste.join(", "));
        return false;
    }
    retenirNumero(id);
    q.prepare("DELETE FROM CLIENTS WHERE ID=:id");
    q.bindValue(":id", id);
    if (q.exec()) return true;
    if (erreur) *erreur = "Suppression impossible : " + q.lastError().text();
    return false;
}

static Client depuisRequete(QSqlQuery &q)
{
    return Client(q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                  q.value(3).toString(), q.value(4).toString(), q.value(5).toString(),
                  q.value(6).toString(), q.value(7).toInt(),
                  q.value(8).toDouble(), q.value(9).toDouble());
}
static const char *COLS = "ID,NOM,EMAIL,TEL,VILLE,STATUT,RESPONSABLE,NVL(DELAI_PAIEMENT,0),PLAFOND,CREDIT";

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
    for (const Client &c : l) Langue::nomPropre(c.getNom());
    return l;
}

QString Client::prochainId()
{
    QSqlQuery q("SELECT COUNT(*) FROM CLIENTS");
    int n = q.next() ? q.value(0).toInt() + 1 : 1;
    n = qMax(n, QSettings("DarElSanaa", "Numeros").value("client", 0).toInt() + 1);   // jamais le numéro d'un client supprimé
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
    {
        QSqlQuery noms("SELECT NOM FROM CLIENTS");
        while (noms.next()) Langue::nomPropre(noms.value(0).toString());
    }
    // colonneTri vient d'une liste fixe (combobox) => pas d'injection
    // CREDIT = tout ce que la boutique doit : commandes à crédit + commandes en attente de paiement
    const QString du = "(NVL(CREDIT,0) + " + Commande::sqlAttente("CLIENTS.ID") + ")";
    QString sql = "SELECT ID,NOM,RESPONSABLE,EMAIL,TEL,VILLE,STATUT," + du + " AS CREDIT,PLAFOND FROM CLIENTS "
                  "WHERE (UPPER(NOM) LIKE UPPER(:r) OR UPPER(RESPONSABLE) LIKE UPPER(:r) OR UPPER(EMAIL) LIKE UPPER(:r) "
                  "OR REPLACE(TEL,' ','') LIKE REPLACE(:r,' ','') OR UPPER(VILLE) LIKE UPPER(:r))";
    const bool parStatut = statut == "Actif" || statut == "Inactif";
    if (parStatut) sql += " AND STATUT=:s";
    else if (statut == "Nouveaux") sql += " AND DATE_AJOUT >= TRUNC(SYSDATE) - 30";
    else if (statut == "Credit") sql += " AND " + du + " >= 0.7 * PLAFOND AND (NVL(CREDIT,0) > 0 OR (PLAFOND > 0 AND " + du + " > 0))";
    sql += " ORDER BY " + colonneTri + (croissant ? " ASC" : " DESC");

    QSqlQuery q;
    q.prepare(sql);
    // recherche par les PREMIÈRES lettres : « ran » trouve « ranyme », mais « yme » ne trouve rien
    q.bindValue(":r", recherche + "%");
    if (parStatut) q.bindValue(":s", statut);
    q.exec();

    auto *model = new QSqlQueryModel;
    model->setQuery(std::move(q));
    const QStringList h = {"ID", "Boutique", "Responsable", "Email", "Téléphone", "Ville", "Statut"};
    for (int i = 0; i < h.size(); ++i) model->setHeaderData(i, Qt::Horizontal, h[i]);
    return model;
}

QMap<QString, int> Client::statistiques(const QString &critere)
{
    QMap<QString, int> res;
    const QString col = (critere == "VILLE") ? "INITCAP(TRIM(VILLE))" : "STATUT";   // « ezzahra » = « Ezzahra »
    QSqlQuery q("SELECT " + col + ", COUNT(*) FROM CLIENTS GROUP BY " + col);
    while (q.next()) res[q.value(0).toString()] = q.value(1).toInt();
    return res;
}

bool Client::initialiserBase()
{
    // La connexion Oracle (QODBC) est ouverte une seule fois dans main()
    // par le Singleton Connection : on utilise la connexion par defaut.
    QSqlDatabase db = QSqlDatabase::database();
    const bool ok = db.isValid() && db.isOpen();
    if (ok)
        preparerBase();
    return ok;
}

//  BASE : colonnes des métiers de la vente en gros (aucune nouvelle table).
//  Les bases installées avant reçoivent les colonnes au premier démarrage
//  (même principe que Commande::preparerBase) ; script équivalent : sql/maj_sans_perte.sql
void Client::preparerBase()
{
    static bool fait = false;
    if (fait || !QSqlDatabase::database().isOpen()) return;
    fait = true;
    struct Colonne { const char *nom; const char *type; };
    const Colonne colonnes[] = {
        {"GRILLE_TARIF", "VARCHAR2(200)"},        // métier 1 : "20:5;50:10"
        {"CONTRAT_SAISON", "VARCHAR2(1000)"},     // métier 2 : saison|début|fin|produit:paquets:prix,...
        {"PRECOMMANDES", "VARCHAR2(1000)"},       // métier 3 : produit:paquets:date;...
        {"DEPOT_VENTE", "VARCHAR2(1000)"},        // métier 4 : produit:paquets:prix:date;...
        {"HISTO_DEPOT", "VARCHAR2(1000)"},        // métier 4 : date|vendus|montant|retour;...
        {"AVOIR", "NUMBER(10,3) DEFAULT 0 NOT NULL"},   // métier 5 : avoir à déduire de la prochaine commande
        {"ANNEE_RISTOURNE", "NUMBER(4)"},        // métier 5 : dernière année de ristourne donnée
        {"RESPONSABLE", "VARCHAR2(100)"},       // coordonnées : personne de contact dans la boutique
        {"RELANCES", "VARCHAR2(200)"},           // suivi : dernier contact par raison, voir client/suiviclient.h
        {"DELAI_PAIEMENT", "NUMBER(3) DEFAULT 0 NOT NULL"}};   // jours accordés pour payer (0 = comptant)
    for (const Colonne &c : colonnes) {
        QSqlQuery test;
        if (test.exec(QString("SELECT %1 FROM CLIENTS WHERE 1 = 0").arg(c.nom)))
            continue;
        QSqlQuery ajout;
        if (!ajout.exec(QString("ALTER TABLE CLIENTS ADD (%1 %2)").arg(c.nom, c.type)))
            qWarning("CLIENTS.%s : %s", c.nom, qPrintable(ajout.lastError().text()));
    }
}

// colonne = une des colonnes ci-dessus (texte fixe dans le code : pas d'injection)
QString Client::lireTexte(const QString &id, const char *colonne)
{
    QSqlQuery q;
    q.prepare(QString("SELECT %1 FROM CLIENTS WHERE ID = :id").arg(colonne));
    q.bindValue(":id", id);
    return q.exec() && q.next() ? q.value(0).toString() : QString();
}

bool Client::ecrireTexte(const QString &id, const char *colonne, const QString &valeur)
{
    QSqlQuery q;
    q.prepare(QString("UPDATE CLIENTS SET %1 = :v WHERE ID = :id").arg(colonne));
    q.bindValue(":v", valeur.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(valeur));
    q.bindValue(":id", id);
    if (!q.exec()) {
        qWarning("CLIENTS.%s : %s", colonne, qPrintable(q.lastError().text()));
        return false;
    }
    return true;
}

QString Client::nomProduit(int idProduit)
{
    QSqlQuery q;
    q.prepare("SELECT NOM FROM PRODUIT WHERE ID_PRODUIT = :id");
    q.bindValue(":id", idProduit);
    if (q.exec() && q.next())
        return q.value(0).toString();
    return QString("PRD-%1 (supprimé)").arg(idProduit, 4, 10, QChar('0'));
}

static double arrondi3(double v)
{
    return qRound64(v * 1000.0) / 1000.0;
}

//  MÉTIER 1 : GRILLE TARIFAIRE PAR BOUTIQUE
//  Remise = remise du niveau de fidélité de la boutique (module Commandes) + palier de quantité
//  de SA grille (CLIENTS.GRILLE_TARIF, sinon la grille par défaut). Appliquée dans la facture pro forma.
const QList<PalierTarif> Client::GRILLE_DEFAUT = {{20, 5.0}, {50, 10.0}};

QList<PalierTarif> Client::grilleTarif(const QString &id, bool *personnalisee)
{
    QList<PalierTarif> paliers;
    for (const QString &partie : lireTexte(id, "GRILLE_TARIF").split(';', Qt::SkipEmptyParts)) {
        PalierTarif p;
        p.paquets = partie.section(':', 0, 0).toInt();
        p.remise = partie.section(':', 1, 1).toDouble();
        if (p.paquets > 0 && p.remise > 0)
            paliers.append(p);
    }
    if (personnalisee) *personnalisee = !paliers.isEmpty();
    if (paliers.isEmpty())
        paliers = GRILLE_DEFAUT;
    std::sort(paliers.begin(), paliers.end(), [](const PalierTarif &a, const PalierTarif &b) {
        return a.paquets < b.paquets;
    });
    return paliers;
}

bool Client::enregistrerGrille(const QString &id, const QList<PalierTarif> &paliers)
{
    QList<PalierTarif> tries = paliers;
    std::sort(tries.begin(), tries.end(), [](const PalierTarif &a, const PalierTarif &b) {
        return a.paquets < b.paquets;
    });
    QStringList parts;
    for (const PalierTarif &p : tries)
        if (p.paquets > 0 && p.remise > 0)
            parts << QString("%1:%2").arg(p.paquets).arg(QString::number(p.remise, 'f', 1));
    return ecrireTexte(id, "GRILLE_TARIF", parts.join(';'));
}

//  MÉTIER 2 : CONTRAT DE SAISON
//  CLIENTS.CONTRAT_SAISON = "Hiver 2026|2026-12-01|2027-02-28|12:40:85.000,15:20:60.000"
//  Les paquets livrés ne sont pas recopiés : ils sont comptés dans les commandes de la boutique
//  (CONTENIR + COMMANDE) passées pendant la saison.
int ContratSaison::totalPaquets() const
{
    int n = 0;
    for (const LigneContrat &l : lignes) n += l.paquets;
    return n;
}

int ContratSaison::totalLivres() const
{
    int n = 0;
    for (const LigneContrat &l : lignes) n += qMin(l.livres, l.paquets);
    return n;
}

double ContratSaison::montantTotal() const
{
    double m = 0;
    for (const LigneContrat &l : lignes) m += l.montant();
    return m;
}

double ContratSaison::montantLivre() const
{
    double m = 0;
    for (const LigneContrat &l : lignes) m += qMin(l.livres, l.paquets) * l.prixPaquet;
    return m;
}

int ContratSaison::avancement() const
{
    const int total = totalPaquets();
    return total > 0 ? qRound(100.0 * totalLivres() / total) : 0;
}

int ContratSaison::avancementAttendu() const
{
    const QDate aujourdhui = QDate::currentDate();
    if (!debut.isValid() || !fin.isValid() || aujourdhui < debut) return 0;
    if (aujourdhui >= fin) return 100;
    const qint64 total = qMax<qint64>(1, debut.daysTo(fin));
    return qRound(100.0 * debut.daysTo(aujourdhui) / total);
}

ContratSaison Client::contrat(const QString &id)
{
    ContratSaison c;
    const QStringList champs = lireTexte(id, "CONTRAT_SAISON").split('|');
    if (champs.size() < 4)
        return c;
    c.saison = champs[0];
    c.debut = QDate::fromString(champs[1], "yyyy-MM-dd");
    c.fin = QDate::fromString(champs[2], "yyyy-MM-dd");
    for (const QString &partie : champs[3].split(',', Qt::SkipEmptyParts)) {
        LigneContrat l;
        l.idProduit = partie.section(':', 0, 0).toInt();
        l.paquets = partie.section(':', 1, 1).toInt();
        l.prixPaquet = partie.section(':', 2, 2).toDouble();
        if (l.idProduit <= 0 || l.paquets <= 0)
            continue;
        l.nom = nomProduit(l.idProduit);

        QSqlQuery q;
        q.prepare("SELECT m.STATUT, NVL(SUM(c.QUANTITE), 0) FROM CONTENIR c "
                  "JOIN COMMANDE m ON m.ID = c.ID_COMMANDE "
                  "WHERE m.ID_CLIENT = :client AND c.ID_PRODUIT = :produit "
                  "AND m.DATE_COMMANDE >= TO_DATE(:debut,'YYYY-MM-DD') "
                  "AND m.DATE_COMMANDE < TO_DATE(:fin,'YYYY-MM-DD') + 1 "   // le dernier jour compte en entier
                  "GROUP BY m.STATUT");
        q.bindValue(":client", id);
        q.bindValue(":produit", l.idProduit);
        q.bindValue(":debut", c.debut.toString("yyyy-MM-dd"));
        q.bindValue(":fin", c.fin.toString("yyyy-MM-dd"));
        if (q.exec())
            while (q.next()) {
                const QString statut = q.value(0).toString();
                if (statut == "Livrée") l.livres += q.value(1).toInt();
                else if (statut != "Annulée") l.enRoute += q.value(1).toInt();
            }
        c.lignes.append(l);
    }
    return c;
}

bool Client::enregistrerContrat(const QString &id, const ContratSaison &c)
{
    QStringList lignes;
    for (const LigneContrat &l : c.lignes)
        if (l.idProduit > 0 && l.paquets > 0)
            lignes << QString("%1:%2:%3").arg(l.idProduit).arg(l.paquets).arg(QString::number(l.prixPaquet, 'f', 3));
    if (lignes.isEmpty())
        return supprimerContrat(id);
    QString saison = c.saison;
    saison.replace('|', ' ');
    const QString texte = QString("%1|%2|%3|%4").arg(saison.trimmed(), c.debut.toString("yyyy-MM-dd"),
                                                     c.fin.toString("yyyy-MM-dd"), lignes.join(','));
    return texte.toUtf8().size() <= 1000 && ecrireTexte(id, "CONTRAT_SAISON", texte);
}

bool Client::supprimerContrat(const QString &id)
{
    return ecrireTexte(id, "CONTRAT_SAISON", QString());
}

QList<QPair<Client, ContratSaison>> Client::contratsEnCours()
{
    QList<QPair<Client, ContratSaison>> res;
    QSqlQuery q("SELECT ID FROM CLIENTS WHERE CONTRAT_SAISON IS NOT NULL ORDER BY NOM");
    while (q.next()) {
        Client cl;
        const QString id = q.value(0).toString();
        const ContratSaison c = contrat(id);
        if (c.existe() && lire(id, cl))
            res.append({cl, c});
    }
    return res;
}

//  MÉTIER 3 : PRÉ-COMMANDE SUR COLLECTION
//  Chaque boutique garde ses réservations : CLIENTS.PRECOMMANDES = "12:10:2026-12-01;15:5:2026-12-02".
//  Le seuil de chaque modèle et la date d'envoi de la demande de production sont des réglages
//  de l'application (QSettings) : aucune colonne dans PRODUIT.
namespace {
struct ReservationTexte { int idProduit = 0; int paquets = 0; QDate date; };

QList<ReservationTexte> lireReservations(const QString &texte)
{
    QList<ReservationTexte> res;
    for (const QString &partie : texte.split(';', Qt::SkipEmptyParts)) {
        ReservationTexte r;
        r.idProduit = partie.section(':', 0, 0).toInt();
        r.paquets = partie.section(':', 1, 1).toInt();
        r.date = QDate::fromString(partie.section(':', 2, 2), "yyyy-MM-dd");
        if (r.idProduit > 0 && r.paquets > 0)
            res.append(r);
    }
    return res;
}

QString ecrireReservations(const QList<ReservationTexte> &liste)
{
    QStringList parts;
    for (const ReservationTexte &r : liste)
        parts << QString("%1:%2:%3").arg(r.idProduit).arg(r.paquets).arg(r.date.toString("yyyy-MM-dd"));
    return parts.join(';');
}

QSettings &reglagesMetiers()
{
    static QSettings s("DarSan3a", "MetiersClients");
    return s;
}
} // namespace

int Client::seuilPrecommande(int idProduit)
{
    return reglagesMetiers().value(QString("precommande/seuil/%1").arg(idProduit), SEUIL_PRECOMMANDE_DEFAUT).toInt();
}

void Client::setSeuilPrecommande(int idProduit, int seuil)
{
    reglagesMetiers().setValue(QString("precommande/seuil/%1").arg(idProduit), qMax(1, seuil));
}

void Client::marquerDemandeEnvoyee(int idProduit, bool envoyee)
{
    const QString cle = QString("precommande/envoi/%1").arg(idProduit);
    if (envoyee)
        reglagesMetiers().setValue(cle, QDate::currentDate().toString("yyyy-MM-dd"));
    else
        reglagesMetiers().remove(cle);
}

QList<ModelePrecommande> Client::precommandes()
{
    QMap<int, ModelePrecommande> modeles;
    QSqlQuery q("SELECT ID, NOM, PRECOMMANDES FROM CLIENTS WHERE PRECOMMANDES IS NOT NULL ORDER BY NOM");
    while (q.next())
        for (const ReservationTexte &r : lireReservations(q.value(2).toString())) {
            ModelePrecommande &m = modeles[r.idProduit];
            m.idProduit = r.idProduit;
            m.total += r.paquets;
            m.reservations.append({q.value(0).toString(), q.value(1).toString(), r.idProduit, r.paquets, r.date});
        }
    QList<ModelePrecommande> res;
    for (ModelePrecommande &m : modeles) {
        m.nom = nomProduit(m.idProduit);
        m.seuil = seuilPrecommande(m.idProduit);
        m.demandeEnvoyee = QDate::fromString(
            reglagesMetiers().value(QString("precommande/envoi/%1").arg(m.idProduit)).toString(), "yyyy-MM-dd");
        std::sort(m.reservations.begin(), m.reservations.end(), [](const Reservation &a, const Reservation &b) {
            return a.paquets > b.paquets;
        });
        res.append(m);
    }
    std::sort(res.begin(), res.end(), [](const ModelePrecommande &a, const ModelePrecommande &b) {
        return a.total * b.seuil > b.total * a.seuil;   // les plus proches du seuil d'abord
    });
    return res;
}

ModelePrecommande Client::precommande(int idProduit)
{
    for (const ModelePrecommande &m : precommandes())
        if (m.idProduit == idProduit)
            return m;
    ModelePrecommande vide;
    vide.idProduit = idProduit;
    vide.nom = nomProduit(idProduit);
    vide.seuil = seuilPrecommande(idProduit);
    return vide;
}

bool Client::reserver(const QString &idClient, int idProduit, int paquets)
{
    if (idClient.isEmpty() || idProduit <= 0 || paquets <= 0)
        return false;
    QList<ReservationTexte> liste = lireReservations(lireTexte(idClient, "PRECOMMANDES"));
    bool trouve = false;
    for (ReservationTexte &r : liste)
        if (r.idProduit == idProduit) {
            r.paquets += paquets;
            r.date = QDate::currentDate();
            trouve = true;
        }
    if (!trouve)
        liste.append({idProduit, paquets, QDate::currentDate()});
    const QString texte = ecrireReservations(liste);
    return texte.size() <= 1000 && ecrireTexte(idClient, "PRECOMMANDES", texte);
}

bool Client::annulerReservation(const QString &idClient, int idProduit)
{
    QList<ReservationTexte> liste = lireReservations(lireTexte(idClient, "PRECOMMANDES"));
    liste.erase(std::remove_if(liste.begin(), liste.end(),
                               [idProduit](const ReservationTexte &r) { return r.idProduit == idProduit; }),
                liste.end());
    return ecrireTexte(idClient, "PRECOMMANDES", ecrireReservations(liste));
}

bool Client::cloturerPrecommande(int idProduit)
{
    bool ok = true;
    for (const Reservation &r : precommande(idProduit).reservations)
        ok = annulerReservation(r.idClient, idProduit) && ok;
    marquerDemandeEnvoyee(idProduit, false);
    return ok;
}

//  MÉTIER 4 : DÉPÔT-VENTE
//  CLIENTS.DEPOT_VENTE = "12:10:85.000:2026-12-01;..." (produit : paquets : prix d'un paquet : date)
//  Déposer : les paquets sortent du stock (PRODUIT.QUANTITE). Fin du mois : ce qui est vendu est
//  facturé (ajouté au crédit de la boutique), le reste revient dans le stock.
namespace {
QList<LigneDepot> lireDepots(const QString &texte)
{
    QList<LigneDepot> res;
    for (const QString &partie : texte.split(';', Qt::SkipEmptyParts)) {
        LigneDepot l;
        l.idProduit = partie.section(':', 0, 0).toInt();
        l.paquets = partie.section(':', 1, 1).toInt();
        l.prixPaquet = partie.section(':', 2, 2).toDouble();
        l.date = QDate::fromString(partie.section(':', 3, 3), "yyyy-MM-dd");
        if (l.idProduit > 0 && l.paquets > 0)
            res.append(l);
    }
    return res;
}

QString ecrireDepots(const QList<LigneDepot> &liste)
{
    QStringList parts;
    for (const LigneDepot &l : liste)
        parts << QString("%1:%2:%3:%4").arg(l.idProduit).arg(l.paquets)
                     .arg(QString::number(l.prixPaquet, 'f', 3), l.date.toString("yyyy-MM-dd"));
    return parts.join(';');
}
} // namespace

QList<LigneDepot> Client::depots(const QString &id)
{
    QList<LigneDepot> liste = lireDepots(lireTexte(id, "DEPOT_VENTE"));
    for (LigneDepot &l : liste)
        l.nom = nomProduit(l.idProduit);
    return liste;
}

bool Client::deposer(const QString &id, int idProduit, int paquets, QString *erreur)
{
    Produit p;
    if (paquets <= 0 || !p.charger(idProduit)) {
        if (erreur) *erreur = "Produit introuvable.";
        return false;
    }
    QList<LigneDepot> liste = lireDepots(lireTexte(id, "DEPOT_VENTE"));
    const double prix = arrondi3(p.prixPaquet());
    bool fusion = false;
    for (LigneDepot &l : liste)
        if (l.idProduit == idProduit && qAbs(l.prixPaquet - prix) < 0.0005) {   // même article, même prix
            l.paquets += paquets;
            fusion = true;
        }
    if (!fusion)
        liste.append({idProduit, QString(), paquets, prix, QDate::currentDate()});
    const QString texte = ecrireDepots(liste);
    if (texte.size() > 1000) {
        if (erreur) *erreur = "Trop d'articles en dépôt chez cette boutique : clôturez d'abord le mois.";
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();                    // tout ou rien : stock + dépôt
    QSqlQuery stock;
    stock.prepare("UPDATE PRODUIT SET QUANTITE = QUANTITE - :n WHERE ID_PRODUIT = :id AND QUANTITE >= :n2");
    stock.bindValue(":n", paquets);
    stock.bindValue(":id", idProduit);
    stock.bindValue(":n2", paquets);
    if (!stock.exec() || stock.numRowsAffected() <= 0) {
        db.rollback();
        if (erreur) *erreur = QString("Stock insuffisant : %1 paquet(s) de « %2 » en stock.")
                                  .arg(p.stockPaquets()).arg(p.nom());
        return false;
    }
    if (!ecrireTexte(id, "DEPOT_VENTE", texte)) {
        db.rollback();
        if (erreur) *erreur = "Le dépôt n'a pas pu être enregistré.";
        return false;
    }
    return db.commit();
}

bool Client::cloturerDepot(const QString &id, const QList<int> &vendus, ClotureDepot *resultat, QString *erreur)
{
    const QList<LigneDepot> liste = lireDepots(lireTexte(id, "DEPOT_VENTE"));
    if (liste.isEmpty()) {
        if (erreur) *erreur = "Aucun paquet en dépôt chez cette boutique.";
        return false;
    }
    ClotureDepot c;
    c.date = QDate::currentDate();

    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();                    // tout ou rien : retour au stock + facture + dépôt vidé
    for (int i = 0; i < liste.size(); ++i) {
        const LigneDepot &l = liste[i];
        const int v = qBound(0, vendus.value(i, 0), l.paquets);
        const int retour = l.paquets - v;
        c.vendus += v;
        c.retour += retour;
        c.montant += v * l.prixPaquet;
        if (retour > 0) {                // le reste revient dans le stock
            QSqlQuery q;
            q.prepare("UPDATE PRODUIT SET QUANTITE = QUANTITE + :n WHERE ID_PRODUIT = :id");
            q.bindValue(":n", retour);
            q.bindValue(":id", l.idProduit);
            if (!q.exec()) {
                db.rollback();
                if (erreur) *erreur = q.lastError().text();
                return false;
            }
        }
    }
    c.montant = arrondi3(c.montant);
    if (c.montant > 0) {                 // ce qui est vendu est facturé : la boutique le doit
        QSqlQuery q;
        q.prepare("UPDATE CLIENTS SET CREDIT = ROUND(NVL(CREDIT, 0) + :m, 3) WHERE ID = :id");
        c.montantTtc = arrondi3(c.montant * (1.0 + Produit::TAUX_TVA) + Produit::TIMBRE_FISCAL);   // comme les commandes : dû TTC
        q.bindValue(":m", c.montantTtc);
        q.bindValue(":id", id);
        if (!q.exec()) {
            db.rollback();
            if (erreur) *erreur = q.lastError().text();
            return false;
        }
    }
    QStringList histo = lireTexte(id, "HISTO_DEPOT").split(';', Qt::SkipEmptyParts);
    histo.prepend(QString("%1|%2|%3|%4").arg(c.date.toString("yyyy-MM-dd")).arg(c.vendus)
                      .arg(QString::number(c.montant, 'f', 3)).arg(c.retour));
    while (histo.size() > 12 || histo.join(';').size() > 1000)
        histo.removeLast();
    if (!ecrireTexte(id, "DEPOT_VENTE", QString()) || !ecrireTexte(id, "HISTO_DEPOT", histo.join(';'))) {
        db.rollback();
        if (erreur) *erreur = "Le dépôt n'a pas pu être clôturé.";
        return false;
    }
    if (!db.commit()) {
        if (erreur) *erreur = "Validation impossible dans Oracle.";
        return false;
    }
    if (resultat) *resultat = c;
    return true;
}

QList<ClotureDepot> Client::historiqueDepot(const QString &id)
{
    QList<ClotureDepot> res;
    for (const QString &partie : lireTexte(id, "HISTO_DEPOT").split(';', Qt::SkipEmptyParts)) {
        const QStringList ch = partie.split('|');
        if (ch.size() < 4) continue;
        res.append({QDate::fromString(ch[0], "yyyy-MM-dd"), ch[1].toInt(), ch[2].toDouble(), ch[3].toInt()});
    }
    return res;
}

QList<QPair<Client, QList<LigneDepot>>> Client::boutiquesEnDepot()
{
    QList<QPair<Client, QList<LigneDepot>>> res;
    QSqlQuery q("SELECT ID FROM CLIENTS WHERE DEPOT_VENTE IS NOT NULL ORDER BY NOM");
    while (q.next()) {
        Client c;
        const QString id = q.value(0).toString();
        const QList<LigneDepot> l = depots(id);
        if (!l.isEmpty() && lire(id, c))
            res.append({c, l});
    }
    return res;
}

//  MÉTIER 5 : RISTOURNE ANNUELLE
//  Achats de l'année = commandes « Livrée » de la boutique. Au-dessus du seuil : avoir = achats x taux,
//  ajouté à CLIENTS.AVOIR et à accorder en remise sur le prochain devis.
//  CLIENTS.ANNEE_RISTOURNE empêche de donner deux fois la ristourne d'une même année.
QList<LigneRistourne> Client::ristournes(int annee, double seuil, double taux)
{
    QMap<QString, double> achats;
    QSqlQuery q;
    q.prepare("SELECT ID_CLIENT, NVL(SUM(MONTANT), 0) FROM COMMANDE "
              "WHERE STATUT = :livree AND EXTRACT(YEAR FROM DATE_COMMANDE) = :annee AND ID_CLIENT IS NOT NULL "
              "GROUP BY ID_CLIENT");
    q.bindValue(":livree", QString("Livrée"));
    q.bindValue(":annee", annee);
    if (q.exec())
        while (q.next())
            achats[q.value(0).toString()] = q.value(1).toDouble();

    QList<LigneRistourne> res;
    QSqlQuery c("SELECT ID, NOM, NVL(AVOIR, 0), NVL(ANNEE_RISTOURNE, 0) FROM CLIENTS ORDER BY NOM");
    while (c.next()) {
        LigneRistourne l;
        l.id = c.value(0).toString();
        l.nom = c.value(1).toString();
        l.avoirActuel = c.value(2).toDouble();
        l.dejaAttribuee = c.value(3).toInt() >= annee;
        l.achats = achats.value(l.id, 0);
        l.eligible = seuil > 0 && l.achats >= seuil;
        l.avoirCalcule = l.eligible ? arrondi3(l.achats * taux / 100.0) : 0;
        res.append(l);
    }
    std::sort(res.begin(), res.end(), [](const LigneRistourne &a, const LigneRistourne &b) {
        return a.achats > b.achats;
    });
    return res;
}

int Client::attribuerRistournes(int annee, double seuil, double taux, double *total)
{
    int n = 0;
    double somme = 0;
    for (const LigneRistourne &l : ristournes(annee, seuil, taux)) {
        if (!l.eligible || l.dejaAttribuee || l.avoirCalcule <= 0)
            continue;
        QSqlQuery q;
        q.prepare("UPDATE CLIENTS SET AVOIR = NVL(AVOIR, 0) + :a, ANNEE_RISTOURNE = :annee "
                  "WHERE ID = :id AND (ANNEE_RISTOURNE IS NULL OR ANNEE_RISTOURNE < :annee2)");
        q.bindValue(":a", l.avoirCalcule);
        q.bindValue(":annee", annee);
        q.bindValue(":id", l.id);
        q.bindValue(":annee2", annee);
        if (q.exec() && q.numRowsAffected() > 0) {
            ++n;
            somme += l.avoirCalcule;
        }
    }
    if (total) *total = arrondi3(somme);
    return n;
}

//  MODULE CLIENT - SUIVI DES BOUTIQUES (partie métier) : voir suiviclient.h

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
