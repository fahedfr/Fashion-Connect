#include "equipementswindow.h"
#include "ui_equipementswindow.h"

#include <QAbstractButton>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QScrollBar>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace {

// Pastille du type : code court + couleur
struct StyleType { const char *code; const char *couleur; };

StyleType styleType(const QString &type)
{
    if (type == "Machine à coudre") return { "MAC", "#006B70" };
    if (type == "Surjeteuse")       return { "SUR", "#15999A" };
    if (type == "Brodeuse")         return { "BRO", "#FF751F" };
    if (type == "Fer à repasser")   return { "FER", "#C98A00" };
    if (type == "Table de coupe")   return { "TAB", "#4F7FB5" };
    return { "AUT", "#7C8087" };
}

// Badge d'état (mêmes teintes que les badges de la page Commandes)
QLabel *creerBadgeEtat(const QString &etat)
{
    QString fond = "#EEF0F2", couleur = "#5F6670";
    if (etat == "Fonctionnel")    { fond = "#E1F5EA"; couleur = "#1E8E5A"; }
    if (etat == "En maintenance") { fond = "#FFEBDD"; couleur = "#D9640F"; }
    if (etat == "En panne")       { fond = "#FDE3E3"; couleur = "#C0392B"; }

    auto *badge = new QLabel(QStringLiteral("● ") + etat);
    badge->setFixedHeight(22);
    badge->setStyleSheet(QString("background:%1;color:%2;border-radius:11px;"
                                 "padding:0 9px;font-size:11px;font-weight:bold;").arg(fond, couleur));
    return badge;
}

// Jours avant la prochaine maintenance (négatif = en retard)
int joursRestants(const Equipement &e)
{
    return QDate::currentDate().daysTo(e.derniereMaintenance.addDays(e.frequence));
}

// Couleur + texte de la jauge de maintenance
struct Jauge { QString couleur; QString texte; int valeur; };

Jauge jaugeMaintenance(const Equipement &e)
{
    if (e.etat == "Hors service")
        return { "#B7C2C4", "Aucune maintenance prévue", 0 };

    const int restant = joursRestants(e);
    const int ecoule = e.frequence - restant;
    const int valeur = std::clamp(ecoule * 100 / qMax(1, e.frequence), 0, 100);

    if (restant < 0)
        return { "#D63B3B", QString("Maintenance en retard de %1 j").arg(-restant), 100 };
    if (restant == 0)
        return { "#D63B3B", "Maintenance prévue aujourd'hui", 100 };
    if (restant <= 7)
        return { "#FF751F", QString("Maintenance dans %1 j").arg(restant), valeur };
    return { "#2E9E6B", QString("Prochaine maintenance dans %1 j").arg(restant), valeur };
}

QString pluriel(int n, const QString &singulier, const QString &plurielTexte)
{
    return QString("%1 %2").arg(n).arg(n > 1 ? plurielTexte : singulier);
}

} // namespace

EquipementsWindow::EquipementsWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::EquipementsWindow)
{
    ui->setupUi(this);

    // Only btnEquipements should look active; make the whole sidebar checkable.
    for (QAbstractButton *b : navButtons())
        b->setCheckable(true);

    // logo / vague / icônes posés sur la sidebar : ne pas bloquer les clics
    const auto labels = findChildren<QLabel *>();
    for (QLabel *l : labels)
        if (l->objectName().startsWith("icon"))
            l->setAttribute(Qt::WA_TransparentForMouseEvents);

    // Grille de cartes (3 colonnes) dans la zone qui défile
    ui->zoneCartes->viewport()->setAutoFillBackground(false);
    auto *colonne = new QVBoxLayout(ui->grilleCartes);
    colonne->setContentsMargins(6, 2, 12, 12);
    m_grille = new QGridLayout;
    m_grille->setSpacing(12);
    for (int c = 0; c < 3; ++c)
        m_grille->setColumnStretch(c, 1);
    colonne->addLayout(m_grille);
    colonne->addStretch();

    // Filtres par état
    const QList<QPair<QPushButton *, QString>> chips = {
        { ui->chipTous, QString() },              { ui->chipFonctionnel, "Fonctionnel" },
        { ui->chipMaintenance, "En maintenance" }, { ui->chipPanne, "En panne" },
        { ui->chipHorsService, "Hors service" },
    };
    for (const auto &chip : chips) {
        const QString etat = chip.second;
        connect(chip.first, &QPushButton::clicked, this, [this, etat] {
            m_filtreEtat = etat;
            afficherCartes();
        });
    }

    connect(ui->searchEquipement, &QLineEdit::textChanged, this, [this] { afficherCartes(); });
    connect(ui->comboTri, &QComboBox::currentIndexChanged, this, [this] { afficherCartes(); });

    // Aperçu "prochaine maintenance" de la fiche, mis à jour pendant la saisie
    connect(ui->dateMaintenance, &QDateEdit::dateChanged, this, [this] { majApercu(); });
    connect(ui->spinFrequence, &QSpinBox::valueChanged, this, [this] { majApercu(); });
    connect(ui->comboEtat, &QComboBox::currentIndexChanged, this, [this] { majApercu(); });

    chargerDonneesDemo();
    viderFiche();
    rafraichir();
}

EquipementsWindow::~EquipementsWindow()
{
    delete ui;
}

QList<QAbstractButton *> EquipementsWindow::navButtons() const
{
    return { ui->btnAccueil, ui->btnEmployes, ui->btnProduits, ui->btnCommandes,
             ui->btnClients, ui->btnFournisseurs, ui->btnEquipements };
}

// ---------- Données ----------

// Dates de maintenance relatives à aujourd'hui : l'alerte reste parlante quel que soit le jour de la démo.
void EquipementsWindow::chargerDonneesDemo()
{
    const QDate auj = QDate::currentDate();
    const auto ajouter = [this](const QString &nom, const QString &type, const QString &marque,
                                const QString &ns, const QDate &achat, double prix,
                                const QString &etat, const QDate &maintenance, int frequence) {
        m_equipements.append({ m_prochainId++, nom, type, marque, ns, achat, prix, etat, maintenance, frequence });
    };

    ajouter("Piqueuse plate 1", "Machine à coudre", "Juki", "JK-DDL8700-0412",
            QDate(2022, 3, 15), 1850.000, "Fonctionnel", auj.addDays(-67), 90);
    ajouter("Piqueuse plate 2", "Machine à coudre", "Brother", "BR-S7300A-1188",
            QDate(2023, 1, 20), 2100.500, "En panne", auj.addDays(-102), 90);
    ajouter("Surjeteuse 4 fils", "Surjeteuse", "Juki", "JK-MO6714-0077",
            QDate(2021, 9, 5), 1320.000, "Fonctionnel", auj.addDays(-55), 60);
    ajouter("Surjeteuse 5 fils", "Surjeteuse", "Siruba", "SR-747K-5521",
            QDate(2020, 11, 12), 1490.750, "En maintenance", auj.addDays(-2), 60);
    ajouter("Brodeuse 6 aiguilles", "Brodeuse", "Brother", "BR-PR680W-0031",
            QDate(2024, 4, 2), 8900.000, "Fonctionnel", auj.addDays(-22), 120);
    ajouter("Fer vapeur industriel", "Fer à repasser", "Silter", "ST-2005-8890",
            QDate(2022, 6, 18), 320.000, "Fonctionnel", auj.addDays(-176), 180);
    ajouter("Table de coupe 3 m", "Table de coupe", "Atelier Ben Salah", "TC-3000-0002",
            QDate(2019, 2, 25), 950.000, "Fonctionnel", auj.addDays(-300), 365);
    ajouter("Boutonnière automatique", "Autre", "Pfaff", "PF-3119-4407",
            QDate(2018, 10, 8), 2750.000, "Hors service", auj.addDays(-560), 90);
}

int EquipementsWindow::indexDe(int id) const
{
    for (int i = 0; i < m_equipements.size(); ++i)
        if (m_equipements[i].id == id)
            return i;
    return -1;
}

// ---------- Affichage ----------

void EquipementsWindow::rafraichir()
{
    majCompteurs();
    majAlerte();
    afficherCartes();
}

void EquipementsWindow::majCompteurs()
{
    const auto compter = [this](const QString &etat) {
        return std::count_if(m_equipements.cbegin(), m_equipements.cend(),
                             [&etat](const Equipement &e) { return e.etat == etat; });
    };
    ui->chipTous->setText(QString("Tous (%1)").arg(m_equipements.size()));
    ui->chipFonctionnel->setText(QString("Fonctionnel (%1)").arg(compter("Fonctionnel")));
    ui->chipMaintenance->setText(QString("En maintenance (%1)").arg(compter("En maintenance")));
    ui->chipPanne->setText(QString("En panne (%1)").arg(compter("En panne")));
    ui->chipHorsService->setText(QString("Hors service (%1)").arg(compter("Hors service")));
}

void EquipementsWindow::majAlerte()
{
    int bientot = 0, enRetard = 0;
    for (const Equipement &e : std::as_const(m_equipements)) {
        if (e.etat == "Hors service")
            continue;
        const int restant = joursRestants(e);
        if (restant < 0)
            ++enRetard;
        else if (restant <= 7)
            ++bientot;
    }

    const bool ok = bientot == 0 && enRetard == 0;
    if (ok) {
        ui->alertIcone->setText("✓");
        ui->alertTexte->setText(tr("<b>Toutes les machines sont à jour</b> · aucune maintenance à prévoir cette semaine"));
    } else {
        QStringList parties;
        if (bientot)
            parties << "<b>" + pluriel(bientot, tr("machine à entretenir"), tr("machines à entretenir")) + tr(" cette semaine</b>");
        if (enRetard)
            parties << "<b>" + pluriel(enRetard, tr("maintenance en retard"), tr("maintenances en retard")) + "</b>";
        ui->alertIcone->setText("⚠");
        ui->alertTexte->setText(parties.join(" · "));
    }
    ui->btnVoirAlerte->setVisible(!ok);

    // la couleur du bandeau dépend de la propriété "ok" (voir la feuille de style)
    ui->alertBar->setProperty("ok", ok);
    for (QWidget *w : { static_cast<QWidget *>(ui->alertBar), static_cast<QWidget *>(ui->alertIcone),
                        static_cast<QWidget *>(ui->alertTexte) }) {
        w->style()->unpolish(w);
        w->style()->polish(w);
    }
}

void EquipementsWindow::afficherCartes()
{
    // Vider la grille (deleteLater : on peut être appelé depuis le clic d'une carte)
    while (QLayoutItem *item = m_grille->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete item;
    }

    // Filtre (état + recherche)
    const QString texte = ui->searchEquipement->text().trimmed();
    QList<Equipement> liste;
    for (const Equipement &e : std::as_const(m_equipements)) {
        if (!m_filtreEtat.isEmpty() && e.etat != m_filtreEtat)
            continue;
        if (!texte.isEmpty()) {
            const bool trouve = e.nom.contains(texte, Qt::CaseInsensitive)
                             || e.type.contains(texte, Qt::CaseInsensitive)
                             || e.marque.contains(texte, Qt::CaseInsensitive)
                             || e.numeroSerie.contains(texte, Qt::CaseInsensitive)
                             || e.etat.contains(texte, Qt::CaseInsensitive);
            if (!trouve)
                continue;
        }
        liste.append(e);
    }

    // Tri
    switch (ui->comboTri->currentIndex()) {
    case 1: // maintenance la plus proche (hors service en dernier)
        std::stable_sort(liste.begin(), liste.end(), [](const Equipement &a, const Equipement &b) {
            const bool ha = a.etat == "Hors service", hb = b.etat == "Hors service";
            if (ha != hb)
                return hb;
            return joursRestants(a) < joursRestants(b);
        });
        break;
    case 2: // prix décroissant
        std::stable_sort(liste.begin(), liste.end(),
                         [](const Equipement &a, const Equipement &b) { return a.prix > b.prix; });
        break;
    case 3: // achat le plus récent
        std::stable_sort(liste.begin(), liste.end(),
                         [](const Equipement &a, const Equipement &b) { return a.dateAchat > b.dateAchat; });
        break;
    default: // nom
        std::stable_sort(liste.begin(), liste.end(), [](const Equipement &a, const Equipement &b) {
            return QString::localeAwareCompare(a.nom, b.nom) < 0;
        });
    }

    if (liste.isEmpty()) {
        auto *vide = new QLabel(tr("Aucun équipement ne correspond à votre recherche."));
        vide->setObjectName("carteVide");
        vide->setAlignment(Qt::AlignCenter);
        vide->setMinimumHeight(120);
        m_grille->addWidget(vide, 0, 0, 1, 3);
        return;
    }

    for (int i = 0; i < liste.size(); ++i)
        m_grille->addWidget(creerCarte(liste[i]), i / 3, i % 3);
}

QFrame *EquipementsWindow::creerCarte(const Equipement &e)
{
    auto *carte = new QFrame;
    carte->setObjectName("carte");
    carte->setProperty("selected", e.id == m_idSelectionne);
    carte->setProperty("idEquipement", e.id);
    carte->setAttribute(Qt::WA_Hover);
    carte->setCursor(Qt::PointingHandCursor);
    carte->setMinimumHeight(172);
    carte->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);   // 3 colonnes de même largeur
    carte->installEventFilter(this);

    auto *v = new QVBoxLayout(carte);
    v->setContentsMargins(14, 14, 14, 12);
    v->setSpacing(8);

    // Pastille du type + nom + marque / n° de série
    const StyleType st = styleType(e.type);
    auto *pastille = new QLabel(st.code);
    pastille->setFixedSize(40, 40);
    pastille->setAlignment(Qt::AlignCenter);
    pastille->setToolTip(e.type);
    pastille->setStyleSheet(QString("background:%1;color:white;border-radius:11px;"
                                    "font-size:11px;font-weight:bold;").arg(st.couleur));

    auto *nom = new QLabel(e.nom);
    nom->setObjectName("carteNom");
    nom->setWordWrap(true);
    auto *marque = new QLabel(e.marque.isEmpty() ? tr("Sans marque") : e.marque);
    marque->setObjectName("carteInfo");
    auto *serie = new QLabel(QStringLiteral("N° ") + e.numeroSerie);
    serie->setObjectName("carteInfo");

    auto *textes = new QVBoxLayout;
    textes->setSpacing(1);
    textes->addWidget(nom);
    textes->addWidget(marque);
    textes->addWidget(serie);
    auto *haut = new QHBoxLayout;
    haut->setSpacing(10);
    haut->addWidget(pastille, 0, Qt::AlignTop);
    haut->addLayout(textes, 1);
    v->addLayout(haut);

    // État + prix
    auto *prix = new QLabel(QLocale(QLocale::French).toString(e.prix, 'f', 3) + " DT");
    prix->setObjectName("cartePrix");
    auto *milieu = new QHBoxLayout;
    milieu->addWidget(creerBadgeEtat(e.etat));
    milieu->addStretch();
    milieu->addWidget(prix);
    v->addStretch();
    v->addLayout(milieu);

    // Jauge de maintenance
    const Jauge j = jaugeMaintenance(e);
    auto *barre = new QProgressBar;
    barre->setRange(0, 100);
    barre->setValue(j.valeur);
    barre->setTextVisible(false);
    barre->setFixedHeight(6);
    barre->setStyleSheet(QString("QProgressBar{background:#EAF3F4;border:none;border-radius:3px;}"
                                 "QProgressBar::chunk{background:%1;border-radius:3px;}").arg(j.couleur));
    auto *texteJauge = new QLabel(j.texte);
    texteJauge->setStyleSheet(QString("color:%1;font-size:11px;font-weight:bold;")
                                  .arg(j.couleur == "#B7C2C4" ? "#8A9799" : j.couleur));
    v->addWidget(barre);
    v->addWidget(texteJauge);

    return carte;
}

bool EquipementsWindow::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonRelease && obj->objectName() == "carte") {
        selectionner(obj->property("idEquipement").toInt());
        return true;
    }
    return QMainWindow::eventFilter(obj, event);
}

// ---------- Fiche ----------

void EquipementsWindow::selectionner(int id)
{
    const int i = indexDe(id);
    if (i < 0)
        return;
    m_idSelectionne = id;
    remplirFiche(m_equipements[i]);
    afficherCartes();   // met en évidence la carte choisie
}

void EquipementsWindow::remplirFiche(const Equipement &e)
{
    ui->editNom->setText(e.nom);
    ui->comboType->setCurrentText(e.type);
    ui->comboEtat->setCurrentText(e.etat);
    ui->editMarque->setText(e.marque);
    ui->editNumeroSerie->setText(e.numeroSerie);
    ui->dateAchat->setDate(e.dateAchat);
    ui->spinPrix->setValue(e.prix);
    ui->dateMaintenance->setDate(e.derniereMaintenance);
    ui->spinFrequence->setValue(e.frequence);
    majModeFiche();
    majApercu();
}

void EquipementsWindow::viderFiche()
{
    m_idSelectionne = -1;
    ui->editNom->clear();
    ui->comboType->setCurrentIndex(0);
    ui->comboEtat->setCurrentIndex(0);
    ui->editMarque->clear();
    ui->editNumeroSerie->clear();
    ui->dateAchat->setDate(QDate::currentDate());
    ui->spinPrix->setValue(0.0);
    ui->dateMaintenance->setDate(QDate::currentDate());
    ui->spinFrequence->setValue(90);
    majModeFiche();
    majApercu();
}

// Titre secondaire + boutons selon le mode (ajout ou modification)
void EquipementsWindow::majModeFiche()
{
    const bool edition = m_idSelectionne >= 0;
    ui->ficheMode->setStyleSheet(QString());
    ui->ficheMode->setText(edition ? tr("Équipement n° %1 · modification").arg(m_idSelectionne)
                                   : tr("Nouvel équipement"));
    ui->btnEnregistrer->setText(edition ? tr("Enregistrer les modifications") : tr("+  Ajouter l'équipement"));
    ui->btnSupprimer->setEnabled(edition);
}

void EquipementsWindow::majApercu()
{
    if (ui->comboEtat->currentText() == "Hors service") {
        ui->apercuMaintenance->setText(tr("Hors service : aucune maintenance n'est planifiée."));
        return;
    }
    const QDate prochaine = ui->dateMaintenance->date().addDays(ui->spinFrequence->value());
    const int restant = QDate::currentDate().daysTo(prochaine);

    QString couleur = "#2E9E6B", quand;
    if (restant < 0)       { couleur = "#D63B3B"; quand = tr("en retard de %1").arg(pluriel(-restant, "jour", "jours")); }
    else if (restant == 0) { couleur = "#D63B3B"; quand = tr("aujourd'hui"); }
    else if (restant <= 7) { couleur = "#FF751F"; quand = tr("dans %1").arg(pluriel(restant, "jour", "jours")); }
    else                   { quand = tr("dans %1").arg(pluriel(restant, "jour", "jours")); }

    ui->apercuMaintenance->setText(tr("Prochaine maintenance : <b>%1</b><br>"
                                      "<span style='color:%2;font-weight:bold;'>%3</span>")
                                       .arg(prochaine.toString("dd/MM/yyyy"), couleur, quand));
}

// Petit message de confirmation dans la fiche, qui s'efface tout seul
void EquipementsWindow::confirmer(const QString &message)
{
    ui->ficheMode->setStyleSheet("color:#1E8E5A;font-weight:bold;");
    ui->ficheMode->setText(QStringLiteral("✓ ") + message);
    QTimer::singleShot(2500, this, [this] { majModeFiche(); });
}

Equipement EquipementsWindow::lireFiche() const
{
    Equipement e;
    e.id = m_idSelectionne;
    e.nom = ui->editNom->text().trimmed();
    e.type = ui->comboType->currentText();
    e.etat = ui->comboEtat->currentText();
    e.marque = ui->editMarque->text().trimmed();
    e.numeroSerie = ui->editNumeroSerie->text().trimmed();
    e.dateAchat = ui->dateAchat->date();
    e.prix = ui->spinPrix->value();
    e.derniereMaintenance = ui->dateMaintenance->date();
    e.frequence = ui->spinFrequence->value();
    return e;
}

bool EquipementsWindow::ficheValide(const Equipement &e)
{
    const QDate auj = QDate::currentDate();
    QStringList erreurs;
    if (e.nom.isEmpty())
        erreurs << tr("Le nom est obligatoire.");
    else if (e.nom.size() < 2 || e.nom.size() > 50)
        erreurs << tr("Le nom doit contenir entre 2 et 50 caractères.");
    if (e.numeroSerie.isEmpty())
        erreurs << tr("Le numéro de série est obligatoire.");
    if (e.prix <= 0)
        erreurs << tr("Le prix d'achat doit être supérieur à 0 DT.");
    if (e.dateAchat > auj)
        erreurs << tr("La date d'achat ne peut pas être dans le futur.");
    if (e.derniereMaintenance < e.dateAchat)
        erreurs << tr("La dernière maintenance ne peut pas précéder la date d'achat.");
    if (e.derniereMaintenance > auj)
        erreurs << tr("La dernière maintenance ne peut pas être dans le futur.");
    if (e.frequence < 1 || e.frequence > 365)
        erreurs << tr("La fréquence doit être comprise entre 1 et 365 jours.");

    for (const Equipement &autre : std::as_const(m_equipements))
        if (autre.id != e.id && autre.numeroSerie.compare(e.numeroSerie, Qt::CaseInsensitive) == 0
            && !e.numeroSerie.isEmpty()) {
            erreurs << tr("Le numéro de série « %1 » est déjà utilisé par « %2 ».").arg(e.numeroSerie, autre.nom);
            break;
        }

    if (erreurs.isEmpty())
        return true;
    QMessageBox::warning(this, tr("Saisie invalide"),
                         tr("Corrigez les points suivants :\n\n• ") + erreurs.join("\n• "));
    return false;
}

// ---------- Actions ----------

void EquipementsWindow::on_btnNouveau_clicked()
{
    viderFiche();
    afficherCartes();
    ui->editNom->setFocus();
}

void EquipementsWindow::on_btnEnregistrer_clicked()
{
    Equipement e = lireFiche();
    if (!ficheValide(e))
        return;

    if (m_idSelectionne < 0) {
        e.id = m_prochainId++;
        m_equipements.append(e);
        m_idSelectionne = e.id;
        majModeFiche();
        rafraichir();
        confirmer(tr("Équipement ajouté"));
    } else {
        m_equipements[indexDe(e.id)] = e;
        rafraichir();
        confirmer(tr("Modifications enregistrées"));
    }
}

void EquipementsWindow::on_btnSupprimer_clicked()
{
    const int i = indexDe(m_idSelectionne);
    if (i < 0) {
        QMessageBox::warning(this, tr("Suppression"), tr("Sélectionnez d'abord un équipement."));
        return;
    }
    const auto reponse = QMessageBox::question(
        this, tr("Suppression"),
        tr("Supprimer définitivement « %1 » du parc machines ?").arg(m_equipements[i].nom),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (reponse != QMessageBox::Yes)
        return;

    m_equipements.removeAt(i);
    viderFiche();
    rafraichir();
    confirmer(tr("Équipement supprimé"));
}

void EquipementsWindow::on_btnVider_clicked()
{
    on_btnNouveau_clicked();
}

// "Voir les machines" : toutes les machines, les plus urgentes en premier
void EquipementsWindow::on_btnVoirAlerte_clicked()
{
    m_filtreEtat.clear();
    ui->chipTous->setChecked(true);
    ui->searchEquipement->clear();
    ui->comboTri->setCurrentIndex(1);
    afficherCartes();
    ui->zoneCartes->verticalScrollBar()->setValue(0);
}
