#ifndef BOUTONPLUS_H
#define BOUTONPLUS_H

// =============================================================================
//  Module Design : bouton « + » flottant de la barre du haut
//
//  La souris passe dessus : un fil se déroule sous le bouton et les actions y pendent
//  (Nouveau produit, Nouvelle commande, Nouveau client, Nouveau fournisseur, Nouvel équipement,
//  puis « Ma liste à faire »). La souris s'en va : le fil remonte.
//    - BoutonPlus : le rond « + » (il devient une croix quand le fil est déroulé) ;
//    - FilActions : les pastilles accrochées au fil, par-dessus la page.
//
//  Clavier : Entrée ou flèche bas ouvre, flèches pour choisir, Entrée lance, Échap ferme.
//  Rapidité : chaque pastille est dessinée une fois (image) à l'ouverture ; rien ne tourne une fois ouvert.
//  Les actions (et les droits de chaque poste) sont dans MainWindow::actionsPlus().
// =============================================================================

#include <QElapsedTimer>
#include <QList>
#include <QPixmap>
#include <QTimer>
#include <QWidget>
#include <functional>

class QVariantAnimation;
class FilActions;

struct ActionPlus
{
    QString texte;                 // « Nouveau produit »
    QString icone;                 // Design::icone
    QColor couleur;                // rond de l'icône
    std::function<void()> action;
    bool aPart = false;            // séparée des autres (Ma liste à faire)
    int nombre = 0;                // pastille orange (0 = aucune)
};

class BoutonPlus : public QWidget
{
public:
    // hote : la page qui porte les pastilles (toute l'application)
    BoutonPlus(QWidget *parent, QWidget *hote);
    std::function<QList<ActionPlus>()> actions;   // relues à chaque ouverture (droits, nombre de tâches)

    void ouvrir(bool clavier = false);
    void fermer();
    bool ouvert() const { return m_ouvert; }

protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void focusOutEvent(QFocusEvent *) override;
    void hideEvent(QHideEvent *) override;

private:
    friend class FilActions;
    void lancer(int i);
    FilActions *m_fil = nullptr;
    QTimer m_attenteOuvrir, m_attenteFermer;
    QElapsedTimer m_depuis;        // depuis l'ouverture : un clic juste après ne referme pas
    QVariantAnimation *m_anim = nullptr;
    double m_t = 0;                // 0 = « + », 1 = croix
    bool m_ouvert = false, m_survol = false;
};

// Les pastilles accrochées au fil
class FilActions : public QWidget
{
public:
    FilActions(QWidget *hote, BoutonPlus *bouton);
    void montrer(const QList<ActionPlus> &liste);
    void cacher();
    void viser(int i);
    int vise() const { return m_vise; }
    int nombre() const { return int(m_pastilles.size()); }

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;

private:
    struct Pastille { ActionPlus a; QRectF r; QPixmap normale, survolee; };
    QPixmap dessiner(const Pastille &p, bool survol) const;
    int sous(const QPointF &p) const;
    BoutonPlus *m_bouton;
    QList<Pastille> m_pastilles;
    QVariantAnimation *m_anim = nullptr;
    double m_t = 0;                // ms écoulées de l'ouverture
    double m_opacite = 1;
    bool m_ferme = false;
    int m_vise = -1;
};

#endif   // BOUTONPLUS_H
