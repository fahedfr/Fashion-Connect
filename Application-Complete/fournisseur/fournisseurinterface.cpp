// =============================================================================
//  MODULE FOURNISSEURS - partie GRAPHIQUE (interface)
//  Étoiles, page Fournisseurs, formulaire, statistiques, activité récente.
//  Toutes les requêtes SQL sont dans la partie métier : fournisseur.h / fournisseur.cpp.
// =============================================================================
#include "droits.h"   // droits d'accès selon le poste (module Paramètres)
#include "animations.h"   // v46 : onglets qui glissent, pages qui montent
#include "identifiant.h"
#include "pdfmaison.h"
#include "tableauimprimable.h"
#include "design.h"
#include "gabarit.h"
#include "confirmation.h"
#include "fournisseurinterface.h"
#ifdef AVEC_EMPLOYE
#include "employe.h"   // PointageRfid : port du lecteur RFID, à laisser de côté
#else
namespace PointageRfid { inline bool portReserve(const QString &) { return false; } }   // pas de lecteur RFID
#endif
#include <QElapsedTimer>
#include <QSerialPortInfo>
#include <QSerialPort>
#include "survolanneau.h"
#include "parametres/parametres.h"
#include <QToolTip>
#include "cartegps.h"
#include "fenetres.h"      // fenêtres de message communes (module Design)
#include "langue.h"   // module Langue : français / arabe
#include "fournisseur.h"
#include "ui_mainwindow.h"

#include <QResizeEvent>
#include <QTableWidgetItem>
#include <QCheckBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QPainter>
#include <QLineEdit>
#include <QMouseEvent>
#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QTableWidget>
#include <QMap>
#include <QVector>
#include <algorithm>
#include <QPainterPath>
#include <QtMath>
#include <QDate>
#include <QSignalBlocker>
#include <QComboBox>
#include <QMessageBox>
#include <functional>
#include <cmath>
#include <cstring>
#include <QFontMetrics>
#include <QDebug>
#include <QStandardPaths>
#include <QSaveFile>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QDesktopServices>
#include <QUrl>
#include <QPrinter>
#include <QPageSize>
#include <QPageLayout>
#include <QTextDocument>
#include <QDateTime>
#include <QSet>
#include <QRegularExpression>
#include <QRegularExpressionValidator>

// ---------------------------------------------------------------------------
// Star rating widget (declared in fournisseurinterface.h)
// ---------------------------------------------------------------------------
StarRating::StarRating(int rating, QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setFixedSize(sizeHint());
    setRating(rating);
}

QSize StarRating::sizeHint() const
{
    return QSize(kStars * kStarSize + (kStars - 1) * kGap, kStarSize + 2);
}

void StarRating::setRating(int rating)
{
    rating = qBound(0, rating, kStars);
    if (rating == m_rating)
        return;
    m_rating = rating;
    updateToolTip();
    update();
    emit ratingChanged(m_rating);
}

void StarRating::setReadOnly(bool readOnly)
{
    m_readOnly = readOnly;
    setCursor(readOnly ? Qt::ArrowCursor : Qt::PointingHandCursor);
}

// Pastille sobre avec les initiales du fournisseur (pétrole + papier), à la place des logos colorés
static QPixmap monogramme(const QString &nom, int taille)
{
    QString init;
    for (const QString &mot : nom.split(' ', Qt::SkipEmptyParts)) {
        if (!mot.isEmpty() && mot.at(0).isLetter()) init += mot.at(0).toUpper();
        if (init.size() == 2) break;
    }
    if (init.isEmpty()) init = "F";
    const qreal dpr = 2.0;
    QPixmap pm(qRound(taille * dpr), qRound(taille * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#E4EFEA"));
    p.drawEllipse(QRectF(0.5, 0.5, taille - 1, taille - 1));
    QFont f("DS Playfair");
    f.setPixelSize(qRound(taille * 0.42));
    f.setBold(true);
    p.setFont(f);
    p.setPen(QColor("#13878A"));
    p.drawText(QRectF(0, 0, taille, taille), Qt::AlignCenter, init);
    return pm;
}

void StarRating::updateToolTip()
{
    setToolTip(m_rating > 0 ? tr("%1 / 5").arg(m_rating) : tr("Non évalué"));
}

int StarRating::starAt(const QPoint &pos) const
{
    const int index = pos.x() / (kStarSize + kGap) + 1;
    return qBound(1, index, kStars);
}

void StarRating::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int shown = (m_hover > 0 && !m_readOnly) ? m_hover : m_rating;
    const double outer = kStarSize / 2.0;
    const double inner = outer * 0.45;

    Q_UNUSED(inner);
    for (int i = 0; i < kStars; ++i) {
        const QPointF c(i * (kStarSize + kGap) + outer, height() / 2.0);
        // une fleur à 8 pétales (motif du logo) par point d'évaluation
        QPainterPath fleur;
        Design::fleur(fleur, c, outer * 0.95);
        const bool filled = i < shown;
        p.setPen(QPen(filled ? QColor("#E2712B") : ModeSombre::bordure(QColor("#DCD2C1")), 1.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(filled ? QBrush(QColor("#E2712B")) : QBrush(ModeSombre::fond(QColor("#F3EDE3"))));   // vide : lin (pas de noir)
        p.drawPath(fleur);
        if (filled) {
            QPainterPath coeur;
            Design::fleur(coeur, c, outer * 0.40);
            p.setBrush(QColor("#FFFDF8"));
            p.setPen(Qt::NoPen);
            p.drawPath(coeur);
        }
    }
}

void StarRating::mouseMoveEvent(QMouseEvent *event)
{
    if (m_readOnly)
        return;
    const int h = starAt(event->pos());
    if (h != m_hover) {
        m_hover = h;
        update();
    }
}

void StarRating::mousePressEvent(QMouseEvent *event)
{
    if (m_readOnly || event->button() != Qt::LeftButton)
        return;
    const int clicked = starAt(event->pos());
    setRating(clicked == m_rating ? 0 : clicked);   // same star again = clear
}

void StarRating::leaveEvent(QEvent *)
{
    m_hover = 0;
    update();
}

// ---------------------------------------------------------------------------
// Small donut chart used by the "Répartition par type" card.
// ---------------------------------------------------------------------------
namespace {

class DonutWidget : public QWidget
{
public:
    struct Part { double value; QColor color; QString label; };

    explicit DonutWidget(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMouseTracking(true);
        setCursor(Qt::PointingHandCursor);
    }

    void setData(const QVector<Part> &parts, int total)
    {
        m_parts = parts;
        m_total = total;
        m_hover = -1;
        update();
    }

    // Click on the chart (opens the statistics, like the chart of the Commandes page).
    void setClic(std::function<void()> f) { m_clic = std::move(f); }
    // Centre : un autre texte que le total (ex. « 3,8 » et « sur 5 » pour l'évaluation)
    void setCentre(const QString &grand, const QString &petit) { m_centreGrand = grand; m_centrePetit = petit; update(); }

protected:
    static constexpr int kThickness = 15;
    static constexpr int kGrow = 5;     // extra thickness of the part under the mouse

    QRectF ring() const
    {
        const int side = qMin(width(), height()) - kThickness - kGrow - 2;
        return QRectF((width() - side) / 2.0, (height() - side) / 2.0, side, side);
    }

    double sum() const
    {
        double t = 0;
        for (const Part &part : m_parts) t += part.value;
        return t;
    }

    // Part under the mouse (-1 = none) : angle from 12 o'clock, clockwise, and distance from the centre.
    int partAt(const QPointF &pos) const
    {
        const double total = sum();
        if (total <= 0) return -1;
        const QRectF r = ring();
        const QPointF d = pos - r.center();
        const double dist = std::sqrt(d.x() * d.x() + d.y() * d.y());
        if (qAbs(dist - r.width() / 2.0) > kThickness / 2.0 + kGrow) return -1;
        double angle = std::atan2(d.x(), -d.y()) * 180.0 / M_PI;   // 0 = top, clockwise
        if (angle < 0) angle += 360.0;
        double start = 0;
        for (int i = 0; i < m_parts.size(); ++i) {
            start += m_parts[i].value / total * 360.0;
            if (angle < start) return i;
        }
        return m_parts.size() - 1;
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        const int h = partAt(e->position());
        if (h != m_hover) {
            m_hover = h;
            if (h >= 0) {
                const double total = sum();
                setToolTip(QString("%1 : %2 (%3%)").arg(m_parts[h].label)
                               .arg(int(m_parts[h].value)).arg(qRound(m_parts[h].value / total * 100)));
            } else {
                setToolTip("Cliquez pour voir les statistiques");
            }
            update();
        }
    }

    void leaveEvent(QEvent *) override
    {
        m_hover = -1;
        setToolTip("Cliquez pour voir les statistiques");
        update();
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && m_clic && rect().contains(e->position().toPoint()))
            m_clic();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        const QRectF r = ring();
        const double total = sum();

        if (total <= 0) {
            p.setPen(QPen(ModeSombre::fond(QColor("#E4EFEA")), kThickness));
            p.drawEllipse(r);
        } else {
            double start = 90.0 * 16;                              // 12 o'clock
            for (int i = 0; i < m_parts.size(); ++i) {
                const Part &part = m_parts[i];
                const double span = -(part.value / total) * 360.0 * 16;   // clockwise
                QColor c = part.color;
                if (m_hover >= 0 && m_hover != i)
                    c.setAlpha(110);                                // the other parts fade
                p.setPen(QPen(c, i == m_hover ? kThickness + kGrow : kThickness,
                              Qt::SolidLine, Qt::FlatCap));
                p.drawArc(r, int(start), int(span));
                start += span;
            }
        }

        // Centre : the total, or the part under the mouse
        const bool hov = m_hover >= 0 && m_hover < m_parts.size();
        p.setPen(hov ? (ModeSombre::actif() ? m_parts[m_hover].color.lighter(150) : m_parts[m_hover].color.darker(130)) : ModeSombre::texte(QColor("#13878A")));
        QFont f = font();
        f.setBold(true);
        f.setPixelSize(17);
        p.setFont(f);
        Langue::drawText(p, QRectF(0, height() / 2.0 - 22, width(), 22), Qt::AlignCenter,
                   hov ? QString::number(int(m_parts[m_hover].value))
                       : (m_centreGrand.isEmpty() ? QString::number(m_total) : m_centreGrand));
        f.setBold(false);
        f.setPixelSize(10);
        p.setFont(f);
        p.setPen(ModeSombre::texte(QColor("#1DA19F")));
        const QString sub = hov
            ? QString("%1 · %2%").arg(m_parts[m_hover].label).arg(qRound(m_parts[m_hover].value / total * 100))
            : (m_centrePetit.isEmpty() ? QString("fournisseurs") : m_centrePetit);
        const QRectF subRect(r.left() + 8, height() / 2.0, r.width() - 16, 16);
        Langue::drawText(p, subRect, Qt::AlignHCenter | Qt::AlignTop,
                   QFontMetrics(f).elidedText(sub, Qt::ElideRight, int(subRect.width())));
    }

private:
    QVector<Part> m_parts;
    int m_total = 0;
    int m_hover = -1;
    std::function<void()> m_clic;
    QString m_centreGrand, m_centrePetit;
};

// Wrap a widget in a transparent container so it can sit inside a table cell.
QWidget *cell(QWidget *content, Qt::Alignment align = Qt::AlignLeft | Qt::AlignVCenter,
              int left = 8)
{
    QWidget *box = new QWidget;
    box->setStyleSheet("QWidget { background: transparent; }");
    QHBoxLayout *l = new QHBoxLayout(box);
    l->setContentsMargins(left, 0, 4, 0);
    l->setSpacing(8);
    l->addWidget(content, 0, align);
    if (align & Qt::AlignLeft)
        l->addStretch();
    return box;
}

} // namespace

// ---------------------------------------------------------------------------
// Supplier data + "Voir les statistiques" dashboard.
// ---------------------------------------------------------------------------
namespace {

QVector<SupplierData> gSuppliers;   // rempli depuis Oracle (Fournisseur::lister)

// Supplier types (same list as the filter, the add form and the edit dialog).
QStringList supplierTypes()
{
    return {"Tissu", "Fil", "Coton", "Accessoires", "Matières premières", "Fournitures"};
}

QColor colorForType(const QString &type)
{
    if (type == "Tissu")              return QColor("#13878A");
    if (type == "Accessoires")        return QColor("#E2712B");
    if (type == "Fil")                return QColor("#5AA29B");
    if (type == "Matières premières") return QColor("#5AA29B");
    if (type == "Fournitures")        return QColor("#5AA29B");
    if (type == "Coton")              return QColor("#13878A");
    return QColor("#5AA29B");
}

// ---------------------------------------------------------------------------
// "Activité récente" : every add / edit / delete is logged in memory (gActivity) and in a small text
// file (activite_fournisseurs.json, last 5 actions), so the history is still there after the
// application is closed, and can be undone.
// ---------------------------------------------------------------------------
enum class ActKind { Added, Updated, Deleted };

struct ActivityEntry
{
    int id = 0;
    ActKind kind = ActKind::Added;
    SupplierData before;      // state before (Updated, Deleted)
    SupplierData after;       // state after (Added, Updated)
    int rating = 0;           // rating of a deleted supplier (restored by the undo)
    QDateTime time;
    QString user;             // who made the change (the account shown at the top right, e.g. "admin")
    bool undone = false;
};

QVector<ActivityEntry> gActivity;
QLabel *gUserLabel = nullptr;   // name of the logged-in account (labelNomCompte of the main window)
int gNextActivityId = 1;

// ---- history file : <application data folder>/activite_fournisseurs.json ----
constexpr int kActivityKept = 5;   // number of actions kept in the file (and shown on the page)

QString activityFilePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + "/activite_fournisseurs.json";
}

QJsonObject supplierToJson(const SupplierData &s)
{
    if (s.id.isEmpty())
        return QJsonObject();
    return QJsonObject{{"id", s.id}, {"name", s.name}, {"type", s.type}, {"contact", s.contact},
                       {"country", s.country}, {"status", s.status},
                       {"date", s.date.toString("yyyy-MM-dd")}};
}

SupplierData supplierFromJson(const QJsonObject &o)
{
    SupplierData s;
    if (o.isEmpty())
        return s;
    s.id      = o.value("id").toString();
    s.name    = o.value("name").toString();
    s.type    = o.value("type").toString();
    s.contact = o.value("contact").toString();
    s.country = o.value("country").toString();
    s.status  = o.value("status").toString();
    s.flag    = Fournisseur::drapeauPays(s.country);
    s.date    = QDate::fromString(o.value("date").toString(), "yyyy-MM-dd");
    return s;
}

// Writes the last 5 actions in the text file (called after every change of gActivity).
void saveActivityToFile()
{
    QJsonArray array;
    const int first = qMax(0, int(gActivity.size()) - kActivityKept);
    for (int i = first; i < gActivity.size(); ++i) {
        const ActivityEntry &e = gActivity[i];
        array.append(QJsonObject{
            {"action", e.kind == ActKind::Added ? "Ajout" : (e.kind == ActKind::Updated ? "Modification" : "Suppression")},
            {"avant", supplierToJson(e.before)},
            {"apres", supplierToJson(e.after)},
            {"evaluation", e.rating},
            {"date", e.time.toString(Qt::ISODate)},
            {"utilisateur", e.user},
            {"annulee", e.undone}});
    }
    QSaveFile file(activityFilePath());
    if (!file.open(QIODevice::WriteOnly)) {
        qWarning() << "activite_fournisseurs.json : écriture impossible :" << file.errorString();
        return;
    }
    file.write(QJsonDocument(array).toJson(QJsonDocument::Indented));
    file.commit();
}

// Reads the text file once, when the application starts. A missing or unreadable file = empty history.
void loadActivityFromFile()
{
    static bool loaded = false;
    if (loaded)
        return;
    loaded = true;

    QFile file(activityFilePath());
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonArray array = QJsonDocument::fromJson(file.readAll()).array();
    gActivity.clear();
    for (const QJsonValue &v : array) {
        const QJsonObject o = v.toObject();
        ActivityEntry e;
        e.id = gNextActivityId++;
        const QString action = o.value("action").toString();
        e.kind = action == "Ajout" ? ActKind::Added
               : (action == "Modification" ? ActKind::Updated : ActKind::Deleted);
        e.before = supplierFromJson(o.value("avant").toObject());
        e.after = supplierFromJson(o.value("apres").toObject());
        e.rating = o.value("evaluation").toInt();
        e.time = QDateTime::fromString(o.value("date").toString(), Qt::ISODate);
        e.user = o.value("utilisateur").toString();
        e.undone = o.value("annulee").toBool();
        gActivity.push_back(e);
    }
}

void logActivity(ActKind kind, const SupplierData &before, const SupplierData &after, int rating = 0)
{
    ActivityEntry e;
    e.id = gNextActivityId++;
    e.kind = kind;
    e.before = before;
    e.after = after;
    e.rating = rating;
    e.time = QDateTime::currentDateTime();
    e.user = gUserLabel ? gUserLabel->text().trimmed() : QString();
    if (e.user.isEmpty())
        e.user = "Admin";
    gActivity.push_back(e);
    saveActivityToFile();
}

QString relativeTime(const QDateTime &t)
{
    const qint64 s = t.secsTo(QDateTime::currentDateTime());
    if (s < 60)    return "À l'instant";
    if (s < 3600)  return QString("Il y a %1 min").arg(s / 60);
    if (s < 86400) return QString("Il y a %1 h").arg(s / 3600);
    return QString("Il y a %1 j").arg(s / 86400);
}

int supplierIndexById(const QString &id)
{
    for (int i = 0; i < gSuppliers.size(); ++i)
        if (gSuppliers[i].id == id)
            return i;
    return -1;
}

QString nextSupplierCode()
{
    int maxNumber = 0;
    for (const SupplierData &s : gSuppliers) {
        bool ok = false;
        const int n = s.id.mid(3).toInt(&ok);
        if (ok) maxNumber = qMax(maxNumber, n);
    }
    return QString("FOU%1").arg(maxNumber + 1, 3, 10, QChar('0'));
}

// Style of the Fournisseurs page : same values as the Commandes page (glass panels, font sizes,
// table). These rules are appended to the page style defined in mainwindow.ui (later rules win),
// so the shared .ui file does not have to be edited.
const QString kPageStyleExtra =
    "QFrame#cardTotal, QFrame#cardActive, QFrame#cardWaiting, QFrame#cardOrders,"
    " QFrame#supplierTableCard, QFrame#quickActionsCard, QFrame#distributionCard, QFrame#recentCard {"
    " background:rgba(255,255,255,0.82); border:1px solid rgba(255,255,255,0.95); border-radius:14px; }"
    "QLabel#pageTitleFourn { color:#13878A; font-family:'DS Playfair'; font-size:27px; font-weight:bold; background:transparent; }"
    "QLabel#pageSubtitleFourn { color:#4B6461; font-size:13px; background:transparent; }"
    "QLabel#statTitle1, QLabel#statTitle2, QLabel#statTitle3, QLabel#statTitle4 {"
    " color:#13878A; font-size:11px; font-weight:bold; background:transparent; border:none; }"
    "QLabel#statValue1, QLabel#statValue2, QLabel#statValue3, QLabel#statValue4 {"
    " color:#13878A; font-family:'DS Playfair'; font-size:22px; font-weight:bold; background:transparent; border:none; }"
    "QLabel#statEvolution1, QLabel#statEvolution2, QLabel#statEvolution3, QLabel#statEvolution4 {"
    " color:#4B6461; font-size:10px; background:transparent; border:none; }"
    "QLabel#supplierTableTitle, QLabel#quickTitle, QLabel#distributionTitle, QLabel#recentTitle {"
    " color:#13878A; font-size:13px; font-weight:bold; background:transparent; border:none; }"
    "QLabel#sortLabel, QLabel#tableFooter { color:#4B6461; font-size:11px; background:transparent; border:none; }"
    "QLineEdit#searchFournisseur, QComboBox { background:rgba(255,255,255,0.88); border:1px solid #EAE2D5;"
    " border-radius:6px; padding:0 10px; color:#4B6461; font-size:12px; }"
    "QLineEdit#searchFournisseur:focus { border:1px solid #13878A; }"
    "QComboBox QAbstractItemView { background:#FFFDF8; color:#4B6461; border:1px solid #EAE2D5;"
    " selection-background-color:#F3EDE3; selection-color:#13878A; outline:0; }"
    "QPushButton#btnAjouterFournisseur, QPushButton#quickAdd { background:#13878A; color:#FFFDF8; border:none;"
    " border-radius:7px; font-size:12px; font-weight:bold; }"
    "QPushButton#btnAjouterFournisseur:hover, QPushButton#quickAdd:hover { background:#13878A; }"
    "QPushButton#quickStats, QPushButton#quickExport { background:#FAF6EF; color:#13878A; border:none; border-radius:7px;"
    " font-size:11px; font-weight:600; }"
    "QPushButton#quickStats:hover, QPushButton#quickExport:hover { background:#F3EDE3; }"
    "QPushButton#btnPrev, QPushButton#btnNext { background:rgba(255,255,255,0.9); border:1px solid #EAE2D5; border-radius:6px; }"
    "QPushButton#btnPage1 { background:#13878A; color:#FFFDF8; border:none; border-radius:6px; font-size:12px; font-weight:bold; }"
    "QTableWidget#tableFournisseurs { background:rgba(255,255,255,0.55); alternate-background-color:transparent;"
    " border:none; border-radius:10px; color:#16363A; font-size:12px; outline:0; }"
    "QTableWidget#tableFournisseurs::item { padding-left:14px; border:none; border-bottom:1px solid #EAE2D5; }"
    "QTableWidget#tableFournisseurs::item:hover { background:#FAF6EF; }"
    "QTableWidget#tableFournisseurs::item:selected { background:#F3EDE3; color:#13878A; }"
    "QHeaderView { background:transparent; }"
    "QHeaderView::section { background:#F3EDE3; color:#16363A; border:none; padding:0 14px;"
    " font-size:11px; font-weight:bold; }";

// Style of the full-page "Nouveau fournisseur" form : copy of the style of the "Nouvelle commande" form.
const QString kAddFormStyle =
    "QFrame#formFournisseur{background:#FAF6EF;font-family:'DS Manrope';color:#16363A;font-size:13px;}"
    "QFrame#formFournisseur QLabel{background:transparent;border:none;}"
    "QFrame#enteteFormFour{background:#13878A;border:none;}"
    "QLabel#labelTitreFormFour{color:white;font-family:'DS Manrope'; font-size:24px;font-weight:bold;}"
    "QLabel#labelSousTitreFormFour{color:rgba(255,255,255,0.85);font-size:13px;}"
    "QLabel#labelNumeroFour{background:transparent;border:1.5px solid rgba(255,253,248,0.85);"
    "border-radius:23px;color:white;font-size:15px;font-weight:bold;}"
    "QFrame#carteInfosFour,QFrame#carteContactFour,QFrame#carteFormFour{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:16px;}"
    "QPushButton#btnAjoutTelFour,QPushButton#btnChercherCarteFour{background:#FFFDF8;color:#13878A;border:1px solid #EAE2D5;"
    "border-radius:10px;font-weight:700;font-size:13px;padding:0 16px;}"
    "QPushButton#btnAjoutTelFour:hover,QPushButton#btnChercherCarteFour:hover{border-color:#13878A;}"
    "QPushButton#btnSupprTel{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:10px;}"
    "QPushButton#btnSupprTel:hover{border-color:#B4432F;}"
    "QLabel[class=\"sectionFour\"]{color:#13878A;font-size:15px;font-weight:bold;}"
    "QLabel[class=\"champFour\"]{color:#4B6461;font-size:12px;font-weight:600;}"
    "QFrame#formFournisseur QComboBox,QFrame#formFournisseur QLineEdit{background:#FAF6EF;border:1px solid #EAE2D5;"
    "border-radius:10px;padding:6px 10px;color:#16363A;font-size:13px;selection-background-color:#13878A;selection-color:#FFFDF8;}"
    "QFrame#formFournisseur QComboBox:focus,QFrame#formFournisseur QLineEdit:focus{border:1.5px solid #13878A;background:white;}"
    "QFrame#formFournisseur QComboBox::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:30px;border:none;}"
    "QFrame#formFournisseur QComboBox::down-arrow{image:url(:/images/ic_chev_down.png);width:14px;height:14px;margin-right:10px;}"
    "QFrame#formFournisseur QComboBox QAbstractItemView{background:white;color:#16363A;border:1px solid #EAE2D5;outline:0;"
    "selection-background-color:#F3EDE3;selection-color:#13878A;}"
    "QFrame#piedFormFour{background:white;border:none;border-top:1px solid #EAE2D5;}"
    "QLabel#labelCaptionFour{color:#5AA29B;font-size:11px;font-weight:bold;}"
    "QLabel#labelValeurFour{color:#13878A;font-family:'DS Playfair'; font-size:24px;font-weight:bold;}"
    "QPushButton#btnAnnulerFour{background:white;color:#4B6461;border:1px solid #EAE2D5;border-radius:12px;font-weight:bold;font-size:14px;}"
    "QPushButton#btnAnnulerFour:hover{background:#F3EDE3;border:1px solid #DCD2C1;}"
    "QPushButton#btnEnregistrerFour{background:#13878A;"
    "color:white;border:none;border-radius:12px;font-weight:bold;font-size:14px;}"
    "QPushButton#btnEnregistrerFour:hover{background:#0F6F74;}";

// Explicit colours: without them the inputs follow the Windows dark theme (black fields).
const QString kFormStyle =
    "QLineEdit { background:#FFFDF8; border:1px solid #EAE2D5; border-radius:8px; padding:0 12px;"
    " color:#16363A; font-size:13px; selection-background-color:#13878A; selection-color:#FFFDF8; }"
    "QLineEdit:focus { border:1.5px solid #13878A; }"
    "QComboBox { background:#FFFDF8; border:1px solid #EAE2D5; border-radius:8px; padding:0 12px;"
    " color:#16363A; font-size:13px; }"
    "QComboBox::drop-down { border:none; width:30px; }"
    "QComboBox::down-arrow { image:url(:/images/ic_chev_down.png); width:14px; height:14px; }"
    "QComboBox QAbstractItemView { background:#FFFDF8; color:#16363A; border:1px solid #EAE2D5;"
    " selection-background-color:#F3EDE3; selection-color:#13878A; outline:0; }";


struct ChartItem
{
    QString label;
    double value;
    QString text;      // text shown at the end of a bar
    QColor color;
};

const QColor kPalette[] = {
    QColor("#13878A"), QColor("#E2712B"), QColor("#5AA29B"),
    QColor("#5AA29B"), QColor("#5AA29B"), QColor("#13878A")
};
const QColor kGold("#E2712B");

// Donut chart with a legend on the right.
class DonutChart : public QWidget
{
public:
    explicit DonutChart(const QVector<ChartItem> &items, QWidget *parent = nullptr)
        : QWidget(parent), m_items(items) { setMinimumHeight(200); setMouseTracking(true); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        double total = 0;
        for (const ChartItem &it : m_items)
            total += it.value;
        if (total <= 0)
            return;

        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        const int thickness = 24;
        const int side = qMax(60, qMin(height() - 24, width() / 2 - 24) - thickness);
        const QRectF r(16 + thickness / 2.0, (height() - side) / 2.0, side, side);

        double start = 90.0 * 16;                         // 12 o'clock
        for (const ChartItem &it : m_items) {
            if (it.value <= 0)
                continue;
            const double span = -it.value / total * 360.0 * 16;   // clockwise
            p.setPen(QPen(it.color, thickness, Qt::SolidLine, Qt::FlatCap));
            p.drawArc(r, int(start), int(span));
            start += span;
        }

        // Total in the middle.
        QFont f = font();
        f.setBold(true);
        f.setPixelSize(26);
        p.setFont(f);
        p.setPen(ModeSombre::texte(QColor("#13878A")));
        Langue::drawText(p, QRectF(r.left(), r.center().y() - 28, r.width(), 28), Qt::AlignCenter,
                   QString::number(int(total)));
        f.setBold(false);
        f.setPixelSize(11);
        p.setFont(f);
        p.setPen(ModeSombre::texte(QColor("#1DA19F")));
        Langue::drawText(p, QRectF(r.left(), r.center().y() + 2, r.width(), 16),
                   Qt::AlignHCenter | Qt::AlignTop, "fournisseurs");

        // Legend.
        f.setPixelSize(12);
        p.setFont(f);
        const int rowH = 24;
        const int x = int(r.right()) + thickness / 2 + 30;
        int y = (height() - int(m_items.size()) * rowH) / 2;
        for (const ChartItem &it : m_items) {
            p.setPen(Qt::NoPen);
            p.setBrush(it.color);
            p.drawEllipse(QRect(x, y + 7, 10, 10));
            p.setPen(ModeSombre::texte(QColor("#13878A")));
            const int pct = qRound(it.value / total * 100);
            Langue::drawText(p, QRect(x + 18, y, qMax(10, width() - x - 26), rowH),
                       Qt::AlignVCenter | Qt::AlignLeft,
                       QString("%1 : %2 (%3%)").arg(it.label).arg(int(it.value)).arg(pct));
            y += rowH;
        }
    }

    // survol : nom, nombre et pourcentage de la part
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const int thickness = 24;
        const int side = qMax(60, qMin(height() - 24, width() / 2 - 24) - thickness);
        const QRectF r(16 + thickness / 2.0, (height() - side) / 2.0, side, side);
        QList<double> valeurs;
        double total = 0;
        for (const ChartItem &it : std::as_const(m_items)) { valeurs << qMax(0.0, it.value); total += qMax(0.0, it.value); }
        const int i = SurvolAnneau::partSous(e->position(), r, thickness, valeurs);
        if (i >= 0)
            QToolTip::showText(e->globalPosition().toPoint(),
                               SurvolAnneau::texte(m_items[i].label, m_items[i].value, total, QStringLiteral("fournisseur(s)")), this);
        else
            QToolTip::hideText();
    }

private:
    QVector<ChartItem> m_items;
};

// Horizontal bar chart: label | bar | value text.
class BarChart : public QWidget
{
public:
    BarChart(const QVector<ChartItem> &items, double maxValue, QWidget *parent = nullptr)
        : QWidget(parent), m_items(items), m_max(maxValue)
    {
        setMinimumHeight(qMax(130, int(items.size()) * 30));
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (m_items.isEmpty() || m_max <= 0)
            return;

        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QFont f = font();
        f.setPixelSize(12);
        p.setFont(f);

        const int labelW = 130, valueW = 64, barH = 12;
        const int barX = labelW + 8;
        const int barW = qMax(20, width() - barX - valueW - 8);
        const int rowH = height() / int(m_items.size());

        for (int i = 0; i < m_items.size(); ++i) {
            const ChartItem &it = m_items[i];
            const int y = i * rowH;

            p.setPen(ModeSombre::texte(QColor("#13878A")));
            Langue::drawText(p, QRect(0, y, labelW, rowH), Qt::AlignVCenter | Qt::AlignLeft,
                       p.fontMetrics().elidedText(it.label, Qt::ElideRight, labelW));

            const QRectF track(barX, y + (rowH - barH) / 2.0, barW, barH);
            p.setPen(Qt::NoPen);
            p.setBrush(ModeSombre::fond(QColor("#E4EFEA")));
            p.drawRoundedRect(track, barH / 2.0, barH / 2.0);

            if (it.value > 0) {
                const double w = qMax(double(barH), barW * qMin(1.0, it.value / m_max));
                p.setBrush(it.color);
                p.drawRoundedRect(QRectF(track.left(), track.top(), w, barH), barH / 2.0, barH / 2.0);
            }

            p.setPen(ModeSombre::texte(QColor("#13878A")));
            Langue::drawText(p, QRect(barX + barW + 8, y, valueW, rowH), Qt::AlignVCenter | Qt::AlignLeft,
                       it.text);
        }
    }

private:
    QVector<ChartItem> m_items;
    double m_max;
};

// White rounded card with a title and some content.
QFrame *makeCard(const QString &title, QWidget *content)
{
    QFrame *card = new QFrame;
    card->setObjectName("statCard");
    card->setStyleSheet("QFrame#statCard { background: #FFFDF8; border: 1px solid #EAE2D5;"
                        " border-radius: 12px; }");
    QVBoxLayout *l = new QVBoxLayout(card);
    l->setContentsMargins(18, 14, 18, 14);
    l->setSpacing(8);
    QLabel *t = new QLabel(title);
    t->setStyleSheet("color: #13878A; font-size: 14px; font-weight: 700;"
                     " border: none; background: transparent;");
    l->addWidget(t);
    l->addWidget(content, 1);
    return card;
}

// Coloured number card (top row of the dashboard).
QFrame *makeKpi(const QString &title, const QString &value, const QString &bg, const QString &fg)
{
    QFrame *k = new QFrame;
    k->setObjectName("statKpi");
    k->setStyleSheet(QString("QFrame#statKpi { background: %1; border: none; border-radius: 12px; }").arg(bg));
    k->setMinimumHeight(88);
    QVBoxLayout *l = new QVBoxLayout(k);
    l->setContentsMargins(18, 10, 18, 10);
    l->setSpacing(0);
    QLabel *t = new QLabel(title);
    t->setStyleSheet(QString("color: %1; font-size: 13px; font-weight: 700;"
                             " border: none; background: transparent;").arg(fg));
    QLabel *v = new QLabel(value);
    v->setStyleSheet(QString("color: %1; font-family:'DS Playfair'; font-size: 30px; font-weight: 700;"
                             " border: none; background: transparent;").arg(fg));
    l->addWidget(t);
    l->addWidget(v);
    return k;
}

void openStatsDialog(QWidget *parent, QTableWidget *table)
{
    // ---- 1. Collect the data (names/types from the list, ratings live from the stars) ----
    struct Row { QString name, type, country, status; int rating; };
    QVector<Row> rows;
    for (int r = 0; r < table->rowCount(); ++r) {
        int supplierIndex = r;
        if (QTableWidgetItem *idItem = table->item(r, 1)) {
            const QVariant v = idItem->data(Qt::UserRole);
            if (v.isValid())
                supplierIndex = v.toInt();
        }

        QWidget *w = table->cellWidget(r, 7);
        StarRating *s = w ? w->findChild<StarRating *>() : nullptr;

        if (supplierIndex >= 0 && supplierIndex < gSuppliers.size()) {
            const SupplierData &supplier = gSuppliers[supplierIndex];
            rows.push_back(Row{supplier.name, supplier.type, supplier.country,
                               supplier.status, s ? s->rating() : 0});
        }
    }

    int active = 0, ratedCount = 0, ratingSum = 0;
    int distribution[6] = {0, 0, 0, 0, 0, 0};            // index = number of stars (0 = not rated)
    QStringList types, countries;
    QMap<QString, int> typeCount, typeRated, typeSum, countryCount;

    for (const Row &row : rows) {
        if (row.status == "Actif")
            ++active;
        if (!types.contains(row.type))
            types << row.type;
        if (!countries.contains(row.country))
            countries << row.country;
        ++typeCount[row.type];
        ++countryCount[row.country];
        ++distribution[row.rating];
        if (row.rating > 0) {
            ++ratedCount;
            ratingSum += row.rating;
            ++typeRated[row.type];
            typeSum[row.type] += row.rating;
        }
    }
    const int total = rows.size();
    const double average = ratedCount ? double(ratingSum) / ratedCount : 0.0;

    // ---- 2. Chart data ----
    QVector<ChartItem> typeItems, countryItems, typeRatingItems, distItems;
    int colorIndex = 0;
    for (const QString &t : types)
        typeItems.push_back(ChartItem{t, double(typeCount[t]), QString::number(typeCount[t]),
                          kPalette[colorIndex++ % 6]});

    int maxCountry = 1;
    colorIndex = 0;
    for (const QString &c : countries) {
        countryItems.push_back(ChartItem{c, double(countryCount[c]), QString::number(countryCount[c]),
                             kPalette[colorIndex++ % 6]});
        maxCountry = qMax(maxCountry, countryCount[c]);
    }

    for (const QString &t : types) {
        const double avg = typeRated[t] ? double(typeSum[t]) / typeRated[t] : 0.0;
        typeRatingItems.push_back(ChartItem{t, avg, avg > 0 ? QString::number(avg, 'f', 1) + " / 5" : QString("—"),
                                kGold});
    }
    std::sort(typeRatingItems.begin(), typeRatingItems.end(),
              [](const ChartItem &a, const ChartItem &b) { return a.value > b.value; });

    int maxDist = 1;
    for (int stars = 5; stars >= 0; --stars) {
        maxDist = qMax(maxDist, distribution[stars]);
        distItems.push_back(ChartItem{stars ? QString("%1 / 5").arg(stars) : QString("Non évalué"),
                          double(distribution[stars]), QString::number(distribution[stars]),
                          stars ? kGold : QColor("#C4ECE2")});
    }

    // Best rated suppliers (top 3, only those that have a rating).
    QVector<Row> ranked = rows;
    std::stable_sort(ranked.begin(), ranked.end(),
                     [](const Row &a, const Row &b) { return a.rating > b.rating; });
    QStringList best;
    for (const Row &row : ranked)
        if (row.rating > 0 && best.size() < 3)
            best << QString("%1 (%2 / 5)").arg(row.name).arg(row.rating);

    // ---- 3. Build the dialog ----
    QDialog dlg(parent);
    dlg.setWindowTitle("Statistiques des fournisseurs");
    dlg.resize(1020, 740);
    dlg.setStyleSheet("QDialog { background: #FAF6EF; }");

    QVBoxLayout *root = new QVBoxLayout(&dlg);
    root->setContentsMargins(24, 18, 24, 18);
    root->setSpacing(14);

    QLabel *title = new QLabel("Statistiques des fournisseurs");
    title->setStyleSheet("color: #13878A; font-family:'DS Playfair'; font-size: 26px; font-weight: 700; background: transparent;");
    QLabel *subtitle = new QLabel("Vue d'ensemble de vos fournisseurs : répartition, pays et évaluations.");
    subtitle->setStyleSheet("color: #4B6461; font-size: 13px; background: transparent;");
    root->addWidget(title);
    root->addWidget(subtitle);

    QHBoxLayout *kpis = new QHBoxLayout;
    kpis->setSpacing(14);
    kpis->addWidget(makeKpi("Total des fournisseurs", QString::number(total), "#E4EFEA", "#13878A"));
    kpis->addWidget(makeKpi("Fournisseurs actifs", QString::number(active), "#E4EFEA", "#5AA29B"));
    kpis->addWidget(makeKpi("En attente", QString::number(total - active), "#FBEADB", "#E2712B"));
    kpis->addWidget(makeKpi("Note moyenne",
                            ratedCount ? QString("%1 / 5").arg(average, 0, 'f', 1) : QString("—"),
                            "#F6EACB", "#C2861E"));
    root->addLayout(kpis);

    QGridLayout *grid = new QGridLayout;
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(14);
    grid->addWidget(makeCard("Répartition par type", new DonutChart(typeItems)), 0, 0);
    grid->addWidget(makeCard("Fournisseurs par pays", new BarChart(countryItems, maxCountry)), 0, 1);
    grid->addWidget(makeCard("Note moyenne par type", new BarChart(typeRatingItems, 5.0)), 1, 0);
    grid->addWidget(makeCard("Distribution des notes", new BarChart(distItems, maxDist)), 1, 1);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    root->addLayout(grid, 1);

    QLabel *bestLabel = new QLabel;
    bestLabel->setTextFormat(Qt::RichText);
    bestLabel->setStyleSheet("color: #13878A; font-size: 13px; background: transparent;");
    bestLabel->setText(best.isEmpty()
        ? QString("Aucun fournisseur évalué pour le moment.")
        : QString("<b>Meilleurs fournisseurs :</b> %1").arg(best.join(" · ")));
    root->addWidget(bestLabel);

    QPushButton *close = new QPushButton("Fermer");
    close->setCursor(Qt::PointingHandCursor);
    close->setMinimumSize(110, 36);
    close->setStyleSheet("QPushButton { background: #13878A; color: white; border: none;"
                         " border-radius: 8px; font-size: 13px; font-weight: 600; padding: 0 18px; }"
                         "QPushButton:hover { background: #13878A; }");
    QObject::connect(close, &QPushButton::clicked, &dlg, &QDialog::accept);
    QHBoxLayout *btnRow = new QHBoxLayout;
    btnRow->addStretch();
    btnRow->addWidget(close);
    root->addLayout(btnRow);

    dlg.exec();
}

} // namespace

Fournisseurs::Fournisseurs(QWidget *parent)
    : QWidget(parent)
{
}

// Les widgets de la page sont créés par MainWindow (mainwindow.ui) : on les relie ici.
void Fournisseurs::init(Ui::MainWindow *interfaceCommune)
{
    gUserLabel = interfaceCommune->labelNomCompte;   // read at every action : follows the account that is logged in
    ui = interfaceCommune;

    // Page style : the extra rules are added after the ones of mainwindow.ui (later rules win).
    setStyleSheet(styleSheet() + kPageStyleExtra);

    // Start on the suppliers page
    ui->stackedWidget->setCurrentWidget(ui->pageListeFournisseurs);

    // Header banner (same idea as the logo: keep proportions, rescale on resize).
    bannerPixmap = QPixmap(":/images/banner.png");
    ui->bannerLabel->installEventFilter(this);

    // Search icons inside the two search fields.
    ui->searchFournisseur->addAction(QIcon(":/images/ic_search.png"), QLineEdit::LeadingPosition);

    // Load the suppliers from Oracle (table FOURNISSEUR).
    reloadFromDb();
    setupFilters();
    applyCommandeLook();   // background, sizes and fonts of the Commandes page

    fillSupplierTable();
    fillActivity();

    // ------------------------------------------------------------------
    // Functional filters/search.
    // The search of the shared top bar (MainWindow) calls setSearchText().
    // ------------------------------------------------------------------
    connect(ui->searchFournisseur, &QLineEdit::textChanged, this,
            [this](const QString &) { refreshSupplierTable(); });

    connect(ui->filterType, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { refreshSupplierTable(); });

    connect(ui->filterPays, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { refreshSupplierTable(); });

    // Month + year filter (index 0 of each = no filter).
    connect(ui->filterDate, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { refreshSupplierTable(); });
    connect(m_yearCombo, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { refreshSupplierTable(); });

    // Nom (A-Z) = ascending, Nom (Z-A) = descending,
    // Plus récent = newest supplier date first, Évaluation = best rating first.
    connect(ui->sortCombo, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { refreshSupplierTable(); });

    // Top "Ajouter un fournisseur" button opens the prototype form.
    connect(ui->btnAjouterFournisseur, &QPushButton::clicked, this,
            [this] { showAddSupplierPage(); });

    // Quick action: add a supplier. Deletion is handled directly by the red trash
    // icon in each supplier row, so there is no separate destructive quick-action.
    connect(ui->quickAdd, &QPushButton::clicked, this,
            [this] { showAddSupplierPage(); });

    // "Voir les statistiques" opens the dashboard.
    connect(ui->quickExport, &QPushButton::clicked, this, [this] { exportPdf(); });
    connect(ui->quickStats, &QPushButton::clicked, this,
            [this] { openStatsDialog(this, ui->tableFournisseurs); });

    setupAddSupplierPage();
}


// "Ajouter un fournisseur" opens a full-page form on top of the list, exactly like
// "Nouvelle commande" on the Commandes page : gradient header with the code badge, white cards
// with 4 fields per row, and a footer bar with "Annuler" / "Enregistrer".
// =============================================================================
//  FORMULAIRE FOURNISSEUR (ajout ET modification) : une page entière, comme « Nouvel article »
//   - Société : nom, type, pays, statut
//   - Contact : e-mail (obligatoire) + autant de numéros que l'on veut (mobile, fixe, fax...)
//   - Localisation : adresse + carte GPS (clic sur la carte ou « Chercher sur la carte »)
// =============================================================================
namespace {
const QStringList kTypesTel = {"Mobile", "Fixe", "Fax", "WhatsApp"};

QFrame *carteFormFour(QWidget *parent, const QString &titre, QVBoxLayout **contenu)
{
    auto *carte = new QFrame(parent);
    carte->setObjectName("carteFormFour");
    auto *v = new QVBoxLayout(carte);
    v->setContentsMargins(24, 18, 24, 20);
    v->setSpacing(12);
    auto *t = new QLabel(titre, carte);
    t->setProperty("class", "sectionFour");
    v->addWidget(t);
    *contenu = v;
    return carte;
}

QLabel *champFour(const QString &texte, QWidget *parent)
{
    auto *l = new QLabel(texte, parent);
    l->setProperty("class", "champFour");
    return l;
}

// « +216 71234567 (Fixe) » -> type, indicatif, numéro
void lireTelephone(const QString &t, QString &type, QString &indicatif, QString &numero)
{
    QString reste = t.trimmed();
    type = "Mobile";
    static const QRegularExpression reType("\\(([^)]*)\\)\\s*$");
    const auto m = reType.match(reste);
    if (m.hasMatch()) { type = m.captured(1).trimmed(); reste = reste.left(m.capturedStart()).trimmed(); }
    indicatif = "+216";
    for (const PhoneRule &r : kPhoneRules)
        if (reste.startsWith(r.dial)) { indicatif = r.dial; reste = reste.mid(int(strlen(r.dial))); break; }
    numero = reste;
    numero.remove(QRegularExpression("\\D"));
}
}

// Une ligne de téléphone : [type] [indicatif] [numéro] [×]
void Fournisseurs::ajouterLigneTelephone(const QString &telephone)
{
    if (!m_listeTel) return;
    QString type, indicatif, numero;
    lireTelephone(telephone, type, indicatif, numero);

    auto *ligne = new QWidget(m_listeTel->parentWidget());
    ligne->setObjectName("ligneTelFour");
    auto *h = new QHBoxLayout(ligne);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(8);
    auto *cType = new QComboBox(ligne);
    cType->setObjectName("telType");
    cType->addItems(kTypesTel);
    if (!kTypesTel.contains(type)) cType->addItem(type);
    cType->setCurrentText(type);
    cType->setFixedWidth(130);
    auto *cInd = new QComboBox(ligne);
    cInd->setObjectName("telIndicatif");
    for (const PhoneRule &r : kPhoneRules) cInd->addItem(r.dial);
    cInd->setCurrentText(indicatif);
    cInd->setFixedWidth(100);
    auto *num = new QLineEdit(numero, ligne);
    num->setObjectName("telNumero");
    num->setValidator(new QRegularExpressionValidator(QRegularExpression("\\d{0,15}"), num));
    num->setPlaceholderText("Numéro");
    auto *suppr = new QPushButton(ligne);
    suppr->setObjectName("btnSupprTel");
    suppr->setIcon(QIcon(":/icons/c_trash.png"));
    suppr->setIconSize(QSize(16, 16));
    suppr->setFixedSize(38, 38);
    suppr->setCursor(Qt::PointingHandCursor);
    suppr->setToolTip("Retirer ce numéro");
    for (QWidget *w : {static_cast<QWidget *>(cType), static_cast<QWidget *>(cInd), static_cast<QWidget *>(num)})
        w->setFixedHeight(38);
    h->addWidget(cType);
    h->addWidget(cInd);
    h->addWidget(num, 1);
    h->addWidget(suppr);
    m_listeTel->addWidget(ligne);
    connect(suppr, &QPushButton::clicked, this, [this, ligne] {
        if (m_listeTel->count() <= 1) {   // on garde toujours au moins une ligne
            if (auto *e = ligne->findChild<QLineEdit *>("telNumero")) e->clear();
            return;
        }
        m_listeTel->removeWidget(ligne);
        ligne->deleteLater();
    });
}

void Fournisseurs::setupAddSupplierPage()
{
    if (m_form)
        return;

    m_form = new QFrame(this);
    m_form->setObjectName("formFournisseur");
    m_form->setStyleSheet(kAddFormStyle);
    m_form->hide();
    auto *racine = new QVBoxLayout(m_form);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(0);

    // ---- en-tête (même bandeau que « Nouvel article ») ----
    auto *entete = new QFrame(m_form);
    entete->setObjectName("enteteFormFour");
    entete->setFixedHeight(92);
    auto *he = new QHBoxLayout(entete);
    he->setContentsMargins(36, 14, 32, 14);
    auto *titres = new QVBoxLayout;
    titres->setSpacing(4);
    auto *titre = new QLabel("Nouveau fournisseur", entete);
    titre->setObjectName("labelTitreFormFour");
    auto *sousTitre = new QLabel("Renseignez la société, ses numéros, son e-mail et sa localisation.", entete);
    sousTitre->setObjectName("labelSousTitreFormFour");
    titres->addWidget(titre);
    titres->addWidget(sousTitre);
    he->addLayout(titres, 1);
    auto *badge = new QLabel(nextSupplierCode(), entete);
    badge->setObjectName("labelNumeroFour");
    badge->setAlignment(Qt::AlignCenter);
    badge->setFixedSize(170, 46);
    he->addWidget(badge, 0, Qt::AlignVCenter);
    racine->addWidget(entete);

    // ---- contenu (défile si la fenêtre est petite) ----
    auto *defile = new QScrollArea(m_form);
    defile->setObjectName("defileFormFour");
    defile->setWidgetResizable(true);
    defile->setFrameShape(QFrame::NoFrame);
    defile->setStyleSheet("QScrollArea#defileFormFour{background:transparent;border:none;}");
    auto *contenu = new QWidget;
    contenu->setObjectName("contenuFormFour");
    contenu->setStyleSheet("QWidget#contenuFormFour{background:transparent;}");
    defile->setWidget(contenu);
    defile->viewport()->setAutoFillBackground(false);
    auto *vc = new QVBoxLayout(contenu);
    vc->setContentsMargins(36, 24, 36, 24);
    vc->setSpacing(16);
    racine->addWidget(defile, 1);

    // carte 1 : la société
    QVBoxLayout *v1;
    QFrame *carteSociete = carteFormFour(contenu, "Société", &v1);
    auto *g1 = new QGridLayout;
    g1->setHorizontalSpacing(16);
    g1->setVerticalSpacing(6);
    auto *nom = new QLineEdit(carteSociete);
    nom->setObjectName("addNameEdit");
    nom->setPlaceholderText("Ex : Textiles du Sahel");
    auto *type = new QComboBox(carteSociete);
    type->setObjectName("addTypeCombo");
    type->addItems(supplierTypes());
    auto *pays = new QComboBox(carteSociete);
    pays->setObjectName("addCountryCombo");
    pays->addItems({"Tunisie", "France", "Chine"});
    auto *statut = new QComboBox(carteSociete);
    statut->setObjectName("addStatusCombo");
    statut->addItems({"Actif", "En attente"});
    g1->addWidget(champFour("Nom de la société *", carteSociete), 0, 0);
    g1->addWidget(champFour("Type", carteSociete), 0, 1);
    g1->addWidget(champFour("Pays", carteSociete), 0, 2);
    g1->addWidget(champFour("Statut", carteSociete), 0, 3);
    g1->addWidget(nom, 1, 0);
    g1->addWidget(type, 1, 1);
    g1->addWidget(pays, 1, 2);
    g1->addWidget(statut, 1, 3);
    g1->setColumnStretch(0, 2);
    for (int c = 1; c < 4; ++c) g1->setColumnStretch(c, 1);
    for (QWidget *w : {static_cast<QWidget *>(nom), static_cast<QWidget *>(type), static_cast<QWidget *>(pays),
                       static_cast<QWidget *>(statut)})
        w->setFixedHeight(40);
    v1->addLayout(g1);
    vc->addWidget(carteSociete);

    // carte 2 : contact (e-mail obligatoire + plusieurs numéros)
    QVBoxLayout *v2;
    QFrame *carteContact = carteFormFour(contenu, "Contact", &v2);
    auto *hContact = new QHBoxLayout;
    hContact->setSpacing(24);
    auto *colMail = new QVBoxLayout;
    colMail->setSpacing(6);
    colMail->addWidget(champFour("E-mail *", carteContact));
    auto *email = new QLineEdit(carteContact);
    email->setObjectName("addEmailEdit");
    email->setPlaceholderText("contact@societe.tn");
    email->setFixedHeight(40);
    colMail->addWidget(email);
    colMail->addStretch();
    auto *colTel = new QVBoxLayout;
    colTel->setSpacing(6);
    colTel->addWidget(champFour("Téléphones * (au moins un)", carteContact));
    auto *boiteTel = new QWidget(carteContact);
    boiteTel->setObjectName("boiteTelFour");
    boiteTel->setStyleSheet("QWidget#boiteTelFour{background:transparent;}");
    m_listeTel = new QVBoxLayout(boiteTel);
    m_listeTel->setContentsMargins(0, 0, 0, 0);
    m_listeTel->setSpacing(8);
    colTel->addWidget(boiteTel);
    auto *ajoutTel = new QPushButton("+  Ajouter un numéro", carteContact);
    ajoutTel->setObjectName("btnAjoutTelFour");
    ajoutTel->setCursor(Qt::PointingHandCursor);
    ajoutTel->setFixedHeight(36);
    colTel->addWidget(ajoutTel, 0, Qt::AlignLeft);
    hContact->addLayout(colMail, 1);
    hContact->addLayout(colTel, 1);
    v2->addLayout(hContact);
    vc->addWidget(carteContact);
    connect(ajoutTel, &QPushButton::clicked, this, [this] { ajouterLigneTelephone(QString()); });

    // carte 3 : localisation GPS
    QVBoxLayout *v3;
    QFrame *carteLoc = carteFormFour(contenu, "Localisation", &v3);
    auto *aide = new QLabel("Le plus fiable : dans Google Maps, clic droit sur l'endroit du fournisseur, cliquez sur les chiffres "
                            "(ex. 36.7512, 10.2234) puis collez-les ici, ou collez le lien Google Maps. Vous pouvez aussi "
                            "écrire l'adresse (recherche en Tunisie) ou cliquer directement sur la carte.", carteLoc);
    aide->setProperty("class", "champFour");
    aide->setWordWrap(true);
    v3->addWidget(aide);
    auto *hAdr = new QHBoxLayout;
    hAdr->setSpacing(8);
    auto *adresse = new QLineEdit(carteLoc);
    adresse->setObjectName("addAdresseEdit");
    adresse->setPlaceholderText("Adresse, lien Google Maps ou position (ex. 36.7512, 10.2234)");
    adresse->setFixedHeight(40);
    auto *chercher = new QPushButton("Chercher sur la carte", carteLoc);
    chercher->setObjectName("btnChercherCarteFour");
    chercher->setCursor(Qt::PointingHandCursor);
    chercher->setFixedHeight(40);
    hAdr->addWidget(adresse, 1);
    hAdr->addWidget(chercher);
    v3->addLayout(hAdr);
    m_carteForm = new CarteGps(carteLoc);
    m_carteForm->setChoixPossible(true);
    m_carteForm->setMinimumHeight(300);
    v3->addWidget(m_carteForm);
    auto *coords = new QLabel("Aucune position choisie", carteLoc);
    coords->setObjectName("labelCoordsFour");
    coords->setProperty("class", "champFour");
    v3->addWidget(coords);
    vc->addWidget(carteLoc);
    vc->addStretch();

    m_carteForm->brancherSuggestions(adresse);   // adresses proposées pendant la frappe
    connect(chercher, &QPushButton::clicked, this, [this, adresse] { m_carteForm->chercherAdresse(adresse->text()); });
    connect(adresse, &QLineEdit::returnPressed, this, [this, adresse] { m_carteForm->chercherAdresse(adresse->text()); });
    connect(m_carteForm, &CarteGps::positionChoisie, this, [coords](double lat, double lon) {
        coords->setText(QString("Position GPS : %1, %2").arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6));
    });
    connect(m_carteForm, &CarteGps::adresseTrouvee, this, [adresse](const QString &texte) {
        double la, lo;   // un lien ou des chiffres collés sont remplacés par l'adresse écrite
        const QString t = adresse->text().trimmed();
        if (t.isEmpty() || t.startsWith("http", Qt::CaseInsensitive) || CarteGps::lirePosition(t, la, lo)) adresse->setText(texte);
    });
    connect(m_carteForm, &CarteGps::rechercheEchouee, this, [this](const QString &msg) {
        Fenetre::information(this, "Localisation", msg);
    });

    // ---- pied : Annuler / Enregistrer (comme « Nouvel article ») ----
    auto *pied = new QFrame(m_form);
    pied->setObjectName("piedFormFour");
    pied->setFixedHeight(86);
    auto *hp = new QHBoxLayout(pied);
    hp->setContentsMargins(36, 12, 32, 12);
    auto *colP = new QVBoxLayout;
    colP->setSpacing(2);
    auto *caption = new QLabel("FOURNISSEUR", pied);
    caption->setObjectName("labelCaptionFour");
    auto *valeur = new QLabel("—", pied);
    valeur->setObjectName("labelValeurFour");
    colP->addWidget(caption);
    colP->addWidget(valeur);
    hp->addLayout(colP, 1);
    auto *annuler = new QPushButton("Annuler", pied);
    annuler->setObjectName("btnAnnulerFour");
    annuler->setCursor(Qt::PointingHandCursor);
    annuler->setFixedSize(130, 48);
    auto *enregistrer = new QPushButton("Enregistrer le fournisseur", pied);
    enregistrer->setObjectName("btnEnregistrerFour");
    enregistrer->setCursor(Qt::PointingHandCursor);
    enregistrer->setFixedSize(240, 48);
    hp->addWidget(annuler);
    hp->addSpacing(10);
    hp->addWidget(enregistrer);
    racine->addWidget(pied);

    connect(nom, &QLineEdit::textChanged, this, [valeur](const QString &t) {
        const QString shown = t.trimmed().isEmpty() ? QString("—") : t.trimmed();
        valeur->setText(QFontMetrics(valeur->font()).elidedText(shown, Qt::ElideRight, 460));
    });
    connect(annuler, &QPushButton::clicked, this, [this] { hideAddSupplierForm(); });
    connect(enregistrer, &QPushButton::clicked, this, [this] { enregistrerFormulaire(); });

    // le pays choisit l'indicatif proposé pour les nouveaux numéros
    connect(pays, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int i) {
        if (!m_listeTel || i < 0) return;
        for (int k = 0; k < m_listeTel->count(); ++k)
            if (auto *w = m_listeTel->itemAt(k)->widget())
                if (auto *e = w->findChild<QLineEdit *>("telNumero"); e && e->text().isEmpty())
                    if (auto *c = w->findChild<QComboBox *>("telIndicatif")) c->setCurrentIndex(i);
    });

    placeAddForm();
}

// Remplit le formulaire : vide (nouveau) ou avec le fournisseur à modifier
void Fournisseurs::remplirFormulaire(const SupplierData *s)
{
    setupAddSupplierPage();
    m_editId = s ? s->id : QString();
    auto edit = [this](const char *n) { return m_form->findChild<QLineEdit *>(n); };
    auto combo = [this](const char *n) { return m_form->findChild<QComboBox *>(n); };
    edit("addNameEdit")->setText(s ? s->name : QString());
    edit("addEmailEdit")->setText(s ? Fournisseur::emailDe(s->contact) : QString());
    edit("addAdresseEdit")->setText(s ? s->adresse : QString());
    combo("addTypeCombo")->setCurrentIndex(s ? qMax(0, combo("addTypeCombo")->findText(s->type)) : 0);
    combo("addCountryCombo")->setCurrentIndex(s ? qMax(0, combo("addCountryCombo")->findText(s->country)) : 0);
    combo("addStatusCombo")->setCurrentIndex(s ? qMax(0, combo("addStatusCombo")->findText(s->status)) : 0);

    while (m_listeTel->count() > 0) {
        QLayoutItem *it = m_listeTel->takeAt(0);
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }
    const QStringList tels = s ? Fournisseur::telephonesDe(s->contact) : QStringList();
    if (tels.isEmpty()) ajouterLigneTelephone(QString());
    for (const QString &t : tels) ajouterLigneTelephone(t);

    if (s && s->aPosition()) {
        m_carteForm->setPosition(s->latitude, s->longitude, true);
        m_form->findChild<QLabel *>("labelCoordsFour")
            ->setText(QString("Position GPS : %1, %2").arg(s->latitude, 0, 'f', 6).arg(s->longitude, 0, 'f', 6));
    } else {
        m_carteForm->effacerPosition();
        m_carteForm->centrerSur(36.8065, 10.1815, 7);   // la Tunisie entière
        m_form->findChild<QLabel *>("labelCoordsFour")->setText("Aucune position choisie : cliquez sur la carte.");
    }

    m_form->findChild<QLabel *>("labelTitreFormFour")->setText(s ? "Modifier le fournisseur" : "Nouveau fournisseur");
    m_form->findChild<QLabel *>("labelNumeroFour")->setText(s ? s->id : nextSupplierCode());
    m_form->findChild<QPushButton *>("btnEnregistrerFour")
        ->setText(s ? "Enregistrer les modifications" : "Enregistrer le fournisseur");
}

void Fournisseurs::enregistrerFormulaire()
{
    auto edit = [this](const char *n) { return m_form->findChild<QLineEdit *>(n); };
    auto combo = [this](const char *n) { return m_form->findChild<QComboBox *>(n); };
    const QString nom = edit("addNameEdit")->text().trimmed();
    const QString email = edit("addEmailEdit")->text().trimmed();
    if (nom.isEmpty()) {
        Fenetre::warning(this, "Informations manquantes", "Écrivez le nom de la société.");
        edit("addNameEdit")->setFocus();
        return;
    }
    if (email.isEmpty() || !Fournisseur::emailValide(email)) {
        Fenetre::warning(this, "E-mail obligatoire",
                         "L'e-mail du fournisseur est obligatoire et doit être valide.\nExemple : nom@societe.tn");
        edit("addEmailEdit")->setFocus();
        return;
    }
    QStringList tels;
    for (int k = 0; k < m_listeTel->count(); ++k) {
        QWidget *w = m_listeTel->itemAt(k)->widget();
        if (!w) continue;
        const QString num = w->findChild<QLineEdit *>("telNumero")->text().trimmed();
        if (num.isEmpty()) continue;
        const QString ind = w->findChild<QComboBox *>("telIndicatif")->currentText();
        for (const PhoneRule &r : kPhoneRules)
            if (ind == r.dial && num.size() != r.digits) {
                Fenetre::warning(this, "Téléphone invalide",
                                 QString("Le numéro %1 doit contenir %2 chiffres pour %3 (%4).")
                                     .arg(num).arg(r.digits).arg(r.country, r.dial));
                w->findChild<QLineEdit *>("telNumero")->setFocus();
                return;
            }
        const QString typeTel = w->findChild<QComboBox *>("telType")->currentText();
        tels << QString("%1 %2 (%3)").arg(ind, num, typeTel);
    }
    if (tels.isEmpty()) {
        Fenetre::warning(this, "Téléphone obligatoire", "Ajoutez au moins un numéro de téléphone.");
        return;
    }
    const QString contact = Fournisseur::composerContact(email, tels);
    if (contact.size() > 400) {
        Fenetre::warning(this, "Trop de numéros", "La liste des numéros est trop longue (400 caractères au plus).");
        return;
    }
    const QString paysTexte = combo("addCountryCombo")->currentText();
    const QString adresse = edit("addAdresseEdit")->text().trimmed();
    const double lat = m_carteForm->aPosition() ? m_carteForm->latitude() : qQNaN();
    const double lon = m_carteForm->aPosition() ? m_carteForm->longitude() : qQNaN();

    QString dbErr;
    if (m_editId.isEmpty()) {
        // ---- ajout ----
        SupplierData nouveau{nextSupplierCode(), nom, combo("addTypeCombo")->currentText(), contact, paysTexte,
                             combo("addStatusCombo")->currentText(), Fournisseur::drapeauPays(paysTexte),
                             QDate::currentDate()};
        nouveau.adresse = adresse;
        nouveau.latitude = lat;
        nouveau.longitude = lon;
        if (!Fournisseur::ajouter(nouveau, 0, &dbErr)) {
            Fenetre::warning(this, "Oracle", "Le fournisseur n'a pas été enregistré.\n\n" + dbErr);
            return;
        }
        QString errLoc;
        if ((!adresse.isEmpty() || nouveau.aPosition())
            && !Fournisseur::modifierLocalisation(nouveau.id, adresse, lat, lon, &errLoc))
            Fenetre::warning(this, "Localisation", "Le fournisseur est enregistré, mais pas sa localisation.\n\n" + errLoc);
        gSuppliers.push_back(nouveau);
        m_ratings.push_back(0);
        logActivity(ActKind::Added, SupplierData(), nouveau);
        rebuildYearFilter();
        ui->filterType->setCurrentIndex(0);
        ui->filterPays->setCurrentIndex(0);
        ui->filterDate->setCurrentIndex(0);
        if (m_yearCombo) m_yearCombo->setCurrentIndex(0);
        ui->sortCombo->setCurrentIndex(0);
        ui->searchFournisseur->clear();
        hideAddSupplierForm();
        refreshSupplierTable();
        fillActivity();
        Fenetre::information(this, "Fournisseur ajouté", nom + " a été ajouté à la liste.");
        return;
    }

    // ---- modification ----
    const int index = int(std::find_if(gSuppliers.begin(), gSuppliers.end(),
                                       [&](const SupplierData &s) { return s.id == m_editId; }) - gSuppliers.begin());
    if (index < 0 || index >= gSuppliers.size()) { hideAddSupplierForm(); return; }
    const SupplierData avant = gSuppliers[index];
    SupplierData apres = avant;
    apres.name = nom;
    apres.contact = contact;
    apres.type = combo("addTypeCombo")->currentText();
    apres.country = paysTexte;
    apres.status = combo("addStatusCombo")->currentText();
    apres.flag = Fournisseur::drapeauPays(paysTexte);
    apres.adresse = adresse;
    apres.latitude = lat;
    apres.longitude = lon;
    if (!Fournisseur::modifier(apres, &dbErr)) {
        Fenetre::warning(this, "Oracle", "La modification n'a pas été enregistrée.\n\n" + dbErr);
        return;
    }
    QString errLoc;
    if (!Fournisseur::modifierLocalisation(apres.id, adresse, lat, lon, &errLoc)
        && (!adresse.isEmpty() || apres.aPosition()))
        Fenetre::warning(this, "Localisation", "Les informations sont enregistrées, mais pas la localisation.\n\n" + errLoc);
    gSuppliers[index] = apres;
    if (avant.name != apres.name || avant.contact != apres.contact || avant.type != apres.type
        || avant.country != apres.country || avant.status != apres.status)
        logActivity(ActKind::Updated, avant, apres);
    hideAddSupplierForm();
    refreshSupplierTable();
    fillActivity();
    if (m_fiche && m_fiche->isVisible()) viewSupplier(apres.id);   // la fiche ouverte se met à jour
}

void Fournisseurs::placeAddForm()
{
    if (m_form) m_form->setGeometry(0, 0, width(), height());
    if (m_fiche) m_fiche->setGeometry(0, 0, width(), height());
}

void Fournisseurs::showAddSupplierPage()
{
    remplirFormulaire(nullptr);
    placeAddForm();
    m_form->show();
    m_form->raise();
    if (QLineEdit *name = m_form->findChild<QLineEdit *>("addNameEdit"))
        name->setFocus();
}

void Fournisseurs::hideAddSupplierForm()
{
    if (m_form)
        m_form->hide();
}

// « Imprimer » : même page que « Imprimer le catalogue » des produits (aperçu à gauche, réglages à droite,
// PDF / PNG / imprimante). Contenu : la liste telle qu'elle est affichée (filtres et tri) ou tous les fournisseurs.
void Fournisseurs::exportPdf()
{
    if (m_modeAchats) {   // page des achats : on imprime une étape d'un achat (ou la liste des achats)
        imprimerAchats();
        return;
    }
    auto *contenu = new QComboBox;
    contenu->addItem("Fournisseurs affichés (filtres actuels)");
    contenu->addItem("Tous les fournisseurs");

    auto creer = [this, contenu](QString *resume) -> std::shared_ptr<ProduitInterface::DocumentImprimable> {
        QStringList filtres;
        QList<int> indices;
        if (contenu->currentIndex() == 0) {
            indices = QList<int>(m_visibleSupplierIndices.begin(), m_visibleSupplierIndices.end());
            if (!ui->searchFournisseur->text().trimmed().isEmpty())
                filtres << QString("recherche « %1 »").arg(ui->searchFournisseur->text().trimmed());
            if (ui->filterType->currentIndex() > 0)  filtres << "type : " + ui->filterType->currentText();
            if (ui->filterPays->currentIndex() > 0)  filtres << "pays : " + ui->filterPays->currentText();
            if (ui->filterDate->currentIndex() > 0)  filtres << "mois : " + ui->filterDate->currentText();
            if (m_yearCombo && m_yearCombo->currentIndex() > 0) filtres << "année : " + m_yearCombo->currentText();
        } else {
            for (int i = 0; i < gSuppliers.size(); ++i)
                indices << i;
        }

        QList<TableauImprimable::Colonne> colonnes = {{"ID", 7}, {"Société", 18}, {"Type", 11}, {"Contact", 26},
                                                      {"Pays", 10}, {"Statut", 10}, {"Note", 8, true},
                                                      {"Ajouté le", 11}};
        QList<TableauImprimable::Ligne> lignes;
        int actifs = 0, notes = 0, totalNotes = 0;
        for (int idx : indices) {
            const SupplierData &f = gSuppliers[idx];
            const int note = idx < m_ratings.size() ? m_ratings[idx] : 0;
            if (f.status == "Actif") ++actifs;
            if (note > 0) { ++notes; totalNotes += note; }
            QStringList contact;
            if (!Fournisseur::emailDe(f.contact).isEmpty())
                contact << Fournisseur::emailDe(f.contact);
            contact << Fournisseur::telephonesDe(f.contact);
            lignes << TableauImprimable::Ligne{
                {Identifiant::formater("FOU", f.id), QColor("#13878A"), true},
                {f.name, QColor(), true},
                {f.type},
                {contact.join("\n")},
                {f.country},
                {f.status, f.status == "Actif" ? QColor("#13878A") : QColor("#B9561A"), true},
                {note > 0 ? QString("%1 / 5").arg(note) : QString("—")},
                {f.date.isValid() ? f.date.toString("dd/MM/yyyy") : QString("—")}};
        }
        const int n = int(lignes.size());
        const QString moyenne = notes > 0 ? QString::number(double(totalNotes) / notes, 'f', 1) + " / 5" : "—";
        QString infos = QString("Édité le %1   ·   %2 fournisseur(s)")
                            .arg(QDate::currentDate().toString("dd/MM/yyyy")).arg(n);
        if (!filtres.isEmpty())
            infos += "   ·   " + filtres.join(" · ");
        auto doc = std::make_shared<TableauImprimable>(
            "Liste des fournisseurs", "Dar el san3aa  ·  Atelier de confection — achats et fournisseurs", infos,
            colonnes, lignes,
            QString("Résumé : %1 fournisseur(s) · %2 actif(s) · %3 en attente · note moyenne %4")
                .arg(n).arg(actifs).arg(n - actifs).arg(moyenne));
        *resume = QString("<b>%1 fournisseur(s)</b> · %2 page(s) A4<br>Contacts, pays, statut et évaluation.")
                      .arg(n).arg(doc->nombrePages());
        return doc;
    };
    ouvrirImpressionListe(this, "Imprimer la liste des fournisseurs",
                          "Aperçu de la liste, nombre d'exemplaires et format : PDF, PNG ou imprimante.",
                          QString("%1 fournisseur(s)").arg(gSuppliers.size()),
                          {ProduitInterface::creerChamp("Contenu", contenu)}, creer, "fournisseurs_dar_el_san3aa");
}

// Chrono Arduino (à la fin de ce fichier) : accès à la liste chargée depuis Oracle
QVector<SupplierData> &fournisseursCharges() { return gSuppliers; }

// =============================================================================
//  FICHE FOURNISSEUR (œil) : coordonnées, carte GPS + Google Maps, historique des achats
// =============================================================================
namespace {
QString montantFiche(double v) { return QLocale(QLocale::French).toString(v, 'f', 3) + " DT"; }

QFrame *carteFiche(QWidget *parent, const QString &titre, QVBoxLayout **contenu)
{
    auto *carte = new QFrame(parent);
    carte->setObjectName("carteFormFour");
    auto *v = new QVBoxLayout(carte);
    v->setContentsMargins(24, 18, 24, 20);
    v->setSpacing(10);
    auto *t = new QLabel(titre, carte);
    t->setProperty("class", "sectionFour");
    v->addWidget(t);
    *contenu = v;
    return carte;
}

// une ligne « libellé  valeur » de la fiche
void ligneFiche(QGridLayout *g, int ligne, const QString &libelle, QWidget *valeur)
{
    auto *l = new QLabel(libelle);
    l->setProperty("class", "champFour");
    l->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    l->setMinimumWidth(120);
    g->addWidget(l, ligne, 0, Qt::AlignTop);
    g->addWidget(valeur, ligne, 1);
}

QLabel *valeurFiche(const QString &texte)
{
    auto *v = new QLabel(texte);
    v->setObjectName("valeurFicheFour");
    v->setWordWrap(true);
    v->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse);
    v->setOpenExternalLinks(true);
    return v;
}

QPushButton *boutonFiche(const QString &texte, bool principal, QWidget *parent)
{
    auto *b = new QPushButton(texte, parent);
    b->setCursor(Qt::PointingHandCursor);
    b->setFixedHeight(40);
    b->setMinimumWidth(120);
    b->setStyleSheet(principal
        ? "QPushButton{background:#13878A;color:#FFFDF8;border:none;border-radius:10px;font-weight:700;font-size:13px;padding:0 18px;}"
          "QPushButton:hover{background:#0F6F74;}QPushButton:disabled{background:#C9D6D2;color:#FFFDF8;}"
        : "QPushButton{background:#FFFDF8;color:#13878A;border:1px solid #EAE2D5;border-radius:10px;font-weight:700;font-size:13px;padding:0 18px;}"
          "QPushButton:hover{border-color:#13878A;}QPushButton:disabled{color:#A9B9B5;border-color:#F3EDE3;}");
    return b;
}
}

void Fournisseurs::viewSupplier(const QString &supplierId)
{
    const auto it = std::find_if(gSuppliers.cbegin(), gSuppliers.cend(),
                                 [&](const SupplierData &s) { return s.id == supplierId; });
    if (it == gSuppliers.cend())
        return;
    const SupplierData f = *it;
    const int index = int(it - gSuppliers.cbegin());
    const int note = index < m_ratings.size() ? m_ratings[index] : 0;

    // la fiche est refaite à chaque ouverture (données toujours à jour)
    if (m_fiche) m_fiche->deleteLater();
    m_fiche = new QFrame(this);
    m_fiche->setObjectName("formFournisseur");
    m_fiche->setStyleSheet(kAddFormStyle + "QLabel#valeurFicheFour{color:#16363A;font-size:13px;font-weight:600;}"
                           "QLabel#valeurFicheFour a{color:#13878A;}");
    auto *racine = new QVBoxLayout(m_fiche);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(0);

    // ---- en-tête ----
    auto *entete = new QFrame(m_fiche);
    entete->setObjectName("enteteFormFour");
    entete->setFixedHeight(92);
    auto *he = new QHBoxLayout(entete);
    he->setContentsMargins(36, 14, 32, 14);
    he->setSpacing(10);
    auto *titres = new QVBoxLayout;
    titres->setSpacing(4);
    auto *titre = new QLabel(f.name, entete);
    titre->setObjectName("labelTitreFormFour");
    auto *sous = new QLabel(QString("Fiche fournisseur  ·  %1  ·  %2  ·  %3").arg(f.id, f.type, f.status), entete);
    sous->setObjectName("labelSousTitreFormFour");
    titres->addWidget(titre);
    titres->addWidget(sous);
    he->addLayout(titres, 1);
    auto *retour = boutonFiche("Retour à la liste", false, entete);
    auto *modifier = boutonFiche("Modifier", false, entete);
    he->addWidget(retour);
    he->addWidget(modifier);
    racine->addWidget(entete);
    connect(retour, &QPushButton::clicked, this, [this] { if (m_fiche) m_fiche->hide(); });
    connect(modifier, &QPushButton::clicked, this, [this, supplierId] { editSupplier(supplierId); });

    auto *defile = new QScrollArea(m_fiche);
    defile->setObjectName("defileFormFour");
    defile->setWidgetResizable(true);
    defile->setFrameShape(QFrame::NoFrame);
    defile->setStyleSheet("QScrollArea#defileFormFour{background:transparent;border:none;}");
    auto *contenu = new QWidget;
    contenu->setObjectName("contenuFormFour");
    contenu->setStyleSheet("QWidget#contenuFormFour{background:transparent;}");
    defile->setWidget(contenu);
    defile->viewport()->setAutoFillBackground(false);
    auto *vc = new QVBoxLayout(contenu);
    vc->setContentsMargins(36, 24, 36, 24);
    vc->setSpacing(16);
    racine->addWidget(defile, 1);

    // ---- ligne 1 : coordonnées | localisation ----
    auto *ligne1 = new QHBoxLayout;
    ligne1->setSpacing(16);
    QVBoxLayout *vCoord;
    QFrame *carteCoord = carteFiche(contenu, "Coordonnées", &vCoord);
    carteCoord->setMinimumWidth(380);
    auto *g = new QGridLayout;
    g->setHorizontalSpacing(14);
    g->setVerticalSpacing(10);
    int r = 0;
    ligneFiche(g, r++, "Société", valeurFiche(f.name));
    ligneFiche(g, r++, "Type", valeurFiche(f.type));
    ligneFiche(g, r++, "Pays", valeurFiche(f.country));
    ligneFiche(g, r++, "Statut", valeurFiche(f.status));
    auto *eval = new StarRating(note);
    eval->setReadOnly(true);
    ligneFiche(g, r++, "Évaluation", eval);
    const QString email = Fournisseur::emailDe(f.contact);
    ligneFiche(g, r++, "E-mail", valeurFiche(email.isEmpty() ? QString("—")
                                                            : QString("<a href='mailto:%1'>%1</a>").arg(email.toHtmlEscaped())));
    QStringList tels;
    for (const QString &t : Fournisseur::telephonesDe(f.contact)) {
        QString chiffres = t;
        chiffres.remove(QRegularExpression("\\([^)]*\\)")).remove(' ');
        tels << QString("<a href='tel:%1'>%2</a>").arg(chiffres, t.toHtmlEscaped());
    }
    ligneFiche(g, r++, tels.size() > 1 ? "Téléphones" : "Téléphone", valeurFiche(tels.isEmpty() ? QString("—") : tels.join("<br>")));
    ligneFiche(g, r++, "Adresse", valeurFiche(f.adresse.isEmpty() ? QString("—") : f.adresse.toHtmlEscaped()));
    if (f.aPosition())
        ligneFiche(g, r++, "GPS", valeurFiche(QString("%1, %2").arg(f.latitude, 0, 'f', 6).arg(f.longitude, 0, 'f', 6)));
    ligneFiche(g, r++, "Fournisseur depuis", valeurFiche(f.date.isValid() ? f.date.toString("dd/MM/yyyy") : QString("—")));
    g->setColumnStretch(1, 1);
    vCoord->addLayout(g);
    vCoord->addStretch();
    ligne1->addWidget(carteCoord, 2);

    QVBoxLayout *vLoc;
    QFrame *carteLoc = carteFiche(contenu, "Localisation", &vLoc);
    // On peut placer le fournisseur directement ici : chercher l'adresse ou cliquer sur la carte,
    // puis « Enregistrer cette position ». Les boutons Google Maps marchent dès qu'il y a une épingle.
    auto *hAdr = new QHBoxLayout;
    hAdr->setSpacing(10);
    auto *adresseFiche = new QLineEdit(f.adresse, carteLoc);
    adresseFiche->setPlaceholderText("Adresse, lien Google Maps ou position (ex. 36.7512, 10.2234)");
    adresseFiche->setFixedHeight(40);
    auto *chercherFiche = boutonFiche("Chercher sur la carte", false, carteLoc);
    hAdr->addWidget(adresseFiche, 1);
    hAdr->addWidget(chercherFiche);
    vLoc->addLayout(hAdr);
    auto *carte = new CarteGps(carteLoc);
    carte->setChoixPossible(true);
    carte->setMinimumHeight(300);
    vLoc->addWidget(carte, 1);
    auto *info = new QLabel(carteLoc);
    info->setProperty("class", "champFour");
    info->setWordWrap(true);
    vLoc->addWidget(info);
    auto *hBoutons = new QHBoxLayout;
    hBoutons->setSpacing(10);
    auto *itin = boutonFiche("Itinéraire avec Google Maps", true, carteLoc);
    auto *voir = boutonFiche("Voir sur Google Maps", false, carteLoc);
    auto *garder = boutonFiche("Enregistrer cette position", false, carteLoc);
    garder->hide();
    hBoutons->addWidget(itin);
    hBoutons->addWidget(voir);
    hBoutons->addWidget(garder);

    // position courante de l'épingle (partagée par les boutons)
    auto pos = std::make_shared<QPointF>(qQNaN(), qQNaN());
    auto majBoutons = [=] {
        const bool ok = !qIsNaN(pos->x());
        itin->setEnabled(ok);
        voir->setEnabled(ok);
    };
    if (f.aPosition()) {
        *pos = QPointF(f.latitude, f.longitude);
        carte->setPosition(f.latitude, f.longitude, true);
        info->setText("Cliquez sur « Itinéraire avec Google Maps » pour être guidée jusqu'au fournisseur. "
                      "Pour corriger l'emplacement, cliquez au bon endroit sur la carte.");
    } else {
        info->setText("Pas encore de localisation : collez la position ou le lien copié de Google Maps (ou écrivez l'adresse) "
                      "puis « Chercher sur la carte », ou cliquez sur la carte ; ensuite « Enregistrer cette position ».");
        if (!f.adresse.isEmpty()) carte->chercherAdresse(f.adresse);
    }
    majBoutons();

    connect(itin, &QPushButton::clicked, this, [pos] {
        QDesktopServices::openUrl(QUrl(CarteGps::lienItineraire(pos->x(), pos->y())));
    });
    connect(voir, &QPushButton::clicked, this, [pos] {
        QDesktopServices::openUrl(QUrl(CarteGps::lienCarte(pos->x(), pos->y())));
    });
    auto chercher = [carte, adresseFiche] {
        if (!adresseFiche->text().trimmed().isEmpty()) carte->chercherAdresse(adresseFiche->text().trimmed());
    };
    carte->brancherSuggestions(adresseFiche);   // adresses proposées pendant la frappe
    connect(chercherFiche, &QPushButton::clicked, this, chercher);
    connect(adresseFiche, &QLineEdit::returnPressed, this, chercher);
    connect(adresseFiche, &QLineEdit::textEdited, this, [garder] { garder->show(); });
    connect(carte, &CarteGps::positionChoisie, this, [=](double lat, double lon) {
        *pos = QPointF(lat, lon);
        majBoutons();
        garder->show();
        info->setText(QString("Nouvelle position : %1, %2  ·  cliquez sur « Enregistrer cette position » pour la garder.")
                          .arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6));
    });
    connect(carte, &CarteGps::adresseTrouvee, this, [adresseFiche](const QString &texte) {
        double la, lo;   // un lien ou des chiffres collés sont remplacés par l'adresse écrite
        const QString t = adresseFiche->text().trimmed();
        if (t.isEmpty() || t.startsWith("http", Qt::CaseInsensitive) || CarteGps::lirePosition(t, la, lo)) adresseFiche->setText(texte);
    });
    connect(carte, &CarteGps::rechercheEchouee, this, [info](const QString &msg) { info->setText(msg); });
    const QString code = f.id;
    connect(garder, &QPushButton::clicked, this, [=] {
        QString err;
        const QString adr = adresseFiche->text().trimmed();
        if (!Fournisseur::modifierLocalisation(code, adr, pos->x(), pos->y(), &err)) {
            Fenetre::information(this, "Localisation", "La position n'a pas pu être enregistrée.\n" + err);
            return;
        }
        for (SupplierData &s : gSuppliers)
            if (s.id == code) { s.adresse = adr; s.latitude = pos->x(); s.longitude = pos->y(); }
        garder->hide();
        info->setText("Position enregistrée. « Itinéraire avec Google Maps » vous guide jusqu'au fournisseur.");
    });
    hBoutons->addStretch();
    vLoc->addLayout(hBoutons);
    ligne1->addWidget(carteLoc, 3);
    vc->addLayout(ligne1);

    // ---- ligne 2 : historique des achats chez ce fournisseur ----
    QVBoxLayout *vHist;
    QFrame *carteHist = carteFiche(contenu, "Historique des achats", &vHist);
    QList<DemandeAchat> achats;
    for (const DemandeAchat &d : DemandeAchat::lister())
        if (d.fournisseur.compare(f.name, Qt::CaseInsensitive) == 0 && d.statut != "Brouillon") achats << d;
    std::sort(achats.begin(), achats.end(), [](const DemandeAchat &a, const DemandeAchat &b) { return a.date > b.date; });
    double total = 0, aPayer = 0;
    for (const DemandeAchat &d : achats) {
        if (d.statut == "Refusée") continue;
        total += d.total();
        if (d.statut == "Reçue" && !d.payee) aPayer += d.total();
    }
    auto *resume = new QLabel(contenu);
    resume->setWordWrap(true);
    resume->setStyleSheet("color:#16363A;font-size:13px;");
    resume->setText(achats.isEmpty()
        ? QString("Vous n'avez encore rien acheté chez ce fournisseur.")
        : QString("Vous avez acheté <b>%1 fois</b> chez ce fournisseur, dernier achat le <b>%2</b>  ·  "
                  "total <b>%3</b>  ·  reste à payer <b style='color:%4'>%5</b>")
              .arg(achats.size()).arg(achats.first().date.date().toString("dd/MM/yyyy"), montantFiche(total),
                   aPayer > 0 ? "#B4432F" : "#3F7A58", montantFiche(aPayer)));
    vHist->addWidget(resume);
    if (!achats.isEmpty()) {
        auto *table = new QTableWidget(achats.size(), 7, carteHist);
        table->setHorizontalHeaderLabels({"N°", "Date", "Articles", "Total", "Statut", "Paiement", "Document"});
        table->verticalHeader()->hide();
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionMode(QAbstractItemView::NoSelection);
        table->setFocusPolicy(Qt::NoFocus);
        table->setShowGrid(false);
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
        table->verticalHeader()->setDefaultSectionSize(44);
        table->setStyleSheet("QTableWidget{background:#FFFDF8;border:none;color:#16363A;font-size:12px;}"
                             "QHeaderView::section{background:#F3EDE3;color:#13878A;border:none;padding:8px;font-weight:700;}"
                             "QTableWidget::item{border-bottom:1px solid #F3EDE3;padding:4px 8px;}");
        for (int i = 0; i < achats.size(); ++i) {
            const DemandeAchat &d = achats[i];
            QStringList articles;
            for (const LigneAchat &l : d.lignes) articles << l.article;
            QString paiement = "—";
            if (d.statut == "Reçue") paiement = d.payee ? "Payée le " + d.datePaiement.toString("dd/MM/yyyy") : QString("À payer");
            const QString cellules[6] = {d.numero, d.date.date().toString("dd/MM/yyyy"), articles.join(", "),
                                         montantFiche(d.total()), d.statut, paiement};
            for (int c = 0; c < 6; ++c) table->setItem(i, c, new QTableWidgetItem(cellules[c]));
            if (d.statut == "Reçue")
                table->item(i, 5)->setForeground(QColor(d.payee ? "#3F7A58" : "#B4432F"));
            QString typeDoc = "da", texteDoc = "Demande";
            if (d.statut == "Reçue") { typeDoc = "fa"; texteDoc = "Facture"; }
            else if (d.statut == "Acceptée") { typeDoc = "bc"; texteDoc = "Bon de commande"; }
            auto *doc = new QPushButton(texteDoc);
            doc->setCursor(Qt::PointingHandCursor);
            doc->setStyleSheet("QPushButton{background:#FFFDF8;color:#13878A;border:1px solid #EAE2D5;border-radius:8px;"
                               "font-weight:700;font-size:12px;padding:4px 12px;}QPushButton:hover{border-color:#13878A;}");
            const QString numero = d.numero;
            connect(doc, &QPushButton::clicked, this, [this, typeDoc, numero] {
                if (typeDoc == "da") imprimerDemandeAchat(numero);
                else ouvrirDocumentAchat(typeDoc, numero);
            });
            auto *boite = new QWidget;
            auto *hb = new QHBoxLayout(boite);
            hb->setContentsMargins(4, 4, 4, 4);
            hb->addWidget(doc);
            table->setCellWidget(i, 6, boite);
        }
        table->setMinimumHeight(qMin(420, 46 + achats.size() * 44));
        vHist->addWidget(table);
    }
    vc->addWidget(carteHist);
    vc->addStretch();

    placeAddForm();
    m_fiche->show();
    m_fiche->raise();
}

// « Modifier » (crayon de la liste ou bouton de la fiche) : même page que « Ajouter un fournisseur »
void Fournisseurs::editSupplier(const QString &supplierId)
{
    const auto it = std::find_if(gSuppliers.cbegin(), gSuppliers.cend(),
                                 [&](const SupplierData &s) { return s.id == supplierId; });
    if (it == gSuppliers.cend())
        return;
    const SupplierData copie = *it;
    remplirFormulaire(&copie);
    placeAddForm();
    m_form->show();
    m_form->raise();
}

void Fournisseurs::deleteSupplier(const QString &supplierId)
{
    if (!Droits::exiger(this, "fournisseur", Droits::Supprimer)) return;
    const auto it = std::find_if(gSuppliers.begin(), gSuppliers.end(),
                                 [&](const SupplierData &s) { return s.id == supplierId; });
    if (it == gSuppliers.end())
        return;

    const QString name = it->name;
    if (!Confirmation::supprimer(this, "le fournisseur", name)) return;
    QString dbErr;
    if (!Fournisseur::supprimer(supplierId, &dbErr)) {
        Fenetre::warning(this, "Suppression impossible", dbErr);
        return;
    }

    const int index = int(it - gSuppliers.begin());
    const SupplierData removed = gSuppliers[index];
    const int removedRating = index < m_ratings.size() ? m_ratings[index] : 0;
    gSuppliers.removeAt(index);
    if (index < m_ratings.size())
        m_ratings.removeAt(index);
    logActivity(ActKind::Deleted, removed, SupplierData(), removedRating);

    refreshSupplierTable();
    fillActivity();
}

void Fournisseurs::fillSupplierTable()
{
    QTableWidget *table = ui->tableFournisseurs;

    // Ratings are stored in m_ratings, so filtering/sorting does not reset stars.

    // Table/header configuration.
    table->setColumnCount(9);
    const int rowH = 58, headH = 40;   // e-mail et numéros sur deux lignes : des lignes plus hautes, plus aérées
    table->verticalHeader()->setDefaultSectionSize(rowH);
    table->horizontalHeader()->setFixedHeight(headH);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->setMinimumWidth(0);   // the table follows the window (no horizontal scrolling)
    table->setFocusPolicy(Qt::NoFocus);

    QHeaderView *header = table->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::Fixed);
    header->setSectionResizeMode(2, QHeaderView::Stretch);
    header->setSectionResizeMode(4, QHeaderView::Fixed);
    // petit écran : l'e-mail prend le juste nécessaire, le nom garde le reste (il était coupé)
    auto largeurContact = [table] {
        const int l = table->viewport()->width();
        const int voulu = l < 1200 ? 164 : l * 28 / 100;
        const bool serre = l < 1200;
        if (table->columnWidth(4) == voulu) return;
        table->setColumnWidth(4, voulu);
        table->setColumnWidth(3, serre ? 128 : 140);
        table->setColumnWidth(5, serre ? 88 : 110);
    };
    connect(header, &QHeaderView::geometriesChanged, table, largeurContact);
    QTimer::singleShot(0, table, largeurContact);
    // plus de cases à cocher (la suppression se fait sur la ligne) : la place va aux autres colonnes
    table->setColumnWidth(0, 0);
    table->setColumnHidden(0, true);
    table->setColumnWidth(1, 96);
    table->setColumnWidth(3, 140);
    table->setColumnWidth(5, 110);
    table->setColumnWidth(6, 100);
    table->setColumnWidth(7, 120);
    table->setColumnWidth(8, Gabarit::LARGEUR_ACTIONS);   // même colonne Actions partout

    const QString checkStyle =
        "QCheckBox { background: transparent; }"
        "QCheckBox::indicator { width: 16px; height: 16px; border: 1.5px solid #5AA29B;"
        "  border-radius: 3px; background: #FFFDF8; }"
        "QCheckBox::indicator:checked { background: #13878A; border-color: #13878A;"
        "  image: url(:/images/ic_check_white.png); }";

    // Header "select all" is created only once.
    if (!headerCheck) {
        headerCheck = new QCheckBox(header->viewport());
        headerCheck->setStyleSheet(checkStyle);
        headerCheck->show();

        connect(headerCheck, &QCheckBox::toggled, this, [this](bool on) {
            for (int r = 0; r < ui->tableFournisseurs->rowCount(); ++r) {
                if (QWidget *w = ui->tableFournisseurs->cellWidget(r, 0)) {
                    if (QCheckBox *c = w->findChild<QCheckBox *>())
                        c->setChecked(on);
                }
            }
        });

        connect(header, &QHeaderView::sectionResized, this,
                [this] { placeHeaderCheckbox(); });
    }

    // Average rating label is also created only once.
    if (!averageLabel) {
        averageLabel = new QLabel;
        averageLabel->setTextFormat(Qt::RichText);
        averageLabel->setStyleSheet(
            "color: #13878A; font-size: 12px; font-weight: 600;");
        ui->footerLayout->insertWidget(1, averageLabel);
    }

    refreshSupplierTable();
}

// Rebuild the visible supplier rows according to the current search,
// type/country/date filters and sort option.
void Fournisseurs::refreshSupplierTable()
{
    QTableWidget *table = ui->tableFournisseurs;

    const QString query = ui->searchFournisseur->text().trimmed();
    const QString typeFilter = ui->filterType->currentText();
    const QString countryFilter = ui->filterPays->currentText();

    m_visibleSupplierIndices.clear();

    for (int i = 0; i < gSuppliers.size(); ++i) {
        const QString id      = gSuppliers[i].id;
        const QString name    = gSuppliers[i].name;
        const QString type    = gSuppliers[i].type;
        const QString contact = gSuppliers[i].contact;
        const QString country = gSuppliers[i].country;
        const QString status  = gSuppliers[i].status;

        // Search checks all useful supplier information.
        const bool matchesSearch =
            query.isEmpty() ||
            id.contains(query, Qt::CaseInsensitive) ||
            name.contains(query, Qt::CaseInsensitive) ||
            type.contains(query, Qt::CaseInsensitive) ||
            contact.contains(query, Qt::CaseInsensitive) ||
            country.contains(query, Qt::CaseInsensitive) ||
            status.contains(query, Qt::CaseInsensitive);

        const bool matchesType =
            typeFilter == "Tous les types" || type == typeFilter;

        const bool matchesCountry =
            countryFilter == "Tous les pays" || country == countryFilter;

        // Month (0 = all months) and year (0 = all years) of the date the supplier was added.
        bool matchesDate = true;
        {
            const QDate d = gSuppliers[i].date;
            const int wantedMonth = ui->filterDate->currentIndex();
            const int wantedYear = m_yearCombo ? m_yearCombo->currentData().toInt() : 0;
            if (wantedMonth > 0 && d.month() != wantedMonth) matchesDate = false;
            if (wantedYear > 0 && d.year() != wantedYear) matchesDate = false;
        }

        if (matchesSearch && matchesType && matchesCountry && matchesDate)
            m_visibleSupplierIndices.append(i);
    }

    // Sorting:
    // 0 -> name ascending, 1 -> name descending, 2 -> newest first,
    // 3 -> best evaluation first (ties are ordered by name).
    const int sortIndex = ui->sortCombo->currentIndex();
    auto ratingOf = [this](int i) { return i < m_ratings.size() ? m_ratings[i] : 0; };
    std::stable_sort(m_visibleSupplierIndices.begin(), m_visibleSupplierIndices.end(),
                     [&](int a, int b) {
        if (sortIndex == 0)
            return gSuppliers[a].name.localeAwareCompare(gSuppliers[b].name) < 0;
        if (sortIndex == 1)
            return gSuppliers[a].name.localeAwareCompare(gSuppliers[b].name) > 0;
        if (sortIndex == 3) {
            if (ratingOf(a) != ratingOf(b))
                return ratingOf(a) > ratingOf(b);
            return gSuppliers[a].name.localeAwareCompare(gSuppliers[b].name) < 0;
        }
        return gSuppliers[a].date > gSuppliers[b].date;
    });

    table->setUpdatesEnabled(false);
    table->setRowCount(0);
    table->setRowCount(m_visibleSupplierIndices.size());

    const QString checkStyle =
        "QCheckBox { background: transparent; }"
        "QCheckBox::indicator { width: 16px; height: 16px; border: 1.5px solid #5AA29B;"
        "  border-radius: 3px; background: #FFFDF8; }"
        "QCheckBox::indicator:checked { background: #13878A; border-color: #13878A;"
        "  image: url(:/images/ic_check_white.png); }";

    const QString toolStyle =
        "QToolButton { background: transparent; border: none; border-radius: 6px; padding: 3px; }"
        "QToolButton:hover { background: #F3EDE3; }";

    for (int row = 0; row < m_visibleSupplierIndices.size(); ++row) {
        const int i = m_visibleSupplierIndices[row];

        // Every cell gets an item so alternating row colour remains visible.
        for (int column = 0; column < 9; ++column)
            table->setItem(row, column, new QTableWidgetItem());

        // Store the real supplier index in the row. This keeps statistics correct
        // after searching or sorting.
        table->item(row, 1)->setData(Qt::UserRole, i);

        // 0 - checkbox
        QCheckBox *check = new QCheckBox;
        check->setStyleSheet(checkStyle);
        table->setCellWidget(row, 0, cell(check, Qt::AlignCenter, 0));

        // 1 - ID
        table->item(row, 1)->setText(Identifiant::formater("FOU", gSuppliers[i].id));
        table->item(row, 1)->setData(Qt::UserRole + 7, gSuppliers[i].id);
        {   // ID en gras, couleur du module : même style que CLI-001, CMD-013, DA-011
            QFont f = table->item(row, 1)->font();
            f.setBold(true);
            table->item(row, 1)->setFont(f);
            table->item(row, 1)->setForeground(QColor("#13878A"));
        }

        // 2 - round logo + name
        QWidget *nameBox = new QWidget;
        nameBox->setStyleSheet("QWidget { background: transparent; }");
        QHBoxLayout *nl = new QHBoxLayout(nameBox);
        nl->setContentsMargins(12, 0, 8, 0);
        nl->setSpacing(12);

        QLabel *logo = new QLabel;
        logo->setFixedSize(28, 28);
        logo->setScaledContents(true);
        logo->setPixmap(monogramme(gSuppliers[i].name, 28));

        QLabel *name = new QLabel(gSuppliers[i].name);
        name->setStyleSheet(
            "color: #13878A; font-size: 12px; font-weight: 600;");

        nl->addWidget(logo);
        nl->addWidget(name);
        nl->addStretch();
        table->setCellWidget(row, 2, nameBox);

        // 3 - type pill
        QLabel *pill = new QLabel(gSuppliers[i].type);
        pill->setStyleSheet(
            "background: #F3EDE3; color: #13878A; border-radius: 9px;"
            "padding: 3px 9px; font-size: 10px;");
        table->setCellWidget(row, 3, cell(pill));

        // 4 - contact
        // e-mail sur une ligne, numéros en dessous (plus de « mail / numéro » mélangés)
        const QString mail = Fournisseur::emailDe(gSuppliers[i].contact);
        const QStringList tels = Fournisseur::telephonesDe(gSuppliers[i].contact);
        QLabel *contact = new QLabel(QString("<div style='color:#13878A;font-size:11px;font-weight:600;'>%1</div>"
                                             "<div style='color:#4B6461;font-size:11px;'>%2</div>")
                                         .arg(mail.isEmpty() ? QString("—") : mail.toHtmlEscaped(),
                                              tels.isEmpty() ? QString("—") : tels.join("  ·  ").toHtmlEscaped()));
        contact->setStyleSheet("background: transparent;");
        contact->setToolTip(gSuppliers[i].contact);
        table->setCellWidget(row, 4,
                             cell(contact, Qt::AlignLeft | Qt::AlignVCenter, 6));

        // 5 - flag + country
        QWidget *flagBox = new QWidget;
        flagBox->setStyleSheet("QWidget { background: transparent; }");
        QHBoxLayout *fl = new QHBoxLayout(flagBox);
        fl->setContentsMargins(6, 0, 4, 0);
        fl->setSpacing(6);

        QLabel *flag = new QLabel;
        flag->setFixedSize(18, 18);
        flag->setScaledContents(true);
        flag->setPixmap(
            QPixmap(QString(":/images/flag_%1.png").arg(gSuppliers[i].flag))
        );

        QLabel *country = new QLabel(gSuppliers[i].country);
        country->setStyleSheet("color: #13878A; font-size: 11px;");
        flag->hide();   // plus de drapeau : le nom du pays suffit
        fl->addWidget(country);
        fl->addStretch();
        table->setCellWidget(row, 5, flagBox);

        // 6 - status badge
        const bool active = gSuppliers[i].status == "Actif";
        QLabel *badge = new QLabel(gSuppliers[i].status);
        badge->setStyleSheet(active
            ? "background: #F3EDE3; color: #13878A; border-radius: 9px; padding: 3px 11px;"
              "font-size: 11px; font-weight: 600;"
            : "background: #FBEADB; color: #E2712B; border-radius: 9px; padding: 3px 11px;"
              "font-size: 11px; font-weight: 600;");
        table->setCellWidget(row, 6, cell(badge));

        // 7 - rating
        StarRating *stars = new StarRating(m_ratings[i]);
        const QString ratedCode = gSuppliers[i].id;
        connect(stars, &StarRating::ratingChanged, this,
                [this, i, ratedCode](int rating) {
                    m_ratings[i] = rating;
                    QString dbErr;
                    if (!Fournisseur::modifierEvaluation(ratedCode, rating, &dbErr))
                        Fenetre::warning(this, "Oracle",
                                             "L'évaluation n'a pas été enregistrée.\n\n" + dbErr);
                    updateAverageRating();
                });
        table->setCellWidget(row, 7,
                             cell(stars, Qt::AlignLeft | Qt::AlignVCenter, 6));

        // 8 - actions
        QHBoxLayout *al = nullptr;
        QWidget *actions = Gabarit::celluleActions(&al);   // mêmes boutons que tous les tableaux de l'appli

        const char *icons[3] = {
            ":/icons/c_eye.png",
            ":/icons/c_edit.png",
            ":/icons/c_trash.png"
        };

        const QString supplierId = gSuppliers[i].id;
        const QString supplierName = gSuppliers[i].name;

        for (int action = 0; action < (Droits::peut("fournisseur", Droits::Supprimer) ? 3 : 2); ++action) {
            QToolButton *b = Gabarit::boutonAction(icons[action], QString());

            if (action == 0) {
                b->setToolTip("Voir : " + supplierName);
                connect(b, &QToolButton::clicked, this,
                        [this, supplierId] { viewSupplier(supplierId); });
            } else if (action == 1) {
                b->setToolTip("Modifier : " + supplierName);
                connect(b, &QToolButton::clicked, this,
                        [this, supplierId] { editSupplier(supplierId); });
            } else {
                b->setToolTip("Supprimer : " + supplierName);
                connect(b, &QToolButton::clicked, this,
                        [this, supplierId] { deleteSupplier(supplierId); });
            }
            al->addWidget(b);
        }

        al->addStretch();
        table->setCellWidget(row, 8, actions);
    }

    if (headerCheck) {
        const QSignalBlocker blocker(headerCheck);
        headerCheck->setChecked(false);
    }

    placeHeaderCheckbox();

    const int totalVisible = m_visibleSupplierIndices.size();
    const int totalAll = gSuppliers.size();
    ui->tableFooter->setText(
        QString("Affichage de %1 sur %2 fournisseur(s)")
            .arg(totalVisible)
            .arg(totalAll)
    );

    updateAverageRating();
    updateStatCards();
    updateTypeDistribution();
    table->setUpdatesEnabled(true);
    table->viewport()->update();
}

// Average over the suppliers that have been rated (0 stars = not rated).
void Fournisseurs::updateAverageRating()
{
    updateRatingCard();
    if (!averageLabel)
        return;

    int sum = 0, count = 0;
    for (int r = 0; r < ui->tableFournisseurs->rowCount(); ++r) {
        QWidget *w = ui->tableFournisseurs->cellWidget(r, 7);
        if (StarRating *s = w ? w->findChild<StarRating *>() : nullptr) {
            if (s->rating() > 0) {
                sum += s->rating();
                ++count;
            }
        }
    }

    if (count == 0)
        averageLabel->setText("&nbsp;&nbsp;·&nbsp;&nbsp;Aucune évaluation");
    else
        averageLabel->setText(QString("&nbsp;&nbsp;·&nbsp;&nbsp;"
                                      "Note moyenne : %1 / 5 (%2 évalués)")
                                  .arg(double(sum) / count, 0, 'f', 1).arg(count));
}

void Fournisseurs::placeHeaderCheckbox()
{
    if (!headerCheck)
        return;
    headerCheck->hide();   // colonne des cases cachée
    return;
    QHeaderView *h = ui->tableFournisseurs->horizontalHeader();
    const int w = h->sectionSize(0);
    headerCheck->adjustSize();
    headerCheck->move(h->sectionViewportPosition(0) + (w - headerCheck->width()) / 2,
                      (h->height() - headerCheck->height()) / 2);
}

void Fournisseurs::fillActivity()
{
    // Remove the previous rows
    while (QLayoutItem *item = ui->activityLayout->takeAt(0)) {
        if (QWidget *w = item->widget())
            w->deleteLater();
        delete item;
    }

    if (gActivity.isEmpty()) {
        QLabel *empty = new QLabel("Aucune activité pour le moment.\n"
                                   "Les ajouts, modifications et suppressions apparaîtront ici.");
        empty->setWordWrap(true);
        empty->setStyleSheet("color: #5AA29B; font-size: 10px; background: transparent; border: none;");
        ui->activityLayout->addWidget(empty);
        return;
    }

    int shown = 0;
    for (int k = gActivity.size() - 1; k >= 0 && shown < 5; --k, ++shown) {
        const ActivityEntry &e = gActivity[k];
        const int entryId = e.id;

        QString title;
        QString name;
        switch (e.kind) {
        case ActKind::Added:   title = "Nouveau fournisseur ajouté"; name = e.after.name;  break;
        case ActKind::Updated: title = "Fournisseur modifié";        name = e.after.name;  break;
        case ActKind::Deleted: title = "Fournisseur supprimé";       name = e.before.name; break;
        }

        QWidget *row = new QWidget;
        row->setStyleSheet("QWidget { background: transparent; border: none; }");
        QHBoxLayout *l = new QHBoxLayout(row);
        l->setContentsMargins(0, 1, 0, 1);
        l->setSpacing(8);

        QLabel *avatar = new QLabel;
        avatar->setFixedSize(28, 28);
        avatar->setScaledContents(true);
        avatar->setPixmap(QPixmap(":/images/act_user.png"));

        QVBoxLayout *texts = new QVBoxLayout;
        texts->setSpacing(0);
        QLabel *t = new QLabel(title);
        t->setStyleSheet(e.undone ? "color: #5AA29B; font-size: 10px; font-weight: 600;"
                                  : "color: #13878A; font-size: 10px; font-weight: 600;");
        // Second line : the supplier and who made the change ("Emballages Plus · Admin").
        // Only the supplier name is shortened if the line is too long, never the user.
        QString who = e.user.trimmed();
        if (!who.isEmpty())
            who = who.left(1).toUpper() + who.mid(1);
        QFont smallFont = font();
        smallFont.setPixelSize(10);
        const QFontMetrics fm(smallFont);
        const QString suffix = who.isEmpty() ? QString() : " · " + who;
        QLabel *n = new QLabel(fm.elidedText(name, Qt::ElideRight, qMax(40, 128 - fm.horizontalAdvance(suffix))) + suffix);
        n->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        n->setToolTip(who.isEmpty() ? name : QString("%1 — par %2").arg(name, who));
        n->setStyleSheet("color: #4B6461; font-size: 10px;");
        texts->addWidget(t);
        texts->addWidget(n);

        QVBoxLayout *right = new QVBoxLayout;
        right->setSpacing(0);
        QLabel *time = new QLabel(relativeTime(e.time));
        time->setStyleSheet("color: #5AA29B; font-size: 9px;");
        time->setAlignment(Qt::AlignRight);
        right->addWidget(time);

        if (e.undone) {
            QLabel *done = new QLabel("Annulé");
            done->setStyleSheet("color: #5AA29B; font-size: 10px; font-style: italic;");
            done->setAlignment(Qt::AlignRight);
            right->addWidget(done);
        } else {
            QPushButton *undo = new QPushButton("Annuler");
            undo->setCursor(Qt::PointingHandCursor);
            undo->setStyleSheet("QPushButton { background: transparent; border: none; color: #13878A;"
                                " font-size: 10px; font-weight: 700; padding: 0; text-align: right; }"
                                "QPushButton:hover { color: #E2712B; }");
            connect(undo, &QPushButton::clicked, this, [this, entryId] { undoActivity(entryId); });
            right->addWidget(undo, 0, Qt::AlignRight);
        }

        l->addWidget(avatar, 0, Qt::AlignTop);
        l->addLayout(texts, 1);
        l->addLayout(right);
        ui->activityLayout->addWidget(row);
    }
}

// Undo of one entry of "Activité récente": the change is reverted in Oracle and in the list.
void Fournisseurs::undoActivity(int entryId)
{
    int pos = -1;
    for (int k = 0; k < gActivity.size(); ++k)
        if (gActivity[k].id == entryId) { pos = k; break; }
    if (pos < 0 || gActivity[pos].undone)
        return;

    ActivityEntry &e = gActivity[pos];
    QString dbErr;

    switch (e.kind) {
    case ActKind::Added: {                       // undo an add = delete the supplier again
        if (!Droits::exiger(this, "fournisseur", Droits::Supprimer)) return;
        const int index = supplierIndexById(e.after.id);
        if (index < 0) {
            Fenetre::warning(this, "Annuler", "Ce fournisseur n'existe plus dans la liste.");
            return;
        }
        if (!Fournisseur::supprimer(e.after.id, &dbErr)) {
            Fenetre::warning(this, "Oracle", "Annulation impossible.\n\n" + dbErr);
            return;
        }
        gSuppliers.removeAt(index);
        if (index < m_ratings.size()) m_ratings.removeAt(index);
        break;
    }
    case ActKind::Updated: {                     // undo an edit = put the old values back
        const int index = supplierIndexById(e.before.id);
        if (index < 0) {
            Fenetre::warning(this, "Annuler", "Ce fournisseur n'existe plus dans la liste.");
            return;
        }
        if (!Fournisseur::modifier(e.before, &dbErr)) {
            Fenetre::warning(this, "Oracle", "Annulation impossible.\n\n" + dbErr);
            return;
        }
        gSuppliers[index] = e.before;
        break;
    }
    case ActKind::Deleted: {                     // undo a delete = insert the supplier again
        if (supplierIndexById(e.before.id) >= 0) {
            Fenetre::warning(this, "Annuler", "Un fournisseur avec ce code existe déjà.");
            return;
        }
        if (!Fournisseur::ajouter(e.before, e.rating, &dbErr)) {
            Fenetre::warning(this, "Oracle", "Annulation impossible.\n\n" + dbErr);
            return;
        }
        gSuppliers.push_back(e.before);
        m_ratings.push_back(e.rating);
        break;
    }
    }

    e.undone = true;
    saveActivityToFile();   // the "Annulé" state is kept in the file too
    rebuildYearFilter();
    refreshSupplierTable();
    fillActivity();
}

// ---------------------------------------------------------------------------
// Filters, statistics cards and "Répartition par type"
// ---------------------------------------------------------------------------
void Fournisseurs::setupFilters()
{
    // Buttons removed from the page ("Ajouter un fournisseur" stays on the filter row, like "Nouvelle commande").
    ui->quickOrders->hide();
    ui->btnExporter->hide();

    // Header title: no fixed width, so the page fits any window size.
    ui->pageTitleFourn->setMinimumWidth(0);
    ui->pageTitleFourn->setMaximumWidth(QWIDGETSIZE_MAX);

    // Sort option "Évaluation" (best rating first).
    if (ui->sortCombo->findText("Évaluation") < 0)
        ui->sortCombo->addItem("Évaluation");

    // Month filter : "Tous les mois" + the 12 months.
    {
        const QSignalBlocker blocker(ui->filterDate);
        ui->filterDate->clear();
        ui->filterDate->addItem(QIcon(":/images/ic_calendar.png"), "Tous les mois");
        const QStringList months = {"Janvier", "Février", "Mars", "Avril", "Mai", "Juin", "Juillet",
                                    "Août", "Septembre", "Octobre", "Novembre", "Décembre"};
        for (const QString &m : months)
            ui->filterDate->addItem(m);
        ui->filterDate->setCurrentIndex(0);
    }

    // Year filter, placed right after the month filter.
    m_yearCombo = new QComboBox;
    m_yearCombo->setObjectName("filterAnnee");
    m_yearCombo->setFixedHeight(34);
    m_yearCombo->setCursor(Qt::PointingHandCursor);
    const int pos = ui->filtersLayout->indexOf(ui->filterDate);
    ui->filtersLayout->insertWidget(pos + 1, m_yearCombo, 16);
    rebuildYearFilter();

}

void Fournisseurs::rebuildYearFilter()
{
    if (!m_yearCombo)
        return;

    const int previous = m_yearCombo->currentData().toInt();   // 0 = all years

    QSet<int> years;
    years.insert(QDate::currentDate().year());
    for (const SupplierData &s : gSuppliers)
        if (s.date.isValid())
            years.insert(s.date.year());
    QList<int> sorted = years.values();
    std::sort(sorted.begin(), sorted.end(), std::greater<int>());

    const QSignalBlocker blocker(m_yearCombo);
    m_yearCombo->clear();
    m_yearCombo->addItem("Toutes les années", 0);
    for (int y : sorted)
        m_yearCombo->addItem(QString::number(y), y);
    const int idx = m_yearCombo->findData(previous);
    m_yearCombo->setCurrentIndex(idx >= 0 ? idx : 0);
}

void Fournisseurs::updateStatCards()
{
    int active = 0, waiting = 0;
    for (const SupplierData &s : gSuppliers) {
        if (s.status == "Actif") ++active;
        else if (s.status == "En attente") ++waiting;
    }
    ui->statValue1->setText(QString::number(gSuppliers.size()));
    ui->statValue2->setText(QString::number(active));
    ui->statValue3->setText(QString::number(waiting));
}

void Fournisseurs::updateTypeDistribution()
{
    if (!m_donut) {
        m_donut = new DonutWidget(ui->donutHolder);
        ui->donutLayout->addWidget(m_donut);
        m_donut->setToolTip("Cliquez pour voir les statistiques");
        static_cast<DonutWidget *>(m_donut)->setClic(
            [this] { openStatsDialog(this, ui->tableFournisseurs); });
    }

    const int total = gSuppliers.size();
    QVector<DonutWidget::Part> parts;
    QString rows;
    for (const QString &type : supplierTypes()) {
        int count = 0;
        for (const SupplierData &s : gSuppliers)
            if (s.type == type) ++count;
        if (count == 0)
            continue;
        const QColor color = colorForType(type);
        parts.push_back({double(count), color, type});
        rows += QString("<tr><td><span style=\"color:%1;\">●</span>&nbsp;%2</td>"
                        "<td align=\"right\">%3%</td></tr>")
                    .arg(color.name(), type.toHtmlEscaped())
                    .arg(qRound(100.0 * count / total));
    }

    static_cast<DonutWidget *>(m_donut)->setData(parts, total);
    updateRatingCard();
    ui->typeLegend->setText(total > 0
        ? "<table width=\"120\" cellspacing=\"0\" cellpadding=\"2\">" + rows + "</table>"
        : QString("Aucun fournisseur"));
}

// Carte « Évaluation » de la colonne de droite : combien de fournisseurs ont 5, 4, 3... fleurs, et la moyenne
void Fournisseurs::updateRatingCard()
{
    if (!m_carteNote) {
        m_carteNote = new QFrame;
        m_carteNote->setObjectName("carteNoteFour");
        m_carteNote->setStyleSheet("QFrame#carteNoteFour{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:12px;}"
                                   "QFrame#carteNoteFour QLabel{background:transparent;border:none;}");
        m_carteNote->setFixedHeight(168);
        auto *v = new QVBoxLayout(m_carteNote);
        v->setContentsMargins(14, 10, 10, 8);
        v->setSpacing(4);
        auto *titre = new QLabel("Évaluation des fournisseurs", m_carteNote);
        titre->setStyleSheet("color:#13878A;font-size:14px;font-weight:700;");
        v->addWidget(titre);
        auto *h = new QHBoxLayout;
        h->setSpacing(8);
        m_donutNote = new DonutWidget(m_carteNote);
        m_donutNote->setFixedSize(108, 108);
        static_cast<DonutWidget *>(m_donutNote)->setClic([this] { openStatsDialog(this, ui->tableFournisseurs); });
        m_legendeNote = new QLabel(m_carteNote);
        m_legendeNote->setStyleSheet("color:#16363A;font-size:11px;");
        h->addWidget(m_donutNote);
        h->addWidget(m_legendeNote, 1);
        v->addLayout(h);
        ui->rightColumn->insertWidget(1, m_carteNote);
    }
    int compte[6] = {0, 0, 0, 0, 0, 0};
    int notes = 0, somme = 0;
    for (int r : m_ratings) {
        const int n = qBound(0, r, 5);
        ++compte[n];
        if (n > 0) { ++notes; somme += n; }
    }
    static const char *couleurs[6] = {"#EAE2D5", "#B4432F", "#F4C29F", "#E2712B", "#5AA29B", "#13878A"};
    QVector<DonutWidget::Part> parts;
    QString lignes;
    const int total = m_ratings.size();
    for (int n = 5; n >= 0; --n) {
        if (compte[n] == 0) continue;
        const QString libelle = n > 0 ? QString("%1 / 5").arg(n) : QString("Non évalué");
        parts.push_back({double(compte[n]), QColor(couleurs[n]), libelle});
        lignes += QString("<tr><td><span style=\"color:%1;\">●</span>&nbsp;%2</td><td align=\"right\">%3%</td></tr>")
                      .arg(couleurs[n], libelle).arg(qRound(100.0 * compte[n] / qMax(1, total)));
    }
    auto *donut = static_cast<DonutWidget *>(m_donutNote);
    donut->setData(parts, total);
    donut->setCentre(notes > 0 ? QLocale(QLocale::French).toString(double(somme) / notes, 'f', 1) : QString("—"),
                     notes > 0 ? QString("sur 5") : QString("non évalués"));
    m_legendeNote->setText(total > 0 ? "<table width=\"100\" cellspacing=\"0\" cellpadding=\"2\">" + lignes + "</table>"
                                     : QString("Aucun fournisseur"));
}

void Fournisseurs::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_fond)
        m_fond->setGeometry(rect());
    placeAddForm();
    if (ui) {
        updateResponsiveLayout();
        placeHeaderCheckbox();
    }
}

// Gives the page the look and the sizes of the Commandes page : same background picture,
// header (title 42 px, banner 82 px), statistic cards 86 px high, filters 34 px high,
// table panel with 36 px rows, right column with the three cards 145 / free / 82 px high.
void Fournisseurs::applyCommandeLook()
{
    // ---- background : the picture of the Commandes page, behind everything ----
    if (!m_fond) {
        m_fond = new QLabel(this);
        m_fond->setObjectName("fondFournisseurs");
        m_fond->setPixmap(QPixmap(":/icons/fond.png"));
        m_fond->setScaledContents(true);
        m_fond->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_fond->setGeometry(rect());
        m_fond->lower();
    }
    ui->mainScroll->viewport()->setAutoFillBackground(false);
    ui->scrollContents->setAutoFillBackground(false);

    // ---- vertical rhythm of the page : header | 10 | stats | 15 | filters | 11 | table ----
    ui->page1Layout->setSpacing(0);
    ui->page1Layout->insertSpacing(3, 11);
    ui->page1Layout->insertSpacing(2, 15);
    ui->page1Layout->insertSpacing(1, 10);
    ui->scrollLayout->setContentsMargins(24, 4, 24, 10);

    // ---- header ----
    ui->truckIcon->hide();
    // Les espaces au-dessus / au-dessous du titre ne grandissent plus : l'en-tête garde sa hauteur
    // (82 px) et c'est le tableau qui prend la place libre quand la fenêtre est grande.
    ui->sp_ht_top->changeSize(0, 0, QSizePolicy::Minimum, QSizePolicy::Fixed);
    ui->sp_ht_bottom->changeSize(0, 0, QSizePolicy::Minimum, QSizePolicy::Fixed);
    ui->headText->invalidate();
    ui->headerLayout->setAlignment(ui->headText, Qt::AlignVCenter);
    ui->pageTitleFourn->setMinimumSize(0, 42);
    ui->pageTitleFourn->setMaximumSize(QWIDGETSIZE_MAX, 42);
    ui->bannerLabel->setMinimumSize(0, 82);
    ui->bannerLabel->setMaximumSize(466, 82);

    // ---- statistic cards : 86 px high, icon 46 px ----
    QFrame *cards[] = {ui->cardTotal, ui->cardActive, ui->cardWaiting, ui->cardOrders};
    for (QFrame *c : cards)
        c->setFixedHeight(86);
    QLabel *icons[] = {ui->statIcon1, ui->statIcon2, ui->statIcon3, ui->statIcon4};
    for (QLabel *i : icons)
        i->setFixedSize(46, 46);
    QGridLayout *cardLayouts[] = {ui->cardTotalLayout, ui->cardActiveLayout,
                                  ui->cardWaitingLayout, ui->cardOrdersLayout};
    for (QGridLayout *l : cardLayouts) {
        l->setContentsMargins(15, 8, 10, 8);
        l->setHorizontalSpacing(17);
        l->setVerticalSpacing(0);
    }
    ui->statsLayout->setSpacing(14);

    // ---- filters : 34 px high, search box takes the free width ----
    ui->filtersLayout->setSpacing(10);
    QWidget *filters[] = {ui->searchFournisseur, ui->filterType, ui->filterPays, ui->filterDate,
                          ui->btnAjouterFournisseur, m_yearCombo};
    for (QWidget *f : filters)
        if (f) f->setFixedHeight(34);
    ui->filterType->setFixedWidth(130);
    ui->filterPays->setFixedWidth(130);
    ui->filterDate->setFixedWidth(150);
    if (m_yearCombo) m_yearCombo->setFixedWidth(150);   // « Toutes les années » en entier
    ui->btnAjouterFournisseur->setFixedWidth(240);   // like the "Nouvelle commande" button
    ui->btnAjouterFournisseur->setIconSize(QSize(16, 16));
    ui->btnAjouterFournisseur->setCursor(Qt::PointingHandCursor);
    ui->filtersLayout->setStretchFactor(ui->btnAjouterFournisseur, 0);
    ui->filtersLayout->setStretchFactor(ui->searchFournisseur, 1);
    ui->filtersLayout->setStretchFactor(ui->filterType, 0);
    ui->filtersLayout->setStretchFactor(ui->filterPays, 0);
    ui->filtersLayout->setStretchFactor(ui->filterDate, 0);
    if (m_yearCombo) ui->filtersLayout->setStretchFactor(m_yearCombo, 0);

    // ---- table panel ----
    ui->mainRow->setSpacing(16);
    ui->listCardLayout->setContentsMargins(12, 10, 12, 10);
    ui->listCardLayout->setSpacing(6);
    ui->supplierTableIcon->setFixedSize(18, 18);
    ui->sortCombo->setFixedSize(130, 30);
    // pas de pages « 1 / 2 » : toute la liste, avec la barre de défilement commune (comme les autres modules)
    QPushButton *pages[] = {ui->btnPrev, ui->btnPage1, ui->btnNext};
    for (QPushButton *p : pages)
        p->hide();
    ui->tableFournisseurs->setAlternatingRowColors(false);
    ui->tableFournisseurs->setShowGrid(false);
    ui->tableFournisseurs->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->tableFournisseurs->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    ui->tableFournisseurs->setMinimumHeight(0);
    ui->tableFournisseurs->setMaximumHeight(QWIDGETSIZE_MAX);
    ui->tableFournisseurs->setMouseTracking(true);

    // ---- right column : répartition, activité récente, actions (same order as Commandes) ----
    ui->mainRow->setDirection(QBoxLayout::LeftToRight);
    ui->rightColumn->setDirection(QBoxLayout::TopToBottom);
    ui->rightColumnWidget->setFixedWidth(250);
    ui->rightColumn->setSpacing(10);
    ui->rightColumn->removeWidget(ui->quickActionsCard);
    ui->rightColumn->insertWidget(2, ui->quickActionsCard);
    ui->rightColumn->setStretchFactor(ui->recentCard, 1);

    ui->distributionIcon->setFixedSize(18, 18);
    ui->recentIcon->setFixedSize(18, 18);
    ui->quickIcon->setFixedSize(18, 18);

    ui->distributionCard->setFixedHeight(145);
    ui->distLayout->setContentsMargins(14, 10, 8, 7);
    ui->donutHolder->setFixedSize(100, 100);
    ui->typeLegend->setMinimumWidth(120);

    // actions card : the two buttons side by side (82 px high card, 40 px high buttons)
    ui->quickActionsCard->setFixedHeight(82);
    ui->quickLayout->setContentsMargins(10, 7, 10, 11);
    ui->quickLayout->setSpacing(4);
    ui->quickAdd->hide();   // "Ajouter un fournisseur" is on the filter row
    ui->quickLayout->removeWidget(ui->quickAdd);
    ui->quickLayout->removeWidget(ui->quickStats);
    QHBoxLayout *quickRow = new QHBoxLayout;
    quickRow->setSpacing(6);
    quickRow->addWidget(ui->quickStats);
    quickRow->addWidget(ui->quickExport);
    ui->quickLayout->addLayout(quickRow);
    ui->quickStats->setText("Statistiques");
    ui->quickExport->setText("Imprimer");
    ui->quickExport->setFixedHeight(40);
    ui->quickExport->setCursor(Qt::PointingHandCursor);
    ui->quickExport->show();
    ui->quickStats->setFixedHeight(40);

    // ---- gabarit commun (comme Produits) : boutons en haut à droite, filtres en pastilles ----
    ui->bannerLabel->hide();
    ui->quickActionsCard->hide();
    ui->quickStats->setText("Statistiques");
    ui->quickExport->setText("Imprimer");
    ui->btnAjouterFournisseur->setText("Ajouter un fournisseur");
    ui->btnAjouterFournisseur->setMaximumWidth(QWIDGETSIZE_MAX);
    // Arduino (branche arduino-akrem-ali) : chrono de production du fournisseur
    auto *btnChrono = new QPushButton("Chrono", ui->bannerLabel->parentWidget());
    btnChrono->setToolTip("Chrono Arduino : temps de production d'un fournisseur");
    connect(btnChrono, &QPushButton::clicked, this, [this] { ouvrirChrono(); });
    QWidget *barre = Gabarit::barreActions(ui->bannerLabel->parentWidget(), {btnChrono, ui->quickStats, ui->quickExport},
                                           ui->btnAjouterFournisseur);
    ui->headerLayout->addWidget(barre, 0, Qt::AlignTop);
    ui->headerLayout->setStretch(1, 1);   // titre + phrase : la place libre (sinon le titre disparaît derrière le ressort)
    ui->headerLayout->setStretch(3, 0);
    ui->searchFournisseur->hide();   // la recherche est celle de la barre du haut
    for (QComboBox *c : {ui->filterType, ui->filterPays, ui->filterDate, m_yearCombo}) {
        if (!c) continue;
        c->setMinimumWidth(0);
        c->setMaximumWidth(QWIDGETSIZE_MAX);
        Gabarit::stylePilule(c);
    }
    Gabarit::stylePilule(ui->sortCombo);
    Gabarit::finirRangee(ui->filterType);

    ui->scrollContents->setMinimumWidth(1090);   // like Commandes : scroll instead of rearranging
    // Tableau : 472 px minimum, puis toute la hauteur libre (la ligne du tableau a seule le « stretch »)
    ui->supplierTableCard->setMinimumHeight(472);
    ui->supplierTableCard->setMaximumHeight(QWIDGETSIZE_MAX);
    ui->supplierTableCard->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    ui->page1Layout->setStretchFactor(ui->mainRow, 1);
}

// Same behaviour as the Commandes page (designed for 1090 x 762) : the layout never changes.
// The right column always stays on the right of the table; below 1090 px the page scrolls
// instead of moving things around; in a bigger window the table panel gets taller.
void Fournisseurs::updateResponsiveLayout()
{
    ui->scrollContents->setMinimumWidth(1090);
    // La hauteur du tableau est gérée par le layout (stretch) : rien à recalculer ici.
    placeHeaderCheckbox();
}

// The banner label gets its final size from the layout, so it is re-scaled
// whenever that label itself is resized.
bool Fournisseurs::eventFilter(QObject *obj, QEvent *event)
{
    if (ui && obj == ui->bannerLabel && event->type() == QEvent::Resize && !bannerPixmap.isNull()) {
        ui->bannerLabel->setPixmap(
            bannerPixmap.scaled(
                ui->bannerLabel->size(),
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation
            )
        );
    }
    return QWidget::eventFilter(obj, event);
}

// ============================================================================
// Integration helpers (used by the shared MainWindow)
// ============================================================================

// Reads the table FOURNISSEUR again and keeps the list in memory in sync.
void Fournisseurs::reloadFromDb()
{
    static bool basePrete = false;   // colonnes ADRESSE / LATITUDE / LONGITUDE (une seule fois)
    if (!basePrete) { Fournisseur::preparerBase(); basePrete = true; }
    QVector<SupplierData> loaded;
    QVector<int> ratings;
    QString dbErr;
    if (Fournisseur::lister(loaded, ratings, &dbErr)) {
        gSuppliers = loaded;
        m_ratings = ratings;
        loadActivityFromFile();   // "Activité récente" : history kept in the text file
    } else {
        Fenetre::warning(this, "Oracle",
                             "Impossible de charger les fournisseurs.\n"
                             "La table FOURNISSEUR existe-t-elle ?\n\n" + dbErr);
    }
}

// Called each time the module is opened from the sidebar.
void Fournisseurs::refreshFromDb()
{
    reloadFromDb();
    rebuildYearFilter();
    refreshSupplierTable();
    fillActivity();     // refreshes the "il y a X min" times
}

// The search box of the shared top bar drives the search of this page.
void Fournisseurs::setSearchText(const QString &text)
{
    ui->searchFournisseur->setText(text);
}

Fournisseurs::~Fournisseurs()
{
    // ui appartient à MainWindow : rien à supprimer ici
}

// #############################################################################
//  ACHATS AUX FOURNISSEURS : onglet « Achats », documents, e-mails
//   Même parcours que les ventes (page Commandes, onglet Ventes), dans l'autre sens :
//   Demande d'achat -> Bon de commande -> Réceptionner / Bon de réception -> Facture (à payer / payée)
// #############################################################################
#include "dialogue.h"   // fenêtres de message communes (design/dialogue.h)
#include "commande.h"           // MailLivraison::envoyerMessage, ServeurSuivi (lien Accepter / Refuser), QrCode

#include <QApplication>
#include <QCheckBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QHash>
#include <QLocale>
#include <QScrollArea>
#include <QSpinBox>
#include <QTextEdit>
#include <QTimer>

#include <memory>

using namespace ProduitInterface;

namespace {

QString nbAchat(double v) { return QLocale(QLocale::French).toString(v, 'f', v == std::floor(v) ? 0 : 2); }

// « Blanc #FAF6EF » -> #FAF6EF (couleur de la pastille), sinon gris
QString codeCouleurAchat(const QString &couleur)
{
    static const QRegularExpression re("#[0-9A-Fa-f]{6}");
    const QString c = re.match(couleur).captured(0);
    return c.isEmpty() ? QString("#C4ECE2") : c;
}

QString nomCouleurAchat(const QString &couleur)
{
    return QString(couleur).remove(QRegularExpression("\\s*#[0-9A-Fa-f]{6}")).trimmed();
}

// « Comment le total est calculé » (fenêtres) : prix unitaire x quantité, total avant / après remise
QString calculAchatRiche(const DemandeAchat &d)
{
    QString r = "<b style='color:#13878A;'>Détail du calcul</b><table width='100%' cellspacing='0' cellpadding='2'>";
    for (const LigneAchat &l : d.lignes)
        r += QString("<tr><td><span style='color:%1;'>●</span> %2<br><span style='color:#4B6461;'>%3 %4 × %5 DT</span></td>"
                     "<td align='right' valign='bottom'>%6 DT</td></tr>")
                 .arg(codeCouleurAchat(l.couleur), l.article.toHtmlEscaped(), nbAchat(l.quantite), l.unite.toHtmlEscaped(),
                      DevisUi::montant(l.prixUnitaire), DevisUi::montant(l.montant()));
    r += QString("<tr><td style='border-top:1px solid #EAE2D5;'>Total avant remise</td>"
                 "<td align='right' style='border-top:1px solid #EAE2D5;'><b>%1 DT</b></td></tr>").arg(DevisUi::montant(d.sousTotal()));
    if (d.montantRemise() > 0)
        r += QString("<tr><td style='color:#13878A;'>Remise %1</td><td align='right' style='color:#13878A;'><b>− %2 DT</b></td></tr>")
                 .arg(d.remiseTexte().toHtmlEscaped(), DevisUi::montant(d.montantRemise()));
    r += QString("<tr><td style='font-size:14px;'><b>Total après remise</b></td>"
                 "<td align='right' style='font-size:15px;color:#13878A;'><b>%1 DT</b></td></tr></table>").arg(DevisUi::montant(d.total()));
    return r;
}

// Même calcul dans les e-mails (HTML simple, compris par Gmail / Outlook)
QString tableAchatHtml(const DemandeAchat &d)
{
    const QString td = "padding:7px 10px;border-bottom:1px solid #EAE2D5;";
    QString h = "<table style=\"border-collapse:collapse;width:100%\"><tr style=\"background:#F3EDE3;color:#13878A\">"
                "<th style=\"padding:7px 10px;text-align:left\">Article</th><th style=\"padding:7px 10px\">Quantité</th>"
                "<th style=\"padding:7px 10px;text-align:right\">Prix unitaire</th>"
                "<th style=\"padding:7px 10px;text-align:right\">Montant</th></tr>";
    for (const LigneAchat &l : d.lignes)
        h += QString("<tr><td style=\"%1\"><b>%2</b><br><span style=\"color:#4B6461;font-size:12px\">"
                     "<span style=\"color:%3\">&#9679;</span> %4</span></td><td style=\"%1text-align:center\">%5 %6</td>"
                     "<td style=\"%1text-align:right\">%7 DT</td><td style=\"%1text-align:right\">%8 DT</td></tr>")
                 .arg(td, l.article.toHtmlEscaped(), codeCouleurAchat(l.couleur),
                      QStringList{l.type, nomCouleurAchat(l.couleur)}.filter(QRegularExpression("\\S")).join(" · ").toHtmlEscaped(),
                      nbAchat(l.quantite), l.unite.toHtmlEscaped(), DevisUi::montant(l.prixUnitaire), DevisUi::montant(l.montant()));
    h += QString("<tr><td colspan=\"3\" style=\"padding:7px 10px;text-align:right\">Total avant remise</td>"
                 "<td style=\"padding:7px 10px;text-align:right\"><b>%1 DT</b></td></tr>").arg(DevisUi::montant(d.sousTotal()));
    if (d.montantRemise() > 0)
        h += QString("<tr><td colspan=\"3\" style=\"padding:7px 10px;text-align:right;color:#13878A\">Remise %1</td>"
                     "<td style=\"padding:7px 10px;text-align:right;color:#13878A\"><b>&minus; %2 DT</b></td></tr>")
                 .arg(d.remiseTexte().toHtmlEscaped(), DevisUi::montant(d.montantRemise()));
    h += QString("<tr><td colspan=\"3\" style=\"padding:10px;text-align:right;font-size:17px;background:#0F6F74;color:#FFFDF8;"
                 "border-radius:8px 0 0 8px\"><b>Total après remise</b></td><td style=\"padding:10px;text-align:right;"
                 "font-size:17px;background:#0F6F74;color:#FFFDF8;border-radius:0 8px 8px 0\"><b>%1 DT</b></td></tr></table>")
             .arg(DevisUi::montant(d.total()));
    return h;
}

QString sujetAchat(const QString &type, const DemandeAchat &d, const QString &numero)
{
    return QString("Dar el San3aa : %1 %2").arg(AchatImprimable::titreType(type).toLower(), numero) +
           (type == "da" ? QString(" (%1 DT)").arg(DevisUi::montant(d.total())) : QString());
}

QString corpsAchat(const QString &type, const DemandeAchat &d, const QString &numero, const QString &lien)
{
    QString intro, fin;
    const char *icone = "ic_doc";
    if (type == "da") {
        intro = QString("Dar el San3aa souhaite vous commander les articles ci-dessous (demande d'achat <b>%1</b>, PDF joint)%2.")
                    .arg(numero, d.dateLivraison.isValid() ? " pour une livraison le <b>" + d.dateLivraison.toString("dd/MM/yyyy") + "</b>"
                                                           : QString());
        if (!lien.isEmpty())
            fin = QString("<div style=\"text-align:center;margin:20px 0 8px\">%1 %2</div>"
                          "<p style=\"text-align:center;color:#4B6461;font-size:13px;margin:0\">Le bouton ouvre la page de la "
                          "commande : un seul clic pour accepter ou refuser.</p>")
                      .arg(DevisUi::boutonMail(lien, "Accepter la commande", "ic_ok", true, "#13878A"),
                           DevisUi::boutonMail(lien, "Refuser", "ic_non", false, "#B4432F"));
        fin += "<p>Vous pouvez aussi répondre à cet e-mail ou nous appeler.</p>";
    } else if (type == "bc") {
        intro = QString("Merci d'avoir accepté notre demande <b>%1</b>. Voici notre <b>bon de commande %2</b> (PDF joint)%3.")
                    .arg(d.numero, numero, d.dateLivraison.isValid() ? ", livraison attendue le <b>" + d.dateLivraison.toString("dd/MM/yyyy") + "</b>"
                                                                     : QString());
    } else if (type == "br") {
        icone = "ic_camion";
        intro = QString("Nous avons bien reçu la marchandise%1. Voici le <b>bon de réception %2</b> (PDF joint).")
                    .arg(d.dateReception.isValid() ? " le <b>" + d.dateReception.toString("dd/MM/yyyy") + "</b>" : QString(), numero);
    } else {
        icone = "ic_facture";
        intro = QString("Voici la <b>facture d'achat %1</b> de notre commande %2 (PDF joint) : %3.")
                    .arg(numero, d.numero, d.payee ? QString("réglée le %1").arg(d.datePaiement.toString("dd/MM/yyyy"))
                                                   : QString("règlement en cours"));
    }
    return DevisUi::gabaritMail(icone, AchatImprimable::titreType(type) + " " + numero,
                                QString("<p>Bonjour <b>%1</b>,</p><p>%2</p>%3%4")
                                    .arg(d.fournisseur.toHtmlEscaped(), intro, tableAchatHtml(d), fin));
}

} // namespace

// =============================================================================
//  DOCUMENTS A4 D'UN ACHAT (même présentation que le devis : bandeau, cadres, tableau, cachet)
// =============================================================================
QString AchatImprimable::titreType(const QString &type)
{
    if (type == "bc") return "Bon de commande";
    if (type == "br") return "Bon de réception";
    if (type == "fa") return "Facture d'achat";
    return "Demande d'achat";
}

QString AchatImprimable::numeroType() const
{
    if (m_type == "bc") return m_d.numeroDocument("BC");
    if (m_type == "br") return m_d.numeroDocument("BR");
    if (m_type == "fa") return m_d.numeroDocument("FA");
    return m_d.numero;
}

void AchatImprimable::dessinerPage(QPainter &p, int) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);   // PDF : toujours sur fond blanc
    const qreal marge = 60, largeur = LARGEUR - 2 * marge;
    QDateTime quand = m_d.date;
    if (m_type == "bc" && m_d.dateReponse.isValid()) quand = m_d.dateReponse;
    if ((m_type == "br" || m_type == "fa") && m_d.dateReception.isValid()) quand = QDateTime(m_d.dateReception, QTime(12, 0));
    QString ligne3 = QString("N° %1   ·   le %2").arg(numeroType(), quand.toString("dd/MM/yyyy"));
    if (m_type != "da") ligne3 += "   ·   demande " + m_d.numero;
    else ligne3 += "   ·   à " + quand.toString("HH:mm");
    DevisUi::enTeteDocument(p, titreType(m_type), "Dar el san3aa  ·  Atelier de confection — achats de matières", ligne3);

    qreal y = 256;
    const qreal lc = (largeur - 30) / 2;
    DevisUi::cadreDocument(p, QRectF(marge, y, lc, 130), "Acheteur",
                           {"Dar el san3aa", "Atelier de confection — vente en gros", "Tunis, Tunisie"}, true);
    QString tel = m_d.contact;
    tel.remove(QRegularExpression("[^@\\s/;,]+@[^@\\s/;,]+\\.[^@\\s/;,]+")).remove('/').remove(';');
    DevisUi::cadreDocument(p, QRectF(marge + lc + 30, y, lc, 130), "Fournisseur",
                           {m_d.fournisseur, m_d.email.isEmpty() ? QString("E-mail : —") : m_d.email,
                            tel.trimmed().isEmpty() ? QString("—") : "Tél. " + tel.simplified()}, true);
    y += 130 + 22;

    // une phrase : où en est l'achat
    QString info;
    if (m_type == "da")
        info = m_d.dateLivraison.isValid() ? "Livraison souhaitée le " + m_d.dateLivraison.toString("dd/MM/yyyy")
                                           : QString("Merci de confirmer cette demande (lien, e-mail ou téléphone).");
    else if (m_type == "bc")
        info = QString("Commande acceptée%1%2").arg(m_d.dateReponse.isValid() ? " le " + m_d.dateReponse.toString("dd/MM/yyyy") : QString(),
                                                   m_d.dateLivraison.isValid() ? " · livraison attendue le " + m_d.dateLivraison.toString("dd/MM/yyyy")
                                                                               : QString());
    else if (m_type == "br")
        info = QString("Marchandise reçue le %1 · quantités entrées dans le stock").arg(m_d.dateReception.toString("dd/MM/yyyy"));
    else
        info = m_d.payee ? QString("Facture réglée le %1").arg(m_d.datePaiement.toString("dd/MM/yyyy")) : QString("Facture à régler");
    if (!m_d.origine.isEmpty() && m_type == "da") info += "   ·   " + m_d.origine;
    p.setPen(GRIS);
    p.setFont(police(17));
    Langue::drawText(p, QRectF(marge, y, largeur, 28), Qt::AlignLeft | Qt::AlignVCenter, couper(p, info, largeur));
    y += 40;

    // tableau
    const qreal cArticle = 400, cType = 170, cQte = 170, cPrix = 170, cMontant = largeur - cArticle - cType - cQte - cPrix;
    const qreal hl = 44;
    QPainterPath fond;
    fond.addRoundedRect(QRectF(marge, y, largeur, hl), 10, 10);
    p.fillPath(fond, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(16, true));
    qreal x = marge;
    Langue::drawText(p, QRectF(x + 18, y, cArticle - 18, hl), Qt::AlignLeft | Qt::AlignVCenter, "Article"); x += cArticle;
    Langue::drawText(p, QRectF(x, y, cType, hl), Qt::AlignLeft | Qt::AlignVCenter, "Type"); x += cType;
    Langue::drawText(p, QRectF(x, y, cQte - 14, hl), Qt::AlignRight | Qt::AlignVCenter, m_type == "br" ? "Quantité reçue" : "Quantité"); x += cQte;
    Langue::drawText(p, QRectF(x, y, cPrix - 14, hl), Qt::AlignRight | Qt::AlignVCenter, "Prix unitaire"); x += cPrix;
    Langue::drawText(p, QRectF(x, y, cMontant - 16, hl), Qt::AlignRight | Qt::AlignVCenter, "Montant");
    y += hl;
    const qreal disponible = HAUTEUR - 96 - 360 - y;
    const qreal hr = m_d.lignes.isEmpty() ? 56 : qBound<qreal>(30, disponible / m_d.lignes.size(), 56);
    for (int i = 0; i < m_d.lignes.size() && y + hr <= HAUTEUR - 96 - 360; ++i) {
        const LigneAchat &l = m_d.lignes[i];
        if (i % 2) p.fillRect(QRectF(marge, y, largeur, hr), FOND);
        p.setPen(QPen(QColor("#C4ECE2"), 1.2));
        p.setBrush(QColor(codeCouleurAchat(l.couleur)));
        p.drawEllipse(QRectF(marge + 16, y + hr / 2 - 9, 18, 18));
        p.setBrush(Qt::NoBrush);
        p.setPen(TEXTE);
        p.setFont(police(hr >= 44 ? 18 : 15, true));
        const QString nom = nomCouleurAchat(l.couleur).isEmpty() ? l.article : l.article + " · " + nomCouleurAchat(l.couleur);
        Langue::drawText(p, QRectF(marge + 44, y, cArticle - 50, hr), Qt::AlignLeft | Qt::AlignVCenter, couper(p, nom, cArticle - 50));
        p.setFont(police(hr >= 44 ? 17 : 14));
        x = marge + cArticle;
        Langue::drawText(p, QRectF(x, y, cType, hr), Qt::AlignLeft | Qt::AlignVCenter, l.type); x += cType;
        p.setPen(TEAL);
        p.setFont(police(hr >= 44 ? 18 : 15, true));
        Langue::drawText(p, QRectF(x, y, cQte - 14, hr), Qt::AlignRight | Qt::AlignVCenter, nbAchat(l.quantite) + " " + l.unite); x += cQte;
        p.setPen(TEXTE);
        p.setFont(police(hr >= 44 ? 17 : 14));
        Langue::drawText(p, QRectF(x, y, cPrix - 14, hr), Qt::AlignRight | Qt::AlignVCenter, dt(l.prixUnitaire)); x += cPrix;
        p.setFont(police(hr >= 44 ? 17 : 14, true));
        Langue::drawText(p, QRectF(x, y, cMontant - 16, hr), Qt::AlignRight | Qt::AlignVCenter, dt(l.montant()));
        y += hr;
    }
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(marge, y), QPointF(marge + largeur, y));
    y += 30;

    // à droite : total avant remise, remise, total après remise
    const qreal lr = 470, xr = LARGEUR - marge - lr;
    qreal yr = y;
    auto ligne = [&](const QString &etiquette, const QString &valeur, const QColor &couleur) {
        p.setPen(GRIS);
        p.setFont(police(19));
        Langue::drawText(p, QRectF(xr, yr, 280, 34), Qt::AlignLeft | Qt::AlignVCenter, etiquette);
        p.setPen(couleur);
        p.setFont(police(20, true));
        Langue::drawText(p, QRectF(xr + 200, yr, lr - 200, 34), Qt::AlignRight | Qt::AlignVCenter, valeur);
        yr += 38;
    };
    ligne("Total avant remise", dt(m_d.sousTotal()), TEXTE);
    if (m_d.montantRemise() > 0) ligne("Remise " + m_d.remiseTexte(), "− " + dt(m_d.montantRemise()), QColor("#13878A"));
    yr += 6;
    QPainterPath total;
    total.addRoundedRect(QRectF(xr, yr, lr, 74), 14, 14);
    p.fillPath(total, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(19, true));
    Langue::drawText(p, QRectF(xr + 20, yr, 220, 74), Qt::AlignLeft | Qt::AlignVCenter, "Total après remise");
    p.setFont(police(30, true));
    Langue::drawText(p, QRectF(xr + 190, yr, lr - 210, 74), Qt::AlignRight | Qt::AlignVCenter, dt(m_d.total()));
    yr += 86;
    if (m_type == "fa") {                            // facture : réglée ou à payer
        p.setFont(police(17, true));
        const QString t = m_d.payee ? "Payée le " + m_d.datePaiement.toString("dd/MM/yyyy") : QString("À payer");
        const qreal lb = p.fontMetrics().horizontalAdvance(t) + 30;
        const QRectF badge(xr + lr - lb, yr, lb, 34);
        QPainterPath pb;
        pb.addRoundedRect(badge, 17, 17);
        p.fillPath(pb, m_d.payee ? QColor("#E2EEE4") : QColor("#F6EACB"));
        p.setPen(m_d.payee ? QColor("#13878A") : QColor("#C2861E"));
        Langue::drawText(p, badge, Qt::AlignCenter, t);
    }

    // à gauche : cachet ; au milieu : QR code (demande) ou cadre de signature (réception, facture)
    const QString mot = m_type == "bc" ? "COMMANDE" : m_type == "br" ? "REÇU" : m_type == "fa" ? "FACTURE" : "DEMANDE";
    DevisUi::dessinerCachet(p, QPointF(marge + 125, y + 125), 115, mot, quand);
    p.setPen(GRIS);
    p.setFont(police(14));
    Langue::drawText(p, QRectF(marge, y + 246, 250, 22), Qt::AlignCenter, "Cachet de Dar el san3aa");
    const qreal xm = marge + 270, lm = xr - 30 - xm;
    if (m_type == "da" && !m_lien.isEmpty()) {
        const qreal cote = qMin<qreal>(190, lm);
        QrCode::dessiner(p, QRectF(xm + (lm - cote) / 2, y + 6, cote, cote), m_lien.toUtf8());
        p.setPen(TEXTE);
        p.setFont(police(15, true));
        Langue::drawText(p, QRectF(xm, y + cote + 10, lm, 24), Qt::AlignCenter, "Scannez pour accepter");
    } else {
        const QRectF cadre(xm, y, lm, 250);
        p.setPen(QPen(BORD, 2, Qt::DashLine));
        p.drawRoundedRect(cadre, 14, 14);
        p.setPen(GRIS);
        p.setFont(police(15, true));
        Langue::drawText(p, cadre.adjusted(14, 12, -14, -12), Qt::AlignLeft | Qt::AlignTop,
                   m_type == "br" ? "Réceptionné par" : m_type == "da" ? "Bon pour accord" : "Signature du fournisseur");
    }

    QString pied = "Demande d'achat : elle devient un bon de commande dès l'accord du fournisseur.";
    if (m_type == "bc") pied = "Bon de commande : merci de livrer les quantités indiquées et de joindre ce numéro.";
    if (m_type == "br") pied = "Bon de réception : marchandise contrôlée et entrée dans le stock de Dar el san3aa.";
    if (m_type == "fa") pied = "Facture d'achat de la demande " + m_d.numero + ".";
    DevisUi::piedDocument(p, pied, 0, 1);
    p.restore();
}

// =============================================================================
//  ONGLET « ACHATS »
// =============================================================================
void Fournisseurs::annoncer(const QString &cle, const QString &titre, const QString &message, const QString &categorie)
{
    if (notifier) notifier(cle, titre, message, categorie);
}

void Fournisseurs::initialiserAchats()
{
    DemandeAchat::preparerBase();
    // onglets « Fournisseurs | Achats » : à la place du titre « Liste des fournisseurs »
    auto creerOnglets = [this](int i) {
        m_ongletFournisseurs[i] = new QPushButton("Fournisseurs");
        m_ongletAchats[i] = new QPushButton("Achats");
        m_ongletAchats[i]->setToolTip("Demandes d'achat, bons de commande, réceptions et factures des fournisseurs");
        connect(m_ongletFournisseurs[i], &QPushButton::clicked, this, [this] { basculerAchats(false); });
        connect(m_ongletAchats[i], &QPushButton::clicked, this, [this] { basculerAchats(true); });
        return Gabarit::barreOnglets({m_ongletFournisseurs[i], m_ongletAchats[i]});   // v48 : même barre que l'Atelier
    };
    // v48 : les onglets au début de la rangée des filtres (même place que Stock et Atelier)
    ui->filtersLayout->insertWidget(0, creerOnglets(0), 0);

    m_pageAchats = new QFrame;
    m_pageAchats->setObjectName("pageAchats");
    m_pageAchats->setMinimumHeight(472);
    m_pageAchats->setStyleSheet(
        "QFrame#pageAchats{background:white;border:1px solid #EAE2D5;border-radius:12px;}"
        "QTableWidget#tableAchats{background:white;border:none;color:#16363A;font-size:12px;}"
        "QTableWidget#tableAchats::item{border-bottom:1px solid #EAE2D5;padding:2px 6px;}"
        "QTableWidget#tableAchats QHeaderView::section{background:#F3EDE3;color:#13878A;font-weight:bold;font-size:12px;"
        "border:none;padding:8px;}"
        "QPushButton#nouvelleDemande{color:white;border:none;border-radius:10px;padding:0 16px;font-size:13px;font-weight:bold;"
        "background:#13878A;}"
        "QPushButton#nouvelleDemande:hover{background:#13878A;}");
    auto *col = new QVBoxLayout(m_pageAchats);
    col->setContentsMargins(12, 10, 12, 12);
    col->setSpacing(8);
    auto *haut = new QHBoxLayout;
    // (v48 : les onglets restent dans la rangée des filtres, au-dessus des deux pages)
    m_infoAchats = new QLabel;
    m_infoAchats->setStyleSheet("color:#4B6461;font-size:12px;background:transparent;border:none;");
    m_infoAchats->setTextFormat(Qt::RichText);
    haut->addWidget(m_infoAchats, 1);
    auto *nouvelle = new QPushButton("  Nouvelle demande d'achat");
    nouvelle->setObjectName("nouvelleDemande");
    nouvelle->setIcon(DevisUi::iconeQt("doc", "#FFFDF8"));
    nouvelle->setFixedHeight(34);
    nouvelle->setCursor(Qt::PointingHandCursor);
    connect(nouvelle, &QPushButton::clicked, this, [this] { editerDemandeAchat(); afficherAchats(); });
    haut->addWidget(nouvelle);
    col->addLayout(haut);

    m_tableAchats = new QTableWidget(0, 4);
    m_tableAchats->setObjectName("tableAchats");
    m_tableAchats->setHorizontalHeaderLabels({"Achat", "Fournisseur", "Étapes (cliquez pour ouvrir, imprimer ou envoyer)", "Total"});
    m_tableAchats->verticalHeader()->setVisible(false);
    m_tableAchats->verticalHeader()->setDefaultSectionSize(58);
    m_tableAchats->setShowGrid(false);
    m_tableAchats->setSelectionMode(QAbstractItemView::NoSelection);
    m_tableAchats->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tableAchats->setFocusPolicy(Qt::NoFocus);
    QHeaderView *h = m_tableAchats->horizontalHeader();
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    h->setSectionResizeMode(0, QHeaderView::Fixed);
    h->setSectionResizeMode(1, QHeaderView::Fixed);
    h->setSectionResizeMode(2, QHeaderView::Stretch);
    h->setSectionResizeMode(3, QHeaderView::Fixed);
    m_tableAchats->setColumnWidth(0, 175);
    m_tableAchats->setColumnWidth(1, 160);
    m_tableAchats->setColumnWidth(3, 200);
    col->addWidget(m_tableAchats, 1);
    connect(m_tableAchats, &QTableWidget::cellDoubleClicked, this, [this](int r, int) {
        const QString num = m_tableAchats->item(r, 0) ? m_tableAchats->item(r, 0)->data(Qt::UserRole).toString() : QString();
        if (!num.isEmpty()) imprimerDemandeAchat(num);
    });
    ui->mainRow->insertWidget(0, m_pageAchats, 1);
    m_pageAchats->hide();
    connect(ui->searchFournisseur, &QLineEdit::textChanged, this, [this] { if (m_modeAchats) afficherAchats(); });
    basculerAchats(false);
}

void Fournisseurs::basculerAchats(bool achats)
{
    if (!m_pageAchats) return;
    m_modeAchats = achats;
    for (int i = 0; i < 2; ++i) {
        Gabarit::choisirOnglet(achats ? m_ongletAchats[i] : m_ongletFournisseurs[i]);
    }
    ui->supplierTableCard->setVisible(!achats);
    ui->rightColumnWidget->setVisible(!achats);
    m_pageAchats->setVisible(achats);
    for (QWidget *w : {static_cast<QWidget *>(ui->filterType), static_cast<QWidget *>(ui->filterPays),
                       static_cast<QWidget *>(ui->filterDate), static_cast<QWidget *>(ui->btnAjouterFournisseur)})
        w->setVisible(!achats);
    if (m_yearCombo) m_yearCombo->setVisible(!achats);
    ui->searchFournisseur->setPlaceholderText(achats ? "Rechercher un achat : demande, fournisseur, article..."
                                                     : "Rechercher un fournisseur...");
    if (achats) afficherAchats();
    EntreePage::jouer(achats ? static_cast<QWidget *>(m_pageAchats) : static_cast<QWidget *>(ui->supplierTableCard));
}

void Fournisseurs::afficherAchats()
{
    if (!m_tableAchats) return;
    const QList<DemandeAchat> liste = DemandeAchat::lister();
    const QString cherche = ui->searchFournisseur->text().trimmed();
    QTableWidget *t = m_tableAchats;
    t->clearSpans();
    t->setRowCount(0);
    int attente = 0, aRecevoir = 0, aPayer = 0;
    double depense = 0, resteAPayer = 0;
    for (const DemandeAchat &d : liste) {
        if (d.statut == "Envoyée") ++attente;
        if (d.statut == "Acceptée") ++aRecevoir;
        if (d.statut == "Reçue") {
            depense += d.total();
            if (!d.payee) { ++aPayer; resteAPayer += d.total(); }
        }
        QStringList texte = {d.numero, d.fournisseur, d.origine};
        for (const LigneAchat &l : d.lignes) texte << l.article;
        if (!cherche.isEmpty() && !texte.join(' ').contains(cherche, Qt::CaseInsensitive)) continue;
        const int r = t->rowCount();
        t->insertRow(r);
        auto *it = new QTableWidgetItem;
        it->setData(Qt::UserRole, d.numero);
        t->setItem(r, 0, it);
        auto *c0 = new QLabel(QString("<div style='font-weight:bold;color:#13878A;font-size:13px;'>%1</div>"
                                      "<div style='color:#4B6461;font-size:11px;'>%2</div>")
                                  .arg(d.numero, d.origine.isEmpty() ? d.date.toString("dd/MM/yyyy")
                                                                     : d.date.toString("dd/MM/yyyy") + " · " + d.origine.toHtmlEscaped()));
        c0->setContentsMargins(8, 0, 4, 0);
        c0->setToolTip(d.origine);
        t->setCellWidget(r, 0, c0);
        QStringList articles;
        for (const LigneAchat &l : d.lignes) articles << l.article;
        auto *c1 = new QLabel(QString("<div style='color:#16363A;font-weight:bold;'>%1</div>"
                                      "<div style='color:#4B6461;font-size:11px;'>%2</div>")
                                  .arg(d.fournisseur.toHtmlEscaped(), QFontMetrics(font()).elidedText(articles.join(", "), Qt::ElideRight, 150)
                                                                          .toHtmlEscaped()));
        c1->setContentsMargins(6, 0, 4, 0);
        c1->setToolTip(articles.join(", "));
        t->setCellWidget(r, 1, c1);

        // étapes
        auto *etapes = new QWidget;
        auto *le = new QHBoxLayout(etapes);
        le->setContentsMargins(4, 0, 4, 0);
        le->setSpacing(4);
        auto fleche = [&]() {
            auto *f = new QLabel("›");
            f->setStyleSheet("color:#C4ECE2;font-size:16px;font-weight:bold;background:transparent;border:none;");
            le->addWidget(f);
        };
        const QString num = d.numero, st = d.statut;
        QPushButton *bDa = st == "Brouillon" ? DevisUi::etapeVente("Demande " + num, "courant", "doc", "Brouillon : à compléter puis envoyer")
                         : st == "Envoyée"   ? DevisUi::etapeVente("Demande envoyée", "encours", "mail",
                                                                   "En attente de la réponse du fournisseur · cliquez pour renvoyer ou "
                                                                   "noter sa réponse")
                         : st == "Refusée"   ? DevisUi::etapeVente("Demande refusée", "refus", "non", "Le fournisseur a refusé")
                                             : DevisUi::etapeVente("Demande " + num, "fait", "doc",
                                                                   QString("Acceptée %1").arg(d.canal.isEmpty() ? QString()
                                                                                                                : "par " + d.canal.toLower()));
        connect(bDa, &QPushButton::clicked, this, [this, num, st] {
            if (st == "Brouillon") editerDemandeAchat(num);
            else imprimerDemandeAchat(num);
            afficherAchats();
        });
        le->addWidget(bDa);
        if (st != "Refusée") {
            const bool acceptee = st == "Acceptée", recue = st == "Reçue";
            fleche();
            QPushButton *bc = acceptee ? DevisUi::etapeVente("Bon de commande", "courant", "doc", "Imprimer / envoyer au fournisseur")
                            : recue    ? DevisUi::etapeVente("Bon de commande", "fait", "doc", "Cliquez pour voir, imprimer ou envoyer")
                                       : DevisUi::etapeVente("Bon de commande", "attente", "doc", "Quand le fournisseur aura accepté");
            connect(bc, &QPushButton::clicked, this, [this, num] { ouvrirDocumentAchat("bc", num); afficherAchats(); });
            le->addWidget(bc);
            fleche();
            QPushButton *br = acceptee ? DevisUi::etapeVente("Réceptionner", "alerte", "camion",
                                                             "La marchandise est arrivée : les quantités entrent dans le stock")
                            : recue    ? DevisUi::etapeVente("Bon de réception", "fait", "camion",
                                                             "Reçue le " + d.dateReception.toString("dd/MM/yyyy"))
                                       : DevisUi::etapeVente("Bon de réception", "attente", "camion", "À la livraison du fournisseur");
            connect(br, &QPushButton::clicked, this, [this, num, acceptee] {
                if (acceptee) receptionnerAchat(num);
                else ouvrirDocumentAchat("br", num);
                afficherAchats();
            });
            le->addWidget(br);
            fleche();
            QPushButton *fa = !recue   ? DevisUi::etapeVente("Facture", "attente", "facture", "Après la réception")
                            : d.payee  ? DevisUi::etapeVente("Facture payée", "fait", "facture",
                                                             "Réglée le " + d.datePaiement.toString("dd/MM/yyyy"))
                                       : DevisUi::etapeVente("Facture à payer", "encours", "facture", "Cliquez pour voir et marquer payée");
            connect(fa, &QPushButton::clicked, this, [this, num] { ouvrirDocumentAchat("fa", num); afficherAchats(); });
            le->addWidget(fa);
        }
        le->addStretch();
        t->setCellWidget(r, 2, etapes);

        auto *c3 = new QLabel(QString("<div style='font-weight:bold;color:#13878A;font-size:14px;'>%1 DT</div>"
                                      "<div style='color:#4B6461;font-size:11px;'>%2</div>")
                                  .arg(DevisUi::montant(d.total()),
                                       d.remiseTexte().isEmpty() ? QString("sans remise")
                                                                 : QString("avant remise %1 · −%2").arg(DevisUi::montant(d.sousTotal()),
                                                                                                         d.remiseTexte().toHtmlEscaped())));
        c3->setContentsMargins(8, 0, 8, 0);
        c3->setToolTip(calculAchatRiche(d));
        t->setCellWidget(r, 3, c3);
    }
    if (t->rowCount() == 0) {
        t->insertRow(0);
        auto *vide = new QTableWidgetItem(liste.isEmpty() ? QString("Aucun achat : « Nouvelle demande d'achat » pour commencer.")
                                                          : QString("Aucun achat ne correspond à la recherche."));
        vide->setForeground(QColor("#5AA29B"));
        t->setItem(0, 0, vide);
        t->setSpan(0, 0, 1, 4);
    }
    m_infoAchats->setText(QString("<b style='color:#13878A;'>%1</b> en attente &nbsp;·&nbsp; <b style='color:#E2712B;'>%2</b> à "
                                  "réceptionner &nbsp;·&nbsp; <b style='color:#C2861E;'>%3</b> à payer (%4 DT) &nbsp;·&nbsp; "
                                  "<b>%5 DT</b> reçus")
                              .arg(attente).arg(aRecevoir).arg(aPayer).arg(DevisUi::montant(resteAPayer), DevisUi::montant(depense)));
}

// -----------------------------------------------------------------------------
//  Fenêtre de la demande d'achat : fournisseur (e-mail rempli tout seul), articles, remise -> total
// -----------------------------------------------------------------------------
void Fournisseurs::editerDemandeAchat(const QString &numero)
{
    auto demande = std::make_shared<DemandeAchat>();
    const bool existant = !numero.isEmpty() && demande->charger(numero);
    if (existant && demande->statut != "Brouillon") {
        imprimerDemandeAchat(numero);
        return;
    }
    if (!existant) {
        demande->date = QDateTime::currentDateTime();
        demande->dateLivraison = QDate::currentDate().addDays(7);
    }
    const QList<QPair<int, QString>> fournisseurs = DemandeAchat::fournisseurs();
    const QList<DemandeAchat::Article> articles = DemandeAchat::articles();
    QHash<int, DemandeAchat::Article> parId;
    for (const DemandeAchat::Article &a : articles) parId.insert(a.id, a);

    QDialog fenetre(this);
    QFrame *page = DevisUi::fenetreDocument(fenetre, existant ? "Demande d'achat " + demande->numero : "Nouvelle demande d'achat",
                                            1180, 820, this);
    const QString numeroAffiche = existant ? demande->numero : DemandeAchat::prochainNumero();

    // ---- fournisseur ----
    auto *fournisseur = new QComboBox;
    fournisseur->addItem("Choisir un fournisseur…", 0);
    for (const auto &f : fournisseurs) fournisseur->addItem(f.second, f.first);
    auto *email = new QLineEdit;
    email->setPlaceholderText("adresse@fournisseur.tn");
    auto *contact = new QLabel;
    contact->setObjectName("infoCarte");
    auto *carteF = creerCarte("Fournisseur", contact);
    auto *gf = new QGridLayout;
    gf->setHorizontalSpacing(14);
    gf->addWidget(creerChamp("Fournisseur", fournisseur), 0, 0);
    gf->addWidget(creerChamp("E-mail (la demande y est envoyée)", email), 0, 1);
    gf->setColumnStretch(0, 1);
    gf->setColumnStretch(1, 1);
    corpsCarte(carteF)->addLayout(gf);

    // ---- articles ----
    auto *btnAjouter = new QPushButton("+  Ajouter un article");
    btnAjouter->setObjectName("secondaire");
    btnAjouter->setCursor(Qt::PointingHandCursor);
    auto *carteA = creerCarte("Articles à commander", btnAjouter);
    auto *aide = new QLabel("Tissus, fils, boutons, fermetures... du stock. Le prix unitaire proposé est le dernier prix d'achat.");
    aide->setObjectName("texte");
    corpsCarte(carteA)->addWidget(aide);
    auto *zone = new QVBoxLayout;
    zone->setSpacing(10);
    corpsCarte(carteA)->addLayout(zone);

    // ---- remise, livraison, total ----
    auto *remise = new QDoubleSpinBox;
    remise->setRange(0, 100);
    remise->setDecimals(2);
    remise->setSuffix(" %");
    auto *typeRemise = new QComboBox;
    typeRemise->addItems({"%", "DT"});
    typeRemise->setFixedWidth(90);
    auto *livraison = new QDateEdit;
    livraison->setCalendarPopup(true);
    livraison->setDisplayFormat("dd/MM/yyyy");
    livraison->setMinimumDate(QDate::currentDate());
    auto *note = new QTextEdit;
    note->setPlaceholderText("Note pour le fournisseur (facultatif)");
    note->setFixedHeight(64);
    auto *recap = new QLabel;
    recap->setObjectName("infoImpression");
    recap->setTextFormat(Qt::RichText);
    recap->setMinimumWidth(340);
    auto *carteR = creerCarte("Remise, livraison et total");
    auto *gr = new QGridLayout;
    gr->setHorizontalSpacing(14);
    auto *ligneRemise = new QWidget;
    auto *lr = new QHBoxLayout(ligneRemise);
    lr->setContentsMargins(0, 0, 0, 0);
    lr->addWidget(remise, 1);
    lr->addWidget(typeRemise);
    gr->addWidget(creerChamp("Remise du fournisseur", ligneRemise), 0, 0);
    gr->addWidget(creerChamp("Livraison souhaitée", livraison), 0, 1);
    gr->addWidget(creerChamp("Note", note), 1, 0, 1, 2);
    gr->addWidget(recap, 0, 2, 2, 1);
    gr->setColumnStretch(0, 2);
    gr->setColumnStretch(1, 2);
    gr->setColumnStretch(2, 3);
    corpsCarte(carteR)->addLayout(gr);

    struct LigneUi { QFrame *cadre = nullptr; QComboBox *article = nullptr; QDoubleSpinBox *quantite = nullptr, *prix = nullptr;
                     QLabel *info = nullptr, *montant = nullptr; };
    auto lignes = std::make_shared<QList<LigneUi>>();
    auto majTotal = std::make_shared<std::function<void()>>();
    auto *totalBas = new QLabel;
    auto lire = [=]() {
        DemandeAchat d;
        d.remise = remise->value();
        d.remiseEnPourcent = typeRemise->currentIndex() == 0;
        for (const LigneUi &u : *lignes) {
            const int id = u.article->currentData().toInt();
            if (!parId.contains(id)) continue;
            const DemandeAchat::Article &a = parId[id];
            LigneAchat l;
            l.idArticle = id;
            l.article = a.nom;
            l.type = a.type;
            l.couleur = a.couleur;
            l.unite = a.unite;
            l.quantite = u.quantite->value();
            l.prixUnitaire = u.prix->value();
            d.lignes << l;
        }
        return d;
    };
    QDialog *dlg = &fenetre;
    auto ajouterLigne = std::make_shared<std::function<void(int, double, double)>>();
    *ajouterLigne = [=](int idArticle, double quantite, double prix) {
        LigneUi u;
        u.cadre = new QFrame;
        u.cadre->setObjectName("ligneProduit");
        auto *l = new QHBoxLayout(u.cadre);
        l->setContentsMargins(12, 8, 12, 8);
        l->setSpacing(12);
        u.article = new QComboBox;
        u.article->addItem("Choisir un article…", 0);
        for (const DemandeAchat::Article &a : articles) {
            QPixmap pm(14, 14);
            pm.fill(Qt::transparent);
            {
                QPainter pp(&pm);
                pp.setRenderHint(QPainter::Antialiasing);
                pp.setPen(QPen(QColor("#C4ECE2"), 1));
                pp.setBrush(QColor(codeCouleurAchat(a.couleur)));
                pp.drawEllipse(QRectF(0.5, 0.5, 13, 13));
            }
            u.article->addItem(QIcon(pm), QString("%1 · %2").arg(a.nom, a.type), a.id);
        }
        u.article->setMinimumWidth(280);
        u.quantite = new QDoubleSpinBox;
        u.quantite->setRange(0.01, 999999);
        u.quantite->setDecimals(2);
        u.quantite->setValue(quantite > 0 ? quantite : 1);
        u.quantite->setMinimumWidth(140);
        u.prix = new QDoubleSpinBox;
        u.prix->setRange(0, 999999);
        u.prix->setDecimals(3);
        u.prix->setSuffix(" DT");
        u.prix->setMinimumWidth(140);
        u.info = new QLabel;
        u.info->setObjectName("libelle");
        u.info->setTextFormat(Qt::RichText);
        u.montant = new QLabel;
        u.montant->setObjectName("totalLigne");
        u.montant->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        u.montant->setMinimumWidth(130);
        auto *retirer = new QToolButton;
        retirer->setIcon(DevisUi::iconeQt("non", "#B4432F"));
        retirer->setToolTip("Retirer cette ligne");
        retirer->setCursor(Qt::PointingHandCursor);
        retirer->setStyleSheet("QToolButton{border:none;background:transparent;}QToolButton:hover{background:#F6E1DA;border-radius:8px;}");
        auto *colA = new QVBoxLayout;
        colA->setSpacing(4);
        colA->addWidget(u.article);
        colA->addWidget(u.info);
        l->addLayout(colA, 1);
        l->addWidget(creerChamp("Quantité", u.quantite), 0, Qt::AlignTop);
        l->addWidget(creerChamp("Prix unitaire", u.prix), 0, Qt::AlignTop);
        l->addWidget(u.montant);
        l->addWidget(retirer);
        zone->addWidget(u.cadre);
        lignes->append(u);
        QComboBox *cb = u.article;
        QDoubleSpinBox *q = u.quantite, *pr = u.prix;
        QFrame *cadre = u.cadre;
        connect(cb, &QComboBox::currentIndexChanged, dlg, [=](int) {
            const int id = cb->currentData().toInt();
            if (parId.contains(id)) {
                q->setSuffix(" " + parId[id].unite);
                pr->setValue(parId[id].prix);
            }
            (*majTotal)();
        });
        connect(q, &QDoubleSpinBox::valueChanged, dlg, [=](double) { (*majTotal)(); });
        connect(pr, &QDoubleSpinBox::valueChanged, dlg, [=](double) { (*majTotal)(); });
        connect(retirer, &QToolButton::clicked, dlg, [=]() {
            for (int i = 0; i < lignes->size(); ++i)
                if ((*lignes)[i].cadre == cadre) { lignes->removeAt(i); break; }
            cadre->deleteLater();
            QTimer::singleShot(0, dlg, [=] { (*majTotal)(); });
        });
        if (idArticle > 0) {
            const int i = cb->findData(idArticle);
            if (i >= 0) cb->setCurrentIndex(i);
            if (prix >= 0) pr->setValue(prix);
        }
        styleFusion(u.cadre);
        (*majTotal)();
    };
    *majTotal = [=]() {
        const DemandeAchat d = lire();
        for (const LigneUi &u : *lignes) {
            const int id = u.article->currentData().toInt();
            if (!parId.contains(id)) {
                u.info->setText("<span style='color:#5AA29B;'>Choisissez l'article</span>");
                u.montant->setText("—");
                continue;
            }
            const DemandeAchat::Article &a = parId[id];
            u.info->setText(QString("En stock : <b>%1 %2</b>%3")
                                .arg(nbAchat(a.stock), a.unite.toHtmlEscaped(),
                                     a.stock <= a.seuil ? QString(" · <span style='color:#E2712B;'><b>à restocker</b></span>") : QString()));
            u.montant->setText(DevisUi::montant(u.quantite->value() * u.prix->value()) + " DT");
        }
        recap->setText(calculAchatRiche(d));
        totalBas->setText(DevisUi::montant(d.total()) + " DT");
    };
    connect(fournisseur, &QComboBox::currentIndexChanged, &fenetre, [=](int) {
        const int id = fournisseur->currentData().toInt();
        email->setText(id > 0 ? DemandeAchat::emailFournisseur(id) : QString());
        contact->setText(id > 0 ? DemandeAchat::contactFournisseur(id) : QString());
    });
    connect(remise, &QDoubleSpinBox::valueChanged, &fenetre, [=](double) { (*majTotal)(); });
    connect(typeRemise, &QComboBox::currentIndexChanged, &fenetre, [=](int i) {
        remise->setSuffix(i == 0 ? " %" : " DT");
        remise->setDecimals(i == 0 ? 2 : 3);
        remise->setMaximum(i == 0 ? 100 : 999999);
        (*majTotal)();
    });
    connect(btnAjouter, &QPushButton::clicked, &fenetre, [=]() { (*ajouterLigne)(0, 1, -1); });

    if (existant) {
        fournisseur->setCurrentIndex(qMax(0, fournisseur->findData(demande->idFournisseur)));
        email->setText(demande->email);
        typeRemise->setCurrentIndex(demande->remiseEnPourcent ? 0 : 1);
        remise->setValue(demande->remise);
        if (demande->dateLivraison.isValid()) livraison->setDate(qMax(demande->dateLivraison, QDate::currentDate()));
        note->setPlainText(demande->note);
        for (const LigneAchat &l : demande->lignes) (*ajouterLigne)(l.idArticle, l.quantite, l.prixUnitaire);
    } else {
        livraison->setDate(demande->dateLivraison);
    }
    if (lignes->isEmpty()) (*ajouterLigne)(0, 1, -1);

    auto *contenu = new QWidget;
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(28, 20, 24, 20);
    pile->setSpacing(18);
    pile->addWidget(carteF);
    pile->addWidget(carteA);
    pile->addWidget(carteR);
    pile->addStretch();
    auto *btnAnnuler = creerBouton("Annuler", "annulerBas");
    auto *btnEnregistrer = creerBouton("Enregistrer", "annulerBas");
    auto *btnImprimer = creerBouton("Imprimer / envoyer  →", "enregistrerBas");
    btnImprimer->setDefault(true);
    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(creerEntete(existant ? "Demande d'achat " + demande->numero : "Nouvelle demande d'achat",
                                     "Choisissez le fournisseur : son e-mail se remplit seul. Ajoutez les articles, la remise "
                                     "recalcule le total.", numeroAffiche));
    principal->addWidget(creerDefilement(contenu), 1);
    principal->addWidget(creerBarreBas("TOTAL DE LA DEMANDE", totalBas, {btnAnnuler, btnEnregistrer, btnImprimer}));
    connect(btnAnnuler, &QPushButton::clicked, &fenetre, &QDialog::reject);

    QString enregistre;
    auto enregistrer = [&]() -> bool {
        DemandeAchat d = lire();
        d.numero = demande->numero;
        d.date = existant ? demande->date : QDateTime::currentDateTime();
        d.idFournisseur = fournisseur->currentData().toInt();
        d.fournisseur = d.idFournisseur > 0 ? fournisseur->currentText() : QString();
        d.email = email->text().trimmed();
        d.dateLivraison = livraison->date();
        d.note = note->toPlainText().trimmed();
        if (lignes->size() != d.lignes.size()) {
            Dialogue::message(&fenetre, "Demande d'achat", "Choisissez l'article de chaque ligne (ou retirez la ligne vide).", "alerte");
            return false;
        }
        QString err;
        if (!d.enregistrer(&err)) {
            Dialogue::message(&fenetre, "Demande d'achat", err.toHtmlEscaped(), "alerte");
            return false;
        }
        enregistre = d.numero;
        return true;
    };
    connect(btnEnregistrer, &QPushButton::clicked, &fenetre, [&]() {
        if (!enregistrer()) return;
        Dialogue::message(&fenetre, "Demande enregistrée", QString("La demande <b>%1</b> est enregistrée (brouillon).").arg(enregistre),
                           "succes");
        fenetre.done(2);
    });
    bool imprimer = false;
    connect(btnImprimer, &QPushButton::clicked, &fenetre, [&]() {
        if (!enregistrer()) return;
        imprimer = true;
        fenetre.accept();
    });
    styleFusion(page);
    fenetre.exec();
    if (imprimer && !enregistre.isEmpty()) imprimerDemandeAchat(enregistre);
}

// -----------------------------------------------------------------------------
//  Demande d'achat : aperçu, impression, e-mail, réponse du fournisseur
// -----------------------------------------------------------------------------
void Fournisseurs::imprimerDemandeAchat(const QString &numero)
{
    DemandeAchat d;
    if (!d.charger(numero)) return;
    const bool attend = d.statut == "Brouillon" || d.statut == "Envoyée";
    const QString lien = attend ? ServeurSuivi::instance().lienAchat(numero) : QString();
    QDialog impression(this);
    QFrame *page = DevisUi::fenetreDocument(impression, "Demande d'achat " + numero, 1240, 880, this);
    auto *calcul = new QLabel(calculAchatRiche(d));
    calcul->setObjectName("infoImpression");
    calcul->setTextFormat(Qt::RichText);
    calcul->setWordWrap(true);
    auto *envoyer = new QCheckBox(DevisUi::emailValide(d.email) ? QString("Envoyer aussi par e-mail à %1").arg(d.email)
                                                                : QString("Pas d'e-mail valide pour ce fournisseur"));
    envoyer->setChecked(attend && DevisUi::emailValide(d.email));
    envoyer->setEnabled(attend && DevisUi::emailValide(d.email));
    auto *btnSeul = new QPushButton("  Envoyer par e-mail");
    btnSeul->setObjectName("secondaire");
    btnSeul->setIcon(DevisUi::iconeQt("mail", "#13878A"));
    btnSeul->setCursor(Qt::PointingHandCursor);
    btnSeul->setEnabled(DevisUi::emailValide(d.email));
    QList<QWidget *> options = {calcul, envoyer, btnSeul};
    QString reponse;                                  // réponse notée dans la fenêtre (téléphone, e-mail)
    if (attend) {
        auto *ok = new QPushButton("  Acceptée par le fournisseur");
        ok->setObjectName("secondaire");
        ok->setIcon(DevisUi::iconeQt("ok", "#13878A"));
        auto *non = new QPushButton("  Refusée par le fournisseur");
        non->setObjectName("secondaire");
        non->setIcon(DevisUi::iconeQt("non", "#B4432F"));
        for (QPushButton *b : {ok, non}) {
            b->setCursor(Qt::PointingHandCursor);
            b->setToolTip("Le fournisseur a répondu par téléphone ou par e-mail");
            options << b;
        }
        connect(ok, &QPushButton::clicked, &impression, [&] { reponse = "accepter"; impression.reject(); });
        connect(non, &QPushButton::clicked, &impression, [&] { reponse = "refuser"; impression.reject(); });
    }
    auto creer = [d, lien](QString *resume) -> std::shared_ptr<DocumentImprimable> {
        *resume = QString("<b>%1</b> · %2<br>%3 article(s) · %4").arg(d.numero, d.fournisseur.toHtmlEscaped()).arg(d.lignes.size()).arg(d.statut);
        return std::make_shared<AchatImprimable>(d, "da", lien);
    };
    pageImpression(page, "Demande d'achat " + numero, d.fournisseur + " · aperçu, PDF / PNG / imprimante, envoi par e-mail",
                   d.statut, options, creer, "demande_achat_" + numero, [&impression]() { impression.accept(); });
    bool annule = false, seul = false;
    for (QPushButton *b : page->findChildren<QPushButton *>())
        if (Langue::texteOriginal(b) == "Annuler") connect(b, &QPushButton::clicked, &impression, [&annule]() { annule = true; });
    connect(btnSeul, &QPushButton::clicked, &impression, [&]() { seul = true; impression.accept(); });
    impression.exec();
    const bool imprime = !seul && !annule && reponse.isEmpty() && impression.result() == QDialog::Accepted;
    if (!reponse.isEmpty()) {
        repondreDemandeAchat(numero, reponse == "accepter");
        return;
    }
    if (imprime && attend) {                          // remise au fournisseur : elle part dans la table ACHAT
        QString err;
        if (!DemandeAchat::envoyer(numero, &err)) Dialogue::message(this, "Demande d'achat", err.toHtmlEscaped(), "alerte");
        else if (stockModifie) stockModifie();
    }
    if (seul || (imprime && envoyer->isChecked())) envoyerDemandeAchat(numero);
    afficherAchats();
}

void Fournisseurs::envoyerDemandeAchat(const QString &numero, int attente)
{
    // adresse internet en train de démarrer : on l'attend pour que les boutons marchent sur le téléphone
    if (ServeurSuivi::instance().tunnelEnDemarrage() && attente < 25) {
        QTimer::singleShot(1000, this, [this, numero, attente] { envoyerDemandeAchat(numero, attente + 1); });
        return;
    }
    QString err;
    if (!DemandeAchat::envoyer(numero, &err)) {
        Dialogue::message(this, "Demande d'achat", err.toHtmlEscaped(), "alerte");
        return;
    }
    if (stockModifie) stockModifie();
    DemandeAchat d;
    if (!d.charger(numero)) return;
    if (!DevisUi::emailValide(d.email)) {
        Dialogue::message(this, "E-mail non envoyé", QString("%1 n'a pas d'adresse e-mail valide.").arg(d.fournisseur), "alerte");
        return;
    }
    const QString lien = ServeurSuivi::instance().lienAchat(numero);
    const QString pdf = DevisUi::dossierDocuments("achats") + "/" + numero + ".pdf";
    if (!AchatImprimable(d, "da", lien).exporterPdf(pdf, 1, &err)) {
        Dialogue::message(this, "E-mail non envoyé", err, "alerte");
        return;
    }
    const QString nom = d.fournisseur, mail = d.email;
    MailLivraison::envoyerMessage(this, d.email, sujetAchat("da", d, numero), corpsAchat("da", d, numero, lien), pdf,
                                  "demande_achat_" + numero + ".pdf", DevisUi::iconesMail(),
                                  [this, numero, nom, mail](bool ok, const QString &erreur) {
        if (!ok) {
            Dialogue::message(this, "E-mail non envoyé", QString("La demande %1 n'a pas pu être envoyée à %2 :<br>%3")
                                                              .arg(numero, mail, erreur.toHtmlEscaped()), "alerte");
            return;
        }
        annoncer("achat-envoye-" + numero, "Demande d'achat " + numero + " envoyée",
                 QString("%1 (%2) a reçu la demande : en attente de sa réponse").arg(nom, mail), "fournisseur");
        if (m_modeAchats) afficherAchats();
    });
}

void Fournisseurs::repondreDemandeAchat(const QString &numero, bool accepte)
{
    DemandeAchat d;
    if (!d.charger(numero)) return;
    // fenêtre commune (design/fenetres.cpp) : 0 = Annuler, 1 = Par téléphone, 2 = Par e-mail
    const int rep = Fenetre::choisir(this, accepte ? "Commande acceptée" : "Commande refusée",
                                     accepte ? QString("%1 accepte la demande %2 (%3 DT) ?\n\nElle devient un bon de commande.")
                                                   .arg(d.fournisseur, numero, DevisUi::montant(d.total()))
                                             : QString("%1 refuse la demande %2 ?").arg(d.fournisseur, numero),
                                     {"Annuler", "Par téléphone", "Par e-mail"}, Fenetre::Question, 2,
                                     "Comment le fournisseur a-t-il répondu ?");
    if (rep != 1 && rep != 2) return;
    const QString canal = rep == 1 ? "Téléphone" : "E-mail";
    QString err;
    const bool ok = accepte ? DemandeAchat::accepter(numero, canal, &err) : DemandeAchat::refuser(numero, canal, &err);
    if (!ok) {
        Dialogue::message(this, "Demande d'achat", err.toHtmlEscaped(), "alerte");
        return;
    }
    if (stockModifie) stockModifie();
    reponseAchatRecue(numero, accepte ? "achat-accepte" : "achat-refuse");
}

// Mur « à faire » de l'accueil : l'étape suivante d'un achat, avec les questions de la page Achats
void Fournisseurs::avancerAchat(const QString &numero)
{
    DemandeAchat d;
    if (!d.charger(numero)) return;
    if (d.statut == "Envoyée") repondreDemandeAchat(numero, true);
    else if (d.statut == "Acceptée") receptionnerAchat(numero);
    else if (d.statut == "Reçue" && !d.payee) payerAchat(numero);
}

void Fournisseurs::reponseAchatRecue(const QString &numero, const QString &evenement)
{
    DemandeAchat d;
    if (!d.charger(numero)) return;
    const bool accepte = evenement == "achat-accepte";
    annoncer("achat-" + evenement + "-" + numero,
             accepte ? QString("Demande %1 acceptée : bon de commande").arg(numero) : QString("Demande %1 refusée").arg(numero),
             QString("%1 a %2 la commande (%3 DT)%4").arg(d.fournisseur, accepte ? "accepté" : "refusé", DevisUi::montant(d.total()),
                                                         d.canal.isEmpty() ? QString() : " · " + d.canal.toLower()),
             accepte ? "fournisseur" : "alerte");
    if (stockModifie) stockModifie();
    if (m_modeAchats) afficherAchats();
}

// -----------------------------------------------------------------------------
//  Bon de commande, bon de réception, facture : aperçu, impression, e-mail + l'action de l'étape
// -----------------------------------------------------------------------------
void Fournisseurs::ouvrirDocumentAchat(const QString &type, const QString &numero)
{
    DemandeAchat d;
    if (!d.charger(numero)) return;
    const QString titre = AchatImprimable::titreType(type) + " " + AchatImprimable(d, type).numeroType();
    QDialog impression(this);
    QFrame *page = DevisUi::fenetreDocument(impression, titre, 1240, 880, this);
    auto *calcul = new QLabel(calculAchatRiche(d));
    calcul->setObjectName("infoImpression");
    calcul->setTextFormat(Qt::RichText);
    calcul->setWordWrap(true);
    auto *btnMail = new QPushButton(DevisUi::emailValide(d.email) ? QString("  Envoyer par e-mail") : QString("  Pas d'e-mail"));
    btnMail->setObjectName("secondaire");
    btnMail->setIcon(DevisUi::iconeQt("mail", "#13878A"));
    btnMail->setCursor(Qt::PointingHandCursor);
    btnMail->setEnabled(DevisUi::emailValide(d.email));
    btnMail->setToolTip(d.email);
    connect(btnMail, &QPushButton::clicked, &impression, [this, type, numero] { envoyerDocumentAchat(type, numero); });
    QList<QWidget *> options = {calcul, btnMail};
    QString action;
    if (type == "bc" && d.statut == "Acceptée") {
        auto *b = new QPushButton("  Réceptionner la marchandise");
        b->setObjectName("secondaire");
        b->setIcon(DevisUi::iconeQt("camion", "#13878A"));
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, &impression, [&] { action = "reception"; impression.reject(); });
        options << b;
    }
    if (type == "fa" && d.statut == "Reçue" && !d.payee) {
        auto *b = new QPushButton("  Marquer la facture payée");
        b->setObjectName("secondaire");
        b->setIcon(DevisUi::iconeQt("ok", "#13878A"));
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, &impression, [&] { action = "payer"; impression.reject(); });
        options << b;
    }
    auto creer = [d, type, titre](QString *resume) -> std::shared_ptr<DocumentImprimable> {
        *resume = QString("<b>%1</b><br>%2 · %3").arg(titre, d.fournisseur.toHtmlEscaped(), d.statut);
        return std::make_shared<AchatImprimable>(d, type);
    };
    QString fichier = titre.toLower();
    fichier.replace(QRegularExpression("[^a-z0-9]+"), "_");
    pageImpression(page, titre, d.fournisseur + " · aperçu, PDF / PNG / imprimante, envoi par e-mail", d.numero, options, creer,
                   fichier, [&impression]() { impression.accept(); });
    impression.exec();
    if (action == "reception") receptionnerAchat(numero);
    else if (action == "payer") payerAchat(numero);
}

void Fournisseurs::envoyerDocumentAchat(const QString &type, const QString &numero)
{
    DemandeAchat d;
    if (!d.charger(numero)) return;
    if (!DevisUi::emailValide(d.email)) {
        Dialogue::message(this, "E-mail non envoyé", QString("%1 n'a pas d'adresse e-mail valide.").arg(d.fournisseur), "alerte");
        return;
    }
    AchatImprimable doc(d, type);
    const QString num = doc.numeroType();
    const QString pdf = DevisUi::dossierDocuments("achats") + "/" + num + ".pdf";
    QString err;
    if (!doc.exporterPdf(pdf, 1, &err)) {
        Dialogue::message(this, "E-mail non envoyé", err, "alerte");
        return;
    }
    const QString titre = AchatImprimable::titreType(type) + " " + num, nom = d.fournisseur, mail = d.email;
    MailLivraison::envoyerMessage(this, d.email, sujetAchat(type, d, num), corpsAchat(type, d, num, QString()), pdf,
                                  QFileInfo(pdf).fileName(), DevisUi::iconesMail(),
                                  [this, titre, nom, mail, numero](bool ok, const QString &erreur) {
        if (!ok) {
            Dialogue::message(this, "E-mail non envoyé", QString("%1 n'a pas pu être envoyé à %2 :<br>%3")
                                                              .arg(titre, mail, erreur.toHtmlEscaped()), "alerte");
            return;
        }
        annoncer("achat-doc-" + numero, titre + " envoyé", QString("%1 l'a reçu par e-mail (%2)").arg(nom, mail), "fournisseur");
    });
}

void Fournisseurs::receptionnerAchat(const QString &numero)
{
    DemandeAchat d;
    if (!d.charger(numero)) return;
    QStringList lignes;
    for (const LigneAchat &l : d.lignes)
        if (l.statutAchat == "Acceptée")
            lignes << QString("• <b>%1 %2</b> de %3").arg(nbAchat(l.quantite), l.unite.toHtmlEscaped(), l.article.toHtmlEscaped());
    if (!Dialogue::confirmer(this, "Réceptionner · " + numero,
                              QString("La marchandise de <b>%1</b> est arrivée ?<br><br>%2<br><br>Ces quantités entrent dans le "
                                      "stock et le <b>bon de réception</b> est prêt.").arg(d.fournisseur.toHtmlEscaped(), lignes.join("<br>")),
                              "Réceptionner"))
        return;
    QString err;
    if (!DemandeAchat::receptionner(numero, &err)) {
        Dialogue::message(this, "Réception", err.toHtmlEscaped(), "alerte");
        return;
    }
    if (stockModifie) stockModifie();
    annoncer("achat-recu-" + numero, "Marchandise reçue · " + numero,
             QString("%1 : %2 article(s) entré(s) dans le stock · facture %3 à payer").arg(d.fournisseur).arg(d.lignes.size())
                 .arg(DevisUi::montant(d.total()) + " DT"),
             "stock");
    Dialogue::message(this, "Marchandise reçue",
                       QString("Les quantités de <b>%1</b> sont dans le stock. Le bon de réception <b>%2</b> peut être imprimé, "
                               "et la facture est à payer.").arg(numero, d.numeroDocument("BR")),
                       "succes");
    if (m_modeAchats) afficherAchats();
}

void Fournisseurs::payerAchat(const QString &numero)
{
    DemandeAchat d;
    if (!d.charger(numero)) return;
    if (!Dialogue::confirmer(this, "Facture payée", QString("La facture <b>%1</b> de <b>%2</b> (%3 DT) est réglée ?")
                                                         .arg(d.numeroDocument("FA"), d.fournisseur.toHtmlEscaped(),
                                                              DevisUi::montant(d.total())),
                              "Marquer payée"))
        return;
    QString err;
    if (!DemandeAchat::payer(numero, &err)) {
        Dialogue::message(this, "Facture", err.toHtmlEscaped(), "alerte");
        return;
    }
    annoncer("achat-paye-" + numero, "Facture " + d.numeroDocument("FA") + " payée",
             QString("%1 · %2 DT").arg(d.fournisseur, DevisUi::montant(d.total())), "fournisseur");
    if (m_modeAchats) afficherAchats();
}

// =============================================================================
//  Imprimer (page des achats) : l'utilisateur choisit l'achat puis l'étape à imprimer
//  (demande d'achat, bon de commande, bon de réception, facture), ou la liste de tous les achats.
// =============================================================================
void Fournisseurs::imprimerAchats()
{
    const QList<DemandeAchat> liste = DemandeAchat::lister();
    auto *achat = new QComboBox;
    achat->addItem("Liste de tous les achats", QString());
    achat->insertSeparator(1);
    for (const DemandeAchat &d : liste)
        achat->addItem(QString("%1 · %2 (%3)").arg(d.numero, d.fournisseur, d.statut), d.numero);
    achat->setMaxVisibleItems(14);
    auto *etape = new QComboBox;
    auto remplirEtapes = [achat, etape, liste]() {
        const QSignalBlocker bloc(etape);
        const QString avant = etape->currentData().toString();
        etape->clear();
        const QString num = achat->currentData().toString();
        etape->setEnabled(!num.isEmpty());
        for (const DemandeAchat &d : liste) {
            if (d.numero != num) continue;
            etape->addItem("Demande d'achat " + d.numero, "da");
            if (d.statut == "Acceptée" || d.statut == "Reçue") etape->addItem("Bon de commande " + d.numeroDocument("BC"), "bc");
            if (d.statut == "Reçue") {
                etape->addItem("Bon de réception " + d.numeroDocument("BR"), "br");
                etape->addItem("Facture " + d.numeroDocument("FA"), "fa");
            }
        }
        if (etape->count() == 0) etape->addItem("Toutes les étapes de chaque achat", QString());
        const int i = etape->findData(avant);
        etape->setCurrentIndex(i >= 0 ? i : etape->count() - 1);   // par défaut : la dernière étape faite
    };
    remplirEtapes();
    connect(achat, &QComboBox::currentIndexChanged, this, [remplirEtapes] { remplirEtapes(); });

    auto creer = [achat, etape, liste](QString *resume) -> std::shared_ptr<ProduitInterface::DocumentImprimable> {
        const QString num = achat->currentData().toString();
        for (const DemandeAchat &d : liste) {
            if (d.numero != num || num.isEmpty()) continue;
            const QString type = etape->currentData().toString().isEmpty() ? QStringLiteral("da") : etape->currentData().toString();
            *resume = QString("<b>%1</b> · %2<br>%3 article(s) · %4").arg(etape->currentText(), d.fournisseur.toHtmlEscaped())
                          .arg(d.lignes.size()).arg(d.statut);
            return std::make_shared<AchatImprimable>(d, type, QString());
        }
        QList<TableauImprimable::Ligne> lignes;
        double total = 0;
        for (const DemandeAchat &d : liste) {
            QStringList articles;
            for (const LigneAchat &l : d.lignes) articles << l.article;
            total += d.total();
            const QColor c = d.statut == "Refusée" ? QColor("#B4432F") : d.statut == "Reçue" ? QColor("#13878A") : QColor("#E2712B");
            QString etapes = "Demande";
            if (d.statut == "Acceptée" || d.statut == "Reçue") etapes += " › Bon de commande";
            if (d.statut == "Reçue") etapes += " › Réception › Facture" + QString(d.payee ? " payée" : " à payer");
            lignes << TableauImprimable::Ligne{{d.numero, QColor("#13878A"), true},
                                               {d.fournisseur + "\n" + articles.join(", "), QColor(), false},
                                               {d.date.isValid() ? d.date.toString("dd/MM/yyyy") : QStringLiteral("—")},
                                               {d.statut, c, true},
                                               {etapes},
                                               {DevisUi::montant(d.total()) + " DT", QColor("#13878A"), true}};
        }
        auto doc = std::make_shared<TableauImprimable>(
            "Achats aux fournisseurs", "Dar el san3aa  ·  Atelier de confection — achats",
            QString("Édité le %1   ·   %2 achat(s)").arg(QDate::currentDate().toString("dd/MM/yyyy")).arg(lignes.size()),
            QList<TableauImprimable::Colonne>{{"N°", 10}, {"Fournisseur et articles", 28}, {"Date", 11}, {"Statut", 11},
                                              {"Étapes", 24}, {"Total", 14}},
            lignes, QString("Total des achats : %1 DT").arg(DevisUi::montant(total)));
        *resume = QString("<b>%1 achat(s)</b> · %2 page(s) A4").arg(lignes.size()).arg(doc->nombrePages());
        return doc;
    };
    ouvrirImpressionListe(this, "Imprimer un achat",
                          "Choisissez l'achat puis l'étape : demande, bon de commande, bon de réception ou facture.",
                          QString("%1 achat(s)").arg(liste.size()),
                          {ProduitInterface::creerChamp("Achat", achat), ProduitInterface::creerChamp("Étape à imprimer", etape)},
                          creer, "achats_dar_el_san3aa");
}

// =============================================================================
//  ARDUINO : CHRONO DE PRODUCTION (branche arduino-akrem-ali) - partie GRAPHIQUE
//  Page Fournisseurs, bouton « Chrono » : l'Arduino chronomètre la production d'un
//  fournisseur et envoie des lignes terminées par \n : READY, START, STOP,MM:SS.
//  Au STOP, le temps est enregistré dans Oracle (FOURNISSEUR.TEMPS_PROD).
//  La liaison série (QSerialPort) est ouverte dans la fenêtre.
// =============================================================================


// Arduino officiel / clone CH340 / FTDI
static bool ressembleArduinoChrono(const QSerialPortInfo &info)
{
    const QString d = (info.description() + " " + info.manufacturer()).toLower();
    return info.vendorIdentifier() == 0x2341 || info.vendorIdentifier() == 0x2A03
           || info.vendorIdentifier() == 0x1A86 || info.vendorIdentifier() == 0x0403
           || d.contains("arduino") || d.contains("ch340") || d.contains("usb-serial")
           || d.contains("usb serial") || d.contains("ftdi");
}


void Fournisseurs::ouvrirChrono()
{
    QVector<SupplierData> &gSuppliers = fournisseursCharges();
    // fournisseur coché dans le tableau (sinon le premier) : on peut le changer dans la fenêtre
    QString codeCoche;
    for (int row = 0; row < ui->tableFournisseurs->rowCount() && codeCoche.isEmpty(); ++row) {
        QWidget *w = ui->tableFournisseurs->cellWidget(row, 0);
        QCheckBox *check = w ? w->findChild<QCheckBox *>() : nullptr;
        if (check && check->isChecked())
            if (QTableWidgetItem *it = ui->tableFournisseurs->item(row, 1))
                codeCoche = it->data(Qt::UserRole + 7).toString();
    }

    QDialog fenetre(this);
    fenetre.setWindowTitle("Chrono de production : Arduino");
    const FenetreArduino::Cadre cadre = FenetreArduino::construire(
        fenetre, "chrono", "Chrono de production", "Bouton + chronomètre (Arduino)",
        "Choisissez le fournisseur, puis appuyez sur le bouton de l'Arduino pour lancer le chrono.\n\n"
        "Au deuxième appui, le temps (minutes : secondes) est enregistré pour ce fournisseur.",
        QSize(960, 620));
    auto *racine = cadre.contenu;
    racine->addWidget(FenetreArduino::entete("Temps de production",
                                             "Le dernier temps mesuré est gardé dans la fiche du fournisseur"));

    // ---------- fournisseur ----------
    auto *carteFour = new QFrame;
    carteFour->setObjectName("carte");
    auto *ligneFour = new QHBoxLayout(carteFour);
    ligneFour->setContentsMargins(20, 14, 20, 14);
    ligneFour->setSpacing(12);
    auto *comboFour = new QComboBox;
    comboFour->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    for (const SupplierData &s : gSuppliers)
        comboFour->addItem(QString("%1  ·  %2").arg(s.id, s.name), s.id);
    const int iCoche = comboFour->findData(codeCoche);
    if (iCoche >= 0) comboFour->setCurrentIndex(iCoche);
    ligneFour->addWidget(new QLabel("Fournisseur :"));
    ligneFour->addWidget(comboFour, 1);
    racine->addWidget(carteFour);

    // ---------- cadran ----------
    auto *carteCadran = new QFrame;
    carteCadran->setObjectName("carte");
    auto *vc = new QVBoxLayout(carteCadran);
    vc->setContentsMargins(20, 22, 20, 22);
    vc->setSpacing(6);
    auto *etatChrono = new QLabel("EN ATTENTE DE L'ARDUINO");
    etatChrono->setObjectName("etatChrono");
    etatChrono->setAlignment(Qt::AlignCenter);
    auto *cadranChrono = new QLabel("00:00");
    cadranChrono->setObjectName("cadranChrono");
    cadranChrono->setAlignment(Qt::AlignCenter);
    auto *noteChrono = new QLabel;
    noteChrono->setObjectName("noteChrono");
    noteChrono->setAlignment(Qt::AlignCenter);
    noteChrono->setWordWrap(true);
    vc->addWidget(etatChrono);
    vc->addWidget(cadranChrono);
    vc->addWidget(noteChrono);
    racine->addWidget(carteCadran, 1);

    auto indexFour = [comboFour, &gSuppliers]() -> int {
        const QString code = comboFour->currentData().toString();
        for (int i = 0; i < gSuppliers.size(); ++i)
            if (gSuppliers[i].id == code) return i;
        return -1;
    };
    auto majDernier = [=, &gSuppliers]() {
        const int i = indexFour();
        noteChrono->setText(i >= 0 && !gSuppliers[i].tempsProd.isEmpty()
                                ? "Dernier temps enregistré : " + gSuppliers[i].tempsProd
                                : QString("Aucun temps enregistré pour ce fournisseur"));
        noteChrono->setStyleSheet("");
    };
    connect(comboFour, &QComboBox::currentIndexChanged, &fenetre, [=](int) { majDernier(); });
    majDernier();

    // ---------- essai sans Arduino ----------
    auto *ligneEssai = new QHBoxLayout;
    ligneEssai->setSpacing(8);
    auto *btnDebut = new QPushButton("Simuler START");
    auto *btnFin = new QPushButton("Simuler STOP");
    auto *texteEssai = new QLabel("Essai :");
    ligneEssai->addWidget(texteEssai);
    ligneEssai->addWidget(btnDebut);
    ligneEssai->addWidget(btnFin);
    FenetreArduino::cacherEssai(&fenetre, {texteEssai, btnDebut, btnFin});
    ligneEssai->addStretch();
    racine->addLayout(ligneEssai);

    // ---------- Arduino ----------
    QSerialPort serie;          // câble USB de l'Arduino du chrono
    QByteArray tampon;          // octets reçus, pas encore une ligne complète
    bool modifie = false;       // au moins un temps enregistré
    QElapsedTimer depuisStart;  // temps écoulé depuis START (cadran qui tourne, « Simuler STOP »)
    QTimer tic;                 // le cadran avance chaque seconde pendant le chrono
    tic.setInterval(250);
    QObject::connect(&tic, &QTimer::timeout, &fenetre, [&]() {
        const qint64 sec = depuisStart.elapsed() / 1000;
        cadranChrono->setText(QString("%1:%2").arg(qMin<qint64>(99, sec / 60), 2, 10, QChar('0'))
                                  .arg(sec % 60, 2, 10, QChar('0')));
    });
    QLabel *etat = cadre.etat;
    QComboBox *comboPort = cadre.port;
    QPushButton *btnConnecter = cadre.connecter;

    auto majConnexion = [&]() {
        const bool c = serie.isOpen();
        btnConnecter->setText(c ? "Déconnecter" : "Connecter");
        comboPort->setEnabled(!c);
        if (!c) {
            const QString avant = comboPort->currentText();
            comboPort->clear();
            comboPort->addItem("Détection automatique");
            for (const QSerialPortInfo &p : QSerialPortInfo::availablePorts())
                comboPort->addItem(p.portName());
            const int i = comboPort->findText(avant);
            if (i >= 0) comboPort->setCurrentIndex(i);
        }
    };
    auto connecter = [&]() {
        tampon.clear();
        int r;
        if (comboPort->currentIndex() > 0) {   // port choisi à la main
            QSerialPort *s = &serie;
            s->setPortName(comboPort->currentText());
            r = s->open(QSerialPort::ReadWrite) ? 0 : 1;
            if (r == 0) {
                s->setBaudRate(QSerialPort::Baud9600);
                s->setDataBits(QSerialPort::Data8);
                s->setParity(QSerialPort::NoParity);
                s->setStopBits(QSerialPort::OneStop);
                s->setFlowControl(QSerialPort::NoFlowControl);
            }
        } else {
            // détection automatique : le port du lecteur RFID est laissé de côté ; on prend le
            // premier autre Arduino libre (la balance rend tout seul le port du chrono)
            r = -1;
            QSerialPort *s = &serie;
            const auto infos = QSerialPortInfo::availablePorts();
            for (const QSerialPortInfo &info : infos) {
                if (PointageRfid::portReserve(info.portName())) continue;
                if (!ressembleArduinoChrono(info) && infos.size() > 1) continue;
                s->setPortName(info.portName());
                if (!s->open(QSerialPort::ReadWrite)) { r = 1; continue; }   // occupé : suivant
                s->setBaudRate(QSerialPort::Baud9600);
                s->setDataBits(QSerialPort::Data8);
                s->setParity(QSerialPort::NoParity);
                s->setStopBits(QSerialPort::OneStop);
                s->setFlowControl(QSerialPort::NoFlowControl);
                r = 0;
                break;
            }
        }
        const QString port = serie.portName();
        if (r == 0)
            etat->setText(QString("<b style='color:#9BE7B5'>●</b> Arduino connecté sur <b>%1</b> "
                                  "(il redémarre : 2 s)").arg(port));
        else if (r == 1)
            etat->setText("<b style='color:#FFB38A'>●</b> Port trouvé mais impossible de l'ouvrir "
                          "(fermez le moniteur série de l'IDE Arduino)");
        else
            etat->setText("<b style='color:#FFB38A'>●</b> Non connecté · Aucun Arduino trouvé (câble USB branché ?)");
        majConnexion();
    };

    auto enregistrer = [&](const QString &temps) {
        const int i = indexFour();
        if (i < 0) return;
        QString err;
        if (Fournisseur::modifierTempsProd(gSuppliers[i].id, temps, &err)) {
            gSuppliers[i].tempsProd = temps;
            modifie = true;
            noteChrono->setText(QString("Temps %1 enregistré pour %2 ✓").arg(temps, gSuppliers[i].name));
            noteChrono->setStyleSheet("color:#3F7A58;font-weight:bold;");
        } else {
            noteChrono->setText("Base : " + err);
            noteChrono->setStyleSheet("color:#C0392B;");
        }
    };
    auto traiterLigne = [&](const QString &ligne) {
        if (ligne == "READY") {
            tic.stop();
            etatChrono->setText("PRÊT · APPUYEZ SUR LE BOUTON");
            cadranChrono->setText("00:00");
        } else if (ligne == "START") {
            etatChrono->setText("EN COURS…");
            cadranChrono->setText("00:00");
            depuisStart.start();
            tic.start();
        } else if (ligne.startsWith("STOP,")) {
            const QString temps = ligne.mid(5).trimmed();   // « MM:SS »
            static const QRegularExpression re("^\\d{2}:\\d{2}$");
            if (!re.match(temps).hasMatch()) return;        // ligne abîmée : ignorée
            tic.stop();
            etatChrono->setText("TERMINÉ");
            cadranChrono->setText(temps);
            enregistrer(temps);
        }
    };
    // readyRead peut donner une demi-ligne : on coupe le tampon à chaque \n
    connect(&serie, &QSerialPort::readyRead, &fenetre, [&]() {
        tampon += serie.readAll();
        int pos;
        while ((pos = tampon.indexOf('\n')) >= 0) {
            const QString ligne = QString::fromUtf8(tampon.left(pos)).trimmed();
            tampon.remove(0, pos + 1);
            if (!ligne.isEmpty()) traiterLigne(ligne);
        }
    });
    connect(btnConnecter, &QPushButton::clicked, &fenetre, [&]() {
        if (serie.isOpen()) {
            serie.close();
            etat->setText("<b style='color:#FFB38A'>●</b> Déconnecté");
            majConnexion();
        } else {
            connecter();
        }
    });
    connect(btnDebut, &QPushButton::clicked, &fenetre, [&]() { traiterLigne("START"); });
    connect(btnFin, &QPushButton::clicked, &fenetre, [&]() {
        const qint64 s = depuisStart.isValid() ? depuisStart.elapsed() / 1000 : 0;
        traiterLigne(QString("STOP,%1:%2").arg(qMin<qint64>(99, s / 60), 2, 10, QChar('0'))
                         .arg(s % 60, 2, 10, QChar('0')));
    });

    connecter();
    fenetre.exec();
    if (serie.isOpen()) serie.close();
    if (modifie) refreshSupplierTable();
}
