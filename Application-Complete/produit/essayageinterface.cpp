// =============================================================================
//  MODULE PRODUIT - ESSAYAGE VIRTUEL (partie GRAPHIQUE) : voir essayageinterface.h
//  Aucune requête SQL ici : les articles sont lus par la classe Produit, le calcul est dans Essayage.
// =============================================================================
#include "essayageinterface.h"
#include "produitinterface.h"
#include "langue.h"

#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QFile>
#include <QDir>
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
#include <QRandomGenerator>
#include <QScreen>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QLocale>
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
    if (z == Essayage::Zone::Robe || z == Essayage::Zone::Longue || z == Essayage::Zone::Ensemble) return 2;   // haut + bas
    if (z == Essayage::Zone::Dessus) return 3;                                 // veste
    return 1;                                                                  // haut
}

// Fenêtre « Réglages IA » : l'IA utilisée (gratuite) et le jeton Hugging Face facultatif
void reglerIa(QWidget *parent)
{
    QDialog f(parent);
    QFrame *page = DevisUi::fenetreDocument(f, "Réglages de l'IA d'essayage", 620, 400, parent);
    auto *col = new QVBoxLayout(page);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(0);
    col->addWidget(creerEntete("Réglages IA", "Gratuit, sans carte bancaire", QString()));
    auto *corps = new QWidget;
    corps->setObjectName("contenuForm");
    auto *c = new QVBoxLayout(corps);
    c->setContentsMargins(28, 20, 28, 20);
    c->setSpacing(14);
    const bool surPc = MoteurLocal::disponible();
    auto *jeton = new QLineEdit(Essayage::jeton());
    jeton->setEchoMode(QLineEdit::Password);
    jeton->setPlaceholderText("Collez votre jeton (hf_…), facultatif mais conseillé");
    auto *aide = new QLabel;
    aide->setObjectName("texte");
    aide->setWordWrap(true);
    aide->setTextFormat(Qt::RichText);
    if (surPc)
        aide->setText("L'IA d'essayage FASHN VTON 1.5 (open source) est installée sur ce PC et utilise sa carte "
                      "graphique : <b>aucun paiement, aucun quota, pas besoin d'Internet</b>. Comptez environ "
                      "1 minute par article.<br><br>"
                      "Le jeton Hugging Face est facultatif : il ne sert que si l'IA de ce PC est en panne ou "
                      "pour créer un autre mannequin. L'application passe alors par la version en ligne.");
    else
        aide->setText("Aucun paiement, aucune carte bancaire. L'application utilise des IA d'essayage open source "
                      "(FASHN VTON 1.5, IDM-VTON, OOTDiffusion) hébergées gratuitement par Hugging Face. Si l'une "
                      "est saturée, la suivante prend le relais.<br><br>"
                      "Sans jeton : quelques photos par jour seulement. Avec un compte gratuit : environ "
                      "<b>10 à 15 photos par jour</b>.<br>"
                      "1. Créez un compte gratuit sur <b>huggingface.co</b> et confirmez votre e-mail.<br>"
                      "2. Bouton « Obtenir une clé » : <b>Create new token</b>, type <b>Read</b>.<br>"
                      "3. Copiez le jeton (hf_…) et collez-le ici. Il reste sur ce PC, jamais dans le code.<br><br>"
                      "Chaque photo est gardée : une tenue déjà faite ne compte plus dans le quota.");
    c->addWidget(aide);
    c->addWidget(creerChamp("Jeton Hugging Face (gratuit)", jeton));
    c->addStretch();
    col->addWidget(corps, 1);
    auto *annuler = creerBouton("Annuler", "annulerBas");
    auto *ouvrirSite = creerBouton("Obtenir une clé", "annulerBas");
    auto *ok = creerBouton("Enregistrer", "enregistrerBas");
    col->addWidget(creerBarreBas(QString(), new QLabel, {annuler, ouvrirSite, ok}));
    QObject::connect(annuler, &QPushButton::clicked, &f, &QDialog::reject);
    QObject::connect(ouvrirSite, &QPushButton::clicked, &f,
                     [] { QDesktopServices::openUrl(QUrl("https://huggingface.co/settings/tokens/new?tokenType=read")); });
    QObject::connect(ok, &QPushButton::clicked, &f, [&] { Essayage::setJeton(jeton->text()); f.accept(); });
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

    // Vue 3D : tour de présentation, puis élan quand on lâche la souris
    m_animTour = new QVariantAnimation(this);
    connect(m_animTour, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_angle = v.toDouble();
        montrerImage();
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

void Studio::arreterTour()
{
    m_animTour->stop();
    m_tour.clear();
    m_dossierTour.clear();
    m_imageMontree = -1;
}

bool Studio::setTour(const QString &dossier, bool presenter, double angle)
{
    if (dossier == m_dossierTour && enTour())
        return true;
    QList<QByteArray> images;
    for (const QString &f : QDir(dossier).entryList({"*.jpg"}, QDir::Files, QDir::Name)) {
        QFile fichier(dossier + "/" + f);
        if (fichier.open(QIODevice::ReadOnly))
            images << fichier.readAll();
    }
    if (images.size() < 24)
        return false;
    arreterTour();
    m_message.clear();
    m_tour = images;
    m_dossierTour = dossier;
    m_angle = angle;
    m_ancienne = m_fondAncienne = m_douxAncienne = QImage();
    m_animFondu->stop();
    m_fondu = 1.0;
    m_fondPhoto = QImage::fromData(m_tour.first()).scaled(12, 16, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    montrerImage();
    if (presenter) {
        m_animTour->setDuration(3600);
        m_animTour->setEasingCurve(QEasingCurve::InOutCubic);
        m_animTour->setStartValue(m_angle);
        m_animTour->setEndValue(m_angle + m_tour.size());
        m_animTour->start();
    }
    return true;
}

void Studio::montrerImage()
{
    if (!enTour())
        return;
    const int n = int(m_tour.size());
    const int i = ((qRound(m_angle) % n) + n) % n;
    if (i != m_imageMontree) {
        m_imageMontree = i;
        m_photo = QImage::fromData(m_tour[i]);
        m_douxPhoto = adoucirBords(m_photo);
    }
    update();
}

void Studio::tourner(double images)
{
    if (!enTour())
        return;
    m_aTourne = true;
    m_animTour->stop();
    m_animTour->setDuration(320);
    m_animTour->setEasingCurve(QEasingCurve::OutCubic);
    m_animTour->setStartValue(m_angle);
    m_animTour->setEndValue(m_angle + images);
    m_animTour->start();
}

void Studio::keyPressEvent(QKeyEvent *e)
{
    if (enTour() && (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right))
        tourner(e->key() == Qt::Key_Right ? 10 : -10);
    else
        QWidget::keyPressEvent(e);
}

void Studio::setPhoto(const QImage &photo)
{
    arreterTour();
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
        arreterTour();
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

    // Vue 3D : aide discrète, jusqu'au premier geste
    if (enTour() && !m_aTourne && !m_chargement) {
        QFont f = font();
        f.setPointSizeF(9.5);
        p.setFont(f);
        const QRectF bulle(width() / 2.0 - 130, height() - 46, 260, 28);
        p.setBrush(QColor(255, 255, 255, 230));
        p.setPen(QPen(QColor("#E1EEEF"), 1));
        p.drawRoundedRect(bulle, 14, 14);
        p.setPen(QColor("#2F5F64"));
        p.drawText(bulle, Qt::AlignCenter, Langue::tr("Glissez la souris pour faire tourner"));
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

void pleinEcranTour(QWidget *parent, const QString &dossier, double angle)
{
    QDialog f(parent, Qt::FramelessWindowHint | Qt::Window);
    auto *l = new QVBoxLayout(&f);
    l->setContentsMargins(0, 0, 0, 0);
    auto *vue = new Studio;
    if (!vue->setTour(dossier, false, angle))
        return;
    vue->setFocusPolicy(Qt::StrongFocus);
    vue->quandDoubleClic = [&f] { f.close(); };
    l->addWidget(vue);
    if (parent && parent->screen())
        f.setGeometry(parent->screen()->geometry());
    f.showFullScreen();
    vue->setFocus();
    f.exec();   // Échap ferme la fenêtre
}

// Glisser horizontal : la photo suit la souris (avec résistance au-delà de 60 px),
// un geste assez long ou assez rapide change de vue, sinon la photo revient en place.
void Studio::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton || m_photo.isNull())
        return;
    m_animRetour->stop();   // on peut rattraper la photo pendant son retour
    m_animTour->stop();
    m_departAngle = m_angle;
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
    if (enTour()) {   // la tenue suit la souris : la largeur du corps glissée = un demi-tour environ
        const qint64 t = QDateTime::currentMSecsSinceEpoch();
        const double x = e->position().x();
        if (t > m_dernierT)
            m_vitesse = 0.6 * (x - m_dernierX) / double(t - m_dernierT) + 0.4 * m_vitesse;
        m_dernierX = x;
        m_dernierT = t;
        if (qAbs(x - m_departX) > 3)
            m_aTourne = true;
        m_angle = m_departAngle + (x - m_departX) * m_tour.size() / (height() * 0.75);
        montrerImage();
        return;
    }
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
    if (enTour()) {   // élan : la rotation ralentit toute seule, sauf si la souris s'est arrêtée avant de lâcher
        if (QDateTime::currentMSecsSinceEpoch() - m_dernierT < 60 && qAbs(m_vitesse) > 0.15) {
            const double elan = qBound(-60.0, m_vitesse * 220 * m_tour.size() / (height() * 0.75), 60.0);
            m_animTour->setDuration(900);
            m_animTour->setEasingCurve(QEasingCurve::OutCubic);
            m_animTour->setStartValue(m_angle);
            m_animTour->setEndValue(m_angle + elan);
            m_animTour->start();
        }
        return;
    }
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
    QButtonGroup *groupeVues = segments({"Face", "Trois-quarts", "Dos", "3D"}, ligneVues, dlg);
    groupeVues->button(3)->setToolTip("La tenue en 3D, à faire tourner avec la souris (environ 1 minute 30, plus les photos de face et de dos)");
    if (!MoteurLocal::tourDisponible()) {
        groupeVues->button(3)->hide();
        groupeVues->button(2)->setProperty("dernier", true);
    }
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
    MoteurLocal::instance().preparer();   // l'IA se charge pendant le choix du corps
    auto *attente = new QTimer(dlg);   // regroupe les clics rapides : une seule requête
    attente->setSingleShot(true);
    attente->setInterval(450);

    auto photoDe = [photos](const Produit &p) {
        if (!photos->contains(p.id()))
            photos->insert(p.id(), p.image().isEmpty() ? QImage() : QImage(cheminImage(p.image())));
        return photos->value(p.id());
    };
    auto enTrois = [=]() { return groupeVues->checkedId() == 3; };   // vue 3D : faite à partir de la face et du dos
    auto vue = [=]() { return enTrois() ? Essayage::Vue::Face : Essayage::Vue(groupeVues->checkedId()); };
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
        const bool calcul = attente->isActive() || generateur->enCours();   // la photo affichée est encore l'ancienne
        const bool aPhoto = !studio->photo().isNull() && !calcul && enTrois() == studio->enTour();
        btnExporter->setVisible(aPhoto);
        btnPleinEcran->setVisible(aPhoto);
        btnValider->setVisible(aPhoto && !enTrois() && !Essayage::estValidee(*cleActuelle));
        btnRefaire->setVisible(!calcul && !studio->photo().isNull());
    };

    // Photo de la tenue actuelle : relue dans le cache, sinon demandée à l'IA
    *demanderPhoto = [=](bool forcer) {
        const QList<Essayage::Piece> l = listeTenueOrdonnee();
        const QString dossier3d = Essayage::dossierCache() + "/3d_" + Essayage::cle(*corps, l, Essayage::Vue::Face);
        Essayage::Vue v = vue();
        if (forcer)   // la vue 3D vient des photos : elle est refaite avec elles
            QDir(dossier3d).removeRecursively();
        if (enTrois()) {
            const QString cleFace = Essayage::cle(*corps, l, Essayage::Vue::Face);
            const QString cleDos = Essayage::cle(*corps, l, Essayage::Vue::Dos);
            const QImage face = Essayage::lireCache(cleFace), dos = Essayage::lireCache(cleDos);
            etat->setObjectName("etat");
            repolir(etat);
            if (!forcer && studio->setTour(dossier3d)) {
                generateur->annuler();
                attente->stop();
                *cleActuelle = dossier3d;
                studio->setChargement(false);
                etat->setText("Glissez la souris de gauche à droite pour faire tourner la tenue.");
                (*majBoutons)();
                return;
            }
            if (!face.isNull() && !dos.isNull()) {
                attente->stop();
                *cleActuelle = dossier3d;
                if (studio->photo().isNull() || !studio->enTour())
                    studio->setPhoto(face);
                studio->setChargement(true, "Vue 3D : préparation…");
                etat->setText("IA de ce PC : la forme 3D est calculée à partir de la face et du dos (environ 1 minute 30).");
                generateur->tour3d(dossier3d, face, dos, forcer ? QRandomGenerator::global()->bounded(1, 100000) : 7);
                (*majBoutons)();
                return;
            }
            forcer = false;
            v = face.isNull() ? Essayage::Vue::Face : Essayage::Vue::Dos;   // d'abord les photos qui manquent
        }
        // « Refaire » sans article : un autre mannequin pour ce corps
        if (forcer && l.isEmpty())
            Essayage::changerMannequin(*corps, v);
        const QString cle = Essayage::cle(*corps, l, v);
        *cleActuelle = cle;
        const QImage enCache = forcer ? QImage() : Essayage::lireCache(cle);
        if (!enCache.isNull()) {
            generateur->annuler();
            attente->stop();
            studio->setChargement(false);
            studio->setPhoto(enCache);
            etat->setObjectName(Essayage::estValidee(cle) ? "etatValide" : "etat");
            etat->setText(Essayage::estValidee(cle) ? "Photo validée, enregistrée dans images_marketing."
                                                     : "Photo déjà générée. Vérifiez-la puis validez.");
            repolir(etat);
            (*majBoutons)();
            return;
        }
        studio->setChargement(true, l.isEmpty() ? "Génération du corps…" : "Habillage en cours…");
        etat->setObjectName("etat");
        if (MoteurLocal::disponible())
            etat->setText(l.isEmpty() ? QString("IA de ce PC : quelques secondes.")
                                      : QString("IA de ce PC : environ 1 minute par article, sans quota ni Internet."));
        else
            etat->setText(l.size() > 1 ? QString("IA gratuite : un article après l'autre (environ 30 secondes chacun, "
                                                 "plus si la file d'attente est longue).")
                                       : QString("IA gratuite : environ 20 à 40 secondes (plus si la file d'attente est longue)."));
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
        QStringList etapes;   // une clé par étape (articles 1, 1+2, 1+2+3...) : rien n'est refait deux fois
        for (int i = 1; i <= l.size(); ++i)
            etapes << Essayage::cle(*corps, l.mid(0, i), v) + QString("_e%1").arg(i);
        const Essayage::Morphologie m = *corps;
        QObject::disconnect(attente, nullptr, nullptr, nullptr);
        QObject::connect(attente, &QTimer::timeout, dlg,
                         [=] { generateur->generer(cle, refs, zones, m, v, etapes, forcer); });
        attente->start();
        (*majBoutons)();
    };

    QObject::connect(generateur, &GenerateurEssayage::termine, dlg, [=](const QString &cle, const QImage &img) {
        Essayage::ecrireCache(cle, img);
        if (cle != *cleActuelle)
            return;   // la tenue a changé entre-temps
        if (enTrois()) {   // photo de face ou de dos prête : suite de la vue 3D
            studio->setPhoto(img);
            QTimer::singleShot(0, dlg, [=] { (*demanderPhoto)(false); });
            return;
        }
        studio->setChargement(false);
        studio->setPhoto(img);
        etat->setObjectName("etat");
        etat->setText("Vérifiez la photo : « Valider » si l'article est fidèle, sinon « Refaire ».");
        repolir(etat);
        (*majBoutons)();
    });
    QObject::connect(generateur, &GenerateurEssayage::tourPret, dlg, [=](const QString &dossier) {
        if (dossier == *cleActuelle && enTrois())
            (*demanderPhoto)(false);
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
        studio->setMessage(message);   // l'explication complète au milieu du cadre, jamais par-dessus la photo
        etat->setObjectName("dispoNon");
        etat->setText("La photo n'a pas pu être faite.");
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
                                             : QString("Paquets : %1 DT").arg(QLocale(QLocale::French).toString(double(total), 'f', 3)));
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
            if (ok && f == 3) ok = coucheDe(z) == 2;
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
    QObject::connect(btnPleinEcran, &QPushButton::clicked, dlg, [=] { studio->quandDoubleClic(); });
    studio->quandDoubleClic = [=] {
        if (studio->enTour())
            pleinEcranTour(dlg, studio->dossierTour(), studio->angle());
        else
            pleinEcran(dlg, studio->photo());
    };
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
