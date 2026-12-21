// MODULES ACCUEIL + PRODUIT + COMMANDE (un dossier par module) - Dar el san3aa : version autonome (style liquide)
#include "darsan3a.h"
#include "produit.h"
#include "commande.h"
#include "commandechart.h"
#include "accueil.h"
#include "mainwindow.h"
#include "ui_darsan3a.h"

// =============================================================================
//  produit/clientgradio.cpp
// =============================================================================
namespace fichier_produit_clientgradio_cpp {}
using namespace fichier_produit_clientgradio_cpp;
// =============================================================================
//  MODULE PRODUIT - ESSAYAGE VIRTUEL : appel des IA gratuites de Hugging Face (voir clientgradio.h)
// =============================================================================
// (#include "clientgradio.h" : dans ce fichier)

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

namespace fichier_produit_clientgradio_cpp {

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


// =============================================================================
//  produit/essayage.cpp
// =============================================================================
namespace fichier_produit_essayage_cpp {}
using namespace fichier_produit_essayage_cpp;
// =============================================================================
//  MODULE PRODUIT - ESSAYAGE VIRTUEL (partie MÉTIER) : voir essayage.h
//  Pas de SQL ici : les articles sont lus par la classe Produit (Produit::lister / charger).
// =============================================================================
// (#include "essayage.h" : dans ce fichier)
#ifdef AVEC_VISAGE
#include "visage.h"
#endif
// (#include "clientgradio.h" : dans ce fichier)

#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QFile>
#include <QHttpMultiPart>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

namespace fichier_produit_essayage_cpp {

QString simple(const QString &t)
{
    const QString r = t.normalized(QString::NormalizationForm_D).toLower();
    QString res;
    for (const QChar c : r)
        if (c.category() != QChar::Mark_NonSpacing)
            res += c;
    return res;
}

bool contientUn(const QString &texte, std::initializer_list<const char *> mots)
{
    for (const char *m : mots)
        if (texte.contains(QLatin1String(m)))
            return true;
    return false;
}

QSettings reglages() { return QSettings("DarElSanaa", "Essayage"); }

} // namespace

// =============================================================================
//  GUIDE DES TAILLES (mesures du corps en cm)
//  Sources : guides des tailles des enseignes européennes (H&M, Zara, Primark, déc. 2026).
//   - Femme, hauts : XS = 34 ... XXL = 44 (EU)
//   - Femme, pantalons : tailles EU 34 à 46
//   - Homme, hauts : XS à XXL (tour de poitrine)
//   - Homme, pantalons : tour de taille en pouces W28 à W40 (1 pouce = 2,54 cm) ;
//     Primark : W28-30 = XS, W30-32 = S, W33-35 = M, W36-39 = L, W40-42 = XL
// =============================================================================
QList<Essayage::Taille> Essayage::taillesHauts(const QString &genre)
{
    if (genre == "Homme")
        return {{"XS", "XS", 86, 72, 88}, {"S", "S", 92, 78, 94}, {"M", "M", 98, 84, 100},
                {"L", "L", 104, 90, 106}, {"XL", "XL", 110, 98, 112}, {"XXL", "XXL", 116, 106, 118}};
    return {{"XS", "XS", 82, 64, 90}, {"S", "S", 86, 68, 94}, {"M", "M", 90, 72, 98},
            {"L", "L", 96, 78, 104}, {"XL", "XL", 102, 84, 110}, {"XXL", "XXL", 108, 90, 116}};
}

QList<Essayage::Taille> Essayage::taillesPantalons(const QString &genre)
{
    if (genre == "Homme") {
        // tour de taille = pouces x 2,54 ; hanches estimées (silhouette moyenne)
        const QList<QPair<int, QString>> w = {{28, "XS"}, {29, "XS"}, {30, "S"}, {31, "S"}, {32, "S"}, {33, "M"},
                                              {34, "M"}, {36, "L"}, {38, "L"}, {40, "XL"}};
        QList<Taille> l;
        for (const auto &x : w) {
            const double t = x.first * 2.54;
            l.append({QString("W%1").arg(x.first), x.second, 0, t, t + 17});
        }
        return l;
    }
    return {{"34", "XS", 0, 64, 90}, {"36", "S", 0, 68, 94}, {"38", "M", 0, 72, 98}, {"40", "L", 0, 76, 102},
            {"42", "XL", 0, 80, 106}, {"44", "XXL", 0, 86, 112}, {"46", "XXL", 0, 92, 118}};
}

Essayage::Taille Essayage::taille(const QList<Taille> &liste, const QString &libelle)
{
    for (const Taille &t : liste)
        if (t.libelle == libelle)
            return t;
    return liste.isEmpty() ? Taille() : liste.value(liste.size() / 2);
}

QString Essayage::pantalonPourHaut(const QString &genre, const QString &lettre)
{
    for (const Taille &t : taillesPantalons(genre))
        if (t.lettre == lettre)
            return t.libelle;   // premier pantalon de cette lettre
    return taillesPantalons(genre).value(2).libelle;
}

bool Essayage::estPantalon(const Produit &p)
{
    const QString t = simple(p.categorie() + " " + p.nom());
    return contientUn(t, {"pantalon", "jean", "short", "bermuda", "chino", "jogging", "legging", "sarouel"});
}

Essayage::Morphologie Essayage::morphologie(const QString &genre, const QString &tailleHaut, const QString &tailleBas)
{
    Morphologie m;
    m.genre = genre == "Homme" ? "Homme" : "Femme";
    m.haut = taille(taillesHauts(m.genre), tailleHaut);
    m.bas = taille(taillesPantalons(m.genre), tailleBas);
    m.stature = m.genre == "Homme" ? 178 : 166;
    return m;
}

// =============================================================================
//  ZONE DU CORPS
// =============================================================================
Essayage::Zone Essayage::zoneDe(const Produit &p)
{
    const QString t = simple(p.categorie() + " " + p.nom());
    if (contientUn(t, {"short", "bermuda"}))
        return Zone::Short;
    if (contientUn(t, {"pantalon", "jean", "chino", "jogging", "legging", "sarouel"}))
        return Zone::Bas;
    if (contientUn(t, {"jupe"}))
        return Zone::Jupe;
    if (contientUn(t, {"kaftan", "caftan", "abaya", "jebba", "jalabiya", "djellaba", "gandoura", "kachabia",
                       "combinaison"}))
        return Zone::Longue;
    if (contientUn(t, {"robe", "tunique"}))
        return Zone::Robe;
    if (contientUn(t, {"veste", "manteau", "blazer", "gilet", "cardigan", "trench", "doudoune", "blouson", "parka"}))
        return Zone::Dessus;
    return Zone::Haut;
}

QString Essayage::nomZone(Zone z)
{
    switch (z) {
    case Zone::Haut: return "Haut";
    case Zone::Bas: return "Pantalon";
    case Zone::Short: return "Short";
    case Zone::Jupe: return "Jupe";
    case Zone::Robe: return "Robe";
    case Zone::Longue: return "Tenue longue";
    case Zone::Dessus: return "Veste";
    }
    return QString();
}

bool Essayage::convientA(const Produit &p, const QString &genreCorps)
{
    const QString g = p.genre();
    if (g == "Enfant")
        return false;
    return g.isEmpty() || g == "Mixte" || g == genreCorps;
}

Essayage::Taille Essayage::tailleDe(const Morphologie &m, const Piece &piece)
{
    return zoneBas(piece.zone) ? m.bas : m.haut;
}

int Essayage::piecesDeLaTaille(const Produit &p, const QString &couleurCode, const QString &lettre)
{
    const Produit::StockCouleur s = p.stockCouleur(couleurCode.isEmpty() ? p.couleurCode() : couleurCode);
    return s.composition.value(lettre, 0);
}

// =============================================================================
//  CONSIGNE POUR L'IA
// =============================================================================
QString Essayage::consigne(const Morphologie &m, const QList<Piece> &tenue, Vue vue)
{
    const QString personne = m.genre == "Homme" ? "male" : "female";
    const QString angle = vue == Vue::Face ? "front view, facing the camera"
                        : vue == Vue::TroisQuarts ? "three-quarter view, body turned about 35 degrees"
                                                  : "back view, seen from behind";
    QString t;
    t += "Professional e-commerce catalogue photograph of clothing. Photorealistic, natural skin and real fabric, "
         "sharp focus, soft even studio light, plain warm light-grey seamless studio background, "
         "no props, no text, no logo, no watermark, no graphic effects.\n";
    t += QString("Full-body %1 of a %2 fashion model standing naturally, arms relaxed along the body. ").arg(angle, personne);
    t += "Frame the picture from just below the chin down to the feet: the face must NOT be visible.\n";
    t += QString("Body proportions must match these real measurements: height %1 cm, chest %2 cm, waist %3 cm, "
                 "hips %4 cm (top size %5, trouser size %6). Realistic natural body, not idealised, not slimmed.\n")
             .arg(qRound(m.stature)).arg(qRound(m.poitrine())).arg(qRound(m.tourTaille())).arg(qRound(m.hanches()))
             .arg(m.haut.libelle, m.bas.libelle);
    if (tenue.isEmpty()) {
        t += "Clothing: a plain fitted white crew-neck t-shirt, straight white trousers and simple white sneakers.\n";
    } else {
        for (int i = 0; i < tenue.size(); ++i) {
            const Piece &pc = tenue[i];
            const QString taille = tailleDe(m, pc).libelle;
            t += QString("Reference image %1 is a garment (%2, %3, %4). Dress the model in exactly this garment: same "
                         "cut, length, neckline, sleeves, fabric texture, pattern and details, in the colour %5 (%6). "
                         "It is size %7: it fits this body the way size %7 would.\n")
                     .arg(i + 1)
                     .arg(nomZone(pc.zone).toLower(), pc.produit.categorie(), pc.produit.matiere(),
                          pc.couleurNom, pc.couleurCode, taille);
        }
        t += "Every part of the body that these garments do not cover wears plain white basics: a fitted white "
             "crew-neck t-shirt on top and straight white trousers below, with simple white sneakers. "
             "The model is always modestly and fully clothed. Do not add any other garment or accessory.\n";
    }
    t += "Output a single vertical 3:4 photograph.";
    return t;
}

QString Essayage::cle(const Morphologie &m, const QList<Piece> &tenue, Vue vue)
{
    const Service s = service();
    QStringList parties = {m.genre, m.haut.libelle, m.bas.libelle, QString::number(int(vue)),
                           s == Service::Gemini ? modele() : s == Service::TryOn ? QString("tryon")
                                                 : QString("gratuit%1").arg(decalageMannequin(m, vue))};
    for (const Piece &pc : tenue) {
        const QString photo = pc.produit.image();
        const QFileInfo f(photo);
        parties << QString("%1|%2|%3|%4").arg(pc.produit.id()).arg(pc.couleurCode.toUpper(), photo,
                                                                    f.exists() ? f.lastModified().toString(Qt::ISODate)
                                                                               : QString());
    }
    parties.sort();   // l'ordre des pièces ne change pas la photo
    return QCryptographicHash::hash(parties.join(';').toUtf8(), QCryptographicHash::Sha1).toHex().left(20);
}

QString Essayage::dossierCache()
{
    const QString d = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/essayage";
    QDir().mkpath(d);
    return d;
}

QString Essayage::dossierValidees()
{
    const QString d = QCoreApplication::applicationDirPath() + "/images_marketing";
    QDir().mkpath(d);
    return d;
}

QImage Essayage::lireCache(const QString &cle)
{
    return QImage(dossierCache() + "/" + cle + ".png");
}

void Essayage::ecrireCache(const QString &cle, const QImage &image)
{
    image.save(dossierCache() + "/" + cle + ".png");
}

QString Essayage::enregistrerValidee(const QString &cle, const QImage &image, const QString &nom)
{
    QString propre = nom;
    propre.replace(QRegularExpression("[^A-Za-z0-9_-]+"), "_");
    const QString chemin = dossierValidees() + "/" + propre + "_" + cle.left(8) + ".png";
    if (!image.save(chemin))
        return QString();
    QFile marque(dossierCache() + "/" + cle + ".valide");
    marque.open(QIODevice::WriteOnly);
    marque.write(chemin.toUtf8());
    return chemin;
}

bool Essayage::estValidee(const QString &cle)
{
    return QFile::exists(dossierCache() + "/" + cle + ".valide");
}

Essayage::Service Essayage::service()
{
    // nouvelle clé de réglage (v32) : tout le monde passe au service gratuit par défaut
    const QString s = reglages().value("serviceIa", "gratuit").toString();
    return s == "gemini" ? Service::Gemini : s == "tryon" ? Service::TryOn : Service::Gratuit;
}
void Essayage::setService(Service s)
{
    reglages().setValue("serviceIa", s == Service::Gemini ? "gemini" : s == Service::TryOn ? "tryon" : "gratuit");
}
bool Essayage::pret() { return service() == Service::Gratuit || !cleApi().isEmpty(); }
QString Essayage::cleApi() { return cleApi(service()); }
namespace fichier_produit_essayage_cpp {
QString nomCle(Essayage::Service s)
{
    return s == Essayage::Service::Gemini ? "cleApi" : s == Essayage::Service::TryOn ? "cleTryOn" : "jetonHf";
}
} // namespace
QString Essayage::cleApi(Service s) { return reglages().value(nomCle(s)).toString().trimmed(); }
void Essayage::setCleApi(Service s, const QString &cle) { reglages().setValue(nomCle(s), cle.trimmed()); }
QString Essayage::modele() { return reglages().value("modele", "gemini-3.1-flash-image").toString(); }
void Essayage::setModele(const QString &modele) { reglages().setValue("modele", modele.trimmed()); }

QString Essayage::descriptionCorps(const Morphologie &m, Vue vue)
{
    const QString angle = vue == Vue::Face ? "front view, facing the camera"
                        : vue == Vue::TroisQuarts ? "three-quarter view, body turned slightly to the side"
                                                  : "back view, seen from behind";
    return QString("full-body photo of an adult %1 model, %2, standing straight, arms relaxed along the body, "
                   "realistic natural body: height %3 cm, chest %4 cm, waist %5 cm, hips %6 cm, "
                   "wearing a plain fitted white crew-neck t-shirt, straight white trousers and white sneakers")
        .arg(m.genre == "Homme" ? "male" : "female", angle)
        .arg(qRound(m.stature)).arg(qRound(m.poitrine())).arg(qRound(m.tourTaille())).arg(qRound(m.hanches()));
}

// ---------- Mannequin (service gratuit) ----------
namespace fichier_produit_essayage_cpp {
QString idCorps(const Essayage::Morphologie &m, Essayage::Vue vue)
{
    return QString("%1_%2_%3_%4").arg(m.genre, m.haut.libelle, m.bas.libelle).arg(int(vue));
}
} // namespace

int Essayage::decalageMannequin(const Morphologie &m, Vue vue)
{
    return reglages().value("mannequin/" + idCorps(m, vue), 0).toInt();
}

void Essayage::changerMannequin(const Morphologie &m, Vue vue)
{
    reglages().setValue("mannequin/" + idCorps(m, vue), decalageMannequin(m, vue) + 1);
}

QString Essayage::cleMannequin(const Morphologie &m, Vue vue)
{
    return QString("mannequin_%1_%2").arg(QString(QCryptographicHash::hash(idCorps(m, vue).toUtf8(),
                                                                          QCryptographicHash::Sha1).toHex().left(12)))
        .arg(decalageMannequin(m, vue));
}

QString Essayage::consigneMannequin(const Morphologie &m, Vue vue)
{
    // le visage est gardé ici (les IA d'essayage s'en servent pour placer le corps) : il est retiré à la fin
    return "Professional e-commerce catalogue photograph, photorealistic, " + descriptionCorps(m, vue)
           + ". The whole body is visible from head to feet, centred, with some space above the head and below "
             "the feet. Plain warm light-grey seamless studio background, soft even studio light, sharp focus, "
             "natural skin, real fabric, no props, no text, no logo, no watermark.";
}

int Essayage::graine(const Morphologie &m, Vue vue)
{
    const QByteArray h = QCryptographicHash::hash(QString("%1|%2|%3|%4").arg(m.genre, m.haut.libelle, m.bas.libelle)
                                                      .arg(int(vue)).toUtf8(), QCryptographicHash::Md5);
    quint32 v = 0;
    for (int i = 0; i < 4; ++i)
        v = (v << 8) | quint8(h[i]);
    v ^= quint32(decalageMannequin(m, vue)) * 2654435761u;   // « Refaire » sur le corps seul : autre mannequin
    return int(v % 2000000000u);
}

QImage Essayage::sansVisage(const QImage &photo)
{
    if (photo.isNull())
        return photo;
    int bas = -1;
#ifdef AVEC_VISAGE
    MoteurVisage &moteur = MoteurVisage::instance();
    QRectF cadre;
    int n = 0;
    // le détecteur YuNet veut des dimensions multiples de 32 : photo réduite à 640 px de large sur un fond gris
    const double e = 640.0 / photo.width();
    const int h = qRound(photo.height() * e);
    QImage entree(640, (h + 31) / 32 * 32, QImage::Format_RGB888);
    entree.fill(QColor(200, 200, 200));
    {
        QPainter p(&entree);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(QRectF(0, 0, 640, h), photo);
    }
    if (moteur.pret() && moteur.analyser(entree, &n, &cadre, nullptr) && cadre.top() < h * 0.45)
        bas = qRound((cadre.bottom() + cadre.height() * 0.12) / e);   // juste sous le menton
#endif
    if (bas < 0)
        bas = qRound(photo.height() * 0.18);   // pas de visage trouvé (vue de dos...) : on retire le haut de la photo
    bas = qBound(0, bas, photo.height() / 3);
    return photo.copy(0, bas, photo.width(), photo.height() - bas);
}

// =============================================================================
//  APPEL DE L'IA : Gemini API, generateContent (texte + photos des articles -> une image)
// =============================================================================
GenerateurEssayage::GenerateurEssayage(QObject *parent) : QObject(parent)
{
    m_reseau = new QNetworkAccessManager(this);
    m_gradio = new ClientGradio(m_reseau, this);
}

bool GenerateurEssayage::enCours() const { return !m_reponse.isNull() || m_gradio->enCours(); }

void GenerateurEssayage::annuler()
{
    m_gradio->annuler();
    if (m_reponse) {
        QNetworkReply *r = m_reponse;
        m_reponse = nullptr;
        r->disconnect(this);
        r->abort();
        r->deleteLater();
    }
}

namespace fichier_produit_essayage_cpp {
QByteArray enJpeg(const QImage &img, int maxi)
{
    QImage petite = img.width() > maxi || img.height() > maxi
                        ? img.scaled(maxi, maxi, Qt::KeepAspectRatio, Qt::SmoothTransformation) : img;
    if (petite.hasAlphaChannel()) {   // fond blanc sous la transparence
        QImage fond(petite.size(), QImage::Format_RGB32);
        fond.fill(Qt::white);
        QPainter p(&fond);
        p.drawImage(0, 0, petite);
        p.end();
        petite = fond;
    }
    QByteArray jpeg;
    QBuffer tampon(&jpeg);
    tampon.open(QIODevice::WriteOnly);
    petite.save(&tampon, "JPEG", 90);
    return jpeg;
}
} // namespace

void GenerateurEssayage::generer(const QString &cle, const QString &consigne, const QList<QImage> &references,
                                 const QList<Essayage::Zone> &zones, const Essayage::Morphologie &corps,
                                 Essayage::Vue vue, const QStringList &clesEtapes, bool refaire)
{
    annuler();   // la dernière demande gagne
    ++m_tour;
    if (Essayage::service() == Essayage::Service::Gratuit) {
        genererGratuit(cle, references, zones, corps, vue, clesEtapes, refaire);
        return;
    }
    if (Essayage::cleApi().isEmpty()) {
        emit echec(cle, "Aucune clé API : cliquez sur « Clé API » pour l'ajouter.");
        return;
    }
    if (Essayage::service() == Essayage::Service::Gemini) {
        genererGemini(cle, consigne, references);
        return;
    }
    // Try-On Diffusion : on repart de la plus longue étape déjà en cache
    int etape = 0;
    QImage precedente;
    const int derniere = refaire ? clesEtapes.size() - 2 : clesEtapes.size() - 1;   // « Refaire » : dernière étape refaite
    for (int i = derniere; i >= 0; --i) {
        const QImage img = Essayage::lireCache(clesEtapes[i] + "_brut");
        if (!img.isNull()) {
            precedente = img;
            etape = i + 1;
            break;
        }
    }
    if (etape > 0 && etape >= references.size() && !references.isEmpty()) {
        emit termine(cle, Essayage::sansVisage(precedente));
        return;
    }
    etapeTryOn(cle, references, clesEtapes, etape, precedente, Essayage::descriptionCorps(corps, vue),
               Essayage::graine(corps, vue));
}

// =============================================================================
//  SERVICE GRATUIT : IA open source sur Hugging Face (voir clientgradio.h)
//   1) le mannequin (FLUX.1 schnell), gardé en cache pour ce corps et cette vue ;
//   2) un article après l'autre (bas -> robe -> haut -> veste), chacun posé sur la photo précédente ;
//      pour chaque article, plusieurs IA sont essayées dans l'ordre (la première qui répond gagne).
// =============================================================================
namespace fichier_produit_essayage_cpp {

const char *const HOTE_FLUX = "https://black-forest-labs-flux-1-schnell.hf.space";
const char *const HOTE_FASHN = "https://fashn-ai-fashn-vton-1-5.hf.space";
const char *const HOTE_IDM = "https://yisol-idm-vton.hf.space";
const char *const HOTE_OOTD = "https://levihsu-ootdiffusion.hf.space";

// Pour les tests sans Internet : DARSAN3A_IA_TEST=http://127.0.0.1:8765 remplace les 4 serveurs
// par un faux serveur local (http://127.0.0.1:8765/flux, /fashn, /idm, /ootd)
QString hote(const char *vrai)
{
    const QString test = qEnvironmentVariable("DARSAN3A_IA_TEST");
    if (test.isEmpty())
        return QString::fromLatin1(vrai);
    const QString h = QString::fromLatin1(vrai);
    return test + (h.contains("flux") ? "/flux" : h.contains("fashn") ? "/fashn" : h.contains("idm") ? "/idm" : "/ootd");
}

struct IaEssayage {
    QString nom, hote, fonction;
    QJsonArray donnees;   // {"__image": 0} = mannequin, {"__image": 1} = article
};

// IA à essayer pour cet article, la meilleure d'abord
QList<IaEssayage> iasPour(Essayage::Zone z, int graine)
{
    const QJsonObject mannequin = ClientGradio::image(0), article = ClientGradio::image(1);
    const bool robe = z == Essayage::Zone::Robe || z == Essayage::Zone::Longue;
    const bool bas = Essayage::zoneBas(z);
    const QString fashn = robe ? "one-pieces" : bas ? "bottoms" : "tops";
    const QString ootd = robe ? "Dress" : bas ? "Lower-body" : "Upper-body";
    QList<IaEssayage> l;
    // FASHN VTON 1.5 : hauts, bas et robes, photo d'article à plat ou portée
    l << IaEssayage{"FASHN VTON", hote(HOTE_FASHN), "try_on",
                    QJsonArray{mannequin, article, fashn, "flat-lay", 30, 1.5, graine, true}};
    // IDM-VTON : hauts seulement (masque automatique)
    if (!robe && !bas)
        l << IaEssayage{"IDM-VTON", hote(HOTE_IDM), "tryon",
                        QJsonArray{QJsonObject{{"background", mannequin}, {"layers", QJsonArray()},
                                               {"composite", QJsonValue()}},
                                   article, "garment", true, false, 30, graine}};
    // OOTDiffusion (corps entier) : hauts, bas et robes
    l << IaEssayage{"OOTDiffusion", hote(HOTE_OOTD), "process_dc",
                    QJsonArray{mannequin, article, ootd, 1, 20, 2, graine}};
    return l;
}

QString messageGratuit(const QStringList &erreurs, bool jeton)
{
    const bool quota = erreurs.join(' ').contains("quota");
    QString m = quota ? QString("Quota gratuit de Hugging Face atteint pour aujourd'hui. ")
                      : QString("Les IA gratuites n'ont pas pu faire la photo pour le moment. ");
    if (!jeton)
        m += "Ajoutez votre jeton Hugging Face gratuit (bouton « Réglages IA ») : il donne beaucoup plus de photos par jour. ";
    else if (quota)
        m += "Il revient 24 h après la première photo de la journée. ";
    else
        m += "Réessayez dans quelques minutes (« Refaire »). ";
    if (!erreurs.isEmpty())
        m += "(" + erreurs.join(" ; ") + ")";
    return m;
}

} // namespace

void GenerateurEssayage::genererGratuit(const QString &cle, const QList<QImage> &references,
                                        const QList<Essayage::Zone> &zones, const Essayage::Morphologie &corps,
                                        Essayage::Vue vue, const QStringList &clesEtapes, bool refaire)
{
    m_gradio->setJeton(Essayage::cleApi(Essayage::Service::Gratuit));
    const int graine = refaire ? int(QRandomGenerator::global()->bounded(2000000000)) : Essayage::graine(corps, vue);

    // reprise : la plus longue étape déjà en cache (« Refaire » : la dernière est refaite)
    const int derniere = refaire ? clesEtapes.size() - 2 : clesEtapes.size() - 1;
    for (int i = qMin(derniere, int(references.size()) - 1); i >= 0; --i) {
        const QImage img = Essayage::lireCache(clesEtapes[i] + "_brut");
        if (img.isNull())
            continue;
        if (i + 1 >= references.size()) {
            emit termine(cle, Essayage::sansVisage(img));
            return;
        }
        etapeGratuite(cle, references, zones, corps, vue, clesEtapes, i + 1, img, 0, graine, {});
        return;
    }

    // le mannequin, créé une seule fois pour ce corps et cette vue
    const QString cleM = Essayage::cleMannequin(corps, vue);
    const QImage mannequin = Essayage::lireCache(cleM);
    if (!mannequin.isNull()) {
        if (references.isEmpty())
            emit termine(cle, Essayage::sansVisage(mannequin));
        else
            etapeGratuite(cle, references, zones, corps, vue, clesEtapes, 0, mannequin, 0, graine, {});
        return;
    }
    emit avancement(cle, "Création du mannequin…");
    const int tour = m_tour;
    const QJsonArray donnees{Essayage::consigneMannequin(corps, vue), Essayage::graine(corps, vue), false, 768, 1024, 4};
    m_gradio->appeler(hote(HOTE_FLUX), "infer", donnees, {}, [=](const QImage &img, const QString &erreur) {
        if (tour != m_tour)
            return;
        if (img.isNull()) {
            if (!Essayage::cleApi(Essayage::Service::TryOn).isEmpty()) {   // secours : Try-On Diffusion crée le corps
                emit avancement(cle, "IA gratuite indisponible : Try-On Diffusion prend le relais…");
                etapeTryOn(cle, references, clesEtapes, 0, QImage(), Essayage::descriptionCorps(corps, vue),
                           Essayage::graine(corps, vue));
                return;
            }
            emit echec(cle, messageGratuit({"mannequin : " + erreur},
                                           !Essayage::cleApi(Essayage::Service::Gratuit).isEmpty()));
            return;
        }
        Essayage::ecrireCache(cleM, img);
        if (references.isEmpty())
            emit termine(cle, Essayage::sansVisage(img));
        else
            etapeGratuite(cle, references, zones, corps, vue, clesEtapes, 0, img, 0, graine, {});
    });
}

void GenerateurEssayage::etapeGratuite(const QString &cle, const QList<QImage> &references,
                                       const QList<Essayage::Zone> &zones, const Essayage::Morphologie &corps,
                                       Essayage::Vue vue, const QStringList &clesEtapes, int etape,
                                       const QImage &precedente, int essai, int graine, const QStringList &erreurs)
{
    const Essayage::Zone zone = zones.value(etape, Essayage::Zone::Haut);
    const QList<IaEssayage> ias = iasPour(zone, graine);
    if (essai >= ias.size()) {   // toutes les IA gratuites ont échoué pour cet article
        if (!Essayage::cleApi(Essayage::Service::TryOn).isEmpty()) {
            emit avancement(cle, "IA gratuites saturées : Try-On Diffusion prend le relais…");
            etapeTryOn(cle, references, clesEtapes, etape, precedente, Essayage::descriptionCorps(corps, vue),
                       Essayage::graine(corps, vue));
            return;
        }
        emit echec(cle, messageGratuit(erreurs, !Essayage::cleApi(Essayage::Service::Gratuit).isEmpty()));
        return;
    }
    const IaEssayage &ia = ias[essai];
    QString texte = references.size() > 1 ? QString("Habillage : article %1 sur %2").arg(etape + 1).arg(references.size())
                                          : QString("Habillage en cours");
    texte += essai > 0 ? QString(" (IA de secours : %1)…").arg(ia.nom) : QString("…");
    emit avancement(cle, texte);
    const int tour = m_tour;
    m_gradio->appeler(ia.hote, ia.fonction, ia.donnees, {precedente, references[etape]},
                      [=](const QImage &img, const QString &erreur) {
        if (tour != m_tour)
            return;
        if (img.isNull()) {   // IA suivante pour le même article
            etapeGratuite(cle, references, zones, corps, vue, clesEtapes, etape, precedente, essai + 1, graine,
                          erreurs + QStringList{ias[essai].nom + " : " + erreur});
            return;
        }
        if (etape < clesEtapes.size())
            Essayage::ecrireCache(clesEtapes[etape] + "_brut", img);
        if (etape + 1 < references.size()) {
            emit progression(cle, etape + 1, references.size());
            etapeGratuite(cle, references, zones, corps, vue, clesEtapes, etape + 1, img, 0, graine, {});
            return;
        }
        emit termine(cle, Essayage::sansVisage(img));
    });
}

void GenerateurEssayage::etapeTryOn(const QString &cle, const QList<QImage> &references, const QStringList &clesEtapes,
                                    int etape, const QImage &precedente, const QString &corps, int graine)
{
    auto *envoi = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    auto texte = [envoi](const QString &nom, const QString &valeur) {
        QHttpPart part;
        part.setHeader(QNetworkRequest::ContentDispositionHeader, QString("form-data; name=\"%1\"").arg(nom));
        part.setBody(valeur.toUtf8());
        envoi->append(part);
    };
    auto image = [envoi](const QString &nom, const QImage &img) {
        QHttpPart part;
        part.setHeader(QNetworkRequest::ContentTypeHeader, "image/jpeg");
        part.setHeader(QNetworkRequest::ContentDispositionHeader,
                       QString("form-data; name=\"%1\"; filename=\"%1.jpg\"").arg(nom));
        part.setBody(enJpeg(img, 1024));
        envoi->append(part);
    };
    if (precedente.isNull()) {   // premier passage : le mannequin est créé (toujours le même pour ce corps)
        texte("avatar_prompt", corps);
        texte("avatar_sex", corps.contains("male model") && !corps.contains("female") ? "male" : "female");
        texte("seed", QString::number(graine));
    } else {                     // passages suivants : l'article est posé sur la photo précédente
        image("avatar_image", precedente);
        texte("seed", QString::number(graine));
    }
    if (etape < references.size())
        image("clothing_image", references[etape]);
    else
        texte("clothing_prompt", "plain fitted white crew-neck t-shirt and straight white trousers");
    texte("background_prompt", "plain light grey seamless photo studio background, soft even light");

    QNetworkRequest req(QUrl("https://try-on-diffusion.p.rapidapi.com/try-on-file"));
    req.setRawHeader("x-rapidapi-host", "try-on-diffusion.p.rapidapi.com");
    req.setRawHeader("x-rapidapi-key", Essayage::cleApi(Essayage::Service::TryOn).toUtf8());
    req.setTransferTimeout(120000);
    QNetworkReply *r = m_reseau->post(req, envoi);
    envoi->setParent(r);
    m_reponse = r;
    const int tour = m_tour;

    connect(r, &QNetworkReply::finished, this, [=]() {
        r->deleteLater();
        if (m_reponse != r || tour != m_tour)   // annulée entre-temps
            return;
        m_reponse = nullptr;
        const QByteArray donnees = r->readAll();
        const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QImage img = code == 200 ? QImage::fromData(donnees) : QImage();
        if (img.isNull()) {
            const QJsonObject json = QJsonDocument::fromJson(donnees).object();
            QString detail = json.value("message").toString();
            if (detail.isEmpty()) detail = json.value("detail").toVariant().toString();
            if (detail.isEmpty()) detail = r->errorString();
            QString message;
            if (code == 401 || code == 403)
                message = "Clé RapidAPI refusée : vérifiez la clé et l'abonnement (plan gratuit) à Try-On Diffusion. ";
            else if (code == 429)
                message = "Quota gratuit atteint pour ce mois (ou trop de demandes d'un coup). Les photos déjà faites restent visibles. ";
            else if (code == 400)
                message = "La photo de l'article a été refusée par l'IA (photo floue, trop petite ou jugée inappropriée). ";
            else
                message = "L'IA n'a pas renvoyé de photo. ";
            emit echec(cle, message + "(" + detail + ")");
            return;
        }
        if (etape < clesEtapes.size())
            Essayage::ecrireCache(clesEtapes[etape] + "_brut", img);
        if (etape + 1 < references.size()) {   // article suivant
            emit progression(cle, etape + 1, references.size());
            etapeTryOn(cle, references, clesEtapes, etape + 1, img, corps, graine);
            return;
        }
        emit termine(cle, Essayage::sansVisage(img));
    });
}

void GenerateurEssayage::genererGemini(const QString &cle, const QString &consigne, const QList<QImage> &references)
{
    const QString api = Essayage::cleApi();

    // Texte + une image par article (JPEG réduit : moins de données envoyées)
    QJsonArray parts;
    parts.append(QJsonObject{{"text", consigne}});
    for (const QImage &img : references) {
        const QByteArray jpeg = enJpeg(img, 1024);
        parts.append(QJsonObject{{"inline_data", QJsonObject{{"mime_type", "image/jpeg"},
                                                             {"data", QString::fromLatin1(jpeg.toBase64())}}}});
    }
    const QJsonObject corps{
        {"contents", QJsonArray{QJsonObject{{"role", "user"}, {"parts", parts}}}},
        {"generationConfig", QJsonObject{{"responseModalities", QJsonArray{"IMAGE"}},
                                         {"imageConfig", QJsonObject{{"aspectRatio", "3:4"}, {"imageSize", "1K"}}}}}};

    QNetworkRequest req(QUrl(QString("https://generativelanguage.googleapis.com/v1beta/models/%1:generateContent")
                                 .arg(Essayage::modele())));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("x-goog-api-key", api.toUtf8());
    req.setTransferTimeout(120000);
    QNetworkReply *r = m_reseau->post(req, QJsonDocument(corps).toJson(QJsonDocument::Compact));
    m_reponse = r;

    connect(r, &QNetworkReply::finished, this, [this, r, cle]() {
        r->deleteLater();
        if (m_reponse != r)   // annulée entre-temps
            return;
        m_reponse = nullptr;
        const QByteArray donnees = r->readAll();
        const QJsonObject json = QJsonDocument::fromJson(donnees).object();
        if (r->error() != QNetworkReply::NoError) {
            QString message = json.value("error").toObject().value("message").toString();
            if (message.isEmpty())
                message = r->errorString();
            const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (code == 400 || code == 401 || code == 403)
                message = "Clé API refusée ou modèle indisponible : " + message;
            emit echec(cle, message);
            return;
        }
        // l'image est dans candidates[0].content.parts[i].inlineData.data (base64)
        const QJsonArray candidats = json.value("candidates").toArray();
        for (const QJsonValue &c : candidats) {
            for (const QJsonValue &p : c.toObject().value("content").toObject().value("parts").toArray()) {
                QJsonObject inl = p.toObject().value("inlineData").toObject();
                if (inl.isEmpty())
                    inl = p.toObject().value("inline_data").toObject();
                if (p.toObject().value("thought").toBool() || inl.isEmpty())
                    continue;
                const QImage img = QImage::fromData(QByteArray::fromBase64(inl.value("data").toString().toLatin1()));
                if (!img.isNull()) {
                    emit termine(cle, img);
                    return;
                }
            }
        }
        const QString raison = candidats.isEmpty()
                                   ? json.value("promptFeedback").toObject().value("blockReason").toString()
                                   : candidats.first().toObject().value("finishReason").toString();
        emit echec(cle, "L'IA n'a pas renvoyé de photo" + (raison.isEmpty() ? QString(".") : " (" + raison + ").")
                            + " Cliquez sur « Refaire ».");
    });
}


// =============================================================================
//  produit/essayageinterface.cpp
// =============================================================================
// =============================================================================
//  MODULE PRODUIT - ESSAYAGE VIRTUEL (partie GRAPHIQUE) : voir essayageinterface.h
//  Aucune requête SQL ici : les articles sont lus par la classe Produit, le calcul est dans Essayage.
// =============================================================================
// (#include "essayageinterface.h" : dans ce fichier)
// (#include "produitinterface.h" : dans ce fichier)

#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QUrl>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QtMath>

#include <memory>

using namespace ProduitInterface;

namespace EssayageUi {

namespace {

// Feuille de style de la fenêtre : sobre, couleurs de l'application, aucun effet décoratif
const char *const STYLE_ESSAYAGE = R"(
QFrame#barreActions { background:white; border:none; border-bottom:1px solid #DCEBED; }
QLabel#etape { color:#0B4F55; font-size:13px; font-weight:bold; }
QLabel#etapeSuite { color:#7A9A9E; font-size:13px; }
QPushButton#segment { background:white; color:#2F5F64; border:1px solid #CFE2E4; border-radius:0;
    font-size:13px; font-weight:bold; min-height:38px; padding:0 14px; }
QPushButton#segment:hover { background:#F3F9F9; }
QPushButton#segment:checked { background:#0B4F55; color:white; border-color:#0B4F55; }
QPushButton#segment:pressed { background:#0A464C; }
QPushButton#segment[premier="true"] { border-top-left-radius:10px; border-bottom-left-radius:10px; }
QPushButton#segment[dernier="true"] { border-top-right-radius:10px; border-bottom-right-radius:10px; }
QPushButton#choixTaille { background:white; color:#0B4F55; border:1px solid #CFE2E4; border-radius:10px;
    font-size:13px; font-weight:bold; min-width:50px; min-height:38px; padding:0 6px; }
QPushButton#choixTaille:hover { border-color:#8FC7C8; }
QPushButton#choixTaille:pressed { background:#EEF6F6; }
QPushButton#choixTaille:checked { background:#0B4F55; color:white; border-color:#0B4F55; }
QFrame#mesure { background:#F6FAFA; border:1px solid #E1EEEF; border-radius:12px; }
QLabel#mesureValeur { color:#0B4F55; font-size:20px; font-weight:bold; }
QLabel#mesureNom { color:#6D8A8E; font-size:11px; font-weight:bold; }
QLabel#guideTitre { color:#6D8A8E; font-size:11px; font-weight:bold; }
QLabel#guideCase { color:#2F5F64; font-size:12px; padding:5px 8px; }
QLabel#guideCase[choisie="true"] { background:#E6F2F2; color:#0B4F55; font-weight:bold; border-radius:6px; }
QPushButton#ligneCollection { background:white; border:1px solid #E1EEEF; border-radius:12px; text-align:left; }
QPushButton#ligneCollection:hover { border-color:#8FC7C8; }
QPushButton#ligneCollection:pressed { background:#F3F9F9; }
QPushButton#ligneCollection[porte="true"] { background:#EEF6F6; border:1px solid #0B6A70; }
QPushButton#filtre { background:transparent; color:#5F8589; border:none; border-bottom:2px solid transparent;
    font-size:12px; font-weight:bold; padding:4px 6px; }
QPushButton#filtre:checked { color:#0B4F55; border-bottom:2px solid #0B4F55; }
QFrame#pieceTenue { background:white; border:1px solid #E1EEEF; border-radius:12px; }
QFrame#pieceTenue[choisie="true"] { border:1px solid #0B6A70; }
QPushButton#pastille { border:2px solid white; border-radius:11px; min-width:22px; max-width:22px;
    min-height:22px; max-height:22px; }
QPushButton#pastille:checked { border:2px solid #0B4F55; }
QPushButton#lien { background:transparent; border:none; color:#5F8589; font-size:12px; font-weight:bold; padding:0; }
QPushButton#lien:hover { color:#C0392B; }
QLabel#discret { color:#6D8A8E; font-size:12px; }
QLabel#dispoOk { color:#1E7B4F; font-size:12px; }
QLabel#dispoNon { color:#C0392B; font-size:12px; }
QLabel#etat { color:#5F8589; font-size:12px; }
QLabel#etatValide { color:#1E7B4F; font-size:12px; font-weight:bold; }
QLabel#note { color:#5F8589; font-size:12px; background:#F6FAFA; border:1px solid #E1EEEF; border-radius:12px; padding:10px; }
)";

// La feuille est posée sur l'élément lui-même : elle passe avant « QFrame#carte QLabel » de STYLE_FORMULAIRE
void styler(QWidget *racine)
{
    static const QStringList noms = {"barreActions", "etape", "etapeSuite", "segment", "choixTaille", "mesure",
                                     "mesureValeur", "mesureNom", "guideTitre", "guideCase", "ligneCollection",
                                     "filtre", "pieceTenue", "pastille", "lien", "discret", "dispoOk", "dispoNon",
                                     "etat", "etatValide", "note"};
    QList<QWidget *> tous = racine->findChildren<QWidget *>();
    tous << racine;
    for (QWidget *w : tous)
        if (noms.contains(w->objectName()) && !w->property("style").toBool()) {
            w->setStyleSheet(QString(STYLE_ESSAYAGE) + w->styleSheet());
            w->setProperty("style", true);
        }
}

void repolir(QWidget *w)
{
    w->style()->unpolish(w);
    w->style()->polish(w);
}

// Contrôle segmenté (Femme | Homme, Face | Trois-quarts | Dos)
QButtonGroup *segments(const QStringList &textes, QHBoxLayout *ligne, QObject *parent)
{
    auto *groupe = new QButtonGroup(parent);
    ligne->setSpacing(0);
    for (int i = 0; i < textes.size(); ++i) {
        auto *b = new QPushButton(textes[i]);
        b->setObjectName("segment");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setProperty("premier", i == 0);
        b->setProperty("dernier", i == textes.size() - 1);
        groupe->addButton(b, i);
        ligne->addWidget(b);
    }
    groupe->button(0)->setChecked(true);
    return groupe;
}

QPixmap miniature(const QImage &img, int l, int h)
{
    const qreal r = qApp->devicePixelRatio();
    QPixmap pm(qRound(l * r), qRound(h * r));
    pm.setDevicePixelRatio(r);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath f;
    f.addRoundedRect(QRectF(0, 0, l, h), 9, 9);
    p.setClipPath(f);
    p.fillRect(QRectF(0, 0, l, h), QColor("#F1F5F5"));
    if (!img.isNull()) {
        const QSizeF t = QSizeF(img.size()).scaled(QSizeF(l, h), Qt::KeepAspectRatioByExpanding);
        p.drawImage(QRectF((l - t.width()) / 2, (h - t.height()) / 2, t.width(), t.height()), img, QRectF(img.rect()));
    }
    return pm;
}

int coucheDe(Essayage::Zone z)
{
    if (Essayage::zoneBas(z)) return 0;                                         // bas
    if (z == Essayage::Zone::Robe || z == Essayage::Zone::Longue) return 2;    // robe (haut + bas)
    if (z == Essayage::Zone::Dessus) return 3;                                 // veste
    return 1;                                                                  // haut
}

// Fenêtre « Réglages IA » : service d'IA (gratuit Hugging Face, Try-On Diffusion ou Gemini) et sa clé
void reglerIa(QWidget *parent)
{
    QDialog f(parent);
    QFrame *page = DevisUi::fenetreDocument(f, "Réglages de l'IA d'essayage", 660, 500, parent);
    auto *col = new QVBoxLayout(page);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(0);
    col->addWidget(creerEntete("Réglages IA", "Service qui génère les photos d'essayage", QString()));
    auto *corps = new QWidget;
    corps->setObjectName("contenuForm");
    auto *c = new QVBoxLayout(corps);
    c->setContentsMargins(28, 20, 28, 20);
    c->setSpacing(14);
    auto *service = new QComboBox;
    service->addItem("Gratuit : IA open source sur Hugging Face (recommandé)", int(Essayage::Service::Gratuit));
    service->addItem("Try-On Diffusion (RapidAPI, environ 100 photos gratuites par mois)", int(Essayage::Service::TryOn));
    service->addItem("Google Gemini (payant, environ 0,07 $ la photo)", int(Essayage::Service::Gemini));
    service->setCurrentIndex(service->findData(int(Essayage::service())));
    auto *cle = new QLineEdit;
    cle->setEchoMode(QLineEdit::Password);
    auto *modele = new QComboBox;
    modele->addItems({"gemini-3.1-flash-image", "gemini-3.1-flash-lite-image", "gemini-3-pro-image"});
    modele->setEditable(true);
    modele->setCurrentText(Essayage::modele());
    auto *champCle = creerChamp("Clé API", cle);
    auto *champModele = creerChamp("Modèle Gemini", modele);
    auto *aide = new QLabel;
    aide->setObjectName("texte");
    aide->setWordWrap(true);
    aide->setTextFormat(Qt::RichText);
    c->addWidget(creerChamp("Service", service));
    c->addWidget(champCle);
    c->addWidget(champModele);
    c->addWidget(aide);
    c->addStretch();
    col->addWidget(corps, 1);
    auto *annuler = creerBouton("Annuler", "annulerBas");
    auto *ouvrirSite = creerBouton("Obtenir une clé", "annulerBas");
    auto *ok = creerBouton("Enregistrer", "enregistrerBas");
    col->addWidget(creerBarreBas(QString(), new QLabel, {annuler, ouvrirSite, ok}));

    // les clés sont gardées séparément : changer de service ne perd pas les autres
    const Essayage::Service services[3] = {Essayage::Service::Gratuit, Essayage::Service::TryOn,
                                           Essayage::Service::Gemini};
    QString cles[3];
    for (int i = 0; i < 3; ++i)
        cles[i] = Essayage::cleApi(services[i]);
    int actuel = -1;
    auto nommerCle = [&](const QString &texte) {   // libellé du champ selon le service
        if (QLabel *l = champCle->findChild<QLabel *>())
            l->setText(texte);
    };
    auto montrer = [&](int i) {
        if (actuel >= 0)
            cles[actuel] = cle->text();
        actuel = i;
        cle->setText(cles[i]);
        champModele->setVisible(i == 2);
        if (i == 0) {
            nommerCle("Jeton Hugging Face (gratuit)");
            cle->setPlaceholderText("Collez votre jeton (hf_…), facultatif mais conseillé");
            aide->setText("Aucun paiement, aucune carte bancaire. L'application utilise des IA d'essayage open source "
                          "(FASHN VTON 1.5, IDM-VTON, OOTDiffusion) hébergées gratuitement par Hugging Face. Si l'une "
                          "est saturée, la suivante prend le relais.<br><br>"
                          "Sans jeton : quelques photos par jour seulement. Avec un compte gratuit : environ "
                          "<b>10 à 15 photos par jour</b>.<br>"
                          "1. Créez un compte gratuit sur <b>huggingface.co</b> et confirmez votre e-mail.<br>"
                          "2. Bouton « Obtenir une clé » : <b>Create new token</b>, type <b>Read</b>.<br>"
                          "3. Copiez le jeton (hf_…) et collez-le ici. Il reste sur ce PC, jamais dans le code.<br><br>"
                          "Chaque photo est gardée : une tenue déjà faite ne compte plus dans le quota.");
        } else if (i == 1) {
            nommerCle("Clé RapidAPI");
            cle->setPlaceholderText("Collez votre clé RapidAPI (X-RapidAPI-Key)");
            aide->setText("1. Créez un compte gratuit sur <b>rapidapi.com</b>.<br>"
                          "2. Ouvrez « Try-On Diffusion » (bouton « Obtenir une clé »), onglet <b>Pricing</b>, "
                          "abonnez-vous au plan <b>Basic</b> à 0 $.<br>"
                          "3. Onglet <b>Endpoints</b> : copiez la valeur <b>X-RapidAPI-Key</b> et collez-la ici.<br><br>"
                          "Astuce : avec le service gratuit, cette clé sert aussi de <b>secours</b> quand les IA de "
                          "Hugging Face sont saturées.");
        } else {
            nommerCle("Clé Gemini");
            cle->setPlaceholderText("Collez votre clé Gemini (AIza…)");
            aide->setText("Clé créée sur <b>aistudio.google.com</b>. Attention : Google ne donne plus de photo gratuite "
                          "par l'API, la facturation doit être activée sur le projet Google Cloud. La clé reste sur "
                          "ce PC, jamais dans le code.");
        }
    };
    montrer(service->currentIndex());
    QObject::connect(service, &QComboBox::currentIndexChanged, &f, [&](int i) { montrer(i); });
    QObject::connect(annuler, &QPushButton::clicked, &f, &QDialog::reject);
    QObject::connect(ouvrirSite, &QPushButton::clicked, &f, [&] {
        const int i = service->currentIndex();
        QDesktopServices::openUrl(QUrl(i == 0   ? "https://huggingface.co/settings/tokens/new?tokenType=read"
                                       : i == 1 ? "https://rapidapi.com/texelmoda-texelmoda-apis/api/try-on-diffusion/pricing"
                                                : "https://aistudio.google.com/apikey"));
    });
    QObject::connect(ok, &QPushButton::clicked, &f, [&] {
        cles[actuel] = cle->text();
        for (int i = 0; i < 3; ++i)
            Essayage::setCleApi(services[i], cles[i]);
        Essayage::setService(services[service->currentIndex()]);
        Essayage::setModele(modele->currentText());
        f.accept();
    });
    f.exec();
}

// Dernier corps choisi (proposé à la prochaine ouverture)
QString g_genre = "Femme";
QString g_haut = "M";
QString g_bas;

} // namespace

// =============================================================================
//  LE STUDIO (photo générée)
// =============================================================================

Studio::Studio(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(360, 480);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setCursor(Qt::OpenHandCursor);

    // Fondu enchaîné : 240 ms, sortie douce (la nouvelle photo répond tout de suite)
    m_animFondu = new QVariantAnimation(this);
    m_animFondu->setStartValue(0.0);
    m_animFondu->setEndValue(1.0);
    m_animFondu->setDuration(240);
    m_animFondu->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_animFondu, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_fondu = v.toDouble();
        update();
    });

    // Barre de progression : mouvement continu, donc linéaire
    m_animBarre = new QVariantAnimation(this);
    m_animBarre->setStartValue(0.0);
    m_animBarre->setEndValue(1.0);
    m_animBarre->setDuration(1400);
    m_animBarre->setLoopCount(-1);
    connect(m_animBarre, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_phase = v.toDouble();
        update();
    });

    // Retour en place après un glisser trop court (amorti, sans rebond)
    m_animRetour = new QVariantAnimation(this);
    m_animRetour->setDuration(260);
    m_animRetour->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_animRetour, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_decalage = v.toDouble();
        update();
    });
}

namespace {
// Bords gauche et droit de la photo fondus en transparence : la photo se fond dans le décor flou
QImage adoucirBords(const QImage &photo)
{
    if (photo.isNull())
        return photo;
    QImage r = photo.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter p(&r);
    p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    const double l = r.width() * 0.07;
    QLinearGradient g(0, 0, r.width(), 0);
    g.setColorAt(0, QColor(0, 0, 0, 0));
    g.setColorAt(l / r.width(), QColor(0, 0, 0, 255));
    g.setColorAt(1 - l / r.width(), QColor(0, 0, 0, 255));
    g.setColorAt(1, QColor(0, 0, 0, 0));
    p.fillRect(r.rect(), g);
    return r;
}
} // namespace

void Studio::setPhoto(const QImage &photo)
{
    m_message.clear();
    if (photo.cacheKey() == m_photo.cacheKey())
        return;
    m_ancienne = m_photo;
    m_photo = photo;
    m_fondAncienne = m_fondPhoto;
    m_fondPhoto = photo.isNull() ? QImage() : photo.scaled(12, 16, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_douxAncienne = m_douxPhoto;
    m_douxPhoto = adoucirBords(photo);
    m_animFondu->stop();
    m_fondu = m_ancienne.isNull() ? 0.0 : 0.0;
    m_animFondu->start();
}

void Studio::setChargement(bool enCours, const QString &texte)
{
    m_chargement = enCours;
    m_texteChargement = texte;
    if (enCours)
        m_animBarre->start();
    else
        m_animBarre->stop();
    update();
}

void Studio::setMessage(const QString &message)
{
    m_message = message;
    if (!message.isEmpty()) {
        m_ancienne = QImage();
        m_photo = QImage();
    }
    update();
}

void Studio::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    // Fond du studio : gris chaud très clair, comme un fond de prise de vue
    QPainterPath cadre;
    cadre.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14);
    QLinearGradient fond(0, 0, 0, height());
    fond.setColorAt(0, QColor("#F4F4F2"));
    fond.setColorAt(1, QColor("#E9EBEA"));
    p.fillPath(cadre, fond);

    // La photo occupe tout le cadre : elle est entière (aucune partie du corps coupée) et, sur les côtés,
    // le décor du studio est prolongé par la même photo très floutée (aucune marge grise visible).
    const QRectF zone = QRectF(rect()).translated(m_decalage, 0);
    auto dessiner = [&](const QImage &img, const QImage &fondFlou, double opacite) {
        if (img.isNull() || opacite <= 0)
            return;
        p.save();
        p.setClipPath(cadre);
        p.setOpacity(opacite);
        if (!fondFlou.isNull()) {   // fond : la photo étirée pour couvrir tout le cadre, floue
            const QSizeF c = QSizeF(img.size()).scaled(zone.size(), Qt::KeepAspectRatioByExpanding);
            p.drawImage(QRectF(zone.center().x() - c.width() / 2, zone.center().y() - c.height() / 2,
                               c.width(), c.height()), fondFlou);
        }
        const QSizeF s = QSizeF(img.size()).scaled(zone.size(), Qt::KeepAspectRatio);
        const bool bandes = s.width() < zone.width() - 2;   // fond flou visible sur les côtés : bords fondus
        p.drawImage(QRectF(zone.center().x() - s.width() / 2, zone.center().y() - s.height() / 2, s.width(), s.height()),
                    bandes ? (&img == &m_photo ? m_douxPhoto : m_douxAncienne) : img);
        p.restore();
    };
    const double attenue = m_chargement ? 0.55 : 1.0;   // pendant la génération, la photo actuelle reste visible
    dessiner(m_ancienne, m_fondAncienne, (1.0 - m_fondu) * attenue);
    dessiner(m_photo, m_fondPhoto, m_fondu * attenue);

    if (m_photo.isNull() && m_ancienne.isNull()) {
        p.setPen(QColor("#6D8A8E"));
        QFont f = font();
        f.setPointSizeF(10.5);
        p.setFont(f);
        p.drawText(rect().adjusted(40, 0, -40, 0), Qt::AlignCenter | Qt::TextWordWrap,
                   m_message.isEmpty() ? QString("La photo apparaîtra ici.") : m_message);
    }

    // Génération : fine barre en haut + texte discret
    if (m_chargement) {
        const QRectF piste(24, 18, width() - 48, 3);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(11, 79, 85, 30));
        p.drawRoundedRect(piste, 1.5, 1.5);
        const double l = piste.width() * 0.28;
        const double x = piste.left() - l + (piste.width() + l) * m_phase;
        p.save();
        p.setClipRect(piste);
        p.setBrush(QColor("#0B6A70"));
        p.drawRoundedRect(QRectF(x, piste.top(), l, piste.height()), 1.5, 1.5);
        p.restore();
        if (!m_texteChargement.isEmpty()) {
            QFont f = font();
            f.setPointSizeF(9.5);
            p.setFont(f);
            const QRectF bulle(width() / 2.0 - 130, height() - 46, 260, 28);
            p.setBrush(QColor(255, 255, 255, 230));
            p.setPen(QPen(QColor("#E1EEEF"), 1));
            p.drawRoundedRect(bulle, 14, 14);
            p.setPen(QColor("#2F5F64"));
            p.drawText(bulle, Qt::AlignCenter, m_texteChargement);
        }
    }
}

void Studio::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && !m_photo.isNull() && quandDoubleClic)
        quandDoubleClic();
}

// ---------- Plein écran ----------
namespace {
class VuePleinEcran : public QWidget
{
public:
    explicit VuePleinEcran(const QImage &photo) : m_photo(photo)
    {
        m_fond = photo.scaled(12, 16, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        m_doux = adoucirBords(photo);
        setCursor(Qt::PointingHandCursor);
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QSizeF c = QSizeF(m_photo.size()).scaled(size(), Qt::KeepAspectRatioByExpanding);
        p.drawImage(QRectF((width() - c.width()) / 2, (height() - c.height()) / 2, c.width(), c.height()), m_fond);
        const QSizeF s = QSizeF(m_photo.size()).scaled(size(), Qt::KeepAspectRatio);
        p.drawImage(QRectF((width() - s.width()) / 2, (height() - s.height()) / 2, s.width(), s.height()), m_doux);
        // rappel discret, en bas
        QFont f = font();
        f.setPointSizeF(9.5);
        p.setFont(f);
        const QRectF bulle(width() / 2.0 - 120, height() - 52, 240, 30);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 215));
        p.drawRoundedRect(bulle, 15, 15);
        p.setPen(QColor("#2F5F64"));
        p.drawText(bulle, Qt::AlignCenter, "Échap ou clic pour revenir");
    }
    void mousePressEvent(QMouseEvent *) override { window()->close(); }
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Escape || e->key() == Qt::Key_Space || e->key() == Qt::Key_Return)
            window()->close();
    }
private:
    QImage m_photo, m_fond, m_doux;
};
} // namespace

void pleinEcran(QWidget *parent, const QImage &photo)
{
    if (photo.isNull())
        return;
    QDialog f(parent, Qt::FramelessWindowHint | Qt::Window);
    auto *l = new QVBoxLayout(&f);
    l->setContentsMargins(0, 0, 0, 0);
    auto *vue = new VuePleinEcran(photo);
    l->addWidget(vue);
    vue->setFocus();
    if (parent && parent->screen())
        f.setGeometry(parent->screen()->geometry());
    f.showFullScreen();
    f.exec();
}

// Glisser horizontal : la photo suit la souris (avec résistance au-delà de 60 px),
// un geste assez long ou assez rapide change de vue, sinon la photo revient en place.
void Studio::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton || m_photo.isNull())
        return;
    m_animRetour->stop();   // on peut rattraper la photo pendant son retour
    m_glisse = true;
    m_departX = e->position().x() - m_decalage;
    m_dernierX = e->position().x();
    m_dernierT = QDateTime::currentMSecsSinceEpoch();
    m_vitesse = 0;
    setCursor(Qt::ClosedHandCursor);
}

void Studio::mouseMoveEvent(QMouseEvent *e)
{
    if (!m_glisse)
        return;
    const double brut = e->position().x() - m_departX;
    const double limite = 60, d = width();
    const double depasse = qAbs(brut) - limite;
    m_decalage = depasse <= 0 ? brut
                              : (brut > 0 ? 1 : -1) * (limite + (depasse * d * 0.55) / (d + 0.55 * depasse));
    const qint64 maintenant = QDateTime::currentMSecsSinceEpoch();
    if (maintenant > m_dernierT)
        m_vitesse = (e->position().x() - m_dernierX) / double(maintenant - m_dernierT);   // px / ms
    m_dernierX = e->position().x();
    m_dernierT = maintenant;
    update();
}

void Studio::mouseReleaseEvent(QMouseEvent *)
{
    if (!m_glisse)
        return;
    m_glisse = false;
    setCursor(Qt::OpenHandCursor);
    const bool change = qAbs(m_decalage) > 70 || qAbs(m_vitesse) > 0.5;
    const int sens = (m_decalage + m_vitesse * 100) < 0 ? 1 : -1;
    m_animRetour->setStartValue(m_decalage);
    m_animRetour->setEndValue(0.0);
    m_animRetour->start();
    if (change && quandGlisse && qAbs(m_decalage) > 8)
        quandGlisse(sens);
}

// =============================================================================
//  LA FENÊTRE D'ESSAYAGE
// =============================================================================

Resultat ouvrir(QWidget *parent, int idProduit, const QString &couleurCode)
{
    Resultat resultat;

    QString erreur;
    const QList<Produit> collection = Produit::lister(&erreur);
    Produit depart;   // vide si la fenêtre est ouverte depuis la page Produits
    for (const Produit &p : collection)
        if (p.id() == idProduit)
            depart = p;

    QDialog fenetre(parent);
    QDialog *dlg = &fenetre;
    QFrame *page = DevisUi::fenetreDocument(fenetre, "Essayage", 1380, 880, parent);
    styleFusion(page);

    auto *entete = creerEntete("Essayage", "Photos d'essayage réalistes pour le catalogue et le marketing",
                               depart.id() ? QString("PRD-%1").arg(depart.id(), 4, 10, QChar('0')) : QString());

    // ---------- Barre d'actions en haut ----------
    auto *barre = new QFrame;
    barre->setObjectName("barreActions");
    auto *ligneBarre = new QHBoxLayout(barre);
    ligneBarre->setContentsMargins(28, 10, 28, 10);
    ligneBarre->setSpacing(10);
    auto *etape1 = new QLabel("1  Corps");
    auto *etape2 = new QLabel("2  Studio");
    auto *btnCorps = creerBouton("Changer de corps", "annulerBas");
    auto *btnRetirer = creerBouton("Tout retirer", "annulerBas");
    auto *btnCle = creerBouton("Réglages IA", "annulerBas");
    auto *btnFiche = creerBouton("Voir la fiche", "annulerBas");
    auto *btnDevis = creerBouton("Faire un devis", "enregistrerBas");
    auto *btnFermer = creerBouton("Fermer", "annulerBas");
    ligneBarre->addWidget(etape1);
    ligneBarre->addSpacing(18);
    ligneBarre->addWidget(etape2);
    ligneBarre->addStretch();
    for (QPushButton *b : {btnCorps, btnRetirer, btnCle, btnFiche, btnDevis, btnFermer})
        ligneBarre->addWidget(b);
#ifndef AVEC_COMMANDE
    btnDevis->hide();   // module Produit seul : pas de devis
#endif

    auto *pile = new QStackedWidget;

    // =========================================================================
    //  ÉTAPE 1 : le corps (genre, taille des hauts, taille des pantalons) + guide des tailles
    // =========================================================================
    auto *pageCorps = new QWidget;
    pageCorps->setObjectName("contenuForm");
    auto *ligneCorps = new QHBoxLayout(pageCorps);
    ligneCorps->setContentsMargins(40, 26, 40, 26);
    ligneCorps->setSpacing(22);

    auto *carteCorps = creerCarte("Le corps");
    auto *cc = corpsCarte(carteCorps);
    auto *intro = new QLabel(depart.id() ? QString("Article à essayer : <b>%1</b> · %2")
                                               .arg(depart.nom().toHtmlEscaped(), depart.categorie().toHtmlEscaped())
                                         : QString("Choisissez le corps, puis les articles de la collection à essayer."));
    intro->setObjectName("texte");
    intro->setWordWrap(true);
    cc->addWidget(intro);

    auto *ligneGenre = new QHBoxLayout;
    QButtonGroup *groupeGenre = segments({"Femme", "Homme"}, ligneGenre, dlg);
    const QString genreDepart = (depart.genre() == "Femme" || depart.genre() == "Homme") ? depart.genre() : g_genre;
    groupeGenre->button(genreDepart == "Homme" ? 1 : 0)->setChecked(true);
    auto *zoneGenre = new QWidget;
    ligneGenre->setContentsMargins(0, 0, 0, 0);
    zoneGenre->setLayout(ligneGenre);
    zoneGenre->setMaximumWidth(320);
    cc->addWidget(creerChamp("Genre", zoneGenre));

    // Deux rangées de tailles, reconstruites quand le genre change
    auto *zoneHauts = new QWidget;
    auto *ligneHauts = new QHBoxLayout(zoneHauts);
    ligneHauts->setContentsMargins(0, 0, 0, 0);
    ligneHauts->setSpacing(6);
    auto *zoneBas = new QWidget;
    auto *ligneBas = new QHBoxLayout(zoneBas);
    ligneBas->setContentsMargins(0, 0, 0, 0);
    ligneBas->setSpacing(6);
    const bool departPantalon = depart.id() && Essayage::estPantalon(depart);
    auto *champHauts = creerChamp(departPantalon || !depart.id() ? "Taille des hauts" : "Taille des hauts · pour cet article",
                                  zoneHauts);
    auto *champBas = creerChamp(departPantalon ? "Taille du pantalon · pour cet article" : "Taille des pantalons", zoneBas);
    if (departPantalon) {   // l'article est un pantalon : sa taille en premier
        cc->addWidget(champBas);
        cc->addWidget(champHauts);
    } else {
        cc->addWidget(champHauts);
        cc->addWidget(champBas);
    }
    auto groupeHauts = std::make_shared<QButtonGroup *>(nullptr);
    auto groupeBas = std::make_shared<QButtonGroup *>(nullptr);
    auto basTouche = std::make_shared<bool>(!g_bas.isEmpty());

    // Mesures du corps (4 cases)
    auto *ligneMesures = new QHBoxLayout;
    ligneMesures->setSpacing(10);
    QList<QLabel *> valeursMesures;
    for (const QString &nom : {QString("POITRINE"), QString("TAILLE"), QString("HANCHES"), QString("STATURE")}) {
        auto *caseM = new QFrame;
        caseM->setObjectName("mesure");
        auto *v = new QVBoxLayout(caseM);
        v->setContentsMargins(14, 10, 14, 10);
        v->setSpacing(2);
        auto *valeur = new QLabel;
        valeur->setObjectName("mesureValeur");
        auto *libelle = new QLabel(nom);
        libelle->setObjectName("mesureNom");
        v->addWidget(valeur);
        v->addWidget(libelle);
        ligneMesures->addWidget(caseM, 1);
        valeursMesures << valeur;
    }
    cc->addSpacing(4);
    cc->addLayout(ligneMesures);
    auto *note = new QLabel("Le visage n'apparaît jamais : la photo est cadrée sous le menton. Ce qui n'est pas "
                            "couvert par les articles porte une tenue de base blanche (t-shirt et pantalon).");
    note->setObjectName("note");
    note->setWordWrap(true);
    cc->addWidget(note);
    auto *btnContinuer = creerBouton("Continuer", "enregistrerBas");
    cc->addWidget(btnContinuer, 0, Qt::AlignRight);
    cc->addStretch();

    // Guide des tailles (tableau du genre choisi, lignes choisies en surbrillance)
    auto *carteGuide = creerCarte("Guide des tailles");
    auto *zoneGuide = new QWidget;
    auto *grilleGuide = new QGridLayout(zoneGuide);
    grilleGuide->setContentsMargins(0, 0, 0, 0);
    grilleGuide->setHorizontalSpacing(4);
    grilleGuide->setVerticalSpacing(2);
    corpsCarte(carteGuide)->addWidget(zoneGuide);
    auto *sourceGuide = new QLabel("Mesures du corps en cm, d'après les guides des enseignes européennes "
                                   "(H&M, Zara, Primark). Pantalons homme : tour de taille en pouces.");
    sourceGuide->setObjectName("discret");
    sourceGuide->setWordWrap(true);
    corpsCarte(carteGuide)->addWidget(sourceGuide);
    corpsCarte(carteGuide)->addStretch();

    ligneCorps->addWidget(carteCorps, 3);
    ligneCorps->addWidget(carteGuide, 2);

    auto genreChoisi = [=]() { return groupeGenre->checkedId() == 1 ? QString("Homme") : QString("Femme"); };
    auto lireCorps = [=]() {
        const QString haut = *groupeHauts && (*groupeHauts)->checkedButton() ? (*groupeHauts)->checkedButton()->text() : "M";
        const QString bas = *groupeBas && (*groupeBas)->checkedButton() ? (*groupeBas)->checkedButton()->text() : QString();
        return Essayage::morphologie(genreChoisi(), haut, bas);
    };
    auto majMesures = std::make_shared<std::function<void()>>();
    *majMesures = [=]() {
        const Essayage::Morphologie m = lireCorps();
        valeursMesures[0]->setText(QString::number(qRound(m.poitrine())));
        valeursMesures[1]->setText(QString::number(qRound(m.tourTaille())));
        valeursMesures[2]->setText(QString::number(qRound(m.hanches())));
        valeursMesures[3]->setText(QString::number(qRound(m.stature)));
        // guide des tailles
        while (QLayoutItem *it = grilleGuide->takeAt(0)) {
            if (it->widget()) it->widget()->deleteLater();
            delete it;
        }
        int ligne = 0;
        auto entete = [&](const QStringList &cols) {
            for (int c = 0; c < cols.size(); ++c) {
                auto *l = new QLabel(cols[c]);
                l->setObjectName("guideTitre");
                grilleGuide->addWidget(l, ligne, c);
            }
            ++ligne;
        };
        auto rangee = [&](const QStringList &cols, bool choisie) {
            for (int c = 0; c < cols.size(); ++c) {
                auto *l = new QLabel(cols[c]);
                l->setObjectName("guideCase");
                l->setProperty("choisie", choisie);
                grilleGuide->addWidget(l, ligne, c);
            }
            ++ligne;
        };
        entete({"HAUTS", "POITRINE", "TAILLE", "HANCHES"});
        for (const Essayage::Taille &t : Essayage::taillesHauts(m.genre))
            rangee({t.libelle, QString::number(qRound(t.poitrine)), QString::number(qRound(t.tourTaille)),
                    QString::number(qRound(t.hanches))}, t.libelle == m.haut.libelle);
        auto *espace = new QLabel;
        espace->setFixedHeight(10);
        grilleGuide->addWidget(espace, ligne++, 0);
        entete({"PANTALONS", "LETTRE", "TAILLE", "HANCHES"});
        for (const Essayage::Taille &t : Essayage::taillesPantalons(m.genre))
            rangee({t.libelle, t.lettre, QString::number(qRound(t.tourTaille)), QString::number(qRound(t.hanches))},
                   t.libelle == m.bas.libelle);
        styler(zoneGuide);
    };
    // Rangées de tailles du genre choisi
    auto construireTailles = [=](bool garder) {
        const QString genre = genreChoisi();
        const QString hautActuel = garder && *groupeHauts && (*groupeHauts)->checkedButton()
                                       ? (*groupeHauts)->checkedButton()->text() : g_haut;
        for (auto *zoneEtLigne : {ligneHauts, ligneBas})
            while (QLayoutItem *it = zoneEtLigne->takeAt(0)) {
                if (it->widget()) it->widget()->deleteLater();
                delete it;
            }
        if (*groupeHauts) (*groupeHauts)->deleteLater();
        if (*groupeBas) (*groupeBas)->deleteLater();
        *groupeHauts = new QButtonGroup(dlg);
        *groupeBas = new QButtonGroup(dlg);
        auto remplir = [&](QHBoxLayout *ligne, QButtonGroup *groupe, const QList<Essayage::Taille> &liste,
                           const QString &choisie, const QString &secours) {
            for (int i = 0; i < liste.size(); ++i) {
                auto *b = new QPushButton(liste[i].libelle);
                b->setObjectName("choixTaille");
                b->setCheckable(true);
                b->setCursor(Qt::PointingHandCursor);
                if (depart.id()) {
                    const int n = Essayage::piecesDeLaTaille(depart, couleurCode, liste[i].lettre);
                    b->setToolTip(QString("Taille %1 · ").arg(liste[i].lettre)
                                  + (n > 0 ? QString("%1 pièce(s) par paquet de cet article").arg(n)
                                           : QString("absente du paquet de cet article")));
                } else {
                    b->setToolTip("Taille " + liste[i].lettre);
                }
                groupe->addButton(b, i);
                ligne->addWidget(b);
                if (liste[i].libelle == choisie)
                    b->setChecked(true);
            }
            ligne->addStretch();
            if (!groupe->checkedButton()) {
                int i = 0;
                for (int k = 0; k < liste.size(); ++k)
                    if (liste[k].libelle == secours) i = k;
                groupe->button(i)->setChecked(true);
            }
        };
        const QList<Essayage::Taille> hauts = Essayage::taillesHauts(genre);
        remplir(ligneHauts, *groupeHauts, hauts, hautActuel, "M");
        const QString lettre = (*groupeHauts)->checkedButton()->text();
        const QString basSuggere = Essayage::pantalonPourHaut(genre, lettre);
        remplir(ligneBas, *groupeBas, Essayage::taillesPantalons(genre), *basTouche ? g_bas : basSuggere, basSuggere);
        // choisir un haut propose le pantalon de la même lettre, tant que le pantalon n'a pas été choisi à la main
        QObject::connect(*groupeHauts, &QButtonGroup::buttonClicked, dlg, [=](QAbstractButton *b) {
            if (!*basTouche) {
                const QString s = Essayage::pantalonPourHaut(genreChoisi(), b->text());
                for (QAbstractButton *x : (*groupeBas)->buttons())
                    if (x->text() == s) x->setChecked(true);
            }
            (*majMesures)();
        });
        QObject::connect(*groupeBas, &QButtonGroup::buttonClicked, dlg, [=] {
            *basTouche = true;
            (*majMesures)();
        });
        styler(zoneHauts);
        styler(zoneBas);
        (*majMesures)();
    };
    QObject::connect(groupeGenre, &QButtonGroup::idClicked, dlg, [=] {
        *basTouche = false;
        construireTailles(true);
    });

    // =========================================================================
    //  ÉTAPE 2 : le studio (collection | photo | ma tenue)
    // =========================================================================
    auto *pageStudio = new QWidget;
    pageStudio->setObjectName("contenuForm");
    auto *ligneStudio = new QHBoxLayout(pageStudio);
    ligneStudio->setContentsMargins(24, 18, 24, 18);
    ligneStudio->setSpacing(18);

    // ---- Collection ----
    auto *infoCollection = new QLabel;
    infoCollection->setObjectName("infoCarte");
    auto *carteCollection = creerCarte("Collection", infoCollection);
    carteCollection->setFixedWidth(330);
    auto *ccol = corpsCarte(carteCollection);
    auto *recherche = new QLineEdit;
    recherche->setPlaceholderText("Rechercher un article");
    recherche->setClearButtonEnabled(true);
    ccol->addWidget(recherche);
    auto *ligneFiltres = new QHBoxLayout;
    ligneFiltres->setSpacing(4);
    auto *groupeFiltres = new QButtonGroup(dlg);
    const QStringList filtres = {"Tout", "Hauts", "Bas", "Robes", "Vestes"};
    for (int i = 0; i < filtres.size(); ++i) {
        auto *b = new QPushButton(filtres[i]);
        b->setObjectName("filtre");
        b->setCheckable(true);
        b->setChecked(i == 0);
        b->setCursor(Qt::PointingHandCursor);
        groupeFiltres->addButton(b, i);
        ligneFiltres->addWidget(b);
    }
    ligneFiltres->addStretch();
    ccol->addLayout(ligneFiltres);
    auto *listeWidget = new QWidget;
    listeWidget->setObjectName("contenuForm");
    auto *liste = new QVBoxLayout(listeWidget);
    liste->setContentsMargins(0, 0, 6, 0);
    liste->setSpacing(8);
    auto *defile = new QScrollArea;
    defile->setObjectName("defileForm");
    defile->setWidgetResizable(true);
    defile->setFrameShape(QFrame::NoFrame);
    defile->setWidget(listeWidget);
    ccol->addWidget(defile, 1);

    // ---- Studio ----
    auto *zoneVues = new QWidget;
    auto *ligneVues = new QHBoxLayout(zoneVues);
    ligneVues->setContentsMargins(0, 0, 0, 0);
    QButtonGroup *groupeVues = segments({"Face", "Trois-quarts", "Dos"}, ligneVues, dlg);
    auto *carteStudio = creerCarte("Photo d'essayage", zoneVues);
    auto *cs = corpsCarte(carteStudio);
    auto *studio = new Studio;
    cs->addWidget(studio, 1);
    auto *ligneEtat = new QHBoxLayout;
    auto *etat = new QLabel;
    etat->setObjectName("etat");
    etat->setWordWrap(true);
    auto *btnRefaire = creerBouton("Refaire", "annulerBas");
    btnRefaire->setToolTip("Nouvelle photo pour cette tenue (nouvelle requête)");
    auto *btnExporter = creerBouton("Exporter", "annulerBas");
    auto *btnPleinEcran = creerBouton("Plein écran", "annulerBas");
    btnPleinEcran->setToolTip("Voir la photo en grand (ou double-clic sur la photo)");
    auto *btnValider = creerBouton("Valider", "enregistrerBas");
    btnValider->setToolTip("La photo est correcte : elle est gardée dans le dossier images_marketing");
    ligneEtat->addWidget(etat, 1);
    for (QPushButton *b : {btnPleinEcran, btnRefaire, btnExporter, btnValider})
        ligneEtat->addWidget(b);
    cs->addLayout(ligneEtat);

    // ---- Ma tenue ----
    auto *infoTenue = new QLabel;
    infoTenue->setObjectName("infoCarte");
    auto *carteTenue = creerCarte("Ma tenue", infoTenue);
    carteTenue->setFixedWidth(330);
    auto *ct = corpsCarte(carteTenue);
    auto *zoneTenue = new QWidget;
    auto *listeTenue = new QVBoxLayout(zoneTenue);
    listeTenue->setContentsMargins(0, 0, 0, 0);
    listeTenue->setSpacing(10);
    ct->addWidget(zoneTenue);
    ct->addStretch();
    auto *corpsResume = new QLabel;
    corpsResume->setObjectName("discret");
    corpsResume->setWordWrap(true);
    ct->addWidget(corpsResume);
    auto *totalTenue = new QLabel;
    totalTenue->setObjectName("totalLigne");
    ct->addWidget(totalTenue);

    ligneStudio->addWidget(carteCollection);
    ligneStudio->addWidget(carteStudio, 1);
    ligneStudio->addWidget(carteTenue);

    pile->addWidget(pageCorps);
    pile->addWidget(pageStudio);
    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(entete);
    principal->addWidget(barre);
    principal->addWidget(pile, 1);

    // =========================================================================
    //  ÉTAT ET LOGIQUE
    // =========================================================================
    auto corps = std::make_shared<Essayage::Morphologie>();
    auto tenue = std::make_shared<QMap<int, Essayage::Piece>>();   // couche -> article
    auto choisie = std::make_shared<int>(-1);                       // pièce du devis / de la fiche
    auto cleActuelle = std::make_shared<QString>();
    auto photos = std::make_shared<QHash<int, QImage>>();          // photos des articles (lues une fois)
    auto lignes = std::make_shared<QList<QPair<QPushButton *, Produit>>>();
    auto *generateur = new GenerateurEssayage(dlg);
    auto *attente = new QTimer(dlg);   // regroupe les clics rapides : une seule requête
    attente->setSingleShot(true);
    attente->setInterval(450);

    auto photoDe = [photos](const Produit &p) {
        if (!photos->contains(p.id()))
            photos->insert(p.id(), p.image().isEmpty() ? QImage() : QImage(cheminImage(p.image())));
        return photos->value(p.id());
    };
    auto vue = [=]() { return Essayage::Vue(groupeVues->checkedId()); };
    auto listeTenueOrdonnee = [=]() {
        QList<Essayage::Piece> l;
        for (int c : {0, 2, 1, 3})   // du bas vers le dessus : l'essayage pose les articles un par un
            if (tenue->contains(c)) l << tenue->value(c);
        return l;
    };

    auto majBoutons = std::make_shared<std::function<void()>>();
    auto majTenue = std::make_shared<std::function<void()>>();
    auto majCollection = std::make_shared<std::function<void()>>();
    auto demanderPhoto = std::make_shared<std::function<void(bool)>>();
    auto ajouter = std::make_shared<std::function<void(const Produit &, const QString &)>>();

    *majBoutons = [=]() {
        const bool surStudio = pile->currentIndex() == 1;
        etape1->setObjectName(surStudio ? "etapeSuite" : "etape");
        etape2->setObjectName(surStudio ? "etape" : "etapeSuite");
        etape1->setProperty("style", false);
        etape2->setProperty("style", false);
        etape1->setStyleSheet(QString());
        etape2->setStyleSheet(QString());
        styler(etape1);
        styler(etape2);
        for (QPushButton *b : {btnCorps, btnRetirer, btnFiche, btnDevis})
            b->setVisible(surStudio);
        btnRetirer->setEnabled(!tenue->isEmpty());
        btnFiche->setEnabled(tenue->contains(*choisie));
        btnDevis->setEnabled(tenue->contains(*choisie));
        const bool aPhoto = !studio->photo().isNull() && !generateur->enCours();
        btnExporter->setVisible(aPhoto);
        btnPleinEcran->setVisible(aPhoto);
        btnValider->setVisible(aPhoto && !Essayage::estValidee(*cleActuelle));
        btnRefaire->setVisible(Essayage::pret() && !generateur->enCours() && !studio->photo().isNull());
    };

    // Photo de la tenue actuelle : relue dans le cache, sinon demandée à l'IA
    *demanderPhoto = [=](bool forcer) {
        const QList<Essayage::Piece> l = listeTenueOrdonnee();
        // « Refaire » sans article (service gratuit) : un autre mannequin pour ce corps
        if (forcer && l.isEmpty() && Essayage::service() == Essayage::Service::Gratuit)
            Essayage::changerMannequin(*corps, vue());
        const QString cle = Essayage::cle(*corps, l, vue());
        *cleActuelle = cle;
        const QImage enCache = forcer ? QImage() : Essayage::lireCache(cle);
        if (!enCache.isNull()) {
            generateur->annuler();
            attente->stop();
            studio->setChargement(false);
            studio->setPhoto(enCache);
            etat->setObjectName(Essayage::estValidee(cle) ? "etatValide" : "etat");
            etat->setText(Essayage::estValidee(cle) ? "Photo validée, enregistrée dans images_marketing."
                                                     : "Photo déjà générée (aucun nouveau coût). Vérifiez-la puis validez.");
            repolir(etat);
            (*majBoutons)();
            return;
        }
        if (!Essayage::pret()) {
            studio->setChargement(false);
            studio->setMessage("Ajoutez la clé API (bouton « Réglages IA » en haut) pour générer les photos.\n"
                               "Les photos déjà validées restent visibles sans connexion.");
            etat->setText(QString());
            (*majBoutons)();
            return;
        }
        studio->setChargement(true, l.isEmpty() ? "Génération du corps…" : "Habillage en cours…");
        etat->setObjectName("etat");
        if (Essayage::service() == Essayage::Service::Gratuit)
            etat->setText(l.size() > 1 ? QString("IA gratuite : un article après l'autre (environ 30 secondes chacun, "
                                                 "plus si la file d'attente est longue).")
                                       : QString("IA gratuite : environ 20 à 40 secondes (plus si la file d'attente est longue)."));
        else
            etat->setText(Essayage::service() == Essayage::Service::TryOn && l.size() > 1
                              ? QString("Génération en cours : un article après l'autre (environ 15 secondes chacun).")
                              : QString("Génération en cours (environ 10 à 20 secondes)."));
        repolir(etat);
        // références : photo de chaque article, dans la couleur essayée (IA « autres couleurs »)
        QList<QImage> refs;
        QList<Essayage::Zone> zones;   // zone de chaque photo (haut, bas, robe...) : choix de l'IA
        for (const Essayage::Piece &pc : l) {
            QImage img = photoDe(pc.produit);
            const bool autreCouleur = !pc.couleurCode.isEmpty()
                                      && pc.couleurCode.compare(pc.produit.couleurCode(), Qt::CaseInsensitive) != 0;
            if (!img.isNull() && autreCouleur)
                img = Produit::recolorer(Produit::preparerPhoto(img, 900), QColor(pc.couleurCode));
            if (!img.isNull()) {
                refs << img;
                zones << pc.zone;
            }
        }
        const QString texte = Essayage::consigne(*corps, l, vue());
        QStringList etapes;   // une clé par étape (articles 1, 1+2, 1+2+3...) : rien n'est refait deux fois
        for (int i = 1; i <= l.size(); ++i)
            etapes << Essayage::cle(*corps, l.mid(0, i), vue()) + QString("_e%1").arg(i);
        const Essayage::Morphologie m = *corps;
        const Essayage::Vue v = vue();
        QObject::disconnect(attente, nullptr, nullptr, nullptr);
        QObject::connect(attente, &QTimer::timeout, dlg,
                         [=] { generateur->generer(cle, texte, refs, zones, m, v, etapes, forcer); });
        attente->start();
        (*majBoutons)();
    };

    QObject::connect(generateur, &GenerateurEssayage::termine, dlg, [=](const QString &cle, const QImage &img) {
        Essayage::ecrireCache(cle, img);
        if (cle != *cleActuelle)
            return;   // la tenue a changé entre-temps
        studio->setChargement(false);
        studio->setPhoto(img);
        etat->setObjectName("etat");
        etat->setText("Vérifiez la photo : « Valider » si l'article est fidèle, sinon « Refaire ».");
        repolir(etat);
        (*majBoutons)();
    });
    QObject::connect(generateur, &GenerateurEssayage::progression, dlg, [=](const QString &cle, int fait, int total) {
        if (cle == *cleActuelle)
            studio->setChargement(true, QString("Habillage : article %1 sur %2…").arg(fait + 1).arg(total));
    });
    QObject::connect(generateur, &GenerateurEssayage::avancement, dlg, [=](const QString &cle, const QString &texte) {
        if (cle == *cleActuelle)
            studio->setChargement(true, texte);
    });
    QObject::connect(generateur, &GenerateurEssayage::echec, dlg, [=](const QString &cle, const QString &message) {
        if (cle != *cleActuelle)
            return;
        studio->setChargement(false);
        etat->setObjectName("dispoNon");
        etat->setText(message);
        repolir(etat);
        (*majBoutons)();
    });

    *majTenue = [=]() {
        while (QLayoutItem *it = listeTenue->takeAt(0)) {
            if (it->widget()) it->widget()->deleteLater();
            delete it;
        }
        double total = 0;
        if (tenue->isEmpty()) {
            auto *vide = new QLabel("Aucun article. Cliquez sur un article de la collection pour l'essayer.");
            vide->setObjectName("note");
            vide->setWordWrap(true);
            styler(vide);
            listeTenue->addWidget(vide);
        }
        for (int couche : {3, 2, 1, 0}) {
            if (!tenue->contains(couche))
                continue;
            const Essayage::Piece pc = tenue->value(couche);
            const Produit &p = pc.produit;
            auto *cadre = new QFrame;
            cadre->setObjectName("pieceTenue");
            cadre->setProperty("choisie", couche == *choisie);
            auto *g = new QGridLayout(cadre);
            g->setContentsMargins(10, 10, 10, 10);
            g->setHorizontalSpacing(10);
            g->setVerticalSpacing(4);
            auto *selection = new QPushButton;
            selection->setFlat(true);
            selection->setFixedSize(60, 72);
            selection->setIconSize(QSize(60, 72));
            selection->setIcon(QIcon(miniature(photoDe(p), 60, 72)));
            selection->setStyleSheet("QPushButton{border:none;background:transparent;}");
            selection->setCursor(Qt::PointingHandCursor);
            selection->setToolTip("Choisir cet article pour le devis ou la fiche");
            g->addWidget(selection, 0, 0, 4, 1, Qt::AlignTop);
            auto *nom = new QLabel(QString("<b>%1</b>").arg(p.nom().toHtmlEscaped()));
            nom->setObjectName("texte");
            g->addWidget(nom, 0, 1);
            const Essayage::Taille t = Essayage::tailleDe(*corps, pc);
            auto *zone = new QLabel(QString("%1 · taille %2").arg(Essayage::nomZone(pc.zone), t.libelle));
            zone->setObjectName("discret");
            g->addWidget(zone, 1, 1);
            auto *pastilles = new QHBoxLayout;
            pastilles->setSpacing(4);
            for (const Produit::Couleur &c : p.couleursDisponibles()) {
                auto *b = new QPushButton;
                b->setObjectName("pastille");
                b->setCheckable(true);
                b->setChecked(c.second.compare(pc.couleurCode, Qt::CaseInsensitive) == 0);
                b->setCursor(Qt::PointingHandCursor);
                b->setToolTip(c.first);
                b->setStyleSheet(QString("QPushButton#pastille{background:%1;}").arg(c.second));
                QObject::connect(b, &QPushButton::clicked, cadre, [=] { (*ajouter)(p, c.second); });
                pastilles->addWidget(b);
            }
            pastilles->addStretch();
            g->addLayout(pastilles, 2, 1);
            const int pieces = Essayage::piecesDeLaTaille(p, pc.couleurCode, t.lettre);
            const Produit::StockCouleur st = p.stockCouleur(pc.couleurCode);
            QString dispo = pieces > 0 ? QString("%1 : %2 pièce(s) par paquet").arg(t.lettre).arg(pieces)
                                       : QString("%1 absente du paquet").arg(t.lettre);
            dispo += st.paquets > 0 ? QString(" · %1 paquet(s)").arg(st.paquets) : QString(" · rupture");
            auto *lDispo = new QLabel(dispo);
            lDispo->setObjectName(pieces > 0 && st.paquets > 0 ? "dispoOk" : "dispoNon");
            lDispo->setWordWrap(true);
            g->addWidget(lDispo, 3, 1);
            auto *retirer = new QPushButton("Retirer");
            retirer->setObjectName("lien");
            retirer->setCursor(Qt::PointingHandCursor);
            g->addWidget(retirer, 0, 2, Qt::AlignTop | Qt::AlignRight);
            g->setColumnStretch(1, 1);
            QObject::connect(retirer, &QPushButton::clicked, cadre, [=] {
                tenue->remove(couche);
                if (*choisie == couche)
                    *choisie = tenue->isEmpty() ? -1 : tenue->firstKey();
                (*majTenue)();
                (*majCollection)();
                (*demanderPhoto)(false);
            });
            QObject::connect(selection, &QPushButton::clicked, cadre, [=] {
                *choisie = couche;
                (*majTenue)();
            });
            styler(cadre);
            listeTenue->addWidget(cadre);
            total += st.prixPaquet();
        }
        infoTenue->setText(QString("%1 article(s)").arg(tenue->size()));
        totalTenue->setText(tenue->isEmpty() ? QString()
                                             : QString("Paquets : %1 DT").arg(QString::number(total, 'f', 3)));
        corpsResume->setText(QString("%1 · hauts %2 · pantalons %3 · poitrine %4, taille %5, hanches %6 cm")
                                 .arg(corps->genre, corps->haut.libelle, corps->bas.libelle)
                                 .arg(qRound(corps->poitrine())).arg(qRound(corps->tourTaille()))
                                 .arg(qRound(corps->hanches())));
        (*majBoutons)();
    };

    *ajouter = [=](const Produit &p, const QString &code) {
        const Essayage::Zone zone = Essayage::zoneDe(p);
        const int couche = coucheDe(zone);
        if (couche == 2) {             // une robe remplace le haut et le bas
            tenue->remove(0);
            tenue->remove(1);
        } else if (couche == 0 || couche == 1) {
            tenue->remove(2);
        }
        const QString couleur = code.isEmpty() ? p.couleurCode() : code;
        tenue->insert(couche, {p, couleur, p.nomDeCouleur(couleur), zone});
        *choisie = couche;
        (*majTenue)();
        (*majCollection)();
        (*demanderPhoto)(false);
    };

    auto construireCollection = [=]() {
        for (const Produit &p : collection) {
            auto *ligne = new QPushButton;
            ligne->setObjectName("ligneCollection");
            ligne->setCursor(Qt::PointingHandCursor);
            ligne->setMinimumHeight(80);
            auto *g = new QHBoxLayout(ligne);
            g->setContentsMargins(8, 8, 10, 8);
            g->setSpacing(10);
            auto *vign = new QLabel;
            vign->setPixmap(miniature(photoDe(p), 56, 64));
            vign->setAttribute(Qt::WA_TransparentForMouseEvents);
            g->addWidget(vign);
            auto *texte = new QLabel(QString("<div style='color:#0B4F55;font-size:13px;font-weight:bold;'>%1</div>"
                                             "<div style='color:#6D8A8E;font-size:11px;'>%2 · %3</div>"
                                             "<div style='color:%4;font-size:11px;'>%5</div>")
                                         .arg(p.nom().toHtmlEscaped(), p.categorie().toHtmlEscaped(), p.genre(),
                                              p.stockPaquets() > 0 ? "#5F8589" : "#C0392B",
                                              p.stockPaquets() > 0 ? QString("%1 paquet(s) en stock").arg(p.stockPaquets())
                                                                   : QString("Rupture de stock")));
            texte->setTextFormat(Qt::RichText);
            texte->setAttribute(Qt::WA_TransparentForMouseEvents);
            g->addWidget(texte, 1);
            const Produit copie = p;
            QObject::connect(ligne, &QPushButton::clicked, ligne, [=] { (*ajouter)(copie, QString()); });
            styler(ligne);
            liste->addWidget(ligne);
            lignes->append({ligne, p});
        }
        liste->addStretch();
    };

    *majCollection = [=]() {
        const QString cherche = sansAccents(recherche->text().trimmed());
        const int f = groupeFiltres->checkedId();
        int n = 0;
        for (const auto &l : *lignes) {
            const Produit &p = l.second;
            const Essayage::Zone z = Essayage::zoneDe(p);
            bool ok = Essayage::convientA(p, corps->genre);
            if (ok && f == 1) ok = z == Essayage::Zone::Haut;
            if (ok && f == 2) ok = Essayage::zoneBas(z);
            if (ok && f == 3) ok = z == Essayage::Zone::Robe || z == Essayage::Zone::Longue;
            if (ok && f == 4) ok = z == Essayage::Zone::Dessus;
            if (ok && !cherche.isEmpty())
                ok = sansAccents(p.nom() + " " + p.categorie() + " " + p.matiere() + " " + p.couleur()).contains(cherche);
            l.first->setVisible(ok);
            bool porte = false;
            for (const Essayage::Piece &x : *tenue)
                porte = porte || x.produit.id() == p.id();
            l.first->setProperty("porte", porte);
            repolir(l.first);
            n += ok;
        }
        infoCollection->setText(QString("%1 article(s) · %2").arg(n).arg(corps->genre));
    };

    QObject::connect(recherche, &QLineEdit::textChanged, dlg, [=] { (*majCollection)(); });
    QObject::connect(groupeFiltres, &QButtonGroup::idClicked, dlg, [=] { (*majCollection)(); });
    QObject::connect(groupeVues, &QButtonGroup::idClicked, dlg, [=] { (*demanderPhoto)(false); });
    studio->quandGlisse = [=](int sens) {
        const int v = (groupeVues->checkedId() + sens + 3) % 3;
        groupeVues->button(v)->setChecked(true);
        (*demanderPhoto)(false);
    };

    // ---------- Navigation et actions ----------
    QObject::connect(btnContinuer, &QPushButton::clicked, dlg, [=] {
        *corps = lireCorps();
        g_genre = corps->genre;
        g_haut = corps->haut.libelle;
        g_bas = *basTouche ? corps->bas.libelle : QString();
        // une pièce qui ne convient plus au genre choisi est retirée
        for (int c : tenue->keys())
            if (!Essayage::convientA(tenue->value(c).produit, corps->genre))
                tenue->remove(c);
        pile->setCurrentIndex(1);
        (*majCollection)();
        (*majTenue)();
        (*demanderPhoto)(false);
    });
    QObject::connect(btnCorps, &QPushButton::clicked, dlg, [=] {
        generateur->annuler();
        attente->stop();
        studio->setChargement(false);
        pile->setCurrentIndex(0);
        (*majBoutons)();
    });
    QObject::connect(btnRetirer, &QPushButton::clicked, dlg, [=] {
        tenue->clear();
        *choisie = -1;
        (*majTenue)();
        (*majCollection)();
        (*demanderPhoto)(false);
    });
    QObject::connect(btnCle, &QPushButton::clicked, dlg, [=] {
        reglerIa(dlg);
        if (pile->currentIndex() == 1)
            (*demanderPhoto)(false);
        (*majBoutons)();
    });
    QObject::connect(btnRefaire, &QPushButton::clicked, dlg, [=] { (*demanderPhoto)(true); });
    QObject::connect(btnValider, &QPushButton::clicked, dlg, [=] {
        QStringList noms = {corps->genre, corps->haut.libelle};
        for (const Essayage::Piece &pc : listeTenueOrdonnee())
            noms << pc.produit.nom() << pc.couleurNom;
        const QString chemin = Essayage::enregistrerValidee(*cleActuelle, studio->photo(), noms.join('_'));
        etat->setObjectName(chemin.isEmpty() ? "dispoNon" : "etatValide");
        etat->setText(chemin.isEmpty() ? QString("Impossible d'enregistrer la photo.")
                                       : "Photo validée, enregistrée dans images_marketing.");
        repolir(etat);
        (*majBoutons)();
    });
    QObject::connect(btnPleinEcran, &QPushButton::clicked, dlg, [=] { pleinEcran(dlg, studio->photo()); });
    studio->quandDoubleClic = [=] { pleinEcran(dlg, studio->photo()); };
    QObject::connect(btnExporter, &QPushButton::clicked, dlg, [=] {
        const QString f = QFileDialog::getSaveFileName(dlg, "Exporter la photo", "essayage.png", "Image PNG (*.png)");
        if (!f.isEmpty())
            studio->photo().save(f);
    });
    QObject::connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::reject);
    QObject::connect(btnFiche, &QPushButton::clicked, dlg, [&, tenue, choisie] {
        if (!tenue->contains(*choisie)) return;
        resultat = {Resultat::Fiche, tenue->value(*choisie).produit.id(), tenue->value(*choisie).couleurCode};
        fenetre.accept();
    });
    QObject::connect(btnDevis, &QPushButton::clicked, dlg, [&, tenue, choisie] {
        if (!tenue->contains(*choisie)) return;
        resultat = {Resultat::Devis, tenue->value(*choisie).produit.id(), tenue->value(*choisie).couleurCode};
        fenetre.accept();
    });

    // ---------- Départ ----------
    construireTailles(false);
    construireCollection();
    if (depart.id()) {   // ouvert depuis la fiche : cet article dans la tenue
        const Essayage::Zone z = Essayage::zoneDe(depart);
        const QString code = couleurCode.isEmpty() ? depart.couleurCode() : couleurCode;
        tenue->insert(coucheDe(z), {depart, code, depart.nomDeCouleur(code), z});
        *choisie = coucheDe(z);
    }
    styler(page);
    (*majBoutons)();
    if (!erreur.isEmpty())
        intro->setText("Impossible de lire la collection : " + erreur.toHtmlEscaped());

    fenetre.exec();
    generateur->annuler();
    return resultat;
}

} // namespace EssayageUi


// =============================================================================
//  produit/produit.cpp
// =============================================================================
namespace fichier_produit_produit_cpp {}
using namespace fichier_produit_produit_cpp;
// (#include "produit.h" : dans ce fichier)

#include <QSqlRecord>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QColor>
#include <QRegularExpression>
#include <QSet>
#include <QtMath>
#include <QVariant>

#include <algorithm>
#ifdef AVEC_COMMANDE
// (#include "commande.h" : dans ce fichier)
#endif
#include <QHash>
#include <QLocale>

const QStringList Produit::TAILLES = {"XS", "S", "M", "L", "XL", "XXL"};

const QList<QPair<QString, QString>> Produit::COULEURS = {
    {"Noir", "#222222"},   {"Blanc", "#FFFFFF"},       {"Gris", "#7C8087"},
    {"Beige", "#D9C3A0"},  {"Marron", "#8B5A3C"},      {"Rouge", "#C0392B"},
    {"Rose", "#F2A7B8"},   {"Orange", "#F58A2E"},      {"Jaune", "#F2C94C"},
    {"Vert", "#2E9E5B"},   {"Turquoise", "#1BB5B0"},   {"Bleu", "#3B7DD8"},
    {"Bleu marine", "#1F3A68"}, {"Violet", "#8E5BB5"}, {"Bordeaux", "#6E1F2B"}, {"Crème", "#F3EBDD"}};

QString Produit::codeCouleur(const QString &nom)
{
    for (const auto &c : COULEURS)
        if (c.first.compare(nom.trimmed(), Qt::CaseInsensitive) == 0)
            return c.second;
    return "#DCD2C1";
}

namespace fichier_produit_produit_cpp {


// Prépare la requête, lie les valeurs dans l'ordre des "?" puis l'exécute (requête préparée)
bool executer(QSqlQuery &q, const QString &sql, const QVariantList &valeurs = {})
{
    if (!q.prepare(sql))
        return false;
    for (const QVariant &v : valeurs)
        q.addBindValue(v);
    return q.exec();
}

// Texte vide -> NULL dans Oracle (au lieu d'une chaîne vide)
QVariant texteOuNull(const QString &t)
{
    return t.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(t);
}

// Identifiant 0 -> NULL (ex : produit sans fournisseur)
QVariant idOuNull(int id)
{
    return id <= 0 ? QVariant(QMetaType(QMetaType::Int)) : QVariant(id);
}

void remplirErreur(QString *erreur, const QSqlQuery &q)
{
    if (erreur)
        *erreur = q.lastError().text();
}

// La base contient-elle déjà TYPE_TISSU et SAISON (script sql/darsan3a_base.sql) ?
// Sinon l'application marche quand même : la saison est recalculée par l'IA et le tissu n'est pas gardé.
bool colonnesIa()
{
    static int etat = -1;   // -1 = pas encore vérifié
    if (etat < 0) {
        const QSqlRecord colonnes = QSqlDatabase::database().record("PRODUIT");   // sans requête qui échoue
        etat = colonnes.contains("TYPE_TISSU") && colonnes.contains("SAISON") ? 1 : 0;
        if (!etat)
            qWarning("PRODUIT sans TYPE_TISSU / SAISON : executez sql/darsan3a_base.sql");
    }
    return etat == 1;
}

// La base contient-elle COULEURS_DISPO (autres couleurs de l'article, même script SQL) ?
// Sinon l'article n'a qu'une couleur : celle de la photo.
bool colonneCouleurs()
{
    // gardée en mémoire seulement quand elle existe : si le script SQL est exécuté pendant que
    // l'application est ouverte, la colonne est trouvée à la vérification suivante (sans redémarrer)
    static bool existe = false;
    if (!existe) {
        existe = QSqlDatabase::database().record("PRODUIT").contains("COULEURS_DISPO");   // sans requête qui échoue
        if (!existe)
            qWarning("PRODUIT sans COULEURS_DISPO : executez sql/darsan3a_base.sql");
    }
    return existe;
}

// La base contient-elle STOCK_COULEURS (stock, prix et composition de chaque couleur) ?
// Sinon toutes les couleurs partagent le même stock (QUANTITE), le même prix et la même composition.
bool colonneStocks()
{
    static bool existe = false;   // même principe que colonneCouleurs()
    if (!existe) {
        existe = QSqlDatabase::database().record("PRODUIT").contains("STOCK_COULEURS");
        if (!existe)
            qWarning("PRODUIT sans STOCK_COULEURS : executez sql/maj_sans_perte.sql");
    }
    return existe;
}

// La base contient-elle GENRE (Femme / Homme / Mixte / Enfant, script sql/maj_genre_produit.sql) ?
// Sinon le genre est déduit de la catégorie à chaque lecture (filtre « Genre » et essayage).
bool colonneGenre()
{
    static bool existe = false;   // même principe que colonneCouleurs()
    static bool essaye = false;
    if (!existe) {
        QSqlDatabase db = QSqlDatabase::database();
        existe = db.record("PRODUIT").contains("GENRE");
        // Sans la colonne, le genre choisi (Homme / Femme) n'était pas enregistré : l'article repassait
        // en « Mixte » et le filtre Genre ne servait à rien. On l'ajoute une fois (comme sql/maj_genre_produit.sql).
        if (!existe && !essaye && db.isOpen()) {
            essaye = true;
            QSqlQuery q(db);
            if (q.exec("ALTER TABLE PRODUIT ADD (GENRE VARCHAR2(10))"))
                existe = true;
            else
                qWarning("PRODUIT sans GENRE : executez sql/maj_genre_produit.sql");
        }
    }
    return existe;
}

// Colonnes de PRODUIT, dans l'ordre lu par Produit::lireLigne()
QString colonnes()
{
    return QString("ID_PRODUIT, NOM, CATEGORIE, MATIERE, COULEUR, PRIX, QUANTITE, IMAGE, "
                   "ID_FOURNISSEUR, DESCRIPTION, TAILLE")
           + (colonnesIa() ? ", TYPE_TISSU, SAISON" : "")
           + (colonneCouleurs() ? ", COULEURS_DISPO" : "")
           + (colonneStocks() ? ", STOCK_COULEURS" : "")
           + (colonneGenre() ? ", GENRE" : "");
}

// Composition -> "XS:5,S:5,M:5" (virgules : le ";" sépare les couleurs dans STOCK_COULEURS)
QString compositionCourte_produit(const QMap<QString, int> &compo)
{
    QStringList parties;
    for (const QString &t : Produit::TAILLES)
        if (compo.value(t, 0) > 0)
            parties << t + ":" + QString::number(compo.value(t));
    return parties.join(",");
}

int piecesDe(const QMap<QString, int> &compo)
{
    int total = 0;
    for (int n : compo)
        total += n;
    return total;
}

} // namespace

Produit::Produit(int id, const QString &nom, const QString &categorie, const QString &matiere,
                 const QString &couleur, const QString &couleurCode, double prixPiece, int stockPaquets,
                 const QString &image, int idFournisseur, const QString &description,
                 const QMap<QString, int> &composition, const QString &typeTissu,
                 const QString &saison)
    : m_id(id), m_nom(nom), m_categorie(categorie), m_matiere(matiere), m_couleur(couleur),
    m_couleurCode(couleurCode), m_image(image), m_description(description), m_saison(saison),
    m_typeTissu(typeTissu), m_prixPiece(prixPiece), m_stockPaquets(stockPaquets),
    m_idFournisseur(idFournisseur), m_composition(composition)
{
    if (m_saison.isEmpty()) {   // pas de saison choisie : l'IA la propose
        m_saison = predireSaison(m_matiere, m_typeTissu, m_categorie, m_couleurCode).saison;
        m_saisonCalculee = true;
    }
}

int Produit::totalPieces() const
{
    int total = 0;
    for (int n : m_composition)
        total += n;
    return total;
}

// COULEUR (VARCHAR2(30)) contient le nom, suivi du code hexadécimal s'il existe : "Bordeaux #B4432F"
QString Produit::couleurPourBase() const
{
    if (m_couleurCode.isEmpty())
        return m_couleur.trimmed();
    return m_couleur.trimmed() + " " + m_couleurCode;
}

void Produit::lireCouleurDeBase(const QString &texte)
{
    const int i = texte.lastIndexOf(" #");
    if (i >= 0) {
        m_couleur = texte.left(i).trimmed();
        m_couleurCode = texte.mid(i + 1).trimmed();
    } else {   // donnée sans code (ex : "Blanc")
        m_couleur = texte.trimmed();
        m_couleurCode.clear();
    }
}

// COULEURS_DISPO (VARCHAR2(250)) : autres couleurs séparées par ";" -> "Gris #8C918A;Jaune #C2861E"
QString Produit::autresCouleursPourBase() const
{
    QStringList parties;
    for (const Couleur &c : m_autresCouleurs) {
        QString nom = c.first.trimmed();
        nom.remove(';');
        parties << (c.second.isEmpty() ? nom : nom + " " + c.second.toUpper());
    }
    return parties.join(";");
}

void Produit::lireAutresCouleurs(const QString &texte)
{
    m_autresCouleurs.clear();
    for (const QString &partie : texte.split(';', Qt::SkipEmptyParts)) {
        const QString t = partie.trimmed();
        const int i = t.lastIndexOf(" #");
        if (i >= 0)
            m_autresCouleurs.append({t.left(i).trimmed(), t.mid(i + 1).trimmed()});
        else
            m_autresCouleurs.append({t, codeCouleur(t)});
    }
}

QList<Produit::Couleur> Produit::couleursDisponibles() const
{
    QList<Couleur> liste = {{m_couleur, codeAffiche()}};
    for (const Couleur &c : m_autresCouleurs)
        if (c.second.compare(liste.first().second, Qt::CaseInsensitive) != 0)
            liste.append(c);
    return liste;
}

bool Produit::baseAvecCouleurs()
{
    return colonneCouleurs();
}

// =============================================================================
//  STOCK PAR COULEUR (colonne STOCK_COULEURS)
//  "#16363A=3|6.000|XS:5,S:5,M:5;#8C918A=2|6.500|XS:4,S:4,M:4" : code=paquets|prix d'une pièce|composition
//  La couleur de la photo est toujours la première.
// =============================================================================

bool Produit::baseAvecStockCouleurs()
{
    return colonneStocks();
}

int Produit::StockCouleur::totalPieces() const
{
    return piecesDe(composition);
}

QString Produit::stocksPourBase() const
{
    QStringList parties;
    for (const StockCouleur &s : m_stocks)
        parties << QString("%1=%2|%3|%4").arg(s.code.toUpper()).arg(s.paquets)
                       .arg(QString::number(s.prixPiece, 'f', 3), compositionCourte_produit(s.composition));
    return parties.join(";");
}

void Produit::lireStocks(const QString &texte)
{
    m_stocks.clear();
    for (const QString &partie : texte.split(';', Qt::SkipEmptyParts)) {
        const QString code = partie.section('=', 0, 0).trimmed().toUpper();
        const QStringList champs = partie.section('=', 1).split('|');
        if (!QColor(code).isValid() || champs.size() < 3)
            continue;
        StockCouleur s;
        s.code = code;
        s.paquets = qMax(0, champs[0].trimmed().toInt());
        s.prixPiece = champs[1].trimmed().toDouble();
        s.composition = lireComposition(QString(champs[2]).replace(',', ';'));
        m_stocks.append(s);
    }
    if (m_stocks.isEmpty())
        return;

    // La couleur de la photo en premier (ajoutée, sans paquets, si elle n'y est pas)
    const QString codePhoto = codeAffiche().toUpper();
    int iPhoto = -1;
    for (int i = 0; i < m_stocks.size() && iPhoto < 0; ++i)
        if (m_stocks[i].code == codePhoto)
            iPhoto = i;
    if (iPhoto < 0) {
        StockCouleur s;
        s.code = codePhoto;
        m_stocks.prepend(s);
    } else {
        m_stocks.move(iPhoto, 0);
    }

    // Les autres modules lisent et changent les colonnes communes (PRIX, TAILLE, QUANTITE) :
    // la couleur de la photo garde le prix et la composition de PRIX / TAILLE.
    m_stocks[0].prixPiece = m_prixPiece;
    m_stocks[0].composition = m_composition;

    // Le module Commandes retire les paquets vendus de QUANTITE sans connaître la couleur :
    // l'écart est reporté d'abord sur la couleur de la photo, puis sur les couleurs suivantes.
    int ecart = m_stockPaquets;
    for (const StockCouleur &s : m_stocks)
        ecart -= s.paquets;
    if (ecart > 0) {   // paquets rendus (commande annulée) : ajoutés à la couleur de la photo
        m_stocks[0].paquets += ecart;
    } else {
        for (int i = 0; i < m_stocks.size() && ecart < 0; ++i) {
            const int retire = qMin(m_stocks[i].paquets, -ecart);
            m_stocks[i].paquets -= retire;
            ecart += retire;
        }
    }
}

Produit::StockCouleur Produit::stockCouleur(const QString &code) const
{
    for (const StockCouleur &s : m_stocks)
        if (s.code.compare(code, Qt::CaseInsensitive) == 0)
            return s;
    StockCouleur s;   // couleur sans stock enregistré : prix et composition du paquet
    s.code = code.toUpper();
    s.paquets = m_stocks.isEmpty() ? m_stockPaquets : 0;   // ancienne donnée : stock commun à toutes les couleurs
    s.prixPiece = m_prixPiece;
    s.composition = m_composition;
    return s;
}

void Produit::setStocksCouleurs(const QList<StockCouleur> &stocks)
{
    m_stocks = stocks;
    if (m_stocks.isEmpty())
        return;
    // colonnes communes : prix et composition de la couleur de la photo, QUANTITE = total des paquets
    m_prixPiece = m_stocks.first().prixPiece;
    m_composition = m_stocks.first().composition;
    m_stockPaquets = 0;
    for (const StockCouleur &s : m_stocks)
        m_stockPaquets += s.paquets;
}

Produit Produit::pourCouleur(const Couleur &couleur) const
{
    Produit p = *this;
    const StockCouleur s = stockCouleur(couleur.second);
    p.m_couleur = couleur.first;
    p.m_couleurCode = couleur.second.toUpper();
    p.m_prixPiece = s.prixPiece;
    p.m_composition = s.composition;
    p.m_stockPaquets = s.paquets;
    return p;
}

QString Produit::nomDeCouleur(const QString &code) const
{
    for (const Couleur &c : couleursDisponibles())
        if (c.second.compare(code, Qt::CaseInsensitive) == 0)
            return c.first;
    return code;
}

void Produit::lireLigne(const QSqlQuery &q)
{
    m_id = q.value(0).toInt();
    m_nom = q.value(1).toString();
    m_categorie = q.value(2).toString();
    m_matiere = q.value(3).toString();
    lireCouleurDeBase(q.value(4).toString());
    m_prixPiece = q.value(5).toDouble();
    m_stockPaquets = q.value(6).toInt();
    m_image = q.value(7).toString();
    m_idFournisseur = q.value(8).isNull() ? 0 : q.value(8).toInt();
    m_description = q.value(9).toString();
    m_composition = lireComposition(q.value(10).toString());
    const bool avecIa = colonnesIa();
    m_typeTissu = avecIa ? q.value(11).toString() : QString();
    m_saison = avecIa ? q.value(12).toString() : QString();
    m_saisonCalculee = m_saison.isEmpty();
    int i = avecIa ? 13 : 11;   // colonnes facultatives, dans l'ordre de colonnes()
    lireAutresCouleurs(colonneCouleurs() ? q.value(i++).toString() : QString());
    lireStocks(colonneStocks() ? q.value(i++).toString() : QString());
    m_genre = colonneGenre() ? q.value(i).toString() : QString();
    m_genreCalcule = !GENRES.contains(m_genre);
    if (m_genreCalcule)   // ancienne donnée sans genre : déduit de la catégorie
        m_genre = deduireGenre(m_categorie, m_nom);
    if (m_saisonCalculee)   // ancienne donnée sans saison : l'IA la recalcule
        m_saison = predireSaison(m_matiere, m_typeTissu, m_categorie, m_couleurCode).saison;
}

// Composition du paquet -> texte de la colonne TAILLE : "XS:5;S:5;M:5;L:5;XL:5;XXL:5"
// (les tailles à 0 pièce ne sont pas écrites)
QString Produit::compositionPourBase() const
{
    QStringList parties;
    for (const QString &t : TAILLES) {
        const int n = m_composition.value(t, 0);
        if (n > 0)
            parties << t + ":" + QString::number(n);
    }
    return parties.join(";");
}

// Texte de la colonne TAILLE -> composition du paquet
// Une ancienne donnée avec une seule taille (ex : "M") compte comme 1 pièce de cette taille.
QMap<QString, int> Produit::lireComposition(const QString &texte)
{
    QMap<QString, int> compo;
    const QStringList parties = texte.split(';', Qt::SkipEmptyParts);
    for (const QString &partie : parties) {
        const QString taille = partie.section(':', 0, 0).trimmed().toUpper();
        if (!TAILLES.contains(taille))
            continue;
        const int n = partie.contains(':') ? partie.section(':', 1, 1).trimmed().toInt() : 1;
        if (n > 0)
            compo[taille] = n;
    }
    return compo;
}

// Contrôle de saisie (côté C++), aligné sur les contraintes de la table PRODUIT
QString Produit::verifier() const
{
    if (m_nom.trimmed().isEmpty())
        return "Le nom du produit est obligatoire.";
    if (m_nom.size() > 100)
        return "Le nom du produit ne doit pas dépasser 100 caractères.";
    if (m_categorie.trimmed().isEmpty())
        return "La catégorie est obligatoire.";
    if (m_categorie.size() > 50)
        return "La catégorie ne doit pas dépasser 50 caractères.";
    if (m_matiere.size() > 50)
        return "La matière ne doit pas dépasser 50 caractères.";
    if (m_typeTissu.size() > 50)
        return "Le type de tissu ne doit pas dépasser 50 caractères.";
    if (!m_saison.isEmpty() && !SAISONS.contains(m_saison))   // CK_PRODUIT_SAISON
        return "Saison inconnue.";
    if (!m_genre.isEmpty() && !GENRES.contains(m_genre))      // CK_PRODUIT_GENRE
        return "Genre inconnu (Femme, Homme, Mixte ou Enfant).";
    if (couleurPourBase().size() > 30)
        return "Le nom de la couleur est trop long (22 caractères maximum avec le code).";
    if (m_autresCouleurs.size() > MAX_AUTRES_COULEURS)
        return QString("%1 autres couleurs au maximum.").arg(MAX_AUTRES_COULEURS);
    for (const Couleur &c : m_autresCouleurs) {
        if (c.first.trimmed().isEmpty() || c.first.size() > 22)
            return "Chaque couleur disponible doit avoir un nom (22 caractères maximum).";
        if (!QColor(c.second).isValid())
            return "Le code de la couleur « " + c.first + " » est incorrect.";
    }
    if (autresCouleursPourBase().size() > 250)
        return "Trop de couleurs disponibles (noms trop longs).";
    if (m_prixPiece <= 0)   // CK_PRODUIT_PRIX : PRIX > 0
        return "Le prix d'une pièce doit être supérieur à 0.";
    if (prixPaquet() > 9999999.999)
        return "Le prix du paquet est trop grand.";
    if (m_stockPaquets < 0)   // CK_PRODUIT_QUANTITE : QUANTITE >= 0
        return "Le nombre de paquets en stock ne peut pas être négatif.";
    for (auto it = m_composition.constBegin(); it != m_composition.constEnd(); ++it)
        if (it.value() < 0)
            return "La quantité de la taille " + it.key() + " ne peut pas être négative.";
    if (totalPieces() <= 0)
        return "Le paquet doit contenir au moins une pièce.";
    for (auto it = m_composition.constBegin(); it != m_composition.constEnd(); ++it)
        if (it.value() > 999)   // TAILLE = VARCHAR2(60) : au plus 3 chiffres par taille
            return "999 pièces maximum par taille.";
    for (const StockCouleur &s : m_stocks) {   // une ligne par couleur dans « Stock et composition »
        const QString nom = "« " + nomDeCouleur(s.code) + " »";
        if (s.paquets < 0)
            return "Le stock de la couleur " + nom + " ne peut pas être négatif.";
        if (s.prixPiece <= 0)
            return "Indiquez le prix d'une pièce pour la couleur " + nom + ".";
        if (s.totalPieces() <= 0)
            return "Le paquet de la couleur " + nom + " doit contenir au moins une pièce.";
        for (int n : s.composition)
            if (n < 0 || n > 999)
                return "Couleur " + nom + " : entre 0 et 999 pièces par taille.";
        if (s.prixPaquet() > 9999999.999)
            return "Le prix du paquet de la couleur " + nom + " est trop grand.";
    }
    if (stocksPourBase().size() > MAX_STOCK_COULEURS)
        return "Trop de couleurs pour enregistrer le stock de chacune.";
    if (m_description.size() > 1000)
        return "La description ne doit pas dépasser 1000 caractères.";
    if (m_image.size() > 250)
        return "Le chemin de l'image est trop long (250 caractères maximum).";
    return QString();
}

// CREATE : une ligne PRODUIT (la composition du paquet est dans la colonne TAILLE)
bool Produit::ajouter(QString *erreur)
{
    QSqlDatabase db = QSqlDatabase::database();   // connexion ouverte par le Singleton
    QSqlQuery q;
    db.transaction();

    // nouvel identifiant = plus grand ID_PRODUIT + 1 (la base commune n'a pas de séquence)
    bool ok = executer(q, "SELECT NVL(MAX(ID_PRODUIT), 0) + 1 FROM PRODUIT") && q.next();
    if (ok) {
        m_id = q.value(0).toInt();
        QStringList cols = {"ID_PRODUIT", "NOM", "CATEGORIE", "MATIERE", "COULEUR", "TAILLE", "PRIX",
                            "QUANTITE", "IMAGE", "ID_FOURNISSEUR", "DESCRIPTION"};
        QVariantList valeurs = {m_id, m_nom, m_categorie, texteOuNull(m_matiere), texteOuNull(couleurPourBase()),
                                texteOuNull(compositionPourBase()), m_prixPiece, m_stockPaquets,
                                texteOuNull(m_image), idOuNull(m_idFournisseur), texteOuNull(m_description)};
        if (colonnesIa()) {
            cols << "TYPE_TISSU" << "SAISON";
            valeurs << texteOuNull(m_typeTissu) << texteOuNull(m_saison);
        }
        if (colonneCouleurs()) {
            cols << "COULEURS_DISPO";
            valeurs << texteOuNull(autresCouleursPourBase());
        }
        if (colonneStocks()) {
            cols << "STOCK_COULEURS";
            valeurs << texteOuNull(stocksPourBase());
        }
        if (colonneGenre()) {
            cols << "GENRE";
            valeurs << texteOuNull(m_genre);
        }
        const QStringList marques(cols.size(), "?");
        ok = executer(q, QString("INSERT INTO PRODUIT (%1) VALUES (%2)").arg(cols.join(", "), marques.join(", ")),
                      valeurs);
    }

    if (ok && db.commit())
        return true;
    remplirErreur(erreur, q);
    db.rollback();
    m_id = 0;
    return false;
}

// UPDATE : met à jour le paquet (et sa composition, colonne TAILLE)
bool Produit::modifier(QString *erreur)
{
    QSqlDatabase db = QSqlDatabase::database();
    QSqlQuery q;
    db.transaction();

    QVariantList valeurs = {m_nom, m_categorie, texteOuNull(m_matiere), texteOuNull(couleurPourBase()),
                            texteOuNull(compositionPourBase()), m_prixPiece, m_stockPaquets,
                            texteOuNull(m_image), idOuNull(m_idFournisseur), texteOuNull(m_description)};
    QString sql = "UPDATE PRODUIT SET NOM = ?, CATEGORIE = ?, MATIERE = ?, COULEUR = ?, TAILLE = ?, PRIX = ?, "
                  "QUANTITE = ?, IMAGE = ?, ID_FOURNISSEUR = ?, DESCRIPTION = ?";
    if (colonnesIa()) {
        sql += ", TYPE_TISSU = ?, SAISON = ?";
        valeurs << texteOuNull(m_typeTissu) << texteOuNull(m_saison);
    }
    if (colonneCouleurs()) {
        sql += ", COULEURS_DISPO = ?";
        valeurs << texteOuNull(autresCouleursPourBase());
    }
    if (colonneStocks()) {
        sql += ", STOCK_COULEURS = ?";
        valeurs << texteOuNull(stocksPourBase());
    }
    if (colonneGenre()) {
        sql += ", GENRE = ?";
        valeurs << texteOuNull(m_genre);
    }
    valeurs << m_id;
    const bool ok = executer(q, sql + " WHERE ID_PRODUIT = ?", valeurs);

    if (ok && db.commit())
        return true;
    remplirErreur(erreur, q);
    db.rollback();
    return false;
}

// DELETE : les lignes de CONTENIR suivent par ON DELETE CASCADE
bool Produit::supprimer(int id, QString *erreur)
{
    QSqlQuery q;
    if (executer(q, "DELETE FROM PRODUIT WHERE ID_PRODUIT = ?", {id}))
        return true;
    remplirErreur(erreur, q);
    return false;
}

// READ : renvoie un QSqlQueryModel (à utiliser avec un QTableView) ; l'appelant en est propriétaire
QSqlQueryModel *Produit::afficher()
{
    auto *model = new QSqlQueryModel();
    model->setQuery("SELECT ID_PRODUIT, NOM, CATEGORIE, MATIERE, COULEUR, PRIX, TAILLE, QUANTITE "
                    "FROM PRODUIT ORDER BY ID_PRODUIT DESC");
    const QStringList titres = {"ID", "Nom", "Catégorie", "Matière", "Couleur", "Prix pièce",
                                "Composition", "Paquets en stock"};
    for (int i = 0; i < titres.size(); ++i)
        model->setHeaderData(i, Qt::Horizontal, titres[i]);
    return model;
}

// READ : tous les paquets, les plus récents d'abord
QList<Produit> Produit::lister(QString *erreur)
{
    QList<Produit> liste;

    QSqlQuery q;
    if (!executer(q, QString("SELECT %1 FROM PRODUIT ORDER BY ID_PRODUIT DESC").arg(colonnes()))) {
        remplirErreur(erreur, q);
        return liste;
    }
    while (q.next()) {
        Produit p;
        p.lireLigne(q);   // lit aussi la composition (colonne TAILLE)
        liste.append(p);
    }
    return liste;
}

// READ : un seul paquet avec sa composition
bool Produit::charger(int id, QString *erreur)
{
    QSqlQuery q;
    if (!executer(q, QString("SELECT %1 FROM PRODUIT WHERE ID_PRODUIT = ?").arg(colonnes()), {id})) {
        remplirErreur(erreur, q);
        return false;
    }
    if (!q.next()) {
        if (erreur)
            *erreur = "Ce produit n'existe plus.";
        return false;
    }
    lireLigne(q);   // lit aussi la composition (colonne TAILLE)
    return true;
}

// Prochain identifiant (même calcul que dans ajouter()), affiché dans l'en-tête du formulaire
int Produit::prochainId()
{
    QSqlQuery q;
    if (executer(q, "SELECT NVL(MAX(ID_PRODUIT), 0) + 1 FROM PRODUIT") && q.next())
        return q.value(0).toInt();
    return 1;
}

// Catégories déjà utilisées : une nouvelle catégorie est enregistrée dans CATEGORIE avec le produit,
// puis elle revient ici automatiquement à l'ouverture suivante du formulaire
QStringList Produit::listerCategories()
{
    QStringList liste;
    QSqlQuery q;
    if (executer(q, "SELECT DISTINCT CATEGORIE FROM PRODUIT WHERE CATEGORIE IS NOT NULL ORDER BY 1"))
        while (q.next())
            liste << q.value(0).toString();
    return liste;
}

// Matières déjà utilisées (même principe que les catégories)
QStringList Produit::listerMatieres()
{
    QStringList liste;
    QSqlQuery q;
    if (executer(q, "SELECT DISTINCT MATIERE FROM PRODUIT WHERE MATIERE IS NOT NULL ORDER BY 1"))
        while (q.next())
            liste << q.value(0).toString();
    return liste;
}

// Types de tissu déjà utilisés (même principe)
QStringList Produit::listerTypesTissu()
{
    QStringList liste;
    QSqlQuery q;
    if (colonnesIa() && executer(q, "SELECT DISTINCT TYPE_TISSU FROM PRODUIT WHERE TYPE_TISSU IS NOT NULL ORDER BY 1"))
        while (q.next())
            liste << q.value(0).toString();
    return liste;
}

// Liste des fournisseurs, pour choisir ID_FOURNISSEUR dans le formulaire (clé étrangère)
QList<QPair<int, QString>> Produit::listerFournisseurs()
{
    // Selon la version de la table FOURNISSEUR, le nom est dans NOM_SOCIETE ou dans NOM
    QList<QPair<int, QString>> liste;
    QSqlQuery q;
    // on regarde les colonnes de la table (sans requête qui échoue) : une seule fois
    static const QString colonneNom =
        QSqlDatabase::database().record("FOURNISSEUR").contains("NOM_SOCIETE") ? "NOM_SOCIETE" : "NOM";
    if (executer(q, "SELECT ID_FOURNISSEUR, " + colonneNom + " FROM FOURNISSEUR ORDER BY 2"))
        while (q.next())
            liste.append({q.value(0).toInt(), q.value(1).toString()});
    return liste;
}

QString Produit::nomFournisseur(int idFournisseur)
{
    for (const auto &f : listerFournisseurs())
        if (f.first == idFournisseur)
            return f.second;
    return QString();
}

// Ventes : quantités vendues par produit, lues dans les lignes de commande (table CONTENIR)
// Sert au tri "Plus vendus" (et plus tard aux tendances)
QMap<int, int> Produit::ventesParProduit()
{
    QMap<int, int> ventes;
    QSqlQuery q;
    if (executer(q, "SELECT ID_PRODUIT, SUM(QUANTITE) FROM CONTENIR GROUP BY ID_PRODUIT"))
        while (q.next())
            ventes[q.value(0).toInt()] = q.value(1).toInt();
    return ventes;
}

// TENDANCES : ce qui se vend le plus, d'après les commandes (les commandes annulées ne comptent pas).
// Deux sources possibles, selon la façon dont le module Commandes enregistre les ventes :
//   1) la table d'association CONTENIR (ID_COMMANDE, ID_PRODUIT, QUANTITE) reliée à PRODUIT ;
//   2) sinon, la colonne COMMANDE.PRODUITS : "ART-005|Robe · Lin|1|189.000;ART-008|Pull · Laine|1|120.000"
// Les ventes sont ensuite regroupées en C++ en 3 classements (articles, matières, couleurs).
Produit::Tendances Produit::tendances()
{
    Tendances t;
    QMap<QString, int> articles, matieres, couleurs;
    QMap<QString, QString> codes;   // nom de couleur -> code hexadécimal
    QSet<QString> commandes;

    auto compter = [&](const QString &categorie, const QString &matiere, const QString &couleurBase, int n) {
        if (n <= 0)
            return;
        Produit p;
        p.lireCouleurDeBase(couleurBase);
        t.totalPieces += n;
        articles[matiere.isEmpty() ? categorie : categorie + " · " + matiere] += n;
        if (!matiere.isEmpty())
            matieres[matiere] += n;
        if (!p.couleur().isEmpty()) {
            couleurs[p.couleur()] += n;
            codes[p.couleur()] = p.codeAffiche();
        }
    };

    // ---------- Source 1 : CONTENIR ----------
    QSqlQuery q;
    const QString select = "SELECT P.CATEGORIE, P.MATIERE, P.COULEUR, C.QUANTITE, C.ID_COMMANDE "
                           "FROM CONTENIR C JOIN PRODUIT P ON P.ID_PRODUIT = C.ID_PRODUIT ";
    bool ok = executer(q, select + "JOIN COMMANDE CM ON CM.ID = C.ID_COMMANDE "
                                   "WHERE NVL(UPPER(CM.STATUT), ' ') NOT LIKE 'ANNUL%'");
    if (!ok)   // table COMMANDE différente : on garde au moins les lignes de CONTENIR
        ok = executer(q, select);
    QString erreurContenir;
    if (ok) {
        while (q.next()) {
            compter(q.value(0).toString(), q.value(1).toString(), q.value(2).toString(), q.value(3).toInt());
            commandes.insert(q.value(4).toString());
        }
        t.source = "CONTENIR";
    } else {
        remplirErreur(&erreurContenir, q);
    }

    // ---------- Source 2 : COMMANDE.PRODUITS (si CONTENIR est vide ou absente) ----------
    if (t.totalPieces == 0) {
        // pour retrouver la couleur d'un article vendu à partir de son libellé
        QMap<QString, Produit> parLibelle;
        for (const Produit &p : lister()) {
            parLibelle.insert(p.nom().toLower(), p);
            parLibelle.insert((p.categorie() + " · " + p.matiere()).toLower(), p);
        }
        QSqlQuery qc;
        if (executer(qc, "SELECT ID, PRODUITS, STATUT FROM COMMANDE WHERE PRODUITS IS NOT NULL")) {
            while (qc.next()) {
                if (qc.value(2).toString().toUpper().startsWith("ANNUL"))
                    continue;
                bool trouve = false;
                const QStringList lignes = qc.value(1).toString().split(';', Qt::SkipEmptyParts);
                for (const QString &ligne : lignes) {
                    const QStringList champs = ligne.split('|');
                    if (champs.size() < 3)
                        continue;
                    const QString libelle = champs[1].trimmed();
                    const int n = champs[2].trimmed().toInt();
                    QString categorie = libelle.section(" · ", 0, 0).trimmed();
                    QString matiere = libelle.contains(" · ") ? libelle.section(" · ", 1, 1).trimmed() : QString();
                    QString couleur;
                    if (parLibelle.contains(libelle.toLower())) {
                        const Produit &p = parLibelle[libelle.toLower()];
                        categorie = p.categorie();
                        matiere = p.matiere();
                        couleur = p.couleurPourBase();
                    }
                    compter(categorie, matiere, couleur, n);
                    trouve = true;
                }
                if (trouve)
                    commandes.insert(qc.value(0).toString());
            }
            if (t.totalPieces > 0)
                t.source = "COMMANDE";
        } else if (!ok) {
            t.erreur = erreurContenir;   // aucune des deux sources n'est lisible
            return t;
        }
    }
    t.commandes = commandes.size();

    // Classement du plus vendu au moins vendu
    auto classer = [&codes](const QMap<QString, int> &m) {
        QList<Stat> liste;
        for (auto it = m.constBegin(); it != m.constEnd(); ++it)
            liste.append({it.key(), it.value(), codes.value(it.key())});
        std::stable_sort(liste.begin(), liste.end(),
                         [](const Stat &a, const Stat &b) { return a.ventes > b.ventes; });
        return liste;
    };
    t.articles = classer(articles);
    t.matieres = classer(matieres);
    t.couleurs = classer(couleurs);
    return t;
}


// =============================================================================
//  MÉTIER INNOVANT : IA QUI DÉTECTE LA SAISON
//  (système expert sur les textiles + apprentissage sur les paquets déjà enregistrés)
// =============================================================================

const QStringList Produit::SAISONS = {"Printemps", "Ete", "Automne", "Hiver"};
const QStringList Produit::GENRES = {"Femme", "Homme", "Mixte", "Enfant"};

bool Produit::baseAvecGenre()
{
    return colonneGenre();
}

// Genre d'un article d'après sa catégorie et son nom (sans la colonne GENRE, ou quand on crée l'article)
QString Produit::deduireGenre(const QString &categorie, const QString &nom)
{
    QString t = (categorie + " " + nom).toLower();
    t.replace(QChar(0xE9), 'e').replace(QChar(0xE8), 'e').replace(QChar(0xEA), 'e');
    for (const char *mot : {"enfant", "bebe", "fille ", "garcon", "kids"})
        if (t.contains(mot))
            return "Enfant";
    for (const char *mot : {"homme", "costume", "cravate", "jebba", "jebbah", "kachabia", "chechia"})
        if (t.contains(mot))
            return "Homme";
    for (const char *mot : {"femme", "robe", "jupe", "kaftan", "caftan", "blouse", "abaya", "tunique", "fouta",
                            "legging", "corsage", "top "})
        if (t.contains(mot))
            return "Femme";
    return "Mixte";
}

namespace fichier_produit_produit_cpp {

struct Connaissance { const char *nom; double chaleur; const char *pourquoi; };

// Indice de chaleur des matières (fibres) : 0 = très léger / respirant, 10 = très chaud
const Connaissance MATIERES[] = {
    {"lin", 1.5, "fibre très respirante"},         {"soie", 3.0, "fibre fine et légère"},
    {"satin", 3.0, "fibre lisse et fraîche"},       {"viscose", 3.5, "fibre fluide et légère"},
    {"coton", 4.5, "fibre polyvalente"},            {"polyester", 5.0, "fibre synthétique polyvalente"},
    {"denim", 6.0, "toile épaisse"},                {"jean", 6.0, "toile épaisse"},
    {"cuir", 7.5, "matière coupe-vent"},            {"daim", 7.0, "matière chaude et épaisse"},
    {"velours", 7.5, "fibre épaisse et chaude"},    {"laine", 9.0, "fibre isolante"},
    {"mohair", 9.0, "fibre très isolante"},         {"alpaga", 9.5, "fibre très isolante"},
    {"cachemire", 9.5, "fibre très chaude"},        {"polaire", 9.0, "matière isolante"},
    {"fourrure", 10.0, "matière très chaude"}};

// Indice de chaleur des types de tissu (tissage / tricot)
const Connaissance TISSUS[] = {
    {"mousseline", 1.5, "tissu transparent et aérien"}, {"voile", 1.5, "tissu très léger"},
    {"gaze", 1.5, "tissu très léger"},                 {"dentelle", 3.0, "tissu ajouré"},
    {"popeline", 3.5, "tissage fin et léger"},          {"toile", 3.5, "tissage simple et aéré"},
    {"crepe", 4.0, "tissu fluide"},                     {"satin", 4.0, "tissage lisse"},
    {"jersey", 4.5, "maille fine"},                     {"serge", 5.5, "tissage serré"},
    {"gabardine", 6.0, "tissage serré et dense"},       {"maille", 7.0, "tricot qui garde la chaleur"},
    {"velours cotele", 7.5, "tissu côtelé épais"},      {"velours", 7.5, "tissu épais à poils"},
    {"molleton", 8.0, "tissu gratté chaud"},            {"tweed", 8.5, "tissu de laine épais"},
    {"drap de laine", 9.0, "tissu de laine dense"},     {"polaire", 9.0, "tissu isolant"}};

// Indice de chaleur des coupes (catégories de vêtements)
const Connaissance COUPES[] = {
    {"debardeur", 1.0, "coupe sans manches"},   {"short", 1.0, "coupe courte"},
    {"maillot", 1.0, "tenue de plage"},         {"t-shirt", 2.5, "coupe légère"},
    {"robe", 3.5, "coupe aérée"},               {"kaftan", 4.0, "coupe ample traditionnelle"},
    {"jupe", 4.0, "coupe aérée"},               {"chemise", 4.0, "coupe légère"},
    {"blouse", 3.5, "coupe légère"},            {"pantalon", 5.0, "coupe couvrante"},
    {"jebba", 4.5, "coupe traditionnelle"},     {"gilet", 6.5, "pièce à superposer"},
    {"veste", 6.5, "pièce de dessus"},          {"blazer", 6.0, "pièce de dessus"},
    {"sweat", 7.0, "coupe molletonnée"},        {"pull", 8.0, "coupe chaude"},
    {"cardigan", 7.5, "pièce chaude"},          {"burnous", 9.0, "pièce d'hiver traditionnelle"},
    {"manteau", 9.0, "pièce d'hiver"},          {"doudoune", 10.0, "pièce d'hiver"}};

// Centre de chaque saison sur l'échelle de chaleur (même ordre que Produit::SAISONS)
const double CENTRES[] = {4.0, 2.0, 6.0, 8.5};
const double SIGMA = 1.4;   // largeur de la cloche

// "Velours Côtelé" -> "velours cotele"
QString normaliser_produit(const QString &texte)
{
    QString r;
    for (const QChar ch : texte.normalized(QString::NormalizationForm_D))
        if (ch.category() != QChar::Mark_NonSpacing)
            r += ch;
    return r.toLower().simplified();
}

// Cherche la valeur exacte, sinon un mot connu contenu dans le texte (ex : "laine mérinos" -> laine).
// Les noms les plus longs sont testés d'abord ("velours cotele" avant "velours").
template <size_t N>
const Connaissance *chercher(const Connaissance (&table)[N], const QString &texte)
{
    const QString t = normaliser_produit(texte);
    if (t.isEmpty())
        return nullptr;
    for (const Connaissance &c : table)
        if (t == QLatin1String(c.nom))
            return &c;
    const Connaissance *trouve = nullptr;
    for (const Connaissance &c : table) {
        const QString nom = QLatin1String(c.nom);
        if (t.contains(nom) && (!trouve || nom.size() > int(qstrlen(trouve->nom))))
            trouve = &c;
    }
    return trouve;
}

QString chiffre(double v)
{
    return QString::number(v, 'f', 1);
}

} // namespace

QString Produit::nomSaison(const QString &code)
{
    if (code == "Ete")
        return QStringLiteral("Été");
    return code;
}

QStringList Produit::tissusConnus()
{
    return {"Mousseline", "Voile", "Dentelle", "Popeline", "Toile", "Crêpe", "Jersey", "Satin", "Sergé",
            "Gabardine", "Maille", "Velours côtelé", "Molleton", "Tweed", "Drap de laine"};
}

PredictionSaison Produit::predireSaison(const QString &matiere, const QString &typeTissu,
                                         const QString &categorie, const QString &couleurHex,
                                         const QList<Produit> &historique, int idIgnore)
{
    PredictionSaison res;
    for (const QString &s : SAISONS)
        res.pourcentages[s] = 0;

    // ---------- 1) Système expert : indice de chaleur pondéré ----------
    double somme = 0, poids = 0;
    auto ajouter = [&](const Connaissance *c, double w, const QString &quoi, const QString &valeur) {
        if (!c) {
            if (!valeur.trimmed().isEmpty())
                res.raisons << QString("%1 « %2 » inconnu(e) de l'IA : non pris(e) en compte").arg(quoi, valeur);
            return;
        }
        somme += c->chaleur * w;
        poids += w;
        res.raisons << QString("%1 %2 : %3 (chaleur %4/10)")
                           .arg(quoi, valeur.trimmed(), QString::fromUtf8(c->pourquoi), chiffre(c->chaleur));
    };
    ajouter(chercher(MATIERES, matiere), 0.45, "Matière", matiere);
    ajouter(chercher(TISSUS, typeTissu), 0.30, "Tissu", typeTissu);
    ajouter(chercher(COUPES, categorie), 0.15, "Coupe", categorie);

    // Couleur : une teinte claire paraît plus légère, une teinte foncée plus chaude
    double bonusPrintemps = 1, bonusAutomne = 1;
    const QColor c(couleurHex.trimmed());
    static const QRegularExpression hex("^#([0-9A-Fa-f]{3}|[0-9A-Fa-f]{6})$");
    if (c.isValid() && hex.match(couleurHex.trimmed()).hasMatch()) {
        const int clarte = c.lightness();          // 0..255
        const int sat = c.hsvSaturation();        // 0..255
        const int teinte = c.hsvHue();            // 0..359, -1 = gris
        const double chaleur = 1.0 + (255 - clarte) / 255.0 * 8.0;
        somme += chaleur * 0.10;
        poids += 0.10;
        QString ton = clarte > 190 ? "teinte claire" : (clarte < 80 ? "teinte foncée" : "teinte moyenne");
        if (teinte >= 15 && teinte <= 45 && sat > 90 && c.value() < 210) {
            bonusAutomne = 1.25;   // tons terre : rouille, camel, moutarde
            ton = "ton terre (typique de l'automne)";
        } else if (clarte > 170 && sat > 35 && sat < 150) {
            bonusPrintemps = 1.25;   // tons pastel
            ton = "ton pastel (typique du printemps)";
        }
        res.raisons << QString("Couleur %1 : %2").arg(c.name().toUpper(), ton);
    }

    QMap<QString, double> expert;
    if (poids > 0) {
        res.indiceChaleur = somme / poids;
        double total = 0;
        for (int i = 0; i < SAISONS.size(); ++i) {
            const double d = res.indiceChaleur - CENTRES[i];
            double v = qExp(-(d * d) / (2 * SIGMA * SIGMA));
            if (SAISONS[i] == "Printemps")
                v *= bonusPrintemps;
            if (SAISONS[i] == "Automne")
                v *= bonusAutomne;
            expert[SAISONS[i]] = v;
            total += v;
        }
        for (const QString &s : SAISONS)
            expert[s] /= total;
    }

    // ---------- 2) Apprentissage : articles similaires déjà classés ----------
    QMap<QString, double> votes;
    QMap<QString, int> nbParSaison;
    double totalVotes = 0;
    const QString m = normaliser_produit(matiere), t = normaliser_produit(typeTissu), k = normaliser_produit(categorie);
    for (const Produit &p : historique) {
        // seules les saisons enregistrées en base servent d'exemples (pas celles recalculées par l'IA)
        if (p.id() == idIgnore || p.saison().isEmpty() || p.saisonCalculee())
            continue;
        double sim = 0;
        if (!m.isEmpty() && normaliser_produit(p.matiere()) == m)
            sim += 0.5;
        if (!t.isEmpty() && normaliser_produit(p.typeTissu()) == t)
            sim += 0.3;
        if (!k.isEmpty() && normaliser_produit(p.categorie()) == k)
            sim += 0.2;
        if (sim < 0.5)   // il faut au moins la même matière, ou le même tissu + la même coupe
            continue;
        votes[p.saison()] += sim;
        nbParSaison[p.saison()] += 1;
        totalVotes += sim;
        ++res.voisins;
    }

    QMap<QString, double> melange;
    if (poids == 0 && totalVotes == 0)
        return res;   // rien de connu : saison à définir

    const double alpha = totalVotes == 0 ? 0 : (poids == 0 ? 1.0 : qMin(0.4, 0.1 * res.voisins));
    for (const QString &s : SAISONS)
        melange[s] = (1 - alpha) * expert.value(s, 0) + alpha * (totalVotes > 0 ? votes.value(s, 0) / totalVotes : 0);

    if (res.voisins > 0) {
        QStringList detail;
        for (const QString &s : SAISONS)
            if (nbParSaison.value(s, 0) > 0)
                detail << QString("%1 %2").arg(nbParSaison.value(s)).arg(nomSaison(s));
        res.raisons << QString("Apprentissage : %1 article(s) similaire(s) en base (%2), poids %3 %")
                           .arg(res.voisins).arg(detail.join(", ")).arg(qRound(alpha * 100));
    }

    QString meilleure;
    for (const QString &s : SAISONS) {
        res.pourcentages[s] = melange[s] * 100.0;
        if (meilleure.isEmpty() || melange[s] > melange[meilleure])
            meilleure = s;
    }
    res.saison = meilleure;
    res.confiance = res.pourcentages[meilleure];
    if (res.indiceChaleur >= 0)
        res.raisons.prepend(QString("Indice de chaleur : %1 / 10").arg(chiffre(res.indiceChaleur)));
    return res;
}

// Ordre du catalogue : Printemps, Été, Automne, Hiver, puis les paquets dont la saison est à définir
void Produit::trierParSaison(QList<Produit> &liste)
{
    auto rang = [](const Produit &p) {
        const int i = SAISONS.indexOf(p.saison());
        return i < 0 ? 99 : i;
    };
    std::stable_sort(liste.begin(), liste.end(), [&](const Produit &a, const Produit &b) { return rang(a) < rang(b); });
}


// =============================================================================
//  MÉTIER : PRÉ-FACTURE D'UN PAQUET
//  Détail taille par taille, nombre de paquets, total HT, TVA, timbre fiscal, total TTC
// =============================================================================

// Facture pro forma : une ligne par couleur voulue, avec le prix et la composition de CETTE couleur
Produit::FactureProForma Produit::factureProForma(const QMap<QString, int> &paquetsParCouleur, bool avecTva) const
{
    FactureProForma f;
    f.date = QDate::currentDate();
    f.validite = f.date.addDays(15);
    f.numero = QString("PF-%1-%2").arg(f.date.toString("yyyyMMdd")).arg(m_id, 4, 10, QChar('0'));
    for (const Couleur &c : couleursDisponibles()) {
        int paquets = 0;
        for (auto it = paquetsParCouleur.constBegin(); it != paquetsParCouleur.constEnd(); ++it)
            if (it.key().compare(c.second, Qt::CaseInsensitive) == 0)
                paquets = it.value();
        if (paquets <= 0)
            continue;
        const StockCouleur s = stockCouleur(c.second);
        LigneFacture l;
        l.couleur = c;
        l.composition = s.composition;
        l.piecesParPaquet = s.totalPieces();
        l.prixPiece = s.prixPiece;
        l.prixPaquet = s.prixPaquet();
        l.paquets = paquets;
        l.stockDisponible = s.paquets;
        l.montant = l.prixPaquet * paquets;
        f.lignes.append(l);
        f.totalPaquets += paquets;
        f.totalPieces += paquets * l.piecesParPaquet;
        f.totalHt += l.montant;
    }
    f.avecTva = avecTva;
    f.tva = avecTva ? f.totalHt * TAUX_TVA : 0;
    f.timbre = avecTva && f.totalHt > 0 ? TIMBRE_FISCAL : 0;
    f.totalTtc = f.totalHt + f.tva + f.timbre;
    f.fournisseur = nomFournisseur(m_idFournisseur);
    return f;
}

// =============================================================================
//  MÉTIER : DEMANDE DE PRODUCTION
// =============================================================================

const QStringList Produit::PRIORITES = {"Normale", "Urgente", "Faible"};

// Texte court de la notification (la cloche n'affiche qu'une ligne)
QString Produit::DemandeProduction::resume() const
{
    QStringList couleurs;
    for (const BesoinCouleur &b : besoins)
        couleurs << QString("%1 %2").arg(b.couleur.first).arg(b.paquets);
    QString texte = QString("%1 paquet(s), %2 pièces · %3 · pour le %4")
                        .arg(totalPaquets).arg(totalPieces).arg(couleurs.join(", "), dateSouhaitee.toString("dd/MM/yyyy"));
    if (!note.isEmpty())
        texte += " · " + note;
    return texte;
}

int Produit::BesoinCouleur::piecesParPaquet() const
{
    return piecesDe(composition);
}

// Proposition : chaque couleur est complétée jusqu'à "objectif" paquets en stock
// (rien à produire pour une couleur qui a déjà assez de paquets)
QList<Produit::BesoinCouleur> Produit::besoinsProposes(int objectif) const
{
    QList<BesoinCouleur> liste;
    for (const Couleur &c : couleursDisponibles()) {
        const StockCouleur s = stockCouleur(c.second);
        BesoinCouleur b;
        b.couleur = c;
        b.stockActuel = s.paquets;
        b.paquets = qMax(0, objectif - s.paquets);
        b.composition = s.composition;
        liste.append(b);
    }
    return liste;
}

// Demande prête à imprimer : seulement les couleurs à produire, totaux par taille
Produit::DemandeProduction Produit::demandeProduction(const QList<BesoinCouleur> &besoins,
                                                      const QDate &dateSouhaitee, const QString &priorite,
                                                      const QString &note) const
{
    DemandeProduction d;
    d.date = QDate::currentDate();
    d.dateSouhaitee = dateSouhaitee;
    d.numero = QString("DP-%1-%2").arg(d.date.toString("yyyyMMdd")).arg(m_id, 4, 10, QChar('0'));
    d.priorite = PRIORITES.contains(priorite) ? priorite : PRIORITES.first();
    d.note = note.trimmed();
    for (const BesoinCouleur &b : besoins) {
        if (b.paquets <= 0 || b.piecesParPaquet() <= 0)
            continue;
        d.besoins.append(b);
        d.totalPaquets += b.paquets;
        d.totalPieces += b.pieces();
        for (auto it = b.composition.constBegin(); it != b.composition.constEnd(); ++it)
            if (it.value() > 0)
                d.piecesParTaille[it.key()] += it.value() * b.paquets;
    }
    return d;
}

// =============================================================================
//  MÉTIER INNOVANT : IA DE RECOLORATION
//  Une seule photo par article ; les autres couleurs sont fabriquées à partir d'elle.
//  Étape 1 (preparerPhoto, une fois) : segmentation article / fond + statistiques de l'article.
//  Étape 2 (recolorer, à chaque couleur) : transfert de couleur qui garde plis, ombres et texture.
// =============================================================================
namespace fichier_produit_produit_cpp {

// Luminosité perçue d'un pixel (0..1)
inline double luminance(QRgb c)
{
    return (0.299 * qRed(c) + 0.587 * qGreen(c) + 0.114 * qBlue(c)) / 255.0;
}

// Distance (au carré) entre deux couleurs
inline int distance2(QRgb a, QRgb b)
{
    const int dr = qRed(a) - qRed(b), dg = qGreen(a) - qGreen(b), db = qBlue(a) - qBlue(b);
    return dr * dr + dg * dg + db * db;
}

// Flou "boîte" séparable (rayon r) : adoucit les contours du masque
void adoucir(QVector<float> &m, int w, int h, int r)
{
    QVector<float> tmp(m.size());
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float s = 0;
            int n = 0;
            for (int k = qMax(0, x - r); k <= qMin(w - 1, x + r); ++k, ++n)
                s += m[y * w + k];
            tmp[y * w + x] = s / n;
        }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float s = 0;
            int n = 0;
            for (int k = qMax(0, y - r); k <= qMin(h - 1, y + r); ++k, ++n)
                s += tmp[k * w + x];
            m[y * w + x] = s / n;
        }
}

} // namespace

PhotoIa Produit::preparerPhoto(const QImage &source, int tailleMax)
{
    PhotoIa res;
    if (source.isNull())
        return res;
    QImage img = source.convertToFormat(QImage::Format_ARGB32);
    if (qMax(img.width(), img.height()) > tailleMax)
        img = img.scaled(tailleMax, tailleMax, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    const int w = img.width(), h = img.height(), n = w * h;
    res.image = img;

    auto pixel = [&](int i) { return reinterpret_cast<const QRgb *>(img.constScanLine(i / w))[i % w]; };
    auto transparent = [&](int i) { return qAlpha(pixel(i)) < 128; };

    // ---- 1) Couleur du fond : médiane des pixels opaques du bord de la photo ----
    QVector<int> bord;
    for (int x = 0; x < w; ++x)
        bord << x << (h - 1) * w + x;
    for (int y = 1; y < h - 1; ++y)
        bord << y * w << y * w + w - 1;
    QVector<int> rs, gs, bs;
    for (int i : bord)
        if (!transparent(i)) {
            rs << qRed(pixel(i));
            gs << qGreen(pixel(i));
            bs << qBlue(pixel(i));
        }
    // Moins de 10 % du bord opaque = photo détourée (PNG transparent) : la transparence suffit
    const bool fondColore = rs.size() > bord.size() / 10;
    QRgb refFond = qRgb(255, 255, 255);
    if (fondColore) {
        auto mediane = [](QVector<int> v) {
            std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
            return v[v.size() / 2];
        };
        refFond = qRgb(mediane(rs), mediane(gs), mediane(bs));
    }

    // ---- 2) Croissance de région : le fond part des bords et avance de proche en proche ----
    //      un voisin fait partie du fond s'il ressemble à la couleur du fond ET au pixel d'à côté
    //      (le contour de l'article, même clair sur fond clair, arrête la progression)
    const int TOL_FOND = 62 * 62, TOL_PAS = 13 * 13;
    QVector<quint8> fond(n, 0);
    QVector<int> file;
    file.reserve(n / 4);
    auto essayer = [&](int i, int depuis) {
        if (fond[i])
            return;
        const QRgb c = pixel(i);
        bool ok = qAlpha(c) < 128;   // zone transparente = fond
        if (!ok && fondColore && distance2(c, refFond) < TOL_FOND)
            ok = depuis < 0 || transparent(depuis) || distance2(c, pixel(depuis)) < TOL_PAS;
        if (ok) {
            fond[i] = 1;
            file << i;
        }
    };
    for (int i : bord)
        essayer(i, -1);
    for (int k = 0; k < file.size(); ++k) {
        const int i = file[k], x = i % w, y = i / w;
        if (x > 0) essayer(i - 1, i);
        if (x < w - 1) essayer(i + 1, i);
        if (y > 0) essayer(i - w, i);
        if (y < h - 1) essayer(i + w, i);
    }

    int nbFond = 0;
    for (quint8 f : fond)
        nbFond += f;
    res.masque = QVector<float>(n);
    if (nbFond > n * 0.97 && fondColore) {
        // l'article a "fui" dans le fond (même couleur sans contour) : on garde ce qui diffère du fond
        for (int i = 0; i < n; ++i)
            res.masque[i] = (!transparent(i) && distance2(pixel(i), refFond) > 28 * 28) ? 1.f : 0.f;
    } else if (nbFond < n * 0.03) {
        // presque pas de fond : gros plan, toute la photo est l'article
        for (int i = 0; i < n; ++i)
            res.masque[i] = transparent(i) ? 0.f : 1.f;
    } else {
        for (int i = 0; i < n; ++i)
            res.masque[i] = fond[i] ? 0.f : 1.f;
    }
    adoucir(res.masque, w, h, qMax(1, qMax(w, h) / 450));   // contours doux (anti-crénelage)

    // ---- 3) Statistiques de l'article : luminosité moyenne, écart-type, couleur dominante ----
    double somme = 0, somme2 = 0, poids = 0;
    QVector<int> histo(4096, 0);
    for (int i = 0; i < n; ++i) {
        const float a = res.masque[i];
        if (a <= 0.f)
            continue;
        const QRgb c = pixel(i);
        const double l = luminance(c);
        somme += a * l;
        somme2 += a * l * l;
        poids += a;
        if (a > 0.9f)
            ++histo[(qRed(c) >> 4) << 8 | (qGreen(c) >> 4) << 4 | (qBlue(c) >> 4)];
    }
    res.partArticle = poids / n;
    if (poids > 0) {
        res.luminanceMoyenne = somme / poids;
        res.luminanceEcart = qSqrt(qMax(0.0, somme2 / poids - res.luminanceMoyenne * res.luminanceMoyenne));
        // couleur dominante : la "case" de couleur la plus remplie (cube RVB découpé en 16 x 16 x 16)
        const int mode = int(std::max_element(histo.begin(), histo.end()) - histo.begin());
        long r = 0, g = 0, b = 0, k = 0;
        for (int i = 0; i < n; ++i) {
            const QRgb c = pixel(i);
            if (res.masque[i] > 0.9f && ((qRed(c) >> 4) << 8 | (qGreen(c) >> 4) << 4 | (qBlue(c) >> 4)) == mode) {
                r += qRed(c); g += qGreen(c); b += qBlue(c); ++k;
            }
        }
        if (k > 0)
            res.couleurDetectee = QColor(int(r / k), int(g / k), int(b / k));
    }
    return res;
}

QImage Produit::recolorer(const PhotoIa &photo, const QColor &cible)
{
    if (!photo.estValide() || !cible.isValid() || photo.partArticle <= 0)
        return photo.image;

    float teinte, saturation, clarte;
    cible.toHsl().getHslF(&teinte, &saturation, &clarte);
    if (teinte < 0)   // gris, noir, blanc : pas de teinte
        teinte = 0;
    // blanc pur / noir pur : on garde un peu de marge pour que la texture du tissu reste visible
    clarte = qBound(0.11f, clarte, 0.92f);

    // Luminosité : moyenne de l'article -> clarté de la couleur choisie ; les écarts (plis, ombres)
    // sont gardés, étirés du côté clair et du côté sombre pour ne jamais dépasser le noir ou le blanc.
    const double lm = qBound(0.03, photo.luminanceMoyenne, 0.97);
    const double contraste = qBound(1.0, 0.11 / qMax(0.01, photo.luminanceEcart), 2.0);   // article très uni
    const double penteClair = qBound(0.35, (1.0 - clarte) / (1.0 - lm), 1.6) * contraste;
    const double penteSombre = qBound(0.35, clarte / lm, 1.6) * contraste;

    QImage res = photo.image.copy();
    const int w = res.width(), h = res.height();
    for (int y = 0; y < h; ++y) {
        QRgb *ligne = reinterpret_cast<QRgb *>(res.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const float a = photo.masque[y * w + x];
            if (a <= 0.002f)
                continue;
            const QRgb s = ligne[x];
            const double d = luminance(s) - lm;
            const double l = qBound(0.0, clarte + d * (d > 0 ? penteClair : penteSombre), 1.0);
            // saturation un peu réduite dans les reflets et les ombres profondes (rendu plus naturel)
            const double sat = saturation * (1.0 - 0.5 * qPow(qAbs(2.0 * l - 1.0), 4));
            const QColor nc = QColor::fromHslF(teinte, float(sat), float(l));
            ligne[x] = qRgba(qRound(qRed(s) * (1 - a) + nc.red() * a), qRound(qGreen(s) * (1 - a) + nc.green() * a),
                             qRound(qBlue(s) * (1 - a) + nc.blue() * a), qAlpha(s));
        }
    }
    return res;
}

// #############################################################################
//  DEVIS : table DEVIS, confirmation -> commande, ventes, fabrication (COMMANDE.A_FABRIQUER)
// #############################################################################
#ifdef AVEC_COMMANDE
const QStringList Devis::STATUTS = {"Brouillon", "Envoyé", "Confirmé", "Refusé"};
#endif

namespace fichier_produit_produit_cpp {

QVariant texteOuNullDv(const QString &t)
{
    return t.trimmed().isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(t.trimmed());
}

// "XS:2,S:2" <-> composition (la virgule : le point-virgule sépare les lignes)
QString compoEnTexte(const QMap<QString, int> &c)
{
    QStringList l;
    for (const QString &t : Produit::TAILLES)
        if (c.value(t, 0) > 0) l << QString("%1:%2").arg(t).arg(c.value(t));
    for (auto it = c.cbegin(); it != c.cend(); ++it)   // tailles inconnues (au cas où)
        if (!Produit::TAILLES.contains(it.key()) && it.value() > 0) l << QString("%1:%2").arg(it.key()).arg(it.value());
    return l.join(',');
}

QMap<QString, int> lireCompo(const QString &texte)
{
    QMap<QString, int> c;
    for (const QString &p : QString(texte).replace(';', ',').split(',', Qt::SkipEmptyParts)) {
        const QString t = p.section(':', 0, 0).trimmed();
        const int n = p.section(':', 1).trimmed().toInt();
        if (!t.isEmpty() && n > 0) c[t] = n;
    }
    return c;
}

QString propre(QString t)   // pas de séparateurs dans un champ texte
{
    return t.remove('|').remove(';').trimmed();
}

QString dtDv(double v) { return QLocale(QLocale::French).toString(v, 'f', 3); }

QString etatDe(const QString &texte)   // COMMANDE.A_FABRIQUER -> "A", "F" ou ""
{
    bool aFaire = false, enCours = false;
    for (const QString &partie : texte.split(';', Qt::SkipEmptyParts)) {
        const QString e = partie.section('|', 5, 5);
        if (e == "A" || e.isEmpty()) aFaire = true;
        else if (e == "F") enCours = true;
    }
    return aFaire ? QString("A") : enCours ? QString("F") : QString();
}

bool colonneExiste(const QString &table, const QString &colonne)
{
    QSqlQuery q;
    q.prepare("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = ? AND COLUMN_NAME = ?");
    q.addBindValue(table);
    q.addBindValue(colonne);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

} // namespace

#ifdef AVEC_COMMANDE   // devis -> commande -> fabrication : seulement avec le module Commande
// =============================================================================
//  LIGNES ET CALCULS
// =============================================================================
int LigneDevis::piecesParPaquet() const
{
    int n = 0;
    for (int v : composition) n += v;
    return n;
}

int ArticleAFabriquer::pieces() const
{
    int n = 0;
    for (int v : composition) n += v;
    return n * paquets;
}

double Devis::sousTotal() const
{
    double s = 0;
    for (const LigneDevis &l : lignes) s += l.montant();
    return s;
}

double Devis::montantRemise() const
{
    const double brut = sousTotal();
    const double r = remiseEnPourcent ? brut * qBound(0.0, remise, 100.0) / 100.0 : qBound(0.0, remise, brut);
    return qRound64(r * 1000.0) / 1000.0;   // au millime
}

double Devis::remisePourcent() const
{
    if (remiseEnPourcent) return qBound(0.0, remise, 100.0);
    const double brut = sousTotal();
    return brut > 0 ? qBound(0.0, montantRemise() * 100.0 / brut, 100.0) : 0.0;
}

double Devis::total() const
{
    return qRound64((sousTotal() - montantRemise()) * 1000.0) / 1000.0;
}

int Devis::totalPaquets() const
{
    int n = 0;
    for (const LigneDevis &l : lignes) n += l.paquets;
    return n;
}

int Devis::totalPieces() const
{
    int n = 0;
    for (const LigneDevis &l : lignes) n += l.paquets * l.piecesParPaquet();
    return n;
}

QString Devis::verifier() const
{
    if (idClient.isEmpty() && client.trimmed().isEmpty()) return "Choisissez le client du devis.";
    if (lignes.isEmpty()) return "Ajoutez au moins un article au devis.";
    for (const LigneDevis &l : lignes) {
        if (l.idProduit <= 0) return "Choisissez le produit de chaque ligne.";
        if (l.paquets <= 0) return QString("Indiquez le nombre de paquets de « %1 ».").arg(l.produit);
        if (l.piecesParPaquet() <= 0) return QString("Le paquet de « %1 » ne contient aucune pièce.").arg(l.produit);
    }
    if (remise < 0) return "La remise ne peut pas être négative.";
    if (remiseEnPourcent && remise > 100) return "La remise ne peut pas dépasser 100 %.";
    if (!remiseEnPourcent && remise > sousTotal() + 0.0005) return "La remise ne peut pas dépasser le sous-total.";
    static const QRegularExpression reMail("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$");
    if (!email.trimmed().isEmpty() && !reMail.match(email.trimmed()).hasMatch())
        return "L'adresse e-mail du client n'est pas valide.";
    if (dateLivraison.isValid() && date.isValid() && dateLivraison < date.date())
        return "La date de livraison souhaitée doit être après la date du devis.";
    if (texteLignes(lignes).size() > 4000) return "Trop d'articles dans un seul devis (faites-en deux).";
    return QString();
}

QString Devis::resumeArticles() const
{
    QStringList l;
    for (const LigneDevis &x : lignes)
        l << QString("%1 (%2) ×%3").arg(x.produit.isEmpty() ? QString("PRD-%1").arg(x.idProduit) : x.produit,
                                         x.couleurNom).arg(x.paquets);
    return l.join(", ");
}

// "idProduit|#CODE|nom|paquets|prix pièce|XS:2,S:2;..."
QString Devis::texteLignes(const QList<LigneDevis> &lignes)
{
    QStringList l;
    for (const LigneDevis &x : lignes)
        l << QStringList{QString::number(x.idProduit), x.couleurCode.toUpper(), propre(x.couleurNom),
                         QString::number(x.paquets), QString::number(x.prixPiece, 'f', 3), compoEnTexte(x.composition)}
                 .join('|');
    return l.join(';');
}

QList<LigneDevis> Devis::lireLignes(const QString &texte)
{
    QList<LigneDevis> lignes;
    for (const QString &partie : texte.split(';', Qt::SkipEmptyParts)) {
        const QStringList c = partie.split('|');
        if (c.size() < 6) continue;
        LigneDevis l;
        l.idProduit = c[0].toInt();
        l.couleurCode = c[1].trimmed();
        l.couleurNom = c[2].trimmed();
        l.paquets = c[3].toInt();
        l.prixPiece = c[4].toDouble();
        l.composition = lireCompo(c[5]);
        if (l.idProduit > 0) lignes << l;
    }
    return lignes;
}

// =============================================================================
//  BASE : table DEVIS + COMMANDE.A_FABRIQUER (créées toutes seules au démarrage)
// =============================================================================
bool Devis::preparerBase(QString *erreur)
{
    static bool fait = false;
    if (fait) return true;
    if (!QSqlDatabase::database().isOpen()) {
        if (erreur) *erreur = "Base non connectée.";
        return false;
    }
    fait = true;
    bool ok = true;
    QSqlQuery q;
    if (!q.exec("SELECT NUMERO FROM DEVIS WHERE 1 = 0")) {
        QSqlQuery c;
        ok = c.exec("CREATE TABLE DEVIS ("
                    " NUMERO         VARCHAR2(20)  CONSTRAINT PK_DEVIS PRIMARY KEY,"
                    " ID_CLIENT      VARCHAR2(10)  CONSTRAINT FK_DEVIS_CLIENT REFERENCES CLIENTS (ID) ON DELETE SET NULL,"
                    " CLIENT         VARCHAR2(150) NOT NULL,"
                    " EMAIL          VARCHAR2(100),"
                    " TEL            VARCHAR2(20),"
                    " ADRESSE        VARCHAR2(250),"
                    " DATE_DEVIS     DATE          DEFAULT SYSDATE NOT NULL,"
                    " VALIDITE       DATE,"
                    " DATE_LIVRAISON DATE,"
                    " LIGNES         VARCHAR2(4000) NOT NULL,"
                    " REMISE         NUMBER(12,3)  DEFAULT 0 NOT NULL,"
                    " REMISE_TYPE    VARCHAR2(2)   DEFAULT '%' NOT NULL,"
                    " TOTAL          NUMBER(12,3)  DEFAULT 0 NOT NULL,"
                    " NOTE           VARCHAR2(400),"
                    " STATUT         VARCHAR2(20)  DEFAULT 'Brouillon' NOT NULL,"
                    " CANAL          VARCHAR2(20),"
                    " DATE_REPONSE   DATE,"
                    " ID_COMMANDE    VARCHAR2(30),"
                    " CONSTRAINT CK_DEVIS_REMISE CHECK (REMISE >= 0),"
                    " CONSTRAINT CK_DEVIS_TYPE CHECK (REMISE_TYPE IN ('%', 'DT')),"
                    " CONSTRAINT CK_DEVIS_STATUT CHECK (STATUT IN ('Brouillon', UNISTR('Envoy\\00E9'),"
                    "   UNISTR('Confirm\\00E9'), UNISTR('Refus\\00E9'))))");
        if (!ok) {
            if (erreur) *erreur = c.lastError().text();
            qWarning("DEVIS : %s", qPrintable(c.lastError().text()));
        }
    }
    if (!colonneExiste("COMMANDE", "A_FABRIQUER")) {
        QSqlQuery c;
        if (!c.exec("ALTER TABLE COMMANDE ADD (A_FABRIQUER VARCHAR2(1000))")) {
            ok = false;
            if (erreur) *erreur = c.lastError().text();
            qWarning("COMMANDE.A_FABRIQUER : %s", qPrintable(c.lastError().text()));
        }
    }
    return ok;
}

QString Devis::prochainNumero()
{
    QSqlQuery q;
    int n = 1;
    if (q.exec("SELECT NVL(MAX(TO_NUMBER(SUBSTR(NUMERO, 4))), 0) + 1 FROM DEVIS "
               "WHERE REGEXP_LIKE(NUMERO, '^DV-[0-9]+$')") && q.next())
        n = q.value(0).toInt();
    return QString("DV-%1").arg(n, 3, 10, QChar('0'));
}

// =============================================================================
//  CRUD
// =============================================================================
bool Devis::enregistrer(QString *erreur)
{
    const QString regle = verifier();
    if (!regle.isEmpty()) {
        if (erreur) *erreur = regle;
        return false;
    }
    if (statut == "Confirmé" || statut == "Refusé") {
        if (erreur) *erreur = QString("Ce devis est %1 : il ne peut plus être modifié.").arg(statut.toLower());
        return false;
    }
    if (!date.isValid()) date = QDateTime::currentDateTime();
    if (!validite.isValid()) validite = date.date().addDays(JOURS_VALIDITE);
    if (numero.isEmpty()) numero = prochainNumero();

    QSqlQuery existe;
    existe.prepare("SELECT STATUT FROM DEVIS WHERE NUMERO = ?");
    existe.addBindValue(numero);
    const bool dejaLa = existe.exec() && existe.next();
    if (dejaLa) {
        const QString s = existe.value(0).toString();
        if (s == "Confirmé" || s == "Refusé") {
            if (erreur) *erreur = QString("Le devis %1 est déjà %2.").arg(numero, s.toLower());
            return false;
        }
    }

    QSqlQuery q;
    if (dejaLa)
        q.prepare("UPDATE DEVIS SET ID_CLIENT = ?, CLIENT = ?, EMAIL = ?, TEL = ?, ADRESSE = ?, "
                  "DATE_DEVIS = TO_DATE(?, 'YYYY-MM-DD HH24:MI:SS'), VALIDITE = TO_DATE(?, 'YYYY-MM-DD'), "
                  "DATE_LIVRAISON = TO_DATE(?, 'YYYY-MM-DD'), LIGNES = ?, REMISE = ?, REMISE_TYPE = ?, TOTAL = ?, "
                  "NOTE = ?, STATUT = ? WHERE NUMERO = ?");
    else
        q.prepare("INSERT INTO DEVIS (ID_CLIENT, CLIENT, EMAIL, TEL, ADRESSE, DATE_DEVIS, VALIDITE, DATE_LIVRAISON, "
                  "LIGNES, REMISE, REMISE_TYPE, TOTAL, NOTE, STATUT, NUMERO) VALUES (?, ?, ?, ?, ?, "
                  "TO_DATE(?, 'YYYY-MM-DD HH24:MI:SS'), TO_DATE(?, 'YYYY-MM-DD'), TO_DATE(?, 'YYYY-MM-DD'), "
                  "?, ?, ?, ?, ?, ?, ?)");
    q.addBindValue(texteOuNullDv(idClient));
    q.addBindValue(client.trimmed().left(150));
    q.addBindValue(texteOuNullDv(email.left(100)));
    q.addBindValue(texteOuNullDv(tel.left(20)));
    q.addBindValue(texteOuNullDv(adresse.left(250)));
    q.addBindValue(date.toString("yyyy-MM-dd HH:mm:ss"));
    q.addBindValue(validite.toString("yyyy-MM-dd"));
    q.addBindValue(dateLivraison.isValid() ? QVariant(dateLivraison.toString("yyyy-MM-dd"))
                                           : QVariant(QMetaType::fromType<QString>()));
    q.addBindValue(texteLignes(lignes));
    q.addBindValue(remise);
    q.addBindValue(remiseEnPourcent ? QString("%") : QString("DT"));
    q.addBindValue(total());
    q.addBindValue(texteOuNullDv(note.left(400)));
    q.addBindValue(statut);
    q.addBindValue(numero);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}

namespace fichier_produit_produit_cpp {
const char *const SELECT_DEVIS =
    "SELECT NUMERO, ID_CLIENT, CLIENT, EMAIL, TEL, ADRESSE, TO_CHAR(DATE_DEVIS, 'YYYY-MM-DD HH24:MI:SS'), "
    "VALIDITE, DATE_LIVRAISON, LIGNES, REMISE, REMISE_TYPE, NOTE, STATUT, CANAL, "
    "TO_CHAR(DATE_REPONSE, 'YYYY-MM-DD HH24:MI:SS'), ID_COMMANDE FROM DEVIS";

Devis lireDevis(const QSqlQuery &q)
{
    Devis d;
    d.numero = q.value(0).toString();
    d.idClient = q.value(1).toString();
    d.client = q.value(2).toString();
    d.email = q.value(3).toString();
    d.tel = q.value(4).toString();
    d.adresse = q.value(5).toString();
    d.date = QDateTime::fromString(q.value(6).toString(), "yyyy-MM-dd HH:mm:ss");
    d.validite = q.value(7).toDate();
    d.dateLivraison = q.value(8).toDate();
    d.lignes = Devis::lireLignes(q.value(9).toString());
    d.remise = q.value(10).toDouble();
    d.remiseEnPourcent = q.value(11).toString() != "DT";
    d.note = q.value(12).toString();
    d.statut = q.value(13).toString();
    d.canal = q.value(14).toString();
    d.dateReponse = QDateTime::fromString(q.value(15).toString(), "yyyy-MM-dd HH:mm:ss");
    d.idCommande = q.value(16).toString();
    return d;
}
} // namespace

bool Devis::charger(const QString &num)
{
    QSqlQuery q;
    q.prepare(QString(SELECT_DEVIS) + " WHERE NUMERO = ?");
    q.addBindValue(num);
    if (!q.exec() || !q.next()) return false;
    *this = lireDevis(q);
    completerLignes();
    return true;
}

QList<Devis> Devis::lister()
{
    QList<Devis> liste;
    QSqlQuery q;
    if (!q.exec(QString(SELECT_DEVIS) + " ORDER BY DATE_DEVIS DESC, NUMERO DESC")) return liste;
    QHash<int, Produit> cache;
    while (q.next()) {
        Devis d = lireDevis(q);
        for (LigneDevis &l : d.lignes) {
            if (!cache.contains(l.idProduit)) {
                Produit p;
                p.charger(l.idProduit);
                cache.insert(l.idProduit, p);
            }
            l.produit = cache[l.idProduit].nom();
        }
        liste << d;
    }
    return liste;
}

bool Devis::supprimer(const QString &num, QString *erreur)
{
    Devis d;
    if (!d.charger(num)) {
        if (erreur) *erreur = "Devis introuvable.";
        return false;
    }
    if (d.statut == "Confirmé") {
        if (erreur) *erreur = QString("Le devis %1 est devenu la commande %2 : il reste dans l'historique.")
                                  .arg(num, d.idCommande);
        return false;
    }
    QSqlQuery q;
    q.prepare("DELETE FROM DEVIS WHERE NUMERO = ?");
    q.addBindValue(num);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}

void Devis::completerLignes()
{
    QHash<int, Produit> cache;
    for (LigneDevis &l : lignes) {
        if (!cache.contains(l.idProduit)) {
            Produit p;
            p.charger(l.idProduit);
            cache.insert(l.idProduit, p);
        }
        const Produit &p = cache[l.idProduit];
        if (p.id() == 0) {
            l.produit = QString("Produit supprimé (PRD-%1)").arg(l.idProduit);
            continue;
        }
        l.produit = p.nom();
        l.categorie = p.categorie();
        l.matiere = p.matiere();
        l.typeTissu = p.typeTissu();
        l.saison = p.saison();
        l.image = p.image();
        l.stock = p.stockCouleur(l.couleurCode).paquets;
    }
}

// =============================================================================
//  CLIENTS
// =============================================================================
QList<ClientDevis> Devis::clients()
{
    QList<ClientDevis> liste;
    QSqlQuery q;
    if (q.exec("SELECT ID, NOM, EMAIL, TEL, VILLE FROM CLIENTS ORDER BY NOM"))
        while (q.next())
            liste << ClientDevis{q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                                 q.value(3).toString(), q.value(4).toString()};
    return liste;
}

ClientDevis Devis::infosClient(const QString &id)
{
    QSqlQuery q;
    q.prepare("SELECT ID, NOM, EMAIL, TEL, VILLE FROM CLIENTS WHERE ID = ?");
    q.addBindValue(id);
    if (q.exec() && q.next())
        return ClientDevis{q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                           q.value(3).toString(), q.value(4).toString()};
    return ClientDevis();
}

// =============================================================================
//  RÉPONSE DU CLIENT
// =============================================================================
bool Devis::marquerEnvoye(const QString &num)
{
    QSqlQuery q;
    q.prepare("UPDATE DEVIS SET STATUT = ? WHERE NUMERO = ? AND STATUT = 'Brouillon'");
    q.addBindValue(QString("Envoyé"));
    q.addBindValue(num);
    return q.exec();
}

bool Devis::refuser(const QString &num, const QString &canalReponse, QString *erreur)
{
    Devis d;
    if (!d.charger(num)) {
        if (erreur) *erreur = "Devis introuvable.";
        return false;
    }
    if (d.statut == "Confirmé") {
        if (erreur) *erreur = QString("Ce devis est déjà confirmé (commande %1).").arg(d.idCommande);
        return false;
    }
    if (d.statut == "Refusé") return true;
    QSqlQuery q;
    q.prepare("UPDATE DEVIS SET STATUT = ?, CANAL = ?, DATE_REPONSE = SYSDATE WHERE NUMERO = ?");
    q.addBindValue(QString("Refusé"));
    q.addBindValue(canalReponse.left(20));
    q.addBindValue(num);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}

QString Devis::devisDeCommande(const QString &idCommande)
{
    QSqlQuery q;
    q.prepare("SELECT NUMERO FROM DEVIS WHERE ID_COMMANDE = ?");
    q.addBindValue(idCommande);
    return q.exec() && q.next() ? q.value(0).toString() : QString();
}

// Le devis devient une commande.
//  1) stock de chaque couleur : ce qui est en stock est pris, ce qui manque est « à fabriquer »
//  2) la commande est créée (Commande::ajouter) : client, articles, remise du devis, adresse, livreur
//  3) le stock de chaque couleur est corrigé (la commande ne connaît que le total du produit)
bool Devis::confirmer(const QString &num, const QString &canalReponse, QString *idCommandeCree, QString *erreur)
{
    Devis d;
    if (!d.charger(num)) {
        if (erreur) *erreur = "Devis introuvable.";
        return false;
    }
    if (d.statut == "Confirmé") {                       // déjà fait (double clic sur le lien...)
        if (idCommandeCree) *idCommandeCree = d.idCommande;
        return true;
    }
    if (d.statut == "Refusé") {
        if (erreur) *erreur = "Ce devis a été refusé : faites un nouveau devis.";
        return false;
    }
    if (d.lignes.isEmpty()) {
        if (erreur) *erreur = "Ce devis n'a aucun article.";
        return false;
    }
    if (d.expire() && canalReponse == "Lien") {        // la boutique peut encore confirmer par téléphone
        if (erreur) *erreur = QString("Ce devis n'est plus valable depuis le %1 : contactez Dar el San3aa.")
                                  .arg(d.validite.toString("dd/MM/yyyy"));
        return false;
    }

    // ---- 1) stock couleur par couleur ----
    QHash<int, Produit> produits;
    QMap<int, QMap<QString, int>> dispo;               // produit -> couleur ("" = stock commun) -> paquets
    for (const LigneDevis &l : d.lignes) {
        if (produits.contains(l.idProduit)) continue;
        Produit p;
        if (!p.charger(l.idProduit)) {
            if (erreur) *erreur = QString("Le produit PRD-%1 n'existe plus.").arg(l.idProduit);
            return false;
        }
        produits.insert(l.idProduit, p);
        QMap<QString, int> m;
        if (p.stockParCouleur())
            for (const Produit::StockCouleur &s : p.stocksCouleurs()) m[s.code.toUpper()] = s.paquets;
        else
            m[QString()] = p.stockPaquets();
        dispo[l.idProduit] = m;
    }
    QList<ArticleAFabriquer> manques;
    QMap<int, int> manqueParProduit;
    QMap<int, QMap<QString, int>> prisParCouleur;      // pour corriger STOCK_COULEURS
    for (const LigneDevis &l : d.lignes) {
        const Produit &p = produits[l.idProduit];
        const QString cle = p.stockParCouleur() ? l.couleurCode.toUpper() : QString();
        int &enStock = dispo[l.idProduit][cle];
        const int pris = qMin(enStock, l.paquets);
        enStock -= pris;
        prisParCouleur[l.idProduit][cle] += pris;
        const int manque = l.paquets - pris;
        if (manque > 0) {
            ArticleAFabriquer a;
            a.idProduit = l.idProduit;
            a.produit = l.produit;
            a.couleurNom = l.couleurNom;
            a.couleurCode = l.couleurCode.toUpper();
            a.paquets = manque;
            a.composition = l.composition;
            manques << a;
            manqueParProduit[l.idProduit] += manque;
        }
    }

    // ---- 2) la commande (une ligne par produit : CONTENIR a une ligne par produit) ----
    Commande c;
    c.setId(Commande::prochainNumero());
    c.setClient(d.idClient, d.client);
    c.setDate(QDate::currentDate());
    c.setStatut("Préparation");
    c.setPaiement("En attente");
    QVector<LigneCommande> lignes;
    QMap<int, int> index;
    for (const LigneDevis &l : d.lignes) {
        if (!index.contains(l.idProduit)) {
            LigneCommande lc;
            lc.idProduit = l.idProduit;
            lc.nom = l.produit;
            lc.composition = l.composition;
            index[l.idProduit] = lignes.size();
            lignes << lc;
        }
        LigneCommande &lc = lignes[index[l.idProduit]];
        const double montantAvant = lc.prix * lc.quantite;
        lc.quantite += l.paquets;
        lc.prix = (montantAvant + l.montant()) / lc.quantite;   // prix moyen d'un paquet (couleurs au prix différent)
    }
    c.setLignes(lignes);
    c.setRemiseImposee(qRound(d.remisePourcent() * 100.0) / 100.0);   // la remise du devis (NUMBER(5,2))
    QString adresse = d.adresse.trimmed();
    if (adresse.isEmpty()) adresse = infosClient(d.idClient).ville.trimmed();
    if (adresse.isEmpty()) adresse = "À préciser";
    QDate livraison = d.dateLivraison;
    const QDate auPlusTot = QDate::currentDate().addDays(manques.isEmpty() ? 2 : 7);   // fabrication : une semaine
    if (!livraison.isValid() || livraison < QDate::currentDate()) livraison = auPlusTot;
    const LivreurPropose livreur = Commande::livreurAutomatique(adresse, livraison);
    c.setLivraison(adresse, livreur.id, livreur.nom, livraison, "Planifiée");

    // les paquets qui manquent sont réservés d'avance : la commande peut les « retirer » sans stock négatif
    auto changerQuantite = [](int idProduit, int delta) {
        QSqlQuery q;
        q.prepare("UPDATE PRODUIT SET QUANTITE = GREATEST(QUANTITE + ?, 0) WHERE ID_PRODUIT = ?");
        q.addBindValue(delta);
        q.addBindValue(idProduit);
        return q.exec();
    };
    for (auto it = manqueParProduit.cbegin(); it != manqueParProduit.cend(); ++it) changerQuantite(it.key(), it.value());
    QString err;
    if (!c.ajouter(&err)) {
        for (auto it = manqueParProduit.cbegin(); it != manqueParProduit.cend(); ++it) changerQuantite(it.key(), -it.value());
        if (erreur) *erreur = "La commande n'a pas pu être créée : " + err;
        return false;
    }
    const QString idCmd = c.getId();

    // ---- 3) stock de chaque couleur : on retire ce qui a été pris dans CETTE couleur ----
    for (auto it = produits.cbegin(); it != produits.cend(); ++it) {
        const Produit &avant = it.value();
        if (!avant.stockParCouleur()) continue;
        QList<Produit::StockCouleur> stocks = avant.stocksCouleurs();
        for (Produit::StockCouleur &s : stocks)
            s.paquets = qMax(0, s.paquets - prisParCouleur[it.key()].value(s.code.toUpper()));
        Produit apres;
        if (!apres.charger(it.key())) continue;
        int total = 0;
        for (const Produit::StockCouleur &s : stocks) total += s.paquets;
        if (total == apres.stockPaquets()) {
            apres.setStocksCouleurs(stocks);
            apres.modifier();
        }
    }

    // ---- 4) ce qui manque : à fabriquer ; le devis est confirmé ----
    if (!manques.isEmpty()) Fabrication::enregistrer(idCmd, manques);
    QSqlQuery q;
    q.prepare("UPDATE DEVIS SET STATUT = ?, CANAL = ?, DATE_REPONSE = SYSDATE, ID_COMMANDE = ? WHERE NUMERO = ?");
    q.addBindValue(QString("Confirmé"));
    q.addBindValue(canalReponse.left(20));
    q.addBindValue(idCmd);
    q.addBindValue(num);
    q.exec();

    const QString par = canalReponse == "Lien" ? QString("par le client (lien de l'e-mail)")
                                               : QString("par %1").arg(canalReponse.toLower());
    Commande::journaliser(idCmd, "Devis", QString("Commande créée à partir du devis %1, confirmé %2").arg(num, par));
    if (manques.isEmpty())
        Commande::journaliser(idCmd, "Stock", "Stock vérifié : tous les paquets sont en stock (bon de livraison prêt)");
    else
        Commande::journaliser(idCmd, "Stock", "Stock insuffisant : " + Fabrication::resume(manques) + " à fabriquer");
    if (idCommandeCree) *idCommandeCree = idCmd;
    return true;
}

// =============================================================================
//  VENTES : un devis et / ou sa commande, et l'étape atteinte
// =============================================================================
QList<Vente> Devis::ventes()
{
    const QLocale fr(QLocale::French);
    struct Cmd { QString idClient, client, statut, paiement, aFabriquer; QDate date; double montant = 0, remise = 0; };
    QMap<QString, Cmd> commandes;
    QSqlQuery q;
    if (q.exec("SELECT ID, ID_CLIENT, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, MONTANT, NVL(REMISE, 0), A_FABRIQUER FROM COMMANDE"))
        while (q.next())
            commandes.insert(q.value(0).toString(),
                             Cmd{q.value(1).toString(), q.value(2).toString(), q.value(4).toString(), q.value(5).toString(),
                                 q.value(8).toString(), q.value(3).toDate(), q.value(6).toDouble(), q.value(7).toDouble()});
    auto etatFabrication = [](const QString &texte) {
        if (texte.trimmed().isEmpty()) return QString();
        const QString e = etatDe(texte);
        return e.isEmpty() ? QString("P") : e;
    };
    auto remplirCommande = [&](Vente &v) {
        const Cmd c = commandes.value(v.idCommande);
        v.statutCommande = c.statut;
        v.paiement = c.paiement;
        v.dateCommande = c.date;
        v.fabrication = c.statut == "Annulée" ? QString() : etatFabrication(c.aFabriquer);
        if (v.client.isEmpty()) v.client = c.client;
        if (v.idClient.isEmpty()) v.idClient = c.idClient;
    };

    QList<Vente> liste;
    QSet<QString> vues;
    for (const Devis &d : lister()) {
        Vente v;
        v.devis = d.numero;
        v.statutDevis = d.statutAffiche();
        v.canal = d.canal;
        v.dateDevis = d.date;
        v.idClient = d.idClient;
        v.client = d.client;
        v.brut = d.sousTotal();
        v.montantRemise = d.montantRemise();
        v.total = d.total();
        if (v.montantRemise > 0)
            v.remise = d.remiseEnPourcent ? fr.toString(d.remise, 'f', d.remise == qRound(d.remise) ? 0 : 2) + " %"
                                          : fr.toString(d.remise, 'f', 3) + " DT";
        for (const LigneDevis &l : d.lignes)
            v.calcul << QString("%1 (%2) : %3 × %4 = %5 DT").arg(l.produit, l.couleurNom).arg(l.paquets)
                            .arg(dtDv(l.prixPaquet()), dtDv(l.montant()));
        if (!d.idCommande.isEmpty() && commandes.contains(d.idCommande)) {
            v.idCommande = d.idCommande;
            remplirCommande(v);
            vues.insert(d.idCommande);
        }
        liste << v;
    }
    for (auto it = commandes.cbegin(); it != commandes.cend(); ++it) {   // commandes passées sans devis
        if (vues.contains(it.key())) continue;
        Vente v;
        v.idCommande = it.key();
        remplirCommande(v);
        v.total = it->montant;
        v.brut = it->remise > 0 && it->remise < 100 ? qRound64(it->montant * 100.0 / (100.0 - it->remise) * 1000.0) / 1000.0
                                                    : it->montant;
        v.montantRemise = v.brut - v.total;
        if (it->remise > 0) v.remise = fr.toString(it->remise, 'f', it->remise == qRound(it->remise) ? 0 : 2) + " %";
        liste << v;
    }
    std::stable_sort(liste.begin(), liste.end(), [](const Vente &a, const Vente &b) { return a.date() > b.date(); });
    return liste;
}

// =============================================================================
//  PAGE WEB DU DEVIS (lien de l'e-mail) : le client confirme ou refuse sur son téléphone
// =============================================================================
QString Devis::pageWeb(const Devis &d, const QString &lienAction, const QString &message)
{
    const QLocale fr(QLocale::French);
    QString lignesHtml;
    for (const LigneDevis &l : d.lignes) {
        const QString pastille = l.couleurCode.compare("#FFFDF8", Qt::CaseInsensitive) == 0 ? "#E4EFEA" : l.couleurCode;
        lignesHtml += QString("<div class='ligne'><div><b>%1</b><br><span class='gris'><span style='color:%2'>●</span> "
                              "%3 · %4 pièces / paquet</span></div><div class='droite'>%5 × %6 DT<br><b>%7 DT</b></div></div>")
                          .arg(l.produit.toHtmlEscaped(), pastille, l.couleurNom.toHtmlEscaped())
                          .arg(l.piecesParPaquet()).arg(l.paquets).arg(dtDv(l.prixPaquet()), dtDv(l.montant()));
    }
    QString remiseHtml;
    if (d.montantRemise() > 0)
        remiseHtml = QString("<div class='tot'><span>Remise%1</span><span class='vert'>− %2 DT</span></div>")
                         .arg(d.remiseEnPourcent ? QString(" (%1 %)").arg(fr.toString(d.remise, 'f', d.remise == qRound(d.remise) ? 0 : 2))
                                                 : QString(),
                              dtDv(d.montantRemise()));

    QString etat;
    if (d.statut == "Confirmé")
        etat = QString("<div class='ok'><svg width='18' height='18' viewBox='0 0 24 24' style='vertical-align:-3px;margin-right:8px'><path d='M4 12.5l5 5L20 6.5' fill='none' stroke='currentColor' stroke-width='3' stroke-linecap='round' stroke-linejoin='round'/></svg>Devis confirmé%1. Merci ! Votre commande <b>%2</b> est en préparation.</div>")
                   .arg(d.dateReponse.isValid() ? " le " + d.dateReponse.toString("dd/MM/yyyy à HH:mm") : QString(),
                        d.idCommande.toHtmlEscaped());
    else if (d.statut == "Refusé")
        etat = "<div class='non'>Ce devis a été refusé. Contactez-nous si vous changez d'avis.</div>";
    else if (d.expire())
        etat = QString("<div class='non'>Ce devis n'est plus valable depuis le %1. Contactez-nous pour un nouveau devis.</div>")
                   .arg(d.validite.toString("dd/MM/yyyy"));
    else
        etat = QString("<p>Valable jusqu'au <b>%1</b>. Confirmez pour lancer la commande :</p>"
                       "<button class='b oui' onclick=\"rep('confirmer')\"><svg width='18' height='18' viewBox='0 0 24 24' style='vertical-align:-3px;margin-right:8px'><path d='M4 12.5l5 5L20 6.5' fill='none' stroke='currentColor' stroke-width='3' stroke-linecap='round' stroke-linejoin='round'/></svg>Confirmer la commande</button>"
                       "<button class='b non2' onclick=\"rep('refuser')\"><svg width='16' height='16' viewBox='0 0 24 24' style='vertical-align:-2px;margin-right:8px'><path d='M6 6l12 12M18 6L6 18' fill='none' stroke='currentColor' stroke-width='3' stroke-linecap='round'/></svg>Refuser le devis</button>"
                       "<p class='gris'>Vous pouvez aussi répondre à l'e-mail ou nous appeler.</p>")
                   .arg(d.validite.toString("dd/MM/yyyy"));

    return QString(
        "<!doctype html><html lang='fr'><head><meta charset='utf-8'>"
        "<meta name='viewport' content='width=device-width,initial-scale=1'><title>Devis %1</title><style>"
        "body{margin:0;font-family:'DS Manrope';background:#FAF6EF;color:#16363A}"
        "header{background:linear-gradient(90deg,#0F6F74,#13878A);color:#fff;padding:20px 18px;border-bottom:5px solid #E2712B}"
        "h1{margin:0;font-family:'DS Playfair'; font-size:22px}main{padding:16px;max-width:620px;margin:auto}"
        ".carte{background:#fff;border:1px solid #EAE2D5;border-radius:14px;padding:14px 16px;margin-bottom:14px}"
        ".ligne{display:flex;justify-content:space-between;gap:10px;padding:10px 0;border-bottom:1px solid #EAE2D5}"
        ".droite{text-align:right;white-space:nowrap}.gris{color:#4B6461;font-size:14px}.vert{color:#13878A;font-weight:bold}"
        ".tot{display:flex;justify-content:space-between;padding:6px 0}"
        ".grand{background:#0F6F74;color:#fff;border-radius:12px;padding:14px 16px;display:flex;justify-content:space-between;"
        "font-size:20px;font-weight:bold;margin-top:8px}"
        ".b{display:block;width:100%;border:0;border-radius:12px;padding:15px;font-size:17px;font-weight:bold;margin:10px 0;cursor:pointer}"
        ".oui{background:#13878A;color:#fff}.non2{background:#fff;color:#B4432F;border:2px solid #B4432F}"
        ".ok{background:#E2EEE4;border-radius:12px;padding:14px;color:#3F7A58}"
        ".non{background:#F6E1DA;border-radius:12px;padding:14px;color:#B4432F}"
        ".msg{background:#FBEADB;border-left:4px solid #E2712B;padding:12px;border-radius:8px;margin-bottom:14px}"
        "</style></head><body><header><h1>DAR EL SAN3AA</h1>Devis %1 · %2</header><main>%3"
        "<div class='carte'><b>%4</b><br><span class='gris'>%5</span></div>"
        "<div class='carte'>%6<div class='tot'><span>Total avant remise (%7 paquet(s))</span><span>%8 DT</span></div>%9"
        "<div class='grand'><span>Total après remise</span><span>%10 DT</span></div></div>"
        "<div class='carte'>%11</div></main>"
        "<script>function rep(a){if(a=='refuser'&&!confirm('Refuser ce devis ?'))return;"
        "document.querySelectorAll('.b').forEach(function(b){b.disabled=true});"
        "fetch('%12/'+a,{method:'POST',body:a}).then(function(r){return r.text()}).then(function(t){"
        "if(t=='OK')location.href='%12?ok='+a;else{alert(t);location.reload()}})"
        ".catch(function(){alert('Connexion impossible, réessayez.');location.reload()})}</script>"
        "</body></html>")
        .arg(d.numero.toHtmlEscaped(), d.date.toString("dd/MM/yyyy HH:mm"),
             message.isEmpty() ? QString() : "<div class='msg'>" + message + "</div>",
             d.client.toHtmlEscaped(),
             QStringList{d.email, d.tel, d.adresse}.filter(QRegularExpression("\\S")).join(" · ").toHtmlEscaped(),
             lignesHtml)
        .arg(d.totalPaquets())
        .arg(dtDv(d.sousTotal()), remiseHtml, dtDv(d.total()), etat, lienAction);
}

// =============================================================================
//  FABRICATION (COMMANDE.A_FABRIQUER)
//    « idProduit|#CODE|nom|paquets|XS:2,S:2|état|idDemande;... »   état : A, F, P
// =============================================================================
QList<ArticleAFabriquer> Fabrication::articles(const QString &idCommande)
{
    QList<ArticleAFabriquer> liste;
    QSqlQuery q;
    q.prepare("SELECT A_FABRIQUER FROM COMMANDE WHERE ID = ?");
    q.addBindValue(idCommande);
    if (!q.exec() || !q.next()) return liste;
    QHash<int, QString> noms;
    for (const QString &partie : q.value(0).toString().split(';', Qt::SkipEmptyParts)) {
        const QStringList c = partie.split('|');
        if (c.size() < 6) continue;
        ArticleAFabriquer a;
        a.idProduit = c[0].toInt();
        a.couleurCode = c[1];
        a.couleurNom = c[2];
        a.paquets = c[3].toInt();
        a.composition = lireCompo(c[4]);
        a.etat = c[5].isEmpty() ? QString("A") : c[5];
        a.idDemande = c.value(6).toInt();
        if (!noms.contains(a.idProduit)) {
            Produit p;
            noms[a.idProduit] = p.charger(a.idProduit) ? p.nom() : QString("PRD-%1").arg(a.idProduit);
        }
        a.produit = noms[a.idProduit];
        if (a.idProduit > 0 && a.paquets > 0) liste << a;
    }
    return liste;
}

bool Fabrication::enregistrer(const QString &idCommande, const QList<ArticleAFabriquer> &articles)
{
    QStringList l;
    for (const ArticleAFabriquer &a : articles)
        l << QStringList{QString::number(a.idProduit), a.couleurCode.toUpper(), propre(a.couleurNom),
                         QString::number(a.paquets), compoEnTexte(a.composition), a.etat,
                         QString::number(a.idDemande)}.join('|');
    QSqlQuery q;
    q.prepare("UPDATE COMMANDE SET A_FABRIQUER = ? WHERE ID = ?");
    q.addBindValue(texteOuNullDv(l.join(';').left(1000)));
    q.addBindValue(idCommande);
    return q.exec();
}


QString Fabrication::etat(const QString &idCommande)
{
    QSqlQuery q;
    q.prepare("SELECT A_FABRIQUER FROM COMMANDE WHERE ID = ?");
    q.addBindValue(idCommande);
    if (!q.exec() || !q.next()) return QString();
    return etatDe(q.value(0).toString());
}

QMap<QString, QString> Fabrication::etats()
{
    QMap<QString, QString> m;
    QSqlQuery q;
    if (q.exec("SELECT ID, A_FABRIQUER FROM COMMANDE WHERE A_FABRIQUER IS NOT NULL AND STATUT <> UNISTR('Annul\\00E9e')"))
        while (q.next()) {
            const QString e = etatDe(q.value(1).toString());
            if (!e.isEmpty()) m[q.value(0).toString()] = e;
        }
    return m;
}

QString Fabrication::resume(const QList<ArticleAFabriquer> &articles, bool seulementAFaire)
{
    QStringList l;
    for (const ArticleAFabriquer &a : articles)
        if (!seulementAFaire || a.etat != "P")
            l << QString("%1 paquet(s) %2 (%3)").arg(a.paquets).arg(a.produit, a.couleurNom);
    return l.join(", ");
}

// « Fabriquer » (sans module Atelier) : la production est faite par la boutique elle-même.
// Les paquets qui manquaient (réservés d'avance) sont marqués « fabriqués » : ils sont dans la commande,
// et le bon de livraison peut être imprimé.
bool Fabrication::lancer(const QString &idCommande, QString *erreur)
{
    Commande c;
    if (!c.chercher(idCommande)) {
        if (erreur) *erreur = "Commande introuvable.";
        return false;
    }
    if (c.getStatut() != "Préparation") {
        if (erreur) *erreur = QString("La commande %1 est « %2 » : il n'y a plus rien à fabriquer.").arg(idCommande, c.getStatut());
        return false;
    }
    QList<ArticleAFabriquer> liste = articles(idCommande);
    QList<ArticleAFabriquer> faits;
    for (ArticleAFabriquer &a : liste) {
        if (a.etat == "P") continue;               // "A" à fabriquer, "F" ancien ordre envoyé à l'atelier
        a.etat = "P";
        faits << a;
    }
    if (faits.isEmpty()) {
        if (erreur) *erreur = "Rien à fabriquer pour cette commande.";
        return false;
    }
    enregistrer(idCommande, liste);
    Commande::journaliser(idCommande, "Fabrication", QString("Fabriqué par la boutique : %1").arg(resume(faits, false)));
    Commande::journaliser(idCommande, "Stock", "Commande complète : le bon de livraison peut être imprimé");
    return true;
}

void Fabrication::retirerStockAvance(const QList<ArticleAFabriquer> &articles)
{
    for (const ArticleAFabriquer &a : articles) {
        if (a.etat == "P") continue;                    // fabriqués : ces paquets existent vraiment
        QSqlQuery q;
        q.prepare("UPDATE PRODUIT SET QUANTITE = GREATEST(QUANTITE - ?, 0) WHERE ID_PRODUIT = ?");
        q.addBindValue(a.paquets);
        q.addBindValue(a.idProduit);
        q.exec();
    }
}

void Fabrication::commandeAnnulee(const QString &idCommande)
{
    const QList<ArticleAFabriquer> liste = articles(idCommande);
    if (liste.isEmpty()) return;
    retirerStockAvance(liste);
    QSqlQuery q;
    q.prepare("UPDATE COMMANDE SET A_FABRIQUER = NULL WHERE ID = ?");
    q.addBindValue(idCommande);
    q.exec();
    bool enCours = false;
    for (const ArticleAFabriquer &a : liste) enCours = enCours || a.etat == "F";
    Commande::journaliser(idCommande, "Atelier", enCours
        ? QString("Fabrication arrêtée pour cette commande : les ordres déjà à l'atelier rempliront le stock")
        : QString("Plus rien à fabriquer pour cette commande"));
}
#endif // AVEC_COMMANDE


// =============================================================================
//  produit/produitinterface.cpp
// =============================================================================
namespace fichier_produit_produitinterface_cpp {}
using namespace fichier_produit_produitinterface_cpp;
// =============================================================================
//  MODULE PRODUIT - partie GRAPHIQUE (interface)
//    1. outils de l'interface : couleurs, saisons, images, listes déroulantes
//    2. dessin et impression : catalogue, facture pro forma (DocumentImprimable)
//    3. éléments communs des pages : bandeau, cartes, champs, barre du bas, page d'impression
//    3b. couleurs disponibles : vignettes recolorées par l'IA, fenêtre « Ajouter une couleur »
//    4. page Produits (méthodes de MainWindow) : cartes, filtres, formulaire (stock par couleur), détail,
//       tendances, impression, facture pro forma, demande de production, passer une commande
//  La page est dessinée dans mainwindow.ui (pageProduits) : aucun autre fichier .ui.
//  La couche métier (requêtes Oracle, IA saison, tendances, stock par couleur, pro forma) est la
//  classe Produit (produit/produit.cpp).
//  Dans mainwindow.cpp il n'y a que les appels : initialiserModuleProduits(),
//  afficherProduits() dans la navigation et placerElementsProduits() au redimensionnement.
// =============================================================================
// (#include "mainwindow.h" : dans ce fichier)
// (#include "fenetres.h" : dans ce fichier)
// (#include "parametres.h" : dans ce fichier)
// (#include "langue.h" : dans ce fichier)
#include "ui_darsan3a.h"
// (#include "produit.h" : dans ce fichier)
// (#include "produitinterface.h" : dans ce fichier)
#include <QCryptographicHash>
#include <QStandardPaths>
// (#include "essayageinterface.h" : dans ce fichier)
#include <QGuiApplication>
#include <QScreen>
// (#include "dialogue.h" : dans ce fichier)

#include <climits>
#include <memory>
#include <algorithm>

#include <QApplication>
#include <QBrush>
#include <QButtonGroup>
#include <QColor>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDebug>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QScrollBar>
#include <QEvent>
#include <QSet>
#include <QShowEvent>
#include <QResizeEvent>
#include <QSpinBox>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QAbstractButton>
#include <QTimer>
#include <QStyle>
#include <QSignalBlocker>
#include <QToolButton>
#include <QTableWidget>
#include <QStandardItemModel>
#include <QSqlQueryModel>
#include <QLocale>
#include <QPageSize>
#include <QPdfWriter>
#include <QProgressBar>
#include <QTextDocument>
#include <functional>
#include <QDesktopServices>
#include <QDir>
#include <QGraphicsDropShadowEffect>
#include <QPrintDialog>
#include <QPrinter>
#include <QRadioButton>
#include <QUrl>
#include <QCheckBox>
#include <QFont>
#include <QImage>
#include <QLinearGradient>
#include <QPageLayout>
#include <QFileInfo>
#include <QAbstractSpinBox>
#include <QMouseEvent>
#include <QToolTip>
#include <QtMath>
#include <QHash>
#include <QStyleFactory>
#ifdef AVEC_COMMANDE
// (#include "commande.h" : dans ce fichier)
#endif
#include <QCoreApplication>
#include <QMenu>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <cmath>

namespace ProduitInterface {

// =============================================================================
// OUTILS DU MODULE PRODUIT
// =============================================================================

// Lit un code couleur tapé par l'utilisateur ("#13878A" ou "1A8F8A") ; invalide si incorrect
QColor lireCouleur(QString texte)
{
    texte = texte.trimmed().remove(' ');
    if (!texte.startsWith('#'))
        texte.prepend('#');
    // on accepte seulement #RGB ou #RRGGBB (chiffres hexadécimaux)
    static const QRegularExpression format("^#([0-9A-Fa-f]{3}|[0-9A-Fa-f]{6})$");
    if (!format.match(texte).hasMatch())
        return QColor();
    return QColor(texte);
}

// Reconnaît le nom d'une couleur à partir de sa teinte (cercle chromatique) et de sa luminosité.
// Ex : #152 (vert très sombre) -> "Vert foncé", #B4432F -> "Rose", #8C918A -> "Gris"
QString nomProche(const QColor &c)
{
    const int h = c.hsvHue();          // 0..359 (-1 si gris)
    const int sat = c.hsvSaturation(); // 0..255
    const int val = c.value();         // 0..255 (luminosité)

    // Couleurs sans teinte : noir, gris, blanc
    if (val < 40)
        return "Noir";
    if (sat < 35 || h < 0) {
        if (val > 225)
            return "Blanc";
        return val < 90 ? "Gris foncé" : (val > 180 ? "Gris clair" : "Gris");
    }

    QString nom;
    if (h < 15 || h >= 335) {
        if (sat < 130 && val > 190)
            return "Rose";
        nom = val < 150 ? "Bordeaux" : "Rouge";
    } else if (h >= 20 && h < 55 && sat < 120 && val > 150)
        return "Beige";
    else if (h < 40)
        nom = val < 150 ? "Marron" : "Orange";
    else if (h < 70)
        nom = "Jaune";
    else if (h < 165)
        nom = "Vert";
    else if (h < 195)
        nom = "Turquoise";
    else if (h < 255)
        nom = val < 110 ? "Bleu marine" : "Bleu";
    else if (h < 290)
        nom = "Violet";
    else
        nom = "Rose";

    if (nom == "Marron" || nom == "Bleu marine" || nom == "Bordeaux")
        return nom;
    if (val < 110)
        return nom + " foncé";
    if (sat < 110 && val > 200)
        return nom + " clair";
    return nom;
}

QString codeCouleur(const QString &nom)
{
    return Produit::codeCouleur(nom);
}

// IMAGE peut contenir un chemin complet ou juste un nom de fichier des ressources ("tile_robe.png")
QString cheminImage(const QString &image)
{
    if (image.isEmpty() || QFile::exists(image))
        return image;
    const QString ressource = ":/icons/" + image;
    return QFile::exists(ressource) ? ressource : image;
}

// ---------- Article sans fond ----------
// Le masque vient de l'IA de recoloration (Produit::preparerPhoto) : 1 = article, 0 = fond.
// On ne retire le fond que si le masque est fiable (l'article ne touche pas tous les bords, ni trop petit
// ni toute la photo) ; sinon on garde la photo telle quelle, posée en petit sur le fond uni.
QImage sansFond(const PhotoIa &ia, const QImage &img)
{
    const int w = ia.image.width(), h = ia.image.height();
    if (!ia.estValide() || img.size() != ia.image.size() || ia.masque.size() != w * h)
        return img;
    double total = 0, bord = 0;
    int nBord = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float m = ia.masque[y * w + x];
            total += m;
            if (x == 0 || y == 0 || x == w - 1 || y == h - 1) {
                bord += m;
                ++nBord;
            }
        }
    const double part = total / (w * h);
    if (part < 0.03 || part > 0.92 || (nBord && bord / nBord > 0.45))
        return img;
    QImage res = img.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < h; ++y) {
        QRgb *ligne = reinterpret_cast<QRgb *>(res.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const float m = qBound(0.0f, (ia.masque[y * w + x] - 0.15f) / 0.7f, 1.0f);
            ligne[x] = qRgba(qRed(ligne[x]), qGreen(ligne[x]), qBlue(ligne[x]), qRound(qAlpha(ligne[x]) * m));
        }
    }
    return res;
}

// partie non transparente de l'image + une petite marge
QImage recadrerSurArticle(const QImage &img)
{
    if (!img.hasAlphaChannel())
        return img;
    int x0 = img.width(), y0 = img.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *ligne = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x)
            if (qAlpha(ligne[x]) > 24) {
                x0 = qMin(x0, x); x1 = qMax(x1, x);
                y0 = qMin(y0, y); y1 = qMax(y1, y);
            }
    }
    if (x1 < x0 || y1 < y0)
        return img;
    const int m = qMax(x1 - x0, y1 - y0) / 30;
    return img.copy(QRect(QPoint(x0 - m, y0 - m), QPoint(x1 + m, y1 + m)).intersected(img.rect()));
}

// Photo sans fond, recadrée sur l'article. Faite une seule fois par photo : gardée en mémoire et dans le
// dossier cache de l'appli (le calcul n'est pas refait à chaque affichage ni au prochain lancement).
QImage articleDetoure(const QString &image)
{
    const QString chemin = cheminImage(image);
    if (chemin.isEmpty())
        return QImage();
    const QFileInfo info(chemin);
    const QString cle = chemin + "|" + QString::number(info.lastModified().toMSecsSinceEpoch()) + "|"
                        + QString::number(info.size());
    static QHash<QString, QImage> memoire;
    if (memoire.contains(cle))
        return memoire.value(cle);

    const QString dossier = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/articles_sans_fond";
    const QString fichier = dossier + "/"
                            + QString::fromLatin1(QCryptographicHash::hash(cle.toUtf8(), QCryptographicHash::Md5).toHex())
                            + ".png";
    QImage res(fichier);
    if (res.isNull()) {
        const QImage photo(chemin);
        if (photo.isNull())
            return QImage();
        if (photo.hasAlphaChannel()) {   // photo déjà détourée (PNG transparent) : gardée telle quelle
            res = recadrerSurArticle(photo.convertToFormat(QImage::Format_ARGB32));
        } else {
            const PhotoIa ia = Produit::preparerPhoto(photo, 640);
            res = recadrerSurArticle(sansFond(ia, ia.estValide() ? ia.image : photo));
        }
        if (res.isNull())
            res = photo;
        QDir().mkpath(dossier);
        res.save(fichier, "PNG");
    }
    if (memoire.size() > 300)
        memoire.clear();
    memoire.insert(cle, res);
    return res;
}

// Article centré dans la zone, en entier (jamais coupé), à « part » de la zone
void dessinerArticle(QPainter &p, const QRectF &zone, const QImage &article, double part)
{
    if (article.isNull())
        return;
    const QSizeF t = QSizeF(article.size()).scaled(zone.size() * part, Qt::KeepAspectRatio);
    // réduction faite d'abord avec une vraie moyenne des pixels : dessinée directement en tout petit,
    // la photo perdait ses couleurs (rayures en moiré, tissu clair délavé)
    const qreal r = p.device() ? p.device()->devicePixelRatioF() : 1.0;
    const QSize cible = (t * r).toSize();
    const QImage petite = cible.isValid() && cible.width() < article.width()
                              ? article.scaled(cible, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                              : article;
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(QRectF(zone.center().x() - t.width() / 2, zone.center().y() - t.height() / 2, t.width(), t.height()),
                petite, QRectF(petite.rect()));
    p.restore();
}

// Vignette d'une carte (l x h, coins du haut arrondis) : fond uni + article sans fond, en petit et centré
QPixmap vignette(const QString &chemin, int l, int h)
{
    const QImage article = articleDetoure(chemin);
    if (article.isNull())
        return QPixmap();
    const qreal r = qApp->devicePixelRatio();
    QPixmap res(qRound(l * r), qRound(h * r));
    res.setDevicePixelRatio(r);
    res.fill(Qt::transparent);
    QPainter p(&res);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath forme;
    forme.addRoundedRect(0, 0, l, h + 12, 11, 11);   // dépasse en bas : seuls les coins du haut sont ronds
    p.setClipPath(forme);
    p.fillRect(QRectF(0, 0, l, h), FOND_PHOTO);
    dessinerArticle(p, QRectF(0, 0, l, h), article, 0.84);
    return res;
}

// Texte sans accents et en minuscules : "Été" -> "ete" (la recherche ignore les accents)
QString sansAccents(const QString &texte)
{
    QString r;
    for (const QChar ch : texte.normalized(QString::NormalizationForm_D))
        if (ch.category() != QChar::Mark_NonSpacing)
            r += ch;
    return r.toLower();
}

// Sélectionne une valeur dans une liste "avec + Nouveau…" (l'ajoute si elle n'y est pas encore)
void choisirDansListe(QComboBox *liste, const QString &valeur)
{
    if (valeur.isEmpty())
        return;
    int i = liste->findText(valeur, Qt::MatchFixedString);
    if (i < 0) {
        liste->insertItem(liste->count() - 1, valeur);   // juste avant "+ Nouveau…"
        i = liste->count() - 2;
    }
    liste->setCurrentIndex(i);
    liste->setProperty("dernier", i);
}

// Liste déroulante : valeurs de base + valeurs déjà enregistrées dans Oracle + "+ Nouvelle …" en dernier.
// La nouvelle valeur est enregistrée dans la base avec le produit, puis revient toute seule dans la liste.
void preparerListe(QComboBox *liste, QStringList valeurs, const QStringList &deLaBase,
                   const QString &quoi, QWidget *page)
{
    for (const QString &v : deLaBase)
        if (!valeurs.contains(v, Qt::CaseInsensitive))
            valeurs << v;
    liste->addItems(valeurs);
    liste->addItem("+  Nouvelle " + quoi + "…");
    liste->setProperty("dernier", 0);   // pour revenir en arrière si on annule

    QObject::connect(liste, &QComboBox::activated, page, [=](int i) {
        if (i != liste->count() - 1) {
            liste->setProperty("dernier", i);
            return;
        }
        const int avant = liste->property("dernier").toInt();
        bool ok = false;
        const QString nouvelle = QInputDialog::getText(page, "Nouvelle " + quoi, "Nom de la " + quoi + " :",
                                                       QLineEdit::Normal, QString(), &ok).trimmed();
        if (!ok || nouvelle.isEmpty()) {
            liste->setCurrentIndex(avant);
            return;
        }
        if (nouvelle.size() > 50) {   // CATEGORIE et MATIERE : VARCHAR2(50)
            Fenetre::warning(page, "Nouvelle " + quoi, "50 caractères maximum.");
            liste->setCurrentIndex(avant);
            return;
        }
        choisirDansListe(liste, nouvelle);
    });
}

// =============================================================================
//  DESSIN ET IMPRESSION (catalogue, facture pro forma)
//  Chaque document dessine ses pages dans un repère fixe LARGEUR x HAUTEUR (feuille A4 à 150 ppp).
//  La classe DocumentImprimable s'occupe des sorties : aperçu, PDF, PNG et imprimante.
//  Les calculs (prix, totaux, TVA, saison) viennent de la classe Produit.
// =============================================================================

namespace dessin {

QFont police(int taillePx, bool gras)
{
    QFont f("Segoe UI");
    f.setPixelSize(taillePx);
    f.setBold(gras);
    return f;
}

// Texte coupé avec "…" s'il est trop long pour la largeur
QString couper(const QPainter &p, const QString &t, qreal largeur)
{
    return p.fontMetrics().elidedText(t, Qt::ElideRight, int(largeur));
}

QString dt(double v)
{
    return QString::number(v, 'f', 3) + " DT";
}

QColor fondSaison(const QString &)
{
    return FOND_PHOTO;   // même fond pour toutes les saisons (la saison est dans le badge)
}

QColor couleurSaison(const QString &code)
{
    for (const Saison &sa : SAISONS)
        if (sa.code == code)
            return QColor(sa.couleur);
    return GRIS;
}

// Image du produit (chemin complet ou fichier des ressources), recadrée pour remplir le rectangle.
// Sans image : le cintre gris-bleu au centre.
void dessinerPhoto(QPainter &p, const QRectF &zone, const QString &image)
{
    const QImage article = articleDetoure(image);
    if (!article.isNull()) {   // article sans fond, en entier et centré (le fond uni est déjà dessiné)
        dessinerArticle(p, zone, article, 0.86);
        return;
    }
    QPixmap cintre(":/icons/placeholder.png");
    if (!cintre.isNull()) {
        const QSizeF t = QSizeF(cintre.size()).scaled(QSizeF(zone.width() * 0.45, zone.height() * 0.45), Qt::KeepAspectRatio);
        p.drawPixmap(QRectF(zone.center().x() - t.width() / 2, zone.center().y() - t.height() / 2,
                            t.width(), t.height()), cintre, QRectF(cintre.rect()));
    }
}

// Même chose avec une image déjà chargée (ex : photo recolorée par l'IA pour une autre couleur)
void dessinerPhoto(QPainter &p, const QRectF &zone, const QImage &image)
{
    if (image.isNull()) {
        dessinerPhoto(p, zone, QString());   // le cintre
        return;
    }
    if (image.hasAlphaChannel()) {   // article sans fond : en entier, centré sur le fond uni
        dessinerArticle(p, zone, image, 0.86);
        return;
    }
    const QSizeF t = QSizeF(image.size()).scaled(zone.size(), Qt::KeepAspectRatioByExpanding);
    p.drawImage(QRectF(zone.center().x() - t.width() / 2, zone.center().y() - t.height() / 2, t.width(), t.height()),
                image, QRectF(image.rect()));
}

} // namespace dessin

// ---------- Classe de base : un document imprimable ----------

QImage DocumentImprimable::imagePage(int page, double echelle) const
{
    QImage img(qRound(LARGEUR * echelle), qRound(HAUTEUR * echelle), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::white);
    QPainter p(&img);
    p.scale(echelle, echelle);
    dessinerPage(p, page);
    p.end();
    return img;
}

bool DocumentImprimable::exporterPdf(const QString &fichier, int copies, QString *erreur) const
{
    QPdfWriter pdf(fichier);
    pdf.setTitle(titreDocument());
    pdf.setCreator("Dar el san3aa");
    pdf.setResolution(150);
    pdf.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF(0, 0, 0, 0)));
    QPainter p;
    if (!p.begin(&pdf)) {
        *erreur = "Impossible de créer le fichier PDF (est-il ouvert dans un autre programme ?).";
        return false;
    }
    dessinerToutesLesPages(p, copies, [&pdf]() { return pdf.newPage(); });
    p.end();
    return true;
}

// Un fichier PNG par page et par exemplaire : catalogue.png, ou catalogue_copie1_page2.png, ...
QStringList DocumentImprimable::exporterPng(const QString &fichier, int copies, QString *erreur) const
{
    QStringList crees;
    const QFileInfo info(fichier);
    const QString base = info.path() + "/" + info.completeBaseName();
    const int pages = nombrePages();
    for (int c = 1; c <= copies; ++c)
        for (int i = 0; i < pages; ++i) {
            QString nom = base;
            if (copies > 1)
                nom += QString("_copie%1").arg(c);
            if (pages > 1)
                nom += QString("_page%1").arg(i + 1);
            nom += ".png";
            if (!imagePage(i, 2.0).save(nom, "PNG")) {   // 2480 x 3508 px = A4 à 300 ppp
                *erreur = "Impossible d'enregistrer " + nom;
                return crees;
            }
            crees << nom;
        }
    return crees;
}

bool DocumentImprimable::imprimer(QPrinter &imprimante, int copies, QString *erreur) const
{
    imprimante.setFullPage(true);
    int boucles = copies;   // si le pilote ne sait pas faire les copies, on dessine les pages plusieurs fois
    if (imprimante.supportsMultipleCopies()) {
        imprimante.setCopyCount(copies);
        boucles = 1;
    }
    QPainter p;
    if (!p.begin(&imprimante)) {
        *erreur = "Impossible de démarrer l'impression.";
        return false;
    }
    dessinerToutesLesPages(p, boucles, [&imprimante]() { return imprimante.newPage(); });
    p.end();
    return true;
}

// Place notre repère LARGEUR x HAUTEUR sur le support (PDF, imprimante) et dessine "copies" fois
void DocumentImprimable::dessinerToutesLesPages(QPainter &p, int copies,
                                                const std::function<bool()> &nouvellePage) const
{
    const QRect support = p.viewport();
    const double e = qMin(support.width() / double(LARGEUR), support.height() / double(HAUTEUR));
    bool premiere = true;
    for (int c = 0; c < copies; ++c)
        for (int i = 0; i < nombrePages(); ++i) {
            if (!premiere && !nouvellePage())
                return;
            premiere = false;
            p.save();
            p.translate((support.width() - LARGEUR * e) / 2, (support.height() - HAUTEUR * e) / 2);
            p.scale(e, e);
            dessinerPage(p, i);
            p.restore();
        }
}

// ---------- Catalogue : 9 paquets par page A4 (3 x 3) ----------

CatalogueImprimable::CatalogueImprimable(const QList<Produit> &produits, const QString &titre)
    : m_produits(produits), m_titre(titre.isEmpty() ? QString("Catalogue des produits") : titre)
{
    for (const auto &f : Produit::listerFournisseurs())
        m_fournisseurs[f.first] = f.second;
}

void CatalogueImprimable::dessinerPage(QPainter &p, int page) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);   // PDF : toujours sur fond blanc

    // En-tête : bandeau turquoise, logo, titre
    QLinearGradient degrade(0, 0, LARGEUR, 0);
    degrade.setColorAt(0, TEAL);
    degrade.setColorAt(1, TEAL_CLAIR);
    p.fillRect(QRect(0, 0, LARGEUR, 220), degrade);
    p.fillRect(QRect(0, 220, LARGEUR, 8), ORANGE);
    QPixmap logo(":/icons/logo_blanc.png");
    if (!logo.isNull())
        p.drawPixmap(QRectF(56, 22, 226, 176), logo, QRectF(logo.rect()));
    p.setPen(Qt::white);
    p.setFont(police(54, true));
    Langue::drawText(p, QRectF(320, 40, LARGEUR - 380, 70), Qt::AlignLeft | Qt::AlignVCenter, m_titre);
    p.setFont(police(22));
    Langue::drawText(p, QRectF(320, 112, LARGEUR - 380, 34), Qt::AlignLeft | Qt::AlignVCenter,
               "Dar el san3aa  ·  Atelier de confection — vente en paquets XS → XXL");
    p.setFont(police(19));
    p.setPen(QColor(255, 255, 255, 215));
    Langue::drawText(p, QRectF(320, 150, LARGEUR - 380, 30), Qt::AlignLeft | Qt::AlignVCenter,
               QString("Édité le %1   ·   %2 paquet(s)   ·   prix en dinars tunisiens (DT)")
                   .arg(QDate::currentDate().toString("dd/MM/yyyy")).arg(m_produits.size()));

    // Grille de 3 x 3 cartes
    const qreal marge = 60, ecart = 28, haut = 270, bas = HAUTEUR - 110;
    const qreal lCarte = (LARGEUR - 2 * marge - 2 * ecart) / 3.0;
    const qreal hCarte = (bas - haut - 2 * ecart) / 3.0;
    const int debut = page * PAR_PAGE;
    for (int i = 0; i < PAR_PAGE && debut + i < m_produits.size(); ++i)
        dessinerCarte(p, QRectF(marge + (i % 3) * (lCarte + ecart), haut + (i / 3) * (hCarte + ecart), lCarte, hCarte),
                      m_produits[debut + i]);
    if (m_produits.isEmpty()) {
        p.setPen(GRIS);
        p.setFont(police(26));
        Langue::drawText(p, QRectF(0, haut, LARGEUR, 200), Qt::AlignCenter, "Aucun paquet à afficher.");
    }

    // Pied de page
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(marge, HAUTEUR - 80), QPointF(LARGEUR - marge, HAUTEUR - 80));
    p.setFont(police(18));
    p.setPen(GRIS);
    Langue::drawText(p, QRectF(marge, HAUTEUR - 74, 700, 50), Qt::AlignLeft | Qt::AlignVCenter,
               "Dar el san3aa — Connecter • Produire • Réussir");
    Langue::drawText(p, QRectF(LARGEUR - marge - 300, HAUTEUR - 74, 300, 50), Qt::AlignRight | Qt::AlignVCenter,
               QString("Page %1 / %2").arg(page + 1).arg(nombrePages()));
    p.restore();
}

void CatalogueImprimable::dessinerCarte(QPainter &p, const QRectF &r, const Produit &prod) const
{
    using namespace dessin;
    p.save();
    QPainterPath forme;
    forme.addRoundedRect(r, 18, 18);
    p.fillPath(forme, Qt::white);
    p.setPen(QPen(BORD, 2));
    p.drawPath(forme);

    // Photo : le haut de la carte, coins du haut arrondis
    const QRectF zonePhoto(r.left(), r.top(), r.width(), 190);
    p.save();
    QPainterPath clip;
    clip.addRoundedRect(QRectF(zonePhoto.left(), zonePhoto.top(), zonePhoto.width(), zonePhoto.height() + 20), 18, 18);
    QPainterPath rect;
    rect.addRect(zonePhoto);
    p.setClipPath(clip.intersected(rect));
    p.fillRect(zonePhoto, fondSaison(prod.saison()));
    dessinerPhoto(p, zonePhoto, prod.image());
    p.restore();

    // Badges : saison à gauche, stock à droite
    if (!prod.saison().isEmpty()) {
        p.setFont(police(17, true));
        const QString nomS = Produit::nomSaison(prod.saison());
        const QRectF badge(r.left() + 14, r.top() + 14, p.fontMetrics().horizontalAdvance(nomS) + 34, 32);
        QPainterPath pb;
        pb.addRoundedRect(badge, 16, 16);
        p.fillPath(pb, QColor(255, 255, 255, 230));
        p.setPen(couleurSaison(prod.saison()));
        Langue::drawText(p, badge, Qt::AlignCenter, nomS);
    }
    {
        p.setFont(police(15, true));
        const bool rupture = prod.stockPaquets() == 0;
        const QString t = rupture ? QString("Rupture") : QString("%1 en stock").arg(prod.stockPaquets());
        const qreal l = p.fontMetrics().horizontalAdvance(t) + 26;
        const QRectF badge(r.right() - 14 - l, r.top() + 14, l, 30);
        QPainterPath pb;
        pb.addRoundedRect(badge, 15, 15);
        p.fillPath(pb, rupture ? QColor("#F6E1DA") : QColor(255, 255, 255, 230));
        p.setPen(rupture ? QColor("#B4432F") : TEAL);
        Langue::drawText(p, badge, Qt::AlignCenter, t);
    }

    const qreal x = r.left() + 20, largeur = r.width() - 40;
    qreal y = zonePhoto.bottom() + 12;
    p.setPen(QColor("#0F6F74"));
    p.setFont(police(27, true));
    Langue::drawText(p, QRectF(x, y, largeur, 36), Qt::AlignLeft | Qt::AlignVCenter, couper(p, prod.nom(), largeur));
    y += 38;

    p.setPen(QPen(QColor("#C4ECE2"), 1.5));
    p.setBrush(QColor(prod.codeAffiche()));
    p.drawEllipse(QRectF(x, y + 5, 18, 18));
    p.setBrush(Qt::NoBrush);
    QStringList details = {prod.couleur(), prod.categorie()};
    if (!prod.matiere().isEmpty())
        details << prod.matiere();
    p.setPen(QColor("#13878A"));
    p.setFont(police(19));
    Langue::drawText(p, QRectF(x + 28, y, largeur - 28, 28), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, details.join(" · "), largeur - 28));
    y += 30;

    p.setPen(GRIS);
    p.setFont(police(16));
    Langue::drawText(p, QRectF(x, y, largeur, 24), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, "Tissu : " + (prod.typeTissu().isEmpty() ? QString("—") : prod.typeTissu()), largeur));
    y += 26;

    QStringList compo;
    const QMap<QString, int> m = prod.composition();
    for (const QString &t : Produit::TAILLES)
        if (m.value(t, 0) > 0)
            compo << QString("%1 %2").arg(t).arg(m.value(t));
    p.setFont(police(15));
    Langue::drawText(p, QRectF(x, y, largeur, 24), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, QString("%1 pièces : %2").arg(prod.totalPieces()).arg(compo.join("  ")), largeur));
    y += 30;

    p.setPen(QPen(BORD, 1.5));
    p.drawLine(QPointF(x, y), QPointF(x + largeur, y));
    y += 8;

    p.setPen(GRIS);
    p.setFont(police(16));
    Langue::drawText(p, QRectF(x, y, largeur, 22), Qt::AlignLeft | Qt::AlignVCenter,
               "Prix d'une pièce : " + dt(prod.prixPiece()));
    y += 22;
    p.setPen(TEAL);
    p.setFont(police(28, true));
    const QString prix = dt(prod.prixPaquet());
    Langue::drawText(p, QRectF(x, y, largeur, 38), Qt::AlignLeft | Qt::AlignVCenter, prix);
    const qreal lp = p.fontMetrics().horizontalAdvance(prix);
    p.setPen(GRIS);
    p.setFont(police(17));
    Langue::drawText(p, QRectF(x + lp + 6, y + 4, largeur - lp - 6, 34), Qt::AlignLeft | Qt::AlignVCenter, "/ paquet");
    y += 38;

    const QString f = m_fournisseurs.value(prod.idFournisseur());
    p.setFont(police(15));
    Langue::drawText(p, QRectF(x, y, largeur, 22), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, "Fournisseur : " + (f.isEmpty() ? QString("—") : f), largeur));
    p.restore();
}

// ---------- Facture pro forma : une page A4 ----------
// En-tête, émetteur / client, fiche de l'article, puis une ligne par couleur voulue
// (composition d'un paquet, prix d'une pièce, prix du paquet, paquets, montant) et les totaux.

void ProFormaImprimable::dessinerPage(QPainter &p, int) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);
    const qreal marge = 70, largeur = LARGEUR - 2 * marge;

    // En-tête
    QLinearGradient degrade(0, 0, LARGEUR, 0);
    degrade.setColorAt(0, TEAL);
    degrade.setColorAt(1, TEAL_CLAIR);
    p.fillRect(QRect(0, 0, LARGEUR, 190), degrade);
    p.fillRect(QRect(0, 190, LARGEUR, 8), ORANGE);
    QPixmap logo(":/icons/logo_blanc.png");
    if (!logo.isNull())
        p.drawPixmap(QRectF(marge - 10, 20, 192, 150), logo, QRectF(logo.rect()));
    p.setPen(Qt::white);
    p.setFont(police(44, true));
    Langue::drawText(p, QRectF(300, 36, 600, 76), Qt::AlignLeft | Qt::AlignVCenter, "FACTURE PRO FORMA");
    p.setFont(police(21));
    Langue::drawText(p, QRectF(300, 112, 560, 32), Qt::AlignLeft | Qt::AlignVCenter, "Dar el san3aa · Atelier de confection");
    p.setFont(police(20, true));
    Langue::drawText(p, QRectF(LARGEUR - marge - 330, 50, 330, 34), Qt::AlignRight | Qt::AlignVCenter, "N° " + m_f.numero);
    p.setFont(police(19));
    Langue::drawText(p, QRectF(LARGEUR - marge - 330, 88, 330, 30), Qt::AlignRight | Qt::AlignVCenter,
               "Date : " + m_f.date.toString("dd/MM/yyyy"));
    Langue::drawText(p, QRectF(LARGEUR - marge - 330, 120, 330, 30), Qt::AlignRight | Qt::AlignVCenter,
               "Valable jusqu'au " + m_f.validite.toString("dd/MM/yyyy"));

    // Émetteur / client
    qreal y = 236;
    auto cadre = [&](const QRectF &r, const QString &titre, const QStringList &lignes) {
        QPainterPath f;
        f.addRoundedRect(r, 14, 14);
        p.fillPath(f, FOND);
        p.setPen(QPen(BORD, 2));
        p.drawPath(f);
        p.setPen(TEAL);
        p.setFont(police(18, true));
        Langue::drawText(p, QRectF(r.left() + 22, r.top() + 14, r.width() - 44, 26), Qt::AlignLeft | Qt::AlignVCenter, titre);
        p.setPen(TEXTE);
        p.setFont(police(18));
        for (int i = 0; i < lignes.size(); ++i)
            Langue::drawText(p, QRectF(r.left() + 22, r.top() + 48 + i * 30, r.width() - 44, 28),
                       Qt::AlignLeft | Qt::AlignVCenter, lignes[i]);
    };
    const qreal lCadre = (largeur - 30) / 2;
    cadre(QRectF(marge, y, lCadre, 160), "Émetteur",
          {"Dar el san3aa — vente en gros", "Paquets de toutes les tailles XS → XXL", "Tunis, Tunisie"});
    cadre(QRectF(marge + lCadre + 30, y, lCadre, 160), "Client",
          {"Nom : ..............................................", "Téléphone : ..................................",
           "Adresse : ......................................"});
    y += 195;

    // Article : photo + fiche
    const QRectF photo(marge, y, 230, 260);
    {
        QPainterPath f;
        f.addRoundedRect(photo, 16, 16);
        p.save();
        p.setClipPath(f);
        p.fillRect(photo, FOND_PHOTO);
        if (!m_photo.isNull())
            dessinerPhoto(p, photo, m_photo);   // photo de la couleur choisie (recolorée par l'IA)
        else
            dessinerPhoto(p, photo, m_produit.image());
        p.restore();
        p.setPen(QPen(BORD, 2));
        p.drawPath(f);
    }
    const qreal xf = photo.right() + 40, lf = LARGEUR - marge - xf;
    p.setPen(GRIS);
    p.setFont(police(18));
    Langue::drawText(p, QRectF(xf, y, lf, 26), Qt::AlignLeft | Qt::AlignVCenter,
               QString("Réf. PRD-%1").arg(m_produit.id(), 4, 10, QChar('0')));
    p.setPen(QColor("#0F6F74"));
    p.setFont(police(38, true));
    Langue::drawText(p, QRectF(xf, y + 28, lf, 54), Qt::AlignLeft | Qt::AlignVCenter, couper(p, m_produit.nom(), lf));
    qreal yf = y + 94;
    auto ligne = [&](const QString &etiquette, const QString &valeur) {
        p.setPen(GRIS);
        p.setFont(police(19));
        Langue::drawText(p, QRectF(xf, yf, 190, 30), Qt::AlignLeft | Qt::AlignVCenter, etiquette);
        p.setPen(TEXTE);
        p.setFont(police(19, true));
        Langue::drawText(p, QRectF(xf + 190, yf, lf - 190, 30), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(p, valeur.isEmpty() ? QString("—") : valeur, lf - 190));
        yf += 33;
    };
    ligne("Catégorie", m_produit.categorie());
    ligne("Matière", m_produit.matiere());
    ligne("Type de tissu", m_produit.typeTissu());
    ligne("Saison", Produit::nomSaison(m_produit.saison()));
    ligne("Fournisseur", m_f.fournisseur);
    y += 290;

    // Tableau : une ligne par couleur voulue
    p.setPen(TEAL);
    p.setFont(police(22, true));
    Langue::drawText(p, QRectF(marge, y, largeur, 34), Qt::AlignLeft | Qt::AlignVCenter, "Détail par couleur");
    y += 44;
    const int nbT = Produit::TAILLES.size();
    const qreal lCouleur = 230, lTaille = 54, lPrix = 140, lPaquet = 150, lPaquets = 100;
    const qreal xTailles = marge + lCouleur, xPrix = xTailles + nbT * lTaille, xPaquet = xPrix + lPrix,
                xPaquets = xPaquet + lPaquet, xMontant = xPaquets + lPaquets, lMontant = marge + largeur - xMontant;
    const qreal hl = 44, hr = 56;
    QPainterPath entete;
    entete.addRoundedRect(QRectF(marge, y, largeur, hl), 10, 10);
    p.fillPath(entete, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(16, true));
    Langue::drawText(p, QRectF(marge + 18, y, lCouleur - 18, hl), Qt::AlignLeft | Qt::AlignVCenter, "Couleur");
    for (int t = 0; t < nbT; ++t)
        Langue::drawText(p, QRectF(xTailles + t * lTaille, y, lTaille, hl), Qt::AlignCenter, Produit::TAILLES[t]);
    Langue::drawText(p, QRectF(xPrix, y, lPrix - 10, hl), Qt::AlignRight | Qt::AlignVCenter, "Prix pièce");
    Langue::drawText(p, QRectF(xPaquet, y, lPaquet - 10, hl), Qt::AlignRight | Qt::AlignVCenter, "Prix paquet");
    Langue::drawText(p, QRectF(xPaquets, y, lPaquets, hl), Qt::AlignCenter, "Paquets");
    Langue::drawText(p, QRectF(xMontant, y, lMontant - 16, hl), Qt::AlignRight | Qt::AlignVCenter, "Montant");
    y += hl;
    p.setPen(GRIS);
    p.setFont(police(14));
    Langue::drawText(p, QRectF(xTailles, y, nbT * lTaille, 24), Qt::AlignCenter, "pièces dans un paquet");
    y += 24;
    for (int i = 0; i < m_f.lignes.size(); ++i) {
        const Produit::LigneFacture &l = m_f.lignes[i];
        if (i % 2)
            p.fillRect(QRectF(marge, y, largeur, hr), FOND);
        p.setPen(QPen(QColor("#C4ECE2"), 1.5));
        p.setBrush(QColor(l.couleur.second));
        p.drawEllipse(QRectF(marge + 16, y + hr / 2 - 11, 22, 22));
        p.setBrush(Qt::NoBrush);
        p.setPen(TEXTE);
        p.setFont(police(18, true));
        Langue::drawText(p, QRectF(marge + 48, y + 5, lCouleur - 54, 26), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(p, l.couleur.first, lCouleur - 54));
        p.setPen(GRIS);
        p.setFont(police(14));
        Langue::drawText(p, QRectF(marge + 48, y + 29, lCouleur - 54, 22), Qt::AlignLeft | Qt::AlignVCenter,
                   l.couleur.second.toUpper() + QString(" · %1 pièces").arg(l.piecesParPaquet));
        p.setFont(police(18));
        for (int t = 0; t < nbT; ++t) {
            const int n = l.composition.value(Produit::TAILLES[t], 0);
            p.setPen(n > 0 ? TEXTE : QColor("#C4ECE2"));
            Langue::drawText(p, QRectF(xTailles + t * lTaille, y, lTaille, hr), Qt::AlignCenter, n > 0 ? QString::number(n) : "–");
        }
        p.setPen(TEXTE);
        Langue::drawText(p, QRectF(xPrix, y, lPrix - 10, hr), Qt::AlignRight | Qt::AlignVCenter, dt(l.prixPiece));
        Langue::drawText(p, QRectF(xPaquet, y, lPaquet - 10, hr), Qt::AlignRight | Qt::AlignVCenter, dt(l.prixPaquet));
        p.setPen(TEAL);
        p.setFont(police(20, true));
        Langue::drawText(p, QRectF(xPaquets, y, lPaquets, hr), Qt::AlignCenter, QString::number(l.paquets));
        p.setPen(TEXTE);
        p.setFont(police(18, true));
        Langue::drawText(p, QRectF(xMontant, y, lMontant - 16, hr), Qt::AlignRight | Qt::AlignVCenter, dt(l.montant));
        y += hr;
    }
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(marge, y), QPointF(marge + largeur, y));
    p.setPen(TEXTE);
    p.setFont(police(18, true));
    Langue::drawText(p, QRectF(marge + 18, y, 500, 46), Qt::AlignLeft | Qt::AlignVCenter,
               QString("Total · %1 couleur(s) · %2 pièces").arg(m_f.lignes.size()).arg(m_f.totalPieces));
    p.setPen(TEAL);
    p.setFont(police(20, true));
    Langue::drawText(p, QRectF(xPaquets, y, lPaquets, 46), Qt::AlignCenter, QString::number(m_f.totalPaquets));
    p.setPen(TEXTE);
    p.setFont(police(18, true));
    Langue::drawText(p, QRectF(xMontant, y, lMontant - 16, 46), Qt::AlignRight | Qt::AlignVCenter, dt(m_f.totalHt));
    y += 46 + 30;

    // Récapitulatif
    const qreal lr = 520, xr = LARGEUR - marge - lr;
    QStringList etiquettes = {"Total HT"};
    QStringList valeurs = {dt(m_f.totalHt)};
    if (m_f.avecTva) {
        etiquettes << QString("TVA %1 %").arg(qRound(Produit::TAUX_TVA * 100)) << "Timbre fiscal";
        valeurs << dt(m_f.tva) << dt(m_f.timbre);
    }
    const qreal yRecap = y;
    for (int i = 0; i < etiquettes.size(); ++i) {
        p.setPen(GRIS);
        p.setFont(police(20));
        Langue::drawText(p, QRectF(xr, y, 260, 36), Qt::AlignLeft | Qt::AlignVCenter, etiquettes[i]);
        p.setPen(TEXTE);
        p.setFont(police(20, i == 0));
        Langue::drawText(p, QRectF(xr + 260, y, lr - 260, 36), Qt::AlignRight | Qt::AlignVCenter, valeurs[i]);
        y += 38;
    }
    y += 10;
    QPainterPath total;
    total.addRoundedRect(QRectF(xr, y, lr, 70), 14, 14);
    p.fillPath(total, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(22, true));
    Langue::drawText(p, QRectF(xr + 22, y, 220, 70), Qt::AlignLeft | Qt::AlignVCenter, m_f.avecTva ? "Total TTC" : "Total HT");
    p.setFont(police(32, true));
    Langue::drawText(p, QRectF(xr + 200, y, lr - 222, 70), Qt::AlignRight | Qt::AlignVCenter, dt(m_f.totalTtc));

    const QRectF signature(marge, yRecap, 420, y + 70 - yRecap);
    p.setPen(QPen(BORD, 2, Qt::DashLine));
    p.drawRoundedRect(signature, 14, 14);
    p.setPen(GRIS);
    p.setFont(police(18));
    Langue::drawText(p, signature.adjusted(20, 14, -20, -14), Qt::AlignLeft | Qt::AlignTop, "Cachet et signature");

    // Pied de page
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(marge, HAUTEUR - 90), QPointF(LARGEUR - marge, HAUTEUR - 90));
    p.setPen(GRIS);
    p.setFont(police(17));
    Langue::drawText(p, QRectF(marge, HAUTEUR - 84, largeur, 30), Qt::AlignLeft | Qt::AlignVCenter,
               "Facture pro forma, sans valeur comptable : elle devient une facture après confirmation de la commande.");
    Langue::drawText(p, QRectF(marge, HAUTEUR - 54, largeur, 30), Qt::AlignLeft | Qt::AlignVCenter,
               "Dar el san3aa — Connecter • Produire • Réussir");
    p.restore();
}

// =============================================================================
//  ÉLÉMENTS COMMUNS DES PAGES (même style que « Nouvelle commande ») :
//  bandeau en dégradé, cartes blanches, champ avec libellé au-dessus, barre du bas avec boutons.
//  Les couleurs et tailles sont dans STYLE_FORMULAIRE.
// =============================================================================

// Bandeau du haut : titre, sous-titre et pastille à droite (ex : "PRD-0005")
QFrame *creerEntete(const QString &titre, const QString &sousTitre, const QString &pastille)
{
    auto *entete = new QFrame;
    entete->setObjectName("entete");
    entete->setFixedHeight(96);
    auto *ligne = new QHBoxLayout(entete);
    ligne->setContentsMargins(36, 14, 28, 14);
    auto *textes = new QVBoxLayout;
    textes->setSpacing(4);
    auto *t = new QLabel(titre);
    t->setObjectName("titreEntete");
    auto *s = new QLabel(sousTitre);
    s->setObjectName("sousTitreEntete");
    textes->addWidget(t);
    textes->addWidget(s);
    ligne->addLayout(textes, 1);
    if (!pastille.isEmpty()) {
        auto *p = new QLabel(pastille);
        p->setObjectName("pastilleId");
        p->setAlignment(Qt::AlignCenter);
        p->setMinimumSize(150, 40);
        p->setContentsMargins(18, 0, 18, 0);
        ligne->addWidget(p, 0, Qt::AlignVCenter);
    }
    return entete;
}

// Carte blanche avec son titre (et un petit élément à droite du titre)
QFrame *creerCarte(const QString &titre, QWidget *aDroite)
{
    auto *c = new QFrame;
    c->setObjectName("carte");
    auto *col = new QVBoxLayout(c);
    col->setContentsMargins(24, 16, 24, 20);
    col->setSpacing(12);
    auto *haut = new QHBoxLayout;
    auto *t = new QLabel(titre);
    t->setObjectName("titreCarte");
    haut->addWidget(t);
    haut->addStretch();
    if (aDroite)
        haut->addWidget(aDroite);
    col->addLayout(haut);
    return c;
}

QVBoxLayout *corpsCarte(QFrame *carte)
{
    return static_cast<QVBoxLayout *>(carte->layout());
}

// Champ avec son libellé au-dessus
QWidget *creerChamp(const QString &libelle, QWidget *w)
{
    auto *bloc = new QWidget;
    auto *col = new QVBoxLayout(bloc);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(6);
    auto *l = new QLabel(libelle);
    l->setObjectName("libelle");
    col->addWidget(l);
    col->addWidget(w);
    return bloc;
}

// Barre du bas : un libellé + une valeur à gauche (ex : PRIX DU PAQUET / 1275,000 DT), les boutons à droite
QFrame *creerBarreBas(const QString &libelle, QLabel *valeur, const QList<QPushButton *> &boutons)
{
    auto *barre = new QFrame;
    barre->setObjectName("barreBas");
    auto *ligne = new QHBoxLayout(barre);
    ligne->setContentsMargins(34, 12, 28, 12);
    ligne->setSpacing(12);
    auto *col = new QVBoxLayout;
    col->setSpacing(0);
    auto *l = new QLabel(libelle);
    l->setObjectName("libelleTotal");
    valeur->setObjectName("totalBas");
    col->addWidget(l);
    col->addWidget(valeur);
    ligne->addLayout(col);
    ligne->addStretch();
    for (QPushButton *b : boutons) {
        b->setCursor(Qt::PointingHandCursor);
        ligne->addWidget(b);
    }
    return barre;
}

QPushButton *creerBouton(const QString &texte, const char *style)
{
    auto *b = new QPushButton(texte);
    b->setObjectName(style);   // "annulerBas" (blanc), "enregistrerBas" (dégradé), "dangerBas" (rouge)
    return b;
}

// Zone qui défile (fond clair) contenant un widget
QScrollArea *creerDefilement(QWidget *contenu)
{
    contenu->setObjectName("contenuForm");
    auto *defile = new QScrollArea;
    defile->setObjectName("defileForm");
    defile->setWidget(contenu);
    defile->setWidgetResizable(true);
    defile->setFrameShape(QFrame::NoFrame);
    defile->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    return defile;
}

// Même rendu sur tous les PC pour les champs à flèches et les listes déroulantes.
// Sous Windows 11, Qt 6.7+ dessine les QSpinBox avec son style "windows11" : avec notre feuille de style,
// la zone du chiffre devient trop petite et le nombre ne s'affiche plus (champs XS, S, M… vides).
// Le style de base "Fusion" + la feuille de style donne exactement le rendu prévu.
void tailleFenetre(QWidget *fenetre, int largeur, int hauteur)
{
    fenetre->setProperty("tailleVoulue", QSize(largeur, hauteur));
    QWidget *parent = fenetre->parentWidget() ? fenetre->parentWidget()->window() : nullptr;
    QScreen *ecran = parent && parent->screen() ? parent->screen() : QGuiApplication::primaryScreen();
    const QRect zone = ecran ? ecran->availableGeometry() : QRect(0, 0, largeur, hauteur);
    fenetre->resize(qMin(largeur, zone.width() - 24), qMin(hauteur, zone.height() - 48));
}

void styleFusion(QWidget *racine)
{
    static QStyle *fusion = QStyleFactory::create("Fusion");
    if (!fusion)
        return;
    for (QWidget *w : racine->findChildren<QWidget *>())
        if (qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QComboBox *>(w))
            w->setStyle(fusion);
}

// ---------- Page d'impression commune (catalogue, facture pro forma) ----------
// Bandeau, puis à gauche l'aperçu des feuilles A4 et à droite la carte "Réglages" (options du document,
// nombre d'exemplaires, format PDF / PNG / imprimante), et la barre du bas avec Annuler / Imprimer.
// Renvoie la fonction qui recalcule l'aperçu (à appeler quand une option change).

std::function<void()> pageImpression(QWidget *page, const QString &titreTexte, const QString &sousTitre,
                                     const QString &pastille, const QList<QWidget *> &options,
                                     const CreerDocument &creer, const QString &nomFichier,
                                     const std::function<void()> &fermer)
{
    auto *apercu = new QScrollArea;
    apercu->setObjectName("apercuImpression");
    apercu->setWidgetResizable(true);
    apercu->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    apercu->setFrameShape(QFrame::NoFrame);

    auto *resume = new QLabel;
    resume->setObjectName("resume");
    resume->setWordWrap(true);
    resume->setTextFormat(Qt::RichText);

    auto *copies = new QSpinBox;
    copies->setRange(1, 99);
    copies->setValue(1);
    copies->setSuffix(" exemplaire(s)");

    auto *sPdf = new QRadioButton("PDF — un document à envoyer ou imprimer");
    auto *sPng = new QRadioButton("PNG — une image par page");
    auto *sImp = new QRadioButton("Imprimante — impression directe");
    auto *sXls = new QRadioButton("Excel — un tableau à modifier (.xlsx)");
    sXls->hide();   // seulement pour les documents qui ont une version Excel
    sPdf->setChecked(true);
    auto *groupe = new QButtonGroup(page);
    groupe->addButton(sPdf, 0);
    groupe->addButton(sPng, 1);
    groupe->addButton(sImp, 2);
    groupe->addButton(sXls, 3);

    auto *info = new QLabel;
    info->setObjectName("infoImpression");
    info->setWordWrap(true);

    // Carte des réglages
    auto *carteReglages = creerCarte("Réglages");
    carteReglages->setFixedWidth(350);
    QVBoxLayout *reglages = corpsCarte(carteReglages);
    reglages->addWidget(resume);
    for (QWidget *w : options)
        reglages->addWidget(w);
    reglages->addWidget(creerChamp("Nombre d'exemplaires", copies));
    auto *lFormat = new QLabel("Format");
    lFormat->setObjectName("libelle");
    reglages->addWidget(lFormat);
    reglages->addWidget(sPdf);
    reglages->addWidget(sPng);
    reglages->addWidget(sImp);
    reglages->addWidget(sXls);
    reglages->addWidget(info);
    reglages->addStretch();

    auto *contenu = new QWidget;
    auto *ligne = new QHBoxLayout(contenu);
    ligne->setContentsMargins(28, 20, 24, 20);
    ligne->setSpacing(20);
    ligne->addWidget(apercu, 1);
    ligne->addWidget(carteReglages);

    auto *valeurBas = new QLabel;
    auto *btnAnnuler = creerBouton("Annuler", "annulerBas");
    auto *btnImprimer = creerBouton("Imprimer", "enregistrerBas");
    btnImprimer->setDefault(true);

    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(creerEntete(titreTexte, sousTitre, pastille));
    principal->addWidget(contenu, 1);
    principal->addWidget(creerBarreBas("À IMPRIMER", valeurBas, {btnAnnuler, btnImprimer}));

    auto document = std::make_shared<std::shared_ptr<DocumentImprimable>>();

    auto majInfo = [=]() {
        if (!*document)
            return;
        const int pages = (*document)->nombrePages();
        const int n = copies->value();
        switch (groupe->checkedId()) {
        case 3: {
            const auto feuilles = (*document)->feuillesExcel();
            int lignes = 0;
            for (const auto &f : feuilles)
                for (const auto &r : f.rangs) if (r.genre == ExcelMaison::Ligne) ++lignes;
            info->setText(QString("Un fichier <b>Excel (.xlsx)</b> : %1 feuille(s), %2 ligne(s), mêmes colonnes et mêmes "
                                  "couleurs que le PDF. L'aperçu montre le fichier tel qu'il s'ouvrira.")
                              .arg(feuilles.size()).arg(lignes));
            valeurBas->setText(QString("Excel · %1 feuille(s)").arg(feuilles.size()));
            break;
        }
        case 0:
            info->setText(QString("Un seul fichier PDF de <b>%1 page(s)</b> (%2 exemplaire(s) × %3 page(s)).")
                              .arg(pages * n).arg(n).arg(pages));
            valeurBas->setText(QString("PDF · %1 page(s)").arg(pages * n));
            break;
        case 1:
            info->setText(QString("<b>%1 image(s) PNG</b> en haute qualité (A4, 300 ppp) : une par page et par "
                                  "exemplaire.").arg(pages * n));
            valeurBas->setText(QString("PNG · %1 image(s)").arg(pages * n));
            break;
        default:
            info->setText(QString("La fenêtre de l'imprimante va s'ouvrir avec <b>%1 copie(s)</b> ; vous pouvez y "
                                  "choisir l'imprimante.").arg(n));
            valeurBas->setText(QString("Imprimante · %1 copie(s)").arg(n));
        }
    };

    auto rafraichir = [=]() {
        QString texte;
        *document = creer(&texte);
        resume->setText(texte);

        auto *pages = new QWidget;
        pages->setObjectName("feuilles");
        auto *pile = new QVBoxLayout(pages);
        pile->setContentsMargins(24, 24, 24, 24);
        pile->setSpacing(24);
        const int largeur = qMax(320, apercu->viewport()->width() - 2 * 24 - 20);
        const double r = qApp->devicePixelRatio();
        const QList<ExcelMaison::Feuille> feuilles = (*document)->feuillesExcel();
        sXls->setVisible(!feuilles.isEmpty());
        if (feuilles.isEmpty() && groupe->checkedId() == 3) sPdf->setChecked(true);
        const bool excel = groupe->checkedId() == 3;
        for (int i = 0; excel && i < feuilles.size(); ++i) {   // aperçu Excel : chaque feuille comme dans Excel
            auto *feuille = new QLabel;
            feuille->setPixmap(QPixmap::fromImage(ExcelMaison::apercu(feuilles, i, largeur, r)));
            feuille->setStyleSheet("border:1px solid #DCD2C1;");
            pile->addWidget(feuille, 0, Qt::AlignHCenter);
        }
        for (int i = 0; !excel && i < (*document)->nombrePages(); ++i) {
            QImage img = (*document)->imagePage(i, largeur * r / double(DocumentImprimable::LARGEUR));
            img.setDevicePixelRatio(r);
            auto *feuille = new QLabel;
            feuille->setPixmap(QPixmap::fromImage(img));
            auto *ombre = new QGraphicsDropShadowEffect(feuille);
            ombre->setBlurRadius(24);
            ombre->setOffset(0, 4);
            ombre->setColor(QColor(0, 80, 85, 60));
            feuille->setGraphicsEffect(ombre);
            pile->addWidget(feuille, 0, Qt::AlignHCenter);
        }
        pile->addStretch();
        apercu->setWidget(pages);
        majInfo();
    };

    QObject::connect(copies, &QSpinBox::valueChanged, page, majInfo);
    // passer à Excel ou revenir au PDF change l'aperçu ; les autres formats changent seulement le texte
    auto formatAffiche = std::make_shared<int>(0);
    QObject::connect(groupe, &QButtonGroup::idClicked, page, [=](int id) {
        if ((id == 3) != (*formatAffiche == 3)) { *formatAffiche = id; rafraichir(); }
        else { *formatAffiche = id; majInfo(); }
    });
    QObject::connect(btnAnnuler, &QPushButton::clicked, page, fermer);

    QObject::connect(btnImprimer, &QPushButton::clicked, page, [=]() {
        if (!*document)
            return;
        const DocumentImprimable &doc = **document;
        const int n = copies->value();
        QString err;
        const QString nomParDefaut = QDir::homePath() + "/" + nomFichier + "_"
                                     + QDate::currentDate().toString("yyyy-MM-dd");
        switch (groupe->checkedId()) {
        case 3: {   // Excel
            QString f = QFileDialog::getSaveFileName(page, Langue::tr("Enregistrer en Excel"), nomParDefaut + ".xlsx",
                                                     "Classeur Excel (*.xlsx)");
            if (f.isEmpty())
                return;
            if (!f.endsWith(".xlsx", Qt::CaseInsensitive))
                f += ".xlsx";
            if (!ExcelMaison::ecrire(f, doc.feuillesExcel(), &err)) {
                Fenetre::critical(page, "Imprimer", err);
                return;
            }
            if (Fenetre::question(page, "Imprimer", "Fichier enregistré :\n" + QDir::toNativeSeparators(f)
                                                            + "\n\nL'ouvrir maintenant ?") == QMessageBox::Yes)
                QDesktopServices::openUrl(QUrl::fromLocalFile(f));
            break;
        }
        case 0: {   // PDF
            QString f = QFileDialog::getSaveFileName(page, Langue::tr("Enregistrer en PDF"), nomParDefaut + ".pdf",
                                                     "Document PDF (*.pdf)");
            if (f.isEmpty())
                return;
            if (!f.endsWith(".pdf", Qt::CaseInsensitive))
                f += ".pdf";
            if (!doc.exporterPdf(f, n, &err)) {
                Fenetre::critical(page, "Imprimer", err);
                return;
            }
            if (Fenetre::question(page, "Imprimer", "Fichier enregistré :\n" + QDir::toNativeSeparators(f)
                                                            + "\n\nL'ouvrir maintenant ?") == QMessageBox::Yes)
                QDesktopServices::openUrl(QUrl::fromLocalFile(f));
            break;
        }
        case 1: {   // PNG
            QString f = QFileDialog::getSaveFileName(page, Langue::tr("Enregistrer en image PNG"), nomParDefaut + ".png",
                                                     "Image PNG (*.png)");
            if (f.isEmpty())
                return;
            const QStringList crees = doc.exporterPng(f, n, &err);
            if (!err.isEmpty()) {
                Fenetre::critical(page, "Imprimer", err);
                return;
            }
            const QString dossier = QFileInfo(f).absolutePath();
            if (Fenetre::question(page, "Imprimer",
                                      QString("%1 image(s) enregistrée(s) dans :\n%2\n\nOuvrir le dossier ?")
                                          .arg(crees.size()).arg(QDir::toNativeSeparators(dossier)))
                == QMessageBox::Yes)
                QDesktopServices::openUrl(QUrl::fromLocalFile(dossier));
            break;
        }
        default: {   // Imprimante
            QPrinter imprimante(QPrinter::HighResolution);
            imprimante.setPageSize(QPageSize(QPageSize::A4));
            imprimante.setCopyCount(n);
            imprimante.setDocName(doc.titreDocument());
            QPrintDialog dialogue(&imprimante, page);
            dialogue.setWindowTitle(titreTexte);
            if (dialogue.exec() != QDialog::Accepted)
                return;
            if (!doc.imprimer(imprimante, qMax(1, imprimante.copyCount()), &err)) {
                Fenetre::critical(page, "Imprimer", err);
                return;
            }
            Fenetre::information(page, "Imprimer", "Le document a été envoyé à l'imprimante.");
        }
        }
        fermer();
    });

    // Premier aperçu quand la page a sa vraie taille (largeur des feuilles = largeur disponible)
    QTimer::singleShot(0, page, rafraichir);
    styleFusion(page);
    return rafraichir;
}

// Style du formulaire article, identique à la page « Nouvelle commande »
const char *const STYLE_FORMULAIRE = R"(
QFrame#pageForm { background:#FAF6EF; border:none; font-family:'DS Manrope'; }
QFrame#entete { border:none; background:#13878A; }
QLabel#titreEntete { color:white; font-size:20px; font-weight:bold; background:transparent; }
QLabel#sousTitreEntete { color:rgba(255,255,255,0.88); font-size:13px; background:transparent; }
QLabel#pastilleId { color:white; font-size:14px; font-weight:bold; background:transparent;
                    border:1px solid rgba(255,255,255,0.75); border-radius:20px; }
QScrollArea#defileForm, QWidget#contenuForm { background:#FAF6EF; border:none; }
QFrame#carte { background:white; border:1px solid #EAE2D5; border-radius:16px; }
QFrame#carte QLabel { background:transparent; border:none; }
QLabel#titreCarte { color:#13878A; font-size:16px; font-weight:bold; }
QLabel#infoCarte { color:#13878A; font-size:12px; font-weight:bold; }
QLabel#libelle { color:#16363A; font-size:13px; }
QLabel#valeur { color:#13878A; font-size:14px; font-weight:bold; }
QLabel#texte { color:#16363A; font-size:13px; }
QLabel#entetesColonnes { color:#4B6461; font-size:11px; font-weight:bold; }
QLabel#totalLigne { color:#13878A; font-size:15px; font-weight:bold; }
QFrame#carte QLabel#raisons { color:#4B6461; font-size:12px; background:#FAF6EF; border:1px solid #EAE2D5; border-radius:12px; padding:10px; }
QFrame#carte QLabel#apercu { background:#FAF6EF; border:1px dashed #DCD2C1; border-radius:14px; color:#4B6461; font-size:12px; }
QFrame#carte QLabel#photo { background:#FAF6EF; border:none; border-radius:14px; }
QFrame#carte QLabel#caseTaille { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:12px; color:#13878A; font-size:13px; }
QFrame#carte QLabel#caseChoisie { background:#FAF6EF; border:1px solid #13878A; border-radius:12px; color:#13878A; font-size:13px; }
QFrame#carte QLabel#resume { color:#16363A; font-size:13px; }
QFrame#carte QLabel#infoImpression { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:12px; padding:10px;
                                     color:#4B6461; font-size:12px; }
QFrame#ligneProduit { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:14px; }
QFrame#ligneChoisie { background:#FAF6EF; border:1px solid #13878A; border-radius:14px; }
QPushButton#vignetteLigne { background:transparent; border:none; padding:0; }
QDateEdit { background:white; border:1px solid #EAE2D5; border-radius:12px; padding:0 12px; min-height:40px;
    color:#16363A; font-size:13px; }
QDateEdit:focus { border:1px solid #13878A; }
QDateEdit::drop-down { border:none; width:36px; subcontrol-origin:padding; subcontrol-position:center right; }
QDateEdit::down-arrow { image:url(:/icons/chevron_bas.png); width:13px; height:13px; }
QScrollArea#apercuImpression { background:#F3EDE3; border:1px solid #EAE2D5; border-radius:16px; }
QWidget#feuilles { background:#F3EDE3; }
QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QTextEdit {
    background:white; border:1px solid #EAE2D5; border-radius:12px; padding:0 12px; min-height:40px;
    color:#16363A; font-size:13px; selection-background-color:#E4EFEA; selection-color:#13878A; }
QTextEdit { padding:8px 10px; }
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus, QTextEdit:focus { border:1px solid #13878A; }
QComboBox::drop-down { border:none; width:36px; subcontrol-origin:padding; subcontrol-position:center right; }
QComboBox::down-arrow { image:url(:/icons/chevron_bas.png); width:13px; height:13px; }
QComboBox QAbstractItemView { background:white; color:#16363A; border:1px solid #EAE2D5; outline:0;
                              selection-background-color:#F3EDE3; selection-color:#13878A; padding:4px; }
QSpinBox, QDoubleSpinBox { padding-right:30px; }
QSpinBox#taille { padding:0 26px 0 8px; }
QSpinBox::up-button, QDoubleSpinBox::up-button { subcontrol-origin:border; subcontrol-position:top right;
    width:26px; border:none; background:transparent; margin-top:5px; margin-right:4px; }
QSpinBox::down-button, QDoubleSpinBox::down-button { subcontrol-origin:border; subcontrol-position:bottom right;
    width:26px; border:none; background:transparent; margin-bottom:5px; margin-right:4px; }
QSpinBox::up-arrow, QDoubleSpinBox::up-arrow { image:url(:/icons/chevron_haut.png); width:10px; height:10px; }
QSpinBox::down-arrow, QDoubleSpinBox::down-arrow { image:url(:/icons/chevron_bas.png); width:10px; height:10px; }
QRadioButton, QCheckBox { color:#16363A; font-size:13px; spacing:8px; background:transparent; }
QRadioButton::indicator { width:16px; height:16px; border:1px solid #DCD2C1; border-radius:9px; background:white; }
QRadioButton::indicator:checked { border:5px solid #13878A; width:8px; height:8px; }
QCheckBox::indicator { width:16px; height:16px; border:1px solid #DCD2C1; border-radius:5px; background:white; }
QCheckBox::indicator:checked { background:#13878A; border:1px solid #13878A; image:url(:/icons/coche.png); }
QPushButton#secondaire { background:#FAF6EF; color:#13878A; border:1px dashed #DCD2C1; border-radius:12px;
                         padding:8px 18px; font-size:13px; font-weight:bold; }
QPushButton#secondaire:hover { background:#F3EDE3; }
QFrame#barreBas { background:white; border:none; border-top:1px solid #EAE2D5; }
QFrame#barreBas QLabel { background:transparent; }
QLabel#libelleTotal { color:#4B6461; font-size:11px; font-weight:bold; }
QLabel#totalBas { color:#13878A; font-size:20px; font-weight:bold; }
QPushButton#annulerBas, QPushButton#dangerBas { background:white; color:#13878A; border:1px solid #EAE2D5;
    border-radius:11px; min-height:40px; padding:0 20px; font-size:13px; font-weight:bold; }
QPushButton#annulerBas:hover { background:#F3EDE3; }
QPushButton#dangerBas { color:#B4432F; border:1px solid #F6E1DA; }
QPushButton#dangerBas:hover { background:#F6E1DA; }
QPushButton#enregistrerBas { color:white; border:none; border-radius:11px; min-height:40px; padding:0 24px;
    font-size:13px; font-weight:bold; background:#13878A; }
QPushButton#enregistrerBas:hover { background:#13878A; }
QScrollBar:vertical { background:transparent; width:10px; margin:4px; }
QScrollBar::handle:vertical { background:#E4EFEA; border-radius:4px; min-height:40px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
QPushButton#vignetteCouleur { background:transparent; border:none; border-bottom:3px solid transparent;
    border-radius:0; padding:2px 2px 6px 2px; }
QPushButton#vignetteCouleur:hover { border-bottom:3px solid #DCD2C1; }
QPushButton#vignetteCouleur:checked { border-bottom:3px solid #0F6F74; }
QLabel#titreCouleurs { color:#13878A; font-size:13px; font-weight:bold; }
QLabel#nomCouleur { color:#16363A; font-size:11px; }
QLabel#badgeIa { color:#13878A; background:#F3EDE3; border:1px solid #EAE2D5; border-radius:10px;
    padding:2px 10px; font-size:11px; font-weight:bold; }
QFrame#carte QLabel#badgeIa { background:#F3EDE3; border:1px solid #EAE2D5; }
QPushButton#retirerCouleur { background:transparent; border:none; color:#B4432F; font-size:11px; padding:0; }
QPushButton#retirerCouleur:hover { text-decoration:underline; }
QPushButton#ajouterCouleur { background:#FAF6EF; color:#13878A; border:1px dashed #DCD2C1; border-radius:12px;
    font-size:12px; font-weight:bold; }
QPushButton#ajouterCouleur:hover { background:#F3EDE3; }
QPushButton#pastillePalette { border:2px solid #EAE2D5; border-radius:15px; }
QPushButton#pastillePalette:checked { border:3px solid #0F6F74; }
QDialog#fenetreCouleur { background:#FAF6EF; }
)";
// =============================================================================
//  COULEURS DISPONIBLES (affichage) — le calcul est dans Produit::preparerPhoto / Produit::recolorer
//  Une seule photo est enregistrée ; chaque autre couleur est fabriquée par l'IA puis gardée en mémoire.
// =============================================================================

// Image recadrée pour remplir l x h, coins arrondis ; zone = partie de l'image à montrer (vide = toute)
QPixmap remplirImage(const QImage &img, int l, int h, int rayon, const QRect &zone = QRect())
{
    if (img.isNull())
        return QPixmap();
    const qreal r = qApp->devicePixelRatio();
    QImage src = zone.isValid() ? img.copy(zone) : img;
    src = src.scaled(qRound(l * r), qRound(h * r), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    src.setDevicePixelRatio(r);
    QPixmap res(qRound(l * r), qRound(h * r));
    res.setDevicePixelRatio(r);
    res.fill(Qt::transparent);
    QPainter p(&res);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath forme;
    forme.addRoundedRect(0, 0, l, h, rayon, rayon);
    p.setClipPath(forme);
    p.drawImage(QPointF((l - src.width() / r) / 2, (h - src.height() / r) / 2), src);
    return res;
}

// Pastille de couleur (quand il n'y a pas de photo à recolorer)
QPixmap pastilleCouleur(const QString &code, int l, int h)
{
    const qreal r = qApp->devicePixelRatio();
    QPixmap res(qRound(l * r), qRound(h * r));
    res.setDevicePixelRatio(r);
    res.fill(Qt::transparent);
    QPainter p(&res);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#C4ECE2"), 1));
    p.setBrush(QColor(code));
    p.drawRoundedRect(QRectF(0.5, 0.5, l - 1, h - 1), 10, 10);
    return res;
}

// Partie de la photo où se trouve l'article (masque de l'IA) + une marge, au rapport largeur / hauteur
// demandé : les vignettes montrent l'article en entier, même si la photo est très large
QRect cadreArticle(const PhotoIa &ph, double rapport)
{
    const int w = ph.image.width(), h = ph.image.height();
    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (ph.masque[y * w + x] > 0.5f) {
                x0 = qMin(x0, x); x1 = qMax(x1, x);
                y0 = qMin(y0, y); y1 = qMax(y1, y);
            }
    if (x1 < 0)
        return QRect();
    QRectF c(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
    c.adjust(-c.width() * 0.08, -c.height() * 0.08, c.width() * 0.08, c.height() * 0.08);
    const QPointF centre = c.center();
    if (c.width() / c.height() < rapport)
        c.setWidth(c.height() * rapport);
    else
        c.setHeight(c.width() / rapport);
    c.moveCenter(centre);
    // on garde le cadre dans la photo
    if (c.left() < 0) c.moveLeft(0);
    if (c.top() < 0) c.moveTop(0);
    if (c.right() > w) c.moveRight(w);
    if (c.bottom() > h) c.moveBottom(h);
    return c.toRect() & ph.image.rect();
}

// Photo de l'article préparée pour l'IA + images déjà recolorées (une seule fois par couleur)
struct ApercuCouleurs
{
    PhotoIa photo;
    QHash<QString, QImage> cache;

    void charger(const QString &image)
    {
        cache.clear();
        cacheUni.clear();
        photo = image.isEmpty() ? PhotoIa() : Produit::preparerPhoto(QImage(cheminImage(image)), 720);
    }
    bool aPhoto() const { return photo.estValide(); }
    // original = couleur de la photo : on montre la vraie photo, sans retouche
    QImage image(const QString &code, bool original)
    {
        if (!aPhoto())
            return QImage();
        if (original || !QColor(code).isValid())
            return photo.image;
        const QString cle = code.toUpper();
        if (!cache.contains(cle))
            cache.insert(cle, Produit::recolorer(photo, QColor(code)));
        return cache.value(cle);
    }
    QPixmap vignette(const QString &code, bool original, int l, int h)
    {
        if (!aPhoto())
            return pastilleCouleur(code, l, h);
        return photoUnie(code, original, l, h, 8);
    }
    // Photo de la couleur sur le fond uni : fond retiré, article en entier et centré (cartes, détail, vignettes)
    QPixmap photoUnie(const QString &code, bool original, int l, int h, int rayon)
    {
        const QString cle = QString("uni|%1|%2|%3x%4").arg(code.toUpper()).arg(original).arg(l).arg(h);
        if (cacheUni.contains(cle))
            return cacheUni.value(cle);
        const QImage article = recadrerSurArticle(sansFond(photo, image(code, original)));
        const qreal r = qApp->devicePixelRatio();
        QPixmap res(qRound(l * r), qRound(h * r));
        res.setDevicePixelRatio(r);
        res.fill(Qt::transparent);
        QPainter p(&res);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath forme;
        forme.addRoundedRect(0, 0, l, h, rayon, rayon);
        p.setClipPath(forme);
        p.fillRect(QRectF(0, 0, l, h), FOND_PHOTO);
        dessinerArticle(p, QRectF(0, 0, l, h), article, 0.86);
        p.end();
        cacheUni.insert(cle, res);
        return res;
    }
    QHash<QString, QPixmap> cacheUni;
};

// Rangée de vignettes, une par couleur (comme sur les sites des boutiques).
// quandChoisi(i) : clic sur une vignette. retirer : petit lien sous chaque couleur ajoutée (formulaire).
QWidget *creerRangeeCouleurs(ApercuCouleurs &apercu, const QList<Produit::Couleur> &couleurs, int choisi,
                             int l, int h, const std::function<void(int)> &quandChoisi,
                             const std::function<void(int)> &retirer, QWidget *aLaFin)
{
    auto *rangee = new QWidget;
    auto *ligne = new QHBoxLayout(rangee);
    ligne->setContentsMargins(0, 0, 0, 0);
    ligne->setSpacing(8);
    auto *groupe = new QButtonGroup(rangee);
    groupe->setExclusive(true);
    for (int i = 0; i < couleurs.size(); ++i) {
        auto *b = new QPushButton;
        b->setObjectName("vignetteCouleur");
        b->setCheckable(true);
        b->setChecked(i == choisi);
        b->setCursor(Qt::PointingHandCursor);
        b->setIcon(QIcon(apercu.vignette(couleurs[i].second, i == 0, l, h)));
        b->setIconSize(QSize(l, h));
        b->setFixedSize(l + 8, h + 14);
        b->setToolTip(couleurs[i].first + "  " + couleurs[i].second.toUpper()
                      + (i == 0 ? "  (photo d'origine)" : (apercu.aPhoto() ? "  (aperçu IA)" : "")));
        groupe->addButton(b, i);
        QObject::connect(b, &QPushButton::clicked, rangee, [quandChoisi, i]() { quandChoisi(i); });
        if (!retirer) {
            ligne->addWidget(b, 0, Qt::AlignTop);
            continue;
        }
        auto *col = new QVBoxLayout;
        col->setSpacing(2);
        col->addWidget(b, 0, Qt::AlignHCenter);
        auto *nom = new QLabel(couleurs[i].first);
        nom->setObjectName("nomCouleur");
        nom->setAlignment(Qt::AlignCenter);
        nom->setFixedWidth(l + 14);
        col->addWidget(nom);
        if (i == 0) {
            auto *photo = new QLabel("photo");
            photo->setObjectName("nomCouleur");
            photo->setStyleSheet("color:#5AA29B;");
            photo->setAlignment(Qt::AlignCenter);
            col->addWidget(photo);
        } else {
            auto *x = new QPushButton("✕ retirer");
            x->setObjectName("retirerCouleur");
            x->setCursor(Qt::PointingHandCursor);
            QObject::connect(x, &QPushButton::clicked, rangee, [retirer, i]() { retirer(i); });
            col->addWidget(x, 0, Qt::AlignHCenter);
        }
        col->addStretch();
        ligne->addLayout(col);
    }
    if (aLaFin)
        ligne->addWidget(aLaFin, 0, Qt::AlignTop);
    ligne->addStretch();
    return rangee;
}

// Fenêtre « Ajouter une couleur » : palette, code hexadécimal, nom, et aperçu de l'article recoloré par l'IA.
// Renvoie false si l'utilisateur annule.
bool demanderCouleur(QWidget *parent, ApercuCouleurs &apercu, Produit::Couleur &resultat)
{
    QDialog fenetre(parent);
    fenetre.setObjectName("fenetreCouleur");
    fenetre.setWindowTitle("Ajouter une couleur");
    fenetre.setStyleSheet(STYLE_FORMULAIRE);

    auto *carte = creerCarte("Nouvelle couleur de l'article");
    auto *ligne = new QHBoxLayout;
    ligne->setSpacing(22);

    // Aperçu (à gauche)
    auto *colApercu = new QVBoxLayout;
    auto *image = new QLabel;
    image->setObjectName("apercu");
    image->setFixedSize(190, 238);
    image->setAlignment(Qt::AlignCenter);
    image->setWordWrap(true);
    auto *legende = new QLabel(apercu.aPhoto() ? "Aperçu généré par l'IA" : "Sans photo : pastille seulement");
    legende->setObjectName("badgeIa");
    colApercu->addWidget(image);
    colApercu->addWidget(legende, 0, Qt::AlignHCenter);
    colApercu->addStretch();
    ligne->addLayout(colApercu);

    // Choix (à droite) : palette + code + nom
    auto *colChoix = new QVBoxLayout;
    colChoix->setSpacing(12);
    auto *grille = new QGridLayout;
    grille->setSpacing(8);
    auto *groupe = new QButtonGroup(&fenetre);
    for (int i = 0; i < Produit::COULEURS.size(); ++i) {
        auto *b = new QPushButton;
        b->setObjectName("pastillePalette");
        b->setCheckable(true);
        b->setFixedSize(30, 30);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(Produit::COULEURS[i].first);
        b->setStyleSheet(QString("QPushButton#pastillePalette { background:%1; }").arg(Produit::COULEURS[i].second));
        groupe->addButton(b, i);
        grille->addWidget(b, i / 7, i % 7);
    }
    auto *palette = new QWidget;
    palette->setLayout(grille);
    colChoix->addWidget(creerChamp("Palette", palette));

    auto *code = new QLineEdit("#");
    code->setMaxLength(7);
    code->setPlaceholderText("#RRGGBB");
    auto *pastille = new QLabel;
    pastille->setFixedSize(36, 36);
    auto *reconnue = new QLabel;
    reconnue->setObjectName("libelle");
    auto *ligneCode = new QHBoxLayout;
    ligneCode->setSpacing(10);
    ligneCode->addWidget(code, 1);
    ligneCode->addWidget(pastille);
    ligneCode->addWidget(reconnue, 1);
    auto *blocCode = new QWidget;
    blocCode->setLayout(ligneCode);
    colChoix->addWidget(creerChamp("Code hexadécimal", blocCode));

    auto *nom = new QLineEdit;
    nom->setMaxLength(22);
    nom->setPlaceholderText("Nom (ex : Bordeaux)");
    colChoix->addWidget(creerChamp("Nom de la couleur", nom));
    colChoix->addStretch();
    ligne->addLayout(colChoix, 1);
    corpsCarte(carte)->addLayout(ligne);

    auto *btnNon = creerBouton("Annuler", "annulerBas");
    auto *btnOk = creerBouton("Ajouter la couleur", "enregistrerBas");
    btnOk->setDefault(true);
    auto *boutons = new QHBoxLayout;
    boutons->addStretch();
    boutons->addWidget(btnNon);
    boutons->addWidget(btnOk);

    // Bandeau en dégradé en haut, comme les pages « Nouvel article » / « Modifier l'article »
    QFrame *entete = creerEntete("Ajouter une couleur",
                                 apercu.aPhoto() ? "Choisissez une couleur : l'IA montre l'article dans cette couleur."
                                                 : "Choisissez une couleur dans la palette ou tapez son code.",
                                 QString());
    entete->setFixedHeight(84);
    entete->layout()->setContentsMargins(28, 12, 28, 12);

    auto *corps = new QVBoxLayout;
    corps->setContentsMargins(20, 18, 20, 20);
    corps->setSpacing(16);
    corps->addWidget(carte);
    corps->addLayout(boutons);

    auto *principal = new QVBoxLayout(&fenetre);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(entete);
    principal->addLayout(corps);

    auto majApercu = [&]() {
        const QColor c = lireCouleur(code->text());
        if (!c.isValid()) {
            pastille->setStyleSheet("background:transparent; border:2px dashed #DCD2C1; border-radius:18px;");
            reconnue->setText(code->text().size() > 1 ? "<span style='color:#B4432F;'>code invalide</span>" : "");
            image->setPixmap(QPixmap());
            image->setText("Choisissez une couleur dans la palette ou tapez son code");
            nom->setPlaceholderText("Nom (ex : Bordeaux)");
            btnOk->setEnabled(false);
            return;
        }
        pastille->setStyleSheet(QString("background:%1; border:2px solid #DCD2C1; border-radius:18px;").arg(c.name()));
        reconnue->setText("≈ " + nomProche(c));
        nom->setPlaceholderText("Nom (ex : " + nomProche(c) + ")");
        image->setText(QString());
        image->setPixmap(apercu.vignette(c.name(), false, 190, 238));
        btnOk->setEnabled(true);
    };
    QObject::connect(groupe, &QButtonGroup::idClicked, &fenetre, [&](int i) {
        code->setText(Produit::COULEURS[i].second);
        nom->setText(Produit::COULEURS[i].first);
    });
    QObject::connect(code, &QLineEdit::textEdited, &fenetre, [&](const QString &t) {
        QString propre = t;
        propre.remove('#').remove(' ');
        propre = "#" + propre.left(6).toUpper();
        if (propre != t) {
            code->setText(propre);
            code->setCursorPosition(propre.size());
        }
        // code tapé à la main : le nom de la palette ne correspond plus
        if (groupe->checkedButton()) {
            groupe->setExclusive(false);
            groupe->checkedButton()->setChecked(false);
            groupe->setExclusive(true);
            nom->clear();
        }
    });
    QObject::connect(code, &QLineEdit::textChanged, &fenetre, majApercu);
    QObject::connect(btnNon, &QPushButton::clicked, &fenetre, &QDialog::reject);
    QObject::connect(btnOk, &QPushButton::clicked, &fenetre, &QDialog::accept);
    majApercu();
    styleFusion(&fenetre);

    if (fenetre.exec() != QDialog::Accepted)
        return false;
    const QColor c = lireCouleur(code->text());
    QString n = nom->text().trimmed();
    n.remove(';');
    resultat = {n.isEmpty() ? nomProche(c) : n, c.name().toUpper()};
    return true;
}

// =============================================================================
//  TENDANCES : anneau en pourcentages (même dessin que CommandeChart du module Commande)
// =============================================================================
namespace {
const qreal EPAISSEUR_ANNEAU = 12.0;   // épaisseur de l'anneau
const qreal ECART_ANNEAU = 2.0;        // espace (en degrés) entre deux parts
const qreal HAUTEUR_LIGNE = 19.0;      // une ligne de la légende
// mêmes couleurs que le module Commande ; « Autres » en gris
const char *const PALETTE_TENDANCES[] = {"#13878A", "#E2712B", "#5AA29B", "#5AA29B", "#0F6F74", "#E2712B"};
const char *const COULEUR_AUTRES = "#C4ECE2";
bool couleurClaire(const QColor &c) { return c.lightness() > 215; }
}

AnneauTendance::AnneauTendance(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setAttribute(Qt::WA_TranslucentBackground);
}

void AnneauTendance::setDonnees(const QList<Produit::Stat> &liste, bool couleursReelles, int maxParts)
{
    m_parts.clear();
    m_total = 0;
    int autres = 0;
    for (int i = 0; i < liste.size(); ++i) {
        const Produit::Stat &s = liste[i];
        if (s.ventes <= 0)
            continue;
        m_total += s.ventes;
        // la dernière place est gardée pour « Autres » s'il reste des articles
        if (m_parts.size() < maxParts - 1 || (m_parts.size() == maxParts - 1 && i == liste.size() - 1)) {
            QColor c = couleursReelles ? lireCouleur(s.couleur) : QColor();
            if (!c.isValid())
                c = QColor(PALETTE_TENDANCES[m_parts.size() % 6]);
            m_parts.append({s.nom, s.ventes, c});
        } else {
            autres += s.ventes;
        }
    }
    if (autres > 0)
        m_parts.append({"Autres", autres, QColor(COULEUR_AUTRES)});
    m_survol = -1;
    update();
}

int AnneauTendance::pourcentage(int i) const
{
    return m_total > 0 ? qRound(100.0 * m_parts[i].n / m_total) : 0;
}

// Carré à gauche, centré verticalement (marge pour la part agrandie au survol)
QRectF AnneauTendance::zoneAnneau() const
{
    const qreal cote = qMin<qreal>(qMin(height(), 112), width() * 0.42) - EPAISSEUR_ANNEAU - 6;
    return QRectF(EPAISSEUR_ANNEAU / 2 + 3, (height() - cote) / 2.0, cote, cote);
}

// Lignes de la légende, centrées verticalement à droite de l'anneau
QRectF AnneauTendance::ligneLegende(int i) const
{
    const QRectF r = zoneAnneau();
    const qreal x = r.right() + EPAISSEUR_ANNEAU / 2 + 14;
    const qreal h = qMin(HAUTEUR_LIGNE, height() / qreal(qMax(1, int(m_parts.size()))));
    const qreal y0 = (height() - h * m_parts.size()) / 2.0;
    return QRectF(x, y0 + i * h, width() - x, h);
}

// Part sous la souris : sur l'anneau (distance puis angle) ou sur une ligne de la légende
int AnneauTendance::partSous(const QPointF &pos) const
{
    if (m_total <= 0)
        return -1;
    for (int i = 0; i < m_parts.size(); ++i)
        if (ligneLegende(i).contains(pos))
            return i;

    const QRectF r = zoneAnneau();
    const QPointF c = r.center();
    const qreal dx = pos.x() - c.x(), dy = c.y() - pos.y();
    const qreal dist = qSqrt(dx * dx + dy * dy);
    const qreal rayon = r.width() / 2.0;
    if (dist < rayon - EPAISSEUR_ANNEAU || dist > rayon + EPAISSEUR_ANNEAU)
        return -1;
    qreal angle = qRadiansToDegrees(qAtan2(dx, dy));   // depuis midi, sens des aiguilles d'une montre
    if (angle < 0)
        angle += 360;
    qreal debut = 0;
    for (int i = 0; i < m_parts.size(); ++i) {
        const qreal span = 360.0 * m_parts[i].n / m_total;
        if (angle >= debut && angle < debut + span)
            return i;
        debut += span;
    }
    return -1;
}

void AnneauTendance::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = zoneAnneau();

    // fond de l'anneau
    QPen fond(QColor("#E4EFEA"), EPAISSEUR_ANNEAU);
    fond.setCapStyle(Qt::FlatCap);
    p.setPen(fond);
    p.drawEllipse(r);

    QFont f = font();
    f.setFamily("DS Manrope");

    if (m_total <= 0) {   // aucune vente : anneau vide et message
        f.setPixelSize(12);
        p.setFont(f);
        p.setPen(QColor("#5AA29B"));
        const qreal x = r.right() + EPAISSEUR_ANNEAU / 2 + 14;
        Langue::drawText(p, QRectF(x, 0, width() - x, height()), Qt::AlignVCenter | Qt::AlignLeft | Qt::TextWordWrap, m_vide);
        return;
    }

    // parts : drawArc compte en 1/16 de degré, à partir de 3 h, sens inverse des aiguilles
    const qreal ecart = m_parts.size() > 1 ? ECART_ANNEAU : 0;
    qreal debut = 90.0;   // midi
    for (int i = 0; i < m_parts.size(); ++i) {
        const Part &part = m_parts[i];
        const qreal span = 360.0 * part.n / m_total;
        const qreal epaisseur = i == m_survol ? EPAISSEUR_ANNEAU + 5 : EPAISSEUR_ANNEAU;
        const int a = qRound((debut - ecart / 2) * 16), l = -qRound((span - ecart) * 16);
        if (couleurClaire(part.couleur)) {   // blanc, crème... : fin contour pour rester visible
            QPen bord(QColor("#DCD2C1"), epaisseur + 2);
            bord.setCapStyle(Qt::FlatCap);
            p.setPen(bord);
            p.drawArc(r, a, l);
        }
        QPen pp(part.couleur, epaisseur);
        pp.setCapStyle(Qt::FlatCap);
        p.setPen(pp);
        p.drawArc(r, a, l);
        debut -= span;
    }

    // centre : la part survolée, sinon la plus vendue (la première du classement)
    const int c = m_survol >= 0 ? m_survol : 0;
    const QColor couleurCentre = couleurClaire(m_parts[c].couleur) || m_parts[c].nom == "Autres"
                                     ? QColor("#0F6F74") : m_parts[c].couleur;
    f.setBold(true);
    f.setPixelSize(qMax(13, int(r.height() / 4.0)));
    p.setFont(f);
    p.setPen(couleurCentre);
    const QRectF haut(r.left(), r.center().y() - r.height() / 4.0, r.width(), r.height() / 3.0);
    Langue::drawText(p, haut, Qt::AlignHCenter | Qt::AlignBottom, QString("%1%").arg(pourcentage(c)));
    f.setBold(false);
    f.setPixelSize(qMax(9, int(r.height() / 9.5)));
    p.setFont(f);
    p.setPen(QColor("#5AA29B"));
    const qreal interieur = r.width() - 2 * EPAISSEUR_ANNEAU - 4;
    Langue::drawText(p, QRectF(r.center().x() - interieur / 2, haut.bottom(), interieur, r.height() / 5.0),
               Qt::AlignHCenter | Qt::AlignTop, p.fontMetrics().elidedText(m_parts[c].nom, Qt::ElideRight, int(interieur)));

    // légende : pastille, nom, pourcentage (comme « Répartition des commandes »)
    for (int i = 0; i < m_parts.size(); ++i) {
        const QRectF ligne = ligneLegende(i);
        const bool survol = i == m_survol;

        p.setPen(couleurClaire(m_parts[i].couleur) ? QPen(QColor("#C4ECE2"), 1) : Qt::NoPen);
        p.setBrush(m_parts[i].couleur);
        p.drawEllipse(QPointF(ligne.left() + 4.5, ligne.center().y()), 4.5, 4.5);
        p.setBrush(Qt::NoBrush);

        f.setPixelSize(12);
        f.setBold(true);
        p.setFont(f);
        const QString pct = QString("%1%").arg(pourcentage(i));
        const int lPct = p.fontMetrics().horizontalAdvance("100%") + 2;
        p.setPen(QColor(survol ? "#0F6F74" : "#1DA19F"));
        Langue::drawText(p, QRectF(ligne.right() - lPct, ligne.top(), lPct, ligne.height()),
                   Qt::AlignRight | Qt::AlignVCenter, pct);

        f.setBold(survol);
        p.setFont(f);
        p.setPen(QColor("#0F6F74"));
        const QRectF zoneNom(ligne.left() + 15, ligne.top(), ligne.width() - 15 - lPct - 6, ligne.height());
        Langue::drawText(p, zoneNom, Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(m_parts[i].nom, Qt::ElideRight, int(zoneNom.width())));
    }
}

void AnneauTendance::mouseMoveEvent(QMouseEvent *event)
{
    const int i = partSous(event->position());
    if (i != m_survol) {
        m_survol = i;
        update();
    }
    if (i >= 0)
        QToolTip::showText(event->globalPosition().toPoint(),
                           QString("%1 : %2 vente%3 (%4 %)").arg(m_parts[i].nom).arg(m_parts[i].n)
                               .arg(m_parts[i].n > 1 ? "s" : "").arg(pourcentage(i)), this);
    else
        QToolTip::hideText();
}

void AnneauTendance::leaveEvent(QEvent *)
{
    m_survol = -1;
    update();
}

} // namespace ProduitInterface

using namespace ProduitInterface;

// =============================================================================
// MODULE PRODUIT : page Produits (méthodes de MainWindow déclarées dans mainwindow.h)
// =============================================================================

// ---------- Plein écran : positions de la page Produits ----------
// (coordonnées dans pageProduits, qui commence sous la barre du haut et à droite de la sidebar)
void MainWindow::placerElementsProduits()
{
    const int L = ui->stackModules->width();
    const int H = ui->stackModules->height();

    // ---------- En haut à droite : « Essayage », « Devis », « Imprimer », « + Ajouter un article » ----------
    QList<QPushButton *> boutons = {ui->btnAjouter, ui->btnPdf};
    if (m_btnDevis)
        boutons << m_btnDevis;
    if (m_btnEssayage)
        boutons << m_btnEssayage;
    if (m_btnBalanceProd)   // Arduino : entrée en stock (balance + couleur)
        boutons << m_btnBalanceProd;
    int droite = L - 24;   // plus de bannière (vêtements + phrase) : les boutons sont tout à droite
    for (QPushButton *b : boutons) {
        b->setGeometry(droite - b->width(), 18, b->width(), 38);
        droite = b->x() - 12;
    }

    // ---------- Filtres : Genre, Stock, Matière, Tri ----------
    // Sur la ligne des saisons s'il y a la place, sinon sur une 2e ligne juste en dessous.
    QList<QComboBox *> filtres;
    if (m_comboGenre)
        filtres << m_comboGenre;
    if (m_comboStock)
        filtres << m_comboStock;
    filtres << ui->comboMatiere << ui->comboTri;
    int largeurFiltres = -10;
    for (QComboBox *c : filtres)
        largeurFiltres += c->width() + 10;
    const int finPastilles = ui->chip5->x() + ui->chip5->width();
    const bool uneLigne = L - 24 - largeurFiltres >= finPastilles + 16;
    const int yFiltres = uneLigne ? 98 : 142;
    int x = uneLigne ? L - 24 - largeurFiltres : 24;
    for (QComboBox *c : filtres) {
        c->setGeometry(x, yFiltres, c->width(), 36);
        x += c->width() + 10;
    }
    const int yCartes = uneLigne ? 142 : 188;

    // Panneau des tendances à droite, cartes dans tout l'espace restant
    ui->panneau->setGeometry(L - 24 - 290, yCartes + 6, 290, qMin(566, H - yCartes - 54));
    ui->zoneCartes->setGeometry(24, yCartes, ui->panneau->x() - 8 - 24, H - yCartes - 48);
    ui->compteur->move(24, H - 42);
    placerTendances();

    // Page ouverte (formulaire, détail, impression) : toute la page Produits, sous la barre du haut
    if (m_pageForm && m_pagePleine)
        m_pageForm->setGeometry(0, 0, L, H);
    else if (m_pageForm)
        m_pageForm->setGeometry(24, 92, L - 48, H - 122);
}

// Panneau « Tendances » : titre, puis trois sections (titre + anneau) qui se partagent la hauteur
void MainWindow::placerTendances()
{
    if (!m_anneauxTendance[0])
        return;
    QLabel *titres[] = {ui->trendSection68, ui->trendSection276, ui->trendSection412};
    const int haut = 66;
    const int largeur = ui->panneau->width() - 32;
    const int section = (ui->panneau->height() - haut - 8) / 3;
    for (int i = 0; i < 3; ++i) {
        const int y = haut + i * section;
        titres[i]->setGeometry(16, y, largeur, 20);
        m_anneauxTendance[i]->setGeometry(16, y + 22, largeur, section - 28);
    }
}

// Une carte = 226 px + 14 px d'espace ; on garde la place de la barre de défilement
int MainWindow::colonnesCartes() const
{
    const int largeur = ui->zoneCartes->width() - 18;
    return qMax(1, (largeur + 14) / (226 + 14));
}

void MainWindow::initialiserModuleProduits()
{
    ui->zoneCartes->viewport()->setAutoFillBackground(false);

    // ---------- Métiers : tri, filtres et recherche (chaque changement réaffiche les cartes) ----------
    ui->comboTri->clear();
    ui->comboTri->addItems({"Trier : Nom (A → Z)", "Trier : Nom (Z → A)", "Trier : Prix croissant",
                            "Trier : Prix décroissant", "Trier : Plus récents", "Trier : Plus vendus"});
    connect(ui->comboTri, &QComboBox::currentIndexChanged, this, [this]() { afficherProduits(); });
    connect(ui->comboMatiere, &QComboBox::currentIndexChanged, this, [this]() { afficherProduits(); });

    // Filtres « Genre » et « Disponibilité au stock » (à côté de la matière et du tri)
    m_comboGenre = new QComboBox(ui->pageProduits);
    m_comboGenre->setObjectName("comboGenre");
    m_comboGenre->addItem("Genre : tous", QString());
    for (const QString &g : Produit::GENRES)
        m_comboGenre->addItem("Genre : " + g, g);
    m_comboGenre->setToolTip("Montrer seulement les articles de ce genre");
    m_comboStock = new QComboBox(ui->pageProduits);
    m_comboStock->setObjectName("comboStock");
    m_comboStock->addItem("Stock : tout", 0);
    m_comboStock->addItem("Stock : disponible", 1);
    m_comboStock->addItem("Stock : faible (≤ 2)", 2);
    m_comboStock->addItem("Stock : en rupture", 3);
    m_comboStock->setToolTip("Disponibilité au stock (paquets, toutes les couleurs)");
    for (QComboBox *c : {m_comboGenre, m_comboStock}) {
        connect(c, &QComboBox::currentIndexChanged, this, [this]() { afficherProduits(); });
        c->show();
    }

    // Nouveau style des 4 listes : pilules blanches en dégradé, flèche ronde, liste déroulante arrondie ;
    // une liste qui filtre (autre chose que « tous ») passe en turquoise clair pour se voir tout de suite
    m_comboGenre->resize(170, 36);
    m_comboStock->resize(190, 36);
    ui->comboMatiere->resize(190, 36);
    ui->comboTri->resize(210, 36);
    for (QComboBox *c : {m_comboGenre, m_comboStock, ui->comboMatiere, ui->comboTri}) {
        c->setCursor(Qt::PointingHandCursor);
        c->setStyleSheet(
            "QComboBox{background:#FFFDF8;"
            "border:1px solid #EAE2D5;border-radius:18px;padding:0 34px 0 16px;color:#13878A;"
            "font-size:12px;font-weight:bold;}"
            "QComboBox:hover{border-color:#13878A;background:#FFFDF8;}"
            "QComboBox[actif=\"true\"]{background:#F3EDE3;"
            "border:1px solid #13878A;color:#13878A;}"
            "QComboBox::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:24px;height:24px;"
            "margin-right:6px;border:none;border-radius:12px;background:#F3EDE3;}"
            "QComboBox::down-arrow{image:url(:/icons/chevron_bas.png);width:10px;height:10px;}"
            "QComboBox QAbstractItemView{background:white;color:#16363A;border:1px solid #EAE2D5;border-radius:12px;"
            "padding:6px;outline:0;selection-background-color:#F3EDE3;selection-color:#13878A;font-size:12px;}"
            "QComboBox QAbstractItemView::item{min-height:30px;padding:0 10px;border-radius:8px;}");
        connect(c, &QComboBox::currentIndexChanged, this, [c](int i) {
            c->setProperty("actif", c != nullptr && i > 0 && c->objectName() != "comboTri");
            c->style()->unpolish(c);
            c->style()->polish(c);
        });
    }
    // La barre de recherche du haut est commune : elle ne filtre les produits que sur la page Produits
    connect(ui->topSearch, &QLineEdit::textChanged, this, [this]() {
        if (moduleActif(ui->pageProduits))
            afficherProduits();
    });

    // Pastilles de saison : une seule sélectionnée à la fois
    auto *groupeSaisons = new QButtonGroup(this);
    groupeSaisons->setExclusive(true);
    QPushButton *chips[] = {ui->chip1, ui->chip2, ui->chip3, ui->chip4, ui->chip5};
    for (int i = 0; i < 5; ++i) {
        chips[i]->setCheckable(true);
        chips[i]->setCursor(Qt::PointingHandCursor);
        groupeSaisons->addButton(chips[i], i);   // 0 = Toutes, 1..4 = SAISONS[0..3]
    }
    ui->chip1->setChecked(true);
    connect(groupeSaisons, &QButtonGroup::idClicked, this, [this]() { afficherProduits(); });

    // Métier : impression du catalogue (aperçu, nombre d'exemplaires, PDF / PNG / imprimante)
    ui->btnPdf->setText("Imprimer");
    ui->btnPdf->resize(120, ui->btnPdf->height());
    ui->btnPdf->setCursor(Qt::PointingHandCursor);
    ui->btnPdf->setToolTip("Aperçu du catalogue, nombre d'exemplaires, PDF / PNG / imprimante");

    ui->btnAjouter->setCursor(Qt::PointingHandCursor);

    // ---------- Panneau « Tendances » : trois anneaux en pourcentages ----------
    // (les anciennes lignes nom / valeur / barre du .ui ne sont plus affichées)
    for (QWidget *w : ui->panneau->findChildren<QWidget *>())
        if (w->objectName().startsWith("trendNom") || w->objectName().startsWith("trendVal")
            || w->objectName().startsWith("trendBar"))
            w->hide();
    for (int i = 0; i < 3; ++i) {
        m_anneauxTendance[i] = new AnneauTendance(ui->panneau);
        m_anneauxTendance[i]->show();
    }
    placerTendances();

    // ---------- Barre de défilement des cartes : blanche et arrondie (page Produits seulement) ----------
    ui->zoneCartes->verticalScrollBar()->setStyleSheet(
        "QScrollBar:vertical { background:rgba(255,255,255,0.40); width:12px; margin:0; border:none;"
        "                      border-radius:6px; }"
        "QScrollBar::handle:vertical { background:white; border:1px solid #EAE2D5; border-radius:5px;"
        "                              min-height:40px; margin:0 1px; }"
        "QScrollBar::handle:vertical:hover { background:#FAF6EF; border-color:#DCD2C1; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; border:none; background:none; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background:none; }");

#ifdef AVEC_COMMANDE   // devis : avec le module Commande
    // Devis (remplace la facture pro forma) : liste des devis, réponses des clients, nouveau devis
    m_btnDevis = new QPushButton("Devis", ui->pageProduits);
    m_btnDevis->setObjectName("btnDevis");
    m_btnDevis->resize(120, ui->btnPdf->height());
    m_btnDevis->setCursor(Qt::PointingHandCursor);
    m_btnDevis->setToolTip("Devis envoyés aux clients (Confirmer / Refuser par e-mail) et nouveau devis");
    m_btnDevis->setStyleSheet("QPushButton#btnDevis{background:white;color:#13878A;border:1px solid #DCD2C1;border-radius:8px;"
                              "font-weight:bold;}QPushButton#btnDevis:hover{background:#F3EDE3;}"
                              "QPushButton#btnDevis:disabled{color:#5AA29B;}");
    m_btnDevis->show();
    connect(m_btnDevis, &QPushButton::clicked, this, [this]() { ouvrirListeDevis(); });
#endif

    // Essayage IA : corps généré (Femme / Homme, taille), toute la collection sur ce corps
    m_btnEssayage = new QPushButton("Essayage", ui->pageProduits);
    m_btnEssayage->setObjectName("btnEssayage");
    m_btnEssayage->resize(130, 38);
    m_btnEssayage->setCursor(Qt::PointingHandCursor);
    m_btnEssayage->setToolTip("Essayage : photos réalistes d'un corps sans visage portant les articles");
    m_btnEssayage->setStyleSheet("QPushButton#btnEssayage{background:white;color:#13878A;border:1px solid #DCD2C1;"
                                 "border-radius:8px;font-weight:bold;}QPushButton#btnEssayage:hover{background:#F3EDE3;}"
                                 "QPushButton#btnEssayage:pressed{background:#F3EDE3;}"
                                 "QPushButton#btnEssayage:disabled{color:#5AA29B;}");
    m_btnEssayage->show();
    connect(m_btnEssayage, &QPushButton::clicked, this, [this]() { ouvrirEssayage(0); });
#ifdef AVEC_COMMANDE
    Devis::preparerBase();   // table DEVIS + COMMANDE.A_FABRIQUER (créées toutes seules si elles manquent)
#endif
}

// Liste "Toutes matières" : matières des paquets enregistrés (la sélection actuelle est gardée)
void MainWindow::remplirMatieres(const QList<Produit> &tous)
{
    QStringList matieres;
    for (const Produit &p : tous)
        if (!p.matiere().isEmpty() && !matieres.contains(p.matiere(), Qt::CaseInsensitive))
            matieres << p.matiere();
    matieres.sort(Qt::CaseInsensitive);

    const QString actuelle = ui->comboMatiere->currentData().toString();
    QSignalBlocker bloque(ui->comboMatiere);   // pas de réaffichage pendant qu'on remplit la liste
    ui->comboMatiere->clear();
    ui->comboMatiere->addItem("Matière : toutes", QString());
    for (const QString &m : matieres)
        ui->comboMatiere->addItem("Matière : " + m, m);
    const int i = actuelle.isEmpty() ? 0 : ui->comboMatiere->findData(actuelle);
    ui->comboMatiere->setCurrentIndex(i > 0 ? i : 0);
    ui->comboMatiere->setProperty("actif", ui->comboMatiere->currentIndex() > 0);
}

// Applique la recherche, le filtre saison, le filtre matière puis le tri choisi
QList<Produit> MainWindow::filtrerEtTrier(const QList<Produit> &tous) const
{
    // 1) Saison choisie dans les pastilles ("" = toutes)
    QString saison;
    QPushButton *chips[] = {ui->chip2, ui->chip3, ui->chip4, ui->chip5};
    for (int i = 0; i < 4; ++i)
        if (chips[i]->isChecked())
            saison = SAISONS[i].code;

    // 2) Matière ("" = toutes)
    const QString matiere = ui->comboMatiere->currentData().toString();

    // 2 bis) Genre ("" = tous ; Femme et Homme montrent aussi les articles mixtes) et disponibilité au stock
    const QString genre = m_comboGenre ? m_comboGenre->currentData().toString() : QString();
    const int stock = m_comboStock ? m_comboStock->currentData().toInt() : 0;

    // 3) Recherche : chaque mot tapé doit se trouver dans le nom, la catégorie, la matière,
    //    la couleur, la saison ou la description (sans tenir compte des accents ni des majuscules)
    const QStringList mots = sansAccents(ui->topSearch->text()).split(' ', Qt::SkipEmptyParts);

    QList<Produit> resultat;
    for (const Produit &p : tous) {
        if (!saison.isEmpty() && p.saison() != saison)
            continue;
        if (!matiere.isEmpty() && p.matiere().compare(matiere, Qt::CaseInsensitive) != 0)
            continue;
        if (!genre.isEmpty() && p.genre() != genre)   // Homme = seulement les articles Homme (de même pour chaque genre)
            continue;
        if ((stock == 1 && p.stockPaquets() <= 0) || (stock == 2 && (p.stockPaquets() <= 0 || p.stockPaquets() > 2))
            || (stock == 3 && p.stockPaquets() > 0))
            continue;
        if (!mots.isEmpty()) {
            QString nomSaison;
            for (const Saison &sa : SAISONS)
                if (sa.code == p.saison())
                    nomSaison = sa.nom;
            const QString texte = sansAccents(QStringList{p.nom(), p.categorie(), p.matiere(), p.couleur(), p.genre(),
                                                          p.couleurCode(), nomSaison, p.typeTissu(), p.description()}.join(' '));
            bool trouve = true;
            for (const QString &m : mots)
                if (!texte.contains(m)) {
                    trouve = false;
                    break;
                }
            if (!trouve)
                continue;
        }
        resultat.append(p);
    }

    // 4) Tri
    const int tri = ui->comboTri->currentIndex();
    auto parNom = [](const Produit &a, const Produit &b) {
        return QString::localeAwareCompare(a.nom(), b.nom()) < 0;
    };
    switch (tri) {
    case 0:   // Nom A -> Z
        std::stable_sort(resultat.begin(), resultat.end(), parNom);
        break;
    case 1:   // Nom Z -> A
        std::stable_sort(resultat.begin(), resultat.end(),
                         [&](const Produit &a, const Produit &b) { return parNom(b, a); });
        break;
    case 2:   // Prix du paquet croissant
        std::stable_sort(resultat.begin(), resultat.end(),
                         [](const Produit &a, const Produit &b) { return a.prixPaquet() < b.prixPaquet(); });
        break;
    case 3:   // Prix du paquet décroissant
        std::stable_sort(resultat.begin(), resultat.end(),
                         [](const Produit &a, const Produit &b) { return a.prixPaquet() > b.prixPaquet(); });
        break;
    case 4:   // Plus récents : plus grand identifiant d'abord
        std::stable_sort(resultat.begin(), resultat.end(),
                         [](const Produit &a, const Produit &b) { return a.id() > b.id(); });
        break;
    case 5: { // Plus vendus : quantités vendues dans les commandes (CONTENIR)
        const QMap<int, int> ventes = Produit::ventesParProduit();
        std::stable_sort(resultat.begin(), resultat.end(), [&](const Produit &a, const Produit &b) {
            return ventes.value(a.id(), 0) > ventes.value(b.id(), 0);
        });
        break;
    }
    default:
        break;
    }
    return resultat;
}

void MainWindow::on_btnAjouter_clicked()
{
    formulaire(0);
}

// Construit la liste des cartes, groupées par saison
void MainWindow::afficherProduits()
{
    // Lecture dans Oracle : c'est la classe Produit qui fait la requête (aucun SQL ici)
    QString erreurLecture;
    const QList<Produit> tous = Produit::lister(&erreurLecture);
    remplirMatieres(tous);
    const QList<Produit> produits = filtrerEtTrier(tous);   // recherche + filtres + tri

    // Index de la saison du produit dans SAISONS (-1 = pas encore définie)
    auto indexSaison = [](const Produit &p) {
        for (int i = 0; i < SAISONS.size(); ++i)
            if (SAISONS[i].code == p.saison())
                return i;
        return -1;
    };

    // Une carte de produit
    auto creerCarte = [this, &indexSaison](const Produit &p) {
        auto *carte = new QFrame;
        carte->setObjectName("carte");
        carte->setFixedSize(226, 236);

        auto *tuile = new QLabel(carte);   // image de l'article (ou image par défaut)
        tuile->setObjectName("carteTuile");
        tuile->setGeometry(1, 1, 224, 100);
        QPixmap pm = vignette(p.image(), 224, 100);
        if (pm.isNull()) {   // pas d'image : cintre gris-bleu sur fond clair
            tuile->setAlignment(Qt::AlignCenter);
            tuile->setStyleSheet("background:#F3EDE3; border-top-left-radius:11px; "
                                 "border-top-right-radius:11px;");
            pm = QPixmap(":/icons/placeholder.png")
                     .scaledToHeight(58, Qt::SmoothTransformation);
        }
        tuile->setPixmap(pm);

        const int indexS = indexSaison(p);
        if (indexS >= 0) {
            auto *badge = new QLabel(SAISONS[indexS].nom, carte);
            badge->setGeometry(10, 10, 78, 22);
            badge->setAlignment(Qt::AlignCenter);
            badge->setStyleSheet(QString("background:rgba(255,255,255,0.88); color:%1; border-radius:11px; "
                                         "font-size:11px; font-weight:bold;").arg(SAISONS[indexS].couleur));
        }

        // paquets en stock (toutes couleurs) ; « Rupture » en rouge quand il n'y en a plus
        auto *badgeStock = new QLabel(p.stockPaquets() == 0 ? QString("Rupture")
                                                            : QString("%1 en stock").arg(p.stockPaquets()), carte);
        badgeStock->setAlignment(Qt::AlignCenter);
        badgeStock->setStyleSheet(p.stockPaquets() == 0
                                      ? "background:#F6E1DA; color:#B4432F; border-radius:11px; font-size:11px; font-weight:bold;"
                                      : "background:rgba(255,255,255,0.9); color:#13878A; border-radius:11px; "
                                        "font-size:11px; font-weight:bold;");
        const int largeurBadge = badgeStock->fontMetrics().horizontalAdvance(badgeStock->text()) + 22;
        badgeStock->setGeometry(226 - 10 - largeurBadge, 10, largeurBadge, 22);
        badgeStock->setToolTip(p.stockPaquets() == 0 ? "Rupture de stock : lancez une demande de production"
                                                     : "Paquets en stock (toutes les couleurs)");

        auto *lNom = new QLabel(p.nom(), carte);
        lNom->setObjectName("carteNom");
        lNom->setGeometry(12, 106, 205, 22);
        lNom->setToolTip(p.nom());

        auto *dot = new QLabel(carte);
        dot->setObjectName("carteDot");
        dot->setGeometry(12, 136, 12, 12);
        dot->setStyleSheet("background:" + (p.couleurCode().isEmpty() ? codeCouleur(p.couleur()) : p.couleurCode()) + ";");

        QStringList details = {p.couleur(), p.categorie()};
        if (!p.matiere().isEmpty())
            details << p.matiere();
        auto *lDetail = new QLabel(details.join(" · "), carte);
        lDetail->setObjectName("carteDetail");
        lDetail->setGeometry(30, 132, 185, 20);

        auto *lStock = new QLabel(QString("Paquet XS → XXL · %1 pièces").arg(p.totalPieces()), carte);
        lStock->setObjectName("cartePaquet");
        lStock->setGeometry(12, 154, 205, 18);

        auto *lPrix = new QLabel(QString::number(p.prixPaquet(), 'f', 3) + " DT / paquet", carte);
        lPrix->setObjectName("cartePrix");
        lPrix->setGeometry(12, 170, 205, 22);

        const int id = p.id();
        auto *zoneClic = new QPushButton(carte);   // clic sur la carte -> page détaillée de l'article
        zoneClic->setGeometry(0, 0, 226, 196);
        zoneClic->setFlat(true);
        zoneClic->setStyleSheet("QPushButton { background:transparent; border:none; }"
                                "QPushButton:hover { background:rgba(0,107,112,0.05); border-radius:12px; }");
        zoneClic->setCursor(Qt::PointingHandCursor);
        zoneClic->setToolTip("Voir le détail de l'article");
        connect(zoneClic, &QPushButton::clicked, this, [this, id]() { detail(id); });

        auto *btnModif = new QPushButton("✎  Modifier", carte);
        btnModif->setObjectName("carteModif");
        btnModif->setGeometry(12, 198, 150, 30);
        btnModif->setCursor(Qt::PointingHandCursor);
        connect(btnModif, &QPushButton::clicked, this, [this, id]() { formulaire(id); });

        auto *btnSuppr = new QPushButton("✕", carte);
        btnSuppr->setObjectName("carteSuppr");
        btnSuppr->setGeometry(170, 198, 44, 30);
        btnSuppr->setCursor(Qt::PointingHandCursor);
        connect(btnSuppr, &QPushButton::clicked, this, [this, id]() { supprimer(id); });
        return carte;
    };

    auto *contenu = new QWidget;
    contenu->setAutoFillBackground(false);
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(0, 0, 0, 0);
    pile->setSpacing(10);

    // Ordre des groupes : nouveaux articles, saison en cours, fin de saison, puis les autres
    const int cour = ((QDate::currentDate().month() % 12) / 3 + 3) % 4;
    const int prec = (cour + 3) % 4;
    // Tri par défaut (Nom A -> Z) : cartes groupées par saison.
    // Autre tri choisi : une seule liste dans l'ordre du tri (sinon le n°1 pourrait être en bas de page).
    const int TOUS = 99;
    const bool parSaison = ui->comboTri->currentIndex() == 0;
    const QList<int> ordre = parSaison ? QList<int>{-1, cour, prec, (cour + 1) % 4, (cour + 2) % 4}
                                       : QList<int>{TOUS};

    for (int g : ordre) {
        QList<Produit> liste;
        for (const Produit &p : produits)
            if (g == TOUS || indexSaison(p) == g)
                liste.append(p);
        if (liste.isEmpty())
            continue;

        QString statut;
        if (g == cour)
            statut = "<span style='color:#13878A;'>● De saison</span>";
        else if (g == prec)
            statut = "<span style='color:#E2712B;'>● Fin de saison</span>";
        else if (g < 0)
            statut = "<span style='color:#4B6461;'>saison à définir par l'IA</span>";
        QString titreGroupe = g < 0 ? QString("Nouveaux articles") : (g == TOUS ? QString() : SAISONS[g].nom);
        if (g == TOUS) {   // ex : "Trier : Plus vendus" -> "Plus vendus"
            titreGroupe = ui->comboTri->currentText().section(':', 1).trimmed();
            statut.clear();
        }
        pile->addWidget(new QLabel(
            QString("<span style='font-size:15px;font-weight:bold;color:#13878A;'>%1</span> &nbsp; %2 &nbsp; "
                    "<span style='color:#4B6461;'>%3 paquet(s)</span>")
                .arg(titreGroupe, statut)
                .arg(liste.size())));

        auto *zone = new QWidget;
        auto *grille = new QGridLayout(zone);
        grille->setContentsMargins(0, 0, 0, 0);
        grille->setSpacing(14);
        grille->setAlignment(Qt::AlignTop | Qt::AlignLeft);
        m_colonnes = colonnesCartes();   // 3 cartes par ligne en 1280 px, plus en plein écran
        for (int i = 0; i < liste.size(); ++i)
            grille->addWidget(creerCarte(liste[i]), i / m_colonnes, i % m_colonnes);
        pile->addWidget(zone);
        pile->addSpacing(8);
    }

    if (produits.isEmpty()) {
        QString message;
        if (!erreurLecture.isEmpty())
            message = "Impossible de lire la base :\n" + erreurLecture;
        else if (tous.isEmpty())
            message = "Aucun paquet pour le moment.\nCliquez sur « + Ajouter un article ».";
        else
            message = "Aucun paquet ne correspond à votre recherche ou à vos filtres.";
        auto *vide = new QLabel(message);
        vide->setStyleSheet("color:#4B6461; font-size:13px; background:transparent;");
        pile->addWidget(vide);
    }
    pile->addStretch();
    ui->zoneCartes->setWidget(contenu);   // remplace (et supprime) l'ancien contenu

    // Compteurs (la saison est calculée en C++, on compte donc sur la liste déjà lue)
    const int n = tous.size();
    ui->compteur->setText(produits.size() == n ? QString("Affichage de %1 paquet(s)").arg(n)
                                               : QString("Affichage de %1 paquet(s) sur %2").arg(produits.size()).arg(n));
    ui->chip1->setText(QString("Toutes (%1)").arg(n));
    afficherTendances();   // les ventes peuvent avoir changé (produit supprimé, nouvelle commande)
    QPushButton *chips[] = {ui->chip2, ui->chip3, ui->chip4, ui->chip5};
    for (int i = 0; i < 4; ++i) {
        int nb = 0;
        for (const Produit &p : tous)
            if (p.saison() == SAISONS[i].code)
                ++nb;
        chips[i]->setText(QString("%1 (%2)").arg(SAISONS[i].nom).arg(nb));
    }
}

// Affiche ou cache le catalogue (cartes, filtres, tendances) : il est remplacé par le formulaire
void MainWindow::basculerCatalogue(bool visible)
{
    QWidget *elements[] = {ui->chip1, ui->chip2, ui->chip3, ui->chip4, ui->chip5, ui->comboMatiere,
                           ui->comboTri, ui->compteur, ui->zoneCartes, ui->panneau};
    for (QWidget *w : elements)
        w->setVisible(visible);
    for (QWidget *w : {static_cast<QWidget *>(m_comboGenre), static_cast<QWidget *>(m_comboStock)})
        if (w)
            w->setVisible(visible);
    if (m_btnEssayage)
        m_btnEssayage->setEnabled(visible);
    ui->btnAjouter->setEnabled(visible);
    ui->btnPdf->setEnabled(visible);
    if (m_btnDevis)
        m_btnDevis->setEnabled(visible);
}

// Ferme le formulaire et réaffiche le catalogue
void MainWindow::fermerFormulaire()
{
    if (m_pageForm) {
        m_pageForm->deleteLater();
        m_pageForm = nullptr;
    }
    basculerCatalogue(true);
}

// Ouvre une page (formulaire, détail ou impression) à la place du catalogue, dans la page Produits
QFrame *MainWindow::ouvrirPage(bool pleinePage)
{
    auto *page = new QFrame(ui->pageProduits);   // dans la page Produits du stackModules
    page->setObjectName("pageForm");
    m_pagePleine = pleinePage;
    m_pageForm = page;
    placerElementsProduits();   // position de la page (pleine page : toute la page Produits)
    page->setStyleSheet(STYLE_FORMULAIRE);   // même style pour toutes les pages (formulaire, détail, impression)
    basculerCatalogue(false);
    page->show();
    page->raise();
    return page;
}

// Formulaire d'ajout (id = 0) ou de modification (id > 0) d'un paquet, dans le même style que
// « Nouvelle commande » : bandeau en dégradé, cartes par section, libellés au-dessus des champs,
// barre du bas avec le prix du paquet et les boutons. Aucun SQL ici : tout passe par la classe Produit.
void MainWindow::formulaire(int id)
{
    if (m_pageForm)
        return;   // une page est déjà ouverte
    QFrame *page = ouvrirPage(true);

    auto carte = [](const QString &titre, QWidget *aDroite = nullptr) { return creerCarte(titre, aDroite); };
    auto champ = [](const QString &libelle, QWidget *w) { return creerChamp(libelle, w); };
    QFrame *entete = creerEntete(id ? "Modifier l'article" : "Nouvel article",
                                 "Renseignez l'article, puis le stock, la composition et le prix de chaque couleur. "
                                 "L'IA propose la saison automatiquement.",
                                 QString("PRD-%1").arg(id ? id : Produit::prochainId(), 4, 10, QChar('0')));

    // ---------- Carte 1 : informations générales ----------
    auto *nom = new QLineEdit;
    nom->setMaxLength(100);
    nom->setPlaceholderText("Ex : Pantalon lin été");

    auto *categorie = new QComboBox;
    preparerListe(categorie, {"Pantalon", "Robe", "Jupe", "Pull", "Kaftan", "Chemise", "Veste"},
                  Produit::listerCategories(), "catégorie", page);
    auto *matiere = new QComboBox;
    preparerListe(matiere, {"Lin", "Laine", "Coton", "Soie", "Viscose", "Velours", "Denim", "Satin"},
                  Produit::listerMatieres(), "matière", page);
    auto *tissu = new QComboBox;
    preparerListe(tissu, Produit::tissusConnus(), Produit::listerTypesTissu(), "type de tissu", page);
    tissu->setCurrentIndex(tissu->findText("Toile"));
    tissu->setProperty("dernier", tissu->currentIndex());

    // Couleur : liste + "Autre couleur…" (code hexadécimal reconnu en direct)
    auto *couleur = new QComboBox;
    for (const auto &c : COULEURS) {
        QPixmap pastille(14, 14);
        pastille.fill(QColor(c.second));
        couleur->addItem(QIcon(pastille), c.first);
    }
    couleur->addItem("Autre couleur…");
    const int iAutre = couleur->count() - 1;

    // Genre (filtre « Genre » et essayage IA) : proposé d'après la catégorie, modifiable
    auto *genre = new QComboBox;
    for (const QString &g : Produit::GENRES)
        genre->addItem(g, g);
    auto genreTouche = std::make_shared<bool>(false);   // l'utilisateur a choisi lui-même
    auto proposerGenre = [=]() {
        if (!*genreTouche)
            genre->setCurrentIndex(genre->findData(Produit::deduireGenre(categorie->currentText(), nom->text())));
    };
    connect(categorie, &QComboBox::currentTextChanged, page, proposerGenre);
    connect(genre, &QComboBox::activated, page, [genreTouche]() { *genreTouche = true; });
    proposerGenre();

    auto *fournisseur = new QComboBox;   // clé étrangère ID_FOURNISSEUR
    fournisseur->addItem("Choisir un fournisseur…", 0);
    for (const auto &f : Produit::listerFournisseurs())
        fournisseur->addItem(f.second, f.first);

    // Ligne "Autre couleur" : nom + code #RRGGBB + pastille + couleur reconnue
    auto *autre = new QWidget;
    auto *ligneAutre = new QHBoxLayout(autre);
    ligneAutre->setContentsMargins(0, 0, 0, 0);
    ligneAutre->setSpacing(12);
    auto *autreNom = new QLineEdit;
    autreNom->setMaxLength(22);   // COULEUR = VARCHAR2(30) : nom + " #RRGGBB"
    autreNom->setPlaceholderText("Nom (ex : Bordeaux)");
    auto *autreCode = new QLineEdit;
    autreCode->setObjectName("codeCouleur");
    autreCode->setPlaceholderText("#RRGGBB");
    autreCode->setMaxLength(7);
    autreCode->setText("#");   // le # est déjà écrit : on tape seulement les chiffres
    connect(autreCode, &QLineEdit::textEdited, page, [=](const QString &t) {
        QString propre = t;
        propre.remove('#').remove(' ');
        propre = "#" + propre.left(6).toUpper();
        if (propre != t) {
            autreCode->setText(propre);
            autreCode->setCursorPosition(propre.size());
        }
    });
    auto *autrePastille = new QLabel;
    autrePastille->setObjectName("pastille");
    autrePastille->setFixedSize(36, 36);
    auto *autreInfo = new QLabel;
    autreInfo->setObjectName("libelle");
    auto *blocPastille = new QWidget;
    auto *lignePastille = new QHBoxLayout(blocPastille);
    lignePastille->setContentsMargins(0, 0, 0, 0);
    lignePastille->setSpacing(10);
    lignePastille->addWidget(autrePastille);
    lignePastille->addWidget(autreInfo, 1);
    ligneAutre->addWidget(champ("Nom de la couleur", autreNom), 2);
    ligneAutre->addWidget(champ("Code hexadécimal", autreCode), 1);
    ligneAutre->addWidget(champ("Aperçu", blocPastille), 1);
    autre->setVisible(false);
    auto majPastille = [=]() {
        const QString texte = autreCode->text().trimmed();
        const QColor c = lireCouleur(texte);
        if (c.isValid()) {
            autrePastille->setStyleSheet(QString("QLabel#pastille { background-color:%1; border:2px solid #DCD2C1; "
                                                 "border-radius:18px; }").arg(c.name()));
            autreInfo->setText("≈ " + nomProche(c));
            autreNom->setPlaceholderText("Nom (ex : " + nomProche(c) + ")");
        } else {
            autrePastille->setStyleSheet("QLabel#pastille { background-color:transparent; border:2px dashed #DCD2C1; "
                                         "border-radius:18px; }");
            autreInfo->setText(texte.isEmpty() || texte == "#"
                                   ? QString() : QString("<span style='color:#B4432F;'>code invalide</span>"));
            autreNom->setPlaceholderText("Nom (ex : Bordeaux)");
        }
    };
    connect(autreCode, &QLineEdit::textChanged, page, majPastille);
    connect(couleur, &QComboBox::currentIndexChanged, page, [=](int i) { autre->setVisible(i == iAutre); });
    majPastille();

    auto *carteInfos = carte("Informations générales");
    auto *grilleInfos = new QGridLayout;
    grilleInfos->setHorizontalSpacing(20);
    grilleInfos->setVerticalSpacing(14);
    grilleInfos->addWidget(champ("Nom du produit", nom), 0, 0, 1, 2);
    grilleInfos->addWidget(champ("Catégorie", categorie), 0, 2);
    grilleInfos->addWidget(champ("Matière", matiere), 0, 3);
    grilleInfos->addWidget(champ("Type de tissu", tissu), 1, 0);
    grilleInfos->addWidget(champ("Couleur sur la photo", couleur), 1, 1);
    grilleInfos->addWidget(champ("Genre", genre), 1, 2);
    grilleInfos->addWidget(champ("Fournisseur", fournisseur), 1, 3);   // le stock est saisi par couleur (carte 3)
    grilleInfos->addWidget(autre, 2, 0, 1, 4);
    for (int c = 0; c < 4; ++c)
        grilleInfos->setColumnStretch(c, 1);
    static_cast<QVBoxLayout *>(carteInfos->layout())->addLayout(grilleInfos);

    // ---------- Carte 2 : photo et description ----------
    auto chemin = std::make_shared<QString>();
    // Couleurs disponibles (carte 6) : photo préparée pour l'IA, autres couleurs, vignette choisie
    auto apercuIa = std::make_shared<ApercuCouleurs>();
    auto autres = std::make_shared<QList<Produit::Couleur>>();
    auto choisie = std::make_shared<int>(0);
    auto majCouleurs = std::make_shared<std::function<void()>>([]() {});
    auto *apercu = new QLabel("Aucune image");
    apercu->setObjectName("apercu");
    apercu->setFixedSize(200, 130);
    apercu->setAlignment(Qt::AlignCenter);
    auto *btnImage = new QPushButton("Choisir une image…");
    btnImage->setObjectName("secondaire");
    btnImage->setCursor(Qt::PointingHandCursor);
    auto majApercu = [=]() {
        const QPixmap pm = vignette(*chemin, 200, 130);
        if (pm.isNull()) {
            apercu->setPixmap(QPixmap());
            apercu->setText("Aucune image");
        } else {
            apercu->setPixmap(pm);
        }
    };
    connect(btnImage, &QPushButton::clicked, page, [=]() {
        const QString f = QFileDialog::getOpenFileName(page, Langue::tr("Choisir une image"), QString(),
                                                       "Images (*.png *.jpg *.jpeg *.bmp)");
        if (!f.isEmpty()) {
            *chemin = f;
            majApercu();
            apercuIa->charger(f);   // nouvelle photo : l'IA la prépare (fond / article)
            (*majCouleurs)();
        }
    });
    auto *description = new QTextEdit;
    description->setPlaceholderText("Coupe, finitions, conseils d'entretien…");
    description->setAcceptRichText(false);
    description->setFixedHeight(140);
    description->setMinimumWidth(150);

    auto *cartePhoto = carte("Photo et description");
    auto *lignePhoto = new QHBoxLayout;
    lignePhoto->setSpacing(20);
    auto *colPhoto = new QVBoxLayout;
    colPhoto->setSpacing(10);
    auto *lPhoto = new QLabel("Photo du produit");
    lPhoto->setObjectName("libelle");
    colPhoto->addWidget(lPhoto);
    colPhoto->addWidget(apercu);
    colPhoto->addWidget(btnImage);
    lignePhoto->addLayout(colPhoto);
    lignePhoto->addWidget(champ("Description", description), 1, Qt::AlignTop);
    static_cast<QVBoxLayout *>(cartePhoto->layout())->addLayout(lignePhoto);
    static_cast<QVBoxLayout *>(cartePhoto->layout())->addStretch();   // contenu calé en haut de la carte

    // ---------- Carte 3 : stock et composition par couleur ----------
    // Une ligne par couleur disponible (la couleur de la photo en premier, puis les couleurs ajoutées
    // dans la carte « Couleurs disponibles ») : pièces de chaque taille dans un paquet, paquets déjà
    // en stock et prix d'une pièce de CETTE couleur. Les valeurs sont gardées dans « stocks »,
    // dans le même ordre que la rangée de couleurs (Produit::StockCouleur, colonne STOCK_COULEURS).
    auto stocks = std::make_shared<QList<Produit::StockCouleur>>();
    {
        Produit::StockCouleur s;   // nouvel article : 5 pièces par taille, 0 paquet
        for (const QString &t : Produit::TAILLES)
            s.composition[t] = 5;
        stocks->append(s);
    }
    auto courantes = std::make_shared<QList<Produit::Couleur>>();   // couleurs des lignes affichées
    auto totauxLignes = std::make_shared<QList<QLabel *>>();         // « total / paquet » de chaque ligne
    auto signatureLignes = std::make_shared<QString>();              // lignes reconstruites seulement si elle change
    auto majTotaux = std::make_shared<std::function<void()>>([]() {});
    const std::weak_ptr<std::function<void()>> majCouleursFaible = majCouleurs;
    auto relancerCouleurs = [majCouleursFaible]() {
        if (auto f = majCouleursFaible.lock())
            (*f)();
    };

    auto *nbPieces = new QLabel;
    nbPieces->setObjectName("infoCarte");
    auto *carteCompo = carte("Stock et composition par couleur", nbPieces);
    auto *aideCompo = new QLabel("Une ligne par couleur : pièces de chaque taille dans un paquet, paquets déjà en "
                                 "stock et prix d'une pièce : le prix du paquet de chaque couleur est calculé à droite.");
    aideCompo->setObjectName("texte");
    aideCompo->setWordWrap(true);
    corpsCarte(carteCompo)->addWidget(aideCompo);
    auto *grilleCompo = new QGridLayout;
    grilleCompo->setHorizontalSpacing(12);
    grilleCompo->setVerticalSpacing(8);
    corpsCarte(carteCompo)->addLayout(grilleCompo);
    const int nbT = Produit::TAILLES.size();
    const int cStock = nbT + 1, cPrix = nbT + 2, cTotal = nbT + 3, nbColonnes = nbT + 4;
    for (int i = 1; i <= nbT; ++i)
        grilleCompo->setColumnStretch(i, 2);
    grilleCompo->setColumnStretch(cStock, 3);
    grilleCompo->setColumnStretch(cPrix, 3);
    grilleCompo->setColumnStretch(cTotal, 3);

    // (Re)construit les lignes à partir de la liste des couleurs (appelée par la carte 6 à chaque changement)
    auto majLignesStock = std::make_shared<std::function<void(const QList<Produit::Couleur> &)>>();
    *majLignesStock = [=](const QList<Produit::Couleur> &liste) {
        // autant de lignes que de couleurs : une couleur ajoutée reprend la composition et le prix
        // de la couleur de la photo, avec 0 paquet en stock
        while (stocks->size() < liste.size()) {
            Produit::StockCouleur s = stocks->first();
            s.paquets = 0;
            stocks->append(s);
        }
        while (stocks->size() > liste.size())
            stocks->removeLast();
        for (int i = 0; i < liste.size(); ++i)
            (*stocks)[i].code = liste[i].second.toUpper();
        *courantes = liste;

        QString signature = QString::number(*choisie) + (apercuIa->aPhoto() ? *chemin : QString());
        for (const Produit::Couleur &c : liste)
            signature += "|" + c.first + c.second;
        if (signature == *signatureLignes) {
            (*majTotaux)();
            return;
        }
        *signatureLignes = signature;

        while (QLayoutItem *it = grilleCompo->takeAt(0)) {   // anciennes lignes
            if (it->widget()) {
                it->widget()->hide();          // cachée tout de suite (supprimée au retour dans la boucle d'événements)
                it->widget()->deleteLater();
            }
            delete it;
        }
        totauxLignes->clear();

        auto titreColonne = [&](const QString &texte, int col, Qt::Alignment a) {
            auto *l = new QLabel(texte);
            l->setObjectName("entetesColonnes");
            l->setAlignment(a);
            grilleCompo->addWidget(l, 0, col);
        };
        titreColonne("COULEUR", 0, Qt::AlignCenter);
        for (int t = 0; t < nbT; ++t)
            titreColonne(Produit::TAILLES[t], t + 1, Qt::AlignCenter);
        titreColonne("PAQUETS EN STOCK", cStock, Qt::AlignLeft | Qt::AlignVCenter);
        titreColonne("PRIX D'UNE PIÈCE", cPrix, Qt::AlignLeft | Qt::AlignVCenter);
        titreColonne("TOTAL / PAQUET", cTotal, Qt::AlignRight | Qt::AlignVCenter);

        for (int i = 0; i < liste.size(); ++i) {
            const int ligne = i + 1;
            const Produit::StockCouleur s = (*stocks)[i];
            auto *fond = new QFrame;   // fond arrondi derrière la ligne (ajouté en premier : reste derrière)
            fond->setObjectName(i == *choisie ? "ligneChoisie" : "ligneProduit");
            grilleCompo->addWidget(fond, ligne, 0, 1, nbColonnes);

            // vignette de la couleur (photo recolorée par l'IA) + nom
            auto *bloc = new QWidget;
            auto *colBloc = new QVBoxLayout(bloc);
            colBloc->setContentsMargins(10, 6, 4, 6);
            colBloc->setSpacing(2);
            auto *vig = new QPushButton;
            vig->setObjectName("vignetteLigne");
            vig->setIcon(QIcon(apercuIa->vignette(liste[i].second, i == 0, 34, 42)));
            vig->setIconSize(QSize(34, 42));
            vig->setFixedSize(40, 48);
            vig->setCursor(Qt::PointingHandCursor);
            vig->setToolTip("Voir la couleur " + liste[i].first + "  " + liste[i].second.toUpper());
            connect(vig, &QPushButton::clicked, page, [=]() {
                *choisie = i;
                relancerCouleurs();
            });
            auto *nomC = new QLabel(liste[i].first);
            nomC->setObjectName("nomCouleur");
            nomC->setAlignment(Qt::AlignCenter);
            nomC->setFixedWidth(78);
            nomC->setToolTip(liste[i].first);
            colBloc->addWidget(vig, 0, Qt::AlignHCenter);
            colBloc->addWidget(nomC, 0, Qt::AlignHCenter);
            grilleCompo->addWidget(bloc, ligne, 0);

            for (int t = 0; t < nbT; ++t) {
                const QString taille = Produit::TAILLES[t];
                auto *sb = new QSpinBox;
                sb->setRange(0, 999);
                sb->setValue(s.composition.value(taille, 0));
                sb->setAlignment(Qt::AlignCenter);
                sb->setObjectName("taille");
                sb->setMinimumWidth(62);
                connect(sb, &QSpinBox::valueChanged, page, [=](int v) {
                    if (i < stocks->size())
                        (*stocks)[i].composition[taille] = v;
                    (*majTotaux)();
                });
                grilleCompo->addWidget(sb, ligne, t + 1);
            }
            auto *paquets = new QSpinBox;
            paquets->setRange(0, 999999);
            paquets->setSuffix(" paquet(s)");
            paquets->setValue(s.paquets);
            paquets->setMinimumWidth(120);
            connect(paquets, &QSpinBox::valueChanged, page, [=](int v) {
                if (i < stocks->size())
                    (*stocks)[i].paquets = v;
                (*majTotaux)();
            });
            grilleCompo->addWidget(paquets, ligne, cStock);
            auto *prixLigne = new QDoubleSpinBox;
            prixLigne->setRange(0, 999999.999);
            prixLigne->setDecimals(3);
            prixLigne->setSuffix(" DT");
            prixLigne->setValue(s.prixPiece);
            prixLigne->setMinimumWidth(120);
            connect(prixLigne, &QDoubleSpinBox::valueChanged, page, [=](double v) {
                if (i < stocks->size())
                    (*stocks)[i].prixPiece = v;
                (*majTotaux)();
            });
            grilleCompo->addWidget(prixLigne, ligne, cPrix);
            auto *total = new QLabel("—");
            total->setObjectName("totalLigne");
            total->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            total->setContentsMargins(0, 0, 18, 0);
            grilleCompo->addWidget(total, ligne, cTotal);
            totauxLignes->append(total);
        }
        styleFusion(carteCompo);   // chiffres visibles dans les champs XS, S, M… sous Windows 11
        (*majTotaux)();
    };

    // Bas de page : prix du paquet (couleur choisie) en direct + boutons
    auto *totalBas = new QLabel("0,000 DT");
    auto *btnNon = creerBouton("Annuler", "annulerBas");
    auto *btnOk = creerBouton(id ? "Enregistrer les modifications" : "Enregistrer l'article", "enregistrerBas");
    btnOk->setDefault(true);
    QFrame *barre = creerBarreBas("PRIX DU PAQUET (COULEUR CHOISIE)", totalBas, {btnNon, btnOk});

    auto enDinars = [](double v) { return QString::number(v, 'f', 3).replace('.', ',') + " DT"; };
    *majTotaux = [=]() {
        // total de chaque ligne + stock total
        int paquetsTotal = 0;
        for (int k = 0; k < stocks->size(); ++k) {
            const Produit::StockCouleur &sk = (*stocks)[k];
            paquetsTotal += sk.paquets;
            if (k < totauxLignes->size())
                (*totauxLignes)[k]->setText(sk.prixPiece > 0 ? enDinars(sk.prixPaquet()) : QString("—"));
        }
        nbPieces->setText(QString("%1 paquet(s) en stock · %2 couleur(s)").arg(paquetsTotal).arg(stocks->size()));

        // bas de page : prix du paquet de la couleur choisie
        const int i = qBound(0, *choisie, int(stocks->size()) - 1);
        const Produit::StockCouleur s = stocks->value(i);
        totalBas->setText(enDinars(s.prixPaquet()));
    };

    // ---------- Carte 5 : métier innovant, IA qui détecte la saison ----------
    // Elle relit les champs à chaque changement (matière, tissu, coupe, couleur) et compare
    // aussi avec les paquets déjà enregistrés (apprentissage) : voir Produit::predireSaison (produit.cpp).
    const QList<Produit> historique = Produit::lister();
    auto iaSaison = std::make_shared<QString>();   // dernière saison proposée par l'IA

    auto *confiance = new QLabel;
    confiance->setObjectName("infoCarte");
    auto *carteIa = carte("IA · Détection de la saison", confiance);
    auto *ligneIa = new QHBoxLayout;
    ligneIa->setSpacing(24);
    auto *colIa = new QVBoxLayout;
    colIa->setSpacing(8);
    auto *resultatIa = new QLabel;
    resultatIa->setTextFormat(Qt::RichText);
    colIa->addWidget(resultatIa);
    auto *grilleIa = new QGridLayout;
    grilleIa->setHorizontalSpacing(10);
    grilleIa->setVerticalSpacing(6);
    QMap<QString, QProgressBar *> barresIa;
    QMap<QString, QLabel *> pctIa;
    for (int i = 0; i < SAISONS.size(); ++i) {
        auto *n = new QLabel(SAISONS[i].nom);
        n->setObjectName("libelle");
        n->setFixedWidth(80);
        auto *b = new QProgressBar;
        b->setRange(0, 100);
        b->setTextVisible(false);
        b->setFixedHeight(10);
        b->setStyleSheet(QString("QProgressBar { border:none; background:#F3EDE3; border-radius:5px; }"
                                 "QProgressBar::chunk { background:%1; border-radius:5px; }").arg(SAISONS[i].couleur));
        auto *v = new QLabel("0 %");
        v->setObjectName("libelle");
        v->setFixedWidth(46);
        v->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grilleIa->addWidget(n, i, 0);
        grilleIa->addWidget(b, i, 1);
        grilleIa->addWidget(v, i, 2);
        barresIa[SAISONS[i].code] = b;
        pctIa[SAISONS[i].code] = v;
    }
    colIa->addLayout(grilleIa);
    auto *saisonChoix = new QComboBox;   // "Automatique" = on garde la proposition de l'IA
    saisonChoix->addItem("Automatique (IA)", QString());
    for (const Saison &sa : SAISONS)
        saisonChoix->addItem("Forcer : " + sa.nom, sa.code);
    colIa->addSpacing(4);
    colIa->addWidget(champ("Saison enregistrée", saisonChoix));
    auto *raisonsIa = new QLabel;
    raisonsIa->setObjectName("raisons");
    raisonsIa->setWordWrap(true);
    raisonsIa->setTextFormat(Qt::RichText);
    raisonsIa->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    raisonsIa->setMinimumWidth(150);
    ligneIa->addLayout(colIa, 3);
    ligneIa->addWidget(champ("Pourquoi cette saison ?", raisonsIa), 2);
    static_cast<QVBoxLayout *>(carteIa->layout())->addLayout(ligneIa);
    static_cast<QVBoxLayout *>(carteIa->layout())->addStretch();

    // Code couleur actuellement choisi (liste ou code hexadécimal tapé)
    auto codeChoisiActuel = [=]() {
        if (couleur->currentIndex() == iAutre) {
            const QColor c = lireCouleur(autreCode->text());
            return c.isValid() ? c.name() : QString();
        }
        return codeCouleur(couleur->currentText());
    };
    auto majIa = [=]() {
        const PredictionSaison pr = Produit::predireSaison(matiere->currentText(), tissu->currentText(),
                                                           categorie->currentText(), codeChoisiActuel(),
                                                           historique, id);
        *iaSaison = pr.saison;
        for (const Saison &sa : SAISONS) {
            const int v = qRound(pr.pourcentages.value(sa.code, 0));
            barresIa[sa.code]->setValue(v);
            pctIa[sa.code]->setText(QString("%1 %").arg(v));
        }
        if (pr.saison.isEmpty()) {
            resultatIa->setText("<span style='color:#4B6461; font-size:14px;'>Choisissez une matière ou un tissu "
                                "connus pour que l'IA propose une saison.</span>");
            confiance->clear();
            saisonChoix->setItemText(0, "Automatique (IA) : à définir");
        } else {
            QString couleurS = "#0F6F74";
            for (const Saison &sa : SAISONS)
                if (sa.code == pr.saison)
                    couleurS = sa.couleur;
            resultatIa->setText(QString("<span style='color:#4B6461; font-size:13px;'>Saison proposée</span><br>"
                                        "<span style='font-size:20px; font-weight:bold; color:%1;'>%2</span>")
                                    .arg(couleurS, Produit::nomSaison(pr.saison)));
            confiance->setText(QString("confiance %1 %").arg(qRound(pr.confiance)));
            saisonChoix->setItemText(0, "Automatique (IA) : " + Produit::nomSaison(pr.saison));
        }
        QStringList lignes;
        for (const QString &r : pr.raisons)
            lignes << "• " + r.toHtmlEscaped();
        raisonsIa->setText(lignes.join("<br>"));
    };
    connect(matiere, &QComboBox::currentTextChanged, page, majIa);
    connect(tissu, &QComboBox::currentTextChanged, page, majIa);
    connect(categorie, &QComboBox::currentTextChanged, page, majIa);
    connect(couleur, &QComboBox::currentIndexChanged, page, majIa);
    connect(autreCode, &QLineEdit::textChanged, page, majIa);
    majIa();

    // ---------- Carte 6 : couleurs disponibles (métier innovant : IA de recoloration) ----------
    // On enregistre UNE photo (dans la couleur choisie plus haut) ; pour chaque autre couleur,
    // l'IA recolore cette photo (Produit::recolorer). Les autres couleurs vont dans COULEURS_DISPO.
    auto nomChoisiActuel = [=]() {
        if (couleur->currentIndex() != iAutre)
            return couleur->currentText();
        const QColor c = lireCouleur(autreCode->text());
        const QString n = autreNom->text().trimmed();
        return !n.isEmpty() ? n : (c.isValid() ? nomProche(c) : QString("Autre"));
    };
    auto *badge = new QLabel("IA · une seule photo pour toutes les couleurs");
    badge->setObjectName("badgeIa");
    auto *carteCouleurs = carte("Couleurs disponibles", badge);
    auto *grandApercu = new QLabel;
    grandApercu->setObjectName("apercu");
    grandApercu->setFixedSize(176, 220);
    grandApercu->setAlignment(Qt::AlignCenter);
    grandApercu->setWordWrap(true);
    auto *legendeApercu = new QLabel;
    legendeApercu->setObjectName("libelle");
    legendeApercu->setAlignment(Qt::AlignCenter);
    legendeApercu->setFixedWidth(176);
    legendeApercu->setWordWrap(true);
    auto *colGrand = new QVBoxLayout;
    colGrand->setSpacing(8);
    colGrand->addWidget(grandApercu);
    colGrand->addWidget(legendeApercu);
    colGrand->addStretch();

    auto *explication = new QLabel("Ajoutez la photo de l'article dans une seule couleur, puis les autres couleurs "
                                   "du paquet : l'IA détoure l'article et le recolore en gardant les plis, les ombres "
                                   "et la texture du tissu. Cliquez sur une vignette pour l'agrandir.");
    explication->setObjectName("texte");
    explication->setWordWrap(true);
    auto *zoneRangee = new QVBoxLayout;   // la rangée de vignettes est reconstruite à chaque changement
    zoneRangee->setContentsMargins(0, 0, 0, 0);
    auto *detectee = new QLabel;
    detectee->setObjectName("libelle");
    detectee->setTextFormat(Qt::RichText);
    auto *btnDetectee = new QPushButton("Utiliser cette couleur");
    btnDetectee->setObjectName("secondaire");
    btnDetectee->setCursor(Qt::PointingHandCursor);
    auto *ligneDetectee = new QHBoxLayout;
    ligneDetectee->setSpacing(12);
    ligneDetectee->addWidget(detectee);
    ligneDetectee->addWidget(btnDetectee);
    ligneDetectee->addStretch();
    auto *colDroite = new QVBoxLayout;
    colDroite->setSpacing(14);
    colDroite->addWidget(explication);
    colDroite->addLayout(zoneRangee);
    colDroite->addLayout(ligneDetectee);
    colDroite->addStretch();
    auto *ligneCouleurs = new QHBoxLayout;
    ligneCouleurs->setSpacing(24);
    ligneCouleurs->addLayout(colGrand);
    ligneCouleurs->addLayout(colDroite, 1);
    corpsCarte(carteCouleurs)->addLayout(ligneCouleurs);

    // la rangée se reconstruit elle-même (clics) : pointeur faible pour ne pas se garder en mémoire
    const std::weak_ptr<std::function<void()>> majFaible = majCouleurs;
    auto relancer = [majFaible]() {
        if (auto f = majFaible.lock())
            (*f)();
    };
    *majCouleurs = [=]() {
        // couleur de la photo en premier, puis les couleurs ajoutées
        QString codePhoto = codeChoisiActuel();
        if (codePhoto.isEmpty())
            codePhoto = "#DCD2C1";
        QList<Produit::Couleur> liste = {{nomChoisiActuel(), codePhoto.toUpper()}};
        liste += *autres;
        *choisie = qBound(0, *choisie, int(liste.size()) - 1);

        while (QLayoutItem *it = zoneRangee->takeAt(0)) {   // ancienne rangée
            if (it->widget()) {
                it->widget()->hide();
                it->widget()->deleteLater();
            }
            delete it;
        }
        auto *ajouter = new QPushButton("+\nAjouter\nune couleur");
        ajouter->setObjectName("ajouterCouleur");
        ajouter->setCursor(Qt::PointingHandCursor);
        ajouter->setFixedSize(78, 96);
        ajouter->setEnabled(autres->size() < Produit::MAX_AUTRES_COULEURS);
        if (!ajouter->isEnabled())
            ajouter->setToolTip(QString("%1 autres couleurs au maximum").arg(Produit::MAX_AUTRES_COULEURS));
        connect(ajouter, &QPushButton::clicked, page, [=]() {
            Produit::Couleur c;
            if (!demanderCouleur(page, *apercuIa, c))
                return;
            const QString codePhotoActuel = codeChoisiActuel();
            bool doublon = c.second.compare(codePhotoActuel, Qt::CaseInsensitive) == 0;
            for (const Produit::Couleur &a : *autres)
                doublon = doublon || a.second.compare(c.second, Qt::CaseInsensitive) == 0;
            if (doublon) {
                Fenetre::information(page, "Couleur déjà présente", "Cette couleur est déjà dans la liste.");
                return;
            }
            autres->append(c);
            *choisie = int(autres->size());   // on montre tout de suite la nouvelle couleur
            relancer();
        });
        auto choisir = [=](int i) {
            *choisie = i;
            relancer();
        };
        auto retirer = [=](int i) {
            autres->removeAt(i - 1);
            if (i < stocks->size())
                stocks->removeAt(i);   // sa ligne dans « Stock et composition par couleur »
            if (*choisie >= i)
                --*choisie;
            relancer();
        };
        zoneRangee->addWidget(creerRangeeCouleurs(*apercuIa, liste, *choisie, 64, 80, choisir, retirer, ajouter));

        // grand aperçu de la vignette choisie
        const Produit::Couleur &c = liste[*choisie];
        if (apercuIa->aPhoto()) {
            grandApercu->setText(QString());
            grandApercu->setPixmap(apercuIa->vignette(c.second, *choisie == 0, 176, 220));
            legendeApercu->setText(*choisie == 0 ? "Photo d'origine · " + c.first
                                                 : "Recolorée par l'IA · " + c.first);
        } else {
            grandApercu->setPixmap(QPixmap());
            grandApercu->setText("Choisissez une photo :\nl'IA la montrera dans chaque couleur");
            legendeApercu->setText(c.first + " · " + c.second);
        }

        // couleur dominante détectée sur la photo (aide à choisir la "couleur sur la photo")
        const QColor d = apercuIa->photo.couleurDetectee;
        detectee->setVisible(d.isValid());
        btnDetectee->setVisible(d.isValid());
        if (d.isValid())
            detectee->setText(QString("Couleur détectée sur la photo : <span style='color:%1; font-size:16px;'>●</span>"
                                      " <b>%2</b> <span style='color:#5AA29B;'>%3</span>")
                                  .arg(d.name(), nomProche(d), d.name().toUpper()));

        // une ligne de stock par couleur (carte 3), la couleur choisie mise en avant
        (*majLignesStock)(liste);
    };
    connect(btnDetectee, &QPushButton::clicked, page, [=]() {
        const QColor d = apercuIa->photo.couleurDetectee;
        if (!d.isValid())
            return;
        couleur->setCurrentIndex(iAutre);
        autreNom->setText(nomProche(d));
        autreCode->setText(d.name().toUpper());
    });
    connect(couleur, &QComboBox::currentIndexChanged, page, [=]() { (*majCouleurs)(); });
    connect(autreCode, &QLineEdit::textChanged, page, [=]() { (*majCouleurs)(); });
    connect(autreNom, &QLineEdit::textChanged, page, [=]() { (*majCouleurs)(); });
    (*majCouleurs)();

    // Construit un Produit à partir des champs du formulaire
    auto construire = [=]() {
        QString nomCouleur = couleur->currentText();
        QString codeChoisi = codeCouleur(nomCouleur);
        if (couleur->currentIndex() == iAutre) {
            const QColor c = lireCouleur(autreCode->text());
            nomCouleur = autreNom->text().trimmed();
            if (nomCouleur.isEmpty())
                nomCouleur = nomProche(c);   // pas de nom tapé : on prend la couleur reconnue
            codeChoisi = c.name().toUpper();
        }
        // stock de chaque couleur, dans l'ordre de la rangée (couleur de la photo, puis les autres)
        QList<Produit::StockCouleur> stocksCouleurs;
        for (int i = 0; i < stocks->size(); ++i) {
            Produit::StockCouleur sc = (*stocks)[i];
            sc.code = i == 0 ? codeChoisi.toUpper()
                             : (i - 1 < autres->size() ? (*autres)[i - 1].second.toUpper() : sc.code);
            if (i > 0 && sc.code.compare(codeChoisi, Qt::CaseInsensitive) == 0)
                continue;   // même couleur que la photo : déjà comptée
            stocksCouleurs.append(sc);
        }
        const Produit::StockCouleur principal = stocksCouleurs.value(0);
        // Saison : celle forcée par l'utilisateur, sinon celle proposée par l'IA
        const QString forcee = saisonChoix->currentData().toString();
        const QString saison = forcee.isEmpty() ? *iaSaison : forcee;
        Produit p(0, nom->text().trimmed(), categorie->currentText().trimmed(),
                  matiere->currentText().trimmed(), nomCouleur, codeChoisi, principal.prixPiece,
                  principal.paquets, *chemin, fournisseur->currentData().toInt(),
                  description->toPlainText().trimmed(), principal.composition,
                  tissu->currentText().trimmed(), saison);
        // autres couleurs (sans répéter la couleur de la photo)
        QList<Produit::Couleur> dispo;
        for (const Produit::Couleur &c : *autres)
            if (c.second.compare(codeChoisi, Qt::CaseInsensitive) != 0)
                dispo.append(c);
        p.setAutresCouleurs(dispo);
        p.setStocksCouleurs(stocksCouleurs);   // PRIX, TAILLE = couleur de la photo ; QUANTITE = total
        p.setGenre(genre->currentData().toString());
        return p;
    };

    // Modification : on remplit les champs avec les valeurs actuelles (lues par la classe Produit)
    if (id) {
        Produit actuel;
        QString err;
        if (!actuel.charger(id, &err)) {
            Fenetre::critical(this, "Erreur", "Impossible de lire ce paquet :\n" + err);
            fermerFormulaire();
            return;
        }
        nom->setText(actuel.nom());
        choisirDansListe(categorie, actuel.categorie());
        *genreTouche = !actuel.genreCalcule();   // genre enregistré : on le garde
        genre->setCurrentIndex(qMax(0, genre->findData(actuel.genre())));
        choisirDansListe(matiere, actuel.matiere());
        if (actuel.typeTissu().isEmpty())
            tissu->setCurrentIndex(-1);
        else
            choisirDansListe(tissu, actuel.typeTissu());
        int ic = -1;
        for (int i = 0; i < COULEURS.size(); ++i)
            if (COULEURS[i].first == actuel.couleur())
                ic = i;
        if (ic >= 0) {
            couleur->setCurrentIndex(ic);
        } else {
            couleur->setCurrentIndex(iAutre);
            autreNom->setText(actuel.couleur());
            autreCode->setText(actuel.couleurCode().isEmpty() ? "#" : actuel.couleurCode());
        }
        description->setPlainText(actuel.description());
        const int iF = fournisseur->findData(actuel.idFournisseur());
        fournisseur->setCurrentIndex(iF >= 0 ? iF : 0);
        *chemin = actuel.image();
        majApercu();
        *autres = actuel.autresCouleurs();
        // stock de chaque couleur ; ancienne donnée (un seul stock) : tout le stock sur la couleur de la photo
        stocks->clear();
        stocks->append(actuel.stockCouleur(actuel.codeAffiche()));
        for (const Produit::Couleur &c : *autres) {
            Produit::StockCouleur sc = actuel.stockCouleur(c.second);
            if (!actuel.stockParCouleur())
                sc.paquets = 0;
            stocks->append(sc);
        }
        signatureLignes->clear();   // lignes reconstruites avec ces valeurs
        apercuIa->charger(actuel.image());
        (*majCouleurs)();
        majIa();
        // Saison déjà enregistrée différente de l'IA : elle avait été forcée, on la garde
        if (!actuel.saisonCalculee() && actuel.saison() != *iaSaison) {
            const int iS = saisonChoix->findData(actuel.saison());
            saisonChoix->setCurrentIndex(iS >= 0 ? iS : 0);
        }
    }
    (*majTotaux)();

    // ---------- Actions ----------
    connect(btnNon, &QPushButton::clicked, this, [this]() { fermerFormulaire(); });

    // Enregistrer : contrôle de saisie (Produit::verifier) puis ajout ou modification dans Oracle
    connect(btnOk, &QPushButton::clicked, page, [=]() {
        if (couleur->currentIndex() == iAutre && !lireCouleur(autreCode->text()).isValid()) {
            Fenetre::warning(page, "Couleur incorrecte",
                                 "Tapez un code couleur valide (ex : #13878A) pour la nouvelle couleur.");
            return;
        }
        Produit p = construire();
        const QString probleme = p.verifier();
        if (!probleme.isEmpty()) {
            Fenetre::warning(page, "Saisie incorrecte", probleme);
            return;
        }
        if (!p.autresCouleurs().isEmpty() && !Produit::baseAvecCouleurs()
            && Fenetre::question(page, "Couleurs disponibles",
                                     "La colonne COULEURS_DISPO n'existe pas encore dans la base : seule la couleur "
                                     "de la photo sera enregistrée.\nExécutez sql/maj_sans_perte.sql "
                                     "pour garder les autres couleurs.\n\nEnregistrer quand même ?")
                   != QMessageBox::Yes)
            return;
        if (p.stocksCouleurs().size() > 1 && !Produit::baseAvecStockCouleurs()
            && Fenetre::question(page, "Stock par couleur",
                                     "La colonne STOCK_COULEURS n'existe pas encore dans la base : le stock enregistré "
                                     "sera le total de toutes les couleurs, avec le prix et la composition de la "
                                     "couleur de la photo.\nExécutez sql/maj_sans_perte.sql pour garder le stock de "
                                     "chaque couleur.\n\nEnregistrer quand même ?")
                   != QMessageBox::Yes)
            return;
        p.setId(id);
        QString err;
        const bool ok = (id == 0) ? p.ajouter(&err) : p.modifier(&err);
        if (ok) {
            // le stock de chaque couleur est-il bien dans la base ? (colonne STOCK_COULEURS)
            Produit relu;
            if (p.stocksCouleurs().size() > 1 && relu.charger(p.id()) && !relu.stockParCouleur())
                Fenetre::warning(page, "Stock par couleur",
                                     "L'article est enregistré, mais pas le stock de chaque couleur : la colonne "
                                     "STOCK_COULEURS est introuvable dans la table PRODUIT.\nExécutez "
                                     "sql/maj_sans_perte.sql (connecté avec projet2a), puis Modifier → Enregistrer.");
            fermerFormulaire();
            afficherProduits();
        } else {
            Fenetre::critical(page, "Erreur", "Enregistrement impossible :\n" + err);
        }
    });

    // ---------- Mise en page : bandeau, cartes (qui défilent), barre du bas ----------
    auto *contenu = new QWidget;
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(28, 20, 24, 20);
    pile->setSpacing(18);
    pile->addWidget(carteInfos);
    auto *ligneMilieu = new QHBoxLayout;
    ligneMilieu->setSpacing(18);
    ligneMilieu->addWidget(cartePhoto, 1);
    ligneMilieu->addWidget(carteIa, 1);
    pile->addLayout(ligneMilieu);
    pile->addWidget(carteCouleurs);
    pile->addWidget(carteCompo);
    pile->addStretch();

    QScrollArea *defile = creerDefilement(contenu);

    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(entete);
    principal->addWidget(defile, 1);
    principal->addWidget(barre);

    // Largeurs minimales réduites : le formulaire s'adapte aux petites fenêtres (1140 px)
    for (QComboBox *cb : page->findChildren<QComboBox *>()) {
        cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        cb->setMinimumContentsLength(8);
        cb->setMinimumWidth(110);
    }
    for (QLineEdit *le : page->findChildren<QLineEdit *>())
        if (!qobject_cast<QAbstractSpinBox *>(le->parentWidget()) && !qobject_cast<QComboBox *>(le->parentWidget()))
            le->setMinimumWidth(110);
    styleFusion(page);   // chiffres visibles dans les champs XS, S, M… sous Windows 11
    nom->setFocus();
}

// Page détaillée d'un article (clic sur une carte), même style que « Nouvel article » :
// bandeau, photo à gauche, cartes d'informations à droite, barre du bas avec le prix et les boutons
void MainWindow::detail(int id)
{
    if (m_pageForm)
        return;

    Produit p;
    QString err;
    if (!p.charger(id, &err)) {
        Fenetre::critical(this, "Erreur", "Impossible de lire ce paquet :\n" + err);
        return;
    }
    QFrame *page = ouvrirPage(true);

    QStringList sous = {p.categorie()};
    if (!p.matiere().isEmpty())
        sous << p.matiere();
    if (!p.typeTissu().isEmpty())
        sous << p.typeTissu();
    QFrame *entete = creerEntete(p.nom(), sous.join(" · "), QString("PRD-%1").arg(p.id(), 4, 10, QChar('0')));

    // ---------- Carte photo + couleurs disponibles ----------
    // Une seule photo est enregistrée ; les autres couleurs sont fabriquées par l'IA (Produit::recolorer).
    // Chaque couleur a son stock, son prix et sa composition : un clic sur une vignette les affiche.
    auto *badgeIa = new QLabel("Aperçu IA");
    badgeIa->setObjectName("badgeIa");
    badgeIa->setToolTip("Cette couleur n'a pas de photo : l'IA a recoloré la photo d'origine.");
    auto *cartePhoto = creerCarte("Photo", badgeIa);
    auto *photo = new QLabel;
    photo->setObjectName("photo");
    photo->setFixedSize(320, 400);
    photo->setAlignment(Qt::AlignCenter);
    corpsCarte(cartePhoto)->addWidget(photo, 0, Qt::AlignHCenter);

    auto apercu = std::make_shared<ApercuCouleurs>();
    apercu->charger(p.image());
    const QList<Produit::Couleur> couleurs = p.couleursDisponibles();
    auto choisie = std::make_shared<int>(0);   // couleur affichée

    auto *titreCouleurs = new QLabel(QString("COULEUR  <span style='color:#4B6461; font-weight:normal;'>"
                                             "· %1 disponible(s)</span>").arg(couleurs.size()));
    titreCouleurs->setObjectName("titreCouleurs");
    titreCouleurs->setTextFormat(Qt::RichText);
    auto *nomChoisi = new QLabel;
    nomChoisi->setObjectName("libelle");
    nomChoisi->setTextFormat(Qt::RichText);

    // ---------- Carte informations ----------
    auto valeur = [](const QString &texte) {
        auto *l = new QLabel(texte.isEmpty() ? QString("—") : texte);
        l->setObjectName("valeur");
        l->setTextFormat(Qt::RichText);
        l->setWordWrap(true);
        return l;
    };
    QString saison = "<span style='color:#4B6461;'>à définir</span>";
    for (const Saison &sa : SAISONS)
        if (sa.code == p.saison())
            saison = QString("<span style='color:%1;'>● %2</span>").arg(sa.couleur, sa.nom)
                     + (p.saisonCalculee() ? " <span style='color:#5AA29B; font-size:12px; font-weight:normal;'>"
                                             "(calculée par l'IA)</span>" : QString());
    // toutes les couleurs disponibles, la couleur de la photo en premier
    QStringList listeCouleurs;
    for (const Produit::Couleur &c : couleurs)
        listeCouleurs << QString("<span style='color:%1; font-size:18px;'>●</span>&nbsp;%2")
                             .arg(c.second.compare("#FFFDF8", Qt::CaseInsensitive) == 0 ? "#E4EFEA" : c.second,
                                  c.first.toHtmlEscaped().replace(' ', "&nbsp;"));
    const QString couleurHtml = listeCouleurs.join("&nbsp;&nbsp; ");
    const QString fournisseur = Produit::nomFournisseur(p.idFournisseur());
    auto *valeurStock = valeur(QString());   // changent avec la couleur choisie
    auto *valeurPrix = valeur(QString());

    auto *carteInfos = creerCarte("Informations générales");
    auto *grille = new QGridLayout;
    grille->setHorizontalSpacing(24);
    grille->setVerticalSpacing(14);
    const QList<QPair<QString, QWidget *>> infos = {
        {"Catégorie", valeur(p.categorie().toHtmlEscaped())}, {"Matière", valeur(p.matiere().toHtmlEscaped())},
        {"Type de tissu", valeur(p.typeTissu().toHtmlEscaped())}, {"Saison", valeur(saison)},
        {couleurs.size() > 1 ? "Couleurs disponibles" : "Couleur", valeur(couleurHtml)},
        {"Fournisseur", valeur(fournisseur.toHtmlEscaped())},
        {"Genre", valeur(p.genre() + (p.genreCalcule() ? " <span style='color:#5AA29B; font-size:12px; "
                                                         "font-weight:normal;'>(d'après la catégorie)</span>" : QString()))},
        {couleurs.size() > 1 ? "Paquets en stock (couleur choisie)" : "Paquets en stock", valeurStock},
        {"Prix d'une pièce", valeurPrix}};
    for (int i = 0; i < infos.size(); ++i)
        grille->addWidget(creerChamp(infos[i].first, infos[i].second), i / 2, i % 2);
    grille->setColumnStretch(0, 1);
    grille->setColumnStretch(1, 1);
    corpsCarte(carteInfos)->addLayout(grille);
    auto *description = new QLabel(p.description().isEmpty() ? QString("Aucune description.") : p.description());
    description->setObjectName("texte");
    description->setWordWrap(true);
    corpsCarte(carteInfos)->addWidget(creerChamp("Description", description));

    // ---------- Carte composition (de la couleur choisie) ----------
    auto *nbPieces = new QLabel;
    nbPieces->setObjectName("infoCarte");
    auto *carteCompo = creerCarte("Composition du paquet", nbPieces);
    auto *ligneTailles = new QHBoxLayout;
    ligneTailles->setSpacing(10);
    QMap<QString, QLabel *> casesTailles;
    for (const QString &t : Produit::TAILLES) {
        auto *caseTaille = new QLabel;
        caseTaille->setObjectName("caseTaille");
        caseTaille->setAlignment(Qt::AlignCenter);
        caseTaille->setMinimumSize(56, 54);
        ligneTailles->addWidget(caseTaille, 1);
        casesTailles[t] = caseTaille;
    }
    corpsCarte(carteCompo)->addLayout(ligneTailles);

    // ---------- Carte stock par couleur (toutes les couleurs d'un coup d'œil) ----------
    QFrame *carteStocks = nullptr;
    QList<QLabel *> casesStocks;   // une case par couleur, la couleur affichée est encadrée
    if (couleurs.size() > 1) {
        auto *total = new QLabel(QString("%1 paquet(s) au total").arg(p.stockPaquets()));
        total->setObjectName("infoCarte");
        carteStocks = creerCarte("Stock par couleur", total);
        auto *ligneStocks = new QHBoxLayout;
        ligneStocks->setSpacing(10);
        for (const Produit::Couleur &c : couleurs) {
            const Produit::StockCouleur sc = p.stockCouleur(c.second);
            const QString pastille = c.second.compare("#FFFDF8", Qt::CaseInsensitive) == 0 ? "#E4EFEA" : c.second;
            auto *caseStock = new QLabel(
                QString("<div style='font-size:12px;'><span style='color:%1; font-size:15px;'>●</span> %2</div>"
                        "<div style='font-size:16px; font-weight:bold; color:%3;'>%4</div>")
                    .arg(pastille, c.first.toHtmlEscaped(), sc.paquets == 0 ? "#B4432F" : "#0F6F74",
                         sc.paquets == 0 ? QString("Rupture") : QString::number(sc.paquets)));
            caseStock->setObjectName("caseTaille");
            caseStock->setAlignment(Qt::AlignCenter);
            caseStock->setMinimumSize(56, 54);
            ligneStocks->addWidget(caseStock, 1);
            casesStocks << caseStock;
        }
        corpsCarte(carteStocks)->addLayout(ligneStocks);
        if (!p.stockParCouleur()) {
            // deux causes possibles : la colonne n'existe pas dans Oracle, ou l'article n'a pas encore été
            // réenregistré depuis que le stock se saisit par couleur
            auto *note = new QLabel(Produit::baseAvecStockCouleurs()
                                        ? "Stock commun à toutes les couleurs : cet article n'a pas encore été enregistré "
                                          "avec le stock de chaque couleur. Cliquez sur « Modifier », vérifiez le stock et "
                                          "le prix de chaque couleur, puis « Enregistrer »."
                                        : "La colonne STOCK_COULEURS n'existe pas dans la table PRODUIT : exécutez "
                                          "sql/maj_sans_perte.sql dans SQL Developer, puis « Modifier » → « Enregistrer ».");
            note->setObjectName("libelle");
            note->setWordWrap(true);
            corpsCarte(carteStocks)->addWidget(note);
        }
    }

    auto *droite = new QVBoxLayout;
    droite->setSpacing(18);
    droite->addWidget(carteInfos);
    droite->addWidget(carteCompo);
    if (carteStocks)
        droite->addWidget(carteStocks);
    droite->addStretch();

    auto *contenu = new QWidget;
    auto *ligne = new QHBoxLayout(contenu);
    ligne->setContentsMargins(28, 20, 24, 20);
    ligne->setSpacing(18);
    ligne->addWidget(cartePhoto, 0, Qt::AlignTop);
    ligne->addLayout(droite, 1);

    // ---------- Barre du bas : prix du paquet + boutons ----------
    auto *prixPaquet = new QLabel;
    auto *btnRetour = creerBouton("←  Retour", "annulerBas");
    auto *btnFacture = creerBouton("Faire un devis", "annulerBas");
    btnFacture->setToolTip("Devis pour un client (cette couleur sur la 1re ligne) : remise, PDF avec le cachet, "
                           "envoi par e-mail avec Confirmer / Refuser");
    // « Demande de production » et « Passer une commande » retirés : tout passe par le devis
    // (devis -> commande -> Fabriquer -> bon de commande -> bon de livraison -> facture, onglet Ventes)
    auto *btnSuppr = creerBouton("Supprimer", "dangerBas");
    auto *btnModif = creerBouton("✎  Modifier", "enregistrerBas");
    // Métier innovant : essayage IA (corps généré sans visage, tenue de base, toute la collection)
    auto *btnEssayage = creerBouton("Essayage", "annulerBas");
    btnEssayage->setToolTip("L'IA génère un corps (Femme / Homme, à votre taille) qui porte cet article ; "
                            "essayez ensuite toute la collection sur ce même corps");
    if (page->width() < 1100)   // fenêtre à sa taille minimale : boutons plus serrés
        for (QPushButton *b : {btnRetour, btnFacture, btnSuppr, btnModif, btnEssayage})
            b->setStyleSheet("padding:0 12px; font-size:13px;");

    // Affiche une couleur : photo, nom, stock, prix et composition de cette couleur
    auto montrer = [=](int i) {
        *choisie = i;
        const Produit::Couleur &c = couleurs[i];
        if (apercu->aPhoto())
            photo->setPixmap(apercu->photoUnie(c.second, i == 0, 320, 400, 14));
        else
            photo->setPixmap(QPixmap(":/icons/placeholder.png").scaledToHeight(110, Qt::SmoothTransformation));
        badgeIa->setVisible(i > 0 && apercu->aPhoto());
        const QString pastille = c.second.compare("#FFFDF8", Qt::CaseInsensitive) == 0 ? "#E4EFEA" : c.second;
        nomChoisi->setText(QString("<span style='color:%1; font-size:16px;'>●</span> <b>%2</b> "
                                   "<span style='color:#5AA29B;'>%3</span>")
                               .arg(pastille, c.first.toHtmlEscaped(), c.second.toUpper()));

        const Produit v = p.pourCouleur(c);
        QString stock = v.stockPaquets() == 0 ? QString("<span style='color:#B4432F;'>Rupture de stock</span>")
                                              : QString("%1 paquet(s)").arg(v.stockPaquets());
        if (couleurs.size() > 1)
            stock += p.stockParCouleur()
                         ? QString(" <span style='color:#5AA29B; font-size:12px; font-weight:normal;'>"
                                   "· %1 au total</span>").arg(p.stockPaquets())
                         : QString(" <span style='color:#5AA29B; font-size:12px; font-weight:normal;'>"
                                   "· stock commun</span>");
        valeurStock->setText(stock);
        valeurPrix->setText(QString::number(v.prixPiece(), 'f', 3) + " DT");
        const QMap<QString, int> compo = v.composition();
        for (const QString &t : Produit::TAILLES)
            casesTailles[t]->setText(QString("<div style='color:#4B6461; font-size:11px; font-weight:bold;'>%1</div>"
                                             "<div style='font-size:16px; font-weight:bold;'>%2</div>")
                                         .arg(t).arg(compo.value(t, 0)));
        nbPieces->setText(QString("%1 pièce(s) par paquet").arg(v.totalPieces()));
        prixPaquet->setText(QString::number(v.prixPaquet(), 'f', 3).replace('.', ',') + " DT");
        for (int k = 0; k < casesStocks.size(); ++k) {
            casesStocks[k]->setObjectName(k == i ? "caseChoisie" : "caseTaille");
            casesStocks[k]->style()->unpolish(casesStocks[k]);   // la feuille de style suit le nouveau nom
            casesStocks[k]->style()->polish(casesStocks[k]);
        }
    };
    corpsCarte(cartePhoto)->addSpacing(4);
    corpsCarte(cartePhoto)->addWidget(titreCouleurs);
    corpsCarte(cartePhoto)->addWidget(creerRangeeCouleurs(*apercu, couleurs, 0, 54, 68, montrer));
    corpsCarte(cartePhoto)->addWidget(nomChoisi);
    corpsCarte(cartePhoto)->addStretch();
    montrer(0);

    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(entete);
    principal->addWidget(creerDefilement(contenu), 1);
    principal->addWidget(creerBarreBas("PRIX DU PAQUET", prixPaquet,
                                       {btnRetour, btnFacture, btnSuppr, btnEssayage, btnModif}));

    connect(btnRetour, &QPushButton::clicked, this, [this]() { fermerFormulaire(); });
    // facture pro forma et demande de production : pour la couleur affichée
#ifdef AVEC_COMMANDE
    connect(btnFacture, &QPushButton::clicked, this, [this, p, choisie, couleurs]() {
        editerDevis(QString(), p.id(), couleurs.value(*choisie).second);   // devis : remplace la facture pro forma
    });
#else
    btnFacture->hide();   // module Produit seul : pas de devis
#endif
    connect(btnModif, &QPushButton::clicked, this, [this, id]() {
        fermerFormulaire();
        formulaire(id);
    });
    connect(btnEssayage, &QPushButton::clicked, this, [this, id, choisie, couleurs]() {
        ouvrirEssayage(id, couleurs.value(*choisie).second);
    });
    connect(btnSuppr, &QPushButton::clicked, this, [this, id]() {
        if (Fenetre::question(this, "Supprimer", "Supprimer ce paquet définitivement ?") != QMessageBox::Yes)
            return;
        QString e;
        if (Produit().supprimer(id, &e)) {
            fermerFormulaire();
            afficherProduits();
        } else {
            Fenetre::critical(this, "Erreur", "Suppression impossible :\n" + e);
        }
    });
}

// Fenêtre d'essayage IA (produit/essayageinterface.cpp) ; à la fermeture : devis ou fiche de l'article choisi
void MainWindow::ouvrirEssayage(int idProduit, const QString &couleurCode)
{
    const EssayageUi::Resultat r = EssayageUi::ouvrir(this, idProduit, couleurCode);
#ifdef AVEC_COMMANDE
    if (r.action == EssayageUi::Resultat::Devis) {
        editerDevis(QString(), r.idProduit, r.couleurCode);
    } else
#endif
    if (r.action == EssayageUi::Resultat::Fiche) {
        if (m_pageForm)
            fermerFormulaire();
        detail(r.idProduit);
    }
}

void MainWindow::supprimer(int id)
{
    if (Fenetre::question(this, "Supprimer", "Supprimer ce paquet définitivement ?") != QMessageBox::Yes)
        return;

    QString err;
    if (Produit().supprimer(id, &err))
        afficherProduits();
    else
        Fenetre::critical(this, "Erreur", "Suppression impossible :\n" + err);
}
// ---------- Métier : tendances de vente (panneau de droite) ----------
// Les chiffres viennent des commandes : table CONTENIR (quel produit, combien) reliée à PRODUIT.
// Trois anneaux en pourcentages (part de chaque article / matière / couleur dans les pièces vendues),
// dessinés comme « Répartition des commandes » ; le reste du classement est regroupé dans « Autres ».
void MainWindow::afficherTendances()
{
    const Produit::Tendances t = Produit::tendances();

    if (m_anneauxTendance[0]) {
        m_anneauxTendance[0]->setDonnees(t.articles, false, 5);
        m_anneauxTendance[1]->setDonnees(t.matieres, false, 4);
        m_anneauxTendance[2]->setDonnees(t.couleurs, true, 4);   // pastilles = vraies couleurs vendues
        const QString vide = t.erreur.isEmpty() ? "Aucune vente pour le moment" : "Ventes indisponibles";
        for (auto *anneau : m_anneauxTendance)
            anneau->setMessageVide(vide);
    }

    if (!t.erreur.isEmpty()) {
        ui->trendSous->setText("Ventes indisponibles (lecture des commandes impossible)");
        ui->trendSous->setToolTip(t.erreur);
    } else if (t.totalPieces == 0) {
        ui->trendSous->setText("Aucune vente enregistrée dans les commandes");
        ui->trendSous->setToolTip("Les ventes sont lues dans CONTENIR (ou COMMANDE.PRODUITS).\n"
                                  "Pour tester : exécutez sql/darsan3a_base.sql dans SQL Developer.");
    } else {
        ui->trendSous->setText(QString("D'après %1 commande(s) · %2 pièce(s) vendue(s)")
                                   .arg(t.commandes).arg(t.totalPieces));
        ui->trendSous->setToolTip("Source : " + (t.source == "CONTENIR" ? QString("table CONTENIR")
                                                                          : QString("colonne COMMANDE.PRODUITS")));
    }
}

// ---------- Métier : impression du catalogue ----------
void MainWindow::on_btnPdf_clicked()
{
    imprimerCatalogue();
}

// Page "Imprimer le catalogue" (dans la fenêtre, à la place du catalogue)
void MainWindow::imprimerCatalogue()
{
    if (m_pageForm)
        return;
    QFrame *page = ouvrirPage(true);

    // Contenu : la liste est relue dans Oracle à chaque aperçu, donc un article ajouté ou supprimé
    // apparaît / disparaît tout de suite du catalogue imprimé
    auto *contenu = new QComboBox;
    contenu->addItem("Articles affichés (filtres actuels)");
    contenu->addItem("Tout le catalogue");
    contenu->addItem("Articles disponibles (en stock)");

    QString titreSaison;   // pastille de saison choisie -> "Catalogue Été"
    QPushButton *chips[] = {ui->chip2, ui->chip3, ui->chip4, ui->chip5};
    for (int i = 0; i < 4; ++i)
        if (chips[i]->isChecked())
            titreSaison = "Catalogue " + SAISONS[i].nom;

    auto creer = [this, contenu, titreSaison](QString *resume) -> std::shared_ptr<DocumentImprimable> {
        QString erreur;
        const QList<Produit> tous = Produit::lister(&erreur);
        QList<Produit> liste;
        const int choix = contenu->currentIndex();
        if (choix == 0) {
            liste = filtrerEtTrier(tous);
        } else {
            for (const Produit &p : tous)
                if (choix == 1 || p.stockPaquets() > 0)
                    liste.append(p);
            std::stable_sort(liste.begin(), liste.end(), [](const Produit &a, const Produit &b) {
                return QString::localeAwareCompare(a.nom(), b.nom()) < 0;
            });
        }
        if (choix != 0 || ui->comboTri->currentIndex() == 0)   // rangés par saison
            Produit::trierParSaison(liste);
        QString titre = choix == 0 ? titreSaison : QString();
        if (choix == 2)
            titre = "Catalogue disponible";
        auto doc = std::make_shared<CatalogueImprimable>(liste, titre);
        if (!erreur.isEmpty())
            *resume = "<span style='color:#B4432F;'>Lecture des produits impossible :<br>"
                      + erreur.toHtmlEscaped() + "</span>";
        else
            *resume = QString("<b>%1 paquet(s)</b> · %2 page(s) A4<br>Photos, saisons, compositions et prix.")
                          .arg(liste.size()).arg(doc->nombrePages());
        return doc;
    };

    auto rafraichir = pageImpression(page, "Imprimer le catalogue",
                                     "Aperçu du catalogue, nombre d'exemplaires et format : PDF, PNG ou imprimante.",
                                     QString("%1 paquet(s)").arg(Produit::lister().size()),
                                     {creerChamp("Contenu", contenu)}, creer,
                                     "catalogue_dar_el_san3aa", [this]() { fermerFormulaire(); });
    connect(contenu, &QComboBox::currentIndexChanged, page, rafraichir);
}

#ifdef AVEC_COMMANDE   // pro forma / passer commande : avec le module Commande
// Facture pro forma en deux étapes :
//  1) fenêtre « Paquets voulus par couleur » : une ligne par couleur (stock, composition, prix d'une pièce,
//     prix du paquet) et le nombre de paquets voulus ; le total se calcule en direct ;
//  2) aperçu d'impression (TVA, exemplaires, PDF / PNG / imprimante). « Annuler » revient à l'étape 1.
// Les calculs sont dans Produit::factureProForma (produit.cpp).
void MainWindow::imprimerProForma(const Produit &produit, int couleurChoisie)
{
    const QList<Produit::Couleur> couleurs = produit.couleursDisponibles();
    const int choisie = qBound(0, couleurChoisie, int(couleurs.size()) - 1);
    auto apercu = std::make_shared<ApercuCouleurs>();
    apercu->charger(produit.image());
    auto paquetsVoulus = std::make_shared<QMap<QString, int>>();   // code couleur -> paquets
    for (int i = 0; i < couleurs.size(); ++i)
        (*paquetsVoulus)[couleurs[i].second] = i == choisie ? 1 : 0;

    // ---------- Étape 1 : paquets voulus par couleur ----------
    QDialog fenetre(this);
    fenetre.setWindowTitle("Facture pro forma");
    tailleFenetre(&fenetre, 1100, 640);
    auto *page = new QFrame;
    page->setObjectName("pageForm");
    page->setStyleSheet(STYLE_FORMULAIRE);
    auto *cadre = new QVBoxLayout(&fenetre);
    cadre->setContentsMargins(0, 0, 0, 0);
    cadre->addWidget(page);

    auto *resume = new QLabel;
    resume->setObjectName("infoCarte");
    auto *carte = creerCarte("Paquets voulus par couleur", resume);
    auto *aide = new QLabel("Indiquez le nombre de paquets que le client veut dans chaque couleur (0 = aucun). "
                            "Chaque couleur garde son prix d'une pièce et la composition de son paquet.");
    aide->setObjectName("texte");
    aide->setWordWrap(true);
    corpsCarte(carte)->addWidget(aide);
    auto *grille = new QGridLayout;
    grille->setHorizontalSpacing(12);
    grille->setVerticalSpacing(8);
    const int cStock = 1, cCompo = 2, cPrix = 3, cPaquet = 4, cVoulus = 5, cMontant = 6, nbColonnes = 7;
    auto titre = [&](const QString &texte, int col, Qt::Alignment a = Qt::AlignCenter) {
        auto *l = new QLabel(texte);
        l->setObjectName("entetesColonnes");
        l->setAlignment(a);
        grille->addWidget(l, 0, col);
    };
    titre("COULEUR", 0);
    titre("EN STOCK", cStock);
    titre("PIÈCES / PAQUET", cCompo);
    titre("PRIX D'UNE PIÈCE", cPrix, Qt::AlignRight | Qt::AlignVCenter);
    titre("PRIX DU PAQUET", cPaquet, Qt::AlignRight | Qt::AlignVCenter);
    titre("PAQUETS VOULUS", cVoulus);
    titre("MONTANT", cMontant, Qt::AlignRight | Qt::AlignVCenter);
    grille->setColumnStretch(cCompo, 3);
    grille->setColumnStretch(cPrix, 2);
    grille->setColumnStretch(cPaquet, 2);
    grille->setColumnStretch(cVoulus, 2);
    grille->setColumnStretch(cMontant, 2);

    QList<QLabel *> montants;
    auto *totalBas = new QLabel;
    auto *alerte = new QLabel;
    alerte->setObjectName("infoImpression");
    alerte->setWordWrap(true);
    alerte->setTextFormat(Qt::RichText);
    auto majTotal = std::make_shared<std::function<void()>>();
    auto enDinars = [](double v) { return QString::number(v, 'f', 3).replace('.', ',') + " DT"; };

    for (int i = 0; i < couleurs.size(); ++i) {
        const Produit::Couleur c = couleurs[i];
        const Produit::StockCouleur sc = produit.stockCouleur(c.second);
        const int ligne = i + 1;
        auto *fond = new QFrame;
        fond->setObjectName(i == choisie ? "ligneChoisie" : "ligneProduit");
        grille->addWidget(fond, ligne, 0, 1, nbColonnes);

        auto *bloc = new QWidget;
        auto *ligneCouleur = new QHBoxLayout(bloc);
        ligneCouleur->setContentsMargins(10, 6, 4, 6);
        ligneCouleur->setSpacing(8);
        auto *vig = new QLabel;
        vig->setPixmap(apercu->vignette(c.second, i == 0, 34, 42));
        vig->setFixedSize(34, 42);
        auto *nomC = new QLabel(QString("<b>%1</b><br><span style='color:#5AA29B;'>%2</span>")
                                    .arg(c.first.toHtmlEscaped(), c.second.toUpper()));
        nomC->setObjectName("libelle");
        nomC->setTextFormat(Qt::RichText);
        ligneCouleur->addWidget(vig);
        ligneCouleur->addWidget(nomC, 1);
        grille->addWidget(bloc, ligne, 0);

        auto texte = [&](const QString &t, int col, Qt::Alignment a = Qt::AlignCenter) {
            auto *l = new QLabel(t);
            l->setObjectName("libelle");
            l->setTextFormat(Qt::RichText);
            l->setAlignment(a);
            grille->addWidget(l, ligne, col);
            return l;
        };
        texte(sc.paquets == 0 ? QString("<span style='color:#B4432F;'><b>Rupture</b></span>")
                              : QString("<b>%1</b> paquet(s)").arg(sc.paquets), cStock);
        QStringList compo;
        for (const QString &t : Produit::TAILLES)
            if (sc.composition.value(t, 0) > 0)
                compo << QString("%1:%2").arg(t).arg(sc.composition.value(t));
        texte(QString("<b>%1</b> <span style='color:#4B6461;'>(%2)</span>").arg(sc.totalPieces()).arg(compo.join(" ")),
              cCompo);
        texte(enDinars(sc.prixPiece), cPrix, Qt::AlignRight | Qt::AlignVCenter);
        texte("<b>" + enDinars(sc.prixPaquet()) + "</b>", cPaquet, Qt::AlignRight | Qt::AlignVCenter);

        auto *voulus = new QSpinBox;   // le titre de la colonne dit déjà « paquets »
        voulus->setRange(0, 9999);
        voulus->setValue(paquetsVoulus->value(c.second));
        voulus->setAlignment(Qt::AlignCenter);
        voulus->setMinimumWidth(110);
        connect(voulus, &QSpinBox::valueChanged, &fenetre, [=](int v) {
            (*paquetsVoulus)[c.second] = v;
            (*majTotal)();
        });
        grille->addWidget(voulus, ligne, cVoulus);
        auto *montant = texte(QString(), cMontant, Qt::AlignRight | Qt::AlignVCenter);
        montant->setObjectName("totalLigne");
        montant->setContentsMargins(0, 0, 16, 0);
        montants << montant;
    }
    corpsCarte(carte)->addLayout(grille);
    corpsCarte(carte)->addWidget(alerte);

    *majTotal = [=]() {
        const Produit::FactureProForma f = produit.factureProForma(*paquetsVoulus, false);
        QStringList manques;
        for (int i = 0; i < couleurs.size() && i < montants.size(); ++i) {
            const Produit::StockCouleur sc = produit.stockCouleur(couleurs[i].second);
            const int n = paquetsVoulus->value(couleurs[i].second);
            montants[i]->setText(n > 0 ? enDinars(sc.prixPaquet() * n) : QString("—"));
            if (n > sc.paquets)
                manques << QString("%1 : %2 voulu(s), %3 en stock").arg(couleurs[i].first.toHtmlEscaped()).arg(n)
                               .arg(sc.paquets);
        }
        alerte->setVisible(!manques.isEmpty());
        alerte->setText("<span style='color:#B9561A;'><b>Stock insuffisant</b> — " + manques.join(" · ")
                        + ". La pro forma reste possible ; pensez à une demande de production.</span>");
        resume->setText(QString("%1 paquet(s) · %2 pièces").arg(f.totalPaquets).arg(f.totalPieces));
        totalBas->setText(enDinars(f.totalHt));
    };
    (*majTotal)();

    auto *contenu = new QWidget;
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(28, 20, 24, 20);
    pile->addWidget(carte);
    pile->addStretch();
    auto *btnAnnuler = creerBouton("Annuler", "annulerBas");
    auto *btnSuivant = creerBouton("Suivant : aperçu  →", "enregistrerBas");
    btnSuivant->setDefault(true);
    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(creerEntete("Facture pro forma", produit.nom() + " · paquets voulus dans chaque couleur",
                                     QString("PRD-%1").arg(produit.id(), 4, 10, QChar('0'))));
    principal->addWidget(creerDefilement(contenu), 1);
    principal->addWidget(creerBarreBas("TOTAL HT", totalBas, {btnAnnuler, btnSuivant}));
    connect(btnAnnuler, &QPushButton::clicked, &fenetre, &QDialog::reject);

    // ---------- Étape 2 : aperçu et impression ----------
    connect(btnSuivant, &QPushButton::clicked, &fenetre, [=, &fenetre]() {
        if (produit.factureProForma(*paquetsVoulus, false).totalPaquets <= 0) {
            Fenetre::warning(&fenetre, "Facture pro forma", "Indiquez au moins un paquet dans une couleur.");
            return;
        }
        QDialog impression(&fenetre);
        impression.setWindowTitle("Imprimer la facture pro forma");
        tailleFenetre(&impression, 1180, 820);
        auto *pageImp = new QFrame;
        pageImp->setObjectName("pageForm");
        pageImp->setStyleSheet(STYLE_FORMULAIRE);
        auto *cadreImp = new QVBoxLayout(&impression);
        cadreImp->setContentsMargins(0, 0, 0, 0);
        cadreImp->addWidget(pageImp);

        auto *avecTva = new QCheckBox(QString("Ajouter la TVA (%1 %) et le timbre fiscal")
                                          .arg(qRound(Produit::TAUX_TVA * 100)));
        avecTva->setChecked(true);
        const QImage photo = recadrerSurArticle(sansFond(apercu->photo, apercu->image(couleurs[choisie].second, choisie == 0)));
        const QMap<QString, int> voulus = *paquetsVoulus;
        auto creer = [produit, voulus, avecTva, photo](QString *texte) -> std::shared_ptr<DocumentImprimable> {
            auto doc = std::make_shared<ProFormaImprimable>(produit, produit.factureProForma(voulus, avecTva->isChecked()),
                                                            photo);
            const Produit::FactureProForma &f = doc->facture();
            *texte = QString("<b>%1</b><br>%2 couleur(s) · %3 paquet(s) · %4 pièces<br>Total : "
                             "<b style='color:#13878A;'>%5 DT</b>")
                         .arg(f.numero.toHtmlEscaped()).arg(f.lignes.size()).arg(f.totalPaquets).arg(f.totalPieces)
                         .arg(QString::number(f.totalTtc, 'f', 3));
            return doc;
        };
        const QString nom = sansAccents(produit.nom()).replace(QRegularExpression("[^a-z0-9]+"), "_");
        auto rafraichir = pageImpression(pageImp, "Facture pro forma",
                                         produit.nom() + " · à remettre au client avant la confirmation de la commande.",
                                         QString("PRD-%1").arg(produit.id(), 4, 10, QChar('0')), {avecTva}, creer,
                                         "proforma_" + nom, [&impression]() { impression.accept(); });
        connect(avecTva, &QCheckBox::toggled, &impression, rafraichir);
        // « Annuler » de l'aperçu : retour aux quantités ; après l'impression : tout se ferme
        bool retour = false;
        for (QPushButton *b : pageImp->findChildren<QPushButton *>())
            if (Langue::texteOriginal(b) == "Annuler")
                connect(b, &QPushButton::clicked, &impression, [&retour]() { retour = true; });
        impression.exec();
        if (impression.result() == QDialog::Accepted && !retour)
            fenetre.accept();
    });
    styleFusion(page);
    fenetre.exec();
}


// Bouton « Passer une commande » (page détail) : ouvre le formulaire « Nouvelle commande » du module
// Commandes, avec ce paquet déjà choisi sur la première ligne (quantité 1, modifiable).
void MainWindow::passerCommande(int idProduit)
{
    fermerFormulaire();
    afficherModule(m_pageCommandes, ui->btnCommandes);
    afficherCommandes();
    ouvrirFormulaireCommande();   // nouvelle commande : une ligne de produit vide
    // La page Commandes était cachée : elle n'a pas encore pris la taille actuelle de la fenêtre.
    // On applique d'abord sa mise en page (zone qui défile = vraie taille), puis on place le
    // formulaire sur toute la page ; on recommence juste après l'affichage, par sécurité.
    if (m_pageCommandes && m_pageCommandes->layout())
        m_pageCommandes->layout()->activate();
    placerElementsCommandes();
    QTimer::singleShot(0, this, [this] { placerElementsCommandes(); });
    QTimer::singleShot(150, this, [this] { placerElementsCommandes(); });
    if (!m_lignesCmd.isEmpty() && m_lignesCmd.first().produit) {
        QComboBox *liste = m_lignesCmd.first().produit;
        const int i = liste->findData(idProduit);
        if (i >= 0)
            liste->setCurrentIndex(i);   // met à jour la photo, le prix et le total de la commande
    }
}

#endif // AVEC_COMMANDE
// #############################################################################
//  DEVIS, ONGLET VENTES, FABRIQUER, FACTURE, LIEN TÉLÉPHONE
// #############################################################################
using namespace ProduitInterface;

static constexpr double PI_DEVIS = 3.14159265358979323846;

// #############################################################################
//  1. DESSIN
// #############################################################################
namespace fichier_produit_produitinterface_cpp {

QString dt3(double v) { return QLocale(QLocale::French).toString(v, 'f', 3); }   // 1 140,000

QString compoLisible(const QMap<QString, int> &c, const QString &sep = "  ")
{
    QStringList l;
    for (const QString &t : Produit::TAILLES)
        if (c.value(t, 0) > 0) l << QString("%1 %2").arg(t).arg(c.value(t));
    return l.join(sep);
}

QString pastille(const QString &code)   // le blanc reste visible sur fond blanc
{
    return code.compare("#FFFDF8", Qt::CaseInsensitive) == 0 ? QString("#E4EFEA") : code;
}

bool mailValide(const QString &m)
{
    static const QRegularExpression re("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$");
    return re.match(m.trimmed()).hasMatch();
}

#ifdef AVEC_COMMANDE
QString remiseTexte(const Devis &d)
{
    if (d.montantRemise() <= 0) return QString();
    if (d.remiseEnPourcent)
        return QString("Remise %1 %").arg(QLocale(QLocale::French).toString(d.remise, 'f', d.remise == std::floor(d.remise) ? 0 : 2));
    return "Remise";
}
#endif

// Cadre arrondi avec un titre et des lignes (émetteur / client)
void cadreTexte(QPainter &p, const QRectF &r, const QString &titre, const QStringList &lignes, bool premiereEnGras)
{
    using namespace dessin;
    QPainterPath f;
    f.addRoundedRect(r, 14, 14);
    p.fillPath(f, FOND);
    p.setPen(QPen(BORD, 2));
    p.drawPath(f);
    p.setPen(TEAL);
    p.setFont(police(17, true));
    Langue::drawText(p, QRectF(r.left() + 22, r.top() + 12, r.width() - 44, 26), Qt::AlignLeft | Qt::AlignVCenter, titre);
    for (int i = 0; i < lignes.size(); ++i) {
        p.setPen(i == 0 && premiereEnGras ? QColor("#0F6F74") : TEXTE);
        p.setFont(police(i == 0 && premiereEnGras ? 21 : 18, i == 0 && premiereEnGras));
        Langue::drawText(p, QRectF(r.left() + 22, r.top() + 44 + i * 28, r.width() - 44, 28), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(p, lignes[i], r.width() - 44));
    }
}

void enTete(QPainter &p, const QString &titre, const QString &ligne2, const QString &ligne3)
{
    using namespace dessin;
    const int L = DocumentImprimable::LARGEUR;
    QLinearGradient degrade(0, 0, L, 0);
    degrade.setColorAt(0, TEAL);
    degrade.setColorAt(1, TEAL_CLAIR);
    p.fillRect(QRect(0, 0, L, 220), degrade);
    p.fillRect(QRect(0, 220, L, 8), ORANGE);
    QPixmap logo(":/icons/logo_blanc.png");
    if (!logo.isNull()) p.drawPixmap(QRectF(56, 22, 226, 176), logo, QRectF(logo.rect()));
    p.setPen(Qt::white);
    p.setFont(police(54, true));
    Langue::drawText(p, QRectF(320, 40, L - 380, 70), Qt::AlignLeft | Qt::AlignVCenter, titre);
    p.setFont(police(22));
    Langue::drawText(p, QRectF(320, 112, L - 380, 34), Qt::AlignLeft | Qt::AlignVCenter, ligne2);
    p.setFont(police(19));
    p.setPen(QColor(255, 255, 255, 215));
    Langue::drawText(p, QRectF(320, 150, L - 380, 30), Qt::AlignLeft | Qt::AlignVCenter, ligne3);
}

void piedDePage(QPainter &p, const QString &texte, int page, int pages)
{
    using namespace dessin;
    const int L = DocumentImprimable::LARGEUR, H = DocumentImprimable::HAUTEUR;
    const qreal marge = 60;
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(marge, H - 92), QPointF(L - marge, H - 92));
    p.setFont(police(16));
    p.setPen(GRIS);
    Langue::drawText(p, QRectF(marge, H - 88, L - 2 * marge - 200, 30), Qt::AlignLeft | Qt::AlignVCenter, texte);
    Langue::drawText(p, QRectF(marge, H - 58, 700, 30), Qt::AlignLeft | Qt::AlignVCenter, "Dar el san3aa — Connecter • Produire • Réussir");
    Langue::drawText(p, QRectF(L - marge - 300, H - 58, 300, 30), Qt::AlignRight | Qt::AlignVCenter,
               QString("Page %1 / %2").arg(page + 1).arg(pages));
}

} // namespace

namespace DevisUi {

void dessinerCachet(QPainter &p, const QPointF &centre, qreal rayon, const QString &mot, const QDateTime &quand,
                    qreal angle)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(centre);
    p.rotate(angle);
    const QColor encre(28, 74, 156, 215);                 // bleu de tampon
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(encre, rayon * 0.045));
    p.drawEllipse(QPointF(0, 0), rayon, rayon);
    p.setPen(QPen(encre, rayon * 0.018));
    p.drawEllipse(QPointF(0, 0), rayon * 0.80, rayon * 0.80);
    p.drawEllipse(QPointF(0, 0), rayon * 0.93, rayon * 0.93);

    // texte autour, lettre par lettre (en haut et en bas)
    auto texteEnArc = [&](const QString &texte, qreal milieuDeg, bool enHaut) {
        QFont f("Segoe UI");
        f.setPixelSize(qRound(rayon * (enHaut ? 0.15 : 0.115)));
        f.setBold(true);
        f.setLetterSpacing(QFont::AbsoluteSpacing, rayon * 0.01);
        p.setFont(f);
        const QFontMetricsF fm(f);
        const qreal r = rayon * 0.865;
        const qreal total = fm.horizontalAdvance(texte);
        qreal deg = milieuDeg - (enHaut ? 1 : -1) * (total / r) * 180.0 / PI_DEVIS / 2.0;
        for (const QChar ch : texte) {
            const qreal l = fm.horizontalAdvance(ch);
            const qreal pas = (l / r) * 180.0 / PI_DEVIS;
            const qreal milieu = deg + (enHaut ? 1 : -1) * pas / 2.0;
            p.save();
            p.rotate(milieu);
            p.translate(0, -r);                       // sur le cercle, à l'angle « milieu » (0 = en haut)
            if (!enHaut) p.rotate(180);               // en bas : lettres remises à l'endroit
            Langue::drawText(p, QRectF(-l / 2, -fm.height() / 2, l, fm.height()), Qt::AlignCenter, QString(ch));
            p.restore();
            deg += (enHaut ? 1 : -1) * pas;
        }
    };
    p.setPen(encre);
    texteEnArc("DAR EL SAN3AA", 0, true);
    texteEnArc("ATELIER DE CONFECTION", 180, false);
    // étoiles à gauche et à droite
    QFont fe("Segoe UI");
    fe.setPixelSize(qRound(rayon * 0.12));
    p.setFont(fe);
    Langue::drawText(p, QRectF(-rayon * 0.93, -rayon * 0.08, rayon * 0.13, rayon * 0.16), Qt::AlignCenter, "•");
    Langue::drawText(p, QRectF(rayon * 0.80, -rayon * 0.08, rayon * 0.13, rayon * 0.16), Qt::AlignCenter, "•");

    // centre : mot, date, heure
    QFont f1("Segoe UI");
    f1.setPixelSize(qRound(rayon * 0.24));
    f1.setBold(true);
    p.setFont(f1);
    Langue::drawText(p, QRectF(-rayon * 0.75, -rayon * 0.44, rayon * 1.5, rayon * 0.32), Qt::AlignCenter, mot);
    p.setPen(QPen(encre, rayon * 0.015));
    p.drawLine(QPointF(-rayon * 0.55, -rayon * 0.10), QPointF(rayon * 0.55, -rayon * 0.10));
    QFont f2("Segoe UI");
    f2.setPixelSize(qRound(rayon * 0.17));
    f2.setBold(true);
    p.setFont(f2);
    Langue::drawText(p, QRectF(-rayon * 0.75, -rayon * 0.06, rayon * 1.5, rayon * 0.24), Qt::AlignCenter, quand.toString("dd/MM/yyyy"));
    QFont f3("Segoe UI");
    f3.setPixelSize(qRound(rayon * 0.15));
    p.setFont(f3);
    Langue::drawText(p, QRectF(-rayon * 0.75, rayon * 0.20, rayon * 1.5, rayon * 0.22), Qt::AlignCenter, quand.toString("HH:mm"));
    p.restore();
}

QImage photoCouleur(int idProduit, const QString &couleurCode)
{
    static QHash<int, Produit> produits;
    static QHash<int, PhotoIa> photos;
    static QHash<QString, QImage> recolorees;
    const QString cle = QString("%1%2").arg(idProduit).arg(couleurCode.toUpper());
    if (recolorees.contains(cle)) return recolorees.value(cle);
    if (!produits.contains(idProduit)) {
        Produit p;
        p.charger(idProduit);
        produits.insert(idProduit, p);
    }
    const Produit &p = produits[idProduit];
    QImage original(ProduitInterface::cheminImage(p.image()));
    QImage resultat = original;
    if (!original.isNull()) {
        if (!photos.contains(idProduit)) photos.insert(idProduit, Produit::preparerPhoto(original, 600));
        const PhotoIa &ia = photos[idProduit];
        if (ia.estValide()) {
            const bool autre = !couleurCode.isEmpty() && QColor(couleurCode).isValid()
                               && couleurCode.compare(p.codeAffiche(), Qt::CaseInsensitive) != 0;
            // article sans fond (même rendu que les cartes Produits), recoloré si une autre couleur est demandée
            resultat = ProduitInterface::recadrerSurArticle(
                ProduitInterface::sansFond(ia, autre ? Produit::recolorer(ia, QColor(couleurCode)) : ia.image));
        }
    }
    recolorees.insert(cle, resultat);
    return resultat;
}

QString dossierDocuments(const QString &sousDossier)
{
    const QString d = QCoreApplication::applicationDirPath() + "/" + sousDossier;
    QDir().mkpath(d);
    return d;
}

// ---------- Icônes dessinées (thème de l'application) : boutons de l'application et e-mails ----------
QPixmap icone(const QString &nom, const QColor &couleur, int taille)
{
    QPixmap pm(taille, taille);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(taille / 24.0, taille / 24.0);              // dessin dans un carré de 24 x 24
    QPen trait(couleur, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(trait);
    p.setBrush(Qt::NoBrush);
    if (nom == "ok") {
        p.drawPolyline(QPolygonF({QPointF(4, 12.5), QPointF(9.5, 18), QPointF(20, 6.5)}));
    } else if (nom == "non") {
        p.drawLine(QPointF(6, 6), QPointF(18, 18));
        p.drawLine(QPointF(18, 6), QPointF(6, 18));
    } else if (nom == "mail") {
        p.drawRoundedRect(QRectF(3, 5.5, 18, 13), 2.5, 2.5);
        p.drawPolyline(QPolygonF({QPointF(4, 7), QPointF(12, 13), QPointF(20, 7)}));
    } else if (nom == "doc" || nom == "facture") {
        QPainterPath f;
        f.moveTo(6, 3); f.lineTo(14, 3); f.lineTo(19, 8); f.lineTo(19, 21); f.lineTo(6, 21); f.closeSubpath();
        p.drawPath(f);
        p.drawPolyline(QPolygonF({QPointF(14, 3), QPointF(14, 8), QPointF(19, 8)}));
        if (nom == "facture") {
            p.drawPolyline(QPolygonF({QPointF(9, 15), QPointF(11.5, 17.5), QPointF(16, 12.5)}));
        } else {
            p.drawLine(QPointF(9, 12.5), QPointF(16, 12.5));
            p.drawLine(QPointF(9, 16.5), QPointF(14, 16.5));
        }
    } else if (nom == "camion") {
        p.drawRect(QRectF(2.5, 6.5, 11, 9.5));
        QPainterPath c;
        c.moveTo(13.5, 9.5); c.lineTo(18, 9.5); c.lineTo(21.5, 13); c.lineTo(21.5, 16); c.lineTo(13.5, 16);
        p.drawPath(c);
        p.setBrush(couleur);
        p.drawEllipse(QPointF(7, 18), 1.9, 1.9);
        p.drawEllipse(QPointF(17.5, 18), 1.9, 1.9);
    } else if (nom == "fabriquer") {                    // roue dentée
        p.drawEllipse(QPointF(12, 12), 3, 3);
        p.drawEllipse(QPointF(12, 12), 6.5, 6.5);
        for (int i = 0; i < 8; ++i) {
            p.save();
            p.translate(12, 12);
            p.rotate(i * 45);
            p.drawLine(QPointF(0, -6.5), QPointF(0, -9.5));
            p.restore();
        }
    } else if (nom == "lien") {                          // flèche « ouvrir »
        p.drawLine(QPointF(5, 12), QPointF(19, 12));
        p.drawPolyline(QPolygonF({QPointF(13, 6), QPointF(19, 12), QPointF(13, 18)}));
    } else if (nom == "telephone") {
        p.drawRoundedRect(QRectF(7, 2.5, 10, 19), 2.5, 2.5);
        p.drawLine(QPointF(11, 18.5), QPointF(13, 18.5));
    } else if (nom == "sortie") {                        // déconnexion : porte + flèche vers la sortie
        p.drawPolyline(QPolygonF({QPointF(13, 4), QPointF(5, 4), QPointF(5, 20), QPointF(13, 20)}));
        p.drawLine(QPointF(10, 12), QPointF(21, 12));
        p.drawPolyline(QPolygonF({QPointF(17, 8), QPointF(21, 12), QPointF(17, 16)}));
    } else if (nom == "historique") {                    // horloge avec flèche de retour
        QPainterPath arc;
        arc.arcMoveTo(QRectF(3.5, 3.5, 17, 17), 160);
        arc.arcTo(QRectF(3.5, 3.5, 17, 17), 160, -320);
        p.drawPath(arc);
        p.drawPolyline(QPolygonF({QPointF(2.5, 7.5), QPointF(4.2, 11), QPointF(7.8, 9.6)}));
        p.drawPolyline(QPolygonF({QPointF(12, 7.5), QPointF(12, 12), QPointF(15, 14)}));
    } else if (nom == "imprimer") {
        p.drawRect(QRectF(7, 3, 10, 5));
        p.drawRoundedRect(QRectF(3, 8, 18, 9), 2, 2);
        p.drawRect(QRectF(7, 14, 10, 7));
    }
    return pm;
}

QIcon iconeQt(const QString &nom, const QString &couleur)
{
    return QIcon(icone(nom, QColor(couleur), 48));
}

// icônes des e-mails (PNG dans le dossier icones/), envoyées DANS l'e-mail (« cid: ») : pas d'émoji
QStringList iconesMail()
{
    struct I { const char *cid, *nom, *couleur; };
    static const I icones[] = {{"ic_doc", "doc", "#FFFDF8"},    {"ic_ok", "ok", "#FFFDF8"},
                               {"ic_non", "non", "#B4432F"},    {"ic_lien", "lien", "#FFFDF8"},
                               {"ic_facture", "facture", "#FFFDF8"}, {"ic_camion", "camion", "#FFFDF8"}};
    QStringList liste;
    const QString dossier = dossierDocuments("icones");
    for (const I &i : icones) {
        const QString chemin = dossier + "/" + i.cid + ".png";
        if (!QFile::exists(chemin)) icone(i.nom, QColor(i.couleur), 48).save(chemin, "PNG");
        liste << QString("%1|%2").arg(i.cid, chemin);
    }
    return liste;
}

namespace {
QString img(const char *cid, int taille = 18)
{
    return QString("<img src=\"cid:%1\" width=\"%2\" height=\"%2\" alt=\"\" style=\"vertical-align:middle;border:0\">")
        .arg(cid).arg(taille);
}

QString bouton(const QString &lien, const QString &texte, const char *cid, bool plein, const QString &couleur)
{
    return QString("<a href=\"%1\" style=\"display:inline-block;text-decoration:none;padding:12px 22px;border-radius:10px;"
                   "font-weight:bold;font-size:15px;margin:4px;%2\">%3&nbsp;&nbsp;%4</a>")
        .arg(lien.toHtmlEscaped(),
             plein ? QString("background:%1;color:#FFFDF8;border:2px solid %1;").arg(couleur)
                   : QString("background:#FFFDF8;color:%1;border:2px solid #B4432F;").arg(couleur),
             img(cid), texte);
}

// cadre commun des e-mails : bandeau turquoise avec l'icône du document
QString gabarit(const char *cidIcone, const QString &titre, const QString &corps)
{
    return QString("<div style=\"font-family:'DS Manrope';color:#16363A;max-width:620px\">"
                   "<div style=\"background:#13878A;color:white;padding:16px 20px;border-radius:10px 10px 0 0;"
                   "border-bottom:4px solid #E2712B\"><table cellpadding=\"0\" cellspacing=\"0\"><tr>"
                   "<td style=\"padding-right:14px\">%1</td><td><b style=\"font-size:20px\">Dar el San3aa</b><br>%2</td>"
                   "</tr></table></div>"
                   "<div style=\"border:1px solid #EAE2D5;border-top:none;padding:18px 20px;border-radius:0 0 10px 10px\">"
                   "%3<p>Merci pour votre confiance !<br>L'équipe Dar el San3aa</p></div></div>")
        .arg(img(cidIcone, 34), titre.toHtmlEscaped(), corps);
}
} // namespace

#ifdef AVEC_COMMANDE   // calculs et e-mails des ventes
// Tableau « comment le total est calculé » : prix d'un paquet x paquets, total avant / après remise
QString tableCalculHtml(const QList<LigneDevis> &lignes, double brut, const QString &remise, double montantRemise,
                        double total)
{
    const QString td = "padding:7px 10px;border-bottom:1px solid #EAE2D5;";
    QString h = "<table style=\"border-collapse:collapse;width:100%\"><tr style=\"background:#F3EDE3;color:#13878A\">"
                "<th style=\"padding:7px 10px;text-align:left\">Article</th>"
                "<th style=\"padding:7px 10px;text-align:right\">Prix d'un paquet</th>"
                "<th style=\"padding:7px 10px\">Paquets</th>"
                "<th style=\"padding:7px 10px;text-align:right\">Montant</th></tr>";
    for (const LigneDevis &l : lignes)
        h += QString("<tr><td style=\"%1\"><b>%2</b><br><span style=\"color:#4B6461;font-size:12px\">"
                     "<span style=\"color:%3\">&#9679;</span> %4 · %5 pièces / paquet</span></td>"
                     "<td style=\"%1text-align:right\">%6 DT</td><td style=\"%1text-align:center\">× %7</td>"
                     "<td style=\"%1text-align:right\">%8 DT</td></tr>")
                 .arg(td, l.produit.toHtmlEscaped(), pastille(l.couleurCode), l.couleurNom.toHtmlEscaped())
                 .arg(l.piecesParPaquet()).arg(dt3(l.prixPaquet())).arg(l.paquets).arg(dt3(l.montant()));
    h += QString("<tr><td colspan=\"3\" style=\"padding:7px 10px;text-align:right\">Total avant remise</td>"
                 "<td style=\"padding:7px 10px;text-align:right\"><b>%1 DT</b></td></tr>").arg(dt3(brut));
    if (montantRemise > 0.0005)
        h += QString("<tr><td colspan=\"3\" style=\"padding:7px 10px;text-align:right;color:#13878A\">Remise%1</td>"
                     "<td style=\"padding:7px 10px;text-align:right;color:#13878A\"><b>&minus; %2 DT</b></td></tr>")
                 .arg(remise.isEmpty() ? QString() : " " + remise.toHtmlEscaped(), dt3(montantRemise));
    // prix HT : TVA + timbre fiscal, puis le net à payer TTC (même calcul que les documents)
    auto ligneHt = [&](const QString &cle, const QString &valeur) {
        h += QString("<tr><td colspan=\"3\" style=\"padding:5px 10px;text-align:right\">%1</td>"
                     "<td style=\"padding:5px 10px;text-align:right\">%2 DT</td></tr>").arg(cle, valeur);
    };
    ligneHt("<b>Total HT</b>", "<b>" + dt3(total) + "</b>");
    ligneHt(QString("TVA %1 %").arg(qRound(Produit::TAUX_TVA * 100)), dt3(total * Produit::TAUX_TVA));
    ligneHt("Timbre fiscal", dt3(total > 0 ? Produit::TIMBRE_FISCAL : 0.0));
    h += QString("<tr><td colspan=\"3\" style=\"padding:10px;text-align:right;font-size:17px;background:#0F6F74;color:#FFFDF8;"
                 "border-radius:8px 0 0 8px\"><b>Net à payer TTC</b></td><td style=\"padding:10px;text-align:right;"
                 "font-size:17px;background:#0F6F74;color:#FFFDF8;border-radius:0 8px 8px 0\"><b>%1 DT</b></td></tr></table>")
             .arg(dt3(ttcDepuisHt(total)));
    return h;
}

// Même calcul, en texte riche pour les fenêtres de l'application (aperçu d'impression, onglet Ventes)
QString calculTexteRiche(const QList<LigneDevis> &lignes, double brut, const QString &remise, double montantRemise,
                         double total)
{
    QString r = "<b style='color:#13878A;'>Détail du calcul</b><table width='100%' cellspacing='0' cellpadding='2'>";
    for (const LigneDevis &l : lignes)
        r += QString("<tr><td><span style='color:%1;'>●</span> %2 · %3<br><span style='color:#4B6461;'>%4 DT × %5</span></td>"
                     "<td align='right' valign='bottom'>%6 DT</td></tr>")
                 .arg(pastille(l.couleurCode), l.produit.toHtmlEscaped(), l.couleurNom.toHtmlEscaped(), dt3(l.prixPaquet()))
                 .arg(l.paquets).arg(dt3(l.montant()));
    r += QString("<tr><td style='border-top:1px solid #EAE2D5;'>Total avant remise</td>"
                 "<td align='right' style='border-top:1px solid #EAE2D5;'><b>%1 DT</b></td></tr>").arg(dt3(brut));
    if (montantRemise > 0.0005)
        r += QString("<tr><td style='color:#13878A;'>Remise %1</td><td align='right' style='color:#13878A;'><b>− %2 DT</b></td></tr>")
                 .arg(remise.toHtmlEscaped(), dt3(montantRemise));
    r += QString("<tr><td>Total HT</td><td align='right'><b>%1 DT</b></td></tr>"
                 "<tr><td>TVA %2 % + timbre fiscal</td><td align='right'>%3 DT</td></tr>"
                 "<tr><td style='font-size:14px;'><b>Net à payer TTC</b></td>"
                 "<td align='right' style='font-size:15px;color:#13878A;'><b>%4 DT</b></td></tr></table>")
             .arg(dt3(total)).arg(qRound(Produit::TAUX_TVA * 100))
             .arg(dt3(total > 0 ? total * Produit::TAUX_TVA + Produit::TIMBRE_FISCAL : 0.0), dt3(ttcDepuisHt(total)));
    return r;
}

CalculVente calculCommande(const QString &idCommande)
{
    CalculVente cv;
    Commande c;
    if (!c.chercher(idCommande)) return cv;
    cv.remisePct = c.getRemise();
    cv.devis = Devis::devisDeCommande(idCommande);
    bool depuisDevis = false;
    if (!cv.devis.isEmpty()) {
        Devis d;
        if (d.charger(cv.devis)) {
            QMap<int, int> parDevis, parCommande;
            for (const LigneDevis &l : d.lignes) parDevis[l.idProduit] += l.paquets;
            for (const LigneCommande &l : c.getLignes()) parCommande[l.idProduit] += l.quantite;
            if (parDevis == parCommande) {              // les lignes du devis (une par couleur) sont encore justes
                cv.lignes = d.lignes;
                depuisDevis = true;
            }
        }
    }
    if (!depuisDevis)
        for (const LigneCommande &lc : c.getLignes()) {
            Produit p;
            p.charger(lc.idProduit);
            LigneDevis l;
            l.idProduit = lc.idProduit;
            l.produit = lc.nom;
            l.couleurNom = p.couleur();
            l.couleurCode = p.codeAffiche();
            l.paquets = lc.quantite;
            l.composition = lc.composition;
            l.prixPiece = lc.pieces() > 0 ? lc.prix / lc.pieces() : 0;
            l.categorie = p.categorie();
            l.matiere = p.matiere();
            cv.lignes << l;
        }
    for (const LigneDevis &l : cv.lignes) cv.brut += l.montant();
    cv.brut = qRound64(cv.brut * 1000.0) / 1000.0;
    cv.total = qRound64(cv.brut * (100.0 - cv.remisePct) * 10.0) / 1000.0;
    cv.montantRemise = cv.brut - cv.total;
    if (cv.remisePct > 0)
        cv.remise = QLocale(QLocale::French).toString(cv.remisePct, 'f', cv.remisePct == std::floor(cv.remisePct) ? 0 : 2) + " %";
    return cv;
}

QString sujetMailDevis(const Devis &d)
{
    return QString("Dar el San3aa : votre devis %1 (%2 DT)").arg(d.numero, dt3(d.total()));
}

QString corpsMailDevis(const Devis &d, const QString &lien)
{
    QString boutons;
    if (!lien.isEmpty())
        boutons = QString("<div style=\"text-align:center;margin:20px 0 8px\">%1 %2</div>"
                          "<p style=\"text-align:center;color:#4B6461;font-size:13px;margin:0\">Le bouton ouvre la page de "
                          "votre devis : un seul clic pour confirmer ou refuser.</p>")
                      .arg(bouton(lien, "Confirmer la commande", "ic_ok", true, "#13878A"),
                           bouton(lien, "Refuser", "ic_non", false, "#B4432F"));
    const QString corps =
        QString("<p>Bonjour <b>%1</b>,</p><p>Merci pour votre demande. Voici votre devis <b>%2</b> du %3 "
                "(le PDF est joint à cet e-mail) :</p>%4"
                "<p>Ce devis est valable jusqu'au <b>%5</b>%6.</p>%7"
                "<p>Vous pouvez aussi répondre à cet e-mail ou nous appeler pour confirmer.</p>")
            .arg(d.client.toHtmlEscaped(), d.numero, d.date.toString("dd/MM/yyyy à HH:mm"),
                 tableCalculHtml(d.lignes, d.sousTotal(), remiseTexte(d).mid(7), d.montantRemise(), d.total()),
                 d.validite.toString("dd/MM/yyyy"),
                 d.dateLivraison.isValid() ? QString(" · livraison souhaitée le %1").arg(d.dateLivraison.toString("dd/MM/yyyy"))
                                           : QString(),
                 boutons);
    return gabarit("ic_doc", "Votre devis " + d.numero, corps);
}

QString numeroFacture(const QString &idCommande)
{
    // numéro légal : chronologique, sans trou ni doublon (FA-2026-0001...), attribué une seule fois
    // quand la commande est livrée (commande.cpp : ::numeroFacture)
    QString numero = ::numeroFacture(idCommande, false);
    if (numero.isEmpty()) {
        Commande c;
        if (c.chercher(idCommande) && c.getStatut() == "Livrée") numero = ::numeroFacture(idCommande, true);
    }
    return numero.isEmpty() ? QString("(à la livraison)") : numero;
}

QString corpsMailFacture(const Commande &c, const QString &numero)
{
    const CalculVente cv = calculCommande(c.getId());
    const QString corps =
        QString("<p>Bonjour <b>%1</b>,</p><p>Vous avez bien reçu votre commande <b>%2</b> : merci ! Votre <b>facture %3</b> "
                "est jointe à cet e-mail (PDF), avec votre signature de réception.</p>%4"
                "<p>Paiement : <b>%5</b></p>")
            .arg(c.getClient().toHtmlEscaped(), c.getId(), numero,
                 tableCalculHtml(cv.lignes, cv.brut, cv.remise, cv.montantRemise, cv.total), c.getPaiement().toHtmlEscaped());
    return gabarit("ic_facture", "Votre facture " + numero, corps);
}

// Bon de commande (« bc ») ou bon de livraison (« bl ») : PDF joint, calcul, lien de suivi
QString corpsMailDocument(const QString &type, const Commande &c)
{
    const CalculVente cv = calculCommande(c.getId());
    const QString lien = ServeurSuivi::instance().lien(c.getId());
    const bool bl = type == "bl";
    QString suivi;
    if (!lien.isEmpty())
        suivi = QString("<div style=\"text-align:center;margin:18px 0 6px\">%1</div>"
                        "<p style=\"text-align:center;color:#4B6461;font-size:13px;margin:0\">%2</p>")
                    .arg(bouton(lien, "Suivre ma commande", "ic_lien", true, "#13878A"),
                         bl ? QString("À la livraison, ouvrez ce lien pour signer et confirmer la réception.")
                            : QString("Suivez chaque étape de votre commande en direct."));
    const QString corps =
        QString("<p>Bonjour <b>%1</b>,</p><p>Voici votre <b>%2</b> (PDF joint à cet e-mail).%3</p>%4%5")
            .arg(c.getClient().toHtmlEscaped(),
                 bl ? QString("bon de livraison %1").arg(c.getNumLivraison()) : QString("bon de commande %1").arg(c.getId()),
                 bl ? QString(" Livraison prévue le <b>%1</b> à %2%3.")
                          .arg(c.getDateLivraison().toString("dd/MM/yyyy"), c.getAdresse().toHtmlEscaped(),
                               c.getLivreur().isEmpty() ? QString() : " par " + c.getLivreur().toHtmlEscaped())
                    : QString(),
                 tableCalculHtml(cv.lignes, cv.brut, cv.remise, cv.montantRemise, cv.total), suivi);
    return gabarit(bl ? "ic_camion" : "ic_doc",
                   bl ? "Bon de livraison " + c.getNumLivraison() : "Bon de commande " + c.getId(), corps);
}

#endif // AVEC_COMMANDE
} // namespace DevisUi

#ifdef AVEC_COMMANDE   // devis, facture, ventes, bons, avoirs : avec le module Commande
// =============================================================================
//  DEVIS A4
//    page 1 : bandeau, émetteur / client, 2 rangées de 3 cartes
//    pages suivantes : 3 rangées ; la dernière page garde la place des totaux (2 rangées au plus)
// =============================================================================
DevisImprimable::DevisImprimable(const Devis &d, const QString &lien)
    : m_d(d), m_lien(lien)
{
    for (const LigneDevis &l : m_d.lignes) m_photos << DevisUi::photoCouleur(l.idProduit, l.couleurCode);
    const int n = int(m_d.lignes.size());
    // bloc du bas : détail du calcul (une ligne par article), cachet, QR code ; jamais plus haut qu'une page
    const qreal limite = HAUTEUR - 96, hautPage = 256, hautPage1 = 256 + 130 + 24;
    const qreal fixe = 34 + 30 + 10 + 36 + (m_d.montantRemise() > 0 ? 36 : 0) + 84 + 30;
    m_hLigneCalcul = qBound<qreal>(18, (limite - hautPage - 40 - fixe) / qMax(1, n), 32);
    m_hBloc = qMax<qreal>(300, fixe + n * m_hLigneCalcul) + (m_d.note.trimmed().isEmpty() ? 0 : 46);
    const qreal hRangee = H_CARTE + 24;
    auto rangees = [&](qreal place) { return place < H_CARTE ? 0 : int((place + 24) / hRangee); };
    int debut = 0;
    bool premiere = true;
    while (true) {
        const qreal y0 = premiere ? hautPage1 : hautPage;
        const int reste = n - debut;
        Page pg;
        pg.debut = debut;
        pg.coordonnees = premiere;
        const int avecTotaux = rangees(limite - y0 - 24 - m_hBloc) * 3;
        if (reste <= avecTotaux) {                         // tout le reste + le bloc du calcul
            pg.nombre = reste;
            pg.totaux = true;
            m_pages << pg;
            break;
        }
        pg.nombre = qMin(reste, rangees(limite - y0) * 3);   // cette page : des cartes seulement
        m_pages << pg;
        debut += pg.nombre;
        premiere = false;
    }
}

bool DevisImprimable::exporterPdfSilencieux(const QString &fichier) const
{
    QString erreur;
    return exporterPdf(fichier, 1, &erreur);
}

void DevisImprimable::dessinerPage(QPainter &p, int page) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);   // PDF : toujours sur fond blanc
    const Page pg = m_pages.value(page);

    enTete(p, "Devis", "Dar el san3aa  ·  Atelier de confection — vente en paquets XS → XXL",
           QString("N° %1   ·   édité le %2 à %3   ·   valable jusqu'au %4")
               .arg(m_d.numero, m_d.date.toString("dd/MM/yyyy"), m_d.date.toString("HH:mm"),
                    m_d.validite.toString("dd/MM/yyyy")));

    const qreal marge = 60, ecart = 26;
    qreal y = 256;
    if (pg.coordonnees) {
        const qreal l = (LARGEUR - 2 * marge - 30) / 2;
        cadreTexte(p, QRectF(marge, y, l, 130), "Émetteur",
                   {"Dar el san3aa", "Atelier de confection — vente en gros", "Tunis, Tunisie"}, true);
        QStringList client = {m_d.client};
        client << (m_d.email.isEmpty() ? QString("E-mail : —") : m_d.email);
        QStringList ligne3;
        if (!m_d.tel.isEmpty()) ligne3 << "Tél. " + m_d.tel;
        if (!m_d.adresse.isEmpty()) ligne3 << m_d.adresse;
        client << (ligne3.isEmpty() ? QString("—") : ligne3.join("  ·  "));
        cadreTexte(p, QRectF(marge + l + 30, y, l, 130), "Client", client, true);
        y += 130 + 24;
    }

    // cartes
    const qreal lCarte = (LARGEUR - 2 * marge - 2 * ecart) / 3.0;
    const qreal hCarte = H_CARTE;
    for (int i = 0; i < pg.nombre; ++i)
        dessinerCarte(p, QRectF(marge + (i % 3) * (lCarte + ecart), y + (i / 3) * (hCarte + 24), lCarte, hCarte),
                      pg.debut + i);
    const int rangees = (pg.nombre + 2) / 3;
    y += rangees * hCarte + qMax(0, rangees - 1) * 24 + 24;
    if (m_d.lignes.isEmpty()) {
        p.setPen(GRIS);
        p.setFont(police(24));
        Langue::drawText(p, QRectF(0, y, LARGEUR, 80), Qt::AlignCenter, "Aucun article dans ce devis.");
        y += 100;
    }
    if (pg.totaux) dessinerTotaux(p, y);

    piedDePage(p, QString("Devis valable jusqu'au %1 · il devient une commande dès votre confirmation (lien, e-mail ou téléphone).")
                      .arg(m_d.validite.toString("dd/MM/yyyy")),
               page, nombrePages());
    p.restore();
}

void DevisImprimable::dessinerCarte(QPainter &p, const QRectF &r, int index) const
{
    using namespace dessin;
    const LigneDevis &l = m_d.lignes[index];
    p.save();
    QPainterPath forme;
    forme.addRoundedRect(r, 18, 18);
    p.fillPath(forme, Qt::white);
    p.setPen(QPen(BORD, 2));
    p.drawPath(forme);

    // photo (dans la couleur demandée)
    const QRectF zonePhoto(r.left(), r.top(), r.width(), 152);
    p.save();
    QPainterPath clip;
    clip.addRoundedRect(QRectF(zonePhoto.left(), zonePhoto.top(), zonePhoto.width(), zonePhoto.height() + 20), 18, 18);
    QPainterPath rect;
    rect.addRect(zonePhoto);
    p.setClipPath(clip.intersected(rect));
    p.fillRect(zonePhoto, fondSaison(l.saison));
    const QImage photo = m_photos.value(index);
    if (!photo.isNull()) {   // l'article entier (pas recadré), comme sur la photo du catalogue
        const QSizeF t = QSizeF(photo.size()).scaled(zonePhoto.size() * 0.92, Qt::KeepAspectRatio);
        p.drawImage(QRectF(zonePhoto.center().x() - t.width() / 2, zonePhoto.center().y() - t.height() / 2, t.width(), t.height()),
                    photo, QRectF(photo.rect()));
    } else {
        dessinerPhoto(p, zonePhoto, QString());
    }
    p.restore();

    // badges : saison à gauche, paquets demandés à droite
    if (!l.saison.isEmpty()) {
        p.setFont(police(17, true));
        const QString nomS = Produit::nomSaison(l.saison);
        const QRectF badge(r.left() + 14, r.top() + 14, p.fontMetrics().horizontalAdvance(nomS) + 34, 32);
        QPainterPath pb;
        pb.addRoundedRect(badge, 16, 16);
        p.fillPath(pb, QColor(255, 255, 255, 230));
        p.setPen(couleurSaison(l.saison));
        Langue::drawText(p, badge, Qt::AlignCenter, nomS);
    }
    {
        p.setFont(police(15, true));
        const QString t = QString("× %1 paquet%2").arg(l.paquets).arg(l.paquets > 1 ? "s" : "");
        const qreal lb = p.fontMetrics().horizontalAdvance(t) + 26;
        const QRectF badge(r.right() - 14 - lb, r.top() + 14, lb, 30);
        QPainterPath pb;
        pb.addRoundedRect(badge, 15, 15);
        p.fillPath(pb, TEAL);
        p.setPen(Qt::white);
        Langue::drawText(p, badge, Qt::AlignCenter, t);
    }

    const qreal x = r.left() + 20, largeur = r.width() - 40;
    qreal y = zonePhoto.bottom() + 10;
    p.setPen(QColor("#0F6F74"));
    p.setFont(police(26, true));
    Langue::drawText(p, QRectF(x, y, largeur, 34), Qt::AlignLeft | Qt::AlignVCenter, couper(p, l.produit, largeur));
    y += 36;

    p.setPen(QPen(QColor("#C4ECE2"), 1.5));
    p.setBrush(QColor(l.couleurCode));
    p.drawEllipse(QRectF(x, y + 5, 18, 18));
    p.setBrush(Qt::NoBrush);
    QStringList details = {l.couleurNom};
    if (!l.categorie.isEmpty()) details << l.categorie;
    if (!l.matiere.isEmpty()) details << l.matiere;
    p.setPen(QColor("#13878A"));
    p.setFont(police(19));
    Langue::drawText(p, QRectF(x + 28, y, largeur - 28, 28), Qt::AlignLeft | Qt::AlignVCenter, couper(p, details.join(" · "), largeur - 28));
    y += 30;

    p.setPen(GRIS);
    p.setFont(police(15));
    Langue::drawText(p, QRectF(x, y, largeur, 24), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, QString("%1 pièces : %2").arg(l.piecesParPaquet()).arg(compoLisible(l.composition)), largeur));
    y += 30;
    p.setPen(QPen(BORD, 1.5));
    p.drawLine(QPointF(x, y), QPointF(x + largeur, y));
    y += 6;

    p.setPen(GRIS);
    p.setFont(police(16));
    Langue::drawText(p, QRectF(x, y, largeur, 22), Qt::AlignLeft | Qt::AlignVCenter, "Prix d'une pièce : " + dt(l.prixPiece));
    y += 22;
    p.setPen(TEAL);
    p.setFont(police(26, true));
    const QString prix = dt(l.prixPaquet());
    Langue::drawText(p, QRectF(x, y, largeur, 36), Qt::AlignLeft | Qt::AlignVCenter, prix);
    const qreal lp = p.fontMetrics().horizontalAdvance(prix);
    p.setPen(GRIS);
    p.setFont(police(17));
    Langue::drawText(p, QRectF(x + lp + 6, y + 3, largeur - lp - 6, 34), Qt::AlignLeft | Qt::AlignVCenter, "/ paquet");

    // bande du bas : montant de la ligne
    const QRectF bande(r.left() + 12, r.bottom() - 52, r.width() - 24, 40);
    QPainterPath pbande;
    pbande.addRoundedRect(bande, 12, 12);
    p.fillPath(pbande, QColor("#E4EFEA"));
    p.setPen(TEXTE);
    p.setFont(police(17));
    Langue::drawText(p, bande.adjusted(14, 0, -14, 0), Qt::AlignLeft | Qt::AlignVCenter,
               QString("%1 pièces").arg(l.paquets * l.piecesParPaquet()));
    p.setPen(QColor("#0F6F74"));
    p.setFont(police(19, true));
    Langue::drawText(p, bande.adjusted(14, 0, -14, 0), Qt::AlignRight | Qt::AlignVCenter, dt(l.montant()));
    p.restore();
}

qreal DevisImprimable::dessinerTotaux(QPainter &p, qreal y) const
{
    using namespace dessin;
    const qreal marge = 60;

    // ---- à droite : détail du calcul (prix d'un paquet x paquets = montant), avant / après remise ----
    const qreal lr = 590, xr = LARGEUR - marge - lr;
    qreal yr = y;
    p.setPen(TEAL);
    p.setFont(police(19, true));
    Langue::drawText(p, QRectF(xr, yr, lr, 30), Qt::AlignLeft | Qt::AlignVCenter, "Détail du calcul");
    yr += 34;
    const qreal cArticle = 235, cPrix = 145, cPaquets = 74, cMontant = lr - cArticle - cPrix - cPaquets;
    QPainterPath fondEntete;
    fondEntete.addRoundedRect(QRectF(xr, yr, lr, 28), 8, 8);
    p.fillPath(fondEntete, QColor("#E4EFEA"));
    p.setPen(QColor("#13878A"));
    p.setFont(police(14, true));
    Langue::drawText(p, QRectF(xr + 10, yr, cArticle - 10, 28), Qt::AlignLeft | Qt::AlignVCenter, "Article");
    Langue::drawText(p, QRectF(xr + cArticle, yr, cPrix - 6, 28), Qt::AlignRight | Qt::AlignVCenter, "Prix d'un paquet");
    Langue::drawText(p, QRectF(xr + cArticle + cPrix, yr, cPaquets, 28), Qt::AlignCenter, "Paquets");
    Langue::drawText(p, QRectF(xr + lr - cMontant, yr, cMontant - 10, 28), Qt::AlignRight | Qt::AlignVCenter, "Montant");
    yr += 30;
    const qreal h = m_hLigneCalcul;
    const int taille = h >= 28 ? 16 : h >= 22 ? 14 : 12;
    for (const LigneDevis &l : m_d.lignes) {
        p.setPen(QPen(QColor("#C4ECE2"), 1));
        p.setBrush(QColor(l.couleurCode));
        p.drawEllipse(QRectF(xr + 10, yr + h / 2 - 6, 12, 12));
        p.setBrush(Qt::NoBrush);
        p.setPen(TEXTE);
        p.setFont(police(taille));
        Langue::drawText(p, QRectF(xr + 28, yr, cArticle - 32, h), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(p, QString("%1 · %2").arg(l.produit, l.couleurNom), cArticle - 32));
        Langue::drawText(p, QRectF(xr + cArticle, yr, cPrix - 6, h), Qt::AlignRight | Qt::AlignVCenter, dt(l.prixPaquet()));
        p.setPen(TEAL);
        p.setFont(police(taille, true));
        Langue::drawText(p, QRectF(xr + cArticle + cPrix, yr, cPaquets, h), Qt::AlignCenter, QString("× %1").arg(l.paquets));
        p.setPen(TEXTE);
        Langue::drawText(p, QRectF(xr + lr - cMontant, yr, cMontant - 10, h), Qt::AlignRight | Qt::AlignVCenter, dt(l.montant()));
        yr += h;
        p.setPen(QPen(QColor("#E4EFEA"), 1));
        p.drawLine(QPointF(xr, yr), QPointF(xr + lr, yr));
    }
    yr += 10;
    auto ligne = [&](const QString &etiquette, const QString &valeur, const QColor &couleur) {
        p.setPen(GRIS);
        p.setFont(police(18));
        Langue::drawText(p, QRectF(xr + 10, yr, 360, 34), Qt::AlignLeft | Qt::AlignVCenter, etiquette);
        p.setPen(couleur);
        p.setFont(police(19, true));
        Langue::drawText(p, QRectF(xr + 370, yr, lr - 380, 34), Qt::AlignRight | Qt::AlignVCenter, valeur);
        yr += 36;
    };
    ligne(QString("Total avant remise · %1 paquet(s)").arg(m_d.totalPaquets()), dt(m_d.sousTotal()), TEXTE);
    if (m_d.montantRemise() > 0) ligne(remiseTexte(m_d), "− " + dt(m_d.montantRemise()), QColor("#13878A"));
    QPainterPath total;
    total.addRoundedRect(QRectF(xr, yr, lr, 74), 14, 14);
    p.fillPath(total, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(21, true));
    Langue::drawText(p, QRectF(xr + 22, yr, 260, 74), Qt::AlignLeft | Qt::AlignVCenter, "Total après remise");
    p.setFont(police(32, true));
    Langue::drawText(p, QRectF(xr + 240, yr, lr - 262, 74), Qt::AlignRight | Qt::AlignVCenter, dt(m_d.total()));
    yr += 84;
    p.setPen(GRIS);
    p.setFont(police(16));
    if (m_d.dateLivraison.isValid())
        Langue::drawText(p, QRectF(xr, yr, lr, 26), Qt::AlignRight | Qt::AlignVCenter,
                   "Livraison souhaitée : " + m_d.dateLivraison.toString("dd/MM/yyyy"));

    // ---- à gauche : cachet (date et heure du devis) ; dessous : QR code pour répondre ----
    const qreal lg = xr - 30 - marge;                  // ~470
    DevisUi::dessinerCachet(p, QPointF(marge + 125, y + 125), 115, "DEVIS", m_d.date);
    p.setPen(GRIS);
    p.setFont(police(14));
    Langue::drawText(p, QRectF(marge, y + 246, 250, 22), Qt::AlignCenter, "Cachet de Dar el san3aa");
    const qreal xq = marge + 262, lq = lg - 262;
    if (!m_lien.isEmpty()) {
        const qreal cote = qMin<qreal>(196, lq);
        QrCode::dessiner(p, QRectF(xq + (lq - cote) / 2, y + 8, cote, cote), m_lien.toUtf8());
        p.setPen(TEXTE);
        p.setFont(police(15, true));
        Langue::drawText(p, QRectF(xq, y + cote + 12, lq, 24), Qt::AlignCenter, "Scannez pour confirmer");
        p.setPen(GRIS);
        p.setFont(police(13));
        Langue::drawText(p, QRectF(xq, y + cote + 36, lq, 40), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
                   "ou répondez à l'e-mail / appelez-nous");
    } else {
        const QRectF cadre(xq, y + 10, lq, 230);
        p.setPen(QPen(BORD, 2, Qt::DashLine));
        p.drawRoundedRect(cadre, 14, 14);
        p.setPen(TEXTE);
        p.setFont(police(16, true));
        Langue::drawText(p, cadre.adjusted(14, 18, -14, -14), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
                   "Pour confirmer ce devis :");
        p.setPen(GRIS);
        p.setFont(police(15));
        Langue::drawText(p, cadre.adjusted(14, 56, -14, -14), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
                   "répondez à l'e-mail du devis ou appelez-nous : la commande est lancée dès votre accord.");
    }
    if (!m_d.note.trimmed().isEmpty()) {
        p.setPen(TEXTE);
        p.setFont(police(15));
        Langue::drawText(p, QRectF(marge, y + m_hBloc - 40, LARGEUR - 2 * marge, 40), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                   couper(p, "Note : " + m_d.note.simplified(), (LARGEUR - 2 * marge) * 1.9));
    }
    return y + m_hBloc;
}

// =============================================================================
//  FACTURE A4 : commande livrée, lignes du devis (couleurs) si la commande vient d'un devis,
//  signature du client (lien de suivi ou tablette) et cachet
// =============================================================================
FactureImprimable::FactureImprimable(const QString &idCommande)
{
    Commande c;
    if (!c.chercher(idCommande)) return;
    m_valide = true;
    m_idCommande = idCommande;
    m_numero = DevisUi::numeroFacture(idCommande);
    m_numLivraison = c.getNumLivraison();
    m_client = c.getClient();
    m_adresse = c.getAdresse();
    m_paiement = c.getPaiement();
    m_livreur = c.getLivreur();
    m_statut = c.getStatut();
    m_dateCommande = c.getDate();
    m_date = c.getStatut() == "Livrée" && c.getDateLivraison().isValid() ? c.getDateLivraison() : QDate::currentDate();
    const ClientDevis cl = Devis::infosClient(c.getIdClient());
    m_email = cl.email;
    m_tel = cl.tel;
    m_remisePct = c.getRemise();
    m_mfClient = matriculeFiscalClient(c.getIdClient());
    m_mode = modePaiementCommande(idCommande);
    m_signature = QImage(Commande::cheminSignature(idCommande));
    // heure du cachet : celle de la signature de réception (sinon maintenant)
    const QFileInfo infoSignature(Commande::cheminSignature(idCommande));
    m_quand = infoSignature.exists() ? infoSignature.lastModified() : QDateTime(m_date, QTime::currentTime());

    // lignes du devis (une par couleur) si elles correspondent encore à la commande
    m_devis = Devis::devisDeCommande(idCommande);
    bool depuisDevis = false;
    if (!m_devis.isEmpty()) {
        Devis d;
        if (d.charger(m_devis)) {
            QMap<int, int> parDevis, parCommande;
            for (const LigneDevis &l : d.lignes) parDevis[l.idProduit] += l.paquets;
            for (const LigneCommande &l : c.getLignes()) parCommande[l.idProduit] += l.quantite;
            if (parDevis == parCommande) {
                m_lignes = d.lignes;
                depuisDevis = true;
            }
        }
    }
    if (!depuisDevis) {
        for (const LigneCommande &lc : c.getLignes()) {
            Produit p;
            p.charger(lc.idProduit);
            LigneDevis l;
            l.idProduit = lc.idProduit;
            l.produit = lc.nom;
            l.couleurNom = p.couleur();
            l.couleurCode = p.codeAffiche();
            l.paquets = lc.quantite;
            l.composition = lc.composition;
            l.prixPiece = lc.pieces() > 0 ? lc.prix / lc.pieces() : 0;
            l.categorie = p.categorie();
            l.matiere = p.matiere();
            m_lignes << l;
        }
    }
    for (const LigneDevis &l : m_lignes) m_brut += l.montant();
    m_brut = qRound64(m_brut * 1000.0) / 1000.0;
    m_total = qRound64(m_brut * (100.0 - m_remisePct) * 10.0) / 1000.0;
}

void FactureImprimable::dessinerPage(QPainter &p, int) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);
    const qreal marge = 60, largeur = LARGEUR - 2 * marge;

    QStringList refs = {"Commande " + m_idCommande};
    if (!m_devis.isEmpty()) refs << "Devis " + m_devis;
    refs << "Livraison " + m_numLivraison;
    enTete(p, "Facture", "Dar el san3aa  ·  Atelier de confection — vente en paquets XS → XXL",
           QString("N° %1   ·   le %2   ·   %3").arg(m_numero, m_date.toString("dd/MM/yyyy"), refs.join("  ·  ")));

    qreal y = 256;
    const qreal lc = (largeur - 30) / 2;
    cadreTexte(p, QRectF(marge, y, lc, 176), "Émetteur",
               {Entreprise::RAISON_SOCIALE, Entreprise::ADRESSE,
                "MF : " + Entreprise::MATRICULE + "  ·  RNE : " + Entreprise::RNE}, true);
    QStringList ligne3;
    if (!m_tel.isEmpty()) ligne3 << "Tél. " + m_tel;
    if (!m_adresse.isEmpty()) ligne3 << m_adresse;
    cadreTexte(p, QRectF(marge + lc + 30, y, lc, 176), "Client",
               {m_client, ligne3.isEmpty() ? QString("—") : ligne3.join("  ·  "),
                m_mfClient.isEmpty() ? QString("MF : — (client particulier)") : "MF : " + m_mfClient},
               true);
    y += 176 + 26;

    p.setPen(GRIS);
    p.setFont(police(17));
    Langue::drawText(p, QRectF(marge, y, largeur, 28), Qt::AlignLeft | Qt::AlignVCenter,
               QString("Commande du %1  ·  livrée le %2%3")
                   .arg(m_dateCommande.toString("dd/MM/yyyy"), m_date.toString("dd/MM/yyyy"),
                        m_livreur.isEmpty() ? QString() : "  ·  livreur : " + m_livreur));
    y += 42;

    // tableau
    const qreal lArticle = 350, lCompo = 230, lPrix = 125, lPaquet = 140, lPaquets = 90;   // montant : le reste (~185)
    const qreal xCompo = marge + lArticle, xPrix = xCompo + lCompo, xPaquet = xPrix + lPrix, xPaquets = xPaquet + lPaquet,
                xMontant = xPaquets + lPaquets, lMontant = marge + largeur - xMontant;
    const qreal hl = 44;
    QPainterPath entete;
    entete.addRoundedRect(QRectF(marge, y, largeur, hl), 10, 10);
    p.fillPath(entete, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(16, true));
    Langue::drawText(p, QRectF(marge + 18, y, lArticle - 18, hl), Qt::AlignLeft | Qt::AlignVCenter, "Article");
    Langue::drawText(p, QRectF(xCompo, y, lCompo, hl), Qt::AlignLeft | Qt::AlignVCenter, "Pièces par paquet");
    Langue::drawText(p, QRectF(xPrix, y, lPrix - 10, hl), Qt::AlignRight | Qt::AlignVCenter, "Prix pièce");
    Langue::drawText(p, QRectF(xPaquet, y, lPaquet - 10, hl), Qt::AlignRight | Qt::AlignVCenter, "Prix paquet");
    Langue::drawText(p, QRectF(xPaquets, y, lPaquets, hl), Qt::AlignCenter, "Paquets");
    Langue::drawText(p, QRectF(xMontant, y, lMontant - 16, hl), Qt::AlignRight | Qt::AlignVCenter, "Montant");
    y += hl;
    const qreal disponible = 1754 - 92 - 420 - y;     // place pour les lignes (bas : totaux, signature)
    const qreal hr = m_lignes.isEmpty() ? 74 : qBound<qreal>(40, disponible / m_lignes.size(), 74);
    for (int i = 0; i < m_lignes.size(); ++i) {
        const LigneDevis &l = m_lignes[i];
        if (y + hr > 1754 - 92 - 420) break;          // (très longue commande : le reste ne tient pas)
        if (i % 2) p.fillRect(QRectF(marge, y, largeur, hr), FOND);
        // vignette
        const QImage photo = DevisUi::photoCouleur(l.idProduit, l.couleurCode);
        const QRectF vig(marge + 12, y + 6, (hr - 12) * 0.85, hr - 12);
        if (!photo.isNull()) {
            p.save();
            QPainterPath f;
            f.addRoundedRect(vig, 8, 8);
            p.setClipPath(f);
            p.fillRect(vig, QColor("#E4EFEA"));
            const QSizeF t = QSizeF(photo.size()).scaled(vig.size(), Qt::KeepAspectRatio);
            p.drawImage(QRectF(vig.center().x() - t.width() / 2, vig.center().y() - t.height() / 2, t.width(), t.height()),
                        photo, QRectF(photo.rect()));
            p.restore();
        }
        const qreal xt = vig.right() + 14, lt = lArticle - (xt - marge) - 8;
        p.setPen(TEXTE);
        p.setFont(police(18, true));
        Langue::drawText(p, QRectF(xt, y + 4, lt, hr / 2), Qt::AlignLeft | Qt::AlignBottom, couper(p, l.produit, lt));
        p.setPen(QPen(QColor("#C4ECE2"), 1));
        p.setBrush(QColor(l.couleurCode));
        p.drawEllipse(QRectF(xt, y + hr / 2 + 6, 14, 14));
        p.setBrush(Qt::NoBrush);
        p.setPen(GRIS);
        p.setFont(police(15));
        Langue::drawText(p, QRectF(xt + 20, y + hr / 2 + 2, lt - 20, 22), Qt::AlignLeft | Qt::AlignVCenter, couper(p, l.couleurNom, lt - 20));
        p.setPen(TEXTE);
        p.setFont(police(15));
        Langue::drawText(p, QRectF(xCompo, y, lCompo - 8, hr), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                   QString("%1 : %2").arg(l.piecesParPaquet()).arg(compoLisible(l.composition, " · ")));
        p.setFont(police(17));
        Langue::drawText(p, QRectF(xPrix, y, lPrix - 10, hr), Qt::AlignRight | Qt::AlignVCenter, dt(l.prixPiece));
        Langue::drawText(p, QRectF(xPaquet, y, lPaquet - 10, hr), Qt::AlignRight | Qt::AlignVCenter, dt(l.prixPaquet()));
        p.setPen(TEAL);
        p.setFont(police(19, true));
        Langue::drawText(p, QRectF(xPaquets, y, lPaquets, hr), Qt::AlignCenter, QString::number(l.paquets));
        p.setPen(TEXTE);
        p.setFont(police(17, true));
        Langue::drawText(p, QRectF(xMontant, y, lMontant - 16, hr), Qt::AlignRight | Qt::AlignVCenter, dt(l.montant()));
        y += hr;
    }
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(marge, y), QPointF(marge + largeur, y));
    y += 30;

    // bas de page : cachet, signature du client, totaux
    const qreal lr = 450, xr = LARGEUR - marge - lr;
    qreal yr = y;
    auto ligne = [&](const QString &etiquette, const QString &valeur, const QColor &couleur) {
        p.setPen(GRIS);
        p.setFont(police(19));
        Langue::drawText(p, QRectF(xr, yr, 250, 34), Qt::AlignLeft | Qt::AlignVCenter, etiquette);
        p.setPen(couleur);
        p.setFont(police(20, true));
        Langue::drawText(p, QRectF(xr + 200, yr, lr - 200, 34), Qt::AlignRight | Qt::AlignVCenter, valeur);
        yr += 38;
    };
    ligne("Total avant remise", dt(m_brut), TEXTE);
    if (m_remisePct > 0)
        ligne(QString("Remise %1 %").arg(QLocale(QLocale::French).toString(m_remisePct, 'f', m_remisePct == std::floor(m_remisePct) ? 0 : 2)),
              "− " + dt(m_brut - m_total), QColor("#13878A"));
    const double ttc = ttcDepuisHt(m_total);
    ligne("Total HT", dt(m_total), TEXTE);
    ligne(QString("TVA %1 %").arg(qRound(Produit::TAUX_TVA * 100)), dt(m_total * Produit::TAUX_TVA), TEXTE);
    ligne("Timbre fiscal", dt(m_total > 0 ? Produit::TIMBRE_FISCAL : 0.0), TEXTE);
    yr += 6;
    QPainterPath total;
    total.addRoundedRect(QRectF(xr, yr, lr, 74), 14, 14);
    p.fillPath(total, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(19, true));
    Langue::drawText(p, QRectF(xr + 20, yr, 200, 74), Qt::AlignLeft | Qt::AlignVCenter, "Net à payer TTC");
    p.setFont(police(30, true));
    Langue::drawText(p, QRectF(xr + 190, yr, lr - 210, 74), Qt::AlignRight | Qt::AlignVCenter, dt(ttc));
    yr += 86;
    {
        const bool paye = m_paiement == "Payé";
        p.setFont(police(17, true));
        const QString t = "Paiement : " + m_paiement + (m_mode.isEmpty() ? QString() : " · " + m_mode.section(" · ", 0, 0));
        const qreal lb = p.fontMetrics().horizontalAdvance(t) + 30;
        const QRectF badge(xr + lr - lb, yr, lb, 34);
        QPainterPath pb;
        pb.addRoundedRect(badge, 17, 17);
        p.fillPath(pb, paye ? QColor("#E2EEE4") : QColor("#F6EACB"));
        p.setPen(paye ? QColor("#13878A") : QColor("#C2861E"));
        Langue::drawText(p, badge, Qt::AlignCenter, t);
    }

    // cachet
    DevisUi::dessinerCachet(p, QPointF(marge + 130, y + 140), 118, "FACTURE", m_quand);
    // signature du client
    const QRectF cadreSig(marge + 290, y, xr - 30 - (marge + 290), 260);
    p.setPen(QPen(BORD, 2, Qt::DashLine));
    p.drawRoundedRect(cadreSig, 14, 14);
    p.setPen(GRIS);
    p.setFont(police(16, true));
    Langue::drawText(p, QRectF(cadreSig.left() + 16, cadreSig.top() + 10, cadreSig.width() - 32, 26), Qt::AlignLeft | Qt::AlignVCenter,
               "Reçu et signé par le client");
    if (!m_signature.isNull()) {
        const QRectF zone = cadreSig.adjusted(16, 42, -16, -44);
        const QSizeF t = QSizeF(m_signature.size()).scaled(zone.size(), Qt::KeepAspectRatio);
        p.drawImage(QRectF(zone.center().x() - t.width() / 2, zone.center().y() - t.height() / 2, t.width(), t.height()),
                    m_signature, QRectF(m_signature.rect()));
        p.setPen(GRIS);
        p.setFont(police(14));
        Langue::drawText(p, QRectF(cadreSig.left() + 16, cadreSig.bottom() - 36, cadreSig.width() - 32, 26), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(p, m_client + " · " + m_date.toString("dd/MM/yyyy"), cadreSig.width() - 32));
    } else {
        p.setPen(QColor("#C4ECE2"));
        p.setFont(police(16));
        Langue::drawText(p, cadreSig.adjusted(16, 40, -16, -16), Qt::AlignCenter | Qt::TextWordWrap,
                   m_statut == "Livrée" ? QString("Livrée sans signature enregistrée") : QString("Signature à la réception"));
    }

    // somme en toutes lettres (factures tunisiennes) + règlement
    p.setPen(TEXTE);
    p.setFont(police(17, true));
    Langue::drawText(p, QRectF(marge, qMax(yr + 50, y + 280), largeur, 30), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, "Arrêtée la présente facture à la somme de : " + montantEnLettres(ttc) + " TTC.", largeur));
    p.setPen(GRIS);
    p.setFont(police(15));
    Langue::drawText(p, QRectF(marge, qMax(yr + 50, y + 280) + 32, largeur, 28), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, "Règlement : espèces, chèque, virement ou traite · montants en dinars tunisiens (DT) · " + Entreprise::RIB, largeur));
    piedDePage(p, couper(p, QString("Facture %1 · %2").arg(m_numero, Entreprise::mentionsLegales()), largeur - 200), 0, 1);
    p.restore();
}

#endif // AVEC_COMMANDE
// #############################################################################
//  2. FENÊTRES (méthodes de MainWindow)
// #############################################################################
namespace fichier_produit_produitinterface_cpp {

// Fenêtre au style des pages Produits (bandeau, cartes, barre du bas), palette claire
QFrame *preparerDialogue(QDialog &f, const QString &titre, int l, int h, QWidget *parent)
{
    f.setWindowTitle(titre);
    Q_UNUSED(parent);
    tailleFenetre(&f, l, h);                     // d'après l'écran, pas d'après la fenêtre parente
    Dialogue::paletteClaire(&f);
    auto *page = new QFrame;
    page->setObjectName("pageForm");
    page->setStyleSheet(STYLE_FORMULAIRE);
    auto *cadre = new QVBoxLayout(&f);
    cadre->setContentsMargins(0, 0, 0, 0);
    cadre->addWidget(page);
    return page;
}

QPixmap rond(const QString &code, int d = 14)
{
    const qreal r = qApp->devicePixelRatio();
    QPixmap pm(qRound(d * r), qRound(d * r));
    pm.setDevicePixelRatio(r);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#C4ECE2"), 1));
    p.setBrush(QColor(code));
    p.drawEllipse(QRectF(0.5, 0.5, d - 1, d - 1));
    return pm;
}

QPixmap vignetteArrondie(const QImage &img, int l, int h)
{
    const qreal r = qApp->devicePixelRatio();
    QPixmap pm(qRound(l * r), qRound(h * r));
    pm.setDevicePixelRatio(r);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath f;
    f.addRoundedRect(QRectF(0, 0, l, h), 10, 10);
    p.setClipPath(f);
    p.fillRect(QRectF(0, 0, l, h), ProduitInterface::FOND_PHOTO);
    if (!img.isNull()) {
        const QSizeF t = QSizeF(img.size()).scaled(QSizeF(l, h), Qt::KeepAspectRatio);
        p.drawImage(QRectF((l - t.width()) / 2, (h - t.height()) / 2, t.width(), t.height()), img, QRectF(img.rect()));
    }
    return pm;
}

QString styleBadge(const QString &statut)
{
    static const QHash<QString, QPair<QString, QString>> c = {
        {"Brouillon", {"#EEF3F3", "#50777B"}}, {"Envoyé", {"#E6F1FB", "#2B7FB0"}}, {"Expiré", {"#FFEBDD", "#D9640F"}},
        {"Confirmé", {"#E4F5EA", "#1E8E5A"}},  {"Refusé", {"#FDE8E6", "#C0392B"}}};
    const auto s = c.value(statut, {"#EEF3F3", "#50777B"});
    return QString("background:%1;color:%2;border-radius:11px;padding:3px 10px;font-size:11px;font-weight:bold;").arg(s.first, s.second);
}

const char *const STYLE_TABLE_DEVIS = R"(
QTableWidget { background:white; border:1px solid #EAE2D5; border-radius:16px; gridline-color:transparent;
               color:#16363A; font-size:13px; }
QTableWidget::item { border-bottom:1px solid #EAE2D5; padding:4px; }
QTableWidget::item:hover { background:#FAF6EF; }
QHeaderView::section { background:#F3EDE3; color:#13878A; font-weight:bold; font-size:12px; border:none; padding:8px; }
QToolButton { background:transparent; border:none; border-radius:8px; padding:4px; }
QToolButton:hover { background:#F3EDE3; }
QLabel#chiffre { background:white; border:1px solid #EAE2D5; border-radius:14px; padding:10px 16px; color:#16363A; font-size:13px; }
)";

} // namespace

namespace DevisUi {
QFrame *fenetreDocument(QDialog &f, const QString &titre, int largeur, int hauteur, QWidget *parent)
{
    return preparerDialogue(f, titre, largeur, hauteur, parent);
}
} // namespace DevisUi

#ifdef AVEC_COMMANDE

// -----------------------------------------------------------------------------
//  LISTE DES DEVIS (page Produits, bouton « Devis »)
// -----------------------------------------------------------------------------
void MainWindow::ouvrirListeDevis()
{
    if (m_pageForm) fermerFormulaire();
    Devis::preparerBase();
    QFrame *page = ouvrirPage(true);
    page->setStyleSheet(QString(STYLE_FORMULAIRE) + STYLE_TABLE_DEVIS);
    QPointer<QFrame> garde(page);

    auto *btnNouveau = creerBouton("+  Nouveau devis", "enregistrerBas");
    auto *btnRetour = creerBouton("←  Retour au catalogue", "annulerBas");
    auto *filtre = new QComboBox;
    filtre->addItems({"Tous les devis", "En attente de réponse", "Confirmés", "Refusés", "Brouillons"});
    filtre->setMinimumWidth(220);

    auto *chiffres = new QHBoxLayout;
    chiffres->setSpacing(12);
    QLabel *cAttente = new QLabel, *cConfirmes = new QLabel, *cRefuses = new QLabel, *cMontant = new QLabel;
    for (QLabel *l : {cAttente, cConfirmes, cRefuses, cMontant}) {
        l->setObjectName("chiffre");
        l->setTextFormat(Qt::RichText);
        chiffres->addWidget(l, 1);
    }

    auto *table = new QTableWidget(0, 8);
    table->setHorizontalHeaderLabels({"Devis", "Client", "Date", "Articles", "Total", "Statut", "Commande", "Actions"});
    table->verticalHeader()->setVisible(false);
    table->verticalHeader()->setDefaultSectionSize(54);
    table->setShowGrid(false);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setFocusPolicy(Qt::NoFocus);
    table->setMouseTracking(true);
    QHeaderView *h = table->horizontalHeader();
    h->setSectionResizeMode(QHeaderView::Interactive);
    h->setSectionResizeMode(3, QHeaderView::Stretch);
    const int largeurs[] = {90, 170, 120, 0, 120, 110, 100, 150};
    for (int c = 0; c < 8; ++c)
        if (largeurs[c]) table->setColumnWidth(c, largeurs[c]);
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    auto *aide = new QLabel("Le client reçoit le devis par e-mail avec « Confirmer » / « Refuser ». S'il répond par "
                            "téléphone ou par e-mail, utilisez le menu ⋯ de la ligne. Un devis confirmé devient une commande.");
    aide->setObjectName("texte");
    aide->setWordWrap(true);

    auto *haut = new QHBoxLayout;
    haut->addWidget(filtre);
    haut->addWidget(aide, 1);

    auto *contenu = new QWidget;
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(28, 20, 24, 20);
    pile->setSpacing(14);
    pile->addLayout(chiffres);
    pile->addLayout(haut);
    pile->addWidget(table, 1);

    auto *valeurBas = new QLabel;
    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(creerEntete("Devis", "Devis envoyés aux clients : réponse, confirmation, commande créée.",
                                     QString()));
    principal->addWidget(contenu, 1);
    principal->addWidget(creerBarreBas("MONTANT CONFIRMÉ", valeurBas, {btnRetour, btnNouveau}));

    auto rafraichir = std::make_shared<std::function<void()>>();
    *rafraichir = [=]() {
        if (!garde) return;
        const QList<Devis> tous = Devis::lister();
        int attente = 0, confirmes = 0, refuses = 0;
        double montant = 0, montantAttente = 0;
        for (const Devis &d : tous) {
            if (d.statut == "Envoyé" && !d.expire()) { ++attente; montantAttente += d.total(); }
            if (d.statut == "Confirmé") { ++confirmes; montant += d.total(); }
            if (d.statut == "Refusé") ++refuses;
        }
        cAttente->setText(QString("<span style='color:#13878A;font-size:20px;font-weight:bold;'>%1</span><br>en attente de réponse · %2 DT")
                              .arg(attente).arg(dt3(montantAttente)));
        cConfirmes->setText(QString("<span style='color:#13878A;font-size:20px;font-weight:bold;'>%1</span><br>confirmé(s) → commandes").arg(confirmes));
        cRefuses->setText(QString("<span style='color:#B4432F;font-size:20px;font-weight:bold;'>%1</span><br>refusé(s)").arg(refuses));
        const int envoyes = attente + confirmes + refuses;
        cMontant->setText(QString("<span style='color:#13878A;font-size:20px;font-weight:bold;'>%1 %</span><br>taux de confirmation")
                              .arg(envoyes ? qRound(100.0 * confirmes / envoyes) : 0));
        valeurBas->setText(dt3(montant) + " DT");

        table->clearSpans();
        table->setRowCount(0);
        for (const Devis &d : tous) {
            const QString s = d.statutAffiche();
            const int f = filtre->currentIndex();
            if ((f == 1 && s != "Envoyé") || (f == 2 && s != "Confirmé") || (f == 3 && s != "Refusé")
                || (f == 4 && s != "Brouillon"))
                continue;
            const int r = table->rowCount();
            table->insertRow(r);
            auto *num = new QTableWidgetItem(d.numero);
            QFont fb = num->font();
            fb.setBold(true);
            num->setFont(fb);
            num->setForeground(QColor("#13878A"));
            table->setItem(r, 0, num);
            table->setItem(r, 1, new QTableWidgetItem(d.client));
            table->setItem(r, 2, new QTableWidgetItem(d.date.toString("dd/MM/yyyy HH:mm")));
            auto *art = new QTableWidgetItem(QString("%1 paquet(s) · %2").arg(d.totalPaquets()).arg(d.resumeArticles()));
            art->setToolTip(d.resumeArticles());
            table->setItem(r, 3, art);
            auto *tot = new QTableWidgetItem(dt3(d.total()) + " DT");
            tot->setFont(fb);
            table->setItem(r, 4, tot);
            auto *badge = new QLabel(s);
            badge->setStyleSheet(styleBadge(s));
            if (s == "Confirmé" || s == "Refusé")
                badge->setToolTip(QString("%1 %2%3").arg(s, d.canal.isEmpty() ? QString() : "par " + d.canal.toLower(),
                                                         d.dateReponse.isValid() ? " le " + d.dateReponse.toString("dd/MM/yyyy HH:mm") : QString()));
            auto *cb = new QWidget;
            auto *lb = new QHBoxLayout(cb);
            lb->setContentsMargins(6, 0, 6, 0);
            lb->addWidget(badge);
            lb->addStretch();
            table->setCellWidget(r, 5, cb);
            table->setItem(r, 6, new QTableWidgetItem(d.idCommande.isEmpty() ? QString("—") : d.idCommande));

            // actions : ouvrir, imprimer / envoyer, menu ⋯
            auto *actions = new QWidget;
            auto *la = new QHBoxLayout(actions);
            la->setContentsMargins(4, 0, 4, 0);
            la->setSpacing(2);
            const QString numero = d.numero;
            const bool modifiable = d.statut == "Brouillon" || d.statut == "Envoyé";
            auto *voir = new QToolButton;
            voir->setIcon(QIcon(modifiable ? ":/icons/c_edit.png" : ":/icons/c_eye.png"));
            voir->setToolTip(modifiable ? "Ouvrir / modifier le devis" : "Voir le devis");
            auto *imp = new QToolButton;
            imp->setIcon(QIcon(":/icons/e_printer_teal.png"));
            imp->setToolTip("Imprimer / envoyer par e-mail");
            auto *plus = new QToolButton;
            plus->setText("⋯");
            plus->setStyleSheet("font-size:18px;font-weight:bold;color:#13878A;");
            plus->setToolTip("Réponse du client, commande, supprimer");
            for (QToolButton *b : {voir, imp, plus}) {
                b->setCursor(Qt::PointingHandCursor);
                b->setIconSize(QSize(17, 17));
                la->addWidget(b);
            }
            la->addStretch();
            table->setCellWidget(r, 7, actions);
            connect(voir, &QToolButton::clicked, page, [this, numero, modifiable, rafraichir] {
                if (modifiable) editerDevis(numero);
                else imprimerDevis(numero);
                (*rafraichir)();
            });
            connect(imp, &QToolButton::clicked, page, [this, numero, rafraichir] {
                imprimerDevis(numero);
                (*rafraichir)();
            });
            connect(plus, &QToolButton::clicked, page, [this, plus, d, rafraichir] {
                QMenu menu(plus);
                Dialogue::paletteClaire(&menu);
                const bool attend = d.statut == "Envoyé" || d.statut == "Brouillon";
                QAction *ok = menu.addAction(DevisUi::iconeQt("ok", "#13878A"), "Confirmé par le client (téléphone / e-mail)");
                QAction *non = menu.addAction(DevisUi::iconeQt("non", "#B4432F"), "Refusé par le client");
                ok->setEnabled(attend);
                non->setEnabled(attend);
                menu.addSeparator();
                QAction *renvoyer = menu.addAction(DevisUi::iconeQt("mail", "#13878A"), "Envoyer à nouveau par e-mail");
                renvoyer->setEnabled(attend && mailValide(d.email));
                QAction *cmd = menu.addAction(d.idCommande.isEmpty() ? QString("Voir la commande")
                                                                     : "Voir la commande " + d.idCommande);
                cmd->setEnabled(!d.idCommande.isEmpty());
                menu.addSeparator();
                QAction *suppr = menu.addAction("Supprimer le devis");
                suppr->setEnabled(d.statut != "Confirmé");
                QAction *choix = menu.exec(plus->mapToGlobal(QPoint(0, plus->height())));
                if (!choix) return;
                if (choix == ok) repondreDevis(d.numero, true);
                else if (choix == non) repondreDevis(d.numero, false);
                else if (choix == renvoyer) envoyerDevis(d.numero);
                else if (choix == cmd) {
                    NotificationApp n;
                    n.module = "commandes";
                    n.cible = d.idCommande;
                    fermerFormulaire();
                    ouvrirNotification(n);
                    return;
                } else if (choix == suppr) {
                    if (!Dialogue::confirmer(this, "Supprimer le devis",
                                              QString("Supprimer le devis <b>%1</b> de <b>%2</b> ?").arg(d.numero, d.client.toHtmlEscaped()),
                                              "Supprimer", true))
                        return;
                    QString err;
                    if (!Devis::supprimer(d.numero, &err)) Dialogue::message(this, "Devis", err, "alerte");
                }
                (*rafraichir)();
            });
        }
        if (table->rowCount() == 0) {
            table->insertRow(0);
            auto *vide = new QTableWidgetItem(tous.isEmpty() ? QString("Aucun devis pour le moment : « + Nouveau devis » pour commencer.")
                                                            : QString("Aucun devis dans ce filtre."));
            vide->setForeground(QColor("#5AA29B"));
            table->setItem(0, 0, vide);
            table->setSpan(0, 0, 1, 8);
        }
    };
    m_rafraichirDevis = [garde, rafraichir] { if (garde) (*rafraichir)(); };
    connect(filtre, &QComboBox::currentIndexChanged, page, [rafraichir] { (*rafraichir)(); });
    connect(btnRetour, &QPushButton::clicked, this, [this] {
        m_rafraichirDevis = nullptr;
        fermerFormulaire();
    });
    connect(btnNouveau, &QPushButton::clicked, page, [this, rafraichir] {
        editerDevis();
        (*rafraichir)();
    });
    styleFusion(page);
    (*rafraichir)();
}

// -----------------------------------------------------------------------------
//  FENÊTRE DU DEVIS : client (coordonnées remplies seules), articles, remise -> total
// -----------------------------------------------------------------------------
void MainWindow::editerDevis(const QString &numero, int idProduit, const QString &couleurCode)
{
    Devis::preparerBase();
    auto devis = std::make_shared<Devis>();
    const bool existant = !numero.isEmpty() && devis->charger(numero);
    if (existant && devis->statut != "Brouillon" && devis->statut != "Envoyé") {
        imprimerDevis(numero);                       // confirmé / refusé : lecture seule
        return;
    }
    if (!existant) {
        devis->date = QDateTime::currentDateTime();
        devis->dateLivraison = QDate::currentDate().addDays(7);
    }
    const QList<Produit> produits = Produit::lister();
    QHash<int, Produit> parId;
    for (const Produit &p : produits) parId.insert(p.id(), p);
    const QList<ClientDevis> clients = Devis::clients();

    QDialog fenetre(this);
    QFrame *page = preparerDialogue(fenetre, existant ? "Devis " + devis->numero : "Nouveau devis", 1240, 860, this);
    const QString numeroAffiche = existant ? devis->numero : Devis::prochainNumero();

    // ---------- Carte Client ----------
    auto *client = new QComboBox;
    client->addItem("Choisir un client…", QString());
    for (const ClientDevis &c : clients) client->addItem(c.nom, c.id);
    client->setMinimumWidth(240);
    auto *email = new QLineEdit;
    email->setPlaceholderText("adresse@exemple.tn");
    auto *tel = new QLineEdit;
    tel->setPlaceholderText("Téléphone");
    auto *adresse = new QLineEdit;
    adresse->setPlaceholderText("Adresse de livraison");
    auto *infoClient = new QLabel;
    infoClient->setObjectName("infoCarte");
    auto *carteClient = creerCarte("Client", infoClient);
    auto *grilleClient = new QGridLayout;
    grilleClient->setHorizontalSpacing(14);
    grilleClient->addWidget(creerChamp("Client", client), 0, 0);
    grilleClient->addWidget(creerChamp("E-mail", email), 0, 1);
    grilleClient->addWidget(creerChamp("Téléphone", tel), 0, 2);
    grilleClient->addWidget(creerChamp("Adresse de livraison", adresse), 0, 3);
    grilleClient->setColumnStretch(0, 3);
    grilleClient->setColumnStretch(1, 3);
    grilleClient->setColumnStretch(2, 2);
    grilleClient->setColumnStretch(3, 3);
    corpsCarte(carteClient)->addLayout(grilleClient);

    // ---------- Carte Articles ----------
    auto *btnAjouter = new QPushButton("+  Ajouter un article");
    btnAjouter->setObjectName("secondaire");
    btnAjouter->setCursor(Qt::PointingHandCursor);
    auto *carteArticles = creerCarte("Articles du devis", btnAjouter);
    auto *aideArticles = new QLabel("Produit, couleur et nombre de paquets voulus. Chaque couleur garde son prix d'une pièce "
                                    "et la composition de son paquet.");
    aideArticles->setObjectName("texte");
    aideArticles->setWordWrap(true);
    corpsCarte(carteArticles)->addWidget(aideArticles);
    auto *zoneLignes = new QVBoxLayout;
    zoneLignes->setSpacing(10);
    corpsCarte(carteArticles)->addLayout(zoneLignes);

    // ---------- Carte Remise et livraison ----------
    auto *remise = new QDoubleSpinBox;
    remise->setDecimals(3);
    remise->setRange(0, 999999);
    remise->setMinimumWidth(140);
    auto *typeRemise = new QComboBox;
    typeRemise->addItems({"%", "DT"});
    typeRemise->setFixedWidth(90);
    auto *dateLivraison = new QDateEdit;
    dateLivraison->setCalendarPopup(true);
    dateLivraison->setDisplayFormat("dd/MM/yyyy");
    dateLivraison->setMinimumDate(QDate::currentDate());
    auto *validite = new QSpinBox;
    validite->setRange(1, 90);
    validite->setSuffix(" jours");
    validite->setValue(Devis::JOURS_VALIDITE);
    auto *note = new QTextEdit;
    note->setPlaceholderText("Note pour le client (facultatif)");
    note->setFixedHeight(70);
    auto *carteRemise = creerCarte("Remise, livraison et total");
    auto *grilleRemise = new QGridLayout;
    grilleRemise->setHorizontalSpacing(14);
    auto *ligneRemise = new QWidget;
    auto *lr = new QHBoxLayout(ligneRemise);
    lr->setContentsMargins(0, 0, 0, 0);
    lr->setSpacing(8);
    lr->addWidget(remise, 1);
    lr->addWidget(typeRemise);
    grilleRemise->addWidget(creerChamp("Remise", ligneRemise), 0, 0);
    grilleRemise->addWidget(creerChamp("Livraison souhaitée", dateLivraison), 0, 1);
    grilleRemise->addWidget(creerChamp("Devis valable", validite), 0, 2);
    grilleRemise->addWidget(creerChamp("Note", note), 1, 0, 1, 3);
    auto *recap = new QLabel;
    recap->setObjectName("infoImpression");
    recap->setTextFormat(Qt::RichText);
    recap->setMinimumWidth(320);
    grilleRemise->addWidget(recap, 0, 3, 2, 1);
    grilleRemise->setColumnStretch(0, 2);
    grilleRemise->setColumnStretch(1, 2);
    grilleRemise->setColumnStretch(2, 1);
    grilleRemise->setColumnStretch(3, 3);
    corpsCarte(carteRemise)->addLayout(grilleRemise);
    auto *alerte = new QLabel;
    alerte->setObjectName("infoImpression");
    alerte->setWordWrap(true);
    alerte->setTextFormat(Qt::RichText);
    corpsCarte(carteRemise)->addWidget(alerte);

    // ---------- Lignes ----------
    struct LigneUi {
        QFrame *cadre = nullptr;
        QLabel *vignette = nullptr, *info = nullptr, *prix = nullptr, *montant = nullptr;
        QComboBox *produit = nullptr, *couleur = nullptr;
        QSpinBox *paquets = nullptr;
    };
    auto lignes = std::make_shared<QList<LigneUi>>();
    auto majTotal = std::make_shared<std::function<void()>>();
    auto *totalBas = new QLabel;

    // ligne de l'interface -> ligne du devis
    auto lire = [lignes, parId]() {
        QList<LigneDevis> res;
        for (const LigneUi &u : *lignes) {
            const int id = u.produit->currentData().toInt();
            if (!parId.contains(id)) continue;
            const Produit &p = parId[id];
            const QString code = u.couleur->currentData().toString();
            const Produit::StockCouleur sc = p.stockCouleur(code);
            LigneDevis l;
            l.idProduit = id;
            l.produit = p.nom();
            l.couleurCode = code.toUpper();
            l.couleurNom = u.couleur->currentText();
            l.paquets = u.paquets->value();
            l.prixPiece = sc.prixPiece;
            l.composition = sc.composition;
            l.categorie = p.categorie();
            l.matiere = p.matiere();
            l.typeTissu = p.typeTissu();
            l.saison = p.saison();
            l.image = p.image();
            l.stock = sc.paquets;
            res << l;
        }
        return res;
    };

    auto ajouterLigne = std::make_shared<std::function<void(int, const QString &, int)>>();
    QDialog *dlg = &fenetre;
    *ajouterLigne = [=](int idP, const QString &code, int paquets) {
        LigneUi u;
        u.cadre = new QFrame;
        u.cadre->setObjectName("ligneProduit");
        auto *l = new QHBoxLayout(u.cadre);
        l->setContentsMargins(12, 8, 12, 8);
        l->setSpacing(12);
        u.vignette = new QLabel;
        u.vignette->setFixedSize(46, 56);
        u.produit = new QComboBox;
        u.produit->addItem("Choisir un produit…", 0);
        for (const Produit &p : produits)
            u.produit->addItem(QString("%1  ·  PRD-%2").arg(p.nom()).arg(p.id(), 4, 10, QChar('0')), p.id());
        u.produit->setMinimumWidth(250);
        u.couleur = new QComboBox;
        u.couleur->setMinimumWidth(150);
        u.info = new QLabel;
        u.info->setObjectName("libelle");
        u.info->setTextFormat(Qt::RichText);
        u.info->setWordWrap(true);
        u.paquets = new QSpinBox;
        u.paquets->setRange(1, 9999);
        u.paquets->setValue(qMax(1, paquets));
        u.paquets->setSuffix(" paquet(s)");
        u.paquets->setMinimumWidth(140);
        u.prix = new QLabel;
        u.prix->setObjectName("libelle");
        u.prix->setTextFormat(Qt::RichText);
        u.prix->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        u.prix->setMinimumWidth(120);
        u.montant = new QLabel;
        u.montant->setObjectName("totalLigne");
        u.montant->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        u.montant->setMinimumWidth(130);
        auto *retirer = new QToolButton;
        retirer->setText("✕");
        retirer->setToolTip("Retirer cette ligne");
        retirer->setCursor(Qt::PointingHandCursor);
        retirer->setStyleSheet("QToolButton{color:#B4432F;font-size:15px;font-weight:bold;border:none;background:transparent;}"
                               "QToolButton:hover{background:#F6E1DA;border-radius:8px;}");
        auto *colProduit = new QVBoxLayout;
        colProduit->setSpacing(4);
        auto *haut = new QHBoxLayout;
        haut->setSpacing(8);
        haut->addWidget(u.produit, 3);
        haut->addWidget(u.couleur, 2);
        colProduit->addLayout(haut);
        colProduit->addWidget(u.info);
        l->addWidget(u.vignette, 0, Qt::AlignTop);
        l->addLayout(colProduit, 1);
        l->addWidget(u.paquets, 0, Qt::AlignTop);
        l->addWidget(u.prix, 0, Qt::AlignTop);
        l->addWidget(u.montant, 0, Qt::AlignTop);
        l->addWidget(retirer, 0, Qt::AlignTop);
        zoneLignes->addWidget(u.cadre);
        lignes->append(u);

        QComboBox *cbProduit = u.produit, *cbCouleur = u.couleur;
        QFrame *cadre = u.cadre;
        // produit choisi : ses couleurs
        connect(cbProduit, &QComboBox::currentIndexChanged, dlg, [=](int) {
            const QSignalBlocker bloque(cbCouleur);
            cbCouleur->clear();
            const int id = cbProduit->currentData().toInt();
            if (parId.contains(id))
                for (const Produit::Couleur &c : parId[id].couleursDisponibles())
                    cbCouleur->addItem(QIcon(rond(c.second)), c.first, c.second.toUpper());
            (*majTotal)();
        });
        connect(cbCouleur, &QComboBox::currentIndexChanged, dlg, [=](int) { (*majTotal)(); });
        connect(u.paquets, &QSpinBox::valueChanged, dlg, [=](int) { (*majTotal)(); });
        connect(retirer, &QToolButton::clicked, dlg, [=]() {
            for (int i = 0; i < lignes->size(); ++i)
                if ((*lignes)[i].cadre == cadre) {
                    lignes->removeAt(i);
                    break;
                }
            cadre->deleteLater();
            QTimer::singleShot(0, dlg, [=] { (*majTotal)(); });
        });
        if (idP > 0) {
            const int i = cbProduit->findData(idP);
            if (i >= 0) cbProduit->setCurrentIndex(i);
            const int j = cbCouleur->findData(code.toUpper());
            if (j >= 0) cbCouleur->setCurrentIndex(j);
        }
        styleFusion(u.cadre);
        (*majTotal)();
    };

    // recalcul : chaque ligne, sous-total, remise, total, alerte de stock
    *majTotal = [=]() {
        Devis d;
        d.lignes = lire();
        d.remise = remise->value();
        d.remiseEnPourcent = typeRemise->currentIndex() == 0;
        int k = 0;
        QStringList manques;
        for (const LigneUi &u : *lignes) {
            const int id = u.produit->currentData().toInt();
            if (!parId.contains(id)) {
                u.vignette->setPixmap(vignetteArrondie(QImage(":/icons/placeholder.png"), 46, 56));
                u.info->setText("<span style='color:#5AA29B;'>Choisissez le produit puis la couleur</span>");
                u.prix->setText(QString());
                u.montant->setText("—");
                continue;
            }
            const LigneDevis &l = d.lignes.value(k++);
            u.vignette->setPixmap(vignetteArrondie(DevisUi::photoCouleur(l.idProduit, l.couleurCode), 46, 56));
            const QString stock = l.stock <= 0 ? QString("<span style='color:#B4432F;'><b>Rupture</b></span>")
                                               : QString("<b>%1</b> en stock").arg(l.stock);
            QString texte = QString("%1 pièces / paquet : %2 · %3").arg(l.piecesParPaquet()).arg(compoLisible(l.composition, " "), stock);
            if (l.manque() > 0) {
                texte += QString(" · <span style='color:#E2712B;'><b>%1 à fabriquer</b></span>").arg(l.manque());
                manques << QString("%1 (%2) : %3 voulu(s), %4 en stock").arg(l.produit.toHtmlEscaped(), l.couleurNom.toHtmlEscaped())
                               .arg(l.paquets).arg(l.stock);
            }
            u.info->setText(texte);
            u.prix->setText(QString("<span style='color:#4B6461;'>%1 DT<br>le paquet</span>").arg(dt3(l.prixPaquet())));
            u.montant->setText(dt3(l.montant()) + " DT");
        }
        QString r = QString("<table width='100%' cellspacing='0' cellpadding='3'>"
                            "<tr><td>Sous-total · %1 paquet(s) · %2 pièces</td><td align='right'><b>%3 DT</b></td></tr>")
                        .arg(d.totalPaquets()).arg(d.totalPieces()).arg(dt3(d.sousTotal()));
        if (d.montantRemise() > 0)
            r += QString("<tr><td style='color:#13878A;'>Remise%1</td><td align='right' style='color:#13878A;'><b>− %2 DT</b></td></tr>")
                     .arg(d.remiseEnPourcent ? QString(" %1 %").arg(QLocale(QLocale::French).toString(d.remise, 'f', 2))
                                             : QString(" (%1 %)").arg(QLocale(QLocale::French).toString(d.remisePourcent(), 'f', 2)))
                     .arg(dt3(d.montantRemise()));
        r += QString("<tr><td style='font-size:15px;'><b>Total à payer</b></td>"
                     "<td align='right' style='font-size:17px;color:#13878A;'><b>%1 DT</b></td></tr></table>").arg(dt3(d.total()));
        recap->setText(r);
        totalBas->setText(dt3(d.total()) + " DT");
        alerte->setVisible(!manques.isEmpty());
        alerte->setText("<span style='color:#B9561A;'><b>Stock insuffisant</b> — " + manques.join(" · ")
                        + ".<br>Le devis reste possible : à la confirmation, la commande affichera « Fabriquer » "
                          "pour lancer un ordre de fabrication à l'atelier.</span>");
    };

    // client choisi : e-mail, téléphone, adresse, remise fidélité proposée
    connect(client, &QComboBox::currentIndexChanged, &fenetre, [=](int) {
        const QString id = client->currentData().toString();
        if (id.isEmpty()) {
            infoClient->clear();
            return;
        }
        for (const ClientDevis &c : clients)
            if (c.id == id) {
                email->setText(c.email);
                tel->setText(c.tel);
                adresse->setText(c.ville);
            }
        const FideliteClient f = Commande::fideliteClient(id);
        infoClient->setText(QString("Client %1 · %2 commande(s) livrée(s)%3")
                                .arg(f.niveau).arg(f.nbCommandes)
                                .arg(f.remise() > 0 ? QString(" · remise fidélité %1 % proposée").arg(f.remise()) : QString()));
        if (f.remise() > 0 && remise->value() == 0 && typeRemise->currentIndex() == 0) remise->setValue(f.remise());
    });
    connect(remise, &QDoubleSpinBox::valueChanged, &fenetre, [=](double) { (*majTotal)(); });
    connect(typeRemise, &QComboBox::currentIndexChanged, &fenetre, [=](int i) {
        remise->setSuffix(i == 0 ? " %" : " DT");
        remise->setDecimals(i == 0 ? 2 : 3);
        remise->setMaximum(i == 0 ? 100 : 999999);
        (*majTotal)();
    });
    connect(btnAjouter, &QPushButton::clicked, &fenetre, [=]() { (*ajouterLigne)(0, QString(), 1); });

    // ---------- Valeurs de départ ----------
    remise->setSuffix(" %");
    remise->setDecimals(2);
    remise->setMaximum(100);
    if (existant) {
        const int i = client->findData(devis->idClient);
        {
            const QSignalBlocker b(client);
            client->setCurrentIndex(i >= 0 ? i : 0);
        }
        email->setText(devis->email);
        tel->setText(devis->tel);
        adresse->setText(devis->adresse);
        typeRemise->setCurrentIndex(devis->remiseEnPourcent ? 0 : 1);
        remise->setValue(devis->remise);
        if (devis->dateLivraison.isValid()) dateLivraison->setDate(qMax(devis->dateLivraison, QDate::currentDate()));
        validite->setValue(qBound(1, int(devis->date.date().daysTo(devis->validite)), 90));
        note->setPlainText(devis->note);
        for (const LigneDevis &l : devis->lignes) (*ajouterLigne)(l.idProduit, l.couleurCode, l.paquets);
    } else {
        dateLivraison->setDate(devis->dateLivraison);
        (*ajouterLigne)(idProduit, couleurCode, 1);
    }
    if (lignes->isEmpty()) (*ajouterLigne)(0, QString(), 1);

    // ---------- Mise en page ----------
    auto *contenu = new QWidget;
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(28, 20, 24, 20);
    pile->setSpacing(18);
    pile->addWidget(carteClient);
    pile->addWidget(carteArticles);
    pile->addWidget(carteRemise);
    pile->addStretch();
    auto *btnAnnuler = creerBouton("Annuler", "annulerBas");
    auto *btnEnregistrer = creerBouton("Enregistrer", "annulerBas");
    auto *btnImprimer = creerBouton("Imprimer / envoyer  →", "enregistrerBas");
    btnImprimer->setDefault(true);
    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(creerEntete(existant ? "Devis " + devis->numero : "Nouveau devis",
                                     "Choisissez le client : ses coordonnées se remplissent seules. Ajoutez les articles, "
                                     "la remise recalcule le total.",
                                     numeroAffiche));
    principal->addWidget(creerDefilement(contenu), 1);
    principal->addWidget(creerBarreBas("TOTAL DU DEVIS", totalBas, {btnAnnuler, btnEnregistrer, btnImprimer}));
    connect(btnAnnuler, &QPushButton::clicked, &fenetre, &QDialog::reject);

    QString enregistre;   // numéro enregistré (pour l'impression)
    auto enregistrer = [&]() -> bool {
        Devis d = *devis;
        d.idClient = client->currentData().toString();
        d.client = d.idClient.isEmpty() ? QString() : client->currentText();
        d.email = email->text().trimmed();
        d.tel = tel->text().trimmed();
        d.adresse = adresse->text().trimmed();
        d.lignes = lire();
        d.remise = remise->value();
        d.remiseEnPourcent = typeRemise->currentIndex() == 0;
        d.dateLivraison = dateLivraison->date();
        if (!existant) d.date = QDateTime::currentDateTime();
        d.validite = d.date.date().addDays(validite->value());
        d.note = note->toPlainText().trimmed();
        if (lignes->size() != d.lignes.size()) {
            Dialogue::message(&fenetre, "Devis", "Choisissez le produit de chaque ligne (ou retirez la ligne vide).", "alerte");
            return false;
        }
        QString err;
        if (!d.enregistrer(&err)) {
            Dialogue::message(&fenetre, "Devis", err.toHtmlEscaped(), "alerte");
            return false;
        }
        *devis = d;
        enregistre = d.numero;
        return true;
    };
    connect(btnEnregistrer, &QPushButton::clicked, &fenetre, [&]() {
        if (!enregistrer()) return;
        Dialogue::message(&fenetre, "Devis enregistré",
                           QString("Le devis <b>%1</b> est enregistré (%2). Vous pourrez l'imprimer et l'envoyer depuis la "
                                   "liste des devis.").arg(enregistre, devis->statut.toLower()),
                           "succes");
        fenetre.done(2);
    });
    bool imprimer = false;
    connect(btnImprimer, &QPushButton::clicked, &fenetre, [&]() {
        if (!enregistrer()) return;
        imprimer = true;
        fenetre.accept();
    });
    styleFusion(page);
    fenetre.exec();
    if (imprimer && !enregistre.isEmpty()) imprimerDevis(enregistre);
    if (m_rafraichirDevis) m_rafraichirDevis();
}

// -----------------------------------------------------------------------------
//  IMPRESSION + ENVOI DU DEVIS
// -----------------------------------------------------------------------------
void MainWindow::imprimerDevis(const QString &numero)
{
    Devis d;
    if (!d.charger(numero)) {
        Dialogue::message(this, "Devis", "Ce devis n'existe plus.", "alerte");
        return;
    }
    const bool repondu = d.statut == "Confirmé" || d.statut == "Refusé";
    const QString lien = repondu ? QString() : ServeurSuivi::instance().lienDevis(numero);

    QDialog impression(this);
    QFrame *page = preparerDialogue(impression, "Devis " + numero, 1240, 880, this);
    auto *envoyer = new QCheckBox(mailValide(d.email) ? QString("Envoyer aussi par e-mail à %1").arg(d.email)
                                                      : QString("Pas d'e-mail valide pour ce client"));
    envoyer->setChecked(mailValide(d.email) && !repondu);
    envoyer->setEnabled(mailValide(d.email) && !repondu);
    auto *infoMail = new QLabel;
    infoMail->setObjectName("infoImpression");
    infoMail->setWordWrap(true);
    infoMail->setTextFormat(Qt::RichText);
    if (repondu)
        infoMail->setText(QString("Devis <b>%1</b>%2 : il n'est plus envoyé au client.")
                              .arg(d.statut.toLower(), d.idCommande.isEmpty() ? QString() : " (commande " + d.idCommande + ")"));
    else if (lien.isEmpty())
        infoMail->setText("Serveur de suivi arrêté : l'e-mail part sans les boutons Confirmer / Refuser ; le client répond "
                          "par e-mail ou par téléphone.");
    else if (!ServeurSuivi::instance().estPublic())
        infoMail->setText("Le PDF est joint avec les boutons <b>Confirmer</b> / <b>Refuser</b>.<br><span style='color:#B9561A;'>"
                          "Sans adresse internet (cloudflared.exe ou suivi_url.txt), le lien ne marche que sur le Wi-Fi de "
                          "la boutique.</span>");
    else
        infoMail->setText("Le PDF est joint avec les boutons <b>Confirmer</b> / <b>Refuser</b> : la réponse du client arrive "
                          "dans les notifications.");
    auto *btnSeul = new QPushButton("  Envoyer par e-mail");
    btnSeul->setIcon(DevisUi::iconeQt("mail", "#13878A"));
    btnSeul->setToolTip("Envoyer le devis (PDF + Confirmer / Refuser) sans l'imprimer");
    btnSeul->setObjectName("secondaire");
    btnSeul->setCursor(Qt::PointingHandCursor);
    btnSeul->setVisible(envoyer->isEnabled());

    auto creer = [d, lien](QString *resume) -> std::shared_ptr<DocumentImprimable> {
        auto doc = std::make_shared<DevisImprimable>(d, lien);
        *resume = QString("<b>%1</b> · %2<br>%3 article(s) · %4 paquet(s)<br>Total : <b style='color:#13878A;'>%5 DT</b>")
                      .arg(d.numero, d.client.toHtmlEscaped()).arg(d.lignes.size()).arg(d.totalPaquets()).arg(dt3(d.total()));
        return doc;
    };
    QString nom = d.client.toLower();
    nom.replace(QRegularExpression("[^a-z0-9]+"), "_");
    auto *calcul = new QLabel(DevisUi::calculTexteRiche(d.lignes, d.sousTotal(), remiseTexte(d).mid(7), d.montantRemise(),
                                                        d.total()));
    calcul->setObjectName("infoImpression");
    calcul->setTextFormat(Qt::RichText);
    calcul->setWordWrap(true);
    auto *btnLien = new QPushButton("  Lien pour le téléphone");
    btnLien->setObjectName("secondaire");
    btnLien->setIcon(DevisUi::iconeQt("telephone", "#13878A"));
    btnLien->setCursor(Qt::PointingHandCursor);
    btnLien->setVisible(!repondu && !ServeurSuivi::instance().estPublic());
    connect(btnLien, &QPushButton::clicked, &impression, [this] { configurerLienTelephone(); });
    pageImpression(page, "Devis " + numero, d.client + " · aperçu, PDF / PNG / imprimante, envoi par e-mail", d.statutAffiche(),
                   {calcul, envoyer, infoMail, btnSeul, btnLien}, creer, "devis_" + numero + "_" + nom,
                   [&impression]() { impression.accept(); });
    bool annule = false;
    for (QPushButton *b : page->findChildren<QPushButton *>())
        if (Langue::texteOriginal(b) == "Annuler") connect(b, &QPushButton::clicked, &impression, [&annule]() { annule = true; });
    bool seul = false;
    connect(btnSeul, &QPushButton::clicked, &impression, [&]() {
        seul = true;
        impression.accept();
    });
    impression.exec();
    const bool imprime = !seul && !annule && impression.result() == QDialog::Accepted;
    if (imprime && !repondu) Devis::marquerEnvoye(numero);   // remis au client : en attente de sa réponse
    if (seul || (imprime && envoyer->isChecked())) envoyerDevis(numero);
}

void MainWindow::envoyerDevis(const QString &numero, int attente)
{
    // adresse internet en train de démarrer (cloudflared) : on l'attend (25 s au plus) pour que les boutons
    // de l'e-mail marchent aussi sur le téléphone du client (4G, autre Wi-Fi)
    if (ServeurSuivi::instance().tunnelEnDemarrage() && attente < 25) {
        QTimer::singleShot(1000, this, [this, numero, attente] { envoyerDevis(numero, attente + 1); });
        return;
    }
    Devis d;
    if (!d.charger(numero)) return;
    if (!mailValide(d.email)) {
        Dialogue::message(this, "E-mail non envoyé", QString("Le devis %1 n'a pas d'adresse e-mail valide.").arg(numero), "alerte");
        return;
    }
    const QString lien = ServeurSuivi::instance().lienDevis(numero);
    const QString pdf = DevisUi::dossierDocuments("devis") + "/" + numero + ".pdf";
    QString err;
    if (!DevisImprimable(d, lien).exporterPdf(pdf, 1, &err)) {
        Dialogue::message(this, "E-mail non envoyé", err, "alerte");
        return;
    }
    const QString client = d.client, adresseMail = d.email;
    MailLivraison::envoyerMessage(this, d.email, DevisUi::sujetMailDevis(d), DevisUi::corpsMailDevis(d, lien), pdf,
                                  QString("devis_%1.pdf").arg(numero), DevisUi::iconesMail(),
                                  [this, numero, client, adresseMail](bool ok, const QString &erreur) {
        if (!ok) {
            Dialogue::message(this, "E-mail non envoyé",
                               QString("Le devis %1 n'a pas pu être envoyé à %2 :<br>%3").arg(numero, adresseMail, erreur.toHtmlEscaped()),
                               "alerte");
            return;
        }
        Devis::marquerEnvoye(numero);
        if (m_centreNotifs) {
            NotificationApp n;
            n.cle = "devis-envoye-" + numero + "-" + QString::number(QDateTime::currentSecsSinceEpoch());
            n.categorie = "commande";
            n.titre = QString("Devis %1 envoyé").arg(numero);
            n.message = QString("%1 (%2) a reçu le devis : en attente de sa réponse").arg(client, adresseMail);
            n.module = "devis";
            n.cible = numero;
            m_centreNotifs->ajouter(n);
        }
        if (m_rafraichirDevis) m_rafraichirDevis();
    });
}

// -----------------------------------------------------------------------------
//  RÉPONSE DU CLIENT
// -----------------------------------------------------------------------------
void MainWindow::repondreDevis(const QString &numero, bool confirme)
{
    Devis d;
    if (!d.charger(numero)) return;
    // fenêtre commune (design/fenetres.cpp) : 0 = Annuler, 1 = Par téléphone, 2 = Par e-mail
    const int rep = Fenetre::choisir(this, confirme ? "Devis confirmé" : "Devis refusé",
                                     confirme ? QString("%1 confirme le devis %2 (%3 DT) ?\n\nLe devis devient une commande et le stock est vérifié.")
                                                    .arg(d.client, numero, dt3(d.total()))
                                              : QString("%1 refuse le devis %2 ?").arg(d.client, numero),
                                     {"Annuler", "Par téléphone", "Par e-mail"}, Fenetre::Question, 2,
                                     "Comment le client a-t-il répondu ?");
    if (rep != 1 && rep != 2) return;
    const QString canal = rep == 1 ? "Téléphone" : "E-mail";
    QString err, idCommande;
    if (confirme) {
        if (!Devis::confirmer(numero, canal, &idCommande, &err)) {
            Dialogue::message(this, "Devis", err.toHtmlEscaped(), "alerte");
            return;
        }
        annoncerCommandeDevis(numero, idCommande, false);
    } else {
        if (!Devis::refuser(numero, canal, &err)) {
            Dialogue::message(this, "Devis", err.toHtmlEscaped(), "alerte");
            return;
        }
    }
    if (m_rafraichirDevis) m_rafraichirDevis();
}

// le client a cliqué sur le lien de l'e-mail (serveur de suivi)
void MainWindow::reponseDevisRecue(const QString &numero, const QString &evenement)
{
    Devis d;
    if (!d.charger(numero)) return;
    if (evenement == "devis-confirme") {
        annoncerCommandeDevis(numero, d.idCommande, true);
    } else if (m_centreNotifs) {
        NotificationApp n;
        n.cle = "devis-refuse-" + numero;
        n.categorie = "alerte";
        n.titre = QString("Devis %1 refusé").arg(numero);
        n.message = QString("%1 a refusé le devis (%2 DT) depuis le lien de l'e-mail").arg(d.client, dt3(d.total()));
        n.module = "devis";
        n.cible = numero;
        m_centreNotifs->ajouter(n);
    }
    QApplication::alert(this);
    if (m_rafraichirDevis) m_rafraichirDevis();
}

// devis confirmé : notifications (commande créée, « Fabriquer » ou bon de livraison prêt) + e-mail / SMS au client
void MainWindow::annoncerCommandeDevis(const QString &numero, const QString &idCommande, bool parLien)
{
    Devis d;
    d.charger(numero);
    Sons::jouer(Sons::Commande);   // la guirlande est réservée à l'ajout d'une commande (page Commandes)
    const QList<ArticleAFabriquer> manques = Fabrication::articles(idCommande);
    const bool aFabriquer = Fabrication::etat(idCommande) == "A";
    if (m_centreNotifs) {
        NotificationApp n;
        n.cle = "devis-confirme-" + numero;
        n.categorie = "commande";
        n.titre = QString("Devis %1 confirmé : commande %2").arg(numero, idCommande);
        n.message = QString("%1 a confirmé %2 · %3 DT").arg(d.client, parLien ? QString("par le lien de l'e-mail")
                                                                                : "par " + d.canal.toLower(), dt3(d.total()));
        n.module = "commandes";
        n.cible = idCommande;
        m_centreNotifs->ajouter(n);
        NotificationApp s;
        s.date = QDateTime::currentDateTime().addSecs(1);
        if (aFabriquer) {
            s.cle = "fabriquer-" + idCommande;
            s.categorie = "alerte";
            s.titre = QString("Stock insuffisant · %1 : à fabriquer").arg(idCommande);
            s.message = QString("Il manque %1 · cliquez pour lancer la fabrication").arg(Fabrication::resume(manques));
            s.module = "fabriquer";
        } else {
            s.cle = "bl-pret-" + idCommande;
            s.categorie = "livraison";
            s.titre = QString("Bon de livraison prêt · %1").arg(idCommande);
            s.message = QString("Tous les paquets de %1 sont en stock : imprimez le bon de livraison").arg(d.client);
            s.module = "commandes";
        }
        s.cible = idCommande;
        m_centreNotifs->ajouter(s);
    }
    // le client reçoit un SMS ; le BON DE COMMANDE part tout seul par e-mail dès qu'il est prêt :
    //   tout est en stock -> maintenant ; il manque des paquets -> quand l'atelier a tout fabriqué
    Commande c;
    if (c.chercher(idCommande) && m_sms) m_sms->envoyer(c, "ajout");
    if (!aFabriquer) envoyerDocumentVente("bc", idCommande, true);
    if (moduleActif(m_pageCommandes)) afficherCommandes();
    afficherProduits();                              // le stock a changé
    if (!parLien)
        Dialogue::message(this, "Commande créée",
                           QString("Le devis <b>%1</b> est devenu la commande <b>%2</b> (page Commandes).<br><br>%3")
                               .arg(numero, idCommande,
                                    aFabriquer ? QString("<span style='color:#B9561A;'><b>Stock insuffisant</b> : il manque %1.<br>"
                                                         "La commande affiche « Fabriquer » pour lancer l'ordre de fabrication.</span>")
                                                     .arg(Fabrication::resume(manques).toHtmlEscaped())
                                               : QString("Tous les paquets sont en stock : le bon de livraison peut être imprimé.")),
                           aFabriquer ? "alerte" : "succes");
}

// -----------------------------------------------------------------------------
//  FABRIQUER : la boutique fabrique ce qui manque dans le stock
// -----------------------------------------------------------------------------
void MainWindow::fabriquerCommande(const QString &idCommande)
{
    QList<ArticleAFabriquer> aFaire;
    for (const ArticleAFabriquer &a : Fabrication::articles(idCommande))
        if (a.etat != "P") aFaire << a;
    if (aFaire.isEmpty()) {
        Dialogue::message(this, "Fabriquer", QString("La commande %1 n'a rien à fabriquer.").arg(idCommande));
        return;
    }
    Commande c;
    if (!c.chercher(idCommande)) return;
    QStringList lignes;
    for (const ArticleAFabriquer &a : aFaire)
        lignes << QString("• <b>%1 paquet(s)</b> de %2 <span style='color:%3;'>●</span> %4 — %5 pièces (%6)")
                      .arg(a.paquets).arg(a.produit.toHtmlEscaped(), pastille(a.couleurCode), a.couleurNom.toHtmlEscaped())
                      .arg(a.pieces()).arg(compoLisible(a.composition, " "));
    if (!Dialogue::confirmer(this, "Fabriquer · " + idCommande,
                             QString("Commande <b>%1</b> de <b>%2</b> : il manquait dans le stock<br><br>%3<br><br>"
                                     "Confirmez quand ces paquets sont <b>fabriqués</b> : ils passent dans la commande "
                                     "et le bon de livraison peut être imprimé.")
                                 .arg(idCommande, c.getClient().toHtmlEscaped(), lignes.join("<br>")),
                             "Marquer fabriqué"))
        return;
    QString err;
    const bool ok = Fabrication::lancer(idCommande, &err);
    if (ok && m_centreNotifs) {
        NotificationApp n;
        n.cle = "fabrique-" + idCommande + "-" + QString::number(QDateTime::currentSecsSinceEpoch());
        n.categorie = "commande";
        n.titre = QString("Commande %1 fabriquée").arg(idCommande);
        n.message = QString("%1 : le bon de livraison peut être imprimé").arg(c.getClient());
        n.module = "commandes";
        n.cible = idCommande;
        m_centreNotifs->ajouter(n);
    }
    Dialogue::message(this, "Fabriquer",
                      ok ? QString("La commande <b>%1</b> est complète : le bon de livraison peut être imprimé.").arg(idCommande)
                         : err.toHtmlEscaped(),
                      ok ? "succes" : "alerte");
    if (moduleActif(m_pageCommandes)) afficherCommandes();
}

// -----------------------------------------------------------------------------
//  FACTURE : impression (détail de la commande) et envoi par e-mail (après la signature)
// -----------------------------------------------------------------------------
void MainWindow::imprimerFacture(const QString &idCommande)
{
    auto essai = std::make_shared<FactureImprimable>(idCommande);
    if (!essai->estValide()) {
        Dialogue::message(this, "Facture", "Commande introuvable.", "alerte");
        return;
    }
    const QString numero = DevisUi::numeroFacture(idCommande);
    QDialog impression(this);
    QFrame *page = preparerDialogue(impression, "Facture " + numero, 1240, 880, this);
    auto *btnMail = new QPushButton("  Envoyer par e-mail");
    btnMail->setIcon(DevisUi::iconeQt("mail", "#13878A"));
    btnMail->setObjectName("secondaire");
    btnMail->setCursor(Qt::PointingHandCursor);
    auto *info = new QLabel(Commande::aSignature(idCommande) ? QString("Signature de réception du client : incluse.")
                                                             : QString("Pas encore de signature du client (lien de suivi ou "
                                                                       "« Faire signer »)."));
    info->setObjectName("infoImpression");
    info->setWordWrap(true);
    auto creer = [idCommande, numero](QString *resume) -> std::shared_ptr<DocumentImprimable> {
        auto doc = std::make_shared<FactureImprimable>(idCommande);
        Commande c;
        c.chercher(idCommande);
        *resume = QString("<b>%1</b> · commande %2<br>%3<br>Net à payer : <b style='color:#13878A;'>%4 DT TTC</b>")
                      .arg(numero, idCommande, c.getClient().toHtmlEscaped(), dt3(ttcDepuisHt(c.getTotal())));
        return doc;
    };
    const CalculVente cv = DevisUi::calculCommande(idCommande);
    auto *calcul = new QLabel(DevisUi::calculTexteRiche(cv.lignes, cv.brut, cv.remise, cv.montantRemise, cv.total));
    calcul->setObjectName("infoImpression");
    calcul->setTextFormat(Qt::RichText);
    calcul->setWordWrap(true);
    // facture d'avoir : retour, erreur, geste commercial (la facture émise ne se modifie jamais)
    auto *btnAvoir = new QPushButton("  Établir un avoir");
    btnAvoir->setIcon(DevisUi::iconeQt("facture", "#E2712B"));
    btnAvoir->setObjectName("secondaire");
    btnAvoir->setCursor(Qt::PointingHandCursor);
    btnAvoir->setToolTip("Facture d'avoir AV-AAAA-NNNN : annule tout ou partie de cette facture\n"
                         "(retour de marchandise, erreur, remise après facture).");
    btnAvoir->setVisible(!::numeroFacture(idCommande, false).isEmpty());
    pageImpression(page, "Facture " + numero, "Commande " + idCommande + " · cachet et signature du client", idCommande,
                   {calcul, info, btnMail, btnAvoir}, creer, "facture_" + numero, [&impression]() { impression.accept(); });
    connect(btnMail, &QPushButton::clicked, &impression, [this, idCommande]() { envoyerFacture(idCommande, false); });
    connect(btnAvoir, &QPushButton::clicked, &impression, [this, idCommande]() { etablirAvoir(idCommande); });
    impression.exec();
}

void MainWindow::envoyerFacture(const QString &idCommande, bool automatique)
{
    FactureImprimable doc(idCommande);
    if (!doc.estValide()) return;
    const QString numero = DevisUi::numeroFacture(idCommande);
    const QString pdf = DevisUi::dossierDocuments("factures") + "/" + numero + ".pdf";
    QString err;
    if (!doc.exporterPdf(pdf, 1, &err)) {
        if (!automatique) Dialogue::message(this, "Facture", err, "alerte");
        return;
    }
    Commande c;
    c.chercher(idCommande);
    if (automatique)
        Commande::journaliser(idCommande, "Facture", QString("Facture %1 faite avec la signature du client").arg(numero));
    const QString mail = Commande::emailClient(c.getIdClient());
    auto notifier = [this, idCommande, numero](const QString &titre, const QString &message, const QString &categorie) {
        if (!m_centreNotifs) return;
        NotificationApp n;
        n.cle = "facture-" + numero + "-" + QString::number(QDateTime::currentSecsSinceEpoch());
        n.categorie = categorie;
        n.titre = titre;
        n.message = message;
        n.module = "commandes";
        n.cible = idCommande;
        m_centreNotifs->ajouter(n);
    };
    if (!mailValide(mail)) {
        notifier(QString("Facture %1 prête").arg(numero),
                 QString("%1 n'a pas d'e-mail : imprimez la facture depuis la commande %2").arg(c.getClient(), idCommande), "commande");
        if (!automatique) Dialogue::message(this, "Facture", QString("%1 n'a pas d'adresse e-mail valide.").arg(c.getClient()), "alerte");
        return;
    }
    const QString client = c.getClient();
    MailLivraison::envoyerMessage(this, mail, QString("Dar el San3aa : votre facture %1").arg(numero),
                                  DevisUi::corpsMailFacture(c, numero), pdf, QString("facture_%1.pdf").arg(numero),
                                  DevisUi::iconesMail(),
                                  [this, notifier, numero, client, mail, automatique, idCommande](bool ok, const QString &erreur) {
        if (ok) {
            notifier(QString("Facture %1 envoyée").arg(numero), QString("%1 a reçu sa facture signée (%2)").arg(client, mail), "commande");
            Commande::journaliser(idCommande, "Facture", QString("Facture %1 envoyée par e-mail (%2)").arg(numero, mail));
        } else {
            notifier(QString("Facture %1 non envoyée").arg(numero), erreur, "alerte");
            if (!automatique) Dialogue::message(this, "Facture", erreur.toHtmlEscaped(), "alerte");
        }
    });
}

// #############################################################################
//  3. BON DE COMMANDE / BON DE LIVRAISON dans l'aperçu commun (dessins du module Commandes)
// #############################################################################
DocumentCommande::DocumentCommande(const QString &type, const QString &idCommande)
    : m_type(type), m_commande(std::make_shared<Commande>())
{
    m_valide = m_commande->chercher(idCommande);
}

QString DocumentCommande::titreDocument() const
{
    return m_type == "bl" ? "Bon de livraison " + m_commande->getNumLivraison() : "Bon de commande " + m_commande->getId();
}

void DocumentCommande::dessinerPage(QPainter &p, int) const
{
    p.save();
    p.fillRect(QRectF(0, 0, LARGEUR, HAUTEUR), Qt::white);
    if (m_type == "bl") dessinerBonLivraison(p, QSizeF(LARGEUR, HAUTEUR), *m_commande);
    else dessinerBonDeCommande(p, QSizeF(LARGEUR, HAUTEUR), *m_commande);
    p.restore();
}

// #############################################################################
//  4. ONGLET « VENTES » (page Commandes)
// #############################################################################
namespace fichier_produit_produitinterface_cpp {

const char *const STYLE_VENTES = R"(
QFrame#pageVentes { background:white; border:1px solid #EAE2D5; border-radius:12px; }
QTableWidget#tableVentes { background:white; border:none; color:#16363A; font-size:12px; }
QTableWidget#tableVentes::item { border-bottom:1px solid #EAE2D5; padding:2px 6px; }
QTableWidget#tableVentes QHeaderView::section { background:#F3EDE3; color:#13878A; font-weight:bold; font-size:12px;
                                                border:none; padding:8px; }
QPushButton#lienTelephone { background:#FAF6EF; color:#13878A; border:1px solid #DCD2C1; border-radius:10px;
                            padding:0 12px; font-size:12px; font-weight:bold; }
QPushButton#lienTelephone:hover { background:#F3EDE3; }
)";

QString styleOnglet(bool actif)
{
    // même style d'onglets dans tous les modules (celui de l'Atelier) : design/fenetres.cpp
    return Fenetre::onglet(actif);
}

// une étape de la vente : fait / courant (à faire maintenant) / attente / alerte (Fabriquer) / encours / refus
QPushButton *etape(const QString &texte, const QString &style, const QString &icone, const QString &aide)
{
    struct S { const char *fond, *texte, *bord, *icone; };
    static const QHash<QString, S> styles = {
        {"fait", {"#E4EFEA", "#13878A", "#C4ECE2", "#13878A"}},   {"courant", {"#F6EACB", "#C2861E", "#C2861E", "#C2861E"}},   // étape à faire : même orange que « Facture à payer » des achats
        {"attente", {"#FAF6EF", "#C4ECE2", "#E4EFEA", "#C4ECE2"}}, {"alerte", {"#E2712B", "#FFFDF8", "#E2712B", "#FFFDF8"}},
        {"encours", {"#F6EACB", "#C2861E", "#C2861E", "#C2861E"}}, {"refus", {"#F6E1DA", "#B4432F", "#F6E1DA", "#B4432F"}}};
    const S s = styles.value(style, styles.value("attente"));
    auto *b = new QPushButton(texte);
    b->setIcon(DevisUi::iconeQt(style == "fait" ? QString("ok") : icone, s.icone));
    b->setIconSize(QSize(13, 13));
    b->setFixedHeight(26);
    b->setToolTip(aide);
    b->setEnabled(style != "attente");
    b->setCursor(style == "attente" ? Qt::ArrowCursor : Qt::PointingHandCursor);
    b->setStyleSheet(QString("QPushButton{background:%1;color:%2;border:1px %5 %3;border-radius:13px;padding:0 10px;"
                             "font-size:11px;font-weight:bold;}QPushButton:hover{border:1px solid %4;}")
                         .arg(s.fond, s.texte, s.bord, s.icone, style == "attente" ? "dashed" : "solid"));
    return b;
}

} // namespace

void MainWindow::initialiserVentes()
{
    ui->ordersTitle->hide();                   // remplacé par les onglets Commandes | Ventes
    ui->ordersTitleIcon->hide();

    m_ongletsCmd = new QWidget(ui->zoneCommandes);
    auto *lo = new QHBoxLayout(m_ongletsCmd);
    lo->setContentsMargins(0, 0, 0, 0);
    lo->setSpacing(8);
    m_ongletCommandes = new QPushButton("Commandes");
    m_ongletVentes = new QPushButton("Ventes");
    m_ongletLivraisons = new QPushButton("Livraisons");
    for (QPushButton *b : {m_ongletCommandes, m_ongletVentes, m_ongletLivraisons}) {
        b->setFixedSize(124, 34);
        b->setCursor(Qt::PointingHandCursor);
        lo->addWidget(b);
    }
    m_ongletVentes->setToolTip("Une ligne par vente : devis, fabrication, bon de commande, bon de livraison, facture");
    connect(m_ongletCommandes, &QPushButton::clicked, this, [this] { basculerVentes(false); });
    connect(m_ongletVentes, &QPushButton::clicked, this, [this] { basculerVentes(true); });
    m_ongletLivraisons->setToolTip("Une ligne par livraison : adresse sur la carte, livreur, en route, livrée, encaissée");
    connect(m_ongletLivraisons, &QPushButton::clicked, this, [this] { basculerOngletCmd(2); });
    m_ongletsCmd->adjustSize();

    m_pageVentes = new QFrame(ui->zoneCommandes);
    m_pageVentes->setObjectName("pageVentes");
    m_pageVentes->setStyleSheet(STYLE_VENTES);
    auto *col = new QVBoxLayout(m_pageVentes);
    col->setContentsMargins(12, 8, 12, 12);
    col->setSpacing(8);
    auto *haut = new QHBoxLayout;
    haut->addSpacing(3 * 124 + 2 * 8 + 14);        // place des onglets (posés par-dessus)
    m_infoVentes = new QLabel;
    m_infoVentes->setStyleSheet("color:#4B6461;font-size:12px;background:transparent;");
    m_infoVentes->setTextFormat(Qt::RichText);
    haut->addWidget(m_infoVentes, 1);
    auto *lien = new QPushButton("  Lien téléphone");
    lien->setObjectName("lienTelephone");
    lien->setIcon(DevisUi::iconeQt("telephone", "#13878A"));
    lien->setFixedHeight(32);
    lien->setCursor(Qt::PointingHandCursor);
    lien->setToolTip("Pour que le QR code et les boutons des e-mails s'ouvrent sur le téléphone du client");
    connect(lien, &QPushButton::clicked, this, [this] { configurerLienTelephone(); });
    auto *historique = new QPushButton("  Historique");
    historique->setObjectName("lienTelephone");
    historique->setIcon(DevisUi::iconeQt("historique", "#13878A"));
    historique->setFixedHeight(32);
    historique->setCursor(Qt::PointingHandCursor);
    historique->setToolTip("Ventes terminées (facture faite) et commandes supprimées");
    connect(historique, &QPushButton::clicked, this, [this] { afficherCorbeilleCmd(true); if (m_modeVentes) afficherVentes(); });
    haut->addWidget(historique);
    lien->hide();                              // tunnel internet désactivé : plus de bouton « Lien téléphone »
    lien->setParent(m_pageVentes);
    col->addSpacing(2);
    col->addLayout(haut);

    m_tableVentes = new QTableWidget(0, 4);
    m_tableVentes->setObjectName("tableVentes");
    m_tableVentes->setHorizontalHeaderLabels({"Vente", "Client", "Étapes (cliquez pour ouvrir, imprimer ou envoyer)", "Total"});
    m_tableVentes->verticalHeader()->setVisible(false);
    m_tableVentes->verticalHeader()->setDefaultSectionSize(58);
    m_tableVentes->setShowGrid(false);
    m_tableVentes->setSelectionMode(QAbstractItemView::NoSelection);
    m_tableVentes->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tableVentes->setFocusPolicy(Qt::NoFocus);
    QHeaderView *h = m_tableVentes->horizontalHeader();
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    h->setSectionResizeMode(0, QHeaderView::Fixed);
    h->setSectionResizeMode(1, QHeaderView::Fixed);
    h->setSectionResizeMode(2, QHeaderView::Stretch);
    h->setSectionResizeMode(3, QHeaderView::Fixed);
    m_tableVentes->setColumnWidth(0, 150);
    m_tableVentes->setColumnWidth(1, 150);
    m_tableVentes->setColumnWidth(3, 210);
    col->addWidget(m_tableVentes, 1);
    connect(m_tableVentes, &QTableWidget::cellDoubleClicked, this, [this](int r, int) {
        const QString id = m_tableVentes->item(r, 0) ? m_tableVentes->item(r, 0)->data(Qt::UserRole).toString() : QString();
        const QString dv = m_tableVentes->item(r, 0) ? m_tableVentes->item(r, 0)->data(Qt::UserRole + 1).toString() : QString();
        if (!id.isEmpty()) voirCommande(id);
        else if (!dv.isEmpty()) imprimerDevis(dv);
    });
    connect(ui->filterSearchCmd, &QLineEdit::textChanged, this, [this] { if (m_modeVentes) afficherVentes(); });

    initialiserLivraisons();                   // onglet Livraisons (commande/livraisons.cpp)
    m_pageVentes->hide();
    ui->formCommande->raise();                 // le formulaire de commande reste au-dessus
    basculerVentes(false);
}

void MainWindow::basculerVentes(bool ventes)
{
    basculerOngletCmd(ventes ? 1 : 0);
}

// 0 = Commandes, 1 = Ventes, 2 = Livraisons
void MainWindow::basculerOngletCmd(int onglet)
{
    const bool ventes = onglet == 1, livraisons = onglet == 2, autre = onglet != 0;
    m_modeVentes = ventes;
    m_modeLivraisons = livraisons;
    if (m_ongletCommandes) m_ongletCommandes->setStyleSheet(styleOnglet(onglet == 0));
    if (m_ongletVentes) m_ongletVentes->setStyleSheet(styleOnglet(ventes));
    if (m_ongletLivraisons) m_ongletLivraisons->setStyleSheet(styleOnglet(livraisons));
    for (QWidget *w : {static_cast<QWidget *>(ui->ordersPanel), static_cast<QWidget *>(ui->distributionPanel),
                       static_cast<QWidget *>(ui->recentPanel), static_cast<QWidget *>(ui->quickPanel),
                       static_cast<QWidget *>(ui->filterStatus), static_cast<QWidget *>(ui->filterClient),
                       static_cast<QWidget *>(ui->filterDateCmd)})
        w->setVisible(!autre);
    if (m_pageVentes) m_pageVentes->setVisible(ventes);
    if (m_pageLivraisons) m_pageLivraisons->setVisible(livraisons);
    ui->btnNew->setText(ventes ? "  Nouveau devis" : "  Nouvelle commande");   // l'icône « + » est déjà sur le bouton
    ui->filterSearchCmd->setPlaceholderText(ventes ? "Rechercher une vente : devis, commande, client..."
                                            : livraisons ? "Rechercher une livraison : client, adresse, livreur..."
                                                         : "Rechercher une commande...");
    placerElementsCommandes();
    if (m_ongletsCmd) m_ongletsCmd->raise();
    ui->formCommande->raise();
    if (livraisons) afficherLivraisons();
    if (ventes) afficherVentes();
}

void MainWindow::afficherVentes()
{
    if (!m_tableVentes) return;
    Devis::preparerBase();
    const QList<Vente> ventes = Devis::ventes();
    const QString cherche = ui->filterSearchCmd->text().trimmed();
    QTableWidget *t = m_tableVentes;
    t->clearSpans();
    t->setRowCount(0);
    int aFabriquer = 0, enAttente = 0, aLivrer = 0;
    double chiffre = 0;
    int terminees = 0;
    for (const Vente &v : ventes) {
        if (v.statutCommande == "Livrée") {          // facture faite : la vente est dans l'Historique
            ++terminees;
            if (!v.idCommande.isEmpty()) chiffre += v.total;
            continue;
        }
        if (v.fabrication == "A") ++aFabriquer;
        if (v.statutDevis == "Envoyé") ++enAttente;
        if (v.statutCommande == "En cours") ++aLivrer;
        if (!v.idCommande.isEmpty() && v.statutCommande != "Annulée") chiffre += v.total;
        if (!cherche.isEmpty() && !QStringList{v.devis, v.idCommande, v.client}.join(' ').contains(cherche, Qt::CaseInsensitive))
            continue;
        const int r = t->rowCount();
        t->insertRow(r);

        // 0) vente : numéro de la commande (ou du devis), puis le devis et la date
        auto *num = new QTableWidgetItem;
        num->setData(Qt::UserRole, v.idCommande);
        num->setData(Qt::UserRole + 1, v.devis);
        t->setItem(r, 0, num);
        const QString titre = v.idCommande.isEmpty() ? v.devis : v.idCommande;
        const QString sous = v.idCommande.isEmpty()
                                 ? QString("Devis du %1").arg(v.dateDevis.toString("dd/MM/yyyy"))
                                 : (v.devis.isEmpty() ? QString("Sans devis · %1").arg(v.dateCommande.toString("dd/MM/yyyy"))
                                                      : QString("%1 · %2").arg(v.devis, v.date().toString("dd/MM/yyyy")));
        auto *c0 = new QLabel(QString("<div style='font-weight:bold;color:#13878A;font-size:13px;'>%1</div>"
                                      "<div style='color:#4B6461;font-size:11px;'>%2</div>").arg(titre, sous));
        c0->setContentsMargins(8, 0, 4, 0);
        t->setCellWidget(r, 0, c0);
        auto *c1 = new QLabel(QString("<div style='color:#16363A;font-weight:bold;'>%1</div>").arg(v.client.toHtmlEscaped()));
        c1->setContentsMargins(6, 0, 4, 0);
        t->setCellWidget(r, 1, c1);

        // 2) étapes
        auto *etapes = new QWidget;
        auto *le = new QHBoxLayout(etapes);
        le->setContentsMargins(4, 0, 4, 0);
        le->setSpacing(4);
        auto fleche = [&]() {
            auto *f = new QLabel("›");
            f->setStyleSheet("color:#C4ECE2;font-size:16px;font-weight:bold;background:transparent;");
            le->addWidget(f);
        };
        const QString id = v.idCommande, dv = v.devis;
        // -- devis
        QPushButton *bDevis = nullptr;
        if (dv.isEmpty()) {
            bDevis = etape("Sans devis", "attente", "doc", "Commande passée directement (page Commandes)");
        } else if (v.statutDevis == "Confirmé") {
            bDevis = etape("Devis " + dv, "fait", "doc",
                           QString("Confirmé %1 · cliquez pour voir, imprimer ou envoyer")
                               .arg(v.canal.isEmpty() ? QString() : "par " + v.canal.toLower()));
        } else if (v.statutDevis == "Refusé") {
            bDevis = etape("Devis refusé", "refus", "non", "Le client a refusé le devis " + dv);
        } else if (v.statutDevis == "Expiré") {
            bDevis = etape("Devis expiré", "refus", "doc", "Plus valable : renvoyez un devis à jour");
        } else if (v.statutDevis == "Brouillon") {
            bDevis = etape("Devis " + dv, "courant", "doc", "Brouillon : à compléter puis envoyer au client");
        } else {
            bDevis = etape("Devis envoyé", "encours", "mail", "En attente de la réponse du client · cliquez pour renvoyer");
        }
        le->addWidget(bDevis);
        connect(bDevis, &QPushButton::clicked, this, [this, dv, statut = v.statutDevis] {
            if (statut == "Brouillon") editerDevis(dv);
            else imprimerDevis(dv);
            afficherVentes();
        });
        const bool refusee = v.statutDevis == "Refusé";
        const bool annulee = v.statutCommande == "Annulée";
        if (refusee || annulee) {
            if (annulee) {
                fleche();
                auto *b = etape("Commande annulée", "refus", "non", "Commande " + id + " annulée");
                connect(b, &QPushButton::clicked, this, [this, id] { voirCommande(id); });
                le->addWidget(b);
            }
            le->addStretch();
        } else {
            const bool commande = !id.isEmpty();
            // -- fabrication (seulement s'il manquait du stock)
            if (!v.fabrication.isEmpty()) {
                fleche();
                QPushButton *b = v.fabrication != "P" ? etape("Fabriquer", "alerte", "fabriquer",
                                                              "Stock insuffisant : fabriquer ce qui manque, puis le marquer fabriqué")
                                                      : etape("Fabriqué", "fait", "fabriquer", "Ce qui manquait a été fabriqué");
                const QString f = v.fabrication;
                connect(b, &QPushButton::clicked, this, [this, id, f] {
                    if (f != "P") fabriquerCommande(id);
                    if (m_modeVentes) afficherVentes();
                });
                le->addWidget(b);
            }
            const bool complete = commande && v.fabrication != "A" && v.fabrication != "F";
            const QString st = v.statutCommande;
            // -- bon de commande
            fleche();
            QPushButton *bc = !complete ? etape("Bon de commande", "attente", "doc",
                                                commande ? QString("Après la fabrication") : QString("Après la confirmation du devis"))
                            : etape("Bon de commande", st == "Préparation" ? "courant" : "fait", "doc",
                                    st == "Préparation" ? QString("Imprimer / envoyer · puis « Expédier la commande »")
                                                        : QString("Cliquez pour voir, imprimer ou envoyer"));
            connect(bc, &QPushButton::clicked, this, [this, id] { ouvrirDocumentVente("bc", id); afficherVentes(); });
            le->addWidget(bc);
            // -- bon de livraison
            fleche();
            const bool partie = st == "En cours" || st == "Livrée";
            QPushButton *bl = !partie ? etape("Bon de livraison", "attente", "camion",
                                              complete ? QString("Expédiez la commande (page du bon de commande)") : QString())
                            : etape("Bon de livraison", st == "En cours" ? "courant" : "fait", "camion",
                                    st == "En cours" ? QString("En livraison · le livreur fait signer le client sur son téléphone (page du livreur)")
                                                     : QString("Livrée · cliquez pour voir, imprimer ou envoyer"));
            connect(bl, &QPushButton::clicked, this, [this, id] { ouvrirDocumentVente("bl", id); afficherVentes(); });
            le->addWidget(bl);
            // -- facture
            fleche();
            QPushButton *fa = st == "Livrée" ? etape("Facture " + DevisUi::numeroFacture(id), "courant", "facture",
                                                     "Reçue par le client · facture avec sa signature : imprimer ou envoyer")
                                             : etape("Facture", "attente", "facture", "Après la réception par le client");
            connect(fa, &QPushButton::clicked, this, [this, id] { imprimerFacture(id); });
            le->addWidget(fa);
            // -- facture d'avoir (retour, erreur, remise après facture) : seulement après la facture
            if (st == "Livrée") {
                int nbAvoirs = 0;
                QSqlQuery qa;
                qa.prepare("SELECT COUNT(*) FROM AVOIR WHERE ID_COMMANDE = :id");   // table créée au 1er avoir
                qa.bindValue(":id", id);
                if (qa.exec() && qa.next()) nbAvoirs = qa.value(0).toInt();
                fleche();
                QPushButton *av = etape(nbAvoirs ? QString("Avoir (%1)").arg(nbAvoirs) : QString("Avoir"),
                                        nbAvoirs ? "fait" : "courant", "facture",
                                        "Facture d'avoir : annuler tout ou partie de la facture\n"
                                        "(retour de marchandise, erreur, remise accordée après la facture)");
                connect(av, &QPushButton::clicked, this, [this, id] { etablirAvoir(id); afficherVentes(); });
                le->addWidget(av);
            }
            le->addStretch();
        }
        t->setCellWidget(r, 2, etapes);

        // 3) total : avant / après remise (détail du calcul en info-bulle)
        auto *c3 = new QLabel(QString("<div style='font-weight:bold;color:#13878A;font-size:14px;'>%1 DT TTC</div>"
                                      "<div style='color:#4B6461;font-size:11px;'>%2</div>")
                                  .arg(dt3(ttcDepuisHt(v.total)),
                                       v.remise.isEmpty() ? QString("HT %1 · sans remise").arg(dt3(v.total))
                                                          : QString("HT %1 · remise %2").arg(dt3(v.total), v.remise.toHtmlEscaped())));
        c3->setContentsMargins(8, 0, 8, 0);
        QString bulle = "<b>Détail du calcul</b><br>";
        for (const QString &l : v.calcul) bulle += l.toHtmlEscaped() + "<br>";
        bulle += QString("Total avant remise : <b>%1 DT</b><br>").arg(dt3(v.brut));
        if (!v.remise.isEmpty()) bulle += QString("Remise %1 : − %2 DT<br>").arg(v.remise.toHtmlEscaped(), dt3(v.montantRemise));
        bulle += QString("Total HT après remise : <b>%1 DT</b><br>").arg(dt3(v.total));
        bulle += QString("Net à payer TTC (TVA %1 % + timbre) : <b>%2 DT</b>").arg(qRound(Produit::TAUX_TVA * 100)).arg(dt3(ttcDepuisHt(v.total)));
        c3->setToolTip(bulle);
        t->setCellWidget(r, 3, c3);
    }
    if (t->rowCount() == 0) {
        t->insertRow(0);
        auto *vide = new QTableWidgetItem(ventes.isEmpty() ? QString(terminees ? "Toutes les ventes sont terminées : voir « Historique »." : "Aucune vente : « + Nouveau devis » pour commencer.")
                                                           : QString("Aucune vente ne correspond à la recherche."));
        vide->setForeground(QColor("#5AA29B"));
        t->setItem(0, 0, vide);
        t->setSpan(0, 0, 1, 4);
    }
    const ServeurSuivi &serveur = ServeurSuivi::instance();
    m_infoVentes->setText(QString("<b style='color:#E2712B;'>%1</b> à fabriquer &nbsp;·&nbsp; <b style='color:#13878A;'>%2</b> devis en "
                                  "attente &nbsp;·&nbsp; <b style='color:#13878A;'>%3</b> en livraison &nbsp;·&nbsp; "
                                  "<b>%4 DT</b> vendus &nbsp;·&nbsp; <b>%5</b> terminée(s)")
                              .arg(aFabriquer).arg(enAttente).arg(aLivrer).arg(dt3(chiffre)).arg(terminees));
    m_infoVentes->setToolTip(QString("Ventes terminées (facture faite) : bouton « Historique »<br>Lien téléphone : %1")
                                 .arg(serveur.estPublic() ? QString("Internet")
                                                          : serveur.tunnelEnDemarrage() ? QString("démarrage…") : QString("Wi-Fi seulement")));
}

// -----------------------------------------------------------------------------
//  Page d'un document de la vente (bon de commande, bon de livraison) : aperçu, impression, e-mail
// -----------------------------------------------------------------------------
void MainWindow::ouvrirDocumentVente(const QString &type, const QString &idCommande)
{
    Commande c;
    if (!c.chercher(idCommande)) {
        Dialogue::message(this, "Vente", "Commande introuvable.", "alerte");
        return;
    }
    const bool bl = type == "bl";
    const QString titre = bl ? "Bon de livraison " + c.getNumLivraison() : "Bon de commande " + idCommande;
    QDialog impression(this);
    QFrame *page = preparerDialogue(impression, titre, 1240, 880, this);
    const CalculVente cv = DevisUi::calculCommande(idCommande);
    auto *calcul = new QLabel(DevisUi::calculTexteRiche(cv.lignes, cv.brut, cv.remise, cv.montantRemise, cv.total));
    calcul->setObjectName("infoImpression");
    calcul->setTextFormat(Qt::RichText);
    calcul->setWordWrap(true);
    const QString mail = Commande::emailClient(c.getIdClient());
    auto *btnMail = new QPushButton(mailValide(mail) ? QString("  Envoyer par e-mail") : QString("  Pas d'e-mail pour ce client"));
    btnMail->setObjectName("secondaire");
    btnMail->setIcon(DevisUi::iconeQt("mail", "#13878A"));
    btnMail->setCursor(Qt::PointingHandCursor);
    btnMail->setEnabled(mailValide(mail));
    btnMail->setToolTip(mail);
    QList<QWidget *> options = {calcul, btnMail};
    bool expedier = false;
    if (!bl && c.getStatut() == "Préparation" && !Fabrication::attend(idCommande)) {
        auto *btnExpedier = new QPushButton("  Expédier la commande");
        btnExpedier->setObjectName("secondaire");
        btnExpedier->setIcon(DevisUi::iconeQt("camion", "#13878A"));
        btnExpedier->setCursor(Qt::PointingHandCursor);
        btnExpedier->setToolTip("La commande part (« En cours ») : l'étape « Bon de livraison » s'ouvre");
        connect(btnExpedier, &QPushButton::clicked, &impression, [&] {
            expedier = true;
            impression.reject();
        });
        options << btnExpedier;
    }
    connect(btnMail, &QPushButton::clicked, &impression, [this, type, idCommande] { envoyerDocumentVente(type, idCommande); });
    auto creer = [type, idCommande, titre, c](QString *resume) -> std::shared_ptr<DocumentImprimable> {
        *resume = QString("<b>%1</b><br>%2 · %3").arg(titre, c.getClient().toHtmlEscaped(), c.getStatut());
        return std::make_shared<DocumentCommande>(type, idCommande);
    };
    pageImpression(page, titre, c.getClient() + " · aperçu, PDF / PNG / imprimante, envoi par e-mail", idCommande, options,
                   creer, (bl ? "bon_livraison_" : "bon_commande_") + idCommande, [&impression]() { impression.accept(); });
    impression.exec();
    if (expedier) changerStatutCommande(idCommande, "En cours");
}

void MainWindow::envoyerDocumentVente(const QString &type, const QString &idCommande, bool automatique, int attente)
{
    // adresse internet en train de démarrer : on l'attend pour que le lien de suivi marche sur le téléphone
    if (ServeurSuivi::instance().tunnelEnDemarrage() && attente < 25) {
        QTimer::singleShot(1000, this, [this, type, idCommande, automatique, attente] {
            envoyerDocumentVente(type, idCommande, automatique, attente + 1);
        });
        return;
    }
    Commande c;
    if (!c.chercher(idCommande)) return;
    const bool bl = type == "bl";
    const QString nom = bl ? c.getNumLivraison() : idCommande;
    const QString document = bl ? "Bon de livraison " + nom : "Bon de commande " + nom;
    auto notifier = [this, idCommande](const QString &titre, const QString &message, const QString &categorie) {
        if (!m_centreNotifs) return;
        NotificationApp n;
        n.cle = "doc-" + idCommande + "-" + QString::number(QDateTime::currentMSecsSinceEpoch());
        n.categorie = categorie;
        n.titre = titre;
        n.message = message;
        n.module = "commandes";
        n.cible = idCommande;
        m_centreNotifs->ajouter(n);
    };
    const QString mail = Commande::emailClient(c.getIdClient());
    if (!mailValide(mail)) {
        if (automatique)
            notifier(document + " prêt", QString("%1 n'a pas d'e-mail : imprimez-le depuis l'onglet Ventes").arg(c.getClient()), "commande");
        else
            Dialogue::message(this, "E-mail non envoyé", QString("%1 n'a pas d'adresse e-mail valide.").arg(c.getClient()), "alerte");
        return;
    }
    const QString pdf = DevisUi::dossierDocuments("documents") + QString("/%1_%2.pdf").arg(bl ? "bon_livraison" : "bon_commande", nom);
    QString err;
    if (!DocumentCommande(type, idCommande).exporterPdf(pdf, 1, &err)) {
        if (automatique) notifier(document + " non envoyé", err, "alerte");
        else Dialogue::message(this, "E-mail non envoyé", err, "alerte");
        return;
    }
    const QString client = c.getClient();
    MailLivraison::envoyerMessage(this, mail, "Dar el San3aa : " + document.left(1).toLower() + document.mid(1),
                                  DevisUi::corpsMailDocument(type, c), pdf, QFileInfo(pdf).fileName(), DevisUi::iconesMail(),
                                  [this, document, client, mail, idCommande, automatique, notifier](bool ok, const QString &erreur) {
        if (!ok) {
            notifier(document + " non envoyé", QString("%1 (%2) : %3").arg(client, mail, erreur), "alerte");
            if (!automatique)
                Dialogue::message(this, "E-mail non envoyé", QString("%1 n'a pas pu être envoyé à %2 :<br>%3")
                                                                  .arg(document, mail, erreur.toHtmlEscaped()), "alerte");
            return;
        }
        Commande::journaliser(idCommande, "Livraison", QString("%1 envoyé par e-mail (%2)%3")
                                                           .arg(document, mail, automatique ? QString(", automatiquement") : QString()));
        notifier(document + " envoyé", QString("%1 l'a reçu par e-mail (%2)%3")
                                           .arg(client, mail, automatique ? QString(" · envoi automatique") : QString()), "commande");
    });
}

// -----------------------------------------------------------------------------
//  LIEN POUR LE TÉLÉPHONE : le QR code et les boutons des e-mails ouvrent une page servie par CE PC.
//   - téléphone en 4G / autre Wi-Fi : il faut l'adresse internet (cloudflared, tunnel gratuit de Cloudflare)
//   - téléphone sur le même Wi-Fi : le pare-feu Windows doit laisser entrer le port du serveur
// -----------------------------------------------------------------------------
void MainWindow::configurerLienTelephone()
{
    QDialog f(this);
    QFrame *page = preparerDialogue(f, "Lien pour le téléphone du client", 820, 620, this);
    auto *carte = creerCarte("État des liens");
    auto *etat = new QLabel;
    etat->setObjectName("texte");
    etat->setTextFormat(Qt::RichText);
    etat->setWordWrap(true);
    etat->setTextInteractionFlags(Qt::TextSelectableByMouse);
    corpsCarte(carte)->addWidget(etat);
    auto *aide = new QLabel(
        "Le QR code du devis et les boutons des e-mails (Confirmer, Suivre ma commande) ouvrent une page servie par ce PC.<br>"
        "<b>Téléphone en 4G ou sur un autre Wi-Fi</b> : il faut l'<b>adresse Internet</b> (tunnel gratuit de Cloudflare, "
        "cloudflared.exe à côté de l'application). Elle change à chaque démarrage de l'application : renvoyez les devis "
        "envoyés avant. Pour une adresse fixe, écrivez-la dans <b>suivi_url.txt</b>.<br>"
        "<b>Téléphone sur le Wi-Fi de la boutique</b> : le pare-feu Windows doit laisser entrer le port du serveur "
        "(certains Wi-Fi publics ou d'école bloquent quand même les échanges entre appareils : utilisez alors l'adresse Internet).");
    aide->setObjectName("infoImpression");
    aide->setTextFormat(Qt::RichText);
    aide->setWordWrap(true);
    corpsCarte(carte)->addWidget(aide);
    auto *progression = new QLabel;
    progression->setObjectName("infoCarte");
    corpsCarte(carte)->addWidget(progression);

    auto *contenu = new QWidget;
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(28, 20, 24, 20);
    pile->addWidget(carte);
    pile->addStretch();
    auto *btnFermer = creerBouton("Fermer", "annulerBas");
    auto *btnPareFeu = creerBouton("Autoriser le pare-feu", "annulerBas");
    auto *btnTester = creerBouton("Ouvrir le lien", "annulerBas");
    auto *btnInternet = creerBouton("Activer l'adresse Internet", "enregistrerBas");
    auto *valeur = new QLabel;
    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(creerEntete("Lien pour le téléphone", "QR code et boutons des e-mails sur le téléphone du client", QString()));
    principal->addWidget(creerDefilement(contenu), 1);
    principal->addWidget(creerBarreBas("LIEN ACTUEL", valeur, {btnFermer, btnPareFeu, btnTester, btnInternet}));
    connect(btnFermer, &QPushButton::clicked, &f, &QDialog::accept);

    auto pareFeu = std::make_shared<bool>(ServeurSuivi::pareFeuAutorise());
    auto maj = [=]() {
        ServeurSuivi &s = ServeurSuivi::instance();
        const QString local = s.actif() ? QString("http://%1:%2").arg(s.adresse()).arg(s.port()) : QString();
        QString t = QString("<b>Serveur de suivi</b> : %1<br>")
                        .arg(s.actif() ? QString("<span style='color:#13878A;'>actif</span> · %1 (Wi-Fi de la boutique)").arg(local)
                                       : QString("<span style='color:#B4432F;'>arrêté</span> (pas de réseau Wi-Fi / Ethernet)"));
        t += QString("<b>Adresse Internet</b> : %1<br>")
                 .arg(s.estPublic() ? QString("<span style='color:#13878A;'>active</span> · %1").arg(s.urlPublique())
                      : s.tunnelEnDemarrage() ? QString("<span style='color:#C2861E;'>démarrage en cours…</span>")
                      : ServeurSuivi::cheminTunnel().isEmpty() ? QString("<span style='color:#B4432F;'>inactive</span> · "
                                                                         "cloudflared.exe absent")
                                                               : QString("<span style='color:#B4432F;'>inactive</span>"));
        t += QString("<b>Pare-feu Windows</b> : %1").arg(*pareFeu ? QString("<span style='color:#13878A;'>autorisé</span>")
                                                                  : QString("<span style='color:#B4432F;'>pas de règle</span> "
                                                                            "(les téléphones du Wi-Fi peuvent être bloqués)"));
        etat->setText(t);
        valeur->setText(s.estPublic() ? QString("Internet") : s.actif() ? QString("Wi-Fi seulement") : QString("aucun"));
        btnInternet->setEnabled(s.actif() && !s.estPublic() && !s.tunnelEnDemarrage());
        btnPareFeu->setEnabled(!*pareFeu);
    };
    auto *minuteur = new QTimer(&f);
    connect(minuteur, &QTimer::timeout, &f, maj);
    minuteur->start(1000);
    maj();

    connect(btnPareFeu, &QPushButton::clicked, &f, [=]() {
        ServeurSuivi::autoriserPareFeu();      // Windows demande la confirmation (administrateur)
        progression->setText("Confirmez dans la fenêtre de Windows (droits d'administrateur)...");
        QTimer::singleShot(6000, progression, [=] {
            *pareFeu = ServeurSuivi::pareFeuAutorise();
            progression->setText(*pareFeu ? QString("Pare-feu : règle ajoutée.") : QString("Pare-feu : la règle n'a pas été ajoutée."));
        });
    });
    connect(btnTester, &QPushButton::clicked, &f, [] {
        const ServeurSuivi &s = ServeurSuivi::instance();
        const QString url = s.estPublic() ? s.urlPublique() + "/s/test" : QString("http://%1:%2/s/test").arg(s.adresse()).arg(s.port());
        QDesktopServices::openUrl(QUrl(url));  // page « lien invalide » : le serveur répond, le lien marche
    });
    connect(btnInternet, &QPushButton::clicked, &f, [=, &f]() {
        if (!ServeurSuivi::cheminTunnel().isEmpty()) {
            ServeurSuivi::instance().activerTunnel();
            progression->setText("Démarrage du tunnel : l'adresse arrive dans quelques secondes...");
            return;
        }
#ifdef Q_OS_WIN
        if (!Dialogue::confirmer(&f, "Adresse Internet",
                                  "Télécharger <b>cloudflared.exe</b> (programme officiel de Cloudflare, environ 60 Mo, depuis "
                                  "github.com/cloudflare/cloudflared) à côté de l'application, puis le lancer ?",
                                  "Télécharger"))
            return;
        auto *reseau = new QNetworkAccessManager(&f);
        QNetworkRequest req(QUrl("https://github.com/cloudflare/cloudflared/releases/latest/download/cloudflared-windows-amd64.exe"));
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reponse = reseau->get(req);
        btnInternet->setEnabled(false);
        connect(reponse, &QNetworkReply::downloadProgress, progression, [progression](qint64 recu, qint64 total) {
            progression->setText(total > 0 ? QString("Téléchargement de cloudflared.exe : %1 %").arg(recu * 100 / total)
                                           : QString("Téléchargement de cloudflared.exe : %1 Mo").arg(recu / 1048576));
        });
        connect(reponse, &QNetworkReply::finished, progression, [reponse, progression]() {
            reponse->deleteLater();
            if (reponse->error() != QNetworkReply::NoError) {
                progression->setText("Téléchargement impossible : " + reponse->errorString());
                return;
            }
            const QString chemin = QCoreApplication::applicationDirPath() + "/cloudflared.exe";
            QFile fichier(chemin + ".part");
            if (!fichier.open(QIODevice::WriteOnly) || fichier.write(reponse->readAll()) <= 0) {
                progression->setText("Impossible d'écrire " + QDir::toNativeSeparators(chemin));
                return;
            }
            fichier.close();
            QFile::remove(chemin);
            QFile::rename(chemin + ".part", chemin);
            progression->setText("cloudflared.exe installé : démarrage du tunnel...");
            ServeurSuivi::instance().activerTunnel();
        });
#else
        progression->setText("Placez cloudflared à côté de l'application, puis réessayez.");
#endif
    });
    styleFusion(page);
    f.exec();
    if (m_modeVentes) afficherVentes();
}

// #############################################################################
//  OUTILS PARTAGÉS (module Fournisseurs : achats présentés comme les ventes)
// #############################################################################
namespace DevisUi {
void enTeteDocument(QPainter &p, const QString &titre, const QString &ligne2, const QString &ligne3) { enTete(p, titre, ligne2, ligne3); }
void cadreDocument(QPainter &p, const QRectF &r, const QString &titre, const QStringList &lignes, bool premiereEnGras)
{
    cadreTexte(p, r, titre, lignes, premiereEnGras);
}
void piedDocument(QPainter &p, const QString &texte, int page, int pages) { piedDePage(p, texte, page, pages); }
QPushButton *etapeVente(const QString &texte, const QString &style, const QString &icone, const QString &aide)
{
    return etape(texte, style, icone, aide);
}
QString styleOnglet(bool actif) { return ::styleOnglet(actif); }
QString gabaritMail(const char *cidIcone, const QString &titre, const QString &corps) { return gabarit(cidIcone, titre, corps); }
QString boutonMail(const QString &lien, const QString &texte, const char *cid, bool plein, const QString &couleur)
{
    return bouton(lien, texte, cid, plein, couleur);
}
QString montant(double v) { return dt3(v); }
bool emailValide(const QString &email) { return mailValide(email); }
} // namespace DevisUi

// =============================================================================
//  FACTURE D'AVOIR (A4) : en-tête, émetteur / client, paquets rendus, HT / TVA / TTC,
//  somme en lettres, remboursement, cachet. Données préparées par MainWindow::etablirAvoir.
// =============================================================================
void AvoirImprimable::dessinerPage(QPainter &p, int) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);
    const qreal marge = 60, largeur = LARGEUR - 2 * marge;
    const QColor ORANGE("#E2712B");

    enTete(p, "Facture d'avoir", "Dar el san3aa  ·  annule tout ou partie d'une facture",
           QString("N° %1   ·   le %2   ·   facture %3%4   ·   commande %5")
               .arg(numero, date.toString("dd/MM/yyyy"), numFacture,
                    dateFacture.isValid() ? " du " + dateFacture.toString("dd/MM/yyyy") : QString(), idCommande));

    qreal y = 256;
    const qreal lc = (largeur - 30) / 2;
    cadreTexte(p, QRectF(marge, y, lc, 176), "Émetteur",
               {Entreprise::RAISON_SOCIALE, Entreprise::ADRESSE,
                "MF : " + Entreprise::MATRICULE + "  ·  RNE : " + Entreprise::RNE}, true);
    QStringList ligne2;
    if (!telephone.isEmpty()) ligne2 << "Tél. " + telephone;
    if (!adresse.isEmpty()) ligne2 << adresse;
    cadreTexte(p, QRectF(marge + lc + 30, y, lc, 176), "Client",
               {client, ligne2.isEmpty() ? QString("—") : ligne2.join("  ·  "),
                mfClient.isEmpty() ? QString("MF : — (client particulier)") : "MF : " + mfClient}, true);
    y += 176 + 26;

    // motif (bandeau orange clair)
    {
        QPainterPath b;
        b.addRoundedRect(QRectF(marge, y, largeur, 64), 12, 12);
        p.fillPath(b, QColor("#FBEBDD"));
        p.setPen(ORANGE);
        p.setFont(police(16, true));
        Langue::drawText(p, QRectF(marge + 20, y, 120, 64), Qt::AlignLeft | Qt::AlignVCenter, "MOTIF");
        p.setPen(TEXTE);
        p.setFont(police(18));
        Langue::drawText(p, QRectF(marge + 130, y, largeur - 150, 64), Qt::AlignLeft | Qt::AlignVCenter,
                         couper(p, motif, largeur - 150));
        y += 64 + 26;
    }

    // tableau des paquets rendus (ou une ligne « montant »)
    const qreal lPaquets = 140, lPrix = 220, lMontant = 230, lDesig = largeur - lPaquets - lPrix - lMontant;
    const qreal xPaquets = marge + lDesig, xPrix = xPaquets + lPaquets, xMontant = xPrix + lPrix;
    const qreal hl = 44, hr = 58;
    QPainterPath entete;
    entete.addRoundedRect(QRectF(marge, y, largeur, hl), 10, 10);
    p.fillPath(entete, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(16, true));
    Langue::drawText(p, QRectF(marge + 18, y, lDesig - 18, hl), Qt::AlignLeft | Qt::AlignVCenter, "Désignation");
    Langue::drawText(p, QRectF(xPaquets, y, lPaquets, hl), Qt::AlignCenter, "Paquets rendus");
    Langue::drawText(p, QRectF(xPrix, y, lPrix - 16, hl), Qt::AlignRight | Qt::AlignVCenter, "Prix paquet HT");
    Langue::drawText(p, QRectF(xMontant, y, lMontant - 16, hl), Qt::AlignRight | Qt::AlignVCenter, "Montant HT");
    y += hl;
    auto rangee = [&](int i, const QString &desig, const QString &paquets, const QString &prix, const QString &mt) {
        if (i % 2) p.fillRect(QRectF(marge, y, largeur, hr), FOND);
        p.setPen(TEXTE);
        p.setFont(police(18, true));
        Langue::drawText(p, QRectF(marge + 18, y, lDesig - 24, hr), Qt::AlignLeft | Qt::AlignVCenter, couper(p, desig, lDesig - 24));
        p.setPen(TEAL);
        p.setFont(police(19, true));
        Langue::drawText(p, QRectF(xPaquets, y, lPaquets, hr), Qt::AlignCenter, paquets);
        p.setPen(TEXTE);
        p.setFont(police(17));
        Langue::drawText(p, QRectF(xPrix, y, lPrix - 16, hr), Qt::AlignRight | Qt::AlignVCenter, prix);
        p.setFont(police(17, true));
        Langue::drawText(p, QRectF(xMontant, y, lMontant - 16, hr), Qt::AlignRight | Qt::AlignVCenter, mt);
        y += hr;
    };
    if (lignes.isEmpty())
        rangee(0, motif, "—", "—", dt(ht));
    for (int i = 0; i < lignes.size() && y < 1100; ++i)
        rangee(i, lignes[i].produit, QString::number(lignes[i].paquets), dt(lignes[i].prixHt), dt(lignes[i].prixHt * lignes[i].paquets));
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(marge, y), QPointF(marge + largeur, y));
    y += 30;

    // totaux (à droite) et cachet (à gauche)
    const qreal lr = 470, xr = LARGEUR - marge - lr;
    qreal yr = y;
    auto ligne = [&](const QString &etiquette, const QString &valeur) {
        p.setPen(GRIS);
        p.setFont(police(19));
        Langue::drawText(p, QRectF(xr, yr, 260, 34), Qt::AlignLeft | Qt::AlignVCenter, etiquette);
        p.setPen(TEXTE);
        p.setFont(police(20, true));
        Langue::drawText(p, QRectF(xr + 200, yr, lr - 200, 34), Qt::AlignRight | Qt::AlignVCenter, valeur);
        yr += 38;
    };
    const double tva = ht * Produit::TAUX_TVA, ttc = ht + tva;
    ligne("Facture d'origine HT", dt(totalFactureHt));
    ligne("Total de l'avoir HT", dt(ht));
    ligne(QString("TVA %1 %").arg(qRound(Produit::TAUX_TVA * 100)), dt(tva));
    yr += 6;
    QPainterPath total;
    total.addRoundedRect(QRectF(xr, yr, lr, 74), 14, 14);
    p.fillPath(total, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(19, true));
    Langue::drawText(p, QRectF(xr + 20, yr, 220, 74), Qt::AlignLeft | Qt::AlignVCenter, "Net de l'avoir TTC");
    p.setFont(police(30, true));
    Langue::drawText(p, QRectF(xr + 200, yr, lr - 220, 74), Qt::AlignRight | Qt::AlignVCenter, dt(ttc));
    yr += 90;
    DevisUi::dessinerCachet(p, QPointF(marge + 130, y + 120), 110, "AVOIR", QDateTime::currentDateTime());

    // remboursement + somme en lettres
    qreal yb = qMax(yr, y + 260) + 10;
    {
        QPainterPath b;
        b.addRoundedRect(QRectF(marge, yb, largeur, 96), 12, 12);
        p.fillPath(b, QColor("#E4EFEA"));
        p.setPen(TEAL);
        p.setFont(police(16, true));
        Langue::drawText(p, QRectF(marge + 20, yb + 10, largeur - 40, 30), Qt::AlignLeft | Qt::AlignVCenter, "REMBOURSEMENT");
        p.setPen(TEXTE);
        p.setFont(police(20, true));
        Langue::drawText(p, QRectF(marge + 20, yb + 42, largeur - 40, 40), Qt::AlignLeft | Qt::AlignVCenter,
                         couper(p, remboursement + (remisEnStock ? QString("   ·   paquets rendus remis en stock") : QString()),
                                largeur - 40));
        yb += 96 + 24;
    }
    p.setPen(TEXTE);
    p.setFont(police(17, true));
    Langue::drawText(p, QRectF(marge, yb, largeur, 30), Qt::AlignLeft | Qt::AlignVCenter,
                     couper(p, "Arrêté le présent avoir à la somme de : " + montantEnLettres(ttc) + " TTC.", largeur));
    p.setPen(GRIS);
    p.setFont(police(15));
    Langue::drawText(p, QRectF(marge, yb + 34, largeur, 28), Qt::AlignLeft | Qt::AlignVCenter,
                     couper(p, QString("Cet avoir annule %1 la facture %2. Le timbre fiscal de la facture n'est pas remboursable.")
                                   .arg(qAbs(ht - totalFactureHt) < 0.001 ? "totalement" : "partiellement", numFacture), largeur));
    piedDePage(p, couper(p, QString("Avoir %1 · %2").arg(numero, Entreprise::mentionsLegales()), largeur - 200), 0, 1);
    p.restore();
}
#endif // AVEC_COMMANDE

