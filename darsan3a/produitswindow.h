#ifndef PRODUITSWINDOW_H
#define PRODUITSWINDOW_H

#include <QList>
#include <QMainWindow>

class QAbstractButton;

QT_BEGIN_NAMESPACE
namespace Ui {
class ProduitsWindow;
}
QT_END_NAMESPACE

class ProduitsWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ProduitsWindow(QWidget *parent = nullptr);
    ~ProduitsWindow() override;

    // Same order as EmployesWindow::navButtons()
    QList<QAbstractButton *> navButtons() const;

private:
    Ui::ProduitsWindow *ui;
};

#endif // PRODUITSWINDOW_H
