#include "documentsections.h"
#include "langue.h"

#include <QDate>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

using namespace ProduitInterface;

namespace {
const qreal MARGE = 56;
const qreal HAUT = 262;
const qreal BAS = DocumentImprimable::HAUTEUR - 104;
const qreal LARGEUR_UTILE = DocumentImprimable::LARGEUR - 2 * MARGE;
const qreal PAD = 12;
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
        Langue::drawText(p, QRectF(MARGE, y + 14, LARGEUR_UTILE, 34), Qt::AlignLeft | Qt::AlignVCenter, t);
        p.fillRect(QRectF(MARGE, y + 50, 60, 4), dessin::ORANGE);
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
            const QRectF r(MARGE + i * (l + ecart), y + 6, l, hCase);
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
            p.drawEllipse(QPointF(MARGE + 8, y + 17), 6, 6);
            p.setPen(dessin::TEXTE);
            p.setFont(policeDoc(19));
            Langue::drawText(p, QRectF(MARGE + 28, y + 4, LARGEUR_UTILE - 40, h), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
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
        Langue::drawText(p, QRectF(MARGE, y + 4, LARGEUR_UTILE, h), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, t);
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
    qreal cx = MARGE;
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
        f.addRoundedRect(QRectF(MARGE, y, LARGEUR_UTILE, 46), 10, 10);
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
            if (i % 2 == 1) p.fillRect(QRectF(MARGE, y, LARGEUR_UTILE, h), dessin::FOND);
            p.setPen(QPen(dessin::BORD, 1.5));
            p.drawLine(QPointF(MARGE, y + h), QPointF(MARGE + LARGEUR_UTILE, y + h));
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
    qreal y = HAUT;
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
            y = HAUT;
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
    degrade.setColorAt(0, TEAL);
    degrade.setColorAt(1, TEAL_CLAIR);
    p.fillRect(QRect(0, 0, LARGEUR, 220), degrade);
    p.fillRect(QRect(0, 220, LARGEUR, 8), ORANGE);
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

    qreal y = HAUT;
    for (int i : m_pages.value(page)) {
        const Element &e = m_elements[i < 0 ? -i - 1 : i];
        e.dessiner(p, y);
        y += e.hauteur;
    }

    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(MARGE, HAUTEUR - 80), QPointF(LARGEUR - MARGE, HAUTEUR - 80));
    p.setFont(policeDoc(18));
    p.setPen(GRIS);
    Langue::drawText(p, QRectF(MARGE, HAUTEUR - 74, 700, 50), Qt::AlignLeft | Qt::AlignVCenter,
                     "Dar el san3aa — Connecter • Produire • Réussir");
    Langue::drawText(p, QRectF(LARGEUR - MARGE - 300, HAUTEUR - 74, 300, 50), Qt::AlignRight | Qt::AlignVCenter,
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
