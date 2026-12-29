// =============================================================================
//  MODULE ÉQUIPEMENTS - partie MÉTIER (code)
//  Classes Equipement, Cadenas, Piece, Modele, Planning : toutes les requêtes SQL du module.
//  Tout est rangé dans la table EQUIPEMENT (aucune table en plus) :
//    MODELE, PIECES, CADENAS_CODE/RAISON/DATE/TECHNICIEN, DATE_ENTRETIEN_PREVU.
//  La partie graphique est dans equipementinterface.cpp.
// =============================================================================
#include "equipement.h"

#include <QCryptographicHash>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <algorithm>

namespace {

// Les dates passent en texte ISO + TO_DATE / TO_CHAR :
// le résultat ne dépend pas des réglages de langue (NLS) d'Oracle.
QVariant dateIso(const QDate &d)
{
    return d.isValid() ? QVariant(d.toString(Qt::ISODate)) : QVariant(QMetaType(QMetaType::QString));
}

// Texte vide -> NULL dans la base
QVariant texteOuNul(const QString &texte)
{
    return texte.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(texte);
}

// Paramètres communs à INSERT et UPDATE
void lierChamps(QSqlQuery &q, const Equipement &e)
{
    q.bindValue(":nom", e.nom());
    q.bindValue(":type", e.type());
    q.bindValue(":marque", e.marque());
    q.bindValue(":ns", e.numeroSerie());
    q.bindValue(":da", dateIso(e.dateAchat()));
    q.bindValue(":prix", e.prixAchat());
    q.bindValue(":etat", e.etat());
    q.bindValue(":dm", dateIso(e.derniereMaintenance()));
    q.bindValue(":freq", e.frequence());
    q.bindValue(":modele", texteOuNul(e.modele()));
    q.bindValue(":employe", e.idEmploye() >= 0 ? QVariant(e.idEmploye()) : QVariant(QMetaType(QMetaType::Int)));
}

// Texte de l'erreur Oracle ; Qt le laisse parfois vide (ex. base non connectée)
QString texteErreur(const QSqlQuery &q)
{
    const QString t = q.lastError().text().trimmed();
    return t.isEmpty() ? QStringLiteral("la base de données n'est pas connectée.") : t;
}

const Equipement *trouver(const QList<Equipement> &machines, int id)
{
    for (const Equipement &e : machines)
        if (e.id() == id)
            return &e;
    return nullptr;
}

// Position d'une pièce dans la liste d'une machine (le nom est unique dans la machine), -1 si absente
int indexPiece(const QList<Piece> &pieces, const QString &nom)
{
    for (int i = 0; i < pieces.size(); ++i)
        if (pieces[i].nom().compare(nom, Qt::CaseInsensitive) == 0)
            return i;
    return -1;
}


} // namespace

// =============================================================================
// equipement
// =============================================================================

Equipement::Equipement() {}

Equipement::Equipement(const QString &nom, const QString &type, const QString &marque,
                       const QString &numeroSerie, const QDate &dateAchat, double prixAchat,
                       const QString &etat, const QDate &derniereMaintenance, int frequence)
    : m_nom(nom), m_type(type), m_marque(marque), m_numeroSerie(numeroSerie),
      m_dateAchat(dateAchat), m_prixAchat(prixAchat), m_etat(etat),
      m_derniereMaintenance(derniereMaintenance), m_frequence(frequence)
{
}

// La fiche choisit le modèle par son numéro (idModele) : on retrouve son libellé pour la colonne MODELE
static void resoudreModele(Equipement &e)
{
    if (e.idModele() < 0) {
        e.setModele(QString());
        return;
    }
    for (const Modele &m : Modele::lister())
        if (m.id() == e.idModele()) {
            e.setModele(m.libelle());
            return;
        }
}

bool Equipement::ajouter()
{
    resoudreModele(*this);
    // Pièces de départ de la machine : celles de son modèle, sinon celles de son type
    const QString pieces = Piece::versTexte(Piece::piecesInitiales(*this));

    QSqlQuery q;
    q.prepare("INSERT INTO EQUIPEMENT (NOM, TYPE_EQUIPEMENT, MARQUE, NUMERO_SERIE, DATE_ACHAT, "
              "PRIX_ACHAT, ETAT, DATE_DERNIERE_MAINTENANCE, FREQUENCE_MAINTENANCE, MODELE, ID_EMPLOYE, PIECES) "
              "VALUES (:nom, :type, :marque, :ns, TO_DATE(:da, 'YYYY-MM-DD'), "
              ":prix, :etat, TO_DATE(:dm, 'YYYY-MM-DD'), :freq, :modele, :employe, :pieces)");
    lierChamps(q, *this);
    q.bindValue(":pieces", texteOuNul(pieces));

    if (!q.exec()) {
        m_erreur = texteErreur(q);
        return false;
    }
    // Id que la séquence vient de donner (CURRVAL est propre à notre session)
    QSqlQuery id;
    if (id.exec("SELECT EQUIPEMENT_SEQ.CURRVAL FROM DUAL") && id.next())
        m_id = id.value(0).toInt();
    m_erreur.clear();
    return true;
}

bool Equipement::modifier()
{
    // Les colonnes du cadenas, des pièces et du planning ne sont pas touchées ici
    resoudreModele(*this);
    QSqlQuery q;
    q.prepare("UPDATE EQUIPEMENT SET NOM = :nom, TYPE_EQUIPEMENT = :type, MARQUE = :marque, "
              "NUMERO_SERIE = :ns, DATE_ACHAT = TO_DATE(:da, 'YYYY-MM-DD'), PRIX_ACHAT = :prix, "
              "ETAT = :etat, DATE_DERNIERE_MAINTENANCE = TO_DATE(:dm, 'YYYY-MM-DD'), "
              "FREQUENCE_MAINTENANCE = :freq, MODELE = :modele, ID_EMPLOYE = :employe "
              "WHERE ID_EQUIPEMENT = :id");
    lierChamps(q, *this);
    q.bindValue(":id", m_id);

    if (!q.exec()) {
        m_erreur = texteErreur(q);
        return false;
    }
    m_erreur = q.numRowsAffected() > 0 ? QString() : QStringLiteral("Aucun équipement ne porte cet identifiant.");
    return m_erreur.isEmpty();
}

bool Equipement::supprimer(int id)
{
    QSqlQuery q;
    q.prepare("DELETE FROM EQUIPEMENT WHERE ID_EQUIPEMENT = :id");
    q.bindValue(":id", id);

    if (!q.exec()) {
        m_erreur = texteErreur(q);
        return false;
    }
    m_erreur = q.numRowsAffected() > 0 ? QString() : QStringLiteral("Aucun équipement ne porte cet identifiant.");
    return m_erreur.isEmpty();
}

QList<Equipement> Equipement::lister(QString *erreur)
{
    QList<Equipement> liste;
    QSqlQuery q;
    // Prix lu en texte avec un point décimal : évite les surprises de la virgule française
    q.prepare("SELECT ID_EQUIPEMENT, NOM, TYPE_EQUIPEMENT, MARQUE, NUMERO_SERIE, "
              "TO_CHAR(DATE_ACHAT, 'YYYY-MM-DD'), "
              "TO_CHAR(PRIX_ACHAT, 'FM9999999990.000', 'NLS_NUMERIC_CHARACTERS=''.,'''), "
              "ETAT, TO_CHAR(DATE_DERNIERE_MAINTENANCE, 'YYYY-MM-DD'), FREQUENCE_MAINTENANCE, "
              "MODELE, NVL(ID_EMPLOYE, -1) "
              "FROM EQUIPEMENT ORDER BY ID_EQUIPEMENT");

    if (!q.exec()) {
        if (erreur)
            *erreur = texteErreur(q);
        return liste;
    }
    const QList<Modele> catalogue = Modele::lister();   // pour retrouver le modèle de chaque machine
    while (q.next()) {
        Equipement e(q.value(1).toString(), q.value(2).toString(), q.value(3).toString(),
                     q.value(4).toString(), QDate::fromString(q.value(5).toString(), Qt::ISODate),
                     q.value(6).toString().toDouble(), q.value(7).toString(),
                     QDate::fromString(q.value(8).toString(), Qt::ISODate), q.value(9).toInt());
        e.setId(q.value(0).toInt());
        e.setModele(q.value(10).toString().trimmed());
        const Modele *m = Modele::parLibelle(e.modele(), catalogue);
        e.setIdModele(m ? m->id() : -1);
        e.setIdEmploye(q.value(11).toInt());
        liste.append(e);
    }
    if (erreur)
        erreur->clear();
    return liste;
}

// =============================================================================
// cadenas
// =============================================================================

Cadenas::Cadenas() {}

Cadenas::Cadenas(int idEquipement, int idEmploye, const QString &raison)
    : m_idEquipement(idEquipement), m_idEmploye(idEmploye), m_raison(raison)
{
}

QString Cadenas::empreinte(const QString &code)
{
    return QString::fromLatin1(QCryptographicHash::hash(code.toUtf8(), QCryptographicHash::Sha256).toHex());
}

bool Cadenas::poser(const QString &code)
{
    // Le cadenas est rangé dans la ligne de la machine (colonnes CADENAS_...) ;
    // « CADENAS_CODE IS NULL » : on ne pose pas un deuxième cadenas sur une machine déjà bloquée
    QSqlQuery q;
    q.prepare("UPDATE EQUIPEMENT SET CADENAS_CODE = :hash, CADENAS_RAISON = :raison, CADENAS_DATE = SYSDATE, "
              "CADENAS_TECHNICIEN = :emp WHERE ID_EQUIPEMENT = :eq AND CADENAS_CODE IS NULL");
    q.bindValue(":hash", empreinte(code));
    q.bindValue(":raison", m_raison);
    q.bindValue(":emp", m_idEmploye);
    q.bindValue(":eq", m_idEquipement);

    if (!q.exec()) {
        m_erreur = texteErreur(q);
        return false;
    }
    m_erreur = q.numRowsAffected() > 0 ? QString() : QStringLiteral("Cette machine est déjà sous cadenas.");
    return m_erreur.isEmpty();
}

bool Cadenas::retirer(const QString &code)
{
    // Le code est comparé dans la base (empreinte contre empreinte) : l'empreinte stockée n'est jamais relue
    QSqlQuery q;
    q.prepare("UPDATE EQUIPEMENT SET CADENAS_CODE = NULL, CADENAS_RAISON = NULL, CADENAS_DATE = NULL, "
              "CADENAS_TECHNICIEN = NULL WHERE ID_EQUIPEMENT = :eq AND CADENAS_CODE = :hash");
    q.bindValue(":eq", m_idEquipement);
    q.bindValue(":hash", empreinte(code));

    if (!q.exec()) {
        m_erreur = texteErreur(q);
        return false;
    }
    m_erreur = q.numRowsAffected() > 0 ? QString() : QStringLiteral("Code incorrect.");
    return m_erreur.isEmpty();
}

QMap<int, Cadenas> Cadenas::actifs(QString *erreur)
{
    QMap<int, Cadenas> carte;
    QSqlQuery q;
    q.prepare("SELECT E.ID_EQUIPEMENT, NVL(E.CADENAS_TECHNICIEN, -1), E.CADENAS_RAISON, "
              "TO_CHAR(E.CADENAS_DATE, 'YYYY-MM-DD HH24:MI'), P.PRENOM, P.NOM "
              "FROM EQUIPEMENT E LEFT JOIN EMPLOYE P ON P.ID_EMPLOYE = E.CADENAS_TECHNICIEN "
              "WHERE E.CADENAS_CODE IS NOT NULL");

    if (!q.exec()) {
        if (erreur)
            *erreur = texteErreur(q);
        return carte;
    }
    while (q.next()) {
        Cadenas c(q.value(0).toInt(), q.value(1).toInt(), q.value(2).toString());
        c.m_datePose = QDateTime::fromString(q.value(3).toString(), "yyyy-MM-dd HH:mm");
        c.m_technicien = QString("%1 %2").arg(q.value(4).toString(), q.value(5).toString()).trimmed();
        if (c.m_technicien.isEmpty())
            c.m_technicien = QStringLiteral("technicien inconnu");
        carte.insert(c.idEquipement(), c);
    }
    if (erreur)
        erreur->clear();
    return carte;
}

QList<QPair<int, QString>> Cadenas::techniciens(QString *erreur)
{
    QList<QPair<int, QString>> liste;
    QSqlQuery q;
    q.prepare("SELECT ID_EMPLOYE, PRENOM, NOM, POSTE FROM EMPLOYE ORDER BY PRENOM, NOM");

    if (!q.exec()) {
        if (erreur)
            *erreur = texteErreur(q);
        return liste;
    }
    // Libellé construit côté C++ : pas de caractère spécial dans le texte SQL envoyé par ODBC
    while (q.next())
        liste.append({ q.value(0).toInt(),
                       QString("%1 %2 · %3").arg(q.value(1).toString(), q.value(2).toString(),
                                                 q.value(3).toString()) });
    if (erreur)
        erreur->clear();
    return liste;
}

// =============================================================================
// piece
// =============================================================================

Piece::Piece() {}

Piece::Piece(int idEquipement, const QString &nom, const QDate &dateChangement, int dureeVie,
             bool aChaqueEntretien)
    : m_idEquipement(idEquipement), m_nom(nom), m_dateChangement(dateChangement), m_dureeVie(dureeVie),
      m_aChaqueEntretien(aChaqueEntretien)
{
}

int Piece::joursEcoules() const
{
    return qMax(0, static_cast<int>(m_dateChangement.daysTo(QDate::currentDate())));
}

int Piece::usure() const
{
    return joursEcoules() * 100 / qMax(1, m_dureeVie);
}

Piece::Niveau Piece::niveau() const
{
    if (joursEcoules() >= m_dureeVie)
        return AChanger;
    return usure() >= 70 ? Bientot : Bon;
}

// Texte de la colonne PIECES : « nom|durée de vie|O ou N|date de changement » séparés par « ; »
// (le modèle du catalogue n'a pas de date : elle est ajoutée quand la machine reçoit ses pièces)
QList<Piece> Piece::depuisTexte(int idEquipement, const QString &texte)
{
    QList<Piece> liste;
    for (const QString &morceau : texte.split(';', Qt::SkipEmptyParts)) {
        const QStringList champs = morceau.split('|');
        if (champs.size() < 2 || champs[0].trimmed().isEmpty())
            continue;
        Piece p(idEquipement, champs[0].trimmed(),
                champs.size() > 3 ? QDate::fromString(champs[3].trimmed(), Qt::ISODate) : QDate(),
                qBound(1, champs[1].trimmed().toInt(), 3650), champs.size() > 2 && champs[2].trimmed() == "O");
        p.m_id = liste.size() + 1;   // numéro de la pièce dans la machine
        liste.append(p);
    }
    return liste;
}

QString Piece::versTexte(const QList<Piece> &pieces)
{
    QStringList morceaux;
    for (const Piece &p : pieces)
        morceaux << p.nom() + '|' + QString::number(p.dureeVie()) + '|' + (p.aChaqueEntretien() ? "O" : "N") + '|'
                        + p.dateChangement().toString(Qt::ISODate);
    return morceaux.join(';');
}

QList<Piece> Piece::piecesInitiales(const Equipement &machine)
{
    // Tout vient de la base : pièces d'une machine du même modèle, sinon d'une machine du même type,
    // sinon aucune ; elles sont considérées changées à la dernière maintenance
    const QList<Modele> catalogue = Modele::lister();
    const Modele *m = Modele::parLibelle(machine.modele(), catalogue);
    QList<Piece> pieces = depuisTexte(machine.id(), m ? m->pieces() : QString());
    if (pieces.isEmpty())
        pieces = depuisTexte(machine.id(), Modele::piecesDuType(machine.type()));
    const QDate depuis = machine.derniereMaintenance().isValid() ? machine.derniereMaintenance() : QDate::currentDate();
    for (Piece &p : pieces)
        p.m_dateChangement = depuis;
    return pieces;
}

bool Piece::enregistrer(int idEquipement, const QList<Piece> &pieces, QString *erreur)
{
    const QString texte = versTexte(pieces);
    QString e;
    if (texte.size() > 2000) {
        e = QStringLiteral("Trop de pièces pour cette machine.");
    } else {
        QSqlQuery q;
        q.prepare("UPDATE EQUIPEMENT SET PIECES = :pieces WHERE ID_EQUIPEMENT = :eq");
        q.bindValue(":pieces", texteOuNul(texte));
        q.bindValue(":eq", idEquipement);
        if (!q.exec())
            e = texteErreur(q);
        else if (q.numRowsAffected() == 0)
            e = QStringLiteral("Cette machine n'existe plus.");
    }
    if (erreur)
        *erreur = e;
    return e.isEmpty();
}

bool Piece::ajouter()
{
    if (m_nom.contains('|') || m_nom.contains(';')) {
        m_erreur = QStringLiteral("Le nom ne doit contenir ni « | » ni « ; ».");
        return false;
    }
    QList<Piece> pieces = lister(m_idEquipement, &m_erreur);
    if (!m_erreur.isEmpty())
        return false;
    if (indexPiece(pieces, m_nom) >= 0) {
        m_erreur = QStringLiteral("Cette machine a déjà une pièce « %1 ».").arg(m_nom);
        return false;
    }
    pieces.append(*this);
    return enregistrer(m_idEquipement, pieces, &m_erreur);
}

bool Piece::supprimer()
{
    QList<Piece> pieces = lister(m_idEquipement, &m_erreur);
    if (!m_erreur.isEmpty())
        return false;
    const int i = indexPiece(pieces, m_nom);
    if (i < 0) {
        m_erreur = QStringLiteral("Cette pièce n'existe plus.");
        return false;
    }
    pieces.removeAt(i);
    return enregistrer(m_idEquipement, pieces, &m_erreur);
}

bool Piece::marquerChangee()
{
    QList<Piece> pieces = lister(m_idEquipement, &m_erreur);
    if (!m_erreur.isEmpty())
        return false;
    const int i = indexPiece(pieces, m_nom);
    if (i < 0) {
        m_erreur = QStringLiteral("Cette pièce n'existe plus.");
        return false;
    }
    pieces[i].m_dateChangement = QDate::currentDate();
    if (!enregistrer(m_idEquipement, pieces, &m_erreur))
        return false;
    m_dateChangement = QDate::currentDate();
    return true;
}

bool Piece::modifierDureeVie(int jours)
{
    QList<Piece> pieces = lister(m_idEquipement, &m_erreur);
    if (!m_erreur.isEmpty())
        return false;
    const int i = indexPiece(pieces, m_nom);
    if (i < 0) {
        m_erreur = QStringLiteral("Cette pièce n'existe plus.");
        return false;
    }
    pieces[i].m_dureeVie = qBound(1, jours, 3650);
    if (!enregistrer(m_idEquipement, pieces, &m_erreur))
        return false;
    m_dureeVie = pieces[i].m_dureeVie;
    return true;
}

QList<Piece> Piece::lister(int idEquipement, QString *erreur)
{
    QList<Piece> liste;
    QSqlQuery q;
    QString sql = "SELECT ID_EQUIPEMENT, PIECES FROM EQUIPEMENT WHERE PIECES IS NOT NULL";
    if (idEquipement >= 0)
        sql += " AND ID_EQUIPEMENT = :eq";
    q.prepare(sql + " ORDER BY ID_EQUIPEMENT");
    if (idEquipement >= 0)
        q.bindValue(":eq", idEquipement);

    if (!q.exec()) {
        if (erreur)
            *erreur = texteErreur(q);
        return liste;
    }
    while (q.next())
        liste += depuisTexte(q.value(0).toInt(), q.value(1).toString());
    if (erreur)
        erreur->clear();
    return liste;
}

// =============================================================================
// modele
// =============================================================================

Modele::Modele() {}

Modele::Modele(const QString &marque, const QString &reference, const QString &type, const QString &description)
    : m_marque(marque), m_reference(reference), m_type(type), m_description(description)
{
}

QString Modele::normaliser(const QString &texte)
{
    QString cle;
    for (const QChar c : texte)
        if (c.isLetterOrNumber())
            cle += c.toUpper();
    return cle;
}

const Modele *Modele::reconnaitre(const QString &saisie, const QString &marque, const QList<Modele> &catalogue)
{
    const QString t = normaliser(saisie);
    if (t.size() < 2)
        return nullptr;
    const QString m = normaliser(marque);

    // Score : 3 = identique, 2 = l'un commence par l'autre (« MO6714 » ~ « MO6714S »), + 1 si la marque correspond
    const Modele *meilleur = nullptr;
    int meilleurScore = 0;
    for (const Modele &mod : catalogue) {
        const QString ref = normaliser(mod.reference());
        const QString complet = normaliser(mod.marque()) + ref;   // « JUKIDDL8700 »
        int score = 0;
        if (t == ref || t == complet)
            score = 3;
        else if (t.size() >= 4 && (ref.startsWith(t) || complet.startsWith(t) || t.startsWith(complet)
                                   || (ref.size() >= 4 && t.startsWith(ref))))
            score = 2;
        if (score == 0)
            continue;
        if (!m.isEmpty() && normaliser(mod.marque()) == m)
            score += 1;
        if (score > meilleurScore) {
            meilleurScore = score;
            meilleur = &mod;
        }
    }
    return meilleur;
}

const Modele *Modele::parLibelle(const QString &libelle, const QList<Modele> &catalogue)
{
    const QString cle = normaliser(libelle);
    if (cle.isEmpty())
        return nullptr;
    for (const Modele &m : catalogue)
        if (normaliser(m.libelle()) == cle)
            return &m;
    return nullptr;
}

QString Modele::piecesDuType(const QString &type)
{
    // Pièces de la machine la plus récente du même type qui a des pièces (lues dans la base) ;
    // aucune machine de ce type : vide (le technicien ajoute les pièces dans la fenêtre Pièces)
    QSqlQuery q;
    q.prepare("SELECT PIECES FROM EQUIPEMENT WHERE TYPE_EQUIPEMENT = :type AND PIECES IS NOT NULL "
              "ORDER BY ID_EQUIPEMENT DESC");
    q.bindValue(":type", type);
    if (q.exec() && q.next())
        return q.value(0).toString();
    return QString();
}

QList<Modele> Modele::lister(QString *erreur)
{
    // Aucune liste dans le code : les modèles connus sont ceux des machines de la base (colonne MODELE).
    // Un modèle = sa 1re machine (numéro du modèle = ID_EQUIPEMENT) ; ses pièces = celles de la 1re machine
    // de ce modèle qui a des pièces.
    QList<Modele> liste;
    QSqlQuery q;
    q.prepare("SELECT ID_EQUIPEMENT, MARQUE, MODELE, TYPE_EQUIPEMENT, NOM, PIECES "
              "FROM EQUIPEMENT WHERE MODELE IS NOT NULL ORDER BY ID_EQUIPEMENT");
    if (!q.exec()) {
        if (erreur)
            *erreur = texteErreur(q);
    } else {
        while (q.next()) {
            const QString libelle = q.value(2).toString().trimmed();
            const QString pieces = q.value(5).toString();
            bool dejaVu = false;
            for (Modele &connu : liste)
                if (normaliser(connu.libelle()) == normaliser(libelle)) {
                    dejaVu = true;   // même modèle sur une autre machine
                    if (connu.m_pieces.isEmpty())
                        connu.m_pieces = pieces;
                }
            if (dejaVu)
                continue;
            const QString marque = q.value(1).toString().trimmed();
            QString reference = libelle;
            if (!marque.isEmpty() && reference.startsWith(marque + ' ', Qt::CaseInsensitive))
                reference = reference.mid(marque.size() + 1).trimmed();
            Modele m(marque, reference, q.value(3).toString(),
                     QStringLiteral("Modèle de l'atelier, vu sur « %1 »").arg(q.value(4).toString()));
            m.m_id = q.value(0).toInt();
            m.m_pieces = pieces;
            liste.append(m);
        }
        if (erreur)
            erreur->clear();
    }

    std::stable_sort(liste.begin(), liste.end(), [](const Modele &a, const Modele &b) {
        const int c = QString::localeAwareCompare(a.marque(), b.marque());
        return c != 0 ? c < 0 : QString::localeAwareCompare(a.reference(), b.reference()) < 0;
    });
    return liste;
}

bool Modele::creerDepuisMachine(int idEquipement)
{
    // Pas de table des modèles : la machine garde le nom du modèle (colonne MODELE).
    // Ses pièces servent ensuite de modèle aux prochaines machines du même nom.
    if (parLibelle(libelle(), lister())) {
        m_erreur = QStringLiteral("Ce modèle existe déjà dans le catalogue.");
        return false;
    }
    QSqlQuery q;
    q.prepare("UPDATE EQUIPEMENT SET MODELE = :modele, MARQUE = :marque WHERE ID_EQUIPEMENT = :eq");
    q.bindValue(":modele", libelle());
    q.bindValue(":marque", m_marque);
    q.bindValue(":eq", idEquipement);
    if (!q.exec()) {
        m_erreur = texteErreur(q);
        return false;
    }
    m_erreur = q.numRowsAffected() > 0 ? QString() : QStringLiteral("Cette machine n'existe plus.");
    if (m_erreur.isEmpty())
        m_id = idEquipement;
    return m_erreur.isEmpty();
}

// =============================================================================
// planning
// =============================================================================

Planning::Planning() {}

Planning::Planning(int idEquipement, const QDate &datePrevue)
    : m_idEquipement(idEquipement), m_datePrevue(datePrevue)
{
}

bool Planning::deplacer(const QDate &nouvelleDate)
{
    QSqlQuery q;
    q.prepare("UPDATE EQUIPEMENT SET DATE_ENTRETIEN_PREVU = TO_DATE(:d, 'YYYY-MM-DD') "
              "WHERE ID_EQUIPEMENT = :eq AND DATE_ENTRETIEN_PREVU IS NOT NULL");
    q.bindValue(":d", nouvelleDate.toString(Qt::ISODate));
    q.bindValue(":eq", m_idEquipement);

    if (!q.exec()) {
        m_erreur = texteErreur(q);
        return false;
    }
    m_erreur = q.numRowsAffected() > 0 ? QString() : QStringLiteral("Cet entretien n'existe plus ou est déjà fait.");
    if (m_erreur.isEmpty())
        m_datePrevue = nouvelleDate;
    return m_erreur.isEmpty();
}

bool Planning::marquerFait()
{
    if (m_fait) {
        m_erreur = QStringLiteral("Cet entretien est déjà fait.");
        return false;
    }
    if (m_datePrevue > QDate::currentDate()) {
        m_erreur = QStringLiteral("Un entretien prévu dans le futur ne peut pas encore être fait.");
        return false;
    }

    // Date de dernière maintenance + pièces remises à neuf : ensemble ou pas du tout
    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();

    QSqlQuery maj;
    maj.prepare("UPDATE EQUIPEMENT SET DATE_DERNIERE_MAINTENANCE = TO_DATE(:d, 'YYYY-MM-DD'), "
                "DATE_ENTRETIEN_PREVU = NULL WHERE ID_EQUIPEMENT = :eq AND DATE_ENTRETIEN_PREVU IS NOT NULL");
    maj.bindValue(":d", m_datePrevue.toString(Qt::ISODate));
    maj.bindValue(":eq", m_idEquipement);
    if (!maj.exec() || maj.numRowsAffected() == 0) {
        m_erreur = maj.lastError().isValid() ? texteErreur(maj) : QStringLiteral("Cet entretien est déjà fait.");
        db.rollback();
        return false;
    }

    // Les pièces changées à chaque entretien (aiguilles, lame...) sont remises à neuf
    QList<Piece> pieces = Piece::lister(m_idEquipement, &m_erreur);
    bool change = false;
    for (Piece &p : pieces)
        if (p.aChaqueEntretien()) {
            p = Piece(p.idEquipement(), p.nom(), m_datePrevue, p.dureeVie(), true);
            change = true;
        }
    if (!m_erreur.isEmpty() || (change && !Piece::enregistrer(m_idEquipement, pieces, &m_erreur))) {
        db.rollback();
        return false;
    }

    db.commit();
    m_fait = true;
    m_erreur.clear();
    return true;
}

QList<Planning> Planning::lister(const QDate &debut, const QDate &fin, QString *erreur)
{
    // Entretiens prévus (DATE_ENTRETIEN_PREVU) et entretiens faits (DATE_DERNIERE_MAINTENANCE) de la période
    QList<Planning> liste;
    QSqlQuery q;
    q.prepare("SELECT ID_EQUIPEMENT, TO_CHAR(DATE_ENTRETIEN_PREVU, 'YYYY-MM-DD'), 'N' FROM EQUIPEMENT "
              "WHERE DATE_ENTRETIEN_PREVU BETWEEN TO_DATE(:d1, 'YYYY-MM-DD') AND TO_DATE(:f1, 'YYYY-MM-DD') "
              "UNION ALL "
              "SELECT ID_EQUIPEMENT, TO_CHAR(DATE_DERNIERE_MAINTENANCE, 'YYYY-MM-DD'), 'O' FROM EQUIPEMENT "
              "WHERE DATE_DERNIERE_MAINTENANCE BETWEEN TO_DATE(:d2, 'YYYY-MM-DD') AND TO_DATE(:f2, 'YYYY-MM-DD') "
              "ORDER BY 2");
    q.bindValue(":d1", debut.toString(Qt::ISODate));
    q.bindValue(":f1", fin.toString(Qt::ISODate));
    q.bindValue(":d2", debut.toString(Qt::ISODate));
    q.bindValue(":f2", fin.toString(Qt::ISODate));

    if (!q.exec()) {
        if (erreur)
            *erreur = texteErreur(q);
        return liste;
    }
    while (q.next()) {
        Planning p(q.value(0).toInt(), QDate::fromString(q.value(1).toString(), Qt::ISODate));
        p.m_fait = q.value(2).toString() == "O";
        // Numéro de l'entretien : l'id de la machine (prévu) ou 1 000 000 + l'id (fait)
        p.m_id = p.m_fait ? 1000000 + p.m_idEquipement : p.m_idEquipement;
        liste.append(p);
    }
    if (erreur)
        erreur->clear();
    return liste;
}

bool Planning::enregistrer(const QList<Planning> &nouveaux, QString *erreur)
{
    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();

    QSqlQuery q;
    if (!q.exec("UPDATE EQUIPEMENT SET DATE_ENTRETIEN_PREVU = NULL WHERE DATE_ENTRETIEN_PREVU IS NOT NULL")) {
        if (erreur)
            *erreur = texteErreur(q);
        db.rollback();
        return false;
    }

    q.prepare("UPDATE EQUIPEMENT SET DATE_ENTRETIEN_PREVU = TO_DATE(:d, 'YYYY-MM-DD') WHERE ID_EQUIPEMENT = :eq");
    for (const Planning &p : nouveaux) {
        q.bindValue(":d", p.datePrevue().toString(Qt::ISODate));
        q.bindValue(":eq", p.idEquipement());
        if (!q.exec()) {
            if (erreur)
                *erreur = texteErreur(q);
            db.rollback();
            return false;
        }
    }

    db.commit();
    if (erreur)
        erreur->clear();
    return true;
}

QString Planning::regleViolee(const Equipement &machine, const QDate &jour, const QList<Planning> &planning,
                              const QList<Equipement> &machines, int idIgnore)
{
    if (jour < QDate::currentDate())
        return QStringLiteral("On ne peut pas planifier un entretien dans le passé.");
    if (jour.dayOfWeek() == Qt::Sunday)
        return QStringLiteral("L'atelier est fermé le dimanche.");

    for (const Planning &p : planning) {
        if ((idIgnore >= 0 && p.id() == idIgnore) || p.datePrevue() != jour)
            continue;
        if (p.idEquipement() == machine.id())
            return QString("« %1 » a déjà un entretien prévu le %2.")
                .arg(machine.nom(), jour.toString("dd/MM"));
        const Equipement *autre = trouver(machines, p.idEquipement());
        if (autre && autre->type() == machine.type())
            return QString("Le %1, « %2 » est déjà en entretien : deux machines du type « %3 » "
                           "ne peuvent pas être arrêtées le même jour.")
                .arg(jour.toString("dd/MM"), autre->nom(), machine.type());
    }
    return QString();
}

QList<Planning> Planning::generer(const QList<Equipement> &machines, const QSet<int> &sousCadenas,
                                  const QList<Planning> &dejaPlaces, const QDate &debut, int nbJours,
                                  QStringList *nonPlanifiees)
{
    const QDate fin = debut.addDays(nbJours - 1);

    // 1. Machines à planifier, avec la date où leur entretien est dû
    struct Candidat { Equipement machine; QDate du; };
    QList<Candidat> candidats;
    for (const Equipement &e : machines) {
        if (e.etat() == "Hors service") {
            if (nonPlanifiees)
                *nonPlanifiees << QString("« %1 » : hors service").arg(e.nom());
            continue;
        }
        if (sousCadenas.contains(e.id())) {
            if (nonPlanifiees)
                *nonPlanifiees << QString("« %1 » : sous cadenas").arg(e.nom());
            continue;
        }
        QDate du = e.derniereMaintenance().isValid() ? e.derniereMaintenance().addDays(e.frequence()) : debut;
        if (du < debut)
            du = debut;   // en retard : le plus tôt possible
        if (du > fin) {
            if (nonPlanifiees)
                *nonPlanifiees << QString("« %1 » : prochain entretien le %2, après la période")
                                      .arg(e.nom(), du.toString("dd/MM/yyyy"));
            continue;
        }
        candidats.append({ e, du });
    }

    // 2. Les plus urgentes d'abord
    std::stable_sort(candidats.begin(), candidats.end(), [](const Candidat &a, const Candidat &b) {
        return a.du != b.du ? a.du < b.du : QString::localeAwareCompare(a.machine.nom(), b.machine.nom()) < 0;
    });

    // 3. Chaque machine prend le premier jour libre à partir de sa date due
    QList<Planning> places = dejaPlaces;
    QList<Planning> nouveaux;
    for (const Candidat &c : std::as_const(candidats)) {
        QDate jour = c.du;
        while (jour <= fin && !regleViolee(c.machine, jour, places, machines).isEmpty())
            jour = jour.addDays(1);
        if (jour > fin) {
            if (nonPlanifiees)
                *nonPlanifiees << QString("« %1 » : aucun jour libre avant le %2")
                                      .arg(c.machine.nom(), fin.toString("dd/MM/yyyy"));
            continue;
        }
        const Planning p(c.machine.id(), jour);
        places.append(p);
        nouveaux.append(p);
    }
    return nouveaux;
}

// =============================================================================
// Entretien (historique dans EQUIPEMENT.HISTORIQUE_ENTRETIEN)
// Une ligne par entretien : date|id technicien|technicien|travaux|pièces (séparées par ,)|articles
// articles : id:quantité:unité:nom séparés par ;
// =============================================================================

namespace {
QString nettoyer(QString t)
{
    t.replace('|', '/').replace('\n', ' ').replace('\r', ' ').replace(';', ',');
    return t.trimmed();
}
} // namespace

bool Entretien::preparerBase(QString *erreur)
{
    static bool fait = false;
    if (fait) return true;
    QSqlQuery q;
    if (!q.exec("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'EQUIPEMENT' "
                "AND COLUMN_NAME = 'HISTORIQUE_ENTRETIEN'") || !q.next()) {
        if (erreur) *erreur = texteErreur(q);
        return false;
    }
    if (q.value(0).toInt() == 0) {
        QSqlQuery a;
        if (!a.exec("ALTER TABLE EQUIPEMENT ADD (HISTORIQUE_ENTRETIEN VARCHAR2(4000))")) {
            if (erreur) *erreur = texteErreur(a);
            return false;
        }
    }
    fait = true;
    return true;
}

QString Entretien::versTexte() const
{
    QStringList arts;
    for (const ArticleUtilise &a : articles)
        arts << QString("%1:%2:%3:%4").arg(a.idArticle).arg(a.quantite, 0, 'g', 6).arg(nettoyer(a.unite).remove(':'),
                                                                                 nettoyer(a.nom).remove(':'));
    QStringList pieces;
    for (const QString &p : piecesChangees) pieces << nettoyer(p).remove(',');
    return QStringList{date.toString(Qt::ISODate), QString::number(idTechnicien), nettoyer(technicien),
                       nettoyer(travaux), pieces.join(','), arts.join(';')}.join('|');
}

Entretien Entretien::depuisTexte(const QString &ligne)
{
    Entretien e;
    const QStringList c = ligne.split('|');
    e.date = QDate::fromString(c.value(0), Qt::ISODate);
    e.idTechnicien = c.value(1).toInt();
    e.technicien = c.value(2);
    e.travaux = c.value(3);
    e.piecesChangees = c.value(4).split(',', Qt::SkipEmptyParts);
    for (const QString &t : c.value(5).split(';', Qt::SkipEmptyParts)) {
        const QStringList a = t.split(':');
        ArticleUtilise u;
        u.idArticle = a.value(0).toInt();
        u.quantite = a.value(1).toDouble();
        u.unite = a.value(2);
        u.nom = a.mid(3).join(':');
        e.articles << u;
    }
    return e;
}

QList<Entretien> Entretien::historique(int idEquipement, QString *erreur)
{
    QList<Entretien> res;
    if (!preparerBase(erreur)) return res;
    QSqlQuery q;
    q.prepare("SELECT HISTORIQUE_ENTRETIEN FROM EQUIPEMENT WHERE ID_EQUIPEMENT = :eq");
    q.bindValue(":eq", idEquipement);
    if (!q.exec()) {
        if (erreur) *erreur = texteErreur(q);
        return res;
    }
    if (q.next())
        for (const QString &l : q.value(0).toString().split('\n', Qt::SkipEmptyParts)) {
            const Entretien e = depuisTexte(l);
            if (e.date.isValid()) res << e;
        }
    std::stable_sort(res.begin(), res.end(), [](const Entretien &a, const Entretien &b) { return a.date > b.date; });
    return res;
}

bool Entretien::ajouter(int idEquipement, const Entretien &e, QString *erreur)
{
    if (!preparerBase(erreur)) return false;
    QList<Entretien> liste = historique(idEquipement, erreur);
    liste.prepend(e);
    std::stable_sort(liste.begin(), liste.end(), [](const Entretien &a, const Entretien &b) { return a.date > b.date; });
    QStringList lignes;
    for (const Entretien &x : liste) lignes << x.versTexte();
    while (lignes.size() > 1 && lignes.join('\n').toUtf8().size() > 3900)
        lignes.removeLast();   // colonne pleine : on oublie les plus anciens
    QString texte = lignes.join('\n');
    while (texte.toUtf8().size() > 3900) texte.chop(1);

    QSqlQuery q;
    q.prepare("UPDATE EQUIPEMENT SET HISTORIQUE_ENTRETIEN = :h, "
              "DATE_DERNIERE_MAINTENANCE = GREATEST(NVL(DATE_DERNIERE_MAINTENANCE, TO_DATE(:d1, 'YYYY-MM-DD')), "
              "TO_DATE(:d2, 'YYYY-MM-DD')) WHERE ID_EQUIPEMENT = :eq");
    q.bindValue(":h", texte);
    q.bindValue(":d1", e.date.toString(Qt::ISODate));
    q.bindValue(":d2", e.date.toString(Qt::ISODate));
    q.bindValue(":eq", idEquipement);
    if (!q.exec()) {
        if (erreur) *erreur = texteErreur(q);
        return false;
    }
    return true;
}

// =============================================================================
// DemandeEntretien (colonne EQUIPEMENT.DEMANDE_ENTRETIEN)
// statut|date demande|id demandeur|demandeur|description|urgente O/N|jour|début|fin|id technicien|technicien|explication
// =============================================================================

bool DemandeEntretien::preparerBase(QString *erreur)
{
    static bool fait = false;
    if (fait) return true;
    QSqlQuery q;
    if (!q.exec("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'EQUIPEMENT' "
                "AND COLUMN_NAME = 'DEMANDE_ENTRETIEN'") || !q.next()) {
        if (erreur) *erreur = texteErreur(q);
        return false;
    }
    if (q.value(0).toInt() == 0) {
        QSqlQuery a;
        if (!a.exec("ALTER TABLE EQUIPEMENT ADD (DEMANDE_ENTRETIEN VARCHAR2(2000))")) {
            if (erreur) *erreur = texteErreur(a);
            return false;
        }
    }
    fait = true;
    return true;
}

QString DemandeEntretien::versTexte() const
{
    return QStringList{statut, dateDemande.toString(Qt::ISODate), QString::number(idDemandeur), nettoyer(demandeur),
                       nettoyer(description), urgente ? "O" : "N", jour.toString(Qt::ISODate),
                       debut.isValid() ? debut.toString("HH:mm") : QString(), fin.isValid() ? fin.toString("HH:mm") : QString(),
                       QString::number(idTechnicien), nettoyer(technicien), nettoyer(explication)}
        .join('|');
}

DemandeEntretien DemandeEntretien::depuisTexte(int idEquipement, const QString &texte)
{
    const QStringList c = texte.split('|');
    DemandeEntretien d;
    d.idEquipement = idEquipement;
    d.statut = c.value(0, "En attente");
    d.dateDemande = QDateTime::fromString(c.value(1), Qt::ISODate);
    d.idDemandeur = c.value(2, "-1").toInt();
    d.demandeur = c.value(3);
    d.description = c.value(4);
    d.urgente = c.value(5) == "O";
    d.jour = QDate::fromString(c.value(6), Qt::ISODate);
    d.debut = QTime::fromString(c.value(7), "HH:mm");
    d.fin = QTime::fromString(c.value(8), "HH:mm");
    d.idTechnicien = c.value(9, "-1").toInt();
    d.technicien = c.value(10);
    d.explication = c.value(11);
    return d;
}

QList<DemandeEntretien> DemandeEntretien::lister(QString *erreur)
{
    QList<DemandeEntretien> liste;
    if (!preparerBase(erreur)) return liste;
    QSqlQuery q;
    if (!q.exec("SELECT ID_EQUIPEMENT, NOM, DEMANDE_ENTRETIEN FROM EQUIPEMENT WHERE DEMANDE_ENTRETIEN IS NOT NULL")) {
        if (erreur) *erreur = texteErreur(q);
        return liste;
    }
    while (q.next()) {
        DemandeEntretien d = depuisTexte(q.value(0).toInt(), q.value(2).toString());
        d.machine = q.value(1).toString();
        liste << d;
    }
    std::sort(liste.begin(), liste.end(), [](const DemandeEntretien &a, const DemandeEntretien &b) {
        if (a.urgente != b.urgente) return a.urgente;
        return a.dateDemande < b.dateDemande;
    });
    if (erreur) erreur->clear();
    return liste;
}

bool DemandeEntretien::enregistrer(const DemandeEntretien &d, QString *erreur)
{
    if (!preparerBase(erreur)) return false;
    QSqlQuery q;
    q.prepare("UPDATE EQUIPEMENT SET DEMANDE_ENTRETIEN = :t WHERE ID_EQUIPEMENT = :id");
    QString texte = d.versTexte();
    while (texte.toUtf8().size() > 1990) texte.chop(1);
    q.bindValue(":t", texte);
    q.bindValue(":id", d.idEquipement);
    if (!q.exec()) {
        if (erreur) *erreur = texteErreur(q);
        return false;
    }
    // planifiée : la date de l'entretien prévu de la machine suit (planning d'entretien)
    if (d.statut == "Planifiée" && d.jour.isValid()) {
        QSqlQuery p;
        p.prepare("UPDATE EQUIPEMENT SET DATE_ENTRETIEN_PREVU = TO_DATE(:j, 'YYYY-MM-DD') WHERE ID_EQUIPEMENT = :id");
        p.bindValue(":j", d.jour.toString(Qt::ISODate));
        p.bindValue(":id", d.idEquipement);
        p.exec();
    }
    return true;
}

bool DemandeEntretien::effacer(int idEquipement, QString *erreur)
{
    if (!preparerBase(erreur)) return false;
    QSqlQuery q;
    q.prepare("UPDATE EQUIPEMENT SET DEMANDE_ENTRETIEN = NULL WHERE ID_EQUIPEMENT = :id");
    q.bindValue(":id", idEquipement);
    if (!q.exec()) {
        if (erreur) *erreur = texteErreur(q);
        return false;
    }
    return true;
}

bool DemandeEntretien::estDuDomaine(const QString &poste)
{
    static const QRegularExpression re("techni|m[ée]can|maint|[ée]lectr|r[ée]par|entretien|r[ée]gleu",
                                       QRegularExpression::CaseInsensitiveOption);
    return re.match(poste).hasMatch();
}

// IA du planning : pour chaque jour à partir de aPartirDe (dimanche exclu, 14 jours au plus), on regarde les
// techniciens du domaine (sinon tous) du moins chargé au plus chargé, et on prend le premier créneau de
// DUREE_MINUTES pendant leur service, qui ne chevauche ni leurs autres entretiens ni un entretien de la même machine.
bool DemandeEntretien::planifier(DemandeEntretien &d, const QList<Technicien> &techniciens,
                                 const QList<DemandeEntretien> &dejaPlanifiees, const QDate &aPartirDe)
{
    QList<Technicien> candidats;
    for (const Technicien &t : techniciens) if (t.domaine) candidats << t;
    const bool horsDomaine = candidats.isEmpty();
    if (horsDomaine) candidats = techniciens;
    if (candidats.isEmpty()) return false;

    QHash<int, int> charge;   // entretiens déjà confiés à chaque technicien
    for (const DemandeEntretien &x : dejaPlanifiees)
        if (x.statut == "Planifiée" && x.idEquipement != d.idEquipement) charge[x.idTechnicien]++;
    std::stable_sort(candidats.begin(), candidats.end(), [&charge](const Technicien &a, const Technicien &b) {
        return charge.value(a.id) < charge.value(b.id);
    });

    auto occupe = [&](int idTech, const QDate &jour, const QTime &de, const QTime &a) {
        for (const DemandeEntretien &x : dejaPlanifiees) {
            if (x.statut != "Planifiée" || x.jour != jour || x.idEquipement == d.idEquipement) continue;
            if (x.idTechnicien != idTech) continue;
            if (de < x.fin && x.debut < a) return true;
        }
        return false;
    };

    for (int j = 0; j < 14; ++j) {
        const QDate jour = aPartirDe.addDays(j);
        if (jour.dayOfWeek() == 7) continue;
        for (const Technicien &t : candidats) {
            if (t.repos.contains(jour)) continue;
            // heures de service : celles du planning des employés, sinon la journée de l'atelier
            const bool connu = t.service.contains(jour);
            const QTime debutService = connu ? t.service.value(jour).first : QTime(8, 0);
            const QTime finService = connu ? t.service.value(jour).second : QTime(17, 0);
            QTime de = debutService;
            if (jour == QDate::currentDate()) {   // aujourd'hui : pas avant la prochaine demi-heure
                const QTime m = QTime::currentTime().addSecs(30 * 60);
                const QTime arrondi(m.hour(), m.minute() < 30 ? 30 : 0);
                const QTime prochain = m.minute() < 30 ? arrondi : QTime(qMin(23, m.hour() + 1), 0);
                if (prochain > de) de = prochain;
            }
            for (; de.isValid() && de.addSecs(DUREE_MINUTES * 60) <= finService && de < finService; de = de.addSecs(30 * 60)) {
                const QTime a = de.addSecs(DUREE_MINUTES * 60);
                if (a < de) break;   // passé minuit
                if (occupe(t.id, jour, de, a)) continue;
                d.jour = jour;
                d.debut = de;
                d.fin = a;
                d.idTechnicien = t.id;
                d.technicien = t.nom;
                const QLocale fr(QLocale::French);
                d.explication = QString("%1 (%2)%3, %4 entretien(s) déjà confié(s). Libre le %5 de %6 à %7%8.")
                                    .arg(t.nom, t.poste.isEmpty() ? QStringLiteral("employé") : t.poste,
                                         horsDomaine ? QStringLiteral(" : aucun technicien dans l'équipe, employé le moins chargé")
                                                     : QStringLiteral(" : technicien le moins chargé"))
                                    .arg(charge.value(t.id))
                                    .arg(fr.toString(jour, "dddd d MMMM"), de.toString("HH:mm"), a.toString("HH:mm"),
                                         connu ? QString(", pendant son service (%1 – %2)").arg(debutService.toString("HH:mm"),
                                                                                                 finService.toString("HH:mm"))
                                               : QStringLiteral(" (pas encore de planning cette semaine : journée de l'atelier)"));
                if (d.urgente) d.explication.prepend("Demande urgente : premier créneau possible. ");
                return true;
            }
        }
    }
    return false;
}
