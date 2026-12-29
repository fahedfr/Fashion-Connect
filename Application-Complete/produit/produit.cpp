#include "produit.h"
#ifdef AVEC_EMPLOYE
#include "employe.h"   // PointageRfid : port du lecteur RFID, à laisser de côté
#else
namespace PointageRfid { inline bool portReserve(const QString &) { return false; } }   // pas de lecteur RFID
#endif
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTimer>
#include <QFile>
#include <QDir>

#include "langue/langue.h"
#include <QSqlRecord>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSettings>
#include <QSqlQuery>
#include <QColor>
#include <QRegularExpression>
#include <QSet>
#include <QtMath>
#include <QVariant>

#include <algorithm>
#ifdef AVEC_COMMANDE
#include "commande.h"
#endif
#include <QHash>
#include <QLocale>

const QStringList Produit::TAILLES = {"XS", "S", "M", "L", "XL", "XXL"};

const QList<QPair<QString, QString>> Produit::COULEURS = {
    {"Noir", "#222222"},   {"Blanc", "#FFFFFF"},       {"Gris", "#7C8087"},
    {"Beige", "#D9C3A0"},  {"Marron", "#8B5A3C"},      {"Rouge", "#C0392B"},
    {"Rose", "#F2A7B8"},   {"Orange", "#F58A2E"},      {"Jaune", "#F2C94C"},
    {"Vert", "#2E9E5B"},   {"Turquoise", "#1BB5B0"},   {"Bleu", "#3B7DD8"},
    {"Bleu marine", "#1F3A68"}, {"Violet", "#8E5BB5"}, {"Bordeaux", "#6E1F2B"}, {"Crème", "#F3EBDD"}};

QString Produit::codeCouleur(const QString &nom)
{
    for (const auto &c : COULEURS)
        if (c.first.compare(nom.trimmed(), Qt::CaseInsensitive) == 0)
            return c.second;
    return "#DCD2C1";
}

namespace {


// Prépare la requête, lie les valeurs dans l'ordre des "?" puis l'exécute (requête préparée)
bool executer(QSqlQuery &q, const QString &sql, const QVariantList &valeurs = {})
{
    if (!q.prepare(sql))
        return false;
    for (const QVariant &v : valeurs)
        q.addBindValue(v);
    return q.exec();
}

// Texte vide -> NULL dans Oracle (au lieu d'une chaîne vide)
QVariant texteOuNull(const QString &t)
{
    return t.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(t);
}

// Identifiant 0 -> NULL (ex : produit sans fournisseur)
QVariant idOuNull(int id)
{
    return id <= 0 ? QVariant(QMetaType(QMetaType::Int)) : QVariant(id);
}

void remplirErreur(QString *erreur, const QSqlQuery &q)
{
    if (erreur)
        *erreur = q.lastError().text();
}

// La base contient-elle déjà TYPE_TISSU et SAISON (script sql/darsan3a_base.sql) ?
// Sinon l'application marche quand même : la saison est recalculée par l'IA et le tissu n'est pas gardé.
bool colonnesIa()
{
    static int etat = -1;   // -1 = pas encore vérifié
    if (etat < 0) {
        const QSqlRecord colonnes = QSqlDatabase::database().record("PRODUIT");   // sans requête qui échoue
        etat = colonnes.contains("TYPE_TISSU") && colonnes.contains("SAISON") ? 1 : 0;
        if (!etat)
            qWarning("PRODUIT sans TYPE_TISSU / SAISON : executez sql/darsan3a_base.sql");
    }
    return etat == 1;
}

// La base contient-elle COULEURS_DISPO (autres couleurs de l'article, même script SQL) ?
// Sinon l'article n'a qu'une couleur : celle de la photo.
bool colonneCouleurs()
{
    // gardée en mémoire seulement quand elle existe : si le script SQL est exécuté pendant que
    // l'application est ouverte, la colonne est trouvée à la vérification suivante (sans redémarrer)
    static bool existe = false;
    if (!existe) {
        existe = QSqlDatabase::database().record("PRODUIT").contains("COULEURS_DISPO");   // sans requête qui échoue
        if (!existe)
            qWarning("PRODUIT sans COULEURS_DISPO : executez sql/darsan3a_base.sql");
    }
    return existe;
}

// La base contient-elle STOCK_COULEURS (stock, prix et composition de chaque couleur) ?
// Sinon toutes les couleurs partagent le même stock (QUANTITE), le même prix et la même composition.
bool colonneStocks()
{
    static bool existe = false;   // même principe que colonneCouleurs()
    if (!existe) {
        existe = QSqlDatabase::database().record("PRODUIT").contains("STOCK_COULEURS");
        if (!existe)
            qWarning("PRODUIT sans STOCK_COULEURS : executez sql/maj_sans_perte.sql");
    }
    return existe;
}

// La base contient-elle GENRE (Femme / Homme / Mixte / Enfant, script sql/maj_genre_produit.sql) ?
// Sinon le genre est déduit de la catégorie à chaque lecture (filtre « Genre » et essayage).
bool colonneGenre()
{
    static bool existe = false;   // même principe que colonneCouleurs()
    static bool essaye = false;
    if (!existe) {
        QSqlDatabase db = QSqlDatabase::database();
        existe = db.record("PRODUIT").contains("GENRE");
        // Sans la colonne, le genre choisi (Homme / Femme) n'était pas enregistré : l'article repassait
        // en « Mixte » et le filtre Genre ne servait à rien. On l'ajoute une fois (comme sql/maj_genre_produit.sql).
        if (!existe && !essaye && db.isOpen()) {
            essaye = true;
            QSqlQuery q(db);
            if (q.exec("ALTER TABLE PRODUIT ADD (GENRE VARCHAR2(10))"))
                existe = true;
            else
                qWarning("PRODUIT sans GENRE : executez sql/maj_genre_produit.sql");
        }
    }
    return existe;
}

// Colonnes de PRODUIT, dans l'ordre lu par Produit::lireLigne()
QString colonnes()
{
    return QString("ID_PRODUIT, NOM, CATEGORIE, MATIERE, COULEUR, PRIX, QUANTITE, IMAGE, "
                   "ID_FOURNISSEUR, DESCRIPTION, TAILLE")
           + (colonnesIa() ? ", TYPE_TISSU, SAISON" : "")
           + (colonneCouleurs() ? ", COULEURS_DISPO" : "")
           + (colonneStocks() ? ", STOCK_COULEURS" : "")
           + (colonneGenre() ? ", GENRE" : "");
}

// Composition -> "XS:5,S:5,M:5" (virgules : le ";" sépare les couleurs dans STOCK_COULEURS)
QString compositionCourte(const QMap<QString, int> &compo)
{
    QStringList parties;
    for (const QString &t : Produit::TAILLES)
        if (compo.value(t, 0) > 0)
            parties << t + ":" + QString::number(compo.value(t));
    return parties.join(",");
}

int piecesDe(const QMap<QString, int> &compo)
{
    int total = 0;
    for (int n : compo)
        total += n;
    return total;
}

} // namespace

Produit::Produit(int id, const QString &nom, const QString &categorie, const QString &matiere,
                 const QString &couleur, const QString &couleurCode, double prixPiece, int stockPaquets,
                 const QString &image, int idFournisseur, const QString &description,
                 const QMap<QString, int> &composition, const QString &typeTissu,
                 const QString &saison)
    : m_id(id), m_nom(nom), m_categorie(categorie), m_matiere(matiere), m_couleur(couleur),
    m_couleurCode(couleurCode), m_image(image), m_description(description), m_saison(saison),
    m_typeTissu(typeTissu), m_prixPiece(prixPiece), m_stockPaquets(stockPaquets),
    m_idFournisseur(idFournisseur), m_composition(composition)
{
    if (m_saison.isEmpty()) {   // pas de saison choisie : l'IA la propose
        m_saison = predireSaison(m_matiere, m_typeTissu, m_categorie, m_couleurCode).saison;
        m_saisonCalculee = true;
    }
}

int Produit::totalPieces() const
{
    int total = 0;
    for (int n : m_composition)
        total += n;
    return total;
}

// COULEUR (VARCHAR2(30)) contient le nom, suivi du code hexadécimal s'il existe : "Bordeaux #B4432F"
QString Produit::couleurPourBase() const
{
    if (m_couleurCode.isEmpty())
        return m_couleur.trimmed();
    return m_couleur.trimmed() + " " + m_couleurCode;
}

void Produit::lireCouleurDeBase(const QString &texte)
{
    const int i = texte.lastIndexOf(" #");
    if (i >= 0) {
        m_couleur = texte.left(i).trimmed();
        m_couleurCode = texte.mid(i + 1).trimmed();
    } else {   // donnée sans code (ex : "Blanc")
        m_couleur = texte.trimmed();
        m_couleurCode.clear();
    }
}

// COULEURS_DISPO (VARCHAR2(250)) : autres couleurs séparées par ";" -> "Gris #8C918A;Jaune #C2861E"
QString Produit::autresCouleursPourBase() const
{
    QStringList parties;
    for (const Couleur &c : m_autresCouleurs) {
        QString nom = c.first.trimmed();
        nom.remove(';');
        parties << (c.second.isEmpty() ? nom : nom + " " + c.second.toUpper());
    }
    return parties.join(";");
}

void Produit::lireAutresCouleurs(const QString &texte)
{
    m_autresCouleurs.clear();
    for (const QString &partie : texte.split(';', Qt::SkipEmptyParts)) {
        const QString t = partie.trimmed();
        const int i = t.lastIndexOf(" #");
        if (i >= 0)
            m_autresCouleurs.append({t.left(i).trimmed(), t.mid(i + 1).trimmed()});
        else
            m_autresCouleurs.append({t, codeCouleur(t)});
    }
}

QList<Produit::Couleur> Produit::couleursDisponibles() const
{
    QList<Couleur> liste = {{m_couleur, codeAffiche()}};
    for (const Couleur &c : m_autresCouleurs)
        if (c.second.compare(liste.first().second, Qt::CaseInsensitive) != 0)
            liste.append(c);
    return liste;
}

bool Produit::baseAvecCouleurs()
{
    return colonneCouleurs();
}

// =============================================================================
//  STOCK PAR COULEUR (colonne STOCK_COULEURS)
//  "#16363A=3|6.000|XS:5,S:5,M:5;#8C918A=2|6.500|XS:4,S:4,M:4" : code=paquets|prix d'une pièce|composition
//  La couleur de la photo est toujours la première.
// =============================================================================

bool Produit::baseAvecStockCouleurs()
{
    return colonneStocks();
}

int Produit::StockCouleur::totalPieces() const
{
    return piecesDe(composition);
}

QString Produit::stocksPourBase() const
{
    QStringList parties;
    for (const StockCouleur &s : m_stocks)
        parties << QString("%1=%2|%3|%4").arg(s.code.toUpper()).arg(s.paquets)
                       .arg(QString::number(s.prixPiece, 'f', 3), compositionCourte(s.composition));
    return parties.join(";");
}

void Produit::lireStocks(const QString &texte)
{
    m_stocks.clear();
    for (const QString &partie : texte.split(';', Qt::SkipEmptyParts)) {
        const QString code = partie.section('=', 0, 0).trimmed().toUpper();
        const QStringList champs = partie.section('=', 1).split('|');
        if (!QColor(code).isValid() || champs.size() < 3)
            continue;
        StockCouleur s;
        s.code = code;
        s.paquets = qMax(0, champs[0].trimmed().toInt());
        s.prixPiece = champs[1].trimmed().toDouble();
        s.composition = lireComposition(QString(champs[2]).replace(',', ';'));
        m_stocks.append(s);
    }
    if (m_stocks.isEmpty())
        return;

    // La couleur de la photo en premier (ajoutée, sans paquets, si elle n'y est pas)
    const QString codePhoto = codeAffiche().toUpper();
    int iPhoto = -1;
    for (int i = 0; i < m_stocks.size() && iPhoto < 0; ++i)
        if (m_stocks[i].code == codePhoto)
            iPhoto = i;
    if (iPhoto < 0) {
        StockCouleur s;
        s.code = codePhoto;
        m_stocks.prepend(s);
    } else {
        m_stocks.move(iPhoto, 0);
    }

    // Les autres modules lisent et changent les colonnes communes (PRIX, TAILLE, QUANTITE) :
    // la couleur de la photo garde le prix et la composition de PRIX / TAILLE.
    m_stocks[0].prixPiece = m_prixPiece;
    m_stocks[0].composition = m_composition;

    // Le module Commandes retire les paquets vendus de QUANTITE sans connaître la couleur :
    // l'écart est reporté d'abord sur la couleur de la photo, puis sur les couleurs suivantes.
    int ecart = m_stockPaquets;
    for (const StockCouleur &s : m_stocks)
        ecart -= s.paquets;
    reporterEcart(ecart);
}

void Produit::reporterEcart(int ecart)
{
    if (m_stocks.isEmpty()) return;
    if (ecart > 0) {   // paquets rendus (commande annulée) : ajoutés à la couleur de la photo
        m_stocks[0].paquets += ecart;
    } else {
        for (int i = 0; i < m_stocks.size() && ecart < 0; ++i) {
            const int retire = qMin(m_stocks[i].paquets, -ecart);
            m_stocks[i].paquets -= retire;
            ecart += retire;
        }
    }
}

Produit::StockCouleur Produit::stockCouleur(const QString &code) const
{
    for (const StockCouleur &s : m_stocks)
        if (s.code.compare(code, Qt::CaseInsensitive) == 0)
            return s;
    StockCouleur s;   // couleur sans stock enregistré : prix et composition du paquet
    s.code = code.toUpper();
    s.paquets = m_stocks.isEmpty() ? m_stockPaquets : 0;   // ancienne donnée : stock commun à toutes les couleurs
    s.prixPiece = m_prixPiece;
    s.composition = m_composition;
    return s;
}

void Produit::setStocksCouleurs(const QList<StockCouleur> &stocks)
{
    m_stocks = stocks;
    if (m_stocks.isEmpty())
        return;
    // colonnes communes : prix et composition de la couleur de la photo, QUANTITE = total des paquets
    m_prixPiece = m_stocks.first().prixPiece;
    m_composition = m_stocks.first().composition;
    m_stockPaquets = 0;
    for (const StockCouleur &s : m_stocks)
        m_stockPaquets += s.paquets;
}

Produit Produit::pourCouleur(const Couleur &couleur) const
{
    Produit p = *this;
    const StockCouleur s = stockCouleur(couleur.second);
    p.m_couleur = couleur.first;
    p.m_couleurCode = couleur.second.toUpper();
    p.m_prixPiece = s.prixPiece;
    p.m_composition = s.composition;
    p.m_stockPaquets = s.paquets;
    return p;
}

QString Produit::nomDeCouleur(const QString &code) const
{
    for (const Couleur &c : couleursDisponibles())
        if (c.second.compare(code, Qt::CaseInsensitive) == 0)
            return c.first;
    return code;
}

void Produit::lireLigne(const QSqlQuery &q)
{
    m_id = q.value(0).toInt();
    m_nom = q.value(1).toString();
    m_categorie = q.value(2).toString();
    m_matiere = q.value(3).toString();
    lireCouleurDeBase(q.value(4).toString());
    m_prixPiece = q.value(5).toDouble();
    m_stockPaquets = m_stockDepart = q.value(6).toInt();
    m_image = q.value(7).toString();
    m_idFournisseur = q.value(8).isNull() ? 0 : q.value(8).toInt();
    m_description = q.value(9).toString();
    m_composition = lireComposition(q.value(10).toString());
    const bool avecIa = colonnesIa();
    m_typeTissu = avecIa ? q.value(11).toString() : QString();
    m_saison = avecIa ? q.value(12).toString() : QString();
    m_saisonCalculee = m_saison.isEmpty();
    int i = avecIa ? 13 : 11;   // colonnes facultatives, dans l'ordre de colonnes()
    lireAutresCouleurs(colonneCouleurs() ? q.value(i++).toString() : QString());
    lireStocks(colonneStocks() ? q.value(i++).toString() : QString());
    m_genre = colonneGenre() ? q.value(i).toString() : QString();
    m_genreCalcule = !GENRES.contains(m_genre);
    if (m_genreCalcule)   // ancienne donnée sans genre : déduit de la catégorie
        m_genre = deduireGenre(m_categorie, m_nom);
    if (m_saisonCalculee)   // ancienne donnée sans saison : l'IA la recalcule
        m_saison = predireSaison(m_matiere, m_typeTissu, m_categorie, m_couleurCode).saison;
}

// Composition du paquet -> texte de la colonne TAILLE : "XS:5;S:5;M:5;L:5;XL:5;XXL:5"
// (les tailles à 0 pièce ne sont pas écrites)
QString Produit::compositionPourBase() const
{
    QStringList parties;
    for (const QString &t : TAILLES) {
        const int n = m_composition.value(t, 0);
        if (n > 0)
            parties << t + ":" + QString::number(n);
    }
    return parties.join(";");
}

// Texte de la colonne TAILLE -> composition du paquet
// Une ancienne donnée avec une seule taille (ex : "M") compte comme 1 pièce de cette taille.
QMap<QString, int> Produit::lireComposition(const QString &texte)
{
    QMap<QString, int> compo;
    const QStringList parties = texte.split(';', Qt::SkipEmptyParts);
    for (const QString &partie : parties) {
        const QString taille = partie.section(':', 0, 0).trimmed().toUpper();
        if (!TAILLES.contains(taille))
            continue;
        const int n = partie.contains(':') ? partie.section(':', 1, 1).trimmed().toInt() : 1;
        if (n > 0)
            compo[taille] = n;
    }
    return compo;
}

// Contrôle de saisie (côté C++), aligné sur les contraintes de la table PRODUIT
QString Produit::verifier() const
{
    if (m_nom.trimmed().isEmpty())
        return "Le nom du produit est obligatoire.";
    if (m_nom.size() > 100)
        return "Le nom du produit ne doit pas dépasser 100 caractères.";
    if (m_categorie.trimmed().isEmpty())
        return "La catégorie est obligatoire.";
    if (m_categorie.size() > 50)
        return "La catégorie ne doit pas dépasser 50 caractères.";
    if (m_matiere.size() > 50)
        return "La matière ne doit pas dépasser 50 caractères.";
    if (m_typeTissu.size() > 50)
        return "Le type de tissu ne doit pas dépasser 50 caractères.";
    if (!m_saison.isEmpty() && !SAISONS.contains(m_saison))   // CK_PRODUIT_SAISON
        return "Saison inconnue.";
    if (!m_genre.isEmpty() && !GENRES.contains(m_genre))      // CK_PRODUIT_GENRE
        return "Genre inconnu (Femme, Homme, Mixte ou Enfant).";
    if (couleurPourBase().size() > 30)
        return "Le nom de la couleur est trop long (22 caractères maximum avec le code).";
    if (m_autresCouleurs.size() > MAX_AUTRES_COULEURS)
        return QString("%1 autres couleurs au maximum.").arg(MAX_AUTRES_COULEURS);
    for (const Couleur &c : m_autresCouleurs) {
        if (c.first.trimmed().isEmpty() || c.first.size() > 22)
            return "Chaque couleur disponible doit avoir un nom (22 caractères maximum).";
        if (!QColor(c.second).isValid())
            return "Le code de la couleur « " + c.first + " » est incorrect.";
    }
    if (autresCouleursPourBase().size() > 250)
        return "Trop de couleurs disponibles (noms trop longs).";
    if (m_prixPiece <= 0)   // CK_PRODUIT_PRIX : PRIX > 0
        return "Le prix d'une pièce doit être supérieur à 0.";
    if (prixPaquet() > 9999999.999)
        return "Le prix du paquet est trop grand.";
    if (m_stockPaquets < 0)   // CK_PRODUIT_QUANTITE : QUANTITE >= 0
        return "Le nombre de paquets en stock ne peut pas être négatif.";
    for (auto it = m_composition.constBegin(); it != m_composition.constEnd(); ++it)
        if (it.value() < 0)
            return "La quantité de la taille " + it.key() + " ne peut pas être négative.";
    if (totalPieces() <= 0)
        return "Le paquet doit contenir au moins une pièce.";
    for (auto it = m_composition.constBegin(); it != m_composition.constEnd(); ++it)
        if (it.value() > 999)   // TAILLE = VARCHAR2(60) : au plus 3 chiffres par taille
            return "999 pièces maximum par taille.";
    for (const StockCouleur &s : m_stocks) {   // une ligne par couleur dans « Stock et composition »
        const QString nom = "« " + nomDeCouleur(s.code) + " »";
        if (s.paquets < 0)
            return "Le stock de la couleur " + nom + " ne peut pas être négatif.";
        if (s.prixPiece <= 0)
            return "Indiquez le prix d'une pièce pour la couleur " + nom + ".";
        if (s.totalPieces() <= 0)
            return "Le paquet de la couleur " + nom + " doit contenir au moins une pièce.";
        for (int n : s.composition)
            if (n < 0 || n > 999)
                return "Couleur " + nom + " : entre 0 et 999 pièces par taille.";
        if (s.prixPaquet() > 9999999.999)
            return "Le prix du paquet de la couleur " + nom + " est trop grand.";
    }
    if (stocksPourBase().size() > MAX_STOCK_COULEURS)
        return "Trop de couleurs pour enregistrer le stock de chacune.";
    if (m_description.size() > 1000)
        return "La description ne doit pas dépasser 1000 caractères.";
    if (m_image.size() > 250)
        return "Le chemin de l'image est trop long (250 caractères maximum).";
    return QString();
}

// CREATE : une ligne PRODUIT (la composition du paquet est dans la colonne TAILLE)
bool Produit::ajouter(QString *erreur)
{
    QSqlDatabase db = QSqlDatabase::database();   // connexion ouverte par le Singleton
    QSqlQuery q;
    db.transaction();

    // nouvel identifiant = plus grand ID_PRODUIT + 1 (la base commune n'a pas de séquence)
    bool ok = executer(q, "SELECT NVL(MAX(ID_PRODUIT), 0) + 1 FROM PRODUIT") && q.next();
    if (ok) {
        m_id = q.value(0).toInt();
        QStringList cols = {"ID_PRODUIT", "NOM", "CATEGORIE", "MATIERE", "COULEUR", "TAILLE", "PRIX",
                            "QUANTITE", "IMAGE", "ID_FOURNISSEUR", "DESCRIPTION"};
        QVariantList valeurs = {m_id, m_nom, m_categorie, texteOuNull(m_matiere), texteOuNull(couleurPourBase()),
                                texteOuNull(compositionPourBase()), m_prixPiece, m_stockPaquets,
                                texteOuNull(m_image), idOuNull(m_idFournisseur), texteOuNull(m_description)};
        if (colonnesIa()) {
            cols << "TYPE_TISSU" << "SAISON";
            valeurs << texteOuNull(m_typeTissu) << texteOuNull(m_saison);
        }
        if (colonneCouleurs()) {
            cols << "COULEURS_DISPO";
            valeurs << texteOuNull(autresCouleursPourBase());
        }
        if (colonneStocks()) {
            cols << "STOCK_COULEURS";
            valeurs << texteOuNull(stocksPourBase());
        }
        if (colonneGenre()) {
            cols << "GENRE";
            valeurs << texteOuNull(m_genre);
        }
        const QStringList marques(cols.size(), "?");
        ok = executer(q, QString("INSERT INTO PRODUIT (%1) VALUES (%2)").arg(cols.join(", "), marques.join(", ")),
                      valeurs);
    }

    if (ok && db.commit())
        return true;
    remplirErreur(erreur, q);
    db.rollback();
    m_id = 0;
    return false;
}

// UPDATE : met à jour le paquet (et sa composition, colonne TAILLE)
bool Produit::modifier(QString *erreur)
{
    QSqlDatabase db = QSqlDatabase::database();
    QSqlQuery q;
    db.transaction();

    // une vente ou un retour a pu changer le stock pendant la saisie : l'écart est gardé, pas écrasé
    if (m_stockDepart >= 0) {
        if (!executer(q, "SELECT NVL(QUANTITE, 0) FROM PRODUIT WHERE ID_PRODUIT = ? FOR UPDATE", {m_id}) || !q.next()) {
            if (q.lastError().isValid()) remplirErreur(erreur, q);
            else if (erreur) *erreur = "Cet article n'existe plus.";
            db.rollback();
            return false;
        }
        const int enBase = q.value(0).toInt(), ecart = enBase - m_stockDepart;
        q.finish();
        if (ecart != 0) {
            m_stockPaquets = qMax(0, m_stockPaquets + ecart);
            reporterEcart(ecart);
        }
    }

    QVariantList valeurs = {m_nom, m_categorie, texteOuNull(m_matiere), texteOuNull(couleurPourBase()),
                            texteOuNull(compositionPourBase()), m_prixPiece, m_stockPaquets,
                            texteOuNull(m_image), idOuNull(m_idFournisseur), texteOuNull(m_description)};
    QString sql = "UPDATE PRODUIT SET NOM = ?, CATEGORIE = ?, MATIERE = ?, COULEUR = ?, TAILLE = ?, PRIX = ?, "
                  "QUANTITE = ?, IMAGE = ?, ID_FOURNISSEUR = ?, DESCRIPTION = ?";
    if (colonnesIa()) {
        sql += ", TYPE_TISSU = ?, SAISON = ?";
        valeurs << texteOuNull(m_typeTissu) << texteOuNull(m_saison);
    }
    if (colonneCouleurs()) {
        sql += ", COULEURS_DISPO = ?";
        valeurs << texteOuNull(autresCouleursPourBase());
    }
    if (colonneStocks()) {
        sql += ", STOCK_COULEURS = ?";
        valeurs << texteOuNull(stocksPourBase());
    }
    if (colonneGenre()) {
        sql += ", GENRE = ?";
        valeurs << texteOuNull(m_genre);
    }
    valeurs << m_id;
    const bool ok = executer(q, sql + " WHERE ID_PRODUIT = ?", valeurs);

    if (ok && db.commit()) {
        m_stockDepart = m_stockPaquets;
        return true;
    }
    remplirErreur(erreur, q);
    db.rollback();
    return false;
}

// DELETE : les lignes de CONTENIR suivent par ON DELETE CASCADE, donc un article déjà commandé
// ne se supprime pas (sinon les anciennes commandes et leurs factures perdraient leurs produits)
bool Produit::supprimer(int id, QString *erreur)
{
    QSqlQuery q;
    if (!executer(q, "SELECT COUNT(DISTINCT ID_COMMANDE) FROM CONTENIR WHERE ID_PRODUIT = ?", {id}) || !q.next()) {
        remplirErreur(erreur, q);
        return false;
    }
    if (q.value(0).toInt() > 0) {
        if (erreur) *erreur = QString("Cet article est dans %1 commande(s) : le supprimer effacerait ses lignes "
                                      "dans ces commandes et leurs factures.").arg(q.value(0).toInt());
        return false;
    }
    if (executer(q, "DELETE FROM PRODUIT WHERE ID_PRODUIT = ?", {id}))
        return true;
    remplirErreur(erreur, q);
    return false;
}

// READ : renvoie un QSqlQueryModel (à utiliser avec un QTableView) ; l'appelant en est propriétaire
QSqlQueryModel *Produit::afficher()
{
    auto *model = new QSqlQueryModel();
    model->setQuery("SELECT ID_PRODUIT, NOM, CATEGORIE, MATIERE, COULEUR, PRIX, TAILLE, QUANTITE "
                    "FROM PRODUIT ORDER BY ID_PRODUIT DESC");
    const QStringList titres = {"ID", "Nom", "Catégorie", "Matière", "Couleur", "Prix pièce",
                                "Composition", "Paquets en stock"};
    for (int i = 0; i < titres.size(); ++i)
        model->setHeaderData(i, Qt::Horizontal, titres[i]);
    return model;
}

// READ : tous les paquets, les plus récents d'abord
QList<Produit> Produit::lister(QString *erreur)
{
    QList<Produit> liste;

    QSqlQuery q;
    if (!executer(q, QString("SELECT %1 FROM PRODUIT ORDER BY ID_PRODUIT DESC").arg(colonnes()))) {
        remplirErreur(erreur, q);
        return liste;
    }
    while (q.next()) {
        Produit p;
        p.lireLigne(q);   // lit aussi la composition (colonne TAILLE)
        Langue::nomPropre(p.nom());
        liste.append(p);
    }
    return liste;
}

// READ : un seul paquet avec sa composition
bool Produit::charger(int id, QString *erreur)
{
    QSqlQuery q;
    if (!executer(q, QString("SELECT %1 FROM PRODUIT WHERE ID_PRODUIT = ?").arg(colonnes()), {id})) {
        remplirErreur(erreur, q);
        return false;
    }
    if (!q.next()) {
        if (erreur)
            *erreur = "Ce produit n'existe plus.";
        return false;
    }
    lireLigne(q);   // lit aussi la composition (colonne TAILLE)
    return true;
}

// Prochain identifiant (même calcul que dans ajouter()), affiché dans l'en-tête du formulaire
int Produit::prochainId()
{
    QSqlQuery q;
    if (executer(q, "SELECT NVL(MAX(ID_PRODUIT), 0) + 1 FROM PRODUIT") && q.next())
        return q.value(0).toInt();
    return 1;
}

// Catégories déjà utilisées : une nouvelle catégorie est enregistrée dans CATEGORIE avec le produit,
// puis elle revient ici automatiquement à l'ouverture suivante du formulaire
QStringList Produit::listerCategories()
{
    QStringList liste;
    QSqlQuery q;
    if (executer(q, "SELECT DISTINCT CATEGORIE FROM PRODUIT WHERE CATEGORIE IS NOT NULL ORDER BY 1"))
        while (q.next())
            liste << q.value(0).toString();
    return liste;
}

// Matières déjà utilisées (même principe que les catégories)
QStringList Produit::listerMatieres()
{
    QStringList liste;
    QSqlQuery q;
    if (executer(q, "SELECT DISTINCT MATIERE FROM PRODUIT WHERE MATIERE IS NOT NULL ORDER BY 1"))
        while (q.next())
            liste << q.value(0).toString();
    return liste;
}

// Types de tissu déjà utilisés (même principe)
QStringList Produit::listerTypesTissu()
{
    QStringList liste;
    QSqlQuery q;
    if (colonnesIa() && executer(q, "SELECT DISTINCT TYPE_TISSU FROM PRODUIT WHERE TYPE_TISSU IS NOT NULL ORDER BY 1"))
        while (q.next())
            liste << q.value(0).toString();
    return liste;
}

// Liste des fournisseurs, pour choisir ID_FOURNISSEUR dans le formulaire (clé étrangère)
QList<QPair<int, QString>> Produit::listerFournisseurs()
{
    // Selon la version de la table FOURNISSEUR, le nom est dans NOM_SOCIETE ou dans NOM
    QList<QPair<int, QString>> liste;
    QSqlQuery q;
    // on regarde les colonnes de la table (sans requête qui échoue) : une seule fois
    static const QString colonneNom =
        QSqlDatabase::database().record("FOURNISSEUR").contains("NOM_SOCIETE") ? "NOM_SOCIETE" : "NOM";
    if (executer(q, "SELECT ID_FOURNISSEUR, " + colonneNom + " FROM FOURNISSEUR ORDER BY 2"))
        while (q.next())
            liste.append({q.value(0).toInt(), q.value(1).toString()});
    return liste;
}

QString Produit::nomFournisseur(int idFournisseur)
{
    for (const auto &f : listerFournisseurs())
        if (f.first == idFournisseur)
            return f.second;
    return QString();
}

// Ventes : quantités vendues par produit, lues dans les lignes de commande (table CONTENIR)
// Sert au tri "Plus vendus" (et plus tard aux tendances)
QMap<int, int> Produit::ventesParProduit()
{
    QMap<int, int> ventes;
    QSqlQuery q;
    if (executer(q, "SELECT ID_PRODUIT, SUM(QUANTITE) FROM CONTENIR GROUP BY ID_PRODUIT"))
        while (q.next())
            ventes[q.value(0).toInt()] = q.value(1).toInt();
    return ventes;
}

// TENDANCES : ce qui se vend le plus, d'après les commandes (les commandes annulées ne comptent pas).
// Deux sources possibles, selon la façon dont le module Commandes enregistre les ventes :
//   1) la table d'association CONTENIR (ID_COMMANDE, ID_PRODUIT, QUANTITE) reliée à PRODUIT ;
//   2) sinon, la colonne COMMANDE.PRODUITS : "ART-005|Robe · Lin|1|189.000;ART-008|Pull · Laine|1|120.000"
// Les ventes sont ensuite regroupées en C++ en 3 classements (articles, matières, couleurs).
Produit::Tendances Produit::tendances()
{
    Tendances t;
    QMap<QString, int> articles, matieres, couleurs;
    QMap<QString, QString> codes;   // nom de couleur -> code hexadécimal
    QSet<QString> commandes;

    auto compter = [&](const QString &categorie, const QString &matiere, const QString &couleurBase, int n) {
        if (n <= 0)
            return;
        Produit p;
        p.lireCouleurDeBase(couleurBase);
        t.totalPieces += n;
        articles[matiere.isEmpty() ? categorie : categorie + " · " + matiere] += n;
        if (!matiere.isEmpty())
            matieres[matiere] += n;
        if (!p.couleur().isEmpty()) {
            couleurs[p.couleur()] += n;
            codes[p.couleur()] = p.codeAffiche();
        }
    };

    // ---------- Source 1 : CONTENIR ----------
    QSqlQuery q;
    const QString select = "SELECT P.CATEGORIE, P.MATIERE, P.COULEUR, C.QUANTITE, C.ID_COMMANDE "
                           "FROM CONTENIR C JOIN PRODUIT P ON P.ID_PRODUIT = C.ID_PRODUIT ";
    bool ok = executer(q, select + "JOIN COMMANDE CM ON CM.ID = C.ID_COMMANDE "
                                   "WHERE NVL(UPPER(CM.STATUT), ' ') NOT LIKE 'ANNUL%'");
    if (!ok)   // table COMMANDE différente : on garde au moins les lignes de CONTENIR
        ok = executer(q, select);
    QString erreurContenir;
    if (ok) {
        while (q.next()) {
            compter(q.value(0).toString(), q.value(1).toString(), q.value(2).toString(), q.value(3).toInt());
            commandes.insert(q.value(4).toString());
        }
        t.source = "CONTENIR";
    } else {
        remplirErreur(&erreurContenir, q);
    }

    // ---------- Source 2 : COMMANDE.PRODUITS (si CONTENIR est vide ou absente) ----------
    if (t.totalPieces == 0) {
        // pour retrouver la couleur d'un article vendu à partir de son libellé
        QMap<QString, Produit> parLibelle;
        for (const Produit &p : lister()) {
            parLibelle.insert(p.nom().toLower(), p);
            parLibelle.insert((p.categorie() + " · " + p.matiere()).toLower(), p);
        }
        QSqlQuery qc;
        if (executer(qc, "SELECT ID, PRODUITS, STATUT FROM COMMANDE WHERE PRODUITS IS NOT NULL")) {
            while (qc.next()) {
                if (qc.value(2).toString().toUpper().startsWith("ANNUL"))
                    continue;
                bool trouve = false;
                const QStringList lignes = qc.value(1).toString().split(';', Qt::SkipEmptyParts);
                for (const QString &ligne : lignes) {
                    const QStringList champs = ligne.split('|');
                    if (champs.size() < 3)
                        continue;
                    const QString libelle = champs[1].trimmed();
                    const int n = champs[2].trimmed().toInt();
                    QString categorie = libelle.section(" · ", 0, 0).trimmed();
                    QString matiere = libelle.contains(" · ") ? libelle.section(" · ", 1, 1).trimmed() : QString();
                    QString couleur;
                    if (parLibelle.contains(libelle.toLower())) {
                        const Produit &p = parLibelle[libelle.toLower()];
                        categorie = p.categorie();
                        matiere = p.matiere();
                        couleur = p.couleurPourBase();
                    }
                    compter(categorie, matiere, couleur, n);
                    trouve = true;
                }
                if (trouve)
                    commandes.insert(qc.value(0).toString());
            }
            if (t.totalPieces > 0)
                t.source = "COMMANDE";
        } else if (!ok) {
            t.erreur = erreurContenir;   // aucune des deux sources n'est lisible
            return t;
        }
    }
    t.commandes = commandes.size();

    // Classement du plus vendu au moins vendu
    auto classer = [&codes](const QMap<QString, int> &m) {
        QList<Stat> liste;
        for (auto it = m.constBegin(); it != m.constEnd(); ++it)
            liste.append({it.key(), it.value(), codes.value(it.key())});
        std::stable_sort(liste.begin(), liste.end(),
                         [](const Stat &a, const Stat &b) { return a.ventes > b.ventes; });
        return liste;
    };
    t.articles = classer(articles);
    t.matieres = classer(matieres);
    t.couleurs = classer(couleurs);
    return t;
}


// =============================================================================
//  MÉTIER INNOVANT : IA QUI DÉTECTE LA SAISON
//  (système expert sur les textiles + apprentissage sur les paquets déjà enregistrés)
// =============================================================================

const QStringList Produit::SAISONS = {"Printemps", "Ete", "Automne", "Hiver"};
const QStringList Produit::GENRES = {"Femme", "Homme", "Mixte", "Enfant"};

// Genre d'un article d'après sa catégorie et son nom (sans la colonne GENRE, ou quand on crée l'article)
QString Produit::deduireGenre(const QString &categorie, const QString &nom)
{
    QString t = (categorie + " " + nom).toLower();
    t.replace(QChar(0xE9), 'e').replace(QChar(0xE8), 'e').replace(QChar(0xEA), 'e');
    for (const char *mot : {"enfant", "bebe", "fille ", "garcon", "kids"})
        if (t.contains(mot))
            return "Enfant";
    for (const char *mot : {"homme", "costume", "cravate", "jebba", "jebbah", "kachabia", "chechia"})
        if (t.contains(mot))
            return "Homme";
    for (const char *mot : {"femme", "robe", "jupe", "kaftan", "caftan", "blouse", "abaya", "tunique", "fouta",
                            "legging", "corsage", "top "})
        if (t.contains(mot))
            return "Femme";
    return "Mixte";
}

namespace {

struct Connaissance { const char *nom; double chaleur; const char *pourquoi; };

// Indice de chaleur des matières (fibres) : 0 = très léger / respirant, 10 = très chaud
const Connaissance MATIERES[] = {
    {"lin", 1.5, "fibre très respirante"},         {"soie", 3.0, "fibre fine et légère"},
    {"satin", 3.0, "fibre lisse et fraîche"},       {"viscose", 3.5, "fibre fluide et légère"},
    {"coton", 4.5, "fibre polyvalente"},            {"polyester", 5.0, "fibre synthétique polyvalente"},
    {"denim", 6.0, "toile épaisse"},                {"jean", 6.0, "toile épaisse"},
    {"cuir", 7.5, "matière coupe-vent"},            {"daim", 7.0, "matière chaude et épaisse"},
    {"velours", 7.5, "fibre épaisse et chaude"},    {"laine", 9.0, "fibre isolante"},
    {"mohair", 9.0, "fibre très isolante"},         {"alpaga", 9.5, "fibre très isolante"},
    {"cachemire", 9.5, "fibre très chaude"},        {"polaire", 9.0, "matière isolante"},
    {"fourrure", 10.0, "matière très chaude"}};

// Indice de chaleur des types de tissu (tissage / tricot)
const Connaissance TISSUS[] = {
    {"mousseline", 1.5, "tissu transparent et aérien"}, {"voile", 1.5, "tissu très léger"},
    {"gaze", 1.5, "tissu très léger"},                 {"dentelle", 3.0, "tissu ajouré"},
    {"popeline", 3.5, "tissage fin et léger"},          {"toile", 3.5, "tissage simple et aéré"},
    {"crepe", 4.0, "tissu fluide"},                     {"satin", 4.0, "tissage lisse"},
    {"jersey", 4.5, "maille fine"},                     {"serge", 5.5, "tissage serré"},
    {"gabardine", 6.0, "tissage serré et dense"},       {"maille", 7.0, "tricot qui garde la chaleur"},
    {"velours cotele", 7.5, "tissu côtelé épais"},      {"velours", 7.5, "tissu épais à poils"},
    {"molleton", 8.0, "tissu gratté chaud"},            {"tweed", 8.5, "tissu de laine épais"},
    {"drap de laine", 9.0, "tissu de laine dense"},     {"polaire", 9.0, "tissu isolant"}};

// Indice de chaleur des coupes (catégories de vêtements)
const Connaissance COUPES[] = {
    {"debardeur", 1.0, "coupe sans manches"},   {"short", 1.0, "coupe courte"},
    {"maillot", 1.0, "tenue de plage"},         {"t-shirt", 2.5, "coupe légère"},
    {"robe", 3.5, "coupe aérée"},               {"kaftan", 4.0, "coupe ample traditionnelle"},
    {"jupe", 4.0, "coupe aérée"},               {"chemise", 4.0, "coupe légère"},
    {"blouse", 3.5, "coupe légère"},            {"pantalon", 5.0, "coupe couvrante"},
    {"jebba", 4.5, "coupe traditionnelle"},     {"gilet", 6.5, "pièce à superposer"},
    {"veste", 6.5, "pièce de dessus"},          {"blazer", 6.0, "pièce de dessus"},
    {"sweat", 7.0, "coupe molletonnée"},        {"pull", 8.0, "coupe chaude"},
    {"cardigan", 7.5, "pièce chaude"},          {"burnous", 9.0, "pièce d'hiver traditionnelle"},
    {"manteau", 9.0, "pièce d'hiver"},          {"doudoune", 10.0, "pièce d'hiver"}};

// Centre de chaque saison sur l'échelle de chaleur (même ordre que Produit::SAISONS)
const double CENTRES[] = {4.0, 2.0, 6.0, 8.5};
const double SIGMA = 1.4;   // largeur de la cloche

// "Velours Côtelé" -> "velours cotele"
QString normaliser(const QString &texte)
{
    QString r;
    for (const QChar ch : texte.normalized(QString::NormalizationForm_D))
        if (ch.category() != QChar::Mark_NonSpacing)
            r += ch;
    return r.toLower().simplified();
}

// Cherche la valeur exacte, sinon un mot connu contenu dans le texte (ex : "laine mérinos" -> laine).
// Les noms les plus longs sont testés d'abord ("velours cotele" avant "velours").
template <size_t N>
const Connaissance *chercher(const Connaissance (&table)[N], const QString &texte)
{
    const QString t = normaliser(texte);
    if (t.isEmpty())
        return nullptr;
    for (const Connaissance &c : table)
        if (t == QLatin1String(c.nom))
            return &c;
    const Connaissance *trouve = nullptr;
    for (const Connaissance &c : table) {
        const QString nom = QLatin1String(c.nom);
        if (t.contains(nom) && (!trouve || nom.size() > int(qstrlen(trouve->nom))))
            trouve = &c;
    }
    return trouve;
}

QString chiffre(double v)
{
    return QString::number(v, 'f', 1);
}

} // namespace

QString Produit::nomSaison(const QString &code)
{
    if (code == "Ete")
        return QStringLiteral("Été");
    return code;
}

QStringList Produit::tissusConnus()
{
    return {"Mousseline", "Voile", "Dentelle", "Popeline", "Toile", "Crêpe", "Jersey", "Satin", "Sergé",
            "Gabardine", "Maille", "Velours côtelé", "Molleton", "Tweed", "Drap de laine"};
}

PredictionSaison Produit::predireSaison(const QString &matiere, const QString &typeTissu,
                                         const QString &categorie, const QString &couleurHex,
                                         const QList<Produit> &historique, int idIgnore)
{
    PredictionSaison res;
    for (const QString &s : SAISONS)
        res.pourcentages[s] = 0;

    // ---------- 1) Système expert : indice de chaleur pondéré ----------
    double somme = 0, poids = 0;
    auto ajouter = [&](const Connaissance *c, double w, const QString &quoi, const QString &valeur) {
        if (!c) {
            if (!valeur.trimmed().isEmpty())
                res.raisons << QString("%1 « %2 » inconnu(e) de l'IA : non pris(e) en compte").arg(quoi, valeur);
            return;
        }
        somme += c->chaleur * w;
        poids += w;
        res.raisons << QString("%1 %2 : %3 (chaleur %4/10)")
                           .arg(quoi, valeur.trimmed(), QString::fromUtf8(c->pourquoi), chiffre(c->chaleur));
    };
    ajouter(chercher(MATIERES, matiere), 0.45, "Matière", matiere);
    ajouter(chercher(TISSUS, typeTissu), 0.30, "Tissu", typeTissu);
    ajouter(chercher(COUPES, categorie), 0.15, "Coupe", categorie);

    // Couleur : une teinte claire paraît plus légère, une teinte foncée plus chaude
    double bonusPrintemps = 1, bonusAutomne = 1;
    const QColor c(couleurHex.trimmed());
    static const QRegularExpression hex("^#([0-9A-Fa-f]{3}|[0-9A-Fa-f]{6})$");
    if (c.isValid() && hex.match(couleurHex.trimmed()).hasMatch()) {
        const int clarte = c.lightness();          // 0..255
        const int sat = c.hsvSaturation();        // 0..255
        const int teinte = c.hsvHue();            // 0..359, -1 = gris
        const double chaleur = 1.0 + (255 - clarte) / 255.0 * 8.0;
        somme += chaleur * 0.10;
        poids += 0.10;
        QString ton = clarte > 190 ? "teinte claire" : (clarte < 80 ? "teinte foncée" : "teinte moyenne");
        if (teinte >= 15 && teinte <= 45 && sat > 90 && c.value() < 210) {
            bonusAutomne = 1.25;   // tons terre : rouille, camel, moutarde
            ton = "ton terre (typique de l'automne)";
        } else if (clarte > 170 && sat > 35 && sat < 150) {
            bonusPrintemps = 1.25;   // tons pastel
            ton = "ton pastel (typique du printemps)";
        }
        res.raisons << QString("Couleur %1 : %2").arg(c.name().toUpper(), ton);
    }

    QMap<QString, double> expert;
    if (poids > 0) {
        res.indiceChaleur = somme / poids;
        double total = 0;
        for (int i = 0; i < SAISONS.size(); ++i) {
            const double d = res.indiceChaleur - CENTRES[i];
            double v = qExp(-(d * d) / (2 * SIGMA * SIGMA));
            if (SAISONS[i] == "Printemps")
                v *= bonusPrintemps;
            if (SAISONS[i] == "Automne")
                v *= bonusAutomne;
            expert[SAISONS[i]] = v;
            total += v;
        }
        for (const QString &s : SAISONS)
            expert[s] /= total;
    }

    // ---------- 2) Apprentissage : articles similaires déjà classés ----------
    QMap<QString, double> votes;
    QMap<QString, int> nbParSaison;
    double totalVotes = 0;
    const QString m = normaliser(matiere), t = normaliser(typeTissu), k = normaliser(categorie);
    for (const Produit &p : historique) {
        // seules les saisons enregistrées en base servent d'exemples (pas celles recalculées par l'IA)
        if (p.id() == idIgnore || p.saison().isEmpty() || p.saisonCalculee())
            continue;
        double sim = 0;
        if (!m.isEmpty() && normaliser(p.matiere()) == m)
            sim += 0.5;
        if (!t.isEmpty() && normaliser(p.typeTissu()) == t)
            sim += 0.3;
        if (!k.isEmpty() && normaliser(p.categorie()) == k)
            sim += 0.2;
        if (sim < 0.5)   // il faut au moins la même matière, ou le même tissu + la même coupe
            continue;
        votes[p.saison()] += sim;
        nbParSaison[p.saison()] += 1;
        totalVotes += sim;
        ++res.voisins;
    }

    QMap<QString, double> melange;
    if (poids == 0 && totalVotes == 0)
        return res;   // rien de connu : saison à définir

    const double alpha = totalVotes == 0 ? 0 : (poids == 0 ? 1.0 : qMin(0.4, 0.1 * res.voisins));
    for (const QString &s : SAISONS)
        melange[s] = (1 - alpha) * expert.value(s, 0) + alpha * (totalVotes > 0 ? votes.value(s, 0) / totalVotes : 0);

    if (res.voisins > 0) {
        QStringList detail;
        for (const QString &s : SAISONS)
            if (nbParSaison.value(s, 0) > 0)
                detail << QString("%1 %2").arg(nbParSaison.value(s)).arg(nomSaison(s));
        res.raisons << QString("Apprentissage : %1 article(s) similaire(s) en base (%2), poids %3 %")
                           .arg(res.voisins).arg(detail.join(", ")).arg(qRound(alpha * 100));
    }

    QString meilleure;
    for (const QString &s : SAISONS) {
        res.pourcentages[s] = melange[s] * 100.0;
        if (meilleure.isEmpty() || melange[s] > melange[meilleure])
            meilleure = s;
    }
    res.saison = meilleure;
    res.confiance = res.pourcentages[meilleure];
    if (res.indiceChaleur >= 0)
        res.raisons.prepend(QString("Indice de chaleur : %1 / 10").arg(chiffre(res.indiceChaleur)));
    return res;
}

// Ordre du catalogue : Printemps, Été, Automne, Hiver, puis les paquets dont la saison est à définir
void Produit::trierParSaison(QList<Produit> &liste)
{
    auto rang = [](const Produit &p) {
        const int i = SAISONS.indexOf(p.saison());
        return i < 0 ? 99 : i;
    };
    std::stable_sort(liste.begin(), liste.end(), [&](const Produit &a, const Produit &b) { return rang(a) < rang(b); });
}



// =============================================================================
//  MÉTIER INNOVANT : IA DE RECOLORATION
//  Une seule photo par article ; les autres couleurs sont fabriquées à partir d'elle.
//  Étape 1 (preparerPhoto, une fois) : segmentation article / fond + statistiques de l'article.
//  Étape 2 (recolorer, à chaque couleur) : transfert de couleur qui garde plis, ombres et texture.
// =============================================================================
namespace {

// Luminosité perçue d'un pixel (0..1)
inline double luminance(QRgb c)
{
    return (0.299 * qRed(c) + 0.587 * qGreen(c) + 0.114 * qBlue(c)) / 255.0;
}

// Distance (au carré) entre deux couleurs
inline int distance2(QRgb a, QRgb b)
{
    const int dr = qRed(a) - qRed(b), dg = qGreen(a) - qGreen(b), db = qBlue(a) - qBlue(b);
    return dr * dr + dg * dg + db * db;
}

// Flou "boîte" séparable (rayon r) : adoucit les contours du masque
void adoucir(QVector<float> &m, int w, int h, int r)
{
    QVector<float> tmp(m.size());
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float s = 0;
            int n = 0;
            for (int k = qMax(0, x - r); k <= qMin(w - 1, x + r); ++k, ++n)
                s += m[y * w + k];
            tmp[y * w + x] = s / n;
        }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float s = 0;
            int n = 0;
            for (int k = qMax(0, y - r); k <= qMin(h - 1, y + r); ++k, ++n)
                s += tmp[k * w + x];
            m[y * w + x] = s / n;
        }
}

} // namespace

PhotoIa Produit::preparerPhoto(const QImage &source, int tailleMax)
{
    PhotoIa res;
    if (source.isNull())
        return res;
    QImage img = source.convertToFormat(QImage::Format_ARGB32);
    if (qMax(img.width(), img.height()) > tailleMax)
        img = img.scaled(tailleMax, tailleMax, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    const int w = img.width(), h = img.height(), n = w * h;
    res.image = img;

    auto pixel = [&](int i) { return reinterpret_cast<const QRgb *>(img.constScanLine(i / w))[i % w]; };
    auto transparent = [&](int i) { return qAlpha(pixel(i)) < 128; };

    // ---- 1) Couleur du fond : médiane des pixels opaques du bord de la photo ----
    QVector<int> bord;
    for (int x = 0; x < w; ++x)
        bord << x << (h - 1) * w + x;
    for (int y = 1; y < h - 1; ++y)
        bord << y * w << y * w + w - 1;
    QVector<int> rs, gs, bs;
    for (int i : bord)
        if (!transparent(i)) {
            rs << qRed(pixel(i));
            gs << qGreen(pixel(i));
            bs << qBlue(pixel(i));
        }
    // Moins de 10 % du bord opaque = photo détourée (PNG transparent) : la transparence suffit
    const bool fondColore = rs.size() > bord.size() / 10;
    QRgb refFond = qRgb(255, 255, 255);
    if (fondColore) {
        auto mediane = [](QVector<int> v) {
            std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
            return v[v.size() / 2];
        };
        refFond = qRgb(mediane(rs), mediane(gs), mediane(bs));
    }

    // ---- 2) Croissance de région : le fond part des bords et avance de proche en proche ----
    //      un voisin fait partie du fond s'il ressemble à la couleur du fond ET au pixel d'à côté
    //      (le contour de l'article, même clair sur fond clair, arrête la progression)
    const int TOL_FOND = 62 * 62, TOL_PAS = 13 * 13;
    QVector<quint8> fond(n, 0);
    QVector<int> file;
    file.reserve(n / 4);
    auto essayer = [&](int i, int depuis) {
        if (fond[i])
            return;
        const QRgb c = pixel(i);
        bool ok = qAlpha(c) < 128;   // zone transparente = fond
        if (!ok && fondColore && distance2(c, refFond) < TOL_FOND)
            ok = depuis < 0 || transparent(depuis) || distance2(c, pixel(depuis)) < TOL_PAS;
        if (ok) {
            fond[i] = 1;
            file << i;
        }
    };
    for (int i : bord)
        essayer(i, -1);
    for (int k = 0; k < file.size(); ++k) {
        const int i = file[k], x = i % w, y = i / w;
        if (x > 0) essayer(i - 1, i);
        if (x < w - 1) essayer(i + 1, i);
        if (y > 0) essayer(i - w, i);
        if (y < h - 1) essayer(i + w, i);
    }

    int nbFond = 0;
    for (quint8 f : fond)
        nbFond += f;
    res.masque = QVector<float>(n);
    if (nbFond > n * 0.97 && fondColore) {
        // l'article a "fui" dans le fond (même couleur sans contour) : on garde ce qui diffère du fond
        for (int i = 0; i < n; ++i)
            res.masque[i] = (!transparent(i) && distance2(pixel(i), refFond) > 28 * 28) ? 1.f : 0.f;
    } else if (nbFond < n * 0.03) {
        // presque pas de fond : gros plan, toute la photo est l'article
        for (int i = 0; i < n; ++i)
            res.masque[i] = transparent(i) ? 0.f : 1.f;
    } else {
        for (int i = 0; i < n; ++i)
            res.masque[i] = fond[i] ? 0.f : 1.f;
    }
    adoucir(res.masque, w, h, qMax(1, qMax(w, h) / 450));   // contours doux (anti-crénelage)

    // ---- 3) Statistiques de l'article : luminosité moyenne, écart-type, couleur dominante ----
    double somme = 0, somme2 = 0, poids = 0;
    QVector<int> histo(4096, 0);
    for (int i = 0; i < n; ++i) {
        const float a = res.masque[i];
        if (a <= 0.f)
            continue;
        const QRgb c = pixel(i);
        const double l = luminance(c);
        somme += a * l;
        somme2 += a * l * l;
        poids += a;
        if (a > 0.9f)
            ++histo[(qRed(c) >> 4) << 8 | (qGreen(c) >> 4) << 4 | (qBlue(c) >> 4)];
    }
    res.partArticle = poids / n;
    if (poids > 0) {
        res.luminanceMoyenne = somme / poids;
        res.luminanceEcart = qSqrt(qMax(0.0, somme2 / poids - res.luminanceMoyenne * res.luminanceMoyenne));
        // couleur dominante : la "case" de couleur la plus remplie (cube RVB découpé en 16 x 16 x 16)
        const int mode = int(std::max_element(histo.begin(), histo.end()) - histo.begin());
        long r = 0, g = 0, b = 0, k = 0;
        for (int i = 0; i < n; ++i) {
            const QRgb c = pixel(i);
            if (res.masque[i] > 0.9f && ((qRed(c) >> 4) << 8 | (qGreen(c) >> 4) << 4 | (qBlue(c) >> 4)) == mode) {
                r += qRed(c); g += qGreen(c); b += qBlue(c); ++k;
            }
        }
        if (k > 0)
            res.couleurDetectee = QColor(int(r / k), int(g / k), int(b / k));
    }
    return res;
}

QImage Produit::recolorer(const PhotoIa &photo, const QColor &cible)
{
    if (!photo.estValide() || !cible.isValid() || photo.partArticle <= 0)
        return photo.image;

    float teinte, saturation, clarte;
    cible.toHsl().getHslF(&teinte, &saturation, &clarte);
    if (teinte < 0)   // gris, noir, blanc : pas de teinte
        teinte = 0;
    // blanc pur / noir pur : on garde un peu de marge pour que la texture du tissu reste visible
    clarte = qBound(0.11f, clarte, 0.92f);

    // Luminosité : moyenne de l'article -> clarté de la couleur choisie ; les écarts (plis, ombres)
    // sont gardés, étirés du côté clair et du côté sombre pour ne jamais dépasser le noir ou le blanc.
    const double lm = qBound(0.03, photo.luminanceMoyenne, 0.97);
    const double contraste = qBound(1.0, 0.11 / qMax(0.01, photo.luminanceEcart), 2.0);   // article très uni
    const double penteClair = qBound(0.35, (1.0 - clarte) / (1.0 - lm), 1.6) * contraste;
    const double penteSombre = qBound(0.35, clarte / lm, 1.6) * contraste;

    QImage res = photo.image.copy();
    const int w = res.width(), h = res.height();
    for (int y = 0; y < h; ++y) {
        QRgb *ligne = reinterpret_cast<QRgb *>(res.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const float a = photo.masque[y * w + x];
            if (a <= 0.002f)
                continue;
            const QRgb s = ligne[x];
            const double d = luminance(s) - lm;
            const double l = qBound(0.0, clarte + d * (d > 0 ? penteClair : penteSombre), 1.0);
            // saturation un peu réduite dans les reflets et les ombres profondes (rendu plus naturel)
            const double sat = saturation * (1.0 - 0.5 * qPow(qAbs(2.0 * l - 1.0), 4));
            const QColor nc = QColor::fromHslF(teinte, float(sat), float(l));
            ligne[x] = qRgba(qRound(qRed(s) * (1 - a) + nc.red() * a), qRound(qGreen(s) * (1 - a) + nc.green() * a),
                             qRound(qBlue(s) * (1 - a) + nc.blue() * a), qAlpha(s));
        }
    }
    return res;
}

// #############################################################################
//  DEVIS : table DEVIS, confirmation -> commande, ventes, fabrication (COMMANDE.A_FABRIQUER)
// #############################################################################
#ifdef AVEC_COMMANDE
const QStringList Devis::STATUTS = {"Brouillon", "Envoyé", "Confirmé", "Refusé"};
#endif

namespace {

QVariant texteOuNullDv(const QString &t)
{
    return t.trimmed().isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(t.trimmed());
}

// "XS:2,S:2" <-> composition (la virgule : le point-virgule sépare les lignes)
QString compoEnTexte(const QMap<QString, int> &c)
{
    QStringList l;
    for (const QString &t : Produit::TAILLES)
        if (c.value(t, 0) > 0) l << QString("%1:%2").arg(t).arg(c.value(t));
    for (auto it = c.cbegin(); it != c.cend(); ++it)   // tailles inconnues (au cas où)
        if (!Produit::TAILLES.contains(it.key()) && it.value() > 0) l << QString("%1:%2").arg(it.key()).arg(it.value());
    return l.join(',');
}

QMap<QString, int> lireCompo(const QString &texte)
{
    QMap<QString, int> c;
    for (const QString &p : QString(texte).replace(';', ',').split(',', Qt::SkipEmptyParts)) {
        const QString t = p.section(':', 0, 0).trimmed();
        const int n = p.section(':', 1).trimmed().toInt();
        if (!t.isEmpty() && n > 0) c[t] = n;
    }
    return c;
}

QString propre(QString t)   // pas de séparateurs dans un champ texte
{
    return t.remove('|').remove(';').trimmed();
}

QString dtDv(double v) { return QLocale(QLocale::French).toString(v, 'f', 3); }

QString etatDe(const QString &texte)   // COMMANDE.A_FABRIQUER -> "A", "F" ou ""
{
    bool aFaire = false, enCours = false;
    for (const QString &partie : texte.split(';', Qt::SkipEmptyParts)) {
        const QString e = partie.section('|', 5, 5);
        if (e == "A" || e.isEmpty()) aFaire = true;
        else if (e == "F") enCours = true;
    }
    return aFaire ? QString("A") : enCours ? QString("F") : QString();
}

bool colonneExiste(const QString &table, const QString &colonne)
{
    QSqlQuery q;
    q.prepare("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = ? AND COLUMN_NAME = ?");
    q.addBindValue(table);
    q.addBindValue(colonne);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

} // namespace

#ifdef AVEC_COMMANDE   // devis -> commande -> fabrication : seulement avec le module Commande
// =============================================================================
//  LIGNES ET CALCULS
// =============================================================================
int LigneDevis::piecesParPaquet() const
{
    int n = 0;
    for (int v : composition) n += v;
    return n;
}

int ArticleAFabriquer::pieces() const
{
    int n = 0;
    for (int v : composition) n += v;
    return n * paquets;
}

double Devis::sousTotal() const
{
    double s = 0;
    for (const LigneDevis &l : lignes) s += l.montant();
    return s;
}

double Devis::montantRemise() const
{
    const double brut = sousTotal();
    const double r = remiseEnPourcent ? brut * qBound(0.0, remise, 100.0) / 100.0 : qBound(0.0, remise, brut);
    return qRound64(r * 1000.0) / 1000.0;   // au millime
}

double Devis::remisePourcent() const
{
    if (remiseEnPourcent) return qBound(0.0, remise, 100.0);
    const double brut = sousTotal();
    return brut > 0 ? qBound(0.0, montantRemise() * 100.0 / brut, 100.0) : 0.0;
}

double Devis::total() const
{
    return qRound64((sousTotal() - montantRemise()) * 1000.0) / 1000.0;
}

int Devis::totalPaquets() const
{
    int n = 0;
    for (const LigneDevis &l : lignes) n += l.paquets;
    return n;
}

int Devis::totalPieces() const
{
    int n = 0;
    for (const LigneDevis &l : lignes) n += l.paquets * l.piecesParPaquet();
    return n;
}

QString Devis::verifier() const
{
    if (idClient.isEmpty() && client.trimmed().isEmpty()) return "Choisissez le client du devis.";
    if (lignes.isEmpty()) return "Ajoutez au moins un article au devis.";
    for (const LigneDevis &l : lignes) {
        if (l.idProduit <= 0) return "Choisissez le produit de chaque ligne.";
        if (l.paquets <= 0) return QString("Indiquez le nombre de paquets de « %1 ».").arg(l.produit);
        if (l.piecesParPaquet() <= 0) return QString("Le paquet de « %1 » ne contient aucune pièce.").arg(l.produit);
    }
    if (remise < 0) return "La remise ne peut pas être négative.";
    if (remiseEnPourcent && remise > 100) return "La remise ne peut pas dépasser 100 %.";
    if (!remiseEnPourcent && remise > sousTotal() + 0.0005) return "La remise ne peut pas dépasser le sous-total.";
    static const QRegularExpression reMail("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$");
    if (!email.trimmed().isEmpty() && !reMail.match(email.trimmed()).hasMatch())
        return "L'adresse e-mail du client n'est pas valide.";
    if (dateLivraison.isValid() && date.isValid() && dateLivraison < date.date())
        return "La date de livraison souhaitée doit être après la date du devis.";
    if (texteLignes(lignes).size() > 4000) return "Trop d'articles dans un seul devis (faites-en deux).";
    return QString();
}

QString Devis::resumeArticles() const
{
    QStringList l;
    for (const LigneDevis &x : lignes)
        l << QString("%1 (%2) ×%3").arg(x.produit.isEmpty() ? QString("PRD-%1").arg(x.idProduit) : x.produit,
                                         x.couleurNom).arg(x.paquets);
    return l.join(", ");
}

// "idProduit|#CODE|nom|paquets|prix pièce|XS:2,S:2;..."
QString Devis::texteLignes(const QList<LigneDevis> &lignes)
{
    QStringList l;
    for (const LigneDevis &x : lignes)
        l << QStringList{QString::number(x.idProduit), x.couleurCode.toUpper(), propre(x.couleurNom),
                         QString::number(x.paquets), QString::number(x.prixPiece, 'f', 3), compoEnTexte(x.composition)}
                 .join('|');
    return l.join(';');
}

QList<LigneDevis> Devis::lireLignes(const QString &texte)
{
    QList<LigneDevis> lignes;
    for (const QString &partie : texte.split(';', Qt::SkipEmptyParts)) {
        const QStringList c = partie.split('|');
        if (c.size() < 6) continue;
        LigneDevis l;
        l.idProduit = c[0].toInt();
        l.couleurCode = c[1].trimmed();
        l.couleurNom = c[2].trimmed();
        l.paquets = c[3].toInt();
        l.prixPiece = c[4].toDouble();
        l.composition = lireCompo(c[5]);
        if (l.idProduit > 0) lignes << l;
    }
    return lignes;
}

// =============================================================================
//  BASE : table DEVIS + COMMANDE.A_FABRIQUER (créées toutes seules au démarrage)
// =============================================================================
bool Devis::preparerBase(QString *erreur)
{
    static bool fait = false;
    if (fait) return true;
    if (!QSqlDatabase::database().isOpen()) {
        if (erreur) *erreur = "Base non connectée.";
        return false;
    }
    fait = true;
    bool ok = true;
    QSqlQuery q;
    if (!q.exec("SELECT NUMERO FROM DEVIS WHERE 1 = 0")) {
        QSqlQuery c;
        ok = c.exec("CREATE TABLE DEVIS ("
                    " NUMERO         VARCHAR2(20)  CONSTRAINT PK_DEVIS PRIMARY KEY,"
                    " ID_CLIENT      VARCHAR2(10)  CONSTRAINT FK_DEVIS_CLIENT REFERENCES CLIENTS (ID) ON DELETE SET NULL,"
                    " CLIENT         VARCHAR2(150) NOT NULL,"
                    " EMAIL          VARCHAR2(100),"
                    " TEL            VARCHAR2(20),"
                    " ADRESSE        VARCHAR2(250),"
                    " DATE_DEVIS     DATE          DEFAULT SYSDATE NOT NULL,"
                    " VALIDITE       DATE,"
                    " DATE_LIVRAISON DATE,"
                    " LIGNES         VARCHAR2(4000) NOT NULL,"
                    " REMISE         NUMBER(12,3)  DEFAULT 0 NOT NULL,"
                    " REMISE_TYPE    VARCHAR2(2)   DEFAULT '%' NOT NULL,"
                    " TOTAL          NUMBER(12,3)  DEFAULT 0 NOT NULL,"
                    " NOTE           VARCHAR2(400),"
                    " STATUT         VARCHAR2(20)  DEFAULT 'Brouillon' NOT NULL,"
                    " CANAL          VARCHAR2(20),"
                    " DATE_REPONSE   DATE,"
                    " ID_COMMANDE    VARCHAR2(30),"
                    " CONSTRAINT CK_DEVIS_REMISE CHECK (REMISE >= 0),"
                    " CONSTRAINT CK_DEVIS_TYPE CHECK (REMISE_TYPE IN ('%', 'DT')),"
                    " CONSTRAINT CK_DEVIS_STATUT CHECK (STATUT IN ('Brouillon', UNISTR('Envoy\\00E9'),"
                    "   UNISTR('Confirm\\00E9'), UNISTR('Refus\\00E9'))))");
        if (!ok) {
            if (erreur) *erreur = c.lastError().text();
            qWarning("DEVIS : %s", qPrintable(c.lastError().text()));
        }
    }
    if (!colonneExiste("COMMANDE", "A_FABRIQUER")) {
        QSqlQuery c;
        if (!c.exec("ALTER TABLE COMMANDE ADD (A_FABRIQUER VARCHAR2(1000))")) {
            ok = false;
            if (erreur) *erreur = c.lastError().text();
            qWarning("COMMANDE.A_FABRIQUER : %s", qPrintable(c.lastError().text()));
        }
    }
    return ok;
}

QString Devis::prochainNumero()
{
    QSqlQuery q;
    int n = 1;
    if (q.exec("SELECT NVL(MAX(TO_NUMBER(SUBSTR(NUMERO, 4))), 0) + 1 FROM DEVIS "
               "WHERE REGEXP_LIKE(NUMERO, '^DV-[0-9]+$')") && q.next())
        n = q.value(0).toInt();
    n = qMax(n, QSettings("DarElSanaa", "Numeros").value("devis", 0).toInt() + 1);   // jamais le numéro d'un devis supprimé
    return QString("DV-%1").arg(n, 3, 10, QChar('0'));
}

// =============================================================================
//  CRUD
// =============================================================================
bool Devis::enregistrer(QString *erreur)
{
    const QString regle = verifier();
    if (!regle.isEmpty()) {
        if (erreur) *erreur = regle;
        return false;
    }
    if (statut == "Confirmé" || statut == "Refusé") {
        if (erreur) *erreur = QString("Ce devis est %1 : il ne peut plus être modifié.").arg(statut.toLower());
        return false;
    }
    if (!date.isValid()) date = QDateTime::currentDateTime();
    if (!validite.isValid()) validite = date.date().addDays(JOURS_VALIDITE);
    if (numero.isEmpty()) numero = prochainNumero();

    QSqlQuery existe;
    existe.prepare("SELECT STATUT FROM DEVIS WHERE NUMERO = ?");
    existe.addBindValue(numero);
    const bool dejaLa = existe.exec() && existe.next();
    if (dejaLa) {
        const QString s = existe.value(0).toString();
        if (s == "Confirmé" || s == "Refusé") {
            if (erreur) *erreur = QString("Le devis %1 est déjà %2.").arg(numero, s.toLower());
            return false;
        }
    }

    QSqlQuery q;
    if (dejaLa)
        q.prepare("UPDATE DEVIS SET ID_CLIENT = ?, CLIENT = ?, EMAIL = ?, TEL = ?, ADRESSE = ?, "
                  "DATE_DEVIS = TO_DATE(?, 'YYYY-MM-DD HH24:MI:SS'), VALIDITE = TO_DATE(?, 'YYYY-MM-DD'), "
                  "DATE_LIVRAISON = TO_DATE(?, 'YYYY-MM-DD'), LIGNES = ?, REMISE = ?, REMISE_TYPE = ?, TOTAL = ?, "
                  "NOTE = ?, STATUT = ? WHERE NUMERO = ?");
    else
        q.prepare("INSERT INTO DEVIS (ID_CLIENT, CLIENT, EMAIL, TEL, ADRESSE, DATE_DEVIS, VALIDITE, DATE_LIVRAISON, "
                  "LIGNES, REMISE, REMISE_TYPE, TOTAL, NOTE, STATUT, NUMERO) VALUES (?, ?, ?, ?, ?, "
                  "TO_DATE(?, 'YYYY-MM-DD HH24:MI:SS'), TO_DATE(?, 'YYYY-MM-DD'), TO_DATE(?, 'YYYY-MM-DD'), "
                  "?, ?, ?, ?, ?, ?, ?)");
    q.addBindValue(texteOuNullDv(idClient));
    q.addBindValue(client.trimmed().left(150));
    q.addBindValue(texteOuNullDv(email.left(100)));
    q.addBindValue(texteOuNullDv(tel.left(20)));
    q.addBindValue(texteOuNullDv(adresse.left(250)));
    q.addBindValue(date.toString("yyyy-MM-dd HH:mm:ss"));
    q.addBindValue(validite.toString("yyyy-MM-dd"));
    q.addBindValue(dateLivraison.isValid() ? QVariant(dateLivraison.toString("yyyy-MM-dd"))
                                           : QVariant(QMetaType::fromType<QString>()));
    q.addBindValue(texteLignes(lignes));
    q.addBindValue(remise);
    q.addBindValue(remiseEnPourcent ? QString("%") : QString("DT"));
    q.addBindValue(total());
    q.addBindValue(texteOuNullDv(note.left(400)));
    q.addBindValue(statut);
    q.addBindValue(numero);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}

namespace {
const char *const SELECT_DEVIS =
    "SELECT NUMERO, ID_CLIENT, CLIENT, EMAIL, TEL, ADRESSE, TO_CHAR(DATE_DEVIS, 'YYYY-MM-DD HH24:MI:SS'), "
    "VALIDITE, DATE_LIVRAISON, LIGNES, REMISE, REMISE_TYPE, NOTE, STATUT, CANAL, "
    "TO_CHAR(DATE_REPONSE, 'YYYY-MM-DD HH24:MI:SS'), ID_COMMANDE FROM DEVIS";

Devis lireDevis(const QSqlQuery &q)
{
    Devis d;
    d.numero = q.value(0).toString();
    d.idClient = q.value(1).toString();
    d.client = q.value(2).toString();
    d.email = q.value(3).toString();
    d.tel = q.value(4).toString();
    d.adresse = q.value(5).toString();
    d.date = QDateTime::fromString(q.value(6).toString(), "yyyy-MM-dd HH:mm:ss");
    d.validite = q.value(7).toDate();
    d.dateLivraison = q.value(8).toDate();
    d.lignes = Devis::lireLignes(q.value(9).toString());
    d.remise = q.value(10).toDouble();
    d.remiseEnPourcent = q.value(11).toString() != "DT";
    d.note = q.value(12).toString();
    d.statut = q.value(13).toString();
    d.canal = q.value(14).toString();
    d.dateReponse = QDateTime::fromString(q.value(15).toString(), "yyyy-MM-dd HH:mm:ss");
    d.idCommande = q.value(16).toString();
    return d;
}
} // namespace

bool Devis::charger(const QString &num)
{
    QSqlQuery q;
    q.prepare(QString(SELECT_DEVIS) + " WHERE NUMERO = ?");
    q.addBindValue(num);
    if (!q.exec() || !q.next()) return false;
    *this = lireDevis(q);
    completerLignes();
    return true;
}

QList<Devis> Devis::lister()
{
    QList<Devis> liste;
    QSqlQuery q;
    if (!q.exec(QString(SELECT_DEVIS) + " ORDER BY DATE_DEVIS DESC, NUMERO DESC")) return liste;
    QHash<int, Produit> cache;
    while (q.next()) {
        Devis d = lireDevis(q);
        for (LigneDevis &l : d.lignes) {
            if (!cache.contains(l.idProduit)) {
                Produit p;
                p.charger(l.idProduit);
                cache.insert(l.idProduit, p);
            }
            l.produit = cache[l.idProduit].nom();
        }
        liste << d;
    }
    return liste;
}

bool Devis::supprimer(const QString &num, QString *erreur)
{
    Devis d;
    if (!d.charger(num)) {
        if (erreur) *erreur = "Devis introuvable.";
        return false;
    }
    if (d.statut == "Confirmé") {
        if (erreur) *erreur = QString("Le devis %1 est devenu la commande %2 : il reste dans l'historique.")
                                  .arg(num, d.idCommande);
        return false;
    }
    QSettings s("DarElSanaa", "Numeros");
    s.setValue("devis", qMax(s.value("devis", 0).toInt(), num.mid(3).toInt()));
    QSqlQuery q;
    q.prepare("DELETE FROM DEVIS WHERE NUMERO = ?");
    q.addBindValue(num);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}

void Devis::completerLignes()
{
    QHash<int, Produit> cache;
    for (LigneDevis &l : lignes) {
        if (!cache.contains(l.idProduit)) {
            Produit p;
            p.charger(l.idProduit);
            cache.insert(l.idProduit, p);
        }
        const Produit &p = cache[l.idProduit];
        if (p.id() == 0) {
            l.produit = QString("Produit supprimé (PRD-%1)").arg(l.idProduit);
            continue;
        }
        l.produit = p.nom();
        l.categorie = p.categorie();
        l.matiere = p.matiere();
        l.typeTissu = p.typeTissu();
        l.saison = p.saison();
        l.image = p.image();
        l.stock = p.stockCouleur(l.couleurCode).paquets;
    }
}

// =============================================================================
//  CLIENTS
// =============================================================================
QList<ClientDevis> Devis::clients()
{
    QList<ClientDevis> liste;
    QSqlQuery q;
    if (q.exec("SELECT ID, NOM, EMAIL, TEL, VILLE FROM CLIENTS ORDER BY NOM"))
        while (q.next())
            liste << ClientDevis{q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                                 q.value(3).toString(), q.value(4).toString()};
    return liste;
}

ClientDevis Devis::infosClient(const QString &id)
{
    QSqlQuery q;
    q.prepare("SELECT ID, NOM, EMAIL, TEL, VILLE FROM CLIENTS WHERE ID = ?");
    q.addBindValue(id);
    if (q.exec() && q.next())
        return ClientDevis{q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                           q.value(3).toString(), q.value(4).toString()};
    return ClientDevis();
}

// =============================================================================
//  RÉPONSE DU CLIENT
// =============================================================================
bool Devis::marquerEnvoye(const QString &num)
{
    QSqlQuery q;
    q.prepare("UPDATE DEVIS SET STATUT = ? WHERE NUMERO = ? AND STATUT = 'Brouillon'");
    q.addBindValue(QString("Envoyé"));
    q.addBindValue(num);
    return q.exec();
}

bool Devis::refuser(const QString &num, const QString &canalReponse, QString *erreur)
{
    Devis d;
    if (!d.charger(num)) {
        if (erreur) *erreur = "Devis introuvable.";
        return false;
    }
    if (d.statut == "Confirmé") {
        if (erreur) *erreur = QString("Ce devis est déjà confirmé (commande %1).").arg(d.idCommande);
        return false;
    }
    if (d.statut == "Refusé") return true;
    QSqlQuery q;
    q.prepare("UPDATE DEVIS SET STATUT = ?, CANAL = ?, DATE_REPONSE = SYSDATE WHERE NUMERO = ?");
    q.addBindValue(QString("Refusé"));
    q.addBindValue(canalReponse.left(20));
    q.addBindValue(num);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}

QString Devis::devisDeCommande(const QString &idCommande)
{
    QSqlQuery q;
    q.prepare("SELECT NUMERO FROM DEVIS WHERE ID_COMMANDE = ?");
    q.addBindValue(idCommande);
    return q.exec() && q.next() ? q.value(0).toString() : QString();
}

// Le devis devient une commande.
//  1) stock de chaque couleur : ce qui est en stock est pris, ce qui manque est « à fabriquer »
//  2) la commande est créée (Commande::ajouter) : client, articles, remise du devis, adresse, livreur
//  3) le stock de chaque couleur est corrigé (la commande ne connaît que le total du produit)
bool Devis::confirmer(const QString &num, const QString &canalReponse, QString *idCommandeCree, QString *erreur)
{
    Devis d;
    if (!d.charger(num)) {
        if (erreur) *erreur = "Devis introuvable.";
        return false;
    }
    if (d.statut == "Confirmé") {                       // déjà fait (double clic sur le lien...)
        if (idCommandeCree) *idCommandeCree = d.idCommande;
        return true;
    }
    if (d.statut == "Refusé") {
        if (erreur) *erreur = "Ce devis a été refusé : faites un nouveau devis.";
        return false;
    }
    if (d.lignes.isEmpty()) {
        if (erreur) *erreur = "Ce devis n'a aucun article.";
        return false;
    }
    if (d.expire() && canalReponse == "Lien") {        // la boutique peut encore confirmer par téléphone
        if (erreur) *erreur = QString("Ce devis n'est plus valable depuis le %1 : contactez Dar el San3aa.")
                                  .arg(d.validite.toString("dd/MM/yyyy"));
        return false;
    }

    // ---- 1) stock couleur par couleur ----
    QHash<int, Produit> produits;
    QMap<int, QMap<QString, int>> dispo;               // produit -> couleur ("" = stock commun) -> paquets
    for (const LigneDevis &l : d.lignes) {
        if (produits.contains(l.idProduit)) continue;
        Produit p;
        if (!p.charger(l.idProduit)) {
            if (erreur) *erreur = QString("Le produit PRD-%1 n'existe plus.").arg(l.idProduit);
            return false;
        }
        produits.insert(l.idProduit, p);
        QMap<QString, int> m;
        if (p.stockParCouleur())
            for (const Produit::StockCouleur &s : p.stocksCouleurs()) m[s.code.toUpper()] = s.paquets;
        else
            m[QString()] = p.stockPaquets();
        dispo[l.idProduit] = m;
    }
    QList<ArticleAFabriquer> manques;
    QMap<int, int> manqueParProduit;
    QMap<int, QMap<QString, int>> prisParCouleur;      // pour corriger STOCK_COULEURS
    for (const LigneDevis &l : d.lignes) {
        const Produit &p = produits[l.idProduit];
        const QString cle = p.stockParCouleur() ? l.couleurCode.toUpper() : QString();
        int &enStock = dispo[l.idProduit][cle];
        const int pris = qMin(enStock, l.paquets);
        enStock -= pris;
        prisParCouleur[l.idProduit][cle] += pris;
        const int manque = l.paquets - pris;
        if (manque > 0) {
            ArticleAFabriquer a;
            a.idProduit = l.idProduit;
            a.produit = l.produit;
            a.couleurNom = l.couleurNom;
            a.couleurCode = l.couleurCode.toUpper();
            a.paquets = manque;
            a.composition = l.composition;
            manques << a;
            manqueParProduit[l.idProduit] += manque;
        }
    }

    // ---- 2) la commande (une ligne par produit : CONTENIR a une ligne par produit) ----
    Commande c;
    c.setId(Commande::prochainNumero());
    c.setClient(d.idClient, d.client);
    c.setDate(QDate::currentDate());
    c.setStatut("Préparation");
    c.setPaiement("En attente");
    QVector<LigneCommande> lignes;
    QMap<int, int> index;
    for (const LigneDevis &l : d.lignes) {
        if (!index.contains(l.idProduit)) {
            LigneCommande lc;
            lc.idProduit = l.idProduit;
            lc.nom = l.produit;
            lc.composition = l.composition;
            index[l.idProduit] = lignes.size();
            lignes << lc;
        }
        LigneCommande &lc = lignes[index[l.idProduit]];
        const double montantAvant = lc.prix * lc.quantite;
        lc.quantite += l.paquets;
        lc.prix = (montantAvant + l.montant()) / lc.quantite;   // prix moyen d'un paquet (couleurs au prix différent)
    }
    c.setLignes(lignes);
    c.setRemiseImposee(qRound(d.remisePourcent() * 100.0) / 100.0);   // la remise du devis (NUMBER(5,2))
    QString adresse = d.adresse.trimmed();
    if (adresse.isEmpty()) adresse = infosClient(d.idClient).ville.trimmed();
    if (adresse.isEmpty()) adresse = "À préciser";
    QDate livraison = d.dateLivraison;
    const QDate auPlusTot = QDate::currentDate().addDays(manques.isEmpty() ? 2 : 7);   // fabrication : une semaine
    if (!livraison.isValid() || livraison < QDate::currentDate()) livraison = auPlusTot;
    const LivreurPropose livreur = Commande::livreurAutomatique(adresse, livraison);
    c.setLivraison(adresse, livreur.id, livreur.nom, livraison, "Planifiée");

    // le devis est pris AVANT de créer la commande : deux clics ne font jamais deux commandes
    const QString statutAvant = d.statut;
    auto changerStatutDevis = [&num](const QString &de, const QString &vers) {
        QSqlQuery q;
        q.prepare("UPDATE DEVIS SET STATUT = ? WHERE NUMERO = ? AND STATUT = ?");
        q.addBindValue(vers);
        q.addBindValue(num);
        q.addBindValue(de);
        return q.exec() && q.numRowsAffected() > 0;
    };
    if (!changerStatutDevis(statutAvant, "Confirmé")) {
        if (erreur) *erreur = "Le devis vient d'être modifié ou confirmé ailleurs : ouvrez-le de nouveau.";
        return false;
    }

    // les paquets qui manquent sont réservés d'avance : la commande peut les « retirer » sans stock négatif
    auto changerQuantite = [](int idProduit, int delta) {
        QSqlQuery q;
        q.prepare("UPDATE PRODUIT SET QUANTITE = GREATEST(QUANTITE + ?, 0) WHERE ID_PRODUIT = ?");
        q.addBindValue(delta);
        q.addBindValue(idProduit);
        return q.exec();
    };
    for (auto it = manqueParProduit.cbegin(); it != manqueParProduit.cend(); ++it) changerQuantite(it.key(), it.value());
    QString err;
    if (!c.ajouter(&err)) {
        for (auto it = manqueParProduit.cbegin(); it != manqueParProduit.cend(); ++it) changerQuantite(it.key(), -it.value());
        changerStatutDevis("Confirmé", statutAvant);
        if (erreur) *erreur = "La commande n'a pas pu être créée : " + err;
        return false;
    }
    const QString idCmd = c.getId();

    // ---- 3) stock de chaque couleur : on retire ce qui a été pris dans CETTE couleur ----
    for (auto it = produits.cbegin(); it != produits.cend(); ++it) {
        const Produit &avant = it.value();
        if (!avant.stockParCouleur()) continue;
        QList<Produit::StockCouleur> stocks = avant.stocksCouleurs();
        for (Produit::StockCouleur &s : stocks)
            s.paquets = qMax(0, s.paquets - prisParCouleur[it.key()].value(s.code.toUpper()));
        Produit apres;
        if (!apres.charger(it.key())) continue;
        int total = 0;
        for (const Produit::StockCouleur &s : stocks) total += s.paquets;
        if (total == apres.stockPaquets()) {
            apres.setStocksCouleurs(stocks);
            apres.modifier();
        }
    }

    // ---- 4) ce qui manque : à fabriquer ; le devis est confirmé ----
    if (!manques.isEmpty() && !Fabrication::enregistrer(idCmd, manques))
        Commande::journaliser(idCmd, "Fabrication", "Liste à fabriquer non enregistrée : " + Fabrication::resume(manques));
    QSqlQuery q;
    q.prepare("UPDATE DEVIS SET STATUT = ?, CANAL = ?, DATE_REPONSE = SYSDATE, ID_COMMANDE = ? WHERE NUMERO = ?");
    q.addBindValue(QString("Confirmé"));
    q.addBindValue(canalReponse.left(20));
    q.addBindValue(idCmd);
    q.addBindValue(num);
    if (!q.exec()) Commande::journaliser(idCmd, "Devis", "Le lien avec le devis " + num + " n'a pas pu être enregistré");

    const QString par = canalReponse == "Lien" ? QString("par le client (lien de l'e-mail)")
                                               : QString("par %1").arg(canalReponse.toLower());
    Commande::journaliser(idCmd, "Devis", QString("Commande créée à partir du devis %1, confirmé %2").arg(num, par));
    if (manques.isEmpty())
        Commande::journaliser(idCmd, "Stock", "Stock vérifié : tous les paquets sont en stock (bon de livraison prêt)");
    else
        Commande::journaliser(idCmd, "Stock", "Stock insuffisant : " + Fabrication::resume(manques) + " à fabriquer");
    if (idCommandeCree) *idCommandeCree = idCmd;
    return true;
}

// =============================================================================
//  VENTES : un devis et / ou sa commande, et l'étape atteinte
// =============================================================================
QList<Vente> Devis::ventes()
{
    const QLocale fr(QLocale::French);
    struct Cmd { QString idClient, client, statut, paiement, aFabriquer; QDate date; double montant = 0, remise = 0; };
    QMap<QString, Cmd> commandes;
    QSqlQuery q;
    if (q.exec("SELECT ID, ID_CLIENT, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, MONTANT, NVL(REMISE, 0), A_FABRIQUER FROM COMMANDE"))
        while (q.next())
            commandes.insert(q.value(0).toString(),
                             Cmd{q.value(1).toString(), q.value(2).toString(), q.value(4).toString(), q.value(5).toString(),
                                 q.value(8).toString(), q.value(3).toDate(), q.value(6).toDouble(), q.value(7).toDouble()});
    auto etatFabrication = [](const QString &texte) {
        if (texte.trimmed().isEmpty()) return QString();
        const QString e = etatDe(texte);
        return e.isEmpty() ? QString("P") : e;
    };
    auto remplirCommande = [&](Vente &v) {
        const Cmd c = commandes.value(v.idCommande);
        v.statutCommande = c.statut;
        v.paiement = c.paiement;
        v.dateCommande = c.date;
        v.fabrication = c.statut == "Annulée" ? QString() : etatFabrication(c.aFabriquer);
        if (v.client.isEmpty()) v.client = c.client;
        if (v.idClient.isEmpty()) v.idClient = c.idClient;
    };

    QList<Vente> liste;
    QSet<QString> vues;
    for (const Devis &d : lister()) {
        Vente v;
        v.devis = d.numero;
        v.statutDevis = d.statutAffiche();
        v.canal = d.canal;
        v.dateDevis = d.date;
        v.idClient = d.idClient;
        v.client = d.client;
        v.brut = d.sousTotal();
        v.montantRemise = d.montantRemise();
        v.total = d.total();
        if (v.montantRemise > 0)
            v.remise = d.remiseEnPourcent ? fr.toString(d.remise, 'f', d.remise == qRound(d.remise) ? 0 : 2) + " %"
                                          : fr.toString(d.remise, 'f', 3) + " DT";
        for (const LigneDevis &l : d.lignes)
            v.calcul << QString("%1 (%2) : %3 × %4 = %5 DT").arg(l.produit, l.couleurNom).arg(l.paquets)
                            .arg(dtDv(l.prixPaquet()), dtDv(l.montant()));
        if (!d.idCommande.isEmpty() && commandes.contains(d.idCommande)) {
            v.idCommande = d.idCommande;
            remplirCommande(v);
            vues.insert(d.idCommande);
        }
        liste << v;
    }
    for (auto it = commandes.cbegin(); it != commandes.cend(); ++it) {   // commandes passées sans devis
        if (vues.contains(it.key())) continue;
        Vente v;
        v.idCommande = it.key();
        remplirCommande(v);
        v.total = it->montant;
        v.brut = it->remise > 0 && it->remise < 100 ? qRound64(it->montant * 100.0 / (100.0 - it->remise) * 1000.0) / 1000.0
                                                    : it->montant;
        v.montantRemise = v.brut - v.total;
        if (it->remise > 0) v.remise = fr.toString(it->remise, 'f', it->remise == qRound(it->remise) ? 0 : 2) + " %";
        liste << v;
    }
    std::stable_sort(liste.begin(), liste.end(), [](const Vente &a, const Vente &b) {
        return a.date() != b.date() ? a.date() > b.date() : a.idCommande > b.idCommande;
    });
    return liste;
}

// =============================================================================
//  PAGE WEB DU DEVIS (lien de l'e-mail) : le client confirme ou refuse sur son téléphone
// =============================================================================
QString Devis::pageWeb(const Devis &d, const QString &lienAction, const QString &message)
{
    const QLocale fr(QLocale::French);
    QString lignesHtml;
    for (const LigneDevis &l : d.lignes) {
        const QString pastille = l.couleurCode.compare("#FFFDF8", Qt::CaseInsensitive) == 0 ? "#E4EFEA" : l.couleurCode;
        lignesHtml += QString("<div class='ligne'><div><b>%1</b><br><span class='gris'><span style='color:%2'>●</span> "
                              "%3 · %4 pièces / paquet</span></div><div class='droite'>%5 × %6 DT<br><b>%7 DT</b></div></div>")
                          .arg(l.produit.toHtmlEscaped(), pastille, l.couleurNom.toHtmlEscaped())
                          .arg(l.piecesParPaquet()).arg(l.paquets).arg(dtDv(l.prixPaquet()), dtDv(l.montant()));
    }
    QString remiseHtml;
    if (d.montantRemise() > 0)
        remiseHtml = QString("<div class='tot'><span>Remise%1</span><span class='vert'>− %2 DT</span></div>")
                         .arg(d.remiseEnPourcent ? QString(" (%1 %)").arg(fr.toString(d.remise, 'f', d.remise == qRound(d.remise) ? 0 : 2))
                                                 : QString(),
                              dtDv(d.montantRemise()));

    QString etat;
    if (d.statut == "Confirmé")
        etat = QString("<div class='ok'><svg width='18' height='18' viewBox='0 0 24 24' style='vertical-align:-3px;margin-right:8px'><path d='M4 12.5l5 5L20 6.5' fill='none' stroke='currentColor' stroke-width='3' stroke-linecap='round' stroke-linejoin='round'/></svg>Devis confirmé%1. Merci ! Votre commande <b>%2</b> est en préparation.</div>")
                   .arg(d.dateReponse.isValid() ? " le " + d.dateReponse.toString("dd/MM/yyyy à HH:mm") : QString(),
                        d.idCommande.toHtmlEscaped());
    else if (d.statut == "Refusé")
        etat = "<div class='non'>Ce devis a été refusé. Contactez-nous si vous changez d'avis.</div>";
    else if (d.expire())
        etat = QString("<div class='non'>Ce devis n'est plus valable depuis le %1. Contactez-nous pour un nouveau devis.</div>")
                   .arg(d.validite.toString("dd/MM/yyyy"));
    else
        etat = QString("<p>Valable jusqu'au <b>%1</b>. Confirmez pour lancer la commande :</p>"
                       "<button class='b oui' onclick=\"rep('confirmer')\"><svg width='18' height='18' viewBox='0 0 24 24' style='vertical-align:-3px;margin-right:8px'><path d='M4 12.5l5 5L20 6.5' fill='none' stroke='currentColor' stroke-width='3' stroke-linecap='round' stroke-linejoin='round'/></svg>Confirmer la commande</button>"
                       "<button class='b non2' onclick=\"rep('refuser')\"><svg width='16' height='16' viewBox='0 0 24 24' style='vertical-align:-2px;margin-right:8px'><path d='M6 6l12 12M18 6L6 18' fill='none' stroke='currentColor' stroke-width='3' stroke-linecap='round'/></svg>Refuser le devis</button>"
                       "<p class='gris'>Vous pouvez aussi répondre à l'e-mail ou nous appeler.</p>")
                   .arg(d.validite.toString("dd/MM/yyyy"));

    return QString(
        "<!doctype html><html lang='fr'><head><meta charset='utf-8'>"
        "<meta name='viewport' content='width=device-width,initial-scale=1'><title>Devis %1</title><style>"
        "body{margin:0;font-family:'DS Manrope','Segoe UI',Roboto,Arial,sans-serif;background:#FAF6EF;color:#16363A}"
        "header{background:linear-gradient(90deg,#0F6F74,#13878A);color:#fff;padding:20px 18px;border-bottom:5px solid #E2712B}"
        "h1{margin:0;font-family:'DS Playfair',Georgia,serif;font-size:22px}main{padding:16px;max-width:620px;margin:auto}"
        ".carte{background:#fff;border:1px solid #EAE2D5;border-radius:14px;padding:14px 16px;margin-bottom:14px}"
        ".ligne{display:flex;justify-content:space-between;gap:10px;padding:10px 0;border-bottom:1px solid #EAE2D5}"
        ".droite{text-align:right;white-space:nowrap}.gris{color:#4B6461;font-size:14px}.vert{color:#13878A;font-weight:bold}"
        ".tot{display:flex;justify-content:space-between;padding:6px 0}"
        ".grand{background:#0F6F74;color:#fff;border-radius:12px;padding:14px 16px;display:flex;justify-content:space-between;"
        "font-size:20px;font-weight:bold;margin-top:8px}"
        ".b{display:block;width:100%;border:0;border-radius:12px;padding:15px;font-size:17px;font-weight:bold;margin:10px 0;cursor:pointer}"
        ".oui{background:#13878A;color:#fff}.non2{background:#fff;color:#B4432F;border:2px solid #B4432F}"
        ".ok{background:#E2EEE4;border-radius:12px;padding:14px;color:#3F7A58}"
        ".non{background:#F6E1DA;border-radius:12px;padding:14px;color:#B4432F}"
        ".msg{background:#FBEADB;border-left:4px solid #E2712B;padding:12px;border-radius:8px;margin-bottom:14px}"
        "</style></head><body><header><h1>DAR EL SAN3AA</h1>Devis %1 · %2</header><main>%3"
        "<div class='carte'><b>%4</b><br><span class='gris'>%5</span></div>"
        "<div class='carte'>%6<div class='tot'><span>Total avant remise (%7 paquet(s))</span><span>%8 DT</span></div>%9"
        "<div class='grand'><span>Total après remise</span><span>%10 DT</span></div></div>"
        "<div class='carte'>%11</div></main>"
        "<script>function rep(a){if(a=='refuser'&&!confirm('Refuser ce devis ?'))return;"
        "document.querySelectorAll('.b').forEach(function(b){b.disabled=true});"
        "fetch('%12/'+a,{method:'POST',body:a}).then(function(r){return r.text()}).then(function(t){"
        "if(t=='OK')location.href='%12?ok='+a;else{alert(t);location.reload()}})"
        ".catch(function(){alert('Connexion impossible, réessayez.');location.reload()})}</script>"
        "</body></html>")
        .arg(d.numero.toHtmlEscaped(), d.date.toString("dd/MM/yyyy HH:mm"),
             message.isEmpty() ? QString() : "<div class='msg'>" + message + "</div>",
             d.client.toHtmlEscaped(),
             QStringList{d.email, d.tel, d.adresse}.filter(QRegularExpression("\\S")).join(" · ").toHtmlEscaped(),
             lignesHtml)
        .arg(d.totalPaquets())
        .arg(dtDv(d.sousTotal()), remiseHtml, dtDv(d.total()), etat, lienAction);
}

// =============================================================================
//  FABRICATION (COMMANDE.A_FABRIQUER)
//    « idProduit|#CODE|nom|paquets|XS:2,S:2|état|idDemande;... »   état : A, F, P
// =============================================================================
QList<ArticleAFabriquer> Fabrication::articles(const QString &idCommande)
{
    QList<ArticleAFabriquer> liste;
    QSqlQuery q;
    q.prepare("SELECT A_FABRIQUER FROM COMMANDE WHERE ID = ?");
    q.addBindValue(idCommande);
    if (!q.exec() || !q.next()) return liste;
    QHash<int, QString> noms;
    for (const QString &partie : q.value(0).toString().split(';', Qt::SkipEmptyParts)) {
        const QStringList c = partie.split('|');
        if (c.size() < 6) continue;
        ArticleAFabriquer a;
        a.idProduit = c[0].toInt();
        a.couleurCode = c[1];
        a.couleurNom = c[2];
        a.paquets = c[3].toInt();
        a.composition = lireCompo(c[4]);
        a.etat = c[5].isEmpty() ? QString("A") : c[5];
        a.idDemande = c.value(6).toInt();
        if (!noms.contains(a.idProduit)) {
            Produit p;
            noms[a.idProduit] = p.charger(a.idProduit) ? p.nom() : QString("PRD-%1").arg(a.idProduit);
        }
        a.produit = noms[a.idProduit];
        if (a.idProduit > 0 && a.paquets > 0) liste << a;
    }
    return liste;
}

bool Fabrication::enregistrer(const QString &idCommande, const QList<ArticleAFabriquer> &articles)
{
    QStringList l;
    for (const ArticleAFabriquer &a : articles)
        l << QStringList{QString::number(a.idProduit), a.couleurCode.toUpper(), propre(a.couleurNom),
                         QString::number(a.paquets), compoEnTexte(a.composition), a.etat,
                         QString::number(a.idDemande)}.join('|');
    return enregistrerTexte(idCommande, l.join(';'));
}

QString Fabrication::texte(const QString &idCommande)
{
    QSqlQuery q;
    q.prepare("SELECT A_FABRIQUER FROM COMMANDE WHERE ID = ?");
    q.addBindValue(idCommande);
    return q.exec() && q.next() ? q.value(0).toString() : QString();
}

// Jamais coupé : la colonne est agrandie (sans toucher aux données) la première fois qu'une liste dépasse 1000 caractères
void Fabrication::preparerColonne(const QString &texte)
{
    static bool agrandie = false;
    if (agrandie || texte.toUtf8().size() <= 1000) return;
    QSqlQuery a;
    if (a.exec("SELECT DATA_LENGTH FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'COMMANDE' AND COLUMN_NAME = 'A_FABRIQUER'")
        && a.next() && a.value(0).toInt() >= 4000) {
        agrandie = true;
        return;
    }
    a.finish();
    agrandie = a.exec("ALTER TABLE COMMANDE MODIFY (A_FABRIQUER VARCHAR2(4000))");
}

bool Fabrication::enregistrerTexte(const QString &idCommande, const QString &texte)
{
    preparerColonne(texte);
    QSqlQuery q;
    q.prepare("UPDATE COMMANDE SET A_FABRIQUER = ? WHERE ID = ?");
    q.addBindValue(texteOuNullDv(texte));
    q.addBindValue(idCommande);
    return q.exec();
}

QString Fabrication::etat(const QString &idCommande)
{
    QSqlQuery q;
    q.prepare("SELECT A_FABRIQUER FROM COMMANDE WHERE ID = ?");
    q.addBindValue(idCommande);
    if (!q.exec() || !q.next()) return QString();
    return etatDe(q.value(0).toString());
}

QMap<QString, QString> Fabrication::etats()
{
    QMap<QString, QString> m;
    QSqlQuery q;
    if (q.exec("SELECT ID, A_FABRIQUER FROM COMMANDE WHERE A_FABRIQUER IS NOT NULL AND STATUT <> UNISTR('Annul\\00E9e')"))
        while (q.next()) {
            const QString e = etatDe(q.value(1).toString());
            if (!e.isEmpty()) m[q.value(0).toString()] = e;
        }
    return m;
}

QString Fabrication::resume(const QList<ArticleAFabriquer> &articles, bool seulementAFaire)
{
    QStringList l;
    for (const ArticleAFabriquer &a : articles)
        if (!seulementAFaire || a.etat != "P")
            l << QString("%1 paquet(s) %2 (%3)").arg(a.paquets).arg(a.produit, a.couleurNom);
    return l.join(", ");
}

// « Fabriquer » (sans module Atelier) : la production est faite par la boutique elle-même.
// Les paquets qui manquaient (réservés d'avance) sont marqués « fabriqués » : ils sont dans la commande,
// et le bon de livraison peut être imprimé.
bool Fabrication::lancer(const QString &idCommande, QString *erreur)
{
    Commande c;
    if (!c.chercher(idCommande)) {
        if (erreur) *erreur = "Commande introuvable.";
        return false;
    }
    if (c.getStatut() != "Préparation") {
        if (erreur) *erreur = QString("La commande %1 est « %2 » : il n'y a plus rien à fabriquer.").arg(idCommande, c.getStatut());
        return false;
    }
    QList<ArticleAFabriquer> liste = articles(idCommande);
    QList<ArticleAFabriquer> faits;
    for (ArticleAFabriquer &a : liste) {
        if (a.etat == "P") continue;               // "A" à fabriquer, "F" ancien ordre envoyé à l'atelier
        a.etat = "P";
        faits << a;
    }
    if (faits.isEmpty()) {
        if (erreur) *erreur = "Rien à fabriquer pour cette commande.";
        return false;
    }
    enregistrer(idCommande, liste);
    Commande::journaliser(idCommande, "Fabrication", QString("Fabriqué par la boutique : %1").arg(resume(faits, false)));
    Commande::journaliser(idCommande, "Stock", "Commande complète : le bon de livraison peut être imprimé");
    return true;
}

void Fabrication::retirerStockAvance(const QList<ArticleAFabriquer> &articles)
{
    for (const ArticleAFabriquer &a : articles) {
        if (a.etat == "P") continue;                    // fabriqués : ces paquets existent vraiment
        QSqlQuery q;
        q.prepare("UPDATE PRODUIT SET QUANTITE = GREATEST(QUANTITE - ?, 0) WHERE ID_PRODUIT = ?");
        q.addBindValue(a.paquets);
        q.addBindValue(a.idProduit);
        q.exec();
    }
}

void Fabrication::commandeAnnulee(const QString &idCommande)
{
    const QList<ArticleAFabriquer> liste = articles(idCommande);
    if (liste.isEmpty()) return;
    retirerStockAvance(liste);
    QSqlQuery q;
    q.prepare("UPDATE COMMANDE SET A_FABRIQUER = NULL WHERE ID = ?");
    q.addBindValue(idCommande);
    q.exec();
    bool enCours = false;
    for (const ArticleAFabriquer &a : liste) enCours = enCours || a.etat == "F";
    Commande::journaliser(idCommande, "Atelier", enCours
        ? QString("Fabrication arrêtée pour cette commande : les ordres déjà à l'atelier rempliront le stock")
        : QString("Plus rien à fabriquer pour cette commande"));
}
#endif // AVEC_COMMANDE

// =============================================================================
//  Entrée en stock (Arduino) : balance + capteur de couleur, partie MÉTIER
// =============================================================================
const QStringList EntreeStock::COULEURS = {"ROUGE", "BLEU", "VERT", "JAUNE"};

// Poids d'une pièce proposé pour chaque étiquette (modifiable dans la fenêtre « Balance »)
double EntreeStock::poidsParDefaut(const QString &couleur)
{
    if (couleur == "ROUGE") return 500.0;
    if (couleur == "BLEU") return 250.0;
    return POIDS_DEFAUT;
}

// Ports d'un AUTRE Arduino (chrono de production, lecteur RFID) : la balance ne les reprend pas
static QStringList s_pasBalance;
static bool s_choixAuto = true;   // port trouvé tout seul (pas choisi dans la liste)

EntreeStock::EntreeStock(QObject *parent)
    : QObject(parent)
    , m_port(new QSerialPort(this))
{
    connect(m_port, &QSerialPort::readyRead, this, &EntreeStock::lire);
    connect(m_port, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError e) {
        if (e == QSerialPort::ResourceError) {      // câble USB débranché
            m_erreur = "Arduino débranché";
            s_pasBalance.removeAll(m_port->portName());   // il sera peut-être rebranché autrement
            m_port->close();
            emit etatChange(false, m_erreur);
        }
    });
}

EntreeStock::~EntreeStock()
{
    deconnecter();
}

// =============================================================================
//  Liaison série
// =============================================================================
static bool ressembleArduino(const QSerialPortInfo &info)
{
    const QString d = (info.description() + " " + info.manufacturer()).toLower();
    return info.vendorIdentifier() == 0x2341 || info.vendorIdentifier() == 0x2A03   // Arduino
           || info.vendorIdentifier() == 0x1A86                                       // CH340 (clones)
           || d.contains("arduino") || d.contains("ch340") || d.contains("usb-serial");
}

QStringList EntreeStock::portsDisponibles()
{
    QStringList ports;
    for (const QSerialPortInfo &info : QSerialPortInfo::availablePorts()) {
        QString texte = info.portName();
        if (!info.description().isEmpty())
            texte += " (" + info.description() + ")";
        ports << texte;
    }
    return ports;
}

bool EntreeStock::connecter(const QString &port)
{
    deconnecter();
    QString nom = port.section(' ', 0, 0);      // "COM3 (Arduino Uno)" -> "COM3"
    s_choixAuto = nom.isEmpty();
    if (nom.isEmpty()) {
        const auto infos = QSerialPortInfo::availablePorts();
        for (const QSerialPortInfo &info : infos)   // (le port du lecteur RFID est laissé de côté)
            if (ressembleArduino(info) && !PointageRfid::portReserve(info.portName())
                && !s_pasBalance.contains(info.portName())) { nom = info.portName(); break; }
        if (nom.isEmpty() && infos.size() == 1 && !PointageRfid::portReserve(infos.first().portName())
            && !s_pasBalance.contains(infos.first().portName()))
            nom = infos.first().portName();
    }
    if (nom.isEmpty()) {
        m_erreur = "Aucun Arduino trouvé (câble USB branché ?)";
        emit etatChange(false, m_erreur);
        return false;
    }

    m_port->setPortName(nom);
    m_port->setBaudRate(QSerialPort::Baud9600);
    m_port->setDataBits(QSerialPort::Data8);
    m_port->setParity(QSerialPort::NoParity);
    m_port->setStopBits(QSerialPort::OneStop);
    m_port->setFlowControl(QSerialPort::NoFlowControl);
    if (!m_port->open(QIODevice::ReadWrite)) {
        m_erreur = QString("%1 occupé ou introuvable (fermez le moniteur série de l'IDE Arduino)").arg(nom);
        emit etatChange(false, m_erreur);
        return false;
    }
    m_tampon.clear();
    m_erreur.clear();
    emit etatChange(true, QString("Arduino connecté sur %1").arg(nom));
    // zéro de la balance (plateau vide) : après le redémarrage éventuel de l'Arduino
    QTimer::singleShot(3000, this, [this]() { envoyer("TARE"); });
    return true;
}

void EntreeStock::deconnecter()
{
    if (m_port && m_port->isOpen()) {
        m_port->close();
        emit etatChange(false, "Arduino déconnecté");
    }
}

bool EntreeStock::estConnecte() const
{
    return m_port && m_port->isOpen();
}

QString EntreeStock::port() const
{
    return estConnecte() ? m_port->portName() : QString();
}

void EntreeStock::envoyer(const QString &ligne)
{
    if (estConnecte()) {
        m_port->write((ligne + "\n").toLatin1());
        m_port->flush();
    }
}

void EntreeStock::capturer(const QString &couleur) { envoyer("APPRENDRE:" + couleur); }
void EntreeStock::calibrer(int grammes) { envoyer(QString("CALIBRER:%1").arg(grammes)); }
void EntreeStock::remettreZero() { envoyer("TARE"); }
void EntreeStock::peser(bool active) { envoyer(active ? "PESER:1" : "PESER:0"); }
void EntreeStock::demanderReglages() { envoyer("LISTE"); }

// Lit les lignes envoyées par l'Arduino ; seules les lignes « ART:COULEUR;P:poids » sont traitées
void EntreeStock::lire()
{
    m_tampon += m_port->readAll();
    int fin;
    while ((fin = m_tampon.indexOf('\n')) >= 0) {
        const QString ligne = QString::fromLatin1(m_tampon.left(fin)).trimmed();
        m_tampon.remove(0, fin + 1);
        if (ligne.isEmpty())
            continue;
        // l'Arduino du chrono (READY / START / STOP,MM:SS) ou du RFID s'est présenté : ce n'est pas la
        // balance -> on lui rend son port (pour la fenêtre Chrono / le pointage) et on cherche ailleurs
        if (s_choixAuto && (ligne == "READY" || ligne == "START" || ligne.startsWith("STOP,")
                            || ligne == "RFID:PRET" || ligne.startsWith("UID:"))) {
            const QString nom = m_port->portName();
            if (!s_pasBalance.contains(nom)) s_pasBalance << nom;
            m_port->close();
            m_tampon.clear();
            m_erreur = QString("%1 : autre Arduino (chrono ou RFID), pas la balance").arg(nom);
            emit etatChange(false, m_erreur);
            QTimer::singleShot(0, this, [this]() { connecter(); });   // un autre Arduino branché ?
            return;
        }
        emit ligneRecue(ligne);
        // trace des échanges, pour comprendre une étiquette ou un poids mal lus
        QFile trace(QDir::temp().filePath("darsan3a_balance.log"));
        if (trace.open(trace.size() > 500000 ? QIODevice::WriteOnly : QIODevice::Append))
            trace.write((QDateTime::currentDateTime().toString("dd/MM HH:mm:ss ") + ligne + "\n").toUtf8());
        // réponses aux réglages : APPRIS:ROUGE;135;69;53;1200 - CALIBRE:500;-412.70 - ECHEC:ROUGE;raison
        const QString quoi = ligne.section(':', 1).section(';', 0, 0);
        const QString detail = ligne.section(';', 1);
        if (ligne.startsWith("APPRIS:"))
            emit reglageTermine(quoi, true, detail);
        else if (ligne.startsWith("CALIBRE:"))
            emit reglageTermine("POIDS", true, detail);
        else if (ligne.startsWith("ECHEC:"))
            emit reglageTermine(quoi, false, detail);
        else if (ligne.startsWith("POSER:"))
            emit poserObjet(quoi.toInt());
        else if (ligne.startsWith("PESEE:"))
            emit peseeRecue(quoi);
        else if (ligne.startsWith("ETIQUETTES:"))
            emit reglagesRecus(quoi.split(',', Qt::SkipEmptyParts));
        if (!ligne.startsWith("ART:"))
            continue;                                     // texte de débogage de l'Arduino

        // ART:VERT;P:248
        QString couleur;
        double poids = 0;
        for (const QString &champ : ligne.split(';')) {
            if (champ.startsWith("ART:")) couleur = champ.mid(4).trimmed().toUpper();
            else if (champ.startsWith("P:")) poids = champ.mid(2).trimmed().toDouble();
        }
        const Depot d = traiterDepot(couleur, poids);
        if (!d.ok)
            envoyer(d.idProduit == 0 ? "ERR;ART" : "ERR;POIDS");
        else if (d.paquetComplet)
            envoyer(QString("PACK;%1;%2").arg(d.nomProduit.left(20)).arg(d.stockPaquets));
        else
            envoyer(QString("OK;%1;%2/%3").arg(d.nomProduit.left(20)).arg(d.pieces).arg(d.piecesParPaquet));
    }
}

// =============================================================================
//  Base Oracle
// =============================================================================
bool EntreeStock::preparerBase(QString *erreur)
{
    const QSqlRecord rec = QSqlDatabase::database().record("PRODUIT");
    if (rec.isEmpty()) {
        if (erreur) *erreur = "Table PRODUIT introuvable (base non connectée ?)";
        return false;
    }
    const QList<QPair<QString, QString>> colonnes = {
        {"ETIQUETTE", "VARCHAR2(10)"},
        {"POIDS_PIECE", "NUMBER(7,1) DEFAULT 250"},
        {"PIECES_RECUES", "NUMBER(5) DEFAULT 0"}};
    for (const auto &c : colonnes) {
        if (rec.contains(c.first))
            continue;
        QSqlQuery q;
        if (!q.exec(QString("ALTER TABLE PRODUIT ADD (%1 %2)").arg(c.first, c.second))) {
            if (erreur) *erreur = "Colonne " + c.first + " : " + q.lastError().text();
            return false;
        }
    }
    // L'étiquette NOIR (mal lue par le capteur) a été remplacée par JAUNE : on garde le produit lié
    QSqlQuery q;
    q.exec("UPDATE PRODUIT SET ETIQUETTE = 'JAUNE' WHERE ETIQUETTE = 'NOIR' "
           "AND NOT EXISTS (SELECT 1 FROM PRODUIT WHERE ETIQUETTE = 'JAUNE')");
    return true;
}

QList<EntreeStock::Etiquette> EntreeStock::etiquettes()
{
    QList<Etiquette> liste;
    for (const QString &c : COULEURS) {
        Etiquette e;
        e.couleur = c;
        e.poidsPiece = poidsParDefaut(c);
        liste << e;
    }
    QSqlQuery q;
    if (!q.exec("SELECT ETIQUETTE, ID_PRODUIT, NOM, NVL(POIDS_PIECE, 250), NVL(PIECES_RECUES, 0), "
                "NVL(QUANTITE, 0) FROM PRODUIT WHERE ETIQUETTE IS NOT NULL"))
        return liste;
    while (q.next()) {
        const int i = COULEURS.indexOf(q.value(0).toString().trimmed().toUpper());
        if (i < 0)
            continue;
        Etiquette &e = liste[i];
        e.idProduit = q.value(1).toInt();
        e.nomProduit = q.value(2).toString();
        e.poidsPiece = q.value(3).toDouble();
        e.piecesRecues = q.value(4).toInt();
        e.stockPaquets = q.value(5).toInt();
        Produit p;
        if (p.charger(e.idProduit))
            e.piecesParPaquet = qMax(1, p.totalPieces());
    }
    return liste;
}

// Lie une étiquette à un produit (idProduit = 0 : l'étiquette n'est plus utilisée)
bool EntreeStock::lier(const QString &couleur, int idProduit, double poidsPiece, QString *erreur)
{
    QSqlQuery q;
    q.prepare("UPDATE PRODUIT SET ETIQUETTE = NULL WHERE ETIQUETTE = ?");   // une étiquette = un produit
    q.addBindValue(couleur);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    if (idProduit <= 0)
        return true;
    q.prepare("UPDATE PRODUIT SET ETIQUETTE = ?, POIDS_PIECE = ? WHERE ID_PRODUIT = ?");
    q.addBindValue(couleur);
    q.addBindValue(poidsPiece > 0 ? poidsPiece : poidsParDefaut(couleur));
    q.addBindValue(idProduit);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}

// =============================================================================
//  Dépôt d'une pièce sur la balance
// =============================================================================
EntreeStock::Depot EntreeStock::traiterDepot(const QString &couleur, double poids)
{
    Depot d;
    d.date = QDateTime::currentDateTime();
    d.couleur = couleur;
    d.poids = poids;

    auto garder = [this](const Depot &depot) {
        m_journal.prepend(depot);
        while (m_journal.size() > 50)
            m_journal.removeLast();
        emit depotTraite(depot);
        return depot;
    };

    if (!COULEURS.contains(couleur)) {
        d.message = couleur == "AUCUNE" || couleur.isEmpty()
                        ? QString("Pièce de %1 g posée sans étiquette").arg(qRound(poids))
                        : QString("Étiquette %1 non reconnue (%2 g)").arg(couleur).arg(qRound(poids));
        return garder(d);
    }

    QSqlQuery q;
    q.prepare("SELECT ID_PRODUIT, NOM, NVL(POIDS_PIECE, 250), NVL(PIECES_RECUES, 0), NVL(QUANTITE, 0) "
              "FROM PRODUIT WHERE ETIQUETTE = ?");
    q.addBindValue(couleur);
    if (!q.exec() || !q.next()) {
        d.message = QString("Étiquette %1 : aucun produit lié (%2 g)").arg(couleur).arg(qRound(poids));
        return garder(d);
    }
    d.idProduit = q.value(0).toInt();
    d.nomProduit = q.value(1).toString();
    const double attendu = q.value(2).toDouble();
    int pieces = q.value(3).toInt();
    d.stockPaquets = q.value(4).toInt();
    Produit p;
    d.piecesParPaquet = p.charger(d.idProduit) ? qMax(1, p.totalPieces()) : 1;

    if (qAbs(poids - attendu) > attendu * TOLERANCE) {
        d.pieces = pieces;
        d.message = QString("%1 : poids %2 g au lieu de %3 g").arg(d.nomProduit).arg(qRound(poids)).arg(qRound(attendu));
        return garder(d);
    }

    // Pièce acceptée : on la compte ; paquet complet -> +1 paquet dans QUANTITE
    // (le module Produit reporte ce paquet sur la couleur de la photo, voir Produit::lireStocks)
    ++pieces;
    d.ok = true;
    if (pieces >= d.piecesParPaquet) {
        d.paquetComplet = true;
        d.pieces = d.piecesParPaquet;
        q.prepare("UPDATE PRODUIT SET QUANTITE = NVL(QUANTITE, 0) + 1, PIECES_RECUES = 0 WHERE ID_PRODUIT = ?");
        q.addBindValue(d.idProduit);
        d.stockPaquets += 1;
    } else {
        d.pieces = pieces;
        q.prepare("UPDATE PRODUIT SET PIECES_RECUES = ? WHERE ID_PRODUIT = ?");
        q.addBindValue(pieces);
        q.addBindValue(d.idProduit);
    }
    if (!q.exec()) {
        d.ok = false;
        d.paquetComplet = false;
        d.message = "Base : " + q.lastError().text();
        return garder(d);
    }
    d.message = d.paquetComplet
                    ? QString("%1 : paquet complet, stock = %2 paquet(s)").arg(d.nomProduit).arg(d.stockPaquets)
                    : QString("%1 : pièce %2/%3 ajoutée (%4 g)").arg(d.nomProduit).arg(d.pieces)
                          .arg(d.piecesParPaquet).arg(qRound(poids));
    return garder(d);
}
