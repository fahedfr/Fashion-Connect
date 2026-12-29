#ifndef PRODUITINTERFACE_H
#define PRODUITINTERFACE_H

// =============================================================================
//  MODULE PRODUIT - partie GRAPHIQUE (interface)
//
//  Organisation du module Produits (dossier produit/) :
//    - produit.h / produit.cpp                   : partie MÉTIER, classe Produit
//                                                  (SQL Oracle, IA saison, tendances, stock par couleur,
//                                                   facture pro forma, demande de production)
//    - produitinterface.h / produitinterface.cpp : partie GRAPHIQUE
//                                                  (cartes, formulaire, détail, dessin et impression
//                                                   du catalogue et de la facture pro forma,
//                                                   demande de production envoyée en notification)
//
//  Les méthodes de la page Produits (on_btnAjouter_clicked, afficherProduits, formulaire, detail...)
//  sont déclarées dans mainwindow.h (zone MODULE PRODUIT) et écrites dans produitinterface.cpp.
//  Ce fichier déclare les outils graphiques qu'elles utilisent.
// =============================================================================

#include "excelmaison.h"
#include "produit.h"

#include <QColor>
#include <QWidget>
#include <QDateTime>
#include <QIcon>
#include <QPointF>
#include <QFont>
#include <QImage>
#include <QList>
#include <QMap>
#include <QPixmap>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

class QComboBox;
class QEvent;
class QMouseEvent;
class QPaintEvent;
class QFrame;
class QLabel;
class QPainter;
class QDialog;
class QPushButton;
class QRectF;
class QPrinter;
class QPushButton;
class QRectF;
class QScrollArea;
class QVBoxLayout;

namespace ProduitInterface {

// =============================================================================
// OUTILS DE L'INTERFACE
// =============================================================================

// Couleurs proposées : Produit::COULEURS (nom affiché, code de la pastille)
inline const auto &COULEURS = Produit::COULEURS;

// Saisons : code enregistré dans SAISON (sans accent, proposé par Produit::predireSaison), nom affiché, couleur du badge
struct Saison { QString code, nom, couleur; };
inline const QList<Saison> SAISONS = {{"Printemps", "Printemps", "#3F7A58"},
                                      {"Ete", "Été", "#B9561A"},
                                      {"Automne", "Automne", "#B9561A"},
                                      {"Hiver", "Hiver", "#1DA19F"}};

QColor lireCouleur(QString texte);                     // "#13878A" ou "1A8F8A" -> couleur (invalide si incorrect)
QString nomProche(const QColor &c);                    // nom d'une couleur d'après sa teinte : "Vert foncé"...
QString codeCouleur(const QString &nom);               // code connu d'une couleur (Produit::codeCouleur)
QString cheminImage(const QString &image);             // chemin complet ou fichier des ressources (":/icons/...")
QPixmap vignette(const QString &chemin, int l, int h); // image recadrée, coins du haut arrondis
// Photos des articles : fond retiré par l'IA (même masque que la recoloration), article plus petit et centré
// sur un fond uni, pareil pour toutes les cartes (Produits, catalogue, Atelier).
inline const QColor FOND_PHOTO("#F3EDE3");
QImage sansFond(const PhotoIa &ia, const QImage &img);   // img = ia.image ou sa version recolorée
QImage recadrerSurArticle(const QImage &img);         // partie visible de l'image (sans le fond transparent)
QImage articleDetoure(const QString &image);             // photo sans fond, recadrée sur l'article (en cache)
void dessinerArticle(QPainter &p, const QRectF &zone, const QImage &article, double part = 0.82);
QString sansAccents(const QString &texte);             // "Été" -> "ete" (recherche sans accents)
void choisirDansListe(QComboBox *liste, const QString &valeur);
// Liste déroulante : valeurs de base + valeurs de la base Oracle + "+ Nouvelle …" en dernier
void preparerListe(QComboBox *liste, QStringList valeurs, const QStringList &deLaBase,
                   const QString &quoi, QWidget *page);

// =============================================================================
// DESSIN ET IMPRESSION (catalogue, facture pro forma)
// =============================================================================

namespace dessin {

inline const QColor TEAL("#0F6F74");
inline const QColor TEAL_CLAIR("#13878A");
inline const QColor TEXTE("#16363A");
inline const QColor GRIS("#1DA19F");
inline const QColor BORD("#EAE2D5");
inline const QColor FOND("#FAF6EF");
inline const QColor ORANGE("#E2712B");

QFont police(int taillePx, bool gras = false);
QString couper(const QPainter &p, const QString &t, qreal largeur);   // texte coupé avec "…"
QString dt(double v);                                                  // 12.5 -> "12.500 DT"
QColor fondSaison(const QString &s);
QColor couleurSaison(const QString &code);
void dessinerPhoto(QPainter &p, const QRectF &zone, const QString &image);

} // namespace dessin

// ---------- Classe de base : un document imprimable ----------
// Chaque document dessine ses pages dans un repère fixe LARGEUR x HAUTEUR (feuille A4 à 150 ppp).
// Sorties : aperçu, PDF, PNG et imprimante.
class DocumentImprimable
{
public:
    static constexpr int LARGEUR = 1240;
    static constexpr int HAUTEUR = 1754;

    virtual ~DocumentImprimable() = default;
    virtual int nombrePages() const = 0;
    virtual void dessinerPage(QPainter &p, int page) const = 0;
    virtual QString titreDocument() const = 0;
    // Version Excel du document (vide = pas de choix « Excel » dans la page Imprimer)
    virtual QList<ExcelMaison::Feuille> feuillesExcel() const { return {}; }
    // Documents séparables (ex : une fiche par client) : la page Imprimer propose alors « un fichier PDF par ... »
    struct Partie { QString nom; std::shared_ptr<DocumentImprimable> document; };
    virtual QList<Partie> parties() const { return {}; }
    // Ce que dit l'aperçu quand il n'y a aucune page
    virtual QString siVide() const { return "Rien à imprimer."; }

    QImage imagePage(int page, double echelle = 1.0) const;
    bool exporterPdf(const QString &fichier, int copies, QString *erreur) const;
    QStringList exporterPng(const QString &fichier, int copies, QString *erreur) const;
    bool imprimer(QPrinter &imprimante, int copies, QString *erreur) const;

private:
    void dessinerToutesLesPages(QPainter &p, int copies, const std::function<bool()> &nouvellePage) const;
};

// ---------- Catalogue : 9 paquets par page A4 (3 x 3) ----------
class CatalogueImprimable : public DocumentImprimable
{
public:
    static constexpr int PAR_PAGE = 9;

    CatalogueImprimable(const QList<Produit> &produits, const QString &titre);

    int nombrePages() const override { return qMax(1, (int(m_produits.size()) + PAR_PAGE - 1) / PAR_PAGE); }
    QString titreDocument() const override { return m_titre; }
    void dessinerPage(QPainter &p, int page) const override;

private:
    void dessinerCarte(QPainter &p, const QRectF &r, const Produit &prod) const;

    QList<Produit> m_produits;
    QString m_titre;
    QMap<int, QString> m_fournisseurs;   // ID_FOURNISSEUR -> nom
};

// =============================================================================
// ÉLÉMENTS COMMUNS DES PAGES (même style que « Nouvelle commande »)
// =============================================================================

QFrame *creerEntete(const QString &titre, const QString &sousTitre, const QString &pastille);
QFrame *creerCarte(const QString &titre, QWidget *aDroite = nullptr);
QVBoxLayout *corpsCarte(QFrame *carte);
QWidget *creerChamp(const QString &libelle, QWidget *w);
QFrame *creerBarreBas(const QString &libelle, QLabel *valeur, const QList<QPushButton *> &boutons);
QPushButton *creerBouton(const QString &texte, const char *style);   // "annulerBas", "enregistrerBas", "dangerBas"
QScrollArea *creerDefilement(QWidget *contenu);

// Page d'impression commune (catalogue, facture pro forma) : aperçu des feuilles A4 + carte « Réglages ».
// Renvoie la fonction qui recalcule l'aperçu (à appeler quand une option change).
using CreerDocument = std::function<std::shared_ptr<DocumentImprimable>(QString *resume)>;
std::function<void()> pageImpression(QWidget *page, const QString &titreTexte, const QString &sousTitre,
                                     const QString &pastille, const QList<QWidget *> &options,
                                     const CreerDocument &creer, const QString &nomFichier,
                                     const std::function<void()> &fermer, QWidget *aGauche = nullptr);

// Taille d'une fenêtre : la taille voulue, réduite seulement si l'ÉCRAN est plus petit (jamais d'après la taille
// de la fenêtre parente : ouverte depuis une petite fenêtre, elle devenait minuscule). La taille voulue est
// gardée (propriété « tailleVoulue ») : main.cpp la réapplique et recentre la fenêtre à l'affichage.
void tailleFenetre(QWidget *fenetre, int largeur, int hauteur);

// Même rendu sur tous les PC pour les champs à flèches et les listes déroulantes (style Fusion)
void styleFusion(QWidget *racine);

// Feuille de style des pages du module (formulaire, détail, impression)
extern const char *const STYLE_FORMULAIRE;

// =============================================================================
// COULEURS DISPONIBLES (métier innovant : une seule photo, l'IA la recolore)
// Le calcul est dans Produit::preparerPhoto / Produit::recolorer (produit.cpp).
// =============================================================================

struct ApercuCouleurs;   // photo préparée pour l'IA + images déjà recolorées (défini dans produitinterface.cpp)

// Rangée de vignettes, une par couleur (comme sur les sites des boutiques)
// quandChoisi(i) : clic sur une vignette ; retirer : petit lien sous chaque couleur ajoutée (formulaire)
QWidget *creerRangeeCouleurs(ApercuCouleurs &apercu, const QList<Produit::Couleur> &couleurs, int choisi,
                             int l, int h, const std::function<void(int)> &quandChoisi,
                             const std::function<void(int)> &retirer = nullptr, QWidget *aLaFin = nullptr);
// Fenêtre « Ajouter une couleur » : palette, code hexadécimal, nom, aperçu recoloré. false = annulé
bool demanderCouleur(QWidget *parent, ApercuCouleurs &apercu, Produit::Couleur &resultat);

// =============================================================================
// TENDANCES : anneau en pourcentages (même style que « Répartition des commandes »)
// Anneau à gauche, légende à droite (pastille, nom, pourcentage).
// Au centre : la part la plus vendue, ou la part survolée (anneau ou légende).
// =============================================================================
class AnneauTendance : public QWidget
{
public:
    explicit AnneauTendance(QWidget *parent = nullptr);

    // liste = classement (Produit::Stat) ; couleursReelles = pastilles avec le code hexadécimal de la couleur
    // maxParts = parts affichées, le reste est regroupé dans « Autres »
    void setDonnees(const QList<Produit::Stat> &liste, bool couleursReelles, int maxParts);
    void setMessageVide(const QString &message) { m_vide = message; update(); }

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *) override;

private:
    struct Part { QString nom; int n = 0; QColor couleur; };
    QList<Part> m_parts;
    int m_total = 0;
    int m_survol = -1;
    QString m_vide = "Aucune vente pour le moment";

    QRectF zoneAnneau() const;
    QRectF ligneLegende(int i) const;
    int partSous(const QPointF &pos) const;
    int pourcentage(int i) const;
};

} // namespace ProduitInterface


// #############################################################################
//  DEVIS, VENTES, FACTURE : documents, e-mails, icônes (fenêtres : méthodes de MainWindow)
// #############################################################################

// =============================================================================
//  MODULE PRODUIT - DEVIS (partie GRAPHIQUE)
//
//    - DevisImprimable   : le devis en A4 (même présentation que le catalogue : bandeau turquoise,
//                          logo, cartes des articles avec la photo dans la couleur choisie), coordonnées
//                          du client, remise, total, CACHET de Dar el San3aa (date et heure) et QR code
//                          qui ouvre la page « Confirmer / Refuser ».
//    - FactureImprimable : la facture de la commande livrée (signature du client + cachet).
//    - e-mails du devis et de la facture (HTML), PDF enregistrés dans le dossier devis/ et factures/.
//
//  Les fenêtres (devis, liste des devis, « Fabriquer », facture) sont des méthodes de MainWindow
//  (déclarées dans mainwindow.h, zone MODULE PRODUIT) écrites dans devisinterface.cpp.
//  Le métier (table DEVIS, confirmation -> commande, fabrication) est dans devis.h / devis.cpp.
// =============================================================================




class Commande;
class QPainter;

#ifdef AVEC_COMMANDE
// Ce que le client paie, et comment c'est calculé (lignes par couleur, total avant / après remise)
struct CalculVente
{
    QList<LigneDevis> lignes;
    double brut = 0, remisePct = 0, montantRemise = 0, total = 0;
    QString remise;                 // « 5 % » ("" = pas de remise)
    QString devis;                  // devis d'origine ("" = commande sans devis)
};
#endif

namespace DevisUi {

// Icônes dessinées dans le thème (check, croix, e-mail, document, facture, camion, roue dentée, lien...)
QPixmap icone(const QString &nom, const QColor &couleur, int taille);
QIcon iconeQt(const QString &nom, const QString &couleur);
QStringList iconesMail();                               // « cid|chemin.png » pour les e-mails (pas d'émoji)
#ifdef AVEC_COMMANDE
QString tableCalculHtml(const QList<LigneDevis> &lignes, double brut, const QString &remise, double montantRemise,
                        double total);                  // e-mails
QString calculTexteRiche(const QList<LigneDevis> &lignes, double brut, const QString &remise, double montantRemise,
                         double total);                 // fenêtres de l'application
CalculVente calculCommande(const QString &idCommande);
QString corpsMailDocument(const QString &type, const Commande &c);   // « bc » / « bl »
#endif

#ifdef AVEC_COMMANDE
// Outils partagés avec le module Fournisseurs (achats : même présentation que les ventes)
void enTeteDocument(QPainter &p, const QString &titre, const QString &ligne2, const QString &ligne3);
void cadreDocument(QPainter &p, const QRectF &r, const QString &titre, const QStringList &lignes, bool premiereEnGras);
void piedDocument(QPainter &p, const QString &texte, int page, int pages);
QPushButton *etapeVente(const QString &texte, const QString &style, const QString &icone, const QString &aide);
QString gabaritMail(const char *cidIcone, const QString &titre, const QString &corps);
QString boutonMail(const QString &lien, const QString &texte, const char *cid, bool plein, const QString &couleur);
QString montant(double v);                           // 1 140,000
bool emailValide(const QString &email);
#endif

// Cachet rond de Dar el San3aa (encre bleue, légèrement penché) : texte autour, mot, date et heure au centre
void dessinerCachet(QPainter &p, const QPointF &centre, qreal rayon, const QString &mot, const QDateTime &quand,
                    qreal angle = -12);
// Photo de l'article dans la couleur demandée (IA de recoloration de Produit, gardée en mémoire)
QImage photoCouleur(int idProduit, const QString &couleurCode);
QString dossierDocuments(const QString &sousDossier);   // devis/ ou factures/ à côté de l'exécutable
QFrame *fenetreDocument(QDialog &f, const QString &titre, int largeur, int hauteur, QWidget *parent);   // style Produits

#ifdef AVEC_COMMANDE
QString sujetMailDevis(const Devis &d);
QString corpsMailDevis(const Devis &d, const QString &lien);
QString numeroFacture(const QString &idCommande);       // CMD-006 -> FAC-006
QString corpsMailFacture(const Commande &c, const QString &numero, const QString &animation = QString());
#endif

} // namespace DevisUi

#ifdef AVEC_COMMANDE
// ---------- Devis : cartes des articles (2 rangées sur la 1re page, 3 ensuite), totaux et cachet ----------
class DevisImprimable : public ProduitInterface::DocumentImprimable
{
public:
    explicit DevisImprimable(const Devis &d, const QString &lien = QString());

    int nombrePages() const override { return int(m_pages.size()); }
    QString titreDocument() const override { return "Devis " + m_d.numero + " — " + m_d.client; }
    void dessinerPage(QPainter &p, int page) const override;

private:
    struct Page { int debut = 0, nombre = 0; bool coordonnees = false, totaux = false; };
    static constexpr qreal H_CARTE = 380;   // hauteur d'une carte d'article
    void dessinerCarte(QPainter &p, const QRectF &r, int index) const;
    qreal dessinerTotaux(QPainter &p, qreal y) const;

    Devis m_d;
    QString m_lien;
    QList<Page> m_pages;
    QList<QImage> m_photos;   // une par ligne
    qreal m_hLigneCalcul = 32;  // hauteur d'une ligne du « Détail du calcul »
    qreal m_hBloc = 300;        // hauteur du bloc du bas (calcul, cachet, QR code)
};

// ---------- Bon de commande / bon de livraison (dessins du module Commandes) dans l'aperçu commun ----------
class DocumentCommande : public ProduitInterface::DocumentImprimable
{
public:
    DocumentCommande(const QString &type, const QString &idCommande);   // type : « bc » ou « bl »
    bool estValide() const { return m_valide; }
    int nombrePages() const override { return 1; }
    QString titreDocument() const override;
    void dessinerPage(QPainter &p, int page) const override;

private:
    QString m_type;
    bool m_valide = false;
    std::shared_ptr<Commande> m_commande;
};

// ---------- Facture : une page A4 ----------
class FactureImprimable : public ProduitInterface::DocumentImprimable
{
public:
    explicit FactureImprimable(const QString &idCommande);
    bool estValide() const { return m_valide; }

    int nombrePages() const override { return 1; }
    QString titreDocument() const override { return "Facture " + m_numero + " — " + m_client; }
    void dessinerPage(QPainter &p, int page) const override;

private:
    bool m_valide = false;
    QString m_numero, m_idCommande, m_numLivraison, m_devis, m_client, m_email, m_tel, m_adresse;
    QString m_paiement, m_livreur, m_statut;
    QString m_mfClient, m_mode;   // matricule fiscal du client (professionnel), mode de règlement
    QDate m_date, m_dateCommande;
    QDateTime m_quand;            // date et heure du cachet (signature de réception)
    QList<LigneDevis> m_lignes;   // une ligne par produit et couleur
    double m_brut = 0, m_remisePct = 0, m_total = 0;
    QImage m_signature;
};

// ---------- Facture d'avoir : une page A4, même présentation que la facture (commande/avoirs.cpp) ----------
class AvoirImprimable : public ProduitInterface::DocumentImprimable
{
public:
    struct Ligne { QString produit; int paquets = 0; double prixHt = 0; };
    QString numero, numFacture, idCommande, client, adresse, telephone, mfClient, motif, remboursement;
    QDate date, dateFacture;
    QList<Ligne> lignes;               // paquets rendus (vide : avoir sur montant)
    double ht = 0, totalFactureHt = 0;
    bool remisEnStock = false;

    int nombrePages() const override { return 1; }
    QString titreDocument() const override { return "Facture d'avoir " + numero + " — " + client; }
    void dessinerPage(QPainter &p, int page) const override;
};


#endif
#endif // PRODUITINTERFACE_H
