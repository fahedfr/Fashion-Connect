// =============================================================================
//  MODULE CLIENT - MÉTIERS DE LA VENTE EN GROS (partie graphique)
//  Les clients sont des boutiques. Onglet « Vente en gros » de la page Clients : une ligne par boutique
//    1. Grille tarifaire      : remise selon le niveau de la boutique et la quantité (facture pro forma)
//    2. Contrat de saison     : X paquets à prix fixé, livrés en plusieurs fois (livré / reste à livrer)
//    3. Pré-commande          : réservations d'un modèle ; au seuil, demande de production à l'Atelier
//    4. Dépôt-vente           : paquets laissés chez la boutique, facture du vendu, retour du reste au stock
//    5. Ristourne annuelle    : avoir de fin d'année, à accorder en remise sur le prochain devis
//  Chaque fenêtre a le même style que les fenêtres du module Produit (bandeau en dégradé, cartes
//  blanches, barre du bas). Toute la partie métier (requêtes Oracle) est dans la classe Client.
// =============================================================================
#include "clientgraphique.h"
#include "design.h"
#include "identifiant.h"
#include "pdfmaison.h"
#include "produitinterface.h"   // DevisUi : modèle des e-mails
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "client.h"
#include "produit.h"
#include "commande.h"
#include "fenetres.h"      // fenêtres de message communes (module Design)
#include "langue.h"   // module Langue : français / arabe
#include <QAbstractButton>
#include <QKeyEvent>
#include <QApplication>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QSettings>
#include <QSpinBox>
#include <QStyleFactory>
#include <QTableWidget>
#include <QTextDocument>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>
#include <memory>

namespace {
// ---------- Style : le même que les fenêtres du module Produit (STYLE_FORMULAIRE) ----------
const char *const STYLE_METIERS = R"(
QFrame#pageForm { background:#FAF6EF; border:none; font-family:'DS Manrope'; }
QFrame#entete { border:none; background:#0F6F74; }
QLabel#titreEntete { color:white; font-family:'DS Playfair'; font-size:24px; font-weight:bold; background:transparent; }
QLabel#sousTitreEntete { color:rgba(255,255,255,0.88); font-size:13px; background:transparent; }
QLabel#pastilleId { color:white; font-size:14px; font-weight:bold; background:transparent;
                    border:1px solid rgba(255,255,255,0.75); border-radius:20px; }
QScrollArea#defileForm, QWidget#contenuForm { background:#FAF6EF; border:none; }
QFrame#carte { background:white; border:1px solid #EAE2D5; border-radius:16px; }
QFrame#carte QLabel { background:transparent; border:none; }
QLabel#titreCarte { color:#13878A; font-size:16px; font-weight:bold; }
QLabel#infoCarte { color:#13878A; font-size:12px; font-weight:bold; }
QLabel#libelle { color:#16363A; font-size:13px; }
QLabel#valeur { color:#13878A; font-size:14px; font-weight:bold; }
QLabel#texte { color:#16363A; font-size:13px; }
QLabel#aide { color:#4B6461; font-size:12px; }
QLabel#entetesColonnes { color:#4B6461; font-size:11px; font-weight:bold; }
QLabel#totalLigne { color:#13878A; font-size:14px; font-weight:bold; }
QFrame#ligneProduit { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:14px; }
QFrame#tuile { background:white; border:1px solid #EAE2D5; border-radius:16px; }
QFrame#tuile QLabel { background:transparent; border:none; }
QLabel#titreTuile { color:#4B6461; font-size:11px; font-weight:bold; }
QLabel#valeurTuile { color:#13878A; font-family:'DS Playfair'; font-size:22px; font-weight:bold; }
QLabel#sousTuile { color:#4B6461; font-size:12px; }
QLabel#badge { color:#13878A; background:#F3EDE3; border:1px solid #EAE2D5; border-radius:10px;
    padding:2px 10px; font-size:11px; font-weight:bold; }
QFrame#carte QLabel#badge { background:#F3EDE3; border:1px solid #EAE2D5; }
QDateEdit { background:white; border:1px solid #EAE2D5; border-radius:12px; padding:0 12px; min-height:40px;
    color:#16363A; font-size:13px; }
QDateEdit:focus { border:1px solid #13878A; }
QDateEdit::drop-down { border:none; width:36px; subcontrol-origin:padding; subcontrol-position:center right; }
QDateEdit::down-arrow { image:url(:/icons/chevron_bas.png); width:13px; height:13px; }
QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox {
    background:white; border:1px solid #EAE2D5; border-radius:12px; padding:0 12px; min-height:40px;
    color:#16363A; font-size:13px; selection-background-color:#E4EFEA; selection-color:#13878A; }
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus { border:1px solid #13878A; }
QComboBox::drop-down { border:none; width:36px; subcontrol-origin:padding; subcontrol-position:center right; }
QComboBox::down-arrow { image:url(:/icons/chevron_bas.png); width:13px; height:13px; }
QComboBox QAbstractItemView { background:white; color:#16363A; border:1px solid #EAE2D5; outline:0;
                              selection-background-color:#F3EDE3; selection-color:#13878A; padding:4px; }
QSpinBox, QDoubleSpinBox { padding-right:30px; }
QSpinBox::up-button, QDoubleSpinBox::up-button { subcontrol-origin:border; subcontrol-position:top right;
    width:26px; border:none; background:transparent; margin-top:5px; margin-right:4px; }
QSpinBox::down-button, QDoubleSpinBox::down-button { subcontrol-origin:border; subcontrol-position:bottom right;
    width:26px; border:none; background:transparent; margin-bottom:5px; margin-right:4px; }
QSpinBox::up-arrow, QDoubleSpinBox::up-arrow { image:url(:/icons/chevron_haut.png); width:10px; height:10px; }
QSpinBox::down-arrow, QDoubleSpinBox::down-arrow { image:url(:/icons/chevron_bas.png); width:10px; height:10px; }
QTableWidget#tableMetier QSpinBox { min-height:34px; border-radius:10px; }
QPushButton#secondaire { background:#FAF6EF; color:#13878A; border:1px dashed #DCD2C1; border-radius:12px;
                         padding:8px 18px; font-size:13px; font-weight:bold; min-height:24px; }
QPushButton#secondaire:hover { background:#F3EDE3; }
QPushButton#lienLigne { background:transparent; border:none; color:#B4432F; font-size:12px; font-weight:bold; padding:0 6px; }
QPushButton#lienLigne:hover { text-decoration:underline; }
QPushButton#lienVert { background:transparent; border:none; color:#13878A; font-size:12px; font-weight:bold; padding:0 6px; }
QPushButton#lienVert:hover { text-decoration:underline; }
QFrame#barreBas { background:white; border:none; border-top:1px solid #EAE2D5; }
QFrame#barreBas QLabel { background:transparent; }
QLabel#libelleTotal { color:#4B6461; font-size:11px; font-weight:bold; }
QLabel#totalBas { color:#13878A; font-family:'DS Playfair'; font-size:24px; font-weight:bold; }
QPushButton#annulerBas, QPushButton#dangerBas { background:white; color:#13878A; border:1px solid #EAE2D5;
    border-radius:12px; min-height:46px; padding:0 22px; font-size:14px; font-weight:bold; }
QPushButton#annulerBas:hover { background:#F3EDE3; }
QPushButton#dangerBas { color:#B4432F; border:1px solid #F6E1DA; }
QPushButton#dangerBas:hover { background:#F6E1DA; }
QPushButton#enregistrerBas { color:white; border:none; border-radius:12px; min-height:46px; padding:0 28px;
    font-size:14px; font-weight:bold; background:#13878A; }
QPushButton#enregistrerBas:hover { background:#13878A; }
QPushButton#enregistrerBas:disabled { background:#E4EFEA; }
QTableWidget#tableMetier { background:white; border:1px solid #EAE2D5; border-radius:12px; color:#16363A;
    font-size:13px; outline:0; gridline-color:transparent; }
QTableWidget#tableMetier::item { padding-left:8px; border-bottom:1px solid #EAE2D5; }
QTableWidget#tableMetier::item:selected { background:#F3EDE3; color:#13878A; }
QTableWidget#tableMetier QHeaderView::section { background:#F3EDE3; color:#16363A; border:none; padding:0 8px;
    font-size:11px; font-weight:bold; }
QProgressBar { background:#F3EDE3; border:none; border-radius:5px; max-height:10px; min-height:10px; }
QScrollBar:vertical { background:transparent; width:10px; margin:4px; }
QScrollBar::handle:vertical { background:#E4EFEA; border-radius:4px; min-height:40px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
)";

QString mcDt(double v)
{
    return QLocale(QLocale::French).toString(v, 'f', 3) + " DT";
}

// Bandeau du haut : titre, sous-titre et pastille à droite (ex : "CLI003")
QFrame *mcEntete(const QString &titre, const QString &sousTitre, const QString &pastille)
{
    auto *entete = new QFrame;
    entete->setObjectName("entete");
    entete->setFixedHeight(96);
    auto *ligne = new QHBoxLayout(entete);
    ligne->setContentsMargins(36, 14, 28, 14);
    auto *textes = new QVBoxLayout;
    textes->setSpacing(4);
    auto *t = new QLabel(titre);
    t->setObjectName("titreEntete");
    auto *s = new QLabel(sousTitre);
    s->setObjectName("sousTitreEntete");
    s->setWordWrap(true);
    textes->addWidget(t);
    textes->addWidget(s);
    ligne->addLayout(textes, 1);
    auto *p = new QLabel(pastille);
    p->setObjectName("pastilleId");
    p->setAlignment(Qt::AlignCenter);
    p->setMinimumSize(150, 40);
    p->setContentsMargins(18, 0, 18, 0);
    p->setVisible(!pastille.isEmpty());
    ligne->addWidget(p, 0, Qt::AlignVCenter);
    return entete;
}

// Carte blanche avec son titre (et un petit élément à droite du titre)
QFrame *mcCarte(const QString &titre, QWidget *aDroite = nullptr)
{
    auto *c = new QFrame;
    c->setObjectName("carte");
    auto *col = new QVBoxLayout(c);
    col->setContentsMargins(24, 16, 24, 20);
    col->setSpacing(12);
    auto *haut = new QHBoxLayout;
    auto *t = new QLabel(titre);
    t->setObjectName("titreCarte");
    haut->addWidget(t);
    haut->addStretch();
    if (aDroite)
        haut->addWidget(aDroite);
    col->addLayout(haut);
    return c;
}

QVBoxLayout *mcCorps(QFrame *carte)
{
    return static_cast<QVBoxLayout *>(carte->layout());
}

// Champ avec son libellé au-dessus
QWidget *mcChamp(const QString &libelle, QWidget *w)
{
    auto *bloc = new QWidget;
    auto *col = new QVBoxLayout(bloc);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(6);
    auto *l = new QLabel(libelle);
    l->setObjectName("libelle");
    col->addWidget(l);
    col->addWidget(w);
    return bloc;
}

QLabel *mcTexte(const QString &texte, const char *style = "aide")
{
    auto *l = new QLabel(texte);
    l->setObjectName(style);
    l->setWordWrap(true);
    return l;
}

QPushButton *mcBouton(const QString &texte, const char *style)
{
    auto *b = new QPushButton(texte);
    b->setObjectName(style);   // "annulerBas" (blanc), "enregistrerBas" (dégradé), "dangerBas" (rouge), "secondaire"
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

// Petite case de chiffres en haut d'une fenêtre (comme les cartes de statistiques des pages)
QFrame *mcTuile(const QString &titre, QLabel *valeur, QLabel *sous)
{
    auto *f = new QFrame;
    f->setObjectName("tuile");
    auto *col = new QVBoxLayout(f);
    col->setContentsMargins(18, 12, 18, 14);
    col->setSpacing(2);
    auto *t = new QLabel(titre.toUpper());
    t->setObjectName("titreTuile");
    valeur->setObjectName("valeurTuile");
    sous->setObjectName("sousTuile");
    sous->setWordWrap(true);
    col->addWidget(t);
    col->addWidget(valeur);
    col->addWidget(sous);
    return f;
}

QProgressBar *mcBarre(int pourcent, const QString &couleur)
{
    auto *b = new QProgressBar;
    b->setRange(0, 100);
    b->setValue(qBound(0, pourcent, 100));
    b->setTextVisible(false);
    b->setStyleSheet(QString("QProgressBar::chunk{background:%1;border-radius:5px;}").arg(couleur));
    return b;
}

QLabel *mcBadge(const QString &texte, const QString &fond, const QString &couleur)
{
    auto *l = new QLabel(texte);
    l->setAlignment(Qt::AlignCenter);
    l->setStyleSheet(QString("background:%1;color:%2;border-radius:11px;padding:3px 10px;font-size:11px;font-weight:bold;")
                         .arg(fond, couleur));
    return l;
}

// Widget centré verticalement dans une cellule de tableau
QWidget *mcCellule(QWidget *w, int marge = 6)
{
    auto *c = new QWidget;
    auto *h = new QHBoxLayout(c);
    h->setContentsMargins(marge, 4, marge, 4);
    h->addWidget(w);
    return c;
}

QTableWidget *mcTable(const QStringList &entetes)
{
    auto *t = new QTableWidget(0, entetes.size());
    t->setObjectName("tableMetier");
    t->setHorizontalHeaderLabels(entetes);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(48);
    t->horizontalHeader()->setFixedHeight(34);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->horizontalHeader()->setHighlightSections(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setShowGrid(false);
    t->setFocusPolicy(Qt::NoFocus);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    return t;
}

// Hauteur du tableau selon le nombre de lignes (le défilement est celui de la fenêtre)
void mcAjusterTable(QTableWidget *t, int lignesMin = 3)
{
    const int n = qMax(lignesMin, t->rowCount());
    t->setFixedHeight(36 + n * t->verticalHeader()->defaultSectionSize() + 4);
}

QTableWidgetItem *mcItem(const QString &texte, bool gras = false, const QString &couleur = QString())
{
    auto *it = new QTableWidgetItem(texte);
    if (gras) {
        QFont f = it->font();
        f.setBold(true);
        it->setFont(f);
    }
    if (!couleur.isEmpty())
        it->setForeground(QColor(couleur));
    return it;
}

// Même rendu sur tous les PC pour les champs à flèches et les listes déroulantes (comme le module Produit)
void mcFusion(QWidget *racine)
{
    static QStyle *fusion = QStyleFactory::create("Fusion");
    if (!fusion)
        return;
    for (QWidget *w : racine->findChildren<QWidget *>())
        if (qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QComboBox *>(w))
            w->setStyle(fusion);
}

// Fenêtre complète : bandeau, zone qui défile (les cartes) et barre du bas (total + boutons)
QVBoxLayout *mcPage(QDialog &fenetre, const QSize &taille, const QString &titre, const QString &sousTitre,
                    const QString &libelleTotal, QLabel *total, const QList<QPushButton *> &boutons)
{
    fenetre.setWindowTitle(titre);
    fenetre.resize(taille);
    fenetre.setProperty("tailleVoulue", taille);   // sinon, dès la 2e ouverture, Windows la crée toute petite (voir main.cpp)
    auto *page = new QFrame;
    page->setObjectName("pageForm");
    page->setStyleSheet(STYLE_METIERS);
    auto *cadre = new QVBoxLayout(&fenetre);
    cadre->setContentsMargins(0, 0, 0, 0);
    cadre->addWidget(page);

    auto *contenu = new QWidget;
    contenu->setObjectName("contenuForm");
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(28, 20, 24, 20);
    pile->setSpacing(16);
    auto *defile = new QScrollArea;
    defile->setObjectName("defileForm");
    defile->setWidget(contenu);
    defile->setWidgetResizable(true);
    defile->setFrameShape(QFrame::NoFrame);
    defile->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *barre = new QFrame;
    barre->setObjectName("barreBas");
    auto *ligne = new QHBoxLayout(barre);
    ligne->setContentsMargins(34, 12, 28, 12);
    ligne->setSpacing(12);
    auto *col = new QVBoxLayout;
    col->setSpacing(0);
    auto *l = new QLabel(libelleTotal);
    l->setObjectName("libelleTotal");
    total->setObjectName("totalBas");
    col->addWidget(l);
    col->addWidget(total);
    ligne->addLayout(col);
    ligne->addStretch();
    for (QPushButton *b : boutons)
        ligne->addWidget(b);

    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(mcEntete(titre, sousTitre, "CLI"));
    principal->addWidget(defile, 1);
    principal->addWidget(barre);
    return pile;
}

// Les métiers s'ouvrent en page entière, à la place de la page Clients (comme « Nouvel article »).
// Depuis un autre module, la page Clients n'est pas affichée : c'est alors une fenêtre.
class SuitLaPage : public QObject
{
public:
    SuitLaPage(QDialog *fenetre, QWidget *page) : QObject(fenetre), m_fenetre(fenetre), m_page(page)
    {
        page->installEventFilter(this);
        qApp->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_page && e->type() == QEvent::Resize) m_fenetre->setGeometry(m_page->rect());
        else if (o == m_page->window() && e->type() == QEvent::Hide && !e->spontaneous()) m_fenetre->reject();   // déconnexion
        else if (e->type() == QEvent::KeyPress || e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonRelease)
            suivreSaisie(o, e);
        return false;
    }

    // saisie en cours : noter qu'il y a quelque chose à perdre (« modifie »), y compris dans les lignes ajoutées après l'ouverture
    void suivreSaisie(QObject *o, QEvent *e)
    {
        auto *w = qobject_cast<QWidget *>(o);
        if (!w || !m_fenetre->isAncestorOf(w)) return;
        const bool relache = e->type() == QEvent::MouseButtonRelease;
        if (e->type() == QEvent::KeyPress) {
            const int touche = static_cast<QKeyEvent *>(e)->key();
            const bool champ = qobject_cast<QLineEdit *>(w) || qobject_cast<QAbstractSpinBox *>(w);
            if (champ && (!static_cast<QKeyEvent *>(e)->text().trimmed().isEmpty() || touche == Qt::Key_Up || touche == Qt::Key_Down)
                && touche != Qt::Key_Escape && touche != Qt::Key_Return && touche != Qt::Key_Enter && touche != Qt::Key_Tab)
                m_fenetre->setProperty("modifie", true);
        } else if (auto *nombre = qobject_cast<QAbstractSpinBox *>(w)) {      // flèches du champ : la valeur a changé ?
            if (!relache) m_texte = nombre->text();
            else if (nombre->text() != m_texte) m_fenetre->setProperty("modifie", true);
        } else if (auto *bouton = qobject_cast<QAbstractButton *>(w); bouton && relache) {
            const QString t = bouton->text();
            if (t.contains("Retirer") || t.contains("Ajouter un ")) m_fenetre->setProperty("modifie", true);
            else if (t.startsWith("Enregistrer")) m_fenetre->setProperty("modifie", false);
        }
    }

private:
    QDialog *m_fenetre;
    QWidget *m_page;
    QString m_texte;
};

int mcOuvrir(QDialog &fenetre, QWidget *page)
{
    if (!page->isVisible()) return fenetre.exec();
    fenetre.setObjectName("metierOuvertCli");
    fenetre.setParent(page, Qt::Widget);
    fenetre.setProperty("tailleVoulue", page->size());
    fenetre.setGeometry(page->rect());
    fenetre.setAutoFillBackground(true);
    new SuitLaPage(&fenetre, page);
    fenetre.show();
    fenetre.setGeometry(page->rect());
    fenetre.raise();
    fenetre.setFocus();
    return fenetre.exec();
}

QLabel *mcPastille(QDialog &fenetre)
{
    return fenetre.findChild<QLabel *>("pastilleId");
}

// Liste déroulante des boutiques (un petit texte à droite du nom : contrat, dépôt...)
void mcRemplirBoutiques(QComboBox *combo, const QList<Client> &clients, const QString &idChoisi,
                        const std::function<QString(const Client &)> &suffixe = nullptr)
{
    combo->clear();
    for (const Client &c : clients) {
        QString texte = c.getNom() + (c.getVille().isEmpty() ? QString() : "  ·  " + c.getVille());
        const QString s = suffixe ? suffixe(c) : QString();
        if (!s.isEmpty())
            texte += "  —  " + s;
        combo->addItem(texte, c.getId());
    }
    const int i = combo->findData(idChoisi);
    combo->setCurrentIndex(i >= 0 ? i : 0);
}

void mcRemplirProduits(QComboBox *combo, const QList<Produit> &produits, bool avecStock)
{
    combo->clear();
    for (const Produit &p : produits)
        combo->addItem(QString("%1  ·  %2").arg(p.nom(), avecStock ? QString("%1 paquet(s) en stock").arg(p.stockPaquets())
                                                                     : mcDt(p.prixPaquet()) + " le paquet"),
                       p.id());
}

QSize mcTaille(const QWidget *fenetre, int l, int h)
{
    return QSize(qMin(l, fenetre->width() - 40), qMin(h, fenetre->height() - 30));
}

QSettings &mcReglages()
{
    static QSettings s("DarSan3a", "MetiersClients");
    return s;
}
} // namespace

// =============================================================================
//  ONGLET « VENTE EN GROS » : une ligne par boutique, une colonne par métier.
//  Chaque case ouvre son métier pour cette boutique (clics branchés dans suiviclientinterface.cpp).
// =============================================================================
bool MainWindow::fermerMetierClients()
{
    auto *metier = ui->pageClients->findChild<QDialog *>("metierOuvertCli", Qt::FindDirectChildrenOnly);
    if (!metier) return true;
    if (metier->property("modifie").toBool()
        && Fenetre::question(this, metier->windowTitle(), "Fermer cette page sans enregistrer ?") != QMessageBox::Yes)
        return false;
    metier->reject();
    return true;
}

// Points qui demandent une action (contrat en retard, modèle au seuil) : nombre écrit sur l'onglet
int MainWindow::alertesVenteEnGros()
{
    int aVoir = 0;
    for (const auto &c : Client::contratsEnCours())
        if (c.second.enRetard()) ++aVoir;
    for (const ModelePrecommande &m : Client::precommandes())
        if (m.seuilAtteint() && !m.demandeEnvoyee.isValid()) ++aVoir;
    return aVoir;
}

void MainWindow::actualiserVenteEnGrosClients()
{
    QHash<QString, ContratSaison> contrats;
    for (const auto &c : Client::contratsEnCours()) contrats[c.first.getId()] = c.second;
    QSet<QString> auSeuil;                                           // un modèle réservé a atteint son seuil : production à lancer
    QHash<QString, QPair<int, int>> reservations;                    // paquets, modèles
    for (const ModelePrecommande &m : Client::precommandes())
        for (const Reservation &r : m.reservations) {
            reservations[r.idClient].first += r.paquets;
            ++reservations[r.idClient].second;
            if (m.seuilAtteint() && !m.demandeEnvoyee.isValid()) auSeuil << r.idClient;
        }
    QHash<QString, QPair<int, QDate>> depots;                        // paquets, premier dépôt
    for (const auto &d : Client::boutiquesEnDepot())
        for (const LigneDepot &l : d.second) {
            auto &x = depots[d.first.getId()];
            x.first += l.paquets;
            if (!x.second.isValid() || l.date < x.second) x.second = l.date;
        }

    QList<const SuiviClient *> lignes;
    for (const SuiviClient &s : std::as_const(m_suivisCli))
        if (chercheClient(s)) lignes << &s;
    const auto convenu = [&](const SuiviClient *s) {
        const QString id = s->client.getId();
        return !s->grille.isEmpty() || s->avoir > 0 || contrats.contains(id) || reservations.contains(id) || depots.contains(id);
    };
    const auto aVoir = [&](const SuiviClient *s) {
        const auto c = contrats.constFind(s->client.getId());
        return auSeuil.contains(s->client.getId()) || (c != contrats.cend() && c->enRetard());
    };
    const int filtre = m_filtreGrosCli->currentData().toInt();
    lignes.removeIf([&](const SuiviClient *s) { return (filtre == 1 && !convenu(s)) || (filtre == 2 && !aVoir(s)); });
    // les boutiques qui ont déjà une condition particulière d'abord
    std::sort(lignes.begin(), lignes.end(), [&](const SuiviClient *a, const SuiviClient *b) {
        if (convenu(a) != convenu(b)) return convenu(a);
        return QString::localeAwareCompare(a->client.getNom(), b->client.getNom()) < 0;
    });

    QTableWidget *t = m_tableGrosCli;
    t->setUpdatesEnabled(false);
    t->setRowCount(0);
    t->setRowCount(int(lignes.size()));
    for (int r = 0; r < lignes.size(); ++r) {
        const SuiviClient &s = *lignes[r];
        const QString id = s.client.getId();
        // un clic sur la case ouvre le métier : l'infobulle le dit
        const auto poser = [&](int colonne, const QString &haut, const QString &bas, const QString &couleur, const QString &aide) {
            auto *it = new QTableWidgetItem;
            it->setToolTip(aide);
            t->setItem(r, colonne, it);
            t->setCellWidget(r, colonne, ClientUi::cellule(haut, bas, couleur, haut != "—"));
        };
        auto *boutique = new QWidget;
        boutique->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *h = new QHBoxLayout(boutique);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(10);
        h->addWidget(ClientUi::rond(s.client.getNom(), 34, s.actif()));
        h->addWidget(ClientUi::cellule(s.client.getNom(), Identifiant::formater("CLI", id) + "  ·  " + ClientUi::villePropre(s.client.getVille()), "#0F6F74", true), 1);
        auto *it = new QTableWidgetItem;
        it->setData(Qt::UserRole, id);
        it->setToolTip("Voir la fiche");
        t->setItem(r, 0, it);
        t->setCellWidget(r, 0, boutique);

        poser(1, s.fidelite.niveau, s.fidelite.remise() > 0 ? QString("remise %1 %").arg(s.fidelite.remise()) : QString("sans remise"),
              "#0F6F74", "Niveau : " + s.fidelite.prochainNiveau());

        const QStringList paliers = s.grille.split(';', Qt::SkipEmptyParts);
        poser(2, paliers.isEmpty() ? QString("Par défaut") : QString("Sa grille"),
              paliers.isEmpty() ? QString()
                                : QString("dès %1 paquets : -%2 %").arg(paliers.first().section(':', 0, 0), paliers.first().section(':', 1, 1)),
              paliers.isEmpty() ? "#4B6461" : "#0F6F74", "Ouvrir la grille tarifaire");

        const ContratSaison contrat = contrats.value(id);
        const bool retard = contrat.existe() && contrat.enRetard();
        poser(3, contrat.existe() ? contrat.saison : QString("—"),
              contrat.existe() ? QString("%1 / %2 livrés").arg(contrat.totalLivres()).arg(contrat.totalPaquets()) + (retard ? " · en retard" : "")
                               : QString(),
              retard ? "#B9561A" : "#0F6F74", contrat.existe() ? "Ouvrir le contrat de saison" : "Créer un contrat de saison");

        const auto reserve = reservations.value(id);
        poser(4, reserve.first > 0 ? QString("%1 paquet(s)").arg(reserve.first) : QString("—"),
              reserve.first > 0 ? auSeuil.contains(id) ? QString("seuil atteint") : QString("%1 modèle(s)").arg(reserve.second) : QString(),
              auSeuil.contains(id) ? "#B9561A" : "#0F6F74",
              reserve.first > 0 ? "Ouvrir les pré-commandes" : "Réserver un modèle");

        const auto depot = depots.value(id);
        poser(5, depot.first > 0 ? QString("%1 paquet(s)").arg(depot.first) : QString("—"),
              depot.first > 0 && depot.second.isValid() ? QString("depuis le %1").arg(depot.second.toString("dd/MM")) : QString(), "#0F6F74",
              depot.first > 0 ? "Ouvrir le dépôt-vente" : "Déposer des paquets");

        poser(6, s.avoir > 0 ? ClientUi::montantCourt(s.avoir) + " DT" : QString("—"), s.avoir > 0 ? QString("à utiliser") : QString(),
              "#3F7A58", "Ouvrir la ristourne annuelle");
    }
    t->setUpdatesEnabled(true);
    m_videCli->setText(m_suivisCli.isEmpty() ? "Aucune boutique pour l'instant.\nAjoutez la première avec « Nouveau client »."
                                             : "Aucune boutique ne correspond.\nChangez les filtres ou la recherche.");
    m_videCli->setVisible(lignes.isEmpty());
    ui->tableFooterCli->setText(QString("Affichage de %1 sur %2 client(s)").arg(lignes.size()).arg(m_totalClients));
}

// Colonne de droite de l'onglet : les 5 métiers, avec leur chiffre clé
void MainWindow::remplirMetiersClients(QVBoxLayout *liste)
{
    int grilles = 0;
    double avoirs = 0;
    for (const SuiviClient &s : std::as_const(m_suivisCli)) {
        if (!s.grille.isEmpty()) ++grilles;
        avoirs += s.avoir;
    }
    const auto contrats = Client::contratsEnCours();
    int retards = 0;
    for (const auto &c : contrats)
        if (c.second.enRetard()) ++retards;
    const auto modeles = Client::precommandes();
    int reserves = 0, seuils = 0;
    for (const ModelePrecommande &m : modeles) {
        reserves += m.total;
        if (m.seuilAtteint() && !m.demandeEnvoyee.isValid()) ++seuils;
    }
    const auto depots = Client::boutiquesEnDepot();
    int paquetsDepot = 0;
    for (const auto &d : depots)
        for (const LigneDepot &l : d.second) paquetsDepot += l.paquets;

    // une ligne par métier : couleur du métier, titre, résumé et chiffre clé dans une pastille
    struct Ligne {
        const char *icone;
        QString couleur, fond;       // couleur du métier et sa teinte claire
        QString titre, resume, chiffre;
        bool alerte;                 // quelque chose demande une action (pastille orange)
        std::function<void()> action;
    };
    const QList<Ligne> lignes = {
        {":/icons/e_tag_teal.png", "#13878A", "#E4EFEA", "Grille tarifaire",
         grilles > 0 ? QString("Boutiques avec leur grille") : QString("Remise selon niveau et quantité"),
         QString::number(grilles), false, [this] { grilleTarifaireClients(); }},
        {":/icons/e_clock_teal.png", "#1DA19F", "#E4EFEA", "Contrat de saison",
         contrats.isEmpty() ? QString("Aucun contrat en cours")
                            : (retards > 0 ? QString("%1 en retard de livraison").arg(retards)
                                           : QString("Contrats dans les temps")),
         QString::number(contrats.size()), retards > 0, [this] { contratSaisonClients(); }},
        {":/icons/e_box_teal.png", "#1DA19F", "#E4EFEA", "Pré-commande",
         modeles.isEmpty() ? QString("Aucune réservation")
                           : (seuils > 0 ? QString("%1 modèle(s) au seuil").arg(seuils)
                                         : QString("Paquets réservés · %1 modèle(s)").arg(modeles.size())),
         QString::number(reserves), seuils > 0, [this] { precommandesClients(); }},
        {":/icons/bag_teal.png", "#E2712B", "#FBEADB", "Dépôt-vente",
         depots.isEmpty() ? QString("Aucun paquet en dépôt")
                          : QString("Paquets chez %1 boutique(s)").arg(depots.size()),
         QString::number(paquetsDepot), false, [this] { depotVenteClients(); }},
        {":/icons/c_gift.png", "#13878A", "#E2EEE4", "Ristourne annuelle",
         avoirs > 0 ? QString("Avoirs à utiliser (DT)") : QString("Avoir de fin d'année"),
         QLocale(QLocale::French).toString(qRound(avoirs)), false, [this] { ristourneClients(); }}};

    const qreal dpr = devicePixelRatioF();
    for (const Ligne &l : lignes) {
        // une ligne par métier : toute la ligne est cliquable
        auto *b = new QPushButton;
        b->setFixedHeight(62);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(l.titre + " : " + l.resume);
        b->setStyleSheet(QString("QPushButton{background:transparent;border:none;border-radius:12px;}"
                                 "QPushButton:hover,QPushButton:focus{background:#F3EDE3;}QPushButton:pressed{background:#EAE2D5;}"));
        auto *h = new QHBoxLayout(b);
        h->setContentsMargins(8, 8, 8, 8);
        h->setSpacing(10);

        // icône teintée dans la couleur du métier, sur un carré arrondi de la teinte claire
        QPixmap source = QPixmap(l.icone).scaled(QSize(20, 20) * dpr, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        QPixmap teinte(source.size());
        teinte.fill(Qt::transparent);
        {
            QPainter p(&teinte);
            p.drawPixmap(0, 0, source);
            p.setCompositionMode(QPainter::CompositionMode_SourceIn);
            p.fillRect(teinte.rect(), QColor(l.couleur));
        }
        teinte.setDevicePixelRatio(dpr);
        auto *icone = new QLabel;
        icone->setFixedSize(40, 40);
        icone->setAlignment(Qt::AlignCenter);
        icone->setPixmap(teinte);
        icone->setStyleSheet(QString("background:%1;border-radius:12px;").arg(l.fond));

        auto *textes = new QVBoxLayout;
        textes->setSpacing(2);
        auto *titre = new QLabel(l.titre);
        titre->setStyleSheet("font-weight:bold;font-size:13px;color:#0E4A4E;background:transparent;");
        auto *resume = new QLabel(l.resume);
        resume->setWordWrap(true);
        resume->setStyleSheet(QString("font-size:11px;color:%1;background:transparent;")
                                  .arg(l.alerte ? "#C2560F" : "#4B6461"));
        textes->addStretch();
        textes->addWidget(titre);
        textes->addWidget(resume);
        textes->addStretch();

        // chiffre clé : montré seulement quand il y a quelque chose à voir
        auto *chiffre = new QLabel(l.chiffre);
        chiffre->setAlignment(Qt::AlignCenter);
        chiffre->setMinimumWidth(28);
        chiffre->setFixedHeight(24);
        chiffre->setStyleSheet(QString("background:%1;color:%2;border-radius:12px;padding:0 8px;"
                                       "font-size:12px;font-weight:bold;")
                                   .arg(l.alerte ? "#FBEADB" : l.fond, l.alerte ? "#C2560F" : l.couleur));
        for (QLabel *lab : {icone, titre, resume, chiffre})
            lab->setAttribute(Qt::WA_TransparentForMouseEvents);
        h->addWidget(icone);
        h->addLayout(textes, 1);
        h->addWidget(chiffre, 0, Qt::AlignVCenter);
        chiffre->setVisible(l.chiffre != "0");
        const auto action = l.action;
        connect(b, &QPushButton::clicked, this, [this, action] {
            action();
            actualiserClients();             // crédit, dépôts, avoirs... ont pu changer
        });
        liste->addWidget(b);
    }
}

// =============================================================================
//  MÉTIER 1 : GRILLE TARIFAIRE PAR BOUTIQUE
//  Paliers de quantité de la boutique (« dès 20 paquets -5 % ») + remise de son niveau de fidélité.
//  Le simulateur montre le prix du paquet ; la remise s'applique toute seule dans la facture pro forma
//  (page Produits › détail d'un article › Imprimer la facture pro forma › choix de la boutique).
// =============================================================================
void MainWindow::grilleTarifaireClients(const QString &idClient)
{
    const QList<Client> clients = Client::tous();
    if (clients.isEmpty()) {
        Fenetre::information(this, "Grille tarifaire", "Ajoutez d'abord une boutique.");
        return;
    }
    const QList<Produit> produits = Produit::lister();

    QDialog fenetre(this);
    QDialog *const dlg = &fenetre;          // pour les lambdas (copie du pointeur)
    auto *totalBas = new QLabel("0 %");
    auto *btnFermer = mcBouton("Fermer", "annulerBas");
    auto *btnDefaut = mcBouton("Revenir à la grille par défaut", "annulerBas");
    auto *btnEnregistrer = mcBouton("Enregistrer la grille", "enregistrerBas");
    QVBoxLayout *pile = mcPage(fenetre, mcTaille(this, 1060, 820), "Grille tarifaire",
                               "Le prix du paquet baisse selon le niveau de la boutique et la quantité commandée.",
                               "REMISE DU SIMULATEUR", totalBas, {btnFermer, btnDefaut, btnEnregistrer});
    QLabel *pastille = mcPastille(fenetre);

    // ---------- Carte boutique ----------
    auto *badgeGrille = new QLabel;
    badgeGrille->setObjectName("badge");
    auto *carteBoutique = mcCarte("Boutique", badgeGrille);
    auto *combo = new QComboBox;
    mcRemplirBoutiques(combo, clients, idClient, [](const Client &c) {
        bool perso = false;
        Client::grilleTarif(c.getId(), &perso);
        return perso ? QString("grille personnalisée") : QString();
    });
    auto *niveau = new QLabel;
    niveau->setObjectName("valeur");
    auto *grilleBoutique = new QGridLayout;
    grilleBoutique->setHorizontalSpacing(16);
    grilleBoutique->addWidget(mcChamp("Boutique", combo), 0, 0);
    grilleBoutique->addWidget(mcChamp("Niveau de fidélité (module Commandes)", niveau), 0, 1);
    grilleBoutique->setColumnStretch(0, 3);
    grilleBoutique->setColumnStretch(1, 2);
    mcCorps(carteBoutique)->addLayout(grilleBoutique);
    pile->addWidget(carteBoutique);

    // ---------- Carte paliers ----------
    auto *cartePaliers = mcCarte("Paliers de quantité");
    mcCorps(cartePaliers)->addWidget(mcTexte(
        "Dès ce nombre de paquets dans une commande, le prix du paquet baisse de ce pourcentage. "
        "Le palier le plus haut atteint s'applique, en plus de la remise du niveau de fidélité."));
    auto *entetes = new QHBoxLayout;
    entetes->setContentsMargins(14, 0, 14, 0);
    entetes->setSpacing(16);
    for (const auto &e : QList<QPair<QString, int>>{{"À PARTIR DE", 1}, {"REMISE SUR LE PAQUET", 1}, {"", 0}}) {
        auto *l = new QLabel(e.first);
        l->setObjectName("entetesColonnes");
        if (e.second == 0) l->setFixedWidth(80);
        entetes->addWidget(l, e.second);
    }
    mcCorps(cartePaliers)->addLayout(entetes);
    auto *lyLignes = new QVBoxLayout;
    lyLignes->setSpacing(8);
    mcCorps(cartePaliers)->addLayout(lyLignes);
    auto *btnAjouter = mcBouton("+  Ajouter un palier", "secondaire");
    mcCorps(cartePaliers)->addWidget(btnAjouter, 0, Qt::AlignLeft);
    pile->addWidget(cartePaliers);

    // ---------- Carte simulateur ----------
    auto *carteSimu = mcCarte("Simulateur de prix");
    auto *comboProduit = new QComboBox;
    mcRemplirProduits(comboProduit, produits, false);
    auto *paquetsSimu = new QSpinBox;
    paquetsSimu->setRange(1, 9999);
    paquetsSimu->setValue(50);
    paquetsSimu->setSuffix(" paquet(s)");
    auto *grilleSimu = new QGridLayout;
    grilleSimu->setHorizontalSpacing(16);
    grilleSimu->setVerticalSpacing(12);
    grilleSimu->addWidget(mcChamp("Article", comboProduit), 0, 0, 1, 2);
    grilleSimu->addWidget(mcChamp("Quantité commandée", paquetsSimu), 0, 2);
    auto *prixNormal = new QLabel, *remise = new QLabel, *prixRemise = new QLabel, *totalSimu = new QLabel;
    for (QLabel *l : {prixNormal, remise, prixRemise, totalSimu})
        l->setObjectName("valeur");
    grilleSimu->addWidget(mcChamp("Prix normal du paquet", prixNormal), 1, 0);
    grilleSimu->addWidget(mcChamp("Remise de la boutique", remise), 1, 1);
    grilleSimu->addWidget(mcChamp("Prix du paquet pour elle", prixRemise), 1, 2);
    grilleSimu->addWidget(mcChamp("Total HT de la commande", totalSimu), 2, 0, 1, 3);
    for (int c = 0; c < 3; ++c) grilleSimu->setColumnStretch(c, 1);
    mcCorps(carteSimu)->addLayout(grilleSimu);
    mcCorps(carteSimu)->addWidget(mcTexte("Cette remise est appliquée toute seule dans la facture pro forma "
                                          "(page Produits › détail d'un article › Imprimer la facture pro forma)."));
    pile->addWidget(carteSimu);
    pile->addStretch();

    // ---------- Lignes de paliers (ajout / retrait) ----------
    struct LignePalier { QWidget *ligne; QSpinBox *paquets; QDoubleSpinBox *remise; };
    auto lignes = std::make_shared<QList<LignePalier>>();
    auto recalculer = std::make_shared<std::function<void()>>();
    auto fidelite = std::make_shared<FideliteClient>();

    auto ajouterLigne = [=](int paquets, double pct) {
        auto *ligne = new QFrame;
        ligne->setObjectName("ligneProduit");
        auto *h = new QHBoxLayout(ligne);
        h->setContentsMargins(14, 8, 14, 8);
        h->setSpacing(16);
        auto *sp = new QSpinBox;
        sp->setRange(1, 9999);
        sp->setValue(paquets);
        sp->setPrefix("dès ");
        sp->setSuffix(" paquets");
        auto *ds = new QDoubleSpinBox;
        ds->setRange(0.5, 50);
        ds->setDecimals(1);
        ds->setSingleStep(0.5);
        ds->setValue(pct);
        ds->setPrefix("- ");
        ds->setSuffix(" %");
        auto *retirer = new QPushButton("Retirer");
        retirer->setObjectName("lienLigne");
        retirer->setCursor(Qt::PointingHandCursor);
        retirer->setFixedWidth(80);
        h->addWidget(sp, 1);
        h->addWidget(ds, 1);
        h->addWidget(retirer);
        lyLignes->addWidget(ligne);
        lignes->append({ligne, sp, ds});
        mcFusion(ligne);
        connect(sp, &QSpinBox::valueChanged, dlg, [=](int) { (*recalculer)(); });
        connect(ds, &QDoubleSpinBox::valueChanged, dlg, [=](double) { (*recalculer)(); });
        connect(retirer, &QPushButton::clicked, dlg, [=] {
            for (int i = 0; i < lignes->size(); ++i)
                if ((*lignes)[i].ligne == ligne) lignes->removeAt(i);
            ligne->deleteLater();
            (*recalculer)();
        });
    };
    auto paliersSaisis = [=]() {
        QList<PalierTarif> l;
        for (const LignePalier &lp : *lignes)
            l.append({lp.paquets->value(), lp.remise->value()});
        std::sort(l.begin(), l.end(), [](const PalierTarif &a, const PalierTarif &b) { return a.paquets < b.paquets; });
        return l;
    };
    *recalculer = [=]() {
        double palier = 0;
        int seuil = 0;
        for (const PalierTarif &p : paliersSaisis())
            if (paquetsSimu->value() >= p.paquets) { palier = p.remise; seuil = p.paquets; }
        const double pct = fidelite->remiseNiveau + palier;
        double prix = 0;
        for (const Produit &p : produits)
            if (p.id() == comboProduit->currentData().toInt()) prix = p.prixPaquet();
        const double prixR = prix * (100.0 - pct) / 100.0;
        prixNormal->setText(mcDt(prix));
        QStringList detail;
        if (fidelite->remiseNiveau > 0) detail << QString("niveau %1 %").arg(QString::number(fidelite->remiseNiveau));
        if (palier > 0) detail << QString("dès %1 paquets %2 %").arg(seuil).arg(QString::number(palier));
        remise->setText(QString("- %1 %").arg(QString::number(pct)) +
                        (detail.isEmpty() ? QString() : "  (" + detail.join(" + ") + ")"));
        prixRemise->setText(mcDt(prixR));
        totalSimu->setText(QString("%1 × %2 = %3").arg(paquetsSimu->value()).arg(mcDt(prixR), mcDt(prixR * paquetsSimu->value())));
        totalBas->setText(QString("- %1 %").arg(QString::number(pct)));
    };
    auto charger = [=]() {
        const QString id = combo->currentData().toString();
        for (const LignePalier &lp : *lignes) lp.ligne->deleteLater();
        lignes->clear();
        bool perso = false;
        for (const PalierTarif &p : Client::grilleTarif(id, &perso))
            ajouterLigne(p.paquets, p.remise);
        *fidelite = Commande::fideliteClient(id);
        niveau->setText(QString("%1  ·  - %2 %").arg(fidelite->niveau, QString::number(fidelite->remiseNiveau)));
        badgeGrille->setText(perso ? "Grille personnalisée" : "Grille par défaut");
        pastille->setText(Identifiant::formater("CLI", id));
        (*recalculer)();
    };

    connect(combo, &QComboBox::currentIndexChanged, dlg, [=](int) { charger(); });
    connect(comboProduit, &QComboBox::currentIndexChanged, dlg, [=](int) { (*recalculer)(); });
    connect(paquetsSimu, &QSpinBox::valueChanged, dlg, [=](int) { (*recalculer)(); });
    connect(btnAjouter, &QPushButton::clicked, dlg, [=] {
        const QList<PalierTarif> l = paliersSaisis();
        ajouterLigne(l.isEmpty() ? 20 : l.last().paquets + 30, l.isEmpty() ? 5.0 : qMin(50.0, l.last().remise + 5));
        (*recalculer)();
    });
    connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::reject);
    connect(btnDefaut, &QPushButton::clicked, dlg, [=] {
        if (Fenetre::question(dlg, "Grille tarifaire",
                                  "Remettre la grille par défaut (dès 20 paquets -5 %, dès 50 paquets -10 %) ?")
            != QMessageBox::Yes)
            return;
        Client::enregistrerGrille(combo->currentData().toString(), {});
        charger();
    });
    connect(btnEnregistrer, &QPushButton::clicked, dlg, [=] {
        const QList<PalierTarif> l = paliersSaisis();
        if (l.isEmpty()) {
            Fenetre::warning(dlg, "Grille tarifaire", "Ajoutez au moins un palier.");
            return;
        }
        for (int i = 1; i < l.size(); ++i) {
            if (l[i].paquets == l[i - 1].paquets) {
                Fenetre::warning(dlg, "Grille tarifaire",
                                     QString("Deux paliers commencent à %1 paquets.").arg(l[i].paquets));
                return;
            }
            if (l[i].remise <= l[i - 1].remise) {
                Fenetre::warning(dlg, "Grille tarifaire",
                                     "Un palier plus haut doit donner une remise plus grande.");
                return;
            }
        }
        if (!Client::enregistrerGrille(combo->currentData().toString(), l)) {
            Fenetre::critical(dlg, "Grille tarifaire", "Enregistrement impossible dans Oracle.");
            return;
        }
        Fenetre::information(dlg, "Grille tarifaire",
                                 "Grille enregistrée : elle s'applique dans la facture pro forma de cette boutique.");
        const int index = combo->currentIndex();
        const QSignalBlocker bloque(combo);
        mcRemplirBoutiques(combo, Client::tous(), combo->itemData(index).toString(), [](const Client &c) {
            bool perso = false;
            Client::grilleTarif(c.getId(), &perso);
            return perso ? QString("grille personnalisée") : QString();
        });
        charger();
    });

    charger();
    mcFusion(fenetre.findChild<QFrame *>("pageForm"));
    mcOuvrir(fenetre, ui->pageClients);
}

// =============================================================================
//  MÉTIER 2 : CONTRAT DE SAISON
//  La boutique s'engage sur X paquets à un prix fixé d'avance, livrés en plusieurs fois.
//  Les paquets livrés sont comptés dans ses commandes « Livrée » de la saison (module Commandes).
// =============================================================================
void MainWindow::contratSaisonClients(const QString &idClient)
{
    const QList<Client> clients = Client::tous();
    const QList<Produit> produits = Produit::lister();
    if (clients.isEmpty() || produits.isEmpty()) {
        Fenetre::information(this, "Contrat de saison", "Il faut au moins une boutique et un article.");
        return;
    }
    QString idDepart = idClient;
    if (idDepart.isEmpty()) {                  // la première boutique qui a un contrat
        const auto contrats = Client::contratsEnCours();
        if (!contrats.isEmpty()) idDepart = contrats.first().first.getId();
    }

    QDialog fenetre(this);
    QDialog *const dlg = &fenetre;          // pour les lambdas (copie du pointeur)
    auto *totalBas = new QLabel;
    auto *btnSupprimer = mcBouton("Supprimer le contrat", "dangerBas");
    auto *btnLivrer = mcBouton("Nouvelle livraison", "annulerBas");
    auto *btnFermer = mcBouton("Fermer", "annulerBas");
    auto *btnEnregistrer = mcBouton("Enregistrer le contrat", "enregistrerBas");
    QVBoxLayout *pile = mcPage(fenetre, mcTaille(this, 1180, 860), "Contrat de saison",
                               "La boutique s'engage à prendre des paquets sur la saison, à un prix fixé d'avance, "
                               "livrés en plusieurs fois.",
                               "MONTANT DU CONTRAT", totalBas, {btnSupprimer, btnLivrer, btnFermer, btnEnregistrer});
    QLabel *pastille = mcPastille(fenetre);

    // ---------- Tuiles : avancement ----------
    auto *vLivre = new QLabel, *sLivre = new QLabel, *vTemps = new QLabel, *sTemps = new QLabel;
    auto *vMontant = new QLabel, *sMontant = new QLabel, *vEtat = new QLabel, *sEtat = new QLabel;
    auto *tuiles = new QHBoxLayout;
    tuiles->setSpacing(14);
    tuiles->addWidget(mcTuile("Paquets livrés", vLivre, sLivre), 1);
    tuiles->addWidget(mcTuile("Saison écoulée", vTemps, sTemps), 1);
    tuiles->addWidget(mcTuile("Montant livré", vMontant, sMontant), 1);
    tuiles->addWidget(mcTuile("État du contrat", vEtat, sEtat), 1);
    pile->addLayout(tuiles);

    // ---------- Carte contrat ----------
    auto *badgeContrat = new QLabel;
    badgeContrat->setObjectName("badge");
    auto *carteContrat = mcCarte("Contrat", badgeContrat);
    auto *combo = new QComboBox;
    auto suffixeContrat = [](const Client &c) {
        const ContratSaison s = Client::contrat(c.getId());
        return s.existe() ? QString("%1 · %2 % livré").arg(s.saison).arg(s.avancement()) : QString();
    };
    mcRemplirBoutiques(combo, clients, idDepart, suffixeContrat);
    auto *saison = new QLineEdit;
    saison->setPlaceholderText("Ex : Hiver 2026");
    saison->setMaxLength(40);
    auto *debut = new QDateEdit;
    auto *fin = new QDateEdit;
    for (QDateEdit *d : {debut, fin}) {
        d->setCalendarPopup(true);
        d->setDisplayFormat("dd/MM/yyyy");
    }
    auto *grilleContrat = new QGridLayout;
    grilleContrat->setHorizontalSpacing(16);
    grilleContrat->addWidget(mcChamp("Boutique", combo), 0, 0);
    grilleContrat->addWidget(mcChamp("Saison", saison), 0, 1);
    grilleContrat->addWidget(mcChamp("Début", debut), 0, 2);
    grilleContrat->addWidget(mcChamp("Fin", fin), 0, 3);
    grilleContrat->setColumnStretch(0, 3);
    for (int c = 1; c < 4; ++c) grilleContrat->setColumnStretch(c, 2);
    mcCorps(carteContrat)->addLayout(grilleContrat);
    pile->addWidget(carteContrat);

    // ---------- Carte articles ----------
    auto *infoArticles = new QLabel;
    infoArticles->setObjectName("infoCarte");
    auto *carteArticles = mcCarte("Articles du contrat", infoArticles);
    mcCorps(carteArticles)->addWidget(mcTexte(
        "Paquets promis et prix fixé pour la saison. « Livrés » compte les commandes livrées de la boutique "
        "pendant la saison ; « en route » celles en préparation ou en cours de livraison."));
    auto *entetes = new QHBoxLayout;
    entetes->setContentsMargins(14, 0, 14, 0);
    entetes->setSpacing(12);
    const QList<QPair<QString, int>> colonnes = {{"ARTICLE", 0}, {"PAQUETS PROMIS", 140}, {"PRIX FIXÉ DU PAQUET", 170},
                                                 {"MONTANT", 130}, {"LIVRÉS", 200}, {"", 70}};
    for (const auto &c : colonnes) {
        auto *l = new QLabel(c.first);
        l->setObjectName("entetesColonnes");
        if (c.second > 0) l->setFixedWidth(c.second);
        entetes->addWidget(l, c.second == 0 ? 1 : 0);
    }
    mcCorps(carteArticles)->addLayout(entetes);
    auto *lyLignes = new QVBoxLayout;
    lyLignes->setSpacing(8);
    mcCorps(carteArticles)->addLayout(lyLignes);
    auto *btnAjouter = mcBouton("+  Ajouter un article", "secondaire");
    mcCorps(carteArticles)->addWidget(btnAjouter, 0, Qt::AlignLeft);
    pile->addWidget(carteArticles);

    // ---------- Carte reste à livrer ----------
    auto *carteReste = mcCarte("Reste à livrer");
    auto *reste = mcTexte(QString(), "texte");
    reste->setTextFormat(Qt::RichText);
    mcCorps(carteReste)->addWidget(reste);
    pile->addWidget(carteReste);
    pile->addStretch();

    struct LigneArticle { QWidget *ligne; QComboBox *produit; QSpinBox *paquets; QDoubleSpinBox *prix; QLabel *montant; };
    auto lignes = std::make_shared<QList<LigneArticle>>();
    auto contrat = std::make_shared<ContratSaison>();      // contrat enregistré (avec les livraisons)
    auto recalculer = std::make_shared<std::function<void()>>();

    auto ajouterLigne = [=](int idProduit, int paquets, double prix) {
        auto *ligne = new QFrame;
        ligne->setObjectName("ligneProduit");
        auto *h = new QHBoxLayout(ligne);
        h->setContentsMargins(14, 8, 14, 8);
        h->setSpacing(12);
        auto *cp = new QComboBox;
        mcRemplirProduits(cp, produits, false);
        cp->setMinimumWidth(180);   // un nom long n'élargit plus la ligne au-delà de la fenêtre (« Retirer » restait coupé)
        const int i = cp->findData(idProduit);
        if (i >= 0) cp->setCurrentIndex(i);
        auto *sp = new QSpinBox;
        sp->setRange(1, 99999);
        sp->setValue(paquets);
        sp->setFixedWidth(140);
        auto *dp = new QDoubleSpinBox;
        dp->setRange(0, 1e7);
        dp->setDecimals(3);
        dp->setSuffix(" DT");
        dp->setFixedWidth(170);
        double prixDefaut = prix;
        if (prixDefaut <= 0)
            for (const Produit &p : produits)
                if (p.id() == cp->currentData().toInt()) prixDefaut = p.prixPaquet();
        dp->setValue(prixDefaut);
        auto *montant = new QLabel;
        montant->setObjectName("totalLigne");
        montant->setFixedWidth(130);
        // livraisons (seulement pour un article déjà enregistré dans le contrat)
        auto *livres = new QWidget;
        livres->setFixedWidth(200);
        auto *colLivres = new QVBoxLayout(livres);
        colLivres->setContentsMargins(0, 0, 0, 0);
        colLivres->setSpacing(4);
        LigneContrat enregistree;
        for (const LigneContrat &lc : contrat->lignes)
            if (lc.idProduit == idProduit) enregistree = lc;
        if (enregistree.idProduit > 0) {
            const int pct = enregistree.paquets > 0 ? qRound(100.0 * qMin(enregistree.livres, enregistree.paquets)
                                                             / enregistree.paquets) : 0;
            auto *texte = new QLabel(QString("<b>%1 / %2</b>%3").arg(enregistree.livres).arg(enregistree.paquets)
                                         .arg(enregistree.enRoute > 0 ? QString(" · %1 en route").arg(enregistree.enRoute)
                                                                      : QString()));
            texte->setObjectName("texte");
            colLivres->addWidget(texte);
            colLivres->addWidget(mcBarre(pct, pct >= 100 ? "#3F7A58" : "#13878A"));
        } else {
            auto *texte = new QLabel("— nouvel article");
            texte->setObjectName("aide");
            colLivres->addWidget(texte);
        }
        auto *retirer = new QPushButton("Retirer");
        retirer->setObjectName("lienLigne");
        retirer->setCursor(Qt::PointingHandCursor);
        retirer->setFixedWidth(70);
        h->addWidget(cp, 1);
        h->addWidget(sp);
        h->addWidget(dp);
        h->addWidget(montant);
        h->addWidget(livres);
        h->addWidget(retirer);
        lyLignes->addWidget(ligne);
        lignes->append({ligne, cp, sp, dp, montant});
        mcFusion(ligne);
        connect(cp, &QComboBox::currentIndexChanged, dlg, [=](int) {
            for (const Produit &p : produits)
                if (p.id() == cp->currentData().toInt()) dp->setValue(p.prixPaquet());
            (*recalculer)();
        });
        connect(sp, &QSpinBox::valueChanged, dlg, [=](int) { (*recalculer)(); });
        connect(dp, &QDoubleSpinBox::valueChanged, dlg, [=](double) { (*recalculer)(); });
        connect(retirer, &QPushButton::clicked, dlg, [=] {
            for (int k = 0; k < lignes->size(); ++k)
                if ((*lignes)[k].ligne == ligne) lignes->removeAt(k);
            ligne->deleteLater();
            (*recalculer)();
        });
    };

    *recalculer = [=]() {
        double total = 0;
        int paquets = 0;
        for (const LigneArticle &l : *lignes) {
            const double m = l.paquets->value() * l.prix->value();
            l.montant->setText(mcDt(m));
            total += m;
            paquets += l.paquets->value();
        }
        totalBas->setText(mcDt(total));
        infoArticles->setText(QString("%1 article(s) · %2 paquet(s)").arg(lignes->size()).arg(paquets));
    };

    auto afficherSuivi = [=]() {
        const ContratSaison &c = *contrat;
        if (!c.existe()) {
            vLivre->setText("—");
            sLivre->setText("Pas encore de contrat");
            vTemps->setText("—");
            sTemps->setText("Choisissez les dates");
            vMontant->setText("—");
            sMontant->setText(" ");
            vEtat->setText("Nouveau");
            sEtat->setText("À enregistrer");
            reste->setText("Enregistrez le contrat pour suivre les livraisons.");
            badgeContrat->setText("Nouveau contrat");
            return;
        }
        vLivre->setText(QString("%1 / %2").arg(c.totalLivres()).arg(c.totalPaquets()));
        sLivre->setText(QString("%1 % des paquets promis").arg(c.avancement()));
        vTemps->setText(QString("%1 %").arg(c.avancementAttendu()));
        sTemps->setText(QString("du %1 au %2").arg(c.debut.toString("dd/MM/yyyy"), c.fin.toString("dd/MM/yyyy")));
        vMontant->setText(mcDt(c.montantLivre()));
        sMontant->setText("sur " + mcDt(c.montantTotal()));
        const bool fini = c.avancement() >= 100;
        vEtat->setText(fini ? "Terminé" : (c.enRetard() ? "En retard" : "Dans les temps"));
        vEtat->setStyleSheet(QString("color:%1;").arg(fini ? "#3F7A58" : (c.enRetard() ? "#E2712B" : "#13878A")));
        sEtat->setText(c.enRetard() ? QString("Livré %1 % alors que %2 % de la saison est passée")
                                          .arg(c.avancement()).arg(c.avancementAttendu())
                                    : QString("Livraisons au rythme de la saison"));
        QStringList lignesReste;
        for (const LigneContrat &l : c.lignes)
            lignesReste << (l.reste() > 0
                                ? QString("• <b>%1</b> : encore <b>%2 paquet(s)</b> à livrer (%3)")
                                      .arg(l.nom.toHtmlEscaped()).arg(l.reste()).arg(mcDt(l.reste() * l.prixPaquet))
                                : QString("• <b>%1</b> : <span style='color:#3F7A58;'>tout est livré</span>")
                                      .arg(l.nom.toHtmlEscaped()));
        reste->setText(lignesReste.join("<br>"));
        badgeContrat->setText(c.saison);
    };

    auto charger = [=]() {
        const QString id = combo->currentData().toString();
        pastille->setText(Identifiant::formater("CLI", id));
        *contrat = Client::contrat(id);
        for (const LigneArticle &l : *lignes) l.ligne->deleteLater();
        lignes->clear();
        if (contrat->existe()) {
            saison->setText(contrat->saison);
            debut->setDate(contrat->debut);
            fin->setDate(contrat->fin);
            for (const LigneContrat &l : contrat->lignes)
                ajouterLigne(l.idProduit, l.paquets, l.prixPaquet);
        } else {
            const QDate aujourdhui = QDate::currentDate();
            const int m = aujourdhui.month();
            const QString nom = (m == 12 || m <= 2) ? "Hiver" : (m <= 5 ? "Printemps" : (m <= 8 ? "Été" : "Automne"));
            saison->setText(QString("%1 %2").arg(nom).arg(aujourdhui.year()));
            debut->setDate(aujourdhui);
            fin->setDate(aujourdhui.addMonths(3));
            ajouterLigne(produits.first().id(), 20, 0);
        }
        btnSupprimer->setEnabled(contrat->existe());
        btnLivrer->setEnabled(contrat->existe());
        afficherSuivi();
        (*recalculer)();
    };

    connect(combo, &QComboBox::currentIndexChanged, dlg, [=](int) { charger(); });
    connect(btnAjouter, &QPushButton::clicked, dlg, [=] {
        ajouterLigne(produits.first().id(), 10, 0);
        (*recalculer)();
    });
    connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::reject);
    connect(btnEnregistrer, &QPushButton::clicked, dlg, [=] {
        ContratSaison c;
        c.saison = saison->text().trimmed();
        c.debut = debut->date();
        c.fin = fin->date();
        if (c.saison.isEmpty()) {
            Fenetre::warning(dlg, "Contrat de saison", "Donnez un nom à la saison (ex : Hiver 2026).");
            saison->setFocus();
            return;
        }
        if (c.fin <= c.debut) {
            Fenetre::warning(dlg, "Contrat de saison", "La fin de la saison doit être après son début.");
            return;
        }
        QSet<int> vus;
        for (const LigneArticle &l : *lignes) {
            const int idP = l.produit->currentData().toInt();
            if (vus.contains(idP)) {
                Fenetre::warning(dlg, "Contrat de saison",
                                     "Un article est choisi deux fois : regroupez ses paquets sur une seule ligne.");
                return;
            }
            vus.insert(idP);
            LigneContrat lc;
            lc.idProduit = idP;
            lc.paquets = l.paquets->value();
            lc.prixPaquet = l.prix->value();
            c.lignes.append(lc);
        }
        if (c.lignes.isEmpty()) {
            Fenetre::warning(dlg, "Contrat de saison", "Ajoutez au moins un article au contrat.");
            return;
        }
        if (!Client::enregistrerContrat(combo->currentData().toString(), c)) {
            Fenetre::critical(dlg, "Contrat de saison",
                                  "Enregistrement impossible (trop d'articles pour la colonne CONTRAT_SAISON ?).");
            return;
        }
        const QSignalBlocker bloque(combo);
        mcRemplirBoutiques(combo, Client::tous(), combo->currentData().toString(), suffixeContrat);
        charger();
        Fenetre::information(dlg, "Contrat de saison", "Contrat enregistré.");
    });
    connect(btnSupprimer, &QPushButton::clicked, dlg, [=] {
        if (Fenetre::question(dlg, "Contrat de saison", "Supprimer le contrat de cette boutique ?")
            != QMessageBox::Yes)
            return;
        Client::supprimerContrat(combo->currentData().toString());
        const QSignalBlocker bloque(combo);
        mcRemplirBoutiques(combo, Client::tous(), combo->currentData().toString(), suffixeContrat);
        charger();
    });
    QString aCommander;
    connect(btnLivrer, &QPushButton::clicked, dlg, [&, combo] {
        aCommander = combo->currentData().toString();
        fenetre.accept();
    });

    charger();
    mcFusion(fenetre.findChild<QFrame *>("pageForm"));
    mcOuvrir(fenetre, ui->pageClients);
    if (!aCommander.isEmpty())
        commanderPourClient(aCommander);       // « Nouvelle commande » avec cette boutique
}

// =============================================================================
//  MÉTIER 3 : PRÉ-COMMANDE SUR COLLECTION
//  Les boutiques réservent un modèle avant sa fabrication. Quand le total des réservations atteint
//  le seuil du modèle, l'application envoie toute seule une demande de production à l'Atelier
//  (notifications de l'application : cloche + Windows, comme la demande de production du module Produit).
// =============================================================================
void MainWindow::precommandesClients()
{
    QList<Client> actifs;
    for (const Client &c : Client::tous())
        if (c.getStatut() == "Actif") actifs.append(c);
    const QList<Produit> produits = Produit::lister();
    if (actifs.isEmpty() || produits.isEmpty()) {
        Fenetre::information(this, "Pré-commande", "Il faut au moins une boutique active et un modèle.");
        return;
    }

    QDialog fenetre(this);
    QDialog *const dlg = &fenetre;          // pour les lambdas (copie du pointeur)
    auto *totalBas = new QLabel;
    auto *btnFermer = mcBouton("Fermer", "annulerBas");
    QVBoxLayout *pile = mcPage(fenetre, mcTaille(this, 1180, 860), "Pré-commande sur collection",
                               "Les boutiques réservent un modèle avant sa fabrication ; au seuil, la demande de "
                               "production part toute seule à l'Atelier.",
                               "PAQUETS RÉSERVÉS", totalBas, {btnFermer});
    mcPastille(fenetre)->setText("COLLECTION");

    // ---------- Nouvelle réservation ----------
    auto *carteReserver = mcCarte("Nouvelle réservation");
    auto *comboBoutique = new QComboBox;
    mcRemplirBoutiques(comboBoutique, actifs, QString());
    auto *comboModele = new QComboBox;
    mcRemplirProduits(comboModele, produits, true);
    auto *paquets = new QSpinBox;
    paquets->setRange(1, 9999);
    paquets->setValue(10);
    paquets->setSuffix(" paquet(s)");
    auto *btnReserver = mcBouton("Réserver", "secondaire");
    btnReserver->setFixedHeight(42);          // même hauteur que les champs
    auto *grille = new QGridLayout;
    grille->setHorizontalSpacing(16);
    grille->addWidget(mcChamp("Boutique", comboBoutique), 0, 0);
    grille->addWidget(mcChamp("Modèle de la collection", comboModele), 0, 1);
    grille->addWidget(mcChamp("Paquets", paquets), 0, 2);
    grille->addWidget(btnReserver, 0, 3, Qt::AlignBottom);
    grille->setColumnStretch(0, 3);
    grille->setColumnStretch(1, 3);
    grille->setColumnStretch(2, 2);
    mcCorps(carteReserver)->addLayout(grille);
    pile->addWidget(carteReserver);

    // ---------- Modèles réservés ----------
    auto *infoModeles = new QLabel;
    infoModeles->setObjectName("infoCarte");
    auto *carteModeles = mcCarte("Modèles réservés", infoModeles);
    mcCorps(carteModeles)->addWidget(mcTexte(
        "Seuil = nombre de paquets réservés à partir duquel la production vaut le coup. Quand il est atteint, "
        "la demande de production est envoyée dans les notifications. « Production lancée » vide les réservations "
        "du modèle (les boutiques passent ensuite leurs commandes)."));
    auto *tableModeles = mcTable({"Modèle", "Réservé", "Seuil", "Avancement", "Boutiques", "État", ""});
    tableModeles->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    const int largeurs[] = {0, 90, 140, 170, 90, 210, 150};
    for (int c = 1; c < 7; ++c) {
        tableModeles->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
        tableModeles->setColumnWidth(c, largeurs[c]);
    }
    mcCorps(carteModeles)->addWidget(tableModeles);
    pile->addWidget(carteModeles);

    // ---------- Réservations du modèle choisi ----------
    auto *titreDetail = new QLabel;
    titreDetail->setObjectName("infoCarte");
    auto *carteDetail = mcCarte("Réservations du modèle", titreDetail);
    auto *tableDetail = mcTable({"Boutique", "Paquets", "Réservé le", ""});
    tableDetail->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int c = 1; c < 4; ++c) {
        tableDetail->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
        tableDetail->setColumnWidth(c, c == 3 ? 150 : 140);
    }
    mcCorps(carteDetail)->addWidget(tableDetail);
    pile->addWidget(carteDetail);
    pile->addStretch();

    auto modeleChoisi = std::make_shared<int>(0);
    auto rafraichir = std::make_shared<std::function<void()>>();

    // Seuils atteints : demande de production envoyée à l'Atelier (une seule fois par modèle)
    auto verifierSeuils = [this, dlg]() {
        QStringList envoyees;
        for (const ModelePrecommande &m : Client::precommandes()) {
            if (!m.seuilAtteint() || m.demandeEnvoyee.isValid())
                continue;
            if (m_centreNotifs) {
                NotificationApp n;
                n.cle = QString("precommande-%1-%2").arg(m.idProduit).arg(QDateTime::currentMSecsSinceEpoch());
                n.categorie = "production";
                n.titre = "Demande de production (pré-commandes) : " + m.nom;
                n.message = QString("%1 paquet(s) réservé(s) par %2 boutique(s) · seuil de %3 atteint")
                                .arg(m.total).arg(m.reservations.size()).arg(m.seuil);
                n.module = "produits";
                n.cible = QString::number(m.idProduit);
                n.date = QDateTime::currentDateTime();
                m_centreNotifs->ajouter(n);    // cloche + notification Windows
            }
            Client::marquerDemandeEnvoyee(m.idProduit);
            envoyees << QString("• %1 : %2 paquet(s) réservé(s) (seuil %3)").arg(m.nom).arg(m.total).arg(m.seuil);
        }
        if (!envoyees.isEmpty())
            Fenetre::information(dlg, "Seuil atteint",
                                     "Demande de production envoyée à l'Atelier (notifications) :\n\n"
                                         + envoyees.join("\n"));
    };

    *rafraichir = [=]() {
        const QList<ModelePrecommande> modeles = Client::precommandes();
        int total = 0;
        tableModeles->setRowCount(modeles.size());
        int ligneChoisie = modeles.isEmpty() ? -1 : 0;
        for (int r = 0; r < modeles.size(); ++r) {
            const ModelePrecommande &m = modeles[r];
            total += m.total;
            if (m.idProduit == *modeleChoisi) ligneChoisie = r;
            auto *nom = mcItem(m.nom, true, "#0F6F74");
            nom->setData(Qt::UserRole, m.idProduit);
            tableModeles->setItem(r, 0, nom);
            tableModeles->setItem(r, 1, mcItem(QString("%1 paquet(s)").arg(m.total), true));
            auto *seuil = new QSpinBox;
            seuil->setRange(1, 9999);
            seuil->setValue(m.seuil);
            seuil->setSuffix(" paq.");
            mcFusion(seuil);
            const int idP = m.idProduit;
            connect(seuil, &QSpinBox::editingFinished, dlg, [=] {
                if (seuil->value() == Client::seuilPrecommande(idP)) return;
                Client::setSeuilPrecommande(idP, seuil->value());
                QTimer::singleShot(0, dlg, [=] {   // le tableau est reconstruit après le signal
                    verifierSeuils();
                    (*rafraichir)();
                });
            });
            tableModeles->setCellWidget(r, 2, mcCellule(seuil, 4));
            const int pct = m.seuil > 0 ? qRound(100.0 * m.total / m.seuil) : 0;
            tableModeles->setCellWidget(r, 3, mcCellule(mcBarre(pct, m.seuilAtteint() ? "#3F7A58" : "#13878A"), 10));
            tableModeles->setItem(r, 4, mcItem(QString::number(m.reservations.size())));
            QLabel *etat = m.demandeEnvoyee.isValid()
                               ? mcBadge("Demande envoyée le " + m.demandeEnvoyee.toString("dd/MM"), "#E2EEE4", "#13878A")
                               : (m.seuilAtteint() ? mcBadge("Seuil atteint", "#FBEADB", "#E2712B")
                                                   : mcBadge(QString("Encore %1 paquet(s)").arg(m.seuil - m.total),
                                                             "#E4EFEA", "#1DA19F"));
            tableModeles->setCellWidget(r, 5, mcCellule(etat));
            auto *lancer = new QPushButton("Production lancée");
            lancer->setObjectName("lienVert");
            lancer->setCursor(Qt::PointingHandCursor);
            lancer->setToolTip("Vide les réservations de ce modèle");
            connect(lancer, &QPushButton::clicked, dlg, [=] {
                if (Fenetre::question(dlg, "Production lancée",
                                          QString("La production de « %1 » est lancée ?\n"
                                                  "Les %2 réservation(s) du modèle seront vidées.")
                                              .arg(m.nom).arg(m.reservations.size())) != QMessageBox::Yes)
                    return;
                Client::cloturerPrecommande(idP);
                QTimer::singleShot(0, dlg, [=] { (*rafraichir)(); });
            });
            tableModeles->setCellWidget(r, 6, mcCellule(lancer));
        }
        mcAjusterTable(tableModeles, 2);
        totalBas->setText(QString("%1 paquet(s)").arg(total));
        infoModeles->setText(QString("%1 modèle(s)").arg(modeles.size()));

        // détail du modèle choisi
        *modeleChoisi = ligneChoisie >= 0 ? modeles[ligneChoisie].idProduit : 0;
        {
            const QSignalBlocker bloque(tableModeles);
            if (ligneChoisie >= 0) tableModeles->selectRow(ligneChoisie);
        }
        const ModelePrecommande m = ligneChoisie >= 0 ? modeles[ligneChoisie] : ModelePrecommande();
        titreDetail->setText(ligneChoisie >= 0 ? m.nom : QString("Aucune réservation"));
        tableDetail->setRowCount(m.reservations.size());
        for (int r = 0; r < m.reservations.size(); ++r) {
            const Reservation &res = m.reservations[r];
            tableDetail->setItem(r, 0, mcItem(res.nomClient, true, "#0F6F74"));
            tableDetail->setItem(r, 1, mcItem(QString("%1 paquet(s)").arg(res.paquets)));
            tableDetail->setItem(r, 2, mcItem(res.date.toString("dd/MM/yyyy")));
            auto *annuler = new QPushButton("Annuler");
            annuler->setObjectName("lienLigne");
            annuler->setCursor(Qt::PointingHandCursor);
            const QString idC = res.idClient;
            const int idP = res.idProduit;
            connect(annuler, &QPushButton::clicked, dlg, [=] {
                if (Fenetre::question(dlg, "Pré-commande",
                                          QString("Annuler la réservation de %1 ?").arg(res.nomClient))
                    != QMessageBox::Yes)
                    return;
                Client::annulerReservation(idC, idP);
                QTimer::singleShot(0, dlg, [=] { (*rafraichir)(); });
            });
            tableDetail->setCellWidget(r, 3, mcCellule(annuler));
        }
        mcAjusterTable(tableDetail, 2);
    };

    connect(tableModeles, &QTableWidget::currentCellChanged, dlg, [=](int ligne, int, int, int) {
        if (ligne < 0 || !tableModeles->item(ligne, 0)) return;
        const int idP = tableModeles->item(ligne, 0)->data(Qt::UserRole).toInt();
        if (idP == *modeleChoisi) return;
        *modeleChoisi = idP;
        QTimer::singleShot(0, dlg, [=] { (*rafraichir)(); });
    });
    connect(btnReserver, &QPushButton::clicked, dlg, [=] {
        const int idP = comboModele->currentData().toInt();
        if (!Client::reserver(comboBoutique->currentData().toString(), idP, paquets->value())) {
            Fenetre::critical(dlg, "Pré-commande", "Réservation impossible (trop de réservations ?).");
            return;
        }
        *modeleChoisi = idP;
        verifierSeuils();                       // la demande part toute seule si le seuil est atteint
        (*rafraichir)();
    });
    connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::reject);

    verifierSeuils();
    (*rafraichir)();
    mcFusion(fenetre.findChild<QFrame *>("pageForm"));
    mcOuvrir(fenetre, ui->pageClients);
}

// =============================================================================
//  MÉTIER 4 : DÉPÔT-VENTE
//  Des paquets sont laissés chez la boutique (ils sortent du stock). À la fin du mois, on note ce qu'elle
//  a vendu : c'est facturé (ajouté à son crédit) et le reste revient dans le Stock.
// =============================================================================
void MainWindow::depotVenteClients(const QString &idClient)
{
    const QList<Client> clients = Client::tous();
    if (clients.isEmpty()) {
        Fenetre::information(this, "Dépôt-vente", "Ajoutez d'abord une boutique.");
        return;
    }
    QString idDepart = idClient;
    if (idDepart.isEmpty()) {
        const auto depots = Client::boutiquesEnDepot();
        if (!depots.isEmpty()) idDepart = depots.first().first.getId();
    }

    QDialog fenetre(this);
    QDialog *const dlg = &fenetre;          // pour les lambdas (copie du pointeur)
    auto *totalBas = new QLabel;
    auto *btnFermer = mcBouton("Fermer", "annulerBas");
    auto *btnCloturer = mcBouton("Clôturer le mois", "enregistrerBas");
    QVBoxLayout *pile = mcPage(fenetre, mcTaille(this, 1180, 880), "Dépôt-vente",
                               "Des paquets restent chez la boutique ; en fin de mois, on facture ce qui est vendu "
                               "et le reste revient dans le stock.",
                               "À FACTURER CE MOIS", totalBas, {btnFermer, btnCloturer});
    QLabel *pastille = mcPastille(fenetre);

    // ---------- Tuiles ----------
    auto *vDepot = new QLabel, *sDepot = new QLabel, *vValeur = new QLabel, *sValeur = new QLabel;
    auto *vCredit = new QLabel, *sCredit = new QLabel;
    auto *tuiles = new QHBoxLayout;
    tuiles->setSpacing(14);
    tuiles->addWidget(mcTuile("Paquets en dépôt", vDepot, sDepot), 1);
    tuiles->addWidget(mcTuile("Valeur du dépôt", vValeur, sValeur), 1);
    tuiles->addWidget(mcTuile("Crédit de la boutique", vCredit, sCredit), 1);
    pile->addLayout(tuiles);

    // ---------- Boutique + dépôt ----------
    auto *carteDeposer = mcCarte("Déposer des paquets");
    auto *combo = new QComboBox;
    auto suffixeDepot = [](const Client &c) {
        int n = 0;
        for (const LigneDepot &l : Client::depots(c.getId())) n += l.paquets;
        return n > 0 ? QString("%1 paquet(s) en dépôt").arg(n) : QString();
    };
    mcRemplirBoutiques(combo, clients, idDepart, suffixeDepot);
    auto *comboProduit = new QComboBox;
    auto *paquets = new QSpinBox;
    paquets->setRange(1, 9999);
    paquets->setValue(5);
    paquets->setSuffix(" paquet(s)");
    auto *btnDeposer = mcBouton("Déposer", "secondaire");
    btnDeposer->setFixedHeight(42);           // même hauteur que les champs
    auto *grille = new QGridLayout;
    grille->setHorizontalSpacing(16);
    grille->addWidget(mcChamp("Boutique", combo), 0, 0);
    grille->addWidget(mcChamp("Article (sort du stock)", comboProduit), 0, 1);
    grille->addWidget(mcChamp("Paquets", paquets), 0, 2);
    grille->addWidget(btnDeposer, 0, 3, Qt::AlignBottom);
    grille->setColumnStretch(0, 3);
    grille->setColumnStretch(1, 3);
    grille->setColumnStretch(2, 2);
    mcCorps(carteDeposer)->addLayout(grille);
    pile->addWidget(carteDeposer);

    // ---------- Fin du mois : vendus ----------
    auto *infoDepot = new QLabel;
    infoDepot->setObjectName("infoCarte");
    auto *carteVendus = mcCarte("Fin du mois : paquets vendus", infoDepot);
    mcCorps(carteVendus)->addWidget(mcTexte(
        "Indiquez combien de paquets la boutique a vendus. À la clôture, le vendu est facturé (ajouté à son "
        "crédit) et les paquets restants reviennent dans le stock de l'article."));
    auto *table = mcTable({"Article", "Déposé le", "Déposés", "Prix du paquet", "Vendus", "Facturé", "Retour au stock"});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    const int largeurs[] = {0, 110, 90, 140, 140, 130, 130};
    for (int c = 1; c < 7; ++c) {
        table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
        table->setColumnWidth(c, largeurs[c]);
    }
    mcCorps(carteVendus)->addWidget(table);
    pile->addWidget(carteVendus);

    // ---------- Historique ----------
    auto *carteHisto = mcCarte("Clôtures précédentes");
    auto *histo = mcTexte(QString(), "texte");
    histo->setTextFormat(Qt::RichText);
    mcCorps(carteHisto)->addWidget(histo);
    pile->addWidget(carteHisto);
    pile->addStretch();

    auto vendus = std::make_shared<QList<QSpinBox *>>();
    auto lignesDepot = std::make_shared<QList<LigneDepot>>();
    auto recalculer = std::make_shared<std::function<void()>>();

    *recalculer = [=]() {
        double facture = 0;
        int retour = 0;
        for (int r = 0; r < lignesDepot->size() && r < vendus->size(); ++r) {
            const LigneDepot &l = (*lignesDepot)[r];
            const int v = (*vendus)[r]->value();
            facture += v * l.prixPaquet;
            retour += l.paquets - v;
            if (QTableWidgetItem *it = table->item(r, 5)) it->setText(mcDt(v * l.prixPaquet));
            if (QTableWidgetItem *it = table->item(r, 6)) it->setText(QString("%1 paquet(s)").arg(l.paquets - v));
        }
        totalBas->setText(mcDt(facture));
        infoDepot->setText(lignesDepot->isEmpty() ? QString("Rien en dépôt")
                                                  : QString("%1 paquet(s) reviendront au stock").arg(retour));
        btnCloturer->setEnabled(!lignesDepot->isEmpty());
    };

    auto charger = [=]() {
        const QString id = combo->currentData().toString();
        pastille->setText(Identifiant::formater("CLI", id));
        {
            const QSignalBlocker bloque(comboProduit);
            const int idP = comboProduit->currentData().toInt();
            mcRemplirProduits(comboProduit, Produit::lister(), true);   // stock à jour
            const int i = comboProduit->findData(idP);
            if (i >= 0) comboProduit->setCurrentIndex(i);
        }
        *lignesDepot = Client::depots(id);
        vendus->clear();
        table->setRowCount(lignesDepot->size());
        int n = 0;
        double valeur = 0;
        for (int r = 0; r < lignesDepot->size(); ++r) {
            const LigneDepot &l = (*lignesDepot)[r];
            n += l.paquets;
            valeur += l.paquets * l.prixPaquet;
            table->setItem(r, 0, mcItem(l.nom, true, "#0F6F74"));
            table->setItem(r, 1, mcItem(l.date.toString("dd/MM/yyyy")));
            table->setItem(r, 2, mcItem(QString::number(l.paquets), true));
            table->setItem(r, 3, mcItem(mcDt(l.prixPaquet)));
            auto *sp = new QSpinBox;
            sp->setRange(0, l.paquets);
            sp->setValue(0);
            mcFusion(sp);
            connect(sp, &QSpinBox::valueChanged, dlg, [=](int) { (*recalculer)(); });
            vendus->append(sp);
            table->setCellWidget(r, 4, mcCellule(sp, 4));
            table->setItem(r, 5, mcItem(QString(), true, "#13878A"));
            table->setItem(r, 6, mcItem(QString()));
        }
        mcAjusterTable(table, 2);
        vDepot->setText(QString::number(n));
        sDepot->setText(QString("%1 article(s)").arg(lignesDepot->size()));
        vValeur->setText(mcDt(valeur));
        sValeur->setText("si tout est vendu");
        Client c;
        if (Client::lire(id, c)) {
            const CreditClient cc = Commande::creditClient(id);     // même total que la page Clients
            vCredit->setText(mcDt(cc.du()));
            sCredit->setText(cc.plafond > 0 ? "plafond " + mcDt(cc.plafond) : QString("Pas de crédit accordé"));
            vCredit->setStyleSheet(cc.plafond > 0 && cc.du() > cc.plafond ? "color:#B4432F;" : QString());
        }
        QStringList h;
        for (const ClotureDepot &cl : Client::historiqueDepot(id))
            h << QString("• <b>%1</b> : %2 paquet(s) vendu(s), <b>%3</b> facturés, %4 paquet(s) revenu(s) au stock")
                     .arg(cl.date.toString("dd/MM/yyyy")).arg(cl.vendus).arg(mcDt(cl.montant)).arg(cl.retour);
        histo->setText(h.isEmpty() ? QString("Aucune clôture pour cette boutique.") : h.join("<br>"));
        (*recalculer)();
    };

    connect(combo, &QComboBox::currentIndexChanged, dlg, [=](int) { charger(); });
    connect(btnDeposer, &QPushButton::clicked, dlg, [=] {
        QString erreur;
        if (!Client::deposer(combo->currentData().toString(), comboProduit->currentData().toInt(), paquets->value(),
                             &erreur)) {
            Fenetre::warning(dlg, "Dépôt-vente", erreur);
            return;
        }
        const QSignalBlocker bloque(combo);
        mcRemplirBoutiques(combo, Client::tous(), combo->currentData().toString(), suffixeDepot);
        charger();
    });
    connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::reject);
    connect(btnCloturer, &QPushButton::clicked, dlg, [=] {
        QList<int> v;
        int nbVendus = 0;
        for (QSpinBox *sp : *vendus) {
            v << sp->value();
            nbVendus += sp->value();
        }
        if (Fenetre::question(dlg, "Clôturer le mois",
                                  QString("%1 paquet(s) vendu(s) : %2 à facturer.\n"
                                          "Les paquets non vendus reviennent dans le stock.\n\nClôturer le mois ?")
                                      .arg(nbVendus).arg(totalBas->text())) != QMessageBox::Yes)
            return;
        const QString id = combo->currentData().toString();
        const QList<LigneDepot> avant = *lignesDepot;
        ClotureDepot res;
        QString erreur;
        if (!Client::cloturerDepot(id, v, &res, &erreur)) {
            Fenetre::critical(dlg, "Dépôt-vente", erreur);
            return;
        }
        Client c;
        Client::lire(id, c);
        QString message = QString("Mois clôturé :\n• %1 paquet(s) vendu(s) : %2 HT, soit %3 TTC ajoutés au crédit de la boutique\n"
                                  "• %4 paquet(s) revenu(s) dans le stock")
                              .arg(res.vendus).arg(mcDt(res.montant), mcDt(res.montantTtc)).arg(res.retour);
        const CreditClient cc = Commande::creditClient(id);
        if (cc.plafond > 0 && cc.du() > cc.plafond)
            message += QString("\n\nAttention : le crédit (%1) dépasse le plafond (%2).")
                           .arg(mcDt(cc.du()), mcDt(cc.plafond));
        message += "\n\nEnregistrer le relevé en PDF ?";
        if (Fenetre::question(dlg, "Dépôt-vente", message) == QMessageBox::Yes) {
            const QString f = QFileDialog::getSaveFileName(dlg, "Relevé de dépôt-vente",
                                                           QString("releve_depot_%1_%2.pdf")
                                                               .arg(id, res.date.toString("yyyyMM")),
                                                           "PDF (*.pdf)");
            if (!f.isEmpty()) {
                QString html = PdfMaison::entete("Relevé de dépôt-vente",
                                                 QString("%1 · %2 · clôture du %3")
                                                     .arg(c.getNom(), id, res.date.toString("dd/MM/yyyy")));
                html += PdfMaison::debutTableau({"Article", "Déposés", "Vendus", "Prix du paquet", "Facturé", "Retour au stock"});
                for (int i = 0; i < avant.size(); ++i) {
                    const int vi = qBound(0, v.value(i), avant[i].paquets);
                    html += QString("<tr bgcolor=\"" + PdfMaison::fondLigne(i) + "\"><td>%1</td><td align='center'>%2</td><td align='center'>%3</td>"
                                    "<td align='right'>%4</td><td align='right'>%5</td><td align='center'>%6</td></tr>")
                                .arg(avant[i].nom.toHtmlEscaped()).arg(avant[i].paquets).arg(vi)
                                .arg(mcDt(avant[i].prixPaquet), mcDt(vi * avant[i].prixPaquet))
                                .arg(avant[i].paquets - vi);
                }
                html += QString("</table><h3 align='right' style='color:#13878A;'>Total facturé : %1</h3>")
                            .arg(mcDt(res.montant));
                html += PdfMaison::pied();
                QTextDocument doc;
                doc.setDefaultFont(QFont("DS Manrope", 8));
                doc.setHtml(html);
                QPdfWriter pdf(f);
                pdf.setPageSize(QPageSize(QPageSize::A4));
                doc.print(&pdf);
            }
        }
        const QSignalBlocker bloque(combo);
        mcRemplirBoutiques(combo, Client::tous(), id, suffixeDepot);
        charger();
    });

    charger();
    mcFusion(fenetre.findChild<QFrame *>("pageForm"));
    mcOuvrir(fenetre, ui->pageClients);
}

// =============================================================================
//  MÉTIER 5 : RISTOURNE ANNUELLE
//  Au-dessus d'un montant d'achats sur l'année (commandes livrées), la boutique reçoit un avoir
//  (ex : 3 %) ; il est gardé dans CLIENTS.AVOIR et s'accorde en remise sur son prochain devis.
// =============================================================================
void MainWindow::ristourneClients()
{
    QDialog fenetre(this);
    QDialog *const dlg = &fenetre;          // pour les lambdas (copie du pointeur)
    auto *totalBas = new QLabel;
    auto *btnFermer = mcBouton("Fermer", "annulerBas");
    auto *btnAttribuer = mcBouton("Attribuer les avoirs", "enregistrerBas");
    QVBoxLayout *pile = mcPage(fenetre, mcTaille(this, 1120, 860), "Ristourne annuelle",
                               "Au-dessus d'un montant d'achats sur l'année, la boutique reçoit un avoir "
                               "à déduire de sa prochaine commande.",
                               "AVOIRS À ATTRIBUER", totalBas, {btnFermer, btnAttribuer});
    QLabel *pastille = mcPastille(fenetre);

    // ---------- Règle ----------
    auto *carteRegle = mcCarte("Règle de la ristourne");
    const QDate aujourdhui = QDate::currentDate();
    auto *annee = new QSpinBox;
    annee->setRange(2020, aujourdhui.year());
    annee->setValue(aujourdhui.month() == 12 ? aujourdhui.year() : aujourdhui.year() - 1);
    auto *seuil = new QDoubleSpinBox;
    seuil->setRange(0, 1e8);
    seuil->setDecimals(0);
    seuil->setSingleStep(1000);
    seuil->setSuffix(" DT");
    seuil->setValue(mcReglages().value("ristourne/seuil", 10000).toDouble());
    auto *taux = new QDoubleSpinBox;
    taux->setRange(0.5, 20);
    taux->setDecimals(1);
    taux->setSingleStep(0.5);
    taux->setSuffix(" %");
    taux->setValue(mcReglages().value("ristourne/taux", 3).toDouble());
    auto *grille = new QGridLayout;
    grille->setHorizontalSpacing(16);
    grille->addWidget(mcChamp("Année des achats", annee), 0, 0);
    grille->addWidget(mcChamp("Seuil d'achats de l'année", seuil), 0, 1);
    grille->addWidget(mcChamp("Taux de la ristourne", taux), 0, 2);
    for (int c = 0; c < 3; ++c) grille->setColumnStretch(c, 1);
    mcCorps(carteRegle)->addLayout(grille);
    mcCorps(carteRegle)->addWidget(mcTexte(
        "Achats = commandes « Livrée » de la boutique pendant l'année. Une ristourne n'est donnée qu'une fois par année. "
        "L'avoir est gardé sur la fiche de la boutique. Il n'est pas déduit automatiquement : accordez-le en remise "
        "sur son prochain devis."));
    pile->addWidget(carteRegle);

    // ---------- Tuiles ----------
    auto *vEligibles = new QLabel, *sEligibles = new QLabel, *vAttribuer = new QLabel, *sAttribuer = new QLabel;
    auto *vDispo = new QLabel, *sDispo = new QLabel;
    auto *tuiles = new QHBoxLayout;
    tuiles->setSpacing(14);
    tuiles->addWidget(mcTuile("Boutiques au-dessus du seuil", vEligibles, sEligibles), 1);
    tuiles->addWidget(mcTuile("Avoirs à attribuer", vAttribuer, sAttribuer), 1);
    tuiles->addWidget(mcTuile("Avoirs pas encore utilisés", vDispo, sDispo), 1);
    pile->addLayout(tuiles);

    // ---------- Boutiques ----------
    auto *carteBoutiques = mcCarte("Achats de l'année par boutique");
    auto *table = mcTable({"Boutique", "Achats de l'année", "Vers le seuil", "Avoir calculé", "État", "Avoir disponible"});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    const int largeurs[] = {0, 160, 170, 140, 170, 150};
    for (int c = 1; c < 6; ++c) {
        table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
        table->setColumnWidth(c, largeurs[c]);
    }
    mcCorps(carteBoutiques)->addWidget(table);
    pile->addWidget(carteBoutiques);
    pile->addStretch();

    auto rafraichir = [=]() {
        const QList<LigneRistourne> lignes = Client::ristournes(annee->value(), seuil->value(), taux->value());
        pastille->setText(QString::number(annee->value()));
        table->setRowCount(lignes.size());
        int eligibles = 0, aAttribuer = 0;
        double total = 0, dispo = 0;
        for (int r = 0; r < lignes.size(); ++r) {
            const LigneRistourne &l = lignes[r];
            dispo += l.avoirActuel;
            if (l.eligible) ++eligibles;
            if (l.eligible && !l.dejaAttribuee) {
                ++aAttribuer;
                total += l.avoirCalcule;
            }
            table->setItem(r, 0, mcItem(l.nom, true, "#0F6F74"));
            table->setItem(r, 1, mcItem(mcDt(l.achats)));
            const int pct = seuil->value() > 0 ? qRound(100.0 * l.achats / seuil->value()) : 0;
            table->setCellWidget(r, 2, mcCellule(mcBarre(pct, l.eligible ? "#3F7A58" : "#13878A"), 10));
            table->setItem(r, 3, mcItem(l.eligible ? mcDt(l.avoirCalcule) : QString("—"), l.eligible, "#13878A"));
            QLabel *etat = l.dejaAttribuee ? mcBadge("Déjà attribuée", "#E2EEE4", "#13878A")
                                           : (l.eligible ? mcBadge("À attribuer", "#FBEADB", "#E2712B")
                                                         : mcBadge(QString("Manque %1").arg(mcDt(seuil->value() - l.achats)),
                                                                   "#FAF6EF", "#8C918A"));
            table->setCellWidget(r, 4, mcCellule(etat));
            table->setItem(r, 5, mcItem(l.avoirActuel > 0 ? mcDt(l.avoirActuel) : QString("—")));
        }
        mcAjusterTable(table, 3);
        vEligibles->setText(QString::number(eligibles));
        sEligibles->setText(QString("sur %1 boutique(s)").arg(lignes.size()));
        vAttribuer->setText(mcDt(total));
        sAttribuer->setText(QString("%1 boutique(s) à récompenser").arg(aAttribuer));
        vDispo->setText(mcDt(dispo));
        sDispo->setText("à déduire de leurs prochaines commandes");
        totalBas->setText(mcDt(total));
        btnAttribuer->setEnabled(aAttribuer > 0);
    };

    connect(annee, &QSpinBox::valueChanged, dlg, [=](int) { rafraichir(); });
    connect(seuil, &QDoubleSpinBox::valueChanged, dlg, [=](double) { rafraichir(); });
    connect(taux, &QDoubleSpinBox::valueChanged, dlg, [=](double) { rafraichir(); });
    connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::reject);
    connect(btnAttribuer, &QPushButton::clicked, dlg, [=] {
        if (Fenetre::question(dlg, "Ristourne annuelle",
                                  QString("Attribuer les avoirs de l'année %1 (%2 du montant d'achats au-dessus de %3) ?\n"
                                          "Total : %4")
                                      .arg(annee->value()).arg(QString::number(taux->value()) + " %",
                                                               mcDt(seuil->value()), totalBas->text()))
            != QMessageBox::Yes)
            return;
        mcReglages().setValue("ristourne/seuil", seuil->value());
        mcReglages().setValue("ristourne/taux", taux->value());
        double total = 0;
        const int n = Client::attribuerRistournes(annee->value(), seuil->value(), taux->value(), &total);
        Fenetre::information(dlg, "Ristourne annuelle",
                                 QString("%1 boutique(s) ont reçu un avoir (%2 au total).\n"
                                         "Accordez-le en remise sur leur prochain devis.").arg(n).arg(mcDt(total)));
        rafraichir();
    });

    rafraichir();
    mcFusion(fenetre.findChild<QFrame *>("pageForm"));
    mcOuvrir(fenetre, ui->pageClients);
}

// =============================================================================
//  E-MAIL À UNE BOUTIQUE (onglet « À suivre » et fiche)
//  Le message est déjà écrit selon la raison ; il part seulement après « Envoyer ».
// =============================================================================
void MainWindow::ecrireAuClient(const ActionClient &action)
{
    const SuiviClient suivi = m_suivisCli.value(action.idClient);
    QDialog fenetre(this);
    QDialog *const dlg = &fenetre;
    const bool parServeur = MailLivraison::configure();
    auto *infoBas = new QLabel(suivi.client.getNom());
    auto *btnAnnuler = mcBouton("Annuler", "annulerBas");
    auto *btnEnvoyer = mcBouton(parServeur ? "Envoyer l'e-mail" : "Envoyer par ma messagerie", "enregistrerBas");
    QVBoxLayout *pile = mcPage(fenetre, mcTaille(this, 760, 680), "Écrire à la boutique", action.pourquoi, "Boutique", infoBas,
                               {btnAnnuler, btnEnvoyer});
    if (QLabel *p = mcPastille(fenetre)) p->setText(Identifiant::formater("CLI", action.idClient));

    QFrame *carte = new QFrame;
    carte->setObjectName("carte");
    carte->setStyleSheet("QPlainTextEdit{background:white;border:1px solid #EAE2D5;border-radius:12px;padding:8px 10px;color:#16363A;"
                         "font-size:13px;selection-background-color:#E4EFEA;selection-color:#13878A;}"
                         "QPlainTextEdit:focus{border:1px solid #13878A;}");
    auto *v = new QVBoxLayout(carte);
    v->setContentsMargins(20, 16, 20, 18);
    v->setSpacing(8);
    auto *mail = new QLineEdit(suivi.client.getEmail().trimmed());
    mail->setPlaceholderText("adresse@boutique.tn");
    auto *sujet = new QLineEdit(Suivi::sujetMail(action));
    auto *texte = new QPlainTextEdit(Suivi::texteMail(action, suivi));
    texte->setMinimumHeight(240);
    v->addWidget(mcTexte("À", "libelle"));
    v->addWidget(mail);
    v->addWidget(mcTexte("Objet", "libelle"));
    v->addWidget(sujet);
    v->addWidget(mcTexte("Message", "libelle"));
    v->addWidget(texte, 1);
    if (action.ecritLe.isValid())
        v->addWidget(mcTexte(QString("Dernier contact pour cette raison : le %1").arg(action.ecritLe.toString("dd/MM/yyyy"))));
    pile->addWidget(carte, 1);

    connect(btnAnnuler, &QPushButton::clicked, dlg, &QDialog::reject);
    connect(btnEnvoyer, &QPushButton::clicked, dlg, [=] {
        if (!DevisUi::emailValide(mail->text().trimmed())) {
            Fenetre::warning(dlg, "E-mail", "Cette adresse e-mail n'est pas correcte.");
            mail->setFocus();
            return;
        }
        if (texte->toPlainText().trimmed().isEmpty()) {
            Fenetre::warning(dlg, "E-mail", "Le message est vide.");
            texte->setFocus();
            return;
        }
        dlg->accept();
    });
    if (mail->text().isEmpty()) mail->setFocus();
    if (dlg->exec() != QDialog::Accepted) return;

    const QString a = mail->text().trimmed(), objet = sujet->text().trimmed(), message = texte->toPlainText().trimmed();
    const QString id = action.idClient;
    const auto raison = action.raison;
    const auto note = [this, id, raison] {
        Suivi::noterRelance(id, raison);
        rafraichirClients();
    };
    if (!parServeur) {                         // pas d'envoi configuré dans l'application : la messagerie du PC
        QUrl lien;
        lien.setScheme("mailto");
        lien.setPath(a);
        QUrlQuery q;
        q.addQueryItem("subject", QString::fromLatin1(QUrl::toPercentEncoding(objet)));
        q.addQueryItem("body", QString::fromLatin1(QUrl::toPercentEncoding(message)));
        lien.setQuery(q);
        if (!QDesktopServices::openUrl(lien)) {
            Fenetre::warning(this, "E-mail", "Aucune messagerie n'est installée sur cet ordinateur.");
            return;
        }
        if (Fenetre::choisir(this, "E-mail", "Avez-vous envoyé l'e-mail depuis votre messagerie ?", {"Pas encore", "Oui, envoyé"},
                             Fenetre::Question, 1) == 1)
            note();
        return;
    }
    const QString corps = "<p>" + message.toHtmlEscaped().replace("\n\n", "</p><p>").replace("\n", "<br>") + "</p>";
    MailLivraison::envoyerMessage(this, a, objet, DevisUi::gabaritMail("ic_facture", objet.section(" : ", -1), corps), QString(), QString(),
                                  DevisUi::iconesMail(), [this, a, note](bool ok, const QString &erreur) {
        if (!ok) {
            Fenetre::warning(this, "E-mail non envoyé", erreur);
            return;
        }
        note();
        Fenetre::information(this, "E-mail envoyé", QString("Le message est parti à %1.").arg(a));
    });
}
