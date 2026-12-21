// =============================================================================
//  MODULE COMMANDE (avec la livraison) - tout le code sauf les graphiques
//    1. classe Commande (CRUD, règles de gestion)
//    2. métiers avancés : voix, OCR, étiquette + code-barres, notifications Windows, e-mail
//    3. centre de notifications de l'application (cloche)
//    4. page Commandes : tableau, filtres, formulaire, détail, plein écran
//    5. export Excel / PDF
//  Les graphiques (répartition + statistiques) sont dans commandechart.cpp.
// =============================================================================
#include "animations.h"   // v46 : onglets qui glissent
#include "pdfmaison.h"
#include "gabarit.h"
#include "corbeille.h"
#include "atelierinterface.h"
#include "stockinterface.h"   // clic sur une notification de l'Atelier : ouvre la demande
#include "mainwindow.h"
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
#include "fenetres.h"      // fenêtres de message communes (module Design)
#include "langue.h"   // module Langue : français / arabe
#include "ui_mainwindow.h"
#include "commande.h"
#include "commandechart.h"
#include "animations.h"   // camion de la commande passée
#include "produit.h"
#include "dialogue.h"   // fenêtres de message communes (design/dialogue.h)
// devis, fabrication, facture : module Produits (produit.h / produitinterface.h)
#include "produitinterface.h"
#ifdef AVEC_EQUIPEMENT
#include "equipementinterface.h"   // demande d'entretien : ouvre le planning d'entretien
#endif
#ifdef AVEC_FOURNISSEUR
#include "fournisseurinterface.h"   // achats : page web du fournisseur, onglet Achats
#endif

#include <QJsonArray>
#include <QElapsedTimer>
#include <QVariantAnimation>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QAbstractButton>
#include <QApplication>
#include <QButtonGroup>
#include <QCalendarWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDate>
#include <QDateEdit>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMap>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPageSize>
#include <QPainter>
#include <QPainterPath>
#include <QPdfWriter>
#include <QPixmap>
#include <QPrintDialog>
#include <QPrinter>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QStyle>
#include <QTableWidget>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextStream>
#include <QTime>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QVariant>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QPieSeries>
#include <QtCharts/QPieSlice>
#include <algorithm>
#include <private/qzipwriter_p.h>
#include "tableauimprimable.h"
#include <cmath>
#include <vector>
#include <cstdlib>
// nouveaux métiers (PARTIE 6)
#include <QCryptographicHash>
#include <QHostAddress>
#include <QImage>
#include <QMouseEvent>
#include <QNetworkInterface>
#include <QProgressBar>
#include <QRandomGenerator>
#include <QTabWidget>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrlQuery>
#include <QCoreApplication>
#include <QSoundEffect>

// Sons de la commande (sounds/commande.wav, sounds/fete.wav) : module Paramètres (classe Sons),
// coupés quand l'utilisateur retire les sons dans « Mon profil »
#include "parametres.h"

#include <QClipboard>
#include <QCryptographicHash>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>

// Prix des produits HORS TAXES : le client paie HT + TVA 19 % + timbre fiscal (mêmes taux que le devis)
double ttcDepuisHt(double ht) { return ht > 0 ? ht * (1.0 + Produit::TAUX_TVA) + Produit::TIMBRE_FISCAL : 0.0; }
double totalTtcCmd(const Commande &c) { return ttcDepuisHt(c.getTotal()); }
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

// #############################################################################
//  PARTIE 1 : classe Commande
// #############################################################################



// #############################################################################
//  COMMANDE (Modele) : requetes preparees  prepare() + bindValue() + exec()
// #############################################################################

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

// =============================================================================
//  CRUD - CREATE : Commande::ajouter()
// -----------------------------------------------------------------------------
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
// =============================================================================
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
    if (!db.commit()) return false;

    QString detail = QString("Commande enregistrée · %1 DT").arg(QString::number(getTotal(), 'f', 3));
    if (remise > 0) detail += remiseImposee >= 0 ? QString(" (remise du devis %1 %)").arg(remise)
                                                 : QString(" (remise fidélité %1 %)").arg(remise);
    if (credit > 0) detail += " · payée à crédit";
    journaliser(id, "Création", detail);
    return true;
}

// =============================================================================
//  CRUD - READ : Commande::afficher() et Commande::chercher()
// -----------------------------------------------------------------------------
//  afficher() : toutes les commandes (les plus récentes d'abord) dans un QSqlQueryModel,
//               avec le nom de chaque colonne -> remplit le tableau de la page Commandes.
//  chercher(id) : lit UNE commande (fiche détail, modification, étiquette...) :
//               1) la ligne de COMMANDE        2) ses produits dans CONTENIR (+ PRODUIT pour
//               le nom et le prix du paquet)   3) son livreur dans LIVRER.
//               Retourne false si la commande n'existe pas.
// =============================================================================
QSqlQueryModel *Commande::afficher()
{
    QSqlQueryModel *model = new QSqlQueryModel();
    model->setQuery("SELECT ID, CLIENT, DATE_COMMANDE, MONTANT, STATUT, PAIEMENT, LIVREUR, STATUT_LIVRAISON "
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
                  "ADRESSE, LIVREUR, DATE_LIVRAISON, STATUT_LIVRAISON, NVL(REMISE, 0) FROM COMMANDE WHERE ID = :id");
    query.bindValue(":id", id);
    if (!query.exec() || !query.next()) return false;
    remise = query.value(10).toDouble();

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

    // produits de la commande (CONTENIR + PRODUIT)
    lignes.clear();
    QSqlQuery qLignes;
    qLignes.prepare("SELECT ID_PRODUIT, QUANTITE, COMPOSITION FROM CONTENIR "
                    "WHERE ID_COMMANDE = :id ORDER BY ID_PRODUIT");
    qLignes.bindValue(":id", id);
    if (qLignes.exec()) {
        while (qLignes.next()) {
            Produit p;                                   // classe du module Produit
            LigneCommande l;
            l.idProduit = qLignes.value(0).toInt();
            l.quantite = qLignes.value(1).toInt();
            l.composition = lireCompositionCmd(qLignes.value(2).toString());
            if (p.charger(l.idProduit)) {
                l.nom = p.nom();
                if (l.composition.isEmpty())             // paquet standard du produit
                    l.composition = p.composition();
                l.prix = p.prixPiece() * l.pieces();
            }
            lignes.append(l);
        }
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

// =============================================================================
//  CRUD - UPDATE : Commande::modifier()
// -----------------------------------------------------------------------------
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
// =============================================================================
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
    if (!del1.exec() || !del2.exec() || !enregistrerLignesEtLivreur(erreur)) {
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
    if (!db.commit()) return false;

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

// =============================================================================
//  CRUD - DELETE : Commande::supprimer(id)
// -----------------------------------------------------------------------------
//  Règle    : on ne supprime qu'une commande en Préparation ou Annulée (peutSupprimer).
//             Une commande livrée reste dans l'historique ; une commande en cours de
//             livraison doit d'abord être annulée.
//  Étapes   : 1) les paquets réservés reviennent en stock ;
//             2) DELETE FROM COMMANDE : les lignes de CONTENIR et LIVRER partent aussi
//                (clés étrangères ON DELETE CASCADE) ;
//             3) commit() ou rollback().
// =============================================================================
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
        if (l.exec())
            while (l.next()) {
                QString nom;
                for (const LigneCommande &lc : c.lignes)
                    if (lc.idProduit == l.value(0).toInt()) nom = lc.nom;
                lignesBrutes.append(QJsonObject{{"idProduit", l.value(0).toInt()}, {"quantite", l.value(1).toInt()},
                                                {"composition", l.value(2).toString()}, {"nom", nom}});
            }
        sauvegarde["lignes"] = lignesBrutes;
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
    const double credit = impactCredit(paiement, statut, montant);
    if (credit > 0) {
        if (idClient.isEmpty()) return echec("Le client de cette commande à crédit n'existe plus.");
        const CreditClient cc = creditClient(idClient);
        if (cc.credit + credit > cc.plafond + 0.0005)
            return echec(QString("Restauration impossible : le crédit de %1 dépasserait son plafond "
                                 "(%2 + %3 > %4 DT).").arg(o.value("client").toString())
                             .arg(cc.credit, 0, 'f', 3).arg(credit, 0, 'f', 3).arg(cc.plafond, 0, 'f', 3));
    }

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

// ---------------------------------------------------------------------------
//  Choix automatique du livreur selon la ville de livraison
// ---------------------------------------------------------------------------
namespace {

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
    auto executer = [](const QString &sql, const char *quoi) {
        QSqlQuery q;
        if (!q.exec(sql)) qWarning("%s : %s", quoi, qPrintable(q.lastError().text()));
        return q.isActive();
    };
    QSqlQuery test;
    if (!test.exec("SELECT COMPOSITION FROM CONTENIR WHERE 1 = 0"))
        executer("ALTER TABLE CONTENIR ADD (COMPOSITION VARCHAR2(100))", "CONTENIR.COMPOSITION");

    // ---- nouveaux métiers (PARTIE 9) : bases installées avant ----
    // remise de fidélité de la commande (%)
    if (!test.exec("SELECT REMISE FROM COMMANDE WHERE 1 = 0"))
        executer("ALTER TABLE COMMANDE ADD (REMISE NUMBER(5,2) DEFAULT 0 NOT NULL)", "COMMANDE.REMISE");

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
            executer("ALTER TABLE COMMANDE DROP CONSTRAINT CK_COMMANDE_PAIEMENT", "CK_COMMANDE_PAIEMENT (suppression)");
        executer("ALTER TABLE COMMANDE ADD CONSTRAINT CK_COMMANDE_PAIEMENT_CR CHECK (PAIEMENT IN "
                 "('En attente', UNISTR('Pay\\00E9'), UNISTR('Rembours\\00E9'), UNISTR('\\00C0 cr\\00E9dit')))",
                 "CK_COMMANDE_PAIEMENT_CR (À crédit)");
    }

    // historique (timeline) de chaque commande : un attribut de COMMANDE (pas de nouvelle table)
    if (!test.exec("SELECT HISTORIQUE FROM COMMANDE WHERE 1 = 0"))
        executer("ALTER TABLE COMMANDE ADD (HISTORIQUE VARCHAR2(4000))", "COMMANDE.HISTORIQUE");

    // ---- paiement, facture, client ----
    // mode de règlement (Espèces, Chèque n° …, Virement, Traite…)
    if (!test.exec("SELECT MODE_PAIEMENT FROM COMMANDE WHERE 1 = 0"))
        executer("ALTER TABLE COMMANDE ADD (MODE_PAIEMENT VARCHAR2(200))", "COMMANDE.MODE_PAIEMENT");
    // facture : numéro chronologique FA-AAAA-NNNN, jamais réutilisé
    if (!test.exec("SELECT NUM_FACTURE, DATE_FACTURE FROM COMMANDE WHERE 1 = 0")) {
        executer("ALTER TABLE COMMANDE ADD (NUM_FACTURE VARCHAR2(20), DATE_FACTURE DATE)", "COMMANDE.NUM_FACTURE");
        executer("ALTER TABLE COMMANDE ADD CONSTRAINT UQ_COMMANDE_FACTURE UNIQUE (NUM_FACTURE)", "UQ_COMMANDE_FACTURE");
    }
    // client : matricule fiscal (obligatoire sur la facture d'un professionnel) + accord marketing
    if (!test.exec("SELECT MATRICULE_FISCAL FROM CLIENT_INFOS WHERE 1 = 0"))
        executer("CREATE TABLE CLIENT_INFOS ("
                 " ID_CLIENT VARCHAR2(10) CONSTRAINT PK_CLIENT_INFOS PRIMARY KEY"
                 "   CONSTRAINT FK_CLIENT_INFOS_CLIENT REFERENCES CLIENTS (ID) ON DELETE CASCADE,"
                 " MATRICULE_FISCAL VARCHAR2(30),"
                 " ACCORD_MARKETING NUMBER(1) DEFAULT 0 NOT NULL)", "CLIENT_INFOS");
}

// =============================================================================
//  CONTRÔLES DE SAISIE ET RÈGLES DE GESTION (cohérence des données)
// -----------------------------------------------------------------------------
//  verifier() est appelée par ajouter() et modifier() : même si l'interface laissait
//  passer une erreur, la classe refuse d'écrire une commande incohérente en base.
//  Cycle de vie : Préparation -> En cours -> Livrée, ou Annulée (à partir de Préparation
//  ou En cours). Le statut de la livraison suit toujours le statut de la commande.
// =============================================================================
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

// ----------------------------- NOTIFICATIONS ---------------------------------
// Alertes de la cloche, calculées à partir des commandes :
//   - en retard          : pas encore livrée et la date de livraison est passée
//   - à livrer aujourd'hui / demain
//   - à expédier         : en préparation depuis 3 jours ou plus
//   - paiement en attente : livrée mais pas encore payée
QVector<NotificationCommande> Commande::notifications()
{
    QVector<NotificationCommande> liste;
    QSqlQuery query;
    if (!query.exec("SELECT ID, CLIENT, STATUT, PAIEMENT, DATE_COMMANDE, DATE_LIVRAISON FROM COMMANDE "
                    "WHERE ID LIKE 'CMD-%' ORDER BY DATE_LIVRAISON, ID"))
        return liste;

    const QDate aujourdhui = QDate::currentDate();
    while (query.next()) {
        NotificationCommande n;
        n.id = query.value(0).toString();
        n.client = query.value(1).toString();
        const QString statut = query.value(2).toString();
        const QString paiement = query.value(3).toString();
        const QDate dateCommande = query.value(4).toDate();
        const QDate dateLivraison = query.value(5).toDate();

        if (statut == "Livrée") {
            if (paiement != "En attente") continue;
            n.type = NotificationCommande::Impaye;
            n.titre = "Paiement en attente";
            n.detail = dateLivraison.isValid()
                ? QString("Livrée le %1, pas encore payée").arg(dateLivraison.toString("dd/MM"))
                : QString("Livrée, pas encore payée");
        } else if (statut == "Annulée") {
            continue;
        } else if (dateLivraison.isValid() && dateLivraison < aujourdhui) {
            const qint64 jours = dateLivraison.daysTo(aujourdhui);
            n.type = NotificationCommande::Retard;
            n.titre = "Livraison en retard";
            n.detail = QString("%1 jour%2 de retard · prévue le %3")
                           .arg(jours).arg(jours > 1 ? "s" : "").arg(dateLivraison.toString("dd/MM"));
        } else if (dateLivraison == aujourdhui) {
            n.type = NotificationCommande::Aujourdhui;
            n.titre = "À livrer aujourd'hui";
            n.detail = statut == "Préparation" ? QString("Encore en préparation : à expédier vite")
                                               : QString("En cours de livraison");
        } else if (dateLivraison == aujourdhui.addDays(1)) {
            n.type = NotificationCommande::Demain;
            n.titre = "Livraison prévue demain";
            n.detail = QString("Statut : %1").arg(statut);
        } else if (statut == "Préparation" && dateCommande.isValid() && dateCommande.daysTo(aujourdhui) >= 3) {
            n.type = NotificationCommande::AExpedier;
            n.titre = "À expédier";
            n.detail = QString("En préparation depuis %1 jours").arg(dateCommande.daysTo(aujourdhui));
        } else {
            continue;
        }
        liste.append(n);
    }
    // les plus urgentes d'abord (ordre de l'énumération), puis par date de livraison
    std::stable_sort(liste.begin(), liste.end(), [](const NotificationCommande &a, const NotificationCommande &b) {
        return a.type < b.type;
    });
    return liste;
}

// ----------------------------- EXPORT EXCEL ----------------------------------
// Commandes d'un statut (statut vide = toutes), triees selon la date de commande
QSqlQueryModel *Commande::listerPourExport(QString statut)
{
    QSqlQuery query;
    query.prepare("SELECT ID, CLIENT, DATE_COMMANDE, MONTANT, STATUT, PAIEMENT, ADRESSE, LIVREUR, "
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

QVector<LivraisonEnRetard> Commande::listerLivraisonsEnRetard()
{
    QVector<LivraisonEnRetard> liste;
    QSqlQuery query;
    query.prepare("SELECT ID, NUM_LIVRAISON, CLIENT, DATE_LIVRAISON FROM COMMANDE "
                  "WHERE ID LIKE 'CMD-%' AND DATE_LIVRAISON < TRUNC(SYSDATE) "
                  "AND STATUT NOT IN (:livree, :annulee) "
                  "AND (STATUT_LIVRAISON IS NULL OR STATUT_LIVRAISON <> :livree2) "
                  "ORDER BY DATE_LIVRAISON");
    query.bindValue(":livree", QStringLiteral("Livrée"));
    query.bindValue(":annulee", QStringLiteral("Annulée"));
    query.bindValue(":livree2", QStringLiteral("Livrée"));
    if (!query.exec()) return liste;
    while (query.next()) {
        LivraisonEnRetard l;
        l.idCommande = query.value(0).toString();
        l.numLivraison = query.value(1).toString();
        l.client = query.value(2).toString();
        l.datePrevue = query.value(3).toDate();
        liste.append(l);
    }
    return liste;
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

// #############################################################################
//  PARTIE 2 : métiers avancés
// #############################################################################


// =============================================================================
//  METIERS AVANCES du module Commande (intégrés depuis « commande+metiervancee »)
//   1) saisie à la voix   2) OCR d'un bon   3) étiquette + code-barres
//   4) notifications Windows   5) e-mail au client
//  Les produits viennent de la classe Produit (module Produits).
// =============================================================================

// #############################################################################
//  METIER 1 : SAISIE DE LA COMMANDE A LA VOIX
// #############################################################################
//  Bouton « Dicter » du formulaire. L'utilisateur dit par exemple :
//    « client Amira, deux robes et un kaftan, payé ».
//  1) CommandeVocale::ecouter() : reconnaissance vocale de Windows (System.Speech, en local,
//     sans Internet) avec une grammaire faite des vrais clients et produits de la base ;
//  2) CommandeVocale::analyser() : on trouve dans le texte le client, les produits et leurs
//     quantités (chiffres ou mots : « deux », « trois »...), le statut et le paiement ;
//  3) MainWindow::appliquerDictee() remplit le formulaire ; l'utilisateur vérifie puis enregistre.
// #############################################################################
//  1) ECOUTE : la voix -> du texte
//     On utilise la reconnaissance vocale integree a Windows (System.Speech),
//     lancee par PowerShell : rien a installer, et ca marche sans Internet.
// #############################################################################
namespace {

// Script PowerShell : ecoute le micro une fois et ecrit le texte reconnu
const char *SCRIPT_ECOUTE = R"PS(
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
try {
    Add-Type -AssemblyName System.Speech
    $infos = [System.Speech.Recognition.SpeechRecognitionEngine]::InstalledRecognizers()
    if ($infos.Count -eq 0) { Write-Output 'ERREUR:Aucune reconnaissance vocale installee sur Windows.'; exit }
    $fr = $infos | Where-Object { $_.Culture.TwoLetterISOLanguageName -eq 'fr' } | Select-Object -First 1
    $en = $infos | Where-Object { $_.Culture.TwoLetterISOLanguageName -eq 'en' } | Select-Object -First 1
    if ($fr)     { $rec = New-Object System.Speech.Recognition.SpeechRecognitionEngine($fr) }
    elseif ($en) { $rec = New-Object System.Speech.Recognition.SpeechRecognitionEngine($en) }
    else         { $rec = New-Object System.Speech.Recognition.SpeechRecognitionEngine($infos[0]) }
    # grammaire : Windows ne reconnait que les mots de la liste (francais ou anglais)
    if ($rec.RecognizerInfo.Culture.TwoLetterISOLanguageName -eq 'fr') { $mots = __MOTS_FR__ } else { $mots = __MOTS_EN__ }
    $choix = New-Object System.Speech.Recognition.Choices
    foreach ($m in $mots) { $choix.Add([string[]]@($m)) }
    $gb = New-Object System.Speech.Recognition.GrammarBuilder
    $gb.Culture = $rec.RecognizerInfo.Culture
    $gb.Append($choix, 1, 40)
    $rec.LoadGrammar((New-Object System.Speech.Recognition.Grammar($gb)))
    $rec.SetInputToDefaultAudioDevice()
    $rec.InitialSilenceTimeout = [TimeSpan]::FromSeconds(6)
    $rec.EndSilenceTimeout = [TimeSpan]::FromSeconds(1.5)
    Write-Output ('LANGUE:' + $rec.RecognizerInfo.Culture.Name)
    $r = $rec.Recognize([TimeSpan]::FromSeconds(20))
    if ($r) { Write-Output ('TEXTE:' + $r.Text) } else { Write-Output 'ERREUR:Aucune parole reconnue. Parlez juste apres le clic.' }
} catch {
    Write-Output ('ERREUR:' + $_.Exception.Message)
}
)PS";

// tableau PowerShell : @('mot1','mot2',...)
QString tableauPS(const QStringList &mots)
{
    QStringList r;
    for (QString m : mots) {
        m = m.simplified();
        if (m.isEmpty()) continue;
        r << "'" + m.replace("'", "''") + "'";
    }
    r.removeDuplicates();
    return "@(" + r.join(',') + ")";
}

// les mots que Windows a le droit de reconnaitre
QStringList vocabulaire(bool francais, const QStringList &clients, const QList<Produit> &produits)
{
    QStringList v = clients;
    for (const QString &c : clients)                                    // « Amira Ben Salah » -> « Amira »
        v << c.section(' ', 0, 0);
    for (const Produit &p : produits) {
        const QString premier = p.nom().section(' ', 0, 0).toLower();   // « Robe brodée » -> « robe »
        v << premier << premier + "s" << p.nom().toLower();
    }
    if (francais) {
        v << "client" << "cliente" << "pour" << "et" << "avec" << "commande"
          << "un" << "une" << "deux" << "trois" << "quatre" << "cinq" << "six" << "sept" << "huit" << "neuf" << "dix"
          << "paquet" << "paquets" << "caftan" << "caftans"
          << "statut" << "en préparation" << "préparation" << "en cours" << "livrée" << "annulée"
          << "paiement" << "payé" << "payée" << "en attente" << "non payé" << "remboursé" << "remboursée";
    } else {
        v << "customer" << "client" << "for" << "and" << "with" << "order"
          << "one" << "a" << "two" << "three" << "four" << "five" << "six" << "seven" << "eight" << "nine" << "ten"
          << "pack" << "packs" << "dress" << "dresses" << "skirt" << "skirts" << "sweater" << "sweaters"
          << "pants" << "trousers" << "kaftan" << "kaftans" << "caftan" << "caftans"
          << "status" << "preparation" << "in progress" << "delivered" << "cancelled"
          << "payment" << "paid" << "not paid" << "unpaid" << "pending" << "refunded";
    }
    return v;
}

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

    m_process = new QProcess(this);
    connect(m_process, &QProcess::finished, this, &CommandeVocale::termine);
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            emit erreur(QStringLiteral("Impossible de lancer PowerShell."));
            m_process->deleteLater();
            m_process = nullptr;
        }
    });

    // le script est passe en Base64 (UTF-16) : pas de probleme de guillemets
    QString script = QString::fromUtf8(SCRIPT_ECOUTE);
    script.replace("__MOTS_FR__", tableauPS(vocabulaire(true, clients, produits)));
    script.replace("__MOTS_EN__", tableauPS(vocabulaire(false, clients, produits)));
    const QByteArray utf16(reinterpret_cast<const char *>(script.utf16()), script.size() * 2);
    m_process->start("powershell.exe", {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass",
                                        "-EncodedCommand", QString::fromLatin1(utf16.toBase64())});

    // securite : on n'ecoute jamais plus de 30 secondes
    QTimer::singleShot(30000, m_process, [p = m_process] {
        if (p->state() != QProcess::NotRunning) p->kill();
    });
}

void CommandeVocale::termine(int, QProcess::ExitStatus)
{
    const QString sortie = QString::fromUtf8(m_process->readAllStandardOutput());
    m_process->deleteLater();
    m_process = nullptr;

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

// #############################################################################
//  2) ANALYSE : le texte -> client, produits, quantites, statut, paiement
// #############################################################################
namespace {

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
        {"douze", 12}, {"quinze", 15}, {"vingt", 20},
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
    else if (phrase.contains(" en attente ") || phrase.contains(" non paye") || phrase.contains(" pas paye")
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
    for (int i = 0; i < mots.size(); ++i) {
        const QString m = singulier(mots[i]);
        if (!cles.contains(m)) continue;
        const Produit &p = produits[cles.value(m)];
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
        const bool signeFois = (i + 1 < mots.size()) && (mots[i + 1] == "x" || mots[i + 1] == "×" || mots[i + 1] == "*");
        if (i + 1 < mots.size() && reFois.match(mots[i + 1]).hasMatch())
            q = reFois.match(mots[i + 1]).captured(1).toInt();
        else if (signeFois && i + 2 < mots.size() && nombre(mots[i + 2]) > 0)
            q = nombre(mots[i + 2]);
        else if (i >= 2 && (mots[i - 1] == "x" || mots[i - 1] == "×" || mots[i - 1] == "*") && nombre(mots[i - 2]) > 0)
            q = nombre(mots[i - 2]);
        if (!quantites.contains(p.id())) ordre << p.id();
        quantites[p.id()] += q;
        positionsProduits.insert(i);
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

// #############################################################################
//  METIER 2 : COMMANDE A PARTIR D'UNE IMAGE (OCR)
// #############################################################################
//  Bouton « Lire un bon » (ou glisser une photo sur la page) : la photo d'un bon de commande
//  (texte imprimé ou bien lisible) est lue par l'OCR intégré à Windows (Windows.Media.Ocr, sans
//  Internet). Le texte lu passe par la même analyse que la dictée (métier 1) et remplit le
//  formulaire : client, produits, quantités, paiement.
namespace {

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

// #############################################################################
//  METIER 3 : ETIQUETTE D'EXPEDITION + CODE-BARRES
// #############################################################################
//  Pour chaque commande : une étiquette à coller sur le colis, avec l'expéditeur, le client,
//  l'adresse, le livreur, la date prévue, la liste des produits et un code-barres Code 128
//  du numéro de la commande (CMD-001), dessiné avec QPainter (aucune bibliothèque externe).
//  Aperçu à l'écran, puis impression (QPrinter) ou enregistrement en PDF (QPdfWriter).
namespace {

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

// #############################################################################
//  METIER 4 : NOTIFICATIONS WINDOWS
// #############################################################################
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
    menu->addAction(QStringLiteral("Vérifier maintenant"), this, [this] { verifier(true); });
    menu->addSeparator();
    menu->addAction(QStringLiteral("Quitter"), qApp, &QApplication::quit);
    m_tray->setContextMenu(menu);

    // clic sur l'icone ou sur la notification -> on rouvre la fenetre
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick) afficherFenetre();
    });
    connect(m_tray, &QSystemTrayIcon::messageClicked, this, [this] { afficherFenetre(); });
    m_tray->show();

    // les alertes automatiques viennent maintenant du centre de notifications (notifications.cpp) :
    // ici, verification seulement sur demande (menu « Vérifier maintenant »)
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

void NotificationsCommandes::prevenirFermeture()
{
    if (m_fermetureSignalee) return;
    m_fermetureSignalee = true;
    notifier(QStringLiteral("Dar el san3aa"),
             QStringLiteral("L'application reste ouverte ici pour vous prévenir.\n"
                            "Clic droit sur l'icône → Quitter pour la fermer."));
}

void NotificationsCommandes::verifier(bool afficherSiRien)
{
    if (!m_tray) return;
    QStringList alertes;
    bool grave = false;

    // 1) stock des produits (table PRODUIT) : rupture / stock faible
    for (const Produit &p : Produit::lister()) {
        const QString cle = QString("stock:%1:%2").arg(p.id()).arg(p.stockPaquets());
        if (p.stockPaquets() <= 0) {
            if (afficherSiRien || !m_dejaSignales.contains(cle))
                alertes << QStringLiteral("%1 : rupture de stock").arg(p.nom());
            m_dejaSignales.insert(cle);
            grave = true;
        } else if (p.stockPaquets() <= SEUIL_STOCK_FAIBLE) {
            if (afficherSiRien || !m_dejaSignales.contains(cle))
                alertes << QStringLiteral("%1 : plus que %2 paquet(s) en stock").arg(p.nom()).arg(p.stockPaquets());
            m_dejaSignales.insert(cle);
        }
    }

    // 2) livraisons en retard
    const QDate aujourdhui = QDate::currentDate();
    for (const LivraisonEnRetard &l : Commande::listerLivraisonsEnRetard()) {
        const QString cle = "retard:" + l.numLivraison;
        if (afficherSiRien || !m_dejaSignales.contains(cle))
            alertes << QStringLiteral("%1 (%2) : livraison en retard de %3 jour(s)")
                           .arg(l.numLivraison, l.client).arg(l.datePrevue.daysTo(aujourdhui));
        m_dejaSignales.insert(cle);
        grave = true;
    }

    // 3) commandes en preparation depuis plus de 2 jours
    QSqlQueryModel *model = Ctmp.afficher();
    for (int r = 0; r < model->rowCount(); ++r) {
        const QString statut = model->index(r, 4).data().toString();
        const QDate date = model->index(r, 2).data().toDate();
        if (statut != QStringLiteral("Préparation") || !date.isValid() || date.daysTo(aujourdhui) < 2) continue;
        const QString id = model->index(r, 0).data().toString();
        const QString cle = "prep:" + id;
        if (afficherSiRien || !m_dejaSignales.contains(cle))
            alertes << QStringLiteral("%1 (%2) attend en préparation depuis %3 jours")
                           .arg(id, model->index(r, 1).data().toString()).arg(date.daysTo(aujourdhui));
        m_dejaSignales.insert(cle);
    }
    delete model;

    if (alertes.isEmpty()) {
        if (afficherSiRien)
            notifier(QStringLiteral("Dar el san3aa"),
                     QStringLiteral("Rien à signaler : stock, livraisons et commandes à jour."));
        return;
    }

    // une seule notification qui resume tout (Windows n'en affiche qu'une a la fois)
    QString message = alertes.mid(0, 4).join('\n');
    if (alertes.size() > 4) message += QStringLiteral("\n… et %1 autre(s)").arg(alertes.size() - 4);
    notifier(QStringLiteral("Dar el san3aa : %1 alerte(s)").arg(alertes.size()), message,
             grave ? QSystemTrayIcon::Warning : QSystemTrayIcon::Information);
}

void NotificationsCommandes::verifierStockCommande(const QString &idCommande, const QSet<int> &idsProduits)
{
    QStringList alertes;
    bool rupture = false;
    for (const Produit &p : Produit::lister()) {
        if (!idsProduits.contains(p.id())) continue;
        if (p.stockPaquets() <= 0) {
            alertes << QStringLiteral("%1 : rupture de stock").arg(p.nom());
            rupture = true;
        } else if (p.stockPaquets() <= SEUIL_STOCK_FAIBLE) {
            alertes << QStringLiteral("%1 : plus que %2 paquet(s) en stock").arg(p.nom()).arg(p.stockPaquets());
        } else {
            continue;
        }
        // deja signale : la verification des 5 minutes ne le repete pas
        m_dejaSignales.insert(QString("stock:%1:%2").arg(p.id()).arg(p.stockPaquets()));
    }
    if (alertes.isEmpty()) return;

    const QString titre = rupture ? QStringLiteral("Rupture de stock après la commande %1").arg(idCommande)
                                  : QStringLiteral("Stock faible après la commande %1").arg(idCommande);
    const QString message = alertes.join('\n');
    if (m_tray)
        notifier(titre, message, rupture ? QSystemTrayIcon::Warning : QSystemTrayIcon::Information);
    else                                       // pas de zone de notification : message dans l'application
        Fenetre::warning(m_fenetre, titre, message);
}

// #############################################################################
//  METIER 5 : E-MAIL AU CLIENT QUAND LA LIVRAISON EST PLANIFIEE
// #############################################################################
//  Après l'enregistrement d'une commande, le client reçoit un e-mail (adresse lue dans
//  CLIENTS.EMAIL) avec le récapitulatif : produits, total, livreur et date de livraison.
//  En cas de modification, l'e-mail liste seulement ce qui a changé. Envoi par SMTP (Gmail)
//  en arrière-plan (QProcess) : l'application ne se bloque pas pendant l'envoi.
namespace {

// Script PowerShell : envoi par SMTP, etape par etape (EHLO, STARTTLS en TLS 1.2, AUTH LOGIN,
// MAIL FROM, RCPT TO, DATA). On n'utilise pas .NET SmtpClient : avec Gmail il coupe la connexion
// (« net_io_connectionclosed ») et cache la vraie reponse du serveur.
// Les valeurs arrivent par des variables d'environnement : pas de probleme de guillemets ni d'accents.
const char *SCRIPT_MAIL = R"PS(
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$b64 = { param($x) [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($x)) }
try {
    $tcp = New-Object System.Net.Sockets.TcpClient($env:DS_SERVEUR, [int]$env:DS_PORT)
    $flux = $tcp.GetStream(); $flux.ReadTimeout = 20000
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
    Commande 'STARTTLS' '220'
    $ssl = New-Object System.Net.Security.SslStream($flux, $false)
    $ssl.AuthenticateAsClient($env:DS_SERVEUR, $null, [System.Security.Authentication.SslProtocols]::Tls12, $false)
    $lire = New-Object IO.StreamReader($ssl); $ecrire = New-Object IO.StreamWriter($ssl)
    $ecrire.NewLine = "`r`n"; $ecrire.AutoFlush = $true
    Commande 'EHLO darsan3a' '250'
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
            $parties += '--' + $rel + "`r`nContent-Type: image/png; name=`"" + $im[0] + ".png`"`r`n" +
                        "Content-Transfer-Encoding: base64`r`nContent-ID: <" + $im[0] + ">`r`n" +
                        "Content-Disposition: inline; filename=`"" + $im[0] + ".png`"`r`n`r`n" +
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

// -----------------------------------------------------------------------------
//  COMPTE GMAIL QUI ENVOIE LES E-MAILS AUX CLIENTS  (a remplir une seule fois)
//   1) Compte Google -> Securite -> activer la « Validation en deux etapes »
//   2) https://myaccount.google.com/apppasswords : creer un mot de passe
//      d'application (nom : Dar el San3aa) -> 16 lettres « abcd efgh ijkl mnop »
//   3) Mettre l'adresse Gmail et ces 16 lettres ci-dessous (PAS le mot de passe normal)
// -----------------------------------------------------------------------------
const QString MailLivraison::EXPEDITEUR = "darsan3aa@gmail.com";
const QString MailLivraison::NOM_EXPEDITEUR = "Dar el San3aa";
const QString MailLivraison::SERVEUR_SMTP = "smtp.gmail.com";
const int MailLivraison::PORT_SMTP = 587;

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
        "<div style=\"font-family:'DS Manrope';color:#16363A;max-width:560px\">"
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
                "<span style=\"color:#4B6461;font-size:13px\">À la livraison, ouvrez ce lien pour signer et "
                "confirmer la réception.</span>";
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

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("DS_DE", EXPEDITEUR.trimmed());
    env.insert("DS_MDP", QString(motDePasseMail()).remove(' '));   // « abcd efgh ... » : Google ignore les espaces
    env.insert("DS_NOM", NOM_EXPEDITEUR);
    env.insert("DS_SERVEUR", SERVEUR_SMTP);
    env.insert("DS_PORT", QString::number(PORT_SMTP));
    env.insert("DS_A", destinataire);
    env.insert("DS_SUJET", sujet(c, modification));
    const QString html = corpsHtml(c, modification, changements);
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
            message += "\n\nVérifiez MailLivraison::EXPEDITEUR (commande.cpp) et le fichier cle_mail.txt (à côté du projet) "
                       "partie e-mail de commande.cpp (mot de passe d'application Google, pas le mot de passe normal).";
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

// -----------------------------------------------------------------------------
//  Métier 6 : SMS au client (Tunisie SMS - API Rest JSON)
// -----------------------------------------------------------------------------
// ==================== A REMPLIR (compte MyStudents Tunisie SMS) ====================
//  CLÉ    : fichier cle_sms.txt (une ligne) dans le dossier du projet ou de l'exécutable,
//           avec la clé de « API Rest JSON ». Ce fichier n'est PAS envoyé sur GitHub (.gitignore).
//  SENDER  : l'expéditeur (entête du SMS) autorisé sur votre compte MyStudents
const QString SmsCommande::URL_API = "https://mystudents.tunisiesms.tn/api/sms";
const QString SmsCommande::SENDER  = "TunSMS Test";   // seul expéditeur autorisé ; mettre "DarSan3aa" quand Tunisie SMS l'aura validé
// ===================================================================================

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
    // SMS coupés pour le moment (le solde Tunisie SMS s'épuise) : remettre true pour les réactiver
    static const bool SMS_ACTIFS = false;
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


// #############################################################################
//  PARTIE 3 : centre de notifications (cloche)
// #############################################################################



namespace {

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

// =============================================================================
//  METIER 6 : CENTRE DE NOTIFICATIONS DE L'APPLICATION (cloche en haut à droite)
// -----------------------------------------------------------------------------
//  Toutes les 20 secondes (et après chaque opération), verifier() relit la base et compare
//  avec la lecture précédente (instantané gardé dans notifications.json) :
//    - événements : nouvelle commande, changement de statut, nouveau client / fournisseur /
//      produit / équipement / employé, livraison d'un fournisseur (le stock augmente) ;
//    - situations : retard de livraison, livraison aujourd'hui / demain, commande à expédier,
//      paiement en attente, rupture ou stock faible, équipement en panne, maintenance proche,
//      article très demandé (-> lancer la production).
//  Le badge compte les notifications pas encore vues ; il disparaît quand on ferme la liste.
// =============================================================================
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

void CentreNotifications::sauver() const
{
    QJsonArray liste, retirees;
    for (const NotificationApp &n : m_liste) liste.append(versJson(n));
    for (const QString &c : m_retirees) retirees.append(c);
    QJsonObject inst;
    for (auto it = m_instantane.begin(); it != m_instantane.end(); ++it) inst.insert(it.key(), it.value());

    QFile f(chemin());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    f.write(QJsonDocument(QJsonObject{{"version", 2}, {"notifications", liste}, {"retirees", retirees}, {"instantane", inst}})
                .toJson(QJsonDocument::Compact));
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
    if (q.exec("SELECT ID, CLIENT, STATUT, MONTANT, STATUT_LIVRAISON, PAIEMENT, DATE_COMMANDE, DATE_LIVRAISON "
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

void CentreNotifications::toutRetirer()
{
    for (const NotificationApp &n : std::as_const(m_liste))
        if (n.situation) m_retirees.insert(n.cle);
    m_liste.clear();
    sauver();
    emit changee();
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
    return int(std::count_if(m_liste.begin(), m_liste.end(), [](const NotificationApp &n) { return !n.vue; }));
}

void CentreNotifications::toutMarquerVu()
{
    bool change = false;
    for (NotificationApp &n : m_liste)
        if (!n.vue) { n.vue = true; change = true; }
    if (!change) return;
    sauver();
    emit changee();
}

// #############################################################################
//  PARTIE 4 : page Commandes
// #############################################################################



// =============================================================================
// MODULE COMMANDE : page de la liste + formulaire (ajout / modification) + détail
// =============================================================================
// Page « pageCommandes » de mainwindow.ui : liste des commandes + formulaire (formCommande).
// Toutes les requêtes SQL sont dans la classe métier Commande (commande.h / commande.cpp) ;
// le graphique « Répartition des commandes » est la classe CommandeChart (commandechart.cpp) ;
// les produits viennent de la classe Produit (module Produits), les clients de la table CLIENTS
// et les livreurs des employés dont le poste est « Livreur ».

namespace {

QString montantCmd(double v) { return QLocale(QLocale::French).toString(v, 'f', 3); }

QWidget *badgeCmd(const QString &texte, const QString &fond, const QString &couleur)
{
    auto *conteneur = new QWidget;
    auto *lay = new QHBoxLayout(conteneur);
    lay->setContentsMargins(2, 0, 2, 0);
    auto *badge = new QLabel(QStringLiteral("● ") + texte);
    badge->setAlignment(Qt::AlignCenter);
    badge->setFixedHeight(20);
    badge->setStyleSheet(QString("background:%1;color:%2;border-radius:10px;padding:0 6px;"
                                 "font-size:10px;font-weight:bold;").arg(fond, couleur));
    lay->addWidget(badge);
    return conteneur;
}

QWidget *badgeStatutCmd(const QString &t)
{
    if (t == "Livrée")      return badgeCmd(t, "#E4EFEA", "#13878A");
    if (t == "En cours")    return badgeCmd(t, "#E4EFEA", "#1DA19F");
    if (t == "Préparation") return badgeCmd(t, "#FBEADB", "#E2712B");
    if (t == "Annulée")     return badgeCmd(t, "#F6E1DA", "#B4432F");
    return badgeCmd(t, "#E4EFEA", "#1DA19F");
}

QWidget *badgePaiementCmd(const QString &t)
{
    if (t == "Payé")       return badgeCmd(t, "#E2EEE4", "#13878A");
    if (t == "En attente") return badgeCmd(t, "#F6EACB", "#C2861E");
    if (t == "Remboursé")  return badgeCmd(t, "#E4EFEA", "#1DA19F");
    if (t == "À crédit")   return badgeCmd(t, "#E4EFEA", "#1DA19F");
    return badgeCmd(t, "#E4EFEA", "#1DA19F");
}

QWidget *badgeLivraisonCmd(const QString &t)
{
    if (t == "Livrée")    return badgeCmd(t, "#E4EFEA", "#13878A");
    if (t == "En cours")  return badgeCmd(t, "#E4EFEA", "#1DA19F");
    if (t == "Planifiée") return badgeCmd(t, "#E4EFEA", "#1DA19F");
    if (t == "Retardée")  return badgeCmd(t, "#F6EACB", "#C2861E");
    if (t == "Annulée")   return badgeCmd(t, "#F6E1DA", "#B4432F");
    return badgeCmd(t.isEmpty() ? QStringLiteral("—") : t, "#E4EFEA", "#1DA19F");
}

// Calendrier du filtre de date : s'ouvre sur le mois en cours quand aucune date n'est choisie
class OuvertureCalendrier : public QObject
{
public:
    explicit OuvertureCalendrier(QDateEdit *date) : QObject(date), m_date(date) {}
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (event->type() == QEvent::Show && m_date->date() == m_date->minimumDate())
            if (auto *cal = qobject_cast<QCalendarWidget *>(obj))
                cal->setCurrentPage(QDate::currentDate().year(), QDate::currentDate().month());
        return QObject::eventFilter(obj, event);
    }
private:
    QDateEdit *m_date;
};

// Icône « étiquette » des lignes du tableau et du menu
QIcon iconeEtiquette()
{
    return QIcon(QStringLiteral(":/icons/e_tag_teal.png"));
}

// Icône du module recolorée (pastilles des notifications)
QPixmap iconeTeinte(const QString &chemin, const QColor &couleur, int taille)
{
    QPixmap pix = QIcon(chemin).pixmap(taille, taille);
    QPainter p(&pix);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(pix.rect(), couleur);
    p.end();
    return pix;
}

// Texte précédé d'une icône du module (QLabel en texte riche)
QString texteIcone(const QString &icone, const QString &texte, int taille = 15)
{
    return QString("<img src=\"%1\" width=\"%2\" height=\"%2\" align=\"middle\">&nbsp;&nbsp;%3")
        .arg(icone).arg(taille).arg(texte.toHtmlEscaped());
}

// Ce qui change entre deux versions d'une commande (pour l'e-mail au client)
QStringList changementsCommande(const Commande &avant, const Commande &apres)
{
    const QLocale fr(QLocale::French);
    auto date = [](const QDate &d) { return d.isValid() ? d.toString("dd/MM/yyyy") : QString("—"); };
    auto texte = [](const QString &t) { return t.trimmed().isEmpty() ? QString("—") : t.trimmed(); };
    QStringList ch;
    auto comparer = [&ch](const QString &quoi, const QString &a, const QString &b) {
        if (a != b) ch << QString("%1 : %2 → %3").arg(quoi, a, b);
    };

    comparer("Statut de la commande", texte(avant.getStatut()), texte(apres.getStatut()));
    comparer("Paiement", texte(avant.getPaiement()), texte(apres.getPaiement()));

    // produits : ajoutés, retirés, quantité ou composition changée
    for (const LigneCommande &n : apres.getLignes()) {
        const LigneCommande *a = nullptr;
        for (const LigneCommande &l : avant.getLignes())
            if (l.idProduit == n.idProduit) a = &l;
        if (!a) ch << QString("Produit ajouté : %1 × %2 paquet(s)").arg(n.nom).arg(n.quantite);
        else if (a->quantite != n.quantite)
            ch << QString("%1 : %2 → %3 paquet(s)").arg(n.nom).arg(a->quantite).arg(n.quantite);
        else if (qAbs(a->prix - n.prix) > 0.0005)
            ch << QString("%1 : composition du paquet modifiée").arg(n.nom);
    }
    for (const LigneCommande &a : avant.getLignes()) {
        bool garde = false;
        for (const LigneCommande &n : apres.getLignes())
            if (n.idProduit == a.idProduit) garde = true;
        if (!garde) ch << QString("Produit retiré : %1").arg(a.nom);
    }
    if (qAbs(avant.getTotal() - apres.getTotal()) > 0.0005)
        ch << QString("Total : %1 DT → %2 DT").arg(fr.toString(avant.getTotal(), 'f', 3),
                                                   fr.toString(apres.getTotal(), 'f', 3));

    comparer("Date de livraison", date(avant.getDateLivraison()), date(apres.getDateLivraison()));
    comparer("Livreur", texte(avant.getLivreur()), texte(apres.getLivreur()));
    comparer("Adresse de livraison", texte(avant.getAdresse()), texte(apres.getAdresse()));
    comparer("Statut de la livraison", texte(avant.getStatutLivraison()), texte(apres.getStatutLivraison()));
    return ch;
}

QString pourcentCmd(int partie, int total)
{
    if (total <= 0) return QStringLiteral("—");
    return QString("%1 % du total").arg(qRound(100.0 * partie / total));
}

// IMAGE peut contenir un chemin complet ou juste un nom de fichier des ressources ("tile_robe.png")
QString cheminImageCmd(const QString &image)
{
    if (image.isEmpty() || QFile::exists(image))
        return image;
    const QString ressource = ":/icons/" + image;
    return QFile::exists(ressource) ? ressource : image;
}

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

// "XS 5 · S 10 · M 5" pour le détail d'une commande
QString compositionLisible(const QMap<QString, int> &compo)
{
    QStringList parties;
    for (const QString &t : Produit::TAILLES)
        if (compo.value(t) > 0)
            parties << QString("%1 %2").arg(t).arg(compo.value(t));
    return parties.isEmpty() ? QStringLiteral("—") : parties.join("  ·  ");
}

// Styles ajoutés au formulaire (lignes de produits avec composition du paquet)
const char *STYLE_LIGNES_CMD = R"(
QFrame[class="ligneCmd"]{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:14px;}
QFrame[class="ligneCmd"]:hover{border:1px solid #DCD2C1;}
QFrame[class="compoCmd"]{background:#FAF6EF;border:none;border-radius:10px;}
QLabel[class="compoTitreCmd"]{color:#13878A;font-size:11px;font-weight:bold;}
QLabel[class="tailleCmd"]{color:#5AA29B;font-size:10px;font-weight:bold;}
QFrame[class="compoCmd"] QSpinBox{background:white;border:1px solid #EAE2D5;border-radius:8px;padding:2px 4px;font-size:12px;}
QLabel[class="piecesCmd"]{color:#4B6461;font-size:11px;}
QLabel[class="etatStandardCmd"]{background:#F3EDE3;color:#13878A;border-radius:9px;padding:0 8px;font-size:10px;font-weight:bold;}
QLabel[class="etatPersoCmd"]{background:#FBEADB;color:#E2712B;border-radius:9px;padding:0 8px;font-size:10px;font-weight:bold;}
QToolButton[class="reinitCmd"]{background:transparent;color:#13878A;border:1px solid #DCD2C1;border-radius:8px;font-size:11px;font-weight:bold;padding:0 8px;}
QToolButton[class="reinitCmd"]:hover{background:#F3EDE3;}
QToolButton[class="reinitCmd"]:disabled{color:#C4ECE2;border-color:#EAE2D5;}
)";

// Fenêtre « détail d'une commande »
const char *STYLE_DETAIL_CMD = R"(
QDialog{background:#FAF6EF;font-family:'DS Manrope';color:#16363A;}
QFrame#enteteDetail{background:#0F6F74;border:none;}
QLabel#titreDetail{color:white;font-size:20px;font-weight:bold;}
QLabel#sousTitreDetail{color:rgba(255,255,255,0.85);font-size:12px;}
QFrame[class="carteDetail"]{background:white;border:1px solid #EAE2D5;border-radius:14px;}
QLabel[class="sectionDetail"]{color:#13878A;font-size:13px;font-weight:bold;}
QLabel[class="cleDetail"]{color:#5AA29B;font-size:11px;font-weight:bold;}
QLabel[class="valeurDetail"]{color:#16363A;font-size:12px;}
QLabel[class="nomProduitDetail"]{color:#16363A;font-size:13px;font-weight:bold;}
QLabel[class="compoDetail"]{color:#4B6461;font-size:11px;}
QLabel[class="totalDetail"]{color:#13878A;font-size:13px;font-weight:bold;}
QLabel#grandTotalDetail{color:#13878A;font-family:'DS Playfair'; font-size:24px;font-weight:bold;}
QPushButton{background:#13878A;color:white;border:none;border-radius:10px;font-weight:bold;padding:9px 26px;}
QPushButton#modifierDetail{background:white;color:#13878A;border:1px solid #DCD2C1;}
QPushButton#annulerDetail{background:white;color:#B4432F;border:1px solid #F6E1DA;}
QPushButton#annulerDetail:hover{background:#F6E1DA;}
QLabel#verrouDetail{background:#F3EDE3;color:#4B6461;border-radius:10px;padding:8px 14px;font-size:12px;font-weight:bold;}
QScrollArea,QWidget#listeDetail{background:transparent;border:none;}
)";

} // namespace

namespace {
// Carte de statistiques cliquable (main au survol, info-bulle, action au clic gauche)
class FiltreCarteCmd : public QObject
{
public:
    FiltreCarteCmd(QWidget *carte, const QString &aide, std::function<void()> action)
        : QObject(carte), m_action(std::move(action))
    {
        carte->setCursor(Qt::PointingHandCursor);
        carte->setToolTip(aide);
        carte->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *objet, QEvent *e) override
    {
        if (e->type() == QEvent::MouseButtonPress && static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton)
            return true;
        if (e->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton
            && static_cast<QWidget *>(objet)->rect().contains(static_cast<QMouseEvent *>(e)->position().toPoint())) {
            m_action();
            return true;
        }
        return QObject::eventFilter(objet, e);
    }

private:
    std::function<void()> m_action;
};
} // namespace

void MainWindow::initialiserModuleCommandes()
{
    Commande::preparerBase();                  // colonne CONTENIR.COMPOSITION (paquet personnalisé)
    ServeurSuivi::instance().demarrer();       // nouveaux métiers : page de suivi ouverte par le QR code
    // le client agit depuis la page de suivi -> la boutique est prévenue (cloche + Windows + son)
    //   « bon »       : l'entreprise cliente a téléversé le cachet + la signature du bon de commande
    //   « reception » : le client a confirmé la réception (+ SMS de remerciement)
    ServeurSuivi::instance().setSurEvenement([this](const QString &id, const QString &evenement) {
        if (id.startsWith("DV-")) {               // devis confirmé / refusé par le client (module Produits)
            reponseDevisRecue(id, evenement);
            return;
        }
#ifdef AVEC_FOURNISSEUR
        if (id.startsWith("DA-")) {               // demande d'achat acceptée / refusée par le fournisseur
            if (m_fournisseurs) m_fournisseurs->reponseAchatRecue(id, evenement);
            QApplication::alert(this);
            return;
        }
#endif
        Commande c;
        const bool trouvee = c.chercher(id);
        const bool bon = evenement == "bon";
        if (m_centreNotifs) {
            NotificationApp n;
            n.cle = (bon ? "cmd-bon-signe-" : "cmd-recue-") + id;
            n.categorie = bon ? "commande" : "livraison";
            const bool parLivreur = evenement == "livreur";
            n.titre = (bon ? "Bon de commande signé : " : parLivreur ? "Livrée et signée : " : "Réception confirmée : ") + id;
            const QString montant = QLocale(QLocale::French).toString(totalTtcCmd(c), 'f', 3);
            if (bon)
                n.message = trouvee ? QString("%1 a téléversé son cachet et sa signature · commande confirmée (%2 DT)")
                                          .arg(c.getClient(), montant)
                                    : QString("Le client a signé le bon de commande");
            else if (parLivreur && trouvee) {
                // livré par le livreur : reçu par qui, et l'argent est-il encaissé ?
                const QString mode = modePaiementCommande(id);
                const QString paiement = c.getPaiement() == "Payé"
                                             ? QString("PAYÉE %1 DT%2").arg(montant, mode.isEmpty() ? QString() : " · " + mode)
                                         : c.getPaiement() == "À crédit"
                                             ? QString("à crédit : %1 DT ajoutés à son crédit").arg(montant)
                                             : QString("NON PAYÉE : %1 DT à encaisser").arg(montant);
                n.message = QString("%1 a reçu et signé sa commande · %2").arg(c.getClient(), paiement);
            } else
                n.message = trouvee ? QString("%1 a signé sur son téléphone · commande livrée (%2 DT)").arg(c.getClient(), montant)
                                    : QString("Le client a signé à la livraison");
            n.module = "commandes";
            n.cible = id;
            n.date = QDateTime::currentDateTime();
            m_centreNotifs->ajouter(n);        // cloche + notification Windows
        }
        if (!bon && trouvee && m_sms) m_sms->envoyer(c, "Livrée");   // métier 6 : SMS « commande livrée, merci »
        if (!bon && trouvee) envoyerFacture(id, true);   // facture signée : envoyée au client (module Produits)
        Sons::jouer(Sons::Commande);   // la guirlande est réservée à l'ajout d'une commande
        if (moduleActif(m_pageCommandes)) afficherCommandes();
        if (m_modeLivraisons) afficherLivraisons();
        QApplication::alert(this);             // la barre des tâches clignote
    });
    m_pageCommandes = ui->pageCommandes;
    ui->formCommande->hide();                  // la liste est affichée au départ

    // Les styles [class="stat"], [class="panel"]... dépendent d'une propriété dynamique
    // posée par setupUi() après le premier polish : on réapplique le style de la page.
    const auto widgets = ui->zoneCommandes->findChildren<QWidget *>();
    for (QWidget *w : widgets) {
        w->style()->unpolish(w);
        w->style()->polish(w);
    }
    // Icônes posées par-dessus les cartes : transparentes à la souris
    for (QLabel *l : ui->zoneCommandes->findChildren<QLabel *>())
        if (l->objectName().startsWith("icon"))
            l->setAttribute(Qt::WA_TransparentForMouseEvents);

    // Graphique « Répartition des commandes » : il prend la place de l'image du .ui
    m_chartCmd = new CommandeChart(ui->pie->parentWidget());
    m_chartCmd->setGeometry(ui->pie->geometry().adjusted(-4, -4, 4, 4));
    ui->pie->hide();
    ui->pieCenter->hide();
    m_chartCmd->show();
    m_chartCmd->setToolTip("Cliquez pour voir les statistiques");
    m_chartCmd->setClic([this] { afficherStatistiquesCmd(); });

    configurerTableauCommandes();
    ui->ordersTable->setContextMenuPolicy(Qt::CustomContextMenu);   // clic droit : actions de la commande
    connect(ui->ordersTable, &QWidget::customContextMenuRequested, this, &MainWindow::menuCommande);

    // recherche + filtres du tableau
    connect(ui->filterSearchCmd, &QLineEdit::textChanged, this, [this] { filtrerCommandes(); });
    connect(ui->filterStatus, &QComboBox::currentIndexChanged, this, [this] { filtrerCommandes(); });
    connect(ui->filterClient, &QComboBox::currentIndexChanged, this, [this] { filtrerCommandes(); });

    // ---- barre de filtres : même style que le formulaire ----
    const QString styleFiltres = QStringLiteral(
        "QLineEdit,QComboBox,QDateEdit{background:white;border:1px solid #EAE2D5;border-radius:10px;"
        "padding:0 12px;color:#16363A;font-size:12px;}"
        "QLineEdit:hover,QComboBox:hover,QDateEdit:hover{border-color:#DCD2C1;}"
        "QLineEdit:focus,QComboBox:focus,QDateEdit:focus{border:1.5px solid #13878A;}"
        "QComboBox::drop-down,QDateEdit::drop-down{subcontrol-origin:padding;subcontrol-position:center right;"
        "width:30px;border:none;}"
        "QComboBox::down-arrow,QDateEdit::down-arrow{image:url(:/images/ic_chev_down.png);width:12px;height:12px;"
        "margin-right:10px;}"
        "QComboBox QAbstractItemView{background:white;border:1px solid #EAE2D5;padding:4px;outline:0;color:#16363A;"
        "selection-background-color:#F3EDE3;selection-color:#13878A;}");
    for (QWidget *w : std::initializer_list<QWidget *>{ui->filterSearchCmd, ui->filterStatus, ui->filterClient,
                                                       ui->filterDateCmd})
        w->setStyleSheet(styleFiltres);
    ui->filterSearchCmd->setPlaceholderText("Rechercher une commande, un client, un livreur...");
    ui->filterSearchCmd->addAction(QIcon(":/images/ic_search_grey.png"), QLineEdit::LeadingPosition);
    ui->filterSearchCmd->setClearButtonEnabled(true);

    // statuts : une pastille de couleur (mêmes couleurs que les badges du tableau)
    auto pastille = [](const QColor &c) {
        QPixmap pix(12, 12);
        pix.fill(Qt::transparent);
        QPainter p(&pix);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawEllipse(1, 1, 10, 10);
        return QIcon(pix);
    };
    const QHash<QString, QColor> couleursStatut = {{"Livrée", QColor("#3F7A58")}, {"En cours", QColor("#1DA19F")},
                                                   {"Préparation", QColor("#E2712B")}, {"Annulée", QColor("#B4432F")}};
    for (int i = 1; i < ui->filterStatus->count(); ++i)
        if (couleursStatut.contains(ui->filterStatus->itemText(i)))
            ui->filterStatus->setItemIcon(i, pastille(couleursStatut.value(ui->filterStatus->itemText(i))));
    ui->filterClient->setToolTip("Commandes d'un seul client");

    // date : « Toutes les dates » ou « Depuis le ... » (calendrier)
    QDateEdit *dateFiltre = ui->filterDateCmd;
    dateFiltre->setCalendarPopup(true);
    dateFiltre->setMinimumDate(QDate(2000, 1, 1));
    dateFiltre->setSpecialValueText("Toutes les dates");
    dateFiltre->setDisplayFormat("'Depuis le' dd/MM/yyyy");
    dateFiltre->setDate(dateFiltre->minimumDate());
    dateFiltre->setToolTip("Afficher les commandes passées à partir de cette date");
    dateFiltre->calendarWidget()->setGridVisible(false);
    dateFiltre->calendarWidget()->installEventFilter(new OuvertureCalendrier(dateFiltre));
    auto *effacerDate = new QToolButton(dateFiltre);
    effacerDate->setText(QStringLiteral("×"));
    effacerDate->setToolTip("Toutes les dates");
    effacerDate->setCursor(Qt::PointingHandCursor);
    effacerDate->setStyleSheet("QToolButton{background:transparent;border:none;color:#5AA29B;font-size:15px;font-weight:bold;}"
                               "QToolButton:hover{color:#B4432F;}");
    effacerDate->setGeometry(dateFiltre->width() - 56, (dateFiltre->height() - 22) / 2, 22, 22);
    effacerDate->hide();
    connect(effacerDate, &QToolButton::clicked, this, [dateFiltre] { dateFiltre->setDate(dateFiltre->minimumDate()); });
    connect(dateFiltre, &QDateEdit::dateChanged, this, [this, dateFiltre, effacerDate](const QDate &d) {
        effacerDate->setVisible(d > dateFiltre->minimumDate());
        filtrerCommandes();
    });

    // La recherche du haut pilote la recherche des commandes quand le module est affiché
    connect(ui->topSearch, &QLineEdit::textChanged, this, [this](const QString &texte) {
        if (moduleActif(m_pageCommandes))
            ui->filterSearchCmd->setText(texte);
    });

    // Formulaire
    ui->formCommande->setStyleSheet(ui->formCommande->styleSheet() + STYLE_LIGNES_CMD);
    ui->dateCommandeCmd->setCalendarPopup(true);
    ui->dateLivraisonCmd->setCalendarPopup(true);
    ui->comboClientCmd->setPlaceholderText("Choisir un client...");
    ui->comboLivreurCmd->setPlaceholderText("Choisir un livreur...");

    // Livreur automatique : dès que l'adresse ou la date de livraison change, on choisit le livreur
    // de la même ville (sinon de la même région), le moins chargé ce jour-là (Commande::livreurAutomatique).
    // Si l'utilisateur choisit lui-même un livreur dans la liste, on ne le change plus.
    auto proposerLivreur = [this]() {
        if (m_modificationCmd || ui->comboLivreurCmd->property("choixManuel").toBool())
            return;
        const QString adresse = ui->lineAdresseCmd->text().trimmed();
        if (adresse.isEmpty())
            return;
        const LivreurPropose p = Commande::livreurAutomatique(adresse, ui->dateLivraisonCmd->date());
        const int index = ui->comboLivreurCmd->findData(p.id);
        if (p.id <= 0 || index < 0)
            return;
        ui->comboLivreurCmd->setCurrentIndex(index);
        ui->comboLivreurCmd->setToolTip("Choisi automatiquement : " + p.raison);
    };
    connect(ui->lineAdresseCmd, &QLineEdit::textChanged, this, proposerLivreur);
    connect(ui->dateLivraisonCmd, &QDateEdit::dateChanged, this, proposerLivreur);
    connect(ui->comboLivreurCmd, qOverload<int>(&QComboBox::activated), this, [this](int) {
        ui->comboLivreurCmd->setProperty("choixManuel", true);   // choix de l'utilisateur : on le garde
        ui->comboLivreurCmd->setToolTip("Livreur choisi à la main");
    });

    for (QPushButton *b : {ui->btnAjouterProduitCmd, ui->btnAnnulerCmd, ui->btnEnregistrerCmd})
        b->setCursor(Qt::PointingHandCursor);
    ui->labelColQuantiteCmd->setText("PAQUETS");
    ui->labelPaiementCmd->setText(texteIcone(":/icons/c_card.png", "Paiement", 14));

    // Œil : masquer / afficher les commandes terminées (livrées ou annulées)
    m_btnMasquerTermineesCmd = new QToolButton(ui->ordersPanel);
    m_btnMasquerTermineesCmd->setCheckable(true);
    m_btnMasquerTermineesCmd->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_btnMasquerTermineesCmd->setIconSize(QSize(18, 18));
    m_btnMasquerTermineesCmd->setCursor(Qt::PointingHandCursor);
    m_btnMasquerTermineesCmd->setGeometry(ui->ordersPanel->width() - 12 - 190, 9, 190, 30);
    m_btnMasquerTermineesCmd->setStyleSheet(
        "QToolButton{background:transparent;border:1px solid #EAE2D5;border-radius:8px;color:#13878A;"
        "font-size:12px;font-weight:600;padding:0 8px;}"
        "QToolButton:hover{background:#F3EDE3;}QToolButton:checked{background:#F3EDE3;}");
    auto majOeil = [this] {
        const bool masque = m_btnMasquerTermineesCmd->isChecked();
        m_btnMasquerTermineesCmd->setIcon(QIcon(masque ? ":/icons/c_eye_off.png" : ":/icons/c_eye_open.png"));
        m_btnMasquerTermineesCmd->setText(masque ? "Terminées masquées" : "Masquer les terminées");
        m_btnMasquerTermineesCmd->setToolTip(masque ? "Afficher à nouveau les commandes livrées / annulées"
                                                    : "Cacher les commandes livrées / annulées");
    };
    majOeil();
    connect(m_btnMasquerTermineesCmd, &QToolButton::toggled, this, [this, majOeil] { majOeil(); filtrerCommandes(); });
    m_btnMasquerTermineesCmd->show();

    // Corbeille : commandes supprimées (restaurer / supprimer définitivement), à gauche de l'œil
    m_btnCorbeilleCmd = new QToolButton(ui->ordersPanel);
    m_btnCorbeilleCmd->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_btnCorbeilleCmd->setIcon(DevisUi::iconeQt("historique", "#13878A"));
    m_btnCorbeilleCmd->setIconSize(QSize(16, 16));
    m_btnCorbeilleCmd->setCursor(Qt::PointingHandCursor);
    m_btnCorbeilleCmd->setToolTip("Historique : ventes terminées (facture faite) et commandes supprimées");
    m_btnCorbeilleCmd->setStyleSheet(m_btnMasquerTermineesCmd->styleSheet());
    m_btnCorbeilleCmd->setGeometry(m_btnMasquerTermineesCmd->x() - 8 - 140, 9, 140, 30);
    connect(m_btnCorbeilleCmd, &QToolButton::clicked, this, [this] { afficherCorbeilleCmd(true); });
    majBoutonCorbeilleCmd();
    m_btnCorbeilleCmd->show();

    // Cloche : notifications de toute l'application (commandes, clients, produits, stock, fournisseurs,
    // équipements, ventes). Relues toutes les 20 secondes et après chaque opération.
    m_centreNotifs = new CentreNotifications(this);
    connect(m_centreNotifs, &CentreNotifications::changee, this, [this] { majBadgeNotifs(); });
    connect(m_centreNotifs, &CentreNotifications::nouvelles, this, [this](const QList<NotificationApp> &n) {
        if (!n.isEmpty()) Sons::jouer(Sons::Notification);   // nouvelle notification : petit son (module Paramètres)
        notifierWindows(n);
    });
    ui->btnNotifications->setCursor(Qt::PointingHandCursor);
    ui->badgeNotif->setAttribute(Qt::WA_TransparentForMouseEvents);
    connect(ui->btnNotifications, &QPushButton::clicked, this, [this] { afficherNotificationsCmd(); });
    // v46 : relecture toutes les 60 s (avant : 20 s), regroupée et sautée quand l'appli n'est pas devant
    auto *minuterie = new QTimer(this);
    connect(minuterie, &QTimer::timeout, this, [this] { actualiserNotificationsCmd(); });
    minuterie->start(60 * 1000);
    m_attenteNotifs = new QTimer(this);
    m_attenteNotifs->setSingleShot(true);
    connect(m_attenteNotifs, &QTimer::timeout, this, [this] { verifierNotificationsMaintenant(); });
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState etat) {
        if (etat == Qt::ApplicationActive && m_notifsEnRetard) actualiserNotificationsCmd();
    });
    majBadgeNotifs();
    QTimer::singleShot(1500, this, [this] { actualiserNotificationsCmd(); });   // après la création de l'icône Windows

    // Statut de la commande <-> statut de la livraison : toujours synchronisés
    if (ui->comboStatutLivraisonCmd->findText("Annulée") < 0)
        ui->comboStatutLivraisonCmd->addItem("Annulée");
    ui->comboStatutCmd->setToolTip("Synchronisé avec le statut de la livraison");
    ui->comboStatutLivraisonCmd->setToolTip("Synchronisé avec le statut de la commande");
    connect(ui->comboStatutCmd, &QComboBox::currentTextChanged, this, [this] { synchroniserStatutsCmd(false); });
    connect(ui->comboStatutLivraisonCmd, &QComboBox::currentTextChanged, this, [this] { synchroniserStatutsCmd(true); });

    // ---- nouveaux métiers : paiement à crédit, remise de fidélité (pied du formulaire) ----
    if (ui->comboPaiementCmd->findText("À crédit") < 0)
        ui->comboPaiementCmd->addItem("À crédit");
    ui->comboPaiementCmd->setToolTip("« À crédit » : le montant s'ajoute au crédit du client, dans la limite de son plafond");
    m_infoClientCmd = new QLabel(ui->piedFormCmd);
    m_infoClientCmd->setTextFormat(Qt::RichText);
    m_infoClientCmd->setWordWrap(true);
    m_infoClientCmd->setStyleSheet("color:#16363A;font-family:'DS Manrope';font-size:12px;");
    connect(ui->comboPaiementCmd, &QComboBox::currentTextChanged, this, [this] { recalculerTotalCommande(); });

    // ---- les 4 cartes du haut sont cliquables : elles filtrent le tableau par statut ----
    const QList<QPair<QFrame *, QString>> cartes = {
        {ui->statTotal, QString()}, {ui->statPrep, "Préparation"}, {ui->statLiv, "En cours"}, {ui->statDone, "Livrée"}};
    for (const auto &carte : cartes) {
        const QString statut = carte.second;
        new FiltreCarteCmd(carte.first,
                           statut.isEmpty() ? QString("Afficher toutes les commandes")
                                            : QString("Afficher seulement les commandes « %1 »").arg(statut),
                           [this, statut] {
                               fermerFormulaireCommande();
                               if (statut == "Livrée" && m_btnMasquerTermineesCmd
                                   && m_btnMasquerTermineesCmd->isChecked())
                                   m_btnMasquerTermineesCmd->click();   // les livrées doivent être visibles
                               const int i = statut.isEmpty() ? 0 : ui->filterStatus->findText(statut);
                               ui->filterStatus->setCurrentIndex(qMax(0, i));   // -> filtrerCommandes()
                               filtrerCommandes();
                           });
    }

    // ---- « Commandes récentes » : un clic sur une commande ouvre son détail ----
    for (QLabel *recente : {ui->recent0, ui->recent1, ui->recent2, ui->recent3, ui->recent4}) {
        new FiltreCarteCmd(recente, "Voir le détail de cette commande", [this, recente] {
            const QString id = recente->property("idCommande").toString();
            if (!id.isEmpty()) voirCommande(id);
        });
    }
    // « Voir tout → » : enlève les filtres et remonte en haut du tableau
    new FiltreCarteCmd(ui->viewAll, "Afficher toutes les commandes", [this] {
        fermerFormulaireCommande();
        if (m_btnMasquerTermineesCmd && m_btnMasquerTermineesCmd->isChecked()) m_btnMasquerTermineesCmd->click();
        ui->filterSearchCmd->clear();
        ui->filterStatus->setCurrentIndex(0);
        ui->filterClient->setCurrentIndex(0);
        filtrerCommandes();
        ui->ordersTable->scrollToTop();
    });

    initialiserMetiersCmd();                   // voix, OCR, étiquette, e-mail, notifications Windows
    initialiserVentes();                       // onglets Commandes | Ventes (devis -> facture, module Produits)
}

// =============================================================================
//  MÉTIERS AVANCÉS dans la fenêtre principale (classes : commande.h)
// =============================================================================

// -----------------------------------------------------------------------------
//  Bouton « Dicter » en note vocale : pilule de verre ; pendant l'écoute elle s'allonge,
//  un point rouge bat, des ondes bougent et un chrono tourne ; à la fin « ✓ Reçu · 0:04 ».
//  Le widget est large (LARGEUR_VOIX) mais seule la pilule dessinée (à droite) se clique.
// -----------------------------------------------------------------------------
namespace {
const int LARGEUR_VOIX = 230, LARGEUR_VOIX_REPOS = 120;

class BoutonVoix : public QPushButton
{
public:
    explicit BoutonVoix(QWidget *parent) : QPushButton(parent)
    {
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_TranslucentBackground);
        m_anim = new QVariantAnimation(this);
        m_anim->setEasingCurve(QEasingCurve::OutBack);
        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_ouvert = v.toDouble(); update(); });
        m_tic.setInterval(33);
        connect(&m_tic, &QTimer::timeout, this, [this] { update(); });
    }
    void ecoute()   // le micro s'ouvre
    {
        m_etat = Ecoute;
        m_chrono.start();
        m_tic.start();
        ouvrir(1.0, 520);
    }
    void fini(bool recu)   // texte reconnu (true) ou erreur (false)
    {
        const int sec = m_etat == Ecoute ? int(m_chrono.elapsed() / 1000) : 0;
        m_duree = QString("%1:%2").arg(sec / 60).arg(sec % 60, 2, 10, QChar('0'));
        if (!recu) { m_etat = Repos; m_tic.stop(); ouvrir(0.0, 380); return; }
        m_etat = Recu;
        ouvrir(0.55, 420);
        QTimer::singleShot(1800, this, [this] {
            if (m_etat != Recu) return;
            m_etat = Repos;
            m_tic.stop();
            ouvrir(0.0, 420);
        });
    }
protected:
    bool hitButton(const QPoint &pos) const override { return pilule().contains(pos); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = pilule();
        const double ray = r.height() / 2;
        const double t = m_chrono.isValid() ? m_chrono.elapsed() / 1000.0 : 0;
        const bool survol = underMouse() && m_etat == Repos;
        // verre : clair sur le bandeau pétrole au repos, fumé et teinté de rouge pendant l'écoute
        const double k = m_etat == Repos ? qBound(0.0, m_ouvert, 1.0) : 1.0;
        QLinearGradient verre(r.topLeft(), r.bottomLeft());
        if (m_etat == Recu) {
            verre.setColorAt(0, QColor(29, 161, 159, 235));
            verre.setColorAt(1, QColor(15, 111, 116, 235));
        } else {
            // blanc translucide au repos -> pétrole profond (couleur de l'application) en écoute
            auto vers = [k](double a, double b) { return a + (b - a) * k; };
            verre.setColorAt(0, QColor::fromRgbF(vers(1, 0.06), vers(1, 0.36), vers(1, 0.38), survol ? 0.30 : vers(0.18, 0.92)));
            verre.setColorAt(1, QColor::fromRgbF(vers(1, 0.03), vers(1, 0.22), vers(1, 0.24), survol ? 0.24 : vers(0.12, 0.95)));
        }
        if (m_etat == Ecoute) {   // halo rouge qui respire
            const double pulse = 0.5 + 0.5 * std::sin(t * 4);
            for (int i = 4; i >= 1; --i) {
                p.setPen(QPen(QColor(245, 154, 91, int(22 * pulse)), i * 2.0));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(r, ray, ray);
            }
        }
        p.setPen(QPen(m_etat == Ecoute ? QColor(245, 154, 91, 170) : QColor(255, 255, 255, 128), 1));
        p.setBrush(verre);
        p.drawRoundedRect(r, ray, ray);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 34));   // reflet
        p.drawRoundedRect(QRectF(r.left() + 10, r.top() + 3, r.width() - 20, r.height() * 0.36), ray * 0.5, ray * 0.5);

        QFont f = font();
        f.setPixelSize(12);
        f.setBold(true);
        p.setFont(f);
        if (m_etat == Repos) {
            // micro + « Dicter »
            const QPointF c(r.left() + 22, r.center().y());
            p.setPen(Qt::NoPen);
            p.setBrush(Qt::white);
            p.drawRoundedRect(QRectF(c.x() - 4, c.y() - 9, 8, 12), 4, 4);
            p.setPen(QPen(Qt::white, 1.6, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            p.drawArc(QRectF(c.x() - 7, c.y() - 7, 14, 12), 200 * 16, 140 * 16);
            p.drawLine(c + QPointF(0, 5), c + QPointF(0, 9));
            p.setPen(Qt::white);
            p.drawText(r.adjusted(36, 0, -10, 0), Qt::AlignVCenter | Qt::AlignLeft, QString::fromUtf8("Dicter"));
            return;
        }
        if (m_etat == Recu) {
            p.setPen(QPen(Qt::white, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const QPointF c(r.left() + 20, r.center().y());
            QPainterPath coche;
            coche.moveTo(c + QPointF(-5, 0));
            coche.lineTo(c + QPointF(-1, 4));
            coche.lineTo(c + QPointF(6, -4));
            p.drawPath(coche);
            p.setPen(Qt::white);
            p.drawText(r.adjusted(32, 0, -8, 0), Qt::AlignVCenter | Qt::AlignLeft, QString::fromUtf8("Reçu · %1").arg(m_duree));
            return;
        }
        // écoute : point rouge qui bat, ondes, chrono
        const double pulse = 0.5 + 0.5 * std::sin(t * 6);
        const QPointF point(r.left() + 18, r.center().y());
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(226, 113, 43, int(80 * pulse)));
        p.drawEllipse(point, 8, 8);
        p.setBrush(QColor("#F59A5B"));
        p.drawEllipse(point, 4.5, 4.5);
        const QRectF zone(r.left() + 34, r.top() + 6, r.width() - 34 - 50, r.height() - 12);
        if (zone.width() > 20) {
            const int n = int(zone.width() / 5);
            for (int i = 0; i < n; ++i) {
                const double x = zone.left() + i * 5 + 2;
                const double milieu = 1 - std::abs((i - n / 2.0) / (n / 2.0));   // plus haut au centre
                const double a = 0.25 + 0.75 * std::abs(std::sin(t * 7.3 + i * 0.9) * std::sin(t * 3.1 + i * 0.37));
                const double h = qMax(2.0, zone.height() * a * (0.35 + 0.65 * milieu));
                // centre orange de l'atelier, bords menthe
                const QColor bord("#BFE3DA"), coeur("#F59A5B");
                QColor c = QColor::fromRgbF(bord.redF() + (coeur.redF() - bord.redF()) * milieu,
                                            bord.greenF() + (coeur.greenF() - bord.greenF()) * milieu,
                                            bord.blueF() + (coeur.blueF() - bord.blueF()) * milieu, 0.6 + 0.4 * milieu);
                p.setPen(QPen(c, 2.4, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(QPointF(x, zone.center().y() - h / 2), QPointF(x, zone.center().y() + h / 2));
            }
        }
        const int sec = int(t);
        p.setPen(QColor("#FFFDF8"));
        p.drawText(QRectF(r.right() - 50, r.top(), 40, r.height()), Qt::AlignVCenter | Qt::AlignRight,
                   QString("%1:%2").arg(sec / 60).arg(sec % 60, 2, 10, QChar('0')));
    }
private:
    enum Etat { Repos, Ecoute, Recu };
    QRectF pilule() const
    {
        const double l = LARGEUR_VOIX_REPOS + (width() - 4 - LARGEUR_VOIX_REPOS) * qMax(0.0, m_ouvert);
        return QRectF(width() - 2 - l, 1, l, height() - 2);
    }
    void ouvrir(double cible, int ms)
    {
        m_anim->stop();
        m_anim->setDuration(ms);
        m_anim->setStartValue(m_ouvert);
        m_anim->setEndValue(cible);
        m_anim->start();
    }
    Etat m_etat = Repos;
    double m_ouvert = 0;
    QString m_duree;
    QElapsedTimer m_chrono;
    QTimer m_tic;
    QVariantAnimation *m_anim = nullptr;
};
} // namespace

void MainWindow::initialiserMetiersCmd()
{
    // ---- Métiers 1 et 2 : boutons « Dicter » et « Lire un bon » dans l'en-tête du formulaire ----
    const QString styleEntete = QStringLiteral(
        "QPushButton{background:rgba(255,255,255,0.18);border:1px solid rgba(255,255,255,0.5);border-radius:16px;"
        "color:white;font-size:12px;font-weight:bold;}"
        "QPushButton:hover{background:rgba(255,255,255,0.30);}"
        "QPushButton:disabled{color:rgba(255,255,255,0.7);}");
    m_btnVoix = new BoutonVoix(ui->enteteFormCmd);   // note vocale (dessinée)
    m_btnVoix->setGeometry(630, 27, LARGEUR_VOIX, 34);
    m_btnVoix->setToolTip(QStringLiteral("Dicter la commande au micro, ex. : « client Amira, deux robes et un kaftan, payé »"));
    m_btnOcr = new QPushButton(QIcon(":/icons/e_camera.png"), QStringLiteral(" Lire un bon"), ui->enteteFormCmd);
    m_btnOcr->setGeometry(770, 27, 140, 34);
    m_btnOcr->setToolTip(QStringLiteral("Lire la photo d'un bon de commande (vous pouvez aussi glisser l'image sur la page)"));
    m_btnOcr->setStyleSheet(styleEntete);
    m_btnOcr->setCursor(Qt::PointingHandCursor);
    connect(m_btnVoix, &QPushButton::clicked, this, [this] { ecouterCommande(); });
    connect(m_btnOcr, &QPushButton::clicked, this, [this] { choisirImageBon(); });

    m_voix = new CommandeVocale(this);
    connect(m_voix, &CommandeVocale::texteReconnu, this, [this](const QString &texte) {
        m_btnVoix->setEnabled(true);
        static_cast<BoutonVoix *>(m_btnVoix)->fini(true);
        appliquerDictee(texte, QStringLiteral("<img src=\":/icons/e_mic.png\" width=\"14\" height=\"14\">"));
    });
    connect(m_voix, &CommandeVocale::erreur, this, [this](const QString &message) {
        m_btnVoix->setEnabled(true);
        static_cast<BoutonVoix *>(m_btnVoix)->fini(false);
        appliquerReglesFormulaireCmd();        // remet le texte d'aide de l'en-tête
        Fenetre::warning(this, QStringLiteral("Saisie vocale"), message);
    });

    m_ocr = new LecteurOCR(this);
    connect(m_ocr, &LecteurOCR::texteLu, this, [this](const QString &texte) {
        m_btnOcr->setEnabled(true);
        m_btnOcr->setText(QStringLiteral(" Lire un bon"));
        appliquerDictee(texte, QStringLiteral("<img src=\":/icons/e_camera.png\" width=\"14\" height=\"14\">"));
    });
    connect(m_ocr, &LecteurOCR::erreur, this, [this](const QString &message) {
        m_btnOcr->setEnabled(true);
        m_btnOcr->setText(QStringLiteral(" Lire un bon"));
        appliquerReglesFormulaireCmd();
        Fenetre::warning(this, QStringLiteral("Lecture du bon"), message);
    });
    setAcceptDrops(true);

    // ---- Métier 4 : notifications Windows (icône à côté de l'horloge) ----
    m_notifWindows = new NotificationsCommandes(this);

    // message de réussite : notification Windows si possible, sinon fenêtre
    auto informer = [this](const QString &titre, const QString &message) {
        if (m_notifWindows && m_notifWindows->disponible()) m_notifWindows->notifier(titre, message);
        else Fenetre::information(this, titre, message);
    };

    // ---- Métier 5 : e-mail au client ----
    m_mail = new MailLivraison(this);
    connect(m_mail, &MailLivraison::envoye, this, [informer](const QString &client, const QString &adresse) {
        informer(QStringLiteral("E-mail envoyé"),
                 QStringLiteral("%1 a été prévenu(e) par e-mail (%2).").arg(client, adresse));
    });
    connect(m_mail, &MailLivraison::erreur, this, [this](const QString &message) {
        Fenetre::warning(this, QStringLiteral("E-mail non envoyé"), message);
    });

    // ---- Métier 6 : SMS au client (Tunisie SMS) ----
    m_sms = new SmsCommande(this);
    connect(m_sms, &SmsCommande::envoye, this, [informer](const QString &client, const QString &mobile) {
        informer(QStringLiteral("SMS envoyé"),
                 QStringLiteral("%1 a été prévenu(e) par SMS (+%2).").arg(client, mobile));
    });
    connect(m_sms, &SmsCommande::erreur, this, [this](const QString &message) {
        Fenetre::warning(this, QStringLiteral("SMS non envoyé"), message);
    });

    journalEnvoi("--- demarrage : e-mail " + QString(MailLivraison::configure() ? "configure" : "NON configure")
                 + ", SMS " + QString(SmsCommande::configure() ? "configure" : "NON configure"));
}

// -----------------------------------------------------------------------------
//  Métier 1 : saisie à la voix (bouton « Dicter ») -> CommandeVocale, puis appliquerDictee()
// -----------------------------------------------------------------------------
void MainWindow::ecouterCommande()
{
    if (m_voix->enEcoute()) return;
    if (ui->formCommande->isHidden())
        ouvrirFormulaireCommande();
    if (!Commande::produitsModifiables(m_statutInitialCmd)) {
        Fenetre::information(this, "Saisie vocale", "Cette commande est expédiée : ses produits ne changent plus.");
        return;
    }
    m_btnVoix->setEnabled(false);
    static_cast<BoutonVoix *>(m_btnVoix)->ecoute();
    ui->labelSousTitreFormCmd->setText(QStringLiteral("Parlez maintenant, ex. : « client Amira, deux robes et un kaftan, payé »"));

    QStringList clients;                       // clients de la table CLIENTS (liste du formulaire)
    for (int i = 0; i < ui->comboClientCmd->count(); ++i) {
        const QString t = ui->comboClientCmd->itemText(i);
        clients << (t.contains("  (") ? t.left(t.lastIndexOf("  (")) : t);
    }
    m_voix->ecouter(clients, m_produitsCmd);
}

// -----------------------------------------------------------------------------
//  Métier 2 : lecture d'un bon de commande en image (OCR) -> LecteurOCR, puis appliquerDictee()
// -----------------------------------------------------------------------------
void MainWindow::choisirImageBon()
{
    const QString chemin = QFileDialog::getOpenFileName(this, Langue::tr(QStringLiteral("Image du bon de commande")), QString(),
                                                        QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp *.gif *.tif *.tiff)"));
    if (!chemin.isEmpty())
        lireImage(chemin);
}

void MainWindow::lireImage(const QString &chemin)
{
    if (m_ocr->enCours() || !m_btnOcr->isEnabled()) return;
    if (ui->formCommande->isHidden())
        ouvrirFormulaireCommande();
    if (!Commande::produitsModifiables(m_statutInitialCmd)) {
        Fenetre::information(this, "Lecture du bon", "Cette commande est expédiée : ses produits ne changent plus.");
        return;
    }
    m_btnOcr->setEnabled(false);
    m_btnOcr->setText(QStringLiteral(" Lecture…"));
    ui->labelSousTitreFormCmd->setText(QStringLiteral("Lecture du bon de commande en cours…"));
    m_ocr->lire(chemin);
}

// glisser l'image d'un bon sur la fenêtre, quand le module Commandes est affiché
void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (moduleActif(m_pageCommandes) && !urls.isEmpty() && LecteurOCR::estImage(urls.first().toLocalFile()))
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (urls.isEmpty() || !moduleActif(m_pageCommandes)) return;
    event->acceptProposedAction();
    const QString chemin = urls.first().toLocalFile();
    QTimer::singleShot(0, this, [this, chemin] { lireImage(chemin); });   // après la fin du glisser-déposer
}

// Texte dicté ou lu sur l'image -> client, produits, paiement du formulaire
// (le statut n'est pas pris : une nouvelle commande commence toujours en « Préparation »)
void MainWindow::appliquerDictee(const QString &texte, const QString &source)
{
    const CommandeDictee d = CommandeVocale::analyser(texte, m_produitsCmd);

    // ---- client : on le cherche dans la liste (table CLIENTS) ----
    QStringList noms;
    for (int i = 0; i < ui->comboClientCmd->count(); ++i) {
        const QString t = ui->comboClientCmd->itemText(i);
        noms << (t.contains("  (") ? t.left(t.lastIndexOf("  (")) : t);
    }
    const int indexClient = CommandeVocale::trouverClient(texte, d.client, noms);
    if (indexClient >= 0) {
        const QSignalBlocker bloc(ui->comboClientCmd);   // pas de question « client déjà connu » ici
        ui->comboClientCmd->setCurrentIndex(indexClient);
        const QString ville = m_villesClientsCmd.value(ui->comboClientCmd->itemData(indexClient).toString());
        if (!ville.isEmpty() && (ui->lineAdresseCmd->text().isEmpty() || !m_modificationCmd))
            { ui->lineAdresseCmd->setText(ville); m_gpsCmd.clear(); }
    }
    if (!d.paiement.isEmpty() && d.paiement != "Remboursé") ui->comboPaiementCmd->setCurrentText(d.paiement);

    // ---- produits : quantité limitée au stock disponible ----
    QStringList pasAssez;
    if (!d.lignes.isEmpty()) {
        for (const LigneProduitCmd &l : std::as_const(m_lignesCmd))
            delete l.cadre;
        m_lignesCmd.clear();
        for (const LigneCommande &l : d.lignes) {
            int dispo = 0;
            for (const Produit &p : std::as_const(m_produitsCmd))
                if (p.id() == l.idProduit) dispo = p.stockPaquets() + m_reserveCmd.value(p.id());
            if (dispo <= 0) {
                pasAssez << QString("%1 (rupture de stock)").arg(l.nom);
                continue;
            }
            if (l.quantite > dispo)
                pasAssez << QString("%1 (%2 demandé(s), %3 disponible(s))").arg(l.nom).arg(l.quantite).arg(dispo);
            ajouterLigneProduitCommande(l.idProduit, qMin(l.quantite, dispo));
        }
        if (m_lignesCmd.isEmpty())
            ajouterLigneProduitCommande();
        recalculerTotalCommande();
    }

    QString court = texte.simplified();               // texte long (image) : on n'affiche que le début
    if (court.size() > 60) court = court.left(60) + QStringLiteral("…");
    ui->labelSousTitreFormCmd->setText(QStringLiteral("%1 Compris : « %2 » — vérifiez puis enregistrez.").arg(source, court.toHtmlEscaped()));
    ui->labelSousTitreFormCmd->setToolTip(texte);

    if (!pasAssez.isEmpty())
        Fenetre::warning(this, QStringLiteral("Stock insuffisant"),
                             QStringLiteral("Quantité ajustée au stock disponible :\n• ") + pasAssez.join("\n• "));
    if (indexClient < 0 && !d.client.isEmpty())
        Fenetre::information(this, QStringLiteral("Client"),
                                 QStringLiteral("Le client « %1 » n'est pas dans la table CLIENTS.\n"
                                                "Choisissez-le dans la liste (ou ajoutez-le dans le module Clients).")
                                     .arg(d.client));
    else if (indexClient < 0 && d.lignes.isEmpty())
        Fenetre::information(this, QStringLiteral("Saisie"),
                                 QStringLiteral("Je n'ai reconnu ni client ni produit dans :\n« %1 »\n\n"
                                                "Essayez : « client Amira, deux robes et un kaftan, payé ».").arg(texte));
}

// -----------------------------------------------------------------------------
//  Métier 3 : étiquette d'expédition + code-barres (icône étiquette du tableau, menu clic droit,
//             bouton « Étiquette » de la fiche détail) -> classe EtiquetteCommande
// -----------------------------------------------------------------------------
void MainWindow::imprimerEtiquette(const QString &idCommande)
{
    EtiquetteCommande e(idCommande, this);
    if (!e.estValide()) {
        Fenetre::warning(this, QStringLiteral("Commande introuvable"), QStringLiteral("Cette commande n'existe plus."));
        afficherCommandes();
        return;
    }
    e.exec();
}

// -----------------------------------------------------------------------------
//  Métier 5 : le client est prévenu par e-mail (classe MailLivraison)
//             rien n'est envoyé si la modification ne change rien pour le client
// -----------------------------------------------------------------------------
// Après « Enregistrer » dans le formulaire (ajout ou modification)
void MainWindow::prevenirClient(const Commande &C, const Commande &ancienne, bool modification)
{
    const QStringList changements = modification ? changementsCommande(ancienne, C) : QStringList();
    journalEnvoi(QString("Enregistrement %1 (%2) : %3 changement(s)").arg(C.getId(), modification ? "modification" : "ajout").arg(changements.size()));
    if (modification && changements.isEmpty()) return;          // rien n'a changé : on ne dérange pas le client

    // métier 6 : SMS (court) au client
    if (C.getStatut() != "Annulée" && C.getStatut() != "Livrée")
        m_sms->envoyer(C, modification ? "modification" : "ajout");
    else if (!modification || ancienne.getStatut() != C.getStatut())
        m_sms->envoyer(C, C.getStatut());

    // e-mail détaillé : commande annulée ou déjà livrée -> rien à annoncer par e-mail
    if (C.getStatut() == "Annulée" || C.getStatut() == "Livrée")
        return;
    if (!MailLivraison::configure()) {
        Fenetre::warning(this, QStringLiteral("E-mail non envoyé"),
                             QStringLiteral("Le client %1 n'a pas été prévenu par e-mail : le compte Gmail "
                                            "d'envoi n'est pas rempli (MailLivraison::EXPEDITEUR et "
                                            "le fichier cle_mail.txt).").arg(C.getClient()));
        return;
    }
    m_mail->envoyer(C, modification, changements);
}

// Préparation <-> Planifiée, En cours <-> En cours / Retardée, Livrée <-> Livrée, Annulée <-> Annulée
void MainWindow::synchroniserStatutsCmd(bool depuisLivraison)
{
    const QSignalBlocker b1(ui->comboStatutCmd);
    const QSignalBlocker b2(ui->comboStatutLivraisonCmd);
    if (depuisLivraison) {
        const QString s = Commande::statutPour(ui->comboStatutLivraisonCmd->currentText(),
                                               ui->comboStatutCmd->currentText());
        ui->comboStatutCmd->setCurrentText(s);
    } else {
        const QString s = Commande::statutLivraisonPour(ui->comboStatutCmd->currentText(),
                                                        ui->comboStatutLivraisonCmd->currentText());
        ui->comboStatutLivraisonCmd->setCurrentText(s);
    }
    // une commande livrée a sa date de livraison au plus tard aujourd'hui
    if (ui->comboStatutCmd->currentText() == "Livrée" && ui->dateLivraisonCmd->date() > QDate::currentDate()
        && QDate::currentDate() >= ui->dateCommandeCmd->date())
        ui->dateLivraisonCmd->setDate(QDate::currentDate());

    // paiement : « Remboursé » seulement pour une commande annulée (déjà payée -> remboursée)
    const bool annulee = ui->comboStatutCmd->currentText() == "Annulée";
    if (auto *m = qobject_cast<QStandardItemModel *>(ui->comboPaiementCmd->model())) {
        const int i = ui->comboPaiementCmd->findText("Remboursé");
        if (i >= 0) m->item(i)->setEnabled(annulee);
    }
    if (annulee && ui->comboPaiementCmd->currentText() == "Payé")
        ui->comboPaiementCmd->setCurrentText("Remboursé");
    else if (!annulee && ui->comboPaiementCmd->currentText() == "Remboursé")
        ui->comboPaiementCmd->setCurrentText("Payé");
}

// Règles de gestion dans le formulaire : seuls les statuts autorisés sont proposés,
// et une commande déjà partie (En cours) garde ses produits et son client.
void MainWindow::appliquerReglesFormulaireCmd()
{
    const QStringList autorises = Commande::statutsAutorises(m_statutInitialCmd);
    auto activer = [](QComboBox *liste, auto permis) {
        auto *m = qobject_cast<QStandardItemModel *>(liste->model());
        if (!m) return;
        for (int i = 0; i < liste->count(); ++i)
            m->item(i)->setEnabled(permis(liste->itemText(i)));
    };
    activer(ui->comboStatutCmd, [&](const QString &s) { return autorises.contains(s); });
    activer(ui->comboStatutLivraisonCmd, [&](const QString &s) {
        return autorises.contains(Commande::statutPour(s));
    });
    ui->comboStatutCmd->setEnabled(autorises.size() > 1);
    ui->comboStatutLivraisonCmd->setEnabled(autorises.size() > 1);

    const bool produits = Commande::produitsModifiables(m_statutInitialCmd);
    ui->comboClientCmd->setEnabled(produits);
    ui->btnAjouterProduitCmd->setVisible(produits);
    for (const LigneProduitCmd &l : std::as_const(m_lignesCmd))
        l.cadre->setEnabled(produits);

    // la date de la commande est celle de sa création
    ui->dateCommandeCmd->setEnabled(!m_modificationCmd);
    ui->dateCommandeCmd->setMaximumDate(m_modificationCmd ? QDate(9999, 12, 31) : QDate::currentDate());

    QString aide;
    if (!m_modificationCmd)
        aide = "Une nouvelle commande commence en « Préparation » : les paquets sont réservés dans le stock.";
    else if (produits)
        aide = "Commande en préparation : tout est modifiable. Étape suivante : « En cours » (expédiée).";
    else
        aide = "Commande expédiée : client et produits sont verrouillés. Vous pouvez la livrer ou l'annuler.";
    ui->labelSousTitreFormCmd->setText(aide);
}

// -----------------------------------------------------------------------------
//  Plein écran : la page Commandes (liste + formulaire) occupe toute la place disponible.
//  L'interface est dessinée pour 1090 x 762 ; en plus grand, les colonnes s'élargissent.
// -----------------------------------------------------------------------------
void MainWindow::placerElementsCommandes()
{
    const QWidget *vue = ui->scrollCommandes->viewport();
    const int W = qMax(1090, vue->width());
    const int H = qMax(762, vue->height());
    ui->zoneCommandes->setFixedSize(W, H);
    ui->bgFond->setGeometry(0, 0, W, H);

    const int droite = W - 24;                 // marge de droite
    const int colD = 250;                      // colonne de droite (répartition, récentes, actions)
    const int xD = droite - colD;

    // ---- en-tête : les boutons d'action en haut à droite (gabarit commun, comme Produits) ----
    ui->banner->hide();
    if (!m_barreCmd) {
        ui->quickExportCmd->setText("Imprimer");   // même mot que Produits
        m_barreCmd = Gabarit::barreActions(ui->btnNew->parentWidget(), {ui->quickExportCmd}, ui->btnNew);
        for (QComboBox *c : {ui->filterStatus, ui->filterClient}) Gabarit::stylePilule(c);
        Gabarit::stylePiluleDate(ui->filterDateCmd);
    }
    ui->quickExportCmd->setVisible(!m_modeVentes && !m_modeLivraisons);   // l'export concerne la liste des commandes
    Gabarit::placerBarre(m_barreCmd, droite);
    const int largStat = (W - 48 - 3 * 14) / 4;
    QFrame *stats[] = {ui->statTotal, ui->statPrep, ui->statLiv, ui->statDone};
    for (int i = 0; i < 4; ++i)
        stats[i]->setGeometry(24 + i * (largStat + 14), 96, largStat, 86);

    // ---- filtres en pastilles, à gauche (la recherche est celle de la barre du haut) ----
    ui->filterSearchCmd->hide();
    // v48 : les onglets Commandes | Ventes au début de la rangée, puis les filtres
    int xFiltres = 24;
    if (m_ongletsCmd) {
        m_ongletsCmd->adjustSize();
        m_ongletsCmd->move(24, 198 - (Gabarit::HAUTEUR_ONGLETS - Gabarit::HAUTEUR_FILTRE) / 2);
        m_ongletsCmd->raise();
        xFiltres += m_ongletsCmd->width() + 12;
    }
    Gabarit::rangerFiltres({ui->filterStatus, ui->filterClient, ui->filterDateCmd}, xFiltres, 198);

    // ---- tableau des commandes ----
    const int lT = xD - 16 - 24, hT = H - 242 - 48;
    ui->ordersPanel->setGeometry(24, 242, lT, hT);
    ui->ordersTable->setGeometry(12, 48, lT - 24, hT - 100);
    // colonnes : mêmes proportions qu'en 1280 x 820, la colonne Actions garde sa largeur
    {
        const int base[] = {66, 88, 70, 76, 96, 84, 86, 88};   // total 654 (+ 94 pour Actions)
        const int dispo = qMax(654, ui->ordersTable->viewport()->width() - Gabarit::LARGEUR_ACTIONS);
        for (int c = 0; c < 8; ++c)
            ui->ordersTable->setColumnWidth(c, base[c] * dispo / 654);
        ui->ordersTable->setColumnWidth(8, Gabarit::LARGEUR_ACTIONS);   // même colonne Actions partout
    }
    ui->tableFooterCmd->move(16, hT - 50);
    ui->pagination->move(lT - 346, hT - 42);
    if (m_btnMasquerTermineesCmd)
        m_btnMasquerTermineesCmd->move(lT - 12 - m_btnMasquerTermineesCmd->width(), 9);
    if (m_btnCorbeilleCmd && m_btnMasquerTermineesCmd)
        m_btnCorbeilleCmd->move(m_btnMasquerTermineesCmd->x() - 8 - m_btnCorbeilleCmd->width(), 9);

    // ---- onglets Commandes | Ventes (sur l'en-tête du tableau) + page Ventes (toute la largeur) ----
    if (m_pageVentes) m_pageVentes->setGeometry(24, 242, W - 48, H - 242 - 48);
    if (m_pageLivraisons) m_pageLivraisons->setGeometry(24, 242, W - 48, H - 242 - 48);

    // ---- colonne de droite ----
    // « Actions rapides » : ses boutons sont en haut de la page, la carte disparaît
    ui->distributionPanel->move(xD, 242);
    ui->recentPanel->setGeometry(xD, 397, colD, H - 48 - 397);
    ui->quickPanel->hide();

    // ---- formulaire (ajout / modification) ----
    ui->formCommande->setGeometry(0, 0, W, H);
    ui->enteteFormCmd->setGeometry(0, 0, W, 88);
    ui->labelNumeroCmd->move(W - 170, 27);
    // « Dicter » et « Lire un bon » : à droite, collés au numéro de la commande (plus au milieu du titre)
    if (m_btnVoix && m_btnOcr) {
        const int y = ui->labelNumeroCmd->y() + (ui->labelNumeroCmd->height() - 34) / 2;
        m_btnOcr->setGeometry(ui->labelNumeroCmd->x() - 14 - 140, y, 140, 34);
        m_btnVoix->setGeometry(m_btnOcr->x() - 10 - LARGEUR_VOIX, y, LARGEUR_VOIX, 34);   // s'allonge vers la gauche en écoute
        ui->labelSousTitreFormCmd->setFixedWidth(qMax(300, m_btnVoix->x() + LARGEUR_VOIX - LARGEUR_VOIX_REPOS - ui->labelSousTitreFormCmd->x() - 24));
    }
    const int lC = W - 48;                     // largeur des cartes
    const int colF = (lC - 44 - 3 * 16) / 4;   // 4 champs par ligne
    auto placerLigne = [colF](QFrame *carte, int largeur, const QList<QPair<QWidget *, QWidget *>> &champs) {
        carte->resize(largeur, carte->height());
        for (int i = 0; i < champs.size(); ++i) {
            const int x = 22 + i * (colF + 16);
            champs[i].first->setGeometry(x, 42, colF, 18);
            champs[i].second->setGeometry(x, 64, colF, 38);
        }
    };
    placerLigne(ui->carteInfosCmd, lC, {{ui->labelClientCmd, ui->comboClientCmd},
                                        {ui->labelDateCmd, ui->dateCommandeCmd},
                                        {ui->labelStatutCmd, ui->comboStatutCmd},
                                        {ui->labelPaiementCmd, ui->comboPaiementCmd}});
    placerLigne(ui->carteLivraisonCmd, lC, {{ui->labelAdresseCmd, ui->lineAdresseCmd},
                                            {ui->labelLivreurCmd, ui->comboLivreurCmd},
                                            {ui->labelDateLivraisonCmd, ui->dateLivraisonCmd},
                                            {ui->labelStatutLivraisonCmd, ui->comboStatutLivraisonCmd}});
    const int hP = H - 338 - 96;
    ui->carteProduitsCmd->setGeometry(24, 338, lC, hP);
    ui->labelNbArticlesCmd->move(lC - 162, 12);
    ui->labelColQuantiteCmd->move(lC - 434, 44);   // mêmes colonnes que les lignes (largeurs fixes à droite)
    ui->labelColPrixCmd->move(lC - 312, 44);
    ui->labelColTotalCmd->move(lC - 190, 44);
    ui->scrollProduitsCmd->setGeometry(12, 66, lC - 24, hP - 116);
    ui->btnAjouterProduitCmd->move(12, hP - 42);
    ui->piedFormCmd->setGeometry(0, H - 86, W, 86);
    ui->btnAnnulerCmd->move(W - 390, 20);
    ui->btnEnregistrerCmd->move(W - 248, 20);
    if (m_infoClientCmd)                       // entre le total et les boutons
        m_infoClientCmd->setGeometry(300, 8, qMax(200, W - 390 - 20 - 300), 70);
}

void MainWindow::configurerTableauCommandes()
{
    QTableWidget *t = ui->ordersTable;
    t->setRowCount(0);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(36);
    t->setShowGrid(false);
    t->setFocusPolicy(Qt::NoFocus);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->setMouseTracking(true);

    QHeaderView *h = t->horizontalHeader();
    h->setSectionResizeMode(QHeaderView::Fixed);
    h->setHighlightSections(false);
    h->setFixedHeight(36);
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    // Commande, Client, Date, Montant, Statut, Paiement, Livreur, Livraison, Actions (total = largeur du tableau)
    const int largeurs[] = {66, 88, 70, 76, 96, 84, 86, 88, 94};
    for (int c = 0; c < 9; ++c)
        t->setColumnWidth(c, largeurs[c]);
    h->setStretchLastSection(false);
    t->setStyleSheet("QTableWidget#ordersTable::item:hover{background:#FAF6EF;}");
}

// -----------------------------------------------------------------------------
// READ : tout vient d'Oracle (tableau, cartes, répartition, commandes récentes)
// -----------------------------------------------------------------------------
// --- CRUD (interface) - READ : remplit le tableau à partir de Commande::afficher(), puis
//     les cartes de statistiques, le graphique de répartition et les commandes récentes.
void MainWindow::afficherCommandes()
{
    QSqlQueryModel *model = Ctmp.afficher();   // les plus récentes en premier
    m_etatsFabrication = Fabrication::etats();   // devis confirmés : commandes qui attendent la fabrication

    QTableWidget *t = ui->ordersTable;
    t->setRowCount(0);
    int nLivree = 0, nPrep = 0, nCours = 0, nAnnulee = 0;
    QStringList clients;

    for (int k = 0; k < model->rowCount(); ++k) {
        auto valeur = [model, k](int c) { return model->index(k, c).data(); };
        const QString statut = valeur(4).toString();
        QString livraison = valeur(7).toString();
        if (statut == "Annulée") livraison = "Annulée";          // NULL en base
        const int r = t->rowCount();
        t->insertRow(r);
        {   // N° de commande en gras, couleur du module (comme ACH-011 dans les achats)
            auto *num = new QTableWidgetItem(valeur(0).toString());
            QFont f = num->font();
            f.setBold(true);
            num->setFont(f);
            num->setForeground(QColor("#13878A"));
            t->setItem(r, 0, num);
        }
        t->setItem(r, 1, new QTableWidgetItem(valeur(1).toString()));
        t->setItem(r, 2, new QTableWidgetItem(valeur(2).toDate().toString("dd/MM/yyyy")));
        t->setItem(r, 3, new QTableWidgetItem(montantCmd(valeur(3).toDouble())));
        t->setItem(r, 4, new QTableWidgetItem(statut));
        t->setItem(r, 5, new QTableWidgetItem(valeur(5).toString()));
        t->setItem(r, 6, new QTableWidgetItem(valeur(6).toString()));
        t->setItem(r, 7, new QTableWidgetItem(livraison));
        t->setItem(r, 8, new QTableWidgetItem);
        styliserLigneCommande(r);

        if (statut == "Livrée") ++nLivree;
        else if (statut == "Préparation") ++nPrep;
        else if (statut == "En cours") ++nCours;
        else if (statut == "Annulée") ++nAnnulee;
        if (!clients.contains(valeur(1).toString())) clients << valeur(1).toString();
    }

    // cartes du haut
    const int total = model->rowCount();
    ui->statTotalValue->setText(QString::number(total));
    ui->valuePrep->setText(QString::number(nPrep));
    ui->valueLiv->setText(QString::number(nCours));
    ui->valueDone->setText(QString::number(nLivree));
    ui->statTotalTrend->setText("Toutes les commandes");
    ui->trendPrep->setText(pourcentCmd(nPrep, total));
    ui->trendLiv->setText(pourcentCmd(nCours, total));
    ui->trendDone->setText(pourcentCmd(nLivree, total));

    // répartition : graphique (commandechart.cpp) + légende
    m_chartCmd->setData(nLivree, nPrep, nCours, nAnnulee);
    ui->legend->setText(m_chartCmd->legendeHtml());

    // commandes récentes
    QLabel *recentes[] = {ui->recent0, ui->recent1, ui->recent2, ui->recent3, ui->recent4};
    for (int i = 0; i < 5; ++i) {
        if (i < total) {
            recentes[i]->setText(QString("<b style=\"color:#13878A;\">%1</b>&nbsp;&nbsp;%2"
                                         "&nbsp;&nbsp;<span style=\"color:#5AA29B;\">%3</span>")
                                     .arg(model->index(i, 0).data().toString(),
                                          model->index(i, 1).data().toString().toHtmlEscaped(),
                                          model->index(i, 2).data().toDate().toString("dd/MM")));
            recentes[i]->setProperty("idCommande", model->index(i, 0).data().toString());   // clic -> détail
            recentes[i]->setVisible(true);
        } else if (i == 0) {
            recentes[i]->setProperty("idCommande", QString());
            recentes[i]->setText("Aucune commande enregistrée");
            recentes[i]->setVisible(true);
        } else {
            recentes[i]->setVisible(false);
        }
    }
    delete model;                              // les données sont recopiées dans le tableau
    ui->pagination->setText(QString());

    // liste des clients du filtre (on garde le choix en cours)
    const QString choix = ui->filterClient->currentIndex() > 0 ? ui->filterClient->currentText() : QString();
    {
        const QSignalBlocker bloc(ui->filterClient);
        clients.sort();
        ui->filterClient->clear();
        ui->filterClient->addItem("Tous les clients");
        ui->filterClient->addItems(clients);
        const int idx = choix.isEmpty() ? -1 : ui->filterClient->findText(choix);
        ui->filterClient->setCurrentIndex(idx > 0 ? idx : 0);
    }
    filtrerCommandes();
    actualiserNotificationsCmd();              // la cloche suit les changements
    if (m_modeVentes) afficherVentes();        // onglet Ventes : étapes à jour
}

// -----------------------------------------------------------------------------
// NOTIFICATIONS (cloche de la barre du haut) : toute l'application (notifications.cpp)
// -----------------------------------------------------------------------------
void MainWindow::actualiserNotificationsCmd(bool force)
{
    if (!m_centreNotifs) return;
    const qint64 ecart = QDateTime::currentMSecsSinceEpoch() - m_derniereVerifNotifs;
    if (force || ecart >= 15000) {
        if (m_attenteNotifs) m_attenteNotifs->stop();
        verifierNotificationsMaintenant();
        return;
    }
    // appel rapproché (filtre, page relue...) : une seule vérification, à la fin des 15 s
    if (m_attenteNotifs && !m_attenteNotifs->isActive()) m_attenteNotifs->start(int(15000 - ecart));
}

void MainWindow::verifierNotificationsMaintenant()
{
    // appli réduite, derrière une autre fenêtre ou sur la page de connexion : on attend son retour
    if (isMinimized() || QGuiApplication::applicationState() != Qt::ApplicationActive
        || ui->stackApp->currentWidget() != ui->pageApp) {
        m_notifsEnRetard = true;
        return;
    }
    m_notifsEnRetard = false;
    m_derniereVerifNotifs = QDateTime::currentMSecsSinceEpoch();
    m_centreNotifs->verifier();   // relit la base (toute l'application)
    majBadgeNotifs();
}

// Badge rouge sur la cloche : nombre de notifications
void MainWindow::majBadgeNotifs()
{
    const int n = m_centreNotifs ? m_centreNotifs->nombreNonVues() : 0;   // seulement les nouvelles
    ui->badgeNotif->setText(n > 9 ? QString("9+") : QString::number(n));
    ui->badgeNotif->setVisible(n > 0);
    ui->btnNotifications->setToolTip(n == 0 ? QString("Notifications : rien de nouveau")
                                            : QString("%1 nouvelle(s) notification(s)").arg(n));
}

// Liste déroulante sous la cloche : les notifications restent ; en la fermant, elles sont « vues »
// et le nombre au-dessus de la cloche disparaît. Un clic ouvre l'élément concerné, « × » en retire une.
void MainWindow::afficherNotificationsCmd()
{
    actualiserNotificationsCmd(true);   // clic sur la cloche : tout de suite
    const QList<NotificationApp> notifs = m_centreNotifs ? m_centreNotifs->liste() : QList<NotificationApp>();

    // fenêtre « popup » : se ferme seule quand on clique ailleurs
    auto *popup = new QFrame(this, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    popup->setAttribute(Qt::WA_DeleteOnClose);
    popup->setAttribute(Qt::WA_TranslucentBackground);
    popup->setStyleSheet(R"(
        QFrame#carteNotif{background:white;border:1px solid #EAE2D5;border-radius:16px;font-family:'DS Manrope';}
        QLabel{background:transparent;}
        QLabel#titreNotif{color:#13878A;font-size:16px;font-weight:bold;}
        QLabel#sousTitreNotif{color:#5AA29B;font-size:11px;}
        QLabel#compteNotif{background:#E2712B;color:white;border-radius:10px;padding:0 8px;font-size:11px;font-weight:bold;}
        QPushButton[class="notifItem"]{background:white;border:none;border-radius:10px;text-align:left;}
        QPushButton[class="notifItem"]:hover{background:#FAF6EF;}
        QPushButton[class="notifItem"][nonLue="true"]{background:#FAF6EF;}
        QLabel[class="notifPoint"]{background:#E2712B;border-radius:4px;}
        QLabel[class="notifTitre"]{font-size:12px;font-weight:bold;}
        QLabel[class="notifDetail"]{color:#4B6461;font-size:11px;}
        QLabel[class="notifHeure"]{color:#5AA29B;font-size:10px;}
        QToolButton[class="notifFermer"]{background:transparent;border:none;color:#5AA29B;font-size:14px;font-weight:bold;border-radius:10px;}
        QToolButton[class="notifFermer"]:hover{background:#F3EDE3;color:#B4432F;}
        QLabel#videNotif{color:#5AA29B;font-size:12px;}
        QFrame#filetNotif{background:#F3EDE3;border:none;}
        QPushButton#toutNotif{background:#F3EDE3;color:#13878A;border:none;border-radius:10px;font-weight:bold;padding:9px;}
        QPushButton#toutNotif:hover{background:#F3EDE3;}
        QScrollArea,QWidget#listeNotif{background:transparent;border:none;}
    )");
    auto *ext = new QVBoxLayout(popup);
    ext->setContentsMargins(0, 0, 0, 0);
    auto *carte = new QFrame;
    carte->setObjectName("carteNotif");
    ext->addWidget(carte);
    auto *lay = new QVBoxLayout(carte);
    lay->setContentsMargins(16, 14, 16, 14);
    lay->setSpacing(10);
    QList<QWidget *> lignesCascade;   // v49 : apparaissent l'une après l'autre

    // en-tête
    auto *entete = new QHBoxLayout;
    auto *textes = new QVBoxLayout;
    textes->setSpacing(0);
    auto *titre = new QLabel("Notifications");
    titre->setObjectName("titreNotif");
    auto *sousTitre = new QLabel("Toute l'application · mis à jour à " + QTime::currentTime().toString("HH:mm"));
    sousTitre->setObjectName("sousTitreNotif");
    textes->addWidget(titre);
    textes->addWidget(sousTitre);
    entete->addLayout(textes);
    entete->addStretch();
    const int nouvelles = m_centreNotifs ? m_centreNotifs->nombreNonVues() : 0;
    if (nouvelles > 0) {
        auto *compte = new QLabel(QString("%1 nouvelle%2").arg(nouvelles).arg(nouvelles > 1 ? "s" : ""));
        compte->setObjectName("compteNotif");
        compte->setFixedHeight(20);
        entete->addWidget(compte);
    }
    // fermeture de la liste : tout est « vu », le badge de la cloche disparaît
    connect(popup, &QObject::destroyed, this, [this] { if (m_centreNotifs) m_centreNotifs->toutMarquerVu(); });
    lay->addLayout(entete);
    auto *filet = new QFrame;
    filet->setObjectName("filetNotif");
    filet->setFixedHeight(1);
    lay->addWidget(filet);

    if (notifs.isEmpty()) {
        auto *vide = new QLabel(QStringLiteral("<img src=\":/icons/e_check_teal.png\" width=\"16\" height=\"16\">"
                                               "&nbsp; Tout est à jour<br>Aucune nouvelle notification."));
        vide->setObjectName("videNotif");
        vide->setAlignment(Qt::AlignCenter);
        vide->setMinimumHeight(90);
        lay->addWidget(vide);
        lignesCascade << vide;
    } else {
        auto *defilement = new QScrollArea;
        defilement->setWidgetResizable(true);
        defilement->setFrameShape(QFrame::NoFrame);
        defilement->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *liste = new QWidget;
        liste->setObjectName("listeNotif");
        auto *layListe = new QVBoxLayout(liste);
        layListe->setContentsMargins(0, 0, 4, 0);
        layListe->setSpacing(4);

        for (const NotificationApp &n : notifs) {
            QString fond, couleur, icone;
            CentreNotifications::style(n.categorie, fond, couleur, icone);
            auto *item = new QPushButton;
            item->setProperty("class", "notifItem");
            item->setCursor(Qt::PointingHandCursor);
            item->setFixedHeight(62);
            item->setToolTip(n.message);
            item->setProperty("nonLue", !n.vue);
            auto *layItem = new QHBoxLayout(item);
            layItem->setContentsMargins(8, 6, 4, 6);
            layItem->setSpacing(10);
            auto *pastille = new QLabel;
            pastille->setFixedSize(36, 36);
            pastille->setAlignment(Qt::AlignCenter);
            pastille->setStyleSheet(QString("background:%1;border-radius:18px;").arg(fond));
            pastille->setPixmap(iconeTeinte(icone, QColor(couleur), 18));
            auto *col = new QVBoxLayout;
            col->setSpacing(1);
            auto *ligne1 = new QHBoxLayout;
            ligne1->setSpacing(6);
            auto *t = new QLabel;
            t->setProperty("class", "notifTitre");
            t->setStyleSheet(QString("color:%1;").arg(couleur));
            t->setText(t->fontMetrics().elidedText(n.titre, Qt::ElideRight, 205));
            auto *heure = new QLabel(CentreNotifications::depuis(n.date));
            heure->setProperty("class", "notifHeure");
            if (!n.vue) {                          // nouvelle : point orange
                auto *point = new QLabel;
                point->setProperty("class", "notifPoint");
                point->setFixedSize(8, 8);
                point->setAttribute(Qt::WA_TransparentForMouseEvents);
                ligne1->addWidget(point, 0, Qt::AlignVCenter);
            }
            ligne1->addWidget(t);
            ligne1->addStretch();
            ligne1->addWidget(heure);
            auto *detail = new QLabel;
            detail->setProperty("class", "notifDetail");
            detail->setText(detail->fontMetrics().elidedText(n.message, Qt::ElideRight, 270));
            col->addLayout(ligne1);
            col->addWidget(detail);
            auto *fermer = new QToolButton;
            fermer->setProperty("class", "notifFermer");
            fermer->setText(QStringLiteral("×"));
            fermer->setFixedSize(20, 20);
            fermer->setCursor(Qt::PointingHandCursor);
            fermer->setToolTip("Retirer cette notification");
            layItem->addWidget(pastille);
            layItem->addLayout(col, 1);
            layItem->addWidget(fermer, 0, Qt::AlignTop);
            for (QLabel *l : {pastille, t, heure, detail})
                l->setAttribute(Qt::WA_TransparentForMouseEvents);
            layListe->addWidget(item);
            if (lignesCascade.size() < 8) lignesCascade << item;

            const QString cle = n.cle;
            connect(fermer, &QToolButton::clicked, this, [this, cle, item] {   // retirer sans ouvrir
                m_centreNotifs->retirer(cle);
                item->hide();
            });
            connect(item, &QPushButton::clicked, this, [this, n, popup] {      // ouvrir (la notification reste)
                popup->close();
                QTimer::singleShot(0, this, [this, n] { ouvrirNotification(n); });
            });
        }
        layListe->addStretch();
        defilement->setWidget(liste);
        defilement->setFixedHeight(qMin(int(notifs.size()) * 66, 66 * 6));
        lay->addWidget(defilement);
    }

    auto *tout = new QPushButton("Voir toutes les commandes");
    tout->setObjectName("toutNotif");
    tout->setCursor(Qt::PointingHandCursor);
    lay->addWidget(tout);
    connect(tout, &QPushButton::clicked, this, [this, popup] {
        popup->close();
        NotificationApp n;
        n.module = "commandes";
        ouvrirNotification(n);
    });

    // sous la cloche, aligné sur son bord droit
    popup->setFixedWidth(410);
    popup->adjustSize();
    const QPoint bas = ui->btnNotifications->mapToGlobal(QPoint(ui->btnNotifications->width(),
                                                                ui->btnNotifications->height() + 6));
    popup->move(bas.x() - popup->width(), bas.y());
    lignesCascade << tout;
    popup->show();
    Cascade::ouvrir(popup, lignesCascade);   // v49 : se déplie depuis la cloche, lignes en cascade
}

// Notifications Windows (à côté de l'horloge) pour les nouvelles notifications
void MainWindow::notifierWindows(const QList<NotificationApp> &nouvelles)
{
    if (!m_notifWindows || !m_notifWindows->disponible() || nouvelles.isEmpty()) return;
    if (nouvelles.size() == 1) {
        m_notifWindows->notifier(nouvelles.first().titre, nouvelles.first().message);
        return;
    }
    QStringList lignes;
    for (int i = 0; i < qMin(4, int(nouvelles.size())); ++i) lignes << "• " + nouvelles[i].titre;
    if (nouvelles.size() > 4) lignes << QString("… et %1 autre(s)").arg(nouvelles.size() - 4);
    m_notifWindows->notifier(QString("%1 nouvelles notifications").arg(nouvelles.size()), lignes.join("\n"));
}

// -----------------------------------------------------------------------------
//  Article très demandé : lancer la production (affecter un employé)
// -----------------------------------------------------------------------------
//  Métier 7 : un article se vend beaucoup (3 paquets ou plus en 30 jours) -> on affecte un
//  employé de l'atelier (les couturiers d'abord) et la quantité de paquets à produire.
void MainWindow::lancerProduction(int idProduit)
{
    QSqlQuery q;
    q.prepare("SELECT p.NOM, p.QUANTITE, NVL((SELECT SUM(c.QUANTITE) FROM CONTENIR c JOIN COMMANDE m "
              "ON m.ID = c.ID_COMMANDE WHERE c.ID_PRODUIT = p.ID_PRODUIT AND m.STATUT <> ? "
              "AND m.DATE_COMMANDE >= TRUNC(SYSDATE) - 30), 0) FROM PRODUIT p WHERE p.ID_PRODUIT = ?");
    q.addBindValue(QStringLiteral("Annulée"));
    q.addBindValue(idProduit);
    if (!q.exec() || !q.next()) {
        Fenetre::warning(this, "Production", "Ce produit n'existe plus.");
        return;
    }
    const QString nomProduit = q.value(0).toString();
    const int stock = q.value(1).toInt(), vendus = q.value(2).toInt();

    // employés de l'atelier (les couturiers d'abord, pas les livreurs)
    QList<QPair<QString, QString>> employes;   // (nom complet, poste)
    QSqlQuery e;
    e.prepare("SELECT PRENOM, NOM, POSTE FROM EMPLOYE WHERE POSTE <> ? "
              "ORDER BY CASE WHEN POSTE = ? THEN 0 ELSE 1 END, NOM");
    e.addBindValue(QStringLiteral("Livreur"));
    e.addBindValue(QStringLiteral("Couturier"));
    if (e.exec())
        while (e.next())
            employes.append({e.value(0).toString() + " " + e.value(1).toString(), e.value(2).toString()});
    if (employes.isEmpty()) {
        Fenetre::warning(this, "Production", "Aucun employé de l'atelier dans la base.");
        return;
    }

    QDialog dlg(this);
    dlg.setWindowTitle("Lancer la production");
    dlg.setStyleSheet(R"(
        QDialog{background:white;font-family:'DS Manrope';}
        QLabel{color:#4B6461;font-size:12px;}
        QLabel#titre{color:#13878A;font-size:18px;font-weight:bold;}
        QLabel#info{background:#FBEADB;color:#B9561A;border-radius:10px;padding:10px 12px;}
        QComboBox,QSpinBox{background:#FAF6EF;border:1px solid #EAE2D5;border-radius:10px;padding:6px 10px;color:#16363A;min-height:24px;}
        QComboBox::drop-down{border:none;width:28px;}
        QComboBox::down-arrow{image:url(:/images/ic_chev_down.png);width:12px;height:12px;}
        QPushButton{background:#13878A;color:white;border:none;border-radius:10px;padding:9px 22px;font-weight:bold;}
        QPushButton:hover{background:#0F6F74;}
        QPushButton#annuler{background:#F3EDE3;color:#13878A;}
    )");
    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(22, 20, 22, 18);
    lay->setSpacing(10);
    auto *titre = new QLabel("Lancer la production : " + nomProduit);
    titre->setObjectName("titre");
    auto *info = new QLabel(QString("Cet article est très demandé : %1 paquet(s) vendu(s) en 30 jours, "
                                    "il reste %2 paquet(s) en stock.").arg(vendus).arg(stock));
    info->setObjectName("info");
    info->setWordWrap(true);
    auto *choixEmploye = new QComboBox;
    for (const auto &emp : employes) choixEmploye->addItem(emp.first + "  ·  " + emp.second, emp.first);
    auto *paquets = new QSpinBox;
    paquets->setRange(1, 999);
    paquets->setValue(qMax(1, vendus - stock));
    paquets->setSuffix(" paquet(s)");
    lay->addWidget(titre);
    lay->addWidget(info);
    lay->addWidget(new QLabel("Employé qui va travailler sur cet article"));
    lay->addWidget(choixEmploye);
    lay->addWidget(new QLabel("Quantité à produire"));
    lay->addWidget(paquets);
    auto *boutons = new QHBoxLayout;
    auto *annuler = new QPushButton("Annuler");
    annuler->setObjectName("annuler");
    auto *valider = new QPushButton(QIcon(":/icons/e_check.png"), "  Affecter l'employé");
    for (QPushButton *b : {annuler, valider}) b->setCursor(Qt::PointingHandCursor);
    boutons->addStretch();
    boutons->addWidget(annuler);
    boutons->addWidget(valider);
    lay->addLayout(boutons);
    connect(annuler, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(valider, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.resize(440, dlg.sizeHint().height());
    if (dlg.exec() != QDialog::Accepted) return;

    const QString employe = choixEmploye->currentData().toString();
    NotificationApp n;
    n.cle = QString("production-%1-%2").arg(idProduit).arg(QDateTime::currentMSecsSinceEpoch());
    n.categorie = "production";
    n.titre = "Production lancée : " + nomProduit;
    n.message = QString("%1 travaille sur %2 paquet(s)").arg(employe).arg(paquets->value());
    n.module = "produits";
    n.cible = QString::number(idProduit);
    m_centreNotifs->ajouter(n);
    journalEnvoi(QString("Production : %1 affecté(e) à %2 (%3 paquets)").arg(employe, nomProduit).arg(paquets->value()));
}

void MainWindow::styliserLigneCommande(int r)
{
    QTableWidget *t = ui->ordersTable;

    if (QTableWidgetItem *it = t->item(r, 0)) {          // N° de commande en gras
        QFont f = it->font();
        f.setBold(true);
        it->setFont(f);
        it->setForeground(QColor("#13878A"));
    }
    if (QTableWidgetItem *it = t->item(r, 3)) {
        it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QFont f = it->font();
        f.setBold(true);
        it->setFont(f);
    }

    const QString statut = t->item(r, 4) ? t->item(r, 4)->text() : QString();
    if (statut == "Annulée")                              // commande annulée : grisée
        for (int c = 0; c < 4; ++c)
            if (QTableWidgetItem *it = t->item(r, c)) it->setForeground(QColor("#5AA29B"));

    // Statut, paiement, statut de livraison -> badges (le texte reste dans UserRole pour les filtres)
    struct Badge { int col; QWidget *(*creer)(const QString &); };
    const Badge badges[] = { {4, badgeStatutCmd}, {5, badgePaiementCmd}, {7, badgeLivraisonCmd} };
    for (const Badge &b : badges) {
        if (QTableWidgetItem *it = t->item(r, b.col)) {
            t->setCellWidget(r, b.col, b.creer(it->text()));
            it->setData(Qt::UserRole, it->text());
            it->setText(QString());
        }
    }

    // Actions : Voir / Modifier / Supprimer
    const QString id = t->item(r, 0) ? t->item(r, 0)->text() : QString();

    // devis confirmé avec un stock insuffisant : « Fabriquer » à la place du statut (module Produits)
    const QString fabrication = m_etatsFabrication.value(id);
    if (!fabrication.isEmpty() && statut == "Préparation") {
        if (fabrication == "A") {
            auto *conteneur = new QWidget;
            auto *lay = new QHBoxLayout(conteneur);
            lay->setContentsMargins(2, 0, 2, 0);
            auto *fab = new QPushButton(QStringLiteral("● Fabriquer"));
            fab->setFixedHeight(20);
            fab->setCursor(Qt::PointingHandCursor);
            fab->setToolTip(QString("Stock insuffisant : il manque %1.\nCliquez pour envoyer l'ordre de fabrication à l'atelier.")
                                .arg(Fabrication::resume(Fabrication::articles(id))));
            fab->setStyleSheet("QPushButton{background:#E2712B;color:white;border:none;border-radius:10px;padding:0 8px;"
                               "font-size:10px;font-weight:bold;}QPushButton:hover{background:#E2712B;}");
            connect(fab, &QPushButton::clicked, this, [this, id] { fabriquerCommande(id); });
            lay->addWidget(fab);
            t->setCellWidget(r, 4, conteneur);
        } else {
            QWidget *b = badgeCmd("En fabrication", "#F6EACB", "#C2861E");
            b->setToolTip(QString("Ordre de fabrication OF-%1 à l'atelier : %2")
                              .arg(id, Fabrication::resume(Fabrication::articles(id))));
            t->setCellWidget(r, 4, b);
        }
    }
    // mêmes boutons que tous les tableaux de l'appli : Voir, Modifier, (action du module), Supprimer en dernier
    QHBoxLayout *lay = nullptr;
    QWidget *actions = Gabarit::celluleActions(&lay);
    struct Act { const char *icone; const char *tip; int quoi; };
    const Act acts[] = { {":/icons/c_eye.png", "Voir", 0}, {":/icons/c_edit.png", "Modifier", 1},
                         {nullptr, "Étiquette d'expédition", 3}, {":/icons/c_trash.png", "Supprimer", 2} };
    for (const Act &a : acts) {
        auto *b = Gabarit::boutonAction(QString(), a.tip);
        b->setIcon(a.icone ? QIcon(a.icone) : iconeEtiquette());
        // règles de gestion : une commande livrée / annulée est en lecture seule,
        // seule une commande en préparation ou annulée peut être supprimée
        if (a.quoi == 1 && Commande::estVerrouillee(statut)) {
            b->setEnabled(false);
            b->setToolTip(QString("Commande %1 : lecture seule").arg(statut.toLower()));
        }
        if (a.quoi == 2 && !Commande::peutSupprimer(statut)) {
            b->setEnabled(false);
            b->setToolTip(statut == "Livrée" ? QString("Une commande livrée reste dans l'historique")
                                             : QString("Annulez la commande avant de la supprimer"));
        }
        lay->addWidget(b);
        // on garde le numéro (pas la ligne) : les lignes bougent quand on filtre ou qu'on supprime
        connect(b, &QToolButton::clicked, this, [this, id, quoi = a.quoi] {
            if (quoi == 0) voirCommande(id);
            else if (quoi == 1) ouvrirFormulaireCommande(id);
            else if (quoi == 2) supprimerCommande(id);
            else imprimerEtiquette(id);
        });
    }
    t->setCellWidget(r, 8, actions);
}

// --- READ (recherche) : filtre les lignes du tableau sans relire la base :
//     texte recherché, statut, client, « Depuis le ... » et « Masquer les terminées ».
void MainWindow::filtrerCommandes()
{
    QTableWidget *t = ui->ordersTable;
    const QString recherche = ui->filterSearchCmd->text().trimmed();
    const bool tousStatuts = ui->filterStatus->currentIndex() <= 0;
    const QString statutVoulu = ui->filterStatus->currentText();
    const bool tousClients = ui->filterClient->currentIndex() <= 0;
    const QString clientVoulu = ui->filterClient->currentText();
    const QDate depuis = ui->filterDateCmd->date() > ui->filterDateCmd->minimumDate() ? ui->filterDateCmd->date() : QDate();

    int visibles = 0;
    for (int r = 0; r < t->rowCount(); ++r) {
        auto texte = [t, r](int col) {
            const QTableWidgetItem *it = t->item(r, col);
            if (!it) return QString();
            return it->text().isEmpty() ? it->data(Qt::UserRole).toString() : it->text();
        };
        bool ok = (tousStatuts || texte(4) == statutVoulu) && (tousClients || texte(1) == clientVoulu);
        if (ok && depuis.isValid())                    // filtre « Depuis le ... »
            ok = QDate::fromString(texte(2), "dd/MM/yyyy") >= depuis;
        if (ok && m_btnMasquerTermineesCmd && m_btnMasquerTermineesCmd->isChecked())
            ok = !Commande::estVerrouillee(texte(4));       // livrée / annulée -> cachée
        if (ok && !recherche.isEmpty()) {
            const QString cible = texte(0) + ' ' + texte(1) + ' ' + texte(2) + ' ' + texte(4) + ' '
                                  + texte(6) + ' ' + texte(7);
            ok = cible.contains(recherche, Qt::CaseInsensitive);
        }
        t->setRowHidden(r, !ok);
        if (ok) ++visibles;
    }
    ui->tableFooterCmd->setText(QString("Affichage de %1 sur %2 commande(s)").arg(visibles).arg(t->rowCount()));
}

// -----------------------------------------------------------------------------
// Formulaire (mainwindow.ui : formCommande) : ajout et modification
// -----------------------------------------------------------------------------
void MainWindow::on_btnNew_clicked()
{
    if (m_modeVentes) {                        // onglet Ventes : une vente commence par un devis
        editerDevis();
        afficherVentes();
        return;
    }
    ouvrirFormulaireCommande();
}

void MainWindow::on_quickNew_clicked()
{
    ouvrirFormulaireCommande();
}

void MainWindow::ouvrirFormulaireCommande(const QString &id)
{
    Commande C;
    m_modificationCmd = !id.isEmpty();
    if (m_modificationCmd && !C.chercher(id)) {
        Fenetre::warning(this, "Commande introuvable",
                             QString("La commande %1 n'existe plus dans la base.").arg(id));
        afficherCommandes();
        return;
    }
    if (m_modificationCmd && Commande::estVerrouillee(C.getStatut())) {   // livrée / annulée
        Fenetre::information(this, "Commande en lecture seule",
                                 QString("La commande %1 est %2 : elle ne peut plus être modifiée.\n"
                                         "Son détail va s'afficher.").arg(id, C.getStatut().toLower()));
        voirCommande(id);
        return;
    }
    m_statutInitialCmd = m_modificationCmd ? C.getStatut() : QString();
    m_idCommandeForm = m_modificationCmd ? id : Commande::prochainNumero();
    // nouveaux métiers : remise et crédit déjà enregistrés pour cette commande
    m_idClientInitialCmd = m_modificationCmd ? C.getIdClient() : QString();
    m_remiseInitialeCmd = m_modificationCmd ? C.getRemise() : 0.0;
    m_creditDejaCompteCmd = m_modificationCmd ? Commande::impactCredit(C.getPaiement(), C.getStatut(), C.getTotal()) : 0.0;

    // produits du module Produits (paquets, prix du paquet, stock)
    QString erreur;
    m_produitsCmd = Produit::lister(&erreur);
    m_reserveCmd.clear();
    if (m_modificationCmd && C.getStatut() != "Annulée")   // ce que la commande a déjà sorti du stock
        for (const LigneCommande &l : C.getLignes())
            m_reserveCmd[l.idProduit] += l.quantite;

    // clients (table CLIENTS)
    {
        const QSignalBlocker bloc(ui->comboClientCmd);
        ui->comboClientCmd->clear();
        m_villesClientsCmd.clear();
        for (const ClientCommande &c : Commande::listerClients()) {
            ui->comboClientCmd->addItem(QString("%1  (%2)").arg(c.nom, c.id), c.id);
            m_villesClientsCmd[c.id] = c.ville;
        }
        if (m_modificationCmd && ui->comboClientCmd->findData(C.getIdClient()) < 0 && !C.getClient().isEmpty())
            ui->comboClientCmd->addItem(C.getClient(), C.getIdClient());   // client supprimé entre-temps
        ui->comboClientCmd->setCurrentIndex(m_modificationCmd ? ui->comboClientCmd->findData(C.getIdClient()) : -1);
    }

    // livreurs (employés « Livreur ») ; nouvelle commande : choisi automatiquement avec l'adresse
    ui->comboLivreurCmd->setProperty("choixManuel", false);
    ui->comboLivreurCmd->setToolTip(m_modificationCmd ? QString()
                                    : QString("Choisi automatiquement selon la ville de livraison"));
    ui->comboLivreurCmd->clear();
    for (const LivreurCommande &l : Commande::listerLivreurs())
        ui->comboLivreurCmd->addItem(l.nom, l.id);
    if (m_modificationCmd && ui->comboLivreurCmd->findData(C.getIdLivreur()) < 0 && !C.getLivreur().isEmpty())
        ui->comboLivreurCmd->addItem(C.getLivreur(), C.getIdLivreur());
    ui->comboLivreurCmd->setCurrentIndex(m_modificationCmd ? ui->comboLivreurCmd->findData(C.getIdLivreur()) : -1);

    // en-tête et champs
    ui->labelTitreFormCmd->setText(m_modificationCmd ? "Modifier la commande" : "Nouvelle commande");
    ui->labelNumeroCmd->setText(m_idCommandeForm);
    ui->btnEnregistrerCmd->setText(m_modificationCmd ? "Enregistrer les modifications" : "Enregistrer la commande");
    const QDate aujourdhui = QDate::currentDate();
    ui->dateCommandeCmd->setDate(m_modificationCmd ? C.getDate() : aujourdhui);
    ui->comboPaiementCmd->setCurrentText(m_modificationCmd ? C.getPaiement() : "En attente");
    ui->lineAdresseCmd->setText(m_modificationCmd ? C.getAdresse() : QString());
    m_gpsCmd = m_modificationCmd ? gpsLivraison(m_idCommandeForm) : QString();   // position sur la carte (onglet Livraisons)
    ui->lineAdresseCmd->setToolTip(m_gpsCmd.isEmpty() ? QString() : "Position GPS : " + m_gpsCmd);
    ui->dateLivraisonCmd->setDate(m_modificationCmd && C.getDateLivraison().isValid() ? C.getDateLivraison()
                                                                                       : aujourdhui.addDays(2));
    {
        // les deux statuts ensemble, puis on les accorde (anciennes commandes non synchronisées)
        const QSignalBlocker b1(ui->comboStatutCmd);
        const QSignalBlocker b2(ui->comboStatutLivraisonCmd);
        ui->comboStatutCmd->setCurrentText(m_modificationCmd ? C.getStatut() : "Préparation");
        ui->comboStatutLivraisonCmd->setCurrentText(m_modificationCmd && !C.getStatutLivraison().isEmpty()
                                                        ? C.getStatutLivraison() : "Planifiée");
    }
    synchroniserStatutsCmd(false);

    // lignes de produits
    for (const LigneProduitCmd &l : std::as_const(m_lignesCmd))
        delete l.cadre;
    m_lignesCmd.clear();
    if (m_modificationCmd)
        for (const LigneCommande &l : C.getLignes()) {
            ajouterLigneProduitCommande(l.idProduit, l.quantite);
            LigneProduitCmd &ligne = m_lignesCmd.last();      // composition enregistrée (paquet personnalisé)
            for (auto it = ligne.tailles.begin(); it != ligne.tailles.end(); ++it) {
                const QSignalBlocker bloc(it.value());
                it.value()->setValue(l.composition.value(it.key(), 0));
            }
            majCompositionLigneCmd(ligne);
        }
    if (m_lignesCmd.isEmpty())
        ajouterLigneProduitCommande();
    majInfosClientCmd();                       // fidélité, remise et crédit du client
    recalculerTotalCommande();
    appliquerReglesFormulaireCmd();

    if (!erreur.isEmpty())
        Fenetre::warning(this, "Produits", "Impossible de lire les produits :\n" + erreur);

    ui->formCommande->show();
    ui->formCommande->raise();
    QTimer::singleShot(0, ui->formCommande, [this] { EntreePage::jouer(ui->formCommande); });   // v46 : la page monte en apparaissant
}

void MainWindow::fermerFormulaireCommande()
{
    ui->formCommande->hide();
}

void MainWindow::on_btnAnnulerCmd_clicked()
{
    fermerFormulaireCommande();
}

// L'adresse proposée est la ville du client (elle reste modifiable)
// Si le client a déjà des commandes, on propose de modifier l'une d'elles
// (par exemple pour changer sa livraison) au lieu d'en créer une nouvelle.
void MainWindow::on_comboClientCmd_currentIndexChanged(int index)
{
    // nouveaux métiers : remise de fidélité, crédit, compositions habituelles du client
    majInfosClientCmd();
    for (LigneProduitCmd &l : m_lignesCmd) majSuggestionLigneCmd(l);
    recalculerTotalCommande();

    if (index < 0) return;
    const QString idClient = ui->comboClientCmd->itemData(index).toString();
    // adresse du client (page Clients, choisie sur la carte) ; sinon sa ville
    QString adresse;
    double lat = 0, lon = 0;
    const bool aPosition = adresseClient(idClient, &adresse, &lat, &lon);
    if (adresse.isEmpty()) adresse = m_villesClientsCmd.value(idClient);
    if (!adresse.isEmpty() && (ui->lineAdresseCmd->text().isEmpty() || !m_modificationCmd)) {
        ui->lineAdresseCmd->setText(adresse);
        m_gpsCmd = aPosition ? QString("%1,%2").arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6) : QString();
        ui->lineAdresseCmd->setToolTip(m_gpsCmd.isEmpty() ? QString() : "Position GPS : " + m_gpsCmd);
    }

    if (m_modificationCmd) return;
    const QVector<ResumeCommande> existantes = Commande::listerCommandesClient(idClient);
    if (existantes.isEmpty()) return;

    QString texte = QString("%1 a déjà %2 commande(s) :\n\n").arg(ui->comboClientCmd->itemText(index))
                        .arg(existantes.size());
    for (const ResumeCommande &r : existantes)
        texte += QString("  •  %1 du %2 — %3 — livraison : %4\n")
                     .arg(r.id, r.date.toString("dd/MM/yyyy"), r.statut,
                          r.statutLivraison.isEmpty() ? QString("aucune") : r.statutLivraison);
    texte += "\nVoulez-vous modifier une commande existante (produits, livraison...) "
             "ou créer une nouvelle commande ?";

    // fenêtre commune (design/fenetres.cpp) : « Nouvelle commande » puis « Modifier CMD-... » (3 plus récentes)
    QStringList boutons = {"Nouvelle commande"};
    for (int i = 0; i < existantes.size() && i < 3; ++i)
        boutons << "Modifier " + existantes[i].id;
    const int rep = Fenetre::choisir(this, "Client déjà connu", texte, boutons, Fenetre::Question, 0);
    const QString id = rep >= 1 ? existantes[rep - 1].id : QString();
    if (!id.isEmpty())   // après le signal en cours : le formulaire recharge la liste des clients
        QTimer::singleShot(0, this, [this, id] { ouvrirFormulaireCommande(id); });
}

void MainWindow::on_btnAjouterProduitCmd_clicked()
{
    ajouterLigneProduitCommande();
    recalculerTotalCommande();
    // la nouvelle ligne est visible
    QTimer::singleShot(0, this, [this] {
        ui->scrollProduitsCmd->verticalScrollBar()->setValue(ui->scrollProduitsCmd->verticalScrollBar()->maximum());
    });
}

// Une ligne :
//   photo | produit (liste du module Produits) | quantité | prix du paquet | total | supprimer
//   composition du paquet : XS S M L XL XXL (paquet du produit, modifiable = paquet personnalisé)
void MainWindow::ajouterLigneProduitCommande(int idProduit, int quantite)
{
    LigneProduitCmd l;
    l.cadre = new QFrame;
    l.cadre->setProperty("class", "ligneCmd");
    auto *colonne = new QVBoxLayout(l.cadre);
    colonne->setContentsMargins(10, 8, 10, 10);
    colonne->setSpacing(8);
    auto *lay = new QHBoxLayout;
    lay->setSpacing(12);
    colonne->addLayout(lay);

    l.vignette = new QLabel;
    l.vignette->setFixedSize(48, 48);
    l.vignette->setPixmap(vignetteCmd(QString(), 48));

    l.produit = new QComboBox;
    l.produit->setIconSize(QSize(34, 34));
    l.produit->setPlaceholderText("Choisir un produit...");
    l.produit->setMinimumHeight(40);
    l.produit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *modele = qobject_cast<QStandardItemModel *>(l.produit->model());
    for (int i = 0; i < m_produitsCmd.size(); ++i) {
        const Produit &p = m_produitsCmd[i];
        const int dispo = p.stockPaquets() + m_reserveCmd.value(p.id());
        l.produit->addItem(QIcon(vignetteCmd(p.image(), 34)),
                           QString("%1 · %2 · %3   (%4 paquet%5)").arg(p.nom(), p.matiere(), p.couleur())
                               .arg(dispo).arg(dispo > 1 ? "s" : ""),
                           p.id());
        if (dispo <= 0 && p.id() != idProduit && modele)   // rupture de stock : non sélectionnable
            modele->item(i)->setEnabled(false);
    }
    l.produit->setCurrentIndex(idProduit > 0 ? l.produit->findData(idProduit) : -1);

    l.quantite = new QSpinBox;
    l.quantite->setFixedSize(110, 40);
    l.quantite->setRange(1, 1);

    l.prix = new QLabel("—");
    l.prix->setProperty("class", "prixCmd");
    l.prix->setFixedWidth(110);
    l.prix->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    l.total = new QLabel("—");
    l.total->setProperty("class", "totalLigneCmd");
    l.total->setFixedWidth(110);
    l.total->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    auto *supprimer = new QToolButton;
    supprimer->setProperty("class", "supprimerLigneCmd");
    supprimer->setText("✕");
    supprimer->setFixedSize(34, 34);
    supprimer->setCursor(Qt::PointingHandCursor);
    supprimer->setToolTip("Retirer ce produit");

    lay->addWidget(l.vignette);
    lay->addWidget(l.produit);
    lay->addWidget(l.quantite);
    lay->addWidget(l.prix);
    lay->addWidget(l.total);
    lay->addWidget(supprimer);

    // ---- composition du paquet (comme dans le module Produits) ----
    auto *compo = new QFrame;
    compo->setProperty("class", "compoCmd");
    auto *layCompo = new QHBoxLayout(compo);
    layCompo->setContentsMargins(12, 6, 12, 6);
    layCompo->setSpacing(10);
    auto *titre = new QLabel("Composition\ndu paquet");
    titre->setProperty("class", "compoTitreCmd");
    titre->setFixedWidth(84);
    layCompo->addWidget(titre);
    for (const QString &taille : Produit::TAILLES) {
        auto *case_ = new QVBoxLayout;
        case_->setSpacing(2);
        auto *nom = new QLabel(taille);
        nom->setProperty("class", "tailleCmd");
        nom->setAlignment(Qt::AlignCenter);
        auto *spin = new QSpinBox;
        spin->setRange(0, 999);
        spin->setFixedSize(66, 28);
        spin->setAlignment(Qt::AlignCenter);
        spin->setButtonSymbols(QAbstractSpinBox::PlusMinus);
        spin->setToolTip(QString("Nombre de pièces en taille %1 dans un paquet").arg(taille));
        case_->addWidget(nom);
        case_->addWidget(spin);
        layCompo->addLayout(case_);
        l.tailles[taille] = spin;
    }
    layCompo->addSpacing(6);
    l.pieces = new QLabel("—");
    l.pieces->setProperty("class", "piecesCmd");
    l.pieces->setMinimumWidth(120);
    layCompo->addWidget(l.pieces);
    layCompo->addStretch();
    l.etat = new QLabel("Paquet standard");
    l.etat->setProperty("class", "etatStandardCmd");
    l.etat->setFixedHeight(20);
    layCompo->addWidget(l.etat);
    l.reinitialiser = new QToolButton;
    l.reinitialiser->setProperty("class", "reinitCmd");
    l.reinitialiser->setText("↺ Paquet du produit");
    l.reinitialiser->setFixedHeight(26);
    l.reinitialiser->setCursor(Qt::PointingHandCursor);
    l.reinitialiser->setToolTip("Revenir à la composition du paquet définie dans le module Produits");
    layCompo->addWidget(l.reinitialiser);
    // nouveaux métiers : composition habituelle du client (paquets personnalisés déjà commandés)
    l.suggestion = new QToolButton;
    l.suggestion->setFixedHeight(26);
    l.suggestion->setCursor(Qt::PointingHandCursor);
    l.suggestion->setStyleSheet("QToolButton{background:#F6EACB;color:#C2861E;border:1px solid #C2861E;"
                                "border-radius:6px;padding:0 8px;font-weight:bold;font-size:11px;}"
                                "QToolButton:hover{background:#C2861E;}");
    l.suggestion->hide();
    layCompo->addWidget(l.suggestion);
    colonne->addWidget(compo);

    QFrame *cadre = l.cadre;
    m_lignesCmd.append(l);
    ui->layoutLignesCmd->insertWidget(ui->layoutLignesCmd->count() - 1, cadre);   // avant le ressort
    majLigneProduitCommande(cadre);
    if (quantite > 0)
        l.quantite->setValue(quantite);

    connect(l.produit, &QComboBox::currentIndexChanged, this, [this, cadre] {
        majLigneProduitCommande(cadre);
        recalculerTotalCommande();
    });
    connect(l.quantite, &QSpinBox::valueChanged, this, [this] { recalculerTotalCommande(); });
    for (QSpinBox *spin : std::as_const(l.tailles))
        connect(spin, &QSpinBox::valueChanged, this, [this, cadre] {
            for (LigneProduitCmd &ligne : m_lignesCmd)
                if (ligne.cadre == cadre) majCompositionLigneCmd(ligne);
            recalculerTotalCommande();
        });
    connect(l.reinitialiser, &QToolButton::clicked, this, [this, cadre] {
        majLigneProduitCommande(cadre);                  // recharge la composition du produit
        recalculerTotalCommande();
    });
    connect(l.suggestion, &QToolButton::clicked, this, [this, cadre] {   // applique la composition habituelle
        for (LigneProduitCmd &ligne : m_lignesCmd) {
            if (ligne.cadre != cadre) continue;
            for (auto it = ligne.tailles.begin(); it != ligne.tailles.end(); ++it) {
                const QSignalBlocker bloc(it.value());
                it.value()->setValue(ligne.compositionSuggeree.value(it.key(), 0));
            }
            majCompositionLigneCmd(ligne);
        }
        recalculerTotalCommande();
    });
    connect(supprimer, &QToolButton::clicked, this, [this, cadre] {
        for (int i = 0; i < m_lignesCmd.size(); ++i)
            if (m_lignesCmd[i].cadre == cadre) {
                m_lignesCmd.removeAt(i);
                break;
            }
        cadre->deleteLater();
        recalculerTotalCommande();
    });
}

// Composition saisie dans une ligne (tailles à 0 non comprises)
QMap<QString, int> MainWindow::compositionLigneCmd(const LigneProduitCmd &l) const
{
    QMap<QString, int> compo;
    for (auto it = l.tailles.cbegin(); it != l.tailles.cend(); ++it)
        if (it.value()->value() > 0)
            compo[it.key()] = it.value()->value();
    return compo;
}

// Nombre de pièces du paquet + badge « standard » (paquet du produit) ou « personnalisé »
void MainWindow::majCompositionLigneCmd(LigneProduitCmd &l)
{
    const int i = l.produit->currentIndex();
    const bool produitChoisi = i >= 0 && i < m_produitsCmd.size();
    const QMap<QString, int> compo = compositionLigneCmd(l);
    int pieces = 0;
    for (int n : compo) pieces += n;

    for (QSpinBox *spin : std::as_const(l.tailles))
        spin->setEnabled(produitChoisi);
    if (l.suggestion)                          // composition habituelle : utile seulement si différente
        l.suggestion->setVisible(produitChoisi && !l.compositionSuggeree.isEmpty() && compo != l.compositionSuggeree);
    if (!produitChoisi) {
        l.pieces->setText("Choisissez un produit");
        l.etat->hide();
        l.reinitialiser->setEnabled(false);
        return;
    }
    const Produit &p = m_produitsCmd[i];
    const bool perso = compo != p.composition();
    l.pieces->setText(QString("= <b>%1</b> pièce%2 × %3 DT").arg(pieces).arg(pieces > 1 ? "s" : "")
                          .arg(montantCmd(p.prixPiece())));
    l.etat->setText(perso ? "Personnalisé" : "Paquet standard");
    l.etat->setProperty("class", perso ? "etatPersoCmd" : "etatStandardCmd");
    l.etat->style()->unpolish(l.etat);
    l.etat->style()->polish(l.etat);
    l.etat->show();
    l.reinitialiser->setEnabled(perso);
}

// Produit choisi : photo, composition du paquet, quantité maximale (stock disponible)
void MainWindow::majLigneProduitCommande(QFrame *cadre)
{
    for (LigneProduitCmd &l : m_lignesCmd) {
        if (l.cadre != cadre) continue;
        const int i = l.produit->currentIndex();
        if (i < 0 || i >= m_produitsCmd.size()) {
            l.vignette->setPixmap(vignetteCmd(QString(), 48));
            l.quantite->setRange(1, 1);
            l.quantite->setEnabled(false);
            l.prix->setText("—");
            for (QSpinBox *spin : std::as_const(l.tailles)) {
                const QSignalBlocker bloc(spin);
                spin->setValue(0);
            }
            majCompositionLigneCmd(l);
            return;
        }
        const Produit &p = m_produitsCmd[i];
        const int dispo = p.stockPaquets() + m_reserveCmd.value(p.id());
        l.vignette->setPixmap(vignetteCmd(p.image(), 48));
        l.quantite->setEnabled(dispo > 0);
        l.quantite->setRange(1, qMax(1, dispo));
        l.quantite->setToolTip(QString("Stock disponible : %1 paquet(s)").arg(dispo));
        // le paquet tel qu'il est défini dans le module Produits
        const QMap<QString, int> compo = p.composition();
        for (auto it = l.tailles.begin(); it != l.tailles.end(); ++it) {
            const QSignalBlocker bloc(it.value());
            it.value()->setValue(compo.value(it.key(), 0));
        }
        majSuggestionLigneCmd(l);              // nouveaux métiers : habitude du client
        majCompositionLigneCmd(l);
        return;
    }
}

void MainWindow::recalculerTotalCommande()
{
    double total = 0;
    int nb = 0, pieces = 0, persos = 0;
    for (const LigneProduitCmd &l : std::as_const(m_lignesCmd)) {
        const int i = l.produit->currentIndex();
        if (i < 0 || i >= m_produitsCmd.size()) {
            l.total->setText("—");
            continue;
        }
        const Produit &p = m_produitsCmd[i];
        const QMap<QString, int> compo = compositionLigneCmd(l);
        int piecesPaquet = 0;
        for (int n : compo) piecesPaquet += n;
        const double prixPaquet = p.prixPiece() * piecesPaquet;
        l.prix->setText(montantCmd(prixPaquet));
        l.prix->setToolTip(QString("%1 pièces × %2 DT").arg(piecesPaquet).arg(montantCmd(p.prixPiece())));
        const double t = prixPaquet * l.quantite->value();
        l.total->setText(montantCmd(t));
        total += t;
        nb += l.quantite->value();
        pieces += piecesPaquet * l.quantite->value();
        if (compo != p.composition()) ++persos;
    }
    // ---- nouveaux métiers : remise de fidélité + contrôle du crédit ----
    const double net = qRound64(total * (100.0 - m_remiseCmd) * 10.0) / 1000.0;
    ui->labelTotalCmd->resize(260, ui->labelTotalCmd->height());
    ui->labelTotalCmd->setText(montantCmd(net) + " DT HT");
    ui->labelTotalCmd->setToolTip(QString("Net à payer TTC : %1 DT (TVA %2 % + timbre fiscal)")
                                      .arg(montantCmd(ttcDepuisHt(net))).arg(qRound(Produit::TAUX_TVA * 100)));
    if (m_infoClientCmd) {
        QString info;
        if (m_remiseCmd > 0)
            info = QString("Sous-total %1 DT &nbsp;−&nbsp; <span style='color:#13878A;font-weight:bold;'>remise %2 %</span>"
                           " (%3) = <b>%4 DT</b>")
                       .arg(montantCmd(total)).arg(m_remiseCmd).arg(m_infoRemiseCmd, montantCmd(net));
        else
            info = m_infoRemiseCmd;
        const bool clientChoisi = ui->comboClientCmd->currentIndex() >= 0;
        const CreditClient &cc = m_creditClientCmd;
        const double dejaDu = cc.credit - (ui->comboClientCmd->currentData().toString() == m_idClientInitialCmd
                                               ? m_creditDejaCompteCmd : 0.0);
        if (clientChoisi && ui->comboPaiementCmd->currentText() == "À crédit") {
            QString ligne;
            if (cc.plafond <= 0)
                ligne = "<span style='color:#B4432F;font-weight:bold;'>Pas de crédit autorisé pour ce client (plafond = 0)</span>";
            else {
                const double apres = dejaDu + ttcDepuisHt(net);   // le crédit est dû TTC
                const bool depasse = apres > cc.plafond + 0.0005;
                ligne = QString("<span style='color:%1;font-weight:bold;'>%2 Crédit : %3 + %4 = %5 DT / plafond %6 DT</span>")
                            .arg(depasse ? "#B4432F" : "#1DA19F", depasse ? "" : "",
                                 montantCmd(dejaDu), montantCmd(ttcDepuisHt(net)), montantCmd(apres), montantCmd(cc.plafond));
            }
            info += (info.isEmpty() ? QString() : QString("<br>")) + ligne;
        } else if (clientChoisi && cc.plafond > 0) {
            info += (info.isEmpty() ? QString() : QString("<br>"))
                    + QString("<span style='color:#4B6461;'>Crédit disponible : %1 DT sur %2 DT</span>")
                          .arg(montantCmd(qMax(0.0, cc.plafond - dejaDu)), montantCmd(cc.plafond));
        }
        m_infoClientCmd->setText(info);
    }
    QString resume = nb == 0 ? QString("Aucun article")
                             : QString("%1 paquet%2 · %3 pcs").arg(nb).arg(nb > 1 ? "s" : "").arg(pieces);
    ui->labelNbArticlesCmd->setText(resume);
    ui->labelNbArticlesCmd->setToolTip(persos > 0 ? QString("%1 paquet(s) personnalisé(s)").arg(persos) : QString());
}

// Create (ajouter) ou Update (modifier) selon le mode du formulaire
// --- CRUD (interface) - CREATE / UPDATE : bouton « Enregistrer la commande ».
//     1) contrôles de saisie du formulaire (message clair pour chaque erreur) :
//        client choisi, adresse saisie, livreur choisi, date de livraison >= date de commande,
//        au moins un produit, pas deux fois le même produit, paquet non vide, stock suffisant ;
//     2) on remplit un objet Commande puis ajouter() (nouvelle) ou modifier() (existante) ;
//     3) on rafraîchit le tableau (Refresh) et on prévient le client par e-mail (métier 5).
void MainWindow::on_btnEnregistrerCmd_clicked()
{
    // ---- contrôle de saisie ----
    if (ui->comboClientCmd->currentIndex() < 0) {
        Fenetre::warning(this, "Client", "Choisissez le client de la commande.");
        return;
    }
    if (ui->lineAdresseCmd->text().trimmed().isEmpty()) {
        Fenetre::warning(this, "Livraison", "Saisissez l'adresse de livraison.");
        return;
    }
    if (ui->comboLivreurCmd->currentIndex() < 0) {
        Fenetre::warning(this, "Livraison", "Choisissez le livreur.\n"
                             "(Les livreurs sont les employés dont le poste est « Livreur ».)");
        return;
    }
    if (ui->dateLivraisonCmd->date() < ui->dateCommandeCmd->date()) {
        Fenetre::warning(this, "Livraison", "La date de livraison doit être après la date de la commande.");
        return;
    }
    QVector<LigneCommande> lignes;
    QSet<int> dejaChoisis;
    for (const LigneProduitCmd &l : std::as_const(m_lignesCmd)) {
        const int i = l.produit->currentIndex();
        if (i < 0 || i >= m_produitsCmd.size()) continue;
        const Produit &p = m_produitsCmd[i];
        if (dejaChoisis.contains(p.id())) {
            Fenetre::warning(this, "Produits", QString("« %1 » est choisi deux fois : "
                                 "regroupez les quantités sur une seule ligne.").arg(p.nom()));
            return;
        }
        dejaChoisis.insert(p.id());
        LigneCommande lc;
        lc.idProduit = p.id();
        lc.nom = p.nom();
        lc.quantite = l.quantite->value();
        lc.composition = compositionLigneCmd(l);
        if (lc.pieces() <= 0) {
            Fenetre::warning(this, "Composition du paquet",
                                 QString("Le paquet de « %1 » ne contient aucune pièce.").arg(p.nom()));
            return;
        }
        lc.prix = p.prixPiece() * lc.pieces();
        if (lc.composition == p.composition())
            lc.composition.clear();            // paquet standard : rien à enregistrer
        lignes.append(lc);
    }
    if (lignes.isEmpty()) {
        Fenetre::warning(this, "Produits", "Ajoutez au moins un produit à la commande.");
        return;
    }

    // ---- instancier un objet Commande avec la saisie ----
    const QString idClient = ui->comboClientCmd->currentData().toString();
    QString nomClient = ui->comboClientCmd->currentText();
    nomClient = nomClient.left(nomClient.lastIndexOf("  (")).trimmed().isEmpty()
                    ? nomClient : nomClient.left(nomClient.lastIndexOf("  (")).trimmed();
    Commande C(m_idCommandeForm, idClient, nomClient, ui->dateCommandeCmd->date(),
               ui->comboStatutCmd->currentText(), ui->comboPaiementCmd->currentText(), lignes);
    C.setLivraison(ui->lineAdresseCmd->text().trimmed(), ui->comboLivreurCmd->currentData().toInt(),
                   ui->comboLivreurCmd->currentText(), ui->dateLivraisonCmd->date(),
                   ui->comboStatutLivraisonCmd->currentText());
    C.setRemise(m_remiseCmd);                  // remise de fidélité (recalculée par la classe Commande)

    Commande ancienne;                         // e-mail : la commande avant la modification
    if (m_modificationCmd)
        ancienne.chercher(m_idCommandeForm);

    QString regle = C.verifier(m_statutInitialCmd);   // règles de gestion (classe Commande)
    if (regle.isEmpty())                              // plafond de crédit du client
        regle = C.verifierCredit(m_modificationCmd ? &ancienne : nullptr);
    if (!regle.isEmpty()) {
        Fenetre::warning(this, "Règle de gestion", regle);
        return;
    }
    if (C.getStatut() != m_statutInitialCmd && Commande::estVerrouillee(C.getStatut())) {
        const auto rep = Fenetre::question(
            this, "Confirmer", QString("La commande passera à « %1 » et ne pourra plus être modifiée.\n"
                                       "Continuer ?").arg(C.getStatut()));
        if (rep != QMessageBox::Yes) return;
    }

    const bool modification = m_modificationCmd;

    QString erreur;
    const bool test = modification ? C.modifier(&erreur) : C.ajouter(&erreur);
    if (!test) {
        Fenetre::critical(this, modification ? "Modification impossible" : "Commande non enregistrée",
                              "Opération non effectuée dans Oracle.\n\n" + erreur);
        return;
    }
    enregistrerGpsLivraison(C.getId(), m_gpsCmd);   // adresse choisie sur la carte (ou effacée si retapée)

    fermerFormulaireCommande();
    afficherCommandes();                       // Refresh (Actualiser)

    if (modification) {
        Sons::jouer(Sons::Commande);           // son : la commande est modifiée
        Fenetre::message(this, "Commande modifiée",
                         QString("La commande %1 de %2 a été modifiée.\nNet à payer : %3 DT TTC\nLivraison %4 : %5")
                             .arg(C.getId(), C.getClient(), montantCmd(totalTtcCmd(C)), C.getNumLivraison(), C.getLivreur()),
                         Fenetre::Succes);
    } else {
        // nouvelle commande ajoutée : UNIQUEMENT la guirlande + confettis + son (pas de fenêtre par-dessus)
        QString detail = QString("%1 · %2 · %3 DT TTC").arg(C.getId(), C.getClient(), montantCmd(totalTtcCmd(C)));
        if (!C.getLivreur().isEmpty()) detail += QString(" · livraison %1 : %2").arg(C.getNumLivraison(), C.getLivreur());
        const QDate jour = C.getDateLivraison();
        const QString arrivee = jour.isValid()
            ? QString::fromUtf8("Livraison prévue le %1").arg(QLocale(QLocale::French).toString(jour, "dddd d MMMM"))
            : QString::fromUtf8("Livraison à planifier");
        CamionCommande::lancer(ui->centralwidget, C.getId(), detail, arrivee);   // le camion Dar el san3aa part livrer
    }

    prevenirClient(C, ancienne, modification); // métier 5 : e-mail au client

    // nouveaux métiers : livrée depuis le formulaire -> signature du client
    if (C.getStatut() == "Livrée" && ancienne.getStatut() != "Livrée")
        signerCommande(C.getId());
}

// -----------------------------------------------------------------------------
// READ (détail) et DELETE
// -----------------------------------------------------------------------------
// --- CRUD (interface) - READ d'une commande : fiche détail (Commande::chercher()) avec la
//     livraison, les produits et leurs compositions ; boutons Modifier / Expédier / Étiquette.
void MainWindow::voirCommande(const QString &id)
{
    Commande C;
    if (!C.chercher(id)) {
        Fenetre::warning(this, "Commande introuvable",
                             QString("La commande %1 n'existe plus dans la base.").arg(id));
        afficherCommandes();
        return;
    }

    QDialog dlg(this);
    dlg.setWindowTitle(QString("Commande %1").arg(id));
    dlg.setStyleSheet(STYLE_DETAIL_CMD);
    dlg.resize(1120, 700);
    auto *racine = new QVBoxLayout(&dlg);
    racine->setContentsMargins(0, 0, 0, 16);
    racine->setSpacing(12);

    // en-tête
    auto *entete = new QFrame;
    entete->setObjectName("enteteDetail");
    entete->setFixedHeight(76);
    auto *layEntete = new QHBoxLayout(entete);
    layEntete->setContentsMargins(24, 10, 24, 10);
    auto *textes = new QVBoxLayout;
    auto *titre = new QLabel(QString("Commande %1").arg(id));
    titre->setObjectName("titreDetail");
    auto *sousTitre = new QLabel(QString("%1  ·  %2").arg(C.getClient(), C.getDate().toString("dd/MM/yyyy")));
    sousTitre->setObjectName("sousTitreDetail");
    textes->addWidget(titre);
    textes->addWidget(sousTitre);
    layEntete->addLayout(textes);
    layEntete->addStretch();
    layEntete->addWidget(badgeStatutCmd(C.getStatut()));
    layEntete->addWidget(badgePaiementCmd(C.getPaiement()));
    racine->addWidget(entete);

    // carte d'informations (clé / valeur)
    auto carte = [](const QString &section, const QList<QPair<QString, QWidget *>> &champs) {
        auto *f = new QFrame;
        f->setProperty("class", "carteDetail");
        auto *g = new QGridLayout(f);
        g->setContentsMargins(18, 12, 18, 14);
        g->setHorizontalSpacing(16);
        g->setVerticalSpacing(6);
        auto *t = new QLabel(section);
        t->setProperty("class", "sectionDetail");
        g->addWidget(t, 0, 0, 1, 2);
        int r = 1;
        for (const auto &c : champs) {
            auto *cle = new QLabel(c.first);
            cle->setProperty("class", "cleDetail");
            g->addWidget(cle, r, 0);
            g->addWidget(c.second, r, 1);
            ++r;
        }
        g->setColumnStretch(1, 1);
        return f;
    };
    auto valeur = [](const QString &texte) {
        auto *l = new QLabel(texte.isEmpty() ? QStringLiteral("—") : texte);
        l->setProperty("class", "valeurDetail");
        return l;
    };

    // corps : à gauche livraison + produits, à droite client + historique (nouveaux métiers)
    auto *corps = new QHBoxLayout;
    corps->setContentsMargins(0, 0, 20, 0);
    corps->setSpacing(0);
    auto *gauche = new QVBoxLayout;
    gauche->setSpacing(12);
    corps->addLayout(gauche, 3);

    auto *cartes = new QHBoxLayout;
    cartes->setContentsMargins(20, 0, 20, 0);
    cartes->setSpacing(12);
    cartes->addWidget(carte("Livraison " + C.getNumLivraison(),
                            { {"Adresse", valeur(C.getAdresse())},
                              {"Livreur", valeur(C.getLivreur())},
                              {"Date prévue", valeur(C.getDateLivraison().toString("dd/MM/yyyy"))},
                              {"Statut", badgeLivraisonCmd(C.getStatutLivraison())} }));
    gauche->addLayout(cartes);

    // produits (avec la composition de chaque paquet)
    auto *carteProduits = new QFrame;
    carteProduits->setProperty("class", "carteDetail");
    auto *layProduits = new QVBoxLayout(carteProduits);
    layProduits->setContentsMargins(18, 12, 18, 14);
    layProduits->setSpacing(8);
    auto *sectionProduits = new QLabel(texteIcone(":/icons/c_gift.png", QString("Produits (%1)").arg(C.getLignes().size())));
    sectionProduits->setProperty("class", "sectionDetail");
    layProduits->addWidget(sectionProduits);

    auto *defilement = new QScrollArea;
    defilement->setWidgetResizable(true);
    defilement->setFrameShape(QFrame::NoFrame);
    defilement->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *liste = new QWidget;
    liste->setObjectName("listeDetail");
    auto *layListe = new QVBoxLayout(liste);
    layListe->setContentsMargins(0, 0, 0, 0);
    layListe->setSpacing(10);
    for (const LigneCommande &l : C.getLignes()) {
        Produit p;
        const bool connu = p.charger(l.idProduit);
        const bool perso = connu && l.composition != p.composition();
        auto *ligne = new QHBoxLayout;
        ligne->setSpacing(12);
        auto *photo = new QLabel;
        photo->setFixedSize(44, 44);
        photo->setPixmap(vignetteCmd(connu ? p.image() : QString(), 44));
        auto *infos = new QVBoxLayout;
        infos->setSpacing(2);
        auto *nom = new QLabel(QString("%1  ×  %2 paquet(s)%3").arg(l.nom.toHtmlEscaped()).arg(l.quantite)
                                   .arg(perso ? "  <span style=\"color:#E2712B;font-size:11px;\">● personnalisé</span>"
                                              : QString()));
        nom->setProperty("class", "nomProduitDetail");
        auto *compo = new QLabel(QString("%1   (%2 pièces / paquet · %3 DT le paquet)")
                                     .arg(compositionLisible(l.composition)).arg(l.pieces())
                                     .arg(montantCmd(l.prix)));
        compo->setProperty("class", "compoDetail");
        infos->addWidget(nom);
        infos->addWidget(compo);
        auto *total = new QLabel(montantCmd(l.quantite * l.prix) + " DT");
        total->setProperty("class", "totalDetail");
        ligne->addWidget(photo);
        ligne->addLayout(infos, 1);
        ligne->addWidget(total);
        layListe->addLayout(ligne);
    }
    layListe->addStretch();
    defilement->setWidget(liste);
    layProduits->addWidget(defilement, 1);

    if (C.getRemise() > 0) {                   // nouveaux métiers : remise de fidélité
        auto *layRemise = new QHBoxLayout;
        auto *cleRemise = new QLabel(QString("Sous-total %1 DT  ·  remise fidélité %2 %")
                                         .arg(montantCmd(C.getTotalBrut())).arg(C.getRemise()));
        cleRemise->setProperty("class", "compoDetail");
        auto *valRemise = new QLabel("− " + montantCmd(C.getMontantRemise()) + " DT");
        valRemise->setStyleSheet("color:#13878A;font-weight:bold;");
        layRemise->addWidget(cleRemise);
        layRemise->addStretch();
        layRemise->addWidget(valRemise);
        layProduits->addLayout(layRemise);
    }
    auto *layTotal = new QHBoxLayout;
    auto *legende = new QLabel(QString("NET À PAYER TTC  (HT %1 DT + TVA %2 % + timbre)")
                                   .arg(montantCmd(C.getTotal())).arg(qRound(Produit::TAUX_TVA * 100)));
    legende->setProperty("class", "cleDetail");
    auto *grandTotal = new QLabel(montantCmd(totalTtcCmd(C)) + " DT");
    grandTotal->setObjectName("grandTotalDetail");
    layTotal->addWidget(legende);
    layTotal->addStretch();
    layTotal->addWidget(grandTotal);
    layProduits->addLayout(layTotal);

    // devis confirmé : ce qui manquait dans le stock (à fabriquer / à l'atelier / fabriqué)
    const QList<ArticleAFabriquer> aFabriquer = Fabrication::articles(id);
    const QString etatFabrication = Fabrication::etat(id);
    const QString numeroDevis = Devis::devisDeCommande(id);
    if (!aFabriquer.isEmpty() || !numeroDevis.isEmpty()) {
        QString texte;
        QString fond = "#E2EEE4", bord = "#3F7A58", couleur = "#3F7A58";
        if (!numeroDevis.isEmpty()) texte = QString("Commande créée à partir du devis <b>%1</b>. ").arg(numeroDevis);
        if (etatFabrication == "A") {
            fond = "#FBEADB"; bord = "#F4C29F"; couleur = "#B9561A";
            texte += QString("<b>Stock insuffisant</b> : il manque %1. Cliquez sur « Fabriquer » pour l'ordre de fabrication.")
                         .arg(Fabrication::resume(aFabriquer).toHtmlEscaped());
        } else if (etatFabrication == "F") {
            fond = "#F6EACB"; bord = "#C2861E"; couleur = "#C2861E";
            texte += QString("<b>En fabrication</b> à l'atelier (OF-%1) : %2. Le bon de livraison sera prêt quand l'atelier "
                             "aura fini.").arg(id, Fabrication::resume(aFabriquer).toHtmlEscaped());
        } else if (!aFabriquer.isEmpty()) {
            texte += QString("Fabriqué par l'atelier : %1. <b>Commande complète</b>.")
                         .arg(Fabrication::resume(aFabriquer, false).toHtmlEscaped());
        } else {
            texte += "Tous les paquets étaient en stock.";
        }
        auto *bandeau = new QLabel(texte);
        bandeau->setWordWrap(true);
        bandeau->setTextFormat(Qt::RichText);
        bandeau->setStyleSheet(QString("background:%1;border:1px solid %2;border-radius:10px;padding:8px 12px;color:%3;"
                                       "font-size:12px;").arg(fond, bord, couleur));
        auto *margeBandeau = new QHBoxLayout;
        margeBandeau->setContentsMargins(20, 0, 20, 0);
        margeBandeau->addWidget(bandeau);
        gauche->addLayout(margeBandeau);
    }

    auto *margeProduits = new QHBoxLayout;
    margeProduits->setContentsMargins(20, 0, 20, 0);
    margeProduits->addWidget(carteProduits);
    gauche->addLayout(margeProduits, 1);

    auto *droite = new QVBoxLayout;
    droite->setSpacing(12);
    droite->addWidget(carteClientDetail(C));
    droite->addWidget(timelineDetail(C), 1);
    corps->addLayout(droite, 2);
    racine->addLayout(corps, 1);

    // boutons : cycle de vie (annuler, étape suivante), modifier, fermer
    const QString statut = C.getStatut();
    const bool verrouillee = Commande::estVerrouillee(statut);
    QString action;                                    // choisie dans la fenêtre, exécutée après
    auto *boutons = new QHBoxLayout;
    boutons->setContentsMargins(20, 0, 20, 0);
    if (verrouillee) {
        auto *cadenas = new QLabel(statut == "Livrée"
                                       ? texteIcone(":/icons/c_lock.png", QString("Commande livrée le %1 : lecture seule")
                                             .arg(C.getDateLivraison().toString("dd/MM/yyyy")))
                                       : texteIcone(":/icons/c_lock.png", "Commande annulée : lecture seule"));
        cadenas->setObjectName("verrouDetail");
        boutons->addWidget(cadenas);
    } else {
        auto *annuler = new QPushButton("Annuler la commande");
        annuler->setObjectName("annulerDetail");
        annuler->setCursor(Qt::PointingHandCursor);
        boutons->addWidget(annuler);
        connect(annuler, &QPushButton::clicked, &dlg, [&] { action = "Annulée"; dlg.accept(); });
    }
    boutons->addStretch();
    if (!verrouillee) {
        auto *modifier = new QPushButton("Modifier");
        modifier->setObjectName("modifierDetail");
        modifier->setCursor(Qt::PointingHandCursor);
        boutons->addWidget(modifier);
        connect(modifier, &QPushButton::clicked, &dlg, [&] { action = "modifier"; dlg.accept(); });
        const QString suivante = Commande::etapeSuivante(statut);
        if (etatFabrication == "A") {             // devis confirmé, stock insuffisant
            auto *fabriquer = new QPushButton("  Fabriquer");
            fabriquer->setCursor(Qt::PointingHandCursor);
            fabriquer->setToolTip("Envoyer l'ordre de fabrication de ce qui manque à l'atelier");
            fabriquer->setStyleSheet("QPushButton{background:#E2712B;color:white;border:none;border-radius:8px;"
                                     "padding:7px 16px;font-weight:bold;}QPushButton:hover{background:#E2712B;}");
            boutons->addWidget(fabriquer);
            connect(fabriquer, &QPushButton::clicked, &dlg, [&] { action = "fabriquer"; dlg.accept(); });
        }
        auto *avancer = new QPushButton(suivante == "Livrée" ? "  Marquer livrée" : "  Expédier (En cours)");
        avancer->setIcon(QIcon(suivante == "Livrée" ? ":/icons/e_check.png" : ":/icons/e_arrow.png"));
        avancer->setCursor(Qt::PointingHandCursor);
        if (suivante == "En cours" && !etatFabrication.isEmpty()) {
            avancer->setEnabled(false);
            avancer->setToolTip("La commande attend la fabrication : elle partira quand l'atelier aura fini");
        }
        boutons->addWidget(avancer);
        connect(avancer, &QPushButton::clicked, &dlg, [&, suivante] { action = suivante; dlg.accept(); });
    }
    auto *etiquette = new QPushButton(iconeEtiquette(), "  Étiquette");
    etiquette->setObjectName("modifierDetail");
    etiquette->setCursor(Qt::PointingHandCursor);
    etiquette->setToolTip("Étiquette d'expédition avec code-barres (impression ou PDF)");
    boutons->insertWidget(1, etiquette);
    connect(etiquette, &QPushButton::clicked, &dlg, [&] { action = "etiquette"; dlg.accept(); });

    // ---- nouveaux métiers : bon de livraison PDF, signature, encaissement ----
    auto *bon = new QPushButton(QIcon(":/icons/e_pdf_teal.png"), "  Imprimer le bon de livraison");
    bon->setObjectName("modifierDetail");
    bon->setCursor(Qt::PointingHandCursor);
    bon->setToolTip("Bon de livraison A4 (PDF) avec QR code de suivi et signature du client");
    if (!etatFabrication.isEmpty() && statut == "Préparation") {   // devis confirmé : stock pas encore complet
        bon->setEnabled(false);
        bon->setToolTip("Le bon de livraison sera prêt quand les paquets qui manquent seront fabriqués");
    }
    if (statut == "Livrée") {                  // facture (cachet + signature de réception du client)
        auto *facture = new QPushButton(QIcon(":/icons/e_pdf_teal.png"), "  Facture");
        facture->setObjectName("modifierDetail");
        facture->setCursor(Qt::PointingHandCursor);
        facture->setToolTip(Commande::aSignature(id) ? "Facture A4 avec la signature du client et le cachet"
                                                     : "Facture A4 avec le cachet (pas encore de signature du client)");
        boutons->insertWidget(1, facture);
        connect(facture, &QPushButton::clicked, &dlg, [&] { action = "facture"; dlg.accept(); });
        auto *avoir = new QPushButton(QIcon(":/icons/e_pdf_teal.png"), "  Avoir");
        avoir->setObjectName("modifierDetail");
        avoir->setCursor(Qt::PointingHandCursor);
        avoir->setToolTip("Facture d'avoir AV-AAAA-NNNN : annuler tout ou partie de la facture\n"
                          "(retour de marchandise, erreur, remise accordée après la facture)");
        boutons->insertWidget(2, avoir);
        connect(avoir, &QPushButton::clicked, &dlg, [&] { action = "avoir"; dlg.accept(); });
    }
    boutons->insertWidget(2, bon);
    connect(bon, &QPushButton::clicked, &dlg, [&] { action = "bon"; dlg.accept(); });
    auto *preFacture = new QPushButton(QIcon(":/icons/e_pdf_teal.png"), "  Bon de commande");
    preFacture->setObjectName("modifierDetail");
    preFacture->setCursor(Qt::PointingHandCursor);
    preFacture->setToolTip("Bon de commande A4 (PDF) avec le QR code de suivi et le cachet du client : celui qui est envoyé par e-mail");
    boutons->insertWidget(2, preFacture);
    connect(preFacture, &QPushButton::clicked, &dlg, [&] { action = "prefacture"; dlg.accept(); });
    if ((statut == "Préparation" || statut == "En cours") && livreurDeCommande(id) > 0) {
        auto *livreur = new QPushButton(QIcon(":/icons/c_edit.png"), "  Page du livreur");
        livreur->setObjectName("modifierDetail");
        livreur->setCursor(Qt::PointingHandCursor);
        livreur->setToolTip("QR code pour le téléphone du livreur : il fait signer le client et note le paiement");
        boutons->insertWidget(3, livreur);
        connect(livreur, &QPushButton::clicked, &dlg, [&] { action = "livreur"; dlg.accept(); });
    }
    if (statut == "Livrée" && !Commande::aSignature(id)) {
        auto *signer = new QPushButton("  Faire signer");
        signer->setIcon(QIcon(":/icons/c_edit.png"));
        signer->setObjectName("modifierDetail");
        signer->setCursor(Qt::PointingHandCursor);
        boutons->insertWidget(3, signer);
        connect(signer, &QPushButton::clicked, &dlg, [&] { action = "signer"; dlg.accept(); });
    }
    if (statut != "Annulée" && (C.getPaiement() == "En attente" || C.getPaiement() == "À crédit")) {
        auto *encaisser = new QPushButton(QIcon(":/icons/c_card.png"),
                                          C.getPaiement() == "À crédit" ? "  Régler le crédit" : "  Encaisser");
        encaisser->setObjectName("modifierDetail");
        encaisser->setCursor(Qt::PointingHandCursor);
        encaisser->setToolTip(QString("Le client paie %1 DT TTC : le paiement passe à « Payé »").arg(montantCmd(totalTtcCmd(C))));
        boutons->insertWidget(boutons->count() - 1, encaisser);   // avant le ressort / les actions
        connect(encaisser, &QPushButton::clicked, &dlg, [&] { action = "encaisser"; dlg.accept(); });
    }
    auto *fermer = new QPushButton("Fermer");
    fermer->setObjectName(verrouillee ? QString() : QString("modifierDetail"));
    fermer->setCursor(Qt::PointingHandCursor);
    boutons->addWidget(fermer);
    racine->addLayout(boutons);
    connect(fermer, &QPushButton::clicked, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted || action.isEmpty()) return;
    if (action == "modifier") ouvrirFormulaireCommande(id);
    else if (action == "etiquette") imprimerEtiquette(id);
    else if (action == "bon") bonDeLivraisonPdf(this, C);
    else if (action == "fabriquer") fabriquerCommande(id);
    else if (action == "facture") imprimerFacture(id);
    else if (action == "avoir") etablirAvoir(id);
    else if (action == "prefacture") bonDeCommandePdf(this, C);
    else if (action == "signer") signerCommande(id);
    else if (action == "encaisser") encaisserCommande(id);
    else if (action == "livreur") afficherLienLivreur(this, C);
    else changerStatutCommande(id, action);
}

// Expédier (En cours), marquer livrée ou annuler, avec confirmation
// --- UPDATE du statut : Expédier, Marquer livrée ou Annuler (Commande::changerStatut()).
//     Le cycle de vie est contrôlé par la classe ; une annulation remet les paquets en stock.
void MainWindow::changerStatutCommande(const QString &id, const QString &nouveau)
{
    Commande C;
    if (!C.chercher(id)) {
        afficherCommandes();
        return;
    }
    QString question;
    if (nouveau == "En cours")
        question = QString("Expédier la commande %1 de %2 ?\n\n"
                           "Le client et les produits ne pourront plus être modifiés.").arg(id, C.getClient());
    else if (nouveau == "Livrée")
        question = QString("Confirmer la livraison de la commande %1 de %2 ?\n\n"
                           "La commande sera verrouillée (lecture seule).").arg(id, C.getClient());
    else
        question = QString("Annuler la commande %1 de %2 ?\n\n"
                           "Les paquets reviennent dans le stock. Cette action est définitive.").arg(id, C.getClient());
    // fenêtre commune (design/fenetres.cpp)
    if (!Fenetre::confirmer(this, "Statut de la commande", question,
                            nouveau == "Annulée" ? "Annuler la commande" : "Confirmer", nouveau == "Annulée", "Retour"))
        return;

    QString erreur, info;
    if (!C.changerStatut(nouveau, &erreur, &info)) {
        Fenetre::warning(this, "Statut non modifié", erreur);
        return;
    }
    afficherCommandes();
    if (C.chercher(id))                        // métier 6 : SMS au client (expédiée, livrée, annulée)
        m_sms->envoyer(C, nouveau);
    if (nouveau == "En cours")                 // expédiée : le BON DE LIVRAISON part tout seul par e-mail
        envoyerDocumentVente("bl", id, true);
    if (nouveau == "En cours")                 // expédiée : le livreur reçoit sa livraison par e-mail
        prevenirLivreur(id);
    Fenetre::information(this, "Statut de la commande",
                             QString("La commande %1 est maintenant « %2 ».%3")
                                 .arg(id, nouveau, info.isEmpty() ? QString() : "\n" + info));
    if (nouveau == "Livrée")                   // nouveaux métiers : le client signe à la réception
        signerCommande(id);
}

// Clic droit sur une commande : voir, modifier, étape suivante, annuler, supprimer
void MainWindow::menuCommande(const QPoint &pos)
{
    QTableWidget *t = ui->ordersTable;
    const int r = t->rowAt(pos.y());
    if (r < 0 || !t->item(r, 0)) return;
    const QString id = t->item(r, 0)->text();
    const QString statut = t->item(r, 4) ? t->item(r, 4)->data(Qt::UserRole).toString() : QString();

    QMenu menu(this);
    menu.setStyleSheet("QMenu{background:white;border:1px solid #EAE2D5;border-radius:8px;padding:6px;"
                       "font-family:'DS Manrope';font-size:12px;color:#16363A;}"
                       "QMenu::item{padding:7px 22px;border-radius:6px;}"
                       "QMenu::item:selected{background:#F3EDE3;color:#13878A;}"
                       "QMenu::item:disabled{color:#C4ECE2;}"
                       "QMenu::separator{height:1px;background:#F3EDE3;margin:4px 8px;}");
    menu.addAction("Voir le détail", this, [this, id] { voirCommande(id); });
    menu.addAction(iconeEtiquette(), "Étiquette d'expédition", this, [this, id] { imprimerEtiquette(id); });
    menu.addAction(QIcon(":/icons/e_pdf_teal.png"), "Bon de commande (PDF)", this, [this, id] {
        Commande c;
        if (c.chercher(id)) bonDeCommandePdf(this, c);
    });
    menu.addAction("Envoyer le bon de commande au client (e-mail)", this, [this, id] {
        Commande c;
        if (c.chercher(id)) m_mail->envoyer(c);   // bon de commande PDF joint + QR code de suivi
    });
    menu.addAction(QIcon(":/icons/e_pdf_teal.png"), "Bon de livraison (PDF)", this, [this, id] {
        Commande c;
        if (c.chercher(id)) bonDeLivraisonPdf(this, c);
    });
    const QString paiement = t->item(r, 5) ? t->item(r, 5)->data(Qt::UserRole).toString() : QString();
    if (statut != "Annulée" && (paiement == "En attente" || paiement == "À crédit"))
        menu.addAction(QIcon(":/icons/c_card.png"), paiement == "À crédit" ? "Régler le crédit" : "Encaisser le paiement",
                       this, [this, id] { encaisserCommande(id); });
    QAction *modifier = menu.addAction("Modifier", this, [this, id] { ouvrirFormulaireCommande(id); });
    modifier->setEnabled(!Commande::estVerrouillee(statut));
    menu.addSeparator();
    const QString suivante = Commande::etapeSuivante(statut);
    if (!suivante.isEmpty())
        menu.addAction(QIcon(suivante == "Livrée" ? ":/icons/e_check_teal.png" : ":/icons/e_arrow_teal.png"),
                       suivante == "Livrée" ? "Marquer livrée" : "Expédier (En cours)", this,
                       [this, id, suivante] { changerStatutCommande(id, suivante); });
    QAction *annuler = menu.addAction("Annuler la commande", this, [this, id] { changerStatutCommande(id, "Annulée"); });
    annuler->setEnabled(!Commande::estVerrouillee(statut));
    menu.addSeparator();
    QAction *supprimer = menu.addAction("Supprimer", this, [this, id] { supprimerCommande(id); });
    supprimer->setEnabled(Commande::peutSupprimer(statut));
    menu.exec(t->viewport()->mapToGlobal(pos));
}

// --- CRUD (interface) - DELETE : demande de confirmation, puis Commande::supprimer().
//     Le bouton Supprimer est grisé pour une commande En cours ou Livrée.
void MainWindow::supprimerCommande(const QString &id)
{
    Commande C;
    if (!C.chercher(id)) {
        afficherCommandes();
        return;
    }
    if (!Commande::peutSupprimer(C.getStatut())) {
        Fenetre::warning(this, "Suppression impossible",
                             C.getStatut() == "Livrée"
                                 ? QString("Une commande livrée reste dans l'historique : elle ne peut pas être supprimée.")
                                 : QString("La commande %1 est en cours de livraison : annulez-la d'abord.").arg(id));
        return;
    }
    // v49 : même fenêtre que partout (titre « Supprimer la commande ? », le nom surligné, action nommée)
    QString texte = QString("<span style=\"background:#C4ECE2;color:#0F6F74;font-weight:700;\">&nbsp;%1 · %2&nbsp;</span> "
                            "ira dans la corbeille des commandes : vous pourrez la restaurer.")
                        .arg(id, C.getClient().toHtmlEscaped());
    if (C.getStatut() != "Livrée" && C.getStatut() != "Annulée")
        texte += "<br><br>Les paquets commandés sont remis en stock (ils seront repris si vous la restaurez).";
    if (!Corbeille::confirmerAction(this, "Supprimer la commande ?", texte, "Supprimer la commande", true))
        return;

    QString erreur;
    bool test = Ctmp.supprimer(id, &erreur);   // appel de supprimer() via l'attribut Ctmp
    if (!test) {
        Fenetre::critical(this, "Suppression impossible",
                              "Suppression non effectuée dans Oracle.\n\n" + erreur);
        return;
    }
    afficherCommandes();                       // Refresh (Actualiser)
    majBoutonCorbeilleCmd();

    // notification « supprimée » : un clic dessus ouvre la corbeille pour la restaurer
    if (m_centreNotifs) {
        NotificationApp n;
        n.cle = QString("cmd-supprimee-%1-%2").arg(id).arg(QDateTime::currentSecsSinceEpoch());
        n.categorie = "alerte";
        n.titre = "Commande supprimée : " + id;
        n.message = QString("%1 · dans la corbeille, cliquer pour la restaurer").arg(C.getClient());
        n.module = "corbeille";
        n.cible = id;
        n.date = QDateTime::currentDateTime();
        m_centreNotifs->ajouter(n);
    }

    // on peut revenir en arrière tout de suite
    if (Fenetre::choisir(this, "Commande supprimée",
                         QString("La commande %1 de %2 est dans la corbeille.").arg(id, C.getClient()),
                         {"Annuler la suppression", "OK"}, Fenetre::Succes, 1) == 0)
        restaurerCommande(id);
}

// Restaure une commande de la corbeille (bouton, notification, « Annuler la suppression »)
bool MainWindow::restaurerCommande(const QString &id)
{
    QString nouvelId, erreur;
    if (!Commande::restaurer(id, &nouvelId, &erreur)) {
        Fenetre::warning(this, "Restauration impossible", erreur);
        return false;
    }
    afficherCommandes();
    majBoutonCorbeilleCmd();
    Fenetre::information(this, "Commande restaurée",
                             nouvelId == id
                                 ? QString("La commande %1 est revenue, exactement comme avant.").arg(id)
                                 : QString("La commande est revenue sous le numéro %1 (son ancien numéro %2 "
                                           "a été donné à une autre commande).").arg(nouvelId, id));
    return true;
}

void MainWindow::majBoutonCorbeilleCmd()
{
    if (!m_btnCorbeilleCmd) return;
    const int n = int(Commande::corbeille().size());
    Q_UNUSED(n);
    m_btnCorbeilleCmd->setText("Historique");
}

// HISTORIQUE (ancienne « Corbeille ») : deux onglets
//   « Ventes terminées » : commandes livrées dont la facture est faite (voir, imprimer / envoyer la facture)
//   « Supprimées »       : les commandes supprimées, avec « Restaurer » et « Supprimer définitivement ».
// Même présentation que la fiche détail d'une commande : bandeau dégradé, cartes blanches, badges.
void MainWindow::afficherCorbeilleCmd(bool terminees)
{
    auto mode = std::make_shared<bool>(terminees);
    QDialog dlg(this);
    dlg.setWindowTitle("Historique des commandes");
    dlg.resize(1000, 620);
    dlg.setStyleSheet(QString(STYLE_DETAIL_CMD) + R"(
        QFrame[class="ligneCorbeille"]{background:white;border:1px solid #EAE2D5;border-radius:14px;}
        QFrame[class="ligneCorbeille"]:hover{border:1px solid #DCD2C1;}
        QLabel[class="idCorbeille"]{color:#13878A;font-size:15px;font-weight:bold;}
        QLabel[class="clientCorbeille"]{color:#16363A;font-size:12px;}
        QLabel[class="infoCorbeille"]{color:#5AA29B;font-size:11px;}
        QLabel[class="montantCorbeille"]{color:#13878A;font-size:14px;font-weight:bold;}
        QPushButton#restaurerCorbeille{padding:7px 16px;border-radius:9px;}
        QPushButton#supprimerCorbeille{background:white;color:#B4432F;border:1px solid #F6E1DA;padding:7px 12px;
                                       border-radius:9px;}
        QPushButton#supprimerCorbeille:hover{background:#F6E1DA;}
        QPushButton:disabled{background:#F3EDE3;color:#5AA29B;border:1px solid #EAE2D5;}
        QLabel#videCorbeille{color:#5AA29B;font-size:14px;}
        QPushButton#factureHisto{background:white;color:#13878A;border:1px solid #DCD2C1;padding:7px 14px;border-radius:9px;
                                 font-weight:bold;}
        QPushButton#factureHisto:hover{background:#F3EDE3;}
    )");
    auto *racine = new QVBoxLayout(&dlg);
    racine->setContentsMargins(0, 0, 0, 16);
    racine->setSpacing(14);

    // ---- bandeau ----
    auto *entete = new QFrame;
    entete->setObjectName("enteteDetail");
    entete->setFixedHeight(80);
    auto *layEntete = new QHBoxLayout(entete);
    layEntete->setContentsMargins(24, 10, 24, 10);
    auto *icone = new QLabel;
    icone->setPixmap(DevisUi::icone("historique", Qt::white, 30));
    layEntete->addWidget(icone);
    layEntete->addSpacing(8);
    auto *textes = new QVBoxLayout;
    auto *titre = new QLabel("Historique des commandes");
    titre->setObjectName("titreDetail");
    auto *sousTitre = new QLabel;
    sousTitre->setObjectName("sousTitreDetail");
    textes->addWidget(titre);
    textes->addWidget(sousTitre);
    layEntete->addLayout(textes);
    layEntete->addStretch();
    racine->addWidget(entete);
    auto *onglets = new QHBoxLayout;
    onglets->setContentsMargins(20, 0, 20, 0);
    onglets->setSpacing(8);
    auto *ongletTerminees = new QPushButton;
    auto *ongletSupprimees = new QPushButton;
    onglets->addWidget(Gabarit::barreOnglets({ongletTerminees, ongletSupprimees}));   // v48 : même barre partout
    onglets->addStretch();
    racine->addLayout(onglets);

    // ---- liste (une carte par commande) ----
    auto *defilement = new QScrollArea;
    defilement->setWidgetResizable(true);
    defilement->setFrameShape(QFrame::NoFrame);
    auto *liste = new QWidget;
    liste->setObjectName("listeDetail");
    auto *layListe = new QVBoxLayout(liste);
    layListe->setContentsMargins(20, 0, 20, 0);
    layListe->setSpacing(10);
    defilement->setWidget(liste);
    racine->addWidget(defilement, 1);

    // ---- bas ----
    auto *bas = new QHBoxLayout;
    bas->setContentsMargins(20, 0, 20, 0);
    auto *vider = new QPushButton(QIcon(":/icons/c_trash.png"), "  Vider les supprimées");
    vider->setObjectName("annulerDetail");
    auto *fermer = new QPushButton("Fermer");
    fermer->setObjectName("modifierDetail");
    for (QPushButton *b : {vider, fermer}) b->setCursor(Qt::PointingHandCursor);
    bas->addWidget(vider);
    bas->addStretch();
    bas->addWidget(fermer);
    racine->addLayout(bas);
    connect(fermer, &QPushButton::clicked, &dlg, &QDialog::accept);

    std::function<void()> remplir;
    remplir = [&, layListe, sousTitre, vider, mode, ongletTerminees, ongletSupprimees] {
        while (QLayoutItem *item = layListe->takeAt(0)) {     // on vide la liste
            if (item->widget()) item->widget()->deleteLater();
            delete item;
        }
        const QVector<CommandeCorbeille> commandes = Commande::corbeille();
        QList<Vente> finies;                                  // ventes terminées : livrées, facture faite
        for (const Vente &v : Devis::ventes())
            if (v.statutCommande == "Livrée" && !v.idCommande.isEmpty()) finies << v;
        std::sort(finies.begin(), finies.end(), [](const Vente &a, const Vente &b) { return a.idCommande > b.idCommande; });
        ongletTerminees->setText(QString("Ventes terminées (%1)").arg(finies.size()));
        ongletSupprimees->setText(QString("Supprimées (%1)").arg(commandes.size()));
        Gabarit::choisirOnglet(*mode ? ongletTerminees : ongletSupprimees);
        vider->setVisible(!*mode);
        if (*mode) {
            double total = 0;
            for (const Vente &v : finies) total += v.total;
            sousTitre->setText(finies.isEmpty() ? QString("Aucune vente terminée pour l'instant")
                                                : QString("%1 vente(s) livrée(s) et facturée(s) · %2 DT")
                                                      .arg(finies.size()).arg(montantCmd(total)));
            if (finies.isEmpty()) {
                auto *vide = new QLabel("Les ventes arrivées à la facture apparaîtront ici.");
                vide->setObjectName("videCorbeille");
                vide->setAlignment(Qt::AlignCenter);
                layListe->addSpacing(60);
                layListe->addWidget(vide);
            }
            for (const Vente &v : finies) {
                auto *carte = new QFrame;
                carte->setProperty("class", "ligneCorbeille");
                auto *h = new QHBoxLayout(carte);
                h->setContentsMargins(18, 12, 14, 12);
                h->setSpacing(14);
                auto *gauche = new QVBoxLayout;
                gauche->setSpacing(2);
                auto *id = new QLabel(v.idCommande);
                id->setProperty("class", "idCorbeille");
                auto *client = new QLabel(v.client.toHtmlEscaped());
                client->setProperty("class", "clientCorbeille");
                gauche->addWidget(id);
                gauche->addWidget(client);
                h->addLayout(gauche);
                auto *milieu = new QVBoxLayout;
                milieu->setSpacing(2);
                auto *montant = new QLabel(montantCmd(v.total) + " DT");
                montant->setProperty("class", "montantCorbeille");
                auto *infos = new QLabel(QString("%1Commandée le %2 · facture %3%4")
                                             .arg(v.devis.isEmpty() ? QString() : "Devis " + v.devis + " · ",
                                                  v.dateCommande.toString("dd/MM/yyyy"), DevisUi::numeroFacture(v.idCommande),
                                                  v.remise.isEmpty() ? QString() : " · remise " + v.remise));
                infos->setProperty("class", "infoCorbeille");
                milieu->addWidget(montant);
                milieu->addWidget(infos);
                h->addLayout(milieu, 1);
                h->addWidget(badgeStatutCmd(v.statutCommande));
                h->addWidget(badgePaiementCmd(v.paiement));
                auto *facture = new QPushButton(DevisUi::iconeQt("facture", "#13878A"), "  Facture");
                facture->setObjectName("factureHisto");
                facture->setToolTip("Voir, imprimer ou envoyer la facture");
                auto *avoir = new QPushButton(DevisUi::iconeQt("facture", "#E2712B"), "  Avoir");
                avoir->setObjectName("factureHisto");
                avoir->setToolTip("Facture d'avoir : annuler tout ou partie de la facture\n"
                                  "(retour de marchandise, erreur, remise accordée après la facture)");
                auto *voir = new QPushButton("Voir");
                voir->setObjectName("restaurerCorbeille");
                for (QPushButton *b : {facture, avoir, voir}) b->setCursor(Qt::PointingHandCursor);
                h->addWidget(facture);
                h->addWidget(avoir);
                h->addWidget(voir);
                layListe->addWidget(carte);
                const QString idCmd = v.idCommande;
                connect(facture, &QPushButton::clicked, &dlg, [this, idCmd] { imprimerFacture(idCmd); });
                connect(avoir, &QPushButton::clicked, &dlg, [this, idCmd] { etablirAvoir(idCmd); });
                connect(voir, &QPushButton::clicked, &dlg, [this, &dlg, idCmd] { dlg.accept(); voirCommande(idCmd); });
            }
            layListe->addStretch();
            return;
        }
        sousTitre->setText(commandes.isEmpty()
                               ? QString("Aucune commande supprimée")
                               : QString("%1 commande%2 supprimée%2 · « Restaurer » la remet comme avant "
                                         "(stock, crédit, livreur, historique)")
                                     .arg(commandes.size()).arg(commandes.size() > 1 ? "s" : ""));
        vider->setEnabled(!commandes.isEmpty());

        if (commandes.isEmpty()) {
            auto *vide = new QLabel("Aucune commande supprimée.\nLes commandes supprimées apparaîtront ici.");
            vide->setObjectName("videCorbeille");
            vide->setAlignment(Qt::AlignCenter);
            layListe->addSpacing(60);
            layListe->addWidget(vide);
        }
        for (const CommandeCorbeille &e : commandes) {
            auto *carte = new QFrame;
            carte->setProperty("class", "ligneCorbeille");
            auto *h = new QHBoxLayout(carte);
            h->setContentsMargins(18, 12, 14, 12);
            h->setSpacing(14);

            auto *gauche = new QVBoxLayout;
            gauche->setSpacing(2);
            auto *id = new QLabel(e.id);
            id->setProperty("class", "idCorbeille");
            auto *client = new QLabel(e.client.toHtmlEscaped());
            client->setProperty("class", "clientCorbeille");
            gauche->addWidget(id);
            gauche->addWidget(client);
            h->addLayout(gauche);

            auto *milieu = new QVBoxLayout;
            milieu->setSpacing(2);
            auto *montant = new QLabel(montantCmd(e.montant) + " DT");
            montant->setProperty("class", "montantCorbeille");
            auto *infos = new QLabel(QString("Commandée le %1 · %2 article%3 · supprimée %4")
                                         .arg(e.date.toString("dd/MM/yyyy")).arg(e.nbProduits)
                                         .arg(e.nbProduits > 1 ? "s" : "")
                                         .arg(CentreNotifications::depuis(e.supprimeeLe)));
            infos->setProperty("class", "infoCorbeille");
            infos->setToolTip("Supprimée le " + e.supprimeeLe.toString("dd/MM/yyyy à HH:mm"));
            milieu->addWidget(montant);
            milieu->addWidget(infos);
            h->addLayout(milieu, 1);

            h->addWidget(badgeStatutCmd(e.statut));
            h->addWidget(badgePaiementCmd(e.paiement));

            auto *restaurer = new QPushButton("Restaurer");
            restaurer->setObjectName("restaurerCorbeille");
            auto *supprimer = new QPushButton(QIcon(":/icons/c_trash.png"), "");
            supprimer->setObjectName("supprimerCorbeille");
            supprimer->setToolTip("Supprimer définitivement (elle ne pourra plus être restaurée)");
            for (QPushButton *b : {restaurer, supprimer}) b->setCursor(Qt::PointingHandCursor);
            h->addWidget(restaurer);
            h->addWidget(supprimer);
            layListe->addWidget(carte);

            const QString idCmd = e.id;
            connect(restaurer, &QPushButton::clicked, &dlg, [&, idCmd] {
                if (restaurerCommande(idCmd)) QTimer::singleShot(0, &dlg, remplir);
            });
            connect(supprimer, &QPushButton::clicked, &dlg, [&, idCmd] {
                if (Fenetre::question(&dlg, "Supprimer définitivement",
                                          QString("Supprimer définitivement la commande %1 ?\n"
                                                  "Elle ne pourra plus être restaurée.").arg(idCmd))
                    != QMessageBox::Yes)
                    return;
                Commande::supprimerDefinitivement(idCmd);
                majBoutonCorbeilleCmd();
                QTimer::singleShot(0, &dlg, remplir);
            });
        }
        layListe->addStretch();
    };
    connect(vider, &QPushButton::clicked, &dlg, [&] {
        const QVector<CommandeCorbeille> commandes = Commande::corbeille();
        if (Fenetre::question(&dlg, "Vider les supprimées",
                                  QString("Supprimer définitivement les %1 commande(s) supprimée(s) ?\n"
                                          "Elles ne pourront plus être restaurées.").arg(commandes.size()))
            != QMessageBox::Yes)
            return;
        for (const CommandeCorbeille &e : commandes) Commande::supprimerDefinitivement(e.id);
        majBoutonCorbeilleCmd();
        QTimer::singleShot(0, &dlg, remplir);
    });
    connect(ongletTerminees, &QPushButton::clicked, &dlg, [&, mode] { *mode = true; remplir(); });
    connect(ongletSupprimees, &QPushButton::clicked, &dlg, [&, mode] { *mode = false; remplir(); });
    remplir();
    dlg.exec();
}

// -----------------------------------------------------------------------------
//  Clic sur une notification : on ouvre le module (et l'élément) concerné
// -----------------------------------------------------------------------------
void MainWindow::ouvrirNotification(const NotificationApp &n)
{
    if (n.module == "fabriquer") {             // devis confirmé, stock insuffisant : ordre de fabrication
        afficherModule(m_pageCommandes, ui->btnCommandes);
        fermerFormulaireCommande();
        afficherCommandes();
        const QString id = n.cible;
        QTimer::singleShot(50, this, [this, id] { fabriquerCommande(id); });
        return;
    }
#ifdef AVEC_FOURNISSEUR
    if (n.module == "achats") {                // achats aux fournisseurs : onglet « Achats » (page Fournisseurs)
        ui->btnFournisseurs->click();
        if (m_fournisseurs) QTimer::singleShot(0, this, [this] { m_fournisseurs->basculerAchats(true); });
        return;
    }
#endif
    if (n.module == "devis") {                 // devis envoyé / refusé : liste des devis (page Produits)
        ui->btnProduits->click();
        QTimer::singleShot(0, this, [this] { ouvrirListeDevis(); });
        return;
    }
    if (n.module == "production") {            // article très demandé : affecter un employé
        lancerProduction(n.cible.toInt());
        return;
    }
#ifdef AVEC_EQUIPEMENT
    if (n.module == "stock" && m_btnStock) {   // modules Stock et Atelier
        m_btnStock->click();
        if (n.cible == "achats" && m_pageStock) m_pageStock->ouvrirOnglet(1);   // à restocker : achats en cours
        return;
    }
    if (n.module == "atelier" && m_btnAtelier) {
        m_btnAtelier->click();
        if (m_pageAtelier && n.cible.toInt() > 0) m_pageAtelier->ouvrirDemande(n.cible.toInt());   // la demande
        return;
    }
    if (n.module == "entretiens") {           // demande d'entretien : planning d'entretien, la demande en évidence
        ui->btnEquipements->click();
        const int id = n.cible.toInt();
        QTimer::singleShot(80, this, [this, id] {
            PlanningDialog dialogue(this);
            dialogue.ouvrirDemande(id);
            dialogue.exec();
            actualiserEquipements();
        });
        return;
    }
#endif
    if (n.module == "corbeille") {             // commande supprimée : on ouvre la corbeille
        afficherModule(m_pageCommandes, ui->btnCommandes);
        QTimer::singleShot(0, this, [this] { afficherCorbeilleCmd(); });
        return;
    }
    if (n.module == "commandes" || n.module.isEmpty()) {
        afficherModule(m_pageCommandes, ui->btnCommandes);
        fermerFormulaireCommande();
        afficherCommandes();
        QTimer::singleShot(0, this, [this] { placerElementsCommandes(); });
        const QString id = n.cible;
        if (id.startsWith("CMD-"))
            QTimer::singleShot(50, this, [this, id] { voirCommande(id); });
        return;
    }
    // autres modules : même effet qu'un clic dans la sidebar
    const QHash<QString, QPushButton *> boutons = {
        {"clients", ui->btnClients},           {"produits", ui->btnProduits},
        {"fournisseurs", ui->btnFournisseurs}, {"equipements", ui->btnEquipements},
        {"employes", ui->btnEmployes}};
    if (QPushButton *b = boutons.value(n.module))
        b->click();
}

// #############################################################################
//  PARTIE 5 : export Excel / PDF
// #############################################################################


// =============================================================================
// MODULE COMMANDE : export Excel / PDF (action rapide « Exporter »)
//                   et statistiques par statut (clic sur le graphique de répartition)
// =============================================================================

// #############################################################################
//  EXPORT EXCEL (.xlsx) ou PDF : statuts coches + nombre de commandes par mois
// #############################################################################
// Un fichier .xlsx est une archive zip de fichiers XML : on l'ecrit directement
// (pas besoin d'Excel installe). Une feuille par statut.
namespace {

struct FeuilleExcel
{
    QString nom;
    QStringList entetes;
    QList<int> largeurs;
    QList<QVariantList> lignes;     // QString, double (montant), int (nombre) ou QDate
    bool parMois = false;           // feuille « Commandes par mois » : total = SUM(B) et SUM(C)
};

QString xmlTexte(const QString &s) { return s.toHtmlEscaped(); }

QString celluleExcel(int col, int ligne) { return QString(QChar('A' + col)) + QString::number(ligne); }

QByteArray feuilleXml(const FeuilleExcel &f)
{
    // styles (voir stylesXml) : 1 en-tete, 2 montant, 3 date, 4 total montant, 5 texte gras
    QString x = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
                "<sheetViews><sheetView workbookViewId=\"0\"><pane ySplit=\"1\" topLeftCell=\"A2\" "
                "activePane=\"bottomLeft\" state=\"frozen\"/></sheetView></sheetViews><cols>";
    for (int c = 0; c < f.largeurs.size(); ++c)
        x += QString("<col min=\"%1\" max=\"%1\" width=\"%2\" customWidth=\"1\"/>").arg(c + 1).arg(f.largeurs[c]);
    x += "</cols><sheetData>";

    auto texte = [](int col, int ligne, const QString &v, int style) {
        return QString("<c r=\"%1\" t=\"inlineStr\" s=\"%2\"><is><t xml:space=\"preserve\">%3</t></is></c>")
            .arg(celluleExcel(col, ligne)).arg(style).arg(xmlTexte(Langue::trSansMarques(v)));   // module Langue
    };

    x += "<row r=\"1\">";
    for (int c = 0; c < f.entetes.size(); ++c)
        x += texte(c, 1, f.entetes[c], 1);
    x += "</row>";

    const QDate origineExcel(1899, 12, 30);
    int ligne = 2;
    double somme = 0;
    for (const QVariantList &valeurs : f.lignes) {
        x += QString("<row r=\"%1\">").arg(ligne);
        for (int c = 0; c < valeurs.size(); ++c) {
            const QVariant &v = valeurs[c];
            if (v.typeId() == QMetaType::Double) {
                x += QString("<c r=\"%1\" s=\"2\"><v>%2</v></c>").arg(celluleExcel(c, ligne)).arg(v.toDouble(), 0, 'f', 3);
                somme += v.toDouble();
            } else if (v.typeId() == QMetaType::Int) {
                x += QString("<c r=\"%1\"><v>%2</v></c>").arg(celluleExcel(c, ligne)).arg(v.toInt());
            } else if (v.typeId() == QMetaType::QDate) {
                if (v.toDate().isValid())
                    x += QString("<c r=\"%1\" s=\"3\"><v>%2</v></c>").arg(celluleExcel(c, ligne))
                             .arg(origineExcel.daysTo(v.toDate()));
            } else {
                x += texte(c, ligne, v.toString(), 0);
            }
        }
        x += "</row>";
        ++ligne;
    }

    x += QString("<row r=\"%1\">").arg(ligne + 1);
    x += texte(0, ligne + 1, "Total", 5);
    if (f.parMois) {
        // total des commandes (B) et des montants (C) de tous les mois
        int nombre = 0;
        for (const QVariantList &valeurs : f.lignes) nombre += valeurs.value(1).toInt();
        if (f.lignes.isEmpty()) {
            x += QString("<c r=\"%1\" s=\"5\"><v>0</v></c>").arg(celluleExcel(1, ligne + 1));
            x += QString("<c r=\"%1\" s=\"4\"><v>0</v></c>").arg(celluleExcel(2, ligne + 1));
        } else {
            x += QString("<c r=\"%1\" s=\"5\"><f>SUM(B2:B%2)</f><v>%3</v></c>")
                     .arg(celluleExcel(1, ligne + 1)).arg(ligne - 1).arg(nombre);
            x += QString("<c r=\"%1\" s=\"4\"><f>SUM(C2:C%2)</f><v>%3</v></c>")
                     .arg(celluleExcel(2, ligne + 1)).arg(ligne - 1).arg(somme, 0, 'f', 3);
        }
        x += "</row></sheetData></worksheet>";
        return x.toUtf8();
    }

    // ligne de total : nombre de commandes + somme des montants (formule Excel)
    x += texte(1, ligne + 1, QString("%1 commande(s)").arg(f.lignes.size()), 5);
    if (f.lignes.isEmpty())
        x += QString("<c r=\"%1\" s=\"4\"><v>0</v></c>").arg(celluleExcel(3, ligne + 1));
    else
        x += QString("<c r=\"%1\" s=\"4\"><f>SUM(D2:D%2)</f><v>%3</v></c>")
                 .arg(celluleExcel(3, ligne + 1)).arg(ligne - 1).arg(somme, 0, 'f', 3);
    x += "</row></sheetData></worksheet>";
    return x.toUtf8();
}

QByteArray stylesXml()
{
    return "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
           "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
           "<numFmts count=\"1\"><numFmt numFmtId=\"164\" formatCode=\"#,##0.000\"/></numFmts>"
           "<fonts count=\"3\">"
           "<font><sz val=\"11\"/><name val=\"Calibri\"/></font>"
           "<font><b/><sz val=\"11\"/><color rgb=\"FFFFFFFF\"/><name val=\"Calibri\"/></font>"
           "<font><b/><sz val=\"11\"/><color rgb=\"FF087D82\"/><name val=\"Calibri\"/></font>"
           "</fonts>"
           "<fills count=\"3\"><fill><patternFill patternType=\"none\"/></fill>"
           "<fill><patternFill patternType=\"gray125\"/></fill>"
           "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF087D82\"/><bgColor indexed=\"64\"/></patternFill></fill>"
           "</fills>"
           "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
           "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
           "<cellXfs count=\"6\">"
           "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
           "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\"/>"
           "<xf numFmtId=\"164\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\"/>"
           "<xf numFmtId=\"14\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\"/>"
           "<xf numFmtId=\"164\" fontId=\"2\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\" applyFont=\"1\"/>"
           "<xf numFmtId=\"0\" fontId=\"2\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyFont=\"1\"/>"
           "</cellXfs>"
           "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>"
           "</styleSheet>";
}

[[maybe_unused]] bool ecrireXlsx(const QString &chemin, const QList<FeuilleExcel> &feuilles, QString *erreur)
{
    QString types = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                    "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                    "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                    "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
                    "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>";
    QString classeur = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                       "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                       "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><sheets>";
    QString liens = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
    for (int i = 1; i <= feuilles.size(); ++i) {
        types += QString("<Override PartName=\"/xl/worksheets/sheet%1.xml\" ContentType=\"application/"
                         "vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>").arg(i);
        classeur += QString("<sheet name=\"%1\" sheetId=\"%2\" r:id=\"rId%2\"/>").arg(xmlTexte(feuilles[i - 1].nom)).arg(i);
        liens += QString("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/"
                         "relationships/worksheet\" Target=\"worksheets/sheet%1.xml\"/>").arg(i);
    }
    types += "</Types>";
    classeur += "</sheets></workbook>";
    liens += QString("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/"
                     "relationships/styles\" Target=\"styles.xml\"/></Relationships>").arg(feuilles.size() + 1);

    QZipWriter zip(chemin);
    if (zip.status() != QZipWriter::NoError) {
        if (erreur) *erreur = "Impossible de créer le fichier (est-il ouvert dans Excel ?).";
        return false;
    }
    zip.setCompressionPolicy(QZipWriter::AutoCompress);
    zip.addFile("[Content_Types].xml", types.toUtf8());
    zip.addFile("_rels/.rels", QByteArray(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
        "officeDocument\" Target=\"xl/workbook.xml\"/></Relationships>"));
    zip.addFile("xl/workbook.xml", classeur.toUtf8());
    zip.addFile("xl/_rels/workbook.xml.rels", liens.toUtf8());
    zip.addFile("xl/styles.xml", stylesXml());
    for (int i = 0; i < feuilles.size(); ++i)
        zip.addFile(QString("xl/worksheets/sheet%1.xml").arg(i + 1), feuilleXml(feuilles[i]));
    zip.close();
    if (zip.status() != QZipWriter::NoError) {
        if (erreur) *erreur = "Erreur pendant l'écriture du fichier.";
        return false;
    }
    return true;
}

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

// Feuille « Commandes par mois » faite a partir des commandes exportees
// (meme statut que l'export ; les mois sans commande sont a 0)
FeuilleExcel feuilleParMois(const FeuilleExcel &commandes)
{
    FeuilleExcel f;
    f.nom = "Commandes par mois";
    f.entetes = QStringList{"Mois", "Nombre de commandes", "Montant total (DT)"};
    f.largeurs = {18, 22, 20};
    f.parMois = true;

    QMap<QDate, QPair<int, double>> parMois;      // 1er du mois -> (nombre, montant), trie par date
    for (const QVariantList &l : commandes.lignes) {
        const QDate d = l.value(2).toDate();
        if (!d.isValid()) continue;
        auto &m = parMois[QDate(d.year(), d.month(), 1)];
        m.first += 1;
        m.second += l.value(3).toDouble();
    }
    if (parMois.isEmpty()) return f;

    const QLocale fr(QLocale::French);
    for (QDate d = parMois.firstKey(); d <= parMois.lastKey(); d = d.addMonths(1)) {
        const auto m = parMois.value(d);
        QString nomMois = fr.toString(d, "MMMM yyyy");
        nomMois[0] = nomMois[0].toUpper();
        f.lignes.append(QVariantList{nomMois, m.first, m.second});
    }
    return f;
}

// Meme contenu que l'Excel, en PDF (A4 paysage) : un tableau par feuille cochee
[[maybe_unused]] bool ecrirePdf(const QString &chemin, const QList<FeuilleExcel> &feuilles, QString *erreur)
{
    const QLocale fr(QLocale::French);
    auto montant = [&fr](double v) { return fr.toString(v, 'f', 3); };

    QString html = PdfMaison::entete("Commandes", QString("Exporté le %1").arg(QDate::currentDate().toString("dd/MM/yyyy")),
                                     "Dar el san3aa  ·  Atelier de confection — commandes et ventes");
    for (int i = 0; i < feuilles.size(); ++i) {
        const FeuilleExcel &f = feuilles[i];
        html += QString("<h3%1><font color=\"#13878A\">%2</font></h3>")
                    .arg(i > 0 ? " style=\"page-break-before:always\"" : "", f.nom.toHtmlEscaped());
        html += "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"5\"><tr bgcolor=\"#13878A\">";
        for (const QString &e : f.entetes)
            html += "<th align=\"left\"><font color=\"white\">" + e.toHtmlEscaped() + "</font></th>";
        html += "</tr>";

        double somme = 0;
        int nombre = 0;
        for (int r = 0; r < f.lignes.size(); ++r) {
            html += QString("<tr bgcolor=\"%1\">").arg(PdfMaison::fondLigne(r));
            const QVariantList &valeurs = f.lignes[r];
            for (const QVariant &v : valeurs) {
                QString texte;
                QString align = "left";
                if (v.typeId() == QMetaType::Double) { texte = montant(v.toDouble()); align = "right"; somme += v.toDouble(); }
                else if (v.typeId() == QMetaType::Int) { texte = QString::number(v.toInt()); align = "right"; nombre += v.toInt(); }
                else if (v.typeId() == QMetaType::QDate) texte = v.toDate().toString("dd/MM/yyyy");
                else texte = v.toString().toHtmlEscaped();
                html += QString("<td align=\"%1\">%2</td>").arg(align, texte);
            }
            html += "</tr>";
        }
        if (f.lignes.isEmpty())
            html += QString("<tr><td colspan=\"%1\"><i>Aucune commande.</i></td></tr>").arg(f.entetes.size());

        // ligne de total (comme dans l'Excel)
        html += "<tr bgcolor=\"#F3EDE3\">";
        for (int c = 0; c < f.entetes.size(); ++c) {
            QString texte;
            QString align = "left";
            if (c == 0) texte = "Total";
            else if (f.parMois && c == 1) { texte = QString::number(nombre); align = "right"; }
            else if (f.parMois && c == 2) { texte = montant(somme); align = "right"; }
            else if (!f.parMois && c == 1) texte = QString("%1 commande(s)").arg(f.lignes.size());
            else if (!f.parMois && c == 3) { texte = montant(somme); align = "right"; }
            html += QString("<td align=\"%1\"><b><font color=\"#13878A\">%2</font></b></td>").arg(align, texte);
        }
        html += "</tr></table>";
    }
    html += PdfMaison::pied();

    QTextDocument document;
    document.setDefaultFont(QFont("DS Manrope", 8));
    document.setHtml(Langue::html(html));

    QPrinter imprimante(QPrinter::HighResolution);
    imprimante.setOutputFormat(QPrinter::PdfFormat);
    imprimante.setOutputFileName(chemin);
    imprimante.setPageSize(QPageSize(QPageSize::A4));
    imprimante.setPageOrientation(QPageLayout::Landscape);
    imprimante.setPageMargins(QMarginsF(12, 12, 12, 12), QPageLayout::Millimeter);
    document.print(&imprimante);

    if (!QFileInfo(chemin).exists() || QFileInfo(chemin).size() == 0) {
        if (erreur) *erreur = "Impossible d'écrire le PDF (est-il ouvert dans un autre programme ?).";
        return false;
    }
    return true;
}

} // namespace

// =============================================================================
//  METIER 8 : EXPORT EXCEL / PDF (action rapide « Exporter »)
// -----------------------------------------------------------------------------
//  L'utilisateur choisit les statuts à exporter et le format :
//    - Excel (.xlsx) : une feuille par statut + une feuille « commandes par mois », écrite
//      directement (un .xlsx est un zip de fichiers XML) : Excel n'a pas besoin d'être installé ;
//    - PDF : le même contenu mis en page (QPdfWriter).
// =============================================================================
void MainWindow::on_quickExportCmd_clicked()
{
    // Même page « Imprimer » que Produits : aperçu à gauche, Réglages à droite, format PDF / PNG /
    // imprimante / Excel (l'aperçu montre le fichier Excel tel qu'il s'ouvrira).
    auto *contenu = new QComboBox;
    contenu->addItem("Toutes les commandes", QString());
    for (int i = 1; i < ui->filterStatus->count(); ++i)
        contenu->addItem(ui->filterStatus->itemText(i), ui->filterStatus->itemText(i));
    contenu->addItem("Nombre de commandes par mois", QStringLiteral("__mois__"));
    const int filtre = ui->filterStatus->currentIndex();
    if (filtre > 0 && filtre < contenu->count() - 1) contenu->setCurrentIndex(filtre);

    auto creer = [contenu](QString *resume) -> std::shared_ptr<ProduitInterface::DocumentImprimable> {
        const QLocale fr(QLocale::French);
        auto montant = [&fr](double v) { return fr.toString(v, 'f', 3); };
        const QString choix = contenu->currentData().toString();
        const QString date = QDate::currentDate().toString("dd/MM/yyyy");
        if (choix == "__mois__") {
            const FeuilleExcel f = feuilleParMois(feuilleCommandes("Toutes les commandes", QString()));
            QList<TableauImprimable::Ligne> lignes;
            int n = 0;
            double somme = 0;
            for (const QVariantList &l : f.lignes) {
                n += l.value(1).toInt();
                somme += l.value(2).toDouble();
                lignes << TableauImprimable::Ligne{{l.value(0).toString(), QColor("#13878A"), true},
                                                   {QString::number(l.value(1).toInt())},
                                                   {montant(l.value(2).toDouble())}};
            }
            auto doc = std::make_shared<TableauImprimable>(
                "Commandes par mois", "Dar el san3aa  ·  Atelier de confection — commandes et ventes",
                QString("Édité le %1").arg(date), QList<TableauImprimable::Colonne>{{"Mois", 40}, {"Commandes", 25, true}, {"Montant (DT)", 35, true}},
                lignes, QString("Total : %1 commande(s) · %2 DT").arg(n).arg(montant(somme)));
            *resume = QString("<b>%1 mois</b> · %2 page(s) A4").arg(lignes.size()).arg(doc->nombrePages());
            return doc;
        }
        const FeuilleExcel f = feuilleCommandes(contenu->currentText(), choix);
        QList<TableauImprimable::Ligne> lignes;
        double somme = 0;
        for (const QVariantList &l : f.lignes) {
            somme += l.value(3).toDouble();
            const QString statut = l.value(4).toString();
            const QColor c = statut == "Annulée" ? QColor("#B4432F") : statut == "Livrée" ? QColor("#13878A") : QColor("#E2712B");
            lignes << TableauImprimable::Ligne{{l.value(0).toString(), QColor("#13878A"), true},
                                               {l.value(1).toString()},
                                               {l.value(2).toDate().toString("dd/MM/yyyy")},
                                               {montant(l.value(3).toDouble())},
                                               {statut, c, true},
                                               {l.value(5).toString()},
                                               {l.value(7).toString().isEmpty() ? QStringLiteral("—") : l.value(7).toString()},
                                               {l.value(8).toDate().isValid() ? l.value(8).toDate().toString("dd/MM/yyyy") + "\n" + l.value(9).toString()
                                                                              : l.value(9).toString()}};
        }
        auto doc = std::make_shared<TableauImprimable>(
            contenu->currentText(), "Dar el san3aa  ·  Atelier de confection — commandes et ventes",
            QString("Édité le %1   ·   %2 commande(s)").arg(date).arg(lignes.size()),
            QList<TableauImprimable::Colonne>{{"N°", 10}, {"Client", 18}, {"Date", 11}, {"Montant (DT)", 13},
                                              {"Statut", 12}, {"Paiement", 11}, {"Livreur", 12}, {"Livraison", 13}},
            lignes, QString("Total : %1 commande(s) · %2 DT").arg(lignes.size()).arg(montant(somme)));
        *resume = QString("<b>%1 commande(s)</b> · %2 page(s) A4<br>Client, date, montant, statut, paiement et livraison.")
                      .arg(lignes.size()).arg(doc->nombrePages());
        return doc;
    };
    ouvrirImpressionListe(ui->pageCommandes, "Imprimer les commandes",
                          "Aperçu, nombre d'exemplaires et format : PDF, PNG, imprimante ou Excel.",
                          QString("%1 commande(s)").arg(ui->ordersTable->rowCount()),
                          {ProduitInterface::creerChamp("Contenu", contenu)}, creer, "commandes_dar_el_san3aa");
}

// #############################################################################
//  PARTIE 6 : NOUVEAUX MÉTIERS
//    QR code (générateur intégré), crédit + plafond, fidélité, prévisions de stock,
//    composition habituelle, villes, historique, signature, bon de livraison,
//    serveur de suivi (page ouverte par le QR code) + confirmation de réception par le client
// #############################################################################

// =============================================================================
//  QR CODE du module Commande (voir qrcode.h)
//  Étapes : 1) texte -> bits (mode octets)   2) blocs + Reed-Solomon
//           3) motifs fixes (repères, alignement, synchronisation)
//           4) placement en zigzag   5) meilleur masque   6) informations de format
// =============================================================================



namespace {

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

// =============================================================================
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
// =============================================================================



namespace {

// ---- seuils de fidélité (commandes LIVRÉES du client) ----
const int SEUIL_ARGENT_NB = 3;          // commandes
const double SEUIL_ARGENT_DT = 1500.0;  // ou montant total
const int SEUIL_OR_NB = 6;
const double SEUIL_OR_DT = 5000.0;
const double REMISE_ARGENT = 3.0;       // %
const double REMISE_OR = 5.0;           // %

QString dt(double v) { return QLocale(QLocale::French).toString(v, 'f', 3); }

} // namespace

// #############################################################################
//  1) PAIEMENT À CRÉDIT + PLAFOND
// #############################################################################
//  Règles :
//   - « À crédit » : la commande n'est pas payée tout de suite, son montant s'ajoute
//     à la dette du client (CLIENTS.CREDIT) ;
//   - refusé si le client n'a pas de plafond (PLAFOND = 0) ou si la dette dépasserait le plafond ;
//   - une commande annulée ou supprimée libère le crédit ; « Encaisser » le rembourse.
CreditClient Commande::creditClient(const QString &idClient)
{
    CreditClient c;
    QSqlQuery q;
    q.prepare("SELECT NVL(PLAFOND, 0), NVL(CREDIT, 0) FROM CLIENTS WHERE ID = :id");
    q.bindValue(":id", idClient);
    if (q.exec() && q.next()) {
        c.plafond = q.value(0).toDouble();
        c.credit = q.value(1).toDouble();
    }
    return c;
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
    q.prepare("UPDATE CLIENTS SET CREDIT = GREATEST(0, CREDIT + :d) WHERE ID = :id");
    q.bindValue(":d", delta);
    q.bindValue(":id", idClient);
    return q.exec();
}

QString Commande::verifierCredit(const Commande *ancienne) const
{
    const double nouveau = impactCredit(paiement, statut, getTotal());
    if (nouveau <= 0) return QString();
    if (idClient.isEmpty())
        return "Le paiement « À crédit » demande un client enregistré (table CLIENTS).";

    const CreditClient cc = creditClient(idClient);
    if (cc.plafond <= 0)
        return QString("%1 n'a pas de plafond de crédit (CLIENTS.PLAFOND = 0) :\n"
                       "le paiement « À crédit » n'est pas autorisé pour ce client.").arg(client);

    // la dette actuelle contient déjà cette commande si elle était à crédit pour le même client
    const double dejaCompte = (ancienne && ancienne->idClient == idClient)
        ? impactCredit(ancienne->paiement, ancienne->statut, ancienne->getTotal()) : 0.0;
    const double apres = cc.credit - dejaCompte + nouveau;
    if (apres > cc.plafond + 0.0005)
        return QString("Plafond de crédit dépassé pour %1 :\n\n"
                       "   crédit actuel :      %2 DT\n"
                       "   + cette commande :   %3 DT\n"
                       "   = %4 DT  >  plafond %5 DT\n\n"
                       "Crédit encore disponible : %6 DT.\n"
                       "Choisissez un autre paiement ou réduisez la commande.")
            .arg(client, dt(cc.credit - dejaCompte), dt(nouveau), dt(apres), dt(cc.plafond),
                 dt(qMax(0.0, cc.plafond - cc.credit + dejaCompte)));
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
    const double credit = impactCredit(paiement, statut, getTotal());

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
    if (!db.commit()) return false;

    const QString avant = paiement;
    paiement = "Payé";
    journaliser(id, "Paiement", credit > 0
                                    ? QString("Crédit réglé : %1 DT encaissés").arg(dt(credit))
                                    : QString("Paiement encaissé : %1 DT TTC (%2 → Payé)").arg(dt(ttcDepuisHt(getTotal())), avant));
    return true;
}

// #############################################################################
//  5) FIDÉLITÉ : niveau du client et remise automatique
// #############################################################################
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
        f.nbCommandes = q.value(0).toInt();
        f.totalAchats = q.value(1).toDouble();
    }
    if (f.nbCommandes >= SEUIL_OR_NB || f.totalAchats >= SEUIL_OR_DT) {
        f.niveau = "Or";
        f.remiseNiveau = REMISE_OR;
    } else if (f.nbCommandes >= SEUIL_ARGENT_NB || f.totalAchats >= SEUIL_ARGENT_DT) {
        f.niveau = "Argent";
        f.remiseNiveau = REMISE_ARGENT;
    }
    Q_UNUSED(date);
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

// #############################################################################
//  7) HISTORIQUE (timeline) de la commande
// #############################################################################
//  Pas de table en plus : l'historique est un attribut de la commande (COMMANDE.HISTORIQUE),
//  une ligne par événement :   2026-11-14 10:30|Statut|Commande expédiée (en cours de livraison)
//  Si la colonne est pleine (4000 octets), les événements les plus anciens sont retirés.
namespace {
const QString FORMAT_DATE_HISTORIQUE = "yyyy-MM-dd HH:mm";
const int TAILLE_MAX_HISTORIQUE = 3900;     // octets (VARCHAR2(4000), accents = 2 octets)
}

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

// #############################################################################
//  3) PRÉVISION DE RUPTURE DE STOCK
// #############################################################################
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

// #############################################################################
//  4) COMPOSITION HABITUELLE DU CLIENT
// #############################################################################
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

// #############################################################################
//  6) RÉPARTITION GÉOGRAPHIQUE
// #############################################################################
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

// #############################################################################
//  8) SIGNATURE DU CLIENT
// #############################################################################
QString Commande::cheminSignature(const QString &id)
{
    return QCoreApplication::applicationDirPath() + "/signatures/" + id + ".png";
}

bool Commande::aSignature(const QString &id)
{
    return QFile::exists(cheminSignature(id));
}

// #############################################################################
//  2) QR CODE DE SUIVI : texte lu par le téléphone du client
// #############################################################################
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
                         dt(ttcDepuisHt(getTotal())), paiement);
    QByteArray octets = t.toUtf8();
    if (octets.size() > 200)                          // trop long pour le QR : l'essentiel
        octets = QString("Dar el San3aa %1 : %2, livraison %3").arg(id, statut, date).toUtf8();
    return octets;
}

// #############################################################################
//  2 bis) SERVEUR DE SUIVI (page web ouverte par le QR code)
// #############################################################################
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
                repondre(s, *recu);
            });
        }
    });
    journalEnvoi(QString("Serveur de suivi démarré : http://%1:%2/").arg(m_ip).arg(m_port));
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

// -----------------------------------------------------------------------------
//  TUNNEL : rend la page de suivi accessible depuis INTERNET (le client est chez lui, en 4G...)
//    - suivi_url.txt : une adresse fixe (ngrok « static domain », serveur...) -> utilisée telle quelle
//    - sinon cloudflared.exe (Cloudflare Quick Tunnel, gratuit, sans compte) : il donne une adresse
//      https://xxxx.trycloudflare.com qui renvoie vers http://127.0.0.1:8088 sur ce PC.
//  Le PC doit rester allumé avec l'application ouverte : c'est lui qui lit Oracle et répond.
// -----------------------------------------------------------------------------
// tunnel internet (cloudflared) : false = jamais lancé ni téléchargé ; true pour le remettre
static constexpr bool TUNNEL_ACTIF = false;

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

    // 2) tunnel Cloudflare : DÉSACTIVÉ (adresses trycloudflare non fiables). Les liens marchent sur le Wi-Fi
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
    QObject::connect(tunnel, &QProcess::readyRead, tunnel, [this, tunnel, annoncee] {
        static const QRegularExpression reUrl("https://[-a-z0-9]+\\.trycloudflare\\.com");
        const QString sortie = QString::fromUtf8(tunnel->readAll());
        // diagnostic : erreurs, avertissements et enregistrement dans envois_clients.log
        for (const QString &ligne : sortie.split('\n', Qt::SkipEmptyParts))
            if (ligne.contains(" ERR ") || ligne.contains(" WRN ") || ligne.contains("Registered")
                || ligne.contains("protocol") || ligne.contains("error", Qt::CaseInsensitive))
                journalEnvoi("cloudflared : " + ligne.trimmed().left(240));
        const QRegularExpressionMatch m = reUrl.match(sortie);
        if (m.hasMatch() && annoncee->isEmpty()) *annoncee = m.captured(0);
        if (!annoncee->isEmpty() && m_urlPublique.isEmpty() && sortie.contains("Registered tunnel connection")) {
            m_urlPublique = *annoncee;
            journalEnvoi("Suivi : tunnel internet prêt " + m_urlPublique);
        }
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
    if (morceaux.value(0) == "d") {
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
                   "<style>body{margin:0;font-family:'DS Manrope';background:#FAF6EF;color:#16363A}"
                   "header{background:#13878A;color:#fff;padding:22px 18px}h1{margin:0;font-family:'DS Playfair'; font-size:22px}"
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
                        .arg(echapper(l.nom)).arg(l.quantite).arg(l.quantite > 1 ? "s" : "").arg(dt(l.quantite * l.prix));
    if (c.getRemise() > 0)
        produits += QString("<tr class='remise'><td colspan='2'>Remise fidélité %1 %</td><td class='d'>− %2 DT</td></tr>")
                        .arg(c.getRemise()).arg(dt(c.getMontantRemise()));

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
        blocBon = QStringLiteral(
            "<div class='carte'><h2>Signer le bon de commande</h2>"
            "<div class='info'>Téléversez l'image de votre <b>cachet et signature</b> (scan ou photo sur papier blanc). "
            "Seules les images PNG ou JPEG de 2 Mo au maximum sont acceptées.</div>"
            "<input type='file' id='fic' accept='image/png,image/jpeg' style='margin-top:12px;width:100%'>"
            "<img id='apercu' alt='' style='display:none;max-width:100%;max-height:160px;margin-top:10px;"
            "border:1px solid #EAE2D5;border-radius:8px'>"
            "<div class='btns'><button type='button' id='envoiBon' disabled>Envoyer la signature</button></div></div>"
            "<script>(function(){"
            "var f=document.getElementById('fic'),a=document.getElementById('apercu'),b=document.getElementById('envoiBon'),d=null;"
            "f.onchange=function(){d=null;b.disabled=true;a.style.display='none';var x=f.files[0];if(!x)return;"
            "if(x.type!=='image/png'&&x.type!=='image/jpeg'){alert('Seule une image PNG ou JPEG est acceptée.');f.value='';return;}"
            "if(x.size>2097152){alert('Image trop lourde : 2 Mo au maximum.');f.value='';return;}"
            "var r=new FileReader();r.onload=function(){d=r.result;a.src=d;a.style.display='block';b.disabled=false;};"
            "r.readAsDataURL(x);};"
            "b.onclick=function(){if(!d)return;b.disabled=true;b.textContent='Envoi...';"
            "fetch('@@LIENBON@@',{method:'POST',headers:{'Content-Type':'text/plain'},body:d})"
            ".then(function(r){return r.text();})"
            ".then(function(t){if(t==='OK'){location.href=location.pathname+'?bon=1';}"
            "else{alert(t);b.disabled=false;b.textContent='Envoyer la signature';}})"
            ".catch(function(){alert('Connexion impossible, réessayez.');b.disabled=false;b.textContent='Envoyer la signature';});};"
            "})();</script>");
        blocBon.replace("@@LIENBON@@", lienBon);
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
        "<title>Suivi %1</title><style>"
        "*{box-sizing:border-box}body{margin:0;font-family:'DS Manrope';background:#FAF6EF;color:#16363A}"
        "header{background:#13878A;color:#fff;padding:20px 18px 26px}header h1{margin:0;font-size:20px;letter-spacing:.5px}"
        "header .num{font-family:'DS Playfair'; font-size:28px;font-weight:700;margin-top:8px}header small{opacity:.85}"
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
             c.getDateLivraison().toString("dd/MM/yyyy"), produits, dt(totalTtcCmd(c)), echapper(c.getPaiement()), suivi,
             QDateTime::currentDateTime().toString("dd/MM/yyyy à HH:mm"));
    // ajoutés après les .arg() : le JavaScript et le bandeau ne doivent pas être lus comme des %1, %2...
    page.replace("@@BANDEAU@@", bandeau.isEmpty() ? QString() : QString("<div class='ok'><svg width='16' height='16' viewBox='0 0 24 24' style='vertical-align:-3px;margin-right:6px'><path d='M4 12.5l5 5L20 6.5' fill='none' stroke='currentColor' stroke-width='3' stroke-linecap='round' stroke-linejoin='round'/></svg>%1</div>").arg(bandeau));
    page.replace("@@BON@@", blocBon);
    page.replace("@@CONFIRMATION@@", confirmation);
    page.replace("@@MENTIONS@@", echapper(Entreprise::mentionsLegales()) + "<br>" + echapper(MENTION_DONNEES_PERSO.arg(Entreprise::EMAIL)));
    return page;
}

namespace {

// Zone où le client signe avec la souris (ou un stylet)
class ZoneSignature : public QWidget
{
public:
    explicit ZoneSignature(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedSize(560, 220);
        setCursor(Qt::CrossCursor);
        setAttribute(Qt::WA_StaticContents);
    }
    bool vide() const { return m_trait.isEmpty(); }
    void effacer()
    {
        m_trait = QPainterPath();
        update();
    }
    // image de la signature (fond blanc), pour le PDF
    QImage image() const
    {
        QImage img(size() * 2, QImage::Format_ARGB32);
        img.fill(Qt::white);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(2, 2);
        p.setPen(QPen(QColor("#0F6F74"), 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(m_trait);
        return img;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), Qt::white);
        p.setPen(QPen(QColor("#C4ECE2"), 1, Qt::DashLine));
        p.drawLine(30, height() - 50, width() - 30, height() - 50);   // ligne de signature
        p.setPen(QColor("#5AA29B"));
        Langue::drawText(p, QRect(30, height() - 44, width() - 60, 20), Qt::AlignLeft, "Signez ici");
        p.setPen(QPen(QColor("#E4EFEA"), 1));
        p.drawRect(rect().adjusted(0, 0, -1, -1));
        p.setPen(QPen(QColor("#0F6F74"), 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(m_trait);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        m_trait.moveTo(e->position());
        m_trait.lineTo(e->position() + QPointF(0.1, 0.1));   // un point si on ne bouge pas
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!(e->buttons() & Qt::LeftButton)) return;
        m_trait.lineTo(e->position());
        update();
    }

private:
    QPainterPath m_trait;
};

} // namespace

bool demanderSignatureClient(QWidget *parent, const Commande &c)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(QString("Signature du client - %1").arg(c.getId()));
    dlg.setStyleSheet("QDialog{background:#FAF6EF;}"
                      "QLabel{color:#16363A;font-family:'DS Manrope';}"
                      "QPushButton{background:#13878A;color:white;border:none;border-radius:7px;padding:9px 18px;"
                      "font-weight:bold;}"
                      "QPushButton:hover{background:#13878A;}"
                      "QPushButton[secondaire=\"true\"]{background:#F3EDE3;color:#13878A;}");
    int paquets = 0;
    for (const LigneCommande &l : c.getLignes()) paquets += l.quantite;

    auto *titre = new QLabel("<b style='font-size:16px;'>Réception de la commande</b>");
    auto *texte = new QLabel(QString("Je soussigné(e) <b>%1</b> reconnais avoir reçu la commande <b>%2</b> "
                                     "(%3 paquet%4, %5 DT) en bon état.")
                                 .arg(c.getClient().toHtmlEscaped(), c.getId()).arg(paquets)
                                 .arg(paquets > 1 ? "s" : "").arg(dt(totalTtcCmd(c)) + " TTC"));
    texte->setWordWrap(true);
    auto *zone = new ZoneSignature;
    auto *effacer = new QPushButton("Effacer");
    auto *plusTard = new QPushButton("Plus tard");
    auto *valider = new QPushButton("Valider la signature");
    effacer->setProperty("secondaire", true);
    plusTard->setProperty("secondaire", true);
    for (QPushButton *b : {effacer, plusTard, valider}) b->setCursor(Qt::PointingHandCursor);

    auto *boutons = new QHBoxLayout;
    boutons->addWidget(effacer);
    boutons->addStretch();
    boutons->addWidget(plusTard);
    boutons->addWidget(valider);
    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(22, 18, 22, 16);
    lay->setSpacing(12);
    lay->addWidget(titre);
    lay->addWidget(texte);
    lay->addWidget(zone, 0, Qt::AlignHCenter);
    lay->addLayout(boutons);

    QObject::connect(effacer, &QPushButton::clicked, &dlg, [zone] { zone->effacer(); });
    QObject::connect(plusTard, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(valider, &QPushButton::clicked, &dlg, [&] {
        if (zone->vide()) {
            Fenetre::warning(&dlg, "Signature", "Le client n'a pas encore signé.");
            return;
        }
        dlg.accept();
    });
    if (dlg.exec() != QDialog::Accepted) return false;

    const QString chemin = Commande::cheminSignature(c.getId());
    QDir().mkpath(QFileInfo(chemin).absolutePath());
    if (!zone->image().save(chemin, "PNG")) {
        Fenetre::warning(parent, "Signature", "La signature n'a pas pu être enregistrée :\n" + chemin);
        return false;
    }
    Commande::journaliser(c.getId(), "Signature", "Bon de livraison signé par " + c.getClient());
    return true;
}

// #############################################################################
//  8 bis) BON DE LIVRAISON (PDF A4)
// #############################################################################
void bonDeLivraisonPdf(QWidget *parent, const Commande &c)
{
    const QString chemin = QFileDialog::getSaveFileName(parent, Langue::tr("Enregistrer le bon de livraison"),
                                                        QString("bon_livraison_%1.pdf").arg(c.getId()),
                                                        "PDF (*.pdf)");
    if (chemin.isEmpty()) return;

    QPdfWriter pdf(chemin);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
    pdf.setResolution(300);
    pdf.setTitle(QString("Bon de livraison %1").arg(c.getNumLivraison()));
    {
        QPainter p(&pdf);
        dessinerBonLivraison(p, QSizeF(pdf.width(), pdf.height()), c);
    }

    if (Fenetre::question(parent, "Bon de livraison",
                              QString("Bon de livraison enregistré :\n%1\n\nL'ouvrir maintenant ?").arg(chemin))
        == QMessageBox::Yes)
        QDesktopServices::openUrl(QUrl::fromLocalFile(chemin));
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
        const QStringList valeurs = {l.nom, compo, QString::number(l.quantite), dt(l.prix), dt(l.quantite * l.prix)};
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
        ligneTotal("Sous-total", dt(c.getTotalBrut()) + " DT", false, fonce);
        ligneTotal(QString("Remise fidélité (%1 %)").arg(c.getRemise()), "- " + dt(c.getMontantRemise()) + " DT",
                   false, QColor("#13878A"));
    }
    ligneTotal("Total HT", dt(c.getTotal()) + " DT", false, fonce);
    ligneTotal(QString("TVA %1 %").arg(qRound(Produit::TAUX_TVA * 100)), dt(tvaCmd(c)) + " DT", false, fonce);
    ligneTotal("Timbre fiscal", dt(Produit::TIMBRE_FISCAL) + " DT", false, fonce);
    p.fillRect(QRectF(1080, y, 920, 80), clair);
    ligneTotal("NET À PAYER TTC", dt(totalTtcCmd(c)) + " DT", true, fonce);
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

// #############################################################################
//  BON DE COMMANDE (envoyé au client par e-mail, avec le QR code de suivi)
//  Exactement la présentation de la pré-facture du module Produits (PreFactureImprimable) :
//  bandeau dégradé + logo + bande orange, cadres Émetteur / Client, tableau à en-tête arrondi,
//  récapitulatif Total HT / TVA 19 % / timbre, encadré Total TTC, cadre « Cachet et signature ».
//  Ici le client est rempli, le tableau contient tous les produits de la commande, et le cadre
//  « Cachet et signature » affiche l'image téléversée par l'entreprise cliente (page de suivi).
// #############################################################################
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
    auto dtv = [](double v) { return dt(v) + " DT"; };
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

// -----------------------------------------------------------------------------
//  CACHET ET SIGNATURE DU BON DE COMMANDE (téléversés par l'entreprise cliente)
//  Fichier : signatures/BC-CMD-004.png (aucune table : la base n'est pas modifiée)
// -----------------------------------------------------------------------------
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

void bonDeCommandePdf(QWidget *parent, const Commande &c)
{
    const QString chemin = QFileDialog::getSaveFileName(parent, Langue::tr("Enregistrer le bon de commande"),
                                                        QString("bon_de_commande_%1.pdf").arg(c.getId()), "PDF (*.pdf)");
    if (chemin.isEmpty()) return;
    if (genererBonDeCommandePdf(c, chemin).isEmpty()) {
        Fenetre::warning(parent, "Bon de commande", "Le PDF n'a pas pu être créé :\n" + chemin);
        return;
    }
    if (Fenetre::question(parent, "Bon de commande",
                              QString("Bon de commande enregistré :\n%1\n\nL'ouvrir maintenant ?").arg(chemin))
        == QMessageBox::Yes)
        QDesktopServices::openUrl(QUrl::fromLocalFile(chemin));
}

// #############################################################################
//  FENÊTRE : branchement des nouveaux métiers dans la page Commandes
// #############################################################################
namespace {

QString compositionCourte(const QMap<QString, int> &compo)
{
    QStringList morceaux;
    for (const QString &taille : Produit::TAILLES)
        if (compo.value(taille) > 0) morceaux << QString("%1 %2").arg(taille).arg(compo.value(taille));
    return morceaux.join(" · ");
}

QString couleurNiveau(const QString &niveau)
{
    if (niveau == "Or") return "#C2861E";
    if (niveau == "Argent") return "#8C918A";
    return "#E2712B";                                   // Bronze
}

} // namespace

// ---- 1) encaisser : En attente / À crédit -> Payé ----
void MainWindow::encaisserCommande(const QString &id)
{
    Commande c;
    if (!c.chercher(id)) {
        afficherCommandes();
        return;
    }
    const bool credit = c.getPaiement() == "À crédit";
    QString mode;                               // Espèces / Chèque · n° ... / Virement ... / Traite ...
    if (!choisirModePaiement(this, c, &mode)) return;

    QString erreur;
    if (!c.encaisser(&erreur)) {
        Fenetre::warning(this, "Paiement", erreur);
        return;
    }
    enregistrerModePaiement(id, mode);
    Commande::journaliser(id, "Paiement", "Mode de règlement : " + mode);
    afficherCommandes();
    const CreditClient cc = Commande::creditClient(c.getIdClient());
    Fenetre::information(this, "Paiement",
                             QString("Commande %1 : paiement « Payé ».%2").arg(id,
                                 credit ? QString("\nCrédit restant de %1 : %2 DT sur %3 DT.")
                                              .arg(c.getClient(), dt(cc.credit), dt(cc.plafond))
                                        : QString()));
}

// ---- 8) signature du client, puis bon de livraison signé ----
void MainWindow::signerCommande(const QString &id)
{
    Commande c;
    if (!c.chercher(id)) return;
    if (!demanderSignatureClient(this, c)) return;
    envoyerFacture(id, true);                  // facture signée envoyée au client (module Produits)
    // fenêtre commune (design/fenetres.cpp) : 0 = Plus tard, 1 = Bon de livraison, 2 = Facture
    const int rep = Fenetre::choisir(this, "Signature enregistrée",
                                     QString("La signature de %1 est enregistrée.\nLa facture signée est envoyée au client "
                                             "par e-mail.\n\nImprimer maintenant ?").arg(c.getClient()),
                                     {"Plus tard", "Bon de livraison", "Facture"}, Fenetre::Succes, 2);
    if (rep == 2) imprimerFacture(id);
    else if (rep == 1) bonDeLivraisonPdf(this, c);
}

// ---- 1 + 5) formulaire : fidélité, remise et crédit du client choisi ----
void MainWindow::majInfosClientCmd()
{
    const QString idClient = ui->comboClientCmd->currentIndex() >= 0 ? ui->comboClientCmd->currentData().toString()
                                                                     : QString();
    m_creditClientCmd = idClient.isEmpty() ? CreditClient() : Commande::creditClient(idClient);
    if (idClient.isEmpty()) {
        m_remiseCmd = 0;
        m_infoRemiseCmd.clear();
        if (m_infoClientCmd) m_infoClientCmd->setToolTip(QString());
        return;
    }
    const FideliteClient f = Commande::fideliteClient(idClient, ui->dateCommandeCmd->date());
    // mêmes règles que Commande::modifier : la remise ne change pas si le client reste le même
    const bool figee = m_modificationCmd
                       && (!Commande::produitsModifiables(m_statutInitialCmd) || idClient == m_idClientInitialCmd);
    m_remiseCmd = figee ? m_remiseInitialeCmd : f.remise();

    const QString niveau = QString("<span style='color:%1;font-weight:bold;'>%2</span>")
                               .arg(couleurNiveau(f.niveau), f.niveau);
    if (figee && m_remiseCmd > 0)
        m_infoRemiseCmd = "fixée à la création";
    else if (m_remiseCmd > 0)
        m_infoRemiseCmd = QString("fidélité %1").arg(niveau);
    else
        m_infoRemiseCmd = QString("Fidélité %1 · %2").arg(niveau, f.prochainNiveau());
    if (m_infoClientCmd)
        m_infoClientCmd->setToolTip(QString("%1 commande(s) livrée(s) · %2 DT d'achats\n%3")
                                        .arg(f.nbCommandes).arg(dt(f.totalAchats), f.prochainNiveau()));
}

// ---- 4) ligne du formulaire : composition habituelle du client ----
void MainWindow::majSuggestionLigneCmd(LigneProduitCmd &l)
{
    l.compositionSuggeree.clear();
    if (!l.suggestion) return;
    const int i = l.produit->currentIndex();
    const QString idClient = ui->comboClientCmd->currentIndex() >= 0 ? ui->comboClientCmd->currentData().toString()
                                                                     : QString();
    if (i >= 0 && i < m_produitsCmd.size() && !idClient.isEmpty()) {
        const Produit &p = m_produitsCmd[i];
        int nb = 0;
        const QMap<QString, int> reco = Commande::compositionHabituelle(idClient, p.id(), p.composition(), &nb);
        if (!reco.isEmpty() && reco != p.composition()) {
            int pieces = 0;
            for (int v : reco) pieces += v;
            l.compositionSuggeree = reco;
            l.suggestion->setText("✦ Habitude du client : " + compositionCourte(reco));
            l.suggestion->setToolTip(QString("Calculé sur %1 paquet(s) personnalisé(s) déjà commandé(s) par ce client\n"
                                             "(même produit ou même catégorie), ramené à %2 pièces.\n"
                                             "Cliquer pour appliquer cette composition.").arg(nb).arg(pieces));
        }
    }
    l.suggestion->setVisible(!l.compositionSuggeree.isEmpty() && compositionLigneCmd(l) != l.compositionSuggeree);
}

// ---- 1 + 5) détail : carte « Client » (fidélité + crédit) ----
QWidget *MainWindow::carteClientDetail(const Commande &C)
{
    auto *f = new QFrame;
    f->setProperty("class", "carteDetail");
    auto *lay = new QVBoxLayout(f);
    lay->setContentsMargins(18, 12, 18, 14);
    lay->setSpacing(6);
    auto *titre = new QLabel("Client");
    titre->setProperty("class", "sectionDetail");
    lay->addWidget(titre);

    const FideliteClient fid = Commande::fideliteClient(C.getIdClient());
    auto *niveau = new QLabel(QString("<span style='color:%1;font-size:15px;font-weight:bold;'>%2</span>"
                                      "&nbsp;&nbsp;<span style='color:#4B6461;'>%3 commande(s) livrée(s) · %4 DT</span>")
                                  .arg(couleurNiveau(fid.niveau), fid.niveau).arg(fid.nbCommandes).arg(dt(fid.totalAchats)));
    niveau->setTextFormat(Qt::RichText);
    lay->addWidget(niveau);
    auto *prochain = new QLabel("Prochain palier : " + fid.prochainNiveau());
    prochain->setProperty("class", "compoDetail");
    prochain->setWordWrap(true);
    lay->addWidget(prochain);

    const CreditClient cc = Commande::creditClient(C.getIdClient());
    if (cc.plafond > 0) {
        auto *cle = new QLabel(QString("Crédit : %1 DT sur %2 DT").arg(dt(cc.credit), dt(cc.plafond)));
        cle->setProperty("class", "cleDetail");
        auto *barre = new QProgressBar;
        barre->setRange(0, 1000);
        const double taux = cc.credit / cc.plafond;
        barre->setValue(int(qBound(0.0, taux, 1.0) * 1000));
        barre->setTextVisible(false);
        barre->setFixedHeight(8);
        barre->setStyleSheet(QString("QProgressBar{background:#F3EDE3;border:none;border-radius:4px;}"
                                     "QProgressBar::chunk{background:%1;border-radius:4px;}")
                                 .arg(taux >= 0.9 ? "#B4432F" : taux >= 0.7 ? "#E2712B" : "#13878A"));
        lay->addSpacing(4);
        lay->addWidget(cle);
        lay->addWidget(barre);
    } else {
        auto *sans = new QLabel("Pas de crédit autorisé (plafond = 0)");
        sans->setProperty("class", "compoDetail");
        lay->addWidget(sans);
    }
    return f;
}

// ---- 7) détail : historique (timeline) de la commande + signature ----
QWidget *MainWindow::timelineDetail(const Commande &C)
{
    auto *f = new QFrame;
    f->setProperty("class", "carteDetail");
    auto *lay = new QVBoxLayout(f);
    lay->setContentsMargins(18, 12, 18, 14);
    lay->setSpacing(8);
    auto *titre = new QLabel("Historique de la commande");
    titre->setProperty("class", "sectionDetail");
    lay->addWidget(titre);

    QVector<EvenementCommande> evts = Commande::historique(C.getId());
    if (evts.isEmpty()) {                     // commande créée avant l'historique : on reconstitue l'essentiel
        evts.append({QDateTime(C.getDate(), QTime(0, 0)), "Création", "Commande enregistrée"});
        if (C.getStatut() != "Préparation")
            evts.append({QDateTime(), "Statut", "Statut actuel : " + C.getStatut()});
    }
    static const QHash<QString, QString> couleurs = {
        {"Création", "#087D82"}, {"Statut", "#2B7FB0"}, {"Paiement", "#1E8E5A"},
        {"Livraison", "#A87A00"}, {"Produits", "#D9640F"}, {"Signature", "#6A4FA3"},
        {"Devis", "#FF751F"}, {"Stock", "#C0392B"}, {"Atelier", "#2E8B57"}, {"Facture", "#006B70"}};   // devis (module Produits)

    auto *defilement = new QScrollArea;
    defilement->setWidgetResizable(true);
    defilement->setFrameShape(QFrame::NoFrame);
    auto *liste = new QWidget;
    liste->setObjectName("listeDetail");
    auto *layListe = new QVBoxLayout(liste);
    layListe->setContentsMargins(0, 0, 4, 0);
    layListe->setSpacing(0);
    for (int i = 0; i < evts.size(); ++i) {
        const EvenementCommande &e = evts[i];
        const QString couleur = couleurs.value(e.action, "#1DA19F");
        QString quand;
        if (e.date.isValid())
            quand = e.date.time() == QTime(0, 0) ? e.date.toString("dd/MM/yyyy") : e.date.toString("dd/MM/yyyy HH:mm");
        // pastille + trait vertical (sauf pour le dernier événement)
        auto *ligne = new QWidget;
        auto *h = new QHBoxLayout(ligne);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(10);
        auto *colonne = new QVBoxLayout;
        colonne->setSpacing(0);
        auto *point = new QLabel;
        point->setFixedSize(12, 12);
        point->setStyleSheet(QString("background:%1;border-radius:6px;").arg(couleur));
        colonne->addWidget(point, 0, Qt::AlignHCenter);
        auto *trait = new QFrame;
        trait->setFixedWidth(2);
        trait->setStyleSheet(i + 1 < evts.size() ? "background:#F3EDE3;" : "background:transparent;");
        colonne->addWidget(trait, 1, Qt::AlignHCenter);
        h->addLayout(colonne);
        auto *texte = new QLabel(QString("<b style='color:%1;'>%2</b>&nbsp;&nbsp;"
                                         "<span style='color:#5AA29B;font-size:11px;'>%3</span><br>"
                                         "<span style='color:#16363A;'>%4</span>")
                                     .arg(couleur, e.action.toHtmlEscaped(), quand, e.detail.toHtmlEscaped()));
        texte->setTextFormat(Qt::RichText);
        texte->setWordWrap(true);
        texte->setContentsMargins(0, 0, 0, 10);
        h->addWidget(texte, 1);
        layListe->addWidget(ligne);
    }
    layListe->addStretch();
    defilement->setWidget(liste);
    lay->addWidget(defilement, 1);

    // cachet du bon de commande + signature à la réception (si le client les a donnés)
    const QList<QPair<QString, QString>> signatures = {
        {"Bon de commande : cachet et signature", Commande::cheminSignatureBon(C.getId())},
        {"Signature à la réception", Commande::cheminSignature(C.getId())}};
    for (const auto &s : signatures) {
        const QPixmap image(s.second);
        if (image.isNull()) continue;
        auto *cle = new QLabel(s.first);
        cle->setProperty("class", "cleDetail");
        auto *vue = new QLabel;
        vue->setPixmap(image.scaled(240, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        vue->setStyleSheet("background:white;border:1px solid #EAE2D5;border-radius:6px;padding:4px;");
        lay->addWidget(cle);
        lay->addWidget(vue, 0, Qt::AlignLeft);
    }
    return f;
}

// #############################################################################
//  PAIEMENT, LIVREUR, FACTURE, CLIENT
//   1. Mode de règlement (Espèces, Chèque, Virement, Traite, Carte / e-dinar) noté dans
//      COMMANDE.MODE_PAIEMENT, avec la référence (n° de chèque, banque...). Espèces au-delà de
//      SEUIL_ESPECES_CMD : l'identité du payeur (CIN ou matricule fiscal) est obligatoire.
//   2. Page du LIVREUR sur son téléphone : il fait signer le client devant lui (preuve de
//      livraison), note qui a reçu le colis, les réserves éventuelles et l'argent encaissé.
//   3. FACTURE : numéro chronologique FA-AAAA-NNNN (jamais réutilisé), MF du client,
//      somme en toutes lettres (la facture elle-même est dessinée par le module Produits).
//   4. Client : CLIENT_INFOS.MATRICULE_FISCAL et CLIENT_INFOS.ACCORD_MARKETING (SMS commerciaux).
// #############################################################################

// Paiement en espèces d'un professionnel au-delà de 5 000 DT : amende fiscale pour le payeur,
// et le vendeur doit déclarer l'identité du payeur (CIN / MF). On la demande donc toujours.
static constexpr double SEUIL_ESPECES_CMD = 5000.0;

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
            .arg(dt(montantTtc), dt(SEUIL_ESPECES_CMD));
    return QString();
}

// texte enregistré : « Chèque · n° 1234567 · BIAT » / « Espèces · payeur CIN 01234567 »
static QString texteModePaiement(const QString &mode, const QString &reference, const QString &identite)
{
    QString t = mode;
    if (!reference.trimmed().isEmpty()) t += " · " + reference.trimmed();
    if (!identite.trimmed().isEmpty()) t += " · payeur " + identite.trimmed();
    return t;
}

bool choisirModePaiement(QWidget *parent, const Commande &c, QString *mode)
{
    const double ttc = totalTtcCmd(c);
    QDialog dlg(parent);
    dlg.setWindowTitle(c.getPaiement() == "À crédit" ? "Régler le crédit" : "Encaisser le paiement");
    auto *form = new QFormLayout(&dlg);
    auto *titre = new QLabel(QString("<b>%1</b> paie <b>%2 DT TTC</b> pour la commande %3.")
                                 .arg(c.getClient().toHtmlEscaped(), dt(ttc), c.getId()));
    titre->setWordWrap(true);
    form->addRow(titre);
    auto *combo = new QComboBox;
    combo->addItems(modesPaiement());
    form->addRow("Mode de règlement :", combo);
    auto *reference = new QLineEdit;
    form->addRow("Référence :", reference);
    auto *identite = new QLineEdit;
    identite->setPlaceholderText("n° de CIN ou matricule fiscal du payeur");
    auto *labelIdentite = new QLabel("Identité du payeur :");
    form->addRow(labelIdentite, identite);
    auto *aide = new QLabel;
    aide->setWordWrap(true);
    aide->setStyleSheet("color:#A85A00;");
    form->addRow(aide);
    auto maj = [=] {
        const QString m = combo->currentText();
        reference->setEnabled(m != "Espèces");
        reference->setPlaceholderText(m == "Chèque" ? "n° du chèque · banque"
                                      : m.startsWith("Virement") ? "référence du virement · banque"
                                      : m.startsWith("Traite") ? "n° de la traite · échéance (jj/mm/aaaa)"
                                      : m.startsWith("Carte") ? "n° de transaction" : "");
        const bool especesFortes = m == "Espèces" && ttc > SEUIL_ESPECES_CMD;
        labelIdentite->setVisible(especesFortes);
        identite->setVisible(especesFortes);
        aide->setText(especesFortes
                          ? QString("Plus de %1 DT en espèces : l'identité du payeur est obligatoire. "
                                    "Un chèque ou un virement est préférable.").arg(dt(SEUIL_ESPECES_CMD))
                      : m.startsWith("Traite") ? QString("La commande passe à « Payé » quand la traite est remise ; "
                                                         "vérifiez son paiement à l'échéance.")
                                               : QString());
        aide->setVisible(!aide->text().isEmpty());
    };
    QObject::connect(combo, &QComboBox::currentTextChanged, &dlg, maj);
    maj();
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    boutons->button(QDialogButtonBox::Ok)->setText("Encaisser");
    boutons->button(QDialogButtonBox::Cancel)->setText("Annuler");
    form->addRow(boutons);
    QObject::connect(boutons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(boutons, &QDialogButtonBox::accepted, &dlg, [&] {
        const QString m = combo->currentText();
        if (m != "Espèces" && reference->text().trimmed().isEmpty()) {
            Fenetre::warning(&dlg, "Paiement", "Indiquez la référence du paiement (" + reference->placeholderText() + ").");
            return;
        }
        const QString refus = controleEspeces(m, ttc, identite->text());
        if (!refus.isEmpty()) {
            Fenetre::warning(&dlg, "Paiement en espèces", refus);
            return;
        }
        dlg.accept();
    });
    if (dlg.exec() != QDialog::Accepted) return false;
    if (mode) *mode = texteModePaiement(combo->currentText(), reference->text(),
                                        identite->isVisible() ? identite->text() : QString());
    return true;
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

// ---- client : accord pour les messages commerciaux (loi organique n° 2004-63) ----
bool accordMarketingClient(const QString &idClient)
{
    QSqlQuery q;
    q.prepare("SELECT NVL(ACCORD_MARKETING, 0) FROM CLIENT_INFOS WHERE ID_CLIENT = :id");
    q.bindValue(":id", idClient);
    return q.exec() && q.next() && q.value(0).toInt() == 1;
}

void enregistrerAccordMarketing(const QString &idClient, bool accord)
{
    QSqlQuery q;
    q.prepare("MERGE INTO CLIENT_INFOS I USING (SELECT :id AS ID FROM DUAL) S ON (I.ID_CLIENT = S.ID) "
              "WHEN MATCHED THEN UPDATE SET ACCORD_MARKETING = :a "
              "WHEN NOT MATCHED THEN INSERT (ID_CLIENT, ACCORD_MARKETING) VALUES (S.ID, :a2)");
    q.bindValue(":a2", accord ? 1 : 0);
    q.bindValue(":a", accord ? 1 : 0);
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

static QString nomEmploye(int idEmploye)
{
    QSqlQuery q;
    q.prepare("SELECT PRENOM || ' ' || NOM FROM EMPLOYE WHERE ID_EMPLOYE = :id");
    q.bindValue(":id", idEmploye);
    return (q.exec() && q.next()) ? q.value(0).toString() : QString();
}

// #############################################################################
//  PAGE DU LIVREUR (servie par le serveur de suivi, comme la page du client)
// #############################################################################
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

static QString enteteLivreur(const QString &titre)
{
    return "<!doctype html><html lang='fr'><head><meta charset='utf-8'>"
           "<meta name='viewport' content='width=device-width,initial-scale=1'><title>" + titre + "</title>"
           "<style>body{margin:0;font-family:Segoe UI,Roboto,Arial,sans-serif;background:#F3F7F7;color:#10393C}"
           "header{background:#0B5A5E;color:#fff;padding:20px}header b{font-size:20px}"
           ".carte{margin:14px;background:#fff;border-radius:16px;padding:16px;box-shadow:0 4px 16px rgba(11,90,94,.08)}"
           ".carte h2{margin:0 0 8px;font-size:17px;color:#0B5A5E}a.carte{display:block;text-decoration:none;color:inherit}"
           ".total{font-size:22px;font-weight:800;color:#D9640F}.ok{margin:14px;padding:14px;border-radius:12px;"
           "background:#E1F5EA;color:#1E8E5A;font-weight:700}label{display:block;margin:12px 0 4px;font-weight:700}"
           "input,select,textarea{width:100%;box-sizing:border-box;padding:10px;border:1px solid #BFE1E1;border-radius:10px;font-size:16px}"
           "canvas{width:100%;height:200px;border:2px dashed #BFE1E1;border-radius:12px;touch-action:none;background:#fff}"
           "button{width:100%;padding:14px;margin-top:12px;border:none;border-radius:12px;font-size:17px;font-weight:800;"
           "background:#087D82;color:#fff}button.sec{background:#E3F4F4;color:#087D82}.petit{font-size:13px;color:#5F7F83}"
           "</style></head><body>";
}

QString ServeurSuivi::pageLivreur(int idEmploye, const QString &base, const QString &message)
{
    QString html = enteteLivreur("Mes livraisons");
    html += "<header><b>Dar el San3aa</b><br>Livraisons de " + echapper(nomEmploye(idEmploye)) + "</header>";
    if (!message.isEmpty()) html += "<div class='ok'>✔ " + echapper(message) + "</div>";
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
            html += "<a class='carte' href='" + base + "/" + c.getId() + "'><h2>" + c.getId() + " · "
                    + echapper(c.getClient()) + "</h2>" + echapper(c.getAdresse()) + "<br>"
                    + Commande::telephoneClient(c.getIdClient()) + "<br>"
                    + (aEncaisser ? "<span class='total'>À encaisser : " + dt(totalTtcCmd(c)) + " DT</span>"
                                  : "<span class='petit'>Paiement : " + echapper(c.getPaiement()) + "</span>")
                    + "</a>";
        }
    }
    if (n == 0) html += "<div class='carte'>Aucune livraison en cours pour le moment.</div>";
    html += "<div class='carte petit'>Gardez ce lien dans vos favoris. Il est personnel : ne le partagez pas.</div>";
    return html + "</body></html>";
}

QString ServeurSuivi::pageLivraison(int idEmploye, const Commande &c, const QString &base)
{
    Q_UNUSED(idEmploye);
    const bool aEncaisser = c.getPaiement() == "En attente";
    QString produits;
    for (const LigneCommande &l : c.getLignes())
        produits += "<li>" + echapper(l.nom) + " × " + QString::number(l.quantite) + " paquet(s)</li>";
    QString options;
    for (const QString &m : modesPaiement()) options += "<option>" + echapper(m) + "</option>";

    QString html = enteteLivreur("Livraison " + c.getId());
    html += "<header><b>" + c.getId() + "</b><br>" + echapper(c.getClient()) + "</header>"
            "<div class='carte'><h2>Colis</h2>" + echapper(c.getAdresse()) + "<ul>" + produits + "</ul>"
            "<div class='total'>Net à payer : " + dt(totalTtcCmd(c)) + " DT TTC</div>"
            "<div class='petit'>Paiement actuel : " + echapper(c.getPaiement()) + "</div></div>"
            "<div class='carte'><h2>Remise au client</h2>"
            "<label>Reçu par (nom de la personne)</label><input id='recu' value='" + echapper(c.getClient()) + "'>"
            "<label>Réserves (colis abîmé, paquet manquant...)</label>"
            "<textarea id='res' rows='2' placeholder='Aucune réserve'></textarea>";
    if (aEncaisser)
        html += "<label><input type='checkbox' id='paye' style='width:auto'> J'ai encaissé " + dt(totalTtcCmd(c)) + " DT</label>"
                "<div id='zp' style='display:none'><label>Mode</label><select id='mode'>" + options + "</select>"
                "<label>Référence (n° de chèque, banque...)</label><input id='ref'>"
                "<label>CIN ou MF du payeur (espèces &gt; " + dt(SEUIL_ESPECES_CMD) + " DT)</label><input id='ide'></div>";
    html += "<label>Signature du client</label><canvas id='sig' width='600' height='240'></canvas>"
            "<button type='button' class='sec' id='eff'>Effacer la signature</button>"
            "<button type='button' id='ok'>Valider la livraison</button>"
            "<div class='petit' style='margin-top:10px'>Le client signe devant vous : c'est la preuve de livraison.</div></div>"
            "<script>(function(){"
            "var c=document.getElementById('sig'),x=c.getContext('2d'),d=false,vide=true;"
            "x.lineWidth=5;x.lineCap='round';x.lineJoin='round';x.strokeStyle='#0B2E4F';"
            "function pos(e){var r=c.getBoundingClientRect(),t=e.touches?e.touches[0]:e;"
            "return{x:(t.clientX-r.left)*c.width/r.width,y:(t.clientY-r.top)*c.height/r.height};}"
            "function deb(e){e.preventDefault();d=true;var p=pos(e);x.beginPath();x.moveTo(p.x,p.y);}"
            "function bou(e){if(!d)return;e.preventDefault();var p=pos(e);x.lineTo(p.x,p.y);x.stroke();vide=false;}"
            "function fin(){d=false;}"
            "c.addEventListener('mousedown',deb);c.addEventListener('mousemove',bou);window.addEventListener('mouseup',fin);"
            "c.addEventListener('touchstart',deb,{passive:false});c.addEventListener('touchmove',bou,{passive:false});"
            "c.addEventListener('touchend',fin);"
            "document.getElementById('eff').onclick=function(){x.clearRect(0,0,c.width,c.height);vide=true;};"
            "var p=document.getElementById('paye');if(p)p.onchange=function(){document.getElementById('zp').style.display=p.checked?'block':'none';};"
            "function v(i){var e=document.getElementById(i);return e?e.value:'';}"
            "var b=document.getElementById('ok');"
            "b.onclick=function(){if(vide){alert('Le client doit signer avant de valider.');return;}"
            "if(!v('recu').trim()){alert('Indiquez le nom de la personne qui reçoit le colis.');return;}"
            "b.disabled=true;b.textContent='Envoi...';"
            "var o={recu:v('recu'),reserves:v('res'),paye:!!(p&&p.checked),mode:v('mode'),reference:v('ref'),"
            "identite:v('ide'),signature:c.toDataURL('image/png')};"
            "fetch(location.pathname,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(o)})"
            ".then(function(r){return r.text();})"
            ".then(function(t){if(t==='OK'){location.href='" + base + "?ok=1';}"
            "else{alert(t);b.disabled=false;b.textContent='Valider la livraison';}})"
            ".catch(function(){alert('Connexion impossible, réessayez.');b.disabled=false;b.textContent='Valider la livraison';});};"
            "})();</script></body></html>";
    return html;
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
        const QString refus = controleEspeces(m, totalTtcCmd(c), ide);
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
    QDir().mkpath(QFileInfo(chemin).absolutePath());
    if (!fond.save(chemin, "PNG")) return "La signature n'a pas pu être enregistrée.";

    // 2) commande livrée (mêmes règles que dans l'application)
    QString erreur;
    if (!c.changerStatut("Livrée", &erreur)) return erreur;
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
                                  QString("Encaissé par %1 à la livraison : %2 DT TTC · %3").arg(livreur, dt(totalTtcCmd(c)), mode));
        } else {
            Commande::journaliser(idCommande, "Paiement", "Encaissement à la livraison non enregistré : " + erreur);
        }
    }
    if (instance().m_surEvenement) instance().m_surEvenement(idCommande, "livreur");
    return QString();
}

// ---- fenêtre : QR code + lien de la page du livreur ----
void afficherLienLivreur(QWidget *parent, const Commande &c)
{
    const int idLivreur = livreurDeCommande(c.getId());
    if (idLivreur <= 0) {
        Fenetre::warning(parent, "Livreur", "Aucun livreur n'est affecté à cette commande.");
        return;
    }
    const QString lien = ServeurSuivi::instance().lienLivreur(idLivreur);
    if (lien.isEmpty()) {
        Fenetre::warning(parent, "Livreur", "Le serveur de suivi ne tourne pas (pas de réseau) : "
                                                "le livreur ne peut pas ouvrir sa page.");
        return;
    }
    QDialog dlg(parent);
    dlg.setWindowTitle("Page du livreur");
    auto *lay = new QVBoxLayout(&dlg);
    auto *texte = new QLabel(QString("<b>%1</b> scanne ce QR code avec son téléphone (une seule fois, "
                                     "puis il garde la page en favori).<br>Il y voit ses livraisons en cours, "
                                     "fait signer le client et note le paiement encaissé.")
                                 .arg(nomEmploye(idLivreur).toHtmlEscaped()));
    texte->setWordWrap(true);
    lay->addWidget(texte);
    QPixmap qr(300, 300);
    qr.fill(Qt::white);
    {
        QPainter p(&qr);
        QrCode::dessiner(p, QRectF(0, 0, 300, 300), lien.toUtf8());
    }
    auto *image = new QLabel;
    image->setPixmap(qr);
    image->setAlignment(Qt::AlignCenter);
    lay->addWidget(image);
    auto *champ = new QLineEdit(lien);
    champ->setReadOnly(true);
    lay->addWidget(champ);
    auto *copier = new QPushButton("Copier le lien");
    QObject::connect(copier, &QPushButton::clicked, &dlg, [lien] { QGuiApplication::clipboard()->setText(lien); });
    lay->addWidget(copier);
    dlg.exec();
}


// =============================================================================
//  MODULE COMMANDES - mini-module LIVRAISONS (onglet « Livraisons » de la page Commandes)
//  Comme l'onglet « Ventes » : une ligne par livraison, avec ses étapes cliquables
//     Adresse (carte) › Livreur › En route › Livrée › Encaissée
//  + l'adresse de livraison du formulaire se choisit sur la carte (comme pour les fournisseurs)
//  Base : une seule colonne en plus, COMMANDE.GPS_LIVRAISON ("lat,lon"), ajoutée toute seule.
// =============================================================================
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "commande.h"
#include "cartegps.h"
#include "dialogue.h"
#include "fenetres.h"
#include "produitinterface.h"   // DevisUi::iconeQt (mêmes icônes que l'onglet Ventes)

#include <QAction>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

// -----------------------------------------------------------------------------
//  Partie métier : position GPS de l'adresse de livraison
// -----------------------------------------------------------------------------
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

bool enregistrerGpsLivraison(const QString &idCommande, const QString &gps)
{
    preparerBaseLivraisons();
    QSqlQuery q;
    q.prepare("UPDATE COMMANDE SET GPS_LIVRAISON = :g WHERE ID = :id");
    q.bindValue(":g", gps.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(gps));
    q.bindValue(":id", idCommande);
    return q.exec();
}

static bool lireGps(const QString &gps, double *lat, double *lon)
{
    const QStringList p = gps.split(',');
    if (p.size() != 2) return false;
    bool ok1 = false, ok2 = false;
    const double la = p[0].trimmed().toDouble(&ok1), lo = p[1].trimmed().toDouble(&ok2);
    if (!ok1 || !ok2) return false;
    if (lat) *lat = la;
    if (lon) *lon = lo;
    return true;
}

static QString texteGps(double lat, double lon)
{
    return QString("%1,%2").arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6);
}

// le livreur de la commande change : COMMANDE.LIVREUR (nom) + association LIVRER
static bool changerLivreur(const QString &idCommande, int idEmploye, const QString &nom, QString *erreur)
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

// -----------------------------------------------------------------------------
//  Partie graphique
// -----------------------------------------------------------------------------
namespace {

const char *const STYLE_LIVRAISONS = R"(
QFrame#pageLivraisons { background:white; border:1px solid #EAE2D5; border-radius:12px; }
QTableWidget#tableLivraisons { background:white; border:none; color:#16363A; font-size:13px; }
QTableWidget#tableLivraisons::item { border-bottom:1px solid #F0EAE0; padding:4px 8px; }
QTableWidget#tableLivraisons QHeaderView::section { background:#F3EDE3; color:#13878A; font-weight:bold; font-size:12px;
                                                    border:none; padding:10px 12px; }
QPushButton#boutonLivraison { background:#13878A; color:#FFFDF8; border:none; border-radius:16px;
                              padding:0 16px; font-size:12px; font-weight:bold; }
QPushButton#boutonLivraison:hover { background:#0F6F74; }
QPushButton#boutonLivraison:disabled { background:#E4EFEA; color:#8AA6A2; }
QLabel#pastilleLiv { border-radius:13px; padding:4px 12px; font-size:12px; font-weight:bold; }
)";

// une étape de la livraison : fait / courant (à faire maintenant) / attente / alerte (en retard)
QPushButton *etapeLivraison(const QString &texte, const QString &style, const QString &icone, const QString &aide)
{
    struct S { const char *fond, *texte, *bord, *icone; };
    static const QHash<QString, S> styles = {
        {"fait", {"#E4EFEA", "#13878A", "#C4ECE2", "#13878A"}},   {"courant", {"#F6EACB", "#C2861E", "#C2861E", "#C2861E"}},
        {"attente", {"#FAF6EF", "#C4ECE2", "#E4EFEA", "#C4ECE2"}}, {"alerte", {"#E2712B", "#FFFDF8", "#E2712B", "#FFFDF8"}}};
    const S s = styles.value(style, styles.value("attente"));
    auto *b = new QPushButton(texte);
    b->setIcon(DevisUi::iconeQt(style == "fait" ? QString("ok") : icone, s.icone));
    b->setIconSize(QSize(14, 14));
    b->setFixedHeight(32);
    b->setToolTip(aide);
    b->setEnabled(style != "attente");
    b->setCursor(style == "attente" ? Qt::ArrowCursor : Qt::PointingHandCursor);
    b->setStyleSheet(QString("QPushButton{background:%1;color:%2;border:1px %5 %3;border-radius:16px;padding:0 14px;"
                             "font-size:12px;font-weight:bold;}QPushButton:hover{border:1px solid %4;}")
                         .arg(s.fond, s.texte, s.bord, s.icone, style == "attente" ? "dashed" : "solid"));
    return b;
}

QString lienRechercheCarte(const QString &adresse)
{
    return "https://www.google.com/maps/search/?api=1&query=" + QString::fromLatin1(QUrl::toPercentEncoding(adresse + ", Tunisie"));
}

} // namespace

// Fenêtre « Adresse de livraison » : chercher l'adresse ou cliquer sur la carte (comme le formulaire
// Fournisseur). true si l'utilisateur valide une position ; *adresse reçoit l'adresse écrite.
bool MainWindow::choisirAdresseSurCarte(QString *adresse, double *lat, double *lon, QWidget *parent)
{
    QDialog dlg(parent ? parent : this);
    dlg.setWindowTitle("Adresse de livraison");
    dlg.resize(760, 600);
    Dialogue::paletteClaire(&dlg);
    dlg.setStyleSheet("QDialog{background:#FAF6EF;}QLabel{color:#16363A;}"
                      "QLineEdit{background:white;border:1px solid #DCD2C1;border-radius:8px;padding:0 10px;color:#16363A;}"
                      "QPushButton{background:#13878A;color:white;border:none;border-radius:8px;padding:0 16px;font-weight:bold;}"
                      "QPushButton#secondaire{background:#FAF6EF;color:#13878A;border:1px solid #DCD2C1;}");
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(18, 16, 18, 16);
    v->setSpacing(10);
    auto *aide = new QLabel("Écrivez l'adresse du client (recherche en Tunisie) ou cliquez directement sur la carte "
                            "pour poser l'épingle au bon endroit.");
    aide->setWordWrap(true);
    v->addWidget(aide);
    auto *h = new QHBoxLayout;
    auto *champ = new QLineEdit(adresse ? *adresse : QString());
    champ->setPlaceholderText("Adresse, lien Google Maps ou position (ex. 36.8065, 10.1815)");
    champ->setFixedHeight(38);
    auto *chercher = new QPushButton("Chercher sur la carte");
    chercher->setFixedHeight(38);
    chercher->setCursor(Qt::PointingHandCursor);
    h->addWidget(champ, 1);
    h->addWidget(chercher);
    v->addLayout(h);
    auto *carte = new CarteGps(&dlg);
    carte->setChoixPossible(true);
    carte->setMinimumHeight(380);
    v->addWidget(carte, 1);
    auto *coords = new QLabel("Aucune position choisie");
    v->addWidget(coords);
    auto *boutons = new QDialogButtonBox;
    QPushButton *ok = boutons->addButton("Valider l'adresse", QDialogButtonBox::AcceptRole);
    QPushButton *annuler = boutons->addButton("Annuler", QDialogButtonBox::RejectRole);
    annuler->setObjectName("secondaire");
    for (QPushButton *b : {ok, annuler}) {
        b->setFixedHeight(38);
        b->setCursor(Qt::PointingHandCursor);
    }
    ok->setEnabled(false);
    v->addWidget(boutons);

    carte->brancherSuggestions(champ);           // adresses proposées pendant la frappe
    connect(chercher, &QPushButton::clicked, &dlg, [carte, champ] { carte->chercherAdresse(champ->text()); });
    connect(champ, &QLineEdit::returnPressed, &dlg, [carte, champ] { carte->chercherAdresse(champ->text()); });
    connect(carte, &CarteGps::positionChoisie, &dlg, [coords, ok](double la, double lo) {
        coords->setText(QString("Position GPS : %1, %2").arg(la, 0, 'f', 6).arg(lo, 0, 'f', 6));
        ok->setEnabled(true);
    });
    connect(carte, &CarteGps::adresseTrouvee, &dlg, [champ](const QString &texte) {
        double la, lo;   // un lien ou des chiffres collés sont remplacés par l'adresse écrite
        const QString t = champ->text().trimmed();
        if (t.isEmpty() || t.startsWith("http", Qt::CaseInsensitive) || CarteGps::lirePosition(t, la, lo)) champ->setText(texte);
    });
    connect(carte, &CarteGps::rechercheEchouee, &dlg, [coords](const QString &msg) { coords->setText(msg); });
    connect(boutons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    // position déjà connue : l'épingle est posée ; sinon on cherche l'adresse écrite
    if (lat && lon && (*lat != 0 || *lon != 0)) {
        carte->setPosition(*lat, *lon, true);
        coords->setText(QString("Position GPS : %1, %2").arg(*lat, 0, 'f', 6).arg(*lon, 0, 'f', 6));
        ok->setEnabled(true);
    } else if (adresse && !adresse->trimmed().isEmpty()) {
        carte->chercherAdresse(*adresse);
    } else {
        carte->centrerSur(36.8065, 10.1815, 11);   // Tunis
    }

    if (dlg.exec() != QDialog::Accepted || !carte->aPosition()) return false;
    if (adresse) *adresse = champ->text().trimmed();
    if (lat) *lat = carte->latitude();
    if (lon) *lon = carte->longitude();
    return true;
}

// Étape « Adresse » de l'onglet Livraisons : placer (ou corriger) l'adresse de la commande sur la carte
void MainWindow::placerLivraisonSurCarte(const QString &idCommande)
{
    Commande c;
    if (!c.chercher(idCommande)) return;
    QString adresse = c.getAdresse();
    double lat = 0, lon = 0;
    lireGps(gpsLivraison(idCommande), &lat, &lon);
    if (!choisirAdresseSurCarte(&adresse, &lat, &lon)) return;
    if (!enregistrerGpsLivraison(idCommande, texteGps(lat, lon))) {
        Dialogue::message(this, "Adresse de livraison", "La position n'a pas pu être enregistrée.", "erreur");
        return;
    }
    if (!adresse.isEmpty() && adresse != c.getAdresse() && !Commande::estVerrouillee(c.getStatut())) {
        QSqlQuery q;
        q.prepare("UPDATE COMMANDE SET ADRESSE = :a WHERE ID = :id");
        q.bindValue(":a", adresse.left(250));
        q.bindValue(":id", idCommande);
        q.exec();
    }
    Commande::journaliser(idCommande, "Livraison", "Adresse placée sur la carte : " + adresse);
    afficherLivraisons();
}

// Étape « Livreur » : choisir le livreur (employés dont le poste est « Livreur »)
void MainWindow::affecterLivreur(const QString &idCommande)
{
    Commande c;
    if (!c.chercher(idCommande)) return;
    if (Commande::estVerrouillee(c.getStatut())) {
        Dialogue::message(this, "Livreur", QString("La commande %1 est « %2 » : le livreur ne change plus.")
                                               .arg(idCommande, c.getStatut()));
        return;
    }
    const QVector<LivreurCommande> livreurs = Commande::listerLivreurs();
    if (livreurs.isEmpty()) {
        Dialogue::message(this, "Livreur", "Aucun livreur : ajoutez un employé avec le poste « Livreur » (page Employés).", "alerte");
        return;
    }
    QStringList noms;
    int actuel = 0;
    for (int i = 0; i < livreurs.size(); ++i) {
        noms << (livreurs[i].zone.isEmpty() ? livreurs[i].nom : QString("%1  (%2)").arg(livreurs[i].nom, livreurs[i].zone));
        if (livreurs[i].id == c.getIdLivreur()) actuel = i;
    }
    bool ok = false;
    const QString choix = QInputDialog::getItem(this, "Livreur", "Livreur de la commande " + idCommande + " :",
                                                noms, actuel, false, &ok);
    if (!ok) return;
    const int i = noms.indexOf(choix);
    if (i < 0) return;
    QString erreur;
    if (!changerLivreur(idCommande, livreurs[i].id, livreurs[i].nom, &erreur)) {
        Dialogue::message(this, "Livreur", "Le livreur n'a pas pu être changé :\n" + erreur, "erreur");
        return;
    }
    if (c.getStatut() == "En cours") prevenirLivreur(idCommande);   // déjà en route : le nouveau livreur est prévenu
    afficherLivraisons();
}

void MainWindow::initialiserLivraisons()
{
    preparerBaseLivraisons();

    m_pageLivraisons = new QFrame(ui->zoneCommandes);
    m_pageLivraisons->setObjectName("pageLivraisons");
    m_pageLivraisons->setStyleSheet(STYLE_LIVRAISONS);
    auto *col = new QVBoxLayout(m_pageLivraisons);
    col->setContentsMargins(12, 8, 12, 12);
    col->setSpacing(8);
    auto *haut = new QHBoxLayout;
    haut->addSpacing(3 * 124 + 2 * 8 + 14);    // place des onglets (posés par-dessus)
    haut->addStretch();
    m_infoLivraisons = new QLabel;             // compteurs en pastilles, à droite des onglets
    m_infoLivraisons->setStyleSheet("background:transparent;");
    m_infoLivraisons->setTextFormat(Qt::RichText);
    haut->addWidget(m_infoLivraisons);
    col->addSpacing(4);
    col->addLayout(haut);
    col->addSpacing(6);

    m_tableLivraisons = new QTableWidget(0, 4);
    m_tableLivraisons->setObjectName("tableLivraisons");
    m_tableLivraisons->setHorizontalHeaderLabels({"Livraison", "Client et adresse",
                                                  "Étapes de la livraison  ·  cliquez sur l'étape à faire", "Itinéraire"});
    m_tableLivraisons->verticalHeader()->setVisible(false);
    m_tableLivraisons->verticalHeader()->setDefaultSectionSize(70);
    m_tableLivraisons->setShowGrid(false);
    m_tableLivraisons->setSelectionMode(QAbstractItemView::NoSelection);
    m_tableLivraisons->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tableLivraisons->setFocusPolicy(Qt::NoFocus);
    QHeaderView *h = m_tableLivraisons->horizontalHeader();
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    h->setSectionResizeMode(0, QHeaderView::Fixed);
    h->setSectionResizeMode(1, QHeaderView::Fixed);
    h->setSectionResizeMode(2, QHeaderView::Stretch);
    h->setSectionResizeMode(3, QHeaderView::Fixed);
    m_tableLivraisons->setColumnWidth(0, 210);
    m_tableLivraisons->setColumnWidth(1, 330);
    m_tableLivraisons->setColumnWidth(3, 190);
    m_tableLivraisons->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    col->addWidget(m_tableLivraisons, 1);
    connect(m_tableLivraisons, &QTableWidget::cellDoubleClicked, this, [this](int r, int) {
        const QString id = m_tableLivraisons->item(r, 0) ? m_tableLivraisons->item(r, 0)->data(Qt::UserRole).toString() : QString();
        if (!id.isEmpty()) voirCommande(id);
    });
    connect(ui->filterSearchCmd, &QLineEdit::textChanged, this, [this] { if (m_modeLivraisons) afficherLivraisons(); });
    m_pageLivraisons->hide();

    // ---- formulaire de commande : l'adresse de livraison se choisit aussi sur la carte ----
    QAction *surCarte = ui->lineAdresseCmd->addAction(DevisUi::iconeQt("lien", "#13878A"), QLineEdit::TrailingPosition);
    surCarte->setToolTip("Choisir l'adresse sur la carte");
    connect(surCarte, &QAction::triggered, this, [this] {
        QString adresse = ui->lineAdresseCmd->text().trimmed();
        double lat = 0, lon = 0;
        lireGps(m_gpsCmd, &lat, &lon);
        if (!choisirAdresseSurCarte(&adresse, &lat, &lon)) return;
        ui->lineAdresseCmd->setText(adresse);   // le livreur est reproposé selon la ville
        m_gpsCmd = texteGps(lat, lon);
        ui->lineAdresseCmd->setToolTip(QString("Position GPS : %1").arg(m_gpsCmd));
    });
    // adresse retapée à la main : la position de la carte ne correspond plus
    connect(ui->lineAdresseCmd, &QLineEdit::textEdited, this, [this] {
        m_gpsCmd.clear();
        ui->lineAdresseCmd->setToolTip(QString());
    });
}

void MainWindow::afficherLivraisons()
{
    if (!m_tableLivraisons) return;
    preparerBaseLivraisons();
    const QString cherche = ui->filterSearchCmd->text().trimmed();
    QTableWidget *t = m_tableLivraisons;
    t->clearSpans();
    t->setRowCount(0);

    // commandes non annulées : à livrer d'abord (par date prévue), puis les livrées récentes
    QSqlQuery q;
    q.prepare("SELECT ID FROM COMMANDE WHERE STATUT <> :annulee "
              "ORDER BY CASE WHEN STATUT = :livree THEN 1 ELSE 0 END, DATE_LIVRAISON NULLS LAST, ID");
    q.bindValue(":annulee", QString("Annulée"));
    q.bindValue(":livree", QString("Livrée"));
    q.exec();
    const QDate aujourdhui = QDate::currentDate();
    int aPlanifier = 0, enRoute = 0, enRetard = 0, livreesJour = 0, sansCarte = 0;
    while (q.next()) {
        Commande c;
        if (!c.chercher(q.value(0).toString())) continue;
        const QString id = c.getId(), st = c.getStatut();
        const bool livree = st == "Livrée";
        const bool payee = c.getPaiement() == "Payé";
        const QString gps = gpsLivraison(id);
        double lat = 0, lon = 0;
        const bool surCarte = lireGps(gps, &lat, &lon);
        const bool retard = !livree && c.getDateLivraison().isValid() && c.getDateLivraison() < aujourdhui;
        if (livree && payee && c.getDateLivraison().isValid() && c.getDateLivraison() < aujourdhui.addDays(-7))
            continue;                                   // terminée depuis plus d'une semaine : liste des commandes
        if (!livree && c.getLivreur().isEmpty()) ++aPlanifier;
        if (st == "En cours") ++enRoute;
        if (retard) ++enRetard;
        if (livree && c.getDateLivraison() == aujourdhui) ++livreesJour;
        if (!livree && !surCarte) ++sansCarte;
        if (!cherche.isEmpty()
            && !QStringList{id, c.getNumLivraison(), c.getClient(), c.getAdresse(), c.getLivreur()}.join(' ')
                    .contains(cherche, Qt::CaseInsensitive))
            continue;

        const int r = t->rowCount();
        t->insertRow(r);
        auto *num = new QTableWidgetItem;
        num->setData(Qt::UserRole, id);
        t->setItem(r, 0, num);
        const QString date = c.getDateLivraison().isValid() ? c.getDateLivraison().toString("dd/MM/yyyy") : QString("date à fixer");
        const QString quand = livree ? "Livrée le " + date : retard ? "En retard · prévue le " + date : "Prévue le " + date;
        auto *c0 = new QLabel(QString("<div style='font-weight:bold;color:#13878A;font-size:14px;'>%1 "
                                      "<span style='color:#8AA6A2;font-size:11px;font-weight:normal;'>· %4</span></div>"
                                      "<div style='color:%3;font-size:12px;margin-top:3px;'>%2</div>")
                                  .arg(c.getNumLivraison(), quand, retard ? "#B4432F" : "#4B6461", id));
        c0->setToolTip(QString("Commande %1 · double-cliquez pour l'ouvrir").arg(id));
        c0->setContentsMargins(12, 0, 4, 0);
        t->setCellWidget(r, 0, c0);
        auto *c1 = new QLabel(QString("<div style='color:#16363A;font-weight:bold;font-size:13px;'>%1</div>"
                                      "<div style='color:#4B6461;font-size:12px;margin-top:3px;'>%2</div>")
                                  .arg(c.getClient().toHtmlEscaped(),
                                       c.getAdresse().isEmpty() ? QString("adresse à compléter") : c.getAdresse().toHtmlEscaped()));
        c1->setContentsMargins(8, 0, 8, 0);
        c1->setWordWrap(true);                 // l'adresse sur deux lignes au lieu d'être coupée
        c1->setToolTip(c.getAdresse());
        t->setCellWidget(r, 1, c1);

        // étapes
        auto *etapes = new QWidget;
        auto *le = new QHBoxLayout(etapes);
        le->setContentsMargins(8, 0, 8, 0);
        le->setSpacing(6);
        auto fleche = [&]() {                  // trait qui relie deux étapes
            auto *f = new QFrame;
            f->setFixedSize(14, 2);
            f->setStyleSheet("background:#C4ECE2;border:none;");
            le->addWidget(f);
        };
        // -- adresse sur la carte
        QPushButton *bAdr = surCarte ? etapeLivraison("Sur la carte", "fait", "lien", "Position GPS " + gps + " · cliquez pour la voir ou la corriger")
                                     : etapeLivraison("Placer sur la carte", livree ? "fait" : "courant", "lien",
                                                      "Choisir l'adresse du client sur la carte (itinéraire du livreur)");
        connect(bAdr, &QPushButton::clicked, this, [this, id] { placerLivraisonSurCarte(id); });
        le->addWidget(bAdr);
        // -- livreur
        fleche();
        QPushButton *bLiv = c.getLivreur().isEmpty()
                                ? etapeLivraison("Affecter un livreur", livree ? "attente" : "courant", "utilisateur",
                                                 "Choisir le livreur de la commande")
                                : etapeLivraison(c.getLivreur(), "fait", "utilisateur",
                                                 livree ? QString("A livré la commande") : QString("Cliquez pour changer de livreur"));
        connect(bLiv, &QPushButton::clicked, this, [this, id] { affecterLivreur(id); });
        le->addWidget(bLiv);
        // -- en route (commande expédiée)
        fleche();
        QPushButton *bRoute = st == "Préparation"
                                  ? etapeLivraison("Expédier", c.getLivreur().isEmpty() ? "attente" : "courant", "camion",
                                                   "La commande part avec le livreur")
                                  : etapeLivraison("En route", "fait", "camion", "Commande expédiée");
        connect(bRoute, &QPushButton::clicked, this, [this, id, st] {
            if (st == "Préparation") changerStatutCommande(id, "En cours");
            afficherLivraisons();
        });
        le->addWidget(bRoute);
        // -- livrée (signature du client)
        fleche();
        QPushButton *bLivree = livree ? etapeLivraison("Livrée", "fait", "ok", "Livrée le " + date)
                               : st == "En cours" ? etapeLivraison(retard ? "Livrer (en retard)" : "Livrer", retard ? "alerte" : "courant",
                                                                   "ok", "Le client a reçu sa commande : la marquer livrée")
                                                  : etapeLivraison("Livrer", "attente", "ok", "Après l'expédition");
        connect(bLivree, &QPushButton::clicked, this, [this, id, st] {
            if (st == "En cours") changerStatutCommande(id, "Livrée");
            afficherLivraisons();
        });
        le->addWidget(bLivree);
        // -- encaissée
        fleche();
        QPushButton *bPaye = payee ? etapeLivraison("Encaissée", "fait", "facture", "Paiement reçu")
                                   : etapeLivraison(c.getPaiement() == "À crédit" ? "Régler le crédit" : "Encaisser",
                                                    livree ? "courant" : "attente", "facture",
                                                    QString("Paiement : %1").arg(c.getPaiement()));
        connect(bPaye, &QPushButton::clicked, this, [this, id, payee] {
            if (!payee) encaisserCommande(id);
            afficherLivraisons();
        });
        le->addWidget(bPaye);
        le->addStretch();
        t->setCellWidget(r, 2, etapes);

        // livreur + itinéraire
        auto *c3 = new QWidget;
        auto *l3 = new QVBoxLayout(c3);
        l3->setContentsMargins(10, 0, 16, 0);
        l3->setSpacing(0);
        auto *itineraire = new QPushButton(surCarte ? "  Itinéraire" : "  Chercher l'adresse");
        itineraire->setObjectName("boutonLivraison");
        itineraire->setFixedHeight(32);
        itineraire->setIcon(DevisUi::iconeQt("camion", "#FFFDF8"));
        itineraire->setCursor(Qt::PointingHandCursor);
        itineraire->setToolTip(surCarte ? "Ouvrir l'itinéraire jusqu'au client (Google Maps)"
                                        : "Chercher l'adresse écrite dans Google Maps");
        const QString adresse = c.getAdresse();
        connect(itineraire, &QPushButton::clicked, this, [surCarte, lat, lon, adresse] {
            QDesktopServices::openUrl(QUrl(surCarte ? CarteGps::lienItineraire(lat, lon) : lienRechercheCarte(adresse)));
        });
        itineraire->setEnabled(surCarte || !adresse.isEmpty());
        l3->addWidget(itineraire);
        t->setCellWidget(r, 3, c3);
    }
    if (t->rowCount() == 0) {
        t->insertRow(0);
        auto *vide = new QTableWidgetItem(cherche.isEmpty() ? QString("Aucune livraison en cours.")
                                                            : QString("Aucune livraison ne correspond à la recherche."));
        vide->setForeground(QColor("#5AA29B"));
        t->setItem(0, 0, vide);
        t->setSpan(0, 0, 1, 4);
    }
    auto pastille = [](int n, const QString &texte, const char *fond, const char *couleur) {
        return QString("<span style='background:%3;color:%4;'>&nbsp;&nbsp;<b>%1</b> %2&nbsp;&nbsp;</span>")
            .arg(n).arg(texte, fond, couleur);
    };
    m_infoLivraisons->setText("<div style='font-size:12px;line-height:150%'>"
                              + pastille(aPlanifier, "sans livreur", "#F6EACB", "#C2861E") + "&nbsp;&nbsp;"
                              + pastille(enRoute, "en route", "#E4EFEA", "#13878A") + "&nbsp;&nbsp;"
                              + pastille(enRetard, "en retard", enRetard ? "#FBE3DA" : "#F3EDE3", enRetard ? "#B4432F" : "#4B6461")
                              + "&nbsp;&nbsp;" + pastille(livreesJour, "livrée(s) aujourd'hui", "#E4EFEA", "#13878A") + "&nbsp;&nbsp;"
                              + pastille(sansCarte, "sans position sur la carte", "#F3EDE3", "#4B6461") + "</div>");
}

// -----------------------------------------------------------------------------
//  E-mail au LIVREUR quand la commande part (expédiée) ou quand on change de livreur en route :
//  client, téléphone, adresse + itinéraire, paquets, montant TTC à encaisser, lien de sa page
//  (signature du client et paiement depuis son téléphone). Adresse e-mail : fiche employé.
// -----------------------------------------------------------------------------
void MainWindow::prevenirLivreur(const QString &idCommande)
{
    Commande c;
    if (!c.chercher(idCommande) || c.getStatut() != "En cours") return;
    const int idLivreur = livreurDeCommande(idCommande);
    if (idLivreur <= 0) return;
    QSqlQuery q;
    q.prepare("SELECT EMAIL, PRENOM FROM EMPLOYE WHERE ID_EMPLOYE = :id");
    q.bindValue(":id", idLivreur);
    if (!q.exec() || !q.next()) return;
    const QString email = q.value(0).toString().trimmed(), prenom = q.value(1).toString();
    if (email.isEmpty()) {
        Commande::journaliser(idCommande, "Livraison", c.getLivreur() + " n'a pas d'e-mail : donnez-lui le QR de sa page");
        return;
    }

    double lat = 0, lon = 0;
    const bool surCarte = lireGps(gpsLivraison(idCommande), &lat, &lon);
    const QString itineraire = surCarte ? CarteGps::lienItineraire(lat, lon) : lienRechercheCarte(c.getAdresse());
    const QString page = ServeurSuivi::instance().lienLivreur(idLivreur);
    const QString tel = Commande::telephoneClient(c.getIdClient());
    const QString paiement = c.getPaiement();
    const QString aEncaisser = paiement == "En attente"
                                   ? QString("<b style='color:#E2712B'>À encaisser : %1 DT TTC</b> (chèque, virement, espèces…)")
                                         .arg(QLocale(QLocale::French).toString(totalTtcCmd(c), 'f', 3))
                                   : QString("Paiement : <b>%1</b> (rien à encaisser)").arg(paiement.toHtmlEscaped());
    QString paquets;
    for (const LigneCommande &l : c.getLignes())
        paquets += QString("<li>%1 × %2 paquet(s)</li>").arg(l.nom.toHtmlEscaped()).arg(l.quantite);
    auto bouton = [](const QString &lien, const QString &texte, const char *fond) {
        return QString("<a href='%1' style='display:inline-block;margin:6px 6px 0 0;padding:12px 18px;border-radius:10px;"
                       "background:%3;color:#fff;text-decoration:none;font-weight:bold'>%2</a>").arg(lien, texte, fond);
    };
    const QString html =
        QString("<div style='font-family:Segoe UI,Arial,sans-serif;color:#16363A;background:#FAF6EF;padding:20px'>"
                "<div style='max-width:560px;margin:auto;background:#fff;border-radius:14px;padding:22px'>"
                "<h2 style='color:#13878A;margin-top:0'>Nouvelle livraison : %1</h2>"
                "<p>Bonjour %2,<br>la commande <b>%1</b> (%3) est à livrer le <b>%4</b>.</p>"
                "<p><b>Client :</b> %5<br><b>Téléphone :</b> %6<br><b>Adresse :</b> %7</p>"
                "<ul>%8</ul><p>%9</p>")
            .arg(idCommande, prenom.toHtmlEscaped(), c.getNumLivraison(),
                 c.getDateLivraison().isValid() ? c.getDateLivraison().toString("dd/MM/yyyy") : QString("dès que possible"),
                 c.getClient().toHtmlEscaped(), tel.isEmpty() ? QString("—") : tel, c.getAdresse().toHtmlEscaped(), paquets, aEncaisser)
        + bouton(itineraire, surCarte ? "Itinéraire jusqu'au client" : "Chercher l'adresse", "#13878A")
        + (page.isEmpty() ? QString() : bouton(page + "/" + idCommande, "Faire signer le client", "#E2712B"))
        + "<p style='font-size:12px;color:#4B6461;margin-top:18px'>À la remise du colis, ouvrez « Faire signer le client » : "
          "le client signe sur votre téléphone, vous notez qui a reçu le colis et le paiement encaissé. "
          "La boutique est prévenue tout de suite. Ce lien est personnel : ne le partagez pas.</p>"
        + "</div></div>";
    const QString nomLivreur = c.getLivreur();
    MailLivraison::envoyerMessage(this, email, QString("Livraison %1 · %2 · %3").arg(idCommande, c.getClient(), c.getAdresse()),
                                  html, QString(), QString(), QStringList(),
                                  [idCommande, nomLivreur, email](bool ok, const QString &erreur) {
                                      Commande::journaliser(idCommande, "Livraison",
                                                            ok ? QString("Livraison envoyée par e-mail à %1 (%2)").arg(nomLivreur, email)
                                                               : QString("E-mail au livreur non envoyé : %1").arg(erreur.left(150)));
                                  });
}


// =============================================================================
//  FACTURES D'AVOIR (module Commande)
//    Une facture émise ne se supprime pas et ne se modifie pas (numérotation chronologique).
//    Retour de marchandise, marchandise défectueuse, erreur, geste commercial après facture :
//    on établit un AVOIR qui annule tout ou partie de la facture.
//      - numéro chronologique propre : AV-AAAA-NNNN (table AVOIR, unique)
//      - paquets rendus par produit (table AVOIR_LIGNE) : jamais plus que ce qui a été livré
//      - paquets rendus remis en stock (PRODUIT.QUANTITE) sauf marchandise défectueuse
//      - remboursement : espèces / chèque / virement / à déduire de la prochaine commande ;
//        commande à crédit -> le crédit du client diminue du montant TTC
//      - PDF (dossier avoirs/ à côté de l'exécutable) + envoi par e-mail au client
// =============================================================================
#include "mainwindow.h"
#include "commande.h"
#include "produit.h"
#ifdef AVEC_CLIENT
#include "client.h"   // Client::contact : responsable de la boutique (e-mail)
#endif
#include "produitinterface.h"
#include "fenetres.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTextDocument>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QString dtAv(double x) { return QLocale(QLocale::French).toString(x, 'f', 3); }

bool executer(const QString &sql)
{
    QSqlQuery q;
    return q.exec(sql);
}

bool existe(const QString &sqlCompte)
{
    QSqlQuery q;
    return q.exec(sqlCompte) && q.next() && q.value(0).toInt() > 0;
}

bool preparerBaseAvoirs()
{
    static bool pret = false;
    if (pret) return true;
    if (!existe("SELECT COUNT(*) FROM USER_TABLES WHERE TABLE_NAME = 'AVOIR'")
        && !executer("CREATE TABLE AVOIR ("
                     " NUM_AVOIR VARCHAR2(20) CONSTRAINT PK_AVOIR PRIMARY KEY,"
                     " ID_COMMANDE VARCHAR2(30) NOT NULL CONSTRAINT FK_AVOIR_COMMANDE REFERENCES COMMANDE (ID),"
                     " NUM_FACTURE VARCHAR2(20) NOT NULL,"
                     " DATE_AVOIR DATE DEFAULT TRUNC(SYSDATE) NOT NULL,"
                     " MONTANT_HT NUMBER(12,3) NOT NULL CONSTRAINT CK_AVOIR_MONTANT CHECK (MONTANT_HT > 0),"
                     " MONTANT_TVA NUMBER(12,3) NOT NULL,"
                     " MONTANT_TTC NUMBER(12,3) NOT NULL,"
                     " MOTIF VARCHAR2(400) NOT NULL)"))
        return false;
    if (!existe("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'AVOIR' AND COLUMN_NAME = 'REMBOURSEMENT'"))
        executer("ALTER TABLE AVOIR ADD (REMBOURSEMENT VARCHAR2(200))");
    if (!existe("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'AVOIR' AND COLUMN_NAME = 'REMIS_EN_STOCK'"))
        executer("ALTER TABLE AVOIR ADD (REMIS_EN_STOCK NUMBER(1) DEFAULT 0 NOT NULL)");
    if (!existe("SELECT COUNT(*) FROM USER_TABLES WHERE TABLE_NAME = 'AVOIR_LIGNE'")
        && !executer("CREATE TABLE AVOIR_LIGNE ("
                     " NUM_AVOIR VARCHAR2(20) NOT NULL CONSTRAINT FK_AVOIR_LIGNE_AVOIR REFERENCES AVOIR (NUM_AVOIR) ON DELETE CASCADE,"
                     " ID_PRODUIT NUMBER NOT NULL,"
                     " PAQUETS NUMBER(6) NOT NULL CONSTRAINT CK_AVOIR_LIGNE_PAQUETS CHECK (PAQUETS > 0),"
                     " CONSTRAINT PK_AVOIR_LIGNE PRIMARY KEY (NUM_AVOIR, ID_PRODUIT))"))
        return false;
    pret = true;
    return true;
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

// un produit de la commande (les lignes du même produit sont regroupées)
struct ProduitRendu
{
    int idProduit = 0;
    QString nom;
    int livres = 0, dejaRendus = 0;
    double prixNet = 0.0;              // prix d'un paquet, remise de la commande déduite (HT)
    QSpinBox *saisie = nullptr;
    int rendus() const { return saisie ? saisie->value() : 0; }
};

} // namespace

void MainWindow::etablirAvoir(const QString &idCommande)
{
    Commande c;
    if (!c.chercher(idCommande)) return;
    QDate dateFacture;
    const QString numFacture = numeroFacture(idCommande, false, &dateFacture);
    if (numFacture.isEmpty()) {
        Fenetre::message(this, "Facture d'avoir", "Cette commande n'a pas encore de facture : un avoir n'est possible "
                                                  "qu'après la facture (commande livrée).\n"
                                                  "Avant la livraison, annulez simplement la commande.", Fenetre::Alerte);
        return;
    }
    if (!preparerBaseAvoirs()) {
        Fenetre::message(this, "Facture d'avoir", "Impossible de créer les tables AVOIR dans la base.", Fenetre::Erreur);
        return;
    }
    const double totalHt = c.getTotal(), deja = dejaAvoirHt(idCommande), reste = totalHt - deja;
    if (reste < 0.001) {
        Fenetre::message(this, "Facture d'avoir", QString("La facture %1 est déjà entièrement annulée par des avoirs.").arg(numFacture),
                         Fenetre::Info);
        return;
    }

    // produits de la commande, lignes du même produit regroupées
    QList<ProduitRendu> produits;
    const QMap<int, int> rendusAvant = dejaRendus(idCommande);
    const double coefRemise = (100.0 - c.getRemise()) / 100.0;
    for (const LigneCommande &l : c.getLignes()) {
        auto it = std::find_if(produits.begin(), produits.end(), [&](const ProduitRendu &p) { return p.idProduit == l.idProduit; });
        if (it == produits.end()) {
            ProduitRendu p;
            p.idProduit = l.idProduit;
            p.nom = l.nom;
            p.prixNet = l.prix * coefRemise;
            p.dejaRendus = rendusAvant.value(l.idProduit);
            produits << p;
            it = produits.end() - 1;
        }
        it->livres += l.quantite;
    }

    // ---- fenêtre de saisie : en-tête sarcelle, cartes, résumé HT / TVA / TTC ----
    QDialog d(this);
    d.setWindowTitle("Facture d'avoir · " + numFacture);
    d.setStyleSheet(
        "QDialog{background:#FAF6EF;}"
        "QLabel{color:#16363A;font-size:13px;background:transparent;}"
        "QFrame#enteteAvoir{background:#13878A;}"
        "QFrame#enteteAvoir QLabel{color:#FFFDF8;}"
        "QFrame#carteAvoir{background:#FFFFFF;border:1px solid #EAE2D5;border-radius:12px;}"
        "QLabel#titreCarte{color:#13878A;font-size:14px;font-weight:bold;}"
        "QLabel#cle{color:#4B6461;font-size:12px;font-weight:bold;}"
        // champs en pastilles, comme les filtres de l'application (« Tous les statuts »)
        "QComboBox,QDoubleSpinBox,QSpinBox,QLineEdit{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:18px;"
        "min-height:34px;max-height:34px;padding:0 16px;color:#13878A;font-family:'DS Manrope';font-size:12px;font-weight:bold;}"
        "QLineEdit{color:#16363A;font-weight:normal;}"
        "QComboBox:hover,QDoubleSpinBox:hover,QSpinBox:hover,QLineEdit:hover,"
        "QComboBox:focus,QDoubleSpinBox:focus,QSpinBox:focus,QLineEdit:focus{border-color:#13878A;}"
        "QComboBox{padding-right:40px;}"
        "QComboBox::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:24px;height:24px;"
        "margin-right:6px;border:none;border-radius:12px;background:#F3EDE3;}"
        "QComboBox::down-arrow{image:url(:/icons/chevron_bas.png);width:10px;height:10px;}"
        "QComboBox QAbstractItemView{background:white;color:#16363A;border:1px solid #EAE2D5;border-radius:12px;"
        "padding:6px;outline:0;selection-background-color:#F3EDE3;selection-color:#13878A;font-size:12px;}"
        "QComboBox QAbstractItemView::item{min-height:30px;padding:0 10px;border-radius:8px;}"
        "QSpinBox,QDoubleSpinBox{padding-right:62px;}"
        "QSpinBox::up-button,QDoubleSpinBox::up-button{subcontrol-origin:border;subcontrol-position:center right;"
        "width:24px;height:24px;margin-right:34px;border:none;border-radius:12px;background:#F3EDE3;}"
        "QSpinBox::down-button,QDoubleSpinBox::down-button{subcontrol-origin:border;subcontrol-position:center right;"
        "width:24px;height:24px;margin-right:6px;border:none;border-radius:12px;background:#F3EDE3;}"
        "QSpinBox::up-button:hover,QDoubleSpinBox::up-button:hover,QSpinBox::down-button:hover,"
        "QDoubleSpinBox::down-button:hover{background:#C4ECE2;}"
        "QSpinBox::up-arrow,QDoubleSpinBox::up-arrow{image:url(:/icons/chevron_haut.png);width:10px;height:10px;}"
        "QSpinBox::down-arrow,QDoubleSpinBox::down-arrow{image:url(:/icons/chevron_bas.png);width:10px;height:10px;}"
        "QSpinBox:disabled{color:#8AA6A2;background:#F3EDE3;}"
        "QFrame#resumeAvoir{background:#E4EFEA;border:none;border-radius:10px;}"
        "QCheckBox{color:#16363A;font-size:13px;}"
        "QPushButton#annulerAvoir{background:#FFFFFF;color:#13878A;border:1px solid #DCD2C1;border-radius:10px;"
        "font-size:13px;font-weight:bold;padding:0 22px;min-height:40px;}"
        "QPushButton#annulerAvoir:hover{background:#F3EDE3;}"
        "QPushButton#validerAvoir{background:#13878A;color:#FFFDF8;border:none;border-radius:10px;"
        "font-size:13px;font-weight:bold;padding:0 26px;min-height:40px;}"
        "QPushButton#validerAvoir:hover{background:#0F6F74;}");
    auto *racine = new QVBoxLayout(&d);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(0);
    racine->setSizeConstraint(QLayout::SetFixedSize);   // la fenêtre suit son contenu (pas de vide)

    auto *entete = new QFrame;
    entete->setObjectName("enteteAvoir");
    auto *le = new QVBoxLayout(entete);
    le->setContentsMargins(24, 16, 24, 16);
    le->setSpacing(4);
    auto *titre = new QLabel(QString("<span style='font-size:19px;font-weight:bold;'>Avoir sur la facture %1</span>").arg(numFacture));
    auto *sousTitre = new QLabel(QString("%1 · commande %2 · facture %3 DT HT (%4 DT TTC)%5")
                                     .arg(c.getClient().toHtmlEscaped(), idCommande, dtAv(totalHt), dtAv(ttcDepuisHt(totalHt)),
                                          deja > 0 ? QString(" · déjà %1 DT HT en avoirs").arg(dtAv(deja)) : QString()));
    sousTitre->setStyleSheet("font-size:12px;");
    le->addWidget(titre);
    le->addWidget(sousTitre);
    racine->addWidget(entete);

    auto *corps = new QVBoxLayout;
    corps->setContentsMargins(20, 16, 20, 16);
    corps->setSpacing(12);
    racine->addLayout(corps);
    auto carte = [corps](const QString &texte, QVBoxLayout **interieur) {
        auto *f = new QFrame;
        f->setObjectName("carteAvoir");
        auto *v = new QVBoxLayout(f);
        v->setContentsMargins(16, 12, 16, 14);
        v->setSpacing(10);
        auto *t = new QLabel(texte);
        t->setObjectName("titreCarte");
        v->addWidget(t);
        corps->addWidget(f);
        *interieur = v;
        return f;
    };
    auto cle = [](const QString &t) {
        auto *l = new QLabel(t);
        l->setObjectName("cle");
        l->setFixedWidth(120);
        return l;
    };

    // 1) motif
    QVBoxLayout *vMotif = nullptr;
    carte("Pourquoi cet avoir ?", &vMotif);
    auto *motif = new QComboBox;
    motif->addItems({"Retour de marchandise", "Marchandise défectueuse", "Annulation de la vente",
                     "Erreur de facturation", "Remise accordée après facture", "Autre"});
    motif->setCursor(Qt::PointingHandCursor);
    auto *hMotif = new QHBoxLayout;
    hMotif->addWidget(cle("Motif"));
    hMotif->addWidget(motif, 1);
    vMotif->addLayout(hMotif);
    auto *detail = new QLineEdit;
    detail->setPlaceholderText("Précisions (état de la marchandise, raison...)");
    auto *hDetail = new QHBoxLayout;
    hDetail->addWidget(cle("Précisions"));
    hDetail->addWidget(detail, 1);
    vMotif->addLayout(hDetail);

    // 2) paquets rendus (retour / défectueuse / annulation)
    QVBoxLayout *vRendus = nullptr;
    QFrame *cadre = carte("Paquets rendus par le client", &vRendus);
    auto *g = new QGridLayout;
    g->setHorizontalSpacing(14);
    g->setVerticalSpacing(8);
    for (int i = 0; i < produits.size(); ++i) {
        ProduitRendu &p = produits[i];
        const int maxi = qMax(0, p.livres - p.dejaRendus);
        g->addWidget(new QLabel(QString("<b>%1</b><br><span style='color:#4B6461;font-size:12px;'>%2 DT HT / paquet · livrés %3%4</span>")
                                    .arg(p.nom.toHtmlEscaped(), dtAv(p.prixNet)).arg(p.livres)
                                    .arg(p.dejaRendus ? QString(" · déjà rendus %1").arg(p.dejaRendus) : QString())),
                     i, 0);
        p.saisie = new QSpinBox;
        p.saisie->setRange(0, maxi);
        p.saisie->setSuffix(QString(" / %1").arg(maxi));
        p.saisie->setFixedWidth(130);
        p.saisie->setEnabled(maxi > 0);
        g->addWidget(p.saisie, i, 1, Qt::AlignRight);
    }
    g->setColumnStretch(0, 1);
    vRendus->addLayout(g);
    auto *enStock = new QCheckBox("Remettre les paquets rendus en stock");
    enStock->setChecked(true);
    vRendus->addWidget(enStock);

    // 3) montant + remboursement
    QVBoxLayout *vMontant = nullptr;
    carte("Montant et remboursement", &vMontant);
    auto *montant = new QDoubleSpinBox;
    montant->setDecimals(3);
    montant->setRange(0.000, reste);
    montant->setSuffix(" DT HT");
    montant->setFixedWidth(220);
    auto *hMontant = new QHBoxLayout;
    hMontant->addWidget(cle("Montant HT"));
    hMontant->addWidget(montant);
    auto *aide = new QLabel(QString("max %1 DT HT").arg(dtAv(reste)));
    aide->setStyleSheet("color:#4B6461;font-size:12px;");
    hMontant->addWidget(aide);
    hMontant->addStretch();
    vMontant->addLayout(hMontant);

    auto *remb = new QComboBox;
    const QString paiement = c.getPaiement();
    if (paiement == "À crédit")
        remb->addItem("Déduit du crédit du client");
    else if (paiement == "Payé")
        remb->addItems({"Remboursé en espèces", "Remboursé par chèque", "Remboursé par virement",
                        "À déduire de la prochaine commande"});
    else
        remb->addItem("Déduit du montant restant à payer");
    remb->setCursor(Qt::PointingHandCursor);
    auto *reference = new QLineEdit;
    reference->setPlaceholderText("N° du chèque / référence du virement");
    auto *hRemb = new QHBoxLayout;
    hRemb->addWidget(cle("Remboursement"));
    hRemb->addWidget(remb, 1);
    hRemb->addWidget(reference, 1);
    vMontant->addLayout(hRemb);

    auto *cadreResume = new QFrame;
    cadreResume->setObjectName("resumeAvoir");
    auto *hRes = new QHBoxLayout(cadreResume);
    hRes->setContentsMargins(16, 10, 16, 10);
    auto *lHt = new QLabel, *lTva = new QLabel, *lTtc = new QLabel;
    hRes->addWidget(lHt);
    hRes->addSpacing(18);
    hRes->addWidget(lTva);
    hRes->addStretch();
    hRes->addWidget(lTtc);
    vMontant->addWidget(cadreResume);
    auto majTtc = [=] {
        const double x = montant->value();
        lHt->setText(QString("<span style='color:#4B6461'>HT</span> <b>%1 DT</b>").arg(dtAv(x)));
        lTva->setText(QString("<span style='color:#4B6461'>TVA %1 %</span> <b>%2 DT</b>")
                          .arg(qRound(Produit::TAUX_TVA * 100)).arg(dtAv(x * Produit::TAUX_TVA)));
        lTtc->setText(QString("<span style='color:#0F6F74;font-size:13px;'>Net de l'avoir TTC</span> "
                              "<span style='color:#0F6F74;font-size:18px;font-weight:bold;'>%1 DT</span>")
                          .arg(dtAv(x * (1 + Produit::TAUX_TVA))));
    };
    connect(montant, &QDoubleSpinBox::valueChanged, &d, majTtc);
    // le montant suit les paquets rendus (on peut encore le corriger à la main)
    auto recalculer = [&produits, montant, reste] {
        double s = 0;
        for (const ProduitRendu &p : produits) s += p.prixNet * p.rendus();
        montant->setValue(qMin(reste, qRound64(s * 1000.0) / 1000.0));
    };
    for (ProduitRendu &p : produits) connect(p.saisie, &QSpinBox::valueChanged, &d, recalculer);
    auto majRemb = [=] {
        const QString t = remb->currentText();
        reference->setVisible(t.contains("chèque") || t.contains("virement"));
    };
    connect(remb, &QComboBox::currentIndexChanged, &d, majRemb);

    // le motif règle les paquets : retour / défectueuse / annulation -> paquets ; sinon montant libre
    auto majMotif = [&produits, motif, cadre, enStock, montant, recalculer, reste] {
        const QString m = motif->currentText();
        const bool avecPaquets = m == "Retour de marchandise" || m == "Marchandise défectueuse" || m == "Annulation de la vente";
        cadre->setVisible(avecPaquets);
        enStock->setChecked(m != "Marchandise défectueuse");   // marchandise abîmée : pas remise en vente
        for (ProduitRendu &p : produits) {
            if (m == "Annulation de la vente") p.saisie->setValue(p.saisie->maximum());
            else if (!avecPaquets) p.saisie->setValue(0);
        }
        if (avecPaquets) recalculer();
        else if (montant->value() <= 0) montant->setValue(reste);
    };
    connect(motif, &QComboBox::currentIndexChanged, &d, majMotif);
    majMotif();
    majTtc();
    majRemb();

    // boutons
    auto *h = new QHBoxLayout;
    h->setContentsMargins(20, 0, 20, 18);
    h->addStretch();
    auto *annuler = new QPushButton("Annuler");
    annuler->setObjectName("annulerAvoir");
    auto *valider = new QPushButton("Établir l'avoir");
    valider->setObjectName("validerAvoir");
    valider->setDefault(true);
    for (QPushButton *b : {annuler, valider}) b->setCursor(Qt::PointingHandCursor);
    // style posé sur le bouton lui-même : la feuille de style générale des boutons ne le remplace pas
    annuler->setStyleSheet("QPushButton{background:#FFFDF8;color:#13878A;border:1px solid #EAE2D5;border-radius:20px;"
                           "font-family:'DS Manrope';font-size:13px;font-weight:bold;padding:0 26px;min-height:40px;}"
                           "QPushButton:hover{border-color:#13878A;}");
    valider->setStyleSheet("QPushButton{background:#13878A;color:#FFFDF8;border:none;border-radius:20px;"
                           "font-family:'DS Manrope';font-size:13px;font-weight:bold;padding:0 28px;min-height:40px;}"
                           "QPushButton:hover{background:#0F6F74;}");
    h->addWidget(annuler);
    h->addSpacing(8);
    h->addWidget(valider);
    racine->addLayout(h);
    for (QFrame *f : d.findChildren<QFrame *>("carteAvoir")) f->setFixedWidth(620);
    connect(annuler, &QPushButton::clicked, &d, &QDialog::reject);
    connect(valider, &QPushButton::clicked, &d, [&] {
        if (montant->value() < 0.001) {
            Fenetre::message(&d, "Facture d'avoir", cadre->isVisible() ? "Indiquez les paquets rendus par le client."
                                                                       : "Indiquez le montant de l'avoir.", Fenetre::Alerte);
            return;
        }
        if (reference->isVisible() && reference->text().trimmed().isEmpty()) {
            Fenetre::message(&d, "Facture d'avoir", "Indiquez le n° du chèque ou la référence du virement.", Fenetre::Alerte);
            reference->setFocus();
            return;
        }
        d.accept();
    });
    if (d.exec() != QDialog::Accepted) return;

    const double ht = montant->value();
    const double tva = ht * Produit::TAUX_TVA, total = ht + tva;
    QString texteMotif = motif->currentText();
    if (!detail->text().trimmed().isEmpty()) texteMotif += " : " + detail->text().trimmed();
    texteMotif = texteMotif.left(400);
    QString remboursement = remb->currentText();
    if (reference->isVisible()) remboursement += " n° " + reference->text().trimmed();
    remboursement = remboursement.left(200);
    const bool avecPaquets = cadre->isVisible();
    const bool remettre = avecPaquets && enStock->isChecked();

    // ---- enregistrement (transaction : avoir + paquets + stock + crédit) ----
    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();
    QString numero;
    for (int essai = 0; essai < 3 && numero.isEmpty(); ++essai) {
        const QString n = nouveauNumeroAvoir();
        QSqlQuery q;
        q.prepare("INSERT INTO AVOIR (NUM_AVOIR, ID_COMMANDE, NUM_FACTURE, DATE_AVOIR, MONTANT_HT, MONTANT_TVA, MONTANT_TTC, "
                  "MOTIF, REMBOURSEMENT, REMIS_EN_STOCK) VALUES (:n, :c, :f, TRUNC(SYSDATE), :ht, :tva, :ttc, :m, :r, :s)");
        q.bindValue(":n", n);
        q.bindValue(":c", idCommande);
        q.bindValue(":f", numFacture);
        q.bindValue(":ht", ht);
        q.bindValue(":tva", tva);
        q.bindValue(":ttc", total);
        q.bindValue(":m", texteMotif);
        q.bindValue(":r", remboursement);
        q.bindValue(":s", remettre ? 1 : 0);
        if (q.exec()) numero = n;
    }
    bool ok = !numero.isEmpty();
    QStringList rendusTexte;
    for (const ProduitRendu &p : produits) {
        if (!ok || !avecPaquets || p.rendus() <= 0) continue;
        QSqlQuery q;
        q.prepare("INSERT INTO AVOIR_LIGNE (NUM_AVOIR, ID_PRODUIT, PAQUETS) VALUES (:n, :p, :q)");
        q.bindValue(":n", numero);
        q.bindValue(":p", p.idProduit);
        q.bindValue(":q", p.rendus());
        ok = q.exec();
        if (ok && remettre) {                  // retour en stock (PRODUIT.QUANTITE = paquets)
            QSqlQuery s;
            s.prepare("UPDATE PRODUIT SET QUANTITE = NVL(QUANTITE, 0) + :q WHERE ID_PRODUIT = :id");
            s.bindValue(":q", p.rendus());
            s.bindValue(":id", p.idProduit);
            ok = s.exec() && s.numRowsAffected() > 0;
        }
        rendusTexte << QString("%1 × %2").arg(p.rendus()).arg(p.nom);
    }
    if (ok && paiement == "À crédit") {
        QSqlQuery q;
        q.prepare("UPDATE CLIENTS SET CREDIT = GREATEST(0, NVL(CREDIT, 0) - :m) WHERE ID = :id");
        q.bindValue(":m", total);
        q.bindValue(":id", c.getIdClient());
        ok = q.exec();
    }
    if (!ok) {
        db.rollback();
        Fenetre::message(this, "Facture d'avoir", "L'avoir n'a pas pu être enregistré dans la base (rien n'a été changé).",
                         Fenetre::Erreur);
        return;
    }
    db.commit();
    Commande::journaliser(idCommande, "Avoir",
                          QString("Avoir %1 sur la facture %2 : %3 DT TTC (%4) · %5%6")
                              .arg(numero, numFacture, dtAv(total), texteMotif, remboursement,
                                   rendusTexte.isEmpty() ? QString()
                                                         : QString(" · rendus : %1%2").arg(rendusTexte.join(", "),
                                                                                           remettre ? " (remis en stock)" : "")));

    // ---- PDF : même présentation que la facture (AvoirImprimable, module Produits) ----
    AvoirImprimable doc;
    doc.numero = numero;
    doc.numFacture = numFacture;
    doc.idCommande = idCommande;
    doc.client = c.getClient();
    doc.adresse = c.getAdresse();
    doc.telephone = Commande::telephoneClient(c.getIdClient());
    doc.mfClient = matriculeFiscalClient(c.getIdClient());
    doc.motif = texteMotif;
    doc.remboursement = remboursement;
    doc.date = QDate::currentDate();
    doc.dateFacture = dateFacture;
    doc.ht = ht;
    doc.totalFactureHt = totalHt;
    doc.remisEnStock = remettre;
    for (const ProduitRendu &pr : produits)
        if (avecPaquets && pr.rendus() > 0) doc.lignes << AvoirImprimable::Ligne{pr.nom, pr.rendus(), pr.prixNet};
    const QString pdf = DevisUi::dossierDocuments("avoirs") + "/" + numero + ".pdf";
    QString erreurPdf;
    if (doc.exporterPdf(pdf, 1, &erreurPdf)) QDesktopServices::openUrl(QUrl::fromLocalFile(pdf));
    if (moduleActif(m_pageCommandes)) afficherCommandes();
    if (m_modeVentes) afficherVentes();

    // ---- e-mail au client : envoyé tout de suite (avoir en PDF, somme remboursée, comment) ----
    const QString mail = Commande::emailClient(c.getIdClient());
    QString resume = QString("Avoir %1 établi : %2 DT TTC.\n%3").arg(numero, dtAv(total), remboursement);
    if (remettre && !rendusTexte.isEmpty()) resume += "\nPaquets remis en stock : " + rendusTexte.join(", ");
    if (!DevisUi::emailValide(mail)) {
        Fenetre::message(this, "Facture d'avoir", resume + QString("\n\n%1 n'a pas d'adresse e-mail : remettez-lui le PDF imprimé.")
                                                               .arg(c.getClient()), Fenetre::Succes);
        return;
    }
    const QString paiementTexte =
        remboursement.startsWith("Remboursé en espèces") ? QString("Nous vous remboursons <b>%1 DT</b> en espèces.").arg(dtAv(total))
        : remboursement.startsWith("Remboursé par chèque") ? QString("Nous vous remboursons <b>%1 DT</b> par chèque (%2).").arg(dtAv(total), remboursement.section("n° ", 1).isEmpty() ? QString("chèque") : "n° " + remboursement.section("n° ", 1).toHtmlEscaped())
        : remboursement.startsWith("Remboursé par virement") ? QString("Nous vous remboursons <b>%1 DT</b> par virement bancaire (%2).").arg(dtAv(total), remboursement.section("n° ", 1).toHtmlEscaped())
        : remboursement.startsWith("À déduire") ? QString("Ce montant de <b>%1 DT</b> sera déduit de votre prochaine commande.").arg(dtAv(total))
        : remboursement.startsWith("Déduit du crédit") ? QString("Ce montant de <b>%1 DT</b> est déduit de votre crédit chez nous.").arg(dtAv(total))
        : QString("Ce montant de <b>%1 DT</b> est déduit de ce qu'il vous reste à payer.").arg(dtAv(total));
    QString rendusHtml;
    for (const ProduitRendu &pr : produits)
        if (avecPaquets && pr.rendus() > 0)
            rendusHtml += QString("<tr><td style=\"padding:7px 10px;border-bottom:1px solid #EAE2D5\">%1</td>"
                                  "<td style=\"padding:7px 10px;border-bottom:1px solid #EAE2D5;text-align:center\">%2 paquet(s)</td>"
                                  "<td style=\"padding:7px 10px;border-bottom:1px solid #EAE2D5;text-align:right\">%3 DT HT</td></tr>")
                              .arg(pr.nom.toHtmlEscaped()).arg(pr.rendus()).arg(dtAv(pr.prixNet * pr.rendus()));
    if (!rendusHtml.isEmpty())
        rendusHtml = "<p style=\"margin:14px 0 6px\"><b>Articles rendus</b></p>"
                     "<table style=\"border-collapse:collapse;width:100%\">" + rendusHtml + "</table>";
    const QString corpsMail =
        QString("<p>Bonjour <b>%1</b>,</p>"
                "<p>Nous avons établi la <b>facture d'avoir %2</b> sur votre facture <b>%3</b> (commande %4).<br>"
                "Motif : %5.</p>%6"
                "<table style=\"border-collapse:collapse;width:100%;margin-top:14px\">"
                "<tr><td style=\"padding:6px 10px;text-align:right\">Montant HT</td><td style=\"padding:6px 10px;text-align:right;width:160px\">%7 DT</td></tr>"
                "<tr><td style=\"padding:6px 10px;text-align:right\">TVA %8 %</td><td style=\"padding:6px 10px;text-align:right\">%9 DT</td></tr>"
                "<tr><td style=\"padding:10px;text-align:right;background:#0F6F74;color:#FFFDF8;font-size:17px;border-radius:8px 0 0 8px\">"
                "<b>Montant remboursé TTC</b></td><td style=\"padding:10px;text-align:right;background:#0F6F74;color:#FFFDF8;"
                "font-size:17px;border-radius:0 8px 8px 0\"><b>%10 DT</b></td></tr></table>"
                "<p style=\"margin-top:16px;padding:12px 14px;background:#E4EFEA;border-radius:10px;color:#0F6F74\">%11</p>"
                "<p>L'avoir est joint à cet e-mail (PDF). Merci pour votre confiance.</p>")
            .arg(Client::contact(c.getIdClient(), c.getClient()).toHtmlEscaped(), numero, numFacture, idCommande, texteMotif.toHtmlEscaped(), rendusHtml, dtAv(ht))
            .arg(qRound(Produit::TAUX_TVA * 100)).arg(dtAv(tva), dtAv(total), paiementTexte);
    const QString nomClient = c.getClient();
    MailLivraison::envoyerMessage(this, mail, QString("Dar el San3aa : avoir %1 · %2 DT remboursés").arg(numero, dtAv(total)),
                                  DevisUi::gabaritMail("ic_facture", "Votre avoir " + numero, corpsMail), pdf,
                                  QString("avoir_%1.pdf").arg(numero), DevisUi::iconesMail(),
                                  [this, idCommande, numero, mail, nomClient](bool ok, const QString &erreur) {
                                      Commande::journaliser(idCommande, "Avoir",
                                                            ok ? QString("Avoir %1 envoyé par e-mail (%2)").arg(numero, mail)
                                                               : QString("Avoir %1 non envoyé : %2").arg(numero, erreur.left(150)));
                                      if (!ok) Fenetre::message(this, "Facture d'avoir",
                                                                QString("L'avoir %1 n'a pas pu être envoyé à %2 :\n%3")
                                                                    .arg(numero, nomClient, erreur.left(300)), Fenetre::Alerte);
                                  });
    Fenetre::message(this, "Facture d'avoir", resume + QString("\n\nEnvoyé à %1 (%2).").arg(nomClient, mail), Fenetre::Succes);
}
