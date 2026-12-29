#ifndef FOURNISSEURINTERFACE_H
#define FOURNISSEURINTERFACE_H

// MODULE FOURNISSEURS - partie GRAPHIQUE (interface) : StarRating (étoiles) et la page
// Fournisseurs (widget promu dans mainwindow.ui). La partie métier (SQL) est dans fournisseur.h.

#include "fournisseur.h"
#include "produitinterface.h"   // documents A4 (aperçu, PDF, imprimante), cachet, icônes, e-mails

#include <QPixmap>
#include <QWidget>
#include <QVector>
#include <QString>

#include <functional>

class QCheckBox;
class QLabel;
class QComboBox;
class QFrame;
class QPushButton;
class QTableWidget;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;   // une seule interface : mainwindow.ui
}
QT_END_NAMESPACE

// Small 5-star rating widget (painted with QPainter, no image needed).
//  - click a star to rate, click the current rating again to clear it
//  - hover shows a preview of the rating
//  - setReadOnly(true) turns it into a pure display
class StarRating : public QWidget
{
    Q_OBJECT

public:
    explicit StarRating(int rating = 0, QWidget *parent = nullptr);

    int rating() const { return m_rating; }
    void setRating(int rating);
    void setReadOnly(bool readOnly);

    QSize sizeHint() const override;

signals:
    void ratingChanged(int rating);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    int starAt(const QPoint &pos) const;
    void updateToolTip();

    static constexpr int kStars = 5;
    static constexpr int kStarSize = 16;
    static constexpr int kGap = 3;

    int m_rating = 0;
    int m_hover = 0;
    bool m_readOnly = false;
};

// Page "pageFournisseurs" de mainwindow.ui (widget promu en Fournisseurs)
class Fournisseurs : public QWidget
{
    Q_OBJECT

public:
    explicit Fournisseurs(QWidget *parent = nullptr);
    ~Fournisseurs();

    // --- Integration in the shared MainWindow ---
    void init(Ui::MainWindow *ui);            // called once by MainWindow after setupUi()
    void refreshFromDb();                     // reload from Oracle and redraw the table
    void setSearchText(const QString &text);  // driven by the shared top search box

    // --- ACHATS (onglet « Achats » de la liste) : même parcours que les ventes, on reçoit ---
    //   Demande d'achat -> Bon de commande -> Réceptionner / Bon de réception -> Facture (à payer / payée)
    void initialiserAchats();                 // onglets « Fournisseurs | Achats » + page des achats
    void basculerAchats(bool achats);
    void afficherAchats();
    void avancerAchat(const QString &numero);  // mur « à faire » de l'accueil : acceptée, puis reçue, puis payée
    void reponseAchatRecue(const QString &numero, const QString &evenement);   // le fournisseur a cliqué le lien
    // branchés par MainWindow : cloche de l'application, page Stock à relire
    std::function<void(const QString &cle, const QString &titre, const QString &message, const QString &categorie)> notifier;
    std::function<void()> stockModifie;

protected:
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    void reloadFromDb();
    void fillSupplierTable();
    void refreshSupplierTable();
    void fillActivity();
    void placeHeaderCheckbox();
    void updateResponsiveLayout();    // narrow window: side cards go below the table
    void updateAverageRating();
    void setupAddSupplierPage();       // page entière (ajout ET modification), comme « Nouvel article »
    void remplirFormulaire(const SupplierData *s);   // nullptr = nouveau fournisseur
    void enregistrerFormulaire();
    void ajouterLigneTelephone(const QString &telephone);
    void showAddSupplierPage();
    void hideAddSupplierForm();
    void placeAddForm();               // positions the form widgets (called on every resize)
    void applyCommandeLook();          // sizes, fonts and background shared with the Commandes page
    void exportPdf();
    void ouvrirChrono();               // Arduino : chrono de production (arduino/chronointerface.cpp)
    void imprimerAchats();             // mode Achats : l'utilisateur choisit l'achat et l'étape à imprimer                  // "Exporter PDF" (Actions rapides) : the list shown on the page
    void viewSupplier(const QString &supplierId);
    void editSupplier(const QString &supplierId);
    void deleteSupplier(const QString &supplierId);

    // --- Filters, statistics and activity (Fournisseurs page) ---
    void setupFilters();               // month + year filter, removed buttons, layout
    void rebuildYearFilter();          // years found in the data
    void updateStatCards();            // total / actifs / en attente
    void updateTypeDistribution();     // donut chart + legend "Répartition par type"
    void updateRatingCard();           // carte « Évaluation » : répartition des notes + moyenne
    void undoActivity(int entryId);    // "Annuler" of the Activité récente card

    // --- ACHATS ---
    void editerDemandeAchat(const QString &numero = QString());
    void imprimerDemandeAchat(const QString &numero);
    void envoyerDemandeAchat(const QString &numero, int attente = 0);
    void repondreDemandeAchat(const QString &numero, bool accepte);
    void ouvrirDocumentAchat(const QString &type, const QString &numero);   // « bc », « br », « fa »
    void envoyerDocumentAchat(const QString &type, const QString &numero);
    void receptionnerAchat(const QString &numero);
    void payerAchat(const QString &numero);
    void annoncer(const QString &cle, const QString &titre, const QString &message, const QString &categorie);
    QFrame *m_pageAchats = nullptr;
    QTableWidget *m_tableAchats = nullptr;
    QLabel *m_infoAchats = nullptr;
    QPushButton *m_ongletFournisseurs[2] = {}, *m_ongletAchats[2] = {};   // [0] liste, [1] page des achats
    bool m_modeAchats = false;

    Ui::MainWindow *ui = nullptr;   // interface commune (appartient à MainWindow)
    QPixmap logoPixmap;
    QPixmap bannerPixmap;
    QCheckBox *headerCheck = nullptr;
    QLabel *averageLabel = nullptr;

    // Ratings are kept by supplier ID/index so filtering and sorting never reset them.
    QVector<int> m_ratings;   // loaded from Oracle (EVALUATION column)
    QVector<int> m_visibleSupplierIndices;
    bool m_dateFilterTouched = false;   // (ancien filtre de date, conservé pour compatibilité)
    QComboBox *m_yearCombo = nullptr;   // filtre « année » (à côté du filtre « mois »)
    QLabel *m_fond = nullptr;           // same background picture as the Commandes page (fond.png)
    QFrame *m_form = nullptr;           // formulaire fournisseur (ajout / modification), page entière
    QFrame *m_fiche = nullptr;          // fiche fournisseur (œil) : coordonnées, carte, achats
    class QVBoxLayout *m_listeTel = nullptr;   // lignes de téléphone du formulaire
    class CarteGps *m_carteForm = nullptr;     // carte du formulaire (choisir la position)
    QString m_editId;                   // code du fournisseur modifié ("" = ajout)
    QWidget *m_donut = nullptr;         // graphique en anneau (DonutWidget, défini dans le .cpp)
    QFrame *m_carteNote = nullptr;      // carte « Évaluation des fournisseurs »
    QWidget *m_donutNote = nullptr;
    QLabel *m_legendeNote = nullptr;
};

// ---------- Documents d'un achat (A4) : demande d'achat, bon de commande, bon de réception, facture ----------
class AchatImprimable : public ProduitInterface::DocumentImprimable
{
public:
    // type : « da » demande d'achat, « bc » bon de commande, « br » bon de réception, « fa » facture d'achat
    AchatImprimable(const DemandeAchat &d, const QString &type, const QString &lien = QString())
        : m_d(d), m_type(type), m_lien(lien) {}
    static QString titreType(const QString &type);
    QString numeroType() const;
    int nombrePages() const override { return 1; }
    QString titreDocument() const override { return titreType(m_type) + " " + numeroType() + " — " + m_d.fournisseur; }
    void dessinerPage(QPainter &p, int page) const override;

private:
    DemandeAchat m_d;
    QString m_type, m_lien;
};

#endif // FOURNISSEURINTERFACE_H
