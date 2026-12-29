// =============================================================================
//  MODULE CLIENT - LA FICHE D'UNE BOUTIQUE, en page entière (même présentation que la fiche fournisseur)
//  De haut en bas : ce qu'il y a à faire, les coordonnées / l'argent / les achats, le fil des commandes,
//  ses articles préférés et ceux à lui proposer, ses commandes, ses conditions de vente en gros.
//  Les calculs sont dans client/suiviclient.cpp.
// =============================================================================
#include "animations.h"
#include "cartegps.h"
#include "clientgraphique.h"
#include "droits.h"
#include "fenetres.h"
#include "identifiant.h"
#include "langue.h"
#include "mainwindow.h"
#include "parametres.h"      // ModeSombre
#include "produitinterface.h"
#include "ui_mainwindow.h"
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QLocale>
#include <QMouseEvent>
#include <functional>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

using namespace ClientUi;

namespace {
const QString STYLE_FICHE =
    "QFrame#ficheClient{background:#FAF6EF;font-family:'DS Manrope';color:#16363A;font-size:13px;}"
    "QFrame#ficheClient QLabel{background:transparent;border:none;}"
    "QFrame#enteteFicheCli{background:#0F6F74;border:none;}"
    "QLabel#titreFicheCli{color:white;font-family:'DS Playfair';font-size:27px;font-weight:bold;}"
    "QLabel#sousTitreFicheCli{color:rgba(255,255,255,0.88);font-size:13px;}"
    "QFrame#carteFicheCli{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:16px;}"
    "QLabel#sectionFicheCli{color:#13878A;font-size:15px;font-weight:bold;}"
    "QLabel#cleFicheCli{color:#4B6461;font-size:12px;font-weight:600;}"
    "QLabel#valeurFicheCli{color:#16363A;font-size:13px;font-weight:600;}"
    "QLabel#grandFicheCli{color:#13878A;font-family:'DS Playfair';font-size:24px;font-weight:bold;}"
    "QLabel#aideFicheCli{color:#4B6461;font-size:12px;}"
    "QFrame#separateurFicheCli{background:#EAE2D5;border:none;}";

QLabel *texte(const QString &t, const char *style, bool retour = false)
{
    auto *l = new QLabel(t);
    l->setObjectName(style);
    l->setWordWrap(retour);
    return l;
}

QFrame *carte(const QString &titre, QVBoxLayout **v, QWidget *aDroite = nullptr)
{
    auto *f = new QFrame;
    f->setObjectName("carteFicheCli");
    *v = new QVBoxLayout(f);
    (*v)->setContentsMargins(20, 16, 20, 18);
    (*v)->setSpacing(10);
    auto *h = new QHBoxLayout;
    h->addWidget(texte(titre, "sectionFicheCli"));
    h->addStretch();
    if (aDroite) h->addWidget(aDroite);
    (*v)->addLayout(h);
    return f;
}

// valeur : texte simple, ou lien (mailto:, tel:, https:) cliquable
void ligne(QGridLayout *g, const QString &cle, const QString &valeur, const QString &lien = QString(), const QString &couleur = QString())
{
    const int r = g->rowCount();
    g->addWidget(texte(cle, "cleFicheCli"), r, 0, Qt::AlignTop);
    auto *v = texte(valeur.isEmpty() ? QString("—") : valeur, "valeurFicheCli", true);
    if (!lien.isEmpty() && !valeur.isEmpty()) {
        v->setText(QString("<a href=\"%1\" style=\"color:#13878A;text-decoration:none;\">%2</a>").arg(lien.toHtmlEscaped(), valeur.toHtmlEscaped()));
        v->setOpenExternalLinks(true);
    } else {
        v->setTextInteractionFlags(Qt::TextSelectableByMouse);
        if (!couleur.isEmpty()) v->setStyleSheet(QString("color:%1;").arg(couleur));
    }
    g->addWidget(aligner(v), r, 1);
    g->setColumnStretch(1, 1);
}

QGridLayout *grille(QVBoxLayout *v)
{
    auto *g = new QGridLayout;
    g->setHorizontalSpacing(14);
    g->setVerticalSpacing(9);
    v->addLayout(g);
    return g;
}

// bouton du bandeau (principal = blanc)
QPushButton *boutonEntete(const QString &t, bool principal = false)
{
    auto *b = new QPushButton(t);
    b->setCursor(Qt::PointingHandCursor);
    b->setFixedHeight(40);
    b->setStyleSheet("QPushButton{background:#FFFDF8;color:#13878A;border:1px solid #EAE2D5;border-radius:10px;font-weight:bold;"
                     "font-size:13px;padding:0 18px;}QPushButton:hover{background:#F3EDE3;border-color:#DCD2C1;}"
                     "QPushButton:pressed{background:#EAE2D5;}");
    if (!principal)                            // les autres : un simple contour, l'action principale ressort
        b->setStyleSheet("QPushButton{background:transparent;color:white;border:1px solid rgba(255,255,255,0.55);border-radius:10px;"
                         "font-weight:bold;font-size:13px;padding:0 18px;}QPushButton:hover{background:rgba(255,255,255,0.14);"
                         "border-color:white;}QPushButton:pressed{background:rgba(255,255,255,0.24);}");
    return b;
}

// Un article : photo sur le fond commun, nom, deux lignes de texte
class VignetteArticle : public QWidget
{
public:
    VignetteArticle(const ArticleClient &a, const QString &bas, const QString &bas2) : m_article(ProduitInterface::articleDetoure(a.image))
    {
        auto *v = new QVBoxLayout(this);
        v->setContentsMargins(0, PHOTO + 8, 0, 0);
        v->setSpacing(1);
        auto *nom = new TexteCoupe(a.nom);
        nom->setStyleSheet("color:#0F6F74;font-size:12px;font-weight:bold;");
        v->addWidget(aligner(nom));
        for (const QString &t : {bas, bas2}) {
            auto *l = new TexteCoupe(t);
            l->setStyleSheet("color:#4B6461;font-size:11px;");
            v->addWidget(aligner(l));
        }
        v->addStretch();
        setMinimumWidth(96);
    }
    std::function<void()> clic;                // à lui proposer : commander cet article
    void cliquable(std::function<void()> f, const QString &aide)
    {
        clic = std::move(f);
        setCursor(Qt::PointingHandCursor);
        setToolTip(aide);
        setAttribute(Qt::WA_Hover);
    }
protected:
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (clic && e->button() == Qt::LeftButton && rect().contains(e->position().toPoint())) clic();
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const QRectF r(0, 0, width(), PHOTO);
        p.setPen(Qt::NoPen);
        p.setBrush(ProduitInterface::FOND_PHOTO);
        p.drawRoundedRect(r, 12, 12);
        ProduitInterface::dessinerArticle(p, r, m_article);
        if (clic && underMouse()) {
            p.setPen(QPen(QColor("#13878A"), 1.5));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 12, 12);
        }
    }
private:
    static constexpr int PHOTO = 116;
    QImage m_article;
};
} // namespace

void MainWindow::fermerFicheClient()
{
    if (!m_ficheCli) return;
    m_ficheCli->hide();
    m_ficheCli->deleteLater();                 // un de ses boutons peut être en train d'appeler
    m_ficheCli = nullptr;
    m_clientFiche.clear();
}

void MainWindow::voirClient(const QString &id)
{
    if (!fermerMetierClients()) return;        // ouverte depuis une notification, un métier encore à l'écran
    if (!m_suivisCli.contains(id)) m_suivisCli = Suivi::charger();       // ouverte depuis une notification
    if (!m_suivisCli.contains(id)) {
        Fenetre::warning(this, "Client introuvable", QString("Le client %1 n'existe plus dans la base.").arg(Identifiant::formater("CLI", id)));
        actualiserClients();
        return;
    }
    const SuiviClient s = m_suivisCli[id];
    const Client &c = s.client;
    const bool peutModifier = Droits::peut("client", Droits::Modifier), peutCommander = Droits::peut("commande", Droits::Modifier);

    // même boutique : la fiche se met à jour sans perdre l'endroit où l'on était
    const bool memeFiche = m_ficheCli && m_clientFiche == id;
    int defilement = 0;
    if (memeFiche)
        if (auto *z = m_ficheCli->findChild<QScrollArea *>()) defilement = z->verticalScrollBar()->value();
    fermerFicheClient();
    m_clientFiche = id;
    m_ficheCli = new QFrame(ui->pageClients);
    m_ficheCli->setObjectName("ficheClient");
    m_ficheCli->setStyleSheet(STYLE_FICHE);
    auto *racine = new QVBoxLayout(m_ficheCli);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(0);
    // après une fenêtre (commande, encaissement, métier) : on relit la base, la page et la fiche se mettent à jour
    const auto rafraichir = [this] { rafraichirClients(); };

    // ---- bandeau ----
    auto *entete = new QFrame;
    entete->setObjectName("enteteFicheCli");
    entete->setFixedHeight(88);
    auto *he = new QHBoxLayout(entete);
    he->setContentsMargins(36, 14, 32, 14);
    he->setSpacing(10);
    auto *titres = new QVBoxLayout;
    titres->setSpacing(4);
    auto *titre = new TexteCoupe(c.getNom());
    titre->setObjectName("titreFicheCli");
    QStringList sous{Identifiant::formater("CLI", id)};
    if (!c.getVille().isEmpty()) sous << villePropre(c.getVille());
    sous << Langue::tr(c.getStatut()) << Langue::tr("Niveau " + s.fidelite.niveau);
    titres->addWidget(aligner(titre));
    titres->addWidget(aligner(texte(sous.join("  ·  "), "sousTitreFicheCli")));
    he->addLayout(titres, 1);
    auto *retour = boutonEntete("Retour à la liste");
    connect(retour, &QPushButton::clicked, this, [this] { fermerFicheClient(); });
    he->addWidget(retour);
    {
        auto *b = boutonEntete("Imprimer");
        b->setToolTip("Imprimer la fiche de ce client");
        connect(b, &QPushButton::clicked, this, [this, id] { imprimerClients({id}); });
        he->addWidget(b);
    }
    if (peutModifier) {
        auto *b = boutonEntete("Modifier");
        connect(b, &QPushButton::clicked, this, [this, id] { ouvrirFormulaireClient(id); });
        he->addWidget(b);
    }
    if (peutCommander) {
        auto *b = boutonEntete("Nouvelle commande", true);
        connect(b, &QPushButton::clicked, this, [this, id] { commanderPourClient(id); });
        he->addWidget(b);
    }
    racine->addWidget(entete);

    auto *zone = new QScrollArea;
    zone->setWidgetResizable(true);
    zone->setFrameShape(QFrame::NoFrame);
    zone->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    zone->setStyleSheet("QScrollArea{background:transparent;border:none;}");
    barreDefilement(zone);
    auto *contenu = new QWidget;
    contenu->setObjectName("contenuFicheCli");
    contenu->setStyleSheet("QWidget#contenuFicheCli{background:transparent;}");
    zone->setWidget(contenu);
    zone->viewport()->setAutoFillBackground(false);
    racine->addWidget(zone, 1);
    auto *page = new QVBoxLayout(contenu);
    page->setContentsMargins(36, 24, 36, 24);
    page->setSpacing(16);

    // ---- 1) ce qu'il y a à faire ----
    const QList<ActionClient> actions = s.actif() || s.du() > 0 ? s.actions() : QList<ActionClient>();
    if (!actions.isEmpty()) {
        QVBoxLayout *v;
        QFrame *f = carte("À faire", &v);
        auto *g = new QGridLayout;             // badges, phrases, montants et boutons alignés d'une ligne à l'autre
        g->setHorizontalSpacing(16);
        g->setVerticalSpacing(12);
        g->setColumnStretch(1, 1);
        for (const ActionClient &a : actions) {
            const int r = g->rowCount();
            g->addWidget(badge(a.titre), r, 0);
            g->addWidget(cellule(a.pourquoi, a.rappel.isValid()    ? QString("Rappeler le %1").arg(a.rappel.toString("dd/MM/yyyy"))
                                 : a.ecritLe.isValid() ? QString("Dernier e-mail le %1").arg(a.ecritLe.toString("dd/MM/yyyy")) : a.detail,
                                 QString(), true), r, 1);
            auto *m = texte(a.montant > 0 ? montant3(a.montant) : QString(), "valeurFicheCli");
            m->setStyleSheet("color:#B4432F;font-size:14px;font-weight:bold;");
            g->addWidget(m, r, 2, Qt::AlignVCenter | Qt::AlignTrailing);
            auto *h = new QHBoxLayout;
            h->setSpacing(8);
            boutonsAction(h, a);
            h->addStretch();
            g->addLayout(h, r, 3);
        }
        v->addLayout(g);
        page->addWidget(f);
    }

    // ---- 2) coordonnées | argent | achats ----
    auto *trois = new QHBoxLayout;
    trois->setSpacing(16);
    {
        QVBoxLayout *v;
        trois->addWidget(carte("Coordonnées", &v), 5);
        QGridLayout *g = grille(v);
        ligne(g, "Responsable", c.getResponsable());
        QString chiffres = c.getTel();
        chiffres.remove(QRegularExpression("[^0-9+]"));
        ligne(g, "Téléphone", c.getTel(), "tel:" + chiffres);
        ligne(g, "E-mail", c.getEmail(), "mailto:" + c.getEmail());
        QString adresse;
        double lat = 0, lon = 0;
        const bool position = adresseClient(id, &adresse, &lat, &lon);
        Langue::nomPropre(adresse);
        Langue::nomPropre(c.getResponsable());
        ligne(g, "Adresse", adresse.isEmpty() ? villePropre(c.getVille()) : adresse, position ? CarteGps::lienCarte(lat, lon) : QString());
        ligne(g, "Matricule fiscal", matriculeFiscalClient(id));
        ligne(g, "Client depuis", s.depuis.isValid() ? s.depuis.toString("dd/MM/yyyy") : QString());
        if (position) {
            auto *itineraire = texte(QString("<a href=\"%1\" style=\"color:#13878A;text-decoration:none;font-weight:bold;\">%2</a>")
                                         .arg(CarteGps::lienItineraire(lat, lon), Langue::tr("Itinéraire avec Google Maps")), "aideFicheCli");
            itineraire->setOpenExternalLinks(true);
            v->addWidget(itineraire);
        }
        v->addStretch();
    }
    {
        QVBoxLayout *v;
        trois->addWidget(carte("Crédit et paiement", &v), 4);
        auto *grand = texte(montant3(s.du()), "grandFicheCli");
        const double retard = s.enRetard();
        if (retard > 0) grand->setStyleSheet("color:#B4432F;");
        v->addWidget(grand);
        v->addWidget(texte(s.plafond > 0 ? QString("à payer TTC, sur un plafond de %1 DT").arg(montantRond(s.plafond))
                                         : QString("à payer TTC, sans crédit autorisé"), "aideFicheCli", true));
        if (s.plafond > 0) v->addWidget(jauge(s.pourcentCredit(), 8));
        QGridLayout *g = grille(v);
        if (s.plafond > 0) {
            const double libre = s.plafond - s.du();
            ligne(g, libre >= 0 ? "Encore disponible" : "Plafond dépassé de", montant3(qAbs(libre)), QString(), libre < 0 ? "#B4432F" : QString());
        }
        ligne(g, "En retard", retard > 0 ? montant3(retard) : QString("Rien"), QString(), retard > 0 ? "#B4432F" : "#3F7A58");
        if (s.horsCommande > 0) ligne(g, "Dépôt-vente et autres", montant3(s.horsCommande));
        ligne(g, "Délai de paiement", Client::texteDelai(c.getDelaiPaiement()));
        if (s.avoir > 0) ligne(g, "Avoir à utiliser", montant3(s.avoir), QString(), "#3F7A58");
        v->addStretch();
    }
    {
        QVBoxLayout *v;
        trois->addWidget(carte("Achats", &v), 4);
        const double total = s.achats();
        const int nb = s.nbCommandes();
        v->addWidget(texte(montant3(total), "grandFicheCli"));
        v->addWidget(texte(nb == 1 ? QString("HT sur 12 mois, en 1 commande") : QString("HT sur 12 mois, en %1 commandes").arg(nb), "aideFicheCli", true));
        QGridLayout *g = grille(v);
        ligne(g, "Commande moyenne", nb > 0 ? montant3(total / nb) : QString());
        ligne(g, "Rythme", s.rythme > 0 ? QString("tous les %1 jours").arg(s.rythme) : QString("moins de 3 commandes"));
        if (const QString x = attendue(s); !x.isEmpty()) ligne(g, "Prochaine commande", x, QString(), couleurAttendue(s));
        ligne(g, "Niveau", s.fidelite.remise() > 0 ? QString("%1, remise %2 %").arg(s.fidelite.niveau).arg(s.fidelite.remise())
                                                   : Langue::tr(s.fidelite.niveau));
        if (s.fidelite.niveau != "Or") ligne(g, "Prochain niveau", s.fidelite.prochainNiveau());
        v->addStretch();
    }
    page->addLayout(trois);

    // ---- 3) le fil des commandes ----
    {
        QVBoxLayout *v;
        // légende du fil
        auto *legende = new QWidget;
        auto *hl = new QHBoxLayout(legende);
        hl->setContentsMargins(0, 0, 0, 0);
        hl->setSpacing(18);
        for (const auto &l : {qMakePair("● Commande", "#13878A"), qMakePair("● Paiement en retard", "#B4432F"),
                              qMakePair("Contour seul : pas encore livrée", "#4B6461"), qMakePair("○ Prochaine attendue", "#B9561A")}) {
            auto *x = texte(l.first, "aideFicheCli");
            x->setStyleSheet(QString("color:%1;font-size:11px;font-weight:bold;").arg(l.second));
            hl->addWidget(x);
        }
        QFrame *f = carte("Le fil des commandes", &v, legende);
        legende->setVisible(!s.commandes.isEmpty());
        if (s.commandes.isEmpty()) {
            v->addWidget(texte("Pas encore de commande. La première apparaîtra ici.", "aideFicheCli"));
        } else {
            auto *fil = new FilCommandes(s);
            fil->clic = [this, rafraichir](const QString &cmd) {
                voirCommande(cmd);
                rafraichir();
            };
            v->addWidget(fil);
        }
        page->addWidget(f);
    }

    // ---- 4) ses articles | à lui proposer ----
    if (!s.commandes.isEmpty()) {
        auto *deux = new QHBoxLayout;
        deux->setSpacing(16);
        const auto articles = [&](const QString &nom, const QList<ArticleClient> &liste, const QString &vide, bool aProposer) {
            QVBoxLayout *v;
            QFrame *f = carte(nom, &v);
            if (liste.isEmpty()) v->addWidget(texte(vide, "aideFicheCli", true));
            auto *h = new QHBoxLayout;
            h->setSpacing(12);
            for (const ArticleClient &a : liste) {
                auto *vignette = new VignetteArticle(a, aProposer ? QString("Acheté par %1 boutique(s)").arg(a.boutiques)
                                                              : QString("%1 paquet(s) achetés").arg(a.paquets),
                                                 a.stock > 0 ? QString("%1 en stock").arg(a.stock) : QString("Stock épuisé"));
                if (peutCommander && a.stock > 0)
                    vignette->cliquable([this, id, article = a.id] {
                        QTimer::singleShot(0, this, [this, id, article] { commanderPourClient(id, article); });
                    }, "Commander cet article pour cette boutique");
                h->addWidget(vignette, 1);
            }
            const int places = qBound(2, int(liste.size()), 4);        // la carte prend la place de ses articles
            for (int i = int(liste.size()); i < places && !liste.isEmpty(); ++i) h->addStretch(1);
            v->addLayout(h);
            v->addStretch();
            deux->addWidget(f, places);
        };
        articles("Ses articles préférés", Suivi::articlesPreferes(id), "Aucun article trouvé dans ses commandes.", false);
        articles("À lui proposer", Suivi::articlesAProposer(id), "Cette boutique achète déjà tout ce que les autres commandent.", true);
        page->addLayout(deux);
    }

    // ---- 5) ses commandes | ses conditions de vente en gros ----
    auto *bas = new QHBoxLayout;
    bas->setSpacing(16);
    {
        QVBoxLayout *v;
        QFrame *f = carte(QString("Commandes (%1)").arg(s.commandes.size()), &v);
        if (s.commandes.isEmpty()) {
            v->addWidget(texte("Aucune commande pour ce client", "aideFicheCli"));
        } else {
            const QHash<QString, QString> articles = Suivi::articlesParCommande(id);
            auto *t = tableau({"N°", "Date", "Articles", "Total TTC (DT)", "Statut", "Paiement"}, f);
            t->verticalHeader()->setDefaultSectionSize(44);
            t->setRowCount(int(s.commandes.size()));
            for (int r = 0; r < s.commandes.size(); ++r) {
                const CommandeSuivie &cmd = s.commandes[s.commandes.size() - 1 - r];        // la plus récente en haut
                auto *it = new QTableWidgetItem;
                it->setData(Qt::UserRole, cmd.id);
                t->setItem(r, 0, it);
                t->setCellWidget(r, 0, cellule(cmd.id, QString(), "#13878A", true));
                t->setCellWidget(r, 1, cellule(cmd.date.toString("dd/MM/yyyy")));
                t->setCellWidget(r, 2, cellule(articles.value(cmd.id, "—")));
                t->setCellWidget(r, 3, cellule(QLocale(QLocale::French).toString(ttcDepuisHt(cmd.ht), 'f', 3), QString(), QString(), true));
                auto *b = new QWidget;
                b->setAttribute(Qt::WA_TransparentForMouseEvents);
                auto *hb = new QHBoxLayout(b);
                hb->setContentsMargins(0, 0, 6, 0);
                hb->addWidget(badge(cmd.statut));
                hb->addStretch();
                t->setCellWidget(r, 4, b);
                const int j = cmd.joursRetard();
                t->setCellWidget(r, 5, cellule(j > 0 ? QString("Retard %1 jours").arg(j) : cmd.paiement, QString(),
                                               j > 0 ? "#B4432F" : cmd.reste > 0 ? "#B9561A" : "#3F7A58", true));
            }
            const int visibles = qMin(8, t->rowCount());
            t->setFixedHeight(36 + visibles * 44 + 2);
            QHeaderView *h = t->horizontalHeader();
            const int larg[] = {90, 92, 0, 112, 118, 120};
            for (int k = 0; k < 6; ++k)
                if (k != 2) t->setColumnWidth(k, larg[k]);
            h->setSectionResizeMode(2, QHeaderView::Stretch);
            t->viewport()->setCursor(Qt::PointingHandCursor);
            t->setToolTip("Voir la commande");
            connect(t, &QTableWidget::cellClicked, this, [this, t, rafraichir](int r, int) {
                const QString cmd = t->item(r, 0)->data(Qt::UserRole).toString();
                QTimer::singleShot(0, this, [this, cmd, rafraichir] { voirCommande(cmd); rafraichir(); });
            });
            v->addWidget(t);
        }
        v->addStretch();
        bas->addWidget(f, 9);
    }
    {
        QVBoxLayout *v;
        QFrame *f = carte("Vente en gros", &v);
        const auto metier = [&](const QString &nom, const QString &etat, const QString &aide, std::function<void()> ouvrir) {
            auto *h = new QHBoxLayout;
            h->setSpacing(8);
            auto *txt = cellule(nom, etat, "#0F6F74", true);
            txt->layout()->setContentsMargins(0, 0, 0, 0);
            txt->setFixedHeight(40);
            h->addWidget(txt, 1);
            v->addLayout(h);
            if (!peutModifier) return;
            auto *b = boutonLigne("Ouvrir");
            b->setToolTip(aide);
            connect(b, &QPushButton::clicked, this, [ouvrir, rafraichir] { ouvrir(); rafraichir(); });
            h->addWidget(b);
        };
        const QStringList paliers = s.grille.split(';', Qt::SkipEmptyParts);
        metier("Grille tarifaire", paliers.isEmpty() ? QString("Grille par défaut")
                                                     : QString("dès %1 paquets : -%2 %").arg(paliers.first().section(':', 0, 0), paliers.first().section(':', 1, 1)),
               "Ouvrir la grille tarifaire", [this, id] { grilleTarifaireClients(id); });
        const ContratSaison contrat = Client::contrat(id);
        metier("Contrat de saison", contrat.existe() ? QString("%1 / %2 livrés").arg(contrat.totalLivres()).arg(contrat.totalPaquets())
                                                     : QString("Aucun contrat en cours"),
               "Ouvrir le contrat de saison", [this, id] { contratSaisonClients(id); });
        int reserves = 0;
        for (const ModelePrecommande &m : Client::precommandes())
            for (const Reservation &r : m.reservations)
                if (r.idClient == id) reserves += r.paquets;
        metier("Pré-commande", reserves > 0 ? QString("%1 paquet(s) réservés").arg(reserves) : QString("Aucune réservation"),
               "Ouvrir les pré-commandes", [this] { precommandesClients(); });
        int deposes = 0;
        for (const LigneDepot &l : Client::depots(id)) deposes += l.paquets;
        metier("Dépôt-vente", deposes > 0 ? QString("%1 paquet(s) chez elle").arg(deposes) : QString("Aucun paquet en dépôt"),
               "Ouvrir le dépôt-vente", [this, id] { depotVenteClients(id); });
        metier("Ristourne annuelle", s.avoir > 0 ? QString("Avoir de %1 DT").arg(montantCourt(s.avoir)) : QString("Pas d'avoir en attente"),
               "Ouvrir la ristourne annuelle", [this] { ristourneClients(); });
        v->addStretch();
        bas->addWidget(f, 4);
    }
    page->addLayout(bas);
    page->addStretch();

    auto *echap = new QShortcut(Qt::Key_Escape, m_ficheCli);
    echap->setContext(Qt::WidgetWithChildrenShortcut);
    connect(echap, &QShortcut::activated, this, [this] { fermerFicheClient(); });

    m_ficheCli->setGeometry(ui->pageClients->rect());
    m_ficheCli->show();
    m_ficheCli->raise();
    m_ficheCli->setFocusPolicy(Qt::StrongFocus);
    m_ficheCli->setFocus();
    if (defilement > 0)
        QTimer::singleShot(0, zone, [zone, defilement] { zone->verticalScrollBar()->setValue(defilement); });
    else if (!memeFiche)
        EntreePage::jouer(m_ficheCli);
}
