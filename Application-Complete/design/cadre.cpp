// =============================================================================
//  MODULE DESIGN - même cadre pour toutes les fenêtres + relief 3D des cartes (voir cadre.h)
// =============================================================================
#include "cadre.h"
#include "fenetres.h"
#include "langue.h"
#include "parametres.h"   // ModeSombre : les infobulles suivent le mode sombre

#include <QAbstractItemView>
#include <QApplication>
#include <QBoxLayout>
#include <QColorDialog>
#include <QComboBox>
#include <QCursor>
#include <QDialog>
#include <QEvent>
#include <QFileDialog>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPrintDialog>
#include <QProgressDialog>
#include <QPushButton>
#include <QRadialGradient>
#include <QRegularExpression>
#include <QTimer>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QToolTip>
#include <QHash>
#include <QAbstractButton>
#include <QPalette>
#include <QtMath>

namespace {

// -----------------------------------------------------------------------------
//  Boutons du bas des fenêtres
// -----------------------------------------------------------------------------
enum Role { Aucun, Principal, Secondaire, Danger, Autre };

QString simplifier(QString t)
{
    t.remove('&');
    t = t.normalized(QString::NormalizationForm_D);
    QString r;
    for (const QChar c : t)
        if (c.category() != QChar::Mark_NonSpacing) r += c.toLower();
    return r.simplified();
}

Role roleDe(const QPushButton *b)
{
    const QString t = simplifier(Langue::texteOriginal(b));   // même rangement en arabe et en anglais
    if (t.isEmpty()) return Aucun;
    static const QStringList secondaires = {"annuler", "fermer", "retour", "precedent", "non", "plus tard", "quitter",
                                            "ignorer", "abandonner", "revenir"};
    static const QStringList dangers = {"supprimer", "refuser", "retirer", "effacer"};
    static const QStringList principaux = {"enregistrer", "valider", "confirmer", "ajouter", "creer", "imprimer",
                                           "envoyer", "suivant", "ok", "oui", "appliquer", "terminer", "generer",
                                           "exporter", "lancer", "commander", "accepter", "sauvegarder", "continuer",
                                           "utiliser", "payer", "encaisser", "signer", "mettre a jour", "telecharger",
                                           "passer", "demarrer", "reserver", "recevoir", "livrer", "expedier",
                                           "programmer", "planifier", "affecter", "verifier", "fabriquer"};
    auto commence = [&t](const QStringList &mots) {
        for (const QString &m : mots) {
            // le mot au début du libellé (après un symbole éventuel : « + Ajouter », « ✓ Valider »)
            static const QRegularExpression debut(QStringLiteral("^[^a-z0-9]*"));
            QString x = t;
            x.remove(debut);
            if (x == m || x.startsWith(m + ' ') || x.startsWith(m + ',') || x.startsWith(m + ':')) return true;
        }
        return false;
    };
    if (commence(secondaires)) return Secondaire;
    if (commence(dangers)) return Danger;
    if (commence(principaux)) return Principal;
    return Autre;
}

QBoxLayout *layoutContenant(QLayout *racine, QWidget *w)
{
    if (!racine) return nullptr;
    if (racine->indexOf(w) >= 0) return qobject_cast<QBoxLayout *>(racine);
    for (int i = 0; i < racine->count(); ++i) {
        QLayoutItem *it = racine->itemAt(i);
        if (QLayout *l = it->layout())
            if (QBoxLayout *r = layoutContenant(l, w)) return r;
        if (QWidget *enfant = it->widget())
            if (enfant->layout())
                if (QBoxLayout *r = layoutContenant(enfant->layout(), w)) return r;
    }
    return nullptr;
}

// Largeur minimale d'un bouton = son texte (et son icône) : il n'est jamais coupé quand la rangée est serrée
QString largeurTexte(const QPushButton *b, int marge = -1)
{
    QFont f("DS Manrope");
    f.setPixelSize(13);
    f.setWeight(QFont::Bold);
    const int texte = QFontMetrics(f).horizontalAdvance(b->text()) + 4 + (b->icon().isNull() ? 0 : b->iconSize().width() + 6);
    return marge < 0 ? QString("QPushButton{min-width:%1px;}").arg(qMax(110, texte))
                     : QString("QPushButton{min-width:%1px;padding:0 %2px;}").arg(texte).arg(marge);
}

void appliquerStyle(QPushButton *b, Role r)
{
    const QString role = r == Principal ? "principal" : (r == Danger ? "danger" : "secondaire");
    b->setProperty("role", role);
    b->setStyleSheet(Fenetre::styleBouton(role) + largeurTexte(b));
    b->setFixedHeight(Fenetre::HAUTEUR_BOUTON);
    b->setCursor(Qt::PointingHandCursor);
}

// Beaucoup de boutons dans une fenêtre étroite : marges réduites plutôt que des textes coupés
void serrerRangee(QBoxLayout *l, int place)
{
    QList<QPushButton *> boutons;
    int total = 0;
    for (int i = 0; i < l->count(); ++i)
        if (auto *b = qobject_cast<QPushButton *>(l->itemAt(i)->widget())) {
            if (b->isHidden() || !b->property("role").isValid()) continue;
            boutons << b;
            total += b->sizeHint().width() + l->spacing();
        }
    if (total <= place) return;
    for (QPushButton *b : boutons)
        b->setStyleSheet(Fenetre::styleBouton(b->property("role").toString()) + largeurTexte(b, 8));
}

// Une rangée de boutons (rien d'autre) : Supprimer | ressort | Autres, Annuler... | principal
void ranger(QBoxLayout *l)
{
    if (!l || (l->direction() != QBoxLayout::LeftToRight && l->direction() != QBoxLayout::RightToLeft)) return;
    QList<QPushButton *> boutons;
    for (int i = 0; i < l->count(); ++i) {
        QLayoutItem *it = l->itemAt(i);
        if (it->spacerItem()) continue;
        auto *b = qobject_cast<QPushButton *>(it->widget());
        if (!b) return;                       // un autre élément (total, case à cocher...) : on ne range pas
        boutons << b;
    }
    if (boutons.size() < 2) return;
    QList<QPushButton *> dangers, autres, secondaires, principaux;
    for (QPushButton *b : boutons) {
        switch (roleDe(b)) {
        case Danger: dangers << b; break;
        case Secondaire: secondaires << b; break;
        case Principal: principaux << b; break;
        default: autres << b; break;
        }
    }
    if (principaux.isEmpty()) return;          // pas de bouton principal : l'ordre du module est gardé
    while (l->count() > 0) {
        QLayoutItem *it = l->takeAt(0);
        if (!it->widget()) delete it;
        else delete it;                        // le widget reste enfant de la fenêtre, on le replace juste après
    }
    for (QPushButton *b : dangers) l->addWidget(b);
    l->addStretch(1);
    for (QPushButton *b : autres) l->addWidget(b);
    for (QPushButton *b : secondaires) l->addWidget(b);
    for (QPushButton *b : principaux) l->addWidget(b);
    l->setSpacing(10);
}

bool fenetreExclue(QDialog *d)
{
    return qobject_cast<QMessageBox *>(d) || qobject_cast<QFileDialog *>(d) || qobject_cast<QPrintDialog *>(d)
           || qobject_cast<QColorDialog *>(d) || qobject_cast<QProgressDialog *>(d) || qobject_cast<QInputDialog *>(d)
           || d->findChild<QFrame *>("boiteFenetre");   // fenêtres de message communes : déjà au bon style
}

void uniformiser(QDialog *d)
{
    if (d->property("_cadreFait").toBool() || fenetreExclue(d)) return;
    d->setProperty("_cadreFait", true);
    // la fenêtre prend d'abord sa vraie taille : sinon les boutons du milieu passent pour ceux du bas
    const QSize voulue = d->property("tailleVoulue").toSize();
    if (voulue.isValid() && d->screen())
        d->resize(voulue.boundedTo(d->screen()->availableGeometry().size() - QSize(24, 48)));
    if (d->layout()) d->layout()->activate();
    const int h = d->height();
    QList<QBoxLayout *> rangees;
    for (QPushButton *b : d->findChildren<QPushButton *>()) {
        if (b->isHidden() || b->property("role").isValid() || b->isCheckable()) continue;
        const Role r = roleDe(b);
        if (r == Aucun || r == Autre) continue;
        const int y = b->mapTo(d, QPoint(0, b->height() / 2)).y();
        if (y < h * 0.70) continue;           // seulement les boutons du bas de la fenêtre
        bool dansPage = false;                // « Retirer », « Ajouter »... dans une page qui défile : pas des boutons du bas
        for (QWidget *w = b->parentWidget(); w && w != d; w = w->parentWidget())
            if (qobject_cast<QScrollArea *>(w)) { dansPage = true; break; }
        if (dansPage) continue;
        appliquerStyle(b, r);
        if (QBoxLayout *l = layoutContenant(d->layout(), b))
            if (!rangees.contains(l)) rangees << l;
    }
    for (QBoxLayout *l : rangees) {
        // les « autres » boutons de la même rangée prennent le style secondaire
        for (int i = 0; i < l->count(); ++i)
            if (auto *b = qobject_cast<QPushButton *>(l->itemAt(i)->widget()))
                if (!b->property("role").isValid() && roleDe(b) == Autre && !b->isCheckable()) appliquerStyle(b, Secondaire);
        ranger(l);
        serrerRangee(l, d->width() - 40);
    }
}

// -----------------------------------------------------------------------------
//  Relief 3D des cartes
// -----------------------------------------------------------------------------
class Reflet : public QWidget
{
public:
    explicit Reflet(QWidget *carte) : QWidget(carte)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        hide();
    }
    QPointF pos01{0.5, 0.5};   // position du curseur dans la carte (0..1)
    double force = 0;          // 0 : rien, 1 : survol complet
    double rayon = 12;

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (force <= 0.01) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath forme;
        forme.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), rayon, rayon);
        p.setClipPath(forme);
        const QPointF c(pos01.x() * width(), pos01.y() * height());
        QRadialGradient g(c, qMax(width(), height()) * 0.85);
        g.setColorAt(0, QColor(255, 253, 248, int(70 * force)));
        g.setColorAt(0.45, QColor(255, 253, 248, int(18 * force)));
        g.setColorAt(1, QColor(255, 253, 248, 0));
        p.fillRect(rect(), g);
        // arête éclairée du côté du curseur (le bord « levé » de la carte)
        QLinearGradient arete(QPointF(width() * (1 - pos01.x()), height() * (1 - pos01.y())), c);
        arete.setColorAt(0, QColor(226, 113, 43, 0));
        arete.setColorAt(1, QColor(226, 113, 43, int(110 * force)));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QBrush(arete), 1.4));
        p.drawPath(forme);
    }
};

class Relief : public QObject
{
public:
    explicit Relief(QWidget *carte) : QObject(carte), m_carte(carte)
    {
        m_reflet = new Reflet(carte);
        const QString s = carte->styleSheet();
        static const QRegularExpression rx(QStringLiteral("border-radius\\s*:\\s*(\\d+)"));
        const auto m = rx.match(s);
        if (m.hasMatch()) m_reflet->rayon = m.captured(1).toDouble();
        // pas d'ombre QGraphicsEffect : elle forçait à redessiner toute la carte hors écran (lent sous Windows)
        m_minuteur.setInterval(16);
        m_minuteur.setTimerType(Qt::PreciseTimer);
        connect(&m_minuteur, &QTimer::timeout, this, [this] { tic(); });
        carte->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::Enter:
            m_minuteur.start();
            break;
        case QEvent::Resize:
            m_reflet->setGeometry(m_carte->rect());
            break;
        case QEvent::Hide:
            m_force = 0;
            m_minuteur.stop();
            appliquer();
            break;
        default:
            break;
        }
        return false;
    }

private:
    void tic()
    {
        const bool dessus = m_carte->isVisible() && m_carte->rect().contains(m_carte->mapFromGlobal(QCursor::pos()));
        QPointF cible(0.5, 0.5);
        if (dessus) {
            const QPointF p = m_carte->mapFromGlobal(QCursor::pos());
            cible = QPointF(qBound(0.0, p.x() / qMax(1, m_carte->width()), 1.0),
                            qBound(0.0, p.y() / qMax(1, m_carte->height()), 1.0));
        }
        const double k = 0.18;   // ressort doux : la carte rattrape le curseur
        m_pos += (cible - m_pos) * k;
        m_force += ((dessus ? 1.0 : 0.0) - m_force) * k;
        appliquer();
        if (!dessus && m_force < 0.01) {
            m_force = 0;
            appliquer();
            m_minuteur.stop();
        }
    }
    void appliquer()
    {
        if (m_ombre) {
            const double dx = (m_pos.x() - 0.5) * 2, dy = (m_pos.y() - 0.5) * 2;
            m_ombre->setBlurRadius(28 * m_force);
            m_ombre->setOffset(-dx * 9 * m_force, (8 - dy * 6) * m_force);
            m_ombre->setColor(QColor(10, 70, 76, int(58 * m_force)));
        }
        m_reflet->pos01 = m_pos;
        m_reflet->force = m_force;
        if (m_force > 0.01) {
            if (!m_reflet->isVisible()) {
                m_reflet->setGeometry(m_carte->rect());
                m_reflet->show();
            }
            m_reflet->raise();
            m_reflet->update();
        } else if (m_reflet->isVisible()) {
            m_reflet->hide();
        }
    }
    QWidget *m_carte;
    Reflet *m_reflet;
    QPointer<QGraphicsDropShadowEffect> m_ombre;
    QTimer m_minuteur;
    QPointF m_pos{0.5, 0.5};
    double m_force = 0;
};

bool estCarteChiffre(QFrame *f)
{
    if (f->isWindow() || f->property("_reliefVu").toBool()) return false;
    f->setProperty("_reliefVu", true);
    if (!qobject_cast<QMainWindow *>(f->window())) return false;
    if (f->objectName() == QLatin1String("carte")) return true;   // cartes des articles (page Produits)
    const QSize s = f->size();
    if (s.width() < 150 || s.width() > 440 || s.height() < 56 || s.height() > 150) return false;
    if (f->findChildren<QLabel *>().size() < 2) return false;
    if (f->findChild<QAbstractItemView *>() || f->findChild<QLineEdit *>() || f->findChild<QComboBox *>()
        || f->findChild<QPushButton *>())
        return false;
    // une carte de chiffres : en haut de sa page (rangée des statistiques)
    QWidget *page = f->parentWidget();
    while (page && page->parentWidget() && !page->parentWidget()->inherits("QStackedWidget")) page = page->parentWidget();
    if (!page) return false;
    const int y = f->mapTo(page, QPoint(0, 0)).y();
    return y >= 40 && y < 300;
}

// Infobulle d'un bouton qui n'en a pas : ce que fait le bouton (d'après son texte)
QString aideBouton(const QAbstractButton *b)
{
    QString t = b->text();
    t.remove('&');
    t = t.trimmed();
    t.remove(QRegularExpression("\\s*\\(\\d+\\)$"));   // « Confirmer (3) » -> « Confirmer »
    if (t.isEmpty() || t.size() < 2)
        return QString();
    static const QHash<QString, QString> aides = {
        {"Imprimer", "Aperçu puis impression : PDF, PNG ou imprimante"},
        {"Exporter", "Enregistrer la liste dans un fichier"},
        {"Modifier", "Modifier cet élément"},
        {"Supprimer", "Supprimer définitivement"},
        {"Annuler", "Fermer sans enregistrer"},
        {"Enregistrer", "Enregistrer les modifications"},
        {"Retour", "Revenir à la page précédente"},
        {"Fermer", "Fermer cette fenêtre"},
        {"Aide", "Ouvrir l'aide et le chatbot de l'application"},
        {"Déconnexion", "Se déconnecter de l'application"},
        {"Confirmer", "Valider et enregistrer"},
        {"Envoyer par e-mail", "Envoyer par e-mail aux personnes concernées"},
        {"Planning", "Ouvrir le planning"},
        {"Pièces", "Voir les pièces d'usure de la machine choisie"},
        {"Cadenas", "Bloquer ou débloquer la machine choisie (code secret)"},
        {"Devis", "Faire un devis pour un client"},
        {"Essayage", "Essayer l'article sur un mannequin (cabine d'essayage)"},
        {"Commander au fournisseur", "Passer une commande d'achat à un fournisseur"},
        {"Accueil", "Ouvrir le tableau de bord"},
        {"Employés", "Ouvrir la page Employés"},
        {"Produits", "Ouvrir la page Produits"},
        {"Commandes", "Ouvrir la page Commandes"},
        {"Clients", "Ouvrir la page Clients"},
        {"Fournisseurs", "Ouvrir la page Fournisseurs"},
        {"Équipements", "Ouvrir la page Équipements"},
        {"Stock", "Ouvrir la page Stock"},
    };
    const auto it = aides.constFind(t);
    if (it != aides.constEnd())
        return Langue::tr(it.value());
    if (t.startsWith('+'))
        return Langue::tr("Ajouter") + " : " + t.mid(1).trimmed();
    return t;   // à défaut, le texte du bouton (toujours mieux que rien)
}

// Infobulles : même forme partout, claires ou sombres selon le mode
QString styleInfobulle()
{
    return QStringLiteral("QToolTip{background:%1;color:%2;border:1px solid %3;border-radius:8px;"
                          "padding:6px 10px;font-family:'DS Manrope';font-size:12px;font-weight:600;}")
        .arg(ModeSombre::actif() ? QStringLiteral("#17383C") : QStringLiteral("#FFFDF8"),
             ModeSombre::actif() ? QStringLiteral("#C4ECE2") : QStringLiteral("#0F6F74"),
             ModeSombre::actif() ? QStringLiteral("#2F8F92") : QStringLiteral("#13878A"));
}

// Qt donne à l'infobulle la feuille de style du widget survolé (texte pâle sur fond blanc en mode sombre) et la
// dessine dans une fenêtre carrée (coins blancs autour de l'arrondi) : on impose notre style et un fond transparent.
void preparerInfobulle(QWidget *bulle, QEvent::Type evenement)
{
    if (evenement == QEvent::Polish && !bulle->testAttribute(Qt::WA_WState_Created)) {
        bulle->setAttribute(Qt::WA_TranslucentBackground);
        bulle->setWindowFlags(bulle->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    } else if (evenement == QEvent::StyleChange || evenement == QEvent::Show) {
        const QString style = styleInfobulle();
        if (bulle->styleSheet() != style) bulle->setStyleSheet(style);   // avant que Qt calcule la taille
    }
}

class Filtre : public QObject
{
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if ((e->type() == QEvent::Polish || e->type() == QEvent::StyleChange || e->type() == QEvent::Show)
            && o->isWidgetType() && o->inherits("QTipLabel")) {
            preparerInfobulle(static_cast<QWidget *>(o), e->type());
            return false;
        }
        // Chaque bouton dit ce qu'il fait quand la souris passe dessus
        if (e->type() == QEvent::ToolTip) {
            if (auto *b = qobject_cast<QAbstractButton *>(o))
                if (b->toolTip().isEmpty()) {
                    const QString aide = aideBouton(b);
                    if (!aide.isEmpty()) b->setToolTip(aide);
                }
            return false;
        }
        if (e->type() == QEvent::Show && o->isWidgetType()) {
            if (auto *d = qobject_cast<QDialog *>(o)) uniformiser(d);
            else if (auto *s = qobject_cast<QScrollBar *>(o)) {
                // Une seule barre de défilement dans toute l'appli : fine, crème, arrondie, bordée
                // (posée sur la barre elle-même : elle passe avant les styles des pages)
                if (!s->property("_defilement").toBool()) {
                    s->setProperty("_defilement", true);
                    s->setStyleSheet(Cadre::styleDefilement());
                }
            }
            else if (o->metaObject() == &QFrame::staticMetaObject) {   // seulement les vrais cadres (pas les QLabel)
                auto *f = static_cast<QFrame *>(o);
                // les pages placent leurs cartes juste après l'affichage : on regarde un peu plus tard
                if (!f->property("_reliefVu").toBool() && !f->isWindow()) {
                    QPointer<QFrame> g(f);
                    QTimer::singleShot(400, f, [g] { if (g && g->isVisible() && estCarteChiffre(g)) Cadre::relief(g); });
                }
            }
        }
        return false;
    }
};

} // namespace

QString Cadre::styleDefilement()
{
    return QStringLiteral(
        "QScrollBar:vertical{background:#FAF6EF;width:10px;margin:2px 1px;border:1px solid #EAE2D5;border-radius:5px;}"
        "QScrollBar::handle:vertical{background:#FFFFFF;border:1px solid #DCD2C1;border-radius:4px;min-height:36px;}"
        "QScrollBar::handle:vertical:hover,QScrollBar::handle:vertical:pressed{background:#F3EDE3;border-color:#13878A;}"
        "QScrollBar:horizontal{background:#FAF6EF;height:10px;margin:1px 2px;border:1px solid #EAE2D5;border-radius:5px;}"
        "QScrollBar::handle:horizontal{background:#FFFFFF;border:1px solid #DCD2C1;border-radius:4px;min-width:36px;}"
        "QScrollBar::handle:horizontal:hover,QScrollBar::handle:horizontal:pressed{background:#F3EDE3;border-color:#13878A;}"
        "QScrollBar::add-line,QScrollBar::sub-line{width:0;height:0;border:none;background:none;}"
        "QScrollBar::add-page,QScrollBar::sub-page{background:none;}");
}

void Cadre::relief(QWidget *carte)
{
    if (!carte || carte->property("_relief").toBool()) return;
    carte->setProperty("_relief", true);
    new Relief(carte);
}

void Cadre::installer(QApplication &app)
{
    static bool fait = false;
    if (fait) return;
    fait = true;
    auto *f = new Filtre;
    f->setParent(&app);
    app.installEventFilter(f);

    // Infobulles aux couleurs de l'appli (et plus le jaune du système)
    QPalette pal = QToolTip::palette();
    pal.setColor(QPalette::ToolTipBase, QColor("#FFFDF8"));
    pal.setColor(QPalette::ToolTipText, QColor("#0F6F74"));
    pal.setColor(QPalette::Window, QColor("#FFFDF8"));
    pal.setColor(QPalette::WindowText, QColor("#0F6F74"));
    QToolTip::setPalette(pal);
    QFont police("DS Manrope");
    police.setPixelSize(12);
    police.setBold(true);
    QToolTip::setFont(police);
    app.setStyleSheet(app.styleSheet() + styleInfobulle());
}
