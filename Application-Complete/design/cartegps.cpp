// MODULE FOURNISSEURS - partie GRAPHIQUE : carte GPS (OpenStreetMap), voir cartegps.h
#include "cartegps.h"
#include "parametres.h"   // ModeSombre : ce qui est dessiné à la main suit le mode sombre

#include <QAbstractItemView>
#include <QCompleter>
#include <QDir>
#include <QLineEdit>
#include <QStandardItemModel>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QStandardPaths>
#include <QToolButton>
#include <QUrlQuery>
#include <QTimer>
#include <QRegularExpression>
#include <QWheelEvent>
#include <QtMath>

namespace {
const int TUILE = 256;
const char *AGENT = "DarElSan3aa/1.0 (application de gestion d'atelier, Qt)";

QString dossierCache()
{
    const QString d = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/tuiles_osm2";
    QDir().mkpath(d);
    return d;
}
QString cle(int x, int y, int z) { return QString("%1_%2_%3").arg(z).arg(x).arg(y); }
}

CarteGps::CarteGps(QWidget *parent) : QWidget(parent), m_reseau(new QNetworkAccessManager(this))
{
    setMinimumSize(260, 200);
    setMouseTracking(false);
    setCursor(Qt::OpenHandCursor);
    centrerSur(34.2, 9.6, 6);   // toute la Tunisie par défaut

    auto bouton = [this](const QString &texte) {
        auto *b = new QToolButton(this);
        b->setText(texte);
        b->setFixedSize(30, 30);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet("QToolButton{background:#FFFDF8;color:#13878A;border:1px solid #EAE2D5;border-radius:8px;"
                         "font-size:16px;font-weight:700;}QToolButton:hover{border-color:#13878A;}");
        return b;
    };
    m_plus = bouton("+");
    m_moins = bouton("−");
    connect(m_plus, &QToolButton::clicked, this, [this] { zoomer(1, QPointF(width() / 2.0, height() / 2.0)); });
    connect(m_moins, &QToolButton::clicked, this, [this] { zoomer(-1, QPointF(width() / 2.0, height() / 2.0)); });
}

QString CarteGps::lienItineraire(double lat, double lon)
{
    return QString("https://www.google.com/maps/dir/?api=1&destination=%1,%2")
        .arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6);
}

QString CarteGps::lienRecherche(const QString &adresse)
{
    return "https://www.google.com/maps/search/?api=1&query=" + QString::fromLatin1(QUrl::toPercentEncoding(adresse + ", Tunisie"));
}

QString CarteGps::lienCarte(double lat, double lon)
{
    return QString("https://www.google.com/maps/search/?api=1&query=%1,%2").arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6);
}

QPointF CarteGps::versMonde(double lat, double lon) const
{
    const double n = TUILE * std::pow(2.0, m_zoom);
    const double x = (lon + 180.0) / 360.0 * n;
    const double r = qDegreesToRadians(qBound(-85.0, lat, 85.0));
    const double y = (1.0 - std::log(std::tan(r) + 1.0 / std::cos(r)) / M_PI) / 2.0 * n;
    return QPointF(x, y);
}

void CarteGps::versGeo(const QPointF &monde, double &lat, double &lon) const
{
    const double n = TUILE * std::pow(2.0, m_zoom);
    lon = monde.x() / n * 360.0 - 180.0;
    lat = qRadiansToDegrees(std::atan(std::sinh(M_PI * (1 - 2 * monde.y() / n))));
}

void CarteGps::centrerSur(double lat, double lon, int zoom)
{
    m_zoom = qBound(3, zoom, 18);
    m_centre = versMonde(lat, lon);
    update();
}

void CarteGps::setPosition(double lat, double lon, bool centrer)
{
    m_aPosition = true;
    m_lat = lat;
    m_lon = lon;
    if (centrer) centrerSur(lat, lon, qMax(m_zoom, 15));
    update();
}

void CarteGps::effacerPosition()
{
    m_aPosition = false;
    update();
}

void CarteGps::zoomer(int delta, const QPointF &autour)
{
    const int nouveau = qBound(3, m_zoom + delta, 18);
    if (nouveau == m_zoom) return;
    double lat, lon;
    const QPointF coin = m_centre - QPointF(width() / 2.0, height() / 2.0);
    versGeo(coin + autour, lat, lon);   // le point sous la souris reste sous la souris
    m_zoom = nouveau;
    m_centre = versMonde(lat, lon) - autour + QPointF(width() / 2.0, height() / 2.0);
    update();
}

void CarteGps::demanderTuile(int x, int y, int z)
{
    const QString k = cle(x, y, z);
    if (m_enCours.contains(k)) return;
    const QString fichier = dossierCache() + "/" + k + ".png";
    if (QFile::exists(fichier)) {
        QPixmap pm(fichier);
        if (!pm.isNull()) { m_tuiles.insert(k, pm); return; }
    }
    m_enCours.insert(k);
    // fond OpenStreetMap standard (gratuit, sans clé)
    QNetworkRequest req(QUrl(QString("https://tile.openstreetmap.org/%1/%2/%3.png").arg(z).arg(x).arg(y)));
    req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
    QNetworkReply *rep = m_reseau->get(req);
    connect(rep, &QNetworkReply::finished, this, [this, rep, k, fichier] {
        rep->deleteLater();
        m_enCours.remove(k);
        if (rep->error() != QNetworkReply::NoError) return;
        const QByteArray donnees = rep->readAll();
        QPixmap pm;
        if (!pm.loadFromData(donnees)) return;
        QFile f(fichier);
        if (f.open(QIODevice::WriteOnly)) f.write(donnees);
        if (m_tuiles.size() > 400) m_tuiles.clear();
        m_tuiles.insert(k, pm);
        update();
    });
}

void CarteGps::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath forme;
    forme.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
    p.setClipPath(forme);
    p.fillRect(rect(), ModeSombre::fond(QColor("#F3EDE3")));

    const QPointF coin = m_centre - QPointF(width() / 2.0, height() / 2.0);
    const int nb = 1 << m_zoom;
    const int x0 = int(std::floor(coin.x() / TUILE)), y0 = int(std::floor(coin.y() / TUILE));
    const int x1 = int(std::floor((coin.x() + width()) / TUILE)), y1 = int(std::floor((coin.y() + height()) / TUILE));
    for (int ty = y0; ty <= y1; ++ty) {
        if (ty < 0 || ty >= nb) continue;
        for (int tx = x0; tx <= x1; ++tx) {
            const int xw = ((tx % nb) + nb) % nb;
            const QString k = cle(xw, ty, m_zoom);
            const QPointF pos(tx * TUILE - coin.x(), ty * TUILE - coin.y());
            if (m_tuiles.contains(k)) p.drawPixmap(pos, m_tuiles.value(k));
            else demanderTuile(xw, ty, m_zoom);
        }
    }

    // épingle orange
    if (m_aPosition) {
        const QPointF c = versMonde(m_lat, m_lon) - coin;
        QPainterPath pin;
        pin.moveTo(c);
        pin.cubicTo(c + QPointF(-4, -10), c + QPointF(-13, -16), c + QPointF(-13, -26));
        pin.arcTo(QRectF(c.x() - 13, c.y() - 39, 26, 26), 180, -180);
        pin.cubicTo(c + QPointF(13, -16), c + QPointF(4, -10), c);
        p.setPen(QPen(QColor("#FFFDF8"), 2));
        p.setBrush(QColor("#E2712B"));
        p.drawPath(pin);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#FFFDF8"));
        p.drawEllipse(c + QPointF(0, -26), 4.5, 4.5);
    }

    // mention obligatoire des données OpenStreetMap
    QFont f = font();
    f.setPixelSize(10);
    p.setFont(f);
    const QString mention = QString::fromUtf8("© OpenStreetMap");
    const QRectF r(width() - 104, height() - 18, 100, 16);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 253, 248, 210));
    p.drawRoundedRect(r, 4, 4);
    p.setPen(QColor("#4B6461"));
    p.drawText(r, Qt::AlignCenter, mention);

    p.setClipping(false);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#EAE2D5"), 1));
    p.drawPath(forme);
}

void CarteGps::resizeEvent(QResizeEvent *)
{
    m_plus->move(width() - 40, 10);
    m_moins->move(width() - 40, 44);
}

void CarteGps::mousePressEvent(QMouseEvent *e)
{
    m_appui = m_dernier = e->position().toPoint();
    m_glisse = false;
    if (!m_choix) setCursor(Qt::ClosedHandCursor);
}

void CarteGps::mouseMoveEvent(QMouseEvent *e)
{
    if (!(e->buttons() & Qt::LeftButton)) return;
    const QPoint pos = e->position().toPoint();
    if ((pos - m_appui).manhattanLength() > 4) m_glisse = true;
    if (m_glisse) {
        m_centre -= QPointF(pos - m_dernier);
        m_dernier = pos;
        update();
    }
}

void CarteGps::mouseReleaseEvent(QMouseEvent *e)
{
    if (!m_choix) setCursor(Qt::OpenHandCursor);
    if (m_glisse || !m_choix || e->button() != Qt::LeftButton) return;
    double lat, lon;
    versGeo(m_centre - QPointF(width() / 2.0, height() / 2.0) + e->position(), lat, lon);
    setPosition(lat, lon, false);
    emit positionChoisie(lat, lon);
    retrouverAdresse(lat, lon);
}

void CarteGps::wheelEvent(QWheelEvent *e)
{
    zoomer(e->angleDelta().y() > 0 ? 1 : -1, e->position());
}

// Lit une position dans un texte collé : lien Google Maps (« @36.75,10.22 », « q=36.75,10.22 », « !3d36.75!4d10.22 »)
// ou simplement « 36.7512, 10.2234 ». Renvoie false s'il n'y a pas de coordonnées.
bool CarteGps::lirePosition(const QString &texte, double &lat, double &lon)
{
    static const QRegularExpression formes[] = {
        QRegularExpression("!3d(-?\\d+\\.\\d+)!4d(-?\\d+\\.\\d+)"),
        QRegularExpression("@(-?\\d+\\.\\d+),\\s*(-?\\d+\\.\\d+)"),
        QRegularExpression("[?&](?:q|query|destination|ll)=(-?\\d+\\.\\d+)(?:,|%2C)\\s*(-?\\d+\\.\\d+)"),
        QRegularExpression("^\\s*(-?\\d{1,2}\\.\\d+)\\s*[,; ]\\s*(-?\\d{1,3}\\.\\d+)\\s*$"),
    };
    for (const QRegularExpression &re : formes) {
        const QRegularExpressionMatch m = re.match(texte);
        if (!m.hasMatch()) continue;
        lat = m.captured(1).toDouble();
        lon = m.captured(2).toDouble();
        if (qAbs(lat) <= 90 && qAbs(lon) <= 180) return true;
    }
    return false;
}

// Adresse -> position. Ordre : coordonnées ou lien Google Maps collés (le plus fiable),
// lien court Google Maps (on suit la redirection), sinon recherche de l'adresse EN TUNISIE (Nominatim).
void CarteGps::chercherAdresse(const QString &adresse)
{
    const QString texte = adresse.trimmed();
    if (texte.isEmpty()) return;
    double lat, lon;
    if (lirePosition(texte, lat, lon)) {
        setPosition(lat, lon, true);
        emit positionChoisie(lat, lon);
        retrouverAdresse(lat, lon);
        return;
    }
    if (texte.startsWith("http", Qt::CaseInsensitive)) {   // lien court maps.app.goo.gl / goo.gl/maps
        QNetworkRequest req{QUrl(texte)};
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
        QNetworkReply *rep = m_reseau->get(req);
        connect(rep, &QNetworkReply::finished, this, [this, rep] {
            rep->deleteLater();
            double la, lo;
            const QString finale = QUrl::fromPercentEncoding(rep->url().toString().toUtf8());
            if (lirePosition(finale, la, lo) || lirePosition(QString::fromUtf8(rep->read(200000)), la, lo)) {
                setPosition(la, lo, true);
                emit positionChoisie(la, lo);
                retrouverAdresse(la, lo);
            } else {
                emit rechercheEchouee("Ce lien ne contient pas de position. Dans Google Maps, faites un clic droit sur "
                                      "l'endroit et copiez les chiffres (ex. 36.7512, 10.2234), puis collez-les ici.");
            }
        });
        return;
    }
    chercherNominatim(texte, 0);
}

void CarteGps::chercherNominatim(const QString &adresse, int essai)
{
    // Les adresses longues (« N° 8 rue ..., zone 1, Saint Gobain, Ben Arous, 2080 ») sont souvent introuvables
    // en entier : on enlève le début petit à petit (rue -> quartier -> ville) jusqu'à trouver.
    QStringList morceaux = adresse.split(',', Qt::SkipEmptyParts);
    for (QString &m : morceaux) m = m.trimmed();
    morceaux.removeAll(QString());
    morceaux.removeIf([](const QString &m) { return m.compare("Tunisie", Qt::CaseInsensitive) == 0
                                                   || m.compare("Tunisia", Qt::CaseInsensitive) == 0; });
    if (essai >= morceaux.size()) {
        emit rechercheEchouee("Adresse introuvable en Tunisie. Collez plutôt la position copiée de Google Maps "
                              "(clic droit sur l'endroit → les chiffres, ex. 36.7512, 10.2234), ou cliquez sur la carte.");
        return;
    }
    const QString q0 = morceaux.mid(essai).join(", ");
    QUrl url("https://nominatim.openstreetmap.org/search");
    QUrlQuery q;
    q.addQueryItem("q", q0);
    q.addQueryItem("format", "json");
    q.addQueryItem("limit", "1");
    q.addQueryItem("countrycodes", "tn");          // seulement en Tunisie
    q.addQueryItem("accept-language", "fr");
    url.setQuery(q);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
    QNetworkReply *rep = m_reseau->get(req);
    connect(rep, &QNetworkReply::finished, this, [this, rep, adresse, essai] {
        rep->deleteLater();
        if (rep->error() != QNetworkReply::NoError) {
            emit rechercheEchouee("Pas de connexion Internet : la carte ne peut pas chercher l'adresse.");
            return;
        }
        const QJsonArray res = QJsonDocument::fromJson(rep->readAll()).array();
        if (res.isEmpty()) {
            QTimer::singleShot(1100, this, [this, adresse, essai] { chercherNominatim(adresse, essai + 1); });  // 1 demande / s
            return;
        }
        const QJsonObject o = res.first().toObject();
        const double lat = o.value("lat").toString().toDouble(), lon = o.value("lon").toString().toDouble();
        setPosition(lat, lon, true);
        emit positionChoisie(lat, lon);
        if (essai > 0)
            emit rechercheEchouee("Seule une partie de l'adresse a été trouvée : vérifiez l'épingle et déplacez-la "
                                  "d'un clic si besoin.");
    });
}

// Position -> adresse (pour remplir le champ quand on clique sur la carte)
void CarteGps::retrouverAdresse(double lat, double lon)
{
    QUrl url("https://nominatim.openstreetmap.org/reverse");
    QUrlQuery q;
    q.addQueryItem("lat", QString::number(lat, 'f', 6));
    q.addQueryItem("lon", QString::number(lon, 'f', 6));
    q.addQueryItem("format", "json");
    q.addQueryItem("addressdetails", "1");
    q.addQueryItem("accept-language", "fr");
    url.setQuery(q);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
    QNetworkReply *rep = m_reseau->get(req);
    connect(rep, &QNetworkReply::finished, this, [this, rep, lat, lon] {
        rep->deleteLater();
        if (rep->error() != QNetworkReply::NoError) return;
        const QJsonObject o = QJsonDocument::fromJson(rep->readAll()).object();
        const QString texte = o.value("display_name").toString();
        if (texte.isEmpty()) return;
        const QJsonObject a = o.value("address").toObject();
        QStringList lieux;
        QString commune;
        for (const char *cle : {"town", "city", "village", "municipality", "state_district", "city_district",
                                "suburb", "county", "quarter", "neighbourhood", "hamlet", "locality", "residential", "state"}) {
            QString nom = a.value(QLatin1String(cle)).toString().trimmed();
            for (const QString &debut : {QStringLiteral("Délégation "), QStringLiteral("Gouvernorat ")})
                if (nom.startsWith(debut, Qt::CaseInsensitive)) nom = nom.mid(debut.size());
            if (nom.isEmpty()) continue;
            if (commune.isEmpty()) commune = nom;
            lieux.removeAll(nom);   // le gouvernorat reste le dernier de la liste
            lieux << nom;
        }
        if (!lieux.isEmpty()) emit lieuTrouve(lat, lon, lieux, commune);
        emit adresseTrouvee(texte);
    });
}

// =============================================================================
//  Suggestions d'adresses pendant la frappe (service gratuit Photon, fait pour ça ; limité à la Tunisie)
// =============================================================================
void CarteGps::brancherSuggestions(QLineEdit *champ)
{
    auto *modele = new QStandardItemModel(champ);
    auto *completeur = new QCompleter(modele, champ);
    completeur->setCompletionMode(QCompleter::UnfilteredPopupCompletion);   // la liste vient du service
    completeur->setCaseSensitivity(Qt::CaseInsensitive);
    completeur->setMaxVisibleItems(7);
    completeur->setWidget(champ);
    QAbstractItemView *liste = completeur->popup();
    liste->setStyleSheet("QListView{background:#FFFFFF;border:1px solid #EAE2D5;border-radius:10px;padding:4px;"
                         "font-family:'DS Manrope';font-size:13px;color:#16363A;outline:0;}"
                         "QListView::item{padding:8px 10px;border-radius:6px;}"
                         "QListView::item:selected,QListView::item:hover{background:#F3EDE3;color:#13878A;}");

    auto *attente = new QTimer(champ);
    attente->setSingleShot(true);
    attente->setInterval(350);   // on attend que la personne arrête de taper
    connect(champ, &QLineEdit::textEdited, attente, [attente] { attente->start(); });

    connect(attente, &QTimer::timeout, this, [this, champ, modele, completeur] {
        const QString texte = champ->text().trimmed();
        double la, lo;
        if (texte.size() < 3 || texte.startsWith("http", Qt::CaseInsensitive) || lirePosition(texte, la, lo)) {
            completeur->popup()->hide();
            return;
        }
        if (m_suggestionEnCours) m_suggestionEnCours->abort();
        QUrl url("https://photon.komoot.io/api/");
        QUrlQuery q;
        q.addQueryItem("q", texte);
        q.addQueryItem("limit", "7");
        q.addQueryItem("lang", "fr");
        q.addQueryItem("bbox", "7.5,30.2,11.7,37.6");   // la Tunisie
        url.setQuery(q);
        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::UserAgentHeader, AGENT);
        QNetworkReply *rep = m_reseau->get(req);
        m_suggestionEnCours = rep;
        connect(rep, &QNetworkReply::finished, this, [this, rep, champ, modele, completeur] {
            rep->deleteLater();
            if (m_suggestionEnCours == rep) m_suggestionEnCours = nullptr;
            if (rep->error() != QNetworkReply::NoError) return;
            const QJsonArray res = QJsonDocument::fromJson(rep->readAll()).object().value("features").toArray();
            modele->clear();
            QSet<QString> dejaVu;
            for (const QJsonValue &v : res) {
                const QJsonObject o = v.toObject();
                const QJsonObject pr = o.value("properties").toObject();
                if (pr.value("countrycode").toString().compare("TN", Qt::CaseInsensitive) != 0) continue;
                QStringList morceaux;
                const QString rue = (pr.value("housenumber").toString() + " " + pr.value("street").toString()).trimmed();
                for (const QString &m : {pr.value("name").toString(), rue, pr.value("district").toString(),
                                         pr.value("city").toString(), pr.value("county").toString(),
                                         pr.value("state").toString(), pr.value("postcode").toString()})
                    if (!m.isEmpty() && !morceaux.contains(m)) morceaux << m;
                const QString libelle = morceaux.join(", ");
                if (libelle.isEmpty() || dejaVu.contains(libelle)) continue;
                dejaVu.insert(libelle);
                const QJsonArray c = o.value("geometry").toObject().value("coordinates").toArray();
                auto *item = new QStandardItem(libelle);
                item->setData(c.at(1).toDouble(), Qt::UserRole);       // latitude
                item->setData(c.at(0).toDouble(), Qt::UserRole + 1);   // longitude
                modele->appendRow(item);
            }
            if (modele->rowCount() > 0 && champ->hasFocus()) {
                completeur->setCompletionPrefix(QString());
                completeur->complete(QRect(0, 0, champ->width(), champ->height()));
            } else {
                completeur->popup()->hide();
            }
        });
    });

    connect(completeur, QOverload<const QModelIndex &>::of(&QCompleter::activated), this,
            [this, champ](const QModelIndex &i) {
        const double lat = i.data(Qt::UserRole).toDouble(), lon = i.data(Qt::UserRole + 1).toDouble();
        champ->setText(i.data().toString());
        setPosition(lat, lon, true);
        emit positionChoisie(lat, lon);
    });
}
