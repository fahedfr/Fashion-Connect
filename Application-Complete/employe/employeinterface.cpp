// =============================================================================
//  MODULE EMPLOYÉS - partie GRAPHIQUE (interface) : classe EmployeInterface
//  Page Employés (liste, filtres, cartes), pages plein écran (formulaire, emplois du temps,
//  statistiques), graphiques (anneau, barres) et boîtes de dialogue du module.
//  Toutes les requêtes SQL sont dans la classe Employe (employe.cpp).
// =============================================================================
#include "documentsections.h"
#include "tableauimprimable.h"
#include "identifiant.h"
#include "gabarit.h"
#include "confirmation.h"
#include "employeinterface.h"
#include "mainwindow.h"
#include <QFont>
#include <QFrame>
#include <QListWidget>
#include "commande.h"      // MailLivraison : e-mail du compte au nouvel employé (compte Gmail de l'atelier)
#include "calendriersemaine.h"
#include "parametres.h"   // ModeSombre : ce qui est dessiné à la main suit le mode sombre
#include "equipement.h"
#include <QPointer>
#include <QStackedWidget>
#include <QMenu>
#include <QSqlQuery>
#include "fenetres.h"      // fenêtres de message communes (module Design)
#include "langue.h"   // module Langue : français / arabe
#include "employe.h"
#include "ui_mainwindow.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QSqlDatabase>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QFormLayout>
#include <QDialog>
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QDateEdit>
#include <QTimeEdit>
#include <QRadioButton>
#include <QButtonGroup>
#include <QPushButton>
#include <QLabel>
#include <QRegularExpressionValidator>
#include <QRegularExpression>
#include <QDebug>
#include <QSet>
#include <QDate>
#include <QTime>
#include <QVariant>
#include <QBrush>
#include <QColor>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QStringConverter>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QIcon>
#include <QStyle>
#include <QToolButton>
#include <QPixmap>
#include <QPainter>
#include <QPainterPath>
#include <QTextEdit>
#include <QCalendarWidget>
#include <QCheckBox>
#include <QLinearGradient>
#include <QTextCharFormat>
#include <QSignalBlocker>
#include <QLocale>
#include <QAbstractItemView>
#include <QGraphicsDropShadowEffect>
#include <QMouseEvent>
#include <QToolTip>
#include <QEvent>
#include <cmath>
#include <algorithm>
#include <functional>
#include <memory>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLinearGradient>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QTextDocument>
#include <QDateTime>
#include <QPrintDialog>
#include <QPrinter>
#include <QProcess>
#include <QProcessEnvironment>
#include <QScrollArea>
#include <QSpinBox>
#include <QProgressBar>
#include <QMessageBox>
#include <QDesktopServices>
#include <QTimer>
#include <QUrl>

// Photo ronde d'un employé (définie plus bas, dans la partie « PHOTOS DES EMPLOYÉS »)
namespace { QPixmap photoRonde(int id, int d, const QColor &anneau, qreal epaisseur);
            bool copierPhotoEmploye(int id, const QString &src); }

// -----------------------------------------------------------------------------
// Boîte de dialogue Sombre personnalisée (Fond noir, texte blanc, coins arrondis)
// -----------------------------------------------------------------------------
class CustomDarkDialog : public QDialog
{
public:
    enum Type {
        Success,
        Error,
        Warning,
        ConfirmDelete,
        Information
    };

    CustomDarkDialog(QWidget *parent, Type type, const QString &titre, const QString &message, const QString &detailsSql = "")
        : QDialog(parent)
    {
        setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setFixedWidth(400);

        auto *rootLayout = new QVBoxLayout(this);
        rootLayout->setContentsMargins(8, 8, 8, 8);

        auto *container = new QFrame(this);
        container->setStyleSheet(
            "QFrame { background-color: #16363A; border: 1px solid #16363A; border-radius: 10px; }"
        );

        auto *shadow = new QGraphicsDropShadowEffect(container);
        shadow->setBlurRadius(20);
        shadow->setColor(QColor(0, 0, 0, 160));
        shadow->setOffset(0, 6);
        container->setGraphicsEffect(shadow);

        auto *cardLayout = new QVBoxLayout(container);
        cardLayout->setContentsMargins(16, 12, 16, 16);
        cardLayout->setSpacing(14);

        // Barre de titre : Titre + Bouton Fermer ✕
        auto *headerLayout = new QHBoxLayout();
        headerLayout->setContentsMargins(0, 0, 0, 0);
        headerLayout->setSpacing(8);

        auto *lblTitle = new QLabel(titre, container);
        lblTitle->setStyleSheet("color: #FFFDF8; font-size: 13px; font-weight: bold; font-family: 'DS Manrope'; background: transparent; border: none;");
        headerLayout->addWidget(lblTitle, 1);

        auto *btnClose = new QPushButton("✕", container);
        btnClose->setFixedSize(24, 24);
        btnClose->setCursor(Qt::PointingHandCursor);
        btnClose->setStyleSheet("QPushButton { background: transparent; color: #8C918A; border: none; border-radius: 12px; font-weight: bold; font-size: 12px; } QPushButton:hover { background: #16363A; color: #FFFDF8; }");
        connect(btnClose, &QPushButton::clicked, this, &QDialog::reject);
        headerLayout->addWidget(btnClose);

        cardLayout->addLayout(headerLayout);

        // Corps : Icône circulaire à gauche + Message à droite (fidèle à la capture)
        auto *bodyLayout = new QHBoxLayout();
        bodyLayout->setContentsMargins(4, 4, 4, 4);
        bodyLayout->setSpacing(14);
        bodyLayout->setAlignment(Qt::AlignTop);

        QString iconChar = "i";
        QString iconBg = "#5AA29B"; // Bleu vif capture
        if (type == Error) {
            iconChar = "✕"; iconBg = "#B4432F";
        } else if (type == Warning) {
            iconChar = "!"; iconBg = "#E2712B";
        } else if (type == ConfirmDelete) {
            iconChar = "!"; iconBg = "#B4432F";
        }

        auto *lblIcon = new QLabel(iconChar, container);
        lblIcon->setFixedSize(38, 38);
        lblIcon->setAlignment(Qt::AlignCenter);
        lblIcon->setStyleSheet(QString(
            "background-color: %1; color: #FFFDF8; font-size: 20px; font-weight: bold; font-family: 'DS Manrope'; border-radius: 19px; border: none;"
        ).arg(iconBg));
        bodyLayout->addWidget(lblIcon, 0, Qt::AlignTop);

        auto *textLayout = new QVBoxLayout();
        textLayout->setSpacing(6);

        auto *lblMessage = new QLabel(message, container);
        lblMessage->setWordWrap(true);
        lblMessage->setStyleSheet("color: #FFFDF8; font-size: 13px; font-family: 'DS Manrope'; font-weight: 500; line-height: 1.4; background: transparent; border: none;");
        textLayout->addWidget(lblMessage);

        if (!detailsSql.isEmpty()) {
            auto *boxDetails = new QTextEdit(container);
            boxDetails->setReadOnly(true);
            boxDetails->setText(detailsSql);
            boxDetails->setMaximumHeight(70);
            boxDetails->setStyleSheet("background: #16363A; border: 1px solid #B4432F; border-radius: 6px; font-family: Consolas; font-size: 11px; color: #B4432F; padding: 6px;");
            textLayout->addWidget(boxDetails);
        }

        bodyLayout->addLayout(textLayout, 1);
        cardLayout->addLayout(bodyLayout);

        // Boutons d'action (bouton sombre #16363A fidèle à la capture)
        auto *btnLayout = new QHBoxLayout();
        btnLayout->setSpacing(10);
        btnLayout->addStretch();

        if (type == ConfirmDelete) {
            auto *btnAnnuler = new QPushButton("Annuler", container);
            btnAnnuler->setCursor(Qt::PointingHandCursor);
            btnAnnuler->setStyleSheet("QPushButton { background: #16363A; color: #FFFDF8; border: 1px solid #4B6461; border-radius: 6px; font-size: 12px; font-weight: 500; min-height: 28px; padding: 4px 16px; font-family: 'DS Manrope'; } QPushButton:hover { background: #16363A; border-color: #8C918A; }");
            connect(btnAnnuler, &QPushButton::clicked, this, &QDialog::reject);

            auto *btnConfirm = new QPushButton("Confirmer la suppression", container);
            btnConfirm->setCursor(Qt::PointingHandCursor);
            btnConfirm->setStyleSheet("QPushButton { background: #B4432F; color: #FFFDF8; border: none; border-radius: 6px; font-weight: bold; font-size: 12px; min-height: 28px; padding: 4px 16px; font-family: 'DS Manrope'; } QPushButton:hover { background: #B4432F; }");
            connect(btnConfirm, &QPushButton::clicked, this, &QDialog::accept);

            btnLayout->addWidget(btnAnnuler);
            btnLayout->addWidget(btnConfirm);
        } else {
            auto *btnOk = new QPushButton("OK", container);
            btnOk->setCursor(Qt::PointingHandCursor);
            btnOk->setStyleSheet("QPushButton { background: #16363A; color: #FFFDF8; border: 1px solid #4B6461; border-radius: 6px; font-weight: 500; font-size: 13px; min-height: 28px; min-width: 76px; padding: 4px 20px; font-family: 'DS Manrope'; } QPushButton:hover { background: #16363A; border-color: #8C918A; } QPushButton:pressed { background: #16363A; }");
            connect(btnOk, &QPushButton::clicked, this, &QDialog::accept);
            btnLayout->addWidget(btnOk);
        }

        cardLayout->addLayout(btnLayout);
        rootLayout->addWidget(container);
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            m_dragPosition = event->globalPosition().toPoint() - frameGeometry().topLeft();
            event->accept();
        }
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (event->buttons() & Qt::LeftButton) {
            move(event->globalPosition().toPoint() - m_dragPosition);
            event->accept();
        }
    }

private:
    QPoint m_dragPosition;
};

// -----------------------------------------------------------------------------
// DonutChartWidget : Camembert / Donut moderne avec Hover interactif
// -----------------------------------------------------------------------------
DonutChartWidget::DonutChartWidget(QWidget *parent)
    : QWidget(parent)
    , m_hoveredSlice(-1)
{
    setMinimumSize(220, 200);
    setStyleSheet("background: transparent;");
    setMouseTracking(true);
}

void DonutChartWidget::setData(const QList<SliceData> &data, const QString &centerText)
{
    m_data = data;
    m_centerText = centerText;
    m_hoveredSlice = -1;
    update();
}

void DonutChartWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    double total = 0.0;
    for (const auto &s : m_data) total += s.value;

    const int w = width();
    const int h = height();
    const int size = qMin(w - 20, h - 20);
    const QRectF rect((w - size) / 2.0, (h - size) / 2.0, size, size);

    if (total <= 0.0) {
        p.setPen(QPen(ModeSombre::fond(QColor("#E4EFEA")), 12));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(rect.adjusted(10, 10, -10, -10));
        p.setPen(ModeSombre::texte(QColor("#5AA29B")));
        p.setFont(QFont("DS Manrope", 11, QFont::DemiBold));
        Langue::drawText(p, rect, Qt::AlignCenter, "Aucune\ndonnée");
        return;
    }

    double currentAngle = 90.0;
    for (int i = 0; i < m_data.size(); ++i) {
        const auto &s = m_data[i];
        if (s.value <= 0) continue;
        const double spanAngle = -(s.value / total) * 360.0;

        // Légère mise en valeur de la tranche survolée
        QRectF drawRect = rect;
        if (i == m_hoveredSlice) {
            const double midAngle = (currentAngle + spanAngle / 2.0) * M_PI / 180.0;
            const double offset = 6.0;
            drawRect = rect.translated(-qCos(midAngle) * offset, qSin(midAngle) * offset);
        }

        p.setPen(Qt::NoPen);
        p.setBrush(s.color);
        p.drawPie(drawRect, qRound(currentAngle * 16), qRound(spanAngle * 16));
        currentAngle += spanAngle;
    }

    // Trou central Donut
    const double innerRatio = 0.62;
    const double innerMargin = (size * (1.0 - innerRatio)) / 2.0;
    const QRectF innerRect = rect.adjusted(innerMargin, innerMargin, -innerMargin, -innerMargin);
    p.setBrush(ModeSombre::fond(Qt::white));
    p.setPen(QPen(ModeSombre::fond(QColor("#E4EFEA")), 1.5));
    p.drawEllipse(innerRect);

    // Texte central — affiche le pourcentage de la tranche survolée ou le texte normal
    if (m_hoveredSlice >= 0 && m_hoveredSlice < m_data.size()) {
        const SliceData &hs = m_data[m_hoveredSlice];
        const int pct = qRound((hs.value / total) * 100.0);
        const QString pctStr = QString("%1 %").arg(pct);
        // Cercle coloré dans le trou
        p.setPen(Qt::NoPen);
        p.setBrush(ModeSombre::actif() ? hs.color.darker(230) : hs.color.lighter(170));
        p.drawEllipse(innerRect.adjusted(6, 6, -6, -6));
        p.setPen(ModeSombre::actif() ? hs.color.lighter(190) : hs.color.darker(140));
        p.setFont(QFont("DS Manrope", 15, QFont::Bold));
        Langue::drawText(p, innerRect.adjusted(0, -10, 0, 0), Qt::AlignCenter, pctStr);
        p.setFont(QFont("DS Manrope", 9));
        Langue::drawText(p, innerRect.adjusted(0, 14, 0, 0), Qt::AlignCenter, hs.label);
    } else {
        p.setPen(ModeSombre::texte(QColor("#0F6F74")));
        p.setFont(QFont("DS Manrope", 12, QFont::Bold));
        const QString txt = m_centerText.isEmpty() ? QString("%1\nEMP").arg(qRound(total)) : m_centerText;
        Langue::drawText(p, innerRect, Qt::AlignCenter, txt);
    }
}

void DonutChartWidget::mouseMoveEvent(QMouseEvent *event)
{
    double total = 0.0;
    for (const auto &s : m_data) total += s.value;

    if (total <= 0.0) {
        m_hoveredSlice = -1;
        update();
        return;
    }

    const int w = width();
    const int h = height();
    const int size = qMin(w - 20, h - 20);
    const QRectF rect((w - size) / 2.0, (h - size) / 2.0, size, size);

    const double innerRatio = 0.62;
    const double innerMargin = (size * (1.0 - innerRatio)) / 2.0;
    const QRectF innerRect = rect.adjusted(innerMargin, innerMargin, -innerMargin, -innerMargin);

    const QPointF pos = event->position();
    const QPointF center = rect.center();
    const double dx = pos.x() - center.x();
    const double dy = pos.y() - center.y();
    const double dist = qSqrt(dx * dx + dy * dy);

    // Vérifier si le curseur est dans la couronne du donut
    const double outerR = size / 2.0;
    const double innerR = innerRect.width() / 2.0;

    int newHovered = -1;
    if (dist >= innerR && dist <= outerR) {
        // Calculer l'angle du curseur (en degrés, 0° = droite, sens antihoraire)
        double angle = qAtan2(-dy, dx) * 180.0 / M_PI;
        // Convertir pour correspondre à la convention Qt (départ 90°, sens horaire)
        angle = 90.0 - angle;
        if (angle < 0) angle += 360.0;

        double currentAngle = 0.0;
        for (int i = 0; i < m_data.size(); ++i) {
            if (m_data[i].value <= 0) continue;
            const double spanAngle = (m_data[i].value / total) * 360.0;
            if (angle >= currentAngle && angle < currentAngle + spanAngle) {
                newHovered = i;
                break;
            }
            currentAngle += spanAngle;
        }
    }

    if (newHovered != m_hoveredSlice) {
        m_hoveredSlice = newHovered;
        update();
    }

    // Afficher un tooltip avec les détails
    if (m_hoveredSlice >= 0) {
        const SliceData &hs = m_data[m_hoveredSlice];
        const int pct = qRound((hs.value / total) * 100.0);
        QToolTip::showText(event->globalPosition().toPoint(),
                           QString("%1 : %2 employé(s) (%3 %)").arg(hs.label).arg(qRound(hs.value)).arg(pct),
                           this);
    } else {
        QToolTip::hideText();
    }

    QWidget::mouseMoveEvent(event);
}

void DonutChartWidget::leaveEvent(QEvent *event)
{
    m_hoveredSlice = -1;
    update();
    QWidget::leaveEvent(event);
}

// -----------------------------------------------------------------------------
// BarChartWidget : Graphique en barres modernes
// -----------------------------------------------------------------------------
BarChartWidget::BarChartWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(120);
    setStyleSheet("background: transparent;");
}

void BarChartWidget::setData(const QList<BarData> &data)
{
    m_data = data;
    update();
}

void BarChartWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    if (m_data.isEmpty()) {
        p.setPen(ModeSombre::texte(QColor("#5AA29B")));
        p.setFont(QFont("DS Manrope", 11));
        Langue::drawText(p, rect(), Qt::AlignCenter, "Aucune statistique disponible");
        return;
    }

    double maxVal = 0.0;
    for (const auto &b : m_data) {
        if (b.value > maxVal) maxVal = b.value;
    }
    if (maxVal <= 0.0) maxVal = 1.0;

    const int marginL = 10;
    const int marginR = 10;
    const int totalW = width() - marginL - marginR;
    const int rowH = qMax(26, height() / m_data.size());

    int y = 6;
    for (const auto &b : m_data) {
        // Label
        p.setFont(QFont("DS Manrope", 10, QFont::DemiBold));
        p.setPen(ModeSombre::texte(QColor("#0F6F74")));
        Langue::drawText(p, marginL, y + 14, b.label);

        // Valeur texte à droite
        const QString valStr = b.valueStr.isEmpty() ? QString::number(b.value, 'f', 0) : b.valueStr;
        p.setFont(QFont("DS Manrope", 10, QFont::Bold));
        p.setPen(ModeSombre::texte(QColor("#0F6F74")));
        Langue::drawText(p, QRect(marginL, y, totalW, 16), Qt::AlignRight | Qt::AlignVCenter, valStr);

        // Barre d'arrière-plan
        const int barY = y + 18;
        const int barH = 7;
        p.setPen(Qt::NoPen);
        p.setBrush(ModeSombre::fond(QColor("#E4EFEA")));
        p.drawRoundedRect(QRectF(marginL, barY, totalW, barH), 3.5, 3.5);

        // Barre remplie
        const double fillW = qBound(6.0, (b.value / maxVal) * totalW, (double)totalW);
        p.setBrush(b.color);
        p.drawRoundedRect(QRectF(marginL, barY, fillW, barH), 3.5, 3.5);

        y += rowH;
    }
}

// -----------------------------------------------------------------------------
// Helpers de style UI
// -----------------------------------------------------------------------------
static void styleCombo(QComboBox *cb)
{
    if (!cb) return;
    cb->setStyleSheet(
        "QComboBox { background: #FFFDF8; border: 1px solid #EAE2D5; border-radius: 8px; padding: 5px 32px 5px 10px; font-size: 12px; color: #16363A; font-family: 'DS Manrope'; font-weight: 600; min-height: 32px; } "
        "QComboBox:focus, QComboBox:hover { border: 1.5px solid #13878A; } "
        "QComboBox::drop-down { subcontrol-origin: padding; subcontrol-position: top right; width: 28px; border-left: 1px solid #EAE2D5; border-top-right-radius: 8px; border-bottom-right-radius: 8px; background: #FAF6EF; } "
        "QComboBox::down-arrow { image: url(:/icons/chevron_bas.png); width: 13px; height: 13px; } "
        "QComboBox QAbstractItemView { background-color: #FFFDF8; color: #16363A; selection-background-color: #F3EDE3; selection-color: #13878A; border: 1px solid #EAE2D5; border-radius: 8px; padding: 4px; outline: none; } "
        "QComboBox QAbstractItemView::item { min-height: 28px; color: #16363A; padding: 4px 8px; } "
        "QComboBox QAbstractItemView::item:selected, QComboBox QAbstractItemView::item:hover { background-color: #F3EDE3; color: #13878A; }"
    );
}

// -----------------------------------------------------------------------------
// Helpers du design « Commandes » (page Employés + formulaire)
// -----------------------------------------------------------------------------

// Change la propriété « class » d'un widget (utilisée par les feuilles de style) et le re-stylise
static void definirClasse(QWidget *w, const char *classe)
{
    if (!w) return;
    w->setProperty("class", classe);
    if (w->style()) {
        w->style()->unpolish(w);
        w->style()->polish(w);
    }
}

// Badge arrondi d'une cellule du tableau : « ● texte » (même forme que les badges des commandes)
static QWidget *badgeEmploye(const QString &texte, const QString &fond, const QString &couleur)
{
    auto *conteneur = new QWidget;
    auto *lay = new QHBoxLayout(conteneur);
    lay->setContentsMargins(2, 0, 2, 0);
    auto *badge = new QLabel(QStringLiteral("● ") + texte);
    badge->setAlignment(Qt::AlignCenter);
    badge->setFixedHeight(20);
    badge->setStyleSheet(QString("background:%1;color:%2;border-radius:10px;padding:0 6px;"
                                 "font-size:10px;font-weight:bold;").arg(fond, couleur));
    lay->addWidget(badge);
    return conteneur;
}

// Couleurs des badges : mêmes teintes que les statuts / paiements des commandes
static QWidget *badgePosteEmploye(const QString &poste)
{
    const QString p = poste.toLower();
    if (p.contains("admin") || p.contains("cadre")) return badgeEmploye(poste, "#E4EFEA", "#13878A");
    if (p.contains("coutur"))                       return badgeEmploye(poste, "#E4EFEA", "#1DA19F");
    if (p.contains("vendeur"))                      return badgeEmploye(poste, "#E4EFEA", "#1DA19F");
    if (p.contains("livreur"))                      return badgeEmploye(poste, "#FBEADB", "#E2712B");
    if (p.contains("magasin"))                      return badgeEmploye(poste, "#F6EACB", "#C2861E");
    return badgeEmploye(poste, "#E4EFEA", "#1DA19F");
}

static QWidget *badgeCategorieEmploye(const QString &categorie)
{
    const QString c = categorie.toLower();
    if (c.contains("partiel"))     return badgeEmploye(categorie, "#F6EACB", "#C2861E");
    if (c.contains("permanent"))   return badgeEmploye(categorie, "#E4EFEA", "#13878A");
    if (c.contains("contractuel")) return badgeEmploye(categorie, "#E4EFEA", "#1DA19F");
    if (c.contains("stagiaire"))   return badgeEmploye(categorie, "#E4EFEA", "#1DA19F");
    if (c.contains("cadre"))       return badgeEmploye(categorie, "#E4EFEA", "#13878A");
    if (c.contains("plein"))       return badgeEmploye(categorie, "#E2EEE4", "#13878A");
    return badgeEmploye(categorie, "#E4EFEA", "#1DA19F");
}

EmployeInterface::EmployeInterface(Ui::MainWindow *uiWindow, QWidget *parent)
    : QObject(parent)
    , ui(uiWindow)
    , m_parent(parent)
{
    Employe::assurerSchema();
    construireComposantsGraphiques();
    configurerTableau();

    connect(ui->filterSearch, &QLineEdit::textChanged, this, &EmployeInterface::filtrer);
    connect(ui->filterPoste, &QComboBox::currentTextChanged, this, &EmployeInterface::filtrer);
    if (m_filterCategorie) {
        connect(m_filterCategorie, &QComboBox::currentTextChanged, this, &EmployeInterface::filtrer);
    }

    connect(ui->addButton, &QPushButton::clicked, this, &EmployeInterface::ajouterEmploye);
    connect(ui->btnEmploiTemps, &QPushButton::clicked, this, &EmployeInterface::ouvrirEmploisDuTemps);
    connect(ui->btnStats, &QPushButton::clicked, this, &EmployeInterface::afficherStatistiques);
    connect(ui->btnExport, &QPushButton::clicked, this, &EmployeInterface::exporterEmployes);

    actualiserTableau();
}

EmployeInterface::~EmployeInterface()
{
    if (m_mailProcess && m_mailProcess->state() != QProcess::NotRunning) {
        m_mailProcess->kill();
        m_mailProcess->waitForFinished(1000);
    }
}

void EmployeInterface::definirUtilisateurConnecte(const QString &login)
{
    m_utilisateurLogin = login.trimmed();
    int idEmp = 0;
    QString nomComplet;
    QString poste;
    Employe::utilisateurParLogin(m_utilisateurLogin, &idEmp, &nomComplet, &poste);

    m_utilisateurNom = nomComplet.isEmpty() ? (m_utilisateurLogin.isEmpty() ? QString("Admin") : m_utilisateurLogin) : nomComplet;
    m_utilisateurPoste = poste;
    m_estAdmin = poste.contains("admin", Qt::CaseInsensitive)
              || m_utilisateurLogin.compare("admin", Qt::CaseInsensitive) == 0
              || m_utilisateurLogin.compare("adminn", Qt::CaseInsensitive) == 0;

    mettreAJourDroitsAdminEmploiTemps();
}

// -----------------------------------------------------------------------------
// Composants graphiques de la vue principale Employé
// -----------------------------------------------------------------------------
void EmployeInterface::construireComposantsGraphiques()
{
    if (!ui || !ui->pageEmployes) return;

    QWidget *page = ui->pageEmployes;

    // ---- Fond : la même image que la page Commandes ----
    m_bgFond = new QLabel(page);
    m_bgFond->setPixmap(QPixmap(QStringLiteral(":/icons/fond.png")));
    m_bgFond->setScaledContents(true);
    m_bgFond->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_bgFond->lower();

    // ---- Titres de page ----
    ui->pageTitle->setText("Gestion des employés");
    ui->pageSubtitle->setText("Gérez vos employés, générez les plannings par poste et suivez les salaires.");

    // ---- Bannière en haut à droite ----
    m_banniere = new QFrame(page);
    m_banniere->setObjectName("banner");
    m_banniere->setStyleSheet("QFrame#banner{background:rgba(255,255,255,0.78);"
                              "border:1px solid rgba(255,255,255,0.95);border-radius:14px;}");
    m_banniere->resize(466, 82);
    m_banniereSacs = new QLabel(m_banniere);
    m_banniereSacs->setGeometry(15, 5, 235, 72);
    m_banniereSacs->setPixmap(QPixmap(QStringLiteral(":/icons/banner_bags.png")));
    m_banniereSacs->setScaledContents(true);
    m_banniereSacs->setAlignment(Qt::AlignCenter);
    m_banniereTexte = new QLabel("Chaque employé fait vivre notre savoir-faire", m_banniere);
    m_banniereTexte->setGeometry(255, 12, 195, 58);
    m_banniereTexte->setWordWrap(true);
    m_banniereTexte->setAlignment(Qt::AlignCenter);
    m_banniereTexte->setStyleSheet("color:#13878A;font-family:'DS Playfair';font-size:14px;font-weight:bold;");

    // ---- 4 cartes de statistiques (même forme que Total / Préparation / Livraison / Livrées) ----
    auto preparerCarte = [](CarteStat &c, const QString &pix, const QString &titre, const QString &cssTitre) {
        definirClasse(c.carte, "stat");
        c.icone->setStyleSheet(QString());
        c.icone->setText(QString());
        c.icone->setPixmap(QPixmap(pix));
        c.icone->setScaledContents(true);
        c.icone->setAlignment(Qt::AlignCenter);
        c.titre->setText(titre);
        c.titre->setStyleSheet(cssTitre);
        definirClasse(c.titre, "statTitle");
        c.valeur->setStyleSheet(QString());
        definirClasse(c.valeur, "statValue");
        c.tendance->setStyleSheet(QString());
        definirClasse(c.tendance, "statTrend");
    };

    // carte 1 : les widgets de mainwindow.ui
    m_cartes[0].carte = ui->statCard;
    m_cartes[0].icone = ui->statIcon;
    m_cartes[0].titre = ui->statTitle;
    m_cartes[0].valeur = ui->statValue;
    m_cartes[0].tendance = new QLabel("Tous les employés", ui->statCard);
    // cartes 2, 3 et 4
    for (int i = 1; i < 4; ++i) {
        m_cartes[i].carte = new QFrame(page);
        m_cartes[i].icone = new QLabel(m_cartes[i].carte);
        m_cartes[i].titre = new QLabel(m_cartes[i].carte);
        m_cartes[i].valeur = new QLabel("0", m_cartes[i].carte);
        m_cartes[i].tendance = new QLabel(QStringLiteral("—"), m_cartes[i].carte);
    }
    preparerCarte(m_cartes[0], ":/icons/stat_total.png", "Total des employés", QString());
    preparerCarte(m_cartes[1], ":/icons/stat_prep.png", "Cadres & Admin", "color:#E2712B;font-weight:bold;font-size:11px;");
    preparerCarte(m_cartes[2], ":/icons/stat_liv.png", "Couture & Atelier", "color:#13878A;font-weight:bold;font-size:11px;");
    preparerCarte(m_cartes[3], ":/icons/stat_done.png", "Vente & Logistique", QString());
    // des icônes d'employés (celles des commandes n'avaient rien à voir ici)
    const char *icones[] = {":/icons/t_employes.png", ":/icons/t_clients.png", ":/icons/t_produits.png", ":/icons/t_commandes.png"};
    for (int i = 0; i < 4; ++i) {
        QPixmap rond(138, 138);                // 46 x 46 à l'écran, net aussi sur un écran agrandi
        rond.fill(Qt::transparent);
        QPainter p(&rond);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#E8F6F3"));
        p.drawEllipse(rond.rect());
        p.drawPixmap(QRect(37, 37, 64, 64), QPixmap(icones[i]));
        p.end();
        m_cartes[i].icone->setPixmap(rond);
    }
    m_cardCadres = m_cartes[1].carte;   m_valCadres = m_cartes[1].valeur;   m_subCadres = m_cartes[1].tendance;
    m_cardTech = m_cartes[2].carte;     m_valTech = m_cartes[2].valeur;     m_subTech = m_cartes[2].tendance;
    m_cardTerrain = m_cartes[3].carte;  m_valTerrain = m_cartes[3].valeur;  m_subTerrain = m_cartes[3].tendance;

    // ---- Barre de filtres : même style que le formulaire (comme la page Commandes) ----
    const QString styleFiltres = QStringLiteral(
        "QLineEdit,QComboBox,QDateEdit{background:white;border:1px solid #EAE2D5;border-radius:10px;"
        "padding:0 12px;color:#16363A;font-size:12px;}"
        "QLineEdit:hover,QComboBox:hover,QDateEdit:hover{border-color:#DCD2C1;}"
        "QLineEdit:focus,QComboBox:focus,QDateEdit:focus{border:1.5px solid #13878A;}"
        "QComboBox::drop-down,QDateEdit::drop-down{subcontrol-origin:padding;subcontrol-position:center right;"
        "width:30px;border:none;background:transparent;}"
        "QComboBox::down-arrow,QDateEdit::down-arrow{image:url(:/images/ic_chev_down.png);width:12px;height:12px;"
        "margin-right:10px;}"
        "QComboBox QAbstractItemView{background:white;border:1px solid #EAE2D5;padding:4px;outline:0;color:#16363A;"
        "selection-background-color:#F3EDE3;selection-color:#13878A;}");

    ui->filterSearch->setStyleSheet(styleFiltres);
    ui->filterSearch->setPlaceholderText("Rechercher un employé, un poste, un CIN...");
    ui->filterSearch->addAction(QIcon(":/images/ic_search_grey.png"), QLineEdit::LeadingPosition);
    ui->filterSearch->setClearButtonEnabled(true);

    ui->filterPoste->setStyleSheet(styleFiltres);

    m_filterCategorie = new QComboBox(page);
    m_filterCategorie->addItem("Toutes les catégories");
    for (const QString &cat : Employe::categoriesDisponibles())
        m_filterCategorie->addItem(cat);
    m_filterCategorie->setStyleSheet(styleFiltres);

    // Bouton principal d'ajout (comme « Nouvelle commande »)
    ui->addButton->setText(QStringLiteral("  Ajouter un employé"));
    ui->addButton->setIcon(QIcon(QStringLiteral(":/icons/plus_white.png")));
    ui->addButton->setIconSize(QSize(16, 16));
    ui->addButton->setStyleSheet(QString());
    ui->addButton->setCursor(Qt::PointingHandCursor);

    // ---- Panneau du tableau ----
    ui->tableCard->setStyleSheet(QString());
    definirClasse(ui->tableCard, "panel");
    ui->sectionTitle->setText("Liste des employés");
    ui->sectionTitle->setStyleSheet(QString());
    definirClasse(ui->sectionTitle, "panelTitle");
    m_iconeListe = new QLabel(ui->tableCard);
    m_iconeListe->setPixmap(QPixmap(QStringLiteral(":/icons/p_list.png")));
    m_iconeListe->setScaledContents(true);
    ui->emptyLabel->setStyleSheet("color:#4B6461;font-size:10px;");

    // ---- Colonne de droite : répartition ----
    m_cardRepartition = new QFrame(page);
    definirClasse(m_cardRepartition, "panel");
    m_iconeRepart = new QLabel(m_cardRepartition);
    m_iconeRepart->setPixmap(QPixmap(QStringLiteral(":/icons/p_pie.png")));
    m_iconeRepart->setScaledContents(true);
    m_titreRepart = new QLabel("Répartition des employés", m_cardRepartition);
    definirClasse(m_titreRepart, "panelTitle");
    m_donut = new DonutChartWidget(m_cardRepartition);
    m_donut->setMinimumSize(0, 0);
    m_donut->setFixedSize(100, 100);
    m_repartLegend = new QLabel(m_cardRepartition);
    m_repartLegend->setTextFormat(Qt::RichText);
    m_repartLegend->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_repartLegend->setStyleSheet("font-size:10px;color:#4B6461;");

    // ---- Colonne de droite : employés récents ----
    m_cardRecents = new QFrame(page);
    definirClasse(m_cardRecents, "panel");
    m_iconeRecents = new QLabel(m_cardRecents);
    m_iconeRecents->setPixmap(QPixmap(QStringLiteral(":/icons/t_employes.png")));
    m_iconeRecents->setScaledContents(true);
    m_titreRecents = new QLabel("Employés récents", m_cardRecents);
    definirClasse(m_titreRecents, "panelTitle");
    for (int i = 0; i < 5; ++i) {
        m_lblRecents[i] = new QLabel(m_cardRecents);
        m_lblRecents[i]->setTextFormat(Qt::RichText);
        m_lblRecents[i]->setStyleSheet("font-size:9px;color:#13878A;background:#FAF6EF;border-radius:4px;padding-left:4px;");
        m_lblRecents[i]->setMouseTracking(true);
        m_lblRecents[i]->setProperty("recentIdx", i);
        m_lblRecents[i]->installEventFilter(this);   // survol = aperçu, clic = ouvrir dans la page
    }

    // Aperçu d'un employé récent : simple carte posée dans la page (aucune fenêtre séparée)
    m_apercuRecent = new QFrame(page);
    m_apercuRecent->setObjectName("apercuRecentEmp");
    m_apercuRecent->setStyleSheet("QFrame#apercuRecentEmp{background:white;border:1px solid #13878A;border-radius:12px;}"
                                  "QLabel{background:transparent;border:none;color:#16363A;font-size:11px;font-family:'DS Manrope';}");
    m_apercuRecent->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    m_apercuRecent->setFixedSize(236, 126);
    {
        auto *lay = new QVBoxLayout(m_apercuRecent);
        lay->setContentsMargins(14, 10, 14, 10);
        m_apercuRecentTexte = new QLabel(m_apercuRecent);
        m_apercuRecentTexte->setTextFormat(Qt::RichText);
        m_apercuRecentTexte->setWordWrap(true);
        m_apercuRecentTexte->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        lay->addWidget(m_apercuRecentTexte);
        auto *ombre = new QGraphicsDropShadowEffect(m_apercuRecent);
        ombre->setBlurRadius(18);
        ombre->setOffset(0, 4);
        ombre->setColor(QColor(0, 107, 112, 70));
        m_apercuRecent->setGraphicsEffect(ombre);
        m_apercuRecent->hide();
    }

    // ---- Colonne de droite : actions rapides ----
    m_cardActions = ui->rightCard;
    m_cardActions->setStyleSheet(QString());
    definirClasse(m_cardActions, "panel");
    m_iconeActions = new QLabel(m_cardActions);
    m_iconeActions->setPixmap(QPixmap(QStringLiteral(":/icons/p_bolt.png")));
    m_iconeActions->setScaledContents(true);
    m_titreActions = new QLabel("Actions rapides", m_cardActions);
    definirClasse(m_titreActions, "panelTitle");

    struct DefBouton { QPushButton *bouton; const char *texte; const char *icone; };
    const DefBouton boutons[] = {
        { ui->btnEmploiTemps, "Planning", ":/icons/e_clock_teal.png" },
        { ui->btnStats,       "Statistiques",     ":/icons/e_trend_teal.png" },
        { ui->btnExport,      "Imprimer",         ":/icons/download_teal.png" },
    };
    ui->btnAddEmployee->hide();   // supprimé : « Ajouter un employé » existe déjà en haut de la page
    for (const DefBouton &d : boutons) {
        d.bouton->setStyleSheet(QString());
        d.bouton->setText(QString::fromUtf8(d.texte));
        d.bouton->setIcon(QIcon(QString::fromUtf8(d.icone)));
        d.bouton->setIconSize(QSize(14, 14));
        d.bouton->setCursor(Qt::PointingHandCursor);
        definirClasse(d.bouton, "quick");
    }
}

void EmployeInterface::mettreAJourChips(int total, int cadres, int couture, int vente, int autres)
{
    if (m_chipTous) m_chipTous->setText(QString("Tous (%1)").arg(total));
    if (m_chipCadres) m_chipCadres->setText(QString("Cadres (%1)").arg(cadres));
    if (m_chipCouture) m_chipCouture->setText(QString("Couture (%1)").arg(couture));
    if (m_chipVente) m_chipVente->setText(QString("Vente (%1)").arg(vente));
    if (m_chipAutres) m_chipAutres->setText(QString("Autres (%1)").arg(autres));
}

void EmployeInterface::selectionnerChip(const QString &groupe)
{
    m_chipActif = groupe;

    auto updateChipStyle = [](QPushButton *chip, bool actif) {
        if (!chip) return;
        if (actif) {
            chip->setStyleSheet("background-color: #0F6F74; color: #FFFDF8; border-radius: 16px; font-weight: bold; font-size: 12px; padding: 5px 14px; min-height: 30px; border: none; font-family: 'DS Manrope';");
        } else {
            chip->setStyleSheet("QPushButton { background-color: #FFFDF8; border: 1px solid #EAE2D5; border-radius: 16px; color: #13878A; font-weight: bold; font-size: 12px; padding: 5px 14px; min-height: 30px; font-family: 'DS Manrope'; } QPushButton:hover { background-color: #F3EDE3; }");
        }
    };

    updateChipStyle(m_chipTous, groupe == "Tous");
    updateChipStyle(m_chipCadres, groupe == "Cadres");
    updateChipStyle(m_chipCouture, groupe == "Couture");
    updateChipStyle(m_chipVente, groupe == "Vente");
    updateChipStyle(m_chipAutres, groupe == "Autres");

    filtrer();
}

void EmployeInterface::redimensionner(int contentW, int contentH)
{
    if (!ui || !ui->pageEmployes) return;

    // Interface dessinée pour 1090 x 762 (comme la page Commandes) ; en plus grand, les éléments s'élargissent
    const int W = qMax(1090, contentW);
    const int H = qMax(762, contentH);

    if (m_bgFond) m_bgFond->setGeometry(0, 0, W, H);

    const int droite = W - 24;                 // marge de droite
    const int colD = 250;                      // colonne de droite (répartition, récents, actions)
    const int xD = droite - colD;

    // ---- en-tête + cartes de statistiques ----
    ui->pageTitle->setGeometry(24, 14, 500, 42);
    ui->pageSubtitle->setGeometry(26, 58, 650, 22);
    // boutons d'action en haut à droite (gabarit commun, comme Produits) : la bannière laisse sa place
    if (m_banniere) m_banniere->hide();
    if (!m_barreActions) {
        ui->btnEmploiTemps->setText("Planning");
        ui->btnStats->setText("Statistiques");
        ui->btnExport->setText("Imprimer");   // même mot que Produits
        ui->addButton->setText("Ajouter un employé");
        m_barreActions = Gabarit::barreActions(ui->addButton->parentWidget(),
                                               {ui->btnEmploiTemps, ui->btnStats, ui->btnExport}, ui->addButton);
        Gabarit::stylePilule(ui->filterPoste);
        if (m_filterCategorie) Gabarit::stylePilule(m_filterCategorie);
    }
    Gabarit::placerBarre(m_barreActions, droite);

    const int largStat = (W - 48 - 3 * 14) / 4;
    for (int i = 0; i < 4; ++i) {
        CarteStat &c = m_cartes[i];
        if (!c.carte) continue;
        c.carte->setGeometry(24 + i * (largStat + 14), 96, largStat, 86);
        const int largTexte = qMax(60, largStat - 88);
        c.icone->setGeometry(15, 18, 46, 46);
        c.titre->setGeometry(78, 13, largTexte, 18);
        c.valeur->setGeometry(78, 34, largTexte, 28);
        c.tendance->setGeometry(78, 62, largTexte, 16);
    }

    // ---- barre de filtres : la recherche prend la place restante ----
    ui->filterSearch->hide();   // la recherche est celle de la barre du haut
    Gabarit::rangerFiltres({ui->filterPoste, m_filterCategorie}, 24, 198);

    // ---- tableau des employés ----
    const int lT = xD - 16 - 24, hT = H - 242 - 48;
    ui->tableCard->setGeometry(24, 242, lT, hT);
    ui->sectionTitle->setGeometry(42, 12, 274, 25);
    if (m_iconeListe) m_iconeListe->setGeometry(16, 15, 18, 18);
    ui->employeesTable->setGeometry(12, 48, lT - 24, hT - 100);
    ajusterColonnesTableau();
    ui->emptyLabel->setGeometry(16, hT - 50, 350, 20);

    // ---- colonne de droite ----
    const int yActions = H - 48 + 10;          // plus de carte « Actions rapides » : les récents vont jusqu'en bas

    if (m_cardRepartition) {
        m_cardRepartition->setGeometry(xD, 242, colD, 145);
        m_iconeRepart->setGeometry(14, 13, 18, 18);
        m_titreRepart->setGeometry(40, 10, 188, 24);
        m_donut->move(14, 38);
        m_repartLegend->setGeometry(118, 40, 126, 96);
    }

    if (m_cardRecents) {
        const int hR = yActions - 10 - 397;
        m_cardRecents->setGeometry(xD, 397, colD, hR);
        m_iconeRecents->setGeometry(14, 13, 18, 18);
        m_titreRecents->setGeometry(40, 10, 140, 24);
        const int hLigne = 24;
        const int pas = qBound(hLigne + 2, (hR - 42 - hLigne - 8) / 4, 33);
        for (int i = 0; i < 5; ++i)
            m_lblRecents[i]->setGeometry(14, 42 + i * pas, 222, hLigne);
    }

    if (m_cardActions) m_cardActions->hide();   // ses boutons sont en haut de la page
}

// Sur un grand écran on affiche aussi l'e-mail et l'adresse ; sinon ils restent dans l'info-bulle du nom
void EmployeInterface::ajusterColonnesTableau()
{
    if (!ui || !ui->employeesTable) return;
    const bool large = ui->employeesTable->width() >= 1050;
    ui->employeesTable->setColumnHidden(6, !large);
    ui->employeesTable->setColumnHidden(7, !large);
    ui->employeesTable->setColumnWidth(9, Gabarit::LARGEUR_ACTIONS);   // même colonne Actions partout
}

void EmployeInterface::show()
{
    if (ui && ui->pageEmployes) {
        ui->pageEmployes->show();
        ui->pageEmployes->raise();
    }
}

void EmployeInterface::hide()
{
    if (ui && ui->pageEmployes) {
        ui->pageEmployes->hide();
    }
}

void EmployeInterface::raise()
{
    if (ui && ui->pageEmployes) {
        ui->pageEmployes->raise();
    }
}

bool EmployeInterface::isVisible() const
{
    return ui && ui->pageEmployes && ui->pageEmployes->isVisible();
}

void EmployeInterface::appliquerRecherche(const QString &texte)
{
    if (ui && ui->filterSearch) {
        ui->filterSearch->setText(texte);
    }
}

// -----------------------------------------------------------------------------
// Configuration du Tableau Employé
// -----------------------------------------------------------------------------
void EmployeInterface::configurerTableau()
{
    if (!ui || !ui->employeesTable) return;

    QTableWidget *t = ui->employeesTable;
    t->setColumnCount(10);
    const QStringList headers = {
        "N°", "Employé", "CIN / Badge", "Poste", "Catégorie",
        "Téléphone", "Email", "Adresse", "Salaire", "Actions"
    };
    t->setHorizontalHeaderLabels(headers);

    // Le style (fond, lignes, en-tête) vient de la feuille de la page : c'est celui du tableau des commandes
    t->setStyleSheet(QString());
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(46);   // 46 px : la photo ronde de l'employé tient dans la ligne
    t->setIconSize(QSize(34, 34));
    t->setShowGrid(false);
    t->setFocusPolicy(Qt::NoFocus);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setAlternatingRowColors(false);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->setMouseTracking(true);

    QHeaderView *h = t->horizontalHeader();
    h->setHighlightSections(false);
    h->setFixedHeight(36);
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    h->setMinimumSectionSize(40);
    h->setStretchLastSection(false);
    // N°, Employé (s'adapte), CIN, Poste, Catégorie, Téléphone, Email, Adresse, Salaire, Actions
    const int largeurs[] = {70, 120, 76, 118, 100, 78, 150, 120, 92, 94};
    for (int c = 0; c < 10; ++c) {
        h->setSectionResizeMode(c, QHeaderView::Fixed);
        t->setColumnWidth(c, largeurs[c]);
    }
    h->setSectionResizeMode(1, QHeaderView::Stretch);
    t->setColumnHidden(6, true);   // Email et Adresse : visibles seulement sur grand écran (voir redimensionner)
    t->setColumnHidden(7, true);
}

// -----------------------------------------------------------------------------
// READ : Chargement du tableau principal avec badges capsules (Style Image 5)
// -----------------------------------------------------------------------------
void EmployeInterface::actualiserTableau()
{
    if (!ui || !ui->employeesTable) return;

    QSqlQuery query = Employe::listerTous();
    if (!query.isActive()) {
        qDebug() << "Erreur SELECT EMPLOYE :" << query.lastError().text();
        ui->emptyLabel->setText("Erreur de lecture : " + query.lastError().text());
        ui->statValue->setText("0");
        return;
    }

    ui->employeesTable->setRowCount(0);

    int countTotal = 0;
    int countCadres = 0;
    int countCouture = 0;
    int countVenteLog = 0;
    int countAutres = 0;

    QMap<QString, int> repartitionPostes;
    QSet<QString> postesSet;
    struct EmployeRecent { int id; QString nom; QDate dateEmbauche; };
    QList<EmployeRecent> recents;

    while (query.next()) {
        const int id = query.value("ID_EMPLOYE").toInt();
        const QString cin = query.value("CIN").toString().trimmed();
        const QString nom = query.value("NOM").toString().trimmed();
        const QString prenom = query.value("PRENOM").toString().trimmed();
        const QString poste = query.value("POSTE").toString().trimmed();
        const QString categorie = query.value("CATEGORIE").toString().trimmed();
        const QString tel = query.value("TELEPHONE").toString().trimmed();
        const QString email = query.value("EMAIL").toString().trimmed();
        const QString adresse = query.value("ADRESSE").toString().trimmed();
        const double salaire = query.value("SALAIRE").toDouble();
        const double prime = query.value("PRIME").toDouble();
        const QString dateEmb = query.value("DATE_EMB").toString();
        const QString login = query.value("LOGIN").toString();

        if (nom.isEmpty() && prenom.isEmpty() && cin.isEmpty()) continue;

        countTotal++;
        repartitionPostes[poste]++;
        recents.append(EmployeRecent{id, (prenom + " " + nom).trimmed(), QDate::fromString(dateEmb, "yyyy-MM-dd")});
        if (!poste.isEmpty()) postesSet.insert(poste);

        const QString pLower = poste.toLower();
        if (pLower.contains("admin") || pLower.contains("cadre")) {
            countCadres++;
        } else if (pLower.contains("coutur")) {
            countCouture++;
        } else if (pLower.contains("vendeur") || pLower.contains("livreur") || pLower.contains("magasin")) {
            countVenteLog++;
        } else {
            countAutres++;
        }

        const QString idFormat = QString("EMP-%1").arg(id, 3, 10, QChar('0'));
        const int row = ui->employeesTable->rowCount();
        ui->employeesTable->insertRow(row);

        // 0: N° de l'employé : gras, couleur du module (comme le N° de commande)
        auto *itId = new QTableWidgetItem(idFormat);
        itId->setData(Qt::UserRole, id);
        {
            QFont f = itId->font();
            f.setBold(true);
            itId->setFont(f);
        }
        itId->setForeground(QColor("#13878A"));
        ui->employeesTable->setItem(row, 0, itId);

        // 1: Nom complet
        auto *itNom = new QTableWidgetItem(prenom + " " + nom);
        itNom->setIcon(QIcon(photoRonde(id, 34, QColor("#C4ECE2"), 2.5)));   // photo ronde (ou photo par défaut)
        itNom->setToolTip(QString("Login: %1\nDate embauche: %2\nEmail: %3\nAdresse: %4\nCatégorie: %5")
                              .arg(login, dateEmb, email, adresse, categorie));
        ui->employeesTable->setItem(row, 1, itNom);

        // 2: CIN / Badge
        auto *itCin = new QTableWidgetItem(cin);
        ui->employeesTable->setItem(row, 2, itCin);

        // 3: Badge Poste (mêmes badges que le statut d'une commande)
        ui->employeesTable->setCellWidget(row, 3, badgePosteEmploye(poste));

        // 4: Badge Catégorie
        const QString affCat = categorie.isEmpty() ? QString("Plein temps") : categorie;
        ui->employeesTable->setCellWidget(row, 4, badgeCategorieEmploye(affCat));

        // 5: Téléphone
        auto *itTel = new QTableWidgetItem(tel);
        ui->employeesTable->setItem(row, 5, itTel);

        // 6: Email
        auto *itEmail = new QTableWidgetItem(email);
        ui->employeesTable->setItem(row, 6, itEmail);

        // 7: Adresse
        auto *itAdresse = new QTableWidgetItem(adresse.isEmpty() ? "—" : adresse);
        itAdresse->setToolTip(adresse.isEmpty() ? "—" : adresse);
        ui->employeesTable->setItem(row, 7, itAdresse);

        // 8: Salaire
        const QString strSalaire = QString("%1 DT").arg(QLocale(QLocale::French).toString(double(salaire + prime), 'f', 3));
        auto *itSalaire = new QTableWidgetItem(strSalaire);
        itSalaire->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        {
            QFont f = itSalaire->font();
            f.setBold(true);
            itSalaire->setFont(f);
        }
        ui->employeesTable->setItem(row, 8, itSalaire);

        // 9: Actions : Voir / Modifier / Supprimer (mêmes boutons que le tableau des commandes)
        QHBoxLayout *actionsLayout = nullptr;
        QWidget *actions = Gabarit::celluleActions(&actionsLayout);
        struct Act { const char *icone; const char *tip; int quoi; };
        const Act acts[] = { {":/icons/c_eye.png", "Afficher la fiche complète", 0},
                             {":/icons/c_edit.png", "Modifier cet employé", 1},
                             {":/icons/c_trash.png", "Supprimer cet employé", 2} };
        for (const Act &a : acts) {
            auto *b = Gabarit::boutonAction(QString::fromUtf8(a.icone), QString::fromUtf8(a.tip));
            actionsLayout->addWidget(b);
            connect(b, &QToolButton::clicked, this, [this, id, quoi = a.quoi]() {
                if (quoi == 0) afficherEmploye(id);
                else if (quoi == 1) modifierEmploye(id);
                else supprimerEmploye(id);
            });
        }
        ui->employeesTable->setCellWidget(row, 9, actions);
    }

    mettreAJourChips(countTotal, countCadres, countCouture, countVenteLog, countAutres);

    ui->statValue->setText(QString::number(countTotal));

    if (m_valCadres && m_subCadres) {
        m_valCadres->setText(QString::number(countCadres));
        const int pct = countTotal > 0 ? qRound(100.0 * countCadres / countTotal) : 0;
        m_subCadres->setText(QString("%1 % du total").arg(pct));
    }

    if (m_valTech && m_subTech) {
        m_valTech->setText(QString::number(countCouture));
        const int pct = countTotal > 0 ? qRound(100.0 * countCouture / countTotal) : 0;
        m_subTech->setText(QString("%1 % du total").arg(pct));
    }

    if (m_valTerrain && m_subTerrain) {
        m_valTerrain->setText(QString::number(countVenteLog));
        const int pct = countTotal > 0 ? qRound(100.0 * countVenteLog / countTotal) : 0;
        m_subTerrain->setText(QString("%1 % du total").arg(pct));
    }

    // Répartition : anneau + légende (même présentation que « Répartition des commandes »)
    if (m_donut && m_repartLegend) {
        const QList<SliceData> parts = {
            {"Cadres", double(countCadres), QColor("#13878A")},
            {"Couture", double(countCouture), QColor("#E2712B")},
            {"Vente", double(countVenteLog), QColor("#5AA29B")},
            {"Autres", double(countAutres), QColor("#B4432F")}
        };
        m_donut->setData(parts, QString("%1\nemp.").arg(countTotal));
        QStringList lignes;
        for (const SliceData &part : parts) {
            const int pct = countTotal > 0 ? qRound(100.0 * part.value / countTotal) : 0;
            lignes << QString("<span style=\"color:%1;font-size:13px;\">●</span>&nbsp;<b>%2</b>"
                              "&nbsp;&nbsp;<span style=\"color:#5AA29B;\">%3% · %4</span>")
                          .arg(part.color.name(), part.label).arg(pct).arg(int(part.value));
        }
        m_repartLegend->setText(lignes.join("<br/>"));
    }

    // Employés récents : les 5 dernières embauches
    if (m_cardRecents) {
        std::sort(recents.begin(), recents.end(), [](const EmployeRecent &a, const EmployeRecent &b) {
            if (a.dateEmbauche != b.dateEmbauche) return a.dateEmbauche > b.dateEmbauche;
            return a.id > b.id;
        });
        for (int i = 0; i < 5; ++i) {
            if (!m_lblRecents[i]) continue;
            if (i < recents.size()) {
                const EmployeRecent &r = recents.at(i);
                m_recentIds[i] = r.id;
                m_lblRecents[i]->setText(QString("<b style=\"color:#13878A;\">EMP-%1</b>&nbsp;&nbsp;%2"
                                                 "&nbsp;&nbsp;<span style=\"color:#5AA29B;\">%3</span>")
                                             .arg(r.id, 3, 10, QChar('0'))
                                             .arg(r.nom.toHtmlEscaped())
                                             .arg(r.dateEmbauche.isValid() ? r.dateEmbauche.toString("dd/MM") : QString()));
                m_lblRecents[i]->setVisible(true);
            } else if (i == 0) {
                m_recentIds[i] = -1;
                m_lblRecents[i]->setText("Aucun employé enregistré");
                m_lblRecents[i]->setVisible(true);
            } else {
                m_recentIds[i] = -1;
                m_lblRecents[i]->setVisible(false);
            }
            m_lblRecents[i]->setCursor(m_recentIds[i] >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        }
    }

    if (countTotal == 0) {
        ui->emptyLabel->setText("Aucun employé trouvé.");
    } else {
        ui->emptyLabel->setText(QString("Affichage de %1 sur %2 employé(s)").arg(countTotal).arg(countTotal));
    }

    const QString posteActuel = ui->filterPoste->currentText();
    ui->filterPoste->blockSignals(true);
    ui->filterPoste->clear();
    ui->filterPoste->addItem("Tous les postes");
    for (const QString &p : postesSet) {
        ui->filterPoste->addItem(p);
    }
    const int pIdx = ui->filterPoste->findText(posteActuel);
    ui->filterPoste->setCurrentIndex(pIdx >= 0 ? pIdx : 0);
    ui->filterPoste->blockSignals(false);

    filtrer();
    emit employesModifies();
}

void EmployeInterface::filtrer()
{
    if (!ui || !ui->employeesTable) return;

    const QString recherche = ui->filterSearch->text().trimmed();
    const QString filtrePoste = ui->filterPoste->currentText();
    const QString filtreCat = m_filterCategorie ? m_filterCategorie->currentText() : "Toutes les catégories";

    int visibles = 0;
    const int total = ui->employeesTable->rowCount();

    for (int r = 0; r < total; ++r) {
        auto *itId = ui->employeesTable->item(r, 0);
        auto *itNom = ui->employeesTable->item(r, 1);
        auto *itCin = ui->employeesTable->item(r, 2);
        auto *itTel = ui->employeesTable->item(r, 5);
        auto *itEmail = ui->employeesTable->item(r, 6);
        auto *itAdresse = ui->employeesTable->item(r, 7);

        const QString idStr = itId ? itId->text() : "";
        const QString nomStr = itNom ? itNom->text() : "";
        const QString cinStr = itCin ? itCin->text() : "";
        const QString telStr = itTel ? itTel->text() : "";
        const QString emailStr = itEmail ? itEmail->text() : "";
        const QString adresseStr = itAdresse ? itAdresse->text() : "";

        QString posteStr;
        QWidget *cwPoste = ui->employeesTable->cellWidget(r, 3);
        if (cwPoste) {
            QLabel *lbl = cwPoste->findChild<QLabel*>();
            if (lbl) posteStr = Langue::texteOriginal(lbl).remove("●").trimmed();
        }

        QString catStr;
        QWidget *cwCat = ui->employeesTable->cellWidget(r, 4);
        if (cwCat) {
            QLabel *lbl = cwCat->findChild<QLabel*>();
            if (lbl) catStr = Langue::texteOriginal(lbl).remove("●").trimmed();
        }

        const bool matchSearch = recherche.isEmpty() ||
                                 idStr.contains(recherche, Qt::CaseInsensitive) ||
                                 cinStr.contains(recherche, Qt::CaseInsensitive) ||
                                 nomStr.contains(recherche, Qt::CaseInsensitive) ||
                                 emailStr.contains(recherche, Qt::CaseInsensitive) ||
                                 telStr.contains(recherche, Qt::CaseInsensitive) ||
                                 adresseStr.contains(recherche, Qt::CaseInsensitive) ||
                                 posteStr.contains(recherche, Qt::CaseInsensitive) ||
                                 catStr.contains(recherche, Qt::CaseInsensitive);

        const bool matchPoste = (filtrePoste == "Tous les postes" || filtrePoste.isEmpty() ||
                                 posteStr.compare(filtrePoste, Qt::CaseInsensitive) == 0);

        const bool matchCat = (filtreCat == "Toutes les catégories" || filtreCat.isEmpty() ||
                               catStr.compare(filtreCat, Qt::CaseInsensitive) == 0);

        bool matchChip = true;
        if (m_chipActif == "Cadres") {
            matchChip = posteStr.contains("admin", Qt::CaseInsensitive) || posteStr.contains("cadre", Qt::CaseInsensitive) || catStr.contains("cadre", Qt::CaseInsensitive);
        } else if (m_chipActif == "Couture") {
            matchChip = posteStr.contains("coutur", Qt::CaseInsensitive);
        } else if (m_chipActif == "Vente") {
            matchChip = posteStr.contains("vendeur", Qt::CaseInsensitive) || posteStr.contains("livreur", Qt::CaseInsensitive) || posteStr.contains("magasin", Qt::CaseInsensitive);
        } else if (m_chipActif == "Autres") {
            matchChip = !posteStr.contains("admin", Qt::CaseInsensitive) && !posteStr.contains("cadre", Qt::CaseInsensitive) && !posteStr.contains("coutur", Qt::CaseInsensitive) && !posteStr.contains("vendeur", Qt::CaseInsensitive) && !posteStr.contains("livreur", Qt::CaseInsensitive);
        }

        const bool visible = matchSearch && matchPoste && matchCat && matchChip;
        ui->employeesTable->setRowHidden(r, !visible);
        if (visible) visibles++;
    }

    if (total == 0) {
        ui->emptyLabel->setText("Aucun employé enregistré.");
    } else {
        ui->emptyLabel->setText(QString("Affichage de %1 sur %2 employé(s)").arg(visibles).arg(total));
    }
}

// -----------------------------------------------------------------------------
// Boîtes de dialogue sombres harmonisées (Fond noir, texte blanc, coins arrondis)
// -----------------------------------------------------------------------------
void EmployeInterface::afficherSucces(QWidget *parent, const QString &titre, const QString &message)
{
    CustomDarkDialog dlg(parent, CustomDarkDialog::Success, titre, message);
    dlg.exec();
}

void EmployeInterface::afficherErreur(QWidget *parent, const QString &titre, const QString &message, const QString &detailsSql)
{
    CustomDarkDialog dlg(parent, CustomDarkDialog::Error, titre, message, detailsSql);
    dlg.exec();
}

void EmployeInterface::afficherAvertissement(QWidget *parent, const QString &titre, const QString &message)
{
    CustomDarkDialog dlg(parent, CustomDarkDialog::Warning, titre, message);
    dlg.exec();
}

bool EmployeInterface::confirmerSuppression(QWidget *parent, const QString &titre, const QString &question)
{
    CustomDarkDialog dlg(parent, CustomDarkDialog::ConfirmDelete, titre, question);
    return (dlg.exec() == QDialog::Accepted);
}

void EmployeInterface::afficherInformation(QWidget *parent, const QString &titre, const QString &message)
{
    CustomDarkDialog dlg(parent, CustomDarkDialog::Information, titre, message);
    dlg.exec();
}

// -----------------------------------------------------------------------------
// Formulaires Ajouter et Modifier en PLEIN ÉCRAN (Page complète)
// -----------------------------------------------------------------------------
QWidget *EmployeInterface::creerPageFormulaire(QWidget *parent)
{
    // Même design que le formulaire « Nouvelle commande » : bandeau dégradé, cartes blanches, pied avec boutons
    auto *racine = new QFrame(parent);
    racine->setObjectName("formEmploye");
    racine->setMinimumSize(1090, 762);
    m_pageFormWidget = racine;

    racine->setStyleSheet(QStringLiteral(R"CSS(
        QFrame#formEmploye{background:#FAF6EF;font-family:'DS Manrope';color:#16363A;font-size:13px;}
        QFrame#formEmploye QLabel{background:transparent;}
        QFrame#enteteFormEmp{background:#0F6F74;border:none;}
        QLabel#labelTitreFormEmp{color:white;font-family:'DS Playfair'; font-size:26px;font-weight:bold;}
        QLabel#labelSousTitreFormEmp{color:rgba(255,255,255,0.85);font-size:13px;}
        QLabel#labelNumeroEmp{background:rgba(255,255,255,0.18);border:1px solid rgba(255,255,255,0.5);border-radius:16px;color:white;font-size:13px;font-weight:bold;}
        QFrame[class="carteFormEmp"]{background:white;border:1px solid #EAE2D5;border-radius:16px;}
        QLabel[class="sectionFormEmp"]{color:#13878A;font-size:15px;font-weight:bold;}
        QLabel[class="champFormEmp"]{color:#4B6461;font-size:12px;font-weight:600;}
        QLabel[class="aideFormEmp"]{color:#5AA29B;font-size:11px;}
        QFrame#formEmploye QComboBox,QFrame#formEmploye QDateEdit,QFrame#formEmploye QSpinBox,QFrame#formEmploye QDoubleSpinBox,QFrame#formEmploye QLineEdit{background:#FAF6EF;border:1px solid #EAE2D5;border-radius:10px;padding:6px 10px;color:#16363A;selection-background-color:#13878A;}
        QFrame#formEmploye QComboBox:focus,QFrame#formEmploye QDateEdit:focus,QFrame#formEmploye QSpinBox:focus,QFrame#formEmploye QDoubleSpinBox:focus,QFrame#formEmploye QLineEdit:focus{border:1.5px solid #13878A;background:white;}
        QFrame#formEmploye QComboBox::drop-down,QFrame#formEmploye QDateEdit::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:30px;border:none;background:transparent;}
        QFrame#formEmploye QComboBox::down-arrow,QFrame#formEmploye QDateEdit::down-arrow{image:url(:/images/ic_chev_down.png);width:14px;height:14px;margin-right:10px;}
        QFrame#formEmploye QComboBox QAbstractItemView{background:white;border:1px solid #EAE2D5;outline:0;selection-background-color:#F3EDE3;selection-color:#13878A;}
        QFrame#formEmploye QSpinBox::up-button,QFrame#formEmploye QDoubleSpinBox::up-button{subcontrol-origin:border;subcontrol-position:top right;width:24px;border:none;background:transparent;}
        QFrame#formEmploye QSpinBox::down-button,QFrame#formEmploye QDoubleSpinBox::down-button{subcontrol-origin:border;subcontrol-position:bottom right;width:24px;border:none;background:transparent;}
        QFrame#formEmploye QSpinBox::up-arrow,QFrame#formEmploye QDoubleSpinBox::up-arrow{image:url(:/images/ic_chev_up.png);width:10px;height:10px;}
        QFrame#formEmploye QSpinBox::down-arrow,QFrame#formEmploye QDoubleSpinBox::down-arrow{image:url(:/images/ic_chev_down.png);width:10px;height:10px;}
        QFrame#piedFormEmp{background:white;border:none;border-top:1px solid #EAE2D5;}
        QLabel#labelTotalCaptionEmp{color:#5AA29B;font-size:11px;font-weight:bold;}
        QLabel#labelTotalEmp{color:#13878A;font-family:'DS Playfair'; font-size:28px;font-weight:bold;}
        QPushButton#btnAnnulerEmp{background:white;color:#4B6461;border:1px solid #EAE2D5;border-radius:12px;font-weight:bold;font-size:14px;}
        QPushButton#btnAnnulerEmp:hover{background:#F3EDE3;border:1px solid #DCD2C1;}
        QPushButton#btnEnregistrerEmp{background:#13878A;color:white;border:none;border-radius:12px;font-weight:bold;font-size:14px;}
        QPushButton#btnEnregistrerEmp:hover{background:#0F6F74;}
    )CSS"));

    auto *layRacine = new QVBoxLayout(racine);
    layRacine->setContentsMargins(0, 0, 0, 0);
    layRacine->setSpacing(0);

    // ---- Bandeau : titre, sous-titre et numéro de l'employé ----
    auto *entete = new QFrame(racine);
    entete->setObjectName("enteteFormEmp");
    entete->setFixedHeight(88);
    auto *layEntete = new QHBoxLayout(entete);
    layEntete->setContentsMargins(30, 12, 30, 16);
    layEntete->setSpacing(16);

    auto *layTitres = new QVBoxLayout();
    layTitres->setContentsMargins(0, 0, 0, 0);
    layTitres->setSpacing(0);
    m_lblFormTitre = new QLabel("Nouvel employé", entete);
    m_lblFormTitre->setObjectName("labelTitreFormEmp");
    m_lblFormTitre->setFixedHeight(38);
    m_lblFormSousTitre = new QLabel("Renseignez les coordonnées, le poste, la photo et l'accès à l'application.", entete);
    m_lblFormSousTitre->setObjectName("labelSousTitreFormEmp");
    m_lblFormSousTitre->setFixedHeight(22);
    layTitres->addWidget(m_lblFormTitre);
    layTitres->addWidget(m_lblFormSousTitre);
    layEntete->addLayout(layTitres, 1);

    m_lblFormMatricule = new QLabel("EMP-001", entete);
    m_lblFormMatricule->setObjectName("labelNumeroEmp");
    m_lblFormMatricule->setAlignment(Qt::AlignCenter);
    m_lblFormMatricule->setFixedSize(140, 34);
    layEntete->addWidget(m_lblFormMatricule, 0, Qt::AlignVCenter);
    layRacine->addWidget(entete);

    // ---- Champs ----
    m_formNom = new QLineEdit(racine);
    m_formNom->setPlaceholderText("Nom de famille");
    m_formPrenom = new QLineEdit(racine);
    m_formPrenom->setPlaceholderText("Prénom");
    m_formCin = new QLineEdit(racine);
    m_formCin->setMaxLength(8);
    m_formCin->setPlaceholderText("8 chiffres (ex: 09876543)");
    m_formCin->setValidator(new QRegularExpressionValidator(QRegularExpression("^[0-9]{8}$"), m_formCin));
    m_formTel = new QLineEdit(racine);
    m_formTel->setMaxLength(8);
    m_formTel->setPlaceholderText("8 chiffres (ex: 22123456)");
    m_formTel->setValidator(new QRegularExpressionValidator(QRegularExpression("^[0-9]{8}$"), m_formTel));
    m_formEmail = new QLineEdit(racine);
    m_formEmail->setPlaceholderText("Ex: nom@gmail.com");
    m_formAdresse = new QLineEdit(racine);
    m_formAdresse->setPlaceholderText("Adresse complète (ex: Tunis)");

    m_formPoste = new QComboBox(racine);
    m_formPoste->addItems(Employe::postesDisponibles());
    m_formCategorie = new QComboBox(racine);
    m_formCategorie->addItems(Employe::categoriesDisponibles());
    m_formDateEmb = new QDateEdit(QDate::currentDate(), racine);
    m_formDateEmb->setDisplayFormat("dd/MM/yyyy");
    m_formDateEmb->setCalendarPopup(true);

    m_formSalaire = new QDoubleSpinBox(racine);
    m_formSalaire->setRange(100.0, 99999.0);
    m_formSalaire->setDecimals(3);
    m_formSalaire->setValue(Employe::salaireSelonPoste(m_formPoste->currentText()));
    m_formSalaire->setSuffix(" DT");
    m_formPrime = new QDoubleSpinBox(racine);
    m_formPrime->setRange(0.0, 99999.0);
    m_formPrime->setDecimals(3);
    m_formPrime->setValue(0.0);
    m_formPrime->setSuffix(" DT");

    m_formLogin = new QLineEdit(racine);
    m_formLogin->setPlaceholderText("Identifiant de connexion");
    m_formMdp = new QLineEdit(racine);
    m_formMdp->setEchoMode(QLineEdit::Password);
    m_formMdp->setPlaceholderText("Mot de passe (min 6 caractères)");

    // ---- Cartes : 112 px de haut, 4 champs par ligne (comme « Informations générales » / « Livraison ») ----
    auto *corps = new QVBoxLayout();
    corps->setContentsMargins(24, 10, 24, 0);
    corps->setSpacing(8);

    auto creerCarte = [racine, corps](const QString &titre, const QList<QPair<QString, QWidget *>> &champs) {
        auto *carte = new QFrame(racine);
        carte->setProperty("class", "carteFormEmp");
        carte->setFixedHeight(112);
        auto *lay = new QVBoxLayout(carte);
        lay->setContentsMargins(22, 12, 22, 10);
        lay->setSpacing(0);

        auto *section = new QLabel(titre, carte);
        section->setProperty("class", "sectionFormEmp");
        section->setFixedHeight(24);
        lay->addWidget(section);
        lay->addSpacing(6);

        auto *grille = new QGridLayout();
        grille->setContentsMargins(0, 0, 0, 0);
        grille->setHorizontalSpacing(16);
        grille->setVerticalSpacing(4);
        for (int c = 0; c < 4; ++c)
            grille->setColumnStretch(c, 1);
        for (int i = 0; i < champs.size(); ++i) {
            auto *label = new QLabel(champs[i].first, carte);
            label->setProperty("class", "champFormEmp");
            label->setFixedHeight(18);
            champs[i].second->setFixedHeight(38);
            grille->addWidget(label, 0, i);
            grille->addWidget(champs[i].second, 1, i);
        }
        lay->addLayout(grille);
        corps->addWidget(carte);
        return grille;
    };

    creerCarte("Informations générales", {
        {"Nom de famille", m_formNom},
        {"Prénom", m_formPrenom},
        {"CIN / Badge (8 chiffres)", m_formCin},
        {"Téléphone", m_formTel}});
    creerCarte("Contact et poste", {
        {"Email", m_formEmail},
        {"Adresse de résidence", m_formAdresse},
        {"Poste / Fonction", m_formPoste},
        {"Catégorie contractuelle", m_formCategorie}});
    // v49 : photo de l'employé dès l'ajout (petit rond + « Choisir une photo »)
    auto *choixPhoto = new QWidget(racine);
    {
        auto *h = new QHBoxLayout(choixPhoto);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(10);
        m_formPhotoApercu = new QLabel(choixPhoto);
        m_formPhotoApercu->setFixedSize(38, 38);
        m_formPhotoApercu->setStyleSheet("background:transparent;border:none;");
        auto *btn = new QPushButton("Choisir une photo...", choixPhoto);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFixedHeight(38);
        btn->setStyleSheet("QPushButton{background:#FFFDF8;color:#13878A;border:1px dashed #13878A;border-radius:10px;"
                           "font-family:'DS Manrope';font-size:13px;font-weight:bold;padding:0 14px;}"
                           "QPushButton:hover{background:#F3EDE3;}");
        h->addWidget(m_formPhotoApercu);
        h->addWidget(btn, 1);
        connect(btn, &QPushButton::clicked, this, [this, btn] {
            const QString src = QFileDialog::getOpenFileName(btn->window(), "Choisir la photo de l'employé", QDir::homePath(),
                                                             "Images (*.png *.jpg *.jpeg *.bmp *.webp)");
            if (src.isEmpty()) return;
            const QPixmap px(src);
            if (px.isNull()) { afficherErreur(m_parent, "Photo", "Ce fichier n'est pas une image valide."); return; }
            m_formPhoto = src;
            // aperçu rond
            QPixmap rond(76, 76);
            rond.fill(Qt::transparent);
            QPainter p(&rond);
            p.setRenderHint(QPainter::Antialiasing);
            QPainterPath c;
            c.addEllipse(QRectF(2, 2, 72, 72));
            p.setClipPath(c);
            p.drawPixmap(QRect(2, 2, 72, 72), px.scaled(72, 72, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
            p.setClipping(false);
            p.setPen(QPen(QColor("#1DA19F"), 3));
            p.drawEllipse(QRectF(2, 2, 72, 72));
            p.end();
            rond.setDevicePixelRatio(2);
            m_formPhotoApercu->setPixmap(rond);
        });
    }
    creerCarte("Rémunération", {
        {"Date d'embauche", m_formDateEmb},
        {"Salaire de base", m_formSalaire},
        {"Prime actuelle", m_formPrime},
        {"Photo de l'employé", choixPhoto}});
    QGridLayout *grilleAcces = creerCarte("Accès à l'application", {
        {"Login", m_formLogin},
        {"Mot de passe", m_formMdp}});

    // v49 : retour en direct sur le mot de passe (reel « Input feedback ») : 4 barres de force,
    // « Force : bonne » et la liste des règles qui se cochent pendant la frappe (pas après l'envoi)
    {
        auto *retour = new QWidget(racine);
        m_formMdpRetour = retour;
        auto *v = new QVBoxLayout(retour);
        v->setContentsMargins(0, 0, 0, 0);
        v->setSpacing(5);
        auto *barres = new QHBoxLayout;
        barres->setSpacing(6);
        QList<QFrame *> segs;
        for (int i = 0; i < 4; ++i) {
            auto *b = new QFrame(retour);
            b->setFixedHeight(6);
            b->setStyleSheet("background:#EAE2D5;border-radius:3px;");
            barres->addWidget(b);
            segs << b;
        }
        auto *force = new QLabel("Force : -", retour);
        force->setStyleSheet("color:#4B6461;font-family:'DS Manrope';font-size:12px;background:transparent;");
        auto *regles = new QHBoxLayout;
        regles->setSpacing(14);
        const QStringList noms = {"8 caractères ou plus", "Un chiffre", "Un symbole ou une majuscule"};
        QList<QLabel *> lignes;
        for (const QString &n : noms) {
            auto *l = new QLabel(retour);
            l->setProperty("texte", n);
            regles->addWidget(l);
            lignes << l;
        }
        regles->addStretch();
        v->addLayout(barres);
        auto *bas = new QHBoxLayout;
        bas->addWidget(force);
        bas->addSpacing(10);
        bas->addLayout(regles, 1);
        v->addLayout(bas);
        grilleAcces->addWidget(retour, 1, 2, 1, 2, Qt::AlignVCenter);
        auto maj = [segs, force, lignes](const QString &m) {
            const bool r[3] = {m.size() >= 8, m.contains(QRegularExpression("[0-9]")),
                               m.contains(QRegularExpression("[^A-Za-z0-9]")) || m.contains(QRegularExpression("[A-Z]"))};
            int score = int(r[0]) + int(r[1]) + int(r[2]);
            if (m.size() >= 12 && score == 3) score = 4;
            if (m.isEmpty()) score = 0;
            else if (score == 0) score = 1;
            static const char *couleurs[] = {"#EAE2D5", "#B4432F", "#E2712B", "#1DA19F", "#13878A"};
            static const char *mots[] = {"-", "faible", "moyenne", "bonne", "très bonne"};
            for (int i = 0; i < 4; ++i)
                segs[i]->setStyleSheet(QString("background:%1;border-radius:3px;").arg(i < score ? couleurs[score] : "#EAE2D5"));
            force->setText(QString("Force : <b style='color:%1'>%2</b>").arg(score ? couleurs[score] : "#4B6461", mots[score]));
            for (int i = 0; i < 3; ++i) {
                const QString t = lignes[i]->property("texte").toString();
                lignes[i]->setText(r[i] ? QString("<span style='color:#13878A;font-weight:700;'>&#10003; %1</span>").arg(t)
                                        : QString("<span style='color:#9AA9A7;'>&#9675; %1</span>").arg(t));
                lignes[i]->setStyleSheet("font-family:'DS Manrope';font-size:12px;background:transparent;");
            }
        };
        maj(QString());
        connect(m_formMdp, &QLineEdit::textChanged, retour, maj);
    }

    corps->addStretch(1);
    layRacine->addLayout(corps, 1);

    // Ajustement dynamique du salaire selon le poste sélectionné
    connect(m_formPoste, &QComboBox::currentTextChanged, this, [this](const QString &nouveauPoste) {
        if (m_formIdEnCours <= 0) {
            const double sal = Employe::salaireSelonPoste(nouveauPoste);
            m_formSalaire->setValue(sal);
            if (m_formSalaireAffiche) {
                m_formSalaireAffiche->setText(QString("%1 DT").arg(QLocale(QLocale::French).toString(double(sal), 'f', 3)));
            }
        }
    });
    connect(m_formSalaire, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double v) {
        if (m_formSalaireAffiche)
            m_formSalaireAffiche->setText(QString("%1 DT").arg(QLocale(QLocale::French).toString(double(v), 'f', 3)));
    });

    // Suggestion automatique du login
    auto updateLogin = [this]() {
        if (m_formIdEnCours <= 0 && m_formLogin && !m_formLogin->property("userModified").toBool()) {
            QString p = m_formPrenom->text().trimmed().toLower();
            QString n = m_formNom->text().trimmed().toLower();
            p.remove(' ');
            n.remove(' ');
            if (!p.isEmpty() && !n.isEmpty()) {
                m_formLogin->setText(p + "." + n);
            }
        }
    };
    connect(m_formNom, &QLineEdit::textChanged, this, updateLogin);
    connect(m_formPrenom, &QLineEdit::textChanged, this, updateLogin);
    connect(m_formLogin, &QLineEdit::textEdited, this, [this]() {
        if (m_formLogin) m_formLogin->setProperty("userModified", true);
    });

    // ---- Pied : salaire à gauche (comme le total), Annuler / Enregistrer à droite ----
    auto *pied = new QFrame(racine);
    pied->setObjectName("piedFormEmp");
    pied->setFixedHeight(86);
    auto *layPied = new QHBoxLayout(pied);
    layPied->setContentsMargins(28, 0, 24, 0);
    layPied->setSpacing(12);

    auto *layTotal = new QVBoxLayout();
    layTotal->setContentsMargins(0, 14, 0, 14);
    layTotal->setSpacing(2);
    auto *legende = new QLabel("SALAIRE FIXE DU POSTE", pied);
    legende->setObjectName("labelTotalCaptionEmp");
    m_formSalaireAffiche = new QLabel(QString("%1 DT").arg(QLocale(QLocale::French).toString(double(m_formSalaire->value()), 'f', 3)), pied);
    m_formSalaireAffiche->setObjectName("labelTotalEmp");
    layTotal->addWidget(legende);
    layTotal->addWidget(m_formSalaireAffiche);
    layPied->addLayout(layTotal);
    layPied->addStretch(1);

    auto *btnAnnuler = new QPushButton("Annuler", pied);
    btnAnnuler->setObjectName("btnAnnulerEmp");
    btnAnnuler->setCursor(Qt::PointingHandCursor);
    btnAnnuler->setFixedSize(130, 46);
    connect(btnAnnuler, &QPushButton::clicked, this, [this]() {
        emit formulaireFerme();
    });
    layPied->addWidget(btnAnnuler);

    m_btnFormEnregistrer = new QPushButton("Enregistrer l'employé", pied);
    m_btnFormEnregistrer->setObjectName("btnEnregistrerEmp");
    m_btnFormEnregistrer->setCursor(Qt::PointingHandCursor);
    m_btnFormEnregistrer->setFixedSize(224, 46);
    connect(m_btnFormEnregistrer, &QPushButton::clicked, this, &EmployeInterface::enregistrerFormulaire);
    layPied->addWidget(m_btnFormEnregistrer);

    layRacine->addWidget(pied);

    return m_pageFormWidget;
}

void EmployeInterface::preparerFormulaireAjout()
{
    m_formIdEnCours = -1;
    const int prochainId = Employe::genererProchainID();
    const QString idFormat = QString("EMP-%1").arg(prochainId, 3, 10, QChar('0'));

    if (m_lblFormTitre) m_lblFormTitre->setText("Ajouter un employé");
    if (m_lblFormSousTitre) m_lblFormSousTitre->setText("Renseignez les coordonnées, le poste, la photo et l'accès à l'application.");
    if (m_lblFormMatricule) m_lblFormMatricule->setText(idFormat);
    if (m_btnFormEnregistrer) m_btnFormEnregistrer->setText("Enregistrer l'employé");

    if (m_formNom) m_formNom->clear();
    if (m_formPrenom) m_formPrenom->clear();
    if (m_formCin) m_formCin->clear();
    if (m_formTel) m_formTel->clear();
    if (m_formEmail) m_formEmail->clear();
    if (m_formAdresse) m_formAdresse->clear();
    if (m_formPoste) m_formPoste->setCurrentIndex(0);
    if (m_formCategorie) m_formCategorie->setCurrentIndex(0);
    if (m_formDateEmb) m_formDateEmb->setDate(QDate::currentDate());
    if (m_formSalaire) m_formSalaire->setValue(Employe::salaireSelonPoste(m_formPoste ? m_formPoste->currentText() : "Couturier"));
    if (m_formPrime) m_formPrime->setValue(0.0);
    if (m_formLogin) {
        m_formLogin->clear();
        m_formLogin->setProperty("userModified", false);
    }
    if (m_formMdp) {
        m_formMdp->clear();
        m_formMdp->setPlaceholderText(Langue::tr("Mot de passe (min 6 caractères)"));
    }
    m_formPhoto.clear();
    if (m_formPhotoApercu) m_formPhotoApercu->setPixmap(photoRonde(-1, 38, QColor("#C4ECE2"), 2.0));
    if (m_formSalaireAffiche && m_formSalaire) {
        m_formSalaireAffiche->setText(QString("%1 DT").arg(QLocale(QLocale::French).toString(double(m_formSalaire->value()), 'f', 3)));
    }
}

void EmployeInterface::preparerFormulaireModification(int id)
{
    m_formIdEnCours = id;
    Employe emp;
    if (!emp.chargerParId(id)) {
        afficherErreur(m_parent, "Introuvable", QString("Impossible de charger l'employé #%1.").arg(id));
        return;
    }

    const QString idFormat = QString("EMP-%1").arg(id, 3, 10, QChar('0'));

    if (m_lblFormTitre) m_lblFormTitre->setText(QString("Modifier l'employé : %1 %2").arg(emp.getPrenom(), emp.getNom()));
    if (m_lblFormSousTitre) m_lblFormSousTitre->setText("Modifiez les coordonnées, le poste, la photo ou la rémunération.");
    if (m_lblFormMatricule) m_lblFormMatricule->setText(idFormat);
    if (m_btnFormEnregistrer) m_btnFormEnregistrer->setText("Mettre à jour l'employé");
    m_formPhoto.clear();
    if (m_formPhotoApercu) m_formPhotoApercu->setPixmap(photoRonde(id, 38, QColor("#1DA19F"), 2.0));

    if (m_formNom) m_formNom->setText(emp.getNom());
    if (m_formPrenom) m_formPrenom->setText(emp.getPrenom());
    if (m_formCin) m_formCin->setText(emp.getCin());
    if (m_formTel) m_formTel->setText(emp.getTelephone());
    if (m_formEmail) m_formEmail->setText(emp.getEmail());
    if (m_formAdresse) m_formAdresse->setText(emp.getAdresse());

    if (m_formPoste) {
        int idx = m_formPoste->findText(emp.getPoste());
        if (idx >= 0) m_formPoste->setCurrentIndex(idx);
    }
    if (m_formCategorie) {
        int idx = m_formCategorie->findText(emp.getCategorie());
        if (idx >= 0) m_formCategorie->setCurrentIndex(idx);
    }
    if (m_formDateEmb) m_formDateEmb->setDate(emp.getDateEmbauche());
    if (m_formSalaire) m_formSalaire->setValue(emp.getSalaire() > 0 ? emp.getSalaire() : Employe::salaireSelonPoste(emp.getPoste()));
    if (m_formPrime) m_formPrime->setValue(emp.getPrime());
    if (m_formLogin) {
        m_formLogin->setText(emp.getLogin());
        m_formLogin->setProperty("userModified", true);
    }
    if (m_formMdp) {   // le mot de passe enregistré ne se relit pas : on peut seulement le remplacer
        m_formMdp->clear();
        m_formMdp->setPlaceholderText(Langue::tr("Laisser vide pour ne pas le changer"));
    }

    if (m_formSalaireAffiche && m_formSalaire) {
        m_formSalaireAffiche->setText(QString("%1 DT").arg(QLocale(QLocale::French).toString(double(m_formSalaire->value()), 'f', 3)));
    }
}

void EmployeInterface::enregistrerFormulaire()
{
    const QString nom = m_formNom ? m_formNom->text().trimmed() : "";
    const QString prenom = m_formPrenom ? m_formPrenom->text().trimmed() : "";
    const QString cin = m_formCin ? m_formCin->text().trimmed() : "";
    const QString tel = m_formTel ? m_formTel->text().trimmed() : "";
    const QString email = m_formEmail ? m_formEmail->text().trimmed() : "";
    const QString adresse = m_formAdresse ? m_formAdresse->text().trimmed() : "";
    const QString login = m_formLogin ? m_formLogin->text().trimmed() : "";
    const QString mdp = m_formMdp ? m_formMdp->text() : "";
    const QString poste = m_formPoste ? m_formPoste->currentText() : "Couturier";
    const QString cat = m_formCategorie ? m_formCategorie->currentText() : "Plein temps";
    const double salaire = m_formSalaire ? m_formSalaire->value() : 1000.0;
    const double prime = m_formPrime ? m_formPrime->value() : 0.0;
    const QDate dateEmb = m_formDateEmb ? m_formDateEmb->date() : QDate::currentDate();

    if (nom.isEmpty() || prenom.isEmpty()) {
        afficherErreur(m_parent, "Champ obligatoire", "Veuillez renseigner le nom et le prénom de l'employé.");
        return;
    }
    if (cin.size() != 8) {
        afficherErreur(m_parent, "CIN invalide", "Le numéro de CIN / Badge doit comporter exactement 8 chiffres.");
        return;
    }
    if (tel.size() != 8) {
        afficherErreur(m_parent, "Téléphone invalide", "Le numéro de téléphone doit comporter exactement 8 chiffres.");
        return;
    }
    if (!email.isEmpty()) {
        static const QRegularExpression regexEmail("^[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\\.[A-Za-z]{2,}$");
        if (!regexEmail.match(email).hasMatch()) {
            afficherErreur(m_parent, "Email invalide", "Veuillez saisir une adresse email valide (ex: nom@gmail.com).");
            return;
        }
    }
    if (login.isEmpty()) {
        afficherErreur(m_parent, "Login manquant", "L'identifiant de connexion est obligatoire.");
        return;
    }
    if (mdp.size() < 6 && !(m_formIdEnCours > 0 && mdp.isEmpty())) {
        afficherErreur(m_parent, "Mot de passe court", "Le mot de passe doit comporter au moins 6 caractères.");
        return;
    }

    if (m_formIdEnCours <= 0) {
        // AJOUT
        if (Employe::cinExiste(cin)) {
            afficherAvertissement(m_parent, "CIN existant", "Un employé avec ce numéro de CIN existe déjà.");
            return;
        }
        if (!email.isEmpty() && Employe::emailExiste(email)) {
            afficherAvertissement(m_parent, "Email existant", "Cette adresse email est déjà utilisée.");
            return;
        }
        if (Employe::loginExiste(login)) {
            afficherAvertissement(m_parent, "Login existant", "Cet identifiant de connexion est déjà utilisé.");
            return;
        }

        const int nouvelId = Employe::genererProchainID();
        Employe emp(nouvelId, cin, nom, prenom, poste, cat, tel, email, adresse, salaire, prime, dateEmb, login, mdp);
        if (emp.ajouter()) {
            if (!m_formPhoto.isEmpty()) copierPhotoEmploye(nouvelId, m_formPhoto);   // v49
            QString suite = "Il n'a pas d'adresse e-mail : donnez-lui vous-même son identifiant et son mot de passe.";
            if (!email.isEmpty()) {
                // le mot de passe n'est lisible que maintenant (Oracle ne garde que son empreinte)
                suite = "Son identifiant et son mot de passe partent par e-mail à " + email + ".";
                QPointer<QWidget> parent(m_parent);
                MailLivraison::envoyerMessage(this, email, "Dar el San3aa : votre compte", mailCompte(prenom, poste, login, mdp),
                                              QString(), QString(), {}, [parent, prenom, nom](bool ok, const QString &erreur) {
                    if (ok || !parent) return;
                    afficherAvertissement(parent, "E-mail non envoyé",
                                          QString("%1 %2 est bien enregistré, mais l'e-mail de son compte n'est pas parti : "
                                                  "donnez-lui vous-même son identifiant et son mot de passe.\n\n%3")
                                              .arg(prenom, nom, erreur.left(200)));
                });
            }
            afficherSucces(m_parent, "Employé enregistré",
                           QString("L'employé %1 %2 a été enregistré avec succès.").arg(prenom, nom) + "\n" + suite);
            actualiserTableau();
            emit formulaireFerme();
        } else {
            afficherErreur(m_parent, "Échec d'enregistrement", "Impossible d'enregistrer l'employé.");
        }
    } else {
        // MODIFICATION
        if (Employe::cinExiste(cin, m_formIdEnCours)) {
            afficherAvertissement(m_parent, "CIN existant", "Ce CIN est déjà utilisé par un autre employé.");
            return;
        }
        if (!email.isEmpty() && Employe::emailExiste(email, m_formIdEnCours)) {
            afficherAvertissement(m_parent, "Email existant", "Cet email est déjà utilisé par un autre employé.");
            return;
        }
        if (Employe::loginExiste(login, m_formIdEnCours)) {
            afficherAvertissement(m_parent, "Login existant", "Cet identifiant est déjà utilisé.");
            return;
        }

        Employe emp(m_formIdEnCours, cin, nom, prenom, poste, cat, tel, email, adresse, salaire, prime, dateEmb, login, mdp);
        if (emp.modifier(m_formIdEnCours)) {
            if (!m_formPhoto.isEmpty()) copierPhotoEmploye(m_formIdEnCours, m_formPhoto);   // v49
            afficherSucces(m_parent, "Fiche modifiée", QString("La fiche de %1 %2 a été modifiée avec succès.").arg(prenom, nom));
            actualiserTableau();
            emit formulaireFerme();
        } else {
            afficherErreur(m_parent, "Échec de modification", "Impossible de mettre à jour l'employé.");
        }
    }
}

// E-mail de bienvenue : identifiant et mot de passe (même style que l'e-mail du code, login.cpp)
QString EmployeInterface::mailCompte(const QString &prenom, const QString &poste, const QString &login, const QString &motDePasse)
{
    auto ligne = [](const QString &nom, const QString &valeur) {
        return "<tr><td style=\"padding:8px 18px 8px 0;color:#4B6461\">" + nom + "</td>"
               "<td style=\"padding:8px 0;font-size:18px;font-weight:bold;color:#13878A;font-family:Consolas,monospace\">"
               + valeur.toHtmlEscaped() + "</td></tr>";
    };
    return "<div style=\"font-family:'Segoe UI',Arial,sans-serif;color:#16363A;max-width:520px\">"
           "<div style=\"background:#13878A;color:white;padding:16px 20px;border-radius:12px 12px 0 0\">"
           "<b style=\"font-size:20px\">Dar el San3aa</b><br>Votre compte est prêt</div>"
           "<div style=\"border:1px solid #EAE2D5;border-top:none;padding:20px;border-radius:0 0 12px 12px;background:#FFFDF8\">"
           "<p>Bonjour <b>" + prenom.toHtmlEscaped() + "</b>,</p>"
           "<p>Bienvenue dans l'équipe. Voici de quoi vous connecter à l'application (poste : <b>" + poste.toHtmlEscaped() + "</b>) :</p>"
           "<div style=\"background:#E4EFEA;border-radius:12px;padding:10px 20px;margin:18px 0\">"
           "<table cellpadding=\"0\" cellspacing=\"0\" style=\"font-size:15px\">"
           + ligne("Identifiant", login) + ligne("Mot de passe", motDePasse) + "</table></div>"
           "<p style=\"color:#4B6461\">Choisissez votre propre mot de passe dès la première connexion : page de connexion, "
           "« Mot de passe oublié », puis le code reçu à cette adresse. Ne transmettez ce message à personne.</p>"
           "<p style=\"border-top:2px solid #E2712B;padding-top:10px;color:#4B6461;font-size:12px\">"
           "Dar el San3aa · atelier de confection</p></div></div>";
}

// -----------------------------------------------------------------------------
// Helpers SMTP & Badges pour le module Emplois du temps
// -----------------------------------------------------------------------------
QString motDePasseMail();   // commande/commande.cpp : mot de passe Gmail lu dans cle_mail.txt
namespace {

struct SmtpConfigEdt {
    QString host = QStringLiteral("smtp.gmail.com");
    int port = 587;
    QString sender = QStringLiteral("darsan3aa@gmail.com");
    QString password = motDePasseMail();   // fichier cle_mail.txt (même compte que les e-mails des commandes)
    QString senderName = QStringLiteral("Dar el San3aa");
};

SmtpConfigEdt chargerConfigSmtpEdt()
{
    SmtpConfigEdt cfg;
    QDir dir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 5; ++i) {
        QFile f(dir.filePath(QStringLiteral("smtp_config.txt")));
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            while (!f.atEnd()) {
                const QString line = QString::fromUtf8(f.readLine()).trimmed();
                if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) continue;
                const int eq = line.indexOf(QLatin1Char('='));
                if (eq <= 0) continue;
                const QString key = line.left(eq).trimmed().toUpper();
                const QString val = line.mid(eq + 1).trimmed();
                if (key == QLatin1String("HOST") && !val.isEmpty()) cfg.host = val;
                else if (key == QLatin1String("PORT") && val.toInt() > 0) cfg.port = val.toInt();
                else if (key == QLatin1String("USER") && !val.isEmpty()) cfg.sender = val;
                else if (key == QLatin1String("PASS") && !val.isEmpty()) cfg.password = val;
                else if (key == QLatin1String("NAME") && !val.isEmpty()) cfg.senderName = val;
            }
            break;
        }
        if (!dir.cdUp()) break;
    }

    const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    if (!env.value(QStringLiteral("DARSAN3A_SMTP_HOST")).trimmed().isEmpty())
        cfg.host = env.value(QStringLiteral("DARSAN3A_SMTP_HOST")).trimmed();
    if (env.value(QStringLiteral("DARSAN3A_SMTP_PORT")).toInt() > 0)
        cfg.port = env.value(QStringLiteral("DARSAN3A_SMTP_PORT")).toInt();
    if (!env.value(QStringLiteral("DARSAN3A_SMTP_USER")).trimmed().isEmpty())
        cfg.sender = env.value(QStringLiteral("DARSAN3A_SMTP_USER")).trimmed();
    if (!env.value(QStringLiteral("DARSAN3A_SMTP_PASS")).trimmed().isEmpty())
        cfg.password = env.value(QStringLiteral("DARSAN3A_SMTP_PASS")).trimmed();
    if (!env.value(QStringLiteral("DARSAN3A_SMTP_NAME")).trimmed().isEmpty())
        cfg.senderName = env.value(QStringLiteral("DARSAN3A_SMTP_NAME")).trimmed();
    return cfg;
}

const char *SCRIPT_SMTP_EDT = R"PS(
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$b64 = { param($x) [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($x)) }
try {
    $port = [int]$env:DS_PORT
    $direct = ($port -eq 465)
    $tcp = New-Object System.Net.Sockets.TcpClient
    $essai = $tcp.BeginConnect($env:DS_SERVEUR, $port, $null, $null)
    if (-not ($essai.AsyncWaitHandle.WaitOne(6000) -and $tcp.Connected)) {
        $tcp.Close()
        if ($direct) { throw ('Connexion impossible au serveur SMTP (' + $env:DS_SERVEUR + ':465).') }
        $direct = $true
        $tcp = New-Object System.Net.Sockets.TcpClient
        $essai465 = $tcp.BeginConnect($env:DS_SERVEUR, 465, $null, $null)
        if (-not ($essai465.AsyncWaitHandle.WaitOne(6000) -and $tcp.Connected)) {
            $tcp.Close()
            throw ('Serveur SMTP injoignable (' + $env:DS_SERVEUR + ':587 et :465).')
        }
        $tcp.EndConnect($essai465)
    } else {
        $tcp.EndConnect($essai)
    }
    $flux = $tcp.GetStream(); $flux.ReadTimeout = 20000
    if ($direct) {
        $flux = New-Object System.Net.Security.SslStream($flux, $false)
        $flux.AuthenticateAsClient($env:DS_SERVEUR, $null, [System.Security.Authentication.SslProtocols]::Tls12, $false)
        $flux.ReadTimeout = 20000
    }
    $lire = New-Object IO.StreamReader($flux); $ecrire = New-Object IO.StreamWriter($flux)
    $ecrire.NewLine = "`r`n"; $ecrire.AutoFlush = $true

    function Reponse($attendu) {
        $texte = ''
        do { $l = $lire.ReadLine(); if ($null -eq $l) { throw 'Le serveur SMTP a fermé la connexion.' }; $texte += $l + ' ' }
        while ($l.Length -ge 4 -and $l[3] -eq '-')
        if (-not $l.StartsWith($attendu)) { throw $texte.Trim() }
    }
    function Commande($ligne, $attendu) { $ecrire.WriteLine($ligne); Reponse $attendu }

    Reponse '220'
    Commande 'EHLO darsan3a' '250'
    if (-not $direct) {
        Commande 'STARTTLS' '220'
        $ssl = New-Object System.Net.Security.SslStream($flux, $false)
        $ssl.AuthenticateAsClient($env:DS_SERVEUR, $null, [System.Security.Authentication.SslProtocols]::Tls12, $false)
        $lire = New-Object IO.StreamReader($ssl); $ecrire = New-Object IO.StreamWriter($ssl)
        $ecrire.NewLine = "`r`n"; $ecrire.AutoFlush = $true
        Commande 'EHLO darsan3a' '250'
    }
    Commande 'AUTH LOGIN' '334'
    Commande (& $b64 $env:DS_DE) '334'
    Commande (& $b64 $env:DS_MDP) '235'
    Commande ('MAIL FROM:<' + $env:DS_DE + '>') '250'
    Commande ('RCPT TO:<' + $env:DS_A + '>') '250'
    Commande 'DATA' '354'

    $bloc = { param($x) [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($x)) -replace '(.{76})', "`$1`r`n" }
    $frontiere = 'darsan3a-edt-' + [Guid]::NewGuid().ToString('N')
    $domaine = $env:DS_DE.Split('@')[1]
    $corps = 'Content-Type: multipart/alternative; boundary="' + $frontiere + "`"`r`n`r`n" +
             '--' + $frontiere + "`r`nContent-Type: text/plain; charset=UTF-8`r`nContent-Transfer-Encoding: base64`r`n`r`n" +
             (& $bloc $env:DS_TEXTE) + "`r`n" +
             '--' + $frontiere + "`r`nContent-Type: text/html; charset=UTF-8`r`nContent-Transfer-Encoding: base64`r`n`r`n" +
             (& $bloc $env:DS_CORPS) + "`r`n" +
             '--' + $frontiere + "--`r`n"

    $message = 'From: =?UTF-8?B?' + (& $b64 $env:DS_NOM) + '?= <' + $env:DS_DE + ">`r`n" +
               'Reply-To: <' + $env:DS_DE + ">`r`n" +
               'To: <' + $env:DS_A + ">`r`n" +
               'Subject: =?UTF-8?B?' + (& $b64 $env:DS_SUJET) + "?=`r`n" +
               'Date: ' + [DateTime]::UtcNow.ToString('ddd, dd MMM yyyy HH:mm:ss', [Globalization.CultureInfo]::InvariantCulture) + " +0000`r`n" +
               'Message-ID: <' + [Guid]::NewGuid().ToString('N') + '@' + $domaine + ">`r`n" +
               "MIME-Version: 1.0`r`n" + $corps + "."
    Commande $message '250'
    $ecrire.WriteLine('QUIT')
    $tcp.Close()
    Write-Output 'OK:'
} catch {
    Write-Output ('ERREUR:' + $_.Exception.GetBaseException().Message)
}
)PS";

bool emailEstValide(const QString &email)
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\\.[A-Za-z]{2,}$"));
    return re.match(email.trimmed()).hasMatch();
}

QWidget *creerBadgeCapsule(const QString &texte, const QString &bg, const QString &tx, const QString &bd)
{
    auto *w = new QWidget;
    w->setStyleSheet("background: transparent;");
    auto *lay = new QHBoxLayout(w);
    lay->setContentsMargins(4, 2, 4, 2);
    lay->setAlignment(Qt::AlignCenter);
    auto *lbl = new QLabel(texte);
    lbl->setFixedHeight(22);
    lbl->setAlignment(Qt::AlignCenter);
    lbl->setStyleSheet(QString("background: %1; color: %2; border: 1px solid %3; border-radius: 11px; "
                               "font-weight: bold; font-size: 11px; padding: 0 10px; font-family: 'DS Manrope';")
                           .arg(bg, tx, bd));
    lay->addWidget(lbl);
    return w;
}

void couleursPoste(const QString &poste, QString &bg, QString &tx, QString &bd)
{
    const QString pL = poste.toLower();
    if (pL.contains("admin") || pL.contains("cadre")) {
        bg = "#E4EFEA"; tx = "#13878A"; bd = "#C4ECE2";
    } else if (pL.contains("coutur")) {
        bg = "#E4EFEA"; tx = "#13878A"; bd = "#E4EFEA";
    } else if (pL.contains("vendeur")) {
        bg = "#E4EFEA"; tx = "#13878A"; bd = "#E4EFEA";
    } else if (pL.contains("livreur")) {
        bg = "#FBEADB"; tx = "#B9561A"; bd = "#F4C29F";
    } else if (pL.contains("magasin")) {
        bg = "#F6EACB"; tx = "#B9561A"; bd = "#C2861E";
    } else {
        bg = "#E4EFEA"; tx = "#1DA19F"; bd = "#E4EFEA";
    }
}

struct ResumeEmployeSemaine {
    int idEmploye = 0;
    QString nomComplet;
    QString cin;
    QString poste;
    QString categorieEmploye;
    QString email;
    QString statutGlobal = "EN_ATTENTE";
    QString generePar;
    QString acceptePar;
    QString dateAcceptation;
    QString dateEnvoiEmail;
    double totalHeures = 0.0;
    int joursTravailles = 0;
    QString classementPrincipal;
    QList<CreneauEmploiTemps> creneaux;
};

QList<ResumeEmployeSemaine> grouperParEmploye(const QList<CreneauEmploiTemps> &creneaux)
{
    QList<ResumeEmployeSemaine> result;
    QMap<int, int> indexParEmp;

    for (const CreneauEmploiTemps &c : creneaux) {
        if (!indexParEmp.contains(c.idEmploye)) {
            ResumeEmployeSemaine r;
            r.idEmploye = c.idEmploye;
            r.nomComplet = c.nomComplet;
            r.cin = c.cin;
            r.poste = c.poste;
            r.categorieEmploye = c.categorieEmploye;
            r.email = c.emailEmploye;
            r.statutGlobal = c.statut;
            r.generePar = c.generePar;
            r.acceptePar = c.acceptePar;
            r.dateAcceptation = c.dateAcceptation;
            r.dateEnvoiEmail = c.dateEnvoiEmail;
            indexParEmp.insert(c.idEmploye, result.size());
            result.append(r);
        }
        ResumeEmployeSemaine &item = result[indexParEmp[c.idEmploye]];
        item.creneaux.append(c);
        item.totalHeures += c.heuresTotal;
        if (c.categorieTemps != "Repos" && c.heuresTotal > 0.0) {
            item.joursTravailles++;
        }
        // Priorité de statut conservatrice : si un créneau est EN_ATTENTE ou REFUSE, tout l'emploi doit être validé
        if (c.statut == "REFUSE") item.statutGlobal = "REFUSE";
        else if (c.statut == "EN_ATTENTE" && item.statutGlobal != "REFUSE") item.statutGlobal = "EN_ATTENTE";
        else if (c.statut == "ACCEPTE" && item.statutGlobal == "ENVOYE") item.statutGlobal = "ACCEPTE";
        if (item.acceptePar.isEmpty() && !c.acceptePar.isEmpty()) item.acceptePar = c.acceptePar;
        if (item.dateAcceptation.isEmpty() && !c.dateAcceptation.isEmpty()) item.dateAcceptation = c.dateAcceptation;
        if (item.dateEnvoiEmail.isEmpty() && !c.dateEnvoiEmail.isEmpty()) item.dateEnvoiEmail = c.dateEnvoiEmail;
    }

    for (ResumeEmployeSemaine &r : result) {
        QSet<QString> cats;
        QString premierHoraire;
        for (const CreneauEmploiTemps &c : r.creneaux) {
            if (c.categorieTemps != "Repos" && !c.heureDebut.isEmpty()) {
                cats.insert(c.categorieTemps);
                if (premierHoraire.isEmpty())
                    premierHoraire = QString("%1 - %2").arg(c.heureDebut, c.heureFin);
            }
        }
        if (cats.isEmpty()) {
            r.classementPrincipal = QStringLiteral("Repos");
        } else if (cats.size() == 1) {
            r.classementPrincipal = QString("%1 (%2)").arg(*cats.begin(), premierHoraire);
        } else {
            r.classementPrincipal = QString("Mixte (%1 créneaux)").arg(cats.size());
        }
    }
    return result;
}

QString construireEmailEmploiHtml(const ResumeEmployeSemaine &emp, const QDate &semaineDebut)
{
    const QDate semaineFin = semaineDebut.addDays(5);
    QString lignesHtml;
    for (const CreneauEmploiTemps &c : emp.creneaux) {
        const bool repos = (c.categorieTemps == "Repos" || c.heuresTotal <= 0.0);
        const QString horaire = repos
                                ? QStringLiteral("<span style=\"color:#5AA29B;\">Repos</span>")
                                : QString("<b>%1 - %2</b>").arg(c.heureDebut.toHtmlEscaped(), c.heureFin.toHtmlEscaped());
        const QString duree = repos ? QStringLiteral("—") : QString("%1 h").arg(QString::number(c.heuresTotal, 'f', 1));
        const QString badgeBg = repos ? "#FAF6EF" : "#E4EFEA";
        const QString badgeTx = repos ? "#1DA19F" : "#0F6F74";
        lignesHtml += QString(
            "<tr style=\"border-bottom:1px solid #EAE2D5;\">"
            "<td style=\"padding:10px 12px;font-weight:700;color:#16363A;\">%1</td>"
            "<td style=\"padding:10px 12px;color:#4B6461;\">%2</td>"
            "<td style=\"padding:10px 12px;\"><span style=\"background:%3;color:%4;padding:3px 10px;border-radius:10px;font-size:11px;font-weight:700;\">%5</span></td>"
            "<td style=\"padding:10px 12px;color:#16363A;\">%6</td>"
            "<td style=\"padding:10px 12px;text-align:right;font-weight:700;color:#13878A;\">%7</td>"
            "<td style=\"padding:10px 12px;color:#4B6461;\">%8</td>"
            "</tr>")
            .arg(c.jourSemaine.toHtmlEscaped(),
                 c.jourDate.toString("dd/MM/yyyy"),
                 badgeBg,
                 badgeTx,
                 c.categorieTemps.toHtmlEscaped(),
                 horaire,
                 duree,
                 c.tache.isEmpty() ? QStringLiteral("—") : c.tache.toHtmlEscaped());
    }

    const QString validateur = emp.acceptePar.isEmpty() ? QStringLiteral("Administrateur") : emp.acceptePar.toHtmlEscaped();

    return QString(
        "<div style=\"background:#FAF6EF;padding:24px 12px;font-family:'DS Manrope';color:#16363A;\">"
        "<div style=\"max-width:720px;margin:0 auto;background:#FFFDF8;border-radius:16px;overflow:hidden;border:1px solid #EAE2D5;\">"
        "<div style=\"background:linear-gradient(90deg,#0F6F74,#13878A);padding:22px 28px;color:#FFFDF8;\">"
        "<div style=\"font-size:13px;opacity:0.88;letter-spacing:0.6px;\">DAR EL SAN3AA · GESTION DES PLANNING</div>"
        "<div style=\"font-family:'DS Playfair'; font-size:22px;font-weight:800;margin-top:6px;\">Votre planning de la semaine</div>"
        "<div style=\"font-size:13px;margin-top:4px;color:#C4ECE2;\">Du %1 au %2 · Poste : <b>%3</b></div>"
        "</div>"
        "<div style=\"padding:24px 28px;\">"
        "<p style=\"font-size:15px;margin:0 0 10px;\">Bonjour <b>%4</b>,</p>"
        "<p style=\"font-size:13.5px;line-height:1.6;color:#4B6461;margin:0 0 18px;\">"
        "Votre planning pour la semaine du <b>%1</b> au <b>%2</b> a été généré, classé et "
        "<b style=\"color:#3F7A58;\">validé par l'administrateur (%5)</b>.</p>"
        "<table style=\"width:100%;border-collapse:collapse;font-size:12.5px;border:1px solid #EAE2D5;\">"
        "<thead><tr style=\"background:#0F6F74;color:#FFFDF8;text-align:left;\">"
        "<th style=\"padding:10px 12px;\">Jour</th>"
        "<th style=\"padding:10px 12px;\">Date</th>"
        "<th style=\"padding:10px 12px;\">Classement</th>"
        "<th style=\"padding:10px 12px;\">Horaires</th>"
        "<th style=\"padding:10px 12px;text-align:right;\">Durée</th>"
        "<th style=\"padding:10px 12px;\">Affectation / Tâche</th>"
        "</tr></thead><tbody>%6</tbody></table>"
        "<div style=\"margin-top:16px;padding:12px 16px;background:#FAF6EF;border:1px solid #EAE2D5;border-radius:10px;font-size:13px;\">"
        "<b>Total hebdomadaire :</b> <span style=\"color:#13878A;font-weight:800;\">%7 h</span>"
        "&nbsp;&nbsp;|&nbsp;&nbsp;<b>Jours travaillés :</b> %8 jour(s)"
        "</div></div>"
        "<div style=\"background:#0F6F74;color:rgba(255,255,255,0.82);font-size:12px;text-align:center;padding:12px 20px;\">"
        "Dar el San3aa — Planning officiel validé par l'administration</div>"
        "</div></div>")
        .arg(semaineDebut.toString("dd/MM/yyyy"),
             semaineFin.toString("dd/MM/yyyy"),
             emp.poste.toHtmlEscaped(),
             emp.nomComplet.toHtmlEscaped(),
             validateur,
             lignesHtml,
             QString::number(emp.totalHeures, 'f', 1))
        .arg(emp.joursTravailles);
}

QString construireEmailEmploiTexte(const ResumeEmployeSemaine &emp, const QDate &semaineDebut)
{
    const QDate semaineFin = semaineDebut.addDays(5);
    QStringList lignes;
    lignes << QString("Bonjour %1,").arg(emp.nomComplet)
           << ""
           << QString("Votre planning (Poste : %1) pour la semaine du %2 au %3 a été accepté par l'administrateur (%4) :")
                  .arg(emp.poste, semaineDebut.toString("dd/MM/yyyy"), semaineFin.toString("dd/MM/yyyy"),
                       emp.acceptePar.isEmpty() ? QStringLiteral("Administrateur") : emp.acceptePar)
           << "";
    for (const CreneauEmploiTemps &c : emp.creneaux) {
        if (c.categorieTemps == "Repos" || c.heuresTotal <= 0.0) {
            lignes << QString("- %1 (%2) : Repos").arg(c.jourSemaine, c.jourDate.toString("dd/MM/yyyy"));
        } else {
            lignes << QString("- %1 (%2) : %3 - %4 [%5, %6 h] — %7")
                          .arg(c.jourSemaine, c.jourDate.toString("dd/MM/yyyy"),
                               c.heureDebut, c.heureFin, c.categorieTemps,
                               QString::number(c.heuresTotal, 'f', 1), c.tache);
        }
    }
    lignes << ""
           << QString("Total hebdomadaire : %1 h (%2 jour(s) travaillé(s)).")
                  .arg(QString::number(emp.totalHeures, 'f', 1))
                  .arg(emp.joursTravailles)
           << "Dar el San3aa";
    return lignes.join("\n");
}

} // namespace

// -----------------------------------------------------------------------------
// Emplois du temps : composants visuels (mix « grille par employé » + « calendrier à cartes colorées »)
// Palette = page de connexion : teal #0F6F74 / #0F6F74 / #1DA19F / #1DA19F et orange #E2712B
// -----------------------------------------------------------------------------
namespace {

// En-tête des jours : petite carte avec le nom du jour et un grand numéro ; aujourd'hui = dégradé teal
class EnTeteJoursEdt : public QHeaderView
{
public:
    explicit EnTeteJoursEdt(QWidget *parent) : QHeaderView(Qt::Horizontal, parent) {}

protected:
    void paintSection(QPainter *p, const QRect &rect, int index) const override
    {
        if (index < 2 || index > 7) {
            QHeaderView::paintSection(p, rect, index);
            return;
        }
        const QDate jour = model()->headerData(index, Qt::Horizontal, Qt::UserRole).toDate();
        static const char *noms[6] = {"Lun", "Mar", "Mer", "Jeu", "Ven", "Sam"};
        const bool aujourdhui = jour.isValid() && jour == QDate::currentDate();

        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        const QRect r = rect.adjusted(3, 4, -3, -4);
        QPainterPath chemin;
        chemin.addRoundedRect(r, 12, 12);
        if (aujourdhui) {
            p->fillPath(chemin, QColor("#13878A"));   // couleur unie, pas de dégradé
        } else {
            p->fillPath(chemin, QColor("#E4EFEA"));
        }

        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(11);
        f.setWeight(QFont::DemiBold);
        p->setFont(f);
        p->setPen(aujourdhui ? QColor(255, 255, 255, 225) : QColor("#1DA19F"));
        p->drawText(QRect(r.left(), r.top() + 5, r.width(), 14), Qt::AlignHCenter | Qt::AlignVCenter,
                    QString::fromUtf8(noms[index - 2]));

        f.setPixelSize(22);
        f.setWeight(QFont::Bold);
        p->setFont(f);
        p->setPen(aujourdhui ? QColor(Qt::white) : (index == 7 ? QColor("#E2712B") : QColor("#0F6F74")));
        p->drawText(QRect(r.left(), r.top() + 20, r.width(), r.height() - 22), Qt::AlignHCenter | Qt::AlignVCenter,
                    jour.isValid() ? QString::number(jour.day()) : QString());
        p->restore();
    }
};

struct CouleursCreneau {
    QString fond;
    QString texte;
    QString accent;
    QString sous;
};

CouleursCreneau couleursCreneau(const QString &cat)
{
    if (cat == QStringLiteral("Matin"))            return {"#FBEADB", "#B9561A", "#E2712B", "#B9561A"};
    if (cat == QStringLiteral("Après-midi"))       return {"#E4EFEA", "#0F6F74", "#1DA19F", "#1DA19F"};
    // v49 : cartes claires avec un trait de couleur à gauche, comme la vue Semaine (plus de blocs pleins)
    if (cat == QStringLiteral("Équipe Soir"))      return {"#E3ECEF", "#0F4F55", "#0F6F74", "#4B6461"};
    if (cat == QStringLiteral("Journée complète")) return {"#DDF0EE", "#0F6F74", "#1DA19F", "#4B6461"};
    return {"#E4EFEA", "#13878A", "#1DA19F", "#1DA19F"};   // Personnalisé
}

QString nomCourtCreneau(const QString &cat)
{
    if (cat == QStringLiteral("Matin"))            return QStringLiteral("Matin");
    if (cat == QStringLiteral("Après-midi"))       return QStringLiteral("Ap.-midi");
    if (cat == QStringLiteral("Équipe Soir"))      return QStringLiteral("Soir");
    if (cat == QStringLiteral("Journée complète")) return QStringLiteral("Journée");
    return QStringLiteral("Perso");
}

QString formatHeureCourte(const QString &hhmm)
{
    const QStringList p = hhmm.split(':');
    if (p.size() < 2) return hhmm;
    const int h = p.at(0).toInt();
    const int m = p.at(1).toInt();
    return m == 0 ? QString("%1h").arg(h) : QString("%1h%2").arg(h).arg(m, 2, 10, QChar('0'));
}

// Carte d'un jour (transparente aux clics : le double-clic reste géré par le tableau)
QWidget *creerCarteCreneau(const CreneauEmploiTemps *cr, bool admin, bool masque)
{
    auto *w = new QWidget;
    w->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    w->setStyleSheet(QStringLiteral("background:transparent;"));
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(3, 4, 3, 4);
    lay->setSpacing(0);

    auto *carte = new QLabel(w);
    carte->setTextFormat(Qt::RichText);
    carte->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    const bool repos = cr && (cr->categorieTemps == QStringLiteral("Repos") || cr->heureDebut.isEmpty());

    if (!cr) {
        carte->setAlignment(Qt::AlignCenter);
        if (admin) {
            carte->setText(QStringLiteral("+"));
            carte->setStyleSheet(QStringLiteral("background:transparent;color:#5AA29B;border:1.5px dashed #EAE2D5;border-radius:10px;font-size:16px;font-weight:bold;"));
        } else {
            carte->setText(QStringLiteral("—"));
            carte->setStyleSheet(QStringLiteral("background:transparent;color:#C4ECE2;font-size:13px;"));
        }
    } else if (masque) {
        carte->setAlignment(Qt::AlignCenter);
        carte->setText(QStringLiteral("·"));
        carte->setStyleSheet(QStringLiteral("background:transparent;color:#C4ECE2;font-size:16px;"));
    } else if (repos) {
        carte->setAlignment(Qt::AlignCenter);
        carte->setText(QStringLiteral("Repos"));
        carte->setStyleSheet(QStringLiteral("background:#FAF6EF;color:#5AA29B;border:1.5px dashed #EAE2D5;border-radius:10px;font-size:11px;font-weight:600;"));
    } else {
        const CouleursCreneau c = couleursCreneau(cr->categorieTemps);
        carte->setText(QString("<div style='font-size:12px;font-weight:700;'>%1–%2</div>"
                               "<div style='font-size:10px;color:%3;'>%4</div>")
                           .arg(formatHeureCourte(cr->heureDebut), formatHeureCourte(cr->heureFin),
                                c.sous, nomCourtCreneau(cr->categorieTemps)));
        carte->setStyleSheet(QString("background:%1;color:%2;border-left:4px solid %3;border-radius:10px;padding:2px 3px 2px 6px;")
                                 .arg(c.fond, c.texte, c.accent));
    }
    lay->addWidget(carte);
    return w;
}

// Colonne « Employé » : photo ronde + nom + poste en capsule colorée
QWidget *creerCelluleEmploye(int idEmploye, const QString &nom, const QString &poste, bool emailOk)
{
    auto *w = new QWidget;
    w->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    w->setStyleSheet(QStringLiteral("background:transparent;"));
    auto *lay = new QHBoxLayout(w);
    lay->setContentsMargins(8, 4, 4, 4);
    lay->setSpacing(8);

    auto *photo = new QLabel(w);
    photo->setFixedSize(38, 38);
    photo->setPixmap(photoRonde(idEmploye, 38, QColor("#C4ECE2"), 2.0));
    lay->addWidget(photo);

    auto *col = new QVBoxLayout();
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(3);
    auto *lblNom = new QLabel(emailOk ? nom : nom + QStringLiteral("  "), w);
    lblNom->setMinimumWidth(0);
    lblNom->setStyleSheet(QStringLiteral("font-size:12px;font-weight:700;color:#16363A;background:transparent;"));
    col->addWidget(lblNom);

    QString bg, tx, bd;
    couleursPoste(poste, bg, tx, bd);
    auto *ligne = new QHBoxLayout();
    ligne->setContentsMargins(0, 0, 0, 0);
    auto *lblPoste = new QLabel(poste, w);
    lblPoste->setStyleSheet(QString("background:%1;color:%2;border:1px solid %3;border-radius:8px;padding:0 6px;font-size:10px;font-weight:bold;")
                                .arg(bg, tx, bd));
    ligne->addWidget(lblPoste);
    ligne->addStretch(1);
    col->addLayout(ligne);
    lay->addLayout(col, 1);
    return w;
}

} // namespace

// -----------------------------------------------------------------------------
// Module Emplois du temps en PLEIN ÉCRAN (Design épuré type « Ajouter un employé »)
// -----------------------------------------------------------------------------
QWidget *EmployeInterface::creerPageEmploiTemps(QWidget *parent)
{
    auto *racine = new QFrame(parent);
    racine->setObjectName("pageEmploiTemps");
    racine->setMinimumSize(1090, 762);
    m_pageEmploiTempsWidget = racine;

    // Même charte graphique que creerPageFormulaire (#formEmploye) : fond clair #FAF6EF, cartes blanches, pied épuré
    racine->setStyleSheet(QStringLiteral(R"CSS(
        QFrame#pageEmploiTemps{background:#FAF6EF;font-family:'DS Manrope';color:#16363A;font-size:13px;}
        QFrame#pageEmploiTemps QLabel{background:transparent;}
        QFrame#enteteFormEdt{background:transparent;border:none;}
        QLabel#labelTitreFormEdt{color:#13878A;font-family:'DS Playfair'; font-size:28px;font-weight:bold;}
        QLabel#labelSousTitreFormEdt{color:#4B6461;font-size:13px;}
        QLabel[class="pillEnteteEdt"]{background:rgba(255,255,255,0.18);border:1px solid rgba(255,255,255,0.5);border-radius:16px;color:white;font-size:12px;font-weight:bold;padding:0 14px;}
        QFrame[class="carteFormEdt"]{background:white;border:1px solid #EAE2D5;border-radius:16px;}
        QLabel[class="sectionFormEdt"]{color:#13878A;font-size:15px;font-weight:bold;}
        QLabel[class="champFormEdt"]{color:#4B6461;font-size:12px;font-weight:600;}
        QFrame#pageEmploiTemps QComboBox,QFrame#pageEmploiTemps QDateEdit,QFrame#pageEmploiTemps QTimeEdit,QFrame#pageEmploiTemps QLineEdit{background:#FAF6EF;border:1px solid #EAE2D5;border-radius:10px;padding:4px 10px;color:#16363A;selection-background-color:#13878A;}
        QFrame#pageEmploiTemps QComboBox:focus,QFrame#pageEmploiTemps QDateEdit:focus,QFrame#pageEmploiTemps QTimeEdit:focus,QFrame#pageEmploiTemps QLineEdit:focus{border:1.5px solid #13878A;background:white;}
        QFrame#pageEmploiTemps QComboBox::drop-down,QFrame#pageEmploiTemps QDateEdit::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:28px;border:none;background:transparent;}
        QFrame#pageEmploiTemps QComboBox::down-arrow,QFrame#pageEmploiTemps QDateEdit::down-arrow{image:url(:/images/ic_chev_down.png);width:13px;height:13px;margin-right:8px;}
        QFrame#pageEmploiTemps QComboBox QAbstractItemView{background:white;border:1px solid #EAE2D5;outline:0;selection-background-color:#F3EDE3;selection-color:#13878A;}
        QFrame#piedFormEdt{background:white;border:none;border-top:1px solid #EAE2D5;}
        QLabel#labelTotalCaptionEdt{color:#5AA29B;font-size:11px;font-weight:bold;}
        QLabel#labelTotalEdt{color:#13878A;font-family:'DS Playfair'; font-size:22px;font-weight:bold;}
        QPushButton#btnRetourEdt{background:#FFFDF8;color:#13878A;border:1px solid #DCD2C1;border-radius:8px;font-weight:bold;font-size:14px;padding:0 22px;}
        QPushButton#btnRetourEdt:hover{background:#F3EDE3;border:1px solid #DCD2C1;}
        QPushButton#btnExporterEdt{background:#FFFDF8;color:#13878A;border:1px solid #DCD2C1;border-radius:8px;font-weight:bold;font-size:14px;padding:0 22px;}
        QPushButton#btnExporterEdt:hover{background:#F3EDE3;}
        QPushButton#btnConfirmerEdt{background:#E2712B;color:white;border:none;border-radius:8px;font-weight:bold;font-size:14px;padding:0 22px;}
        QPushButton#btnConfirmerEdt:hover{background:#C95F1E;}
        QPushButton#btnConfirmerEdt:disabled{background:#E4EFEA;color:#4B6461;}
        QPushButton#btnEnvoyerEdt{background:#13878A;color:white;border:none;border-radius:8px;font-weight:bold;font-size:14px;padding:0 22px;}
        QPushButton#btnEnvoyerEdt:hover{background:#0F6F74;}
        QPushButton#btnEnvoyerEdt:disabled{background:#E4EFEA;color:#4B6461;}
        QPushButton#btnGenererEdt{background:#13878A;color:white;border:none;border-radius:10px;font-weight:bold;font-size:13px;padding:0 20px;}
        QPushButton#btnGenererEdt:hover{background:#0F6F74;}
        QPushButton#btnGenererEdt:disabled{background:#E4EFEA;color:#4B6461;}
        QFrame#carteResumeEdt{background:#0F6F74;border:none;border-radius:16px;}
        QPushButton#btnAujourdhuiEdt{background:#E2712B;color:white;border:none;border-radius:10px;font-weight:bold;font-size:12px;padding:0 16px;}
        QPushButton#btnAujourdhuiEdt:hover{background:#E2712B;}
        QFrame#pageEmploiTemps QCheckBox{color:#16363A;font-size:12px;spacing:8px;background:transparent;}
        QFrame#pageEmploiTemps QCheckBox::indicator{width:16px;height:16px;border-radius:5px;border:1.5px solid #DCD2C1;background:white;}
    )CSS"));

    auto *layRacine = new QVBoxLayout(racine);
    layRacine->setContentsMargins(0, 0, 0, 0);
    layRacine->setSpacing(0);

    // ---- 1) Bandeau supérieur (identique à la page « Ajouter un employé ») ----
    auto *entete = new QFrame(racine);
    entete->setObjectName("enteteFormEdt");
    entete->setFixedHeight(96);
    auto *layEntete = new QHBoxLayout(entete);
    layEntete->setContentsMargins(24, 14, 24, 6);
    layEntete->setSpacing(12);

    auto *layTitres = new QVBoxLayout();
    layTitres->setContentsMargins(0, 0, 0, 0);
    layTitres->setSpacing(0);
    auto *lblTitre = new QLabel("Planning des employés", entete);
    lblTitre->setObjectName("labelTitreFormEdt");
    lblTitre->setFixedHeight(38);
    auto *lblSousTitre = new QLabel("Générez les horaires par poste, double-cliquez sur un jour pour le modifier, puis confirmez et envoyez par e-mail.", entete);
    lblSousTitre->setObjectName("labelSousTitreFormEdt");
    lblSousTitre->setFixedHeight(22);
    layTitres->addWidget(lblTitre);
    layTitres->addWidget(lblSousTitre);
    layEntete->addLayout(layTitres, 1);

    m_edtRoleBadge = new QLabel("Admin : Administrateur", entete);
    m_edtRoleBadge->setProperty("class", "pillEnteteEdt");
    m_edtRoleBadge->setFixedHeight(34);
    m_edtRoleBadge->setAlignment(Qt::AlignCenter);
    m_edtRoleBadge->hide();   // v49 : bandeau retiré (le rôle est dans « Mon profil »)

    m_edtSemaineBadge = new QLabel(entete);
    m_edtSemaineBadge->setProperty("class", "pillEnteteEdt");
    m_edtSemaineBadge->setFixedHeight(34);
    m_edtSemaineBadge->setAlignment(Qt::AlignCenter);
    m_edtSemaineBadge->hide();   // la semaine est déjà écrite au-dessus du calendrier

    layRacine->addWidget(entete);

    // ---- Corps : colonne gauche (mini-calendrier, résumé, filtres) + zone principale (semaine, génération, grille) ----
    auto *corps = new QHBoxLayout();
    corps->setContentsMargins(20, 14, 20, 14);
    corps->setSpacing(14);

    // ===== Colonne gauche =====
    auto *wGauche = new QWidget(racine);
    wGauche->setFixedWidth(204);
    auto *layGauche = new QVBoxLayout(wGauche);
    layGauche->setContentsMargins(0, 0, 0, 0);
    layGauche->setSpacing(12);

    // Mini-calendrier : un clic choisit la semaine (la semaine active est surlignée)
    auto *carteCal = new QFrame(wGauche);
    carteCal->setProperty("class", "carteFormEdt");
    carteCal->setObjectName("carteCalEdt");
    carteCal->setStyleSheet("QFrame#carteCalEdt{background:white;border:1.5px solid #DCD2C1;border-radius:16px;}");
    auto *layCal = new QVBoxLayout(carteCal);
    layCal->setContentsMargins(8, 8, 8, 8);
    m_edtMiniCal = new QCalendarWidget(carteCal);
    m_edtMiniCal->setGridVisible(true);
    m_edtMiniCal->setFirstDayOfWeek(Qt::Monday);
    m_edtMiniCal->setVerticalHeaderFormat(QCalendarWidget::NoVerticalHeader);
    m_edtMiniCal->setHorizontalHeaderFormat(QCalendarWidget::SingleLetterDayNames);
    m_edtMiniCal->setFixedHeight(176);
    {
        QTextCharFormat fWeekEnd;
        fWeekEnd.setForeground(QColor("#E2712B"));
        m_edtMiniCal->setWeekdayTextFormat(Qt::Saturday, fWeekEnd);
        m_edtMiniCal->setWeekdayTextFormat(Qt::Sunday, fWeekEnd);
    }
    m_edtMiniCal->setStyleSheet(QStringLiteral(
        "QCalendarWidget{background:white;}"
        "QCalendarWidget QWidget#qt_calendar_navigationbar{background:white;}"
        "QCalendarWidget QToolButton{color:#13878A;font-weight:bold;font-size:12px;background:transparent;border:none;padding:2px 6px;}"
        "QCalendarWidget QToolButton:hover{background:#F3EDE3;border-radius:6px;}"
        "QCalendarWidget QMenu{background:white;color:#16363A;}"
        "QCalendarWidget QSpinBox{background:white;color:#13878A;border:none;font-weight:bold;}"
        "QCalendarWidget QAbstractItemView:enabled{background:white;color:#16363A;selection-background-color:#1DA19F;selection-color:white;outline:0;font-size:11px;border:1px solid #DCD2C1;gridline-color:#EAE2D5;}"
        "QCalendarWidget QAbstractItemView:disabled{color:#C4ECE2;}"));
    m_edtMiniCal->installEventFilter(this);   // ses couleurs changent avec le mode sombre (eventFilter)
    {
        if (auto *bp = m_edtMiniCal->findChild<QToolButton *>("qt_calendar_prevmonth")) {
            bp->setIcon(QIcon()); bp->setText("‹"); bp->setToolButtonStyle(Qt::ToolButtonTextOnly);
        }
        if (auto *bn = m_edtMiniCal->findChild<QToolButton *>("qt_calendar_nextmonth")) {
            bn->setIcon(QIcon()); bn->setText("›"); bn->setToolButtonStyle(Qt::ToolButtonTextOnly);
        }
    }
    layCal->addWidget(m_edtMiniCal);
    layGauche->addWidget(carteCal);

    // Carte résumé (teal dégradé, comme la carte « rappel » du calendrier)
    auto *carteResume = new QFrame(wGauche);
    carteResume->setObjectName("carteResumeEdt");
    auto *layResume = new QVBoxLayout(carteResume);
    layResume->setContentsMargins(16, 14, 16, 14);
    layResume->setSpacing(3);
    auto *capResume = new QLabel("SEMAINE AFFICHÉE", carteResume);
    capResume->setStyleSheet("color:rgba(255,255,255,0.72);font-size:10px;font-weight:bold;letter-spacing:1px;");
    m_edtResumeNb = new QLabel("0 employé", carteResume);
    m_edtResumeNb->setStyleSheet("color:white;font-size:20px;font-weight:bold;");
    m_edtResumeHeures = new QLabel("0 h planifiées", carteResume);
    m_edtResumeHeures->setStyleSheet("color:rgba(255,255,255,0.88);font-size:12px;");
    m_edtResumeAttente = new QLabel("0 en attente", carteResume);
    m_edtResumeAttente->setAlignment(Qt::AlignCenter);
    m_edtResumeAttente->setFixedHeight(22);
    m_edtResumeAttente->setStyleSheet("background:#E2712B;color:white;border-radius:11px;font-size:11px;font-weight:bold;padding:0 10px;");
    m_edtResumeOk = new QLabel("0 confirmé", carteResume);
    m_edtResumeOk->setAlignment(Qt::AlignCenter);
    m_edtResumeOk->setFixedHeight(22);
    m_edtResumeOk->setStyleSheet("background:white;color:#13878A;border-radius:11px;font-size:11px;font-weight:bold;padding:0 10px;");
    layResume->addWidget(capResume);
    layResume->addWidget(m_edtResumeNb);
    layResume->addWidget(m_edtResumeHeures);
    layResume->addSpacing(6);
    auto *layPills = new QHBoxLayout();
    layPills->setContentsMargins(0, 0, 0, 0);
    layPills->setSpacing(6);
    layPills->addWidget(m_edtResumeAttente);
    layPills->addWidget(m_edtResumeOk);
    layPills->addStretch(1);
    layResume->addLayout(layPills);
    layGauche->addWidget(carteResume);

    // Filtres par type de créneau (légende + masquage des cartes)
    auto *carteFiltres = new QFrame(wGauche);
    carteFiltres->setProperty("class", "carteFormEdt");
    auto *layFiltres = new QVBoxLayout(carteFiltres);
    layFiltres->setContentsMargins(16, 12, 16, 12);
    layFiltres->setSpacing(7);
    auto *secFiltres = new QLabel("Filtres", carteFiltres);
    secFiltres->setProperty("class", "sectionFormEdt");
    layFiltres->addWidget(secFiltres);
    static const char *nomsFiltres[5] = {"Matin", "Après-midi", "Équipe Soir", "Journée complète", "Repos"};
    static const char *couleursFiltres[5] = {"#E2712B", "#5AA29B", "#0F6F74", "#1DA19F", "#C4ECE2"};
    for (int i = 0; i < 5; ++i) {
        m_edtCatChecks[i] = new QCheckBox(QString::fromUtf8(nomsFiltres[i]), carteFiltres);
        m_edtCatChecks[i]->setChecked(true);
        m_edtCatChecks[i]->setCursor(Qt::PointingHandCursor);
        m_edtCatChecks[i]->setStyleSheet(QString("QCheckBox::indicator:checked{background:%1;border:1.5px solid %1;image:url(:/icons/coche.png);}")
                                             .arg(QString::fromUtf8(couleursFiltres[i])));
        layFiltres->addWidget(m_edtCatChecks[i]);
    }
    layGauche->addWidget(carteFiltres);
    layGauche->addStretch(1);
    m_edtLayFiltres = layFiltres;
    corps->addWidget(wGauche);

    // ===== Zone principale =====
    auto *layPrincipal = new QVBoxLayout();
    layPrincipal->setContentsMargins(0, 0, 0, 0);
    layPrincipal->setSpacing(12);

    m_edtBandeauConsultation = new QLabel(
        "Mode consultation : seul un compte Administrateur peut générer, confirmer ou envoyer les plannings par e-mail.",
        racine);
    m_edtBandeauConsultation->setStyleSheet(
        "background:#F6EACB;color:#B9561A;border:1px solid #C2861E;border-radius:10px;padding:8px 14px;font-size:12px;font-weight:600;");
    m_edtBandeauConsultation->hide();
    layPrincipal->addWidget(m_edtBandeauConsultation);

    // ---- Barre semaine : ‹ 7 – 12 décembre 2026 › · Aujourd'hui · statut · recherche ----
    auto *carteBarre = new QFrame(racine);
    carteBarre->setProperty("class", "carteFormEdt");
    carteBarre->setFixedHeight(58);
    auto *layBarre = new QHBoxLayout(carteBarre);
    layBarre->setContentsMargins(14, 8, 14, 8);
    layBarre->setSpacing(8);

    const QString styleFleche = "QPushButton{background:#FAF6EF;border:1px solid #EAE2D5;border-radius:10px;color:#13878A;font-size:16px;font-weight:bold;} QPushButton:hover{background:#F3EDE3;}";
    auto *btnSemPrec = new QPushButton("‹", carteBarre);
    btnSemPrec->setFixedSize(34, 36);
    btnSemPrec->setCursor(Qt::PointingHandCursor);
    btnSemPrec->setStyleSheet(styleFleche);
    m_edtSemaineLabel = new QLabel(carteBarre);
    m_edtSemaineLabel->setMinimumWidth(230);
    m_edtSemaineLabel->setAlignment(Qt::AlignCenter);
    m_edtSemaineLabel->setStyleSheet("color:#13878A;font-size:16px;font-weight:bold;");
    auto *btnSemSuiv = new QPushButton("›", carteBarre);
    btnSemSuiv->setFixedSize(34, 36);
    btnSemSuiv->setCursor(Qt::PointingHandCursor);
    btnSemSuiv->setStyleSheet(styleFleche);
    auto *btnAujourdhui = new QPushButton("Aujourd'hui", carteBarre);
    btnAujourdhui->setObjectName("btnAujourdhuiEdt");
    btnAujourdhui->setCursor(Qt::PointingHandCursor);
    btnAujourdhui->setFixedHeight(36);

    // Date de référence conservée en interne (non affichée) : pilotée par les flèches et le mini-calendrier
    m_edtSemaineEdit = new QDateEdit(Employe::lundiDeSemaine(QDate::currentDate()), racine);
    m_edtSemaineEdit->setDisplayFormat("dd/MM/yyyy");
    m_edtSemaineEdit->setCalendarPopup(true);
    m_edtSemaineEdit->hide();

    m_edtFiltreStatut = new QComboBox(carteBarre);
    m_edtFiltreStatut->addItems({"Tous les statuts", "En attente", "Confirmé", "Envoyé", "Refusé"});
    m_edtFiltreStatut->setFixedSize(172, 34);
    m_edtLayFiltres->addSpacing(4);
    m_edtLayFiltres->addWidget(m_edtFiltreStatut);
    m_edtFiltreRecherche = new QLineEdit(carteBarre);
    m_edtFiltreRecherche->setPlaceholderText("Rechercher un employé...");
    m_edtFiltreRecherche->setFixedSize(190, 34);

    // Une seule recherche dans l'appli (celle de la barre du haut) : ici, on choisit l'employé dans une liste
    m_edtFiltreRecherche->hide();
    m_edtSemaineLabel->setMinimumWidth(196);
    m_edtSemaineLabel->setStyleSheet("color:#13878A;font-size:15px;font-weight:bold;");

    // Vue : Semaine (calendrier de tout le monde) / Tableau (une ligne par employé)
    auto *segVue = new QFrame(carteBarre);
    segVue->setObjectName("segVueEdt");
    segVue->setStyleSheet(
        "QFrame#segVueEdt{background:#F3EDE3;border:1px solid #EAE2D5;border-radius:11px;}"
        "QFrame#segVueEdt QPushButton{background:transparent;border:none;border-radius:9px;color:#4B6461;font-weight:bold;font-size:12px;padding:0 14px;}"
        "QFrame#segVueEdt QPushButton:hover{color:#13878A;}"
        "QFrame#segVueEdt QPushButton:checked{background:white;color:#13878A;border:1px solid #DCD2C1;}");
    auto *laySeg = new QHBoxLayout(segVue);
    laySeg->setContentsMargins(3, 3, 3, 3);
    laySeg->setSpacing(2);
    const char *nomsVues[2] = {"Semaine", "Tableau"};
    for (int i = 0; i < 2; ++i) {
        m_edtBtnVue[i] = new QPushButton(QString::fromUtf8(nomsVues[i]), segVue);
        m_edtBtnVue[i]->setCheckable(true);
        m_edtBtnVue[i]->setAutoExclusive(true);
        m_edtBtnVue[i]->setFixedHeight(28);
        m_edtBtnVue[i]->setCursor(Qt::PointingHandCursor);
        laySeg->addWidget(m_edtBtnVue[i]);
    }
    m_edtBtnVue[0]->setChecked(true);
    m_edtBtnVue[0]->setToolTip("Le planning de la semaine de tous les employés, heure par heure");
    m_edtBtnVue[1]->setToolTip("Une ligne par employé, un jour par colonne");

    m_edtFiltreEmploye = new QComboBox(carteBarre);
    m_edtFiltreEmploye->addItem("Tous les employés", -1);
    m_edtFiltreEmploye->setFixedSize(190, 34);
    m_edtFiltreEmploye->setToolTip("Voir le planning d'un seul employé");

    layBarre->addWidget(btnSemPrec);
    layBarre->addWidget(m_edtSemaineLabel);
    layBarre->addWidget(btnSemSuiv);
    layBarre->addSpacing(6);
    layBarre->addWidget(btnAujourdhui);
    layBarre->addSpacing(6);
    layBarre->addWidget(segVue);
    layBarre->addStretch(1);
    layBarre->addWidget(m_edtFiltreEmploye);
    layPrincipal->addWidget(carteBarre);

    // ---- Génération par l'administrateur (barre compacte) ----
    auto *carteGen = new QFrame(racine);
    carteGen->setProperty("class", "carteFormEdt");
    auto *layCarteGen = new QVBoxLayout(carteGen);
    layCarteGen->setContentsMargins(18, 10, 18, 12);
    layCarteGen->setSpacing(4);

    auto *grilleGen = new QGridLayout();
    grilleGen->setHorizontalSpacing(14);
    grilleGen->setVerticalSpacing(4);
    for (int c = 0; c < 3; ++c) grilleGen->setColumnStretch(c, 1);
    grilleGen->setColumnStretch(3, 0);

    auto addChampLabel = [carteGen, grilleGen](const QString &txt, int col) {
        auto *l = new QLabel(txt, carteGen);
        l->setProperty("class", "champFormEdt");
        l->setFixedHeight(16);
        grilleGen->addWidget(l, 0, col);
    };
    addChampLabel("Poste", 0);
    addChampLabel("Employé", 1);
    addChampLabel("Classement horaire", 2);

    m_edtGenPoste = new QComboBox(carteGen);
    m_edtGenPoste->addItem("Tous les postes");
    for (const QString &p : Employe::postesDisponibles()) m_edtGenPoste->addItem(p);
    m_edtGenPoste->setFixedHeight(36);
    grilleGen->addWidget(m_edtGenPoste, 1, 0);

    m_edtGenEmploye = new QComboBox(carteGen);
    m_edtGenEmploye->addItem("Tous les employés du poste", -1);
    m_edtGenEmploye->setFixedHeight(36);
    grilleGen->addWidget(m_edtGenEmploye, 1, 1);

    m_edtGenMode = new QComboBox(carteGen);
    for (const QString &m : Employe::modesClassementTemps()) {
        if (m != QStringLiteral("Personnalisé")) m_edtGenMode->addItem(m);
    }
    m_edtGenMode->setFixedHeight(36);
    grilleGen->addWidget(m_edtGenMode, 1, 2);

    // Heures conservées en interne (non affichées) : l'horaire vient du « Classement horaire »
    m_edtGenDebut = new QTimeEdit(QTime(8, 0), carteGen);
    m_edtGenDebut->setDisplayFormat("HH:mm");
    m_edtGenDebut->hide();
    m_edtGenFin = new QTimeEdit(QTime(16, 0), carteGen);
    m_edtGenFin->setDisplayFormat("HH:mm");
    m_edtGenFin->hide();

    m_edtBtnGenerer = new QPushButton("Générer le planning", carteGen);
    m_edtBtnGenerer->setObjectName("btnGenererEdt");
    m_edtBtnGenerer->setCursor(Qt::PointingHandCursor);
    m_edtBtnGenerer->setFixedHeight(36);
    m_edtBtnGenerer->setMinimumWidth(210);
    grilleGen->addWidget(m_edtBtnGenerer, 1, 3);

    layCarteGen->addLayout(grilleGen);
    layPrincipal->addWidget(carteGen);
    // la génération prend de la place : elle s'ouvre avec le bouton « Générer » de la barre
    carteGen->hide();
    auto *btnOuvrirGen = new QPushButton("Générer", carteBarre);
    btnOuvrirGen->setObjectName("btnOuvrirGenEdt");
    btnOuvrirGen->setCheckable(true);
    btnOuvrirGen->setCursor(Qt::PointingHandCursor);
    btnOuvrirGen->setFixedHeight(34);
    btnOuvrirGen->setToolTip("Générer les horaires de la semaine par poste");
    btnOuvrirGen->setStyleSheet("QPushButton{background:white;color:#13878A;border:1px solid #DCD2C1;border-radius:10px;font-weight:bold;font-size:12px;padding:0 16px;}"
                                "QPushButton:hover,QPushButton:checked{background:#F3EDE3;border:1px solid #DCD2C1;}");
    layBarre->insertWidget(layBarre->count() - 2, btnOuvrirGen);
    connect(btnOuvrirGen, &QPushButton::toggled, carteGen, &QWidget::setVisible);
    m_edtGenCarte = carteGen;
    m_edtGenBouton = btnOuvrirGen;

    // ---- Grille : un employé par ligne, un jour par colonne (cartes colorées par type de créneau) ----
    auto *carteListe = new QFrame(racine);
    carteListe->setProperty("class", "carteFormEdt");
    auto *layListe = new QVBoxLayout(carteListe);
    layListe->setContentsMargins(8, 8, 8, 8);
    layListe->setSpacing(0);

    m_edtTableEmployes = new QTableWidget(carteListe);
    m_edtTableEmployes->setHorizontalHeader(new EnTeteJoursEdt(m_edtTableEmployes));
    // Colonnes : Employé | Poste (masquée, sert au filtre) | Lun … Sam | Heures | Statut | Actions
    m_edtTableEmployes->setColumnCount(11);
    m_edtTableEmployes->setHorizontalHeaderLabels({
        "Employé", "Poste", "Lun", "Mar", "Mer", "Jeu", "Ven", "Sam", "Heures", "Statut", "Actions"
    });
    auto *enteteTab = m_edtTableEmployes->horizontalHeader();
    enteteTab->setSectionResizeMode(QHeaderView::Fixed);
    enteteTab->setMinimumSectionSize(52);
    for (int c = 2; c <= 7; ++c) enteteTab->setSectionResizeMode(c, QHeaderView::Stretch);
    m_edtTableEmployes->setColumnWidth(0, 156);
    m_edtTableEmployes->setColumnWidth(1, 0);
    m_edtTableEmployes->setColumnWidth(8, 52);
    m_edtTableEmployes->setColumnWidth(9, 108);
    m_edtTableEmployes->setColumnWidth(10, 64);
    m_edtTableEmployes->setColumnHidden(1, true);
    m_edtTableEmployes->setColumnHidden(10, true);   // colonne Actions supprimée
    enteteTab->setFixedHeight(64);
    enteteTab->setDefaultAlignment(Qt::AlignCenter);
    enteteTab->setHighlightSections(false);
    enteteTab->setSectionsClickable(false);
    m_edtTableEmployes->setShowGrid(false);
    m_edtTableEmployes->setFrameShape(QFrame::NoFrame);
    m_edtTableEmployes->verticalHeader()->setVisible(false);
    m_edtTableEmployes->verticalHeader()->setDefaultSectionSize(64);
    m_edtTableEmployes->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_edtTableEmployes->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_edtTableEmployes->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_edtTableEmployes->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_edtTableEmployes->setStyleSheet(
        "QTableWidget{background:white;border:none;color:#16363A;font-size:12px;outline:0;}"
        "QTableWidget::item{border-bottom:1px solid #EAE2D5;padding:2px 4px;}"
        "QTableWidget::item:selected{background:#F3EDE3;color:#13878A;}"
        "QHeaderView{background:transparent;border:none;}"
        "QHeaderView::section{background:transparent;color:#4B6461;border:none;padding:0 6px;font-size:11px;font-weight:bold;}"
    );
    layListe->addWidget(m_edtTableEmployes, 1);

    // ---- Vue Semaine : calendrier heure par heure (créneaux, livraisons, entretiens) ----
    auto *carteCalSem = new QFrame(racine);
    carteCalSem->setProperty("class", "carteFormEdt");
    auto *layCalSem = new QVBoxLayout(carteCalSem);
    layCalSem->setContentsMargins(6, 8, 6, 6);
    layCalSem->setSpacing(6);
    m_edtCalendrier = new CalendrierSemaine(carteCalSem);
    m_edtCalendrier->setHeures(7, 21);
    layCalSem->addWidget(m_edtCalendrier, 1);
    // légende des couleurs (familles de postes)
    auto *layLegende = new QHBoxLayout();
    layLegende->setContentsMargins(10, 0, 10, 2);
    layLegende->setSpacing(16);
    const QList<QPair<QString, QString>> familles = {
        {"Production", "#13878A"}, {"Administration", "#0F6F74"}, {"Livraison", "#E2712B"},
        {"Technique", "#5AA29B"}, {"Entretien des machines", "#C2861E"}};
    for (const auto &f : familles) {
        auto *l = new QLabel(QString("<span style='color:%1;font-size:15px;'>&#9679;</span>&nbsp;%2").arg(f.second, f.first), carteCalSem);
        l->setStyleSheet("color:#4B6461;font-size:11px;font-weight:600;");
        layLegende->addWidget(l);
    }
    layLegende->addStretch(1);
    layCalSem->addLayout(layLegende);

    m_edtVues = new QStackedWidget(racine);
    m_edtVues->addWidget(carteCalSem);
    m_edtVues->addWidget(carteListe);
    layPrincipal->addWidget(m_edtVues, 1);
    for (int i = 0; i < 2; ++i)
        connect(m_edtBtnVue[i], &QPushButton::clicked, this, [this, i]() { m_edtVues->setCurrentIndex(i); });
    connect(m_edtFiltreEmploye, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() {
        remplirCalendrierEmploiTemps();
        filtrerEmploiTemps();
    });
    corps->addLayout(layPrincipal, 1);
    layRacine->addLayout(corps, 1);

    // ---- v49 : plus de bandeau ni de pied : comme les autres modules, titre à gauche et
    //      boutons d'action en haut à droite (Retour, Exporter, Confirmer, Envoyer) ----
    m_edtStatutEnvoi = new QLabel(entete);
    m_edtStatutEnvoi->setStyleSheet("color:#4B6461;font-size:12px;font-weight:600;");
    layTitres->addWidget(m_edtStatutEnvoi);
    m_edtResumeTotal = new QLabel("0 employé", entete);   // le total est dans la carte « Semaine affichée »
    m_edtResumeTotal->hide();

    auto *btnRetour = new QPushButton("Retour", entete);
    btnRetour->setObjectName("btnRetourEdt");
    btnRetour->setCursor(Qt::PointingHandCursor);
    btnRetour->setToolTip("Revenir à la liste des employés");
    connect(btnRetour, &QPushButton::clicked, this, [this]() { emit formulaireFerme(); });
    auto *btnExporterEdt = new QPushButton("Exporter", entete);
    btnExporterEdt->setObjectName("btnExporterEdt");
    btnExporterEdt->setCursor(Qt::PointingHandCursor);
    btnExporterEdt->setToolTip("Exporter les plannings affichés en PDF");
    connect(btnExporterEdt, &QPushButton::clicked, this, &EmployeInterface::exporterEmploisDuTempsPdf);
    m_edtBtnConfirmer = new QPushButton("Confirmer", entete);
    m_edtBtnConfirmer->setObjectName("btnConfirmerEdt");
    m_edtBtnConfirmer->setCursor(Qt::PointingHandCursor);
    m_edtBtnEnvoyerEmail = new QPushButton("Envoyer par e-mail", entete);
    m_edtBtnEnvoyerEmail->setObjectName("btnEnvoyerEdt");
    m_edtBtnEnvoyerEmail->setCursor(Qt::PointingHandCursor);
    for (QPushButton *b : {btnRetour, btnExporterEdt, m_edtBtnConfirmer, m_edtBtnEnvoyerEmail}) {
        b->setFixedHeight(Gabarit::HAUTEUR_BOUTON);
        layEntete->addWidget(b, 0, Qt::AlignVCenter);
    }

    
    connect(btnSemPrec, &QPushButton::clicked, this, [this]() {
        if (m_edtSemaineEdit) m_edtSemaineEdit->setDate(m_edtSemaineEdit->date().addDays(-7));
    });
    connect(btnSemSuiv, &QPushButton::clicked, this, [this]() {
        if (m_edtSemaineEdit) m_edtSemaineEdit->setDate(m_edtSemaineEdit->date().addDays(7));
    });
    connect(m_edtSemaineEdit, &QDateEdit::dateChanged, this, [this](const QDate &d) {
        const QDate lundi = Employe::lundiDeSemaine(d);
        if (d != lundi) {
            m_edtSemaineEdit->blockSignals(true);
            m_edtSemaineEdit->setDate(lundi);
            m_edtSemaineEdit->blockSignals(false);
        }
        rafraichirPageEmploiTemps();
    });
    connect(m_edtGenPoste, &QComboBox::currentTextChanged, this, [this]() { chargerCombosEmploiTemps(); });
    connect(m_edtBtnGenerer, &QPushButton::clicked, this, &EmployeInterface::genererEmploiTemps);
    connect(m_edtFiltreStatut, &QComboBox::currentTextChanged, this, &EmployeInterface::filtrerEmploiTemps);
    connect(m_edtFiltreRecherche, &QLineEdit::textChanged, this, &EmployeInterface::filtrerEmploiTemps);
    connect(m_edtTableEmployes, &QTableWidget::itemSelectionChanged, this, &EmployeInterface::mettreAJourBarreActionsEmploiTemps);
    connect(m_edtTableEmployes, &QTableWidget::cellDoubleClicked, this, [this](int row, int col) {
        auto *it = m_edtTableEmployes->item(row, 0);
        if (!it) return;
        const int idEmp = it->data(Qt::UserRole).toInt();
        if (col >= 2 && col <= 7 && m_estAdmin) {
            const QDate lundi = Employe::lundiDeSemaine(m_edtSemaineEdit ? m_edtSemaineEdit->date() : QDate::currentDate());
            const QDate jour = lundi.addDays(col - 2);
            CreneauEmploiTemps existant;
            bool trouve = false;
            for (const CreneauEmploiTemps &c : m_creneauxSemaine) {
                if (c.idEmploye == idEmp && c.jourDate == jour) { existant = c; trouve = true; break; }
            }
            editerCreneauDialog(idEmp, jour, trouve ? &existant : nullptr);
        }
    });
    connect(m_edtBtnConfirmer, &QPushButton::clicked, this, &EmployeInterface::confirmerSelectionOuPoste);
    connect(m_edtBtnEnvoyerEmail, &QPushButton::clicked, this, &EmployeInterface::envoyerEmailsSelectionOuPoste);

    connect(btnAujourdhui, &QPushButton::clicked, this, [this]() {
        if (m_edtSemaineEdit) m_edtSemaineEdit->setDate(Employe::lundiDeSemaine(QDate::currentDate()));
        synchroniserMiniCalendrier();
    });
    connect(m_edtMiniCal, &QCalendarWidget::clicked, this, [this](const QDate &d) {
        if (m_edtSemaineEdit) m_edtSemaineEdit->setDate(d);
        synchroniserMiniCalendrier();
    });
    for (int i = 0; i < 5; ++i) {
        connect(m_edtCatChecks[i], &QCheckBox::toggled, this, [this]() { remplirTableauEmploiTemps(); });
    }
    synchroniserMiniCalendrier();

    mettreAJourDroitsAdminEmploiTemps();
    return m_pageEmploiTempsWidget;
}

void EmployeInterface::mettreAJourDroitsAdminEmploiTemps()
{
    if (m_edtRoleBadge) {
        if (m_estAdmin) {
            m_edtRoleBadge->setText(QString("✓ Admin : %1").arg(m_utilisateurNom));
        } else {
            m_edtRoleBadge->setText(QString("%1 (%2)").arg(m_utilisateurNom, m_utilisateurPoste));
        }
    }
    if (m_edtBandeauConsultation) {
        m_edtBandeauConsultation->setVisible(!m_estAdmin);
    }
    if (m_pageEmploiTempsWidget)               // pas de liste des employés derrière : pas de « Retour »
        if (auto *retour = m_pageEmploiTempsWidget->findChild<QPushButton *>("btnRetourEdt")) retour->setVisible(m_estAdmin);
    if (m_edtBtnConfirmer) m_edtBtnConfirmer->setVisible(m_estAdmin);
    if (m_edtBtnEnvoyerEmail) m_edtBtnEnvoyerEmail->setVisible(m_estAdmin);
    const bool actif = m_estAdmin && !m_envoiEnCours;
    if (m_edtBtnGenerer) m_edtBtnGenerer->setEnabled(actif);
    if (m_edtGenBouton) {
        m_edtGenBouton->setVisible(m_estAdmin);
        if (!m_estAdmin) m_edtGenBouton->setChecked(false);
    }
    mettreAJourBarreActionsEmploiTemps();
}

void EmployeInterface::chargerCombosEmploiTemps()
{
    if (!m_edtGenEmploye) return;

    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return;

    const QString posteFiltre = m_edtGenPoste ? m_edtGenPoste->currentText() : QStringLiteral("Tous les postes");
    const int prevId = m_edtGenEmploye->currentData().toInt();

    m_edtGenEmploye->blockSignals(true);
    m_edtGenEmploye->clear();
    m_edtGenEmploye->addItem("Tous les employés du poste", -1);

    QSqlQuery q = Employe::listerPourChoix();
    if (q.isActive()) {
        while (q.next()) {
            const int id = q.value("ID_EMPLOYE").toInt();
            const QString nom = q.value("NOM").toString().trimmed();
            const QString prenom = q.value("PRENOM").toString().trimmed();
            const QString poste = q.value("POSTE").toString().trimmed();
            if (posteFiltre != "Tous les postes" && poste.compare(posteFiltre, Qt::CaseInsensitive) != 0)
                continue;
            m_edtGenEmploye->addItem(QString("%1 %2 · %3").arg(prenom, nom, poste), id);
        }
    }
    const int idx = m_edtGenEmploye->findData(prevId);
    m_edtGenEmploye->setCurrentIndex(idx >= 0 ? idx : 0);
    m_edtGenEmploye->blockSignals(false);
}

void EmployeInterface::remplirTableauEmploiTemps()
{
    if (!m_edtTableEmployes) return;

    const QList<ResumeEmployeSemaine> resumes = grouperParEmploye(m_creneauxSemaine);
    const QDate lundi = Employe::lundiDeSemaine(m_edtSemaineEdit ? m_edtSemaineEdit->date() : QDate::currentDate());

    // En-têtes des jours : la date réelle est lue par l'en-tête personnalisé (grand numéro du jour)
    static const char *joursCourts[6] = {"Lun", "Mar", "Mer", "Jeu", "Ven", "Sam"};
    for (int i = 0; i < 6; ++i) {
        auto *hi = new QTableWidgetItem(QString("%1\n%2").arg(QString::fromUtf8(joursCourts[i]), lundi.addDays(i).toString("dd/MM")));
        hi->setData(Qt::UserRole, lundi.addDays(i));
        m_edtTableEmployes->setHorizontalHeaderItem(2 + i, hi);
    }

    // Types de créneau décochés dans les filtres : leurs cartes sont masquées
    static const char *nomsCats[5] = {"Matin", "Après-midi", "Équipe Soir", "Journée complète", "Repos"};
    QSet<QString> masquees;
    for (int i = 0; i < 5; ++i) {
        if (m_edtCatChecks[i] && !m_edtCatChecks[i]->isChecked())
            masquees.insert(QString::fromUtf8(nomsCats[i]));
    }

    int nbAttente = 0;
    int nbConfirme = 0;
    double totalHeures = 0.0;

    m_edtTableEmployes->blockSignals(true);
    m_edtTableEmployes->setRowCount(0);

    for (const ResumeEmployeSemaine &r : resumes) {
        const int row = m_edtTableEmployes->rowCount();
        m_edtTableEmployes->insertRow(row);
        m_edtTableEmployes->setRowHeight(row, 64);

        if (r.statutGlobal == "ACCEPTE" || r.statutGlobal == "ENVOYE") nbConfirme++; else nbAttente++;
        totalHeures += r.totalHeures;

        // Col. 0 : employé (photo ronde + nom + poste) ; l'e-mail est conservé pour l'envoi
        const bool emailOk = emailEstValide(r.email);
        auto *itEmp = new QTableWidgetItem;
        itEmp->setData(Qt::UserRole + 3, r.nomComplet);   // texte de recherche (rien de dessiné derrière la photo)
        itEmp->setData(Qt::UserRole, r.idEmploye);
        itEmp->setData(Qt::UserRole + 1, r.statutGlobal);
        itEmp->setData(Qt::UserRole + 2, emailOk ? r.email : QString());
        itEmp->setToolTip(emailOk ? r.email : QStringLiteral("E-mail non renseigné : l'envoi par e-mail est impossible pour cet employé"));
        m_edtTableEmployes->setItem(row, 0, itEmp);
        m_edtTableEmployes->setCellWidget(row, 0, creerCelluleEmploye(r.idEmploye, r.nomComplet, r.poste, emailOk));

        // Col. 1 (masquée) : poste, utilisé par le filtre
        auto *itPoste = new QTableWidgetItem(r.poste);
        m_edtTableEmployes->setItem(row, 1, itPoste);

        // Col. 2 à 7 : Lun … Sam = cartes colorées de l'emploi du temps réel
        for (int i = 0; i < 6; ++i) {
            const QDate jour = lundi.addDays(i);
            const CreneauEmploiTemps *cr = nullptr;
            for (const CreneauEmploiTemps &c : r.creneaux) {
                if (c.jourDate == jour) { cr = &c; break; }
            }

            auto *itJour = new QTableWidgetItem;
            itJour->setForeground(Qt::transparent);   // texte conservé pour la recherche, la carte est dessinée par le widget
            const bool repos = cr && (cr->categorieTemps == QStringLiteral("Repos") || cr->heureDebut.isEmpty());

            if (!cr) {
                itJour->setData(Qt::UserRole + 3, QStringLiteral("—"));
                itJour->setToolTip(m_estAdmin ? QStringLiteral("Aucun créneau — double-clic pour en ajouter un") : QStringLiteral("Aucun créneau"));
            } else if (repos) {
                itJour->setData(Qt::UserRole + 3, QStringLiteral("Repos"));
                itJour->setToolTip(m_estAdmin ? QStringLiteral("Repos — double-clic pour modifier") : QStringLiteral("Repos"));
            } else {
                itJour->setData(Qt::UserRole + 3, QString("%1–%2 %3").arg(cr->heureDebut, cr->heureFin, cr->categorieTemps));
                QString tip = QString("%1 · %2 h").arg(cr->categorieTemps, QString::number(cr->heuresTotal, 'f', 1));
                if (!cr->tache.isEmpty()) tip += "\n" + cr->tache;
                if (m_estAdmin) tip += QStringLiteral("\nDouble-clic pour modifier");
                itJour->setToolTip(tip);
            }
            m_edtTableEmployes->setItem(row, 2 + i, itJour);

            const QString catEff = !cr ? QString() : (repos ? QStringLiteral("Repos") : cr->categorieTemps);
            m_edtTableEmployes->setCellWidget(row, 2 + i, creerCarteCreneau(cr, m_estAdmin, cr && masquees.contains(catEff)));
        }

        // Col. 8 : heures
        auto *itTotal = new QTableWidgetItem(QString("%1 h").arg(QString::number(r.totalHeures, 'f', 1)));
        itTotal->setTextAlignment(Qt::AlignCenter);
        itTotal->setFont(QFont("DS Manrope", 9, QFont::Bold));
        itTotal->setForeground(QColor("#0F6F74"));
        m_edtTableEmployes->setItem(row, 8, itTotal);

        // Col. 9 : statut
        QString sTexte, sBg, sTx, sBd;
        if (r.statutGlobal == "ACCEPTE") {
            sTexte = "●  Confirmé"; sBg = "#E2EEE4"; sTx = "#3F7A58"; sBd = "#E2EEE4";
        } else if (r.statutGlobal == "ENVOYE") {
            sTexte = "●  Envoyé"; sBg = "#E4EFEA"; sTx = "#13878A"; sBd = "#C4ECE2";
        } else if (r.statutGlobal == "REFUSE") {
            sTexte = "●  Refusé"; sBg = "#F6E1DA"; sTx = "#B4432F"; sBd = "#F6E1DA";
        } else {
            sTexte = "●  En attente"; sBg = "#FBEADB"; sTx = "#B9561A"; sBd = "#F4C29F";
        }
        m_edtTableEmployes->setCellWidget(row, 9, creerBadgeCapsule(sTexte, sBg, sTx, sBd));
        auto *itStat = new QTableWidgetItem;
        itStat->setData(Qt::UserRole + 3, sTexte.remove("●").trimmed());
        itStat->setForeground(Qt::transparent);
        m_edtTableEmployes->setItem(row, 9, itStat);

    }

    m_edtTableEmployes->blockSignals(false);

    // Carte résumé de la colonne gauche
    if (m_edtResumeNb) m_edtResumeNb->setText(resumes.size() > 1 ? QString("%1 employés").arg(resumes.size()) : QString("%1 employé").arg(resumes.size()));
    if (m_edtResumeHeures) m_edtResumeHeures->setText(QString("%1 h planifiées").arg(QString::number(totalHeures, 'f', 1)));
    if (m_edtResumeAttente) m_edtResumeAttente->setText(QString("%1 en attente").arg(nbAttente));
    if (m_edtResumeOk) m_edtResumeOk->setText(nbConfirme > 1 ? QString("%1 confirmés").arg(nbConfirme) : QString("%1 confirmé").arg(nbConfirme));

    // liste « un seul employé » : les employés qui ont un planning cette semaine (le choix est gardé)
    if (m_edtFiltreEmploye) {
        const int choisi = m_edtFiltreEmploye->currentData().toInt();
        const QSignalBlocker b(m_edtFiltreEmploye);
        m_edtFiltreEmploye->clear();
        m_edtFiltreEmploye->addItem("Tous les employés", -1);
        QList<ResumeEmployeSemaine> tries = resumes;
        std::sort(tries.begin(), tries.end(), [](const ResumeEmployeSemaine &a, const ResumeEmployeSemaine &b) {
            return a.nomComplet.localeAwareCompare(b.nomComplet) < 0;
        });
        for (const ResumeEmployeSemaine &r : tries) m_edtFiltreEmploye->addItem(r.nomComplet, r.idEmploye);
        const int idx = m_edtFiltreEmploye->findData(choisi);
        m_edtFiltreEmploye->setCurrentIndex(idx < 0 ? 0 : idx);
    }
    remplirCalendrierEmploiTemps();

    filtrerEmploiTemps();
}

void EmployeInterface::synchroniserMiniCalendrier()
{
    if (!m_edtMiniCal) return;
    const QDate lundi = Employe::lundiDeSemaine(m_edtSemaineEdit ? m_edtSemaineEdit->date() : QDate::currentDate());

    const QSignalBlocker blocage(m_edtMiniCal);
    m_edtMiniCal->setCurrentPage(lundi.year(), lundi.month());
    m_edtMiniCal->setSelectedDate(lundi);
    m_edtMiniCal->setDateTextFormat(QDate(), QTextCharFormat());   // efface les anciens surlignages

    QTextCharFormat fSemaine;
    fSemaine.setBackground(ModeSombre::actif() ? QColor("#1F5257") : QColor("#E4EFEA"));
    fSemaine.setForeground(ModeSombre::texte(QColor("#0F6F74")));
    fSemaine.setFontWeight(QFont::Bold);
    m_edtMiniCal->setHeaderTextFormat(fSemaine);
    fSemaine.setFontWeight(QFont::DemiBold);
    for (int i = 0; i < 7; ++i) m_edtMiniCal->setDateTextFormat(lundi.addDays(i), fSemaine);

    QTextCharFormat fAuj = fSemaine;
    fAuj.setForeground(QColor("#E2712B"));
    fAuj.setFontWeight(QFont::Bold);
    const QDate aujourdhui = QDate::currentDate();
    if (aujourdhui < lundi || aujourdhui > lundi.addDays(6)) fAuj.clearBackground();
    m_edtMiniCal->setDateTextFormat(aujourdhui, fAuj);
}

void EmployeInterface::filtrerEmploiTemps()
{
    if (!m_edtTableEmployes) return;

    const QString filtrePoste = m_edtFiltrePoste ? m_edtFiltrePoste->currentText() : QStringLiteral("Tous les postes");
    const QString filtreStatut = m_edtFiltreStatut ? m_edtFiltreStatut->currentText() : QStringLiteral("Tous les statuts");
    const QString recherche = m_edtFiltreRecherche ? m_edtFiltreRecherche->text().trimmed().toLower() : QString();

    for (int r = 0; r < m_edtTableEmployes->rowCount(); ++r) {
        auto texteItem = [this, r](int c) -> QString {
            auto *it = m_edtTableEmployes->item(r, c);
            if (!it) return QString();
            const QString t = it->data(Qt::UserRole + 3).toString();
            return t.isEmpty() ? it->text() : t;
        };
        const QString nomStr = texteItem(0);
        const QString posteStr = texteItem(1);
        const QString mailStr = m_edtTableEmployes->item(r, 0) ? m_edtTableEmployes->item(r, 0)->data(Qt::UserRole + 2).toString() : QString();
        QString classStr;
        for (int c = 2; c <= 7; ++c) {
            classStr += texteItem(c) + " ";
        }
        const QString statStr = texteItem(9);

        bool visible = true;
        if (filtrePoste != "Tous les postes" && posteStr.compare(filtrePoste, Qt::CaseInsensitive) != 0)
            visible = false;
        if (visible && filtreStatut != "Tous les statuts") {
            if (!statStr.contains(filtreStatut, Qt::CaseInsensitive))
                visible = false;
        }
        if (visible && !recherche.isEmpty()) {
            const QString all = (nomStr + " " + posteStr + " " + mailStr + " " + classStr + " " + statStr).toLower();
            if (!all.contains(recherche))
                visible = false;
        }
        const int seul = m_edtFiltreEmploye ? m_edtFiltreEmploye->currentData().toInt() : -1;
        if (visible && seul > 0 && m_edtTableEmployes->item(r, 0)
            && m_edtTableEmployes->item(r, 0)->data(Qt::UserRole).toInt() != seul)
            visible = false;
        m_edtTableEmployes->setRowHidden(r, !visible);
    }

    mettreAJourBarreActionsEmploiTemps();
}

// -----------------------------------------------------------------------------
// Vue « Semaine » : le planning de tous les employés (ou d'un seul), heure par heure.
//  - créneaux de l'emploi du temps, regroupés quand plusieurs personnes du même service ont les mêmes heures
//  - livraisons de la semaine (COMMANDE + LIVRER), sur le livreur
//  - entretiens des machines : ceux confiés à un technicien (demandes acceptées) et ceux du planning d'entretien
// -----------------------------------------------------------------------------
namespace {
QPair<QString, QColor> familleDuPoste(const QString &poste)
{
    const QString p = poste.toLower();
    auto a = [&p](std::initializer_list<const char *> mots) {
        for (const char *m : mots) if (p.contains(QString::fromUtf8(m))) return true;
        return false;
    };
    if (a({"livr", "chauffeur", "transport"})) return {QStringLiteral("Livraison"), QColor("#E2712B")};
    if (a({"techni", "mécan", "mecan", "maint", "électr", "electr", "répar", "repar"})) return {QStringLiteral("Technique"), QColor("#5AA29B")};
    if (a({"admin", "secr", "compta", "rh", "ressources", "gérant", "gerant", "direct", "commerc", "respons", "manager", "chef", "caiss", "vente"}))
        return {QStringLiteral("Administration"), QColor("#0F6F74")};
    return {QStringLiteral("Production"), QColor("#13878A")};
}

QString initialesDe(const QString &nom)
{
    const QStringList m = nom.split(' ', Qt::SkipEmptyParts);
    if (m.isEmpty()) return QStringLiteral("?");
    if (m.size() == 1) return m.first().left(2);
    return QString(m.first().at(0)) + QString(m.last().at(0));
}
} // namespace

void EmployeInterface::remplirCalendrierEmploiTemps()
{
    if (!m_edtCalendrier) return;
    const QDate lundi = Employe::lundiDeSemaine(m_edtSemaineEdit ? m_edtSemaineEdit->date() : QDate::currentDate());
    const QDate samedi = lundi.addDays(5);
    const int seul = m_edtFiltreEmploye ? m_edtFiltreEmploye->currentData().toInt() : -1;

    static const char *nomsCats[5] = {"Matin", "Après-midi", "Équipe Soir", "Journée complète", "Repos"};
    QSet<QString> masquees;
    for (int i = 0; i < 5; ++i)
        if (m_edtCatChecks[i] && !m_edtCatChecks[i]->isChecked()) masquees.insert(QString::fromUtf8(nomsCats[i]));

    QMap<int, QString> noms;   // id -> nom (pour livraisons et entretiens)
    for (const CreneauEmploiTemps &c : m_creneauxSemaine) noms[c.idEmploye] = c.nomComplet;

    QList<EvenementCalendrier> ev;

    // 1) créneaux
    struct Groupe { QDate jour; QTime de, a; QString famille; QColor couleur; QString categorie; QList<int> idx; };
    QList<Groupe> groupes;
    for (int i = 0; i < m_creneauxSemaine.size(); ++i) {
        const CreneauEmploiTemps &c = m_creneauxSemaine.at(i);
        if (seul > 0 && c.idEmploye != seul) continue;
        if (c.jourDate < lundi || c.jourDate > samedi) continue;
        const bool repos = c.categorieTemps == QStringLiteral("Repos") || c.heureDebut.isEmpty();
        if (masquees.contains(repos ? QStringLiteral("Repos") : c.categorieTemps)) continue;
        if (repos && seul <= 0) continue;   // vue de tout le monde : les repos chargeraient la bande du haut
        const auto fam = familleDuPoste(c.poste);
        const QTime de = QTime::fromString(c.heureDebut, "HH:mm"), a = QTime::fromString(c.heureFin, "HH:mm");
        if (seul > 0) {
            Groupe g{c.jourDate, repos ? QTime() : de, repos ? QTime() : a, fam.first, fam.second, c.categorieTemps, {i}};
            groupes << g;
            continue;
        }
        // vue de tout le monde : un bloc par service et par jour (de la première arrivée au dernier départ)
        bool place = false;
        for (Groupe &g : groupes) {
            if (g.jour == c.jourDate && g.famille == fam.first) {
                g.idx << i;
                if (de < g.de) g.de = de;
                if (a > g.a) g.a = a;
                place = true;
                break;
            }
        }
        if (!place) groupes << Groupe{c.jourDate, de, a, fam.first, fam.second, c.categorieTemps, {i}};
    }
    for (const Groupe &g : groupes) {
        EvenementCalendrier e;
        e.jour = g.jour;
        e.debut = g.de;
        e.fin = g.a;
        e.couleur = g.couleur;
        QVariantList ids;
        QStringList lignes;
        for (int i : g.idx) {
            const CreneauEmploiTemps &c = m_creneauxSemaine.at(i);
            e.initiales << initialesDe(c.nomComplet);
            ids << i;
            lignes << QString("%1 · %2 · %3 – %4%5").arg(c.nomComplet, c.poste, c.heureDebut, c.heureFin,
                                                       c.tache.isEmpty() ? QString() : " · " + c.tache);
        }
        const CreneauEmploiTemps &premier = m_creneauxSemaine.at(g.idx.first());
        if (seul > 0) {
            e.titre = !g.de.isValid() ? QStringLiteral("Repos") : (premier.tache.isEmpty() ? premier.categorieTemps : premier.tache);
            e.detail = premier.poste;
            e.initiales.clear();
            if (!g.de.isValid()) e.couleur = QColor("#9DB5B1");
        } else {
            e.titre = g.famille;
            e.detail = g.idx.size() == 1 ? premier.nomComplet
                                         : (g.idx.size() == 2 ? premier.nomComplet.section(' ', 0, 0) + " et "
                                                                    + m_creneauxSemaine.at(g.idx.at(1)).nomComplet.section(' ', 0, 0)
                                                              : QString("%1 employés").arg(g.idx.size()));
        }
        e.infobulle = QString("%1 · %2\n%3").arg(g.famille, g.de.isValid() ? g.de.toString("HH:mm") + " – " + g.a.toString("HH:mm") : QStringLiteral("Repos"),
                                                  lignes.join("\n"));
        if (m_estAdmin) e.infobulle += QStringLiteral("\nClic : modifier");
        e.donnee = QVariantMap{{"type", "creneau"}, {"ids", ids}};
        ev << e;
    }

    // 2) livraisons de la semaine (sur le livreur)
    {
        QSqlQuery q;
        q.prepare("SELECT C.ID, C.DATE_LIVRAISON, L.ID_EMPLOYE, C.ADRESSE, C.STATUT_LIVRAISON FROM COMMANDE C "
                  "JOIN LIVRER L ON L.ID_COMMANDE = C.ID "
                  "WHERE TRUNC(C.DATE_LIVRAISON) BETWEEN TO_DATE(:d, 'YYYY-MM-DD') AND TO_DATE(:f, 'YYYY-MM-DD')");
        q.bindValue(":d", lundi.toString(Qt::ISODate));
        q.bindValue(":f", samedi.toString(Qt::ISODate));
        if (q.exec()) {
            while (q.next()) {
                const int idLivreur = q.value(2).toInt();
                if (seul > 0 && idLivreur != seul) continue;
                EvenementCalendrier e;
                e.jour = q.value(1).toDate();
                e.titre = QString("Livraison %1").arg(q.value(0).toString());
                e.detail = noms.value(idLivreur, QString("Livreur %1").arg(Identifiant::formater("EMP", idLivreur)));
                e.couleur = QColor("#E2712B");
                e.initiales << initialesDe(e.detail);
                e.infobulle = QString("%1\nLivreur : %2\n%3%4").arg(e.titre, e.detail, q.value(3).toString(),
                                                                     q.value(4).toString().isEmpty() ? QString() : "\n" + q.value(4).toString());
                e.donnee = QVariantMap{{"type", "livraison"}};
                ev << e;
            }
        }
    }

    // 3) entretiens confiés à un technicien (demandes acceptées et planifiées par l'IA)
    QSet<int> machinesAvecTechnicien;
    for (const DemandeEntretien &d : DemandeEntretien::lister()) {
        if (d.statut != QStringLiteral("Planifiée") || !d.jour.isValid() || d.jour < lundi || d.jour > samedi) continue;
        machinesAvecTechnicien.insert(d.idEquipement);
        if (seul > 0 && d.idTechnicien != seul) continue;
        EvenementCalendrier e;
        e.jour = d.jour;
        e.debut = d.debut;
        e.fin = d.fin;
        e.titre = QString("Entretien · %1").arg(d.machine);
        e.detail = d.technicien;
        e.couleur = QColor("#C2861E");
        e.initiales << initialesDe(d.technicien);
        e.infobulle = QString("Entretien de %1 (%2)\nTechnicien : %3\nPourquoi : %4\nDemandé par %5")
                          .arg(d.machine, Identifiant::formater("EQP", d.idEquipement), d.technicien, d.description, d.demandeur);
        e.donnee = QVariantMap{{"type", "entretien"}};
        ev << e;
    }
    // 4) entretiens du planning d'entretien (journée, sans technicien attitré) : vue de tout le monde
    if (seul <= 0) {
        QMap<int, QString> machines;
        QSqlQuery q;
        if (q.exec("SELECT ID_EQUIPEMENT, NOM FROM EQUIPEMENT"))
            while (q.next()) machines[q.value(0).toInt()] = q.value(1).toString();
        for (const Planning &pl : Planning::lister(lundi, samedi)) {
            if (pl.fait() || machinesAvecTechnicien.contains(pl.idEquipement())) continue;
            EvenementCalendrier e;
            e.jour = pl.datePrevue();
            e.titre = QString("Entretien · %1").arg(machines.value(pl.idEquipement(), Identifiant::formater("EQP", pl.idEquipement())));
            e.couleur = QColor("#C2861E");
            e.infobulle = e.titre + QStringLiteral("\nPrévu au planning d'entretien des équipements");
            e.donnee = QVariantMap{{"type", "entretien"}};
            ev << e;
        }
    }

    m_edtCalendrier->setSemaine(lundi, 6);
    m_edtCalendrier->setModeListe(seul <= 0);   // toute l'équipe : une carte par service ; un employé : heure par heure
    m_edtCalendrier->setEvenements(ev);

    // clic sur un créneau : le modifier (administrateur) ; plusieurs personnes : on choisit dans un menu
    m_edtCalendrier->clicEvenement = [this](const EvenementCalendrier &e) {
        const QVariantMap m = e.donnee.toMap();
        if (m.value("type").toString() != QStringLiteral("creneau") || !m_estAdmin) return;
        const QVariantList ids = m.value("ids").toList();
        auto editer = [this](int i) {
            if (i < 0 || i >= m_creneauxSemaine.size()) return;
            const CreneauEmploiTemps c = m_creneauxSemaine.at(i);
            editerCreneauDialog(c.idEmploye, c.jourDate, &c);
        };
        if (ids.size() == 1) { editer(ids.first().toInt()); return; }
        QMenu menu(m_edtCalendrier);
        menu.setStyleSheet("QMenu{background:white;border:1px solid #DCD2C1;border-radius:10px;padding:6px;}"
                           "QMenu::item{padding:7px 18px;border-radius:7px;color:#16363A;}"
                           "QMenu::item:selected{background:#F3EDE3;color:#13878A;}");
        for (const QVariant &v : ids) {
            const int i = v.toInt();
            if (i < 0 || i >= m_creneauxSemaine.size()) continue;
            QAction *a = menu.addAction(QString("Modifier : %1").arg(m_creneauxSemaine.at(i).nomComplet));
            connect(a, &QAction::triggered, this, [editer, i]() { editer(i); });
        }
        menu.exec(QCursor::pos());
    };
    // double-clic sur une case vide : ajouter un créneau à l'employé choisi
    m_edtCalendrier->doubleClicVide = [this](const QDate &jour, const QTime &) {
        const int id = m_edtFiltreEmploye ? m_edtFiltreEmploye->currentData().toInt() : -1;
        if (!m_estAdmin || id <= 0) return;
        for (const CreneauEmploiTemps &c : m_creneauxSemaine)
            if (c.idEmploye == id && c.jourDate == jour) { const CreneauEmploiTemps copie = c; editerCreneauDialog(id, jour, &copie); return; }
        editerCreneauDialog(id, jour, nullptr);
    };
}

void EmployeInterface::mettreAJourBarreActionsEmploiTemps()
{
    if (!m_edtTableEmployes) return;

    QList<int> lignesSelectionnees;
    for (const QModelIndex &idx : m_edtTableEmployes->selectionModel()->selectedRows()) {
        if (!m_edtTableEmployes->isRowHidden(idx.row()))
            lignesSelectionnees.append(idx.row());
    }

    QList<int> lignesCibles = lignesSelectionnees;
    if (lignesCibles.isEmpty()) {
        for (int r = 0; r < m_edtTableEmployes->rowCount(); ++r) {
            if (!m_edtTableEmployes->isRowHidden(r))
                lignesCibles.append(r);
        }
    }

    int nbAttente = 0;
    int nbPretMail = 0;
    int nbTotalVisibles = 0;

    for (int r = 0; r < m_edtTableEmployes->rowCount(); ++r) {
        if (!m_edtTableEmployes->isRowHidden(r)) nbTotalVisibles++;
    }

    for (int r : lignesCibles) {
        auto *it = m_edtTableEmployes->item(r, 0);
        const QString st = it ? it->data(Qt::UserRole + 1).toString() : QString();
        const QString mail = it ? it->data(Qt::UserRole + 2).toString() : QString();
        if (st == "EN_ATTENTE" || st == "REFUSE") nbAttente++;
        if ((st == "ACCEPTE" || st == "ENVOYE") && emailEstValide(mail)) nbPretMail++;
    }

    if (m_edtResumeTotal) {
        m_edtResumeTotal->setText(QString("%1 employé(s)").arg(nbTotalVisibles));
    }

    if (m_edtBtnConfirmer) {
        m_edtBtnConfirmer->setEnabled(m_estAdmin && !m_envoiEnCours && nbAttente > 0);
        m_edtBtnConfirmer->setText(nbAttente > 0 ? QString("Confirmer (%1)").arg(nbAttente) : QString("Confirmer"));
    }

    if (m_edtBtnEnvoyerEmail) {
        m_edtBtnEnvoyerEmail->setEnabled(m_estAdmin && !m_envoiEnCours && nbPretMail > 0);
        m_edtBtnEnvoyerEmail->setText(nbPretMail > 0 ? QString("Envoyer par e-mail (%1)").arg(nbPretMail) : QString("Envoyer par e-mail"));
        m_edtBtnEnvoyerEmail->setToolTip(nbPretMail > 0
                                         ? "Envoie chaque planning confirmé à l'adresse e-mail de l'employé"
                                         : "Confirmez d'abord un planning (avec e-mail valide) avant l'envoi");
    }

    if (m_edtStatutEnvoi && !m_envoiEnCours) {
        if (lignesCibles.isEmpty()) {
            m_edtStatutEnvoi->setText("Aucun planning pour cette semaine");
        } else if (!lignesSelectionnees.isEmpty()) {
            m_edtStatutEnvoi->setText(QString("%1 sélectionné(s) · %2 en attente · %3 prêt(s)")
                                          .arg(lignesSelectionnees.size()).arg(nbAttente).arg(nbPretMail));
        } else {
            const QString poste = m_edtFiltrePoste ? m_edtFiltrePoste->currentText() : QStringLiteral("Tous les postes");
            m_edtStatutEnvoi->setText(QString("%1 · %2 en attente · %3 prêt(s) à envoyer")
                                          .arg(poste).arg(nbAttente).arg(nbPretMail));
        }
    }
}

void EmployeInterface::rafraichirPageEmploiTemps()
{
    QSqlDatabase db = QSqlDatabase::database();

    const QDate lundi = Employe::lundiDeSemaine(m_edtSemaineEdit ? m_edtSemaineEdit->date() : QDate::currentDate());
    const QDate samedi = lundi.addDays(5);
    if (m_edtSemaineBadge) {
        m_edtSemaineBadge->setText(QString("Semaine : %1 → %2").arg(lundi.toString("dd/MM"), samedi.toString("dd/MM/yyyy")));
    }
    if (m_edtSemaineLabel) {
        const QLocale fr(QLocale::French);
        QString txt;
        if (lundi.year() != samedi.year())
            txt = QString("%1 – %2").arg(fr.toString(lundi, "d MMM yyyy"), fr.toString(samedi, "d MMM yyyy"));
        else if (lundi.month() != samedi.month())
            txt = QString("%1 – %2").arg(fr.toString(lundi, "d MMM"), fr.toString(samedi, "d MMM yyyy"));
        else
            txt = QString("%1 – %2").arg(lundi.day()).arg(fr.toString(samedi, "d MMMM yyyy"));
        m_edtSemaineLabel->setText(txt);
    }
    synchroniserMiniCalendrier();
    if (!db.isOpen()) return;

    QString err;
    m_creneauxSemaine = Employe::listerEmploiTempsSemaine(lundi, &err);

    chargerCombosEmploiTemps();
    remplirTableauEmploiTemps();
    mettreAJourDroitsAdminEmploiTemps();
}

void EmployeInterface::genererEmploiTemps()
{
    if (!m_estAdmin) {
        afficherAvertissement(m_parent, "Accès Administrateur requis",
                              "Seul un administrateur peut générer les plannings.");
        return;
    }

    const QDate lundi = Employe::lundiDeSemaine(m_edtSemaineEdit ? m_edtSemaineEdit->date() : QDate::currentDate());
    const QString posteCible = m_edtGenPoste ? m_edtGenPoste->currentText() : QStringLiteral("Tous les postes");
    const int idEmployeCible = (m_edtGenEmploye && m_edtGenEmploye->currentIndex() > 0) ? m_edtGenEmploye->currentData().toInt() : -1;
    const QString mode = m_edtGenMode ? m_edtGenMode->currentText() : QStringLiteral("Classement automatique par poste");

    QString hDeb = m_edtGenDebut ? m_edtGenDebut->time().toString("HH:mm") : QStringLiteral("08:00");
    QString hFin = m_edtGenFin ? m_edtGenFin->time().toString("HH:mm") : QStringLiteral("16:00");
    if (mode == "Personnalisé" && Employe::calculerDureeHeures(hDeb, hFin) <= 0.0) {
        afficherAvertissement(m_parent, "Horaires invalides", "L'heure de fin doit être postérieure à l'heure de début.");
        return;
    }

    // Jours travaillés par défaut : Lun–Ven (le samedi reste en repos) ; chaque jour se modifie ensuite dans le tableau
    const QList<int> joursActifs = {1, 2, 3, 4, 5};

    if (Employe::semaineContientEmplois(lundi, posteCible, idEmployeCible)) {
        if (!confirmerSuppression(m_parent, "Remplacer les plannings existants ?",
                                  QString("Des plannings existent déjà pour cette sélection sur la semaine du <b>%1</b>.<br><br>"
                                          "Voulez-vous les régénérer ? (Le statut repassera en <b>En attente</b>)")
                                      .arg(lundi.toString("dd/MM/yyyy")))) {
            return;
        }
    }

    int nbCrees = 0;
    QString erreur;
    const QString tache;  // affectation automatique selon le poste
    if (Employe::genererEmploiTempsSemaine(lundi, posteCible, idEmployeCible, mode, hDeb, hFin, joursActifs, tache,
                                           m_utilisateurNom, &nbCrees, &erreur)) {
        afficherSucces(m_parent, "Planning généré",
                       QString("%1 créneau(x) ont été générés et classés pour la semaine du %2.\n\n"
                               "Cliquez sur « Confirmer » en bas à droite pour valider avant l'envoi par e-mail.")
                           .arg(nbCrees)
                           .arg(lundi.toString("dd/MM/yyyy")));
        rafraichirPageEmploiTemps();
    } else {
        afficherErreur(m_parent, "Échec de génération", "Impossible de générer les plannings.", erreur);
    }
}

void EmployeInterface::editerCreneauDialog(int idEmploye, const QDate &jourDate, const CreneauEmploiTemps *existant)
{
    if (!m_estAdmin) {
        afficherAvertissement(m_parent, "Accès Administrateur requis",
                              "Seul un administrateur peut modifier un créneau de planning.");
        return;
    }

    Employe emp;
    emp.chargerParId(idEmploye);

    QDialog dlg(m_parent);
    dlg.setWindowTitle(QString("Modifier le créneau — %1 %2").arg(emp.getPrenom(), emp.getNom()));
    dlg.setMinimumWidth(420);
    dlg.setStyleSheet("QDialog { background: #FAF6EF; font-family: 'DS Manrope'; } QLabel { color: #16363A; font-size: 12px; font-weight: 600; }");

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(18, 16, 18, 16);
    lay->setSpacing(12);

    auto *lblTitre = new QLabel(QString("%1 %2 · %3 (%4)")
                                    .arg(emp.getPrenom(), emp.getNom(),
                                         Employe::joursSemaineDisponibles().value(qBound(0, jourDate.dayOfWeek() - 1, 5)),
                                         jourDate.toString("dd/MM/yyyy")), &dlg);
    lblTitre->setStyleSheet("color: #13878A; font-size: 14px; font-weight: bold;");
    lay->addWidget(lblTitre);

    auto *form = new QFormLayout();
    form->setSpacing(10);

    auto *cbCat = new QComboBox(&dlg);
    cbCat->addItems(Employe::categoriesTempsDisponibles());
    styleCombo(cbCat);
    if (existant) {
        const int idx = cbCat->findText(existant->categorieTemps);
        if (idx >= 0) cbCat->setCurrentIndex(idx);
    }

    auto *tDeb = new QTimeEdit(existant && !existant->heureDebut.isEmpty() ? QTime::fromString(existant->heureDebut, "HH:mm") : QTime(8, 0), &dlg);
    tDeb->setDisplayFormat("HH:mm");
    auto *tFin = new QTimeEdit(existant && !existant->heureFin.isEmpty() ? QTime::fromString(existant->heureFin, "HH:mm") : QTime(16, 0), &dlg);
    tFin->setDisplayFormat("HH:mm");
    const QString stTime = "QTimeEdit { background: #FFFDF8; border: 1px solid #EAE2D5; border-radius: 8px; padding: 4px 10px; color: #16363A; min-height: 30px; font-weight: 600; }";
    tDeb->setStyleSheet(stTime);
    tFin->setStyleSheet(stTime);

    auto *edTache = new QLineEdit(existant ? existant->tache : QString("Service %1").arg(emp.getPoste()), &dlg);
    edTache->setStyleSheet("QLineEdit { background: #FFFDF8; border: 1px solid #EAE2D5; border-radius: 8px; padding: 6px 10px; color: #16363A; }");

    auto syncCat = [cbCat, tDeb, tFin]() {
        const QString c = cbCat->currentText();
        const bool repos = (c == "Repos");
        tDeb->setEnabled(!repos);
        tFin->setEnabled(!repos);
        if (c == "Matin") { tDeb->setTime(QTime(8, 0)); tFin->setTime(QTime(12, 0)); }
        else if (c == "Après-midi") { tDeb->setTime(QTime(13, 0)); tFin->setTime(QTime(17, 0)); }
        else if (c == "Journée complète") { tDeb->setTime(QTime(8, 0)); tFin->setTime(QTime(16, 0)); }
        else if (c == "Équipe Soir") { tDeb->setTime(QTime(14, 0)); tFin->setTime(QTime(20, 0)); }
    };
    connect(cbCat, &QComboBox::currentTextChanged, &dlg, syncCat);
    if (!existant) syncCat();
    else {
        const bool repos = (existant->categorieTemps == "Repos");
        tDeb->setEnabled(!repos);
        tFin->setEnabled(!repos);
    }

    form->addRow("Classement horaire :", cbCat);
    form->addRow("Heure de début :", tDeb);
    form->addRow("Heure de fin :", tFin);
    form->addRow("Tâche / Affectation :", edTache);
    lay->addLayout(form);

    auto *note = new QLabel("ℹ  Toute modification repasse le planning en attente de confirmation.", &dlg);
    note->setWordWrap(true);
    note->setStyleSheet("color: #B9561A; font-size: 11px; font-weight: 500;");
    lay->addWidget(note);

    auto *rowBtn = new QHBoxLayout();
    rowBtn->addStretch();
    auto *btnAnn = new QPushButton("Annuler", &dlg);
    btnAnn->setCursor(Qt::PointingHandCursor);
    btnAnn->setStyleSheet("QPushButton { background: #F3EDE3; color: #16363A; border: none; border-radius: 8px; padding: 6px 16px; font-weight: 600; }");
    auto *btnOk = new QPushButton("Enregistrer", &dlg);
    btnOk->setCursor(Qt::PointingHandCursor);
    btnOk->setStyleSheet("QPushButton { background: #13878A; color: #FFFDF8; border: none; border-radius: 8px; padding: 6px 18px; font-weight: bold; }");
    rowBtn->addWidget(btnAnn);
    rowBtn->addWidget(btnOk);
    lay->addLayout(rowBtn);

    connect(btnAnn, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(btnOk, &QPushButton::clicked, &dlg, [&]() {
        const QString cat = cbCat->currentText();
        if (cat != "Repos" && tFin->time() <= tDeb->time()) {
            afficherAvertissement(&dlg, "Horaires invalides", "L'heure de fin doit être postérieure à l'heure de début.");
            return;
        }
        CreneauEmploiTemps c;
        c.id = existant ? existant->id : 0;
        c.idEmploye = idEmploye;
        c.poste = emp.getPoste();
        c.semaineDebut = Employe::lundiDeSemaine(jourDate);
        c.jourDate = jourDate;
        c.jourSemaine = Employe::joursSemaineDisponibles().value(qBound(0, jourDate.dayOfWeek() - 1, 5));
        c.categorieTemps = cat;
        c.heureDebut = (cat == "Repos") ? QString() : tDeb->time().toString("HH:mm");
        c.heureFin = (cat == "Repos") ? QString() : tFin->time().toString("HH:mm");
        c.tache = edTache->text().trimmed();
        c.generePar = m_utilisateurNom;

        QString err;
        if (!Employe::sauvegarderCreneau(c, &err)) {
            afficherErreur(&dlg, "Erreur de sauvegarde", "Impossible d'enregistrer ce créneau.", err);
            return;
        }
        dlg.accept();
    });

    if (dlg.exec() == QDialog::Accepted) {
        rafraichirPageEmploiTemps();
    }
}

void EmployeInterface::confirmerSelectionOuPoste()
{
    if (!m_estAdmin) {
        afficherAvertissement(m_parent, "Accès Administrateur requis",
                              "Seul un administrateur peut confirmer les plannings.");
        return;
    }
    if (!m_edtTableEmployes) return;

    const QDate lundi = Employe::lundiDeSemaine(m_edtSemaineEdit ? m_edtSemaineEdit->date() : QDate::currentDate());
    QList<int> lignes;
    for (const QModelIndex &idx : m_edtTableEmployes->selectionModel()->selectedRows()) {
        if (!m_edtTableEmployes->isRowHidden(idx.row()))
            lignes.append(idx.row());
    }
    if (lignes.isEmpty()) {
        for (int r = 0; r < m_edtTableEmployes->rowCount(); ++r) {
            if (!m_edtTableEmployes->isRowHidden(r))
                lignes.append(r);
        }
    }

    int nbConfirmes = 0;
    QString err;
    for (int r : lignes) {
        auto *it = m_edtTableEmployes->item(r, 0);
        if (!it) continue;
        const QString st = it->data(Qt::UserRole + 1).toString();
        if (st == "EN_ATTENTE" || st == "REFUSE") {
            if (Employe::accepterEmploiEmploye(it->data(Qt::UserRole).toInt(), lundi, m_utilisateurNom, &err)) {
                nbConfirmes++;
            }
        }
    }

    if (!err.isEmpty()) {
        afficherErreur(m_parent, "Erreur de sauvegarde", "Impossible de confirmer les plannings.", err);
        return;
    }
    if (nbConfirmes == 0) {
        afficherInformation(m_parent, "Aucune confirmation en attente",
                            "Tous les plannings ciblés sont déjà confirmés.");
    } else {
        afficherSucces(m_parent, "Confirmation réussie",
                       QString("%1 emploi(s) du temps confirmé(s) par l'administrateur.\n"
                               "Vous pouvez maintenant cliquer sur « Envoyer par e-mail ».")
                           .arg(nbConfirmes));
        rafraichirPageEmploiTemps();
    }
}

void EmployeInterface::envoyerEmailsSelectionOuPoste()
{
    if (!m_estAdmin) {
        afficherAvertissement(m_parent, "Accès Administrateur requis",
                              "Seul un administrateur peut envoyer les plannings par e-mail.");
        return;
    }
    if (m_envoiEnCours) {
        afficherInformation(m_parent, "Envoi en cours", "Un envoi d'e-mails est déjà en cours, veuillez patienter.");
        return;
    }
    if (!m_edtTableEmployes) return;

    const QDate lundi = Employe::lundiDeSemaine(m_edtSemaineEdit ? m_edtSemaineEdit->date() : QDate::currentDate());
    const QList<ResumeEmployeSemaine> resumes = grouperParEmploye(m_creneauxSemaine);

    QList<int> lignes;
    for (const QModelIndex &idx : m_edtTableEmployes->selectionModel()->selectedRows()) {
        if (!m_edtTableEmployes->isRowHidden(idx.row()))
            lignes.append(idx.row());
    }
    if (lignes.isEmpty()) {
        for (int r = 0; r < m_edtTableEmployes->rowCount(); ++r) {
            if (!m_edtTableEmployes->isRowHidden(r))
                lignes.append(r);
        }
    }

    QSet<int> idsCibles;
    for (int r : lignes) {
        if (auto *it = m_edtTableEmployes->item(r, 0))
            idsCibles.insert(it->data(Qt::UserRole).toInt());
    }

    m_fileEmails.clear();
    m_emailsIgnores = 0;
    m_emailsEnvoyesOk = 0;
    m_emailsErreurs.clear();
    int nonAcceptes = 0;
    int sansEmail = 0;

    for (const ResumeEmployeSemaine &r : resumes) {
        if (!idsCibles.contains(r.idEmploye)) continue;

        if (r.statutGlobal != "ACCEPTE" && r.statutGlobal != "ENVOYE") {
            nonAcceptes++;
            m_emailsIgnores++;
            continue;
        }
        if (!emailEstValide(r.email)) {
            sansEmail++;
            m_emailsIgnores++;
            m_emailsErreurs << QString("%1 (%2) : adresse e-mail manquante").arg(r.nomComplet, r.poste);
            continue;
        }

        TacheEnvoiEmail t;
        t.idEmploye = r.idEmploye;
        t.nomComplet = r.nomComplet;
        t.poste = r.poste;
        t.email = r.email;
        t.sujet = QString("Dar el San3aa — Planning (Semaine du %1) · %2")
                      .arg(lundi.toString("dd/MM/yyyy"), r.poste);
        t.html = construireEmailEmploiHtml(r, lundi);
        t.texte = construireEmailEmploiTexte(r, lundi);
        m_fileEmails.append(t);
    }

    if (m_fileEmails.isEmpty()) {
        QString msg = QStringLiteral("Aucun planning prêt à être envoyé.");
        if (nonAcceptes > 0) {
            msg += QString("\n\n• %1 emploi(s) du temps doivent d'abord être confirmés par l'administrateur.").arg(nonAcceptes);
        }
        if (sansEmail > 0) {
            msg += QString("\n• %1 employé(s) n'ont pas d'adresse e-mail valide.").arg(sansEmail);
        }
        afficherAvertissement(m_parent, "Envoi impossible", msg);
        return;
    }

    m_semaineEnvoi = lundi;
    m_emailsTotalFile = m_fileEmails.size();
    m_envoiEnCours = true;
    mettreAJourDroitsAdminEmploiTemps();
    lancerProchainEmail();
}

void EmployeInterface::lancerProchainEmail()
{
    if (m_fileEmails.isEmpty()) {
        m_envoiEnCours = false;
        if (m_edtStatutEnvoi) m_edtStatutEnvoi->clear();
        mettreAJourDroitsAdminEmploiTemps();
        rafraichirPageEmploiTemps();

        QString resume = QString("%1 e-mail(s) envoyé(s) avec succès.").arg(m_emailsEnvoyesOk);
        if (m_emailsIgnores > 0) {
            resume += QString("\n%1 employé(s) ignoré(s) (non confirmés ou sans e-mail).").arg(m_emailsIgnores);
        }
        if (!m_emailsErreurs.isEmpty()) {
            resume += QString("\n\nDétails :\n• %1").arg(m_emailsErreurs.join("\n• "));
            afficherAvertissement(m_parent, "Envoi terminé avec avertissements", resume);
        } else {
            afficherSucces(m_parent, "Planning envoyé", resume);
        }
        return;
    }

    const TacheEnvoiEmail tache = m_fileEmails.takeFirst();
    const int indice = m_emailsTotalFile - m_fileEmails.size();
    if (m_edtStatutEnvoi) {
        m_edtStatutEnvoi->setText(QString("Envoi e-mail %1 / %2 : %3...")
                                      .arg(indice).arg(m_emailsTotalFile).arg(tache.nomComplet));
    }

    const SmtpConfigEdt cfg = chargerConfigSmtpEdt();
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("DS_SERVEUR"), cfg.host);
    env.insert(QStringLiteral("DS_PORT"), QString::number(cfg.port));
    env.insert(QStringLiteral("DS_DE"), cfg.sender);
    env.insert(QStringLiteral("DS_MDP"), QString(cfg.password).remove(QLatin1Char(' ')));
    env.insert(QStringLiteral("DS_NOM"), cfg.senderName);
    env.insert(QStringLiteral("DS_A"), tache.email);
    env.insert(QStringLiteral("DS_SUJET"), tache.sujet);
    env.insert(QStringLiteral("DS_CORPS"), tache.html);
    env.insert(QStringLiteral("DS_TEXTE"), tache.texte);

    auto *proc = new QProcess(this);
    m_mailProcess = proc;
    proc->setProcessEnvironment(env);

    connect(proc, &QProcess::finished, this, [this, proc, tache](int, QProcess::ExitStatus) {
        if (m_mailProcess != proc) return;
        const QString stdoutText = QString::fromUtf8(proc->readAllStandardOutput());
        const QString stderrText = QString::fromUtf8(proc->readAllStandardError()).trimmed();
        m_mailProcess = nullptr;
        proc->deleteLater();

        if (stdoutText.contains(QStringLiteral("OK:"))) {
            Employe::marquerEmploiEnvoye(tache.idEmploye, m_semaineEnvoi);
            m_emailsEnvoyesOk++;
        } else {
            QString errMsg = stdoutText.section(QStringLiteral("ERREUR:"), 1).trimmed();
            if (errMsg.isEmpty()) errMsg = stderrText.isEmpty() ? QStringLiteral("Échec SMTP") : stderrText;
            m_emailsErreurs << QString("%1 (%2) : %3").arg(tache.nomComplet, tache.email, errMsg);
        }
        lancerProchainEmail();
    });

    connect(proc, &QProcess::errorOccurred, this, [this, proc, tache](QProcess::ProcessError err) {
        if (m_mailProcess != proc) return;
        if (err == QProcess::FailedToStart) {
            m_mailProcess = nullptr;
            proc->deleteLater();
            m_emailsErreurs << QString("%1 : impossible de démarrer PowerShell").arg(tache.nomComplet);
            lancerProchainEmail();
        }
    });

    const QString script = QString::fromUtf8(SCRIPT_SMTP_EDT);
    const QByteArray utf16(reinterpret_cast<const char *>(script.utf16()), script.size() * 2);
    proc->start(QStringLiteral("powershell.exe"),
                {QStringLiteral("-NoProfile"),
                 QStringLiteral("-NonInteractive"),
                 QStringLiteral("-ExecutionPolicy"),
                 QStringLiteral("Bypass"),
                 QStringLiteral("-EncodedCommand"),
                 QString::fromLatin1(utf16.toBase64())});

    QTimer::singleShot(35000, proc, [proc]() {
        if (proc->state() != QProcess::NotRunning) proc->kill();
    });
}

// -----------------------------------------------------------------------------
// Dashboard & Statistiques complètes en PLEIN ÉCRAN (Page complète)
// -----------------------------------------------------------------------------
// -----------------------------------------------------------------------------
// Courbe en aires lissées (statistiques) : chaque série est tracée sur sa propre échelle (0 → son maximum)
// -----------------------------------------------------------------------------
AreaChartWidget::AreaChartWidget(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(150);
}

void AreaChartWidget::setData(const QStringList &categories, const QList<Serie> &series)
{
    m_cats = categories;
    m_series = series;
    update();
}

void AreaChartWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    QFont f(QStringLiteral("Segoe UI"));
    f.setPixelSize(10);
    p.setFont(f);
    const QFontMetrics fm(f);

    const int n = m_cats.size();
    if (n == 0 || m_series.isEmpty()) {
        p.setPen(ModeSombre::texte(QColor("#5AA29B")));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("Aucune donnée à afficher"));
        return;
    }

    const QRectF zone(26, 28, width() - 52, height() - 28 - 24);

    // Grille horizontale
    p.setPen(QPen(ModeSombre::fond(QColor("#E4EFEA")), 1));
    for (int i = 0; i <= 4; ++i) {
        const qreal y = zone.top() + zone.height() * i / 4.0;
        p.drawLine(QPointF(zone.left(), y), QPointF(zone.right(), y));
    }

    // Légende
    qreal lx = 10;
    for (const Serie &s : m_series) {
        p.setPen(Qt::NoPen);
        p.setBrush(s.couleur);
        p.drawEllipse(QPointF(lx + 4, 12), 4, 4);
        p.setPen(ModeSombre::texte(QColor("#1DA19F")));
        p.drawText(QPointF(lx + 14, 16), s.nom);
        lx += 14 + fm.horizontalAdvance(s.nom) + 20;
    }

    // Abscisses des points (un seul poste : on étire sur toute la largeur)
    auto xAt = [&](int i) -> qreal {
        return n == 1 ? zone.left() + zone.width() * i : zone.left() + zone.width() * i / double(n - 1);
    };
    const int nbPts = n == 1 ? 2 : n;

    for (const Serie &s : m_series) {
        double maxi = 0.0;
        for (double v : s.valeurs) maxi = qMax(maxi, v);
        if (maxi <= 0.0) maxi = 1.0;

        QList<QPointF> pts;
        for (int i = 0; i < nbPts; ++i) {
            const double v = s.valeurs.value(n == 1 ? 0 : i, 0.0);
            pts.append(QPointF(xAt(i), zone.bottom() - (v / maxi) * zone.height() * 0.88));
        }

        QPainterPath ligne;
        ligne.moveTo(pts.first());
        for (int i = 1; i < pts.size(); ++i) {
            const qreal dx = (pts[i].x() - pts[i - 1].x()) / 2.0;
            ligne.cubicTo(QPointF(pts[i - 1].x() + dx, pts[i - 1].y()), QPointF(pts[i].x() - dx, pts[i].y()), pts[i]);
        }
        QPainterPath aire = ligne;
        aire.lineTo(pts.last().x(), zone.bottom());
        aire.lineTo(pts.first().x(), zone.bottom());
        aire.closeSubpath();

        QColor c1 = s.couleur; c1.setAlpha(34);   // aire en couleur unie très claire
        p.setPen(Qt::NoPen);
        p.fillPath(aire, c1);

        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(s.couleur, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(ligne);

        if (n > 1) {
            p.setBrush(ModeSombre::fond(Qt::white));
            p.setPen(QPen(s.couleur, 2));
            for (const QPointF &pt : pts) p.drawEllipse(pt, 3.5, 3.5);
        }
    }

    // Libellés des postes
    p.setPen(ModeSombre::texte(QColor("#1DA19F")));
    const qreal largeur = qMax<qreal>(50, zone.width() / qMax(1, n));
    for (int i = 0; i < n; ++i) {
        const qreal cx = n == 1 ? zone.center().x() : xAt(i);
        QRectF r(cx - largeur / 2, zone.bottom() + 6, largeur, 14);
        if (r.left() < 0) r.moveLeft(0);
        if (r.right() > width()) r.moveRight(width());
        p.drawText(r, Qt::AlignCenter, fm.elidedText(m_cats.at(i), Qt::ElideRight, int(largeur)));
    }
}

// -----------------------------------------------------------------------------
// Statistiques des employés : bandeau + pied identiques à « Ajouter un employé »,
// corps façon tableau de bord (cartes en dégradé, courbe, anneau, activités récentes)
// -----------------------------------------------------------------------------
QWidget *EmployeInterface::creerPageDashboard(QWidget *parent)
{
    auto *racine = new QFrame(parent);
    racine->setObjectName("pageDashEmp");
    racine->setMinimumSize(1090, 762);
    m_pageDashboardWidget = racine;

    racine->setStyleSheet(QStringLiteral(R"CSS(
        QFrame#pageDashEmp{background:#FAF6EF;font-family:'DS Manrope';color:#16363A;font-size:13px;}
        QFrame#pageDashEmp QLabel{background:transparent;}
        QFrame#enteteDashEmp{background:#0F6F74;border:none;}
        QLabel#labelTitreDashEmp{color:white;font-family:'DS Playfair'; font-size:26px;font-weight:bold;}
        QLabel#labelSousTitreDashEmp{color:rgba(255,255,255,0.86);font-size:13px;}
        QLabel#pillDashEmp{background:rgba(255,255,255,0.18);border:1px solid rgba(255,255,255,0.5);border-radius:16px;color:white;font-size:12px;font-weight:bold;padding:0 14px;}
        QFrame[class="carteDashEmp"]{background:white;border:1px solid #EAE2D5;border-radius:16px;}
        QLabel[class="sectionDashEmp"]{color:#13878A;font-size:15px;font-weight:bold;}
        QLabel[class="sousSectionDashEmp"]{color:#5AA29B;font-size:11px;}
        QFrame#piedDashEmp{background:white;border:none;border-top:1px solid #EAE2D5;}
        QLabel#labelTotalCaptionDash{color:#5AA29B;font-size:11px;font-weight:bold;}
        QLabel#labelTotalDash{color:#13878A;font-family:'DS Playfair'; font-size:28px;font-weight:bold;}
        QPushButton#btnRetourDash{background:white;color:#4B6461;border:1px solid #EAE2D5;border-radius:12px;font-weight:bold;font-size:14px;}
        QPushButton#btnRetourDash:hover{background:#F3EDE3;border:1px solid #DCD2C1;}
        QPushButton#btnGererDash{background:#E2712B;color:white;border:none;border-radius:12px;font-weight:bold;font-size:12px;padding:0 16px;}
        QPushButton#btnGererDash:hover{background:#E2712B;}
    )CSS"));

    auto *layRacine = new QVBoxLayout(racine);
    layRacine->setContentsMargins(0, 0, 0, 0);
    layRacine->setSpacing(0);

    // ---- Bandeau (identique à la page « Ajouter un employé ») ----
    auto *entete = new QFrame(racine);
    entete->setObjectName("enteteDashEmp");
    entete->setFixedHeight(88);
    auto *layEntete = new QHBoxLayout(entete);
    layEntete->setContentsMargins(30, 12, 30, 16);
    layEntete->setSpacing(16);
    auto *layTitres = new QVBoxLayout();
    layTitres->setContentsMargins(0, 0, 0, 0);
    layTitres->setSpacing(0);
    auto *lblTitre = new QLabel("Statistiques des employés", entete);
    lblTitre->setObjectName("labelTitreDashEmp");
    lblTitre->setFixedHeight(38);
    auto *lblSousTitre = new QLabel("Effectifs, plannings, postes et masse salariale.", entete);
    lblSousTitre->setObjectName("labelSousTitreDashEmp");
    lblSousTitre->setFixedHeight(22);
    layTitres->addWidget(lblTitre);
    layTitres->addWidget(lblSousTitre);
    layEntete->addLayout(layTitres, 1);
    auto *pillDate = new QLabel(QString("Semaine du %1").arg(Employe::lundiDeSemaine(QDate::currentDate()).toString("dd/MM/yyyy")), entete);
    pillDate->setObjectName("pillDashEmp");
    pillDate->setAlignment(Qt::AlignCenter);
    pillDate->setFixedHeight(34);
    layEntete->addWidget(pillDate, 0, Qt::AlignVCenter);
    layRacine->addWidget(entete);

    // ---- Corps ----
    auto *corps = new QVBoxLayout();
    corps->setContentsMargins(24, 16, 24, 14);
    corps->setSpacing(14);

    // Ligne 1 : 4 cartes en dégradé
    auto carteDegradee = [racine](const QString &icone, const QString &titre, QLabel **val, const QString &c1, const QString &c2) {
        auto *carte = new QFrame(racine);
        carte->setObjectName("carteDegradeeDash");
        carte->setFixedHeight(92);
        carte->setStyleSheet(QString("QFrame#carteDegradeeDash{background:%1;border:none;border-radius:16px;}").arg(c1));
        Q_UNUSED(c2)
        auto *ombre = new QGraphicsDropShadowEffect(carte);
        ombre->setBlurRadius(20);
        ombre->setOffset(0, 6);
        QColor co(c1);
        co.setAlpha(95);
        ombre->setColor(co);
        carte->setGraphicsEffect(ombre);

        auto *lay = new QHBoxLayout(carte);
        lay->setContentsMargins(18, 10, 18, 10);
        lay->setSpacing(14);
        auto *lblIcone = new QLabel(icone, carte);
        lblIcone->setFixedSize(46, 46);
        lblIcone->setAlignment(Qt::AlignCenter);
        lblIcone->setStyleSheet("background:rgba(255,255,255,0.26);border-radius:23px;font-size:20px;");
        if (icone.isEmpty()) lblIcone->hide();   // plus d'emoji : pas de pastille vide
        lay->addWidget(lblIcone);
        auto *col = new QVBoxLayout();
        col->setSpacing(0);
        *val = new QLabel("0", carte);
        (*val)->setStyleSheet("color:white;font-family:'DS Playfair'; font-size:24px;font-weight:bold;");
        auto *lblT = new QLabel(titre, carte);
        lblT->setStyleSheet("color:rgba(255,255,255,0.9);font-size:12px;");
        col->addWidget(*val);
        col->addWidget(lblT);
        lay->addLayout(col, 1);
        return carte;
    };
    auto *ligneCartes = new QHBoxLayout();
    ligneCartes->setSpacing(16);
    ligneCartes->addWidget(carteDegradee("", "Total employés", &m_dashTotalEmp, "#0F6F74", "#1DA19F"));
    ligneCartes->addWidget(carteDegradee("", "Plannings confirmés", &m_dashActifs, "#1DA19F", "#5AA29B"));
    ligneCartes->addWidget(carteDegradee("⏳", "En attente / refusés", &m_dashAbsents, "#E2712B", "#E2712B"));
    ligneCartes->addWidget(carteDegradee("", "Masse salariale", &m_dashMasseSal, "#13878A", "#5AA29B"));
    corps->addLayout(ligneCartes);

    // Ligne 2 : grande carte courbe + anneau
    auto *ligneGraph = new QHBoxLayout();
    ligneGraph->setSpacing(14);

    auto *carteCourbe = new QFrame(racine);
    carteCourbe->setProperty("class", "carteDashEmp");
    auto *layCourbe = new QVBoxLayout(carteCourbe);
    layCourbe->setContentsMargins(20, 14, 20, 12);
    layCourbe->setSpacing(8);
    auto *titreCourbe = new QLabel("Aperçu par poste", carteCourbe);
    titreCourbe->setProperty("class", "sectionDashEmp");
    auto *ssTitreCourbe = new QLabel("Masse salariale et effectif de chaque poste (chaque courbe a sa propre échelle)", carteCourbe);
    ssTitreCourbe->setProperty("class", "sousSectionDashEmp");
    layCourbe->addWidget(titreCourbe);
    layCourbe->addWidget(ssTitreCourbe);

    auto *layCorpsCourbe = new QHBoxLayout();
    layCorpsCourbe->setSpacing(18);
    auto *colChiffres = new QVBoxLayout();
    colChiffres->setSpacing(2);
    m_dashSalMoyen = new QLabel("0 DT", carteCourbe);
    m_dashSalMoyen->setStyleSheet("color:#16363A;font-family:'DS Playfair'; font-size:24px;font-weight:bold;");
    auto *capMoy = new QLabel("Salaire moyen", carteCourbe);
    capMoy->setProperty("class", "sousSectionDashEmp");
    m_dashNbPostes = new QLabel("0", carteCourbe);
    m_dashNbPostes->setStyleSheet("color:#16363A;font-family:'DS Playfair'; font-size:24px;font-weight:bold;");
    auto *capPostes = new QLabel("Postes différents", carteCourbe);
    capPostes->setProperty("class", "sousSectionDashEmp");
    auto *btnGerer = new QPushButton("Gérer les employés", carteCourbe);
    btnGerer->setObjectName("btnGererDash");
    btnGerer->setCursor(Qt::PointingHandCursor);
    btnGerer->setFixedHeight(34);
    connect(btnGerer, &QPushButton::clicked, this, [this]() { emit formulaireFerme(); });
    colChiffres->addWidget(m_dashSalMoyen);
    colChiffres->addWidget(capMoy);
    colChiffres->addSpacing(10);
    colChiffres->addWidget(m_dashNbPostes);
    colChiffres->addWidget(capPostes);
    colChiffres->addSpacing(12);
    colChiffres->addWidget(btnGerer);
    colChiffres->addStretch(1);
    layCorpsCourbe->addLayout(colChiffres);
    m_dashArea = new AreaChartWidget(carteCourbe);
    m_dashArea->setMinimumHeight(150);
    layCorpsCourbe->addWidget(m_dashArea, 1);
    layCourbe->addLayout(layCorpsCourbe, 1);

    // Trois mini-statistiques sous la courbe
    auto *ligneMini = new QHBoxLayout();
    ligneMini->setSpacing(10);
    struct MiniDef { const char *icone; const char *titre; const char *fond; };
    const MiniDef minis[3] = {
        {"", "Plus gros effectif", "#E4EFEA"},
        {"", "Masse la plus élevée", "#FBEADB"},
        {"", "Emplois de la semaine", "#E4EFEA"}
    };
    for (int i = 0; i < 3; ++i) {
        auto *item = new QHBoxLayout();
        item->setSpacing(8);
        auto *rond = new QLabel(QString::fromUtf8(minis[i].icone), carteCourbe);
        rond->setFixedSize(30, 30);
        rond->setAlignment(Qt::AlignCenter);
        rond->setStyleSheet(QString("background:%1;border-radius:15px;font-size:13px;").arg(QString::fromUtf8(minis[i].fond)));
        rond->hide();   // plus d'emoji
        auto *txt = new QVBoxLayout();
        txt->setSpacing(0);
        auto *cap = new QLabel(QString::fromUtf8(minis[i].titre), carteCourbe);
        cap->setProperty("class", "sousSectionDashEmp");
        m_dashMini[i] = new QLabel("—", carteCourbe);
        m_dashMini[i]->setStyleSheet("color:#16363A;font-size:12px;font-weight:bold;");
        txt->addWidget(cap);
        txt->addWidget(m_dashMini[i]);
        item->addWidget(rond);
        item->addLayout(txt);
        ligneMini->addLayout(item, 1);
    }
    layCourbe->addLayout(ligneMini);
    ligneGraph->addWidget(carteCourbe, 3);

    auto *carteAnneau = new QFrame(racine);
    carteAnneau->setProperty("class", "carteDashEmp");
    auto *layAnneau = new QVBoxLayout(carteAnneau);
    layAnneau->setContentsMargins(20, 14, 20, 14);
    layAnneau->setSpacing(6);
    auto *titreAnneau = new QLabel("Répartition par poste", carteAnneau);
    titreAnneau->setProperty("class", "sectionDashEmp");
    layAnneau->addWidget(titreAnneau);
    m_dashDonut = new DonutChartWidget(carteAnneau);
    m_dashDonut->setMinimumHeight(150);
    layAnneau->addWidget(m_dashDonut, 1);
    m_dashLegende = new QLabel(carteAnneau);
    m_dashLegende->setTextFormat(Qt::RichText);
    m_dashLegende->setStyleSheet("font-size:11px;color:#4B6461;");
    m_dashLegende->setAlignment(Qt::AlignCenter);
    m_dashLegende->setWordWrap(true);
    layAnneau->addWidget(m_dashLegende);
    ligneGraph->addWidget(carteAnneau, 2);
    corps->addLayout(ligneGraph, 1);

    // Ligne 3 : employés récents + statut des emplois du temps
    auto *ligneBas = new QHBoxLayout();
    ligneBas->setSpacing(14);

    auto *carteRecents = new QFrame(racine);
    carteRecents->setProperty("class", "carteDashEmp");
    carteRecents->setFixedHeight(214);
    auto *layRecentsCarte = new QVBoxLayout(carteRecents);
    layRecentsCarte->setContentsMargins(20, 12, 20, 10);
    layRecentsCarte->setSpacing(4);
    auto *titreRecents = new QLabel("Employés les plus actifs (heures planifiées)", carteRecents);
    titreRecents->setProperty("class", "sectionDashEmp");
    layRecentsCarte->addWidget(titreRecents);
    m_dashRecentsLay = new QVBoxLayout();
    m_dashRecentsLay->setContentsMargins(0, 0, 0, 0);
    m_dashRecentsLay->setSpacing(4);
    layRecentsCarte->addLayout(m_dashRecentsLay, 1);
    ligneBas->addWidget(carteRecents, 2);

    auto *carteStatut = new QFrame(racine);
    carteStatut->setProperty("class", "carteDashEmp");
    carteStatut->setFixedHeight(214);
    auto *layStatut = new QVBoxLayout(carteStatut);
    layStatut->setContentsMargins(20, 12, 20, 10);
    layStatut->setSpacing(4);
    auto *enteteStatut = new QHBoxLayout();
    enteteStatut->setSpacing(6);
    auto *titreStatut = new QLabel("Couverture par jour", carteStatut);
    titreStatut->setProperty("class", "sectionDashEmp");
    enteteStatut->addWidget(titreStatut);
    enteteStatut->addStretch(1);
    const QString styleNav = "QPushButton{background:#F3EDE3;color:#13878A;border:none;border-radius:11px;font-weight:bold;font-size:14px;}"
                             "QPushButton:hover{background:#F3EDE3;}";
    auto *btnSemPrec = new QPushButton("‹", carteStatut);
    btnSemPrec->setFixedSize(22, 22);
    btnSemPrec->setCursor(Qt::PointingHandCursor);
    btnSemPrec->setToolTip("Semaine précédente");
    btnSemPrec->setStyleSheet(styleNav);
    m_dashSemaineLbl = new QLabel("—", carteStatut);
    m_dashSemaineLbl->setStyleSheet("color:#4B6461;font-size:11px;font-weight:600;");
    auto *btnSemSuiv = new QPushButton("›", carteStatut);
    btnSemSuiv->setFixedSize(22, 22);
    btnSemSuiv->setCursor(Qt::PointingHandCursor);
    btnSemSuiv->setToolTip("Semaine suivante");
    btnSemSuiv->setStyleSheet(styleNav);
    connect(btnSemPrec, &QPushButton::clicked, this, [this]() { changerSemaineDashboard(-7); });
    connect(btnSemSuiv, &QPushButton::clicked, this, [this]() { changerSemaineDashboard(7); });
    enteteStatut->addWidget(btnSemPrec);
    enteteStatut->addWidget(m_dashSemaineLbl);
    enteteStatut->addWidget(btnSemSuiv);
    layStatut->addLayout(enteteStatut);
    m_dashBarEmplois = new BarChartWidget(carteStatut);
    m_dashBarEmplois->setMinimumHeight(130);
    layStatut->addWidget(m_dashBarEmplois, 1);
    ligneBas->addWidget(carteStatut, 3);
    corps->addLayout(ligneBas);

    layRacine->addLayout(corps, 1);

    // ---- Pied (identique à « Ajouter un employé ») : total à gauche, boutons à droite ----
    auto *pied = new QFrame(racine);
    pied->setObjectName("piedDashEmp");
    pied->setFixedHeight(86);
    auto *layPied = new QHBoxLayout(pied);
    layPied->setContentsMargins(28, 0, 24, 0);
    layPied->setSpacing(12);

    auto *layTotal = new QVBoxLayout();
    layTotal->setContentsMargins(0, 14, 0, 14);
    layTotal->setSpacing(2);
    auto *legende = new QLabel("EMPLOYÉS ENREGISTRÉS", pied);
    legende->setObjectName("labelTotalCaptionDash");
    m_dashTotalPied = new QLabel("0", pied);
    m_dashTotalPied->setObjectName("labelTotalDash");
    layTotal->addWidget(legende);
    layTotal->addWidget(m_dashTotalPied);
    layPied->addLayout(layTotal);
    layPied->addStretch(1);

    auto *btnRetour = new QPushButton("←  Retour", pied);
    btnRetour->setObjectName("btnRetourDash");
    btnRetour->setCursor(Qt::PointingHandCursor);
    btnRetour->setFixedSize(130, 46);
    connect(btnRetour, &QPushButton::clicked, this, [this]() { emit formulaireFerme(); });
    layPied->addWidget(btnRetour);

    layRacine->addWidget(pied);

    m_dashTablePostes = nullptr;
    return m_pageDashboardWidget;
}

void EmployeInterface::rafraichirPageDashboard()
{
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return;

    int totalEmp = 0;
    double masseTotale = 0.0;
    double salaireMoy = 0.0;

    QSqlQuery qStats = Employe::statistiquesSalaires();
    if (qStats.isActive() && qStats.next()) {
        totalEmp = qStats.value(0).toInt();
        masseTotale = qStats.value(1).toDouble();
        salaireMoy = qStats.value(2).toDouble();
    }

    if (m_dashTotalEmp) m_dashTotalEmp->setText(QString::number(totalEmp));
    if (m_dashTotalPied) m_dashTotalPied->setText(QString::number(totalEmp));
    if (m_dashMasseSal) m_dashMasseSal->setText(QString("%1 DT").arg(QString::number(masseTotale, 'f', 0)));
    if (m_dashSalMoyen) m_dashSalMoyen->setText(QString("%1 DT").arg(QString::number(salaireMoy, 'f', 0)));

    // Semaine de référence STABLE : les chiffres ne changent plus tout seuls avec la date du jour.
    // Par défaut = la dernière semaine qui contient des emplois du temps ; ‹ › permet de changer de semaine.
    const QList<QDate> semainesDispo = Employe::semainesDisponibles();
    QDate semaineRef;
    if (m_dashSemaineManuelle && m_dashSemaine.isValid())
        semaineRef = m_dashSemaine;
    else
        semaineRef = semainesDispo.isEmpty() ? Employe::lundiDeSemaine(QDate::currentDate()) : semainesDispo.last();
    m_dashSemaine = semaineRef;
    if (m_dashSemaineLbl)
        m_dashSemaineLbl->setText(QString("%1 – %2").arg(semaineRef.toString("dd/MM"), semaineRef.addDays(5).toString("dd/MM/yyyy")));
    const QList<CreneauEmploiTemps> creneauxRef = Employe::listerEmploiTempsSemaine(semaineRef);
    const QMap<QString, int> statsEdt = Employe::statistiquesEmploiTemps(semaineRef);
    const int nbAttente = statsEdt.value("EN_ATTENTE", 0);
    const int nbAcceptes = statsEdt.value("ACCEPTE", 0);
    const int nbEnvoyes = statsEdt.value("ENVOYE", 0);
    const int nbRefuses = statsEdt.value("REFUSE", 0);

    if (m_dashActifs) m_dashActifs->setText(QString::number(nbAcceptes + nbEnvoyes));
    if (m_dashAbsents) m_dashAbsents->setText(QString::number(nbAttente + nbRefuses));
    if (m_dashMini[2]) m_dashMini[2]->setText(QString("%1 au total").arg(nbAttente + nbAcceptes + nbEnvoyes + nbRefuses));

    // Répartition par poste : anneau, légende, courbe
    QSqlQuery qPostes = Employe::statistiquesParPoste();
    QList<SliceData> sliceList;
    QStringList noms;
    QList<double> masses, effectifs, moyennes;
    const QVector<QColor> palette = {
        QColor("#13878A"), QColor("#E2712B"), QColor("#5AA29B"),
        QColor("#1DA19F"), QColor("#E2712B"), QColor("#5AA29B")
    };
    int colorIdx = 0;
    QString posteTop, posteRiche;
    int nbTop = 0;
    double masseMax = 0.0;
    if (qPostes.isActive()) {
        while (qPostes.next()) {
            const QString pNom = qPostes.value("P").toString();
            const int pNb = qPostes.value("NB").toInt();
            const double pMasse = qPostes.value("MASSE").toDouble();
            sliceList.append({pNom, double(pNb), palette[colorIdx % palette.size()]});
            colorIdx++;
            noms << pNom;
            masses << pMasse;
            effectifs << double(pNb);
            moyennes << (pNb > 0 ? pMasse / pNb : 0.0);
            if (pNb > nbTop) { nbTop = pNb; posteTop = pNom; }
            if (pMasse > masseMax) { masseMax = pMasse; posteRiche = pNom; }
        }
    }

    if (m_dashDonut) m_dashDonut->setData(sliceList, QString("%1\nEmployés").arg(totalEmp));
    if (m_dashLegende) {
        QStringList lignes;
        for (const SliceData &part : sliceList) {
            const int pct = totalEmp > 0 ? qRound(100.0 * part.value / totalEmp) : 0;
            lignes << QString("<span style=\"color:%1;\">●</span>&nbsp;%2&nbsp;<span style=\"color:#5AA29B;\">%3%</span>")
                          .arg(part.color.name(), part.label.toHtmlEscaped()).arg(pct);
        }
        m_dashLegende->setText(lignes.join("&nbsp;&nbsp;&nbsp;"));
    }
    if (m_dashArea) {
        AreaChartWidget::Serie sMasse{QStringLiteral("Masse salariale (DT)"), QColor("#1DA19F"), masses};
        AreaChartWidget::Serie sEff{QStringLiteral("Effectif"), QColor("#E2712B"), effectifs};
        AreaChartWidget::Serie sMoy{QStringLiteral("Salaire moyen (DT)"), QColor("#5AA29B"), moyennes};
        m_dashArea->setData(noms, {sMasse, sEff, sMoy});
    }
    if (m_dashNbPostes) m_dashNbPostes->setText(QString::number(noms.size()));
    if (m_dashMini[0]) m_dashMini[0]->setText(nbTop > 0 ? QString("%1 · %2").arg(posteTop).arg(nbTop) : QString("—"));
    if (m_dashMini[1]) m_dashMini[1]->setText(masseMax > 0 ? QString("%1 · %2 DT").arg(posteRiche, QString::number(masseMax, 'f', 0)) : QString("—"));

    const QList<ResumeEmployeSemaine> resumesRef = grouperParEmploye(creneauxRef);

    // Couverture par jour : combien d'employés travaillent chaque jour de la semaine de référence
    {
        static const char *nomsJours[6] = {"Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi"};
        const int totalSem = int(resumesRef.size());
        QList<BarData> barres;
        for (int i = 0; i < 6; ++i) {
            const QDate jour = semaineRef.addDays(i);
            int presents = 0;
            for (const ResumeEmployeSemaine &r : resumesRef) {
                for (const CreneauEmploiTemps &c : r.creneaux) {
                    if (c.jourDate == jour && c.categorieTemps != "Repos" && !c.heureDebut.isEmpty()) {
                        ++presents;
                        break;
                    }
                }
            }
            const double taux = totalSem > 0 ? double(presents) / totalSem : 0.0;
            const QColor col = taux >= 0.7 ? QColor("#1DA19F") : (taux >= 0.4 ? QColor("#E2712B") : QColor("#E2712B"));
            barres.append({QString("%1 %2").arg(QString::fromUtf8(nomsJours[i]), jour.toString("dd/MM")),
                           double(presents), QString("%1 / %2 présents").arg(presents).arg(totalSem), col});
        }
        if (m_dashBarEmplois) m_dashBarEmplois->setData(totalSem > 0 ? barres : QList<BarData>());
    }

    // Employés les plus actifs : les 4 employés avec le plus d'heures planifiées dans la semaine
    if (m_dashRecentsLay) {
        while (QLayoutItem *it = m_dashRecentsLay->takeAt(0)) {
            if (it->widget()) it->widget()->deleteLater();
            delete it;
        }
        QList<ResumeEmployeSemaine> actifs = resumesRef;
        std::sort(actifs.begin(), actifs.end(), [](const ResumeEmployeSemaine &a, const ResumeEmployeSemaine &b) {
            if (a.totalHeures != b.totalHeures) return a.totalHeures > b.totalHeures;
            return a.nomComplet < b.nomComplet;
        });
        if (actifs.isEmpty()) {
            auto *vide = new QLabel("Aucun planning pour cette semaine", m_pageDashboardWidget);
            vide->setStyleSheet("color:#5AA29B;font-size:12px;");
            m_dashRecentsLay->addWidget(vide);
        }
        const double maxH = actifs.isEmpty() ? 1.0 : qMax(1.0, actifs.first().totalHeures);
        static const char *medailles[4] = {"1", "2", "3", "4"};
        const int nb = qMin(4, int(actifs.size()));
        for (int i = 0; i < nb; ++i) {
            const ResumeEmployeSemaine &r = actifs.at(i);
            auto *ligne = new QWidget(m_pageDashboardWidget);
            auto *lay = new QHBoxLayout(ligne);
            lay->setContentsMargins(0, 0, 0, 0);
            lay->setSpacing(10);
            auto *lblRang = new QLabel(QString::fromUtf8(medailles[i]), ligne);
            lblRang->setFixedWidth(22);
            lblRang->setAlignment(Qt::AlignCenter);
            lblRang->setStyleSheet("font-size:14px;font-weight:bold;color:#5AA29B;");
            auto *photo = new QLabel(ligne);
            photo->setFixedSize(30, 30);
            photo->setPixmap(photoRonde(r.idEmploye, 30, QColor("#C4ECE2"), 2.0));
            auto *col = new QVBoxLayout();
            col->setSpacing(0);
            auto *lblNom = new QLabel(r.nomComplet, ligne);
            lblNom->setStyleSheet("font-size:12px;font-weight:bold;color:#16363A;");
            auto *lblPoste = new QLabel(QString("%1 · %2 jour(s)").arg(r.poste).arg(r.joursTravailles), ligne);
            lblPoste->setStyleSheet("font-size:10px;color:#5AA29B;");
            col->addWidget(lblNom);
            col->addWidget(lblPoste);

            auto *colHeures = new QVBoxLayout();
            colHeures->setSpacing(2);
            auto *lblHeures = new QLabel(QString("%1 h").arg(QString::number(r.totalHeures, 'f', 1)), ligne);
            lblHeures->setAlignment(Qt::AlignRight);
            lblHeures->setStyleSheet("font-size:11px;font-weight:bold;color:#13878A;");
            auto *barre = new QProgressBar(ligne);
            barre->setRange(0, 1000);
            barre->setValue(qRound(1000.0 * r.totalHeures / maxH));
            barre->setTextVisible(false);
            barre->setFixedSize(110, 6);
            barre->setStyleSheet(QString("QProgressBar{background:#F3EDE3;border:none;border-radius:3px;}"
                                         "QProgressBar::chunk{background:%1;border-radius:3px;}")
                                     .arg(i == 0 ? "#E2712B" : "#1DA19F"));
            colHeures->addWidget(lblHeures);
            colHeures->addWidget(barre);

            lay->addWidget(lblRang);
            lay->addWidget(photo);
            lay->addLayout(col, 1);
            lay->addLayout(colHeures);
            m_dashRecentsLay->addWidget(ligne);
        }
        m_dashRecentsLay->addStretch(1);
    }
}

void EmployeInterface::changerSemaineDashboard(int jours)
{
    if (!m_dashSemaine.isValid())
        m_dashSemaine = Employe::lundiDeSemaine(QDate::currentDate());
    m_dashSemaine = Employe::lundiDeSemaine(m_dashSemaine.addDays(jours));
    m_dashSemaineManuelle = true;
    rafraichirPageDashboard();
}

// -----------------------------------------------------------------------------
// Employés récents : survol = aperçu dans la page, clic = employé affiché dans le tableau
// -----------------------------------------------------------------------------
bool EmployeInterface::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == m_edtMiniCal && event->type() == QEvent::ApplicationPaletteChange)
        synchroniserMiniCalendrier();   // passage clair <-> sombre
    auto *lbl = qobject_cast<QLabel *>(obj);
    if (lbl && lbl->property("recentIdx").isValid()) {
        const int idx = lbl->property("recentIdx").toInt();
        const bool actif = idx >= 0 && idx < 5 && m_recentIds[idx] >= 0;
        const QString normal = "font-size:9px;color:#13878A;background:#FAF6EF;border-radius:4px;padding-left:4px;";
        const QString survol = "font-size:9px;color:#13878A;background:#F3EDE3;border-radius:4px;padding-left:4px;";
        switch (event->type()) {
        case QEvent::Enter:
            if (actif) {
                lbl->setStyleSheet(survol);
                montrerApercuRecent(idx);
            }
            break;
        case QEvent::Leave:
            lbl->setStyleSheet(normal);
            masquerApercuRecent();
            break;
        case QEvent::MouseButtonPress:
            if (actif) ouvrirRecentDansPage(m_recentIds[idx]);
            break;
        default:
            break;
        }
    }
    return QObject::eventFilter(obj, event);
}

void EmployeInterface::montrerApercuRecent(int index)
{
    if (!m_apercuRecent || !m_apercuRecentTexte || !m_cardRecents) return;
    if (index < 0 || index >= 5 || m_recentIds[index] < 0) return;

    Employe emp;
    if (!emp.chargerParId(m_recentIds[index])) return;

    m_apercuRecentTexte->setText(QString(
        "<b style=\"font-size:13px;color:#13878A;\">%1 %2</b>"
        "&nbsp;&nbsp;<span style=\"color:#5AA29B;\">EMP-%3</span><br/>"
        "<span style=\"color:#13878A;\">%4</span> · %5<br/>"
        "Tél : %6<br/>"
        "Embauché le %7<br/>"
        "Salaire : <b>%8 DT</b><br/>"
        "<span style=\"color:#5AA29B;font-size:10px;\">Cliquez pour l'afficher dans le tableau</span>")
        .arg(emp.getPrenom().toHtmlEscaped(), emp.getNom().toHtmlEscaped())
        .arg(emp.getId(), 3, 10, QChar('0'))
        .arg(emp.getPoste().toHtmlEscaped(), emp.getCategorie().toHtmlEscaped())
        .arg(emp.getTelephone().toHtmlEscaped())
        .arg(emp.getDateEmbauche().isValid() ? emp.getDateEmbauche().toString("dd/MM/yyyy") : QString("—"))
        .arg(QLocale(QLocale::French).toString(double(emp.getSalaire()), 'f', 3)));

    // Carte posée à gauche de la colonne de droite, dans la même page
    QWidget *page = m_cardRecents->parentWidget();
    if (m_apercuRecent->parentWidget() != page) m_apercuRecent->setParent(page);
    const QLabel *ligne = m_lblRecents[index];
    int x = m_cardRecents->x() - m_apercuRecent->width() - 8;
    int y = m_cardRecents->y() + ligne->y() - 8;
    if (x < 4) x = 4;
    if (y + m_apercuRecent->height() > page->height() - 4) y = page->height() - m_apercuRecent->height() - 4;
    if (y < 4) y = 4;
    m_apercuRecent->move(x, y);
    m_apercuRecent->raise();
    m_apercuRecent->show();
}

void EmployeInterface::masquerApercuRecent()
{
    if (m_apercuRecent) m_apercuRecent->hide();
}

void EmployeInterface::ouvrirRecentDansPage(int id)
{
    masquerApercuRecent();
    if (!ui || !ui->employeesTable) return;

    // On repart d'un affichage sans filtre, puis on cherche le matricule de l'employé
    ui->filterPoste->setCurrentIndex(0);
    if (m_filterCategorie) m_filterCategorie->setCurrentIndex(0);
    m_chipActif = "Tous";
    selectionnerChip("Tous");
    ui->filterSearch->setText(QString("EMP-%1").arg(id, 3, 10, QChar('0')));   // déclenche filtrer()
    filtrer();

    for (int r = 0; r < ui->employeesTable->rowCount(); ++r) {
        auto *it = ui->employeesTable->item(r, 0);
        if (it && it->data(Qt::UserRole).toInt() == id) {
            ui->employeesTable->scrollToItem(it, QAbstractItemView::PositionAtTop);
            break;
        }
    }
}

// -----------------------------------------------------------------------------
// Slots publics appelés par MainWindow
// -----------------------------------------------------------------------------
void EmployeInterface::ajouterEmploye()
{
    emit demandeAjout();
}

void EmployeInterface::modifierEmploye(int id)
{
    emit demandeModification(id);
}

void EmployeInterface::ouvrirEmploisDuTemps()
{
    emit emploisDuTempsDemandees();
}

void EmployeInterface::afficherStatistiques()
{
    emit statistiquesDemandees();
}

void EmployeInterface::supprimerEmploye(int id)
{
    QString nomComplet = QString("EMP-%1").arg(id, 3, 10, QChar('0'));
    QSqlQuery queryEmp = Employe::prenomNom(id);
    if (queryEmp.isActive() && queryEmp.next()) {
        nomComplet = queryEmp.value("PRENOM").toString() + " " + queryEmp.value("NOM").toString() + QString(" (EMP-%1)").arg(id, 3, 10, QChar('0'));
    }

    int idMoi = 0;
    QString nomMoi, posteMoi;
    Employe::utilisateurParLogin(m_utilisateurLogin, &idMoi, &nomMoi, &posteMoi);
    if (idMoi == id) {
        afficherErreur(m_parent, "Suppression impossible", "C'est votre propre compte : un autre administrateur doit le supprimer.");
        return;
    }
    if (!Confirmation::confirmerAction(m_parent, "Supprimer l'employé ?",
                                       QString("<b>%1</b> sera effacé pour de bon, avec ses plannings. Cette action est "
                                               "définitive.").arg(nomComplet.toHtmlEscaped()),
                                       "Supprimer l'employé", true))
        return;
    Employe emp;
    QString erreur;
    if (emp.supprimer(id, &erreur)) {
        Employe::supprimerEmploisEmploye(id);
        afficherSucces(m_parent, "Employé supprimé", "L'employé et ses plannings associés ont été supprimés avec succès.");
        actualiserTableau();
    } else {
        afficherErreur(m_parent, "Suppression impossible", erreur);
    }
}

// =============================================================================
//  PHOTOS DES EMPLOYÉS + EXPORT « CATALOGUE » (même présentation que le PDF du module Produit)
//  Tout est dans ce fichier : aucun nouveau .cpp / .h.
//  Les photos sont de simples fichiers : dossier « photos_employes » (voir README_PHOTOS.txt),
//  un fichier par employé nommé EMP-001.png, EMP-002.jpg ... ; « defaut.png » sert quand il n'y en a pas.
// =============================================================================
namespace {

const QColor E_TEAL("#0F6F74");
const QColor E_TEAL_CLAIR("#13878A");
const QColor E_GRIS("#1DA19F");
const QColor E_BORD("#EAE2D5");
const QColor E_ORANGE("#E2712B");
constexpr int E_LARGEUR = 1240;   // feuille A4 à 150 ppp (comme le catalogue produit)
constexpr int E_HAUTEUR = 1754;
constexpr int E_PAR_PAGE = 9;     // 3 x 3 fiches par page

QFont policeE(int taillePx, bool gras = false)
{
    QFont f("Segoe UI");
    f.setPixelSize(taillePx);
    f.setBold(gras);
    return f;
}

QString nomPhoto(int id)
{
    return QString("EMP-%1").arg(id, 3, 10, QChar('0'));
}

// Dossiers où chercher les photos : à côté du projet (dossier du code), de l'exécutable, ou du programme
QStringList dossiersPhotos()
{
    QStringList l;
    QDir src(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath());   // .../employe
    if (src.cdUp())
        l << src.absolutePath() + "/photos_employes";
    const QString app = QCoreApplication::applicationDirPath();
    l << app + "/photos_employes";
    l << QDir::currentPath() + "/photos_employes";
    QDir d(app);
    for (int i = 0; i < 4 && d.cdUp(); ++i)
        l << d.absolutePath() + "/photos_employes";
    l.removeDuplicates();
    return l;
}

QString dossierPhotosEcriture()
{
    for (const QString &d : dossiersPhotos())
        if (QDir(d).exists())
            return d;
    const QString d = QCoreApplication::applicationDirPath() + "/photos_employes";
    QDir().mkpath(d);
    return d;
}

const QStringList EXTENSIONS_PHOTO = {"png", "jpg", "jpeg", "bmp", "webp"};

// v49 : photo choisie dans le formulaire « Ajouter / Modifier » -> photos_employes/EMP-xxx.ext
bool copierPhotoEmploye(int id, const QString &src)
{
    if (src.isEmpty() || QPixmap(src).isNull()) return false;
    const QString dossier = dossierPhotosEcriture();
    for (const QString &e : EXTENSIONS_PHOTO) QFile::remove(dossier + "/" + nomPhoto(id) + "." + e);
    return QFile::copy(src, dossier + "/" + nomPhoto(id) + "." + QFileInfo(src).suffix().toLower());
}

QString fichierPhoto(const QString &base)
{
    for (const QString &d : dossiersPhotos())
        for (const QString &e : EXTENSIONS_PHOTO) {
            const QString f = d + "/" + base + "." + e;
            if (QFile::exists(f))
                return f;
        }
    return QString();
}

// Photo de l'employé, sinon « defaut.* », sinon image vide (on dessine alors une silhouette)
QPixmap photoEmploye(int id)
{
    QString f = fichierPhoto(nomPhoto(id));
    if (f.isEmpty())
        f = fichierPhoto("defaut");
    return f.isEmpty() ? QPixmap() : QPixmap(f);
}

void silhouetteE(QPainter &p, const QRectF &z)
{
    p.save();
    p.setClipRect(z, Qt::IntersectClip);
    p.fillRect(z, QColor("#E4EFEA"));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#C4ECE2"));
    const qreal h = z.height();
    p.drawEllipse(QPointF(z.center().x(), z.top() + h * 0.38), h * 0.17, h * 0.17);
    p.drawEllipse(QPointF(z.center().x(), z.top() + h * 0.98), h * 0.34, h * 0.40);
    p.restore();
}

// Photo recadrée pour remplir la zone (comme les images du catalogue produit)
void dessinerPhotoE(QPainter &p, const QRectF &zone, int id)
{
    const QPixmap img = photoEmploye(id);
    if (img.isNull()) {
        silhouetteE(p, zone);
        return;
    }
    p.save();
    p.setClipRect(zone, Qt::IntersectClip);
    p.fillRect(zone, QColor("#E4EFEA"));
    const QSizeF t = QSizeF(img.size()).scaled(zone.size(), Qt::KeepAspectRatioByExpanding);
    p.drawPixmap(QRectF(zone.center().x() - t.width() / 2, zone.center().y() - t.height() / 2, t.width(), t.height()),
                 img, QRectF(img.rect()));
    p.restore();
}

// Photo ronde avec anneau coloré (liste des employés : 34 px, fiche employé : 130 px)
QPixmap photoRonde(int id, int d, const QColor &anneau, qreal epaisseur)
{
    QPixmap res(d * 2, d * 2);
    res.fill(Qt::transparent);
    res.setDevicePixelRatio(2.0);
    QPainter p(&res);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const qreal m = epaisseur / 2.0 + 0.5;
    const QRectF cadre(m, m, d - 2 * m, d - 2 * m);
    QPainterPath cercle;
    cercle.addEllipse(cadre);
    p.setClipPath(cercle);
    dessinerPhotoE(p, QRectF(0, 0, d, d), id);
    p.setClipping(false);
    p.setPen(QPen(anneau, epaisseur));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(cadre);
    p.end();
    return res;
}

struct LigneEmploye
{
    int id = 0;
    QString cin, nom, prenom, poste, categorie, tel, email, adresse, dateEmb, login;
    double salaire = 0, prime = 0, net = 0;
};

QList<LigneEmploye> lireEmployes(QSqlQuery &q)
{
    QList<LigneEmploye> l;
    while (q.next()) {
        LigneEmploye e;
        e.id = q.value(0).toInt();
        e.cin = q.value(1).toString();
        e.nom = q.value(2).toString();
        e.prenom = q.value(3).toString();
        e.poste = q.value(4).toString();
        e.categorie = q.value(5).toString();
        e.tel = q.value(6).toString();
        e.email = q.value(7).toString();
        e.adresse = q.value(8).toString();
        e.salaire = q.value(9).toDouble();
        e.prime = q.value(10).toDouble();
        e.dateEmb = q.value(11).toString();
        e.login = q.value(12).toString();
        e.net = Employe::salaireNetEmploye(e.id);
        if (e.net <= 0)
            e.net = e.salaire + e.prime;
        l << e;
    }
    return l;
}

QString dtE(double v)
{
    return QLocale(QLocale::French).toString(double(v), 'f', 3) + " DT";
}

// Document : les pages du « catalogue des employés » (9 fiches par page A4)
class DocEmployes
{
public:
    explicit DocEmployes(const QList<LigneEmploye> &l) : m_l(l) {}

    int nombrePages() const { return qMax(1, (int(m_l.size()) + E_PAR_PAGE - 1) / E_PAR_PAGE); }
    int nombreEmployes() const { return int(m_l.size()); }
    QString titre() const { return m_l.size() == 1 ? QString("Fiche employé") : QString("Liste des employés"); }

    QImage imagePage(int page, double echelle) const
    {
        QImage img(qRound(E_LARGEUR * echelle), qRound(E_HAUTEUR * echelle), QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::white);
        QPainter p(&img);
        p.scale(echelle, echelle);
        dessinerPage(p, page);
        p.end();
        return img;
    }

    bool exporterPdf(const QString &fichier, int copies, QString *erreur) const
    {
        QPdfWriter pdf(fichier);
        pdf.setTitle(titre());
        pdf.setCreator("Dar el san3aa");
        pdf.setResolution(150);
        pdf.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF(0, 0, 0, 0)));
        QPainter p;
        if (!p.begin(&pdf)) {
            *erreur = "Impossible de créer le fichier PDF (est-il ouvert dans un autre programme ?).";
            return false;
        }
        toutes(p, copies, [&pdf]() { return pdf.newPage(); });
        p.end();
        return true;
    }

    QStringList exporterPng(const QString &fichier, int copies, QString *erreur) const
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
                if (!imagePage(i, 2.0).save(nom, "PNG")) {
                    *erreur = "Impossible d'enregistrer " + nom;
                    return crees;
                }
                crees << nom;
            }
        return crees;
    }

    bool imprimer(QPrinter &imprimante, int copies, QString *erreur) const
    {
        imprimante.setFullPage(true);
        int boucles = copies;
        if (imprimante.supportsMultipleCopies()) {
            imprimante.setCopyCount(copies);
            boucles = 1;
        }
        QPainter p;
        if (!p.begin(&imprimante)) {
            *erreur = "Impossible de démarrer l'impression.";
            return false;
        }
        toutes(p, boucles, [&imprimante]() { return imprimante.newPage(); });
        p.end();
        return true;
    }

    void dessinerPage(QPainter &p, int page) const
    {
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.fillRect(QRect(0, 0, E_LARGEUR, E_HAUTEUR), Qt::white);   // PDF sur fond blanc, comme celui des produits

        // En-tête : bandeau turquoise, logo, titre
        p.fillRect(QRect(0, 0, E_LARGEUR, 220), E_TEAL);
        p.fillRect(QRect(0, 220, E_LARGEUR, 8), E_ORANGE);
        QPixmap logo(":/icons/logo_blanc.png");
        if (!logo.isNull())
            p.drawPixmap(QRectF(56, 22, 226, 176), logo, QRectF(logo.rect()));
        p.setPen(Qt::white);
        p.setFont(policeE(54, true));
        p.drawText(QRectF(320, 40, E_LARGEUR - 380, 70), Qt::AlignLeft | Qt::AlignVCenter, titre());
        p.setFont(policeE(22));
        p.drawText(QRectF(320, 112, E_LARGEUR - 380, 34), Qt::AlignLeft | Qt::AlignVCenter,
                   "Dar el san3aa  ·  Atelier de confection — équipe et fiches employés");
        p.setFont(policeE(19));
        p.setPen(QColor(255, 255, 255, 215));
        p.drawText(QRectF(320, 150, E_LARGEUR - 380, 30), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("Édité le %1   ·   %2 employé(s)   ·   montants en dinars tunisiens (DT)")
                       .arg(QDate::currentDate().toString("dd/MM/yyyy")).arg(m_l.size()));

        // Grille de 3 x 3 fiches
        const qreal marge = 60, ecart = 28, haut = 270, bas = E_HAUTEUR - 110;
        const qreal lCarte = (E_LARGEUR - 2 * marge - 2 * ecart) / 3.0;
        const qreal hCarte = (bas - haut - 2 * ecart) / 3.0;
        const int debut = page * E_PAR_PAGE;
        if (m_l.size() == 1) {
            // Un seul employé : sa fiche, agrandie et centrée sur la page
            const qreal zoom = 1.6;
            p.save();
            p.translate((E_LARGEUR - lCarte * zoom) / 2.0, haut + 20);
            p.scale(zoom, zoom);
            dessinerCarte(p, QRectF(0, 0, lCarte, hCarte), m_l[0]);
            p.restore();
        } else {
            for (int i = 0; i < E_PAR_PAGE && debut + i < m_l.size(); ++i)
                dessinerCarte(p, QRectF(marge + (i % 3) * (lCarte + ecart), haut + (i / 3) * (hCarte + ecart), lCarte, hCarte),
                              m_l[debut + i]);
        }
        if (m_l.isEmpty()) {
            p.setPen(E_GRIS);
            p.setFont(policeE(26));
            p.drawText(QRectF(0, haut, E_LARGEUR, 200), Qt::AlignCenter, "Aucun employé à afficher.");
        }

        // Pied de page
        p.setPen(QPen(E_BORD, 2));
        p.drawLine(QPointF(marge, E_HAUTEUR - 80), QPointF(E_LARGEUR - marge, E_HAUTEUR - 80));
        p.setFont(policeE(18));
        p.setPen(E_GRIS);
        p.drawText(QRectF(marge, E_HAUTEUR - 74, 700, 50), Qt::AlignLeft | Qt::AlignVCenter,
                   "Dar el san3aa — Connecter • Produire • Réussir");
        p.drawText(QRectF(E_LARGEUR - marge - 300, E_HAUTEUR - 74, 300, 50), Qt::AlignRight | Qt::AlignVCenter,
                   QString("Page %1 / %2").arg(page + 1).arg(nombrePages()));
        p.restore();
    }

private:
    QList<LigneEmploye> m_l;

    static QString couper(const QPainter &p, const QString &t, qreal largeur)
    {
        return p.fontMetrics().elidedText(t, Qt::ElideRight, int(largeur));
    }

    void toutes(QPainter &p, int copies, const std::function<bool()> &nouvellePage) const
    {
        const QRect support = p.viewport();
        const double e = qMin(support.width() / double(E_LARGEUR), support.height() / double(E_HAUTEUR));
        bool premiere = true;
        for (int c = 0; c < copies; ++c)
            for (int i = 0; i < nombrePages(); ++i) {
                if (!premiere && !nouvellePage())
                    return;
                premiere = false;
                p.save();
                p.translate((support.width() - E_LARGEUR * e) / 2, (support.height() - E_HAUTEUR * e) / 2);
                p.scale(e, e);
                dessinerPage(p, i);
                p.restore();
            }
    }

    void dessinerCarte(QPainter &p, const QRectF &r, const LigneEmploye &e) const
    {
        p.save();
        QPainterPath forme;
        forme.addRoundedRect(r, 18, 18);
        p.fillPath(forme, Qt::white);
        p.setPen(QPen(E_BORD, 2));
        p.drawPath(forme);

        // Photo de l'employé : le haut de la carte, coins du haut arrondis
        const QRectF zonePhoto(r.left(), r.top(), r.width(), 180);
        p.save();
        QPainterPath clip;
        clip.addRoundedRect(QRectF(zonePhoto.left(), zonePhoto.top(), zonePhoto.width(), zonePhoto.height() + 20), 18, 18);
        QPainterPath rect;
        rect.addRect(zonePhoto);
        p.setClipPath(clip.intersected(rect));
        dessinerPhotoE(p, zonePhoto, e.id);
        p.restore();

        // Badges : catégorie à gauche, matricule à droite
        if (!e.categorie.isEmpty()) {
            p.setFont(policeE(17, true));
            const QRectF badge(r.left() + 14, r.top() + 14, p.fontMetrics().horizontalAdvance(e.categorie) + 34, 32);
            QPainterPath pb;
            pb.addRoundedRect(badge, 16, 16);
            p.fillPath(pb, QColor(255, 255, 255, 230));
            p.setPen(E_TEAL);
            p.drawText(badge, Qt::AlignCenter, e.categorie);
        }
        {
            p.setFont(policeE(15, true));
            const QString t = nomPhoto(e.id);
            const qreal l = p.fontMetrics().horizontalAdvance(t) + 26;
            const QRectF badge(r.right() - 14 - l, r.top() + 14, l, 30);
            QPainterPath pb;
            pb.addRoundedRect(badge, 15, 15);
            p.fillPath(pb, QColor(255, 255, 255, 230));
            p.setPen(E_TEAL);
            p.drawText(badge, Qt::AlignCenter, t);
        }

        const qreal x = r.left() + 20, largeur = r.width() - 40;
        qreal y = zonePhoto.bottom() + 10;
        p.setPen(QColor("#0F6F74"));
        p.setFont(policeE(27, true));
        p.drawText(QRectF(x, y, largeur, 36), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(p, e.prenom + " " + e.nom, largeur));
        y += 38;

        p.setPen(QPen(QColor("#C4ECE2"), 1.5));
        p.setBrush(E_TEAL_CLAIR);
        p.drawEllipse(QRectF(x, y + 5, 18, 18));
        p.setBrush(Qt::NoBrush);
        p.setPen(QColor("#13878A"));
        p.setFont(policeE(19));
        p.drawText(QRectF(x + 28, y, largeur - 28, 28), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(p, e.poste, largeur - 28));
        y += 30;

        p.setPen(E_GRIS);
        p.setFont(policeE(16));
        p.drawText(QRectF(x, y, largeur, 24), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(p, QString("CIN : %1   ·   Tél : %2").arg(e.cin, e.tel), largeur));
        y += 26;
        p.setFont(policeE(15));
        p.drawText(QRectF(x, y, largeur, 24), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(p, e.email.isEmpty() ? QString("—") : e.email, largeur));
        y += 26;
        const QDate d = QDate::fromString(e.dateEmb, "yyyy-MM-dd");
        p.drawText(QRectF(x, y, largeur, 24), Qt::AlignLeft | Qt::AlignVCenter,
                   "Embauché le " + (d.isValid() ? d.toString("dd/MM/yyyy") : QString("—")));
        y += 28;

        p.setPen(QPen(E_BORD, 1.5));
        p.drawLine(QPointF(x, y), QPointF(x + largeur, y));
        y += 6;

        p.setPen(E_GRIS);
        p.setFont(policeE(16));
        p.drawText(QRectF(x, y, largeur, 22), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(p, "Salaire de base : " + dtE(e.salaire) + "   ·   Prime : " + dtE(e.prime), largeur));
        y += 22;
        p.setPen(E_TEAL);
        p.setFont(policeE(28, true));
        const QString net = dtE(e.net);
        p.drawText(QRectF(x, y, largeur, 38), Qt::AlignLeft | Qt::AlignVCenter, net);
        const qreal ln = p.fontMetrics().horizontalAdvance(net);
        p.setPen(E_GRIS);
        p.setFont(policeE(17));
        p.drawText(QRectF(x + ln + 6, y + 4, largeur - ln - 6, 34), Qt::AlignLeft | Qt::AlignVCenter, "/ net");
        p.restore();
    }
};

} // namespace

// --- Photo d'un employé pour les autres modules (barre du haut, fenêtre « Mon profil ») ---
QPixmap EmployeInterface::photoRondeEmploye(int id, int diametre, const QColor &anneau, qreal epaisseur)
{
    return photoRonde(id, diametre, anneau, epaisseur);
}

bool EmployeInterface::remplacerPhotoEmploye(int id, const QString &fichierImage, QString *erreur)
{
    if (QPixmap(fichierImage).isNull()) {
        if (erreur) *erreur = "Ce fichier n'est pas une image valide.";
        return false;
    }
    const QString dossier = dossierPhotosEcriture();
    for (const QString &e : EXTENSIONS_PHOTO)
        QFile::remove(dossier + "/" + nomPhoto(id) + "." + e);
    const QString dest = dossier + "/" + nomPhoto(id) + "." + QFileInfo(fichierImage).suffix().toLower();
    if (!QFile::copy(fichierImage, dest)) {
        if (erreur) *erreur = "Impossible d'enregistrer la photo dans :\n" + QDir::toNativeSeparators(dossier);
        return false;
    }
    return true;
}

void EmployeInterface::afficherEmploye(int id)
{
    Employe emp;
    if (!emp.chargerParId(id)) {
        afficherErreur(m_parent, "Introuvable", "Impossible de charger la fiche employé.");
        return;
    }

    QDialog dlg(m_parent);
    dlg.setWindowTitle(QString("Dar el san3aa — Fiche Employé : %1 %2").arg(emp.getPrenom(), emp.getNom()));
    dlg.setMinimumWidth(640);
    dlg.setStyleSheet(
        "QDialog { background-color: #FAF6EF; font-family: 'DS Manrope'; }"
        "QLabel { color: #16363A; font-size: 12px; }"
    );

    auto *mainLay = new QVBoxLayout(&dlg);
    mainLay->setContentsMargins(0, 0, 0, 16);
    mainLay->setSpacing(14);

    // Banner Supérieure Dark Teal (#0F6F74) avec badge matricule blanc à droite
    auto *header = new QWidget(&dlg);
    header->setStyleSheet("background-color: #0F6F74; border-top-left-radius: 8px; border-top-right-radius: 8px;");
    auto *layH = new QHBoxLayout(header);
    layH->setContentsMargins(20, 16, 20, 16);

    auto *layTitres = new QVBoxLayout();
    layTitres->setSpacing(3);
    auto *lblTitre = new QLabel(QString("Fiche Employé : %1 %2").arg(emp.getPrenom(), emp.getNom()), header);
    lblTitre->setStyleSheet("color: #FFFDF8; font-size: 18px; font-weight: bold; background: transparent;");
    auto *lblSousTitre = new QLabel("Dossier individuel et informations contractuelles", header);
    lblSousTitre->setStyleSheet("color: #C4ECE2; font-size: 12px; background: transparent;");
    layTitres->addWidget(lblTitre);
    layTitres->addWidget(lblSousTitre);
    layH->addLayout(layTitres);

    auto *badgeMatricule = new QLabel(QString("EMP-%1").arg(emp.getId(), 3, 10, QChar('0')), header);
    badgeMatricule->setStyleSheet("background: #FFFDF8; color: #13878A; font-weight: bold; font-size: 13px; border-radius: 14px; padding: 6px 14px;");
    layH->addWidget(badgeMatricule);
    mainLay->addWidget(header);

    // Contenu organisé en cartes
    auto *content = new QWidget(&dlg);
    auto *layContent = new QVBoxLayout(content);
    layContent->setContentsMargins(20, 0, 20, 0);
    layContent->setSpacing(12);

    auto creerSectionCard = [](const QString &titreSection, QWidget *parent) -> QPair<QFrame*, QFormLayout*> {
        auto *card = new QFrame(parent);
        card->setStyleSheet("QFrame { background: #FFFDF8; border: 1px solid #EAE2D5; border-radius: 10px; }");
        auto *cardLay = new QVBoxLayout(card);
        cardLay->setContentsMargins(16, 12, 16, 14);
        cardLay->setSpacing(10);
        auto *lblSec = new QLabel(titreSection, card);
        lblSec->setStyleSheet("color: #13878A; font-size: 13px; font-weight: bold; border: none; background: transparent;");
        cardLay->addWidget(lblSec);
        auto *form = new QFormLayout();
        form->setSpacing(8);
        form->setLabelAlignment(Qt::AlignLeft);
        cardLay->addLayout(form);
        return qMakePair(card, form);
    };

    auto ajouterLigne = [](QFormLayout *form, const QString &libelle, const QString &valeur) {
        auto *lblL = new QLabel(libelle + " :");
        lblL->setStyleSheet("color: #4B6461; font-weight: 600; font-size: 12px; border: none; background: transparent;");
        auto *lblV = new QLabel(valeur.isEmpty() ? "—" : valeur);
        lblV->setStyleSheet("color: #16363A; font-weight: bold; font-size: 12px; border: none; background: transparent;");
        form->addRow(lblL, lblV);
    };

    // 1. Informations personnelles
    //    (à droite : la photo ronde de l'employé et le bouton « Changer la photo... »)
    auto *cardInfos = new QFrame(content);
    cardInfos->setStyleSheet("QFrame { background: #FFFDF8; border: 1px solid #EAE2D5; border-radius: 10px; }");
    auto *layInfos = new QVBoxLayout(cardInfos);
    layInfos->setContentsMargins(16, 12, 16, 14);
    layInfos->setSpacing(10);
    auto *lblSecInfos = new QLabel("Informations personnelles", cardInfos);
    lblSecInfos->setStyleSheet("color: #13878A; font-size: 13px; font-weight: bold; border: none; background: transparent;");
    layInfos->addWidget(lblSecInfos);

    auto *formInfos = new QFormLayout();
    formInfos->setSpacing(8);
    formInfos->setLabelAlignment(Qt::AlignLeft);
    ajouterLigne(formInfos, "Nom complet", emp.getPrenom() + " " + emp.getNom());
    ajouterLigne(formInfos, "CIN / Badge", emp.getCin());
    ajouterLigne(formInfos, "Téléphone", emp.getTelephone());
    ajouterLigne(formInfos, "Email", emp.getEmail());
    ajouterLigne(formInfos, "Adresse de résidence", emp.getAdresse());

    // Photo de l'employé (fichier photos_employes/EMP-xxx.png ; remplaçable par le bouton « Changer la photo... »)
    const int dPhoto = 130;
    auto *lblPhoto = new QLabel(cardInfos);
    lblPhoto->setFixedSize(dPhoto, dPhoto);
    lblPhoto->setStyleSheet("border: none; background: transparent;");
    lblPhoto->setPixmap(photoRonde(id, dPhoto, QColor("#1DA19F"), 4));

    auto *btnPhoto = new QPushButton("Changer la photo...", cardInfos);
    btnPhoto->setCursor(Qt::PointingHandCursor);
    btnPhoto->setFixedHeight(28);
    btnPhoto->setStyleSheet(
        "QPushButton { background: #F3EDE3; color: #13878A; font-weight: bold; font-size: 12px; border: 1px dashed #13878A; border-radius: 8px; padding: 0 12px; font-family: 'DS Manrope'; } "
        "QPushButton:hover { background: #F3EDE3; }"
    );
    connect(btnPhoto, &QPushButton::clicked, &dlg, [&dlg, this, id, lblPhoto, dPhoto]() {
        const QString src = QFileDialog::getOpenFileName(&dlg, "Choisir la photo de l'employé", QDir::homePath(),
                                                         "Images (*.png *.jpg *.jpeg *.bmp *.webp)");
        if (src.isEmpty())
            return;
        if (QPixmap(src).isNull()) {
            afficherErreur(&dlg, "Photo", "Ce fichier n'est pas une image valide.");
            return;
        }
        const QString dossier = dossierPhotosEcriture();
        for (const QString &e : EXTENSIONS_PHOTO)
            QFile::remove(dossier + "/" + nomPhoto(id) + "." + e);
        const QString dest = dossier + "/" + nomPhoto(id) + "." + QFileInfo(src).suffix().toLower();
        if (!QFile::copy(src, dest)) {
            afficherErreur(&dlg, "Photo", "Impossible d'enregistrer la photo dans :\n" + QDir::toNativeSeparators(dossier));
            return;
        }
        lblPhoto->setPixmap(photoRonde(id, dPhoto, QColor("#1DA19F"), 4));
        // La liste des employés est mise à jour tout de suite (même photo dans la liste)
        if (ui && ui->employeesTable) {
            for (int r = 0; r < ui->employeesTable->rowCount(); ++r) {
                auto *itId = ui->employeesTable->item(r, 0);
                auto *itNom = ui->employeesTable->item(r, 1);
                if (itId && itNom && itId->data(Qt::UserRole).toInt() == id)
                    itNom->setIcon(QIcon(photoRonde(id, 34, QColor("#C4ECE2"), 2.5)));
            }
        }
    });

    auto *colPhoto = new QVBoxLayout();
    colPhoto->setSpacing(8);
    colPhoto->addWidget(lblPhoto, 0, Qt::AlignHCenter);
    btnPhoto->hide();   // v49 : la fiche se consulte seulement ; la photo se change dans « Modifier »
    colPhoto->addStretch();

    auto *ligneInfos = new QHBoxLayout();
    ligneInfos->setSpacing(18);
    ligneInfos->addLayout(formInfos, 1);
    ligneInfos->addLayout(colPhoto);
    layInfos->addLayout(ligneInfos);
    layContent->addWidget(cardInfos);

    // 2. Poste & Rémunération
    auto s2 = creerSectionCard("Poste & Rémunération", content);
    ajouterLigne(s2.second, "Poste / Fonction", emp.getPoste());
    ajouterLigne(s2.second, "Catégorie contractuelle", emp.getCategorie());
    ajouterLigne(s2.second, "Date d'embauche", emp.getDateEmbauche().toString("dd/MM/yyyy"));
    ajouterLigne(s2.second, "Salaire de base", QLocale(QLocale::French).toString(double(emp.getSalaire()), 'f', 3) + " DT");
    ajouterLigne(s2.second, "Prime actuelle", QLocale(QLocale::French).toString(double(emp.getPrime()), 'f', 3) + " DT");
    ajouterLigne(s2.second, "Salaire Net estimé", QLocale(QLocale::French).toString(double(emp.calculerSalaireNet(id)), 'f', 3) + " DT");
    layContent->addWidget(s2.first);

    // 3. Sécurité & Accès
    auto s3 = creerSectionCard("Sécurité & Accès au système", content);
    ajouterLigne(s3.second, "Identifiant de connexion", emp.getLogin());
    ajouterLigne(s3.second, "Statut du compte", "Actif");
    layContent->addWidget(s3.first);

    mainLay->addWidget(content, 1);

    // Boutons d'action
    auto *layBtns = new QHBoxLayout();
    layBtns->setContentsMargins(20, 0, 20, 0);
    layBtns->setSpacing(12);

    auto *btnModifier = new QPushButton("Modifier la fiche", &dlg);
    btnModifier->setCursor(Qt::PointingHandCursor);
    btnModifier->setStyleSheet(
        "QPushButton { background: #13878A; color: #FFFDF8; font-weight: bold; font-size: 13px; border: none; border-radius: 7px; min-height: 36px; padding: 0 20px; font-family: 'DS Manrope'; } "
        "QPushButton:hover { background: #13878A; }"
    );
    connect(btnModifier, &QPushButton::clicked, &dlg, [&dlg, this, id]() {
        dlg.accept();
        modifierEmploye(id);
    });

    auto *btnFermer = new QPushButton("Fermer", &dlg);
    btnFermer->setCursor(Qt::PointingHandCursor);
    btnFermer->setStyleSheet(
        "QPushButton { background: #F3EDE3; color: #16363A; font-weight: 600; font-size: 13px; border: none; border-radius: 7px; min-height: 36px; padding: 0 20px; font-family: 'DS Manrope'; } "
        "QPushButton:hover { background: #F3EDE3; }"
    );
    connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::reject);

    layBtns->addStretch();
    layBtns->addWidget(btnModifier);
    layBtns->addWidget(btnFermer);
    mainLay->addLayout(layBtns);

    dlg.exec();
}

// =============================================================================
//  EXPORT PDF DES EMPLOIS DU TEMPS : même page d'export que « Exporter les employés »
//  (aperçu des feuilles A4, réglages, exemplaires) mais uniquement au format PDF.
// =============================================================================
namespace {

QColor couleurCategorieEdt(const QString &cat)
{
    if (cat == QStringLiteral("Matin")) return QColor("#E2712B");
    if (cat == QStringLiteral("Après-midi")) return QColor("#1DA19F");
    if (cat == QStringLiteral("Équipe Soir")) return QColor("#0F6F74");
    if (cat == QStringLiteral("Journée complète")) return QColor("#1DA19F");
    if (cat == QStringLiteral("Repos")) return QColor("#5AA29B");
    return QColor("#1DA19F");
}

void styleStatutEdt(const QString &statut, QString &texte, QColor &fond, QColor &texteCouleur)
{
    if (statut == QStringLiteral("ACCEPTE")) {
        texte = QStringLiteral("Confirmé"); fond = QColor("#E2EEE4"); texteCouleur = QColor("#3F7A58");
    } else if (statut == QStringLiteral("ENVOYE")) {
        texte = QStringLiteral("Envoyé"); fond = QColor("#E4EFEA"); texteCouleur = QColor("#13878A");
    } else if (statut == QStringLiteral("REFUSE")) {
        texte = QStringLiteral("Refusé"); fond = QColor("#F6E1DA"); texteCouleur = QColor("#B4432F");
    } else {
        texte = QStringLiteral("En attente"); fond = QColor("#FBEADB"); texteCouleur = QColor("#B9561A");
    }
}

const CreneauEmploiTemps *creneauDuJourEdt(const ResumeEmployeSemaine &e, const QDate &jour)
{
    for (const CreneauEmploiTemps &c : e.creneaux)
        if (c.jourDate == jour) return &c;
    return nullptr;
}

} // namespace

// Document : les pages « emplois du temps » (11 employés par page A4, ou une fiche détaillée pour un seul employé)
class DocEmploisTemps
{
public:
    static constexpr int LIGNES_PAR_PAGE = 11;

    DocEmploisTemps(const QList<ResumeEmployeSemaine> &l, const QDate &lundi) : m_l(l), m_lundi(lundi) {}

    int nombrePages() const
    {
        if (m_l.size() == 1) return 1;
        return qMax(1, (int(m_l.size()) + LIGNES_PAR_PAGE - 1) / LIGNES_PAR_PAGE);
    }
    int nombreEmployes() const { return int(m_l.size()); }
    QString titre() const { return m_l.size() == 1 ? QString("Planning individuel") : QString("Planning de la semaine"); }

    QImage imagePage(int page, double echelle) const
    {
        QImage img(qRound(E_LARGEUR * echelle), qRound(E_HAUTEUR * echelle), QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::white);
        QPainter p(&img);
        p.scale(echelle, echelle);
        dessinerPage(p, page);
        p.end();
        return img;
    }

    bool exporterPdf(const QString &fichier, int copies, QString *erreur) const
    {
        QPdfWriter pdf(fichier);
        pdf.setTitle(titre());
        pdf.setCreator("Dar el san3aa");
        pdf.setResolution(150);
        pdf.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF(0, 0, 0, 0)));
        QPainter p;
        if (!p.begin(&pdf)) {
            *erreur = "Impossible de créer le fichier PDF (est-il ouvert dans un autre programme ?).";
            return false;
        }
        const QRect support = p.viewport();
        const double e = qMin(support.width() / double(E_LARGEUR), support.height() / double(E_HAUTEUR));
        bool premiere = true;
        for (int c = 0; c < copies; ++c)
            for (int i = 0; i < nombrePages(); ++i) {
                if (!premiere && !pdf.newPage()) {
                    p.end();
                    return true;
                }
                premiere = false;
                p.save();
                p.translate((support.width() - E_LARGEUR * e) / 2, (support.height() - E_HAUTEUR * e) / 2);
                p.scale(e, e);
                dessinerPage(p, i);
                p.restore();
            }
        p.end();
        return true;
    }

    void dessinerPage(QPainter &p, int page) const
    {
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.fillRect(QRect(0, 0, E_LARGEUR, E_HAUTEUR), Qt::white);   // PDF sur fond blanc, comme celui des produits

        // En-tête : même bandeau turquoise que le catalogue des employés
        p.fillRect(QRect(0, 0, E_LARGEUR, 220), E_TEAL);
        p.fillRect(QRect(0, 220, E_LARGEUR, 8), E_ORANGE);
        QPixmap logo(":/icons/logo_blanc.png");
        if (!logo.isNull())
            p.drawPixmap(QRectF(56, 22, 226, 176), logo, QRectF(logo.rect()));
        p.setPen(Qt::white);
        p.setFont(policeE(50, true));
        p.drawText(QRectF(320, 40, E_LARGEUR - 380, 70), Qt::AlignLeft | Qt::AlignVCenter, titre());
        p.setFont(policeE(22));
        p.drawText(QRectF(320, 112, E_LARGEUR - 380, 34), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("Dar el san3aa  ·  Atelier de confection — planning hebdomadaire"));
        p.setFont(policeE(19));
        p.setPen(QColor(255, 255, 255, 215));
        p.drawText(QRectF(320, 150, E_LARGEUR - 380, 30), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("Semaine du %1 au %2   ·   %3 employé(s)   ·   Édité le %4")
                       .arg(m_lundi.toString("dd/MM/yyyy"), m_lundi.addDays(5).toString("dd/MM/yyyy"))
                       .arg(m_l.size()).arg(QDate::currentDate().toString("dd/MM/yyyy")));

        if (m_l.size() == 1)
            dessinerFiche(p, m_l.first());
        else
            dessinerTableau(p, page);

        // Pied de page
        const qreal marge = 60;
        p.setPen(QPen(E_BORD, 2));
        p.drawLine(QPointF(marge, E_HAUTEUR - 80), QPointF(E_LARGEUR - marge, E_HAUTEUR - 80));
        p.setFont(policeE(18));
        p.setPen(E_GRIS);
        p.drawText(QRectF(marge, E_HAUTEUR - 74, 700, 50), Qt::AlignLeft | Qt::AlignVCenter,
                   "Dar el san3aa — Connecter • Produire • Réussir");
        p.drawText(QRectF(E_LARGEUR - marge - 300, E_HAUTEUR - 74, 300, 50), Qt::AlignRight | Qt::AlignVCenter,
                   QString("Page %1 / %2").arg(page + 1).arg(nombrePages()));
        p.restore();
    }

private:
    QList<ResumeEmployeSemaine> m_l;
    QDate m_lundi;

    static void pastille(QPainter &p, const QRectF &r, const QString &statut)
    {
        QString texte;
        QColor fond, tx;
        styleStatutEdt(statut, texte, fond, tx);
        QPainterPath f;
        f.addRoundedRect(r, r.height() / 2, r.height() / 2);
        p.fillPath(f, fond);
        p.setPen(tx);
        p.setFont(policeE(16, true));
        p.drawText(r, Qt::AlignCenter, texte);
    }

    void dessinerCellule(QPainter &p, const QRectF &c, const CreneauEmploiTemps *cr) const
    {
        p.save();
        if (!cr) {
            p.setPen(QColor("#C4ECE2"));
            p.setFont(policeE(22));
            p.drawText(c, Qt::AlignCenter, QStringLiteral("—"));
            p.restore();
            return;
        }
        const bool repos = cr->categorieTemps == QStringLiteral("Repos") || cr->heureDebut.isEmpty();
        const QColor col = couleurCategorieEdt(repos ? QStringLiteral("Repos") : cr->categorieTemps);
        QColor fond = col;
        fond.setAlpha(40);
        QPainterPath f;
        f.addRoundedRect(c, 12, 12);
        p.fillPath(f, fond);
        p.setPen(Qt::NoPen);
        p.setBrush(col);
        p.drawRoundedRect(QRectF(c.left(), c.top() + 10, 6, c.height() - 20), 3, 3);
        if (repos) {
            p.setPen(col.darker(130));
            p.setFont(policeE(18, true));
            p.drawText(c, Qt::AlignCenter, QStringLiteral("Repos"));
        } else {
            p.setPen(QColor("#0F6F74"));
            p.setFont(policeE(16, true));
            p.drawText(QRectF(c.left() + 6, c.top() + 10, c.width() - 6, 26), Qt::AlignCenter,
                       cr->heureDebut + QStringLiteral("–") + cr->heureFin);
            p.setPen(col.darker(125));
            p.setFont(policeE(13, true));
            p.drawText(QRectF(c.left() + 6, c.top() + 38, c.width() - 6, 22), Qt::AlignCenter,
                       p.fontMetrics().elidedText(cr->categorieTemps, Qt::ElideRight, int(c.width() - 16)));
            p.setPen(E_GRIS);
            p.setFont(policeE(13));
            p.drawText(QRectF(c.left() + 6, c.top() + 60, c.width() - 6, 20), Qt::AlignCenter,
                       QString("%1 h").arg(QString::number(cr->heuresTotal, 'f', 1)));
        }
        p.restore();
    }

    void dessinerTableau(QPainter &p, int page) const
    {
        static const char *jours[6] = {"Lun", "Mar", "Mer", "Jeu", "Ven", "Sam"};
        const qreal marge = 40, haut = 262, hEntete = 70, hLigne = 112, pas = 120;
        const qreal wEmp = 250, wJour = 118, wHeures = 82;
        const qreal largeur = E_LARGEUR - 2 * marge;
        const qreal xHeures = marge + wEmp + 6 * wJour;
        const qreal xStatut = xHeures + wHeures;
        const qreal wStatut = largeur - wEmp - 6 * wJour - wHeures;

        // En-tête des colonnes
        QPainterPath bandeau;
        bandeau.addRoundedRect(QRectF(marge, haut, largeur, hEntete), 14, 14);
        p.fillPath(bandeau, QColor("#E4EFEA"));
        p.setPen(E_TEAL);
        p.setFont(policeE(17, true));
        p.drawText(QRectF(marge + 18, haut, wEmp - 18, hEntete), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Employé"));
        for (int i = 0; i < 6; ++i) {
            p.drawText(QRectF(marge + wEmp + i * wJour, haut, wJour, hEntete), Qt::AlignCenter,
                       QString("%1\n%2").arg(QString::fromUtf8(jours[i]), m_lundi.addDays(i).toString("dd/MM")));
        }
        p.drawText(QRectF(xHeures, haut, wHeures, hEntete), Qt::AlignCenter, QStringLiteral("Heures"));
        p.drawText(QRectF(xStatut, haut, wStatut, hEntete), Qt::AlignCenter, QStringLiteral("Statut"));

        // Lignes : une par employé
        const int debut = page * LIGNES_PAR_PAGE;
        qreal y = haut + hEntete + 10;
        for (int k = 0; k < LIGNES_PAR_PAGE && debut + k < m_l.size(); ++k) {
            const ResumeEmployeSemaine &e = m_l[debut + k];
            const QRectF r(marge, y, largeur, hLigne);
            QPainterPath forme;
            forme.addRoundedRect(r, 14, 14);
            p.fillPath(forme, Qt::white);
            p.setPen(QPen(E_BORD, 2));
            p.drawPath(forme);

            const QPixmap ph = photoRonde(e.idEmploye, 60, QColor("#C4ECE2"), 3.0);
            p.drawPixmap(QRectF(r.left() + 14, r.top() + (hLigne - 60) / 2, 60, 60), ph, QRectF(ph.rect()));
            p.setPen(QColor("#0F6F74"));
            p.setFont(policeE(19, true));
            p.drawText(QRectF(r.left() + 84, r.top() + 28, wEmp - 90, 28), Qt::AlignLeft | Qt::AlignVCenter,
                       p.fontMetrics().elidedText(e.nomComplet, Qt::ElideRight, int(wEmp - 92)));
            p.setPen(E_GRIS);
            p.setFont(policeE(15));
            p.drawText(QRectF(r.left() + 84, r.top() + 58, wEmp - 90, 24), Qt::AlignLeft | Qt::AlignVCenter,
                       p.fontMetrics().elidedText(e.poste, Qt::ElideRight, int(wEmp - 92)));

            for (int i = 0; i < 6; ++i) {
                const QRectF c(marge + wEmp + i * wJour + 5, r.top() + 12, wJour - 10, hLigne - 24);
                dessinerCellule(p, c, creneauDuJourEdt(e, m_lundi.addDays(i)));
            }

            p.setPen(E_TEAL);
            p.setFont(policeE(22, true));
            p.drawText(QRectF(xHeures, r.top(), wHeures, hLigne), Qt::AlignCenter,
                       QString("%1 h").arg(QString::number(e.totalHeures, 'f', 1)));
            pastille(p, QRectF(xStatut + 6, r.top() + (hLigne - 40) / 2, wStatut - 14, 40), e.statutGlobal);
            y += pas;
        }

        if (m_l.isEmpty()) {
            p.setPen(E_GRIS);
            p.setFont(policeE(26));
            p.drawText(QRectF(0, haut, E_LARGEUR, 200), Qt::AlignCenter, QStringLiteral("Aucun planning à afficher."));
        }
    }

    // Un seul employé : sa fiche détaillée (identité, total d'heures, puis jour par jour avec la tâche)
    void dessinerFiche(QPainter &p, const ResumeEmployeSemaine &e) const
    {
        const qreal marge = 60;
        const qreal largeur = E_LARGEUR - 2 * marge;

        QRectF carte(marge, 262, largeur, 300);
        QPainterPath forme;
        forme.addRoundedRect(carte, 20, 20);
        p.fillPath(forme, Qt::white);
        p.setPen(QPen(E_BORD, 2));
        p.drawPath(forme);

        const QPixmap ph = photoRonde(e.idEmploye, 200, QColor("#C4ECE2"), 5.0);
        p.drawPixmap(QRectF(carte.left() + 40, carte.top() + 50, 200, 200), ph, QRectF(ph.rect()));

        const qreal xTexte = carte.left() + 280;
        p.setPen(QColor("#0F6F74"));
        p.setFont(policeE(42, true));
        p.drawText(QRectF(xTexte, carte.top() + 36, carte.right() - xTexte - 30, 56), Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(e.nomComplet, Qt::ElideRight, int(carte.right() - xTexte - 40)));
        p.setPen(E_GRIS);
        p.setFont(policeE(24));
        p.drawText(QRectF(xTexte, carte.top() + 96, carte.right() - xTexte - 30, 36), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("%1  ·  %2").arg(e.poste, nomPhoto(e.idEmploye)));
        pastille(p, QRectF(xTexte, carte.top() + 150, 190, 46), e.statutGlobal);
        p.setPen(E_TEAL);
        p.setFont(policeE(26, true));
        p.drawText(QRectF(xTexte + 210, carte.top() + 150, carte.right() - xTexte - 240, 46), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("%1 h planifiées  ·  %2 jour(s) travaillé(s)")
                       .arg(QString::number(e.totalHeures, 'f', 1)).arg(e.joursTravailles));

        // Détail jour par jour
        static const char *jours[6] = {"Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi"};
        const qreal haut = 610, hEntete = 60, hLigne = 118, pas = 128;
        const qreal xJour = marge + 24, xHoraire = marge + 250, xType = marge + 480, xHeures = marge + 720, xTache = marge + 830;

        QPainterPath bandeau;
        bandeau.addRoundedRect(QRectF(marge, haut, largeur, hEntete), 14, 14);
        p.fillPath(bandeau, QColor("#E4EFEA"));
        p.setPen(E_TEAL);
        p.setFont(policeE(18, true));
        p.drawText(QRectF(xJour, haut, 220, hEntete), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Jour"));
        p.drawText(QRectF(xHoraire, haut, 220, hEntete), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Horaire"));
        p.drawText(QRectF(xType, haut, 230, hEntete), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Type"));
        p.drawText(QRectF(xHeures, haut, 100, hEntete), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Heures"));
        p.drawText(QRectF(xTache, haut, marge + largeur - xTache - 20, hEntete), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Tâche / affectation"));

        qreal y = haut + hEntete + 10;
        for (int i = 0; i < 6; ++i) {
            const QDate jour = m_lundi.addDays(i);
            const CreneauEmploiTemps *cr = creneauDuJourEdt(e, jour);
            const QRectF r(marge, y, largeur, hLigne);
            QPainterPath f;
            f.addRoundedRect(r, 14, 14);
            p.fillPath(f, Qt::white);
            p.setPen(QPen(E_BORD, 2));
            p.drawPath(f);

            p.setPen(QColor("#0F6F74"));
            p.setFont(policeE(24, true));
            p.drawText(QRectF(xJour, r.top() + 22, 220, 36), Qt::AlignLeft | Qt::AlignVCenter, QString::fromUtf8(jours[i]));
            p.setPen(E_GRIS);
            p.setFont(policeE(18));
            p.drawText(QRectF(xJour, r.top() + 62, 220, 30), Qt::AlignLeft | Qt::AlignVCenter, jour.toString("dd/MM/yyyy"));

            const bool repos = !cr || cr->categorieTemps == QStringLiteral("Repos") || cr->heureDebut.isEmpty();
            if (!cr) {
                p.setPen(QColor("#C4ECE2"));
                p.setFont(policeE(22));
                p.drawText(QRectF(xHoraire, r.top(), 400, hLigne), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Aucun créneau"));
            } else if (repos) {
                const QColor col = couleurCategorieEdt(QStringLiteral("Repos"));
                p.setPen(col.darker(130));
                p.setFont(policeE(22, true));
                p.drawText(QRectF(xHoraire, r.top(), 220, hLigne), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Repos"));
                p.setPen(E_GRIS);
                p.setFont(policeE(17));
                p.drawText(QRectF(xTache, r.top() + 10, marge + largeur - xTache - 20, hLigne - 20),
                           Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, cr->tache);
            } else {
                const QColor col = couleurCategorieEdt(cr->categorieTemps);
                p.setPen(QColor("#0F6F74"));
                p.setFont(policeE(24, true));
                p.drawText(QRectF(xHoraire, r.top(), 230, hLigne), Qt::AlignLeft | Qt::AlignVCenter,
                           cr->heureDebut + QStringLiteral(" – ") + cr->heureFin);
                QColor fond = col;
                fond.setAlpha(45);
                QPainterPath pb;
                pb.addRoundedRect(QRectF(xType, r.top() + (hLigne - 40) / 2, 220, 40), 20, 20);
                p.fillPath(pb, fond);
                p.setPen(col.darker(125));
                p.setFont(policeE(17, true));
                p.drawText(QRectF(xType, r.top() + (hLigne - 40) / 2, 220, 40), Qt::AlignCenter,
                           p.fontMetrics().elidedText(cr->categorieTemps, Qt::ElideRight, 200));
                p.setPen(E_TEAL);
                p.setFont(policeE(24, true));
                p.drawText(QRectF(xHeures, r.top(), 100, hLigne), Qt::AlignLeft | Qt::AlignVCenter,
                           QString("%1 h").arg(QString::number(cr->heuresTotal, 'f', 1)));
                p.setPen(QColor("#13878A"));
                p.setFont(policeE(17));
                p.drawText(QRectF(xTache, r.top() + 10, marge + largeur - xTache - 20, hLigne - 20),
                           Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, cr->tache);
            }
            y += pas;
        }
    }
};

void EmployeInterface::exporterEmploisDuTempsPdf()
{
    if (!m_edtTableEmployes) return;

    const QDate lundi = Employe::lundiDeSemaine(m_edtSemaineEdit ? m_edtSemaineEdit->date() : QDate::currentDate());

    // Employés actuellement affichés dans le tableau (les filtres poste / statut / recherche sont respectés)
    QSet<int> visibles;
    for (int r = 0; r < m_edtTableEmployes->rowCount(); ++r) {
        if (m_edtTableEmployes->isRowHidden(r)) continue;
        if (auto *it = m_edtTableEmployes->item(r, 0)) visibles.insert(it->data(Qt::UserRole).toInt());
    }
    QList<ResumeEmployeSemaine> tousEmplois;
    for (const ResumeEmployeSemaine &r : grouperParEmploye(m_creneauxSemaine)) {
        if (visibles.contains(r.idEmploye)) tousEmplois.append(r);
    }
    if (tousEmplois.isEmpty()) {
        Fenetre::information(m_parent, "Exporter", "Aucun planning à exporter pour cette semaine.");
        return;
    }
    auto doc = std::make_shared<DocEmploisTemps>(tousEmplois, lundi);   // remplacé quand on choisit « Un seul employé »

    // Même page d'export que « Exporter les employés » : aperçu des feuilles A4 + réglages
    QDialog dlg(m_parent);
    dlg.setWindowTitle("Dar el san3aa — Exporter les plannings");
    dlg.resize(1040, 780);
    dlg.setStyleSheet(
        "QDialog { background: #FAF6EF; font-family: 'DS Manrope'; }"
        "QLabel { color: #16363A; font-size: 13px; background: transparent; }"
        "QFrame#carteReglages { background: white; border: 1px solid #EAE2D5; border-radius: 16px; }"
        "QFrame#carteReglages QLabel { border: none; }"
        "QLabel#titreCarte { color: #13878A; font-size: 16px; font-weight: bold; }"
        "QLabel#libelle { color: #16363A; font-size: 13px; font-weight: 600; }"
        "QRadioButton { color: #16363A; font-size: 13px; spacing: 8px; padding: 3px 0; }"
        "QSpinBox { background: #FAF6EF; border: 1px solid #EAE2D5; border-radius: 8px; min-height: 34px; padding: 0 8px; color: #13878A; }"
        "QScrollArea { background: transparent; border: none; }"
        "QWidget#feuilles { background: transparent; }"
    );

    auto *principal = new QVBoxLayout(&dlg);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);

    // Bandeau
    auto *entete = new QFrame(&dlg);
    entete->setFixedHeight(86);
    entete->setStyleSheet("QFrame { border: none; background: #13878A; }");
    auto *layE = new QVBoxLayout(entete);
    layE->setContentsMargins(28, 12, 28, 12);
    layE->setSpacing(2);
    auto *lblTitre = new QLabel("Exporter les plannings", entete);
    lblTitre->setStyleSheet("color: white; font-family:'DS Playfair'; font-size: 24px; font-weight: bold; background: transparent;");
    auto *lblSous = new QLabel("Tous les employés affichés ou un seul · aperçu, exemplaires, PDF", entete);
    lblSous->setStyleSheet("color: rgba(255,255,255,0.88); font-size: 13px; background: transparent;");
    layE->addWidget(lblTitre);
    layE->addWidget(lblSous);
    principal->addWidget(entete);

    // Aperçu des feuilles
    auto *apercu = new QScrollArea(&dlg);
    apercu->setWidgetResizable(true);
    apercu->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *feuilles = new QWidget;
    feuilles->setObjectName("feuilles");
    auto *pile = new QVBoxLayout(feuilles);
    pile->setContentsMargins(24, 24, 24, 24);
    pile->setSpacing(24);
    const int largeurApercu = 540;
    const double ratio = qApp->devicePixelRatio();
    auto remplirApercu = [&]() {
        while (QLayoutItem *it = pile->takeAt(0)) {
            if (it->widget())
                it->widget()->deleteLater();
            delete it;
        }
        for (int i = 0; i < doc->nombrePages(); ++i) {
            QImage img = doc->imagePage(i, largeurApercu * ratio / double(E_LARGEUR));
            img.setDevicePixelRatio(ratio);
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
    };
    apercu->setWidget(feuilles);

    // Carte des réglages
    auto *carte = new QFrame(&dlg);
    carte->setObjectName("carteReglages");
    carte->setFixedWidth(330);
    auto *layC = new QVBoxLayout(carte);
    layC->setContentsMargins(20, 18, 20, 18);
    layC->setSpacing(10);
    auto *titreCarte = new QLabel("Réglages", carte);
    titreCarte->setObjectName("titreCarte");
    layC->addWidget(titreCarte);
    auto *resume = new QLabel(carte);
    resume->setWordWrap(true);
    layC->addWidget(resume);

    // Portée de l'export : tous les employés affichés, ou un seul employé choisi dans la liste
    auto *lblPortee = new QLabel("Employés à exporter", carte);
    lblPortee->setObjectName("libelle");
    layC->addWidget(lblPortee);
    auto *rTous = new QRadioButton(QString("Tous les employés (%1)").arg(tousEmplois.size()), carte);
    auto *rUn = new QRadioButton("Un seul employé", carte);
    rTous->setChecked(true);
    auto *groupePortee = new QButtonGroup(&dlg);
    groupePortee->addButton(rTous, 0);
    groupePortee->addButton(rUn, 1);
    layC->addWidget(rTous);
    layC->addWidget(rUn);
    auto *choixEmp = new QComboBox(carte);
    for (const ResumeEmployeSemaine &e : tousEmplois)
        choixEmp->addItem(QIcon(photoRonde(e.idEmploye, 24, QColor("#C4ECE2"), 2)),
                          QString("%1 — %2").arg(nomPhoto(e.idEmploye), e.nomComplet).trimmed(), e.idEmploye);
    styleCombo(choixEmp);
    choixEmp->setIconSize(QSize(24, 24));
    choixEmp->setEnabled(false);
    // Si une ligne est sélectionnée dans le tableau, on la propose d'office
    {
        const QModelIndexList sel = m_edtTableEmployes->selectionModel()->selectedRows();
        if (!sel.isEmpty()) {
            if (auto *itId = m_edtTableEmployes->item(sel.first().row(), 0)) {
                const int k = choixEmp->findData(itId->data(Qt::UserRole).toInt());
                if (k >= 0)
                    choixEmp->setCurrentIndex(k);
            }
        }
    }
    layC->addWidget(choixEmp);

    auto *lblCopies = new QLabel("Nombre d'exemplaires", carte);
    lblCopies->setObjectName("libelle");
    layC->addWidget(lblCopies);
    auto *copies = new QSpinBox(carte);
    copies->setRange(1, 99);
    copies->setValue(1);
    copies->setSuffix(" exemplaire(s)");
    layC->addWidget(copies);

    auto *lblFormat = new QLabel("Format", carte);
    lblFormat->setObjectName("libelle");
    layC->addWidget(lblFormat);
    auto *sPdf = new QRadioButton("PDF — un document à envoyer ou imprimer", carte);
    sPdf->setChecked(true);
    layC->addWidget(sPdf);

    auto *info = new QLabel(carte);
    info->setWordWrap(true);
    info->setStyleSheet("color: #4B6461; font-size: 12px;");
    layC->addWidget(info);
    layC->addStretch();

    auto majInfo = [&]() {
        const int pages = doc->nombrePages();
        const int n = copies->value();
        info->setText(QString("Un seul fichier PDF de <b>%1 page(s)</b> (%2 exemplaire(s) × %3 page(s)).")
                          .arg(pages * n).arg(n).arg(pages));
    };

    // Reconstruit le document (et l'aperçu) selon « Tous » / « Un seul employé »
    auto appliquerPortee = [&]() {
        QList<ResumeEmployeSemaine> choisis;
        if (rUn->isChecked()) {
            const int idChoisi = choixEmp->currentData().toInt();
            for (const ResumeEmployeSemaine &e : tousEmplois)
                if (e.idEmploye == idChoisi)
                    choisis << e;
            resume->setText(QString("<b>1 employé</b> · 1 page A4 : le planning détaillé de <b>%1</b>, jour par jour.")
                                .arg(choisis.isEmpty() ? QString() : choisis.first().nomComplet.toHtmlEscaped()));
        } else {
            choisis = tousEmplois;
        }
        doc = std::make_shared<DocEmploisTemps>(choisis, lundi);
        if (!rUn->isChecked())
            resume->setText(QString("<b>%1 employé(s)</b> · %2 page(s) A4 (%3 employés par page) · semaine du %4 au %5.")
                                .arg(doc->nombreEmployes()).arg(doc->nombrePages()).arg(DocEmploisTemps::LIGNES_PAR_PAGE)
                                .arg(lundi.toString("dd/MM/yyyy"), lundi.addDays(5).toString("dd/MM/yyyy")));
        choixEmp->setEnabled(rUn->isChecked());
        remplirApercu();
        majInfo();
    };
    appliquerPortee();
    connect(copies, &QSpinBox::valueChanged, &dlg, majInfo);
    connect(groupePortee, &QButtonGroup::idClicked, &dlg, appliquerPortee);
    connect(choixEmp, &QComboBox::currentIndexChanged, &dlg, appliquerPortee);

    auto *milieu = new QWidget(&dlg);
    auto *layM = new QHBoxLayout(milieu);
    layM->setContentsMargins(28, 20, 24, 20);
    layM->setSpacing(20);
    layM->addWidget(apercu, 1);
    layM->addWidget(carte);
    principal->addWidget(milieu, 1);

    // Barre du bas : Annuler / Exporter
    auto *bas = new QFrame(&dlg);
    bas->setFixedHeight(66);
    bas->setStyleSheet("QFrame { background: white; border-top: 1px solid #EAE2D5; }");
    auto *layB = new QHBoxLayout(bas);
    layB->setContentsMargins(28, 0, 28, 0);
    layB->setSpacing(12);
    auto *btnAnnuler = new QPushButton("Annuler", bas);
    btnAnnuler->setCursor(Qt::PointingHandCursor);
    btnAnnuler->setStyleSheet(
        "QPushButton { background: #F3EDE3; color: #16363A; font-weight: 600; font-size: 13px; border: none; border-radius: 8px; min-height: 38px; padding: 0 24px; }"
        "QPushButton:hover { background: #F3EDE3; }");
    auto *btnExporter = new QPushButton("Exporter", bas);
    btnExporter->setCursor(Qt::PointingHandCursor);
    btnExporter->setDefault(true);
    btnExporter->setStyleSheet(
        "QPushButton { background: #0F6F74; color: white; font-weight: bold; font-size: 13px; border: none; border-radius: 8px; min-height: 38px; padding: 0 28px; }"
        "QPushButton:hover { background: #13878A; }");
    layB->addStretch();
    layB->addWidget(btnAnnuler);
    layB->addWidget(btnExporter);
    principal->addWidget(bas);

    connect(btnAnnuler, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(btnExporter, &QPushButton::clicked, &dlg, [&]() {
        const int n = copies->value();
        const int idUnique = rUn->isChecked() ? choixEmp->currentData().toInt() : -1;   // -1 = tous les employés
        const QString nomParDefaut = QDir::homePath()
                                     + (idUnique >= 0 ? "/emploi_du_temps_" + nomPhoto(idUnique) + "_" : QString("/emplois_du_temps_"))
                                     + lundi.toString("yyyy-MM-dd");
        QString f = QFileDialog::getSaveFileName(&dlg, "Enregistrer en PDF", nomParDefaut + ".pdf", "Document PDF (*.pdf)");
        if (f.isEmpty())
            return;
        if (!f.endsWith(".pdf", Qt::CaseInsensitive))
            f += ".pdf";
        QString err;
        if (!doc->exporterPdf(f, n, &err)) {
            Fenetre::critical(&dlg, "Exporter", err);
            return;
        }
        if (Fenetre::question(&dlg, "Exporter", "Fichier enregistré :\n" + QDir::toNativeSeparators(f)
                                                        + "\n\nL'ouvrir maintenant ?") == QMessageBox::Yes)
            QDesktopServices::openUrl(QUrl::fromLocalFile(f));
        dlg.accept();
    });

    dlg.exec();
}

void EmployeInterface::exporterEmployes()
{
    QSqlQuery q = Employe::listerPourExport();
    if (!q.isActive()) {
        afficherErreur(m_parent, "Export impossible", "Impossible de lire les données.", q.lastError().text());
        return;
    }
    const QList<LigneEmploye> tous = lireEmployes(q);
    // Même page « Imprimer » que Produits : aperçu + Réglages, format PDF / PNG / imprimante / Excel
    auto *contenu = new QComboBox;
    contenu->addItem("Tous les employés", -1);
    contenu->insertSeparator(1);
    for (const LigneEmploye &e : tous)
        contenu->addItem(QString("Fiche : %1 %2").arg(e.prenom, e.nom), e.id);
    contenu->setMaxVisibleItems(14);

    auto creer = [contenu, tous](QString *resume) -> std::shared_ptr<ProduitInterface::DocumentImprimable> {
        const QLocale fr(QLocale::French);
        auto argent = [&fr](double v) { return fr.toString(v, 'f', 3) + " DT"; };
        const QString date = QDate::currentDate().toString("dd/MM/yyyy");
        const int choix = contenu->currentData().toInt();
        for (const LigneEmploye &e : tous) {
            if (e.id != choix) continue;
            auto doc = std::make_shared<DocumentSections>(
                e.prenom + " " + e.nom, "Fiche employé  ·  " + e.poste,
                QString("%1   ·   CIN %2   ·   Éditée le %3").arg(Identifiant::formater("EMP", e.id), e.cin, date));
            using C = DocumentSections::Case;
            doc->titreSection("Poste");
            doc->cases({C{"Poste", e.poste, QColor()}, C{"Catégorie", e.categorie, QColor()},
                        C{"Date d'embauche", e.dateEmb.isEmpty() ? QStringLiteral("—") : e.dateEmb, QColor()}});
            doc->titreSection("Coordonnées");
            doc->cases({C{"Téléphone", e.tel.isEmpty() ? QStringLiteral("—") : e.tel, QColor()},
                        C{"E-mail", e.email.isEmpty() ? QStringLiteral("—") : e.email, QColor()}});
            doc->cases({C{"Adresse", e.adresse.isEmpty() ? QStringLiteral("—") : e.adresse, QColor()}});
            doc->titreSection("Salaire");
            doc->cases({C{"Salaire de base", argent(e.salaire), QColor()}, C{"Prime", argent(e.prime), QColor()},
                        C{"Salaire net", argent(e.net), QColor("#13878A")}});
            doc->fin();
            *resume = QString("<b>Fiche de %1 %2</b> · %3 page(s) A4").arg(e.prenom, e.nom).arg(doc->nombrePages());
            return doc;
        }
        QList<TableauImprimable::Ligne> lignes;
        double masse = 0;
        for (const LigneEmploye &e : tous) {
            masse += e.net;
            lignes << TableauImprimable::Ligne{{Identifiant::formater("EMP", e.id), QColor("#13878A"), true},
                                               {e.prenom + " " + e.nom + "\nCIN " + e.cin, QColor(), true},
                                               {e.poste + (e.categorie.isEmpty() ? QString() : "\n" + e.categorie)},
                                               {e.tel.isEmpty() ? QStringLiteral("—") : e.tel},
                                               {e.email.isEmpty() ? QStringLiteral("—") : e.email},
                                               {argent(e.net), QColor("#13878A"), true}};
        }
        auto doc = std::make_shared<TableauImprimable>(
            "Employés", "Dar el san3aa  ·  Atelier de confection — équipe",
            QString("Édité le %1   ·   %2 employé(s)").arg(date).arg(lignes.size()),
            QList<TableauImprimable::Colonne>{{"N°", 10}, {"Employé", 22}, {"Poste", 18}, {"Téléphone", 14}, {"E-mail", 22}, {"Salaire net", 14}},
            lignes, QString("Masse salariale nette : %1").arg(argent(masse)));
        *resume = QString("<b>%1 employé(s)</b> · %2 page(s) A4").arg(lignes.size()).arg(doc->nombrePages());
        return doc;
    };
    ouvrirImpressionListe(ui->pageEmployes, "Imprimer les employés",
                          "Tous les employés ou la fiche d'un employé · PDF, PNG, imprimante ou Excel.",
                          QString("%1 employé(s)").arg(tous.size()),
                          {ProduitInterface::creerChamp("Contenu", contenu)}, creer, "employes_dar_el_san3aa");
}

// =============================================================================
//  Pointage RFID (Arduino) : partie GRAPHIQUE
//    - bouton « Badges RFID » dans la barre du haut (à gauche de la cloche)
//    - fenêtre : connexion au lecteur, badge -> employé, journal des passages, essai sans Arduino
//    - après chaque passage : page Présences relue (module Employés), notification (cloche)
//  La partie métier (QSerialPort + SQL) est dans employe.h / employe.cpp (classe PointageRfid).
// =============================================================================


// Bouton d'une page (Produits, Commandes, Employés) : même style que « Imprimer », pastille d'état à gauche
static const char *STYLE_BOUTON_ARDUINO =
    "QPushButton{background:white;color:#13878A;border:1px solid #DCD2C1;border-radius:10px;"
    "font-family:'DS Manrope';font-size:13px;font-weight:bold;padding:0 14px;}"
    "QPushButton:hover{background:#F3EDE3;border-color:#13878A;}";

static QIcon pastilleEtat(bool connecte)
{
    QPixmap px(QSize(20, 20) * 2);
    px.setDevicePixelRatio(2);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    if (connecte) {
        p.setBrush(QColor(46, 158, 91, 60));
        p.drawEllipse(QPointF(10, 10), 8, 8);
    }
    p.setBrush(connecte ? QColor("#2E9E5B") : QColor("#C9C0B2"));
    p.drawEllipse(QPointF(10, 10), 4.5, 4.5);
    return QIcon(px);
}

// Texte du bouton : « Badges RFID » + point vert / gris selon la connexion
static void majBoutonRfid(QPushButton *b, bool connecte)
{
    if (!b) return;
    b->setText("  Badges RFID");
    b->setIcon(pastilleEtat(connecte));
    b->setIconSize(QSize(20, 20));
    b->setToolTip(connecte ? "Lecteur RFID connecté : badges des employés, journal des passages"
                           : "Lecteur RFID non connecté : cliquer pour le connecter");
}

void MainWindow::integrerPointageRfid()
{
    QString erreur;
    if (!PointageRfid::preparerBase(&erreur))
        qWarning("Pointage RFID : %s", qPrintable(erreur));

    m_rfid = new PointageRfid(this);

    m_btnRfid = new QPushButton(ui->pageEmployes);   // page Employés, en haut à droite (placé par placerElementsEmployes)
    m_btnRfid->setCursor(Qt::PointingHandCursor);
    m_btnRfid->setStyleSheet(STYLE_BOUTON_ARDUINO);
    m_btnRfid->resize(150, 38);
    majBoutonRfid(m_btnRfid, false);
    m_btnRfid->show();
    connect(m_btnRfid, &QPushButton::clicked, this, &MainWindow::ouvrirPointageRfid);

    connect(m_rfid, &PointageRfid::etatChange, this, [this](bool connecte, const QString &) {
        majBoutonRfid(m_btnRfid, connecte);
    });
    connect(m_rfid, &PointageRfid::badgeTraite, this, &MainWindow::apresPointageRfid);

    // Pendant la recherche, les Arduino essayés sont réservés : si la balance n'a pas pu
    // se connecter à ce moment-là, elle réessaie quand la recherche est finie
    connect(m_rfid, &PointageRfid::rechercheTerminee, this, [this](bool) {
        if (m_balance && !m_balance->estConnecte())
            m_balance->connecter();
    });

    // connexion automatique (silencieuse), avant celle de la balance (1,5 s)
    QTimer::singleShot(300, this, [this]() { m_rfid->connecter(); });
}

// Après chaque passage : page Présences relue, notification (cloche)
void MainWindow::apresPointageRfid(const PointageRfid::Passage &p)
{
    if (m_employe && moduleActif(ui->pageEmployes))   // page Employés affichée : présences relues
        m_employe->actualiserTableau();

    if (!m_centreNotifs || (p.type != "ARRIVEE" && p.type != "DEPART" && p.type != "INCONNU"))
        return;
    NotificationApp n;
    n.cle = QString("rfid-%1-%2").arg(p.uid).arg(p.date.toMSecsSinceEpoch());
    n.categorie = "employe";
    n.titre = p.type == "ARRIVEE" ? "Arrivée : " + p.nomEmploye
              : p.type == "DEPART" ? "Départ : " + p.nomEmploye
                                   : "Badge inconnu : " + p.uid;
    n.message = p.message;
    n.module = "employes";
    n.cible = QString::number(p.idEmploye);
    n.date = p.date;
    m_centreNotifs->ajouter(n);
}

// =============================================================================
//  Fenêtre « Badges RFID »
// =============================================================================
void MainWindow::ouvrirPointageRfid()
{
    QDialog fenetre(this);
    fenetre.setWindowTitle("Pointage des employés : badges RFID");
    const FenetreArduino::Cadre cadre = FenetreArduino::construire(
        fenetre, "badge", "Pointage par badge", "Lecteur RFID RC522 + écran LCD (Arduino)",
        "L'employé passe son badge devant le lecteur.\n\n"
        "1er passage de la journée = arrivée, passage suivant = départ. L'écran du lecteur affiche la réponse.",
        QSize(1060, 700));
    auto *racine = cadre.contenu;
    auto *etat = cadre.etat;
    auto *comboPort = cadre.port;
    auto *btnConnecter = cadre.connecter;
    racine->addWidget(FenetreArduino::entete("Badges des employés",
                                             "Associez un badge à un employé : ses arrivées et départs se notent tout seuls"));

    auto majConnexion = [=]() {
        const bool c = m_rfid->estConnecte();
        if (c)
            etat->setText(QString("<b style='color:#9BE7B5'>●</b> Lecteur connecté sur <b>%1</b>").arg(m_rfid->port()));
        else if (m_rfid->enRecherche())
            etat->setText("<b style='color:#FFE08A'>●</b> Recherche du lecteur...");
        else
            etat->setText(QString("<b style='color:#FFB38A'>●</b> Non connecté %1")
                              .arg(m_rfid->derniereErreur().isEmpty() ? "" : "· " + m_rfid->derniereErreur()));
        btnConnecter->setText(c ? "Déconnecter" : "Connecter");
        btnConnecter->setEnabled(!m_rfid->enRecherche());
        comboPort->setEnabled(!c && !m_rfid->enRecherche());
        if (!c) {
            const QString avant = comboPort->currentText();
            comboPort->clear();
            comboPort->addItem("Détection automatique");
            comboPort->addItems(PointageRfid::portsDisponibles());
            const int i = comboPort->findText(avant);
            if (i >= 0) comboPort->setCurrentIndex(i);
        }
    };
    connect(btnConnecter, &QPushButton::clicked, &fenetre, [=]() {
        if (m_rfid->estConnecte())
            m_rfid->deconnecter();
        else
            m_rfid->connecter(comboPort->currentIndex() > 0 ? comboPort->currentText() : QString());
        majConnexion();
    });
    connect(m_rfid, &PointageRfid::etatChange, &fenetre, [=](bool, const QString &) { majConnexion(); });
    majConnexion();

    // ---------- Badge -> employé ----------
    auto *carteBadges = new QFrame;
    carteBadges->setObjectName("carte");
    auto *colBadges = new QVBoxLayout(carteBadges);
    colBadges->setContentsMargins(20, 16, 20, 16);
    colBadges->setSpacing(12);
    auto *dernier = new QLabel;
    colBadges->addWidget(dernier);
    auto *ligneAssoc = new QHBoxLayout;
    auto *comboEmploye = new QComboBox;
    comboEmploye->setMinimumWidth(200);
    comboEmploye->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    ligneAssoc->setSpacing(8);
    auto *btnAssocier = new QPushButton("Associer le badge lu");
    btnAssocier->setObjectName("principal");
    auto *btnRetirer = new QPushButton("Retirer");
    ligneAssoc->addWidget(new QLabel("Employé :"));
    ligneAssoc->addWidget(comboEmploye, 1);
    ligneAssoc->addWidget(btnAssocier);
    ligneAssoc->addWidget(btnRetirer);
    colBadges->addLayout(ligneAssoc);
    racine->addWidget(carteBadges);

    auto majDernier = [=]() {
        const QString uid = m_rfid->dernierUid();
        dernier->setText(uid.isEmpty()
                             ? "Dernier badge lu : <i>aucun</i> (passez un badge devant le lecteur)"
                             : QString("Dernier badge lu : <b>%1</b>").arg(uid));
        btnAssocier->setEnabled(!uid.isEmpty() && comboEmploye->count() > 0);
    };
    auto remplirEmployes = [=]() {
        const int avant = comboEmploye->currentData().toInt();
        comboEmploye->clear();
        for (const PointageRfid::Badge &b : PointageRfid::badges())
            comboEmploye->addItem(QString("%1  ·  %2").arg(b.nomEmploye,
                                                           b.uid.isEmpty() ? "sans badge" : "badge " + b.uid),
                                  b.idEmploye);
        const int i = comboEmploye->findData(avant);
        if (i >= 0) comboEmploye->setCurrentIndex(i);
        majDernier();
    };
    connect(btnAssocier, &QPushButton::clicked, &fenetre, [=, &fenetre]() {
        QString err;
        if (!PointageRfid::associer(comboEmploye->currentData().toInt(), m_rfid->dernierUid(), &err))
            QMessageBox::warning(&fenetre, "Badge RFID", "Association impossible :\n" + err);
        remplirEmployes();
    });
    connect(btnRetirer, &QPushButton::clicked, &fenetre, [=, &fenetre]() {
        QString err;
        if (!PointageRfid::associer(comboEmploye->currentData().toInt(), QString(), &err))
            QMessageBox::warning(&fenetre, "Badge RFID", "Impossible de retirer le badge :\n" + err);
        remplirEmployes();
    });
    remplirEmployes();

    // ---------- Journal des passages ----------
    racine->addWidget(FenetreArduino::section("Derniers passages"));
    auto *journal = new QListWidget;
    journal->setMinimumHeight(120);
    racine->addWidget(journal, 1);
    auto ajouterAuJournal = [=](const PointageRfid::Passage &p) {
        const QString icone = p.type == "ARRIVEE" ? "→" : p.type == "DEPART" ? "←" : p.type == "DEJA" ? "·" : "✕";
        auto *item = new QListWidgetItem(QString("%1   %2   %3").arg(p.date.toString("HH:mm:ss"), icone, p.message));
        item->setForeground(QColor(p.type == "ARRIVEE" ? "#3F7A58" : p.type == "DEPART" ? "#13878A"
                                   : p.type == "DEJA" ? "#8C918A" : "#C0392B"));
        journal->insertItem(0, item);
    };
    for (int i = m_rfid->journal().size() - 1; i >= 0; --i)
        ajouterAuJournal(m_rfid->journal()[i]);
    connect(m_rfid, &PointageRfid::badgeTraite, &fenetre, [=](const PointageRfid::Passage &p) {
        ajouterAuJournal(p);
        remplirEmployes();
    });

    // ---------- Essai sans Arduino ----------
    auto *ligneEssai = new QHBoxLayout;
    auto *uidEssai = new QLineEdit;
    uidEssai->setPlaceholderText("UID d'un badge, ex : A34F129B");
    auto *btnEssai = new QPushButton("Simuler un passage");
    auto *texteEssai = new QLabel("Essai sans lecteur :");
    ligneEssai->addWidget(texteEssai);
    ligneEssai->addWidget(uidEssai, 1);
    ligneEssai->addWidget(btnEssai);
    FenetreArduino::cacherEssai(&fenetre, {texteEssai, uidEssai, btnEssai});
    racine->addLayout(ligneEssai);
    connect(btnEssai, &QPushButton::clicked, &fenetre, [=]() {
        const QString uid = uidEssai->text().trimmed().toUpper();
        if (!uid.isEmpty())
            m_rfid->traiterBadge(uid);
    });


    fenetre.exec();
}
