// v49 : palette de commandes (Ctrl + K) — voir palettecommandes.h
#include "palettecommandes.h"
#include "langue.h"

#include <QDialog>
#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QTimer>
#include <QVariantAnimation>
#include <QVBoxLayout>

namespace PaletteCommandes {
namespace {
QString simple(QString t)
{
    t = t.normalized(QString::NormalizationForm_D);
    QString r;
    for (const QChar c : t) if (c.category() != QChar::Mark_NonSpacing) r += c.toLower();
    return r;
}

class Clavier : public QObject
{
public:
    Clavier(QListWidget *l, QDialog *d) : QObject(d), m_l(l), m_d(d) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() != QEvent::KeyPress) return QObject::eventFilter(o, e);
        auto *k = static_cast<QKeyEvent *>(e);
        int i = m_l->currentRow();
        auto visible = [this](int r) { return r >= 0 && r < m_l->count() && !m_l->item(r)->isHidden(); };
        if (k->key() == Qt::Key_Down || k->key() == Qt::Key_Up) {
            const int pas = k->key() == Qt::Key_Down ? 1 : -1;
            for (int r = i + pas; r >= 0 && r < m_l->count(); r += pas)
                if (visible(r)) { m_l->setCurrentRow(r); break; }
            return true;
        }
        if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
            if (visible(i)) { m_d->setProperty("choix", i); m_d->accept(); }
            return true;
        }
        return QObject::eventFilter(o, e);
    }
private:
    QListWidget *m_l;
    QDialog *m_d;
};
}

void ouvrir(QWidget *fenetre, const QList<Commande> &commandes)
{
    QDialog d(fenetre);
    d.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    d.setAttribute(Qt::WA_TranslucentBackground);
    d.setStyleSheet(R"(
        QFrame#fondPalette { background:#FFFDF8; border:1px solid #EAE2D5; border-radius:16px; }
        QLineEdit { background:transparent; border:none; border-bottom:1px solid #EAE2D5; padding:12px 16px;
                    font-family:'DS Manrope'; font-size:16px; color:#16363A; }
        QListWidget { background:transparent; border:none; outline:0; font-family:'DS Manrope'; font-size:13px; padding:6px; }
        QListWidget::item { color:#16363A; padding:9px 12px; border-radius:9px; }
        QListWidget::item:selected { background:#13878A; color:#FFFDF8; }
        QListWidget::item:hover:!selected { background:#F3EDE3; }
        QLabel#aidePalette { color:#5AA29B; font-family:'DS Manrope'; font-size:11px; padding:6px 16px 10px 16px; }
    )");
    auto *cadre = new QVBoxLayout(&d);
    cadre->setContentsMargins(14, 12, 14, 18);
    auto *fond = new QFrame;
    fond->setObjectName("fondPalette");
    auto *ombre = new QGraphicsDropShadowEffect(fond);
    ombre->setBlurRadius(30);
    ombre->setOffset(0, 10);
    ombre->setColor(QColor(11, 79, 85, 70));
    fond->setGraphicsEffect(ombre);
    cadre->addWidget(fond);
    auto *v = new QVBoxLayout(fond);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    auto *champ = new QLineEdit;
    champ->setPlaceholderText(Langue::tr("Aller à un module ou lancer une action..."));
    v->addWidget(champ);
    auto *liste = new QListWidget;
    liste->setFixedHeight(300);
    for (const Commande &c : commandes) {
        auto *it = new QListWidgetItem(Langue::tr(c.titre) + "    ·  " + Langue::tr(c.groupe));
        it->setData(Qt::UserRole, simple(Langue::tr(c.titre) + " " + c.titre + " " + c.groupe + " " + c.motsCles));
        liste->addItem(it);
    }
    liste->setCurrentRow(0);
    v->addWidget(liste);
    auto *aide = new QLabel(Langue::tr("Entrée : ouvrir   ·   flèches : choisir   ·   Échap : fermer"));
    aide->setObjectName("aidePalette");
    v->addWidget(aide);
    champ->installEventFilter(new Clavier(liste, &d));
    QObject::connect(champ, &QLineEdit::textChanged, &d, [liste](const QString &t) {
        const QStringList mots = simple(t).split(' ', Qt::SkipEmptyParts);
        int premier = -1;
        for (int i = 0; i < liste->count(); ++i) {
            const QString cle = liste->item(i)->data(Qt::UserRole).toString();
            bool ok = true;
            for (const QString &m : mots) if (!cle.contains(m)) { ok = false; break; }
            liste->item(i)->setHidden(!ok);
            if (ok && premier < 0) premier = i;
        }
        liste->setCurrentRow(premier);
    });
    QObject::connect(liste, &QListWidget::itemClicked, &d, [&d, liste](QListWidgetItem *it) {
        d.setProperty("choix", liste->row(it));
        d.accept();
    });
    d.resize(560, 420);
    if (fenetre) {
        const QRect z = fenetre->window()->frameGeometry();
        d.move(z.center().x() - d.width() / 2, z.top() + z.height() / 5);
    }
    // apparition : léger zoom + fondu (« pop »)
    d.setWindowOpacity(0);
    auto *a = new QVariantAnimation(&d);
    a->setDuration(180);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    QObject::connect(a, &QVariantAnimation::valueChanged, &d, [&d](const QVariant &x) { d.setWindowOpacity(x.toDouble()); });
    QTimer::singleShot(0, a, [a] { a->start(); });
    champ->setFocus();
    if (d.exec() != QDialog::Accepted) return;
    const int i = d.property("choix").toInt();
    if (i >= 0 && i < commandes.size() && commandes[i].action) {
        auto action = commandes[i].action;
        QTimer::singleShot(0, fenetre, action);
    }
}
}
