#ifndef AIDEINTERFACE_H
#define AIDEINTERFACE_H

// =============================================================================
//  Module Aide : « Darsan3aa chat bot » (partie GRAPHIQUE)
//
//  - bouton « Aide » dans la barre du haut (MainWindow) -> petit panneau à droite ;
//  - en-tête pétrole avec le logo et « Darsan3aa chat bot » ;
//  - le bot « écrit » (trois points), puis la réponse s'affiche lettre par lettre ;
//  - questions préparées (celles de la page affichée d'abord), questions cliquables ;
//  - après chaque réponse : « Ai-je répondu à votre question ? » Oui / Non + étoiles ;
//  - suit la langue de l'application (français, anglais, arabe de droite à gauche).
//  Aucun minuteur ne tourne quand le panneau est fermé.
// =============================================================================

#include <QFrame>
#include <QPointer>
#include <QVector>
#include <functional>

class Aide;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QTimer;
class QVBoxLayout;
class QWidget;
struct ReponseAide;

class PanneauAide : public QFrame
{
    Q_OBJECT
public:
    explicit PanneauAide(QWidget *parent = nullptr);

    // MainWindow donne le module affiché (pour les questions préparées)
    void setModuleCourant(std::function<QString()> f) { m_moduleCourant = std::move(f); }

    void basculer();                 // bouton « Aide » : ouvre / ferme
    void ouvrir();
    void fermer();
    void placer(const QRect &zone);  // zone disponible (sous la barre du haut, à droite)
    void changerLangue();            // MainWindow::apresChangementLangue

    static QIcon iconeAide(const QColor &couleur);   // point d'interrogation dans un cercle

protected:
    void paintEvent(QPaintEvent *) override;

private:
    struct Echange { QString question, sujet; bool note = false; };

    bool arabe() const;
    int langue() const;   // Langue::Code
    QString t(const char *fr, const char *ar, const char *en) const;
    void construire();
    void majTextes();
    void accueillir();
    void envoyer(const QString &texte = QString());
    void poserSujet(const QString &id);
    void repondreAvec(const QString &question, const ReponseAide &rep);
    void demanderIa(const QString &question);
    void reglerJeton();

    // messages
    QWidget *bulle(const QString &html, bool bot);
    void botEcrit(const QString &html, std::function<void()> ensuite = {}, int attente = -1);
    void ajouterQuestions(const QStringList &ids, const QString &titre);
    void ajouterBoutonIa(const QString &question);
    void ajouterAvis();
    void ajouter(QWidget *w);
    void defilerEnBas();

    Aide *m_aide = nullptr;
    std::function<QString()> m_moduleCourant;
    QWidget *m_entete = nullptr;
    QLabel *m_titre = nullptr, *m_statut = nullptr;
    QPushButton *m_btnCle = nullptr, *m_btnFermer = nullptr, *m_btnEnvoyer = nullptr;
    QScrollArea *m_defilement = nullptr;
    QWidget *m_fil = nullptr;
    QVBoxLayout *m_filLayout = nullptr;
    QLineEdit *m_saisie = nullptr;
    QPointer<QWidget> m_avis;            // carte « Ai-je répondu ? » active
    QPointer<QWidget> m_frappe;          // trois points pendant que le bot « écrit »
    QTimer *m_machine = nullptr;         // effet machine à écrire
    QVector<Echange> m_echanges;
    QString m_derniereQuestion;
    bool m_accueilli = false;
    bool m_occupe = false;
};

#endif // AIDEINTERFACE_H
