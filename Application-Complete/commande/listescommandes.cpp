// =============================================================================
//  MODULE COMMANDE - interface des 3 listes : Commandes | Ventes | Livraisons
//    1. ce qui change d'un onglet à l'autre (textes, colonnes, cartes, filtre)
//    2. les lignes : Commande::afficher(), Devis::ventes() ; une seule lecture de la base par onglet
//    3. le tableau commun : cellules, badges, étapes, boutons d'action, filtres
//  Rapidité : seules les lignes visibles à l'écran sont dessinées (garnirListe), les autres le sont
//  quand on descend dans le tableau.
// =============================================================================
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "animations.h"
#include "cartegps.h"
#include "commande.h"
#include "commandechart.h"
#include "droits.h"
#include "gabarit.h"
#include "langue.h"
#include "produitinterface.h"          // DevisUi : icônes et étapes (mêmes que les achats)

#include <QDesktopServices>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollBar>
#include <QTableWidget>
#include <QToolButton>
#include <QUrl>

namespace {

enum { Commandes, Ventes, Livraisons };

// -----------------------------------------------------------------------------
//  1. Ce qui change d'un onglet à l'autre
// -----------------------------------------------------------------------------
struct Carte { QString titre, filtre, detail, icone, fond, couleur; };   // detail vide : pourcentage du total
struct Onglet
{
    QString titre, vide, compte, nouveau, recherche;
    QStringList colonnes, filtres;
    QList<Carte> cartes;
};

const Onglet &onglet(int i)
{
    static const QString vert = "#E4EFEA", petrole = "#13878A", abricot = "#FBEADB", orange = "#B9561A",
                         rose = "#F6E1DA", rouge = "#B4432F";
    static const Onglet liste[] = {
        {"Liste des commandes", "Aucune commande ne correspond.", "Affichage de %1 sur %2 commande(s)",
         "+  Nouvelle commande", "Rechercher une commande...",
         {"Commande", "Client", "Statut", "Paiement", "Livraison", "Livreur", "Montant TTC", "Actions"},
         {"Tous les statuts", "Préparation", "En cours", "Livrée", "Annulée"},
         {{"Total des commandes", "", "Toutes les commandes", "panier", vert, petrole},
          {"En préparation", "Préparation", "", "colis", abricot, orange},
          {"En livraison", "En cours", "", "camion", vert, petrole},
          {"Livrées", "Livrée", "", "ok", vert, petrole}}},
        {"Ventes en cours", "Aucune vente ne correspond.", "Affichage de %1 sur %2 vente(s)",
         "+  Nouveau devis", "Rechercher une vente : devis, commande, client...",
         {"Vente", "Client", "Étapes", "Montant TTC", "Actions"},
         {"Toutes les ventes", "À fabriquer", "Devis en attente", "En livraison"},
         {{"Ventes en cours", "", "du devis à la facture", "panier", vert, petrole},
          {"À fabriquer", "À fabriquer", "stock insuffisant", "fabriquer", abricot, orange},
          {"Devis en attente", "Devis en attente", "réponse du client attendue", "mail", vert, petrole},
          {"En livraison", "En livraison", "avec le livreur", "camion", vert, petrole}}},
        {"Livraisons", "Aucune livraison ne correspond.", "Affichage de %1 sur %2 livraison(s)",
         "+  Nouvelle commande", "Rechercher une livraison : client, adresse, livreur...",
         {"Livraison", "Client", "Étapes", "Montant TTC", "Actions"},
         {"Toutes les livraisons", "Sans livreur", "En route", "En retard", "Livrées aujourd'hui", "Sans position sur la carte"},
         {{"Sans livreur", "Sans livreur", "livreur à choisir", "utilisateur", abricot, orange},
          {"En route", "En route", "avec le livreur", "camion", vert, petrole},
          {"En retard", "En retard", "date prévue dépassée", "historique", rose, rouge},
          {"Livrées aujourd'hui", "Livrées aujourd'hui", "reçues par le client", "ok", vert, petrole}}}};
    return liste[i];
}

const int LARGEUR_NUMERO = 158, LARGEUR_CLIENT = 168, LARGEUR_MONTANT = 124;   // mêmes colonnes dans les 3 onglets
const int LARGEUR_AVEC_COTE = 1480;    // en dessous, la colonne de droite laisse sa place au tableau

QString dt(double v) { return QLocale(QLocale::French).toString(v, 'f', 3); }
QString jour(const QDate &d) { return d.toString("dd/MM/yyyy"); }

// Carte de statistiques ou libellé cliquable (main au survol, info-bulle, action au clic gauche)
class ZoneCliquable : public QObject
{
public:
    ZoneCliquable(QWidget *w, const QString &aide, std::function<void()> action) : QObject(w), m_action(std::move(action))
    {
        w->setCursor(Qt::PointingHandCursor);
        w->setToolTip(aide);
        w->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        const bool appui = e->type() == QEvent::MouseButtonPress, relache = e->type() == QEvent::MouseButtonRelease;
        if ((!appui && !relache) || static_cast<QMouseEvent *>(e)->button() != Qt::LeftButton) return QObject::eventFilter(o, e);
        if (relache && static_cast<QWidget *>(o)->rect().contains(static_cast<QMouseEvent *>(e)->position().toPoint())) m_action();
        return true;
    }

private:
    std::function<void()> m_action;
};

// Badge ou bouton rangé à gauche de sa cellule
QWidget *dansCellule(QWidget *contenu)
{
    auto *w = new QWidget;
    auto *l = new QHBoxLayout(w);
    l->setContentsMargins(0, 0, 8, 0);
    l->addWidget(contenu);
    l->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    return w;
}

} // namespace

// -----------------------------------------------------------------------------
//  2. Les lignes de chaque onglet
// -----------------------------------------------------------------------------
// Une ligne par commande : la base est lue par Commande::afficher() (les plus récentes en premier)
QList<LigneListe> MainWindow::lignesCommandes()
{
    m_etatsFabrication = Fabrication::etats();   // devis confirmés : commandes qui attendent la fabrication
    const std::unique_ptr<QSqlQueryModel> model(Ctmp.afficher());
    while (model->canFetchMore()) model->fetchMore();
    QList<LigneListe> lignes;
    for (int k = 0; k < model->rowCount(); ++k) {
        auto valeur = [&model, k](int c) { return model->index(k, c).data(); };
        LigneListe l;
        l.commande = l.numero = valeur(0).toString();
        l.client = valeur(1).toString();
        l.date = valeur(2).toDate();
        l.sousNumero = jour(l.date);
        l.montantHt = valeur(3).toDouble();
        l.statut = valeur(4).toString();
        l.paiement = valeur(5).toString();
        l.livreur = valeur(6).toString();
        l.livraison = l.statut == "Annulée" ? l.statut : valeur(7).toString();   // NULL en base
        l.adresse = valeur(8).toString();
        l.fabrication = l.statut == "Préparation" ? m_etatsFabrication.value(l.commande) : QString();
        l.filtres << l.statut;
        lignes << l;
    }
    return lignes;
}

// Une ligne par vente : devis › (fabrication) › bon de commande › bon de livraison › facture
QList<LigneListe> MainWindow::lignesVentes()
{
    Devis::preparerBase();
    QList<LigneListe> lignes;
    for (const Vente &v : Devis::ventes()) {
        const QString st = v.statutCommande, id = v.idCommande, dv = v.devis;
        if (st == "Livrée") continue;                       // facture faite : la vente est dans l'Historique
        LigneListe l;
        l.commande = id;
        l.devis = dv;
        l.numero = id.isEmpty() ? dv : id;
        l.date = v.date().date();
        l.sousNumero = id.isEmpty() ? "Devis du " + jour(l.date) : (dv.isEmpty() ? QString("Sans devis") : dv) + " · " + jour(l.date);
        l.client = v.client;
        l.statut = st;
        l.montantHt = v.total;
        if (v.fabrication == "A") l.filtres << "À fabriquer";
        if (v.statutDevis == "Envoyé") l.filtres << "Devis en attente";
        if (st == "En cours") l.filtres << "En livraison";

        // -- devis
        auto devis = [&](const QString &texte, const QString &etat, const QString &icone, const QString &aide) {
            l.etapes << EtapeListe{texte, etat, icone, aide, [this, dv, brouillon = v.statutDevis == "Brouillon"] {
                if (brouillon) editerDevis(dv);
                else imprimerDevis(dv);
            }};
        };
        if (dv.isEmpty()) devis("Sans devis", "attente", "doc", "Commande passée directement (page Commandes)");
        else if (v.statutDevis == "Confirmé")
            devis("Devis " + dv, "fait", "doc", QString("Confirmé %1 · cliquez pour voir, imprimer ou envoyer")
                                                    .arg(v.canal.isEmpty() ? QString() : "par " + v.canal.toLower()));
        else if (v.statutDevis == "Refusé") devis("Devis refusé", "refus", "non", "Le client a refusé le devis " + dv);
        else if (v.statutDevis == "Expiré") devis("Devis expiré", "refus", "doc", "Plus valable : renvoyez un devis à jour");
        else if (v.statutDevis == "Brouillon") devis("Devis " + dv, "courant", "doc", "Brouillon : à compléter puis envoyer au client");
        else devis("Devis envoyé", "encours", "mail", "En attente de la réponse du client · cliquez pour renvoyer");

        if (st == "Annulée")
            l.etapes << EtapeListe{"Commande annulée", "refus", "non", "Commande " + id + " annulée", [this, id] { voirCommande(id); }};
        else if (v.statutDevis != "Refusé") {
            // -- fabrication (seulement s'il manquait du stock)
            const bool fabriquee = v.fabrication == "P";
            if (!v.fabrication.isEmpty())
                l.etapes << EtapeListe{fabriquee ? "Fabriqué" : "Fabriquer", fabriquee ? "fait" : "alerte", "fabriquer",
                                       fabriquee ? "Ce qui manquait a été fabriqué"
                                                 : "Stock insuffisant : fabriquer ce qui manque, puis le marquer fabriqué",
                                       [this, id, fabriquee] { if (!fabriquee) fabriquerCommande(id); }};
            // -- bon de commande, bon de livraison, facture
            const bool prete = !id.isEmpty() && (v.fabrication.isEmpty() || fabriquee), partie = st == "En cours";
            l.etapes << EtapeListe{"Bon de commande", !prete ? "attente" : partie ? "fait" : "courant", "doc",
                                   id.isEmpty() ? "Après la confirmation du devis" : !prete ? "Après la fabrication"
                                       : partie ? "Cliquez pour voir, imprimer ou envoyer"
                                                : "Imprimer / envoyer · puis « Expédier la commande »",
                                   [this, id] { ouvrirDocumentVente("bc", id); }}
                     << EtapeListe{"Bon de livraison", partie ? "courant" : "attente", "camion",
                                   partie ? "En livraison · le livreur fait signer le client sur son téléphone (page du livreur)"
                                          : prete ? "Expédiez la commande (page du bon de commande)" : "",
                                   [this, id] { ouvrirDocumentVente("bl", id); }}
                     << EtapeListe{"Facture", "attente", "facture", "Après la réception par le client", {}};
        }

        // détail du calcul (info-bulle du montant)
        l.bulleMontant = "<b>Détail du calcul</b><br>";
        for (const QString &c : v.calcul) l.bulleMontant += c.toHtmlEscaped() + "<br>";
        l.bulleMontant += QString("Total avant remise : <b>%1 DT</b><br>").arg(dt(v.brut));
        if (!v.remise.isEmpty())
            l.bulleMontant += QString("Remise %1 : − %2 DT<br>").arg(v.remise.toHtmlEscaped(), dt(v.montantRemise));
        l.bulleMontant += QString("Total HT après remise : <b>%1 DT</b><br>").arg(dt(v.total))
                          + QString("Net à payer TTC (TVA %1 % + timbre) : <b>%2 DT</b>")
                                .arg(qRound(Produit::TAUX_TVA * 100)).arg(dt(ttcDepuisHt(v.total)));
        lignes << l;
    }
    return lignes;
}

// Une ligne par livraison : adresse › livreur › expédiée › livrée › encaissée.
// À livrer d'abord (par date prévue), puis celles livrées cette semaine ou pas encore encaissées.
QList<LigneListe> MainWindow::lignesLivraisons(const QList<LigneListe> &commandes)
{
    const QDate aujourdhui = QDate::currentDate();
    const QHash<QString, LivraisonPrevue> prevues = Commande::livraisonsPrevues();   // date et position de chaque livraison
    const bool peutAffecter = Droits::peut("commande", Droits::Modifier);
    QList<LigneListe> lignes;
    for (LigneListe l : commandes) {
        const LivraisonPrevue prevue = prevues.value(l.commande);
        const QString id = l.commande, st = l.statut;
        const QDate date = prevue.date;
        const bool livree = st == "Livrée", payee = l.paiement == "Payé";
        if (st == "Annulée" || (Droits::livreur() && prevue.idLivreur != Droits::idEmploye())
            || (livree && payee && date.isValid() && date < aujourdhui.addDays(-7))) continue;
        l.gps = prevue.gps;
        l.date = date;
        l.numero = "LIV-" + id.mid(4);
        l.alerte = !livree && date.isValid() && date < aujourdhui;
        l.sousNumero = id + " · " + (!date.isValid() ? QString("date à fixer")
                                     : livree ? "livrée le " + date.toString("dd/MM") : l.alerte ? "retard, " + date.toString("dd/MM")
                                              : "prévue le " + date.toString("dd/MM"));
        const bool surCarte = !l.gps.isEmpty(), sansLivreur = l.livreur.isEmpty();
        if (!livree && sansLivreur) l.filtres << "Sans livreur";
        if (st == "En cours") l.filtres << "En route";
        if (l.alerte) l.filtres << "En retard";
        if (livree && date == aujourdhui) l.filtres << "Livrées aujourd'hui";
        if (!livree && !surCarte) l.filtres << "Sans position sur la carte";

        l.etapes
            << EtapeListe{surCarte ? "Sur la carte" : "Placer sur la carte", surCarte ? "fait" : "option", "epingle",
                          surCarte ? "Position GPS " + l.gps + " · cliquez pour la voir ou la corriger"
                                   : "Choisir l'adresse du client sur la carte (itinéraire du livreur)",
                          [this, id] { placerLivraisonSurCarte(id); }}
            << EtapeListe{sansLivreur ? "Affecter un livreur" : l.livreur, !sansLivreur ? "fait" : livree ? "attente" : "courant",
                          "utilisateur",
                          sansLivreur ? "Choisir le livreur de la commande" : livree ? "A livré la commande"
                              : peutAffecter ? "Cliquez pour changer de livreur" : "Livreur de la commande",
                          peutAffecter ? std::function<void()>([this, id] { affecterLivreur(id); }) : nullptr}
            << (st == "Préparation"
                    ? EtapeListe{"Expédier", sansLivreur ? "attente" : "courant", "camion", "La commande part avec le livreur",
                                 [this, id] { changerStatutCommande(id, "En cours"); }}
                    : EtapeListe{"Expédiée", "fait", "camion", "Commande expédiée", {}})
            << (st == "En cours"
                    ? EtapeListe{"Livrer", l.alerte ? "alerte" : "courant", "ok", "Le client a reçu sa commande : la marquer livrée",
                                 [this, id] { changerStatutCommande(id, "Livrée"); }}
                    : EtapeListe{livree ? "Livrée" : "Livrer", livree ? "fait" : "attente", "ok",
                                 livree ? "Livrée le " + jour(date) : "Après l'expédition", {}})
            << (payee ? EtapeListe{"Encaissée", "fait", "facture", "Paiement reçu", {}}
                      : EtapeListe{l.paiement == "À crédit" ? "Régler le crédit" : "Encaisser", livree ? "courant" : "attente", "facture",
                                   "Paiement : " + l.paiement, [this, id] { encaisserCommande(id); }});
        lignes << l;
    }
    std::stable_sort(lignes.begin(), lignes.end(), [](const LigneListe &a, const LigneListe &b) {
        const bool la = a.statut == "Livrée", lb = b.statut == "Livrée";
        if (la != lb) return lb;
        if (a.date.isValid() != b.date.isValid()) return a.date.isValid();
        return a.date != b.date ? a.date < b.date : a.commande < b.commande;
    });
    return lignes;
}

// -----------------------------------------------------------------------------
//  3. Le tableau commun
// -----------------------------------------------------------------------------
void MainWindow::initialiserListesCmd()
{
    QTableWidget *t = ui->ordersTable;
    t->setRowCount(0);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(52);
    t->setShowGrid(false);
    t->setFocusPolicy(Qt::NoFocus);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->setMouseTracking(true);
    t->setContextMenuPolicy(Qt::CustomContextMenu);          // clic droit : actions de la commande
    t->setStyleSheet("QHeaderView::section{font-size:11px;}");
    QHeaderView *h = t->horizontalHeader();
    h->setHighlightSections(false);
    h->setSectionsClickable(false);
    h->setFixedHeight(36);
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    h->setStretchLastSection(false);
    connect(t, &QWidget::customContextMenuRequested, this, &MainWindow::menuCommande);
    connect(t->verticalScrollBar(), &QScrollBar::valueChanged, this, &MainWindow::garnirListe);
    connect(t, &QTableWidget::cellEntered, this, [t](int, int c) { t->viewport()->setCursor(c <= 1 ? Qt::PointingHandCursor : Qt::ArrowCursor); });
    connect(t, &QTableWidget::cellClicked, this, [this](int r, int c) {   // le numéro et le client ouvrent la fiche
        if (c <= 1) voirLigneListe(m_listeCmd.value(r));
    });
    m_videCmd = new QLabel(t->viewport());                    // « Aucune commande ne correspond. »
    m_videCmd->setStyleSheet("color:#4B6461;font-size:12px;background:transparent;");
    m_videCmd->setGeometry(10, 14, 600, 24);

    m_ongletCommandes = new QPushButton("Commandes");
    m_ongletVentes = new QPushButton("Ventes");
    m_ongletLivraisons = new QPushButton("Livraisons");
    m_ongletVentes->setToolTip("Une ligne par vente : devis, fabrication, bon de commande, bon de livraison, facture");
    m_ongletLivraisons->setToolTip("Une ligne par livraison : adresse sur la carte, livreur, en route, livrée, encaissée");
    const QList<QPushButton *> onglets = {m_ongletCommandes, m_ongletVentes, m_ongletLivraisons};
    m_ongletsCmd = Gabarit::barreOnglets(onglets, ui->zoneCommandes);
    for (int i = 0; i < 3; ++i)
        connect(onglets[i], &QPushButton::clicked, this, [this, i] { basculerOngletCmd(i); afficherCommandes(); });

    // les 4 cartes du haut filtrent la liste affichée
    QFrame *const cartes[] = {ui->statTotal, ui->statPrep, ui->statLiv, ui->statDone};
    for (int i = 0; i < 4; ++i)
        new ZoneCliquable(cartes[i], "Afficher seulement ces lignes", [this, i] {
            const QString filtre = onglet(m_ongletCmd).cartes[i].filtre;
            if (filtre == "Livrée") m_btnMasquerTermineesCmd->setChecked(false);   // les livrées doivent être visibles
            const int n = filtre.isEmpty() ? 0 : ui->filterStatus->findText(filtre);
            ui->filterStatus->setCurrentIndex(n == ui->filterStatus->currentIndex() ? 0 : qMax(0, n));   // 2e clic : tout revient
        });
    // « Commandes récentes » : un clic ouvre la commande, « Voir tout » enlève les filtres
    for (QLabel *recente : {ui->recent0, ui->recent1, ui->recent2, ui->recent3, ui->recent4})
        new ZoneCliquable(recente, "Voir le détail de cette commande", [this, recente] {
            const QString id = recente->property("idCommande").toString();
            if (!id.isEmpty()) voirCommande(id);
        });
    new ZoneCliquable(ui->viewAll, "Afficher toutes les commandes", [this] {
        m_btnMasquerTermineesCmd->setChecked(false);
        ui->filterSearchCmd->clear();
        basculerOngletCmd(Commandes);
        afficherCommandes();
        ui->ordersTable->scrollToTop();
    });
    ui->formCommande->raise();                                // le formulaire de commande reste au-dessus
    basculerOngletCmd(Commandes);
}

// 0 = Commandes, 1 = Ventes, 2 = Livraisons : mêmes éléments aux mêmes places, seuls les textes changent
void MainWindow::basculerOngletCmd(int numero)
{
    m_ongletCmd = Droits::livreur() ? int(Livraisons) : numero;   // le livreur n'a que ses livraisons
    const Onglet &o = onglet(m_ongletCmd);
    Gabarit::choisirOnglet(QList<QPushButton *>{m_ongletCommandes, m_ongletVentes, m_ongletLivraisons}[m_ongletCmd]);
    ui->ordersTitle->setText(o.titre);
    ui->btnNew->setText(o.nouveau);
    ui->filterSearchCmd->setPlaceholderText(o.recherche);
    QLabel *const icones[] = {ui->statTotalIcon, ui->iconPrep, ui->iconLiv, ui->iconDone};
    QLabel *const titres[] = {ui->statTotalTitle, ui->labelPrep, ui->labelLiv, ui->labelDone};
    for (int i = 0; i < 4; ++i) {
        const Carte &c = o.cartes[i];
        icones[i]->setPixmap(Gabarit::iconeRonde(c.fond, DevisUi::icone(c.icone, QColor(c.couleur), 88), c.couleur));
        titres[i]->setText(c.titre);
        titres[i]->setStyleSheet(QString("color:%1;font-size:11px;font-weight:bold;").arg(c.couleur));
    }
    {
        const QSignalBlocker b1(ui->filterStatus), b2(ui->filterClient), b3(ui->filterDateCmd);
        ui->filterStatus->clear();
        ui->filterStatus->addItems(o.filtres);
        ui->filterClient->setCurrentIndex(0);
        ui->filterDateCmd->setDate(ui->filterDateCmd->minimumDate());
    }
    emit ui->filterStatus->currentIndexChanged(0);            // la pastille redevient claire
    m_listeCmd.clear();
    QTableWidget *t = ui->ordersTable;
    t->setRowCount(0);
    t->setColumnCount(int(o.colonnes.size()));
    t->setHorizontalHeaderLabels(o.colonnes);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    placerElementsCommandes();
    EntreePage::jouer(ui->ordersPanel);
}

// READ : relit la base, puis le tableau de l'onglet, les cartes, la répartition et les commandes récentes
void MainWindow::afficherCommandes()
{
    const QList<LigneListe> commandes = lignesCommandes();
    m_listeCmd = m_ongletCmd == Ventes ? lignesVentes() : m_ongletCmd == Livraisons ? lignesLivraisons(commandes) : commandes;

    // cartes du haut
    QLabel *const valeurs[] = {ui->statTotalValue, ui->valuePrep, ui->valueLiv, ui->valueDone};
    QLabel *const details[] = {ui->statTotalTrend, ui->trendPrep, ui->trendLiv, ui->trendDone};
    const Onglet &o = onglet(m_ongletCmd);
    const int total = int(m_listeCmd.size());
    for (int i = 0; i < 4; ++i) {
        const Carte &c = o.cartes[i];
        const int n = int(std::count_if(m_listeCmd.cbegin(), m_listeCmd.cend(), [&c](const LigneListe &l) {
            return c.filtre.isEmpty() || l.filtres.contains(c.filtre);
        }));
        valeurs[i]->setText(QString::number(n));
        details[i]->setText(!c.detail.isEmpty() ? c.detail
                            : total > 0 ? QString("%1 % du total").arg(qRound(100.0 * n / total)) : QStringLiteral("—"));
    }

    // répartition (commandechart.cpp) et commandes récentes : les mêmes dans les 3 onglets
    QMap<QString, int> parStatut;
    double vendu = 0;
    for (const LigneListe &l : commandes) {
        ++parStatut[l.statut];
        if (l.statut != "Annulée") vendu += l.montantHt;
    }
    if (m_ongletCmd == Ventes && Droits::admin()) details[0]->setText(dt(ttcDepuisHt(vendu)) + " DT vendus en tout");
    m_chartCmd->setData(parStatut["Livrée"], parStatut["Préparation"], parStatut["En cours"], parStatut["Annulée"]);
    ui->legend->setText(m_chartCmd->legendeHtml());
    QLabel *const recentes[] = {ui->recent0, ui->recent1, ui->recent2, ui->recent3, ui->recent4};
    for (int i = 0; i < 5; ++i) {
        const LigneListe l = commandes.value(i);
        recentes[i]->setProperty("idCommande", l.commande);
        recentes[i]->setText(l.commande.isEmpty() ? QString("Aucune commande enregistrée")
                                                  : QString("<b style=\"color:#13878A;\">%1</b>&nbsp;&nbsp;%2"
                                                            "&nbsp;&nbsp;<span style=\"color:#4B6461;\">%3</span>")
                                                        .arg(l.commande, l.client.toHtmlEscaped(), l.date.toString("dd/MM")));
        recentes[i]->setVisible(i == 0 || !l.commande.isEmpty());
    }

    // liste des clients du filtre (on garde le choix en cours)
    {
        QStringList clients;
        for (const LigneListe &l : std::as_const(m_listeCmd)) clients << l.client;
        clients.removeDuplicates();
        clients.sort();
        const QString choix = ui->filterClient->currentText();
        const QSignalBlocker bloc(ui->filterClient);
        ui->filterClient->clear();
        ui->filterClient->addItem("Tous les clients");
        ui->filterClient->addItems(clients);
        ui->filterClient->setCurrentIndex(qMax(0, ui->filterClient->findText(choix)));
    }

    QTableWidget *t = ui->ordersTable;
    const int position = t->verticalScrollBar()->value();     // la liste ne saute pas quand elle se relit
    t->setRowCount(0);
    t->setRowCount(total);
    filtrerCommandes();
    t->verticalScrollBar()->setValue(position);
    garnirListe();
    actualiserNotificationsCmd();                             // la cloche suit les changements
}

// READ (recherche) : filtre les lignes sans relire la base
void MainWindow::filtrerCommandes()
{
    QTableWidget *t = ui->ordersTable;
    const QString recherche = ui->filterSearchCmd->text().trimmed();
    const QString filtre = ui->filterStatus->currentIndex() > 0 ? ui->filterStatus->currentText() : QString();
    const QString client = ui->filterClient->currentIndex() > 0 ? ui->filterClient->currentText() : QString();
    const QDate depuis = ui->filterDateCmd->date();
    const bool parDate = depuis > ui->filterDateCmd->minimumDate();
    const bool masquer = m_ongletCmd == Commandes && m_btnMasquerTermineesCmd->isChecked();
    int visibles = 0;
    for (int r = 0; r < m_listeCmd.size(); ++r) {
        const LigneListe &l = m_listeCmd[r];
        const bool ok = (filtre.isEmpty() || l.filtres.contains(filtre)) && (client.isEmpty() || l.client == client)
                        && (!parDate || l.date >= depuis) && !(masquer && Commande::estVerrouillee(l.statut))
                        && (recherche.isEmpty() || l.recherche().contains(recherche, Qt::CaseInsensitive));
        t->setRowHidden(r, !ok);
        visibles += ok;
    }
    const Onglet &o = onglet(m_ongletCmd);
    ui->tableFooterCmd->setText(o.compte.arg(visibles).arg(m_listeCmd.size()));
    m_videCmd->setText(o.vide);
    m_videCmd->setVisible(visibles == 0);
    garnirListe();
}

// Dessine les lignes visibles qui ne le sont pas encore (les autres attendent d'être à l'écran)
void MainWindow::garnirListe()
{
    QTableWidget *t = ui->ordersTable;
    const int bas = t->viewport()->height();
    for (int r = qMax(0, t->rowAt(1)); r < m_listeCmd.size() && t->rowViewportPosition(r) < bas; ++r)
        if (!t->isRowHidden(r) && !t->cellWidget(r, 0)) garnirLigne(r);
}

void MainWindow::garnirLigne(int r)
{
    QTableWidget *t = ui->ordersTable;
    const LigneListe &l = m_listeCmd[r];
    const QString id = l.commande;
    Langue::nomPropre(l.client);                              // nom et adresse du client : jamais traduits mot à mot
    Langue::nomPropre(l.adresse);
    auto poser = [t, r, c = 0](QWidget *w) mutable {
        t->setItem(r, c, new QTableWidgetItem);
        t->setCellWidget(r, c++, w);
    };
    QWidget *numero = Gabarit::cellule(l.numero, l.sousNumero, l.statut == "Annulée" ? "#4B6461" : "#13878A", true);
    if (l.alerte) numero->findChildren<QLabel *>().last()->setStyleSheet("background:transparent;font-size:11px;color:#B4432F;");
    poser(numero);
    poser(Gabarit::cellule(l.client, m_ongletCmd == Ventes ? QString() : l.adresse.isEmpty() ? QString("adresse à compléter") : l.adresse,
                  "#16363A", true));

    if (m_ongletCmd == Commandes) {
        QWidget *statut = Gabarit::badge(l.fabrication.isEmpty() ? l.statut : QString("En fabrication"));
        if (!l.fabrication.isEmpty()) {                       // stock insuffisant : « Fabriquer » à la place du statut
            const QString manque = Fabrication::resume(Fabrication::articles(id));
            if (l.fabrication == "A") {
                delete statut;
                auto *fab = DevisUi::etapeVente("Fabriquer", "alerte", "fabriquer",
                                                QString("Stock insuffisant : il manque %1.\nCliquez pour envoyer l'ordre de "
                                                        "fabrication à l'atelier.").arg(manque));
                connect(fab, &QPushButton::clicked, this, [this, id] { fabriquerCommande(id); });
                statut = fab;
            } else {
                statut->setAttribute(Qt::WA_TransparentForMouseEvents, false);
                statut->setToolTip(QString("Ordre de fabrication OF-%1 à l'atelier : %2").arg(id, manque));
            }
        }
        poser(dansCellule(statut));
        poser(dansCellule(Gabarit::badge(l.paiement)));
        poser(dansCellule(Gabarit::badge(l.livraison.isEmpty() ? QStringLiteral("—") : l.livraison)));
        poser(Gabarit::cellule(l.livreur.isEmpty() ? QStringLiteral("—") : l.livreur, QString(), "#16363A", false));
    } else {
        poser(celluleEtapes(l.etapes, t->columnWidth(2)));
    }

    QWidget *montant = Gabarit::cellule(dt(ttcDepuisHt(l.montantHt)), "HT " + dt(l.montantHt), "#16363A", true);
    montant->setAttribute(Qt::WA_TransparentForMouseEvents, l.bulleMontant.isEmpty());
    montant->setToolTip(l.bulleMontant);
    poser(montant);
    poser(celluleActions(l));
}

// Les étapes d'une vente ou d'une livraison. Colonne étroite : les étapes faites ou à venir gardent
// seulement leur icône (le texte est dans l'info-bulle), l'étape à faire reste écrite en entier.
QWidget *MainWindow::celluleEtapes(const QList<EtapeListe> &etapes, int place)
{
    auto *w = new QWidget;
    auto *l = new QHBoxLayout(w);
    l->setContentsMargins(0, 0, 8, 0);
    l->setSpacing(6);
    l->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    QList<QPushButton *> boutons;
    int largeur = 16;
    for (const EtapeListe &e : etapes) {
        QPushButton *b = DevisUi::etapeVente(e.texte, e.etat, e.icone, e.aide);
        if (e.action) connect(b, &QPushButton::clicked, this, [this, action = e.action] { action(); afficherCommandes(); });
        else b->setCursor(Qt::ArrowCursor);
        l->addWidget(b);
        boutons << b;
        largeur += b->sizeHint().width() + l->spacing();
    }
    for (const char *etat : {"attente", "fait"})
        for (int i = int(etapes.size()) - 1; i >= 0 && largeur > place; --i) {
            if (etapes[i].etat != etat) continue;
            const int avant = boutons[i]->sizeHint().width();
            boutons[i]->setToolTip(etapes[i].texte + "\n" + etapes[i].aide);
            boutons[i]->setText(QString());
            largeur += boutons[i]->sizeHint().width() - avant;
        }
    return w;
}

// Mêmes boutons que tous les tableaux de l'appli : Voir, Modifier, (action du module), Supprimer en dernier
QWidget *MainWindow::celluleActions(const LigneListe &l)
{
    QHBoxLayout *lay = nullptr;
    QWidget *cellule = Gabarit::celluleActions(&lay);
    const QString id = l.commande;
    auto bouton = [this, lay](const QIcon &icone, const QString &aide, bool actif, std::function<void()> action) {
        auto *b = Gabarit::boutonAction(QString(), aide);
        b->setIcon(icone);
        b->setEnabled(actif);
        lay->addWidget(b);
        connect(b, &QToolButton::clicked, this, action);
    };
    bouton(QIcon(":/icons/c_eye.png"), "Voir", true, [this, l] { voirLigneListe(l); });
    // règles de gestion : une commande livrée / annulée est en lecture seule,
    // seule une commande en préparation ou annulée peut être supprimée
    if (Droits::peut("commande", Droits::Modifier)) {
        const bool verrouillee = !id.isEmpty() && Commande::estVerrouillee(l.statut);
        bouton(QIcon(":/icons/c_edit.png"),
               verrouillee ? QString("Commande %1 : lecture seule").arg(l.statut.toLower()) : QString("Modifier"), !verrouillee,
               [this, id, dv = l.devis] {
                   if (!id.isEmpty()) { ouvrirFormulaireCommande(id); return; }
                   editerDevis(dv);
                   afficherCommandes();
               });
    }
    if (m_ongletCmd == Livraisons) {
        double lat = 0, lon = 0;
        const bool surCarte = CarteGps::lirePosition(l.gps, lat, lon);
        const QUrl lien(surCarte ? CarteGps::lienItineraire(lat, lon) : CarteGps::lienRecherche(l.adresse));
        bouton(DevisUi::iconeQt("itineraire", "#0F6F74"),
               surCarte ? "Ouvrir l'itinéraire jusqu'au client (Google Maps)" : "Chercher l'adresse écrite dans Google Maps",
               surCarte || !l.adresse.isEmpty(), [lien] { QDesktopServices::openUrl(lien); });
    }
    if (!id.isEmpty()) bouton(QIcon(":/icons/e_tag_teal.png"), "Étiquette d'expédition", true, [this, id] { imprimerEtiquette(id); });
    if (m_ongletCmd == Commandes && Droits::peut("commande", Droits::Supprimer))   // réservé à l'administrateur
        bouton(QIcon(":/icons/c_trash.png"),
               Commande::peutSupprimer(l.statut) ? "Supprimer"
               : l.statut == "Livrée" ? "Une commande livrée reste dans l'historique" : "Annulez la commande avant de la supprimer",
               Commande::peutSupprimer(l.statut), [this, id] { supprimerCommande(id); });
    return cellule;
}

void MainWindow::voirLigneListe(const LigneListe &l)
{
    if (!l.commande.isEmpty()) voirCommande(l.commande);
    else if (!l.devis.isEmpty()) imprimerDevis(l.devis);
}

// Place du tableau et de la colonne de droite : la même dans les 3 onglets
void MainWindow::placerListeCmd(int W, int H)
{
    const int colD = 250, xD = W - 24 - colD, hT = H - 242 - 24;
    const bool cote = W >= LARGEUR_AVEC_COTE && !Droits::livreur();
    const int lT = (cote ? xD - 16 : W - 24) - 24;
    ui->ordersPanel->setGeometry(24, 242, lT, hT);
    QTableWidget *t = ui->ordersTable;
    t->setGeometry(12, 48, lT - 24, hT - 48 - 40);
    ui->tableFooterCmd->move(16, hT - 30);
    ui->distributionPanel->setVisible(cote);
    ui->recentPanel->setVisible(cote);
    ui->distributionPanel->move(xD, 242);
    ui->recentPanel->setGeometry(xD, 397, colD, H - 24 - 397);

    // boutons du bandeau du tableau, à droite
    const bool commandes = m_ongletCmd == Commandes;
    m_btnStatsCmd->setVisible(!cote && !Droits::livreur());   // le graphique est caché : ses statistiques restent accessibles
    m_btnCorbeilleCmd->setVisible(!Droits::livreur());
    m_btnMasquerTermineesCmd->setVisible(commandes);
    int x = lT - 12;
    for (QToolButton *b : {m_btnMasquerTermineesCmd, m_btnCorbeilleCmd, m_btnStatsCmd}) {
        if (b->isHidden()) continue;
        x -= b->width();
        b->move(x, 9);
        x -= 8;
    }

    // colonnes : numéro, client, montant et actions ont la même largeur partout, le milieu prend le reste
    const int libre = t->width() - 12 - LARGEUR_NUMERO - LARGEUR_CLIENT - LARGEUR_MONTANT - Gabarit::LARGEUR_ACTIONS;
    const int client = LARGEUR_CLIENT + qMax(0, (libre - 600) / 4), milieu = libre - (client - LARGEUR_CLIENT);
    const QList<int> largeurs = commandes ? QList<int>{LARGEUR_NUMERO, client, milieu / 4, milieu / 4, milieu / 4, milieu - milieu / 4 * 3,
                                                       LARGEUR_MONTANT, Gabarit::LARGEUR_ACTIONS}
                                          : QList<int>{LARGEUR_NUMERO, client, milieu, LARGEUR_MONTANT, Gabarit::LARGEUR_ACTIONS};
    const int avant = t->columnWidth(2);
    for (int c = 0; c < largeurs.size() && c < t->columnCount(); ++c) t->setColumnWidth(c, largeurs[c]);
    if (!commandes && avant != t->columnWidth(2) && t->rowCount() > 0) {   // les étapes se resserrent ou s'écrivent en entier
        t->setRowCount(0);
        t->setRowCount(int(m_listeCmd.size()));
        filtrerCommandes();
    }
    garnirListe();
}
