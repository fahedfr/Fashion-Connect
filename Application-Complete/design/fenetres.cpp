// =============================================================================
//  MODULE DESIGN - fenêtres de message communes (voir fenetres.h)
// =============================================================================
#include "fenetres.h"

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QScreen>
#include <QToolButton>
#include <QVBoxLayout>
#include <QTextDocument>   // Qt::mightBeRichText

namespace {

// Couleurs de l'application (sarcelle / turquoise)
const char *DEGRADE = "#13878A";

// Feuille de style de la petite fenêtre : tailles volontairement compactes
//   titre 15 px, texte 13 px, boutons 32 px de haut (comme le reste de l'application)
QString styleBoite()
{
    return QString(R"(
QDialog { background:transparent; }
QFrame#boiteFenetre { background:#FFFDF8; border:1px solid #EAE2D5; border-radius:16px; }
QFrame#enteteFenetre { border:none; border-bottom:1px dashed #DCD2C1; border-top-left-radius:15px;
    border-top-right-radius:15px; background:#FFFDF8; }
QLabel#titreFenetre { color:#13878A; font-family:'DS Playfair'; font-size:19px; font-weight:bold; background:transparent; }
QLabel#texteFenetre { color:#16363A; font-family:'DS Manrope'; font-size:13px; background:transparent; }
QLabel#detailFenetre { color:#4B6461; font-family:'DS Manrope'; font-size:12px; background:transparent; }
QLabel#iconeFenetre { font-family:'DS Manrope'; font-size:16px; font-weight:bold; border-radius:18px; }
QFrame#basFenetre { background:#FAF6EF; border:none; border-top:1px solid #EAE2D5;
    border-bottom-left-radius:15px; border-bottom-right-radius:15px; }
QToolButton#croixFenetre { color:#4B6461; background:transparent; border:none; border-radius:14px; font-size:13px; }
QToolButton#croixFenetre:hover { background:#F3EDE3; color:#13878A; }
)") + Fenetre::styleBoutons();
}

// Le bandeau en dégradé sert de poignée : on déplace la fenêtre en le tirant
class Poignee : public QObject
{
public:
    explicit Poignee(QWidget *fenetre) : QObject(fenetre), m_fenetre(fenetre) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::MouseButtonPress) {
            auto *m = static_cast<QMouseEvent *>(e);
            if (m->button() == Qt::LeftButton) {
                m_ecart = m->globalPosition().toPoint() - m_fenetre->frameGeometry().topLeft();
                m_tire = true;
                return true;
            }
        } else if (e->type() == QEvent::MouseMove && m_tire) {
            m_fenetre->move(static_cast<QMouseEvent *>(e)->globalPosition().toPoint() - m_ecart);
            return true;
        } else if (e->type() == QEvent::MouseButtonRelease) {
            m_tire = false;
        }
        return QObject::eventFilter(o, e);
    }
private:
    QWidget *m_fenetre;
    QPoint m_ecart;
    bool m_tire = false;
};

struct Apparence { QString couleur, symbole; };

Apparence apparence(Fenetre::Type type)
{
    switch (type) {
    case Fenetre::Succes:   return {"#1DA19F", "✓"};
    case Fenetre::Alerte:   return {"#E2712B", "!"};
    case Fenetre::Erreur:   return {"#B4432F", "✕"};
    case Fenetre::Question: return {"#13878A", "?"};
    case Fenetre::Info:
    default:                return {"#13878A", "i"};
    }
}

// Libellés français des boutons standard de QMessageBox
QString libelle(QMessageBox::StandardButton b)
{
    switch (b) {
    case QMessageBox::Ok:       return "OK";
    case QMessageBox::Yes:      return "Oui";
    case QMessageBox::YesToAll: return "Oui pour tout";
    case QMessageBox::No:       return "Non";
    case QMessageBox::NoToAll:  return "Non pour tout";
    case QMessageBox::Cancel:   return "Annuler";
    case QMessageBox::Save:     return "Enregistrer";
    case QMessageBox::SaveAll:  return "Tout enregistrer";
    case QMessageBox::Discard:  return "Ne pas enregistrer";
    case QMessageBox::Close:    return "Fermer";
    case QMessageBox::Apply:    return "Appliquer";
    case QMessageBox::Reset:    return "Réinitialiser";
    case QMessageBox::Retry:    return "Réessayer";
    case QMessageBox::Ignore:   return "Ignorer";
    case QMessageBox::Abort:    return "Abandonner";
    case QMessageBox::Open:     return "Ouvrir";
    case QMessageBox::Help:     return "Aide";
    default:                    return "OK";
    }
}

// Fenêtre de base. Renvoie l'index du bouton cliqué, ou -1 (croix / Échap).
int afficher(QWidget *parent, const QString &titre, const QString &texte, const QString &detail,
             const QStringList &boutons, int principal, bool danger, Fenetre::Type type)
{
    if (!parent) parent = QApplication::activeWindow();
    QDialog f(parent);
    f.setWindowTitle(titre);
    f.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    f.setAttribute(Qt::WA_TranslucentBackground);
    f.setStyleSheet(styleBoite());

    auto *cadre = new QVBoxLayout(&f);
    cadre->setContentsMargins(12, 12, 12, 16);                  // place de l'ombre
    auto *boite = new QFrame;
    boite->setObjectName("boiteFenetre");
    auto *ombre = new QGraphicsDropShadowEffect(boite);
    ombre->setBlurRadius(24);
    ombre->setOffset(0, 5);
    ombre->setColor(QColor(11, 79, 85, 70));
    boite->setGraphicsEffect(ombre);
    cadre->addWidget(boite);

    auto *col = new QVBoxLayout(boite);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(0);

    // ---- bandeau en dégradé : titre + croix ----
    auto *entete = new QFrame;
    entete->setObjectName("enteteFenetre");
    entete->setFixedHeight(54);
    entete->setCursor(Qt::SizeAllCursor);
    entete->installEventFilter(new Poignee(&f));
    auto *le = new QHBoxLayout(entete);
    le->setContentsMargins(20, 0, 10, 0);
    auto *t = new QLabel(titre);
    t->setObjectName("titreFenetre");
    le->addWidget(t);
    le->addStretch();
    auto *croix = new QToolButton;
    croix->setObjectName("croixFenetre");
    croix->setText("✕");
    croix->setToolTip("Fermer");
    croix->setCursor(Qt::PointingHandCursor);
    croix->setFixedSize(28, 28);
    QObject::connect(croix, &QToolButton::clicked, &f, &QDialog::reject);
    le->addWidget(croix);
    col->addWidget(entete);

    // ---- corps : pastille + texte ----
    const Apparence a = apparence(type);
    auto *corps = new QWidget;
    auto *lc = new QHBoxLayout(corps);
    lc->setContentsMargins(22, 18, 22, 16);
    lc->setSpacing(14);
    auto *icone = new QLabel(a.symbole);
    icone->setObjectName("iconeFenetre");
    icone->setFixedSize(36, 36);
    icone->setAlignment(Qt::AlignCenter);
    {
        const QColor c(danger ? QString("#B4432F") : a.couleur);
        icone->setStyleSheet(QString("background:rgba(%1,%2,%3,0.12);color:%4;border:1px solid rgba(%1,%2,%3,0.35);")
                                 .arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.name()));
    }
    lc->addWidget(icone, 0, Qt::AlignTop);
    auto *textes = new QVBoxLayout;
    textes->setSpacing(6);
    auto *txt = new QLabel(texte);
    txt->setObjectName("texteFenetre");
    txt->setWordWrap(true);
    txt->setTextFormat(Qt::AutoText);
    txt->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse);
    txt->setOpenExternalLinks(true);
    txt->setMinimumWidth(280);
    txt->setMaximumWidth(460);
    textes->addWidget(txt);
    if (!detail.isEmpty()) {
        auto *d = new QLabel(detail);
        d->setObjectName("detailFenetre");
        d->setWordWrap(true);
        d->setMaximumWidth(460);
        textes->addWidget(d);
    }
    lc->addLayout(textes, 1);
    col->addWidget(corps, 1);
    // largeur du texte : une phrase courte tient sur une ligne, un long texte passe à la ligne à 460 px
    txt->ensurePolished();
    int large = 0;
    const QString brut = Qt::mightBeRichText(texte) ? QString() : texte;
    for (const QString &ligne : brut.split('\n'))
        large = qMax(large, txt->fontMetrics().horizontalAdvance(ligne) + 8);
    txt->setMinimumWidth(qBound(280, large, 460));

    // ---- bas : boutons à droite ----
    auto *bas = new QFrame;
    bas->setObjectName("basFenetre");
    auto *lb = new QHBoxLayout(bas);
    lb->setContentsMargins(20, 12, 18, 14);
    lb->setSpacing(10);
    lb->addStretch();
    if (principal < 0 || principal >= boutons.size()) principal = boutons.size() - 1;
    int clique = -1;
    for (int i = 0; i < boutons.size(); ++i) {
        auto *b = new QPushButton(boutons[i]);
        b->setProperty("role", i == principal ? (danger ? "danger" : "principal") : "secondaire");
        b->setFixedHeight(Fenetre::HAUTEUR_BOUTON);
        b->setCursor(Qt::PointingHandCursor);
        b->setAutoDefault(false);
        if (i == principal) {
            b->setDefault(true);
            b->setFocus();
        }
        QObject::connect(b, &QPushButton::clicked, &f, [&f, &clique, i] { clique = i; f.accept(); });
        lb->addWidget(b);
    }
    col->addWidget(bas);

    f.adjustSize();
    // centrée sur la fenêtre principale (ou sur l'écran)
    QWidget *ref = parent ? parent->window() : nullptr;
    const QRect zone = ref ? ref->frameGeometry()
                           : (QApplication::primaryScreen() ? QApplication::primaryScreen()->availableGeometry() : QRect());
    if (zone.isValid()) f.move(zone.center() - QPoint(f.width() / 2, f.height() / 2));
    f.exec();
    return clique;
}

QMessageBox::StandardButton standard(QWidget *parent, const QString &titre, const QString &texte,
                                     QMessageBox::StandardButtons boutons, QMessageBox::StandardButton parDefaut,
                                     Fenetre::Type type)
{
    if (boutons == QMessageBox::NoButton) boutons = QMessageBox::Ok;
    // ordre d'affichage : boutons « de retrait » à gauche, bouton d'acceptation à droite
    static const QList<QMessageBox::StandardButton> ordre = {
        QMessageBox::Help,    QMessageBox::Reset,    QMessageBox::Discard, QMessageBox::Abort,
        QMessageBox::Ignore,  QMessageBox::Close,    QMessageBox::Cancel,  QMessageBox::NoToAll,
        QMessageBox::No,      QMessageBox::Retry,    QMessageBox::Apply,   QMessageBox::Open,
        QMessageBox::SaveAll, QMessageBox::Save,     QMessageBox::YesToAll, QMessageBox::Yes,
        QMessageBox::Ok};
    QList<QMessageBox::StandardButton> liste;
    QStringList noms;
    for (QMessageBox::StandardButton b : ordre)
        if (boutons.testFlag(b)) { liste << b; noms << libelle(b); }
    if (liste.isEmpty()) { liste << QMessageBox::Ok; noms << "OK"; }

    int principal = liste.indexOf(parDefaut);
    if (principal < 0) principal = liste.size() - 1;              // Oui / OK / Enregistrer
    const int i = afficher(parent, titre, texte, QString(), noms, principal, false, type);
    if (i >= 0) return liste[i];
    // croix / Échap : comme QMessageBox (Annuler, sinon Non, sinon le seul bouton)
    for (QMessageBox::StandardButton b : {QMessageBox::Cancel, QMessageBox::Close, QMessageBox::No, QMessageBox::Abort})
        if (liste.contains(b)) return b;
    return liste.size() == 1 ? liste.first() : QMessageBox::NoButton;
}

} // namespace

// #############################################################################
int Fenetre::choisir(QWidget *parent, const QString &titre, const QString &texte, const QStringList &boutons,
                     Type type, int principal, const QString &detail)
{
    return afficher(parent, titre, texte, detail, boutons, principal, false, type);
}

void Fenetre::message(QWidget *parent, const QString &titre, const QString &texte, Type type)
{
    afficher(parent, titre, texte, QString(), {"OK"}, 0, false, type);
}

bool Fenetre::confirmer(QWidget *parent, const QString &titre, const QString &texte, const QString &oui, bool danger,
                        const QString &non)
{
    return afficher(parent, titre, texte, QString(), {non, oui}, 1, danger, Question) == 1;
}

QMessageBox::StandardButton Fenetre::information(QWidget *parent, const QString &titre, const QString &texte,
                                                 QMessageBox::StandardButtons boutons,
                                                 QMessageBox::StandardButton parDefaut)
{
    return standard(parent, titre, texte, boutons, parDefaut, Info);
}

QMessageBox::StandardButton Fenetre::warning(QWidget *parent, const QString &titre, const QString &texte,
                                             QMessageBox::StandardButtons boutons, QMessageBox::StandardButton parDefaut)
{
    return standard(parent, titre, texte, boutons, parDefaut, Alerte);
}

QMessageBox::StandardButton Fenetre::critical(QWidget *parent, const QString &titre, const QString &texte,
                                              QMessageBox::StandardButtons boutons, QMessageBox::StandardButton parDefaut)
{
    return standard(parent, titre, texte, boutons, parDefaut, Erreur);
}

QMessageBox::StandardButton Fenetre::question(QWidget *parent, const QString &titre, const QString &texte,
                                              QMessageBox::StandardButtons boutons, QMessageBox::StandardButton parDefaut)
{
    return standard(parent, titre, texte, boutons, parDefaut, Question);
}

// #############################################################################
//  ONGLETS : le style de l'Atelier (« Demandes de production | Mesures des produits »)
// #############################################################################

QString Fenetre::styleOnglets()
{
    return QString("QTabWidget::pane{border:none;background:transparent;top:6px;}"
                   "QTabBar{qproperty-drawBase:0;background:transparent;}"
                   "QTabBar::tab{color:#13878A;background:#FFFDF8;border:1px solid #EAE2D5;"
                   "border-radius:10px;padding:8px 20px;margin-right:6px;"
                   "font-family:'DS Manrope';font-size:12px;font-weight:700;}"
                   "QTabBar::tab:selected{color:#FFFDF8;border:1px solid transparent;background:%1;}"
                   "QTabBar::tab:hover:!selected{background:#F3EDE3;}")
        .arg(DEGRADE);
}

// #############################################################################
//  BOUTONS DES FENÊTRES : un seul style et une seule taille pour toute l'application
// #############################################################################
QString Fenetre::styleBoutons()
{
    return QString(R"(
QPushButton[role="principal"] { color:#FFFDF8; border:none; border-radius:10px; padding:0 22px; min-width:110px;
    font-family:'DS Manrope'; font-size:13px; font-weight:700; background:#13878A; }
QPushButton[role="principal"]:hover { background:#1DA19F; }
QPushButton[role="principal"]:pressed { background:#0F6F74; }
QPushButton[role="principal"]:disabled { background:#DCD2C1; color:#FFFDF8; }
QPushButton[role="danger"] { color:#FFFDF8; border:none; border-radius:10px; padding:0 22px; min-width:110px;
    font-family:'DS Manrope'; font-size:13px; font-weight:700; background:#B4432F; }
QPushButton[role="danger"]:hover { background:#9C3826; }
QPushButton[role="secondaire"] { color:#13878A; background:#FFFDF8; border:1px solid #DCD2C1; border-radius:10px;
    padding:0 20px; min-width:110px; font-family:'DS Manrope'; font-size:13px; font-weight:700; }
QPushButton[role="secondaire"]:hover { background:#F3EDE3; border-color:#13878A; }
QPushButton[role="secondaire"]:disabled { color:#8C918A; }
)");
}

QString Fenetre::styleBouton(const QString &role)
{
    // même règle que styleBoutons(), sans le sélecteur de propriété (pour un bouton seul)
    QString s = styleBoutons();
    s.replace(QString("QPushButton[role=\"%1\"]").arg(role), "QPushButton");
    QString res;
    for (const QString &bloc : s.split('}', Qt::SkipEmptyParts))
        if (bloc.trimmed().startsWith("QPushButton") && !bloc.contains("[role=")) res += bloc.trimmed() + " }\n";
    return res;
}
