#ifndef IDENTIFIANT_H
#define IDENTIFIANT_H

// Identifiant affiché, même format dans tous les modules que les achats : « DA-011 »
// (les lettres du module, un tiret, le numéro sur 3 chiffres). Seulement l'affichage : la base ne change pas.
// Un code qui a déjà ses lettres les garde (« FOU004 » -> « FOU-004 », « CLI001 » -> « CLI-001 »).
//   CMD commandes · CLI clients · FOU fournisseurs · EQP équipements · EMP employés · ART stock · DA achats

#include <QString>

namespace Identifiant {

inline QString formater(const QString &prefixe, const QString &id)
{
    const QString brut = id.trimmed();
    if (brut.isEmpty()) return QStringLiteral("—");
    if (brut.startsWith(prefixe + '-', Qt::CaseInsensitive)) return brut.toUpper();
    bool ok = false;
    const int n = brut.toInt(&ok);
    if (ok) return QString("%1-%2").arg(prefixe).arg(n, 3, 10, QChar('0'));
    // un code (ex. « FOU004 ») : ses lettres, un tiret, ses chiffres
    QString lettres, chiffres;
    for (const QChar c : brut) {
        if (c.isDigit()) chiffres += c;
        else if (c.isLetter() && chiffres.isEmpty()) lettres += c.toUpper();
    }
    if (!chiffres.isEmpty())
        return QString("%1-%2").arg(lettres.isEmpty() ? prefixe : lettres).arg(chiffres.toInt(), 3, 10, QChar('0'));
    return brut.toUpper();
}

inline QString formater(const QString &prefixe, int id) { return formater(prefixe, QString::number(id)); }

} // namespace Identifiant

#endif // IDENTIFIANT_H
