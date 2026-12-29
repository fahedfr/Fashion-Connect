#ifndef VISAGE_H
#define VISAGE_H

// =============================================================================
//  MODULE VISAGE (Face ID) - partie MÉTIER
//  - Visage        : empreintes des visages des employés dans Oracle (colonne EMPLOYE.VISAGE)
//                    et comparaison de deux empreintes ;
//  - MoteurVisage  : OpenCV (modèles YuNet + SFace) : trouve le visage dans une image
//                    de la webcam et calcule son empreinte (128 nombres).
//  On garde seulement l'empreinte, jamais la photo.
//  La partie graphique (fenêtre de la caméra) est dans visageinterface.h / .cpp.
// =============================================================================

#include <QImage>
#include <QList>
#include <QRectF>
#include <QString>
#include <QVector>
#include <memory>

// Un employé qui a enregistré son visage
struct EmpreinteEmploye
{
    int id = 0;
    QString login, nom;
    QVector<float> empreinte;
};

// Un Face ID enregistré, pour la page « Gérer les Face ID » (sans l'empreinte)
struct InfoVisage
{
    int id = 0;
    QString login, nom, poste;
};

class Visage
{
public:
    static void preparerBase();                                        // ajoute EMPLOYE.VISAGE si besoin (attribut)
    static bool enregistrer(int idEmploye, const QVector<float> &empreinte);
    static bool effacer(int idEmploye);
    static bool aUnVisage(int idEmploye);
    static QList<EmpreinteEmploye> empreintes();                       // les employés qui ont un visage enregistré
    static QList<InfoVisage> liste();                                  // page « Gérer les Face ID » (triée par nom)
    static bool estAdministrateur(int idEmploye);                      // seul un administrateur gère les Face ID

    // ressemblance de deux empreintes (cosinus) : 1 = identiques ; même personne à partir de SEUIL
    static double ressemblance(const QVector<float> &a, const QVector<float> &b);
    // un visage = un seul compte : l'autre employé (pas idEmploye) qui a déjà ce visage, id = 0 si personne
    static EmpreinteEmploye dejaUtilisePar(const QVector<float> &empreinte, int idEmploye);
    static EmpreinteEmploye dejaUtilisePar(const QVector<float> &empreinte, int idEmploye, const QList<EmpreinteEmploye> &parmi);
    static constexpr double SEUIL = 0.40;                              // modèle SFace : 0,363 conseillé, un peu plus strict

    static QString versTexte(const QVector<float> &empreinte);         // stockage dans Oracle
    static QVector<float> depuisTexte(const QString &texte);
};

class MoteurVisage
{
public:
    static MoteurVisage &instance();     // les modèles ne sont chargés qu'une fois
    bool pret() const;
    QString erreur() const;              // pourquoi le moteur n'est pas prêt (modèle introuvable...)

    // Analyse une image de la webcam : nombre de visages, cadre du plus grand,
    // et son empreinte si demandée. false si aucun visage.
    bool analyser(const QImage &image, int *nbVisages, QRectF *cadre, QVector<float> *empreinte);

private:
    MoteurVisage();
    ~MoteurVisage();
    struct Interne;
    std::unique_ptr<Interne> d;
};

#endif // VISAGE_H
