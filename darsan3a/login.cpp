#include "login.h"
#include "ui_login.h"
#include "appwindow.h"

Login::Login(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::Login)
{
    ui->setupUi(this);
}

Login::~Login()
{
    delete ui;
}

void Login::on_connectButton_clicked()
{
    // TODO: verify usernameEdit / passwordEdit here before opening the app.
    AppWindow *app = new AppWindow();
    app->setAttribute(Qt::WA_DeleteOnClose);
    app->show();

    this->close();
}
