#ifndef RECUANIME_H
#define RECUANIME_H

// =============================================================================
//  REÇU ANIMÉ des e-mails de paiement
//    la carte glisse dans le terminal -> traitement -> coche -> le reçu s'imprime et s'enroule.
//    Un e-mail n'exécute aucun script : l'animation est une image GIF, dessinée pour CHAQUE client
//    (son nom, sa commande, ses articles, son total), puis affichée dans l'e-mail (« cid:recu »).
// =============================================================================
#include <QDate>
#include <QImage>
#include <QList>
#include <QPair>
#include <QString>
#include <functional>

class QObject;
class Commande;

struct DonneesRecu
{
    QString client, commande, facture;      // facture vide = pas encore de facture
    QString paiement;                       // « Payé », « À crédit », « En attente »
    QString mode;                           // « Espèces », « Chèque »... (vide = inconnu)
    double total = 0;                       // net à payer TTC
    QDate date;
    QList<QPair<QString, QString>> lignes;  // « Robe × 2 », « 240,000 »
    bool paye() const { return paiement == QStringLiteral("Payé"); }
};

namespace RecuAnime {

constexpr int LARGEUR = 480, HAUTEUR = 600;

bool ecrireGif(const DonneesRecu &d, const QString &chemin);
// Fabrique le GIF en arrière-plan (la fenêtre ne se fige pas), puis appelle « pret » avec son chemin ("" = échec)
void preparer(QObject *parent, const DonneesRecu &d, const std::function<void(const QString &)> &pret);
// <img cid:recu> avec le texte de remplacement ; lien : page « Glisser pour payer » (bouton sous l'image)
QString baliseHtml(const DonneesRecu &d, const QString &lien = QString());

// ---- e-mail du LIVREUR : le camion part de l'atelier et arrive chez le client (« cid:trajet ») ----
struct Trajet { QString commande, client, adresse, montant; bool aEncaisser = true; };
constexpr int HAUTEUR_TRAJET = 300;
bool ecrireGifTrajet(const Trajet &d, const QString &chemin);
void preparerTrajet(QObject *parent, const Trajet &d, const std::function<void(const QString &)> &pret);

} // namespace RecuAnime

DonneesRecu donneesRecu(const Commande &c);                      // commande.cpp : lit la commande enregistrée

#endif // RECUANIME_H
