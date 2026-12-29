// Gabarit commun des modules : voir gabarit.h
#include "gabarit.h"
#include "animations.h"
#include "cadre.h"
#include <QAbstractScrollArea>
#include <QApplication>
#include <QHash>
#include <QPainter>
#include <QScrollBar>
#include <QVBoxLayout>
#include <QSignalBlocker>
#include <QTimer>
#include <QFrame>

#include <QAbstractItemModel>
#include <QBoxLayout>
#include <QComboBox>
#include <QDateEdit>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QIcon>
#include <QLayout>
#include <QPushButton>
#include <QStyle>
#include <QWidget>
#include <QToolButton>
#include <QString>

namespace Gabarit {

namespace {
// Même feuille de style que les 4 listes de la page Produits
const char *STYLE_PILULE =
    "QComboBox{background:#FFFDF8;"
    "border:1px solid #EAE2D5;border-radius:18px;padding:0 34px 0 16px;color:#13878A;"
    "font-family:'DS Manrope';font-size:12px;font-weight:bold;}"
    "QComboBox:hover{border-color:#13878A;background:#FFFDF8;}"
    "QComboBox[actif=\"true\"]{background:#F3EDE3;border:1px solid #13878A;color:#13878A;}"
    "QComboBox::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:24px;height:24px;"
    "margin-right:6px;border:none;border-radius:12px;background:#F3EDE3;}"
    "QComboBox::down-arrow{image:url(:/icons/chevron_bas.png);width:10px;height:10px;}"
    "QComboBox QAbstractItemView{background:white;color:#16363A;border:1px solid #EAE2D5;border-radius:12px;"
    "padding:6px;outline:0;selection-background-color:#F3EDE3;selection-color:#13878A;font-size:12px;}"
    "QComboBox QAbstractItemView::item{min-height:30px;padding:0 10px;border-radius:8px;}";

QLayout *layoutDe(QWidget *w)
{
    // le layout qui contient directement w
    QWidget *p = w ? w->parentWidget() : nullptr;
    if (!p || !p->layout()) return nullptr;
    QList<QLayout *> aVoir{p->layout()};
    while (!aVoir.isEmpty()) {
        QLayout *l = aVoir.takeFirst();
        if (l->indexOf(w) >= 0) return l;
        for (int i = 0; i < l->count(); ++i)
            if (QLayout *sous = l->itemAt(i)->layout()) aVoir << sous;
    }
    return nullptr;
}
}

namespace {
// largeur de la pastille selon le plus long choix (recalculée quand la liste se remplit plus tard)
void ajusterLargeur(QComboBox *c)
{
    QFont f("DS Manrope");
    f.setBold(true);
    f.setPixelSize(12);
    const QFontMetrics fm(f);
    int large = 0;
    for (int i = 0; i < c->count(); ++i) {
        int l = fm.horizontalAdvance(c->itemText(i));
        if (!c->itemIcon(i).isNull()) l += c->iconSize().width() + 6;
        large = qMax(large, l);
    }
    c->setFixedSize(qBound(130, large + 96, 280), HAUTEUR_FILTRE);
}
}

void stylePilule(QComboBox *c)
{
    if (!c) return;
    c->setStyleSheet(STYLE_PILULE);
    c->setCursor(Qt::PointingHandCursor);
    ajusterLargeur(c);
    if (c->property("gabaritPilule").toBool()) return;   // déjà branchée
    c->setProperty("gabaritPilule", true);
    QAbstractItemModel *m = c->model();
    QObject::connect(m, &QAbstractItemModel::rowsInserted, c, [c] { ajusterLargeur(c); });
    QObject::connect(m, &QAbstractItemModel::rowsRemoved, c, [c] { ajusterLargeur(c); });
    QObject::connect(m, &QAbstractItemModel::modelReset, c, [c] { ajusterLargeur(c); });
    QObject::connect(m, &QAbstractItemModel::dataChanged, c, [c] { ajusterLargeur(c); });
    // une pastille qui filtre (autre chose que le 1er choix) se voit tout de suite
    QObject::connect(c, &QComboBox::currentIndexChanged, c, [c](int i) {
        const bool tri = c->itemText(0).startsWith("Tri") || c->itemText(0).startsWith("Nom");
        c->setProperty("actif", i > 0 && !tri);
        c->style()->unpolish(c);
        c->style()->polish(c);
    });
}

void stylePiluleDate(QDateEdit *d)
{
    if (!d) return;
    d->setStyleSheet(
        "QDateEdit{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:18px;padding:0 34px 0 16px;color:#13878A;"
        "font-family:'DS Manrope';font-size:12px;font-weight:bold;}"
        "QDateEdit:hover{border-color:#13878A;}"
        "QDateEdit::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:24px;height:24px;"
        "margin-right:6px;border:none;border-radius:12px;background:#F3EDE3;}"
        "QDateEdit::down-arrow{image:url(:/icons/chevron_bas.png);width:10px;height:10px;}");
    d->setCursor(Qt::PointingHandCursor);
    d->setFixedSize(190, HAUTEUR_FILTRE);
    d->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
}

void styleBoutonHaut(QPushButton *b, bool principal)
{
    if (!b) return;
    b->setIcon(QIcon());   // comme Produits : du texte seulement
    QString t = b->text().trimmed();
    if (principal && !t.contains('+')) t = "+  " + t;
    b->setText(t);
    b->setCursor(Qt::PointingHandCursor);
    b->setStyleSheet(principal
        ? "QPushButton{background:#13878A;color:#FFFDF8;border:none;border-radius:8px;font-family:'DS Manrope';"
          "font-size:14px;font-weight:bold;padding:0 22px;}QPushButton:hover{background:#0F6F74;}"
          "QPushButton:disabled{background:#5AA29B;}"
        : "QPushButton{background:#FFFDF8;color:#13878A;border:1px solid #DCD2C1;border-radius:8px;font-family:'DS Manrope';"
          "font-size:14px;font-weight:bold;padding:0 22px;}QPushButton:hover, QPushButton:checked{background:#F3EDE3;border-color:#DCD2C1;}"
          "QPushButton:pressed{background:#EAE2D5;}QPushButton:disabled{color:#5AA29B;}");
    QFont f = b->font();
    f.setBold(true);
    f.setPixelSize(14);
    const int l = QFontMetrics(f).horizontalAdvance(b->text()) + 48;
    b->setMinimumWidth(qMax(principal ? 200 : 140, l));
    b->setMaximumWidth(QWIDGETSIZE_MAX);
    b->setFixedHeight(HAUTEUR_BOUTON);
}

QWidget *barreActions(QWidget *parent, const QList<QPushButton *> &secondaires, QPushButton *principal)
{
    auto *barre = new QWidget(parent);
    barre->setObjectName("barreActionsModule");
    barre->setAttribute(Qt::WA_TranslucentBackground);
    auto *h = new QHBoxLayout(barre);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(12);
    for (QPushButton *b : secondaires) {
        if (!b) continue;
        styleBoutonHaut(b, false);
        b->setParent(barre);
        h->addWidget(b);
        b->show();
    }
    if (principal) {
        styleBoutonHaut(principal, true);
        principal->setParent(barre);
        h->addWidget(principal);
        principal->show();
    }
    barre->adjustSize();
    barre->setMinimumWidth(barre->sizeHint().width());   // les boutons ne se chevauchent jamais
    // les textes de l'en-tête (titre, phrase) cèdent la place aux boutons quand l'écran est étroit
    if (parent)
        for (QLabel *l : parent->findChildren<QLabel *>(QString(), Qt::FindDirectChildrenOnly)) {
            QSizePolicy sp = l->sizePolicy();
            sp.setHorizontalPolicy(QSizePolicy::Ignored);
            l->setSizePolicy(sp);
        }
    barre->show();
    barre->raise();
    return barre;
}

void placerBarre(QWidget *barre, int droite, int y)
{
    if (!barre) return;
    barre->setMinimumWidth(0);   // bouton caché ou texte changé : la barre reprend sa vraie taille
    if (barre->layout()) barre->layout()->activate();
    barre->adjustSize();
    const QSize s = barre->sizeHint();
    barre->setMinimumWidth(s.width());
    barre->setGeometry(droite - s.width(), y, s.width(), HAUTEUR_BOUTON);
    barre->raise();
}

QFrame *barreOnglets(const QList<QPushButton *> &onglets, QWidget *parent)
{
    auto *f = new QFrame(parent);
    f->setObjectName("ongletsModule");
    f->setStyleSheet(
        "QFrame#ongletsModule{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:12px;}"
        "QFrame#ongletsModule QPushButton{background:transparent;color:#13878A;border:none;border-radius:9px;"
        "padding:0 18px;min-height:30px;max-height:30px;font-family:'DS Manrope';font-size:12px;font-weight:700;}"
        "QFrame#ongletsModule QPushButton:checked{color:#FFFDF8;background:transparent;}"
        "QFrame#ongletsModule QPushButton:hover:!checked{background:#F3EDE3;}");
    f->setFixedHeight(HAUTEUR_ONGLETS);
    auto *l = new QHBoxLayout(f);
    l->setContentsMargins(4, 4, 4, 4);
    l->setSpacing(4);
    for (QPushButton *b : onglets) {
        b->setParent(f);
        b->setStyleSheet(QString());   // le style vient de la barre
        b->setMinimumSize(0, 0);
        b->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setCursor(Qt::PointingHandCursor);
        l->addWidget(b);
        QObject::connect(b, &QPushButton::toggled, b, [b](bool coche) { if (coche) PastilleOnglet::suivre(b); });
    }
    if (!onglets.isEmpty() && !onglets.first()->isChecked()) {
        const QSignalBlocker bloque(onglets.first());
        onglets.first()->setChecked(true);
    }
    if (!onglets.isEmpty()) QTimer::singleShot(0, onglets.first(), [onglets] {
        for (QPushButton *b : onglets) if (b->isChecked()) PastilleOnglet::suivre(b, false);
    });
    f->adjustSize();
    return f;
}

void choisirOnglet(QPushButton *onglet)
{
    if (!onglet) return;
    if (onglet->isChecked()) { PastilleOnglet::suivre(onglet); return; }
    onglet->setChecked(true);   // toggled -> la pastille glisse
}

void rangerFiltres(const QList<QWidget *> &filtres, int x, int y)
{
    for (QWidget *w : filtres) {
        if (!w || !w->isVisibleTo(w->parentWidget())) continue;
        w->setGeometry(x, y, w->width(), HAUTEUR_FILTRE);
        x += w->width() + 10;
    }
}

void finirRangee(QWidget *dernier)
{
    if (auto *l = qobject_cast<QBoxLayout *>(layoutDe(dernier)))
        l->addStretch(1);
}


QWidget *celluleActions(QHBoxLayout **layout)
{
    auto *w = new QWidget;
    w->setAttribute(Qt::WA_TranslucentBackground);
    w->setStyleSheet("QWidget{background:transparent;}");
    auto *lay = new QHBoxLayout(w);
    lay->setContentsMargins(6, 0, 6, 0);
    lay->setSpacing(4);
    lay->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    if (layout) *layout = lay;
    return w;
}

QToolButton *boutonAction(const QString &icone, const QString &aide)
{
    auto *b = new QToolButton;
    b->setProperty("class", "rowAct");
    b->setIcon(QIcon(icone));
    b->setIconSize(QSize(ICONE_ACTION, ICONE_ACTION));
    b->setFixedSize(TAILLE_ACTION, TAILLE_ACTION);
    b->setCursor(Qt::PointingHandCursor);
    b->setToolTip(aide);
    b->setStyleSheet("QToolButton{background:transparent;border:1px solid transparent;border-radius:8px;}"
                     "QToolButton:hover{background:#F3EDE3;border:1px solid #DCD2C1;}"
                     "QToolButton:pressed{background:#EAE2D5;}"
                     "QToolButton:disabled{background:transparent;border:1px solid transparent;}");
    return b;
}


// ---- cellules et badges des tableaux (mêmes tailles de texte partout) ----
void barreDefilement(QAbstractScrollArea *zone)
{
    QScrollBar *barre = zone->verticalScrollBar();
    barre->setProperty("_defilement", true);
    barre->setStyleSheet(Cadre::styleDefilement());
}

QString isoler(const QString &texte)
{
    if (!QApplication::isRightToLeft() || texte.isRightToLeft()) return texte;
    for (QChar c : texte)
        if (c.direction() == QChar::DirAL || c.direction() == QChar::DirR) return texte;
    return QChar(0x202A) + texte + QChar(0x202C);
}

QLabel *badge(const QString &texte)
{
    static const QHash<QString, QPair<QString, QString>> couleurs = {
        {"Actif", {"#E2EEE4", "#13878A"}},           {"Inactif", {"#EAE2D5", "#4B6461"}},
        {"Livrée", {"#E2EEE4", "#13878A"}},          {"En cours", {"#E4EFEA", "#13878A"}},
        {"Préparation", {"#FBEADB", "#B9561A"}},     {"À relancer", {"#FBEADB", "#B9561A"}},
        {"À encaisser", {"#F6E1DA", "#B4432F"}},     {"Plafond dépassé", {"#F6E1DA", "#B4432F"}},
        {"Payé", {"#E2EEE4", "#13878A"}},            {"En attente", {"#F6EACB", "#8A5D0F"}},
        {"À crédit", {"#F6EACB", "#8A5D0F"}},        {"Annulée", {"#F6E1DA", "#B4432F"}},
        {"Retardée", {"#F6E1DA", "#B4432F"}},        {"En fabrication", {"#F6EACB", "#8A5D0F"}}};
    const auto c = couleurs.value(texte, {"#E4EFEA", "#13878A"});
    auto *l = new QLabel("● " + texte);
    l->setAlignment(Qt::AlignCenter);
    l->setFixedHeight(22);
    l->setAttribute(Qt::WA_TransparentForMouseEvents);
    l->setStyleSheet(QString("background:%1;color:%2;border-radius:11px;padding:0 10px;font-size:11px;font-weight:bold;")
                         .arg(c.first, c.second));
    return l;
}

QLabel *aligner(QLabel *l)
{
    if (QApplication::isRightToLeft()) l->setAlignment(Qt::AlignRight | Qt::AlignAbsolute | Qt::AlignVCenter);
    return l;
}

QWidget *cellule(const QString &haut, const QString &bas, const QString &couleurHaut, bool gras)
{
    auto *w = new QWidget;
    w->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 8, 0);
    v->setSpacing(1);
    v->addStretch();
    auto *a = new TexteCoupe(haut);
    a->setStyleSheet(QString("background:transparent;font-size:12px;color:%1;%2")
                         .arg(couleurHaut.isEmpty() ? "#16363A" : couleurHaut, gras ? "font-weight:bold;" : ""));
    v->addWidget(aligner(a));
    if (!bas.isEmpty()) {
        auto *b = new TexteCoupe(bas);
        b->setStyleSheet("background:transparent;font-size:11px;color:#4B6461;");
        v->addWidget(aligner(b));
    }
    v->addStretch();
    return w;
}

TexteCoupe::TexteCoupe(const QString &texte, QWidget *parent) : QLabel(texte, parent)
{
    setTextFormat(Qt::PlainText);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
}

QSize TexteCoupe::minimumSizeHint() const { return QSize(10, QLabel::minimumSizeHint().height()); }

void TexteCoupe::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setPen(palette().color(foregroundRole()));
    const QString court = fontMetrics().elidedText(text(), Qt::ElideRight, contentsRect().width());
    if (toolTip().isEmpty() != (court == text())) setToolTip(court == text() ? QString() : text());
    p.drawText(contentsRect(), int(QStyle::visualAlignment(layoutDirection(), alignment())) | Qt::TextSingleLine, isoler(court));
}

// Icône ronde des cartes du haut : même dessin que la page Équipements
QPixmap iconeRonde(const QString &fond, const QPixmap &dessin, const QString &teinte)
{
    QPixmap pix(92, 92);
    pix.fill(Qt::transparent);
    QPixmap icone = dessin.scaled(42, 42, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QPainter pi(&icone);
    pi.setCompositionMode(QPainter::CompositionMode_SourceIn);
    pi.fillRect(icone.rect(), QColor(teinte));
    pi.end();
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(fond));
    p.drawEllipse(0, 0, 92, 92);
    p.drawPixmap((92 - icone.width()) / 2, (92 - icone.height()) / 2, icone);
    p.end();
    pix.setDevicePixelRatio(2.0);
    return pix;
}

}
