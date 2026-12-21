// MODULES ACCUEIL + PRODUIT + COMMANDE (un dossier par module) - Dar el san3aa : version autonome (style liquide)
#include "darsan3a.h"
#include "produit.h"
#include "commande.h"
#include "commandechart.h"
#include "accueil.h"
#include "mainwindow.h"
#include "ui_darsan3a.h"

// =============================================================================
//  accueil/accueil.cpp
// =============================================================================
namespace fichier_accueil_accueil_cpp {}
using namespace fichier_accueil_accueil_cpp;
// =============================================================================
//  MODULE ACCUEIL - partie MÉTIER (code) : requêtes SQL du tableau de bord
// =============================================================================
// (#include "accueil.h" : dans ce fichier)
// (#include "produit.h" : dans ce fichier)
#include <algorithm>

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QVariantList>

namespace fichier_accueil_accueil_cpp {

// Une seule valeur (COUNT, SUM...) ; 0 si erreur
double valeur(const QString &sql, const QVariantList &params = {})
{
    QSqlQuery q;
    q.prepare(sql);
    for (const QVariant &p : params)
        q.addBindValue(p);
    return (q.exec() && q.next()) ? q.value(0).toDouble() : 0.0;
}

} // namespace

PoulsAtelier Accueil::pouls()
{
    PoulsAtelier p;
    p.commandes = int(valeur("SELECT COUNT(*) FROM COMMANDE"));
    p.livrees = int(valeur("SELECT COUNT(*) FROM COMMANDE WHERE STATUT = ?", {QStringLiteral("Livrée")}));
    p.produits = int(valeur("SELECT COUNT(*) FROM PRODUIT"));
    p.enStock = int(valeur("SELECT COUNT(*) FROM PRODUIT WHERE QUANTITE > 0"));
    p.machines = int(valeur("SELECT COUNT(*) FROM EQUIPEMENT"));
    p.machinesOk = int(valeur("SELECT COUNT(*) FROM EQUIPEMENT WHERE ETAT = ?", {QStringLiteral("Fonctionnel")}));
    return p;
}

// CA des nbJours derniers jours (aujourd'hui compris), le plus ancien d'abord ; commandes non annulées
QList<double> Accueil::caParJour(int nbJours)
{
    QList<double> jours(nbJours, 0.0);
    const QDate debut = QDate::currentDate().addDays(-(nbJours - 1));
    QSqlQuery q;
    q.prepare("SELECT TO_CHAR(TRUNC(DATE_COMMANDE), 'YYYY-MM-DD'), NVL(SUM(MONTANT), 0) FROM COMMANDE "
              "WHERE STATUT <> ? AND DATE_COMMANDE >= TRUNC(SYSDATE) - ? "
              "GROUP BY TRUNC(DATE_COMMANDE)");
    q.addBindValue(QStringLiteral("Annulée"));
    q.addBindValue(nbJours - 1);
    if (!q.exec()) return jours;
    while (q.next()) {
        const qint64 i = debut.daysTo(QDate::fromString(q.value(0).toString(), Qt::ISODate));
        if (i >= 0 && i < nbJours) jours[int(i)] += q.value(1).toDouble();
    }
    return jours;
}

ChiffresAccueil Accueil::chiffres()
{
    const QString debutMois = "TRUNC(SYSDATE, 'MM')";
    const QString annulee = QStringLiteral("Annulée");
    ChiffresAccueil c;

    // Employés : total + embauchés ce mois
    c.employes = valeur("SELECT COUNT(*) FROM EMPLOYE");
    c.nouveauxEmployes = valeur("SELECT COUNT(*) FROM EMPLOYE WHERE DATE_EMBAUCHE >= " + debutMois);

    // Produits : nombre d'articles + paquets en stock
    c.produits = valeur("SELECT COUNT(*) FROM PRODUIT");
    c.paquetsStock = valeur("SELECT NVL(SUM(QUANTITE), 0) FROM PRODUIT");

    // Commandes : total + en préparation
    c.commandes = valeur("SELECT COUNT(*) FROM COMMANDE");
    c.enPreparation = valeur("SELECT COUNT(*) FROM COMMANDE WHERE STATUT = ?", {QStringLiteral("Préparation")});

    // Chiffre d'affaires : commandes non annulées (total, mois en cours, mois dernier)
    c.chiffreAffaires = valeur("SELECT NVL(SUM(MONTANT), 0) FROM COMMANDE WHERE STATUT <> ?", {annulee});
    c.caMois = valeur("SELECT NVL(SUM(MONTANT), 0) FROM COMMANDE WHERE STATUT <> ? "
                      "AND DATE_COMMANDE >= " + debutMois, {annulee});
    c.caMoisPrecedent = valeur("SELECT NVL(SUM(MONTANT), 0) FROM COMMANDE WHERE STATUT <> ? "
                               "AND DATE_COMMANDE >= ADD_MONTHS(" + debutMois + ", -1) "
                               "AND DATE_COMMANDE < " + debutMois, {annulee});

    // Chiffre d'achats (prix d'achat des pièces vendues) : total, ce mois, même durée le mois dernier
    const QDate aujourdhui = QDate::currentDate();
    const QDate premier(aujourdhui.year(), aujourdhui.month(), 1);
    const QDate moisAvant = aujourdhui.addMonths(-1);
    c.achats = achatsEntre(QDate(1900, 1, 1), aujourdhui.addYears(10), &c.lignesSansPrix);
    c.achatsMois = achatsEntre(premier, aujourdhui);
    c.achatsMoisPrecedent = achatsEntre(QDate(moisAvant.year(), moisAvant.month(), 1), moisAvant);
    return c;
}

// ---------------------------------------------------------------------------
//  CHIFFRE D'AFFAIRES PAR PÉRIODE (clic sur la carte « Chiffre d'affaires »)
//  Commandes non annulées ; les deux périodes comparées ont la même durée :
//    Aujourd'hui      <-> Hier
//    Cette semaine    <-> Semaine dernière (du lundi au même jour de la semaine)
//    Ce mois          <-> Mois dernier (du 1er au même jour du mois)
//    Cette année      <-> Année dernière (du 1er janvier à la même date)
// ---------------------------------------------------------------------------
double Accueil::caEntre(const QDate &debut, const QDate &fin, int *nbCommandes)
{
    QSqlQuery q;
    q.prepare("SELECT NVL(SUM(MONTANT), 0), COUNT(*) FROM COMMANDE WHERE STATUT <> ? "
              "AND DATE_COMMANDE >= TO_DATE(?, 'YYYY-MM-DD') AND DATE_COMMANDE < TO_DATE(?, 'YYYY-MM-DD') + 1");
    q.addBindValue(QStringLiteral("Annulée"));
    q.addBindValue(debut.toString("yyyy-MM-dd"));
    q.addBindValue(fin.toString("yyyy-MM-dd"));
    if (!q.exec() || !q.next()) {
        if (nbCommandes) *nbCommandes = 0;
        return 0.0;
    }
    if (nbCommandes) *nbCommandes = q.value(1).toInt();
    return q.value(0).toDouble();
}

QList<PeriodeCA> Accueil::chiffreAffairesParPeriode(const QDate &aujourdhui)
{
    const QDate lundi = aujourdhui.addDays(1 - aujourdhui.dayOfWeek());
    const QDate premierDuMois(aujourdhui.year(), aujourdhui.month(), 1);
    const QDate premierJanvier(aujourdhui.year(), 1, 1);
    // même jour le mois / l'année d'avant (31 mars -> 28/29 février : QDate::addMonths s'en charge)
    const QDate moisAvant = aujourdhui.addMonths(-1), anAvant = aujourdhui.addYears(-1);

    QList<PeriodeCA> liste = {
        {"Aujourd'hui", "Hier", aujourdhui, aujourdhui, aujourdhui.addDays(-1), aujourdhui.addDays(-1)},
        {"Cette semaine", "Semaine dernière", lundi, aujourdhui, lundi.addDays(-7), aujourdhui.addDays(-7)},
        {"Ce mois", "Mois dernier", premierDuMois, aujourdhui, QDate(moisAvant.year(), moisAvant.month(), 1), moisAvant},
        {"Cette année", "Année dernière", premierJanvier, aujourdhui, QDate(anAvant.year(), 1, 1), anAvant},
    };
    for (PeriodeCA &p : liste) {
        p.ca = caEntre(p.debut, p.fin, &p.nb);
        p.caPrec = caEntre(p.debutPrec, p.finPrec, &p.nbPrec);
        p.achat = achatsEntre(p.debut, p.fin, &p.sansPrix);
        p.achatPrec = achatsEntre(p.debutPrec, p.finPrec);
    }
    return liste;
}

// ---------------------------------------------------------------------------
//  CHIFFRE D'ACHATS ET BÉNÉFICE
//  La base n'enregistre pas (encore) les achats chez les fournisseurs : on calcule le coût
//  d'achat de ce qui a été VENDU, avec le prix d'achat d'une pièce (attribut PRODUIT.PRIX_ACHAT) :
//      achat d'une ligne = paquets x pièces par paquet x prix d'achat d'une pièce
//      bénéfice = chiffre d'affaires - achats        taux = bénéfice / chiffre d'affaires
// ---------------------------------------------------------------------------
namespace fichier_accueil_accueil_cpp {

// "XS:2;S:4;M:4" -> 10 pièces
int piecesDuPaquet(const QString &composition)
{
    int n = 0;
    for (const QString &morceau : composition.split(';', Qt::SkipEmptyParts))
        n += morceau.section(':', 1, 1).trimmed().toInt();
    return n;
}

} // namespace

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

double Accueil::achatsEntre(const QDate &debut, const QDate &fin, int *lignesSansPrix)
{
    if (lignesSansPrix) *lignesSansPrix = 0;
    QSqlQuery q;
    q.prepare("SELECT c.QUANTITE, NVL(c.COMPOSITION, p.TAILLE), p.PRIX_ACHAT FROM CONTENIR c "
              "JOIN COMMANDE m ON m.ID = c.ID_COMMANDE JOIN PRODUIT p ON p.ID_PRODUIT = c.ID_PRODUIT "
              "WHERE m.STATUT <> ? AND m.DATE_COMMANDE >= TO_DATE(?, 'YYYY-MM-DD') "
              "AND m.DATE_COMMANDE < TO_DATE(?, 'YYYY-MM-DD') + 1");
    q.addBindValue(QStringLiteral("Annulée"));
    q.addBindValue(debut.toString("yyyy-MM-dd"));
    q.addBindValue(fin.toString("yyyy-MM-dd"));
    if (!q.exec()) return 0.0;
    double total = 0;
    while (q.next()) {
        if (q.value(2).isNull()) {             // prix d'achat pas encore saisi
            if (lignesSansPrix) ++*lignesSansPrix;
            continue;
        }
        total += q.value(0).toInt() * piecesDuPaquet(q.value(1).toString()) * q.value(2).toDouble();
    }
    return total;
}

QList<double> Accueil::achatsParMois(int annee)
{
    QList<double> mois(12, 0.0);
    for (int m = 1; m <= 12; ++m) {
        const QDate debut(annee, m, 1);
        mois[m - 1] = achatsEntre(debut, debut.addMonths(1).addDays(-1));
    }
    return mois;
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

QList<double> Accueil::caParMois(int annee)
{
    QList<double> mois(12, 0.0);
    QSqlQuery q;
    q.prepare("SELECT EXTRACT(MONTH FROM DATE_COMMANDE), NVL(SUM(MONTANT), 0) FROM COMMANDE "
              "WHERE STATUT <> ? AND EXTRACT(YEAR FROM DATE_COMMANDE) = ? "
              "GROUP BY EXTRACT(MONTH FROM DATE_COMMANDE)");
    q.addBindValue(QStringLiteral("Annulée"));
    q.addBindValue(annee);
    if (!q.exec()) return mois;
    while (q.next()) {
        const int m = q.value(0).toInt();
        if (m >= 1 && m <= 12) mois[m - 1] = q.value(1).toDouble();
    }
    return mois;
}

QList<ActiviteAccueil> Accueil::dernieresCommandes(int nb)
{
    QList<ActiviteAccueil> liste;
    QSqlQuery q;
    if (!q.exec("SELECT ID, STATUT, CLIENT, DATE_COMMANDE, NVL(MONTANT, 0) FROM COMMANDE "
                "ORDER BY DATE_COMMANDE DESC, ID DESC"))
        return liste;
    while (liste.size() < nb && q.next())
        liste.append({q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                      q.value(3).toDate(), q.value(4).toDouble()});
    return liste;
}

QString Accueil::anciennete(const QDate &date)
{
    const qint64 jours = date.daysTo(QDate::currentDate());
    if (jours <= 0)
        return "Aujourd'hui";
    if (jours == 1)
        return "Hier";
    return QString("Il y a %1 jours").arg(jours);
}

// =============================================================================
//  TABLEAU DE BORD : meilleures boutiques, stock faible, commandes du jour
// =============================================================================
QList<BoutiqueTop> Accueil::meilleuresBoutiques(int nb)
{
    QList<BoutiqueTop> liste;
    QSqlQuery q;
    q.prepare("SELECT CLIENT, NVL(SUM(MONTANT), 0), COUNT(*) FROM COMMANDE WHERE STATUT <> ? "
              "GROUP BY CLIENT ORDER BY 2 DESC");
    q.addBindValue(QStringLiteral("Annulée"));
    if (!q.exec())
        return liste;
    while (liste.size() < nb && q.next())
        liste.append({q.value(0).toString(), q.value(1).toDouble(), q.value(2).toInt()});
    return liste;
}

int Accueil::articlesStockFaible(int seuil)
{
    return int(valeur("SELECT COUNT(*) FROM PRODUIT WHERE QUANTITE <= ?", {seuil}));
}

int Accueil::commandesDuJour()
{
    return int(valeur("SELECT COUNT(*) FROM COMMANDE WHERE DATE_COMMANDE >= TRUNC(SYSDATE) "
                      "AND DATE_COMMANDE < TRUNC(SYSDATE) + 1"));
}

// Ventes de chaque article (commandes non annulées), du plus vendu au moins vendu
QList<VenteArticle> Accueil::ventesArticles()
{
    QList<VenteArticle> liste;
    QSqlQuery q;
    q.prepare("SELECT c.ID_PRODUIT, SUM(c.QUANTITE) FROM CONTENIR c JOIN COMMANDE m ON m.ID = c.ID_COMMANDE "
              "WHERE m.STATUT <> ? GROUP BY c.ID_PRODUIT");
    q.addBindValue(QStringLiteral("Annulée"));
    if (!q.exec())
        return liste;
    while (q.next()) {
        VenteArticle v;
        v.id = q.value(0).toInt();
        v.paquets = q.value(1).toInt();
        Produit p;
        if (!p.charger(v.id))
            continue;                              // article supprimé depuis
        v.nom = p.nom();
        v.categorie = p.categorie();
        v.image = p.image();
        v.montant = v.paquets * p.prixPaquet();
        liste.append(v);
    }
    std::sort(liste.begin(), liste.end(), [](const VenteArticle &a, const VenteArticle &b) {
        return a.montant > b.montant;
    });
    return liste;
}

QList<ClientRecent> Accueil::derniersClients(int nb)
{
    QList<ClientRecent> liste;
    QSqlQuery q;
    if (!q.exec("SELECT NOM, VILLE, DATE_AJOUT FROM CLIENTS ORDER BY DATE_AJOUT DESC, ID DESC"))
        return liste;
    while (liste.size() < nb && q.next())
        liste.append({q.value(0).toString(), q.value(1).toString(), q.value(2).toDate()});
    return liste;
}

int Accueil::nouveauxClients(int jours)
{
    return int(valeur("SELECT COUNT(*) FROM CLIENTS WHERE DATE_AJOUT >= TRUNC(SYSDATE) - ?", {jours}));
}


// =============================================================================
//  accueil/accueilinterface.cpp
// =============================================================================
namespace fichier_accueil_accueilinterface_cpp {}
using namespace fichier_accueil_accueilinterface_cpp;
// =============================================================================
//  MODULE ACCUEIL - partie GRAPHIQUE (interface)
//  Page pageAccueil de mainwindow.ui : cartes des chiffres, accès aux modules, accès rapide,
//  activité récente, et placement plein écran. Les requêtes SQL sont dans accueil.cpp.
// =============================================================================
// (#include "accueilinterface.h" : dans ce fichier)
// (#include "fenetres.h" : dans ce fichier)
// (#include "design.h" : dans ce fichier)
// (#include "mainwindow.h" : dans ce fichier)
#include "ui_darsan3a.h"
// (#include "commandechart.h" : dans ce fichier)
// (#include "parametres.h" : dans ce fichier)
#ifdef AVEC_CLIENT
#include "client.h"          // tableau de bord : contrats en retard, pré-commandes au seuil
#endif
#include <QGraphicsDropShadowEffect>
#include <QGraphicsLayout>
#include <QGraphicsOpacityEffect>
#include <QElapsedTimer>
#include <QFile>
#include <QPointer>
#include <QPropertyAnimation>
#include <QRadialGradient>
#include <QTimer>
#include <QVariantAnimation>
#include <cmath>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QScrollArea>
#include <QTime>
#include <QDateTime>
#include <QButtonGroup>
#include <QEnterEvent>
#include <QResizeEvent>

#include <QDialog>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QHeaderView>
#include <QMessageBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QCursor>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QValueAxis>
#include <QtCharts/QAreaSeries>
#include <QtCharts/QCategoryAxis>
#include <QtCharts/QLineSeries>
#include <QtCharts/QPieSeries>
#include <QtCharts/QPieSlice>
#include <QtCharts/QSplineSeries>

#include <functional>

namespace fichier_accueil_accueilinterface_cpp {

// Rend un cadre (carte) cliquable : main au survol, info-bulle, action au clic gauche
class CarteCliquable : public QObject
{
public:
    CarteCliquable(QWidget *carte, const QString &aide, std::function<void()> action)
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
            return true;                       // la carte garde le clic (le relâchement lui revient)
        if (e->type() == QEvent::MouseButtonRelease
            && static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton
            && static_cast<QWidget *>(objet)->rect().contains(static_cast<QMouseEvent *>(e)->position().toPoint())) {
            m_action();
            return true;
        }
        return QObject::eventFilter(objet, e);
    }

private:
    std::function<void()> m_action;
};

QString dtAccueil(double v) { return QLocale(QLocale::French).toString(v, 'f', 3) + " DT"; }

} // namespace

// La page Accueil est dessinée dans mainwindow.ui (page pageAccueil du stackModules)
void MainWindow::initialiserModuleAccueil()
{
    // Les styles [class="glass"], [class="mod"], [class="kVal"]... dépendent d'une propriété dynamique
    // posée par setupUi() après le premier polish : on réapplique le style de la page.
    for (QWidget *w : ui->pageAccueil->findChildren<QWidget *>()) {
        w->style()->unpolish(w);
        w->style()->polish(w);
    }

    // Le fond et les icônes (QLabel) ne doivent pas bloquer les clics sur les cartes
    ui->bgFondAcc->setAttribute(Qt::WA_TransparentForMouseEvents);
    for (QLabel *l : ui->pageAccueil->findChildren<QLabel *>())
        if (l->objectName().startsWith("ic"))
            l->setAttribute(Qt::WA_TransparentForMouseEvents);

    // Cartes "modules" et accès rapides : même effet qu'un clic dans la sidebar
    const QList<QPair<QPushButton *, QPushButton *>> liens = {
        {ui->modEmployes, ui->btnEmployes},         {ui->modProduits, ui->btnProduits},
        {ui->modCommandes, ui->btnCommandes},       {ui->modClients, ui->btnClients},
        {ui->modFournisseurs, ui->btnFournisseurs}, {ui->modEquipements, ui->btnEquipements},
        {ui->btnQuickNew, ui->btnCommandes},        {ui->btnQuickProduits, ui->btnProduits}};
    for (const auto &lien : liens) {
        QPushButton *menu = lien.second;
        connect(lien.first, &QPushButton::clicked, this, [menu]() { menu->click(); });
    }

    // ---- 2 cartes en plus : « Chiffre d'achats » et « Taux de bénéfice » (même style que les autres) ----
    Accueil::preparerBase();                   // attribut PRODUIT.PRIX_ACHAT (prix d'achat d'une pièce)
    auto creerCarte = [this](const QString &nom, const QString &titre, const QString &icone, const QString &fond,
                             const QString &couleur, QLabel **valeur, QLabel **sous) {
        auto *carte = new QFrame(ui->pageAccueil);
        carte->setObjectName("kpi" + nom);
        carte->setProperty("class", "glass");
        auto *cercle = new QFrame(carte);
        cercle->setObjectName("circ_" + nom);
        cercle->setStyleSheet(QString("QFrame#circ_%1{background:%2;border:none;border-radius:22px;}").arg(nom, fond));
        cercle->setGeometry(14, 24, 44, 44);
        auto *ic = new QLabel(icone, cercle);
        ic->setObjectName("ic_" + nom);
        ic->setGeometry(0, 0, 44, 44);
        ic->setAlignment(Qt::AlignCenter);
        ic->setStyleSheet(QString("color:%1;font-size:12px;font-weight:bold;").arg(couleur));
        ic->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *t = new QLabel(titre, carte);
        t->setObjectName("kt_" + nom);
        t->setProperty("class", "kTitle");
        t->setGeometry(70, 14, 176, 18);
        *valeur = new QLabel("—", carte);
        (*valeur)->setObjectName("kv_" + nom);
        (*valeur)->setProperty("class", "kVal");
        (*valeur)->setGeometry(70, 32, 176, 34);
        *sous = new QLabel(carte);
        (*sous)->setObjectName("ks_" + nom);
        (*sous)->setProperty("class", "kSub");
        (*sous)->setGeometry(70, 66, 176, 16);
        carte->show();
        return carte;
    };
    QFrame *kpiAchats = creerCarte("Achats", "Chiffre d'achats", "↓DT", "rgba(217,100,15,0.16)", "#E2712B",
                                   &m_kvAchats, &m_ksAchats);
    QFrame *kpiMarge = creerCarte("Marge", "Taux de bénéfice", "%", "rgba(30,142,90,0.16)", "#13878A",
                                  &m_kvMarge, &m_ksMarge);

    // les 6 cartes sur la même ligne (dessin 1090 px : 6 x 163 px + 5 espaces de 12 px)
    const QList<QFrame *> kpis = {ui->kpiEmployes, ui->kpiProduits, ui->kpiCommandes, ui->kpiCA, kpiAchats, kpiMarge};
    const int largeurCarte = 163, espace = 12;
    for (int i = 0; i < kpis.size(); ++i) {
        QFrame *k = kpis[i];
        k->setGeometry(24 + i * (largeurCarte + espace), 88, largeurCarte, 92);
        for (QWidget *enfant : k->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
            const QString n = enfant->objectName();
            if (n.startsWith("circ_")) {                        // pastille un peu plus petite
                enfant->setGeometry(10, 26, 40, 40);
                enfant->setStyleSheet(enfant->styleSheet().replace("border-radius:22px", "border-radius:20px"));
                for (QWidget *ic : enfant->findChildren<QWidget *>()) ic->setGeometry(0, 0, 40, 40);
            } else if (n.startsWith("kt_")) {
                enfant->setGeometry(58, 14, largeurCarte - 62, 18);
            } else if (n.startsWith("kv_")) {
                enfant->setGeometry(58, 32, largeurCarte - 62, 34);
                enfant->setStyleSheet("font-size:20px;");          // les montants tiennent dans la carte
            } else if (n.startsWith("ks_")) {
                enfant->setGeometry(58, 66, largeurCarte - 62, 16);
            }
        }
    }

    // Les 6 cartes de chiffres du haut sont cliquables
    new CarteCliquable(ui->kpiEmployes, "Ouvrir le module Employés", [this] { ui->btnEmployes->click(); });
    new CarteCliquable(ui->kpiProduits, "Ouvrir le module Produits", [this] { ui->btnProduits->click(); });
    new CarteCliquable(ui->kpiCommandes, "Ouvrir le module Commandes", [this] { ui->btnCommandes->click(); });
    new CarteCliquable(ui->kpiCA, "Chiffre d'affaires : aujourd'hui, semaine, mois, année (comparaisons)",
                       [this] { afficherChiffreAffaires(0); });
    new CarteCliquable(kpiAchats, "Chiffre d'achats : aujourd'hui, semaine, mois, année (comparaisons)",
                       [this] { afficherChiffreAffaires(1); });
    new CarteCliquable(kpiMarge, "Taux de bénéfice : (chiffre d'affaires - achats) / chiffre d'affaires",
                       [this] { afficherChiffreAffaires(2); });

    // Positions d'origine (dessin 1090 x 762) : cartes, panneaux, titres et leur contenu
    for (QWidget *w : ui->pageAccueil->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
        if (w == ui->bgFondAcc)
            continue;
        m_geoAccueil.insert(w, w->geometry());
        for (QWidget *c : w->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
            m_geoAccueil.insert(c, c->geometry());
    }

    // Nouveau tableau de bord : il remplace l'ancien contenu de la page (voir en bas du fichier)
    construireTableauAccueil();
}

// La page Accueil est dessinée pour 1090 x 762 : dans une fenêtre plus grande, les cartes et
// les panneaux s'agrandissent dans la même proportion pour occuper toute la page.
// Dans chaque carte : ce qui est à droite (flèche, heure) reste collé à droite, ce qui traverse
// la carte s'élargit, le contenu reste centré en hauteur (en haut pour les deux panneaux du bas).
void MainWindow::placerElementsAccueil()
{
    if (m_tableauAccueil) {                    // le tableau de bord prend toute la page (mise en page automatique)
        m_tableauAccueil->setGeometry(ui->pageAccueil->rect());
        return;
    }
    if (m_geoAccueil.isEmpty())
        return;
    const double sx = qMax(1.0, ui->stackModules->width() / 1090.0);
    const double sy = qMax(1.0, ui->stackModules->height() / 762.0);

    for (QWidget *w : ui->pageAccueil->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
        if (!m_geoAccueil.contains(w))
            continue;
        const QRect r0 = m_geoAccueil.value(w);
        // (la petite barre orange devant « Accès aux modules » garde sa taille)
        const bool cadre = qobject_cast<QFrame *>(w) && !qobject_cast<QLabel *>(w) && r0.width() >= 40;
        // les cadres (cartes, panneaux) grandissent aussi en hauteur ; les textes gardent la leur
        const QRect r(qRound(r0.x() * sx), qRound(r0.y() * sy),
                      r0.width() >= 40 ? qRound(r0.width() * sx) : r0.width(),
                      cadre ? qRound(r0.height() * sy) : r0.height());
        w->setGeometry(r);

        const int dw = r.width() - r0.width();
        const int dh = r.height() - r0.height();
        const bool panneau = (w == ui->quickPanelAcc || w == ui->activityPanel);
        for (QWidget *c : w->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
            if (!m_geoAccueil.contains(c))
                continue;
            QRect g = m_geoAccueil.value(c);
            // horizontal : collé à droite, ou élargi s'il traverse le milieu de la carte
            if (g.left() > r0.width() / 2)
                g.translate(dw, 0);
            else if (g.right() > r0.width() / 2)
                g.setWidth(g.width() + dw);
            // vertical : un bouton qui couvre toute la carte la suit, sinon le contenu reste centré
            if (g.top() <= 4 && g.bottom() >= r0.height() - 5)
                g.setHeight(g.height() + dh);
            else if (!panneau)
                g.translate(0, dh / 2);
            c->setGeometry(g);
        }
    }
}

void MainWindow::actualiserAccueil()
{
    auto nombre = [](double v) { return QLocale(QLocale::French).toString(v, 'f', 0); };
    const ChiffresAccueil c = Accueil::chiffres();

    // ---- Employés : total + embauchés ce mois ----
    ui->kv_Employes->setText(nombre(c.employes));
    ui->ks_Employes->setText(QString("▲ %1 ce mois").arg(nombre(c.nouveauxEmployes)));

    // ---- Produits : nombre d'articles + paquets en stock ----
    ui->kv_Produits->setText(nombre(c.produits));
    ui->ks_Produits->setText(QString("● %1 paquets en stock").arg(nombre(c.paquetsStock)));

    // ---- Commandes : total + en préparation ----
    ui->kv_Commandes->setText(nombre(c.commandes));
    ui->ks_Commandes->setText(QString("● %1 en préparation").arg(nombre(c.enPreparation)));

    // ---- Chiffre d'affaires : évolution par rapport au mois dernier ----
    ui->kv_CA->setText(nombre(c.chiffreAffaires) + " DT");
    if (c.caMoisPrecedent > 0) {
        const double pct = (c.caMois - c.caMoisPrecedent) * 100.0 / c.caMoisPrecedent;
        ui->ks_CA->setText(QString("%1 %2 % ce mois").arg(pct >= 0 ? "▲" : "▼", nombre(qAbs(pct))));
    } else {
        ui->ks_CA->setText(QString("● %1 DT ce mois").arg(nombre(c.caMois)));
    }

    // ---- Chiffre d'achats : coût d'achat des pièces vendues, évolution sur le mois ----
    if (m_kvAchats) {
        m_kvAchats->setText(nombre(c.achats) + " DT");
        if (c.lignesSansPrix > 0)
            m_ksAchats->setText("prix d'achat à saisir");
        else if (c.achatsMoisPrecedent > 0) {
            const double pct = (c.achatsMois - c.achatsMoisPrecedent) * 100.0 / c.achatsMoisPrecedent;
            m_ksAchats->setText(QString("%1 %2 % ce mois").arg(pct >= 0 ? "▲" : "▼", nombre(qAbs(pct))));
        } else
            m_ksAchats->setText(QString("● %1 DT ce mois").arg(nombre(c.achatsMois)));
    }

    // ---- Taux de bénéfice : (CA - achats) / CA ----
    if (m_kvMarge) {
        if (c.chiffreAffaires > 0) {
            const double taux = (c.chiffreAffaires - c.achats) * 100.0 / c.chiffreAffaires;
            m_kvMarge->setText(QLocale(QLocale::French).toString(taux, 'f', 1) + " %");
            m_ksMarge->setText(QString("● bénéfice %1 DT").arg(nombre(c.chiffreAffaires - c.achats)));
        } else {
            m_kvMarge->setText("—");
            m_ksMarge->setText("● aucune vente");
        }
    }

    // ---- Activité récente : les 4 dernières commandes ----
    QLabel *textes[] = {ui->at0, ui->at1, ui->at2, ui->at3};
    QLabel *temps[]  = {ui->atm0, ui->atm1, ui->atm2, ui->atm3};
    QFrame *points[] = {ui->adot0, ui->adot1, ui->adot2, ui->adot3};
    const QList<ActiviteAccueil> activite = Accueil::dernieresCommandes(4);
    const int n = int(activite.size());
    for (int i = 0; i < n; ++i) {
        const ActiviteAccueil &a = activite[i];
        textes[i]->setText(QString("%1 %2 — %3").arg(a.idCommande, a.statut.toLower(), a.client));
        temps[i]->setText(Accueil::anciennete(a.date));
    }
    for (int i = 0; i < 4; ++i) {
        textes[i]->setVisible(i < n);
        temps[i]->setVisible(i < n);
        points[i]->setVisible(i < n);
    }
    if (n == 0) {
        ui->at0->setText("Aucune commande pour le moment");
        ui->at0->setVisible(true);
    }

    majTableauAccueil();                       // nouveau tableau de bord
}

// -----------------------------------------------------------------------------
//  Clic sur les cartes « Chiffre d'affaires », « Chiffre d'achats », « Taux de bénéfice » :
//  une fenêtre à 4 onglets.
//    1) Chiffre d'affaires   : aujourd'hui / semaine / mois / année + comparaison + graphique par mois
//    2) Chiffre d'achats     : coût d'achat des pièces vendues, mêmes périodes et comparaisons
//    3) Taux de bénéfice     : (CA - achats) / CA par période, évolution en points
//    4) Prix d'achat         : saisie du prix d'achat d'une pièce de chaque article (PRODUIT.PRIX_ACHAT)
//  Chaque période est comparée à la même durée de la période précédente (hier, semaine dernière...).
// -----------------------------------------------------------------------------
void MainWindow::afficherChiffreAffaires(int onglet)
{
    const QDate aujourdhui = QDate::currentDate();
    const QList<PeriodeCA> periodes = Accueil::chiffreAffairesParPeriode(aujourdhui);
    const QLocale fr(QLocale::French);
    const int annee = aujourdhui.year();
    bool relancer = false;                       // après « Enregistrer les prix » : on rouvre la fenêtre

    QDialog fenetre(this);
    fenetre.setWindowTitle("Chiffre d'affaires, achats et bénéfice");
    fenetre.resize(980, 760);
    fenetre.setStyleSheet(
        "QDialog{background:#FAF6EF;}"
        + Fenetre::styleOnglets() +   // même style d'onglets dans tous les modules
        "QFrame[class=\"carteCA\"]{background:white;border:1px solid #EAE2D5;border-radius:14px;}"
        "QLabel{font-family:'DS Manrope';color:#16363A;background:transparent;}"
        "QLabel[class=\"titreCA\"]{font-size:13px;font-weight:bold;color:#4B6461;}"
        "QLabel[class=\"valeurCA\"]{font-family:'DS Playfair'; font-size:26px;font-weight:bold;color:#13878A;}"
        "QLabel[class=\"petitCA\"]{font-size:11px;color:#4B6461;}"
        "QTableWidget{background:white;border:1px solid #EAE2D5;border-radius:10px;gridline-color:#EAE2D5;}"
        "QHeaderView::section{background:#F3EDE3;color:#13878A;border:none;padding:6px;font-weight:bold;}"
        "QPushButton{background:#13878A;color:white;border:none;border-radius:8px;padding:9px 24px;font-weight:bold;}"
        "QPushButton:hover{background:#13878A;}");
    auto *racine = new QVBoxLayout(&fenetre);
    racine->setContentsMargins(22, 18, 22, 16);
    racine->setSpacing(12);

    // ---------- éléments communs ----------
    auto pourcent = [&fr](double v) { return fr.toString(v, 'f', 1) + " %"; };
    // badge d'évolution : hausse / baisse ; « hausseBonne » = false pour les achats (une hausse coûte)
    auto badge = [&](bool comparable, double variation, bool hausseBonne, const QString &unite, bool rienAvant,
                     QString &texte, QString &fond, QString &couleur) {
        if (!comparable) {
            texte = rienAvant ? QString("Nouveau") : QString("—");
            fond = "#E4EFEA";
            couleur = "#1DA19F";
            return;
        }
        const bool hausse = variation >= 0;
        texte = QString("%1 %2%3").arg(hausse ? "▲" : "▼", fr.toString(qAbs(variation), 'f', 1), unite);
        const bool bonne = hausse == hausseBonne;
        fond = bonne ? "#E2EEE4" : "#F6E1DA";
        couleur = bonne ? "#13878A" : "#B4432F";
    };
    // une carte de période (titre, dates, grande valeur, détail, badge, comparaison)
    auto carte = [&](const PeriodeCA &p, const QString &valeur, const QString &detail, const QString &texteBadge,
                     const QString &fond, const QString &couleur, const QString &comparaison) {
        auto *f = new QFrame;
        f->setProperty("class", "carteCA");
        auto *v = new QVBoxLayout(f);
        v->setContentsMargins(18, 14, 18, 14);
        v->setSpacing(4);
        auto *nom = new QLabel(p.nom.toUpper());
        nom->setProperty("class", "titreCA");
        auto *dates = new QLabel(p.debut == p.fin ? p.debut.toString("dd/MM/yyyy")
                                                  : QString("%1 → %2").arg(p.debut.toString("dd/MM"),
                                                                           p.fin.toString("dd/MM/yyyy")));
        dates->setProperty("class", "petitCA");
        auto *entete = new QHBoxLayout;
        entete->addWidget(nom);
        entete->addStretch();
        entete->addWidget(dates);
        v->addLayout(entete);
        auto *grand = new QLabel(valeur);
        grand->setProperty("class", "valeurCA");
        v->addWidget(grand);
        auto *petit = new QLabel(detail);
        petit->setProperty("class", "petitCA");
        petit->setWordWrap(true);
        v->addWidget(petit);
        auto *comp = new QLabel(QString("<span style='background:%1;color:%2;font-weight:bold;'>&nbsp;%3&nbsp;</span>"
                                        "&nbsp;&nbsp;<span style='color:#4B6461'>%4</span>")
                                    .arg(fond, couleur, texteBadge, comparaison));
        comp->setTextFormat(Qt::RichText);
        comp->setWordWrap(true);
        comp->setToolTip(QString("%1 : du %2 au %3").arg(p.nomPrecedent, p.debutPrec.toString("dd/MM/yyyy"),
                                                         p.finPrec.toString("dd/MM/yyyy")));
        v->addSpacing(4);
        v->addWidget(comp);
        return f;
    };
    // graphique en barres par mois (deux séries)
    auto graphique = [&](const QString &titre, const QString &nomA, const QList<double> &a, const QString &couleurA,
                         const QString &nomB, const QList<double> &b, const QString &couleurB) {
        auto *setA = new QBarSet(nomA);
        auto *setB = new QBarSet(nomB);
        setA->setColor(QColor(couleurA));
        setB->setColor(QColor(couleurB));
        double maximum = 0;
        QStringList mois;
        for (int m = 0; m < 12; ++m) {
            *setA << a.value(m);
            *setB << b.value(m);
            maximum = qMax(maximum, qMax(a.value(m), b.value(m)));
            mois << fr.standaloneMonthName(m + 1, QLocale::ShortFormat);
        }
        auto *series = new QBarSeries;
        series->append(setA);
        series->append(setB);
        auto *chart = new QChart;
        chart->addSeries(series);
        chart->setTitle(titre);
        QFont police = chart->titleFont();
        police.setPointSize(10);
        police.setBold(true);
        chart->setTitleFont(police);
        chart->setTitleBrush(QColor("#0F6F74"));
        auto *axeMois = new QBarCategoryAxis;
        axeMois->append(mois);
        chart->addAxis(axeMois, Qt::AlignBottom);
        series->attachAxis(axeMois);
        auto *axeDt = new QValueAxis;
        axeDt->setRange(0, maximum > 0 ? maximum * 1.15 : 100);
        axeDt->setLabelFormat("%.0f");
        axeDt->setTitleText("DT");
        chart->addAxis(axeDt, Qt::AlignLeft);
        series->attachAxis(axeDt);
        chart->legend()->setAlignment(Qt::AlignBottom);
        chart->setAnimationOptions(QChart::SeriesAnimations);
        chart->setBackgroundRoundness(14);
        auto *vue = new QChartView(chart);
        vue->setRenderHint(QPainter::Antialiasing);
        vue->setMinimumHeight(260);
        return vue;
    };
    auto page = [](QWidget *haut, QWidget *grille, QWidget *bas) {
        auto *w = new QWidget;
        auto *v = new QVBoxLayout(w);
        v->setContentsMargins(0, 12, 0, 0);
        v->setSpacing(12);
        if (haut) v->addWidget(haut);
        v->addWidget(grille);
        if (bas) v->addWidget(bas, 1);
        return w;
    };
    auto grille2x2 = [](const QList<QFrame *> &cartes) {
        auto *w = new QWidget;
        auto *g = new QGridLayout(w);
        g->setContentsMargins(0, 0, 0, 0);
        g->setSpacing(14);
        for (int i = 0; i < cartes.size(); ++i) g->addWidget(cartes[i], i / 2, i % 2);
        return w;
    };
    const QList<double> caAnnee = Accueil::caParMois(annee), caAvant = Accueil::caParMois(annee - 1);
    const QList<double> achatAnnee = Accueil::achatsParMois(annee), achatAvant = Accueil::achatsParMois(annee - 1);
    auto jusquAujourdhui = [&](QList<double> l) {          // les mois à venir restent vides
        for (int m = aujourdhui.month(); m < 12; ++m) l[m] = 0;
        return l;
    };
    auto plurielCmd = [](int n) { return QString("%1 commande%2").arg(n).arg(n > 1 ? "s" : ""); };

    auto *onglets = new QTabWidget;

    // ========== 1) CHIFFRE D'AFFAIRES ==========
    {
        QList<QFrame *> cartes;
        for (const PeriodeCA &p : periodes) {
            double pct = 0;
            const bool comparable = p.evolution(&pct);
            QString t, fond, couleur;
            badge(comparable, pct, true, " %", p.ca > 0, t, fond, couleur);
            cartes << carte(p, dtAccueil(p.ca), plurielCmd(p.nb), t, fond, couleur,
                            QString("%1 : %2 (%3)").arg(p.nomPrecedent, dtAccueil(p.caPrec), plurielCmd(p.nbPrec)));
        }
        onglets->addTab(page(nullptr, grille2x2(cartes),
                             graphique(QString("Chiffre d'affaires par mois : %1 comparé à %2").arg(annee).arg(annee - 1),
                                       QString::number(annee - 1), caAvant, "#C4ECE2",
                                       QString::number(annee), jusquAujourdhui(caAnnee), "#13878A")),
                        "Chiffre d'affaires");
    }

    // ========== 2) CHIFFRE D'ACHATS ==========
    {
        int sansPrix = 0;
        Accueil::achatsEntre(QDate(1900, 1, 1), aujourdhui.addYears(10), &sansPrix);
        auto *note = new QLabel(
            sansPrix > 0
                ? QString("<span style='color:#B4432F;font-weight:bold'>%1 ligne(s) de commande ont des articles sans prix "
                          "d'achat</span> : elles ne sont pas comptées. Saisissez les prix dans l'onglet "
                          "« Prix d'achat des articles ».").arg(sansPrix)
                : QString("Coût d'achat des pièces vendues : paquets × pièces par paquet × prix d'achat d'une pièce "
                          "(onglet « Prix d'achat des articles »)."));
        note->setTextFormat(Qt::RichText);
        note->setWordWrap(true);
        QList<QFrame *> cartes;
        for (const PeriodeCA &p : periodes) {
            const bool comparable = p.achatPrec > 0;
            const double pct = comparable ? (p.achat - p.achatPrec) * 100.0 / p.achatPrec : 0;
            QString t, fond, couleur;
            badge(comparable, pct, false, " %", p.achat > 0, t, fond, couleur);   // une hausse des achats coûte
            cartes << carte(p, dtAccueil(p.achat),
                            p.sansPrix > 0 ? QString("%1 · %2 ligne(s) sans prix d'achat").arg(plurielCmd(p.nb)).arg(p.sansPrix)
                                           : plurielCmd(p.nb),
                            t, fond, couleur, QString("%1 : %2").arg(p.nomPrecedent, dtAccueil(p.achatPrec)));
        }
        onglets->addTab(page(note, grille2x2(cartes),
                             graphique(QString("Chiffre d'achats par mois : %1 comparé à %2").arg(annee).arg(annee - 1),
                                       QString::number(annee - 1), achatAvant, "#F4C29F",
                                       QString::number(annee), jusquAujourdhui(achatAnnee), "#E2712B")),
                        "Chiffre d'achats");
    }

    // ========== 3) TAUX DE BÉNÉFICE ==========
    {
        auto *note = new QLabel("Taux de bénéfice = (chiffre d'affaires − chiffre d'achats) ÷ chiffre d'affaires. "
                                "L'évolution est donnée en points (pts) par rapport à la période précédente.");
        note->setWordWrap(true);
        QList<QFrame *> cartes;
        for (const PeriodeCA &p : periodes) {
            double taux = 0, tauxAvant = 0;
            const bool aTaux = p.taux(&taux), aAvant = p.tauxPrec(&tauxAvant);
            QString t, fond, couleur;
            badge(aTaux && aAvant, taux - tauxAvant, true, " pts", aTaux, t, fond, couleur);
            cartes << carte(p, aTaux ? pourcent(taux) : QString("—"),
                            QString("Bénéfice %1  (CA %2 − achats %3)")
                                .arg(dtAccueil(p.benefice()), dtAccueil(p.ca), dtAccueil(p.achat)),
                            t, fond, couleur,
                            QString("%1 : %2 · bénéfice %3").arg(p.nomPrecedent, aAvant ? pourcent(tauxAvant) : QString("—"),
                                                                dtAccueil(p.beneficePrec())));
        }
        onglets->addTab(page(note, grille2x2(cartes),
                             graphique(QString("%1 : chiffre d'affaires et achats par mois (l'écart = bénéfice)").arg(annee),
                                       "Chiffre d'affaires", jusquAujourdhui(caAnnee), "#13878A",
                                       "Chiffre d'achats", jusquAujourdhui(achatAnnee), "#E2712B")),
                        "Taux de bénéfice");
    }

    // ========== 4) PRIX D'ACHAT DES ARTICLES ==========
    {
        const QList<PrixAchatProduit> produits = Accueil::prixAchat();
        auto *w = new QWidget;
        auto *v = new QVBoxLayout(w);
        v->setContentsMargins(0, 12, 0, 0);
        auto *aide = new QLabel("Prix payé au fournisseur pour <b>une pièce</b> de chaque article. "
                                "Laissez 0 si vous ne le connaissez pas encore.");
        aide->setTextFormat(Qt::RichText);
        v->addWidget(aide);
        auto *table = new QTableWidget(produits.size(), 4);
        table->setHorizontalHeaderLabels({"Article", "Prix de vente (pièce)", "Prix d'achat (pièce)", "Marge"});
        table->verticalHeader()->hide();
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->setSelectionMode(QAbstractItemView::NoSelection);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        QList<QDoubleSpinBox *> champs;
        for (int r = 0; r < produits.size(); ++r) {
            const PrixAchatProduit &p = produits[r];
            table->setItem(r, 0, new QTableWidgetItem(p.nom));
            auto *vente = new QTableWidgetItem(dtAccueil(p.prixVente));
            vente->setTextAlignment(Qt::AlignCenter);
            table->setItem(r, 1, vente);
            auto *champ = new QDoubleSpinBox;
            champ->setRange(0, 100000);
            champ->setDecimals(3);
            champ->setSuffix(" DT");
            champ->setValue(qMax(0.0, p.prixAchat));
            table->setCellWidget(r, 2, champ);
            champs << champ;
            auto *marge = new QTableWidgetItem;
            marge->setTextAlignment(Qt::AlignCenter);
            table->setItem(r, 3, marge);
            auto majMarge = [=, &fr]() {
                const double achat = champ->value();
                if (achat <= 0 || p.prixVente <= 0) {
                    marge->setText(achat <= 0 ? QString("prix d'achat à saisir") : QString("—"));
                    marge->setForeground(QColor("#B4432F"));
                    return;
                }
                const double taux = (p.prixVente - achat) * 100.0 / p.prixVente;
                marge->setText(fr.toString(taux, 'f', 1) + " %");
                marge->setForeground(taux >= 0 ? QColor("#13878A") : QColor("#B4432F"));
            };
            majMarge();
            connect(champ, &QDoubleSpinBox::valueChanged, table, majMarge);
        }
        v->addWidget(table, 1);
        auto *enregistrer = new QPushButton("Enregistrer les prix d'achat");
        enregistrer->setCursor(Qt::PointingHandCursor);
        connect(enregistrer, &QPushButton::clicked, &fenetre, [&, produits, champs] {
            int erreurs = 0;
            for (int r = 0; r < produits.size(); ++r) {
                const double prix = champs[r]->value() > 0 ? champs[r]->value() : -1;   // 0 = pas de prix
                if (prix == produits[r].prixAchat || (prix < 0 && produits[r].prixAchat < 0)) continue;
                if (!Accueil::enregistrerPrixAchat(produits[r].id, prix)) ++erreurs;
            }
            if (erreurs)
                Fenetre::warning(&fenetre, "Prix d'achat", QString("%1 prix n'ont pas pu être enregistrés.").arg(erreurs));
            relancer = true;                   // les chiffres sont recalculés avec les nouveaux prix
            fenetre.accept();
        });
        v->addWidget(enregistrer, 0, Qt::AlignRight);
        onglets->addTab(w, "Prix d'achat des articles");
    }

    onglets->setCurrentIndex(qBound(0, onglet, onglets->count() - 1));
    racine->addWidget(onglets, 1);

    // ---- bas : totaux + fermer ----
    const ChiffresAccueil c = Accueil::chiffres();
    auto *bas = new QHBoxLayout;
    const double tauxTotal = c.chiffreAffaires > 0 ? (c.chiffreAffaires - c.achats) * 100.0 / c.chiffreAffaires : 0;
    auto *total = new QLabel(QString("Depuis le début : CA <b>%1</b> · achats <b>%2</b> · bénéfice <b>%3</b> (%4)")
                                 .arg(dtAccueil(c.chiffreAffaires), dtAccueil(c.achats),
                                      dtAccueil(c.chiffreAffaires - c.achats), pourcent(tauxTotal)));
    total->setTextFormat(Qt::RichText);
    bas->addWidget(total);
    bas->addStretch();
    auto *fermer = new QPushButton("Fermer");
    fermer->setCursor(Qt::PointingHandCursor);
    connect(fermer, &QPushButton::clicked, &fenetre, &QDialog::accept);
    bas->addWidget(fermer);
    racine->addLayout(bas);
    fenetre.exec();

    if (relancer) {
        actualiserAccueil();                   // cartes de l'accueil à jour
        afficherChiffreAffaires(3);
    }
}

// =============================================================================
//  TABLEAU DE BORD ANIMÉ (remplace l'ancien contenu de la page Accueil, garde le fond d'origine)
//  Mélange du style du site Dar el San3aa et du tableau de bord « chiffres » :
//    - bandeau de grands mots en italique qui défile (points orange) ;
//    - héros sarcelle : date / heure en direct, « Bonjour, nom. » qui glisse (trait orange sous le nom),
//      points à surveiller, puces cochées, étincelles, fils, vagues ;
//      à droite le « Pouls de l'atelier » : 3 anneaux qui se remplissent (commandes livrées,
//      articles en stock, machines en marche) avec tête lumineuse, halo qui respire, pointillés qui tournent ;
//    - 6 tuiles colorées (employés, produits, commandes, CA, achats, bénéfice) : chiffre qui monte,
//      grande icône qui flotte, reflet qui passe ;
//    - chiffre d'affaires 14 jours / 12 mois : barres qui poussent en vague, courbe, moyenne, bulle au survol ;
//    - commandes par statut (anneau du module Commandes), ventes récentes : un seul bloc qui fait défiler
//      les articles vendus (zoom lent, glissement, rang, part des ventes, pause au survol),
//      panneau sarcelle « Votre progression ».
//  Les animations s'arrêtent quand la page est cachée. Rien ne mène vers un autre module
//  (seuls les deux boutons 14 jours / 12 mois changent le graphique).
// =============================================================================
namespace fichier_accueil_accueilinterface_cpp {

const QColor SARCELLE_FONCE("#0F6F74"), SARCELLE("#0F6F74"), SARCELLE_HEROS("#0F6F74"), ORANGE_APP("#E2712B"),
    PECHE("#E2712B"), TEXTE_DOUX("#4B6461");

const char *const STYLE_TABLEAU = R"(
QFrame#tableauAccueil { background:transparent; border:none; font-family:'DS Manrope'; }
QLabel { background:transparent; }
QFrame#carteGlobale { background:rgba(255,255,255,0.97); border:none; border-radius:30px; }
QFrame#panneauSombre { border:none; border-radius:28px;
    background:#0F6F74; }
QLabel[class="surTitre"] { color:#B9561A; font-size:11px; font-weight:800; letter-spacing:2px; }
QLabel[class="surTitreClair"] { color:#E2712B; font-size:11px; font-weight:800; letter-spacing:2px; }
QLabel[class="titreSite"] { color:#13878A; font-family:'DS Playfair'; font-size:24px; font-weight:800; }
QLabel[class="titreSiteClair"] { color:white; font-family:'DS Playfair'; font-size:22px; font-weight:800; }
QLabel#dateJour { color:#4B6461; font-size:13px; }
QFrame[class="carteI"] { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:22px; }
QFrame[class="carteII"] { background:#0F6F74; border:none; border-radius:22px; }
QFrame[class="carteIII"] { background:#FBEADB; border:1px solid #F4C29F; border-radius:22px; }
QFrame[class="tuilePeche"] { background:#FBEADB; border:1px solid #F4C29F; border-radius:22px; }
QFrame[class="progression"] { background:white; border:none; border-radius:20px; }
QLabel[class="titreProg"] { color:#13878A; font-size:13px; font-weight:800; }
QLabel[class="montantProg"] { color:#13878A; font-size:14px; font-weight:800; }
QLabel[class="infoProg"] { color:#4B6461; font-size:11px; }
QProgressBar { background:#F3EDE3; border:none; border-radius:4px; max-height:8px; min-height:8px; }
QProgressBar::chunk { border-radius:4px;
    background:#E2712B; }
QFrame[class="basculeFond"] { background:#F3EDE3; border:none; border-radius:16px; }
QPushButton[class="bascule"] { background:transparent; color:#4B6461; border:none; border-radius:12px;
    padding:5px 14px; font-size:11px; font-weight:700; }
QPushButton[class="bascule"]:hover { color:#13878A; }
QPushButton[class="bascule"]:checked { background:#0F6F74; color:white; }
QScrollBar:vertical { background:transparent; width:10px; margin:2px; }
QScrollBar::handle:vertical { background:rgba(0,107,112,0.35); border-radius:4px; min-height:30px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
)";

QString compact(double v)                          // 21078 -> « 21,1k »
{
    const QLocale fr(QLocale::French);
    if (qAbs(v) >= 1000000) return fr.toString(v / 1000000.0, 'f', 1) + "M";
    if (qAbs(v) >= 1000) return fr.toString(v / 1000.0, 'f', 1) + "k";
    return fr.toString(v, 'f', 0);
}

QString cheminPhoto(const QString &image)          // même règle que le module Produit
{
    if (image.isEmpty() || QFile::exists(image)) return image;
    const QString ressource = ":/icons/" + image;
    return QFile::exists(ressource) ? ressource : image;
}

// Titre du site : « debut » en gras sarcelle + « accent » en italique (Georgia) + « fin »
QString titreHtml(const QString &debut, const QString &accent, const QString &fin, const QString &couleurAccent)
{
    return QString("%1<span style=\"font-family:'DS Playfair'; font-style:italic; font-weight:500; color:%2;\">%3</span>%4")
        .arg(debut.toHtmlEscaped(), couleurAccent, accent.toHtmlEscaped(), fin.toHtmlEscaped());
}

QWidget *enteteSection(const QString &surTitre, const QString &debut, const QString &accent, const QString &fin,
                       bool clair = false)
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(4);
    auto *s = new QLabel(surTitre.toUpper());
    s->setProperty("class", clair ? "surTitreClair" : "surTitre");
    auto *t = new QLabel(titreHtml(debut, accent, fin, clair ? "#E2712B" : "#0F6F74"));
    t->setTextFormat(Qt::RichText);
    t->setProperty("class", clair ? "titreSiteClair" : "titreSite");
    v->addWidget(s);
    v->addWidget(t);
    return w;
}

// ---------- bandeau du site : grands mots en italique qui défilent, séparés par des points orange ----------
class RubanMots : public QWidget
{
public:
    explicit RubanMots(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedHeight(56);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        m_minuteur.setInterval(30);
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] { m_decalage += 1.0; update(); });
    }
    void setMots(const QStringList &mots) { m_mots = mots; update(); }

protected:
    void showEvent(QShowEvent *) override { m_minuteur.start(); }
    void hideEvent(QHideEvent *) override { m_minuteur.stop(); }
    void paintEvent(QPaintEvent *) override
    {
        if (m_mots.isEmpty()) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        QFont f("DS Manrope");
        f.setPixelSize(12);
        f.setWeight(QFont::DemiBold);
        f.setCapitalization(QFont::AllUppercase);
        f.setLetterSpacing(QFont::AbsoluteSpacing, 2.6);
        const QFontMetricsF m(f);
        const qreal ecart = 20, rayon = 5;
        qreal longueur = 0;
        for (const QString &s : m_mots) longueur += m.horizontalAdvance(s) + ecart * 2 + rayon * 2;
        const qreal debut = -std::fmod(m_decalage, longueur);
        const qreal y = height() / 2.0 + m.ascent() / 2.0 - 3;
        p.setFont(f);
        for (qreal base = debut; base < width(); base += longueur) {
            qreal x = base;
            for (const QString &s : m_mots) {
                p.setPen(ModeSombre::texte(QColor("#4B6461")));
                p.drawText(QPointF(x, y), s);
                x += m.horizontalAdvance(s) + ecart;
                {   // étoile à 8 branches entre les mots (motif de la carte de visite)
                    const QPointF c(x + rayon, height() / 2.0);
                    QPointF v[8];
                    for (int k = 0; k < 8; ++k)
                        v[k] = c + QPointF(rayon * std::cos(M_PI / 4 * k + M_PI / 8), rayon * std::sin(M_PI / 4 * k + M_PI / 8));
                    QPainterPath et;
                    int i = 0;
                    et.moveTo(v[0]);
                    for (int n = 0; n < 8; ++n) { i = (i + 3) % 8; et.lineTo(v[i]); }
                    p.setBrush(Qt::NoBrush);
                    p.setPen(QPen(ORANGE_APP, 1.1));
                    p.drawPath(et);
                }
                x += rayon * 2 + ecart;
            }
        }
        // fondu sur les bords
        // (couleur du fond de la carte : crème en clair, pétrole foncé en mode sombre)
        QLinearGradient g(0, 0, width(), 0);
        QColor bord = ModeSombre::fond(QColor(255, 253, 248));
        bord.setAlpha(250);
        QColor vide = bord;
        vide.setAlpha(0);
        g.setColorAt(0, bord);
        g.setColorAt(0.06, vide);
        g.setColorAt(0.94, vide);
        g.setColorAt(1, bord);
        p.fillRect(rect(), g);
        QPen couture(ModeSombre::bordure(QColor("#DCD2C1")), 1.2, Qt::CustomDashLine, Qt::FlatCap);   // points de couture
        couture.setDashPattern({5, 4});
        p.setPen(couture);
        p.drawLine(QPointF(0, 6.5), QPointF(width(), 6.5));
        p.drawLine(QPointF(0, height() - 6.5), QPointF(width(), height() - 6.5));
    }

private:
    QTimer m_minuteur;
    qreal m_decalage = 0;
    QStringList m_mots;
};

// ---------- « Ventes récentes » : un seul grand bloc qui fait défiler les articles vendus ----------
//  Chaque article reste 5 s : photo qui zoome lentement, puis le suivant arrive en glissant depuis la droite.
//  Pastille du rang (N°1, N°2...), compteur « 2 / 6 », points en bas, barre orange qui se remplit.
//  Au survol, le défilement se met en pause (rien n'est cliquable).
class DiaporamaVentes : public QWidget
{
public:
    struct Diapo
    {
        QPixmap photo;
        QString rang, categorie, nom, detail, part;
    };

    explicit DiaporamaVentes(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(330);
        m_horloge.start();
        m_minuteur.setInterval(33);
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] {
            const qint64 maintenant = m_horloge.elapsed();
            const qint64 dt = qMin<qint64>(maintenant - m_dernier, 100);
            m_dernier = maintenant;
            if (!m_survol && m_diapos.size() > 1) {
                m_temps += dt;
                if (m_temps >= DUREE) {            // article suivant
                    m_precedent = m_index;
                    m_index = (m_index + 1) % m_diapos.size();
                    m_temps = 0;
                }
            }
            update();
        });
    }
    void setDiapos(const QList<Diapo> &diapos)
    {
        m_diapos = diapos;
        m_caches.clear();
        m_index = 0;
        m_precedent = -1;
        m_temps = 0;
        update();
    }

protected:
    static constexpr int DUREE = 5000, TRANSITION = 900;

    void showEvent(QShowEvent *) override { m_dernier = m_horloge.elapsed(); m_minuteur.start(); }
    void hideEvent(QHideEvent *) override { m_minuteur.stop(); }
    void enterEvent(QEnterEvent *) override { m_survol = true; }
    void leaveEvent(QEvent *) override { m_survol = false; }
    void resizeEvent(QResizeEvent *) override { m_caches.clear(); }

    static qreal doux(qreal x) { x = qBound(0.0, x, 1.0); return 1 - std::pow(1 - x, 3); }

    // zone de la photo : partie droite de la carte (le texte est à gauche, sur la bande sarcelle)
    QRectF zonePhoto() const { const qreal x = width() * 0.40; return QRectF(x, 0, width() - x, height()); }

    // photo entière (jamais coupée), mise à l'échelle une seule fois et gardée en cache
    const QPixmap &photo(int i)
    {
        if (m_caches.size() != m_diapos.size()) m_caches = QList<QPixmap>(m_diapos.size());
        if (m_caches[i].isNull() && !m_diapos[i].photo.isNull()) {
            const QSizeF z = zonePhoto().size() * 0.84;
            m_caches[i] = m_diapos[i].photo.scaled((z * devicePixelRatioF()).toSize(), Qt::KeepAspectRatio,
                                                   Qt::SmoothTransformation);
        }
        return m_caches[i];
    }

    // dessine la photo i au centre de sa zone : léger zoom, glissement horizontal et opacité
    void dessinerPhoto(QPainter &p, int i, qreal avance, qreal decalage, qreal opacite)
    {
        const QPixmap &img = photo(i);
        const QRectF z = zonePhoto();
        p.save();
        p.setOpacity(opacite);
        if (img.isNull()) {
            p.setPen(TEXTE_DOUX);
            p.setFont(QFont("DS Manrope", 10));
            p.drawText(z.translated(decalage, 0), Qt::AlignCenter, "Pas de photo");
        } else {
            const qreal zoom = 1.0 + 0.04 * avance;
            const QSizeF taille = QSizeF(img.size()) / devicePixelRatioF() * zoom;
            const QRectF cible(z.center().x() - taille.width() / 2 + decalage, z.center().y() - taille.height() / 2,
                               taille.width(), taille.height());
            // ombre douce sous l'article
            QRadialGradient ombre(QPointF(cible.center().x(), cible.bottom() - 4), taille.width() * 0.45);
            ombre.setColorAt(0, QColor(15, 111, 116, 45));
            ombre.setColorAt(1, QColor(15, 111, 116, 0));
            p.save();
            p.translate(0, cible.bottom() - 4);
            p.scale(1, 0.12);
            p.translate(0, -(cible.bottom() - 4));
            p.fillRect(QRectF(cible.left(), cible.bottom() - 4 - taille.width() * 0.45, taille.width(), taille.width() * 0.9), ombre);
            p.restore();
            p.drawPixmap(cible, img, QRectF(img.rect()));
        }
        p.restore();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.setRenderHint(QPainter::TextAntialiasing);
        const qreal W = width(), H = height();
        QPainterPath forme;
        forme.addRoundedRect(QRectF(rect()), 24, 24);
        p.setClipPath(forme);
        p.fillRect(rect(), QColor("#FAF6EF"));
        const int n = m_diapos.size();
        if (n == 0) {
            p.setPen(TEXTE_DOUX);
            p.setFont(QFont("DS Manrope", 11));
            p.drawText(rect(), Qt::AlignCenter, "Les articles vendus s'afficheront ici");
            return;
        }

        // ---- fond de la photo : crème + grand disque pêche derrière l'article ----
        const QRectF z = zonePhoto();
        const qreal rayon = qMin(z.width(), z.height()) * 0.42;
        QRadialGradient disque(z.center(), rayon);
        disque.setColorAt(0, QColor("#FBEADB"));
        disque.setColorAt(0.85, QColor("#F6E3D0"));
        disque.setColorAt(1, QColor(246, 227, 208, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(disque);
        p.drawEllipse(z.center(), rayon, rayon);

        // ---- photos : l'ancienne part à gauche et s'efface, la nouvelle arrive de la droite ----
        const qreal eT = (m_precedent >= 0) ? doux(double(m_temps) / TRANSITION) : 1.0;
        const qreal avance = double(m_temps + TRANSITION) / (DUREE + TRANSITION);
        if (eT < 1.0 && m_precedent >= 0) {
            dessinerPhoto(p, m_precedent, 1.0, -z.width() * 0.15 * eT, 1.0 - eT);
            dessinerPhoto(p, m_index, avance, z.width() * 0.25 * (1 - eT), eT);
        } else {
            dessinerPhoto(p, m_index, avance, 0, 1.0);
        }

        // ---- bande sarcelle à gauche, bord droit arrondi en vague ----
        const qreal lBande = W * 0.40;
        QPainterPath bande;
        bande.moveTo(0, 0);
        bande.lineTo(lBande - 30, 0);
        bande.cubicTo(lBande + 10, H * 0.30, lBande - 40, H * 0.70, lBande, H);
        bande.lineTo(0, H);
        bande.closeSubpath();
        QLinearGradient gBande(0, 0, lBande, H);
        gBande.setColorAt(0, QColor("#13878A"));
        gBande.setColorAt(1, QColor("#0A4F54"));
        p.fillPath(bande, gBande);

        const Diapo &d = m_diapos[m_index];
        const qreal eTexte = doux((m_temps - (m_precedent >= 0 ? 250 : 0)) / 700.0);

        // ---- pastille du rang (orange) + compteur « 2 / 6 » ----
        const QFont fBadge("Segoe UI", 8, QFont::Bold);
        const qreal lBadge = QFontMetricsF(fBadge).horizontalAdvance(d.rang) + 28;
        p.save();
        p.setOpacity(eTexte);
        p.setPen(Qt::NoPen);
        p.setBrush(ORANGE_APP);
        p.drawRoundedRect(QRectF(24, 22 - 10 * (1 - eTexte), lBadge, 28), 14, 14);
        p.setPen(Qt::white);
        p.setFont(fBadge);
        p.drawText(QRectF(24, 22 - 10 * (1 - eTexte), lBadge, 28), Qt::AlignCenter, d.rang);
        p.restore();
        const QString compteur = QString("%1 / %2").arg(m_index + 1).arg(n);
        const QFont fCompteur("Segoe UI", 9, QFont::Bold);
        const qreal lC = QFontMetricsF(fCompteur).horizontalAdvance(compteur) + 26;
        p.setPen(QPen(QColor("#DCD2C1"), 1));
        p.setBrush(Qt::white);
        p.drawRoundedRect(QRectF(W - lC - 20, 22, lC, 28), 14, 14);
        p.setPen(QColor("#0F6F74"));
        p.setFont(fCompteur);
        p.drawText(QRectF(W - lC - 20, 22, lC, 28), Qt::AlignCenter, compteur);

        // ---- textes dans la bande : catégorie, nom en italique (2 lignes), détail, part des ventes ----
        p.save();
        p.setOpacity(eTexte);
        p.translate(0, 18 * (1 - eTexte));
        const qreal x0 = 28;
        const qreal lTexte = lBande - x0 - 46;
        qreal y = qMax(70.0, H * 0.26);
        QFont fCat("Segoe UI", 8, QFont::Bold);
        fCat.setLetterSpacing(QFont::AbsoluteSpacing, 1.8);
        p.setFont(fCat);
        p.setPen(PECHE);
        p.drawText(QRectF(x0, y, lTexte, 18), Qt::AlignLeft | Qt::AlignVCenter, d.categorie.toUpper());
        y += 22;
        QFont fNom("Georgia", 21);
        fNom.setItalic(true);
        p.setFont(fNom);
        p.setPen(Qt::white);
        const QRectF rNom = QFontMetricsF(fNom).boundingRect(QRectF(x0, y, lTexte, 90),
                                                              Qt::AlignLeft | Qt::TextWordWrap, d.nom);
        p.drawText(QRectF(x0, y, lTexte, qMin(rNom.height(), 84.0)), Qt::AlignLeft | Qt::TextWordWrap, d.nom);
        y += qMin(rNom.height(), 84.0) + 8;
        p.setFont(QFont("DS Manrope", 10));
        p.setPen(QColor(255, 255, 255, 220));
        p.drawText(QRectF(x0, y, lTexte, 20), Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetricsF(QFont("DS Manrope", 10)).elidedText(d.detail, Qt::ElideRight, lTexte));
        y += 34;
        if (!d.part.isEmpty() && y + 54 < H - 40) {
            const QRectF rPart(x0, y, 132, 54);
            p.setPen(QPen(QColor(255, 255, 255, 90), 1));
            p.setBrush(QColor(255, 255, 255, 30));
            p.drawRoundedRect(rPart, 16, 16);
            p.setFont(QFont("Segoe UI", 15, QFont::ExtraBold));
            p.setPen(Qt::white);
            p.drawText(rPart.adjusted(0, 4, 0, -18), Qt::AlignCenter, d.part);
            p.setFont(QFont("DS Manrope", 8));
            p.setPen(QColor(255, 255, 255, 200));
            p.drawText(rPart.adjusted(0, 30, 0, -4), Qt::AlignCenter, "des ventes");
        }
        p.restore();

        // ---- points (le point actif s'allonge) ----
        const qreal yPoints = H - 24;
        qreal largeurTotale = 0;
        auto largeurPoint = [&](int i) {
            if (i == m_index) return 8 + 16 * eT;
            if (i == m_precedent) return 8 + 16 * (1 - eT);
            return 8.0;
        };
        for (int i = 0; i < n; ++i) largeurTotale += largeurPoint(i) + 6;
        qreal xp = x0;
        p.setPen(Qt::NoPen);
        for (int i = 0; i < n; ++i) {
            const qreal l = largeurPoint(i);
            p.setBrush(i == m_index ? QColor(ORANGE_APP) : QColor(255, 255, 255, 140));
            p.drawRoundedRect(QRectF(xp, yPoints - 4, l, 8), 4, 4);
            xp += l + 6;
        }

        // ---- barre orange qui se remplit jusqu'au prochain article (s'arrête au survol) ----
        if (n > 1) {
            p.setBrush(QColor("#EAE2D5"));
            p.drawRect(QRectF(0, H - 4, W, 4));
            p.setBrush(m_survol ? QColor(PECHE) : QColor(ORANGE_APP));
            p.drawRect(QRectF(0, H - 4, W * double(m_temps) / DUREE, 4));
        }
    }

private:
    QList<Diapo> m_diapos;
    QList<QPixmap> m_caches;
    int m_index = 0, m_precedent = -1;
    qint64 m_temps = 0, m_dernier = 0;
    bool m_survol = false;
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
};

// ---------- survol : la carte se soulève (comme « .lift » sur le site) ----------
class SurvolCarte : public QObject
{
public:
    explicit SurvolCarte(QWidget *carte) : QObject(carte) { carte->installEventFilter(this); }

protected:
    bool eventFilter(QObject *objet, QEvent *e) override
    {
        auto *w = static_cast<QWidget *>(objet);
        if (e->type() == QEvent::Enter && !qobject_cast<QGraphicsOpacityEffect *>(w->graphicsEffect())) {
            auto *ombre = new QGraphicsDropShadowEffect(w);
            ombre->setBlurRadius(44);
            ombre->setOffset(0, 16);
            ombre->setColor(QColor(10, 79, 84, 85));
            w->setGraphicsEffect(ombre);
        } else if (e->type() == QEvent::Leave && qobject_cast<QGraphicsDropShadowEffect *>(w->graphicsEffect())) {
            w->setGraphicsEffect(nullptr);
        }
        return QObject::eventFilter(objet, e);
    }
};

// ---------- animations d'entrée ----------
void apparaitre(QWidget *w, int delai)
{
    auto *effet = new QGraphicsOpacityEffect(w);
    effet->setOpacity(0.0);
    w->setGraphicsEffect(effet);
    auto *anim = new QPropertyAnimation(effet, "opacity", effet);
    anim->setDuration(700);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    QPointer<QWidget> pw(w);
    QPointer<QGraphicsOpacityEffect> pe(effet);
    QObject::connect(anim, &QPropertyAnimation::finished, w, [pw, pe] {
        if (pw && pe && pw->graphicsEffect() == pe) pw->setGraphicsEffect(nullptr);
    });
    QTimer::singleShot(delai, effet, [anim] { anim->start(); });
}

void compter(QLabel *l, double cible, const std::function<QString(double)> &format, int delai = 0)
{
    for (QVariantAnimation *ancienne : l->findChildren<QVariantAnimation *>(QString(), Qt::FindDirectChildrenOnly))
        delete ancienne;
    l->setText(format(0));
    auto *anim = new QVariantAnimation(l);
    anim->setStartValue(0.0);
    anim->setEndValue(cible);
    anim->setDuration(1300);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(anim, &QVariantAnimation::valueChanged, l, [l, format](const QVariant &v) {
        l->setText(format(v.toDouble()));
    });
    QTimer::singleShot(delai, anim, [anim] { anim->start(QAbstractAnimation::DeleteWhenStopped); });
}

void remplir(QProgressBar *b, int cible, int delai)
{
    b->setValue(0);
    auto *anim = new QPropertyAnimation(b, "value", b);
    anim->setDuration(1100);
    anim->setStartValue(0);
    anim->setEndValue(qBound(0, cible, b->maximum()));
    anim->setEasingCurve(QEasingCurve::OutCubic);
    QTimer::singleShot(delai, anim, [anim] { anim->start(QAbstractAnimation::DeleteWhenStopped); });
}

QPixmap iconeTeinte(const QString &chemin, int taille, const QColor &couleur, qreal dpr)
{
    QPixmap source = QPixmap(chemin).scaled(QSize(taille, taille) * dpr, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QPixmap teinte(source.size());
    teinte.fill(Qt::transparent);
    QPainter p(&teinte);
    p.drawPixmap(0, 0, source);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(teinte.rect(), couleur);
    p.end();
    teinte.setDevicePixelRatio(dpr);
    return teinte;
}

void viderTableau(QLayout *l)
{
    while (QLayoutItem *it = l->takeAt(0)) {
        if (QWidget *w = it->widget())
            w->deleteLater();
        else if (QLayout *sous = it->layout())
            viderTableau(sous);
        delete it;
    }
}

qreal adoucir(qreal x)                            // 0..1 -> 0..1, départ rapide puis freinage (OutCubic)
{
    x = qBound(0.0, x, 1.0);
    return 1 - std::pow(1 - x, 3);
}

// ---------- héros : sarcelle foncé, date en direct, « Bonjour, nom. », pouls de l'atelier (3 anneaux) ----------
class HerosAtelier : public QWidget
{
public:
    struct Anneau
    {
        QString titre;
        int n = 0, total = 0;
        QColor couleur;
    };

    explicit HerosAtelier(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(256);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        m_horloge.start();
        m_minuteur.setInterval(33);
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] { update(); });
    }
    void setDonnees(const QString &nom, const QString &sousTitre, const QStringList &puces, const QList<Anneau> &anneaux)
    {
        m_nom = nom;
        m_sousTitre = sousTitre;
        m_puces = puces;
        m_anneaux = anneaux;
        update();
    }
    void rejouer() { m_debut = m_horloge.elapsed(); }

protected:
    void showEvent(QShowEvent *) override { m_minuteur.start(); }
    void hideEvent(QHideEvent *) override { m_minuteur.stop(); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        const qreal t = m_horloge.elapsed() / 1000.0;
        const qreal ms = m_horloge.elapsed() - m_debut;          // temps depuis l'actualisation
        const qreal W = width(), H = height();

        // ---- fond : dégradé + halo qui se promène ----
        QPainterPath forme;
        forme.addRoundedRect(QRectF(rect()), 26, 26);
        QLinearGradient fond(0, 0, W, H);
        fond.setColorAt(0, QColor("#0F6F74"));
        fond.setColorAt(0.55, SARCELLE_HEROS);
        fond.setColorAt(1, QColor("#13878A"));
        p.fillPath(forme, fond);
        {   // motif d'étoiles de la carte de visite, en parallaxe avec le curseur (effet de profondeur)
            const QPointF souris = mapFromGlobal(QCursor::pos());
            const QPointF d = rect().contains(souris.toPoint()) ? (souris - QPointF(W / 2, H / 2)) * -0.035 : QPointF();
            m_parallaxe += (d - m_parallaxe) * 0.12;
            p.save();
            p.setClipPath(forme);
            const qreal pas = 72;
            // rapidité : le motif est dessiné une seule fois dans une image, puis seulement déplacé
            const qreal dpr = devicePixelRatioF();
            if (m_motif.isNull() || m_motif.width() != qCeil((W + 2 * pas) * dpr) || m_motif.height() != qCeil((H + 2 * pas) * dpr)) {
                m_motif = QPixmap(qCeil((W + 2 * pas) * dpr), qCeil((H + 2 * pas) * dpr));
                m_motif.setDevicePixelRatio(dpr);
                m_motif.fill(Qt::transparent);
                QPainter m(&m_motif);
                m.setRenderHint(QPainter::Antialiasing);
                QPainterPath chemin;
                for (qreal cy = 0; cy < H + 2 * pas + pas; cy += pas)
                    for (qreal cx = 0; cx < W + 2 * pas + pas; cx += pas) {
                        Design::fleurEmboitee(chemin, QPointF(cx, cy), pas * 0.37);
                        Design::fleurEmboitee(chemin, QPointF(cx + pas / 2, cy + pas / 2), pas * 0.37);
                    }
                QLinearGradient voile(0, 0, W + 2 * pas, 0);   // le motif s'efface sous le texte, apparaît à droite
                voile.setColorAt(0, QColor(196, 236, 226, 6));
                voile.setColorAt(1, QColor(196, 236, 226, 34));
                m.setPen(QPen(QBrush(voile), 1));
                m.setBrush(Qt::NoBrush);
                m.drawPath(chemin);
            }
            const qreal ox = std::fmod(m_parallaxe.x() + t * 3.0, pas), oy = std::fmod(m_parallaxe.y(), pas);
            p.drawPixmap(QPointF(-pas + ox, -pas + oy), m_motif);
            p.restore();
        }
        p.setClipPath(forme);
        QRadialGradient halo(QPointF(W * 0.62 + 90 * std::sin(t * 0.35), H * 0.15 + 30 * std::cos(t * 0.5)), H * 1.3);
        halo.setColorAt(0, QColor(143, 217, 214, 75));
        halo.setColorAt(1, QColor(143, 217, 214, 0));
        p.fillRect(rect(), halo);
        QRadialGradient halo2(QPointF(W * 0.15, H * 1.1), H);
        halo2.setColorAt(0, QColor(255, 117, 31, 50 + int(20 * std::sin(t * 1.1))));
        halo2.setColorAt(1, QColor(255, 117, 31, 0));
        p.fillRect(rect(), halo2);

        // ---- étincelles qui montent ----
        p.setPen(Qt::NoPen);
        for (int i = 0; i < 34; ++i) {
            const qreal graine = std::fmod(i * 0.6180339 + 0.13, 1.0);
            const qreal vitesse = 14 + (i % 5) * 7;
            const qreal y = H + 10 - std::fmod(t * vitesse + graine * (H + 20) * 3, H + 20);
            const qreal x = graine * W + 10 * std::sin(t * 0.8 + i);
            const qreal vie = qBound(0.0, y / H, 1.0);
            QColor c = (i % 3 == 0) ? QColor(255, 178, 127) : QColor(143, 217, 214);
            c.setAlphaF(0.15 + 0.55 * vie * (0.5 + 0.5 * std::sin(t * 3 + i)));
            p.setBrush(c);
            p.drawEllipse(QPointF(x, y), 1.2 + (i % 3) * 0.7, 1.2 + (i % 3) * 0.7);
        }

        // ---- placement : texte à gauche, panneau « pouls » à droite ----
        const qreal lPanneau = qBound(330.0, W * 0.42, 500.0);
        const QRectF panneau(W - lPanneau - 22, 22, lPanneau, H - 56);
        const qreal x0 = 34;

        // ---- fils qui se dessinent (derrière le panneau) ----
        const qreal a = adoucir(ms / 3200.0);
        auto fil = [&](const QPainterPath &chemin, const QColor &c, qreal ep) {
            QPolygonF pts;
            const int n = 220;
            for (int i = 0; i <= int(n * a); ++i) pts << chemin.pointAtPercent(double(i) / n);
            p.setPen(QPen(c, ep, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            p.drawPolyline(pts);
        };
        const qreal x0f = panneau.left() - 140, lf = W - x0f;
        QPainterPath c1;
        c1.moveTo(x0f - 60, H + 10);
        c1.cubicTo(x0f, H * 0.5, x0f + lf * 0.2, H * 1.05, x0f + lf * 0.4, H * 0.6);
        c1.cubicTo(x0f + lf * 0.6, H * 0.18, x0f + lf * 0.8, H * 0.1, W + 20, H * 0.3);
        QPainterPath c2;
        c2.moveTo(x0f - 10, H + 10);
        c2.cubicTo(x0f + 40, H * 0.3, x0f + lf * 0.35, H * 0.65, x0f + lf * 0.55, H * 0.3);
        c2.cubicTo(x0f + lf * 0.72, H * 0.05, x0f + lf * 0.88, H * 0.25, W + 20, H * 0.12);
        p.save();                                   // les fils passent derrière le panneau, pas sur les anneaux
        QPainterPath horsPanneau;
        horsPanneau.addRect(QRectF(rect()));
        QPainterPath trou;
        trou.addRoundedRect(panneau.adjusted(-4, -4, 4, 4), 24, 24);
        p.setClipPath(forme.intersected(horsPanneau.subtracted(trou)));
        fil(c1, QColor(255, 117, 31, 150), 2.5);
        fil(c2, QColor(143, 217, 214, 120), 1.5);
        p.restore();

        // ---- vagues ----
        auto vague = [&](qreal base, qreal amp, qreal lg, qreal vit, const QColor &c) {
            QPainterPath v;
            v.moveTo(0, H);
            for (qreal x = 0; x <= W + 8; x += 8) v.lineTo(x, base + amp * std::sin(x / lg + t * vit));
            v.lineTo(W, H);
            v.closeSubpath();
            p.fillPath(v, c);
        };
        vague(H - 28, 7, 95, 1.0, QColor(255, 255, 255, 16));
        vague(H - 18, 5, 70, -1.5, QColor(143, 217, 214, 40));
        vague(H - 9, 4, 52, 2.1, QColor(255, 117, 31, 60));

        // ---- pastille date / heure en direct, point qui bat ----
        const QLocale fr(QLocale::French);
        QString quand = fr.toString(QDateTime::currentDateTime(), "dddd d MMMM · HH:mm");
        if (!quand.isEmpty()) quand[0] = quand[0].toUpper();
        QFont fPastille("Segoe UI", 9, QFont::DemiBold);
        p.setFont(fPastille);
        const QRectF rPastille(x0, 24, QFontMetricsF(fPastille).horizontalAdvance(quand) + 48, 30);
        p.setPen(QPen(QColor(255, 255, 255, 60), 1));
        p.setBrush(QColor(255, 255, 255, 26));
        p.drawRoundedRect(rPastille, 15, 15);
        const QPointF centrePoint(x0 + 17, rPastille.center().y());
        const qreal onde = std::fmod(t, 1.6) / 1.6;                // onde qui s'élargit autour du point
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 117, 31, int(150 * (1 - onde))));
        p.drawEllipse(centrePoint, 4 + 9 * onde, 4 + 9 * onde);
        p.setBrush(ORANGE_APP);
        p.drawEllipse(centrePoint, 4, 4);
        p.setPen(Qt::white);
        p.drawText(rPastille.adjusted(30, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, quand);

        // ---- « Bonjour, nom. » : glisse depuis la gauche ----
        const qreal eT = adoucir((ms - 150) / 900.0);
        const QString salut = QTime::currentTime().hour() >= 18 ? "Bonsoir, " : "Bonjour, ";
        QFont fTitre("Segoe UI", 27, QFont::ExtraBold);
        QFont fNom("Georgia", 28);
        fNom.setItalic(true);
        const qreal yT = 106;
        p.save();
        p.setOpacity(eT);
        p.translate(-40 * (1 - eT), 0);
        p.setFont(fTitre);
        p.setPen(Qt::white);
        p.drawText(QPointF(x0, yT), salut);
        qreal x = x0 + QFontMetricsF(fTitre).horizontalAdvance(salut);
        p.setFont(fNom);
        p.setPen(PECHE);
        p.drawText(QPointF(x, yT), m_nom);
        const qreal lNom = QFontMetricsF(fNom).horizontalAdvance(m_nom);
        // trait orange sous le nom, qui se trace
        const qreal eTrait = adoucir((ms - 700) / 800.0);
        if (eTrait > 0) {
            QPainterPath trait;
            trait.moveTo(x, yT + 10);
            trait.cubicTo(x + lNom * 0.3, yT + 15, x + lNom * 0.7, yT + 5, x + lNom, yT + 11);
            QPolygonF pts;
            for (int i = 0; i <= int(60 * eTrait); ++i) pts << trait.pointAtPercent(i / 60.0);
            p.setPen(QPen(ORANGE_APP, 3, Qt::SolidLine, Qt::RoundCap));
            p.drawPolyline(pts);
        }
        p.setFont(fTitre);
        p.setPen(Qt::white);
        p.drawText(QPointF(x + lNom + 2, yT), ".");
        p.restore();

        // ---- sous-titre puis puces, l'un après l'autre ----
        const qreal lTexte = qMax(220.0, panneau.left() - x0 - 24);
        p.save();
        p.setOpacity(adoucir((ms - 450) / 700.0));
        p.setFont(QFont("DS Manrope", 11, QFont::DemiBold));
        p.setPen(QColor("#E4EFEA"));
        p.drawText(QRectF(x0, yT + 20, lTexte, 24), Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetricsF(p.font()).elidedText(m_sousTitre, Qt::ElideRight, lTexte));
        p.restore();
        qreal xp = x0, yP = yT + 66;
        const QFont fPuce("Segoe UI", 10);
        for (int i = 0; i < m_puces.size(); ++i) {
            const qreal lPuce = 18 + QFontMetricsF(fPuce).horizontalAdvance(m_puces[i]);
            if (xp > x0 && xp + lPuce > x0 + lTexte) { xp = x0; yP += 24; }
            const qreal e = adoucir((ms - 650 - i * 160) / 600.0);
            p.save();
            p.setOpacity(e);
            p.translate(0, 8 * (1 - e));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 178, 127, 50));
            p.drawEllipse(QPointF(xp + 6, yP - 5), 8, 8);
            p.setFont(QFont("DS Manrope", 9, QFont::Bold));
            p.setPen(PECHE);
            p.drawText(QRectF(xp - 2, yP - 13, 16, 16), Qt::AlignCenter, "✓");
            p.setFont(fPuce);
            p.setPen(QColor("#C4ECE2"));
            p.drawText(QPointF(xp + 20, yP), m_puces[i]);
            p.restore();
            xp += lPuce + 30;
        }

        // ---- panneau vitré « Pouls de l'atelier » ----
        const qreal eP = adoucir((ms - 250) / 800.0);
        p.save();
        p.setOpacity(eP);
        p.translate(30 * (1 - eP), 0);
        p.setPen(QPen(QColor(255, 255, 255, 45), 1));
        p.setBrush(QColor(255, 255, 255, 20));
        p.drawRoundedRect(panneau, 22, 22);
        QFont fSur("Segoe UI", 8, QFont::Bold);
        fSur.setLetterSpacing(QFont::AbsoluteSpacing, 1.6);
        p.setFont(fSur);
        p.setPen(PECHE);
        p.drawText(QRectF(panneau.left() + 20, panneau.top() + 12, panneau.width() - 40, 20),
                   Qt::AlignLeft | Qt::AlignVCenter, "POULS DE LA BOUTIQUE");
        // « EN DIRECT » qui clignote
        QColor vert("#5AA29B");
        vert.setAlphaF(0.4 + 0.6 * std::abs(std::sin(t * 2.4)));
        p.setPen(Qt::NoPen);
        p.setBrush(vert);
        p.drawEllipse(QPointF(panneau.right() - 88, panneau.top() + 22), 3.5, 3.5);
        p.setPen(QColor(255, 255, 255, 190));
        p.drawText(QRectF(panneau.right() - 80, panneau.top() + 12, 70, 20), Qt::AlignLeft | Qt::AlignVCenter, "EN DIRECT");

        const int n = m_anneaux.size();
        const qreal lCase = panneau.width() / qMax(1, n);
        const qreal r = qMin(lCase * 0.33, (panneau.height() - 92) / 2.0);
        const qreal yC = panneau.top() + 44 + r + 4;
        for (int i = 0; i < n; ++i) {
            const Anneau &an = m_anneaux[i];
            const QPointF c(panneau.left() + lCase * (i + 0.5), yC);
            const qreal part = an.total > 0 ? qBound(0.0, double(an.n) / an.total, 1.0) : 0.0;
            const qreal e = adoucir((ms - 500 - i * 260) / 1500.0);
            const qreal balayage = 360.0 * part * e;
            // halo qui respire
            QRadialGradient respire(c, r * 1.5);
            QColor h = an.couleur;
            h.setAlpha(int(40 + 30 * std::sin(t * 1.8 + i)));
            respire.setColorAt(0.55, h);
            respire.setColorAt(1, QColor(h.red(), h.green(), h.blue(), 0));
            p.setPen(Qt::NoPen);
            p.setBrush(respire);
            p.drawEllipse(c, r * 1.5, r * 1.5);
            // anneau pointillé qui tourne autour
            QPen pointille(QColor(255, 255, 255, 70), 1.2, Qt::DashLine, Qt::RoundCap);
            pointille.setDashPattern({2, 5});
            p.setPen(pointille);
            p.setBrush(Qt::NoBrush);
            p.save();
            p.translate(c);
            p.rotate((i % 2 ? -1 : 1) * t * 25);
            p.drawEllipse(QPointF(0, 0), r + 10, r + 10);
            p.restore();
            // piste + progression
            const QRectF rr(c.x() - r, c.y() - r, 2 * r, 2 * r);
            p.setPen(QPen(QColor(255, 255, 255, 35), 9, Qt::SolidLine, Qt::RoundCap));
            p.drawEllipse(rr);
            if (balayage > 0.5) {
                p.setPen(QPen(an.couleur, 9, Qt::SolidLine, Qt::RoundCap));
                p.drawArc(rr, 90 * 16, -int(balayage * 16));
                p.setPen(QPen(QColor(255, 255, 255, 90), 2.5, Qt::SolidLine, Qt::RoundCap));
                p.drawArc(rr.adjusted(2, 2, -2, -2), 90 * 16, -int(balayage * 16));
                // tête lumineuse au bout de l'arc
                const qreal ang = qDegreesToRadians(90.0 - balayage);
                const QPointF tete(c.x() + r * std::cos(ang), c.y() - r * std::sin(ang));
                QRadialGradient lueur(tete, 11);
                lueur.setColorAt(0, QColor(255, 255, 255, int(200 + 55 * std::sin(t * 4 + i))));
                lueur.setColorAt(1, QColor(255, 255, 255, 0));
                p.setPen(Qt::NoPen);
                p.setBrush(lueur);
                p.drawEllipse(tete, 11, 11);
            }
            // pourcentage qui compte + n / total
            p.setPen(Qt::white);
            p.setFont(QFont("DS Manrope", r > 40 ? 15 : 12, QFont::ExtraBold));
            p.drawText(QRectF(c.x() - r, c.y() - r * 0.55, 2 * r, r * 0.8), Qt::AlignCenter,
                       an.total > 0 ? QString("%1 %").arg(qRound(part * 100 * e)) : QString("—"));
            p.setPen(QColor(255, 255, 255, 170));
            p.setFont(QFont("DS Manrope", 8));
            p.drawText(QRectF(c.x() - r, c.y() + r * 0.18, 2 * r, r * 0.45), Qt::AlignCenter,
                       QString("%1 / %2").arg(an.n).arg(an.total));
            p.setPen(QColor("#E4EFEA"));
            p.setFont(QFont("DS Manrope", 9, QFont::Bold));
            p.drawText(QRectF(c.x() - lCase / 2 + 6, c.y() + r + 14, lCase - 12, 34),
                       Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, an.titre);
        }
        p.restore();
    }

private:
    QPointF m_parallaxe;   // relief : décalage du motif selon le curseur
    QPixmap m_motif;       // motif d'étoiles déjà dessiné (rapidité)
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
    qint64 m_debut = 0;
    QString m_nom, m_sousTitre;
    QStringList m_puces;
    QList<Anneau> m_anneaux;
};

// ---------- tuile colorée (6 chiffres clés) : le chiffre monte, grande icône qui flotte, reflet qui passe ----------
class TuileKpi : public QWidget
{
public:
    TuileKpi(const QString &titre, const QString &icone, const QColor &couleur, bool texteSombre, int rang,
             QWidget *parent = nullptr)
        : QWidget(parent), m_titre(titre), m_couleur(couleur), m_sombre(texteSombre), m_rang(rang)
    {
        setMinimumSize(150, 132);
        setFixedHeight(132);
        m_icone = iconeTeinte(icone, 70, rang == 0 ? QColor("#C4ECE2") : QColor("#13878A"), 2.0);
        m_horloge.start();
        m_minuteur.setInterval(16);
        // rapidité : on ne redessine en continu que pendant le survol (et le retour au repos)
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] {
            if (!m_survol && m_force < 0.004) { m_force = 0; m_incl = QPointF(0.5, 0.5); m_minuteur.stop(); }
            update();
        });
        m_anim.setDuration(1500);
        m_anim.setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(&m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_valeur = v.toDouble();
            update();
        });
    }
    void setValeur(double cible, const std::function<QString(double)> &format, const QString &detail, bool hausse,
                   int delai)
    {
        m_cible = cible;
        m_format = format;
        m_detail = detail;
        m_hausse = hausse;
        m_valeur = 0;
        m_anim.stop();
        m_anim.setStartValue(0.0);
        m_anim.setEndValue(cible);
        QTimer::singleShot(delai, this, [this] { m_anim.start(); });
        update();
    }

protected:
    void hideEvent(QHideEvent *) override { m_survol = false; m_force = 0; m_minuteur.stop(); }
    void enterEvent(QEnterEvent *) override { m_survol = true; setMouseTracking(true); m_minuteur.start(); }
    void leaveEvent(QEvent *) override { m_survol = false; }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        m_souris = QPointF(qBound(0.0, e->position().x() / qMax(1, width()), 1.0),
                           qBound(0.0, e->position().y() / qMax(1, height()), 1.0));
    }
    // Carte « Atelier » : papier, chiffre en Playfair, fil orange qui avance avec le chiffre.
    // Relief 3D : la carte s'incline vers le curseur (vraie perspective), un reflet suit la souris.
    void paintEvent(QPaintEvent *) override
    {
        // inclinaison : ressort doux vers la position du curseur
        const QPointF cible = m_survol ? m_souris : QPointF(0.5, 0.5);
        m_incl += (cible - m_incl) * 0.16;
        m_force += ((m_survol ? 1.0 : 0.0) - m_force) * 0.16;

        const qreal W = width(), H = height();
        const qreal dpr = devicePixelRatioF();
        QPixmap carte(qCeil(W * dpr), qCeil(H * dpr));
        carte.setDevicePixelRatio(dpr);
        carte.fill(Qt::transparent);
        {
            QPainter p(&carte);
            p.setRenderHint(QPainter::Antialiasing);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.setRenderHint(QPainter::TextAntialiasing);
            const QRectF r = QRectF(0, 0, W, H).adjusted(6, 4, -6, -6);
            QPainterPath forme;
            forme.addRoundedRect(r, 18, 18);
            const bool fonce = m_rang == 0;   // la première carte en pétrole (comme le verso de la carte de visite)
            const QColor fond = fonce ? QColor("#13878A") : ModeSombre::fond(QColor("#FFFDF8"));
            const QColor encre = fonce ? QColor("#FFFDF8") : ModeSombre::texte(QColor("#16363A"));
            const QColor doux = fonce ? QColor(196, 236, 226, 190) : ModeSombre::texte(QColor("#4B6461"));
            p.fillPath(forme, fond);
            p.setClipPath(forme);
            if (fonce) motifEtoilesAccueil(p, r, QColor(196, 236, 226, 26));
            // reflet qui suit la souris
            if (m_force > 0.02) {
                const QPointF c(r.left() + m_incl.x() * r.width(), r.top() + m_incl.y() * r.height());
                QRadialGradient g(c, r.width() * 0.9);
                g.setColorAt(0, QColor(255, 253, 248, int((fonce ? 40 : 120) * m_force)));
                g.setColorAt(1, QColor(255, 253, 248, 0));
                p.fillRect(r, g);
            }
            // icône au trait, discrète, à droite
            p.save();
            p.setOpacity(fonce ? 0.30 : 0.16 + 0.10 * m_force);
            p.drawPixmap(QRectF(r.right() - 66, r.center().y() - 26, 52, 52), m_icone, QRectF(m_icone.rect()));
            p.restore();
            // pastille de couleur du module + titre
            p.setPen(Qt::NoPen);
            p.setBrush(m_couleur == QColor("#0F6F74") && fonce ? QColor("#E2712B") : m_couleur);
            p.drawEllipse(QPointF(r.left() + 22, r.top() + 24), 3.5, 3.5);
            QFont fTitre("DS Manrope");
            fTitre.setPixelSize(11);
            fTitre.setWeight(QFont::Bold);
            fTitre.setLetterSpacing(QFont::AbsoluteSpacing, 1.6);
            p.setFont(fTitre);
            p.setPen(doux);
            p.drawText(QRectF(r.left() + 32, r.top() + 14, r.width() - 50, 20), Qt::AlignLeft | Qt::AlignVCenter,
                       m_titre.toUpper());
            // chiffre en Playfair (rétrécit s'il est trop large)
            const QString val = m_format ? m_format(m_valeur) : QString("—");
            int taille = 34;
            QFont fVal("DS Playfair");
            fVal.setWeight(QFont::Bold);
            fVal.setPixelSize(taille);
            while (taille > 16 && QFontMetricsF(fVal).horizontalAdvance(val) > r.width() - 100) fVal.setPixelSize(--taille);
            p.setFont(fVal);
            p.setPen(encre);
            p.drawText(QRectF(r.left() + 18, r.top() + 34, r.width() - 36, 46), Qt::AlignLeft | Qt::AlignVCenter, val);
            // le fil : pointillés de couture, la partie orange avance avec le chiffre
            const qreal avance = m_cible > 0 ? qBound(0.0, m_valeur / m_cible, 1.0) : 1.0;
            const qreal y = r.top() + 86, x0 = r.left() + 18, lg = 90;
            QPen pointilles(fonce ? QColor(196, 236, 226, 90) : QColor("#DCD2C1"), 1.4, Qt::CustomDashLine, Qt::FlatCap);
            pointilles.setDashPattern({3, 3});
            p.setPen(pointilles);
            p.drawLine(QPointF(x0, y), QPointF(x0 + lg, y));
            p.setPen(QPen(QColor("#E2712B"), 2.2, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(x0, y), QPointF(x0 + lg * avance, y));
            // détail
            QFont fDet("DS Manrope");
            fDet.setPixelSize(12);
            fDet.setWeight(QFont::DemiBold);
            p.setFont(fDet);
            p.setPen(doux);
            const QString det = (m_hausse ? QStringLiteral("↗ ") : QString()) + m_detail;
            p.drawText(QRectF(x0, y + 6, r.width() - 36, 22), Qt::AlignLeft | Qt::AlignVCenter,
                       QFontMetricsF(fDet).elidedText(det, Qt::ElideRight, r.width() - 36));
            p.setClipping(false);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(fonce ? QColor(15, 111, 116) : QColor("#EAE2D5"), 1));
            p.drawPath(forme);
        }
        // dessin final : la carte inclinée en perspective
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        if (m_force < 0.004) { p.drawPixmap(QPointF(0, 0), carte); return; }   // au repos : pas de perspective
        const qreal ax = (m_incl.y() - 0.5) * -8.0 * m_force;   // haut / bas
        const qreal ay = (m_incl.x() - 0.5) * 10.0 * m_force;   // gauche / droite
        QTransform tr;
        tr.translate(W / 2, H / 2);
        tr.rotate(ax, Qt::XAxis);
        tr.rotate(ay, Qt::YAxis);
        tr.scale(1 - 0.015 * m_force, 1 - 0.015 * m_force);
        tr.translate(-W / 2, -H / 2);
        p.setTransform(tr);
        p.drawPixmap(QPointF(0, 0), carte);
    }

    static void motifEtoilesAccueil(QPainter &p, const QRectF &r, const QColor &c)
    {
        const qreal pas = 54;
        QPainterPath chemin;
        for (qreal cy = r.top(); cy < r.bottom() + pas; cy += pas)
            for (qreal cx = r.left(); cx < r.right() + pas; cx += pas) {
                Design::fleurEmboitee(chemin, QPointF(cx, cy), pas * 0.37);
                Design::fleurEmboitee(chemin, QPointF(cx + pas / 2, cy + pas / 2), pas * 0.37);
            }
        p.save();
        p.setPen(QPen(c, 1));
        p.setBrush(Qt::NoBrush);
        p.drawPath(chemin);
        p.restore();
    }

private:
    QString m_titre, m_detail;
    QColor m_couleur;
    bool m_sombre = false, m_hausse = false, m_survol = false;
    int m_rang = 0;
    QPixmap m_icone;
    QPointF m_souris{0.5, 0.5}, m_incl{0.5, 0.5};   // relief 3D : position du curseur, inclinaison actuelle
    qreal m_force = 0;
    double m_valeur = 0, m_cible = 0;
    std::function<QString(double)> m_format;
    QVariantAnimation m_anim;
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
};

// ---------- graphique du chiffre d'affaires : barres qui poussent en vague, courbe, moyenne, bulle au survol ----------
class GraphCA : public QWidget
{
public:
    explicit GraphCA(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(250);
        setMouseTracking(true);
        m_horloge.start();
        m_minuteur.setInterval(33);
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] { update(); });
    }
    void setDonnees(const QList<double> &valeurs, const QStringList &etiquettes, const QStringList &bulles)
    {
        m_val = valeurs;
        m_etiq = etiquettes;
        m_bulles = bulles;
        m_survol = -1;
        m_debut = m_horloge.elapsed();
        update();
    }

protected:
    void showEvent(QShowEvent *) override { m_minuteur.start(); }
    void hideEvent(QHideEvent *) override { m_minuteur.stop(); }
    void leaveEvent(QEvent *) override { m_survol = -1; }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const QRectF z = zone();
        const int n = m_val.size();
        if (n == 0 || !z.contains(e->position())) { m_survol = -1; return; }
        m_survol = qBound(0, int((e->position().x() - z.left()) / (z.width() / n)), n - 1);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        const qreal t = m_horloge.elapsed() / 1000.0;
        const qreal ms = m_horloge.elapsed() - m_debut;
        const QRectF z = zone();
        const int n = m_val.size();
        double maxi = 0, somme = 0;
        int iMax = -1;
        for (int i = 0; i < n; ++i) {
            somme += m_val[i];
            if (m_val[i] > maxi) { maxi = m_val[i]; iMax = i; }
        }
        // échelle « ronde » : 1, 2, 2.5, 5 x 10^k
        double pas = 1;
        if (maxi > 0) {
            const double brut = maxi / 4.0;
            const double puissance = std::pow(10.0, std::floor(std::log10(brut)));
            for (double m : {1.0, 2.0, 2.5, 5.0, 10.0})
                if (m * puissance >= brut) { pas = m * puissance; break; }
        }
        const double haut = pas * 4;

        // grille + valeurs
        p.setFont(QFont("DS Manrope", 8));
        for (int k = 0; k <= 4; ++k) {
            const qreal y = z.bottom() - z.height() * k / 4.0;
            QPen grille(QColor(10, 79, 84, k == 0 ? 60 : 25), 1, k == 0 ? Qt::SolidLine : Qt::DashLine);
            p.setPen(grille);
            p.drawLine(QPointF(z.left(), y), QPointF(z.right(), y));
            p.setPen(TEXTE_DOUX);
            p.drawText(QRectF(0, y - 9, z.left() - 8, 18), Qt::AlignRight | Qt::AlignVCenter, compact(pas * k));
        }
        if (n == 0 || maxi <= 0) {
            p.setPen(TEXTE_DOUX);
            p.setFont(QFont("DS Manrope", 10));
            p.drawText(z, Qt::AlignCenter, "Pas encore de vente sur cette période");
            return;
        }

        const qreal slot = z.width() / n, lBarre = qMin(slot * 0.56, 46.0);
        QList<QPointF> sommets;
        for (int i = 0; i < n; ++i) {
            const qreal e = adoucir((ms - i * 55) / 750.0);
            const qreal h = z.height() * m_val[i] / haut * e;
            const QRectF barre(z.left() + slot * i + (slot - lBarre) / 2, z.bottom() - h, lBarre, h);
            sommets << QPointF(barre.center().x(), barre.top());
            if (h < 0.5) continue;
            QLinearGradient g(barre.topLeft(), barre.bottomLeft());
            if (i == m_survol || i == iMax) {
                g.setColorAt(0, ORANGE_APP);
                g.setColorAt(1, PECHE);
            } else {
                g.setColorAt(0, QColor("#0F6F74"));
                g.setColorAt(1, QColor("#1DA19F"));
            }
            const qreal rayon = qMin(7.0, lBarre / 2);
            QPainterPath forme;
            forme.addRoundedRect(barre.adjusted(0, 0, 0, rayon), rayon, rayon);
            p.save();
            p.setClipRect(QRectF(z.left(), z.top() - 40, z.width(), z.height() + 40));
            p.fillPath(forme, g);
            p.restore();
            if (i == n - 1) {                       // période en cours : contour qui pulse
                QColor c = ORANGE_APP;
                c.setAlphaF(0.25 + 0.5 * std::abs(std::sin(t * 2.2)));
                p.setPen(QPen(c, 2));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(barre.adjusted(-3, -3, 3, 0), rayon + 2, rayon + 2);
            }
        }

        // courbe lissée qui suit le haut des barres
        if (sommets.size() > 1) {
            QPainterPath courbe(sommets.first());
            for (int i = 1; i < sommets.size(); ++i) {
                const QPointF a = sommets[i - 1], b = sommets[i];
                const qreal dx = (b.x() - a.x()) / 2;
                courbe.cubicTo(a + QPointF(dx, 0), b - QPointF(dx, 0), b);
            }
            p.setPen(QPen(QColor(255, 117, 31, 140), 2, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            p.drawPath(courbe);
            p.setPen(QPen(Qt::white, 2));
            p.setBrush(ORANGE_APP);
            for (const QPointF &s : sommets) p.drawEllipse(s, 3, 3);
        }

        // ligne de la moyenne, tracée de gauche à droite
        const double moyenne = somme / n;
        const qreal eM = adoucir((ms - 600) / 900.0);
        const qreal yM = z.bottom() - z.height() * moyenne / haut;
        p.setPen(QPen(QColor(194, 80, 10, 170), 1.4, Qt::DashLine));
        p.drawLine(QPointF(z.left(), yM), QPointF(z.left() + z.width() * eM, yM));
        if (eM > 0.95) {
            const QString lib = "moy. " + compact(moyenne);
            p.setFont(QFont("DS Manrope", 8, QFont::Bold));
            const qreal lLib = QFontMetricsF(p.font()).horizontalAdvance(lib) + 14;
            const QRectF r(z.right() - lLib, yM - 22, lLib, 18);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#FBEADB"));
            p.drawRoundedRect(r, 9, 9);
            p.setPen(QColor("#B9561A"));
            p.drawText(r, Qt::AlignCenter, lib);
        }

        // étiquettes du bas
        p.setFont(QFont("DS Manrope", 8));
        for (int i = 0; i < n && i < m_etiq.size(); ++i) {
            p.setPen(i == m_survol ? QColor(ORANGE_APP) : QColor(TEXTE_DOUX));
            p.drawText(QRectF(z.left() + slot * i, z.bottom() + 6, slot, 18), Qt::AlignCenter, m_etiq[i]);
        }

        // bulle au survol
        if (m_survol >= 0 && m_survol < sommets.size()) {
            const QPointF s = sommets[m_survol];
            const QString l1 = m_survol < m_bulles.size() ? m_bulles[m_survol] : QString();
            const QString l2 = QLocale(QLocale::French).toString(m_val[m_survol], 'f', 0) + " DT";
            const QFont f1("Segoe UI", 8), f2("Segoe UI", 10, QFont::Bold);
            const qreal lB = qMax(QFontMetricsF(f1).horizontalAdvance(l1), QFontMetricsF(f2).horizontalAdvance(l2)) + 24;
            QRectF b(s.x() - lB / 2, s.y() - 54, lB, 42);
            if (b.left() < 0) b.moveLeft(0);
            if (b.right() > width()) b.moveRight(width());
            if (b.top() < 0) b.moveTop(0);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(10, 79, 84, 235));
            p.drawRoundedRect(b, 10, 10);
            p.setPen(QColor("#C4ECE2"));
            p.setFont(f1);
            p.drawText(b.adjusted(0, 4, 0, -20), Qt::AlignCenter, l1);
            p.setPen(Qt::white);
            p.setFont(f2);
            p.drawText(b.adjusted(0, 18, 0, -3), Qt::AlignCenter, l2);
        }
    }

private:
    QRectF zone() const { return QRectF(48, 30, width() - 58, height() - 58); }
    QList<double> m_val;
    QStringList m_etiq, m_bulles;
    int m_survol = -1;
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
    qint64 m_debut = 0;
};

struct CarteProgression
{
    QFrame *cadre = nullptr;
    QLabel *titre = nullptr, *montant = nullptr, *info = nullptr, *badge = nullptr;
    QProgressBar *barre = nullptr;
};

// Les éléments qui changent à chaque actualisation (une seule fenêtre principale)
struct ElementsTableau
{
    RubanMots *ruban = nullptr;
    HerosAtelier *heros = nullptr;
    TuileKpi *kpi[6] = {};
    QGridLayout *grilleKpi = nullptr;
    QBoxLayout *ligneGraph = nullptr, *ligneBas = nullptr;   // côte à côte, ou l'une sous l'autre si étroit
    int colonnesKpi = 0;
    GraphCA *graph = nullptr;
    QPushButton *bouton14 = nullptr, *bouton12 = nullptr;
    QLabel *totalCA = nullptr, *infoCA = nullptr;
    QList<double> ca14, ca12;
    QStringList etiq14, etiq12, bulles14, bulles12;
    QLabel *totalStatut = nullptr;
    QHBoxLayout *lyRepartition = nullptr;
    DiaporamaVentes *diaporama = nullptr;          // « Ventes récentes » : un bloc qui fait défiler les articles
    QLabel *titreClients = nullptr;
    QHBoxLayout *lyAvatars = nullptr;
    CarteProgression prog[3];
    QList<QWidget *> cartes;                       // apparaissent l'une après l'autre
};
ElementsTableau T;

QFrame *cadreClasse(const char *classe)
{
    auto *f = new QFrame;
    f->setProperty("class", classe);
    return f;
}

// 6 tuiles sur une ligne quand il y a de la place, sinon 3 x 2
void placerTuiles(int largeur)
{
    const QBoxLayout::Direction sens = largeur >= 1250 ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
    for (QBoxLayout *l : {T.ligneGraph, T.ligneBas})
        if (l && l->direction() != sens) l->setDirection(sens);
    const int colonnes = largeur >= 1250 ? 6 : 3;
    if (colonnes == T.colonnesKpi) return;
    T.colonnesKpi = colonnes;
    for (TuileKpi *k : T.kpi) T.grilleKpi->removeWidget(k);
    for (int i = 0; i < 6; ++i) T.grilleKpi->addWidget(T.kpi[i], i / colonnes, i % colonnes);
    for (int c = 0; c < 6; ++c) T.grilleKpi->setColumnStretch(c, c < colonnes ? 1 : 0);
}

class SuiviLargeur : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Resize) placerTuiles(static_cast<QWidget *>(o)->width());
        return QObject::eventFilter(o, e);
    }
};

// Les barres du graphique : 14 derniers jours ou 12 mois de l'année
void montrerCA(bool mois)
{
    const QLocale fr(QLocale::French);
    const QList<double> &v = mois ? T.ca12 : T.ca14;
    double total = 0;
    for (double x : v) total += x;
    T.graph->setDonnees(v, mois ? T.etiq12 : T.etiq14, mois ? T.bulles12 : T.bulles14);
    compter(T.totalCA, total, [fr](double x) { return fr.toString(x, 'f', 0) + " DT"; });
    T.infoCA->setText(mois ? QString("de janvier à décembre %1").arg(QDate::currentDate().year())
                           : QString("sur les 14 derniers jours"));
}

} // namespace

void MainWindow::construireTableauAccueil()
{
    // l'ancien contenu de la page est caché ; le fond d'origine (bgFondAcc) reste derrière
    for (QWidget *w : ui->pageAccueil->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
        if (w != ui->bgFondAcc)
            w->hide();
    ui->bgFondAcc->show();
    ui->bgFondAcc->lower();

    auto *tableau = new QFrame;
    tableau->setObjectName("tableauAccueil");
    tableau->setStyleSheet(STYLE_TABLEAU);
    auto *defile = new QScrollArea(ui->pageAccueil);
    defile->setFrameShape(QFrame::NoFrame);
    defile->setWidgetResizable(true);
    defile->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    defile->setStyleSheet("QScrollArea{background:transparent;border:none;}");
    defile->viewport()->setAutoFillBackground(false);
    defile->setWidget(tableau);
    m_tableauAccueil = defile;
    auto *marge = new QVBoxLayout(tableau);
    marge->setContentsMargins(28, 22, 28, 26);
    T.cartes.clear();
    const qreal dpr = devicePixelRatioF();

    auto *globale = new QFrame;
    globale->setObjectName("carteGlobale");
    marge->addWidget(globale, 1);
    auto *v = new QVBoxLayout(globale);
    v->setContentsMargins(28, 16, 28, 26);
    v->setSpacing(18);

    // ---- bandeau de mots + héros ----
    T.ruban = new RubanMots;
    v->addWidget(T.ruban);
    T.cartes << T.ruban;
    T.heros = new HerosAtelier;
    v->addWidget(T.heros);
    T.cartes << T.heros;

    // ---- 6 tuiles colorées ----
    T.grilleKpi = new QGridLayout;
    T.grilleKpi->setHorizontalSpacing(14);
    T.grilleKpi->setVerticalSpacing(14);
    T.colonnesKpi = 0;
    const struct { const char *titre, *icone, *couleur; bool sombre; } tuiles[6] = {
        {"Employés", ":/icons/n_employes.png", "#0F6F74", false},
        {"Produits", ":/icons/n_produits.png", "#1DA19F", false},
        {"Commandes", ":/icons/n_commandes.png", "#E2712B", false},
        {"Chiffre d'affaires", ":/icons/e_trend.png", "#0F6F74", false},
        {"Chiffre d'achats", ":/icons/e_box.png", "#1DA19F", false},
        {"Taux de bénéfice", ":/icons/chart_donut.png", "#E2712B", true}};
    for (int i = 0; i < 6; ++i) {
        T.kpi[i] = new TuileKpi(tuiles[i].titre, tuiles[i].icone, QColor(tuiles[i].couleur), tuiles[i].sombre, i);
        new SurvolCarte(T.kpi[i]);
        T.cartes << T.kpi[i];
    }
    placerTuiles(1920);
    tableau->installEventFilter(new SuiviLargeur(tableau));
    v->addLayout(T.grilleKpi);

    // ---- chiffre d'affaires (14 jours / 12 mois) + commandes par statut ----
    auto *ligneGraph = new QHBoxLayout;
    T.ligneGraph = ligneGraph;
    ligneGraph->setSpacing(18);
    QFrame *carteCA = cadreClasse("carteI");
    auto *vCA = new QVBoxLayout(carteCA);
    vCA->setContentsMargins(24, 18, 22, 14);
    vCA->setSpacing(4);
    auto *hautCA = new QHBoxLayout;
    hautCA->addWidget(enteteSection("02 — Ventes", "Chiffre ", "d'affaires", "."), 0, Qt::AlignTop);
    hautCA->addStretch();
    auto *bascule = cadreClasse("basculeFond");
    auto *hB = new QHBoxLayout(bascule);
    hB->setContentsMargins(4, 4, 4, 4);
    hB->setSpacing(2);
    T.bouton14 = new QPushButton("14 jours");
    T.bouton12 = new QPushButton("12 mois");
    auto *groupe = new QButtonGroup(bascule);
    for (QPushButton *b : {T.bouton14, T.bouton12}) {
        b->setProperty("class", "bascule");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        groupe->addButton(b);
        hB->addWidget(b);
    }
    T.bouton14->setChecked(true);
    QObject::connect(T.bouton14, &QPushButton::clicked, this, [] { montrerCA(false); });
    QObject::connect(T.bouton12, &QPushButton::clicked, this, [] { montrerCA(true); });
    hautCA->addWidget(bascule, 0, Qt::AlignTop);
    vCA->addLayout(hautCA);
    auto *ligneTotal = new QHBoxLayout;
    T.totalCA = new QLabel("—");
    T.totalCA->setStyleSheet("color:#13878A;font-family:'DS Playfair'; font-size:24px;font-weight:800;");
    T.infoCA = new QLabel;
    T.infoCA->setStyleSheet("color:#4B6461;font-size:12px;");
    ligneTotal->addWidget(T.totalCA);
    ligneTotal->addSpacing(10);
    ligneTotal->addWidget(T.infoCA, 0, Qt::AlignBottom);
    ligneTotal->addStretch();
    vCA->addLayout(ligneTotal);
    T.graph = new GraphCA;
    vCA->addWidget(T.graph, 1);
    new SurvolCarte(carteCA);
    T.cartes << carteCA;
    ligneGraph->addWidget(carteCA, 3);

    QFrame *carteStatut = cadreClasse("carteI");
    auto *vS = new QVBoxLayout(carteStatut);
    vS->setContentsMargins(24, 18, 22, 18);
    vS->setSpacing(6);
    vS->addWidget(enteteSection("03 — Commandes", "Commandes par ", "statut", "."));
    T.totalStatut = new QLabel;
    T.totalStatut->setStyleSheet("color:#4B6461;font-size:12px;");
    vS->addWidget(T.totalStatut);
    T.lyRepartition = new QHBoxLayout;
    T.lyRepartition->setSpacing(18);
    vS->addLayout(T.lyRepartition, 1);
    new SurvolCarte(carteStatut);
    T.cartes << carteStatut;
    ligneGraph->addWidget(carteStatut, 2);
    v->addLayout(ligneGraph);

    // ---- ventes récentes (photos) + panneau sarcelle « Votre progression » ----
    auto *ligneBas = new QHBoxLayout;
    T.ligneBas = ligneBas;
    ligneBas->setSpacing(18);
    auto *colVentes = new QVBoxLayout;
    colVentes->setSpacing(14);
    colVentes->addWidget(enteteSection("04 — Articles", "Ventes ", "récentes", "."));
    T.diaporama = new DiaporamaVentes;
    T.cartes << T.diaporama;
    colVentes->addWidget(T.diaporama, 1);
    ligneBas->addLayout(colVentes, 3);

    auto *sombre = new QFrame;
    sombre->setObjectName("panneauSombre");
    sombre->setMinimumWidth(340);
    auto *vs = new QVBoxLayout(sombre);
    vs->setContentsMargins(24, 22, 24, 22);
    vs->setSpacing(14);
    vs->addWidget(enteteSection("05 — Performance", "Votre ", "progression", ".", true));
    auto *ligneClients = new QHBoxLayout;
    T.titreClients = new QLabel;
    T.titreClients->setStyleSheet("color:white;font-size:13px;font-weight:700;");
    auto *periode = new QLabel("30 derniers jours");
    periode->setStyleSheet("color:rgba(255,255,255,0.75);font-size:11px;");
    ligneClients->addWidget(T.titreClients);
    ligneClients->addStretch();
    ligneClients->addWidget(periode);
    vs->addLayout(ligneClients);
    T.lyAvatars = new QHBoxLayout;
    T.lyAvatars->setSpacing(10);
    vs->addLayout(T.lyAvatars);
    for (int i = 0; i < 3; ++i) {
        CarteProgression &c = T.prog[i];
        c.cadre = cadreClasse("progression");
        auto *vc = new QVBoxLayout(c.cadre);
        vc->setContentsMargins(18, 14, 18, 14);
        vc->setSpacing(10);
        auto *haut = new QHBoxLayout;
        c.titre = new QLabel;
        c.titre->setProperty("class", "titreProg");
        c.titre->setMaximumWidth(230);
        c.montant = new QLabel;
        c.montant->setProperty("class", "montantProg");
        haut->addWidget(c.titre);
        haut->addStretch();
        haut->addWidget(c.montant);
        c.barre = new QProgressBar;
        c.barre->setRange(0, 1000);
        c.barre->setTextVisible(false);
        auto *bas = new QHBoxLayout;
        auto *sac = new QLabel;
        sac->setPixmap(iconeTeinte(":/icons/bag_teal.png", 14, SARCELLE, dpr));
        c.info = new QLabel;
        c.info->setProperty("class", "infoProg");
        c.badge = new QLabel;
        bas->addWidget(sac);
        bas->addWidget(c.info);
        bas->addStretch();
        bas->addWidget(c.badge);
        vc->addLayout(haut);
        vc->addWidget(c.barre);
        vc->addLayout(bas);
        new SurvolCarte(c.cadre);
        T.cartes << c.cadre;
        vs->addWidget(c.cadre);
    }
    vs->addStretch();
    ligneBas->addWidget(sombre, 2);
    v->addLayout(ligneBas, 1);

    defile->setGeometry(ui->pageAccueil->rect());
    defile->show();
}

void MainWindow::majTableauAccueil()
{
    if (!m_tableauAccueil)
        return;
    const QLocale fr(QLocale::French);
    auto nombre = [fr](double v) { return fr.toString(v, 'f', 0); };
    const ChiffresAccueil c = Accueil::chiffres();
    const QDate aujourdhui = QDate::currentDate();
    int aLivrer = 0;                               // livraisons prévues aujourd'hui (puces du héros)
    for (const NotificationCommande &n : Commande::notifications())
        if (n.type == NotificationCommande::Aujourdhui) ++aLivrer;

    // ---------- héros : salut, à surveiller, pouls de l'atelier ----------
    QString nom = ui->labelNomCompte->text().trimmed();
    if (nom.isEmpty()) nom = "Admin";
    const PoulsAtelier pouls = Accueil::pouls();
    const int stockFaible = Accueil::articlesStockFaible();
    const int machinesArret = pouls.machines - pouls.machinesOk;
    T.heros->setDonnees(
        nom,
        QString("%1 commande(s) en préparation · %2 point(s) à surveiller")
            .arg(nombre(c.enPreparation)).arg(stockFaible + machinesArret),
        {QString("%1 commande(s) aujourd'hui").arg(Accueil::commandesDuJour()),
         QString("%1 livraison(s) prévue(s)").arg(aLivrer),
         QString("%1 article(s) presque épuisé(s)").arg(stockFaible),
         QString("%1 machine(s) à l'arrêt").arg(machinesArret)},
        {{"Commandes livrées", pouls.livrees, pouls.commandes, QColor("#E2712B")},
         {"Produits disponibles", pouls.enStock, pouls.produits, QColor("#C4ECE2")},
         {"Machines en marche", pouls.machinesOk, pouls.machines, QColor("#E2712B")}});
    T.heros->rejouer();

    // ---------- ventes (pour le ruban, les photos et la progression) ----------
    const QList<VenteArticle> ventes = Accueil::ventesArticles();
    QMap<QString, QPair<int, double>> categories;          // catégorie -> (paquets, montant)
    for (const VenteArticle &va : ventes) {
        categories[va.categorie].first += va.paquets;
        categories[va.categorie].second += va.montant;
    }
    QStringList ordreCat = categories.keys();
    std::sort(ordreCat.begin(), ordreCat.end(), [&](const QString &a, const QString &b) {
        return categories[a].second > categories[b].second;
    });
    int nb30 = 0;
    const double ca30 = Accueil::caEntre(aujourdhui.addDays(-29), aujourdhui, &nb30);

    // ---------- ruban de mots ----------
    QStringList mots;
    mots << QString("%1 DT en 30 jours").arg(compact(ca30));
    if (!ventes.isEmpty()) mots << ventes.first().nom;
    for (const QString &cat : ordreCat.mid(0, 3)) mots << cat;
    mots << QString("%1 commandes").arg(nombre(c.commandes)) << QString("%1 paquets en stock").arg(nombre(c.paquetsStock));
    const QList<BoutiqueTop> top = Accueil::meilleuresBoutiques(1);
    if (!top.isEmpty()) mots << top.first().nom;
    mots << "Dar el San3aa";
    T.ruban->setMots(mots);

    // ---------- 6 tuiles : les chiffres montent ----------
    auto entier = [fr](double x) { return fr.toString(x, 'f', 0); };
    auto dinars = [](double x) { return compact(x) + " DT"; };
    const double benefice = c.chiffreAffaires - c.achats;
    const double taux = c.chiffreAffaires > 0 ? benefice * 100.0 / c.chiffreAffaires : 0;
    double evol = 0;
    const bool comparable = c.caMoisPrecedent > 0;
    if (comparable) evol = (c.caMois - c.caMoisPrecedent) * 100.0 / c.caMoisPrecedent;
    T.kpi[0]->setValeur(c.employes, entier, QString("+%1 ce mois").arg(nombre(c.nouveauxEmployes)),
                        c.nouveauxEmployes > 0, 500);
    T.kpi[1]->setValeur(c.produits, entier, QString("%1 paquets en stock").arg(nombre(c.paquetsStock)), false, 620);
    T.kpi[2]->setValeur(c.commandes, entier, QString("%1 en préparation").arg(nombre(c.enPreparation)), false, 740);
    T.kpi[3]->setValeur(c.chiffreAffaires, dinars,
                        comparable ? QString("%1 %2 % ce mois").arg(evol >= 0 ? "+" : "−", nombre(qAbs(evol)))
                                   : QString("%1 DT ce mois").arg(compact(c.caMois)),
                        comparable && evol >= 0, 860);
    T.kpi[4]->setValeur(c.achats, dinars, QString("%1 DT ce mois").arg(compact(c.achatsMois)), false, 980);
    T.kpi[5]->setValeur(taux, [fr](double x) { return fr.toString(x, 'f', 1) + " %"; },
                        c.lignesSansPrix > 0 ? QString("%1 vente(s) sans prix d'achat").arg(c.lignesSansPrix)
                                             : QString("Bénéfice %1 DT").arg(compact(benefice)),
                        benefice > 0 && c.lignesSansPrix == 0, 1100);

    // ---------- chiffre d'affaires : 14 jours et 12 mois ----------
    T.ca14 = Accueil::caParJour(14);
    T.ca12 = Accueil::caParMois(aujourdhui.year());
    T.etiq14.clear();
    T.bulles14.clear();
    for (int i = 13; i >= 0; --i) {
        const QDate d = aujourdhui.addDays(-i);
        T.etiq14 << QString::number(d.day());
        QString b = fr.toString(d, "dddd d MMMM");
        if (!b.isEmpty()) b[0] = b[0].toUpper();
        T.bulles14 << b;
    }
    T.etiq12.clear();
    T.bulles12.clear();
    for (int m = 1; m <= 12; ++m) {
        QString court = fr.monthName(m, QLocale::ShortFormat);
        if (!court.isEmpty()) court[0] = court[0].toUpper();
        T.etiq12 << court.remove('.');
        QString b = fr.monthName(m) + " " + QString::number(aujourdhui.year());
        b[0] = b[0].toUpper();
        T.bulles12 << b;
    }
    montrerCA(T.bouton12->isChecked());

    // ---------- commandes par statut (anneau du module Commandes) ----------
    viderTableau(T.lyRepartition);
    const QMap<QString, int> statuts = Commande::statistiquesParStatut();
    auto *anneau = new CommandeChart;
    anneau->setFixedSize(170, 170);
    anneau->setData(statuts.value(QStringLiteral("Livrée")), statuts.value(QStringLiteral("Préparation")),
                    statuts.value(QStringLiteral("En cours")), statuts.value(QStringLiteral("Annulée")));
    const int totalCmd = anneau->total();
    T.totalStatut->setText(QString("%1 commande(s) au total").arg(totalCmd));
    auto *legende = new QVBoxLayout;
    legende->setSpacing(10);
    legende->addStretch();
    const QList<std::pair<QString, QString>> partsLegende = {
        {QStringLiteral("Livrée"), "#13878A"}, {QStringLiteral("Préparation"), "#E2712B"},
        {QStringLiteral("En cours"), "#5AA29B"}, {QStringLiteral("Annulée"), "#B4432F"}};
    int rangLeg = 0;
    for (const auto &pl : partsLegende) {
        const int n = statuts.value(pl.first, 0);
        auto *l = new QLabel(QString("<span style='color:%1;font-size:14px;'>●</span>&nbsp;<b>%2</b>"
                                     "&nbsp;&nbsp;<span style='color:#4B6461;'>%3 % · %4</span>")
                                 .arg(pl.second, pl.first).arg(totalCmd > 0 ? qRound(100.0 * n / totalCmd) : 0).arg(n));
        l->setTextFormat(Qt::RichText);
        l->setStyleSheet("color:#13878A;font-size:12px;");
        legende->addWidget(l);
        apparaitre(l, 900 + rangLeg++ * 140);
    }
    legende->addStretch();
    T.lyRepartition->addStretch();
    T.lyRepartition->addWidget(anneau);
    T.lyRepartition->addLayout(legende);
    T.lyRepartition->addStretch();

    // ---------- ventes récentes ----------
    {   // un article après l'autre, du plus vendu au moins vendu (10 au maximum)
        double totalPart = 0;
        for (const VenteArticle &va : ventes) totalPart += va.montant;
        QList<DiaporamaVentes::Diapo> diapos;
        for (int i = 0; i < ventes.size() && i < 10; ++i) {
            const VenteArticle &va = ventes[i];
            DiaporamaVentes::Diapo d;
            d.photo = QPixmap(cheminPhoto(va.image));
            d.rang = i == 0 ? QString("N°1 DES VENTES") : QString("N°%1").arg(i + 1);
            d.categorie = va.categorie;
            d.nom = va.nom;
            d.detail = QString("%1 paquet(s) vendu(s) · %2 DT").arg(va.paquets).arg(compact(va.montant));
            if (totalPart > 0) d.part = QString("%1 %").arg(qRound(100 * va.montant / totalPart));
            diapos << d;
        }
        T.diaporama->setDiapos(diapos);
    }

    // ---------- nouveaux clients ----------
    T.titreClients->setText(QString("Nouveaux clients (%1)").arg(Accueil::nouveauxClients(30)));
    viderTableau(T.lyAvatars);
    static const char *couleursAvatar[] = {"#E2712B", "#1DA19F", "#E2712B", "#C4ECE2"};
    const QList<ClientRecent> recents = Accueil::derniersClients(4);
    for (int i = 0; i < recents.size(); ++i) {
        const ClientRecent &r = recents[i];
        auto *bloc = new QWidget;
        auto *vb = new QVBoxLayout(bloc);
        vb->setContentsMargins(0, 0, 0, 0);
        vb->setSpacing(4);
        const QStringList motsNom = r.nom.split(' ', Qt::SkipEmptyParts);
        QString initiales;
        for (const QString &m : motsNom.mid(0, 2)) initiales += m.left(1).toUpper();
        auto *avatar = new QLabel(initiales.isEmpty() ? "?" : initiales);
        avatar->setFixedSize(52, 52);
        avatar->setAlignment(Qt::AlignCenter);
        avatar->setStyleSheet(QString("background:%1;color:#13878A;border:3px solid rgba(255,255,255,0.9);"
                                      "border-radius:26px;font-size:15px;font-weight:800;").arg(couleursAvatar[i % 4]));
        avatar->setToolTip(r.nom + (r.ville.isEmpty() ? QString() : " · " + r.ville));
        auto *prenom = new QLabel(motsNom.isEmpty() ? r.nom : motsNom.first());
        prenom->setAlignment(Qt::AlignCenter);
        prenom->setStyleSheet("color:white;font-size:11px;");
        vb->addWidget(avatar, 0, Qt::AlignHCenter);
        vb->addWidget(prenom);
        T.lyAvatars->addWidget(bloc);
        apparaitre(bloc, 1300 + i * 150);
    }
    T.lyAvatars->addStretch();

    // ---------- votre progression ----------
    auto badge = [](QLabel *l, const QString &texte, bool bon) {
        l->setText(texte);
        l->setStyleSheet(QString("background:%1;color:%2;border-radius:9px;padding:2px 10px;font-size:11px;font-weight:bold;")
                             .arg(bon ? "#E4EFEA" : "#F6E1DA", bon ? "#13878A" : "#B4432F"));
    };
    int nbAvant = 0;
    const double caAvant = Accueil::caEntre(aujourdhui.addDays(-59), aujourdhui.addDays(-30), &nbAvant);
    T.prog[0].titre->setText("Ventes · 30 derniers jours");
    T.prog[0].montant->setText(nombre(ca30) + " DT");
    T.prog[0].info->setText(QString("%1 commande(s)").arg(nb30));
    const double reference = qMax(ca30, caAvant);
    remplir(T.prog[0].barre, reference > 0 ? qRound(1000 * ca30 / reference) : 0, 1400);
    if (caAvant > 0) {
        const double pct = (ca30 - caAvant) * 100.0 / caAvant;
        badge(T.prog[0].badge, QString("%1 %2 %").arg(pct >= 0 ? "↗" : "↘", nombre(qAbs(pct))), pct >= 0);
    } else {
        badge(T.prog[0].badge, ca30 > 0 ? "Nouveau" : "—", true);
    }
    double totalVentes = 0;
    for (const VenteArticle &va : ventes) totalVentes += va.montant;
    const double plusHaut = ventes.isEmpty() ? 0 : ventes.first().montant;
    const VenteArticle *cas[2] = {ventes.isEmpty() ? nullptr : &ventes.last(),
                                  ventes.isEmpty() ? nullptr : &ventes.first()};
    const QString titres[2] = {"Moins vendu", "Meilleure vente"};
    for (int k = 0; k < 2; ++k) {
        CarteProgression &cp = T.prog[k + 1];
        const VenteArticle *va = cas[k];
        cp.titre->setText(va ? QString("%1 · %2").arg(titres[k], va->nom) : titres[k]);
        cp.titre->setToolTip(cp.titre->text());
        cp.montant->setText(va ? nombre(va->montant) + " DT" : QString("—"));
        cp.info->setText(va ? QString("%1 paquet(s)").arg(va->paquets) : QString("Aucune vente"));
        remplir(cp.barre, va && plusHaut > 0 ? qRound(1000 * va->montant / plusHaut) : 0, 1550 + k * 150);
        const int part = va && totalVentes > 0 ? qRound(100 * va->montant / totalVentes) : 0;
        badge(cp.badge, QString("%1 %2 %").arg(k == 0 ? "↘" : "↗").arg(part), k == 1);
    }

    // ---------- entrée : les cartes apparaissent l'une après l'autre ----------
    for (int i = 0; i < T.cartes.size(); ++i)
        apparaitre(T.cartes[i], 80 + i * 70);
}

