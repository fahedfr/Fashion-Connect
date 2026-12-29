#ifndef AIDE_H
#define AIDE_H

// =============================================================================
//  Module Aide : « Darsan3aa chat bot » (partie MÉTIER)
//
//  Le chatbot répond SANS Internet et SANS jeton dans la grande majorité des cas :
//    1. une base de connaissances de l'application (questions / mots-clés / réponses
//       en français, en arabe ET en anglais), cherchée par mots-clés (accents, pluriels et
//       article arabe « ال » ignorés) ;
//    2. les chiffres en direct lus dans Oracle (articles, commandes, clients...) ;
//    3. seulement si rien ne correspond : une petite IA gratuite Hugging Face
//       (le MÊME jeton que l'essayage, « Réglages IA »), réponse courte (200 jetons
//       maximum) et gardée en cache : la même question ne coûte plus rien.
//
//  Apprentissage avec les notes (QSettings « DarElSanaa / Chatbot ») :
//    - chaque échange garde ses mots et la réponse choisie ;
//    - une bonne note (4-5 étoiles, ou « Oui ») renforce le lien mot -> réponse ;
//    - une mauvaise note (1-2 étoiles, ou « Non ») l'affaiblit : la fois suivante,
//      la même question mène à une autre réponse ou à l'IA ; une réponse de l'IA
//      mal notée est retirée du cache ; la question est gardée dans « à revoir ».
// =============================================================================

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

class QNetworkAccessManager;

// Une entrée de la base de connaissances
struct SujetAide {
    QString id;
    QString module;       // accueil, employes, produits, commandes, clients, fournisseurs, equipements, stock, atelier, general
    QString questionFr, questionAr;
    QString motsFr, motsAr;   // mots-clés séparés par des espaces
    QString reponseFr, reponseAr;   // HTML simple ; {produits}, {commandes}... = chiffres en direct
    QString questionEn, motsEn, reponseEn;   // anglais (rempli dans Aide::sujets depuis une table à part)
};

// Résultat d'une recherche dans la base
struct ReponseAide {
    QString texte;            // HTML prêt à afficher
    QString sujet;            // id du sujet ("" = pas trouvé, "ia" = réponse de l'IA)
    double score = 0;
    QStringList suggestions;  // ids des sujets proches (affichés en questions cliquables)
    bool sure = false;        // false = le bot n'est pas sûr (propose l'IA / des suggestions)
};

class Aide : public QObject
{
    Q_OBJECT
public:
    explicit Aide(QObject *parent = nullptr);

    static const QVector<SujetAide> &sujets();
    static const SujetAide *sujet(const QString &id);
    // langue = Langue::Code (0 français, 1 arabe, 2 anglais)
    static QString question(const SujetAide &s, int langue) { return choisir(langue, s.questionFr, s.questionAr, s.questionEn); }
    static QString choisir(int langue, const QString &fr, const QString &ar, const QString &en)
    { return langue == 1 ? ar : langue == 2 && !en.isEmpty() ? en : fr; }

    // questions préparées : celles du module affiché d'abord, puis des questions générales
    static QStringList questionsPreparees(const QString &module, int nombre = 4);

    // réponse locale (0 jeton) ; module = page affichée (petit bonus pour ses sujets)
    ReponseAide repondre(const QString &question, const QString &module, int langue) const;
    ReponseAide repondreSujet(const QString &id, int langue) const;   // clic sur une question préparée

    // IA gratuite (Hugging Face) quand la base ne sait pas
    static QString jeton();                    // même jeton que l'essayage (Réglages IA)
    static void setJeton(const QString &jeton);
    static bool iaDisponible() { return !jeton().isEmpty(); }
    void demanderIa(const QString &question, const QString &module, int langue);

    // apprentissage : un échange = une question + la réponse donnée
    void noterEchange(const QString &question, const QString &sujet, int etoiles);   // 1..5

    static QString normaliser(const QString &texte);   // minuscules, sans accents, arabe simplifié
    static QStringList mots(const QString &texte);     // mots utiles (sans « le, de, comment... »)

signals:
    void reponseIa(const QString &texteHtml, const QString &question);
    void echecIa(const QString &message);

private:
    QString remplirChiffres(QString texte) const;
    QString contexteIa(const QString &question, int langue) const;
    void appelerModele(const QString &question, const QString &systeme, int langue, int essai);

    QNetworkAccessManager *m_reseau = nullptr;
};

#endif // AIDE_H
