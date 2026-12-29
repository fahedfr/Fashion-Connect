// =============================================================================
//  MODULE PRODUIT - ESSAYAGE VIRTUEL (partie MÉTIER) : voir essayage.h
//  Pas de SQL ici : les articles sont lus par la classe Produit (Produit::lister / charger).
// =============================================================================
#include "essayage.h"
#ifdef AVEC_VISAGE
#include "visage.h"
#endif
#include "clientgradio.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

namespace {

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
    if (contientUn(t, {"ensemble", "tailleur pantalon", "costume"}))
        return Zone::Ensemble;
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
    case Zone::Ensemble: return "Ensemble";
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
//  CLÉ D'UNE PHOTO (cache) ET FICHIERS
// =============================================================================
QString Essayage::cle(const Morphologie &m, const QList<Piece> &tenue, Vue vue)
{
    QStringList parties = {m.genre, m.haut.libelle, m.bas.libelle, QString::number(int(vue)),
                           QString(MoteurLocal::disponible() ? "local%1" : "gratuit%1").arg(decalageMannequin(m, vue))};
    if (MoteurLocal::disponible())   // moteur amélioré : les anciennes photos sont refaites
        parties << QFileInfo(MoteurLocal::dossier() + "/moteur.py").lastModified().toString(Qt::ISODate);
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

QString Essayage::jeton() { return reglages().value("jetonHf").toString().trimmed(); }
void Essayage::setJeton(const QString &jeton) { reglages().setValue("jetonHf", jeton.trimmed()); }

// ---------- Mannequin (service gratuit) ----------
namespace {
QString idCorps(const Essayage::Morphologie &m, Essayage::Vue vue)
{
    return QString("%1_%2_%3_%4").arg(m.genre, m.haut.libelle, m.bas.libelle).arg(int(vue));
}
} // namespace

int Essayage::decalageMannequin(const Morphologie &m, Vue vue)
{
    if (!MoteurLocal::mannequin(m.genre, vue).isEmpty())
        return 0;   // mannequin déjà sur ce PC : jamais de création en ligne, donc jamais de quota
    return reglages().value("mannequin/" + idCorps(m, vue), 0).toInt();
}

void Essayage::changerMannequin(const Morphologie &m, Vue vue)
{
    reglages().setValue("mannequin/" + idCorps(m, vue), decalageMannequin(m, vue) + 1);
}

QString Essayage::cleMannequin(const Morphologie &m, Vue vue)
{
    const bool local = decalageMannequin(m, vue) == 0 && !MoteurLocal::mannequin(m.genre, vue).isEmpty();
    return QString(local ? "mannequin_pc_%1_%2" : "mannequin_%1_%2").arg(QString(QCryptographicHash::hash(idCorps(m, vue).toUtf8(),
                                                                          QCryptographicHash::Sha1).toHex().left(12)))
        .arg(decalageMannequin(m, vue));
}

QString Essayage::consigneMannequin(const Morphologie &m, Vue vue)
{
    // le visage est gardé ici (les IA d'essayage s'en servent pour placer le corps) : il est retiré à la fin.
    // Bras décollés du corps et mains visibles : les vêtements se posent bien mieux.
    const bool homme = m.genre == "Homme";
    const QString angle = vue == Vue::Face ? "front view, facing the camera"
                        : vue == Vue::TroisQuarts ? "front three-quarter view, chest and face visible, body turned about 30 degrees"
                                                  : "back view, seen from behind, back of the head visible";
    return QString("Professional e-commerce catalogue photograph, photorealistic. Full-body photo of an adult %1 fashion model, "
                   "about 30 years old, %2, %3, standing straight in a neutral pose, both arms hanging relaxed and slightly away "
                   "from the body, open hands visible beside the thighs, legs straight and slightly apart. Realistic natural body: "
                   "height %4 cm, chest %5 cm, waist %6 cm, hips %7 cm. Wearing a plain fitted white crew-neck t-shirt, straight "
                   "plain white trousers and simple white sneakers. The whole body is visible from head to feet, centred, with space "
                   "above the head and below the feet. Seamless light grey studio background, soft even studio light, sharp focus, "
                   "natural skin, real fabric, no props, no text, no logo, no watermark.")
        .arg(homme ? "man" : "woman", homme ? "short neat hair" : "hair tied back in a low bun", angle)
        .arg(qRound(m.stature)).arg(qRound(m.poitrine())).arg(qRound(m.tourTaille())).arg(qRound(m.hanches()));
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
//  APPEL DE L'IA : celle de ce PC, sinon les IA gratuites de Hugging Face
// =============================================================================
GenerateurEssayage::GenerateurEssayage(QObject *parent) : QObject(parent)
{
    m_reseau = new QNetworkAccessManager(this);
    m_gradio = new ClientGradio(m_reseau, this);
}

bool GenerateurEssayage::enCours() const { return m_local || m_gradio->enCours(); }

void GenerateurEssayage::annuler()
{
    m_gradio->annuler();
    if (m_local) {
        m_local = false;
        ++m_tour;
        MoteurLocal::instance().annuler();
    }
}

void GenerateurEssayage::generer(const QString &cle, const QList<QImage> &references,
                                 const QList<Essayage::Zone> &zones, const Essayage::Morphologie &corps,
                                 Essayage::Vue vue, const QStringList &clesEtapes, bool refaire)
{
    annuler();   // la dernière demande gagne
    ++m_tour;
    genererGratuit(cle, references, zones, corps, vue, clesEtapes, refaire);
}

// =============================================================================
//  SERVICE GRATUIT : IA open source sur Hugging Face (voir clientgradio.h)
//   1) le mannequin (FLUX.1 schnell), gardé en cache pour ce corps et cette vue ;
//   2) un article après l'autre (bas -> robe -> haut -> veste), chacun posé sur la photo précédente ;
//      pour chaque article, plusieurs IA sont essayées dans l'ordre (la première qui répond gagne).
// =============================================================================
namespace {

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
    const bool robe = z == Essayage::Zone::Robe || z == Essayage::Zone::Longue || z == Essayage::Zone::Ensemble;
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
    m_gradio->setJeton(Essayage::jeton());
    const int graine = refaire ? int(QRandomGenerator::global()->bounded(2000000000)) : Essayage::graine(corps, vue);

    // reprise : la plus longue étape déjà en cache (« Refaire » : la dernière est refaite)
    const int derniere = refaire ? clesEtapes.size() - 2 : clesEtapes.size() - 1;
    for (int i = qMin(derniere, int(references.size()) - 1); i >= 0; --i) {
        const QImage img = Essayage::lireCache(clesEtapes[i] + "_brut");
        if (img.isNull())
            continue;
        if (i + 1 >= references.size()) {
            if (MoteurLocal::disponible())
                etapeLocale(cle, references, zones, corps, vue, clesEtapes, -1, img, graine);
            else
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
        if (references.isEmpty() && MoteurLocal::disponible())
            etapeLocale(cle, references, zones, corps, vue, clesEtapes, -1, mannequin, graine);
        else if (references.isEmpty())
            emit termine(cle, Essayage::sansVisage(mannequin));
        else
            etapeGratuite(cle, references, zones, corps, vue, clesEtapes, 0, mannequin, 0, graine, {});
        return;
    }
    const int tour = m_tour;
    const QString base = Essayage::decalageMannequin(corps, vue) == 0 ? MoteurLocal::mannequin(corps.genre, vue) : QString();
    if (!base.isEmpty()) {   // même personne pour toutes les tailles : la silhouette suit les mesures choisies
        const Essayage::Morphologie m = Essayage::morphologie(corps.genre, "M", Essayage::pantalonPourHaut(corps.genre, "M"));
        const QJsonObject mesures{{"poitrine", corps.poitrine() / m.poitrine()}, {"taille", corps.tourTaille() / m.tourTaille()},
                                  {"hanches", corps.hanches() / m.hanches()}};
        m_local = true;
        emit avancement(cle, MoteurLocal::instance().pret() ? "Création du mannequin…" : "Préparation de l'IA…");
        MoteurLocal::instance().demander({{"corps", mesures}, {"final", references.isEmpty()}}, QImage(base), QImage(), {},
                                         [=](const QImage &photo, const QImage &entiere, const QString &erreur) {
            if (tour != m_tour)
                return;
            m_local = false;
            if (entiere.isNull()) {
                emit echec(cle, "L'IA installée sur ce PC n'a pas pu faire la photo. Cliquez encore sur l'article pour "
                                "passer par l'IA gratuite en ligne. (" + erreur + ")");
                return;
            }
            Essayage::ecrireCache(cleM, entiere);
            if (references.isEmpty())
                emit termine(cle, photo);
            else
                etapeLocale(cle, references, zones, corps, vue, clesEtapes, 0, entiere, graine);
        });
        return;
    }
    // premier mannequin de ce genre et de cette vue : créé une fois en taille M, puis gardé avec l'IA de ce PC
    const bool nouvelleBase = MoteurLocal::disponible() && Essayage::decalageMannequin(corps, vue) == 0;
    const Essayage::Morphologie modele = nouvelleBase
        ? Essayage::morphologie(corps.genre, "M", Essayage::pantalonPourHaut(corps.genre, "M")) : corps;
    emit avancement(cle, nouvelleBase ? "Premier mannequin de ce type : création en ligne…" : "Création du mannequin…");
    const QJsonArray donnees{Essayage::consigneMannequin(modele, vue), Essayage::graine(modele, vue), false, 768, 1024, 4};
    m_gradio->appeler(hote(HOTE_FLUX), "infer", donnees, {}, [=](const QImage &img, const QString &erreur) {
        if (tour != m_tour)
            return;
        if (img.isNull()) {
            emit echec(cle, messageGratuit({"mannequin : " + erreur},
                                           !Essayage::jeton().isEmpty()));
            return;
        }
        if (nouvelleBase && MoteurLocal::enregistrerMannequin(corps.genre, vue, img)) {
            genererGratuit(cle, references, zones, corps, vue, clesEtapes, refaire);
            return;
        }
        Essayage::ecrireCache(cleM, img);
        if (references.isEmpty() && MoteurLocal::disponible())
            etapeLocale(cle, references, zones, corps, vue, clesEtapes, -1, img, graine);
        else if (references.isEmpty())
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
    if (essai == 0 && erreurs.isEmpty() && MoteurLocal::disponible()) {
        etapeLocale(cle, references, zones, corps, vue, clesEtapes, etape, precedente, graine);
        return;
    }
    const Essayage::Zone zone = zones.value(etape, Essayage::Zone::Haut);
    const QList<IaEssayage> ias = iasPour(zone, graine);
    if (essai >= ias.size()) {   // toutes les IA gratuites ont échoué pour cet article
        emit echec(cle, messageGratuit(erreurs, !Essayage::jeton().isEmpty()));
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

// Un article posé par l'IA de ce PC ; en cas de panne, l'IA gratuite en ligne prend le relais
void GenerateurEssayage::etapeLocale(const QString &cle, const QList<QImage> &references,
                                     const QList<Essayage::Zone> &zones, const Essayage::Morphologie &corps,
                                     Essayage::Vue vue, const QStringList &clesEtapes, int etape,
                                     const QImage &precedente, int graine)
{
    using Zone = Essayage::Zone;
    const bool derniere = etape < 0 || etape + 1 >= references.size();
    QJsonObject demande{{"graine", graine}, {"final", derniere}};
    QImage article;
    if (etape >= 0) {
        article = references[etape];
        const Zone z = zones.value(etape, Zone::Haut);
        const bool longue = z == Zone::Dessus && article.height() > article.width() * 1.4;   // trench, manteau long
        demande["zone"] = z == Zone::Ensemble ? "ensemble" : Essayage::zoneBas(z) ? "bottoms"
                        : z == Zone::Robe || z == Zone::Longue || longue ? "one-pieces" : "tops";
        demande["droit"] = z == Zone::Short;                                      // rien à élargir
        demande["masque"] = z == Zone::Jupe || z == Zone::Short || z == Zone::Robe || z == Zone::Longue || longue;
        demande["manteau"] = longue;                                              // porté par-dessus le bas déjà choisi
    }
    const QString titre = etape < 0 ? QString("Finition de la photo")
                        : references.size() > 1 ? QString("Habillage : article %1 sur %2").arg(etape + 1).arg(references.size())
                                                : QString("Habillage en cours");
    const int tour = m_tour;
    m_local = true;
    emit avancement(cle, MoteurLocal::instance().pret() ? titre + "…" : QString("Préparation de l'IA…"));
    MoteurLocal::instance().demander(demande, precedente, article, [=](int pourcent) {
        if (tour == m_tour)
            emit avancement(cle, QString("%1 · %2 %").arg(titre).arg(pourcent));
    }, [=](const QImage &photo, const QImage &entiere, const QString &erreur) {
        if (tour != m_tour)
            return;
        m_local = false;
        if (entiere.isNull()) {
            if (etape < 0)
                emit termine(cle, Essayage::sansVisage(precedente));
            else
                etapeGratuite(cle, references, zones, corps, vue, clesEtapes, etape, precedente, 0, graine,
                              {"IA de ce PC : " + erreur});
            return;
        }
        if (etape >= 0 && etape < clesEtapes.size())
            Essayage::ecrireCache(clesEtapes[etape] + "_brut", entiere);
        if (derniere) {
            emit termine(cle, photo);
            return;
        }
        emit progression(cle, etape + 1, references.size());
        etapeLocale(cle, references, zones, corps, vue, clesEtapes, etape + 1, entiere, graine);
    });
}

// =============================================================================
//  IA INSTALLÉE SUR CE PC
// =============================================================================
namespace { bool g_moteurEnPanne = false; }

MoteurLocal &MoteurLocal::instance()
{
    static MoteurLocal *m = new MoteurLocal(qApp);
    return *m;
}

MoteurLocal::MoteurLocal(QObject *parent) : QObject(parent)
{
    QDir cache(Essayage::dossierCache());   // restes d'un calcul interrompu par la fermeture de l'application
    for (const QString &f : cache.entryList({"pc_*.png"}, QDir::Files))
        cache.remove(f);
    for (const QString &d : cache.entryList({"3d_*_tmp"}, QDir::Dirs))
        QDir(cache.filePath(d)).removeRecursively();
    m_repos = new QTimer(this);
    m_repos->setSingleShot(true);
    m_repos->setInterval(4 * 60 * 1000);
    connect(m_repos, &QTimer::timeout, this, [this] {
        if (m_programme && m_attentes.isEmpty())
            m_programme->closeWriteChannel();   // moteur.py s'arrête tout seul
    });
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        if (!m_programme)
            return;
        m_programme->disconnect(this);
        m_programme->closeWriteChannel();
        if (!m_programme->waitForFinished(1200))
            m_programme->kill();
    });
}

QString MoteurLocal::dossier()
{
    static const QString trouve = [] {
        for (const QString &d : {QCoreApplication::applicationDirPath() + "/darsan3a_essayage_ia",
                                 QDir::homePath() + "/darsan3a_essayage_ia"})
            if (QFile::exists(d + "/moteur.py") && QFile::exists(d + "/venv/Scripts/python.exe")
                && QFile::exists(d + "/modeles/model.safetensors"))
                return d;
        return QString();
    }();
    return trouve;
}

bool MoteurLocal::disponible() { return !g_moteurEnPanne && !dossier().isEmpty(); }

namespace {
QString fichierMannequin(const QString &genre, Essayage::Vue vue)
{
    const char *noms[] = {"face", "34", "dos"};
    return QString("%1/mannequins/%2_%3.png").arg(MoteurLocal::dossier(), genre, noms[int(vue)]);
}
} // namespace

QString MoteurLocal::mannequin(const QString &genre, Essayage::Vue vue)
{
    const QString f = disponible() ? fichierMannequin(genre, vue) : QString();
    return QFile::exists(f) ? f : QString();
}

bool MoteurLocal::enregistrerMannequin(const QString &genre, Essayage::Vue vue, const QImage &photo)
{
    QDir().mkpath(dossier() + "/mannequins");
    return photo.save(fichierMannequin(genre, vue));
}

void MoteurLocal::preparer()
{
    m_repos->start();
    if (m_programme || !disponible())
        return;
    m_pret = false;
    m_programme = new QProcess(this);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("PYTHONUTF8", "1");
    m_programme->setProcessEnvironment(env);
    m_programme->setWorkingDirectory(dossier());
    m_programme->setStandardErrorFile(Essayage::dossierCache() + "/moteur.log");
    connect(m_programme, &QProcess::readyReadStandardOutput, this, &MoteurLocal::lire);
    connect(m_programme, &QProcess::finished, this, [this] {
        lire();
        m_programme->deleteLater();
        m_programme = nullptr;
        m_pret = false;
        if (!m_attentes.isEmpty())
            panne("l'IA s'est arrêtée");
    });
    connect(m_programme, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        m_programme->deleteLater();
        m_programme = nullptr;
        panne("l'IA n'a pas démarré");
    });
    m_programme->start(dossier() + "/venv/Scripts/python.exe", {"-u", dossier() + "/moteur.py"});
}

void MoteurLocal::panne(const QString &message)
{
    g_moteurEnPanne = true;   // la suite passe par l'IA en ligne jusqu'à la prochaine ouverture
    const QHash<int, Attente> l = std::exchange(m_attentes, {});
    for (const Attente &a : l)
        a.fin(QImage(), QImage(), message);
}

void MoteurLocal::demander(QJsonObject demande, const QImage &mannequin, const QImage &article,
                           const std::function<void(int)> &suivi, const Fin &fin)
{
    const int n = ++m_numero;
    const QString base = QString("%1/pc_%2").arg(Essayage::dossierCache()).arg(n);
    mannequin.save(base + "_corps.png");
    if (!article.isNull())
        article.save(base + "_article.png");
    demande["id"] = n;
    demande["mannequin"] = base + "_corps.png";
    demande["sortie"] = base + ".png";
    QJsonArray articles;
    if (!article.isNull())
        articles << QJsonObject{{"image", base + "_article.png"}, {"zone", demande.take("zone")},
                                {"droit", demande.take("droit")}, {"masque", demande.take("masque")},
                                {"manteau", demande.take("manteau")}};
    demande["articles"] = articles;
    m_attentes.insert(n, {suivi, fin, base});
    preparer();
    if (m_programme)
        m_programme->write(QJsonDocument(demande).toJson(QJsonDocument::Compact) + "\n");
}

bool MoteurLocal::tourDisponible()
{
    return disponible() && QFile::exists(dossier() + "/volume3d.py")
           && QFileInfo(dossier() + "/modeles3d/hunyuan3d-dit-v2-mv-turbo/model.fp16.safetensors").size() > 4900000000LL;
}

void MoteurLocal::demanderTour(const QImage &face, const QImage &dos, const QString &dossier, int graine,
                               const std::function<void(int)> &suivi, const std::function<void(const QString &)> &fin)
{
    const int n = ++m_numero;
    const QString base = QString("%1/pc_%2").arg(Essayage::dossierCache()).arg(n);
    face.save(base + "_corps.png");
    dos.save(base + "_article.png");
    m_attentes.insert(n, {suivi, [fin](const QImage &, const QImage &, const QString &erreur) { fin(erreur); }, base});
    preparer();
    if (m_programme)
        m_programme->write(QJsonDocument(QJsonObject{{"id", n}, {"action", "3d"}, {"face", base + "_corps.png"},
                                                     {"dos", base + "_article.png"}, {"sortie", dossier}, {"graine", graine}})
                               .toJson(QJsonDocument::Compact) + "\n");
}

void GenerateurEssayage::tour3d(const QString &dossier, const QImage &face, const QImage &dos, int graine)
{
    annuler();
    const int tour = m_tour;
    m_local = true;
    MoteurLocal::instance().demanderTour(face, dos, dossier, graine, [=](int pourcent) {
        if (tour == m_tour)
            emit avancement(dossier, QString("Vue 3D · %1 %").arg(pourcent));
    }, [=](const QString &erreur) {
        if (tour != m_tour)
            return;
        m_local = false;
        if (erreur.isEmpty())
            emit tourPret(dossier);
        else
            emit echec(dossier, "La vue 3D n'a pas pu être calculée : " + erreur);
    });
}

void MoteurLocal::annuler()
{
    m_attentes.clear();
    if (m_programme)
        m_programme->write(QJsonDocument(QJsonObject{{"annuler", m_numero}}).toJson(QJsonDocument::Compact) + "\n");
}

void MoteurLocal::lire()
{
    while (m_programme && m_programme->canReadLine()) {
        const QJsonObject o = QJsonDocument::fromJson(m_programme->readLine()).object();
        const QString etat = o["etat"].toString();
        const int n = o["id"].toInt();
        m_repos->start();
        if (etat == "pret") {
            m_pret = true;
        } else if (etat == "erreur" && n == 0) {
            panne(o["message"].toString().left(160));
            return;
        } else if (etat == "avance") {
            const auto a = m_attentes.constFind(n);
            const double articles = qMax(1, o["articles"].toInt());
            if (a != m_attentes.constEnd() && a->suivi)
                a->suivi(int(100 * (o["article"].toInt() - 1 + o["fait"].toDouble() / qMax(1, o["total"].toInt())) / articles));
        } else if (etat == "ok" || etat == "erreur") {
            const QString base = QString("%1/pc_%2").arg(Essayage::dossierCache()).arg(n);
            const QImage photo(base + ".png"), entiere(base + "_brut.png");
            for (const char *s : {".png", "_brut.png", "_corps.png", "_article.png"})
                QFile::remove(base + s);
            if (m_attentes.contains(n))
                m_attentes.take(n).fin(photo, etat == "ok" ? entiere : QImage(), o["message"].toString().left(160));
        }
    }
}
