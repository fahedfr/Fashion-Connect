// =============================================================================
//  MODULE CLIENTS - adresse du client sur la carte (comme le formulaire Fournisseur)
//  Carte « Adresse et localisation » du formulaire client : écrire l'adresse (recherche en Tunisie,
//  suggestions pendant la frappe) ou cliquer sur la carte pour poser l'épingle.
//  Base : CLIENTS.ADRESSE, CLIENTS.LATITUDE, CLIENTS.LONGITUDE (ajoutées toutes seules au démarrage).
//  La page Commandes s'en sert : en choisissant le client, son adresse et sa position sont reprises.
// =============================================================================
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "cartegps.h"
#include "fenetres.h"
#include "commande.h"   // matricule fiscal du client (CLIENT_INFOS), utilisé sur la facture

#include <QEventLoop>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QTimer>
#include <QUrlQuery>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVBoxLayout>

// -----------------------------------------------------------------------------
//  Partie métier
// -----------------------------------------------------------------------------
static void preparerBaseAdresseClient()
{
    static bool fait = false;
    if (fait || !QSqlDatabase::database().isOpen()) return;
    fait = true;
    const QList<QPair<QString, QString>> colonnes = {
        {"ADRESSE", "VARCHAR2(250)"}, {"LATITUDE", "NUMBER(10,6)"}, {"LONGITUDE", "NUMBER(10,6)"}};
    for (const auto &c : colonnes) {
        QSqlQuery test;
        test.prepare("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'CLIENTS' AND COLUMN_NAME = :c");
        test.bindValue(":c", c.first);
        if (test.exec() && test.next() && test.value(0).toInt() == 0) {
            QSqlQuery q;
            if (!q.exec(QString("ALTER TABLE CLIENTS ADD (%1 %2)").arg(c.first, c.second)))
                qWarning("CLIENTS.%s : %s", qPrintable(c.first), qPrintable(q.lastError().text()));
        }
    }
}

bool adresseClient(const QString &idClient, QString *adresse, double *lat, double *lon)
{
    preparerBaseAdresseClient();
    QSqlQuery q;
    q.prepare("SELECT ADRESSE, LATITUDE, LONGITUDE FROM CLIENTS WHERE ID = :id");
    q.bindValue(":id", idClient);
    if (!q.exec() || !q.next()) return false;
    if (adresse) *adresse = q.value(0).toString();
    const bool aPosition = !q.value(1).isNull() && !q.value(2).isNull();
    if (lat) *lat = aPosition ? q.value(1).toDouble() : 0;
    if (lon) *lon = aPosition ? q.value(2).toDouble() : 0;
    return aPosition;
}

static bool enregistrerAdresseClient(const QString &idClient, const QString &adresse, bool aPosition, double lat, double lon)
{
    preparerBaseAdresseClient();
    QSqlQuery q;
    q.prepare("UPDATE CLIENTS SET ADRESSE = :a, LATITUDE = :la, LONGITUDE = :lo WHERE ID = :id");
    const QVariant nul(QMetaType::fromType<double>());
    q.bindValue(":a", adresse.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(adresse.left(250)));
    q.bindValue(":la", aPosition ? QVariant(lat) : nul);
    q.bindValue(":lo", aPosition ? QVariant(lon) : nul);
    q.bindValue(":id", idClient);
    if (!q.exec()) {
        qWarning("Adresse du client %s : %s", qPrintable(idClient), qPrintable(q.lastError().text()));
        return false;
    }
    return true;
}

// -----------------------------------------------------------------------------
//  Ville écrite <-> position sur la carte : les deux doivent désigner le même endroit
// -----------------------------------------------------------------------------
static QString nomSimple(const QString &nom)   // « Ez-Zahra » -> « ezzahra »
{
    QString r;
    const QString d = nom.normalized(QString::NormalizationForm_D).toLower();
    for (QChar c : d) if (c.isLetterOrNumber()) r += c;
    return r;
}

static int ecartLettres(const QString &a, const QString &b)   // nombre de fautes de frappe entre deux noms
{
    QList<int> ligne(b.size() + 1);
    for (int j = 0; j <= b.size(); ++j) ligne[j] = j;
    for (int i = 1; i <= a.size(); ++i) {
        int diag = ligne[0];
        ligne[0] = i;
        for (int j = 1; j <= b.size(); ++j) {
            const int haut = ligne[j];
            ligne[j] = qMin(qMin(haut, ligne[j - 1]) + 1, diag + (a[i - 1] == b[j - 1] ? 0 : 1));
            diag = haut;
        }
    }
    return ligne[b.size()];
}

bool villeCorrespond(const QString &ville, const QStringList &lieux)
{
    const QString v = nomSimple(ville);
    if (v.isEmpty()) return true;
    for (const QString &lieu : lieux) {
        const QString l = nomSimple(lieu);
        if (l.isEmpty()) continue;
        if (l == v) return true;
        if (qMin(l.size(), v.size()) >= 4 && (l.contains(v) || v.contains(l))) return true;   // « Ariana » et « Ariana Ville »
        if (qMin(l.size(), v.size()) >= 6 && ecartLettres(l, v) <= 1) return true;             // « Ezahra »
    }
    return false;
}

static QString lieuLisible(const QString &commune, const QStringList &lieux)   // « Raoued, Ariana »
{
    return lieux.size() > 1 && lieux.last() != commune ? commune + ", " + lieux.last() : commune;
}

// Autre écriture du nom : on demande à la carte comment elle appelle cette ville (en arabe : comment elle appelle le point)
static bool autreNomDuLieu(const QString &ville, const QStringList &lieux, double lat, double lon)
{
    static const QRegularExpression lettreArabe("[\\x{0600}-\\x{06FF}]");
    const bool enArabe = ville.contains(lettreArabe);
    QNetworkAccessManager reseau;
    QUrl url(enArabe ? "https://nominatim.openstreetmap.org/reverse" : "https://nominatim.openstreetmap.org/search");
    QUrlQuery q;
    q.addQueryItem("format", "json");
    q.addQueryItem("accept-language", enArabe ? "ar" : "fr");
    if (enArabe) {
        q.addQueryItem("lat", QString::number(lat, 'f', 6));
        q.addQueryItem("lon", QString::number(lon, 'f', 6));
        q.addQueryItem("zoom", "14");
        q.addQueryItem("addressdetails", "1");
    } else {
        q.addQueryItem("q", ville);
        q.addQueryItem("limit", "5");
        q.addQueryItem("countrycodes", "tn");
    }
    url.setQuery(q);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, "AtelierConfection/1.0");
    req.setTransferTimeout(4000);
    QNetworkReply *rep = reseau.get(req);
    QEventLoop boucle;
    QObject::connect(rep, &QNetworkReply::finished, &boucle, &QEventLoop::quit);
    boucle.exec(QEventLoop::ExcludeUserInputEvents);
    if (rep->error() != QNetworkReply::NoError) return true;   // pas de réponse : on ne bloque pas à tort
    const QJsonDocument doc = QJsonDocument::fromJson(rep->readAll());
    if (enArabe) {
        QStringList noms;
        const QJsonObject a = doc.object().value("address").toObject();
        for (auto it = a.begin(); it != a.end(); ++it)
            if (!it.key().startsWith("country") && it.key() != "road" && it.key() != "postcode") noms << it.value().toString();
        return villeCorrespond(ville, noms);
    }
    const QJsonArray res = doc.array();
    for (const QJsonValue &v : res) {
        const QJsonObject o = v.toObject();
        const int rang = o.value("place_rank").toInt();
        if (rang < 8 || rang > 20) continue;   // du gouvernorat au quartier : ni le pays, ni une rue, ni un magasin
        QString nom = o.value("name").toString();
        nom.remove(QStringLiteral("Délégation ")).remove(QStringLiteral("Gouvernorat "));
        if (!nom.isEmpty() && villeCorrespond(nom, lieux)) return true;
    }
    return false;
}

// Ligne sous la carte : position, et en rouge si la ville écrite n'est pas celle du point
void MainWindow::majVilleCarteClient()
{
    if (!m_carteGpsCli) return;
    QString texte = "Aucune position choisie";
    bool faux = false;
    if (m_carteGpsCli->aPosition()) {
        texte = QString("Position GPS : %1, %2").arg(m_carteGpsCli->latitude(), 0, 'f', 6).arg(m_carteGpsCli->longitude(), 0, 'f', 6);
        if (!m_lieuxCli.isEmpty()) {
            const QString ville = ui->lineVilleCli->text().trimmed();
            faux = !villeCorrespond(ville, m_lieuxCli);
            texte = faux ? QString("La position est à %1, mais la ville écrite est « %2 ».").arg(lieuLisible(m_communeCli, m_lieuxCli), ville)
                         : texte + "  ·  " + lieuLisible(m_communeCli, m_lieuxCli);
        }
    }
    m_coordsCli->setText(texte);
    m_coordsCli->setStyleSheet(faux ? "color:#B4432F;font-weight:bold;" : "");
}

// À l'enregistrement : true si la ville et la carte vont ensemble (ou si on ne peut pas vérifier)
bool MainWindow::verifierVilleClient()
{
    if (!m_carteGpsCli || !m_carteGpsCli->aPosition()) return true;
    const double lat = m_carteGpsCli->latitude(), lon = m_carteGpsCli->longitude();
    if (m_lieuxCli.isEmpty()) {   // réponse de la carte pas encore arrivée : on l'attend un peu
        ui->btnEnregistrerCli->setEnabled(false);
        QEventLoop boucle;
        connect(m_carteGpsCli, &CarteGps::lieuTrouve, &boucle, &QEventLoop::quit);
        QTimer::singleShot(4000, &boucle, &QEventLoop::quit);
        m_carteGpsCli->retrouverAdresse(lat, lon);
        boucle.exec(QEventLoop::ExcludeUserInputEvents);
        ui->btnEnregistrerCli->setEnabled(true);
        if (m_lieuxCli.isEmpty()) return true;   // pas d'Internet : impossible de vérifier, on n'empêche pas le travail
    }
    const QString ville = ui->lineVilleCli->text().trimmed();
    if (ville.isEmpty()) {
        ui->lineVilleCli->setText(m_communeCli);
        return true;
    }
    if (villeCorrespond(ville, m_lieuxCli)) return true;
    ui->btnEnregistrerCli->setEnabled(false);
    const bool dedans = autreNomDuLieu(ville, m_lieuxCli, lat, lon);
    ui->btnEnregistrerCli->setEnabled(true);
    if (dedans) return true;
    majVilleCarteClient();
    if (Fenetre::question(this, "Ville et carte différentes",
                          QString("La ville écrite est « %1 », mais l'épingle sur la carte est à %3.\n\n"
                                  "Oui : mettre « %2 » comme ville et enregistrer.\n"
                                  "Non : revenir au formulaire pour corriger la ville ou l'épingle.")
                              .arg(ville, m_communeCli, lieuLisible(m_communeCli, m_lieuxCli))) == QMessageBox::Yes) {
        ui->lineVilleCli->setText(m_communeCli);
        return true;
    }
    ui->lineVilleCli->setFocus();
    return false;
}

// -----------------------------------------------------------------------------
//  Partie graphique : carte « Adresse et localisation » du formulaire client
// -----------------------------------------------------------------------------
void MainWindow::initialiserCarteClient()
{
    preparerBaseAdresseClient();

    m_carteAdresseCli = new QFrame(ui->formClient);
    m_carteAdresseCli->setObjectName("carteAdresseCli");
    m_carteAdresseCli->setStyleSheet(
        "QFrame#carteAdresseCli{background:white;border:1px solid #EAE2D5;border-radius:16px;}"
        "QLabel{background:transparent;}"
        "QLabel#titreAdresseCli{color:#13878A;font-size:15px;font-weight:bold;}"
        "QLabel#aideAdresseCli,QLabel#coordsAdresseCli{color:#4B6461;font-size:12px;}"
        "QLineEdit{background:#FAF6EF;border:1px solid #DCD2C1;border-radius:10px;padding:0 12px;color:#16363A;}"
        "QPushButton#chercherAdresseCli{background:#13878A;color:white;border:none;border-radius:10px;padding:0 16px;"
        "font-weight:bold;}QPushButton#chercherAdresseCli:hover{background:#0F6F71;}"
        "QPushButton#effacerAdresseCli{background:#FAF6EF;color:#13878A;border:1px solid #DCD2C1;border-radius:10px;"
        "padding:0 14px;font-weight:bold;}");
    auto *v = new QVBoxLayout(m_carteAdresseCli);
    v->setContentsMargins(22, 12, 22, 14);
    v->setSpacing(8);
    auto *titre = new QLabel("Adresse et localisation");
    titre->setObjectName("titreAdresseCli");
    v->addWidget(titre);
    auto *aide = new QLabel("Écrivez l'adresse du client (recherche en Tunisie) ou cliquez directement sur la carte. "
                            "Elle sera reprise dans ses commandes et sur l'itinéraire du livreur.");
    aide->setObjectName("aideAdresseCli");
    aide->setWordWrap(true);
    v->addWidget(aide);
    auto *h = new QHBoxLayout;
    h->setSpacing(8);
    m_lineAdresseCli = new QLineEdit;
    m_lineAdresseCli->setPlaceholderText("Adresse, lien Google Maps ou position (ex. 36.8065, 10.1815)");
    m_lineAdresseCli->setFixedHeight(38);
    auto *chercher = new QPushButton("Chercher sur la carte");
    chercher->setObjectName("chercherAdresseCli");
    chercher->setFixedHeight(38);
    chercher->setCursor(Qt::PointingHandCursor);
    auto *effacer = new QPushButton("Effacer la position");
    effacer->setObjectName("effacerAdresseCli");
    effacer->setFixedHeight(38);
    effacer->setCursor(Qt::PointingHandCursor);
    h->addWidget(m_lineAdresseCli, 1);
    h->addWidget(chercher);
    h->addWidget(effacer);
    v->addLayout(h);
    m_carteGpsCli = new CarteGps(m_carteAdresseCli);
    m_carteGpsCli->setChoixPossible(true);
    m_carteGpsCli->setMinimumHeight(70);
    v->addWidget(m_carteGpsCli, 1);
    m_coordsCli = new QLabel("Aucune position choisie");
    m_coordsCli->setObjectName("coordsAdresseCli");
    v->addWidget(m_coordsCli);

    m_carteGpsCli->brancherSuggestions(m_lineAdresseCli);   // adresses proposées pendant la frappe
    connect(chercher, &QPushButton::clicked, this, [this] { m_carteGpsCli->chercherAdresse(m_lineAdresseCli->text()); });
    connect(m_lineAdresseCli, &QLineEdit::returnPressed, this, [this] { m_carteGpsCli->chercherAdresse(m_lineAdresseCli->text()); });
    connect(effacer, &QPushButton::clicked, this, [this] {
        m_carteGpsCli->effacerPosition();
        m_lieuxCli.clear();
        majVilleCarteClient();
    });
    // l'épingle a bougé : on redemande dans quelle ville elle se trouve
    auto *lieu = new QTimer(m_carteGpsCli);
    lieu->setSingleShot(true);
    lieu->setInterval(1200);   // une demande par seconde au plus (règle du service de carte)
    connect(lieu, &QTimer::timeout, this, [this] {
        if (m_carteGpsCli->aPosition() && m_lieuxCli.isEmpty())
            m_carteGpsCli->retrouverAdresse(m_carteGpsCli->latitude(), m_carteGpsCli->longitude());
    });
    connect(m_carteGpsCli, &CarteGps::positionChoisie, this, [this, lieu](double, double) {
        m_lieuxCli.clear();
        m_communeCli.clear();
        majVilleCarteClient();
        lieu->start();
    });
    connect(m_carteGpsCli, &CarteGps::lieuTrouve, this,
            [this](double lat, double lon, const QStringList &lieux, const QString &commune) {
        if (!m_carteGpsCli->aPosition() || qAbs(lat - m_carteGpsCli->latitude()) > 1e-5
            || qAbs(lon - m_carteGpsCli->longitude()) > 1e-5) return;   // réponse d'une ancienne épingle
        m_lieuxCli = lieux;
        m_communeCli = commune;
        if (ui->lineVilleCli->text().trimmed().isEmpty()) ui->lineVilleCli->setText(commune);   // ville vide : celle de la carte
        majVilleCarteClient();
    });
    connect(ui->lineVilleCli, &QLineEdit::textChanged, this, [this] { majVilleCarteClient(); });
    connect(m_carteGpsCli, &CarteGps::adresseTrouvee, this, [this](const QString &texte) {
        double la, lo;   // un lien ou des chiffres collés sont remplacés par l'adresse écrite
        const QString t = m_lineAdresseCli->text().trimmed();
        // l'adresse remplie par la carte suit l'épingle ; celle écrite à la main n'est jamais remplacée
        if (t.isEmpty() || t == m_adresseCarteCli || t.startsWith("http", Qt::CaseInsensitive)
            || CarteGps::lirePosition(t, la, lo)) {
            m_lineAdresseCli->setText(texte);
            m_adresseCarteCli = m_lineAdresseCli->text().trimmed();
        }
    });
    connect(m_carteGpsCli, &CarteGps::rechercheEchouee, this, [this](const QString &msg) { m_coordsCli->setText(msg); });
}

// ouverture du formulaire : l'adresse et la position du client (ou rien pour un nouveau client)
void MainWindow::chargerAdresseClientForm(const QString &idClient)
{
    if (!m_carteGpsCli) return;
    QString adresse;
    double lat = 0, lon = 0;
    const bool aPosition = !idClient.isEmpty() && adresseClient(idClient, &adresse, &lat, &lon);
    m_lineAdresseCli->setText(adresse);
    m_adresseCarteCli.clear();
    m_lieuxCli.clear();
    m_communeCli.clear();
    m_lineMfCli->setText(idClient.isEmpty() ? QString() : matriculeFiscalClient(idClient));
    if (aPosition) {
        m_carteGpsCli->setPosition(lat, lon, true);
        m_carteGpsCli->retrouverAdresse(lat, lon);   // montre tout de suite si la ville enregistrée ne va pas
    } else {
        m_carteGpsCli->effacerPosition();
        m_carteGpsCli->centrerSur(36.8065, 10.1815, 11);   // Tunis
    }
    majVilleCarteClient();
}

// après l'enregistrement du client
void MainWindow::enregistrerAdresseClientForm(const QString &idClient)
{
    if (!m_carteGpsCli) return;
    enregistrerAdresseClient(idClient, m_lineAdresseCli->text().trimmed(), m_carteGpsCli->aPosition(),
                             m_carteGpsCli->latitude(), m_carteGpsCli->longitude());
    enregistrerMatriculeFiscalClient(idClient, m_lineMfCli->text());
}
