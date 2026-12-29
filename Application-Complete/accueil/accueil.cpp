#include "accueil.h"
#include <QSqlError>
#include "produit.h"
#include "commande.h"
#include "parametres.h"
#include "design.h"
#include "langue.h"
#include <QSqlQuery>
#include <QVariant>
#include <algorithm>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QSet>
#include <QSettings>
#include <QSqlDatabase>
#include <QUuid>
#ifdef AVEC_CLIENT
#include "client.h"
#endif
#ifdef AVEC_EMPLOYE
#include "employe.h"
#endif
#ifdef AVEC_EQUIPEMENT
#include "equipement.h"
#endif
#ifdef AVEC_FOURNISSEUR
#include "fournisseur.h"
#endif

//  MODULE ACCUEIL - partie MÉTIER (code) : requêtes SQL du tableau de bord
//  Rapidité : chaque table est lue en UNE requête. Avant, la page en envoyait une par chiffre
//  (COUNT, SUM...) et par période, plus une par article vendu : une quarantaine à chaque ouverture.

namespace {

// "XS:2;S:4;M:4" -> 10 pièces
int piecesDuPaquet(const QString &composition)
{
    int n = 0;
    for (int pieces : Produit::lireComposition(composition)) n += pieces;
    return n;
}

} // namespace

//  VENTES PAR JOUR (commandes non annulées) : tous les totaux de la page en sont tirés
//  (mois, 14 derniers jours, périodes comparées...), sans autre requête.
//
//  Chiffre d'achats : la base n'enregistre pas les achats de chaque vente, on calcule le coût
//  d'achat de ce qui a été VENDU, avec le prix d'achat d'une pièce (attribut PRODUIT.PRIX_ACHAT) :
//      achat d'une ligne = paquets x pièces par paquet x prix d'achat d'une pièce
//      bénéfice = chiffre d'affaires - achats        taux = bénéfice / chiffre d'affaires
VentesParJour VentesParJour::lire()
{
    VentesParJour v;
    QSqlQuery q;
    // 1) chiffre d'affaires et nombre de commandes de chaque jour
    q.prepare("SELECT TO_CHAR(TRUNC(DATE_COMMANDE), 'YYYY-MM-DD'), NVL(SUM(MONTANT), 0), COUNT(*) FROM COMMANDE "
              "WHERE STATUT <> :annulee GROUP BY TRUNC(DATE_COMMANDE)");
    q.bindValue(":annulee", QStringLiteral("Annulée"));
    if (q.exec())
        while (q.next()) {
            TotalVentes &t = v.m_jours[QDate::fromString(q.value(0).toString(), Qt::ISODate)];
            t.ca = q.value(1).toDouble();
            t.nb = q.value(2).toInt();
        }
    // 2) coût d'achat des pièces vendues ce jour-là (la composition d'un paquet se compte ici, pas en SQL)
    q.prepare("SELECT TO_CHAR(TRUNC(m.DATE_COMMANDE), 'YYYY-MM-DD'), c.QUANTITE, NVL(c.COMPOSITION, p.TAILLE), p.PRIX_ACHAT "
              "FROM CONTENIR c JOIN COMMANDE m ON m.ID = c.ID_COMMANDE JOIN PRODUIT p ON p.ID_PRODUIT = c.ID_PRODUIT "
              "WHERE m.STATUT <> :annulee");
    q.bindValue(":annulee", QStringLiteral("Annulée"));
    if (q.exec())
        while (q.next()) {
            TotalVentes &t = v.m_jours[QDate::fromString(q.value(0).toString(), Qt::ISODate)];
            if (q.value(3).isNull()) ++t.sansPrix;        // prix d'achat pas encore saisi
            else t.achat += q.value(1).toInt() * piecesDuPaquet(q.value(2).toString()) * q.value(3).toDouble();
        }
    return v;
}

// Total des ventes de « debut » à « fin » (compris)
TotalVentes VentesParJour::entre(const QDate &debut, const QDate &fin) const
{
    TotalVentes total;
    for (auto it = m_jours.lowerBound(debut); it != m_jours.end() && it.key() <= fin; ++it) {
        total.ca += it->ca;
        total.nb += it->nb;
        total.achat += it->achat;
        total.sansPrix += it->sansPrix;
    }
    return total;
}

TotalVentes VentesParJour::total() const
{
    return m_jours.isEmpty() ? TotalVentes() : entre(m_jours.firstKey(), m_jours.lastKey());
}

// 12 totaux, de janvier à décembre
QList<TotalVentes> VentesParJour::parMois(int annee) const
{
    QList<TotalVentes> mois;
    for (int m = 1; m <= 12; ++m) {
        const QDate debut(annee, m, 1);
        mois << entre(debut, debut.addMonths(1).addDays(-1));
    }
    return mois;
}

//  CHIFFRE D'AFFAIRES PAR PÉRIODE (clic sur la carte « Chiffre d'affaires »)
//  Les deux périodes comparées ont la même durée :
//    Aujourd'hui      <-> Hier
//    Cette semaine    <-> Semaine dernière (du lundi au même jour de la semaine)
//    Ce mois          <-> Mois dernier (du 1er au même jour du mois)
//    Cette année      <-> Année dernière (du 1er janvier à la même date)
QList<PeriodeCA> VentesParJour::periodes(const QDate &aujourdhui) const
{
    const QDate lundi = aujourdhui.addDays(1 - aujourdhui.dayOfWeek());
    // même jour le mois / l'année d'avant (31 mars -> 28/29 février : QDate::addMonths s'en charge)
    const QDate moisAvant = aujourdhui.addMonths(-1), anAvant = aujourdhui.addYears(-1);
    auto periode = [this](const QString &nom, const QString &nomPrecedent, const QDate &debut, const QDate &fin,
                          const QDate &debutPrec, const QDate &finPrec) {
        const TotalVentes t = entre(debut, fin), avant = entre(debutPrec, finPrec);
        return PeriodeCA{nom, nomPrecedent, debut, fin, debutPrec, finPrec,
                         t.ca, avant.ca, t.nb, avant.nb, t.achat, avant.achat, t.sansPrix};
    };
    return {
        periode("Aujourd'hui", "Hier", aujourdhui, aujourdhui, aujourdhui.addDays(-1), aujourdhui.addDays(-1)),
        periode("Cette semaine", "Semaine dernière", lundi, aujourdhui, lundi.addDays(-7), aujourdhui.addDays(-7)),
        periode("Ce mois", "Mois dernier", QDate(aujourdhui.year(), aujourdhui.month(), 1), aujourdhui,
                QDate(moisAvant.year(), moisAvant.month(), 1), moisAvant),
        periode("Cette année", "Année dernière", QDate(aujourdhui.year(), 1, 1), aujourdhui,
                QDate(anAvant.year(), 1, 1), anAvant),
    };
}

//  TOUS LES CHIFFRES DE LA PAGE D'ACCUEIL (9 requêtes)
ChiffresAccueil Accueil::chiffres()
{
    ChiffresAccueil c;
    QSqlQuery q;
    c.jours = VentesParJour::lire();

    // Commandes : total, en préparation, livrées, passées aujourd'hui, à livrer aujourd'hui
    q.prepare("SELECT COUNT(*), "
              "SUM(CASE WHEN STATUT = :preparation THEN 1 ELSE 0 END), "
              "SUM(CASE WHEN STATUT = :livree THEN 1 ELSE 0 END), "
              "SUM(CASE WHEN TRUNC(DATE_COMMANDE) = TRUNC(SYSDATE) THEN 1 ELSE 0 END), "
              "SUM(CASE WHEN TRUNC(DATE_LIVRAISON) = TRUNC(SYSDATE) AND STATUT NOT IN (:livree2, :annulee) THEN 1 ELSE 0 END) "
              "FROM COMMANDE");
    q.bindValue(":preparation", QStringLiteral("Préparation"));
    q.bindValue(":livree", QStringLiteral("Livrée"));
    q.bindValue(":livree2", QStringLiteral("Livrée"));
    q.bindValue(":annulee", QStringLiteral("Annulée"));
    if (q.exec() && q.next()) {
        c.commandes = q.value(0).toInt();
        c.enPreparation = q.value(1).toInt();
        c.livrees = q.value(2).toInt();
        c.commandesDuJour = q.value(3).toInt();
        c.aLivrer = q.value(4).toInt();
    }
    // Employés : total + embauchés depuis le début du mois
    if (q.exec("SELECT COUNT(*), SUM(CASE WHEN DATE_EMBAUCHE >= TRUNC(SYSDATE, 'MM') THEN 1 ELSE 0 END) FROM EMPLOYE")
        && q.next()) {
        c.employes = q.value(0).toInt();
        c.nouveauxEmployes = q.value(1).toInt();
    }
    // Produits : nombre d'articles, paquets en stock, articles disponibles, articles presque épuisés
    q.prepare("SELECT COUNT(*), NVL(SUM(QUANTITE), 0), SUM(CASE WHEN QUANTITE > 0 THEN 1 ELSE 0 END), "
              "SUM(CASE WHEN QUANTITE <= :seuil THEN 1 ELSE 0 END) FROM PRODUIT");
    q.bindValue(":seuil", SEUIL_STOCK_FAIBLE);
    if (q.exec() && q.next()) {
        c.produits = q.value(0).toInt();
        c.paquetsStock = q.value(1).toInt();
        c.enStock = q.value(2).toInt();
        c.stockFaible = q.value(3).toInt();
    }
    // Équipements : total + en marche
    q.prepare("SELECT COUNT(*), SUM(CASE WHEN ETAT = :ok THEN 1 ELSE 0 END) FROM EQUIPEMENT");
    q.bindValue(":ok", QStringLiteral("Fonctionnel"));
    if (q.exec() && q.next()) {
        c.machines = q.value(0).toInt();
        c.machinesOk = q.value(1).toInt();
    }
    // La boutique qui achète le plus
    q.prepare("SELECT CLIENT, NVL(SUM(MONTANT), 0) FROM COMMANDE WHERE STATUT <> :annulee GROUP BY CLIENT ORDER BY 2 DESC");
    q.bindValue(":annulee", QStringLiteral("Annulée"));
    if (q.exec() && q.next())
        c.meilleureBoutique = q.value(0).toString();

    // Boutiques ajoutées ces 30 derniers jours, et les 4 dernières (« Nouveaux clients »)
    if (q.exec("SELECT NOM, VILLE, DATE_AJOUT FROM CLIENTS ORDER BY DATE_AJOUT DESC, ID DESC"))
        while (q.next()) {
            const ClientRecent client{q.value(0).toString(), q.value(1).toString(), q.value(2).toDate()};
            const bool recent = client.date >= QDate::currentDate().addDays(-30);
            if (recent) ++c.nouveauxClients;
            if (c.derniersClients.size() < 4) c.derniersClients << client;
            else if (!recent) break;
        }

    // Ventes de chaque article, du plus vendu au moins vendu (montant = paquets x prix du paquet)
    q.prepare("SELECT p.NOM, p.CATEGORIE, p.PRIX, p.TAILLE, v.PAQUETS FROM PRODUIT p JOIN "
              "(SELECT c.ID_PRODUIT, SUM(c.QUANTITE) AS PAQUETS FROM CONTENIR c JOIN COMMANDE m ON m.ID = c.ID_COMMANDE "
              " WHERE m.STATUT <> :annulee GROUP BY c.ID_PRODUIT) v ON v.ID_PRODUIT = p.ID_PRODUIT");
    q.bindValue(":annulee", QStringLiteral("Annulée"));
    if (q.exec())
        while (q.next()) {
            VenteArticle v{q.value(0).toString(), q.value(1).toString(), q.value(4).toInt()};
            v.montant = v.paquets * piecesDuPaquet(q.value(3).toString()) * q.value(2).toDouble();
            c.ventes << v;
        }
    std::sort(c.ventes.begin(), c.ventes.end(),
              [](const VenteArticle &a, const VenteArticle &b) { return a.montant > b.montant; });
    return c;
}

void Accueil::preparerBase()
{
    static bool fait = false;
    if (fait) return;
    fait = true;
    QSqlQuery test;
    if (test.exec("SELECT PRIX_ACHAT FROM PRODUIT WHERE 1 = 0")) return;
    QSqlQuery alter;
    if (!alter.exec("ALTER TABLE PRODUIT ADD (PRIX_ACHAT NUMBER(10,3))"))
        qWarning("PRODUIT.PRIX_ACHAT : %s", qPrintable(alter.lastError().text()));
}

QList<PrixAchatProduit> Accueil::prixAchat()
{
    QList<PrixAchatProduit> liste;
    QSqlQuery q;
    if (!q.exec("SELECT ID_PRODUIT, NOM, PRIX, PRIX_ACHAT FROM PRODUIT ORDER BY NOM"))
        return liste;
    while (q.next()) {
        PrixAchatProduit p;
        p.id = q.value(0).toInt();
        p.nom = q.value(1).toString();
        p.prixVente = q.value(2).toDouble();
        p.prixAchat = q.value(3).isNull() ? -1 : q.value(3).toDouble();
        liste.append(p);
    }
    return liste;
}

bool Accueil::enregistrerPrixAchat(int idProduit, double prix)
{
    QSqlQuery q;
    q.prepare("UPDATE PRODUIT SET PRIX_ACHAT = ? WHERE ID_PRODUIT = ?");
    q.addBindValue(prix < 0 ? QVariant(QMetaType::fromType<double>()) : QVariant(prix));
    q.addBindValue(idProduit);
    return q.exec();
}

//  MODULE ACCUEIL - partie MÉTIER : notes « à faire » (voir notesafaire.h)

namespace {

// ---- mémoire du mur : un groupe par utilisateur ----
QSettings memoire() { return QSettings("DarElSanaa", "NotesAccueil"); }

QString cleMemoire(const QString &nom)
{
    const QString u = Parametres::utilisateur().trimmed().toLower();
    return (u.isEmpty() ? QString("poste") : u) + '/' + nom;
}

QJsonArray lire(const QString &nom)
{
    return QJsonDocument::fromJson(memoire().value(cleMemoire(nom)).toByteArray()).array();
}

void ecrire(const QString &nom, const QJsonArray &a)
{
    memoire().setValue(cleMemoire(nom), QJsonDocument(a).toJson(QJsonDocument::Compact));
}

QJsonObject versJson(const NoteAFaire &n)
{
    return {{"cle", n.cle}, {"genre", int(n.genre)}, {"urgence", int(n.urgence)}, {"reference", n.reference},
            {"titre", n.titre}, {"detail", n.detail}, {"echeance", n.echeance.toString(Qt::ISODate)},
            {"cible", n.cible}, {"papier", n.papier}, {"suite", int(n.suite)}, {"texteSuite", n.texteSuite},
            {"demande", n.demande}};
}

NoteAFaire depuisJson(const QJsonObject &o)
{
    NoteAFaire n;
    n.cle = o["cle"].toString();
    n.genre = NoteAFaire::Genre(qBound(0, o["genre"].toInt(), NoteAFaire::NB_TOUS - 1));
    n.urgence = NoteAFaire::Urgence(qBound(0, o["urgence"].toInt(), int(NoteAFaire::Urgent)));
    n.reference = o["reference"].toString();
    n.titre = o["titre"].toString();
    n.detail = o["detail"].toString();
    n.echeance = QDate::fromString(o["echeance"].toString(), Qt::ISODate);
    n.cible = o["cible"].toString();
    n.papier = o["papier"].toInt();
    n.suite = NoteAFaire::Suite(qBound(0, o["suite"].toInt(), int(NoteAFaire::EncaisserCommande)));
    n.texteSuite = o["texteSuite"].toString();
    n.demande = o["demande"].toBool();
    return n;
}

QList<NoteAFaire> notesPerso()
{
    QList<NoteAFaire> liste;
    for (const QJsonValue &v : lire("perso")) liste << depuisJson(v.toObject());
    return liste;
}

void ecrirePerso(const QList<NoteAFaire> &liste)
{
    QJsonArray a;
    for (const NoteAFaire &n : liste) a << versJson(n);
    ecrire("perso", a);
}

// Toutes les notes jetées : celles du mur et celles de « Ma liste à faire »
QList<NoteJetee> toutesJetees()
{
    QList<NoteJetee> liste;
    const QDateTime limite = QDateTime::currentDateTime().addDays(-NotesAFaire::JOURS_CORBEILLE);
    for (const QJsonValue &v : lire("jetees")) {
        const QJsonObject o = v.toObject();
        NoteJetee j;
        j.note = depuisJson(o);
        j.date = QDateTime::fromString(o["jetee"].toString(), Qt::ISODate);
        j.reglee = o["reglee"].toBool();
        // effacée après 30 jours, sauf si elle cache encore une fiche à régler (elle reviendrait toute seule)
        if (j.date >= limite || (!j.reglee && !j.note.perso())) liste << j;
    }
    return liste;
}

void ecrireJetees(const QList<NoteJetee> &liste)
{
    QJsonArray a;
    for (const NoteJetee &j : liste) {
        QJsonObject o = versJson(j.note);
        o["jetee"] = j.date.toString(Qt::ISODate);
        o["reglee"] = j.reglee;
        a << o;
    }
    ecrire("jetees", a);
}

NoteAFaire::Urgence selonDate(const QDate &d)
{
    if (!d.isValid()) return NoteAFaire::Calme;
    const qint64 j = QDate::currentDate().daysTo(d);
    return j <= 0 ? NoteAFaire::Urgent : j <= 2 ? NoteAFaire::Bientot : NoteAFaire::Calme;
}

// « 6 bobines », « 40 m »
QString unites(double quantite, const QString &unite)
{
    return quantite >= 2 && unite.size() > 2 && !unite.endsWith('s') ? unite + 's' : unite;
}

QString nombre(double v) { return QLocale(QLocale::French).toString(v, 'g', 8); }

// Ce qui vient d'être lu : les notes et les genres lus sans erreur (une panne de la base ne classe rien)
struct Lecture
{
    QList<NoteAFaire> notes;
    QSet<int> genresLus;
};

#ifdef AVEC_EQUIPEMENT
// ---- machines : à réparer, entretien dû, entretien demandé ----
void lireMachines(Lecture &l)
{
    QString erreur;
    const QList<Equipement> machines = Equipement::lister(&erreur);
    if (!erreur.isEmpty()) return;
    const QDate aujourdhui = QDate::currentDate();
    QString erreurDemandes;
    QHash<int, DemandeEntretien> demandes;
    for (const DemandeEntretien &d : DemandeEntretien::lister(&erreurDemandes))
        if (d.statut != "Refusée") demandes.insert(d.idEquipement, d);
    QHash<int, QDate> prevus;
    for (const Planning &p : Planning::lister(aujourdhui.addYears(-1), aujourdhui.addYears(1)))
        if (!p.fait()) prevus.insert(p.idEquipement(), p.datePrevue());

    for (const Equipement &e : machines) {
        if (e.etat() == "Hors service") continue;
        // un couturier ne voit que ses machines, celles de tout le monde et les entretiens qu'on lui a confiés
        if (!Droits::peut("equipement", Droits::Modifier) && e.idEmploye() > 0 && e.idEmploye() != Droits::idEmploye()
            && !(demandes.contains(e.id()) && demandes[e.id()].idTechnicien == Droits::idEmploye()))
            continue;
        NoteAFaire n;
        n.cible = QString::number(e.id());
        n.reference = Identifiant::formater("EQP", e.id());
        n.titre = e.nom();
        Langue::nomPropre(e.nom());
        if (e.etat() == "En panne" || e.etat() == "En maintenance") {
            const bool panne = e.etat() == "En panne";
            n.genre = NoteAFaire::Reparer;
            n.cle = QString("reparer:%1:%2").arg(n.cible, e.etat());
            n.detail = demandes.contains(e.id()) && !demandes[e.id()].description.isEmpty()
                           ? demandes[e.id()].description
                       : panne ? QString("En panne : la machine est à l'arrêt.")
                               : QString("En maintenance : à remettre en marche.");
            n.urgence = panne ? NoteAFaire::Urgent : NoteAFaire::Bientot;
            n.suite = NoteAFaire::MachineEnMarche;
            n.texteSuite = "Remettre la machine en marche";
            l.notes << n;
            continue;
        }
        const bool demande = demandes.contains(e.id());
        const QDate du = demande && demandes[e.id()].jour.isValid() ? demandes[e.id()].jour
                         : prevus.contains(e.id())                  ? prevus[e.id()]
                                                   : e.derniereMaintenance().addDays(e.frequence());
        if (!demande && (!du.isValid() || aujourdhui.daysTo(du) > NotesAFaire::JOURS_AVANT)) continue;
        n.genre = NoteAFaire::Entretien;
        n.suite = NoteAFaire::NoterEntretien;
        n.texteSuite = "Noter l'entretien";
        n.demande = demande;
        if (demande) {
            const DemandeEntretien &d = demandes[e.id()];
            n.cle = QString("entretien:%1:d%2").arg(n.cible, d.dateDemande.toString("yyyyMMddHHmm"));
            n.detail = d.description.isEmpty() ? QString("Entretien demandé par %1").arg(d.demandeur) : d.description;
            n.echeance = d.jour;                       // vide tant que la demande n'est pas planifiée
            n.urgence = d.urgente ? NoteAFaire::Urgent : qMax(NoteAFaire::Bientot, selonDate(d.jour));
        } else {
            n.cle = QString("entretien:%1:%2").arg(n.cible, du.toString(Qt::ISODate));
            n.detail = QString("Entretien tous les %1 jours").arg(e.frequence());
            n.echeance = du;
            n.urgence = selonDate(du);
        }
        l.notes << n;
    }
    l.genresLus << NoteAFaire::Reparer;
    if (erreurDemandes.isEmpty()) l.genresLus << NoteAFaire::Entretien;
}
#endif

// ---- commandes : la prochaine étape de chacune ----
void lireCommandes(Lecture &l)
{
    const bool gestion = Droits::peut("commande", Droits::Modifier);
    // l'atelier (couturier) : ce qu'il faut fabriquer, sans le nom ni la fiche du client
    const bool atelier = !gestion && Droits::peut("equipement", Droits::Voir);
    if (!gestion && !atelier && !Droits::livreur()) return;
    QSet<QString> miennes;                         // livreur : ses livraisons
    if (Droits::livreur()) {
        QSqlQuery m;
        m.prepare("SELECT ID_COMMANDE FROM LIVRER WHERE ID_EMPLOYE = ?");
        m.addBindValue(Droits::idEmploye());
        if (!m.exec()) return;
        while (m.next()) miennes << m.value(0).toString();
    }
    const QMap<QString, QString> aFabriquer = Fabrication::etats();
    QSqlQuery q;
    if (!q.exec("SELECT ID, CLIENT, STATUT, DATE_LIVRAISON, LIVREUR, ADRESSE FROM COMMANDE "
                "WHERE ID LIKE 'CMD-%' AND STATUT IN (UNISTR('Pr\\00E9paration'), 'En cours') "
                "ORDER BY DATE_LIVRAISON, ID"))
        return;
    const QDate aujourdhui = QDate::currentDate();
    while (q.next()) {
        NoteAFaire n;
        n.cible = n.reference = q.value(0).toString();
        if (Droits::livreur() && !miennes.contains(n.cible)) continue;
        const QString client = q.value(1).toString(), statut = q.value(2).toString();
        const QString livreur = q.value(4).toString().trimmed(), adresse = q.value(5).toString().trimmed();
        n.echeance = q.value(3).toDate();
        n.titre = client;
        Langue::nomPropre(client);
        n.urgence = selonDate(n.echeance);
        if (aFabriquer.contains(n.cible)) {
            if (Droits::livreur()) continue;       // pas encore prête : rien à livrer
            n.genre = NoteAFaire::Fabriquer;
            n.cle = "fabriquer:" + n.cible;
            n.detail = Fabrication::resume(Fabrication::articles(n.cible));
            n.suite = NoteAFaire::MarquerFabrique;
            n.texteSuite = "Marquer fabriqué";
            if (atelier) {
                n.titre = n.detail;
                n.detail = QString("Pour la commande %1").arg(n.cible);
                n.cible.clear();
            }
            l.notes << n;
            continue;
        }
        if (atelier || (n.echeance.isValid() && aujourdhui.daysTo(n.echeance) > NotesAFaire::JOURS_AVANT)) continue;
        if (livreur.isEmpty()) {
            n.genre = NoteAFaire::Livreur;
            n.cle = "livreur:" + n.cible;
            n.detail = adresse.isEmpty() ? QString("Aucun livreur choisi") : QString("Aucun livreur choisi · %1").arg(adresse);
            n.suite = NoteAFaire::ChoisirLivreur;
            n.texteSuite = "Choisir le livreur";
        } else {
            const bool enRoute = statut == "En cours";
            n.genre = NoteAFaire::Livrer;
            n.cle = QString("livrer:%1:%2:%3").arg(n.cible, statut, n.echeance.toString(Qt::ISODate));
            Langue::nomPropre(livreur);
            n.detail = (enRoute ? QString("À livrer par le livreur %1") : QString("À expédier avec le livreur %1")).arg(livreur);
            if (Droits::livreur())                 // sa tournée : l'adresse, pas son propre nom
                n.detail = adresse.isEmpty() ? QString("Adresse à demander") : adresse;
            else if (!adresse.isEmpty()) n.detail += " · " + adresse;
            n.suite = NoteAFaire::AvancerCommande;
            n.texteSuite = enRoute ? "Marquer livrée" : "Expédier la commande";
        }
        l.notes << n;
    }
    l.genresLus << NoteAFaire::Livrer << NoteAFaire::Livreur << NoteAFaire::Fabriquer;
}

// ---- articles presque épuisés : à refaire (administrateur, magasinier, atelier) ----
void lireArticles(Lecture &l)
{
    if (!Droits::peut("produit", Droits::Modifier) && !Droits::peut("equipement", Droits::Voir)) return;
    QSqlQuery p;
    p.prepare("SELECT ID_PRODUIT, NOM, QUANTITE FROM PRODUIT WHERE QUANTITE <= ? ORDER BY QUANTITE, NOM");
    p.addBindValue(NotesAFaire::SEUIL_STOCK_FAIBLE);
    if (!p.exec()) {
        l.genresLus.remove(NoteAFaire::Fabriquer);   // lecture incomplète : rien n'est classé
        return;
    }
    while (p.next()) {
        NoteAFaire n;
        const int reste = p.value(2).toInt();
        n.genre = NoteAFaire::Fabriquer;
        n.cible = p.value(0).toString();
        n.cle = "stock:" + n.cible;
        n.reference = QString("PRD-%1").arg(p.value(0).toInt(), 4, 10, QChar('0'));   // comme la page Produits
        n.titre = p.value(1).toString();
        Langue::nomPropre(n.titre);
        n.detail = reste <= 0 ? QString("Plus aucun paquet en stock")
                              : QString("Il reste %1 paquet(s) en stock").arg(reste);
        n.urgence = reste <= 0 ? NoteAFaire::Urgent : NoteAFaire::Bientot;
        n.suite = NoteAFaire::LancerProduction;
        n.texteSuite = "Lancer la production";
        l.notes << n;
    }
}

#ifdef AVEC_FOURNISSEUR
// ---- fournisseurs : achats en cours (leur prochaine étape), matières sous le seuil ----
void lireFournisseurs(Lecture &l)
{
    QSqlQuery q;
    // achats créés ailleurs (page Stock) : ils reçoivent leur numéro DA-..., comme dans la page Achats
    if (!q.exec("SELECT COUNT(*) FROM ACHAT WHERE NUMERO_DEMANDE IS NULL")) return;
    if (q.next() && q.value(0).toInt() > 0) DemandeAchat::lister();

    struct Contenu { QString premier; int articles = 0; };
    QHash<QString, Contenu> contenus;
    QSet<int> dejaCommandes;
    if (q.exec("SELECT A.NUMERO_DEMANDE, A.QUANTITE, S.UNITE, S.NOM, A.ID_ARTICLE, A.STATUT FROM ACHAT A "
               "LEFT JOIN ARTICLE_STOCK S ON S.ID_ARTICLE = A.ID_ARTICLE ORDER BY A.ID_ACHAT"))
        while (q.next()) {
            const QString article = q.value(3).toString(), statut = q.value(5).toString();
            if (statut == "En attente" || statut == "Acceptée") dejaCommandes << q.value(4).toInt();
            Contenu &c = contenus[q.value(0).toString()];
            if (c.articles++ > 0) continue;
            Langue::nomPropre(article);
            c.premier = QString("%1 %2 de %3").arg(nombre(q.value(1).toDouble()),
                                                   unites(q.value(1).toDouble(), q.value(2).toString()), article);
        }

    const QDate aujourdhui = QDate::currentDate();
    if (!q.exec("SELECT NUMERO, FOURNISSEUR, STATUT, DATE_DEMANDE, DATE_LIVRAISON, DATE_RECEPTION, NVL(PAYEE, 0), LIGNES "
                "FROM DEMANDE_ACHAT ORDER BY DATE_DEMANDE, NUMERO"))
        return;
    while (q.next()) {
        const QString statut = q.value(2).toString();
        if (statut == "Refusée" || (statut == "Reçue" && q.value(6).toInt() != 0)) continue;
        NoteAFaire n;
        n.genre = NoteAFaire::Fournisseur;
        n.cible = n.reference = q.value(0).toString();
        n.cle = QString("achat:%1:%2").arg(n.cible, statut);
        n.titre = q.value(1).toString();
        Langue::nomPropre(n.titre);
        n.suite = NoteAFaire::AvancerAchat;
        const Contenu c = contenus.value(n.cible);
        QDate depuis = q.value(3).toDate();
        if (statut == "Brouillon") {
            for (const QString &ligne : q.value(7).toString().split(';', Qt::SkipEmptyParts))
                dejaCommandes << ligne.section('|', 0, 0).toInt();
            n.detail = "Demande d'achat à envoyer";
            n.suite = NoteAFaire::OuvrirAchats;
            n.texteSuite = "Ouvrir les achats";
        } else if (statut == "Envoyée") {
            n.detail = QString("Réponse à obtenir : %1").arg(c.premier);
            n.texteSuite = "Marquer accepté";
        } else if (statut == "Acceptée") {
            n.detail = QString("Marchandise à recevoir : %1").arg(c.premier);
            n.echeance = q.value(4).toDate();          // livraison souhaitée
            n.texteSuite = "Marquer reçu";
        } else {
            depuis = q.value(5).toDate();
            n.detail = "Facture à payer";
            n.texteSuite = "Marquer payée";
        }
        if (c.articles > 1 && (statut == "Envoyée" || statut == "Acceptée"))
            n.detail += QString(" (+ %1)").arg(c.articles - 1);
        const qint64 jours = depuis.isValid() ? depuis.daysTo(aujourdhui) : 0;
        n.urgence = n.echeance.isValid() ? selonDate(n.echeance)
                    : jours >= 14 ? NoteAFaire::Urgent : jours >= 7 ? NoteAFaire::Bientot : NoteAFaire::Calme;
        l.notes << n;
    }
    for (const ArticleStock &a : Stock::articles()) {
        if (!a.enAlerte() || dejaCommandes.contains(a.id)) continue;
        NoteAFaire n;
        n.genre = NoteAFaire::Fournisseur;
        n.cible = QString::number(a.id);
        n.cle = "matiere:" + n.cible;
        n.reference = Identifiant::formater("ART", a.id);
        n.titre = a.nom;
        Langue::nomPropre(a.nom);
        n.detail = a.fournisseur.isEmpty() ? QString("Il reste %1 %2 : à commander").arg(nombre(a.quantite), unites(a.quantite, a.unite))
                                           : QString("Il reste %1 %2 : à commander chez %3")
                                                 .arg(nombre(a.quantite), unites(a.quantite, a.unite), a.fournisseur);
        n.urgence = a.quantite <= 0 ? NoteAFaire::Urgent : NoteAFaire::Bientot;
        n.suite = NoteAFaire::OuvrirAchats;
        n.texteSuite = "Ouvrir les achats";
        l.notes << n;
    }
    l.genresLus << NoteAFaire::Fournisseur;
}
#endif

// ---------------- seulement dans « Ma liste à faire » ----------------

// ---- devis : à envoyer, sans réponse, bientôt expirés ----
void lireDevis(Lecture &l)
{
    if (!Droits::peut("commande", Droits::Modifier)) return;
    const QDate aujourdhui = QDate::currentDate();
    for (const Devis &d : Devis::lister()) {
        const qint64 age = d.date.isValid() ? d.date.date().daysTo(aujourdhui) : 0;
        NoteAFaire n;
        n.genre = NoteAFaire::Devis;
        n.cible = n.reference = d.numero;
        n.cle = QString("devis:%1:%2").arg(d.numero, d.statutAffiche());
        n.titre = d.client;
        Langue::nomPropre(d.client);
        if (d.statut == "Brouillon") {
            n.detail = "Devis prêt, pas encore envoyé au client";
            n.urgence = age >= 2 ? NoteAFaire::Bientot : NoteAFaire::Calme;
        } else if (d.expire()) {
            if (d.validite.daysTo(aujourdhui) > 30) continue;     // trop vieux : ce client a renoncé
            n.detail = "Devis expiré sans réponse : à renouveler ou à classer";
            n.urgence = NoteAFaire::Bientot;
        } else if (d.statut == "Envoyé" && (age >= 3 || aujourdhui.daysTo(d.validite) <= 2)) {
            n.detail = age <= 1 ? QString("Devis envoyé, réponse attendue")
                                : QString("Devis envoyé il y a %1 jours, pas de réponse").arg(age);
            n.echeance = d.validite;
            n.urgence = qMax(selonDate(d.validite), age >= 7 ? NoteAFaire::Bientot : NoteAFaire::Calme);
        } else {
            continue;
        }
        l.notes << n;
    }
    l.genresLus << NoteAFaire::Devis;
}

#ifdef AVEC_CLIENT
// ---- boutiques : les plus pressées de la page Clients (à encaisser, à relancer) ----
void lireClients(Lecture &l)
{
    if (!Droits::peut("client", Droits::Modifier)) return;
    QString erreur;
    const QHash<QString, SuiviClient> suivis = Suivi::charger(&erreur);
    if (!erreur.isEmpty()) return;
    int combien = 0;
    for (const ActionClient &a : Suivi::actions(suivis)) {
        if (a.dejaFait() || a.perdue) continue;
        if (++combien > NotesAFaire::MAX_CLIENTS) break;
        NoteAFaire n;
        n.genre = NoteAFaire::Client;
        n.cible = a.idClient;
        n.cle = QString("client:%1:%2:%3").arg(a.idClient).arg(int(a.raison)).arg(a.commandes.join('+'));
        n.titre = suivis.value(a.idClient).client.getNom();
        Langue::nomPropre(n.titre);
        n.detail = a.pourquoi;
        n.urgence = a.raison == ActionClient::Relancer                       ? NoteAFaire::Calme
                    : a.raison == ActionClient::Encaisser && a.jours > 30    ? NoteAFaire::Urgent
                                                                             : NoteAFaire::Bientot;
        l.notes << n;
    }
    // genre pas « lu » : la liste est coupée, une boutique absente n'est pas forcément réglée
}
#endif

#ifdef AVEC_EMPLOYE
// ---- plannings des employés à valider (cette semaine et la suivante) ----
void lirePlannings(Lecture &l)
{
    if (!Droits::peut("employe", Droits::Modifier)) return;
    const QDate lundi = Employe::lundiDeSemaine(QDate::currentDate());
    for (const QDate &semaine : {lundi, lundi.addDays(7)}) {
        QString erreur;
        QSet<int> employes;
        for (const CreneauEmploiTemps &c : Employe::listerEmploiTempsSemaine(semaine, &erreur))
            if (c.statut == "EN_ATTENTE") employes << c.idEmploye;
        if (!erreur.isEmpty()) return;
        if (employes.isEmpty()) continue;
        NoteAFaire n;
        n.genre = NoteAFaire::Planning;
        n.cible = semaine.toString(Qt::ISODate);
        n.cle = "planning:" + n.cible;
        n.titre = QString("Planning du %1").arg(semaine.toString("dd/MM"));
        n.detail = QString("%1 employé(s) attendent la validation de leur planning").arg(employes.size());
        n.echeance = semaine;
        n.urgence = selonDate(semaine);
        l.notes << n;
    }
    l.genresLus << NoteAFaire::Planning;
}
#endif

// ---- livreur : ce qu'il a livré et qui n'est pas payé ----
void lireEncaissements(Lecture &l)
{
    if (!Droits::livreur()) return;
    QSqlQuery q;
    q.prepare("SELECT C.ID, C.CLIENT, C.DATE_LIVRAISON, C.ADRESSE FROM COMMANDE C JOIN LIVRER V ON V.ID_COMMANDE = C.ID "
              "WHERE V.ID_EMPLOYE = ? AND C.STATUT = ? AND C.PAIEMENT = 'En attente' ORDER BY C.DATE_LIVRAISON, C.ID");
    q.addBindValue(Droits::idEmploye());
    q.addBindValue(QStringLiteral("Livrée"));
    if (!q.exec()) return;
    while (q.next()) {
        NoteAFaire n;
        n.genre = NoteAFaire::Encaisser;
        n.cible = n.reference = q.value(0).toString();
        n.cle = "encaisser:" + n.cible;
        n.titre = q.value(1).toString();
        Langue::nomPropre(n.titre);
        n.detail = "Commande livrée, paiement à encaisser";
        const QString adresse = q.value(3).toString().trimmed();
        if (!adresse.isEmpty()) n.detail += " · " + adresse;
        const QDate livree = q.value(2).toDate();
        n.urgence = livree.isValid() && livree.daysTo(QDate::currentDate()) >= 7 ? NoteAFaire::Urgent : NoteAFaire::Bientot;
        n.suite = NoteAFaire::EncaisserCommande;
        n.texteSuite = "Encaisser";
        l.notes << n;
    }
    l.genresLus << NoteAFaire::Encaisser;
}

// Ce que le mur et la liste ont en commun
void lireMur(Lecture &l)
{
    if (!QSqlDatabase::database().isOpen()) return;
#ifdef AVEC_EQUIPEMENT
    if (Droits::peut("equipement", Droits::Voir)) lireMachines(l);
#endif
    lireCommandes(l);
    lireArticles(l);
#ifdef AVEC_FOURNISSEUR
    if (Droits::peut("fournisseur", Droits::Voir)) lireFournisseurs(l);
#endif
}

// Sans les notes jetées, avec les notes perso, les plus urgentes d'abord puis la date la plus proche.
// Jetée : cachée tant que la fiche n'a pas changé ; réglée dès qu'elle ne demande plus rien.
QList<NoteAFaire> trier(const Lecture &l)
{
    QSet<QString> presentes, cachees;
    for (const NoteAFaire &n : l.notes) presentes << n.cle;
    QList<NoteJetee> corbeille = toutesJetees();
    bool change = false;
    for (NoteJetee &j : corbeille) {
        if (j.reglee || j.note.perso()) continue;
        const bool ancienClient = j.note.genre == NoteAFaire::Client
                                  && j.date.daysTo(QDateTime::currentDateTime()) >= NotesAFaire::JOURS_CLIENT;
        if (ancienClient) j.reglee = change = true;
        else if (l.genresLus.contains(j.note.genre) && !presentes.contains(j.note.cle)) j.reglee = change = true;
        else cachees << j.note.cle;
    }
    if (change) ecrireJetees(corbeille);

    QList<NoteAFaire> notes;
    for (const NoteAFaire &n : l.notes)
        if (!cachees.contains(n.cle)) notes << n;
    for (NoteAFaire n : notesPerso()) {
        n.urgence = selonDate(n.echeance);
        notes << n;
    }
    std::stable_sort(notes.begin(), notes.end(), [](const NoteAFaire &a, const NoteAFaire &b) {
        if (a.urgence != b.urgence) return a.urgence > b.urgence;
        if (a.echeance.isValid() != b.echeance.isValid()) return a.echeance.isValid();
        return a.echeance < b.echeance;
    });
    return notes;
}

} // namespace

QString NoteAFaire::quand() const
{
    if (!echeance.isValid()) return QString();
    const qint64 j = QDate::currentDate().daysTo(echeance);
    if (j < -1) return QString("Retard %1 jours").arg(-j);
    if (j == -1) return "Retard 1 jour";
    if (j == 0) return "Aujourd'hui";
    if (j == 1) return "Demain";
    return QString("Dans %1 jours").arg(j);
}

QString NotesAFaire::nomGenre(NoteAFaire::Genre genre)
{
    switch (genre) {
    case NoteAFaire::Reparer:     return "Réparer";
    case NoteAFaire::Entretien:   return "Entretien";
    case NoteAFaire::Livrer:      return "Livrer";
    case NoteAFaire::Livreur:     return "Livreur";
    case NoteAFaire::Fabriquer:   return "Fabriquer";
    case NoteAFaire::Fournisseur: return "Fournisseur";
    case NoteAFaire::Devis:       return "Devis";
    case NoteAFaire::Client:      return "Client";
    case NoteAFaire::Planning:    return "Planning";
    case NoteAFaire::Encaisser:   return "Encaisser";
    default:                      return "Mes notes";
    }
}

QList<NoteAFaire> NotesAFaire::lister()
{
    Lecture l;
    lireMur(l);
    QList<NoteAFaire> notes = trier(l);
    // Notes déplacées à la main : elles gardent leur place ; une nouvelle note urgente passe devant
    QHash<QString, int> rangs;
    const QStringList ordre = memoire().value(cleMemoire("ordre")).toStringList();
    for (int i = 0; i < ordre.size(); ++i) rangs.insert(ordre[i], i);
    if (!rangs.isEmpty()) {
        auto rang = [&rangs](const NoteAFaire &n) {
            const auto it = rangs.constFind(n.cle);
            return it != rangs.constEnd() ? *it : n.urgence == NoteAFaire::Urgent ? -1 : int(rangs.size());
        };
        std::stable_sort(notes.begin(), notes.end(),
                         [&rang](const NoteAFaire &a, const NoteAFaire &b) { return rang(a) < rang(b); });
    }
    return notes;
}

QList<NoteAFaire> NotesAFaire::maListe()
{
    Lecture l;
    lireMur(l);
    if (QSqlDatabase::database().isOpen()) {
        lireDevis(l);
#ifdef AVEC_CLIENT
        lireClients(l);
#endif
        lireEncaissements(l);
#ifdef AVEC_EMPLOYE
        lirePlannings(l);
#endif
    }
    QList<NoteAFaire> notes = trier(l);
    for (NoteAFaire &n : notes)
        if (!suitePermise(n)) {
            n.suite = NoteAFaire::Aucune;
            n.texteSuite.clear();
        }
    return notes;
}

bool NotesAFaire::suitePermise(const NoteAFaire &n)
{
    switch (n.suite) {
    case NoteAFaire::Aucune:            return false;
    case NoteAFaire::MachineEnMarche:   return Droits::peut("equipement", Droits::Modifier);
    case NoteAFaire::NoterEntretien:    return Droits::peut("equipement", Droits::Voir);   // couturier : voir + entretien
    case NoteAFaire::AvancerCommande:   // le livreur livre ce qui est expédié
        return Droits::peut("commande", Droits::Modifier) || (Droits::livreur() && n.texteSuite == "Marquer livrée");
    case NoteAFaire::EncaisserCommande: return Droits::peut("commande", Droits::Voir);
    case NoteAFaire::ChoisirLivreur:
    case NoteAFaire::MarquerFabrique:   return Droits::peut("commande", Droits::Modifier);
    case NoteAFaire::LancerProduction:  return Droits::peut("employe", Droits::Modifier);
    case NoteAFaire::AvancerAchat:      return Droits::peut("fournisseur", Droits::Modifier);
    case NoteAFaire::OuvrirAchats:      return Droits::peut("fournisseur", Droits::Voir);
    }
    return false;
}

MaJournee NotesAFaire::maJournee()
{
    MaJournee j;
#ifdef AVEC_EMPLOYE
    const QDate aujourdhui = QDate::currentDate();
    for (const CreneauEmploiTemps &c : Employe::listerEmploiTempsSemaine(aujourdhui)) {
        if (c.idEmploye != Droits::idEmploye() || c.jourDate != aujourdhui) continue;
        if (c.statut != "ACCEPTE" && c.statut != "ENVOYE") continue;   // pas encore validé : rien d'officiel
        j.prevue = true;
        j.repos = c.categorieTemps == "Repos" || c.heureDebut.isEmpty();
        j.debut = c.heureDebut;
        j.fin = c.heureFin;
        j.tache = c.tache.trimmed();
        break;
    }
#endif
    return j;
}

void NotesAFaire::rappeler(const NoteAFaire &n, const QDateTime &quand)
{
    QJsonArray a;
    for (const RappelNote &r : rappels())
        if (r.cle != n.cle)
            a << QJsonObject{{"cle", r.cle}, {"titre", r.titre}, {"detail", r.detail}, {"quand", r.quand.toString(Qt::ISODate)}};
    if (quand.isValid())
        a << QJsonObject{{"cle", n.cle}, {"titre", n.titre}, {"detail", n.detail}, {"quand", quand.toString(Qt::ISODate)}};
    ecrire("rappels", a);
}

QList<RappelNote> NotesAFaire::rappels()
{
    QList<RappelNote> liste;
    for (const QJsonValue &v : lire("rappels")) {
        const QJsonObject o = v.toObject();
        const RappelNote r{o["cle"].toString(), o["titre"].toString(), o["detail"].toString(),
                           QDateTime::fromString(o["quand"].toString(), Qt::ISODate)};
        if (r.quand.isValid()) liste << r;
    }
    std::sort(liste.begin(), liste.end(), [](const RappelNote &a, const RappelNote &b) { return a.quand < b.quand; });
    return liste;
}

QList<NoteJetee> NotesAFaire::faitesAujourdhui()
{
    QList<NoteJetee> liste = toutesJetees();
    const QDate aujourdhui = QDate::currentDate();
    liste.removeIf([&aujourdhui](const NoteJetee &j) { return j.date.date() != aujourdhui; });
    return liste;
}

bool NotesAFaire::ouvrirALaConnexion()
{
    return memoire().value(cleMemoire("fermee")).toString() != QDate::currentDate().toString(Qt::ISODate);
}

void NotesAFaire::pasAujourdhui(bool oui)
{
    if (oui) memoire().setValue(cleMemoire("fermee"), QDate::currentDate().toString(Qt::ISODate));
    else memoire().remove(cleMemoire("fermee"));
}

QList<NoteJetee> NotesAFaire::jetees()
{
    QList<NoteJetee> liste = toutesJetees();
    liste.removeIf([](const NoteJetee &j) { return j.note.genre >= NoteAFaire::NB_GENRES; });   // pas sur le mur
    return liste;
}

void NotesAFaire::jeter(const NoteAFaire &n)
{
    if (n.perso()) {
        QList<NoteAFaire> liste = notesPerso();
        liste.removeIf([&n](const NoteAFaire &x) { return x.cle == n.cle; });
        ecrirePerso(liste);
    }
    QList<NoteJetee> corbeille = toutesJetees();
    corbeille.removeIf([&n](const NoteJetee &j) { return j.note.cle == n.cle; });
    corbeille.prepend({n, QDateTime::currentDateTime(), false});
    ecrireJetees(corbeille);
}

void NotesAFaire::remettre(const QString &cle)
{
    QList<NoteJetee> corbeille = toutesJetees();
    for (int i = 0; i < corbeille.size(); ++i) {
        if (corbeille[i].note.cle != cle) continue;
        if (corbeille[i].note.perso()) {
            QList<NoteAFaire> liste = notesPerso();
            liste << corbeille[i].note;
            ecrirePerso(liste);
        }
        corbeille.removeAt(i);
        ecrireJetees(corbeille);
        return;
    }
}

void NotesAFaire::enregistrerPerso(NoteAFaire &n)
{
    n.genre = NoteAFaire::Perso;
    n.titre = n.titre.simplified().left(LONGUEUR_PERSO);
    QList<NoteAFaire> liste = notesPerso();
    if (n.cle.isEmpty()) {
        n.cle = "perso:" + QUuid::createUuid().toString(QUuid::WithoutBraces);
        liste << n;
    } else {
        for (NoteAFaire &x : liste)
            if (x.cle == n.cle) x = n;
    }
    ecrirePerso(liste);
}

void NotesAFaire::garderOrdre(const QStringList &cles)
{
    memoire().setValue(cleMemoire("ordre"), cles);
}
