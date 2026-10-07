# Dar el san3aa — Identification et gestion des employés

Fonctionnalités reprises du module « Employé / Identification » de Caserne Connectée, adaptées au
design de darsan3a (aucune interface .ui n'a été changée).

## Ouvrir
`darsan3a.pro` dans Qt Creator (Qt 6, module **network** inclus dans toute installation) puis Exécuter.

## Fichiers ajoutés / modifiés
| Fichier | Rôle |
|---|---|
| `authentification.h/.cpp` (nouveau) | Comptes + employés : PBKDF2-SHA256 avec sel, blocage au 5e échec, code « mot de passe oublié » (6 chiffres, 15 min, usage unique), droits par page, fichier JSON. `charger()` / `enregistrer()` sont les seules fonctions à réécrire pour Oracle. |
| `employedialogs.h/.cpp` (nouveau) | Fiche employé (ajout / modification / consultation), boîte « Mot de passe oublié », messages animés. |
| `login.*` | Vérification réelle, œil du mot de passe, essais restants, profil choisi = rôle du compte. |
| `employeswindow.*` | Tableau réel, recherche, filtres poste/statut, tri par colonne, CRUD, présences, statistiques, export PDF, mode lecture seule. |
| `appwindow.*`, `main.cpp`, `darsan3a.pro` | Session, droits par page, déconnexion (menu du profil), `QT += network`. |

## Comptes de démonstration (créés au 1er lancement)
Voir `COMPTES_DEMO.txt` (un mot de passe différent par compte ; le code ne contient que sel + empreinte).
Supprimer `darsan3a_employes.json` (`%APPDATA%\ESPRIT\DarElSan3aa\`) remet la démonstration à zéro.

## Connexion et rôles
Plus de choix de profil au login : on saisit l'identifiant et le mot de passe, l'application reconnaît le
compte et ouvre directement son module (voir `COMPTES_DEMO.txt`).

Un responsable a le droit **Complet** sur son module et **Lecture** sur les autres pages ; un simple
**Employé** n'ouvre pas la page Employés. Seul le **Responsable Employés** (molka) gère les comptes,
les rôles et les droits (réglables par employé dans la fiche). Une page sans droit affiche « Accès refusé ».
Protections : pas de suppression de son propre compte ni du dernier Responsable Employés.

## Limites
- L'envoi du code « mot de passe oublié » est **simulé** (le code s'affiche dans la fenêtre) : pas de serveur SMTP.
- Les pages Produits, Commandes… n'ont pas de logique : seuls les droits d'accès s'y appliquent.

## Intégration Clients, plein écran, connexions
- **Clients** : `client.*`, `clientswindow.*`, `clientdialog.*`, `barchart.h` ajoutés ; `QT += sql printsupport`. Le compte `ali` arrive sur cette page (droit Complet, les autres comptes : lecture seule). Base SQLite : `%APPDATA%\ESPRIT\DarElSan3aa\clients.db`.
- **Plein écran** : `main.cpp` calcule `QT_SCALE_FACTOR` pour que la maquette 1280×820 remplisse l'écran ; `pleinecran.h` centre le contenu. La fenêtre s'ouvre agrandie avec ses boutons (réduire / agrandir / fermer) ; F11 : plein écran facultatif. Pour désactiver : définir la variable d'environnement `QT_SCALE_FACTOR=1`.
- **Connexions (admin)** : `Authentification::ouvrirSession / signalerPresence / fermerSession / sessions`. Page Employés (molka) > bouton « Connexions » : qui est connecté, son rôle et son module.
