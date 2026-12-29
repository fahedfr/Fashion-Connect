#ifndef RECHERCHEELASTIQUE_H
#define RECHERCHEELASTIQUE_H
// =============================================================================
//  v48 : recherche du haut « élastique » (reel ali.builds.things « Search ») :
//    - repliée = un rond avec la loupe ; au clic elle s'ouvre en s'étirant (petit
//      dépassement puis retour, comme un élastique) ; vide et sans focus, elle se replie ;
//    - recherche en direct : sous le champ, une bulle « 3 résultats » (ou « Aucun résultat »)
//      apparaît en rebondissant et suit le nombre de lignes trouvées dans le module ouvert.
//  Le QLineEdit reste celui de l'interface (ui->topSearch) : les modules n'ont rien à changer.
// =============================================================================
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QWidget>
#include <functional>

class QLabel;
class QLineEdit;
class QVariantAnimation;

class BulleResultats : public QWidget
{
public:
    explicit BulleResultats(QWidget *parent);
    void montrer(int nombre, const QPoint &centreHaut);   // nombre < 0 : cache
    void cacher();

protected:
    void paintEvent(QPaintEvent *) override;

private:
    int m_nombre = 0;
    double m_t = 0;   // 0..1 (+ dépassement) : apparition
    QVariantAnimation *m_anim = nullptr;
};

class RechercheElastique : public QObject
{
public:
    RechercheElastique(QLineEdit *champ, QWidget *coucheBulle);
    // place le champ : bord droit, haut, largeur ouverte (le rond replié garde ce bord droit)
    void placer(int droite, int haut, int largeurOuverte);
    void vider();                          // changement de module : bulle cachée, champ replié s'il est vide
    std::function<int()> compter;          // nombre de résultats dans le module ouvert (-1 = inconnu)

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void appliquer();
    void ouvrir();
    void fermer();
    void recompter();

    QLineEdit *m_champ = nullptr;
    QLabel *m_loupe = nullptr;
    BulleResultats *m_bulle = nullptr;
    QVariantAnimation *m_anim = nullptr;
    QTimer m_attente;
    double m_t = 0;   // 0 = rond, 1 = ouvert
    int m_droite = 0, m_haut = 0, m_largeur = 180;
};

#endif // RECHERCHEELASTIQUE_H
