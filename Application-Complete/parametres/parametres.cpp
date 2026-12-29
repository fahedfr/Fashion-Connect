#include "parametres.h"
#include <QSqlError>
#include "langue.h"
#include "designinterface.h"
#include <QAbstractItemView>
#include <QCalendarWidget>
#include <QProxyStyle>
#include <QTextCharFormat>
#include <QApplication>
#include <QDateTime>
#include <QEvent>
#include <QAbstractButton>
#include <QHash>
#include <QIcon>
#include <QLabel>
#include <QPalette>
#include <QPointer>
#include <QRegularExpression>
#include <QSettings>
#include <QWidget>
#include <QWindow>
#include <QTimer>
#include <QDialog>
#include <QElapsedTimer>
#include <QShortcut>
#include <QToolTip>
#include <QWheelEvent>
#include <QScreen>
#include <QGuiApplication>
#include <cmath>
#include <QtGui/private/qhighdpiscaling_p.h>
#include <qpa/qplatformwindow.h>
#include <qpa/qwindowsysteminterface.h>
#include <QSoundEffect>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStyledItemDelegate>
#include <QUrl>
#include <QVariant>
#include <QtCharts/QAbstractAxis>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QPieSeries>
#include <QtCharts/QPieSlice>
#ifdef AVEC_EMPLOYE
#include "employe.h"
#endif
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwmapi.h>
#endif

//  MODULE PARAMÈTRES - partie MÉTIER : réglages par utilisateur, sons, mode sombre

namespace {

const char *ORGANISATION = "DarElSan3aa";
const char *APPLICATION = "DarElSan3aa";

QString g_utilisateur;       // login de la session (minuscules)
bool g_sons = true;

// clé QSettings d'un utilisateur : « utilisateurs/mariem/sons »
QString cleUtilisateur(const QString &login, const QString &cle)
{
    QString l = login.trimmed().toLower();
    l.replace(QRegularExpression("[^a-z0-9_.-]"), "_");
    return QString("utilisateurs/%1/%2").arg(l, cle);
}

} // namespace

//  PROFIL
QString ProfilUtilisateur::nomComplet() const
{
    const QString n = (prenom + " " + nom).trimmed();
    if (!n.isEmpty()) return n;
    if (login.isEmpty()) return QStringLiteral("Admin");
    QString l = login;
    l[0] = l[0].toUpper();
    return l;
}

ProfilUtilisateur Parametres::profil(const QString &login)
{
    ProfilUtilisateur p;
    p.login = login.trimmed();
    if (!QSqlDatabase::database().isOpen() || p.login.isEmpty()) return p;
    // même règle que la page de connexion : ADMIN et ADMINN désignent le même compte
    QSqlQuery q;
    q.prepare("SELECT ID_EMPLOYE FROM EMPLOYE "
              "WHERE UPPER(LOGIN) = UPPER(:login) "
              "   OR (UPPER(:login) = 'ADMIN' AND UPPER(LOGIN) = 'ADMINN') "
              "   OR (UPPER(:login) = 'ADMINN' AND UPPER(LOGIN) = 'ADMIN')");
    q.bindValue(":login", p.login);
    if (!q.exec() || !q.next()) return p;
#ifdef AVEC_EMPLOYE
    Employe e;                                   // partie métier du module Employés
    if (!e.chargerParId(q.value(0).toInt())) return p;
    p.trouve = true;
    p.id = e.getId();
    p.login = e.getLogin().isEmpty() ? p.login : e.getLogin();
    p.nom = e.getNom();
    p.prenom = e.getPrenom();
    p.poste = e.getPoste();
    p.categorie = e.getCategorie();
    p.cin = e.getCin();
    p.telephone = e.getTelephone();
    p.email = e.getEmail();
    p.adresse = e.getAdresse();
    p.dateEmbauche = e.getDateEmbauche();
#else
    // projet sans le module Employés : la fiche est lue directement dans la table EMPLOYE
    QSqlQuery e;
    e.prepare("SELECT ID_EMPLOYE, LOGIN, NOM, PRENOM, POSTE, CATEGORIE, CIN, TELEPHONE, EMAIL, ADRESSE, "
              "TO_CHAR(DATE_EMBAUCHE, 'YYYY-MM-DD') FROM EMPLOYE WHERE ID_EMPLOYE = :id");
    e.bindValue(":id", q.value(0).toInt());
    if (!e.exec() || !e.next()) return p;
    auto t = [&e](int i) { return e.value(i).toString().trimmed(); };
    p.trouve = true;
    p.id = e.value(0).toInt();
    p.login = t(1).isEmpty() ? p.login : t(1);
    p.nom = t(2);
    p.prenom = t(3);
    p.poste = t(4);
    p.categorie = t(5);
    p.cin = t(6);
    p.telephone = t(7);
    p.email = t(8);
    p.adresse = t(9);
    p.dateEmbauche = QDate::fromString(t(10), "yyyy-MM-dd");
#endif
    return p;
}

//  RÉGLAGES
void Parametres::initialiser(QApplication &app)
{
    ModeSombre::initialiser(app);
    // avant la connexion : les derniers réglages utilisés sur ce poste
    QSettings s(ORGANISATION, APPLICATION);
    g_sons = s.value("sons", true).toBool();
#ifndef AVEC_CONNEXION
    if (s.value("theme", "clair").toString() == "sombre")
        ModeSombre::appliquer(true);
#endif
    // avec la page de connexion : elle reste toujours claire, le mode sombre commence dans l'application (appliquerTheme)
}

void Parametres::ouvrirSession(const QString &login)
{
    g_utilisateur = login.trimmed().toLower();
    QSettings s(ORGANISATION, APPLICATION);
    // premier passage de cet utilisateur : français, sons activés, mode clair
    const QString codeLangue = s.value(cleUtilisateur(g_utilisateur, "langue"), "fr").toString();
    const Langue::Code langue = codeLangue == "ar" ? Langue::Arabe : codeLangue == "en" ? Langue::Anglais : Langue::Francais;
    const bool sonsActifs = s.value(cleUtilisateur(g_utilisateur, "sons"), true).toBool();
    const bool sombre = s.value(cleUtilisateur(g_utilisateur, "theme"), "clair").toString() == "sombre";

    if (langue != Langue::courante()) {
        // les textes reviennent d'abord à leurs couleurs claires (le module Langue retrouve ses textes)
        if (ModeSombre::actif()) ModeSombre::appliquer(false);
        Langue::changer(langue);
    }
    g_sons = sonsActifs;
    // derniers réglages du poste (intro et page de connexion au prochain démarrage)
    s.setValue("sons", g_sons);
    s.setValue("theme", sombre ? "sombre" : "clair");
}

// Quand l'application apparaît (connexion terminée) : le thème choisi par cet utilisateur
void Parametres::appliquerTheme()
{
    const bool sombre = QSettings(ORGANISATION, APPLICATION)
                            .value(cleUtilisateur(g_utilisateur, "theme"), "clair").toString() == "sombre";
    if (sombre != ModeSombre::actif()) ModeSombre::appliquer(sombre);
}

// Retour à la page de connexion : toujours claire (le choix de l'utilisateur reste enregistré)
void Parametres::themeConnexion()
{
    if (ModeSombre::actif()) ModeSombre::appliquer(false);
}

QString Parametres::utilisateur() { return g_utilisateur; }

void Parametres::enregistrer(const QString &cle, const QVariant &valeur)
{
    QSettings s(ORGANISATION, APPLICATION);
    if (!g_utilisateur.isEmpty())
        s.setValue(cleUtilisateur(g_utilisateur, cle), valeur);
    if (cle != "langue")                          // la langue du poste est gardée par le module Langue
        s.setValue(cle, valeur);
}

bool Parametres::arabe() { return Langue::arabe(); }

int Parametres::langue() { return Langue::courante(); }

void Parametres::setLangue(int code)
{
    const auto l = static_cast<Langue::Code>(code);
    if (l != Langue::courante()) {
        const bool sombre = ModeSombre::actif();
        if (sombre) ModeSombre::appliquer(false);
        Langue::changer(l);
        if (sombre) ModeSombre::appliquer(true);
    }
    enregistrer("langue", l == Langue::Arabe ? "ar" : l == Langue::Anglais ? "en" : "fr");
}

bool Parametres::sons() { return g_sons; }

void Parametres::setSons(bool actifs)
{
    g_sons = actifs;
    enregistrer("sons", actifs);
}

bool Parametres::sombre() { return ModeSombre::actif(); }

void Parametres::setSombre(bool sombre)
{
    if (sombre != ModeSombre::actif()) ModeSombre::appliquer(sombre);
    enregistrer("theme", sombre ? "sombre" : "clair");
}

//  SONS
namespace {
qint64 g_finFete = 0;   // pendant la fête, pas de son de notification par-dessus

QSoundEffect *effet(Sons::Son son)
{
    static QHash<int, QSoundEffect *> effets;
    if (QSoundEffect *e = effets.value(son)) return e;
    struct Fichier { const char *nom; double volume; };
    static const QHash<int, Fichier> fichiers = {
        {Sons::IntroFil, {"intro_fil", 0.70}},
        {Sons::IntroLogo, {"intro_logo", 0.75}},
        {Sons::IntroTic, {"intro_tic", 0.55}},
        {Sons::IntroCartes, {"intro_cartes", 0.60}},
        {Sons::IntroVagues, {"intro_vagues", 0.80}},
        {Sons::Notification, {"notification", 0.80}},
        {Sons::Commande, {"commande", 0.80}},
        {Sons::Fete, {"fete", 0.90}},
    };
    const Fichier f = fichiers.value(son, Fichier{"notification", 0.8});
    auto *e = new QSoundEffect(QCoreApplication::instance());
    e->setSource(QUrl(QString("qrc:/sounds/%1.wav").arg(f.nom)));
    e->setVolume(f.volume);
    effets.insert(son, e);
    return e;
}
} // namespace

void Sons::precharger()
{
    for (Son s : {IntroFil, IntroLogo, IntroTic, IntroCartes, IntroVagues, Notification, Commande, Fete})
        effet(s);
}

void Sons::jouer(Son son)
{
    if (!g_sons) return;
    const qint64 maintenant = QDateTime::currentMSecsSinceEpoch();
    if (son == Notification && maintenant < g_finFete) return;
    if (son == Fete) g_finFete = maintenant + 2500;
    QSoundEffect *e = effet(son);
    if (e->isPlaying()) e->stop();
    e->play();
}

//  MODE SOMBRE
//  Les feuilles de style des modules restent claires dans le code. À l'affichage, chaque
//  couleur est convertie selon son rôle : fond, texte ou bordure. Les couleurs vives
//  (boutons, sidebar, badges) gardent leur teinte : seul ce qui est clair devient foncé.
namespace {

bool g_sombre = false;
bool g_enCours = false;                 // notre propre setStyleSheet / setText ne doit pas être retraité
QPalette g_paletteClaire, g_paletteSombre;
bool g_suivre = false;                  // le mode sombre a servi au moins une fois

const char *P_STYLE_CLAIR = "_msStyleClair";
const char *P_STYLE_SOMBRE = "_msStyleSombre";
const char *P_TEXTE_CLAIR = "_msTexteClair";
const char *P_TEXTE_SOMBRE = "_msTexteSombre";
const char *P_PALETTE = "_msPalette";
const char *P_CALENDRIER = "_msCalendrier";
const char *P_PHOTO = "_msPhotoFond";
const char *P_DELEGUE = "_msDelegue";
const char *P_GRAPHIQUE = "_msGraphique";

enum Role { RFond, RTexte, RBordure, RAucun };

QColor convertir(const QColor &c, Role r)
{
    switch (r) {
    case RFond: return ModeSombre::fond(c);
    case RTexte: return ModeSombre::texte(c);
    case RBordure: return ModeSombre::bordure(c);
    default: return c;
    }
}

Role roleDe(const QString &propriete)
{
    const QString p = propriete.trimmed().toLower();
    if (p == "background" || p == "background-color" || p == "alternate-background-color"
        || p == "selection-background-color")
        return RFond;
    if (p == "color" || p == "selection-color") return RTexte;
    if (p.startsWith("border") || p == "outline" || p == "gridline-color") return RBordure;
    return RAucun;
}

QString nomCouleur(const QColor &c)
{
    return c.alpha() == 255 ? c.name(QColor::HexRgb) : c.name(QColor::HexArgb);
}

// Remplace chaque couleur d'une valeur CSS (#hex, rgb(), rgba(), white, black)
QString convertirValeur(const QString &valeur, Role r)
{
    static const QRegularExpression rx(
        R"((#[0-9a-fA-F]{8}(?![0-9a-fA-F])|#[0-9a-fA-F]{6}(?![0-9a-fA-F])|#[0-9a-fA-F]{3}(?![0-9a-fA-F]))|)"
        R"((rgba?)\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*(?:,\s*([\d.]+%?)\s*)?\)|\b(white|black)\b)",
        QRegularExpression::CaseInsensitiveOption);
    QString res;
    int pos = 0;
    auto it = rx.globalMatch(valeur);
    while (it.hasNext()) {
        const auto m = it.next();
        res += valeur.mid(pos, m.capturedStart() - pos);
        if (!m.captured(1).isEmpty()) {
            const QColor c(m.captured(1));
            res += c.isValid() ? nomCouleur(convertir(c, r)) : m.captured(0);
        } else if (!m.captured(2).isEmpty()) {
            const QColor c(m.captured(3).toInt(), m.captured(4).toInt(), m.captured(5).toInt());
            const QColor n = convertir(c, r);
            if (m.captured(6).isEmpty())
                res += QString("rgb(%1, %2, %3)").arg(n.red()).arg(n.green()).arg(n.blue());
            else
                res += QString("rgba(%1, %2, %3, %4)").arg(n.red()).arg(n.green()).arg(n.blue()).arg(m.captured(6));
        } else {
            res += nomCouleur(convertir(QColor(m.captured(7).toLower()), r));
        }
        pos = m.capturedEnd();
    }
    res += valeur.mid(pos);
    return res;
}

// Fusion, mais les listes déroulantes s'ouvrent sous le champ comme sous Windows : la version « menu » de Fusion
// ignore les couleurs de ligne choisie données par les feuilles de style.
class StyleAtelier : public QProxyStyle
{
public:
    StyleAtelier() : QProxyStyle(QStringLiteral("Fusion")) {}
    int styleHint(StyleHint indice, const QStyleOption *option, const QWidget *widget,
                  QStyleHintReturn *retour) const override
    {
        return indice == SH_ComboBox_Popup ? 0 : QProxyStyle::styleHint(indice, option, widget, retour);
    }
};

// Palette claire de l'appli (carte de visite). Toutes les couleurs sont données : rien n'est repris du thème
// de Windows, l'appli a donc le même aspect sur tous les PC, même si Windows est en thème sombre.
QPalette paletteAtelier()
{
    QPalette p;
    const QList<QPair<QPalette::ColorRole, const char *>> couleurs = {
        {QPalette::Window, "#FAF6EF"}, {QPalette::WindowText, "#16363A"},
        {QPalette::Base, "#FFFDF8"}, {QPalette::AlternateBase, "#FAF6EF"}, {QPalette::Text, "#16363A"},
        {QPalette::PlaceholderText, "#7A8C8E"},
        {QPalette::Button, "#FFFDF8"}, {QPalette::ButtonText, "#16363A"}, {QPalette::BrightText, "#FFFFFF"},
        {QPalette::Highlight, "#13878A"}, {QPalette::HighlightedText, "#FFFDF8"},
        {QPalette::Link, "#13878A"}, {QPalette::LinkVisited, "#0F6F74"},
        {QPalette::ToolTipBase, "#FFFDF8"}, {QPalette::ToolTipText, "#0F6F74"},
        {QPalette::Light, "#FFFFFF"}, {QPalette::Midlight, "#F3EDE3"}, {QPalette::Mid, "#DCD2C1"},
        {QPalette::Dark, "#B9AE9C"}, {QPalette::Shadow, "#8C918A"}};
    for (const auto &c : couleurs) p.setColor(QPalette::All, c.first, QColor(c.second));
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    p.setColor(QPalette::All, QPalette::Accent, QColor("#13878A"));
#endif
    for (QPalette::ColorRole r : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, r, QColor("#9AA9A7"));
    return p;
}

QPalette convertirPalette(const QPalette &claire)
{
    QPalette p = claire;
    for (QPalette::ColorGroup g : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        for (QPalette::ColorRole r : {QPalette::Window, QPalette::Base, QPalette::AlternateBase, QPalette::Button,
                                      QPalette::ToolTipBase, QPalette::Light, QPalette::Midlight, QPalette::Highlight})
            p.setColor(g, r, ModeSombre::fond(claire.color(g, r)));
        for (QPalette::ColorRole r : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText,
                                      QPalette::PlaceholderText, QPalette::HighlightedText, QPalette::Link})
            p.setColor(g, r, ModeSombre::texte(claire.color(g, r)));
        for (QPalette::ColorRole r : {QPalette::Mid, QPalette::Dark, QPalette::Shadow})
            p.setColor(g, r, ModeSombre::bordure(claire.color(g, r)));
    }
    return p;
}

// Avec une feuille de style sur l'application (infobulles, cadre.cpp), Qt ne transmet pas la nouvelle palette aux
// widgets déjà créés, et chaque widget visé par une feuille de style garde une copie complète de l'ancienne :
// calendriers noirs et listes au texte pâle sur une page claire. Ici, chaque couleur restée de l'autre mode
// prend celle du mode en cours ; les couleurs données par les feuilles de style ne bougent pas.
void suivrePalette(QWidget *w)
{
    static bool enCours = false;
    if (enCours || !w->testAttribute(Qt::WA_SetPalette) || w->property("paletteModule").toBool()) return;
    const QPalette &autre = g_sombre ? g_paletteClaire : g_paletteSombre;
    const QPalette &voulue = g_sombre ? g_paletteSombre : g_paletteClaire;
    QPalette p = w->palette();
    bool change = false;
    for (QPalette::ColorGroup g : {QPalette::Active, QPalette::Inactive, QPalette::Disabled})
        for (int r = 0; r < QPalette::NColorRoles; ++r) {
            const auto role = static_cast<QPalette::ColorRole>(r);
            const QRgb ancienne = autre.color(g, role).rgba();   // rgba : la même couleur peut venir d'un « #hex » ou d'un calcul
            if (role == QPalette::NoRole || p.brush(g, role).style() != Qt::SolidPattern
                || p.color(g, role).rgba() != ancienne || voulue.color(g, role).rgba() == ancienne) continue;
            p.setColor(g, role, voulue.color(g, role));
            change = true;
        }
    if (!change) return;
    enCours = true;
    w->setPalette(p);
    enCours = false;
}

void changerPalette()
{
    QApplication::setPalette(g_sombre ? g_paletteSombre : g_paletteClaire);
    QEvent e(QEvent::ApplicationPaletteChange);
    for (QWidget *w : QApplication::allWidgets()) {
        QCoreApplication::sendEvent(w, &e);
        if (w->isVisible()) suivrePalette(w);   // page cachée : au moment où elle s'affiche
    }
}

const QPixmap &photoClaire()
{
    static const QPixmap p(":/icons/fond.png");
    return p;
}

const QPixmap &photoSombre()
{
    static const QPixmap p(":/icons/fond_sombre.png");
    return p;
}

// Un QLabel qui affiche la photo de fond (icons/fond.png) : même taille et mêmes pixels
bool estPhotoFond(const QLabel *l)
{
    const QPixmap px = l->pixmap();
    if (px.isNull() || photoClaire().isNull() || px.size() != photoClaire().size()) return false;
    if (px.cacheKey() == photoClaire().cacheKey()) return true;
    static const QImage ref = photoClaire().toImage();
    const QImage img = px.toImage();
    for (const QPoint &pt : {QPoint(10, 10), QPoint(545, 381), QPoint(1000, 700), QPoint(200, 600)})
        if (img.pixel(pt) != ref.pixel(pt)) return false;
    return true;
}

// Petites icônes foncées (œil, crayon, poubelle, titres de cartes...) : éclaircies, elles se perdaient sur le fond nuit
const char *P_ICONE = "sombreIcone";           // icône ou image claire d'origine
const char *P_ICONE_CLE = "sombreIconeCle";    // clé de l'image déjà traitée (convertie ou laissée telle quelle)
constexpr int ICONE_MAX = 40;

bool eclaircir(const QPixmap &source, QPixmap *resultat)
{
    if (source.isNull() || source.width() > ICONE_MAX * source.devicePixelRatio() * 4 || source.height() > 256) return false;
    QImage img = source.toImage().convertToFormat(QImage::Format_ARGB32);
    int visibles = 0, fonces = 0;
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *l = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            if (qAlpha(l[x]) < 60) continue;
            ++visibles;
            if (QColor(l[x]).lightnessF() < 0.45) ++fonces;
        }
    }
    // seulement un dessin d'une couleur sur fond transparent : ni photo, ni icône dans un rond clair
    if (visibles == 0 || visibles > img.width() * img.height() * 85 / 100 || fonces < visibles * 9 / 10) return false;
    QHash<QRgb, QRgb> deja;
    for (int y = 0; y < img.height(); ++y) {
        QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            if (qAlpha(l[x]) == 0) continue;
            const QRgb cle = l[x] | 0xff000000;
            auto it = deja.constFind(cle);
            if (it == deja.constEnd()) it = deja.insert(cle, ModeSombre::texte(QColor(cle)).rgb());
            l[x] = qRgba(qRed(*it), qGreen(*it), qBlue(*it), qAlpha(l[x]));
        }
    }
    *resultat = QPixmap::fromImage(img);
    resultat->setDevicePixelRatio(source.devicePixelRatio());
    return true;
}

void traiterIcone(QWidget *w)
{
    if (auto *b = qobject_cast<QAbstractButton *>(w)) {
        if (b->icon().isNull() || b->property(P_ICONE_CLE).toLongLong() == b->icon().cacheKey()) return;
        const QIcon claire = b->icon();
        b->setProperty(P_ICONE, QVariant());
        QPixmap px;
        if (b->iconSize().width() <= ICONE_MAX && eclaircir(claire.pixmap(b->iconSize() * 2), &px)) {
            b->setProperty(P_ICONE, QVariant::fromValue(claire));
            b->setIcon(QIcon(px));
        }
        b->setProperty(P_ICONE_CLE, b->icon().cacheKey());
    } else if (auto *l = qobject_cast<QLabel *>(w)) {
        const QPixmap claire = l->pixmap();
        if (claire.isNull() || l->property(P_PHOTO).toBool() || l->width() > 60
            || l->property(P_ICONE_CLE).toLongLong() == claire.cacheKey()) return;
        l->setProperty(P_ICONE, QVariant());
        QPixmap px;
        if (eclaircir(claire, &px)) {
            l->setProperty(P_ICONE, QVariant::fromValue(claire));
            l->setPixmap(px);
        }
        l->setProperty(P_ICONE_CLE, l->pixmap().cacheKey());
    }
}

void remettreIcone(QWidget *w)
{
    const QVariant claire = w->property(P_ICONE), cle = w->property(P_ICONE_CLE);
    if (!cle.isValid()) return;
    if (claire.isValid()) {                    // sauf si le module a changé l'image entre-temps
        if (auto *b = qobject_cast<QAbstractButton *>(w)) {
            if (b->icon().cacheKey() == cle.toLongLong()) b->setIcon(claire.value<QIcon>());
        } else if (auto *l = qobject_cast<QLabel *>(w)) {
            if (l->pixmap().cacheKey() == cle.toLongLong()) l->setPixmap(claire.value<QPixmap>());
        }
    }
    w->setProperty(P_ICONE, QVariant());
    w->setProperty(P_ICONE_CLE, QVariant());
}

// Délégué des tableaux et des listes : couleurs posées case par case (texte, fond)
class DelegueSombre : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        if (!g_sombre) return;
        if (index.data(Qt::ForegroundRole).isValid()) {
            const QColor t = ModeSombre::texte(option->palette.color(QPalette::Text));
            option->palette.setColor(QPalette::Text, t);
            option->palette.setColor(QPalette::HighlightedText, t);
        }
        if (option->backgroundBrush.style() != Qt::NoBrush)
            option->backgroundBrush.setColor(ModeSombre::fond(option->backgroundBrush.color()));
    }
};

void traiterStyle(QWidget *w)
{
    const QString actuel = w->styleSheet();
    if (actuel.isEmpty() || w->property(P_STYLE_SOMBRE).toString() == actuel) return;
    const QString sombre = ModeSombre::style(actuel);
    w->setProperty(P_STYLE_CLAIR, actuel);
    w->setProperty(P_STYLE_SOMBRE, sombre);
    if (sombre != actuel) {
        g_enCours = true;
        w->setStyleSheet(sombre);
        g_enCours = false;
    }
}

void traiterTexte(QLabel *l)
{
    const QString actuel = l->text();
    if (actuel.isEmpty() || l->property(P_TEXTE_SOMBRE).toString() == actuel) return;
    if (l->textFormat() == Qt::PlainText || !Qt::mightBeRichText(actuel)) return;
    const QString sombre = ModeSombre::html(actuel);
    if (sombre == actuel) return;
    l->setProperty(P_TEXTE_CLAIR, actuel);
    l->setProperty(P_TEXTE_SOMBRE, sombre);
    g_enCours = true;
    l->setText(sombre);
    g_enCours = false;
}

void traiterGraphique(QChartView *v)
{
    QChart *c = v->chart();
    if (!c || c->property(P_GRAPHIQUE).isValid()) return;
    QVariantList memo;
    memo << QVariant::fromValue(c->backgroundBrush()) << QVariant::fromValue(c->plotAreaBackgroundBrush())
         << QVariant::fromValue(c->titleBrush()) << QVariant::fromValue(c->legend()->labelColor());
    c->setProperty(P_GRAPHIQUE, memo);
    if (v->backgroundBrush().style() != Qt::NoBrush) {       // cadre autour du graphique
        v->setProperty(P_GRAPHIQUE, QVariant::fromValue(v->backgroundBrush()));
        v->setBackgroundBrush(ModeSombre::fond(v->backgroundBrush().color()));
    }
    QBrush b = c->backgroundBrush();
    if (b.gradient()) b = QBrush(ModeSombre::fond(Qt::white));   // thème par défaut : dégradé blanc, setColor n'y change rien
    else b.setColor(ModeSombre::fond(b.color()));
    c->setBackgroundBrush(b);
    QBrush pa = c->plotAreaBackgroundBrush();
    pa.setColor(ModeSombre::fond(pa.color()));
    c->setPlotAreaBackgroundBrush(pa);
    QBrush t = c->titleBrush();
    t.setColor(ModeSombre::texte(t.color()));
    c->setTitleBrush(t);
    c->legend()->setLabelColor(ModeSombre::texte(c->legend()->labelColor()));
    for (QAbstractSeries *s : c->series())       // étiquettes des parts (camemberts)
        if (auto *pie = qobject_cast<QPieSeries *>(s))
            for (QPieSlice *part : pie->slices()) {
                part->setProperty(P_GRAPHIQUE, part->labelColor());
                part->setLabelColor(ModeSombre::texte(part->labelColor()));
            }
    for (QAbstractAxis *a : c->axes()) {
        QVariantList ma;
        ma << a->labelsColor() << a->gridLineColor() << a->linePenColor() << QVariant::fromValue(a->titleBrush());
        a->setProperty(P_GRAPHIQUE, ma);
        a->setLabelsColor(ModeSombre::texte(a->labelsColor()));
        a->setGridLineColor(ModeSombre::bordure(a->gridLineColor()));
        a->setLinePenColor(ModeSombre::bordure(a->linePenColor()));
        QBrush tb = a->titleBrush();
        tb.setColor(ModeSombre::texte(tb.color()));
        a->setTitleBrush(tb);
    }
}

void remettreGraphique(QChartView *v)
{
    QChart *c = v->chart();
    if (!c || !c->property(P_GRAPHIQUE).isValid()) return;
    const QVariantList m = c->property(P_GRAPHIQUE).toList();
    if (m.size() == 4) {
        c->setBackgroundBrush(m[0].value<QBrush>());
        c->setPlotAreaBackgroundBrush(m[1].value<QBrush>());
        c->setTitleBrush(m[2].value<QBrush>());
        c->legend()->setLabelColor(m[3].value<QColor>());
    }
    c->setProperty(P_GRAPHIQUE, QVariant());
    if (v->property(P_GRAPHIQUE).isValid()) {
        v->setBackgroundBrush(v->property(P_GRAPHIQUE).value<QBrush>());
        v->setProperty(P_GRAPHIQUE, QVariant());
    }
    for (QAbstractSeries *s : c->series())
        if (auto *pie = qobject_cast<QPieSeries *>(s))
            for (QPieSlice *part : pie->slices()) {
                const QVariant v0 = part->property(P_GRAPHIQUE);
                if (v0.isValid()) part->setLabelColor(v0.value<QColor>());
                part->setProperty(P_GRAPHIQUE, QVariant());
            }
    for (QAbstractAxis *a : c->axes()) {
        const QVariantList ma = a->property(P_GRAPHIQUE).toList();
        if (ma.size() == 4) {
            a->setLabelsColor(ma[0].value<QColor>());
            a->setGridLineColor(ma[1].value<QColor>());
            a->setLinePenColor(ma[2].value<QColor>());
            a->setTitleBrush(ma[3].value<QBrush>());
        }
        a->setProperty(P_GRAPHIQUE, QVariant());
    }
}

void couleurWeekEnd(QCalendarWidget *cal, const QColor &couleur)
{
    for (Qt::DayOfWeek j : {Qt::Saturday, Qt::Sunday}) {
        QTextCharFormat f = cal->weekdayTextFormat(j);
        f.setForeground(couleur);
        cal->setWeekdayTextFormat(j, f);
    }
}

// Tout ce qu'un widget affiche, converti une fois (à l'affichage ou au passage en mode sombre)
void convertirWidget(QWidget *w)
{
    traiterStyle(w);
    // seulement les palettes posées par nos modules (design/dialogue.cpp) : les autres suivent celle de l'appli
    if (w->property("paletteModule").toBool() && !w->property(P_PALETTE).isValid()) {
        w->setProperty(P_PALETTE, QVariant::fromValue(w->palette()));
        w->setPalette(convertirPalette(w->palette()));
    }
    if (auto *l = qobject_cast<QLabel *>(w)) {
        if (!l->property(P_PHOTO).toBool() && estPhotoFond(l)) {
            l->setProperty(P_PHOTO, true);
            l->setPixmap(photoSombre());
        }
        traiterTexte(l);
    }
    traiterIcone(w);
    if (auto *v = qobject_cast<QAbstractItemView *>(w)) {
        QAbstractItemDelegate *d = v->itemDelegate();
        if (d && !v->property(P_DELEGUE).toBool() && d->objectName() != "traduction"
            && qstrcmp(d->metaObject()->className(), "QStyledItemDelegate") == 0) {
            v->setProperty(P_DELEGUE, true);
            v->setItemDelegate(new DelegueSombre(v));
        }
    }
    if (auto *cv = qobject_cast<QChartView *>(w)) traiterGraphique(cv);
    if (auto *cal = qobject_cast<QCalendarWidget *>(w); cal && !cal->property(P_CALENDRIER).isValid()) {
        const QTextCharFormat f = cal->weekdayTextFormat(Qt::Sunday);   // samedi, dimanche : rouge illisible sur fond nuit
        cal->setProperty(P_CALENDRIER, f.foreground().color());
        couleurWeekEnd(cal, QColor("#F2A06B"));
    }
    if (w->isWindow()) ModeSombre::barreTitre(w);
}

void remettreWidget(QWidget *w)
{
    const QVariant sombre = w->property(P_STYLE_SOMBRE);
    if (sombre.isValid()) {
        if (w->styleSheet() == sombre.toString()) {
            g_enCours = true;
            w->setStyleSheet(w->property(P_STYLE_CLAIR).toString());
            g_enCours = false;
        }
        w->setProperty(P_STYLE_SOMBRE, QVariant());
        w->setProperty(P_STYLE_CLAIR, QVariant());
    }
    if (w->property(P_PALETTE).isValid()) {
        w->setPalette(w->property(P_PALETTE).value<QPalette>());
        w->setProperty(P_PALETTE, QVariant());
    }
    remettreIcone(w);
    if (auto *l = qobject_cast<QLabel *>(w)) {
        if (l->property(P_PHOTO).toBool()) {
            l->setPixmap(photoClaire());
            l->setProperty(P_PHOTO, QVariant());
        }
        const QVariant t = l->property(P_TEXTE_SOMBRE);
        if (t.isValid()) {
            if (l->text() == t.toString()) {
                g_enCours = true;
                l->setText(l->property(P_TEXTE_CLAIR).toString());
                g_enCours = false;
            }
            l->setProperty(P_TEXTE_SOMBRE, QVariant());
            l->setProperty(P_TEXTE_CLAIR, QVariant());
        }
    }
    if (auto *v = qobject_cast<QAbstractItemView *>(w)) {
        if (v->property(P_DELEGUE).toBool()) {
            QAbstractItemDelegate *actuel = v->itemDelegate();
            if (dynamic_cast<DelegueSombre *>(actuel)) {
                v->setItemDelegate(new QStyledItemDelegate(v));
                actuel->deleteLater();
            }
            v->setProperty(P_DELEGUE, QVariant());
        }
    }
    if (auto *cv = qobject_cast<QChartView *>(w)) remettreGraphique(cv);
    if (auto *cal = qobject_cast<QCalendarWidget *>(w); cal && cal->property(P_CALENDRIER).isValid()) {
        couleurWeekEnd(cal, cal->property(P_CALENDRIER).value<QColor>());
        cal->setProperty(P_CALENDRIER, QVariant());
    }
    if (w->isWindow()) ModeSombre::barreTitre(w);
}

class FiltreSombre : public QObject
{
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (!g_suivre || !o->isWidgetType()) return false;
        auto *w = static_cast<QWidget *>(o);
        if (e->type() == QEvent::Show || e->type() == QEvent::PaletteChange) suivrePalette(w);
        if (!g_sombre || g_enCours) return false;
        switch (e->type()) {
        case QEvent::Show:
            convertirWidget(w);
            break;
        case QEvent::StyleChange:            // un module vient de changer la feuille de style
            if (w->isVisible()) traiterStyle(w);   // page cachée : convertie quand elle s'affiche
            break;
        case QEvent::Paint:                  // texte HTML d'un libellé (couleurs dans le texte)
            if (auto *l = qobject_cast<QLabel *>(w)) traiterTexte(l);
            traiterIcone(w);                 // un module vient de changer l'icône
            break;
        default:
            break;
        }
        return false;
    }
};

} // namespace

void ModeSombre::initialiser(QApplication &app)
{
    static bool fait = false;
    if (fait) return;
    fait = true;
    // même style de base sur tous les PC : celui de Windows 11 mélange ses couleurs à celles de l'appli
    QApplication::setStyle(new StyleAtelier);
    g_paletteClaire = paletteAtelier();
    changerPalette();
    auto *filtre = new FiltreSombre;
    filtre->setParent(&app);
    app.installEventFilter(filtre);
}

bool ModeSombre::actif() { return g_sombre; }

void ModeSombre::appliquer(bool sombre)
{
    if (sombre == g_sombre) return;
    g_sombre = sombre;
    if (sombre && !g_suivre) {
        g_suivre = true;
        g_paletteSombre = convertirPalette(g_paletteClaire);
    }
    changerPalette();
    const auto widgets = QApplication::allWidgets();
    if (sombre) {
        // ce qui est affiché change tout de suite ; le reste au moment où il s'affiche
        for (QWidget *w : widgets)
            if (w->isVisible()) convertirWidget(w);
    } else {
        for (QWidget *w : widgets) remettreWidget(w);
    }
    for (QWidget *w : widgets) w->update();
}

QColor ModeSombre::fond(const QColor &c)
{
    if (!g_sombre || !c.isValid()) return c;
    const double l = c.lightnessF();
    if (l < 0.62) return c;                       // couleur vive ou déjà foncée : on la garde
    float h = c.hslHueF(), s = c.hslSaturationF();
    // v46 : blanc, gris ET crèmes / lin -> pétrole nuit (avant, les crèmes devenaient marron)
    const bool neutre = h < 0 || (h * 360 >= 18 && h * 360 <= 62 && l >= 0.86);
    if (neutre) { h = 186.0f / 360.0f; s = 0.34f; }
    else s = qBound(0.12f, s * 0.45f, 0.45f);
    return QColor::fromHslF(h, s, 0.115 + (1.0 - l) * 0.45, c.alphaF());
}

QColor ModeSombre::texte(const QColor &c)
{
    if (!g_sombre || !c.isValid()) return c;
    const double l = c.lightnessF();
    float h = c.hslHueF(), s = c.hslSaturationF();
    if (l >= 0.62 || (s > 0.7f && l >= 0.42)) return c;   // texte déjà clair, ou couleur vive lisible
    const double nl = (s > 0.5f ? 0.72 : 0.80) + (0.62 - l) * 0.25;
    if (h < 0) { h = 0; s = 0; }
    else s = qMin(s, 0.75f);
    return QColor::fromHslF(h, s, qMin(0.97, nl), c.alphaF());
}

QColor ModeSombre::bordure(const QColor &c)
{
    if (!g_sombre || !c.isValid()) return c;
    const double l = c.lightnessF();
    if (l < 0.72) return c;
    float h = c.hslHueF(), s = c.hslSaturationF();
    if (h < 0 || (h * 360 >= 18 && h * 360 <= 62 && l >= 0.80)) { h = 186.0f / 360.0f; s = 0.28f; }
    else s = qMin(s, 0.4f);
    return QColor::fromHslF(h, s, 0.20 + (1.0 - l) * 0.35, c.alphaF());
}

QString ModeSombre::style(const QString &feuille)
{
    if (!g_sombre || feuille.isEmpty()) return feuille;
    static QHash<QString, QString> cache;
    const auto it = cache.constFind(feuille);
    if (it != cache.constEnd()) return *it;
    // « propriété : valeur » (dans les accolades ou directement sur le widget)
    static const QRegularExpression rx(R"(([A-Za-z-]+)(\s*:\s*)([^;{}]*))");
    QString res;
    int pos = 0;
    auto m = rx.globalMatch(feuille);
    while (m.hasNext()) {
        const auto x = m.next();
        const Role r = roleDe(x.captured(1));
        if (r == RAucun) continue;
        res += feuille.mid(pos, x.capturedStart(3) - pos);
        res += convertirValeur(x.captured(3), r);
        pos = x.capturedEnd(3);
    }
    res += feuille.mid(pos);
    static const QRegularExpression fleche(R"(((?:chevron|ic_chev)_(?:bas|haut|down|up|left|right))\.png)");
    res.replace(fleche, "\\1_clair.png");           // flèches des listes : invisibles sur fond foncé sinon
    if (cache.size() > 20000) cache.clear();
    cache.insert(feuille, res);
    return res;
}

QString ModeSombre::html(const QString &texte)
{
    if (!g_sombre || texte.isEmpty()) return texte;
    if (!texte.contains("color", Qt::CaseInsensitive) && !texte.contains("background", Qt::CaseInsensitive))
        return texte;
    static QHash<QString, QString> cache;
    const auto it = cache.constFind(texte);
    if (it != cache.constEnd()) return *it;
    QString res = texte;
    // style='...' / style="..."
    static const QRegularExpression rxStyle(R"(style\s*=\s*(['"])(.*?)\1)",
                                            QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    QString tmp;
    int pos = 0;
    auto m = rxStyle.globalMatch(res);
    while (m.hasNext()) {
        const auto x = m.next();
        tmp += res.mid(pos, x.capturedStart(2) - pos) + style(x.captured(2));
        pos = x.capturedEnd(2);
    }
    tmp += res.mid(pos);
    res = tmp;
    // <font color="#..."> et bgcolor="#..."
    static const QRegularExpression rxAttr(R"(\b(bgcolor|color)\s*=\s*(['"]?)(#[0-9a-fA-F]{3,8}|[a-zA-Z]+)\2)",
                                           QRegularExpression::CaseInsensitiveOption);
    tmp.clear();
    pos = 0;
    m = rxAttr.globalMatch(res);
    while (m.hasNext()) {
        const auto x = m.next();
        const QColor c(x.captured(3));
        tmp += res.mid(pos, x.capturedStart(3) - pos);
        tmp += c.isValid() ? nomCouleur(x.captured(1).toLower() == "bgcolor" ? fond(c) : ModeSombre::texte(c))
                           : x.captured(3);
        pos = x.capturedEnd(3);
    }
    tmp += res.mid(pos);
    res = tmp;
    if (cache.size() > 20000) cache.clear();
    cache.insert(texte, res);
    return res;
}

void ModeSombre::barreTitre(QWidget *fenetre)
{
#ifdef Q_OS_WIN
    if (!fenetre || !fenetre->isWindow() || !fenetre->testAttribute(Qt::WA_WState_Created)) return;
    const BOOL sombre = g_sombre ? TRUE : FALSE;
    DwmSetWindowAttribute(reinterpret_cast<HWND>(fenetre->winId()), 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */,
                          &sombre, sizeof(sombre));
#else
    Q_UNUSED(fenetre);
#endif
}

//  TAILLE DE L'APPLICATION (zoom) : appliquée au démarrage, puis changée en direct
namespace {
// même réglage qu'avant (« zoomApp », en pourcent) : la taille déjà choisie sur cet ordinateur est gardée
QSettings reglagesPoste() { return QSettings(ORGANISATION, APPLICATION); }
}

double Parametres::zoom()
{
    return qBound(ZOOM_MIN, reglagesPoste().value("zoomApp", 100).toInt() / 100.0, ZOOM_MAX);
}

void Parametres::setZoom(double facteur)
{
    reglagesPoste().setValue("zoomApp", qRound(qBound(ZOOM_MIN, facteur, ZOOM_MAX) * 100));
}

// Le plus petit zoom : le même sur tous les écrans (comme avant dans cette version)
double Parametres::zoomMinimum() { return ZOOM_MIN; }

// v50 (repris de la version liquide) : le plus grand zoom qui laisse la fenêtre principale ENTIÈRE dans
// l'écran (sinon la fenêtre agrandie déborde : boutons du haut coupés, pages tronquées).
namespace {
const int ZOOM_LARGEUR_MIN = 1150;   // place qu'il faut à l'application (connexion comprise) pour tout afficher
const int ZOOM_HAUTEUR_MIN = 740;
}

double Parametres::zoomMaximum()
{
    QScreen *ecran = QGuiApplication::primaryScreen();
    QWidget *principale = nullptr;
    for (QWidget *w : QApplication::topLevelWidgets())
        if (w->isVisible() && !qobject_cast<QDialog *>(w) && w->minimumWidth() > 600) { principale = w; break; }
    if (principale && principale->screen()) ecran = principale->screen();
    if (!ecran) return ZOOM_MAX;
    const QSize minimum = principale ? principale->minimumSize() : QSize(1100, 640);
    // place de l'écran à 100 % (la taille logique actuelle remise à l'échelle du zoom en cours)
    const QSizeF a100 = QSizeF(ecran->availableGeometry().size()) * zoomApplique();
    double max = 1.0;
    for (int n = 100; n <= qRound(ZOOM_MAX * 100); n += 5)
        if (a100.width() / (n / 100.0) >= qMax(minimum.width(), ZOOM_LARGEUR_MIN)
            && a100.height() / (n / 100.0) >= qMax(minimum.height() + 30, ZOOM_HAUTEUR_MIN))
            max = n / 100.0;
    return max;
}

namespace {
// Nouveau facteur pour chaque écran, puis chaque fenêtre est prévenue (nouvelle densité de pixels + même
// place réelle à l'écran) : elle se redessine et replace tout. Pas de setGeometry / resize sur la fenêtre
// principale (sous Windows, une fenêtre agrandie déplacée pendant le changement restait figée en petit).
void changerEchelle(double facteur)
{
    for (QScreen *ecran : QGuiApplication::screens())
        QHighDpiScaling::setScreenFactor(ecran, facteur);
    for (QWindow *w : QGuiApplication::allWindows()) {
        if (!w->handle()) continue;
        QWindowSystemInterface::handleWindowDevicePixelRatioChanged<QWindowSystemInterface::SynchronousDelivery>(w);
        QWindowSystemInterface::handleGeometryChange<QWindowSystemInterface::SynchronousDelivery>(w, w->handle()->geometry());
    }
    // fenêtres ouvertes (Mon profil, fiches…) : jamais plus grandes que l'écran, entièrement visibles
    for (QWidget *w : QApplication::topLevelWidgets()) {
        if (!w->isVisible()) continue;
        if (qobject_cast<QDialog *>(w) && w->screen()) {
            const QRect zone = w->screen()->availableGeometry();
            QRect g = w->frameGeometry();
            const QSize marge = g.size() - w->size();
            const QSize taille = w->size().boundedTo(zone.size() - marge);
            if (taille != w->size()) w->resize(taille);
            g = w->frameGeometry();
            if (g.right() > zone.right()) g.moveRight(zone.right());
            if (g.bottom() > zone.bottom()) g.moveBottom(zone.bottom());
            if (g.left() < zone.left()) g.moveLeft(zone.left());
            if (g.top() < zone.top()) g.moveTop(zone.top());
            if (g.topLeft() != w->frameGeometry().topLeft()) w->move(g.topLeft());
        }
        w->update();
    }
}
} // namespace

void Parametres::appliquerZoomAuDemarrage()
{
    // main.cpp, juste après QApplication et avant la première fenêtre :
    // jamais plus que ce que l'écran permet (sinon la fenêtre déborde dès l'ouverture)
    double z = qMax(zoom(), zoomMinimum());
    if (QScreen *ecran = QGuiApplication::primaryScreen()) {
        const QSize a = ecran->availableGeometry().size();
        while (z > 1.0 + 1e-6 && (a.width() / z < ZOOM_LARGEUR_MIN || a.height() / z < ZOOM_HAUTEUR_MIN))
            z -= 0.05;
    }
    if (qFuzzyCompare(z, 1.0)) return;
    changerEchelle(z);
    zoomApplique() = z;
}

// Taille changée dans « Mon profil > Affichage » ou au clavier : appliquée tout de suite à toutes les fenêtres.
// Comme un navigateur : l'écran garde l'image actuelle pendant que tout est replacé, puis la nouvelle
// taille apparaît d'un coup (pas d'étape intermédiaire ni d'image doublée).
void Parametres::appliquerZoom()
{
    const double z = qBound(zoomMinimum(), zoom(), qMax(1.0, zoomMaximum()));
    if (qFuzzyCompare(zoomApplique(), z)) return;
    QList<QPointer<QWidget>> gelees;
    for (QWidget *w : QApplication::topLevelWidgets())
        if (w->isVisible() && w->updatesEnabled()) {
            w->setUpdatesEnabled(false);
            gelees << w;
        }
    changerEchelle(z);
    zoomApplique() = z;
    QTimer::singleShot(60, qApp, [gelees] {
        for (const QPointer<QWidget> &w : gelees)
            if (w) {
                w->setUpdatesEnabled(true);
                w->repaint();
            }
    });
}

// Ctrl + / Ctrl - / Ctrl 0 et Ctrl + molette (comme un navigateur), par pas de 5 %
void Parametres::zoomPas(int sens)
{
    const double actuel = zoomApplique();
    double z = sens == 0 ? 1.0 : qRound(actuel * 20 + sens) / 20.0;
    if (sens > 0 && z > zoomMaximum() + 1e-6) {
        if (QWidget *active = QApplication::activeWindow())
            QToolTip::showText(active->mapToGlobal(QPoint(active->width() / 2 - 90, 70)),
                               QString("Taille maximum pour cet écran : %1 %").arg(qRound(actuel * 100)), active, QRect(), 1800);
        return;
    }
    z = qBound(zoomMinimum(), z, ZOOM_MAX);
    if (qFuzzyCompare(z, actuel)) return;
    setZoom(z);
    appliquerZoom();
    if (QWidget *active = QApplication::activeWindow())
        QToolTip::showText(active->mapToGlobal(QPoint(active->width() / 2 - 40, 70)),
                           QString("Taille : %1 %").arg(qRound(zoomApplique() * 100)), active, QRect(), 1400);
}

namespace {
class FiltreZoom : public QObject
{
public:
    using QObject::QObject;
protected:
    bool eventFilter(QObject *objet, QEvent *e) override
    {
        if (e->type() == QEvent::Wheel && objet->isWidgetType()) {
            auto *roue = static_cast<QWheelEvent *>(e);
            if (roue->modifiers() & Qt::ControlModifier) {
                m_cumul += roue->angleDelta().y();
                if (qAbs(m_cumul) >= 120 && m_minuteur.elapsed() > 250) {
                    const int sens = m_cumul > 0 ? 1 : -1;
                    m_cumul = 0;
                    m_minuteur.restart();
                    QTimer::singleShot(0, qApp, [sens] { Parametres::zoomPas(sens); });
                }
                return true;
            }
        }
        return QObject::eventFilter(objet, e);
    }
private:
    int m_cumul = 0;
    QElapsedTimer m_minuteur = [] { QElapsedTimer t; t.start(); return t; }();
};
}

void Parametres::installerRaccourcisZoom(QWidget *fenetre)
{
    auto raccourci = [fenetre](const QKeySequence &touches, int sens) {
        auto *s = new QShortcut(touches, fenetre);
        s->setContext(Qt::ApplicationShortcut);
        QObject::connect(s, &QShortcut::activated, fenetre, [sens] { QTimer::singleShot(0, qApp, [sens] { zoomPas(sens); }); });
    };
    raccourci(QKeySequence("Ctrl++"), 1);
    raccourci(QKeySequence("Ctrl+="), 1);
    raccourci(QKeySequence("Ctrl+-"), -1);
    raccourci(QKeySequence("Ctrl+0"), 0);
    raccourci(QKeySequence(Qt::CTRL | Qt::Key_Agrave), 0);   // clavier AZERTY : la touche 0 donne « à »
    static FiltreZoom *filtre = nullptr;
    if (!filtre) {
        filtre = new FiltreZoom(qApp);
        qApp->installEventFilter(filtre);
    }
}

double &Parametres::zoomApplique()
{
    static double z = 1.0;   // QHighDpiScaling : facteur global de départ
    return z;
}

// Module Paramètres : droits d'accès selon le poste (voir droits.h)

namespace {
bool g_ouverte = false;
bool g_admin = false;
bool g_livreur = false;
int g_id = 0;
QString g_poste;
QString g_login;
QHash<QString, Droits::Niveau> g_droits;

QHash<QString, Droits::Niveau> droitsDuPoste(const QString &poste)
{
    using namespace Droits;
    const QString p = poste.toLower();
    QHash<QString, Niveau> d = {{"employe", Voir}};                // tout le monde : le planning, en lecture
    if (p.contains("vendeu")) {
        d["produit"] = Voir;
        d["commande"] = Modifier;
        d["client"] = Modifier;
    } else if (p.contains("magasinier")) {
        d["produit"] = Modifier;
        d["fournisseur"] = Modifier;
    } else if (p.contains("coutur")) {
        d["produit"] = Voir;
        d["equipement"] = Voir;
    } else if (p.contains("livreu")) {
        d["commande"] = Voir;
    } else {
        d["produit"] = Voir;                                       // poste inconnu : le minimum
    }
    return d;
}
}

namespace Droits {

void ouvrirSession(const QString &login)
{
    g_ouverte = true;
    g_admin = g_livreur = false;
    g_id = 0;
    g_poste.clear();
    g_login = login.trimmed();

    QSqlQuery q;
    q.prepare("SELECT ID_EMPLOYE, POSTE FROM EMPLOYE "
              "WHERE (UPPER(LOGIN) = UPPER(:login) "
              "       OR (UPPER(:login) = 'ADMIN' AND UPPER(LOGIN) = 'ADMINN') "
              "       OR (UPPER(:login) = 'ADMINN' AND UPPER(LOGIN) = 'ADMIN'))");
    q.bindValue(":login", login.trimmed());
    if (q.exec() && q.next()) {
        g_id = q.value(0).toInt();
        g_poste = q.value(1).toString().trimmed();
        g_admin = g_poste.contains("admin", Qt::CaseInsensitive);
        g_livreur = !g_admin && g_poste.contains("livreu", Qt::CaseInsensitive);
    } else {
        qWarning("Droits : poste introuvable (%s)", qPrintable(q.lastError().text()));
#ifndef AVEC_CONNEXION
        g_admin = true;   // module seul, sans page de connexion : tout est ouvert
#endif
    }
    g_droits = droitsDuPoste(g_poste);
}

bool sessionOuverte() { return g_ouverte; }
bool admin() { return !g_ouverte || g_admin; }   // avant la connexion : l'application se construit
bool livreur() { return g_ouverte && g_livreur; }
int idEmploye() { return g_id; }

bool peut(const QString &module, Niveau niveau)
{
    return admin() || g_droits.value(module, Aucun) >= niveau;
}

bool exiger(QWidget *parent, const QString &module, Niveau niveau)
{
    if (peut(module, niveau)) return true;
    Fenetre::information(parent, "Accès réservé", "Votre poste ne permet pas cette action. Demandez à un administrateur.");
    return false;
}

bool saLivraison(const QString &idCommande)
{
    QSqlQuery q;
    q.prepare("SELECT COUNT(*) FROM LIVRER WHERE ID_COMMANDE = :id AND ID_EMPLOYE = :emp");
    q.bindValue(":id", idCommande);
    q.bindValue(":emp", g_id);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

bool notification(const QString &m, const QString &cible)
{
    if (m == "rappels") return cible.compare(g_login, Qt::CaseInsensitive) == 0;   // seulement à la personne qui l'a demandé
    if (admin()) return true;
    if (m == "commandes" || m.isEmpty())
        return peut("commande", Voir) && (!g_livreur || saLivraison(cible));
    if (m == "devis" || m == "fabriquer" || m == "corbeille") return peut("commande", Modifier);
    if (m == "clients") return peut("client", Voir);
    if (m == "produits") return peut("produit", Voir);
    if (m == "achats" || m == "fournisseurs") return peut("fournisseur", Voir);
    if (m == "equipements" || m == "entretiens") return peut("equipement", Voir);
    return false;   // employés, production : administrateur
}

} // namespace Droits
