// =============================================================================
//  MODULE PRODUIT - ESSAYAGE VIRTUEL : appel des IA gratuites de Hugging Face (voir clientgradio.h)
// =============================================================================
#include "clientgradio.h"

#include "src/webp/decode.h"   // décodeur WebP (produit/libwebp, licence BSD)

#include <QBuffer>
#include <QHttpMultiPart>
#include <QPainter>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace {

// Photo envoyée à l'IA : PNG sans transparence (fond blanc), 1024 px maximum
QByteArray enPng(const QImage &img)
{
    QImage petite = img.width() > 1024 || img.height() > 1024
                        ? img.scaled(1024, 1024, Qt::KeepAspectRatio, Qt::SmoothTransformation) : img;
    QImage fond(petite.size(), QImage::Format_RGB32);
    fond.fill(Qt::white);
    {
        QPainter p(&fond);
        p.drawImage(0, 0, petite);
    }
    QByteArray png;
    QBuffer tampon(&png);
    tampon.open(QIODevice::WriteOnly);
    fond.save(&tampon, "PNG");
    return png;
}

// Remplace {"__image": n} par la description Gradio du fichier envoyé
QJsonValue remplacer(const QJsonValue &v, const QStringList &chemins)
{
    if (v.isObject()) {
        const QJsonObject o = v.toObject();
        if (o.contains("__image")) {
            const int n = o.value("__image").toInt();
            return QJsonObject{{"path", chemins.value(n)}, {"orig_name", QString("photo%1.png").arg(n)},
                               {"meta", QJsonObject{{"_type", "gradio.FileData"}}}};
        }
        QJsonObject r;
        for (auto it = o.begin(); it != o.end(); ++it)
            r.insert(it.key(), remplacer(it.value(), chemins));
        return r;
    }
    if (v.isArray()) {
        QJsonArray r;
        for (const QJsonValue &e : v.toArray())
            r.append(remplacer(e, chemins));
        return r;
    }
    return v;
}

// Première photo du résultat : un fichier {"url": ..., "path": ...}, éventuellement dans une galerie
QJsonObject premierFichier(const QJsonValue &v)
{
    if (v.isObject()) {
        const QJsonObject o = v.toObject();
        if (o.contains("path") && (o.value("url").isString() || o.value("path").isString()))
            return o;
        for (const QJsonValue &e : o)
            if (const QJsonObject f = premierFichier(e); !f.isEmpty())
                return f;
    } else if (v.isArray()) {
        for (const QJsonValue &e : v.toArray())
            if (const QJsonObject f = premierFichier(e); !f.isEmpty())
                return f;
    }
    return QJsonObject();
}

// Message lisible pour une erreur Gradio / Hugging Face
QString traduire(const QString &brut, int code)
{
    const QString t = brut.toLower();
    if (t.contains("quota") || t.contains("runs limit") || code == 429)
        return "quota gratuit du jour atteint";
    if (code == 401 || code == 403)
        return "jeton Hugging Face refusé";
    if (code == 404)
        return "IA introuvable (Space arrêté)";
    if (code == 502 || code == 503 || t.contains("sleeping") || t.contains("building"))
        return "IA en cours de démarrage ou en pause";
    if (brut.isEmpty())
        return "l'IA n'a pas répondu (quota atteint ou serveur saturé)";
    return brut.left(200);
}

} // namespace

ClientGradio::ClientGradio(QNetworkAccessManager *reseau, QObject *parent) : QObject(parent), m_reseau(reseau) {}

QImage ClientGradio::lireImage(const QByteArray &donnees)
{
    QImage img = QImage::fromData(donnees);
    if (!img.isNull())
        return img;
    // WebP : "RIFF" .... "WEBP"
    if (donnees.size() > 12 && donnees.startsWith("RIFF") && donnees.mid(8, 4) == "WEBP") {
        int l = 0, h = 0;
        uint8_t *pixels = WebPDecodeRGBA(reinterpret_cast<const uint8_t *>(donnees.constData()),
                                         size_t(donnees.size()), &l, &h);
        if (pixels) {
            img = QImage(pixels, l, h, l * 4, QImage::Format_RGBA8888).copy();   // copie : libwebp garde sa mémoire
            WebPFree(pixels);
        }
    }
    return img;
}

QNetworkRequest ClientGradio::requete(const QString &url) const
{
    QNetworkRequest req{QUrl(url)};
    if (!m_jeton.isEmpty())
        req.setRawHeader("Authorization", "Bearer " + m_jeton.toUtf8());
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(240000);   // l'attente dans la file des GPU gratuits peut être longue
    return req;
}

void ClientGradio::annuler()
{
    ++m_tour;
    if (m_reponse) {
        QNetworkReply *r = m_reponse;
        m_reponse = nullptr;
        r->disconnect(this);
        r->abort();
        r->deleteLater();
    }
}

void ClientGradio::suivre(QNetworkReply *r, std::function<void(QNetworkReply *)> suite)
{
    m_reponse = r;
    const int tour = m_tour;
    connect(r, &QNetworkReply::finished, this, [this, r, tour, suite]() {
        r->deleteLater();
        if (tour != m_tour || m_reponse != r)   // annulée entre-temps
            return;
        m_reponse = nullptr;
        suite(r);
    });
}

void ClientGradio::appeler(const QString &hote, const QString &fonction, const QJsonArray &donnees,
                           const QList<QImage> &images, Fin fin)
{
    annuler();
    etapePrefixe(m_tour, hote, fonction, donnees, images, fin);
}

// 0) préfixe de l'API (Gradio 4 : "", Gradio 5 et 6 : "/gradio_api"), lu une seule fois par Space
void ClientGradio::etapePrefixe(int tour, const QString &hote, const QString &fonction, const QJsonArray &donnees,
                                const QList<QImage> &images, Fin fin)
{
    if (m_prefixes.contains(hote)) {
        etapeEnvoi(tour, hote + m_prefixes.value(hote), fonction, donnees, images, {}, fin);
        return;
    }
    QNetworkRequest req = requete(hote + "/config");
    req.setTransferTimeout(60000);
    suivre(m_reseau->get(req), [=](QNetworkReply *r) {
        const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonObject config = QJsonDocument::fromJson(r->readAll()).object();
        if (config.isEmpty()) {
            fin(QImage(), traduire(code ? QString() : r->errorString(), code));
            return;
        }
        m_prefixes.insert(hote, config.value("api_prefix").toString());
        etapeEnvoi(tour, hote + m_prefixes.value(hote), fonction, donnees, images, {}, fin);
    });
}

// 1) envoi des photos, une par une
void ClientGradio::etapeEnvoi(int tour, const QString &base, const QString &fonction, const QJsonArray &donnees,
                              const QList<QImage> &images, QStringList chemins, Fin fin)
{
    if (chemins.size() >= images.size()) {
        QJsonArray finales;
        for (const QJsonValue &v : donnees)
            finales.append(remplacer(v, chemins));
        etapeCalcul(tour, base, fonction, finales, fin);
        return;
    }
    auto *envoi = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    QHttpPart part;
    part.setHeader(QNetworkRequest::ContentTypeHeader, "image/png");
    part.setHeader(QNetworkRequest::ContentDispositionHeader,
                   QString("form-data; name=\"files\"; filename=\"photo%1.png\"").arg(chemins.size()));
    part.setBody(enPng(images[chemins.size()]));
    envoi->append(part);
    QNetworkReply *rep = m_reseau->post(requete(base + "/upload"), envoi);
    envoi->setParent(rep);
    suivre(rep, [=](QNetworkReply *r) mutable {
        const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonArray liste = QJsonDocument::fromJson(r->readAll()).array();
        if (liste.isEmpty() || !liste.first().isString()) {
            fin(QImage(), "envoi de la photo impossible : " + traduire(r->errorString(), code));
            return;
        }
        chemins << liste.first().toString();
        etapeEnvoi(tour, base, fonction, donnees, images, chemins, fin);
    });
}

// 2) lancement du calcul, 3) attente du résultat, 4) téléchargement de la photo
void ClientGradio::etapeCalcul(int tour, const QString &base, const QString &fonction, const QJsonArray &donnees,
                               Fin fin)
{
    QNetworkRequest req = requete(base + "/call/" + fonction);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    const QByteArray corps = QJsonDocument(QJsonObject{{"data", donnees}}).toJson(QJsonDocument::Compact);
    suivre(m_reseau->post(req, corps), [=](QNetworkReply *r) {
        const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray reponse = r->readAll();
        const QString id = QJsonDocument::fromJson(reponse).object().value("event_id").toString();
        if (id.isEmpty()) {
            const QJsonObject o = QJsonDocument::fromJson(reponse).object();
            fin(QImage(), traduire(o.value("detail").toVariant().toString() + o.value("error").toString(), code));
            return;
        }
        suivre(m_reseau->get(requete(base + "/call/" + fonction + "/" + id)), [=](QNetworkReply *r2) {
            const int code2 = r2->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            // flux : « event: xxx » puis « data: ... » ; on garde le dernier événement
            QString evenement;
            QByteArray data;
            for (const QByteArray &ligne : r2->readAll().split('\n')) {
                if (ligne.startsWith("event:"))
                    evenement = QString::fromUtf8(ligne.mid(6).trimmed());
                else if (ligne.startsWith("data:") && evenement != "heartbeat")
                    data = ligne.mid(5).trimmed();
            }
            if (evenement != "complete") {
                const QJsonValue v = QJsonDocument::fromJson("[" + data + "]").array().first();
                fin(QImage(), traduire(v.isString() ? v.toString()
                                                    : (code2 == 200 ? QString() : r2->errorString()), code2));
                return;
            }
            const QJsonObject fichier = premierFichier(QJsonDocument::fromJson(data).array());
            QString url = fichier.value("url").toString();
            if (url.isEmpty() && !fichier.value("path").toString().isEmpty())
                url = base + "/file=" + fichier.value("path").toString();
            if (url.isEmpty()) {
                fin(QImage(), "l'IA n'a pas renvoyé de photo");
                return;
            }
            suivre(m_reseau->get(requete(url)), [=](QNetworkReply *r3) {
                const QImage img = lireImage(r3->readAll());
                fin(img, img.isNull() ? QString("photo reçue illisible") : QString());
            });
        });
    });
    Q_UNUSED(tour)
}
