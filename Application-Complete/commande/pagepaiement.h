#ifndef PAGEPAIEMENT_H
#define PAGEPAIEMENT_H

// =============================================================================
//  PAGE « GLISSER POUR PAYER » : ouverte sur le téléphone du client par le bouton de l'e-mail
//    /p/CMD-001/<jeton>  ->  il choisit son moyen de paiement, glisse le bouton, son reçu s'imprime.
//    L'application n'encaisse PAS d'argent en ligne : le choix est transmis à la boutique, qui encaisse
//    puis passe la commande à « Payé ». Aucun numéro de carte n'est demandé.
// =============================================================================
#include "recuanime.h"
#include <QByteArray>
#include <QStringList>

namespace PagePaiement {
QString polices(const QString &texte, const QString &titre);       // CSS : polices de l'application, dans la page
QString signature(const QString &lien);                            // bouton animé : cachet et signature du client
QStringList modes();                                               // moyens proposés au client
// annonce : moyen déjà choisi par le client ("" = pas encore)
QString html(const DonneesRecu &d, const QString &adresse, const QString &annonce, double seuilEspeces);
// ---- pages du LIVREUR (même style) ----
QString entete(const QString &titre, const QString &sousTitre);    // bandeau, zellige, polices ; à finir par « </main></body></html> »
// remise du colis : encaissement, nom de la personne, signature. modePrevu : moyen annoncé par le client
QString livraison(const DonneesRecu &d, const QString &adresse, const QString &retour, const QStringList &modes,
                  const QString &modePrevu, double seuilEspeces);
// vérifie la réponse du client ; "" + texte à enregistrer (« Chèque · 123 BIAT ») si OK, sinon le message
QString lireChoix(const QByteArray &json, double total, double seuilEspeces, QString *choix);
}

#endif // PAGEPAIEMENT_H
