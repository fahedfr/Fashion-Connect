#ifndef FOURNISSEURS_H
#define FOURNISSEURS_H

#include <QMainWindow>
#include <QPixmap>
#include <QWidget>
#include <QVector>
#include <QString>
#include <QAbstractButton>

class QCheckBox;
class QLabel;

QT_BEGIN_NAMESPACE
namespace Ui {
class Fournisseurs;
}
QT_END_NAMESPACE

// Small 5-star rating widget (painted with QPainter, no image needed).
//  - click a star to rate, click the current rating again to clear it
//  - hover shows a preview of the rating
//  - setReadOnly(true) turns it into a pure display
class StarRating : public QWidget
{
    Q_OBJECT

public:
    explicit StarRating(int rating = 0, QWidget *parent = nullptr);

    int rating() const { return m_rating; }
    void setRating(int rating);
    void setReadOnly(bool readOnly);

    QSize sizeHint() const override;

signals:
    void ratingChanged(int rating);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    int starAt(const QPoint &pos) const;
    void updateToolTip();

    static constexpr int kStars = 5;
    static constexpr int kStarSize = 16;
    static constexpr int kGap = 3;

    int m_rating = 0;
    int m_hover = 0;
    bool m_readOnly = false;
};

class Fournisseurs : public QMainWindow
{
    Q_OBJECT

public:
    explicit Fournisseurs(QWidget *parent = nullptr);
    ~Fournisseurs();
    QList<QAbstractButton *> navButtons() const;

protected:
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    void fillSupplierTable();
    void refreshSupplierTable();
    void fillActivity();
    void placeHeaderCheckbox();
    void updateAverageRating();
    void setupAddSupplierPage();
    void showAddSupplierPage();
    void deleteSelectedSuppliers();
    void viewSupplier(const QString &supplierId);
    void editSupplier(const QString &supplierId);
    void deleteSupplier(const QString &supplierId);

    Ui::Fournisseurs *ui;
    QPixmap logoPixmap;
    QPixmap bannerPixmap;
    QPixmap fondPixmap;
    QLabel *fondLabel = nullptr;
    QCheckBox *headerCheck = nullptr;
    QLabel *averageLabel = nullptr;

    // Ratings are kept by supplier ID/index so filtering and sorting never reset them.
    QVector<int> m_ratings = {5, 4, 4, 5, 3, 4, 0, 4, 4, 5, 4, 0};
    QVector<int> m_visibleSupplierIndices;
    bool m_dateFilterTouched = false;
};

#endif // FOURNISSEURS_H
