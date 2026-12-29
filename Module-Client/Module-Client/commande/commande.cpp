#include "commande.h"
#include <QSqlError>
#include "parametres.h"
#include "designinterface.h"
#include "design.h"
#include "mainwindow.h"
#include "langue.h"
#include "ui_mainwindow.h"
#include "commandeinterface.h"
#include "produit.h"
#include "produitinterface.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QApplication>
#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLocale>
#include <QMap>
#include <QMenu>
#include <QPageSize>
#include <QPainter>
#include <QPainterPath>
#include <QPdfWriter>
#include <QPixmap>
#include <QPrintDialog>
#include <QPrinter>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QStandardPaths>
#include <QTextDocumentFragment>
#include <QTextStream>
#include <QTimer>
#include <QSettings>
#include <QUrl>
#include <QVBoxLayout>
#include <QVariant>
#include <algorithm>
#include <private/qzipwriter_p.h>
#include <cmath>
#include <vector>
#include <cstdlib>
#include <QCryptographicHash>
#include <QHostAddress>
#include <QImage>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QHash>
#include <QThread>
#include <QtMath>
#include <memory>
#include <QBuffer>
#ifdef AVEC_EQUIPEMENT
#include "equipementinterface.h"
#endif
#ifdef AVEC_FOURNISSEUR
#include "fournisseurinterface.h"
#endif
#ifdef AVEC_CLIENT
#include "client.h"   // adresseClient : adresse et position du client
#else
// projet sans le module Clients : les deux lectures utiles de la table CLIENTS
#include <QSqlQuery>
struct Client
{
    static QString contact(const QString &id, const QString &nomBoutique)
    {
        QSqlQuery q;
        q.prepare("SELECT RESPONSABLE FROM CLIENTS WHERE ID = :id");
        q.bindValue(":id", id);
        const QString r = q.exec() && q.next() ? q.value(0).toString().trimmed() : QString();
        return r.isEmpty() ? nomBoutique : r;
    }
};
static bool adresseClient(const QString &idClient, QString *adresse, double *lat, double *lon)
{
    QSqlQuery q;
    q.prepare("SELECT ADRESSE, LATITUDE, LONGITUDE FROM CLIENTS WHERE ID = :id");
    q.bindValue(":id", idClient);
    if (!q.exec() || !q.next()) return false;
    if (adresse) *adresse = q.value(0).toString();
    const bool aPosition = !q.value(1).isNull() && !q.value(2).isNull();
    if (lat) *lat = aPosition ? q.value(1).toDouble() : 0;
    if (lon) *lon = aPosition ? q.value(2).toDouble() : 0;
    return aPosition;
}
#endif

//  MODULE COMMANDE (avec la livraison) - tout le code sauf les graphiques
//    1. classe Commande (CRUD, règles de gestion)
//    2. métiers avancés : voix, OCR, étiquette + code-barres, notifications Windows, e-mail
//    3. centre de notifications de l'application (cloche)
//    4. page Commandes : tableau, filtres, formulaire, détail, plein écran
//    5. export Excel / PDF
//  Les graphiques (répartition + statistiques) sont dans commandechart.cpp.
// devis, fabrication, facture : module Produits (produit.h / produitinterface.h)

// nouveaux métiers (PARTIE 6)

// Sons de la commande (sounds/commande.wav, sounds/fete.wav) : module Paramètres (classe Sons),
// coupés quand l'utilisateur retire les sons dans « Mon profil »

// Prix des produits HORS TAXES : le client paie HT + TVA 19 % + timbre fiscal (mêmes taux que le devis)
double ttcDepuisHt(double ht) { return ht > 0 ? ht * (1.0 + Produit::TAUX_TVA) + Produit::TIMBRE_FISCAL : 0.0; }
double totalTtcCmd(const Commande &c) { return ttcDepuisHt(c.getTotal()); }

double resteDuCmd(const Commande &c)
{
    QSqlQuery a;                                     // (table créée au premier avoir : absente = aucun avoir)
    a.prepare("SELECT NVL(SUM(MONTANT_TTC), 0) FROM AVOIR WHERE ID_COMMANDE = :id");
    a.bindValue(":id", c.getId());
    const double avoirs = a.exec() && a.next() ? a.value(0).toDouble() : 0.0;
    return qMax(0.0, totalTtcCmd(c) - avoirs);
}
static double tvaCmd(const Commande &c) { return c.getTotal() * Produit::TAUX_TVA; }

QString Entreprise::mentionsLegales()
{
    return QString("%1 · %2 · MF : %3 · RNE : %4 · Tél. : %5 · %6")
        .arg(RAISON_SOCIALE, ADRESSE, MATRICULE, RNE, TELEPHONE, EMAIL);
}
// données personnelles des clients (loi organique n° 2004-63 du 27 juillet 2004)
static const QString MENTION_DONNEES_PERSO = QStringLiteral(
    "Vos données (nom, téléphone, adresse, signature) servent uniquement au traitement et à la livraison de vos "
    "commandes (loi organique n° 2004-63). Droit d'accès, de rectification et d'opposition : %1");

namespace {

// Composition d'un paquet <-> texte "XS:5;S:5;..." (colonne CONTENIR.COMPOSITION)
QString compositionEnTexteCmd(const QMap<QString, int> &compo)
{
    QStringList parties;
    for (const QString &t : Produit::TAILLES)
        if (compo.value(t, 0) > 0) parties << t + ":" + QString::number(compo.value(t));
    return parties.join(";");
}
QMap<QString, int> lireCompositionCmd(const QString &texte)
{
    QMap<QString, int> compo;
    for (const QString &partie : texte.split(';', Qt::SkipEmptyParts)) {
        const QString taille = partie.section(':', 0, 0).trimmed().toUpper();
        if (!Produit::TAILLES.contains(taille)) continue;
        const int n = partie.contains(':') ? partie.section(':', 1, 1).trimmed().toInt() : 1;
        if (n > 0) compo[taille] = n;
    }
    return compo;
}
} // namespace

// Journal des envois au client (e-mail) : envois_clients.log à côté de l'exécutable
void journalEnvoi(const QString &ligne)
{
    QFile f(QCoreApplication::applicationDirPath() + "/envois_clients.log");
    if (!f.open(QIODevice::Append | QIODevice::Text)) return;
    QTextStream(&f) << QDateTime::currentDateTime().toString("dd/MM HH:mm:ss") << "  " << ligne << '\n';
}

//  PARTIE 1 : classe Commande

//  COMMANDE (Modele) : requetes preparees  prepare() + bindValue() + exec()

Commande::Commande(QString id, QString idClient, QString client, QDate dateCommande, QString statut,
                   QString paiement, QVector<LigneCommande> lignes)
{
    this->id = id;
    this->idClient = idClient;
    this->client = client;
    this->dateCommande = dateCommande;
    this->statut = statut;
    this->paiement = paiement;
    this->lignes = lignes;
}

double Commande::getTotalBrut() const
{
    double total = 0;
    for (const LigneCommande &l : lignes) total += l.quantite * l.prix;
    return total;
}

// montant a payer : la remise de fidelite est deduite (arrondi au millime)
double Commande::getTotal() const
{
    return qRound64(getTotalBrut() * (100.0 - remise) * 10.0) / 1000.0;
}

QString Commande::getNumLivraison() const
{
    return "LIV-" + id.mid(4);           // CMD-001 -> LIV-001
}

// Change le stock d'un produit (table PRODUIT, colonne QUANTITE = paquets)
// quantite < 0 : sortie du stock (refusee si le stock est insuffisant)
bool Commande::changerStock(int idProduit, int quantite)
{
    QSqlQuery query;
    query.prepare("UPDATE PRODUIT SET QUANTITE = QUANTITE + :q "
                  "WHERE ID_PRODUIT = :id AND QUANTITE + :q2 >= 0");
    query.bindValue(":q", quantite);
    query.bindValue(":id", idProduit);
    query.bindValue(":q2", quantite);
    return query.exec() && query.numRowsAffected() > 0;
}

// Lignes de la commande (CONTENIR), livreur (LIVRER) et sortie du stock des produits
bool Commande::enregistrerLignesEtLivreur(QString *erreur)
{
    for (const LigneCommande &l : lignes) {
        QSqlQuery query;
        query.prepare("INSERT INTO CONTENIR (ID_COMMANDE, ID_PRODUIT, QUANTITE, COMPOSITION) "
                      "VALUES (:cmd, :prod, :q, :compo)");
        query.bindValue(":cmd", id);
        query.bindValue(":prod", l.idProduit);
        query.bindValue(":q", l.quantite);
        const QString compo = compositionEnTexteCmd(l.composition);
        query.bindValue(":compo", compo.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(compo));
        if (!query.exec()) {
            if (erreur) *erreur = query.lastError().text();
            return false;
        }
        if (reserveStock(statut) && !changerStock(l.idProduit, -l.quantite)) {
            if (erreur) *erreur = QString("Stock insuffisant pour « %1 ».").arg(l.nom);
            return false;
        }
    }

    if (idLivreur > 0) {
        QSqlQuery query;
        query.prepare("INSERT INTO LIVRER (ID_COMMANDE, ID_EMPLOYE) VALUES (:cmd, :emp)");
        query.bindValue(":cmd", id);
        query.bindValue(":emp", idLivreur);
        if (!query.exec()) {
            if (erreur) *erreur = query.lastError().text();
            return false;
        }
    }
    return true;
}

//  CRUD - CREATE : Commande::ajouter()
//  But      : enregistrer une NOUVELLE commande et sa livraison.
//  Tables   : COMMANDE (la commande + la livraison), CONTENIR (les produits),
//             LIVRER (le livreur), PRODUIT (le stock diminue).
//  Étapes   : 1) verifier() : contrôle des règles de gestion (client, produits, adresse,
//                dates, statut « Préparation » obligatoire...). Si une règle n'est pas
//                respectée, on s'arrête et le message d'erreur revient au formulaire.
//             2) db.transaction() : début d'une transaction (tout ou rien).
//             3) INSERT INTO COMMANDE avec une requête préparée : prepare() + bindValue()
//                -> pas d'injection SQL, les dates et les accents passent sans problème.
//             4) enregistrerLignesEtLivreur() : INSERT dans CONTENIR et LIVRER + sortie du stock.
//             5) commit() si tout est bon, sinon rollback() : rien n'est enregistré à moitié.
//  Retour   : true si la commande est enregistrée ; sinon false et *erreur contient la raison.
bool Commande::ajouter(QString *erreur)
{
    // remise de fidelite : niveau du client
    // (commande venant d'un devis confirme : la remise accordee dans le devis)
    remise = remiseImposee >= 0 ? qBound(0.0, remiseImposee, 100.0) : fideliteClient(idClient, dateCommande).remise();

    QString regle = verifier();                      // regles metier d'une nouvelle commande
    if (regle.isEmpty()) regle = verifierCredit();   // plafond de credit du client
    if (!regle.isEmpty()) {
        if (erreur) *erreur = regle;
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();                                // tout ou rien : commande + lignes + stock + credit

    QSqlQuery query;
    // prepare() prend la requete en parametre pour la preparer a l'execution
    query.prepare("INSERT INTO COMMANDE (ID, ID_CLIENT, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, MONTANT, "
                  "NUM_LIVRAISON, ADRESSE, LIVREUR, DATE_LIVRAISON, STATUT_LIVRAISON, REMISE) "
                  "VALUES (:id, :idClient, :client, TO_DATE(:date,'YYYY-MM-DD'), :statut, :paiement, :montant, "
                  ":num, :adresse, :livreur, TO_DATE(:dateLiv,'YYYY-MM-DD'), :statutLiv, :remise)");
    // Creation des variables liees
    query.bindValue(":id", id);
    query.bindValue(":idClient", idClient);
    query.bindValue(":client", client);
    query.bindValue(":date", dateCommande.toString("yyyy-MM-dd"));
    query.bindValue(":statut", statut);
    query.bindValue(":paiement", paiement);
    query.bindValue(":montant", getTotal());
    query.bindValue(":num", getNumLivraison());
    query.bindValue(":adresse", adresse);
    query.bindValue(":livreur", livreur);
    query.bindValue(":dateLiv", dateLivraison.toString("yyyy-MM-dd"));
    query.bindValue(":statutLiv", statutLivraisonPourBase());   // Annulée -> NULL
    query.bindValue(":remise", remise);

    if (!query.exec()) {                             // exec() envoie la requete pour l'executer
        if (erreur) *erreur = query.lastError().text();
        db.rollback();
        return false;
    }
    if (!enregistrerLignesEtLivreur(erreur)) {
        db.rollback();
        return false;
    }
    const double credit = impactCredit(paiement, statut, getTotal());
    if (credit > 0 && !changerCredit(idClient, credit)) {
        if (erreur) *erreur = "Le crédit du client n'a pas pu être mis à jour.";
        db.rollback();
        return false;
    }
    if (!db.commit()) {
        if (erreur) *erreur = "La base n'a pas confirmé l'enregistrement : rien n'a été changé. Réessayez.";
        db.rollback();
        return false;
    }

    QString detail = QString("Commande enregistrée · %1 DT").arg(QLocale(QLocale::French).toString(double(getTotal()), 'f', 3));
    if (remise > 0) detail += remiseImposee >= 0 ? QString(" (remise du devis %1 %)").arg(remise)
                                                 : QString(" (remise fidélité %1 %)").arg(remise);
    if (credit > 0) detail += " · payée à crédit";
    journaliser(id, "Création", detail);
    return true;
}

//  CRUD - READ : Commande::afficher() et Commande::chercher()
//  afficher() : toutes les commandes (les plus récentes d'abord) dans un QSqlQueryModel,
//               avec le nom de chaque colonne -> remplit le tableau de la page Commandes.
//  chercher(id) : lit UNE commande (fiche détail, modification, étiquette...) :
//               1) la ligne de COMMANDE        2) ses produits dans CONTENIR (+ PRODUIT pour
//               le nom et le prix du paquet)   3) son livreur dans LIVRER.
//               Retourne false si la commande n'existe pas.
QSqlQueryModel *Commande::afficher()
{
    QSqlQueryModel *model = new QSqlQueryModel();
    model->setQuery("SELECT ID, NVL((SELECT CL.NOM FROM CLIENTS CL WHERE CL.ID = COMMANDE.ID_CLIENT), CLIENT) AS CLIENT, "
                    "DATE_COMMANDE, MONTANT, STATUT, PAIEMENT, LIVREUR, STATUT_LIVRAISON, ADRESSE "
                    "FROM COMMANDE WHERE ID LIKE 'CMD-%' ORDER BY DATE_COMMANDE DESC, ID DESC");
    model->setHeaderData(0, Qt::Horizontal, QObject::tr("N° commande"));
    model->setHeaderData(1, Qt::Horizontal, QObject::tr("Client"));
    model->setHeaderData(2, Qt::Horizontal, QObject::tr("Date"));
    model->setHeaderData(3, Qt::Horizontal, QObject::tr("Montant"));
    model->setHeaderData(4, Qt::Horizontal, QObject::tr("Statut"));
    model->setHeaderData(5, Qt::Horizontal, QObject::tr("Paiement"));
    model->setHeaderData(6, Qt::Horizontal, QObject::tr("Livreur"));
    model->setHeaderData(7, Qt::Horizontal, QObject::tr("Livraison"));
    return model;
}

bool Commande::chercher(QString id)
{
    QSqlQuery query;
    query.prepare("SELECT ID, ID_CLIENT, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, "
                  "ADRESSE, LIVREUR, DATE_LIVRAISON, STATUT_LIVRAISON, NVL(REMISE, 0), NVL(MONTANT, 0) FROM COMMANDE WHERE ID = :id");
    query.bindValue(":id", id);
    if (!query.exec() || !query.next()) return false;
    remise = query.value(10).toDouble();
    const double montantEnregistre = query.value(11).toDouble();

    this->id = query.value(0).toString();
    idClient = query.value(1).toString();
    client = query.value(2).toString();
    dateCommande = query.value(3).toDate();
    statut = query.value(4).toString();
    paiement = query.value(5).toString();
    adresse = query.value(6).toString();
    livreur = query.value(7).toString();
    dateLivraison = query.value(8).toDate();
    statutLivraison = query.value(9).toString();
    if (statut == "Annulée") statutLivraison = "Annulée";   // NULL en base

    // produits de la commande : CONTENIR et PRODUIT en une seule requête (LEFT JOIN : un article supprimé reste affiché)
    lignes.clear();
    QSqlQuery qLignes;
    qLignes.prepare("SELECT c.ID_PRODUIT, c.QUANTITE, c.COMPOSITION, p.NOM, p.TAILLE, p.PRIX "
                    "FROM CONTENIR c LEFT JOIN PRODUIT p ON p.ID_PRODUIT = c.ID_PRODUIT "
                    "WHERE c.ID_COMMANDE = :id ORDER BY c.ID_PRODUIT");
    qLignes.bindValue(":id", id);
    if (qLignes.exec()) {
        while (qLignes.next()) {
            LigneCommande l;
            l.idProduit = qLignes.value(0).toInt();
            l.quantite = qLignes.value(1).toInt();
            l.composition = lireCompositionCmd(qLignes.value(2).toString());
            l.nom = qLignes.value(3).toString();
            if (l.composition.isEmpty())                 // paquet standard du produit
                l.composition = Produit::lireComposition(qLignes.value(4).toString());
            l.prix = qLignes.value(5).toDouble() * l.pieces();
            lignes.append(l);
        }
    }
    // Le prix du produit a changé depuis (ou la commande vient d'un devis avec ses propres prix) :
    // les lignes sont ramenées au montant enregistré, pour que la fiche, la facture et le crédit
    // du client gardent toujours le total de la commande.
    if (montantEnregistre > 0 && getTotal() > 0 && remise < 100 && qAbs(getTotal() - montantEnregistre) > 0.0015) {
        const double coef = montantEnregistre / (1.0 - remise / 100.0) / getTotalBrut();
        for (LigneCommande &l : lignes) l.prix *= coef;
    }

    // livreur (LIVRER)
    idLivreur = 0;
    QSqlQuery qLivreur;
    qLivreur.prepare("SELECT ID_EMPLOYE FROM LIVRER WHERE ID_COMMANDE = :id");
    qLivreur.bindValue(":id", id);
    if (qLivreur.exec() && qLivreur.next())
        idLivreur = qLivreur.value(0).toInt();
    return true;
}

//  CRUD - UPDATE : Commande::modifier()
//  But      : modifier une commande existante (produits, paiement, livraison, statut...).
//  Contrôles (cohérence des données) :
//    - une commande Livrée ou Annulée est en lecture seule (estVerrouillee) ;
//    - la date de la commande ne change jamais ;
//    - une fois expédiée (En cours), le client et les produits sont figés ;
//    - verifier(ancienStatut) : le statut ne peut avancer que dans l'ordre
//      Préparation -> En cours -> Livrée (ou Annulée).
//  Étapes (dans une transaction) :
//    1) les paquets de l'ancienne version reviennent en stock ;
//    2) UPDATE COMMANDE (requête préparée) ;
//    3) on remplace les lignes de CONTENIR et LIVRER, puis les nouveaux paquets sortent du stock ;
//    4) commit() ou rollback() : le stock reste toujours juste.
bool Commande::modifier(QString *erreur)
{
    Commande ancienne;
    if (!ancienne.chercher(id)) {
        if (erreur) *erreur = "Commande introuvable.";
        return false;
    }

    // ---- regles metier ----
    if (estVerrouillee(ancienne.statut)) {
        if (erreur) *erreur = QString("La commande %1 est %2 : elle ne peut plus être modifiée.")
                                  .arg(id, ancienne.statut.toLower());
        return false;
    }
    dateCommande = ancienne.dateCommande;            // la date de la commande ne change jamais
    if (!produitsModifiables(ancienne.statut)) {     // commande partie : produits, client et remise figés
        lignes = ancienne.lignes;
        idClient = ancienne.idClient;
        client = ancienne.client;
        remise = ancienne.remise;
    } else if (idClient != ancienne.idClient) {      // autre client : sa propre remise de fidélité
        remise = fideliteClient(idClient, dateCommande).remise();
    } else {
        remise = ancienne.remise;
    }
    QString regle = verifier(ancienne.statut);
    if (regle.isEmpty()) regle = verifierCredit(&ancienne);
    if (!regle.isEmpty()) {
        if (erreur) *erreur = regle;
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();

    // 1) les produits de l'ancienne version reviennent en stock
    if (reserveStock(ancienne.statut))
        for (const LigneCommande &l : ancienne.lignes)
            changerStock(l.idProduit, l.quantite);

    // 2) la commande et sa livraison
    QSqlQuery query;
    query.prepare("UPDATE COMMANDE SET ID_CLIENT = :idClient, CLIENT = :client, "
                  "DATE_COMMANDE = TO_DATE(:date,'YYYY-MM-DD'), STATUT = :statut, PAIEMENT = :paiement, "
                  "MONTANT = :montant, NUM_LIVRAISON = :num, ADRESSE = :adresse, LIVREUR = :livreur, "
                  "DATE_LIVRAISON = TO_DATE(:dateLiv,'YYYY-MM-DD'), STATUT_LIVRAISON = :statutLiv, "
                  "REMISE = :remise WHERE ID = :id");
    query.bindValue(":idClient", idClient);
    query.bindValue(":client", client);
    query.bindValue(":date", dateCommande.toString("yyyy-MM-dd"));
    query.bindValue(":statut", statut);
    query.bindValue(":paiement", paiement);
    query.bindValue(":montant", getTotal());
    query.bindValue(":num", getNumLivraison());
    query.bindValue(":adresse", adresse);
    query.bindValue(":livreur", livreur);
    query.bindValue(":dateLiv", dateLivraison.toString("yyyy-MM-dd"));
    query.bindValue(":statutLiv", statutLivraisonPourBase());   // Annulée -> NULL
    query.bindValue(":remise", remise);
    query.bindValue(":id", id);
    if (!query.exec()) {
        if (erreur) *erreur = query.lastError().text();
        db.rollback();
        return false;
    }

    // 3) nouvelles lignes, nouveau livreur, nouvelle sortie du stock
    QSqlQuery del1, del2;
    del1.prepare("DELETE FROM CONTENIR WHERE ID_COMMANDE = :id");
    del1.bindValue(":id", id);
    del2.prepare("DELETE FROM LIVRER WHERE ID_COMMANDE = :id");
    del2.bindValue(":id", id);
    if (!del1.exec() || !del2.exec()) {
        if (erreur) *erreur = del1.lastError().isValid() ? del1.lastError().text() : del2.lastError().text();
        db.rollback();
        return false;
    }
    if (!enregistrerLignesEtLivreur(erreur)) {
        db.rollback();
        return false;
    }

    // 4) crédit du client : on retire l'ancienne dette, on ajoute la nouvelle
    const double avantCredit = impactCredit(ancienne.paiement, ancienne.statut, ancienne.getTotal());
    const double apresCredit = impactCredit(paiement, statut, getTotal());
    if ((avantCredit > 0 && !changerCredit(ancienne.idClient, -avantCredit))
        || (apresCredit > 0 && !changerCredit(idClient, apresCredit))) {
        if (erreur) *erreur = "Le crédit du client n'a pas pu être mis à jour.";
        db.rollback();
        return false;
    }
    if (!db.commit()) {
        if (erreur) *erreur = "La base n'a pas confirmé l'enregistrement : rien n'a été changé. Réessayez.";
        db.rollback();
        return false;
    }

    // devis -> commande annulée avant la fabrication : les paquets réservés d'avance n'existent pas
    if (statut == "Annulée" && ancienne.statut != "Annulée") Fabrication::commandeAnnulee(id);

    // 5) historique : ce qui a changé
    const QLocale fr(QLocale::French);
    if (statut != ancienne.statut) {
        static const QHash<QString, QString> textes = {
            {"En cours", "Commande expédiée (en cours de livraison)"},
            {"Livrée", "Commande livrée au client"},
            {"Annulée", "Commande annulée : les paquets reviennent en stock"},
            {"Préparation", "Commande remise en préparation"}};
        journaliser(id, "Statut", textes.value(statut, "Statut : " + statut));
    }
    if (paiement != ancienne.paiement)
        journaliser(id, "Paiement", QString("Paiement : %1 → %2").arg(ancienne.paiement, paiement));
    if (avantCredit != apresCredit && (avantCredit > 0 || apresCredit > 0))
        journaliser(id, "Paiement", apresCredit > 0
                                        ? QString("Crédit client : %1 DT").arg(fr.toString(apresCredit, 'f', 3))
                                        : QString("Crédit client libéré (%1 DT)").arg(fr.toString(avantCredit, 'f', 3)));
    if (livreur != ancienne.livreur || dateLivraison != ancienne.dateLivraison || adresse != ancienne.adresse)
        journaliser(id, "Livraison", QString("Livraison : %1 · %2 · %3")
                                         .arg(livreur, dateLivraison.toString("dd/MM/yyyy"), adresse));
    if (qAbs(getTotal() - ancienne.getTotal()) > 0.0005 || lignes.size() != ancienne.lignes.size())
        journaliser(id, "Produits", QString("Produits modifiés · total %1 DT → %2 DT")
                                        .arg(fr.toString(ancienne.getTotal(), 'f', 3), fr.toString(getTotal(), 'f', 3)));
    return true;
}

//  CRUD - DELETE : Commande::supprimer(id)
//  Règle    : on ne supprime qu'une commande en Préparation ou Annulée (peutSupprimer).
//             Une commande livrée reste dans l'historique ; une commande en cours de
//             livraison doit d'abord être annulée.
//  Étapes   : 1) les paquets réservés reviennent en stock ;
//             2) DELETE FROM COMMANDE : les lignes de CONTENIR et LIVRER partent aussi
//                (clés étrangères ON DELETE CASCADE) ;
//             3) commit() ou rollback().
bool Commande::supprimer(QString id, QString *erreur)
{
    Commande c;
    if (!c.chercher(id)) {
        if (erreur) *erreur = "Commande introuvable.";
        return false;
    }
    if (!peutSupprimer(c.statut)) {
        if (erreur) *erreur = c.statut == "Livrée"
            ? QString("Une commande livrée reste dans l'historique : elle ne peut pas être supprimée.")
            : QString("Une commande en cours de livraison ne peut pas être supprimée : annulez-la d'abord.");
        return false;
    }

    // ---- 1) copie complète dans la corbeille (pour pouvoir la restaurer) ----
    QJsonObject sauvegarde{
        {"id", c.id}, {"idClient", c.idClient}, {"client", c.client},
        {"date", c.dateCommande.toString(Qt::ISODate)}, {"statut", c.statut}, {"paiement", c.paiement},
        {"montant", c.getTotal()}, {"remise", c.remise}, {"adresse", c.adresse}, {"livreur", c.livreur},
        {"idLivreur", c.idLivreur}, {"dateLivraison", c.dateLivraison.toString(Qt::ISODate)},
        {"statutLivraison", c.statutLivraison},
        {"supprimeeLe", QDateTime::currentDateTime().toString(Qt::ISODate)}};
    {
        QSqlQuery h;                               // historique tel qu'il est en base
        h.prepare("SELECT HISTORIQUE FROM COMMANDE WHERE ID = :id");
        h.bindValue(":id", id);
        if (h.exec() && h.next()) sauvegarde["historique"] = h.value(0).toString();
        QJsonArray lignesBrutes;                   // lignes telles qu'elles sont dans CONTENIR
        QSqlQuery l;
        l.prepare("SELECT ID_PRODUIT, QUANTITE, COMPOSITION FROM CONTENIR WHERE ID_COMMANDE = :id");
        l.bindValue(":id", id);
        if (!l.exec()) {                           // sans ses lignes, la copie ne servirait à rien : on ne supprime pas
            if (erreur) *erreur = l.lastError().text();
            return false;
        }
        while (l.next()) {
                QString nom;
                for (const LigneCommande &lc : c.lignes)
                    if (lc.idProduit == l.value(0).toInt()) nom = lc.nom;
                lignesBrutes.append(QJsonObject{{"idProduit", l.value(0).toInt()}, {"quantite", l.value(1).toInt()},
                                                {"composition", l.value(2).toString()}, {"nom", nom}});
            }
        sauvegarde["lignes"] = lignesBrutes;
        QSqlQuery s;                               // encaissement, facture et position GPS (colonnes ajoutées par l'application)
        s.prepare("SELECT MODE_PAIEMENT, NUM_FACTURE, DATE_FACTURE FROM COMMANDE WHERE ID = :id");
        s.bindValue(":id", id);
        if (s.exec() && s.next()) {
            sauvegarde["modePaiement"] = s.value(0).toString();
            sauvegarde["numFacture"] = s.value(1).toString();
            sauvegarde["dateFacture"] = s.value(2).toDate().toString(Qt::ISODate);
        }
        s.prepare("SELECT GPS_LIVRAISON FROM COMMANDE WHERE ID = :id");
        s.bindValue(":id", id);
        if (s.exec() && s.next()) sauvegarde["gps"] = s.value(0).toString();
        sauvegarde["aFabriquer"] = Fabrication::texte(id);   // paquets du devis pas encore fabriqués
    }
    QDir().mkpath(dossierCorbeille());
    QFile fichier(dossierCorbeille() + "/" + id + ".json");
    if (!fichier.open(QIODevice::WriteOnly | QIODevice::Truncate)
        || fichier.write(QJsonDocument(sauvegarde).toJson()) <= 0) {
        if (erreur) *erreur = "La commande n'a pas pu être mise dans la corbeille :\n" + fichier.fileName();
        return false;
    }
    fichier.close();

    // paquets réservés d'avance (devis confirmé, pas encore fabriqués) : retirés après la suppression
    const QList<ArticleAFabriquer> aFabriquer = Fabrication::articles(id);

    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();

    // une commande non livree (et non annulee) rend ses produits au stock
    if (c.statut != "Livrée" && reserveStock(c.statut))
        for (const LigneCommande &l : c.lignes)
            changerStock(l.idProduit, l.quantite);

    // une commande à crédit supprimée n'est plus due par le client
    const double credit = impactCredit(c.paiement, c.statut, c.getTotal());
    if (credit > 0) changerCredit(c.idClient, -credit);

    QSqlQuery query;
    query.prepare("DELETE FROM COMMANDE WHERE ID = :id");   // CONTENIR et LIVRER : ON DELETE CASCADE (l'historique est dans la commande)
    query.bindValue(":id", id);
    if (!query.exec() || query.numRowsAffected() <= 0) {
        if (erreur) *erreur = query.lastError().text();
        db.rollback();
        QFile::remove(fichier.fileName());             // rien n'a été supprimé : pas de copie en corbeille
        return false;
    }
    if (!db.commit()) {
        if (erreur) *erreur = "La base n'a pas confirmé l'enregistrement : rien n'a été changé. Réessayez.";
        db.rollback();
        QFile::remove(fichier.fileName());
        return false;
    }
    if (c.statut != "Livrée") Fabrication::retirerStockAvance(aFabriquer);
    // les signatures du client vont aussi dans la corbeille (elles reviennent à la restauration)
    for (const QString &chemin : {cheminSignature(id), cheminSignatureBon(id)})
        if (QFile::exists(chemin)) {
            QFile::remove(dossierCorbeille() + "/" + QFileInfo(chemin).fileName());
            QFile::rename(chemin, dossierCorbeille() + "/" + QFileInfo(chemin).fileName());
        }
    return true;
}

// ----------------------------- CORBEILLE -------------------------------------
//  Pas de table en plus : chaque commande supprimée est un fichier corbeille/CMD-012.json
//  (commande, lignes de CONTENIR, livreur, historique), à côté de l'exécutable.
QString Commande::dossierCorbeille()
{
    return QCoreApplication::applicationDirPath() + "/corbeille";
}

QVector<CommandeCorbeille> Commande::corbeille()
{
    QVector<CommandeCorbeille> liste;
    const QDir dossier(dossierCorbeille());
    for (const QFileInfo &info : dossier.entryInfoList({"CMD-*.json"}, QDir::Files)) {
        QFile f(info.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        if (o.isEmpty()) continue;
        CommandeCorbeille e;
        e.id = o.value("id").toString();
        e.client = o.value("client").toString();
        e.statut = o.value("statut").toString();
        e.paiement = o.value("paiement").toString();
        e.date = QDate::fromString(o.value("date").toString(), Qt::ISODate);
        e.montant = o.value("montant").toDouble();
        e.nbProduits = o.value("lignes").toArray().size();
        e.supprimeeLe = QDateTime::fromString(o.value("supprimeeLe").toString(), Qt::ISODate);
        liste.append(e);
    }
    std::sort(liste.begin(), liste.end(), [](const CommandeCorbeille &a, const CommandeCorbeille &b) {
        return a.supprimeeLe > b.supprimeeLe;
    });
    return liste;
}

bool Commande::supprimerDefinitivement(const QString &id)
{
    QSettings s("DarElSanaa", "Numeros");       // ce numéro ne sera jamais redonné : ses anciens liens restent sans effet
    s.setValue("commande", qMax(s.value("commande", 0).toInt(), id.mid(4).toInt()));
    QFile::remove(dossierCorbeille() + "/" + QFileInfo(cheminSignature(id)).fileName());
    QFile::remove(dossierCorbeille() + "/" + QFileInfo(cheminSignatureBon(id)).fileName());
    return QFile::remove(dossierCorbeille() + "/" + id + ".json");
}

// La commande revient exactement comme avant la suppression (statut, paiement, remise, produits,
// paquets personnalisés, livreur, historique). Les règles restent vraies :
//   - une commande en préparation reprend ses paquets dans le stock (refus si le stock manque) ;
//   - une commande « À crédit » reprend sa place dans le crédit du client (refus si plafond dépassé) ;
//   - si son numéro a été donné à une autre commande entre-temps, elle reçoit un nouveau numéro.
bool Commande::restaurer(const QString &idCorbeille, QString *nouvelId, QString *erreur)
{
    auto echec = [erreur](const QString &m) { if (erreur) *erreur = m; return false; };
    QFile f(dossierCorbeille() + "/" + idCorbeille + ".json");
    if (!f.open(QIODevice::ReadOnly)) return echec("Cette commande n'est plus dans la corbeille.");
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    if (o.isEmpty()) return echec("Le fichier de la corbeille est illisible.");

    // ---- numéro : le même si possible ----
    QString id = o.value("id").toString();
    {
        QSqlQuery q;
        q.prepare("SELECT COUNT(*) FROM COMMANDE WHERE ID = :id");
        q.bindValue(":id", id);
        if (q.exec() && q.next() && q.value(0).toInt() > 0) id = prochainNumero();
    }
    if (nouvelId) *nouvelId = id;

    const QString statut = o.value("statut").toString();
    const QString paiement = o.value("paiement").toString();
    const double montant = o.value("montant").toDouble();
    QString idClient = o.value("idClient").toString();
    {
        QSqlQuery q;                               // client supprimé entre-temps : on garde seulement son nom
        q.prepare("SELECT COUNT(*) FROM CLIENTS WHERE ID = :id");
        q.bindValue(":id", idClient);
        if (!(q.exec() && q.next() && q.value(0).toInt() > 0)) idClient.clear();
    }

    // ---- crédit du client : même règle que pour une nouvelle commande ----
    const double credit = impactCredit(paiement, statut, montant), du = impactDu(paiement, statut, montant);
    if (credit > 0 && idClient.isEmpty()) return echec("Le client de cette commande à crédit n'existe plus.");
    if (du > 0 && !idClient.isEmpty()) {
        const CreditClient cc = creditClient(idClient);
        if ((credit > 0 || cc.plafond > 0) && cc.du() + du > cc.plafond + 0.0005)
            return echec(QString("Restauration impossible : le crédit de %1 dépasserait son plafond "
                                 "(%2 + %3 > %4 DT).").arg(o.value("client").toString())
                             .arg(cc.du(), 0, 'f', 3).arg(du, 0, 'f', 3).arg(cc.plafond, 0, 'f', 3));
    }

    Fabrication::preparerColonne(o.value("aFabriquer").toString());   // avant la transaction : un ALTER la validerait
    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();
    auto annuler = [&](const QString &m) { db.rollback(); return echec(m); };

    QSqlQuery ins;
    ins.prepare("INSERT INTO COMMANDE (ID, ID_CLIENT, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, MONTANT, "
                "NUM_LIVRAISON, ADRESSE, LIVREUR, DATE_LIVRAISON, STATUT_LIVRAISON, REMISE, HISTORIQUE) "
                "VALUES (:id, :idClient, :client, TO_DATE(:date,'YYYY-MM-DD'), :statut, :paiement, :montant, "
                ":num, :adresse, :livreur, TO_DATE(:dateLiv,'YYYY-MM-DD'), :statutLiv, :remise, :historique)");
    ins.bindValue(":id", id);
    ins.bindValue(":idClient", idClient.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(idClient));
    ins.bindValue(":client", o.value("client").toString());
    ins.bindValue(":date", o.value("date").toString());
    ins.bindValue(":statut", statut);
    ins.bindValue(":paiement", paiement);
    ins.bindValue(":montant", montant);
    ins.bindValue(":num", "LIV-" + id.mid(4));
    ins.bindValue(":adresse", o.value("adresse").toString());
    ins.bindValue(":livreur", o.value("livreur").toString());
    ins.bindValue(":dateLiv", o.value("dateLivraison").toString());
    const QString statutLiv = o.value("statutLivraison").toString();
    ins.bindValue(":statutLiv", statut == "Annulée" || statutLiv.isEmpty() || statutLiv == "Annulée"
                                    ? QVariant(QMetaType::fromType<QString>()) : QVariant(statutLiv));
    ins.bindValue(":remise", o.value("remise").toDouble());
    ins.bindValue(":historique", o.value("historique").toString());
    if (!ins.exec()) return annuler("La commande n'a pas pu être remise dans Oracle :\n" + ins.lastError().text());

    // paquets à fabriquer : réservés de nouveau (retirés du stock à la suppression), la liste revient avec la commande
    const QString aFabriquer = o.value("aFabriquer").toString();
    if (reserveStock(statut) && !aFabriquer.isEmpty()) {
        if (!Fabrication::enregistrerTexte(id, aFabriquer)) return annuler("La liste à fabriquer n'a pas pu être remise dans Oracle.");
        for (const QString &partie : aFabriquer.split(';', Qt::SkipEmptyParts)) {
            const QStringList ch = partie.split('|');
            if (ch.size() >= 6 && ch[5] != "P" && !changerStock(ch[0].toInt(), ch[3].toInt()))
                return annuler("Les paquets à fabriquer n'ont pas pu être réservés de nouveau.");
        }
    }

    for (const QJsonValue &v : o.value("lignes").toArray()) {
        const QJsonObject l = v.toObject();
        const int idProduit = l.value("idProduit").toInt(), quantite = l.value("quantite").toInt();
        const QString compo = l.value("composition").toString();
        QSqlQuery q;
        q.prepare("INSERT INTO CONTENIR (ID_COMMANDE, ID_PRODUIT, QUANTITE, COMPOSITION) VALUES (:c, :p, :q, :compo)");
        q.bindValue(":c", id);
        q.bindValue(":p", idProduit);
        q.bindValue(":q", quantite);
        q.bindValue(":compo", compo.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(compo));
        if (!q.exec())
            return annuler(QString("L'article « %1 » n'existe plus dans le module Produits : "
                                   "la commande ne peut pas être restaurée.").arg(l.value("nom").toString()));
        if (reserveStock(statut) && !changerStock(idProduit, -quantite))
            return annuler(QString("Stock insuffisant pour « %1 » : il faut %2 paquet(s) pour restaurer la commande.")
                               .arg(l.value("nom").toString()).arg(quantite));
    }
    if (o.value("idLivreur").toInt() > 0) {        // livreur supprimé entre-temps : la commande reste sans livreur
        QSqlQuery q;
        q.prepare("INSERT INTO LIVRER (ID_COMMANDE, ID_EMPLOYE) VALUES (:c, :e)");
        q.bindValue(":c", id);
        q.bindValue(":e", o.value("idLivreur").toInt());
        q.exec();
    }
    // encaissement, facture (si son numéro n'a pas été repris entre-temps) et position GPS
    const QString numFacture = o.value("numFacture").toString();
    if (!numFacture.isEmpty() || !o.value("modePaiement").toString().isEmpty()) {
        QSqlQuery q;
        q.prepare("SELECT COUNT(*) FROM COMMANDE WHERE NUM_FACTURE = :n");
        q.bindValue(":n", numFacture);
        const bool factureLibre = !numFacture.isEmpty() && q.exec() && q.next() && q.value(0).toInt() == 0;
        QSqlQuery u;
        u.prepare("UPDATE COMMANDE SET MODE_PAIEMENT = :m, NUM_FACTURE = :n, DATE_FACTURE = TO_DATE(:d,'YYYY-MM-DD') WHERE ID = :id");
        u.bindValue(":m", o.value("modePaiement").toString());
        u.bindValue(":n", factureLibre ? numFacture : QString());
        u.bindValue(":d", factureLibre ? o.value("dateFacture").toString() : QString());
        u.bindValue(":id", id);
        if (!u.exec()) return annuler("La commande n'a pas pu être remise dans Oracle :\n" + u.lastError().text());
    }
    if (!o.value("gps").toString().isEmpty()) {
        QSqlQuery u;
        u.prepare("UPDATE COMMANDE SET GPS_LIVRAISON = :g WHERE ID = :id");
        u.bindValue(":g", o.value("gps").toString());
        u.bindValue(":id", id);
        u.exec();
    }
    if (credit > 0 && !changerCredit(idClient, credit))
        return annuler("Le crédit du client n'a pas pu être mis à jour.");
    if (!db.commit()) return echec("La restauration n'a pas pu être enregistrée.");

    // ---- après : historique, signatures, fichier de la corbeille ----
    const QDateTime supprimee = QDateTime::fromString(o.value("supprimeeLe").toString(), Qt::ISODate);
    journaliser(id, "Restauration", QString("Commande restaurée depuis la corbeille (supprimée le %1)%2")
                                        .arg(supprimee.toString("dd/MM/yyyy HH:mm"),
                                             id != idCorbeille ? QString(" sous le numéro %1 (ancien : %2)").arg(id, idCorbeille)
                                                               : QString()));
    for (const QString &chemin : {cheminSignature(idCorbeille), cheminSignatureBon(idCorbeille)}) {
        const QString dansCorbeille = dossierCorbeille() + "/" + QFileInfo(chemin).fileName();
        if (!QFile::exists(dansCorbeille)) continue;
        const QString destination = id == idCorbeille ? chemin : QString(chemin).replace(idCorbeille, id);
        QDir().mkpath(QFileInfo(destination).absolutePath());
        QFile::remove(destination);
        QFile::rename(dansCorbeille, destination);
    }
    QFile::remove(dossierCorbeille() + "/" + idCorbeille + ".json");
    return true;
}

// ----------------------------- LISTES ----------------------------------------
QString Commande::prochainNumero()
{
    int numero = 1;
    QSqlQuery query;
    if (query.exec("SELECT NVL(MAX(TO_NUMBER(SUBSTR(ID, 5))), 0) + 1 FROM COMMANDE WHERE ID LIKE 'CMD-%'") && query.next())
        numero = query.value(0).toInt();
    numero = qMax(numero, QSettings("DarElSanaa", "Numeros").value("commande", 0).toInt() + 1);
    // un numéro qui est dans la corbeille n'est pas redonné (la commande pourra revenir avec son numéro)
    for (const QString &nom : QDir(dossierCorbeille()).entryList({"CMD-*.json"}, QDir::Files))
        numero = qMax(numero, nom.mid(4, nom.size() - 9).toInt() + 1);
    return QString("CMD-%1").arg(numero, 3, 10, QChar('0'));
}

QVector<ClientCommande> Commande::listerClients()
{
    QVector<ClientCommande> liste;
    QSqlQuery query;
    if (!query.exec("SELECT ID, NOM, VILLE FROM CLIENTS ORDER BY NOM")) return liste;
    while (query.next()) {
        ClientCommande c;
        c.id = query.value(0).toString();
        c.nom = query.value(1).toString();
        c.ville = query.value(2).toString();
        liste.append(c);
    }
    return liste;
}

QVector<LivreurCommande> Commande::listerLivreurs()
{
    QVector<LivreurCommande> liste;
    QSqlQuery query;
    if (!query.exec("SELECT ID_EMPLOYE, PRENOM || ' ' || NOM, NVL(ADRESSE, ' ') FROM EMPLOYE "
                    "WHERE POSTE = 'Livreur' ORDER BY PRENOM, NOM")) return liste;
    while (query.next()) {
        LivreurCommande l;
        l.id = query.value(0).toInt();
        l.nom = query.value(1).toString();
        l.zone = query.value(2).toString().trimmed();
        liste.append(l);
    }
    return liste;
}

namespace {

//  Choix automatique du livreur selon la ville de livraison

// « Ben Arous », « ben-arous », « BÉN ARÔUS » -> « ben arous » (sans accents ni ponctuation)
QString simplifierLieu(const QString &texte)
{
    QString r;
    for (const QChar c : texte.normalized(QString::NormalizationForm_D)) {
        if (c.category() == QChar::Mark_NonSpacing) continue;
        r += c.isLetterOrNumber() ? c.toLower() : QChar(' ');
    }
    return r.simplified();
}

// Régions de Tunisie : deux villes de la même région sont « proches »
const QList<QStringList> &regions()
{
    static const QList<QStringList> liste = {
        {"tunis", "ariana", "ben arous", "manouba", "la marsa", "carthage", "le bardo", "bardo",
         "la goulette", "el menzah", "ennasr", "lac", "rades", "ezzahra", "hammam lif", "megrine", "mourouj"},
        {"sousse", "monastir", "mahdia", "msaken", "hammam sousse", "ksar hellal", "moknine"},
        {"nabeul", "hammamet", "kelibia", "korba", "grombalia", "menzel temime"},
        {"bizerte", "mateur", "menzel bourguiba", "ras jebel"},
        {"sfax", "mahres", "sakiet ezzit"},
        {"kairouan", "siliana", "zaghouan"},
        {"gabes", "medenine", "djerba", "zarzis", "tataouine"},
        {"gafsa", "tozeur", "kebili", "sidi bouzid", "kasserine"},
        {"beja", "jendouba", "le kef", "kef", "tabarka"}};
    return liste;
}

// Les villes connues trouvées dans un texte (adresse de livraison ou zone du livreur)
QStringList villesDans(const QString &texte)
{
    const QString t = " " + simplifierLieu(texte) + " ";
    QStringList trouvees;
    for (const QStringList &region : regions())
        for (const QString &ville : region)
            if (t.contains(" " + ville + " "))
                trouvees << ville;
    return trouvees;
}

int regionDe(const QString &ville)
{
    for (int i = 0; i < regions().size(); ++i)
        if (regions()[i].contains(ville))
            return i;
    return -1;
}

// 2 = même ville, 1 = même région, 0 = loin ou inconnu
int proximite(const QString &adresse, const QString &zoneLivreur)
{
    const QStringList a = villesDans(adresse);
    const QStringList z = villesDans(zoneLivreur);
    int score = 0;
    for (const QString &va : a)
        for (const QString &vz : z) {
            if (va == vz) return 2;
            if (regionDe(va) >= 0 && regionDe(va) == regionDe(vz)) score = 1;
        }
    // ville absente de la liste des régions : comparaison directe des textes
    if (score == 0 && !simplifierLieu(zoneLivreur).isEmpty()
        && simplifierLieu(adresse).contains(simplifierLieu(zoneLivreur)))
        return 2;
    return score;
}
} // namespace

LivreurPropose Commande::livreurAutomatique(const QString &adresse, const QDate &dateLivraison,
                                           const QString &idCommandeIgnoree)
{
    LivreurPropose choix;
    const QVector<LivreurCommande> livreurs = listerLivreurs();
    if (livreurs.isEmpty())
        return choix;

    // Charge de chaque livreur : livraisons non terminées ce jour-là, et en tout
    QMap<int, int> ceJour, enTout;
    QSqlQuery q;
    q.prepare("SELECT L.ID_EMPLOYE, "
              "SUM(CASE WHEN TRUNC(C.DATE_LIVRAISON) = TO_DATE(:d, 'YYYY-MM-DD') THEN 1 ELSE 0 END), COUNT(*) "
              "FROM LIVRER L JOIN COMMANDE C ON C.ID = L.ID_COMMANDE "
              "WHERE NVL(C.STATUT_LIVRAISON, ' ') <> :livree AND C.STATUT <> :annulee AND C.ID <> NVL(:ign, '-') "
              "GROUP BY L.ID_EMPLOYE");
    q.bindValue(":d", dateLivraison.toString("yyyy-MM-dd"));
    q.bindValue(":livree", QStringLiteral("Livrée"));
    q.bindValue(":annulee", QStringLiteral("Annulée"));
    q.bindValue(":ign", idCommandeIgnoree.isEmpty() ? QStringLiteral("-") : idCommandeIgnoree);
    if (q.exec())
        while (q.next()) {
            ceJour[q.value(0).toInt()] = q.value(1).toInt();
            enTout[q.value(0).toInt()] = q.value(2).toInt();
        }

    // Le meilleur : le plus proche, puis le moins chargé ce jour-là, puis le moins chargé en tout
    const LivreurCommande *meilleur = nullptr;
    int meilleurProx = -1;
    for (const LivreurCommande &l : livreurs) {
        const int p = proximite(adresse, l.zone);
        bool mieux = !meilleur || p > meilleurProx;
        if (meilleur && p == meilleurProx) {
            if (ceJour.value(l.id) != ceJour.value(meilleur->id))
                mieux = ceJour.value(l.id) < ceJour.value(meilleur->id);
            else
                mieux = enTout.value(l.id) < enTout.value(meilleur->id);
        }
        if (mieux) {
            meilleur = &l;
            meilleurProx = p;
        }
    }

    choix.id = meilleur->id;
    choix.nom = meilleur->nom;
    const int nb = ceJour.value(meilleur->id);
    const QString charge = nb == 0 ? QString("aucune autre livraison ce jour-là")
                                   : QString("%1 autre(s) livraison(s) ce jour-là").arg(nb);
    if (meilleurProx == 2)
        choix.raison = QString("même ville (%1) · %2").arg(meilleur->zone, charge);
    else if (meilleurProx == 1)
        choix.raison = QString("même région (%1) · %2").arg(meilleur->zone, charge);
    else
        choix.raison = QString("aucun livreur dans cette ville : le moins chargé · %1").arg(charge);
    return choix;
}

QVector<ResumeCommande> Commande::listerCommandesClient(QString idClient)
{
    QVector<ResumeCommande> liste;
    QSqlQuery query;
    query.prepare("SELECT ID, DATE_COMMANDE, STATUT, STATUT_LIVRAISON FROM COMMANDE "
                  "WHERE ID_CLIENT = :idClient AND ID LIKE 'CMD-%' ORDER BY DATE_COMMANDE DESC, ID DESC");
    query.bindValue(":idClient", idClient);
    if (!query.exec()) return liste;
    while (query.next()) {
        ResumeCommande r;
        r.id = query.value(0).toString();
        r.date = query.value(1).toDate();
        r.statut = query.value(2).toString();
        r.statutLivraison = query.value(3).toString();
        liste.append(r);
    }
    return liste;
}

// ----------------------- SYNCHRONISATION DES STATUTS -------------------------
// Statut de la commande choisi -> statut de la livraison qui va avec
QString Commande::statutLivraisonPour(const QString &statut, const QString &livraisonActuelle)
{
    if (statut == "Préparation") return "Planifiée";
    if (statut == "En cours")                       // une livraison retardée reste « en cours »
        return livraisonActuelle == "Retardée" ? livraisonActuelle : QString("En cours");
    if (statut == "Livrée") return "Livrée";
    if (statut == "Annulée") return "Annulée";
    return livraisonActuelle;
}

// Statut de la livraison choisi -> statut de la commande qui va avec
QString Commande::statutPour(const QString &statutLivraison, const QString &statutActuel)
{
    if (statutLivraison == "Planifiée") return "Préparation";
    if (statutLivraison == "En cours" || statutLivraison == "Retardée") return "En cours";
    if (statutLivraison == "Livrée") return "Livrée";
    if (statutLivraison == "Annulée") return "Annulée";
    return statutActuel;
}

QVariant Commande::statutLivraisonPourBase() const
{
    if (statut == "Annulée" || statutLivraison == "Annulée" || statutLivraison.isEmpty())
        return QVariant(QMetaType::fromType<QString>());   // NULL
    return statutLivraison;
}

// La colonne COMPOSITION (paquet personnalisé) a été ajoutée à CONTENIR :
// on la crée dans les bases qui ont été installées avant.
void Commande::preparerBase()
{
    static bool fait = false;
    if (fait || !QSqlDatabase::database().isOpen()) return;
    fait = true;
    auto executerCmd = [](const QString &sql, const char *quoi) {
        QSqlQuery q;
        if (!q.exec(sql)) qWarning("%s : %s", quoi, qPrintable(q.lastError().text()));
        return q.isActive();
    };
    QSqlQuery test;
    if (!test.exec("SELECT COMPOSITION FROM CONTENIR WHERE 1 = 0"))
        executerCmd("ALTER TABLE CONTENIR ADD (COMPOSITION VARCHAR2(100))", "CONTENIR.COMPOSITION");

    // ---- nouveaux métiers (PARTIE 9) : bases installées avant ----
    // remise de fidélité de la commande (%)
    if (!test.exec("SELECT REMISE FROM COMMANDE WHERE 1 = 0"))
        executerCmd("ALTER TABLE COMMANDE ADD (REMISE NUMBER(5,2) DEFAULT 0 NOT NULL)", "COMMANDE.REMISE");

    // paiement « À crédit » autorisé par la contrainte.
    // La contrainte qui accepte « À crédit » s'appelle CK_COMMANDE_PAIEMENT_CR : son nom suffit à savoir
    // si la base est déjà à jour (lire le texte de la contrainte demande SEARCH_CONDITION_VC, absent
    // avant Oracle 12.2). Une seule mise à jour, puis plus rien à chaque démarrage.
    auto contrainteExiste = [](const QString &nom) {
        QSqlQuery q;
        q.prepare("SELECT COUNT(*) FROM USER_CONSTRAINTS WHERE TABLE_NAME = 'COMMANDE' AND CONSTRAINT_NAME = ?");
        q.addBindValue(nom);
        return q.exec() && q.next() && q.value(0).toInt() > 0;
    };
    if (!contrainteExiste("CK_COMMANDE_PAIEMENT_CR")) {
        if (contrainteExiste("CK_COMMANDE_PAIEMENT"))
            executerCmd("ALTER TABLE COMMANDE DROP CONSTRAINT CK_COMMANDE_PAIEMENT", "CK_COMMANDE_PAIEMENT (suppression)");
        executerCmd("ALTER TABLE COMMANDE ADD CONSTRAINT CK_COMMANDE_PAIEMENT_CR CHECK (PAIEMENT IN "
                 "('En attente', UNISTR('Pay\\00E9'), UNISTR('Rembours\\00E9'), UNISTR('\\00C0 cr\\00E9dit')))",
                 "CK_COMMANDE_PAIEMENT_CR (À crédit)");
    }

    // historique (timeline) de chaque commande : un attribut de COMMANDE (pas de nouvelle table)
    if (!test.exec("SELECT HISTORIQUE FROM COMMANDE WHERE 1 = 0"))
        executerCmd("ALTER TABLE COMMANDE ADD (HISTORIQUE VARCHAR2(4000))", "COMMANDE.HISTORIQUE");

    // ---- paiement, facture, client ----
    // mode de règlement (Espèces, Chèque n° …, Virement, Traite…)
    if (!test.exec("SELECT MODE_PAIEMENT FROM COMMANDE WHERE 1 = 0"))
        executerCmd("ALTER TABLE COMMANDE ADD (MODE_PAIEMENT VARCHAR2(200))", "COMMANDE.MODE_PAIEMENT");
    // facture : numéro chronologique FA-AAAA-NNNN, jamais réutilisé
    if (!test.exec("SELECT NUM_FACTURE, DATE_FACTURE FROM COMMANDE WHERE 1 = 0")) {
        executerCmd("ALTER TABLE COMMANDE ADD (NUM_FACTURE VARCHAR2(20), DATE_FACTURE DATE)", "COMMANDE.NUM_FACTURE");
        executerCmd("ALTER TABLE COMMANDE ADD CONSTRAINT UQ_COMMANDE_FACTURE UNIQUE (NUM_FACTURE)", "UQ_COMMANDE_FACTURE");
    }
    // client : matricule fiscal (obligatoire sur la facture d'un professionnel) + accord marketing
    if (!test.exec("SELECT MATRICULE_FISCAL FROM CLIENT_INFOS WHERE 1 = 0"))
        executerCmd("CREATE TABLE CLIENT_INFOS ("
                 " ID_CLIENT VARCHAR2(10) CONSTRAINT PK_CLIENT_INFOS PRIMARY KEY"
                 "   CONSTRAINT FK_CLIENT_INFOS_CLIENT REFERENCES CLIENTS (ID) ON DELETE CASCADE,"
                 " MATRICULE_FISCAL VARCHAR2(30),"
                 " ACCORD_MARKETING NUMBER(1) DEFAULT 0 NOT NULL)", "CLIENT_INFOS");
}

//  CONTRÔLES DE SAISIE ET RÈGLES DE GESTION (cohérence des données)
//  verifier() est appelée par ajouter() et modifier() : même si l'interface laissait
//  passer une erreur, la classe refuse d'écrire une commande incohérente en base.
//  Cycle de vie : Préparation -> En cours -> Livrée, ou Annulée (à partir de Préparation
//  ou En cours). Le statut de la livraison suit toujours le statut de la commande.
// Statuts que l'on peut choisir à partir du statut actuel ("" = nouvelle commande)
QStringList Commande::statutsAutorises(const QString &statutActuel)
{
    if (statutActuel.isEmpty()) return {"Préparation"};
    if (statutActuel == "Préparation") return {"Préparation", "En cours", "Annulée"};
    if (statutActuel == "En cours") return {"En cours", "Livrée", "Annulée"};
    return {statutActuel};                           // Livrée / Annulée : état final
}

QString Commande::etapeSuivante(const QString &statut)
{
    if (statut == "Préparation") return "En cours";
    if (statut == "En cours") return "Livrée";
    return QString();
}

// Contrôle des règles métier : "" si tout est correct, sinon le message à afficher
QString Commande::verifier(const QString &statutPrecedent) const
{
    if (idClient.isEmpty() && client.isEmpty()) return "Choisissez le client de la commande.";
    if (lignes.isEmpty()) return "Ajoutez au moins un produit à la commande.";
    for (const LigneCommande &l : lignes)
        if (l.quantite <= 0 || (!l.composition.isEmpty() && l.pieces() <= 0))   // vide = paquet standard
            return QString("Le paquet de « %1 » ne contient aucune pièce.").arg(l.nom);
    if (adresse.trimmed().isEmpty()) return "Saisissez l'adresse de livraison.";
    if (!statutsAutorises(statutPrecedent).contains(statut))
        return statutPrecedent.isEmpty()
            ? QString("Une nouvelle commande commence toujours en « Préparation ».")
            : QString("Une commande « %1 » ne peut pas passer à « %2 ».").arg(statutPrecedent, statut);
    // commande venant d'un devis : les paquets qui manquaient doivent être fabriqués avant l'expédition
    if (statut == "En cours" && statutPrecedent == "Préparation" && !id.isEmpty() && Fabrication::attend(id))
        return QString("La commande %1 attend encore la fabrication (%2) : elle pourra partir quand l'atelier "
                       "aura fini.").arg(id, Fabrication::resume(Fabrication::articles(id)));
    if (statutPour(statutLivraison, statut) != statut)
        return QString("Le statut de la livraison (« %1 ») ne correspond pas au statut de la commande (« %2 »).")
            .arg(statutLivraison, statut);
    if (statutPrecedent.isEmpty() && dateCommande > QDate::currentDate())
        return "La date de la commande ne peut pas être dans le futur.";
    if (dateLivraison.isValid() && dateLivraison < dateCommande)
        return "La date de livraison doit être après la date de la commande.";
    if (statut == "Livrée" && dateLivraison > QDate::currentDate())
        return "Une commande livrée ne peut pas avoir une date de livraison dans le futur.";
    if (paiement == "Remboursé" && statut != "Annulée")
        return "Seule une commande annulée peut être remboursée.";
    if (statut == "Annulée" && paiement == "Payé")
        return "Cette commande annulée est déjà payée : choisissez le paiement « Remboursé ».";
    return QString();
}

// Expédier (En cours), livrer (Livrée) ou annuler une commande déjà chargée par chercher()
bool Commande::changerStatut(const QString &nouveau, QString *erreur, QString *info)
{
    if (!statutsAutorises(statut).contains(nouveau) || nouveau == statut) {
        if (erreur) *erreur = QString("Une commande « %1 » ne peut pas passer à « %2 ».").arg(statut, nouveau);
        return false;
    }
    statut = nouveau;
    statutLivraison = statutLivraisonPour(nouveau, statutLivraison);
    if (nouveau == "Livrée" && (!dateLivraison.isValid() || dateLivraison > QDate::currentDate()))
        dateLivraison = qMax(QDate::currentDate(), dateCommande);   // livrée aujourd'hui
    if (nouveau == "Annulée" && paiement == "Payé") {
        paiement = "Remboursé";
        if (info) *info = "Le paiement déjà reçu est marqué « Remboursé ».";
    }
    return modifier(erreur);
}

// ----------------------------- EXPORT EXCEL ----------------------------------
// Commandes d'un statut (statut vide = toutes), triees selon la date de commande
QSqlQueryModel *Commande::listerPourExport(QString statut)
{
    QSqlQuery query;
    query.prepare("SELECT ID, NVL((SELECT CL.NOM FROM CLIENTS CL WHERE CL.ID = COMMANDE.ID_CLIENT), CLIENT) AS CLIENT, DATE_COMMANDE, MONTANT, STATUT, PAIEMENT, ADRESSE, LIVREUR, "
                  "DATE_LIVRAISON, STATUT_LIVRAISON FROM COMMANDE "
                  "WHERE ID LIKE 'CMD-%' AND (:tous = 1 OR STATUT = :statut) "
                  "ORDER BY DATE_COMMANDE DESC, ID DESC");
    query.bindValue(":tous", statut.isEmpty() ? 1 : 0);
    query.bindValue(":statut", statut);
    query.exec();
    QSqlQueryModel *model = new QSqlQueryModel();
    model->setQuery(std::move(query));
    return model;
}

// ----------------------------- STATISTIQUES ----------------------------------
QMap<QString, int> Commande::statistiquesParStatut()
{
    QMap<QString, int> stats;
    QSqlQuery query;
    if (!query.exec("SELECT STATUT, COUNT(*) FROM COMMANDE WHERE ID LIKE 'CMD-%' GROUP BY STATUT"))
        return stats;
    while (query.next())
        stats[query.value(0).toString()] = query.value(1).toInt();
    return stats;
}

// ----------------------------- METIERS AVANCES -------------------------------
QString Commande::emailClient(QString idClient)
{
    QSqlQuery query;
    query.prepare("SELECT EMAIL FROM CLIENTS WHERE ID = :id");
    query.bindValue(":id", idClient);
    if (query.exec() && query.next())
        return query.value(0).toString().trimmed();
    return QString();
}

QString Commande::telephoneClient(QString idClient)
{
    QSqlQuery query;
    query.prepare("SELECT TEL FROM CLIENTS WHERE ID = :id");
    query.bindValue(":id", idClient);
    if (query.exec() && query.next())
        return query.value(0).toString().trimmed();
    return QString();
}

namespace {

//  PARTIE 2 : métiers avancés

//  METIERS AVANCES du module Commande (intégrés depuis « commande+metiervancee »)
//   1) saisie à la voix   2) OCR d'un bon   3) étiquette + code-barres
//   4) notifications Windows   5) e-mail au client
//  Les produits viennent de la classe Produit (module Produits).

//  METIER 1 : SAISIE DE LA COMMANDE A LA VOIX
//  Bouton « Dicter » du formulaire. L'utilisateur dit par exemple :
//    « client Amira, deux robes et un kaftan, payé ».
//  1) CommandeVocale::ecouter() : reconnaissance vocale de Windows (en local, sans Internet)
//     avec des phrases faites des vrais clients et produits de la base ;
//  2) CommandeVocale::analyser() : on trouve dans le texte le client, les produits et leurs
//     quantités (chiffres ou mots : « deux », « trois »...), le statut et le paiement ;
//  3) MainWindow::appliquerDictee() remplit le formulaire ; l'utilisateur vérifie puis enregistre.
//  1) ECOUTE : la voix -> du texte
//     Moteur recent de Windows 10/11 (Windows.Media.SpeechRecognition, reseau de neurones) : il comprend
//     meme quand le micro est faible. S'il manque sur le PC, ancien moteur (System.Speech).
//     Lance par PowerShell : rien a installer, et ca marche sans Internet.

// Script PowerShell : ecoute le micro et ecrit le texte reconnu.
// « PRET: » est ecrit quand le micro est ouvert : c'est seulement la qu'on demande de parler.
const char *SCRIPT_ECOUTE = R"PS(
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
function Dire($t) { [Console]::Out.WriteLine($t); [Console]::Out.Flush() }
# phrase faite seulement de petits mots (bruit de la piece) : on continue a ecouter
$petits = @(__PETITS__)
function Utile($t) {
    $x = ' ' + $t + ' '
    foreach ($m in $petits) { $x = $x.Replace(' ' + $m + ' ', '  ').Replace(' ' + $m + ' ', '  ') }
    $x.Trim().Length -gt 0
}
$fichiers = @{ fr = __GRAMMAIRE_FR__; en = __GRAMMAIRE_EN__ }
$pret = $false
$chrono = [System.Diagnostics.Stopwatch]::StartNew()
try {
    Add-Type -AssemblyName System.Runtime.WindowsRuntime
    $null = [Windows.Media.SpeechRecognition.SpeechRecognizer, Windows.Media, ContentType = WindowsRuntime]
    $null = [Windows.Globalization.Language, Windows.Globalization, ContentType = WindowsRuntime]
    $null = [Windows.Storage.StorageFile, Windows.Storage, ContentType = WindowsRuntime]
    $asTask = ([System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
        $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and
        $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' })[0]
    function Attendre($operation, $type, $ms) {
        $tache = $asTask.MakeGenericMethod($type).Invoke($null, @($operation))
        if (-not $tache.Wait($ms)) { throw 'delai' }
        $tache.Result
    }
    $langues = [Windows.Media.SpeechRecognition.SpeechRecognizer]::SupportedGrammarLanguages
    $langue = $langues | Where-Object { $_.LanguageTag -like 'fr*' } | Select-Object -First 1
    if (-not $langue) { $langue = $langues | Where-Object { $_.LanguageTag -like 'en*' } | Select-Object -First 1 }
    if (-not $langue) { throw 'langue' }
    $code = $langue.LanguageTag.Substring(0, 2)
    $rec = [Windows.Media.SpeechRecognition.SpeechRecognizer]::new($langue)
    $fichier = Attendre ([Windows.Storage.StorageFile]::GetFileFromPathAsync($fichiers[$code])) ([Windows.Storage.StorageFile]) 5000
    $regle = [Windows.Media.SpeechRecognition.SpeechRecognitionGrammarFileConstraint]::new($fichier)
    $ajouter = [System.Collections.Generic.ICollection[Windows.Media.SpeechRecognition.ISpeechRecognitionConstraint]].GetMethod('Add')
    $null = $ajouter.Invoke($rec.Constraints, @($regle))
    $c = Attendre ($rec.CompileConstraintsAsync()) ([Windows.Media.SpeechRecognition.SpeechRecognitionCompilationResult]) 10000
    if ([int]$c.Status -ne 0) { throw 'grammaire' }
    $rec.Timeouts.InitialSilenceTimeout = [TimeSpan]::FromSeconds(8)
    $rec.Timeouts.EndSilenceTimeout = [TimeSpan]::FromSeconds(1.2)      # on peut respirer entre deux produits
    $rec.Timeouts.BabbleTimeout = [TimeSpan]::Zero
    Dire ('LANGUE:' + $langue.LanguageTag)
    $chrono.Restart()
    $dit = ''
    $rates = 0
    while ($chrono.Elapsed.TotalSeconds -lt $(if ($dit) { 30 } else { 14 })) {
        $morceau = [System.Diagnostics.Stopwatch]::StartNew()
        $ecoute = $rec.RecognizeAsync()
        if (-not $pret) { Dire 'PRET:'; $pret = $true }
        $r = Attendre $ecoute ([Windows.Media.SpeechRecognition.SpeechRecognitionResult]) 26000
        if ([int]$r.Status -eq 10) { Dire 'ERREUR:Le micro n''est pas disponible. Verifiez qu''il est branche et autorise dans Windows.'; exit }
        if ([int]$r.Status -eq 0 -and $r.Text -and (Utile $r.Text)) {
            # la personne reprend peut-etre son souffle : on ecoute la suite jusqu'a un vrai silence
            $dit = ($dit + ' ' + $r.Text).Trim()
            $rec.Timeouts.InitialSilenceTimeout = [TimeSpan]::FromSeconds(1.8)
        } elseif ($dit) {
            # vrai silence : fini ; morceau mal entendu : on ecoute encore, deux fois au plus
            $rates++
            if ([int]$r.Status -ne 0 -or $rates -gt 2 -or $morceau.ElapsedMilliseconds -lt 2300) { break }
        }
    }
    if ($dit) { Dire ('TEXTE:' + $dit); exit }
    Dire 'ERREUR:Je n''ai rien compris. Rapprochez-vous du micro et parlez quand les ondes bougent.'
    exit
} catch {
    if ($dit) { Dire ('TEXTE:' + $dit); exit }
    if ($pret) { Dire 'ERREUR:Je n''ai rien compris. Rapprochez-vous du micro et parlez quand les ondes bougent.'; exit }
}
# ---- ancien moteur, si le nouveau n'est pas installe sur ce PC ----
try {
    Add-Type -AssemblyName System.Speech
    $infos = [System.Speech.Recognition.SpeechRecognitionEngine]::InstalledRecognizers()
    $info = $infos | Where-Object { $_.Culture.TwoLetterISOLanguageName -eq 'fr' } | Select-Object -First 1
    if (-not $info) { $info = $infos | Where-Object { $_.Culture.TwoLetterISOLanguageName -eq 'en' } | Select-Object -First 1 }
    if (-not $info) { Dire 'ERREUR:Aucune reconnaissance vocale installee. Ajoutez le francais dans Windows : Parametres, Heure et langue, Voix.'; exit }
    $rec = New-Object System.Speech.Recognition.SpeechRecognitionEngine($info)
    $rec.LoadGrammar((New-Object System.Speech.Recognition.Grammar($fichiers[$info.Culture.TwoLetterISOLanguageName])))
    $rec.SetInputToDefaultAudioDevice()
    $rec.InitialSilenceTimeout = [TimeSpan]::FromSeconds(8)
    $rec.EndSilenceTimeout = [TimeSpan]::FromSeconds(1.5)
    Dire ('LANGUE:' + $info.Culture.Name)
    Dire 'PRET:'
    $r = $rec.Recognize([TimeSpan]::FromSeconds(20))
    if ($r) { Dire ('TEXTE:' + $r.Text) } else { Dire 'ERREUR:Je n''ai rien compris. Rapprochez-vous du micro et parlez quand les ondes bougent.' }
} catch {
    Dire ('ERREUR:' + $_.Exception.Message)
}
)PS";

// petits mots qu'on peut dire dans la phrase, sans effet sur la commande
QStringList petitsMotsDictee(bool francais)
{
    return francais ? QStringList{"et", "avec", "alors", "bonjour", "il prend", "elle prend", "il veut", "elle veut", "je veux",
                                  "s'il vous plaît", "aussi", "plus", "euh", "voilà", "merci", "c'est tout", "donc"}
                    : QStringList{"and", "with", "so", "hello", "he wants", "she wants", "i want", "please", "also", "plus",
                                  "thank you", "that's all"};
}

// Phrases que Windows doit reconnaitre (format SRGS) : client, « nombre + produit », paiement, petits mots,
// dans n'importe quel ordre. Bien plus sur qu'une simple liste de mots.
QString grammaireDictee(bool francais, const QStringList &clients, const QList<Produit> &produits)
{
    auto choix = [](QStringList mots) {
        static const QRegularExpression latin("^[\\p{Latin}\\p{M}0-9 '-]+$");   // les autres ecritures bloquent le moteur
        QString s;
        mots.removeDuplicates();
        for (QString m : std::as_const(mots)) {
            m = m.replace(QChar(0x2019), '\'').simplified();
            if (!m.isEmpty() && latin.match(m).hasMatch()) s += "<item>" + m.toHtmlEscaped() + "</item>";
        }
        return s.isEmpty() ? QString("<item>" "client" "</item>") : s;
    };
    auto regle = [](const QString &nom, const QString &contenu) {
        return QString("<rule id=\"%1\"%2>%3</rule>").arg(nom, nom == "phrase" ? " scope=\"public\"" : "", contenu);
    };
    auto un = [](const QString &s) { return "<one-of>" + s + "</one-of>"; };
    auto ref = [](const char *nom) { return QString("<ruleref uri=\"#%1\"/>").arg(nom); };
    auto peutEtre = [&ref](const char *nom) { return "<item repeat=\"0-1\">" + ref(nom) + "</item>"; };
    auto enMots = [](const QString &s) { return QString(s).replace(QRegularExpression("[^\\p{L}\\p{M}0-9'’-]+"), " ").simplified(); };

    QStringList noms, articles;
    for (const QString &c : clients) {                         // « Amira Ben Salah » et « Amira »
        const QString n = enMots(c), prenom = n.section(' ', 0, 0);
        noms << n;
        if (prenom.size() >= 3) noms << prenom;
    }
    for (const Produit &p : produits) {                        // « Robe brodée », « robes brodée », « robe », « robes »
        const QString n = enMots(p.nom()).toLower(), premier = n.section(' ', 0, 0), suite = n.section(' ', 1);
        if (premier.isEmpty()) continue;
        articles << n << premier;
        if (!premier.endsWith('s') && !premier.endsWith('x')) {
            articles << premier + "s";
            if (!suite.isEmpty()) articles << premier + "s " + suite;
        }
    }
    QStringList nombres, avant, paquets, paiements;
    if (francais) {
        nombres = {"un", "une", "deux", "trois", "quatre", "cinq", "six", "sept", "huit", "neuf", "dix", "onze", "douze",
                   "treize", "quatorze", "quinze", "seize", "vingt", "trente"};
        avant = {"client", "cliente", "pour", "le client c'est", "la cliente c'est", "le client est", "commande pour",
                 "une commande pour"};
        paquets = {"paquet", "paquets", "paquet de", "paquets de"};
        paiements = {"payé", "payée", "c'est payé", "déjà payé", "non payé", "pas payé", "pas encore payé", "en attente",
                     "paiement en attente"};
    } else {
        nombres = {"a", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve",
                   "fifteen", "twenty"};
        avant = {"client", "customer", "for", "order for", "an order for", "the customer is"};
        paquets = {"pack", "packs", "pack of", "packs of"};
        paiements = {"paid", "not paid", "unpaid", "pending"};
        articles << "dress" << "dresses" << "skirt" << "skirts" << "sweater" << "sweaters" << "pants" << "trousers";
    }
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?><grammar version=\"1.0\" xml:lang=\"" + QString(francais ? "fr-FR" : "en-US")
           + "\" xmlns=\"http://www.w3.org/2001/06/grammar\" root=\"phrase\">"
           + regle("phrase", "<item repeat=\"1-25\">" + ref("partie") + "</item>")
           + regle("partie", un("<item>" + ref("leClient") + "</item><item>" + ref("leProduit") + "</item><item>" + ref("paiement")
                                + "</item><item>" + ref("petit") + "</item>"))
           + regle("leClient", peutEtre("avant") + ref("client"))
           + regle("leProduit", peutEtre("nombre") + peutEtre("paquet") + ref("article"))
           + regle("avant", un(choix(avant))) + regle("client", un(choix(noms))) + regle("nombre", un(choix(nombres)))
           + regle("paquet", un(choix(paquets))) + regle("article", un(choix(articles)))
           + regle("paiement", un(choix(paiements))) + regle("petit", un(choix(petitsMotsDictee(francais)))) + "</grammar>";
}

QString fichierGrammaire(bool francais)
{
    return QDir::temp().filePath(QString("darsan3a_dictee_%1_%2.grxml").arg(francais ? "fr" : "en").arg(QCoreApplication::applicationPid()));
}

QString textePS(QString s) { return "'" + s.replace("'", "''") + "'"; }
} // namespace

CommandeVocale::CommandeVocale(QObject *parent)
    : QObject(parent)
{
}

CommandeVocale::~CommandeVocale()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(1000);
    }
}

bool CommandeVocale::enEcoute() const
{
    return m_process && m_process->state() != QProcess::NotRunning;
}

void CommandeVocale::ecouter(const QStringList &clients, const QList<Produit> &produits)
{
#ifndef Q_OS_WIN
    emit erreur(QStringLiteral("La saisie vocale utilise la reconnaissance vocale de Windows."));
    return;
#endif
    if (enEcoute()) return;

    for (bool fr : {true, false}) {
        QFile f(fichierGrammaire(fr));
        if (!f.open(QIODevice::WriteOnly)) {
            emit erreur(QStringLiteral("Impossible de préparer la dictée : %1").arg(f.errorString()));
            return;
        }
        f.write(grammaireDictee(fr, clients, produits).toUtf8());
    }

    m_sortie.clear();
    m_process = new QProcess(this);
    connect(m_process, &QProcess::finished, this, &CommandeVocale::termine);
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this] {
        const bool avant = m_sortie.contains("PRET:");
        m_sortie += m_process->readAllStandardOutput();
        if (!avant && m_sortie.contains("PRET:")) emit pret();     // le micro écoute vraiment
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            emit erreur(QStringLiteral("Impossible de lancer PowerShell."));
            m_process->deleteLater();
            m_process = nullptr;
        }
    });

    // le script est passe en Base64 (UTF-16) : pas de probleme de guillemets
    QString script = QString::fromUtf8(SCRIPT_ECOUTE);
    QStringList petits;
    for (const QString &m : petitsMotsDictee(true) + petitsMotsDictee(false)) petits << textePS(m);
    script.replace("__PETITS__", petits.join(','));
    script.replace("__GRAMMAIRE_FR__", textePS(QDir::toNativeSeparators(fichierGrammaire(true))));
    script.replace("__GRAMMAIRE_EN__", textePS(QDir::toNativeSeparators(fichierGrammaire(false))));
    const QByteArray utf16(reinterpret_cast<const char *>(script.utf16()), script.size() * 2);
    m_process->start("powershell.exe", {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass",
                                        "-EncodedCommand", QString::fromLatin1(utf16.toBase64())});

    // securite : on n'ecoute jamais plus de 45 secondes
    QTimer::singleShot(45000, m_process, [p = m_process] {
        if (p->state() != QProcess::NotRunning) p->kill();
    });
}

void CommandeVocale::termine(int, QProcess::ExitStatus)
{
    const QString sortie = QString::fromUtf8(m_sortie + m_process->readAllStandardOutput());
    m_process->deleteLater();
    m_process = nullptr;
    QFile::remove(fichierGrammaire(true));
    QFile::remove(fichierGrammaire(false));

    QString langue, texte, message;
    for (QString ligne : sortie.split('\n')) {
        ligne = ligne.trimmed();
        if (ligne.startsWith("LANGUE:")) langue = ligne.mid(7);
        else if (ligne.startsWith("TEXTE:")) texte = ligne.mid(6).trimmed();
        else if (ligne.startsWith("ERREUR:")) message = ligne.mid(7);
    }

    if (!texte.isEmpty()) {
        if (!langue.startsWith("fr") && !langue.startsWith("en"))
            emit erreur(QStringLiteral("Langue de reconnaissance non prise en charge (%1). "
                                       "Installez le français ou l'anglais dans Windows.").arg(langue));
        else
            emit texteReconnu(texte);
    } else {
        emit erreur(message.isEmpty() ? QStringLiteral("L'écoute a été interrompue.") : message);
    }
}

namespace {

//  2) ANALYSE : le texte -> client, produits, quantites, statut, paiement

// minuscules et sans accents : « Livrée » -> « livree »
QString normaliser(const QString &s)
{
    const QString d = s.toLower().normalized(QString::NormalizationForm_D);
    QString r;
    for (const QChar c : d)
        if (c.category() != QChar::Mark_NonSpacing) r += c;
    return r;
}

// pluriel -> singulier : « robes » -> « robe », « pulls » -> « pull »
QString singulier(const QString &mot)
{
    if (mot.size() > 3 && (mot.endsWith('s') || mot.endsWith('x'))) return mot.left(mot.size() - 1);
    return mot;
}

int nombre(const QString &mot)
{
    static const QMap<QString, int> nombres = {
        {"un", 1}, {"une", 1}, {"deux", 2}, {"trois", 3}, {"quatre", 4}, {"cinq", 5},
        {"six", 6}, {"sept", 7}, {"huit", 8}, {"neuf", 9}, {"dix", 10}, {"onze", 11},
        {"douze", 12}, {"treize", 13}, {"quatorze", 14}, {"quinze", 15}, {"seize", 16}, {"vingt", 20}, {"trente", 30},
        // anglais
        {"one", 1}, {"two", 2}, {"three", 3}, {"four", 4}, {"five", 5}, {"six", 6},
        {"seven", 7}, {"eight", 8}, {"nine", 9}, {"ten", 10}, {"eleven", 11}, {"twelve", 12},
        {"fifteen", 15}, {"twenty", 20}};
    bool ok = false;
    const int n = mot.toInt(&ok);
    if (ok) return n;
    return nombres.value(mot, 0);
}

// le mot qui designe le produit : le premier mot de son nom (« Robe brodée » -> « robe »)
QString motCle(const Produit &p)
{
    const QStringList mots = normaliser(p.nom()).split(QRegularExpression("[^a-z0-9]+"), Qt::SkipEmptyParts);
    return mots.isEmpty() ? QString() : singulier(mots.first());
}

QString majuscules(const QStringList &mots)
{
    QStringList r;
    for (const QString &m : mots) r << (m.left(1).toUpper() + m.mid(1));
    return r.join(' ');
}
} // namespace

CommandeDictee CommandeVocale::analyser(const QString &texte, const QList<Produit> &produits)
{
    CommandeDictee res;

    // decoupage en mots (on garde aussi la version d'origine pour le nom du client)
    const QStringList origine = texte.split(QRegularExpression("[\\s,;:.!?]+"), Qt::SkipEmptyParts);
    QStringList mots;
    for (const QString &m : origine) mots << normaliser(m);
    const QString phrase = " " + mots.join(' ') + " ";

    // ---- statut ----
    if (phrase.contains("annul") || phrase.contains("cancel")) res.statut = "Annulée";
    else if (phrase.contains(" livree ") || phrase.contains(" livre ") || phrase.contains(" livrees ")
             || phrase.contains(" delivered "))
        res.statut = "Livrée";
    else if (phrase.contains(" en cours ") || phrase.contains(" in progress ") || phrase.contains(" on the way ")
             || phrase.contains(" shipping "))
        res.statut = "En cours";
    else if (phrase.contains("prepar")) res.statut = "Préparation";

    // ---- paiement ----
    if (phrase.contains("rembours") || phrase.contains("refund")) res.paiement = "Remboursé";
    else if (phrase.contains(" en attente ") || phrase.contains(" non paye") || phrase.contains(" pas paye") || phrase.contains(" pas encore paye")
             || phrase.contains("impaye") || phrase.contains(" not paid ") || phrase.contains(" unpaid ")
             || phrase.contains(" pending ") || phrase.contains(" waiting "))
        res.paiement = "En attente";
    else if (phrase.contains(" paye ") || phrase.contains(" payee ") || phrase.contains(" payer ")
             || phrase.contains(" paid "))
        res.paiement = "Payé";

    // ---- produits : « deux robes », « un kaftan », « 3 pulls » ----
    QMap<QString, int> cles;                     // mot-cle -> index du produit
    for (int i = 0; i < produits.size(); ++i) {
        const QString k = motCle(produits[i]);
        if (!k.isEmpty() && !cles.contains(k)) cles.insert(k, i);
    }
    // noms anglais (et variantes) -> mot-cle francais du produit
    static const QMap<QString, QString> alias = {
        {"caftan", "kaftan"}, {"dress", "robe"}, {"dresse", "robe"}, {"skirt", "jupe"},
        {"sweater", "pull"}, {"pullover", "pull"}, {"jumper", "pull"},
        {"pant", "pantalon"}, {"trouser", "pantalon"}, {"jean", "pantalon"}};
    for (auto it = alias.cbegin(); it != alias.cend(); ++it)
        if (cles.contains(it.value()) && !cles.contains(it.key())) cles.insert(it.key(), cles.value(it.value()));

    QMap<int, int> quantites;                    // idProduit -> quantite totale (paquets)
    QList<int> ordre;                            // produits dans l'ordre ou ils sont dits
    QSet<int> positionsProduits;
    // nom entier d'abord (« pull cintré », « pulls zippé marine ») : plusieurs produits commencent par le même mot
    static const QRegularExpression coupe("[\\s,;:.!?]+");
    QList<QStringList> nomsEntiers;
    for (const Produit &p : produits) {
        QStringList l;
        for (const QString &m : normaliser(p.nom()).split(coupe, Qt::SkipEmptyParts)) l << singulier(m);
        nomsEntiers << l;
    }
    for (int i = 0; i < mots.size(); ++i) {
        const QString m = singulier(mots[i]);
        int choisi = -1, longueur = 0;
        for (int k = 0; k < nomsEntiers.size(); ++k) {
            const QStringList &nom = nomsEntiers[k];
            if (nom.size() <= longueur || i + nom.size() > mots.size()) continue;
            bool pareil = true;
            for (int j = 0; j < nom.size() && pareil; ++j) pareil = singulier(mots[i + j]) == nom[j];
            if (pareil) { choisi = k; longueur = int(nom.size()); }
        }
        if (choisi < 0) {
            if (!cles.contains(m)) continue;
            choisi = cles.value(m);
            longueur = 1;
        }
        const Produit &p = produits[choisi];
        const int fin = i + longueur - 1;        // dernier mot du nom
        int q = 1;
        if (i > 0 && nombre(mots[i - 1]) > 0) q = nombre(mots[i - 1]);
        else if (i > 0 && (mots[i - 1] == "to" || mots[i - 1] == "too")) q = 2;   // « two » mal entendu
        else if (i > 1 && (mots[i - 1] == "paquet" || mots[i - 1] == "paquets" || mots[i - 1] == "pack"
                           || mots[i - 1] == "packs") && nombre(mots[i - 2]) > 0)
            q = nombre(mots[i - 2]);             // « deux paquets de robes »
        else if (i > 2 && (mots[i - 1] == "de" || mots[i - 1] == "of") && nombre(mots[i - 3]) > 0)
            q = nombre(mots[i - 3]);
        // formats d'un bon ecrit (OCR) : « Robe x2 », « Robe x 2 », « 2 x Robe »
        static const QRegularExpression reFois("^[x×*](\\d+)$");
        const bool signeFois = (fin + 1 < mots.size()) && (mots[fin + 1] == "x" || mots[fin + 1] == "×" || mots[fin + 1] == "*");
        if (fin + 1 < mots.size() && reFois.match(mots[fin + 1]).hasMatch())
            q = reFois.match(mots[fin + 1]).captured(1).toInt();
        else if (signeFois && fin + 2 < mots.size() && nombre(mots[fin + 2]) > 0)
            q = nombre(mots[fin + 2]);
        else if (i >= 2 && (mots[i - 1] == "x" || mots[i - 1] == "×" || mots[i - 1] == "*") && nombre(mots[i - 2]) > 0)
            q = nombre(mots[i - 2]);
        if (!quantites.contains(p.id())) ordre << p.id();
        quantites[p.id()] += q;
        for (int k = i; k <= fin; ++k) positionsProduits.insert(k);
        i = fin;
    }
    for (int id : std::as_const(ordre)) {
        for (const Produit &p : produits) {
            if (p.id() != id) continue;
            LigneCommande l;
            l.idProduit = p.id();
            l.nom = p.nom();
            l.quantite = quantites.value(id);
            l.prix = p.prixPaquet();
            res.lignes << l;
            break;
        }
    }

    // ---- client : les mots apres « client » (ou « pour »), jusqu'au prochain mot-cle ----
    static const QSet<QString> arrets = {
        "et", "avec", "commande", "qui", "a", "statut", "paiement", "article", "produit", "en",
        "paye", "payee", "payer", "livree", "livre", "annulee", "annule", "rembourse", "preparation",
        "date", "aujourd'hui", "pour", "client", "cliente", "veut", "prend", "achete", "paquet", "paquets",
        // anglais
        "and", "with", "order", "who", "status", "payment", "paid", "unpaid", "not", "delivered",
        "cancelled", "canceled", "refunded", "an", "the", "wants", "buys", "takes", "for", "customer",
        "in", "pending", "item", "items", "product", "products", "to", "too", "pack", "packs"};
    int debut = -1;
    for (int i = 0; i < mots.size() && debut < 0; ++i)
        if (mots[i] == "client" || mots[i] == "cliente" || mots[i] == "customer") debut = i + 1;
    for (int i = 0; i < mots.size() && debut < 0; ++i)
        if (mots[i] == "pour" || mots[i] == "for") debut = i + 1;
    static const QSet<QString> petitsMots = {"a", "de", "le", "la", "l", "du", "d", "les", "des", "un", "une",
                                             "est", "c'est", "nom", "s'appelle", "named", "is", "the"};
    while (debut >= 0 && debut < mots.size() && petitsMots.contains(mots[debut]))
        ++debut;                                   // « client à Ahmed » -> on commence a « Ahmed »
    if (debut >= 0) {
        QStringList nom;
        for (int i = debut; i < mots.size(); ++i) {
            if (arrets.contains(mots[i]) || nombre(mots[i]) > 0 || positionsProduits.contains(i)) break;
            if (mots[i] == "madame" || mots[i] == "monsieur" || mots[i] == "mme" || mots[i] == "m"
                || mots[i] == "mister" || mots[i] == "mr" || mots[i] == "mrs" || mots[i] == "miss") continue;
            nom << origine[i];
        }
        res.client = majuscules(nom);
    }
    return res;
}

int CommandeVocale::trouverClient(const QString &texte, const QString &nomDicte, const QStringList &clients)
{
    const QString dicte = normaliser(nomDicte).simplified();
    const QString phrase = " " + normaliser(texte).split(QRegularExpression("[^a-z0-9]+"), Qt::SkipEmptyParts).join(' ') + " ";
    QStringList noms;
    for (const QString &c : clients) noms << normaliser(c).simplified();

    // 1) meme nom   2) nom dicte contenu dans le nom (ou l'inverse)   3) nom complet present dans la phrase
    for (int i = 0; i < noms.size(); ++i)
        if (!dicte.isEmpty() && noms[i] == dicte) return i;
    if (dicte.size() >= 3)
        for (int i = 0; i < noms.size(); ++i)
            if (noms[i].contains(dicte) || dicte.contains(noms[i])) return i;
    for (int i = 0; i < noms.size(); ++i)
        if (!noms[i].isEmpty() && phrase.contains(" " + noms[i] + " ")) return i;

    // 4) le prenom seul (« client Amira ») s'il n'y a qu'un client avec ce prenom
    int trouve = -1;
    for (int i = 0; i < noms.size(); ++i) {
        const QString prenom = noms[i].section(' ', 0, 0);
        if (prenom.size() < 3 || !phrase.contains(" " + prenom + " ")) continue;
        if (trouve >= 0) return -1;              // deux clients possibles : on laisse choisir
        trouve = i;
    }
    return trouve;
}

namespace {

//  METIER 2 : COMMANDE A PARTIR D'UNE IMAGE (OCR)
//  Bouton « Lire un bon » (ou glisser une photo sur la page) : la photo d'un bon de commande
//  (texte imprimé ou bien lisible) est lue par l'OCR intégré à Windows (Windows.Media.Ocr, sans
//  Internet). Le texte lu passe par la même analyse que la dictée (métier 1) et remplit le
//  formulaire : client, produits, quantités, paiement.

// Script PowerShell : OCR integre a Windows 10/11 (Windows.Media.Ocr), sans Internet
const char *SCRIPT_OCR = R"PS(
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
try {
    Add-Type -AssemblyName System.Runtime.WindowsRuntime
    $null = [Windows.Storage.StorageFile, Windows.Storage, ContentType = WindowsRuntime]
    $null = [Windows.Storage.Streams.IRandomAccessStream, Windows.Storage.Streams, ContentType = WindowsRuntime]
    $null = [Windows.Graphics.Imaging.BitmapDecoder, Windows.Graphics, ContentType = WindowsRuntime]
    $null = [Windows.Media.Ocr.OcrEngine, Windows.Foundation, ContentType = WindowsRuntime]
    $null = [Windows.Globalization.Language, Windows.Globalization, ContentType = WindowsRuntime]

    # attendre la fin d'une operation asynchrone WinRT
    $asTask = ([System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
        $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and
        $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' })[0]
    function Attendre($operation, $type) {
        $tache = $asTask.MakeGenericMethod($type).Invoke($null, @($operation))
        $tache.Wait(-1) | Out-Null
        $tache.Result
    }

    $fichier = Attendre ([Windows.Storage.StorageFile]::GetFileFromPathAsync(__CHEMIN__)) ([Windows.Storage.StorageFile])
    $flux    = Attendre ($fichier.OpenAsync([Windows.Storage.FileAccessMode]::Read)) ([Windows.Storage.Streams.IRandomAccessStream])
    $decodeur = Attendre ([Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($flux)) ([Windows.Graphics.Imaging.BitmapDecoder])
    $image   = Attendre ($decodeur.GetSoftwareBitmapAsync()) ([Windows.Graphics.Imaging.SoftwareBitmap])

    $moteur = [Windows.Media.Ocr.OcrEngine]::TryCreateFromLanguage([Windows.Globalization.Language]::new('fr'))
    if (-not $moteur) { $moteur = [Windows.Media.Ocr.OcrEngine]::TryCreateFromUserProfileLanguages() }
    if (-not $moteur) { Write-Output 'ERREUR:Aucune langue OCR disponible dans Windows.'; exit }

    $resultat = Attendre ($moteur.RecognizeAsync($image)) ([Windows.Media.Ocr.OcrResult])
    foreach ($ligne in $resultat.Lines) { Write-Output ('TEXTE:' + $ligne.Text) }
    Write-Output 'FIN:'
} catch {
    Write-Output ('ERREUR:' + $_.Exception.Message)
}
)PS";
} // namespace

LecteurOCR::LecteurOCR(QObject *parent)
    : QObject(parent)
{
}

LecteurOCR::~LecteurOCR()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(1000);
    }
}

bool LecteurOCR::enCours() const
{
    return m_process && m_process->state() != QProcess::NotRunning;
}

bool LecteurOCR::estImage(const QString &chemin)
{
    static const QStringList ext = {"png", "jpg", "jpeg", "bmp", "gif", "tif", "tiff"};
    return ext.contains(QFileInfo(chemin).suffix().toLower());
}

void LecteurOCR::lire(const QString &cheminImage)
{
#ifndef Q_OS_WIN
    emit erreur(QStringLiteral("La lecture d'image utilise l'OCR de Windows 10/11."));
    return;
#endif
    if (enCours()) return;
    if (!QFileInfo::exists(cheminImage) || !estImage(cheminImage)) {
        emit erreur(QStringLiteral("Choisissez une image (PNG, JPG, BMP...)."));
        return;
    }

    QString chemin = QDir::toNativeSeparators(QFileInfo(cheminImage).absoluteFilePath());
    chemin.replace("'", "''");
    QString script = QString::fromUtf8(SCRIPT_OCR);
    script.replace("__CHEMIN__", "'" + chemin + "'");

    m_process = new QProcess(this);
    connect(m_process, &QProcess::finished, this, &LecteurOCR::termine);
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            emit erreur(QStringLiteral("Impossible de lancer PowerShell."));
            m_process->deleteLater();
            m_process = nullptr;
        }
    });

    const QByteArray utf16(reinterpret_cast<const char *>(script.utf16()), script.size() * 2);
    m_process->start("powershell.exe", {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass",
                                        "-EncodedCommand", QString::fromLatin1(utf16.toBase64())});
    QTimer::singleShot(30000, m_process, [p = m_process] {
        if (p->state() != QProcess::NotRunning) p->kill();
    });
}

void LecteurOCR::termine(int, QProcess::ExitStatus)
{
    const QString sortie = QString::fromUtf8(m_process->readAllStandardOutput());
    m_process->deleteLater();
    m_process = nullptr;

    QStringList lignes;
    QString message;
    for (QString ligne : sortie.split('\n')) {
        ligne = ligne.trimmed();
        if (ligne.startsWith("TEXTE:")) lignes << ligne.mid(6).trimmed();
        else if (ligne.startsWith("ERREUR:")) message = ligne.mid(7);
    }

    if (!message.isEmpty()) emit erreur(message);
    else if (lignes.join("").trimmed().isEmpty()) emit erreur(QStringLiteral("Aucun texte trouvé dans l'image."));
    else emit texteLu(lignes.join('\n'));
}

namespace {

//  METIER 3 : ETIQUETTE D'EXPEDITION + CODE-BARRES
//  Pour chaque commande : une étiquette à coller sur le colis, avec l'expéditeur, le client,
//  l'adresse, le livreur, la date prévue, la liste des produits et un code-barres Code 128
//  du numéro de la commande (CMD-001), dessiné avec QPainter (aucune bibliothèque externe).
//  Aperçu à l'écran, puis impression (QPrinter) ou enregistrement en PDF (QPdfWriter).

// Code 128 : motif des 106 valeurs (1 = barre, 0 = espace, 11 modules chacun)
const char *MOTIFS_128[] = {
    "11011001100", "11001101100", "11001100110", "10010011000", "10010001100", "10001001100",
    "10011001000", "10011000100", "10001100100", "11001001000", "11001000100", "11000100100",
    "10110011100", "10011011100", "10011001110", "10111001100", "10011101100", "10011100110",
    "11001110010", "11001011100", "11001001110", "11011100100", "11001110100", "11101101110",
    "11101001100", "11100101100", "11100100110", "11101100100", "11100110100", "11100110010",
    "11011011000", "11011000110", "11000110110", "10100011000", "10001011000", "10001000110",
    "10110001000", "10001101000", "10001100010", "11010001000", "11000101000", "11000100010",
    "10110111000", "10110001110", "10001101110", "10111011000", "10111000110", "10001110110",
    "11101110110", "11010001110", "11000101110", "11011101000", "11011100010", "11011101110",
    "11101011000", "11101000110", "11100010110", "11101101000", "11101100010", "11100011010",
    "11101111010", "11001000010", "11110001010", "10100110000", "10100001100", "10010110000",
    "10010000110", "10000101100", "10000100110", "10110010000", "10110000100", "10011010000",
    "10011000010", "10000110100", "10000110010", "11000010010", "11001010000", "11110111010",
    "11000010100", "10001111010", "10100111100", "10010111100", "10010011110", "10111100100",
    "10011110100", "10011110010", "11110100100", "11110010100", "11110010010", "11011011110",
    "11011110110", "11110110110", "10101111000", "10100011110", "10001011110", "10111101000",
    "10111100010", "11110101000", "11110100010", "10111011110", "10111101110", "11101011110",
    "11110101110", "11010000100", "11010010000", "11010011100" };
const char *STOP_128 = "1100011101011";      // stop + barre de fin
} // namespace

QString EtiquetteCommande::codeBarres128(const QString &texte)
{
    // jeu B (caracteres ASCII 32 a 126) : start B = 104, valeur = code ASCII - 32
    int somme = 104;
    QString motif = MOTIFS_128[104];
    int position = 1;
    for (const QChar c : texte) {
        int valeur = c.unicode() - 32;
        if (valeur < 0 || valeur > 94) valeur = 0;             // caractere non prevu -> espace
        motif += MOTIFS_128[valeur];
        somme += valeur * position++;
    }
    motif += MOTIFS_128[somme % 103];                           // cle de controle
    motif += STOP_128;
    return motif;
}

void EtiquetteCommande::dessiner(QPainter &p, const QRectF &zone, const Commande &c)
{
    // on dessine dans un repere de 1000 x 1500 (format 10 x 15 cm) adapte a la zone
    p.save();
    p.translate(zone.topLeft());
    p.scale(zone.width() / 1000.0, zone.height() / 1500.0);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    auto police = [](int taille, bool gras = false) {
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(taille);
        f.setBold(gras);
        return f;
    };
    const QColor teal("#13878A"), fonce("#0F6F74"), gris("#1DA19F");
    const QLocale fr(QLocale::French);

    // fond + cadre
    p.fillRect(QRectF(0, 0, 1000, 1500), Qt::white);
    p.setPen(QPen(fonce, 4));
    p.drawRect(QRectF(2, 2, 996, 1496));

    // en-tete
    p.fillRect(QRectF(0, 0, 1000, 170), teal);
    p.setPen(Qt::white);
    p.setFont(police(58, true));
    Langue::drawText(p, QRectF(40, 22, 920, 80), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("DAR EL SAN3AA"));
    p.setFont(police(30));
    Langue::drawText(p, QRectF(40, 100, 920, 50), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Étiquette d'expédition"));

    // numero de commande
    p.setPen(gris);
    p.setFont(police(26, true));
    Langue::drawText(p, QRectF(40, 200, 500, 36), Qt::AlignLeft, QStringLiteral("COMMANDE"));
    Langue::drawText(p, QRectF(460, 200, 500, 36), Qt::AlignRight, QStringLiteral("DATE"));
    p.setPen(fonce);
    p.setFont(police(78, true));
    Langue::drawText(p, QRectF(40, 235, 600, 100), Qt::AlignLeft | Qt::AlignVCenter, c.getId());
    p.setFont(police(40));
    Langue::drawText(p, QRectF(460, 235, 500, 100), Qt::AlignRight | Qt::AlignVCenter, c.getDate().toString("dd/MM/yyyy"));

    auto separateur = [&p](double y) {
        p.setPen(QPen(QColor("#C4ECE2"), 3, Qt::DashLine));
        p.drawLine(QPointF(40, y), QPointF(960, y));
    };
    separateur(360);

    // destinataire + livraison (colonnes de livraison de la commande)
    p.setPen(gris);
    p.setFont(police(26, true));
    Langue::drawText(p, QRectF(40, 385, 920, 36), Qt::AlignLeft, QStringLiteral("DESTINATAIRE"));
    p.setPen(fonce);
    p.setFont(police(62, true));
    Langue::drawText(p, QRectF(40, 420, 920, 85), Qt::AlignLeft | Qt::AlignVCenter, c.getClient());
    p.setFont(police(38));
    if (!c.getAdresse().isEmpty()) {
        Langue::drawText(p, QRectF(40, 510, 920, 100), Qt::AlignLeft | Qt::TextWordWrap, c.getAdresse());
        p.setPen(gris);
        p.setFont(police(30));
        Langue::drawText(p, QRectF(40, 615, 920, 45), Qt::AlignLeft,
                   QStringLiteral("%1  •  Livreur : %2  •  Prévue le %3")
                       .arg(c.getNumLivraison(), c.getLivreur(), c.getDateLivraison().toString("dd/MM/yyyy")));
    } else {
        p.setPen(gris);
        Langue::drawText(p, QRectF(40, 510, 920, 100), Qt::AlignLeft | Qt::TextWordWrap,
                   QStringLiteral("Adresse : livraison pas encore affectée"));
    }
    separateur(680);

    // contenu du colis
    p.setPen(gris);
    p.setFont(police(26, true));
    Langue::drawText(p, QRectF(40, 705, 920, 36), Qt::AlignLeft, QStringLiteral("CONTENU"));
    p.setFont(police(36));
    p.setPen(fonce);
    const QVector<LigneCommande> lignes = c.getLignes();
    double y = 750;
    const int maxLignes = 5;
    for (int i = 0; i < lignes.size() && i < maxLignes; ++i) {
        const LigneCommande &l = lignes[i];
        Langue::drawText(p, QRectF(40, y, 640, 50), Qt::AlignLeft | Qt::AlignVCenter,
                   QStringLiteral("%1  ×  %2").arg(l.quantite).arg(l.nom));
        Langue::drawText(p, QRectF(660, y, 300, 50), Qt::AlignRight | Qt::AlignVCenter,
                   fr.toString(l.quantite * l.prix, 'f', 3) + " DT");
        y += 54;
    }
    if (lignes.size() > maxLignes) {
        p.setPen(gris);
        Langue::drawText(p, QRectF(40, y, 920, 50), Qt::AlignLeft | Qt::AlignVCenter,
                   QStringLiteral("… et %1 autre(s) produit(s)").arg(lignes.size() - maxLignes));
    }

    // remise de fidélité (nouveaux métiers) : le total ci-dessous est déjà remisé
    if (c.getRemise() > 0 && lignes.size() <= 4) {
        p.setPen(QColor("#13878A"));
        p.setFont(police(32));
        Langue::drawText(p, QRectF(40, 990, 920, 50), Qt::AlignRight | Qt::AlignVCenter,
                   QStringLiteral("Remise fidélité %1 % : − %2 DT").arg(c.getRemise())
                       .arg(fr.toString(c.getMontantRemise(), 'f', 3)));
    }

    // total + paiement
    p.fillRect(QRectF(40, 1050, 920, 100), QColor("#E4EFEA"));
    p.setPen(fonce);
    p.setFont(police(44, true));
    Langue::drawText(p, QRectF(70, 1050, 560, 100), Qt::AlignLeft | Qt::AlignVCenter,
               "Total : " + fr.toString(totalTtcCmd(c), 'f', 3) + " DT TTC");
    p.setPen(c.getPaiement() == QStringLiteral("Payé") ? QColor("#13878A") : QColor("#E2712B"));
    Langue::drawText(p, QRectF(560, 1050, 370, 100), Qt::AlignRight | Qt::AlignVCenter, c.getPaiement().toUpper());

    // code-barres du numero de commande (a gauche) + QR code de suivi (a droite)
    QrCode::dessiner(p, QRectF(660, 1170, 296, 296), c.texteSuivi());
    const QString motif = codeBarres128(c.getId());
    const double largeur = 560, x0 = 50, module = largeur / motif.size();
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#0A464C"));   // nuit de la palette (pas de noir), lisible par les lecteurs
    for (int i = 0; i < motif.size();) {
        if (motif[i] != '1') { ++i; continue; }
        int j = i;
        while (j < motif.size() && motif[j] == '1') ++j;
        p.drawRect(QRectF(x0 + i * module, 1190, (j - i) * module, 210));
        i = j;
    }
    p.setPen(fonce);
    p.setFont(police(36, true));
    Langue::drawText(p, QRectF(x0, 1405, largeur, 60), Qt::AlignCenter, c.getId());

    p.restore();
}

EtiquetteCommande::EtiquetteCommande(const QString &idCommande, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Étiquette d'expédition - %1").arg(idCommande));
    m_valide = m_commande.chercher(idCommande);
    if (!m_valide) return;

    setStyleSheet(QStringLiteral(
        "QDialog{background:#FAF6EF;}"
        "QPushButton{background:#13878A;color:white;border:none;border-radius:7px;padding:9px 18px;font-weight:bold;}"
        "QPushButton:hover{background:#13878A;}"
        "QPushButton[secondaire=\"true\"]{background:#F3EDE3;color:#13878A;}"));

    // apercu de l'etiquette
    const QSize taille(440, 660);
    const qreal dpr = 2.0;
    QPixmap apercu(taille * dpr);
    apercu.setDevicePixelRatio(dpr);
    apercu.fill(Qt::white);
    {
        QPainter p(&apercu);
        dessiner(p, QRectF(QPointF(0, 0), QSizeF(taille)), m_commande);
    }
    auto *image = new QLabel;
    image->setPixmap(apercu);
    image->setAlignment(Qt::AlignCenter);

    auto *imprimer = new QPushButton(QIcon(":/icons/e_printer.png"), QStringLiteral("  Imprimer"));
    auto *pdf = new QPushButton(QIcon(":/icons/e_pdf.png"), QStringLiteral("  Enregistrer en PDF"));
    auto *fermer = new QPushButton(QStringLiteral("Fermer"));
    fermer->setProperty("secondaire", true);
    for (QPushButton *b : {imprimer, pdf, fermer}) b->setCursor(Qt::PointingHandCursor);
    connect(imprimer, &QPushButton::clicked, this, [this] { this->imprimer(); });
    connect(pdf, &QPushButton::clicked, this, [this] { enregistrerPdf(); });
    connect(fermer, &QPushButton::clicked, this, &QDialog::accept);

    auto *boutons = new QHBoxLayout;
    boutons->addWidget(imprimer);
    boutons->addWidget(pdf);
    boutons->addStretch();
    boutons->addWidget(fermer);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(20, 20, 20, 16);
    lay->setSpacing(14);
    lay->addWidget(image);
    lay->addLayout(boutons);
}

void EtiquetteCommande::imprimer()
{
    QPrinter imprimante(QPrinter::HighResolution);
    imprimante.setPageSize(QPageSize(QSizeF(100, 150), QPageSize::Millimeter));
    QPrintDialog choix(&imprimante, this);
    if (choix.exec() != QDialog::Accepted) return;

    QPainter p(&imprimante);
    const QRectF page = imprimante.pageRect(QPrinter::DevicePixel);
    // on garde les proportions 2:3 de l'etiquette
    QSizeF t(page.width(), page.width() * 1.5);
    if (t.height() > page.height()) t = QSizeF(page.height() / 1.5, page.height());
    dessiner(p, QRectF(QPointF(0, 0), t), m_commande);
}

void EtiquetteCommande::enregistrerPdf()
{
    const QString chemin = QFileDialog::getSaveFileName(this, Langue::tr(QStringLiteral("Enregistrer l'étiquette")),
                                                        QString("etiquette_%1.pdf").arg(m_commande.getId()),
                                                        QStringLiteral("PDF (*.pdf)"));
    if (chemin.isEmpty()) return;

    QPdfWriter pdf(chemin);
    pdf.setPageSize(QPageSize(QSizeF(100, 150), QPageSize::Millimeter));
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
    pdf.setResolution(300);
    QPainter p(&pdf);
    dessiner(p, QRectF(0, 0, pdf.width(), pdf.height()), m_commande);
    p.end();
    Fenetre::information(this, QStringLiteral("OK"), QStringLiteral("Étiquette enregistrée :\n%1").arg(chemin));
}

//  METIER 4 : NOTIFICATIONS WINDOWS
//  Icône de l'application à côté de l'horloge (QSystemTrayIcon) : les nouvelles notifications
//  de la cloche (nouvelle commande, rupture de stock, retard...) s'affichent aussi en
//  notification Windows, même si la fenêtre est réduite. Un clic rouvre l'application.
NotificationsCommandes::NotificationsCommandes(QWidget *fenetre)
    : QObject(fenetre)
    , m_fenetre(fenetre)
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return;

    m_tray = new QSystemTrayIcon(QIcon(":/icons/app_icon.png"), this);
    m_tray->setToolTip(QStringLiteral("Dar el san3aa - Gestion des commandes"));

    auto *menu = new QMenu(fenetre);
    menu->addAction(QStringLiteral("Ouvrir l'application"), this, [this] { afficherFenetre(); });
    menu->addAction(QStringLiteral("Vérifier maintenant"), this, &NotificationsCommandes::verificationDemandee);
    menu->addSeparator();
    menu->addAction(QStringLiteral("Quitter"), qApp, &QApplication::quit);
    m_tray->setContextMenu(menu);

    // clic sur l'icone ou sur la notification -> on rouvre la fenetre
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick) afficherFenetre();
    });
    connect(m_tray, &QSystemTrayIcon::messageClicked, this, [this] { afficherFenetre(); });
    m_tray->show();
}

void NotificationsCommandes::afficherFenetre()
{
    m_fenetre->showMaximized();
    m_fenetre->raise();
    m_fenetre->activateWindow();
}

void NotificationsCommandes::notifier(const QString &titre, const QString &message,
                                      QSystemTrayIcon::MessageIcon icone)
{
    if (m_tray) m_tray->showMessage(titre, message, icone, 10000);
}

namespace {

//  METIER 5 : E-MAIL AU CLIENT QUAND LA LIVRAISON EST PLANIFIEE
//  Après l'enregistrement d'une commande, le client reçoit un e-mail (adresse lue dans
//  CLIENTS.EMAIL) avec le récapitulatif : produits, total, livreur et date de livraison.
//  En cas de modification, l'e-mail liste seulement ce qui a changé. Envoi par SMTP (Gmail)
//  en arrière-plan (QProcess) : l'application ne se bloque pas pendant l'envoi.

// Script PowerShell : envoi par SMTP, etape par etape (EHLO, STARTTLS en TLS 1.2, AUTH LOGIN,
// MAIL FROM, RCPT TO, DATA). On n'utilise pas .NET SmtpClient : avec Gmail il coupe la connexion
// (« net_io_connectionclosed ») et cache la vraie reponse du serveur.
// Les valeurs arrivent par des variables d'environnement : pas de probleme de guillemets ni d'accents.
const char *SCRIPT_MAIL = R"PS(
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$b64 = { param($x) [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($x)) }
try {
    # Certains réseaux (box, école, partage 4G) bloquent un des deux ports : on essaie l'autre tout seul
    $tcp = $null; $port = 0
    foreach ($p in @([int]$env:DS_PORT, 465, 587 | Select-Object -Unique)) {
        $t = New-Object System.Net.Sockets.TcpClient
        try {
            $essai = $t.BeginConnect($env:DS_SERVEUR, $p, $null, $null)
            if ($essai.AsyncWaitHandle.WaitOne(6000) -and $t.Connected) { $t.EndConnect($essai); $tcp = $t; $port = $p; break }
        } catch { }
        $t.Close()
    }
    if ($null -eq $tcp) { throw 'Impossible de joindre Gmail. Vérifiez la connexion Internet, puis réessayez.' }
    $direct = ($port -eq 465)          # 465 : chiffré dès la connexion ; 587 : chiffré après STARTTLS
    $flux = $tcp.GetStream(); $flux.ReadTimeout = 20000
    if ($direct) {
        $flux = New-Object System.Net.Security.SslStream($flux, $false)
        $flux.AuthenticateAsClient($env:DS_SERVEUR, $null, [System.Security.Authentication.SslProtocols]::Tls12, $false)
        $flux.ReadTimeout = 20000
    }
    $lire = New-Object IO.StreamReader($flux); $ecrire = New-Object IO.StreamWriter($flux)
    $ecrire.NewLine = "`r`n"; $ecrire.AutoFlush = $true

    # lit la reponse du serveur (une ou plusieurs lignes) et verifie le code attendu
    function Reponse($attendu) {
        $texte = ''
        do { $l = $lire.ReadLine(); if ($null -eq $l) { throw 'Le serveur a fermé la connexion.' }; $texte += $l + ' ' }
        while ($l.Length -ge 4 -and $l[3] -eq '-')
        if (-not $l.StartsWith($attendu)) { throw $texte.Trim() }
    }
    function Commande($ligne, $attendu) { $ecrire.WriteLine($ligne); Reponse $attendu }

    Reponse '220'
    Commande 'EHLO darsan3a' '250'
    if (-not $direct) {
        Commande 'STARTTLS' '220'
        $ssl = New-Object System.Net.Security.SslStream($flux, $false)
        $ssl.AuthenticateAsClient($env:DS_SERVEUR, $null, [System.Security.Authentication.SslProtocols]::Tls12, $false)
        $lire = New-Object IO.StreamReader($ssl); $ecrire = New-Object IO.StreamWriter($ssl)
        $ecrire.NewLine = "`r`n"; $ecrire.AutoFlush = $true
        Commande 'EHLO darsan3a' '250'
    }
    Commande 'AUTH LOGIN' '334'
    Commande (& $b64 $env:DS_DE) '334'
    Commande (& $b64 $env:DS_MDP) '235'
    Commande ('MAIL FROM:<' + $env:DS_DE + '>') '250'
    Commande ('RCPT TO:<' + $env:DS_A + '>') '250'
    Commande 'DATA' '354'

    # message MIME complet (moins de risque d'arriver dans les spams) :
    #   version texte + version HTML (multipart/alternative), Message-ID, date UTC exacte, Reply-To
    $bloc = { param($x) [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($x)) -replace '(.{76})', "`$1`r`n" }
    $fichier = { param($f) [Convert]::ToBase64String([IO.File]::ReadAllBytes($f)) -replace '(.{76})', "`$1`r`n" }
    $frontiere = 'darsan3a-' + [Guid]::NewGuid().ToString('N')
    $domaine = $env:DS_DE.Split('@')[1]
    # 1) texte + HTML (multipart/alternative)
    $corps = 'Content-Type: multipart/alternative; boundary="' + $frontiere + "`"`r`n`r`n" +
             '--' + $frontiere + "`r`nContent-Type: text/plain; charset=UTF-8`r`nContent-Transfer-Encoding: base64`r`n`r`n" +
             (& $bloc $env:DS_TEXTE) + "`r`n" +
             '--' + $frontiere + "`r`nContent-Type: text/html; charset=UTF-8`r`nContent-Transfer-Encoding: base64`r`n`r`n" +
             (& $bloc $env:DS_CORPS) + "`r`n" +
             '--' + $frontiere + "--`r`n"
    # 2) images affichées DANS l'e-mail (multipart/related) : QR code « cid:qrsuivi » + icônes
    #    DS_IMAGES = "cid|chemin;cid|chemin" (icônes du devis, de la facture...)
    $images = @()
    if ($env:DS_QR -and (Test-Path $env:DS_QR)) { $images += ,@('qrsuivi', $env:DS_QR) }
    if ($env:DS_IMAGES) {
        foreach ($i in $env:DS_IMAGES.Split(';')) {
            $morceaux = $i.Split('|')
            if ($morceaux.Count -eq 2 -and (Test-Path $morceaux[1])) { $images += ,@($morceaux[0], $morceaux[1]) }
        }
    }
    if ($images.Count -gt 0) {
        $rel = 'darsan3a-rel-' + [Guid]::NewGuid().ToString('N')
        $parties = 'Content-Type: multipart/related; boundary="' + $rel + "`"`r`n`r`n" + '--' + $rel + "`r`n" + $corps
        foreach ($im in $images) {
            $ext = 'png'; if ($im[1] -like '*.gif') { $ext = 'gif' }      # gif : reçu animé
            $parties += '--' + $rel + "`r`nContent-Type: image/$ext; name=`"" + $im[0] + ".$ext`"`r`n" +
                        "Content-Transfer-Encoding: base64`r`nContent-ID: <" + $im[0] + ">`r`n" +
                        "Content-Disposition: inline; filename=`"" + $im[0] + ".$ext`"`r`n`r`n" +
                        (& $fichier $im[1]) + "`r`n"
        }
        $corps = $parties + '--' + $rel + "--`r`n"
    }
    # 3) bon de commande en pièce jointe (PDF, multipart/mixed)
    if ($env:DS_PJ -and (Test-Path $env:DS_PJ)) {
        $mix = 'darsan3a-mix-' + [Guid]::NewGuid().ToString('N')
        $corps = 'Content-Type: multipart/mixed; boundary="' + $mix + "`"`r`n`r`n" +
                 '--' + $mix + "`r`n" + $corps +
                 '--' + $mix + "`r`nContent-Type: application/pdf; name=`"" + $env:DS_PJ_NOM + "`"`r`n" +
                 "Content-Transfer-Encoding: base64`r`nContent-Disposition: attachment; filename=`"" + $env:DS_PJ_NOM + "`"`r`n`r`n" +
                 (& $fichier $env:DS_PJ) + "`r`n" +
                 '--' + $mix + "--`r`n"
    }
    $message = 'From: =?UTF-8?B?' + (& $b64 $env:DS_NOM) + '?= <' + $env:DS_DE + ">`r`n" +
               'Reply-To: <' + $env:DS_DE + ">`r`n" +
               'To: <' + $env:DS_A + ">`r`n" +
               'Subject: =?UTF-8?B?' + (& $b64 $env:DS_SUJET) + "?=`r`n" +
               'Date: ' + [DateTime]::UtcNow.ToString('ddd, dd MMM yyyy HH:mm:ss', [Globalization.CultureInfo]::InvariantCulture) + " +0000`r`n" +
               'Message-ID: <' + [Guid]::NewGuid().ToString('N') + '@' + $domaine + ">`r`n" +
               "MIME-Version: 1.0`r`n" + $corps + "."
    Commande $message '250'
    $ecrire.WriteLine('QUIT')
    $tcp.Close()
    Write-Output 'OK:'
} catch {
    Write-Output ('ERREUR:' + $_.Exception.GetBaseException().Message)
}
)PS";

QString echapper(const QString &s) { return s.toHtmlEscaped(); }
} // namespace

MailLivraison::MailLivraison(QObject *parent)
    : QObject(parent)
{
}

MailLivraison::~MailLivraison()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(1000);
    }
}

//  COMPTE GMAIL QUI ENVOIE LES E-MAILS AUX CLIENTS  (a remplir une seule fois)
//   1) Compte Google -> Securite -> activer la « Validation en deux etapes »
//   2) https://myaccount.google.com/apppasswords : creer un mot de passe
//      d'application (nom : Dar el San3aa) -> 16 lettres « abcd efgh ijkl mnop »
//   3) Mettre l'adresse Gmail et ces 16 lettres ci-dessous (PAS le mot de passe normal)
const QString MailLivraison::EXPEDITEUR = "darsan3aa@gmail.com";
const QString MailLivraison::NOM_EXPEDITEUR = "Dar el San3aa";
const QString MailLivraison::SERVEUR_SMTP = "smtp.gmail.com";
const int MailLivraison::PORT_SMTP = 465;      // si ce port est bloqué, l'envoi passe seul par 587

// Mot de passe d'application Gmail : lu dans cle_mail.txt (une ligne, à côté du .pro ou de
// l'exécutable). Il n'est JAMAIS écrit dans le code (le code peut partir sur GitHub, ce fichier non : .gitignore).
QString motDePasseMail()
{
    static QString mdp;
    if (!mdp.isEmpty()) return mdp;
    QDir dossier(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 5; ++i) {
        QFile f(dossier.filePath("cle_mail.txt"));
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            mdp = QString::fromUtf8(f.readAll()).trimmed();
            return mdp;
        }
        if (!dossier.cdUp()) break;
    }
    return QString();
}

bool MailLivraison::configure()
{
    return !EXPEDITEUR.trimmed().isEmpty() && !motDePasseMail().isEmpty();
}

QString MailLivraison::sujet(const Commande &c, bool modification)
{
    const QString date = QLocale(QLocale::French).toString(c.getDateLivraison(), "dddd d MMMM yyyy");
    if (modification)
        return QString("Dar el San3aa : votre commande %1 a été modifiée (livraison le %2)").arg(c.getId(), date);
    return QString("Dar el San3aa : votre commande %1 sera livrée le %2").arg(c.getId(), date);
}

QString MailLivraison::corpsHtml(const Commande &c, bool modification, const QStringList &changements)
{
    const QLocale fr(QLocale::French);
    const QDate date = c.getDateLivraison();
    const qint64 jours = QDate::currentDate().daysTo(date);
    QString quand = fr.toString(date, "dddd d MMMM yyyy");
    if (jours == 0) quand += " (aujourd'hui)";
    else if (jours == 1) quand += " (demain)";
    else if (jours > 1) quand += QString(" (dans %1 jours)").arg(jours);

    QString lignes;
    for (const LigneCommande &l : c.getLignes())
        lignes += QString("<tr><td style=\"padding:6px 10px;border-bottom:1px solid #EAE2D5\">%1</td>"
                          "<td style=\"padding:6px 10px;border-bottom:1px solid #EAE2D5;text-align:center\">%2</td>"
                          "<td style=\"padding:6px 10px;border-bottom:1px solid #EAE2D5;text-align:right\">%3 DT</td></tr>")
                      .arg(echapper(l.nom)).arg(l.quantite).arg(fr.toString(l.quantite * l.prix, 'f', 3));

    // en modification : la liste de ce qui a change (ancienne valeur -> nouvelle valeur)
    QString blocChangements;
    if (modification && !changements.isEmpty()) {
        blocChangements = "<div style=\"background:#FBEADB;border-left:4px solid #E2712B;padding:10px 14px;"
                          "border-radius:6px;margin:12px 0\"><b>Ce qui a changé :</b>"
                          "<ul style=\"margin:6px 0 0 0;padding-left:18px\">";
        for (const QString &ch : changements)
            blocChangements += "<li style=\"margin:3px 0\">" + echapper(ch) + "</li>";
        blocChangements += "</ul></div>";
    }

    return QString(
        "<div style=\"font-family:'DS Manrope','Segoe UI',Roboto,Arial,sans-serif;color:#16363A;max-width:560px\">"
        "<div style=\"background:#13878A;color:white;padding:16px 20px;border-radius:10px 10px 0 0\">"
        "<b style=\"font-size:20px\">Dar el San3aa</b><br>%10</div>"
        "<div style=\"border:1px solid #EAE2D5;border-top:none;padding:18px 20px;border-radius:0 0 10px 10px\">"
        "<p>Bonjour <b>%1</b>,</p>"
        "<p>%11 <b>%2</b> sera livrée le <b>%3</b>.</p>"
        "%12"
        "<p>Adresse : %4<br>Livreur : %5<br>N° de livraison : %6</p>"
        "<table style=\"border-collapse:collapse;width:100%\">"
        "<tr style=\"background:#F3EDE3\"><th style=\"padding:6px 10px;text-align:left\">Produit</th>"
        "<th style=\"padding:6px 10px\">Paquets</th><th style=\"padding:6px 10px;text-align:right\">Montant</th></tr>"
        "%7</table>"
        "<p style=\"font-size:16px\"><b>Net à payer : %8 DT TTC</b> (%9)</p>"
        "%13"
        "<p>Merci pour votre confiance !</p></div></div>")
        .arg(echapper(Client::contact(c.getIdClient(), c.getClient())), c.getId(), quand, echapper(c.getAdresse()), echapper(c.getLivreur()),
             c.getNumLivraison(), lignes, fr.toString(totalTtcCmd(c), 'f', 3), echapper(c.getPaiement()))
        .arg(modification ? "Votre commande a été modifiée" : "Votre commande arrive bientôt",
             modification ? "Votre commande a été modifiée. Voici le détail à jour : la commande"
                          : "Votre commande",
             blocChangements, blocSuivi(c));
}

// Nouveaux métiers : QR code de suivi (image jointe « cid:qrsuivi ») + bouton + bon de commande joint
QString MailLivraison::blocSuivi(const Commande &c)
{
    const QString lien = ServeurSuivi::instance().lien(c.getId());
    QString bloc = "<div style=\"background:#FAF6EF;border:1px solid #EAE2D5;border-radius:10px;padding:14px;"
                   "margin:14px 0;text-align:center\">"
                   "<b style=\"color:#13878A;font-size:16px\">Suivez votre commande</b><br>";
    if (!lien.isEmpty()) {
        bloc += "<img src=\"cid:qrsuivi\" width=\"200\" height=\"200\" alt=\"QR code de suivi\" "
                "style=\"margin:10px auto;display:block\">"
                "<span style=\"color:#4B6461;font-size:13px\">Scannez ce QR code avec votre téléphone, ou :</span><br>"
                "<a href=\"" + lien.toHtmlEscaped() + "\" style=\"display:inline-block;margin-top:10px;background:#13878A;"
                "color:#FFFDF8;text-decoration:none;padding:11px 22px;border-radius:8px;font-weight:bold\">"
                "Suivre ma commande</a><br>"
                "<span style=\"color:#4B6461;font-size:13px\">À la livraison, le livreur vous fait signer "
                "sur son téléphone.</span>";
    }
    bloc += "<p style=\"margin:12px 0 0;color:#16363A\"><span style=\"background:#0F6F74;color:#FFFDF8;border-radius:4px;"
            "padding:1px 6px;font-size:11px;font-weight:bold\">PDF</span> Votre <b>bon de commande</b> est joint à cet e-mail.<br>"
             "Merci de le <b>signer</b> : ouvrez « Suivre ma commande » et téléversez l'image de votre "
             "<b>cachet et signature</b>.</p></div>";
    return bloc;
}

void MailLivraison::envoyer(const Commande &c, bool modification, const QStringList &changements)
{
    const QString destinataire = Commande::emailClient(c.getIdClient());
    journalEnvoi(QString("E-mail : commande %1, client %2, EMAIL = \"%3\"").arg(c.getId(), c.getIdClient(), destinataire));
    static const QRegularExpression reMail("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$");
    if (!reMail.match(destinataire).hasMatch()) {
        emit erreur(QString("Le client %1 n'a pas d'adresse e-mail valide (table CLIENTS, colonne EMAIL : « %2 »).")
                        .arg(c.getClient(), destinataire));
        return;
    }
    if (m_process && m_process->state() != QProcess::NotRunning) {
        emit erreur("Un e-mail est déjà en cours d'envoi, réessayez dans quelques secondes.");
        return;
    }
    // reçu animé « Payé » / « À payer » : nouvelle commande, ou paiement modifié
    const DonneesRecu recu = donneesRecu(c);
    const bool aRegler = recu.paye() || recu.paiement == "À crédit" || recu.paiement == "En attente";
    const bool concerne = !modification || !changements.filter("Paiement").isEmpty();
    if (!aRegler || !concerne) {
        expedier(c, modification, changements, QString(), QString());
        return;
    }
    RecuAnime::preparer(this, recu, [this, c, modification, changements, recu](const QString &gif) {
        expedier(c, modification, changements, gif.isEmpty() ? QString() : RecuAnime::baliseHtml(recu, ServeurSuivi::instance().lienPaiement(c.getId())), gif);
    });
}

void MailLivraison::expedier(const Commande &c, bool modification, const QStringList &changements,
                             const QString &animation, const QString &gif)
{
    const QString destinataire = Commande::emailClient(c.getIdClient());
    if (m_process && m_process->state() != QProcess::NotRunning) {
        emit erreur("Un e-mail est déjà en cours d'envoi, réessayez dans quelques secondes.");
        return;
    }
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("DS_DE", EXPEDITEUR.trimmed());
    env.insert("DS_MDP", QString(motDePasseMail()).remove(' '));   // « abcd efgh ... » : Google ignore les espaces
    env.insert("DS_NOM", NOM_EXPEDITEUR);
    env.insert("DS_SERVEUR", SERVEUR_SMTP);
    env.insert("DS_PORT", QString::number(PORT_SMTP));
    env.insert("DS_A", destinataire);
    env.insert("DS_SUJET", sujet(c, modification));
    QString html = corpsHtml(c, modification, changements);
    const qsizetype debut = html.indexOf("<p>Bonjour ");
    if (!animation.isEmpty() && debut >= 0) {
        html.insert(debut, animation);
        env.insert("DS_IMAGES", "recu|" + QDir::toNativeSeparators(gif));
    }
    env.insert("DS_CORPS", html);
    env.insert("DS_TEXTE", QTextDocumentFragment::fromHtml(html).toPlainText()
                               + "\n\nSuivi de la commande : " + ServeurSuivi::instance().lien(c.getId()));   // version texte
    // nouveaux métiers : bon de commande en PDF (pièce jointe) + QR code de suivi (image dans l'e-mail)
    const QString pdf = genererBonDeCommandePdf(c);
    if (!pdf.isEmpty()) {
        env.insert("DS_PJ", QDir::toNativeSeparators(pdf));
        env.insert("DS_PJ_NOM", QString("bon_de_commande_%1.pdf").arg(c.getId()));
    }
    if (!ServeurSuivi::instance().lien(c.getId()).isEmpty()) {
        const QString qr = genererImageQr(c);
        if (!qr.isEmpty() && html.contains("cid:qrsuivi")) env.insert("DS_QR", QDir::toNativeSeparators(qr));
    }

    m_process = new QProcess(this);
    m_process->setProcessEnvironment(env);
    const QString client = c.getClient();
    connect(m_process, &QProcess::finished, this, [this, client, destinataire] {
        const QString sortie = QString::fromUtf8(m_process->readAllStandardOutput());
        journalEnvoi("E-mail : PowerShell -> " + sortie.simplified() + " " + QString::fromUtf8(m_process->readAllStandardError()).simplified());
        m_process->deleteLater();
        m_process = nullptr;
        if (sortie.contains("OK:")) {
            emit envoye(client, destinataire);
            return;
        }
        QString message = sortie.section("ERREUR:", 1).trimmed();
        if (message.isEmpty()) message = "L'envoi a été interrompu.";
        if (message.contains("5.7.") || message.contains("authentic", Qt::CaseInsensitive))
            message += "\n\nVérifiez MailLivraison::EXPEDITEUR (commande.cpp) et le fichier cle_mail.txt (à côté du projet) : "
                       "il doit contenir un mot de passe d'application Google, pas le mot de passe normal.";
        emit erreur(QString("L'e-mail pour %1 (%2) n'a pas pu être envoyé :\n%3").arg(client, destinataire, message));
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            emit erreur(QStringLiteral("Impossible de lancer PowerShell."));
            m_process->deleteLater();
            m_process = nullptr;
        }
    });

    const QString script = QString::fromUtf8(SCRIPT_MAIL);
    const QByteArray utf16(reinterpret_cast<const char *>(script.utf16()), script.size() * 2);
    m_process->start("powershell.exe", {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass",
                                        "-EncodedCommand", QString::fromLatin1(utf16.toBase64())});
    QTimer::singleShot(40000, m_process, [p = m_process] {
        if (p->state() != QProcess::NotRunning) p->kill();
    });
}

// E-mail libre (devis, facture) : même script SMTP que l'e-mail de livraison
void MailLivraison::envoyerMessage(QObject *parent, const QString &destinataire, const QString &sujetMail,
                                   const QString &html, const QString &pieceJointe, const QString &nomPieceJointe,
                                   const QStringList &imagesInline,
                                   const std::function<void(bool, const QString &)> &fini)
{
    static const QRegularExpression reMail("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$");
    if (!reMail.match(destinataire.trimmed()).hasMatch()) {
        if (fini) fini(false, QString("Adresse e-mail invalide : « %1 ».").arg(destinataire));
        return;
    }
    if (!configure()) {
        if (fini) fini(false, "Le compte Gmail d'envoi n'est pas rempli (MailLivraison::EXPEDITEUR et cle_mail.txt).");
        return;
    }
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("DS_DE", EXPEDITEUR.trimmed());
    env.insert("DS_MDP", QString(motDePasseMail()).remove(' '));
    env.insert("DS_NOM", NOM_EXPEDITEUR);
    env.insert("DS_SERVEUR", SERVEUR_SMTP);
    env.insert("DS_PORT", QString::number(PORT_SMTP));
    env.insert("DS_A", destinataire.trimmed());
    env.insert("DS_SUJET", sujetMail);
    env.insert("DS_CORPS", html);
    env.insert("DS_TEXTE", QTextDocumentFragment::fromHtml(html).toPlainText());
    if (!pieceJointe.isEmpty() && QFile::exists(pieceJointe)) {
        env.insert("DS_PJ", QDir::toNativeSeparators(pieceJointe));
        env.insert("DS_PJ_NOM", nomPieceJointe.isEmpty() ? QFileInfo(pieceJointe).fileName() : nomPieceJointe);
    }
    QStringList images;                          // « cid|chemin » : icônes dessinées dans le thème de l'application
    for (const QString &im : imagesInline) {
        const QString chemin = im.section('|', 1);
        // seulement les icônes affichées dans CET e-mail : les autres apparaîtraient en pièces jointes (Gmail)
        if (QFile::exists(chemin) && html.contains("cid:" + im.section('|', 0, 0) + "\""))
            images << im.section('|', 0, 0) + "|" + QDir::toNativeSeparators(chemin);
    }
    if (!images.isEmpty()) env.insert("DS_IMAGES", images.join(';'));
    auto *process = new QProcess(parent);
    process->setProcessEnvironment(env);
    connect(process, &QProcess::finished, process, [process, destinataire, fini] {
        const QString sortie = QString::fromUtf8(process->readAllStandardOutput());
        journalEnvoi("E-mail (" + destinataire + ") : PowerShell -> " + sortie.simplified());
        process->deleteLater();
        if (sortie.contains("OK:")) {
            if (fini) fini(true, QString());
            return;
        }
        QString message = sortie.section("ERREUR:", 1).trimmed();
        if (message.isEmpty()) message = "L'envoi a été interrompu.";
        if (fini) fini(false, message);
    });
    connect(process, &QProcess::errorOccurred, process, [process, fini](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart) return;
        process->deleteLater();
        if (fini) fini(false, QStringLiteral("Impossible de lancer PowerShell."));
    });
    const QString script = QString::fromUtf8(SCRIPT_MAIL);
    const QByteArray utf16(reinterpret_cast<const char *>(script.utf16()), script.size() * 2);
    process->start("powershell.exe", {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass",
                                      "-EncodedCommand", QString::fromLatin1(utf16.toBase64())});
    QTimer::singleShot(40000, process, [process] {
        if (process->state() != QProcess::NotRunning) process->kill();
    });
}

//  Métier 6 : SMS au client (Tunisie SMS - API Rest JSON)
// ==================== A REMPLIR (compte MyStudents Tunisie SMS) ====================
//  CLÉ    : fichier cle_sms.txt (une ligne) dans le dossier du projet ou de l'exécutable,
//           avec la clé de « API Rest JSON ». Ce fichier n'est PAS envoyé sur GitHub (.gitignore).
//  SENDER  : l'expéditeur (entête du SMS) autorisé sur votre compte MyStudents
const QString SmsCommande::URL_API = "https://mystudents.tunisiesms.tn/api/sms";
const QString SmsCommande::SENDER  = "TunSMS Test";   // seul expéditeur autorisé ; mettre "DarSan3aa" quand Tunisie SMS l'aura validé

SmsCommande::SmsCommande(QObject *parent)
    : QObject(parent), m_reseau(new QNetworkAccessManager(this))
{
}

// Clé d'autorisation lue dans cle_sms.txt : on cherche à côté de l'exécutable puis dans les
// dossiers parents (le dossier build/... de Qt Creator est dans le dossier du projet)
QString SmsCommande::cleApi()
{
    static QString cle;
    if (!cle.isEmpty()) return cle;
    QDir dossier(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 5; ++i) {
        QFile f(dossier.filePath("cle_sms.txt"));
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            cle = QString::fromUtf8(f.readAll()).trimmed();
            return cle;
        }
        if (!dossier.cdUp()) break;
    }
    return QString();
}

bool SmsCommande::configure()
{
    return !cleApi().isEmpty() && !SENDER.trimmed().isEmpty();
}

// Numéro tunisien au format international sans « + » : 8 chiffres -> 216 + numéro
QString SmsCommande::numeroInternational(const QString &tel)
{
    QString n = tel;
    n.remove(QRegularExpression("[^0-9]"));
    if (n.startsWith("00")) n = n.mid(2);
    if (n.size() == 8) n = "216" + n;
    return (n.size() == 11 && n.startsWith("216")) ? n : QString();
}

QString SmsCommande::messageStatut(int status)
{
    switch (status) {
    case 200: return "Data OK";
    case 400: return "Absence de la clé (fichier cle_sms.txt vide ou absent)";
    case 401: return "Clé non autorisée (vérifiez le fichier cle_sms.txt)";
    case 402: return "Crédit SMS insuffisant";
    case 420: return "Quota journalier dépassé";
    case 430: return "Contenu manquant";
    case 431: return "Destination manquante";
    case 440: return "Contenu trop long";
    case 441: return "Destination non autorisée";
    case 442: return QString("Expéditeur « %1 » non autorisé par Tunisie SMS.\n"
                             "Mettez un expéditeur de la page « Personnaliser Expéditeur » "
                             "(compte MyStudents : « TunSMS Test ») dans SmsCommande::SENDER.").arg(SENDER);
    case 500: return "Erreur interne du serveur Tunisie SMS";
    default:  return QString("Code %1").arg(status);
    }
}

// Texte court (un seul SMS, sans accents pour rester en 160 caractères)
QString SmsCommande::texte(const Commande &c, const QString &evenement)
{
    const QString total = QString::number(totalTtcCmd(c), 'f', 3);   // suivi de « DT TTC » dans les phrases
    const QString date = c.getDateLivraison().isValid() ? c.getDateLivraison().toString("dd/MM/yyyy") : QString("bientot");
    QString t;
    if (evenement == "En cours")
        t = QString("votre commande %1 est en route%2. Livraison prevue le %3.")
                .arg(c.getId(), c.getLivreur().isEmpty() ? QString() : " avec " + c.getLivreur(), date);
    else if (evenement == "Livrée")
        t = QString("votre commande %1 a ete livree. Merci pour votre confiance !").arg(c.getId());
    else if (evenement == "Annulée")
        t = QString("votre commande %1 a ete annulee. Contactez-nous pour toute question.").arg(c.getId());
    else if (evenement == "modification")
        t = QString("votre commande %1 a ete modifiee : total %2 DT TTC, livraison prevue le %3.").arg(c.getId(), total, date);
    else
        t = QString("votre commande %1 est enregistree : total %2 DT TTC, livraison prevue le %3.").arg(c.getId(), total, date);
    return "Dar el San3aa : " + t;
}

void SmsCommande::envoyer(const Commande &c, const QString &evenement)
{
    journalEnvoi(QString("SMS : commande %1 (%2)").arg(c.getId(), evenement));
    envoyerTexte(c.getIdClient(), c.getClient(), texte(c, evenement), evenement);
}

void SmsCommande::envoyerTexte(const QString &idClient, const QString &nomClient, const QString &texteSms,
                               const QString &evenement)
{
    // SMS actifs : chaque SMS utilise le solde Tunisie SMS ; mettre false pour les couper
    static const bool SMS_ACTIFS = true;
    if (!SMS_ACTIFS) {
        journalEnvoi(QString("SMS coupé (pas envoyé) : %1, client %2").arg(evenement, idClient));
        return;
    }
    const QString tel = Commande::telephoneClient(idClient);
    const QString mobile = numeroInternational(tel);
    journalEnvoi(QString("SMS : %1, client %2, TEL = \"%3\"").arg(evenement, idClient, tel));
    if (!configure()) {
        emit erreur(QString("Le client %1 n'a pas été prévenu par SMS : la clé (fichier cle_sms.txt) ou SENDER manque "
                            "(partie SMS de commande.cpp).").arg(nomClient));
        return;
    }
    if (mobile.isEmpty()) {
        emit erreur(QString("Le client %1 n'a pas de numéro de mobile valide (table CLIENTS, colonne TEL : « %2 »).")
                        .arg(nomClient, tel));
        return;
    }

    QJsonObject message{{"mobile", mobile}, {"sms", texteSms}};
    QJsonObject corps{{"type", "55"}, {"sender", SENDER.trimmed()}, {"sms", QJsonArray{message}}};

    QNetworkRequest requete{QUrl(URL_API)};
    requete.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    requete.setRawHeader("Authorization", "Bearer " + cleApi().toUtf8());
    requete.setTransferTimeout(15000);

    poster(requete, QJsonDocument(corps).toJson(QJsonDocument::Compact), nomClient, mobile, 1);
}

// Envoie la requête ; si le réseau n'a pas répondu (DNS lent du routeur « Host ... not found »,
// connexion coupée, délai dépassé), on réessaie automatiquement jusqu'à 3 fois avant d'afficher l'erreur.
void SmsCommande::poster(const QNetworkRequest &requete, const QByteArray &json, const QString &client,
                         const QString &mobile, int essai)
{
    static const int MAX_ESSAIS = 3;
    QNetworkReply *reponse = m_reseau->post(requete, json);
    connect(reponse, &QNetworkReply::finished, this, [this, reponse, requete, json, client, mobile, essai] {
        reponse->deleteLater();
        const QNetworkReply::NetworkError err = reponse->error();
        const bool reseauIndisponible = err == QNetworkReply::HostNotFoundError
                                        || err == QNetworkReply::TemporaryNetworkFailureError
                                        || err == QNetworkReply::NetworkSessionFailedError
                                        || err == QNetworkReply::TimeoutError
                                        || err == QNetworkReply::OperationCanceledError
                                        || err == QNetworkReply::ConnectionRefusedError
                                        || err == QNetworkReply::RemoteHostClosedError
                                        || err == QNetworkReply::UnknownNetworkError;
        if (reseauIndisponible && essai < MAX_ESSAIS) {
            journalEnvoi(QString("SMS : essai %1 échoué (%2), nouvel essai dans 2 s").arg(essai).arg(reponse->errorString()));
            QTimer::singleShot(2000 * essai, this, [this, requete, json, client, mobile, essai] {
                poster(requete, json, client, mobile, essai + 1);
            });
            return;
        }
        if (reseauIndisponible) {
            emit erreur(QString("Le SMS pour %1 (%2) n'a pas pu être envoyé :\n"
                                "le serveur Tunisie SMS est injoignable (%3 essais).\n"
                                "Vérifiez la connexion Internet du PC, puis renvoyez le SMS.")
                            .arg(client, mobile).arg(MAX_ESSAIS));
            return;
        }
        const QByteArray brut = reponse->readAll();
        const int http = reponse->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        journalEnvoi(QString("SMS : HTTP %1 -> %2").arg(http).arg(QString::fromUtf8(brut).simplified()));

        // réponse attendue : [{"mobile":"...","status":200,"message_id":...}]
        int status = 0;
        const QJsonDocument doc = QJsonDocument::fromJson(brut);
        if (doc.isArray() && !doc.array().isEmpty())
            status = doc.array().first().toObject().value("status").toVariant().toInt();
        else if (doc.isObject())
            status = doc.object().value("status").toVariant().toInt();
        if (status == 0 && http >= 400)
            status = http;

        if (status == 200) {
            emit envoye(client, mobile);
            return;
        }
        QString detail = status ? messageStatut(status) : reponse->errorString();
        emit erreur(QString("Le SMS pour %1 (%2) n'a pas pu être envoyé :\n%3").arg(client, mobile, detail));
    });
}

namespace {

//  PARTIE 3 : centre de notifications (cloche)

const int MAX_NOTIFICATIONS = 80;

QString montant(double v) { return QLocale(QLocale::French).toString(v, 'f', 3); }

QJsonObject versJson(const NotificationApp &n)
{
    return {{"cle", n.cle}, {"categorie", n.categorie}, {"titre", n.titre}, {"message", n.message},
            {"module", n.module}, {"cible", n.cible}, {"date", n.date.toString(Qt::ISODate)},
            {"situation", n.situation}, {"vue", n.vue}};
}

NotificationApp depuisJson(const QJsonObject &o)
{
    NotificationApp n;
    n.cle = o.value("cle").toString();
    n.categorie = o.value("categorie").toString();
    n.titre = o.value("titre").toString();
    n.message = o.value("message").toString();
    n.module = o.value("module").toString();
    n.cible = o.value("cible").toString();
    n.date = QDateTime::fromString(o.value("date").toString(), Qt::ISODate);
    n.situation = o.value("situation").toBool();
    n.vue = o.value("vue").toBool();
    return n;
}

NotificationApp creer(const QString &cle, const QString &categorie, const QString &titre, const QString &message,
                      const QString &module, const QString &cible, bool situation)
{
    NotificationApp n;
    n.cle = cle;
    n.categorie = categorie;
    n.titre = titre;
    n.message = message;
    n.module = module;
    n.cible = cible;
    n.date = QDateTime::currentDateTime();
    n.situation = situation;
    return n;
}
} // namespace

//  METIER 6 : CENTRE DE NOTIFICATIONS DE L'APPLICATION (cloche en haut à droite)
//  Chaque minute (et juste après chaque opération), verifier() relit la base et compare
//  avec la lecture précédente (instantané gardé dans notifications.json) :
//    - événements : nouvelle commande, changement de statut, nouveau client / fournisseur /
//      produit / équipement / employé, livraison d'un fournisseur (le stock augmente) ;
//    - situations : retard de livraison, livraison aujourd'hui / demain, commande à expédier,
//      paiement en attente, rupture ou stock faible, équipement en panne, maintenance proche,
//      article très demandé (-> lancer la production).
//  Le badge compte les notifications pas encore vues ; il disparaît quand on ferme la liste.
CentreNotifications::CentreNotifications(QObject *parent)
    : QObject(parent)
{
    charger();
}

QString CentreNotifications::chemin() const
{
    const QString dossier = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(dossier);
    return dossier + "/notifications.json";
}

void CentreNotifications::charger()
{
    QFile f(chemin());
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject racine = QJsonDocument::fromJson(f.readAll()).object();
    const bool ancienneVersion = racine.value("version").toInt() < 2;
    for (const QJsonValue &v : racine.value("notifications").toArray())
        m_liste.append(depuisJson(v.toObject()));
    if (!ancienneVersion)          // version 1 : « Tout effacer » cachait les alertes, on les fait revenir
        for (const QJsonValue &v : racine.value("retirees").toArray())
            m_retirees.insert(v.toString());
    const QJsonObject inst = racine.value("instantane").toObject();
    for (auto it = inst.begin(); it != inst.end(); ++it)
        m_instantane.insert(it.key(), it.value().toString());
}

void CentreNotifications::sauver()
{
    QJsonArray liste, retirees;
    for (const NotificationApp &n : m_liste) liste.append(versJson(n));
    for (const QString &c : m_retirees) retirees.append(c);
    QJsonObject inst;
    for (auto it = m_instantane.begin(); it != m_instantane.end(); ++it) inst.insert(it.key(), it.value());

    const QByteArray contenu = QJsonDocument(QJsonObject{{"version", 2}, {"notifications", liste}, {"retirees", retirees},
                                                         {"instantane", inst}}).toJson(QJsonDocument::Compact);
    if (contenu == m_dernierFichier) return;             // rien de nouveau : le fichier n'est pas réécrit
    QFile f(chemin());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    f.write(contenu);
    m_dernierFichier = contenu;
}

void CentreNotifications::verifier()
{
    QList<NotificationApp> nouvelles;
    QSet<QString> situations;                // situations vraies maintenant
    QHash<QString, QString> inst;            // nouvel instantané
    const QDate aujourdhui = QDate::currentDate();

    // événement : seulement si la table avait déjà été lue (sinon tout serait « nouveau »)
    auto evenement = [&](const QString &table, const NotificationApp &n) {
        if (!m_instantane.contains("table:" + table)) return;
        if (std::any_of(m_liste.begin(), m_liste.end(), [&](const NotificationApp &x) { return x.cle == n.cle; }))
            return;
        nouvelles.append(n);
    };
    // situation : ajoutée une fois, tant que l'utilisateur ne l'a pas retirée
    auto situation = [&](const NotificationApp &n) {
        situations.insert(n.cle);
        if (m_retirees.contains(n.cle)) return;
        if (std::any_of(m_liste.begin(), m_liste.end(), [&](const NotificationApp &x) { return x.cle == n.cle; }))
            return;
        nouvelles.append(n);
    };

    QSqlQuery q;

    // ---------------- COMMANDES ----------------
    if (q.exec("SELECT ID, NVL((SELECT CL.NOM FROM CLIENTS CL WHERE CL.ID = COMMANDE.ID_CLIENT), CLIENT) AS CLIENT, STATUT, MONTANT, STATUT_LIVRAISON, PAIEMENT, DATE_COMMANDE, DATE_LIVRAISON "
               "FROM COMMANDE WHERE ID LIKE 'CMD-%'")) {
        inst.insert("table:cmd", "1");
        while (q.next()) {
            const QString id = q.value(0).toString(), client = q.value(1).toString();
            const QString statut = q.value(2).toString(), paiement = q.value(5).toString();
            const QDate dateCmd = q.value(6).toDate(), dateLiv = q.value(7).toDate();
            const QString avant = m_instantane.value("cmd:" + id);
            inst.insert("cmd:" + id, statut);
            if (avant.isEmpty())
                evenement("cmd", creer("cmd-nouvelle-" + id, "commande", "Nouvelle commande " + id,
                                       QString("%1 · %2 DT").arg(client, montant(q.value(3).toDouble())),
                                       "commandes", id, false));
            else if (avant != statut)
                evenement("cmd", creer("cmd-statut-" + id + "-" + statut, "commande",
                                       QString("Commande %1 : %2").arg(id, statut.toLower()),
                                       QString("%1 · avant : %2").arg(client, avant), "commandes", id, false));

            // situations à suivre (mêmes règles que la cloche des commandes)
            if (statut == "Annulée") continue;
            if (statut == "Livrée") {
                if (paiement == "En attente")
                    situation(creer("cmd-impaye-" + id, "commande", "Paiement en attente : " + id,
                                    client + " · livrée mais pas encore payée", "commandes", id, true));
            } else if (dateLiv.isValid() && dateLiv < aujourdhui) {
                const qint64 j = dateLiv.daysTo(aujourdhui);
                situation(creer("cmd-retard-" + id, "alerte", "Livraison en retard : " + id,
                                QString("%1 · %2 jour%3 de retard").arg(client).arg(j).arg(j > 1 ? "s" : ""),
                                "commandes", id, true));
            } else if (dateLiv == aujourdhui) {
                situation(creer("cmd-aujourdhui-" + id + "-" + aujourdhui.toString("yyyyMMdd"), "commande",
                                "À livrer aujourd'hui : " + id, client + " · " + statut, "commandes", id, true));
            } else if (dateLiv == aujourdhui.addDays(1)) {
                situation(creer("cmd-demain-" + id + "-" + dateLiv.toString("yyyyMMdd"), "commande",
                                "Livraison demain : " + id, client + " · " + statut, "commandes", id, true));
            } else if (statut == "Préparation" && dateCmd.isValid() && dateCmd.daysTo(aujourdhui) >= 3) {
                situation(creer("cmd-expedier-" + id, "commande", "À expédier : " + id,
                                QString("%1 · en préparation depuis %2 jours").arg(client).arg(dateCmd.daysTo(aujourdhui)),
                                "commandes", id, true));
            }
        }
    }

    // ---------------- CLIENTS ----------------
    if (q.exec("SELECT ID, NOM, VILLE FROM CLIENTS")) {
        inst.insert("table:cli", "1");
        while (q.next()) {
            const QString id = q.value(0).toString();
            inst.insert("cli:" + id, "1");
            if (!m_instantane.contains("cli:" + id))
                evenement("cli", creer("cli-nouveau-" + id, "client", "Nouveau client : " + q.value(1).toString(),
                                       q.value(2).toString().isEmpty() ? id : id + " · " + q.value(2).toString(),
                                       "clients", id, false));
        }
    }

    // ---------------- FOURNISSEURS ----------------
    if (q.exec("SELECT ID_FOURNISSEUR, NOM, TYPE_FOURNISSEUR, PAYS FROM FOURNISSEUR")) {
        inst.insert("table:frn", "1");
        while (q.next()) {
            const QString id = q.value(0).toString();
            inst.insert("frn:" + id, "1");
            if (!m_instantane.contains("frn:" + id))
                evenement("frn", creer("frn-nouveau-" + id, "fournisseur", "Nouveau fournisseur : " + q.value(1).toString(),
                                       q.value(2).toString() + " · " + q.value(3).toString(), "fournisseurs", id, false));
        }
    }

    // ---------------- PRODUITS + STOCK + LIVRAISONS FOURNISSEUR ----------------
    if (q.exec("SELECT p.ID_PRODUIT, p.NOM, p.QUANTITE, f.NOM FROM PRODUIT p "
               "LEFT JOIN FOURNISSEUR f ON f.ID_FOURNISSEUR = p.ID_FOURNISSEUR")) {
        inst.insert("table:prd", "1");
        while (q.next()) {
            const QString id = q.value(0).toString(), nom = q.value(1).toString();
            const int stock = q.value(2).toInt();
            const QString fournisseur = q.value(3).toString();
            const QString avant = m_instantane.value("prd:" + id);
            inst.insert("prd:" + id, QString::number(stock));
            if (avant.isEmpty()) {
                evenement("prd", creer("prd-nouveau-" + id, "produit", "Nouveau produit : " + nom,
                                       QString("%1 paquet(s) en stock").arg(stock), "produits", id, false));
            } else if (stock > avant.toInt()) {
                const int recu = stock - avant.toInt();
                evenement("prd", creer(QString("prd-livraison-%1-%2").arg(id).arg(stock), "livraison",
                                       fournisseur.isEmpty() ? QString("Réapprovisionnement : %1").arg(nom)
                                                             : QString("Livraison de %1").arg(fournisseur),
                                       QString("%1 paquet(s) de %2 reçu(s) · stock : %3").arg(recu).arg(nom).arg(stock),
                                       "produits", id, false));
            }
            if (stock <= 0)
                situation(creer("stock-rupture-" + id, "alerte", "Rupture de stock : " + nom,
                                fournisseur.isEmpty() ? QString("Plus aucun paquet en stock")
                                                      : QString("Plus aucun paquet · fournisseur : %1").arg(fournisseur),
                                "produits", id, true));
            else if (stock <= SEUIL_STOCK_FAIBLE)
                situation(creer("stock-faible-" + id, "stock", "Stock presque épuisé : " + nom,
                                QString("Plus que %1 paquet(s)").arg(stock), "produits", id, true));
        }
    }

    // ---------------- ARTICLES TRÈS DEMANDÉS -> production ----------------
    QSqlQuery v;
    v.prepare("SELECT c.ID_PRODUIT, p.NOM, SUM(c.QUANTITE), p.QUANTITE FROM CONTENIR c "
              "JOIN COMMANDE m ON m.ID = c.ID_COMMANDE JOIN PRODUIT p ON p.ID_PRODUIT = c.ID_PRODUIT "
              "WHERE m.STATUT <> ? AND m.DATE_COMMANDE >= TRUNC(SYSDATE) - 30 "
              "GROUP BY c.ID_PRODUIT, p.NOM, p.QUANTITE HAVING SUM(c.QUANTITE) >= ?");
    v.addBindValue(QStringLiteral("Annulée"));
    v.addBindValue(SEUIL_TRES_DEMANDE);
    if (v.exec()) {
        while (v.next()) {
            const QString id = v.value(0).toString();
            situation(creer("vente-" + id + "-" + aujourdhui.toString("yyyyMM"), "vente",
                            "Article très demandé : " + v.value(1).toString(),
                            QString("%1 paquets vendus en 30 jours · stock : %2 · lancer la production")
                                .arg(v.value(2).toInt()).arg(v.value(3).toInt()),
                            "production", id, true));
        }
    }

    // ---------------- PRÉVISION DE RUPTURE (nouveaux métiers) ----------------
    // au rythme des 30 derniers jours, le stock ne tiendra plus que quelques jours
    for (const PrevisionStock &pr : Commande::previsionsStock(30)) {
        if (pr.joursRestants < 0 || pr.stock <= SEUIL_STOCK_FAIBLE || pr.joursRestants > SEUIL_JOURS_RUPTURE) continue;
        situation(creer(QString("prevision-%1-%2").arg(pr.idProduit).arg(pr.dateRupture.toString("yyyyMMdd")), "stock",
                        QString("Rupture prévue dans %1 jour%2 : %3").arg(pr.joursRestants)
                            .arg(pr.joursRestants > 1 ? "s" : "").arg(pr.nom),
                        QString("%1 paquets en stock · %2 paquet(s)/jour · commander %3 paquet(s) au fournisseur")
                            .arg(pr.stock).arg(QLocale(QLocale::French).toString(pr.parJour, 'f', 1)).arg(pr.aCommander),
                        "produits", QString::number(pr.idProduit), true));
    }

    // ---------------- ÉQUIPEMENTS ----------------
    if (q.exec("SELECT ID_EQUIPEMENT, NOM, ETAT, DATE_DERNIERE_MAINTENANCE, FREQUENCE_MAINTENANCE FROM EQUIPEMENT")) {
        inst.insert("table:eq", "1");
        while (q.next()) {
            const QString id = q.value(0).toString(), nom = q.value(1).toString(), etat = q.value(2).toString();
            inst.insert("eq:" + id, etat);
            if (!m_instantane.contains("eq:" + id))
                evenement("eq", creer("eq-nouveau-" + id, "equipement", "Nouvel équipement : " + nom,
                                      "État : " + etat, "equipements", id, false));
            if (etat == "En panne")
                situation(creer("eq-panne-" + id, "alerte", "Équipement en panne : " + nom,
                                "À réparer : la production peut être ralentie", "equipements", id, true));
            const QDate derniere = q.value(3).toDate();
            if (derniere.isValid() && etat != "En maintenance") {
                const QDate prochaine = derniere.addDays(q.value(4).toInt());
                const qint64 j = aujourdhui.daysTo(prochaine);
                if (j <= 7)
                    situation(creer("eq-maint-" + id + "-" + prochaine.toString("yyyyMMdd"), "equipement",
                                    (j < 0 ? "Maintenance en retard : " : "Maintenance bientôt : ") + nom,
                                    j < 0 ? QString("Prévue le %1 (%2 jour(s) de retard)").arg(prochaine.toString("dd/MM")).arg(-j)
                                          : j == 0 ? QString("Prévue aujourd'hui")
                                                   : QString("Prévue le %1 (dans %2 jour(s))").arg(prochaine.toString("dd/MM")).arg(j),
                                    "equipements", id, true));
            }
        }
    }

    // ---------------- DEMANDES D'ENTRETIEN (un employé signale une machine) ----------------
#ifdef AVEC_EQUIPEMENT
    for (const DemandeEntretien &d : DemandeEntretien::lister()) {
        if (d.statut != "En attente") continue;
        const QString id = QString::number(d.idEquipement);
        situation(creer("eq-demande-" + id + "-" + d.dateDemande.toString("yyyyMMddHHmm"), d.urgente ? "alerte" : "equipement",
                        (d.urgente ? "Demande d'entretien urgente : " : "Demande d'entretien : ") + d.machine,
                        (d.demandeur.isEmpty() ? QString() : d.demandeur + " : ") + d.description
                            + " · cliquer pour accepter (l'IA choisit le créneau et le technicien)",
                        "entretiens", id, true));
    }
#endif

    // ---------------- EMPLOYÉS ----------------
    if (q.exec("SELECT ID_EMPLOYE, PRENOM, NOM, POSTE FROM EMPLOYE")) {
        inst.insert("table:emp", "1");
        while (q.next()) {
            const QString id = q.value(0).toString();
            inst.insert("emp:" + id, "1");
            if (!m_instantane.contains("emp:" + id))
                evenement("emp", creer("emp-nouveau-" + id, "employe",
                                       QString("Nouvel employé : %1 %2").arg(q.value(1).toString(), q.value(2).toString()),
                                       "Poste : " + q.value(3).toString(), "employes", id, false));
        }
    }

    if (inst.isEmpty()) return;              // base inaccessible : on ne touche à rien

    // une table illisible cette fois-ci : on garde son ancien état
    for (auto it = m_instantane.begin(); it != m_instantane.end(); ++it) {
        const QString table = it.key().section(':', 0, 0);
        static const QHash<QString, QString> tables = {{"cmd", "table:cmd"}, {"cli", "table:cli"}, {"frn", "table:frn"},
                                                       {"prd", "table:prd"}, {"eq", "table:eq"}, {"emp", "table:emp"}};
        const QString marque = it.key().startsWith("table:") ? it.key() : tables.value(table);
        if (!marque.isEmpty() && !inst.contains(marque) && !inst.contains(it.key()))
            inst.insert(it.key(), it.value());
    }

    // situations réglées : elles disparaissent, et pourront revenir plus tard
    bool change = !nouvelles.isEmpty();
    const auto avantTaille = m_liste.size();
    m_liste.erase(std::remove_if(m_liste.begin(), m_liste.end(),
                                 [&](const NotificationApp &n) { return n.situation && !situations.contains(n.cle); }),
                  m_liste.end());
    change = change || m_liste.size() != avantTaille;
    for (auto it = m_retirees.begin(); it != m_retirees.end();)
        it = situations.contains(*it) ? std::next(it) : m_retirees.erase(it);

    for (const NotificationApp &n : std::as_const(nouvelles)) m_liste.prepend(n);
    while (m_liste.size() > MAX_NOTIFICATIONS) m_liste.removeLast();
    m_instantane = inst;
    sauver();

    if (change) emit changee();
    if (!nouvelles.isEmpty()) emit this->nouvelles(nouvelles);
}

void CentreNotifications::retirer(const QString &cle)
{
    for (int i = 0; i < m_liste.size(); ++i) {
        if (m_liste[i].cle != cle) continue;
        if (m_liste[i].situation) m_retirees.insert(cle);
        m_liste.removeAt(i);
        sauver();
        emit changee();
        return;
    }
}

void CentreNotifications::ajouter(const NotificationApp &notification)
{
    NotificationApp n = notification;
    if (!n.date.isValid()) n.date = QDateTime::currentDateTime();
    m_liste.prepend(n);
    while (m_liste.size() > MAX_NOTIFICATIONS) m_liste.removeLast();
    sauver();
    emit changee();
    emit nouvelles({n});
}

void CentreNotifications::style(const QString &categorie, QString &fond, QString &couleur, QString &icone)
{
    struct S { const char *fond, *couleur, *icone; };
    static const QHash<QString, S> styles = {
        {"commande",    {"#E4EFEA", "#13878A", ":/icons/t_commandes.png"}},
        {"client",      {"#E4EFEA", "#1DA19F", ":/icons/t_clients.png"}},
        {"produit",     {"#E4EFEA", "#1DA19F", ":/icons/t_produits.png"}},
        {"fournisseur", {"#F6EACB", "#C2861E", ":/icons/t_fournisseurs.png"}},
        {"livraison",   {"#E2EEE4", "#3F7A58", ":/images/ic_truck.png"}},
        {"stock",       {"#FBEADB", "#E2712B", ":/icons/e_box.png"}},
        {"alerte",      {"#F6E1DA", "#B4432F", ":/icons/c_warning.png"}},
        {"equipement",  {"#E4EFEA", "#1DA19F", ":/icons/t_equipements.png"}},
        {"vente",       {"#FBEADB", "#E2712B", ":/icons/e_trend.png"}},
        {"production",  {"#E2EEE4", "#3F7A58", ":/icons/t_employes.png"}},
        {"employe",     {"#E4EFEA", "#1DA19F", ":/icons/t_employes.png"}},
    };
    const S s = styles.value(categorie, S{"#E4EFEA", "#1DA19F", ":/icons/notification.png"});
    fond = s.fond;
    couleur = s.couleur;
    icone = s.icone;
}

QString CentreNotifications::depuis(const QDateTime &date)
{
    const qint64 s = date.secsTo(QDateTime::currentDateTime());
    if (s < 60) return QStringLiteral("à l'instant");
    if (s < 3600) return QString("il y a %1 min").arg(s / 60);
    const qint64 jours = date.date().daysTo(QDate::currentDate());
    if (jours == 0) return QString("il y a %1 h").arg(s / 3600);
    if (jours == 1) return QStringLiteral("hier");
    if (jours < 7) return QString("il y a %1 jours").arg(jours);
    return date.toString("dd/MM");
}

int CentreNotifications::nombreNonVues() const
{
    return int(std::count_if(m_liste.begin(), m_liste.end(), [](const NotificationApp &n) {
        return !n.vue && Droits::notification(n.module, n.cible); }));
}

void CentreNotifications::toutMarquerVu()
{
    bool change = false;
    for (NotificationApp &n : m_liste)
        if (!n.vue && Droits::notification(n.module, n.cible)) { n.vue = true; change = true; }
    if (!change) return;
    sauver();
    emit changee();
}

namespace {

// IMAGE peut contenir un chemin complet ou juste un nom de fichier des ressources ("tile_robe.png")
QString cheminImageCmd(const QString &image)
{
    if (image.isEmpty() || QFile::exists(image))
        return image;
    const QString ressource = ":/icons/" + image;
    return QFile::exists(ressource) ? ressource : image;
}
} // namespace

// Photo carrée aux coins arrondis (image du produit, comme dans le module Produits)
QPixmap vignetteCmd(const QString &image, int taille)
{
    QPixmap src(cheminImageCmd(image));
    if (src.isNull()) src = QPixmap(":/icons/placeholder.png");
    const qreal dpr = 2.0;
    QPixmap cadre(QSize(taille, taille) * dpr);
    cadre.setDevicePixelRatio(dpr);
    cadre.fill(Qt::transparent);
    if (src.isNull()) return cadre;
    const QPixmap mise = src.scaled(QSize(taille, taille) * dpr, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QPainter p(&cadre);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath forme;
    forme.addRoundedRect(QRectF(0, 0, taille, taille), 9, 9);
    p.setClipPath(forme);
    p.drawPixmap(QRectF(0, 0, taille, taille), mise,
                 QRectF((mise.width() - taille * dpr) / 2, (mise.height() - taille * dpr) / 2, taille * dpr, taille * dpr));
    return cadre;
}

//  PARTIE 5 : export Excel / PDF

// MODULE COMMANDE : export Excel / PDF (action rapide « Exporter »)
//                   et statistiques par statut (clic sur le graphique de répartition)

//  EXPORT EXCEL (.xlsx) ou PDF : statuts coches + nombre de commandes par mois
// Un fichier .xlsx est une archive zip de fichiers XML : on l'ecrit directement
// (pas besoin d'Excel installe). Une feuille par statut.

// Feuille Excel des commandes d'un statut (statut vide = toutes les commandes)
FeuilleExcel feuilleCommandes(const QString &nom, const QString &statut)
{
    FeuilleExcel f;
    f.nom = nom.left(31);                      // Excel : 31 caracteres au plus
    f.entetes = QStringList{"N° commande", "Client", "Date de commande", "Montant (DT)", "Statut", "Paiement",
                            "Adresse", "Livreur", "Date de livraison", "Statut livraison"};
    f.largeurs = {13, 24, 17, 14, 13, 12, 28, 20, 17, 16};
    QSqlQueryModel *model = Commande::listerPourExport(statut);
    for (int r = 0; r < model->rowCount(); ++r) {
        auto v = [model, r](int c) { return model->index(r, c).data(); };
        f.lignes.append(QVariantList{v(0).toString(), v(1).toString(), v(2).toDate(), v(3).toDouble(),
                                     v(4).toString(), v(5).toString(), v(6).toString(), v(7).toString(),
                                     v(8).toDate(), v(9).toString()});
    }
    delete model;
    return f;
}

namespace {

//  PARTIE 6 : NOUVEAUX MÉTIERS
//    QR code (générateur intégré), crédit + plafond, fidélité, prévisions de stock,
//    composition habituelle, villes, historique, signature, bon de livraison,
//    serveur de suivi (page ouverte par le QR code) + confirmation de réception par le client

//  QR CODE du module Commande (voir qrcode.h)
//  Étapes : 1) texte -> bits (mode octets)   2) blocs + Reed-Solomon
//           3) motifs fixes (repères, alignement, synchronisation)
//           4) placement en zigzag   5) meilleur masque   6) informations de format

const int VERSION_MAX = 10;
// niveau M : codes correcteurs par bloc et nombre de blocs (versions 1 à 10)
const int ECC_PAR_BLOC[VERSION_MAX + 1] = {-1, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26};
const int NB_BLOCS[VERSION_MAX + 1]     = {-1,  1,  1,  1,  2,  2,  4,  4,  4,  5,  5};

// nombre de modules disponibles pour les données (+ correction) d'une version
int modulesDonnees(int version)
{
    int n = (16 * version + 128) * version + 64;
    if (version >= 2) {
        const int nbAlign = version / 7 + 2;
        n -= (25 * nbAlign - 10) * nbAlign - 55;
        if (version >= 7) n -= 36;
    }
    return n;
}

int octetsDonnees(int version)
{
    return modulesDonnees(version) / 8 - ECC_PAR_BLOC[version] * NB_BLOCS[version];
}

// multiplication dans GF(2^8), polynôme 0x11D
int gfMul(int x, int y)
{
    int z = 0;
    for (int i = 7; i >= 0; --i) {
        z = (z << 1) ^ ((z >> 7) * 0x11D);
        z ^= ((y >> i) & 1) * x;
    }
    return z & 0xFF;
}

QVector<int> diviseurRS(int degre)
{
    QVector<int> res(degre, 0);
    res[degre - 1] = 1;
    int racine = 1;
    for (int i = 0; i < degre; ++i) {
        for (int j = 0; j < degre; ++j) {
            res[j] = gfMul(res[j], racine);
            if (j + 1 < degre) res[j] ^= res[j + 1];
        }
        racine = gfMul(racine, 0x02);
    }
    return res;
}

QVector<int> resteRS(const QVector<int> &donnees, const QVector<int> &diviseur)
{
    QVector<int> res(diviseur.size(), 0);
    for (int b : donnees) {
        const int facteur = b ^ res[0];
        res.removeFirst();
        res.append(0);
        for (int i = 0; i < res.size(); ++i)
            res[i] ^= gfMul(diviseur[i], facteur);
    }
    return res;
}

struct Grille
{
    int taille = 0;
    QVector<QVector<bool>> m;      // modules (true = noir)
    QVector<QVector<bool>> fixe;   // module de fonction (non masqué)

    explicit Grille(int version) : taille(version * 4 + 17)
    {
        m = QVector<QVector<bool>>(taille, QVector<bool>(taille, false));
        fixe = m;
    }
    void poser(int x, int y, bool noir)
    {
        m[y][x] = noir;
        fixe[y][x] = true;
    }

    void repere(int cx, int cy)
    {
        for (int dy = -4; dy <= 4; ++dy)
            for (int dx = -4; dx <= 4; ++dx) {
                const int d = std::max(std::abs(dx), std::abs(dy));
                const int x = cx + dx, y = cy + dy;
                if (x >= 0 && x < taille && y >= 0 && y < taille) poser(x, y, d != 2 && d != 4);
            }
    }

    void alignement(int cx, int cy)
    {
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx)
                poser(cx + dx, cy + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
    }

    void format(int masque)
    {
        const int donnees = (0 << 3) | masque;           // niveau M = 00
        int reste = donnees;
        for (int i = 0; i < 10; ++i) reste = (reste << 1) ^ ((reste >> 9) * 0x537);
        const int bits = ((donnees << 10) | reste) ^ 0x5412;
        auto bit = [bits](int i) { return ((bits >> i) & 1) != 0; };

        for (int i = 0; i <= 5; ++i) poser(8, i, bit(i));
        poser(8, 7, bit(6));
        poser(8, 8, bit(7));
        poser(7, 8, bit(8));
        for (int i = 9; i < 15; ++i) poser(14 - i, 8, bit(i));

        for (int i = 0; i < 8; ++i) poser(taille - 1 - i, 8, bit(i));
        for (int i = 8; i < 15; ++i) poser(8, taille - 15 + i, bit(i));
        poser(8, taille - 8, true);                      // module toujours noir
    }

    void version(int v)
    {
        if (v < 7) return;
        int reste = v;
        for (int i = 0; i < 12; ++i) reste = (reste << 1) ^ ((reste >> 11) * 0x1F25);
        const long bits = (long(v) << 12) | reste;
        for (int i = 0; i < 18; ++i) {
            const bool b = ((bits >> i) & 1) != 0;
            const int a = taille - 11 + i % 3, c = i / 3;
            poser(a, c, b);
            poser(c, a, b);
        }
    }

    void motifsFixes(int v)
    {
        for (int i = 0; i < taille; ++i) {               // lignes de synchronisation
            poser(6, i, i % 2 == 0);
            poser(i, 6, i % 2 == 0);
        }
        repere(3, 3);
        repere(taille - 4, 3);
        repere(3, taille - 4);

        if (v >= 2) {
            const int nb = v / 7 + 2;
            const int pas = (v * 4 + nb * 2 + 1) / (nb * 2 - 2) * 2;
            QVector<int> pos{6};
            for (int i = 0, p = taille - 7; i < nb - 1; ++i, p -= pas) pos.insert(1, p);
            for (int i = 0; i < nb; ++i)
                for (int j = 0; j < nb; ++j) {
                    if ((i == 0 && j == 0) || (i == 0 && j == nb - 1) || (i == nb - 1 && j == 0)) continue;
                    alignement(pos[i], pos[j]);
                }
        }
        format(0);                                       // réserve la place
        version(v);
    }

    void placer(const QVector<int> &octets)
    {
        int i = 0;
        const int total = octets.size() * 8;
        for (int droite = taille - 1; droite >= 1; droite -= 2) {
            if (droite == 6) droite = 5;                 // on saute la colonne de synchronisation
            for (int v = 0; v < taille; ++v)
                for (int j = 0; j < 2; ++j) {
                    const int x = droite - j;
                    const bool monte = ((droite + 1) & 2) == 0;
                    const int y = monte ? taille - 1 - v : v;
                    if (!fixe[y][x] && i < total) {
                        m[y][x] = ((octets[i >> 3] >> (7 - (i & 7))) & 1) != 0;
                        ++i;
                    }
                }
        }
    }

    void masquer(int masque)
    {
        for (int y = 0; y < taille; ++y)
            for (int x = 0; x < taille; ++x) {
                if (fixe[y][x]) continue;
                bool inverser = false;
                switch (masque) {
                case 0: inverser = (x + y) % 2 == 0; break;
                case 1: inverser = y % 2 == 0; break;
                case 2: inverser = x % 3 == 0; break;
                case 3: inverser = (x + y) % 3 == 0; break;
                case 4: inverser = (x / 3 + y / 2) % 2 == 0; break;
                case 5: inverser = x * y % 2 + x * y % 3 == 0; break;
                case 6: inverser = (x * y % 2 + x * y % 3) % 2 == 0; break;
                default: inverser = ((x + y) % 2 + x * y % 3) % 2 == 0; break;
                }
                if (inverser) m[y][x] = !m[y][x];
            }
    }

    // pénalité de la norme (plus elle est basse, mieux le code se lit)
    long penalite() const
    {
        long p = 0;
        auto lire = [this](int a, int b, bool ligne) { return ligne ? m[a][b] : m[b][a]; };
        for (int sens = 0; sens < 2; ++sens) {
            const bool ligne = sens == 0;
            for (int a = 0; a < taille; ++a) {
                int suite = 1;
                for (int b = 1; b < taille; ++b) {
                    if (lire(a, b, ligne) == lire(a, b - 1, ligne)) {
                        ++suite;
                        if (suite == 5) p += 3;
                        else if (suite > 5) p += 1;
                    } else {
                        suite = 1;
                    }
                }
                // motif semblable à un repère : 1011101 avec 4 modules clairs d'un côté
                static const bool MOTIF1[11] = {1, 0, 1, 1, 1, 0, 1, 0, 0, 0, 0};
                static const bool MOTIF2[11] = {0, 0, 0, 0, 1, 0, 1, 1, 1, 0, 1};
                for (int b = 0; b + 11 <= taille; ++b) {
                    bool ok1 = true, ok2 = true;
                    for (int k = 0; k < 11; ++k) {
                        const bool v = lire(a, b + k, ligne);
                        if (v != MOTIF1[k]) ok1 = false;
                        if (v != MOTIF2[k]) ok2 = false;
                    }
                    if (ok1) p += 40;
                    if (ok2) p += 40;
                }
            }
        }
        long noirs = 0;
        for (int y = 0; y < taille; ++y)
            for (int x = 0; x < taille; ++x) {
                if (m[y][x]) ++noirs;
                if (x + 1 < taille && y + 1 < taille && m[y][x] == m[y][x + 1] && m[y][x] == m[y + 1][x]
                    && m[y][x] == m[y + 1][x + 1])
                    p += 3;
            }
        const long total = long(taille) * taille;
        const long k = (std::labs(noirs * 20 - total * 10) + total - 1) / total - 1;
        p += k * 10;
        return p;
    }
};
} // namespace

namespace QrCode {

QVector<QVector<bool>> encoder(const QByteArray &donnees)
{
    // 1) plus petite version qui contient le texte
    int version = 0;
    for (int v = 1; v <= VERSION_MAX; ++v) {
        const int bitsCompteur = v <= 9 ? 8 : 16;
        if (4 + bitsCompteur + 8 * donnees.size() <= octetsDonnees(v) * 8) {
            version = v;
            break;
        }
    }
    if (version == 0) return {};

    // 2) suite de bits : mode octets (0100), longueur, données, fin, remplissage
    QVector<bool> bits;
    auto ajouter = [&bits](int valeur, int n) {
        for (int i = n - 1; i >= 0; --i) bits.append(((valeur >> i) & 1) != 0);
    };
    const int capacite = octetsDonnees(version) * 8;
    ajouter(0x4, 4);
    ajouter(donnees.size(), version <= 9 ? 8 : 16);
    for (char c : donnees) ajouter(static_cast<unsigned char>(c), 8);
    ajouter(0, std::min(4, capacite - int(bits.size())));
    while (bits.size() % 8) bits.append(false);
    QVector<int> octets;
    for (int i = 0; i < bits.size(); i += 8) {
        int o = 0;
        for (int j = 0; j < 8; ++j) o = (o << 1) | (bits[i + j] ? 1 : 0);
        octets.append(o);
    }
    for (int pad = 0xEC; octets.size() < capacite / 8; pad ^= 0xEC ^ 0x11) octets.append(pad);

    // 3) découpage en blocs + codes correcteurs, puis entrelacement
    const int nbBlocs = NB_BLOCS[version], eccBloc = ECC_PAR_BLOC[version];
    const int brut = modulesDonnees(version) / 8;
    const int nbCourts = nbBlocs - brut % nbBlocs;
    const int longCourt = brut / nbBlocs;
    const QVector<int> diviseur = diviseurRS(eccBloc);
    QVector<QVector<int>> blocs;
    for (int i = 0, k = 0; i < nbBlocs; ++i) {
        const int n = longCourt - eccBloc + (i < nbCourts ? 0 : 1);
        QVector<int> bloc = octets.mid(k, n);
        k += n;
        const QVector<int> ecc = resteRS(bloc, diviseur);
        if (i < nbCourts) bloc.append(0);              // place vide (ignorée à l'entrelacement)
        bloc += ecc;
        blocs.append(bloc);
    }
    QVector<int> finaux;
    for (int i = 0; i < blocs[0].size(); ++i)
        for (int j = 0; j < blocs.size(); ++j)
            if (i != longCourt - eccBloc || j >= nbCourts) finaux.append(blocs[j][i]);

    // 4) dessin + 5) meilleur masque
    Grille g(version);
    g.motifsFixes(version);
    g.placer(finaux);
    int meilleur = 0;
    long minimum = -1;
    for (int masque = 0; masque < 8; ++masque) {
        g.masquer(masque);
        g.format(masque);
        const long p = g.penalite();
        if (minimum < 0 || p < minimum) {
            minimum = p;
            meilleur = masque;
        }
        g.masquer(masque);                             // on annule (XOR)
    }
    g.masquer(meilleur);
    g.format(meilleur);
    return g.m;
}

void dessiner(QPainter &p, const QRectF &zone, const QByteArray &donnees)
{
    const QVector<QVector<bool>> qr = encoder(donnees);
    if (qr.isEmpty()) return;
    const int n = qr.size() + 8;                       // marge blanche de 4 modules
    const qreal cote = std::min(zone.width(), zone.height());
    const qreal module = cote / n;
    const QPointF origine(zone.x() + (zone.width() - cote) / 2, zone.y() + (zone.height() - cote) / 2);

    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.fillRect(QRectF(origine, QSizeF(cote, cote)), Qt::white);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#0A464C"));   // nuit de la palette (pas de noir), lisible par les lecteurs
    for (int y = 0; y < qr.size(); ++y)
        for (int x = 0; x < qr.size(); ++x)
            if (qr[y][x])
                p.drawRect(QRectF(origine.x() + (x + 4) * module, origine.y() + (y + 4) * module,
                                  module * 1.02, module * 1.02));
    p.restore();
}

} // namespace QrCode

namespace {

//  MODULE COMMANDE : NOUVEAUX MÉTIERS
//
//    1. Paiement à crédit + plafond du client      (CLIENTS.CREDIT / CLIENTS.PLAFOND)
//    2. QR code de suivi                            (étiquette + bon de livraison, qrcode.cpp)
//    3. Prévision de rupture de stock               (rythme de vente des 30 derniers jours)
//    4. Composition habituelle du client            (paquets personnalisés déjà commandés)
//    5. Fidélité + remise automatique selon le niveau du client
//    6. Répartition géographique                    (commandes et chiffre d'affaires par ville)
//    7. Historique (timeline) de la commande        (colonne COMMANDE.HISTORIQUE)
//    8. Signature du client + bon de livraison PDF
//
//  Les requêtes SQL sont des méthodes de la classe Commande (commande.h) ;
//  les fenêtres sont branchées dans la page Commandes (commande.cpp).

// ---- seuils de fidélité (commandes LIVRÉES du client) ----
const int SEUIL_ARGENT_NB = 3;          // commandes
const double SEUIL_ARGENT_DT = 1500.0;  // ou montant total
const int SEUIL_OR_NB = 6;
const double SEUIL_OR_DT = 5000.0;
const double REMISE_ARGENT = 3.0;       // %
const double REMISE_OR = 5.0;           // %
} // namespace

QString dtCmd(double v)
{ return QLocale(QLocale::French).toString(v, 'f', 3); }

//  1) PAIEMENT À CRÉDIT + PLAFOND
//  Règles :
//   - « À crédit » : la commande n'est pas payée tout de suite, son montant s'ajoute
//     à la dette du client (CLIENTS.CREDIT) ;
//   - refusé si le client n'a pas de plafond (PLAFOND = 0) ou si la dette dépasserait le plafond ;
//   - une commande annulée ou supprimée libère le crédit ; « Encaisser » le rembourse ;
//   - une commande « En attente » n'est pas payée non plus : elle compte aussi dans le plafond.
//     (client sans plafond : pas de crédit, il paie à la livraison, « En attente » reste permis)
//   - modifier une commande sans augmenter ce que le client doit n'est jamais bloqué.
QString Commande::sqlAttente(const QString &colonneClient)
{
    const QString filtre = "WHERE CA.ID_CLIENT = " + colonneClient + " AND CA.ID LIKE 'CMD-%' AND CA.PAIEMENT = 'En attente' "
                           "AND CA.STATUT <> UNISTR('Annul\\00E9e')";
    QString sql = QString("(SELECT NVL(SUM(CASE WHEN CA.MONTANT > 0 THEN ROUND(CA.MONTANT * %1 + %2, 3) ELSE 0 END), 0) FROM COMMANDE CA ")
                      .arg(1.0 + Produit::TAUX_TVA).arg(Produit::TIMBRE_FISCAL) + filtre + ")";
    QSqlQuery avoir;                                 // (table créée au premier avoir : absente = aucun avoir)
    if (avoir.exec("SELECT 1 FROM AVOIR WHERE 1 = 0"))
        sql = "GREATEST(0, " + sql + " - (SELECT NVL(SUM(ROUND(AV.MONTANT_TTC, 3)), 0) FROM AVOIR AV "
              "JOIN COMMANDE CA ON CA.ID = AV.ID_COMMANDE " + filtre + "))";
    return sql;
}

CreditClient Commande::creditClient(const QString &idClient)
{
    CreditClient c;
    QSqlQuery q;
    q.prepare("SELECT NVL(PLAFOND, 0), NVL(CREDIT, 0), " + sqlAttente("CLIENTS.ID") + " FROM CLIENTS WHERE ID = :id");
    q.bindValue(":id", idClient);
    if (q.exec() && q.next()) {
        c.plafond = q.value(0).toDouble();
        c.credit = q.value(1).toDouble();
        c.attente = q.value(2).toDouble();
    }
    return c;
}

double Commande::impactDu(const QString &paiement, const QString &statut, double montant)
{
    return impactCredit(paiement == "En attente" ? QString("À crédit") : paiement, statut, montant);
}

double Commande::impactCredit(const QString &paiement, const QString &statut, double montant)
{
    // montant = total HT de la commande ; le client doit le TTC (TVA + timbre)
    return (paiement == "À crédit" && statut != "Annulée" && !statut.isEmpty()) ? ttcDepuisHt(montant) : 0.0;
}

bool Commande::changerCredit(const QString &idClient, double delta)
{
    if (idClient.isEmpty() || qAbs(delta) < 0.0005) return true;
    QSqlQuery q;
    q.prepare("UPDATE CLIENTS SET CREDIT = ROUND(GREATEST(0, CREDIT + :d), 3) WHERE ID = :id");
    q.bindValue(":d", delta);
    q.bindValue(":id", idClient);
    return q.exec();
}

QString Commande::verifierCredit(const Commande *ancienne) const
{
    const double nouveau = impactDu(paiement, statut, getTotal());
    if (nouveau <= 0) return QString();
    const bool aCredit = paiement == "À crédit";
    if (idClient.isEmpty() && !aCredit) return QString();
    if (idClient.isEmpty())
        return "Le paiement « À crédit » demande un client enregistré (table CLIENTS).";

    const CreditClient cc = creditClient(idClient);
    if (cc.plafond <= 0 && !aCredit) return QString();   // pas de crédit : le client paie à la livraison
    if (cc.plafond <= 0)
        return QString("%1 n'a pas de plafond de crédit (CLIENTS.PLAFOND = 0) :\n"
                       "le paiement « À crédit » n'est pas autorisé pour ce client.").arg(client);

    // la dette actuelle contient déjà cette commande si elle n'était pas payée, pour le même client
    const double dejaCompte = (ancienne && ancienne->idClient == idClient)
        ? impactDu(ancienne->paiement, ancienne->statut, ancienne->getTotal()) : 0.0;
    const double dette = qMax(0.0, cc.du() - dejaCompte), apres = dette + nouveau;
    const bool augmente = nouveau > dejaCompte + 0.0005 || (aCredit && ancienne && ancienne->paiement != paiement);
    if (augmente && apres > cc.plafond + 0.0005)
        return QString("Plafond de crédit dépassé pour %1 :\n\n"
                       "   déjà à payer :       %2 DT\n"
                       "   + cette commande :   %3 DT\n"
                       "   = %4 DT  >  plafond %5 DT\n\n"
                       "Crédit encore disponible : %6 DT.\n"
                       "Encaissez une commande en attente, ou réduisez celle-ci.")
            .arg(client, dtCmd(dette), dtCmd(nouveau), dtCmd(apres), dtCmd(cc.plafond), dtCmd(qMax(0.0, cc.plafond - dette)));
    return QString();
}

// Le client règle sa commande (même livrée : seul le paiement change)
bool Commande::encaisser(QString *erreur)
{
    if (statut == "Annulée") {
        if (erreur) *erreur = "Une commande annulée ne peut pas être encaissée.";
        return false;
    }
    if (paiement != "En attente" && paiement != "À crédit") {
        if (erreur) *erreur = QString("Cette commande est déjà « %1 ».").arg(paiement);
        return false;
    }
    double credit = impactCredit(paiement, statut, getTotal());
    const bool aCredit = credit > 0;
    if (aCredit) {                                   // les avoirs ont déjà été retirés du crédit du client
        QSqlQuery a;                                 // (table créée au premier avoir : absente = aucun avoir)
        a.prepare("SELECT NVL(SUM(MONTANT_TTC), 0) FROM AVOIR WHERE ID_COMMANDE = :id");
        a.bindValue(":id", id);
        if (a.exec() && a.next()) credit = qMax(0.0, credit - a.value(0).toDouble());
    }

    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();
    QSqlQuery q;
    q.prepare("UPDATE COMMANDE SET PAIEMENT = :p WHERE ID = :id");
    q.bindValue(":p", QString("Payé"));
    q.bindValue(":id", id);
    if (!q.exec() || q.numRowsAffected() <= 0 || !changerCredit(idClient, -credit)) {
        if (erreur) *erreur = q.lastError().text();
        db.rollback();
        return false;
    }
    if (!db.commit()) {
        if (erreur) *erreur = "La base n'a pas confirmé l'enregistrement : rien n'a été changé. Réessayez.";
        db.rollback();
        return false;
    }

    const QString avant = paiement;
    paiement = "Payé";
    journaliser(id, "Paiement", aCredit
                                    ? QString("Crédit réglé : %1 DT encaissés").arg(dtCmd(credit))
                                    : QString("Paiement encaissé : %1 DT TTC (%2 → Payé)").arg(dtCmd(resteDuCmd(*this)), avant));
    return true;
}

//  5) FIDÉLITÉ : niveau du client et remise automatique
//    Bronze : 0 %   ·   Argent (3 commandes livrées ou 1 500 DT) : 3 %
//    Or (6 commandes livrées ou 5 000 DT) : 5 %
FideliteClient Commande::fideliteClient(const QString &idClient, const QDate &date)
{
    FideliteClient f;
    if (idClient.isEmpty()) return f;

    QSqlQuery q;
    q.prepare("SELECT COUNT(*), NVL(SUM(MONTANT), 0) FROM COMMANDE "
              "WHERE ID_CLIENT = :id AND STATUT = :statut AND ID LIKE 'CMD-%'");
    q.bindValue(":id", idClient);
    q.bindValue(":statut", QString("Livrée"));
    if (q.exec() && q.next()) {
        f = fidelitePour(q.value(0).toInt(), q.value(1).toDouble());
    }
    Q_UNUSED(date);
    return f;
}

FideliteClient Commande::fidelitePour(int commandesLivrees, double totalAchats)
{
    FideliteClient f;
    f.nbCommandes = commandesLivrees;
    f.totalAchats = totalAchats;
    if (f.nbCommandes >= SEUIL_OR_NB || f.totalAchats >= SEUIL_OR_DT) {
        f.niveau = "Or";
        f.remiseNiveau = REMISE_OR;
    } else if (f.nbCommandes >= SEUIL_ARGENT_NB || f.totalAchats >= SEUIL_ARGENT_DT) {
        f.niveau = "Argent";
        f.remiseNiveau = REMISE_ARGENT;
    }
    return f;
}

QString FideliteClient::prochainNiveau() const
{
    if (niveau == "Or") return QStringLiteral("niveau maximum");
    const bool versOr = niveau == "Argent";
    const int nb = (versOr ? SEUIL_OR_NB : SEUIL_ARGENT_NB) - nbCommandes;
    const double montant = (versOr ? SEUIL_OR_DT : SEUIL_ARGENT_DT) - totalAchats;
    return QString("encore %1 commande%2 ou %3 DT pour le niveau %4")
        .arg(nb).arg(nb > 1 ? "s" : "").arg(QLocale(QLocale::French).toString(montant, 'f', 0),
                                            versOr ? QString("Or") : QString("Argent"));
}

namespace {

//  7) HISTORIQUE (timeline) de la commande
//  Pas de table en plus : l'historique est un attribut de la commande (COMMANDE.HISTORIQUE),
//  une ligne par événement :   2026-11-14 10:30|Statut|Commande expédiée (en cours de livraison)
//  Si la colonne est pleine (4000 octets), les événements les plus anciens sont retirés.

const QString FORMAT_DATE_HISTORIQUE = "yyyy-MM-dd HH:mm";
const int TAILLE_MAX_HISTORIQUE = 3900;     // octets (VARCHAR2(4000), accents = 2 octets)
} // namespace

void Commande::journaliser(const QString &id, const QString &action, const QString &detail)
{
    QSqlQuery lire;
    lire.prepare("SELECT HISTORIQUE FROM COMMANDE WHERE ID = :id");
    lire.bindValue(":id", id);
    if (!lire.exec() || !lire.next()) return;
    QStringList lignes = lire.value(0).toString().split('\n', Qt::SkipEmptyParts);

    QString propre = detail;                // '|' et retours à la ligne séparent les champs
    propre.replace('|', '/').replace('\n', ' ');
    lignes << QString("%1|%2|%3").arg(QDateTime::currentDateTime().toString(FORMAT_DATE_HISTORIQUE), action,
                                      propre.left(300));
    QString texte = lignes.join('\n');
    while (texte.toUtf8().size() > TAILLE_MAX_HISTORIQUE && lignes.size() > 1) {
        lignes.removeFirst();               // on garde les événements les plus récents
        texte = lignes.join('\n');
    }

    QSqlQuery ecrire;
    ecrire.prepare("UPDATE COMMANDE SET HISTORIQUE = :h WHERE ID = :id");
    ecrire.bindValue(":h", texte);
    ecrire.bindValue(":id", id);
    if (!ecrire.exec()) qWarning("COMMANDE.HISTORIQUE : %s", qPrintable(ecrire.lastError().text()));
}

QVector<EvenementCommande> Commande::historique(const QString &id)
{
    QVector<EvenementCommande> liste;
    QSqlQuery q;
    q.prepare("SELECT HISTORIQUE FROM COMMANDE WHERE ID = :id");
    q.bindValue(":id", id);
    if (!q.exec() || !q.next()) return liste;
    for (const QString &ligne : q.value(0).toString().split('\n', Qt::SkipEmptyParts)) {
        const QStringList champs = ligne.split('|');
        if (champs.size() < 3) continue;
        EvenementCommande e;
        e.date = QDateTime::fromString(champs[0], FORMAT_DATE_HISTORIQUE);
        e.action = champs[1];
        e.detail = champs.mid(2).join('|');
        liste.append(e);
    }
    return liste;
}

//  3) PRÉVISION DE RUPTURE DE STOCK
//  rythme = paquets vendus sur la période / nombre de jours
//  jours restants = stock / rythme  ->  date de rupture prévue
//  à commander = ce qu'il faut pour tenir encore 30 jours
QVector<PrevisionStock> Commande::previsionsStock(int jours)
{
    QVector<PrevisionStock> liste;
    QSqlQuery q;
    q.prepare("SELECT p.ID_PRODUIT, p.NOM, p.QUANTITE, NVL(SUM(CASE WHEN m.ID IS NOT NULL THEN c.QUANTITE END), 0) "
              "FROM PRODUIT p "
              "LEFT JOIN CONTENIR c ON c.ID_PRODUIT = p.ID_PRODUIT "
              "LEFT JOIN COMMANDE m ON m.ID = c.ID_COMMANDE AND m.STATUT <> ? "
              "     AND m.DATE_COMMANDE >= TRUNC(SYSDATE) - ? "
              "GROUP BY p.ID_PRODUIT, p.NOM, p.QUANTITE");
    q.addBindValue(QString("Annulée"));
    q.addBindValue(jours);
    if (!q.exec()) return liste;

    const QDate aujourdhui = QDate::currentDate();
    while (q.next()) {
        PrevisionStock p;
        p.idProduit = q.value(0).toInt();
        p.nom = q.value(1).toString();
        p.stock = q.value(2).toInt();
        p.vendus = q.value(3).toInt();
        p.parJour = double(p.vendus) / qMax(1, jours);
        if (p.parJour > 0) {
            p.joursRestants = int(std::floor(p.stock / p.parJour));
            p.dateRupture = aujourdhui.addDays(p.joursRestants);
            p.aCommander = qMax(0, int(std::ceil(p.parJour * 30)) - p.stock);
        }
        liste.append(p);
    }
    // les ruptures les plus proches d'abord, les produits sans vente à la fin
    std::sort(liste.begin(), liste.end(), [](const PrevisionStock &a, const PrevisionStock &b) {
        if ((a.joursRestants < 0) != (b.joursRestants < 0)) return b.joursRestants < 0;
        if (a.joursRestants != b.joursRestants) return a.joursRestants < b.joursRestants;
        return a.nom < b.nom;
    });
    return liste;
}

//  4) COMPOSITION HABITUELLE DU CLIENT
//  On regarde les paquets personnalisés que le client a déjà commandés (même produit : poids 2,
//  même catégorie : poids 1, multiplié par le nombre de paquets) et on garde ses proportions
//  par taille, ramenées au nombre de pièces du paquet standard du produit.
QMap<QString, int> Commande::compositionHabituelle(const QString &idClient, int idProduit,
                                                   const QMap<QString, int> &paquetStandard, int *nbCommandes)
{
    QMap<QString, int> reco;
    if (nbCommandes) *nbCommandes = 0;
    if (idClient.isEmpty() || idProduit <= 0) return reco;

    QSqlQuery q;
    q.prepare("SELECT c.COMPOSITION, c.QUANTITE, CASE WHEN c.ID_PRODUIT = ? THEN 2 ELSE 1 END "
              "FROM CONTENIR c JOIN COMMANDE m ON m.ID = c.ID_COMMANDE "
              "JOIN PRODUIT p ON p.ID_PRODUIT = c.ID_PRODUIT "
              "WHERE m.ID_CLIENT = ? AND m.STATUT <> ? AND c.COMPOSITION IS NOT NULL "
              "AND (c.ID_PRODUIT = ? OR p.CATEGORIE = (SELECT CATEGORIE FROM PRODUIT WHERE ID_PRODUIT = ?))");
    q.addBindValue(idProduit);
    q.addBindValue(idClient);
    q.addBindValue(QString("Annulée"));
    q.addBindValue(idProduit);
    q.addBindValue(idProduit);
    if (!q.exec()) return reco;

    QMap<QString, double> poids;
    double somme = 0;
    int n = 0;
    while (q.next()) {
        const QMap<QString, int> compo = lireCompositionCmd(q.value(0).toString());
        int pieces = 0;
        for (int v : compo) pieces += v;
        if (pieces <= 0) continue;
        const double w = q.value(1).toDouble() * q.value(2).toDouble();
        for (auto it = compo.cbegin(); it != compo.cend(); ++it) {
            const double part = w * it.value() / pieces;      // proportion de la taille
            poids[it.key()] += part;
            somme += part;
        }
        ++n;
    }
    if (n == 0 || somme <= 0) return reco;
    if (nbCommandes) *nbCommandes = n;

    int total = 0;
    for (int v : paquetStandard) total += v;
    if (total <= 0) total = 30;

    int place = 0;
    QString plusGrande;
    for (auto it = poids.cbegin(); it != poids.cend(); ++it) {
        const int v = qRound(total * it.value() / somme);
        if (v > 0) reco[it.key()] = v;
        place += v;
        if (plusGrande.isEmpty() || it.value() > poids.value(plusGrande)) plusGrande = it.key();
    }
    if (!plusGrande.isEmpty()) reco[plusGrande] += total - place;   // arrondis : même nombre de pièces
    if (reco.value(plusGrande) <= 0) reco.remove(plusGrande);
    return reco;
}

//  6) RÉPARTITION GÉOGRAPHIQUE
QVector<StatVille> Commande::statistiquesParVille()
{
    QVector<StatVille> liste;
    QSqlQuery q;
    q.prepare("SELECT NVL(TRIM(cl.VILLE), NVL(TRIM(m.ADRESSE), 'Inconnue')) AS VILLE, COUNT(*), NVL(SUM(m.MONTANT), 0) "
              "FROM COMMANDE m LEFT JOIN CLIENTS cl ON cl.ID = m.ID_CLIENT "
              "WHERE m.ID LIKE 'CMD-%' AND m.STATUT <> ? "
              "GROUP BY NVL(TRIM(cl.VILLE), NVL(TRIM(m.ADRESSE), 'Inconnue')) "
              "ORDER BY 3 DESC");
    q.addBindValue(QString("Annulée"));
    if (!q.exec()) return liste;
    while (q.next()) {
        StatVille s;
        s.ville = q.value(0).toString();
        s.nbCommandes = q.value(1).toInt();
        s.montant = q.value(2).toDouble();
        liste.append(s);
    }
    return liste;
}

//  8) SIGNATURE DU CLIENT
QString Commande::cheminSignature(const QString &id)
{
    return QCoreApplication::applicationDirPath() + "/signatures/" + id + ".png";
}

bool Commande::aSignature(const QString &id)
{
    return QFile::exists(cheminSignature(id));
}

//  2) QR CODE DE SUIVI : texte lu par le téléphone du client
QByteArray Commande::texteSuivi() const
{
    // serveur de suivi démarré : le QR contient un LIEN (le téléphone ouvre la page de suivi en direct)
    const QString lien = ServeurSuivi::instance().lien(id);
    if (!lien.isEmpty()) return lien.toUtf8();

    // sinon : texte (lu par la plupart des lecteurs Android, pas par l'appareil photo de l'iPhone)
    const QString date = dateLivraison.isValid() ? dateLivraison.toString("dd/MM/yyyy") : QString("à planifier");
    QString livraison = statutLivraison.isEmpty() ? statut : statutLivraison;
    QString t = QString("DAR EL SAN3AA - Suivi de commande\n"
                        "Commande : %1 (%2)\n"
                        "Client : %3\n"
                        "Statut : %4\n"
                        "Livraison : %5 - %6\n"
                        "Total TTC : %7 DT (%8)")
                    .arg(id, getNumLivraison(), client.left(40), statut, livraison, date,
                         dtCmd(ttcDepuisHt(getTotal())), paiement);
    QByteArray octets = t.toUtf8();
    if (octets.size() > 200)                          // trop long pour le QR : l'essentiel
        octets = QString("Dar el San3aa %1 : %2, livraison %3").arg(id, statut, date).toUtf8();
    return octets;
}

//  2 bis) SERVEUR DE SUIVI (page web ouverte par le QR code)
ServeurSuivi &ServeurSuivi::instance()
{
    static ServeurSuivi serveur;
    return serveur;
}

namespace {

// adresse IPv4 du PC sur le réseau local (Wi-Fi / Ethernet), sans les cartes virtuelles
QString adresseLocale()
{
    QString choix;
    int meilleur = -1;
    for (const QNetworkInterface &carte : QNetworkInterface::allInterfaces()) {
        const auto f = carte.flags();
        if (!(f & QNetworkInterface::IsUp) || !(f & QNetworkInterface::IsRunning) || (f & QNetworkInterface::IsLoopBack))
            continue;
        const QString nom = carte.humanReadableName().toLower();
        if (nom.contains("virtual") || nom.contains("vmware") || nom.contains("vethernet")
            || nom.contains("hyper-v") || nom.contains("wsl") || nom.contains("bluetooth"))
            continue;
        for (const QNetworkAddressEntry &e : carte.addressEntries()) {
            const QHostAddress a = e.ip();
            if (a.protocol() != QAbstractSocket::IPv4Protocol || a.isLoopback() || a.isLinkLocal()) continue;
            const QString ip = a.toString();
            // priorité : Wi-Fi, puis réseaux privés classiques
            int score = 1;
            if (ip.startsWith("192.168.") || ip.startsWith("10.") || ip.startsWith("172.")) score = 2;
            if (nom.contains("wi-fi") || nom.contains("wifi") || nom.contains("wlan") || nom.contains("sans fil")) score += 2;
            if (score > meilleur) {
                meilleur = score;
                choix = ip;
            }
        }
    }
    return choix;
}

// secret propre à ce PC (créé au premier lancement, jamais sur GitHub)
QByteArray secretSuivi()
{
    static QByteArray secret;
    if (!secret.isEmpty()) return secret;
    QFile f(QCoreApplication::applicationDirPath() + "/suivi_secret.txt");
    if (f.open(QIODevice::ReadOnly)) secret = f.readAll().trimmed();
    if (secret.size() < 16) {
        secret.clear();
        for (int i = 0; i < 4; ++i)
            secret += QByteArray::number(QRandomGenerator::system()->generate64(), 16);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(secret);
    }
    return secret;
}
} // namespace

QString ServeurSuivi::jeton(const QString &idCommande)
{
    return QString::fromLatin1(QCryptographicHash::hash(secretSuivi() + idCommande.toUtf8(), QCryptographicHash::Sha256)
                                   .toHex().left(12));
}

bool ServeurSuivi::demarrer(quint16 port)
{
    if (m_serveur) return true;
    m_ip = adresseLocale();
    if (m_ip.isEmpty()) {
        qWarning("Serveur de suivi : aucune adresse réseau locale (Wi-Fi / Ethernet)");
        return false;
    }
    // port occupé (une autre copie de l'application est déjà ouverte...) : on essaie les ports suivants
    auto *serveur = new QTcpServer(qApp);
    bool ecoute = false;
    for (quint16 p = port; p < port + 10 && !ecoute; ++p)
        ecoute = serveur->listen(QHostAddress::AnyIPv4, p);
    if (!ecoute) {
        qWarning("Serveur de suivi : ports %d à %d indisponibles (%s)", port, port + 9, qPrintable(serveur->errorString()));
        delete serveur;
        return false;
    }
    if (serveur->serverPort() != port)
        qDebug() << "Serveur de suivi : port" << port << "déjà pris (autre copie de l'application ?) -> port"
                 << serveur->serverPort();
    m_serveur = serveur;
    m_port = serveur->serverPort();
    QObject::connect(serveur, &QTcpServer::newConnection, serveur, [this, serveur] {
        while (QTcpSocket *s = serveur->nextPendingConnection()) {
            auto *recu = new QByteArray;
            QObject::connect(s, &QTcpSocket::disconnected, s, [s, recu] {
                delete recu;
                s->deleteLater();
            });
            QObject::connect(s, &QTcpSocket::readyRead, s, [this, s, recu] {
                if (s->property("traitee").toBool()) return;   // une demande = une seule réponse
                recu->append(s->readAll());
                if (recu->size() > 4 * 1024 * 1024) {      // requête anormale (image du cachet : 2 Mo max)
                    s->abort();
                    return;
                }
                const int finEntete = recu->indexOf("\r\n\r\n");
                if (finEntete < 0) return;                  // en-têtes pas encore complets
                // POST : on attend tout le corps (Content-Length)
                int longueur = 0;
                for (const QByteArray &l : recu->left(finEntete).split('\n'))
                    if (l.trimmed().toLower().startsWith("content-length:"))
                        longueur = l.mid(l.indexOf(':') + 1).trimmed().toInt();
                if (recu->size() - (finEntete + 4) < longueur) return;
                s->setProperty("traitee", true);
                repondre(s, *recu);
            });
        }
    });
    journalEnvoi(QString("Serveur de suivi démarré : http://%1:%2/").arg(m_ip).arg(m_port));
    auto *veille = new QTimer(m_serveur);            // le Wi-Fi peut changer pendant la journée : les liens suivent
    QObject::connect(veille, &QTimer::timeout, m_serveur, [this] {
        const QString ip = adresseLocale();
        if (ip.isEmpty() || ip == m_ip) return;
        m_ip = ip;
        journalEnvoi(QString("Suivi : nouvelle adresse du PC http://%1:%2/").arg(m_ip).arg(m_port));
    });
    veille->start(30000);
    demarrerTunnel();                          // adresse internet pour les clients qui sont chez eux
    return true;
}

namespace {

// Fichier cherché à côté de l'exécutable puis dans les dossiers parents (le dossier du projet)
QString chercherFichierSuivi(const QString &nom)
{
    QDir dossier(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 5; ++i) {
        if (dossier.exists(nom)) return dossier.absoluteFilePath(nom);
        if (!dossier.cdUp()) break;
    }
    return QString();
}
} // namespace

//  TUNNEL : rend la page de suivi accessible depuis INTERNET (le client est chez lui, en 4G...)
//    - suivi_url.txt : une adresse fixe (ngrok « static domain », serveur...) -> utilisée telle quelle
//    - sinon cloudflared.exe (Cloudflare Quick Tunnel, gratuit, sans compte) : il donne une adresse
//      https://xxxx.trycloudflare.com qui renvoie vers http://127.0.0.1:8088 sur ce PC.
//  Le PC doit rester allumé avec l'application ouverte : c'est lui qui lit Oracle et répond.
// tunnel internet (cloudflared) : false = jamais lancé ni téléchargé ; true pour le remettre
static constexpr bool TUNNEL_ACTIF = false;
static const QString ANNONCE_CLIENT = QStringLiteral("Choisi par le client : ");

QString paiementAnnonce(const QString &idCommande)
{
    const QVector<EvenementCommande> h = Commande::historique(idCommande);
    for (auto e = h.crbegin(); e != h.crend(); ++e)
        if (e->action == "Paiement" && e->detail.startsWith(ANNONCE_CLIENT)) return e->detail.mid(ANNONCE_CLIENT.size());
    return QString();
}

// L'adresse met jusqu'à une minute à exister dans le DNS. Ouverte trop tôt, le réseau garde « site introuvable »
// en mémoire : on interroge donc directement le DNS de Cloudflare et on n'utilise l'adresse qu'une fois prête.
void ServeurSuivi::attendreAdresse(QProcess *tunnel, const QString &url, int essai)
{
    static auto *reseau = new QNetworkAccessManager(qApp);
    QNetworkRequest req(QUrl("https://1.1.1.1/dns-query?type=A&name=" + QUrl(url).host()));
    req.setRawHeader("Accept", "application/dns-json");
    req.setTransferTimeout(4000);
    QNetworkReply *rep = reseau->get(req);
    QObject::connect(rep, &QNetworkReply::finished, tunnel, [this, tunnel, url, essai, rep] {
        const bool prete = !QJsonDocument::fromJson(rep->readAll()).object().value("Answer").toArray().isEmpty();
        rep->deleteLater();
        if (!m_urlPublique.isEmpty()) return;
        if (prete || essai >= 20) {
            m_urlPublique = url;
            journalEnvoi(QString("Suivi : tunnel internet prêt %1%2").arg(url, prete ? QString() : " (DNS non vérifié)"));
            return;
        }
        QTimer::singleShot(4000, tunnel, [this, tunnel, url, essai] { attendreAdresse(tunnel, url, essai + 1); });
    });
}

void ServeurSuivi::demarrerTunnel()
{
    // 1) adresse fixe choisie par la boutique
    const QString fichierUrl = chercherFichierSuivi("suivi_url.txt");
    if (!fichierUrl.isEmpty()) {
        QFile f(fichierUrl);
        if (f.open(QIODevice::ReadOnly)) {
            QString url = QString::fromUtf8(f.readAll()).trimmed();
            while (url.endsWith('/')) url.chop(1);
            if (url.startsWith("http://") || url.startsWith("https://")) {
                m_urlPublique = url;
                journalEnvoi("Suivi : adresse internet fixe (suivi_url.txt) " + url);
                return;
            }
        }
    }

    // 2) tunnel Cloudflare (TUNNEL_ACTIF). S'il est coupé, les liens marchent seulement sur le Wi-Fi
    //    de la boutique ; les e-mails, PDF et SMS partent par Internet comme avant.
    if (!TUNNEL_ACTIF) {
        journalEnvoi("Suivi : tunnel internet désactivé -> liens (QR, livreur, suivi) valables sur le Wi-Fi de la boutique");
        return;
    }
    QString programme = chercherFichierSuivi("cloudflared.exe");
    if (programme.isEmpty()) programme = QStandardPaths::findExecutable("cloudflared");
    if (programme.isEmpty()) {
        journalEnvoi("Suivi : pas de cloudflared.exe ni de suivi_url.txt -> QR codes valables sur le Wi-Fi de la boutique");
        return;
    }
    if (m_tunnelLance) return;                 // déjà en route
    m_tunnelLance = true;
    auto *tunnel = new QProcess(qApp);         // arrêté automatiquement à la fermeture de l'application
    tunnel->setProcessChannelMode(QProcess::MergedChannels);
    // l'adresse s'affiche AVANT que la liaison avec Cloudflare existe : on ne l'utilise qu'une fois
    // « Registered tunnel connection » reçu (sinon les liens envoyés donnent « site introuvable »)
    auto annoncee = std::make_shared<QString>();
    auto reste = std::make_shared<QByteArray>();   // fin de ligne pas encore reçue (l'adresse peut arriver coupée en deux)
    QObject::connect(tunnel, &QProcess::readyRead, tunnel, [this, tunnel, annoncee, reste] {
        static const QRegularExpression reUrl("https://[-a-z0-9]+\\.trycloudflare\\.com");
        *reste += tunnel->readAll();
        const qsizetype fin = reste->lastIndexOf('\n') + 1;
        const QString sortie = QString::fromUtf8(reste->left(fin));   // seulement des lignes entières
        reste->remove(0, fin);
        // diagnostic : erreurs, avertissements et enregistrement dans envois_clients.log
        for (const QString &ligne : sortie.split('\n', Qt::SkipEmptyParts))
            if (ligne.contains(" ERR ") || ligne.contains(" WRN ") || ligne.contains("Registered")
                || ligne.contains("protocol") || ligne.contains("error", Qt::CaseInsensitive))
                journalEnvoi("cloudflared : " + ligne.trimmed().left(240));
        const QRegularExpressionMatch m = reUrl.match(sortie);
        if (m.hasMatch() && annoncee->isEmpty()) *annoncee = m.captured(0);
        if (!annoncee->isEmpty() && m_urlPublique.isEmpty() && sortie.contains("Registered tunnel connection"))
            attendreAdresse(tunnel, *annoncee, 0);
    });
    QObject::connect(tunnel, &QProcess::finished, tunnel, [this, tunnel] {
        journalEnvoi("Suivi : le tunnel cloudflared s'est arrêté");
        m_urlPublique.clear();
        m_tunnelLance = false;
        tunnel->deleteLater();
    });
    QObject::connect(qApp, &QCoreApplication::aboutToQuit, tunnel, [tunnel] {
        tunnel->kill();
        tunnel->waitForFinished(2000);
    });
    QObject::connect(tunnel, &QProcess::errorOccurred, tunnel, [this, tunnel](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart) return;    // les autres erreurs passent par « finished »
        journalEnvoi("Suivi : cloudflared n'a pas pu démarrer (" + tunnel->errorString() + ")");
        m_tunnelLance = false;
        tunnel->deleteLater();
    });
    // --protocol http2 : liaison en TCP. Par défaut cloudflared utilise QUIC (UDP), souvent bloqué par les box /
    // réseaux d'école : l'adresse s'affiche mais n'existe jamais (DNS_PROBE_FINISHED_NXDOMAIN).
    tunnel->start(programme, {"tunnel", "--no-autoupdate", "--protocol", "http2", "--url",
                              QString("http://127.0.0.1:%1").arg(m_port)});
    journalEnvoi("Suivi : démarrage du tunnel cloudflared...");
}

QString ServeurSuivi::lien(const QString &idCommande) const
{
    if (!m_serveur || idCommande.isEmpty()) return QString();
    if (!m_urlPublique.isEmpty())              // lien internet : marche partout (4G, chez le client...)
        return QString("%1/s/%2/%3").arg(m_urlPublique, idCommande, jeton(idCommande));
    return QString("http://%1:%2/s/%3/%4").arg(m_ip).arg(m_port).arg(idCommande, jeton(idCommande));
}

QString ServeurSuivi::lienPaiement(const QString &idCommande) const
{
    QString l = lien(idCommande);
    return l.replace("/s/" + idCommande + "/", "/p/" + idCommande + "/");
}

// Le client a choisi son moyen de paiement et glissé le bouton : la boutique est prévenue.
// La commande ne passe PAS à « Payé » ici : c'est la boutique qui encaisse et vérifie l'argent.
QString ServeurSuivi::annoncerPaiement(const QString &idCommande, const QByteArray &json)
{
    Commande c;
    if (!c.chercher(idCommande)) return "Cette commande est introuvable.";
    if (c.getStatut() == "Annulée") return "Cette commande a été annulée.";
    if (c.getPaiement() != "En attente" && c.getPaiement() != "À crédit") return "Cette commande est déjà réglée.";
    QString choix;
    const QString erreur = PagePaiement::lireChoix(json, resteDuCmd(c), SEUIL_ESPECES_CMD, &choix);
    if (!erreur.isEmpty()) return erreur;
    if (paiementAnnonce(idCommande) == choix) return QString();        // même réponse : déjà prévenue
    Commande::journaliser(idCommande, "Paiement", ANNONCE_CLIENT + choix);
    if (instance().m_surEvenement) instance().m_surEvenement(idCommande, "paiement");
    return QString();
}

QString ServeurSuivi::lienAchat(const QString &numeroDemande) const
{
    if (!m_serveur || numeroDemande.isEmpty()) return QString();
    if (!m_urlPublique.isEmpty())
        return QString("%1/a/%2/%3").arg(m_urlPublique, numeroDemande, jeton(numeroDemande));
    return QString("http://%1:%2/a/%3/%4").arg(m_ip).arg(m_port).arg(numeroDemande, jeton(numeroDemande));
}

void ServeurSuivi::activerTunnel()
{
    if (m_serveur && m_urlPublique.isEmpty()) demarrerTunnel();
}

QString ServeurSuivi::cheminTunnel()
{
    if (!TUNNEL_ACTIF) return QString();
    QString programme = chercherFichierSuivi("cloudflared.exe");
    if (programme.isEmpty()) programme = QStandardPaths::findExecutable("cloudflared");
    return programme;
}

// Pare-feu Windows : la règle qui laisse entrer les téléphones du même Wi-Fi (port du serveur de suivi)
bool ServeurSuivi::pareFeuAutorise()
{
#ifdef Q_OS_WIN
    QProcess p;
    p.start("netsh", {"advfirewall", "firewall", "show", "rule", "name=DarElSan3aa_suivi"});
    return p.waitForFinished(5000) && p.exitCode() == 0;
#else
    return true;
#endif
}

void ServeurSuivi::autoriserPareFeu()
{
#ifdef Q_OS_WIN
    // netsh demande les droits d'administrateur : Windows affiche sa fenêtre de confirmation
    QProcess::startDetached("powershell.exe", {"-NoProfile", "-WindowStyle", "Hidden", "-Command",
        QString("Start-Process netsh -Verb RunAs -WindowStyle Hidden -ArgumentList 'advfirewall firewall add rule "
                "name=DarElSan3aa_suivi dir=in action=allow protocol=TCP localport=%1 profile=any'")
            .arg(instance().m_port ? instance().m_port : 8088)});
#endif
}

QString ServeurSuivi::lienDevis(const QString &numeroDevis) const
{
    if (!m_serveur || numeroDevis.isEmpty()) return QString();
    if (!m_urlPublique.isEmpty())
        return QString("%1/d/%2/%3").arg(m_urlPublique, numeroDevis, jeton(numeroDevis));
    return QString("http://%1:%2/d/%3/%4").arg(m_ip).arg(m_port).arg(numeroDevis, jeton(numeroDevis));
}

// Le client confirme qu'il a reçu sa commande (depuis la page de suivi, sur son téléphone)
QString ServeurSuivi::confirmerReception(const QString &idCommande, const QByteArray &signaturePng)
{
    // La preuve de livraison est la signature recueillie PAR LE LIVREUR (page du livreur) :
    // le client ne peut plus passer lui-même sa commande à « Livrée » depuis la page de suivi.
    Q_UNUSED(idCommande);
    Q_UNUSED(signaturePng);
    return "La réception se confirme avec le livreur : il vous fait signer sur son téléphone à la livraison.";
}

void ServeurSuivi::repondre(QTcpSocket *socket, const QByteArray &requete)
{
    // première ligne : GET /s/CMD-004/jeton HTTP/1.1   ou   POST /s/CMD-004/jeton/confirmer HTTP/1.1
    const QList<QByteArray> ligne = requete.left(requete.indexOf("\r\n")).split(' ');
    const QString methode = QString::fromLatin1(ligne.value(0));
    const QString chemin = QString::fromLatin1(ligne.value(1));
    const QString requeteUrl = chemin.section('?', 1);          // ?ok=1 après une confirmation
    const QStringList morceaux = chemin.section('?', 0, 0).split('/', Qt::SkipEmptyParts);
    const bool lienValide = morceaux.size() >= 3 && morceaux[0] == "s" && morceaux[1].startsWith("CMD-")
                            && morceaux[2] == jeton(morceaux[1]);
    int code = 200;
    QString html;
    QByteArray typeContenu = "text/html; charset=utf-8";
    QString evenementDevis;                                      // devis confirmé / refusé : prévenir la boutique
    // DEVIS (module Produits) : /d/DV-001/<jeton> (page), POST .../confirmer ou .../refuser
    const bool lienDevisValide = morceaux.size() >= 3 && morceaux[0] == "d" && morceaux[1].startsWith("DV-")
                                 && morceaux[2] == jeton(morceaux[1]);

    // DEMANDE D'ACHAT (module Fournisseurs) : /a/DA-001/<jeton>, POST .../accepter ou .../refuser
    const bool lienAchatValide = morceaux.size() >= 3 && morceaux[0] == "a" && morceaux[1].startsWith("DA-")
                                 && morceaux[2] == jeton(morceaux[1]);
#ifdef AVEC_FOURNISSEUR
    if (morceaux.value(0) == "a") {
        if (!lienAchatValide) {
            code = 404;
            html = pageErreur("Lien de la demande d'achat invalide. Ouvrez à nouveau le lien de l'e-mail.");
        } else if (methode == "POST" && morceaux.size() == 4
                   && (morceaux[3] == "accepter" || morceaux[3] == "refuser")) {
            QString erreur;
            const bool ok = morceaux[3] == "accepter" ? DemandeAchat::accepter(morceaux[1], "Lien", &erreur)
                                                      : DemandeAchat::refuser(morceaux[1], "Lien", &erreur);
            html = ok ? QString("OK") : erreur;
            typeContenu = "text/plain; charset=utf-8";
            if (ok) evenementDevis = morceaux[3] == "accepter" ? "achat-accepte" : "achat-refuse";
        } else if (methode == "GET" && morceaux.size() == 3) {
            DemandeAchat d;
            if (!d.charger(morceaux[1])) {
                code = 404;
                html = pageErreur("Cette demande d'achat n'existe plus. Contactez Dar el San3aa.");
            } else {
                QString message;
                if (requeteUrl == "ok=accepter") message = "Merci ! Votre accord est enregistré : la commande est confirmée.";
                else if (requeteUrl == "ok=refuser") message = "Votre réponse est enregistrée. Merci.";
                html = DemandeAchat::pageWeb(d, QString("/a/%1/%2").arg(morceaux[1], morceaux[2]), message);
            }
        } else {
            code = 405;
            html = pageErreur("Requête non prise en charge.");
        }
    } else
#else
    Q_UNUSED(lienAchatValide);
#endif
    if (morceaux.value(0) == "p") {                              // PAIEMENT : /p/CMD-001/<jeton>, POST .../choisir
        const bool valide = morceaux.size() >= 3 && morceaux[1].startsWith("CMD-") && morceaux[2] == jeton(morceaux[1]);
        Commande c;
        if (!valide || !c.chercher(morceaux[1])) {
            code = 404;
            html = pageErreur("Lien de paiement invalide. Ouvrez à nouveau le bouton de l'e-mail.");
        } else if (methode == "POST" && morceaux.size() == 4 && morceaux[3] == "choisir") {
            const QString erreur = annoncerPaiement(morceaux[1], requete.mid(requete.indexOf("\r\n\r\n") + 4));
            html = erreur.isEmpty() ? QString("OK") : erreur;
            typeContenu = "text/plain; charset=utf-8";
        } else if (methode != "GET" || morceaux.size() != 3) {
            code = 405;
            html = pageErreur("Requête non prise en charge.");
        } else if (c.getStatut() == "Annulée" || c.getPaiement() == "Remboursé") {
            html = pageErreur(QString("La commande %1 a été annulée : il n'y a rien à payer.").arg(c.getId()));
        } else {
            html = PagePaiement::html(donneesRecu(c), QString("/p/%1/%2").arg(morceaux[1], morceaux[2]),
                                      paiementAnnonce(c.getId()), SEUIL_ESPECES_CMD);
        }
    } else if (morceaux.value(0) == "d") {
        if (!lienDevisValide) {
            code = 404;
            html = pageErreur("Lien du devis invalide. Ouvrez à nouveau le lien de l'e-mail.");
        } else if (methode == "POST" && morceaux.size() == 4
                   && (morceaux[3] == "confirmer" || morceaux[3] == "refuser")) {
            QString erreur, idCommande;
            const bool ok = morceaux[3] == "confirmer" ? Devis::confirmer(morceaux[1], "Lien", &idCommande, &erreur)
                                                       : Devis::refuser(morceaux[1], "Lien", &erreur);
            html = ok ? QString("OK") : erreur;
            typeContenu = "text/plain; charset=utf-8";
            if (ok) evenementDevis = morceaux[3] == "confirmer" ? "devis-confirme" : "devis-refuse";
        } else if (methode == "GET" && morceaux.size() == 3) {
            Devis d;
            if (!d.charger(morceaux[1])) {
                code = 404;
                html = pageErreur("Ce devis n'existe plus. Contactez Dar el San3aa.");
            } else {
                QString message;
                if (requeteUrl == "ok=confirmer")
                    message = QString("Merci %1 ! Votre commande est confirmée, nous la préparons.").arg(echapper(d.client));
                else if (requeteUrl == "ok=refuser")
                    message = "Votre réponse est enregistrée. Merci, à bientôt !";
                html = Devis::pageWeb(d, QString("/d/%1/%2").arg(morceaux[1], morceaux[2]), message);
            }
        } else {
            code = 405;
            html = pageErreur("Requête non prise en charge.");
        }
    } else if (lienValide && methode == "POST" && morceaux.size() == 4 && morceaux[3] == "confirmer") {
        // corps : "data:image/png;base64,...." (signature) ou vide
        QByteArray corps = requete.mid(requete.indexOf("\r\n\r\n") + 4).trimmed();
        const int virgule = corps.indexOf(',');
        const QByteArray png = corps.startsWith("data:image/png;base64,")
                                   ? QByteArray::fromBase64(corps.mid(virgule + 1)) : QByteArray();
        const QString erreur = confirmerReception(morceaux[1], png);
        html = erreur.isEmpty() ? QString("OK") : erreur;
        typeContenu = "text/plain; charset=utf-8";
    } else if (lienValide && methode == "POST" && morceaux.size() == 4 && morceaux[3] == "signer-bon") {
        // corps : "data:image/png;base64,...." ou "data:image/jpeg;base64,...." (fichier choisi par le client)
        // le vrai type est revérifié sur les octets du fichier dans signerBonDeCommande()
        const QByteArray corps = requete.mid(requete.indexOf("\r\n\r\n") + 4).trimmed();
        const bool image = corps.startsWith("data:image/png;base64,") || corps.startsWith("data:image/jpeg;base64,");
        const QString erreur = image ? signerBonDeCommande(morceaux[1], QByteArray::fromBase64(corps.mid(corps.indexOf(',') + 1)))
                                     : QString("Seule une image PNG ou JPEG du cachet et de la signature est acceptée.");
        html = erreur.isEmpty() ? QString("OK") : erreur;
        typeContenu = "text/plain; charset=utf-8";
    } else if (morceaux.value(0) == "l" && morceaux.size() >= 3) {
        // page du livreur : /l/<id employé>/<jeton>[/CMD-xxx]
        const int idLivreur = morceaux[1].toInt();
        const QString base = "/l/" + morceaux[1] + "/" + morceaux[2];
        if (idLivreur <= 0 || morceaux[2] != jetonLivreur(idLivreur) || morceaux.size() > 4) {
            code = 404;
            html = pageErreur("Lien du livreur invalide. Demandez un nouveau QR code à la boutique.");
        } else if (methode == "POST" && morceaux.size() == 4) {
            const QString erreur = livrerParLivreur(idLivreur, morceaux[3], requete.mid(requete.indexOf("\r\n\r\n") + 4));
            html = erreur.isEmpty() ? QString("OK") : erreur;
            typeContenu = "text/plain; charset=utf-8";
        } else if (methode != "GET") {
            code = 405;
            html = pageErreur("Requête non prise en charge.");
        } else if (morceaux.size() == 3) {
            html = pageLivreur(idLivreur, base, requeteUrl == "ok=1" ? QString("Livraison enregistrée. Merci !") : QString());
        } else {
            Commande c;
            if (!c.chercher(morceaux[3]) || livreurDeCommande(c.getId()) != idLivreur) {
                code = 404;
                html = pageErreur("Cette commande n'est pas dans vos livraisons.");
            } else if (c.getStatut() != "En cours") {
                html = pageLivreur(idLivreur, base, QString("La commande %1 est déjà « %2 ».").arg(c.getId(), c.getStatut()));
            } else {
                html = pageLivraison(idLivreur, c, base);
            }
        }
    } else if (methode != "GET") {
        code = 405;
        html = pageErreur("Requête non prise en charge.");
    } else if (!lienValide || morceaux.size() != 3) {
        code = 404;
        html = pageErreur("Lien de suivi invalide. Scannez à nouveau le QR code de votre étiquette.");
    } else {
        Commande c;
        if (!c.chercher(morceaux[1])) {
            code = 404;
            html = pageErreur(QString("La commande %1 est introuvable.").arg(echapper(morceaux[1])));
        } else {
            QString message;
            if (requeteUrl == "ok=1")
                message = QString("Merci %1 ! Votre réception est confirmée, la boutique a été prévenue.").arg(echapper(c.getClient()));
            else if (requeteUrl == "bon=1")
                message = QString("Merci %1 ! Votre bon de commande est signé, la boutique a été prévenue.").arg(echapper(c.getClient()));
            html = pageHtml(c, Commande::historique(c.getId()),
                            QString("/s/%1/%2/confirmer").arg(morceaux[1], morceaux[2]), message);
        }
    }
    const QByteArray corps = html.toUtf8();
    const QByteArray statut = code == 200 ? "200 OK" : code == 404 ? "404 Not Found" : "405 Method Not Allowed";
    QByteArray reponse = "HTTP/1.1 " + statut + "\r\n"
                         "Content-Type: " + typeContenu + "\r\n"
                         "Cache-Control: no-store\r\n"
                         "Connection: close\r\n"
                         "Content-Length: " + QByteArray::number(corps.size()) + "\r\n\r\n" + corps;
    socket->write(reponse);
    socket->disconnectFromHost();
    if (!evenementDevis.isEmpty() && m_surEvenement) m_surEvenement(morceaux[1], evenementDevis);
}

QString ServeurSuivi::pageErreur(const QString &message)
{
    return QString("<!doctype html><html lang='fr'><head><meta charset='utf-8'>"
                   "<meta name='viewport' content='width=device-width,initial-scale=1'><title>Suivi de commande</title>"
                   "<style>body{margin:0;font-family:'DS Manrope','Segoe UI',Roboto,Arial,sans-serif;background:#FAF6EF;color:#16363A}"
                   "header{background:#13878A;color:#fff;padding:22px 18px}h1{margin:0;font-family:'DS Playfair',Georgia,serif;font-size:22px}"
                   "p{padding:24px 18px;font-size:16px}</style></head><body>"
                   "<header><h1>DAR EL SAN3AA</h1>Suivi de commande</header><p>%1</p></body></html>")
        .arg(message);
}

QString ServeurSuivi::pageHtml(const Commande &c, const QVector<EvenementCommande> &historique,
                               const QString &lienConfirmation, const QString &bandeau)
{
    const QString statut = c.getStatut();
    const bool annulee = statut == "Annulée";
    // étapes : Préparation -> En cours -> Livrée
    const QStringList etapes = {"Préparation", "En cours", "Livrée"};
    const QStringList libelles = {"En préparation", "Expédiée", "Livrée"};
    const int courante = etapes.indexOf(statut);
    QString frise;
    for (int i = 0; i < etapes.size(); ++i) {
        const QString etat = annulee ? "off" : i < courante ? "fait" : i == courante ? "actuel" : "off";
        frise += QString("<div class='etape %1'><span class='rond'>%2</span><span>%3</span></div>")
                     .arg(etat, i < courante && !annulee ? QString("✓") : QString::number(i + 1), libelles[i]);
        if (i + 1 < etapes.size())
            frise += QString("<div class='trait %1'></div>").arg(!annulee && i < courante ? "fait" : "off");
    }

    QString message;
    if (annulee) message = "Cette commande a été annulée.";
    else if (statut == "Livrée")
        message = QString("Livrée le %1. Merci pour votre confiance !").arg(c.getDateLivraison().toString("dd/MM/yyyy"));
    else if (statut == "En cours")
        message = QString("Votre colis est en route%1. Livraison prévue le <b>%2</b>.")
                      .arg(c.getLivreur().isEmpty() ? QString() : " avec " + echapper(c.getLivreur()),
                           c.getDateLivraison().toString("dd/MM/yyyy"));
    else
        message = QString("Votre commande est en préparation. Livraison prévue le <b>%1</b>.")
                      .arg(c.getDateLivraison().toString("dd/MM/yyyy"));

    QString produits;
    for (const LigneCommande &l : c.getLignes())
        produits += QString("<tr><td>%1</td><td class='d'>%2 paquet%3</td><td class='d'>%4 DT</td></tr>")
                        .arg(echapper(l.nom)).arg(l.quantite).arg(l.quantite > 1 ? "s" : "").arg(dtCmd(l.quantite * l.prix));
    if (c.getRemise() > 0)
        produits += QString("<tr class='remise'><td colspan='2'>Remise fidélité %1 %</td><td class='d'>− %2 DT</td></tr>")
                        .arg(c.getRemise()).arg(dtCmd(c.getMontantRemise()));

    QString suivi;
    for (int i = historique.size() - 1; i >= 0; --i)   // le plus récent en haut
        suivi += QString("<li><b>%1</b> <small>%2</small><br>%3</li>")
                     .arg(echapper(historique[i].action), historique[i].date.toString("dd/MM/yyyy HH:mm"),
                          echapper(historique[i].detail));
    if (suivi.isEmpty())
        suivi = QString("<li><b>Création</b> <small>%1</small><br>Commande enregistrée</li>")
                    .arg(c.getDate().toString("dd/MM/yyyy"));

    // ---- bon de commande : l'entreprise cliente téléverse l'image de son cachet + signature ----
    QString blocBon;
    if (Commande::aSignatureBon(c.getId())) {
        QFile f(Commande::cheminSignatureBon(c.getId()));
        const QByteArray png = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        blocBon = QString("<div class='carte'><h2>Bon de commande</h2>"
                          "<div class='info'><svg width='16' height='16' viewBox='0 0 24 24' style='vertical-align:-3px;margin-right:6px'><path d='M4 12.5l5 5L20 6.5' fill='none' stroke='currentColor' stroke-width='3' stroke-linecap='round' stroke-linejoin='round'/></svg>Signé : cachet et signature reçus par la boutique.</div>"
                          "<img src='data:image/png;base64,%1' alt='Cachet et signature' "
                          "style='max-width:100%;max-height:160px;margin-top:10px;border:1px solid #EAE2D5;border-radius:8px'>"
                          "</div>").arg(QString::fromLatin1(png.toBase64()));
    } else if (statut != "Annulée" && !lienConfirmation.isEmpty()) {
        QString lienBon = lienConfirmation;
        lienBon.replace("/confirmer", "/signer-bon");
        blocBon = PagePaiement::signature(lienBon);
    }

    // ---- confirmation de réception par le client (commande en route) ----
    QString confirmation;
    if (statut == "En cours" && !lienConfirmation.isEmpty()) {
        confirmation = QStringLiteral(
            "<div class='carte'><h2>À la livraison</h2>"
            "<div class='info'>Le livreur vous fera signer sur son téléphone : c'est votre preuve de réception. "
            "Vérifiez le colis avant de signer et signalez-lui tout problème (paquet abîmé ou manquant).</div></div>");
        confirmation.replace("@@LIEN@@", lienConfirmation);
    }

    const QString couleurPaiement = c.getPaiement() == "Payé" ? "#13878A" : "#E2712B";
    QString page = QString(
        "<!doctype html><html lang='fr'><head><meta charset='utf-8'>"
        "<meta name='viewport' content='width=device-width,initial-scale=1'>"
        "<title>Suivi %1</title><style>@@POLICES@@"
        "*{box-sizing:border-box}body{margin:0;font-family:'DS Manrope','Segoe UI',Roboto,Arial,sans-serif;background:#FAF6EF;color:#16363A}"
        "header{background:#13878A;color:#fff;padding:20px 18px 26px}header h1{margin:0;font-size:20px;letter-spacing:.5px}"
        "header .num{font-family:'DS Playfair',Georgia,serif;font-size:28px;font-weight:700;margin-top:8px}header small{color:#E4EFEA}"
        ".carte{background:#fff;margin:14px;border-radius:14px;padding:16px;box-shadow:0 2px 8px rgba(8,125,130,.08)}"
        ".carte h2{font-size:13px;text-transform:uppercase;color:#4B6461;margin:0 0 12px;letter-spacing:.6px}"
        ".frise{display:flex;align-items:center}.etape{display:flex;flex-direction:column;align-items:center;font-size:12px;"
        "gap:6px;width:76px;text-align:center;color:#5AA29B}.rond{width:34px;height:34px;border-radius:50%;display:flex;"
        "align-items:center;justify-content:center;font-weight:700;background:#F3EDE3;color:#5AA29B}"
        ".fait .rond{background:#13878A;color:#fff}.fait{color:#13878A}.actuel .rond{background:#E2712B;color:#fff;"
        "box-shadow:0 0 0 5px #FBEADB}.actuel{color:#E2712B;font-weight:700}"
        ".trait{flex:1;height:3px;background:#F3EDE3;margin-bottom:22px}.trait.fait{background:#13878A}"
        ".msg{margin-top:14px;font-size:15px}.annule{background:#F6E1DA;color:#B4432F;padding:10px;border-radius:8px}"
        "table{width:100%;border-collapse:collapse;font-size:14px}td{padding:7px 0;border-bottom:1px solid #EAE2D5}"
        ".d{text-align:right;white-space:nowrap}.remise td{color:#13878A}"
        ".total{display:flex;justify-content:space-between;font-size:19px;font-weight:700;margin-top:12px}"
        ".pay{color:%2;font-weight:700}ul{list-style:none;margin:0;padding:0 0 0 14px;border-left:2px solid #EAE2D5}"
        "li{margin:0 0 12px;font-size:14px;position:relative}li:before{content:'';position:absolute;left:-21px;top:4px;"
        "width:12px;height:12px;border-radius:50%;background:#13878A}small{color:#5AA29B}"
        ".info{font-size:14px;line-height:1.6}footer{text-align:center;color:#5AA29B;font-size:12px;padding:6px 0 22px}"
        ".ok{margin:14px;background:#E2EEE4;color:#13878A;border-radius:12px;padding:14px;font-weight:700;font-size:15px}"
        "canvas{width:100%;height:auto;border:2px dashed #EAE2D5;border-radius:10px;touch-action:none;background:#fff}"
        ".btns{display:flex;gap:10px;margin-top:12px}button{flex:1;border:none;border-radius:10px;padding:14px;"
        "font-size:16px;font-weight:700;background:#13878A;color:#fff}button.sec{flex:0 0 auto;background:#F3EDE3;color:#13878A}"
        "button:disabled{opacity:.6}"
        "</style></head><body>"
        "<header><h1>DAR EL SAN3AA</h1><div class='num'>%1</div><small>%3 · commandée le %4</small></header>"
        "@@BANDEAU@@"
        "<div class='carte'><h2>Où en est ma commande ?</h2>%5<div class='msg %6'>%7</div></div>"
        "@@BON@@"
        "@@CONFIRMATION@@"
        "<div class='carte info'><h2>Livraison %8</h2>%9<br>Livreur : %10<br>Date prévue : %11</div>"
        "<div class='carte'><h2>Produits</h2><table>%12</table>"
        "<div class='total'><span>Net à payer TTC</span><span>%13 DT</span></div>"
        "<div style='margin-top:6px'>Paiement : <span class='pay'>%14</span></div></div>"
        "<div class='carte'><h2>Historique</h2><ul>%15</ul></div>"
        "<footer>Informations à jour le %16<br>@@MENTIONS@@</footer></body></html>")
        .arg(c.getId(), couleurPaiement, echapper(c.getClient()), c.getDate().toString("dd/MM/yyyy"),
             annulee ? QString() : QString("<div class='frise'>%1</div>").arg(frise),
             annulee ? QString("annule") : QString(), message, c.getNumLivraison(), echapper(c.getAdresse()))
        .arg(echapper(c.getLivreur().isEmpty() ? QString("à affecter") : c.getLivreur()),
             c.getDateLivraison().toString("dd/MM/yyyy"), produits, dtCmd(totalTtcCmd(c)), echapper(c.getPaiement()), suivi,
             QDateTime::currentDateTime().toString("dd/MM/yyyy à HH:mm"));
    // ajoutés après les .arg() : le JavaScript et le bandeau ne doivent pas être lus comme des %1, %2...
    page.replace("@@BANDEAU@@", bandeau.isEmpty() ? QString() : QString("<div class='ok'><svg width='16' height='16' viewBox='0 0 24 24' style='vertical-align:-3px;margin-right:6px'><path d='M4 12.5l5 5L20 6.5' fill='none' stroke='currentColor' stroke-width='3' stroke-linecap='round' stroke-linejoin='round'/></svg>%1</div>").arg(bandeau));
    page.replace("@@POLICES@@", PagePaiement::polices("DS Manrope", "DS Playfair"));
    page.replace("@@BON@@", blocBon);
    page.replace("@@CONFIRMATION@@", confirmation);
    page.replace("@@MENTIONS@@", echapper(Entreprise::mentionsLegales()) + "<br>" + echapper(MENTION_DONNEES_PERSO.arg(Entreprise::EMAIL)));
    return page;
}

void dessinerBonLivraison(QPainter &p, const QSizeF &page, const Commande &c)
{
    p.save();
    p.scale(page.width() / 2100.0, page.height() / 2970.0);   // repère : 2100 x 2970 (A4 en 1/10 mm)
    p.setRenderHint(QPainter::Antialiasing);

    auto police = [](int px, bool gras = false) {
        QFont f("Segoe UI");
        f.setPixelSize(px);
        f.setBold(gras);
        return f;
    };
    const QColor teal("#13878A"), fonce("#0F6F74"), gris("#1DA19F"), clair("#E4EFEA");

    // ---- en-tête ----
    p.fillRect(QRectF(0, 0, 2100, 300), teal);
    p.setPen(Qt::white);
    p.setFont(police(78, true));
    Langue::drawText(p, QRectF(120, 60, 1200, 110), Qt::AlignLeft | Qt::AlignVCenter, "DAR EL SAN3AA");
    p.setFont(police(42));
    Langue::drawText(p, QRectF(120, 170, 1200, 70), Qt::AlignLeft | Qt::AlignVCenter, "Bon de livraison");
    p.setFont(police(40, true));
    Langue::drawText(p, QRectF(1100, 70, 880, 60), Qt::AlignRight | Qt::AlignVCenter, c.getNumLivraison());
    p.setFont(police(34));
    Langue::drawText(p, QRectF(1100, 140, 880, 50), Qt::AlignRight | Qt::AlignVCenter, "Commande " + c.getId());
    Langue::drawText(p, QRectF(1100, 195, 880, 50), Qt::AlignRight | Qt::AlignVCenter,
               "du " + c.getDate().toString("dd/MM/yyyy"));

    // ---- client / livraison ----
    auto bloc = [&](double x, const QString &titre, const QStringList &lignes) {
        p.setPen(gris);
        p.setFont(police(30, true));
        Langue::drawText(p, QRectF(x, 360, 900, 45), Qt::AlignLeft, titre);
        p.setPen(fonce);
        double y = 410;
        for (int i = 0; i < lignes.size(); ++i) {
            p.setFont(police(i == 0 ? 46 : 36, i == 0));
            Langue::drawText(p, QRectF(x, y, 900, 64), Qt::AlignLeft | Qt::AlignVCenter, lignes[i]);
            y += i == 0 ? 70 : 54;
        }
    };
    bloc(120, "CLIENT", {c.getClient(), c.getAdresse()});
    bloc(1100, "LIVRAISON", {c.getLivreur().isEmpty() ? QString("Livreur à affecter") : c.getLivreur(),
                             "Date prévue : " + c.getDateLivraison().toString("dd/MM/yyyy"),
                             "Statut : " + (c.getStatutLivraison().isEmpty() ? c.getStatut() : c.getStatutLivraison())});

    // ---- tableau des produits ----
    double y = 640;
    const double colonnes[] = {120, 800, 1350, 1560, 1780, 1980};   // produit | composition | paquets | prix | total
    p.fillRect(QRectF(100, y, 1900, 70), teal);
    p.setPen(Qt::white);
    p.setFont(police(30, true));
    const QStringList titres = {"Produit", "Composition du paquet", "Paquets", "Prix paquet", "Total"};
    for (int i = 0; i < 5; ++i)
        Langue::drawText(p, QRectF(colonnes[i], y, colonnes[i + 1] - colonnes[i] - 20, 70),
                   (i >= 2 ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter, titres[i]);
    y += 70;
    const QVector<LigneCommande> lignes = c.getLignes();
    const int maxLignes = 16;
    for (int i = 0; i < lignes.size() && i < maxLignes; ++i) {
        const LigneCommande &l = lignes[i];
        if (i % 2) p.fillRect(QRectF(100, y, 1900, 66), QColor("#FAF6EF"));
        p.setPen(fonce);
        p.setFont(police(32));
        QString compo = compositionEnTexteCmd(l.composition);
        compo.replace(";", "  ");
        const QStringList valeurs = {l.nom, compo, QString::number(l.quantite), dtCmd(l.prix), dtCmd(l.quantite * l.prix)};
        for (int k = 0; k < 5; ++k)
            Langue::drawText(p, QRectF(colonnes[k], y, colonnes[k + 1] - colonnes[k] - 20, 66),
                       (k >= 2 ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter,
                       p.fontMetrics().elidedText(valeurs[k], Qt::ElideRight, int(colonnes[k + 1] - colonnes[k] - 20)));
        y += 66;
    }
    if (lignes.size() > maxLignes) {
        p.setPen(gris);
        Langue::drawText(p, QRectF(120, y, 1800, 60), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("… et %1 autre(s) produit(s)").arg(lignes.size() - maxLignes));
        y += 60;
    }
    p.setPen(QPen(QColor("#C4ECE2"), 3));
    p.drawLine(QPointF(100, y + 10), QPointF(2000, y + 10));

    // ---- totaux ----
    y += 40;
    auto ligneTotal = [&](const QString &cle, const QString &valeur, bool fort, const QColor &couleur) {
        p.setPen(fort ? fonce : gris);
        p.setFont(police(fort ? 44 : 34, fort));
        Langue::drawText(p, QRectF(1100, y, 500, 64), Qt::AlignLeft | Qt::AlignVCenter, cle);
        p.setPen(couleur);
        Langue::drawText(p, QRectF(1500, y, 480, 64), Qt::AlignRight | Qt::AlignVCenter, valeur);
        y += fort ? 76 : 58;
    };
    if (c.getRemise() > 0) {
        ligneTotal("Sous-total", dtCmd(c.getTotalBrut()) + " DT", false, fonce);
        ligneTotal(QString("Remise fidélité (%1 %)").arg(c.getRemise()), "- " + dtCmd(c.getMontantRemise()) + " DT",
                   false, QColor("#13878A"));
    }
    ligneTotal("Total HT", dtCmd(c.getTotal()) + " DT", false, fonce);
    ligneTotal(QString("TVA %1 %").arg(qRound(Produit::TAUX_TVA * 100)), dtCmd(tvaCmd(c)) + " DT", false, fonce);
    ligneTotal("Timbre fiscal", dtCmd(Produit::TIMBRE_FISCAL) + " DT", false, fonce);
    p.fillRect(QRectF(1080, y, 920, 80), clair);
    ligneTotal("NET À PAYER TTC", dtCmd(totalTtcCmd(c)) + " DT", true, fonce);
    ligneTotal("Paiement", c.getPaiement(), false,
               c.getPaiement() == "Payé" ? QColor("#13878A") : QColor("#E2712B"));

    // ---- QR code de suivi + signature ----
    const double yBas = 2220;
    QrCode::dessiner(p, QRectF(100, yBas, 520, 520), c.texteSuivi());
    p.setPen(gris);
    p.setFont(police(28));
    Langue::drawText(p, QRectF(100, yBas + 525, 520, 50), Qt::AlignHCenter, "Scannez : suivi de la commande");

    const QRectF cadre(1080, yBas + 40, 920, 460);
    p.setPen(gris);
    p.setFont(police(30, true));
    Langue::drawText(p, QRectF(cadre.left(), yBas - 10, 920, 45), Qt::AlignLeft, "SIGNATURE DU CLIENT À LA RÉCEPTION");
    p.setPen(QPen(QColor("#C4ECE2"), 3));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(cadre, 20, 20);
    const QImage signature(Commande::cheminSignature(c.getId()));
    if (!signature.isNull()) {
        QSizeF t = signature.size();
        t.scale(cadre.size() - QSizeF(60, 60), Qt::KeepAspectRatio);
        p.drawImage(QRectF(cadre.center() - QPointF(t.width() / 2, t.height() / 2), t), signature);
        p.setPen(QColor("#13878A"));
        p.setFont(police(28, true));
        Langue::drawText(p, QRectF(cadre.left(), cadre.bottom() + 10, 920, 45), Qt::AlignRight, "Signé électroniquement");
    } else {
        p.setPen(QColor("#5AA29B"));
        p.setFont(police(32));
        Langue::drawText(p, cadre, Qt::AlignCenter, "(à signer à la réception)");
    }

    // ---- pied de page ----
    p.setPen(QColor("#5AA29B"));
    p.setFont(police(26));
    Langue::drawText(p, QRectF(0, 2900, 2100, 40), Qt::AlignHCenter,
               QString("Dar el San3aa · document généré le %1").arg(QDateTime::currentDateTime().toString("dd/MM/yyyy à HH:mm")));
    p.restore();
}

//  BON DE COMMANDE (envoyé au client par e-mail, avec le QR code de suivi)
//  Exactement la présentation de la pré-facture du module Produits (PreFactureImprimable) :
//  bandeau dégradé + logo + bande orange, cadres Émetteur / Client, tableau à en-tête arrondi,
//  récapitulatif Total HT / TVA 19 % / timbre, encadré Total TTC, cadre « Cachet et signature ».
//  Ici le client est rempli, le tableau contient tous les produits de la commande, et le cadre
//  « Cachet et signature » affiche l'image téléversée par l'entreprise cliente (page de suivi).
void dessinerBonDeCommande(QPainter &p, const QSizeF &page, const Commande &c)
{
    const qreal LARGEUR = 1240, HAUTEUR = 1754;          // A4 à 150 ppp (comme le module Produits)
    p.save();
    p.scale(page.width() / LARGEUR, page.height() / HAUTEUR);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    // mêmes couleurs que dessin:: (module Produits)
    const QColor TEAL("#0F6F74"), TEAL_CLAIR("#13878A"), TEXTE("#16363A"), GRIS("#4B6461"),
        BORD("#C4ECE2"), FOND("#C4ECE2"), ORANGE("#E2712B");
    auto police = [](int px, bool gras = false) {
        QFont f("Segoe UI");
        f.setPixelSize(px);
        f.setBold(gras);
        return f;
    };
    auto couper = [&p](const QString &t, qreal largeur) {
        return p.fontMetrics().elidedText(t, Qt::ElideRight, int(largeur));
    };
    auto dtv = [](double v) { return dtCmd(v) + " DT"; };
    const qreal marge = 70, largeur = LARGEUR - 2 * marge;
    const QDate aujourdhui = QDate::currentDate();

    p.fillRect(QRectF(0, 0, LARGEUR, HAUTEUR), Qt::white);

    // ---- en-tête (identique à la pré-facture) ----
    QLinearGradient degrade(0, 0, LARGEUR, 0);
    degrade.setColorAt(0, TEAL);
    degrade.setColorAt(1, TEAL_CLAIR);
    p.fillRect(QRectF(0, 0, LARGEUR, 190), degrade);
    p.fillRect(QRectF(0, 190, LARGEUR, 8), ORANGE);
    const QPixmap logo(":/icons/logo_blanc.png");
    if (!logo.isNull())
        p.drawPixmap(QRectF(marge - 10, 20, 192, 150), logo, QRectF(logo.rect()));
    p.setPen(Qt::white);
    p.setFont(police(52, true));
    Langue::drawText(p, QRectF(300, 36, 600, 76), Qt::AlignLeft | Qt::AlignVCenter, "BON DE COMMANDE");
    p.setFont(police(21));
    Langue::drawText(p, QRectF(300, 112, 560, 32), Qt::AlignLeft | Qt::AlignVCenter, "Dar el san3aa · Atelier de confection");
    p.setFont(police(20, true));
    Langue::drawText(p, QRectF(LARGEUR - marge - 330, 50, 330, 34), Qt::AlignRight | Qt::AlignVCenter, "N° BC-" + c.getId());
    p.setFont(police(19));
    Langue::drawText(p, QRectF(LARGEUR - marge - 330, 88, 330, 30), Qt::AlignRight | Qt::AlignVCenter,
               "Date : " + c.getDate().toString("dd/MM/yyyy"));
    Langue::drawText(p, QRectF(LARGEUR - marge - 330, 120, 330, 30), Qt::AlignRight | Qt::AlignVCenter,
               "Valable jusqu'au " + aujourdhui.addDays(15).toString("dd/MM/yyyy"));

    // ---- émetteur / client ----
    qreal y = 236;
    auto cadre = [&](const QRectF &r, const QString &titre, const QStringList &lignes) {
        QPainterPath f;
        f.addRoundedRect(r, 14, 14);
        p.fillPath(f, FOND);
        p.setPen(QPen(BORD, 2));
        p.drawPath(f);
        p.setPen(TEAL);
        p.setFont(police(18, true));
        Langue::drawText(p, QRectF(r.left() + 22, r.top() + 14, r.width() - 44, 26), Qt::AlignLeft | Qt::AlignVCenter, titre);
        p.setPen(TEXTE);
        p.setFont(police(18));
        for (int i = 0; i < lignes.size(); ++i)
            Langue::drawText(p, QRectF(r.left() + 22, r.top() + 48 + i * 30, r.width() - 44, 28),
                       Qt::AlignLeft | Qt::AlignVCenter, couper(lignes[i], r.width() - 44));
    };
    const qreal lCadre = (largeur - 30) / 2;
    const QString tel = Commande::telephoneClient(c.getIdClient());
    cadre(QRectF(marge, y, lCadre, 210), "Émetteur",
          {Entreprise::RAISON_SOCIALE, Entreprise::ADRESSE,
           "MF : " + Entreprise::MATRICULE + "  ·  RNE : " + Entreprise::RNE,
           "Tél. : " + Entreprise::TELEPHONE, Entreprise::EMAIL});
    const QString mfClient = matriculeFiscalClient(c.getIdClient());
    cadre(QRectF(marge + lCadre + 30, y, lCadre, 210), "Client",
          {"Nom : " + c.getClient(), "Téléphone : " + (tel.isEmpty() ? QString("—") : tel),
           "Adresse : " + (c.getAdresse().isEmpty() ? QString("—") : c.getAdresse()),
           mfClient.isEmpty() ? QString("MF : — (client particulier)") : "MF : " + mfClient});
    y += 245;

    // ---- commande + livraison ----
    p.setPen(GRIS);
    p.setFont(police(18));
    Langue::drawText(p, QRectF(marge, y, largeur, 26), Qt::AlignLeft | Qt::AlignVCenter,
               QString("Réf. %1  ·  Livraison %2 prévue le %3%4")
                   .arg(c.getId(), c.getNumLivraison(), c.getDateLivraison().toString("dd/MM/yyyy"),
                        c.getLivreur().isEmpty() ? QString() : " · livreur : " + c.getLivreur()));
    y += 40;

    // ---- tableau : produits de la commande (même tableau que « Détail d'un paquet ») ----
    p.setPen(TEAL);
    p.setFont(police(22, true));
    Langue::drawText(p, QRectF(marge, y, largeur, 34), Qt::AlignLeft | Qt::AlignVCenter, "Détail de la commande");
    y += 44;
    const qreal col[] = {marge + 20, marge + 330, marge + 680, marge + 790, marge + 950};   // + fin
    const qreal fin = marge + largeur - 20;
    const qreal hEntete = 44, hl = 56;
    QPainterPath entete;
    entete.addRoundedRect(QRectF(marge, y, largeur, hEntete), 10, 10);
    p.fillPath(entete, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(19, true));
    Langue::drawText(p, QRectF(col[0], y, col[1] - col[0], hEntete), Qt::AlignLeft | Qt::AlignVCenter, "Article");
    Langue::drawText(p, QRectF(col[1], y, col[2] - col[1], hEntete), Qt::AlignLeft | Qt::AlignVCenter, "Composition du paquet");
    Langue::drawText(p, QRectF(col[2], y, col[3] - col[2], hEntete), Qt::AlignRight | Qt::AlignVCenter, "Paquets");
    Langue::drawText(p, QRectF(col[3], y, col[4] - col[3], hEntete), Qt::AlignRight | Qt::AlignVCenter, "Prix paquet");
    Langue::drawText(p, QRectF(col[4], y, fin - col[4], hEntete), Qt::AlignRight | Qt::AlignVCenter, "Montant");
    y += hEntete;
    const QVector<LigneCommande> lignes = c.getLignes();
    const int maxLignes = 9;
    for (int i = 0; i < lignes.size() && i < maxLignes; ++i) {
        const LigneCommande &l = lignes[i];
        if (i % 2) p.fillRect(QRectF(marge, y, largeur, hl), FOND);
        // petite photo de l'article (comme la photo de la pré-facture)
        Produit prod;
        const QPixmap photo = vignetteCmd(prod.charger(l.idProduit) ? prod.image() : QString(), 44);
        p.drawPixmap(QRectF(col[0], y + 6, 44, 44), photo, QRectF(photo.rect()));
        QString compo = compositionEnTexteCmd(l.composition);
        compo.replace(":", " ").replace(";", " · ");
        p.setPen(TEXTE);
        p.setFont(police(19, true));
        Langue::drawText(p, QRectF(col[0] + 56, y, col[1] - col[0] - 66, hl), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(l.nom, col[1] - col[0] - 66));
        p.setFont(police(17));
        Langue::drawText(p, QRectF(col[1], y, col[2] - col[1] - 10, hl), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(compo + QString("  (%1 pcs)").arg(l.pieces()), col[2] - col[1] - 10));
        p.setFont(police(19));
        Langue::drawText(p, QRectF(col[2], y, col[3] - col[2], hl), Qt::AlignRight | Qt::AlignVCenter, QString::number(l.quantite));
        Langue::drawText(p, QRectF(col[3], y, col[4] - col[3], hl), Qt::AlignRight | Qt::AlignVCenter, dtv(l.prix));
        Langue::drawText(p, QRectF(col[4], y, fin - col[4], hl), Qt::AlignRight | Qt::AlignVCenter, dtv(l.quantite * l.prix));
        y += hl;
    }
    if (lignes.size() > maxLignes) {
        p.setPen(GRIS);
        p.setFont(police(18));
        Langue::drawText(p, QRectF(col[0], y, largeur, 40), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("… et %1 autre(s) article(s)").arg(lignes.size() - maxLignes));
        y += 40;
    }
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(marge, y), QPointF(marge + largeur, y));
    y += 40;
    const qreal yBas = y;

    // ---- récapitulatif (à droite, comme la pré-facture) ----
    const double tva = c.getTotal() * Produit::TAUX_TVA;
    const double timbre = Produit::TIMBRE_FISCAL;
    const double ttc = c.getTotal() + tva + timbre;
    const qreal lr = 520, xr = LARGEUR - marge - lr;
    int nbPaquets = 0;
    for (const LigneCommande &l : lignes) nbPaquets += l.quantite;
    QStringList etiquettes = {"Nombre de paquets"}, valeurs = {QString::number(nbPaquets)};
    if (c.getRemise() > 0) {
        etiquettes << "Sous-total" << QString("Remise fidélité %1 %").arg(c.getRemise());
        valeurs << dtv(c.getTotalBrut()) << "− " + dtv(c.getMontantRemise());
    }
    etiquettes << "Total HT" << QString("TVA %1 %").arg(qRound(Produit::TAUX_TVA * 100)) << "Timbre fiscal";
    valeurs << dtv(c.getTotal()) << dtv(tva) << dtv(timbre);
    for (int i = 0; i < etiquettes.size(); ++i) {
        p.setPen(GRIS);
        p.setFont(police(20));
        Langue::drawText(p, QRectF(xr, y, 260, 36), Qt::AlignLeft | Qt::AlignVCenter, etiquettes[i]);
        p.setPen(etiquettes[i].startsWith("Remise") ? QColor("#13878A") : TEXTE);
        p.setFont(police(20, etiquettes[i] == "Total HT"));
        Langue::drawText(p, QRectF(xr + 260, y, lr - 260, 36), Qt::AlignRight | Qt::AlignVCenter, valeurs[i]);
        y += 38;
    }
    y += 10;
    QPainterPath total;
    total.addRoundedRect(QRectF(xr, y, lr, 70), 14, 14);
    p.fillPath(total, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(22, true));
    Langue::drawText(p, QRectF(xr + 22, y, 220, 70), Qt::AlignLeft | Qt::AlignVCenter, "Net à payer TTC");
    p.setFont(police(32, true));
    Langue::drawText(p, QRectF(xr + 200, y, lr - 222, 70), Qt::AlignRight | Qt::AlignVCenter, dtv(ttc));
    y += 82;
    p.setPen(GRIS);
    p.setFont(police(18));
    Langue::drawText(p, QRectF(xr, y, lr, 30), Qt::AlignRight | Qt::AlignVCenter, "Paiement : " + c.getPaiement());

    // ---- cadre « Cachet et signature » (à gauche, comme la pré-facture) ----
    const QRectF signature(marge, yBas, 420, 190);
    p.setPen(QPen(BORD, 2, Qt::DashLine));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(signature, 14, 14);
    p.setPen(GRIS);
    p.setFont(police(18));
    Langue::drawText(p, signature.adjusted(20, 14, -20, -14), Qt::AlignLeft | Qt::AlignTop, "Cachet et signature");
    const QImage cachet(Commande::cheminSignatureBon(c.getId()));
    if (!cachet.isNull()) {
        const QRectF zone = signature.adjusted(20, 44, -20, -14);
        QSizeF t = cachet.size();
        t.scale(zone.size(), Qt::KeepAspectRatio);
        p.drawImage(QRectF(zone.center() - QPointF(t.width() / 2, t.height() / 2), t), cachet);
    } else {
        p.setPen(QColor("#5AA29B"));
        p.setFont(police(15));
        Langue::drawText(p, signature.adjusted(20, 44, -20, -14), Qt::AlignCenter | Qt::TextWordWrap,
                   "À téléverser depuis le lien « Suivre ma commande »\n(image du cachet et de la signature)");
    }

    // ---- QR code de suivi (sous le cadre de signature) ----
    {
        const QRectF zone(marge, yBas + 210, 420, 190);
        QPainterPath f;
        f.addRoundedRect(zone, 14, 14);
        p.fillPath(f, FOND);
        p.setPen(QPen(BORD, 2));
        p.drawPath(f);
        QrCode::dessiner(p, QRectF(zone.left() + 10, zone.top() + 10, 170, 170), c.texteSuivi());
        p.setPen(TEAL);
        p.setFont(police(18, true));
        Langue::drawText(p, QRectF(zone.left() + 190, zone.top() + 22, 215, 28), Qt::AlignLeft | Qt::AlignVCenter,
                   "Suivre ma commande");
        p.setPen(GRIS);
        p.setFont(police(15));
        Langue::drawText(p, QRectF(zone.left() + 190, zone.top() + 56, 215, 120), Qt::AlignLeft | Qt::TextWordWrap,
                   "Scannez le QR code : suivi en direct, signature du bon de commande, "
                   "puis confirmation de la réception.");
    }

    // ---- pied de page ----
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(marge, HAUTEUR - 120), QPointF(LARGEUR - marge, HAUTEUR - 120));
    p.setPen(GRIS);
    p.setFont(police(17));
    Langue::drawText(p, QRectF(marge, HAUTEUR - 114, largeur, 30), Qt::AlignLeft | Qt::AlignVCenter,
               Commande::aSignatureBon(c.getId())
                   ? QString("Bon de commande signé par le client : la commande est confirmée.")
                   : QString("Merci de signer ce bon de commande (cachet et signature) depuis le lien « Suivre ma commande »."));
    Langue::drawText(p, QRectF(marge, HAUTEUR - 84, largeur, 30), Qt::AlignLeft | Qt::AlignVCenter,
               couper("Ce bon de commande n'est pas une facture · montants en dinars tunisiens (DT) · " + Entreprise::RIB, largeur));
    p.setFont(police(15));
    Langue::drawText(p, QRectF(marge, HAUTEUR - 54, largeur, 30), Qt::AlignLeft | Qt::AlignVCenter,
               couper(Entreprise::mentionsLegales(), largeur));
    p.restore();
}

// PDF du bon de commande : dans le dossier « bons_de_commande » à côté de l'exécutable (ou au chemin donné)
QString genererBonDeCommandePdf(const Commande &c, const QString &cheminVoulu)
{
    QString chemin = cheminVoulu;
    if (chemin.isEmpty()) {
        const QString dossier = QCoreApplication::applicationDirPath() + "/bons_de_commande";
        QDir().mkpath(dossier);
        chemin = dossier + QString("/bon_de_commande_%1.pdf").arg(c.getId());
    }
    QPdfWriter pdf(chemin);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
    pdf.setResolution(150);
    pdf.setTitle("Bon de commande BC-" + c.getId());
    pdf.setCreator("Dar el San3aa");
    QPainter p;
    if (!p.begin(&pdf)) return QString();
    dessinerBonDeCommande(p, QSizeF(pdf.width(), pdf.height()), c);
    p.end();
    return QFile::exists(chemin) ? chemin : QString();
}

// Image PNG du QR code de suivi (insérée dans le corps de l'e-mail)
QString genererImageQr(const Commande &c)
{
    const QString dossier = QCoreApplication::applicationDirPath() + "/bons_de_commande";
    QDir().mkpath(dossier);
    const QString chemin = dossier + QString("/qr_%1.png").arg(c.getId());
    QImage image(360, 360, QImage::Format_RGB32);
    image.fill(Qt::white);
    {
        QPainter p(&image);
        QrCode::dessiner(p, QRectF(0, 0, 360, 360), c.texteSuivi());
    }
    return image.save(chemin, "PNG") ? chemin : QString();
}

//  CACHET ET SIGNATURE DU BON DE COMMANDE (téléversés par l'entreprise cliente)
//  Fichier : signatures/BC-CMD-004.png (aucune table : la base n'est pas modifiée)
QString Commande::cheminSignatureBon(const QString &id)
{
    return QCoreApplication::applicationDirPath() + "/signatures/BC-" + id + ".png";
}

bool Commande::aSignatureBon(const QString &id)
{
    return QFile::exists(cheminSignatureBon(id));
}

// On n'accepte QUE l'image d'un cachet / d'une signature :
//   1) un vrai fichier PNG ou JPEG (vérifié sur les premiers octets, pas sur le nom du fichier) ;
//   2) une image lisible, de taille raisonnable (pas une icône, pas une photo de 20 Mpx) ;
//   3) qui ressemble à une signature sur papier : fond clair en majorité, avec un peu d'encre
//      (une photo, une capture d'écran ou une image vide sont refusées) ;
//   4) elle est réenregistrée en PNG propre : rien d'autre que les pixels n'est gardé.
// Retour : "" si l'image est acceptée et enregistrée, sinon le message d'erreur pour le client.
QString ServeurSuivi::signerBonDeCommande(const QString &idCommande, const QByteArray &fichier)
{
    Commande c;
    if (!c.chercher(idCommande)) return "Commande introuvable.";
    if (c.getStatut() == "Annulée") return "Cette commande est annulée : le bon de commande ne peut plus être signé.";
    if (Commande::aSignatureBon(idCommande)) return "Ce bon de commande est déjà signé.";

    QImage finale;
    const QString refus = verifierImageSignature(fichier, &finale);
    if (!refus.isEmpty()) return refus;
    const QString chemin = Commande::cheminSignatureBon(idCommande);
    QDir().mkpath(QFileInfo(chemin).absolutePath());
    if (!finale.save(chemin, "PNG")) return "La signature n'a pas pu être enregistrée.";

    Commande::journaliser(idCommande, "Signature",
                          QString("Bon de commande signé par %1 (cachet et signature téléversés)").arg(c.getClient()));
    if (instance().m_surEvenement) instance().m_surEvenement(idCommande, "bon");
    return QString();
}

QString ServeurSuivi::verifierImageSignature(const QByteArray &fichier, QImage *sortie)
{
    if (fichier.isEmpty()) return "Aucun fichier reçu.";
    if (fichier.size() > TAILLE_MAX_SIGNATURE) return "Image trop lourde (2 Mo au maximum).";
    const bool png = fichier.startsWith(QByteArray("\x89PNG\r\n\x1a\n", 8));
    const bool jpeg = fichier.startsWith(QByteArray("\xFF\xD8\xFF", 3));
    if (!png && !jpeg) return "Seule une image PNG ou JPEG du cachet et de la signature est acceptée.";

    QImage image;
    if (!image.loadFromData(fichier, png ? "PNG" : "JPG") || image.isNull())
        return "Ce fichier n'est pas une image valide.";
    if (image.width() < 120 || image.height() < 60) return "Image trop petite : la signature doit être lisible.";
    if (image.width() > 6000 || image.height() > 6000) return "Image trop grande.";

    // image sur fond blanc (une signature PNG transparente devient noire sur blanc)
    QImage fond(image.size(), QImage::Format_RGB32);
    fond.fill(Qt::white);
    {
        QPainter p(&fond);
        p.drawImage(0, 0, image);
    }
    // analyse sur une version réduite, réglée sur la couleur du papier (scan blanc ou photo un peu grise) :
    //   - papier : la luminosité la plus fréquente (médiane), qui doit être claire ;
    //   - encre  : les pixels nettement plus foncés que le papier (signature, cachet) ;
    //   - une signature = surtout du papier uni + un peu d'encre ; une photo / capture d'écran a
    //     beaucoup de zones foncées ou de couleurs vives partout.
    const QImage petit = fond.scaled(240, 240, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    const qint64 total = qint64(petit.width()) * petit.height();
    QVector<int> luminosites;
    luminosites.reserve(int(total));
    qint64 vives = 0;                                   // pixels très colorés (hors encre bleue / rouge du cachet)
    for (int yy = 0; yy < petit.height(); ++yy)
        for (int xx = 0; xx < petit.width(); ++xx) {
            const QColor px = QColor::fromRgb(petit.pixel(xx, yy));
            luminosites.append(qGray(px.rgb()));
            if (px.hsvSaturation() > 120 && px.value() > 150) ++vives;
        }
    std::vector<int> tri(luminosites.begin(), luminosites.end());
    std::nth_element(tri.begin(), tri.begin() + tri.size() / 2, tri.end());
    const int papier = tri[tri.size() / 2];
    qint64 encre = 0, procheDuPapier = 0;
    for (int lum : luminosites) {
        if (lum < papier - 60) ++encre;
        else if (qAbs(lum - papier) <= 35) ++procheDuPapier;
    }
    if (papier < 150)
        return "Le fond de l'image est trop foncé : envoyez le scan ou la photo de la signature sur papier blanc.";
    if (encre * 1000 < total * 5) return "L'image semble vide : aucune signature n'est visible.";
    if (encre * 100 > total * 35 || procheDuPapier * 100 < total * 55 || vives * 100 > total * 20)
        return "Cette image ne ressemble pas à un cachet / une signature sur papier "
               "(photo ou capture d'écran ?). Envoyez le scan ou la photo de la signature sur papier blanc.";

    // image propre (seuls les pixels sont gardés), au plus 1200 px de large
    if (sortie) *sortie = fond.width() > 1200 ? fond.scaledToWidth(1200, Qt::SmoothTransformation) : fond;
    return QString();
}

// Ce que le reçu animé affiche (commande/recuanime.cpp)
DonneesRecu donneesRecu(const Commande &c)
{
    DonneesRecu d;
    d.client = Client::contact(c.getIdClient(), c.getClient());
    d.commande = c.getId();
    d.facture = ::numeroFacture(c.getId(), false);
    d.paiement = c.getPaiement();
    d.mode = d.paye() ? modePaiementCommande(c.getId()).section(" · ", 0, 0) : QString();
    d.total = resteDuCmd(c);
    d.date = QDate::currentDate();
    for (const LigneCommande &l : c.getLignes())
        d.lignes << qMakePair(QString("%1 × %2").arg(l.nom).arg(l.quantite), dtCmd(l.quantite * l.prix));
    return d;
}

// ---- 1 ter) plafond de crédit dépassé : la commande est refusée, le client peut être prévenu par e-mail ----
//  montant = cette commande (TTC), dette = ce que le client doit déjà (sans cette commande)
QString corpsMailPlafond(const QString &contact, double montant, double dette, double plafond)
{
    const double manque = dette + montant - plafond;      // ce qui dépasse
    auto ligne = [](const QString &cle, double v) {
        return QString("<tr><td style=\"padding:7px 10px;border-bottom:1px solid #EAE2D5\">%1</td>"
                       "<td style=\"padding:7px 10px;border-bottom:1px solid #EAE2D5;text-align:right;white-space:nowrap\">"
                       "<b>%2 DT</b></td></tr>").arg(cle, dtCmd(v));
    };
    // régler l'ancien crédit suffit, sauf si la commande dépasse le plafond à elle seule
    const QString solution = manque <= dette + 0.0005
        ? QString("Pour que cette commande soit acceptée, il vous suffit de régler <b>%1 DT</b> sur vos commandes en cours. "
                  "Vous pouvez aussi la payer directement ou la réduire.").arg(dtCmd(manque))
        : QString("Cette commande dépasse à elle seule votre plafond : vous pouvez la payer directement ou la réduire.");
    return QString("<p>Bonjour <b>%1</b>,</p>"
                   "<p>Nous n'avons pas pu enregistrer votre commande, car vos commandes non payées dépasseraient votre plafond de crédit.</p>"
                   "<table style=\"border-collapse:collapse;width:100%\">%2"
                   "<tr><td style=\"padding:10px;background:#0F6F74;color:#FFFDF8;border-radius:8px 0 0 8px\"><b>Dépassement</b></td>"
                   "<td style=\"padding:10px;text-align:right;background:#0F6F74;color:#FFFDF8;font-size:17px;white-space:nowrap;"
                   "border-radius:0 8px 8px 0\"><b>%3 DT</b></td></tr></table>"
                   "<p style=\"margin-top:16px;padding:12px 14px;background:#E4EFEA;border-radius:10px;color:#0F6F74\">%4</p>")
        .arg(contact.toHtmlEscaped(),
             ligne("Déjà à payer", dette) + ligne("Cette commande (TTC)", montant) + ligne("Votre plafond de crédit", plafond),
             dtCmd(manque), solution);
}

//  PAIEMENT, LIVREUR, FACTURE, CLIENT
//   1. Mode de règlement (Espèces, Chèque, Virement, Traite, Carte / e-dinar) noté dans
//      COMMANDE.MODE_PAIEMENT, avec la référence (n° de chèque, banque...). Espèces au-delà de
//      SEUIL_ESPECES_CMD : l'identité du payeur (CIN ou matricule fiscal) est obligatoire.
//   2. Page du LIVREUR sur son téléphone : il fait signer le client devant lui (preuve de
//      livraison), note qui a reçu le colis, les réserves éventuelles et l'argent encaissé.
//   3. FACTURE : numéro chronologique FA-AAAA-NNNN (jamais réutilisé), MF du client,
//      somme en toutes lettres (la facture elle-même est dessinée par le module Produits).
//   4. Client : CLIENT_INFOS.MATRICULE_FISCAL et CLIENT_INFOS.ACCORD_MARKETING (SMS commerciaux).

// Paiement en espèces d'un professionnel au-delà de 5 000 DT : amende fiscale pour le payeur,
// et le vendeur doit déclarer l'identité du payeur (CIN / MF). On la demande donc toujours.
QStringList modesPaiement()
{
    return {"Espèces", "Chèque", "Virement bancaire", "Traite (effet de commerce)", "Carte bancaire / e-dinar"};
}

QString modePaiementCommande(const QString &idCommande)
{
    QSqlQuery q;
    q.prepare("SELECT MODE_PAIEMENT FROM COMMANDE WHERE ID = :id");
    q.bindValue(":id", idCommande);
    return (q.exec() && q.next()) ? q.value(0).toString() : QString();
}

bool enregistrerModePaiement(const QString &idCommande, const QString &mode)
{
    QSqlQuery q;
    q.prepare("UPDATE COMMANDE SET MODE_PAIEMENT = :m WHERE ID = :id");
    q.bindValue(":m", mode.left(200));
    q.bindValue(":id", idCommande);
    return q.exec();
}

QString controleEspeces(const QString &mode, double montantTtc, const QString &identite)
{
    if (!mode.startsWith("Espèces") || montantTtc <= SEUIL_ESPECES_CMD) return QString();
    if (identite.trimmed().size() < 6)
        return QString("Paiement en espèces de %1 DT (plus de %2 DT) : notez l'identité du payeur "
                       "(n° de CIN ou matricule fiscal). Elle doit figurer dans la déclaration fiscale.\n"
                       "Conseillez plutôt un chèque ou un virement : au-delà de ce montant, le client "
                       "professionnel qui paie en espèces risque une amende fiscale.")
            .arg(dtCmd(montantTtc), dtCmd(SEUIL_ESPECES_CMD));
    return QString();
}

// texte enregistré : « Chèque · n° 1234567 · BIAT » / « Espèces · payeur CIN 01234567 »
QString texteModePaiement(const QString &mode, const QString &reference, const QString &identite)
{
    QString t = mode;
    if (!reference.trimmed().isEmpty()) t += " · " + reference.trimmed();
    if (!identite.trimmed().isEmpty()) t += " · payeur " + identite.trimmed();
    return t;
}

// ---- somme en toutes lettres (factures tunisiennes : « Arrêtée la présente facture à la somme de ») ----
static QString lettresMoinsDeMille(int n)
{
    static const char *unites[] = {"", "un", "deux", "trois", "quatre", "cinq", "six", "sept", "huit", "neuf", "dix",
                                   "onze", "douze", "treize", "quatorze", "quinze", "seize", "dix-sept", "dix-huit",
                                   "dix-neuf"};
    static const char *dizaines[] = {"", "", "vingt", "trente", "quarante", "cinquante", "soixante", "soixante",
                                     "quatre-vingt", "quatre-vingt"};
    QString t;
    const int c = n / 100, r = n % 100;
    if (c > 0) {
        t = c == 1 ? QString("cent") : QString(unites[c]) + " cent";
        if (c > 1 && r == 0) t += "s";
        if (r > 0) t += " ";
    }
    if (r < 20) {
        t += unites[r];
    } else {
        const int d = r / 10;
        int u = r % 10;
        QString dz = dizaines[d];
        if (d == 7 || d == 9) u += 10;                 // soixante-dix, quatre-vingt-dix...
        if (u == 0) {
            if (d == 8) dz += "s";                     // quatre-vingts
            t += dz;
        } else if ((u == 1 || u == 11) && d != 8 && d != 9) {
            t += dz + " et " + unites[u];              // vingt et un, soixante et onze
        } else {
            t += dz + "-" + unites[u];
        }
    }
    return t;
}

static QString nombreEnLettres(qint64 n)
{
    if (n == 0) return "zéro";
    QString t;
    const qint64 millions = n / 1000000, milliers = (n / 1000) % 1000, reste = n % 1000;
    if (millions > 0) t += lettresMoinsDeMille(int(millions)) + (millions > 1 ? " millions " : " million ");
    if (milliers > 0) {
        QString m = lettresMoinsDeMille(int(milliers));
        if (m.endsWith("cents") || m.endsWith("vingts")) m.chop(1);   // « deux cent mille », « quatre-vingt mille »
        t += milliers == 1 ? QString("mille ") : m + " mille ";
    }
    if (reste > 0) t += lettresMoinsDeMille(int(reste));
    return t.trimmed();
}

QString montantEnLettres(double montant)
{
    const qint64 millimes = qRound64(montant * 1000.0);
    const qint64 dinars = millimes / 1000, reste = millimes % 1000;
    QString t = nombreEnLettres(dinars) + (dinars >= 1000000 && dinars % 1000000 == 0 ? " de" : "")
                + (dinars > 1 ? " dinars" : " dinar");
    if (reste > 0) t += " et " + nombreEnLettres(reste) + (reste > 1 ? " millimes" : " millime");
    t[0] = t[0].toUpper();
    return t;
}

// ---- facture : numéro chronologique sans trou ni doublon (FA-2026-0001, FA-2026-0002...) ----
QString numeroFacture(const QString &idCommande, bool creer, QDate *date)
{
    QSqlQuery q;
    q.prepare("SELECT NUM_FACTURE, DATE_FACTURE FROM COMMANDE WHERE ID = :id");
    q.bindValue(":id", idCommande);
    if (q.exec() && q.next() && !q.value(0).toString().isEmpty()) {
        if (date) *date = q.value(1).toDate();
        return q.value(0).toString();
    }
    if (!creer) return QString();
    const QString prefixe = QString("FA-%1-").arg(QDate::currentDate().year());
    for (int essai = 0; essai < 3; ++essai) {          // deux factures en même temps : on réessaie
        QSqlQuery m;
        m.prepare("SELECT NVL(MAX(TO_NUMBER(SUBSTR(NUM_FACTURE, 9))), 0) FROM COMMANDE WHERE NUM_FACTURE LIKE :p");
        m.bindValue(":p", prefixe + "%");
        const int suivant = (m.exec() && m.next()) ? m.value(0).toInt() + 1 : 1;
        const QString numero = prefixe + QString("%1").arg(suivant, 4, 10, QChar('0'));
        QSqlQuery u;
        u.prepare("UPDATE COMMANDE SET NUM_FACTURE = :n, DATE_FACTURE = TRUNC(SYSDATE) "
                  "WHERE ID = :id AND NUM_FACTURE IS NULL");
        u.bindValue(":n", numero);
        u.bindValue(":id", idCommande);
        if (u.exec() && u.numRowsAffected() > 0) {
            if (date) *date = QDate::currentDate();
            Commande::journaliser(idCommande, "Facture", "Facture " + numero + " émise");
            return numero;
        }
    }
    return QString();
}

QString matriculeFiscalClient(const QString &idClient)
{
    if (idClient.isEmpty()) return QString();
    QSqlQuery q;
    q.prepare("SELECT MATRICULE_FISCAL FROM CLIENT_INFOS WHERE ID_CLIENT = :id");
    q.bindValue(":id", idClient);
    return (q.exec() && q.next()) ? q.value(0).toString() : QString();
}

void enregistrerMatriculeFiscalClient(const QString &idClient, const QString &mf)
{
    if (idClient.isEmpty()) return;
    QSqlQuery q;
    q.prepare("MERGE INTO CLIENT_INFOS I USING (SELECT :id AS ID FROM DUAL) S ON (I.ID_CLIENT = S.ID) "
              "WHEN MATCHED THEN UPDATE SET MATRICULE_FISCAL = :mf "
              "WHEN NOT MATCHED THEN INSERT (ID_CLIENT, MATRICULE_FISCAL) VALUES (S.ID, :mf2)");
    q.bindValue(":mf2", mf.trimmed().toUpper().left(30));
    q.bindValue(":mf", mf.trimmed().toUpper().left(30));
    q.bindValue(":id", idClient);
    q.exec();
}

// ---- livreur de la commande (association LIVRER) ----
int livreurDeCommande(const QString &idCommande)
{
    QSqlQuery q;
    q.prepare("SELECT ID_EMPLOYE FROM LIVRER WHERE ID_COMMANDE = :id");
    q.bindValue(":id", idCommande);
    return (q.exec() && q.next()) ? q.value(0).toInt() : 0;
}

QString nomEmploye(int idEmploye)
{
    QSqlQuery q;
    q.prepare("SELECT PRENOM || ' ' || NOM FROM EMPLOYE WHERE ID_EMPLOYE = :id");
    q.bindValue(":id", idEmploye);
    return (q.exec() && q.next()) ? q.value(0).toString() : QString();
}

//  PAGE DU LIVREUR (servie par le serveur de suivi, comme la page du client)
QString ServeurSuivi::jetonLivreur(int idEmploye)
{
    return QString::fromLatin1(QCryptographicHash::hash(secretSuivi() + "livreur:" + QByteArray::number(idEmploye),
                                                        QCryptographicHash::Sha256).toHex().left(16));
}

QString ServeurSuivi::lienLivreur(int idEmploye) const
{
    if (!m_serveur || idEmploye <= 0) return QString();
    const QString base = m_urlPublique.isEmpty() ? QString("http://%1:%2").arg(m_ip).arg(m_port) : m_urlPublique;
    return QString("%1/l/%2/%3").arg(base).arg(idEmploye).arg(jetonLivreur(idEmploye));
}

QString ServeurSuivi::pageLivreur(int idEmploye, const QString &base, const QString &message)
{
    QString html = PagePaiement::entete("Mes livraisons", nomEmploye(idEmploye));
    if (!message.isEmpty()) html += "<p class='info'>" + echapper(message) + "</p>";
    QSqlQuery q;
    q.prepare("SELECT C.ID FROM COMMANDE C JOIN LIVRER L ON L.ID_COMMANDE = C.ID "
              "WHERE L.ID_EMPLOYE = :e AND C.STATUT = 'En cours' ORDER BY C.DATE_LIVRAISON, C.ID");
    q.bindValue(":e", idEmploye);
    int n = 0;
    if (q.exec()) {
        while (q.next()) {
            Commande c;
            if (!c.chercher(q.value(0).toString())) continue;
            ++n;
            const bool aEncaisser = c.getPaiement() == "En attente";
            html += "<a class='fiche' href='" + base + "/" + c.getId() + "'><h2>" + echapper(c.getClient()) + "</h2>"
                    + c.getId() + " · " + echapper(c.getAdresse())
                    + (aEncaisser ? "<p class='montant'>À encaisser : " + dtCmd(resteDuCmd(c)) + " DT</p>"
                                  : "<p class='montant ok'>" + echapper(c.getPaiement()) + " : rien à encaisser</p>")
                    + "</a>";
        }
    }
    if (n == 0) html += "<p class='fiche'>Aucune livraison en cours.</p>";
    return html + "</main></body></html>";
}

QString ServeurSuivi::pageLivraison(int idEmploye, const Commande &c, const QString &base)
{
    Q_UNUSED(idEmploye);
    return PagePaiement::livraison(donneesRecu(c), c.getAdresse(), base, modesPaiement(),
                                   paiementAnnonce(c.getId()).section(" · ", 0, 0), SEUIL_ESPECES_CMD);
}

QString ServeurSuivi::livrerParLivreur(int idEmploye, const QString &idCommande, const QByteArray &json)
{
    Commande c;
    if (!c.chercher(idCommande)) return "Commande introuvable.";
    if (livreurDeCommande(idCommande) != idEmploye) return "Cette commande n'est pas dans vos livraisons.";
    if (c.getStatut() != "En cours") return "Cette commande n'est plus en cours de livraison (" + c.getStatut() + ").";
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    const QString recuPar = o.value("recu").toString().trimmed().left(100);
    const QString reserves = o.value("reserves").toString().trimmed().left(300);
    const QString sig = o.value("signature").toString();
    if (recuPar.isEmpty()) return "Indiquez le nom de la personne qui reçoit le colis.";
    if (!sig.startsWith("data:image/png;base64,")) return "La signature du client est obligatoire.";

    // paiement encaissé par le livreur : contrôlé AVANT de passer la commande à « Livrée »
    const bool paye = o.value("paye").toBool() && c.getPaiement() == "En attente";
    QString mode;
    if (paye) {
        const QString m = o.value("mode").toString();
        if (!modesPaiement().contains(m)) return "Choisissez le mode de paiement.";
        const QString ref = o.value("reference").toString().trimmed().left(80);
        const QString ide = o.value("identite").toString().trimmed().left(40);
        if (m != "Espèces" && ref.isEmpty()) return "Indiquez la référence du paiement (n° de chèque, banque...).";
        const QString refus = controleEspeces(m, resteDuCmd(c), ide);
        if (!refus.isEmpty()) return refus;
        mode = texteModePaiement(m, ref, m == "Espèces" ? ide : QString());
    }

    // 1) signature (preuve de livraison)
    QImage image;
    if (!image.loadFromData(QByteArray::fromBase64(sig.mid(sig.indexOf(',') + 1).toLatin1()), "PNG"))
        return "Signature illisible, recommencez.";
    QImage fond(image.size(), QImage::Format_RGB32);
    fond.fill(Qt::white);
    {
        QPainter p(&fond);
        p.drawImage(0, 0, image);
    }
    const QString chemin = Commande::cheminSignature(idCommande);
    const QString attente = chemin + ".attente";      // définitive seulement quand la commande est vraiment « Livrée »
    QDir().mkpath(QFileInfo(chemin).absolutePath());
    if (!fond.save(attente, "PNG")) return "La signature n'a pas pu être enregistrée.";

    // 2) commande livrée (mêmes règles que dans l'application)
    QString erreur;
    if (!c.changerStatut("Livrée", &erreur)) {
        QFile::remove(attente);
        return erreur;
    }
    QFile::remove(chemin);
    QFile::rename(attente, chemin);
    const QString livreur = nomEmploye(idEmploye);
    Commande::journaliser(idCommande, "Signature",
                          QString("Livrée par %1 · reçue et signée par %2%3")
                              .arg(livreur, recuPar, reserves.isEmpty() ? QString(" · sans réserve") : " · réserves : " + reserves));

    // 3) paiement encaissé à la livraison
    if (paye) {
        c.chercher(idCommande);
        if (c.encaisser(&erreur)) {
            enregistrerModePaiement(idCommande, mode);
            Commande::journaliser(idCommande, "Paiement",
                                  QString("Encaissé par %1 à la livraison : %2 DT TTC · %3").arg(livreur, dtCmd(resteDuCmd(c)), mode));
        } else {
            Commande::journaliser(idCommande, "Paiement", "Encaissement à la livraison non enregistré : " + erreur);
        }
    }
    if (instance().m_surEvenement) instance().m_surEvenement(idCommande, "livreur");
    return QString();
}

//  MODULE COMMANDES - mini-module LIVRAISONS (onglet « Livraisons » de la page Commandes)
//  Comme l'onglet « Ventes » : une ligne par livraison, avec ses étapes cliquables
//     Adresse (carte) › Livreur › En route › Livrée › Encaissée
//  + l'adresse de livraison du formulaire se choisit sur la carte (comme pour les fournisseurs)
//  Base : une seule colonne en plus, COMMANDE.GPS_LIVRAISON ("lat,lon"), ajoutée toute seule.

//  Partie métier : position GPS de l'adresse de livraison
static void preparerBaseLivraisons()
{
    static bool fait = false;
    if (fait || !QSqlDatabase::database().isOpen()) return;
    fait = true;
    QSqlQuery test;
    if (!test.exec("SELECT GPS_LIVRAISON FROM COMMANDE WHERE 1 = 0")) {
        QSqlQuery q;
        if (!q.exec("ALTER TABLE COMMANDE ADD (GPS_LIVRAISON VARCHAR2(40))"))
            qWarning("COMMANDE.GPS_LIVRAISON : %s", qPrintable(q.lastError().text()));
    }
}

QString gpsLivraison(const QString &idCommande)
{
    preparerBaseLivraisons();
    QSqlQuery q;
    q.prepare("SELECT GPS_LIVRAISON FROM COMMANDE WHERE ID = :id");
    q.bindValue(":id", idCommande);
    return (q.exec() && q.next()) ? q.value(0).toString() : QString();
}

// Date prévue, livreur et position de toutes les livraisons : UNE requête pour la liste, au lieu de plusieurs
// par commande
QHash<QString, LivraisonPrevue> Commande::livraisonsPrevues()
{
    preparerBaseLivraisons();
    QHash<QString, LivraisonPrevue> livraisons;
    QSqlQuery q;
    if (q.exec("SELECT C.ID, C.DATE_LIVRAISON, C.GPS_LIVRAISON, L.ID_EMPLOYE FROM COMMANDE C "
               "LEFT JOIN LIVRER L ON L.ID_COMMANDE = C.ID"))
        while (q.next())
            livraisons.insert(q.value(0).toString(), {q.value(1).toDate(), q.value(2).toString(), q.value(3).toInt()});
    return livraisons;
}

bool enregistrerGpsLivraison(const QString &idCommande, const QString &gps)
{
    preparerBaseLivraisons();
    QSqlQuery q;
    q.prepare("UPDATE COMMANDE SET GPS_LIVRAISON = :g WHERE ID = :id");
    q.bindValue(":g", gps.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(gps));
    q.bindValue(":id", idCommande);
    return q.exec();
}

// le livreur de la commande change : COMMANDE.LIVREUR (nom) + association LIVRER
bool changerLivreur(const QString &idCommande, int idEmploye, const QString &nom, QString *erreur)
{
    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();
    QSqlQuery u, d, i;
    u.prepare("UPDATE COMMANDE SET LIVREUR = :n WHERE ID = :id");
    u.bindValue(":n", nom);
    u.bindValue(":id", idCommande);
    d.prepare("DELETE FROM LIVRER WHERE ID_COMMANDE = :id");
    d.bindValue(":id", idCommande);
    i.prepare("INSERT INTO LIVRER (ID_COMMANDE, ID_EMPLOYE) VALUES (:id, :e)");
    i.bindValue(":id", idCommande);
    i.bindValue(":e", idEmploye);
    if (!u.exec() || !d.exec() || !i.exec()) {
        if (erreur) *erreur = (u.lastError().isValid() ? u : d.lastError().isValid() ? d : i).lastError().text();
        db.rollback();
        return false;
    }
    db.commit();
    Commande::journaliser(idCommande, "Livraison", "Livreur affecté : " + nom);
    return true;
}

//  E-mail au LIVREUR quand la commande part (expédiée) ou quand on change de livreur en route :
//  client, téléphone, adresse + itinéraire, paquets, montant TTC à encaisser, lien de sa page
//  (signature du client et paiement depuis son téléphone). Adresse e-mail : fiche employé.
// ce que montre l'animation du livreur
RecuAnime::Trajet trajetLivreur(const Commande &c)
{
    RecuAnime::Trajet t;
    t.commande = c.getId();
    t.client = c.getClient();
    t.adresse = c.getAdresse();
    t.aEncaisser = c.getPaiement() == "En attente";
    t.montant = t.aEncaisser ? QString("À encaisser : %1 DT").arg(QLocale(QLocale::French).toString(resteDuCmd(c), 'f', 3))
                             : c.getPaiement() + " : rien à encaisser";
    return t;
}

// Même style que l'e-mail du client : bandeau turquoise, fil orange, cadres crème, gros boutons pour le téléphone
QString corpsMailLivreur(const Commande &c, const QString &prenom, int idLivreur, bool anime)
{
    double lat = 0, lon = 0;
    const bool surCarte = CarteGps::lirePosition(gpsLivraison(c.getId()), lat, lon);
    const QString itineraire = surCarte ? CarteGps::lienItineraire(lat, lon) : CarteGps::lienRecherche(c.getAdresse());
    const QString page = ServeurSuivi::instance().lienLivreur(idLivreur);
    const QString tel = Commande::telephoneClient(c.getIdClient()).trimmed();
    QString appel = tel;
    appel.remove(QRegularExpression("[^0-9+]"));
    const RecuAnime::Trajet t = trajetLivreur(c);
    // boutons pleine largeur : faciles à toucher dans la voiture
    auto bouton = [](const QString &lien, const QString &texte, const QString &style) {
        return QString("<a href=\"%1\" style=\"display:block;margin:0 0 10px;padding:15px 18px;border-radius:12px;text-align:center;"
                       "text-decoration:none;font-weight:bold;font-size:16px;%3\">%2</a>").arg(lien.toHtmlEscaped(), texte, style);
    };
    auto info = [](const QString &nom, const QString &valeur) {
        return QString("<tr><td style=\"padding:7px 14px 7px 0;color:#4B6461;vertical-align:top;white-space:nowrap\">%1</td>"
                       "<td style=\"padding:7px 0;font-weight:bold\">%2</td></tr>").arg(nom, valeur);
    };
    QString paquets;
    for (const LigneCommande &l : c.getLignes())
        paquets += QString("<tr><td style=\"padding:9px 10px;border-bottom:1px solid #EAE2D5\">%1</td>"
                           "<td style=\"padding:9px 10px;border-bottom:1px solid #EAE2D5;text-align:right\"><b>%2</b></td></tr>")
                       .arg(echapper(l.nom)).arg(l.quantite);
    const QString date = c.getDateLivraison().isValid()
                             ? QLocale(QLocale::French).toString(c.getDateLivraison(), "dddd d MMMM yyyy") : QString("dès que possible");

    QString h = "<div style=\"font-family:'DS Manrope','Segoe UI',Roboto,Arial,sans-serif;color:#16363A;font-size:15px;max-width:560px\">"
                "<div style=\"background:#13878A;color:#FFFDF8;padding:16px 20px;border-radius:10px 10px 0 0;border-bottom:4px solid #E2712B\">"
                "<table cellpadding=\"0\" cellspacing=\"0\"><tr><td style=\"padding-right:14px\">"
                "<img src=\"cid:ic_camion\" width=\"34\" height=\"34\" alt=\"\" style=\"vertical-align:middle;border:0\"></td>"
                "<td style=\"color:#FFFDF8\"><b style=\"font-size:20px\">Dar el San3aa</b><br>Une livraison pour vous</td></tr></table></div>"
                "<div style=\"border:1px solid #EAE2D5;border-top:none;padding:18px 20px;border-radius:0 0 10px 10px;background:#FFFFFF\">";
    if (anime)
        h += QString("<img src=\"cid:trajet\" width=\"%1\" alt=\"%2\" style=\"display:block;width:100%;max-width:%1px;height:auto;"
                     "border:0;margin:0 auto 18px\">").arg(QString::number(RecuAnime::LARGEUR), echapper(t.montant));
    h += QString("<p style=\"margin:0 0 14px\">Bonjour <b>%1</b>,<br>la commande <b>%2</b> est à livrer <b>%3</b>.</p>")
             .arg(echapper(prenom), c.getId(), date);
    h += bouton(itineraire, surCarte ? "Itinéraire jusqu'au client" : "Chercher l'adresse", "background:#13878A;color:#FFFDF8;border:2px solid #13878A");
    if (!appel.isEmpty())
        h += bouton("tel:" + appel, "Appeler le client", "background:#FFFDF8;color:#13878A;border:2px solid #13878A");
    h += "<div style=\"background:#FAF6EF;border:1px solid #EAE2D5;border-radius:12px;padding:10px 16px;margin:16px 0\">"
         "<table cellpadding=\"0\" cellspacing=\"0\" style=\"font-size:15px\">"
         + info("Client", echapper(c.getClient())) + info("Téléphone", tel.isEmpty() ? QString("non renseigné") : echapper(tel))
         + info("Adresse", echapper(c.getAdresse())) + info("Livraison", echapper(c.getNumLivraison())) + "</table></div>";
    h += "<table style=\"border-collapse:collapse;width:100%;font-size:15px\"><tr style=\"background:#F3EDE3;color:#13878A\">"
         "<th style=\"padding:9px 10px;text-align:left\">Produit</th><th style=\"padding:9px 10px;text-align:right\">Paquets</th></tr>"
         + paquets + "</table>";
    h += QString("<div style=\"background:%1;color:%2;border-radius:12px;padding:14px 16px;margin:16px 0;text-align:center;"
                 "font-size:18px;font-weight:bold\">%3</div>")
             .arg(t.aEncaisser ? "#F6EACB" : "#C4ECE2", t.aEncaisser ? "#8A4310" : "#0B5A5C", echapper(t.montant) + (t.aEncaisser ? " TTC" : ""));
    if (!page.isEmpty())
        h += bouton(page + "/" + c.getId(), "Faire signer le client", "background:#E2712B;color:#FFFDF8;border:2px solid #E2712B")
             + "<p style=\"font-size:14px;color:#4B6461;margin:12px 0 0\">À la remise du colis, le client signe sur votre téléphone et vous "
               "notez qui a reçu le colis et le paiement. La boutique est prévenue tout de suite. Ce lien est personnel : ne le partagez pas.</p>";
    return h + "</div></div>";
}

bool executerCmd(const QString &sql)
{
    QSqlQuery q;
    return q.exec(sql);
}

bool existeCmd(const QString &sqlCompte)
{
    QSqlQuery q;
    return q.exec(sqlCompte) && q.next() && q.value(0).toInt() > 0;
}

// HT déjà remboursé par des avoirs sur cette commande
double dejaAvoirHt(const QString &idCommande)
{
    QSqlQuery q;
    q.prepare("SELECT NVL(SUM(MONTANT_HT), 0) FROM AVOIR WHERE ID_COMMANDE = :id");
    q.bindValue(":id", idCommande);
    return (q.exec() && q.next()) ? q.value(0).toDouble() : 0.0;
}

// paquets déjà rendus (avoirs précédents), par produit
QMap<int, int> dejaRendus(const QString &idCommande)
{
    QMap<int, int> r;
    QSqlQuery q;
    q.prepare("SELECT L.ID_PRODUIT, SUM(L.PAQUETS) FROM AVOIR_LIGNE L JOIN AVOIR A ON A.NUM_AVOIR = L.NUM_AVOIR "
              "WHERE A.ID_COMMANDE = :id GROUP BY L.ID_PRODUIT");
    q.bindValue(":id", idCommande);
    if (q.exec())
        while (q.next()) r[q.value(0).toInt()] = q.value(1).toInt();
    return r;
}

QString nouveauNumeroAvoir()
{
    const QString prefixe = QString("AV-%1-").arg(QDate::currentDate().year());
    QSqlQuery m;
    m.prepare("SELECT NVL(MAX(TO_NUMBER(SUBSTR(NUM_AVOIR, 9))), 0) FROM AVOIR WHERE NUM_AVOIR LIKE :p");
    m.bindValue(":p", prefixe + "%");
    const int suivant = (m.exec() && m.next()) ? m.value(0).toInt() + 1 : 1;
    return prefixe + QString("%1").arg(suivant, 4, 10, QChar('0'));
}

namespace {

// ---- couleurs de Dar el San3aa ----
const QColor TURQUOISE("#13878A"), MENTHE("#C4ECE2"), ORANGE("#E2712B"), CREME("#FFFDF8"), ENCRE("#16363A");

// ---- déroulé (secondes) ----
constexpr double GLISSE = 0.9, TRAITE = 1.9, COCHE = 2.7, IMPRIME1 = 3.4, PAUSE = 4.2, IMPRIME2 = 4.55, POSE = 5.5, FIN = 6.3;
constexpr double PAS = 0.06;                 // 16 images par seconde
constexpr int Y_FENTE = 404;                 // la carte et le reçu passent par cette fente

double borne(double v) { return qBound(0.0, v, 1.0); }
double part(double t, double a, double b) { return borne((t - a) / (b - a)); }
double doux(double x) { return x * x * (3 - 2 * x); }
double freine(double x) { return 1 - qPow(1 - x, 3); }

QString montantRecu(double v) { return QLocale(QLocale::French).toString(v, 'f', 3) + " DT"; }

QColor melange(const QColor &a, const QColor &b, double x)
{
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * x), float(a.greenF() + (b.greenF() - a.greenF()) * x),
                            float(a.blueF() + (b.blueF() - a.blueF()) * x));
}

QFont police(int px, QFont::Weight g = QFont::Bold)
{
    QFont f("DS Manrope");
    f.setPixelSize(px);
    f.setWeight(g);
    return f;
}

// texte réduit jusqu'à tenir dans la largeur, puis coupé par « … »
void texte(QPainter &p, const QRectF &r, int alignement, const QString &s, int px, QFont::Weight g, const QColor &c, int mini = 11)
{
    QFont f = police(px, g);
    while (px > mini && QFontMetricsF(f).horizontalAdvance(s) > r.width()) f.setPixelSize(--px);
    p.setFont(f);
    p.setPen(c);
    p.drawText(r, alignement | Qt::TextSingleLine, QFontMetricsF(f).elidedText(s, Qt::ElideRight, r.width() + 1));
}

QColor accent(const DonneesRecu &d) { return d.paye() ? TURQUOISE : ORANGE; }
QColor fondEtat(const DonneesRecu &d) { return d.paye() ? MENTHE : QColor("#F6EACB"); }   // mêmes pastilles que le tableau

QString etat(const DonneesRecu &d)
{
    return d.paye() ? QStringLiteral("Payé") : d.paiement == QStringLiteral("À crédit") ? QStringLiteral("À crédit")
                                                                                         : QStringLiteral("À payer");
}

// zellige de l'application, dessiné en fond d'un panneau
void fondZellige(QPainter &p, const QPainterPath &panneau, int hauteur)
{
    static const QImage zellige = QImage(":/icons/fond.png").copy(912, 0, 96, 96);
    p.fillPath(panneau, QColor("#FBF8F2"));
    if (!zellige.isNull()) {
        p.save();
        p.setClipPath(panneau);
        p.setCompositionMode(QPainter::CompositionMode_Multiply);
        for (int y = 0; y < hauteur; y += 96)
            for (int x = 0; x < RecuAnime::LARGEUR; x += 96) p.drawImage(QRectF(x, y, 96, 96), zellige);
        p.restore();
    }
    p.setPen(QPen(QColor("#EAE2D5"), 1.4));
    p.setBrush(Qt::NoBrush);
    p.drawPath(panneau);
}

// ---- la carte du client (290 × 180) ----
QImage dessinerCarte(const DonneesRecu &d, int k)
{
    QImage im(290 * k, 180 * k, QImage::Format_ARGB32_Premultiplied);
    im.fill(Qt::transparent);
    QPainter p(&im);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.scale(k, k);
    QPainterPath forme;
    forme.addRoundedRect(QRectF(0.5, 0.5, 289, 179), 16, 16);
    QLinearGradient g(0, 0, 290, 180);
    g.setColorAt(0, QColor("#8FE6D2"));
    g.setColorAt(0.45, QColor("#2FA9A4"));
    g.setColorAt(1, QColor("#0B4F56"));
    p.fillPath(forme, g);
    p.save();
    p.setClipPath(forme);
    for (int i = 0; i < 13; ++i) {                          // fils brodés en éventail, points de couture
        QPen fil(QColor(255, 255, 255, i % 3 == 0 ? 120 : 60), i % 3 == 0 ? 1.4 : 0.9);
        if (i % 3 == 0) fil.setDashPattern({5, 3});
        p.setPen(fil);
        const double r = 50 + i * 15;
        p.drawEllipse(QPointF(262, 196), r, r * 0.92);
    }
    p.restore();
    p.setPen(QPen(QColor(255, 255, 255, 110), 1));
    p.drawPath(forme);
    texte(p, QRectF(20, 14, 190, 32), Qt::AlignLeft | Qt::AlignVCenter, "Dar el San3aa", 22, QFont::ExtraBold, QColor("#0B3B40"));
    // puce
    QRectF puce(20, 66, 38, 29);
    QLinearGradient or_(puce.topLeft(), puce.bottomRight());
    or_.setColorAt(0, QColor("#F8E2B4"));
    or_.setColorAt(1, QColor("#CF9A4A"));
    p.setPen(QPen(QColor("#9C6E2C"), 0.8));
    p.setBrush(or_);
    p.drawRoundedRect(puce, 6, 6);
    p.drawLine(QPointF(20, 80.5), QPointF(33, 80.5));
    p.drawLine(QPointF(45, 80.5), QPointF(58, 80.5));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(33, 72, 12, 17), 3, 3);
    p.setPen(QPen(QColor("#0B3B40"), 2, Qt::SolidLine, Qt::RoundCap));
    for (int i = 0; i < 3; ++i) {
        const double r = 6 + i * 5;
        p.drawArc(QRectF(62 - r, 80.5 - r, 2 * r, 2 * r), -40 * 16, 80 * 16);
    }
    texte(p, QRectF(20, 118, 190, 20), Qt::AlignLeft | Qt::AlignVCenter, d.commande, 14, QFont::Bold, QColor("#0B3B40"));
    texte(p, QRectF(20, 140, 190, 24), Qt::AlignLeft | Qt::AlignVCenter, d.client, 17, QFont::Bold, Qt::white);
    const QImage embleme(":/icons/embleme_clair.png");
    if (!embleme.isNull()) p.drawImage(QRectF(228, 122, 44, 42), embleme);
    return im;
}

// ---- le reçu à plat (224 × 332) ----
constexpr int RL = 224, RH = 332;
QImage dessinerRecu(const DonneesRecu &d, int k)
{
    QImage im(RL * k, RH * k, QImage::Format_ARGB32_Premultiplied);
    im.fill(CREME);
    QPainter p(&im);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.scale(k, k);
    p.translate(0, 14);                                     // le haut s'enroule : le titre reste lisible
    const int g = 18, l = RL - 2 * g;
    auto pointilles = [&](double y) {
        p.setPen(QPen(QColor("#B9AE9B"), 1, Qt::DashLine));
        p.drawLine(QPointF(g, y), QPointF(RL - g, y));
    };
    texte(p, QRectF(g, 34, l, 28), Qt::AlignCenter, "Dar el San3aa", 21, QFont::ExtraBold, ENCRE);
    texte(p, QRectF(g, 61, l, 18), Qt::AlignCenter,
          (d.facture.isEmpty() ? d.commande : d.facture) + " · " + d.date.toString("dd/MM/yyyy"), 12, QFont::Medium, QColor("#5D6E6C"));
    pointilles(87);
    double y = 94;
    const int montrees = d.lignes.size() > 3 ? 2 : int(d.lignes.size());
    for (int i = 0; i < montrees; ++i, y += 22) {
        texte(p, QRectF(g, y, l - 78, 20), Qt::AlignLeft | Qt::AlignVCenter, d.lignes[i].first, 13, QFont::Medium, ENCRE, 12);
        texte(p, QRectF(RL - g - 74, y, 74, 20), Qt::AlignRight | Qt::AlignVCenter, d.lignes[i].second, 13, QFont::Bold, ENCRE);
    }
    if (montrees < d.lignes.size())
        texte(p, QRectF(g, y, l, 20), Qt::AlignLeft | Qt::AlignVCenter,
              QString("+ %1 autres articles").arg(d.lignes.size() - montrees), 12, QFont::Medium, QColor("#5D6E6C"));
    pointilles(166);
    texte(p, QRectF(g, 173, 72, 30), Qt::AlignLeft | Qt::AlignVCenter, "Total TTC", 13, QFont::Bold, ENCRE);
    texte(p, QRectF(g + 70, 173, l - 70, 30), Qt::AlignRight | Qt::AlignVCenter, montantRecu(d.total), 21, QFont::ExtraBold, ENCRE);
    texte(p, QRectF(g, 205, l - 84, 22), Qt::AlignLeft | Qt::AlignVCenter,
          d.paye() ? (d.mode.isEmpty() ? QStringLiteral("Réglé") : d.mode) : QStringLiteral("TTC, timbre inclus"), 12, QFont::Medium,
          QColor("#5D6E6C"), 10);
    const QRectF badge(RL - g - 76, 205, 76, 22);
    p.setPen(Qt::NoPen);
    p.setBrush(d.paye() ? QColor("#BDEFE2") : QColor("#FBE0BE"));
    p.drawRoundedRect(badge, 5, 5);
    texte(p, badge, Qt::AlignCenter, etat(d).toUpper(), 12, QFont::ExtraBold, d.paye() ? QColor("#0B5A5C") : QColor("#8A4310"));
    // code-barres décoratif, toujours le même pour une commande
    quint32 graine = 2166136261u;
    for (const QChar c : d.commande) graine = (graine ^ c.unicode()) * 16777619u;
    p.setPen(Qt::NoPen);
    p.setBrush(ENCRE);
    for (double x = g; x < RL - g - 3;) {
        graine = graine * 1664525u + 1013904223u;
        const double e = 1 + (graine >> 28) % 3;
        p.drawRect(QRectF(x, 240, e, 36));
        x += e + 1 + (graine >> 24) % 3;
    }
    texte(p, QRectF(g, 279, l, 16), Qt::AlignCenter, d.commande, 11, QFont::Medium, QColor("#5D6E6C"));
    return im;
}

// Le papier sort de la fente (y = 0) sur « sorti » pixels ; son extrémité s'enroule vers l'avant.
// Chaque bande de papier suit un cylindre : on voit la face, puis le dos quand l'angle dépasse 90°.
void dessinerPapier(QPainter &p, const QImage &recu, int k, double sorti, double angleMax, double balance)
{
    const double r = 20, arc = qMin(sorti, r * angleMax), plat = sorti - arc;
    p.save();
    p.shear(0, balance);                                    // le papier penche un peu
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(22, 54, 58, 9));                      // ombre douce : le reçu se détache du fond clair
    for (int i = 1; i <= 7; ++i) p.drawRoundedRect(QRectF(-RL / 2.0 - i, -sorti + arc * 0.7 - i + 5, RL + 2 * i, sorti + i), i, i);
    auto bande = [&](double y, double h, double source, double ech, double lumiere, bool dos) {
        const double w = RL * ech;
        const QRectF cible(-w / 2, -y, w, h);
        if (dos) p.fillRect(cible, QColor("#F4EDDF"));
        else p.drawImage(cible, recu, QRectF(0, source * k, RL * k, qMax(1.0, k * 1.0)));
        if (lumiere < 0) p.fillRect(cible, QColor(60, 42, 20, int(-lumiere * 255)));
        else if (lumiere > 0) p.fillRect(cible, QColor(255, 255, 255, int(lumiere * 255)));
    };
    // partie droite, en une fois (texte net), avec un léger bombé
    if (plat > 0) {
        const QRectF cible(-RL / 2.0, -plat, RL, plat + 12);
        p.drawImage(cible, recu, QRectF(0, arc * k, RL * k, (plat + 12) * k));
        QLinearGradient v(cible.topLeft(), cible.topRight());
        v.setColorAt(0, QColor(60, 42, 20, 46));
        v.setColorAt(0.16, QColor(60, 42, 20, 0));
        v.setColorAt(0.8, QColor(60, 42, 20, 0));
        v.setColorAt(1, QColor(60, 42, 20, 60));
        p.fillRect(cible, v);
        QLinearGradient bas(0, -26, 0, 0);                  // ombre au ras de la fente
        bas.setColorAt(0, QColor(20, 20, 20, 0));
        bas.setColorAt(1, QColor(20, 20, 20, 110));
        p.fillRect(QRectF(-RL / 2.0, -qMin(26.0, plat), RL, qMin(26.0, plat) + 12), bas);
    }
    // partie enroulée, de la base vers le bout
    for (double s = 0; s < arc; s += 0.5) {
        const double a = s / r, y = plat + r * qSin(a);
        const bool dos = a > M_PI / 2;
        const double ombre = dos ? 0.30 * (1 - borne((a - M_PI / 2) / 0.9)) - 0.02 : -0.30 * qPow(a / (M_PI / 2), 2);
        bande(y + 0.5, 1.3, sorti - (plat + s), 1 + 0.055 * (1 - qCos(a)) / 2, ombre, dos);
    }
    if (arc > r * M_PI / 2) {                               // ombre portée du rouleau sur la feuille
        const double y = plat + r * qSin(arc / r);
        QLinearGradient o(0, -y, 0, -y + 12);
        o.setColorAt(0, QColor(60, 42, 20, 90));
        o.setColorAt(1, QColor(60, 42, 20, 0));
        p.fillRect(QRectF(-RL / 2.0, -y + 0.8, RL, 12), o);
    }
    p.restore();
}

void coche(QPainter &p, const QPointF &c, double taille, double x, const QColor &coul, double ep)
{
    const QPointF a = c + QPointF(-0.5, 0.02) * taille, b = c + QPointF(-0.12, 0.38) * taille, d = c + QPointF(0.52, -0.36) * taille;
    p.setPen(QPen(coul, ep, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    QPainterPath t(a);
    t.lineTo(a + (b - a) * borne(x / 0.4));
    if (x > 0.4) t.lineTo(b + (d - b) * borne((x - 0.4) / 0.6));
    p.drawPath(t);
}

struct Decor { QImage carte, recu; };
constexpr int K = 2;                                        // dessiné en double puis réduit : bords lisses

QImage composer(const DonneesRecu &d, const Decor &dec, double t)
{
    using namespace RecuAnime;
    const QColor acc = accent(d);
    QImage im(LARGEUR * K, HAUTEUR * K, QImage::Format_RGB32);
    QPainter p(&im);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    p.scale(K, K);
    p.fillRect(0, 0, LARGEUR, HAUTEUR, QColor("#FAF6EF"));
    QPainterPath panneau;
    panneau.addRoundedRect(QRectF(14, 14, LARGEUR - 28, HAUTEUR - 28), 30, 30);
    fondZellige(p, panneau, HAUTEUR);
    p.setPen(Qt::NoPen);
    p.setBrush(ORANGE);
    p.drawRoundedRect(QRectF(218, 30, 44, 4), 2, 2);

    // halo pendant le traitement et la coche
    const double halo = doux(part(t, TRAITE - 0.2, TRAITE + 0.2)) * (1 - doux(part(t, IMPRIME1 - 0.25, IMPRIME1 + 0.1)));
    const QPointF centre(240, 215);
    if (halo > 0.01) {
        QColor h = t < COCHE ? TURQUOISE : acc;
        for (int i = 4; i >= 0; --i) {
            h.setAlphaF(float(halo * 0.045));
            p.setBrush(h);
            p.setPen(Qt::NoPen);
            p.drawEllipse(centre, 50 + i * 19, 50 + i * 19);
        }
        if (t < COCHE) {
            p.setPen(QPen(QColor(19, 135, 138, int(45 * halo)), 5));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(centre, 36, 36);
            QColor a = TURQUOISE;
            a.setAlphaF(float(halo));
            p.setPen(QPen(a, 5, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(QRectF(centre.x() - 36, centre.y() - 36, 72, 72), int(-(t - TRAITE) * 520 * 16), 100 * 16);
        } else {
            const double x = part(t, COCHE, COCHE + 0.4);
            const double gonfle = 1 + 0.12 * qSin(M_PI * borne(x * 1.2));
            QColor a = acc;
            a.setAlphaF(float(halo));
            p.setPen(QPen(a, 4, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            p.drawArc(QRectF(centre.x() - 40 * gonfle, centre.y() - 40 * gonfle, 80 * gonfle, 80 * gonfle), 90 * 16,
                      int(-360 * 16 * freine(x)));
            if (d.paye()) coche(p, centre, 40 * gonfle, x, a, 5);
            else {
                QColor c = acc;
                c.setAlphaF(float(halo * x));
                texte(p, QRectF(centre.x() - 40, centre.y() - 24, 80, 48), Qt::AlignCenter, "DT", 27, QFont::ExtraBold, c);
            }
        }
    }

    // terminal : partie arrière avec la fente
    QLinearGradient arr(0, 378, 0, 430);
    arr.setColorAt(0, QColor("#1B8C90"));
    arr.setColorAt(1, QColor("#0B5A5E"));
    p.setPen(QPen(QColor("#3FA6A8"), 1));
    p.setBrush(arr);
    p.drawRoundedRect(QRectF(44, 378, 392, 90), 20, 20);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#063236"));
    p.drawRoundedRect(QRectF(78, 392, 324, 18), 7, 7);

    p.save();
    p.setClipRect(QRectF(0, 0, LARGEUR, Y_FENTE + 6));
    // la carte descend dans la fente
    const double g = doux(part(t, GLISSE, TRAITE));
    if (g < 0.999) {
        p.save();
        p.translate(240, 278 + g * 232);
        p.rotate(-5 * (1 - borne(g * 2.6)));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(22, 54, 58, 38));
        p.drawRoundedRect(QRectF(-141, -82, 290, 180), 16, 16);
        p.drawImage(QRectF(-145, -90, 290, 180), dec.carte);
        p.restore();
    }
    // le reçu s'imprime en deux fois
    if (t > IMPRIME1) {
        const double x = 0.52 * freine(part(t, IMPRIME1, PAUSE)) + 0.48 * freine(part(t, IMPRIME2, POSE));
        const double sorti = 8 + x * (RH - 14);
        const double ressort = qExp(-3.2 * qMax(0.0, t - POSE)) * qCos(11 * (t - POSE));
        const double bouge = t < POSE ? qSin(t * 7.5) : ressort * qSin(POSE * 7.5);
        const double angle = 2.45 + 0.28 * bouge;
        p.save();
        p.translate(240, Y_FENTE + 4);
        dessinerPapier(p, dec.recu, K, sorti, angle, 0.018 + 0.016 * bouge);
        p.restore();
    }
    p.restore();

    // terminal : façade
    QLinearGradient fac(0, 408, 0, 566);
    fac.setColorAt(0, QColor("#1E9396"));
    fac.setColorAt(0.12, QColor("#13878A"));
    fac.setColorAt(1, QColor("#0F6F74"));
    p.setPen(QPen(QColor("#4FB3B4"), 1.2));
    p.setBrush(fac);
    p.drawRoundedRect(QRectF(34, 408, 412, 156), 30, 30);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#0B5A5E"));
    for (const QPointF &v : {QPointF(52, 426), QPointF(428, 426), QPointF(52, 546), QPointF(428, 546)}) p.drawEllipse(v, 3, 3);
    const double fini = doux(part(t, COCHE, COCHE + 0.3));
    p.setBrush(melange(ORANGE, d.paye() ? MENTHE : QColor("#F6EACB"), fini));
    p.drawRoundedRect(QRectF(212, 420, 56, 5), 2.5, 2.5);

    // bouton glissière
    const QRectF glissiere(62, 438, 356, 100);
    p.setPen(QPen(QColor("#0B5A5E"), 2));
    p.setBrush(QColor("#FFFDF8"));
    p.drawRoundedRect(glissiere, 50, 50);
    const double xb = glissiere.left() + 50 + g * (glissiere.width() - 100);
    const QRectF plein(glissiere.left() + 6, glissiere.top() + 6, xb - glissiere.left() - 6 + 44, 88);
    QLinearGradient rempli(plein.topLeft(), plein.topRight());
    rempli.setColorAt(0, melange(QColor("#E2F3EE"), fondEtat(d), fini));
    rempli.setColorAt(1, melange(QColor("#C4ECE2"), fondEtat(d), fini));
    p.setPen(Qt::NoPen);
    p.setBrush(rempli);
    p.drawRoundedRect(plein, 44, 44);
    const QRectF libelle(80, 438, 234, 100), libelle0(166, 438, 236, 100);
    auto opaque = [](QColor c, double a) { c.setAlphaF(float(borne(a))); return c; };
    if (g < 0.35)
        texte(p, libelle0, Qt::AlignCenter, montantRecu(d.total), 25, QFont::Bold, opaque(ENCRE, 1 - g / 0.35));
    if (t >= TRAITE - 0.1 && fini < 1)
        texte(p, libelle, Qt::AlignCenter, QStringLiteral("Traitement…"), 22, QFont::Bold,
              opaque(ENCRE, part(t, TRAITE - 0.1, TRAITE + 0.1) * (1 - fini * 2)));
    if (fini > 0)
        texte(p, libelle, Qt::AlignCenter, etat(d) + " · " + montantRecu(d.total), 24, QFont::ExtraBold, opaque(d.paye() ? QColor("#0B5A5C") : QColor("#8A4310"), fini * 2 - 1));
    // curseur rond
    QRadialGradient rond(QPointF(xb - 12, 474), 62);
    const QColor cur = melange(ORANGE, acc, fini);
    rond.setColorAt(0, melange(cur, Qt::white, 0.28));
    rond.setColorAt(1, cur);
    p.setPen(QPen(melange(cur, Qt::black, 0.18), 1.2));
    p.setBrush(rond);
    p.drawEllipse(QPointF(xb, 488), 41, 41);
    if (d.paye() && fini > 0.5) coche(p, QPointF(xb, 488), 25, part(t, COCHE + 0.15, COCHE + 0.5), Qt::white, 4);
    else {
        p.setPen(QPen(Qt::white, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(xb - 12, 488), QPointF(xb + 12, 488));
        p.drawPolyline(QPolygonF({QPointF(xb + 3, 479), QPointF(xb + 12, 488), QPointF(xb + 3, 497)}));
    }
    p.end();
    return im.scaled(LARGEUR, HAUTEUR, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
}

//  ÉCRITURE DU GIF (Qt sait lire les GIF mais pas les écrire)
//    palette commune de 255 couleurs (coupe médiane) + 1 transparente ; chaque image ne garde que ce qui change
inline int cle(QRgb c) { return (qRed(c) >> 2) << 12 | (qGreen(c) >> 2) << 6 | (qBlue(c) >> 2); }

QList<QRgb> palette(const std::vector<QImage> &images)
{
    std::vector<quint32> compte(1 << 18, 0);
    for (const QImage &im : images)
        for (int y = 0; y < im.height(); ++y) {
            const auto *l = reinterpret_cast<const QRgb *>(im.constScanLine(y));
            for (int x = 0; x < im.width(); ++x) ++compte[cle(l[x])];
        }
    struct Point { int v[3]; double poids; };
    std::vector<Point> pts;
    for (int i = 0; i < (1 << 18); ++i)
        if (compte[i]) pts.push_back({{((i >> 12) << 2) + 2, ((i >> 6 & 63) << 2) + 2, ((i & 63) << 2) + 2}, qSqrt(double(compte[i]))});
    struct Boite { int a, b; double score; int axe; };
    auto boite = [&](int a, int b) {
        Boite r{a, b, 0, 0};
        double poids = 0;
        for (int c = 0; c < 3; ++c) {
            double s = 0, s2 = 0, w = 0;
            for (int i = a; i < b; ++i) { s += pts[i].v[c] * pts[i].poids; s2 += double(pts[i].v[c]) * pts[i].v[c] * pts[i].poids; w += pts[i].poids; }
            const double var = w > 0 ? s2 - s * s / w : 0;
            if (var > r.score) { r.score = var; r.axe = c; }
            poids = w;
        }
        Q_UNUSED(poids)
        return r;
    };
    std::vector<Boite> bs{boite(0, int(pts.size()))};
    while (bs.size() < 255) {
        auto it = std::max_element(bs.begin(), bs.end(), [](const Boite &x, const Boite &y) { return x.score < y.score; });
        if (it->score <= 0 || it->b - it->a < 2) break;
        const Boite b = *it;
        std::sort(pts.begin() + b.a, pts.begin() + b.b, [&](const Point &x, const Point &y) { return x.v[b.axe] < y.v[b.axe]; });
        double total = 0, s = 0;                            // coupe à la moyenne : aplats et dégradés bien séparés
        for (int i = b.a; i < b.b; ++i) { total += pts[i].poids; s += pts[i].v[b.axe] * pts[i].poids; }
        int m = b.a;
        while (m < b.b && pts[m].v[b.axe] <= s / total) ++m;
        m = qBound(b.a + 1, m, b.b - 1);
        *it = boite(b.a, m);
        bs.push_back(boite(m, b.b));
    }
    QList<QRgb> res;
    for (const Boite &b : bs) {
        double v[3] = {0, 0, 0}, w = 0;
        for (int i = b.a; i < b.b; ++i) { for (int c = 0; c < 3; ++c) v[c] += pts[i].v[c] * pts[i].poids; w += pts[i].poids; }
        if (w > 0) res << qRgb(int(v[0] / w), int(v[1] / w), int(v[2] / w));
    }
    return res;
}

void lzw(QByteArray &s, const std::vector<uchar> &px)
{
    s.append(char(8));
    QByteArray donnees;
    quint32 tampon = 0;
    int bits = 0, taille = 9, suivant = 258;
    auto code = [&](int c) {
        tampon |= quint32(c) << bits;
        bits += taille;
        while (bits >= 8) { donnees.append(char(tampon & 255)); tampon >>= 8; bits -= 8; }
    };
    std::vector<qint16> table(4096 * 256, -1);
    code(256);
    int courant = px[0];
    for (size_t i = 1; i < px.size(); ++i) {
        qint16 &c = table[size_t(courant) * 256 + px[i]];
        if (c >= 0) { courant = c; continue; }
        code(courant);
        if (suivant < 4096) {
            c = qint16(suivant);
            if (suivant == (1 << taille)) ++taille;
            ++suivant;
        } else {
            code(256);
            std::fill(table.begin(), table.end(), qint16(-1));
            taille = 9;
            suivant = 258;
        }
        courant = px[i];
    }
    code(courant);
    code(257);
    if (bits > 0) donnees.append(char(tampon & 255));
    for (int i = 0; i < donnees.size(); i += 255) {
        const QByteArray bloc = donnees.mid(i, 255);
        s.append(char(bloc.size()));
        s.append(bloc);
    }
    s.append(char(0));
}

void mot(QByteArray &s, int v) { s.append(char(v & 255)); s.append(char(v >> 8 & 255)); }

bool encoderGif(const std::vector<QImage> &images, const std::vector<int> &durees, const QString &chemin);

// ---- trajet du livreur ----
constexpr double DEPART = 0.6, ARRIVEE = 2.9, COLIS = 3.0, BILAN = 3.4, FIN_TRAJET = 4.1;
double route(double x) { return 214 + 9 * qSin((x - 60) / 58.0); }

void dessinerCamion(QPainter &p, double x)
{
    p.save();
    p.translate(x, route(x));
    p.rotate(qRadiansToDegrees(qAtan(9 / 58.0 * qCos((x - 60) / 58.0))));
    p.scale(1.2, 1.2);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(22, 54, 58, 30));
    p.drawEllipse(QRectF(-50, -5, 104, 9));
    p.setBrush(TURQUOISE);                                  // caisse
    p.drawRoundedRect(QRectF(-48, -62, 64, 50), 6, 6);
    p.setBrush(ORANGE);
    p.drawRect(QRectF(-48, -24, 64, 5));
    static const QImage embleme = QImage(":/icons/embleme_clair.png").scaledToWidth(38, Qt::SmoothTransformation);
    if (!embleme.isNull()) p.drawImage(QRectF(-32, -58, 32, 32.0 * embleme.height() / qMax(1, embleme.width())), embleme);
    QPainterPath cabine;                                    // cabine
    cabine.moveTo(18, -48);
    cabine.lineTo(34, -48);
    cabine.quadTo(40, -48, 43, -42);
    cabine.lineTo(49, -30);
    cabine.quadTo(52, -28, 52, -23);
    cabine.lineTo(52, -12);
    cabine.lineTo(18, -12);
    cabine.closeSubpath();
    p.setBrush(QColor("#0F6F74"));
    p.drawPath(cabine);
    QPainterPath vitre;
    vitre.moveTo(24, -43);
    vitre.lineTo(34, -43);
    vitre.lineTo(41, -29);
    vitre.lineTo(24, -29);
    vitre.closeSubpath();
    p.setBrush(MENTHE);
    p.drawPath(vitre);
    for (double r : {-30.0, 34.0}) {                        // roues : les rayons tournent avec la distance
        p.save();
        p.translate(r, -10);
        p.setBrush(ENCRE);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(0, 0), 11, 11);
        p.setBrush(CREME);
        p.drawEllipse(QPointF(0, 0), 5.5, 5.5);
        p.rotate(qRadiansToDegrees(x / 13.2));
        p.setPen(QPen(ENCRE, 1.6));
        p.drawLine(QPointF(-5, 0), QPointF(5, 0));
        p.drawLine(QPointF(0, -5), QPointF(0, 5));
        p.restore();
    }
    p.restore();
}

QImage composerTrajet(const RecuAnime::Trajet &d, double t)
{
    using namespace RecuAnime;
    QImage im(LARGEUR, HAUTEUR_TRAJET, QImage::Format_RGB32);
    im.fill(QColor("#FFFFFF"));
    QPainter p(&im);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    QPainterPath panneau;
    panneau.addRoundedRect(QRectF(1, 1, LARGEUR - 2, HAUTEUR_TRAJET - 2), 20, 20);
    fondZellige(p, panneau, HAUTEUR_TRAJET);

    texte(p, QRectF(28, 22, 424, 30), Qt::AlignLeft | Qt::AlignVCenter, "Livraison " + d.commande, 23, QFont::ExtraBold, TURQUOISE);
    texte(p, QRectF(28, 52, 424, 24), Qt::AlignLeft | Qt::AlignVCenter, d.client + " · " + d.adresse, 16, QFont::DemiBold, ENCRE);

    const double x0 = 62, xBut = 418, avance = doux(part(t, DEPART, ARRIVEE));
    const double x = 104 + (284 - 104) * avance;
    QPainterPath fil, fait;                                 // la route est une couture : cousue derrière le camion
    fil.moveTo(x0, route(x0));
    for (double i = x0; i <= xBut; i += 4) fil.lineTo(i, route(i));
    fait.moveTo(x0, route(x0));
    for (double i = x0; i <= x; i += 4) fait.lineTo(i, route(i));
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#DDCFB9"), 3, Qt::CustomDashLine, Qt::RoundCap));
    QPen couture = p.pen();
    couture.setDashPattern({3, 3});
    p.setPen(couture);
    p.drawPath(fil);
    couture.setColor(ORANGE);
    p.setPen(couture);
    p.drawPath(fait);

    p.setPen(QPen(TURQUOISE, 3));                           // départ : l'atelier
    p.setBrush(CREME);
    p.drawEllipse(QPointF(x0 - 18, route(x0)), 8, 8);

    const double saut = part(t, ARRIVEE - 0.15, ARRIVEE + 0.45);       // arrivée : le repère du client saute une fois
    const double yb = route(xBut) - 2 - 13 * qSin(M_PI * saut) * (saut < 1 ? 1 : 0);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(22, 54, 58, 34));
    p.drawEllipse(QPointF(xBut, route(xBut) + 1), 12, 4);
    QPainterPath repere;
    repere.moveTo(xBut, yb);
    repere.cubicTo(xBut - 6, yb - 16, xBut - 21, yb - 24, xBut - 21, yb - 40);
    repere.arcTo(QRectF(xBut - 21, yb - 61, 42, 42), 180, -180);
    repere.cubicTo(xBut + 21, yb - 24, xBut + 6, yb - 16, xBut, yb);
    p.setBrush(ORANGE);
    p.drawPath(repere);
    p.setBrush(CREME);
    p.drawEllipse(QPointF(xBut, yb - 40), 12, 12);
    if (t >= ARRIVEE) coche(p, QPointF(xBut, yb - 40), 12, part(t, ARRIVEE, ARRIVEE + 0.35), TURQUOISE, 3);

    dessinerCamion(p, x);

    const double c = freine(part(t, COLIS, COLIS + 0.35));             // le colis est posé devant le client
    if (c > 0) {
        const double cx = 352 + 20 * c, cy = route(372) - 26 * qSin(M_PI * c) * (c < 1 ? 1 : 0);
        p.setPen(Qt::NoPen);
        p.setOpacity(qMin(1.0, c * 2));
        p.setBrush(QColor("#D9A566"));
        p.drawRoundedRect(QRectF(cx - 13, cy - 23, 26, 23), 3, 3);
        p.setBrush(CREME);
        p.drawRect(QRectF(cx - 3, cy - 23, 6, 23));
        p.setOpacity(1);
    }

    const double b = freine(part(t, BILAN, BILAN + 0.4));              // ce qu'il faut encaisser
    if (b > 0) {
        p.setOpacity(b);
        p.setPen(Qt::NoPen);
        p.setBrush(d.aEncaisser ? QColor("#F6EACB") : MENTHE);
        p.drawRoundedRect(QRectF(28, 246 + 8 * (1 - b), 424, 36), 18, 18);
        texte(p, QRectF(44, 246 + 8 * (1 - b), 392, 36), Qt::AlignCenter, d.montant, 17, QFont::ExtraBold,
              d.aEncaisser ? QColor("#8A4310") : QColor("#0B5A5C"));
        p.setOpacity(1);
    }
    p.end();
    return im;
}

} // namespace

bool RecuAnime::ecrireGif(const DonneesRecu &d, const QString &chemin)
{
    const Decor dec{dessinerCarte(d, K), dessinerRecu(d, K)};
    std::vector<QImage> images{composer(d, dec, 0)};
    std::vector<int> durees{int(GLISSE * 100)};             // centièmes de seconde
    for (double t = GLISSE + PAS; t < FIN; t += PAS) {
        images.push_back(composer(d, dec, t));
        durees.push_back(int(PAS * 100 + 0.5));
    }
    durees.back() = 600;                                    // le reçu reste affiché 6 s, puis ça recommence
    return encoderGif(images, durees, chemin);
}

bool RecuAnime::ecrireGifTrajet(const Trajet &d, const QString &chemin)
{
    std::vector<QImage> images{composerTrajet(d, 0)};
    std::vector<int> durees{int(DEPART * 100)};
    for (double t = DEPART + PAS; t < FIN_TRAJET; t += PAS) {
        images.push_back(composerTrajet(d, t));
        durees.push_back(int(PAS * 100 + 0.5));
    }
    durees.back() = 600;
    return encoderGif(images, durees, chemin);
}

namespace {
// GIF animé : palette commune, seules les zones qui changent sont écrites
bool encoderGif(const std::vector<QImage> &images, const std::vector<int> &durees, const QString &chemin)
{
    const int LARGEUR = images.front().width(), HAUTEUR = images.front().height();
    std::vector<QImage> choisies;
    for (size_t i = 0; i < images.size(); i += 6) choisies.push_back(images[i]);
    choisies.push_back(images.back());
    const QList<QRgb> pal = palette(choisies);
    std::vector<qint16> proche(1 << 18, -1);
    auto indice = [&](QRgb c) {
        qint16 &r = proche[cle(c)];
        if (r >= 0) return uchar(r);
        int mieux = 1 << 30;
        for (int i = 0; i < pal.size(); ++i) {
            const int a = qRed(c) - qRed(pal[i]), b = qGreen(c) - qGreen(pal[i]), e = qBlue(c) - qBlue(pal[i]);
            const int dist = 3 * a * a + 4 * b * b + 2 * e * e;
            if (dist < mieux) { mieux = dist; r = qint16(i); }
        }
        return uchar(r);
    };

    QByteArray s("GIF89a");
    mot(s, LARGEUR);
    mot(s, HAUTEUR);
    s.append(char(0xF7)).append(char(0)).append(char(0));
    for (int i = 0; i < 256; ++i) {
        const QRgb c = i < pal.size() ? pal[i] : qRgb(0, 0, 0);
        s.append(char(qRed(c))).append(char(qGreen(c))).append(char(qBlue(c)));
    }
    s.append("\x21\xFF\x0BNETSCAPE2.0\x03\x01", 16);
    mot(s, 0);                                              // recommence sans fin
    s.append(char(0));

    // tramage léger et fixe (grille 4 × 4) : les dégradés restent lisses avec 255 couleurs
    static const int GRILLE[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    auto trame = [](QRgb c, int x, int y) {
        const int clair = qRed(c) + qGreen(c) + qBlue(c);
        const int v = (GRILLE[(y & 3) * 4 + (x & 3)] * 2 - 15) * (clair > 240 ? 5 : 3) / 15;
        return qRgb(qBound(0, qRed(c) + v, 255), qBound(0, qGreen(c) + v, 255), qBound(0, qBlue(c) + v, 255));
    };

    std::vector<uchar> avant(LARGEUR * HAUTEUR, 255), ici(LARGEUR * HAUTEUR);
    for (size_t n = 0; n < images.size(); ++n) {
        int x0 = LARGEUR, y0 = HAUTEUR, x1 = -1, y1 = -1;
        for (int y = 0; y < HAUTEUR; ++y) {
            const auto *l = reinterpret_cast<const QRgb *>(images[n].constScanLine(y));
            for (int x = 0; x < LARGEUR; ++x) {
                const size_t i = size_t(y) * LARGEUR + x;
                ici[i] = indice(trame(l[x], x, y));
                if (ici[i] != avant[i]) { x0 = qMin(x0, x); x1 = qMax(x1, x); y0 = qMin(y0, y); y1 = qMax(y1, y); }
            }
        }
        if (x1 < 0) x0 = y0 = x1 = y1 = 0;
        std::vector<uchar> px;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const size_t i = size_t(y) * LARGEUR + x;
                px.push_back(ici[i] == avant[i] ? uchar(255) : ici[i]);
            }
        s.append("\x21\xF9\x04\x05", 4);                    // on garde l'image d'avant, couleur 255 = transparente
        mot(s, durees[n]);
        s.append(char(0xFF)).append(char(0));
        s.append(char(0x2C));
        mot(s, x0);
        mot(s, y0);
        mot(s, x1 - x0 + 1);
        mot(s, y1 - y0 + 1);
        s.append(char(0));
        lzw(s, px);
        avant = ici;
    }
    s.append(char(0x3B));
    QFile f(chemin);
    return f.open(QIODevice::WriteOnly) && f.write(s) == s.size();
}

// dessine dans un autre fil d'exécution : la fenêtre ne se fige pas
void enArrierePlan(QObject *parent, QString nom, const std::function<bool(const QString &)> &ecrire,
                   const std::function<void(const QString &)> &pret)
{
    const QString dossier = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/darsan3a_recus";
    QDir().mkpath(dossier);
    nom.replace(QRegularExpression("[^A-Za-z0-9_-]"), "_");
    const QString chemin = dossier + "/" + nom + ".gif";
    auto ok = std::make_shared<bool>(false);
    QThread *fil = QThread::create([ecrire, chemin, ok] { *ok = ecrire(chemin); });
    QObject::connect(fil, &QThread::finished, parent, [chemin, ok, pret] { pret(*ok ? chemin : QString()); });
    QObject::connect(fil, &QThread::finished, fil, &QObject::deleteLater);
    fil->start(QThread::LowPriority);
}
} // namespace

void RecuAnime::preparer(QObject *parent, const DonneesRecu &d, const std::function<void(const QString &)> &pret)
{
    enArrierePlan(parent, d.commande + (d.paye() ? "_paye" : "_a_payer"), [d](const QString &f) { return ecrireGif(d, f); }, pret);
}

void RecuAnime::preparerTrajet(QObject *parent, const Trajet &d, const std::function<void(const QString &)> &pret)
{
    enArrierePlan(parent, d.commande + "_trajet", [d](const QString &f) { return ecrireGifTrajet(d, f); }, pret);
}

QString RecuAnime::baliseHtml(const DonneesRecu &d, const QString &lien)
{
    // texte de remplacement : lu si la messagerie bloque les images
    const QString img = QString("<img src=\"cid:recu\" width=\"%1\" alt=\"%2\" "
                                "style=\"width:100%;max-width:%1px;height:auto;border:0;border-radius:22px;background:#FAF6EF;color:#16363A\">")
                            .arg(QString::number(LARGEUR), QString("%1 : %2").arg(etat(d), montantRecu(d.total)).toHtmlEscaped());
    if (lien.isEmpty() || d.paye()) return "<div style=\"text-align:center;margin:0 0 18px\">" + img + "</div>";
    const QString a = "<a href=\"" + lien.toHtmlEscaped() + "\" style=\"";
    return "<div style=\"text-align:center;margin:0 0 22px\">" + a + "text-decoration:none\">" + img + "</a><br>" + a
           + "display:inline-block;margin-top:14px;background:#13878A;color:#FFFDF8;text-decoration:none;padding:15px 30px;"
             "border-radius:12px;font-weight:bold;font-size:17px\">Glisser pour payer &rarr;</a></div>";
}

namespace {
const char *PAGE = R"PAGE(<!doctype html><html lang="fr"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><meta name="theme-color" content="#13878A">
<title>Régler ma commande · Dar el San3aa</title>
<style>
@font-face{font-family:DS;font-weight:500;src:url(data:font/ttf;base64,{{REGULIER}})}
@font-face{font-family:DS;font-weight:800;src:url(data:font/ttf;base64,{{GRAS}})}
@font-face{font-family:PF;font-weight:700;src:url(data:font/ttf;base64,{{TITRE}})}
*{box-sizing:border-box;margin:0}
[hidden]{display:none!important}
body{background:#FAF6EF url(data:image/png;base64,{{FOND}}) 50% 0/96px;color:#16363A;font:500 16px/1.45 DS,system-ui,sans-serif;min-height:100dvh}
.barre{background:#13878A;border-bottom:3px solid #E2712B;color:#FFFDF8;padding:10px 16px}
.barre div{max-width:460px;margin:0 auto;display:flex;align-items:center;gap:12px}
.barre img{width:46px;height:46px;padding:5px;border-radius:50%;background:#0F6F74;border:2px solid #E2712B;object-fit:contain}
.barre b{font:700 19px/1.15 PF,Georgia,serif;display:block}
.barre span{font-size:13px;color:#D9F1EB}
.couture{height:18px;background:#FFFDF8;border-bottom:1px solid #EAE2D5;position:relative}
.couture:after{content:"";position:absolute;left:0;right:0;top:8px;border-top:1.5px dashed #DDB99B}
main{max-width:492px;margin:0 auto;padding:20px 16px 32px}
header h1{font:700 27px/1.15 PF,Georgia,serif;color:#13878A;margin-bottom:4px;text-wrap:balance}
header p{color:#4B6461}
.fiche{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:16px;padding:16px;margin-top:16px}
fieldset{border:0;padding:0;display:grid;grid-template-columns:1fr 1fr;gap:8px}
legend{padding:0;margin-bottom:10px;font-weight:800;color:#13878A}
.m{position:relative}
.m input{position:absolute;inset:0;width:100%;height:100%;opacity:0;cursor:pointer}
.m span{display:flex;align-items:center;min-height:50px;padding:8px 14px;border-radius:12px;background:#FAF6EF;border:1.5px solid #EAE2D5;line-height:1.2}
.m input:checked+span{background:#13878A;border-color:#13878A;color:#FFFDF8;font-weight:800}
.m input:focus-visible+span,.rond:focus-visible,button:focus-visible{outline:3px solid #E2712B;outline-offset:2px}
.m input:disabled+span{color:#6D7F7C;background:#F3EDE3}
#zoneRef{margin-top:14px}
#zoneRef label{display:block;margin-bottom:5px}
#ref{width:100%;height:50px;border-radius:12px;border:1.5px solid #D8CDBB;background:#FAF6EF;color:#16363A;font:inherit;padding:0 14px}
#ref:focus{outline:3px solid #9ED6CD;border-color:#13878A}
#aide{color:#4B6461;font-size:14px;margin-top:10px}
#scene{position:relative;height:376px;margin-top:16px;border-radius:16px;background:#F3EDE3;border:1px solid #EAE2D5;overflow:hidden;transition:height .5s cubic-bezier(.2,.8,.2,1);touch-action:pan-y}
#scene.fini{height:566px}
.bas{position:absolute;left:50%;width:min(100%,420px);transform:translateX(-50%);bottom:0;height:188px}
.arriere{position:absolute;left:7%;right:7%;top:0;height:60px;border-radius:18px;background:linear-gradient(#1B8C90,#0B5A5E);border:1px solid #3FA6A8}
.arriere:after{content:"";position:absolute;left:9%;right:9%;top:11px;height:16px;border-radius:7px;background:#063236}
.fenetre{position:absolute;left:0;right:0;top:0;bottom:164px;overflow:hidden}
#carte{position:absolute;left:50%;bottom:4px;width:264px;height:164px;margin-left:-132px;border-radius:16px;overflow:hidden;color:#0B3B40;padding:14px 18px;background:repeating-radial-gradient(circle at 92% 108%,transparent 0 16px,#ffffff38 16px 17.2px),linear-gradient(135deg,#8FE6D2,#2FA9A4 45%,#0B4F56);box-shadow:0 10px 22px #16363A33;transform:rotate(-5deg);will-change:transform}
#carte b{font-weight:800;font-size:20px;display:block}
#carte i{display:block;width:36px;height:27px;border-radius:6px;margin:12px 0 14px;background:linear-gradient(135deg,#F8E2B4,#CF9A4A);border:1px solid #9C6E2C}
#carte small{display:block;font-size:13px;font-weight:800}
#carte em{display:block;font-style:normal;font-weight:800;color:#fff;font-size:16px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#papier{position:absolute;left:50%;bottom:0;width:260px;height:380px;margin-left:-130px}
#rondEtat{position:absolute;left:50%;top:78px;width:84px;height:84px;margin-left:-42px;opacity:0;transition:opacity .25s}
#rondEtat circle{fill:none;stroke:#13878A;stroke-width:5;stroke-linecap:round;stroke-dasharray:70 170;transform-origin:42px 42px;animation:tourne .8s linear infinite}
#rondEtat path{fill:none;stroke:#13878A;stroke-width:5;stroke-linecap:round;stroke-linejoin:round;stroke-dasharray:50;stroke-dashoffset:50}
#rondEtat.vu{opacity:1}
#rondEtat.ok circle{animation:none;stroke-dasharray:240 0;transition:stroke-dasharray .35s}
#rondEtat.ok path{stroke-dashoffset:0;transition:stroke-dashoffset .3s .15s}
@keyframes tourne{to{transform:rotate(360deg)}}
.facade{position:absolute;left:4%;right:4%;top:24px;height:148px;border-radius:28px;background:linear-gradient(#1E9396,#13878A 12%,#0F6F74);border:1px solid #4FB3B4}
.facade:before{content:"";position:absolute;left:50%;top:11px;width:54px;height:5px;margin-left:-27px;border-radius:3px;background:#E2712B}
.fini .facade:before{background:#C4ECE2}
#piste{position:absolute;left:18px;right:18px;top:28px;height:92px;border-radius:46px;background:#FFFDF8;border:2px solid #0B5A5E;overflow:hidden}
#plein{position:absolute;left:4px;top:4px;bottom:4px;width:80px;border-radius:42px;background:linear-gradient(90deg,#E2F3EE,#C4ECE2)}
.fini #plein{background:#C4ECE2}
#texte{position:absolute;inset:0;padding:0 14px 0 92px;display:flex;align-items:center;justify-content:center;text-align:center;font-weight:800;font-size:17px;line-height:1.2;color:#16363A}
.attend #texte{padding:0 92px 0 14px}
.fini #texte{color:#0B5A5C;padding:0 86px 0 8px;font-size:15px;white-space:nowrap}
.direct{transition:none!important}
.rond{position:absolute;left:4px;top:4px;width:80px;height:80px;border-radius:50%;border:0;padding:0;cursor:grab;touch-action:none;background:#E2712B;display:grid;place-items:center}
.fini .rond{background:#13878A;cursor:default}
.rond[aria-disabled=true]{background:#CFC4B2;cursor:not-allowed}
.rond svg{width:34px;height:34px;fill:none;stroke:#fff;stroke-width:3.4;stroke-linecap:round;stroke-linejoin:round}
.retour #carte,.retour .rond,.retour #plein{transition:all .35s cubic-bezier(.2,.8,.2,1)}
#message{margin-top:14px;min-height:24px}
#message.erreur{color:#B4432F;font-weight:800}
#changer{margin-top:12px;min-height:46px;padding:0 18px;border-radius:12px;border:1.5px solid #EAE2D5;background:#FFFDF8;color:#13878A;font:inherit;font-weight:800;cursor:pointer}
@media (prefers-reduced-motion:reduce){*{animation:none!important;transition:none!important}}
</style></head>)PAGE"
R"PAGE(<body><div class="barre"><div><img src="data:image/png;base64,{{LOGO}}" alt=""><p><b>Dar el San3aa</b><span>Atelier de confection</span></p></div></div><div class="couture"></div><main>
<header><h1 id="titre"></h1><p id="sous"></p></header>
<form id="choix" class="fiche" onsubmit="return false">
<fieldset><legend>Comment voulez-vous payer ?</legend><div id="modes" style="display:contents"></div></fieldset>
<div id="zoneRef" hidden><label for="ref" id="labelRef"></label><input id="ref" maxlength="60" autocomplete="off"></div>
<p id="aide" hidden></p>
</form>
<div id="scene">
<div class="bas"><div class="arriere"></div></div>
<svg id="rondEtat" viewBox="0 0 84 84" aria-hidden="true"><circle cx="42" cy="42" r="38"/><path d="M27 43l11 11 20-23"/></svg>
<div class="fenetre"><div id="carte"><b>Dar el San3aa</b><i></i><small id="cCmd"></small><em id="cNom"></em></div><canvas id="papier" hidden></canvas></div>
<div class="bas"><div class="facade"><div id="piste"><div id="plein"></div><div id="texte"></div>
<div class="rond" id="rond" role="slider" tabindex="0" aria-label="Glisser pour payer" aria-valuemin="0" aria-valuemax="100" aria-valuenow="0"><svg viewBox="0 0 34 34"><path id="signe" d="M7 17h20M19 9l8 8-8 8"/></svg></div>
</div></div></div></div>
<p id="message" role="status"></p><button id="changer" type="button" hidden>Changer de moyen de paiement</button>
</main>)PAGE"
R"PAGE(<script>
const D={{DONNEES}},$=i=>document.getElementById(i),scene=$('scene'),rond=$('rond'),piste=$('piste');
const calme=matchMedia('(prefers-reduced-motion:reduce)').matches;
const AIDE={'Espèces':'À remettre au livreur ou à la boutique.','Chèque':'À remettre au livreur ou à la boutique.','Virement bancaire':'Faites le virement depuis votre banque, puis indiquez sa référence.','Carte bancaire / e-dinar':'Sur le terminal de la boutique. Aucun numéro de carte n’est demandé ici.'};
const REF={'Chèque':'N° du chèque et banque','Virement bancaire':'Référence du virement'};
$('titre').textContent=D.paye?'Commande '+D.commande+' payée':'Régler la commande '+D.commande;
$('sous').textContent=D.client+' · '+D.total+' DT TTC';$('cCmd').textContent=D.commande;$('cNom').textContent=D.client;
let mode='',pos=0,occupe=false;
D.modes.forEach(m=>{const l=document.createElement('label');l.className='m';const i=document.createElement('input');i.type='radio';i.name='mode';i.value=m;
 const s=document.createElement('span');s.textContent=m.replace('e-dinar','e‑dinar');if(m==='Espèces'&&!D.especes){i.disabled=true;s.textContent='Espèces : jusqu’à '+D.seuil+' DT'}
 i.onchange=()=>{mode=m;$('zoneRef').hidden=!REF[m];$('labelRef').textContent=REF[m]||'';$('ref').value='';$('aide').hidden=false;$('aide').textContent=AIDE[m]||'';maj()};l.append(i,s);$('modes').append(l)});
$('ref').oninput=maj;
const pret=()=>mode&&(!REF[mode]||$('ref').value.trim().length>=4);
const course=()=>piste.clientWidth-88;
function maj(){rond.setAttribute('aria-disabled',!pret());if(!occupe)$('texte').textContent=!mode?'Choisissez un moyen de paiement':!pret()?'Indiquez la référence':'Glissez pour payer '+D.total+' DT'}
function place(x){pos=Math.max(0,Math.min(1,x));rond.style.transform='translateX('+pos*course()+'px)';$('plein').style.width=80+pos*course()+'px';
 $('texte').style.opacity=occupe?1:Math.max(0,1-pos*2.6);const g=pos*pos*(3-2*pos);$('carte').style.transform='translateY('+g*190+'px) rotate('+-5*Math.max(0,1-g*2.6)+'deg)';rond.setAttribute('aria-valuenow',Math.round(pos*100))}
function lache(){scene.classList.add('retour');place(0);setTimeout(()=>scene.classList.remove('retour'),380)}
let depart=null;
rond.onpointerdown=e=>{if(occupe)return;if(!pret()){dire(mode?'Indiquez d’abord la référence.':'Choisissez d’abord un moyen de paiement.',1);return}
 dire('');depart=e.clientX-pos*course();rond.setPointerCapture(e.pointerId)};
rond.onpointermove=e=>{if(depart!==null)place((e.clientX-depart)/course())};
rond.onpointerup=rond.onpointercancel=()=>{if(depart===null)return;depart=null;pos>.9?payer():lache()};
rond.onkeydown=e=>{if(occupe)return;if(e.key==='ArrowRight'||e.key==='ArrowLeft'){e.preventDefault();if(!pret()){dire('Choisissez d’abord un moyen de paiement.',1);return}place(pos+(e.key==='ArrowRight'?.1:-.1));if(pos>=.99)payer()}};
function dire(t,err){$('message').textContent=t;$('message').className=err?'erreur':''}
const pause=ms=>new Promise(r=>setTimeout(r,calme?0:ms));
async function payer(){occupe=true;place(1);scene.classList.add('attend');$('texte').textContent='Traitement…';$('rondEtat').classList.add('vu');
 const ref=REF[mode]?$('ref').value.trim():'';let rep='';
 try{const a=fetch(D.adresse+'/choisir',{method:'POST',body:JSON.stringify({mode,reference:ref})});await pause(900);rep=await(await a).text()}catch(e){rep='Pas de connexion avec la boutique. Vérifiez le Wi-Fi puis réessayez.'}
 if(rep!=='OK'){occupe=false;scene.classList.remove('attend');$('rondEtat').classList.remove('vu');lache();maj();dire(rep,1);return}
 $('rondEtat').classList.add('ok');await pause(750);$('rondEtat').classList.remove('vu');montrer(ref?mode+' · '+ref:mode,true)}
function montrer(choix,anime){const occupe0=occupe;occupe=true;$('choix').hidden=true;place(1);$('carte').hidden=true;scene.classList.remove('attend');scene.classList.toggle('direct',!anime||!occupe0);scene.classList.add('fini');
 $('signe').setAttribute('d','M8 18l6 6 12-14');rond.setAttribute('aria-disabled','false');rond.tabIndex=-1;
 $('texte').textContent=(D.paye?'Payé · ':'Confirmé · ')+D.total+' DT';
 dire(D.paye?'Merci ! Votre paiement est bien reçu.':'Merci ! La boutique est prévenue : '+choix+'. Votre reçu « Payé » arrive par e-mail dès que le paiement est encaissé.');
 $('changer').hidden=D.paye;$('papier').hidden=false;imprimer(feuille(choix),anime&&!calme)}
$('changer').onclick=()=>{occupe=false;$('choix').hidden=false;$('carte').hidden=false;$('papier').hidden=true;scene.classList.remove('fini');$('rondEtat').classList.remove('ok');
 $('signe').setAttribute('d','M7 17h20M19 9l8 8-8 8');rond.tabIndex=0;$('changer').hidden=true;dire('');lache();maj()};
// ---- reçu : dessiné à plat, puis enroulé bande par bande sur un cylindre ----
const L=224,H=332,K=3;
function feuille(choix){const c=document.createElement('canvas');c.width=L*K;c.height=H*K;const g=c.getContext('2d');g.scale(K,K);g.fillStyle='#FFFDF8';g.fillRect(0,0,L,H);g.translate(0,14);
 const t=(s,x,y,px,w,col,al,max)=>{g.fillStyle=col;g.textAlign=al;do g.font=w+' '+px+'px DS,sans-serif';while(g.measureText(s).width>max&&--px>9);while(g.measureText(s).width>max&&s.length>2)s=s.slice(0,-2)+'…';g.fillText(s,x,y)};
 const trait=y=>{g.strokeStyle='#B9AE9B';g.setLineDash([4,3]);g.beginPath();g.moveTo(18,y);g.lineTo(L-18,y);g.stroke()};
 t('Dar el San3aa',L/2,55,21,800,'#16363A','center',188);t((D.facture||D.commande)+' · '+D.date,L/2,74,12,500,'#5D6E6C','center',188);trait(87);
 const n=D.lignes.length>3?2:D.lignes.length;let y=108;for(let i=0;i<n;i++,y+=22){t(D.lignes[i][0],18,y,13,500,'#16363A','left',112);t(D.lignes[i][1],L-18,y,13,800,'#16363A','right',74)}
 if(n<D.lignes.length)t('+ '+(D.lignes.length-n)+' autres articles',18,y,12,500,'#5D6E6C','left',188);
 trait(166);t('Total TTC',18,193,13,800,'#16363A','left',70);t(D.total+' DT',L-18,195,20,800,'#16363A','right',118);
 t(choix.split(' · ')[0],18,220,12,500,'#5D6E6C','left',100);g.fillStyle=D.paye?'#BDEFE2':'#FBE0BE';g.beginPath();g.roundRect?g.roundRect(L-104,205,86,22,5):g.rect(L-104,205,86,22);g.fill();
 t(D.paye?'PAYÉ':'À ENCAISSER',L-61,220,11,800,D.paye?'#0B5A5C':'#8A4310','center',80);
 let s=2166136261;for(const ch of D.commande)s=Math.imul(s^ch.charCodeAt(0),16777619)>>>0;g.fillStyle='#16363A';
 for(let x=18;x<L-21;){s=(Math.imul(s,1664525)+1013904223)>>>0;const e=1+(s>>>28)%3;g.fillRect(x,240,e,36);x+=e+1+(s>>>24)%3}
 t(D.commande,L/2,291,11,500,'#5D6E6C','center',188);return c}
function papier(g,f,sorti,angle,pli){const r=20,arc=Math.min(sorti,r*angle),plat=sorti-arc,G=K;g.setTransform(1,0,0,1,0,0);g.clearRect(0,0,260*G,380*G);g.setTransform(G,pli*G,0,G,130*G,376*G);
 g.fillStyle='rgba(22,54,58,.035)';for(let i=1;i<=9;i++)g.fillRect(-L/2-i,-sorti+arc*.7-i+5,L+2*i,sorti+i);
 if(plat>0){g.drawImage(f,0,arc*K,L*K,Math.min(plat+4,H-arc)*K,-L/2,-plat,L,Math.min(plat+4,H-arc));let v=g.createLinearGradient(-L/2,0,L/2,0);v.addColorStop(0,'#3C2A142E');v.addColorStop(.16,'#3C2A1400');v.addColorStop(.8,'#3C2A1400');v.addColorStop(1,'#3C2A143C');g.fillStyle=v;g.fillRect(-L/2,-plat,L,plat+4);
  v=g.createLinearGradient(0,-26,0,0);v.addColorStop(0,'#14141400');v.addColorStop(1,'#1414146E');g.fillStyle=v;g.fillRect(-L/2,-Math.min(26,plat),L,Math.min(26,plat)+4)}
 for(let s=0;s<arc;s+=.5){const a=s/r,y=plat+r*Math.sin(a),dos=a>Math.PI/2,w=L*(1+.055*(1-Math.cos(a))/2);
  if(dos){g.fillStyle='#F4EDDF';g.fillRect(-w/2,-y-.5,w,1.3)}else g.drawImage(f,0,Math.max(0,(arc-s)*K-K),L*K,K,-w/2,-y-.5,w,1.3);
  const o=dos?.28*Math.max(0,1-(a-Math.PI/2)/.9):.3*Math.pow(a/(Math.PI/2),2);g.fillStyle='rgba(60,42,20,'+o+')';g.fillRect(-w/2,-y-.5,w,1.3)}
 if(arc>r*Math.PI/2){const y=plat+r*Math.sin(arc/r),o=g.createLinearGradient(0,-y,0,-y+12);o.addColorStop(0,'#3C2A145A');o.addColorStop(1,'#3C2A1400');g.fillStyle=o;g.fillRect(-L/2,-y+.8,L,12)}}
let tour=0;
function imprimer(f,anime){const c=$('papier');c.width=260*K;c.height=380*K;const g=c.getContext('2d'),moi=++tour;if(!anime){papier(g,f,H-6,2.45,.018);return}
 const t0=performance.now(),fr=x=>1-Math.pow(1-Math.max(0,Math.min(1,x)),3);
 (function pas(n){if(moi!==tour||c.hidden)return;const t=(n-t0)/1000,x=.52*fr(t/.8)+.48*fr((t-1.15)/.95),b=t<2.1?Math.sin(t*7.5):Math.exp(-3.2*(t-2.1))*Math.cos(11*(t-2.1))*Math.sin(15.75);
  papier(g,f,8+x*(H-14),2.45+.28*b,.018+.016*b);if(t<4)requestAnimationFrame(pas)})(t0)}
maj();document.fonts.ready.then(()=>{if(D.paye)montrer(D.mode||'Réglé',true);else if(D.annonce)montrer(D.annonce,true)});
</script></body></html>
)PAGE";

QString nombrePaiement(double v, int decimales) { return QLocale(QLocale::French).toString(v, 'f', decimales); }

QByteArray fichier64(const QString &chemin)
{
    QFile f(chemin);
    return f.open(QIODevice::ReadOnly) ? f.readAll().toBase64() : QByteArray();
}

QByteArray png64(const QImage &im)
{
    QByteArray b;
    QBuffer tampon(&b);
    tampon.open(QIODevice::WriteOnly);
    im.save(&tampon, "PNG");
    return b.toBase64();
}

// polices et images de l'application, écrites dans la page (elle marche sans autre fichier)
struct Ressources { QByteArray regulier, gras, titre, fond, logo; };
const Ressources &ressources()
{
    static const Ressources r{fichier64(":/fonts/dsmanrope_regular.ttf"), fichier64(":/fonts/manrope_extrabold.ttf"),
                              fichier64(":/fonts/dsplayfair_bold.ttf"),
                              png64(QImage(":/icons/fond.png").copy(912, 0, 96, 96)),       // un carreau du zellige
                              png64(QImage(":/icons/embleme_clair.png").scaled(120, 114, Qt::KeepAspectRatio, Qt::SmoothTransformation))};
    return r;
}
} // namespace

QStringList PagePaiement::modes()
{
    return {"Espèces", "Chèque", "Virement bancaire", "Carte bancaire / e-dinar"};   // mêmes noms que modesPaiement()
}

QString PagePaiement::html(const DonneesRecu &d, const QString &adresse, const QString &annonce, double seuilEspeces)
{
    QJsonArray lignes;
    for (const auto &l : d.lignes) lignes.append(QJsonArray{l.first, l.second});
    const QJsonObject o{{"client", d.client}, {"commande", d.commande}, {"facture", d.facture}, {"mode", d.mode},
                        {"total", nombrePaiement(d.total, 3)}, {"date", d.date.toString("dd/MM/yyyy")}, {"lignes", lignes},
                        {"paye", d.paye()}, {"annonce", annonce}, {"adresse", adresse},
                        {"modes", QJsonArray::fromStringList(modes())}, {"especes", d.total <= seuilEspeces},
                        {"seuil", nombrePaiement(seuilEspeces, 0)}};
    QByteArray donnees = QJsonDocument(o).toJson(QJsonDocument::Compact);
    donnees.replace("<", "\\u003c");                         // un nom de client ne peut pas fermer le <script>
    const Ressources &r = ressources();
    QByteArray page(PAGE);
    page.replace("{{REGULIER}}", r.regulier).replace("{{GRAS}}", r.gras).replace("{{TITRE}}", r.titre).replace("{{FOND}}", r.fond).replace("{{LOGO}}", r.logo).replace("{{DONNEES}}", donnees);
    return QString::fromUtf8(page);
}

QString PagePaiement::lireChoix(const QByteArray &json, double total, double seuilEspeces, QString *choix)
{
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    const QString mode = o.value("mode").toString();
    QString ref = o.value("reference").toString();
    ref.replace(QRegularExpression("[\\p{C}|]"), " ");      // « | » et retours à la ligne : séparateurs de l'historique
    ref = ref.simplified().left(60);
    if (!modes().contains(mode)) return "Choisissez un moyen de paiement.";
    if (mode == "Espèces" && total > seuilEspeces)
        return QString("En espèces, le maximum est de %1 DT. Choisissez un autre moyen de paiement.").arg(nombrePaiement(seuilEspeces, 0));
    const bool avecRef = mode == "Chèque" || mode.startsWith("Virement");
    if (avecRef && ref.size() < 4) return "Indiquez la référence du paiement.";
    if (choix) *choix = avecRef ? mode + " · " + ref : mode;
    return QString();
}

//  PAGES DU LIVREUR
namespace {
const char *STYLE_LIVREUR = R"CSS(
*{box-sizing:border-box;margin:0}
[hidden]{display:none!important}
body{color:#16363A;font:500 16px/1.45 DS,system-ui,sans-serif;min-height:100dvh}
.barre{background:#13878A;border-bottom:3px solid #E2712B;color:#FFFDF8;padding:10px 16px}
.barre div{max-width:460px;margin:0 auto;display:flex;align-items:center;gap:12px}
.barre img{width:46px;height:46px;padding:5px;border-radius:50%;background:#0F6F74;border:2px solid #E2712B;object-fit:contain}
.barre b{font:700 19px/1.15 PF,Georgia,serif;display:block}
.barre span{font-size:13px;color:#D9F1EB}
.couture{height:18px;background:#FFFDF8;border-bottom:1px solid #EAE2D5;position:relative}
.couture:after{content:"";position:absolute;left:0;right:0;top:8px;border-top:1.5px dashed #DDB99B}
main{max-width:492px;margin:0 auto;padding:20px 16px 32px}
h1{font:700 27px/1.15 PF,Georgia,serif;color:#13878A;margin-bottom:4px;text-wrap:balance}
.sous{color:#4B6461}
.fiche{display:block;background:#FFFDF8;border:1px solid #EAE2D5;border-radius:16px;padding:16px;margin-top:16px;color:inherit;text-decoration:none}
.fiche h2{font:800 17px/1.3 DS,sans-serif;color:#13878A}
.ligne{display:flex;justify-content:space-between;gap:12px;padding:8px 0;border-bottom:1px solid #EAE2D5}
.ligne:first-child{padding-top:0}
.montant{margin-top:12px;border-radius:12px;padding:12px 14px;text-align:center;font-weight:800;font-size:19px;background:#F6EACB;color:#8A4310}
.montant.ok,.info{background:#C4ECE2;color:#0B5A5C}
.info{margin-top:16px;border-radius:12px;padding:14px 16px;font-weight:800}
label,.titre{display:block;font-weight:800;margin:16px 0 6px}
.fiche>label:first-child{margin-top:0}
input,select,textarea{display:block;width:100%;min-height:50px;border-radius:12px;border:1.5px solid #D8CDBB;background:#FAF6EF;color:#16363A;font:inherit;padding:10px 14px}
input:focus,select:focus,textarea:focus{outline:3px solid #9ED6CD;border-color:#13878A}
.coche{position:relative;margin:12px 0 0}
.coche input{position:absolute;inset:0;height:100%;opacity:0;cursor:pointer}
.coche span{display:flex;align-items:center;gap:12px;min-height:54px;padding:10px 14px;border-radius:12px;border:1.5px solid #D8CDBB;background:#FAF6EF}
.coche i{flex:none;width:26px;height:26px;border-radius:8px;border:2px solid #B9AD99;background:#FFFDF8}
.coche input:checked+span{background:#C4ECE2;border-color:#13878A;color:#0B5A5C}
.coche input:checked+span i{border-color:#13878A;background:#13878A url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='white' stroke-width='4' stroke-linecap='round' stroke-linejoin='round'%3E%3Cpath d='M5 13l4 4 10-10'/%3E%3C/svg%3E")}
.coche input:focus-visible+span,button:focus-visible,a:focus-visible,summary:focus-visible{outline:3px solid #E2712B;outline-offset:2px}
.tete{display:flex;justify-content:space-between;align-items:center;margin:16px 0 6px}
.tete b{font-weight:800}
.lien,summary{border:0;background:none;color:#13878A;font:800 15px DS,sans-serif;padding:10px 0;cursor:pointer}
canvas{display:block;width:100%;aspect-ratio:5/2;border:2px dashed #DDB99B;border-radius:12px;background:#fff;touch-action:none;cursor:crosshair}
details{margin-top:6px}
#message{color:#B4432F;font-weight:800;margin-top:10px}
#message:empty{display:none}
#ok{width:100%;min-height:56px;margin-top:14px;border:0;border-radius:12px;background:#13878A;color:#FFFDF8;font:800 17px DS,sans-serif;cursor:pointer}
#ok:disabled{background:#8FB9B8;cursor:default}
)CSS";

const char *SCRIPT_LIVREUR = R"JS(
const $=i=>document.getElementById(i),c=$('sig'),x=c.getContext('2d'),ok=$('ok');let trace=false,vide=true;
x.lineWidth=5;x.lineCap=x.lineJoin='round';x.strokeStyle='#0B2E4F';
const pos=e=>{const r=c.getBoundingClientRect();return[(e.clientX-r.left)*c.width/r.width,(e.clientY-r.top)*c.height/r.height]};
c.onpointerdown=e=>{c.setPointerCapture(e.pointerId);trace=true;x.beginPath();x.moveTo(...pos(e))};
c.onpointermove=e=>{if(!trace)return;x.lineTo(...pos(e));x.stroke();vide=false;$('eff').hidden=false;$('message').textContent=''};
c.onpointerup=c.onpointercancel=()=>{trace=false};
$('eff').onclick=()=>{x.clearRect(0,0,c.width,c.height);vide=true;$('eff').hidden=true};
const paye=$('paye'),v=i=>$(i)?$(i).value.trim():'';
function maj(){if(!paye)return;const m=$('mode').value;$('zp').hidden=!paye.checked;
 $('zRef').hidden=m==='Espèces';$('zIde').hidden=!(m==='Espèces'&&GRAND)}
if(paye){paye.onchange=maj;$('mode').onchange=maj;maj()}
const non=(t,e)=>{$('message').textContent=t;if(e)e.focus()};
ok.onclick=async()=>{
 if(!v('recu'))return non('Indiquez le nom de la personne qui reçoit le colis.',$('recu'));
 if(paye&&paye.checked&&!$('zRef').hidden&&!v('ref'))return non('Indiquez la référence du paiement.',$('ref'));
 if(vide)return non('Le client doit signer avant de valider.');
 ok.disabled=true;ok.textContent='Envoi…';$('message').textContent='';
 let t;try{const r=await fetch(location.pathname,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({
  recu:v('recu'),reserves:v('res'),paye:!!(paye&&paye.checked),mode:v('mode'),reference:v('ref'),identite:v('ide'),signature:c.toDataURL('image/png')})});
  t=await r.text()}catch(e){t='Connexion impossible, réessayez.'}
 if(t==='OK'){location.href=RETOUR+'?ok=1';return}
 non(t);ok.disabled=false;ok.textContent='Valider la livraison'};
)JS";
} // namespace

QString PagePaiement::entete(const QString &titre, const QString &sousTitre)
{
    const Ressources &r = ressources();
    return QStringLiteral("<!doctype html><html lang=\"fr\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" "
                          "content=\"width=device-width,initial-scale=1\"><meta name=\"theme-color\" content=\"#13878A\"><title>")
           + titre.toHtmlEscaped() + " · Dar el San3aa</title><style>"
           + "@font-face{font-family:DS;font-weight:500;src:url(data:font/ttf;base64," + QString::fromLatin1(r.regulier) + ")}"
           + "@font-face{font-family:DS;font-weight:800;src:url(data:font/ttf;base64," + QString::fromLatin1(r.gras) + ")}"
           + "@font-face{font-family:PF;font-weight:700;src:url(data:font/ttf;base64," + QString::fromLatin1(r.titre) + ")}"
           + "body{background:#FAF6EF url(data:image/png;base64," + QString::fromLatin1(r.fond) + ") 50% 0/96px}"
           + QString::fromUtf8(STYLE_LIVREUR) + "</style></head><body><div class=\"barre\"><div><img src=\"data:image/png;base64,"
           + QString::fromLatin1(r.logo) + "\" alt=\"\"><p><b>Dar el San3aa</b><span>Livraison</span></p></div></div>"
             "<div class=\"couture\"></div><main><h1>" + titre.toHtmlEscaped() + "</h1><p class=\"sous\">"
           + sousTitre.toHtmlEscaped() + "</p>";
}

QString PagePaiement::livraison(const DonneesRecu &d, const QString &adresse, const QString &retour, const QStringList &modes,
                                const QString &modePrevu, double seuilEspeces)
{
    const bool aEncaisser = d.paiement == QStringLiteral("En attente");
    const QString total = QLocale(QLocale::French).toString(d.total, 'f', 3) + " DT";
    QString h = entete("Livraison " + d.commande, d.client + " · " + adresse) + "<section class=\"fiche\">";
    for (const auto &l : d.lignes) {                       // « Robe × 2 »
        const qsizetype i = l.first.lastIndexOf(QStringLiteral(" × "));
        h += "<div class=\"ligne\"><span>" + l.first.left(i).toHtmlEscaped() + "</span><b>" + l.first.mid(i + 1).toHtmlEscaped() + "</b></div>";
    }
    if (!aEncaisser) {
        h += "<p class=\"montant ok\">" + d.paiement.toHtmlEscaped() + " : rien à encaisser</p>";
    } else {
        QString options;
        for (const QString &m : modes)
            options += QString("<option%1>%2</option>").arg(m == modePrevu ? " selected" : "", m.toHtmlEscaped());
        h += "<p class=\"montant\">À encaisser : " + total + "</p>"
             "<label class=\"coche\"><input type=\"checkbox\" id=\"paye\"><span><i></i>J'ai encaissé l'argent</span></label>"
             "<div id=\"zp\" hidden><label for=\"mode\">Payé par</label><select id=\"mode\">" + options + "</select>"
             "<div id=\"zRef\"><label for=\"ref\">N° et banque</label><input id=\"ref\" autocomplete=\"off\"></div>"
             "<div id=\"zIde\"><label for=\"ide\">CIN ou MF du payeur</label><input id=\"ide\" autocomplete=\"off\"></div></div>";
    }
    h += "</section><section class=\"fiche\"><label for=\"recu\">Reçu par</label><input id=\"recu\" autocomplete=\"off\" value=\""
         + d.client.toHtmlEscaped() + "\">"
         "<div class=\"tete\"><b>Signature du client</b><button type=\"button\" class=\"lien\" id=\"eff\" hidden>Effacer</button></div>"
         "<canvas id=\"sig\" width=\"600\" height=\"240\"></canvas>"
         "<details><summary>Signaler un problème</summary><textarea id=\"res\" rows=\"2\" aria-label=\"Problème\" "
         "placeholder=\"Colis abîmé, paquet manquant…\"></textarea></details>"
         "<p id=\"message\" role=\"alert\"></p><button type=\"button\" id=\"ok\">Valider la livraison</button></section></main><script>"
         "const RETOUR=" + QString("\"%1\"").arg(retour) + ",GRAND=" + (d.total > seuilEspeces ? "true" : "false") + ";"
         + QString::fromUtf8(SCRIPT_LIVREUR) + "</script></body></html>";
    return h;
}

//  CACHET ET SIGNATURE DU CLIENT : l'image choisie tombe dans le bouton, une bosse la transporte
//  jusqu'au bout pendant l'envoi (le % est le vrai envoi), puis le bouton se remplit et devient « Signature envoyée »
QString PagePaiement::polices(const QString &texte, const QString &titre)
{
    const Ressources &r = ressources();
    auto une = [](const QString &nom, const char *poids, const QByteArray &ttf) {
        return "@font-face{font-family:'" + nom + "';font-weight:" + poids + ";src:url(data:font/ttf;base64,"
               + QString::fromLatin1(ttf) + ")}";
    };
    return une(texte, "400", r.regulier) + une(texte, "700", r.gras) + une(titre, "700", r.titre);
}

static const char *PAGE_SIGNATURE = R"HTML(
<style>
.sg{position:relative;margin-top:6px;text-align:center;-webkit-tap-highlight-color:transparent}
.sg input{position:absolute;width:1px;height:1px;opacity:0;pointer-events:none}
.sg svg{display:block;width:100%;max-width:360px;margin:0 auto;overflow:visible;cursor:pointer;outline:none;touch-action:manipulation}
.sg svg:focus-visible #sgForme{stroke:#E2712B;stroke-width:2.5}
.sg text{font-family:'DS Manrope','Segoe UI',Roboto,Arial,sans-serif;font-weight:700;text-anchor:middle}
.sg.occupe svg{cursor:default}
.sg .autre{flex:none;display:inline-block;background:none;color:#13878A;font:inherit;font-size:14px;font-weight:700;padding:10px 14px;min-height:44px;text-decoration:underline;text-underline-offset:3px;border:0;cursor:pointer}
.sg .autre[hidden]{display:none}
.sg .dit{min-height:20px;font-size:14px;line-height:1.45;color:#4B6461;margin:2px 0 0}
.sg .dit.non{color:#B4432F;font-weight:700}
</style>
<div class='carte'><h2>Signer le bon de commande</h2>
<div class='info'>Ajoutez la photo ou le scan de votre <b>cachet et signature</b>, sur papier blanc (PNG ou JPEG, 2 Mo au maximum).</div>
<div class='sg' id='sg'>
<input type='file' id='sgFic' accept='image/png,image/jpeg' tabindex='-1' aria-hidden='true'>
<svg id='sgSvg' viewBox='0 0 360 220' role='button' tabindex='0' aria-label='Ajouter ma signature'>
<defs><clipPath id='sgClip'><path id='sgDecoupe'/></clipPath><clipPath id='sgCoins'><rect x='-60' y='-38' width='120' height='76' rx='8'/></clipPath></defs>
<path id='sgForme' fill='#FAF6EF' stroke='#DCD2C1' stroke-width='1.5'/>
<g clip-path='url(#sgClip)'><rect id='sgPlein' y='90' height='130' fill='#13878A' x='360' width='0'/></g>
<g id='sgFeuille' style='display:none'><rect x='-61' y='-39' width='122' height='78' rx='9' fill='#fff' stroke='#DCD2C1' stroke-width='1.5'/>
<image id='sgImg' x='-56' y='-34' width='112' height='68' preserveAspectRatio='xMidYMid meet' clip-path='url(#sgCoins)'/></g>
<g id='sgNuage' fill='none' stroke='#13878A' stroke-width='2.2' stroke-linecap='round' stroke-linejoin='round'>
<path d='M-6 7H-8a5.6 5.6 0 0 1-.6-11.2A8 8 0 0 1 6.8-5.6 6.3 6.3 0 0 1 7.6 7H6'/><path d='M0 10V-1M-4 3l4-4 4 4'/></g>
<path id='sgCoche' d='M-8 .5l5.5 5.5L8-5.5' pathLength='1' fill='none' stroke='#fff' stroke-width='3.2' stroke-linecap='round' stroke-linejoin='round' stroke-dasharray='1' stroke-dashoffset='1' style='display:none'/>
<text id='sgTexte' font-size='16' fill='#16363A' y='165.5'></text>
<text id='sgPct' font-size='17' fill='#13878A' style='display:none'></text>
</svg>
<button type='button' class='autre' id='sgAutre' hidden>Choisir une autre image</button>
<p class='dit' id='sgDit' role='status' aria-live='polite'></p>
</div></div>
<script>(function(){
var $=function(i){return document.getElementById(i)},boite=$('sg'),fic=$('sgFic'),svg=$('sgSvg'),forme=$('sgForme'),dec=$('sgDecoupe'),
plein=$('sgPlein'),feuille=$('sgFeuille'),img=$('sgImg'),nuage=$('sgNuage'),coche=$('sgCoche'),texte=$('sgTexte'),pct=$('sgPct'),autre=$('sgAutre'),dit=$('sgDit');
var CY=160,H=29,calme=matchMedia('(prefers-reduced-motion:reduce)').matches,data=null,etat='vide',survol=false,boucle=0;
function b(v){return v<0?0:v>1?1:v}
function doux(v){v=b(v);return v<.5?4*v*v*v:1-Math.pow(-2*v+2,3)/2}
function sort(v){return 1-Math.pow(1-b(v),4)}
function mix(a,c,k){return a+(c-a)*k}
/* contour de la pilule : bouts ronds + bosse (gauss) autour de la feuille */
function tracer(l,bx,amp){
 var x0=180-l/2,x1=180+l/2,haut=[],bas=[],n=72;
 for(var i=0;i<=n;i++){
  var x=x0+l*(1-Math.cos(Math.PI*i/n))/2,d=Math.min(x-x0,x1-x),r=d<H?Math.sqrt(Math.max(0,H*H-(H-d)*(H-d))):H;
  var e=amp*Math.exp(-Math.pow((x-bx)/34,2))*Math.min(1,Math.sqrt(Math.max(0,d)/H));
  haut.push(x.toFixed(2)+' '+(CY-r-e).toFixed(2));bas.unshift(x.toFixed(2)+' '+(CY+r+e).toFixed(2));}
 var p='M'+haut.join('L')+'L'+bas.join('L')+'Z';forme.setAttribute('d',p);dec.setAttribute('d',p);}
function place(o,x,y,s,r){o.setAttribute('transform','translate('+x.toFixed(2)+' '+y.toFixed(2)+') scale('+s.toFixed(3)+')'+(r?' rotate('+r.toFixed(2)+')':''))}
function voir(o,v){o.style.display=v?'':'none'}
function ecrire(t,x,c){texte.textContent=t;texte.setAttribute('x',x);texte.setAttribute('fill',c||'#16363A');texte.style.opacity=1}
function dire(t,non){dit.textContent=t||'';dit.className='dit'+(non?' non':'')}
function repos(){
 cancelAnimationFrame(boucle);boite.classList.remove('occupe');svg.setAttribute('viewBox',data?'0 0 360 220':'0 112 360 96');
 tracer(284,180,0);plein.setAttribute('width',0);voir(pct,false);voir(coche,false);voir(nuage,true);nuage.style.opacity=1;autre.hidden=!data;
 forme.setAttribute('stroke',survol?'#13878A':'#DCD2C1');forme.setAttribute('stroke-dasharray',survol?'6 5':'none');forme.setAttribute('fill',survol?'#E4F4F0':data?'#13878A':'#FAF6EF');
 nuage.setAttribute('stroke',data&&!survol?'#fff':'#13878A');voir(feuille,!!data);
 if(data)place(feuille,180,66,1.35,-3);
 var t=survol?'Relâchez pour ajouter':data?'Envoyer ma signature':'Ajouter ma signature';
 ecrire(t,193,data&&!survol?'#fff':'#16363A');svg.setAttribute('aria-label',t);place(nuage,88,CY,1.05);etat=data?'pret':'vide';}
function prendre(f){
 if(!f||boite.classList.contains('occupe'))return;
 if(f.type!=='image/png'&&f.type!=='image/jpeg'){dire('Seule une image PNG ou JPEG est acceptée.',1);return}
 if(f.size>2097152){dire('Image trop lourde : 2 Mo au maximum.',1);return}
 var r=new FileReader();r.onerror=function(){dire('Cette image ne peut pas être lue. Choisissez-en une autre.',1)};
 r.onload=function(){var essai=new Image();
  essai.onerror=function(){dire('Cette image ne peut pas être lue. Choisissez-en une autre.',1)};
  essai.onload=function(){data=r.result;img.setAttribute('href',data);dire('Vérifiez l’image, puis envoyez-la.');repos();
   if(!calme){var t0=performance.now();(function va(t){var k=sort((t-t0)/420);if(etat!=='pret')return;place(feuille,180,66,mix(1.1,1.35,k),mix(4,-3,k));if(k<1)requestAnimationFrame(va)})(t0)}};
  essai.src=r.result};
 r.readAsDataURL(f);}
function echec(m){repos();dire(m,1)}
function envoyer(){
 if(!data||etat!=='pret')return;etat='envoi';boite.classList.add('occupe');autre.hidden=true;dire('');
 forme.setAttribute('fill','#FAF6EF');nuage.setAttribute('stroke','#13878A');svg.setAttribute('aria-label','Envoi de la signature');
 var reel=0,rep=null,erreur=null,x=new XMLHttpRequest();
 x.open('POST','@@LIENBON@@');x.setRequestHeader('Content-Type','text/plain');x.timeout=60000;
 x.upload.onprogress=function(e){if(e.lengthComputable)reel=e.loaded/e.total};
 x.onload=function(){if(x.responseText==='OK')rep=1;else erreur=x.status>=500||x.responseText.charAt(0)==='<'?'L’envoi a échoué, réessayez.':x.responseText};
 x.onerror=x.ontimeout=function(){erreur='Connexion impossible, réessayez.'};
 x.send(data);
 var t0=performance.now(),avant=t0,p=0,fin=0,GA=66,DR=294;
 function image(t){
  if(erreur){echec(erreur);return}
  var s=(t-t0)/1000,dt=Math.min(.05,(t-avant)/1000);avant=t;
  if(!fin){
   /* 1. la feuille tombe à gauche et la pilule l'avale */
   var k=doux(s/.62),avale=sort((s-.42)/.4);
   /* 2. elle avance avec le vrai envoi, jamais plus vite que 2,2 s ; les derniers % attendent la réponse */
   var but=s<.7?0:Math.min((s-.7)/2.2,rep?1:reel*.94);p=Math.max(p,Math.min(but,p+dt*1.4));
   var bx=mix(GA,DR,p),vie=Math.sin(s*9)*1.2*(p<1?1:0);
   tracer(284,bx,(15+vie)*avale);
   if(p>0)place(feuille,bx,CY,.44,0);else place(feuille,mix(180,GA,k),mix(66,CY,k*k),mix(1.35,.44,k),mix(-3,-14,Math.sin(k*Math.PI)));
   nuage.style.opacity=1-b(s/.25);texte.style.opacity=1;
   ecrire('Envoi en cours',180,'#4B6461');texte.style.opacity=s<.3?0:Math.min(b((s-.3)/.3),b((Math.abs(bx-180)-84)/22));
   voir(pct,s>.7);pct.textContent=Math.round(p*100)+' %';pct.setAttribute('x',bx);pct.setAttribute('y',CY-H-26);
   if(p>=1&&rep)fin=t;
  }else{
   /* 3. le vert part de la droite, la bosse retombe ; 4. la coche ; 5. la pilule se resserre */
   var f=(t-fin)/1000,v=doux(f/.55),l=mix(284,216,doux((f-.75)/.45));
   tracer(l,DR,15*(1-sort(f/.4)));
   place(feuille,DR,CY,.44*(1-sort(f/.3)),0);voir(feuille,f<.3);
   plein.setAttribute('x',360-330*v);plein.setAttribute('width',330*v);
   pct.style.opacity=1-b((f-.25)/.3);voir(texte,f>.8);
   voir(nuage,false);voir(coche,f>.4);coche.setAttribute('stroke-dashoffset',1-sort((f-.45)/.4));
   place(coche,mix(180,98,doux((f-.75)/.45)),CY,mix(1.25,1,doux((f-.75)/.45)));
   if(f>.8){ecrire('Signature envoyée',194,'#fff');texte.style.opacity=b((f-1.05)/.2)}
   if(f>.55)forme.setAttribute('stroke','#13878A');
   if(f>2.1){location.href=location.pathname+'?bon=1';return}
   if(f>1.2)dit.textContent='Merci, la boutique a reçu votre signature.';
  }
  boucle=requestAnimationFrame(image);}
 if(calme){ /* sans mouvement : seulement le texte et le résultat */
  voir(feuille,false);voir(nuage,false);ecrire('Envoi en cours…',180);
  var at=setInterval(function(){if(erreur){clearInterval(at);echec(erreur)}else if(rep){clearInterval(at);plein.setAttribute('x',0);plein.setAttribute('width',360);ecrire('Signature envoyée',180,'#fff');setTimeout(function(){location.href=location.pathname+'?bon=1'},900)}},80);
 }else boucle=requestAnimationFrame(image);}
function agir(){if(etat==='vide')fic.click();else envoyer()}
svg.onclick=agir;svg.onkeydown=function(e){if(e.key==='Enter'||e.key===' '){e.preventDefault();agir()}};
autre.onclick=function(){fic.click()};fic.onchange=function(){prendre(fic.files[0]);fic.value=''};
['dragenter','dragover'].forEach(function(n){boite.addEventListener(n,function(e){e.preventDefault();if(etat!=='envoi'&&!survol){survol=true;repos()}})});
boite.addEventListener('dragleave',function(e){if(!boite.contains(e.relatedTarget)&&survol){survol=false;repos()}});
boite.addEventListener('drop',function(e){e.preventDefault();if(etat==='envoi')return;survol=false;repos();prendre(e.dataTransfer.files[0])});
repos();})();</script>
)HTML";

QString PagePaiement::signature(const QString &lien)
{
    return QString::fromUtf8(PAGE_SIGNATURE).replace("@@LIENBON@@", lien);
}
