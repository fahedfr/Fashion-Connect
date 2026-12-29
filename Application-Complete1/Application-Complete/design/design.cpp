#include "design.h"
#include <QHeaderView>
#include "langue.h"
#include "designinterface.h"
#include <QApplication>
#include <QTimer>
#include <QEvent>
#include <QHash>
#include <QCoreApplication>
#include <QDir>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QtMath>
#include <cmath>
#include <QAbstractScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>
#include <QSignalBlocker>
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
#include <QTableWidget>
#include <QString>
#include <QDate>
#include <QStringList>
#include <QRegularExpression>
#include <private/qzipwriter_p.h>

namespace Design {

//  Polices
void chargerPolices()
{
    static bool fait = false;
    if (fait) return;
    fait = true;
    for (const char *f : {":/fonts/playfair_bold.ttf", ":/fonts/playfair_italic.ttf", ":/fonts/manrope_extrabold.ttf",
                          ":/fonts/dsmanrope_regular.ttf", ":/fonts/dsmanrope_semibold.ttf", ":/fonts/dsmanrope_bold.ttf",
                          ":/fonts/dsplayfair_regular.ttf", ":/fonts/dsplayfair_bold.ttf", ":/fonts/dsbaloo_bhaijaan.ttf"})
        QFontDatabase::addApplicationFont(f);
    // Police de la carte de visite (Childos Arabic, licence payante) : utilisée seulement si elle
    // est installée sous Windows ou posée dans un dossier fonts/ à côté du .exe.
    const QDir dossier(QCoreApplication::applicationDirPath() + "/fonts");
    for (const QString &fichier : dossier.entryList({"*hildos*.ttf", "*hildos*.otf"}, QDir::Files))
        QFontDatabase::addApplicationFont(dossier.filePath(fichier));
    for (const QString &famille : QFontDatabase::families())
        if (famille.contains("Childos", Qt::CaseInsensitive)) { ARABE = famille; break; }
}

QFont police(const QString &famille, double px, double espacement)
{
    QFont f(famille);
    f.setPixelSize(qMax(1, qRound(px)));
    f.setStyleStrategy(QFont::PreferAntialias);
    if (espacement != 100) f.setLetterSpacing(QFont::PercentageSpacing, espacement);
    return f;
}

//  Courbes
double borne(double v) { return qBound(0.0, v, 1.0); }
double phase(double t, double debut, double duree) { return duree <= 0 ? (t >= debut ? 1 : 0) : borne((t - debut) / duree); }
double sortieCubique(double x) { return 1 - qPow(1 - x, 3); }
double sortieQuartique(double x) { return 1 - qPow(1 - x, 4); }
double entreeSortie(double x) { return x < 0.5 ? 4 * x * x * x : 1 - qPow(-2 * x + 2, 3) / 2; }
double rebond(double x)
{
    const double c1 = 1.50158, c3 = c1 + 1;
    return 1 + c3 * qPow(x - 1, 3) + c1 * qPow(x - 1, 2);
}
QColor alpha(QColor c, double a)
{
    c.setAlphaF(borne(a) * c.alphaF());
    return c;
}

//  Icônes au trait : tracées dans une grille 24 x 24 puis mises à l'échelle
void icone(QPainter &p, const QString &nom, const QRectF &zone, const QColor &couleur, double epaisseur)
{
    p.save();
    p.translate(zone.topLeft());
    p.scale(zone.width() / 24.0, zone.height() / 24.0);
    p.setPen(QPen(couleur, epaisseur, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    QPainterPath c;
    auto ligne = [&](double x1, double y1, double x2, double y2) { c.moveTo(x1, y1); c.lineTo(x2, y2); };

    if (nom == "utilisateur") {
        c.addEllipse(QPointF(12, 8), 4, 4);
        c.moveTo(4, 21); c.cubicTo(4, 16.5, 7.6, 14, 12, 14); c.cubicTo(16.4, 14, 20, 16.5, 20, 21);
    } else if (nom == "utilisateurs") {
        c.addEllipse(QPointF(9, 8), 3.6, 3.6);
        c.moveTo(2.5, 20); c.cubicTo(2.5, 16, 5.5, 13.8, 9, 13.8); c.cubicTo(12.5, 13.8, 15.5, 16, 15.5, 20);
        c.moveTo(15.5, 4.6); c.cubicTo(17.5, 5, 18.6, 6.5, 18.6, 8); c.cubicTo(18.6, 9.5, 17.5, 11, 15.5, 11.4);
        c.moveTo(17.6, 14.2); c.cubicTo(19.8, 14.9, 21.5, 16.8, 21.5, 20);
    } else if (nom == "cadenas") {
        c.addRoundedRect(QRectF(5, 11, 14, 10), 2.5, 2.5);
        c.moveTo(8, 11); c.lineTo(8, 7.5); c.arcTo(QRectF(8, 3.5, 8, 8), 180, -180); c.lineTo(16, 11);
    } else if (nom == "oeil" || nom == "oeil-barre") {
        c.moveTo(2, 12);
        c.cubicTo(5, 6.5, 8.5, 5, 12, 5); c.cubicTo(15.5, 5, 19, 6.5, 22, 12);
        c.cubicTo(19, 17.5, 15.5, 19, 12, 19); c.cubicTo(8.5, 19, 5, 17.5, 2, 12);
        c.addEllipse(QPointF(12, 12), 3, 3);
        if (nom == "oeil-barre") ligne(3.5, 3.5, 20.5, 20.5);
    } else if (nom == "fleche") {
        ligne(5, 12, 19, 12); c.moveTo(13, 6); c.lineTo(19, 12); c.lineTo(13, 18);
    } else if (nom == "alerte") {
        c.addEllipse(QPointF(12, 12), 9, 9);
        ligne(12, 7.5, 12, 13); ligne(12, 16.5, 12, 16.6);
    } else if (nom == "flocon") {
        for (int k = 0; k < 4; ++k) {
            const double a = qDegreesToRadians(45.0 * k);
            ligne(12 - 9 * qCos(a), 12 - 9 * qSin(a), 12 + 9 * qCos(a), 12 + 9 * qSin(a));
        }
    } else if (nom == "camion") {
        c.addRoundedRect(QRectF(1.5, 6, 12.5, 10), 1.2, 1.2);
        c.moveTo(14, 9); c.lineTo(18, 9); c.lineTo(21.5, 12.5); c.lineTo(21.5, 16); c.lineTo(14, 16);
        c.addEllipse(QPointF(6, 18), 2, 2);
        c.addEllipse(QPointF(17.5, 18), 2, 2);
    } else if (nom == "cle") {
        ligne(4, 20, 12.2, 11.8);
        c.moveTo(12.2, 11.8);
        c.arcTo(QRectF(11, 2.6, 10, 10), 225, 290);
        c.moveTo(18.5, 3.3); c.lineTo(15.6, 6.2); c.lineTo(17.8, 8.4); c.lineTo(20.7, 5.5);
    } else if (nom == "ciseaux") {
        c.addEllipse(QPointF(6, 6), 3, 3);
        c.addEllipse(QPointF(6, 18), 3, 3);
        ligne(20, 4, 8.1, 15.9); ligne(14.5, 14.5, 20, 20); ligne(8.1, 8.1, 12, 12);
    } else if (nom == "tshirt") {
        c.moveTo(8, 3); c.lineTo(3.5, 5.2); c.lineTo(2, 9.5); c.lineTo(5.5, 10.8); c.lineTo(5.5, 21);
        c.lineTo(18.5, 21); c.lineTo(18.5, 10.8); c.lineTo(22, 9.5); c.lineTo(20.5, 5.2); c.lineTo(16, 3);
        c.cubicTo(15.4, 4.6, 13.9, 5.6, 12, 5.6); c.cubicTo(10.1, 5.6, 8.6, 4.6, 8, 3);
    } else if (nom == "panier") {
        c.moveTo(2, 3); c.lineTo(5, 3); c.lineTo(7.6, 15.2); c.lineTo(18.8, 15.2); c.lineTo(21, 7); c.lineTo(6, 7);
        c.addEllipse(QPointF(9, 20), 1.4, 1.4);
        c.addEllipse(QPointF(18, 20), 1.4, 1.4);
    } else if (nom == "boite") {
        c.moveTo(21, 7.5); c.lineTo(12, 3); c.lineTo(3, 7.5); c.lineTo(3, 16.5); c.lineTo(12, 21); c.lineTo(21, 16.5);
        c.closeSubpath();
        c.moveTo(3, 7.5); c.lineTo(12, 12); c.lineTo(21, 7.5);
        ligne(12, 12, 12, 21);
    } else if (nom == "magasin") {
        c.moveTo(3, 9); c.lineTo(5, 4); c.lineTo(19, 4); c.lineTo(21, 9); c.closeSubpath();
        c.moveTo(4.5, 9); c.lineTo(4.5, 20); c.lineTo(19.5, 20); c.lineTo(19.5, 9);
        c.moveTo(10, 20); c.lineTo(10, 14); c.lineTo(14, 14); c.lineTo(14, 20);
    } else if (nom == "tendance") {
        c.moveTo(3, 17); c.lineTo(9, 11); c.lineTo(13, 15); c.lineTo(21, 7);
        c.moveTo(14, 7); c.lineTo(21, 7); c.lineTo(21, 14);
    } else if (nom == "horloge") {
        c.addEllipse(QPointF(12, 12), 9, 9);
        c.moveTo(12, 7); c.lineTo(12, 12); c.lineTo(15.5, 14);
    } else if (nom == "check") {
        c.moveTo(5, 12.5); c.lineTo(9.5, 17); c.lineTo(19, 7);
    } else if (nom == "plus") {
        ligne(12, 5, 12, 19); ligne(5, 12, 19, 12);
    } else if (nom == "telecharger") {
        ligne(12, 4, 12, 15); c.moveTo(7, 10); c.lineTo(12, 15); c.lineTo(17, 10); ligne(5, 20, 19, 20);
    } else if (nom == "taches") {                // feuille à cocher
        c.addRoundedRect(QRectF(4.5, 4.5, 15, 17), 2.5, 2.5);
        c.moveTo(9, 4.5); c.lineTo(9, 2.8); c.lineTo(15, 2.8); c.lineTo(15, 4.5);
        c.moveTo(8, 13.2); c.lineTo(11, 16.2); c.lineTo(16.2, 10.4);
    } else if (nom == "calendrier") {
        c.addRoundedRect(QRectF(3, 5, 18, 16), 2.5, 2.5);
        ligne(3, 10, 21, 10); ligne(8, 3, 8, 7); ligne(16, 3, 16, 7);
    } else if (nom == "pouls") {
        c.moveTo(2.5, 12); c.lineTo(7, 12); c.lineTo(10, 5); c.lineTo(14, 19); c.lineTo(17, 12); c.lineTo(21.5, 12);
    } else if (nom == "etoile") {
        for (int k = 0; k < 10; ++k) {
            const double r = (k % 2) ? 4.2 : 9.5, a = qDegreesToRadians(-90.0 + 36.0 * k);
            const QPointF pt(12 + r * qCos(a), 12.6 + r * qSin(a));
            if (k == 0) c.moveTo(pt); else c.lineTo(pt);
        }
        c.closeSubpath();
    } else if (nom == "maison") {
        c.moveTo(3, 11); c.lineTo(12, 3.5); c.lineTo(21, 11);
        c.moveTo(5.5, 9.5); c.lineTo(5.5, 20.5); c.lineTo(18.5, 20.5); c.lineTo(18.5, 9.5);
        c.moveTo(10, 20.5); c.lineTo(10, 14.5); c.lineTo(14, 14.5); c.lineTo(14, 20.5);
    }
    p.drawPath(c);
    p.restore();
}

QIcon iconeQt(const QString &nom, const QColor &couleur, double epaisseur)
{
    QPixmap pix(96, 96);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    icone(p, nom, QRectF(0, 0, 96, 96), couleur, epaisseur);
    p.end();
    return QIcon(pix);
}

//  Ombre douce (plusieurs rectangles arrondis très transparents)
void ombre(QPainter &p, const QRectF &r, double rayon, double s, double force)
{
    p.save();
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 7; ++i) {
        const double e = (i + 1) * 3.0 * s;
        p.setBrush(QColor(0, 30, 34, int(9 * force)));
        p.drawRoundedRect(r.adjusted(-e * 0.6, 12 * s - e * 0.2, e * 0.6, 12 * s + e), rayon + e, rayon + e);
    }
    p.restore();
}

}   // namespace Design

//  Motif de fleurs (fond du logo / carte de visite) : fleurs à 8 pétales, emboîtées, en quinconce
namespace Design {
void fleur(QPainterPath &chemin, const QPointF &c, double R)
{
    // 8 pointes, côtés légèrement creusés (courbe vers le centre)
    const double creux = 0.70;
    for (int k = 0; k < 8; ++k) {
        const double a0 = M_PI / 4 * k, a1 = a0 + M_PI / 4, am = (a0 + a1) / 2;
        const QPointF p0 = c + QPointF(R * qCos(a0), R * qSin(a0));
        const QPointF p1 = c + QPointF(R * qCos(a1), R * qSin(a1));
        const QPointF ctrl = c + QPointF(R * creux * qCos(am), R * creux * qSin(am));
        if (k == 0) chemin.moveTo(p0);
        chemin.quadTo(ctrl, p1);
    }
    chemin.closeSubpath();
}

void fleurEmboitee(QPainterPath &chemin, const QPointF &c, double R)
{
    fleur(chemin, c, R);
    fleur(chemin, c, R * 0.62);
    fleur(chemin, c, R * 0.26);
}

void etoile(QPainter &p, const QPointF &centre, double rayon, const QColor &couleur, double epaisseur)
{
    // (nom gardé pour ne rien casser) : petite fleur à 8 pétales
    QPainterPath chemin;
    fleur(chemin, centre, rayon);
    fleur(chemin, centre, rayon * 0.42);
    p.save();
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(couleur, epaisseur, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(chemin);
    p.restore();
}

void motifEtoiles(QPainter &p, const QRectF &zone, const QColor &couleur, double pas, double epaisseur,
                  const QPointF &decalage)
{
    if (pas < 8) return;
    // rapidité : une seule tuile (une étoile + deux losanges) dessinée une fois, puis répétée
    const int n = qRound(pas);
    const double dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
    static QHash<QString, QPixmap> cache;
    const QString cle = QStringLiteral("%1/%2/%3/%4").arg(couleur.rgba()).arg(n).arg(epaisseur).arg(dpr);
    QPixmap tuile = cache.value(cle);
    if (tuile.isNull()) {
        if (cache.size() > 64) cache.clear();
        tuile = QPixmap(qCeil(n * dpr), qCeil(n * dpr));
        tuile.setDevicePixelRatio(dpr);
        tuile.fill(Qt::transparent);
        QPainter t(&tuile);
        t.setRenderHint(QPainter::Antialiasing);
        QPainterPath chemin;
        for (int j = -1; j <= 1; ++j)
            for (int i = -1; i <= 1; ++i) {
                fleurEmboitee(chemin, QPointF(i * n, j * n), n * 0.37);
                fleurEmboitee(chemin, QPointF(i * n + n / 2.0, j * n + n / 2.0), n * 0.37);
            }
        t.setBrush(Qt::NoBrush);
        t.setPen(QPen(couleur, epaisseur));
        t.drawPath(chemin);
        t.end();
        cache.insert(cle, tuile);
    }
    double ox = std::fmod(-decalage.x(), double(n)), oy = std::fmod(-decalage.y(), double(n));
    if (ox < 0) ox += n;
    if (oy < 0) oy += n;
    p.drawTiledPixmap(zone, tuile, QPointF(ox, oy));
}
}   // namespace Design

namespace {
void appliquerPolicesTableaux()
{
    for (const char *c : {"QAbstractItemView", "QHeaderView", "QMenu", "QTipLabel", "QToolButton", "QMenuBar"}) {
        QFont f = QApplication::font(c);
        if (f.families() == QStringList{"DS Manrope"}) continue;
        f.setFamilies({"DS Manrope"});
        QApplication::setFont(f, c);
    }
}

class SuiviTheme : public QObject
{
public:
    using QObject::QObject;
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::ThemeChange && !m_prevu) {
            m_prevu = true;
            QTimer::singleShot(0, this, [this] { m_prevu = false; appliquerPolicesTableaux(); });
        }
        return QObject::eventFilter(o, e);
    }
private:
    bool m_prevu = false;
};
}

void Design::policesTableaux(QApplication &app)
{
    appliquerPolicesTableaux();
    app.installEventFilter(new SuiviTheme(&app));
    QTimer::singleShot(0, &app, [] { appliquerPolicesTableaux(); });
}

// Gabarit commun des modules : voir gabarit.h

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

QWidget *titrePanneau(const QString &texte, const QString &icone, const QList<QWidget *> &aDroite)
{
    auto *w = new QWidget;
    w->setFixedHeight(30);
    w->setAttribute(Qt::WA_TranslucentBackground);
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(4, 0, 0, 0);
    h->setSpacing(8);
    auto *image = new QLabel;
    image->setPixmap(Design::iconeQt(icone, Design::PETROLE).pixmap(18, 18));
    image->setStyleSheet("background:transparent;border:none;");
    auto *titre = new QLabel(texte);
    titre->setStyleSheet("color:#13878A;font-family:'DS Manrope';font-size:14px;font-weight:bold;background:transparent;border:none;");
    h->addWidget(image);
    h->addWidget(titre);
    h->addStretch(1);
    for (QWidget *d : aDroite) h->addWidget(d);
    return w;
}

void styleTableau(QTableWidget *t)
{
    if (!t) return;
    t->verticalHeader()->setDefaultSectionSize(H_LIGNE);
    t->horizontalHeader()->setFixedHeight(H_ENTETE);
    t->horizontalHeader()->setHighlightSections(false);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->setShowGrid(false);
    t->setStyleSheet(t->styleSheet()
                     + "QTableWidget{background:transparent;border:none;color:#16363A;font-size:12px;outline:0;}"
                       "QTableWidget::item{padding-left:8px;border:none;border-bottom:1px solid #EAE2D5;}"
                       "QHeaderView{background:transparent;}"
                       "QHeaderView::section{background:#F3EDE3;color:#16363A;border:none;padding:0 8px;"
                       "font-family:'DS Manrope';font-size:12px;font-weight:bold;}");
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
    barre->setLayoutDirection(Qt::LeftToRight);   // page placée à la main : pas retournée en arabe, ses boutons non plus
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

// PDF « maison » : voir pdfmaison.h

namespace PdfMaison {

QString entete(const QString &titre, const QString &infos, const QString &sousTitre)
{
    const QString st = sousTitre.isEmpty() ? QString("Dar el san3aa  ·  Atelier de confection") : sousTitre;
    return QString(
        "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"14\" bgcolor=\"#13878A\"><tr>"
        "<td width=\"130\" valign=\"middle\"><img src=\":/icons/logo_blanc.png\" width=\"112\"></td>"
        "<td valign=\"middle\">"
        "<font color=\"#FFFFFF\" size=\"6\"><b>%1</b></font><br>"
        "<font color=\"#FFFFFF\" size=\"3\">%2</font><br>"
        "<font color=\"#D8ECE8\" size=\"2\">%3</font></td></tr></table>"
        "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr><td bgcolor=\"#E2712B\" style=\"font-size:4px;\">&nbsp;</td></tr></table>"
        "<p></p>")
        .arg(titre.toHtmlEscaped(), st.toHtmlEscaped(), infos.toHtmlEscaped());
}

QString debutTableau(const QStringList &colonnes)
{
    QString h = "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"6\"><tr bgcolor=\"#13878A\">";
    for (const QString &c : colonnes)
        h += "<th align=\"left\"><font color=\"#FFFFFF\">" + c.toHtmlEscaped() + "</font></th>";
    return h + "</tr>";
}

QString fondLigne(int ligne) { return ligne % 2 ? "#F7F4EE" : "#FFFFFF"; }

QString pied()
{
    return QString("<p></p><table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr><td bgcolor=\"#EAE2D5\" style=\"font-size:1px;\">&nbsp;</td></tr></table>"
                   "<p><font color=\"#4B6461\" size=\"2\">Dar el san3aa  ·  %2  ·  édité le %1</font></p>")
        .arg(QDate::currentDate().toString("dd/MM/yyyy"), QString::fromUtf8("الصنعة عليك، والباقي علينا"));
}

}

namespace ExcelMaison {

namespace {
const QColor TEAL("#13878A"), NUIT("#0F6F74"), TEXTE("#16363A"), GRIS("#4B6461"), CREME("#FAF6EF"), LIN("#F3EDE3"),
    TRAIT("#DCD2C1");

QString xml(const QString &s)
{
    QString t = s.toHtmlEscaped();
    t.remove(QRegularExpression("[\\x00-\\x08\\x0B\\x0C\\x0E-\\x1F]"));
    return t;
}
QString argb(const QColor &c) { return QString("FF%1").arg(c.name().mid(1).toUpper()); }
QString colonne(int c)
{
    QString s;
    ++c;
    while (c > 0) { const int r = (c - 1) % 26; s.prepend(QChar('A' + r)); c = (c - 1) / 26; }
    return s;
}
bool estNombre(const QString &t, double *v)
{
    static const QRegularExpression re("^-?\\d{1,15}([.,]\\d+)?$");
    if (!re.match(t.trimmed()).hasMatch()) return false;
    QString s = t.trimmed();
    s.replace(',', '.');
    bool ok = false;
    *v = s.toDouble(&ok);
    return ok;
}

// styles : une police par (couleur, gras, taille, italique), un fond par genre
struct Styles {
    QStringList polices, xfs;
    QHash<QString, int> indexPolice, indexXf;
    int police(const QColor &c, bool gras, int taille, bool italique)
    {
        const QString cle = QString("%1|%2|%3|%4").arg(c.name()).arg(gras).arg(taille).arg(italique);
        if (!indexPolice.contains(cle)) {
            indexPolice.insert(cle, polices.size());
            polices << QString("<font>%1%2<sz val=\"%3\"/><color rgb=\"%4\"/><name val=\"Calibri\"/></font>")
                           .arg(gras ? "<b/>" : "", italique ? "<i/>" : "").arg(taille).arg(argb(c));
        }
        return indexPolice.value(cle);
    }
    // fond : 0 aucun, 2 pétrole, 3 crème, 4 lin ; bordure : 0 aucune, 1 fine
    int xf(int police, int fond, int bordure, bool retour, bool centre)
    {
        const QString cle = QString("%1|%2|%3|%4|%5").arg(police).arg(fond).arg(bordure).arg(retour).arg(centre);
        if (!indexXf.contains(cle)) {
            indexXf.insert(cle, xfs.size());
            xfs << QString("<xf numFmtId=\"0\" fontId=\"%1\" fillId=\"%2\" borderId=\"%3\" xfId=\"0\" applyFont=\"1\" "
                           "applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"center\"%4%5/></xf>")
                       .arg(police).arg(fond).arg(bordure)
                       .arg(retour ? " wrapText=\"1\"" : "", centre ? " horizontal=\"center\"" : "");
        }
        return indexXf.value(cle);
    }
};

int styleCellule(Styles &s, Genre g, const Cellule &c, int numeroLigne)
{
    switch (g) {
    case Titre: return s.xf(s.police(TEAL, true, 18, false), 0, 0, false, false);
    case SousTitre: return s.xf(s.police(GRIS, false, 11, true), 0, 0, false, false);
    case Section: return s.xf(s.police(TEAL, true, 13, false), 0, 0, false, false);
    case Entete: return s.xf(s.police(Qt::white, true, 11, false), 2, 1, true, false);
    case Texte: return s.xf(s.police(c.couleur.isValid() ? c.couleur : GRIS, c.gras, 11, false), 0, 0, true, false);
    case Vide: return 0;
    case Ligne:
    default:
        return s.xf(s.police(c.couleur.isValid() ? c.couleur : TEXTE, c.gras, 11, false), numeroLigne % 2 ? 3 : 0, 1,
                    true, false);
    }
}

QByteArray feuilleXml(const Feuille &f, Styles &s)
{
    const int nc = qMax(1, f.colonnes());
    QString x = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
                "<sheetViews><sheetView workbookViewId=\"0\" showGridLines=\"0\"/></sheetViews>"
                "<sheetFormatPr defaultRowHeight=\"18\"/><cols>";
    for (int c = 0; c < nc; ++c)
        x += QString("<col min=\"%1\" max=\"%1\" width=\"%2\" customWidth=\"1\"/>").arg(c + 1).arg(qMax(6.0, f.largeurs.value(c, 16)));
    x += "</cols><sheetData>";
    QStringList fusions;
    int numeroLigne = 0;
    for (int r = 0; r < f.rangs.size(); ++r) {
        const Rang &rang = f.rangs[r];
        const int ligne = r + 1;
        int lignesTexte = 1;
        for (const Cellule &c : rang.cellules) lignesTexte = qMax(lignesTexte, int(c.texte.count('\n')) + 1);
        const double h = rang.genre == Titre ? 30 : rang.genre == Section ? 24 : rang.genre == Entete ? 22 : 18 * lignesTexte + 4;
        x += QString("<row r=\"%1\" ht=\"%2\" customHeight=\"1\">").arg(ligne).arg(h);
        if (rang.genre == Ligne) ++numeroLigne;
        const bool fusion = rang.genre == Titre || rang.genre == SousTitre || rang.genre == Section || rang.genre == Texte;
        const int n = fusion ? nc : rang.cellules.size();
        for (int c = 0; c < n; ++c) {
            const Cellule cel = rang.cellules.value(c);
            const int st = styleCellule(s, rang.genre, cel, numeroLigne);
            const QString ref = colonne(c) + QString::number(ligne);
            double v = 0;
            if (cel.texte.isEmpty())
                x += QString("<c r=\"%1\" s=\"%2\"/>").arg(ref).arg(st);
            else if (rang.genre == Ligne && estNombre(cel.texte, &v))
                x += QString("<c r=\"%1\" s=\"%2\"><v>%3</v></c>").arg(ref).arg(st).arg(QString::number(v, 'g', 15));
            else
                x += QString("<c r=\"%1\" s=\"%2\" t=\"inlineStr\"><is><t xml:space=\"preserve\">%3</t></is></c>")
                         .arg(ref).arg(st).arg(xml(cel.texte));
        }
        x += "</row>";
        if (fusion && nc > 1)
            fusions << QString("A%1:%2%3").arg(ligne).arg(colonne(nc - 1)).arg(ligne);
    }
    x += "</sheetData>";
    if (!fusions.isEmpty()) {
        x += QString("<mergeCells count=\"%1\">").arg(fusions.size());
        for (const QString &m : fusions) x += "<mergeCell ref=\"" + m + "\"/>";
        x += "</mergeCells>";
    }
    x += "<pageMargins left=\"0.5\" right=\"0.5\" top=\"0.6\" bottom=\"0.6\" header=\"0.3\" footer=\"0.3\"/>"
         "<pageSetup paperSize=\"9\" orientation=\"landscape\" fitToWidth=\"1\" fitToHeight=\"0\"/></worksheet>";
    return x.toUtf8();
}
} // namespace

int Feuille::colonnes() const
{
    int n = largeurs.size();
    for (const Rang &r : rangs)
        if (r.genre == Ligne || r.genre == Entete) n = qMax(n, int(r.cellules.size()));
    return n;
}

bool ecrire(const QString &chemin, const QList<Feuille> &feuilles, QString *erreur)
{
    Styles s;
    s.police(TEXTE, false, 11, false);   // police 0
    s.xfs << "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>";
    QList<QByteArray> contenus;
    for (const Feuille &f : feuilles) contenus << feuilleXml(f, s);

    const QString styles = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        + QString("<fonts count=\"%1\">%2</fonts>").arg(s.polices.size()).arg(s.polices.join(""))
        + "<fills count=\"5\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
          "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"" + argb(TEAL) + "\"/><bgColor indexed=\"64\"/></patternFill></fill>"
          "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"" + argb(CREME) + "\"/><bgColor indexed=\"64\"/></patternFill></fill>"
          "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"" + argb(LIN) + "\"/><bgColor indexed=\"64\"/></patternFill></fill></fills>"
          "<borders count=\"2\"><border><left/><right/><top/><bottom/><diagonal/></border>"
          "<border><left style=\"thin\"><color rgb=\"" + argb(TRAIT) + "\"/></left><right style=\"thin\"><color rgb=\"" + argb(TRAIT)
        + "\"/></right><top style=\"thin\"><color rgb=\"" + argb(TRAIT) + "\"/></top><bottom style=\"thin\"><color rgb=\""
        + argb(TRAIT) + "\"/></bottom><diagonal/></border></borders>"
          "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        + QString("<cellXfs count=\"%1\">%2</cellXfs>").arg(s.xfs.size()).arg(s.xfs.join(""))
        + "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles></styleSheet>";

    QString types = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                    "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                    "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                    "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
                    "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>";
    QString classeur = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                       "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                       "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><sheets>";
    QString liens = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
    QStringList noms;
    for (int i = 1; i <= feuilles.size(); ++i) {
        QString nom = feuilles[i - 1].nom;
        nom.remove(QRegularExpression("[\\[\\]\\*\\?/\\\\:]"));
        nom = nom.left(31).trimmed();
        if (nom.isEmpty() || noms.contains(nom)) nom = QString("Feuille %1").arg(i);
        noms << nom;
        types += QString("<Override PartName=\"/xl/worksheets/sheet%1.xml\" ContentType=\"application/"
                         "vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>").arg(i);
        classeur += QString("<sheet name=\"%1\" sheetId=\"%2\" r:id=\"rId%2\"/>").arg(xml(nom)).arg(i);
        liens += QString("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/"
                         "relationships/worksheet\" Target=\"worksheets/sheet%1.xml\"/>").arg(i);
    }
    types += "</Types>";
    classeur += "</sheets></workbook>";
    liens += QString("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/"
                     "relationships/styles\" Target=\"styles.xml\"/></Relationships>").arg(feuilles.size() + 1);

    QZipWriter zip(chemin);
    if (zip.status() != QZipWriter::NoError) {
        if (erreur) *erreur = Langue::tr("Impossible de créer le fichier (est-il ouvert dans Excel ?).");
        return false;
    }
    zip.setCompressionPolicy(QZipWriter::AutoCompress);
    zip.addFile("[Content_Types].xml", types.toUtf8());
    zip.addFile("_rels/.rels", QByteArray(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
        "officeDocument\" Target=\"xl/workbook.xml\"/></Relationships>"));
    zip.addFile("xl/workbook.xml", classeur.toUtf8());
    zip.addFile("xl/_rels/workbook.xml.rels", liens.toUtf8());
    zip.addFile("xl/styles.xml", styles.toUtf8());
    for (int i = 0; i < contenus.size(); ++i)
        zip.addFile(QString("xl/worksheets/sheet%1.xml").arg(i + 1), contenus[i]);
    zip.close();
    if (zip.status() != QZipWriter::NoError) {
        if (erreur) *erreur = Langue::tr("Erreur pendant l'écriture du fichier.");
        return false;
    }
    return true;
}

int retourLigne(const QString &texte, const QFont &police, double largeur)
{
    static const QRegularExpression blancs("\\s+");
    const QFontMetricsF fm(police);
    for (const QString &mot : texte.split(blancs))
        if (mot.size() > 14 && fm.horizontalAdvance(mot) > largeur) return Qt::TextWrapAnywhere;
    return Qt::TextWordWrap;
}

QImage apercu(const QList<Feuille> &feuilles, int indexFeuille, int largeurPx, double dpr)
{
    const Feuille f = feuilles.value(indexFeuille);
    const int nc = qMax(1, f.colonnes());
    const qreal largeurNum = 40, hauteurLettres = 24, hauteurOnglets = 34;
    // colonnes : largeur Excel (caractères) mise à l'échelle de la place disponible
    double total = 0;
    for (int c = 0; c < nc; ++c) total += qMax(6.0, f.largeurs.value(c, 16));
    const qreal echelle = (largeurPx - largeurNum - 2) / total;
    QList<qreal> x{largeurNum};
    for (int c = 0; c < nc; ++c) x << x.last() + qMax(6.0, f.largeurs.value(c, 16)) * echelle;

    QFont police("DS Manrope");
    police.setPixelSize(12);
    QFont policeGras = police;
    policeGras.setBold(true);
    QList<qreal> h;
    for (const Rang &r : f.rangs) {
        qreal hr = 24;
        if (r.genre == Titre) hr = 40;
        else if (r.genre == Section) hr = 32;
        else if (r.genre == Entete) hr = 30;
        else if (r.genre == SousTitre) hr = 24;
        else if (r.genre == Texte) {
            hr = QFontMetricsF(police).boundingRect(QRectF(0, 0, x.last() - largeurNum - 12, 2000), Qt::TextWordWrap,
                                                    r.cellules.value(0).texte).height() + 10;
        } else if (r.genre == Ligne) {
            for (int c = 0; c < r.cellules.size() && c < nc; ++c) {
                const QFont &fo = r.cellules[c].gras ? policeGras : police;
                const qreal w = x[c + 1] - x[c] - 12;
                hr = qMax(hr, QFontMetricsF(fo).boundingRect(QRectF(0, 0, w, 2000), retourLigne(r.cellules[c].texte, fo, w),
                                              r.cellules[c].texte).height() + 10);
            }
        }
        h << hr;
    }
    qreal hauteurDonnees = 0;
    for (qreal v : h) hauteurDonnees += v;
    const int lignesVides = 6;
    const qreal hauteur = hauteurLettres + hauteurDonnees + lignesVides * 24 + hauteurOnglets;

    QImage img(QSize(largeurPx, int(hauteur)) * dpr, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    // lettres des colonnes et numéros des lignes (comme dans Excel)
    p.fillRect(QRectF(0, 0, largeurPx, hauteurLettres), LIN);
    p.fillRect(QRectF(0, 0, largeurNum, hauteur - hauteurOnglets), LIN);
    p.setFont(police);
    p.setPen(GRIS);
    for (int c = 0; c < nc; ++c) {
        p.drawText(QRectF(x[c], 0, x[c + 1] - x[c], hauteurLettres), Qt::AlignCenter, colonne(c));
        p.setPen(TRAIT);
        p.drawLine(QPointF(x[c + 1], 0), QPointF(x[c + 1], hauteurLettres));
        p.setPen(GRIS);
    }
    qreal y = hauteurLettres;
    int numeroLigne = 0;
    for (int r = 0; r < f.rangs.size() + lignesVides; ++r) {
        const qreal hr = r < h.size() ? h[r] : 24;
        p.setPen(GRIS);
        p.setFont(police);
        p.drawText(QRectF(0, y, largeurNum, hr), Qt::AlignCenter, QString::number(r + 1));
        p.setPen(QColor("#EFE8DC"));
        p.drawLine(QPointF(largeurNum, y + hr), QPointF(x.last(), y + hr));
        for (int c = 1; c <= nc; ++c) p.drawLine(QPointF(x[c], y), QPointF(x[c], y + hr));
        if (r < f.rangs.size()) {
            const Rang &rang = f.rangs[r];
            const QRectF ligne(largeurNum, y, x.last() - largeurNum, hr);
            switch (rang.genre) {
            case Titre:
            case SousTitre:
            case Section:
            case Texte: {
                QFont fo = police;
                fo.setPixelSize(rang.genre == Titre ? 20 : rang.genre == Section ? 15 : 12);
                fo.setBold(rang.genre == Titre || rang.genre == Section);
                fo.setItalic(rang.genre == SousTitre);
                p.fillRect(ligne.adjusted(1, 1, 0, 0), Qt::white);
                p.setFont(fo);
                p.setPen(rang.genre == SousTitre || rang.genre == Texte ? GRIS : TEAL);
                Langue::drawText(p, ligne.adjusted(6, 0, -6, 0), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                                 rang.cellules.value(0).texte);
                break;
            }
            case Entete:
                for (int c = 0; c < nc; ++c) {
                    const QRectF cel(x[c], y, x[c + 1] - x[c], hr);
                    p.fillRect(cel, TEAL);
                    p.setPen(QColor(255, 255, 255, 90));
                    p.drawLine(cel.topRight(), cel.bottomRight());
                    p.setFont(policeGras);
                    p.setPen(Qt::white);
                    Langue::drawText(p, cel.adjusted(6, 0, -6, 0), Qt::AlignLeft | Qt::AlignVCenter,
                                     QFontMetricsF(policeGras).elidedText(rang.cellules.value(c).texte, Qt::ElideRight, cel.width() - 12));
                }
                break;
            case Ligne:
                ++numeroLigne;
                for (int c = 0; c < nc; ++c) {
                    const QRectF cel(x[c], y, x[c + 1] - x[c], hr);
                    p.fillRect(cel.adjusted(0.5, 0.5, 0, 0), numeroLigne % 2 ? CREME : QColor(Qt::white));
                    p.setPen(TRAIT);
                    p.drawRect(cel);
                    const Cellule cl = rang.cellules.value(c);
                    double v;
                    p.setFont(cl.gras ? policeGras : police);
                    p.setPen(cl.couleur.isValid() ? cl.couleur : TEXTE);
                    Langue::drawText(p, cel.adjusted(6, 5, -6, -5),
                                     (estNombre(cl.texte, &v) ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignTop
                                         | retourLigne(cl.texte, p.font(), cel.width() - 12),
                                     cl.texte);
                }
                break;
            case Vide:
                break;
            }
        }
        y += hr;
    }
    // cadre sélectionné en A1 (comme à l'ouverture d'Excel)
    p.setPen(QPen(QColor("#1F7A4C"), 2));
    p.setBrush(Qt::NoBrush);
    p.drawRect(QRectF(x[0], hauteurLettres, x[1] - x[0], h.value(0, 24)));

    // onglets
    const qreal yo = hauteur - hauteurOnglets;
    p.fillRect(QRectF(0, yo, largeurPx, hauteurOnglets), LIN);
    p.setPen(TRAIT);
    p.drawLine(QPointF(0, yo), QPointF(largeurPx, yo));
    qreal xo = 16;
    for (int i = 0; i < feuilles.size(); ++i) {
        const QString nom = feuilles[i].nom.left(31);
        const qreal l = QFontMetricsF(policeGras).horizontalAdvance(nom) + 28;
        const QRectF onglet(xo, yo, l, hauteurOnglets - 6);
        if (i == indexFeuille) {
            QPainterPath chemin;
            chemin.addRoundedRect(onglet, 6, 6);
            p.fillPath(chemin, Qt::white);
            p.fillRect(QRectF(onglet.left() + 8, onglet.bottom() - 3, onglet.width() - 16, 3), TEAL);
        }
        p.setFont(i == indexFeuille ? policeGras : police);
        p.setPen(i == indexFeuille ? TEAL : GRIS);
        p.drawText(onglet, Qt::AlignCenter, nom);
        xo += l + 6;
    }
    p.end();
    return img;
}

} // namespace ExcelMaison
