// =============================================================================
//  MODULE ÉQUIPEMENTS - partie GRAPHIQUE (interface)
//    1. dessins et fenêtres du module : MachineDessin, PiecesDialog, CalendrierPlanning,
//       PlanningDialog, CadenasDialog, DonutRepartition
//    2. page Équipements (méthodes de MainWindow) : statistiques, tableau, formulaire,
//       métiers (cadenas, pièces d'usure, planning d'entretien), export PDF, plein écran
//  La partie métier (SQL) est dans equipement.cpp.
// =============================================================================
#include "droits.h"   // droits d'accès selon le poste (module Paramètres)
#include "animations.h"   // v46 : la page monte en apparaissant
#include "identifiant.h"
#include "tableauimprimable.h"
#include "documentsections.h"
#include "survolanneau.h"
#include "stock.h"
#include "calendriersemaine.h"
#include "employe.h"
#include <QTextEdit>
#include <cmath>
#include <QRadialGradient>
#include <QElapsedTimer>
#include "pdfmaison.h"
#include "gabarit.h"
#include "confirmation.h"
#include "equipementinterface.h"
#include "parametres.h"   // ModeSombre : textes dessinés lisibles en mode sombre
#include "fenetres.h"      // fenêtres de message communes (module Design)
#include "langue.h"   // module Langue : français / arabe
#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPathStroker>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QSpinBox>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QToolTip>
#include <QVBoxLayout>
#include <QVariant>
#include <algorithm>
#include <climits>
#include <memory>
#include <QApplication>
#include <QBrush>
#include <QButtonGroup>
#include <QColor>
#include <QDate>
#include <QDateEdit>
#include <QDebug>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QHeaderView>
#include <QIcon>
#include <QPainterPath>
#include <QPixmap>
#include <QScrollBar>
#include <QEvent>
#include <QSet>
#include <QShowEvent>
#include <QResizeEvent>
#include <QSqlRecord>
#include <QTextEdit>
#include <QAbstractButton>
#include <QTimer>
#include <QStyle>
#include <QSignalBlocker>
#include <QToolButton>
#include <QTableWidget>
#include <QStandardItemModel>
#include <QSqlQueryModel>
#include <QPageSize>
#include <QPdfWriter>
#include <QTextDocument>
#include <functional>
#include <QDesktopServices>
#include <QDir>
#include <QGraphicsDropShadowEffect>
#include <QPrintDialog>
#include <QPrinter>
#include <QRadioButton>
#include <QUrl>
#include <QFont>
#include <QImage>
#include <QPageLayout>
#include <QFileInfo>

namespace {

constexpr qreal LARGEUR = 720;   // taille du repère du dessin
constexpr qreal HAUTEUR = 430;

QPainterPath rectangle(const QRectF &r, qreal arrondi = 0)
{
    QPainterPath p;
    p.addRoundedRect(r, arrondi, arrondi);
    return p;
}

QPainterPath polygone(const QList<QPointF> &points)
{
    QPainterPath p;
    p.addPolygon(QPolygonF(points));
    p.closeSubpath();
    return p;
}

QPainterPath cercle(const QPointF &centre, qreal rayon)
{
    QPainterPath p;
    p.addEllipse(centre, rayon, rayon);
    return p;
}

// Tuyau, câble : une courbe épaissie
QPainterPath courbe(const QPointF &a, const QPointF &c1, const QPointF &c2, const QPointF &b, qreal epaisseur)
{
    QPainterPath trait(a);
    trait.cubicTo(c1, c2, b);
    QPainterPathStroker s;
    s.setWidth(epaisseur);
    s.setCapStyle(Qt::RoundCap);
    return s.createStroke(trait);
}

// « Électrovanne » -> « electrovanne » : comparaison sans accents ni majuscules
QString simplifier(const QString &texte)
{
    QString r;
    for (const QChar c : texte.normalized(QString::NormalizationForm_D))
        if (c.category() != QChar::Mark_NonSpacing)
            r += c.toLower();
    return r;
}

const QColor NEUTRE("#DCD2C1");

QString pluriel(int n, const QString &singulier, const QString &plurielTexte)
{
    return QString("%1 %2").arg(n).arg(n > 1 ? plurielTexte : singulier);
}

QString couleurNiveau(Piece::Niveau n)
{
    switch (n) {
    case Piece::Bon:      return "#1DA19F";
    case Piece::Bientot:  return "#E2712B";
    case Piece::AChanger: return "#B4432F";
    }
    return "#8C918A";
}

// Pastille ronde de couleur pour la liste des pièces
QIcon pastille(const QString &couleur)
{
    QPixmap pix(14, 14);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(couleur));
    p.drawEllipse(1, 1, 12, 12);
    return QIcon(pix);
}

constexpr qreal NOMS = 200;     // largeur de la colonne des noms
constexpr qreal ENTETE = 46;    // hauteur de l'en-tête des jours
constexpr qreal LIGNE = 36;     // hauteur d'une ligne (une machine)

const char *const INITIALES[] = { "L", "M", "M", "J", "V", "S", "D" };

// Petite pastille de légende : carré de couleur + texte
QString pastille(const QString &couleur, const QString &texte)
{
    return QString("<span style='color:%1;font-size:14px;'>■</span>&nbsp;%2").arg(couleur, texte);
}

} // namespace

// =============================================================================
// machinedessin
// =============================================================================

MachineDessin::MachineDessin(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumSize(540, 330);
    construireEmplacements();

    // Clignotement des pièces à changer
    connect(&m_minuterie, &QTimer::timeout, this, [this] {
        m_clignote = !m_clignote;
        for (const Piece &p : std::as_const(m_listePieces))
            if (p.niveau() == Piece::AChanger) {
                update();
                break;
            }
    });
    m_minuterie.start(450);
}

MachineDessin::Forme MachineDessin::formePourType(const QString &typeEquipement)
{
    if (typeEquipement == "Fer à repasser")
        return Fer;
    if (typeEquipement == "Table de coupe")
        return Coupe;
    return Couture;   // machine à coudre, surjeteuse, brodeuse, boutonnière...
}

void MachineDessin::setForme(Forme forme)
{
    m_forme = forme;
    construireEmplacements();
    update();
}

void MachineDessin::setPieces(const QList<Piece> &pieces)
{
    m_listePieces = pieces;
    update();
}

void MachineDessin::setMarque(const QString &marque)
{
    m_marque = marque;
    update();
}

void MachineDessin::setSelection(const QString &nomPiece)
{
    m_selection = nomPiece;
    update();
}

void MachineDessin::ajouter(const QString &cle, const QStringList &motsCles, bool toujours,
                            const QPainterPath &forme, const QRectF &etiquette, const QPointF &ancre)
{
    QPainterPathStroker contour;
    contour.setWidth(14);
    QPainterPath clic = contour.createStroke(forme).united(forme);
    clic.addRect(etiquette);
    m_emplacements.append({ cle, motsCles, toujours, forme, clic, etiquette, ancre });
}

// Les emplacements de chaque dessin (repère 720 x 430).
// L'ordre compte : une pièce va dans le premier emplacement dont un mot-clé est dans son nom,
// et en cas de chevauchement, le premier emplacement l'emporte au clic.
void MachineDessin::construireEmplacements()
{
    m_emplacements.clear();

    if (m_forme == Couture) {
        QPainterPath aiguille = rectangle(QRectF(226, 248, 5, 34));
        aiguille.addPath(polygone({ { 226, 282 }, { 231, 282 }, { 228.5, 296 } }));
        ajouter("Aiguilles", { "aiguille" }, true, aiguille, QRectF(30, 196, 130, 26), { 226, 262 });
        ajouter("Pieds presseurs", { "pied" }, true,
                polygone({ { 204, 284 }, { 258, 284 }, { 263, 294 }, { 199, 294 } }),
                QRectF(30, 236, 130, 26), { 201, 289 });
        ajouter("Couteaux", { "couteau", "coupe", "pince" }, false,
                polygone({ { 266, 280 }, { 284, 280 }, { 284, 296 }, { 271, 296 } }),
                QRectF(300, 196, 130, 26), { 284, 288 });
        ajouter("Cadre de broderie", { "cadre" }, false, rectangle(QRectF(180, 296, 110, 8), 3),
                QRectF(300, 240, 130, 26), { 290, 300 });
        ajouter("Griffes", { "griffe" }, false, rectangle(QRectF(202, 300, 62, 6), 2),
                QRectF(30, 276, 130, 26), { 202, 303 });
        ajouter("Sous plateau", { "canette", "crochet", "boucleur", "ecarteur" }, true,
                cercle(QPointF(233, 328), 12), QRectF(30, 316, 150, 26), { 221, 328 });
        ajouter("Courroies", { "courroie" }, false,
                polygone({ { 578, 150 }, { 594, 150 }, { 575, 388 }, { 561, 388 } }),
                QRectF(608, 238, 104, 26), { 584, 251 });
        ajouter("Moteurs", { "moteur" }, true, rectangle(QRectF(462, 362, 104, 48), 8),
                QRectF(300, 384, 130, 26), { 462, 397 });
    } else if (m_forme == Fer) {
        ajouter("Thermostats", { "thermostat" }, true, cercle(QPointF(232, 297), 13),
                QRectF(30, 236, 130, 26), { 219, 297 });
        ajouter("Résistances", { "resistance" }, true,
                polygone({ { 110, 327 }, { 350, 327 }, { 338, 262 }, { 175, 252 } }),
                QRectF(30, 290, 130, 26), { 135, 312 });
        ajouter("Semelles", { "semelle" }, true,
                polygone({ { 60, 345 }, { 350, 345 }, { 350, 327 }, { 110, 327 } }),
                QRectF(30, 372, 130, 26), { 90, 342 });
        ajouter("Tuyaux", { "tuyau" }, false,
                courbe({ 330, 200 }, { 380, 140 }, { 440, 150 }, { 470, 215 }, 9),
                QRectF(330, 104, 140, 26), { 405, 160 });
        ajouter("Centrale vapeur", { "chaudiere", "electrovanne", "pompe", "reservoir", "moteur", "housse" }, false,
                rectangle(QRectF(430, 215, 220, 130), 14), QRectF(550, 172, 160, 26), { 600, 215 });
    } else {
        ajouter("Lames", { "lame" }, true, rectangle(QRectF(326, 158, 8, 154), 2),
                QRectF(40, 220, 130, 26), { 326, 240 });
        ajouter("Aiguiseurs", { "aiguis", "affut" }, false, rectangle(QRectF(336, 175, 24, 34), 4),
                QRectF(470, 175, 130, 26), { 360, 192 });
        ajouter("Moteurs", { "moteur" }, true, rectangle(QRectF(250, 70, 140, 82), 12),
                QRectF(440, 40, 130, 26), { 390, 92 });
        QPainterPath base = rectangle(QRectF(250, 312, 180, 18), 6);
        base.addPath(cercle(QPointF(268, 334), 6));
        base.addPath(cercle(QPointF(412, 334), 6));
        ajouter("Base", { "plateau", "roulette", "base" }, true, base, QRectF(470, 258, 130, 26), { 430, 320 });
        ajouter("Câbles", { "cable" }, false, courbe({ 250, 100 }, { 180, 60 }, { 120, 40 }, { 60, 62 }, 8),
                QRectF(40, 96, 170, 26), { 100, 50 });
    }
}

QString MachineDessin::emplacementDe(const QString &nomPiece) const
{
    const QString nom = simplifier(nomPiece);
    for (const Emplacement &e : m_emplacements)
        for (const QString &mot : e.motsCles)
            if (nom.contains(mot))
                return e.cle;
    return QString();
}

QStringList MachineDessin::piecesDe(const QString &cle) const
{
    QStringList noms;
    for (const Piece &p : m_listePieces)
        if (emplacementDe(p.nom()) == cle)
            noms << p.nom();
    return noms;
}

// Couleur de l'emplacement = celle de sa pièce la plus usée
QColor MachineDessin::couleurDe(const QString &cle) const
{
    int pire = -1;
    for (const Piece &p : m_listePieces)
        if (emplacementDe(p.nom()) == cle)
            pire = qMax(pire, static_cast<int>(p.niveau()));
    switch (pire) {
    case Piece::Bon:      return QColor("#1DA19F");
    case Piece::Bientot:  return QColor("#E2712B");
    case Piece::AChanger: return m_clignote ? QColor("#F6E1DA") : QColor("#B4432F");
    }
    return NEUTRE;   // aucune pièce suivie ici
}

QTransform MachineDessin::repere() const
{
    const qreal echelle = qMin(width() / LARGEUR, height() / HAUTEUR);
    QTransform t;
    t.translate((width() - LARGEUR * echelle) / 2, (height() - HAUTEUR * echelle) / 2);
    t.scale(echelle, echelle);
    return t;
}

QString MachineDessin::emplacementSous(const QPointF &posWidget) const
{
    const QPointF p = repere().inverted().map(posWidget);
    for (const Emplacement &e : m_emplacements)
        if (e.clic.contains(p) && !piecesDe(e.cle).isEmpty())
            return e.cle;
    return QString();
}

void MachineDessin::dessinerFond(QPainter &p)
{
    if (m_forme == Couture) {
        // Plateau
        p.setPen(QPen(QColor("#5AA29B"), 2));
        p.setBrush(QColor("#E4EFEA"));
        p.drawRoundedRect(QRectF(180, 300, 420, 50), 8, 8);

        // Bâti : colonne + bras + tête, en une seule forme
        QPainterPath bati = rectangle(QRectF(470, 90, 90, 212), 18)
                                .united(rectangle(QRectF(200, 70, 360, 80), 30))
                                .united(rectangle(QRectF(190, 70, 80, 150), 20));
        QLinearGradient degrade(0, 70, 0, 300);
        degrade.setColorAt(0, QColor("#13878A"));
        degrade.setColorAt(1, QColor("#0F6F74"));
        p.setPen(QPen(QColor("#0F6F74"), 2));
        p.setBrush(degrade);
        p.drawPath(bati);

        if (!m_marque.isEmpty()) {
            QFont f("Segoe UI", 15, QFont::Bold);
            f.setLetterSpacing(QFont::AbsoluteSpacing, 3);
            p.setFont(f);
            p.setPen(QColor(255, 255, 255, 210));
            Langue::drawText(p, QRectF(280, 85, 180, 40), Qt::AlignCenter, m_marque.toUpper());
        }

        // Bobine de fil + fil jusqu'à la tête
        p.setPen(QPen(QColor("#E2712B"), 1.5));
        QPainterPath fil(QPointF(407, 44));
        fil.cubicTo(QPointF(330, 20), QPointF(250, 30), QPointF(232, 70));
        p.setBrush(Qt::NoBrush);
        p.drawPath(fil);
        p.setBrush(QColor("#E2712B"));
        p.drawRoundedRect(QRectF(396, 38, 22, 32), 4, 4);

        // Volant et barres de l'aiguille / du pied
        p.setPen(QPen(QColor("#0F6F74"), 2));
        p.setBrush(QColor("#0F6F74"));
        p.drawEllipse(QPointF(588, 128), 32, 32);
        p.setBrush(QColor("#13878A"));
        p.drawEllipse(QPointF(588, 128), 10, 10);
        p.setPen(QPen(QColor("#1DA19F"), 1));
        p.setBrush(QColor("#DCD2C1"));
        p.drawRect(QRectF(222, 218, 13, 32));
        p.drawRect(QRectF(244, 218, 5, 68));
    } else if (m_forme == Fer) {
        p.setPen(QPen(QColor("#5AA29B"), 2));
        p.setBrush(QColor("#E4EFEA"));
        p.drawRoundedRect(QRectF(40, 345, 640, 12), 4, 4);

        // Poignée du fer
        p.setPen(QPen(QColor("#0F6F74"), 2));
        p.setBrush(QColor("#13878A"));
        p.drawRoundedRect(QRectF(185, 195, 150, 22), 10, 10);
        p.drawRect(QRectF(195, 215, 14, 42));
        p.drawRect(QRectF(306, 215, 14, 42));
    } else {
        // Table et matelas de tissu
        p.setPen(QPen(QColor("#5AA29B"), 2));
        p.setBrush(QColor("#E4EFEA"));
        p.drawRect(QRectF(40, 330, 640, 16));
        p.setPen(Qt::NoPen);
        for (int i = 0; i < 4; ++i) {
            p.setBrush(i % 2 ? QColor("#F4C29F") : QColor("#F4C29F"));
            p.drawRect(QRectF(60, 300 + i * 7.5, 180, 7.5));
            p.drawRect(QRectF(440, 300 + i * 7.5, 220, 7.5));
        }
        // Colonne (protège-lame) et poignée
        p.setPen(QPen(QColor("#1DA19F"), 1.5));
        p.setBrush(QColor("#DCD2C1"));
        p.drawRoundedRect(QRectF(300, 150, 26, 165), 6, 6);
        p.setPen(QPen(QColor("#0F6F74"), 2));
        p.setBrush(QColor("#13878A"));
        p.drawRoundedRect(QRectF(392, 92, 74, 16), 8, 8);
    }
}

void MachineDessin::dessinerDevant(QPainter &p)
{
    if (m_forme == Couture) {
        // Poulie du moteur, par-dessus la courroie (moteur direct : pas de poulie)
        if (!piecesDe("Courroies").isEmpty()) {
            p.setPen(QPen(QColor("#0F6F74"), 1.5));
            p.setBrush(QColor("#0F6F74"));
            p.drawEllipse(QPointF(568, 388), 9, 9);
        }
        p.setPen(QColor(255, 255, 255, 200));
        p.setFont(QFont("DS Manrope", 9, QFont::Bold));
        Langue::drawText(p, QRectF(462, 362, 96, 48), Qt::AlignCenter, "M");
    } else if (m_forme == Fer) {
        // Manomètre et niveau d'eau de la centrale
        if (!piecesDe("Centrale vapeur").isEmpty()) {
            p.setPen(QPen(QColor("#0F6F74"), 1.5));
            p.setBrush(Qt::white);
            p.drawEllipse(QPointF(470, 250), 13, 13);
            p.drawLine(QPointF(470, 250), QPointF(477, 243));
            p.setBrush(QColor(255, 255, 255, 170));
            p.drawRoundedRect(QRectF(600, 238, 26, 74), 6, 6);
        }
    } else {
        // Grilles d'aération du moteur
        p.setPen(QPen(QColor(255, 255, 255, 170), 2));
        for (int i = 0; i < 4; ++i)
            p.drawLine(QPointF(270 + i * 14, 88), QPointF(270 + i * 14, 132));
    }
}

void MachineDessin::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setTransform(repere());

    dessinerFond(p);

    // Emplacements : ceux sans pièce ne sont dessinés que s'ils font partie de la silhouette.
    // Dessinés du dernier au premier : le premier (prioritaire au clic) est aussi au premier plan.
    const QString choisi = emplacementDe(m_selection);
    for (auto it = m_emplacements.crbegin(); it != m_emplacements.crend(); ++it) {
        const Emplacement &e = *it;
        const bool vide = piecesDe(e.cle).isEmpty();
        if (vide && !e.toujours)
            continue;
        if (!vide && (e.cle == m_survol || e.cle == choisi)) {
            p.setPen(QPen(QColor(21, 153, 154, e.cle == choisi ? 150 : 90), 9,
                          Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPath(e.forme);
        }
        p.setPen(QPen(QColor("#0F6F74"), e.cle == choisi ? 2.5 : 1.2));
        p.setBrush(couleurDe(e.cle));
        p.drawPath(e.forme);
    }

    dessinerDevant(p);

    // Étiquettes : trait vers la pièce + pastille avec le nom (ou « Aiguilles (2) »)
    p.setFont(QFont("DS Manrope", 10, QFont::Bold));
    for (const Emplacement &e : std::as_const(m_emplacements)) {
        const QStringList noms = piecesDe(e.cle);
        if (noms.isEmpty())
            continue;
        const QColor c = couleurDe(e.cle);
        const bool actif = e.cle == m_survol || e.cle == choisi;
        const QPointF bord = e.etiquette.center().x() < e.ancre.x()
                                 ? QPointF(e.etiquette.right(), e.etiquette.center().y())
                                 : QPointF(e.etiquette.left(), e.etiquette.center().y());
        p.setPen(QPen(QColor("#5AA29B"), 1.2, Qt::DashLine));
        p.drawLine(bord, e.ancre);

        p.setPen(QPen(actif ? QColor("#0F6F74") : c, actif ? 2.2 : 1.5));
        p.setBrush(actif ? QColor("#FAF6EF") : QColor(Qt::white));
        p.drawRoundedRect(e.etiquette, 13, 13);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawEllipse(QPointF(e.etiquette.left() + 14, e.etiquette.center().y()), 5, 5);
        p.setPen(QColor("#0F6F74"));
        const QString texte = noms.size() == 1 ? noms.first() : QString("%1 (%2)").arg(e.cle).arg(noms.size());
        const QRectF zoneTexte = e.etiquette.adjusted(26, 0, -6, 0);
        Langue::drawText(p, zoneTexte, Qt::AlignVCenter | Qt::AlignLeft,
                   p.fontMetrics().elidedText(texte, Qt::ElideRight, static_cast<int>(zoneTexte.width())));
    }
}

void MachineDessin::mouseMoveEvent(QMouseEvent *event)
{
    const QString cle = emplacementSous(event->position());
    if (cle != m_survol) {
        m_survol = cle;
        setCursor(cle.isEmpty() ? Qt::ArrowCursor : Qt::PointingHandCursor);
        update();
    }
}

void MachineDessin::mousePressEvent(QMouseEvent *event)
{
    const QString cle = emplacementSous(event->position());
    if (cle.isEmpty())
        return;

    // Plusieurs pièces au même endroit : chaque clic passe à la suivante,
    // le premier clic choisit la plus usée
    const QStringList noms = piecesDe(cle);
    QString choix;
    const int i = noms.indexOf(m_selection);
    if (i >= 0) {
        choix = noms[(i + 1) % noms.size()];
    } else {
        int pireUsure = -1;
        for (const Piece &p : std::as_const(m_listePieces))
            if (noms.contains(p.nom()) && p.usure() > pireUsure) {
                pireUsure = p.usure();
                choix = p.nom();
            }
    }
    setSelection(choix);
    emit pieceCliquee(choix);
}

void MachineDessin::leaveEvent(QEvent *)
{
    m_survol.clear();
    update();
}

// =============================================================================
// piecesdialog
// =============================================================================

PiecesDialog::PiecesDialog(const Equipement &equipement, const Modele *modele, bool sousCadenas,
                           const QString &modeleSaisi, QWidget *parent)
    : QDialog(parent)
    , m_equipement(equipement)
    , m_libelleModele(modele ? modele->libelle() : QString())
    , m_modeleSaisi(modeleSaisi.trimmed())
{
    setWindowTitle(tr("Pièces de « %1 »").arg(equipement.nom()));
    resize(1080, 620);
    setStyleSheet("QDialog { background:white; font-family:'DS Manrope'; color:#16363A; }"
                  "QLabel { color:#4B6461; font-size:12px; }"
                  "QLabel#titre { color:#13878A; font-size:20px; font-weight:bold; }"
                  "QLabel#resume { font-size:13px; }"
                  "QLabel#avis { background:#FBEADB; border:1px solid #F4C29F; border-radius:8px; padding:6px 10px;"
                  " color:#B9561A; }"
                  "QLabel#cadenas { background:#F6E1DA; color:#B4432F; border-radius:8px; padding:4px 10px;"
                  " font-weight:bold; }"
                  "QFrame#panneau { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:12px; }"
                  "QFrame#panneau QLabel { background:transparent; }"
                  "QListWidget { background:white; border:1px solid #EAE2D5; border-radius:8px; font-size:12px;"
                  " color:#16363A; }"
                  "QListWidget::item { padding:3px 4px; }"
                  "QListWidget::item:selected { background:#F3EDE3; color:#13878A; }"
                  "QLabel#nomPiece { color:#13878A; font-size:17px; font-weight:bold; }"
                  "QLabel#statut { font-size:13px; font-weight:bold; }"
                  "QLabel#legende { color:#4B6461; font-size:11px; }"
                  "QSpinBox { background:white; border:1px solid #EAE2D5; border-radius:8px; padding-left:8px;"
                  " min-height:28px; color:#16363A; }"
                  "QPushButton { min-height:30px; border-radius:8px; font-weight:bold; font-size:12px; padding:0 10px; }"
                  "QPushButton#btnChangee { background:#1DA19F; color:white; border:none; }"
                  "QPushButton#btnChangee:hover { background:#13878A; }"
                  "QPushButton#btnSecondaire { background:white; color:#13878A; border:1px solid #DCD2C1; }"
                  "QPushButton#btnSecondaire:hover { background:#F3EDE3; }"
                  "QPushButton#btnSupprimer { background:white; color:#B4432F; border:1px solid #F6E1DA; }"
                  "QPushButton#btnModele { background:#E2712B; color:white; border:none; }"
                  "QPushButton#btnModele:hover { background:#E2712B; }"
                  "QPushButton:disabled { background:#FAF6EF; color:#C4ECE2; border:1px solid #EAE2D5; }");

    // En-tête : titre, modèle, résumé, avis « modèle inconnu »
    auto *titre = new QLabel(tr("Pièces de « %1 »").arg(equipement.nom()));
    titre->setObjectName("titre");
    m_resume = new QLabel;
    m_resume->setObjectName("resume");
    m_resume->setTextFormat(Qt::RichText);
    m_resume->setWordWrap(true);
    m_avis = new QLabel;
    m_avis->setObjectName("avis");
    m_avis->setWordWrap(true);
    m_avis->setTextFormat(Qt::RichText);
    m_avis->setVisible(!modele);
    if (!modele)
        m_avis->setText(m_modeleSaisi.isEmpty()
                            ? tr("Modèle inconnu : la machine a reçu les <b>pièces d'une autre « %1 »</b> de l'atelier "
                                 "(aucune s'il n'y en a pas). Ajoutez ou supprimez des pièces si besoin.")
                                  .arg(equipement.type().toHtmlEscaped())
                            : tr("Le modèle <b>« %1 »</b> n'est pas encore dans l'atelier : la machine a reçu les pièces "
                                 "d'une autre « %2 » (aucune s'il n'y en a pas). Vérifiez-les, puis cliquez sur "
                                 "<b>« Enregistrer comme modèle »</b> : la prochaine machine de ce modèle sera "
                                 "reconnue directement.")
                                  .arg(m_modeleSaisi.toHtmlEscaped(), equipement.type().toHtmlEscaped()));
    auto *entete = new QVBoxLayout;
    entete->setSpacing(4);
    entete->addWidget(titre);
    entete->addWidget(m_resume);
    auto *haut = new QHBoxLayout;
    haut->addLayout(entete, 1);
    if (sousCadenas) {
        auto *cadenas = new QLabel(QStringLiteral("<img src=':/icons/c_lock.png' width='14' height='14'>&nbsp;")
                                    + tr("Sous cadenas : réparation en cours"));
        cadenas->setObjectName("cadenas");
        haut->addWidget(cadenas, 0, Qt::AlignTop);
    }

    // Dessin adapté au type de machine
    m_dessin = new MachineDessin;
    m_dessin->setForme(MachineDessin::formePourType(equipement.type()));
    m_dessin->setMarque(equipement.marque());
    connect(m_dessin, &MachineDessin::pieceCliquee, this, &PiecesDialog::choisir);

    // Panneau de droite : liste des pièces + détail
    auto *panneau = new QFrame;
    panneau->setObjectName("panneau");
    panneau->setFixedWidth(320);

    m_liste = new QListWidget;
    m_liste->setFixedHeight(150);
    m_liste->setIconSize(QSize(12, 12));
    connect(m_liste, &QListWidget::currentRowChanged, this, [this](int ligne) {
        if (ligne >= 0 && ligne < m_pieces.size()) {
            m_dessin->setSelection(m_pieces[ligne].nom());
            majDetail();
        }
    });

    m_nomPiece = new QLabel;
    m_nomPiece->setObjectName("nomPiece");
    m_statut = new QLabel;
    m_statut->setObjectName("statut");
    m_statut->setWordWrap(true);
    m_barre = new QProgressBar;
    m_barre->setRange(0, 100);
    m_barre->setTextVisible(false);
    m_barre->setFixedHeight(10);
    m_dates = new QLabel;
    m_dates->setWordWrap(true);
    m_dates->setTextFormat(Qt::RichText);

    m_duree = new QSpinBox;
    m_duree->setRange(1, 3650);
    m_duree->setSuffix(tr(" jours"));
    m_duree->setMinimumWidth(90);
    m_btnDuree = new QPushButton(tr("Enregistrer"));
    m_btnDuree->setObjectName("btnSecondaire");
    m_btnDuree->setProperty("role", "panneau");   // reste un petit bouton du panneau (pas un bouton de bas de fenêtre)
    m_btnDuree->setToolTip(tr("Enregistrer la nouvelle durée de vie de la pièce"));
    connect(m_btnDuree, &QPushButton::clicked, this, &PiecesDialog::enregistrerDuree);
    auto *ligneDuree = new QHBoxLayout;
    ligneDuree->setSpacing(8);
    ligneDuree->addWidget(new QLabel(tr("<b>Durée de vie</b>")));
    ligneDuree->addWidget(m_duree, 1);
    ligneDuree->addWidget(m_btnDuree);

    m_btnChangee = new QPushButton(tr("Pièce changée"));
    m_btnChangee->setObjectName("btnChangee");
    m_btnChangee->setProperty("role", "panneau");
    m_btnChangee->setToolTip(tr("La pièce vient d'être remplacée : son usure repart de zéro"));
    connect(m_btnChangee, &QPushButton::clicked, this, &PiecesDialog::pieceChangee);

    auto *btnAjouter = new QPushButton(tr("+  Ajouter une pièce"));
    btnAjouter->setObjectName("btnSecondaire");
    connect(btnAjouter, &QPushButton::clicked, this, &PiecesDialog::ajouterPiece);
    m_btnSupprimer = new QPushButton(tr("Supprimer"));
    m_btnSupprimer->setObjectName("btnSupprimer");
    connect(m_btnSupprimer, &QPushButton::clicked, this, &PiecesDialog::supprimerPiece);
    auto *ligneGestion = new QHBoxLayout;
    ligneGestion->addWidget(btnAjouter, 1);
    ligneGestion->addWidget(m_btnSupprimer);

    m_btnModele = new QPushButton(tr("Enregistrer comme modèle"));
    m_btnModele->setObjectName("btnModele");
    m_btnModele->setProperty("role", "panneau");
    m_btnModele->setToolTip(tr("Ajoute ce modèle et ses pièces au catalogue"));
    m_btnModele->setVisible(!modele);
    connect(m_btnModele, &QPushButton::clicked, this, &PiecesDialog::enregistrerModele);

    auto *legende = new QLabel(tr("<span style='color:#13878A;'>●</span> Bon état &nbsp; <span style='color:#E2712B;'>●</span> Bientôt à changer &nbsp; "
                                  "<span style='color:#B4432F;'>●</span> À changer<br>Usure = jours depuis le changement ÷ durée de vie"));
    legende->setObjectName("legende");
    legende->setWordWrap(true);

    auto *v = new QVBoxLayout(panneau);
    v->setContentsMargins(14, 14, 14, 14);
    v->setSpacing(8);
    v->addWidget(m_liste);
    v->addLayout(ligneGestion);
    v->addSpacing(4);
    v->addWidget(m_nomPiece);
    v->addWidget(m_statut);
    v->addWidget(m_barre);
    v->addWidget(m_dates);
    v->addLayout(ligneDuree);
    v->addWidget(m_btnChangee);
    v->addStretch();
    v->addWidget(m_btnModele);
    v->addWidget(legende);

    auto *corps = new QHBoxLayout;
    corps->setSpacing(16);
    corps->addWidget(m_dessin, 1);
    corps->addWidget(panneau);

    auto *racine = new QVBoxLayout(this);
    racine->setContentsMargins(22, 18, 22, 18);
    racine->setSpacing(12);
    racine->addLayout(haut);
    racine->addWidget(m_avis);
    racine->addLayout(corps, 1);

    if (charger()) {
        // Sélection de départ : la pièce la plus usée
        const auto plusUsee = std::max_element(m_pieces.cbegin(), m_pieces.cend(),
                                               [](const Piece &a, const Piece &b) { return a.usure() < b.usure(); });
        if (plusUsee != m_pieces.cend())
            choisir(plusUsee->nom());
    }
    majDetail();
}

bool PiecesDialog::charger()
{
    m_pieces = Piece::lister(m_equipement.id(), &m_erreur);
    m_dessin->setPieces(m_pieces);
    remplirListe();
    majResume();
    return m_erreur.isEmpty();
}

void PiecesDialog::remplirListe()
{
    const QSignalBlocker blocage(m_liste);
    m_liste->clear();
    for (const Piece &p : std::as_const(m_pieces)) {
        QString texte = QString("%1  ·  %2 %").arg(p.nom()).arg(p.usure());
        if (m_dessin->emplacementDe(p.nom()).isEmpty())
            texte += tr("  (hors dessin)");
        m_liste->addItem(new QListWidgetItem(pastille(couleurNiveau(p.niveau())), texte));
    }
    const int i = indexSelection();
    if (i >= 0)
        m_liste->setCurrentRow(i);
}

void PiecesDialog::majResume()
{
    int aChanger = 0, bientot = 0;
    for (const Piece &p : std::as_const(m_pieces)) {
        if (p.niveau() == Piece::AChanger)
            ++aChanger;
        else if (p.niveau() == Piece::Bientot)
            ++bientot;
    }
    QStringList parties;
    if (aChanger)
        parties << QString("<span style='color:#B4432F;font-weight:bold;'>%1</span>")
                       .arg(pluriel(aChanger, tr("pièce à changer"), tr("pièces à changer")));
    if (bientot)
        parties << QString("<span style='color:#E2712B;font-weight:bold;'>%1</span>")
                       .arg(pluriel(bientot, tr("pièce bientôt usée"), tr("pièces bientôt usées")));
    if (parties.isEmpty() && !m_pieces.isEmpty())
        parties << QString("<span style='color:#13878A;font-weight:bold;'>%1</span>")
                       .arg(tr("Toutes les pièces sont en bon état"));
    if (m_pieces.isEmpty())
        parties << tr("Aucune pièce : cliquez sur « + Ajouter une pièce »");

    const QString modele = m_libelleModele.isEmpty()
                               ? tr("Modèle inconnu")
                               : QString("<b>%1</b>").arg(m_libelleModele.toHtmlEscaped());
    m_resume->setText(QString("%1 · %2 · %3 · %4")
                          .arg(modele, m_equipement.type().toHtmlEscaped(),
                               pluriel(m_pieces.size(), tr("pièce"), tr("pièces")), parties.join(" · ")));
}

int PiecesDialog::indexSelection() const
{
    for (int i = 0; i < m_pieces.size(); ++i)
        if (m_pieces[i].nom() == m_dessin->selection())
            return i;
    return -1;
}

void PiecesDialog::choisir(const QString &nomPiece)
{
    m_dessin->setSelection(nomPiece);
    const QSignalBlocker blocage(m_liste);
    m_liste->setCurrentRow(indexSelection());
    majDetail();
}

void PiecesDialog::majDetail()
{
    const int i = indexSelection();
    const bool ok = i >= 0;
    m_duree->setEnabled(ok);
    m_btnDuree->setEnabled(ok);
    m_btnChangee->setEnabled(ok);
    m_btnSupprimer->setEnabled(ok);

    if (!ok) {
        m_nomPiece->setText(tr("Aucune pièce choisie"));
        m_statut->setStyleSheet("color:#4B6461;");
        m_statut->setText(m_erreur.isEmpty() ? tr("Cliquez sur une pièce du dessin ou de la liste.")
                                             : tr("Lecture des pièces impossible :\n%1").arg(m_erreur));
        m_barre->setValue(0);
        m_dates->clear();
        return;
    }

    const Piece &p = m_pieces[i];
    const QString couleur = couleurNiveau(p.niveau());
    const int restant = p.joursRestants();
    QString statut;
    if (p.niveau() == Piece::AChanger)
        statut = restant < 0 ? tr("À changer · en retard de %1").arg(pluriel(-restant, "jour", "jours"))
                             : tr("À changer aujourd'hui");
    else if (p.niveau() == Piece::Bientot)
        statut = tr("Bientôt à changer · encore %1").arg(pluriel(restant, "jour", "jours"));
    else
        statut = tr("Bon état · encore %1").arg(pluriel(restant, "jour", "jours"));

    m_nomPiece->setText(p.nom());
    m_statut->setStyleSheet(QString("color:%1;").arg(couleur));
    m_statut->setText(statut);
    m_barre->setValue(qMin(100, p.usure()));
    m_barre->setStyleSheet(QString("QProgressBar{background:#F3EDE3;border:none;border-radius:5px;}"
                                   "QProgressBar::chunk{background:%1;border-radius:5px;}").arg(couleur));
    QString dates = tr("Usure : <b>%1 %</b> · changée le <b>%2</b> (il y a %3)")
                        .arg(p.usure())
                        .arg(p.dateChangement().toString("dd/MM/yyyy"), pluriel(p.joursEcoules(), "jour", "jours"));
    if (p.aChaqueEntretien())
        dates += tr("<br>Remise à neuf à chaque entretien du planning");
    m_dates->setText(dates);
    m_duree->setValue(p.dureeVie());
}

void PiecesDialog::pieceChangee()
{
    const int i = indexSelection();
    if (i < 0)
        return;
    const auto reponse = Fenetre::question(
        this, tr("Pièce changée"),
        tr("Confirmer que « %1 » vient d'être changée aujourd'hui ?").arg(m_pieces[i].nom()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (reponse != QMessageBox::Yes)
        return;

    Piece p = m_pieces[i];
    if (!p.marquerChangee()) {
        Fenetre::critical(this, tr("Pièce changée"), tr("L'opération a échoué :\n%1").arg(p.derniereErreur()));
        return;
    }
    charger();
    majDetail();
}

void PiecesDialog::enregistrerDuree()
{
    const int i = indexSelection();
    if (i < 0)
        return;
    Piece p = m_pieces[i];
    if (!p.modifierDureeVie(m_duree->value())) {
        Fenetre::critical(this, tr("Durée de vie"), tr("L'opération a échoué :\n%1").arg(p.derniereErreur()));
        return;
    }
    charger();
    majDetail();
}

void PiecesDialog::ajouterPiece()
{
    // Petite fenêtre : nom, durée de vie, changée à chaque entretien
    QDialog saisie(this);
    saisie.setWindowTitle(tr("Ajouter une pièce"));
    auto *nom = new QLineEdit;
    nom->setMaxLength(30);
    nom->setPlaceholderText(tr("Ex. : Coupe-fil, Plaque à aiguille…"));
    auto *duree = new QSpinBox;
    duree->setRange(1, 3650);
    duree->setValue(90);
    duree->setSuffix(tr(" jours"));
    auto *entretien = new QCheckBox(tr("Changée à chaque entretien"));
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(boutons, &QDialogButtonBox::accepted, &saisie, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, &saisie, &QDialog::reject);
    auto *form = new QFormLayout(&saisie);
    form->addRow(tr("Nom de la pièce"), nom);
    form->addRow(tr("Durée de vie"), duree);
    form->addRow(QString(), entretien);
    form->addRow(boutons);
    if (saisie.exec() != QDialog::Accepted)
        return;

    const QString texte = nom->text().trimmed();
    if (texte.size() < 2) {
        Fenetre::warning(this, tr("Ajouter une pièce"), tr("Le nom doit contenir au moins 2 caractères."));
        return;
    }
    // Pièce neuve : considérée changée aujourd'hui
    Piece p(m_equipement.id(), texte, QDate::currentDate(), duree->value(), entretien->isChecked());
    if (!p.ajouter()) {
        Fenetre::critical(this, tr("Ajouter une pièce"), tr("L'ajout a échoué :\n%1").arg(p.derniereErreur()));
        return;
    }
    charger();
    choisir(texte);
}

void PiecesDialog::supprimerPiece()
{
    const int i = indexSelection();
    if (i < 0)
        return;
    if (Fenetre::question(this, tr("Supprimer la pièce"),
                              tr("Supprimer « %1 » des pièces de cette machine ?").arg(m_pieces[i].nom()),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes)
        return;

    Piece p = m_pieces[i];
    if (!p.supprimer()) {
        Fenetre::critical(this, tr("Supprimer la pièce"), tr("La suppression a échoué :\n%1").arg(p.derniereErreur()));
        return;
    }
    m_dessin->setSelection(QString());
    charger();
    majDetail();
}

void PiecesDialog::enregistrerModele()
{
    if (m_pieces.isEmpty()) {
        Fenetre::warning(this, tr("Enregistrer comme modèle"), tr("Ajoutez d'abord les pièces de la machine."));
        return;
    }
    bool ok = false;
    QString marque = m_equipement.marque().trimmed();
    if (marque.isEmpty()) {
        marque = QInputDialog::getText(this, tr("Enregistrer comme modèle"), tr("Marque de la machine :"),
                                       QLineEdit::Normal, QString(), &ok).trimmed();
        if (!ok || marque.isEmpty())
            return;
    }
    const QString reference = QInputDialog::getText(this, tr("Enregistrer comme modèle"),
                                                    tr("Référence du modèle %1 (ex. : DDL-8700) :").arg(marque),
                                                    QLineEdit::Normal, m_modeleSaisi, &ok).trimmed();
    if (!ok)
        return;
    if (Modele::normaliser(reference).size() < 2) {
        Fenetre::warning(this, tr("Enregistrer comme modèle"), tr("La référence doit contenir au moins 2 lettres ou chiffres."));
        return;
    }

    Modele m(marque, reference, m_equipement.type(), tr("Ajouté depuis l'atelier"));
    if (!m.creerDepuisMachine(m_equipement.id())) {
        Fenetre::critical(this, tr("Enregistrer comme modèle"), tr("L'enregistrement a échoué :\n%1").arg(m.derniereErreur()));
        return;
    }
    m_libelleModele = m.libelle();
    m_btnModele->hide();
    m_avis->setStyleSheet("background:#F3EDE3; border:1px solid #3F7A58; color:#16363A;");
    m_avis->setText(tr("<b>%1</b> est maintenant dans le catalogue avec %2 : "
                       "la prochaine machine de ce modèle les recevra automatiquement.")
                        .arg(m.libelle().toHtmlEscaped(), pluriel(m_pieces.size(), tr("pièce"), tr("pièces"))));
    majResume();
}

// =============================================================================
// planningdialog : calendrier de la semaine (même style que le planning des employés)
//                  + demandes d'entretien (signaler une machine, accepter = l'IA place l'entretien)
// =============================================================================

PlanningDialog::PlanningDialog(QWidget *parent)
    : QDialog(parent)
    , m_debut(QDate::currentDate())
    , m_lundi(QDate::currentDate().addDays(1 - QDate::currentDate().dayOfWeek()))
{
    setWindowTitle(tr("Planning d'entretien"));
    resize(1320, 780);
    setObjectName("fenetrePlanningEq");
    setStyleSheet("QDialog#fenetrePlanningEq { background:#FAF6EF; font-family:'DS Manrope'; color:#16363A; }"
                  "QLabel { color:#4B6461; font-size:12px; background:transparent; }"
                  "QFrame#entetePlanningEq { background:#13878A; border:none; }"
                  "QLabel#titre { color:white; font-family:'DS Playfair'; font-size:26px; font-weight:bold; }"
                  "QLabel#regles { color:rgba(255,255,255,0.88); font-size:13px; }"
                  "QLabel#resume { color:white; font-size:13px; font-weight:bold; border:1px solid rgba(255,255,255,0.7);"
                  " border-radius:17px; padding:0 16px; }"
                  "QFrame#cartePlanningEq { background:white; border:1px solid #EAE2D5; border-radius:16px; }"
                  "QLabel#titreCarte { color:#13878A; font-size:15px; font-weight:bold; }"
                  "QLabel#semaine { color:#13878A; font-size:15px; font-weight:bold; }"
                  "QScrollArea { border:none; background:transparent; }"
                  "QWidget#listeDemandes { background:transparent; }"
                  "QFrame#piedPlanningEq { background:white; border:none; border-top:1px solid #EAE2D5; }"
                  "QLabel#info { color:#4B6461; font-size:12px; }"
                  "QPushButton#fleche { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:10px; color:#13878A;"
                  " font-size:16px; font-weight:bold; min-width:34px; min-height:34px; }"
                  "QPushButton#fleche:hover { background:#F3EDE3; }"
                  "QPushButton#btnAujourdhui { background:#E2712B; color:white; border:none; border-radius:10px; font-weight:bold;"
                  " font-size:12px; min-height:34px; padding:0 16px; }"
                  "QPushButton#btnSignaler { background:#E2712B; color:white; border:none; border-radius:12px; font-weight:bold;"
                  " font-size:13px; min-height:40px; padding:0 16px; }"
                  "QPushButton#btnSignaler:hover { background:#C95F1E; }"
                  "QPushButton#btnFermer { background:white; color:#13878A; border:1px solid #DCD2C1; border-radius:12px;"
                  " font-weight:bold; font-size:13px; min-height:46px; padding:0 26px; }"
                  "QPushButton#btnFermer:hover { background:#F3EDE3; }"
                  "QPushButton#btnGenerer { background:#13878A; color:white; border:none; border-radius:12px;"
                  " font-weight:bold; font-size:13px; min-height:46px; padding:0 26px; }"
                  "QPushButton#btnGenerer:hover { background:#0F6F74; }");

    // ---- Bandeau ----
    auto *entete = new QFrame;
    entete->setObjectName("entetePlanningEq");
    entete->setFixedHeight(96);
    auto *titre = new QLabel(tr("Planning d'entretien"));
    titre->setObjectName("titre");
    auto *regles = new QLabel(tr("Un employé signale une machine, vous acceptez : l'IA choisit le jour, l'heure et un "
                                 "technicien libre, et l'ajoute à son planning. Pas d'entretien le dimanche."));
    regles->setObjectName("regles");
    regles->setWordWrap(true);
    auto *textes = new QVBoxLayout;
    textes->setSpacing(2);
    textes->addWidget(titre);
    textes->addWidget(regles);
    m_resume = new QLabel;
    m_resume->setObjectName("resume");
    m_resume->setTextFormat(Qt::RichText);
    m_resume->setFixedHeight(36);
    auto *hEntete = new QHBoxLayout(entete);
    hEntete->setContentsMargins(30, 12, 30, 14);
    hEntete->addLayout(textes, 1);
    hEntete->addWidget(m_resume, 0, Qt::AlignVCenter);

    // ---- Carte de gauche : la semaine ----
    auto *carte = new QFrame;
    carte->setObjectName("cartePlanningEq");
    auto *btnPrec = new QPushButton("‹");
    btnPrec->setObjectName("fleche");
    btnPrec->setCursor(Qt::PointingHandCursor);
    btnPrec->setToolTip(tr("Semaine précédente"));
    auto *btnSuiv = new QPushButton("›");
    btnSuiv->setObjectName("fleche");
    btnSuiv->setCursor(Qt::PointingHandCursor);
    btnSuiv->setToolTip(tr("Semaine suivante"));
    m_lblSemaine = new QLabel;
    m_lblSemaine->setObjectName("semaine");
    m_lblSemaine->setMinimumWidth(200);
    m_lblSemaine->setAlignment(Qt::AlignCenter);
    auto *btnAuj = new QPushButton(tr("Aujourd'hui"));
    btnAuj->setObjectName("btnAujourdhui");
    btnAuj->setCursor(Qt::PointingHandCursor);
    auto *legende = new QLabel(QStringList{ pastille("#C2861E", tr("Entretien avec technicien")),
                                            pastille("#0F6F74", tr("Entretien prévu")),
                                            pastille("#1DA19F", tr("Entretien fait")) }
                                   .join("&nbsp;&nbsp;&nbsp;"));
    legende->setTextFormat(Qt::RichText);
    auto *hautCarte = new QHBoxLayout;
    hautCarte->setSpacing(8);
    hautCarte->addWidget(btnPrec);
    hautCarte->addWidget(m_lblSemaine);
    hautCarte->addWidget(btnSuiv);
    hautCarte->addSpacing(6);
    hautCarte->addWidget(btnAuj);
    hautCarte->addStretch();
    hautCarte->addWidget(legende);

    m_semaine = new CalendrierSemaine;
    m_semaine->setHeures(7, 19);
    m_semaine->setModeListe(true);   // une carte par machine, dans l'ordre des heures
    m_semaine->clicEvenement = [this](const EvenementCalendrier &e) { cliquerEvenement(e); };

    auto *vCarte = new QVBoxLayout(carte);
    vCarte->setContentsMargins(16, 14, 16, 12);
    vCarte->setSpacing(10);
    vCarte->addLayout(hautCarte);
    vCarte->addWidget(m_semaine, 1);

    // ---- Colonne de droite : demandes d'entretien ----
    auto *carteDem = new QFrame;
    carteDem->setObjectName("cartePlanningEq");
    carteDem->setFixedWidth(330);
    auto *titreDem = new QLabel(tr("Demandes d'entretien"));
    titreDem->setObjectName("titreCarte");
    auto *btnSignaler = new QPushButton(tr("Signaler une machine"));
    btnSignaler->setObjectName("btnSignaler");
    btnSignaler->setCursor(Qt::PointingHandCursor);
    btnSignaler->setToolTip(tr("Dire qu'une machine a besoin d'un entretien, et pourquoi"));
    connect(btnSignaler, &QPushButton::clicked, this, [this] { signaler(); });
    auto *listeDem = new QWidget;
    listeDem->setObjectName("listeDemandes");
    m_listeDemandes = new QVBoxLayout(listeDem);
    m_listeDemandes->setContentsMargins(0, 0, 4, 0);
    m_listeDemandes->setSpacing(10);
    auto *defil = new QScrollArea;
    defil->setWidgetResizable(true);
    defil->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    defil->setWidget(listeDem);
    auto *vDem = new QVBoxLayout(carteDem);
    vDem->setContentsMargins(16, 14, 12, 14);
    vDem->setSpacing(10);
    vDem->addWidget(titreDem);
    vDem->addWidget(btnSignaler);
    vDem->addWidget(defil, 1);

    auto *corps = new QHBoxLayout;
    corps->setContentsMargins(24, 18, 24, 18);
    corps->setSpacing(16);
    corps->addWidget(carte, 1);
    corps->addWidget(carteDem);

    // ---- Barre du bas ----
    m_info = new QLabel(tr("Cliquez sur un entretien pour le déplacer ou le marquer fait. "
                           "« Générer le planning » répartit les entretiens réguliers des 30 prochains jours."));
    m_info->setObjectName("info");
    m_info->setWordWrap(true);
    m_info->setTextFormat(Qt::RichText);

    auto *btnFermer = new QPushButton(tr("Fermer"));
    btnFermer->setObjectName("btnFermer");
    btnFermer->setProperty("role", "propre");
    btnFermer->setCursor(Qt::PointingHandCursor);
    btnFermer->setToolTip(tr("Fermer le planning et revenir aux équipements"));
    connect(btnFermer, &QPushButton::clicked, this, &QDialog::accept);

    auto *btnGenerer = new QPushButton(tr("Générer le planning"));
    btnGenerer->setObjectName("btnGenerer");
    btnGenerer->setProperty("role", "propre");
    btnGenerer->setCursor(Qt::PointingHandCursor);
    btnGenerer->setToolTip(tr("Répartir automatiquement les entretiens des 30 prochains jours"));
    connect(btnGenerer, &QPushButton::clicked, this, &PlanningDialog::generer);

    auto *pied = new QFrame;
    pied->setObjectName("piedPlanningEq");
    pied->setFixedHeight(84);
    auto *hPied = new QHBoxLayout(pied);
    hPied->setContentsMargins(30, 0, 30, 0);
    hPied->setSpacing(12);
    hPied->addWidget(m_info, 1);
    hPied->addWidget(btnFermer);
    hPied->addWidget(btnGenerer);

    auto *racine = new QVBoxLayout(this);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(0);
    racine->addWidget(entete);
    racine->addLayout(corps, 1);
    racine->addWidget(pied);

    connect(btnPrec, &QPushButton::clicked, this, [this] { m_lundi = m_lundi.addDays(-7); afficherSemaine(); });
    connect(btnSuiv, &QPushButton::clicked, this, [this] { m_lundi = m_lundi.addDays(7); afficherSemaine(); });
    connect(btnAuj, &QPushButton::clicked, this, [this] {
        m_lundi = QDate::currentDate().addDays(1 - QDate::currentDate().dayOfWeek());
        afficherSemaine();
    });

    charger();
}

const Equipement *PlanningDialog::machine(int idEquipement) const
{
    for (const Equipement &e : m_machines)
        if (e.id() == idEquipement)
            return &e;
    return nullptr;
}

int PlanningDialog::indexDe(int idPlanning) const
{
    for (int i = 0; i < m_planning.size(); ++i)
        if (m_planning[i].id() == idPlanning)
            return i;
    return -1;
}

void PlanningDialog::informer(const QString &html)
{
    m_info->setText(html);
}

void PlanningDialog::ouvrirDemande(int idEquipement)
{
    for (const DemandeEntretien &d : std::as_const(m_demandes))
        if (d.idEquipement == idEquipement && d.jour.isValid()) {
            m_lundi = d.jour.addDays(1 - d.jour.dayOfWeek());
            afficherSemaine();
        }
    for (QWidget *w : findChildren<QFrame *>("carteDemande"))
        if (w->property("idEquipement").toInt() == idEquipement)
            w->setStyleSheet(w->styleSheet().replace("border:1px solid #EAE2D5", "border:2px solid #E2712B"));
}

bool PlanningDialog::charger()
{
    QString erreur;
    m_machines = Equipement::lister(&erreur);
    if (erreur.isEmpty()) {
        const QMap<int, Cadenas> cadenas = Cadenas::actifs(&erreur);
        m_sousCadenas = QSet<int>(cadenas.keyBegin(), cadenas.keyEnd());
    }
    if (erreur.isEmpty())
        m_planning = Planning::lister(m_debut, m_debut.addDays(NB_JOURS - 1), &erreur);
    if (!erreur.isEmpty()) {
        informer(tr("<b style='color:#B4432F;'>Lecture impossible</b> · %1").arg(erreur.toHtmlEscaped()));
        m_planning.clear();
    }
    QString errDem;
    m_demandes = DemandeEntretien::lister(&errDem);

    const int faits = std::count_if(m_planning.cbegin(), m_planning.cend(), [](const Planning &p) { return p.fait(); });
    const int attente = std::count_if(m_demandes.cbegin(), m_demandes.cend(),
                                      [](const DemandeEntretien &d) { return d.statut == "En attente"; });
    m_resume->setText(tr("<b>%1</b> · %2 · %3")
                          .arg(pluriel(m_planning.size() - faits, tr("entretien prévu"), tr("entretiens prévus")),
                               pluriel(faits, tr("entretien fait"), tr("entretiens faits")),
                               pluriel(attente, tr("demande en attente"), tr("demandes en attente"))));
    afficherDemandes();
    afficherSemaine();
    return erreur.isEmpty();
}

void PlanningDialog::afficherSemaine()
{
    const QDate samedi = m_lundi.addDays(5);
    const QLocale fr(QLocale::French);
    m_lblSemaine->setText(m_lundi.month() == samedi.month()
                              ? QString("%1 – %2").arg(m_lundi.day()).arg(fr.toString(samedi, "d MMMM yyyy"))
                              : QString("%1 – %2").arg(fr.toString(m_lundi, "d MMM"), fr.toString(samedi, "d MMM yyyy")));

    // entretiens prévus de la semaine (la semaine affichée peut sortir des 30 jours chargés)
    QList<Planning> semaine;
    for (const Planning &p : std::as_const(m_planning))
        if (p.datePrevue() >= m_lundi && p.datePrevue() <= samedi) semaine << p;
    const QDate finCharge = m_debut.addDays(NB_JOURS - 1);
    if (m_lundi < m_debut || samedi > finCharge)   // jours hors des 30 jours chargés : relus dans la base
        for (const Planning &p : Planning::lister(m_lundi, samedi))
            if (p.datePrevue() < m_debut || p.datePrevue() > finCharge) semaine << p;

    QList<EvenementCalendrier> ev;
    QSet<int> avecTechnicien;
    for (const DemandeEntretien &d : std::as_const(m_demandes)) {
        if (d.statut != "Planifiée" || !d.jour.isValid() || d.jour < m_lundi || d.jour > samedi) continue;
        avecTechnicien.insert(d.idEquipement);
        EvenementCalendrier e;
        e.jour = d.jour;
        e.debut = d.debut;
        e.fin = d.fin;
        e.titre = d.machine;
        e.detail = d.technicien;
        e.couleur = QColor("#C2861E");
        const QStringList m = d.technicien.split(' ', Qt::SkipEmptyParts);
        if (!m.isEmpty()) e.initiales << (m.size() > 1 ? QString(m.first().at(0)) + m.last().at(0) : m.first().left(2));
        e.infobulle = tr("%1 (%2)\nTechnicien : %3\nPourquoi : %4\nDemandé par %5\n\nClic : entretien fait, déplacer")
                          .arg(d.machine, Identifiant::formater("EQP", d.idEquipement), d.technicien, d.description, d.demandeur);
        e.donnee = QVariantMap{{"demande", d.idEquipement}};
        ev << e;
    }
    for (const Planning &p : std::as_const(semaine)) {
        if (!p.fait() && avecTechnicien.contains(p.idEquipement())) continue;   // déjà montré avec son technicien
        const Equipement *m = machine(p.idEquipement());
        EvenementCalendrier e;
        e.jour = p.datePrevue();
        e.titre = m ? m->nom() : Identifiant::formater("EQP", p.idEquipement());
        e.detail = m ? m->type() : QString();
        e.couleur = p.fait() ? QColor("#1DA19F") : QColor("#0F6F74");
        e.infobulle = tr("%1\n%2\n\nClic : entretien fait, déplacer").arg(e.titre, p.fait() ? tr("Entretien fait") : tr("Entretien prévu"));
        e.donnee = QVariantMap{{"planning", p.id()}};
        ev << e;
    }
    m_semaine->setSemaine(m_lundi, 6);
    m_semaine->setEvenements(ev);
}

// Une carte par demande : machine, qui, pourquoi, et selon le statut : Accepter / Refuser, ou le créneau choisi par l'IA
void PlanningDialog::afficherDemandes()
{
    while (QLayoutItem *it = m_listeDemandes->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }
    if (m_demandes.isEmpty()) {
        auto *vide = new QLabel(tr("Aucune demande pour le moment.\nUn employé qui remarque un problème sur une machine "
                                   "la signale ici : la demande arrive dans les notifications."));
        vide->setWordWrap(true);
        vide->setStyleSheet("color:#8C918A;font-size:12px;padding:8px 2px;");
        m_listeDemandes->addWidget(vide);
    }
    const QLocale fr(QLocale::French);
    for (const DemandeEntretien &d : std::as_const(m_demandes)) {
        auto *c = new QFrame;
        c->setObjectName("carteDemande");
        c->setProperty("idEquipement", d.idEquipement);
        const QString accent = d.statut == "Planifiée" ? "#C2861E" : d.statut == "Refusée" ? "#B4432F" : "#E2712B";
        c->setStyleSheet(QString("QFrame#carteDemande{background:#FFFDF8;border:1px solid #EAE2D5;border-left:4px solid %1;border-radius:12px;}"
                                 "QFrame#carteDemande QPushButton{border-radius:9px;font-weight:bold;font-size:12px;min-height:30px;padding:0 12px;}")
                             .arg(accent));
        auto *v = new QVBoxLayout(c);
        v->setContentsMargins(12, 10, 12, 10);
        v->setSpacing(4);
        auto *haut = new QHBoxLayout;
        auto *nom = new QLabel(QString("<b style='color:#16363A;font-size:13px;'>%1</b>&nbsp; <span style='color:#8C918A;'>%2</span>")
                                   .arg(d.machine.toHtmlEscaped(), Identifiant::formater("EQP", d.idEquipement)));
        nom->setTextFormat(Qt::RichText);
        haut->addWidget(nom, 1);
        auto *statut = new QLabel(d.urgente && d.statut == "En attente" ? tr("Urgent") : tr(qPrintable(d.statut)));
        statut->setStyleSheet(QString("color:%1;background:%2;border-radius:9px;padding:2px 9px;font-size:11px;font-weight:bold;")
                                  .arg(accent, d.statut == "Planifiée" ? "#F6EACB" : d.statut == "Refusée" ? "#F6E1DA" : "#FBEADB"));
        haut->addWidget(statut);
        v->addLayout(haut);
        auto *qui = new QLabel(tr("Signalée par %1 · %2").arg(d.demandeur.isEmpty() ? tr("un employé") : d.demandeur,
                                                                fr.toString(d.dateDemande, "d MMM, HH:mm")));
        qui->setStyleSheet("color:#8C918A;font-size:11px;");
        v->addWidget(qui);
        auto *pourquoi = new QLabel(d.description);
        pourquoi->setWordWrap(true);
        pourquoi->setStyleSheet("color:#16363A;font-size:12px;");
        v->addWidget(pourquoi);
        if (d.statut == "Planifiée") {
            auto *quand = new QLabel(tr("<b style='color:#13878A;'>%1 · %2 – %3</b><br>%4")
                                         .arg(fr.toString(d.jour, "dddd d MMMM"), d.debut.toString("HH:mm"), d.fin.toString("HH:mm"),
                                              d.technicien.toHtmlEscaped()));
            quand->setTextFormat(Qt::RichText);
            quand->setWordWrap(true);
            quand->setStyleSheet("background:#F3EDE3;border-radius:8px;padding:6px 8px;font-size:12px;color:#4B6461;");
            v->addWidget(quand);
            if (!d.explication.isEmpty()) {
                auto *ia = new QLabel(tr("Choix de l'IA : %1").arg(d.explication));
                ia->setWordWrap(true);
                ia->setStyleSheet("color:#4B6461;font-size:11px;font-style:italic;");
                v->addWidget(ia);
            }
        }
        auto *boutons = new QHBoxLayout;
        boutons->setSpacing(6);
        boutons->addStretch();
        const int id = d.idEquipement;
        auto bouton = [&](const QString &texte, const QString &style, const QString &aide, std::function<void()> action) {
            auto *b = new QPushButton(texte);
            b->setStyleSheet(style);
            b->setCursor(Qt::PointingHandCursor);
            b->setToolTip(aide);
            connect(b, &QPushButton::clicked, this, action);
            boutons->addWidget(b);
        };
        const QString clair = "QPushButton{background:white;color:#13878A;border:1px solid #DCD2C1;} QPushButton:hover{background:#F3EDE3;}";
        const QString fonce = "QPushButton{background:#13878A;color:white;border:none;} QPushButton:hover{background:#0F6F74;}";
        if (d.statut == "En attente") {
            bouton(tr("Refuser"), clair, tr("Refuser cette demande"), [this, id] { refuser(id); });
            bouton(tr("Accepter"), fonce, tr("L'IA choisit le jour, l'heure et le technicien"), [this, id] { accepter(id); });
        } else if (d.statut == "Planifiée") {
            bouton(tr("Replanifier"), clair, tr("Demander à l'IA un autre créneau"), [this, id] { accepter(id); });
        } else {
            bouton(tr("Retirer"), clair, tr("Retirer cette demande de la liste"), [this, id] {
                DemandeEntretien::effacer(id);
                charger();
            });
        }
        v->addLayout(boutons);
        m_listeDemandes->addWidget(c);
    }
    m_listeDemandes->addStretch(1);
}

// Un employé signale une machine : laquelle, qui, pourquoi (obligatoire), urgent ou non
void PlanningDialog::signaler()
{
    if (m_machines.isEmpty()) {
        Fenetre::information(this, tr("Signaler une machine"), tr("Aucune machine dans la base."));
        return;
    }
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Signaler une machine"));
    dlg.setObjectName("dlgSignalerEq");
    dlg.setStyleSheet("QDialog#dlgSignalerEq{background:#FAF6EF;font-family:'DS Manrope';}"
                      "QLabel{color:#4B6461;font-size:12px;font-weight:600;background:transparent;}"
                      "QLabel#titre{color:#13878A;font-family:'DS Playfair';font-size:22px;font-weight:bold;}"
                      "QComboBox,QTextEdit{background:white;border:1px solid #EAE2D5;border-radius:10px;padding:6px 10px;color:#16363A;font-size:13px;}"
                      "QComboBox:focus,QTextEdit:focus{border:1.5px solid #13878A;}"
                      "QCheckBox{color:#16363A;font-size:13px;}"
                      "QPushButton{border-radius:12px;font-weight:bold;font-size:13px;min-height:42px;padding:0 22px;}");
    auto *titre = new QLabel(tr("Signaler une machine"));
    titre->setObjectName("titre");
    auto *cbMachine = new QComboBox;
    for (const Equipement &e : std::as_const(m_machines))
        cbMachine->addItem(QString("%1 · %2").arg(Identifiant::formater("EQP", e.id()), e.nom()), e.id());
    auto *cbQui = new QComboBox;
    for (const auto &t : Cadenas::techniciens()) cbQui->addItem(t.second, t.first);
    if (cbQui->count() == 0) cbQui->addItem(tr("Employé"), -1);
    auto *txt = new QTextEdit;
    txt->setPlaceholderText(tr("Pourquoi a-t-elle besoin d'un entretien ? (bruit, fil qui casse, aiguille tordue, fuite d'huile...)"));
    txt->setFixedHeight(110);
    auto *urgent = new QCheckBox(tr("Urgent : la machine ne peut plus travailler"));
    auto *btnAnnuler = new QPushButton(tr("Annuler"));
    btnAnnuler->setStyleSheet("QPushButton{background:white;color:#13878A;border:1px solid #DCD2C1;} QPushButton:hover{background:#F3EDE3;}");
    auto *btnEnvoyer = new QPushButton(tr("Envoyer la demande"));
    btnEnvoyer->setStyleSheet("QPushButton{background:#E2712B;color:white;border:none;} QPushButton:hover{background:#C95F1E;}");
    for (auto *b : {btnAnnuler, btnEnvoyer}) b->setCursor(Qt::PointingHandCursor);
    connect(btnAnnuler, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(btnEnvoyer, &QPushButton::clicked, &dlg, [&] {
        if (txt->toPlainText().trimmed().size() < 5) {
            Fenetre::warning(&dlg, tr("Signaler une machine"), tr("Décrivez en quelques mots pourquoi la machine a besoin d'un entretien."));
            return;
        }
        dlg.accept();
    });
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(26, 22, 26, 22);
    v->setSpacing(8);
    v->addWidget(titre);
    v->addWidget(new QLabel(tr("Machine")));
    v->addWidget(cbMachine);
    v->addWidget(new QLabel(tr("Signalée par")));
    v->addWidget(cbQui);
    v->addWidget(new QLabel(tr("Description du problème")));
    v->addWidget(txt);
    v->addWidget(urgent);
    v->addSpacing(8);
    auto *h = new QHBoxLayout;
    h->addStretch();
    h->addWidget(btnAnnuler);
    h->addWidget(btnEnvoyer);
    v->addLayout(h);
    dlg.resize(520, 470);
    if (dlg.exec() != QDialog::Accepted) return;

    const int idEq = cbMachine->currentData().toInt();
    for (const DemandeEntretien &x : std::as_const(m_demandes))
        if (x.idEquipement == idEq && x.statut != "Refusée"
            && Fenetre::question(this, tr("Signaler une machine"),
                                 tr("Cette machine a déjà une demande (%1). La remplacer par celle-ci ?").arg(x.statut),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;

    DemandeEntretien d;
    d.idEquipement = idEq;
    d.statut = "En attente";
    d.dateDemande = QDateTime::currentDateTime();
    d.idDemandeur = cbQui->currentData().toInt();
    d.demandeur = cbQui->currentText().section(" · ", 0, 0);
    d.description = txt->toPlainText().simplified();
    d.urgente = urgent->isChecked();
    QString err;
    if (!DemandeEntretien::enregistrer(d, &err)) {
        Fenetre::critical(this, tr("Signaler une machine"), tr("La demande n'a pas pu être enregistrée :\n%1").arg(err));
        return;
    }
    charger();
    informer(tr("<b style='color:#13878A;'>Demande envoyée.</b> Elle apparaît dans les notifications « Demande d'entretien »."));
}

// Accepter : l'IA place l'entretien (jour, heure, technicien du domaine) et l'ajoute au planning de ce technicien
void PlanningDialog::accepter(int idEquipement)
{
    int i = -1;
    for (int k = 0; k < m_demandes.size(); ++k)
        if (m_demandes[k].idEquipement == idEquipement) i = k;
    if (i < 0) return;
    DemandeEntretien d = m_demandes[i];

    // les techniciens et leurs heures de service (planning des employés, 3 semaines)
    QMap<int, DemandeEntretien::Technicien> parId;
    for (const auto &t : Cadenas::techniciens()) {
        DemandeEntretien::Technicien x;
        x.id = t.first;
        x.nom = t.second.section(" · ", 0, 0);
        x.poste = t.second.section(" · ", 1);
        x.domaine = DemandeEntretien::estDuDomaine(x.poste);
        parId.insert(x.id, x);
    }
    const QDate depart = d.urgente ? QDate::currentDate() : QDate::currentDate().addDays(1);
    for (int s = 0; s < 3; ++s) {
        const QDate lundi = depart.addDays(1 - depart.dayOfWeek() + 7 * s);
        for (const CreneauEmploiTemps &c : Employe::listerEmploiTempsSemaine(lundi)) {
            if (!parId.contains(c.idEmploye)) continue;
            auto &x = parId[c.idEmploye];
            if (c.categorieTemps == "Repos" || c.heureDebut.isEmpty()) { x.repos.insert(c.jourDate); continue; }
            const QTime de = QTime::fromString(c.heureDebut, "HH:mm"), a = QTime::fromString(c.heureFin, "HH:mm");
            if (de.isValid() && a.isValid() && a > de) x.service.insert(c.jourDate, {de, a});
        }
    }
    if (parId.isEmpty()) {
        Fenetre::warning(this, tr("Accepter la demande"), tr("Aucun employé dans la base : impossible de choisir un technicien."));
        return;
    }
    if (!DemandeEntretien::planifier(d, parId.values(), m_demandes, depart)) {
        Fenetre::warning(this, tr("Accepter la demande"), tr("Aucun créneau libre dans les 14 prochains jours."));
        return;
    }
    d.statut = "Planifiée";
    QString err;
    if (!DemandeEntretien::enregistrer(d, &err)) {
        Fenetre::critical(this, tr("Accepter la demande"), tr("L'enregistrement a échoué :\n%1").arg(err));
        return;
    }
    m_lundi = d.jour.addDays(1 - d.jour.dayOfWeek());
    charger();
    const QLocale fr(QLocale::French);
    Fenetre::information(this, tr("Entretien planifié"),
                         tr("%1 : %2 de %3 à %4, par %5.\n\n%6\n\nL'entretien apparaît dans son planning (page Employés > Planning).")
                             .arg(d.machine, fr.toString(d.jour, "dddd d MMMM"), d.debut.toString("HH:mm"),
                                  d.fin.toString("HH:mm"), d.technicien, d.explication));
    informer(tr("<b style='color:#13878A;'>Entretien de « %1 » planifié</b> · %2").arg(d.machine.toHtmlEscaped(), d.technicien.toHtmlEscaped()));
}

void PlanningDialog::refuser(int idEquipement)
{
    for (DemandeEntretien d : std::as_const(m_demandes)) {
        if (d.idEquipement != idEquipement) continue;
        if (Fenetre::question(this, tr("Refuser la demande"), tr("Refuser la demande d'entretien de « %1 » ?").arg(d.machine),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        d.statut = "Refusée";
        QString err;
        if (!DemandeEntretien::enregistrer(d, &err))
            Fenetre::critical(this, tr("Refuser la demande"), err);
        charger();
        return;
    }
}

// Clic sur un entretien : entretien fait, ou le déplacer à un autre jour (règles du planning vérifiées)
void PlanningDialog::cliquerEvenement(const EvenementCalendrier &e)
{
    const QVariantMap m = e.donnee.toMap();
    QMenu menu(this);
    menu.setStyleSheet("QMenu{background:white;border:1px solid #DCD2C1;border-radius:10px;padding:6px;}"
                       "QMenu::item{padding:7px 18px;border-radius:7px;color:#16363A;}"
                       "QMenu::item:selected{background:#F3EDE3;color:#13878A;}"
                       "QMenu::item:disabled{color:#B9B2A5;}");
    if (m.contains("demande")) {
        const int idEq = m.value("demande").toInt();
        const Equipement *mach = machine(idEq);
        QAction *fait = menu.addAction(tr("Entretien fait"));
        QAction *autre = menu.addAction(tr("Autre créneau (IA)"));
        QAction *choix = menu.exec(QCursor::pos());
        if (choix == autre) { accepter(idEq); return; }
        if (choix != fait || !mach) return;
        QString resume;
        if (noterEntretien(this, *mach, e.jour, &resume)) {
            DemandeEntretien::effacer(idEq);
            Fenetre::information(this, tr("Entretien fait"), resume);
        }
        charger();
        return;
    }
    const int idPlanning = m.value("planning").toInt();
    const int i = indexDe(idPlanning);
    if (i < 0) return;
    const Equipement *mach = machine(m_planning[i].idEquipement());
    if (!mach) return;
    QAction *fait = menu.addAction(tr("Entretien fait"));
    if (m_planning[i].fait()) {
        fait->setText(tr("Entretien déjà fait"));
        fait->setEnabled(false);
    } else if (m_planning[i].datePrevue() > QDate::currentDate()) {
        fait->setText(tr("Entretien fait (possible à partir du %1)").arg(m_planning[i].datePrevue().toString("dd/MM")));
        fait->setEnabled(false);
    }
    QMenu *sous = menu.addMenu(tr("Déplacer au"));
    const QLocale fr(QLocale::French);
    for (int k = 0; k < NB_JOURS && !m_planning[i].fait(); ++k) {
        const QDate jour = m_debut.addDays(k);
        if (jour.dayOfWeek() == 7 || jour == m_planning[i].datePrevue()) continue;
        QAction *a = sous->addAction(fr.toString(jour, "dddd d MMMM"));
        const QString refus = Planning::regleViolee(*mach, jour, m_planning, m_machines, idPlanning);
        if (!refus.isEmpty()) { a->setEnabled(false); a->setToolTip(refus); }
        a->setData(jour);
    }
    sous->setEnabled(!m_planning[i].fait());
    QAction *choix = menu.exec(QCursor::pos());
    if (!choix) return;
    if (choix->data().toDate().isValid()) { deplacer(idPlanning, choix->data().toDate()); return; }
    if (choix == fait) afficherMenu(idPlanning, QPoint());
}

void PlanningDialog::generer()
{
    if (!charger())
        return;

    const bool dejaPrevu = std::any_of(m_planning.cbegin(), m_planning.cend(),
                                       [](const Planning &p) { return !p.fait(); });
    if (dejaPrevu
        && Fenetre::question(this, tr("Générer le planning"),
                                 tr("Les entretiens pas encore faits vont être recalculés "
                                    "(les entretiens faits sont gardés). Continuer ?"),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes)
               != QMessageBox::Yes)
        return;

    QList<Planning> faits;
    for (const Planning &p : std::as_const(m_planning))
        if (p.fait())
            faits.append(p);

    QStringList ecartees;
    const QList<Planning> nouveaux = Planning::generer(m_machines, m_sousCadenas, faits, m_debut, NB_JOURS, &ecartees);

    QString erreur;
    if (!Planning::enregistrer(nouveaux, &erreur)) {
        Fenetre::critical(this, tr("Générer le planning"), tr("L'enregistrement a échoué :\n%1").arg(erreur));
        return;
    }
    charger();

    QString texte = tr("<b style='color:#13878A;'>%1 dans le planning.</b>")
                        .arg(pluriel(nouveaux.size(), tr("entretien placé"), tr("entretiens placés")));
    if (!ecartees.isEmpty()) {
        QStringList echappees;
        for (const QString &e : std::as_const(ecartees))
            echappees << e.toHtmlEscaped();
        texte += tr("<br>Non planifiées : %1").arg(echappees.join(" · "));
    }
    informer(texte);
}

void PlanningDialog::deplacer(int idPlanning, const QDate &jour)
{
    const int i = indexDe(idPlanning);
    const Equipement *m = i >= 0 ? machine(m_planning[i].idEquipement()) : nullptr;
    if (!m)
        return;

    const QString refus = Planning::regleViolee(*m, jour, m_planning, m_machines, idPlanning);
    if (!refus.isEmpty()) {
        Fenetre::warning(this, tr("Déplacement refusé"), refus);
        informer(tr("<b style='color:#B4432F;'>Déplacement refusé</b> · %1").arg(refus.toHtmlEscaped()));
        return;
    }

    Planning p = m_planning[i];
    if (!p.deplacer(jour)) {
        Fenetre::critical(this, tr("Déplacement"), tr("L'opération a échoué :\n%1").arg(p.derniereErreur()));
        return;
    }
    charger();
    informer(tr("« %1 » déplacée au <b>%2</b>.")
                 .arg(m->nom().toHtmlEscaped(), QLocale(QLocale::French).toString(jour, "dddd d MMMM")));
}

// « Entretien fait » d'un entretien du planning (positionEcran inutilisé : l'action vient du menu du clic)
void PlanningDialog::afficherMenu(int idPlanning, const QPoint &)
{
    const int i = indexDe(idPlanning);
    const Equipement *m = i >= 0 ? machine(m_planning[i].idEquipement()) : nullptr;
    if (!m)
        return;
    Planning p = m_planning[i];
    const QString nom = m->nom();

    if (Fenetre::question(this, tr("Entretien fait"),
                              tr("Confirmer l'entretien de « %1 » du %2 ?\n"
                                 "Sa date de dernière maintenance sera mise à jour.")
                                  .arg(nom, p.datePrevue().toString("dd/MM/yyyy")),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes)
        != QMessageBox::Yes)
        return;

    if (!p.marquerFait()) {
        Fenetre::critical(this, tr("Entretien fait"), tr("L'opération a échoué :\n%1").arg(p.derniereErreur()));
        return;
    }
    QString resume;
    if (noterEntretien(this, *m, p.datePrevue(), &resume)) {
        DemandeEntretien::effacer(m->id());   // une demande sur cette machine est réglée
        Fenetre::information(this, tr("Entretien fait"), resume);
    }
    charger();
    informer(tr("Entretien de « %1 » enregistré : sa jauge de maintenance repart à zéro et ses pièces "
                "changées à chaque entretien sont remises à neuf.").arg(nom.toHtmlEscaped()));
}

// =============================================================================
// Entretien fait : qui, quoi, pièces changées, articles pris dans le stock
// =============================================================================

bool noterEntretien(QWidget *parent, const Equipement &machine, const QDate &dateDefaut, QString *resume)
{
    QDialog f(parent);
    f.setObjectName("fenetreEntretien");
    f.setWindowTitle(QObject::tr("Entretien de « %1 »").arg(machine.nom()));
    f.resize(980, 680);
    f.setStyleSheet(
        "QDialog#fenetreEntretien { background:#FAF6EF; font-family:'DS Manrope'; color:#16363A; }"
        "QLabel { background:transparent; color:#16363A; font-size:13px; }"
        "QFrame#bandeau { background:#13878A; border:none; }"
        "QLabel#titre { color:white; font-family:'DS Playfair'; font-size:24px; font-weight:bold; }"
        "QLabel#sousTitre { color:rgba(255,255,255,0.88); font-size:13px; }"
        "QFrame#carte { background:white; border:1px solid #EAE2D5; border-radius:16px; }"
        "QLabel#titreCarte { color:#13878A; font-size:15px; font-weight:bold; }"
        "QLabel#libelle { color:#4B6461; font-size:12px; font-weight:bold; }"
        "QLabel#manque { color:#B4432F; background:#F6E1DA; border-radius:8px; padding:8px 10px; font-size:12px; }"
        "QLineEdit, QComboBox, QDateEdit, QDoubleSpinBox, QTextEdit { background:#FAF6EF; border:1px solid #EAE2D5;"
        " border-radius:10px; padding:4px 10px; min-height:30px; color:#16363A; font-size:13px; }"
        "QLineEdit:focus, QComboBox:focus, QDateEdit:focus, QDoubleSpinBox:focus, QTextEdit:focus { border:1.5px solid #13878A; background:white; }"
        "QComboBox::drop-down, QDateEdit::drop-down { border:none; width:26px; background:transparent; }"
        "QComboBox::down-arrow, QDateEdit::down-arrow { image:url(:/icons/chevron_bas.png); width:12px; height:12px; }"
        "QListWidget { background:white; border:1px solid #EAE2D5; border-radius:10px; font-size:13px; }"
        "QListWidget::item { padding:4px; }"
        "QCheckBox { font-size:13px; color:#16363A; }"
        "QFrame#pied { background:white; border:none; border-top:1px solid #EAE2D5; }"
        "QPushButton#secondaire { background:white; color:#13878A; border:1px solid #DCD2C1; border-radius:12px;"
        " font-weight:bold; font-size:13px; min-height:40px; padding:0 20px; }"
        "QPushButton#secondaire:hover { background:#F3EDE3; }"
        "QPushButton#retirer { background:transparent; color:#B4432F; border:none; font-weight:bold; font-size:12px; }"
        "QPushButton#principal { background:#13878A; color:white; border:none; border-radius:12px;"
        " font-weight:bold; font-size:13px; min-height:46px; padding:0 26px; }"
        "QPushButton#principal:hover { background:#0F6F74; }");

    auto *bandeau = new QFrame;
    bandeau->setObjectName("bandeau");
    bandeau->setFixedHeight(90);
    auto *titre = new QLabel(QObject::tr("Entretien de « %1 »").arg(machine.nom()));
    titre->setObjectName("titre");
    auto *sous = new QLabel(QObject::tr("Qui a fait l'entretien, ce qui a été réparé, les pièces changées et ce qui a été "
                                        "pris dans le stock."));
    sous->setObjectName("sousTitre");
    auto *vb = new QVBoxLayout(bandeau);
    vb->setContentsMargins(30, 12, 30, 12);
    vb->setSpacing(2);
    vb->addWidget(titre);
    vb->addWidget(sous);

    auto libelle = [](const QString &t) { auto *l = new QLabel(t); l->setObjectName("libelle"); return l; };
    auto carte = [](const QString &t, QVBoxLayout **corps) {
        auto *c = new QFrame;
        c->setObjectName("carte");
        auto *v = new QVBoxLayout(c);
        v->setContentsMargins(20, 16, 20, 16);
        v->setSpacing(8);
        auto *l = new QLabel(t);
        l->setObjectName("titreCarte");
        v->addWidget(l);
        *corps = v;
        return c;
    };

    // ---- Carte 1 : qui, quand, quoi ----
    QVBoxLayout *c1 = nullptr;
    QFrame *carte1 = carte(QObject::tr("L'entretien"), &c1);
    auto *date = new QDateEdit(dateDefaut.isValid() ? dateDefaut : QDate::currentDate());
    date->setCalendarPopup(true);
    date->setDisplayFormat("dd/MM/yyyy");
    date->setMaximumDate(QDate::currentDate());
    auto *technicien = new QComboBox;
    for (const auto &t : Cadenas::techniciens())
        technicien->addItem(t.second.section(" · ", 0, 0), t.first);
    const int iResp = technicien->findData(machine.idEmploye());
    if (iResp >= 0) technicien->setCurrentIndex(iResp);
    auto *travaux = new QTextEdit;
    travaux->setPlaceholderText(QObject::tr("Ex. : nettoyage et graissage, réglage de la tension, courroie remplacée…"));
    travaux->setAcceptRichText(false);
    auto *g = new QGridLayout;
    g->setHorizontalSpacing(14);
    g->setVerticalSpacing(6);
    g->addWidget(libelle(QObject::tr("Date")), 0, 0);
    g->addWidget(libelle(QObject::tr("Fait par")), 0, 1);
    g->addWidget(date, 1, 0);
    g->addWidget(technicien, 1, 1);
    c1->addLayout(g);
    c1->addWidget(libelle(QObject::tr("Ce qui a été réparé ou vérifié")));
    c1->addWidget(travaux, 1);

    // ---- Carte 2 : pièces changées ----
    QVBoxLayout *c2 = nullptr;
    QFrame *carte2 = carte(QObject::tr("Pièces changées"), &c2);
    auto *pieces = new QListWidget;
    QString errPieces;
    QList<Piece> listePieces = Piece::lister(machine.id(), &errPieces);
    for (const Piece &p : std::as_const(listePieces)) {
        auto *it = new QListWidgetItem(QString("%1  ·  %2 %").arg(p.nom()).arg(p.usure()));
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(Qt::Unchecked);
        it->setForeground(p.niveau() == Piece::AChanger ? QColor("#B4432F")
                          : p.niveau() == Piece::Bientot ? QColor("#E2712B") : QColor("#16363A"));
        pieces->addItem(it);
    }
    if (listePieces.isEmpty()) pieces->addItem(QObject::tr("Aucune pièce enregistrée pour cette machine."));
    c2->addWidget(libelle(QObject::tr("Cochez les pièces remplacées : leur usure repart de zéro.")));
    c2->addWidget(pieces, 1);

    // ---- Carte 3 : pris dans le stock ----
    QVBoxLayout *c3 = nullptr;
    QFrame *carte3 = carte(QObject::tr("Pris dans le stock"), &c3);
    const QVector<ArticleStock> articles = Stock::articles();
    struct Ligne { QComboBox *article; QDoubleSpinBox *quantite; QLabel *dispo; QWidget *w; };
    auto lignes = std::make_shared<QList<Ligne>>();
    auto *zoneLignes = new QVBoxLayout;
    zoneLignes->setSpacing(6);
    auto *manque = new QLabel;
    manque->setObjectName("manque");
    manque->setWordWrap(true);
    manque->hide();
    auto *commander = new QCheckBox(QObject::tr("Commander ce qui manque au fournisseur (achat « En attente » dans Stock)"));
    commander->setChecked(true);
    commander->hide();

    auto majManque = [=]() {
        QStringList manquants;
        for (const Ligne &l : std::as_const(*lignes)) {
            const int i = l.article->currentData().toInt();
            if (i < 0 || i >= articles.size()) continue;
            const ArticleStock &a = articles[i];
            l.dispo->setText(QObject::tr("en stock : %1 %2").arg(a.quantite).arg(a.unite));
            if (l.quantite->value() > a.quantite)
                manquants << QString("%1 : %2 %3").arg(a.nom).arg(l.quantite->value() - a.quantite).arg(a.unite);
        }
        manque->setVisible(!manquants.isEmpty());
        commander->setVisible(!manquants.isEmpty());
        manque->setText(QObject::tr("Le stock ne suffit pas :\n") + manquants.join("\n"));
    };
    auto ajouterLigne = [=]() {
        auto *w = new QWidget;
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(8);
        auto *art = new QComboBox;
        for (int i = 0; i < articles.size(); ++i)
            art->addItem(QString("%1 · %2").arg(articles[i].nom, articles[i].type), i);
        auto *qte = new QDoubleSpinBox;
        qte->setRange(0.01, 100000);
        qte->setDecimals(2);
        qte->setValue(1);
        qte->setFixedWidth(110);
        auto *dispo = new QLabel;
        dispo->setStyleSheet("color:#5AA29B;font-size:12px;");
        dispo->setFixedWidth(130);
        auto *retirer = new QPushButton(QObject::tr("Retirer"));
        retirer->setObjectName("retirer");
        retirer->setProperty("role", "propre");
        retirer->setCursor(Qt::PointingHandCursor);
        h->addWidget(art, 1);
        h->addWidget(qte);
        h->addWidget(dispo);
        h->addWidget(retirer);
        zoneLignes->addWidget(w);
        lignes->append({art, qte, dispo, w});
        QObject::connect(art, &QComboBox::currentIndexChanged, w, majManque);
        QObject::connect(qte, &QDoubleSpinBox::valueChanged, w, majManque);
        QObject::connect(retirer, &QPushButton::clicked, w, [=]() {
            for (int k = 0; k < lignes->size(); ++k)
                if ((*lignes)[k].w == w) { lignes->removeAt(k); break; }
            w->deleteLater();
            QTimer::singleShot(0, majManque);
        });
        majManque();
    };
    auto *btnAjouter = new QPushButton(QObject::tr("+  Ajouter un article du stock"));
    btnAjouter->setObjectName("secondaire");
    btnAjouter->setProperty("role", "propre");
    btnAjouter->setCursor(Qt::PointingHandCursor);
    btnAjouter->setEnabled(!articles.isEmpty());
    btnAjouter->setToolTip(articles.isEmpty() ? QObject::tr("Le stock est vide : ajoutez d'abord des articles dans Stock")
                                              : QObject::tr("Fourniture, produit d'entretien ou pièce d'équipement utilisé"));
    QObject::connect(btnAjouter, &QPushButton::clicked, &f, ajouterLigne);
    c3->addLayout(zoneLignes);
    c3->addWidget(btnAjouter, 0, Qt::AlignLeft);
    c3->addWidget(manque);
    c3->addWidget(commander);
    c3->addStretch();

    auto *grille = new QGridLayout;
    grille->setContentsMargins(24, 18, 24, 18);
    grille->setSpacing(16);
    grille->addWidget(carte1, 0, 0);
    grille->addWidget(carte2, 0, 1);
    grille->addWidget(carte3, 1, 0, 1, 2);
    grille->setColumnStretch(0, 3);
    grille->setColumnStretch(1, 2);
    grille->setRowStretch(0, 3);
    grille->setRowStretch(1, 2);

    auto *pied = new QFrame;
    pied->setObjectName("pied");
    pied->setFixedHeight(80);
    auto *annuler = new QPushButton(QObject::tr("Annuler"));
    annuler->setObjectName("secondaire");
    annuler->setProperty("role", "propre");
    annuler->setMinimumHeight(46);
    auto *ok = new QPushButton(QObject::tr("Enregistrer l'entretien"));
    ok->setObjectName("principal");
    ok->setProperty("role", "propre");
    ok->setToolTip(QObject::tr("Enregistre l'entretien, retire les articles du stock et remet les pièces cochées à neuf"));
    auto *hp = new QHBoxLayout(pied);
    hp->setContentsMargins(30, 0, 30, 0);
    hp->setSpacing(12);
    hp->addStretch();
    hp->addWidget(annuler);
    hp->addWidget(ok);
    QObject::connect(annuler, &QPushButton::clicked, &f, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &f, [&]() {
        if (technicien->currentIndex() < 0 || travaux->toPlainText().trimmed().size() < 3) {
            Fenetre::warning(&f, QObject::tr("Entretien"),
                             QObject::tr("Indiquez qui a fait l'entretien et ce qui a été réparé (au moins 3 caractères)."));
            return;
        }
        f.accept();
    });

    auto *racine = new QVBoxLayout(&f);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(0);
    racine->addWidget(bandeau);
    racine->addLayout(grille, 1);
    racine->addWidget(pied);

    if (f.exec() != QDialog::Accepted)
        return false;

    // ---- Enregistrement : stock, achats du manque, pièces, historique ----
    Entretien e;
    e.date = date->date();
    e.idTechnicien = technicien->currentData().toInt();
    e.technicien = technicien->currentText();
    e.travaux = travaux->toPlainText().trimmed();
    QStringList notes, commandes;
    for (const Ligne &l : std::as_const(*lignes)) {
        const int i = l.article->currentData().toInt();
        if (i < 0 || i >= articles.size()) continue;
        const ArticleStock &a = articles[i];
        const double voulu = l.quantite->value();
        const double pris = qMin(voulu, a.quantite);
        QString err;
        if (pris > 0 && !Stock::changerQuantite(a.id, -pris, &err))
            notes << QObject::tr("%1 : sortie du stock impossible (%2)").arg(a.nom, err);
        else if (pris > 0)
            e.articles << ArticleUtilise{a.id, a.nom, pris, a.unite};
        if (voulu > a.quantite) {
            const double manquant = voulu - a.quantite;
            if (commander->isChecked()) {
                AchatFournisseur achat;
                achat.idArticle = a.id;
                achat.idFournisseur = a.idFournisseur;
                achat.quantite = manquant;
                achat.prixUnitaire = a.prixUnitaire;
                achat.date = QDate::currentDate();
                achat.statut = "En attente";
                achat.origine = QObject::tr("Équipements : entretien de %1").arg(machine.nom());
                if (Stock::creerAchat(achat, &err))
                    commandes << QString("%1 %2 de %3").arg(manquant).arg(a.unite, a.nom);
                else
                    notes << QObject::tr("%1 : commande impossible (%2)").arg(a.nom, err);
            }
            e.travaux += QObject::tr(" (manque %1 %2 de %3)").arg(manquant).arg(a.unite, a.nom);
        }
    }
    for (int k = 0; k < pieces->count() && k < listePieces.size(); ++k)
        if (pieces->item(k)->checkState() == Qt::Checked) {
            Piece p = listePieces[k];
            if (p.marquerChangee()) e.piecesChangees << p.nom();
            else notes << QObject::tr("%1 : %2").arg(p.nom(), p.derniereErreur());
        }
    QString err;
    if (!Entretien::ajouter(machine.id(), e, &err)) {
        Fenetre::critical(parent, QObject::tr("Entretien"), QObject::tr("L'entretien n'a pas pu être enregistré :\n%1").arg(err));
        return false;
    }
    QString texte = QObject::tr("Entretien de « %1 » enregistré.").arg(machine.nom());
    if (!commandes.isEmpty())
        texte += "\n\n" + QObject::tr("Commandé au fournisseur (voir Stock > Achats aux fournisseurs) :\n") + commandes.join("\n");
    if (!notes.isEmpty())
        texte += "\n\n" + notes.join("\n");
    if (resume) *resume = texte;
    DemandeEntretien::effacer(machine.id());   // la demande d'entretien de cette machine est réglée
    return true;
}

// =============================================================================
// cadenasdialog
// =============================================================================

namespace {

// Cadenas en 3D qui tourne lentement sur lui-même (dessiné en QPainter : face avant, côté, anse en métal,
// trou de serrure orange). Le minuteur ne tourne que lorsque la fenêtre est affichée.
class CadenasTournant : public QWidget
{
public:
    explicit CadenasTournant(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumSize(240, 300);
        setAttribute(Qt::WA_OpaquePaintEvent, false);
        m_minuteur.setInterval(30);
        QObject::connect(&m_minuteur, &QTimer::timeout, this, [this] {
            m_angle = std::fmod(m_temps.elapsed() / 9000.0 * 2 * M_PI, 2 * M_PI);   // un tour en 9 s
            update();
        });
    }

protected:
    void showEvent(QShowEvent *) override { m_temps.start(); m_minuteur.start(); }
    void hideEvent(QHideEvent *) override { m_minuteur.stop(); }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        // fond : carte lin aux coins arrondis, avec une fleur à 8 pétales très légère
        QPainterPath fond;
        fond.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 18, 18);
        p.fillPath(fond, ModeSombre::fond(QColor("#F3EDE3")));

        const qreal a = m_angle;
        const qreal c = std::cos(a), s = std::sin(a);
        const qreal flottement = std::sin(m_temps.isValid() ? m_temps.elapsed() / 1400.0 : 0) * 4;
        const QPointF centre(width() / 2.0, height() / 2.0 + 28 + flottement);

        const qreal L = 118, H = 96, P = 30;                 // largeur, hauteur, épaisseur du corps
        const qreal lFace = L * std::abs(c), lCote = P * std::abs(s);
        const qreal total = lFace + lCote;
        const qreal x0 = centre.x() - total / 2;
        const qreal yHaut = centre.y() - H / 2;
        const bool coteADroite = (s > 0) == (c > 0);

        // ombre au sol
        QRadialGradient ombre(QPointF(centre.x(), centre.y() + H / 2 + 26 - flottement), qMax<qreal>(40, total * 0.7));
        ombre.setColorAt(0, QColor(15, 111, 116, 70));
        ombre.setColorAt(1, QColor(15, 111, 116, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(ombre);
        p.drawEllipse(QPointF(centre.x(), centre.y() + H / 2 + 26 - flottement), qMax<qreal>(40, total * 0.7), 12);

        // anse : un U en métal, derrière le haut du corps
        const qreal lAnse = 74 * std::abs(c) + 4, hAnse = 74;
        const qreal xAnse = centre.x();   // l'anse est au milieu de l'épaisseur du corps
        QPainterPath anse;
        anse.moveTo(xAnse - lAnse / 2, yHaut + 14);
        anse.lineTo(xAnse - lAnse / 2, yHaut - hAnse + lAnse / 2 + 18);
        anse.arcTo(QRectF(xAnse - lAnse / 2, yHaut - hAnse + 18, lAnse, lAnse), 180, -180);
        anse.lineTo(xAnse + lAnse / 2, yHaut + 14);
        QLinearGradient metal(xAnse - lAnse / 2 - 8, 0, xAnse + lAnse / 2 + 8, 0);
        const qreal reflet = 0.5 + 0.4 * s;
        metal.setColorAt(0, QColor("#B9B3A8"));
        metal.setColorAt(qBound(0.05, reflet, 0.95), QColor("#FFFDF8"));
        metal.setColorAt(1, QColor("#9C968C"));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QBrush(metal), 15, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
        p.drawPath(anse);

        // côté du corps (plus sombre)
        const QRectF rCote(coteADroite ? x0 + lFace - 2 : x0, yHaut, lCote + 2, H);
        if (lCote > 0.5) {
            QPainterPath cote;
            cote.addRoundedRect(rCote, 8, 8);
            p.setPen(Qt::NoPen);
            p.fillPath(cote, QColor("#0C5C60"));
        }

        // face avant (ou arrière) : dégradé pétrole, plus clair quand elle est face à nous
        const QRectF rFace(coteADroite ? x0 : x0 + lCote, yHaut, lFace, H);
        if (lFace > 0.5) {
            QPainterPath face;
            face.addRoundedRect(rFace, qMin<qreal>(14, lFace / 2), 14);
            QLinearGradient grad(rFace.topLeft(), rFace.bottomRight());
            const int clair = int(30 * std::abs(c));
            grad.setColorAt(0, QColor("#1DA19F").lighter(100 + clair));
            grad.setColorAt(1, QColor("#0F6F74"));
            p.fillPath(face, grad);
            // reflet qui glisse sur la face
            QLinearGradient brillance(rFace.left(), 0, rFace.right(), 0);
            const qreal pos = qBound(0.1, 0.5 - 0.45 * s, 0.9);
            brillance.setColorAt(qMax(0.0, pos - 0.12), QColor(255, 255, 255, 0));
            brillance.setColorAt(pos, QColor(255, 255, 255, 55));
            brillance.setColorAt(qMin(1.0, pos + 0.12), QColor(255, 255, 255, 0));
            p.fillPath(face, brillance);
            // liseré orange en haut (comme la ligne orange de l'appli)
            p.save();
            p.setClipPath(face);
            p.fillRect(QRectF(rFace.left(), rFace.top() + 12, rFace.width(), 4), QColor("#E2712B"));
            p.restore();

            if (c > 0.15) {   // devant : trou de serrure
                p.save();
                p.translate(rFace.center().x(), rFace.center().y() + 8);
                p.scale(std::abs(c), 1);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor("#FFFDF8"));
                p.drawEllipse(QPointF(0, -8), 12, 12);
                p.setBrush(QColor("#E2712B"));
                p.drawEllipse(QPointF(0, -8), 7, 7);
                QPainterPath fente;
                fente.moveTo(-4, -4);
                fente.lineTo(4, -4);
                fente.lineTo(6, 20);
                fente.lineTo(-6, 20);
                fente.closeSubpath();
                p.drawPath(fente);
                p.restore();
            } else if (c < -0.15) {   // derrière : fleur à 8 pétales gravée
                p.save();
                p.translate(rFace.center().x(), rFace.center().y() + 6);
                p.scale(std::abs(c), 1);
                p.setPen(QPen(QColor(255, 255, 255, 120), 1.6));
                p.setBrush(Qt::NoBrush);
                for (int k = 0; k < 8; ++k) {
                    p.save();
                    p.rotate(k * 45);
                    p.drawEllipse(QRectF(-5, -22, 10, 22));
                    p.restore();
                }
                p.restore();
            }
        }
    }

private:
    QTimer m_minuteur;
    QElapsedTimer m_temps;
    qreal m_angle = 0.5;
};

QLabel *libelleCadenas(const QString &texte)
{
    auto *l = new QLabel(texte);
    l->setObjectName("libelle");
    return l;
}

} // namespace

// Fenêtre commune (pose et retrait) : le cadenas 3D à gauche, le formulaire à droite, boutons en bas à droite
void CadenasDialog::construire(const QString &titreTexte, const QString &aideTexte, const QList<QWidget *> &champs,
                               const QString &texteValider)
{
    setObjectName("fenetreCadenas");
    setMinimumSize(760, 470);
    setStyleSheet("QDialog#fenetreCadenas { background:#FFFDF8; font-family:'DS Manrope'; color:#16363A; }"
                  "QLabel { background:transparent; }"
                  "QLabel#titre { color:#0F6F74; font-family:'DS Playfair'; font-size:24px; font-weight:bold; }"
                  "QLabel#aide { color:#4B6461; font-size:13px; }"
                  "QLabel#libelle { color:#4B6461; font-size:12px; font-weight:bold; }"
                  "QLabel#erreur { color:#B4432F; font-size:12px; background:#F6E1DA; border-radius:8px; padding:8px 10px; }"
                  "QLineEdit, QComboBox { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:10px;"
                  " padding:0 10px; min-height:38px; color:#16363A; font-size:13px; }"
                  "QLineEdit:focus, QComboBox:focus { border:1.5px solid #13878A; background:white; }"
                  "QComboBox::drop-down { width:28px; border:none; }"
                  "QComboBox::down-arrow { image:url(:/images/ic_chev_down.png); width:13px; height:13px; margin-right:8px; }"
                  "QComboBox QAbstractItemView { background:white; border:1px solid #EAE2D5;"
                  " selection-background-color:#F3EDE3; selection-color:#13878A; }"
                  "QPushButton#annuler { background:white; color:#13878A; border:1px solid #DCD2C1; border-radius:12px;"
                  " font-weight:bold; font-size:13px; min-height:44px; padding:0 26px; }"
                  "QPushButton#annuler:hover { background:#F3EDE3; }"
                  "QPushButton#valider { background:#13878A; color:white; border:none; border-radius:12px;"
                  " font-weight:bold; font-size:13px; min-height:44px; padding:0 26px; }"
                  "QPushButton#valider:hover { background:#0F6F74; }");

    auto *scene = new CadenasTournant;
    scene->setFixedWidth(250);

    auto *titre = new QLabel(titreTexte);
    titre->setObjectName("titre");
    titre->setWordWrap(true);
    auto *aide = new QLabel(aideTexte);
    aide->setObjectName("aide");
    aide->setWordWrap(true);
    aide->setTextFormat(Qt::RichText);

    m_erreur = new QLabel;
    m_erreur->setObjectName("erreur");
    m_erreur->setWordWrap(true);
    m_erreur->hide();

    auto *annuler = new QPushButton(tr("Annuler"));
    annuler->setObjectName("annuler");
    annuler->setProperty("role", "propre");
    annuler->setCursor(Qt::PointingHandCursor);
    annuler->setToolTip(tr("Fermer sans rien changer"));
    connect(annuler, &QPushButton::clicked, this, &QDialog::reject);
    auto *valider = new QPushButton(texteValider);
    valider->setObjectName("valider");
    valider->setProperty("role", "propre");
    valider->setCursor(Qt::PointingHandCursor);
    valider->setDefault(true);
    connect(valider, &QPushButton::clicked, this, &CadenasDialog::valider);
    auto *bas = new QHBoxLayout;
    bas->setSpacing(10);
    bas->addStretch();
    bas->addWidget(annuler);
    bas->addWidget(valider);

    auto *droite = new QVBoxLayout;
    droite->setSpacing(10);
    droite->addWidget(titre);
    droite->addWidget(aide);
    droite->addSpacing(6);
    for (QWidget *w : champs)
        droite->addWidget(w);
    droite->addWidget(m_erreur);
    droite->addStretch();
    droite->addLayout(bas);

    auto *h = new QHBoxLayout(this);
    h->setContentsMargins(20, 20, 26, 20);
    h->setSpacing(26);
    h->addWidget(scene);
    h->addLayout(droite, 1);
}

CadenasDialog::CadenasDialog(const QString &nomMachine, const QList<QPair<int, QString>> &techniciens,
                             QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Poser un cadenas"));

    m_technicien = new QComboBox;
    for (const auto &t : techniciens)
        m_technicien->addItem(t.second, t.first);
    m_technicien->setToolTip(tr("Technicien qui pose le cadenas"));

    m_raison = new QLineEdit;
    m_raison->setMaxLength(200);
    m_raison->setPlaceholderText(tr("Ex. : fil électrique abîmé"));

    // Code : exactement 4 chiffres, masqué pendant la saisie
    auto *quatreChiffres = new QRegularExpressionValidator(QRegularExpression("\\d{0,4}"), this);
    m_code = new QLineEdit;
    m_confirmation = new QLineEdit;
    for (QLineEdit *e : { m_code, m_confirmation }) {
        e->setEchoMode(QLineEdit::Password);
        e->setMaxLength(4);
        e->setValidator(quatreChiffres);
        e->setPlaceholderText("••••");
        ajouterBoutonVoirCode(e);
    }

    auto *codes = new QWidget;
    auto *g = new QGridLayout(codes);
    g->setContentsMargins(0, 0, 0, 0);
    g->setHorizontalSpacing(12);
    g->setVerticalSpacing(6);
    g->addWidget(libelleCadenas(tr("Code secret (4 chiffres)")), 0, 0);
    g->addWidget(libelleCadenas(tr("Confirmer le code")), 0, 1);
    g->addWidget(m_code, 1, 0);
    g->addWidget(m_confirmation, 1, 1);

    construire(tr("Bloquer « %1 »").arg(nomMachine),
               tr("Tant que le cadenas est posé, la machine ne peut être ni modifiée ni supprimée. "
                  "Seul le code secret permet de le retirer."),
               { libelleCadenas(tr("Technicien")), m_technicien, libelleCadenas(tr("Raison")), m_raison, codes },
               tr("Poser le cadenas"));
    m_raison->setFocus();
}

CadenasDialog::CadenasDialog(const QString &nomMachine, const QString &details, QWidget *parent)
    : QDialog(parent)
    , m_retrait(true)
{
    setWindowTitle(tr("Retirer le cadenas"));
    m_code = new QLineEdit;
    m_code->setEchoMode(QLineEdit::Password);
    m_code->setMaxLength(4);
    m_code->setValidator(new QRegularExpressionValidator(QRegularExpression("\\d{0,4}"), this));
    m_code->setPlaceholderText("••••");
    ajouterBoutonVoirCode(m_code);
    construire(tr("Débloquer « %1 »").arg(nomMachine), details,
               { libelleCadenas(tr("Code secret du cadenas")), m_code }, tr("Retirer le cadenas"));
    m_code->setFocus();
}

int CadenasDialog::idTechnicien() const
{
    return m_technicien->currentData().toInt();
}

QString CadenasDialog::raison() const
{
    return m_raison->text().trimmed();
}

QString CadenasDialog::code() const
{
    return m_code->text();
}

// Bouton « œil » dans un champ de code : montre ou cache les chiffres
void CadenasDialog::ajouterBoutonVoirCode(QLineEdit *champ)
{
    QAction *voir = champ->addAction(QIcon(":/icons/c_eye_open.png"), QLineEdit::TrailingPosition);
    voir->setToolTip(tr("Afficher le code"));
    QObject::connect(voir, &QAction::triggered, champ, [champ, voir] {
        const bool cache = champ->echoMode() == QLineEdit::Password;
        champ->setEchoMode(cache ? QLineEdit::Normal : QLineEdit::Password);
        voir->setIcon(QIcon(cache ? ":/icons/c_eye_off.png" : ":/icons/c_eye_open.png"));
        voir->setToolTip(cache ? tr("Cacher le code") : tr("Afficher le code"));
    });
}

void CadenasDialog::valider()
{
    QStringList erreurs;
    if (m_retrait) {
        if (m_code->text().size() != 4) {
            m_erreur->setText(tr("Le code secret contient exactement 4 chiffres."));
            m_erreur->show();
            return;
        }
        accept();
        return;
    }
    if (m_technicien->currentIndex() < 0)
        erreurs << tr("Aucun employé dans la base : impossible de choisir un technicien.");
    if (raison().size() < 3)
        erreurs << tr("La raison doit contenir au moins 3 caractères.");
    if (m_code->text().size() != 4)
        erreurs << tr("Le code secret doit contenir exactement 4 chiffres.");
    else if (m_confirmation->text() != m_code->text())
        erreurs << tr("Les deux codes ne sont pas identiques.");

    if (erreurs.isEmpty()) {
        accept();
        return;
    }
    m_erreur->setText(erreurs.join("\n"));
    m_erreur->show();
}

// =============================================================================
// DonutRepartition
// =============================================================================

DonutRepartition::DonutRepartition(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setMouseTracking(true);
}

// part sous la souris : sur l'anneau ou sur sa ligne de légende
int DonutRepartition::partSous(const QPointF &pos) const
{
    const qreal d = qMin<qreal>(height() - 8, 112);
    const QRectF cercle(6, (height() - d) / 2, d, d);
    const qreal epaisseur = 18;
    QList<double> valeurs;
    for (const Part &part : m_parts) valeurs << part.valeur;
    const int i = SurvolAnneau::partSous(pos, cercle.adjusted(epaisseur / 2, epaisseur / 2, -epaisseur / 2, -epaisseur / 2),
                                         epaisseur, valeurs);
    if (i >= 0) return i;
    const qreal x = cercle.right() + 16;
    const qreal y0 = (height() - m_parts.size() * 22) / 2.0;
    if (pos.x() >= x && pos.y() >= y0) {
        const int l = int((pos.y() - y0) / 22);
        if (l < m_parts.size()) return l;
    }
    return -1;
}

void DonutRepartition::mouseMoveEvent(QMouseEvent *event)
{
    const int i = partSous(event->position());
    if (i != m_survol) {
        m_survol = i;
        update();
    }
    if (i >= 0) {
        int total = 0;
        for (const Part &part : std::as_const(m_parts)) total += part.valeur;
        QToolTip::showText(event->globalPosition().toPoint(),
                           SurvolAnneau::texte(m_parts[i].libelle, m_parts[i].valeur, total,
                                               m_parts[i].valeur > 1 ? QStringLiteral("machines") : QStringLiteral("machine")),
                           this);
    } else {
        QToolTip::hideText();
    }
}

void DonutRepartition::leaveEvent(QEvent *)
{
    m_survol = -1;
    QToolTip::hideText();
    update();
}

void DonutRepartition::setParts(const QList<Part> &parts)
{
    m_parts = parts;
    update();
}

// Police en pixels (les tailles en points grossissent selon l'écran)
static QFont policeDonut(int pixels, bool gras = false)
{
    QFont f("Segoe UI");
    f.setPixelSize(pixels);
    f.setBold(gras);
    return f;
}

void DonutRepartition::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    int total = 0;
    for (const Part &part : std::as_const(m_parts))
        total += part.valeur;

    // Anneau : un arc par état, proportionnel à son nombre
    const qreal d = qMin<qreal>(height() - 8, 112);
    const QRectF cercle(6, (height() - d) / 2, d, d);
    const qreal epaisseur = 18;
    const QRectF arc = cercle.adjusted(epaisseur / 2, epaisseur / 2, -epaisseur / 2, -epaisseur / 2);
    p.setBrush(Qt::NoBrush);
    if (total == 0) {
        p.setPen(QPen(QColor("#E4EFEA"), epaisseur));
        p.drawEllipse(arc);
    } else {
        int debut = 90 * 16;
        for (int k = 0; k < m_parts.size(); ++k) {
            const Part &part = m_parts[k];
            if (part.valeur == 0)
                continue;
            const int angle = -qRound(360.0 * 16 * part.valeur / total);
            p.setPen(QPen(part.couleur, k == m_survol ? epaisseur + 5 : epaisseur, Qt::SolidLine, Qt::FlatCap));
            p.drawArc(arc, debut, angle);
            debut += angle;
        }
    }
    p.setPen(ModeSombre::texte(QColor("#0F6F74")));
    p.setFont(policeDonut(22, true));
    Langue::drawText(p, cercle.adjusted(0, -10, 0, -10), Qt::AlignCenter, QString::number(total));
    p.setPen(ModeSombre::texte(QColor("#1DA19F")));
    p.setFont(policeDonut(10));
    Langue::drawText(p, cercle.adjusted(0, 18, 0, 18), Qt::AlignCenter, total > 1 ? QStringLiteral("machines") : QStringLiteral("machine"));

    // Légende : pastille, état, part en % et nombre
    const qreal x = cercle.right() + 16;
    qreal y = (height() - m_parts.size() * 22) / 2.0;
    for (const Part &part : std::as_const(m_parts)) {
        p.setPen(Qt::NoPen);
        p.setBrush(part.couleur);
        p.drawEllipse(QPointF(x + 4, y + 10), 4, 4);
        p.setPen(ModeSombre::texte(QColor("#0F6F74")));
        p.setFont(policeDonut(11, true));
        Langue::drawText(p, QRectF(x + 14, y, width() - x - 14, 20), Qt::AlignVCenter | Qt::AlignLeft, part.libelle);
        p.setPen(ModeSombre::texte(QColor("#1DA19F")));
        p.setFont(policeDonut(10));
        const int pourcent = total ? qRound(100.0 * part.valeur / total) : 0;
        Langue::drawText(p, QRectF(x + 14, y, width() - x - 18, 20), Qt::AlignVCenter | Qt::AlignRight,
                   QString("%1 % · %2").arg(pourcent).arg(part.valeur));
        y += 22;
    }
}



// =============================================================================
// MODULE EQUIPEMENT
// =============================================================================
// Page « pageEquipements » de mainwindow.ui, dans le même style que les autres modules :
// cartes de statistiques, tableau des machines, répartition par état, prochaines maintenances
// et actions rapides. Ajouter / modifier se fait dans le formulaire formEquipement (même page,
// comme « Nouvelle commande »). Toutes les classes du module sont dans equipement.h / equipement.cpp :
//   Equipement (CRUD) et les métiers Cadenas, Piece, Planning (+ Modele : aide à la saisie des pièces).

#include <QCompleter>   // formulaire : suggestions de modèles pendant la frappe

namespace {

// Couleurs d'un état : fond du badge, texte du badge, couleur dans le graphique
struct CouleursEtatEq { const char *fond; const char *texte; const char *graphique; };

CouleursEtatEq couleursEtatEq(const QString &etat)
{
    if (etat == "Fonctionnel")    return { "#E2EEE4", "#13878A", "#13878A" };
    if (etat == "En maintenance") return { "#FBEADB", "#E2712B", "#E2712B" };
    if (etat == "En panne")       return { "#F6E1DA", "#B4432F", "#B4432F" };
    return { "#E4EFEA", "#4B6461", "#5AA29B" };   // Hors service
}

// Badge arrondi (même style que les badges des autres tableaux), centré dans sa cellule
QWidget *badgeEq(const QString &texte, const QString &fond, const QString &couleur)
{
    auto *conteneur = new QWidget;
    auto *lay = new QHBoxLayout(conteneur);
    lay->setContentsMargins(2, 0, 2, 0);
    auto *badge = new QLabel(texte);
    badge->setAlignment(Qt::AlignCenter);
    badge->setFixedHeight(22);
    badge->setStyleSheet(QString("background:%1;color:%2;border-radius:11px;padding:0 10px;"
                                 "font-size:11px;font-weight:bold;").arg(fond, couleur));
    lay->addWidget(badge);
    return conteneur;
}

// Police en pixels (comme les feuilles de style du groupe)
QFont policeEq(int pixels, bool gras = false)
{
    QFont f("Segoe UI");
    f.setPixelSize(pixels);
    f.setBold(gras);
    return f;
}

// Jours avant la prochaine maintenance (négatif = en retard)
int joursRestantsEq(const Equipement &e)
{
    return QDate::currentDate().daysTo(e.derniereMaintenance().addDays(e.frequence()));
}

// Texte et couleur de la maintenance d'une machine
QPair<QString, QString> maintenanceEq(const Equipement &e)
{
    if (e.etat() == "Hors service")
        return { QStringLiteral("—"), "#8C918A" };
    const int j = joursRestantsEq(e);
    if (j < 0)  return { QString("Retard %1 jours").arg(-j), "#B4432F" };
    if (j == 0) return { QStringLiteral("Aujourd'hui"), "#B4432F" };
    return { j == 1 ? QString("Demain") : QString("Dans %1 jours").arg(j), j <= 7 ? "#E2712B" : "#13878A" };
}

QString plurielEq(int n, const QString &singulier, const QString &pluriel)
{
    return QString("%1 %2").arg(n).arg(n > 1 ? pluriel : singulier);
}

// Petite icône du projet (icons/c_...) dans un texte riche
QString iconeHtmlEq(const QString &chemin, int taille)
{
    return QString("<img src='%1' width='%2' height='%2'>").arg(chemin).arg(taille);
}

// Formulaire : dessin de la machine selon son type (sans couleurs d'usure), affiché en 236 x 150
QPixmap dessinMachineEq(MachineDessin::Forme forme, const QString &marque)
{
    const int largeur = 472, hauteur = 300;
    MachineDessin dessin;
    dessin.setAttribute(Qt::WA_TranslucentBackground);
    dessin.resize(largeur, hauteur);
    dessin.setForme(forme);
    dessin.setMarque(marque);
    QPixmap resultat(largeur, hauteur);
    resultat.fill(Qt::transparent);
    QPainter p(&resultat);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawPixmap(QRect(0, 0, largeur, hauteur), dessin.grab());
    p.end();
    resultat.setDevicePixelRatio(2.0);
    return resultat;
}

} // namespace

void MainWindow::initialiserModuleEquipements()
{
    m_pageEquipements = ui->pageEquipements;

    // Les styles [class="stat"], [class="panel"]... dépendent d'une propriété dynamique posée par
    // setupUi() après le premier polish : on réapplique le style de la page (comme l'Accueil)
    for (QWidget *w : ui->pageEquipements->findChildren<QWidget *>()) {
        w->style()->unpolish(w);
        w->style()->polish(w);
    }

    // Bannière et icônes des cartes de statistiques
    ui->statTotalIconEq->setPixmap(Gabarit::iconeRonde("#E4EFEA", ":/icons/t_equipements.png", "#13878A"));
    QPixmap fonctionnelles(":/icons/stat_done.png");
    fonctionnelles = fonctionnelles.scaled(92, 92, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    fonctionnelles.setDevicePixelRatio(2.0);
    ui->statFonctIconEq->setPixmap(fonctionnelles);
    ui->statEntretienIconEq->setPixmap(Gabarit::iconeRonde("#FBEADB", ":/icons/e_clock.png", "#E2712B"));
    ui->statPanneIconEq->setPixmap(Gabarit::iconeRonde("#F6E1DA", ":/icons/c_warning.png", "#B4432F"));

    // Graphique « Répartition par état »
    m_donutEq = new DonutRepartition(ui->donutEq);
    auto *layDonut = new QVBoxLayout(ui->donutEq);
    layDonut->setContentsMargins(0, 0, 0, 0);
    layDonut->addWidget(m_donutEq);

    // Tableau des machines (même présentation que les tableaux des autres modules)
    QTableWidget *t = ui->tableEq;
    // (les pièces à changer sont écrites sous la maintenance ; l'œil des actions ouvre les pièces)
    t->setColumnCount(7);
    t->setHorizontalHeaderLabels({ "N°", "Machine", "Type", "État", "Maintenance", "Responsable", "Actions" });
    t->verticalHeader()->hide();
    t->setShowGrid(false);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setFocusPolicy(Qt::NoFocus);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->verticalHeader()->setDefaultSectionSize(52);
    t->horizontalHeader()->setFixedHeight(36);
    t->horizontalHeader()->setHighlightSections(false);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    const int largeurs[] = { 84, 0, 140, 140, 104, 124, Gabarit::LARGEUR_ACTIONS + Gabarit::TAILLE_ACTION + 4 };   // 5 actions   // colonnes équilibrées (pas de texte serré)
    for (int c = 0; c < 7; ++c)
        if (largeurs[c] > 0)
            t->setColumnWidth(c, largeurs[c]);
    t->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    // la colonne Machine change de largeur : les noms sont recoupés à la nouvelle largeur
    auto *recouper = new QTimer(t);
    recouper->setSingleShot(true);
    recouper->setInterval(80);
    connect(recouper, &QTimer::timeout, this, [this] { afficherEquipements(); });
    connect(t->horizontalHeader(), &QHeaderView::sectionResized, recouper, [recouper](int colonne, int, int) {
        if (colonne == 1) recouper->start();
    });
    connect(t, &QTableWidget::cellDoubleClicked, this, [this](int ligne) {
        modifierEquipement(ui->tableEq->item(ligne, 0)->data(Qt::UserRole).toInt());
    });

    // Recherche, filtres et tri
    connect(ui->searchEquipementEq, &QLineEdit::textChanged, this, [this] { afficherEquipements(); });
    connect(ui->comboFiltreEtatEq, &QComboBox::currentIndexChanged, this, [this] { afficherEquipements(); });
    connect(ui->comboFiltreTypeEq, &QComboBox::currentIndexChanged, this, [this] { afficherEquipements(); });
    connect(ui->comboTriEq, &QComboBox::currentIndexChanged, this, [this] { afficherEquipements(); });

    // La recherche du haut pilote la recherche de la page quand le module est affiché
    connect(ui->topSearch, &QLineEdit::textChanged, this, [this](const QString &texte) {
        if (moduleActif(m_pageEquipements))
            ui->searchEquipementEq->setText(texte);
    });

    // Formulaire « Nouvel équipement » (caché au départ, la liste est affichée)
    ui->formEquipement->hide();
    ui->comboModeleEq->lineEdit()->setPlaceholderText(tr("Ex. : DDL-8700"));
    ui->comboModeleEq->setCompleter(nullptr);   // la liste de suggestions est posée à l'ouverture
    connect(ui->comboModeleEq->lineEdit(), &QLineEdit::textEdited, this, [this] { reconnaitreModeleEq(true); });
    connect(ui->comboModeleEq, &QComboBox::activated, this, [this](int index) {
        if (index == 0)
            ui->comboModeleEq->setEditText(QString());   // « — Modèle inconnu — »
        reconnaitreModeleEq(true);
    });
    connect(ui->lineMarqueEq, &QLineEdit::textEdited, this, [this] { reconnaitreModeleEq(false); });
    connect(ui->comboTypeEq, &QComboBox::currentIndexChanged, this, [this] { majApercuFormEq(); });
    connect(ui->comboEtatEq, &QComboBox::currentIndexChanged, this, [this] { majApercuFormEq(); });
    connect(ui->comboResponsableEq, &QComboBox::currentIndexChanged, this, [this] { majApercuFormEq(); });
    connect(ui->dateMaintenanceEq, &QDateEdit::dateChanged, this, [this] { majApercuFormEq(); });
    connect(ui->spinFrequenceEq, &QSpinBox::valueChanged, this, [this] { majApercuFormEq(); });

    actualiserEquipements();
}

// ---------- Données ----------

int MainWindow::indexEquipement(int id) const
{
    for (int i = 0; i < m_listeEquipements.size(); ++i)
        if (m_listeEquipements[i].id() == id)
            return i;
    return -1;
}

const Modele *MainWindow::modeleDeEquipement(int idModele) const
{
    for (const Modele &m : m_modelesEq)
        if (m.id() == idModele)
            return &m;
    return nullptr;
}

int MainWindow::equipementSelectionne() const
{
    const int ligne = ui->tableEq->currentRow();
    return ligne >= 0 && ui->tableEq->item(ligne, 0) ? ui->tableEq->item(ligne, 0)->data(Qt::UserRole).toInt() : -1;
}

// ---------- Plein écran : positions de la page Équipements ----------
// La page est dessinée pour 1090 x 762 (zoneEquipements) : comme la page Commandes, elle prend
// toute la place disponible ; le tableau et le formulaire s'agrandissent, la colonne de droite
// (répartition, maintenances, actions rapides) garde sa largeur et reste collée à droite.
void MainWindow::placerElementsEquipements()
{
    const QWidget *vue = ui->scrollEquipements->viewport();
    const int W = qMax(1090, vue->width());
    const int H = qMax(762, vue->height());
    ui->zoneEquipements->setFixedSize(W, H);
    ui->bgFondEq->setGeometry(0, 0, W, H);

    const int droite = W - 24;                 // marge de droite
    const int colD = 290;                      // colonne de droite (même largeur que Stock / Commandes / Clients)
    const int xD = droite - colD;

    // ---- en-tête + cartes de statistiques ----
    if (!m_barreEq) {
        m_barreEq = Gabarit::barreActions(ui->btnNouveauEq->parentWidget(),
                                          {ui->btnPlanningEq, ui->btnPiecesEq, ui->btnCadenasEq,
                                           (ui->btnExportEq->setText("Imprimer"), ui->btnExportEq)},   // même mot que Produits
                                          ui->btnNouveauEq);
        for (QComboBox *c : {ui->comboFiltreEtatEq, ui->comboFiltreTypeEq, ui->comboTriEq}) Gabarit::stylePilule(c);
    }
    ui->btnNouveauEq->setVisible(Droits::peut("equipement", Droits::Modifier));
    Gabarit::placerBarre(m_barreEq, droite);
    const int largStat = (W - 48 - 3 * 14) / 4;
    QFrame *stats[] = {ui->statTotalEq, ui->statFonctEq, ui->statEntretienEq, ui->statPanneEq};
    for (int i = 0; i < 4; ++i)
        stats[i]->setGeometry(24 + i * (largStat + 14), 96, largStat, 86);

    // ---- barre de filtres : la recherche prend la place restante ----
    ui->searchEquipementEq->hide();   // la recherche est celle de la barre du haut
    Gabarit::rangerFiltres({ui->comboFiltreEtatEq, ui->comboFiltreTypeEq, ui->comboTriEq}, 24, 198);

    // ---- tableau des machines ----
    const int lT = xD - 16 - 24, hT = H - 248 - 48;
    ui->listePanelEq->setGeometry(24, 248, lT, hT);
    ui->tableEq->setGeometry(12, 46, lT - 24, hT - 80);
    ui->footerEq->move(16, hT - 28);

    // ---- colonne de droite ----
    ui->repartPanelEq->setGeometry(xD, 248, colD, 176);
    ui->donutEq->setGeometry(8, 40, colD - 16, 130);
    ui->repartTitleEq->resize(colD - 56, 24);
    ui->maintTitleEq->resize(colD - 56, 24);
    ui->maintPanelEq->setGeometry(xD, 434, colD, H - 48 - 434);
    ui->maintListeEq->setGeometry(16, 44, colD - 32, ui->maintPanelEq->height() - 52);
    ui->actionsPanelEq->hide();   // ses boutons sont en haut de la page

    // ---- formulaire (ajout / modification) : toute la page ----
    ui->formEquipement->setGeometry(0, 0, W, H);
    ui->enteteFormEq->setGeometry(0, 0, W, 88);
    ui->labelNumeroEq->move(W - 170, 27);
    const int lC = W - 48;                     // largeur des cartes
    const int colF = (lC - 44 - 3 * 16) / 4;   // 4 champs par ligne
    auto placer = [colF](QWidget *libelle, QWidget *champ, int colonne, int nbColonnes = 1) {
        const int x = 22 + colonne * (colF + 16);
        const int l = nbColonnes * colF + (nbColonnes - 1) * 16;
        libelle->setGeometry(x, 42, l, 18);
        champ->setGeometry(x, 64, l, 38);
    };
    for (QFrame *carte : {ui->carteInfosEq, ui->carteModeleEq, ui->carteAchatEq})
        carte->resize(lC, carte->height());
    placer(ui->labelNomEq, ui->lineNomEq, 0);
    placer(ui->labelTypeEq, ui->comboTypeEq, 1);
    placer(ui->labelEtatEq, ui->comboEtatEq, 2);
    placer(ui->labelMarqueEq, ui->lineMarqueEq, 3);
    placer(ui->labelModeleEq, ui->comboModeleEq, 0, 2);
    placer(ui->labelSerieEq, ui->lineSerieEq, 2);
    placer(ui->labelResponsableEq, ui->comboResponsableEq, 3);
    placer(ui->labelDateAchatEq, ui->dateAchatEq, 0);
    placer(ui->labelPrixEq, ui->spinPrixEq, 1);
    placer(ui->labelDateMaintenanceEq, ui->dateMaintenanceEq, 2);
    placer(ui->labelFrequenceEq, ui->spinFrequenceEq, 3);

    const int hA = H - 86 - 12 - 458;          // carte aperçu : jusqu'au pied du formulaire
    ui->carteApercuEq->setGeometry(24, 458, lC, hA);
    const int lTexte = lC - 274 - 28;
    ui->labelApercuModeleEq->resize(lTexte, ui->labelApercuModeleEq->height());
    ui->labelApercuMaintEq->resize(lTexte, ui->labelApercuMaintEq->height());
    ui->labelErreurEq->resize(lTexte, ui->labelErreurEq->height());
    ui->piedFormEq->setGeometry(0, H - 86, W, 86);
    ui->btnAnnulerEq->move(W - 390, 20);
    ui->btnEnregistrerEq->move(W - 248, 20);
}


// Relit la base : machines, cadenas, pièces à changer, catalogue, responsables
void MainWindow::actualiserEquipements()
{
    m_listeEquipements = Equipement::lister(&m_erreurEquipements);
    m_cadenasEq = Cadenas::actifs();
    m_modelesEq = Modele::lister();
    m_employesEq = Cadenas::techniciens();
    m_piecesAChangerEq.clear();
    const QList<Piece> pieces = Piece::lister(-1);
    for (const Piece &p : pieces)
        if (p.niveau() == Piece::AChanger)
            ++m_piecesAChangerEq[p.idEquipement()];

    majStatistiquesEquipements();
    afficherEquipements();
}

// Cartes du haut, graphique de répartition et prochaines maintenances
void MainWindow::majStatistiquesEquipements()
{
    int fonctionnelles = 0, aEntretenir = 0, panne = 0;
    QMap<QString, int> parEtat;
    for (const Equipement &e : std::as_const(m_listeEquipements)) {
        ++parEtat[e.etat()];
        if (e.etat() == "Fonctionnel")
            ++fonctionnelles;
        if (e.etat() == "En panne" || e.etat() == "Hors service")
            ++panne;
        if (e.etat() != "Hors service" && joursRestantsEq(e) <= 7)
            ++aEntretenir;
    }
    const int total = m_listeEquipements.size();
    const auto pourcent = [total](int n) { return total ? qRound(100.0 * n / total) : 0; };

    ui->statTotalValueEq->setText(QString::number(total));
    ui->statTotalTrendEq->setText(QString("dont %1 en maintenance").arg(parEtat.value("En maintenance")));
    ui->statFonctValueEq->setText(QString::number(fonctionnelles));
    ui->statFonctTrendEq->setText(QString("%1 % du parc").arg(pourcent(fonctionnelles)));
    ui->statEntretienValueEq->setText(QString::number(aEntretenir));
    ui->statEntretienTrendEq->setText(tr("en retard ou sous 7 jours"));
    ui->statPanneValueEq->setText(QString::number(panne));
    ui->statPanneTrendEq->setText(QString("%1 sous cadenas").arg(m_cadenasEq.size()));

    QList<DonutRepartition::Part> parts;
    for (const QString &etat : QStringList{ "Fonctionnel", "En maintenance", "En panne", "Hors service" })
        parts.append({ etat, parEtat.value(etat), QColor(couleursEtatEq(etat).graphique) });
    m_donutEq->setParts(parts);

    // Les 5 machines dont la maintenance est la plus proche (hors service exclues)
    QList<Equipement> proches;
    for (const Equipement &e : std::as_const(m_listeEquipements))
        if (e.etat() != "Hors service")
            proches.append(e);
    std::sort(proches.begin(), proches.end(),
              [](const Equipement &a, const Equipement &b) { return joursRestantsEq(a) < joursRestantsEq(b); });
    QStringList lignes;
    for (int i = 0; i < qMin(5, proches.size()); ++i) {
        const auto m = maintenanceEq(proches[i]);
        lignes << QString("<table width='100%'><tr><td><b>%1</b></td><td align='right' style='color:%2;'><b>%3</b></td></tr></table>")
                      .arg(proches[i].nom().toHtmlEscaped(), m.second, m.first);
    }
    ui->maintListeEq->setText(lignes.isEmpty() ? tr("Aucune maintenance prévue.") : lignes.join(QString()));
}

// Tableau : filtre (recherche, état, type), tri, une ligne par machine
void MainWindow::afficherEquipements()
{
    const QString texte = ui->searchEquipementEq->text().trimmed();
    const QString etat = ui->comboFiltreEtatEq->currentIndex() > 0 ? ui->comboFiltreEtatEq->currentText() : QString();
    const QString type = ui->comboFiltreTypeEq->currentIndex() > 0 ? ui->comboFiltreTypeEq->currentText() : QString();

    QMap<int, QString> nomsEmployes;
    for (const auto &e : std::as_const(m_employesEq))
        nomsEmployes.insert(e.first, e.second.section(QStringLiteral(" · "), 0, 0));   // « Prénom Nom »

    QList<Equipement> liste;
    for (const Equipement &e : std::as_const(m_listeEquipements)) {
        if (!etat.isEmpty() && e.etat() != etat)
            continue;
        if (!type.isEmpty() && e.type() != type)
            continue;
        if (!texte.isEmpty()) {
            const Modele *m = modeleDeEquipement(e.idModele());
            const QString tout = QStringList{ e.nom(), e.type(), e.marque(), e.numeroSerie(), e.etat(),
                                              nomsEmployes.value(e.idEmploye()), m ? m->reference() : QString() }
                                     .join(' ');
            if (!tout.contains(texte, Qt::CaseInsensitive))
                continue;
        }
        liste.append(e);
    }

    switch (ui->comboTriEq->currentIndex()) {
    case 1:   // maintenance la plus proche (hors service en dernier)
        std::stable_sort(liste.begin(), liste.end(), [](const Equipement &a, const Equipement &b) {
            const bool ha = a.etat() == "Hors service", hb = b.etat() == "Hors service";
            return ha != hb ? hb : joursRestantsEq(a) < joursRestantsEq(b);
        });
        break;
    case 2:   // prix décroissant
        std::stable_sort(liste.begin(), liste.end(),
                         [](const Equipement &a, const Equipement &b) { return a.prixAchat() > b.prixAchat(); });
        break;
    case 3:   // achat le plus récent
        std::stable_sort(liste.begin(), liste.end(),
                         [](const Equipement &a, const Equipement &b) { return a.dateAchat() > b.dateAchat(); });
        break;
    default:  // nom
        std::stable_sort(liste.begin(), liste.end(), [](const Equipement &a, const Equipement &b) {
            return QString::localeAwareCompare(a.nom(), b.nom()) < 0;
        });
    }

    QTableWidget *t = ui->tableEq;
    t->clearContents();
    t->setRowCount(liste.size());
    for (int r = 0; r < liste.size(); ++r) {
        const Equipement &e = liste[r];
        const bool verrou = equipementVerrouille(e.id());

        auto *numero = new QTableWidgetItem(Identifiant::formater("EQP", e.id()));
        numero->setData(Qt::UserRole, e.id());
        numero->setForeground(QColor("#13878A"));   // même style d'ID que CLI-001, CMD-013, DA-011
        numero->setFont(policeEq(12, true));
        numero->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        t->setItem(r, 0, numero);

        // Machine : nom (+ cadenas) et « marque · modèle » en dessous
        const Modele *m = modeleDeEquipement(e.idModele());
        QString sousTitre = e.marque().isEmpty() ? tr("Sans marque") : e.marque();
        if (m)
            sousTitre += QStringLiteral(" · ") + m->reference();
        auto *machine = new QLabel(QString("%1<b style='color:%2;font-size:13px;'>%3</b><br><span style='color:#4B6461;font-size:11px;'>%4</span>")
                                       .arg(verrou ? iconeHtmlEq(":/icons/c_lock.png", 11) + "&nbsp;" : QString(),
                                            verrou ? "#B4432F" : "#0F6F74",
                                            QFontMetrics(policeEq(13, true))
                                                .elidedText(e.nom(), Qt::ElideRight, qMax(60, t->columnWidth(1) - (verrou ? 34 : 18)))
                                                .toHtmlEscaped(),
                                            sousTitre.toHtmlEscaped()));
        machine->setContentsMargins(8, 0, 0, 0);
        machine->setToolTip(e.nom());
        if (verrou) {
            const Cadenas &c = m_cadenasEq[e.id()];
            machine->setToolTip(tr("Bloquée par %1 depuis le %2\nRaison : %3")
                                    .arg(c.technicien(), c.datePose().toString("dd/MM/yyyy"), c.raison()));
        }
        t->setItem(r, 1, new QTableWidgetItem);
        t->setCellWidget(r, 1, machine);

        t->setItem(r, 2, new QTableWidgetItem);
        t->setCellWidget(r, 2, badgeEq(e.type(), "#E4EFEA", "#13878A"));

        const CouleursEtatEq c = couleursEtatEq(e.etat());
        t->setItem(r, 3, new QTableWidgetItem);
        t->setCellWidget(r, 3, badgeEq(QStringLiteral("● ") + e.etat(), c.fond, c.texte));

        // Maintenance : jours restants, et en dessous les pièces à changer (icône d'alerte du projet)
        const auto maint = maintenanceEq(e);
        const int aChanger = m_piecesAChangerEq.value(e.id());
        QString texteMaint = QString("<b style='color:%1;font-size:12px;'>%2</b>").arg(maint.second, maint.first);
        if (aChanger)
            texteMaint += QString("<br>%1&nbsp;<span style='color:#E2712B;font-size:11px;'>%2</span>")
                              .arg(iconeHtmlEq(":/icons/c_warning.png", 11), plurielEq(aChanger, "pièce", "pièces"));
        auto *maintenance = new QLabel(texteMaint);
        maintenance->setContentsMargins(8, 0, 0, 0);
        maintenance->setToolTip(aChanger ? tr("%1 à changer · l'œil des actions ouvre les pièces")
                                               .arg(plurielEq(aChanger, "pièce", "pièces"))
                                         : tr("Pièces en bon état"));
        t->setItem(r, 4, new QTableWidgetItem);
        t->setCellWidget(r, 4, maintenance);

        auto *responsable = new QTableWidgetItem(nomsEmployes.value(e.idEmploye(), QStringLiteral("—")));
        responsable->setFont(policeEq(12));
        responsable->setForeground(QColor("#16363A"));
        t->setItem(r, 5, responsable);

        // Actions de la ligne (icônes du projet) : voir les pièces, modifier, cadenas, supprimer
        // ordre de toute l'appli : Voir, Modifier, (actions du module), Supprimer en dernier
        QHBoxLayout *lay = nullptr;
        QWidget *actions = Gabarit::celluleActions(&lay);
        const auto bouton = [&](const QString &icone, const QString &aide, auto action) {
            auto *b = Gabarit::boutonAction(icone, aide);
            const int id = e.id();
            connect(b, &QToolButton::clicked, this, [action, id] { action(id); });
            lay->addWidget(b);
        };
        bouton(":/icons/c_eye.png", aChanger ? tr("Voir les pièces (%1 à changer)").arg(aChanger) : tr("Voir les pièces"),
               [this](int id) { ouvrirPiecesEquipement(id, QString()); });
        if (Droits::peut("equipement", Droits::Modifier))
            bouton(":/icons/c_edit.png", tr("Modifier"), [this](int id) { modifierEquipement(id); });
        // entretien fait : qui, ce qui a été réparé, pièces changées, ce qui a été pris dans le stock
        bouton(":/icons/e_check_teal.png", tr("Noter un entretien"), [this](int id) {
            const int i = indexEquipement(id);
            if (i < 0) return;
            QString resume;
            if (noterEntretien(this, m_listeEquipements[i], QDate::currentDate(), &resume)) {
                actualiserEquipements();
                if (!resume.isEmpty()) Fenetre::information(this, tr("Entretien"), resume);
            }
        });
        bouton(":/icons/c_lock.png", verrou ? tr("Retirer le cadenas") : tr("Poser un cadenas"),
               [this](int id) { cadenasEquipement(id); });
        if (Droits::peut("equipement", Droits::Supprimer))
            bouton(":/icons/c_trash.png", tr("Supprimer"), [this](int id) { supprimerEquipement(id); });
        lay->addStretch();
        t->setItem(r, 6, new QTableWidgetItem);
        t->setCellWidget(r, 6, actions);

        // Machine sous cadenas : ligne teintée en rouge
        if (verrou)
            for (int col = 0; col < 7; ++col)
                if (QTableWidgetItem *it = t->item(r, col))
                    it->setBackground(QColor("#F6E1DA"));
    }

    if (!m_erreurEquipements.isEmpty())
        ui->footerEq->setText(tr("<span style='color:#B4432F;'><b>Lecture de la base impossible</b> · %1</span>")
                                  .arg(m_erreurEquipements.toHtmlEscaped()));
    else
        ui->footerEq->setText(tr("Affichage de %1 sur %2 équipement(s)").arg(liste.size()).arg(m_listeEquipements.size()));
}

// ---------- Actions (CRUD) ----------

void MainWindow::on_btnNouveauEq_clicked()
{
    ouvrirFormulaireEquipement(-1);
}

void MainWindow::modifierEquipement(int id)
{
    const int i = indexEquipement(id);
    if (i < 0)
        return;
    if (equipementVerrouille(id)) {
        Fenetre::warning(this, tr("Machine bloquée"),
                             tr("« %1 » est sous cadenas : retirez d'abord le cadenas.").arg(m_listeEquipements[i].nom()));
        return;
    }
    ouvrirFormulaireEquipement(id);
}

// ---------- Formulaire (mainwindow.ui : formEquipement) : ajout et modification ----------

void MainWindow::ouvrirFormulaireEquipement(int id)
{
    if (!Droits::exiger(this, "equipement", Droits::Modifier)) return;
    const int i = indexEquipement(id);
    m_idFormEq = i >= 0 ? id : -1;
    const bool modification = m_idFormEq >= 0;
    const Equipement existant = modification ? m_listeEquipements[i] : Equipement();

    // en-tête et boutons
    ui->labelTitreFormEq->setText(modification ? tr("Modifier « %1 »").arg(existant.nom()) : tr("Nouvel équipement"));
    ui->labelSousTitreFormEq->setText(modification
                                          ? tr("Modifiez les informations de la machine puis enregistrez.")
                                          : tr("Tapez ou choisissez le modèle : la marque et le type se remplissent seuls, "
                                               "puis les pièces d'usure sont créées."));
    ui->labelNumeroEq->setText(modification ? QString("N° %1").arg(id) : tr("NOUVEAU"));
    ui->btnEnregistrerEq->setText(modification ? tr("Enregistrer les modifications") : tr("Ajouter l'équipement"));

    // modèles du catalogue : liste + suggestions pendant la frappe
    QStringList libelles;
    for (const Modele &m : std::as_const(m_modelesEq))
        libelles << m.libelle();
    {
        const QSignalBlocker bloc(ui->comboModeleEq);
        ui->comboModeleEq->clear();
        ui->comboModeleEq->addItem(tr("— Modèle inconnu —"));
        ui->comboModeleEq->addItems(libelles);
        auto *suggestions = new QCompleter(libelles, ui->comboModeleEq);
        suggestions->setCaseSensitivity(Qt::CaseInsensitive);
        suggestions->setFilterMode(Qt::MatchContains);
        connect(suggestions, qOverload<const QString &>(&QCompleter::activated), this, [this] { reconnaitreModeleEq(true); });
        if (QCompleter *ancien = ui->comboModeleEq->completer())
            ancien->deleteLater();
        ui->comboModeleEq->setCompleter(suggestions);
    }

    // responsables (table EMPLOYE)
    {
        const QSignalBlocker bloc(ui->comboResponsableEq);
        ui->comboResponsableEq->clear();
        ui->comboResponsableEq->addItem(tr("— Aucun —"), -1);
        for (const auto &e : std::as_const(m_employesEq))
            ui->comboResponsableEq->addItem(e.second, e.first);
    }

    // champs (vides pour un ajout, valeurs de la machine pour une modification)
    const QDate aujourdhui = QDate::currentDate();
    const QSignalBlocker b1(ui->comboTypeEq), b2(ui->comboEtatEq), b3(ui->dateMaintenanceEq), b4(ui->spinFrequenceEq),
        b5(ui->comboResponsableEq);
    ui->lineNomEq->setText(modification ? existant.nom() : QString());
    ui->comboTypeEq->setCurrentText(modification ? existant.type() : QStringLiteral("Machine à coudre"));
    ui->comboEtatEq->setCurrentText(modification ? existant.etat() : QStringLiteral("Fonctionnel"));
    ui->lineMarqueEq->setText(modification ? existant.marque() : QString());
    ui->lineSerieEq->setText(modification ? existant.numeroSerie() : QString());
    ui->comboResponsableEq->setCurrentIndex(modification ? qMax(0, ui->comboResponsableEq->findData(existant.idEmploye())) : 0);
    ui->dateAchatEq->setDate(modification ? existant.dateAchat() : aujourdhui);
    ui->spinPrixEq->setValue(modification ? existant.prixAchat() : 0.0);
    ui->dateMaintenanceEq->setDate(modification ? existant.derniereMaintenance() : aujourdhui);
    ui->spinFrequenceEq->setValue(modification ? existant.frequence() : 90);
    const Modele *m = modification ? modeleDeEquipement(existant.idModele()) : nullptr;
    ui->comboModeleEq->setEditText(m ? m->libelle() : QString());

    ui->labelErreurEq->hide();
    ui->labelApercuMaintEq->show();
    reconnaitreModeleEq(false);   // met aussi à jour l'aperçu

    ui->scrollEquipements->ensureVisible(0, 0);
    ui->formEquipement->show();
    ui->formEquipement->raise();
    QTimer::singleShot(0, ui->formEquipement, [this] { EntreePage::jouer(ui->formEquipement); });   // v46 : la page monte en apparaissant
    ui->lineNomEq->setFocus();
}

void MainWindow::fermerFormulaireEquipement()
{
    ui->formEquipement->hide();
    m_idFormEq = -1;
}

void MainWindow::on_btnAnnulerEq_clicked()
{
    fermerFormulaireEquipement();
}

// Cherche le modèle saisi dans le catalogue (comparaison de textes normalisés, voir Modele::reconnaitre)
void MainWindow::reconnaitreModeleEq(bool remplir)
{
    const QString saisie = ui->comboModeleEq->currentText().trimmed();
    const Modele *m = Modele::reconnaitre(saisie, ui->lineMarqueEq->text(), m_modelesEq);
    m_idModeleFormEq = m ? m->id() : -1;
    if (m) {
        ui->labelModeleEq->setText(tr("Modèle <span style='color:#13878A;'>· reconnu dans le catalogue</span>"));
        if (remplir) {
            ui->lineMarqueEq->setText(m->marque());
            ui->comboTypeEq->setCurrentText(m->type());
        }
    } else if (saisie.isEmpty()) {
        ui->labelModeleEq->setText(tr("Modèle"));
    } else {
        ui->labelModeleEq->setText(tr("Modèle <span style='color:#E2712B;'>· inconnu du catalogue</span>"));
    }
    majApercuFormEq();
}

// Aperçu : dessin selon le type, modèle reconnu, entretien, et prochaine maintenance (pied du formulaire)
void MainWindow::majApercuFormEq()
{
    ui->dessinFormEq->setPixmap(dessinMachineEq(MachineDessin::formePourType(ui->comboTypeEq->currentText()),
                                                ui->lineMarqueEq->text().trimmed()));

    const Modele *m = modeleDeEquipement(m_idModeleFormEq);
    const QString saisie = ui->comboModeleEq->currentText().trimmed();
    if (m)
        ui->labelApercuModeleEq->setText(tr("<b>%1</b> · %2<br><span style='color:#4B6461;'>%3</span>")
                                             .arg(m->libelle().toHtmlEscaped(), m->type().toHtmlEscaped(),
                                                  m->description().toHtmlEscaped()));
    else if (!saisie.isEmpty())
        ui->labelApercuModeleEq->setText(tr("<b>%1</b> n'est pas encore dans l'atelier.<br><span style='color:#4B6461;'>"
                                            "La machine recevra les pièces d'une autre « %2 » de l'atelier. Vous pourrez "
                                            "l'enregistrer comme modèle dans la fenêtre Pièces.</span>")
                                             .arg(saisie.toHtmlEscaped(), ui->comboTypeEq->currentText().toHtmlEscaped()));
    else
        ui->labelApercuModeleEq->setText(tr("<b>Choisissez un modèle</b> parmi les %1 du catalogue, ou tapez sa référence.<br>"
                                            "<span style='color:#4B6461;'>Les pièces d'usure de la machine sont créées "
                                            "automatiquement après l'ajout.</span>")
                                             .arg(m_modelesEq.size()));

    const QString responsable = ui->comboResponsableEq->currentData().toInt() >= 0
                                    ? ui->comboResponsableEq->currentText().section(QStringLiteral(" · "), 0, 0)
                                    : tr("aucun responsable");
    ui->labelApercuMaintEq->setText(tr("Entretien tous les <b>%1</b> · %2")
                                        .arg(plurielEq(ui->spinFrequenceEq->value(), "jour", "jours"), responsable.toHtmlEscaped()));

    // pied du formulaire : prochaine maintenance
    if (ui->comboEtatEq->currentText() == "Hors service") {
        ui->labelProchaineEq->setText(tr("Aucune <span style='font-size:14px;color:#5AA29B;'>· machine hors service</span>"));
        return;
    }
    const QDate prochaine = ui->dateMaintenanceEq->date().addDays(ui->spinFrequenceEq->value());
    const int restant = QDate::currentDate().daysTo(prochaine);
    QString couleur = "#13878A", quand;
    if (restant < 0)       { couleur = "#B4432F"; quand = tr("en retard de %1").arg(plurielEq(-restant, "jour", "jours")); }
    else if (restant == 0) { couleur = "#B4432F"; quand = tr("aujourd'hui"); }
    else                   { quand = tr("dans %1").arg(plurielEq(restant, "jour", "jours"));
                             if (restant <= 7) couleur = "#E2712B"; }
    ui->labelProchaineEq->setText(QString("%1 <span style='font-size:14px;color:%2;'>· %3</span>")
                                      .arg(prochaine.toString("dd/MM/yyyy"), couleur, quand));
}

Equipement MainWindow::lireFormulaireEquipement() const
{
    Equipement e(ui->lineNomEq->text().trimmed(), ui->comboTypeEq->currentText(), ui->lineMarqueEq->text().trimmed(),
                 ui->lineSerieEq->text().trimmed(), ui->dateAchatEq->date(), ui->spinPrixEq->value(),
                 ui->comboEtatEq->currentText(), ui->dateMaintenanceEq->date(), ui->spinFrequenceEq->value());
    e.setId(m_idFormEq);
    e.setIdModele(m_idModeleFormEq);
    e.setIdEmploye(ui->comboResponsableEq->currentData().toInt());
    return e;
}

// Contrôle de saisie
QStringList MainWindow::erreursFormulaireEquipement(const Equipement &e) const
{
    const QDate auj = QDate::currentDate();
    QStringList liste;
    if (e.nom().isEmpty())
        liste << tr("Le nom est obligatoire.");
    else if (e.nom().size() < 2 || e.nom().size() > 50)
        liste << tr("Le nom doit contenir entre 2 et 50 caractères.");
    if (e.numeroSerie().isEmpty())
        liste << tr("Le numéro de série est obligatoire.");
    if (e.prixAchat() <= 0)
        liste << tr("Le prix d'achat doit être supérieur à 0 DT.");
    if (e.dateAchat() > auj)
        liste << tr("La date d'achat ne peut pas être dans le futur.");
    if (e.derniereMaintenance() < e.dateAchat())
        liste << tr("La dernière maintenance ne peut pas précéder la date d'achat.");
    if (e.derniereMaintenance() > auj)
        liste << tr("La dernière maintenance ne peut pas être dans le futur.");
    for (const Equipement &autre : m_listeEquipements)
        if (autre.id() != e.id() && !e.numeroSerie().isEmpty()
            && autre.numeroSerie().compare(e.numeroSerie(), Qt::CaseInsensitive) == 0) {
            liste << tr("Le numéro de série « %1 » est déjà utilisé par « %2 ».").arg(e.numeroSerie(), autre.nom());
            break;
        }
    return liste;
}

// Create ou Update, puis retour à la liste
void MainWindow::on_btnEnregistrerEq_clicked()
{
    Equipement e = lireFormulaireEquipement();
    const QStringList liste = erreursFormulaireEquipement(e);
    if (!liste.isEmpty()) {
        QStringList echappees;
        for (const QString &erreur : liste)
            echappees << erreur.toHtmlEscaped();
        ui->labelErreurEq->setText(iconeHtmlEq(":/icons/c_warning.png", 14) + "&nbsp; " + echappees.join("<br>"));
        ui->labelApercuMaintEq->hide();   // la place de la ligne « Entretien » sert aux erreurs
        ui->labelErreurEq->show();
        return;
    }
    ui->labelErreurEq->hide();
    ui->labelApercuMaintEq->show();

    const bool ajout = m_idFormEq < 0;
    const QString modeleSaisi = m_idModeleFormEq < 0 ? ui->comboModeleEq->currentText().trimmed() : QString();
    if (!(ajout ? e.ajouter() : e.modifier())) {
        Fenetre::critical(this, ajout ? tr("Ajout") : tr("Modification"),
                              tr("L'opération a échoué :\n%1").arg(e.derniereErreur()));
        return;
    }
    fermerFormulaireEquipement();
    actualiserEquipements();
    // Ajout : la base a déjà créé les pièces de la machine (trigger), on ouvre directement la fenêtre Pièces
    if (ajout && e.id() >= 0 && indexEquipement(e.id()) >= 0)
        ouvrirPiecesEquipement(e.id(), modeleSaisi);
}

void MainWindow::supprimerEquipement(int id)
{
    if (!Droits::exiger(this, "equipement", Droits::Supprimer)) return;
    const int i = indexEquipement(id);
    if (i < 0)
        return;
    const QString nom = m_listeEquipements[i].nom();
    if (equipementVerrouille(id)) {
        Fenetre::warning(this, tr("Machine bloquée"), tr("« %1 » est sous cadenas : retirez d'abord le cadenas.").arg(nom));
        return;
    }
    if (!Confirmation::supprimer(this, "l'équipement", nom)) return;
    Equipement e;
    if (!e.supprimer(id)) {
        Fenetre::critical(this, tr("Suppression"), tr("La suppression a échoué :\n%1").arg(e.derniereErreur()));
        return;
    }
    actualiserEquipements();
}

// ---------- Métiers ----------

// Métier : cadenas de sécurité (le code n'est jamais stocké en clair, seulement son empreinte SHA-256)
void MainWindow::cadenasEquipement(int id)
{
    const int i = indexEquipement(id);
    if (i < 0)
        return;
    const QString nomMachine = m_listeEquipements[i].nom();

    if (!equipementVerrouille(id)) {
        CadenasDialog dialogue(nomMachine, m_employesEq, this);
        if (dialogue.exec() != QDialog::Accepted)
            return;
        Cadenas c(id, dialogue.idTechnicien(), dialogue.raison());
        if (!c.poser(dialogue.code()))
            Fenetre::critical(this, tr("Cadenas"), tr("Le cadenas n'a pas pu être posé :\n%1").arg(c.derniereErreur()));
        actualiserEquipements();
        return;
    }

    // Retrait : on demande le code (avec le bouton « œil » pour voir ce qu'on tape)
    Cadenas c = m_cadenasEq[id];
    CadenasDialog saisie(nomMachine,
                         tr("Cadenas posé par <b>%1</b> le %2.<br>Raison : %3<br><br>Saisissez le code secret pour le retirer.")
                             .arg(c.technicien().toHtmlEscaped(), c.datePose().toString("dd/MM/yyyy"),
                                  c.raison().toHtmlEscaped()),
                         this);
    if (saisie.exec() != QDialog::Accepted)
        return;
    const QString code = saisie.code();
    if (!c.retirer(code)) {
        Fenetre::warning(this, tr("Cadenas"), tr("Le cadenas n'a pas été retiré :\n%1").arg(c.derniereErreur()));
        return;
    }
    actualiserEquipements();
}

// Métier : pièces d'usure (dessin de la machine, usure = jours écoulés / durée de vie)
void MainWindow::ouvrirPiecesEquipement(int id, const QString &modeleSaisi)
{
    const int i = indexEquipement(id);
    if (i < 0)
        return;
    const Equipement e = m_listeEquipements[i];
    PiecesDialog dialogue(e, modeleDeEquipement(e.idModele()), equipementVerrouille(id), modeleSaisi, this);
    if (!dialogue.erreur().isEmpty()) {
        Fenetre::critical(this, tr("Pièces"), tr("Lecture des pièces impossible :\n%1").arg(dialogue.erreur()));
        return;
    }
    dialogue.exec();
    actualiserEquipements();   // pièces à changer, nouveau modèle éventuel
}

void MainWindow::on_btnPiecesEq_clicked()
{
    const int id = equipementSelectionne();
    if (id < 0) {
        Fenetre::information(this, tr("Pièces"), tr("Sélectionnez d'abord une machine dans le tableau."));
        return;
    }
    ouvrirPiecesEquipement(id, QString());
}

void MainWindow::on_btnCadenasEq_clicked()
{
    const int id = equipementSelectionne();
    if (id < 0) {
        Fenetre::information(this, tr("Cadenas"), tr("Sélectionnez d'abord une machine dans le tableau."));
        return;
    }
    cadenasEquipement(id);
}

// Métier : planning d'entretien automatique (3 règles, glisser-déposer, entretien fait)
void MainWindow::on_btnPlanningEq_clicked()
{
    PlanningDialog dialogue(this);
    dialogue.exec();
    actualiserEquipements();   // un entretien fait change la date de dernière maintenance
}

// « Imprimer » : même page que « Imprimer le catalogue » des produits (aperçu, réglages, PDF / PNG / imprimante)
// Fiche diagnostic d'une machine : état, ce qu'il faut faire, pièces, historique des entretiens
static std::shared_ptr<ProduitInterface::DocumentImprimable> diagnosticMachine(const Equipement &e, const QString &responsable,
                                                                              QString *resume)
{
    using C = DocumentSections::Case;
    using P = DocumentSections::Puce;
    const QDate aujourdhui = QDate::currentDate();
    const CouleursEtatEq c = couleursEtatEq(e.etat());
    const auto maint = maintenanceEq(e);
    const QMap<int, Cadenas> cadenas = Cadenas::actifs();
    const QList<Piece> pieces = Piece::lister(e.id());
    const QList<Entretien> historique = Entretien::historique(e.id());

    auto doc = std::make_shared<DocumentSections>(
        e.nom(), QString("Fiche diagnostic  ·  %1%2").arg(e.type(), e.marque().isEmpty() ? QString() : " · " + e.marque()),
        QString("Machine N° %1   ·   N° de série %2   ·   Éditée le %3")
            .arg(e.id()).arg(e.numeroSerie().isEmpty() ? QStringLiteral("—") : e.numeroSerie(), aujourdhui.toString("dd/MM/yyyy")));

    doc->titreSection("État de la machine");
    const QDate prochaine = e.derniereMaintenance().isValid() ? e.derniereMaintenance().addDays(e.frequence()) : QDate();
    doc->cases({C{"État", e.etat(), QColor(c.texte)},
                C{"Responsable", responsable.isEmpty() ? QStringLiteral("Aucun") : responsable, QColor()},
                C{"Dernier entretien", e.derniereMaintenance().isValid() ? e.derniereMaintenance().toString("dd/MM/yyyy") : QStringLiteral("—"), QColor()},
                C{"Prochain entretien", prochaine.isValid() ? prochaine.toString("dd/MM/yyyy") + "\n" + maint.first : maint.first,
                  QColor(maint.second)}});
    if (cadenas.contains(e.id())) {
        const Cadenas k = cadenas.value(e.id());
        doc->cases({C{"Sous cadenas", QString("Posé le %1 par %2 : %3")
                                          .arg(k.datePose().toString("dd/MM/yyyy"), k.technicien(), k.raison()),
                      QColor("#B4432F")}});
    }

    // Ce qu'il faut faire
    QList<P> afaire;
    if (e.etat() == "En panne")
        afaire << P{"La machine est en panne : la réparer avant de la remettre en production.", QColor("#B4432F")};
    if (e.etat() == "Hors service")
        afaire << P{"La machine est hors service : décider de la réparer ou de la remplacer.", QColor("#4B6461")};
    const int jours = joursRestantsEq(e);
    if (e.etat() != "Hors service") {
        if (jours < 0)
            afaire << P{QString("Entretien en retard de %1 jour(s) : le faire au plus vite.").arg(-jours), QColor("#B4432F")};
        else if (jours <= 7)
            afaire << P{QString("Entretien à faire dans %1 jour(s).").arg(jours), QColor("#E2712B")};
    }
    int aChanger = 0, bientot = 0;
    for (const Piece &pc : pieces) {
        if (pc.niveau() == Piece::AChanger) {
            ++aChanger;
            afaire << P{QString("Changer la pièce « %1 » (usée à %2 %).").arg(pc.nom()).arg(pc.usure()), QColor("#B4432F")};
        } else if (pc.niveau() == Piece::Bientot) {
            ++bientot;
            afaire << P{QString("Prévoir la pièce « %1 » : à changer dans %2 jour(s).").arg(pc.nom()).arg(qMax(0, pc.joursRestants())),
                        QColor("#E2712B")};
        }
    }
    doc->titreSection("Ce qu'il faut faire");
    if (afaire.isEmpty())
        doc->texte("Rien à signaler : la machine est en bon état et ses pièces ne sont pas usées.", QColor("#13878A"));
    else
        doc->puces(afaire);

    // Pièces
    doc->titreSection("Pièces de la machine");
    QList<TableauImprimable::Ligne> lp;
    for (const Piece &pc : pieces) {
        const QString couleur = pc.niveau() == Piece::AChanger ? "#B4432F" : pc.niveau() == Piece::Bientot ? "#E2712B" : "#13878A";
        const QString etat = pc.niveau() == Piece::AChanger ? QStringLiteral("À changer")
                           : pc.niveau() == Piece::Bientot ? QStringLiteral("Bientôt") : QStringLiteral("Bon état");
        lp << TableauImprimable::Ligne{{pc.nom(), QColor(), true},
                                       {pc.dateChangement().isValid() ? pc.dateChangement().toString("dd/MM/yyyy") : QStringLiteral("—")},
                                       {QString("%1 j").arg(pc.dureeVie())},
                                       {QString("%1 %").arg(pc.usure()), QColor(couleur), true},
                                       {etat, QColor(couleur), true}};
    }
    doc->tableau({{"Pièce", 34}, {"Changée le", 18, true}, {"Durée de vie", 16, true}, {"Usure", 14, true}, {"État", 18, true}},
                 lp, "Aucune pièce enregistrée pour cette machine.");

    // Historique
    doc->titreSection("Historique des entretiens");
    QList<TableauImprimable::Ligne> lh;
    for (const Entretien &en : historique) {
        QStringList pris;
        for (const ArticleUtilise &a : en.articles)
            pris << QString("%1 %2 %3").arg(QLocale(QLocale::French).toString(a.quantite, 'g', 6), a.unite, a.nom).simplified();
        lh << TableauImprimable::Ligne{{en.date.toString("dd/MM/yyyy"), QColor("#13878A"), true},
                                       {en.technicien.isEmpty() ? QStringLiteral("—") : en.technicien},
                                       {en.travaux.isEmpty() ? QStringLiteral("—") : en.travaux},
                                       {en.piecesChangees.isEmpty() ? QStringLiteral("—") : en.piecesChangees.join("\n")},
                                       {pris.isEmpty() ? QStringLiteral("—") : pris.join("\n")}};
    }
    doc->tableau({{"Date", 13}, {"Fait par", 17}, {"Ce qui a été réparé", 30}, {"Pièces changées", 19}, {"Pris dans le stock", 21}},
                 lh, "Aucun entretien noté pour l'instant. Notez-en un avec la coche « Noter un entretien » de la machine.");
    doc->fin();

    *resume = QString("<b>Fiche diagnostic</b> · %1 page(s) A4<br>%2 pièce(s) à changer, %3 bientôt, %4 entretien(s) noté(s).")
                  .arg(doc->nombrePages()).arg(aChanger).arg(bientot).arg(historique.size());
    return doc;
}

void MainWindow::on_btnExportEq_clicked()
{
    auto *contenu = new QComboBox;
    contenu->addItem("Toutes les machines", -1);
    contenu->addItem("Machines affichées (filtres actuels)", -2);
    contenu->insertSeparator(contenu->count());
    for (const Equipement &e : std::as_const(m_listeEquipements))
        contenu->addItem(QString("Diagnostic : %1").arg(e.nom()), e.id());
    const int choisie = equipementSelectionne();
    if (choisie >= 0) {
        const int i = contenu->findData(choisie);
        if (i >= 0) contenu->setCurrentIndex(i);
    }
    contenu->setMaxVisibleItems(14);

    auto creer = [this, contenu](QString *resume) -> std::shared_ptr<ProduitInterface::DocumentImprimable> {
        QMap<int, QString> nomsEmployes;
        for (const auto &e : std::as_const(m_employesEq))
            nomsEmployes.insert(e.first, e.second.section(QStringLiteral(" · "), 0, 0));
        const int choix = contenu->currentData().toInt();
        if (choix >= 0) {
            const int i = indexEquipement(choix);
            if (i >= 0) {
                const Equipement &e = m_listeEquipements[i];
                return diagnosticMachine(e, nomsEmployes.value(e.idEmploye()), resume);
            }
        }
        QList<Equipement> liste;
        if (choix == -2) {
            for (int r = 0; r < ui->tableEq->rowCount(); ++r) {
                const int i = ui->tableEq->item(r, 0) ? indexEquipement(ui->tableEq->item(r, 0)->data(Qt::UserRole).toInt()) : -1;
                if (i >= 0)
                    liste << m_listeEquipements[i];
            }
        } else {
            liste = m_listeEquipements;
        }
        const QMap<int, Cadenas> cadenas = Cadenas::actifs();
        QMap<int, int> usees;   // machine -> pièces à changer
        for (const Piece &pc : Piece::lister(-1))
            if (pc.niveau() == Piece::AChanger)
                usees[pc.idEquipement()]++;

        QList<TableauImprimable::Colonne> colonnes = {{"N°", 9, true}, {"Machine", 27}, {"Travaille dessus", 20},
                                                      {"État", 15}, {"Prochain entretien", 16}, {"Pièces à changer", 13, true}};
        QList<TableauImprimable::Ligne> lignes;
        int fonct = 0, entretien = 0, panne = 0;
        for (const Equipement &e : std::as_const(liste)) {
            const auto maint = maintenanceEq(e);
            const CouleursEtatEq c = couleursEtatEq(e.etat());
            if (e.etat() == "Fonctionnel") ++fonct;
            else if (e.etat() == "En maintenance") ++entretien;
            else ++panne;
            const int u = usees.value(e.id());
            lignes << TableauImprimable::Ligne{
                {Identifiant::formater("EQP", e.id()), QColor("#13878A"), true},
                {e.nom() + "\n" + e.type() + (e.marque().isEmpty() ? QString() : " · " + e.marque()), QColor(), false},
                {nomsEmployes.value(e.idEmploye(), QStringLiteral("—"))},
                {e.etat() + (cadenas.contains(e.id()) ? QStringLiteral("\nSous cadenas") : QString()), QColor(c.texte), true},
                {maint.first, QColor(maint.second), false},
                {u ? QString::number(u) : QStringLiteral("—"), u ? QColor("#B4432F") : QColor(), u > 0}};
        }
        const int n = int(lignes.size());
        auto doc = std::make_shared<TableauImprimable>(
            "Parc machines", "Dar el san3aa  ·  Atelier de confection — équipements",
            QString("Édité le %1   ·   %2 machine(s)").arg(QDate::currentDate().toString("dd/MM/yyyy")).arg(n),
            colonnes, lignes,
            QString("Résumé : %1 machine(s) · %2 fonctionnelle(s) · %3 en maintenance · %4 en panne ou hors service")
                .arg(n).arg(fonct).arg(entretien).arg(panne));
        *resume = QString("<b>%1 machine(s)</b> · %2 page(s) A4<br>Machine, qui travaille dessus, état et entretien.")
                      .arg(n).arg(doc->nombrePages());
        return doc;
    };
    ouvrirImpressionListe(ui->pageEquipements, "Imprimer le parc machines",
                          "Toutes les machines, ou la fiche diagnostic d'une machine : ce qu'il faut faire, les pièces et les entretiens.",
                          QString("%1 machine(s)").arg(m_listeEquipements.size()),
                          {ProduitInterface::creerChamp("Contenu", contenu)}, creer, "equipements_dar_el_san3aa");
}
