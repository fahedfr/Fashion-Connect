#ifndef PARAMETRESINTERFACE_H
#define PARAMETRESINTERFACE_H

// =============================================================================
//  MODULE PARAMÈTRES - partie GRAPHIQUE : fenêtre « Mon profil »
//  (clic sur le profil, en haut à droite)
//    - photo de l'utilisateur (dossier photos_employes, remplaçable), nom, poste, login
//    - ses informations (fiche EMPLOYE)
//    - ses paramètres : langue (français / arabe), sons, mode clair / sombre
//  Chaque paramètre s'applique tout de suite et reste enregistré pour cet utilisateur.
//  La partie métier (réglages, sons, mode sombre) est dans parametres.h / .cpp.
// =============================================================================

#include "parametres.h"

#include <QDialog>
#include <QList>
#include <functional>

class QLabel;
class QPushButton;
class QFrame;
class QStackedWidget;

class FenetreProfil : public QDialog
{
    Q_OBJECT

public:
    FenetreProfil(const QString &login, QWidget *parent = nullptr);

    // Petite photo ronde de l'utilisateur pour la barre du haut (silhouette s'il n'a pas de fiche)
    static QPixmap photoBarre(const ProfilUtilisateur &p, int diametre);

signals:
    void langueChangee();        // la fenêtre principale replace ses éléments (textes plus longs / plus courts)
    void photoChangee();         // la barre du haut et la liste des employés reprennent la photo
    void themeChange();

protected:
    bool eventFilter(QObject *o, QEvent *e) override;   // on déplace la fenêtre en tirant le bandeau

private:
    QFrame *creerRail();                  // colonne de gauche : la personne + les rubriques
    QWidget *creerCompte();               // Mon compte
    QWidget *creerPreferences();          // Préférences : langue, sons, mode sombre
    QWidget *creerAffichage();            // Affichage : taille de l'application
    QFrame *ligneChoix(const QString &icone, const QString &titre, const QString &aide, QWidget *choix);
    void choisirRubrique(int i, bool anime);
    void confirmer(const QString &texte);
    void majPhoto();

    ProfilUtilisateur m_profil;
    QLabel *m_photo = nullptr;
    QLabel *m_message = nullptr;
    QLabel *m_titre = nullptr, *m_sousTitre = nullptr;
    QStackedWidget *m_pages = nullptr;
    QList<QPushButton *> m_rubriques;
    QPoint m_ecart;
    bool m_tire = false;
};

#endif // PARAMETRESINTERFACE_H
