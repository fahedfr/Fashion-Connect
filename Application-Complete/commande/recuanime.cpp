#include "recuanime.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThread>
#include <QtMath>
#include <algorithm>
#include <memory>
#include <vector>

namespace {

// ---- couleurs de Dar el San3aa ----
const QColor TURQUOISE("#13878A"), MENTHE("#C4ECE2"), ORANGE("#E2712B"), CREME("#FFFDF8"), ENCRE("#16363A");

// ---- déroulé (secondes) ----
constexpr double GLISSE = 0.9, TRAITE = 1.9, COCHE = 2.7, IMPRIME1 = 3.4, PAUSE = 4.2, IMPRIME2 = 4.55, POSE = 5.5, FIN = 6.3;
constexpr double PAS = 0.06;                 // 16 images par seconde
constexpr int Y_FENTE = 404;                 // la carte et le reçu passent par cette fente

double borne(double v) { return qBound(0.0, v, 1.0); }
double part(double t, double a, double b) { return borne((t - a) / (b - a)); }
double doux(double x) { return x * x * (3 - 2 * x); }
double freine(double x) { return 1 - qPow(1 - x, 3); }

QString montant(double v) { return QLocale(QLocale::French).toString(v, 'f', 3) + " DT"; }

QColor melange(const QColor &a, const QColor &b, double x)
{
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * x), float(a.greenF() + (b.greenF() - a.greenF()) * x),
                            float(a.blueF() + (b.blueF() - a.blueF()) * x));
}

QFont police(int px, QFont::Weight g = QFont::Bold)
{
    QFont f("DS Manrope");
    f.setPixelSize(px);
    f.setWeight(g);
    return f;
}

// texte réduit jusqu'à tenir dans la largeur, puis coupé par « … »
void texte(QPainter &p, const QRectF &r, int alignement, const QString &s, int px, QFont::Weight g, const QColor &c, int mini = 11)
{
    QFont f = police(px, g);
    while (px > mini && QFontMetricsF(f).horizontalAdvance(s) > r.width()) f.setPixelSize(--px);
    p.setFont(f);
    p.setPen(c);
    p.drawText(r, alignement | Qt::TextSingleLine, QFontMetricsF(f).elidedText(s, Qt::ElideRight, r.width() + 1));
}

QColor accent(const DonneesRecu &d) { return d.paye() ? TURQUOISE : ORANGE; }
QColor fondEtat(const DonneesRecu &d) { return d.paye() ? MENTHE : QColor("#F6EACB"); }   // mêmes pastilles que le tableau

QString etat(const DonneesRecu &d)
{
    return d.paye() ? QStringLiteral("Payé") : d.paiement == QStringLiteral("À crédit") ? QStringLiteral("À crédit")
                                                                                         : QStringLiteral("À payer");
}

// zellige de l'application, dessiné en fond d'un panneau
void fondZellige(QPainter &p, const QPainterPath &panneau, int hauteur)
{
    static const QImage zellige = QImage(":/icons/fond.png").copy(912, 0, 96, 96);
    p.fillPath(panneau, QColor("#FBF8F2"));
    if (!zellige.isNull()) {
        p.save();
        p.setClipPath(panneau);
        p.setCompositionMode(QPainter::CompositionMode_Multiply);
        for (int y = 0; y < hauteur; y += 96)
            for (int x = 0; x < RecuAnime::LARGEUR; x += 96) p.drawImage(QRectF(x, y, 96, 96), zellige);
        p.restore();
    }
    p.setPen(QPen(QColor("#EAE2D5"), 1.4));
    p.setBrush(Qt::NoBrush);
    p.drawPath(panneau);
}

// ---- la carte du client (290 × 180) ----
QImage dessinerCarte(const DonneesRecu &d, int k)
{
    QImage im(290 * k, 180 * k, QImage::Format_ARGB32_Premultiplied);
    im.fill(Qt::transparent);
    QPainter p(&im);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.scale(k, k);
    QPainterPath forme;
    forme.addRoundedRect(QRectF(0.5, 0.5, 289, 179), 16, 16);
    QLinearGradient g(0, 0, 290, 180);
    g.setColorAt(0, QColor("#8FE6D2"));
    g.setColorAt(0.45, QColor("#2FA9A4"));
    g.setColorAt(1, QColor("#0B4F56"));
    p.fillPath(forme, g);
    p.save();
    p.setClipPath(forme);
    for (int i = 0; i < 13; ++i) {                          // fils brodés en éventail, points de couture
        QPen fil(QColor(255, 255, 255, i % 3 == 0 ? 120 : 60), i % 3 == 0 ? 1.4 : 0.9);
        if (i % 3 == 0) fil.setDashPattern({5, 3});
        p.setPen(fil);
        const double r = 50 + i * 15;
        p.drawEllipse(QPointF(262, 196), r, r * 0.92);
    }
    p.restore();
    p.setPen(QPen(QColor(255, 255, 255, 110), 1));
    p.drawPath(forme);
    texte(p, QRectF(20, 14, 190, 32), Qt::AlignLeft | Qt::AlignVCenter, "Dar el San3aa", 22, QFont::ExtraBold, QColor("#0B3B40"));
    // puce
    QRectF puce(20, 66, 38, 29);
    QLinearGradient or_(puce.topLeft(), puce.bottomRight());
    or_.setColorAt(0, QColor("#F8E2B4"));
    or_.setColorAt(1, QColor("#CF9A4A"));
    p.setPen(QPen(QColor("#9C6E2C"), 0.8));
    p.setBrush(or_);
    p.drawRoundedRect(puce, 6, 6);
    p.drawLine(QPointF(20, 80.5), QPointF(33, 80.5));
    p.drawLine(QPointF(45, 80.5), QPointF(58, 80.5));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(33, 72, 12, 17), 3, 3);
    p.setPen(QPen(QColor("#0B3B40"), 2, Qt::SolidLine, Qt::RoundCap));
    for (int i = 0; i < 3; ++i) {
        const double r = 6 + i * 5;
        p.drawArc(QRectF(62 - r, 80.5 - r, 2 * r, 2 * r), -40 * 16, 80 * 16);
    }
    texte(p, QRectF(20, 118, 190, 20), Qt::AlignLeft | Qt::AlignVCenter, d.commande, 14, QFont::Bold, QColor("#0B3B40"));
    texte(p, QRectF(20, 140, 190, 24), Qt::AlignLeft | Qt::AlignVCenter, d.client, 17, QFont::Bold, Qt::white);
    const QImage embleme(":/icons/embleme_clair.png");
    if (!embleme.isNull()) p.drawImage(QRectF(228, 122, 44, 42), embleme);
    return im;
}

// ---- le reçu à plat (224 × 332) ----
constexpr int RL = 224, RH = 332;
QImage dessinerRecu(const DonneesRecu &d, int k)
{
    QImage im(RL * k, RH * k, QImage::Format_ARGB32_Premultiplied);
    im.fill(CREME);
    QPainter p(&im);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.scale(k, k);
    p.translate(0, 14);                                     // le haut s'enroule : le titre reste lisible
    const int g = 18, l = RL - 2 * g;
    auto pointilles = [&](double y) {
        p.setPen(QPen(QColor("#B9AE9B"), 1, Qt::DashLine));
        p.drawLine(QPointF(g, y), QPointF(RL - g, y));
    };
    texte(p, QRectF(g, 34, l, 28), Qt::AlignCenter, "Dar el San3aa", 21, QFont::ExtraBold, ENCRE);
    texte(p, QRectF(g, 61, l, 18), Qt::AlignCenter,
          (d.facture.isEmpty() ? d.commande : d.facture) + " · " + d.date.toString("dd/MM/yyyy"), 12, QFont::Medium, QColor("#5D6E6C"));
    pointilles(87);
    double y = 94;
    const int montrees = d.lignes.size() > 3 ? 2 : int(d.lignes.size());
    for (int i = 0; i < montrees; ++i, y += 22) {
        texte(p, QRectF(g, y, l - 78, 20), Qt::AlignLeft | Qt::AlignVCenter, d.lignes[i].first, 13, QFont::Medium, ENCRE, 12);
        texte(p, QRectF(RL - g - 74, y, 74, 20), Qt::AlignRight | Qt::AlignVCenter, d.lignes[i].second, 13, QFont::Bold, ENCRE);
    }
    if (montrees < d.lignes.size())
        texte(p, QRectF(g, y, l, 20), Qt::AlignLeft | Qt::AlignVCenter,
              QString("+ %1 autres articles").arg(d.lignes.size() - montrees), 12, QFont::Medium, QColor("#5D6E6C"));
    pointilles(166);
    texte(p, QRectF(g, 173, 72, 30), Qt::AlignLeft | Qt::AlignVCenter, "Total TTC", 13, QFont::Bold, ENCRE);
    texte(p, QRectF(g + 70, 173, l - 70, 30), Qt::AlignRight | Qt::AlignVCenter, montant(d.total), 21, QFont::ExtraBold, ENCRE);
    texte(p, QRectF(g, 205, l - 84, 22), Qt::AlignLeft | Qt::AlignVCenter,
          d.paye() ? (d.mode.isEmpty() ? QStringLiteral("Réglé") : d.mode) : QStringLiteral("TTC, timbre inclus"), 12, QFont::Medium,
          QColor("#5D6E6C"), 10);
    const QRectF badge(RL - g - 76, 205, 76, 22);
    p.setPen(Qt::NoPen);
    p.setBrush(d.paye() ? QColor("#BDEFE2") : QColor("#FBE0BE"));
    p.drawRoundedRect(badge, 5, 5);
    texte(p, badge, Qt::AlignCenter, etat(d).toUpper(), 12, QFont::ExtraBold, d.paye() ? QColor("#0B5A5C") : QColor("#8A4310"));
    // code-barres décoratif, toujours le même pour une commande
    quint32 graine = 2166136261u;
    for (const QChar c : d.commande) graine = (graine ^ c.unicode()) * 16777619u;
    p.setPen(Qt::NoPen);
    p.setBrush(ENCRE);
    for (double x = g; x < RL - g - 3;) {
        graine = graine * 1664525u + 1013904223u;
        const double e = 1 + (graine >> 28) % 3;
        p.drawRect(QRectF(x, 240, e, 36));
        x += e + 1 + (graine >> 24) % 3;
    }
    texte(p, QRectF(g, 279, l, 16), Qt::AlignCenter, d.commande, 11, QFont::Medium, QColor("#5D6E6C"));
    return im;
}

// Le papier sort de la fente (y = 0) sur « sorti » pixels ; son extrémité s'enroule vers l'avant.
// Chaque bande de papier suit un cylindre : on voit la face, puis le dos quand l'angle dépasse 90°.
void dessinerPapier(QPainter &p, const QImage &recu, int k, double sorti, double angleMax, double balance)
{
    const double r = 20, arc = qMin(sorti, r * angleMax), plat = sorti - arc;
    p.save();
    p.shear(0, balance);                                    // le papier penche un peu
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(22, 54, 58, 9));                      // ombre douce : le reçu se détache du fond clair
    for (int i = 1; i <= 7; ++i) p.drawRoundedRect(QRectF(-RL / 2.0 - i, -sorti + arc * 0.7 - i + 5, RL + 2 * i, sorti + i), i, i);
    auto bande = [&](double y, double h, double source, double ech, double lumiere, bool dos) {
        const double w = RL * ech;
        const QRectF cible(-w / 2, -y, w, h);
        if (dos) p.fillRect(cible, QColor("#F4EDDF"));
        else p.drawImage(cible, recu, QRectF(0, source * k, RL * k, qMax(1.0, k * 1.0)));
        if (lumiere < 0) p.fillRect(cible, QColor(60, 42, 20, int(-lumiere * 255)));
        else if (lumiere > 0) p.fillRect(cible, QColor(255, 255, 255, int(lumiere * 255)));
    };
    // partie droite, en une fois (texte net), avec un léger bombé
    if (plat > 0) {
        const QRectF cible(-RL / 2.0, -plat, RL, plat + 12);
        p.drawImage(cible, recu, QRectF(0, arc * k, RL * k, (plat + 12) * k));
        QLinearGradient v(cible.topLeft(), cible.topRight());
        v.setColorAt(0, QColor(60, 42, 20, 46));
        v.setColorAt(0.16, QColor(60, 42, 20, 0));
        v.setColorAt(0.8, QColor(60, 42, 20, 0));
        v.setColorAt(1, QColor(60, 42, 20, 60));
        p.fillRect(cible, v);
        QLinearGradient bas(0, -26, 0, 0);                  // ombre au ras de la fente
        bas.setColorAt(0, QColor(20, 20, 20, 0));
        bas.setColorAt(1, QColor(20, 20, 20, 110));
        p.fillRect(QRectF(-RL / 2.0, -qMin(26.0, plat), RL, qMin(26.0, plat) + 12), bas);
    }
    // partie enroulée, de la base vers le bout
    for (double s = 0; s < arc; s += 0.5) {
        const double a = s / r, y = plat + r * qSin(a);
        const bool dos = a > M_PI / 2;
        const double ombre = dos ? 0.30 * (1 - borne((a - M_PI / 2) / 0.9)) - 0.02 : -0.30 * qPow(a / (M_PI / 2), 2);
        bande(y + 0.5, 1.3, sorti - (plat + s), 1 + 0.055 * (1 - qCos(a)) / 2, ombre, dos);
    }
    if (arc > r * M_PI / 2) {                               // ombre portée du rouleau sur la feuille
        const double y = plat + r * qSin(arc / r);
        QLinearGradient o(0, -y, 0, -y + 12);
        o.setColorAt(0, QColor(60, 42, 20, 90));
        o.setColorAt(1, QColor(60, 42, 20, 0));
        p.fillRect(QRectF(-RL / 2.0, -y + 0.8, RL, 12), o);
    }
    p.restore();
}

void coche(QPainter &p, const QPointF &c, double taille, double x, const QColor &coul, double ep)
{
    const QPointF a = c + QPointF(-0.5, 0.02) * taille, b = c + QPointF(-0.12, 0.38) * taille, d = c + QPointF(0.52, -0.36) * taille;
    p.setPen(QPen(coul, ep, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    QPainterPath t(a);
    t.lineTo(a + (b - a) * borne(x / 0.4));
    if (x > 0.4) t.lineTo(b + (d - b) * borne((x - 0.4) / 0.6));
    p.drawPath(t);
}

struct Decor { QImage carte, recu; };
constexpr int K = 2;                                        // dessiné en double puis réduit : bords lisses

QImage composer(const DonneesRecu &d, const Decor &dec, double t)
{
    using namespace RecuAnime;
    const QColor acc = accent(d);
    QImage im(LARGEUR * K, HAUTEUR * K, QImage::Format_RGB32);
    QPainter p(&im);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    p.scale(K, K);
    p.fillRect(0, 0, LARGEUR, HAUTEUR, QColor("#FAF6EF"));
    QPainterPath panneau;
    panneau.addRoundedRect(QRectF(14, 14, LARGEUR - 28, HAUTEUR - 28), 30, 30);
    fondZellige(p, panneau, HAUTEUR);
    p.setPen(Qt::NoPen);
    p.setBrush(ORANGE);
    p.drawRoundedRect(QRectF(218, 30, 44, 4), 2, 2);

    // halo pendant le traitement et la coche
    const double halo = doux(part(t, TRAITE - 0.2, TRAITE + 0.2)) * (1 - doux(part(t, IMPRIME1 - 0.25, IMPRIME1 + 0.1)));
    const QPointF centre(240, 215);
    if (halo > 0.01) {
        QColor h = t < COCHE ? TURQUOISE : acc;
        for (int i = 4; i >= 0; --i) {
            h.setAlphaF(float(halo * 0.045));
            p.setBrush(h);
            p.setPen(Qt::NoPen);
            p.drawEllipse(centre, 50 + i * 19, 50 + i * 19);
        }
        if (t < COCHE) {
            p.setPen(QPen(QColor(19, 135, 138, int(45 * halo)), 5));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(centre, 36, 36);
            QColor a = TURQUOISE;
            a.setAlphaF(float(halo));
            p.setPen(QPen(a, 5, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(QRectF(centre.x() - 36, centre.y() - 36, 72, 72), int(-(t - TRAITE) * 520 * 16), 100 * 16);
        } else {
            const double x = part(t, COCHE, COCHE + 0.4);
            const double gonfle = 1 + 0.12 * qSin(M_PI * borne(x * 1.2));
            QColor a = acc;
            a.setAlphaF(float(halo));
            p.setPen(QPen(a, 4, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            p.drawArc(QRectF(centre.x() - 40 * gonfle, centre.y() - 40 * gonfle, 80 * gonfle, 80 * gonfle), 90 * 16,
                      int(-360 * 16 * freine(x)));
            if (d.paye()) coche(p, centre, 40 * gonfle, x, a, 5);
            else {
                QColor c = acc;
                c.setAlphaF(float(halo * x));
                texte(p, QRectF(centre.x() - 40, centre.y() - 24, 80, 48), Qt::AlignCenter, "DT", 27, QFont::ExtraBold, c);
            }
        }
    }

    // terminal : partie arrière avec la fente
    QLinearGradient arr(0, 378, 0, 430);
    arr.setColorAt(0, QColor("#1B8C90"));
    arr.setColorAt(1, QColor("#0B5A5E"));
    p.setPen(QPen(QColor("#3FA6A8"), 1));
    p.setBrush(arr);
    p.drawRoundedRect(QRectF(44, 378, 392, 90), 20, 20);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#063236"));
    p.drawRoundedRect(QRectF(78, 392, 324, 18), 7, 7);

    p.save();
    p.setClipRect(QRectF(0, 0, LARGEUR, Y_FENTE + 6));
    // la carte descend dans la fente
    const double g = doux(part(t, GLISSE, TRAITE));
    if (g < 0.999) {
        p.save();
        p.translate(240, 278 + g * 232);
        p.rotate(-5 * (1 - borne(g * 2.6)));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(22, 54, 58, 38));
        p.drawRoundedRect(QRectF(-141, -82, 290, 180), 16, 16);
        p.drawImage(QRectF(-145, -90, 290, 180), dec.carte);
        p.restore();
    }
    // le reçu s'imprime en deux fois
    if (t > IMPRIME1) {
        const double x = 0.52 * freine(part(t, IMPRIME1, PAUSE)) + 0.48 * freine(part(t, IMPRIME2, POSE));
        const double sorti = 8 + x * (RH - 14);
        const double ressort = qExp(-3.2 * qMax(0.0, t - POSE)) * qCos(11 * (t - POSE));
        const double bouge = t < POSE ? qSin(t * 7.5) : ressort * qSin(POSE * 7.5);
        const double angle = 2.45 + 0.28 * bouge;
        p.save();
        p.translate(240, Y_FENTE + 4);
        dessinerPapier(p, dec.recu, K, sorti, angle, 0.018 + 0.016 * bouge);
        p.restore();
    }
    p.restore();

    // terminal : façade
    QLinearGradient fac(0, 408, 0, 566);
    fac.setColorAt(0, QColor("#1E9396"));
    fac.setColorAt(0.12, QColor("#13878A"));
    fac.setColorAt(1, QColor("#0F6F74"));
    p.setPen(QPen(QColor("#4FB3B4"), 1.2));
    p.setBrush(fac);
    p.drawRoundedRect(QRectF(34, 408, 412, 156), 30, 30);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#0B5A5E"));
    for (const QPointF &v : {QPointF(52, 426), QPointF(428, 426), QPointF(52, 546), QPointF(428, 546)}) p.drawEllipse(v, 3, 3);
    const double fini = doux(part(t, COCHE, COCHE + 0.3));
    p.setBrush(melange(ORANGE, d.paye() ? MENTHE : QColor("#F6EACB"), fini));
    p.drawRoundedRect(QRectF(212, 420, 56, 5), 2.5, 2.5);

    // bouton glissière
    const QRectF glissiere(62, 438, 356, 100);
    p.setPen(QPen(QColor("#0B5A5E"), 2));
    p.setBrush(QColor("#FFFDF8"));
    p.drawRoundedRect(glissiere, 50, 50);
    const double xb = glissiere.left() + 50 + g * (glissiere.width() - 100);
    const QRectF plein(glissiere.left() + 6, glissiere.top() + 6, xb - glissiere.left() - 6 + 44, 88);
    QLinearGradient rempli(plein.topLeft(), plein.topRight());
    rempli.setColorAt(0, melange(QColor("#E2F3EE"), fondEtat(d), fini));
    rempli.setColorAt(1, melange(QColor("#C4ECE2"), fondEtat(d), fini));
    p.setPen(Qt::NoPen);
    p.setBrush(rempli);
    p.drawRoundedRect(plein, 44, 44);
    const QRectF libelle(80, 438, 234, 100), libelle0(166, 438, 236, 100);
    auto opaque = [](QColor c, double a) { c.setAlphaF(float(borne(a))); return c; };
    if (g < 0.35)
        texte(p, libelle0, Qt::AlignCenter, montant(d.total), 25, QFont::Bold, opaque(ENCRE, 1 - g / 0.35));
    if (t >= TRAITE - 0.1 && fini < 1)
        texte(p, libelle, Qt::AlignCenter, QStringLiteral("Traitement…"), 22, QFont::Bold,
              opaque(ENCRE, part(t, TRAITE - 0.1, TRAITE + 0.1) * (1 - fini * 2)));
    if (fini > 0)
        texte(p, libelle, Qt::AlignCenter, etat(d) + " · " + montant(d.total), 24, QFont::ExtraBold, opaque(d.paye() ? QColor("#0B5A5C") : QColor("#8A4310"), fini * 2 - 1));
    // curseur rond
    QRadialGradient rond(QPointF(xb - 12, 474), 62);
    const QColor cur = melange(ORANGE, acc, fini);
    rond.setColorAt(0, melange(cur, Qt::white, 0.28));
    rond.setColorAt(1, cur);
    p.setPen(QPen(melange(cur, Qt::black, 0.18), 1.2));
    p.setBrush(rond);
    p.drawEllipse(QPointF(xb, 488), 41, 41);
    if (d.paye() && fini > 0.5) coche(p, QPointF(xb, 488), 25, part(t, COCHE + 0.15, COCHE + 0.5), Qt::white, 4);
    else {
        p.setPen(QPen(Qt::white, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(xb - 12, 488), QPointF(xb + 12, 488));
        p.drawPolyline(QPolygonF({QPointF(xb + 3, 479), QPointF(xb + 12, 488), QPointF(xb + 3, 497)}));
    }
    p.end();
    return im.scaled(LARGEUR, HAUTEUR, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
}

// =============================================================================
//  ÉCRITURE DU GIF (Qt sait lire les GIF mais pas les écrire)
//    palette commune de 255 couleurs (coupe médiane) + 1 transparente ; chaque image ne garde que ce qui change
// =============================================================================
inline int cle(QRgb c) { return (qRed(c) >> 2) << 12 | (qGreen(c) >> 2) << 6 | (qBlue(c) >> 2); }

QList<QRgb> palette(const std::vector<QImage> &images)
{
    std::vector<quint32> compte(1 << 18, 0);
    for (const QImage &im : images)
        for (int y = 0; y < im.height(); ++y) {
            const auto *l = reinterpret_cast<const QRgb *>(im.constScanLine(y));
            for (int x = 0; x < im.width(); ++x) ++compte[cle(l[x])];
        }
    struct Point { int v[3]; double poids; };
    std::vector<Point> pts;
    for (int i = 0; i < (1 << 18); ++i)
        if (compte[i]) pts.push_back({{((i >> 12) << 2) + 2, ((i >> 6 & 63) << 2) + 2, ((i & 63) << 2) + 2}, qSqrt(double(compte[i]))});
    struct Boite { int a, b; double score; int axe; };
    auto boite = [&](int a, int b) {
        Boite r{a, b, 0, 0};
        double poids = 0;
        for (int c = 0; c < 3; ++c) {
            double s = 0, s2 = 0, w = 0;
            for (int i = a; i < b; ++i) { s += pts[i].v[c] * pts[i].poids; s2 += double(pts[i].v[c]) * pts[i].v[c] * pts[i].poids; w += pts[i].poids; }
            const double var = w > 0 ? s2 - s * s / w : 0;
            if (var > r.score) { r.score = var; r.axe = c; }
            poids = w;
        }
        Q_UNUSED(poids)
        return r;
    };
    std::vector<Boite> bs{boite(0, int(pts.size()))};
    while (bs.size() < 255) {
        auto it = std::max_element(bs.begin(), bs.end(), [](const Boite &x, const Boite &y) { return x.score < y.score; });
        if (it->score <= 0 || it->b - it->a < 2) break;
        const Boite b = *it;
        std::sort(pts.begin() + b.a, pts.begin() + b.b, [&](const Point &x, const Point &y) { return x.v[b.axe] < y.v[b.axe]; });
        double total = 0, s = 0;                            // coupe à la moyenne : aplats et dégradés bien séparés
        for (int i = b.a; i < b.b; ++i) { total += pts[i].poids; s += pts[i].v[b.axe] * pts[i].poids; }
        int m = b.a;
        while (m < b.b && pts[m].v[b.axe] <= s / total) ++m;
        m = qBound(b.a + 1, m, b.b - 1);
        *it = boite(b.a, m);
        bs.push_back(boite(m, b.b));
    }
    QList<QRgb> res;
    for (const Boite &b : bs) {
        double v[3] = {0, 0, 0}, w = 0;
        for (int i = b.a; i < b.b; ++i) { for (int c = 0; c < 3; ++c) v[c] += pts[i].v[c] * pts[i].poids; w += pts[i].poids; }
        if (w > 0) res << qRgb(int(v[0] / w), int(v[1] / w), int(v[2] / w));
    }
    return res;
}

void lzw(QByteArray &s, const std::vector<uchar> &px)
{
    s.append(char(8));
    QByteArray donnees;
    quint32 tampon = 0;
    int bits = 0, taille = 9, suivant = 258;
    auto code = [&](int c) {
        tampon |= quint32(c) << bits;
        bits += taille;
        while (bits >= 8) { donnees.append(char(tampon & 255)); tampon >>= 8; bits -= 8; }
    };
    std::vector<qint16> table(4096 * 256, -1);
    code(256);
    int courant = px[0];
    for (size_t i = 1; i < px.size(); ++i) {
        qint16 &c = table[size_t(courant) * 256 + px[i]];
        if (c >= 0) { courant = c; continue; }
        code(courant);
        if (suivant < 4096) {
            c = qint16(suivant);
            if (suivant == (1 << taille)) ++taille;
            ++suivant;
        } else {
            code(256);
            std::fill(table.begin(), table.end(), qint16(-1));
            taille = 9;
            suivant = 258;
        }
        courant = px[i];
    }
    code(courant);
    code(257);
    if (bits > 0) donnees.append(char(tampon & 255));
    for (int i = 0; i < donnees.size(); i += 255) {
        const QByteArray bloc = donnees.mid(i, 255);
        s.append(char(bloc.size()));
        s.append(bloc);
    }
    s.append(char(0));
}

void mot(QByteArray &s, int v) { s.append(char(v & 255)); s.append(char(v >> 8 & 255)); }

bool encoderGif(const std::vector<QImage> &images, const std::vector<int> &durees, const QString &chemin);

// ---- trajet du livreur ----
constexpr double DEPART = 0.6, ARRIVEE = 2.9, COLIS = 3.0, BILAN = 3.4, FIN_TRAJET = 4.1;
double route(double x) { return 214 + 9 * qSin((x - 60) / 58.0); }

void dessinerCamion(QPainter &p, double x)
{
    p.save();
    p.translate(x, route(x));
    p.rotate(qRadiansToDegrees(qAtan(9 / 58.0 * qCos((x - 60) / 58.0))));
    p.scale(1.2, 1.2);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(22, 54, 58, 30));
    p.drawEllipse(QRectF(-50, -5, 104, 9));
    p.setBrush(TURQUOISE);                                  // caisse
    p.drawRoundedRect(QRectF(-48, -62, 64, 50), 6, 6);
    p.setBrush(ORANGE);
    p.drawRect(QRectF(-48, -24, 64, 5));
    static const QImage embleme = QImage(":/icons/embleme_clair.png").scaledToWidth(38, Qt::SmoothTransformation);
    if (!embleme.isNull()) p.drawImage(QRectF(-32, -58, 32, 32.0 * embleme.height() / qMax(1, embleme.width())), embleme);
    QPainterPath cabine;                                    // cabine
    cabine.moveTo(18, -48);
    cabine.lineTo(34, -48);
    cabine.quadTo(40, -48, 43, -42);
    cabine.lineTo(49, -30);
    cabine.quadTo(52, -28, 52, -23);
    cabine.lineTo(52, -12);
    cabine.lineTo(18, -12);
    cabine.closeSubpath();
    p.setBrush(QColor("#0F6F74"));
    p.drawPath(cabine);
    QPainterPath vitre;
    vitre.moveTo(24, -43);
    vitre.lineTo(34, -43);
    vitre.lineTo(41, -29);
    vitre.lineTo(24, -29);
    vitre.closeSubpath();
    p.setBrush(MENTHE);
    p.drawPath(vitre);
    for (double r : {-30.0, 34.0}) {                        // roues : les rayons tournent avec la distance
        p.save();
        p.translate(r, -10);
        p.setBrush(ENCRE);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(0, 0), 11, 11);
        p.setBrush(CREME);
        p.drawEllipse(QPointF(0, 0), 5.5, 5.5);
        p.rotate(qRadiansToDegrees(x / 13.2));
        p.setPen(QPen(ENCRE, 1.6));
        p.drawLine(QPointF(-5, 0), QPointF(5, 0));
        p.drawLine(QPointF(0, -5), QPointF(0, 5));
        p.restore();
    }
    p.restore();
}

QImage composerTrajet(const RecuAnime::Trajet &d, double t)
{
    using namespace RecuAnime;
    QImage im(LARGEUR, HAUTEUR_TRAJET, QImage::Format_RGB32);
    im.fill(QColor("#FFFFFF"));
    QPainter p(&im);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    QPainterPath panneau;
    panneau.addRoundedRect(QRectF(1, 1, LARGEUR - 2, HAUTEUR_TRAJET - 2), 20, 20);
    fondZellige(p, panneau, HAUTEUR_TRAJET);

    texte(p, QRectF(28, 22, 424, 30), Qt::AlignLeft | Qt::AlignVCenter, "Livraison " + d.commande, 23, QFont::ExtraBold, TURQUOISE);
    texte(p, QRectF(28, 52, 424, 24), Qt::AlignLeft | Qt::AlignVCenter, d.client + " · " + d.adresse, 16, QFont::DemiBold, ENCRE);

    const double x0 = 62, xBut = 418, avance = doux(part(t, DEPART, ARRIVEE));
    const double x = 104 + (284 - 104) * avance;
    QPainterPath fil, fait;                                 // la route est une couture : cousue derrière le camion
    fil.moveTo(x0, route(x0));
    for (double i = x0; i <= xBut; i += 4) fil.lineTo(i, route(i));
    fait.moveTo(x0, route(x0));
    for (double i = x0; i <= x; i += 4) fait.lineTo(i, route(i));
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#DDCFB9"), 3, Qt::CustomDashLine, Qt::RoundCap));
    QPen couture = p.pen();
    couture.setDashPattern({3, 3});
    p.setPen(couture);
    p.drawPath(fil);
    couture.setColor(ORANGE);
    p.setPen(couture);
    p.drawPath(fait);

    p.setPen(QPen(TURQUOISE, 3));                           // départ : l'atelier
    p.setBrush(CREME);
    p.drawEllipse(QPointF(x0 - 18, route(x0)), 8, 8);

    const double saut = part(t, ARRIVEE - 0.15, ARRIVEE + 0.45);       // arrivée : le repère du client saute une fois
    const double yb = route(xBut) - 2 - 13 * qSin(M_PI * saut) * (saut < 1 ? 1 : 0);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(22, 54, 58, 34));
    p.drawEllipse(QPointF(xBut, route(xBut) + 1), 12, 4);
    QPainterPath repere;
    repere.moveTo(xBut, yb);
    repere.cubicTo(xBut - 6, yb - 16, xBut - 21, yb - 24, xBut - 21, yb - 40);
    repere.arcTo(QRectF(xBut - 21, yb - 61, 42, 42), 180, -180);
    repere.cubicTo(xBut + 21, yb - 24, xBut + 6, yb - 16, xBut, yb);
    p.setBrush(ORANGE);
    p.drawPath(repere);
    p.setBrush(CREME);
    p.drawEllipse(QPointF(xBut, yb - 40), 12, 12);
    if (t >= ARRIVEE) coche(p, QPointF(xBut, yb - 40), 12, part(t, ARRIVEE, ARRIVEE + 0.35), TURQUOISE, 3);

    dessinerCamion(p, x);

    const double c = freine(part(t, COLIS, COLIS + 0.35));             // le colis est posé devant le client
    if (c > 0) {
        const double cx = 352 + 20 * c, cy = route(372) - 26 * qSin(M_PI * c) * (c < 1 ? 1 : 0);
        p.setPen(Qt::NoPen);
        p.setOpacity(qMin(1.0, c * 2));
        p.setBrush(QColor("#D9A566"));
        p.drawRoundedRect(QRectF(cx - 13, cy - 23, 26, 23), 3, 3);
        p.setBrush(CREME);
        p.drawRect(QRectF(cx - 3, cy - 23, 6, 23));
        p.setOpacity(1);
    }

    const double b = freine(part(t, BILAN, BILAN + 0.4));              // ce qu'il faut encaisser
    if (b > 0) {
        p.setOpacity(b);
        p.setPen(Qt::NoPen);
        p.setBrush(d.aEncaisser ? QColor("#F6EACB") : MENTHE);
        p.drawRoundedRect(QRectF(28, 246 + 8 * (1 - b), 424, 36), 18, 18);
        texte(p, QRectF(44, 246 + 8 * (1 - b), 392, 36), Qt::AlignCenter, d.montant, 17, QFont::ExtraBold,
              d.aEncaisser ? QColor("#8A4310") : QColor("#0B5A5C"));
        p.setOpacity(1);
    }
    p.end();
    return im;
}

} // namespace

bool RecuAnime::ecrireGif(const DonneesRecu &d, const QString &chemin)
{
    const Decor dec{dessinerCarte(d, K), dessinerRecu(d, K)};
    std::vector<QImage> images{composer(d, dec, 0)};
    std::vector<int> durees{int(GLISSE * 100)};             // centièmes de seconde
    for (double t = GLISSE + PAS; t < FIN; t += PAS) {
        images.push_back(composer(d, dec, t));
        durees.push_back(int(PAS * 100 + 0.5));
    }
    durees.back() = 600;                                    // le reçu reste affiché 6 s, puis ça recommence
    return encoderGif(images, durees, chemin);
}

bool RecuAnime::ecrireGifTrajet(const Trajet &d, const QString &chemin)
{
    std::vector<QImage> images{composerTrajet(d, 0)};
    std::vector<int> durees{int(DEPART * 100)};
    for (double t = DEPART + PAS; t < FIN_TRAJET; t += PAS) {
        images.push_back(composerTrajet(d, t));
        durees.push_back(int(PAS * 100 + 0.5));
    }
    durees.back() = 600;
    return encoderGif(images, durees, chemin);
}

namespace {
// GIF animé : palette commune, seules les zones qui changent sont écrites
bool encoderGif(const std::vector<QImage> &images, const std::vector<int> &durees, const QString &chemin)
{
    const int LARGEUR = images.front().width(), HAUTEUR = images.front().height();
    std::vector<QImage> choisies;
    for (size_t i = 0; i < images.size(); i += 6) choisies.push_back(images[i]);
    choisies.push_back(images.back());
    const QList<QRgb> pal = palette(choisies);
    std::vector<qint16> proche(1 << 18, -1);
    auto indice = [&](QRgb c) {
        qint16 &r = proche[cle(c)];
        if (r >= 0) return uchar(r);
        int mieux = 1 << 30;
        for (int i = 0; i < pal.size(); ++i) {
            const int a = qRed(c) - qRed(pal[i]), b = qGreen(c) - qGreen(pal[i]), e = qBlue(c) - qBlue(pal[i]);
            const int dist = 3 * a * a + 4 * b * b + 2 * e * e;
            if (dist < mieux) { mieux = dist; r = qint16(i); }
        }
        return uchar(r);
    };

    QByteArray s("GIF89a");
    mot(s, LARGEUR);
    mot(s, HAUTEUR);
    s.append(char(0xF7)).append(char(0)).append(char(0));
    for (int i = 0; i < 256; ++i) {
        const QRgb c = i < pal.size() ? pal[i] : qRgb(0, 0, 0);
        s.append(char(qRed(c))).append(char(qGreen(c))).append(char(qBlue(c)));
    }
    s.append("\x21\xFF\x0BNETSCAPE2.0\x03\x01", 16);
    mot(s, 0);                                              // recommence sans fin
    s.append(char(0));

    // tramage léger et fixe (grille 4 × 4) : les dégradés restent lisses avec 255 couleurs
    static const int GRILLE[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    auto trame = [](QRgb c, int x, int y) {
        const int clair = qRed(c) + qGreen(c) + qBlue(c);
        const int v = (GRILLE[(y & 3) * 4 + (x & 3)] * 2 - 15) * (clair > 240 ? 5 : 3) / 15;
        return qRgb(qBound(0, qRed(c) + v, 255), qBound(0, qGreen(c) + v, 255), qBound(0, qBlue(c) + v, 255));
    };

    std::vector<uchar> avant(LARGEUR * HAUTEUR, 255), ici(LARGEUR * HAUTEUR);
    for (size_t n = 0; n < images.size(); ++n) {
        int x0 = LARGEUR, y0 = HAUTEUR, x1 = -1, y1 = -1;
        for (int y = 0; y < HAUTEUR; ++y) {
            const auto *l = reinterpret_cast<const QRgb *>(images[n].constScanLine(y));
            for (int x = 0; x < LARGEUR; ++x) {
                const size_t i = size_t(y) * LARGEUR + x;
                ici[i] = indice(trame(l[x], x, y));
                if (ici[i] != avant[i]) { x0 = qMin(x0, x); x1 = qMax(x1, x); y0 = qMin(y0, y); y1 = qMax(y1, y); }
            }
        }
        if (x1 < 0) x0 = y0 = x1 = y1 = 0;
        std::vector<uchar> px;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const size_t i = size_t(y) * LARGEUR + x;
                px.push_back(ici[i] == avant[i] ? uchar(255) : ici[i]);
            }
        s.append("\x21\xF9\x04\x05", 4);                    // on garde l'image d'avant, couleur 255 = transparente
        mot(s, durees[n]);
        s.append(char(0xFF)).append(char(0));
        s.append(char(0x2C));
        mot(s, x0);
        mot(s, y0);
        mot(s, x1 - x0 + 1);
        mot(s, y1 - y0 + 1);
        s.append(char(0));
        lzw(s, px);
        avant = ici;
    }
    s.append(char(0x3B));
    QFile f(chemin);
    return f.open(QIODevice::WriteOnly) && f.write(s) == s.size();
}

// dessine dans un autre fil d'exécution : la fenêtre ne se fige pas
void enArrierePlan(QObject *parent, QString nom, const std::function<bool(const QString &)> &ecrire,
                   const std::function<void(const QString &)> &pret)
{
    const QString dossier = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/darsan3a_recus";
    QDir().mkpath(dossier);
    nom.replace(QRegularExpression("[^A-Za-z0-9_-]"), "_");
    const QString chemin = dossier + "/" + nom + ".gif";
    auto ok = std::make_shared<bool>(false);
    QThread *fil = QThread::create([ecrire, chemin, ok] { *ok = ecrire(chemin); });
    QObject::connect(fil, &QThread::finished, parent, [chemin, ok, pret] { pret(*ok ? chemin : QString()); });
    QObject::connect(fil, &QThread::finished, fil, &QObject::deleteLater);
    fil->start(QThread::LowPriority);
}
} // namespace

void RecuAnime::preparer(QObject *parent, const DonneesRecu &d, const std::function<void(const QString &)> &pret)
{
    enArrierePlan(parent, d.commande + (d.paye() ? "_paye" : "_a_payer"), [d](const QString &f) { return ecrireGif(d, f); }, pret);
}

void RecuAnime::preparerTrajet(QObject *parent, const Trajet &d, const std::function<void(const QString &)> &pret)
{
    enArrierePlan(parent, d.commande + "_trajet", [d](const QString &f) { return ecrireGifTrajet(d, f); }, pret);
}

QString RecuAnime::baliseHtml(const DonneesRecu &d, const QString &lien)
{
    // texte de remplacement : lu si la messagerie bloque les images
    const QString img = QString("<img src=\"cid:recu\" width=\"%1\" alt=\"%2\" "
                                "style=\"width:100%;max-width:%1px;height:auto;border:0;border-radius:22px;background:#FAF6EF;color:#16363A\">")
                            .arg(QString::number(LARGEUR), QString("%1 : %2").arg(etat(d), montant(d.total)).toHtmlEscaped());
    if (lien.isEmpty() || d.paye()) return "<div style=\"text-align:center;margin:0 0 18px\">" + img + "</div>";
    const QString a = "<a href=\"" + lien.toHtmlEscaped() + "\" style=\"";
    return "<div style=\"text-align:center;margin:0 0 22px\">" + a + "text-decoration:none\">" + img + "</a><br>" + a
           + "display:inline-block;margin-top:14px;background:#13878A;color:#FFFDF8;text-decoration:none;padding:15px 30px;"
             "border-radius:12px;font-weight:bold;font-size:17px\">Glisser pour payer &rarr;</a></div>";
}
