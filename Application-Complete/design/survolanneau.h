#ifndef SURVOLANNEAU_H
#define SURVOLANNEAU_H

// Survol des graphiques en anneau : quelle part est sous la souris, et l'infobulle commune
// « Nom — 12 commandes · 40 % » (mêmes couleurs que les autres infobulles de l'appli).

#include <QList>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QtMath>

namespace SurvolAnneau {

// arc : rectangle du cercle au milieu du trait ; epaisseur : épaisseur du trait.
// Les parts commencent à midi et tournent dans le sens des aiguilles d'une montre. -1 = rien.
inline int partSous(const QPointF &pos, const QRectF &arc, qreal epaisseur, const QList<double> &valeurs)
{
    const QPointF c = arc.center();
    const qreal dx = pos.x() - c.x(), dy = pos.y() - c.y();
    const qreal dist = qSqrt(dx * dx + dy * dy);
    const qreal r = arc.width() / 2.0;
    if (dist < r - epaisseur / 2.0 - 3 || dist > r + epaisseur / 2.0 + 3)
        return -1;
    double total = 0;
    for (double v : valeurs) total += qMax(0.0, v);
    if (total <= 0)
        return -1;
    qreal angle = qRadiansToDegrees(qAtan2(dx, -dy));   // 0 = midi, sens des aiguilles
    if (angle < 0) angle += 360;
    double cumul = 0;
    for (int i = 0; i < valeurs.size(); ++i) {
        cumul += 360.0 * qMax(0.0, valeurs[i]) / total;
        if (angle <= cumul && valeurs[i] > 0)
            return i;
    }
    return -1;
}

inline QString texte(const QString &libelle, double valeur, double total, const QString &unite)
{
    const int pct = total > 0 ? qRound(100.0 * valeur / total) : 0;
    return QString("<b>%1</b><br>%2 %3 · %4 %").arg(libelle.toHtmlEscaped(),
                                                   QString::number(valeur, 'g', 8), unite).arg(pct);
}

} // namespace SurvolAnneau

#endif // SURVOLANNEAU_H
