// =============================================================================
//  MODULE CLIENT - SUIVI (partie graphique)
//    - onglet « À suivre » : une ligne par boutique, avec la raison la plus pressante (encaisser, plafond, relancer) ;
//    - colonne de droite de la page : un anneau et une liste courte, selon l'onglet ;
//    - e-mail à la boutique : écrit d'avance, relu et modifié avant l'envoi.
//  Les règles (rythme, échéances, textes) sont dans client/suiviclient.cpp.
// =============================================================================
#include "clientgraphique.h"
#include "droits.h"
#include "fenetres.h"
#include "gabarit.h"
#include "langue.h"
#include "mainwindow.h"
#include "identifiant.h"
#include "produitinterface.h"   // DevisUi : pictogrammes
#include "ui_mainwindow.h"
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>

using namespace ClientUi;

namespace {
enum ColonneSuivi { SuiviBoutique, SuiviRaison, SuiviPourquoi, SuiviMontant, SuiviEcrit, SuiviActions, NbSuivi };
const char *const COULEURS_PARTS[] = {"#13878A", "#E2712B", "#5AA29B", "#F4C29F"};
const char *const COULEUR_AUTRES = "#DCD2C1";
const char *const STYLE_MENU = "QMenu{background:#FFFDF8;border:1px solid #DCD2C1;padding:4px;}"
                               "QMenu::item{padding:7px 18px;border-radius:6px;color:#16363A;font-size:12px;}"
                               "QMenu::item:selected{background:#F3EDE3;color:#13878A;}"
                               "QMenu::item:disabled{color:#13878A;font-size:14px;font-weight:bold;}"
                               "QMenu::separator{height:1px;background:#EAE2D5;margin:4px 8px;}";
}

void MainWindow::initialiserSuiviClients()
{
    // onglet « À suivre » : dans le même panneau que la liste
    m_tableSuiviCli = tableau({"Boutique", "À faire", "Pourquoi", "Montant (DT)", "Dernier contact", "Actions"}, ui->clientsPanel);
    m_tableGrosCli = tableau({"Boutique", "Niveau", "Grille tarifaire", "Contrat de saison", "Pré-commandes", "Dépôt-vente", "Avoir"},
                             ui->clientsPanel);
    m_tableSuiviCli->hide();
    m_tableGrosCli->hide();
    connect(m_tableSuiviCli, &QTableWidget::cellClicked, this, [this](int ligne, int colonne) {
        QTableWidgetItem *it = m_tableSuiviCli->item(ligne, 0);
        if (it && colonne <= SuiviMontant) voirClient(it->data(Qt::UserRole).toString());
    });
    m_tableSuiviCli->setMouseTracking(true);
    connect(m_tableSuiviCli, &QTableWidget::cellEntered, this, [this](int, int colonne) {
        m_tableSuiviCli->viewport()->setCursor(colonne <= SuiviMontant ? Qt::PointingHandCursor : Qt::ArrowCursor);
    });
    // colonnes de l'onglet « Vente en gros » : chacune ouvre son métier pour la boutique
    m_tableGrosCli->setMouseTracking(true);
    m_tableGrosCli->setStyleSheet(m_tableGrosCli->styleSheet() + "QTableWidget::item:hover{background:#F3EDE3;}");
    m_tableGrosCli->viewport()->setCursor(Qt::PointingHandCursor);
    connect(m_tableGrosCli, &QTableWidget::cellClicked, this, [this](int ligne, int colonne) {
        QTableWidgetItem *it = m_tableGrosCli->item(ligne, 0);
        if (!it) return;
        const QString id = it->data(Qt::UserRole).toString();
        if (colonne == 0) { voirClient(id); return; }
        if (!Droits::exiger(this, "client", Droits::Modifier)) return;
        if (colonne <= 2) grilleTarifaireClients(id);
        else if (colonne == 3) contratSaisonClients(id);
        else if (colonne == 4) precommandesClients();
        else if (colonne == 5) depotVenteClients(id);
        else ristourneClients();
        actualiserClients();                   // crédit, dépôts, avoirs... ont pu changer
    });

    m_filtreRaisonCli->addItem("Tout ce qu'il y a à faire", -1);
    m_filtreRaisonCli->addItem("À encaisser", int(ActionClient::Encaisser));
    m_filtreRaisonCli->addItem("Plafond dépassé", int(ActionClient::Plafond));
    m_filtreRaisonCli->addItem("À relancer", int(ActionClient::Relancer));
    m_filtreGrosCli->addItem("Toutes les boutiques", 0);
    m_filtreGrosCli->addItem("Avec des conditions", 1);
    m_filtreGrosCli->addItem("À voir : contrat en retard, seuil", 2);

    // colonne de droite : un anneau, puis une liste courte
    const auto panneau = [this](QLabel **titre) {
        auto *f = new QFrame(ui->zoneClients);
        f->setProperty("class", "panel");
        *titre = new QLabel(f);
        (*titre)->setProperty("class", "panelTitle");
        return f;
    };
    m_panneauAnneauCli = panneau(&m_titreAnneauCli);
    auto *va = new QVBoxLayout(m_panneauAnneauCli);
    va->setContentsMargins(16, 12, 10, 10);
    va->setSpacing(4);
    va->addWidget(m_titreAnneauCli);
    m_anneauCli = new AnneauClients;
    va->addWidget(m_anneauCli, 1);
    m_anneauCli->clic = [this](const QString &id) { voirClient(id); };

    m_panneauDroiteCli = panneau(&m_titreDroiteCli);
    auto *vd = new QVBoxLayout(m_panneauDroiteCli);
    vd->setContentsMargins(8, 12, 8, 8);
    vd->setSpacing(4);
    m_titreDroiteCli->setContentsMargins(8, 0, 0, 0);
    vd->addWidget(m_titreDroiteCli);
    m_listeDroiteCli = new QVBoxLayout;
    m_listeDroiteCli->setSpacing(2);
    vd->addLayout(m_listeDroiteCli);
    vd->addStretch();
}

void MainWindow::placerSuiviClients(const QRect &panneau, const QRect &colonne)
{
    m_tableSuiviCli->setGeometry(panneau);
    m_tableGrosCli->setGeometry(panneau);
    const int l = panneau.width() - 14;        // 14 : la barre de défilement

    const int actions = 206;
    int larg[NbSuivi] = {0, 136, 0, 104, 124, actions};
    m_tableSuiviCli->setColumnHidden(SuiviRaison, l < 900);    // petite fenêtre : le bouton dit déjà ce qu'il faut faire
    m_tableSuiviCli->setColumnHidden(SuiviEcrit, l < 840);
    for (int c : {int(SuiviRaison), int(SuiviEcrit)})
        if (m_tableSuiviCli->isColumnHidden(c)) larg[c] = 0;
    const int reste = l - larg[SuiviRaison] - larg[SuiviMontant] - larg[SuiviEcrit] - actions;
    larg[SuiviBoutique] = qMax(150, reste * 44 / 100);
    larg[SuiviPourquoi] = qMax(170, reste - larg[SuiviBoutique]);
    for (int c = 0; c < NbSuivi; ++c)
        if (larg[c] > 0) m_tableSuiviCli->setColumnWidth(c, larg[c]);

    const int metier = qMin(150, (l - 190) / 6);
    for (int c = 1; c < 7; ++c) m_tableGrosCli->setColumnWidth(c, metier);
    m_tableGrosCli->setColumnWidth(0, l - 6 * metier);

    const bool avecAnneau = m_ongletCli != OngletGrosCli;
    const int hAnneau = avecAnneau ? 176 : 0;
    m_panneauAnneauCli->setVisible(avecAnneau);
    m_panneauAnneauCli->setGeometry(colonne.x(), colonne.y(), colonne.width(), hAnneau);
    const int y = avecAnneau ? hAnneau + 10 : 0;
    m_panneauDroiteCli->setGeometry(colonne.x(), colonne.y() + y, colonne.width(), colonne.height() - y);

    // la liste courte montre ce qui tient dans la carte, jamais une ligne coupée
    int place = m_panneauDroiteCli->height() - 46;
    for (int i = 0; i < m_listeDroiteCli->count(); ++i)
        if (QWidget *w = m_listeDroiteCli->itemAt(i)->widget()) {
            place -= qMax(w->minimumHeight(), w->sizeHint().height()) + 2;
            w->setVisible(place >= 0);
        }
}

// Après une fenêtre ouverte depuis la page ou la fiche : tout ce qui est affiché est relu
void MainWindow::rafraichirClients()
{
    actualiserClients();
    if (!m_clientFiche.isEmpty()) voirClient(m_clientFiche);
}

// « Encaisser » ou « Commander » selon la raison, puis écrire et noter un appel (tableau À suivre et fiche)
void MainWindow::boutonsAction(QHBoxLayout *lay, const ActionClient &a)
{
    const bool commandes = Droits::peut("commande", Droits::Modifier);
    if (commandes && !a.commandes.isEmpty()) {
        auto *encaisser = boutonLigne("Encaisser", !a.dejaFait());
        encaisser->setFixedWidth(102);
        encaisser->setToolTip("Noter le paiement reçu");
        connect(encaisser, &QPushButton::clicked, this, [this, a, encaisser] {
            QString id = a.commandes.first();
            if (a.commandes.size() > 1) {      // plusieurs commandes : laquelle est payée ?
                QMenu menu(encaisser);
                menu.setStyleSheet(STYLE_MENU);
                for (const CommandeSuivie &c : std::as_const(m_suivisCli[a.idClient].commandes))
                    if (a.commandes.contains(c.id)) menu.addAction(c.id + "  ·  " + montant3(c.reste))->setData(c.id);
                QAction *choix = menu.exec(encaisser->mapToGlobal(QPoint(0, encaisser->height() + 4)));
                if (!choix) return;
                id = choix->data().toString();
            }
            encaisserCommande(id);
            rafraichirClients();
        });
        lay->addWidget(encaisser);
    } else if (commandes && a.raison == ActionClient::Relancer) {
        auto *commander = boutonLigne("Commander", !a.dejaFait());
        commander->setFixedWidth(102);
        commander->setToolTip("Nouvelle commande pour ce client");
        connect(commander, &QPushButton::clicked, this, [this, id = a.idClient] { commanderPourClient(id); });
        lay->addWidget(commander);
    }
    if (!Droits::peut("client", Droits::Modifier)) return;

    auto *ecrire = Gabarit::boutonAction(QString(), "Écrire un e-mail : le message est prêt, vous le relisez avant l'envoi");
    ecrire->setIcon(DevisUi::iconeQt("mail", "#13878A"));
    connect(ecrire, &QToolButton::clicked, this, [this, a] { ecrireAuClient(a); });
    lay->addWidget(ecrire);

    // après un appel : la boutique remonte en haut de la liste le jour choisi
    auto *appel = Gabarit::boutonAction(QString(), "Noter un appel et choisir quand rappeler");
    appel->setIcon(DevisUi::iconeQt("telephone", "#13878A"));
    connect(appel, &QToolButton::clicked, this, [this, a, appel] {
        QMenu menu(appel);
        menu.setStyleSheet(STYLE_MENU);
        const QString tel = m_suivisCli[a.idClient].client.getTel().trimmed();
        QAction *numero = menu.addAction(tel.isEmpty() ? QString("Aucun numéro dans la fiche") : isoler(tel));
        numero->setEnabled(false);
        menu.addSeparator();
        const QList<QPair<QString, int>> delais = {{"Appelé, rappeler demain", 1}, {"Appelé, rappeler dans 3 jours", 3},
                                                   {"Appelé, rappeler dans 7 jours", 7}, {"Appelé, rappeler dans 15 jours", 15}};
        for (const auto &d : delais) menu.addAction(d.first)->setData(d.second);
        QAction *choix = menu.exec(appel->mapToGlobal(QPoint(0, appel->height() + 4)));
        if (!choix || choix == numero) return;
        Suivi::noterRelance(a.idClient, a.raison, QDate::currentDate().addDays(choix->data().toInt()));
        rafraichirClients();
    });
    lay->addWidget(appel);
}

// Onglet « À suivre »
void MainWindow::actualiserSuiviClients()
{
    QTableWidget *t = m_tableSuiviCli;
    const int raison = m_filtreRaisonCli->currentData().toInt();
    const QList<ActionClient> toutes = Suivi::actions(m_suivisCli);
    QList<ActionClient> lignes;
    for (const ActionClient &a : toutes)
        if ((raison < 0 || a.raison == raison || (raison == ActionClient::Plafond && a.plafondDepasse)) && chercheClient(m_suivisCli[a.idClient])) lignes << a;

    t->setUpdatesEnabled(false);
    t->setRowCount(0);
    t->setRowCount(int(lignes.size()));
    for (int r = 0; r < lignes.size(); ++r) {
        const ActionClient a = lignes[r];
        const SuiviClient &s = m_suivisCli[a.idClient];
        for (int c = 0; c < NbSuivi; ++c) t->setItem(r, c, new QTableWidgetItem);
        t->item(r, 0)->setData(Qt::UserRole, a.idClient);

        auto *b = new QWidget;
        b->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *h = new QHBoxLayout(b);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(10);
        h->addWidget(rond(s.client.getNom(), 34));
        const QString tel = s.client.getTel().trimmed();            // c'est la liste des appels : le numéro est sous le nom
        h->addWidget(cellule(s.client.getNom(), Identifiant::formater("CLI", a.idClient) + (tel.isEmpty() ? QString() : "  ·  " + tel),
                             "#0F6F74", true), 1);
        t->setCellWidget(r, SuiviBoutique, b);

        auto *cb = new QWidget;
        cb->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *hb = new QHBoxLayout(cb);
        hb->setContentsMargins(0, 0, 8, 0);
        hb->addWidget(badge(a.titre));
        hb->addStretch();
        t->setCellWidget(r, SuiviRaison, cb);

        t->setCellWidget(r, SuiviPourquoi, cellule(a.pourquoi, a.detail));
        t->setCellWidget(r, SuiviMontant, cellule(a.montant > 0 ? montantRond(a.montant) : QString("—"), QString(),
                                                  a.montant > 0 ? "#B4432F" : "#4B6461", a.montant > 0));
        t->setCellWidget(r, SuiviEcrit, cellule(a.ecritLe.isValid() ? a.ecritLe.toString("dd/MM/yyyy") : QString("Jamais"),
                                                a.rappel.isValid()    ? QString("Rappeler le %1").arg(a.rappel.toString("dd/MM"))
                                                : a.ecritLe.isValid() ? QString("E-mail envoyé") : QString(),
                                                a.dejaFait() ? "#3F7A58" : "#4B6461"));

        QHBoxLayout *lay = nullptr;
        QWidget *actions = Gabarit::celluleActions(&lay);
        boutonsAction(lay, a);
        lay->addStretch();
        t->setCellWidget(r, SuiviActions, actions);
    }
    t->setUpdatesEnabled(true);
    m_videCli->setText(toutes.isEmpty() ? "Rien à faire pour l'instant.\nTout est payé et chaque boutique commande à son rythme."
                                        : "Aucune boutique ne correspond.\nChangez les filtres ou la recherche.");
    m_videCli->setVisible(lignes.isEmpty());
    ui->tableFooterCli->setText(QString("Affichage de %1 sur %2 boutique(s) à suivre").arg(lignes.size()).arg(toutes.size()));
}

// Colonne de droite : l'anneau et la liste courte changent avec l'onglet
void MainWindow::actualiserColonneClients()
{
    vider(m_listeDroiteCli);
    if (m_ongletCli == OngletGrosCli) {
        m_titreDroiteCli->setText("Conditions de vente en gros");
        remplirMetiersClients(m_listeDroiteCli);
        return;
    }

    // une ligne : toute la ligne ouvre la fiche
    const auto ligne = [this](const QString &id, const QString &nom, const QString &texte, const QString &couleur, const QString &droite) {
        auto *b = new QPushButton;
        b->setFixedHeight(46);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip("Voir la fiche");
        b->setStyleSheet("QPushButton{background:transparent;border:1px solid transparent;border-radius:10px;}"
                         "QPushButton:hover,QPushButton:focus{background:#F3EDE3;border-color:#DCD2C1;}"
                         "QPushButton:pressed{background:#EAE2D5;}");
        auto *h = new QHBoxLayout(b);
        h->setContentsMargins(6, 0, 6, 0);
        h->setSpacing(10);
        h->addWidget(rond(nom, 30));
        h->addWidget(cellule(nom, texte, "#0F6F74", true), 1);
        auto *d = new QLabel(droite);
        d->setAttribute(Qt::WA_TransparentForMouseEvents);
        d->setStyleSheet(QString("background:transparent;font-size:12px;font-weight:bold;color:%1;").arg(couleur));
        h->addWidget(d);
        connect(b, &QPushButton::clicked, this, [this, id] { voirClient(id); });
        m_listeDroiteCli->addWidget(b);
    };
    const auto vide = [this](const QString &texte) {
        auto *l = new QLabel(texte);
        l->setWordWrap(true);
        l->setContentsMargins(8, 6, 8, 6);
        l->setStyleSheet("background:transparent;color:#4B6461;font-size:12px;");
        m_listeDroiteCli->addWidget(l);
    };

    QList<AnneauClients::Part> parts;
    if (m_ongletCli == OngletListeCli) {
        // qui achète : les 4 premières boutiques sur 12 mois, puis les autres
        QList<const SuiviClient *> parAchats;
        double total = 0;
        for (const SuiviClient &s : std::as_const(m_suivisCli))
            if (s.achats() > 0) { parAchats << &s; total += s.achats(); }
        std::sort(parAchats.begin(), parAchats.end(), [](const SuiviClient *a, const SuiviClient *b) { return a->achats() > b->achats(); });
        double autres = total;
        for (int i = 0; i < qMin<int>(4, int(parAchats.size())); ++i) {
            parts << AnneauClients::Part{parAchats[i]->client.getNom(), parAchats[i]->achats(), QColor(COULEURS_PARTS[i]), parAchats[i]->client.getId()};
            autres -= parAchats[i]->achats();
        }
        if (parAchats.size() > 4) parts << AnneauClients::Part{"Autres", autres, QColor(COULEUR_AUTRES), QString()};
        m_titreAnneauCli->setText("Achats des 12 derniers mois");
        m_anneauCli->setParts(parts, montantRond(total), "DT HT");

        // à suivre : une ligne par boutique, la raison la plus urgente
        m_titreDroiteCli->setText("À suivre en premier");
        QStringList deja;
        for (const ActionClient &a : Suivi::actions(m_suivisCli)) {
            if (deja.size() >= 8) break;
            deja << a.idClient;
            ligne(a.idClient, m_suivisCli[a.idClient].client.getNom(), a.pourquoi, a.raison == ActionClient::Relancer ? "#B9561A" : "#B4432F",
                  a.montant > 0 ? montantRond(a.montant) + " DT" : QString());
        }
        if (deja.isEmpty()) vide("Rien à faire : tout est payé et chaque boutique commande à son rythme.");
        return;
    }

    // « À suivre » : l'argent à recevoir, selon son âge
    double tranches[5] = {0, 0, 0, 0, 0};
    for (const SuiviClient &s : std::as_const(m_suivisCli)) {
        for (const CommandeSuivie &c : s.commandes) {
            const int j = c.joursRetard();
            tranches[j <= 0 ? 0 : j <= 30 ? 1 : j <= 60 ? 2 : 3] += c.reste;
        }
        tranches[4] += s.horsCommande;          // sans échéance connue : dépôt-vente clôturé, montant saisi dans la fiche
    }
    const char *const noms[] = {"Pas encore dû", "1 à 30 jours", "31 à 60 jours", "Plus de 60 jours", "Dépôt-vente et autres"};
    const char *const teintes[] = {"#13878A", "#F4C29F", "#E2712B", "#B4432F", "#DCD2C1"};
    double total = 0;
    for (int i = 0; i < 5; ++i) {
        if (i == 4 && tranches[i] < 0.5) continue;
        parts << AnneauClients::Part{noms[i], tranches[i], QColor(teintes[i]), QString()};
        total += tranches[i];
    }
    m_titreAnneauCli->setText("Argent à recevoir, par retard");
    m_anneauCli->setParts(parts, montantRond(total), "DT");

    m_titreDroiteCli->setText("Prochaines commandes attendues");
    QList<const SuiviClient *> attendues;
    for (const SuiviClient &s : std::as_const(m_suivisCli))
        if (s.actif() && s.rythme > 0 && !s.aRelancer()) attendues << &s;
    std::sort(attendues.begin(), attendues.end(), [](const SuiviClient *a, const SuiviClient *b) { return a->prochaine < b->prochaine; });
    for (int i = 0; i < qMin<int>(8, int(attendues.size())); ++i) {
        const SuiviClient &s = *attendues[i];
        ligne(s.client.getId(), s.client.getNom(), attendue(s), couleurAttendue(s), s.prochaine.toString("dd/MM"));
    }
    if (attendues.isEmpty()) vide("Il faut trois commandes d'une boutique pour connaître son rythme.");
}
