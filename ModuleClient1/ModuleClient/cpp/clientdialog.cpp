#include "clientdialog.h"
#include "ui_clientdialog.h"
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>

ClientDialog::ClientDialog(QWidget *parent, const Client &c) : QDialog(parent), ui(new Ui::ClientDialog)
{
    ui->setupUi(this);
    ui->buttonBox->button(QDialogButtonBox::Ok)->setText("Enregistrer");
    ui->buttonBox->button(QDialogButtonBox::Cancel)->setText("Annuler");
    ui->leId->setReadOnly(true);
    ui->leId->setText(c.getId());       ui->leNom->setText(c.getNom());
    ui->leEmail->setText(c.getEmail()); ui->leTel->setText(c.getTel());
    ui->leVille->setText(c.getVille()); ui->cbStatut->setCurrentText(c.getStatut());
    ui->deNaissance->setDate(c.getDateNaiss());
    ui->sbPlafond->setValue(c.getPlafond()); ui->sbCredit->setValue(c.getCredit());
}
ClientDialog::~ClientDialog() { delete ui; }

Client ClientDialog::client() const
{
    return Client(ui->leId->text(), ui->leNom->text().trimmed(), ui->leEmail->text().trimmed(),
                  ui->leTel->text().trimmed(), ui->leVille->text().trimmed(), ui->cbStatut->currentText(),
                  ui->deNaissance->date(), ui->sbPlafond->value(), ui->sbCredit->value());
}

void ClientDialog::accept()
{
    const QRegularExpression mail("^[\\w.+-]+@[\\w-]+\\.[\\w.]+$");
    if (ui->leNom->text().trimmed().isEmpty()) { QMessageBox::warning(this, "Saisie", "Le nom est obligatoire."); return; }
    if (!mail.match(ui->leEmail->text().trimmed()).hasMatch()) { QMessageBox::warning(this, "Saisie", "Email invalide."); return; }
    if (ui->leTel->text().trimmed().length() < 8) { QMessageBox::warning(this, "Saisie", "Téléphone invalide."); return; }
    QDialog::accept();
}
