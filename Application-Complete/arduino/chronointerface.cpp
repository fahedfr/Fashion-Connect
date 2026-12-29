// =============================================================================
//  ARDUINO : CHRONO DE PRODUCTION (branche arduino-akrem-ali) - partie GRAPHIQUE
//  Page Fournisseurs, bouton « Chrono » : l'Arduino chronomètre la production d'un
//  fournisseur et envoie des lignes terminées par \n : READY, START, STOP,MM:SS.
//  Au STOP, le temps est enregistré dans Oracle (FOURNISSEUR.TEMPS_PROD).
//  Classe Arduino (connexion série) : arduino/arduino.h
// =============================================================================
#include "fournisseurinterface.h"
#include "fournisseur.h"
#include "arduino.h"
#include "fenetrearduino.h"
#include "ui_mainwindow.h"

#include <QCheckBox>
#include <QComboBox>
#include <QElapsedTimer>
#include <QRegularExpression>
#include <QSerialPortInfo>
#include <QTableWidget>
#include <QTimer>
#ifdef AVEC_EMPLOYE
#include "pointagerfid.h"   // port du lecteur RFID : le chrono ne le prend pas
#else
namespace PointageRfid { inline bool portReserve(const QString &) { return false; } }
#endif

// Arduino officiel / clone CH340 / FTDI
static bool ressembleArduinoChrono(const QSerialPortInfo &info)
{
    const QString d = (info.description() + " " + info.manufacturer()).toLower();
    return info.vendorIdentifier() == 0x2341 || info.vendorIdentifier() == 0x2A03
           || info.vendorIdentifier() == 0x1A86 || info.vendorIdentifier() == 0x0403
           || d.contains("arduino") || d.contains("ch340") || d.contains("usb-serial")
           || d.contains("usb serial") || d.contains("ftdi");
}

QVector<SupplierData> &fournisseursCharges();   // fournisseurinterface.cpp (rempli depuis Oracle)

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
    Arduino arduino;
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
        const bool c = arduino.getserial()->isOpen();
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
            QSerialPort *s = arduino.getserial();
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
            QSerialPort *s = arduino.getserial();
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
        const QString port = arduino.getserial()->portName();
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
    connect(arduino.getserial(), &QSerialPort::readyRead, &fenetre, [&]() {
        tampon += arduino.read_from_arduino();
        int pos;
        while ((pos = tampon.indexOf('\n')) >= 0) {
            const QString ligne = QString::fromUtf8(tampon.left(pos)).trimmed();
            tampon.remove(0, pos + 1);
            if (!ligne.isEmpty()) traiterLigne(ligne);
        }
    });
    connect(btnConnecter, &QPushButton::clicked, &fenetre, [&]() {
        if (arduino.getserial()->isOpen()) {
            arduino.close_arduino();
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
    arduino.close_arduino();
    if (modifie) refreshSupplierTable();
}
