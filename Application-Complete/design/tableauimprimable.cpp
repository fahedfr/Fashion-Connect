#include "tableauimprimable.h"
#include "langue.h"

#include <QComboBox>
#include <QDate>
#include <QEvent>
#include <QFontMetricsF>
#include <QFrame>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPointer>

using namespace ProduitInterface;

namespace {

const qreal MARGE = 56;           // marges gauche / droite
const qreal HAUT = 268;           // début du contenu (sous le bandeau)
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
        qreal y = HAUT + H_ENTETE_TAB;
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
        qreal y = HAUT + H_ENTETE_TAB;
        for (int i = der.first; i < der.first + der.second; ++i)
            y += hauteurLigne(m_lignes[i]);
        if (y + 20 + H_RESUME > BAS)
            m_pages.append({int(m_lignes.size()), 0});
    }
}

double TableauImprimable::hauteurLigne(const Ligne &l) const
{
    const qreal largeurUtile = DocumentImprimable::LARGEUR - 2 * MARGE;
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
    degrade.setColorAt(0, TEAL);
    degrade.setColorAt(1, TEAL_CLAIR);
    p.fillRect(QRect(0, 0, LARGEUR, 220), degrade);
    p.fillRect(QRect(0, 220, LARGEUR, 8), ORANGE);
    QPixmap logo(":/icons/logo_blanc.png");
    if (!logo.isNull())
        p.drawPixmap(QRectF(56, 22, 226, 176), logo, QRectF(logo.rect()));
    p.setPen(Qt::white);
    p.setFont(police(54, true));
    Langue::drawText(p, QRectF(320, 40, LARGEUR - 380, 70), Qt::AlignLeft | Qt::AlignVCenter, m_titre);
    p.setFont(police(22));
    Langue::drawText(p, QRectF(320, 112, LARGEUR - 380, 34), Qt::AlignLeft | Qt::AlignVCenter, m_sousTitre);
    p.setFont(police(19));
    p.setPen(QColor(255, 255, 255, 215));
    Langue::drawText(p, QRectF(320, 150, LARGEUR - 380, 30), Qt::AlignLeft | Qt::AlignVCenter, m_infos);

    // Tableau
    const qreal largeurUtile = LARGEUR - 2 * MARGE;
    QList<qreal> x;
    qreal cx = MARGE;
    for (const Colonne &c : m_colonnes) {
        x << cx;
        cx += largeurUtile * c.part;
    }
    x << cx;

    qreal y = HAUT;
    QPainterPath titres;
    titres.addRoundedRect(QRectF(MARGE, y, largeurUtile, H_ENTETE_TAB), 10, 10);
    p.fillPath(titres, TEAL_CLAIR);
    p.setPen(Qt::white);
    p.setFont(police(17, true));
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
            p.fillRect(QRectF(MARGE, y, largeurUtile, h), FOND);
        p.setPen(QPen(BORD, 1.5));
        p.drawLine(QPointF(MARGE, y + h), QPointF(MARGE + largeurUtile, y + h));
        for (int c = 0; c < m_colonnes.size() && c < l.size(); ++c) {
            p.setFont(policeCellule(l[c].gras));
            p.setPen(l[c].couleur.isValid() ? l[c].couleur : TEXTE);
            Langue::drawText(p, QRectF(x[c] + PAD, y + PAD, x[c + 1] - x[c] - 2 * PAD, h - 2 * PAD),
                             (m_colonnes[c].centre ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignTop
                                 | ExcelMaison::retourLigne(l[c].texte, p.font(), x[c + 1] - x[c] - 2 * PAD),
                             l[c].texte);
        }
        y += h;
    }
    if (m_lignes.isEmpty()) {
        p.setPen(GRIS);
        p.setFont(police(24));
        Langue::drawText(p, QRectF(MARGE, y + 30, largeurUtile, 80), Qt::AlignCenter, "Aucune ligne à imprimer.");
        y += 110;
    }

    // Résumé sous le tableau, sur la dernière page
    if (!m_resume.isEmpty() && page == nombrePages() - 1) {
        const QRectF zone(MARGE, y + 20, largeurUtile, H_RESUME);
        QPainterPath cadre;
        cadre.addRoundedRect(zone, 12, 12);
        p.fillPath(cadre, FOND);
        p.fillRect(QRectF(zone.left(), zone.top() + 12, 6, zone.height() - 24), ORANGE);
        p.setPen(TEAL);
        p.setFont(police(19, true));
        Langue::drawText(p, zone.adjusted(26, 0, -20, 0), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                         m_resume);
    }

    // Pied de page (comme le catalogue)
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(MARGE, HAUTEUR - 80), QPointF(LARGEUR - MARGE, HAUTEUR - 80));
    p.setFont(police(18));
    p.setPen(GRIS);
    Langue::drawText(p, QRectF(MARGE, HAUTEUR - 74, 700, 50), Qt::AlignLeft | Qt::AlignVCenter,
                     "Dar el san3aa — Connecter • Produire • Réussir");
    Langue::drawText(p, QRectF(LARGEUR - MARGE - 300, HAUTEUR - 74, 300, 50), Qt::AlignRight | Qt::AlignVCenter,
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
