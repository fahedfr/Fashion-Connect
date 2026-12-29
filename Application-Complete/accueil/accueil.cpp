// =============================================================================
//  MODULE ACCUEIL - partie MÉTIER (code) : requêtes SQL du tableau de bord
// -----------------------------------------------------------------------------
//  Rapidité : chaque table est lue en UNE requête. Avant, la page en envoyait une par chiffre
//  (COUNT, SUM...) et par période, plus une par article vendu : une quarantaine à chaque ouverture.
// =============================================================================
#include "accueil.h"
#include "produit.h"     // composition d'un paquet

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <algorithm>

namespace {

// "XS:2;S:4;M:4" -> 10 pièces
int piecesDuPaquet(const QString &composition)
{
    int n = 0;
    for (int pieces : Produit::lireComposition(composition)) n += pieces;
    return n;
}

} // namespace

// ---------------------------------------------------------------------------
//  VENTES PAR JOUR (commandes non annulées) : tous les totaux de la page en sont tirés
//  (mois, 14 derniers jours, périodes comparées...), sans autre requête.
//
//  Chiffre d'achats : la base n'enregistre pas les achats de chaque vente, on calcule le coût
//  d'achat de ce qui a été VENDU, avec le prix d'achat d'une pièce (attribut PRODUIT.PRIX_ACHAT) :
//      achat d'une ligne = paquets x pièces par paquet x prix d'achat d'une pièce
//      bénéfice = chiffre d'affaires - achats        taux = bénéfice / chiffre d'affaires
// ---------------------------------------------------------------------------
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

// ---------------------------------------------------------------------------
//  CHIFFRE D'AFFAIRES PAR PÉRIODE (clic sur la carte « Chiffre d'affaires »)
//  Les deux périodes comparées ont la même durée :
//    Aujourd'hui      <-> Hier
//    Cette semaine    <-> Semaine dernière (du lundi au même jour de la semaine)
//    Ce mois          <-> Mois dernier (du 1er au même jour du mois)
//    Cette année      <-> Année dernière (du 1er janvier à la même date)
// ---------------------------------------------------------------------------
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

// ---------------------------------------------------------------------------
//  TOUS LES CHIFFRES DE LA PAGE D'ACCUEIL (9 requêtes)
// ---------------------------------------------------------------------------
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
