#ifndef CLIENTDIALOG_H
#define CLIENTDIALOG_H
#include <QDialog>
#include "client.h"

namespace Ui { class ClientDialog; }

class ClientDialog : public QDialog {
    Q_OBJECT
public:
    explicit ClientDialog(QWidget *parent, const Client &c);
    ~ClientDialog();
    Client client() const;
    void accept() override;     // contrôle de saisie
private:
    Ui::ClientDialog *ui;
};
#endif
