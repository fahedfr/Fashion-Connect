#include "employeswindow.h"
#include "ui_employeswindow.h"
#include "employedialogs.h"

#include <QAbstractButton>
#include <QCollator>
#include <QComboBox>
#include <QDate>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMap>
#include <QMenu>
#include <QMessageBox>
#include <QPair>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QProgressBar>
#include <QPushButton>
#include <QSet>
#include <QShowEvent>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTextDocument>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>

namespace {

struct CouleurStatut { const char *texte, *fond; };

CouleurStatut couleurStatut(const QString &statut)
{
    if (statut == QString::fromUtf8("Actif"))     return {"#1E8E5A", "#E3F6EC"};
    if (statut == QString::fromUtf8("En congé"))  return {"#C77A0A", "#FFF1DB"};
    return {"#C0392B", "#FBE4E1"};                                                    // Absent
}

QString sansAccents(const QString &s)
{
    const QString n = s.normalized(QString::NormalizationForm_D);
    QString r;
    for (QChar c : n)
        if (c.category() != QChar::Mark_NonSpacing) r += c;
    return r.toLower();
}

QPushButton *boutonDialogue(const QString &texte, const QString &nom)
{
    auto *b = new QPushButton(texte);
    b->setObjectName(nom);
    return b;
}

} // namespace

EmployesWindow::EmployesWindow(Authentification *auth, const QString &identifiant, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::EmployesWindow)
    , m_auth(auth)
    , m_user(identifiant)
{
    ui->setupUi(this);

    // Only btnEmployes is checkable in the .ui; make the whole sidebar behave the same.
    for (QAbstractButton *b : navButtons())
        b->setCheckable(true);

    // logo / vague / icônes posés sur la sidebar : ne pas bloquer les clics
    const auto labels = findChildren<QLabel *>();
    for (QLabel *l : labels)
        if (l->objectName().startsWith("icon"))
            l->setAttribute(Qt::WA_TransparentForMouseEvents);

    m_sousTitre = ui->pageSubtitle->text();

    // ---- tableau ----
    QTableWidget *t = ui->employeesTable;
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(42);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setShowGrid(false);
    QHeaderView *h = t->horizontalHeader();
    h->setSectionResizeMode(QHeaderView::Fixed);
    h->setStretchLastSection(false);
    const int largeurs[] = {44, 148, 134, 100, 84, 88, 114};   // total 712 = largeur utile (barre de défilement comprise)
    for (int c = 0; c < 7; ++c) t->setColumnWidth(c, largeurs[c]);
    h->setSectionsClickable(true);
    h->setSortIndicatorShown(true);
    h->setSortIndicator(0, Qt::AscendingOrder);
    connect(h, &QHeaderView::sectionClicked, this, [this](int c) { trier(c); });

    // ---- profil ----
    ui->profileButton->setCursor(Qt::PointingHandCursor);
    connect(ui->profileButton, &QPushButton::clicked, this, &EmployesWindow::menuProfil);

    // ---- recherche (les deux champs restent synchronisés) ----
    connect(ui->filterSearch, &QLineEdit::textChanged, this, [this](const QString &texte) {
        if (ui->topSearch->text() != texte) ui->topSearch->setText(texte);
        remplirTableau();
    });
    connect(ui->topSearch, &QLineEdit::textChanged, this, [this](const QString &texte) {
        if (ui->filterSearch->text() != texte) ui->filterSearch->setText(texte);
    });
    connect(ui->filterPoste, &QComboBox::currentIndexChanged, this, [this] { remplirTableau(); });
    connect(ui->filterStatut, &QComboBox::currentIndexChanged, this, [this] { remplirTableau(); });

    // ---- actions ----
    connect(ui->addButton, &QPushButton::clicked, this, &EmployesWindow::ajouter);
    connect(ui->btnAddEmployee, &QPushButton::clicked, this, &EmployesWindow::ajouter);
    connect(ui->btnPresence, &QPushButton::clicked, this, &EmployesWindow::afficherPresences);
    connect(ui->btnStats, &QPushButton::clicked, this, &EmployesWindow::afficherStatistiques);
    connect(ui->btnConnexions, &QPushButton::clicked, this, &EmployesWindow::afficherConnexions);
    connect(ui->btnExport, &QPushButton::clicked, this, &EmployesWindow::exporterPdf);
    ui->btnExport->setText(QString::fromUtf8("↓ PDF"));
    ui->btnExport->setToolTip(QString::fromUtf8("Exporter la liste affichée en PDF"));

    ui->filterStatut->clear();
    ui->filterStatut->addItem(QString::fromUtf8("Tous les statuts"));
    ui->filterStatut->addItems(Authentification::statuts());

    appliquerDroits();
    actualiser();
}

EmployesWindow::~EmployesWindow()
{
    delete ui;
}

QList<QAbstractButton *> EmployesWindow::navButtons() const
{
    return { ui->btnAccueil, ui->btnEmployes, ui->btnProduits, ui->btnCommandes,
             ui->btnClients, ui->btnFournisseurs, ui->btnEquipements };
}

void EmployesWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    appliquerDroits();
    actualiser();            // les données ont pu changer depuis la dernière visite
}

// =============================================================================
//  Droits du compte connecté
// =============================================================================
void EmployesWindow::appliquerDroits()
{
    const FicheEmploye *moi = m_auth->trouver(m_user);
    m_droit = moi ? m_auth->droit(*moi, M_EMPLOYES) : DROIT_AUCUN;
    if (moi) {
        // le bouton du bandeau est étroit : prénom + initiale du nom (nom complet en info-bulle)
        ui->profileButton->setText(moi->prenom + " " + moi->nom.left(1) + QString::fromUtf8(". ⌄"));
        ui->profileButton->setToolTip(moi->nomComplet() + " — " + moi->role);
    }

    const bool ecriture = peutEcrire();
    ui->addButton->setEnabled(ecriture);
    ui->btnAddEmployee->setEnabled(ecriture);
    const QString info = ecriture ? QString() : QString::fromUtf8("Lecture seule : vous n'avez pas le droit de modifier les employés.");
    ui->addButton->setToolTip(info);
    ui->btnAddEmployee->setToolTip(info);
    // seul l'administrateur (droit Complet sur Employés) voit qui est connecté
    ui->btnConnexions->setEnabled(ecriture);
    ui->btnConnexions->setToolTip(ecriture ? QString::fromUtf8("Voir qui est connecté, son rôle et son module")
                                           : QString::fromUtf8("Réservé au Responsable Employés"));
    ui->pageSubtitle->setText(ecriture ? m_sousTitre : m_sousTitre + QString::fromUtf8("  —  Lecture seule"));
}

void EmployesWindow::menuProfil()
{
    QMenu menu(this);
    const FicheEmploye *moi = m_auth->trouver(m_user);
    if (moi) {
        QAction *entete = menu.addAction(moi->role);
        entete->setEnabled(false);
        menu.addSeparator();
    }
    QAction *sortir = menu.addAction(QString::fromUtf8("Se déconnecter"));
    if (menu.exec(ui->profileButton->mapToGlobal(QPoint(0, ui->profileButton->height()))) == sortir)
        emit deconnexionDemandee();
}

// =============================================================================
//  Liste affichée : recherche + filtres + tri
// =============================================================================
QVector<FicheEmploye> EmployesWindow::listeAffichee() const
{
    const QString recherche = sansAccents(ui->filterSearch->text().trimmed());
    const bool tousPostes = ui->filterPoste->currentIndex() <= 0;
    const bool tousStatuts = ui->filterStatut->currentIndex() <= 0;
    const QString poste = ui->filterPoste->currentText();
    const QString statut = ui->filterStatut->currentText();

    QVector<FicheEmploye> v;
    for (const FicheEmploye &f : m_auth->employes()) {
        if (!tousPostes && f.poste != poste) continue;
        if (!tousStatuts && f.statut != statut) continue;
        if (!recherche.isEmpty()) {
            const QString cible = sansAccents(QStringLiteral("%1 %2 %3 %4 %5 %6 %7 %8 %9")
                .arg(f.id).arg(f.nom, f.prenom, f.poste, f.departement, f.telephone, f.email, f.identifiant, f.statut));
            if (!cible.contains(recherche)) continue;
        }
        v.append(f);
    }

    QCollator coll;
    coll.setCaseSensitivity(Qt::CaseInsensitive);
    const int col = m_triColonne;
    const bool asc = m_triCroissant;
    std::stable_sort(v.begin(), v.end(), [&](const FicheEmploye &a, const FicheEmploye &b) {
        int r = 0;
        switch (col) {
        case 0: r = a.id - b.id; break;
        case 1: r = coll.compare(a.nom + " " + a.prenom, b.nom + " " + b.prenom); break;
        case 2: r = coll.compare(a.poste, b.poste); break;
        case 3: r = coll.compare(a.departement, b.departement); break;
        case 4: r = coll.compare(a.telephone, b.telephone); break;
        case 5: r = coll.compare(a.statut, b.statut); break;
        default: break;
        }
        return asc ? r < 0 : r > 0;
    });
    return v;
}

void EmployesWindow::trier(int colonne)
{
    if (colonne < 0 || colonne > 5) return;          // « Actions » ne se trie pas
    if (colonne == m_triColonne) m_triCroissant = !m_triCroissant;   // 2e clic : ordre inversé
    else { m_triColonne = colonne; m_triCroissant = true; }
    ui->employeesTable->horizontalHeader()->setSortIndicator(m_triColonne,
        m_triCroissant ? Qt::AscendingOrder : Qt::DescendingOrder);
    remplirTableau();
}

void EmployesWindow::remplirFiltres()
{
    // la liste des postes suit les données (un poste ajouté apparaît, un poste sans employé disparaît)
    const QString courant = ui->filterPoste->currentIndex() > 0 ? ui->filterPoste->currentText() : QString();
    QStringList postes;
    for (const FicheEmploye &f : m_auth->employes())
        if (!f.poste.isEmpty() && !postes.contains(f.poste, Qt::CaseSensitive)) postes << f.poste;
    QCollator coll;
    std::sort(postes.begin(), postes.end(), [&](const QString &a, const QString &b) { return coll.compare(a, b) < 0; });

    ui->filterPoste->blockSignals(true);
    ui->filterPoste->clear();
    ui->filterPoste->addItem(QString::fromUtf8("Tous les postes"));
    ui->filterPoste->addItems(postes);
    const int idx = courant.isEmpty() ? 0 : ui->filterPoste->findText(courant);
    ui->filterPoste->setCurrentIndex(idx < 0 ? 0 : idx);
    ui->filterPoste->blockSignals(false);
}

void EmployesWindow::actualiser()
{
    remplirFiltres();
    remplirTableau();
}

void EmployesWindow::remplirTableau()
{
    QTableWidget *t = ui->employeesTable;
    const QVector<FicheEmploye> liste = listeAffichee();
    const int total = m_auth->employes().size();

    t->setUpdatesEnabled(false);
    t->clearContents();
    t->setRowCount(liste.size());

    int ligneSurbrillance = -1;
    for (int r = 0; r < liste.size(); ++r) {
        const FicheEmploye &f = liste[r];
        auto cellule = [&](int c, const QString &texte) {
            auto *it = new QTableWidgetItem(texte);
            it->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
            it->setData(Qt::UserRole, f.identifiant);
            t->setItem(r, c, it);
            return it;
        };
        cellule(0, QString::number(f.id));
        QTableWidgetItem *nom = cellule(1, f.nomComplet() + (f.bloque ? QString::fromUtf8("  🔒") : QString()));
        if (f.bloque) nom->setToolTip(QString::fromUtf8("Compte bloqué après %1 échecs de connexion").arg(Authentification::ESSAIS_MAX));
        cellule(2, f.poste);
        cellule(3, f.departement);
        cellule(4, f.telephone);
        cellule(5, QString());       // le badge de statut est posé en cellule widget
        cellule(6, QString());       // les boutons d'action aussi

        // badge de statut
        const CouleurStatut cs = couleurStatut(f.statut);
        auto *badge = new QLabel(f.statut);
        badge->setAlignment(Qt::AlignCenter);
        badge->setStyleSheet(QStringLiteral("background:%1; color:%2; border-radius:10px; font-size:12px; font-weight:700; padding:3px 8px;")
                             .arg(cs.fond, cs.texte));
        auto *conteneurBadge = new QWidget;
        auto *hb = new QHBoxLayout(conteneurBadge);
        hb->setContentsMargins(4, 8, 4, 8);
        hb->addWidget(badge);
        t->setCellWidget(r, 5, conteneurBadge);

        // actions : consulter / modifier / supprimer
        auto *actions = new QWidget;
        auto *ha = new QHBoxLayout(actions);
        ha->setContentsMargins(4, 0, 4, 0);
        ha->setSpacing(2);
        auto bouton = [&](const char *icone, const QString &info, bool actif) {
            auto *b = new QToolButton;
            b->setIcon(QIcon(QString(":/icons/%1").arg(icone)));
            b->setIconSize(QSize(18, 18));
            b->setAutoRaise(true);
            b->setCursor(Qt::PointingHandCursor);
            b->setToolTip(info);
            b->setEnabled(actif);
            ha->addWidget(b);
            return b;
        };
        const QString ident = f.identifiant;
        connect(bouton("a_eye.png", QString::fromUtf8("Consulter la fiche"), true), &QToolButton::clicked, this,
                [this, ident] { consulter(ident); });
        connect(bouton("a_edit.png", peutEcrire() ? QString::fromUtf8("Modifier") : QString::fromUtf8("Lecture seule"), peutEcrire()),
                &QToolButton::clicked, this, [this, ident] { modifier(ident); });
        connect(bouton("a_trash.png", peutEcrire() ? QString::fromUtf8("Supprimer") : QString::fromUtf8("Lecture seule"), peutEcrire()),
                &QToolButton::clicked, this, [this, ident] { supprimer(ident); });
        t->setCellWidget(r, 6, actions);

        if (!m_surbrillance.isEmpty() && f.identifiant == m_surbrillance) {
            ligneSurbrillance = r;
            for (int c = 0; c < 7; ++c) t->item(r, c)->setBackground(QColor("#D6F2E3"));
        }
    }
    t->setUpdatesEnabled(true);

    if (ligneSurbrillance >= 0) {
        t->scrollToItem(t->item(ligneSurbrillance, 1));
        m_surbrillance.clear();                       // la ligne reste verte ~2 s puis la liste est redessinée
        QTimer::singleShot(2200, this, [this] { remplirTableau(); });
    }

    // compteurs
    ui->statValue->setText(QString::number(total));
    if (liste.isEmpty())
        ui->emptyLabel->setText(total == 0 ? QString::fromUtf8("Aucun employé enregistré")
                                           : QString::fromUtf8("Aucun employé ne correspond à la recherche  (0 sur %1)").arg(total));
    else
        ui->emptyLabel->setText(QString::fromUtf8("Affichage de 1 à %1 sur %2 employés").arg(liste.size()).arg(total));
}

// =============================================================================
//  Ajouter / consulter / modifier / supprimer
// =============================================================================
void EmployesWindow::ajouter()
{
    if (!peutEcrire()) { afficherMessage(this, QString::fromUtf8("Lecture seule : ajout non autorisé."), false); return; }
    const FicheEmploye *moi = m_auth->trouver(m_user);
    const bool reglerDroits = moi && moi->role == Authentification::roleAdministrateur();

    EmployeDialog d(EmployeDialog::Ajout, FicheEmploye(), *m_auth, reglerDroits, this);
    if (d.exec() != QDialog::Accepted) return;

    const FicheEmploye f = d.fiche();
    if (!m_auth->ajouter(f, d.motDePasse())) {
        afficherMessage(this, QString::fromUtf8("Ajout impossible : identifiant ou e-mail déjà utilisé."), false);
        return;
    }
    m_surbrillance = f.identifiant;
    ui->filterSearch->clear();
    ui->filterStatut->setCurrentIndex(0);
    actualiser();
    ui->filterPoste->setCurrentIndex(0);
    afficherMessage(this, QString::fromUtf8("Employé ajouté avec succès"));
}

void EmployesWindow::consulter(const QString &identifiant)
{
    const FicheEmploye *f = m_auth->trouver(identifiant);
    if (!f) return;
    EmployeDialog d(EmployeDialog::Consultation, *f, *m_auth, false, this);
    d.exec();
}

void EmployesWindow::modifier(const QString &identifiant)
{
    if (!peutEcrire()) { afficherMessage(this, QString::fromUtf8("Lecture seule : modification non autorisée."), false); return; }
    const FicheEmploye *cible = m_auth->trouver(identifiant);
    if (!cible) return;
    const FicheEmploye avant = *cible;
    const FicheEmploye *moi = m_auth->trouver(m_user);
    const bool soiMeme = (avant.identifiant.compare(m_user, Qt::CaseInsensitive) == 0);
    const bool reglerDroits = moi && moi->role == Authentification::roleAdministrateur() && !soiMeme;

    EmployeDialog d(EmployeDialog::Modification, avant, *m_auth, reglerDroits, this);
    if (soiMeme) d.bloquerIdentifiant();
    if (d.exec() != QDialog::Accepted) return;

    FicheEmploye nouvelle = d.fiche();
    if (soiMeme) { nouvelle.role = avant.role; nouvelle.droits = avant.droits; nouvelle.identifiant = avant.identifiant; }
    // protection : on ne retire pas le dernier responsable des employés
    if (avant.role == Authentification::roleAdministrateur() && nouvelle.role != avant.role
            && m_auth->nombreAdministrateurs() <= 1) {
        afficherMessage(this, QString::fromUtf8("Impossible : c'est le dernier responsable des employés."), false);
        return;
    }
    if (!m_auth->modifier(avant.identifiant, nouvelle, d.motDePasse())) {
        afficherMessage(this, QString::fromUtf8("Modification impossible : identifiant ou e-mail déjà utilisé."), false);
        return;
    }
    m_surbrillance = nouvelle.identifiant;
    appliquerDroits();
    actualiser();
    afficherMessage(this, QString::fromUtf8("Employé modifié avec succès"));
}

void EmployesWindow::supprimer(const QString &identifiant)
{
    if (!peutEcrire()) { afficherMessage(this, QString::fromUtf8("Lecture seule : suppression non autorisée."), false); return; }
    const FicheEmploye *cible = m_auth->trouver(identifiant);
    if (!cible) return;

    if (cible->identifiant.compare(m_user, Qt::CaseInsensitive) == 0) {
        afficherMessage(this, QString::fromUtf8("Vous ne pouvez pas supprimer votre propre compte."), false);
        return;
    }
    if (cible->role == Authentification::roleAdministrateur() && m_auth->nombreAdministrateurs() <= 1) {
        afficherMessage(this, QString::fromUtf8("Impossible : c'est le dernier responsable des employés."), false);
        return;
    }

    QMessageBox confirmation(QMessageBox::Warning, QString::fromUtf8("Supprimer l'employé"),
                             QString::fromUtf8("Supprimer définitivement <b>%1</b> ?<br>Sa fiche et son compte de connexion seront effacés.")
                                 .arg(cible->nomComplet().toHtmlEscaped()),
                             QMessageBox::NoButton, this);
    QPushButton *oui = confirmation.addButton(QString::fromUtf8("Supprimer"), QMessageBox::DestructiveRole);
    confirmation.addButton(QString::fromUtf8("Annuler"), QMessageBox::RejectRole);
    confirmation.exec();
    if (confirmation.clickedButton() != oui) return;

    if (m_auth->supprimer(identifiant)) {
        actualiser();
        afficherMessage(this, QString::fromUtf8("Employé supprimé"));
    }
}

// =============================================================================
//  Présences
// =============================================================================
void EmployesWindow::afficherPresences()
{
    QDialog d(this);
    d.setStyleSheet(styleDialogue());
    d.setWindowTitle(QString::fromUtf8("Présences"));
    d.setMinimumSize(560, 460);

    int presents = 0;
    const auto &tous = m_auth->employes();
    for (const FicheEmploye &f : tous) presents += (f.statut == QString::fromUtf8("Actif")) ? 1 : 0;

    auto *v = new QVBoxLayout(&d);
    v->setContentsMargins(22, 18, 22, 16);
    auto *titre = new QLabel(QString::fromUtf8("Présences du jour")); titre->setObjectName("titre");
    auto *resume = new QLabel(QString::fromUtf8("<b>%1</b> présent(s) sur <b>%2</b> employé(s)  —  %3")
                              .arg(presents).arg(tous.size()).arg(QLocale().toString(QDate::currentDate(), QLocale::LongFormat)));
    resume->setObjectName("sousTitre");
    v->addWidget(titre);
    v->addWidget(resume);

    auto *tab = new QTableWidget(tous.size(), 3);
    tab->setHorizontalHeaderLabels({"Employé", "Poste", "Statut"});
    tab->verticalHeader()->setVisible(false);
    tab->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tab->setSelectionMode(QAbstractItemView::NoSelection);
    tab->horizontalHeader()->setStretchLastSection(true);
    tab->setColumnWidth(0, 200);
    tab->setColumnWidth(1, 170);
    tab->setAlternatingRowColors(true);

    // présents d'abord, puis en congé, puis absents
    QVector<FicheEmploye> tries = tous;
    const QStringList ordre = Authentification::statuts();
    std::stable_sort(tries.begin(), tries.end(), [&](const FicheEmploye &a, const FicheEmploye &b) {
        return ordre.indexOf(a.statut) < ordre.indexOf(b.statut);
    });
    for (int r = 0; r < tries.size(); ++r) {
        const CouleurStatut cs = couleurStatut(tries[r].statut);
        tab->setItem(r, 0, new QTableWidgetItem(tries[r].nomComplet()));
        tab->setItem(r, 1, new QTableWidgetItem(tries[r].poste));
        auto *st = new QTableWidgetItem(tries[r].statut);
        st->setForeground(QColor(cs.texte));
        QFont f = st->font(); f.setBold(true); st->setFont(f);
        tab->setItem(r, 2, st);
    }
    v->addWidget(tab, 1);
    auto *fermer = boutonDialogue("Fermer", "secondaire");
    QObject::connect(fermer, &QPushButton::clicked, &d, &QDialog::accept);
    auto *bas = new QHBoxLayout; bas->addStretch(1); bas->addWidget(fermer);
    v->addLayout(bas);
    d.exec();
}

// =============================================================================
//  Connexions : qui est entré, avec quel rôle (responsable de quoi), sur quel module
// =============================================================================
void EmployesWindow::afficherConnexions()
{
    QDialog d(this);
    d.setStyleSheet(styleDialogue());
    d.setWindowTitle(QString::fromUtf8("Connexions"));
    d.setMinimumSize(900, 480);

    auto *v = new QVBoxLayout(&d);
    v->setContentsMargins(22, 18, 22, 16);
    auto *titre = new QLabel(QString::fromUtf8("Qui est connecté ?")); titre->setObjectName("titre");
    auto *resume = new QLabel; resume->setObjectName("sousTitre");
    v->addWidget(titre);
    v->addWidget(resume);

    auto *tab = new QTableWidget(0, 6);
    tab->setHorizontalHeaderLabels({QString::fromUtf8("Employé"), QString::fromUtf8("Identifiant"),
                                    QString::fromUtf8("Responsable de"), QString::fromUtf8("Module"),
                                    QString::fromUtf8("Connecté depuis"), QString::fromUtf8("État")});
    tab->verticalHeader()->setVisible(false);
    tab->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tab->setSelectionMode(QAbstractItemView::NoSelection);
    tab->setAlternatingRowColors(true);
    tab->horizontalHeader()->setStretchLastSection(true);
    const int largeurs[] = {170, 110, 170, 120, 150};
    for (int c = 0; c < 5; ++c) tab->setColumnWidth(c, largeurs[c]);
    v->addWidget(tab, 1);

    // Le tableau se remplit à l'ouverture puis toutes les 5 secondes (connexions et déconnexions en direct)
    auto remplir = [this, tab, resume] {
        QVector<SessionConnexion> s = m_auth->sessions();
        std::stable_sort(s.begin(), s.end(), [](const SessionConnexion &a, const SessionConnexion &b) {
            if (a.enLigne != b.enLigne) return a.enLigne;      // les comptes en ligne d'abord
            return a.debut > b.debut;                          // puis les plus récents
        });

        QSet<QString> vus;
        QVector<SessionConnexion> lignes;                      // une ligne par compte
        for (const SessionConnexion &x : std::as_const(s))
            if (!vus.contains(x.identifiant)) { vus.insert(x.identifiant); lignes.append(x); }

        int enLigne = 0;
        for (const SessionConnexion &x : std::as_const(lignes)) enLigne += x.enLigne ? 1 : 0;
        resume->setText(QString::fromUtf8("<b>%1</b> compte(s) en ligne  —  <b>%2</b> compte(s) connecté(s) au moins une fois")
                        .arg(enLigne).arg(lignes.size()));

        tab->setRowCount(lignes.size());
        for (int r = 0; r < lignes.size(); ++r) {
            const SessionConnexion &x = lignes[r];
            tab->setItem(r, 0, new QTableWidgetItem(x.nomComplet));
            tab->setItem(r, 1, new QTableWidgetItem(x.identifiant));
            tab->setItem(r, 2, new QTableWidgetItem(x.role));
            tab->setItem(r, 3, new QTableWidgetItem(x.moduleNom));
            tab->setItem(r, 4, new QTableWidgetItem(x.debut.toLocalTime().toString("dd/MM/yyyy  HH:mm")));

            QString etat;
            QColor couleur("#6D8083");
            if (x.enLigne) { etat = QString::fromUtf8("● En ligne"); couleur = QColor("#1E8E5A"); }
            else if (x.fin.isValid()) etat = QString::fromUtf8("Déconnecté à %1").arg(x.fin.toLocalTime().toString("HH:mm"));
            else etat = QString::fromUtf8("Déconnecté (session interrompue)");
            auto *it = new QTableWidgetItem(etat);
            it->setForeground(couleur);
            QFont f = it->font(); f.setBold(x.enLigne); it->setFont(f);
            tab->setItem(r, 5, it);
        }
    };
    remplir();

    auto *minuteur = new QTimer(&d);
    QObject::connect(minuteur, &QTimer::timeout, &d, remplir);
    minuteur->start(5000);

    auto *fermer = boutonDialogue("Fermer", "secondaire");
    QObject::connect(fermer, &QPushButton::clicked, &d, &QDialog::accept);
    auto *bas = new QHBoxLayout; bas->addStretch(1); bas->addWidget(fermer);
    v->addLayout(bas);
    d.exec();
}

// =============================================================================
//  Statistiques (calculées sur la vraie liste)
// =============================================================================
void EmployesWindow::afficherStatistiques()
{
    const auto &tous = m_auth->employes();
    const int total = tous.size();
    QMap<QString, int> parStatut, parDepartement;
    for (const QString &s : Authentification::statuts()) parStatut[s] = 0;
    for (const FicheEmploye &f : tous) { parStatut[f.statut]++; parDepartement[f.departement]++; }
    // les statuts gardent leur ordre logique (Actif, En congé, Absent), les départements l'ordre alphabétique
    QList<QPair<QString, int>> listeStatuts, listeDepartements;
    for (const QString &s : Authentification::statuts()) listeStatuts.append({s, parStatut.value(s)});
    for (auto it = parDepartement.cbegin(); it != parDepartement.cend(); ++it) listeDepartements.append({it.key(), it.value()});

    QDialog d(this);
    d.setStyleSheet(styleDialogue());
    d.setWindowTitle(QString::fromUtf8("Statistiques des employés"));
    d.setMinimumWidth(560);
    auto *v = new QVBoxLayout(&d);
    v->setContentsMargins(22, 18, 22, 16);
    v->setSpacing(8);
    auto *titre = new QLabel(QString::fromUtf8("Statistiques des employés")); titre->setObjectName("titre");
    v->addWidget(titre);

    auto *cartes = new QHBoxLayout;
    auto carte = [&](const QString &libelle, int valeur, const char *couleur) {
        auto *c = new QLabel(QStringLiteral("<div style='font-size:26px; font-weight:800; color:%1;'>%2</div>"
                                            "<div style='font-size:12px; color:#6C7E91;'>%3</div>")
                             .arg(couleur).arg(valeur).arg(libelle));
        c->setAlignment(Qt::AlignCenter);
        c->setStyleSheet("background:#FFFFFF; border:1px solid #D5E5E6; border-radius:10px; padding:10px;");
        cartes->addWidget(c);
    };
    carte(QString::fromUtf8("Effectif"), total, "#167B7D");
    carte(QString::fromUtf8("Actifs"), parStatut[QString::fromUtf8("Actif")], "#1E8E5A");
    carte(QString::fromUtf8("En congé"), parStatut[QString::fromUtf8("En congé")], "#C77A0A");
    carte(QString::fromUtf8("Absents"), parStatut[QString::fromUtf8("Absent")], "#C0392B");
    carte(QString::fromUtf8("Comptes bloqués"), m_auth->nombreComptesBloques(), "#7A3FA0");
    v->addLayout(cartes);

    auto barres = [&](const QString &titreSection, const QList<QPair<QString, int>> &donnees, const char *couleur) {
        auto *l = new QLabel(titreSection); l->setObjectName("champ");
        l->setStyleSheet("font-size:13px; font-weight:700; color:#167B7D; margin-top:8px;");
        v->addWidget(l);
        for (const auto &entree : donnees) {
            auto *ligne = new QHBoxLayout;
            auto *nom = new QLabel(entree.first); nom->setMinimumWidth(130);
            auto *barre = new QProgressBar;
            barre->setRange(0, qMax(1, total));
            barre->setValue(entree.second);
            barre->setTextVisible(false);
            barre->setFixedHeight(14);
            barre->setStyleSheet(QStringLiteral("QProgressBar { background:#E7EFF0; border:none; border-radius:7px; }"
                                                "QProgressBar::chunk { background:%1; border-radius:7px; }").arg(couleur));
            const int pct = total ? qRound(100.0 * entree.second / total) : 0;
            auto *val = new QLabel(QStringLiteral("%1  (%2 %)").arg(entree.second).arg(pct)); val->setMinimumWidth(80);
            ligne->addWidget(nom);
            ligne->addWidget(barre, 1);
            ligne->addWidget(val);
            v->addLayout(ligne);
        }
    };
    barres(QString::fromUtf8("Répartition par statut"), listeStatuts, "#269793");
    barres(QString::fromUtf8("Répartition par département"), listeDepartements, "#E58A1F");

    auto *fermer = boutonDialogue("Fermer", "secondaire");
    QObject::connect(fermer, &QPushButton::clicked, &d, &QDialog::accept);
    auto *bas = new QHBoxLayout; bas->addStretch(1); bas->addWidget(fermer);
    v->addSpacing(6);
    v->addLayout(bas);
    d.exec();
}

// =============================================================================
//  Export PDF : la liste telle qu'elle est affichée (recherche, filtres et tri compris)
// =============================================================================
void EmployesWindow::exporterPdf()
{
    const QVector<FicheEmploye> liste = listeAffichee();
    if (liste.isEmpty()) {
        afficherMessage(this, QString::fromUtf8("Aucun employé à exporter."), false);
        return;
    }
    const QString dossier = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString proposition = QDir(dossier).filePath(
        QStringLiteral("Liste_employes_%1.pdf").arg(QDate::currentDate().toString("yyyy-MM-dd")));
    QString chemin = QFileDialog::getSaveFileName(this, QString::fromUtf8("Exporter la liste des employés"),
                                                  proposition, "PDF (*.pdf)");
    if (chemin.isEmpty()) return;
    if (!chemin.endsWith(".pdf", Qt::CaseInsensitive)) chemin += ".pdf";

    // critères affichés dans l'en-tête
    QStringList criteres;
    if (!ui->filterSearch->text().trimmed().isEmpty()) criteres << QString::fromUtf8("recherche « %1 »").arg(ui->filterSearch->text().trimmed().toHtmlEscaped());
    if (ui->filterPoste->currentIndex() > 0) criteres << QString::fromUtf8("poste : %1").arg(ui->filterPoste->currentText().toHtmlEscaped());
    if (ui->filterStatut->currentIndex() > 0) criteres << QString::fromUtf8("statut : %1").arg(ui->filterStatut->currentText());
    static const char *noms[] = {"ID", "Nom", "Poste", "Département", "Téléphone", "Statut"};
    criteres << QString::fromUtf8("tri : %1 (%2)").arg(QString::fromUtf8(noms[m_triColonne]),
                                                     m_triCroissant ? QString::fromUtf8("croissant") : QString::fromUtf8("décroissant"));
    const FicheEmploye *moi = m_auth->trouver(m_user);

    QString html = QString::fromUtf8(
        "<html><body style='font-family:Arial; color:#164F55;'>"
        "<h2 style='color:#167B7D; margin-bottom:2px;'>Dar el san3aa — Liste des employés</h2>"
        "<p style='color:#6C7E91; font-size:9pt; margin-top:0;'>Édité le %1 par %2 &nbsp;|&nbsp; %3 employé(s) sur %4 &nbsp;|&nbsp; %5</p>"
        "<table width='100%' cellspacing='0' cellpadding='6' style='border-collapse:collapse; font-size:9pt;'>"
        "<tr style='background:#269793; color:white; font-weight:bold;'>"
        "<td>ID</td><td>Nom complet</td><td>Poste</td><td>Département</td><td>Téléphone</td><td>E-mail</td><td>Statut</td></tr>")
        .arg(QDate::currentDate().toString("dd/MM/yyyy"),
             moi ? moi->nomComplet().toHtmlEscaped() : QString(),
             QString::number(liste.size()), QString::number(m_auth->employes().size()), criteres.join(" ; "));
    int n = 0;
    for (const FicheEmploye &f : liste) {
        const CouleurStatut cs = couleurStatut(f.statut);
        html += QStringLiteral("<tr style='background:%1;'><td>%2</td><td>%3</td><td>%4</td><td>%5</td><td>%6</td><td>%7</td>"
                               "<td style='color:%8; font-weight:bold;'>%9</td></tr>")
                    .arg(n++ % 2 ? "#F1FAFA" : "#FFFFFF")
                    .arg(f.id)
                    .arg(f.nomComplet().toHtmlEscaped(), f.poste.toHtmlEscaped(), f.departement.toHtmlEscaped(),
                         f.telephone, f.email.toHtmlEscaped(), cs.texte, f.statut);
    }
    html += "</table></body></html>";

    QPdfWriter pdf(chemin);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageOrientation(QPageLayout::Landscape);
    pdf.setPageMargins(QMarginsF(12, 12, 12, 12), QPageLayout::Millimeter);
    pdf.setTitle(QString::fromUtf8("Liste des employés"));
    QTextDocument doc;
    doc.setHtml(html);
    doc.print(&pdf);

    afficherMessage(this, QString::fromUtf8("PDF enregistré : %1").arg(QFileInfo(chemin).fileName()));
}
