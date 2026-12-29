#include "designinterface.h"
#include "langue.h"
#include "parametres.h"
#include "design.h"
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
#include <QToolButton>
#include <QVBoxLayout>
#include <QColor>
#include <QPalette>
#include <QWidget>
#include <QTimer>
#include <QVariantAnimation>
#include <QAbstractItemView>
#include <QBoxLayout>
#include <QColorDialog>
#include <QComboBox>
#include <QCursor>
#include <QFileDialog>
#include <QInputDialog>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPrintDialog>
#include <QProgressDialog>
#include <QRadialGradient>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolTip>
#include <QHash>
#include <QAbstractButton>
#include <QtMath>
#include <QCompleter>
#include <QDir>
#include <QStandardItemModel>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>
#include <QUrlQuery>
#include <QWheelEvent>
#include <QFontMetricsF>
#include <QHelpEvent>
#include <QLocale>
#include <algorithm>
#include <QEasingCurve>
#include <QFocusEvent>
#include <QPixmap>
#include <QListWidget>
#include <cmath>
#include <QLayout>
#include <QLinearGradient>
#include <QRegion>
#include <cstdlib>
#include <QGraphicsOpacityEffect>
#include <QEnterEvent>
#include <QSettings>
#include <QDate>

//  MODULE DESIGN - fenêtres de message communes (voir fenetres.h)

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

//  ONGLETS : le style de l'Atelier (« Demandes de production | Mesures des produits »)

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

//  BOUTONS DES FENÊTRES : un seul style et une seule taille pour toute l'application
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

void Dialogue::paletteClaire(QWidget *w)
{
    QPalette p;
    p.setColor(QPalette::Window, QColor("#FAF6EF"));
    p.setColor(QPalette::WindowText, QColor("#16363A"));
    p.setColor(QPalette::Base, Qt::white);
    p.setColor(QPalette::AlternateBase, QColor("#FAF6EF"));
    p.setColor(QPalette::Text, QColor("#16363A"));
    p.setColor(QPalette::PlaceholderText, QColor("#5AA29B"));
    p.setColor(QPalette::Button, Qt::white);
    p.setColor(QPalette::ButtonText, QColor("#13878A"));
    p.setColor(QPalette::BrightText, Qt::white);
    p.setColor(QPalette::Highlight, QColor("#C4ECE2"));
    p.setColor(QPalette::HighlightedText, QColor("#13878A"));
    p.setColor(QPalette::ToolTipBase, Qt::white);
    p.setColor(QPalette::ToolTipText, QColor("#16363A"));
    p.setColor(QPalette::Light, Qt::white);
    p.setColor(QPalette::Midlight, QColor("#E4EFEA"));
    p.setColor(QPalette::Mid, QColor("#C4ECE2"));
    p.setColor(QPalette::Dark, QColor("#C4ECE2"));
    p.setColor(QPalette::Shadow, QColor("#5AA29B"));
    p.setColor(QPalette::Link, QColor("#13878A"));
    for (QPalette::ColorGroup g : {QPalette::Disabled}) {
        p.setColor(g, QPalette::Text, QColor("#5AA29B"));
        p.setColor(g, QPalette::ButtonText, QColor("#5AA29B"));
        p.setColor(g, QPalette::WindowText, QColor("#5AA29B"));
    }
    w->setPalette(p);
    w->setProperty("paletteModule", true);   // convertie par le mode sombre (module Paramètres)
}

// Petites fenêtres (message, confirmation) : une seule fenêtre commune à tous les modules
// (design/fenetres.cpp : bandeau en dégradé, coins arrondis, tailles compactes)
void Dialogue::message(QWidget *parent, const QString &titre, const QString &texte, const QString &type)
{
    Fenetre::Type t = Fenetre::Info;
    if (type == "succes") t = Fenetre::Succes;
    if (type == "alerte") t = Fenetre::Alerte;
    if (type == "erreur") t = Fenetre::Erreur;
    Fenetre::message(parent, titre, texte, t);
}

bool Dialogue::confirmer(QWidget *parent, const QString &titre, const QString &texte, const QString &oui, bool danger)
{
    return Fenetre::confirmer(parent, titre, texte, oui, danger);
}

// Fenêtres de confirmation communes à tous les modules (voir confirmation.h)

namespace Confirmation {
namespace {

//  Fenêtre de confirmation (modèle du reel « Stop designing Are you sure? pop-ups »)
struct Bouton { QString texte; QString role; };   // role : secondaire, principal, danger

const char *STYLE_BOITE = R"(
QFrame#boiteConfirm { background:#FFFDF8; border:1px solid #EAE2D5; border-radius:16px; }
QLabel#titreConfirm { color:#16363A; font-family:'DS Manrope'; font-size:18px; font-weight:800; background:transparent; }
QLabel#texteConfirm { color:#4B6461; font-family:'DS Manrope'; font-size:13px; background:transparent; }
QToolButton#croixConfirm { background:transparent; border:none; border-radius:14px; color:#5AA29B; font-size:13px; font-weight:bold; }
QToolButton#croixConfirm:hover { background:#F3EDE3; color:#13878A; }
QPushButton { font-family:'DS Manrope'; font-size:13px; font-weight:700; border-radius:9px; padding:0 18px; min-height:38px; }
QPushButton[role="secondaire"] { background:#FFFDF8; color:#13878A; border:1px solid #DCD2C1; }
QPushButton[role="secondaire"]:hover { background:#F3EDE3; }
QPushButton[role="principal"] { background:#13878A; color:#FFFDF8; border:none; }
QPushButton[role="principal"]:hover { background:#0F6F74; }
QPushButton[role="danger"] { background:#B4432F; color:#FFFDF8; border:none; }
QPushButton[role="danger"]:hover { background:#9A3626; }
)";

class Poignee : public QObject
{
public:
    explicit Poignee(QWidget *f) : QObject(f), m_f(f) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::MouseButtonPress) {
            m_ecart = static_cast<QMouseEvent *>(e)->globalPosition().toPoint() - m_f->pos();
            m_tire = true;
        } else if (e->type() == QEvent::MouseMove && m_tire) {
            m_f->move(static_cast<QMouseEvent *>(e)->globalPosition().toPoint() - m_ecart);
        } else if (e->type() == QEvent::MouseButtonRelease) {
            m_tire = false;
        }
        return QObject::eventFilter(o, e);
    }
private:
    QWidget *m_f;
    QPoint m_ecart;
    bool m_tire = false;
};

QString puce(const QString &nom)   // le nom de l'élément, surligné menthe (comme « Project brief.pdf »)
{
    return QString("<span style=\"background:#C4ECE2;color:#0F6F74;font-weight:700;\">&nbsp;%1&nbsp;</span>")
        .arg(nom.toHtmlEscaped());
}

// renvoie l'index du bouton cliqué, -1 = croix / Échap / Annuler implicite
int boite(QWidget *parent, const QString &titre, const QString &texteHtml, const QList<Bouton> &boutons)
{
    if (!parent) parent = QApplication::activeWindow();
    QDialog f(parent);
    f.setWindowTitle(titre);
    f.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    f.setAttribute(Qt::WA_TranslucentBackground);
    f.setStyleSheet(STYLE_BOITE);
    auto *cadre = new QVBoxLayout(&f);
    cadre->setContentsMargins(14, 12, 14, 18);
    auto *b = new QFrame;
    b->setObjectName("boiteConfirm");
    auto *ombre = new QGraphicsDropShadowEffect(b);
    ombre->setBlurRadius(28);
    ombre->setOffset(0, 8);
    ombre->setColor(QColor(11, 79, 85, 60));
    b->setGraphicsEffect(ombre);
    cadre->addWidget(b);
    b->installEventFilter(new Poignee(&f));

    auto *col = new QVBoxLayout(b);
    col->setContentsMargins(24, 20, 16, 20);
    col->setSpacing(10);
    auto *haut = new QHBoxLayout;
    auto *t = new QLabel(Langue::tr(titre));
    t->setObjectName("titreConfirm");
    haut->addWidget(t, 1);
    auto *croix = new QToolButton;
    croix->setObjectName("croixConfirm");
    croix->setText(QStringLiteral("✕"));
    croix->setFixedSize(28, 28);
    croix->setCursor(Qt::PointingHandCursor);
    QObject::connect(croix, &QToolButton::clicked, &f, &QDialog::reject);
    haut->addWidget(croix, 0, Qt::AlignTop);
    col->addLayout(haut);
    auto *txt = new QLabel(texteHtml);
    txt->setObjectName("texteConfirm");
    txt->setWordWrap(true);
    txt->setTextFormat(Qt::RichText);
    txt->setFixedWidth(400);
    auto *ligneTexte = new QHBoxLayout;
    ligneTexte->setContentsMargins(0, 0, 8, 0);
    ligneTexte->addWidget(txt);
    col->addLayout(ligneTexte);
    col->addSpacing(8);

    auto *bas = new QHBoxLayout;
    bas->setContentsMargins(0, 0, 8, 0);
    bas->setSpacing(10);
    bas->addStretch();
    int clique = -1;
    for (int i = 0; i < boutons.size(); ++i) {
        auto *bt = new QPushButton(Langue::tr(boutons[i].texte));
        bt->setProperty("role", boutons[i].role);
        bt->setCursor(Qt::PointingHandCursor);
        bt->setAutoDefault(false);
        if (i == boutons.size() - 1) bt->setDefault(true);
        QObject::connect(bt, &QPushButton::clicked, &f, [&f, &clique, i] { clique = i; f.accept(); });
        bas->addWidget(bt);
    }
    col->addLayout(bas);

    f.adjustSize();
    QWidget *ref = parent ? parent->window() : nullptr;
    const QRect zone = ref ? ref->frameGeometry()
                           : (QApplication::primaryScreen() ? QApplication::primaryScreen()->availableGeometry() : QRect());
    const QPoint fin = zone.isValid() ? zone.center() - QPoint(f.width() / 2, f.height() / 2) : f.pos();
    // apparition douce : monte de 12 px en fondu (200 ms)
    f.move(fin + QPoint(0, 12));
    f.setWindowOpacity(0.0);
    auto *a = new QVariantAnimation(&f);
    a->setDuration(200);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(a, &QVariantAnimation::valueChanged, &f, [&f, fin](const QVariant &v) {
        const double t = v.toDouble();
        f.setWindowOpacity(t);
        f.move(fin + QPoint(0, qRound(12 * (1 - t))));
    });
    QTimer::singleShot(0, a, [a] { a->start(); });
    f.exec();
    return clique;
}

} // namespace

bool supprimer(QWidget *parent, const QString &quoi, const QString &nom)
{
    return boite(parent, QString("Supprimer %1 ?").arg(quoi),
                 Langue::tr("%1 sera effacé pour de bon. Cette action est définitive.").arg(puce(nom)),
                 {{"Annuler", "secondaire"}, {QString("Supprimer %1").arg(quoi), "danger"}}) == 1;
}

bool confirmerDeconnexion(QWidget *parent, const QString &utilisateur)
{
    return boite(parent, "Se déconnecter ?",
                 Langue::tr("La session de %1 va se fermer. Le travail enregistré reste dans l'application.")
                     .arg(puce(utilisateur)),
                 {{"Annuler", "secondaire"}, {"Se déconnecter", "danger"}}) == 1;
}

bool confirmerAction(QWidget *parent, const QString &titre, const QString &texte, const QString &action, bool danger)
{
    return boite(parent, titre, texte, {{"Annuler", "secondaire"}, {action, danger ? "danger" : "principal"}}) == 1;
}

} // namespace Confirmation

//  MODULE DESIGN - même cadre pour toutes les fenêtres + relief 3D des cartes (voir cadre.h)

namespace {

//  Boutons du bas des fenêtres
enum Role { Aucun, Principal, Secondaire, Danger, Autre };

QString simplifier(QString t)
{
    t.remove('&');
    t = t.normalized(QString::NormalizationForm_D);
    QString r;
    for (const QChar c : t)
        if (c.category() != QChar::Mark_NonSpacing) r += c.toLower();
    return r.simplified();
}

Role roleDe(const QPushButton *b)
{
    const QString t = simplifier(Langue::texteOriginal(b));   // même rangement en arabe et en anglais
    if (t.isEmpty()) return Aucun;
    static const QStringList secondaires = {"annuler", "fermer", "retour", "precedent", "non", "plus tard", "quitter",
                                            "ignorer", "abandonner", "revenir"};
    static const QStringList dangers = {"supprimer", "refuser", "retirer", "effacer"};
    static const QStringList principaux = {"enregistrer", "valider", "confirmer", "ajouter", "creer", "imprimer",
                                           "envoyer", "suivant", "ok", "oui", "appliquer", "terminer", "generer",
                                           "exporter", "lancer", "commander", "accepter", "sauvegarder", "continuer",
                                           "utiliser", "payer", "encaisser", "signer", "mettre a jour", "telecharger",
                                           "passer", "demarrer", "reserver", "recevoir", "livrer", "expedier",
                                           "programmer", "planifier", "affecter", "verifier", "fabriquer"};
    auto commence = [&t](const QStringList &mots) {
        for (const QString &m : mots) {
            // le mot au début du libellé (après un symbole éventuel : « + Ajouter », « ✓ Valider »)
            static const QRegularExpression debut(QStringLiteral("^[^a-z0-9]*"));
            QString x = t;
            x.remove(debut);
            if (x == m || x.startsWith(m + ' ') || x.startsWith(m + ',') || x.startsWith(m + ':')) return true;
        }
        return false;
    };
    if (commence(secondaires)) return Secondaire;
    if (commence(dangers)) return Danger;
    if (commence(principaux)) return Principal;
    return Autre;
}

QBoxLayout *layoutContenant(QLayout *racine, QWidget *w)
{
    if (!racine) return nullptr;
    if (racine->indexOf(w) >= 0) return qobject_cast<QBoxLayout *>(racine);
    for (int i = 0; i < racine->count(); ++i) {
        QLayoutItem *it = racine->itemAt(i);
        if (QLayout *l = it->layout())
            if (QBoxLayout *r = layoutContenant(l, w)) return r;
        if (QWidget *enfant = it->widget())
            if (enfant->layout())
                if (QBoxLayout *r = layoutContenant(enfant->layout(), w)) return r;
    }
    return nullptr;
}

// Largeur minimale d'un bouton = son texte (et son icône) : il n'est jamais coupé quand la rangée est serrée
QString largeurTexte(const QPushButton *b, int marge = -1)
{
    QFont f("DS Manrope");
    f.setPixelSize(13);
    f.setWeight(QFont::Bold);
    const int texte = QFontMetrics(f).horizontalAdvance(b->text()) + 4 + (b->icon().isNull() ? 0 : b->iconSize().width() + 6);
    return marge < 0 ? QString("QPushButton{min-width:%1px;}").arg(qMax(110, texte))
                     : QString("QPushButton{min-width:%1px;padding:0 %2px;}").arg(texte).arg(marge);
}

void appliquerStyle(QPushButton *b, Role r)
{
    const QString role = r == Principal ? "principal" : (r == Danger ? "danger" : "secondaire");
    b->setProperty("role", role);
    b->setStyleSheet(Fenetre::styleBouton(role) + largeurTexte(b));
    b->setFixedHeight(Fenetre::HAUTEUR_BOUTON);
    b->setCursor(Qt::PointingHandCursor);
}

// Beaucoup de boutons dans une fenêtre étroite : marges réduites plutôt que des textes coupés
void serrerRangee(QBoxLayout *l, int place)
{
    QList<QPushButton *> boutons;
    int total = 0;
    for (int i = 0; i < l->count(); ++i)
        if (auto *b = qobject_cast<QPushButton *>(l->itemAt(i)->widget())) {
            if (b->isHidden() || !b->property("role").isValid()) continue;
            boutons << b;
            total += b->sizeHint().width() + l->spacing();
        }
    if (total <= place) return;
    for (QPushButton *b : boutons)
        b->setStyleSheet(Fenetre::styleBouton(b->property("role").toString()) + largeurTexte(b, 8));
}

// Une rangée de boutons (rien d'autre) : Supprimer | ressort | Autres, Annuler... | principal
void ranger(QBoxLayout *l)
{
    if (!l || (l->direction() != QBoxLayout::LeftToRight && l->direction() != QBoxLayout::RightToLeft)) return;
    QList<QPushButton *> boutons;
    for (int i = 0; i < l->count(); ++i) {
        QLayoutItem *it = l->itemAt(i);
        if (it->spacerItem()) continue;
        auto *b = qobject_cast<QPushButton *>(it->widget());
        if (!b) return;                       // un autre élément (total, case à cocher...) : on ne range pas
        boutons << b;
    }
    if (boutons.size() < 2) return;
    QList<QPushButton *> dangers, autres, secondaires, principaux;
    for (QPushButton *b : boutons) {
        switch (roleDe(b)) {
        case Danger: dangers << b; break;
        case Secondaire: secondaires << b; break;
        case Principal: principaux << b; break;
        default: autres << b; break;
        }
    }
    if (principaux.isEmpty()) return;          // pas de bouton principal : l'ordre du module est gardé
    while (l->count() > 0) {
        QLayoutItem *it = l->takeAt(0);
        if (!it->widget()) delete it;
        else delete it;                        // le widget reste enfant de la fenêtre, on le replace juste après
    }
    for (QPushButton *b : dangers) l->addWidget(b);
    l->addStretch(1);
    for (QPushButton *b : autres) l->addWidget(b);
    for (QPushButton *b : secondaires) l->addWidget(b);
    for (QPushButton *b : principaux) l->addWidget(b);
    l->setSpacing(10);
}

bool fenetreExclue(QDialog *d)
{
    return qobject_cast<QMessageBox *>(d) || qobject_cast<QFileDialog *>(d) || qobject_cast<QPrintDialog *>(d)
           || qobject_cast<QColorDialog *>(d) || qobject_cast<QProgressDialog *>(d) || qobject_cast<QInputDialog *>(d)
           || d->findChild<QFrame *>("boiteFenetre");   // fenêtres de message communes : déjà au bon style
}

void uniformiser(QDialog *d)
{
    if (d->property("_cadreFait").toBool() || fenetreExclue(d)) return;
    d->setProperty("_cadreFait", true);
    // la fenêtre prend d'abord sa vraie taille : sinon les boutons du milieu passent pour ceux du bas
    const QSize voulue = d->property("tailleVoulue").toSize();
    if (voulue.isValid() && d->screen())
        d->resize(voulue.boundedTo(d->screen()->availableGeometry().size() - QSize(24, 48)));
    if (d->layout()) d->layout()->activate();
    const int h = d->height();
    QList<QBoxLayout *> rangees;
    for (QPushButton *b : d->findChildren<QPushButton *>()) {
        if (b->isHidden() || b->property("role").isValid() || b->isCheckable()) continue;
        const Role r = roleDe(b);
        if (r == Aucun || r == Autre) continue;
        const int y = b->mapTo(d, QPoint(0, b->height() / 2)).y();
        if (y < h * 0.70) continue;           // seulement les boutons du bas de la fenêtre
        bool dansPage = false;                // « Retirer », « Ajouter »... dans une page qui défile : pas des boutons du bas
        for (QWidget *w = b->parentWidget(); w && w != d; w = w->parentWidget())
            if (qobject_cast<QScrollArea *>(w)) { dansPage = true; break; }
        if (dansPage) continue;
        appliquerStyle(b, r);
        if (QBoxLayout *l = layoutContenant(d->layout(), b))
            if (!rangees.contains(l)) rangees << l;
    }
    for (QBoxLayout *l : rangees) {
        // les « autres » boutons de la même rangée prennent le style secondaire
        for (int i = 0; i < l->count(); ++i)
            if (auto *b = qobject_cast<QPushButton *>(l->itemAt(i)->widget()))
                if (!b->property("role").isValid() && roleDe(b) == Autre && !b->isCheckable()) appliquerStyle(b, Secondaire);
        ranger(l);
        serrerRangee(l, d->width() - 40);
    }
}

//  Relief 3D des cartes
class Reflet : public QWidget
{
public:
    explicit Reflet(QWidget *carte) : QWidget(carte)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        hide();
    }
    QPointF pos01{0.5, 0.5};   // position du curseur dans la carte (0..1)
    double force = 0;          // 0 : rien, 1 : survol complet
    double rayon = 12;

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (force <= 0.01) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath forme;
        forme.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), rayon, rayon);
        p.setClipPath(forme);
        const QPointF c(pos01.x() * width(), pos01.y() * height());
        QRadialGradient g(c, qMax(width(), height()) * 0.85);
        g.setColorAt(0, QColor(255, 253, 248, int(70 * force)));
        g.setColorAt(0.45, QColor(255, 253, 248, int(18 * force)));
        g.setColorAt(1, QColor(255, 253, 248, 0));
        p.fillRect(rect(), g);
        // arête éclairée du côté du curseur (le bord « levé » de la carte)
        QLinearGradient arete(QPointF(width() * (1 - pos01.x()), height() * (1 - pos01.y())), c);
        arete.setColorAt(0, QColor(226, 113, 43, 0));
        arete.setColorAt(1, QColor(226, 113, 43, int(110 * force)));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QBrush(arete), 1.4));
        p.drawPath(forme);
    }
};

class Relief : public QObject
{
public:
    explicit Relief(QWidget *carte) : QObject(carte), m_carte(carte)
    {
        m_reflet = new Reflet(carte);
        const QString s = carte->styleSheet();
        static const QRegularExpression rx(QStringLiteral("border-radius\\s*:\\s*(\\d+)"));
        const auto m = rx.match(s);
        if (m.hasMatch()) m_reflet->rayon = m.captured(1).toDouble();
        // pas d'ombre QGraphicsEffect : elle forçait à redessiner toute la carte hors écran (lent sous Windows)
        m_minuteur.setInterval(16);
        m_minuteur.setTimerType(Qt::PreciseTimer);
        connect(&m_minuteur, &QTimer::timeout, this, [this] { tic(); });
        carte->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::Enter:
            m_minuteur.start();
            break;
        case QEvent::Resize:
            m_reflet->setGeometry(m_carte->rect());
            break;
        case QEvent::Hide:
            m_force = 0;
            m_minuteur.stop();
            appliquer();
            break;
        default:
            break;
        }
        return false;
    }

private:
    void tic()
    {
        const bool dessus = m_carte->isVisible() && m_carte->rect().contains(m_carte->mapFromGlobal(QCursor::pos()));
        QPointF cible(0.5, 0.5);
        if (dessus) {
            const QPointF p = m_carte->mapFromGlobal(QCursor::pos());
            cible = QPointF(qBound(0.0, p.x() / qMax(1, m_carte->width()), 1.0),
                            qBound(0.0, p.y() / qMax(1, m_carte->height()), 1.0));
        }
        const double k = 0.18;   // ressort doux : la carte rattrape le curseur
        m_pos += (cible - m_pos) * k;
        m_force += ((dessus ? 1.0 : 0.0) - m_force) * k;
        appliquer();
        if (!dessus && m_force < 0.01) {
            m_force = 0;
            appliquer();
            m_minuteur.stop();
        }
    }
    void appliquer()
    {
        if (m_ombre) {
            const double dx = (m_pos.x() - 0.5) * 2, dy = (m_pos.y() - 0.5) * 2;
            m_ombre->setBlurRadius(28 * m_force);
            m_ombre->setOffset(-dx * 9 * m_force, (8 - dy * 6) * m_force);
            m_ombre->setColor(QColor(10, 70, 76, int(58 * m_force)));
        }
        m_reflet->pos01 = m_pos;
        m_reflet->force = m_force;
        if (m_force > 0.01) {
            if (!m_reflet->isVisible()) {
                m_reflet->setGeometry(m_carte->rect());
                m_reflet->show();
            }
            m_reflet->raise();
            m_reflet->update();
        } else if (m_reflet->isVisible()) {
            m_reflet->hide();
        }
    }
    QWidget *m_carte;
    Reflet *m_reflet;
    QPointer<QGraphicsDropShadowEffect> m_ombre;
    QTimer m_minuteur;
    QPointF m_pos{0.5, 0.5};
    double m_force = 0;
};

bool estCarteChiffre(QFrame *f)
{
    if (f->isWindow() || f->property("_reliefVu").toBool()) return false;
    f->setProperty("_reliefVu", true);
    if (!qobject_cast<QMainWindow *>(f->window())) return false;
    if (f->objectName() == QLatin1String("carte")) return true;   // cartes des articles (page Produits)
    const QSize s = f->size();
    if (s.width() < 150 || s.width() > 440 || s.height() < 56 || s.height() > 150) return false;
    if (f->findChildren<QLabel *>().size() < 2) return false;
    if (f->findChild<QAbstractItemView *>() || f->findChild<QLineEdit *>() || f->findChild<QComboBox *>()
        || f->findChild<QPushButton *>())
        return false;
    // une carte de chiffres : en haut de sa page (rangée des statistiques)
    QWidget *page = f->parentWidget();
    while (page && page->parentWidget() && !page->parentWidget()->inherits("QStackedWidget")) page = page->parentWidget();
    if (!page) return false;
    const int y = f->mapTo(page, QPoint(0, 0)).y();
    return y >= 40 && y < 300;
}

// Infobulle d'un bouton qui n'en a pas : ce que fait le bouton (d'après son texte)
QString aideBouton(const QAbstractButton *b)
{
    QString t = b->text();
    t.remove('&');
    t = t.trimmed();
    t.remove(QRegularExpression("\\s*\\(\\d+\\)$"));   // « Confirmer (3) » -> « Confirmer »
    if (t.isEmpty() || t.size() < 2)
        return QString();
    static const QHash<QString, QString> aides = {
        {"Imprimer", "Aperçu puis impression : PDF, PNG ou imprimante"},
        {"Exporter", "Enregistrer la liste dans un fichier"},
        {"Modifier", "Modifier cet élément"},
        {"Supprimer", "Supprimer définitivement"},
        {"Annuler", "Fermer sans enregistrer"},
        {"Enregistrer", "Enregistrer les modifications"},
        {"Retour", "Revenir à la page précédente"},
        {"Fermer", "Fermer cette fenêtre"},
        {"Aide", "Ouvrir l'aide et le chatbot de l'application"},
        {"Déconnexion", "Se déconnecter de l'application"},
        {"Confirmer", "Valider et enregistrer"},
        {"Envoyer par e-mail", "Envoyer par e-mail aux personnes concernées"},
        {"Planning", "Ouvrir le planning"},
        {"Pièces d'usure", "Voir les pièces d'usure de la machine choisie"},
        {"Cadenas", "Bloquer ou débloquer la machine choisie (code secret)"},
        {"Devis", "Faire un devis pour un client"},
        {"Essayage", "Essayer l'article sur un mannequin (cabine d'essayage)"},
        {"Commander au fournisseur", "Passer une commande d'achat à un fournisseur"},
        {"Accueil", "Ouvrir le tableau de bord"},
        {"Employés", "Ouvrir la page Employés"},
        {"Produits", "Ouvrir la page Produits"},
        {"Commandes", "Ouvrir la page Commandes"},
        {"Clients", "Ouvrir la page Clients"},
        {"Fournisseurs", "Ouvrir la page Fournisseurs"},
        {"Équipements", "Ouvrir la page Équipements"},
        {"Stock", "Ouvrir la page Stock"},
    };
    const auto it = aides.constFind(t);
    if (it != aides.constEnd())
        return Langue::tr(it.value());
    if (t.startsWith('+'))
        return Langue::tr("Ajouter") + " : " + t.mid(1).trimmed();
    // à défaut, le texte du bouton, seulement s'il est coupé : sinon l'info-bulle répète ce qu'on lit déjà
    return b->width() < b->sizeHint().width() ? t : QString();
}

// Infobulles : même forme partout, claires ou sombres selon le mode
QString styleInfobulle()
{
    return QStringLiteral("QToolTip{background:%1;color:%2;border:1px solid %3;border-radius:8px;"
                          "padding:6px 10px;font-family:'DS Manrope';font-size:12px;font-weight:600;}")
        .arg(ModeSombre::actif() ? QStringLiteral("#17383C") : QStringLiteral("#FFFDF8"),
             ModeSombre::actif() ? QStringLiteral("#C4ECE2") : QStringLiteral("#0F6F74"),
             ModeSombre::actif() ? QStringLiteral("#2F8F92") : QStringLiteral("#13878A"));
}

// Qt donne à l'infobulle la feuille de style du widget survolé (texte pâle sur fond blanc en mode sombre) et la
// dessine dans une fenêtre carrée (coins blancs autour de l'arrondi) : on impose notre style et un fond transparent.
void preparerInfobulle(QWidget *bulle, QEvent::Type evenement)
{
    if (evenement == QEvent::Polish && !bulle->testAttribute(Qt::WA_WState_Created)) {
        bulle->setAttribute(Qt::WA_TranslucentBackground);
        bulle->setWindowFlags(bulle->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    } else if (evenement == QEvent::StyleChange || evenement == QEvent::Show) {
        const QString style = styleInfobulle();
        if (bulle->styleSheet() != style) bulle->setStyleSheet(style);   // avant que Qt calcule la taille
    }
}

class Filtre : public QObject
{
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if ((e->type() == QEvent::Polish || e->type() == QEvent::StyleChange || e->type() == QEvent::Show)
            && o->isWidgetType() && o->inherits("QTipLabel")) {
            preparerInfobulle(static_cast<QWidget *>(o), e->type());
            return false;
        }
        // Chaque bouton dit ce qu'il fait quand la souris passe dessus
        if (e->type() == QEvent::ToolTip) {
            if (auto *b = qobject_cast<QAbstractButton *>(o))
                if (b->toolTip().isEmpty()) {
                    const QString aide = aideBouton(b);
                    if (!aide.isEmpty()) b->setToolTip(aide);
                }
            return false;
        }
        if (e->type() == QEvent::Show && o->isWidgetType()) {
            if (auto *d = qobject_cast<QDialog *>(o)) uniformiser(d);
            else if (auto *s = qobject_cast<QScrollBar *>(o)) {
                // Une seule barre de défilement dans toute l'appli : fine, crème, arrondie, bordée
                // (posée sur la barre elle-même : elle passe avant les styles des pages)
                if (!s->property("_defilement").toBool()) {
                    s->setProperty("_defilement", true);
                    s->setStyleSheet(Cadre::styleDefilement());
                }
            }
            else if (o->metaObject() == &QFrame::staticMetaObject) {   // seulement les vrais cadres (pas les QLabel)
                auto *f = static_cast<QFrame *>(o);
                // les pages placent leurs cartes juste après l'affichage : on regarde un peu plus tard
                if (!f->property("_reliefVu").toBool() && !f->isWindow()) {
                    QPointer<QFrame> g(f);
                    QTimer::singleShot(400, f, [g] { if (g && g->isVisible() && estCarteChiffre(g)) Cadre::relief(g); });
                }
            }
        }
        return false;
    }
};

} // namespace

QString Cadre::styleDefilement()
{
    return QStringLiteral(
        "QScrollBar:vertical{background:#FAF6EF;width:10px;margin:2px 1px;border:1px solid #EAE2D5;border-radius:5px;}"
        "QScrollBar::handle:vertical{background:#FFFFFF;border:1px solid #DCD2C1;border-radius:4px;min-height:36px;}"
        "QScrollBar::handle:vertical:hover,QScrollBar::handle:vertical:pressed{background:#F3EDE3;border-color:#13878A;}"
        "QScrollBar:horizontal{background:#FAF6EF;height:10px;margin:1px 2px;border:1px solid #EAE2D5;border-radius:5px;}"
        "QScrollBar::handle:horizontal{background:#FFFFFF;border:1px solid #DCD2C1;border-radius:4px;min-width:36px;}"
        "QScrollBar::handle:horizontal:hover,QScrollBar::handle:horizontal:pressed{background:#F3EDE3;border-color:#13878A;}"
        "QScrollBar::add-line,QScrollBar::sub-line{width:0;height:0;border:none;background:none;}"
        "QScrollBar::add-page,QScrollBar::sub-page{background:none;}");
}

void Cadre::relief(QWidget *carte)
{
    if (!carte || carte->property("_relief").toBool()) return;
    carte->setProperty("_relief", true);
    new Relief(carte);
}

void Cadre::installer(QApplication &app)
{
    static bool fait = false;
    if (fait) return;
    fait = true;
    auto *f = new Filtre;
    f->setParent(&app);
    app.installEventFilter(f);

    // Infobulles aux couleurs de l'appli (et plus le jaune du système)
    QPalette pal = QToolTip::palette();
    pal.setColor(QPalette::ToolTipBase, QColor("#FFFDF8"));
    pal.setColor(QPalette::ToolTipText, QColor("#0F6F74"));
    pal.setColor(QPalette::Window, QColor("#FFFDF8"));
    pal.setColor(QPalette::WindowText, QColor("#0F6F74"));
    QToolTip::setPalette(pal);
    QFont police("DS Manrope");
    police.setPixelSize(12);
    police.setBold(true);
    QToolTip::setFont(police);
    app.setStyleSheet(app.styleSheet() + styleInfobulle());
}

// MODULE FOURNISSEURS - partie GRAPHIQUE : carte GPS (OpenStreetMap), voir cartegps.h

namespace {
const int TUILE = 256;
const char *AGENT = "DarElSan3aa/1.0 (application de gestion d'atelier, Qt)";

QString dossierCache()
{
    const QString d = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/tuiles_osm2";
    QDir().mkpath(d);
    return d;
}
QString cle(int x, int y, int z) { return QString("%1_%2_%3").arg(z).arg(x).arg(y); }

// Les rues restent lisibles mais discrètes : presque grises, teintées crème (ou pétrole foncé la nuit)
QPixmap adoucir(const QPixmap &pm, bool sombre)
{
    QImage im = pm.toImage().convertToFormat(QImage::Format_RGB32);
    for (int y = 0; y < im.height(); ++y) {
        QRgb *l = reinterpret_cast<QRgb *>(im.scanLine(y));
        for (int x = 0; x < im.width(); ++x) {
            const int r = qRed(l[x]), g = qGreen(l[x]), b = qBlue(l[x]), gris = (r * 77 + g * 150 + b * 29) >> 8;
            if (sombre) {
                const int v = 255 - gris;                          // 0 = fond, 255 = texte
                const bool eau = b > r + 25;
                l[x] = qRgb((eau ? 9 : 22) + v * 62 / 100, (eau ? 34 : 42) + v * 66 / 100, (eau ? 42 : 45) + v * 66 / 100);
            } else {
                const int rr = (r * 45 + gris * 55) / 100, gg = (g * 45 + gris * 55) / 100, bb = (b * 45 + gris * 55) / 100;
                l[x] = qRgb(76 + rr * 177 / 255, 82 + gg * 168 / 255, 80 + bb * 160 / 255);
            }
        }
    }
    return QPixmap::fromImage(im);
}
}

void CarteGps::ajouterTuile(const QString &k, const QPixmap &image)
{
    m_tuiles.insert(k, m_fondDoux ? adoucir(image, m_fondSombre) : image);
}

CarteGps::CarteGps(QWidget *parent) : QWidget(parent), m_reseau(new QNetworkAccessManager(this))
{
    setMinimumSize(260, 200);
    setMouseTracking(false);
    setCursor(Qt::OpenHandCursor);
    centrerSur(34.2, 9.6, 6);   // toute la Tunisie par défaut

    auto bouton = [this](const QString &texte) {
        auto *b = new QToolButton(this);
        b->setText(texte);
        b->setFixedSize(30, 30);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet("QToolButton{background:#FFFDF8;color:#13878A;border:1px solid #EAE2D5;border-radius:8px;"
                         "font-size:16px;font-weight:700;}QToolButton:hover{border-color:#13878A;}");
        return b;
    };
    m_plus = bouton("+");
    m_moins = bouton("−");
    connect(m_plus, &QToolButton::clicked, this, [this] { zoomer(1, QPointF(width() / 2.0, height() / 2.0)); });
    connect(m_moins, &QToolButton::clicked, this, [this] { zoomer(-1, QPointF(width() / 2.0, height() / 2.0)); });
}

QString CarteGps::lienItineraire(double lat, double lon)
{
    return QString("https://www.google.com/maps/dir/?api=1&destination=%1,%2")
        .arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6);
}

QString CarteGps::lienRecherche(const QString &adresse)
{
    return "https://www.google.com/maps/search/?api=1&query=" + QString::fromLatin1(QUrl::toPercentEncoding(adresse + ", Tunisie"));
}

QString CarteGps::lienCarte(double lat, double lon)
{
    return QString("https://www.google.com/maps/search/?api=1&query=%1,%2").arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6);
}

QPointF CarteGps::versMonde(double lat, double lon) const
{
    const double n = TUILE * std::pow(2.0, m_zoom);
    const double x = (lon + 180.0) / 360.0 * n;
    const double r = qDegreesToRadians(qBound(-85.0, lat, 85.0));
    const double y = (1.0 - std::log(std::tan(r) + 1.0 / std::cos(r)) / M_PI) / 2.0 * n;
    return QPointF(x, y);
}

void CarteGps::versGeo(const QPointF &monde, double &lat, double &lon) const
{
    const double n = TUILE * std::pow(2.0, m_zoom);
    lon = monde.x() / n * 360.0 - 180.0;
    lat = qRadiansToDegrees(std::atan(std::sinh(M_PI * (1 - 2 * monde.y() / n))));
}

void CarteGps::centrerSur(double lat, double lon, int zoom)
{
    m_zoom = qBound(3, zoom, 18);
    m_centre = versMonde(lat, lon);
    update();
}

void CarteGps::setPosition(double lat, double lon, bool centrer)
{
    m_aPosition = true;
    m_lat = lat;
    m_lon = lon;
    if (centrer) centrerSur(lat, lon, qMax(m_zoom, 15));
    update();
}

void CarteGps::effacerPosition()
{
    m_aPosition = false;
    update();
}

void CarteGps::zoomer(int delta, const QPointF &autour)
{
    const int nouveau = qBound(3, m_zoom + delta, 18);
    if (nouveau == m_zoom) return;
    m_vueLibre = true;
    double lat, lon;
    const QPointF coin = m_centre - QPointF(width() / 2.0, height() / 2.0);
    versGeo(coin + autour, lat, lon);   // le point sous la souris reste sous la souris
    m_zoom = nouveau;
    m_centre = versMonde(lat, lon) - autour + QPointF(width() / 2.0, height() / 2.0);
    update();
}

void CarteGps::demanderTuile(int x, int y, int z)
{
    const QString k = cle(x, y, z);
    if (m_enCours.contains(k)) return;
    const QString fichier = dossierCache() + "/" + k + ".png";
    if (QFile::exists(fichier)) {
        QPixmap pm(fichier);
        if (!pm.isNull()) { ajouterTuile(k, pm); return; }
    }
    m_enCours.insert(k);
    // fond OpenStreetMap standard (gratuit, sans clé)
    QNetworkRequest req(QUrl(QString("https://tile.openstreetmap.org/%1/%2/%3.png").arg(z).arg(x).arg(y)));
    req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
    QNetworkReply *rep = m_reseau->get(req);
    connect(rep, &QNetworkReply::finished, this, [this, rep, k, fichier] {
        rep->deleteLater();
        m_enCours.remove(k);
        if (rep->error() != QNetworkReply::NoError) return;
        const QByteArray donnees = rep->readAll();
        QPixmap pm;
        if (!pm.loadFromData(donnees)) return;
        QFile f(fichier);
        if (f.open(QIODevice::WriteOnly)) f.write(donnees);
        if (m_tuiles.size() > 400) m_tuiles.clear();
        ajouterTuile(k, pm);
        update();
    });
}

//  Plusieurs lieux nommés
void CarteGps::setReperes(const QVector<RepereCarte> &reperes)
{
    auto cles = [](const QVector<RepereCarte> &l) {
        QStringList s;
        for (const RepereCarte &r : l) s << QString("%1/%2/%3").arg(r.id).arg(r.lat).arg(r.lon);
        s.sort();
        return s;
    };
    const bool memes = cles(m_reperes) == cles(reperes);   // seule la couleur a changé : la vue ne bouge pas
    m_reperes = reperes;
    setMouseTracking(!reperes.isEmpty());
    if (!memes) { m_aCadrer = true; m_vueLibre = false; cadrerReperes(); }
    update();
}

void CarteGps::cadrerReperes()
{
    if (m_reperes.isEmpty() || width() < 420 || height() < 300) return;   // refait au premier affichage (resizeEvent)
    double la0 = 90, la1 = -90, lo0 = 180, lo1 = -180;
    for (const RepereCarte &r : m_reperes) {
        la0 = qMin(la0, r.lat); la1 = qMax(la1, r.lat);
        lo0 = qMin(lo0, r.lon); lo1 = qMax(lo1, r.lon);
    }
    // place pour les étiquettes tout autour et pour la légende en bas
    const double l = width() - 260, h = height() - 190;
    for (int z = 13; z >= 5; --z) {
        m_zoom = z;
        const QPointF a = versMonde(la1, lo0), b = versMonde(la0, lo1);
        if ((b.x() - a.x() <= l && b.y() - a.y() <= h) || z == 5) {
            m_centre = (a + b) / 2;
            break;
        }
    }
    m_aCadrer = false;
    update();
}

void CarteGps::choisirRepere(const QString &id)
{
    m_choisi = id;
    for (const RepereCarte &r : m_reperes)
        if (r.id == id && !m_aCadrer) {
            const QPointF p = versMonde(r.lat, r.lon) - m_centre + QPointF(width() / 2.0, height() / 2.0);
            if (!QRectF(rect()).adjusted(40, 40, -40, -60).contains(p)) m_centre = versMonde(r.lat, r.lon);
        }
    update();
}

QString CarteGps::repereSous(const QPointF &pos) const
{
    if (m_zones.contains(m_choisi) && m_zones.value(m_choisi).contains(pos)) return m_choisi;
    for (auto z = m_zones.cbegin(); z != m_zones.cend(); ++z)
        if (z.value().contains(pos)) return z.key();
    for (auto z = m_points.cbegin(); z != m_points.cend(); ++z)
        if (QLineF(z.value(), pos).length() < 11) return z.key();
    return QString();
}

void CarteGps::dessinerReperes(QPainter &p, const QPointF &coin)
{
    m_zones.clear();
    m_points.clear();
    if (m_reperes.isEmpty()) return;
    const bool nuit = ModeSombre::actif();
    QFont f = font();
    f.setFamilies({"DS Manrope"});
    f.setPixelSize(12);
    f.setBold(true);
    const QFontMetricsF fm(f);

    QList<QRectF> pris;                        // boutons, légende et étiquettes déjà posées
    for (const QObject *o : children())
        if (auto *w = qobject_cast<const QWidget *>(o); w && !w->isWindow() && w->isVisible()) pris << QRectF(w->geometry()).adjusted(-4, -4, 4, 4);
    QList<const RepereCarte *> ordre;
    for (const RepereCarte &r : m_reperes) {
        const QPointF c = versMonde(r.lat, r.lon) - coin;
        if (!QRectF(rect()).adjusted(-20, -20, 20, 20).contains(c)) continue;
        m_points.insert(r.id, c);
        if (r.id == m_choisi) ordre.prepend(&r); else ordre << &r;   // la boutique choisie se place la première
    }
    const QList<QRectF> fixes = pris;
    for (const QPointF &c : m_points) pris << QRectF(c.x() - 8, c.y() - 8, 16, 16);
    const QRectF vue = QRectF(rect()).adjusted(8, 8, -8, -22);
    for (const RepereCarte *r : ordre) {
        const QPointF c = m_points.value(r->id);
        const double l = qMin(200.0, fm.horizontalAdvance(r->nom)) + 38, h = 30;
        QList<QPointF> essais = {{0, -30}, {l / 2 + 16, 0}, {-l / 2 - 16, 0}, {0, 30}};
        for (double d : {66.0, 102.0, 138.0})
            for (const QPointF &s : {QPointF(0, -1), QPointF(0, 1), QPointF(1, -.55), QPointF(-1, -.55), QPointF(1, .55), QPointF(-1, .55)})
                essais << QPointF(s.x() * (l / 2 + d * .4), s.y() * d);
        for (const QPointF &e : std::as_const(essais)) {
            const QRectF z(c.x() + e.x() - l / 2, c.y() + e.y() - h / 2, l, h);
            if (!vue.contains(z)) continue;
            bool libre = true;
            for (const QRectF &x : std::as_const(pris)) if (x.intersects(z.adjusted(-3, -3, 3, 3))) { libre = false; break; }
            if (!libre) continue;
            m_zones.insert(r->id, z);
            pris << z;
            break;
        }
        if (r->id == m_choisi && !m_zones.contains(r->id))   // toujours nommée, même dans un quartier plein
            m_zones.insert(r->id, QRectF(qBound(8.0, c.x() - l / 2, qMax(8.0, width() - l - 8)), qBound(8.0, c.y() - 45, height() - 52.0), l, h));
    }
    // traits, puis points, puis étiquettes
    for (const RepereCarte *r : ordre) {
        if (!m_zones.contains(r->id)) continue;
        const QRectF z = m_zones.value(r->id);
        const QPointF c = m_points.value(r->id);
        const QPointF proche(qBound(z.left() + 14, c.x(), z.right() - 14), qBound(z.top(), c.y(), z.bottom()));
        p.setPen(QPen(r->couleur, 2));
        p.drawLine(c, proche);
    }
    for (auto it = ordre.crbegin(); it != ordre.crend(); ++it) {
        const RepereCarte &r = **it;
        const QPointF c = m_points.value(r.id);
        const double rayon = r.id == m_choisi ? 8 : 6;
        p.setPen(QPen(QColor("#FFFDF8"), 2));
        p.setBrush(r.couleur);
        p.drawEllipse(c, rayon, rayon);
        if (r.approximatif) { p.setPen(Qt::NoPen); p.setBrush(QColor("#FFFDF8")); p.drawEllipse(c, rayon - 3.5, rayon - 3.5); }
    }
    p.setFont(f);
    for (auto it = ordre.crbegin(); it != ordre.crend(); ++it) {
        const RepereCarte &r = **it;
        if (!m_zones.contains(r.id)) continue;
        const QRectF z = m_zones.value(r.id);
        const bool choisi = r.id == m_choisi, survol = r.id == m_survol;
        p.setPen(Qt::NoPen);
        for (int i = 3; i > 0; --i) {
            p.setBrush(QColor(10, 40, 42, nuit ? 40 : 14));
            p.drawRoundedRect(z.adjusted(-i, -i + 2, i, i + 2), 15 + i, 15 + i);
        }
        const QColor fond = choisi ? r.couleur : nuit ? QColor("#17383B") : QColor("#FFFDF8");
        p.setPen(choisi ? QPen(fond, 1) : QPen(survol ? r.couleur : nuit ? QColor("#2C5356") : QColor("#EAE2D5"), survol ? 1.5 : 1));
        p.setBrush(fond);
        p.drawRoundedRect(z, 15, 15);
        const QPointF o(z.left() + 16, z.center().y());
        p.setPen(Qt::NoPen);
        p.setBrush(choisi ? QColor("#FFFDF8") : r.couleur);
        p.drawEllipse(o, 5, 5);
        if (r.approximatif) { p.setBrush(fond); p.drawEllipse(o, 2.5, 2.5); }
        p.setPen(choisi ? QColor("#FFFDF8") : nuit ? QColor("#E9F2EF") : QColor("#16363A"));
        const QRectF t = z.adjusted(27, 0, -10, 0);
        p.drawText(t, Qt::AlignVCenter | Qt::AlignLeft | Qt::AlignAbsolute, fm.elidedText(r.nom, Qt::ElideRight, t.width() + 1));
    }
}

void CarteGps::paintEvent(QPaintEvent *)
{
    if (m_fondDoux && m_fondSombre != ModeSombre::actif()) { m_fondSombre = ModeSombre::actif(); m_tuiles.clear(); }
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath forme;
    forme.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
    p.setClipPath(forme);
    p.fillRect(rect(), m_fondSombre ? QColor("#1B3437") : QColor("#F3EDE3"));

    const QPointF coin = m_centre - QPointF(width() / 2.0, height() / 2.0);
    const int nb = 1 << m_zoom;
    const int x0 = int(std::floor(coin.x() / TUILE)), y0 = int(std::floor(coin.y() / TUILE));
    const int x1 = int(std::floor((coin.x() + width()) / TUILE)), y1 = int(std::floor((coin.y() + height()) / TUILE));
    for (int ty = y0; ty <= y1; ++ty) {
        if (ty < 0 || ty >= nb) continue;
        for (int tx = x0; tx <= x1; ++tx) {
            const int xw = ((tx % nb) + nb) % nb;
            const QString k = cle(xw, ty, m_zoom);
            const QPointF pos(tx * TUILE - coin.x(), ty * TUILE - coin.y());
            if (m_tuiles.contains(k)) p.drawPixmap(pos, m_tuiles.value(k));
            else {
                demanderTuile(xw, ty, m_zoom);
                if (m_tuiles.contains(k)) { p.drawPixmap(pos, m_tuiles.value(k)); continue; }
                for (int d = 1; d <= 3; ++d) {   // en attendant : l'image du zoom précédent, agrandie
                    const auto parent = m_tuiles.constFind(cle(xw >> d, ty >> d, m_zoom - d));
                    if (parent == m_tuiles.constEnd()) continue;
                    const int c = TUILE >> d, masque = (1 << d) - 1;
                    p.drawPixmap(QRectF(pos, QSizeF(TUILE, TUILE)), *parent, QRectF((xw & masque) * c, (ty & masque) * c, c, c));
                    break;
                }
            }
        }
    }

    // épingle orange
    if (m_aPosition) {
        const QPointF c = versMonde(m_lat, m_lon) - coin;
        QPainterPath pin;
        pin.moveTo(c);
        pin.cubicTo(c + QPointF(-4, -10), c + QPointF(-13, -16), c + QPointF(-13, -26));
        pin.arcTo(QRectF(c.x() - 13, c.y() - 39, 26, 26), 180, -180);
        pin.cubicTo(c + QPointF(13, -16), c + QPointF(4, -10), c);
        p.setPen(QPen(QColor("#FFFDF8"), 2));
        p.setBrush(QColor("#E2712B"));
        p.drawPath(pin);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#FFFDF8"));
        p.drawEllipse(c + QPointF(0, -26), 4.5, 4.5);
    }

    dessinerReperes(p, coin);

    // mention obligatoire des données OpenStreetMap
    QFont f = font();
    f.setPixelSize(10);
    p.setFont(f);
    const QString mention = QString::fromUtf8("© OpenStreetMap");
    const QRectF r(width() - 104, height() - 18, 100, 16);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 253, 248, 210));
    p.drawRoundedRect(r, 4, 4);
    p.setPen(QColor("#4B6461"));
    p.drawText(r, Qt::AlignCenter, mention);

    p.setClipping(false);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(m_fondSombre ? QColor("#2C5356") : QColor("#EAE2D5"), 1));
    p.drawPath(forme);
}

void CarteGps::resizeEvent(QResizeEvent *)
{
    m_plus->move(width() - 40, 10);
    m_moins->move(width() - 40, 44);
    if (m_aCadrer || (!m_reperes.isEmpty() && !m_vueLibre)) cadrerReperes();
}

void CarteGps::mousePressEvent(QMouseEvent *e)
{
    m_appui = m_dernier = e->position().toPoint();
    m_glisse = false;
    if (!m_choix) setCursor(Qt::ClosedHandCursor);
}

void CarteGps::mouseMoveEvent(QMouseEvent *e)
{
    if (!(e->buttons() & Qt::LeftButton)) {
        if (m_reperes.isEmpty()) return;
        const QString id = repereSous(e->position());
        if (id == m_survol) return;
        m_survol = id;
        setCursor(id.isEmpty() ? Qt::OpenHandCursor : Qt::PointingHandCursor);
        QString aide;
        for (const RepereCarte &r : m_reperes) if (r.id == id) aide = r.detail;
        setToolTip(aide);
        if (aide.isEmpty()) QToolTip::hideText();
        update();
        return;
    }
    const QPoint pos = e->position().toPoint();
    if ((pos - m_appui).manhattanLength() > 4) m_glisse = true;
    if (m_glisse) {
        m_vueLibre = true;
        m_centre -= QPointF(pos - m_dernier);
        m_dernier = pos;
        update();
    }
}

void CarteGps::mouseReleaseEvent(QMouseEvent *e)
{
    if (!m_choix) setCursor(Qt::OpenHandCursor);
    if (!m_glisse && e->button() == Qt::LeftButton && !m_reperes.isEmpty()) {
        const QString id = repereSous(e->position());
        if (!id.isEmpty()) { setCursor(Qt::PointingHandCursor); emit repereClique(id); return; }
    }
    if (m_glisse || !m_choix || e->button() != Qt::LeftButton) return;
    double lat, lon;
    versGeo(m_centre - QPointF(width() / 2.0, height() / 2.0) + e->position(), lat, lon);
    setPosition(lat, lon, false);
    emit positionChoisie(lat, lon);
    retrouverAdresse(lat, lon);
}

void CarteGps::mouseDoubleClickEvent(QMouseEvent *e)
{
    const QString id = m_reperes.isEmpty() ? QString() : repereSous(e->position());
    if (!id.isEmpty()) emit repereDoubleClic(id);
    else QWidget::mouseDoubleClickEvent(e);
}

void CarteGps::wheelEvent(QWheelEvent *e)
{
    zoomer(e->angleDelta().y() > 0 ? 1 : -1, e->position());
}

// Lit une position dans un texte collé : lien Google Maps (« @36.75,10.22 », « q=36.75,10.22 », « !3d36.75!4d10.22 »)
// ou simplement « 36.7512, 10.2234 ». Renvoie false s'il n'y a pas de coordonnées.
bool CarteGps::lirePosition(const QString &texte, double &lat, double &lon)
{
    static const QRegularExpression formes[] = {
        QRegularExpression("!3d(-?\\d+\\.\\d+)!4d(-?\\d+\\.\\d+)"),
        QRegularExpression("@(-?\\d+\\.\\d+),\\s*(-?\\d+\\.\\d+)"),
        QRegularExpression("[?&](?:q|query|destination|ll)=(-?\\d+\\.\\d+)(?:,|%2C)\\s*(-?\\d+\\.\\d+)"),
        QRegularExpression("^\\s*(-?\\d{1,2}\\.\\d+)\\s*[,; ]\\s*(-?\\d{1,3}\\.\\d+)\\s*$"),
    };
    for (const QRegularExpression &re : formes) {
        const QRegularExpressionMatch m = re.match(texte);
        if (!m.hasMatch()) continue;
        lat = m.captured(1).toDouble();
        lon = m.captured(2).toDouble();
        if (qAbs(lat) <= 90 && qAbs(lon) <= 180) return true;
    }
    return false;
}

// Adresse -> position. Ordre : coordonnées ou lien Google Maps collés (le plus fiable),
// lien court Google Maps (on suit la redirection), sinon recherche de l'adresse EN TUNISIE (Nominatim).
void CarteGps::chercherAdresse(const QString &adresse)
{
    const QString texte = adresse.trimmed();
    if (texte.isEmpty()) return;
    double lat, lon;
    if (lirePosition(texte, lat, lon)) {
        setPosition(lat, lon, true);
        emit positionChoisie(lat, lon);
        retrouverAdresse(lat, lon);
        return;
    }
    if (texte.startsWith("http", Qt::CaseInsensitive)) {   // lien court maps.app.goo.gl / goo.gl/maps
        QNetworkRequest req{QUrl(texte)};
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
        QNetworkReply *rep = m_reseau->get(req);
        connect(rep, &QNetworkReply::finished, this, [this, rep] {
            rep->deleteLater();
            double la, lo;
            const QString finale = QUrl::fromPercentEncoding(rep->url().toString().toUtf8());
            if (lirePosition(finale, la, lo) || lirePosition(QString::fromUtf8(rep->read(200000)), la, lo)) {
                setPosition(la, lo, true);
                emit positionChoisie(la, lo);
                retrouverAdresse(la, lo);
            } else {
                emit rechercheEchouee("Ce lien ne contient pas de position. Dans Google Maps, faites un clic droit sur "
                                      "l'endroit et copiez les chiffres (ex. 36.7512, 10.2234), puis collez-les ici.");
            }
        });
        return;
    }
    chercherNominatim(texte, 0);
}

void CarteGps::chercherNominatim(const QString &adresse, int essai)
{
    // Les adresses longues (« N° 8 rue ..., zone 1, Saint Gobain, Ben Arous, 2080 ») sont souvent introuvables
    // en entier : on enlève le début petit à petit (rue -> quartier -> ville) jusqu'à trouver.
    QStringList morceaux = adresse.split(',', Qt::SkipEmptyParts);
    for (QString &m : morceaux) m = m.trimmed();
    morceaux.removeAll(QString());
    morceaux.removeIf([](const QString &m) { return m.compare("Tunisie", Qt::CaseInsensitive) == 0
                                                   || m.compare("Tunisia", Qt::CaseInsensitive) == 0; });
    if (essai >= morceaux.size()) {
        emit rechercheEchouee("Adresse introuvable en Tunisie. Collez plutôt la position copiée de Google Maps "
                              "(clic droit sur l'endroit → les chiffres, ex. 36.7512, 10.2234), ou cliquez sur la carte.");
        return;
    }
    const QString q0 = morceaux.mid(essai).join(", ");
    QUrl url("https://nominatim.openstreetmap.org/search");
    QUrlQuery q;
    q.addQueryItem("q", q0);
    q.addQueryItem("format", "json");
    q.addQueryItem("limit", "1");
    q.addQueryItem("countrycodes", "tn");          // seulement en Tunisie
    q.addQueryItem("accept-language", "fr");
    url.setQuery(q);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
    QNetworkReply *rep = m_reseau->get(req);
    connect(rep, &QNetworkReply::finished, this, [this, rep, adresse, essai] {
        rep->deleteLater();
        if (rep->error() != QNetworkReply::NoError) {
            emit rechercheEchouee("Pas de connexion Internet : la carte ne peut pas chercher l'adresse.");
            return;
        }
        const QJsonArray res = QJsonDocument::fromJson(rep->readAll()).array();
        if (res.isEmpty()) {
            QTimer::singleShot(1100, this, [this, adresse, essai] { chercherNominatim(adresse, essai + 1); });  // 1 demande / s
            return;
        }
        const QJsonObject o = res.first().toObject();
        const double lat = o.value("lat").toString().toDouble(), lon = o.value("lon").toString().toDouble();
        setPosition(lat, lon, true);
        emit positionChoisie(lat, lon);
        if (essai > 0)
            emit rechercheEchouee("Seule une partie de l'adresse a été trouvée : vérifiez l'épingle et déplacez-la "
                                  "d'un clic si besoin.");
    });
}

// Position -> adresse (pour remplir le champ quand on clique sur la carte)
void CarteGps::retrouverAdresse(double lat, double lon)
{
    QUrl url("https://nominatim.openstreetmap.org/reverse");
    QUrlQuery q;
    q.addQueryItem("lat", QString::number(lat, 'f', 6));
    q.addQueryItem("lon", QString::number(lon, 'f', 6));
    q.addQueryItem("format", "json");
    q.addQueryItem("addressdetails", "1");
    q.addQueryItem("accept-language", "fr");
    url.setQuery(q);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
    QNetworkReply *rep = m_reseau->get(req);
    connect(rep, &QNetworkReply::finished, this, [this, rep, lat, lon] {
        rep->deleteLater();
        if (rep->error() != QNetworkReply::NoError) return;
        const QJsonObject o = QJsonDocument::fromJson(rep->readAll()).object();
        const QString texte = o.value("display_name").toString();
        if (texte.isEmpty()) return;
        const QJsonObject a = o.value("address").toObject();
        QStringList lieux;
        QString commune;
        for (const char *cle : {"town", "city", "village", "municipality", "state_district", "city_district",
                                "suburb", "county", "quarter", "neighbourhood", "hamlet", "locality", "residential", "state"}) {
            QString nom = a.value(QLatin1String(cle)).toString().trimmed();
            for (const QString &debut : {QStringLiteral("Délégation "), QStringLiteral("Gouvernorat ")})
                if (nom.startsWith(debut, Qt::CaseInsensitive)) nom = nom.mid(debut.size());
            if (nom.isEmpty()) continue;
            if (commune.isEmpty()) commune = nom;
            lieux.removeAll(nom);   // le gouvernorat reste le dernier de la liste
            lieux << nom;
        }
        if (!lieux.isEmpty()) emit lieuTrouve(lat, lon, lieux, commune);
        emit adresseTrouvee(texte);
    });
}

//  Suggestions d'adresses pendant la frappe (service gratuit Photon, fait pour ça ; limité à la Tunisie)
void CarteGps::brancherSuggestions(QLineEdit *champ)
{
    auto *modele = new QStandardItemModel(champ);
    auto *completeur = new QCompleter(modele, champ);
    completeur->setCompletionMode(QCompleter::UnfilteredPopupCompletion);   // la liste vient du service
    completeur->setCaseSensitivity(Qt::CaseInsensitive);
    completeur->setMaxVisibleItems(7);
    completeur->setWidget(champ);
    QAbstractItemView *liste = completeur->popup();
    liste->setStyleSheet("QListView{background:#FFFFFF;border:1px solid #EAE2D5;border-radius:10px;padding:4px;"
                         "font-family:'DS Manrope';font-size:13px;color:#16363A;outline:0;}"
                         "QListView::item{padding:8px 10px;border-radius:6px;}"
                         "QListView::item:selected,QListView::item:hover{background:#F3EDE3;color:#13878A;}");

    auto *attente = new QTimer(champ);
    attente->setSingleShot(true);
    attente->setInterval(350);   // on attend que la personne arrête de taper
    connect(champ, &QLineEdit::textEdited, attente, [attente] { attente->start(); });

    connect(attente, &QTimer::timeout, this, [this, champ, modele, completeur] {
        const QString texte = champ->text().trimmed();
        double la, lo;
        if (texte.size() < 3 || texte.startsWith("http", Qt::CaseInsensitive) || lirePosition(texte, la, lo)) {
            completeur->popup()->hide();
            return;
        }
        if (m_suggestionEnCours) m_suggestionEnCours->abort();
        QUrl url("https://photon.komoot.io/api/");
        QUrlQuery q;
        q.addQueryItem("q", texte);
        q.addQueryItem("limit", "7");
        q.addQueryItem("lang", "fr");
        q.addQueryItem("bbox", "7.5,30.2,11.7,37.6");   // la Tunisie
        url.setQuery(q);
        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
        QNetworkReply *rep = m_reseau->get(req);
        m_suggestionEnCours = rep;
        connect(rep, &QNetworkReply::finished, this, [this, rep, champ, modele, completeur] {
            rep->deleteLater();
            if (m_suggestionEnCours == rep) m_suggestionEnCours = nullptr;
            if (rep->error() != QNetworkReply::NoError) return;
            const QJsonArray res = QJsonDocument::fromJson(rep->readAll()).object().value("features").toArray();
            modele->clear();
            QSet<QString> dejaVu;
            for (const QJsonValue &v : res) {
                const QJsonObject o = v.toObject();
                const QJsonObject pr = o.value("properties").toObject();
                if (pr.value("countrycode").toString().compare("TN", Qt::CaseInsensitive) != 0) continue;
                QStringList morceaux;
                const QString rue = (pr.value("housenumber").toString() + " " + pr.value("street").toString()).trimmed();
                for (const QString &m : {pr.value("name").toString(), rue, pr.value("district").toString(),
                                         pr.value("city").toString(), pr.value("county").toString(),
                                         pr.value("state").toString(), pr.value("postcode").toString()})
                    if (!m.isEmpty() && !morceaux.contains(m)) morceaux << m;
                const QString libelle = morceaux.join(", ");
                if (libelle.isEmpty() || dejaVu.contains(libelle)) continue;
                dejaVu.insert(libelle);
                const QJsonArray c = o.value("geometry").toObject().value("coordinates").toArray();
                auto *item = new QStandardItem(libelle);
                item->setData(c.at(1).toDouble(), Qt::UserRole);       // latitude
                item->setData(c.at(0).toDouble(), Qt::UserRole + 1);   // longitude
                modele->appendRow(item);
            }
            if (modele->rowCount() > 0 && champ->hasFocus()) {
                completeur->setCompletionPrefix(QString());
                completeur->complete(QRect(0, 0, champ->width(), champ->height()));
            } else {
                completeur->popup()->hide();
            }
        });
    });

    connect(completeur, QOverload<const QModelIndex &>::of(&QCompleter::activated), this,
            [this, champ](const QModelIndex &i) {
        const double lat = i.data(Qt::UserRole).toDouble(), lon = i.data(Qt::UserRole + 1).toDouble();
        champ->setText(i.data().toString());
        setPosition(lat, lon, true);
        emit positionChoisie(lat, lon);
    });
}

namespace {
const QColor TEAL_CAL("#13878A"), NUIT_CAL("#0F6F74"), TEXTE_CAL("#16363A"), GRIS_CAL("#4B6461"), TRAIT_CAL("#EAE2D5"), CREME_CAL("#FAF6EF"),
    ORANGE_CAL("#E2712B");
const qreal LARGEUR_HEURES = 58, HAUT_JOURS = 58, HAUTEUR_PUCE = 24;

QFont policeCal(int px, bool gras = false)
{
    QFont f("DS Manrope");
    f.setPixelSize(px);
    f.setBold(gras);
    return f;
}
// fond d'un créneau : sa couleur en très clair, ou en très foncé en mode sombre
QColor fondDe(const QColor &c)
{
    if (ModeSombre::actif())
        return QColor::fromRgbF(0.08 + c.redF() * 0.22, 0.15 + c.greenF() * 0.18, 0.16 + c.blueF() * 0.18);
    return QColor::fromRgbF(1 - (1 - c.redF()) * 0.16, 1 - (1 - c.greenF()) * 0.16, 1 - (1 - c.blueF()) * 0.16);
}
// titre d'un créneau, lisible sur ce fond
QColor titreDe(const QColor &c) { return ModeSombre::actif() ? c.lighter(c.lightnessF() < 0.4 ? 210 : 150) : c.darker(140); }
} // namespace

CalendrierSemaine::CalendrierSemaine(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumSize(640, 460);
    m_lundi = QDate::currentDate().addDays(1 - QDate::currentDate().dayOfWeek());
    m_minuteur = new QTimer(this);
    m_minuteur->setInterval(60000);
    connect(m_minuteur, &QTimer::timeout, this, qOverload<>(&QWidget::update));
}

void CalendrierSemaine::setSemaine(const QDate &lundi, int nbJours)
{
    m_lundi = lundi;
    m_nbJours = qBound(1, nbJours, 7);
    calculer();
    update();
}

void CalendrierSemaine::setHeures(int premiere, int derniere)
{
    m_premiere = qBound(0, premiere, 23);
    m_derniere = qBound(m_premiere + 1, derniere, 24);
    calculer();
    update();
}

void CalendrierSemaine::setEvenements(const QList<EvenementCalendrier> &evenements)
{
    m_ev = evenements;
    m_survol = -1;
    calculer();
    update();
}

void CalendrierSemaine::showEvent(QShowEvent *) { m_minuteur->start(); calculer(); }
void CalendrierSemaine::hideEvent(QHideEvent *) { m_minuteur->stop(); }

QRectF CalendrierSemaine::zoneGrille() const
{
    return QRectF(margeGauche(), HAUT_JOURS + m_hauteurBande, width() - margeGauche() - 8,
                  height() - HAUT_JOURS - m_hauteurBande - 16);
}

qreal CalendrierSemaine::margeGauche() const
{
    return m_liste ? 10 : LARGEUR_HEURES;   // en liste, pas de colonne des heures
}

void CalendrierSemaine::setModeListe(bool liste)
{
    if (m_liste == liste) return;
    m_liste = liste;
    calculer();
    update();
}

qreal CalendrierSemaine::yHeure(const QTime &t) const
{
    const QRectF g = zoneGrille();
    const qreal minutes = (t.hour() - m_premiere) * 60 + t.minute();
    return g.top() + g.height() * qBound(0.0, minutes / ((m_derniere - m_premiere) * 60.0), 1.0);
}

void CalendrierSemaine::calculer()
{
    m_places.clear();
    // bande « journée » : autant de lignes que le jour le plus chargé (au plus 3)
    int maxJournee = 0;
    for (int j = 0; j < m_nbJours; ++j) {
        const QDate d = m_lundi.addDays(j);
        int n = 0;
        for (const auto &e : m_ev) if (!m_liste && e.jour == d && !e.debut.isValid()) ++n;   // en liste : tout est empilé
        maxJournee = qMax(maxJournee, n);
    }
    m_hauteurBande = maxJournee ? 8 + qMin(maxJournee, 3) * (HAUTEUR_PUCE + 4) : 0;
    const QRectF g = zoneGrille();
    const qreal lJour = g.width() / m_nbJours;
    for (int j = 0; j < m_nbJours; ++j) {
        const QDate d = m_lundi.addDays(j);
        const qreal x = g.left() + j * lJour;
        // journée
        int k = 0;
        for (int i = 0; i < m_ev.size(); ++i) {
            if (m_liste || m_ev[i].jour != d || m_ev[i].debut.isValid()) continue;
            if (k < 3) m_places << Place{i, QRectF(x + 4, HAUT_JOURS + 4 + k * (HAUTEUR_PUCE + 4), lJour - 8, HAUTEUR_PUCE)};
            ++k;
        }
        // créneaux avec heures : colonnes côte à côte quand ils se chevauchent
        QList<int> idx;
        for (int i = 0; i < m_ev.size(); ++i)
            if (m_ev[i].jour == d && (m_liste || m_ev[i].debut.isValid())) idx << i;
        std::stable_sort(idx.begin(), idx.end(), [this](int a, int b) {
            const bool ja = !m_ev[a].debut.isValid(), jb = !m_ev[b].debut.isValid();
            if (ja != jb) return ja;   // la journée d'abord
            return m_ev[a].debut < m_ev[b].debut;
        });
        if (m_liste) {   // cartes empilées, toute la largeur du jour
            const qreal ecart = 6;
            const qreal h = idx.isEmpty() ? 0 : qBound<qreal>(40, (g.height() - 6 - ecart * idx.size()) / idx.size(), 96);
            qreal y = g.top() + 6;
            for (int i : idx) {
                m_places << Place{i, QRectF(x + 4, y, lJour - 8, h)};
                y += h + ecart;
            }
            continue;
        }
        int debutGroupe = 0;
        while (debutGroupe < idx.size()) {
            // groupe de créneaux qui se chevauchent
            QTime finGroupe = m_ev[idx[debutGroupe]].fin;
            int finIdx = debutGroupe + 1;
            while (finIdx < idx.size() && m_ev[idx[finIdx]].debut < finGroupe) {
                finGroupe = qMax(finGroupe, m_ev[idx[finIdx]].fin);
                ++finIdx;
            }
            QList<QTime> colonnes;   // fin du dernier créneau de chaque colonne
            QList<int> colonneDe;
            for (int k2 = debutGroupe; k2 < finIdx; ++k2) {
                const auto &e = m_ev[idx[k2]];
                int c = 0;
                while (c < colonnes.size() && colonnes[c] > e.debut) ++c;
                if (c == colonnes.size()) colonnes << e.fin; else colonnes[c] = e.fin;
                colonneDe << c;
            }
            const int nc = qMax(1, int(colonnes.size()));
            for (int k2 = debutGroupe; k2 < finIdx; ++k2) {
                const auto &e = m_ev[idx[k2]];
                const qreal lc = (lJour - 8) / nc;
                const qreal y1 = yHeure(e.debut), y2 = qMax(y1 + 22, yHeure(e.fin.isValid() ? e.fin : e.debut.addSecs(3600)));
                m_places << Place{idx[k2], QRectF(x + 4 + colonneDe[k2 - debutGroupe] * lc, y1 + 2, lc - 4, y2 - y1 - 4)};
            }
            debutGroupe = finIdx;
        }
    }
}

int CalendrierSemaine::evenementSous(const QPointF &p) const
{
    for (int i = m_places.size() - 1; i >= 0; --i)
        if (m_places[i].rect.contains(p)) return i;
    return -1;
}

void CalendrierSemaine::paintEvent(QPaintEvent *)
{
    if (m_places.isEmpty() && !m_ev.isEmpty()) calculer();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    const QRectF g = zoneGrille();
    const qreal lJour = g.width() / m_nbJours;
    const QDate aujourdhui = QDate::currentDate();
    const QLocale loc(Langue::arabe() ? QLocale::Arabic : Langue::anglais() ? QLocale::English : QLocale::French);

    // en-tête des jours : « Lun » + numéro ; aujourd'hui en pastille pétrole
    for (int j = 0; j < m_nbJours; ++j) {
        const QDate d = m_lundi.addDays(j);
        const QRectF c(g.left() + j * lJour, 0, lJour, HAUT_JOURS);
        const bool auj = d == aujourdhui;
        QString nom = loc.toString(d, "ddd");
        if (!nom.isEmpty()) nom[0] = nom[0].toUpper();
        nom.remove('.');
        p.setFont(policeCal(11, true));
        p.setPen(auj ? TEAL_CAL : ModeSombre::texte(GRIS_CAL));
        Langue::drawText(p, QRectF(c.left(), 6, c.width(), 16), Qt::AlignCenter, nom);
        const QRectF rond(c.center().x() - 16, 24, 32, 28);
        if (auj) {
            QPainterPath r;
            r.addRoundedRect(rond, 10, 10);
            p.fillPath(r, TEAL_CAL);
        }
        p.setFont(policeCal(17, true));
        p.setPen(auj ? QColor(Qt::white) : ModeSombre::texte(TEXTE_CAL));
        p.drawText(rond, Qt::AlignCenter, QString("%1").arg(d.day(), 2, 10, QChar('0')));
        if (j > 0) {
            p.setPen(QPen(ModeSombre::bordure(TRAIT_CAL), 1));
            p.drawLine(QPointF(c.left(), HAUT_JOURS), QPointF(c.left(), height() - 8));
        }
        if (d.dayOfWeek() == 7)   // dimanche : atelier fermé
            p.fillRect(QRectF(c.left() + 1, HAUT_JOURS, lJour - 1, height() - HAUT_JOURS - 8), QColor(243, 237, 227, 140));
    }
    p.setPen(QPen(ModeSombre::bordure(TRAIT_CAL), 1));
    p.drawLine(QPointF(margeGauche(), HAUT_JOURS), QPointF(width() - 8, HAUT_JOURS));
    if (m_hauteurBande > 0) {
        p.setFont(policeCal(10, true));
        p.setPen(ModeSombre::texte(GRIS_CAL));
        Langue::drawText(p, QRectF(0, HAUT_JOURS, margeGauche() - 8, m_hauteurBande), Qt::AlignRight | Qt::AlignVCenter,
                         "Journée");
        p.setPen(QPen(ModeSombre::bordure(TRAIT_CAL), 1));
        p.drawLine(QPointF(margeGauche(), g.top()), QPointF(width() - 8, g.top()));
    }

    // heures
    for (int h = m_premiere; !m_liste && h <= m_derniere; ++h) {
        const qreal y = yHeure(QTime(h == 24 ? 23 : h, h == 24 ? 59 : 0));
        p.setPen(ModeSombre::texte(GRIS_CAL));
        p.setFont(policeCal(11));
        if (h < m_derniere)
            p.drawText(QRectF(0, y - 8, margeGauche() - 10, 16), Qt::AlignRight | Qt::AlignVCenter, QString("%1:00").arg(h, 2, 10, QChar('0')));
        p.setPen(QPen(ModeSombre::bordure(h == m_premiere ? TRAIT_CAL : QColor("#F1EBE1")), 1));
        p.drawLine(QPointF(margeGauche(), y), QPointF(width() - 8, y));
    }

    // créneaux
    for (int k = 0; k < m_places.size(); ++k) {
        const EvenementCalendrier &e = m_ev[m_places[k].index];
        const QRectF r = m_places[k].rect;
        const bool survol = k == m_survol;
        const QColor accent = e.couleur.isValid() ? e.couleur : TEAL_CAL;
        QPainterPath forme;
        forme.addRoundedRect(r, 8, 8);
        p.fillPath(forme, survol ? (ModeSombre::actif() ? fondDe(accent).lighter(118) : fondDe(accent).darker(104)) : fondDe(accent));
        p.setPen(QPen(survol ? accent : ModeSombre::actif() ? accent.darker(140) : accent.lighter(150), 1));
        p.drawPath(forme);
        p.fillRect(QRectF(r.left(), r.top() + 6, 3, qMax(4.0, r.height() - 12)), accent);
        const QRectF t = r.adjusted(10, 4, -6, -4);
        if (!e.debut.isValid() && r.height() < 36) {   // bande « journée »
            p.setFont(policeCal(11, true));
            p.setPen(titreDe(accent));
            Langue::drawText(p, t, Qt::AlignLeft | Qt::AlignVCenter, QFontMetricsF(policeCal(11, true)).elidedText(e.titre, Qt::ElideRight, t.width()));
            continue;
        }
        const QString heures = !e.debut.isValid() ? Langue::tr(QStringLiteral("Dans la journée"))
                                                  : e.debut.toString("HH:mm") + " – " + (e.fin.isValid() ? e.fin.toString("HH:mm") : QString());
        p.setFont(policeCal(12, true));
        p.setPen(titreDe(accent));
        const QFontMetricsF fm(policeCal(12, true));
        qreal y = t.top();
        Langue::drawText(p, QRectF(t.left(), y, t.width(), 16), Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(e.titre, Qt::ElideRight, t.width()));
        y += 17;
        if (y + 14 <= t.bottom()) {
            p.setFont(policeCal(10));
            p.setPen(ModeSombre::texte(GRIS_CAL));
            p.drawText(QRectF(t.left(), y, t.width(), 14), Qt::AlignLeft | Qt::AlignVCenter, heures);
            y += 15;
        }
        if (!e.detail.isEmpty() && y + 14 <= t.bottom()) {
            p.setFont(policeCal(10));
            p.setPen(ModeSombre::texte(GRIS_CAL));
            Langue::drawText(p, QRectF(t.left(), y, t.width(), 14), Qt::AlignLeft | Qt::AlignVCenter,
                             QFontMetricsF(policeCal(10)).elidedText(e.detail, Qt::ElideRight, t.width()));
            y += 15;
        }
        // pastilles des personnes, en bas à gauche
        if (!e.initiales.isEmpty() && y + 20 <= t.bottom() + 2) {
            qreal x = t.left();
            const int nbMax = qMax(1, int((t.width() - 6) / 17) - 1);   // ce qui tient dans la largeur
            const int nb = e.initiales.size();
            for (int i = 0; i < nb && i < nbMax; ++i) {
                const bool reste = (i == nbMax - 1 && nb > nbMax);
                const QRectF rond(x, t.bottom() - 20, 20, 20);
                p.setPen(QPen(Qt::white, 1.5));
                p.setBrush(reste ? QColor("#4B6461") : (i % 2 == 0 ? accent : accent.darker(118)));
                p.drawEllipse(rond);
                p.setPen(Qt::white);
                p.setFont(policeCal(reste ? 8 : 9, true));
                p.drawText(rond, Qt::AlignCenter, reste ? QString("+%1").arg(nb - nbMax + 1) : e.initiales[i].left(2).toUpper());
                x += 17;
            }
            p.setBrush(Qt::NoBrush);
        }
    }

    // heure actuelle : trait orange avec un point (seulement si aujourd'hui est affiché)
    const int jAuj = m_lundi.daysTo(aujourdhui);
    const QTime maintenant = QTime::currentTime();
    if (!m_liste && jAuj >= 0 && jAuj < m_nbJours && maintenant.hour() >= m_premiere && maintenant.hour() < m_derniere) {
        const qreal y = yHeure(maintenant);
        p.setPen(QPen(ORANGE_CAL, 1.5));
        p.drawLine(QPointF(g.left(), y), QPointF(g.right(), y));
        p.setPen(Qt::NoPen);
        p.setBrush(ORANGE_CAL);
        p.drawEllipse(QPointF(g.left() + jAuj * lJour + 2, y), 4.5, 4.5);
    }
}

bool CalendrierSemaine::event(QEvent *e)
{
    if (e->type() == QEvent::ToolTip) {
        auto *he = static_cast<QHelpEvent *>(e);
        const int k = evenementSous(he->pos());
        if (k >= 0) {
            const EvenementCalendrier &ev = m_ev[m_places[k].index];
            QString t = "<b>" + ev.titre.toHtmlEscaped() + "</b>";
            if (ev.debut.isValid()) t += "<br>" + ev.debut.toString("HH:mm") + " – " + ev.fin.toString("HH:mm");
            if (!ev.infobulle.isEmpty()) t += "<br>" + ev.infobulle;
            else if (!ev.detail.isEmpty()) t += "<br>" + ev.detail.toHtmlEscaped();
            QToolTip::showText(he->globalPos(), t, this);
        } else {
            QToolTip::hideText();
        }
        return true;
    }
    return QWidget::event(e);
}

void CalendrierSemaine::mouseMoveEvent(QMouseEvent *e)
{
    const int k = evenementSous(e->position());
    if (k != m_survol) {
        m_survol = k;
        setCursor(k >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
}

void CalendrierSemaine::leaveEvent(QEvent *)
{
    m_survol = -1;
    update();
}

void CalendrierSemaine::mousePressEvent(QMouseEvent *e)
{
    const int k = evenementSous(e->position());
    if (k >= 0 && e->button() == Qt::LeftButton && clicEvenement)
        clicEvenement(m_ev[m_places[k].index]);
}

void CalendrierSemaine::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (evenementSous(e->position()) >= 0 || !doubleClicVide) return;
    const QRectF g = zoneGrille();
    if (e->position().x() < g.left() || e->position().y() < HAUT_JOURS) return;
    const int j = qBound(0, int((e->position().x() - g.left()) / (g.width() / m_nbJours)), m_nbJours - 1);
    QTime t;
    if (e->position().y() >= g.top()) {
        const int minutes = int((e->position().y() - g.top()) / g.height() * (m_derniere - m_premiere) * 60);
        t = QTime(m_premiere, 0).addSecs((minutes / 30) * 30 * 60);
    }
    doubleClicVide(m_lundi.addDays(j), t);
}

// v48 : recherche élastique de la barre du haut (voir rechercheelastique.h)

namespace {
const int ROND = 38;    // diamètre replié (= hauteur du champ)
const int LOUPE = 18;   // taille du dessin de la loupe

QPixmap loupe()
{
    QPixmap px(2 * LOUPE, 2 * LOUPE);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#13878A"), 3.2, Qt::SolidLine, Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QPointF(15.8, 15.8), 8.5, 8.5);   // rond + manche : centrés dans l'image
    p.drawLine(QPointF(22.3, 22.3), QPointF(28.8, 28.8));
    p.end();
    px.setDevicePixelRatio(2);
    return px;
}
}

BulleResultats::BulleResultats(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_TranslucentBackground);
    hide();
    m_anim = new QVariantAnimation(this);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_t = v.toDouble();
        update();
    });
    connect(m_anim, &QVariantAnimation::finished, this, [this] { if (m_t <= 0.01) hide(); });
}

void BulleResultats::montrer(int nombre, const QPoint &centreHaut)
{
    if (nombre < 0) { cacher(); return; }
    const bool change = nombre != m_nombre;
    m_nombre = nombre;
    resize(190, 46);
    move(centreHaut.x() - width() / 2, centreHaut.y());
    raise();
    if (!isVisible() || m_t < 0.5) {   // apparition : la bulle sort du champ en rebondissant
        show();
        m_anim->stop();
        m_anim->setDuration(480);
        QEasingCurve c(QEasingCurve::OutBack);
        c.setOvershoot(2.2);
        m_anim->setEasingCurve(c);
        m_anim->setStartValue(m_t);
        m_anim->setEndValue(1.0);
        m_anim->start();
    } else if (change) {               // nouveau nombre : petit « pouls »
        m_anim->stop();
        m_anim->setDuration(320);
        QEasingCurve c(QEasingCurve::OutBack);
        c.setOvershoot(3.0);
        m_anim->setEasingCurve(c);
        m_anim->setStartValue(0.82);
        m_anim->setEndValue(1.0);
        m_anim->start();
    }
    update();
}

void BulleResultats::cacher()
{
    if (!isVisible()) return;
    m_anim->stop();
    m_anim->setDuration(180);
    m_anim->setEasingCurve(QEasingCurve::InCubic);
    m_anim->setStartValue(m_t);
    m_anim->setEndValue(0.0);
    m_anim->start();
}

void BulleResultats::paintEvent(QPaintEvent *)
{
    if (m_t <= 0.01) return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QString texte = m_nombre == 0 ? Langue::tr("Aucun résultat")
                        : m_nombre == 1 ? Langue::tr("1 résultat")
                                        : QString::number(m_nombre) + " " + Langue::tr("résultats");
    QFont f = Design::police(Design::GRAS, 12);
    p.setFont(f);
    const double l = QFontMetricsF(f).horizontalAdvance(texte) + 40;
    const double t = qMax(0.0, m_t);
    // grandit depuis la pointe (en haut au centre), un peu plus large que haute (élastique)
    p.translate(width() / 2.0, 2);
    p.scale(qMin(1.25, 0.55 + 0.45 * t), qMin(1.3, t));
    p.setOpacity(qBound(0.0, t * 1.6, 1.0));
    const QRectF bulle(-l / 2, 6, l, 30);
    QPainterPath chemin;
    chemin.addRoundedRect(bulle, 15, 15);
    QPainterPath pointe;
    pointe.moveTo(-6, 6.5);
    pointe.lineTo(0, 0);
    pointe.lineTo(6, 6.5);
    pointe.closeSubpath();
    const QColor fond = m_nombre == 0 ? Design::ORANGE : (ModeSombre::actif() ? QColor("#1DA19F") : Design::PETROLE);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 30));
    p.drawRoundedRect(bulle.translated(0, 2), 15, 15);
    p.setBrush(fond);
    p.drawPath(chemin.united(pointe));
    // petite coche (trouvé) ou trait (rien) dans un rond crème
    const QPointF c(bulle.left() + 16, bulle.center().y());
    p.setBrush(QColor("#FFFDF8"));
    p.drawEllipse(c, 8, 8);
    p.setPen(QPen(fond, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (m_nombre == 0) p.drawLine(c + QPointF(-3.5, 0), c + QPointF(3.5, 0));
    else {
        QPainterPath coche;
        coche.moveTo(c + QPointF(-3.8, 0.2));
        coche.lineTo(c + QPointF(-1.0, 3.0));
        coche.lineTo(c + QPointF(4.0, -2.8));
        p.setBrush(Qt::NoBrush);
        p.drawPath(coche);
    }
    p.setPen(QColor("#FFFDF8"));
    p.drawText(bulle.adjusted(30, 0, -10, 0), Qt::AlignVCenter | Qt::AlignLeft, texte);
}

RechercheElastique::RechercheElastique(QLineEdit *champ, QWidget *coucheBulle)
    : QObject(champ), m_champ(champ)
{
    m_bulle = new BulleResultats(coucheBulle);
    // la loupe est posée par nous (et pas par QLineEdit, qui la colle au bord) : au centre du rond quand
    // le champ est replié, à gauche du texte quand il est ouvert
    m_loupe = new QLabel(m_champ);
    m_loupe->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_loupe->setStyleSheet("background:transparent;border:none;");
    m_loupe->setPixmap(loupe());
    m_loupe->setFixedSize(LOUPE, LOUPE);
    m_champ->setClearButtonEnabled(true);
    m_champ->installEventFilter(this);
    m_champ->setCursor(Qt::PointingHandCursor);
    m_anim = new QVariantAnimation(this);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_t = v.toDouble();
        appliquer();
    });
    m_attente.setSingleShot(true);
    connect(&m_attente, &QTimer::timeout, this, [this] { recompter(); });
    connect(m_champ, &QLineEdit::textChanged, this, [this](const QString &t) {
        if (t.trimmed().isEmpty()) { m_attente.stop(); m_bulle->cacher(); return; }
        if (m_t < 0.5) ouvrir();
        m_champ->setProperty("nbResultats", -1);   // le module peut donner le nombre exact (Produits)
        m_attente.start(380);                       // les modules filtrent parfois avec un délai
    });
}

void RechercheElastique::placer(int droite, int haut, int largeurOuverte)
{
    m_droite = droite;
    m_haut = haut;
    m_largeur = largeurOuverte;
    appliquer();
}

void RechercheElastique::appliquer()
{
    const int l = qMax(ROND, qRound(ROND + (m_largeur - ROND) * m_t));   // dépasse un peu pendant le rebond
    m_champ->setGeometry(m_droite - l, m_haut, l, ROND);
    const double ouvert = qBound(0.0, m_t, 1.0);
    const int bord = qRound((ROND - LOUPE) / 2.0 + 3 * ouvert);   // replié : exactement au centre
    const bool droiteGauche = m_champ->isRightToLeft();           // arabe : la loupe est à droite
    m_loupe->move(droiteGauche ? l - bord - LOUPE : bord, (ROND - LOUPE) / 2);
    const int marge = bord + LOUPE + 4;
    m_champ->setTextMargins(droiteGauche ? 0 : marge, 0, droiteGauche ? marge : 0, 0);
    // replié : pas de texte d'aide, seulement la loupe
    QPalette pal = m_champ->palette();
    QColor aide("#7A8C8E");
    aide.setAlphaF(qBound(0.0, (m_t - 0.55) / 0.45, 1.0));
    pal.setColor(QPalette::PlaceholderText, aide);
    m_champ->setPalette(pal);
    m_champ->setCursor(m_t < 0.5 ? Qt::PointingHandCursor : Qt::IBeamCursor);
    if (m_bulle->isVisible())   // la bulle reste sous le centre du champ pendant qu'il bouge
        m_bulle->move(m_champ->mapTo(m_bulle->parentWidget(), QPoint(m_champ->width() / 2, 0)).x() - m_bulle->width() / 2,
                      m_bulle->y());
}

void RechercheElastique::ouvrir()
{
    m_anim->stop();
    m_anim->setDuration(620);
    QEasingCurve c(QEasingCurve::OutBack);   // dépasse puis revient : l'élastique
    c.setOvershoot(1.9);
    m_anim->setEasingCurve(c);
    m_anim->setStartValue(m_t);
    m_anim->setEndValue(1.0);
    m_anim->start();
}

void RechercheElastique::fermer()
{
    m_bulle->cacher();
    m_anim->stop();
    m_anim->setDuration(320);
    QEasingCurve c(QEasingCurve::InOutBack);
    c.setOvershoot(1.2);
    m_anim->setEasingCurve(c);
    m_anim->setStartValue(m_t);
    m_anim->setEndValue(0.0);
    m_anim->start();
}

void RechercheElastique::recompter()
{
    if (m_champ->text().trimmed().isEmpty() || !m_champ->isVisible()) { m_bulle->cacher(); return; }
    int n = -1;
    bool ok = false;
    const int donne = m_champ->property("nbResultats").toInt(&ok);
    if (ok && donne >= 0) n = donne;
    else if (compter) n = compter();
    const QPoint bas = m_champ->mapTo(m_bulle->parentWidget(),
                                      QPoint(m_champ->width() / 2, m_champ->height() + 4));
    m_bulle->montrer(n, bas);
}

void RechercheElastique::vider()
{
    m_attente.stop();
    m_bulle->cacher();
    if (m_champ->text().isEmpty() && !m_champ->hasFocus() && m_t > 0) fermer();
}

bool RechercheElastique::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_champ) {
        if (e->type() == QEvent::FocusIn) ouvrir();
        else if (e->type() == QEvent::FocusOut) {
            if (m_champ->text().isEmpty()) fermer();
            else m_bulle->cacher();
        }
    }
    return QObject::eventFilter(o, e);
}

// v49 : palette de commandes (Ctrl + K) — voir palettecommandes.h

namespace PaletteCommandes {
namespace {
QString simple(QString t)
{
    t = t.normalized(QString::NormalizationForm_D);
    QString r;
    for (const QChar c : t) if (c.category() != QChar::Mark_NonSpacing) r += c.toLower();
    return r;
}

class Clavier : public QObject
{
public:
    Clavier(QListWidget *l, QDialog *d) : QObject(d), m_l(l), m_d(d) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() != QEvent::KeyPress) return QObject::eventFilter(o, e);
        auto *k = static_cast<QKeyEvent *>(e);
        int i = m_l->currentRow();
        auto visible = [this](int r) { return r >= 0 && r < m_l->count() && !m_l->item(r)->isHidden(); };
        if (k->key() == Qt::Key_Down || k->key() == Qt::Key_Up) {
            const int pas = k->key() == Qt::Key_Down ? 1 : -1;
            for (int r = i + pas; r >= 0 && r < m_l->count(); r += pas)
                if (visible(r)) { m_l->setCurrentRow(r); break; }
            return true;
        }
        if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
            if (visible(i)) { m_d->setProperty("choix", i); m_d->accept(); }
            return true;
        }
        return QObject::eventFilter(o, e);
    }
private:
    QListWidget *m_l;
    QDialog *m_d;
};
}

void ouvrir(QWidget *fenetre, const QList<Commande> &commandes)
{
    QDialog d(fenetre);
    d.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    d.setAttribute(Qt::WA_TranslucentBackground);
    d.setStyleSheet(R"(
        QFrame#fondPalette { background:#FFFDF8; border:1px solid #EAE2D5; border-radius:16px; }
        QLineEdit { background:transparent; border:none; border-bottom:1px solid #EAE2D5; padding:12px 16px;
                    font-family:'DS Manrope'; font-size:16px; color:#16363A; }
        QListWidget { background:transparent; border:none; outline:0; font-family:'DS Manrope'; font-size:13px; padding:6px; }
        QListWidget::item { color:#16363A; padding:9px 12px; border-radius:9px; }
        QListWidget::item:selected { background:#13878A; color:#FFFDF8; }
        QListWidget::item:hover:!selected { background:#F3EDE3; }
        QLabel#aidePalette { color:#5AA29B; font-family:'DS Manrope'; font-size:11px; padding:6px 16px 10px 16px; }
    )");
    auto *cadre = new QVBoxLayout(&d);
    cadre->setContentsMargins(14, 12, 14, 18);
    auto *fond = new QFrame;
    fond->setObjectName("fondPalette");
    auto *ombre = new QGraphicsDropShadowEffect(fond);
    ombre->setBlurRadius(30);
    ombre->setOffset(0, 10);
    ombre->setColor(QColor(11, 79, 85, 70));
    fond->setGraphicsEffect(ombre);
    cadre->addWidget(fond);
    auto *v = new QVBoxLayout(fond);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    auto *champ = new QLineEdit;
    champ->setPlaceholderText(Langue::tr("Aller à un module ou lancer une action..."));
    v->addWidget(champ);
    auto *liste = new QListWidget;
    liste->setFixedHeight(300);
    for (const Commande &c : commandes) {
        auto *it = new QListWidgetItem(Langue::tr(c.titre) + "    ·  " + Langue::tr(c.groupe));
        it->setData(Qt::UserRole, simple(Langue::tr(c.titre) + " " + c.titre + " " + c.groupe + " " + c.motsCles));
        liste->addItem(it);
    }
    liste->setCurrentRow(0);
    v->addWidget(liste);
    auto *aide = new QLabel(Langue::tr("Entrée : ouvrir   ·   flèches : choisir   ·   Échap : fermer"));
    aide->setObjectName("aidePalette");
    v->addWidget(aide);
    champ->installEventFilter(new Clavier(liste, &d));
    QObject::connect(champ, &QLineEdit::textChanged, &d, [liste](const QString &t) {
        const QStringList mots = simple(t).split(' ', Qt::SkipEmptyParts);
        int premier = -1;
        for (int i = 0; i < liste->count(); ++i) {
            const QString cle = liste->item(i)->data(Qt::UserRole).toString();
            bool ok = true;
            for (const QString &m : mots) if (!cle.contains(m)) { ok = false; break; }
            liste->item(i)->setHidden(!ok);
            if (ok && premier < 0) premier = i;
        }
        liste->setCurrentRow(premier);
    });
    QObject::connect(liste, &QListWidget::itemClicked, &d, [&d, liste](QListWidgetItem *it) {
        d.setProperty("choix", liste->row(it));
        d.accept();
    });
    d.resize(560, 420);
    if (fenetre) {
        const QRect z = fenetre->window()->frameGeometry();
        d.move(z.center().x() - d.width() / 2, z.top() + z.height() / 5);
    }
    // apparition : léger zoom + fondu (« pop »)
    d.setWindowOpacity(0);
    auto *a = new QVariantAnimation(&d);
    a->setDuration(180);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    QObject::connect(a, &QVariantAnimation::valueChanged, &d, [&d](const QVariant &x) { d.setWindowOpacity(x.toDouble()); });
    QTimer::singleShot(0, a, [a] { a->start(); });
    champ->setFocus();
    if (d.exec() != QDialog::Accepted) return;
    const int i = d.property("choix").toInt();
    if (i >= 0 && i < commandes.size() && commandes[i].action) {
        auto action = commandes[i].action;
        QTimer::singleShot(0, fenetre, action);
    }
}
}

using namespace Design;

//  BANDEAU DES MÉTIERS : « • Savoir-faire • Saison • Tissu • Coupe ... » qui défile
BandeauMetiers::BandeauMetiers(QWidget *parent) : QWidget(parent)
{
    chargerPolices();
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_minuteur.setTimerType(Qt::PreciseTimer);
    m_minuteur.setInterval(33);   // v46 : 30 images/s suffisent pour un texte qui défile lentement
    // rapidité : rien à redessiner quand la fenêtre est réduite ou qu'une autre application est devant
    connect(&m_minuteur, &QTimer::timeout, this, [this] {
        if (!window()->isMinimized() && window()->isActiveWindow()) update();
    });
    m_horloge.start();
}

void BandeauMetiers::showEvent(QShowEvent *) { m_minuteur.start(); }
void BandeauMetiers::hideEvent(QHideEvent *) { m_minuteur.stop(); }
void BandeauMetiers::resizeEvent(QResizeEvent *) { if (!m_mots.isEmpty()) m_bande = rendre(m_mots); }

void BandeauMetiers::setMots(const QStringList &mots)
{
    if (mots == m_mots) return;
    m_ancienne = m_bande;
    m_mots = mots;
    m_bande = rendre(mots);
    m_changement = m_horloge.elapsed() / 1000.0;
    update();
}

// Une séquence de mots dessinée une fois dans une image (défilement très léger ensuite)
// Style « ruban de couture » : petites capitales espacées, une étoile à 8 branches entre les mots
QPixmap BandeauMetiers::rendre(const QStringList &mots) const
{
    const double h = qMax(30, height());
    QFont f = police(TEXTE, 11, 100);
    f.setWeight(QFont::DemiBold);
    f.setCapitalization(QFont::AllUppercase);
    f.setLetterSpacing(QFont::AbsoluteSpacing, 2.4);
    const QFontMetricsF fm(f);
    double largeur = 0;
    QStringList textes;
    for (const QString &m : mots) {
        textes << Langue::tr(m);
        largeur += 22 + fm.horizontalAdvance(textes.last()) + 22;
    }
    largeur = qMax(largeur, 200.0);
    const double dpr = devicePixelRatioF();
    QPixmap pix(qCeil(largeur * dpr), qCeil(h * dpr));
    pix.setDevicePixelRatio(dpr);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    double x = 0;
    const double cy = h / 2;
    for (const QString &m : textes) {
        etoile(p, QPointF(x + 11, cy), 4.6, ORANGE, 1.1);
        x += 22;
        p.setFont(f);
        p.setPen(ModeSombre::texte(TEXTE_DOUX));
        p.drawText(QPointF(x, cy + fm.ascent() / 2 - fm.descent() / 2), m);
        x += fm.horizontalAdvance(m) + 22;
    }
    return pix;
}

void BandeauMetiers::paintEvent(QPaintEvent *)
{
    if (m_sombre != ModeSombre::actif()) {   // mode clair / sombre changé : les mots sont redessinés
        m_sombre = ModeSombre::actif();
        if (!m_mots.isEmpty()) m_bande = rendre(m_mots);
        m_ancienne = QPixmap();
    }
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor blanc = ModeSombre::fond(PAPIER);
    p.fillRect(rect(), blanc);
    const double t = m_horloge.elapsed() / 1000.0;
    const double decalage = t * 22.0;   // px / s : lent, comme un ruban qui passe sous l'aiguille

    auto dessiner = [&](const QPixmap &bande, double opacite) {
        if (bande.isNull() || opacite <= 0) return;
        const double l = bande.width() / bande.devicePixelRatio();
        p.setOpacity(opacite);
        for (double x = -std::fmod(decalage, l); x < width(); x += l) p.drawPixmap(QPointF(x, 0), bande);
    };
    const double f = sortieCubique(phase(t, m_changement, 0.5));
    dessiner(m_ancienne, 1 - f);
    dessiner(m_bande, f);
    p.setOpacity(1);

    // fondu sur les bords
    QColor transparent = blanc;
    transparent.setAlpha(0);
    QLinearGradient g(0, 0, 90, 0);
    g.setColorAt(0, blanc);
    g.setColorAt(1, transparent);
    p.fillRect(QRectF(0, 0, 90, height()), g);
    QLinearGradient d(width() - 90, 0, width(), 0);
    d.setColorAt(0, transparent);
    d.setColorAt(1, blanc);
    p.fillRect(QRectF(width() - 90, 0, 90, height()), d);
    // points de couture en haut et en bas (les tirets de la carte de visite)
    QPen couture(ModeSombre::bordure(QColor("#DCD2C1")), 1.2, Qt::CustomDashLine, Qt::FlatCap);
    couture.setDashPattern({5, 4});
    p.setPen(couture);
    p.drawLine(QPointF(0, 4.5), QPointF(width(), 4.5));
    p.drawLine(QPointF(0, height() - 4.5), QPointF(width(), height() - 4.5));
}

//  CHANGEMENT DE MODULE (v46, vidéo « Lucent ») : l'ancienne page s'efface en reculant un peu,
//  la nouvelle monte par bandes, l'une après l'autre (en-tête d'abord, puis le contenu).
//  Tout se fait sur deux photos : la vraie page n'est pas redessinée pendant l'animation.
namespace {
const double DUREE_TRANSITION = 0.42;   // s
const int BANDES = 4;                   // la nouvelle page arrive en 4 bandes horizontales
const double DECALAGE_BANDE = 0.045;    // s entre deux bandes
const double MONTEE = 18;               // px
}

TransitionModule::TransitionModule(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);   // les clics passent : la vraie page est déjà là
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_minuteur.setTimerType(Qt::PreciseTimer);
    m_minuteur.setInterval(16);
    connect(&m_minuteur, &QTimer::timeout, this, [this] {
        if (!m_horloge.isValid()) {   // la nouvelle page a fini de se charger : une photo, une seule fois
            if (m_source) m_nouvelle = photo(m_source);
            m_horloge.start();
        }
        if (m_horloge.elapsed() / 1000.0 >= DUREE_TRANSITION + DECALAGE_BANDE * (BANDES - 1)) {
            m_minuteur.stop();
            m_ancienne = QPixmap();
            m_nouvelle = QPixmap();
            hide();
            return;
        }
        update();
    });
    hide();
}

QPixmap TransitionModule::photo(QWidget *source)
{
    const double dpr = source->devicePixelRatioF();
    QPixmap px(source->size() * dpr);
    px.setDevicePixelRatio(dpr);
    px.fill(Qt::transparent);
    QPainter p(&px);
    if (QWidget *parent = source->parentWidget())
        if (auto *fond = parent->findChild<QWidget *>("fondPage", Qt::FindDirectChildrenOnly))
            fond->render(&p, fond->pos() - source->pos());
    source->render(&p, QPoint(), QRegion(), QWidget::DrawChildren);
    return px;
}

void TransitionModule::lancer(const QPixmap &ancienne, const QRect &zone, QWidget *source)
{
    if (ancienne.isNull()) return;
    m_ancienne = ancienne;
    m_nouvelle = QPixmap();
    m_source = source;
    setGeometry(zone);
    raise();
    show();
    m_horloge.invalidate();
    m_minuteur.start();
    repaint();
}

void TransitionModule::paintEvent(QPaintEvent *)
{
    if (m_ancienne.isNull()) return;
    QPainter p(this);
    const double t = m_horloge.isValid() ? m_horloge.elapsed() / 1000.0 : 0.0;
    p.fillRect(rect(), ModeSombre::fond(CREME));
    // l'ancienne page recule (98 %) et s'efface pendant le premier tiers
    const double s = sortieCubique(phase(t, 0, DUREE_TRANSITION * 0.45));
    if (s < 1.0) {
        p.save();
        p.setOpacity(1.0 - s);
        const double e = 1.0 - 0.02 * s;
        p.translate(width() / 2.0, height() / 2.0);
        p.scale(e, e);
        p.translate(-width() / 2.0, -height() / 2.0);
        p.drawPixmap(0, 0, m_ancienne);
        p.restore();
    }
    if (m_nouvelle.isNull()) return;
    const double dpr = m_nouvelle.devicePixelRatioF();
    const double hb = height() / double(BANDES);
    for (int i = 0; i < BANDES; ++i) {
        const double e = sortieCubique(phase(t, 0.06 + i * DECALAGE_BANDE, DUREE_TRANSITION * 0.8));
        if (e <= 0) continue;
        const QRectF cible(0, i * hb, width(), hb + 1);
        p.setOpacity(e);
        p.drawPixmap(cible.translated(0, (1 - e) * MONTEE),
                     m_nouvelle, QRectF(0, i * hb * dpr, width() * dpr, (hb + 1) * dpr));
    }
}

//  ENTRÉE D'UNE PAGE (v46) : pour les onglets à l'intérieur des modules
void EntreePage::jouer(QWidget *page)
{
    if (!page || !page->isVisible() || !page->parentWidget() || page->width() < 20 || page->height() < 20) return;
    if (page->window()->isMinimized()) return;
    // une entrée déjà en cours sur cette page : elle repart de zéro (photo à jour)
    for (QObject *o : page->parentWidget()->children())
        if (auto *e = dynamic_cast<EntreePage *>(o)) if (e->m_page == page) e->deleteLater();
    auto *e = new EntreePage(page);
    e->show();
}

EntreePage::EntreePage(QWidget *page) : QWidget(page->parentWidget()), m_page(page)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    if (page->layout()) page->layout()->activate();
    m_photo = page->grab();
    setGeometry(page->geometry());
    raise();
    m_anim = new QVariantAnimation(this);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    m_anim->setDuration(300);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_t = v.toDouble();
        update();
    });
    connect(m_anim, &QVariantAnimation::finished, this, &QObject::deleteLater);
    m_anim->start();
}

void EntreePage::paintEvent(QPaintEvent *)
{
    if (m_photo.isNull()) return;
    QPainter p(this);
    // le fond de la page apparaît d'abord, puis le contenu monte de 12 px en s'éclaircissant
    p.setOpacity(1.0 - m_t);
    p.fillRect(rect(), ModeSombre::fond(CREME));
    p.setOpacity(m_t);
    p.drawPixmap(QPointF(0, (1 - m_t) * 12), m_photo);
}

//  PASTILLE DES ONGLETS (v46) : glisse d'un onglet à l'autre en s'étirant
PastilleOnglet::PastilleOnglet(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(360);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        const double x = v.toDouble();
        const double avant = sortieQuartique(x), arriere = entreeSortie(x);   // le bord avant part en premier
        auto bords = [&](double a0, double a1, double b0, double b1, bool positif, double &debut, double &fin) {
            debut = a0 + (b0 - a0) * (positif ? arriere : avant);
            fin = a1 + (b1 - a1) * (positif ? avant : arriere);
        };
        double g, d, h, b;
        // onglets côte à côte : étirement horizontal ; onglets les uns sous les autres : vertical
        bords(m_depart.left(), m_depart.right(), m_arrivee.left(), m_arrivee.right(),
              m_arrivee.center().x() > m_depart.center().x(), g, d);
        bords(m_depart.top(), m_depart.bottom(), m_arrivee.top(), m_arrivee.bottom(),
              m_arrivee.center().y() > m_depart.center().y(), h, b);
        const QRect avantPas = geometry();
        setGeometry(QRect(qRound(g), qRound(h), qMax(10, qRound(d - g)), qMax(10, qRound(b - h))));
        // avec un zoom de 90 %, 105 %... les bords tombent entre deux pixels : on redessine un peu plus large,
        // chez le parent aussi, sinon la pastille laisse des lignes derrière elle
        if (QWidget *liste = parentWidget()) {
            const QRect zone = avantPas.united(geometry()).adjusted(-3, -3, 3, 3);
            liste->update(zone);
            if (QWidget *fond = liste->parentWidget()) fond->update(zone.translated(liste->pos()));
        }
    });
}

void PastilleOnglet::suivre(QPushButton *actif, bool anime)
{
    if (!actif || !actif->parentWidget()) return;
    PastilleOnglet *p = nullptr;   // (pas de Q_OBJECT : dynamic_cast, pas findChild)
    for (QObject *o : actif->parentWidget()->children())
        if ((p = dynamic_cast<PastilleOnglet *>(o))) break;
    if (!p) { p = new PastilleOnglet(actif->parentWidget()); anime = false; }
    p->aller(actif, anime);
}

void PastilleOnglet::aller(QPushButton *b, bool anime)
{
    if (m_bouton) m_bouton->removeEventFilter(this);
    m_bouton = b;
    b->installEventFilter(this);   // le bouton bouge (plein écran) : la pastille le suit
    m_arrivee = b->geometry();
    lower();
    show();
    if (!anime || !isVisible() || !b->isVisible() || m_arrivee.width() < 10 || width() < 10 || geometry() == m_arrivee) {
        m_anim->stop();
        setGeometry(m_arrivee);
        return;
    }
    m_depart = geometry();
    m_anim->stop();
    m_anim->start();
}

bool PastilleOnglet::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_bouton && (e->type() == QEvent::Move || e->type() == QEvent::Resize || e->type() == QEvent::Show)) {
        m_arrivee = m_bouton->geometry();
        if (m_anim->state() != QAbstractAnimation::Running) setGeometry(m_arrivee);
    }
    return QWidget::eventFilter(o, e);
}

void PastilleOnglet::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    // sur un fond pétrole (colonne de « Mon profil ») : pastille crème avec une touche orange
    const bool claire = parentWidget() && parentWidget()->property("pastilleClaire").toBool();
    p.setBrush(claire ? (ModeSombre::actif() ? QColor("#123F43") : CREME)   // en sombre le texte devient clair
                           : ModeSombre::actif() ? QColor("#1DA19F") : PETROLE);
    p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 10, 10);   // jamais jusqu'au bord (voir plus haut)
    if (claire) {
        p.setBrush(ORANGE);
        p.drawRoundedRect(QRectF(6, height() / 2.0 - 8, 3.5, 16), 1.75, 1.75);
    }
}

//  RIDEAU : connexion / déconnexion
namespace {
const double COUVERT = 0.72, LEVER = 1.45, FIN = 2.05;
}

Rideau::Rideau(QWidget *parent) : QWidget(parent)
{
    chargerPolices();
    m_minuteur.setTimerType(Qt::PreciseTimer);
    m_minuteur.setInterval(15);
    connect(&m_minuteur, &QTimer::timeout, this, &Rideau::tic);
    hide();
}

void Rideau::lancer(const QString &titre, const QString &accent, const QString &sousTitre,
                    std::function<void()> auMilieu, std::function<void()> aLaFin)
{
    m_titre = titre;
    m_accent = accent;
    m_sousTitre = sousTitre;
    m_auMilieu = std::move(auMilieu);
    m_aLaFin = std::move(aLaFin);
    m_milieuFait = false;
    m_debut = 0;
    const QPixmap logo(":/icons/logo_blanc.png");
    if (!logo.isNull()) {
        const double dpr = devicePixelRatioF();
        m_logo = logo.scaledToHeight(qRound(150 * dpr), Qt::SmoothTransformation);
        m_logo.setDevicePixelRatio(dpr);
    }
    setGeometry(parentWidget()->rect());
    raise();
    show();
    m_horloge.start();
    m_minuteur.start();
}

void Rideau::tic()
{
    double t = m_horloge.elapsed() / 1000.0;
    if (!m_milieuFait && t >= COUVERT) {
        m_milieuFait = true;
        repaint();                         // l'écran est entièrement couvert
        if (m_auMilieu) m_auMilieu();      // changement de page (peut lire la base)
        raise();
        // le temps passé à charger ne fait pas sauter l'animation : on repart de COUVERT
        m_horloge.restart();
        m_debut = qint64(COUVERT * 1000);
    }
    t = (m_horloge.elapsed() + m_debut) / 1000.0;
    if (m_aLaFin && t >= LEVER) {   // le rideau commence à se lever : l'application peut s'animer
        auto f = std::move(m_aLaFin);
        m_aLaFin = nullptr;
        f();
    }
    if (t >= FIN) {
        m_minuteur.stop();
        hide();
        return;
    }
    update();
}

void Rideau::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const double t = (m_horloge.elapsed() + m_debut) / 1000.0;
    const double W = width(), H = height();
    const double s = qBound(0.7, qMin(W / 1440.0, H / 900.0), 1.4);

    // ---- 1) les vagues montent et couvrent l'écran (la dernière est pétrole) ----
    if (t < COUVERT) {
        const QColor couleurs[] = {ORANGE, TURQUOISE, TURQUOISE_CLAIR, PETROLE};
        for (int i = 0; i < 4; ++i) {
            const double m = entreeSortie(phase(t, i * 0.07, COUVERT - 0.24));
            const double amp = 26 * s * (1 + 0.8 * qSin(M_PI * m));
            const double moyenne = H + amp + 10 - (H + 3 * amp + 30) * m;
            QPainterPath v(QPointF(0, H + 4));
            for (double x = 0; x <= W + 8; x += 8)
                v.lineTo(x, moyenne + amp * qSin(x / W * 2 * M_PI * 1.1 + i * 1.3 + t * 5));
            v.lineTo(W + 8, H + 4);
            v.closeSubpath();
            p.setPen(Qt::NoPen);
            p.setBrush(couleurs[i]);
            p.drawPath(v);
        }
        return;
    }

    // ---- 2) écran pétrole avec message, puis 3) le rideau se lève (bord en vague) ----
    const double leve = entreeSortie(phase(t, LEVER, FIN - LEVER));
    const double dy = -(H + 120 * s) * leve;
    p.translate(0, dy);

    const double amp = 22 * s;
    QPainterPath bas;   // fine vague orange sous le rideau pendant qu'il monte
    QPainterPath rideau(QPointF(0, -4));
    rideau.lineTo(W, -4);
    for (double x = W; x >= -8; x -= 8) {
        const double y = H + amp * leve * 2 + amp * leve * qSin(x / W * 2 * M_PI * 1.1 + t * 4);
        rideau.lineTo(x, y);
    }
    rideau.closeSubpath();
    if (leve > 0) {
        p.setPen(Qt::NoPen);
        p.setBrush(ORANGE);
        p.drawPath(rideau.translated(0, 14 * s * leve));
    }
    QRadialGradient halo(QPointF(W / 2, H * 0.45), W * 0.6);
    halo.setColorAt(0, PETROLE_CLAIR);
    halo.setColorAt(1, PETROLE);
    p.setPen(Qt::NoPen);
    p.setBrush(halo);
    p.drawPath(rideau);

    // message : logo, « Bonjour, admin. », sous-titre, fil orange qui se dessine
    const double apparition = sortieQuartique(phase(t, COUVERT, 0.5));
    const double cy = H * 0.42;
    if (!m_logo.isNull()) {
        const QSizeF tl = QSizeF(m_logo.size()) / m_logo.devicePixelRatio();
        p.setOpacity(apparition);
        const double e = 0.9 + 0.1 * rebond(apparition);
        p.save();
        p.translate(W / 2, cy - 70 * s);
        p.scale(e * s, e * s);
        p.drawPixmap(QPointF(-tl.width() / 2, -tl.height() / 2), m_logo);
        p.restore();
    }
    const double txt = sortieQuartique(phase(t, COUVERT + 0.12, 0.55));
    const QFont normal = police(GRAS, 46 * s), italique = police(ITALIQUE, 52 * s);
    const QFontMetricsF fmN(normal), fmI(italique);
    const QString debut = Langue::tr(m_titre) + " ";
    const double l = fmN.horizontalAdvance(debut) + fmI.horizontalAdvance(m_accent);
    double x = (W - l) / 2;
    const double base = cy + 64 * s + (1 - txt) * 30 * s;
    p.setOpacity(txt);
    p.setFont(normal);
    p.setPen(Qt::white);
    p.drawText(QPointF(x, base), debut);
    x += fmN.horizontalAdvance(debut);
    p.setFont(italique);
    p.setPen(PECHE);
    p.drawText(QPointF(x, base), m_accent);
    const double trait = entreeSortie(phase(t, COUVERT + 0.35, 0.45));
    if (trait > 0) {
        const double la = fmI.horizontalAdvance(m_accent), y = base + 12 * s;
        QPainterPath c(QPointF(x, y));
        for (int k = 1; k <= int(30 * trait); ++k) {
            const double u = k / 30.0;
            c.lineTo(x + la * u, y + 5 * s * qSin(u * M_PI * 2));
        }
        p.setPen(QPen(ORANGE, 3 * s, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(c);
    }
    p.setOpacity(sortieQuartique(phase(t, COUVERT + 0.25, 0.5)));
    p.setFont(police(TEXTE, 17 * s));
    p.setPen(QColor("#C4ECE2"));
    p.drawText(QRectF(0, base + 26 * s, W, 30 * s), Qt::AlignCenter, Langue::tr(m_sousTitre));
}

//  FÊTE : guirlande de fanions + confettis (commande passée / confirmée)
namespace {
const double DUREE_FETE = 4.6;   // secondes
const QVector<QColor> &couleursFete()
{
    static const QVector<QColor> c = {QColor("#13878A"), QColor("#E2712B"), QColor("#E2712B"), QColor("#13878A"),
                                      QColor("#E2712B"), QColor("#5AA29B"), QColor("#FFFDF8"), QColor("#B4432F")};
    return c;
}
double hasard(double a, double b) { return a + (b - a) * (std::rand() / double(RAND_MAX)); }
} // namespace

void Confettis::lancer(QWidget *parent, const QString &titre, const QString &sousTitre)
{
    if (!parent) return;
    auto *f = new Confettis(parent);
    f->m_titre = titre;
    f->m_sousTitre = sousTitre;
    f->setGeometry(parent->rect());
    f->raise();
    f->show();
    f->m_horloge.start();
    f->m_minuteur.start();
}

Confettis::Confettis(QWidget *parent) : QWidget(parent)
{
    chargerPolices();
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_TranslucentBackground);
    m_minuteur.setTimerType(Qt::PreciseTimer);
    m_minuteur.setInterval(16);
    connect(&m_minuteur, &QTimer::timeout, this, &Confettis::tic);

    const double W = qMax(400, parent->width()), H = qMax(300, parent->height());
    const double s = H / 900.0;
    const auto &cs = couleursFete();
    // deux canons dans les coins du bas, qui tirent vers le haut et vers le centre
    for (int cote = 0; cote < 2; ++cote) {
        for (int i = 0; i < 95; ++i) {
            Piece p;
            p.pos = QPointF(cote == 0 ? -10 : W + 10, H + 10);
            const double vx = hasard(260, 820) * s * (cote == 0 ? 1 : -1);
            p.vitesse = QPointF(vx, -hasard(950, 1600) * s);
            p.depart = hasard(0.0, 0.35);
            p.angle = hasard(0, 360);
            p.vAngle = hasard(-540, 540);
            p.bascule = hasard(0, 6.28);
            p.vBascule = hasard(4, 11);
            p.taille = hasard(7, 13) * qMax(0.8, s);
            p.couleur = cs[std::rand() % cs.size()];
            p.forme = std::rand() % 4;
            m_pieces << p;
        }
    }
    // une pluie légère depuis le haut, derrière la guirlande
    for (int i = 0; i < 70; ++i) {
        Piece p;
        p.pos = QPointF(hasard(0, W), hasard(-H * 0.5, -20));
        p.vitesse = QPointF(hasard(-60, 60) * s, hasard(80, 220) * s);
        p.depart = hasard(0.35, 1.2);
        p.angle = hasard(0, 360);
        p.vAngle = hasard(-360, 360);
        p.bascule = hasard(0, 6.28);
        p.vBascule = hasard(3, 8);
        p.taille = hasard(6, 11) * qMax(0.8, s);
        p.couleur = cs[std::rand() % cs.size()];
        p.forme = std::rand() % 3;
        m_pieces << p;
    }
}

void Confettis::tic()
{
    const double t = m_horloge.elapsed() / 1000.0;
    if (t > DUREE_FETE) {
        m_minuteur.stop();
        deleteLater();
        return;
    }
    if (parentWidget() && geometry() != parentWidget()->rect()) setGeometry(parentWidget()->rect());
    const double dt = qBound(0.0, t - m_tPrecedent, 0.05);
    m_tPrecedent = t;
    const double s = qMax(300, height()) / 900.0;
    const double gravite = 1250 * s;
    for (Piece &p : m_pieces) {
        if (t < p.depart) continue;
        p.vitesse.ry() += gravite * dt;
        // le papier freine dans l'air : chute lente qui flotte
        const double frein = p.vitesse.y() > 0 ? 3.2 : 0.9;
        p.vitesse *= (1.0 - qMin(0.5, frein * dt));
        p.vitesse.rx() += std::sin(p.bascule) * 40 * s * dt;
        p.pos += p.vitesse * dt;
        p.angle += p.vAngle * dt;
        p.bascule += p.vBascule * dt;
    }
    update();
}

// Fanions triangulaires sur un fil qui pend (chaînette), qui tombe du haut puis se balance
void Confettis::dessinerGuirlande(QPainter &p, double t, double y0, double creux, double echelle, double dephasage,
                                  double opacite)
{
    const double W = width();
    const double chute = sortieCubique(phase(t, 0.0 + dephasage * 0.15, 0.7));
    const double rebondi = rebond(chute);
    const double y = y0 - (1 - rebondi) * (creux + 120 * echelle);
    const double balance = std::sin(t * 2.6 + dephasage) * 7 * echelle * (1 - 0.5 * phase(t, 1.0, 3.0));
    const double c = creux + balance;
    auto fil = [&](double u) { return QPointF(-20 + (W + 40) * u, y + 4 * c * u * (1 - u)); };
    p.save();
    p.setOpacity(opacite);
    QPainterPath chemin;
    chemin.moveTo(fil(0));
    for (int i = 1; i <= 60; ++i) chemin.lineTo(fil(i / 60.0));
    p.setPen(QPen(QColor(255, 255, 255, 220), 2.2 * echelle));
    p.setBrush(Qt::NoBrush);
    p.drawPath(chemin);
    p.setPen(QPen(QColor(11, 79, 85, 120), 1.0 * echelle));
    p.drawPath(chemin.translated(0, 1.2 * echelle));

    const auto &cs = couleursFete();
    const int n = qMax(8, int(W / (58 * echelle)));
    const double l = 34 * echelle, h = 46 * echelle;
    for (int i = 0; i < n; ++i) {
        const double u = (i + 0.5) / n;
        const QPointF a = fil(u - 0.45 / n), b = fil(u + 0.45 / n);
        const QPointF m = (a + b) / 2;
        const double pente = qRadiansToDegrees(std::atan2(b.y() - a.y(), b.x() - a.x()));
        const double oscille = std::sin(t * 4.0 + i * 0.9 + dephasage) * 6 * (1 - 0.6 * phase(t, 0.8, 3.0));
        p.save();
        p.translate(m);
        p.rotate(pente + oscille);
        QPainterPath fanion;
        fanion.moveTo(-l / 2, 0);
        fanion.lineTo(l / 2, 0);
        fanion.lineTo(0, h);
        fanion.closeSubpath();
        QColor coul = cs[(i + int(dephasage * 3)) % cs.size()];
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 35));
        p.drawPath(fanion.translated(2 * echelle, 3 * echelle));
        QLinearGradient g(0, 0, 0, h);
        g.setColorAt(0, coul.lighter(112));
        g.setColorAt(1, coul.darker(108));
        p.setBrush(g);
        p.setPen(coul == QColor("#FFFDF8") ? QPen(QColor("#C4ECE2"), 1) : Qt::NoPen);
        p.drawPath(fanion);
        // petit motif : point blanc au centre du fanion
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, coul == QColor("#FFFDF8") ? 0 : 150));
        p.drawEllipse(QPointF(0, h * 0.34), 3.2 * echelle, 3.2 * echelle);
        p.restore();
    }
    p.restore();
}

void Confettis::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double t = m_horloge.elapsed() / 1000.0;
    const double W = width(), H = height();
    const double s = qMax(300.0, H) / 900.0;
    const double fin = 1.0 - phase(t, DUREE_FETE - 0.7, 0.7);   // tout s'efface à la fin

    // confettis
    for (const Piece &c : m_pieces) {
        if (t < c.depart || c.pos.y() > H + 40) continue;
        p.save();
        p.setOpacity(fin);
        p.translate(c.pos);
        p.rotate(c.angle);
        p.scale(1.0, 0.25 + 0.75 * std::fabs(std::cos(c.bascule)));   // le papier tourne sur lui-même
        p.setPen(Qt::NoPen);
        QColor coul = c.couleur;
        if (std::cos(c.bascule) < 0) coul = coul.darker(118);          // face arrière un peu plus foncée
        p.setBrush(coul);
        const double z = c.taille;
        switch (c.forme) {
        case 0: p.drawRect(QRectF(-z / 2, -z * 0.28, z, z * 0.56)); break;
        case 1: p.drawEllipse(QPointF(0, 0), z * 0.38, z * 0.38); break;
        case 2: {
            QPainterPath tri;
            tri.moveTo(0, -z * 0.45);
            tri.lineTo(z * 0.42, z * 0.32);
            tri.lineTo(-z * 0.42, z * 0.32);
            tri.closeSubpath();
            p.drawPath(tri);
            break;
        }
        default: {
            QPainterPath serp;
            serp.moveTo(-z, 0);
            serp.cubicTo(-z * 0.5, -z * 0.6, 0, z * 0.6, z * 0.5, 0);
            serp.cubicTo(z * 0.8, -z * 0.4, z, -z * 0.2, z * 1.2, 0);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(coul, qMax(2.0, z * 0.22), Qt::SolidLine, Qt::RoundCap));
            p.drawPath(serp);
            break;
        }
        }
        p.restore();
    }

    // deux guirlandes en haut de l'écran
    dessinerGuirlande(p, t, 0, 70 * s, s, 0.0, fin);
    dessinerGuirlande(p, t, -6 * s, 130 * s, s * 0.82, 1.7, fin * 0.95);

    // message : pastille en dégradé, juste sous les guirlandes
    if (!m_titre.isEmpty()) {
        const double x = sortieQuartique(phase(t, 0.35, 0.6));
        const double op = x * (1.0 - phase(t, DUREE_FETE - 1.1, 0.6));
        if (op > 0.01) {
            const QFont fT = police(TITRE, 30 * s);
            const QFont fS = police(TEXTE, 15 * s);
            const QString titre = Langue::tr(m_titre), sous = Langue::tr(m_sousTitre);
            const double lT = QFontMetricsF(fT).horizontalAdvance(titre);
            const double lS = sous.isEmpty() ? 0 : QFontMetricsF(fS).horizontalAdvance(sous);
            const double l = qMax(lT, lS) + 80 * s, h = (sous.isEmpty() ? 74 : 104) * s;
            const double echelle = 0.85 + 0.15 * rebond(qMin(1.0, x * 1.05));
            QRectF r(-l / 2, -h / 2, l, h);
            p.save();
            p.translate(W / 2, H * 0.24);
            p.scale(echelle, echelle);
            p.setOpacity(op);
            ombre(p, r, h / 2, s, 1.2);
            QLinearGradient g(r.topLeft(), r.topRight());
            g.setColorAt(0, QColor("#13878A"));
            g.setColorAt(1, QColor("#1DA19F"));
            p.setPen(QPen(QColor(255, 255, 255, 120), 1.5));
            p.setBrush(g);
            p.drawRoundedRect(r, h / 2, h / 2);
            p.setPen(Qt::white);
            p.setFont(fT);
            p.drawText(QRectF(r.left(), r.top() + 10 * s, r.width(), (sous.isEmpty() ? h - 20 * s : 52 * s)),
                       Qt::AlignCenter, titre);
            if (!sous.isEmpty()) {
                p.setFont(fS);
                p.setPen(QColor(255, 255, 255, 215));
                p.drawText(QRectF(r.left(), r.top() + 58 * s, r.width(), 34 * s), Qt::AlignCenter, sous);
            }
            p.restore();
        }
    }
}

//  Cascade::ouvrir : dépliage depuis le haut (masque qui descend) + lignes en fondu décalé
namespace Cascade {
void ouvrir(QWidget *fenetre, const QList<QWidget *> &lignes, int decalage)
{
    if (!fenetre) return;
    QPointer<QWidget> f(fenetre);
    // les lignes commencent transparentes ; l'effet est retiré à la fin (pas d'effet permanent)
    QList<QPointer<QWidget>> liste;
    for (QWidget *l : lignes) {
        auto *e = new QGraphicsOpacityEffect(l);
        e->setOpacity(0.0);
        l->setGraphicsEffect(e);
        liste << l;
    }
    const int n = int(liste.size());
    const int duree = 380 + decalage * qMin(n, 8);
    auto *a = new QVariantAnimation(fenetre);
    a->setStartValue(0.0);
    a->setEndValue(double(duree));
    a->setDuration(duree);
    QObject::connect(a, &QVariantAnimation::valueChanged, fenetre, [f, liste, decalage](const QVariant &v) {
        if (!f) return;
        const double ms = v.toDouble();
        const double t = qBound(0.0, ms / 300.0, 1.0);
        const double e = 1 - std::pow(1 - t, 3);   // sortie cubique
        f->setWindowOpacity(0.35 + 0.65 * e);
        f->setMask(QRegion(0, 0, f->width(), qMax(1, int(f->height() * e) + 1)));
        for (int i = 0; i < liste.size(); ++i) {
            if (!liste[i]) continue;
            auto *ef = qobject_cast<QGraphicsOpacityEffect *>(liste[i]->graphicsEffect());
            if (!ef) continue;
            const double ti = qBound(0.0, (ms - 90 - i * decalage) / 220.0, 1.0);
            ef->setOpacity(ti);
        }
    });
    QObject::connect(a, &QVariantAnimation::finished, fenetre, [f, liste] {
        if (!f) return;
        f->clearMask();
        f->setWindowOpacity(1.0);
        for (const auto &l : liste) if (l) l->setGraphicsEffect(nullptr);
    });
    f->setMask(QRegion(0, 0, f->width(), 1));
    a->start(QAbstractAnimation::DeleteWhenStopped);
}
}

//  CAMION DE COMMANDE (« Buy now » qui part en camion de livraison)
namespace {
double borne01(double x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
double etape(double t, double debut, double duree) { return borne01((t - debut) / duree); }
double douxEntree(double x) { return x * x * x; }
double douxSortie(double x) { return 1 - std::pow(1 - x, 3); }
double rebondCamion(double x) { const double c1 = 1.70158, c3 = c1 + 1; return 1 + c3 * std::pow(x - 1, 3) + c1 * std::pow(x - 1, 2); }
const double DUREE_CAMION = 4.9;
} // namespace

void CamionCommande::lancer(QWidget *parent, const QString &numero, const QString &detail, const QString &arrivee)
{
    if (!parent) return;
    auto *c = new CamionCommande(parent, numero, detail, arrivee);
    c->show();
    c->raise();
}

CamionCommande::CamionCommande(QWidget *parent, const QString &numero, const QString &detail, const QString &arrivee)
    : QWidget(parent), m_numero(numero), m_detail(detail), m_arrivee(arrivee)
{
    setGeometry(parent->rect());
    setAttribute(Qt::WA_DeleteOnClose);
    setCursor(Qt::PointingHandCursor);
    m_horloge.start();
    m_tic.setInterval(15);
    connect(&m_tic, &QTimer::timeout, this, [this] {
        if (parentWidget() && geometry() != parentWidget()->rect()) setGeometry(parentWidget()->rect());
        const double t = m_horloge.elapsed() / 1000.0;
        if (!m_sonJoue && t > 2.25) { m_sonJoue = true; Sons::jouer(Sons::Fete); }
        const double fin = m_finForcee >= 0 ? m_finForcee : DUREE_CAMION;
        if (t > fin + 0.4) { m_tic.stop(); close(); return; }
        update();
    });
    m_tic.start();
    Sons::jouer(Sons::Commande);
}

void CamionCommande::mousePressEvent(QMouseEvent *)
{
    const double t = m_horloge.elapsed() / 1000.0;
    if (m_finForcee < 0) m_finForcee = qMin(t, DUREE_CAMION);
}

void CamionCommande::paintEvent(QPaintEvent *)
{
    const double t = m_horloge.elapsed() / 1000.0;
    const double fin = m_finForcee >= 0 ? m_finForcee : DUREE_CAMION;
    const double entree = douxSortie(etape(t, 0, 0.35));
    const double sortie = etape(t, fin, 0.4);
    const double opacite = entree * (1 - sortie);
    if (opacite <= 0.001) return;

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setOpacity(opacite);
    p.fillRect(rect(), QColor(8, 30, 33, 120));   // voile

    const QColor creme = ModeSombre::fond(QColor("#FFFDF8"));
    const QColor encre = ModeSombre::texte(QColor("#16363A"));
    const QColor gris = ModeSombre::texte(QColor("#4B6461"));
    const QColor petrole("#13878A"), petroleFonce("#0F6F74"), orange("#E2712B"), menthe("#BFE3DA");

    // carte (petit zoom d'entrée)
    const double echelle = 0.92 + 0.08 * rebondCamion(etape(t, 0, 0.45));
    const QSizeF taille(560, 220);
    const QPointF centre = QRectF(rect()).center();
    p.translate(centre);
    p.scale(echelle, echelle);
    p.translate(-centre);
    const QRectF carte(centre.x() - taille.width() / 2, centre.y() - taille.height() / 2, taille.width(), taille.height());
    for (int i = 6; i >= 1; --i) {   // ombre douce
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 10));
        p.drawRoundedRect(carte.adjusted(-i * 2, -i * 2 + 6, i * 2, i * 2 + 6), 26 + i, 26 + i);
    }
    p.setBrush(creme);
    p.setPen(QPen(ModeSombre::bordure(QColor("#EAE2D5")), 1));
    p.drawRoundedRect(carte, 24, 24);
    QPainterPath clip;
    clip.addRoundedRect(carte, 24, 24);
    p.setClipPath(clip);

    // route : pointillés qui défilent
    const double yRoute = carte.bottom() - 46;
    const double roule = etape(t, 1.15, 1.25);
    {
        QColor cr = ModeSombre::bordure(QColor("#DCD2C1"));
        cr.setAlphaF(1 - etape(t, 2.0, 0.4));   // la route s'efface quand le message arrive
        QPen pr(cr, 2, Qt::CustomDashLine, Qt::RoundCap);
        pr.setDashPattern({6, 6});
        pr.setDashOffset(-t * 30);
        p.setPen(pr);
        p.drawLine(QPointF(carte.left() + 20, yRoute + 26), QPointF(carte.right() - 20, yRoute + 26));
    }

    // 1) bouton « Passer la commande » qui se resserre en caisse de camion
    const double serre = douxSortie(etape(t, 0.35, 0.55));
    const double lBouton = 320 - (320 - 170) * serre;
    const double hBouton = 56 + (66 - 56) * serre;
    const double depart = carte.center().x() - 20;
    // 2) cabine qui arrive, puis le camion part vers la droite
    const double cabine = douxSortie(etape(t, 0.85, 0.35));
    const double avance = douxEntree(roule) * (carte.width() * 0.9 + 260);
    const double xCaisse = depart - lBouton / 2 + avance;
    const QRectF caisse(xCaisse, yRoute - hBouton + 10, lBouton, hBouton);

    // traits de vitesse et poussière derrière le camion
    if (roule > 0 && roule < 1) {
        for (int i = 0; i < 4; ++i) {
            const double y = caisse.top() + 12 + i * 13;
            const double l = 30 + 40 * roule + (i % 2) * 18;
            p.setPen(QPen(QColor(petrole.red(), petrole.green(), petrole.blue(), int(150 * (1 - roule))), 2.2, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(caisse.left() - 14 - i * 6, y), QPointF(caisse.left() - 14 - i * 6 - l, y));
        }
        for (int i = 0; i < 5; ++i) {
            const double k = std::fmod(t * 2.2 + i * 0.2, 1.0);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(200, 190, 170, int(90 * (1 - k))));
            p.drawEllipse(QPointF(caisse.left() - 6 - k * 50, yRoute + 16 - k * 10), 4 + k * 8, 4 + k * 8);
        }
    }

    // cabine (orange) devant la caisse
    if (cabine > 0) {
        const double lc = 64 * cabine;
        const QRectF cab(caisse.right() + 4, caisse.top() + 14, lc, caisse.height() - 14);
        QPainterPath pc;
        pc.moveTo(cab.left(), cab.bottom());
        pc.lineTo(cab.left(), cab.top() + 6);
        pc.quadTo(cab.left(), cab.top(), cab.left() + 6, cab.top());
        pc.lineTo(cab.left() + lc * 0.55, cab.top());
        pc.lineTo(cab.right(), cab.top() + cab.height() * 0.45);
        pc.lineTo(cab.right(), cab.bottom() - 6);
        pc.quadTo(cab.right(), cab.bottom(), cab.right() - 6, cab.bottom());
        pc.closeSubpath();
        QLinearGradient gc(cab.topLeft(), cab.bottomLeft());
        gc.setColorAt(0, QColor("#F59A5B"));
        gc.setColorAt(1, orange);
        p.setPen(Qt::NoPen);
        p.setBrush(gc);
        p.drawPath(pc);
        if (lc > 30) {   // vitre
            QPainterPath vitre;
            vitre.moveTo(cab.left() + lc * 0.45, cab.top() + 7);
            vitre.lineTo(cab.left() + lc * 0.56, cab.top() + 7);
            vitre.lineTo(cab.right() - 5, cab.top() + cab.height() * 0.45);
            vitre.lineTo(cab.left() + lc * 0.45, cab.top() + cab.height() * 0.45);
            vitre.closeSubpath();
            p.setBrush(QColor(226, 244, 240, 235));
            p.drawPath(vitre);
            p.setBrush(QColor(255, 236, 150));
            p.drawEllipse(QPointF(cab.right() - 3, cab.bottom() - 10), 3, 3);   // phare
        }
    }

    // caisse (le bouton) : pétrole, brillance, nom de l'atelier
    {
        QLinearGradient gb(caisse.topLeft(), caisse.bottomLeft());
        gb.setColorAt(0, QColor("#1DA19F"));
        gb.setColorAt(1, petroleFonce);
        p.setPen(Qt::NoPen);
        p.setBrush(gb);
        const double ray = (1 - serre) * hBouton / 2 + serre * 10;
        p.drawRoundedRect(caisse, ray, ray);
        p.setBrush(QColor(255, 255, 255, 40));
        p.drawRoundedRect(QRectF(caisse.left() + 8, caisse.top() + 4, caisse.width() - 16, caisse.height() * 0.32), ray * 0.7, ray * 0.7);
        QFont f("DS Manrope");
        f.setBold(true);
        f.setPixelSize(15);
        p.setFont(f);
        p.setPen(QColor(255, 255, 255, int(255 * (1 - serre))));
        p.drawText(caisse, Qt::AlignCenter, QString::fromUtf8("Passer la commande  ›"));
        if (serre > 0) {
            QFont fm("DS Playfair");
            fm.setBold(true);
            fm.setPixelSize(16);
            p.setFont(fm);
            p.setPen(QColor(255, 253, 248, int(255 * serre)));
            p.drawText(caisse.adjusted(0, 6, 0, -caisse.height() / 2 + 6), Qt::AlignCenter, "Dar el san3aa");
            QFont fn("DS Manrope");
            fn.setPixelSize(11);
            fn.setBold(true);
            p.setFont(fn);
            p.setPen(QColor(menthe.red(), menthe.green(), menthe.blue(), int(255 * serre)));
            p.drawText(caisse.adjusted(0, caisse.height() / 2 - 2, 0, -4), Qt::AlignCenter, m_numero);
        }
    }

    // roues (elles tournent pendant la course)
    if (cabine > 0.2) {
        const double a = (cabine - 0.2) / 0.8;
        for (double xr : {caisse.left() + 30, caisse.right() - 22, caisse.right() + 4 + 64 * cabine - 18}) {
            const QPointF c(xr, yRoute + 12);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(22, 54, 58, int(255 * a)));
            p.drawEllipse(c, 11, 11);
            p.setBrush(QColor(230, 230, 225, int(255 * a)));
            p.drawEllipse(c, 4.5, 4.5);
            p.setPen(QPen(QColor(120, 130, 128, int(255 * a)), 1.6));
            const double ang = avance / 11.0;
            for (int k = 0; k < 3; ++k) {
                const double b = ang + k * 2.094;
                p.drawLine(c, c + QPointF(std::cos(b) * 8, std::sin(b) * 8));
            }
        }
    }

    // 3) « Commande passée ✓ »
    const double ok = etape(t, 2.15, 0.55);
    if (ok > 0) {
        const QPointF cc(carte.left() + 70, carte.top() + 92);
        const double r = 30 * rebondCamion(ok);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(19, 135, 138, int(40 * ok)));
        p.drawEllipse(cc, r + 10, r + 10);
        p.setBrush(petrole);
        p.drawEllipse(cc, r, r);
        const double trace = etape(t, 2.4, 0.35);
        if (trace > 0) {
            QPainterPath coche;
            coche.moveTo(cc + QPointF(-12, 1));
            coche.lineTo(cc + QPointF(-3, 10));
            coche.lineTo(cc + QPointF(14, -9));
            QPainterPath partiel;
            const int n = 30;
            for (int i = 0; i <= int(n * trace); ++i) {
                const QPointF q = coche.pointAtPercent(double(i) / n);
                if (i == 0) partiel.moveTo(q); else partiel.lineTo(q);
            }
            p.setPen(QPen(Qt::white, 4.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPath(partiel);
        }
        const double txt = douxSortie(etape(t, 2.35, 0.45));
        const double dx = 18 * (1 - txt);
        p.setOpacity(opacite * txt);
        QFont ft("DS Playfair");
        ft.setBold(true);
        ft.setPixelSize(26);
        p.setFont(ft);
        p.setPen(encre);
        p.drawText(QRectF(carte.left() + 120 + dx, carte.top() + 52, carte.width() - 280, 36), Qt::AlignLeft | Qt::AlignVCenter,
                   QString::fromUtf8("Commande passée"));
        QFont fs("DS Manrope");
        fs.setPixelSize(13);
        p.setFont(fs);
        p.setPen(gris);
        p.drawText(QRectF(carte.left() + 120 + dx, carte.top() + 90, carte.width() - 280, 22), Qt::AlignLeft | Qt::AlignVCenter,
                   m_arrivee);
        p.drawText(QRectF(carte.left() + 32, carte.top() + 140, carte.width() - 64, 22), Qt::AlignCenter,
                   QFontMetrics(fs).elidedText(m_detail, Qt::ElideRight, int(carte.width() - 64)));
        QFont fc("DS Manrope");
        fc.setPixelSize(10);
        fc.setBold(true);
        fc.setLetterSpacing(QFont::AbsoluteSpacing, 1.5);
        p.setFont(fc);
        p.setPen(gris);
        p.drawText(QRectF(carte.right() - 160, carte.top() + 56, 130, 16), Qt::AlignRight, "COMMANDE");
        QFont fnum("DS Manrope");
        fnum.setPixelSize(17);
        fnum.setBold(true);
        p.setFont(fnum);
        p.setPen(orange);
        p.drawText(QRectF(carte.right() - 190, carte.top() + 74, 160, 24), Qt::AlignRight, m_numero);
        // marque de l'atelier en bas
        QFont fm("DS Playfair Italic");
        fm.setPixelSize(13);
        p.setFont(fm);
        p.setPen(petrole);
        p.drawText(QRectF(carte.left(), carte.bottom() - 34, carte.width(), 20), Qt::AlignCenter,
                   QString::fromUtf8("Merci · Dar el san3aa prépare votre livraison"));
    }
}

//  Module Design : barre de navigation du haut, bouton du thème et voile du thème (v45, lentille v46)
//  (voir navhaut.h)

using namespace Design;

namespace {
const double HAUTEUR_PILULE = 46;   // pilule qui contient les modules
const double HAUTEUR_ELEMENT = 36;  // un module (et la pastille)
const double MARGE = 5;             // entre la pilule et les modules
const double ECART = 2;             // entre deux modules
const double ICONE = 17;
const double COMPACT = 40;          // largeur d'un module réduit à son icône
const double LARGEUR_MARQUE = 182;

double lerp(double a, double b, double t) { return a + (b - a) * t; }
double sortieQuint(double x) { return 1 - qPow(1 - borne(x), 5); }

QFont policeModule(bool gras)
{
    QFont f = police(gras ? GRAS : TEXTE, 13);
    if (!gras) f.setWeight(QFont::DemiBold);
    return f;
}

// couleurs (claires, ou du mode sombre)
QColor cFond() { return ModeSombre::actif() ? QColor("#0D3F43") : PETROLE; }   // v47 : la barre est la touche de couleur
QColor cPilule() { return ModeSombre::actif() ? QColor("#0A3236") : PETROLE_FONCE; }
QColor cBordPilule() { return QColor(196, 236, 226, 60); }
QColor cTexte() { return QColor(255, 253, 248, 210); }
QColor cTexteActif() { return ModeSombre::actif() ? ENCRE_FONCEE : PETROLE_FONCE; }
QColor cPastille() { return ModeSombre::actif() ? MENTHE : CREME; }
}   // namespace

//  NavHaut
NavHaut::NavHaut(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_logo = QPixmap(":/icons/embleme_clair.png");   // le « DS » du logo (menthe + orange)
    if (!m_logo.isNull())   // une seule fois : le logo à la taille du médaillon (net, sans recalcul)
        m_logo = m_logo.scaled(68, 68, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    m_anim = new QVariantAnimation(this);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    m_anim->setDuration(460);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_progres = v.toDouble();
        m_angle = lerp(m_angleDepart, m_ouvert ? 180 : 0, sortieQuint(m_progres));
        update();
    });

    m_animLentille = new QVariantAnimation(this);
    m_animLentille->setStartValue(0.0);
    m_animLentille->setEndValue(1.0);
    m_animLentille->setDuration(420);   // linéaire : les deux bords ont chacun leur courbe
    connect(m_animLentille, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        // v47 (vidéo « Glassy Sidebar ») : la lentille S'ÉTIRE comme une goutte : le bord du côté où
        // elle va part le premier, l'autre bord la rattrape ensuite
        const double t = v.toDouble();
        const QRectF &a = m_lentilleDepart, &b = m_lentilleCible;
        const bool versDroite = b.center().x() >= a.center().x();
        const double avant = sortieQuint(t / 0.62), arriere = sortieQuint((t - 0.2) / 0.8);
        const double e = 1 - qPow(1 - t, 3);
        const double g = lerp(a.left(), b.left(), versDroite ? arriere : avant);
        const double d = lerp(a.right(), b.right(), versDroite ? avant : arriere);
        const double h = lerp(a.top(), b.top(), e), bas = lerp(a.bottom(), b.bottom(), e);
        m_lentille = QRectF(g, h, qMax(0.0, d - g), qMax(0.0, bas - h));
        m_lentilleOpacite = lerp(m_opaciteDepart, m_opaciteCible, e);
        update();
    });
    m_ouvert = QSettings(QSettings::IniFormat, QSettings::UserScope, "DarElSan3aa", "affichage").value("menuOuvert", true).toBool();
    m_angle = m_angleDepart = m_ouvert ? 180 : 0;
}

// Bouton « < / > » au bout de la pilule : la barre se replie sur ses icônes ou s'ouvre en glissant
void NavHaut::basculerOuverture()
{
    m_depart = largeursCourantes();
    m_angleDepart = m_angle;
    m_ouvert = !m_ouvert;
    QSettings(QSettings::IniFormat, QSettings::UserScope, "DarElSan3aa", "affichage").setValue("menuOuvert", m_ouvert);
    m_ancien = m_actif;   // la pastille ne voyage pas : elle s'ouvre ou se replie avec son module
    m_cible = largeursCibles(m_actif);
    m_anim->stop();
    m_progres = 0.0;
    m_anim->start();
    viserLentille(-1);
}

QRectF NavHaut::rectBascule(const QVector<double> &largeurs) const
{
    const QRectF dernier = rectElement(largeurs, int(largeurs.size()) - 1);
    return QRectF(dernier.right() + ECART + 3, height() / 2.0 - 15, 30, 30);
}

// La lentille part de là où elle est (même au milieu d'un mouvement) : jamais de saut
void NavHaut::viserLentille(int index)
{
    m_lentilleDepart = m_lentille;
    m_opaciteDepart = m_lentilleOpacite;
    if (index >= 0) {
        m_lentilleCible = rectElement(largeursCourantes(), index);
        m_opaciteCible = 1.0;
        if (m_lentilleOpacite < 0.05) m_lentilleDepart = m_lentilleCible.adjusted(6, 4, -6, -4);   // apparaît sur place
    } else {
        m_lentilleCible = m_lentille.adjusted(4, 3, -4, -3);   // se resserre en s'effaçant
        m_opaciteCible = 0.0;
    }
    m_animLentille->stop();
    m_animLentille->start();
}

void NavHaut::setElements(const QVector<Element> &elements)
{
    m_elements = elements;
    m_actif = m_ancien = 0;
    m_cible = m_depart = largeursCibles(0);
    m_progres = 1.0;
    update();
}

int NavHaut::finMarque() const { return int(18 + LARGEUR_MARQUE); }

void NavHaut::relire()
{
    m_anim->stop();
    m_progres = 1.0;
    m_cible = m_depart = largeursCibles(m_actif);
    update();
}

void NavHaut::setZone(int x, int largeur)
{
    if (x == m_x && qMax(0, largeur) == m_largeur && !m_cible.isEmpty()) return;   // rien ne change : le glissement continue
    m_x = x;
    m_largeur = qMax(0, largeur);
    m_anim->stop();
    m_progres = 1.0;
    m_cible = m_depart = largeursCibles(m_actif);
    update();
}

double NavHaut::largeurPleine(int i) const
{
    const QFontMetricsF fm(policeModule(true));
    return 12 + ICONE + 7 + fm.horizontalAdvance(Langue::tr(m_elements[i].texte)) + 14;
}

bool NavHaut::compact() const
{
    double total = 2 * MARGE + 36;   // + le bouton « < / > »
    for (int i = 0; i < m_elements.size(); ++i) total += largeurPleine(i) + ECART;
    return total > m_largeur;
}

QVector<double> NavHaut::largeursCibles(int actif) const
{
    QVector<double> l(m_elements.size());
    const bool c = compact();
    for (int i = 0; i < l.size(); ++i)   // repliée : rien que les icônes
        l[i] = m_ouvert && (!c || i == actif) ? largeurPleine(i) : COMPACT;
    return l;
}

QVector<double> NavHaut::largeursCourantes() const
{
    if (m_depart.size() != m_cible.size()) return m_cible;
    const double e = sortieQuint(m_progres);
    QVector<double> l(m_cible.size());
    for (int i = 0; i < l.size(); ++i) l[i] = lerp(m_depart[i], m_cible[i], e);
    return l;
}

QRectF NavHaut::rectElement(const QVector<double> &largeurs, int i) const
{
    double x = m_x + MARGE;
    for (int k = 0; k < i && k < largeurs.size(); ++k) x += largeurs[k] + ECART;
    const double w = i < largeurs.size() ? largeurs[i] : COMPACT;
    return QRectF(x, (height() - HAUTEUR_ELEMENT) / 2.0, w, HAUTEUR_ELEMENT);
}

int NavHaut::elementSous(const QPointF &pos) const
{
    const QVector<double> l = largeursCourantes();
    for (int i = 0; i < m_elements.size(); ++i)
        if (rectElement(l, i).adjusted(-1, -4, 1, 4).contains(pos)) return i;
    if (!m_elements.isEmpty() && rectBascule(l).adjusted(-3, -6, 3, 6).contains(pos)) return -3;   // ouvrir / replier
    if (QRectF(18, 0, LARGEUR_MARQUE, height()).contains(pos)) return -2;   // la marque : retour à l'accueil
    return -1;
}

void NavHaut::activer(int index, bool anime)
{
    if (index < 0 || index >= m_elements.size()) return;
    const QVector<double> maintenant = largeursCourantes();
    // pastille actuelle (même au milieu d'un glissement) : point de départ du nouveau glissement
    m_depart = maintenant;
    m_ancien = m_actif;
    m_actif = index;
    m_cible = largeursCibles(index);
    m_anim->stop();
    if (!anime || !isVisible() || m_ancien == m_actif) {
        m_progres = 1.0;
        m_depart = m_cible;
        m_ancien = m_actif;
        update();
        return;
    }
    m_progres = 0.0;
    m_anim->start();
}

void NavHaut::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setLayoutDirection(Qt::LeftToRight);   // les places sont calculées de gauche à droite, même en arabe
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), cFond());
    p.setPen(QPen(ORANGE, 2));   // fil orange sous la barre
    p.drawLine(QPointF(0, height() - 1), QPointF(width(), height() - 1));

    // ---- marque : médaillon + nom ----
    {
        const QRectF med(18, (height() - 42) / 2.0, 42, 42);
        p.setPen(Qt::NoPen);
        p.setBrush(PETROLE_FONCE);
        p.drawEllipse(med);
        p.setPen(QPen(ORANGE, 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(med.adjusted(-2.5, -2.5, 2.5, 2.5));
        if (!m_logo.isNull()) {
            const QSizeF t = QSizeF(m_logo.size()) / m_logo.devicePixelRatioF() * (32.0 / 68.0);
            const QRectF r(med.center().x() - t.width() / 2, med.center().y() - t.height() / 2, t.width(), t.height());
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawPixmap(r, m_logo, m_logo.rect());
        }
        p.setPen(PAPIER);
        p.setFont(police(TITRE, 17));
        p.drawText(QRectF(med.right() + 12, med.top() - 1, 140, 24), Qt::AlignLeft | Qt::AlignVCenter, "Dar el San3aa");
        p.setPen(MENTHE);
        p.setFont(police(TEXTE, 10.5, 104));
        p.drawText(QRectF(med.right() + 12, med.top() + 22, 150, 18), Qt::AlignLeft | Qt::AlignVCenter,
                   Langue::tr("Atelier de confection"));
    }
    if (m_elements.isEmpty()) return;

    // ---- pilule des modules ----
    const QVector<double> l = largeursCourantes();
    const QRectF bascule = rectBascule(l);
    const QRectF pilule(m_x, (height() - HAUTEUR_PILULE) / 2.0, bascule.right() + MARGE + 3 - m_x, HAUTEUR_PILULE);
    p.setPen(QPen(cBordPilule(), 1));
    p.setBrush(cPilule());
    p.drawRoundedRect(pilule, HAUTEUR_PILULE / 2, HAUTEUR_PILULE / 2);
    // pilule de verre : un reflet clair sur le haut
    p.setPen(QPen(QColor(255, 255, 255, 46), 1.2, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(pilule.left() + 22, pilule.top() + 1.6), QPointF(pilule.right() - 22, pilule.top() + 1.6));
    // bouton « < / > » : la flèche tourne quand la barre s'ouvre ou se replie
    {
        const bool survole = m_survol == -3;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, survole ? 60 : 30));
        p.drawEllipse(bascule);
        p.save();
        p.translate(bascule.center());
        p.rotate(m_angle);
        p.setPen(QPen(PAPIER, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF({QPointF(-2.5, -5), QPointF(2.5, 0), QPointF(-2.5, 5)}));
        p.restore();
    }

    // ---- lentille de verre (survol) : elle glisse de module en module et penche vers la souris ----
    if (m_lentilleOpacite > 0.01 && !m_lentille.isEmpty()) {
        QRectF r = m_lentille;
        if (r.contains(QPointF(m_curseurX, r.center().y())))   // petit aimant : 3 px vers le curseur
            r.translate(qBound(-3.0, (m_curseurX - r.center().x()) * 0.08, 3.0), 0);
        const double o = m_lentilleOpacite;
        // verre : blanc transparent, bord clair, reflet en haut et ombre douce en bas
        p.setPen(QPen(QColor(255, 255, 255, int(85 * o)), 1));
        p.setBrush(QColor(255, 255, 255, int(38 * o)));
        p.drawRoundedRect(r, HAUTEUR_ELEMENT / 2, HAUTEUR_ELEMENT / 2);
        p.setPen(QPen(QColor(255, 255, 255, int(160 * o)), 1.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(r.left() + r.height() / 2, r.top() + 1.6), QPointF(r.right() - r.height() / 2, r.top() + 1.6));
        p.setPen(QPen(QColor(8, 60, 64, int(80 * o)), 1.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(r.left() + r.height() / 2, r.bottom() - 1.2), QPointF(r.right() - r.height() / 2, r.bottom() - 1.2));
    }

    // ---- pastille : elle s'étire (bord avant en premier, bord arrière ensuite) ----
    QRectF pastille = rectElement(l, m_actif);
    if (m_progres < 1.0 && m_ancien != m_actif) {
        const QRectF a = rectElement(m_depart, m_ancien), b = rectElement(m_cible, m_actif);
        const bool versDroite = b.center().x() > a.center().x();
        const double avant = sortieQuint(m_progres / 0.78);
        const double arriere = sortieQuint((m_progres - 0.16) / 0.84);
        const double gauche = lerp(a.left(), b.left(), versDroite ? arriere : avant);
        const double droite = lerp(a.right(), b.right(), versDroite ? avant : arriere);
        pastille = QRectF(gauche, b.top(), droite - gauche, b.height());
    }
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(8, 60, 64, 70));   // petite ombre sous la pastille
    p.drawRoundedRect(pastille.translated(0, 2), HAUTEUR_ELEMENT / 2, HAUTEUR_ELEMENT / 2);
    p.setBrush(cPastille());
    p.drawRoundedRect(pastille, HAUTEUR_ELEMENT / 2, HAUTEUR_ELEMENT / 2);

    // ---- modules : icône + nom (le nom s'efface quand le module se réduit) ----
    for (int i = 0; i < m_elements.size(); ++i) {
        const QRectF r = rectElement(l, i);
        const bool dedans = pastille.intersects(r) && (i == m_actif || pastille.contains(r.center()));
        const QColor c = dedans ? cTexteActif() : (i == m_survol ? PAPIER : cTexte());
        const double pleine = largeurPleine(i);
        const double ouverture = borne((r.width() - COMPACT) / qMax(1.0, pleine - COMPACT));
        const double xIcone = lerp(r.left() + (COMPACT - ICONE) / 2, r.left() + 12, ouverture);
        icone(p, m_elements[i].icone, QRectF(xIcone, r.center().y() - ICONE / 2, ICONE, ICONE), c, 1.9);
        if (ouverture > 0.02) {
            p.save();
            p.setClipRect(r.adjusted(0, 0, -6, 0));
            QColor ct = c;
            ct.setAlphaF(ouverture * ouverture);
            p.setPen(ct);
            p.setFont(policeModule(i == m_actif));
            p.drawText(QRectF(xIcone + ICONE + 7, r.top(), 200, r.height()), Qt::AlignLeft | Qt::AlignVCenter,
                       Langue::tr(m_elements[i].texte));
            p.restore();
        }
    }
}

void NavHaut::mouseMoveEvent(QMouseEvent *e)
{
    const int s = elementSous(e->position());
    const int survol = s >= 0 || s == -3 ? s : -1;
    setCursor(s == -1 ? Qt::ArrowCursor : Qt::PointingHandCursor);
    m_curseurX = e->position().x();
    if (survol == m_survol && m_lentilleOpacite > 0.01) update();   // l'aimant suit la souris
    if (survol != m_survol) {
        m_survol = survol;
        viserLentille(survol >= 0 && survol != m_actif ? survol : -1);
        // module réduit à son icône : son nom en infobulle
        const QVector<double> l = largeursCourantes();
        if (survol >= 0 && rectElement(l, survol).width() < largeurPleine(survol) - 2)
            QToolTip::showText(mapToGlobal(rectElement(l, survol).bottomLeft().toPoint() + QPoint(0, 10)),
                               Langue::tr(m_elements[survol].texte), this);
        else if (survol == -3)
            QToolTip::showText(mapToGlobal(rectBascule(l).bottomLeft().toPoint() + QPoint(0, 10)),
                               Langue::tr(m_ouvert ? "Replier le menu" : "Ouvrir le menu"), this);
        else
            QToolTip::hideText();
        update();
    }
}

void NavHaut::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton) return;
    int s = elementSous(e->position());
    if (s == -3) { basculerOuverture(); return; }
    if (s == -2) s = 0;   // la marque ramène à l'accueil
    if (s >= 0) viserLentille(-1);   // la pastille prend le relais de la lentille
    if (s >= 0 && clic) clic(s);
}

void NavHaut::leaveEvent(QEvent *)
{
    m_survol = -1;
    viserLentille(-1);
    QToolTip::hideText();
    update();
}

//  BoutonTheme : lune (passer en sombre) <-> soleil (passer en clair)
BoutonTheme::BoutonTheme(QWidget *parent) : QWidget(parent)
{
    setFixedSize(72, 38);   // v48 : pilule
    setCursor(Qt::PointingHandCursor);
    setToolTip("Mode sombre");
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(560);
    {
        QEasingCurve c(QEasingCurve::OutBack);
        c.setOvershoot(1.4);
        m_anim->setEasingCurve(c);
    }
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_etat = v.toDouble();
        update();
    });
    m_etat = ModeSombre::actif() ? 1 : 0;
}

void BoutonTheme::synchroniser(bool anime)
{
    const double cible = ModeSombre::actif() ? 1 : 0;
    setToolTip(ModeSombre::actif() ? "Mode clair" : "Mode sombre");
    m_anim->stop();
    if (!anime) { m_etat = cible; update(); return; }
    m_anim->setStartValue(m_etat);
    m_anim->setEndValue(cible);
    m_anim->start();
}

// v48 : interrupteur en pilule (reel « Lunar / Solar ») : en clair, un soleil orange à gauche sur
// fond crème ; en sombre, une lune à droite sur fond nuit avec des étoiles. La boule glisse en
// s'étirant comme une goutte, puis le nouveau thème s'étend en cercle depuis elle (VoileTheme).
static QColor melange(const QColor &a, const QColor &b, double t)
{
    t = qBound(0.0, t, 1.0);
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t, a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

QPointF BoutonTheme::centreBoule(double e) const
{
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    const double d = r.height() - 6;
    return QPointF(lerp(r.left() + 3 + d / 2, r.right() - 3 - d / 2, e), r.center().y());
}

void BoutonTheme::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setLayoutDirection(Qt::LeftToRight);   // les places sont calculées de gauche à droite, même en arabe
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    const double e = m_etat;                 // peut dépasser 0..1 (OutBack) : petit rebond au bout
    const double eb = borne(e);
    const double rayonPiste = r.height() / 2;

    // piste : crème -> nuit
    const QColor fondClair = m_survol ? QColor("#FFFDF8") : CREME, fondSombre = m_survol ? QColor("#0F4448") : QColor("#0A3236");
    p.setPen(QPen(melange(QColor(255, 255, 255, 140), QColor("#1D5A5F"), eb), 1));
    p.setBrush(melange(fondClair, fondSombre, eb));
    p.drawRoundedRect(r, rayonPiste, rayonPiste);

    // étoiles (sombre) à gauche, petits nuages (clair) à droite
    p.setPen(Qt::NoPen);
    if (eb > 0.05) {
        p.setBrush(alpha(CREME, eb));
        const QPointF etoiles[] = {{r.left() + 12, r.top() + 10}, {r.left() + 21, r.top() + 22}, {r.left() + 30, r.top() + 12},
                                   {r.left() + 14, r.top() + 27}};
        const double tailles[] = {1.6, 1.2, 1.0, 0.9};
        for (int k = 0; k < 4; ++k) p.drawEllipse(etoiles[k] + QPointF(0, (1 - eb) * 6), tailles[k] * (0.6 + 0.4 * eb), tailles[k] * (0.6 + 0.4 * eb));
    }
    if (eb < 0.95) {
        p.setBrush(alpha(QColor("#C4ECE2"), 1 - eb));
        const double dy = eb * 6;
        p.drawEllipse(QPointF(r.right() - 22, r.center().y() + 3 + dy), 6, 4.2);
        p.drawEllipse(QPointF(r.right() - 15, r.center().y() + 1 + dy), 5, 5);
        p.drawEllipse(QPointF(r.right() - 10, r.center().y() + 4 + dy), 4, 3.2);
    }

    // la boule : s'étire pendant le trajet (goutte), revient ronde au bout
    const double d = r.height() - 6;
    const double etire = 14 * std::sin(M_PI * eb);
    const QPointF c = centreBoule(e);
    const QRectF boule(c.x() - d / 2 - etire / 2, c.y() - d / 2 + etire * 0.08, d + etire, d - etire * 0.16);
    p.setBrush(QColor(0, 0, 0, 40));
    p.drawRoundedRect(boule.translated(0, 1.5), boule.height() / 2, boule.height() / 2);
    const QColor soleil = ORANGE, lune = QColor("#F3EDE3");
    p.setBrush(melange(soleil, lune, eb));
    p.drawRoundedRect(boule, boule.height() / 2, boule.height() / 2);

    p.save();
    p.translate(c);
    if (eb < 0.6) {   // rayons du soleil : rentrent dans la boule quand elle part
        const double v = 1 - eb / 0.6;
        p.setPen(QPen(alpha(QColor("#FFFDF8"), v), 1.6, Qt::SolidLine, Qt::RoundCap));
        p.rotate(eb * 90);
        for (int k = 0; k < 8; ++k) {
            p.save();
            p.rotate(k * 45);
            p.drawLine(QPointF(0, -4.8), QPointF(0, -4.8 - 2.6 * v));
            p.restore();
        }
        p.setPen(Qt::NoPen);
        p.setBrush(alpha(QColor("#FFFDF8"), v));
        p.drawEllipse(QPointF(0, 0), 3.2, 3.2);
    }
    if (eb > 0.4) {   // cratères de la lune
        const double v = (eb - 0.4) / 0.6;
        p.setPen(Qt::NoPen);
        p.setBrush(alpha(QColor("#C9BFAE"), v));
        p.drawEllipse(QPointF(-3.5, -3), 3, 3);
        p.drawEllipse(QPointF(4, 2), 2.2, 2.2);
        p.drawEllipse(QPointF(-1.5, 5), 1.5, 1.5);
    }
    p.restore();
}

void BoutonTheme::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && clic) clic();
}

void BoutonTheme::enterEvent(QEnterEvent *) { m_survol = true; update(); }
void BoutonTheme::leaveEvent(QEvent *) { m_survol = false; update(); }

//  VoileTheme : « dark mode wipe »
VoileTheme::VoileTheme(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    hide();
    m_anim = new QVariantAnimation(this);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    m_anim->setDuration(720);
    m_anim->setEasingCurve(QEasingCurve::InOutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_rayon = v.toDouble() * m_rayonMax;
        update();
    });
    connect(m_anim, &QVariantAnimation::finished, this, [this] {
        hide();
        m_ancienne = QPixmap();   // la photo n'est gardée que pendant l'animation
    });
}

void VoileTheme::couvrir(const QPixmap &ancienne)
{
    m_anim->stop();
    m_ancienne = ancienne;
    m_rayon = 0;
    setGeometry(parentWidget()->rect());
    show();
    raise();
    repaint();
}

void VoileTheme::ouvrir(const QPointF &centre)
{
    m_centre = centre;
    double m = 0;
    for (const QPointF &coin : {QPointF(0, 0), QPointF(width(), 0), QPointF(0, height()), QPointF(width(), height())})
        m = qMax(m, QLineF(centre, coin).length());
    m_rayonMax = m + 4;
    raise();
    m_anim->start();
}

void VoileTheme::paintEvent(QPaintEvent *)
{
    if (m_ancienne.isNull()) return;
    QPainter p(this);
    p.setLayoutDirection(Qt::LeftToRight);   // les places sont calculées de gauche à droite, même en arabe
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath reste;
    reste.addRect(rect());
    QPainterPath trou;
    trou.addEllipse(m_centre, m_rayon, m_rayon);
    p.setClipPath(reste.subtracted(trou));
    p.drawPixmap(rect(), m_ancienne);
    // bord du cercle : un fil orange très fin (rappel de la couture)
    if (m_rayon > 1) {
        p.setClipping(false);
        p.setPen(QPen(alpha(ORANGE, 0.55), 1.4));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(m_centre, m_rayon, m_rayon);
    }
}

// Module Design : bouton « + » flottant et ses actions (voir boutonplus.h)

using namespace Design;

namespace {
constexpr double H = 46, ECART_BOUTON = 9, ECART_PART = 20;   // une pastille, l'écart entre deux, l'écart avant « Ma liste »
constexpr double ROND_BOUTON = 32;                            // rond de l'icône
constexpr double OMBRE = 14;                           // place de l'ombre autour des pastilles
constexpr double HAUT = 22;                            // fil visible sous le bouton
constexpr double DECALAGE = 38, ARRIVEE = 260;         // ms : entre deux pastilles, arrivée d'une pastille

QFont policeAction()
{
    QFont f = police(TEXTE, 14);
    f.setWeight(QFont::DemiBold);
    return f;
}
}

//  Le rond « + »
BoutonPlus::BoutonPlus(QWidget *parent, QWidget *hote) : QWidget(parent)
{
    setFixedSize(40, 40);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setAccessibleName("Créer");
    m_fil = new FilActions(hote, this);
    m_attenteOuvrir.setSingleShot(true);
    m_attenteOuvrir.setInterval(70);      // un simple passage de souris n'ouvre rien
    m_attenteFermer.setSingleShot(true);
    m_attenteFermer.setInterval(260);     // le temps de descendre du bouton aux pastilles
    connect(&m_attenteOuvrir, &QTimer::timeout, this, [this] { ouvrir(); });
    connect(&m_attenteFermer, &QTimer::timeout, this, [this] { fermer(); });
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(220);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_t = v.toDouble();
        update();
    });
}

void BoutonPlus::ouvrir(bool clavier)
{
    m_attenteOuvrir.stop();
    m_attenteFermer.stop();
    if (m_ouvert || !actions) return;
    const QList<ActionPlus> liste = actions();
    if (liste.isEmpty()) return;
    m_ouvert = true;
    m_depuis.start();
    m_fil->montrer(liste);
    if (clavier) m_fil->viser(0);
    m_anim->stop();
    m_anim->setStartValue(m_t);
    m_anim->setEndValue(1.0);
    m_anim->start();
}

void BoutonPlus::fermer()
{
    m_attenteOuvrir.stop();
    m_attenteFermer.stop();
    if (!m_ouvert) return;
    m_ouvert = false;
    m_fil->cacher();
    m_anim->stop();
    m_anim->setStartValue(m_t);
    m_anim->setEndValue(0.0);
    m_anim->start();
}

void BoutonPlus::lancer(int i)
{
    const QList<ActionPlus> liste = actions ? actions() : QList<ActionPlus>();
    fermer();
    if (i < 0 || i >= liste.size() || !liste[i].action) return;
    QTimer::singleShot(0, window(), liste[i].action);   // après la fermeture : l'action peut ouvrir une fenêtre
}

void BoutonPlus::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(hasFocus() ? QPen(PAPIER, 2) : QPen(Qt::NoPen));
    p.setBrush(m_survol || m_ouvert ? PAPIER : MENTHE);   // menthe : à part des boutons crème et de l'orange « Déconnexion »
    p.drawEllipse(hasFocus() ? r.adjusted(1, 1, -1, -1) : r);
    p.translate(r.center());
    p.rotate(45 * m_t);
    p.setPen(QPen(NUIT, 2.6, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(-7, 0), QPointF(7, 0));
    p.drawLine(QPointF(0, -7), QPointF(0, 7));
}

void BoutonPlus::enterEvent(QEnterEvent *)
{
    m_survol = true;
    m_attenteFermer.stop();
    if (!m_ouvert) m_attenteOuvrir.start();
    update();
}

void BoutonPlus::leaveEvent(QEvent *)
{
    m_survol = false;
    m_attenteOuvrir.stop();
    if (m_ouvert) m_attenteFermer.start();
    update();
}

void BoutonPlus::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton) return;
    if (!m_ouvert) ouvrir();
    else if (m_depuis.elapsed() > 600) fermer();   // sinon : il vient de s'ouvrir au survol, on le laisse
}

void BoutonPlus::keyPressEvent(QKeyEvent *e)
{
    const int k = e->key();
    if (!m_ouvert) {
        if (k == Qt::Key_Return || k == Qt::Key_Enter || k == Qt::Key_Space || k == Qt::Key_Down) ouvrir(true);
        else QWidget::keyPressEvent(e);
        return;
    }
    const int n = m_fil->nombre(), i = m_fil->vise();
    if (k == Qt::Key_Down) m_fil->viser((i + 1) % n);
    else if (k == Qt::Key_Up) m_fil->viser(i <= 0 ? n - 1 : i - 1);
    else if (k == Qt::Key_Escape) fermer();
    else if ((k == Qt::Key_Return || k == Qt::Key_Enter || k == Qt::Key_Space) && i >= 0) lancer(i);
    else QWidget::keyPressEvent(e);
}

void BoutonPlus::focusOutEvent(QFocusEvent *e)
{
    if (!m_survol) fermer();
    QWidget::focusOutEvent(e);
}

void BoutonPlus::hideEvent(QHideEvent *)
{
    fermer();
}

//  Les pastilles accrochées au fil
FilActions::FilActions(QWidget *hote, BoutonPlus *bouton) : QWidget(hote), m_bouton(bouton)
{
    setMouseTracking(true);
    hide();
    m_anim = new QVariantAnimation(this);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        if (m_ferme) m_opacite = v.toDouble();
        else m_t = v.toDouble();
        update();
    });
    connect(m_anim, &QVariantAnimation::finished, this, [this] { if (m_ferme) hide(); });
}

void FilActions::montrer(const QList<ActionPlus> &liste)
{
    m_pastilles.clear();
    m_vise = -1;
    const QFontMetricsF fm(policeAction());
    double texte = 0;
    for (const ActionPlus &a : liste)
        texte = qMax(texte, fm.horizontalAdvance(Langue::tr(a.texte)) + (a.nombre > 0 ? 34 : 0));
    const double largeur = 18 + texte + 14 + ROND_BOUTON + 7;
    double y = HAUT;
    for (const ActionPlus &a : liste) {
        if (a.aPart && !m_pastilles.isEmpty()) y += ECART_PART - ECART_BOUTON;
        m_pastilles << Pastille{a, QRectF(OMBRE, y, largeur, H), {}, {}};
        y += H + ECART_BOUTON;
    }
    for (Pastille &p : m_pastilles) {
        p.normale = dessiner(p, false);
        p.survolee = dessiner(p, true);
    }
    // les icônes sont exactement sous le « + »
    const QPoint bas = m_bouton->mapTo(parentWidget(), QPoint(m_bouton->width() / 2, m_bouton->height()));
    const double centreIcone = OMBRE + largeur - 7 - ROND_BOUTON / 2;
    setGeometry(qRound(bas.x() - centreIcone), bas.y(), qCeil(largeur + 2 * OMBRE), qCeil(y - ECART_BOUTON + OMBRE + 4));
    m_ferme = false;
    m_opacite = 1;
    m_t = 0;
    raise();
    show();
    const double fin = ARRIVEE + DECALAGE * m_pastilles.size();
    m_anim->stop();
    m_anim->setEasingCurve(QEasingCurve::Linear);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(fin);
    m_anim->setDuration(int(fin));
    m_anim->start();
}

void FilActions::cacher()
{
    if (!isVisible()) return;
    m_anim->stop();
    m_ferme = true;
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    m_anim->setStartValue(m_opacite);
    m_anim->setEndValue(0.0);
    m_anim->setDuration(130);
    m_anim->start();
}

void FilActions::viser(int i)
{
    if (i == m_vise) return;
    m_vise = i;
    update();
}

int FilActions::sous(const QPointF &p) const
{
    for (int i = 0; i < m_pastilles.size(); ++i)
        if (m_pastilles[i].r.adjusted(0, -ECART_BOUTON / 2, 0, ECART_BOUTON / 2).contains(p)) return i;
    return -1;
}

QPixmap FilActions::dessiner(const Pastille &pa, bool survol) const
{
    const double dpr = devicePixelRatioF(), l = pa.r.width();
    QPixmap px(qCeil((l + 2 * OMBRE) * dpr), qCeil((H + 2 * OMBRE) * dpr));
    px.setDevicePixelRatio(dpr);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.translate(OMBRE, OMBRE);
    const bool nuit = ModeSombre::actif();
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(10, 45, 48, nuit ? 20 : 6));
    for (int i = 0; i < 9; ++i) {
        const double e = i * 1.25;
        p.drawRoundedRect(QRectF(-e, 3 - e, l + 2 * e, H + 2 * e), H / 2 + e, H / 2 + e);
    }
    const QColor papier = nuit ? QColor("#123F43") : PAPIER, papierVise = nuit ? QColor("#1B565B") : MENTHE;
    p.setPen(QPen(nuit ? QColor("#2A6A6F") : TRAIT, 1));
    p.setBrush(survol ? papierVise : papier);
    p.drawRoundedRect(QRectF(0.5, 0.5, l - 1, H - 1), H / 2 - 0.5, H / 2 - 0.5);

    const QRectF rond(l - 7 - ROND_BOUTON, (H - ROND_BOUTON) / 2, ROND_BOUTON, ROND_BOUTON);
    p.setPen(Qt::NoPen);
    p.setBrush(pa.a.couleur);
    p.drawEllipse(rond);
    icone(p, pa.a.icone, rond.adjusted(7.5, 7.5, -7.5, -7.5), PAPIER, 2.2);

    QRectF zone(18, 0, rond.left() - 14 - 18, H);
    if (pa.a.nombre > 0) {   // combien il en reste
        const QString n = pa.a.nombre > 99 ? QString("99+") : QString::number(pa.a.nombre);
        QFont f = police(GRAS, 11);
        const double ln = qMax(20.0, QFontMetricsF(f).horizontalAdvance(n) + 11);
        const QRectF c(zone.right() - ln + 4, (H - 20) / 2, ln, 20);
        p.setBrush(ORANGE_FONCE);
        p.drawRoundedRect(c, 10, 10);
        p.setPen(Qt::white);
        p.setFont(f);
        p.drawText(c, Qt::AlignCenter, n);
        zone.setRight(c.left() - 6);
    }
    p.setFont(policeAction());
    p.setPen(nuit ? QColor("#EAF4F1") : ENCRE);
    p.drawText(zone, Qt::AlignRight | Qt::AlignAbsolute | Qt::AlignVCenter, Langue::tr(pa.a.texte));
    return px;
}

void FilActions::paintEvent(QPaintEvent *)
{
    if (m_pastilles.isEmpty()) return;
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.setOpacity(m_opacite);
    // le fil : cousu en pointillés orange, il se déroule devant les pastilles
    const double x = m_pastilles[0].r.right() - 7 - ROND_BOUTON / 2;
    const double bas = m_pastilles.last().r.center().y();
    const double u = sortieCubique(qBound(0.0, m_t / (ARRIVEE + DECALAGE * m_pastilles.size()) * 1.25, 1.0));
    p.setPen(QPen(ORANGE, 2.2, Qt::CustomDashLine, Qt::RoundCap));
    QPen fil = p.pen();
    fil.setDashPattern({2.6, 2.4});
    p.setPen(fil);
    p.drawLine(QPointF(x, 1), QPointF(x, 1 + (bas - 1) * u));
    for (int i = 0; i < m_pastilles.size(); ++i) {
        const Pastille &pa = m_pastilles[i];
        const double k = sortieCubique(qBound(0.0, (m_t - i * DECALAGE) / ARRIVEE, 1.0));
        if (k <= 0) continue;
        p.setOpacity(m_opacite * k);
        p.drawPixmap(QPointF(pa.r.left() - OMBRE, pa.r.top() - OMBRE - (1 - k) * 16), i == m_vise ? pa.survolee : pa.normale);
    }
}

void FilActions::mouseMoveEvent(QMouseEvent *e)
{
    const int i = m_ferme ? -1 : sous(e->position());
    viser(i);
    setCursor(i >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

void FilActions::mousePressEvent(QMouseEvent *e)
{
    if (sous(e->position()) < 0) m_bouton->fermer();
}

void FilActions::mouseReleaseEvent(QMouseEvent *e)
{
    const int i = sous(e->position());
    if (e->button() == Qt::LeftButton && i >= 0 && !m_ferme) m_bouton->lancer(i);
}

void FilActions::enterEvent(QEnterEvent *)
{
    m_bouton->m_attenteFermer.stop();
}

void FilActions::leaveEvent(QEvent *)
{
    viser(-1);
    if (m_bouton->m_ouvert) m_bouton->m_attenteFermer.start();
}

using namespace ProduitInterface;

namespace {

const qreal MARGE_TAB = 56;           // marges gauche / droite
const qreal HAUT_TAB = 268;           // début du contenu (sous le bandeau)
const qreal BAS = DocumentImprimable::HAUTEUR - 104;   // fin du contenu (au-dessus du pied)
const qreal H_ENTETE_TAB = 52;    // ligne de titres du tableau
const qreal PAD = 12;             // marge intérieure d'une cellule
const qreal H_RESUME = 70;
const int TAILLE_TEXTE = 18;

QFont policeCellule(bool gras = false) { return dessin::police(TAILLE_TEXTE, gras); }

} // namespace

TableauImprimable::TableauImprimable(const QString &titre, const QString &sousTitre, const QString &infos,
                                     const QList<Colonne> &colonnes, const QList<Ligne> &lignes,
                                     const QString &resume)
    : m_titre(titre), m_sousTitre(sousTitre), m_infos(infos), m_resume(resume), m_colonnes(colonnes),
      m_lignes(lignes)
{
    double total = 0;
    for (const Colonne &c : m_colonnes)
        total += c.part;
    for (Colonne &c : m_colonnes)
        c.part = total > 0 ? c.part / total : 1.0 / m_colonnes.size();

    // Découpage en pages : autant de lignes que la hauteur le permet
    int debut = 0;
    while (debut < m_lignes.size()) {
        qreal y = HAUT_TAB + H_ENTETE_TAB;
        int n = 0;
        while (debut + n < m_lignes.size()) {
            const qreal h = hauteurLigne(m_lignes[debut + n]);
            if (n > 0 && y + h > BAS)
                break;
            y += h;
            ++n;
        }
        m_pages.append({debut, n});
        debut += n;
    }
    if (m_pages.isEmpty())
        m_pages.append({0, 0});
    // Le résumé va sous le tableau ; s'il ne tient pas sur la dernière page, une page de plus
    if (!m_resume.isEmpty()) {
        const auto &der = m_pages.last();
        qreal y = HAUT_TAB + H_ENTETE_TAB;
        for (int i = der.first; i < der.first + der.second; ++i)
            y += hauteurLigne(m_lignes[i]);
        if (y + 20 + H_RESUME > BAS)
            m_pages.append({int(m_lignes.size()), 0});
    }
}

double TableauImprimable::hauteurLigne(const Ligne &l) const
{
    const qreal largeurUtile = DocumentImprimable::LARGEUR - 2 * MARGE_TAB;
    qreal h = 0;
    for (int c = 0; c < m_colonnes.size() && c < l.size(); ++c) {
        const QFontMetricsF fm(policeCellule(l[c].gras));
        const qreal w = largeurUtile * m_colonnes[c].part - 2 * PAD;
        const QRectF r = fm.boundingRect(QRectF(0, 0, qMax<qreal>(20, w), 10000),
                                         ExcelMaison::retourLigne(l[c].texte, policeCellule(l[c].gras), w), l[c].texte);
        h = qMax(h, r.height());
    }
    return qMax<qreal>(46, h + 2 * PAD + 2);
}

void TableauImprimable::dessinerPage(QPainter &p, int page) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);

    // En-tête : exactement celui du catalogue des produits
    QLinearGradient degrade(0, 0, LARGEUR, 0);
    degrade.setColorAt(0, dessin::TEAL);
    degrade.setColorAt(1, TEAL_CLAIR);
    p.fillRect(QRect(0, 0, LARGEUR, 220), degrade);
    p.fillRect(QRect(0, 220, LARGEUR, 8), dessin::ORANGE);
    QPixmap logo(":/icons/logo_blanc.png");
    if (!logo.isNull())
        p.drawPixmap(QRectF(56, 22, 226, 176), logo, QRectF(logo.rect()));
    p.setPen(Qt::white);
    p.setFont(dessin::police(54, true));
    Langue::drawText(p, QRectF(320, 40, LARGEUR - 380, 70), Qt::AlignLeft | Qt::AlignVCenter, m_titre);
    p.setFont(dessin::police(22));
    Langue::drawText(p, QRectF(320, 112, LARGEUR - 380, 34), Qt::AlignLeft | Qt::AlignVCenter, m_sousTitre);
    p.setFont(dessin::police(19));
    p.setPen(QColor(255, 255, 255, 215));
    Langue::drawText(p, QRectF(320, 150, LARGEUR - 380, 30), Qt::AlignLeft | Qt::AlignVCenter, m_infos);

    // Tableau
    const qreal largeurUtile = LARGEUR - 2 * MARGE_TAB;
    QList<qreal> x;
    qreal cx = MARGE_TAB;
    for (const Colonne &c : m_colonnes) {
        x << cx;
        cx += largeurUtile * c.part;
    }
    x << cx;

    qreal y = HAUT_TAB;
    QPainterPath titres;
    titres.addRoundedRect(QRectF(MARGE_TAB, y, largeurUtile, H_ENTETE_TAB), 10, 10);
    p.fillPath(titres, TEAL_CLAIR);
    p.setPen(Qt::white);
    p.setFont(dessin::police(17, true));
    for (int c = 0; c < m_colonnes.size(); ++c)
        Langue::drawText(p, QRectF(x[c] + PAD, y, x[c + 1] - x[c] - 2 * PAD, H_ENTETE_TAB),
                         (m_colonnes[c].centre ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignVCenter,
                         m_colonnes[c].titre);
    y += H_ENTETE_TAB;

    const auto morceau = m_pages.value(page);
    for (int i = morceau.first; i < morceau.first + morceau.second; ++i) {
        const Ligne &l = m_lignes[i];
        const qreal h = hauteurLigne(l);
        if (i % 2 == 1)
            p.fillRect(QRectF(MARGE_TAB, y, largeurUtile, h), FOND);
        p.setPen(QPen(BORD, 1.5));
        p.drawLine(QPointF(MARGE_TAB, y + h), QPointF(MARGE_TAB + largeurUtile, y + h));
        for (int c = 0; c < m_colonnes.size() && c < l.size(); ++c) {
            p.setFont(policeCellule(l[c].gras));
            p.setPen(l[c].couleur.isValid() ? l[c].couleur : dessin::TEXTE);
            Langue::drawText(p, QRectF(x[c] + PAD, y + PAD, x[c + 1] - x[c] - 2 * PAD, h - 2 * PAD),
                             (m_colonnes[c].centre ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignTop
                                 | ExcelMaison::retourLigne(l[c].texte, p.font(), x[c + 1] - x[c] - 2 * PAD),
                             l[c].texte);
        }
        y += h;
    }
    if (m_lignes.isEmpty()) {
        p.setPen(dessin::GRIS);
        p.setFont(dessin::police(24));
        Langue::drawText(p, QRectF(MARGE_TAB, y + 30, largeurUtile, 80), Qt::AlignCenter, "Aucune ligne à imprimer.");
        y += 110;
    }

    // Résumé sous le tableau, sur la dernière page
    if (!m_resume.isEmpty() && page == nombrePages() - 1) {
        const QRectF zone(MARGE_TAB, y + 20, largeurUtile, H_RESUME);
        QPainterPath cadre;
        cadre.addRoundedRect(zone, 12, 12);
        p.fillPath(cadre, FOND);
        p.fillRect(QRectF(zone.left(), zone.top() + 12, 6, zone.height() - 24), dessin::ORANGE);
        p.setPen(dessin::TEAL);
        p.setFont(dessin::police(19, true));
        Langue::drawText(p, zone.adjusted(26, 0, -20, 0), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                         m_resume);
    }

    // Pied de page (comme le catalogue)
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(MARGE_TAB, HAUTEUR - 80), QPointF(LARGEUR - MARGE_TAB, HAUTEUR - 80));
    p.setFont(dessin::police(18));
    p.setPen(dessin::GRIS);
    Langue::drawText(p, QRectF(MARGE_TAB, HAUTEUR - 74, 700, 50), Qt::AlignLeft | Qt::AlignVCenter,
                     "Dar el san3aa — Connecter • Produire • Réussir");
    Langue::drawText(p, QRectF(LARGEUR - MARGE_TAB - 300, HAUTEUR - 74, 300, 50), Qt::AlignRight | Qt::AlignVCenter,
                     QString("Page %1 / %2").arg(page + 1).arg(nombrePages()));
    p.restore();
}

// ---------- Page « Imprimer » par-dessus la page du module ----------

namespace {
// garde la page d'impression à la taille de la page du module
class SuiviTaille : public QObject
{
public:
    SuiviTaille(QWidget *hote, QWidget *page) : QObject(page), m_hote(hote), m_page(page) { hote->installEventFilter(this); }
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_hote && e->type() == QEvent::Resize && m_page)
            m_page->setGeometry(m_hote->rect());
        return false;
    }
private:
    QPointer<QWidget> m_hote, m_page;
};
} // namespace

std::function<void()> ouvrirImpressionListe(QWidget *hote, const QString &titre, const QString &sousTitre, const QString &pastille,
                           const QList<QWidget *> &options, const CreerDocument &creer, const QString &nomFichier,
                           QWidget *aGauche)
{
    if (!hote || hote->findChild<QFrame *>("pageImpressionListe", Qt::FindDirectChildrenOnly))
        return {};   // déjà ouverte
    auto *page = new QFrame(hote);
    page->setObjectName("pageImpressionListe");
    page->setStyleSheet(QString(STYLE_FORMULAIRE).replace("QFrame#pageForm", "QFrame#pageImpressionListe"));
    page->setGeometry(hote->rect());
    new SuiviTaille(hote, page);
    QPointer<QFrame> garde(page);
    auto rafraichir = pageImpression(page, titre, sousTitre, pastille, options, creer, nomFichier,
                                     [garde]() { if (garde) garde->deleteLater(); }, aGauche);
    for (QWidget *w : options) {
        QList<QComboBox *> listes = w->findChildren<QComboBox *>();
        if (auto *c = qobject_cast<QComboBox *>(w))
            listes << c;
        for (QComboBox *c : std::as_const(listes))
            QObject::connect(c, &QComboBox::currentIndexChanged, page, rafraichir);
    }
    page->show();
    page->raise();
    return rafraichir;
}

// ---------- Version Excel : titre, infos, ligne de titres et lignes, comme le PDF ----------
QList<ExcelMaison::Cellule> TableauImprimable::versExcel(const Ligne &l)
{
    QList<ExcelMaison::Cellule> c;
    for (const Cellule &x : l) c << ExcelMaison::Cellule{x.texte, x.couleur, x.gras};
    return c;
}

QList<ExcelMaison::Feuille> TableauImprimable::feuillesExcel() const
{
    using namespace ExcelMaison;
    Feuille f;
    f.nom = m_titre;
    double total = 0;
    for (const Colonne &c : m_colonnes) total += c.part;
    const double largeurTotale = 14.0 * qMax(4, int(m_colonnes.size()));
    for (const Colonne &c : m_colonnes) f.largeurs << qMax(8.0, largeurTotale * c.part / qMax(1e-9, total));
    f.rangs << Rang{Titre, {{m_titre}}} << Rang{SousTitre, {{m_sousTitre}}} << Rang{SousTitre, {{m_infos}}} << Rang{Vide, {}};
    Rang entete{Entete, {}};
    for (const Colonne &c : m_colonnes) entete.cellules << ExcelMaison::Cellule{c.titre, QColor(), true};
    f.rangs << entete;
    for (const Ligne &l : m_lignes) f.rangs << Rang{ExcelMaison::Ligne, versExcel(l)};
    if (!m_resume.isEmpty()) f.rangs << Rang{Vide, {}} << Rang{Texte, {ExcelMaison::Cellule{m_resume, QColor("#0F6F74"), true}}};
    return {f};
}

using namespace ProduitInterface;

namespace {
const qreal MARGE_DOC = 56;
const qreal HAUT_DOC = 262;
const qreal LARGEUR_UTILE = DocumentImprimable::LARGEUR - 2 * MARGE_DOC;
QFont policeDoc(int px, bool gras = false) { return dessin::police(px, gras); }

qreal hauteurTexte(const QString &t, const QFont &f, qreal largeur)
{
    const QFontMetricsF fm(f);
    return fm.boundingRect(QRectF(0, 0, qMax<qreal>(20, largeur), 100000), ExcelMaison::retourLigne(t, f, largeur), t).height();
}

// Texte sur une ligne : écrit plus petit s'il est trop long, coupé seulement en dessous de la taille mini
void texteAjuste(QPainter &p, const QRectF &r, int alignement, const QString &francais, int px, int mini)
{
    const QString t = Langue::tr(francais);
    while (px > mini && QFontMetricsF(policeDoc(px, true)).horizontalAdvance(t) > r.width()) --px;
    p.setFont(policeDoc(px, true));
    p.drawText(r, alignement, QFontMetricsF(p.font()).elidedText(t, Qt::ElideRight, r.width() + 1));
}
} // namespace

DocumentSections::DocumentSections(const QString &titre, const QString &sousTitre, const QString &infos)
    : m_titre(titre), m_sousTitre(sousTitre), m_infos(infos)
{
}

void DocumentSections::titreSection(const QString &t)
{
    m_excel << ExcelMaison::Rang{ExcelMaison::Vide, {}} << ExcelMaison::Rang{ExcelMaison::Section, {{t}}};
    m_elements.append({58, [t](QPainter &p, qreal y) {
        p.setPen(dessin::TEAL_CLAIR);
        p.setFont(policeDoc(26, true));
        Langue::drawText(p, QRectF(MARGE_DOC, y + 14, LARGEUR_UTILE, 34), Qt::AlignLeft | Qt::AlignVCenter, t);
        p.fillRect(QRectF(MARGE_DOC, y + 50, 60, 4), dessin::ORANGE);
    }});
}

void DocumentSections::cases(const QList<Case> &liste)
{
    if (liste.isEmpty()) return;
    for (const Case &c : liste)
        m_excel << ExcelMaison::Rang{ExcelMaison::Ligne, {ExcelMaison::Cellule{c.etiquette, QColor("#4B6461"), true},
                                                          ExcelMaison::Cellule{QString(c.valeur).replace('\n', " · "), c.couleur, true}}};
    const int n = int(liste.size());
    const qreal ecart = 16, l = (LARGEUR_UTILE - (n - 1) * ecart) / n;
    qreal h = 0;
    for (const Case &c : liste) h = qMax(h, hauteurTexte(c.valeur, policeDoc(22, true), l - 2 * 18));
    const qreal hCase = 40 + h + 22;
    m_elements.append({hCase + 14, [liste, l, ecart, hCase](QPainter &p, qreal y) {
        for (int i = 0; i < liste.size(); ++i) {
            const QRectF r(MARGE_DOC + i * (l + ecart), y + 6, l, hCase);
            QPainterPath f;
            f.addRoundedRect(r, 12, 12);
            p.fillPath(f, dessin::FOND);
            p.setPen(QPen(dessin::BORD, 1.5));
            p.drawPath(f);
            p.setPen(QColor("#4B6461"));
            texteAjuste(p, QRectF(r.left() + 18, r.top() + 12, r.width() - 36, 24), Qt::AlignLeft | Qt::AlignVCenter,
                        liste[i].etiquette.toUpper(), 16, 11);
            p.setPen(liste[i].couleur.isValid() ? liste[i].couleur : dessin::TEXTE);
            p.setFont(policeDoc(22, true));
            Langue::drawText(p, QRectF(r.left() + 18, r.top() + 40, r.width() - 36, r.height() - 48),
                             Qt::AlignLeft | Qt::AlignTop | ExcelMaison::retourLigne(liste[i].valeur, p.font(), r.width() - 36),
                             liste[i].valeur);
        }
    }});
}

void DocumentSections::puces(const QList<Puce> &liste)
{
    for (const Puce &pu : liste) {
        m_excel << ExcelMaison::Rang{ExcelMaison::Texte, {ExcelMaison::Cellule{QStringLiteral("•  ") + pu.texte, pu.couleur, false}}};
        const qreal h = hauteurTexte(pu.texte, policeDoc(19), LARGEUR_UTILE - 40) + 12;
        m_elements.append({h, [pu, h](QPainter &p, qreal y) {
            p.setPen(Qt::NoPen);
            p.setBrush(pu.couleur.isValid() ? pu.couleur : dessin::TEAL_CLAIR);
            p.drawEllipse(QPointF(MARGE_DOC + 8, y + 17), 6, 6);
            p.setPen(dessin::TEXTE);
            p.setFont(policeDoc(19));
            Langue::drawText(p, QRectF(MARGE_DOC + 28, y + 4, LARGEUR_UTILE - 40, h), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                             pu.texte);
        }});
    }
}

void DocumentSections::texte(const QString &t, const QColor &couleur)
{
    m_excel << ExcelMaison::Rang{ExcelMaison::Texte, {ExcelMaison::Cellule{t, couleur, false}}};
    const qreal h = hauteurTexte(t, policeDoc(19), LARGEUR_UTILE) + 14;
    m_elements.append({h, [t, couleur, h](QPainter &p, qreal y) {
        p.setPen(couleur.isValid() ? couleur : QColor("#4B6461"));
        p.setFont(policeDoc(19));
        Langue::drawText(p, QRectF(MARGE_DOC, y + 4, LARGEUR_UTILE, h), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, t);
    }});
}

void DocumentSections::tableau(const QList<TableauImprimable::Colonne> &colonnesIn,
                               const QList<TableauImprimable::Ligne> &lignes, const QString &siVide)
{
    if (lignes.isEmpty()) {
        if (!siVide.isEmpty()) texte(siVide);
        return;
    }
    {
        ExcelMaison::Rang entete{ExcelMaison::Entete, {}};
        for (const auto &c : colonnesIn) entete.cellules << ExcelMaison::Cellule{c.titre, QColor(), true};
        m_excel << entete;
        for (const auto &l : lignes) m_excel << ExcelMaison::Rang{ExcelMaison::Ligne, TableauImprimable::versExcel(l)};
        m_colonnesExcel = qMax(m_colonnesExcel, int(colonnesIn.size()));
    }
    QList<TableauImprimable::Colonne> colonnes = colonnesIn;
    double total = 0;
    for (const auto &c : colonnes) total += c.part;
    QList<qreal> x;
    qreal cx = MARGE_DOC;
    for (auto &c : colonnes) {
        c.part /= total;
        x << cx;
        cx += LARGEUR_UTILE * c.part;
    }
    x << cx;
    const int groupe = m_groupe++;
    // ligne de titres (répétée en haut d'une nouvelle page)
    m_elements.append({46, [colonnes, x](QPainter &p, qreal y) {
        QPainterPath f;
        f.addRoundedRect(QRectF(MARGE_DOC, y, LARGEUR_UTILE, 46), 10, 10);
        p.fillPath(f, dessin::TEAL_CLAIR);
        p.setPen(Qt::white);
        for (int c = 0; c < colonnes.size(); ++c)
            texteAjuste(p, QRectF(x[c] + PAD, y, x[c + 1] - x[c] - 2 * PAD, 46),
                        (colonnes[c].centre ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignVCenter, colonnes[c].titre, 17, 11);
    }, groupe, true});
    for (int i = 0; i < lignes.size(); ++i) {
        const TableauImprimable::Ligne l = lignes[i];
        qreal h = 0;
        for (int c = 0; c < colonnes.size() && c < l.size(); ++c)
            h = qMax(h, hauteurTexte(l[c].texte, policeDoc(18, l[c].gras), x[c + 1] - x[c] - 2 * PAD));
        h = qMax<qreal>(44, h + 2 * PAD + 2);
        m_elements.append({h, [colonnes, x, l, h, i](QPainter &p, qreal y) {
            if (i % 2 == 1) p.fillRect(QRectF(MARGE_DOC, y, LARGEUR_UTILE, h), dessin::FOND);
            p.setPen(QPen(dessin::BORD, 1.5));
            p.drawLine(QPointF(MARGE_DOC, y + h), QPointF(MARGE_DOC + LARGEUR_UTILE, y + h));
            for (int c = 0; c < colonnes.size() && c < l.size(); ++c) {
                p.setFont(policeDoc(18, l[c].gras));
                p.setPen(l[c].couleur.isValid() ? l[c].couleur : dessin::TEXTE);
                Langue::drawText(p, QRectF(x[c] + PAD, y + PAD, x[c + 1] - x[c] - 2 * PAD, h - 2 * PAD),
                                 (colonnes[c].centre ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignTop
                                     | ExcelMaison::retourLigne(l[c].texte, p.font(), x[c + 1] - x[c] - 2 * PAD),
                                 l[c].texte);
            }
        }, groupe, false});
    }
    m_elements.append({18, [](QPainter &, qreal) {}});
}

void DocumentSections::fin()
{
    m_pages.clear();
    QList<int> page;
    qreal y = HAUT_DOC;
    int enteteGroupe = -1;   // indice de la ligne de titres du tableau en cours
    for (int i = 0; i < m_elements.size(); ++i) {
        const Element &e = m_elements[i];
        if (e.repete) enteteGroupe = i;
        else if (e.groupe < 0) enteteGroupe = -1;
        qreal h = e.hauteur;
        // un titre de section ou de tableau ne reste pas seul en bas de page
        const bool seul = (e.repete || (e.groupe < 0 && i + 1 < m_elements.size() && e.hauteur == 58));
        const qreal besoin = seul && i + 1 < m_elements.size() ? h + m_elements[i + 1].hauteur : h;
        if (!page.isEmpty() && y + besoin > BAS) {
            m_pages << page;
            page.clear();
            y = HAUT_DOC;
            if (!e.repete && e.groupe >= 0 && enteteGroupe >= 0) {   // tableau coupé : on reprend ses titres
                page << -(enteteGroupe + 1);
                y += m_elements[enteteGroupe].hauteur;
            }
        }
        page << i;
        y += h;
    }
    if (!page.isEmpty() || m_pages.isEmpty()) m_pages << page;
}

void DocumentSections::dessinerPage(QPainter &p, int page) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);

    QLinearGradient degrade(0, 0, LARGEUR, 0);
    degrade.setColorAt(0, dessin::TEAL);
    degrade.setColorAt(1, TEAL_CLAIR);
    p.fillRect(QRect(0, 0, LARGEUR, 220), degrade);
    p.fillRect(QRect(0, 220, LARGEUR, 8), dessin::ORANGE);
    QPixmap logo(":/icons/logo_blanc.png");
    if (!logo.isNull())
        p.drawPixmap(QRectF(56, 22, 226, 176), logo, QRectF(logo.rect()));
    p.setPen(Qt::white);
    texteAjuste(p, QRectF(320, 36, LARGEUR - 380, 70), Qt::AlignLeft | Qt::AlignVCenter, m_titre, 50, 26);
    p.setFont(policeDoc(22));
    Langue::drawText(p, QRectF(320, 110, LARGEUR - 380, 34), Qt::AlignLeft | Qt::AlignVCenter, m_sousTitre);
    p.setFont(policeDoc(19));
    p.setPen(QColor(255, 255, 255, 215));
    Langue::drawText(p, QRectF(320, 148, LARGEUR - 380, 30), Qt::AlignLeft | Qt::AlignVCenter, m_infos);

    qreal y = HAUT_DOC;
    for (int i : m_pages.value(page)) {
        const Element &e = m_elements[i < 0 ? -i - 1 : i];
        e.dessiner(p, y);
        y += e.hauteur;
    }

    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(MARGE_DOC, HAUTEUR - 80), QPointF(LARGEUR - MARGE_DOC, HAUTEUR - 80));
    p.setFont(policeDoc(18));
    p.setPen(dessin::GRIS);
    Langue::drawText(p, QRectF(MARGE_DOC, HAUTEUR - 74, 700, 50), Qt::AlignLeft | Qt::AlignVCenter,
                     "Dar el san3aa — Connecter • Produire • Réussir");
    Langue::drawText(p, QRectF(LARGEUR - MARGE_DOC - 300, HAUTEUR - 74, 300, 50), Qt::AlignRight | Qt::AlignVCenter,
                     QString("Page %1 / %2").arg(page + 1).arg(nombrePages()));
    p.restore();
}

QList<ExcelMaison::Feuille> DocumentSections::feuillesExcel() const
{
    ExcelMaison::Feuille f;
    f.nom = m_titre;
    for (int c = 0; c < m_colonnesExcel; ++c) f.largeurs << (c == 0 ? 22 : c == 1 ? 30 : 24);
    f.rangs << ExcelMaison::Rang{ExcelMaison::Titre, {{m_titre}}} << ExcelMaison::Rang{ExcelMaison::SousTitre, {{m_sousTitre}}}
            << ExcelMaison::Rang{ExcelMaison::SousTitre, {{m_infos}}};
    f.rangs << m_excel;
    return {f};
}
