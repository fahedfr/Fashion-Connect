#include <QHash>
#include "design.h"
#include "langue.h"

#include <QCoreApplication>
#include <QDir>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QtMath>
#include <cmath>

namespace Design {

// =============================================================================
//  Polices
// =============================================================================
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

// =============================================================================
//  Courbes
// =============================================================================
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

// =============================================================================
//  Icônes au trait : tracées dans une grille 24 x 24 puis mises à l'échelle
// =============================================================================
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

// =============================================================================
//  Ombre douce (plusieurs rectangles arrondis très transparents)
// =============================================================================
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

// =============================================================================
//  Motif de fleurs (fond du logo / carte de visite) : fleurs à 8 pétales, emboîtées, en quinconce
// =============================================================================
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
