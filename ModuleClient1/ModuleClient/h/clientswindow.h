#ifndef CLIENTSWINDOW_H
#define CLIENTSWINDOW_H

#include <QList>
#include <QMainWindow>

class QAbstractButton;
class QSqlQueryModel;
class BarChart;

QT_BEGIN_NAMESPACE
namespace Ui {
class ClientsWindow;
}
QT_END_NAMESPACE

// Page "Clients" : hébergée dans la pile de AppWindow (index 4).
class ClientsWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ClientsWindow(QWidget *parent = nullptr);
    ~ClientsWindow() override;

    // Sidebar : Accueil, Employés, Produits, Commandes, Clients, Fournisseurs, Équipements
    QList<QAbstractButton *> navButtons() const;

    // Compte sans droit « Complet » : consultation uniquement (ajout, modification, suppression désactivés)
    void setLectureSeule(bool lectureSeule);

private slots:
    void on_addButton_clicked();
    void on_btnOrdre_clicked();
    void on_btnExport_clicked();
    void on_btnVerifier_clicked();
    void rafraichir();
    void rafraichirStats();

private:
    QSqlQueryModel *modeleCourant();
    void rafraichirOffres();
    void rafraichirCredit();
    void modifierClient(const QString &id);
    void supprimerClient(const QString &id);

    Ui::ClientsWindow *ui;
    BarChart *m_chart = nullptr;
    bool m_croissant = true;
    bool m_lectureSeule = false;
};

#endif // CLIENTSWINDOW_H
