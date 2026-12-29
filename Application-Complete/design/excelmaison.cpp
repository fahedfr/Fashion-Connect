#include "excelmaison.h"
#include "langue.h"

#include <QFontMetricsF>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <private/qzipwriter_p.h>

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
