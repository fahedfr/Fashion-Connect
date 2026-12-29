//  Module Langue : français / arabe (voir langue.h)
#include "langue.h"
#include "parametres.h"

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFile>
#include <QGroupBox>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QSpinBox>
#include <QStyleOptionComboBox>
#include <QStylePainter>
#include <QStyledItemDelegate>
#include <QTabBar>
#include <QTextEdit>
#include <QTextStream>
#include <QAbstractButton>
#include <QWidget>

#include <functional>

#include <QtCharts/QAbstractAxis>
#include <QtCharts/QAbstractBarSeries>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QBarSet>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QPieSeries>
#include <QtCharts/QPieSlice>

namespace Langue {

// En arabe, l'application passe aussi de droite à gauche (listes, formulaires, tableaux, texte aligné à droite).
// Les pages dessinées à des positions fixes gardent leur place (barre latérale à gauche).
static const bool kDroiteAGauche = true;

// Marques invisibles autour d'un texte traduit : le texte arabe se lit de droite à gauche partout
// (même dans un texte français) et on sait qu'il est déjà traduit.
static const QChar kDebutArabe(0x202B);   // RLE
static const QChar kFinArabe(0x202C);     // PDF

namespace {

Code g_langue = Francais;
bool g_initialise = false;

//  Dictionnaire
QHash<QString, QString> g_dico;          // dictionnaire de la langue affichée (arabe ou anglais)
int g_motsMax = 1;                       // nombre de mots de la plus longue clé
QHash<QString, QString> g_dicoAr, g_dicoEn;   // clé normalisée (minuscules) -> arabe / anglais
int g_motsMaxAr = 1, g_motsMaxEn = 1;
QSet<QString> g_sortiesEn;               // textes anglais déjà produits (jamais retraduits)
QSet<QString> g_nomsPropres;             // noms de la base (clients, fournisseurs, articles) : jamais traduits mot à mot
// Phrases à trous du dictionnaire (« Dans %1 jours ») : reconnues dans le texte déjà rempli (« Dans 12 jours »)
struct Modele {
    QRegularExpression motif;
    QStringList parties;                 // traduction découpée : texte, « 1 », texte, « 2 »...
    int lettres = 0;                     // lettres hors des trous : la phrase la plus précise d'abord
};
QList<Modele> g_modeles, g_modelesAr, g_modelesEn;
QHash<QString, QString> g_cache;         // texte complet -> texte traduit

bool estArabe(QChar c)
{
    const ushort u = c.unicode();
    return (u >= 0x0600 && u <= 0x06FF) || (u >= 0x0750 && u <= 0x077F) || (u >= 0xFB50 && u <= 0xFDFF)
           || (u >= 0xFE70 && u <= 0xFEFF);
}

// Ponctuation enlevée au début et à la fin des clés et des traductions : elle reste celle du texte d'origine
bool ponctuationBord(QChar c)
{
    if (c.isLetterOrNumber() || c.isMark()) return false;
    return true;
}

QString normaliser(QString s)
{
    s.replace(QChar(0x2019), '\'').replace(QChar(0x2018), '\'').replace(QChar(0x02BC), '\'');
    s.replace(QChar(0x00A0), ' ').replace(QChar(0x202F), ' ').replace(QChar(0x2009), ' ');
    s = s.toLower().simplified();
    int d = 0, f = s.size();
    while (d < f && ponctuationBord(s.at(d))) ++d;
    while (f > d && ponctuationBord(s.at(f - 1))) --f;
    return s.mid(d, f - d);
}

QString nettoyerTraduction(QString s)
{
    s = s.trimmed();
    // même règle que les clés : la ponctuation de début et de fin reste celle du texte d'origine
    int d = 0, f = s.size();
    while (d < f && ponctuationBord(s.at(d))) ++d;
    while (f > d && ponctuationBord(s.at(f - 1))) --f;
    return s.mid(d, f - d);
}

const QHash<QString, QString> &motsOutils();

// « Dans %1 jours » -> motif « ^Dans (.+?) jours$ » (chaque trou une seule fois)
void ajouterModele(QList<Modele> &modeles, const QString &francais, const QString &traduit)
{
    static const QRegularExpression trou("%([1-9])");
    if (!trou.match(francais).hasMatch()) return;
    Modele m;
    QString motif;
    int pos = 0;
    for (auto it = trou.globalMatch(francais); it.hasNext();) {
        const auto t = it.next();
        motif += QRegularExpression::escape(francais.mid(pos, t.capturedStart() - pos)) + QString("(?<t%1>.+?)").arg(t.captured(1));
        pos = t.capturedEnd();
    }
    motif += QRegularExpression::escape(francais.mid(pos));
    m.motif = QRegularExpression("^" + motif + "$");
    if (!m.motif.isValid()) return;
    for (QChar c : francais) m.lettres += c.isLetter();
    pos = 0;
    for (auto it = trou.globalMatch(traduit); it.hasNext();) {
        const auto t = it.next();
        m.parties << traduit.mid(pos, t.capturedStart() - pos) << t.captured(1);
        pos = t.capturedEnd();
    }
    m.parties << traduit.mid(pos);
    modeles << m;
}

void chargerDictionnaire(const QString &fichier, QHash<QString, QString> &g_dico, int &g_motsMax, QList<Modele> &modeles)
{
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    QTextStream in(&f);
    in.setEncoding(QStringConverter::Utf8);
    while (!in.atEnd()) {
        const QString ligne = in.readLine();
        if (ligne.trimmed().isEmpty() || ligne.startsWith('#')) continue;
        const int tab = ligne.indexOf('\t');
        if (tab <= 0) continue;
        ajouterModele(modeles, ligne.left(tab).simplified(), ligne.mid(tab + 1).trimmed());
        const QString cle = normaliser(ligne.left(tab));
        const QString ar = nettoyerTraduction(ligne.mid(tab + 1));
        if (cle.isEmpty() || ar.isEmpty() || motsOutils().contains(cle)) continue;   // « de », « la »... : voir motsOutils
        g_dico.insert(cle, ar);
        g_motsMax = qMax(g_motsMax, int(cle.count(' ')) + 1 + int(cle.count('-')) + int(cle.count('\'')));
    }
    g_motsMax = qMin(g_motsMax, 40);
    std::stable_sort(modeles.begin(), modeles.end(), [](const Modele &a, const Modele &b) { return a.lettres > b.lettres; });
}

// Le dictionnaire actif suit la langue
void choisirDictionnaire()
{
    if (g_langue == Anglais) { g_dico = g_dicoEn; g_motsMax = g_motsMaxEn; g_modeles = g_modelesEn; }
    else { g_dico = g_dicoAr; g_motsMax = g_motsMaxAr; g_modeles = g_modelesAr; }
}

// Petits mots seuls (entre deux parties traduites)
const QHash<QString, QString> &motsOutilsAnglais();
const QHash<QString, QString> &motsOutils()
{
    if (g_langue == Anglais) return motsOutilsAnglais();
    static const QHash<QString, QString> m = {
        {"le", ""}, {"la", ""}, {"les", ""}, {"l", ""}, {"un", ""}, {"une", ""}, {"de", ""}, {"du", ""},
        {"des", ""}, {"d", ""}, {"et", "و"}, {"ou", "أو"}, {"avec", "مع"}, {"sans", "بدون"}, {"dans", "في"},
        {"en", "في"}, {"sur", "على"}, {"pour", "لـ"}, {"par", "حسب"}, {"à", "إلى"}, {"au", "إلى"},
        {"aux", "إلى"}, {"ne", ""}, {"pas", "لا"}, {"plus", "أكثر"}, {"est", ""}, {"sont", ""},
        {"ce", ""}, {"cette", "هذه"}, {"ces", "هذه"}, {"son", ""}, {"sa", ""}, {"ses", ""}, {"votre", ""},
        {"vos", ""}, {"qui", "الذي"}, {"que", ""}, {"chez", "عند"}, {"entre", "بين"}, {"vers", "نحو"},
        {"depuis", "منذ"}, {"selon", "حسب"}, {"y", ""}, {"se", ""}, {"s", ""}, {"il", ""}, {"elle", ""},
        {"vous", ""}, {"on", ""}, {"tout", "كل"}, {"tous", "كل"}, {"toutes", "كل"}, {"toute", "كل"},
        {"jusqu", "حتى"}, {"jusqu'à", "حتى"}, {"qu", ""}};
    return m;
}

const QHash<QString, QString> &motsOutilsAnglais()
{
    static const QHash<QString, QString> m = {
        {"le", "the"}, {"la", "the"}, {"les", "the"}, {"l", "the"}, {"un", "a"}, {"une", "a"}, {"de", "of"},
        {"du", "of the"}, {"des", "of the"}, {"d", "of"}, {"et", "and"}, {"ou", "or"}, {"avec", "with"},
        {"sans", "without"}, {"dans", "in"}, {"en", "in"}, {"sur", "on"}, {"pour", "for"}, {"par", "by"},
        {"à", "to"}, {"au", "to the"}, {"aux", "to the"}, {"ne", ""}, {"pas", "not"}, {"plus", "more"},
        {"est", "is"}, {"sont", "are"}, {"ce", "this"}, {"cette", "this"}, {"ces", "these"}, {"son", "its"},
        {"sa", "its"}, {"ses", "its"}, {"votre", "your"}, {"vos", "your"}, {"qui", "who"}, {"que", "that"},
        {"chez", "at"}, {"entre", "between"}, {"vers", "to"}, {"depuis", "since"}, {"selon", "by"},
        {"y", ""}, {"se", ""}, {"s", ""}, {"il", "it"}, {"elle", "it"}, {"vous", "you"}, {"on", "we"},
        {"tout", "all"}, {"tous", "all"}, {"toutes", "all"}, {"toute", "all"}, {"jusqu", "until"},
        {"jusqu'à", "until"}, {"qu", ""}};
    return m;
}

struct Mot {
    int debut = 0, fin = 0;
    bool chiffre = false;     // CMD-006, 12, 2025...
    bool majuscule = false;   // nom propre probable
    bool arabe = false;
};

QList<Mot> decouper(const QString &s)
{
    QList<Mot> mots;
    const int n = s.size();
    int i = 0;
    while (i < n) {
        if (!(s.at(i).isLetterOrNumber() || s.at(i).isMark())) { ++i; continue; }
        Mot m;
        m.debut = i;
        while (i < n) {
            const QChar c = s.at(i);
            if (c.isLetterOrNumber() || c.isMark()) { ++i; continue; }
            // apostrophe ou trait d'union à l'intérieur d'un mot : l'atelier, e-mail, Voulez-vous
            if ((c == '\'' || c == QChar(0x2019) || c == '-') && i + 1 < n && i > m.debut
                && (s.at(i + 1).isLetterOrNumber()) && s.at(i - 1).isLetterOrNumber()) {
                ++i;
                continue;
            }
            break;
        }
        m.fin = i;
        for (int k = m.debut; k < m.fin; ++k) {
            if (s.at(k).isDigit()) m.chiffre = true;
            if (estArabe(s.at(k))) m.arabe = true;
        }
        m.majuscule = s.at(m.debut).isUpper();
        mots.append(m);
    }
    return mots;
}

// Un seul mot : élision (l'atelier, d'achat), pluriel (paquets), féminin (confirmée)
QString chercherMot(const QString &mot)
{
    const QString k = normaliser(mot);
    auto it = g_dico.constFind(k);
    if (it != g_dico.constEnd()) return *it;
    static const QRegularExpression elision("^(l|d|qu|n|s|j|c|m|t|jusqu)'(.+)$");
    const auto e = elision.match(k);
    if (e.hasMatch()) {
        const QString r = chercherMot(e.captured(2));
        if (!r.isNull()) return r;
    }
    if (k.size() > 3) {
        for (const QString &fin : {QStringLiteral("s"), QStringLiteral("x"), QStringLiteral("es"), QStringLiteral("e")}) {
            if (k.endsWith(fin)) {
                auto it2 = g_dico.constFind(k.left(k.size() - fin.size()));
                if (it2 != g_dico.constEnd()) return *it2;
            }
        }
    }
    return QString();
}

// Les nombres écrits avec des espaces (1 250.000) restent dans l'ordre de lecture gauche -> droite
QString isolerNombres(const QString &s)
{
    static const QRegularExpression nombre(QStringLiteral("(\\d{1,3}(?:[ \\x{00A0}\\x{202F}]\\d{3})+(?:[.,]\\d+)?)"));
    if (!nombre.match(s).hasMatch()) return s;
    QString r = s;
    r.replace(nombre, QString(QChar(0x202A)) + "\\1" + QChar(0x202C));
    return r;
}

// Anglais : même casse que le texte français (TITRE -> TITLE, Titre -> Title, texte -> text)
// et ponctuation anglaise (pas d'espace avant « ? ! : ; »)
QString casseAnglaise(const QString &source, QString t)
{
    bool lettreSource = false, toutMajSource = true, lettreT = false, toutMajT = true;
    for (QChar c : source) if (c.isLetter()) { lettreSource = true; if (c.isLower()) { toutMajSource = false; break; } }
    for (QChar c : t) if (c.isLetter()) { lettreT = true; if (c.isLower()) { toutMajT = false; break; } }
    // mot en minuscules au milieu d'une phrase : « en préparation » -> « in preparation » (sauf noms propres anglais)
    static const QRegularExpression propre(QStringLiteral("^(I|Monday|Tuesday|Wednesday|Thursday|Friday|Saturday|Sunday|January|February|"
        "March|April|May|June|July|August|September|October|November|December|Tunis|French|English|Arabic|Excel|Word|Arduino|"
        "Google|Oracle|Windows|Gmail|Internet|Bluetooth|WhatsApp)\\b"));
    if (!source.isEmpty() && source.at(0).isLower() && t.size() > 1 && t.at(0).isUpper() && !t.at(1).isUpper() && !propre.match(t).hasMatch())
        t[0] = t.at(0).toLower();
    const bool sigle = source.size() <= 4;   // TVA, HT, N° : on garde la traduction telle quelle
    if (lettreSource && toutMajSource && !sigle) return t.toUpper();
    if (lettreT && toutMajT && !(lettreSource && toutMajSource) && t.size() > 4) {
        t = t.toLower();
        if (!source.isEmpty() && source.at(0).isUpper()) t[0] = t[0].toUpper();
    }
    return t;
}

// « épuisé(s) » -> « out of stock » : la parenthèse fermante du texte d'origine est en trop après la traduction
bool parentheseEnTrop(const QString &source, const QString &traduit)
{
    return source.count('(') > source.count(')') && traduit.count('(') <= traduit.count(')');
}

QString ponctuationAnglaise(QString r)
{
    static const QRegularExpression espace(QStringLiteral("[ \\x{00A0}\\x{202F}]+([?!:;])"));
    return r.replace(espace, QStringLiteral("\\1"));
}

// Texte rempli à partir d'une phrase à trous du dictionnaire ; vide si aucune ne correspond
QString traduireModele(const QString &s)
{
    QString texte = s.trimmed();
    texte.replace(QChar(0x00A0), ' ').replace(QChar(0x202F), ' ');
    if (texte.contains('\n')) return QString();
    const bool ar = g_langue == Arabe;
    for (const Modele &m : std::as_const(g_modeles)) {
        const auto r = m.motif.match(texte);
        if (!r.hasMatch()) continue;
        QString res;
        // phrase courte : un des trous doit être un nombre ou une date (« %1 actifs » n'est pas « Comptes actifs »)
        bool valable = m.lettres >= 14;
        for (int i = 0; i < m.parties.size(); ++i) {
            if (i % 2 == 0) { res += m.parties[i]; continue; }
            QString v = r.captured("t" + m.parties[i]);
            if (!g_nomsPropres.contains(v)) v = g_dico.value(normaliser(v), v);   // « Or » -> « Gold »
            valable = valable || std::any_of(v.cbegin(), v.cend(), [](QChar c) { return c.isDigit(); });
            res += ar ? isolerNombres(v) : v;
        }
        if (valable) return res;
    }
    return QString();
}

// « 14 commande(s) livrée(s) » -> « 14 commandes livrées », « 1 article(s) » -> « 1 article » (et pareil en anglais).
// Le nombre est celui qui précède dans la même partie de phrase ; sans nombre, le texte ne change pas.
QString accorder(const QString &s, bool anglais)
{
    if (!s.contains(QLatin1String("(s)")) && !s.contains(QLatin1String("(x)")) && !s.contains(QLatin1String("(es)"))
        && !s.contains(QLatin1String("(ies)"))) return s;
    static const QRegularExpression marque(QStringLiteral("(?<=\\p{L})\\((s|x|es|ies)\\)"));
    static const QRegularExpression coupe(QStringLiteral("[·•;:?!\\n()]|\\. |, |<br|</p|</td|</li|</div"));
    static const QRegularExpression nombre(QStringLiteral("(?<![\\p{L}\\d\\-#/.,])\\d+(?:[ \\x{00A0}\\x{202F}]\\d{3})*(?:[.,]\\d+)?(?!\\p{L}|\\d|/\\d)"));
    static const QRegularExpression rapport(QStringLiteral("/ ?(\\d+)\\s*$|/ ?(\\d+) "));
    static const QRegularExpression balise(QStringLiteral("<[^>]*>|&[#A-Za-z0-9]+;"));
    QString r;
    int pos = 0;
    double n = -1;
    auto it = marque.globalMatch(s);
    while (it.hasNext()) {
        const auto m = it.next();
        QString avant = s.mid(pos, m.capturedStart() - pos);
        r += avant;
        auto c = coupe.globalMatch(avant);
        int debut = 0;
        while (c.hasNext()) { debut = c.next().capturedEnd(); n = -1; }
        avant = avant.mid(debut).replace(balise, QStringLiteral(" "));
        auto k = nombre.globalMatch(avant);
        while (k.hasNext()) {
            QString v = k.next().captured();
            v.remove(' ').remove(QChar(0x00A0)).remove(QChar(0x202F)).replace(',', '.');
            n = v.toDouble();
        }
        const auto sur = rapport.match(avant);           // « 0 / 12 pièce(s) » : 12
        if (sur.hasMatch()) n = (sur.captured(1).isEmpty() ? sur.captured(2) : sur.captured(1)).toDouble();
        const QString fin = m.captured(1);
        if (n < 0) r += m.captured();
        else if (anglais ? n != 1 : n >= 2) {
            if (fin == QLatin1String("ies") && r.endsWith('y')) r.chop(1);
            r += fin;
        }
        pos = m.capturedEnd();
    }
    return r + s.mid(pos);
}

QString traduireSimple(const QString &s)
{
    if (s.isEmpty() || s.startsWith(kDebutArabe)) return s;
    const bool ar = g_langue == Arabe;
    if (!ar && g_sortiesEn.contains(s)) return s;   // déjà en anglais
    bool lettres = false;
    for (QChar c : s) if (c.isLetter()) { lettres = true; break; }
    if (!lettres) return s;

    // 1) le texte entier
    {
        int d = 0, f = s.size();
        while (d < f && s.at(d).isSpace()) ++d;
        while (f > d && s.at(f - 1).isSpace()) --f;
        const QString cur = s.mid(d, f - d);
        const QString k = normaliser(cur);
        auto it = g_dico.constFind(k);
        if (it != g_dico.constEnd()) {
            // garde la ponctuation de début et de fin du texte d'origine
            int a = 0, b = cur.size();
            while (a < b && ponctuationBord(cur.at(a))) ++a;
            while (b > a && ponctuationBord(cur.at(b - 1))) --b;
            QString fin = cur.mid(b);
            if (fin.startsWith(')') && parentheseEnTrop(cur.mid(a, b - a), *it)) fin.remove(0, 1);
            if (!ar) {   // anglais : pas de marques, majuscule d'origine gardée
                QString t = casseAnglaise(cur.mid(a, b - a), *it);
                if (!t.isEmpty() && a < cur.size() && cur.at(a).isUpper()) t[0] = t[0].toUpper();
                if (t.endsWith('.')) fin.remove(QChar(0x00B0));      // N° -> No.
                const QString r = ponctuationAnglaise(s.left(d) + cur.left(a) + t + fin + s.mid(f));
                g_sortiesEn.insert(r);
                return r;
            }
            fin.replace('?', QChar(0x061F)).replace(',', QChar(0x060C)).remove(QChar(0x00B0));   // N° -> رقم
            return s.left(d) + kDebutArabe + isolerNombres(cur.left(a)) + *it + isolerNombres(fin) + kFinArabe + s.mid(f);
        }
    }

    if (g_nomsPropres.contains(s.trimmed())) return s;   // nom de la base : tel quel

    // phrase à trous (« Dans %1 jours »)
    if (const QString phrase = traduireModele(s); !phrase.isEmpty()) {
        if (ar) return kDebutArabe + phrase + kFinArabe;
        g_sortiesEn.insert(phrase);
        return phrase;
    }

    // 2) morceau par morceau (le plus long morceau connu d'abord)
    const QList<Mot> mots = decouper(s);
    const int n = mots.size();
    QVector<int> finMorceau(n, -1);         // mot de fin du morceau qui commence ici
    QVector<QString> traduction(n);
    QVector<bool> couvert(n, false);
    // les textes entre « » sont des données (noms d'articles, de clients...) : jamais traduits
    QVector<bool> entreGuillemets(n, false);
    {
        int prof = 0, m = 0;
        for (int i = 0; i < s.size() && m < n; ++i) {
            while (m < n && mots[m].debut < i) ++m;
            if (s.at(i) == QChar(0x00AB)) ++prof;
            else if (s.at(i) == QChar(0x00BB) && prof > 0) --prof;
            if (m < n && mots[m].debut == i) entreGuillemets[m] = prof > 0;
        }
    }

    int i = 0;
    while (i < n) {
        if (mots[i].arabe || entreGuillemets[i]) { ++i; continue; }
        bool trouve = false;
        const int jMax = qMin(n - 1, i + g_motsMax - 1);
        for (int j = jMax; j > i; --j) {
            bool coupe = false;
            for (int k = i; k <= j; ++k) if (entreGuillemets[k] || mots[k].arabe) { coupe = true; break; }
            if (coupe) continue;
            const QString morceau = s.mid(mots[i].debut, mots[j].fin - mots[i].debut);
            if (morceau.contains('\n')) continue;
            auto it = g_dico.constFind(normaliser(morceau));
            if (it != g_dico.constEnd()) {
                finMorceau[i] = j;
                traduction[i] = *it;
                for (int k = i; k <= j; ++k) couvert[k] = true;
                i = j + 1;
                trouve = true;
                break;
            }
        }
        if (trouve) continue;
        if (!mots[i].chiffre) {
            const QString r = chercherMot(s.mid(mots[i].debut, mots[i].fin - mots[i].debut));
            if (!r.isNull()) {
                finMorceau[i] = i;
                traduction[i] = r;
                couvert[i] = true;
            }
        }
        ++i;
    }

    // « Zahra Style », « Lina Boutique » : un mot inconnu à majuscule suivi d'un mot à majuscule = nom propre (non traduit)
    for (int k = 0; k + 1 < n; ++k) {
        const Mot &a = mots[k], &b = mots[k + 1];
        if (couvert[k] || !a.majuscule || a.chiffre || a.arabe || entreGuillemets[k] || a.fin - a.debut < 2) continue;
        if (!b.majuscule || b.fin - b.debut < 2 || !s.at(b.debut + 1).isLower() || !s.at(a.debut + 1).isLower()) continue;
        if (s.mid(a.fin, b.debut - a.fin) != QLatin1String(" ") || finMorceau[k + 1] != k + 1) continue;
        if (motsOutils().contains(normaliser(s.mid(a.debut, a.fin - a.debut)))) continue;
        finMorceau[k + 1] = -1;
        couvert[k + 1] = false;
    }

    // 3) assez de texte reconnu ? (les noms propres et les codes ne comptent pas)
    int reconnus = 0, inconnus = 0;
    bool seulTout = false;                  // « Toutes (20) » : seulement ce mot et un nombre
    const auto &outils = motsOutils();
    for (int k = 0; k < n; ++k) {
        if (mots[k].chiffre || mots[k].arabe || entreGuillemets[k]) continue;
        const QString m = normaliser(s.mid(mots[k].debut, mots[k].fin - mots[k].debut));
        if (couvert[k]) { ++reconnus; continue; }
        if (outils.contains(m)) { seulTout = seulTout || m.startsWith(QLatin1String("tou")); continue; }
        if (mots[k].majuscule && k > 0) continue;   // nom propre
        ++inconnus;
    }
    if ((reconnus == 0 && !(seulTout && inconnus == 0 && n <= 2)) || inconnus > reconnus) return s;

    // 4) on reconstruit le texte
    QString r;
    r.reserve(s.size() * 2);
    int pos = 0;
    for (int k = 0; k < n;) {
        const Mot &m = mots[k];
        QString entre = s.mid(pos, m.debut - pos);
        if (ar) {
            entre.replace('?', QChar(0x061F));
            entre.replace(QStringLiteral(", "), QStringLiteral("، "));
        }
        r += entre;
        if (finMorceau[k] >= 0) {
            QString t = traduction[k];
            if (!ar) t = casseAnglaise(s.mid(m.debut, mots[finMorceau[k]].fin - m.debut), t);
            if (!ar && !t.isEmpty() && m.majuscule) t[0] = t[0].toUpper();
            r += t;
            pos = mots[finMorceau[k]].fin;
            if (pos < s.size() && s.at(pos) == ')' && parentheseEnTrop(s.mid(m.debut, pos - m.debut), t)) ++pos;
            k = finMorceau[k] + 1;
            continue;
        }
        const QString mot = s.mid(m.debut, m.fin - m.debut);
        const QString nm = normaliser(mot);
        const QChar suivant = m.fin < s.size() ? s.at(m.fin) : QChar();
        // « S 2 · M 2 · L 2 » : tailles, pas les petits mots « s' » et « l' »
        const bool taille = (mot == QLatin1String("S") || mot == QLatin1String("L"))
                            && suivant != QLatin1Char('\'') && suivant != QChar(0x2019);
        // « 3 paquet(s) » : pluriel gardé en anglais (sauf après un participe : « livrée(s) »), retiré en arabe
        if (nm == QLatin1String("s") && suivant == QLatin1Char(')') && r.endsWith(QLatin1Char('('))) {
            static const QRegularExpression invariable(QStringLiteral("(ed|done|sold|sent|late|new|equipment|active)\\($"),
                                                       QRegularExpression::CaseInsensitiveOption);
            if (ar || invariable.match(r).hasMatch()) { r.chop(1); pos = m.fin + 1; }
            else { r += mot; pos = m.fin; }
            ++k;
            continue;
        }
        if (!m.chiffre && !m.arabe && !entreGuillemets[k] && !taille && outils.contains(nm)) {
            const QString o = outils.value(nm);
            if (o.isEmpty()) {
                // mot outil supprimé : on enlève aussi l'espace qui suit
                pos = m.fin;
                while (pos < s.size() && s.at(pos) == ' ' && (r.isEmpty() || r.endsWith(' '))) ++pos;
                ++k;
                continue;
            }
            if (!ar && m.majuscule && !o.isEmpty()) { QString o2 = o; o2[0] = o2[0].toUpper(); r += o2; }
            else r += o;
        } else {
            r += mot;
        }
        pos = m.fin;
        ++k;
    }
    QString fin = s.mid(pos);
    if (ar) fin.replace('?', QChar(0x061F));
    r += fin;
    if (!ar) {
        r.replace(QStringLiteral("  "), QStringLiteral(" "));
        r = ponctuationAnglaise(r);
        if (g_sortiesEn.size() > 50000) g_sortiesEn.clear();
        g_sortiesEn.insert(r);
        return r;
    }
    // espaces de début / fin d'origine gardés, marques arabes autour du reste
    int d = 0, f = r.size();
    while (d < f && r.at(d).isSpace()) ++d;
    while (f > d && r.at(f - 1).isSpace()) --f;
    return r.left(d) + kDebutArabe + isolerNombres(r.mid(d, f - d).replace(QStringLiteral("  "), QStringLiteral(" ")))
           + kFinArabe + r.mid(f);
}

QString traduireHtml(const QString &s)
{
    static const QRegularExpression balise("<[^>]*>");
    static const QRegularExpression entite("&[#A-Za-z0-9]+;");
    QString r;
    r.reserve(s.size() + s.size() / 4);
    int pos = 0;
    bool ignorer = false;   // contenu de <style>, <script>, <head>
    auto traduireNoeud = [&](const QString &t) {
        if (ignorer || t.trimmed().isEmpty()) { r += t; return; }
        int p = 0;
        auto it = entite.globalMatch(t);
        while (it.hasNext()) {
            const auto m = it.next();
            r += traduireSimple(t.mid(p, m.capturedStart() - p));
            r += m.captured();
            p = m.capturedEnd();
        }
        r += traduireSimple(t.mid(p));
    };
    auto it = balise.globalMatch(s);
    while (it.hasNext()) {
        const auto m = it.next();
        traduireNoeud(s.mid(pos, m.capturedStart() - pos));
        const QString b = m.captured().toLower();
        if (b.startsWith("<style") || b.startsWith("<script") || b.startsWith("<head")) ignorer = true;
        else if (b.startsWith("</style") || b.startsWith("</script") || b.startsWith("</head")) ignorer = false;
        r += m.captured();
        pos = m.capturedEnd();
    }
    traduireNoeud(s.mid(pos));
    return r;
}

bool ressembleHtml(const QString &s)
{
    static const QRegularExpression entite("&[#A-Za-z0-9]+;");
    if (s.contains('&') && entite.match(s).hasMatch()) return true;   // ex. « &nbsp;·&nbsp;Aucune évaluation »
    return s.contains('<') && s.contains('>') && Qt::mightBeRichText(s);
}

//  Traduction des widgets
struct Memo {
    QString francais;   // dernier texte français donné par le code
    QString affiche;    // texte arabe affiché
};

// clé : objet + propriété (texte, titre, infobulle, texte d'attente, suffixe...)
QHash<QObject *, QHash<int, Memo>> g_memo;
QSet<QObject *> g_suivis;
QSet<const QObject *> g_ignores;
QSet<QLabel *> g_labelsGauche;           // arabe : libellés posés à la main, gardés à côté de leur icône
QHash<QAbstractItemView *, QPointer<QAbstractItemDelegate>> g_delegues;   // délégués d'origine

enum Propriete { PTexte, PTitre, PInfobulle, PAttente, PPrefixe, PSuffixe, PSpecial, PFenetre, PAxe,
                 PNom, POnglet = 1000, PEnteteH = 3000, PEnteteV = 6000, PCategorie = 9000 };

void suivre(QObject *o)
{
    if (g_suivis.contains(o)) return;
    g_suivis.insert(o);
    QObject::connect(o, &QObject::destroyed, [o] {
        g_suivis.remove(o);
        g_memo.remove(o);
        g_ignores.remove(o);
        g_labelsGauche.remove(static_cast<QLabel *>(o));
        g_delegues.remove(static_cast<QAbstractItemView *>(o));
    });
}

// Traduit une propriété « texte » : lire(), puis écrire(traduction) si besoin
template <typename Lire, typename Ecrire>
void traduirePropriete(QObject *o, int cle, Lire lire, Ecrire ecrire)
{
    const QString actuel = lire();
    if (actuel.isEmpty()) return;
    const QString t = Langue::tr(actuel);
    if (t == actuel) return;
    suivre(o);
    g_memo[o][cle] = Memo{actuel, t};
    ecrire(t);
}

bool estIgnore(const QWidget *w)
{
    for (int i = 0; w && i < 3; ++i, w = w->parentWidget())
        if (g_ignores.contains(w)) return true;
    return false;
}

class DelegueTraduction : public QStyledItemDelegate
{
public:
    explicit DelegueTraduction(QObject *parent) : QStyledItemDelegate(parent) { setObjectName("traduction"); }
protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        if (ModeSombre::actif()) {                   // mêmes couleurs que le délégué du mode sombre, qu'il remplace
            if (index.data(Qt::ForegroundRole).isValid()) {
                const QColor t = ModeSombre::texte(option->palette.color(QPalette::Text));
                option->palette.setColor(QPalette::Text, t);
                option->palette.setColor(QPalette::HighlightedText, t);
            }
            if (option->backgroundBrush.style() != Qt::NoBrush)
                option->backgroundBrush.setColor(ModeSombre::fond(option->backgroundBrush.color()));
        }
        if (g_langue != Francais && !option->text.isEmpty()) option->text = Langue::tr(option->text);
    }
};

void installerDelegue(QAbstractItemView *v)
{
    if (!v || qobject_cast<QHeaderView *>(v) || g_delegues.contains(v)) return;
    QAbstractItemDelegate *d = v->itemDelegate();
    if (d && dynamic_cast<DelegueTraduction *>(d)) return;
    // seulement les délégués standard de Qt (les délégués du projet dessinent avec Langue::drawText)
    const QByteArray nom = d ? QByteArray(d->metaObject()->className()) : QByteArray();
    if (d && nom != "QStyledItemDelegate" && nom != "QItemDelegate" && nom != "QComboBoxDelegate"
        && nom != "QComboMenuDelegate")
        return;
    suivre(v);
    g_delegues.insert(v, d);
    v->setItemDelegate(new DelegueTraduction(v));
    v->viewport()->update();
}

void traduireEntetes(QHeaderView *h)
{
    QAbstractItemModel *m = h ? h->model() : nullptr;
    if (!m) return;
    const int n = h->orientation() == Qt::Horizontal ? m->columnCount() : m->rowCount();
    const int base = h->orientation() == Qt::Horizontal ? PEnteteH : PEnteteV;
    for (int s = 0; s < n && s < 2900; ++s) {
        traduirePropriete(m, base + s, [&] { return m->headerData(s, h->orientation(), Qt::DisplayRole).toString(); },
                          [&](const QString &t) { m->setHeaderData(s, h->orientation(), t, Qt::DisplayRole); });
    }
}

void traduireGraphique(QChartView *vue)
{
    QChart *c = vue ? vue->chart() : nullptr;
    if (!c) return;
    traduirePropriete(c, PTitre, [c] { return c->title(); }, [c](const QString &t) { c->setTitle(t); });
    const auto axes = c->axes();
    for (QAbstractAxis *a : axes) {
        traduirePropriete(a, PAxe, [a] { return a->titleText(); }, [a](const QString &t) { a->setTitleText(t); });
        if (auto *cat = qobject_cast<QBarCategoryAxis *>(a)) {
            const QStringList liste = cat->categories();
            for (int i = 0; i < liste.size(); ++i) {
                const QString t = Langue::tr(liste[i]);
                if (t != liste[i] && !cat->categories().contains(t)) {
                    suivre(cat);
                    g_memo[cat][PCategorie + i] = Memo{liste[i], t};
                    cat->replace(liste[i], t);
                }
            }
        }
    }
    const auto series = c->series();
    for (QAbstractSeries *s : series) {
        traduirePropriete(s, PNom, [s] { return s->name(); }, [s](const QString &t) { s->setName(t); });
        if (auto *pie = qobject_cast<QPieSeries *>(s)) {
            for (QPieSlice *tr : pie->slices())
                traduirePropriete(tr, PTexte, [tr] { return tr->label(); }, [tr](const QString &t) { tr->setLabel(t); });
        }
        if (auto *barres = qobject_cast<QAbstractBarSeries *>(s)) {
            for (QBarSet *b : barres->barSets())
                traduirePropriete(b, PTexte, [b] { return b->label(); }, [b](const QString &t) { b->setLabel(t); });
        }
    }
}

// Dessine une liste déroulante avec le texte choisi traduit (la valeur reste en français pour le code) :
// même dessin que QComboBox::paintEvent, seul le texte affiché change
void dessinerCombo(QComboBox *cb)
{
    QStylePainter painter(cb);
    painter.setPen(cb->palette().color(QPalette::Text));
    QStyleOptionComboBox opt;
    opt.initFrom(cb);
    opt.editable = false;
    opt.frame = cb->hasFrame();
    if (cb->hasFocus()) opt.state |= QStyle::State_Selected;
    opt.subControls = QStyle::SC_All;
    opt.activeSubControls = cb->underMouse() ? QStyle::SC_ComboBoxArrow : QStyle::SC_None;
    opt.currentText = cb->currentText();
    if (cb->currentIndex() >= 0) opt.currentIcon = cb->itemIcon(cb->currentIndex());
    opt.iconSize = cb->iconSize();
    if (cb->view() && cb->view()->isVisible()) opt.state |= QStyle::State_On;
    painter.drawComplexControl(QStyle::CC_ComboBox, opt);
    if (cb->currentIndex() < 0 && !cb->placeholderText().isEmpty()) {
        opt.palette.setBrush(QPalette::ButtonText, opt.palette.placeholderText());
        opt.currentText = cb->placeholderText();
    }
    opt.currentText = Langue::tr(opt.currentText);
    painter.drawControl(QStyle::CE_ComboBoxLabel, opt);
}

// Traduit un widget (lui seul, pas ses enfants)
void traduireWidget(QWidget *w)
{
    if (!w || estIgnore(w)) return;
    if (w->isWindow())
        traduirePropriete(w, PFenetre, [w] { return w->windowTitle(); }, [w](const QString &t) { w->setWindowTitle(t); });

    if (auto *l = qobject_cast<QLabel *>(w)) {
        traduirePropriete(l, PTexte, [l] { return l->text(); }, [l](const QString &t) { l->setText(t); });
        // page sans mise en page (positions fixes) : elle n'est pas retournée en arabe, donc son texte non plus
        const QWidget *p = l->parentWidget();
        if (kDroiteAGauche && g_langue == Arabe && p && !p->layout() && !l->isWindow() && !g_labelsGauche.contains(l)
            && !l->property("sensArabe").toBool()
            && !(l->alignment() & (Qt::AlignHCenter | Qt::AlignRight | Qt::AlignJustify | Qt::AlignAbsolute))) {
            suivre(l);
            g_labelsGauche.insert(l);
            l->setAlignment(l->alignment() | Qt::AlignLeft | Qt::AlignAbsolute);
        }
    } else if (auto *b = qobject_cast<QAbstractButton *>(w)) {
        traduirePropriete(b, PTexte, [b] { return b->text(); }, [b](const QString &t) { b->setText(t); });
    } else if (auto *g = qobject_cast<QGroupBox *>(w)) {
        traduirePropriete(g, PTitre, [g] { return g->title(); }, [g](const QString &t) { g->setTitle(t); });
    } else if (auto *e = qobject_cast<QLineEdit *>(w)) {
        traduirePropriete(e, PAttente, [e] { return e->placeholderText(); },
                          [e](const QString &t) { e->setPlaceholderText(t); });
    } else if (auto *te = qobject_cast<QTextEdit *>(w)) {
        traduirePropriete(te, PAttente, [te] { return te->placeholderText(); },
                          [te](const QString &t) { te->setPlaceholderText(t); });
    } else if (auto *pe = qobject_cast<QPlainTextEdit *>(w)) {
        traduirePropriete(pe, PAttente, [pe] { return pe->placeholderText(); },
                          [pe](const QString &t) { pe->setPlaceholderText(t); });
    } else if (auto *tb = qobject_cast<QTabBar *>(w)) {
        for (int i = 0; i < tb->count() && i < 900; ++i) {
            traduirePropriete(tb, POnglet + i, [tb, i] { return tb->tabText(i); },
                              [tb, i](const QString &t) { tb->setTabText(i, t); });
            traduirePropriete(tb, POnglet + 1000 + i, [tb, i] { return tb->tabToolTip(i); },
                              [tb, i](const QString &t) { tb->setTabToolTip(i, t); });
        }
    } else if (auto *sb = qobject_cast<QSpinBox *>(w)) {
        traduirePropriete(sb, PPrefixe, [sb] { return sb->prefix(); }, [sb](const QString &t) { sb->setPrefix(t); });
        const Memo ancien = g_memo.value(sb).value(PSuffixe);
        const QString base = !ancien.affiche.isEmpty() && ancien.affiche == sb->suffix() ? ancien.francais : sb->suffix();
        if (g_langue != Arabe && base.contains(QLatin1String("(s)"))) {   // « 5 paquet(s) » : accordé avec la valeur
            const QString valeur = QString::number(sb->value());
            const QString t = accorder(valeur + Langue::tr(base), g_langue == Anglais).mid(valeur.size());
            if (t != sb->suffix()) {
                suivre(sb);
                g_memo[sb][PSuffixe] = Memo{base, t};
                sb->setSuffix(t);
            }
        } else {
            traduirePropriete(sb, PSuffixe, [sb] { return sb->suffix(); }, [sb](const QString &t) { sb->setSuffix(t); });
        }
    } else if (auto *ds = qobject_cast<QDoubleSpinBox *>(w)) {
        traduirePropriete(ds, PPrefixe, [ds] { return ds->prefix(); }, [ds](const QString &t) { ds->setPrefix(t); });
        traduirePropriete(ds, PSuffixe, [ds] { return ds->suffix(); }, [ds](const QString &t) { ds->setSuffix(t); });
    }
    if (auto *as = qobject_cast<QAbstractSpinBox *>(w))
        traduirePropriete(as, PSpecial, [as] { return as->specialValueText(); },
                          [as](const QString &t) { as->setSpecialValueText(t); });
    if (g_langue == Francais) return;                // en français : seulement les accords (accorder)
    if (auto *v = qobject_cast<QAbstractItemView *>(w)) installerDelegue(v);
    if (auto *h = qobject_cast<QHeaderView *>(w)) traduireEntetes(h);
    if (auto *cv = qobject_cast<QChartView *>(w)) traduireGraphique(cv);
}

void traduireMenu(QMenu *menu)
{
    for (QAction *a : menu->actions()) {
        traduirePropriete(a, PTexte, [a] { return a->text(); }, [a](const QString &t) { a->setText(t); });
        traduirePropriete(a, PInfobulle, [a] { return a->toolTip(); }, [a](const QString &t) { a->setToolTip(t); });
    }
}

// Remet le français partout (texte encore affiché = notre traduction)
void restaurerTout()
{
    const auto gauche = g_labelsGauche;
    g_labelsGauche.clear();
    for (QLabel *l : gauche) l->setAlignment(l->alignment() & ~Qt::Alignment(Qt::AlignAbsolute));
    const auto objets = g_memo.keys();
    for (QObject *o : objets) {
        const QHash<int, Memo> props = g_memo.value(o);
        for (auto it = props.begin(); it != props.end(); ++it) {
            const int cle = it.key();
            const Memo &m = it.value();
            auto remettre = [&](const QString &actuel, const std::function<void(const QString &)> &ecrire) {
                if (actuel == m.affiche) ecrire(m.francais);
            };
            QWidget *w = qobject_cast<QWidget *>(o);
            if (cle == PFenetre && w) { remettre(w->windowTitle(), [w](const QString &t) { w->setWindowTitle(t); }); continue; }
            if (cle == PInfobulle) {
                if (w) remettre(w->toolTip(), [w](const QString &t) { w->setToolTip(t); });
                else if (auto *a = qobject_cast<QAction *>(o)) remettre(a->toolTip(), [a](const QString &t) { a->setToolTip(t); });
                continue;
            }
            if (auto *l = qobject_cast<QLabel *>(o)) { remettre(l->text(), [l](const QString &t) { l->setText(t); }); continue; }
            if (auto *b = qobject_cast<QAbstractButton *>(o)) { remettre(b->text(), [b](const QString &t) { b->setText(t); }); continue; }
            if (auto *g = qobject_cast<QGroupBox *>(o)) { remettre(g->title(), [g](const QString &t) { g->setTitle(t); }); continue; }
            if (auto *e = qobject_cast<QLineEdit *>(o)) { remettre(e->placeholderText(), [e](const QString &t) { e->setPlaceholderText(t); }); continue; }
            if (auto *te = qobject_cast<QTextEdit *>(o)) { remettre(te->placeholderText(), [te](const QString &t) { te->setPlaceholderText(t); }); continue; }
            if (auto *pe = qobject_cast<QPlainTextEdit *>(o)) { remettre(pe->placeholderText(), [pe](const QString &t) { pe->setPlaceholderText(t); }); continue; }
            if (auto *tb = qobject_cast<QTabBar *>(o)) {
                if (cle >= POnglet + 1000 && cle < POnglet + 2000) {
                    const int i = cle - POnglet - 1000;
                    if (i < tb->count()) remettre(tb->tabToolTip(i), [tb, i](const QString &t) { tb->setTabToolTip(i, t); });
                } else if (cle >= POnglet && cle < POnglet + 1000) {
                    const int i = cle - POnglet;
                    if (i < tb->count()) remettre(tb->tabText(i), [tb, i](const QString &t) { tb->setTabText(i, t); });
                }
                continue;
            }
            if (cle == PSpecial) {
                if (auto *as = qobject_cast<QAbstractSpinBox *>(o)) remettre(as->specialValueText(), [as](const QString &t) { as->setSpecialValueText(t); });
                continue;
            }
            if (auto *sb = qobject_cast<QSpinBox *>(o)) {
                if (cle == PPrefixe) remettre(sb->prefix(), [sb](const QString &t) { sb->setPrefix(t); });
                if (cle == PSuffixe) remettre(sb->suffix(), [sb](const QString &t) { sb->setSuffix(t); });
                continue;
            }
            if (auto *ds = qobject_cast<QDoubleSpinBox *>(o)) {
                if (cle == PPrefixe) remettre(ds->prefix(), [ds](const QString &t) { ds->setPrefix(t); });
                if (cle == PSuffixe) remettre(ds->suffix(), [ds](const QString &t) { ds->setSuffix(t); });
                continue;
            }
            if (auto *m2 = qobject_cast<QAbstractItemModel *>(o)) {
                const Qt::Orientation ori = cle >= PEnteteV ? Qt::Vertical : Qt::Horizontal;
                const int s = cle - (cle >= PEnteteV ? PEnteteV : PEnteteH);
                remettre(m2->headerData(s, ori).toString(), [m2, s, ori](const QString &t) { m2->setHeaderData(s, ori, t); });
                continue;
            }
            if (auto *a = qobject_cast<QAction *>(o)) { remettre(a->text(), [a](const QString &t) { a->setText(t); }); continue; }
            if (auto *c = qobject_cast<QChart *>(o)) { remettre(c->title(), [c](const QString &t) { c->setTitle(t); }); continue; }
            if (auto *cat = qobject_cast<QBarCategoryAxis *>(o); cat && cle >= PCategorie) {
                if (cat->categories().contains(m.affiche)) cat->replace(m.affiche, m.francais);
                continue;
            }
            if (auto *ax = qobject_cast<QAbstractAxis *>(o)) { remettre(ax->titleText(), [ax](const QString &t) { ax->setTitleText(t); }); continue; }
            if (auto *ps = qobject_cast<QPieSlice *>(o)) { remettre(ps->label(), [ps](const QString &t) { ps->setLabel(t); }); continue; }
            if (auto *bs = qobject_cast<QBarSet *>(o)) { remettre(bs->label(), [bs](const QString &t) { bs->setLabel(t); }); continue; }
            if (auto *se = qobject_cast<QAbstractSeries *>(o)) { remettre(se->name(), [se](const QString &t) { se->setName(t); }); continue; }
        }
    }
    g_memo.clear();
    // délégués d'origine des tableaux et des listes
    for (auto it = g_delegues.begin(); it != g_delegues.end(); ++it) {
        QAbstractItemView *v = it.key();
        QAbstractItemDelegate *actuel = v->itemDelegate();
        if (it.value()) v->setItemDelegate(it.value());
        if (actuel && dynamic_cast<DelegueTraduction *>(actuel)) actuel->deleteLater();
    }
    g_delegues.clear();
}

//  Filtre d'événements de toute l'application
class Traducteur : public QObject
{
protected:
    bool eventFilter(QObject *o, QEvent *ev) override
    {
        const bool fr = g_langue == Francais;        // en français : seulement les accords « commande(s) »
        switch (ev->type()) {
        case QEvent::Show:
        case QEvent::Paint:
        case QEvent::WindowTitleChange: {
            if (!o->isWidgetType()) break;
            auto *w = static_cast<QWidget *>(o);
            if (estIgnore(w)) break;
            if (ev->type() == QEvent::Show) {
                if (auto *menu = qobject_cast<QMenu *>(w)) traduireMenu(menu);
            }
            // zone d'affichage d'un tableau, d'un en-tête ou d'un graphique
            if (QWidget *p = fr ? nullptr : w->parentWidget()) {
                if (auto *h = qobject_cast<QHeaderView *>(p)) { if (h->viewport() == w) traduireEntetes(h); }
                else if (auto *cv = qobject_cast<QChartView *>(p)) { if (cv->viewport() == w) traduireGraphique(cv); }
            }
            traduireWidget(w);
            if (ev->type() == QEvent::Paint) {
                auto *cb = qobject_cast<QComboBox *>(w);
                if (cb && !cb->isEditable() && (!fr || cb->currentText().contains(QLatin1String("(s)")))) {
                    dessinerCombo(cb);
                    return true;
                }
            }
            break;
        }
        case QEvent::ToolTip:
            if (o->isWidgetType()) {
                auto *w = static_cast<QWidget *>(o);
                if (!estIgnore(w))
                    traduirePropriete(w, PInfobulle, [w] { return w->toolTip(); }, [w](const QString &t) { w->setToolTip(t); });
            }
            break;
        default:
            break;
        }
        return false;
    }
};

Traducteur *g_traducteur = nullptr;

void appliquerSens()
{
    if (!kDroiteAGauche) return;
    QApplication::setLayoutDirection(g_langue == Arabe ? Qt::RightToLeft : Qt::LeftToRight);
}

}   // namespace

//  API
void initialiser(QApplication &app)
{
    if (g_initialise) return;
    g_initialise = true;
    chargerDictionnaire(":/langue/fr_ar.tsv", g_dicoAr, g_motsMaxAr, g_modelesAr);
    chargerDictionnaire(":/langue/fr_en.tsv", g_dicoEn, g_motsMaxEn, g_modelesEn);
    g_traducteur = new Traducteur;
    g_traducteur->setParent(&app);
    app.installEventFilter(g_traducteur);
    QSettings reglages("DarElSan3aa", "DarElSan3aa");
    const QString l = reglages.value("langue", "fr").toString();
    g_langue = l == "ar" ? Arabe : l == "en" ? Anglais : Francais;
    choisirDictionnaire();
    appliquerSens();
}

Code courante() { return g_langue; }
bool arabe() { return g_langue == Arabe; }
bool anglais() { return g_langue == Anglais; }

void changer(Code langue)
{
    if (langue == g_langue) return;
    // on revient d'abord au français (textes d'origine), puis on traduit dans la nouvelle langue
    // (le filtre est coupé pendant ce temps : sinon le titre de la fenêtre est aussitôt retraduit)
    const Code avant = g_langue;
    g_langue = Francais;
    Q_UNUSED(avant)
    restaurerTout();                                 // (en français aussi : les accords)
    g_langue = langue;
    QSettings reglages("DarElSan3aa", "DarElSan3aa");
    reglages.setValue("langue", langue == Arabe ? "ar" : langue == Anglais ? "en" : "fr");
    g_cache.clear();
    g_sortiesEn.clear();
    choisirDictionnaire();
    appliquerSens();
    traduireVisibles();
    const auto fenetres = QApplication::topLevelWidgets();
    for (QWidget *w : fenetres) w->update();
}

void traduireVisibles()
{
    if (g_langue == Francais) return;
    const auto widgets = QApplication::allWidgets();
    for (QWidget *w : widgets)
        if (w->isVisible()) traduireWidget(w);
}

QString tr(const QString &texte)
{
    if (g_langue == Francais) return accorder(texte, false);
    if (texte.isEmpty() || g_dico.isEmpty()) return texte;
    auto it = g_cache.constFind(texte);
    if (it != g_cache.constEnd()) return *it;
    QString r = ressembleHtml(texte) ? traduireHtml(texte) : traduireSimple(texte);
    if (g_cache.size() > 50000) g_cache.clear();
    if (g_langue == Anglais) {
        const QString accorde = accorder(r, true);
        if (accorde != r) { r = accorde; g_sortiesEn.insert(r); g_cache.insert(r, r); }
    }
    g_cache.insert(texte, r);
    return r;
}

QString html(const QString &texte)
{
    if (g_langue == Francais) return accorder(texte, false);
    if (texte.isEmpty()) return texte;
    return g_langue == Anglais ? accorder(traduireHtml(texte), true) : traduireHtml(texte);
}

QString texteOriginal(const QWidget *w)
{
    if (!w) return QString();
    QString actuel;
    if (auto *l = qobject_cast<const QLabel *>(w)) actuel = l->text();
    else if (auto *b = qobject_cast<const QAbstractButton *>(w)) actuel = b->text();
    else return QString();
    const auto it = g_memo.constFind(const_cast<QWidget *>(w));
    if (it != g_memo.constEnd()) {
        const auto m = it->constFind(PTexte);
        if (m != it->constEnd() && m->affiche == actuel) return m->francais;
    }
    return actuel;
}

void nomPropre(const QString &nom)
{
    const QString n = nom.trimmed();
    if (n.isEmpty() || g_nomsPropres.contains(n)) return;
    g_nomsPropres.insert(n);
    g_cache.remove(nom);
}

void ignorer(QWidget *w)
{
    if (!w) return;
    suivre(w);
    g_ignores.insert(w);
}

}   // namespace Langue
