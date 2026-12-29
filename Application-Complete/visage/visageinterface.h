#ifndef VISAGEINTERFACE_H
#define VISAGEINTERFACE_H

// =============================================================================
//  MODULE VISAGE (Face ID) - partie GRAPHIQUE
//  FenetreVisage : fenêtre de la webcam, deux usages :
//   - Connexion      : cherche le visage parmi les employés enregistrés ; s'il est reconnu
//                      deux fois de suite, la fenêtre se ferme et loginReconnu() donne le login ;
//   - Enregistrement : prend 5 empreintes du visage, en fait la moyenne -> empreinte().
//  Vue animée : ovale guide, coins, ligne qui balaie, cadre autour du visage, anneau de progression.
// =============================================================================

#include <QDialog>
#include <QIcon>
#include <QImage>
#include <QList>
#include <QString>
#include <QVector>
#include "visage.h"

class QCamera;
class QMediaCaptureSession;
class QVideoSink;
class QVideoFrame;
class QLabel;
class QPushButton;
class QTimer;
class VueCamera;

class FenetreVisage : public QDialog
{
public:
    enum Mode { Connexion, Enregistrement };

    FenetreVisage(Mode mode, QWidget *parent = nullptr, const QString &nomEmploye = QString(), int idEmploye = 0);
    ~FenetreVisage() override;

    QString loginReconnu() const { return m_login; }
    QString nomReconnu() const { return m_nom; }
    QVector<float> empreinte() const { return m_empreinte; }

    static QIcon icone(const QColor &couleur);   // icône « visage » pour les boutons

private:
    void recevoirImage(const QVideoFrame &image);
    void analyser();
    void reussir(const QString &message);
    void echouer(const QString &message);

    Mode m_mode;
    QCamera *m_camera = nullptr;
    QMediaCaptureSession *m_session = nullptr;
    QVideoSink *m_sortie = nullptr;
    QTimer *m_analyse = nullptr;
    VueCamera *m_vue = nullptr;
    QLabel *m_titre = nullptr, *m_message = nullptr;
    QPushButton *m_annuler = nullptr;
    QImage m_derniere;
    QList<EmpreinteEmploye> m_employes;
    QList<QVector<float>> m_captures;   // enregistrement : empreintes prises
    QVector<float> m_empreinte;
    QString m_login, m_nom, m_nomEmploye;
    int m_idEmploye = 0;                // enregistrement : le compte qui prend ce visage
    QString m_candidat;                 // connexion : login reconnu à l'analyse précédente
    int m_suite = 0;                    // nombre de reconnaissances de suite du même employé
    qint64 m_debut = 0;
    bool m_fini = false;
};

// =============================================================================
//  FenetreGestionVisages : page « Gérer les Face ID »
//  Liste tous les employés qui ont un visage enregistré (nom, poste, login) ;
//  bouton « Supprimer » sur chaque ligne (ex. employé qui quitte l'usine) :
//  après confirmation, seule l'empreinte du visage est effacée (EMPLOYE.VISAGE = NULL),
//  la fiche de l'employé ne bouge pas. Style : bandeau en dégradé + page claire (comme Fenetre::).
// =============================================================================
class QLineEdit;
class QVBoxLayout;

class FenetreGestionVisages : public QDialog
{
public:
    explicit FenetreGestionVisages(QWidget *parent = nullptr);

protected:
    bool eventFilter(QObject *o, QEvent *e) override;   // on déplace la fenêtre en tirant le bandeau

private:
    void remplir();                                     // relit Oracle et refait les cartes
    void supprimer(const InfoVisage &employe);
    QWidget *carte(const InfoVisage &employe);

    QList<InfoVisage> m_liste;
    QLineEdit *m_recherche = nullptr;
    QVBoxLayout *m_cartes = nullptr;
    QLabel *m_compteur = nullptr;
    QWidget *m_entete = nullptr;
    QPoint m_ecart;
    bool m_tire = false;
};

#endif // VISAGEINTERFACE_H
