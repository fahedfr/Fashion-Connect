#include "employedialogs.h"

#include <QComboBox>
#include <QDateEdit>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSequentialAnimationGroup>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

// =============================================================================
//  Style commun
// =============================================================================
QString styleDialogue()
{
    return QStringLiteral(R"(
QDialog { background:#F7FBFB; }
QLabel { color:#164F55; font-size:13px; background:transparent; }
QLabel#titre { font-size:20px; font-weight:700; color:#167B7D; }
QLabel#sousTitre { color:#6C7E91; font-size:12px; }
QLabel#champ { color:#4A6572; font-size:12px; font-weight:600; }
QLabel#erreur { color:#C0392B; font-weight:600; font-size:12px; }
QLabel#info { background:#E8F6F5; border:1px solid #BFE3E1; border-radius:8px; padding:8px 10px; color:#164F55; }
QGroupBox { border:1px solid #D5E5E6; border-radius:10px; margin-top:12px; padding:14px 10px 8px 10px;
            background:#FFFFFF; font-weight:700; color:#167B7D; }
QGroupBox::title { subcontrol-origin:margin; left:12px; padding:0 6px; }
QLineEdit, QComboBox, QDateEdit {
    background:#FFFFFF; border:1px solid #CDD8E2; border-radius:8px; padding:6px 10px;
    color:#314B59; font-size:13px; min-height:20px; }
QLineEdit:focus, QComboBox:focus, QDateEdit:focus { border:2px solid #238F91; }
QLineEdit:disabled, QComboBox:disabled, QDateEdit:disabled { background:#EEF3F4; color:#7C8D98; }
QComboBox::drop-down { border:none; width:24px; }
QLineEdit[err="true"], QComboBox[err="true"], QDateEdit[err="true"] { border:2px solid #D64545; }   /* après :focus pour l'emporter */
QPushButton { border-radius:8px; padding:8px 18px; font-size:13px; font-weight:600; }
QPushButton#primaire { background:#269793; color:#FFFFFF; border:none; }
QPushButton#primaire:hover { background:#20847F; }
QPushButton#primaire:disabled { background:#A9CFCD; }
QPushButton#secondaire { background:#FFFFFF; color:#19767B; border:1px solid #BFD9DA; }
QPushButton#secondaire:hover { background:#EAF6F6; }
QPushButton#oeil { background:transparent; border:none; color:#687A8E; font-size:17px; padding:0; }
QPushButton#oeil:checked { color:#E58A1F; }
)");
}

// =============================================================================
//  Message animé
// =============================================================================
void afficherMessage(QWidget *fenetre, const QString &texte, bool succes)
{
    if (!fenetre) return;
    QWidget *haut = fenetre->window();
    auto *l = new QLabel(texte, haut);
    l->setAttribute(Qt::WA_TransparentForMouseEvents);
    l->setAlignment(Qt::AlignCenter);
    l->setStyleSheet(QStringLiteral(
        "QLabel { background:%1; color:white; border-radius:12px; padding:12px 26px; font-size:14px; font-weight:700; }")
        .arg(succes ? "#269793" : "#C0392B"));
    l->adjustSize();
    l->move((haut->width() - l->width()) / 2, 18);
    l->show();
    l->raise();

    auto *fx = new QGraphicsOpacityEffect(l);
    l->setGraphicsEffect(fx);
    auto *groupe = new QSequentialAnimationGroup(l);
    auto *entree = new QPropertyAnimation(fx, "opacity");
    entree->setDuration(220); entree->setStartValue(0.0); entree->setEndValue(1.0);
    auto *sortie = new QPropertyAnimation(fx, "opacity");
    sortie->setDuration(450); sortie->setStartValue(1.0); sortie->setEndValue(0.0);
    groupe->addAnimation(entree);
    groupe->addPause(2200);
    groupe->addAnimation(sortie);
    QObject::connect(groupe, &QSequentialAnimationGroup::finished, l, &QLabel::deleteLater);
    groupe->start();
}

// =============================================================================
//  Outils
// =============================================================================
static QString simplifier(const QString &s)
{
    const QString n = s.normalized(QString::NormalizationForm_D);
    QString r;
    for (QChar c : n)
        if (c.unicode() < 128 && c.isLetterOrNumber()) r += c.toLower();
    return r;
}

static QWidget *ligneMotDePasse(QLineEdit *edit)
{
    edit->setEchoMode(QLineEdit::Password);
    auto *oeil = new QPushButton(QStringLiteral("◉"));
    oeil->setObjectName("oeil");
    oeil->setCheckable(true);
    oeil->setFixedSize(30, 30);
    oeil->setCursor(Qt::PointingHandCursor);
    oeil->setToolTip(QString::fromUtf8("Afficher / masquer le mot de passe"));
    QObject::connect(oeil, &QPushButton::toggled, edit, [edit](bool on) {
        edit->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });
    auto *w = new QWidget;
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(4);
    h->addWidget(edit, 1);
    h->addWidget(oeil);
    return w;
}

static void marquer(QWidget *w, bool err)
{
    if (!w) return;
    w->setProperty("err", err);
    w->style()->unpolish(w);
    w->style()->polish(w);
    w->update();
}

// =============================================================================
//  Fiche employé
// =============================================================================
EmployeDialog::EmployeDialog(Mode m, const FicheEmploye &fiche, const Authentification &a,
                             bool droitsMod, QWidget *parent)
    : QDialog(parent), mode(m), auth(a), original(fiche), droitsModifiables(droitsMod)
{
    setModal(true);
    setStyleSheet(styleDialogue());
    setWindowTitle(mode == Ajout ? QString::fromUtf8("Ajouter un employé")
                 : mode == Modification ? QString::fromUtf8("Modifier l'employé")
                 : QString::fromUtf8("Fiche de l'employé"));

    const bool lecture = (mode == Consultation);
    // un nouvel employé reçoit toujours le rôle le plus restreint : le responsable des employés l'élève ensuite
    if (mode == Ajout) original.role = QString::fromUtf8("Employé");

    leNom = new QLineEdit; lePrenom = new QLineEdit; leTel = new QLineEdit;
    leEmail = new QLineEdit; leIdentifiant = new QLineEdit;
    lePwd = new QLineEdit; lePwd2 = new QLineEdit;
    leTel->setPlaceholderText("8 chiffres, ex. 22 345 678");
    leEmail->setPlaceholderText("prenom.nom@darelsan3aa.tn");
    leIdentifiant->setPlaceholderText("ex. mariem");

    cbPoste = new QComboBox; cbPoste->setEditable(true);
    cbPoste->addItems({QString::fromUtf8("Couturière"), QString::fromUtf8("Modéliste"), "Coupeur", "Brodeuse",
                       "Finisseuse", "Magasinier", QString::fromUtf8("Chargée de commandes"),
                       "Responsable atelier", "Responsable commandes", "Vendeur"});
    cbDepartement = new QComboBox; cbDepartement->setEditable(true);
    cbDepartement->addItems({"Atelier", "Commandes", "Stock", "Vente", "Administration"});
    cbStatut = new QComboBox; cbStatut->addItems(Authentification::statuts());
    cbRole = new QComboBox; cbRole->addItems(Authentification::roles());
    deDate = new QDateEdit(QDate::currentDate());
    deDate->setCalendarPopup(true);
    deDate->setDisplayFormat("dd/MM/yyyy");
    deDate->setMaximumDate(QDate::currentDate());

    // --- valeurs initiales ---
    leNom->setText(original.nom);
    lePrenom->setText(original.prenom);
    leTel->setText(original.telephone);
    leEmail->setText(original.email);
    leIdentifiant->setText(original.identifiant);
    if (!original.poste.isEmpty()) cbPoste->setCurrentText(original.poste); else cbPoste->setCurrentIndex(-1);
    if (!original.departement.isEmpty()) cbDepartement->setCurrentText(original.departement); else cbDepartement->setCurrentIndex(-1);
    cbPoste->lineEdit()->setPlaceholderText(QString::fromUtf8("Choisir ou saisir un poste"));
    cbDepartement->lineEdit()->setPlaceholderText(QString::fromUtf8("Choisir ou saisir un département"));
    if (!original.statut.isEmpty()) cbStatut->setCurrentText(original.statut);
    if (!original.role.isEmpty()) cbRole->setCurrentText(original.role);
    if (original.dateEmbauche.isValid()) deDate->setDate(original.dateEmbauche);
    identifiantTouche = (mode != Ajout);
    emailTouche = (mode != Ajout);

    // --- validateurs de saisie ---
    leTel->setValidator(new QRegularExpressionValidator(QRegularExpression(R"(^[+0-9 ]{0,16}$)"), leTel));
    leIdentifiant->setValidator(new QRegularExpressionValidator(QRegularExpression(R"(^[A-Za-z0-9._-]{0,30}$)"), leIdentifiant));

    // --- mise en page ---
    auto *racine = new QVBoxLayout(this);
    racine->setContentsMargins(22, 18, 22, 16);
    racine->setSpacing(10);

    auto *titre = new QLabel(windowTitle()); titre->setObjectName("titre");
    racine->addWidget(titre);
    if (mode == Ajout) {
        auto *st = new QLabel(QString::fromUtf8("Tous les champs sont obligatoires. L'identifiant et l'e-mail se remplissent à partir du nom."));
        st->setObjectName("sousTitre"); st->setWordWrap(true);
        racine->addWidget(st);
    }

    auto *grille = new QGridLayout;
    grille->setHorizontalSpacing(14);
    grille->setVerticalSpacing(8);
    grille->addWidget(champ("Nom", leNom), 0, 0);
    grille->addWidget(champ(QString::fromUtf8("Prénom"), lePrenom), 0, 1);
    grille->addWidget(champ("Poste", cbPoste), 1, 0);
    grille->addWidget(champ(QString::fromUtf8("Département"), cbDepartement), 1, 1);
    grille->addWidget(champ(QString::fromUtf8("Téléphone"), leTel), 2, 0);
    grille->addWidget(champ("E-mail", leEmail), 2, 1);
    grille->addWidget(champ("Identifiant de connexion", leIdentifiant), 3, 0);
    grille->addWidget(champ("Statut", cbStatut), 3, 1);
    grille->addWidget(champ(QString::fromUtf8("Date d'embauche"), deDate), 4, 0);
    grille->addWidget(champ(QString::fromUtf8("Rôle"), cbRole), 4, 1);
    racine->addLayout(grille);

    // --- mot de passe ---
    if (!lecture) {
        auto *gp = new QGroupBox(mode == Ajout ? QString::fromUtf8("Mot de passe du compte")
                                                : QString::fromUtf8("Modifier le mot de passe (facultatif : vide = inchangé)"));
        auto *hp = new QHBoxLayout(gp);
        hp->setSpacing(14);
        hp->addWidget(champ(mode == Ajout ? "Mot de passe" : "Nouveau mot de passe", champMotDePasse(lePwd)));
        hp->addWidget(champ(QString::fromUtf8("Vérification"), champMotDePasse(lePwd2)));
        racine->addWidget(gp);
    }

    // --- droits d'accès ---
    auto *gd = new QGroupBox(QString::fromUtf8("Droits d'accès aux pages"));
    auto *gg = new QGridLayout(gd);
    gg->setHorizontalSpacing(14);
    gg->setVerticalSpacing(6);
    for (int i = 0; i < NB_MODULES; ++i) {
        cbDroits[i] = new QComboBox;
        cbDroits[i]->addItem("Complet", int(DROIT_COMPLET));
        cbDroits[i]->addItem("Lecture", int(DROIT_LECTURE));
        cbDroits[i]->addItem("Aucun", int(DROIT_AUCUN));
        gg->addWidget(champ(Authentification::nomModule(i), cbDroits[i]), i / 3, i % 3);
    }
    racine->addWidget(gd);
    FicheEmploye f0 = original;
    afficherDroits(f0.droits.size() == NB_MODULES ? f0.droits : Authentification::droitsParDefaut(cbRole->currentText()));

    // --- erreur + boutons ---
    lbErreur = new QLabel; lbErreur->setObjectName("erreur"); lbErreur->setWordWrap(true);
    lbErreur->setMinimumHeight(18);
    racine->addWidget(lbErreur);

    auto *boutons = new QHBoxLayout;
    boutons->addStretch(1);
    auto *annuler = new QPushButton(lecture ? "Fermer" : "Annuler");
    annuler->setObjectName("secondaire");
    connect(annuler, &QPushButton::clicked, this, &QDialog::reject);
    boutons->addWidget(annuler);
    if (!lecture) {
        auto *ok = new QPushButton(mode == Ajout ? QString::fromUtf8("Valider l'ajout") : "Enregistrer");
        ok->setObjectName("primaire");
        ok->setDefault(true);
        connect(ok, &QPushButton::clicked, this, &EmployeDialog::valider);
        boutons->addWidget(ok);
    }
    racine->addLayout(boutons);

    // --- comportements ---
    if (lecture) {
        for (QLineEdit *e : {leNom, lePrenom, leTel, leEmail, leIdentifiant}) e->setReadOnly(true);
        for (QComboBox *c : {cbPoste, cbDepartement, cbStatut, cbRole}) c->setEnabled(false);
        deDate->setEnabled(false);
    }
    const bool reglerDroits = !lecture && droitsModifiables;
    cbRole->setEnabled(reglerDroits);
    for (int i = 0; i < NB_MODULES; ++i) cbDroits[i]->setEnabled(reglerDroits);
    if (!reglerDroits && !lecture) {
        // l'utilisateur ne peut pas régler son propre rôle / ses droits : on explique pourquoi
        cbRole->setToolTip(QString::fromUtf8("Seul le responsable des employés règle le rôle et les droits d'un autre compte."));
    }
    roleChange();   // verrouille « Employés » pour le responsable des employés
    initialisation = false;

    connect(cbRole, &QComboBox::currentTextChanged, this, [this] { roleChange(); });
    connect(leNom, &QLineEdit::textEdited, this, &EmployeDialog::majIdentifiant);
    connect(lePrenom, &QLineEdit::textEdited, this, &EmployeDialog::majIdentifiant);
    connect(leIdentifiant, &QLineEdit::textEdited, this, [this] { identifiantTouche = true; effacerErreur(); });
    connect(leEmail, &QLineEdit::textEdited, this, [this] { emailTouche = true; effacerErreur(); });
    for (QLineEdit *e : {leNom, lePrenom, leTel, lePwd, lePwd2})
        connect(e, &QLineEdit::textEdited, this, [this] { effacerErreur(); });
    connect(cbPoste, &QComboBox::editTextChanged, this, [this] { effacerErreur(); });
    connect(cbDepartement, &QComboBox::editTextChanged, this, [this] { effacerErreur(); });

    setMinimumWidth(660);
    adjustSize();
}

QWidget *EmployeDialog::champ(const QString &titre, QWidget *w)
{
    auto *c = new QWidget;
    auto *v = new QVBoxLayout(c);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(3);
    auto *l = new QLabel(titre); l->setObjectName("champ");
    v->addWidget(l);
    v->addWidget(w);
    return c;
}

QWidget *EmployeDialog::champMotDePasse(QLineEdit *edit) { return ligneMotDePasse(edit); }

void EmployeDialog::afficherDroits(const QVector<int> &droits)
{
    for (int i = 0; i < NB_MODULES; ++i) {
        const int d = i < droits.size() ? droits[i] : int(DROIT_AUCUN);
        const int idx = cbDroits[i]->findData(d);
        cbDroits[i]->setCurrentIndex(idx < 0 ? 2 : idx);
    }
}

void EmployeDialog::roleChange()
{
    const bool atelier = cbRole->currentText() == Authentification::roleAdministrateur();
    // un changement de rôle (fait par le responsable) propose les droits du nouveau rôle
    if (!initialisation && droitsModifiables && mode != Consultation)
        afficherDroits(Authentification::droitsParDefaut(cbRole->currentText()));
    // le responsable des employés garde toujours la gestion des employés
    if (atelier) {
        cbDroits[M_EMPLOYES]->setCurrentIndex(cbDroits[M_EMPLOYES]->findData(int(DROIT_COMPLET)));
        cbDroits[M_EMPLOYES]->setEnabled(false);
    } else if (mode != Consultation && droitsModifiables) {
        cbDroits[M_EMPLOYES]->setEnabled(true);
    }
}

void EmployeDialog::majIdentifiant()
{
    if (mode != Ajout) return;
    const QString p = simplifier(lePrenom->text()), n = simplifier(leNom->text());
    if (!identifiantTouche && !n.isEmpty())
        leIdentifiant->setText(p.isEmpty() ? n : QString(p.at(0)) + "." + n);
    if (!emailTouche && !n.isEmpty())
        leEmail->setText((p.isEmpty() ? n : p + "." + n) + "@darelsan3aa.tn");
    effacerErreur();
}

void EmployeDialog::effacerErreur()
{
    lbErreur->clear();
    marquer(fautifCourant, false);
    fautifCourant = nullptr;
}

void EmployeDialog::erreur(const QString &message, QWidget *fautif)
{
    effacerErreur();
    lbErreur->setText(message);
    fautifCourant = fautif;
    marquer(fautif, true);
    if (fautif) fautif->setFocus();
}

void EmployeDialog::valider()
{
    const QString nom = leNom->text().simplified(), prenom = lePrenom->text().simplified();
    const QString poste = cbPoste->currentText().simplified(), dep = cbDepartement->currentText().simplified();
    QString tel = leTel->text();
    const QString email = leEmail->text().trimmed(), ident = leIdentifiant->text().trimmed();
    const QString pwd = lePwd->text(), pwd2 = lePwd2->text();

    static const QRegularExpression reNom(R"(^[\p{L}][\p{L} '\-]+$)");
    static const QRegularExpression reEmail(R"(^[A-Za-z0-9._%+\-]+@[A-Za-z0-9.\-]+\.[A-Za-z]{2,}$)");
    static const QRegularExpression reIdent(R"(^[a-z0-9._\-]{3,30}$)");

    if (nom.isEmpty()) return erreur(QString::fromUtf8("Le nom est obligatoire."), leNom);
    if (!reNom.match(nom).hasMatch()) return erreur(QString::fromUtf8("Le nom ne doit contenir que des lettres (2 minimum)."), leNom);
    if (prenom.isEmpty()) return erreur(QString::fromUtf8("Le prénom est obligatoire."), lePrenom);
    if (!reNom.match(prenom).hasMatch()) return erreur(QString::fromUtf8("Le prénom ne doit contenir que des lettres (2 minimum)."), lePrenom);
    if (poste.isEmpty()) return erreur(QString::fromUtf8("Le poste est obligatoire."), cbPoste);
    if (dep.isEmpty()) return erreur(QString::fromUtf8("Le département est obligatoire."), cbDepartement);

    tel.remove(' ');
    if (tel.startsWith("+216")) tel = tel.mid(4); else if (tel.startsWith("00216")) tel = tel.mid(5);
    if (tel.isEmpty()) return erreur(QString::fromUtf8("Le téléphone est obligatoire."), leTel);
    if (!QRegularExpression(R"(^\d{8}$)").match(tel).hasMatch())
        return erreur(QString::fromUtf8("Le téléphone doit contenir 8 chiffres (ex. 22 345 678)."), leTel);

    if (email.isEmpty()) return erreur(QString::fromUtf8("L'e-mail est obligatoire."), leEmail);
    if (!reEmail.match(email).hasMatch()) return erreur(QString::fromUtf8("L'adresse e-mail n'est pas valide."), leEmail);
    if (ident.isEmpty()) return erreur(QString::fromUtf8("L'identifiant est obligatoire."), leIdentifiant);
    if (!reIdent.match(ident.toLower()).hasMatch())
        return erreur(QString::fromUtf8("L'identifiant : 3 à 30 caractères (lettres, chiffres, . _ -)."), leIdentifiant);

    // doublons (l'employé en cours de modification ne compte pas)
    const FicheEmploye *autre = auth.trouver(ident);
    if (autre && autre->identifiant.compare(original.identifiant, Qt::CaseInsensitive) != 0)
        return erreur(QString::fromUtf8("Cet identifiant est déjà utilisé par un autre employé."), leIdentifiant);
    autre = auth.trouverParEmail(email);
    if (autre && autre->identifiant.compare(original.identifiant, Qt::CaseInsensitive) != 0)
        return erreur(QString::fromUtf8("Cette adresse e-mail est déjà utilisée par un autre employé."), leEmail);

    // mot de passe : obligatoire à l'ajout, facultatif en modification
    if (mode == Ajout || !pwd.isEmpty() || !pwd2.isEmpty()) {
        QString raison;
        if (pwd.isEmpty()) return erreur(QString::fromUtf8("Le mot de passe est obligatoire."), lePwd);
        if (!Authentification::motDePasseValide(pwd, &raison)) return erreur(raison, lePwd);
        if (pwd != pwd2) return erreur(QString::fromUtf8("La vérification ne correspond pas au mot de passe."), lePwd2);
    }

    FicheEmploye f = original;
    f.nom = nom; f.prenom = prenom; f.poste = poste; f.departement = dep; f.telephone = tel;
    f.email = email; f.identifiant = ident.toLower(); f.statut = cbStatut->currentText();
    f.role = cbRole->currentText(); f.dateEmbauche = deDate->date();
    if (droitsModifiables) {
        f.droits.clear();
        for (int i = 0; i < NB_MODULES; ++i) f.droits.append(cbDroits[i]->currentData().toInt());
    } else if (f.droits.size() != NB_MODULES) {
        f.droits = Authentification::droitsParDefaut(f.role);
    }
    resultat = f;
    mdpSaisi = pwd;
    accept();
}

void EmployeDialog::bloquerIdentifiant()
{
    leIdentifiant->setReadOnly(true);
    leIdentifiant->setToolTip(QString::fromUtf8("L'identifiant de votre session ne peut pas être modifié."));
}

FicheEmploye EmployeDialog::fiche() const { return resultat; }
QString EmployeDialog::motDePasse() const { return mdpSaisi; }

// =============================================================================
//  Mot de passe oublié
// =============================================================================
MotDePasseOublieDialog::MotDePasseOublieDialog(Authentification &a, const QString &emailInitial, QWidget *parent)
    : QDialog(parent), auth(a)
{
    setModal(true);
    setStyleSheet(styleDialogue());
    setWindowTitle(QString::fromUtf8("Mot de passe oublié"));
    setMinimumWidth(500);

    leEmail = new QLineEdit(emailInitial);
    leEmail->setPlaceholderText(QString::fromUtf8("Adresse e-mail de votre compte"));
    leCode = new QLineEdit;
    leCode->setPlaceholderText("123456");
    leCode->setMaxLength(6);
    leCode->setValidator(new QRegularExpressionValidator(QRegularExpression("^[0-9]{0,6}$"), leCode));
    lePwd = new QLineEdit; lePwd2 = new QLineEdit;
    for (QLineEdit *e : {leEmail, leCode, lePwd, lePwd2}) e->setMinimumHeight(36);

    auto *racine = new QVBoxLayout(this);
    racine->setContentsMargins(22, 18, 22, 16);
    racine->setSpacing(10);

    auto *titre = new QLabel(QString::fromUtf8("Mot de passe oublié")); titre->setObjectName("titre");
    auto *st = new QLabel(QString::fromUtf8("Saisissez l'e-mail de votre compte : un code à 6 chiffres (valable %1 minutes, "
                                            "utilisable une seule fois) vous est envoyé.").arg(Authentification::DUREE_CODE_MINUTES));
    st->setObjectName("sousTitre"); st->setWordWrap(true);
    racine->addWidget(titre);
    racine->addWidget(st);

    auto *ligne = new QHBoxLayout;
    ligne->addWidget(leEmail, 1);
    btnEnvoyer = new QPushButton("Envoyer le code");
    btnEnvoyer->setObjectName("primaire");
    ligne->addWidget(btnEnvoyer);
    racine->addLayout(ligne);

    lbInfo = new QLabel; lbInfo->setObjectName("info"); lbInfo->setWordWrap(true);
    lbInfo->setTextFormat(Qt::RichText);
    lbInfo->hide();
    racine->addWidget(lbInfo);

    panneauCode = new QWidget;
    auto *pc = new QVBoxLayout(panneauCode);
    pc->setContentsMargins(0, 4, 0, 0);
    pc->setSpacing(8);
    auto etiquette = [](const QString &t) { auto *l = new QLabel(t); l->setObjectName("champ"); return l; };
    lbCompte = new QLabel; lbCompte->setObjectName("sousTitre");
    pc->addWidget(lbCompte);
    pc->addWidget(etiquette(QString::fromUtf8("Code reçu")));
    pc->addWidget(leCode);
    pc->addWidget(etiquette("Nouveau mot de passe"));
    pc->addWidget(ligneMotDePasse(lePwd));
    pc->addWidget(etiquette(QString::fromUtf8("Vérification")));
    pc->addWidget(ligneMotDePasse(lePwd2));
    btnValider = new QPushButton(QString::fromUtf8("Réinitialiser le mot de passe"));
    btnValider->setObjectName("primaire");
    pc->addWidget(btnValider);
    panneauCode->setEnabled(false);
    racine->addWidget(panneauCode);

    lbErreur = new QLabel; lbErreur->setObjectName("erreur"); lbErreur->setWordWrap(true);
    lbErreur->setMinimumHeight(18);
    racine->addWidget(lbErreur);

    auto *fermer = new QPushButton("Annuler"); fermer->setObjectName("secondaire");
    auto *bas = new QHBoxLayout; bas->addStretch(1); bas->addWidget(fermer);
    racine->addLayout(bas);

    minuteur = new QTimer(this);
    minuteur->setInterval(1000);
    connect(minuteur, &QTimer::timeout, this, &MotDePasseOublieDialog::tictac);
    connect(btnEnvoyer, &QPushButton::clicked, this, &MotDePasseOublieDialog::envoyerCode);
    connect(btnValider, &QPushButton::clicked, this, &MotDePasseOublieDialog::reinitialiser);
    connect(fermer, &QPushButton::clicked, this, &QDialog::reject);
    connect(leEmail, &QLineEdit::returnPressed, this, &MotDePasseOublieDialog::envoyerCode);
    for (QLineEdit *e : {leEmail, leCode, lePwd, lePwd2})
        connect(e, &QLineEdit::textEdited, this, [this] { lbErreur->clear(); });
    adjustSize();
}

QWidget *MotDePasseOublieDialog::champMotDePasse(QLineEdit *edit) { return ligneMotDePasse(edit); }

void MotDePasseOublieDialog::envoyerCode()
{
    lbErreur->clear();
    const QString email = leEmail->text().trimmed();
    if (email.isEmpty()) { lbErreur->setText(QString::fromUtf8("Saisissez l'adresse e-mail de votre compte.")); leEmail->setFocus(); return; }

    QString code;
    if (auth.genererCode(email, &code) == Authentification::Reinitialisation::EmailInconnu) {
        lbErreur->setText(QString::fromUtf8("Aucun compte ne correspond à cette adresse e-mail."));
        return;
    }
    emailEnvoye = email;
    // L'application n'a pas de serveur de messagerie : l'envoi est simulé et le code s'affiche ici.
    // Pour un envoi réel, remplacer ce bloc par un client SMTP.
    lbInfo->setText(QString::fromUtf8("Code généré pour <b>%1</b>.<br>L'envoi d'e-mail n'est pas configuré : "
                                      "voici le code (simulation) <b style='font-size:16px; letter-spacing:3px;'>%2</b>")
                    .arg(email.toHtmlEscaped(), code));
    lbInfo->show();
    panneauCode->setEnabled(true);
    leCode->clear(); lePwd->clear(); lePwd2->clear();
    leCode->setFocus();
    btnEnvoyer->setText("Renvoyer le code");
    minuteur->start();
    tictac();
    layout()->activate();
    resize(width(), qMax(height(), sizeHint().height()));
}

void MotDePasseOublieDialog::tictac()
{
    const QDateTime fin = auth.expirationCode(emailEnvoye);
    const qint64 reste = fin.isValid() ? QDateTime::currentDateTimeUtc().secsTo(fin) : -1;
    if (reste <= 0) {
        minuteur->stop();
        panneauCode->setEnabled(false);
        lbCompte->setText(QString::fromUtf8("Ce code n'est plus valable. Demandez-en un nouveau."));
        return;
    }
    lbCompte->setText(QString::fromUtf8("Code valable encore %1:%2")
                      .arg(reste / 60, 2, 10, QChar('0')).arg(reste % 60, 2, 10, QChar('0')));
}

void MotDePasseOublieDialog::reinitialiser()
{
    lbErreur->clear();
    const QString code = leCode->text().trimmed(), pwd = lePwd->text(), pwd2 = lePwd2->text();
    if (code.length() != 6) { lbErreur->setText(QString::fromUtf8("Le code contient 6 chiffres.")); leCode->setFocus(); return; }
    QString raison;
    if (!Authentification::motDePasseValide(pwd, &raison)) { lbErreur->setText(raison); lePwd->setFocus(); return; }
    if (pwd != pwd2) { lbErreur->setText(QString::fromUtf8("La vérification ne correspond pas au mot de passe.")); lePwd2->setFocus(); return; }

    using R = Authentification::Reinitialisation;
    switch (auth.reinitialiser(emailEnvoye, code, pwd)) {
    case R::Ok:
        minuteur->stop();
        accept();
        break;
    case R::CodeIncorrect:
        lbErreur->setText(QString::fromUtf8("Code incorrect."));
        leCode->selectAll(); leCode->setFocus();
        break;
    case R::CodeExpire:
        lbErreur->setText(QString::fromUtf8("Ce code a expiré. Demandez-en un nouveau."));
        break;
    case R::CodeDejaUtilise:
        lbErreur->setText(QString::fromUtf8("Ce code n'est plus utilisable (déjà utilisé ou trop d'essais). Demandez-en un nouveau."));
        panneauCode->setEnabled(false);
        break;
    case R::MotDePasseInvalide:
        lbErreur->setText(QString::fromUtf8("Mot de passe invalide."));
        break;
    default:
        lbErreur->setText(QString::fromUtf8("Demandez d'abord un code."));
        break;
    }
}
