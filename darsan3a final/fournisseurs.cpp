#include "fournisseurs.h"
#include "ui_fournisseurs.h"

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

// ---------------------------------------------------------------------------
// Star rating widget (declared in fournisseurs.h)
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

    for (int i = 0; i < kStars; ++i) {
        const QPointF c(i * (kStarSize + kGap) + outer, height() / 2.0);

        QPainterPath star;
        for (int k = 0; k < 10; ++k) {
            const double r = (k % 2 == 0) ? outer : inner;
            const double a = qDegreesToRadians(-90.0 + k * 36.0);
            const QPointF pt(c.x() + r * qCos(a), c.y() + r * qSin(a));
            if (k == 0) star.moveTo(pt); else star.lineTo(pt);
        }
        star.closeSubpath();

        const bool filled = i < shown;
        p.setPen(QPen(filled ? QColor("#E0A100") : QColor("#C5D8DB"), 1, Qt::SolidLine,
                      Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(filled ? QColor("#F7B500") : QColor("#EEF5F6"));
        p.drawPath(star);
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
    explicit DonutWidget(QWidget *parent = nullptr) : QWidget(parent) {}

protected:
    void paintEvent(QPaintEvent *) override
    {
        struct Part { double percent; QColor color; };
        const Part parts[] = {
            {33, QColor("#1F7A8C")},   // Tissu
            {25, QColor("#F7931E")},   // Accessoires
            {17, QColor("#3B82F6")},   // Fil
            {17, QColor("#8A6BD6")},   // Matieres premieres
            { 8, QColor("#6E8FA6")}    // Fournitures
        };

        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        const int thickness = 15;
        const int side = qMin(width(), height()) - thickness - 2;
        QRectF r((width() - side) / 2.0, (height() - side) / 2.0, side, side);

        double start = 90.0 * 16;                      // 12 o'clock
        for (const Part &part : parts) {
            const double span = -part.percent * 3.6 * 16; // clockwise
            p.setPen(QPen(part.color, thickness, Qt::SolidLine, Qt::FlatCap));
            p.drawArc(r, int(start), int(span));
            start += span;
        }

        p.setPen(QColor("#0B5F66"));
        QFont f = font();
        f.setBold(true);
        f.setPixelSize(17);
        p.setFont(f);
        p.drawText(QRectF(0, height() / 2.0 - 22, width(), 22), Qt::AlignCenter, "12");
        f.setBold(false);
        f.setPixelSize(10);
        p.setFont(f);
        p.setPen(QColor("#4C7F85"));
        p.drawText(QRectF(0, height() / 2.0, width(), 16), Qt::AlignHCenter | Qt::AlignTop, "fournisseurs");
    }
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

// Supplier data kept in memory for the prototype.
// This can later be replaced by the database model without changing the UI.
struct SupplierData
{
    QString id;
    QString name;
    QString type;
    QString contact;
    QString country;
    QString status;
    QString flag;
    QDate date;
};

QVector<SupplierData> gSuppliers = {
    {"FOU001", "Tunis Textile",   "Tissu",              "tunis.textile@tn.com\n+216 71 234 567", "Tunisie", "Actif",      "tn", QDate(2025,5,28)},
    {"FOU002", "Safil",           "Fil",                "contact@safil.tn\n+216 72 345 678",     "Tunisie", "Actif",      "tn", QDate(2025,5,24)},
    {"FOU003", "Coton Plus",      "Coton",              "info@cotonplus.com\n+216 73 456 789",   "Tunisie", "Actif",      "tn", QDate(2025,5,20)},
    {"FOU004", "Style Access",    "Accessoires",        "style@access.com\n+216 98 765 432",     "France",  "Actif",      "fr", QDate(2025,5,16)},
    {"FOU005", "El Amel",         "Matières premières", "contact@elamel.tn\n+216 29 876 543",    "Tunisie", "Actif",      "tn", QDate(2025,4,29)},
    {"FOU006", "Dima Fourniture", "Fournitures",        "dima@fourniture.com\n+216 28 987 654",  "Tunisie", "Actif",      "tn", QDate(2025,4,22)},
    {"FOU007", "EuroTissus",      "Tissu",              "info@eurotissus.fr\n+33 1 23 45 67 89", "France",  "En attente", "fr", QDate(2025,4,15)},
    {"FOU008", "Textile Pro",     "Tissu",              "contact@textilepro.tn\n+216 71 987 654", "Tunisie", "Actif",      "tn", QDate(2025,4,8)},
    {"FOU009", "Orient Fil",      "Fil",                "orientfil@tn.com\n+216 72 876 543",     "Tunisie", "Actif",      "tn", QDate(2025,3,27)},
    {"FOU010", "Zayneb Design",   "Accessoires",        "zayneb@design.tn\n+216 23 654 321",     "Tunisie", "Actif",      "tn", QDate(2025,3,19)},
    {"FOU011", "Luxe Cuir",       "Matières premières", "luxe.cuir@tn.com\n+216 94 321 987",     "Tunisie", "Actif",      "tn", QDate(2025,3,11)},
    {"FOU012", "Global Textiles", "Tissu",              "global@textiles.com\n+216 25 678 901",  "Chine",   "En attente", "cn", QDate(2025,3,4)}
};


struct ChartItem
{
    QString label;
    double value;
    QString text;      // text shown at the end of a bar
    QColor color;
};

const QColor kPalette[] = {
    QColor("#1F7A8C"), QColor("#F7931E"), QColor("#3B82F6"),
    QColor("#8A6BD6"), QColor("#6E8FA6"), QColor("#12A07A")
};
const QColor kGold("#F7B500");

// Donut chart with a legend on the right.
class DonutChart : public QWidget
{
public:
    explicit DonutChart(const QVector<ChartItem> &items, QWidget *parent = nullptr)
        : QWidget(parent), m_items(items) { setMinimumHeight(200); }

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
        p.setPen(QColor("#0B5F66"));
        p.drawText(QRectF(r.left(), r.center().y() - 28, r.width(), 28), Qt::AlignCenter,
                   QString::number(int(total)));
        f.setBold(false);
        f.setPixelSize(11);
        p.setFont(f);
        p.setPen(QColor("#4C7F85"));
        p.drawText(QRectF(r.left(), r.center().y() + 2, r.width(), 16),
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
            p.setPen(QColor("#2F6B72"));
            const int pct = qRound(it.value / total * 100);
            p.drawText(QRect(x + 18, y, qMax(10, width() - x - 26), rowH),
                       Qt::AlignVCenter | Qt::AlignLeft,
                       QString("%1 : %2 (%3%)").arg(it.label).arg(int(it.value)).arg(pct));
            y += rowH;
        }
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

            p.setPen(QColor("#2F6B72"));
            p.drawText(QRect(0, y, labelW, rowH), Qt::AlignVCenter | Qt::AlignLeft,
                       p.fontMetrics().elidedText(it.label, Qt::ElideRight, labelW));

            const QRectF track(barX, y + (rowH - barH) / 2.0, barW, barH);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#E9F3F4"));
            p.drawRoundedRect(track, barH / 2.0, barH / 2.0);

            if (it.value > 0) {
                const double w = qMax(double(barH), barW * qMin(1.0, it.value / m_max));
                p.setBrush(it.color);
                p.drawRoundedRect(QRectF(track.left(), track.top(), w, barH), barH / 2.0, barH / 2.0);
            }

            p.setPen(QColor("#0B5F66"));
            p.drawText(QRect(barX + barW + 8, y, valueW, rowH), Qt::AlignVCenter | Qt::AlignLeft,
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
    card->setStyleSheet("QFrame#statCard { background: #FFFFFF; border: 1px solid #D5E8EA;"
                        " border-radius: 12px; }");
    QVBoxLayout *l = new QVBoxLayout(card);
    l->setContentsMargins(18, 14, 18, 14);
    l->setSpacing(8);
    QLabel *t = new QLabel(title);
    t->setStyleSheet("color: #0B5F66; font-size: 14px; font-weight: 700;"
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
    v->setStyleSheet(QString("color: %1; font-size: 30px; font-weight: 700;"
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
        typeRatingItems.push_back(ChartItem{t, avg, avg > 0 ? QString::number(avg, 'f', 1) + " ★" : QString("—"),
                                kGold});
    }
    std::sort(typeRatingItems.begin(), typeRatingItems.end(),
              [](const ChartItem &a, const ChartItem &b) { return a.value > b.value; });

    int maxDist = 1;
    for (int stars = 5; stars >= 0; --stars) {
        maxDist = qMax(maxDist, distribution[stars]);
        distItems.push_back(ChartItem{stars ? QString("%1 ★").arg(stars) : QString("Non évalué"),
                          double(distribution[stars]), QString::number(distribution[stars]),
                          stars ? kGold : QColor("#B8CDD0")});
    }

    // Best rated suppliers (top 3, only those that have a rating).
    QVector<Row> ranked = rows;
    std::stable_sort(ranked.begin(), ranked.end(),
                     [](const Row &a, const Row &b) { return a.rating > b.rating; });
    QStringList best;
    for (const Row &row : ranked)
        if (row.rating > 0 && best.size() < 3)
            best << QString("%1 (%2 ★)").arg(row.name).arg(row.rating);

    // ---- 3. Build the dialog ----
    QDialog dlg(parent);
    dlg.setWindowTitle("Statistiques des fournisseurs");
    dlg.resize(1020, 740);
    dlg.setStyleSheet("QDialog { background: #F2F8F9; }");

    QVBoxLayout *root = new QVBoxLayout(&dlg);
    root->setContentsMargins(24, 18, 24, 18);
    root->setSpacing(14);

    QLabel *title = new QLabel("Statistiques des fournisseurs");
    title->setStyleSheet("color: #0B5F66; font-size: 26px; font-weight: 700; background: transparent;");
    QLabel *subtitle = new QLabel("Vue d'ensemble de vos fournisseurs : répartition, pays et évaluations.");
    subtitle->setStyleSheet("color: #6B9AA0; font-size: 13px; background: transparent;");
    root->addWidget(title);
    root->addWidget(subtitle);

    QHBoxLayout *kpis = new QHBoxLayout;
    kpis->setSpacing(14);
    kpis->addWidget(makeKpi("Total des fournisseurs", QString::number(total), "#E3F4F4", "#0B7F86"));
    kpis->addWidget(makeKpi("Fournisseurs actifs", QString::number(active), "#E6F0FD", "#2F6FD0"));
    kpis->addWidget(makeKpi("En attente", QString::number(total - active), "#FDEFD9", "#E58A1F"));
    kpis->addWidget(makeKpi("Note moyenne",
                            ratedCount ? QString("%1 / 5").arg(average, 0, 'f', 1) : QString("—"),
                            "#FFF6D6", "#B07C00"));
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
    bestLabel->setStyleSheet("color: #0B5F66; font-size: 13px; background: transparent;");
    bestLabel->setText(best.isEmpty()
        ? QString("Aucun fournisseur évalué pour le moment.")
        : QString("<b>Meilleurs fournisseurs :</b> %1").arg(best.join(" · ")));
    root->addWidget(bestLabel);

    QPushButton *close = new QPushButton("Fermer");
    close->setCursor(Qt::PointingHandCursor);
    close->setMinimumSize(110, 36);
    close->setStyleSheet("QPushButton { background: #0B5F66; color: white; border: none;"
                         " border-radius: 8px; font-size: 13px; font-weight: 600; padding: 0 18px; }"
                         "QPushButton:hover { background: #0B7F86; }");
    QObject::connect(close, &QPushButton::clicked, &dlg, &QDialog::accept);
    QHBoxLayout *btnRow = new QHBoxLayout;
    btnRow->addStretch();
    btnRow->addWidget(close);
    root->addLayout(btnRow);

    dlg.exec();
}

} // namespace

Fournisseurs::Fournisseurs(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::Fournisseurs)
{
    ui->setupUi(this);

    // Start on the suppliers page
    ui->stackedWidget->setCurrentWidget(ui->pageFournisseurs);

    // Load the logo from the Qt resource file.
    logoPixmap = QPixmap(":/images/logo_blanc.png");

    // Keep the original proportions and fit the logo inside the sidebar label.
    if (!logoPixmap.isNull()) {
        ui->logoMain->setText("");
        ui->logoMain->setAlignment(Qt::AlignCenter);
        ui->logoMain->setScaledContents(false);
        ui->logoMain->setPixmap(
            logoPixmap.scaled(
                ui->logoMain->size(),
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation
            )
        );
    }

    // Page background (fond.png) behind the content, like the produits page.
    fondPixmap = QPixmap(":/images/fond.png");
    fondLabel = new QLabel(ui->rightPane);
    fondLabel->setScaledContents(true);
    fondLabel->setPixmap(fondPixmap);
    fondLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    fondLabel->lower();
    if (fondPixmap.isNull())
        qWarning("fond.png not found in resources (:/images/fond.png)");

    // Second, more reliable way to show the background: paint it as the style background
    // of the right pane itself (works even if the label above is hidden by another layer).
    ui->rightPane->setAttribute(Qt::WA_StyledBackground, true);
    ui->rightPane->setStyleSheet(
        "QWidget#rightPane { border-image: url(:/images/fond.png) 0 0 0 0 stretch stretch; }");
    ui->mainScroll->viewport()->setAutoFillBackground(false);
    ui->mainScroll->viewport()->setStyleSheet("background: transparent;");

    // Keep every layer between the page and fond.png transparent so the background shows.
    ui->scrollContents->setAutoFillBackground(false);
    ui->stackedWidget->setAutoFillBackground(false);
    ui->pageFournisseurs->setAutoFillBackground(false);
    ui->pageAjouterFournisseur->setAutoFillBackground(false);
    fondLabel->setGeometry(0, ui->topBar->height(), ui->rightPane->width(),
                           ui->rightPane->height() - ui->topBar->height());

    // "Ajouter un fournisseur" buttons (top bar + Actions rapides): filled teal, white bold text.
    // Set directly on the buttons so no other page/stylesheet can override them.
    const QString addBtnStyle =
        "QPushButton { background:#076F74; color:#FFFFFF; border:none; border-radius:8px;"
        " font-family:'Segoe UI'; font-size:13px; font-weight:700; padding:0 14px; }"
        "QPushButton:hover { background:#0A8A90; }"
        "QPushButton:pressed { background:#055A5E; }";
    ui->btnAjouterFournisseur->setStyleSheet(addBtnStyle);
    ui->quickAdd->setStyleSheet(addBtnStyle);

    // Outlined quick-action buttons.
    const QString outlineBtnStyle =
        "QPushButton { background:#FFFFFF; color:#0B6B72; border:1px solid #0B7F86; border-radius:7px;"
        " font-family:'Segoe UI'; font-size:12px; font-weight:600; }"
        "QPushButton:hover { background:#EAF8F8; }";
    ui->quickOrders->setStyleSheet(outlineBtnStyle);
    ui->quickStats->setStyleSheet(outlineBtnStyle);
    ui->quickExport->setStyleSheet(outlineBtnStyle);

    // White backgrounds for the stat cards, the filter inputs and the side cards.
    // Set on each widget itself so they win over the transparent scroll-area sheet.
    auto whiteCard = [](QWidget *w, const QString &border, int radius) {
        w->setStyleSheet(QString("QFrame#%1 { background:#FFFFFF; border:1px solid %2; border-radius:%3px; }")
                             .arg(w->objectName(), border).arg(radius));
    };
    whiteCard(ui->cardTotal,   "#D4EFEC", 10);
    whiteCard(ui->cardActive,  "#CFE5F7", 10);
    whiteCard(ui->cardWaiting, "#FBE0C8", 10);
    whiteCard(ui->cardOrders,  "#DCD6F6", 10);
    whiteCard(ui->quickActionsCard, "#DCEDF0", 12);
    whiteCard(ui->distributionCard, "#DCEDF0", 12);
    whiteCard(ui->recentCard,       "#DCEDF0", 12);

    ui->searchFournisseur->setStyleSheet(
        "QLineEdit { background:#FFFFFF; border:1px solid #D3E6EA; border-radius:8px;"
        " padding:0 12px; color:#0B5F66; font-size:13px; }"
        "QLineEdit:focus { border:1px solid #0B7F86; }");

    const QString whiteComboStyle =
        "QComboBox { background:#FFFFFF; border:1px solid #D3E6EA; border-radius:8px;"
        " padding:0 12px; color:#2F6B72; font-size:13px; }"
        "QComboBox::drop-down { border:none; width:30px; }"
        "QComboBox::down-arrow { image:url(:/images/ic_chev_down.png); width:14px; height:14px; }"
        "QComboBox QAbstractItemView { background:#FFFFFF; border:1px solid #D3E6EA;"
        " selection-background-color:#E4F3F8; selection-color:#0B5F66; outline:0; }";
    ui->filterType->setStyleSheet(whiteComboStyle);
    ui->filterPays->setStyleSheet(whiteComboStyle);
    ui->filterDate->setStyleSheet(whiteComboStyle);

    // "Répartition par type" donut chart (statistics circle).
    ui->donutLayout->addWidget(new DonutWidget(ui->donutHolder));

    // Header banner (same idea as the logo: keep proportions, rescale on resize).
    bannerPixmap = QPixmap(":/images/banner.png");
    ui->bannerLabel->installEventFilter(this);

    // Search icons inside the two search fields.
    ui->topSearch->addAction(QIcon(":/images/ic_search_grey.png"), QLineEdit::LeadingPosition);
    ui->searchFournisseur->addAction(QIcon(":/images/ic_search.png"), QLineEdit::LeadingPosition);

    fillSupplierTable();
    fillActivity();

    // ------------------------------------------------------------------
    // Functional filters/search.
    // Both search fields control the same supplier list.
    // ------------------------------------------------------------------
    connect(ui->searchFournisseur, &QLineEdit::textChanged, this,
            [this](const QString &text) {
                if (ui->topSearch->text() != text) {
                    const QSignalBlocker blocker(ui->topSearch);
                    ui->topSearch->setText(text);
                }
                refreshSupplierTable();
            });

    connect(ui->topSearch, &QLineEdit::textChanged, this,
            [this](const QString &text) {
                if (ui->searchFournisseur->text() != text) {
                    const QSignalBlocker blocker(ui->searchFournisseur);
                    ui->searchFournisseur->setText(text);
                }
                refreshSupplierTable();
            });

    connect(ui->filterType, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { refreshSupplierTable(); });

    connect(ui->filterPays, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { refreshSupplierTable(); });

    // The date selector starts on "Mai 2025" for the existing design,
    // but it is not applied until the user actually chooses a month.
    connect(ui->filterDate, qOverload<int>(&QComboBox::activated),
            this, [this](int) {
                m_dateFilterTouched = true;
                refreshSupplierTable();
            });

    // Nom (A-Z) = ascending, Nom (Z-A) = descending,
    // Plus récent = newest supplier date first.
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
    connect(ui->quickStats, &QPushButton::clicked, this,
            [this] { openStatsDialog(this, ui->tableFournisseurs); });

    setupAddSupplierPage();
}


void Fournisseurs::setupAddSupplierPage()
{
    if (ui->addSupplierCard->findChild<QLineEdit *>("addNameEdit"))
        return;

    QVBoxLayout *layout = ui->addSupplierCard->findChild<QVBoxLayout *>("addCardLayout");
    if (!layout) return;

    // Remove the old placeholder text while keeping the designed card.
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }

    auto makeEdit = [](const QString &placeholder, const QString &name) {
        QLineEdit *edit = new QLineEdit;
        edit->setObjectName(name);
        edit->setPlaceholderText(placeholder);
        edit->setMinimumHeight(40);
        return edit;
    };

    QLabel *hint = new QLabel("Saisissez les informations du fournisseur. Les données sont conservées en mémoire pour cette version du projet.");
    hint->setStyleSheet("color:#6B9AA0;font-size:13px;");
    layout->addWidget(hint);
    layout->addSpacing(14);

    QGridLayout *grid = new QGridLayout;
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(10);

    QLineEdit *name = makeEdit("Nom du fournisseur", "addNameEdit");
    QLineEdit *contact = makeEdit("Email / téléphone", "addContactEdit");
    QComboBox *type = new QComboBox;
    type->addItems({"Tissu", "Fil", "Coton", "Accessoires", "Matières premières", "Fournitures"});
    type->setMinimumHeight(40);
    QComboBox *country = new QComboBox;
    country->addItems({"Tunisie", "France", "Chine"});
    country->setMinimumHeight(40);
    QComboBox *status = new QComboBox;
    status->addItems({"Actif", "En attente"});
    status->setMinimumHeight(40);

    grid->addWidget(new QLabel("Nom"), 0, 0);
    grid->addWidget(name, 1, 0);
    grid->addWidget(new QLabel("Contact"), 0, 1);
    grid->addWidget(contact, 1, 1);
    grid->addWidget(new QLabel("Type"), 2, 0);
    grid->addWidget(type, 3, 0);
    grid->addWidget(new QLabel("Pays"), 2, 1);
    grid->addWidget(country, 3, 1);
    grid->addWidget(new QLabel("Statut"), 4, 0);
    grid->addWidget(status, 5, 0);
    layout->addLayout(grid);
    layout->addStretch();

    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addStretch();
    QPushButton *cancel = new QPushButton("Annuler");
    QPushButton *save = new QPushButton("Ajouter le fournisseur");
    cancel->setMinimumSize(130, 40);
    save->setMinimumSize(180, 40);
    cancel->setCursor(Qt::PointingHandCursor);
    save->setCursor(Qt::PointingHandCursor);
    cancel->setStyleSheet("QPushButton{background:white;color:#0B5F66;border:1px solid #0B7F86;border-radius:8px;font-weight:600;}");
    save->setStyleSheet("QPushButton{background:#0B7F86;color:white;border:none;border-radius:8px;font-weight:600;padding:0 16px;} QPushButton:hover{background:#0B5F66;}");
    buttons->addWidget(cancel);
    buttons->addWidget(save);
    layout->addLayout(buttons);

    connect(cancel, &QPushButton::clicked, this, [this] {
        ui->stackedWidget->setCurrentWidget(ui->pageFournisseurs);
    });

    connect(save, &QPushButton::clicked, this, [this, name, contact, type, country, status] {
        const QString supplierName = name->text().trimmed();
        const QString supplierContact = contact->text().trimmed();
        if (supplierName.isEmpty() || supplierContact.isEmpty()) {
            QMessageBox::warning(this, "Informations manquantes", "Veuillez renseigner le nom et le contact du fournisseur.");
            return;
        }

        int maxNumber = 0;
        for (const SupplierData &s : gSuppliers) {
            bool ok = false;
            const int n = s.id.mid(3).toInt(&ok);
            if (ok) maxNumber = qMax(maxNumber, n);
        }
        const QString id = QString("FOU%1").arg(maxNumber + 1, 3, 10, QChar('0'));
        const QString countryText = country->currentText();
        const QString flag = countryText == "Tunisie" ? "tn" : (countryText == "France" ? "fr" : "cn");

        gSuppliers.push_back({id, supplierName, type->currentText(), supplierContact,
                              countryText, status->currentText(), flag, QDate::currentDate()});
        m_ratings.push_back(0);
        m_dateFilterTouched = false;

        ui->filterType->setCurrentIndex(0);
        ui->filterPays->setCurrentIndex(0);
        ui->filterDate->setCurrentIndex(0);
        ui->sortCombo->setCurrentIndex(0);
        ui->searchFournisseur->clear();

        ui->stackedWidget->setCurrentWidget(ui->pageFournisseurs);
        refreshSupplierTable();
        fillActivity();
        QMessageBox::information(this, "Fournisseur ajouté", supplierName + " a été ajouté à la liste.");
    });
}

void Fournisseurs::showAddSupplierPage()
{
    setupAddSupplierPage();
    ui->stackedWidget->setCurrentWidget(ui->pageAjouterFournisseur);
    if (QLineEdit *name = ui->addSupplierCard->findChild<QLineEdit *>("addNameEdit"))
        name->setFocus();
}

void Fournisseurs::deleteSelectedSuppliers()
{
    QVector<QString> toDelete;
    for (int row = 0; row < ui->tableFournisseurs->rowCount(); ++row) {
        QWidget *w = ui->tableFournisseurs->cellWidget(row, 0);
        QCheckBox *check = w ? w->findChild<QCheckBox *>() : nullptr;
        if (check && check->isChecked()) {
            if (QTableWidgetItem *idItem = ui->tableFournisseurs->item(row, 1))
                toDelete.append(idItem->text());
        }
    }

    if (toDelete.isEmpty()) {
        QMessageBox::information(this, "Supprimer un fournisseur",
                                 "Sélectionnez au moins un fournisseur avec la case à gauche du tableau.");
        return;
    }

    const QString message = toDelete.size() == 1
        ? "Voulez-vous vraiment supprimer ce fournisseur ?"
        : QString("Voulez-vous vraiment supprimer %1 fournisseurs ?").arg(toDelete.size());
    if (QMessageBox::question(this, "Confirmation", message,
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    for (const QString &id : toDelete) {
        const int index = std::find_if(gSuppliers.begin(), gSuppliers.end(),
                                       [&](const SupplierData &s) { return s.id == id; }) - gSuppliers.begin();
        if (index >= 0 && index < gSuppliers.size()) {
            gSuppliers.removeAt(index);
            if (index < m_ratings.size()) m_ratings.removeAt(index);
        }
    }

    refreshSupplierTable();
    fillActivity();
}

void Fournisseurs::viewSupplier(const QString &supplierId)
{
    const auto it = std::find_if(gSuppliers.cbegin(), gSuppliers.cend(),
                                 [&](const SupplierData &s) { return s.id == supplierId; });
    if (it == gSuppliers.cend())
        return;

    const int index = int(it - gSuppliers.cbegin());
    QDialog dlg(this);
    dlg.setWindowTitle("Détails du fournisseur");
    dlg.resize(520, 430);
    dlg.setStyleSheet("QDialog{background:#F2F8F9;} QLabel{color:#2F6B72;}");

    QVBoxLayout *root = new QVBoxLayout(&dlg);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);

    QLabel *title = new QLabel("Détails du fournisseur");
    title->setStyleSheet("color:#0B5F66;font-size:22px;font-weight:700;");
    root->addWidget(title);

    QLabel *subtitle = new QLabel(it->name);
    subtitle->setStyleSheet("color:#6B9AA0;font-size:13px;");
    root->addWidget(subtitle);

    QFrame *card = new QFrame;
    card->setStyleSheet("QFrame{background:white;border:1px solid #D5E8EA;border-radius:10px;}");
    QFormLayout *form = new QFormLayout(card);
    form->setContentsMargins(18, 16, 18, 16);
    form->setVerticalSpacing(12);

    auto value = [](const QString &text) {
        QLabel *l = new QLabel(text);
        l->setStyleSheet("color:#0B5F66;font-size:13px;font-weight:600;");
        l->setWordWrap(true);
        return l;
    };
    form->addRow("ID", value(it->id));
    form->addRow("Nom", value(it->name));
    form->addRow("Type", value(it->type));
    form->addRow("Contact", value(it->contact));
    form->addRow("Pays", value(it->country));
    form->addRow("Statut", value(it->status));
    const int rating = index < m_ratings.size() ? m_ratings[index] : 0;
    form->addRow("Évaluation", value(rating > 0 ? QString("%1 / 5 ★").arg(rating) : "Non évalué"));
    form->addRow("Date", value(it->date.isValid() ? it->date.toString("dd/MM/yyyy") : "—"));

    root->addWidget(card);
    root->addStretch();

    QPushButton *close = new QPushButton("Fermer");
    close->setMinimumSize(110, 38);
    close->setCursor(Qt::PointingHandCursor);
    close->setStyleSheet("QPushButton{background:#0B7F86;color:white;border:none;border-radius:8px;font-weight:600;padding:0 18px;} QPushButton:hover{background:#0B5F66;}");
    connect(close, &QPushButton::clicked, &dlg, &QDialog::accept);
    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(close);
    root->addLayout(buttons);

    dlg.exec();
}

void Fournisseurs::editSupplier(const QString &supplierId)
{
    const int index = std::find_if(gSuppliers.begin(), gSuppliers.end(),
                                   [&](const SupplierData &s) { return s.id == supplierId; }) - gSuppliers.begin();
    if (index < 0 || index >= gSuppliers.size())
        return;

    SupplierData &supplier = gSuppliers[index];

    QDialog dlg(this);
    dlg.setWindowTitle("Modifier le fournisseur");
    dlg.resize(560, 500);
    dlg.setStyleSheet("QDialog{background:#F2F8F9;} QLabel{color:#2F6B72;}");

    QVBoxLayout *root = new QVBoxLayout(&dlg);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);

    QLabel *title = new QLabel("Modifier le fournisseur");
    title->setStyleSheet("color:#0B5F66;font-size:22px;font-weight:700;");
    root->addWidget(title);

    QFrame *card = new QFrame;
    card->setStyleSheet("QFrame{background:white;border:1px solid #D5E8EA;border-radius:10px;}");
    QGridLayout *grid = new QGridLayout(card);
    grid->setContentsMargins(18, 18, 18, 18);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(9);

    auto makeEdit = [](const QString &text) {
        QLineEdit *e = new QLineEdit(text);
        e->setMinimumHeight(38);
        return e;
    };
    auto makeLabel = [](const QString &text) {
        QLabel *l = new QLabel(text);
        l->setStyleSheet("color:#2F6B72;font-size:12px;font-weight:600;");
        return l;
    };

    QLineEdit *name = makeEdit(supplier.name);
    QLineEdit *contact = makeEdit(supplier.contact);
    QComboBox *type = new QComboBox;
    type->addItems({"Tissu", "Fil", "Coton", "Accessoires", "Matières premières", "Fournitures"});
    type->setCurrentText(supplier.type);
    type->setMinimumHeight(38);
    QComboBox *country = new QComboBox;
    country->addItems({"Tunisie", "France", "Chine"});
    country->setCurrentText(supplier.country);
    country->setMinimumHeight(38);
    QComboBox *status = new QComboBox;
    status->addItems({"Actif", "En attente"});
    status->setCurrentText(supplier.status);
    status->setMinimumHeight(38);

    grid->addWidget(makeLabel("Nom"), 0, 0);
    grid->addWidget(makeLabel("Contact"), 0, 1);
    grid->addWidget(name, 1, 0);
    grid->addWidget(contact, 1, 1);
    grid->addWidget(makeLabel("Type"), 2, 0);
    grid->addWidget(makeLabel("Pays"), 2, 1);
    grid->addWidget(type, 3, 0);
    grid->addWidget(country, 3, 1);
    grid->addWidget(makeLabel("Statut"), 4, 0);
    grid->addWidget(status, 5, 0);
    root->addWidget(card);
    root->addStretch();

    QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Cancel | QDialogButtonBox::Save);
    box->button(QDialogButtonBox::Cancel)->setText("Annuler");
    box->button(QDialogButtonBox::Save)->setText("Enregistrer les modifications");
    box->button(QDialogButtonBox::Save)->setMinimumHeight(38);
    box->button(QDialogButtonBox::Cancel)->setMinimumHeight(38);
    box->button(QDialogButtonBox::Save)->setStyleSheet("QPushButton{background:#0B7F86;color:white;border:none;border-radius:8px;font-weight:600;padding:0 14px;} QPushButton:hover{background:#0B5F66;}");
    box->button(QDialogButtonBox::Cancel)->setStyleSheet("QPushButton{background:white;color:#0B5F66;border:1px solid #0B7F86;border-radius:8px;font-weight:600;padding:0 14px;}");
    root->addWidget(box);

    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(box, &QDialogButtonBox::accepted, &dlg, [&]() {
        const QString newName = name->text().trimmed();
        const QString newContact = contact->text().trimmed();
        if (newName.isEmpty() || newContact.isEmpty()) {
            QMessageBox::warning(&dlg, "Informations manquantes", "Veuillez renseigner le nom et le contact du fournisseur.");
            return;
        }

        supplier.name = newName;
        supplier.contact = newContact;
        supplier.type = type->currentText();
        supplier.country = country->currentText();
        supplier.status = status->currentText();
        supplier.flag = supplier.country == "Tunisie" ? "tn" : (supplier.country == "France" ? "fr" : "cn");
        dlg.accept();
    });

    if (dlg.exec() == QDialog::Accepted) {
        refreshSupplierTable();
        fillActivity();
    }
}

void Fournisseurs::deleteSupplier(const QString &supplierId)
{
    const auto it = std::find_if(gSuppliers.begin(), gSuppliers.end(),
                                 [&](const SupplierData &s) { return s.id == supplierId; });
    if (it == gSuppliers.end())
        return;

    const QString name = it->name;
    if (QMessageBox::question(this, "Supprimer le fournisseur",
                              QString("Voulez-vous vraiment supprimer « %1 » ?").arg(name),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    const int index = int(it - gSuppliers.begin());
    gSuppliers.removeAt(index);
    if (index < m_ratings.size())
        m_ratings.removeAt(index);

    refreshSupplierTable();
    fillActivity();
}

void Fournisseurs::fillSupplierTable()
{
    QTableWidget *table = ui->tableFournisseurs;

    // Ratings are stored in m_ratings, so filtering/sorting does not reset stars.

    // Table/header configuration.
    table->setColumnCount(9);
    const int rowH = 36, headH = 40;
    table->verticalHeader()->setDefaultSectionSize(rowH);
    table->horizontalHeader()->setFixedHeight(headH);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->setMinimumWidth(0);
    table->setFocusPolicy(Qt::NoFocus);

    QHeaderView *header = table->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::Fixed);
    header->setSectionResizeMode(2, QHeaderView::Stretch);
    header->setSectionResizeMode(4, QHeaderView::Stretch);
    table->setColumnWidth(0, 34);
    table->setColumnWidth(1, 62);
    table->setColumnWidth(3, 104);
    table->setColumnWidth(5, 72);
    table->setColumnWidth(6, 84);
    table->setColumnWidth(7, 104);
    table->setColumnWidth(8, 84);
    table->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    const QString checkStyle =
        "QCheckBox { background: transparent; }"
        "QCheckBox::indicator { width: 16px; height: 16px; border: 1.5px solid #6FA0A6;"
        "  border-radius: 3px; background: #FFFFFF; }"
        "QCheckBox::indicator:checked { background: #0B7F86; border-color: #0B7F86;"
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
            "color: #0B5F66; font-size: 12px; font-weight: 600;");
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

        bool matchesDate = true;
        if (m_dateFilterTouched) {
            const QDate d = gSuppliers[i].date;
            const int selectedMonth = ui->filterDate->currentIndex();
            // 0 = May 2025, 1 = April 2025, 2 = March 2025.
            const int wantedMonth = 5 - selectedMonth;
            matchesDate = (d.year() == 2025 && d.month() == wantedMonth);
        }

        if (matchesSearch && matchesType && matchesCountry && matchesDate)
            m_visibleSupplierIndices.append(i);
    }

    // Sorting:
    // 0 -> name ascending, 1 -> name descending, 2 -> newest first.
    const int sortIndex = ui->sortCombo->currentIndex();
    std::stable_sort(m_visibleSupplierIndices.begin(), m_visibleSupplierIndices.end(),
                     [&](int a, int b) {
        if (sortIndex == 0)
            return gSuppliers[a].name.localeAwareCompare(gSuppliers[b].name) < 0;
        if (sortIndex == 1)
            return gSuppliers[a].name.localeAwareCompare(gSuppliers[b].name) > 0;
        return gSuppliers[a].date > gSuppliers[b].date;
    });

    table->setUpdatesEnabled(false);
    table->setRowCount(0);
    table->setRowCount(m_visibleSupplierIndices.size());

    const QString checkStyle =
        "QCheckBox { background: transparent; }"
        "QCheckBox::indicator { width: 16px; height: 16px; border: 1.5px solid #6FA0A6;"
        "  border-radius: 3px; background: #FFFFFF; }"
        "QCheckBox::indicator:checked { background: #0B7F86; border-color: #0B7F86;"
        "  image: url(:/images/ic_check_white.png); }";

    const QString toolStyle =
        "QToolButton { background: transparent; border: none; border-radius: 6px; padding: 3px; }"
        "QToolButton:hover { background: #E3F4F5; }";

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
        table->item(row, 1)->setText(gSuppliers[i].id);

        // 2 - round logo + name
        QWidget *nameBox = new QWidget;
        nameBox->setStyleSheet("QWidget { background: transparent; }");
        QHBoxLayout *nl = new QHBoxLayout(nameBox);
        nl->setContentsMargins(6, 0, 4, 0);
        nl->setSpacing(9);

        QLabel *logo = new QLabel;
        logo->setFixedSize(28, 28);
        logo->setScaledContents(true);
        logo->setPixmap(
            QPixmap(QString(":/images/sup%1.png").arg(i + 1, 2, 10, QChar('0')))
        );

        QLabel *name = new QLabel(gSuppliers[i].name);
        name->setStyleSheet(
            "color: #0B5F66; font-size: 12px; font-weight: 600;");

        nl->addWidget(logo);
        nl->addWidget(name);
        nl->addStretch();
        table->setCellWidget(row, 2, nameBox);

        // 3 - type pill
        QLabel *pill = new QLabel(gSuppliers[i].type);
        pill->setStyleSheet(
            "background: #E3F1FA; color: #4C86A0; border-radius: 9px;"
            "padding: 3px 9px; font-size: 10px;");
        table->setCellWidget(row, 3, cell(pill));

        // 4 - contact
        QLabel *contact = new QLabel(gSuppliers[i].contact);
        contact->setStyleSheet(
            "color: #28757B; font-size: 10px; background: transparent;");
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
        country->setStyleSheet("color: #2F6B72; font-size: 11px;");
        fl->addWidget(flag);
        fl->addWidget(country);
        fl->addStretch();
        table->setCellWidget(row, 5, flagBox);

        // 6 - status badge
        const bool active = gSuppliers[i].status == "Actif";
        QLabel *badge = new QLabel(gSuppliers[i].status);
        badge->setStyleSheet(active
            ? "background: #D7F5EB; color: #168A5A; border-radius: 9px; padding: 3px 11px;"
              "font-size: 11px; font-weight: 600;"
            : "background: #FDEDD1; color: #E58A1F; border-radius: 9px; padding: 3px 11px;"
              "font-size: 11px; font-weight: 600;");
        table->setCellWidget(row, 6, cell(badge));

        // 7 - rating
        StarRating *stars = new StarRating(m_ratings[i]);
        connect(stars, &StarRating::ratingChanged, this,
                [this, i](int rating) {
                    m_ratings[i] = rating;
                    updateAverageRating();
                });
        table->setCellWidget(row, 7,
                             cell(stars, Qt::AlignLeft | Qt::AlignVCenter, 6));

        // 8 - actions
        QWidget *actions = new QWidget;
        actions->setStyleSheet("QWidget { background: transparent; }");
        QHBoxLayout *al = new QHBoxLayout(actions);
        al->setContentsMargins(6, 0, 4, 0);
        al->setSpacing(4);

        const char *icons[3] = {
            ":/images/ic_eye.png",
            ":/images/ic_edit.png",
            ":/images/ic_trash.png"
        };

        const QString supplierId = gSuppliers[i].id;
        const QString supplierName = gSuppliers[i].name;

        for (int action = 0; action < 3; ++action) {
            QToolButton *b = new QToolButton;
            b->setIcon(QIcon(icons[action]));
            b->setIconSize(QSize(18, 18));
            b->setCursor(Qt::PointingHandCursor);
            b->setStyleSheet(toolStyle);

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

    const int rowH = 36, headH = 40;
    table->setFixedHeight(headH + m_visibleSupplierIndices.size() * rowH + 2);

    if (headerCheck) {
        const QSignalBlocker blocker(headerCheck);
        headerCheck->setChecked(false);
    }

    placeHeaderCheckbox();

    const int totalVisible = m_visibleSupplierIndices.size();
    const int totalAll = gSuppliers.size();
    ui->tableFooter->setText(
        QString("Affichage de %1 à %2 sur %3 fournisseurs")
            .arg(totalVisible > 0 ? 1 : 0)
            .arg(totalVisible)
            .arg(totalAll)
    );

    updateAverageRating();
    table->setUpdatesEnabled(true);
    table->viewport()->update();
}

// Average over the suppliers that have been rated (0 stars = not rated).
void Fournisseurs::updateAverageRating()
{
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
        averageLabel->setText(QString("&nbsp;&nbsp;·&nbsp;&nbsp;<span style='color:#F7B500;'>★</span> "
                                      "Note moyenne : %1 / 5 (%2 évalués)")
                                  .arg(double(sum) / count, 0, 'f', 1).arg(count));
}

void Fournisseurs::placeHeaderCheckbox()
{
    if (!headerCheck)
        return;
    QHeaderView *h = ui->tableFournisseurs->horizontalHeader();
    const int w = h->sectionSize(0);
    headerCheck->adjustSize();
    headerCheck->move(h->sectionViewportPosition(0) + (w - headerCheck->width()) / 2,
                      (h->height() - headerCheck->height()) / 2);
}

void Fournisseurs::fillActivity()
{
    struct Item { QString title, name, time; };
    const Item items[] = {
        {"Nouveau fournisseur ajouté", "Style Access",    "Il y a 2 h"},
        {"Commande passée",            "EuroTissus",      "Il y a 4 h"},
        {"Fournisseur mis à jour",     "Tunis Textile",   "Il y a 6 h"},
        {"Nouveau fournisseur ajouté", "Zayneb Design",   "Il y a 1 jour"}
    };

    for (const Item &it : items) {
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
        QLabel *t = new QLabel(it.title);
        t->setStyleSheet("color: #0B5F66; font-size: 10px; font-weight: 600;");
        QLabel *n = new QLabel(it.name);
        n->setStyleSheet("color: #5E858A; font-size: 10px;");
        texts->addWidget(t);
        texts->addWidget(n);

        QLabel *time = new QLabel(it.time);
        time->setStyleSheet("color: #8DA9AD; font-size: 9px;");

        l->addWidget(avatar, 0, Qt::AlignTop);
        l->addLayout(texts, 1);
        l->addWidget(time, 0, Qt::AlignTop);
        ui->activityLayout->addWidget(row);
    }
}

void Fournisseurs::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);

    // Re-scale the logo whenever the window changes size.
    if (!logoPixmap.isNull() && ui && ui->logoMain) {
        ui->logoMain->setPixmap(
            logoPixmap.scaled(
                ui->logoMain->size(),
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation
            )
        );
    }

    if (fondLabel && ui->topBar && ui->rightPane) {
        const int top = ui->topBar->height();
        fondLabel->setGeometry(0, top, ui->rightPane->width(),
                               ui->rightPane->height() - top);
        fondLabel->lower();
    }

    placeHeaderCheckbox();
}

// The banner label gets its final size from the layout, so it is re-scaled
// whenever that label itself is resized.
bool Fournisseurs::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == ui->bannerLabel && event->type() == QEvent::Resize && !bannerPixmap.isNull()) {
        ui->bannerLabel->setPixmap(
            bannerPixmap.scaled(
                ui->bannerLabel->size(),
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation
            )
        );
    }
    return QMainWindow::eventFilter(obj, event);
}

Fournisseurs::~Fournisseurs()
{
    delete ui;
}
QList<QAbstractButton *> Fournisseurs::navButtons() const
{
    return {
        ui->navAccueil,
        ui->navEmployes,
        ui->navProduits,
        ui->navCommandes,
        ui->navClients,
        ui->navFournisseurs,
        ui->navEquipements
    };
}