// =============================================================================
//  MODULE VISAGE (Face ID) - partie GRAPHIQUE : fenêtre de la webcam
// =============================================================================
#include "visageinterface.h"

#include <QCamera>
#include <QDateTime>
#include <QElapsedTimer>
#include <QHBoxLayout>
#include <QLabel>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QVideoFrame>
#include <QVideoSink>
#include <QtMath>
#include <QGraphicsDropShadowEffect>
#include <QLineEdit>
#include <QMouseEvent>
#include <QScrollArea>
#include <QToolButton>
#include "langue.h"
#include "fenetres.h"   // module Design : Fenetre::confirmer / message (petites fenêtres unifiées)

namespace {
const QColor PETROLE("#0A5A61"), PETROLE_FONCE("#0A4F54"), TURQUOISE("#15A0A3"), ORANGE("#FF751F"),
    PECHE("#FFB27F"), VERT("#2ECC8F"), ROUGE("#E5533D");
}

// ---------------------------------------------------------------------------
//  Vue de la caméra : image en miroir (comme un selfie) + décor animé
// ---------------------------------------------------------------------------
class VueCamera : public QWidget
{
public:
    enum Etat { Recherche, Visage, Reussi, Echec };

    explicit VueCamera(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumSize(420, 420);
        m_horloge.start();
        m_minuteur.setInterval(16);
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] { update(); });
        m_minuteur.start();
    }
    void setImage(const QImage &image) { m_image = image; }
    void setVisage(const QRectF &cadre, const QSizeF &tailleImage) { m_cadre = cadre; m_tailleImage = tailleImage; }
    void setEtat(Etat e) { if (e != m_etat) { m_etat = e; m_depuis = m_horloge.elapsed(); } }
    void setProgression(double p) { m_progression = qBound(0.0, p, 1.0); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const double t = m_horloge.elapsed() / 1000.0;
        const double W = width(), H = height();
        const QPointF c(W / 2, H / 2);
        const double R = qMin(W, H) / 2 - 18;          // rayon du cercle de la caméra

        // ---- fond pétrole + halo ----
        QRadialGradient fond(c, qMax(W, H) * 0.7);
        fond.setColorAt(0, QColor("#0E6970"));
        fond.setColorAt(1, PETROLE_FONCE);
        p.fillRect(rect(), fond);

        // ---- image de la caméra dans un cercle, en miroir ----
        QPainterPath cercle;
        cercle.addEllipse(c, R, R);
        QRectF zoneImage;
        double echelle = 1;
        if (!m_image.isNull()) {
            echelle = qMax(2 * R / m_image.width(), 2 * R / m_image.height());
            const QSizeF taille(m_image.width() * echelle, m_image.height() * echelle);
            zoneImage = QRectF(c.x() - taille.width() / 2, c.y() - taille.height() / 2, taille.width(), taille.height());
            p.save();
            p.setClipPath(cercle);
            p.translate(c.x() * 2, 0);
            p.scale(-1, 1);                             // miroir
            p.drawImage(zoneImage, m_image);
            p.restore();
        } else {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, 18));
            p.drawPath(cercle);
            p.setPen(QColor(255, 255, 255, 170));
            p.setFont(QFont("Segoe UI", 10));
            p.drawText(QRectF(c.x() - R, c.y() - 12, 2 * R, 24), Qt::AlignCenter, "Ouverture de la caméra...");
        }

        // ---- voile autour de l'ovale guide (le visage se place dedans) ----
        const QRectF ovale(c.x() - R * 0.52, c.y() - R * 0.68, R * 1.04, R * 1.36);
        QPainterPath hors = cercle;
        QPainterPath dedans;
        dedans.addEllipse(ovale);
        p.save();
        p.setClipPath(cercle);
        p.fillPath(hors.subtracted(dedans), QColor(10, 79, 84, 95));
        p.restore();

        // couleur selon l'état
        QColor accent = TURQUOISE;
        if (m_etat == Visage) accent = PECHE;
        if (m_etat == Reussi) accent = VERT;
        if (m_etat == Echec) accent = ROUGE;
        const double depuis = (m_horloge.elapsed() - m_depuis) / 1000.0;

        // ---- ovale guide en pointillés qui tournent ----
        QPen pointille(QColor(255, 255, 255, 170), 2, Qt::CustomDashLine, Qt::RoundCap);
        pointille.setDashPattern({4, 6});
        pointille.setDashOffset(-t * 12);
        p.setPen(pointille);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(ovale);

        // ---- ligne qui balaie l'ovale (pendant la recherche) ----
        if (m_etat == Recherche || m_etat == Visage) {
            const double y = ovale.top() + ovale.height() * (0.5 + 0.5 * qSin(t * 2.2));
            QLinearGradient g(ovale.left(), y, ovale.right(), y);
            QColor a = accent; a.setAlpha(0);
            QColor b = accent; b.setAlpha(230);
            g.setColorAt(0, a); g.setColorAt(0.5, b); g.setColorAt(1, a);
            p.save();
            p.setClipPath(dedans);
            p.setPen(QPen(QBrush(g), 3));
            p.drawLine(QPointF(ovale.left(), y), QPointF(ovale.right(), y));
            QLinearGradient lueur(0, y - 40, 0, y);
            QColor l0 = accent; l0.setAlpha(0);
            QColor l1 = accent; l1.setAlpha(60);
            lueur.setColorAt(0, l0); lueur.setColorAt(1, l1);
            p.fillRect(QRectF(ovale.left(), y - 40, ovale.width(), 40), lueur);
            p.restore();
        }

        // ---- cadre autour du visage trouvé (coins qui suivent le visage) ----
        if (!m_cadre.isNull() && !m_image.isNull() && m_etat != Echec) {
            const double sx = zoneImage.width() / m_tailleImage.width();
            QRectF r(zoneImage.left() + m_cadre.left() * sx, zoneImage.top() + m_cadre.top() * sx,
                     m_cadre.width() * sx, m_cadre.height() * sx);
            r.moveLeft(2 * c.x() - r.right());       // miroir
            r.adjust(-10, -10, 10, 10);
            m_cadreAffiche = m_cadreAffiche.isNull() ? r
                : QRectF(m_cadreAffiche.topLeft() * 0.7 + r.topLeft() * 0.3, m_cadreAffiche.size() * 0.7 + r.size() * 0.3);
            const QRectF &f = m_cadreAffiche;
            const double l = qMin(f.width(), f.height()) * 0.22;
            p.save();
            p.setClipPath(cercle);
            p.setPen(QPen(accent, 3.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            auto coin = [&](QPointF o, double dx, double dy) {
                p.drawPolyline(QPolygonF({o + QPointF(dx * l, 0), o, o + QPointF(0, dy * l)}));
            };
            coin(f.topLeft(), 1, 1); coin(f.topRight(), -1, 1); coin(f.bottomLeft(), 1, -1); coin(f.bottomRight(), -1, -1);
            p.restore();
        } else {
            m_cadreAffiche = QRectF();
        }

        // ---- anneau autour du cercle : tourne pendant la recherche, se remplit à l'enregistrement ----
        const QRectF anneau(c.x() - R - 8, c.y() - R - 8, 2 * R + 16, 2 * R + 16);
        p.setPen(QPen(QColor(255, 255, 255, 40), 6));
        p.drawEllipse(anneau);
        if (m_progression > 0) {
            p.setPen(QPen(ORANGE, 6, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(anneau, 90 * 16, -int(360 * 16 * m_progression));
        } else if (m_etat == Recherche || m_etat == Visage) {
            p.setPen(QPen(accent, 6, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(anneau, int(-t * 220 * 16) % (360 * 16), 70 * 16);
            p.setPen(QPen(ORANGE, 6, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(anneau, int(-t * 220 * 16 + 180 * 16) % (360 * 16), 30 * 16);
        } else {
            const double e = qMin(1.0, depuis / 0.5);
            p.setPen(QPen(accent, 6, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(anneau, 90 * 16, -int(360 * 16 * e));
        }

        // ---- réussite : coche qui se dessine ; échec : croix ----
        if (m_etat == Reussi || m_etat == Echec) {
            const double e = qMin(1.0, depuis / 0.45);
            p.setPen(Qt::NoPen);
            QColor voile = accent; voile.setAlpha(int(120 * e));
            p.setBrush(voile);
            p.drawEllipse(c, R, R);
            p.setBrush(Qt::white);
            const double rr = 38 * (0.6 + 0.4 * e);
            p.drawEllipse(c, rr, rr);
            p.setPen(QPen(accent, 6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (m_etat == Reussi) {
                const QPointF a(c.x() - 15, c.y() + 1), b(c.x() - 4, c.y() + 12), d(c.x() + 17, c.y() - 11);
                QPolygonF coche{a};
                const double u = e * 2;
                coche << (u < 1 ? a + (b - a) * u : b);
                if (u > 1) coche << b + (d - b) * (u - 1);
                p.drawPolyline(coche);
            } else {
                p.drawLine(QPointF(c.x() - 12, c.y() - 12), QPointF(c.x() + 12, c.y() + 12));
                p.drawLine(QPointF(c.x() + 12, c.y() - 12), QPointF(c.x() - 12, c.y() + 12));
            }
        }
    }

private:
    QTimer m_minuteur;
    QElapsedTimer m_horloge;
    QImage m_image;
    QRectF m_cadre, m_cadreAffiche;
    QSizeF m_tailleImage;
    Etat m_etat = Recherche;
    qint64 m_depuis = 0;
    double m_progression = 0;
};

// ---------------------------------------------------------------------------
//  Icône « visage » (coins + yeux + sourire) pour les boutons
// ---------------------------------------------------------------------------
QIcon FenetreVisage::icone(const QColor &couleur)
{
    QPixmap px(48, 48);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(couleur, 3.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    auto coin = [&](QPointF o, double dx, double dy) {
        p.drawPolyline(QPolygonF({o + QPointF(dx * 11, 0), o, o + QPointF(0, dy * 11)}));
    };
    coin(QPointF(5, 5), 1, 1); coin(QPointF(43, 5), -1, 1); coin(QPointF(5, 43), 1, -1); coin(QPointF(43, 43), -1, -1);
    p.drawLine(QPointF(17, 18), QPointF(17, 22));
    p.drawLine(QPointF(31, 18), QPointF(31, 22));
    p.drawLine(QPointF(24, 19), QPointF(24, 27));
    QPainterPath sourire(QPointF(16, 32));
    sourire.quadTo(QPointF(24, 38), QPointF(32, 32));
    p.drawPath(sourire);
    p.end();
    return QIcon(px);
}

// ---------------------------------------------------------------------------
//  Fenêtre
// ---------------------------------------------------------------------------
FenetreVisage::FenetreVisage(Mode mode, QWidget *parent, const QString &nomEmploye, int idEmploye)
    : QDialog(parent), m_mode(mode), m_nomEmploye(nomEmploye), m_idEmploye(idEmploye)
{
    setWindowTitle(mode == Connexion ? "Connexion par le visage" : "Enregistrer mon visage");
    setModal(true);
    setFixedSize(520, 680);
    setStyleSheet("QDialog{background:#0A4F54;}"
                  "QPushButton{color:white;background:rgba(255,255,255,0.12);border:1px solid rgba(255,255,255,0.25);"
                  "border-radius:20px;min-height:40px;padding:0 26px;font-family:'Segoe UI';font-size:13px;font-weight:bold;}"
                  "QPushButton:hover{background:rgba(255,255,255,0.2);}");
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(24, 22, 24, 22);
    v->setSpacing(12);
    m_titre = new QLabel(mode == Connexion ? "Connexion par le <span style='font-family:Georgia;font-style:italic;"
                                             "color:#FFB27F;'>visage</span>"
                                           : "Enregistrer mon <span style='font-family:Georgia;font-style:italic;"
                                             "color:#FFB27F;'>visage</span>");
    m_titre->setTextFormat(Qt::RichText);
    m_titre->setAlignment(Qt::AlignCenter);
    m_titre->setStyleSheet("color:white;font-family:'Segoe UI';font-size:22px;font-weight:800;");
    v->addWidget(m_titre);
    m_vue = new VueCamera;
    v->addWidget(m_vue, 1);
    m_message = new QLabel;
    m_message->setAlignment(Qt::AlignCenter);
    m_message->setWordWrap(true);
    m_message->setMinimumHeight(44);
    m_message->setStyleSheet("color:#D6EEEE;font-family:'Segoe UI';font-size:14px;");
    v->addWidget(m_message);
    m_annuler = new QPushButton("Annuler");
    m_annuler->setCursor(Qt::PointingHandCursor);
    connect(m_annuler, &QPushButton::clicked, this, &QDialog::reject);
    v->addWidget(m_annuler, 0, Qt::AlignHCenter);

    // ---- vérifications avant d'ouvrir la caméra ----
    MoteurVisage &moteur = MoteurVisage::instance();
    if (!moteur.pret()) { echouer(moteur.erreur()); return; }
    if (mode == Connexion) {
        m_employes = Visage::empreintes();
        if (m_employes.isEmpty()) {
            echouer("Aucun visage enregistré. Connectez-vous avec votre mot de passe, "
                    "puis « Enregistrer mon visage ».");
            return;
        }
    }
    const QCameraDevice appareil = QMediaDevices::defaultVideoInput();
    if (appareil.isNull()) { echouer("Aucune caméra trouvée sur cet ordinateur."); return; }

    // ---- caméra : chaque image arrive dans m_sortie ----
    m_camera = new QCamera(appareil, this);
    m_session = new QMediaCaptureSession(this);
    m_sortie = new QVideoSink(this);
    m_session->setCamera(m_camera);
    m_session->setVideoSink(m_sortie);
    connect(m_sortie, &QVideoSink::videoFrameChanged, this, &FenetreVisage::recevoirImage);
    connect(m_camera, &QCamera::errorOccurred, this, [this](QCamera::Error, const QString &texte) {
        echouer("Caméra : " + texte);
    });
    m_camera->start();

    m_message->setText(mode == Connexion ? "Regardez la caméra, votre visage dans l'ovale."
                                         : "Regardez la caméra, votre visage dans l'ovale. "
                                           "Bougez un peu la tête pendant la prise.");
    m_debut = QDateTime::currentMSecsSinceEpoch();
    m_analyse = new QTimer(this);
    m_analyse->setInterval(220);   // ~4 analyses par seconde
    connect(m_analyse, &QTimer::timeout, this, &FenetreVisage::analyser);
    m_analyse->start();
}

FenetreVisage::~FenetreVisage()
{
    if (m_camera) m_camera->stop();
}

void FenetreVisage::recevoirImage(const QVideoFrame &image)
{
    if (m_fini) return;
    m_derniere = image.toImage();
    m_vue->setImage(m_derniere);
}

void FenetreVisage::analyser()
{
    if (m_fini || m_derniere.isNull()) return;
    int nb = 0;
    QRectF cadre;
    QVector<float> empreinte;
    const bool trouve = MoteurVisage::instance().analyser(m_derniere, &nb, &cadre, &empreinte);
    m_vue->setVisage(trouve ? cadre : QRectF(), m_derniere.size());

    if (!trouve) {
        m_vue->setEtat(VueCamera::Recherche);
        m_message->setText("Placez votre visage dans l'ovale, bien éclairé.");
        m_suite = 0;
    } else if (nb > 1) {
        m_vue->setEtat(VueCamera::Recherche);
        m_message->setText("Une seule personne devant la caméra, s'il vous plaît.");
        m_suite = 0;
    } else if (m_mode == Enregistrement) {
        m_vue->setEtat(VueCamera::Visage);
        m_captures << empreinte;
        m_vue->setProgression(m_captures.size() / 6.0);
        m_message->setText(QString("Prise %1 / 6... ne bougez presque pas.").arg(m_captures.size()));
        if (m_captures.size() >= 6) {
            // moyenne des 6 empreintes = empreinte enregistrée
            QVector<float> moyenne(m_captures.first().size(), 0.f);
            for (const QVector<float> &e : m_captures)
                for (int i = 0; i < e.size() && i < moyenne.size(); ++i) moyenne[i] += e[i] / m_captures.size();
            const EmpreinteEmploye autre = Visage::dejaUtilisePar(moyenne, m_idEmploye);
            if (autre.id > 0) {                         // un visage = un seul compte
                echouer(Langue::tr("Ce visage est déjà enregistré pour un autre compte :") + " " + autre.nom + " (" + autre.login + ").\n"
                        + Langue::tr("Un visage ne peut servir qu'à un seul compte."));
                return;
            }
            m_empreinte = moyenne;
            reussir(m_nomEmploye.isEmpty() ? "Visage enregistré !" : "Visage de " + m_nomEmploye + " enregistré !");
        }
    } else {
        // connexion : l'employé qui ressemble le plus
        m_vue->setEtat(VueCamera::Visage);
        double meilleur = 0;
        const EmpreinteEmploye *qui = nullptr;
        for (const EmpreinteEmploye &e : m_employes) {
            const double r = Visage::ressemblance(empreinte, e.empreinte);
            if (r > meilleur) { meilleur = r; qui = &e; }
        }
        if (qui && meilleur >= Visage::SEUIL) {
            m_suite = (m_candidat == qui->login) ? m_suite + 1 : 1;
            m_candidat = qui->login;
            m_message->setText("Vérification...");
            if (m_suite >= 2) {                         // reconnu deux fois de suite
                // même visage sur deux comptes (enregistrés avant la vérification) : on n'ouvre pas un compte au hasard
                const EmpreinteEmploye autre = Visage::dejaUtilisePar(qui->empreinte, qui->id, m_employes);
                if (autre.id > 0 && Visage::ressemblance(empreinte, autre.empreinte) >= Visage::SEUIL) {
                    echouer(Langue::tr("Ce visage est enregistré sur deux comptes :") + " " + qui->login + ", " + autre.login + ".\n"
                            + Langue::tr("Connectez-vous avec le mot de passe, puis supprimez-en un dans « Gérer les Face ID »."));
                    return;
                }
                m_login = qui->login;
                m_nom = qui->nom;
                reussir("Bonjour " + (qui->nom.isEmpty() ? qui->login : qui->nom) + " !");
            }
        } else {
            m_suite = 0;
            m_candidat.clear();
            const qint64 ecoule = QDateTime::currentMSecsSinceEpoch() - m_debut;
            m_message->setText(ecoule > 6000 ? "Visage non reconnu. Rapprochez-vous de la caméra et de la lumière."
                                             : "Analyse du visage...");
            if (ecoule > 20000) echouer("Visage non reconnu. Utilisez votre mot de passe.");
        }
    }
}

void FenetreVisage::reussir(const QString &message)
{
    m_fini = true;
    if (m_analyse) m_analyse->stop();
    m_vue->setEtat(VueCamera::Reussi);
    m_message->setText(message);
    m_message->setStyleSheet("color:#FFFFFF;font-family:'Segoe UI';font-size:16px;font-weight:bold;");
    m_annuler->setEnabled(false);
    QTimer::singleShot(1100, this, &QDialog::accept);
}

void FenetreVisage::echouer(const QString &message)
{
    m_fini = true;
    if (m_analyse) m_analyse->stop();
    if (m_camera) m_camera->stop();
    m_vue->setEtat(VueCamera::Echec);
    m_message->setText(message);
    m_message->setStyleSheet("color:#FFD3CB;font-family:'Segoe UI';font-size:14px;font-weight:bold;");
    m_annuler->setText("Fermer");
}

// =============================================================================
//  PAGE « GÉRER LES FACE ID » : liste des visages enregistrés + suppression
// =============================================================================

namespace {
// Petite pastille ronde avec les initiales de l'employé
QPixmap pastilleInitiales(const QString &nom, int d)
{
    QString init;
    for (const QString &mot : nom.split(' ', Qt::SkipEmptyParts)) {
        init += mot.at(0).toUpper();
        if (init.size() == 2) break;
    }
    if (init.isEmpty()) init = "?";
    QPixmap px(d, d);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(0, 0, d, d);
    g.setColorAt(0, QColor("#0B6A70"));
    g.setColorAt(1, QColor("#1AA3A3"));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(0, 0, d, d);
    QFont f("Segoe UI");
    f.setPixelSize(d * 2 / 5);
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRect(0, 0, d, d), Qt::AlignCenter, init);
    return px;
}
}

FenetreGestionVisages::FenetreGestionVisages(QWidget *parent) : QDialog(parent)
{
    setWindowTitle("Gérer les Face ID");
    setModal(true);
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    resize(560, 600);
    setStyleSheet(
        "QDialog{background:transparent;}"
        "QFrame#boiteVisages{background:#F3F9F9;border:1px solid #CFE6E8;border-radius:14px;}"
        "QFrame#enteteVisages{border:none;border-top-left-radius:13px;border-top-right-radius:13px;"
        "  background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #0B6A70,stop:1 #1AA3A3);}"
        "QLabel#titreVisages{color:white;font-family:'Segoe UI';font-size:15px;font-weight:bold;background:transparent;}"
        "QLabel#sousTitreVisages{color:#D6F1F1;font-family:'Segoe UI';font-size:12px;background:transparent;}"
        "QToolButton#croixVisages{color:white;background:transparent;border:none;border-radius:13px;font-size:13px;}"
        "QToolButton#croixVisages:hover{background:rgba(255,255,255,0.22);}"
        "QLineEdit#rechercheVisages{background:white;border:1px solid #CFE2E4;border-radius:9px;padding:0 12px;"
        "  min-height:34px;font-family:'Segoe UI';font-size:13px;color:#164F55;}"
        "QLineEdit#rechercheVisages:focus{border-color:#15999A;}"
        "QScrollArea{background:transparent;border:none;}"
        "QWidget#pageCartes{background:transparent;}"
        "QFrame#carteVisage{background:white;border:1px solid #E1EFF0;border-radius:12px;}"
        "QFrame#carteVisage:hover{border-color:#9FD3D4;}"
        "QLabel#nomVisage{color:#0B4F55;font-family:'Segoe UI';font-size:14px;font-weight:bold;background:transparent;border:none;}"
        "QLabel#infoVisage{color:#5F7F83;font-family:'Segoe UI';font-size:12px;background:transparent;border:none;}"
        "QLabel#videVisages{color:#5F7F83;font-family:'Segoe UI';font-size:13px;background:transparent;}"
        "QLabel#compteurVisages{color:#3D6A6F;font-family:'Segoe UI';font-size:12px;background:transparent;}"
        "QPushButton#supprimerVisage{color:white;border:none;border-radius:9px;padding:0 14px;min-height:32px;"
        "  font-family:'Segoe UI';font-size:12px;font-weight:bold;background:#C0392B;}"
        "QPushButton#supprimerVisage:hover{background:#D24B3C;}"
        "QPushButton#fermerVisages{color:#0B4F55;background:white;border:1px solid #CFE2E4;border-radius:9px;"
        "  padding:0 18px;min-height:32px;font-family:'Segoe UI';font-size:12px;font-weight:bold;}"
        "QPushButton#fermerVisages:hover{background:#EEF8F8;border-color:#9FD3D4;}");

    auto *cadre = new QVBoxLayout(this);
    cadre->setContentsMargins(12, 12, 12, 16);   // place de l'ombre
    auto *boite = new QFrame;
    boite->setObjectName("boiteVisages");
    auto *ombre = new QGraphicsDropShadowEffect(boite);
    ombre->setBlurRadius(24);
    ombre->setOffset(0, 5);
    ombre->setColor(QColor(11, 79, 85, 70));
    boite->setGraphicsEffect(ombre);
    cadre->addWidget(boite);
    auto *col = new QVBoxLayout(boite);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(0);

    // ---- bandeau en dégradé : icône visage + titre + croix ----
    auto *entete = new QFrame;
    entete->setObjectName("enteteVisages");
    entete->setFixedHeight(64);
    entete->setCursor(Qt::SizeAllCursor);
    entete->installEventFilter(this);
    m_entete = entete;
    auto *le = new QHBoxLayout(entete);
    le->setContentsMargins(18, 0, 10, 0);
    le->setSpacing(12);
    auto *ic = new QLabel;   // logo Dar el san3aa dans une pastille claire
    ic->setFixedSize(44, 44);
    ic->setAlignment(Qt::AlignCenter);
    ic->setPixmap(QPixmap(":/icons/logo_embleme.png").scaled(34, 34, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    ic->setStyleSheet("background:#FBF7EC;border-radius:22px;");
    le->addWidget(ic);
    auto *textes = new QVBoxLayout;
    textes->setSpacing(1);
    auto *t = new QLabel("Gérer les Face ID");
    t->setObjectName("titreVisages");
    auto *st = new QLabel("Visages enregistrés pour la connexion par la caméra");
    st->setObjectName("sousTitreVisages");
    textes->addStretch();
    textes->addWidget(t);
    textes->addWidget(st);
    textes->addStretch();
    le->addLayout(textes, 1);
    auto *croix = new QToolButton;
    croix->setObjectName("croixVisages");
    croix->setText("✕");
    croix->setToolTip("Fermer");
    croix->setCursor(Qt::PointingHandCursor);
    croix->setFixedSize(26, 26);
    connect(croix, &QToolButton::clicked, this, &QDialog::reject);
    le->addWidget(croix, 0, Qt::AlignTop | Qt::AlignRight);
    col->addWidget(entete);

    // ---- recherche ----
    auto *corps = new QVBoxLayout;
    corps->setContentsMargins(20, 16, 20, 10);
    corps->setSpacing(12);
    m_recherche = new QLineEdit;
    m_recherche->setObjectName("rechercheVisages");
    m_recherche->setPlaceholderText("Rechercher un employé (nom, poste, login)...");
    m_recherche->setClearButtonEnabled(true);
    connect(m_recherche, &QLineEdit::textChanged, this, [this] { remplir(); });
    corps->addWidget(m_recherche);

    // ---- cartes des employés (zone qui défile) ----
    auto *zone = new QScrollArea;
    zone->setWidgetResizable(true);
    zone->setFrameShape(QFrame::NoFrame);
    zone->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *page = new QWidget;
    page->setObjectName("pageCartes");
    m_cartes = new QVBoxLayout(page);
    m_cartes->setContentsMargins(0, 0, 4, 0);
    m_cartes->setSpacing(8);
    zone->setWidget(page);
    corps->addWidget(zone, 1);
    col->addLayout(corps, 1);

    // ---- bas : compteur + Fermer ----
    auto *bas = new QHBoxLayout;
    bas->setContentsMargins(20, 6, 20, 16);
    m_compteur = new QLabel;
    m_compteur->setObjectName("compteurVisages");
    bas->addWidget(m_compteur, 1);
    auto *fermer = new QPushButton("Fermer");
    fermer->setObjectName("fermerVisages");
    fermer->setCursor(Qt::PointingHandCursor);
    connect(fermer, &QPushButton::clicked, this, &QDialog::accept);
    bas->addWidget(fermer);
    col->addLayout(bas);

    m_liste = Visage::liste();
    remplir();
}

QWidget *FenetreGestionVisages::carte(const InfoVisage &employe)
{
    auto *c = new QFrame;
    c->setObjectName("carteVisage");
    auto *l = new QHBoxLayout(c);
    l->setContentsMargins(12, 10, 12, 10);
    l->setSpacing(12);
    auto *pastille = new QLabel;
    pastille->setPixmap(pastilleInitiales(employe.nom, 40));
    pastille->setFixedSize(40, 40);
    pastille->setStyleSheet("background:transparent;border:none;");
    l->addWidget(pastille);
    auto *textes = new QVBoxLayout;
    textes->setSpacing(2);
    auto *nom = new QLabel(employe.nom);
    nom->setObjectName("nomVisage");
    QStringList infos;
    if (!employe.poste.isEmpty()) infos << employe.poste;
    if (!employe.login.isEmpty()) infos << "@" + employe.login;
    auto *info = new QLabel(infos.join("  ·  "));
    info->setObjectName("infoVisage");
    textes->addWidget(nom);
    textes->addWidget(info);
    l->addLayout(textes, 1);
    auto *b = new QPushButton("Supprimer");
    b->setObjectName("supprimerVisage");
    b->setCursor(Qt::PointingHandCursor);
    b->setToolTip("Effacer le Face ID de cet employé (sa fiche reste dans Employés)");
    connect(b, &QPushButton::clicked, this, [this, employe] { supprimer(employe); });
    l->addWidget(b);
    return c;
}

void FenetreGestionVisages::remplir()
{
    // on vide les anciennes cartes
    while (QLayoutItem *item = m_cartes->takeAt(0)) {
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }
    const QString filtre = m_recherche->text().trimmed();
    int affiches = 0;
    for (const InfoVisage &e : m_liste) {
        if (!filtre.isEmpty() && !e.nom.contains(filtre, Qt::CaseInsensitive)
            && !e.poste.contains(filtre, Qt::CaseInsensitive) && !e.login.contains(filtre, Qt::CaseInsensitive))
            continue;
        m_cartes->addWidget(carte(e));
        ++affiches;
    }
    if (affiches == 0) {
        auto *vide = new QLabel(m_liste.isEmpty() ? "Aucun Face ID enregistré pour le moment.\n"
                                                    "Un employé l'ajoute avec « Enregistrer mon visage »."
                                                  : "Aucun employé ne correspond à la recherche.");
        vide->setObjectName("videVisages");
        vide->setAlignment(Qt::AlignCenter);
        vide->setMinimumHeight(120);
        m_cartes->addWidget(vide);
    }
    m_cartes->addStretch();
    const int n = m_liste.size();
    m_compteur->setText(n == 0 ? QString("Aucun Face ID enregistré")
                               : QString("%1 Face ID enregistré%2").arg(n).arg(n > 1 ? "s" : ""));
}

void FenetreGestionVisages::supprimer(const InfoVisage &employe)
{
    if (!Fenetre::confirmer(this, "Supprimer le Face ID",
                            QString("Supprimer le Face ID de %1 ?\n\n"
                                    "Cette personne ne pourra plus se connecter avec son visage. "
                                    "Sa fiche employé n'est pas supprimée.").arg(employe.nom),
                            "Supprimer", true))
        return;
    if (!Visage::effacer(employe.id)) {
        Fenetre::message(this, "Face ID", "Le Face ID n'a pas pu être supprimé dans Oracle.", Fenetre::Erreur);
        return;
    }
    m_liste = Visage::liste();
    remplir();
    Fenetre::message(this, "Face ID supprimé",
                     QString("Le Face ID de %1 a été supprimé.").arg(employe.nom), Fenetre::Succes);
}

bool FenetreGestionVisages::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_entete) {
        if (e->type() == QEvent::MouseButtonPress) {
            auto *m = static_cast<QMouseEvent *>(e);
            if (m->button() == Qt::LeftButton) {
                m_tire = true;
                m_ecart = m->globalPosition().toPoint() - frameGeometry().topLeft();
            }
        } else if (e->type() == QEvent::MouseMove && m_tire) {
            move(static_cast<QMouseEvent *>(e)->globalPosition().toPoint() - m_ecart);
        } else if (e->type() == QEvent::MouseButtonRelease) {
            m_tire = false;
        }
    }
    return QDialog::eventFilter(o, e);
}
