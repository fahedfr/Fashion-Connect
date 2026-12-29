// Fenêtres de confirmation communes à tous les modules (voir confirmation.h)
#include "confirmation.h"
#include "langue.h"

#include <QApplication>
#include <QDialog>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QScreen>
#include <QTimer>
#include <QToolButton>
#include <QVariantAnimation>
#include <QVBoxLayout>

namespace Confirmation {
namespace {

// ---------------------------------------------------------------------------
//  Fenêtre de confirmation (modèle du reel « Stop designing Are you sure? pop-ups »)
// ---------------------------------------------------------------------------
struct Bouton { QString texte; QString role; };   // role : secondaire, principal, danger

const char *STYLE_BOITE = R"(
QFrame#boiteConfirm { background:#FFFDF8; border:1px solid #EAE2D5; border-radius:16px; }
QLabel#titreConfirm { color:#16363A; font-family:'DS Manrope'; font-size:18px; font-weight:800; background:transparent; }
QLabel#texteConfirm { color:#4B6461; font-family:'DS Manrope'; font-size:13px; background:transparent; }
QToolButton#croixConfirm { background:transparent; border:none; border-radius:14px; color:#5AA29B; font-size:13px; font-weight:bold; }
QToolButton#croixConfirm:hover { background:#F3EDE3; color:#13878A; }
QPushButton { font-family:'DS Manrope'; font-size:13px; font-weight:700; border-radius:9px; padding:0 18px; min-height:38px; }
QPushButton[role="secondaire"] { background:#FFFDF8; color:#13878A; border:1px solid #DCD2C1; }
QPushButton[role="secondaire"]:hover { background:#F3EDE3; }
QPushButton[role="principal"] { background:#13878A; color:#FFFDF8; border:none; }
QPushButton[role="principal"]:hover { background:#0F6F74; }
QPushButton[role="danger"] { background:#B4432F; color:#FFFDF8; border:none; }
QPushButton[role="danger"]:hover { background:#9A3626; }
)";

class Poignee : public QObject
{
public:
    explicit Poignee(QWidget *f) : QObject(f), m_f(f) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::MouseButtonPress) {
            m_ecart = static_cast<QMouseEvent *>(e)->globalPosition().toPoint() - m_f->pos();
            m_tire = true;
        } else if (e->type() == QEvent::MouseMove && m_tire) {
            m_f->move(static_cast<QMouseEvent *>(e)->globalPosition().toPoint() - m_ecart);
        } else if (e->type() == QEvent::MouseButtonRelease) {
            m_tire = false;
        }
        return QObject::eventFilter(o, e);
    }
private:
    QWidget *m_f;
    QPoint m_ecart;
    bool m_tire = false;
};

QString puce(const QString &nom)   // le nom de l'élément, surligné menthe (comme « Project brief.pdf »)
{
    return QString("<span style=\"background:#C4ECE2;color:#0F6F74;font-weight:700;\">&nbsp;%1&nbsp;</span>")
        .arg(nom.toHtmlEscaped());
}

// renvoie l'index du bouton cliqué, -1 = croix / Échap / Annuler implicite
int boite(QWidget *parent, const QString &titre, const QString &texteHtml, const QList<Bouton> &boutons)
{
    if (!parent) parent = QApplication::activeWindow();
    QDialog f(parent);
    f.setWindowTitle(titre);
    f.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    f.setAttribute(Qt::WA_TranslucentBackground);
    f.setStyleSheet(STYLE_BOITE);
    auto *cadre = new QVBoxLayout(&f);
    cadre->setContentsMargins(14, 12, 14, 18);
    auto *b = new QFrame;
    b->setObjectName("boiteConfirm");
    auto *ombre = new QGraphicsDropShadowEffect(b);
    ombre->setBlurRadius(28);
    ombre->setOffset(0, 8);
    ombre->setColor(QColor(11, 79, 85, 60));
    b->setGraphicsEffect(ombre);
    cadre->addWidget(b);
    b->installEventFilter(new Poignee(&f));

    auto *col = new QVBoxLayout(b);
    col->setContentsMargins(24, 20, 16, 20);
    col->setSpacing(10);
    auto *haut = new QHBoxLayout;
    auto *t = new QLabel(Langue::tr(titre));
    t->setObjectName("titreConfirm");
    haut->addWidget(t, 1);
    auto *croix = new QToolButton;
    croix->setObjectName("croixConfirm");
    croix->setText(QStringLiteral("✕"));
    croix->setFixedSize(28, 28);
    croix->setCursor(Qt::PointingHandCursor);
    QObject::connect(croix, &QToolButton::clicked, &f, &QDialog::reject);
    haut->addWidget(croix, 0, Qt::AlignTop);
    col->addLayout(haut);
    auto *txt = new QLabel(texteHtml);
    txt->setObjectName("texteConfirm");
    txt->setWordWrap(true);
    txt->setTextFormat(Qt::RichText);
    txt->setFixedWidth(400);
    auto *ligneTexte = new QHBoxLayout;
    ligneTexte->setContentsMargins(0, 0, 8, 0);
    ligneTexte->addWidget(txt);
    col->addLayout(ligneTexte);
    col->addSpacing(8);

    auto *bas = new QHBoxLayout;
    bas->setContentsMargins(0, 0, 8, 0);
    bas->setSpacing(10);
    bas->addStretch();
    int clique = -1;
    for (int i = 0; i < boutons.size(); ++i) {
        auto *bt = new QPushButton(Langue::tr(boutons[i].texte));
        bt->setProperty("role", boutons[i].role);
        bt->setCursor(Qt::PointingHandCursor);
        bt->setAutoDefault(false);
        if (i == boutons.size() - 1) bt->setDefault(true);
        QObject::connect(bt, &QPushButton::clicked, &f, [&f, &clique, i] { clique = i; f.accept(); });
        bas->addWidget(bt);
    }
    col->addLayout(bas);

    f.adjustSize();
    QWidget *ref = parent ? parent->window() : nullptr;
    const QRect zone = ref ? ref->frameGeometry()
                           : (QApplication::primaryScreen() ? QApplication::primaryScreen()->availableGeometry() : QRect());
    const QPoint fin = zone.isValid() ? zone.center() - QPoint(f.width() / 2, f.height() / 2) : f.pos();
    // apparition douce : monte de 12 px en fondu (200 ms)
    f.move(fin + QPoint(0, 12));
    f.setWindowOpacity(0.0);
    auto *a = new QVariantAnimation(&f);
    a->setDuration(200);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(a, &QVariantAnimation::valueChanged, &f, [&f, fin](const QVariant &v) {
        const double t = v.toDouble();
        f.setWindowOpacity(t);
        f.move(fin + QPoint(0, qRound(12 * (1 - t))));
    });
    QTimer::singleShot(0, a, [a] { a->start(); });
    f.exec();
    return clique;
}

} // namespace

bool supprimer(QWidget *parent, const QString &quoi, const QString &nom)
{
    return boite(parent, QString("Supprimer %1 ?").arg(quoi),
                 Langue::tr("%1 sera effacé pour de bon. Cette action est définitive.").arg(puce(nom)),
                 {{"Annuler", "secondaire"}, {QString("Supprimer %1").arg(quoi), "danger"}}) == 1;
}

bool confirmerDeconnexion(QWidget *parent, const QString &utilisateur)
{
    return boite(parent, "Se déconnecter ?",
                 Langue::tr("La session de %1 va se fermer. Le travail enregistré reste dans l'application.")
                     .arg(puce(utilisateur)),
                 {{"Annuler", "secondaire"}, {"Se déconnecter", "danger"}}) == 1;
}

bool confirmerAction(QWidget *parent, const QString &titre, const QString &texte, const QString &action, bool danger)
{
    return boite(parent, titre, texte, {{"Annuler", "secondaire"}, {action, danger ? "danger" : "principal"}}) == 1;
}

} // namespace Confirmation
