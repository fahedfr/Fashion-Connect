#ifndef LANGUE_H
#define LANGUE_H

// =============================================================================
//  Module Langue : français / arabe / anglais pour TOUTE l'application
//
//  - Le code de tous les modules reste écrit en français (aucun texte à changer).
//  - En arabe, chaque texte affiché est traduit au moment où il s'affiche, grâce au
//    dictionnaire langue/fr_ar.tsv (une ligne = « texte français <TAB> traduction arabe »).
//    Pour corriger ou ajouter une traduction : modifier ce fichier, puis recompiler.
//  - Ce qui est traduit : libellés, boutons, cases, onglets, titres des fenêtres, messages,
//    infobulles, listes déroulantes, tableaux, menus, graphiques, textes dessinés (cartes,
//    badges, PDF, impressions, catalogue, devis, factures...).
//  - Les données (valeurs lues dans les tableaux, listes déroulantes) gardent leur texte
//    français dans le code : seule l'AFFICHAGE change. Aucune requête SQL n'est touchée.
//  - Le choix est gardé (QSettings) : l'application redémarre dans la dernière langue choisie.
// =============================================================================

#include <QString>
#include <type_traits>
#include <utility>

class QApplication;
class QPainter;
class QWidget;

namespace Langue {

enum Code { Francais, Arabe, Anglais };   // anglais : dictionnaire langue/fr_en.tsv

void initialiser(QApplication &app);   // main.cpp : charge le dictionnaire et la langue enregistrée
Code courante();
bool arabe();
bool anglais();
void changer(Code langue);             // change la langue de toute l'application (fenêtres ouvertes comprises)
void traduireVisibles();                 // traduit tout ce qui est affiché, avant de redessiner

QString tr(const QString &texte);      // traduit un texte (simple ou HTML) dans la langue courante
QString html(const QString &texte);    // traduit seulement le texte d'un document HTML (pas les balises)

// Texte français d'origine d'un libellé / bouton (pour le code qui relit le texte affiché)
QString texteOriginal(const QWidget *w);
// Nom venu de la base (client, fournisseur, article) : « Emballages Plus » reste tel quel, pas « Packaging More »
void nomPropre(const QString &nom);
// Ne jamais traduire ce widget (ni ses enfants) : ex. boutons FR / عربي
void ignorer(QWidget *w);

// ---- Textes dessinés avec QPainter (cartes, graphiques, PDF, impressions) ----
// Langue::drawText(p, ...) = p.drawText(...) avec le texte traduit (mêmes paramètres que QPainter::drawText)
namespace detail {
template <typename T>
decltype(auto) argument(T &&valeur)
{
    using D = std::decay_t<T>;
    if constexpr (std::is_convertible_v<T, QString> && !std::is_same_v<D, std::nullptr_t>
                  && !std::is_arithmetic_v<D> && !std::is_enum_v<D>)
        return QString(Langue::tr(QString(std::forward<T>(valeur))));
    else
        return std::forward<T>(valeur);
}
}   // namespace detail

template <typename Peintre, typename... A>
void drawText(Peintre &p, A &&...arguments)
{
    p.drawText(detail::argument(std::forward<A>(arguments))...);
}

}   // namespace Langue

#endif   // LANGUE_H
