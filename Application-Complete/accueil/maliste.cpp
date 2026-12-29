// =============================================================================
//  MODULE ACCUEIL - partie GRAPHIQUE : « Ma liste à faire » (voir maliste.h)
// =============================================================================
#include "maliste.h"
#include "design.h"
#include "fenetres.h"      // mêmes boutons que les autres fenêtres
#include "langue.h"
#include "parametres.h"    // ModeSombre

#include <QCheckBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <algorithm>

using namespace Design;

namespace {
constexpr int MARGE = 22;        // place de l'ombre autour de la fenêtre
constexpr int RAYON = 18;
constexpr int MAX_LIGNES = 8;    // au-delà : « Voir les n autres »

struct Allure { QString icone; QColor couleur; };

Allure allure(NoteAFaire::Genre g)
{
    switch (g) {
    case NoteAFaire::Reparer:     return {"alerte", BRIQUE};
    case NoteAFaire::Entretien:   return {"cle", PETROLE};
    case NoteAFaire::Livrer:      return {"camion", ORANGE_FONCE};
    case NoteAFaire::Livreur:     return {"utilisateur", BLEU_HIVER};
    case NoteAFaire::Fabriquer:   return {"ciseaux", PETROLE_FONCE};
    case NoteAFaire::Fournisseur: return {"boite", VERT};
    case NoteAFaire::Devis:       return {"telecharger", BLEU_HIVER};
    case NoteAFaire::Client:      return {"magasin", ORANGE_FONCE};
    case NoteAFaire::Planning:    return {"calendrier", PETROLE};
    case NoteAFaire::Encaisser:   return {"panier", VERT};
    default:                      return {"etoile", PETROLE};
    }
}

// « lundi 28 décembre »
QString jourEcrit(const QDate &d)
{
    const QLocale l = Langue::arabe()     ? QLocale(QLocale::Arabic, QLocale::Tunisia)
                      : Langue::anglais() ? QLocale(QLocale::English)
                                          : QLocale(QLocale::French);
    QString s = l.toString(d, Langue::anglais() ? "dddd, MMMM d" : "dddd d MMMM");
    if (!s.isEmpty()) s[0] = s[0].toUpper();
    return s;
}

// « 14:30 » aujourd'hui, « Demain 08:00 », « 02/01 08:00 »
QString heureRappel(const QDateTime &q)
{
    const qint64 j = QDate::currentDate().daysTo(q.date());
    const QString h = q.toString("HH:mm");
    return j <= 0 ? h : j == 1 ? Langue::tr("Demain") + ' ' + h : q.toString("dd/MM") + ' ' + h;
}

void cloche(QPainter &p, const QRectF &r, const QColor &c, bool pleine)
{
    p.save();
    p.translate(r.center());
    p.scale(r.width() / 20, r.width() / 20);
    QPainterPath corps;
    corps.moveTo(-6.5, 4.5);
    corps.cubicTo(-4.6, 2.6, -5, 0.5, -5, -2);
    corps.cubicTo(-5, -5, -2.8, -7, 0, -7);
    corps.cubicTo(2.8, -7, 5, -5, 5, -2);
    corps.cubicTo(5, 0.5, 4.6, 2.6, 6.5, 4.5);
    corps.closeSubpath();
    p.setPen(QPen(c, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(pleine ? QBrush(c) : QBrush(Qt::NoBrush));
    p.drawPath(corps);
    p.setBrush(Qt::NoBrush);
    p.drawArc(QRectF(-2.2, 4.4, 4.4, 4), 200 * 16, 140 * 16);
    p.restore();
}

QString styleMenu()
{
    return "QMenu{background:#FFFDF8;border:1px solid #DCD2C1;padding:5px;}"
           "QMenu::item{color:#16363A;font-family:'DS Manrope';font-size:13px;padding:8px 22px 8px 14px;border-radius:7px;}"
           "QMenu::item:selected{background:#C4ECE2;}"
           "QMenu::separator{height:1px;background:#EAE2D5;margin:4px 8px;}";
}
}

// -----------------------------------------------------------------------------
//  En-tête pétrole : le prénom, le jour, les horaires, et le mètre ruban de l'avancement
// -----------------------------------------------------------------------------
class EnteteListe : public QWidget
{
public:
    explicit EnteteListe(QWidget *parent) : QWidget(parent)
    {
        setFixedHeight(168);
        m_anim.setDuration(520);
        m_anim.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_part = v.toDouble(); update(); });
    }
    void definir(const QString &titre, const QString &ligne)
    {
        m_titre = titre;
        m_ligne = ligne;
        update();
    }
    void avancer(int faites, int total)
    {
        m_faites = faites;
        m_total = total;
        const double cible = total > 0 ? double(faites) / total : 0;
        m_anim.stop();
        if (!isVisible()) { m_part = cible; update(); return; }
        m_anim.setStartValue(m_part);
        m_anim.setEndValue(cible);
        m_anim.start();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        QPainterPath forme;
        forme.addRoundedRect(QRectF(0, 0, width(), height() + RAYON), RAYON, RAYON);
        p.setClipRect(rect());
        p.fillPath(forme, PETROLE);
        // une grande fleur du logo, brodée ton sur ton
        QPainterPath fleurs;
        fleurEmboitee(fleurs, QPointF(Langue::arabe() ? 84 : width() - 84, 58), 92);
        p.save();
        p.setClipPath(forme);
        p.strokePath(fleurs, QPen(alpha(MENTHE, 0.20), 1.4));
        p.restore();

        const Qt::Alignment debut = (Langue::arabe() ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignAbsolute | Qt::AlignVCenter;
        const QRectF zone(28, 0, width() - 56, height());
        p.setPen(PAPIER);
        QFont f = police(TITRE, 27);
        QString titre = m_titre;
        const double utile = zone.width() - 44;      // la croix
        while (QFontMetricsF(f).horizontalAdvance(titre) > utile && f.pixelSize() > 18) f.setPixelSize(f.pixelSize() - 1);
        p.setFont(f);
        p.drawText(QRectF(zone.left() + (Langue::arabe() ? 44 : 0), 24, utile, 40), debut,
                   QFontMetricsF(f).elidedText(titre, Qt::ElideRight, utile));
        p.setFont(police(TEXTE, 13.5));
        p.setPen(QColor("#E4F4EF"));
        p.drawText(QRectF(zone.left(), 64, zone.width(), 22), debut,
                   QFontMetricsF(p.font()).elidedText(m_ligne, Qt::ElideRight, zone.width()));

        // ---- mètre ruban ----
        const QRectF ruban(28, 104, width() - 56, 30);
        QPainterPath bande;
        bande.addRoundedRect(ruban, 5, 5);
        p.fillPath(bande, PAPIER);
        p.save();
        p.setClipPath(bande);
        const double fin = ruban.width() * m_part;
        if (fin > 0) p.fillRect(Langue::arabe() ? QRectF(ruban.right() - fin, ruban.top(), fin, 30) : QRectF(ruban.left(), ruban.top(), fin, 30), QColor("#F7CDAE"));
        const int n = qMax(1, m_total);
        const double pas = ruban.width() / n;
        const int parGrande = n > 24 ? 5 : 1;        // très longue liste : un nombre sur cinq
        p.setFont(police(GRAS, 11));
        for (int i = 0; i < n; ++i) {
            const double x = Langue::arabe() ? ruban.right() - (i + 1) * pas : ruban.left() + (i + 1) * pas;
            p.setPen(QPen(alpha(ENCRE, 0.45), 1));
            if (pas > 34)
                for (int k = 1; k < 5; ++k) {
                    const double xk = x + (Langue::arabe() ? 1 : -1) * k * pas / 5;
                    p.drawLine(QPointF(xk, ruban.top()), QPointF(xk, ruban.top() + 6));
                }
            if ((i + 1) % parGrande) continue;
            p.setPen(QPen(ENCRE, 1.3));
            if (i + 1 < n) p.drawLine(QPointF(x, ruban.top()), QPointF(x, ruban.top() + 11));
            if (m_total > 0) {
                p.setPen(i < m_faites ? ORANGE_FONCE : TEXTE_DOUX);
                const double l = pas * parGrande;
                p.drawText(QRectF(Langue::arabe() ? x + 4 : x - l, ruban.top() + 9, l - 4, 20),
                           (Langue::arabe() ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignAbsolute | Qt::AlignVCenter,
                           QString::number(i + 1));
            }
        }
        p.restore();
        // l'embout métallique du ruban, là où l'on en est
        const double xe = Langue::arabe() ? ruban.right() - fin : ruban.left() + fin;
        p.setPen(Qt::NoPen);
        p.setBrush(ORANGE);
        p.drawRoundedRect(QRectF(qBound(ruban.left(), xe - 3, ruban.right() - 6), ruban.top() - 4, 6, 38), 3, 3);

        p.setFont(police(TEXTE, 12.5));
        p.setPen(QColor("#E4F4EF"));
        const QString etat = m_total == 0 ? QString("Rien à faire pour le moment")
                             : m_faites >= m_total ? QString("Tout est fait")
                             : m_faites == 0 ? QString("%1 à faire").arg(m_total)
                                             : QString("%1 sur %2 déjà faits").arg(m_faites).arg(m_total);
        p.drawText(QRectF(28, 139, width() - 56, 20), debut, Langue::tr(etat));
    }

private:
    QString m_titre, m_ligne;
    int m_faites = 0, m_total = 0;
    double m_part = 0;
    QVariantAnimation m_anim;
};

// -----------------------------------------------------------------------------
//  Une ligne : rond « fait », icône du genre, titre et détail, échéance, cloche
// -----------------------------------------------------------------------------
class LigneTache : public QWidget
{
public:
    LigneTache(const NoteAFaire &n, bool fait, bool reglee, QWidget *parent) : QWidget(parent), note(n), m_fait(fait), m_reglee(reglee)
    {
        setFixedHeight(66);
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
        setAccessibleName(n.titre);
        m_trait = fait ? 1 : 0;
        m_anim.setDuration(260);
        m_anim.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_trait = v.toDouble(); update(); });
        // après « Fait » : la vraie mise à jour de la fiche, ou « Annuler »
        m_suite = bouton(n.texteSuite, "QPushButton{color:#FFFDF8;background:#13878A;border:none;border-radius:15px;padding:0 14px;"
                                       "font-family:'DS Manrope';font-size:12.5px;font-weight:700;}QPushButton:hover{background:#1DA19F;}");
        m_annuler = bouton("Annuler", "QPushButton{color:#13878A;background:transparent;border:none;border-radius:15px;padding:0 10px;"
                                      "font-family:'DS Manrope';font-size:12.5px;font-weight:700;}QPushButton:hover{background:#F3EDE3;}");
        connect(m_suite, &QPushButton::clicked, this, [this] { if (suite) suite(); });
        connect(m_annuler, &QPushButton::clicked, this, [this] { if (coche) coche(false); });
        placer();
    }
    NoteAFaire note;
    std::function<void(bool)> coche;
    std::function<void()> ouvre, suite, rappel;
    std::function<void(int)> voisine;      // flèches : la ligne d'après (1) ou d'avant (-1)

    bool fait() const { return m_fait; }
    void definirRappel(const QDateTime &q) { m_rappel = q; update(); }
    QDateTime heure() const { return m_rappel; }
    QPoint sousCloche() const { return mapToGlobal(zoneCloche().bottomLeft().toPoint() + QPoint(0, 2)); }
    void definirFait(bool f)
    {
        if (f == m_fait) return;
        m_fait = f;
        m_anim.stop();
        m_anim.setStartValue(m_trait);
        m_anim.setEndValue(f ? 1.0 : 0.0);
        m_anim.start();
        placer();
    }

protected:
    void resizeEvent(QResizeEvent *) override { placer(); }
    void changeEvent(QEvent *e) override
    {
        QWidget::changeEvent(e);
        if (e->type() == QEvent::LanguageChange) placer();
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const bool arabe = Langue::arabe();
        const Allure a = allure(note.genre);
        const QColor encre = ModeSombre::texte(ENCRE), doux = ModeSombre::texte(TEXTE_DOUX);
        const QRectF carte = QRectF(rect()).adjusted(1, 2, -1, -3);
        const bool vise = m_dessus && !m_fait;
        p.setPen(QPen(hasFocus() ? PETROLE_CLAIR : ModeSombre::bordure(vise ? QColor("#DCD2C1") : TRAIT), hasFocus() ? 1.8 : 1));
        p.setBrush(ModeSombre::fond(vise ? LIN : m_fait ? CREME : PAPIER));
        p.drawRoundedRect(carte, 13, 13);

        // rond « fait »
        const QRectF rond = zoneRond();
        p.setPen(QPen(m_fait ? PETROLE : m_survolRond ? PETROLE_CLAIR : ModeSombre::bordure(QColor("#B9AE9A")), 1.8));
        p.setBrush(m_fait ? QBrush(PETROLE) : m_survolRond ? QBrush(alpha(PETROLE_CLAIR, 0.16)) : QBrush(Qt::NoBrush));
        p.drawEllipse(rond);
        if (m_fait || m_survolRond) {
            QPainterPath v;
            v.moveTo(rond.left() + 6.2, rond.center().y() + 0.4);
            v.lineTo(rond.left() + 10, rond.center().y() + 4);
            v.lineTo(rond.left() + 16.4, rond.center().y() - 3.6);
            p.strokePath(v, QPen(m_fait ? PAPIER : PETROLE_CLAIR, 2.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        }
        // icône du genre
        const QRectF ico = miroir(QRectF(52, (height() - 34) / 2.0 - 0.5, 34, 34));
        p.setPen(Qt::NoPen);
        p.setOpacity(m_fait ? 0.45 : 1);
        p.setBrush(a.couleur);
        p.drawEllipse(ico);
        icone(p, a.icone, ico.adjusted(8.5, 8.5, -8.5, -8.5), PAPIER, 2.1);
        p.setOpacity(1);

        // échéance et cloche
        double droite = width() - 14;
        if (m_fait) {
            droite = finTexte();
        } else {
            const QRectF c = zoneCloche();
            if (m_survolCloche) {
                p.setBrush(ModeSombre::fond(MENTHE));
                p.setPen(Qt::NoPen);
                p.drawEllipse(c);
            }
            cloche(p, c.adjusted(7, 7, -7, -7), m_rappel.isValid() ? ORANGE : doux, m_rappel.isValid());
            droite = width() - 14 - 36;
            const QString quand = m_rappel.isValid() ? heureRappel(m_rappel) : Langue::tr(note.quand());
            if (!quand.isEmpty()) {
                QFont f = police(TEXTE, 12);
                f.setWeight(QFont::Bold);
                p.setFont(f);
                const double l = QFontMetricsF(f).horizontalAdvance(quand) + 20;
                const QRectF pilule = miroir(QRectF(droite - l, (height() - 25) / 2.0 - 0.5, l, 25));
                const bool tard = !m_rappel.isValid() && note.urgence == NoteAFaire::Urgent;
                p.setPen(Qt::NoPen);
                p.setBrush(m_rappel.isValid() ? alpha(ORANGE, 0.16) : tard ? alpha(BRIQUE, ModeSombre::actif() ? 0.45 : 0.12) : ModeSombre::fond(LIN));
                p.drawRoundedRect(pilule, 12.5, 12.5);
                p.setPen(m_rappel.isValid() ? (ModeSombre::actif() ? PECHE : ORANGE_FONCE)
                         : tard ? (ModeSombre::actif() ? QColor("#FFD9CF") : BRIQUE) : doux);
                p.drawText(pilule, Qt::AlignCenter, quand);
                droite -= l;
            }
            droite -= 12;
        }

        // titre et détail
        const Qt::Alignment debut = (arabe ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignAbsolute | Qt::AlignVCenter;
        const double x = 100, utile = qMax(40.0, droite - x);
        const QString detail = note.perso() ? QString() : Langue::tr(note.detail);
        QFont ft = police(TEXTE, 14.5);
        ft.setWeight(QFont::Bold);
        const QFontMetricsF mt(ft);
        const QString titre = mt.elidedText(titreAffiche(), Qt::ElideRight, utile);
        const QRectF rt = miroir(detail.isEmpty() ? QRectF(x, 0, utile, height() - 1) : QRectF(x, 11, utile, 23));
        p.setFont(ft);
        p.setPen(m_fait ? doux : encre);
        p.drawText(rt, debut, titre);
        if (!detail.isEmpty()) {
            p.setFont(police(TEXTE, 12.5));
            p.setPen(doux);
            // la référence d'abord : un long détail peut être coupé, pas elle
            const QString d = note.reference.isEmpty() ? detail : note.reference + "  ·  " + detail;
            p.drawText(miroir(QRectF(x, 34, utile, 19)), debut, QFontMetricsF(p.font()).elidedText(d, Qt::ElideRight, utile));
        }
        if (m_trait > 0) {   // barrée d'un fil cousu
            QPen fil(ORANGE, 2, Qt::CustomDashLine, Qt::RoundCap);
            fil.setDashPattern({3, 2.4});
            p.setPen(fil);
            const double l = qMin(mt.horizontalAdvance(titre), utile) * m_trait, y = rt.center().y() + 1;
            p.drawLine(QPointF(arabe ? rt.right() : rt.left(), y), QPointF(arabe ? rt.right() - l : rt.left() + l, y));
        }
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const bool r = zoneRond().adjusted(-10, -14, 10, 14).contains(e->position());
        const bool c = !m_fait && zoneCloche().contains(e->position());
        if (r != m_survolRond || c != m_survolCloche) {
            m_survolRond = r;
            m_survolCloche = c;
            update();
            const QString aide = r ? (m_fait ? "Remettre dans la liste" : "C'est fait")
                                 : c ? "Me le rappeler plus tard" : ouvrable() ? "Ouvrir la fiche" : "";
            setToolTip(Langue::tr(aide));
        }
        setCursor(r || c || (ouvrable() && !m_fait) ? Qt::PointingHandCursor : Qt::ArrowCursor);
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton || !rect().contains(e->position().toPoint())) return;
        if (zoneRond().adjusted(-10, -14, 10, 14).contains(e->position())) { if (coche) coche(!m_fait); }
        else if (m_fait) return;
        else if (zoneCloche().contains(e->position())) { if (rappel) rappel(); }
        else if (ouvrable() && ouvre) ouvre();
    }
    void mousePressEvent(QMouseEvent *) override {}
    void enterEvent(QEnterEvent *) override { m_dessus = true; update(); }
    void leaveEvent(QEvent *) override { m_dessus = m_survolRond = m_survolCloche = false; update(); }
    void focusInEvent(QFocusEvent *e) override { QWidget::focusInEvent(e); update(); }
    void focusOutEvent(QFocusEvent *e) override { QWidget::focusOutEvent(e); update(); }
    void keyPressEvent(QKeyEvent *e) override
    {
        const int k = e->key();
        if (k == Qt::Key_Space) { if (coche) coche(!m_fait); }
        else if ((k == Qt::Key_Return || k == Qt::Key_Enter) && !m_fait && ouvrable()) { if (ouvre) ouvre(); }
        else if (k == Qt::Key_R && !m_fait) { if (rappel) rappel(); }
        else if ((k == Qt::Key_Down || k == Qt::Key_Up) && voisine) voisine(k == Qt::Key_Down ? 1 : -1);
        else QWidget::keyPressEvent(e);
    }

private:
    bool ouvrable() const { return !note.perso(); }
    // « Livrer · Boutique Yasmine » : on sait quoi faire sans lire le détail
    QString titreAffiche() const
    {
        if (note.perso()) return note.titre;
        const QString quoi = note.genre == NoteAFaire::Livreur ? QString("Choisir le livreur") : NotesAFaire::nomGenre(note.genre);
        return Langue::tr(quoi) + "  ·  " + Langue::tr(note.titre);
    }
    QRectF miroir(const QRectF &r) const { return Langue::arabe() ? QRectF(width() - r.right(), r.top(), r.width(), r.height()) : r; }
    QRectF zoneRond() const { return miroir(QRectF(16, (height() - 23) / 2.0 - 0.5, 23, 23)); }
    QRectF zoneCloche() const { return miroir(QRectF(width() - 44, (height() - 34) / 2.0 - 0.5, 34, 34)); }
    double finTexte() const
    {
        double l = 14;
        if (!m_annuler->isHidden()) l += m_annuler->width() + 4;
        if (!m_suite->isHidden()) l += m_suite->width() + 4;
        return width() - l - 8;
    }
    QPushButton *bouton(const QString &texte, const QString &style)
    {
        auto *b = new QPushButton(texte, this);
        b->setStyleSheet(style);
        b->setCursor(Qt::PointingHandCursor);
        b->hide();
        return b;
    }
    void placer()
    {
        const bool suiteVisible = m_fait && !m_reglee && note.suite != NoteAFaire::Aucune;
        m_annuler->setVisible(m_fait);
        m_suite->setVisible(suiteVisible);
        double x = width() - 12;
        for (QPushButton *b : {m_suite, m_annuler}) {
            if (b->isHidden()) continue;
            b->ensurePolished();
            b->resize(b->sizeHint().width(), 30);
            x -= b->width();
            b->move(miroir(QRectF(x, (height() - 31) / 2.0, b->width(), 30)).topLeft().toPoint());
            x -= 4;
        }
        update();
    }
    bool m_fait, m_reglee;
    bool m_dessus = false, m_survolRond = false, m_survolCloche = false;
    double m_trait = 0;
    QDateTime m_rappel;
    QVariantAnimation m_anim;
    QPushButton *m_suite, *m_annuler;
};

// -----------------------------------------------------------------------------
//  La fenêtre
// -----------------------------------------------------------------------------
MaListe::MaListe(QWidget *parent, const QString &prenom, const QList<NoteAFaire> &notes, bool connexion)
    : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint), m_prenom(prenom), m_notes(notes)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle("Ma liste à faire");
    setProperty("_cadreFait", true);         // déjà au style de l'application (design/cadre.cpp)
    setProperty("fenetreAjustee", true);     // taille calculée ici (main.cpp)
    construire(connexion);
    remplir();

    const QRect ecran = (parent ? parent->screen() : screen())->availableGeometry();
    const QRect autour = parent ? parent->window()->frameGeometry() : ecran;
    m_contenu->adjustSize();
    const int besoin = 2 * MARGE + 168 + m_contenu->sizeHint().height() + 122;
    const int h = qMin(qBound(480, besoin, 780), qMin(ecran.height(), autour.height()) - 8);
    resize(qMin(LARGEUR + 2 * MARGE, ecran.width() - 16), h);
    move(qBound(ecran.left(), autour.center().x() - width() / 2, ecran.right() - width()),
         qBound(ecran.top(), autour.center().y() - height() / 2, ecran.bottom() - height()));
}

void MaListe::construire(bool connexion)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(MARGE, MARGE, MARGE, MARGE);
    v->setSpacing(0);

    m_entete = new EnteteListe(this);
    v->addWidget(m_entete);
    const MaJournee j = NotesAFaire::maJournee();
    QString ligne = jourEcrit(QDate::currentDate());
    if (j.prevue && j.repos) ligne += "  ·  " + Langue::tr("Jour de repos");
    else if (j.prevue) {
        ligne += "  ·  " + j.debut + " – " + j.fin;
        if (!j.tache.isEmpty()) ligne += "  ·  " + j.tache;
    }
    m_entete->definir(m_prenom.isEmpty() ? Langue::tr("Votre journée") : Langue::tr("Votre journée") + (Langue::arabe() ? "، " : ", ") + m_prenom,
                      ligne);

    auto *fermer = new QPushButton(this);
    fermer->setIcon(iconeQt("plus", PAPIER, 2.2));
    // une croix : le « + » tourné, dessiné une fois
    {
        QPixmap px(QSize(20, 20) * devicePixelRatioF());
        px.setDevicePixelRatio(devicePixelRatioF());
        px.fill(Qt::transparent);
        QPainter p(&px);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(PAPIER, 2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(5, 5), QPointF(15, 15));
        p.drawLine(QPointF(15, 5), QPointF(5, 15));
        p.end();
        fermer->setIcon(QIcon(px));
    }
    fermer->setIconSize(QSize(20, 20));
    fermer->setFixedSize(34, 34);
    fermer->setObjectName("croixListe");
    fermer->setProperty("role", "croix");
    fermer->setToolTip("Fermer");
    fermer->setFocusPolicy(Qt::NoFocus);
    fermer->setCursor(Qt::PointingHandCursor);
    fermer->setStyleSheet("QPushButton{background:#0F6F74;border:none;border-radius:17px;}QPushButton:hover{background:#E2712B;}");
    connect(fermer, &QPushButton::clicked, this, &QDialog::reject);

    m_defilement = new QScrollArea(this);
    m_defilement->setWidgetResizable(true);
    m_defilement->setFrameShape(QFrame::NoFrame);
    m_defilement->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_defilement->setFocusPolicy(Qt::NoFocus);
    m_defilement->setStyleSheet("QScrollArea{background:transparent;border:none;}"
                                "QScrollBar:vertical{background:transparent;width:8px;margin:6px 0;}"
                                "QScrollBar::handle:vertical{background:#DCD2C1;border-radius:4px;min-height:40px;}"
                                "QScrollBar::add-line,QScrollBar::sub-line{height:0;}"
                                "QScrollBar::add-page,QScrollBar::sub-page{background:transparent;}");
    m_defilement->viewport()->setAutoFillBackground(false);
    v->addWidget(m_defilement, 1);

    // ---- un rappel écrit à la main ----
    auto *ajout = new QHBoxLayout;
    ajout->setContentsMargins(24, 10, 24, 0);
    ajout->setSpacing(8);
    m_saisie = new QLineEdit;
    m_saisie->setPlaceholderText("Ajouter un rappel pour moi...");
    m_saisie->setMaxLength(NotesAFaire::LONGUEUR_PERSO);
    m_saisie->setFixedHeight(38);
    m_saisie->setStyleSheet("QLineEdit{background:#FFFDF8;border:1px solid #DCD2C1;border-radius:10px;padding:0 12px;color:#16363A;"
                            "font-family:'DS Manrope';font-size:13px;}QLineEdit:focus{border:1.5px solid #13878A;}");
    connect(m_saisie, &QLineEdit::returnPressed, this, &MaListe::ajouterRappelPerso);
    static const QStringList JOURS = {"Aujourd'hui", "Demain", "Dans une semaine", "Sans date"};
    m_jour = new QPushButton(JOURS[0]);
    m_jour->setProperty("role", "secondaire");
    m_jour->setIcon(iconeQt("calendrier", PETROLE, 2));
    m_jour->setToolTip("Pour quel jour ?");
    auto *menu = new QMenu(m_jour);
    menu->setStyleSheet(styleMenu());
    for (int i = 0; i < JOURS.size(); ++i)
        menu->addAction(JOURS[i], this, [this, i] {
            m_choixJour = i;
            m_jour->setText(JOURS[i]);
            m_saisie->setFocus();
        });
    // pas de setMenu : la petite flèche de Windows casserait le style commun des boutons
    connect(m_jour, &QPushButton::clicked, this, [this, menu] { menu->popup(m_jour->mapToGlobal(QPoint(0, m_jour->height() + 4))); });
    auto *ajouter = new QPushButton("Ajouter");
    ajouter->setProperty("role", "secondaire");
    connect(ajouter, &QPushButton::clicked, this, &MaListe::ajouterRappelPerso);
    ajout->addWidget(m_saisie, 1);
    ajout->addWidget(m_jour);
    ajout->addWidget(ajouter);
    v->addLayout(ajout);

    auto *bas = new QHBoxLayout;
    bas->setContentsMargins(24, 14, 24, 20);
    if (connexion) {
        auto *plus = new QCheckBox("Ne plus l'ouvrir aujourd'hui");
        plus->setCursor(Qt::PointingHandCursor);
        plus->setStyleSheet("QCheckBox{color:#4B6461;font-family:'DS Manrope';font-size:13px;spacing:8px;background:transparent;}"
                            "QCheckBox::indicator{width:16px;height:16px;border:1px solid #DCD2C1;border-radius:5px;background:white;}"
                            "QCheckBox::indicator:hover{border-color:#13878A;}"
                            "QCheckBox::indicator:checked{background:#13878A;border:1px solid #13878A;image:url(:/icons/coche.png);}");
        connect(plus, &QCheckBox::toggled, this, [](bool oui) { NotesAFaire::pasAujourdhui(oui); });
        bas->addWidget(plus);
    }
    bas->addStretch();
    auto *commencer = new QPushButton(connexion ? "Commencer" : "Fermer");
    commencer->setProperty("role", "principal");
    connect(commencer, &QPushButton::clicked, this, &QDialog::accept);
    bas->addWidget(commencer);
    v->addLayout(bas);
    for (QPushButton *b : {m_jour, ajouter, commencer}) {
        b->setFixedHeight(Fenetre::HAUTEUR_BOUTON);
        b->setCursor(Qt::PointingHandCursor);
        b->setAutoDefault(b == commencer);   // Entrée : seulement si « Commencer » a le focus
    }
    commencer->setFocus();
    setStyleSheet(Fenetre::styleBoutons());
    fermer->raise();

    connect(this, &QDialog::finished, this, [this] {
        const bool tout = m_coche && std::all_of(m_lignes.cbegin(), m_lignes.cend(), [](LigneTache *l) { return l->fait(); });
        if (tout && toutFait) toutFait();
    });
}

void MaListe::titreSection(const QString &texte, int nombre)
{
    auto *l = new QLabel(QString("%1  <span style='color:#8C918A;font-weight:600;'>%2</span>").arg(texte).arg(nombre));
    l->setTextFormat(Qt::RichText);
    l->setStyleSheet("color:#16363A;font-family:'DS Playfair Bold';font-size:17px;background:transparent;");
    l->setContentsMargins(2, m_pile->count() ? 12 : 0, 2, 2);
    m_pile->addWidget(l);
}

LigneTache *MaListe::ajouterLigne(const NoteAFaire &n, bool fait, bool reglee)
{
    auto *l = new LigneTache(n, fait, reglee, m_contenu);
    l->coche = [this, l](bool f) { cocher(l, f); };
    l->rappel = [this, l] { choisirRappel(l); };
    l->voisine = [this, l](int sens) {
        LigneTache *v = m_lignes.value(m_lignes.indexOf(l) + sens);
        if (!v) return;
        v->setFocus();
        m_defilement->ensureWidgetVisible(v, 0, 40);
    };
    l->ouvre = [this, n] {
        const auto f = ouvrirFiche;
        accept();
        if (f) f(n);
    };
    l->suite = [this, n] {
        if (!mettreAJourFiche) return;
        if (n.suite == NoteAFaire::OuvrirAchats) {   // ouvre une page : la liste laisse la place
            const auto f = mettreAJourFiche;
            accept();
            f(n);
            return;
        }
        mettreAJourFiche(n);
        if (change) change();
        QTimer::singleShot(0, this, [this] { relire(); });   // plus tard : le bouton cliqué est dans la ligne remplacée
    };
    m_pile->addWidget(l);
    m_lignes << l;
    return l;
}

void MaListe::remplir()
{
    const int haut = m_defilement->verticalScrollBar()->value();
    m_lignes.clear();
    m_contenu = new QWidget;
    m_contenu->setObjectName("contenuListe");
    m_contenu->setStyleSheet("QWidget#contenuListe{background:transparent;}");
    m_pile = new QVBoxLayout(m_contenu);
    m_pile->setContentsMargins(24, 18, 24, 8);
    m_pile->setSpacing(5);

    QHash<QString, QDateTime> rappels;
    for (const RappelNote &r : NotesAFaire::rappels()) rappels.insert(r.cle, r.quand);

    // les notes cochées depuis l'ouverture passent en bas, dans « Fait aujourd'hui »
    const QList<NoteJetee> faites = NotesAFaire::faitesAujourdhui();
    m_notes.removeIf([&faites](const NoteAFaire &n) {
        return std::any_of(faites.cbegin(), faites.cend(), [&n](const NoteJetee &j) { return j.note.cle == n.cle; });
    });

    static const QList<QPair<NoteAFaire::Urgence, QString>> SECTIONS = {
        {NoteAFaire::Urgent, "À faire maintenant"}, {NoteAFaire::Bientot, "Bientôt"}, {NoteAFaire::Calme, "Quand vous aurez le temps"}};
    const int limite = m_toutVoir || m_notes.size() <= MAX_LIGNES + 1 ? int(m_notes.size()) : MAX_LIGNES;
    int montrees = 0;
    for (const auto &s : SECTIONS) {
        const int combien = int(std::count_if(m_notes.cbegin(), m_notes.cend(), [&s](const NoteAFaire &n) { return n.urgence == s.first; }));
        if (combien == 0 || montrees >= limite) continue;
        titreSection(s.second, combien);
        for (const NoteAFaire &n : std::as_const(m_notes)) {
            if (n.urgence != s.first || montrees >= limite) continue;
            ajouterLigne(n, false, false)->definirRappel(rappels.value(n.cle));
            ++montrees;
        }
    }
    if (montrees < m_notes.size()) {
        auto *voir = new QPushButton(QString("Voir les %1 autres").arg(m_notes.size() - montrees));
        voir->setProperty("role", "secondaire");
        voir->setFixedHeight(Fenetre::HAUTEUR_BOUTON);
        voir->setCursor(Qt::PointingHandCursor);
        voir->setAutoDefault(false);
        connect(voir, &QPushButton::clicked, this, [this] { m_toutVoir = true; QTimer::singleShot(0, this, [this] { remplir(); }); });
        m_pile->addSpacing(4);
        m_pile->addWidget(voir, 0, Qt::AlignHCenter);
    }
    if (m_notes.isEmpty()) {
        const QStringList phrases = faites.isEmpty()
                                        ? QStringList{"Rien à faire pour le moment.", "Écrivez un rappel ci-dessous si vous voulez garder quelque chose en tête."}
                                        : QStringList{"Tout est fait pour aujourd'hui."};
        m_pile->addSpacing(faites.isEmpty() ? 40 : 14);
        for (const QString &phrase : phrases) {
            auto *l = new QLabel(phrase);
            l->setAlignment(Qt::AlignCenter);
            l->setWordWrap(true);
            l->setStyleSheet("color:#4B6461;font-family:'DS Manrope';font-size:14px;background:transparent;");
            m_pile->addWidget(l);
        }
        m_pile->addSpacing(14);
    }
    if (!faites.isEmpty()) {
        titreSection("Fait aujourd'hui", int(faites.size()));
        for (const NoteJetee &j : faites) ajouterLigne(j.note, true, j.reglee);
    }
    m_pile->addStretch();
    m_defilement->setWidget(m_contenu);      // l'ancien contenu est supprimé
    m_contenu->setAutoFillBackground(false);
    m_defilement->viewport()->setAutoFillBackground(false);
    QTimer::singleShot(0, this, [this, haut] { m_defilement->verticalScrollBar()->setValue(haut); });
    majAvancement();
}

void MaListe::relire()
{
    m_notes = NotesAFaire::maListe();
    remplir();
}

void MaListe::majAvancement()
{
    int faites = 0;
    for (LigneTache *l : std::as_const(m_lignes)) faites += l->fait();
    const int cachees = int(m_notes.size()) - int(std::count_if(m_lignes.cbegin(), m_lignes.cend(), [this](LigneTache *l) {
        return std::any_of(m_notes.cbegin(), m_notes.cend(), [l](const NoteAFaire &n) { return n.cle == l->note.cle; }); }));
    m_entete->avancer(faites, int(m_lignes.size()) + cachees);
}

void MaListe::cocher(LigneTache *l, bool fait)
{
    if (l->fait() == fait) return;
    if (fait) {
        NotesAFaire::jeter(l->note);
        m_coche = true;
        if (l->heure().isValid()) {          // faite : plus besoin de la rappeler
            NotesAFaire::rappeler(l->note, QDateTime());
            l->definirRappel(QDateTime());
            if (rappelsChanges) rappelsChanges();
        }
    } else {
        NotesAFaire::remettre(l->note.cle);
        if (std::none_of(m_notes.cbegin(), m_notes.cend(), [l](const NoteAFaire &n) { return n.cle == l->note.cle; }))
            m_notes << l->note;              // remise depuis « Fait aujourd'hui »
    }
    l->definirFait(fait);
    majAvancement();
    if (change) change();
}

void MaListe::choisirRappel(LigneTache *l)
{
    QMenu menu(this);
    menu.setStyleSheet(styleMenu());
    const QDateTime maintenant = QDateTime::currentDateTime();
    auto choix = [&](const QString &texte, const QDateTime &quand) {
        menu.addAction(texte, this, [this, l, quand] {
            NotesAFaire::rappeler(l->note, quand);
            l->definirRappel(quand);
            if (rappelsChanges) rappelsChanges();
        });
    };
    choix("Dans 1 heure", maintenant.addSecs(3600));
    choix("Dans 3 heures", maintenant.addSecs(3 * 3600));
    choix("Demain matin", QDateTime(maintenant.date().addDays(1), QTime(8, 30)));
    if (l->heure().isValid()) {
        menu.addSeparator();
        choix("Enlever le rappel", QDateTime());
    }
    menu.exec(l->sousCloche());
}

void MaListe::ajouterRappelPerso()
{
    if (m_saisie->text().trimmed().isEmpty()) {
        m_saisie->setFocus();
        return;
    }
    const QDate aujourdhui = QDate::currentDate();
    NoteAFaire n;
    n.titre = m_saisie->text();
    n.echeance = m_choixJour == 0 ? aujourdhui : m_choixJour == 1 ? aujourdhui.addDays(1) : m_choixJour == 2 ? aujourdhui.addDays(7) : QDate();
    NotesAFaire::enregistrerPerso(n);
    n.urgence = m_choixJour == 0 ? NoteAFaire::Urgent : m_choixJour == 1 ? NoteAFaire::Bientot : NoteAFaire::Calme;
    // en tête de sa section, et visible tout de suite
    m_notes.prepend(n);
    std::stable_sort(m_notes.begin(), m_notes.end(), [](const NoteAFaire &a, const NoteAFaire &b) { return a.urgence > b.urgence; });
    m_saisie->clear();
    remplir();
    for (LigneTache *l : std::as_const(m_lignes))
        if (l->note.cle == n.cle) QTimer::singleShot(30, l, [this, l] { m_defilement->ensureWidgetVisible(l, 0, 40); });
    m_saisie->setFocus();
    if (change) change();
}

void MaListe::resizeEvent(QResizeEvent *e)
{
    QDialog::resizeEvent(e);
    m_fond = QPixmap();
    if (auto *croix = findChild<QPushButton *>("croixListe"))
        croix->move(Langue::arabe() ? MARGE + 16 : width() - MARGE - 16 - croix->width(), MARGE + 16);
}

void MaListe::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Down && !m_lignes.isEmpty()) m_lignes.first()->setFocus();
    else if (e->key() != Qt::Key_Return && e->key() != Qt::Key_Enter) QDialog::keyPressEvent(e);   // Échap ferme
}

void MaListe::paintEvent(QPaintEvent *)
{
    if (m_fond.isNull()) {
        const double dpr = devicePixelRatioF();
        m_fond = QPixmap(size() * dpr);
        m_fond.setDevicePixelRatio(dpr);
        m_fond.fill(Qt::transparent);
        QPainter p(&m_fond);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        const QRectF carte = QRectF(rect()).adjusted(MARGE, MARGE, -MARGE, -MARGE);
        p.setBrush(QColor(8, 40, 43, 5));
        for (int i = 1; i <= 16; ++i) {
            const double k = i * 1.15;
            p.drawRoundedRect(carte.adjusted(-k, -k + 4, k, k + 3), RAYON + k, RAYON + k);
        }
        if (ModeSombre::actif()) p.setPen(QPen(ModeSombre::bordure(QColor("#DCD2C1")), 1));   // l'ombre ne se voit pas sur un fond sombre
        p.setBrush(ModeSombre::fond(CREME));
        p.drawRoundedRect(carte, RAYON, RAYON);
    }
    QPainter(this).drawPixmap(0, 0, m_fond);
}
