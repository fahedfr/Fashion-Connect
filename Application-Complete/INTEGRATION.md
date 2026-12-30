# Intégration Employé + Login dans le projet commande/produit/fournisseur/client

Structure finale (un seul de chaque) : main.cpp, mainwindow.ui, connection.h/.cpp.

- login.h / login.cpp   : classe Login (pilote pageLogin de mainwindow.ui, auth Oracle, mot de passe oublié)
- employe.h / employe.cpp : classe Employe (pilote pageEmployes + pages formulaire, présences, statistiques)
- mainwindow.cpp/.h : les anciens modules LOGIN et EMPLOYE ont été supprimés ; il reste uniquement
  integrerLogin(), integrerEmploye() et la navigation.
- main.cpp : crée Connection, MainWindow, puis Login et Employe, et appelle integrerLogin / integrerEmploye.
- resources.qrc : ajout du préfixe /images (action_view/edit/delete, eye_open/closed, arrow_down).
- sql/darsan3a_base.sql : base UNIQUE de tout le projet (à exécuter après sql/00_creer_utilisateur_projet2a.sql).
  Les anciens scripts (base commune, clients, employé) sont dans sql/ancien/.
- Le bouton « Statistiques » de la page Employés ouvre le tableau de bord employé ;
  le bouton « Accueil » garde la page d'accueil du projet commun.

## Mise à jour (reprise fidèle de ton travail)
- mainwindow.ui : page de connexion = celle de ton login.ui (sans les boutons de rôle), page Employés = ta pageEmploye
  avec sa feuille de style (listes déroulantes, cartes, tableau) appliquée aussi aux pages formulaire / présences / statistiques.
- Flèches des listes déroulantes et des dates : même image que le module Produit (icons/chevron_bas.png, 13x13).
- Le fond (fondPage) est de nouveau visible derrière les pages Employé (les zones de défilement ne le masquent plus).

## Mise à jour design : module Employé = même interface que le module Commande
- Page Employés : mêmes dimensions (1090 x 762), même fond (icons/fond.png), même titre, bannière, 4 cartes de statistiques
  (icônes stat_*.png), barre de filtres, tableau (en-tête #E3F4F4, lignes de 36 px, badges arrondis, boutons Voir/Modifier/Supprimer),
  colonne de droite (Répartition en anneau, Employés récents, Actions rapides) et mêmes couleurs (#087D82, #075F68, #006B70, #FF751F...).
- Formulaire « Ajouter / Modifier un employé » : même bandeau dégradé (#075F68 -> #15A0A3) avec numéro EMP-xxx,
  cartes blanches de 112 px (4 champs par ligne), champs #F7FCFC (bordure #D3E7E9, focus #15999A), pied blanc avec
  « Annuler » et le bouton dégradé « Enregistrer ».
- Fichiers touchés : employe.cpp, employe.h, mainwindow.ui (feuille de style de pageEmployes), mainwindow.cpp (taille de la page).
- Aucune logique métier modifiée (SQL, présences, statistiques, validations identiques).

## Organisation du code (un dossier par module, deux parties par module)
Chaque module a son dossier, avec une partie MÉTIER (classe + toutes les requêtes SQL)
et une partie GRAPHIQUE (pages, graphiques, fenêtres) :

| Dossier      | Métier (code)                     | Graphique (interface)                                   |
|--------------|-----------------------------------|---------------------------------------------------------|
| employe/     | employe.h / .cpp (Employe)        | employeinterface.h / .cpp (EmployeInterface)            |
| produit/     | produit.h / .cpp (Produit, Devis, Vente, Fabrication) | produitinterface.h / .cpp (pages, devis, ventes, facture) |
| fournisseur/ | fournisseur.h / .cpp (Fournisseur)| fournisseurinterface.h / .cpp (Fournisseurs, StarRating)|
| equipement/  | equipement.h / .cpp (Equipement, Cadenas, Piece, Modele, Planning) | equipementinterface.h / .cpp |
| commande/    | commande.h / .cpp                 | listescommandes.h / .cpp (les 3 listes), commandechart.h / .cpp |
| client/      | client.h / .cpp (Client)          | moduleclient.cpp                                        |

Restent à la racine : main.cpp, mainwindow.h/.cpp/.ui (fenêtre et navigation), connection.h/.cpp, login.h/.cpp.

## Module Produits : stock par couleur, facture pro forma, demande de production
- Stock par couleur : dans « Modifier / Nouvel article », la carte « Stock et composition par couleur » a une ligne
  par couleur (pièces par taille, paquets en stock, prix d'une pièce). Dans la page détail, un clic sur une couleur
  affiche son stock, son prix, sa composition et le prix de son paquet ; la carte « Stock par couleur » résume tout.
- Base : une seule colonne en plus dans PRODUIT, STOCK_COULEURS VARCHAR2(1000) (toujours 8 tables).
  Base déjà remplie : exécuter sql/maj_sans_perte.sql (aucune donnée perdue).
  Les colonnes communes restent remplies pour les autres modules : QUANTITE = total des couleurs,
  PRIX et TAILLE = ceux de la couleur de la photo. Quand le module Commandes retire des paquets de QUANTITE
  (il ne connaît pas la couleur), l'écart est retiré d'abord de la couleur de la photo, puis des suivantes.
- « Imprimer la pré-facture » devient « Imprimer la facture pro forma » (page détail) : une première fenêtre
  « Paquets voulus par couleur » (stock, composition, prix d'une pièce, prix du paquet, paquets voulus, montant,
  alerte si le stock ne suffit pas), puis « Suivant : aperçu » ouvre l'impression (TVA, PDF / PNG / imprimante).
  Le document PF-AAAAMMJJ-xxxx a une ligne par couleur. La carte pro forma du formulaire a été retirée.
- Nouveau bouton « Demande de production » (page détail) : fenêtre avec l'article (photo, style), une ligne par
  couleur (stock actuel, composition, paquets à produire), date souhaitée, priorité, note pour l'atelier et
  « Proposer les quantités ». « Envoyer la demande » l'enregistre pour l'Atelier (une demande par couleur, voir ci-dessous)
  et l'annonce dans les notifications de l'application (cloche).
- Après « Enregistrer », un message prévient si le stock par couleur n'a pas pu être enregistré
  (colonne STOCK_COULEURS absente) ; la page détail explique aussi pourquoi un article a un « stock commun ».
- Fichiers touchés : produit/produit.h, produit/produit.cpp, produit/produitinterface.h, produit/produitinterface.cpp,
  mainwindow.h (2 déclarations), sql/darsan3a_base_commune.sql, sql/maj_sans_perte.sql.

## Module Atelier : demandes de production, vérification du stock, mesures des produits (IA)
- Demandes : « Envoyer la demande » (page Produits) crée une demande par couleur dans DEMANDE_PRODUCTION
  (paquets, pièces par taille, date « à livrer le », priorité Urgente / Normale / Faible, note).
  Page Atelier, onglet « Demandes de production » : case « vue », besoin (« il faut 4 XS · 4 S... »), date (en retard,
  dans n jours), priorité, stock, statut. Un clic ouvre la fenêtre de la demande (photo dans la couleur demandée,
  fournisseur, date, tailles à produire, vérification du stock, achats envoyés, couturier, statut).
- Cycle : En attente -> En cours -> Prête. Le stock est vérifié tout seul à la création :
  tissu de la MÊME couleur et de la même matière (+ boutons, fermetures) d'après la fiche de mesures.
  Assez de stock : « Stock vérifié », les matières sont réservées, la production peut commencer.
  Sinon : « Stock non vérifié », une demande d'achat « En attente » part au fournisseur (module Stock ; l'article
  est créé s'il n'existe pas) + notification « Demande d'achat du tissu Lin Rouge · Textiles du Sahel ».
  Quand l'achat est « Reçue », la demande est revérifiée à l'ouverture de l'Atelier (bouton « Revérifier le stock » aussi).
  Prête : les paquets reviennent dans le stock de la couleur du produit (PRODUIT.STOCK_COULEURS)
  + notification « De retour en stock ».
- Client : la fenêtre « Demande de production » (page Produits) a un champ « Pour le client » (vide = pour le stock).
  Quand la demande est prête, la commande du client est créée dans la page Commandes (CMD-xxx : client, date de la
  commande = date de la demande, livraison prévue = date « à livrer le », adresse = ville du client, statut
  Préparation / paiement En attente) + notification qui ouvre la commande. Colonnes ID_CLIENT, ID_COMMANDE.
- Mesures des produits : catalogue de tous les produits ; la fiche s'ouvre avec les tailles XS -> XXL en haut, la photo
  à gauche (lignes de mesure), les dimensions de la taille (+ pour en ajouter), la consommation d'une pièce
  (tissu, boutons, fermetures) et le total pour un paquet. « Graduer les autres tailles » propose les autres tailles.
- IA des mesures (Atelier::estimerMesures) : silhouette de l'article sur la photo (masque de l'IA de recoloration),
  proportions (longueur / largeur, taille marquée, évasement, manches), tableau des tailles standard + aisance
  (coupe, matière extensible), tissu calculé sur la laize. Résultat « IA · à vérifier » : une personne valide chaque taille.
  Sans fiche, la vérification du stock utilise l'estimation de l'IA (signalé dans la fenêtre de la demande).
- Fenêtres de l'Atelier : style des fenêtres Produits (bandeau en dégradé, cartes blanches, barre du bas) et palette claire
  forcée (jamais de fond noir avec le thème sombre de Windows). Messages : AtelierUi::message / AtelierUi::confirmer.
- Base : DEMANDE_PRODUCTION + NUMERO, PAQUETS, COMPOSITION, DATE_SOUHAITEE, PRIORITE, NOTE, VUE, ETAT_STOCK, RESERVE,
  ACHATS ; PRODUIT.MESURES passe à 2000 caractères. Base déjà remplie : exécuter sql/maj_stock_atelier.sql
  (aucune donnée perdue ; l'application ajoute aussi ces colonnes toute seule au démarrage).
- Fichiers touchés : atelier/ (4 fichiers), produit/produitinterface.cpp (Envoyer la demande), mainwindow.h / .cpp
  (branchements), commande/commande.cpp (clic sur une notification de l'Atelier), sql/maj_stock_atelier.sql,
  sql/01_base_complete.sql.

## Corrections (Stock, Produits, fenêtres)
- Une seule table pour le stock des produits par couleur : PRODUIT.STOCK_COULEURS (module Produits).
  La table STOCK_COULEUR (doublon) n'est plus utilisée ; sql/maj_stock_atelier.sql la supprime.
  Onglet Stock « Stock par couleur et par taille » : lecture seule, lu dans les produits (pièces par taille = paquets x
  composition, paquets, « Rupture »). Bouton et action rapide « Couleur d'un produit » retirés (les couleurs se règlent
  dans la page Produits).
- Achats aux fournisseurs : les achats « Reçue » sont dans le stock, ils ne restent plus dans la liste
  (filtre « À recevoir » par défaut ; « Reçue (historique) » pour les revoir).
- Page Produits : chaque carte affiche les paquets en stock (« 13 en stock ») ou « Rupture » en rouge.
- Fenêtres : plus aucune barre de titre noire ni fond noir avec le thème sombre de Windows
  (main.cpp : QT_QPA_PLATFORM=windows:darkmode=0 + barre de titre claire pour chaque fenêtre ; darsan3a.pro : -ldwmapi).
- À restocker : quand une demande de production manque de tissu / boutons / fermetures, la page Stock l'affiche
  (bandeau « À restocker pour l'atelier », badge rouge « à restocker » sur l'article, en tête des alertes) et la
  notification « À restocker : tissu Lin Turquoise » (quantité qui manque, demande, achat envoyé au fournisseur)
  ouvre l'onglet « Achats aux fournisseurs ». Dès que l'achat est reçu, la demande passe « Stock vérifié ».

## Module Produits : DEVIS (remplace la facture pro forma) -> commande -> fabrication -> bon de livraison -> facture
- Page Produits : nouveau bouton « Devis » (à gauche de « Imprimer ») = liste des devis (en attente, confirmés,
  refusés, taux de confirmation) + « + Nouveau devis ». Page détail : « Imprimer la facture pro forma » devient
  « Faire un devis » (le produit et la couleur affichés sont sur la 1re ligne).
- Fenêtre du devis : on choisit le client -> e-mail, téléphone et adresse (ville) se remplissent seuls
  (+ remise fidélité proposée). Articles : produit + couleur + paquets (photo dans la couleur, composition,
  stock de la couleur, « 1 à fabriquer » si le stock ne suffit pas). Remise en % ou en DT : le total se recalcule.
  Livraison souhaitée, validité (15 jours), note.
- « Imprimer / envoyer » : aperçu A4 (même présentation que le catalogue : bandeau, logo, cartes des articles),
  coordonnées du client, remise, total, CACHET rond de Dar el San3aa avec la date et l'heure, QR code.
  PDF / PNG / imprimante, et la case « Envoyer aussi par e-mail » (ou « Envoyer seulement ») : le client reçoit
  le PDF + les boutons « Confirmer la commande » / « Refuser » (page web du serveur de suivi : /d/DV-001/<jeton>).
- Réponse : par le lien (notification dans la cloche), ou dans l'application (menu ⋯ de la liste :
  « Confirmé par le client (téléphone / e-mail) », « Refusé »). Un devis confirmé devient une COMMANDE :
  client, articles, remise du devis, adresse, livreur choisi automatiquement ; le client reçoit l'e-mail de la
  commande (lien de suivi pour signer à la réception) et un SMS.
- Stock vérifié couleur par couleur (ex. 10 robes demandées, 9 en stock) : la commande prend les 9, le paquet qui
  manque est noté « à fabriquer » (COMMANDE.A_FABRIQUER). Page Commandes : le statut devient le bouton orange
  « ● Fabriquer » + notification « Stock insuffisant · CMD-006 : à fabriquer » (clic = fenêtre Fabriquer).
- Fabriquer : un ORDRE DE FABRICATION par couleur part à l'Atelier (DEMANDE_PRODUCTION, numéro OF-CMD-006,
  priorité Urgente, à livrer le jour de la livraison) ; la page Atelier l'affiche « Ordre de fabrication ».
  Le stock de tissu est vérifié comme pour une demande normale (achat au fournisseur si besoin).
  Quand l'atelier le marque « Prête », les paquets vont directement dans la commande (pas dans le stock) ;
  notification « Commande CMD-006 prête à livrer ». Tant que ce n'est pas fini : « En fabrication », pas
  d'expédition possible (règle dans Commande::verifier), bon de livraison grisé.
- Détail d'une commande : bandeau (devis d'origine, stock insuffisant / en fabrication / complète),
  « Fabriquer », « Imprimer le bon de livraison » (dès que tout est en stock), « Facture » (commande livrée).
- Réception : le client signe avec le doigt sur la page de suivi (ou « Faire signer » sur le PC) -> la FACTURE
  FAC-006 est faite (cachet + signature du client + lignes du devis par couleur) et envoyée par e-mail en PDF.
- Stock « réservé d'avance » : à la confirmation, QUANTITE est augmentée de ce qui manque juste avant que la
  commande le retire (jamais de stock négatif). Commande annulée / supprimée avant la fabrication : ces paquets
  sont retirés (Fabrication::retirerStockAvance) ; un ordre déjà à l'atelier remplira alors le stock normal.
- E-mails : même compte Gmail que le module Commandes (MailLivraison::envoyerMessage, nouvelle fonction générique).
  PDF gardés dans devis/ et factures/ à côté de l'exécutable.
- Base : table DEVIS + COMMANDE.A_FABRIQUER. Base déjà remplie : exécuter sql/maj_devis.sql (aucune donnée perdue ;
  l'application les crée aussi toute seule au démarrage). sql/01_base_complete.sql les contient.
- Fichiers ajoutés : produit/devis.h, produit/devis.cpp (métier), produit/devisinterface.h, produit/devisinterface.cpp
  (fenêtres, PDF, cachet), sql/maj_devis.sql.
  Fichiers touchés : produit/produitinterface.cpp (bouton Devis, « Faire un devis »), mainwindow.h (déclarations),
  commande/commande.h + .cpp (remise du devis, règle d'expédition, annulation, page web du devis, e-mail générique,
  bouton Fabriquer, détail, facture après la signature, notifications), atelier/atelier.h + .cpp + atelierinterface.cpp
  (ordre de fabrication : ID_COMMANDE, « Prête » -> commande), darsan3a.pro, sql/01_base_complete.sql.

## Mise à jour : onglet « Ventes », détail du calcul, icônes des e-mails, lien sur le téléphone
- Page détail d'un produit : « Passer une commande » et « Demande de production » retirés (tout passe par le devis).
  « Faire un devis » reste. (La demande de production reste possible depuis la page Atelier.)
- Page Commandes : onglets « Commandes | Ventes » (même style que les onglets du Stock). L'onglet Ventes a une ligne par
  vente : numéro de la commande (ou du devis tant qu'il n'est pas confirmé), client, étapes, total.
  Étapes cliquables : Devis (envoyé / confirmé / refusé) -> « Fabriquer » si le stock manque (orange, puis
  « En fabrication », « Fabriqué ») -> Bon de commande -> Bon de livraison (quand la commande est expédiée) -> Facture
  (quand le client a reçu). Chaque étape ouvre son document : aperçu, PDF / PNG / imprimante, « Envoyer par e-mail »,
  et le détail du calcul. Le bon de commande a aussi « Expédier la commande » (ouvre l'étape Bon de livraison).
  « + Nouveau devis » remplace « + Nouvelle commande » dans cet onglet ; la recherche filtre les ventes.
- Détail du calcul partout (PDF du devis, e-mails, fenêtres d'impression, info-bulle du total de l'onglet Ventes) :
  prix d'un paquet × paquets = montant, total avant remise, remise, total après remise. Facture : mêmes libellés.
- E-mails sans émoji : icônes dessinées dans le thème de l'application (check, croix, document, facture, camion, lien),
  envoyées DANS l'e-mail (images « cid: », dossier icones/). Le script d'envoi accepte plusieurs images (DS_IMAGES).
  Pages web (devis, suivi) : icônes SVG à la place des émojis.
- Lien sur le téléphone : le QR code et les boutons des e-mails ouvrent une page servie par le PC. Bouton
  « Lien téléphone » (onglet Ventes, impression du devis) : état du serveur, de l'adresse Internet et du pare-feu ;
  « Activer l'adresse Internet » télécharge cloudflared.exe (officiel, Cloudflare) à côté de l'application et lance le
  tunnel (téléphone en 4G / autre Wi-Fi) ; « Autoriser le pare-feu » ajoute la règle Windows DarElSan3aa_suivi
  (téléphone sur le même Wi-Fi). L'envoi d'un devis attend l'adresse Internet si le tunnel démarre.
  L'adresse gratuite change à chaque démarrage : pour une adresse fixe, la mettre dans suivi_url.txt.
- Fichiers touchés : produit/devis.h/.cpp (Vente, Devis::ventes), produit/devisinterface.h/.cpp (onglet Ventes,
  DocumentCommande, icônes, calcul, lien téléphone), produit/produitinterface.cpp, mainwindow.h,
  commande/commande.h/.cpp (onglets, e-mail multi-images, pare-feu / tunnel, pages web sans émoji).

## Correction : fenêtres trop petites (tous les modules)
- Cause : les fenêtres (Atelier, Produits, Devis...) prenaient leur taille d'après la fenêtre PARENTE
  (« largeur du parent - 40 »). Ouvertes depuis une autre fenêtre ou une petite fenêtre, elles devenaient minuscules
  (contenu coupé, ex. « Demande de production DP-005 » de 357 px de haut).
- Correction : ProduitInterface::tailleFenetre() donne la taille voulue, réduite seulement si l'ÉCRAN est plus petit
  (Atelier, Produits, Devis). main.cpp : filtre FenetresDansEcran pour TOUTES les fenêtres de l'application :
  à l'ouverture, taille voulue, jamais plus petite que le contenu ni plus grande que l'écran (portable, zoom Windows
  125 / 150 %), recentrée sur la fenêtre principale et entièrement visible.


## Mise à jour : 2 .h + 2 .cpp par module, achats aux fournisseurs, design Produits, Déconnexion
- Module Produits : devis.h / devis.cpp / devisinterface.h / devisinterface.cpp n'existent plus. Tout est dans les deux
  parties du module : produit.h / produit.cpp (MÉTIER : Produit, Devis, Vente, Fabrication) et
  produitinterface.h / produitinterface.cpp (GRAPHIQUE : pages, fenêtres et PDF du devis, onglet Ventes, facture).
- Design de la page Produits (repris de la version « darsan3a final ») : panneau « Tendances » en trois anneaux
  (classe ProduitInterface::AnneauTendance), bannière icons/banner_produits.png en haut à droite, boutons
  « Devis », « Imprimer », « + Ajouter un article » dans la barre des filtres quand il y a la place, barre de défilement
  des cartes blanche et arrondie.
- Page Fournisseurs : onglets « Fournisseurs | Achats » (à la place du titre « Liste des fournisseurs »). Onglet Achats :
  même parcours que les ventes, dans l'autre sens (on reçoit la marchandise) :
  Demande d'achat (DA-001 : fournisseur, e-mail rempli seul, articles du stock, quantité, prix unitaire, remise ->
  total ; PDF avec cachet + e-mail avec « Accepter la commande » / « Refuser ») -> Bon de commande (BC-001, quand le
  fournisseur accepte : lien, téléphone ou e-mail) -> « Réceptionner » (orange) puis Bon de réception (BR-001 : les
  quantités entrent dans le stock) -> Facture d'achat (FA-001 : « à payer », puis « payée »).
  Chaque étape ouvre son document : aperçu, PDF / PNG / imprimante, « Envoyer par e-mail », détail du calcul.
  Les achats créés ailleurs (Atelier quand il manque du tissu, page Stock) reçoivent leur demande d'achat : un seul
  parcours. Code : fournisseur.h / .cpp (classe DemandeAchat) et fournisseurinterface.h / .cpp (onglet, fenêtres,
  AchatImprimable). Base : table DEMANDE_ACHAT + ACHAT.NUMERO_DEMANDE (sql/maj_achats.sql ; créées aussi au démarrage).
  Page web du fournisseur : /a/DA-001/<jeton> (serveur de suivi, commande.cpp).
- Barre du haut : bouton « Déconnexion » (dégradé turquoise, icône) ; « Vous êtes sûr(e) de vouloir vous déconnecter ? »
  (fenêtre au bandeau en dégradé) ; « Se déconnecter » ramène à la page de connexion (mot de passe effacé).

## Mise à jour : fenêtres sans barre blanche, e-mails sans images jointes, envois automatiques, Historique
- Messages et confirmations (AtelierUi::message / confirmer, dont « Déconnexion ») : plus de barre de titre blanche
  de Windows ; coins arrondis, ombre, croix dans le bandeau en dégradé, fenêtre déplaçable en tirant le bandeau,
  bas de la fenêtre sans bande blanche, texte plus grand (16 px, titre 22 px).
- E-mails : seules les icônes réellement affichées dans l'e-mail sont envoyées (MailLivraison::envoyerMessage
  filtre sur « cid: ») ; Gmail ne montre plus que le PDF (devis, bon, facture) en pièce jointe.
- Envois automatiques au client (onglet Ventes) :
  bon de commande -> dès que le devis est confirmé si tout est en stock, sinon quand l'atelier a tout fabriqué
  (PageAtelier::commandeComplete) ; bon de livraison -> quand la commande est expédiée (« En cours ») ;
  facture -> après la signature de réception (comme avant). Une notification dit si l'e-mail est parti.
- « Corbeille » devient « Historique » (page Commandes et onglet Ventes) : onglet « Ventes terminées » (commandes
  livrées, facture faite : Facture / Voir) et onglet « Supprimées » (Restaurer / Supprimer définitivement).
  Les ventes terminées ne sont plus dans l'onglet Ventes.


## Module Langue : français / arabe pour toute l'application (dossier langue/)
- Barre latérale (en bas, sur la vague) : boutons « FR » et « عربي ». Un clic demande la confirmation
  « Voulez-vous vraiment changer la langue en arabe ? » (en arabe : « هل تريد حقًا تغيير اللغة إلى الفرنسية؟ »),
  puis TOUTE l'application change de langue, fenêtres déjà ouvertes comprises. Le choix est gardé (QSettings) :
  l'application redémarre dans la dernière langue choisie (page de connexion comprise).
- Rien n'est à réécrire dans les modules : le code reste en français. Le module traduit chaque texte au moment où il
  s'affiche (filtre d'événements de l'application) : libellés, boutons, cases, onglets, titres des fenêtres, messages,
  infobulles, textes d'attente, listes déroulantes, tableaux et en-têtes, menus, graphiques (QtCharts), suffixes des
  champs numériques, titres des fenêtres « Enregistrer sous ».
- Textes dessinés (cartes, badges, anneaux, catalogue, devis, factures, bons de commande / de livraison, étiquettes,
  PDF, PNG, impression) : chaque « p.drawText(...) » est devenu « Langue::drawText(p, ...) » (mêmes paramètres).
  Les PDF faits avec QTextDocument passent par Langue::html(...). Export Excel : cellules traduites.
- En arabe l'application passe de droite à gauche (texte aligné à droite, formulaires et listes en miroir) ;
  les pages placées à des positions fixes gardent leur place (barre latérale à gauche).
- Les DONNÉES ne changent pas : listes déroulantes et tableaux gardent leur texte français dans le code (seul
  l'affichage est traduit), donc les requêtes SQL, les statuts (« En attente », « Livrée »...) et les comparaisons
  marchent pareil dans les deux langues. Les noms écrits entre « » (articles, clients) ne sont jamais traduits.
  Pour le code qui relit le texte d'un libellé ou d'un bouton : Langue::texteOriginal(widget) (déjà fait dans
  employeinterface.cpp, produitinterface.cpp, fournisseurinterface.cpp, commande.cpp).
- Dictionnaire : langue/fr_ar.tsv (dans resources.qrc), une ligne = « texte français <TAB> traduction arabe »
  (≈ 3 300 lignes). Majuscules et ponctuation de début / fin ne comptent pas. Un texte composé dans le code
  (« Stock : 13 paquets ») est traduit morceau par morceau. Pour corriger une traduction : modifier la ligne, recompiler.
- Restent en français (envoyés aux clients / fournisseurs) : e-mails, SMS et pages web du lien de suivi.
- Fichiers ajoutés : langue/langue.h, langue/langue.cpp, langue/fr_ar.tsv.
  Fichiers touchés : darsan3a.pro, resources.qrc, main.cpp (Langue::initialiser), mainwindow.h / .cpp (boutons FR / عربي),
  tous les fichiers qui dessinent du texte (Langue::drawText), commande.cpp (Excel), client / équipement / commande (PDF HTML).


## Design et animations communes (dossier design/)
- design/design.h / .cpp : palette, polices (fonts/), icônes au trait, cartes des métiers, vagues. À réutiliser
  dans les modules pour garder la même identité (aucun emoji : Design::icone / Design::iconeQt).
- design/animations.h / .cpp (branché dans mainwindow.cpp, zone « MODULE DESIGN ») :
  - bandeau des métiers qui défile sous la barre du haut (mots propres à chaque module : motsDuModule) ;
    les modules commencent 42 px plus bas (stackModules et fondPage) ;
  - bas de la sidebar animé + pastille du module actif qui glisse ;
  - transition entre modules (afficherModule) ; rideau à la connexion et à la déconnexion.
- intro/ : écran d'ouverture ; login.cpp : page de connexion (vitrine animée + formulaire).

## Accueil = tableau de bord (accueil/tableauaccueil.h / .cpp)
- Bandeau « Bonjour, … » (date, résumé du jour, actions rapides, pouls de l'atelier), 6 tuiles,
  chiffre d'affaires 14 jours / 12 mois, commandes par statut, À surveiller, activité récente, meilleures ventes.
- Requêtes dans accueil.cpp (Accueil::donnees). Tout est cliquable et ouvre le bon module.
- Les anciens éléments de pageAccueil du .ui sont masqués (plus utilisés).

## Module Visage (Face ID) + nouvelle version du module Employé (repris de « darsan3a final »)
- visage/ : visage.h / .cpp (métier : empreintes dans EMPLOYE.VISAGE, OpenCV YuNet + SFace),
  visageinterface.h / .cpp (fenêtre de la webcam). visage/modeles/ : les 2 modèles ONNX.
  opencv/ : OpenCV 4.10 compilé avec le MinGW de Qt (DLL copiées à côté du .exe après chaque compilation).
- login.cpp / login.h : boutons « Se connecter avec le visage » et « Enregistrer mon visage »
  (verifierIdentifiants : même requête qu'avant, partagée avec l'enregistrement du visage).
- employe/employeinterface.cpp : nouvelle version (photos des employés dans photos_employes/, export catalogue PDF),
  avec les appels du module Langue gardés (Langue::drawText, Langue::texteOriginal).
- darsan3a.pro : section « Module Visage ».

## Module Paramètres : profil, langue, sons, mode sombre (dossier parametres/)
- Le choix FR / عربي n'est plus dans la barre du haut : un clic sur le profil (en haut à droite) ouvre
  la fenêtre « Mon profil » : photo (remplaçable), informations de la fiche EMPLOYE, et les paramètres :
  langue (français / arabe), sons (activés / coupés), apparence (mode clair / sombre).
- Réglages gardés POUR CHAQUE UTILISATEUR (QSettings « utilisateurs/<login>/... ») : à la connexion,
  Parametres::ouvrirSession(login) remet sa langue, ses sons et son mode. Avant toute connexion (intro,
  page de connexion), ce sont les derniers réglages utilisés sur le poste.
- parametres.h / .cpp (métier) :
  - Parametres : réglages + profil de l'utilisateur (Employe::chargerParId) ;
  - Sons : effets sonores (sounds/*.wav dans resources.qrc) : intro (fil, logo, badge, cartes, vagues),
    nouvelle notification, commande, fête. Rien n'est joué si l'utilisateur a coupé les sons ;
  - ModeSombre : les feuilles de style des modules restent claires dans le code ; à l'affichage, chaque
    couleur est convertie selon son rôle (fond clair -> foncé, texte foncé -> clair, couleurs vives gardées),
    ainsi que les palettes, les textes HTML des libellés, les tableaux, les graphiques et la photo de fond
    (icons/fond_sombre.png). Pour un dessin fait avec QPainter : ModeSombre::fond / texte / bordure
    (déjà fait dans accueil/tableauaccueil.cpp, design/animations.cpp et stock/stockinterface.cpp).
- parametresinterface.h / .cpp (graphique) : fenêtre « Mon profil » (FenetreProfil).
- design/animations : classe Confettis (guirlande de fanions + confettis + message), lancée par
  MainWindow::celebrer() quand une commande est passée (commande.cpp), quand le client signe le bon de
  commande, et quand un devis est confirmé (produitinterface.cpp : annoncerCommandeDevis).
- Fichiers touchés : main.cpp (Parametres::initialiser, Sons::precharger, barre de titre sombre),
  mainwindow.h / .cpp (profil cliquable, celebrer), intro/ (sons), commande.cpp (sons, fête),
  produitinterface.cpp (fête), employeinterface.h / .cpp (photo partagée avec le profil),
  langue/fr_ar.tsv (traductions des nouveaux textes), darsan3a.pro, resources.qrc.

## Mise à jour : même style visuel dans tous les modules (v16, déc. 2026)
- Accueil : l'accueil animé de « darsan3a final » remplace le tableau de bord de la v15
  (accueil/accueil.h, accueil.cpp, accueilinterface.cpp repris de final ; tableauaccueil.h/.cpp retirés).
  Le bandeau des métiers est caché sur l'Accueil (il a son propre ruban), comme dans final.
  Fichiers touchés : accueil/, mainwindow.h, mainwindow.cpp, darsan3a.pro.
- Nouvelle fenêtre de message commune : design/fenetres.h / .cpp (Fenetre::message, confirmer, choisir,
  information, warning, critical, question). Bandeau en dégradé, coins arrondis, jamais de fond noir,
  tailles compactes (titre 15 px, texte 13 px, boutons 32 px). Les 147 QMessageBox gris de Windows de tous les
  modules et les 7 QMessageBox personnalisés passent par elle (seul l'appel change, pas la logique).
  AtelierUi::message / confirmer (et donc « Déconnexion ») utilisent aussi cette fenêtre.
- Onglets : même style partout (celui de l'Atelier : actif en dégradé, inactif blanc) : Fenetre::onglet(actif)
  pour les boutons-onglets (Commandes | Ventes, Fournisseurs | Achats, corbeille) et Fenetre::styleOnglets()
  pour les QTabWidget (Stock, chiffre d'affaires de l'Accueil, statistiques des commandes).
- Fenêtres moins grandes : titres des fenêtres Produits / Atelier / Devis 24 -> 20 px, boutons du bas 46 -> 40 px ;
  titres des fenêtres de détail (Commandes, Clients, Fournisseurs) 22 -> 20 px.
- Guirlande (Confettis) : UNIQUEMENT quand on ajoute une commande (page Commandes), sans fenêtre par-dessus.
  Plus de guirlande à la signature du bon de commande ni à la confirmation d'un devis (seulement le son).
  « Commande modifiée » s'affiche dans la fenêtre commune.
- Aucune table modifiée : pas de script SQL. produit.cpp (IA « autres couleurs ») n'est pas modifié.

## v17 (Mariem) : page « Gérer les Face ID »
- visage/visage.h/.cpp : `Visage::liste()` (employés avec un Face ID), `Visage::estAdministrateur()`.
- visage/visageinterface.h/.cpp : fenêtre `FenetreGestionVisages` (recherche, une carte par employé,
  « Supprimer » avec confirmation). Supprimer = `EMPLOYE.VISAGE = NULL`, la fiche employé reste.
- login.h/.cpp : lien « Gérer les Face ID » à côté de « Enregistrer mon visage » (login + mot de passe
  d'un administrateur demandés). Aucun changement de base : pas de script SQL.

## v18 (Mariem) : logo Dar el san3aa comme icône
- icons/icone_app.png (logo sur fond crème), icons/logo_darsan3a.png (logo complet), icons/logo_embleme.png : ajoutés dans resources.qrc.
- main.cpp : `a.setWindowIcon(...)` -> le logo sur toutes les fenêtres (Face ID compris) et la barre des tâches.
- darsan3a.pro : `win32: RC_ICONS = icone_app.ico` -> icône du .exe. Page « Gérer les Face ID » : logo dans le bandeau.

## v20 (Mariem) : essayage IA + filtres Genre / Stock
- produit/essayage.h/.cpp (métier) : morphologie (genre + taille -> mesures), zone du corps selon la catégorie,
  détourage de la photo avec l'IA « autres couleurs » (Produit::preparerPhoto / recolorer, inchangés).
- produit/essayageinterface.h/.cpp (graphique) : fenêtre « Essayage virtuel » (corps sans visage, tenue de base
  blanche, collection à gauche, « Ma tenue » à droite, devis / fiche en haut).
- produit/produit.h/.cpp : genre de l'article (colonne GENRE facultative, déduit de la catégorie sinon).
- produit/produitinterface.cpp : bouton « Essayage » (fiche + haut de page), filtres Genre et Stock, nouveau style
  des 4 listes, champ Genre dans le formulaire. mainwindow.h : ouvrirEssayage + 3 pointeurs (zone MODULE PRODUIT).
- SQL : sql/maj_genre_produit.sql (ajoute seulement PRODUIT.GENRE, ne supprime rien).

## v21 — Essayage refait (photos réalistes par IA)
- Fichiers touchés : produit/essayage.h/.cpp (métier), produit/essayageinterface.h/.cpp (graphique), produit/produitinterface.cpp (boutons « Essayage » sobres, plus aucun symbole ✦ dans Produits). Aucun fichier des collègues modifié. Aucun changement SQL (sql/maj_genre_produit.sql de v20 reste valable).
- Le mannequin dessiné de v20 est supprimé : la photo est générée par Google Gemini (modèle « gemini-3.1-flash-image », environ 0,07 $ la photo) à partir des photos des articles, sans visage, tenue de base blanche pour ce qui n'est pas couvert.
- La clé API se saisit dans l'application (bouton « Clé API ») et reste dans les paramètres Windows (QSettings DarElSanaa/Essayage). Elle n'est jamais dans le code ni sur GitHub.
- Ouvert depuis la page Produits : aucun article choisi d'office. Ouvert depuis une fiche : cet article est dans la tenue ; si c'est un pantalon, sa taille est demandée en premier.
- Tailles du marché : Femme hauts XS–XXL, pantalons EU 34–46 ; Homme hauts XS–XXL, pantalons W28–W40 (pouces). Guide des tailles affiché.
- Fiabilité : chaque photo est vérifiée par l'utilisateur (« Valider » l'enregistre dans images_marketing à côté de l'exécutable, « Refaire » relance). Les photos déjà générées sont relues du cache sans nouveau coût et sans connexion.
- L'IA « autres couleurs » est gardée : la photo de référence envoyée à Gemini est recolorée par Produit::preparerPhoto / Produit::recolorer quand on essaie une autre couleur.
- (mise à jour du 13 déc.) Google ne donne plus de photo gratuite par l'API Gemini (« limit: 0 »). Service par défaut : **Try-On Diffusion** (RapidAPI, plan Basic gratuit, environ 100 requêtes par mois), IA spécialisée dans l'essayage. Une requête par article : chaque article est posé sur la photo précédente (ordre bas → robe → haut → veste), avec une graine fixe par corps (même mannequin pour toute la collection). Chaque étape est gardée en cache.
- Le visage est retiré automatiquement : détection par le module Visage (YuNet) puis recadrage sous le menton ; sans visage détecté, le haut de la photo (18 %) est retiré.
- Gemini reste disponible dans « Clé API » (payant : facturation à activer sur Google Cloud). Les deux clés sont gardées séparément (QSettings DarElSanaa/Essayage : cleTryOn, cleApi, service).

## Intégration Client, Fournisseur, Équipement (reprise de Fashion-Connect integration-4.0)
- Client : nouvelle version des collègues (5 métiers de la vente en gros, panneau « Ventes en gros », clic sur
  l'anneau = fenêtre « Statistiques des clients », recherche par les premières lettres). Les anciens métiers
  « Anniversaires et offres » et « Plafond de crédit » de la page Clients sont retirés (comme dans integration-4.0).
  Nouveau fichier client/metiersclientinterface.cpp ; mainwindow.ui (panneau metiersPanelCli), mainwindow.h, darsan3a.pro.
  Les colonnes de CLIENTS sont ajoutées toutes seules au démarrage (Client::preparerBase).
  Non repris (pour ne pas toucher aux modules Produit et Commande) : la remise boutique dans la facture pro forma
  et la déduction de l'avoir (COMMANDE.AVOIR) dans les commandes.
- Fournisseur : nouvelle version (historique « Activité récente » gardé dans activite_fournisseurs.json avec le nom
  de l'utilisateur, « Exporter PDF » dans Actions rapides, contact séparé en e-mail + téléphone avec indicatif du pays)
  + l'onglet Achats (demandes d'achat, bons, réception) de cette version gardé tel quel.
- Équipement : nouvelle version (modèles et pièces lus dans la base, plus de catalogue écrit dans le code).
- Langue (arabe) et fenêtres de message communes (Fenetre::) gardées dans les trois modules.

## Rapidité
- Page Clients : la recherche attend 250 ms de pause avant d'interroger Oracle (plus une requête par lettre) ;
  recherche / filtre / tri ne relisent que le tableau (pas les cartes, les métiers ni le graphique) ;
  les 4 chiffres des cartes viennent d'une seule requête (Client::compteurs) ; le tableau est dessiné une seule fois.
- Animations (bandeau des métiers, bas de la sidebar) : plus de dessin quand la fenêtre est réduite.

## v23 (Mariem) : nouveau design complet, aux couleurs de la carte de visite

Aucune fonctionnalité changée : seulement l'apparence. Les données (codes couleur des produits, métier IA des couleurs, essayage, visage) n'ont pas été touchées.

- **Palette « Atelier »** (design/design.h) : pétrole #0B5C63, nuit #0A464C, menthe #C4ECE2, orange #E2712B, crème #F5EFE5, papier #FFFDF8, encre #16363A. Toutes les feuilles de style des modules ont été converties vers cette palette (plus de dégradés).
- **Polices** (fonts/) : DS Playfair pour les titres, DS Manrope pour le texte, DS Lemonada pour l'arabe. Chargées par Design::chargerPolices().
- **Motif** : étoiles à 8 branches (comme le fond du logo) : icons/fond.png, icons/motif_nuit.png (barre latérale), Design::motifEtoiles().
- **Intro** (intro/) : logo reveal (le fil coud un cercle, le logo se retourne en 3D, « Dar el san3aa » et le slogan arabe apparaissent). Une version courte joue aussi à la fermeture de l'application (MainWindow::closeEvent).
- **Connexion** (login.cpp, classe Vitrine) : le verso de la carte de visite, avec le logo qui s'incline vers la souris.
- **Accueil** : cartes chiffrées qui s'inclinent en 3D vers la souris.
- **Fenêtres** (design/cadre.cpp, nouveau) : toutes les boîtes de dialogue des modules ont les mêmes boutons (hauteur 38, même police, même ordre : Supprimer à gauche, Annuler puis le bouton principal à droite). Les cartes de statistiques des modules ont un léger relief qui suit la souris.

### v24 (Mariem) : rapidité, fleurs, sans emojis
- **Rapidité** : le motif, le fond de l'intro et de la connexion sont dessinés une seule fois dans une image (plus 60 fois par seconde). Les cartes de l'accueil ne s'animent que sous la souris. Plus d'ombre QGraphicsEffect sur les cartes de statistiques. La barre latérale ne redessine que sa vague.
- **Motif** : fleurs à 8 pétales emboîtées (comme le fond du logo) au lieu des étoiles : Design::fleur(), Design::fleurEmboitee().
- **Sans emojis** : tous les emojis des textes ont été retirés (traductions arabes mises à jour).
- **Fournisseurs** : initiales à la place des logos colorés, plus de drapeaux, évaluation en petites fleurs orange, icônes des statistiques en pétrole.

## v25 (Mariem) : toutes les pages sur le même gabarit + fiche fournisseur complète

- Gabarit commun (design/gabarit.h/.cpp), comme la page Produits, dans Employés, Commandes, Clients, Fournisseurs, Équipements, Stock et Atelier :
  - les boutons d'action (Imprimer / Exporter / Statistiques... et le bouton principal « + ... ») sont en haut à droite, sur la ligne du titre, même taille (38 px) partout ;
  - une seule recherche : celle de la barre du haut (la 2e barre de recherche des pages est cachée ; Stock et Atelier y sont maintenant branchés) ;
  - les filtres sont des pastilles comme « Genre : tous » de Produits ;
  - plus de bannière ni de carte « Actions rapides » (leurs boutons sont dans la barre du haut).
- PDF et factures imprimés sur fond blanc.
- Fournisseurs :
  - « Modifier » s'ouvre en page entière (même page que « Nouveau fournisseur »), plus de petite fenêtre ;
  - société, e-mail obligatoire, plusieurs numéros (Mobile, Fixe, Fax, WhatsApp) avec « + Ajouter un numéro » ;
  - localisation : adresse + carte (OpenStreetMap, fournisseur/cartegps.h/.cpp) où l'on pose l'épingle ; il faut Internet pour la carte ;
  - l'oeil ouvre la fiche : coordonnées, carte, boutons « Itinéraire avec Google Maps » et « Voir sur Google Maps », et l'historique des achats (date, articles, total, statut, paiement, document) ;
  - tableau : e-mail et numéros sur deux lignes ; carte « Évaluation des fournisseurs » (anneau 5 → 1, moyenne au centre) dans la colonne de droite.
- Base : 3 colonnes ajoutées à FOURNISSEUR (ADRESSE, LATITUDE, LONGITUDE) et CONTACT agrandi, par l'appli au premier lancement ou par sql/maj_fournisseur_localisation.sql. Toujours 8 tables.

## v26 (Mariem) : intro plus fluide + localisation depuis la fiche fournisseur

- Intro (ouverture et fermeture) : le motif de fleurs est dessiné une seule fois (l'onde est un cercle qui s'agrandit), puis collé dans le fond ; le logo fini et son halo sont gardés en image ; l'opacité de la fenêtre n'est changée que quand elle bouge ; les feuilles de style de la fenêtre principale sont appliquées avant l'animation (main.cpp), plus au milieu de la vague.
- Fiche fournisseur (oeil) : on peut placer le fournisseur directement sur la carte (chercher l'adresse ou cliquer sur la carte), puis « Enregistrer cette position » ; « Itinéraire avec Google Maps » marche dès qu'il y a une épingle.

## v27 (Mariem) : carte en Tunisie, tableau fournisseurs aéré, tous les PDF comme celui des produits

- Carte (fournisseur/cartegps.cpp) : fond CARTO « Voyager » (noms en lettres latines, proche de Google Maps), vue de toute la Tunisie au départ, recherche d'adresse limitée à la Tunisie (et raccourcie petit à petit si l'adresse est trop longue). On peut coller la position copiée dans Google Maps (« 36.7512, 10.2234 ») ou un lien Google Maps (même court) : c'est le plus fiable.
- Tableau des fournisseurs : plus de cases à cocher, colonnes et lignes plus aérées.
- design/pdfmaison.h/.cpp : même en-tête que le catalogue des produits (bandeau pétrole + logo blanc + ligne orange, page blanche, pied de page) pour les PDF des fournisseurs, clients, relevé de dépôt-vente, commandes et équipements. PDF des employés sur fond blanc.
- Google Maps directement dans l'appli : impossible sans clé API Google payante (et QtWebEngine n'existe pas avec MinGW) ; les boutons ouvrent Google Maps dans le navigateur.

## v29 (Mariem)

- Menu de gauche : le module ouvert est marqué par une ligne orange continue (plus trois petits traits).
- Même mot partout pour le bouton d'export : « Imprimer » (comme Produits) dans Employés, Commandes, Clients, Fournisseurs et Équipements.

## v30 (Mariem)

- Fournisseurs (formulaire et fiche) : pendant qu'on tape l'adresse, une liste d'adresses en Tunisie s'ouvre sous le champ (comme dans un navigateur) ; en choisir une pose l'épingle sur la carte. Service gratuit Photon (photon.komoot.io, données OpenStreetMap), Internet nécessaire.

## v31 (Mariem)

- Stock, « Commander au fournisseur » : nouvelle carte « Fournisseur » avec ses coordonnées à jour (société, type, pays, statut, évaluation, e-mail, tous les numéros, adresse, GPS), ce qu'on a déjà commandé chez lui, et les boutons Écrire un e-mail / Appeler / Itinéraire avec Google Maps. Métier : Stock::coordonnees() (stock/stock.cpp).

## v32 (Mariem) : essayage virtuel GRATUIT (sans API payante)

- Nouveau service par défaut « Gratuit » : des IA open source hébergées gratuitement par Hugging Face, appelées directement en HTTPS (aucune bibliothèque à installer, aucune carte bancaire) :
  1. le mannequin aux mesures de la taille est créé par FLUX.1 schnell (une seule fois par corps et par vue, gardé en cache) ;
  2. chaque article est posé dessus par FASHN VTON 1.5 (hauts, bas, robes) ; si elle est saturée, IDM-VTON (hauts) ou OOTDiffusion (bas, robes) prend le relais ;
  3. en dernier secours, Try-On Diffusion (RapidAPI) si une clé est enregistrée.
- Quota : sans compte, Hugging Face ne donne que quelques photos par jour. Avec un compte gratuit et un jeton « Read » (bouton « Réglages IA » → « Obtenir une clé »), environ 5 minutes de calcul par jour, soit 10 à 15 photos. Chaque photo reste en cache : une tenue déjà faite ne compte plus.
- « Refaire » : refait seulement le dernier article (autre graine) ; sur le corps seul, crée un autre mannequin pour ce corps.
- Le visage est toujours retiré à la fin (Essayage::sansVisage) ; la validation « Valider / Refaire » reste obligatoire avant le marketing.
- Fichiers : produit/clientgradio.h/.cpp (nouveau, appel des Spaces Gradio), produit/essayage.h/.cpp (service Gratuit, mannequin, IA de secours), produit/essayageinterface.cpp (fenêtre « Réglages IA » avec 3 services, textes d'attente), produit/libwebp/ (nouveau : décodeur WebP de Google, licence BSD, car ces IA renvoient leurs photos en WebP), darsan3a.pro.
- Après avoir décompressé : relancer qmake (nouveaux fichiers). Aucun changement SQL, aucun autre module touché.
- Test sans Internet : la variable d'environnement DARSAN3A_IA_TEST=http://127.0.0.1:8765 remplace les serveurs par un faux serveur local.

## v33 (Mariem) : photo d'essayage en grand

- La photo remplit tout le cadre « Photo d'essayage » (plus de marge grise) : elle reste entière (corps jamais coupé) et le décor du studio est prolongé sur les côtés par la même photo floutée, avec des bords fondus.
- Bouton « Plein écran » (ou double-clic sur la photo) : la photo sur tout l'écran ; Échap ou un clic pour revenir.
- Fichiers : produit/essayageinterface.h/.cpp seulement.

## v34 (Mariem) : bouton « Aide » + « Darsan3aa chat bot » (dossier aide/)
- Barre du haut : bouton « Aide » (« مساعدة » en arabe) à gauche de la cloche ; la recherche se raccourcit pour lui laisser
  la place. Un clic ouvre / ferme un petit panneau à droite (370 px), qui glisse depuis la droite.
- Panneau : en-tête pétrole avec le logo et « Darsan3aa chat bot », le bot « écrit » (trois points) puis la réponse
  s'affiche lettre par lettre ; « Hey ! Comment puis-je vous aider ? » + questions préparées (celles du module affiché
  d'abord). Réponses avec les vrais noms des boutons de l'application, et chiffres en direct (articles, rupture,
  commandes, clients, fournisseurs, employés, équipements).
- Après chaque réponse : « Ai-je répondu à votre question ? » Oui / Non + « À quel point cette conversation vous a été
  utile ? » (5 étoiles). « Non » propose tout de suite d'autres réponses (et l'IA si le jeton est réglé).
- Apprentissage (QSettings DarElSanaa/Chatbot) : les notes renforcent / affaiblissent le lien « mot de la question ->
  réponse » ; une réponse mal notée est évitée la fois suivante pour la même question ; une réponse de l'IA mal notée
  est oubliée ; les questions mal notées sont gardées dans « aRevoir » (les 50 dernières) pour compléter la base.
- Langue : suit l'application (français / arabe, de droite à gauche) ; MainWindow::apresChangementLangue prévient le panneau.
- Jetons : la base locale répond sans Internet (0 jeton). Seulement si elle ne sait pas, une petite IA gratuite
  Hugging Face (router.huggingface.co, modèles Qwen2.5-7B / Llama-3.1-8B / Gemma-2-9B, 220 jetons maximum) avec le MÊME
  jeton que l'essayage (QSettings DarElSanaa/Essayage, clé jetonHf ; icône de clé du chat ou « Réglages IA »).
  Ses réponses sont gardées en cache : la même question ne coûte plus rien.
- Fichiers ajoutés : aide/aide.h, aide/aide.cpp (métier), aide/aideinterface.h, aide/aideinterface.cpp (graphique).
  Fichiers touchés : mainwindow.h / .cpp (bouton, placement, langue, fermeture à la déconnexion), darsan3a.pro.
  Aucune table modifiée : pas de script SQL.

## v35 (Mariem) : rapidité (base : v34 chatbot)

Profilage (valgrind/callgrind) : la page de connexion prenait à elle seule ~45 % du processeur, et chaque changement de module redessinait toute la nouvelle page à chaque image de la transition.
- login.cpp (Vitrine) : une fois l'entrée finie (2,6 s), fond + motif + logo + textes + bord sont gardés dans une image ; chaque image ne redessine que la couture autour du logo et la vague du bas (petites zones). L'image n'est refaite que quand le logo s'incline vers la souris.
- design/animations.cpp (TransitionModule) : la transition est opaque et utilise une photo de la nouvelle page prise une seule fois ; la vraie page (tableaux, cartes, styles) n'est plus redessinée 35 fois pendant l'animation. Durée 0,45 s au lieu de 0,55 s.
- Mesure (même parcours de 8 modules) : 11,8 s de processeur avant, 8,9 s après.

## v36 — Anglais + chatbot tout en français (base v35)
- Nouvelle langue : anglais (3e langue). Dictionnaire `langue/fr_en.tsv` (≈3 300 phrases), ajouté à `resources.qrc`.
- `langue/langue.h/.cpp` : `Langue::Anglais`, `Langue::anglais()`, choix du dictionnaire selon la langue, mots-outils anglais, majuscules et ponctuation à l'anglaise. Réglage enregistré "fr" / "ar" / "en".
- `parametres/parametres.h/.cpp` + `parametresinterface.cpp` : le choix de langue (Mon profil) devient 3 boutons Français / English / العربية (`Parametres::setLangue`).
- Chatbot (`aide/*`) : en français il parle uniquement français (« Bonjour ! Comment puis-je vous aider ? ») ; 33 sujets traduits en anglais ; l'IA répond dans la langue de l'appli ; les messages du bot ne sont plus retraduits.
- `mainwindow.cpp` : bouton « Aide » / « Help » / « مساعدة ».

## v37 (Mariem) : couleurs plus claires et plus vivantes (base : v36 anglais)

Ses coéquipiers trouvaient l'appli trop sombre (« boutique de luxe ») : même mise en page, palette éclaircie partout (styles, dessins, images de fond, icônes) :
- pétrole #0B5C63 → #13878A, nuit (barre latérale, survols) #0A464C → #0F6F74, pétrole clair #17727A → #1DA19F, sauge #5E8F89 → #5AA29B ;
- crème #F5EFE5 → #FAF6EF, lin #EEE6D8 → #F3EDE3, traits #E3D9C8 → #EAE2D5 et #D2C6B2 → #DCD2C1 ;
- orange #E2712B, menthe, textes et données couleur des produits inchangés ; essayage et visage non touchés.

## v38 — Impression des listes, boutons, photos des articles (base v37)

- Client, Fournisseur, Équipement : « Imprimer » ouvre la même page que « Imprimer le catalogue » des produits
  (aperçu des feuilles A4 à gauche, Réglages à droite : contenu affiché ou tout, exemplaires, PDF / PNG / imprimante ;
  Annuler / Imprimer en bas). Code commun : design/tableauimprimable.h/.cpp (TableauImprimable + ouvrirImpressionListe),
  qui réutilise DocumentImprimable et pageImpression du module Produits. Les PDF ont l'en-tête du catalogue.
- Boutons : même effet partout au survol / sélection (fond lin #F3EDE3, bord #DCD2C1) ; gabarit + feuilles de style des modules.
- Photos des articles : le fond est retiré avec le masque de l'IA de recoloration (Produit::preparerPhoto, non modifiée),
  l'article est posé en plus petit et centré sur un fond uni #F3EDE3 (ProduitInterface::FOND_PHOTO) :
  cartes Produits, aperçu du formulaire, détail, catalogue PDF, devis, pro forma et cartes de l'Atelier.
  Plus de fond par saison. Calcul fait une fois par photo, gardé en cache (dossier cache de l'appli, articles_sans_fond).
  Si le masque n'est pas fiable (article qui touche tous les bords), la photo est gardée telle quelle.
- Nouvelles phrases ajoutées à langue/fr_ar.tsv et langue/fr_en.tsv.

## v39 — Retouches Équipements, Employés, Stock, infobulles, cadenas (base v38)

- Employés : « Emplois du temps » s'appelle maintenant « Planning » (bouton, page « Planning des employés », messages).
  Bouton Confirmer en orange de la palette (plus de vert foncé) ; Retour à droite avec les autres boutons, comme Annuler ailleurs.
- Équipements > Planning d'entretien : présenté comme les pages de l'appli (bandeau pétrole, carte blanche, barre du bas
  avec Fermer et Générer le planning) ; dimanche en lin, aujourd'hui en pastille pétrole.
- Équipements : colonne de droite ramenée à 290 px (comme Stock, Commandes, Clients).
- Pièces : le bouton Enregistrer (durée de vie) ne déborde plus du panneau.
- Stock : colonne Actions comme dans Équipements (icônes de même taille, alignées à gauche, colonne de 120 px).
- Infobulles : chaque bouton dit ce qu'il fait au survol (design/cadre.cpp, aideBouton) ; infobulles aux couleurs de l'appli.
- Cadenas : nouvelle fenêtre (pose et retrait) avec un cadenas 3D qui tourne lentement (un tour en 9 s), dessiné en QPainter ;
  le minuteur ne tourne que lorsque la fenêtre est ouverte.
- Phrases ajoutées à langue/fr_ar.tsv et fr_en.tsv.

## v40 — Équipement (entretien + fiche diagnostic), graphiques, défilement, Stock

- Équipement, « Imprimer » : même page que les autres modules. Contenu au choix :
  « Toutes les machines » / « Machines affichées » (N°, machine, qui travaille dessus, état, prochain entretien,
  pièces à changer) ou « Diagnostic : <machine> » (sélectionnée par défaut si une ligne est choisie).
  La fiche diagnostic (design/documentsections.h/.cpp, même en-tête que le catalogue) contient : état, responsable,
  dernier / prochain entretien, cadenas ; « Ce qu'il faut faire » ; les pièces (usure, état) ; l'historique des entretiens
  (date, fait par, ce qui a été réparé, pièces changées, ce qui a été pris dans le stock). Un tableau coupé reprend
  sa ligne de titres sur la page suivante.
- Entretien : icône « coche » dans les actions de chaque machine (et après « Fait » dans le Planning). La fenêtre note
  la date, qui l'a fait, ce qui a été réparé, les pièces changées (leur usure repart de zéro) et les articles pris dans
  le stock (retirés du stock). S'il manque quelque chose, un achat « En attente » est créé pour le fournisseur.
  Base : métier Entretien (equipement.h/.cpp), historique dans la colonne EQUIPEMENT.HISTORIQUE_ENTRETIEN
  (VARCHAR2(4000), ajoutée automatiquement si elle manque ; pas de nouvelle table).
  Stock : nouveaux types « Fourniture », « Produit d'entretien », « Pièce d'équipement » et l'unité « litre ».
- Tableau Équipement : texte plus grand (nom 13 px, badges 11 px), colonnes rééquilibrées, nom trop long coupé avec « … ».
- Graphiques en anneau : au survol d'une couleur, infobulle « nom, nombre · pourcentage » (Équipement, Clients,
  Commandes, Fournisseurs ; Produits et Employés l'avaient déjà). Code commun : design/survolanneau.h.
- Défilement : une seule barre fine, crème et arrondie dans toute l'appli (Cadre::styleDefilement, posée sur chaque barre).
  Fournisseurs : plus de boutons de pages, toute la liste défile.
- Stock par couleur : le nom de la couleur seulement (le code #… n'est plus affiché).
- Stock : onglets dans le même contrôle et à la même place que dans l'Atelier (au-dessus du tableau, avant le filtre).
- Phrases ajoutées à langue/fr_ar.tsv et fr_en.tsv.

## v41 : identifiants, impression PDF / Excel, plannings, profil (2026-12-15)

- **Identifiants** : partout le même format, comme les achats (`ACH-011`) : `CLI-`, `FRN-`, `EQP-`, `CMD-`, `EMP-`, `ART-`, `DP-`. Seul l'affichage change : l'identifiant de la base est gardé (`design/identifiant.h`).
- **Imprimer** : Commandes, Stock, Employés, Fournisseurs, Clients, Équipements et Atelier ouvrent la même page que Produits. On choisit PDF, PNG, imprimante **ou Excel** ; en Excel, l'aperçu montre le classeur tel qu'il s'ouvrira, aux couleurs du PDF (`design/excelmaison.*`, fichier .xlsx écrit sans bibliothèque externe).
- **Achats** : on choisit l'achat puis l'étape à imprimer (demande, bon de commande, bon de réception, facture), ou la liste de tous les achats.
- **Atelier > Imprimer** : « Mesures et besoins : produit » = mesures de chaque taille + consommation par pièce + ce qu'il faut du stock pour les demandes en cours (manques en rouge).
- **Planning des employés** : sans dégradé. Vue « Semaine » (calendrier, nouveau `design/calendriersemaine.*`) :
  - « Tous les employés » : une carte par service et par jour (Production, Administration, Livraison, Technique) avec les initiales des personnes ; les livraisons de la semaine (COMMANDE + LIVRER) et les entretiens des machines ;
  - un seul employé : son emploi du temps heure par heure, ses livraisons et ses entretiens ; double-clic sur un jour vide = ajouter un créneau.
  - La vue « Tableau » (une ligne par employé) est gardée ; la génération s'ouvre avec le bouton « Générer ».
- **Planning d'entretien (Équipements)** : même calendrier. Colonne « Demandes d'entretien » :
  - « Signaler une machine » : machine, qui, pourquoi (obligatoire), urgent ;
  - la demande arrive dans les notifications (« Demande d'entretien ») ; un clic ouvre le planning ;
  - « Accepter » : l'IA (règles, sans service payant) prend le premier créneau de 2 h libre dans les 14 jours, pendant le service d'un technicien du domaine (poste technicien / mécanicien / maintenance / électricien / réparateur), le moins chargé ; elle explique son choix. L'entretien apparaît dans le planning de ce technicien (page Employés > Planning).
  - Base : une colonne `EQUIPEMENT.DEMANDE_ENTRETIEN` (ajoutée automatiquement, pas de nouvelle table). La demande disparaît quand l'entretien est noté.
- **Mon profil** : nouvelle fenêtre plus large : carte d'identité (photo, poste, `EMP-xxx`, ancienneté, heures de la semaine, prochain service), informations en tuiles, réglages.
- Traductions arabe et anglaise ajoutées pour les nouveaux textes.

## v42 : genre des articles, mêmes boutons partout, pas de noir (2026-12-15)

- **Produits, genre** : sans la colonne `PRODUIT.GENRE`, le genre choisi n'était pas enregistré et l'article repassait en « Mixte ». La colonne est maintenant ajoutée toute seule au démarrage (comme `sql/maj_genre_produit.sql`). Le filtre « Genre : Homme » ne montre plus que les articles Homme (avant : aussi les mixtes).
- **Boutons d'action des tableaux** (Commandes, Clients, Fournisseurs, Équipements, Employés, Stock, Atelier) : même bouton partout (`Gabarit::boutonAction`, 28 px, icône 17 px, même survol lin), même ordre (Voir, Modifier, action du module, Supprimer en dernier), collés à gauche, même largeur de colonne (`Gabarit::LARGEUR_ACTIONS`).
- **Identifiants** : même style partout (gras, pétrole) et même format que les achats : `DA-011`, `CMD-013`, `CLI-001`, `FOU-004`, `EQP-003`, `EMP-001`. Un code qui a ses lettres les garde (`FOU004` -> `FOU-004`).
- **Étapes Achats / Ventes** : même code et même couleurs. L'étape en cours est en orange (comme « Facture à payer »), les étapes faites en vert menthe avec la coche.
- **Pas de noir** : les fleurs vides de l'évaluation des fournisseurs étaient noires (bug de couleur) : maintenant lin. Code-barres et QR code des étiquettes en bleu nuit de la palette.

## v43 : sans Atelier ni Stock + onglet « Livraisons » + adresse sur la carte (2026-12-17)
- Retirés : dossiers atelier/ et stock/ (pages, boutons du menu, recherche, aide, notifications).
  Les sections « Module Atelier » et « Stock » plus haut ne concernent plus ce projet.
- Gardé : la classe métier Stock (fournisseur/stock.h/.cpp), nécessaire aux achats fournisseurs
  (réception de marchandise) et aux pièces des équipements. Stock::preparerBase() est appelé au démarrage.
- design/dialogue.h/.cpp : Dialogue::message / confirmer / paletteClaire (remplace AtelierUi).
- Produits / Ventes : l'étape « Fabriquer » ne crée plus d'ordre pour l'atelier ; elle confirme que ce qui
  manquait a été fabriqué (Fabrication::lancer marque la commande « fabriquée » et l'écrit dans l'historique).
- Page Commandes : 3 onglets « Commandes | Ventes | Livraisons » (commande/livraisons.cpp).
  Une ligne par livraison avec ses étapes cliquables, comme l'onglet Ventes :
  Placer sur la carte -> Livreur -> Expédier / En route -> Livrer (signature du client) -> Encaisser.
  Bouton « Itinéraire » (Google Maps jusqu'au client), compteurs : sans livreur, en route, en retard,
  livrées aujourd'hui, sans position. Les livraisons terminées et payées depuis plus de 7 jours sont masquées.
- Formulaire de commande : icône à droite du champ « Adresse » = choisir l'adresse sur la carte
  (même carte que les fournisseurs : recherche en Tunisie, suggestions, clic pour poser l'épingle).
- Base : une colonne en plus, COMMANDE.GPS_LIVRAISON VARCHAR2(40) ("lat,lon"), ajoutée toute seule au démarrage
  (et dans sql/01_base_complete.sql). Retaper l'adresse à la main efface la position.

## v44 : base projet2a, carte du client, paiement, facture légale, nouveau mail (2026-12-17)
- Connexion : DSN « DS_Projet2A », compte « projet2a » (connection.cpp). sql/01_base_complete.sql y a été
  exécuté ; il contient maintenant aussi maj_employes_molka (EMPLOYE.PRIME, CATEGORIE...), maj_genre_produit,
  maj_produit_couleurs et maj_livraisons_carte (corrige « Impossible d'insérer l'employé » : ORA-00904 PRIME).
- Clients : carte « Adresse et localisation » dans le formulaire (client/clientcarte.cpp) : adresse,
  épingle sur la carte, matricule fiscal. CLIENTS.ADRESSE / LATITUDE / LONGITUDE ; MF dans CLIENT_INFOS.
  Nouvelle commande : l'adresse et la position du client sont reprises toutes seules.
- Mon profil : la carte « Mes informations » n'apparaît plus pour un compte sans fiche employé (admin).
- Livraisons : colonnes élargies, « Livrée le … », colonne « Itinéraire ».
- Commande (repris du module Commande « sans sms ») :
  * prix HT : bon de commande, bon de livraison, e-mail, SMS, page de suivi, étiquette = Net à payer TTC
    (TVA 19 % + timbre 1 DT) ; le crédit du client est compté TTC ;
  * identité légale de l'entreprise (namespace Entreprise dans commande.h : À REMPLIR avec les vraies
    valeurs : raison sociale, adresse, MF, RNE, téléphone, RIB) + mentions légales et loi 2004-63 ;
  * « Encaisser » : mode de règlement (espèces, chèque, virement, traite, carte) + référence ;
    espèces > 5 000 DT : identité du payeur obligatoire ; COMMANDE.MODE_PAIEMENT ;
  * page du LIVREUR (/l/<id>/<jeton>, bouton « Page du livreur » dans la fiche) : il fait signer le client,
    note qui reçoit, les réserves et le paiement ; le client ne confirme plus seul depuis le suivi.
- Facture (onglet Ventes) : numéro chronologique FA-AAAA-NNNN (COMMANDE.NUM_FACTURE, unique), émetteur
  légal, MF du client, Total HT / TVA / timbre / Net à payer TTC, somme en toutes lettres, mentions légales.
- E-mails : compte darsan3aa@gmail.com ; le mot de passe d'application est dans cle_mail.txt (à côté du
  .pro, ignoré par git) et n'est plus dans le code (commandes, devis, factures, plannings des employés).
- Livreur prévenu par e-mail (commande/livraisons.cpp, prevenirLivreur) quand la commande est expédiée ou
  qu'on change de livreur en route : client, téléphone, adresse, paquets, montant TTC à encaisser, boutons
  « Itinéraire » et « Faire signer le client » (sa page). E-mail du livreur = EMPLOYE.EMAIL.
- Notification « Livrée et signée » : dit si la commande est PAYÉE (mode), à crédit ou NON PAYÉE (à encaisser).
- Module Aide (chatbot) retiré : dossier aide/, bouton « Aide » de la barre du haut.
- Mon profil : la carte d'informations est toujours affichée (identifiant, poste, CIN, téléphone...) ;
  un compte sans fiche employé voit « Mon compte » (identifiant, rôle, connexion, base).
- Barre du haut : cliquer sur le compte n'ouvre plus « Mon profil » (fenêtre gardée dans parametres/, plus appelée).
- Langue : boutons FR / EN / ع dans la barre du haut (à gauche de la cloche), à la place de « Mon profil ».
- Accueil : « Pouls de la boutique » et « Produits disponibles » (plus de mention de l'atelier).
- Factures d'avoir (commande/avoirs.cpp, table AVOIR, sql/maj_avoirs.sql) : bouton « Établir un avoir »
  dans la fenêtre de la facture. Numéro AV-AAAA-NNNN, motif, montant HT (≤ reste de la facture), TVA, TTC ;
  commande à crédit -> crédit du client diminué ; PDF dans avoirs/ + envoi par e-mail au client.
- Module Aide (chatbot) remis : bouton « Aide » à gauche de FR / EN / ع.
- Livraisons : la page monte à la place des filtres (plus de vide), lignes plus hautes, étapes plus grandes reliées
  par un trait, adresse sur deux lignes, compteurs en pastilles, bouton « Itinéraire » plein.
- Nouvelle commande : « Dicter » et « Lire un bon » à droite, à côté du numéro.
- Ventes : étape « Avoir » après la facture (commande livrée).
- Tunnel internet (cloudflared) désactivé (TUNNEL_ACTIF = false dans commande.cpp) et bouton « Lien téléphone » retiré :
  QR, page du livreur et suivi marchent sur le Wi-Fi de la boutique ; e-mails, PDF et SMS inchangés.
- Avoir aussi dans la fiche d'une commande livrée (bouton « Avoir ») et dans Ventes › Historique (ventes terminées).
- Avoir complet : paquets rendus par produit (AVOIR_LIGNE, jamais plus que livré), remise en stock (sauf
  marchandise défectueuse), remboursement (espèces / chèque n° / virement / à déduire de la prochaine commande ;
  crédit du client diminué si commande à crédit), tout dans une transaction ; motif « Annulation de la vente »
  = tous les paquets rendus. Colonnes AVOIR.REMBOURSEMENT et REMIS_EN_STOCK (sql/maj_avoirs.sql).
- Avoir : PDF dessiné comme la facture (AvoirImprimable, produitinterface.cpp) ; e-mail envoyé tout de suite au
  client (avoir joint, articles rendus, montant remboursé TTC et comment).
- SMS : cle_sms.txt (clé Tunisie SMS, ignoré par git) à côté du .pro ; l'envoi réessaie 3 fois si le réseau ne répond pas.

## Chrono + RFID en même temps (deux Arduino, deux câbles USB)
- Nouveau sketch arduino/Chrono_Production (code chrono de l'équipe : bouton à accrochage D2,
  2 afficheurs 5161BS D3-D11, LED D13 ; READY / START / STOP,MM:SS).
- La fenêtre Chrono ne prend plus le port du lecteur RFID et essaie les Arduino libres un par un.
- La balance rend toute seule un port qui répond READY / START / STOP / RFID:PRET / UID
  (ce n'est pas la balance) et cherche un autre Arduino.

## Balance : capture des étiquettes depuis l'application
- Fenêtre Balance : « Capturer » (une par étiquette), « Capturer la boîte » (couleur ignorée) et
  « Calibrer le poids » (objet de poids connu). Réglages gardés dans l'EEPROM de l'Arduino (adresse 800).
- Échanges : APPRENDRE:ROUGE -> APPRIS / ECHEC ; CALIBRER:500 -> POSER puis CALIBRE / ECHEC ; LISTE -> ETIQUETTES.
- Une couleur inconnue (boîte, main) n'efface plus l'étiquette vue juste avant.
- Le sketch Entree_Stock_Qt.ino doit être téléversé sur la carte de la balance.
- « Peser un objet » : poids en direct (PESER:1 / PESER:0 -> PESEE:248), rien n'est compté en stock, arrêt après 3 min.
- Capteur de couleur réglé pour environ 9 cm (101 ms, gain 16) : capturer et utiliser les étiquettes à la même distance.
- Smart box : l'article est posé une seule fois, couleur et poids lus en même temps (environ 0,5 s après la pose
  dans un essai simulé). Sans couleur, l'Arduino cherche jusqu'à 1,2 s puis envoie ART:AUCUNE.
- La boîte doit être vide à la connexion (zéro du poids et couleur de fond).
- Zéro automatique : boîte vide et stable 1,5 s, un reste de moins de 25 g est remis à 0 ; bouton « Zéro » sinon.
  Un article doit peser plus de 25 g. La couleur de la boîte vide (fond) est mesurée à chaque zéro et ignorée.
- Couleur à distance : on compare la lumière avant et après la pose (direction du changement), pas la quantité.
  Le poids déclenche la lecture. Doute = INCONNUE plutôt qu'une mauvaise couleur. Capturer l'article posé dans la boîte.
- Le capteur est relancé tout seul si l'Arduino a redémarré au milieu d'une lecture.
- Un article doit peser plus de 10 g (et non 25). Lecteur MP3 sans accusé de réception : une réponse perdue bloquait la carte. Chien de garde 8 s. Trace des échanges : %TEMP%\darsan3a_balance.log

## Page Clients refaite, essayage simplifié

- Clients : même gabarit que Produits (titre et boutons en haut, 4 cartes de chiffres, onglets, filtres en listes, tableau,
  colonne de droite). Un clic sur une carte de chiffres filtre la liste. Trois onglets :
  - « Clients » : la liste, avec la prochaine commande attendue et ce que la boutique doit payer ;
  - « À suivre » : une seule ligne par boutique (encaisser, puis plafond dépassé, puis relancer), la plus urgente d'abord, avec
    « Encaisser » ou « Commander », « Écrire » et « Noter un appel » (date de rappel). Une boutique déjà contactée passe en bas ;
  - « Vente en gros » : grille, contrat, pré-commandes, dépôt-vente et avoir de chaque boutique. Les 5 métiers s'ouvrent en page
    entière (mcOuvrir dans client/metiersclientinterface.cpp).
- Fiche d'une boutique en page entière (oeil, ligne « À suivre », notification) : à faire, coordonnées, crédit, achats, fil des
  commandes, articles préférés, articles à proposer, commandes, vente en gros.
- Règles de suivi : client/suiviclient.cpp. Le rythme demande 3 commandes ; « à relancer » = en retard de plus d'un quart du rythme
  (5 jours au moins), ou 90 jours sans commande si le rythme n'est pas connu, ou 30 jours après l'inscription sans rien commander. Les seuils sont en haut du fichier.
- Ce qu'une boutique doit = ses commandes livrées ou en cours non payées, TTC, plus le reste de son crédit (dépôt-vente). Le même
  chiffre est affiché partout. Les achats et les statistiques sont HT.
- « Écrire » : le message est déjà rédigé selon la raison ; rien ne part sans « Envoyer ». La date est notée dans CLIENTS.RELANCES,
  par raison : E:date (e-mail) ou E:date:T:date de rappel (appel), séparés par « ; » (colonne ajoutée toute seule au démarrage par Client::preparerBase, pas de nouvelle table).
- « Imprimer » (client/impressionclient.cpp) : on choisit les clients dans la liste de gauche (Tous, Aucun, recherche). Si la liste
  est filtrée, les clients affichés sont déjà choisis ; le bouton « Imprimer » d'une fiche ouvre la même page avec ce client.
  Chaque client a sa fiche complète, sur ses propres pages ; en PDF, un seul fichier ou un fichier par client ; en Excel, une
  feuille par client. La liste (une ligne par client) reste au choix dans « Contenu ».
- Page Imprimer commune (produit/produitinterface.*, design/tableauimprimable.*) : carte facultative à gauche de l'aperçu, documents
  en plusieurs parties (DocumentImprimable::parties), réglages qui défilent sur un petit écran, bouton grisé s'il n'y a rien à imprimer.
- Nouveaux fichiers (relancer qmake) : client/suiviclient.*, client/clientgraphique.*, client/suiviclientinterface.cpp,
  client/ficheclient.cpp, client/impressionclient.cpp.
- Fiche : un clic sur un article de « À lui proposer » ouvre « Nouvelle commande » avec la boutique et l'article déjà choisis. Dans ce
  cas (et depuis « Commander »), la question « Client déjà connu » n'est pas posée (commande/commande.cpp).
- Une page de métier ouverte se ferme quand on cherche ou qu'on change de page ; s'il y a une saisie, l'appli demande d'abord.
- Langue : une phrase à trous du dictionnaire (« Dans %1 jours ») est maintenant reconnue dans le texte affiché (« Dans 12 jours »).
- Essayage : RapidAPI (Try-On Diffusion) et Gemini retirés. Reste l'IA de ce PC, et les IA gratuites de Hugging Face en secours.
- Arduino : les boutons « Simuler » (chrono, balance, badge) sont cachés ; Ctrl + Maj + E dans la fenêtre les montre.

## Plafond de crédit : prévenir le client

- Commande « À crédit » refusée car le plafond est dépassé : la fenêtre propose « Prévenir le client » (MainWindow::refuserPlafond).
  Le client reçoit un e-mail avec son crédit actuel, la commande, son plafond et ce qu'il doit régler (corpsMailPlafond).
  Rien n'est envoyé sans ce clic. Sans adresse e-mail, ou si le plafond est 0, le bouton n'apparaît pas.

## Accueil : mur de notes « à faire »

- Remplace « Commandes par statut » et « Ventes récentes » sur la page Accueil. Ces chiffres restent dans Commandes et Produits.
- accueil/notesafaire.* (métier) : lit ce qu'il reste à faire dans EQUIPEMENT, COMMANDE, PRODUIT, DEMANDE_ACHAT et ARTICLE_STOCK.
  Aucune table ni colonne en plus. Une commande ne donne qu'une note : sa prochaine étape (fabriquer, livreur, livraison).
  Livraisons et entretiens : 7 jours avant. Les seuils sont en haut de notesafaire.h.
- accueil/murnotes.* (graphique) : on attrape une note, elle se détache, on la lance (ou on la lâche sur le panier) quand c'est fait.
  Rond « coche » ou touche Suppr : pareil sans glisser. Clic ou Entrée : ouvre la fiche. Déplacer une note garde sa place.
- Jeter une note ne change pas la base. Le message en bas propose « Annuler » ou la vraie mise à jour (« Marquer livrée »,
  « Noter l'entretien »...), avec la même confirmation que dans le module (MainWindow::mettreAJourFicheNote).
- Clic sur le panier : notes jetées depuis 30 jours, à remettre au mur. Une machine réparée qui retombe en panne donne une nouvelle note.
- Notes perso, ordre et panier : QSettings « DarElSanaa / NotesAccueil », pour chaque utilisateur, sur ce PC.
- Fournisseurs::avancerAchat (fournisseur/fournisseurinterface.*) : l'étape suivante d'un achat, appelée par le mur.
- Nouveaux fichiers (relancer qmake) : accueil/notesafaire.*, accueil/murnotes.*.

## Bouton « + » et « Ma liste à faire »

- Bouton « + » de la barre du haut (design/boutonplus.*) : au survol, Nouveau produit, Nouvelle commande, Nouveau client,
  Nouveau fournisseur, Nouvel équipement, puis « Ma liste à faire » avec le nombre de tâches. Clavier : Entrée, flèches, Échap.
  Chaque poste ne voit que ce qu'il a le droit de créer (niveau « Modifier » de parametres/droits.cpp) : MainWindow::actionsPlus().
  Les mêmes actions sont dans Ctrl + K. Un formulaire déjà commencé : l'appli demande avant de le quitter.
- « Ma liste à faire » (accueil/maliste.*) s'ouvre après la connexion, pour tous les postes, si la personne a quelque chose à faire.
  Administrateur : tout, avec les devis, les boutiques à relancer et les plannings à valider. Vendeur : commandes, devis, boutiques.
  Magasinier : achats, matières et articles presque épuisés. Couturier : ses machines, ses entretiens, ce qu'il faut fabriquer.
  Livreur : ses livraisons et les paiements à encaisser. En haut : les horaires du jour (planning validé).
- Les notes viennent de NotesAFaire::maListe() (accueil/notesafaire.*), les mêmes que le mur de l'Accueil : une note cochée dans la
  liste est faite sur le mur, et l'inverse. Aucune table en plus. Cocher ne change pas la base : un bouton propose la vraie mise à jour.
- Cloche d'une ligne : rappel dans 1 heure, 3 heures ou demain matin (notification « rappels », seulement pour cette personne).
  L'application doit être ouverte ; un rappel passé pendant l'absence arrive à la prochaine connexion.
- Rappels, « Ne plus l'ouvrir aujourd'hui » : QSettings « DarElSanaa / NotesAccueil », pour chaque utilisateur, sur ce PC.
- Nouveaux fichiers (relancer qmake) : design/boutonplus.*, accueil/maliste.*.

## Commandes : une seule liste pour Commandes, Ventes et Livraisons

- commande/listescommandes.* : les 3 onglets utilisent le même tableau, les mêmes cartes, filtres, étapes et boutons d'action
  (avant : 3 listes écrites séparément dans commande.cpp). Ce qui change d'un onglet à l'autre est décrit dans un seul
  tableau en haut du fichier (titres, colonnes, filtres, cartes). lireCommandes / lireVentes / lireLivraisons remplissent des
  « LigneListe » ; les boutons d'une ligne sont créés seulement quand elle devient visible.
- Montants : TTC en grand, HT en dessous (liste et Historique). Cartes du haut : un clic filtre la liste.
- Écran étroit (moins de 1480 px) : la colonne de droite est remplacée par le bouton « Statistiques ».
- Historique : une seule fonction dessine les cartes des ventes terminées et des commandes supprimées.
- CRUD, stock, crédit, e-mails, voix, OCR, étiquettes, avoirs : règles inchangées dans commande.cpp.

## Rapidité

- Une requête par table au lieu d'une par ligne : Livraisons, produits d'une commande (Commande::chercher), numéros de facture
  de l'Historique, chiffres de l'accueil (Accueil::chiffres, VentesParJour).
- connection.cpp, creerIndex() : 10 index (IX_...) créés tout seuls au premier démarrage, s'ils manquent. Aucune donnée modifiée.
- Notifications : vérifiées toutes les 60 s (et 1 s après un changement) ; la cloche s'ouvre tout de suite avec la liste connue.
- Accueil : lu une seule fois à la connexion (actualiserAccueil(false) rejoue l'animation sans relire la base).
- Bouton « Détails » de la carte Chiffre d'affaires : rouvre la fenêtre chiffre d'affaires, achats, bénéfice, prix d'achat,
  qui n'était plus accessible depuis le nouvel accueil.
- Retiré : ancien accueil caché de mainwindow.ui, fonctions que plus rien n'appelait dans tous les modules.
- Nouveaux fichiers (relancer qmake) : commande/listescommandes.*.

## Arduino rangé dans les modules
- Plus de classe Arduino ni de fichiers .h / .cpp à part : le dossier arduino/ garde seulement les 3 croquis .ino.
- Balance + couleur (EntreeStock) : produit.h, produit.cpp, produitinterface.cpp.
- Badges RFID (PointageRfid) : employe.h, employe.cpp, employeinterface.cpp.
- Chrono de production : fournisseurinterface.cpp (QSerialPort directement).
- Cadre commun des 3 fenêtres : design/fenetres.h.

## Deux parties par module
Chaque module a seulement une partie code et une partie interface (les fichiers à part ont été rangés dedans) :
- `module.h` / `module.cpp` : le code (classes, règles, requêtes SQL) ;
- `moduleinterface.h` / `moduleinterface.cpp` : l'interface (pages, fenêtres, dessins).
Modules : accueil, aide, client, commande, design, employe, equipement, fournisseur, parametres, produit, visage.
`intro` (interface seulement) et `langue` (code seulement) ont une seule partie.

## App liquide = interfaces de l'application complète

- Base : Application-Complete (branche integration-final). Ajouts propres à cette version :
  - Clients : bouton « Carte » (toutes les boutiques sur la carte) et bouton « Historique » dans la fiche d'une boutique ;
  - mêmes tailles de tableaux, cartes et colonnes dans tous les modules (constantes de Gabarit, Gabarit::styleTableau) ;
  - mode sombre seulement après la connexion ; accords « 1 commande / 2 commandes » ;
  - e-mails : port 465, puis 587 tout seul si le premier est bloqué.
- « Mes tâches » est remplacé par « Ma liste à faire » (bouton « + »).
