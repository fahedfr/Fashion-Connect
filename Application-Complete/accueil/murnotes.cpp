// =============================================================================
//  MODULE ACCUEIL - partie GRAPHIQUE : mur de notes « à faire » (voir murnotes.h)
// =============================================================================
#include "murnotes.h"
#include "design.h"
#include "fenetres.h"
#include "langue.h"
#include "parametres.h"   // ModeSombre

#include <QButtonGroup>
#include <QCheckBox>
#include <QDateEdit>
#include <QDialog>
#include <QElapsedTimer>
#include <QFrame>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QTextLayout>
#include <QTimer>
#include <QToolTip>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace {

// ---- mesures d'une note ----
constexpr double LARGEUR = 212, HAUTEUR = 172;       // le papier
constexpr double MARGE = 30;                         // autour du papier, dans l'image : la place de l'ombre
constexpr double PLI = 20;                           // coin corné, en bas à droite
constexpr double HAUT_MUR = 34, BAS_MUR = 30, BORD_MUR = 34, ECART_L = 24, ECART_H = 30;
constexpr double LARGEUR_PANIER = 116, HAUTEUR_PANIER = 104;
constexpr double PLACE_PANIER = LARGEUR_PANIER + 44; // colonne du mur gardée pour le panier
constexpr int RANGS_REPLIES = 2;                     // au-delà : « Voir les n autres »
constexpr double VITESSE_LANCER = 850;               // px/s : en dessous, la note est reposée

struct Papier { QColor papier, encre; const char *icone; };

// Une couleur de papier par genre (les notes perso ont la leur : PAPIERS_PERSO)
const Papier &papierDuGenre(NoteAFaire::Genre g)
{
    static const Papier liste[NoteAFaire::NB_GENRES] = {
        {QColor("#F6CFC2"), QColor("#9A3421"), "cle"},          // Réparer
        {QColor("#C4ECE2"), QColor("#0F6F74"), "calendrier"},   // Entretien
        {QColor("#FBD3B1"), QColor("#9C4714"), "camion"},       // Livrer
        {QColor("#CFE1EC"), QColor("#34597A"), "utilisateur"},  // Livreur
        {QColor("#FBE59C"), QColor("#7A5600"), "ciseaux"},      // Fabriquer
        {QColor("#D3E7C9"), QColor("#356645"), "magasin"},      // Fournisseur
        {QColor("#FFFDF8"), QColor("#4B6461"), "etoile"}};      // Mes notes
    return liste[qBound(0, int(g), NoteAFaire::NB_GENRES - 1)];
}

const QList<QColor> &papiersPerso()
{
    static const QList<QColor> liste = {QColor("#FFFDF8"), QColor("#FBE59C"), QColor("#FBD3B1"), QColor("#F6CFC2"),
                                        QColor("#C4ECE2"), QColor("#CFE1EC")};
    return liste;
}

QColor couleurPapier(const NoteAFaire &n)
{
    QColor c = n.perso() ? papiersPerso().value(n.papier, papiersPerso().first()) : papierDuGenre(n.genre).papier;
    if (ModeSombre::actif()) c = QColor::fromRgbF(c.redF() * 0.9f, c.greenF() * 0.9f, c.blueF() * 0.9f);   // moins éblouissant
    return c;
}

QFont police(double px, int graisse, double espacement = 0)
{
    QFont f("DS Manrope");
    f.setPixelSize(qRound(px));
    f.setWeight(QFont::Weight(graisse));
    if (espacement > 0 && !Langue::arabe()) f.setLetterSpacing(QFont::AbsoluteSpacing, espacement);   // lettres arabes liées
    return f;
}

// Texte coupé en « max » lignes, la dernière avec « … »
QStringList enLignes(const QString &texte, const QFont &f, double largeur, int max)
{
    QStringList lignes;
    QTextLayout disposition(texte, f);
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    disposition.setTextOption(option);
    disposition.beginLayout();
    while (true) {
        QTextLine l = disposition.createLine();
        if (!l.isValid()) break;
        l.setLineWidth(largeur);
        if (lignes.size() == max - 1) {
            lignes << QFontMetricsF(f).elidedText(texte.mid(l.textStart()), Qt::ElideRight, largeur);
            break;
        }
        lignes << texte.mid(l.textStart(), l.textLength()).trimmed();
    }
    disposition.endLayout();
    return lignes;
}

double ressort(double x) { return Design::sortieCubique(qBound(0.0, x, 1.0)); }

QPixmap image(const QSizeF &taille, double dpr)
{
    QPixmap px(qCeil(taille.width() * dpr), qCeil(taille.height() * dpr));
    px.setDevicePixelRatio(dpr);
    px.fill(Qt::transparent);
    return px;
}

// Le papier : bords droits en haut (collés au mur), bas à peine bombé, coin corné
QPainterPath contourPapier()
{
    const double w = LARGEUR, h = HAUTEUR;
    QPainterPath c;
    c.moveTo(0, 0);
    c.lineTo(w, 0);
    c.lineTo(w, h - PLI);
    c.lineTo(w - PLI, h);
    c.quadTo(w * 0.45, h - 2.5, 0, h);
    c.closeSubpath();
    return c;
}

// La note entière (papier, ombre, textes), dessinée une seule fois
QPixmap dessinerNote(const NoteAFaire &n, double dpr)
{
    QPixmap px = image({LARGEUR + 2 * MARGE, HAUTEUR + 2 * MARGE}, dpr);
    QPainter p(&px);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.translate(MARGE, MARGE);
    const QColor fond = couleurPapier(n);
    const Papier &style = papierDuGenre(n.genre);

    // ombre : plus marquée aux deux coins du bas, là où le papier se décolle
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 6; ++i) {
        const double e = 2.0 + i * 2.2;
        QPainterPath o;
        o.moveTo(4, HAUTEUR * 0.5);
        o.lineTo(LARGEUR - 4, HAUTEUR * 0.5);
        o.lineTo(LARGEUR + e * 0.5, HAUTEUR - PLI * 0.6 + e);
        o.quadTo(LARGEUR * 0.5, HAUTEUR - 2 + e * 0.35, -e * 0.5, HAUTEUR + e);
        o.closeSubpath();
        p.fillPath(o, QColor(20, 48, 50, 13));
    }
    p.setBrush(QColor(20, 48, 50, 16));
    p.drawRect(QRectF(-1, 1, LARGEUR + 2, HAUTEUR - PLI));

    const QPainterPath papier = contourPapier();
    p.fillPath(papier, fond);
    // bande de colle en haut, plus foncée d'un rien, comme un vrai bloc de notes
    p.save();
    p.setClipPath(papier);
    p.fillRect(QRectF(0, 0, LARGEUR, 30), QColor(20, 48, 50, 10));
    if (n.perso()) {                                  // notes perso : papier ligné
        p.setPen(QPen(QColor(20, 48, 50, 22), 1));
        for (double y = 62; y < HAUTEUR - 12; y += 21) p.drawLine(QPointF(14, y), QPointF(LARGEUR - 14, y));
    }
    p.restore();
    // coin corné : le dos du papier, plus clair, et son ombre
    QPainterPath pli;
    pli.moveTo(LARGEUR - PLI, HAUTEUR);
    pli.quadTo(LARGEUR - PLI * 0.92, HAUTEUR - PLI * 0.7, LARGEUR - PLI * 0.98, HAUTEUR - PLI * 0.98);
    pli.quadTo(LARGEUR - PLI * 0.5, HAUTEUR - PLI * 0.92, LARGEUR, HAUTEUR - PLI);
    pli.closeSubpath();
    p.fillPath(pli.translated(-1.5, -1.5), QColor(20, 48, 50, 26));
    p.fillPath(pli, fond.lighter(106));

    // ---- textes (de droite à gauche en arabe) ----
    const bool arabe = Langue::arabe();
    p.setLayoutDirection(arabe ? Qt::RightToLeft : Qt::LeftToRight);
    auto place = [arabe](double x, double y, double w, double h) {   // même place, en miroir pour l'arabe
        return QRectF(arabe ? LARGEUR - x - w : x, y, w, h);
    };
    const double x0 = 16, utile = LARGEUR - 2 * x0;
    const Qt::Alignment debut = Qt::AlignLeft | Qt::AlignVCenter, fin = Qt::AlignRight | Qt::AlignVCenter;
    const QColor encre = Design::ENCRE, doux(22, 54, 58, 205);

    Design::icone(p, n.demande ? "utilisateur" : style.icone, place(x0, 22, 15, 15), style.encre, 2.2);
    p.setPen(style.encre);
    p.setFont(police(11, QFont::ExtraBold, 0.3));
    p.drawText(place(x0 + 21, 20, 100, 19), debut, Langue::tr(NotesAFaire::nomGenre(n.genre)));
    p.setFont(police(11, QFont::DemiBold));
    p.setPen(doux);
    p.drawText(place(LARGEUR - x0 - 80, 20, 80, 19), fin, n.reference);

    double y = 46;
    p.setPen(encre);
    const QFont fTitre = police(n.perso() ? 14.5 : 16, n.perso() ? QFont::DemiBold : QFont::ExtraBold);
    p.setFont(fTitre);
    const int lignesTitre = n.perso() ? 4 : n.detail.isEmpty() ? 3 : 2;
    const double hTitre = 21;
    for (const QString &l : enLignes(n.perso() ? n.titre : Langue::tr(n.titre), fTitre, utile, lignesTitre)) {
        p.drawText(place(x0, y, utile, hTitre), debut, l);
        y += hTitre;
    }
    if (!n.detail.isEmpty()) {
        y += 3;
        const QFont fDetail = police(12, QFont::Medium);
        p.setFont(fDetail);
        p.setPen(doux);
        const int reste = qMax(1, int((HAUTEUR - 42 - y) / 16));
        for (const QString &l : enLignes(Langue::tr(n.detail), fDetail, utile, qMin(3, reste))) {
            p.drawText(place(x0, y, utile, 16), debut, l);
            y += 16;
        }
    }
    // échéance, en bas : pastille pleine quand c'est urgent
    const bool urgent = n.urgence == NoteAFaire::Urgent;
    QString quand = Langue::tr(n.quand());
    if (quand.isEmpty() && urgent) quand = Langue::tr("Urgent");
    if (!quand.isEmpty()) {
        const QFont fQuand = police(11, QFont::Bold);
        const double l = QFontMetricsF(fQuand).horizontalAdvance(quand) + 34;
        const QRectF r = place(arabe ? x0 + 8 : x0, HAUTEUR - 36, qMin(l, utile - 30), 22);
        p.setPen(Qt::NoPen);
        p.setBrush(urgent ? Design::BRIQUE : QColor(255, 255, 255, 150));
        p.drawRoundedRect(r, 11, 11);
        const QColor c = urgent ? QColor(Qt::white) : encre;
        Design::icone(p, urgent ? "alerte" : "horloge", QRectF(arabe ? r.right() - 21 : r.left() + 8, r.top() + 5, 12, 12), c, 2.4);
        p.setPen(c);
        p.setFont(fQuand);
        p.drawText(arabe ? r.adjusted(8, 0, -25, 0) : r.adjusted(25, 0, -4, 0), debut, quand);
    }
    return px;
}

// Ombre d'une note tenue en l'air : large et douce
QPixmap dessinerOmbreLevee(double dpr)
{
    QPixmap px = image({LARGEUR + 80, HAUTEUR + 80}, dpr);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(15, 42, 45, 7));
    for (int i = 0; i < 12; ++i) {
        const double e = i * 2.6;
        p.drawRoundedRect(QRectF(40 - e, 40 - e, LARGEUR + 2 * e, HAUTEUR + 2 * e), 4 + e, 4 + e);
    }
    return px;
}

// Épingle de couturière à tête ronde
void dessinerEpingle(QPainter &p, const QPointF &c, const QColor &couleur, double opacite = 1.0, bool piquee = true)
{
    p.save();
    p.setOpacity(p.opacity() * opacite);
    if (piquee) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(20, 48, 50, 45));
        p.drawEllipse(c + QPointF(3, 5), 7, 5.5);
    } else {
        p.setPen(QPen(QColor("#8FA3A4"), 1.8, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(c, c + QPointF(4, 22));
    }
    p.setPen(Qt::NoPen);
    p.setBrush(couleur.darker(118));
    p.drawEllipse(c, 7.5, 7.5);
    p.setBrush(couleur);
    p.drawEllipse(c + QPointF(-0.7, -0.9), 6.4, 6.4);
    p.setBrush(QColor(255, 255, 255, 165));
    p.drawEllipse(c + QPointF(-2.6, -2.9), 1.9, 1.6);
    p.restore();
}

QColor couleurEpingle(const NoteAFaire &n)
{
    static const QColor liste[NoteAFaire::NB_GENRES] = {QColor("#B4432F"), QColor("#13878A"), QColor("#E2712B"), QColor("#4A7391"),
                                                       QColor("#D79A1E"), QColor("#3F7A58"), QColor("#E2712B")};
    return liste[int(n.genre)];
}

// Boule de papier froissé : facettes de la couleur de la note
QPixmap dessinerBoule(const QColor &papier, double dpr)
{
    const double R = 27;
    QPixmap px = image({2 * R + 8, 2 * R + 8}, dpr);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(R + 4, R + 4);
    QRandomGenerator g(papier.rgb());                // toujours la même boule pour une même couleur
    auto hasard = [&g](double a, double b) { return a + (b - a) * g.generateDouble(); };
    const int n = 11;
    QPolygonF dehors, dedans;
    for (int i = 0; i < n; ++i) {
        const double a = 2 * M_PI * i / n + hasard(-0.12, 0.12), b = a + M_PI / n;
        const double r = R * hasard(0.86, 1.0), s = R * hasard(0.36, 0.62);
        dehors << QPointF(std::cos(a) * r, std::sin(a) * r);
        dedans << QPointF(std::cos(b) * s, std::sin(b) * s);
    }
    const QPointF centre(hasard(-5, 5), hasard(-5, 5));
    auto facette = [&](const QPolygonF &poly) {
        QPointF m;
        for (const QPointF &q : poly) m += q / poly.size();
        const int clair = 100 + qRound(-(m.x() + 1.3 * m.y()) / R * 9 + hasard(-7, 7));   // lumière en haut à gauche
        const QColor c = clair >= 100 ? papier.lighter(clair) : papier.darker(200 - clair);
        p.setPen(QPen(c, 0.7));
        p.setBrush(c);
        p.drawPolygon(poly);
    };
    for (int i = 0; i < n; ++i) {
        const int j = (i + 1) % n;
        facette(QPolygonF{dehors[i], dehors[j], dedans[i]});
        facette(QPolygonF{dedans[i], dehors[j], dedans[j]});
        facette(QPolygonF{dedans[i], dedans[j], centre});
    }
    p.setPen(QPen(QColor(20, 48, 50, 40), 0.8));
    for (int i = 0; i < n; i += 2) p.drawLine(dedans[i], centre);
    return px;
}

// Panier à chutes en osier : le fond (derrière les boules) et le devant tressé
constexpr double BORD_PANIER = 22;                   // hauteur de l'ouverture (ellipse) en haut du panier
QPixmap dessinerPanier(bool devant, double dpr)
{
    const double w = LARGEUR_PANIER, h = HAUTEUR_PANIER, b = BORD_PANIER;
    QPixmap px = image({w + 20, h + 20}, dpr);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(10, 4);
    const QColor osier("#E3C79B"), osierFonce("#C9A877"), bord("#B98F5A");
    const QRectF ouverture(0, 0, w, b);
    if (!devant) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(20, 48, 50, 26));
        p.drawEllipse(QRectF(6, h - 9, w - 12, 16));
        p.setBrush(QColor("#8E6B3F"));
        p.drawEllipse(ouverture);
        p.setBrush(QColor("#7A5A33"));
        p.drawEllipse(ouverture.adjusted(6, 5, -6, 1));
        return px;
    }
    QPainterPath corps;                              // sous le bord avant de l'ouverture
    corps.moveTo(0, b / 2);
    corps.arcTo(ouverture, 180, 180);
    corps.lineTo(w - 14, h - 6);
    corps.quadTo(w / 2, h + 5, 14, h - 6);
    corps.closeSubpath();
    p.setClipPath(corps);
    p.fillPath(corps, osier);
    const int montants = 9;
    const double pasY = 10;
    int rang = 0;
    for (double y = b * 0.6; y < h + 6; y += pasY, ++rang) {   // brins tressés, un rang sur deux décalé
        const double serre = 14 * y / h, lb = (w - 2 * serre) / montants;
        for (int i = -1; i <= montants; ++i) {
            const double x = serre + (i + (rang % 2 ? 0.5 : 0.0)) * lb;
            const double creux = 9 * std::sqrt(qMax(0.0, 1 - std::pow((x + lb / 2 - w / 2) / (w / 2), 2)));
            const QRectF brin(x + 0.8, y + creux - 5, lb * 1.02, pasY - 1.2);
            p.setPen(Qt::NoPen);
            p.setBrush((i + rang) % 2 ? osierFonce : osier.lighter(106));
            p.drawRoundedRect(brin, 4, 4);
        }
    }
    p.setClipping(false);
    p.setBrush(Qt::NoBrush);                         // rebord
    p.setPen(QPen(bord, 6, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(ouverture.adjusted(1, 1, -1, 1), 180 * 16, 180 * 16);
    p.setPen(QPen(osier.lighter(108), 1.6, Qt::DashLine));
    p.drawArc(ouverture.adjusted(1, 0, -1, 0), 180 * 16, 180 * 16);
    return px;
}

} // namespace

// =============================================================================
//  La feuille transparente posée sur l'accueil : la note tenue, celles qui volent, les épingles qui
//  tombent. Affichée seulement pendant un mouvement.
// =============================================================================
class CoucheVol : public QWidget
{
public:
    explicit CoucheVol(QWidget *hote, std::function<void(QPainter &)> dessin) : QWidget(hote), m_dessin(std::move(dessin))
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        hide();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        m_dessin(p);
    }

private:
    std::function<void(QPainter &)> m_dessin;
};

// =============================================================================
//  Le mur
// =============================================================================
class ToileNotes : public QWidget
{
public:
    explicit ToileNotes(MurNotes *mur) : QWidget(mur), m_mur(mur)
    {
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setAccessibleName("Notes à faire");
        m_minuteur.setInterval(16);
        m_minuteur.setTimerType(Qt::PreciseTimer);
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] { tic(); });

        // ---- message après une note jetée ----
        m_message = new QFrame(mur);              // sous le mur, à côté du panier : ne cache aucune note
        m_message->setObjectName("messageNote");
        m_message->setStyleSheet(
            "QFrame#messageNote{background:#0F6F74;border:none;border-radius:14px;}"
            "QLabel{color:white;font-family:'DS Manrope';font-size:13px;font-weight:600;background:transparent;}"
            "QPushButton{font-family:'DS Manrope';font-size:12px;font-weight:700;border-radius:10px;padding:0 14px;min-height:32px;}"
            "QPushButton#annuler{background:transparent;color:white;border:1px solid rgba(255,255,255,0.45);}"
            "QPushButton#annuler:hover{background:rgba(255,255,255,0.14);}"
            "QPushButton#suite{background:#C4ECE2;color:#0E2A2D;border:none;}"
            "QPushButton#suite:hover{background:#FFFDF8;}");
        auto *h = new QHBoxLayout(m_message);
        h->setContentsMargins(18, 9, 10, 9);
        h->setSpacing(8);
        m_texteMessage = new QLabel;
        m_annuler = new QPushButton("Annuler");
        m_annuler->setObjectName("annuler");
        m_annuler->setToolTip("Remettre la note au mur");
        m_suite = new QPushButton;
        m_suite->setObjectName("suite");
        for (QPushButton *b : {m_annuler, m_suite}) b->setCursor(Qt::PointingHandCursor);
        h->addWidget(m_texteMessage);
        h->addSpacing(8);
        h->addWidget(m_annuler);
        h->addWidget(m_suite);
        m_message->hide();
        m_finMessage.setSingleShot(true);
        QObject::connect(&m_finMessage, &QTimer::timeout, this, [this] {
            if (m_message->underMouse()) m_finMessage.start(2000);   // on le lit encore
            else m_message->hide();
        });
        QObject::connect(m_annuler, &QPushButton::clicked, this, [this] { annulerJet(); });
        QObject::connect(m_suite, &QPushButton::clicked, this, [this] {
            m_message->hide();
            const NoteAFaire n = m_derniere;
            if (m_mur->mettreAJourFiche) m_mur->mettreAJourFiche(n);
        });
    }

    ~ToileNotes() override
    {
        if (m_couche) delete m_couche;
    }

    const QList<NoteAFaire> notes() const
    {
        QList<NoteAFaire> l;
        for (const Piece &x : m_pieces) l << x.note;
        return l;
    }

    // ---- données ----
    void setNotes(const QList<NoteAFaire> &notes, bool rejouer)
    {
        reposerSansJeter();
        QHash<QString, Piece> avant;
        for (const Piece &x : std::as_const(m_pieces)) avant.insert(x.note.cle, x);
        QList<Piece> pieces;
        for (const NoteAFaire &n : notes) {
            Piece x = avant.value(n.cle);
            if (x.note.cle.isEmpty()) x.aPlacer = true;
            x.note = n;
            x.image = QPixmap();
            if (rejouer || x.aPlacer) x.entree = 0;
            pieces << x;
        }
        m_pieces = pieces;
        m_corbeille = NotesAFaire::jetees();
        m_survol = m_choisie = -1;
        disposer(true);
    }

    void setFiltre(int genre)
    {
        m_filtre = genre;
        m_etendu = false;
        m_choisie = -1;
        disposer(false);
    }
    void basculerEtendu()
    {
        m_etendu = !m_etendu;
        disposer(false);
    }
    QWidget *message() const { return m_message; }

    // La note perso qui vient d'être créée passe en premier
    void montrer(const QString &cle)
    {
        for (int i = 0; i < m_pieces.size(); ++i)
            if (m_pieces[i].note.cle == cle && i > 0) {
                m_pieces.move(i, 0);
                garderOrdre();
                disposer(false);
                return;
            }
    }

    // Une note qui ne revient pas toute seule : retirée du mur, elle vole vers le panier
    void jeter(int i, const QPointF &vitesse = QPointF())
    {
        if (i < 0 || i >= m_pieces.size()) return;
        Piece x = m_pieces.takeAt(i);
        Vol v;
        v.note = x.note;
        v.image = x.image.isNull() ? dessinerNote(x.note, dpr()) : x.image;
        v.boule = boule(couleurPapier(x.note));
        v.depart = m_tenue ? m_centreTenue : x.pos;
        v.angle = m_tenue ? m_angle : x.angle;
        const QPointF arrivee = bouchePanier();
        const double distance = QLineF(v.depart, arrivee).length();
        // la courbe part dans le sens du geste, passe au-dessus du panier et tombe dedans
        QPointF elan = vitesse * 0.24;
        const double l = std::hypot(elan.x(), elan.y());
        if (l > 420) elan *= 420 / l;
        v.c1 = v.depart + elan + QPointF(0, vitesse.isNull() ? -90 : -30);
        v.c2 = arrivee + QPointF(0, -150 - distance * 0.10);
        v.arrivee = arrivee;
        v.duree = qBound(0.62, 0.50 + distance / 2600.0, 0.95);
        if (!m_tenue) tomberEpingle(x);
        m_vols << v;
        m_tenue = false;
        m_survol = -1;
        m_choisie = qMin(m_choisie, int(visibles().size()) - 1);
        NotesAFaire::jeter(x.note);
        m_corbeille = NotesAFaire::jetees();
        montrerMessage(x.note);
        disposer(false);
        m_mur->majFiltres();
        demarrer();
        update();
    }

protected:
    struct Piece
    {
        NoteAFaire note;
        QPixmap image;
        QPointF pos, cible;         // centre de la note (position actuelle, place voulue)
        double angle = 0;           // chaque note est un peu de travers, toujours pareil
        double survol = 0;          // 0 -> 1 : la note se redresse et se soulève
        double entree = 1;          // 0 -> 1 : elle arrive et l'épingle la fixe
        double retard = 0;          // avant l'entrée (s)
        bool aPlacer = false;       // nouvelle : va directement à sa place
        bool visible = true;        // sur le mur en ce moment (filtre, mur replié, en vol)
        bool vue = false;           // y était déjà à la dernière disposition
    };
    struct Vol                      // note jetée, ou (retour) reprise dans le panier
    {
        NoteAFaire note;
        QPixmap image, boule;
        QPointF depart, c1, c2, arrivee;
        double angle = 0, t = 0, duree = 0.7;
        bool retour = false;
    };
    struct Epingle { QPointF pos, vitesse; double angle = 0, age = 0; QColor couleur; };

    double dpr() const { return devicePixelRatioF(); }

    // ---- places ----
    int colonnes() const
    {
        const double utile = width() - 2 * BORD_MUR - PLACE_PANIER;
        return qMax(1, int((utile + ECART_L) / (LARGEUR + ECART_L)));
    }
    QPointF centreCase(int k) const
    {
        const int cols = colonnes();
        const double utile = width() - 2 * BORD_MUR - PLACE_PANIER;
        const double pas = cols > 1 ? qMin((utile - LARGEUR) / (cols - 1), LARGEUR + 64) : 0;
        return {BORD_MUR + LARGEUR / 2 + (k % cols) * pas, HAUT_MUR + HAUTEUR / 2 + (k / cols) * (HAUTEUR + ECART_H)};
    }
    QRectF zonePanier() const
    {
        return {width() - BORD_MUR - LARGEUR_PANIER + 6, height() - BAS_MUR - HAUTEUR_PANIER - 20, LARGEUR_PANIER, HAUTEUR_PANIER};
    }
    QPointF bouchePanier() const { return zonePanier().topLeft() + QPointF(LARGEUR_PANIER / 2, BORD_PANIER / 2 + 8); }

    QList<int> visibles() const              // numéros dans m_pieces, dans l'ordre du mur
    {
        QList<int> l;
        for (int i = 0; i < m_pieces.size(); ++i)
            if (m_filtre < 0 || int(m_pieces[i].note.genre) == m_filtre) l << i;
        return l;
    }

    void disposer(bool entrees)
    {
        const QList<int> v = visibles();
        const int cols = colonnes();
        const int places = m_etendu ? int(v.size()) : qMin(int(v.size()), cols * RANGS_REPLIES);
        m_cachees = int(v.size()) - places;
        for (Piece &x : m_pieces) x.visible = false;
        for (int k = 0; k < places; ++k) {
            Piece &x = m_pieces[v[k]];
            const bool nouvelle = x.aPlacer || !x.vue;
            x.visible = true;
            x.cible = centreCase(k);
            x.angle = angleDe(x.note.cle);
            if (nouvelle) {                  // pas de glissade depuis le coin : elle se pique à sa place
                x.pos = x.cible;
                x.entree = 0;
                x.retard = entrees ? 0.15 + k * 0.045 : 0.04 * (k % cols);
                x.aPlacer = false;
            } else if (entrees && x.entree == 0) {
                x.pos = x.cible;
                x.retard = 0.15 + k * 0.045;
            }
        }
        for (Piece &x : m_pieces) x.vue = x.visible;
        const int rangs = qMax(1, (places + cols - 1) / cols);
        const int h = qRound(HAUT_MUR + rangs * HAUTEUR + (rangs - 1) * ECART_H + BAS_MUR + 14);
        if (minimumHeight() != h) setFixedHeight(h);
        m_mur->m_autres->setVisible(m_cachees > 0 || m_etendu);
        m_mur->m_autres->setText(m_etendu ? QString("Replier le mur")
                                          : m_cachees == 1 ? QString("Voir 1 autre note")
                                                           : QString("Voir %1 autres notes").arg(m_cachees));
        demarrer();
        update();
    }

    static double angleDe(const QString &cle)
    {
        const uint h = qHash(cle, 7u);
        return ((h % 1000) / 999.0 - 0.5) * 4.8;     // entre -2,4 et +2,4 degrés
    }

    // ---- dessin ----
    void preparerImages()
    {
        const QString etat = QString("%1|%2|%3").arg(Langue::courante()).arg(ModeSombre::actif()).arg(dpr());
        if (etat != m_etatImages) {                  // langue, thème ou zoom changé : tout est redessiné
            m_etatImages = etat;
            for (Piece &x : m_pieces) x.image = QPixmap();
            m_boules.clear();
            m_fond = QPixmap();
            m_panierFond = dessinerPanier(false, dpr());
            m_panierDevant = dessinerPanier(true, dpr());
            m_ombreLevee = dessinerOmbreLevee(dpr());
        }
    }
    QPixmap boule(const QColor &c)
    {
        QPixmap &b = m_boules[c.rgb()];
        if (b.isNull()) b = dessinerBoule(c, dpr());
        return b;
    }

    void dessinerFond()
    {
        if (!m_fond.isNull() && m_fond.size() == (QSizeF(size()) * dpr()).toSize()) return;
        m_fond = QPixmap((QSizeF(size()) * dpr()).toSize());
        m_fond.setDevicePixelRatio(dpr());
        m_fond.fill(Qt::transparent);
        QPainter p(&m_fond);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath mur;
        mur.addRoundedRect(QRectF(rect()), 20, 20);
        p.fillPath(mur, ModeSombre::fond(QColor("#FFFDF8")));
        p.setClipPath(mur);                          // papier de patronage : un point tous les 22 px
        p.setPen(Qt::NoPen);
        QColor point = ModeSombre::bordure(QColor("#B9D5CF"));
        point.setAlphaF(0.75f);
        p.setBrush(point);
        for (double y = 11; y < height(); y += 22)
            for (double x = 11; x < width(); x += 22) p.drawEllipse(QPointF(x, y), 1.1, 1.1);
        p.setClipping(false);                        // couture tout autour, comme le ruban de l'accueil
        QPen couture(ModeSombre::bordure(QColor("#5AA29B")), 1.4, Qt::CustomDashLine, Qt::FlatCap);
        couture.setDashPattern({6, 4});
        p.setPen(couture);
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(rect()).adjusted(7, 7, -7, -7), 14, 14);
    }

    QTransform placeDe(const Piece &x) const         // repère de la note (0,0 = son centre) -> mur
    {
        const double e = ressort(x.entree), s = 1 + 0.035 * x.survol + 0.22 * (1 - e);
        QTransform t;
        t.translate(x.pos.x(), x.pos.y() - 3 * x.survol);
        t.rotate(x.angle * (1 - x.survol));
        t.scale(s, s);
        return t;
    }
    QRectF zoneDe(const Piece &x) const
    {
        return placeDe(x).mapRect(QRectF(-LARGEUR / 2 - MARGE, -HAUTEUR / 2 - MARGE, LARGEUR + 2 * MARGE, HAUTEUR + 2 * MARGE))
            .adjusted(-3, -3, 3, 3);
    }
    static QPointF centreCoche()                    // du côté opposé à l'échéance
    {
        return {(LARGEUR / 2 - 24) * (Langue::arabe() ? -1 : 1), HAUTEUR / 2 - 25};
    }

    void dessinerPiece(QPainter &p, Piece &x, bool choisie)
    {
        if (x.image.isNull()) x.image = dessinerNote(x.note, dpr());
        const double e = ressort(x.entree);
        p.save();
        p.setOpacity(qMin(1.0, e * 1.6));
        p.setTransform(placeDe(x), true);
        if (x.survol > 0.01) {
            p.save();
            p.setOpacity(p.opacity() * 0.55 * x.survol);
            p.drawPixmap(QPointF(-LARGEUR / 2 - 40, -HAUTEUR / 2 - 40 + 12 * x.survol), m_ombreLevee);
            p.restore();
        }
        p.drawPixmap(QPointF(-LARGEUR / 2 - MARGE, -HAUTEUR / 2 - MARGE), x.image);
        const double c = qMax(x.survol, choisie ? 1.0 : 0.0);
        if (c > 0.01) {                              // rond « c'est fait »
            const bool dessus = m_surCoche && m_survol >= 0 && &x == &m_pieces[m_survol];
            p.save();
            p.setOpacity(p.opacity() * c);
            p.setPen(QPen(Design::PETROLE_FONCE, 1.8));
            p.setBrush(dessus ? Design::PETROLE_FONCE : QColor(255, 255, 255, 215));
            p.drawEllipse(centreCoche(), 14, 14);
            Design::icone(p, "check", QRectF(centreCoche() - QPointF(8, 8), QSizeF(16, 16)),
                          dessus ? QColor(Qt::white) : Design::PETROLE_FONCE, 2.8);
            p.restore();
        }
        if (choisie && hasFocus()) {
            p.setPen(QPen(ModeSombre::actif() ? Design::MENTHE : Design::PETROLE, 2.5));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRectF(-LARGEUR / 2 - 5, -HAUTEUR / 2 - 5, LARGEUR + 10, HAUTEUR + 10), 6, 6);
        }
        // l'épingle se plante à la fin de l'arrivée
        const double pique = qBound(0.0, (x.entree - 0.55) / 0.45, 1.0);
        if (pique > 0) dessinerEpingle(p, QPointF(0, -HAUTEUR / 2 + 9 - 26 * (1 - ressort(pique))), couleurEpingle(x.note), pique);
        p.restore();
    }

    void dessinerPanierEntier(QPainter &p, bool devantSeul)
    {
        const QRectF z = zonePanier();
        p.save();
        // il s'ouvre quand une note approche, et s'écrase un peu quand une boule tombe dedans
        const double choc = std::exp(-m_choc * 7) * std::sin(m_choc * 26) * (m_choc < 1.2 ? 1 : 0);
        const QPointF base(z.center().x(), z.bottom());
        p.translate(base);
        p.scale(1 + 0.10 * m_appel + 0.06 * choc, 1 + 0.10 * m_appel - 0.08 * choc);
        p.translate(-base);
        if (!devantSeul) {
            p.drawPixmap(z.topLeft() - QPointF(10, 4), m_panierFond);
            int n = 0;                               // les dernières notes jetées dépassent du panier
            static const QPointF places[5] = {{34, 13}, {80, 12}, {57, 6}, {44, -5}, {72, -7}};
            for (const NoteJetee &j : m_corbeille) {
                if (n >= 5 || (n == 0 && !m_vols.isEmpty() && !m_vols.last().retour && m_vols.last().note.cle == j.note.cle)) {
                    if (n >= 5) break;
                    continue;                        // celle-là est encore en l'air
                }
                const QPixmap b = boule(couleurPapier(j.note));
                p.save();
                p.translate(z.topLeft() + places[n]);
                p.rotate(n * 67);
                p.scale(0.72, 0.72);
                p.drawPixmap(QPointF(-31, -31), b);
                p.restore();
                ++n;
            }
        }
        p.drawPixmap(z.topLeft() - QPointF(10, 4), m_panierDevant);
        p.restore();
    }

    void paintEvent(QPaintEvent *e) override
    {
        preparerImages();
        dessinerFond();
        QPainter p(this);
        p.setLayoutDirection(Qt::LeftToRight);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
        p.drawPixmap(0, 0, m_fond);

        // ---- mur vide ----
        const QList<int> v = visibles();
        if (v.isEmpty()) dessinerVide(p);

        // ---- notes (celle du dessous de la souris en dernier) ----
        const int choisie = m_choisie >= 0 && m_choisie < v.size() ? v[m_choisie] : -1;
        for (int i : v) {
            Piece &x = m_pieces[i];
            if (!x.visible) continue;
            if (m_tenue && i == m_tenueIndex) {      // sa place l'attend, en pointillé
                p.save();
                p.translate(x.pos);
                p.rotate(x.angle);
                QPen vide(ModeSombre::actif() ? QColor(196, 236, 226, 130) : QColor(75, 100, 97, 130), 1.6, Qt::CustomDashLine);
                vide.setDashPattern({5, 4});
                p.setPen(vide);
                p.setBrush(QColor(20, 48, 50, 10));
                p.drawRoundedRect(QRectF(-LARGEUR / 2, -HAUTEUR / 2, LARGEUR, HAUTEUR), 4, 4);
                p.restore();
                continue;
            }
            if (i != m_survol && zoneDe(x).intersects(QRectF(e->rect()))) dessinerPiece(p, x, i == choisie);
        }
        if (m_survol >= 0 && m_survol < m_pieces.size() && !(m_tenue && m_survol == m_tenueIndex) && m_pieces[m_survol].visible)
            dessinerPiece(p, m_pieces[m_survol], m_survol == choisie);

        // ---- panier ----
        dessinerPanierEntier(p, false);
        const QRectF z = zonePanier();
        const int n = int(std::count_if(m_corbeille.cbegin(), m_corbeille.cend(), [](const NoteJetee &j) {
            return j.date.date() == QDate::currentDate(); }));
        p.setFont(police(11.5, QFont::Bold));
        p.setPen(ModeSombre::texte(m_surPanier ? Design::PETROLE_FONCE : Design::TEXTE_DOUX));
        const QString texte = m_tenue ? (m_surBouche ? Langue::tr("Lâchez : c'est fait") : Langue::tr("Lancez-la ici"))
                              : n == 0 ? Langue::tr("Panier")
                              : n == 1 ? Langue::tr("1 faite aujourd'hui")
                                       : Langue::tr(QString("%1 faites aujourd'hui").arg(n));
        p.drawText(QRectF(z.center().x() - 90, z.bottom() + 4, 180, 20), Qt::AlignCenter, texte);
    }

    void dessinerVide(QPainter &p)
    {
        const QPointF c((width() - PLACE_PANIER) / 2.0, height() / 2.0 - 22);
        QPainterPath fleur;
        Design::fleurEmboitee(fleur, c - QPointF(0, 26), 26);
        p.setPen(QPen(ModeSombre::texte(Design::PETROLE), 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawPath(fleur);
        QFont f("DS Playfair");
        f.setPixelSize(22);
        f.setBold(true);
        p.setFont(f);
        p.setPen(ModeSombre::texte(Design::PETROLE_FONCE));
        const bool tout = m_filtre < 0;
        p.drawText(QRectF(c.x() - 300, c.y() + 10, 600, 32), Qt::AlignCenter,
                   Langue::tr(tout ? "Tout est fait." : "Rien à faire de ce côté."));
        p.setFont(police(13, QFont::Medium));
        p.setPen(ModeSombre::texte(Design::TEXTE_DOUX));
        p.drawText(QRectF(c.x() - 300, c.y() + 42, 600, 22), Qt::AlignCenter,
                   Langue::tr(tout ? "Les prochaines notes arriveront toutes seules." : "Les autres notes sont dans « Tout »."));
    }

    // Ce que montre la feuille transparente (coordonnées du mur)
    void dessinerVol(QPainter &p)
    {
        const QPoint o = m_couche->mapFromGlobal(mapToGlobal(QPoint(0, 0)));
        p.translate(o);
        if (m_tenue && m_tenueIndex >= 0 && m_tenueIndex < m_pieces.size()) {
            const Piece &x = m_pieces[m_tenueIndex];
            p.save();
            p.setTransform(placeTenue(), true);
            p.save();
            p.setOpacity(0.9 * m_leve);
            p.drawPixmap(QPointF(-LARGEUR / 2 - 34, -HAUTEUR / 2 - 40 + 20 * m_leve), m_ombreLevee);
            p.restore();
            p.drawPixmap(QPointF(-LARGEUR / 2 - MARGE, -HAUTEUR / 2 - MARGE), x.image);
            p.restore();
        }
        for (const Vol &v : std::as_const(m_vols)) {
            const double t = v.retour ? 1 - v.t : v.t;
            const QPointF c = pointVol(v, t);
            // le papier se froisse dans le premier tiers, en tournant, puis c'est une boule
            const double k = Design::entreeSortie(qBound(0.0, t / 0.42, 1.0));
            p.save();
            p.translate(c);
            p.rotate(v.angle + 420 * t * (v.arrivee.x() >= v.depart.x() ? 1 : -1) * k);
            if (k < 1) {
                p.save();
                p.setOpacity(1 - k * k);
                p.scale(1 - 0.76 * k, 1 - 0.70 * k);
                p.shear(0.22 * std::sin(k * 9), 0.16 * std::sin(k * 7));
                p.drawPixmap(QPointF(-LARGEUR / 2 - MARGE, -HAUTEUR / 2 - MARGE), v.image);
                p.restore();
            }
            if (k > 0) {
                p.setOpacity(k);
                const double s = 1.55 - 0.70 * k - 0.10 * t;
                p.scale(s, s);
                p.drawPixmap(QPointF(-31, -31), v.boule);
            }
            p.restore();
        }
        if (!m_vols.isEmpty()) dessinerPanierEntier(p, true);   // la boule passe derrière le devant du panier
        for (const Epingle &e : std::as_const(m_epingles)) {
            p.save();
            p.translate(e.pos);
            p.rotate(e.angle);
            dessinerEpingle(p, QPointF(0, 0), e.couleur, qBound(0.0, 1.5 - e.age * 2, 1.0), false);
            p.restore();
        }
    }
    QTransform placeTenue() const                    // la note pend au point où on la tient
    {
        QTransform t;
        t.translate(m_souris.x(), m_souris.y());
        t.rotate(m_angle);
        const double s = 1 + 0.06 * m_leve;
        t.scale(s, s);
        t.translate(-m_prise.x(), -m_prise.y());
        return t;
    }
    static QPointF pointVol(const Vol &v, double t)
    {
        const double u = 1 - t;
        return u * u * u * v.depart + 3 * u * u * t * v.c1 + 3 * u * t * t * v.c2 + t * t * t * v.arrivee;
    }
    QRectF zoneVol() const                           // tout ce qui bouge sur la feuille transparente
    {
        QRectF r;
        const double grand = std::hypot(LARGEUR, HAUTEUR) + 60;
        if (m_tenue)                                 // le papier et son ombre, au plus juste
            r |= placeTenue().mapRect(QRectF(-LARGEUR / 2 - 42, -HAUTEUR / 2 - 48, LARGEUR + 88, HAUTEUR + 112));
        for (const Vol &v : m_vols) {
            const double t = v.retour ? 1 - v.t : v.t, d = t > 0.42 ? 50 : grand / 2 + 10;
            const QPointF c = pointVol(v, t);
            r |= QRectF(c.x() - d, c.y() - d, 2 * d, 2 * d);
            r |= zonePanier().adjusted(-24, -30, 24, 16);
        }
        for (const Epingle &e : m_epingles) r |= QRectF(e.pos.x() - 30, e.pos.y() - 30, 60, 60);
        return r;
    }

    // ---- mouvement ----
    void demarrer()
    {
        if (m_minuteur.isActive() || !isVisible()) return;
        m_horloge.start();
        m_minuteur.start();
    }

    void tic()
    {
        const double dt = qMin(0.034, m_horloge.restart() / 1000.0);
        bool bouge = false;
        if (m_couche && m_zoneCouche.isValid()) rafraichirCouche(m_zoneCouche);

        // notes posées : glissent vers leur place, se redressent sous la souris, arrivent
        for (int i = 0; i < m_pieces.size(); ++i) {
            Piece &x = m_pieces[i];
            if (!x.visible) continue;
            const QRectF avant = zoneDe(x);
            bool change = false;
            if (x.entree < 1) {
                bouge = true;
                if (x.retard > 0) { x.retard -= dt; continue; }
                x.entree = qMin(1.0, x.entree + dt / 0.42);
                change = true;
            }
            const QPointF reste = x.cible - x.pos;
            if (std::abs(reste.x()) + std::abs(reste.y()) > 0.3) {
                x.pos += reste * (1 - std::exp(-dt * 13));
                change = true;
            } else if (x.pos != x.cible) {
                x.pos = x.cible;
                change = true;
            }
            const double vise = i == m_survol && !m_tenue ? 1 : 0;
            if (std::abs(vise - x.survol) > 0.004) {
                x.survol += (vise - x.survol) * (1 - std::exp(-dt * 18));
                change = true;
            } else if (x.survol != vise) {
                x.survol = vise;
                change = true;
            }
            if (change) {
                bouge = true;
                update((avant | zoneDe(x)).toAlignedRect());
            }
        }

        // note tenue : elle pend au curseur comme un pendule et se balance quand on la déplace
        if (m_tenue) {
            bouge = true;
            m_leve += (1 - m_leve) * (1 - std::exp(-dt * 16));
            const QPointF v = (m_souris - m_sourisAvant) / qMax(dt, 0.001);
            const QPointF acc = (v - m_vitesseTenue) / qMax(dt, 0.001);
            m_vitesseTenue += (v - m_vitesseTenue) * 0.5;
            m_sourisAvant = m_souris;
            const double bras = qMax(60.0, HAUTEUR / 2 - m_prise.y());     // prise en haut : grand balancier
            const double repos = qBound(-16.0, m_vitesseTenue.x() * -0.012, 16.0) - m_prise.x() * 0.05;
            m_vitesseAngle += ((repos - m_angle) * 95 - m_vitesseAngle * 11 + qBound(-9000.0, acc.x(), 9000.0) * 0.018 * 60 / bras) * dt;
            m_angle = qBound(-32.0, m_angle + m_vitesseAngle * dt, 32.0);
            QTransform t;
            t.rotate(m_angle);
            m_centreTenue = m_souris - t.map(m_prise);
            // les voisines ne se décalent que si la main ralentit : pas quand la note file vers le panier
            if (!m_surBouche && std::hypot(m_vitesseTenue.x(), m_vitesseTenue.y()) < 380) echanger(m_souris);
        }

        // panier : s'ouvre à l'approche, rebondit quand une boule arrive
        const double vise = m_tenue ? (m_surBouche ? 1.0 : 0.35) : m_surPanier ? 0.35 : 0.0;
        if (std::abs(vise - m_appel) > 0.005 || m_choc < 1.2) {
            m_appel += (vise - m_appel) * (1 - std::exp(-dt * 14));
            m_choc = qMin(2.0, m_choc + dt);
            bouge = true;
            update(zonePanier().adjusted(-40, -44, 40, 30).toAlignedRect());
        }

        for (int i = int(m_vols.size()) - 1; i >= 0; --i) {
            Vol &v = m_vols[i];
            bouge = true;
            v.t += dt / v.duree;
            if (v.t < 1) continue;
            const Vol fini = v;
            m_vols.removeAt(i);
            if (fini.retour) {                       // elle est revenue : l'épingle la fixe
                for (Piece &x : m_pieces)
                    if (x.note.cle == fini.note.cle) { x.visible = true; x.vue = true; x.entree = 0.55; }
            } else {
                m_choc = 0;
                if (m_pieces.isEmpty() && m_vols.isEmpty() && m_mur->murVide)
                    QTimer::singleShot(250, m_mur, [mur = m_mur] { mur->murVide(); });
            }
            update();
        }
        for (int i = int(m_epingles.size()) - 1; i >= 0; --i) {
            Epingle &e = m_epingles[i];
            bouge = true;
            e.age += dt;
            e.vitesse.ry() += 1500 * dt;
            e.pos += e.vitesse * dt;
            e.angle += 380 * dt;
            if (e.age > 0.75) m_epingles.removeAt(i);
        }

        const bool enVol = m_tenue || !m_vols.isEmpty() || !m_epingles.isEmpty();
        if (enVol) {
            preparerCouche();
            m_zoneCouche = zoneVol();
            rafraichirCouche(m_zoneCouche);
        } else if (m_couche && m_couche->isVisible()) {
            m_couche->hide();
            m_zoneCouche = QRectF();
        }
        if (!bouge) m_minuteur.stop();               // plus rien ne bouge : le processeur se repose
    }

    // La feuille transparente couvre tout le contenu de l'accueil : une note lancée peut sortir du mur
    void preparerCouche()
    {
        if (!m_couche) {
            QWidget *hote = m_mur;
            while (hote->parentWidget() && !hote->isWindow()) {
                auto *zone = qobject_cast<QScrollArea *>(hote->parentWidget()->parentWidget());
                if (zone && zone->widget() == hote) break;
                hote = hote->parentWidget();
            }
            m_couche = new CoucheVol(hote, [this](QPainter &p) { dessinerVol(p); });
        }
        if (m_couche->geometry() != m_couche->parentWidget()->rect()) m_couche->setGeometry(m_couche->parentWidget()->rect());
        if (!m_couche->isVisible()) {
            m_couche->show();
            m_couche->raise();
        }
    }
    void rafraichirCouche(const QRectF &r)
    {
        const QPoint o = m_couche->mapFromGlobal(mapToGlobal(QPoint(0, 0)));
        m_couche->update(r.translated(o).toAlignedRect().adjusted(-2, -2, 2, 2));
    }

    void tomberEpingle(const Piece &x)
    {
        QTransform t;
        t.translate(x.pos.x(), x.pos.y());
        t.rotate(x.angle);
        Epingle e;
        e.pos = t.map(QPointF(0, -HAUTEUR / 2 + 9));
        e.vitesse = QPointF(x.angle > 0 ? 70 : -70, -230);
        e.couleur = couleurEpingle(x.note);
        m_epingles << e;
    }

    // ---- souris ----
    int noteSous(const QPointF &pt) const
    {
        const QRectF papier(-LARGEUR / 2, -HAUTEUR / 2, LARGEUR, HAUTEUR);
        if (m_survol >= 0 && m_survol < m_pieces.size() && m_pieces[m_survol].visible
            && papier.contains(placeDe(m_pieces[m_survol]).inverted().map(pt)))
            return m_survol;
        const QList<int> v = visibles();
        for (int k = int(v.size()) - 1; k >= 0; --k)
            if (m_pieces[v[k]].visible && papier.contains(placeDe(m_pieces[v[k]]).inverted().map(pt))) return v[k];
        return -1;
    }
    bool surCoche(const QPointF &pt) const
    {
        return m_survol >= 0 && QLineF(placeDe(m_pieces[m_survol]).inverted().map(pt), centreCoche()).length() <= 17;
    }
    void suivreSurvol(const QPointF &pt)
    {
        const int avant = m_survol;
        const bool coche = m_surCoche, panier = m_surPanier;
        m_survol = noteSous(pt);
        m_surCoche = surCoche(pt);
        m_surPanier = zonePanier().adjusted(-6, -14, 6, 26).contains(pt);
        setCursor(m_surCoche || m_surPanier ? Qt::PointingHandCursor : m_survol >= 0 ? Qt::OpenHandCursor : Qt::ArrowCursor);
        if (avant != m_survol || coche != m_surCoche || panier != m_surPanier) {
            if (m_survol >= 0) update(zoneDe(m_pieces[m_survol]).toAlignedRect());
            demarrer();
        }
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton) return;
        m_appui = e->position();
        suivreSurvol(m_appui);
        m_appuiNote = m_survol;
        m_appuiCoche = m_surCoche;
        m_appuiPanier = m_surPanier && m_survol < 0;
        m_gestes.clear();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const QPointF pt = e->position();
        if (!(e->buttons() & Qt::LeftButton)) {
            suivreSurvol(pt);
            return;
        }
        m_gestes.append({m_temps.isValid() ? m_temps.elapsed() : (m_temps.start(), 0), pt});
        while (m_gestes.size() > 1 && m_gestes.last().first - m_gestes.first().first > 90) m_gestes.removeFirst();
        if (!m_tenue && m_appuiNote >= 0 && !m_appuiCoche && QLineF(pt, m_appui).length() > 6) attraper(pt);
        if (!m_tenue) return;
        m_souris = pt;
        const bool avant = m_surBouche;
        m_surBouche = zonePanier().adjusted(-46, -70, 60, 50).contains(pt);
        if (avant != m_surBouche) update(zonePanier().adjusted(-60, -50, 60, 40).toAlignedRect());
    }
    void attraper(const QPointF &pt)
    {
        const Piece &x = m_pieces[m_appuiNote];
        if (x.entree < 1) return;
        m_prise = placeDe(x).inverted().map(m_appui);
        m_angle = x.angle * (1 - x.survol);
        m_vitesseAngle = x.angle >= 0 ? 60 : -60;    // l'épingle part : la note bascule
        m_leve = 0;
        m_ordreAvant.clear();
        for (const Piece &y : std::as_const(m_pieces)) m_ordreAvant << y.note.cle;
        m_tenue = true;
        m_tenueIndex = m_appuiNote;
        m_souris = m_sourisAvant = pt;
        m_vitesseTenue = QPointF();
        m_centreTenue = x.pos;
        m_survol = -1;
        m_choisie = -1;
        m_message->hide();
        tomberEpingle(x);
        setCursor(Qt::ClosedHandCursor);
        update();
        demarrer();
    }
    // La note tenue passe au-dessus d'une autre place : les voisines se décalent
    void echanger(const QPointF &pt)
    {
        const QList<int> v = visibles();
        int k = -1;
        for (int i = 0; i < v.size(); ++i) {
            if (!m_pieces[v[i]].visible) continue;
            const QPointF c = centreCase(i);
            if (std::abs(pt.x() - c.x()) < LARGEUR * 0.42 && std::abs(pt.y() - c.y()) < HAUTEUR * 0.46) k = i;
        }
        if (k < 0 || v[k] == m_tenueIndex) return;
        m_pieces.move(m_tenueIndex, v[k]);
        m_tenueIndex = v[k];
        m_deplacee = true;
        disposer(false);
    }
    void garderOrdre()
    {
        QStringList cles;
        for (const Piece &x : std::as_const(m_pieces)) cles << x.note.cle;
        NotesAFaire::garderOrdre(cles);
    }
    void remettreOrdre()
    {
        const QString tenue = m_pieces[m_tenueIndex].note.cle;
        std::stable_sort(m_pieces.begin(), m_pieces.end(), [this](const Piece &a, const Piece &b) {
            return m_ordreAvant.indexOf(a.note.cle) < m_ordreAvant.indexOf(b.note.cle);
        });
        m_tenueIndex = int(m_ordreAvant.indexOf(tenue));
    }
    QPointF vitesseGeste() const
    {
        if (m_gestes.size() < 2) return QPointF();
        // main arrêtée avant de lâcher : ce n'est pas un lancer
        if (m_temps.elapsed() - m_gestes.last().first > 60) return QPointF();
        const double ms = qMax<qint64>(8, m_gestes.last().first - m_gestes.first().first);
        return (m_gestes.last().second - m_gestes.first().second) * 1000.0 / ms;
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton) return;
        const QPointF pt = e->position();
        if (m_tenue) {
            const QPointF v = vitesseGeste();
            if (m_surBouche || std::hypot(v.x(), v.y()) > VITESSE_LANCER) {
                m_surBouche = false;
                if (m_deplacee) remettreOrdre();     // jetée : les autres reprennent leur place d'avant
                jeter(m_tenueIndex, v);
            } else {
                echanger(pt);
                if (m_deplacee) garderOrdre();
                reposerSansJeter();
            }
            m_deplacee = false;
            suivreSurvol(pt);
            return;
        }
        suivreSurvol(pt);
        const int i = m_appuiNote;
        m_appuiNote = -1;
        if (m_appuiPanier && m_surPanier) {
            m_mur->ouvrirCorbeille();
        } else if (i >= 0 && i == m_survol) {
            if (m_appuiCoche && m_surCoche) jeter(i);
            else if (!m_appuiCoche && m_mur->ouvrirFiche) ouvrir(i);
        }
    }
    void ouvrir(int i)
    {
        const NoteAFaire n = m_pieces[i].note;
        QTimer::singleShot(0, m_mur, [mur = m_mur, n] {   // après l'événement : la page peut changer
            if (n.perso()) mur->modifierPerso(n);
            else if (mur->ouvrirFiche) mur->ouvrirFiche(n);
        });
    }
    // Lâchée sur le mur : elle glisse jusqu'à sa place et l'épingle la fixe
    void reposerSansJeter()
    {
        if (!m_tenue) return;
        m_tenue = false;
        m_surBouche = false;
        m_appuiNote = -1;
        if (m_tenueIndex >= 0 && m_tenueIndex < m_pieces.size()) {
            Piece &x = m_pieces[m_tenueIndex];
            x.pos = m_centreTenue;
            x.survol = 0;
            x.entree = 0.6;
        }
        m_tenueIndex = -1;
        update();
        demarrer();
    }
    void leaveEvent(QEvent *) override
    {
        if (m_tenue) return;
        m_survol = -1;
        m_surCoche = m_surPanier = false;
        demarrer();
    }
    void hideEvent(QHideEvent *) override            // page quittée : tout est fini, sans attendre
    {
        reposerSansJeter();
        m_minuteur.stop();
        m_vols.clear();
        m_epingles.clear();
        for (Piece &x : m_pieces) { x.pos = x.cible; x.survol = 0; x.entree = 1; x.visible = x.vue; }
        m_message->hide();
        if (m_couche) m_couche->hide();
        m_survol = -1;
    }
    void showEvent(QShowEvent *) override { demarrer(); }
    void resizeEvent(QResizeEvent *e) override
    {
        if (e->oldSize().width() == e->size().width()) return;
        disposer(false);
        for (Piece &x : m_pieces) x.pos = x.cible;   // fenêtre agrandie : à leur place tout de suite
    }

    // ---- clavier ----
    void keyPressEvent(QKeyEvent *e) override
    {
        const QList<int> v = visibles();
        const int places = int(v.size()) - m_cachees, cols = colonnes();
        int k = m_choisie;
        switch (e->key()) {
        case Qt::Key_Right: k = k < 0 ? 0 : k + 1; break;
        case Qt::Key_Left:  k = k < 0 ? 0 : k - 1; break;
        case Qt::Key_Down:  k = k < 0 ? 0 : k + cols; break;
        case Qt::Key_Up:    k = k < 0 ? 0 : k - cols; break;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (k >= 0 && k < places) ouvrir(v[k]);
            return;
        case Qt::Key_Delete:
        case Qt::Key_Backspace:
            if (k >= 0 && k < places) jeter(v[k]);
            return;
        case Qt::Key_Escape:
            if (m_tenue) reposerSansJeter();
            else m_choisie = -1;
            update();
            return;
        default:
            QWidget::keyPressEvent(e);
            return;
        }
        if (k >= 0 && k < places) m_choisie = k;
        update();
    }
    void focusInEvent(QFocusEvent *e) override
    {
        if (e->reason() == Qt::TabFocusReason && m_choisie < 0 && !visibles().isEmpty()) m_choisie = 0;
        update();
    }
    void focusOutEvent(QFocusEvent *) override
    {
        m_choisie = -1;
        update();
    }

    bool event(QEvent *e) override
    {
        if (e->type() == QEvent::ToolTip) {
            QString aide;
            if (m_surCoche) aide = "C'est fait : jeter la note";
            else if (m_survol >= 0) {
                const NoteAFaire &n = m_pieces[m_survol].note;
                aide = Langue::tr(n.perso() ? n.titre : n.detail);
                aide = (aide.isEmpty() ? QString() : aide.toHtmlEscaped() + "<br>")
                       + Langue::tr(n.perso() ? "Clic : modifier la note. Glisser : la détacher."
                                              : "Clic : ouvrir la fiche. Glisser : la détacher.");
            } else if (m_surPanier) aide = "Voir les notes jetées";
            if (aide.isEmpty()) QToolTip::hideText();
            else QToolTip::showText(static_cast<QHelpEvent *>(e)->globalPos(), Langue::tr(aide), this);
            return true;
        }
        return QWidget::event(e);
    }

    // ---- message « c'est fait » ----
    void montrerMessage(const NoteAFaire &n)
    {
        m_derniere = n;
        const QString nom = QFontMetrics(m_texteMessage->font()).elidedText(n.titre, Qt::ElideRight, 210);
        Langue::nomPropre(nom);
        m_texteMessage->setText(Langue::tr("Note jetée") + " : " + nom);
        m_suite->setVisible(n.suite != NoteAFaire::Aucune);
        m_suite->setText(n.texteSuite);
        m_suite->setToolTip("Met à jour la vraie fiche, après confirmation");
        m_message->show();
        m_finMessage.start(9000);
    }
    void annulerJet()
    {
        m_message->hide();
        const NoteAFaire n = m_derniere;
        NotesAFaire::remettre(n.cle);
        m_corbeille = NotesAFaire::jetees();
        for (int i = int(m_vols.size()) - 1; i >= 0; --i)
            if (m_vols[i].note.cle == n.cle) m_vols.removeAt(i);
        // elle ressort du panier, se défroisse et reprend sa place
        m_mur->recharger();
        for (int k = 0; k < m_pieces.size(); ++k) {
            Piece &x = m_pieces[k];
            if (x.note.cle != n.cle || !x.visible) continue;
            Vol v;
            v.note = x.note;
            v.image = dessinerNote(x.note, dpr());
            v.boule = boule(couleurPapier(x.note));
            v.depart = x.cible;
            v.angle = x.angle;
            v.arrivee = bouchePanier();
            v.c1 = v.depart + QPointF(0, -60);
            v.c2 = v.arrivee + QPointF(0, -190);
            v.duree = 0.62;
            v.retour = true;
            m_vols << v;
            x.visible = false;                       // montrée à la fin du vol
        }
        m_choc = 0;
        demarrer();
        update();
    }

private:
    MurNotes *m_mur;
    QList<Piece> m_pieces;
    QList<Vol> m_vols;
    QList<Epingle> m_epingles;
    QList<NoteJetee> m_corbeille;
    int m_filtre = -1, m_cachees = 0;
    bool m_etendu = false;

    QTimer m_minuteur, m_finMessage;
    QElapsedTimer m_horloge, m_temps;
    QPointer<CoucheVol> m_couche;
    QRectF m_zoneCouche;

    int m_survol = -1, m_choisie = -1;               // m_choisie : rang parmi les notes visibles (clavier)
    bool m_surCoche = false, m_surPanier = false, m_surBouche = false;
    double m_appel = 0, m_choc = 2;                  // panier : 0 -> 1 ouvert ; temps depuis la dernière boule

    QPointF m_appui;
    int m_appuiNote = -1;
    bool m_appuiCoche = false, m_appuiPanier = false;
    QList<QPair<qint64, QPointF>> m_gestes;          // dernières positions : vitesse du lancer
    bool m_tenue = false, m_deplacee = false;
    int m_tenueIndex = -1;
    QStringList m_ordreAvant;                        // ordre du mur quand la note a été attrapée
    QPointF m_souris, m_sourisAvant, m_prise, m_centreTenue, m_vitesseTenue;
    double m_angle = 0, m_vitesseAngle = 0, m_leve = 0;

    QString m_etatImages;
    QPixmap m_fond, m_panierFond, m_panierDevant, m_ombreLevee;
    QHash<QRgb, QPixmap> m_boules;

    QFrame *m_message = nullptr;
    QLabel *m_texteMessage = nullptr;
    QPushButton *m_annuler = nullptr, *m_suite = nullptr;
    NoteAFaire m_derniere;
};

// =============================================================================
//  Fenêtre d'une note perso (nouvelle ou modifiée)
// =============================================================================
namespace {

const char *const STYLE_FENETRE =
    "QDialog{background:#FAF6EF;font-family:'DS Manrope';}"
    "QLabel#titre{color:#13878A;font-family:'DS Playfair';font-size:22px;font-weight:bold;}"
    "QLabel#aide{color:#4B6461;font-size:12px;}"
    "QCheckBox{color:#16363A;font-size:13px;font-weight:600;}"
    "QDateEdit{background:white;color:#16363A;border:1px solid #DCD2C1;border-radius:10px;padding:0 10px;min-height:34px;font-size:13px;}"
    "QDateEdit:disabled{color:#8C918A;background:#F3EDE3;}"
    "QDateEdit::drop-down{border:none;width:24px;}"
    "QDateEdit::down-arrow{image:url(:/icons/chevron_bas.png);width:12px;height:12px;}";

bool editerNote(QWidget *parent, NoteAFaire &n)
{
    const bool nouvelle = n.cle.isEmpty();
    QDialog f(parent);
    f.setWindowTitle(nouvelle ? "Nouvelle note" : "Modifier la note");
    f.setStyleSheet(QString(STYLE_FENETRE) + Fenetre::styleBoutons());
    auto *v = new QVBoxLayout(&f);
    v->setContentsMargins(26, 22, 26, 20);
    v->setSpacing(12);
    auto *titre = new QLabel(nouvelle ? "Nouvelle note" : "Modifier la note");
    titre->setObjectName("titre");
    v->addWidget(titre);

    int papier = n.papier;
    auto *texte = new QPlainTextEdit;                // on écrit directement sur le papier choisi
    texte->setPlainText(n.titre);
    texte->setPlaceholderText("Par exemple : appeler le menuisier");
    texte->setFixedSize(340, 150);
    auto peindre = [texte](int k) {
        texte->setStyleSheet(QString("QPlainTextEdit{background:%1;color:#16363A;border:1px solid rgba(22,54,58,0.16);"
                                     "border-radius:4px;padding:14px;font-size:16px;font-weight:600;}")
                                 .arg(papiersPerso().value(k, papiersPerso().first()).name()));
    };
    peindre(papier);
    v->addWidget(texte);
    auto *reste = new QLabel;
    reste->setObjectName("aide");
    v->addWidget(reste);

    auto *couleurs = new QHBoxLayout;
    couleurs->setSpacing(10);
    auto *groupe = new QButtonGroup(&f);
    static const char *const noms[] = {"Papier blanc", "Papier jaune", "Papier pêche", "Papier rose", "Papier menthe", "Papier bleu"};
    for (int k = 0; k < papiersPerso().size(); ++k) {
        auto *b = new QPushButton;
        b->setCheckable(true);
        b->setChecked(k == papier);
        b->setFixedSize(34, 34);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(noms[k]);
        b->setAccessibleName(noms[k]);
        b->setStyleSheet(QString("QPushButton{background:%1;border:1px solid #C9B794;border-radius:6px;}"
                                 "QPushButton:hover{border:2px solid #5AA29B;}"
                                 "QPushButton:checked{border:3px solid #13878A;}").arg(papiersPerso()[k].name()));
        groupe->addButton(b, k);
        couleurs->addWidget(b);
    }
    couleurs->addStretch();
    QObject::connect(groupe, &QButtonGroup::idClicked, &f, [&papier, peindre](int k) { papier = k; peindre(k); });
    v->addLayout(couleurs);

    auto *ligneDate = new QHBoxLayout;
    auto *avecDate = new QCheckBox("Pour le");
    auto *date = new QDateEdit(n.echeance.isValid() ? n.echeance : QDate::currentDate().addDays(1));
    date->setCalendarPopup(true);
    date->setMinimumWidth(140);
    date->setDisplayFormat("dd/MM/yyyy");
    avecDate->setChecked(n.echeance.isValid());
    date->setEnabled(avecDate->isChecked());
    QObject::connect(avecDate, &QCheckBox::toggled, date, &QWidget::setEnabled);
    ligneDate->addWidget(avecDate);
    ligneDate->addWidget(date);
    ligneDate->addStretch();
    v->addLayout(ligneDate);
    v->addSpacing(4);

    auto *bas = new QHBoxLayout;
    auto *annuler = new QPushButton("Annuler");
    annuler->setProperty("role", "secondaire");
    auto *ok = new QPushButton(nouvelle ? "Épingler au mur" : "Enregistrer");
    ok->setProperty("role", "principal");
    ok->setDefault(true);
    for (QPushButton *b : {annuler, ok}) {
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumHeight(40);
    }
    bas->addStretch();
    bas->addWidget(annuler);
    bas->addWidget(ok);
    v->addLayout(bas);
    auto verifier = [texte, ok, reste] {
        const int l = int(texte->toPlainText().simplified().size());
        ok->setEnabled(l > 0 && l <= NotesAFaire::LONGUEUR_PERSO);
        reste->setText(l > NotesAFaire::LONGUEUR_PERSO ? QString("Trop long de %1 caractères").arg(l - NotesAFaire::LONGUEUR_PERSO)
                                                       : QString("Encore %1 caractères").arg(NotesAFaire::LONGUEUR_PERSO - l));
    };
    QObject::connect(texte, &QPlainTextEdit::textChanged, &f, verifier);
    verifier();
    QObject::connect(annuler, &QPushButton::clicked, &f, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &f, &QDialog::accept);
    texte->setFocus();
    texte->moveCursor(QTextCursor::End);
    if (f.exec() != QDialog::Accepted) return false;
    n.titre = texte->toPlainText();
    n.papier = papier;
    n.echeance = avecDate->isChecked() ? date->date() : QDate();
    return true;
}

} // namespace

// =============================================================================
//  MurNotes : filtres + mur
// =============================================================================
MurNotes::MurNotes(QWidget *parent) : QWidget(parent)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);

    // ---- filtres : la couleur de chaque pastille est celle de ses notes ----
    m_lyFiltres = new QHBoxLayout;
    m_lyFiltres->setSpacing(8);
    m_groupe = new QButtonGroup(this);
    for (int g = -1; g < NoteAFaire::NB_GENRES; ++g) {
        auto *b = new QPushButton;
        b->setCheckable(true);
        b->setChecked(g < 0);
        b->setCursor(Qt::PointingHandCursor);
        const QColor fond = g < 0 ? QColor("#F3EDE3") : papierDuGenre(NoteAFaire::Genre(g)).papier;
        const QColor encre = g < 0 ? QColor("#16363A") : papierDuGenre(NoteAFaire::Genre(g)).encre;
        b->setStyleSheet(QString("QPushButton{background:%1;color:%2;border:1px solid rgba(22,54,58,0.14);border-radius:16px;padding:0 14px;"
                                 "min-height:30px;font-family:'DS Manrope';font-size:12px;font-weight:700;}"
                                 "QPushButton:hover{border-color:%2;}"
                                 "QPushButton:checked{background:#0F6F74;color:white;border-color:#0F6F74;}")
                             .arg(fond.name(), encre.name()));
        m_groupe->addButton(b, g + 1);
        m_filtres << b;
        m_lyFiltres->addWidget(b);
    }
    m_lyFiltres->addStretch();
    v->addLayout(m_lyFiltres);

    m_autres = new QPushButton;
    m_autres->setCursor(Qt::PointingHandCursor);
    m_autres->setStyleSheet("QPushButton{background:transparent;color:#13878A;border:1px solid #DCD2C1;border-radius:12px;padding:0 18px;"
                            "min-height:34px;font-family:'DS Manrope';font-size:12px;font-weight:700;}"
                            "QPushButton:hover{background:#F3EDE3;}");
    m_toile = new ToileNotes(this);
    v->addWidget(m_toile);
    auto *dessous = new QWidget;                 // hauteur fixe : la page ne bouge pas quand le message arrive
    dessous->setFixedHeight(52);
    auto *h = new QHBoxLayout(dessous);
    h->setContentsMargins(0, 0, 0, 0);
    h->addWidget(m_autres);
    h->addStretch();
    h->addWidget(m_toile->message());
    v->addWidget(dessous);
    m_autres->hide();

    QObject::connect(m_groupe, &QButtonGroup::idClicked, this, [this](int id) {
        m_filtre = id - 1;
        m_toile->setFiltre(m_filtre);
    });
    QObject::connect(m_autres, &QPushButton::clicked, this, [this] { m_toile->basculerEtendu(); });
}

void MurNotes::recharger(bool rejouer, bool relire)
{
    m_toile->setNotes(relire ? NotesAFaire::lister() : m_toile->notes(), rejouer);
    majFiltres();
}

void MurNotes::majFiltres()
{
    int parGenre[NoteAFaire::NB_GENRES] = {};
    int urgentes = 0, total = 0;
    for (const NoteAFaire &n : m_toile->notes()) {
        ++parGenre[n.genre];
        ++total;
        if (n.urgence == NoteAFaire::Urgent) ++urgentes;
    }
    m_filtres[0]->setText(QString("Tout · %1").arg(total));
    for (int g = 0; g < NoteAFaire::NB_GENRES; ++g) {
        m_filtres[g + 1]->setText(QString("%1 · %2").arg(NotesAFaire::nomGenre(NoteAFaire::Genre(g))).arg(parGenre[g]));
        m_filtres[g + 1]->setVisible(parGenre[g] > 0 || m_filtre == g);
    }
    if (compte) compte(total, urgentes);
}

void MurNotes::nouvelleNote()
{
    NoteAFaire n;
    n.papier = 1;
    if (!editerNote(window(), n)) return;
    NotesAFaire::enregistrerPerso(n);
    if (m_filtre >= 0 && m_filtre != NoteAFaire::Perso) {   // sinon la nouvelle note serait cachée par le filtre
        m_filtre = -1;
        m_filtres[0]->setChecked(true);
        m_toile->setFiltre(-1);
    }
    recharger();
    m_toile->montrer(n.cle);
}

void MurNotes::modifierPerso(NoteAFaire n)
{
    if (!editerNote(window(), n)) return;
    NotesAFaire::enregistrerPerso(n);
    recharger();
}

// Le panier : notes jetées, à remettre au mur
void MurNotes::ouvrirCorbeille()
{
    QDialog f(window());
    f.setWindowTitle("Notes jetées");
    f.setStyleSheet(QString(STYLE_FENETRE) + Fenetre::styleBoutons()
                    + "QScrollArea,QWidget#liste{background:transparent;border:none;}"
                      "QFrame#ligne{background:white;border:1px solid #EAE2D5;border-radius:12px;}"
                      "QLabel#nom{color:#16363A;font-size:13px;font-weight:700;}"
                      "QLabel#reglee{color:#3F7A58;font-size:12px;font-weight:700;}");
    f.resize(560, 520);
    auto *v = new QVBoxLayout(&f);
    v->setContentsMargins(26, 22, 26, 20);
    v->setSpacing(10);
    auto *titre = new QLabel("Notes jetées");
    titre->setObjectName("titre");
    auto *aide = new QLabel("Elles restent ici 30 jours. Une fiche pas encore mise à jour garde sa note : vous pouvez la remettre au mur.");
    aide->setObjectName("aide");
    aide->setWordWrap(true);
    v->addWidget(titre);
    v->addWidget(aide);
    auto *zone = new QScrollArea;
    zone->setWidgetResizable(true);
    auto *liste = new QWidget;
    liste->setObjectName("liste");
    auto *vl = new QVBoxLayout(liste);
    vl->setContentsMargins(0, 4, 6, 4);
    vl->setSpacing(8);
    const QList<NoteJetee> jetees = NotesAFaire::jetees();
    if (jetees.isEmpty()) {
        auto *vide = new QLabel("Le panier est vide.");
        vide->setObjectName("aide");
        vide->setAlignment(Qt::AlignCenter);
        vl->addSpacing(60);
        vl->addWidget(vide);
    }
    for (const NoteJetee &j : jetees) {
        auto *ligne = new QFrame;
        ligne->setObjectName("ligne");
        auto *h = new QHBoxLayout(ligne);
        h->setContentsMargins(12, 10, 12, 10);
        h->setSpacing(12);
        auto *carre = new QLabel;
        carre->setFixedSize(30, 30);
        carre->setStyleSheet(QString("background:%1;border:1px solid rgba(22,54,58,0.14);border-radius:4px;")
                                 .arg((j.note.perso() ? papiersPerso().value(j.note.papier, papiersPerso().first())
                                                      : papierDuGenre(j.note.genre).papier).name()));
        auto *textes = new QVBoxLayout;
        textes->setSpacing(2);
        auto *nom = new QLabel;
        nom->setObjectName("nom");
        nom->setText(QFontMetrics(nom->font()).elidedText(j.note.titre, Qt::ElideRight, 270));
        nom->setToolTip(j.note.titre);
        const bool aujourdhui = j.date.date() == QDate::currentDate();
        QStringList infos{Langue::tr(NotesAFaire::nomGenre(j.note.genre))};
        if (!j.note.reference.isEmpty()) infos << j.note.reference;
        infos << (aujourdhui ? j.date.toString("HH:mm") : j.date.toString("dd/MM/yyyy"));
        auto *info = new QLabel(infos.join(" · "));
        info->setObjectName("aide");
        textes->addWidget(nom);
        textes->addWidget(info);
        h->addWidget(carre);
        h->addLayout(textes, 1);
        if (j.reglee) {
            auto *r = new QLabel("Fiche réglée");
            r->setObjectName("reglee");
            h->addWidget(r);
        } else {
            auto *b = new QPushButton("Remettre au mur");
            b->setProperty("role", "secondaire");
            b->setCursor(Qt::PointingHandCursor);
            b->setMinimumHeight(34);
            QObject::connect(b, &QPushButton::clicked, &f, [this, b, ligne, cle = j.note.cle] {
                NotesAFaire::remettre(cle);
                b->setEnabled(false);
                ligne->hide();
                recharger();
            });
            h->addWidget(b);
        }
        vl->addWidget(ligne);
    }
    vl->addStretch();
    zone->setWidget(liste);
    v->addWidget(zone, 1);
    auto *bas = new QHBoxLayout;
    auto *fermer = new QPushButton("Fermer");
    fermer->setProperty("role", "principal");
    fermer->setCursor(Qt::PointingHandCursor);
    fermer->setMinimumHeight(40);
    QObject::connect(fermer, &QPushButton::clicked, &f, &QDialog::accept);
    bas->addStretch();
    bas->addWidget(fermer);
    v->addLayout(bas);
    f.exec();
}
