#ifndef BARCHART_H
#define BARCHART_H
// Petit histogramme dessiné avec QPainter : aucune dépendance à QtCharts.
#include <QWidget>
#include <QMap>
#include <QPainter>
#include <QFontMetrics>
#include <QtMath>

class BarChart : public QWidget
{
public:
    explicit BarChart(QWidget *parent = nullptr) : QWidget(parent) {}
    void setData(const QMap<QString, int> &d) { m_data = d; update(); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QFont f = font(); f.setPixelSize(11); p.setFont(f);

        if (m_data.isEmpty()) {
            p.setPen(QColor("#9AB4B7"));
            p.drawText(rect(), Qt::AlignCenter, "Aucune donnée");
            return;
        }
        int mx = 1;
        for (int v : std::as_const(m_data)) mx = qMax(mx, v);
        const int step = qMax(1, int(qCeil(mx / 4.0)));
        const int top = int(qCeil(double(mx) / step)) * step;

        const QRect r = rect().adjusted(30, 14, -6, -22);
        for (int v = 0; v <= top; v += step) {
            int y = r.bottom() - int(double(v) / top * r.height());
            p.setPen(QColor("#E1ECEC")); p.drawLine(r.left(), y, r.right(), y);
            p.setPen(QColor("#57858A"));
            p.drawText(QRect(0, y - 8, 26, 16), Qt::AlignRight | Qt::AlignVCenter, QString::number(v));
        }
        static const QColor couleurs[] = {"#008B88", "#FF751F", "#2B7FB0", "#6A4FA3", "#1E8E5A"};
        const int n = m_data.size();
        const double slot = double(r.width()) / n;
        const int bw = int(qMin(60.0, slot * 0.55));
        int i = 0;
        QFontMetrics fm(f);
        for (auto it = m_data.cbegin(); it != m_data.cend(); ++it, ++i) {
            const int h = int(double(it.value()) / top * r.height());
            const int x = r.left() + int(i * slot + (slot - bw) / 2);
            QRect bar(x, r.bottom() - h, bw, h);
            p.setPen(Qt::NoPen); p.setBrush(couleurs[i % 5]);
            if (h > 0) p.drawRoundedRect(bar, 4, 4);
            p.setPen(QColor("#164F55"));
            p.drawText(QRect(x - 10, bar.top() - 16, bw + 20, 14), Qt::AlignCenter, QString::number(it.value()));
            p.setPen(QColor("#57858A"));
            p.drawText(QRect(int(r.left() + i * slot), r.bottom() + 4, int(slot), 16), Qt::AlignCenter,
                       fm.elidedText(it.key(), Qt::ElideRight, int(slot)));
        }
    }

private:
    QMap<QString, int> m_data;
};
#endif
