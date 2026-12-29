// =============================================================================
//  MODULE CLIENT - IMPRIMER
//  Même page que « Imprimer le catalogue » des produits, avec en plus, à gauche, les clients à choisir.
//  Deux contenus :
//    - une fiche par client : chaque client commence sur sa propre page, avec son nom en titre et toutes ses
//      informations (coordonnées, crédit, achats, à faire, articles, commandes, vente en gros) ;
//    - la liste : une ligne par client.
//  En PDF, les fiches vont dans un seul fichier ou dans un fichier par client ; en Excel, une feuille par client.
// =============================================================================
#include "clientgraphique.h"
#include "documentsections.h"
#include "identifiant.h"
#include "langue.h"
#include "mainwindow.h"
#include "parametres.h"      // ModeSombre
#include "ui_mainwindow.h"
#include <QAbstractButton>
#include <QComboBox>
#include <QGuiApplication>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

using namespace ClientUi;

namespace {
const QColor ROUGE("#B4432F"), ORANGE_FONCE("#B9561A"), VERT("#3F7A58"), PETROLE("#13878A");

QString jour(const QDate &d) { return d.isValid() ? d.toString("dd/MM/yyyy") : QString("—"); }
QString ouTiret(const QString &t) { return t.trimmed().isEmpty() ? QString("—") : t.trimmed(); }
QString nombre3(double v) { return QLocale(QLocale::French).toString(v, 'f', 3); }

// -----------------------------------------------------------------------------
//  La fiche imprimée d'un client
// -----------------------------------------------------------------------------
std::shared_ptr<DocumentSections> ficheImprimee(const SuiviClient &s, const QList<ModelePrecommande> &precommandes)
{
    const Client &c = s.client;
    const QString id = c.getId();
    QStringList sous{Identifiant::formater("CLI", id)};
    if (!c.getVille().trimmed().isEmpty()) sous << villePropre(c.getVille());
    sous << Langue::tr(c.getStatut()) << Langue::tr("Niveau " + s.fidelite.niveau);
    auto doc = std::make_shared<DocumentSections>(c.getNom(), sous.join("  ·  "),
                                                  QString("Fiche client éditée le %1").arg(jour(QDate::currentDate())));

    // ---- coordonnées ----
    QString adresse;
    double lat = 0, lon = 0;
    adresseClient(id, &adresse, &lat, &lon);
    Langue::nomPropre(c.getNom());
    Langue::nomPropre(adresse);
    Langue::nomPropre(c.getResponsable());
    doc->titreSection("Coordonnées");
    doc->cases({{"Responsable", ouTiret(c.getResponsable()), {}}, {"Téléphone", ouTiret(isoler(c.getTel())), {}},
                {"Matricule fiscal", ouTiret(matriculeFiscalClient(id)), {}}, {"Client depuis", jour(s.depuis), {}}});
    doc->cases({{"E-mail", ouTiret(c.getEmail()), {}},
                {"Adresse", ouTiret(adresse.isEmpty() ? villePropre(c.getVille()) : adresse), {}}});

    // ---- crédit et paiement ----
    const double libre = s.plafond - s.du(), retard = s.enRetard();
    doc->titreSection("Crédit et paiement");
    doc->cases({{"À payer TTC", montant3(s.du()), retard > 0 ? ROUGE : QColor()},
                {"En retard", retard > 0 ? montant3(retard) : QString("Rien"), retard > 0 ? ROUGE : VERT},
                {"Délai de paiement", Client::texteDelai(c.getDelaiPaiement()), {}}});
    doc->cases({{"Plafond de crédit", s.plafond > 0 ? montant3(s.plafond) : QString("Aucun crédit autorisé"), {}},
                {libre < 0 && s.plafond > 0 ? "Plafond dépassé de" : "Encore disponible",
                 s.plafond > 0 ? montant3(qAbs(libre)) : QString("—"), libre < 0 && s.plafond > 0 ? ROUGE : QColor()},
                {"Avoir à utiliser", s.avoir > 0 ? montant3(s.avoir) : QString("—"), s.avoir > 0 ? VERT : QColor()}});
    if (s.horsCommande > 0)
        doc->texte(QString("Dont %1 DT en dehors des commandes (dépôt-vente et autres).").arg(nombre3(s.horsCommande)));

    // ---- achats ----
    const double achats = s.achats();
    const int nb = s.nbCommandes();
    const QString prochaine = attendue(s);
    doc->titreSection("Achats");
    doc->cases({{"Achats sur 12 mois (HT)", montant3(achats), {}}, {"Commandes sur 12 mois", QString::number(nb), {}},
                {"Commande moyenne (HT)", nb > 0 ? montant3(achats / nb) : QString("—"), {}}});
    doc->cases({{"Dernière commande", jour(s.derniere()), {}},
                {"Prochaine commande", prochaine.isEmpty() ? QString("—") : prochaine,
                 prochaine.isEmpty() ? QColor() : QColor(couleurAttendue(s))},
                {"Rythme", s.rythme > 0 ? QString("tous les %1 jours").arg(s.rythme) : QString("—"), {}},
                {"Niveau", s.fidelite.remise() > 0 ? QString("%1, remise %2 %").arg(s.fidelite.niveau).arg(s.fidelite.remise())
                                                   : s.fidelite.niveau, {}}});

    // ---- à faire ----
    const QList<ActionClient> actions = s.actif() || s.du() > 0 ? s.actions() : QList<ActionClient>();
    if (!actions.isEmpty()) {
        doc->titreSection("À faire");
        QList<TableauImprimable::Ligne> lignes;
        for (const ActionClient &a : actions)
            lignes << TableauImprimable::Ligne{{a.titre, a.raison == ActionClient::Relancer ? ORANGE_FONCE : ROUGE, true},
                                               {a.pourquoi, {}, false}, {ouTiret(a.detail), {}, false},
                                               {a.rappel.isValid() ? QString("Rappeler le %1").arg(jour(a.rappel))
                                                : a.ecritLe.isValid() ? jour(a.ecritLe) : QString("Jamais"), {}, false}};
        doc->tableau({{"À faire", 18}, {"Pourquoi", 34}, {"Détail", 30}, {"Dernier contact", 18}}, lignes);
    }

    // ---- commandes : toutes, la plus récente en haut ----
    doc->titreSection(QString("Commandes (%1)").arg(s.commandes.size()));
    if (s.commandes.isEmpty()) {
        doc->texte("Aucune commande pour ce client");
    } else {
        const QHash<QString, QString> articles = Suivi::articlesParCommande(id);
        QList<TableauImprimable::Ligne> lignes;
        double total = 0;
        for (auto it = s.commandes.crbegin(); it != s.commandes.crend(); ++it) {
            const int j = it->joursRetard();
            const double ttc = ttcDepuisHt(it->ht);
            total += ttc;
            lignes << TableauImprimable::Ligne{{it->id, PETROLE, true}, {jour(it->date), {}, false},
                                               {articles.value(it->id, "—"), {}, false}, {nombre3(ttc), {}, true},
                                               {it->statut, {}, false},
                                               {j > 0 ? QString("Retard %1 jours").arg(j) : it->paiement,
                                                j > 0 ? ROUGE : it->reste > 0 ? ORANGE_FONCE : VERT, true},
                                               {it->reste > 0 ? jour(it->echeance) : QString("—"), {}, false}};
        }
        doc->tableau({{"N°", 11}, {"Date", 12}, {"Articles", 25}, {"Total TTC (DT)", 13}, {"Statut", 11}, {"Paiement", 16},
                      {"Échéance", 12}}, lignes);
        doc->texte(QString("Total des commandes : %1 DT TTC").arg(nombre3(total)), QColor("#0F6F74"));
    }

    // ---- articles achetés ----
    if (const QList<ArticleClient> preferes = Suivi::articlesPreferes(id, 100); !preferes.isEmpty()) {
        doc->titreSection("Articles achetés");
        QList<TableauImprimable::Ligne> lignes;
        for (const ArticleClient &a : preferes)
            lignes << TableauImprimable::Ligne{{a.nom, {}, true}, {QString::number(a.paquets), {}, false}, {jour(a.dernier), {}, false},
                                               {a.stock > 0 ? QString("%1 en stock").arg(a.stock) : QString("Stock épuisé"),
                                                a.stock > 0 ? QColor() : ROUGE, false}};
        doc->tableau({{"Article", 46}, {"Paquets achetés", 18, true}, {"Dernier achat", 18}, {"Stock", 18}}, lignes);
    }

    // ---- vente en gros ----
    doc->titreSection("Vente en gros");
    bool personnalisee = false;
    QStringList paliers;
    for (const PalierTarif &p : Client::grilleTarif(id, &personnalisee))
        paliers << QString("dès %1 paquets : -%2 %").arg(p.paquets).arg(QLocale(QLocale::French).toString(p.remise, 'g', 4));
    doc->cases({{personnalisee ? "Grille tarifaire de la boutique" : "Grille par défaut", ouTiret(paliers.join("\n")), {}}});
    if (const ContratSaison contrat = Client::contrat(id); contrat.existe()) {
        doc->texte(QString("Contrat de saison %1 : du %2 au %3, %4 % des paquets livrés")
                       .arg(contrat.saison, jour(contrat.debut), jour(contrat.fin)).arg(contrat.avancement()), QColor("#0F6F74"));
        QList<TableauImprimable::Ligne> lignes;
        for (const LigneContrat &l : contrat.lignes)
            lignes << TableauImprimable::Ligne{{l.nom, {}, true}, {QString::number(l.paquets), {}, false}, {QString::number(l.livres), {}, false},
                                               {QString::number(l.reste()), l.reste() > 0 ? ORANGE_FONCE : VERT, true}, {nombre3(l.prixPaquet), {}, false}};
        doc->tableau({{"Article du contrat", 40}, {"Promis", 13, true}, {"Livrés", 13, true}, {"Reste", 13, true}, {"Prix du paquet (DT)", 21}}, lignes);
    }
    QList<TableauImprimable::Ligne> reserves, deposes;
    for (const ModelePrecommande &m : precommandes)
        for (const Reservation &r : m.reservations)
            if (r.idClient == id) reserves << TableauImprimable::Ligne{{m.nom, {}, true}, {QString::number(r.paquets), {}, false}, {jour(r.date), {}, false}};
    if (!reserves.isEmpty()) doc->tableau({{"Article pré-commandé", 58}, {"Paquets réservés", 21, true}, {"Réservé le", 21}}, reserves);
    for (const LigneDepot &l : Client::depots(id))
        deposes << TableauImprimable::Ligne{{l.nom, {}, true}, {QString::number(l.paquets), {}, false}, {jour(l.date), {}, false}};
    if (!deposes.isEmpty()) doc->tableau({{"Article en dépôt-vente", 58}, {"Paquets en dépôt", 21, true}, {"Déposé le", 21}}, deposes);
    doc->fin();
    return doc;
}

// -----------------------------------------------------------------------------
//  Les fiches des clients choisis, l'une après l'autre : chacune garde son en-tête et sa numérotation
// -----------------------------------------------------------------------------
class FichesClients : public ProduitInterface::DocumentImprimable
{
public:
    void ajouter(const QString &nom, const std::shared_ptr<DocumentSections> &fiche) { m_noms << nom; m_fiches << fiche; }
    int premierePage(int fiche) const
    {
        int n = 0;
        for (int i = 0; i < fiche && i < m_fiches.size(); ++i) n += m_fiches[i]->nombrePages();
        return n;
    }
    int nombrePages() const override { return premierePage(int(m_fiches.size())); }
    QString titreDocument() const override { return m_fiches.size() == 1 ? m_noms.first() : QString("Fiches des clients"); }
    QString siVide() const override { return "Choisissez à gauche le ou les clients à imprimer."; }
    void dessinerPage(QPainter &p, int page) const override
    {
        for (const auto &f : m_fiches) {
            if (page < f->nombrePages()) { f->dessinerPage(p, page); return; }
            page -= f->nombrePages();
        }
    }
    QList<ExcelMaison::Feuille> feuillesExcel() const override       // une feuille par client
    {
        QList<ExcelMaison::Feuille> r;
        for (int i = 0; i < m_fiches.size(); ++i)
            for (ExcelMaison::Feuille f : m_fiches[i]->feuillesExcel()) { f.nom = m_noms[i]; r << f; }
        return r;
    }
    QList<Partie> parties() const override
    {
        QList<Partie> r;
        for (int i = 0; i < m_fiches.size(); ++i) r << Partie{m_noms[i], m_fiches[i]};
        return r;
    }

private:
    QStringList m_noms;                                  // « CLI-003 Gharbi Prêt-à-porter »
    QList<std::shared_ptr<DocumentSections>> m_fiches;
};

// -----------------------------------------------------------------------------
//  Une ligne de la liste « Clients à imprimer » : un clic la choisit (la pastille devient pétrole avec une coche)
// -----------------------------------------------------------------------------
class LigneChoix : public QAbstractButton
{
public:
    LigneChoix(const QString &id, const QString &nom, const QString &detail) : m_id(id), m_nom(nom), m_detail(detail)
    {
        setCheckable(true);
        setFixedHeight(46);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        setToolTip(nom + "\n" + Langue::tr("Choisir ce client, ou le retirer"));   // nom entier, même s'il est coupé
        setAccessibleName(nom);
    }
    QString id() const { return m_id; }
    bool contient(const QString &t) const { return (m_nom + " " + m_detail).contains(t, Qt::CaseInsensitive); }
    QSize sizeHint() const override { return {240, 46}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool arabe = layoutDirection() == Qt::RightToLeft;
        const QRectF r = QRectF(rect()).adjusted(1, 1.5, -1, -1.5);
        if (isChecked() || underMouse() || hasFocus()) {
            p.setPen(isChecked() || hasFocus() ? QPen(ModeSombre::bordure(QColor("#DCD2C1")), 1) : QPen(Qt::NoPen));
            p.setBrush(ModeSombre::fond(QColor("#F3EDE3")));
            p.drawRoundedRect(r, 10, 10);
        }
        const QRectF rond(arabe ? width() - 38 : 8, (height() - 30) / 2.0, 30, 30);
        p.setPen(Qt::NoPen);
        p.setBrush(isChecked() ? PETROLE : ModeSombre::fond(QColor("#E3EFEA")));
        p.drawEllipse(rond);
        QFont f = font();
        f.setPixelSize(11);
        f.setBold(true);
        if (isChecked()) {
            QPainterPath coche;
            coche.moveTo(rond.center() + QPointF(-5.5, 0.5));
            coche.lineTo(rond.center() + QPointF(-1.5, 4.5));
            coche.lineTo(rond.center() + QPointF(6, -4));
            p.setPen(QPen(Qt::white, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPath(coche);
        } else {
            p.setPen(ModeSombre::texte(QColor("#0F6F74")));
            p.setFont(f);
            p.drawText(rond, Qt::AlignCenter, initiales(m_nom));
        }
        const QRectF zone = arabe ? QRectF(8, 0, width() - 54, height()) : QRectF(46, 0, width() - 54, height());
        const Qt::Alignment cote = Qt::AlignAbsolute | (arabe ? Qt::AlignRight : Qt::AlignLeft);
        f.setPixelSize(13);
        p.setFont(f);
        p.setPen(ModeSombre::texte(QColor("#0F6F74")));
        p.drawText(QRectF(zone.x(), 6, zone.width(), 18), int(cote | Qt::AlignVCenter),
                   p.fontMetrics().elidedText(m_nom, Qt::ElideRight, int(zone.width())));
        f.setPixelSize(11);
        f.setBold(false);
        p.setFont(f);
        p.setPen(ModeSombre::texte(QColor("#4B6461")));
        p.drawText(QRectF(zone.x(), 24, zone.width(), 16), int(cote | Qt::AlignVCenter),
                   p.fontMetrics().elidedText(m_detail, Qt::ElideRight, int(zone.width())));
    }

private:
    QString m_id, m_nom, m_detail;
};
} // namespace

// « Imprimer » (page Clients) : si la liste est filtrée, les clients affichés sont déjà choisis
void MainWindow::on_quickExportCli_clicked()
{
    const QStringList affiches = idsClientsAffiches();
    imprimerClients(affiches.size() < m_suivisCli.size() ? affiches : QStringList());
}

void MainWindow::imprimerClients(const QStringList &dejaChoisis)
{
    struct Etat {
        QList<LigneChoix *> lignes;
        QHash<QString, std::shared_ptr<DocumentSections>> fiches;    // une fiche n'est préparée qu'une fois
        QList<ModelePrecommande> precommandes;
        bool precommandesLues = false;
        QString dernier;                                             // dernier client ajouté : l'aperçu y va
        std::function<void()> rafraichir;
    };
    auto etat = std::make_shared<Etat>();

    // ---- carte de gauche : les clients à choisir ----
    auto *compte = new QLabel;
    compte->setObjectName("infoCarte");
    QFrame *carte = ProduitInterface::creerCarte("Clients à imprimer", compte);
    carte->setFixedWidth(300);
    QVBoxLayout *col = ProduitInterface::corpsCarte(carte);
    auto *raccourcis = new QHBoxLayout;
    raccourcis->setSpacing(8);
    QPushButton *tous = boutonLigne("Tous"), *aucun = boutonLigne("Aucun");
    tous->setToolTip("Choisir tous les clients de cette liste");
    aucun->setToolTip("Ne garder aucun client");
    raccourcis->addWidget(tous, 1);
    raccourcis->addWidget(aucun, 1);
    col->addLayout(raccourcis);
    auto *chercher = new QLineEdit;
    chercher->setPlaceholderText("Trouver un client dans la liste");
    chercher->setClearButtonEnabled(true);
    chercher->setVisible(m_suivisCli.size() > 8);
    col->addWidget(chercher);

    auto *zone = new QScrollArea;
    zone->setWidgetResizable(true);
    zone->setFrameShape(QFrame::NoFrame);
    zone->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    zone->setStyleSheet("QScrollArea{background:transparent;border:none;}");
    barreDefilement(zone);
    auto *contenuListe = new QWidget;
    contenuListe->setObjectName("listeChoixCli");
    contenuListe->setStyleSheet("QWidget#listeChoixCli{background:transparent;}");
    auto *pile = new QVBoxLayout(contenuListe);
    pile->setContentsMargins(0, 0, 4, 0);   // la barre de défilement ne touche pas les lignes
    pile->setSpacing(2);
    QStringList ids = m_suivisCli.keys();
    std::sort(ids.begin(), ids.end(), [this](const QString &a, const QString &b) {
        return QString::localeAwareCompare(m_suivisCli[a].client.getNom(), m_suivisCli[b].client.getNom()) < 0;
    });
    for (const QString &id : std::as_const(ids)) {
        const Client &c = m_suivisCli[id].client;
        const QString ville = villePropre(c.getVille());
        auto *l = new LigneChoix(id, c.getNom(), Identifiant::formater("CLI", id) + (ville.isEmpty() ? QString() : "  ·  " + Langue::tr(ville)));
        l->setChecked(dejaChoisis.contains(id));
        pile->addWidget(l);
        etat->lignes << l;
    }
    pile->addStretch();
    zone->setWidget(contenuListe);
    zone->viewport()->setAutoFillBackground(false);
    col->addWidget(zone, 1);

    // ---- réglages : ce qu'on imprime ----
    auto *contenu = new QComboBox;
    contenu->addItem("Une fiche complète par client");
    contenu->addItem("La liste, une ligne par client");

    auto creer = [this, etat, contenu](QString *resume) -> std::shared_ptr<ProduitInterface::DocumentImprimable> {
        QStringList choisis;
        for (LigneChoix *l : std::as_const(etat->lignes))
            if (l->isChecked() && m_suivisCli.contains(l->id())) choisis << l->id();
        if (choisis.isEmpty() || contenu->currentIndex() == 0) {
            auto doc = std::make_shared<FichesClients>();
            QGuiApplication::setOverrideCursor(Qt::WaitCursor);
            for (const QString &id : std::as_const(choisis)) {
                if (!etat->precommandesLues) { etat->precommandes = Client::precommandes(); etat->precommandesLues = true; }
                auto &fiche = etat->fiches[id];
                if (!fiche) fiche = ficheImprimee(m_suivisCli[id], etat->precommandes);
                doc->ajouter(Identifiant::formater("CLI", id) + " " + m_suivisCli[id].client.getNom(), fiche);
            }
            QGuiApplication::restoreOverrideCursor();
            *resume = choisis.isEmpty() ? QString("<b>Aucun client choisi</b><br>Cliquez sur les clients dans la liste de gauche.")
                                        : QString("<b>%1 fiche(s)</b> · %2 page(s) A4<br>Chaque client commence sur sa propre page.")
                                              .arg(choisis.size()).arg(doc->nombrePages());
            return doc;
        }
        const QList<TableauImprimable::Colonne> colonnes = {{"ID", 10}, {"Boutique", 16}, {"Responsable", 14}, {"E-mail", 25},
                                                            {"Téléphone", 13}, {"Ville", 10}, {"Dernier achat", 14}, {"À payer (DT)", 13}};
        QList<TableauImprimable::Ligne> lignes;
        int actifs = 0;
        double du = 0;
        for (const QString &id : std::as_const(choisis)) {
            const SuiviClient &s = m_suivisCli[id];
            const Client &c = s.client;
            lignes << TableauImprimable::Ligne{{Identifiant::formater("CLI", id), PETROLE, true}, {c.getNom(), {}, true},
                                               {c.getResponsable(), {}, false}, {c.getEmail(), {}, false}, {c.getTel(), {}, false},
                                               {villePropre(c.getVille()), {}, false}, {jour(s.derniere()), {}, false},
                                               {s.du() > 0.0005 ? nombre3(s.du()) : QString("—"), s.enRetard() > 0 ? ROUGE : QColor(), s.du() > 0.0005}};
            if (s.actif()) ++actifs;
            du += s.du();
        }
        const int n = int(lignes.size());
        auto doc = std::make_shared<TableauImprimable>(
            "Liste des clients", "Dar el san3aa  ·  Atelier de confection — boutiques clientes",
            QString("Édité le %1   ·   %2 client(s)").arg(jour(QDate::currentDate())).arg(n), colonnes, lignes,
            QString("Résumé : %1 client(s) · %2 actif(s) · %3 inactif(s) · %4 DT à encaisser")
                .arg(n).arg(actifs).arg(n - actifs).arg(nombre3(du)));
        *resume = QString("<b>%1 client(s)</b> · %2 page(s) A4<br>Coordonnées, dernière commande et montant à payer.")
                      .arg(n).arg(doc->nombrePages());
        return doc;
    };
    auto rafraichir = ouvrirImpressionListe(ui->pageClients, "Imprimer les clients",
                                            "Choisissez les clients à gauche, puis le format : PDF, Excel, PNG ou imprimante.",
                                            QString("%1 client(s)").arg(m_suivisCli.size()),
                                            {ProduitInterface::creerChamp("Contenu", contenu)}, creer, "clients_dar_el_san3aa", carte);
    if (!rafraichir) { delete carte; return; }           // la page est déjà ouverte

    // ---- choix : l'aperçu suit après une courte pause, et montre le dernier client ajouté ----
    auto *attente = new QTimer(carte);
    attente->setSingleShot(true);
    attente->setInterval(180);
    const auto compter = [etat, compte] {
        const int n = int(std::count_if(etat->lignes.cbegin(), etat->lignes.cend(), [](LigneChoix *l) { return l->isChecked(); }));
        compte->setText(QString("%1 choisi(s)").arg(n));
    };
    compter();
    connect(attente, &QTimer::timeout, carte, [etat, rafraichir, contenu, page = QPointer<QWidget>(carte->window()), carte, this] {
        rafraichir();
        auto *apercu = carte->parentWidget()->findChild<QScrollArea *>("apercuImpression");
        if (etat->dernier.isEmpty() || contenu->currentIndex() != 0 || !apercu || !apercu->widget()) return;
        int feuille = 0;
        for (LigneChoix *l : std::as_const(etat->lignes)) {
            if (l->id() == etat->dernier) break;
            if (l->isChecked() && etat->fiches.contains(l->id())) feuille += etat->fiches[l->id()]->nombrePages();
        }
        etat->dernier.clear();
        QTimer::singleShot(0, apercu, [apercu, feuille] {
            const QList<QLabel *> feuilles = apercu->widget()->findChildren<QLabel *>("feuilleApercu");
            if (feuille < feuilles.size()) apercu->verticalScrollBar()->setValue(feuilles[feuille]->y() - 24);
        });
    });
    for (LigneChoix *l : std::as_const(etat->lignes))
        connect(l, &QAbstractButton::toggled, carte, [etat, l, attente, compter](bool choisi) {
            etat->dernier = choisi ? l->id() : QString();
            compter();
            attente->start();
        });
    const auto choisirTous = [etat](bool oui) {
        for (LigneChoix *l : std::as_const(etat->lignes))
            if (!l->isHidden()) l->setChecked(oui);
        etat->dernier.clear();                           // le haut de l'aperçu
    };
    connect(tous, &QPushButton::clicked, carte, [choisirTous] { choisirTous(true); });
    connect(aucun, &QPushButton::clicked, carte, [choisirTous] { choisirTous(false); });
    connect(chercher, &QLineEdit::textChanged, carte, [etat](const QString &t) {
        for (LigneChoix *l : std::as_const(etat->lignes)) l->setVisible(l->contient(t.trimmed()));
    });
    // le premier client choisi est visible dans la liste
    for (LigneChoix *l : std::as_const(etat->lignes))
        if (l->isChecked()) {
            QTimer::singleShot(0, zone, [zone, l] { zone->ensureWidgetVisible(l, 0, 60); });
            break;
        }
}
