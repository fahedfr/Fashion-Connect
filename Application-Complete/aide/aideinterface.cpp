// =============================================================================
//  Module Aide : « Darsan3aa chat bot » (partie GRAPHIQUE) — voir aideinterface.h
// =============================================================================
#include "aideinterface.h"
#include "aide.h"
#include "design.h"
#include "langue.h"
#include "parametres.h"   // ModeSombre : ce que le panneau dessine lui-même suit le mode sombre

#include <QApplication>
#include <QEasingCurve>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>
#include <cmath>

namespace {

const char *kPolice = "font-family:'DS Manrope';background:transparent;";

// Trois points qui sautillent pendant que le bot « écrit » (minuteur seulement quand visible)
class PointsFrappe : public QWidget
{
public:
    explicit PointsFrappe(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedSize(64, 34);
        setStyleSheet("background:transparent;");
        m_t.setInterval(90);
        connect(&m_t, &QTimer::timeout, this, [this] { ++m_pas; update(); });
    }
protected:
    void showEvent(QShowEvent *) override { m_t.start(); }
    void hideEvent(QHideEvent *) override { m_t.stop(); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(ModeSombre::fond(Design::LIN));
        p.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 14, 14);
        for (int i = 0; i < 3; ++i) {
            const double phase = std::sin((m_pas - i * 3) * 0.45);
            const double y = height() / 2.0 - std::max(0.0, phase) * 4;
            p.setBrush(Design::alpha(ModeSombre::texte(Design::PETROLE), 0.45 + 0.55 * std::max(0.0, phase)));
            p.drawEllipse(QPointF(18 + i * 14, y), 3.6, 3.6);
        }
    }
private:
    QTimer m_t;
    int m_pas = 0;
};

// 5 étoiles cliquables
class Etoiles : public QWidget
{
public:
    std::function<void(int)> choisi;
    explicit Etoiles(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedSize(5 * 30, 28);
        setStyleSheet("background:transparent;");
        setMouseTracking(true);
        setCursor(Qt::PointingHandCursor);
    }
protected:
    void mouseMoveEvent(QMouseEvent *e) override { m_survol = indice(e->position().x()); update(); }
    void leaveEvent(QEvent *) override { m_survol = 0; update(); }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (m_fixe) return;
        m_fixe = indice(e->position().x());
        setCursor(Qt::ArrowCursor);
        update();
        if (choisi) choisi(m_fixe);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const int actives = m_fixe ? m_fixe : m_survol;
        for (int i = 0; i < 5; ++i) {
            const int x = layoutDirection() == Qt::RightToLeft ? width() - 30 * (i + 1) : 30 * i;
            QPainterPath etoile;
            const QPointF c(x + 14, 14);
            for (int k = 0; k < 10; ++k) {
                const double a = -M_PI / 2 + k * M_PI / 5;
                const double r = k % 2 ? 5.2 : 12;
                const QPointF pt(c.x() + r * std::cos(a), c.y() + r * std::sin(a));
                k ? etoile.lineTo(pt) : etoile.moveTo(pt);
            }
            etoile.closeSubpath();
            p.setPen(QPen(i < actives ? Design::ORANGE : ModeSombre::actif() ? Design::SAUGE : Design::TRAIT, 1.4));
            p.setBrush(i < actives ? Design::ORANGE : Qt::transparent);
            p.drawPath(etoile);
        }
    }
private:
    int indice(double x) const
    {
        if (layoutDirection() == Qt::RightToLeft) x = width() - x;
        return std::clamp(int(x / 30) + 1, 1, 5);
    }
    int m_survol = 0, m_fixe = 0;
};

QString styleChip()
{
    return QString("QPushButton{%1background:#FFFDF8;color:#13878A;border:1px solid #C4ECE2;border-radius:12px;"
                   "padding:6px 10px;font-size:12px;text-align:left;}"
                   "QPushButton:hover{background:#C4ECE2;border-color:#13878A;}"
                   "QPushButton:disabled{color:#8C918A;border-color:#EAE2D5;}").arg(kPolice);
}

} // namespace

// =============================================================================
// CONSTRUCTION
// =============================================================================
PanneauAide::PanneauAide(QWidget *parent) : QFrame(parent)
{
    setObjectName("panneauAide");
    setAttribute(Qt::WA_StyledBackground, false);
    m_aide = new Aide(this);
    m_machine = new QTimer(this);
    m_machine->setInterval(16);
    construire();
    Langue::ignorer(this);   // le panneau gère lui-même le français et l'arabe
    hide();

    connect(m_aide, &Aide::reponseIa, this, [this](const QString &html, const QString &question) {
        if (m_frappe) m_frappe->deleteLater();
        m_occupe = false;
        m_echanges.append({question, "ia"});
        botEcrit(html, [this] { ajouterAvis(); }, 0);
    });
    connect(m_aide, &Aide::echecIa, this, [this](const QString &msg) {
        if (m_frappe) m_frappe->deleteLater();
        m_occupe = false;
        botEcrit(msg.toHtmlEscaped(), {}, 0);
    });
}

bool PanneauAide::arabe() const { return Langue::arabe(); }
int PanneauAide::langue() const { return Langue::courante(); }
QString PanneauAide::t(const char *fr, const char *ar, const char *en) const
{
    return QString::fromUtf8(Langue::arabe() ? ar : Langue::anglais() ? en : fr);
}

QIcon PanneauAide::iconeAide(const QColor &couleur)
{
    QPixmap pm(48, 48);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(couleur, 3.4));
    p.drawEllipse(QRectF(4, 4, 40, 40));
    QFont f = Design::police(Design::GRAS, 26);
    p.setFont(f);
    p.drawText(QRectF(4, 3, 40, 40), Qt::AlignCenter, "?");
    return QIcon(pm);
}

void PanneauAide::construire()
{
    auto *racine = new QVBoxLayout(this);
    racine->setContentsMargins(1, 1, 1, 1);
    racine->setSpacing(0);

    // ---- en-tête : logo + nom + statut + réglage du jeton + fermer ----
    m_entete = new QWidget(this);
    m_entete->setObjectName("enteteAide");
    m_entete->setFixedHeight(68);
    m_entete->setStyleSheet("QWidget#enteteAide{background:#13878A;border-top-left-radius:18px;"
                            "border-top-right-radius:18px;}");
    auto *he = new QHBoxLayout(m_entete);
    he->setContentsMargins(14, 10, 10, 10);
    he->setSpacing(10);
    auto *logo = new QLabel(m_entete);
    logo->setFixedSize(44, 44);
    logo->setStyleSheet("background:transparent;");
    {
        QPixmap rond(88, 88);
        rond.fill(Qt::transparent);
        QPainter p(&rond);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.setPen(Qt::NoPen);
        p.setBrush(Design::PAPIER);
        p.drawEllipse(0, 0, 88, 88);
        const QPixmap l(":/icons/logo_embleme.png");
        if (!l.isNull()) {
            const QPixmap s = l.scaled(62, 62, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            p.drawPixmap((88 - s.width()) / 2, (88 - s.height()) / 2, s);
        }
        rond.setDevicePixelRatio(2);
        logo->setPixmap(rond);
    }
    auto *textes = new QVBoxLayout;
    textes->setSpacing(1);
    m_titre = new QLabel(m_entete);
    m_titre->setStyleSheet(QString("background:transparent;color:#FFFDF8;font-family:'DS Playfair';font-size:17px;font-weight:bold;"));
    m_statut = new QLabel(m_entete);
    m_statut->setStyleSheet(QString("color:#C4ECE2;%1font-size:11px;").arg(kPolice));
    textes->addWidget(m_titre);
    textes->addWidget(m_statut);
    auto boutonEntete = [this](const QIcon &icone) {
        auto *b = new QPushButton(m_entete);
        b->setIcon(icone);
        b->setIconSize(QSize(16, 16));
        b->setFixedSize(30, 30);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet("QPushButton{background:transparent;border:none;border-radius:15px;color:#FFFDF8;"
                         "font-size:15px;font-weight:bold;}QPushButton:hover{background:#0F6F74;}");
        return b;
    };
    m_btnCle = boutonEntete(Design::iconeQt("cle", Design::PAPIER));
    m_btnFermer = boutonEntete(QIcon());
    m_btnFermer->setText(QString::fromUtf8("✕"));
    connect(m_btnCle, &QPushButton::clicked, this, &PanneauAide::reglerJeton);
    connect(m_btnFermer, &QPushButton::clicked, this, &PanneauAide::fermer);
    he->addWidget(logo);
    he->addLayout(textes, 1);
    he->addWidget(m_btnCle);
    he->addWidget(m_btnFermer);
    racine->addWidget(m_entete);

    // ---- fil de la conversation ----
    m_defilement = new QScrollArea(this);
    m_defilement->setWidgetResizable(true);
    m_defilement->setFrameShape(QFrame::NoFrame);
    m_defilement->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_defilement->setStyleSheet(
        "QScrollArea{background:transparent;}"
        "QScrollBar:vertical{background:transparent;width:8px;margin:4px 2px;}"
        "QScrollBar::handle:vertical{background:#EAE2D5;border-radius:3px;min-height:30px;}"
        "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}"
        "QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical{background:transparent;}");
    m_fil = new QWidget;
    m_fil->setObjectName("filAide");
    m_fil->setStyleSheet("QWidget#filAide{background:transparent;}");
    m_filLayout = new QVBoxLayout(m_fil);
    m_filLayout->setContentsMargins(12, 12, 12, 12);
    m_filLayout->setSpacing(8);
    m_filLayout->addStretch(1);
    m_defilement->setWidget(m_fil);
    m_defilement->viewport()->setAutoFillBackground(false);
    racine->addWidget(m_defilement, 1);
    connect(m_defilement->verticalScrollBar(), &QScrollBar::rangeChanged, this, [this](int, int max) {
        m_defilement->verticalScrollBar()->setValue(max);
    });

    // ---- saisie ----
    auto *bas = new QWidget(this);
    bas->setObjectName("basAide");
    bas->setStyleSheet("QWidget#basAide{background:#FFFDF8;border-top:1px solid #EAE2D5;"
                       "border-bottom-left-radius:18px;border-bottom-right-radius:18px;}");
    auto *hb = new QHBoxLayout(bas);
    hb->setContentsMargins(12, 10, 12, 12);
    hb->setSpacing(8);
    m_saisie = new QLineEdit(bas);
    m_saisie->setMinimumHeight(38);
    m_saisie->setMaxLength(400);
    m_saisie->setStyleSheet(QString("QLineEdit{%1background:#FAF6EF;border:1px solid #EAE2D5;border-radius:19px;"
                                    "padding:0 14px;color:#16363A;font-size:13px;}"
                                    "QLineEdit:focus{border-color:#13878A;}").arg(kPolice));
    m_btnEnvoyer = new QPushButton(bas);
    m_btnEnvoyer->setFixedSize(38, 38);
    m_btnEnvoyer->setIcon(Design::iconeQt("fleche", Design::PAPIER));
    m_btnEnvoyer->setIconSize(QSize(18, 18));
    m_btnEnvoyer->setCursor(Qt::PointingHandCursor);
    m_btnEnvoyer->setStyleSheet("QPushButton{background:#E2712B;border:none;border-radius:19px;}"
                                "QPushButton:hover{background:#B9561A;}");
    hb->addWidget(m_saisie, 1);
    hb->addWidget(m_btnEnvoyer);
    racine->addWidget(bas);
    connect(m_saisie, &QLineEdit::returnPressed, this, [this] { envoyer(); });
    connect(m_btnEnvoyer, &QPushButton::clicked, this, [this] { envoyer(); });

    majTextes();
}

void PanneauAide::majTextes()
{
    setLayoutDirection(arabe() ? Qt::RightToLeft : Qt::LeftToRight);
    m_titre->setText("Darsan3aa chat bot");
    m_statut->setText(t("En ligne · répond tout de suite", "متصل · يجيب فورا",
               "Online · answers right away"));
    m_saisie->setPlaceholderText(t("Écrivez votre question...", "اكتب سؤالك...",
               "Write your question..."));
    m_btnCle->setToolTip(t("Jeton IA gratuit (Hugging Face) : le même pour toutes les IA de l'application",
                           "رمز الذكاء الاصطناعي المجاني (Hugging Face): نفسه لكل التطبيق",
               "Free AI token (Hugging Face): the same for all the AIs of the application"));
    m_btnFermer->setToolTip(t("Fermer", "إغلاق",
               "Close"));
    m_btnEnvoyer->setToolTip(t("Envoyer", "إرسال",
               "Send"));
    {   // flèche d'envoi tournée vers la gauche en arabe
        QPixmap fl = Design::iconeQt("fleche", Design::PAPIER).pixmap(36, 36);
        if (arabe()) fl = QPixmap::fromImage(fl.toImage().mirrored(true, false));
        m_btnEnvoyer->setIcon(QIcon(fl));
    }
}

void PanneauAide::changerLangue()
{
    majTextes();
    if (m_accueilli && isVisible())
        ajouterQuestions(Aide::questionsPreparees(m_moduleCourant ? m_moduleCourant() : QString()),
                         t("Je vous réponds maintenant en français. Questions fréquentes :",
                           "سأجيبك الآن بالعربية. أسئلة متكررة:",
               "I will now answer in English. Frequent questions:"));
    update();
}

// Fond : carte papier arrondie avec une ombre légère (dessinée, pas de QGraphicsEffect)
void PanneauAide::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(ModeSombre::bordure(Design::TRAIT), 1));
    p.setBrush(ModeSombre::fond(Design::CREME));
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 18, 18);
}

// =============================================================================
// OUVRIR / FERMER / PLACER
// =============================================================================
void PanneauAide::placer(const QRect &zone)
{
    const int l = 370;
    const int h = std::min(600, zone.height() - 16);
    const QRect r(zone.right() - l - 16 + 1, zone.top() + 8, l, h);
    if (!isVisible()) setGeometry(r);
    else { resize(r.size()); move(r.topLeft()); }
}

void PanneauAide::basculer() { isVisible() ? fermer() : ouvrir(); }

void PanneauAide::ouvrir()
{
    majTextes();
    const QPoint fin = pos();
    show();
    raise();
    auto *a = new QPropertyAnimation(this, "pos", this);
    a->setDuration(220);
    a->setStartValue(fin + QPoint(40, 0));
    a->setEndValue(fin);
    a->setEasingCurve(QEasingCurve::OutCubic);
    a->start(QAbstractAnimation::DeleteWhenStopped);
    m_saisie->setFocus();
    if (!m_accueilli) {
        m_accueilli = true;
        accueillir();
    }
}

void PanneauAide::fermer()
{
    // une conversation pas encore notée reste ouverte : la note pourra être donnée à la réouverture
    m_machine->stop();
    hide();
}

// =============================================================================
// CONVERSATION
// =============================================================================
void PanneauAide::accueillir()
{
    botEcrit(t("Bonjour ! Comment puis-je vous aider ?", "مرحبا! كيف يمكنني مساعدتك؟",
               "Hello! How can I help you?"), [this] {
        ajouterQuestions(Aide::questionsPreparees(m_moduleCourant ? m_moduleCourant() : QString()),
                         t("Questions fréquentes :", "أسئلة متكررة:",
               "Frequent questions:"));
    }, 900);
}

void PanneauAide::envoyer(const QString &texte)
{
    const QString q = (texte.isEmpty() ? m_saisie->text() : texte).trimmed();
    if (q.isEmpty() || m_occupe) return;
    m_saisie->clear();
    ajouter(bulle(q.toHtmlEscaped(), false));
    const QString module = m_moduleCourant ? m_moduleCourant() : QString();
    repondreAvec(q, m_aide->repondre(q, module, langue()));
}

void PanneauAide::poserSujet(const QString &id)
{
    const SujetAide *s = Aide::sujet(id);
    if (!s || m_occupe) return;
    const QString q = Aide::question(*s, langue());
    ajouter(bulle(q.toHtmlEscaped(), false));
    repondreAvec(q, m_aide->repondreSujet(id, langue()));
}

void PanneauAide::repondreAvec(const QString &question, const ReponseAide &rep)
{
    m_derniereQuestion = question;
    if (m_avis && !m_avis->property("repondu").toBool()) m_avis->deleteLater();   // une seule carte d'avis active

    if (rep.texte.isEmpty()) {   // la base ne sait pas
        if (Aide::iaDisponible()) {
            demanderIa(question);
            return;
        }
        botEcrit(t("Je n'ai pas trouvé de réponse dans mon guide. Essayez avec d'autres mots, ou ajoutez le "
                   "jeton IA gratuit (icône de clé en haut) pour que je puisse chercher plus loin.",
                   "لم أجد إجابة في دليلي. جرّب كلمات أخرى، أو أضف رمز الذكاء الاصطناعي المجاني (أيقونة المفتاح "
                   "في الأعلى) لأبحث أكثر.",
               "I couldn't find an answer in my guide. Try other words, or add the free AI token (key icon at the top) so I can search further."),
                 [this, rep] {
                     if (!rep.suggestions.isEmpty())
                         ajouterQuestions(rep.suggestions, t("Vouliez-vous dire :", "هل تقصد:",
               "Did you mean:"));
                 });
        return;
    }
    m_echanges.append({question, rep.sujet});
    botEcrit(rep.texte, [this, rep, question] {
        if (!rep.sure && !rep.suggestions.isEmpty())
            ajouterQuestions(rep.suggestions, t("Ou peut-être :", "أو ربما:",
               "Or maybe:"));
        if (!rep.sure && rep.sujet != "ia") ajouterBoutonIa(question);
        ajouterAvis();
    });
}

void PanneauAide::demanderIa(const QString &question)
{
    m_occupe = true;
    auto *points = new PointsFrappe;
    m_frappe = points;
    ajouter(points);
    m_aide->demanderIa(question, m_moduleCourant ? m_moduleCourant() : QString(), langue());
}

void PanneauAide::reglerJeton()
{
    bool ok = false;
    const QString j = QInputDialog::getText(
        this, t("Jeton IA gratuit", "رمز الذكاء الاصطناعي المجاني",
               "Free AI token"),
        t("Collez votre jeton Hugging Face (hf_...), gratuit sur huggingface.co > Settings > Access Tokens.\n"
          "C'est le même que dans « Réglages IA » de l'essayage : une seule clé pour toute l'application.",
          "الصق رمز Hugging Face (hf_...)، مجاني من huggingface.co > Settings > Access Tokens.\n"
          "هو نفسه في « إعدادات الذكاء الاصطناعي » للقياس: مفتاح واحد لكل التطبيق.",
               "Paste your Hugging Face token (hf_...), free on huggingface.co > Settings > Access Tokens.\nIt is the same as in the try-on « AI settings »: one key for the whole application."),
        QLineEdit::Password, Aide::jeton(), &ok);
    if (!ok) return;
    Aide::setJeton(j);
    botEcrit(j.trimmed().isEmpty() ? t("Jeton retiré : je réponds avec mon guide seulement.",
                                       "تم حذف الرمز: أجيب من دليلي فقط.",
               "Token removed: I answer with my guide only.")
                                   : t("Jeton enregistré. Il sert aussi à l'essayage virtuel.",
                                       "تم حفظ الرمز. يُستعمل أيضا للقياس الافتراضي.",
               "Token saved. It is also used for the virtual try-on."),
             {}, 300);
}

// =============================================================================
// ÉLÉMENTS DU FIL
// =============================================================================
QWidget *PanneauAide::bulle(const QString &html, bool bot)
{
    auto *ligne = new QWidget;
    auto *h = new QHBoxLayout(ligne);
    h->setContentsMargins(0, 0, 0, 0);
    auto *l = new QLabel(html);
    l->setWordWrap(true);
    l->setTextFormat(Qt::RichText);
    l->setTextInteractionFlags(Qt::TextSelectableByMouse);
    l->setMaximumWidth(270);
    l->setStyleSheet(bot ? QString("QLabel{%1background:#FFFDF8;color:#16363A;border:1px solid #EAE2D5;"
                                   "border-radius:14px;padding:9px 12px;font-size:13px;}").arg(kPolice)
                         : QString("QLabel{%1background:#13878A;color:#FFFDF8;border:none;"
                                   "border-radius:14px;padding:9px 12px;font-size:13px;}").arg(kPolice));
    if (bot) { h->addWidget(l); h->addStretch(1); }
    else { h->addStretch(1); h->addWidget(l); }
    return ligne;
}

// Le bot « écrit » (trois points), puis la réponse apparaît lettre par lettre
void PanneauAide::botEcrit(const QString &html, std::function<void()> ensuite, int attente)
{
    m_occupe = true;
    if (attente < 0) attente = std::clamp(int(html.size()) * 3, 500, 1100);
    QPointer<PointsFrappe> points;
    if (attente > 0) {
        points = new PointsFrappe;
        ajouter(points);
    }
    QTimer::singleShot(attente, this, [this, points, html, ensuite] {
        if (points) points->deleteLater();
        QWidget *ligne = bulle(QString(), true);
        auto *l = ligne->findChild<QLabel *>();
        ajouter(ligne);
        // positions « visibles » : une balise ou une entité HTML compte pour un seul pas
        auto positions = std::make_shared<QVector<int>>();
        for (int i = 0; i < html.size();) {
            if (html[i] == '<') { const int f = html.indexOf('>', i); i = f < 0 ? html.size() : f + 1; }
            else if (html[i] == '&') { const int f = html.indexOf(';', i); i = (f < 0 || f - i > 8) ? i + 1 : f + 1; }
            else ++i;
            positions->append(i);
        }
        auto index = std::make_shared<int>(0);
        const int pas = std::max(2, int(positions->size() / 90));   // ~1,5 s au plus
        m_machine->disconnect();
        connect(m_machine, &QTimer::timeout, this, [this, l, html, positions, index, pas, ensuite] {
            *index = std::min(int(positions->size()) - 1, *index + pas);
            if (l) l->setText(html.left(positions->value(*index, html.size())));
            if (*index >= positions->size() - 1) {
                m_machine->stop();
                if (l) l->setText(html);
                m_occupe = false;
                if (ensuite) ensuite();
                defilerEnBas();
            }
        });
        if (positions->isEmpty()) { l->setText(html); m_occupe = false; if (ensuite) ensuite(); return; }
        m_machine->start();
    });
}

void PanneauAide::ajouterQuestions(const QStringList &ids, const QString &titre)
{
    auto *bloc = new QWidget;
    auto *v = new QVBoxLayout(bloc);
    v->setContentsMargins(0, 2, 30, 2);
    v->setSpacing(5);
    auto *lt = new QLabel(titre);
    lt->setStyleSheet(QString("%1color:#4B6461;font-size:11px;font-weight:bold;").arg(kPolice));
    v->addWidget(lt);
    for (const QString &id : ids) {
        const SujetAide *s = Aide::sujet(id);
        if (!s) continue;
        auto *b = new QPushButton(Aide::question(*s, langue()));
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(styleChip());
        connect(b, &QPushButton::clicked, this, [this, id] { poserSujet(id); });
        v->addWidget(b, 0, arabe() ? Qt::AlignRight : Qt::AlignLeft);
    }
    ajouter(bloc);
}

void PanneauAide::ajouterBoutonIa(const QString &question)
{
    if (!Aide::iaDisponible()) return;
    auto *b = new QPushButton(t("Demander une réponse plus précise à l'IA", "اطلب إجابة أدق من الذكاء الاصطناعي",
               "Ask the AI for a more precise answer"));
    b->setCursor(Qt::PointingHandCursor);
    b->setStyleSheet(styleChip());
    connect(b, &QPushButton::clicked, this, [this, b, question] {
        if (m_occupe) return;
        b->setEnabled(false);
        demanderIa(question);
    });
    auto *ligne = new QWidget;
    auto *h = new QHBoxLayout(ligne);
    h->setContentsMargins(0, 0, 0, 0);
    h->addWidget(b);
    h->addStretch(1);
    ajouter(ligne);
}

// « Ai-je répondu à votre question ? » + « À quel point cette conversation était utile ? » (étoiles)
void PanneauAide::ajouterAvis()
{
    if (m_avis) m_avis->deleteLater();
    auto *carte = new QFrame;
    carte->setObjectName("avisAide");
    carte->setStyleSheet("QFrame#avisAide{background:#FBEADB;border:1px solid #F4C29F;border-radius:14px;}");
    auto *v = new QVBoxLayout(carte);
    v->setContentsMargins(12, 10, 12, 10);
    v->setSpacing(6);
    auto *q1 = new QLabel(t("Ai-je répondu à votre question ?", "هل أجبت عن سؤالك؟",
               "Did I answer your question?"));
    q1->setStyleSheet(QString("%1color:#16363A;font-size:12px;font-weight:bold;").arg(kPolice));
    auto *oui = new QPushButton(t("Oui", "نعم",
               "Yes"));
    auto *non = new QPushButton(t("Non", "لا",
               "No"));
    for (QPushButton *b : {oui, non}) {
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedHeight(28);
        b->setStyleSheet(QString("QPushButton{%1background:#FFFDF8;color:#13878A;border:1px solid #13878A;"
                                 "border-radius:14px;padding:0 16px;font-size:12px;font-weight:bold;}"
                                 "QPushButton:hover{background:#13878A;color:#FFFDF8;}"
                                 "QPushButton:checked{background:#13878A;color:#FFFDF8;}"
                                 "QPushButton:disabled{color:#8C918A;border-color:#EAE2D5;}").arg(kPolice));
        b->setCheckable(true);
    }
    auto *hb = new QHBoxLayout;
    hb->setSpacing(8);
    hb->addWidget(oui);
    hb->addWidget(non);
    hb->addStretch(1);
    auto *q2 = new QLabel(t("À quel point cette conversation vous a été utile ?", "ما مدى فائدة هذه المحادثة؟",
               "How useful was this conversation?"));
    q2->setWordWrap(true);
    q2->setStyleSheet(QString("%1color:#4B6461;font-size:12px;").arg(kPolice));
    auto *etoiles = new Etoiles;
    v->addWidget(q1);
    v->addLayout(hb);
    v->addWidget(q2);
    v->addWidget(etoiles);
    m_avis = carte;
    ajouter(carte);

    const int dernier = m_echanges.size() - 1;
    auto repondu = [this, oui, non, carte](bool estOui) {
        oui->setChecked(estOui);
        non->setChecked(!estOui);
        oui->setEnabled(false);
        non->setEnabled(false);
        carte->setProperty("repondu", true);
    };
    connect(oui, &QPushButton::clicked, this, [this, repondu, dernier] {
        repondu(true);
        if (dernier >= 0) m_aide->noterEchange(m_echanges[dernier].question, m_echanges[dernier].sujet, 4);
    });
    connect(non, &QPushButton::clicked, this, [this, repondu, dernier] {
        repondu(false);
        if (dernier < 0) return;
        const Echange e = m_echanges[dernier];
        m_aide->noterEchange(e.question, e.sujet, 1);
        m_echanges[dernier].note = true;   // déjà compté comme mauvaise réponse
        // on propose tout de suite autre chose
        const ReponseAide autre = m_aide->repondre(e.question, m_moduleCourant ? m_moduleCourant() : QString(), langue());
        botEcrit(t("Désolé ! Je retiens que cette réponse ne convenait pas. Reformulez votre question, ou :",
                   "آسف! سأتذكّر أن هذه الإجابة لم تكن مناسبة. أعد صياغة سؤالك، أو:",
               "Sorry! I'll remember that this answer didn't fit. Rephrase your question, or:"),
                 [this, autre, e] {
                     QStringList ids = autre.suggestions;
                     if (!autre.sujet.isEmpty() && autre.sujet != e.sujet && autre.sujet != "ia") ids.prepend(autre.sujet);
                     ids.removeAll(e.sujet);
                     if (!ids.isEmpty()) ajouterQuestions(ids.mid(0, 3), t("Autres réponses possibles :", "إجابات أخرى ممكنة:",
               "Other possible answers:"));
                     if (e.sujet != "ia") ajouterBoutonIa(e.question);
                 }, 500);
    });
    etoiles->choisi = [this, carte, oui, non](int n) {
        carte->setProperty("repondu", true);
        oui->setEnabled(false);
        non->setEnabled(false);
        for (Echange &e : m_echanges)
            if (!e.note) { m_aide->noterEchange(e.question, e.sujet, n); e.note = true; }
        botEcrit(n >= 4 ? t("Merci pour votre note ! Je garde ce qui a marché.", "شكرا على تقييمك! سأحتفظ بما نجح.",
               "Thanks for your rating! I keep what worked.")
                        : t("Merci, votre note m'aide à m'améliorer : la prochaine fois je proposerai une autre réponse.",
                            "شكرا، تقييمك يساعدني على التحسّن: في المرة القادمة سأقترح إجابة أخرى.",
               "Thanks, your rating helps me improve: next time I will suggest another answer."),
                 {}, 400);
    };
}

void PanneauAide::ajouter(QWidget *w)
{
    // le module Langue ne regarde que 3 parents : chaque élément du fil est marqué « déjà dans la bonne langue »
    Langue::ignorer(w);
    for (QWidget *enfant : w->findChildren<QWidget *>()) Langue::ignorer(enfant);
    m_filLayout->addWidget(w);
    defilerEnBas();
}

void PanneauAide::defilerEnBas()
{
    QTimer::singleShot(0, this, [this] {
        m_defilement->verticalScrollBar()->setValue(m_defilement->verticalScrollBar()->maximum());
    });
}
