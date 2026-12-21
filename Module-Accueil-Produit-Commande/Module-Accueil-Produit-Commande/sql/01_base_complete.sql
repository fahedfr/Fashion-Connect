-- =============================================================================
--  BASE COMPLETE de la version « darsan3a stock atelier » (compte darsan3a_stock)
--  A executer avec la connexion darsan3a_stock dans SQL Developer, touche F5.
--  Enchaine les 3 scripts du dossier sql/ :
--    1) darsan3a_base_commune.sql : toutes les tables des modules + donnees de demonstration
--    2) maj_sans_perte.sql        : colonnes des nouveaux metiers (commande, produit, accueil)
--    3) maj_stock_atelier.sql     : modules Stock et Atelier (+ articles de demonstration)
--    4) maj_devis.sql             : devis (table DEVIS) + COMMANDE.A_FABRIQUER
--    5) maj_achats.sql            : achats aux fournisseurs (table DEMANDE_ACHAT) + ACHAT.NUMERO_DEMANDE
--  ATTENTION : la partie 1 supprime puis recree les tables de CE compte (pas celles de projet2a).
-- =============================================================================

-- =============================================================================
--  DAR EL SAN3AA : BASE DE DONNEES DU PROJET COMPLET (Oracle) - VERSION CORRIGEE
--    EMPLOYE | CLIENTS | FOURNISSEUR | PRODUIT | EQUIPEMENT | COMMANDE (+ livraison)
--
--  A executer dans SQL Developer avec F5 (Run Script).
--
--  !!! ATTENTION : CE SCRIPT SUPPRIME PUIS RECREE TOUTES LES TABLES (toutes vos donnees sont perdues).
--  !!! Pour une base deja remplie, executez plutot sql/maj_sans_perte.sql (aucune donnee perdue).
--
--  Corrections par rapport a la version d'origine :
--    - suppression automatique des anciennes tables (relancable sans erreur)
--    - INSERT INTO CLIENT -> INSERT INTO CLIENTS (avec les bonnes colonnes)
--    - INSERT FOURNISSEUR adaptes aux colonnes de la table (CODE, PAYS, ...)
--    - accents corriges
-- =============================================================================

--  ENCODAGE : ouvrir ce fichier en UTF-8 dans SQL Developer
--    (Outils > Preferences > Environnement > Encodage = UTF-8, puis rouvrir le fichier),
--    sinon les accents (Robe brodée, Livrée...) sont enregistres mal ecrits.
--    Les textes avec accents sont ecrits avec UNISTR(...) : ils sont corrects dans tous les cas.

SET DEFINE OFF;

-- -----------------------------------------------------------------------------
--  0) Suppression des anciennes tables (si elles existent)
-- -----------------------------------------------------------------------------
BEGIN
  FOR t IN (SELECT table_name FROM user_tables
            WHERE table_name IN ('DEMANDE_ACHAT','DEVIS','DEMANDE_PRODUCTION','STOCK_COULEUR','ACHAT','ARTICLE_STOCK',
                                 'PRESENCE','CONTENIR','LIVRER','FABRIQUER','COMMANDE','EQUIPEMENT','PRODUIT',
                                 'FOURNISSEUR','CLIENT','CLIENTS','EMPLOYE'))
  LOOP
    EXECUTE IMMEDIATE 'DROP TABLE "' || t.table_name || '" CASCADE CONSTRAINTS PURGE';
  END LOOP;
END;
/

BEGIN
  EXECUTE IMMEDIATE 'DROP SEQUENCE SEQ_PRODUIT';
EXCEPTION WHEN OTHERS THEN NULL;
END;
/

BEGIN
  EXECUTE IMMEDIATE 'DROP SEQUENCE EQUIPEMENT_SEQ';
EXCEPTION WHEN OTHERS THEN NULL;
END;
/

-- Anciennes tables du module Equipements (versions precedentes du script) : supprimees
-- si elles existent. Le module n'a plus de table a lui : tout est dans EQUIPEMENT.
BEGIN
  FOR t IN (SELECT table_name FROM user_tables
            WHERE table_name IN ('CADENAS','PIECE','PIECE_MODELE','PIECE_TYPE','MODELE','PLANNING_ENTRETIEN'))
  LOOP
    EXECUTE IMMEDIATE 'DROP TABLE "' || t.table_name || '" CASCADE CONSTRAINTS PURGE';
  END LOOP;
  FOR s IN (SELECT sequence_name FROM user_sequences
            WHERE sequence_name IN ('CADENAS_SEQ','PIECE_SEQ','PIECE_TYPE_SEQ','MODELE_SEQ','PIECE_MODELE_SEQ','PLANNING_SEQ'))
  LOOP
    EXECUTE IMMEDIATE 'DROP SEQUENCE ' || s.sequence_name;
  END LOOP;
END;
/

BEGIN
  EXECUTE IMMEDIATE 'DROP PROCEDURE CREER_PIECES';
EXCEPTION WHEN OTHERS THEN NULL;
END;
/

BEGIN
  EXECUTE IMMEDIATE 'DROP SEQUENCE SEQ_PRESENCE';
EXCEPTION WHEN OTHERS THEN NULL;
END;
/


-- =============================================================================
--  1) EMPLOYE  (module Employés + authentification + presence du jour)
-- =============================================================================
CREATE TABLE EMPLOYE (
    ID_EMPLOYE     NUMBER(10)     CONSTRAINT PK_EMPLOYE PRIMARY KEY,
    CIN            VARCHAR2(8)    NOT NULL CONSTRAINT UQ_EMPLOYE_CIN UNIQUE,
    NOM            VARCHAR2(50)   NOT NULL,
    PRENOM         VARCHAR2(50)   NOT NULL,
    POSTE          VARCHAR2(50)   NOT NULL,
    TELEPHONE      VARCHAR2(8)    NOT NULL,
    EMAIL          VARCHAR2(100)  CONSTRAINT UQ_EMPLOYE_EMAIL UNIQUE,
    SALAIRE        NUMBER(10,3)   NOT NULL,
    DATE_EMBAUCHE  DATE           DEFAULT SYSDATE NOT NULL,
    LOGIN          VARCHAR2(30)   NOT NULL CONSTRAINT UQ_EMPLOYE_LOGIN UNIQUE,
    MOT_DE_PASSE   VARCHAR2(64)   NOT NULL,
    ADRESSE        VARCHAR2(150),
    -- ---- presence du jour (ancienne table PRESENCE) ----
    DATE_PRESENCE    DATE,
    STATUT_PRESENCE  VARCHAR2(10),   -- PRESENT, ABSENT ou CONGE
    HEURE_ARRIVEE    VARCHAR2(5),
    HEURE_DEPART     VARCHAR2(5),
    CONSTRAINT CK_EMPLOYE_CIN     CHECK (LENGTH(CIN) = 8),
    CONSTRAINT CK_EMPLOYE_PRESENCE CHECK (STATUT_PRESENCE IS NULL OR STATUT_PRESENCE IN ('PRESENT', 'ABSENT', 'CONGE')),
    CONSTRAINT CK_EMPLOYE_TEL     CHECK (LENGTH(TELEPHONE) = 8),
    CONSTRAINT CK_EMPLOYE_SALAIRE CHECK (SALAIRE > 0),
    CONSTRAINT CK_EMPLOYE_EMAIL   CHECK (EMAIL IS NULL OR EMAIL LIKE '%_@_%._%')
);


-- =============================================================================
--  2) CLIENTS  (module Clients)
-- =============================================================================
CREATE TABLE CLIENTS (
    ID          VARCHAR2(10)   CONSTRAINT PK_CLIENTS PRIMARY KEY,   -- ex: CLI001
    NOM         VARCHAR2(100)  NOT NULL,
    EMAIL       VARCHAR2(100)  CONSTRAINT UQ_CLIENTS_EMAIL UNIQUE,
    TEL         VARCHAR2(20),
    VILLE       VARCHAR2(50),
    STATUT      VARCHAR2(10)   DEFAULT 'Actif' NOT NULL
                CONSTRAINT CK_CLIENTS_STATUT CHECK (STATUT IN ('Actif','Inactif')),
    RESPONSABLE VARCHAR2(100),
    DELAI_PAIEMENT NUMBER(3)   DEFAULT 0 NOT NULL,
    PLAFOND     NUMBER(10,2)   DEFAULT 0 NOT NULL CONSTRAINT CK_CLIENTS_PLAFOND CHECK (PLAFOND >= 0),
    CREDIT      NUMBER(10,2)   DEFAULT 0 NOT NULL CONSTRAINT CK_CLIENTS_CREDIT  CHECK (CREDIT  >= 0),
    DATE_AJOUT  DATE           DEFAULT SYSDATE NOT NULL
);


-- =============================================================================
--  3) FOURNISSEUR  (module Fournisseurs)
-- =============================================================================
CREATE TABLE FOURNISSEUR (
    ID_FOURNISSEUR    NUMBER(10)     CONSTRAINT PK_FOURNISSEUR PRIMARY KEY,
    CODE              VARCHAR2(10)   NOT NULL CONSTRAINT UQ_FOURNISSEUR_CODE UNIQUE,
    NOM               VARCHAR2(100)  NOT NULL,
    TYPE_FOURNISSEUR  VARCHAR2(30)   NOT NULL,
    CONTACT           VARCHAR2(200)  NOT NULL,
    PAYS              VARCHAR2(30)   NOT NULL,
    STATUT            VARCHAR2(15)   DEFAULT 'Actif' NOT NULL
                      CONSTRAINT CK_FOURNISSEUR_STATUT CHECK (STATUT IN ('Actif', 'En attente')),
    EVALUATION        NUMBER(1)      DEFAULT 0 NOT NULL
                      CONSTRAINT CK_FOURNISSEUR_EVAL CHECK (EVALUATION BETWEEN 0 AND 5),
    DATE_AJOUT        DATE           DEFAULT SYSDATE NOT NULL
);


-- =============================================================================
--  4) PRODUIT  (module Produits)
-- =============================================================================
CREATE TABLE PRODUIT (
    ID_PRODUIT      NUMBER(10)     CONSTRAINT PK_PRODUIT PRIMARY KEY,
    NOM             VARCHAR2(100)  NOT NULL,
    CATEGORIE       VARCHAR2(50)   NOT NULL,
    MATIERE         VARCHAR2(50),
    COULEUR         VARCHAR2(30),
    TAILLE          VARCHAR2(60),     -- composition du paquet, ex : 'XS:5;S:5;M:5;L:5;XL:5;XXL:5'
    PRIX            NUMBER(10,3)   NOT NULL,
    QUANTITE        NUMBER(10)     DEFAULT 0 NOT NULL,
    IMAGE           VARCHAR2(250),
    ID_FOURNISSEUR  NUMBER(10),
    DESCRIPTION     VARCHAR2(1000),
    TYPE_TISSU      VARCHAR2(50),     -- ex : 'Toile', 'Maille', 'Satin' (module Produits)
    SAISON          VARCHAR2(20),     -- proposee par l'IA ; NULL = recalculee a chaque lecture
    COULEURS_DISPO  VARCHAR2(250),    -- autres couleurs, ex : 'Gris #7C8087;Jaune #F2C94C' (IA de recoloration)
    STOCK_COULEURS  VARCHAR2(1000),   -- stock de chaque couleur : code=paquets|prix piece|composition;...
                                      -- ex : '#222222=3|6.000|XS:5,S:5,M:5;#7C8087=2|6.500|XS:4,S:4,M:4'
                                      -- QUANTITE = total des couleurs ; PRIX et TAILLE = couleur de la photo
    PRIX_ACHAT      NUMBER(10,3),     -- prix d'achat d'une piece chez le fournisseur (Accueil : achats, benefice)
    GENRE           VARCHAR2(10),     -- Femme, Homme, Mixte, Enfant (filtre Genre, essayage IA)
    CONSTRAINT FK_PRODUIT_FOURNISSEUR FOREIGN KEY (ID_FOURNISSEUR)
        REFERENCES FOURNISSEUR (ID_FOURNISSEUR) ON DELETE SET NULL,
    CONSTRAINT CK_PRODUIT_PRIX     CHECK (PRIX > 0),
    CONSTRAINT CK_PRODUIT_QUANTITE CHECK (QUANTITE >= 0),
    CONSTRAINT CK_PRODUIT_SAISON   CHECK (SAISON IS NULL OR SAISON IN ('Printemps', 'Ete', 'Automne', 'Hiver')),
    CONSTRAINT CK_PRODUIT_GENRE    CHECK (GENRE IS NULL OR GENRE IN ('Femme', 'Homme', 'Mixte', 'Enfant'))
);

CREATE SEQUENCE SEQ_PRODUIT START WITH 6 INCREMENT BY 1 NOCACHE;


-- =============================================================================
--  5) EQUIPEMENT  (module Équipements)
-- =============================================================================
CREATE TABLE EQUIPEMENT (
    ID_EQUIPEMENT              NUMBER        CONSTRAINT PK_EQUIPEMENT PRIMARY KEY,
    NOM                        VARCHAR2(50)  NOT NULL,
    TYPE_EQUIPEMENT            VARCHAR2(30)  NOT NULL,
    MARQUE                     VARCHAR2(30),
    NUMERO_SERIE               VARCHAR2(30)  NOT NULL,
    DATE_ACHAT                 DATE,
    PRIX_ACHAT                 NUMBER(10,3),
    ETAT                       VARCHAR2(20)  DEFAULT 'Fonctionnel' NOT NULL,
    DATE_DERNIERE_MAINTENANCE  DATE,
    FREQUENCE_MAINTENANCE      NUMBER        DEFAULT 90 NOT NULL,
    ID_EMPLOYE                 NUMBER(10),                          -- employe responsable (UTILISER)
    MODELE                     VARCHAR2(80),                        -- modele, ex. 'Juki DDL-8700' (vide = inconnu)
    PIECES                     VARCHAR2(2000),                      -- pieces d'usure : 'nom|duree de vie|O/N|date;...'
    CADENAS_CODE               VARCHAR2(64),                        -- cadenas : empreinte SHA-256 du code (vide = libre)
    CADENAS_RAISON             VARCHAR2(200),                       -- cadenas : raison du blocage
    CADENAS_DATE               DATE,                                -- cadenas : date de pose
    CADENAS_TECHNICIEN         NUMBER(10),                          -- cadenas : id de l'employe qui l'a pose (simple attribut, sans FK)
    DATE_ENTRETIEN_PREVU       DATE,                                -- planning : prochain entretien prevu
    CONSTRAINT FK_EQUIPEMENT_EMPLOYE FOREIGN KEY (ID_EMPLOYE)       -- seul lien EQUIPEMENT -> EMPLOYE (UTILISER)
        REFERENCES EMPLOYE (ID_EMPLOYE) ON DELETE SET NULL,
    CONSTRAINT CK_EQUIPEMENT_CADENAS CHECK ((CADENAS_CODE IS NULL AND CADENAS_RAISON IS NULL AND CADENAS_DATE IS NULL)
        OR (CADENAS_CODE IS NOT NULL AND CADENAS_RAISON IS NOT NULL AND CADENAS_DATE IS NOT NULL)),
    CONSTRAINT UQ_EQUIPEMENT_SERIE UNIQUE (NUMERO_SERIE),
    CONSTRAINT CK_EQUIPEMENT_PRIX CHECK (PRIX_ACHAT IS NULL OR PRIX_ACHAT > 0),
    CONSTRAINT CK_EQUIPEMENT_ETAT CHECK (ETAT IN ('Fonctionnel', 'En maintenance', 'En panne', 'Hors service')),
    CONSTRAINT CK_EQUIPEMENT_FREQUENCE CHECK (FREQUENCE_MAINTENANCE BETWEEN 1 AND 365)
);

-- Identifiant automatique pour les machines ajoutees depuis l'application
CREATE SEQUENCE EQUIPEMENT_SEQ START WITH 6 INCREMENT BY 1 NOCACHE;

CREATE OR REPLACE TRIGGER EQUIPEMENT_TRG
BEFORE INSERT ON EQUIPEMENT
FOR EACH ROW
BEGIN
    IF :NEW.ID_EQUIPEMENT IS NULL THEN
        SELECT EQUIPEMENT_SEQ.NEXTVAL INTO :NEW.ID_EQUIPEMENT FROM SYS.DUAL;
    END IF;
END;
/

--  6) COMMANDE  (module Commandes : la commande + sa livraison)
--     les produits de la commande sont dans CONTENIR, le livreur dans LIVRER
-- =============================================================================
CREATE TABLE COMMANDE (
    ID                VARCHAR2(30)   CONSTRAINT PK_COMMANDE PRIMARY KEY,   -- CMD-001
    ID_CLIENT         VARCHAR2(10),                                          -- association PASSER
    CLIENT            VARCHAR2(150)  NOT NULL,                               -- nom du client
    DATE_COMMANDE     DATE           DEFAULT SYSDATE NOT NULL,
    STATUT            VARCHAR2(30)   NOT NULL,
    PAIEMENT          VARCHAR2(30)   NOT NULL,
    MONTANT           NUMBER(12,3)   DEFAULT 0 NOT NULL,
    -- ---- livraison de la commande ----
    NUM_LIVRAISON     VARCHAR2(30)   CONSTRAINT UQ_COMMANDE_LIVRAISON UNIQUE,   -- LIV-001
    ADRESSE           VARCHAR2(250),
    LIVREUR           VARCHAR2(150),                                         -- nom du livreur
    DATE_LIVRAISON    DATE,
    GPS_LIVRAISON     VARCHAR2(40),             -- "lat,lon" : adresse choisie sur la carte (onglet Livraisons)
    STATUT_LIVRAISON  VARCHAR2(30),
    -- ---- nouveaux métiers : attributs ajoutés (aucune nouvelle table) ----
    REMISE            NUMBER(5,2)    DEFAULT 0 NOT NULL,                     -- remise de fidélité (%)
    HISTORIQUE        VARCHAR2(4000),                                        -- timeline : date|action|détail par ligne
    CONSTRAINT FK_COMMANDE_CLIENT FOREIGN KEY (ID_CLIENT)
        REFERENCES CLIENTS (ID) ON DELETE SET NULL,
    CONSTRAINT CK_COMMANDE_ID CHECK (ID LIKE 'CMD-%'),
    CONSTRAINT CK_COMMANDE_STATUT CHECK (STATUT IN (UNISTR('Pr\00E9paration'), 'En cours', UNISTR('Livr\00E9e'), UNISTR('Annul\00E9e'))),
    CONSTRAINT CK_COMMANDE_PAIEMENT_CR CHECK (PAIEMENT IN ('En attente', UNISTR('Pay\00E9'), UNISTR('Rembours\00E9'),
                                                        UNISTR('\00C0 cr\00E9dit'))),   -- À crédit : CLIENTS.CREDIT
    CONSTRAINT CK_COMMANDE_REMISE CHECK (REMISE BETWEEN 0 AND 100),
    CONSTRAINT CK_COMMANDE_MONTANT CHECK (MONTANT >= 0),
    CONSTRAINT CK_COMMANDE_STATUT_LIV CHECK (STATUT_LIVRAISON IS NULL OR
        STATUT_LIVRAISON IN (UNISTR('Planifi\00E9e'), 'En cours', UNISTR('Livr\00E9e'), UNISTR('Retard\00E9e'))),
    CONSTRAINT CK_COMMANDE_DATE_LIV CHECK (DATE_LIVRAISON IS NULL OR DATE_LIVRAISON >= DATE_COMMANDE)
);


-- =============================================================================
--  7) CONTENIR  (association CONTENIR : commande 1,n <-> produit 0,n, + quantite en paquets)
-- =============================================================================
CREATE TABLE CONTENIR (
    ID_COMMANDE  VARCHAR2(30)  NOT NULL,
    ID_PRODUIT   NUMBER(10)    NOT NULL,
    QUANTITE     NUMBER(10)    NOT NULL,
    COMPOSITION  VARCHAR2(100),                -- paquet personnalisé "XS:5;S:10;..." (NULL = paquet standard)
    CONSTRAINT PK_CONTENIR PRIMARY KEY (ID_COMMANDE, ID_PRODUIT),
    CONSTRAINT CK_CONTENIR_QUANTITE CHECK (QUANTITE > 0),
    CONSTRAINT FK_CONTENIR_COMMANDE FOREIGN KEY (ID_COMMANDE)
        REFERENCES COMMANDE (ID) ON DELETE CASCADE,
    CONSTRAINT FK_CONTENIR_PRODUIT FOREIGN KEY (ID_PRODUIT)
        REFERENCES PRODUIT (ID_PRODUIT) ON DELETE CASCADE
);


-- =============================================================================
--  8) LIVRER  (association LIVRER : commande 1,n <-> employe 1,n)
-- =============================================================================
CREATE TABLE LIVRER (
    ID_COMMANDE  VARCHAR2(30)  NOT NULL,
    ID_EMPLOYE   NUMBER(10)    NOT NULL,
    CONSTRAINT PK_LIVRER PRIMARY KEY (ID_COMMANDE, ID_EMPLOYE),
    CONSTRAINT FK_LIVRER_COMMANDE FOREIGN KEY (ID_COMMANDE)
        REFERENCES COMMANDE (ID) ON DELETE CASCADE,
    CONSTRAINT FK_LIVRER_EMPLOYE FOREIGN KEY (ID_EMPLOYE)
        REFERENCES EMPLOYE (ID_EMPLOYE) ON DELETE CASCADE
);


-- =============================================================================
--  DONNEES DE DEPART
-- =============================================================================

-- ---------- EMPLOYE ----------
-- (..., ADRESSE, DATE_PRESENCE, STATUT_PRESENCE, HEURE_ARRIVEE, HEURE_DEPART)
INSERT INTO EMPLOYE VALUES (1, '09876543', 'Ben Salah', 'Ranym', 'Administrateur', '22123456', 'ranym@darsan3a.tn', 1800.000, TO_DATE('2024-09-01','YYYY-MM-DD'), 'admin', 'admin123', NULL, TO_DATE('2026-11-06','YYYY-MM-DD'), 'PRESENT', '08:12', '16:55');
INSERT INTO EMPLOYE VALUES (2, '08765432', 'Gharbi',    'Salma', 'Couturier',      '23234567', 'salma@darsan3a.tn', 1100.000, TO_DATE('2025-01-15','YYYY-MM-DD'), 'salma', 'salma123', NULL, TO_DATE('2026-11-05','YYYY-MM-DD'), 'ABSENT',  NULL,    NULL);
INSERT INTO EMPLOYE VALUES (3, '07654321', 'Trabelsi',  'Walid', 'Livreur',        '24345678', 'walid@darsan3a.tn',  950.000, TO_DATE('2025-03-10','YYYY-MM-DD'), 'walid', 'walid123', 'Tunis', NULL, NULL, NULL, NULL);    -- zone de livraison : Tunis
INSERT INTO EMPLOYE VALUES (4, '06543210', 'Khelifi',   'Nour',  'Vendeur',        '25456789', 'nour@darsan3a.tn',   980.000, TO_DATE('2025-06-01','YYYY-MM-DD'), 'nour',  'nour123', NULL, NULL, NULL, NULL, NULL);
INSERT INTO EMPLOYE VALUES (5, '05432109', 'Ben Salah', 'Sami',  'Livreur',        '26567890', NULL,                 950.000, TO_DATE('2025-07-20','YYYY-MM-DD'), 'sami',  'sami123',  'Sousse', NULL, NULL, NULL, NULL);   -- zone de livraison : Sousse

-- ---------- CLIENTS ----------
-- (ID, NOM de la boutique, EMAIL, TEL, VILLE, STATUT, RESPONSABLE, DELAI_PAIEMENT, PLAFOND, CREDIT, DATE_AJOUT)
INSERT INTO CLIENTS VALUES ('CLI001', 'Lina Boutique',  'amira@gmail.com',   '50111222', 'Ariana', 'Actif', 'Amira Ben Salah', 30, 5000, 0, TO_DATE('2025-02-10','YYYY-MM-DD'));
INSERT INTO CLIENTS VALUES ('CLI002', 'Elyssa Mode', 'youssef@gmail.com', '50222333', 'Tunis',  'Actif', 'Youssef Trabelsi', 0, 3000, 0, TO_DATE('2025-05-03','YYYY-MM-DD'));
INSERT INTO CLIENTS VALUES ('CLI003', 'Sahel Chic',     NULL,                '50333444', 'Sousse', 'Actif', 'Salma Gharbi', 30, 0, 0, TO_DATE('2025-08-21','YYYY-MM-DD'));
INSERT INTO CLIENTS VALUES ('CLI004', 'Carthage Fashion',    'leila@yahoo.fr',    '50444555', 'Tunis',  'Actif', 'Leila Mansour', 60, 8000, 6855.400, TO_DATE('2026-01-12','YYYY-MM-DD'));

-- ---------- FOURNISSEUR ----------
-- (ID, CODE, NOM, TYPE_FOURNISSEUR, CONTACT, PAYS, STATUT, EVALUATION, DATE_AJOUT)
INSERT INTO FOURNISSEUR VALUES (1, 'FOU001', 'Textiles du Sahel', 'Tissu',       'contact@textsahel.tn / 73111222',   'Tunisie', 'Actif', 4, SYSDATE);
INSERT INTO FOURNISSEUR VALUES (2, 'FOU002', 'Soie Carthage',     'Tissu',       'ventes@soiecarthage.tn / 71222333', 'Tunisie', 'Actif', 5, SYSDATE);
INSERT INTO FOURNISSEUR VALUES (3, 'FOU003', 'Merceries Medina',  'Accessoires', '71333444',                          'Tunisie', 'Actif', 3, SYSDATE);
INSERT INTO FOURNISSEUR VALUES (4, 'FOU004', 'Emballages Plus',   'Fournitures', 'info@emballplus.tn / 74444555',     'Tunisie', 'Actif', 3, SYSDATE);

-- ---------- PRODUIT ----------
INSERT INTO PRODUIT (ID_PRODUIT, NOM, CATEGORIE, MATIERE, COULEUR, TAILLE, PRIX, QUANTITE, IMAGE, ID_FOURNISSEUR, DESCRIPTION) VALUES (1, UNISTR('Robe brod\00E9e'),     'Robe',     'Lin',   'Blanc',     'XS:2;S:2;M:2;L:2;XL:2;XXL:2', 189.000, 13, 'tile_robe.png',     1, UNISTR('Robe brod\00E9e \00E0 la main, en lin l\00E9ger.'));
INSERT INTO PRODUIT (ID_PRODUIT, NOM, CATEGORIE, MATIERE, COULEUR, TAILLE, PRIX, QUANTITE, IMAGE, ID_FOURNISSEUR, DESCRIPTION) VALUES (2, 'Kaftan',          'Kaftan',   'Lin',   'Turquoise', 'XS:2;S:2;M:2;L:2;XL:2;XXL:2', 245.000,  5, 'tile_kaftan.png',   2, 'Kaftan traditionnel tunisien.');
INSERT INTO PRODUIT (ID_PRODUIT, NOM, CATEGORIE, MATIERE, COULEUR, TAILLE, PRIX, QUANTITE, IMAGE, ID_FOURNISSEUR, DESCRIPTION) VALUES (3, UNISTR('Jupe pliss\00E9e'),    'Jupe',     'Soie',  'Orange',    'XS:2;S:2;M:2;L:2;XL:2;XXL:2',  95.000,  1, 'tile_jupe.png',     2, UNISTR('Jupe pliss\00E9e fluide en soie.'));
INSERT INTO PRODUIT (ID_PRODUIT, NOM, CATEGORIE, MATIERE, COULEUR, TAILLE, PRIX, QUANTITE, IMAGE, ID_FOURNISSEUR, DESCRIPTION) VALUES (4, 'Pull en laine',   'Pull',     'Laine', 'Gris',      'XS:2;S:2;M:2;L:2;XL:2;XXL:2', 120.000,  3, 'tile_pull.png',     1, 'Pull chaud en laine.');
INSERT INTO PRODUIT (ID_PRODUIT, NOM, CATEGORIE, MATIERE, COULEUR, TAILLE, PRIX, QUANTITE, IMAGE, ID_FOURNISSEUR, DESCRIPTION) VALUES (5, 'Pantalon en lin', 'Pantalon', 'Lin',   'Vert',      'XS:2;S:2;M:2;L:2;XL:2;XXL:2', 110.000,  0, 'tile_pantalon.png', 1, UNISTR('Pantalon l\00E9ger en lin.'));

-- ---------- EQUIPEMENT ----------
-- dates de maintenance calculees depuis aujourd'hui : l'alerte de maintenance reste parlante
-- MODELE : modele du catalogue ; PIECES : pieces d'usure (courroie a changer sur la Piqueuse plate 1)
INSERT INTO EQUIPEMENT (ID_EQUIPEMENT, NOM, TYPE_EQUIPEMENT, MARQUE, NUMERO_SERIE, DATE_ACHAT, PRIX_ACHAT, ETAT, DATE_DERNIERE_MAINTENANCE, FREQUENCE_MAINTENANCE, ID_EMPLOYE, MODELE, PIECES)
VALUES (1, 'Piqueuse plate 1', UNISTR('Machine \00E0 coudre'), 'Juki', 'JK-DDL8700-0412', TO_DATE('2022-03-15','YYYY-MM-DD'), 1850.000, 'Fonctionnel', TRUNC(SYSDATE) - 60, 90,
        2, 'Juki DDL-8700',
        'Aiguille|7|O|' || TO_CHAR(TRUNC(SYSDATE) - 6, 'YYYY-MM-DD')
     || ';Canette|60|N|' || TO_CHAR(TRUNC(SYSDATE) - 10, 'YYYY-MM-DD')
     || ';Courroie|90|N|' || TO_CHAR(TRUNC(SYSDATE) - 102, 'YYYY-MM-DD')
     || ';Crochet rotatif|365|N|' || TO_CHAR(TRUNC(SYSDATE) - 60, 'YYYY-MM-DD')
     || ';Griffe|180|N|' || TO_CHAR(TRUNC(SYSDATE) - 60, 'YYYY-MM-DD')
     || ';Moteur|730|N|' || TO_CHAR(TRUNC(SYSDATE) - 60, 'YYYY-MM-DD')
     || ';Pied presseur|180|N|' || TO_CHAR(TRUNC(SYSDATE) - 60, 'YYYY-MM-DD'));
INSERT INTO EQUIPEMENT (ID_EQUIPEMENT, NOM, TYPE_EQUIPEMENT, MARQUE, NUMERO_SERIE, DATE_ACHAT, PRIX_ACHAT, ETAT, DATE_DERNIERE_MAINTENANCE, FREQUENCE_MAINTENANCE, ID_EMPLOYE, MODELE, PIECES)
VALUES (2, 'Piqueuse plate 2', UNISTR('Machine \00E0 coudre'), 'Brother', 'BR-S7300A-1188', TO_DATE('2023-01-20','YYYY-MM-DD'), 2100.500, 'Fonctionnel', TRUNC(SYSDATE) - 85, 90,
        2, 'Brother S-7300A',
        'Aiguille|7|O|' || TO_CHAR(TRUNC(SYSDATE) - 85, 'YYYY-MM-DD')
     || ';Canette|60|N|' || TO_CHAR(TRUNC(SYSDATE) - 85, 'YYYY-MM-DD')
     || ';Coupe-fil|180|N|' || TO_CHAR(TRUNC(SYSDATE) - 85, 'YYYY-MM-DD')
     || ';Crochet rotatif|365|N|' || TO_CHAR(TRUNC(SYSDATE) - 85, 'YYYY-MM-DD')
     || ';Griffe|180|N|' || TO_CHAR(TRUNC(SYSDATE) - 85, 'YYYY-MM-DD')
     || ';Moteur|730|N|' || TO_CHAR(TRUNC(SYSDATE) - 85, 'YYYY-MM-DD')
     || ';Pied presseur|180|N|' || TO_CHAR(TRUNC(SYSDATE) - 85, 'YYYY-MM-DD'));
INSERT INTO EQUIPEMENT (ID_EQUIPEMENT, NOM, TYPE_EQUIPEMENT, MARQUE, NUMERO_SERIE, DATE_ACHAT, PRIX_ACHAT, ETAT, DATE_DERNIERE_MAINTENANCE, FREQUENCE_MAINTENANCE, ID_EMPLOYE, MODELE, PIECES)
VALUES (3, 'Surjeteuse 4 fils', 'Surjeteuse', 'Juki', 'JK-MO6714-0077', TO_DATE('2021-09-05','YYYY-MM-DD'), 1320.000, 'En panne', TRUNC(SYSDATE) - 70, 60,
        2, 'Juki MO-6714S',
        'Aiguille droite|7|O|' || TO_CHAR(TRUNC(SYSDATE) - 70, 'YYYY-MM-DD')
     || ';Aiguille gauche|7|O|' || TO_CHAR(TRUNC(SYSDATE) - 70, 'YYYY-MM-DD')
     || UNISTR(';Boucleur inf\00E9rieur|365|N|') || TO_CHAR(TRUNC(SYSDATE) - 70, 'YYYY-MM-DD')
     || UNISTR(';Boucleur sup\00E9rieur|365|N|') || TO_CHAR(TRUNC(SYSDATE) - 70, 'YYYY-MM-DD')
     || ';Courroie|90|N|' || TO_CHAR(TRUNC(SYSDATE) - 70, 'YYYY-MM-DD')
     || UNISTR(';Couteau inf\00E9rieur|120|N|') || TO_CHAR(TRUNC(SYSDATE) - 70, 'YYYY-MM-DD')
     || UNISTR(';Couteau sup\00E9rieur|60|N|') || TO_CHAR(TRUNC(SYSDATE) - 70, 'YYYY-MM-DD')
     || ';Griffe|180|N|' || TO_CHAR(TRUNC(SYSDATE) - 70, 'YYYY-MM-DD')
     || ';Moteur|730|N|' || TO_CHAR(TRUNC(SYSDATE) - 70, 'YYYY-MM-DD')
     || ';Pied presseur|180|N|' || TO_CHAR(TRUNC(SYSDATE) - 70, 'YYYY-MM-DD'));
INSERT INTO EQUIPEMENT (ID_EQUIPEMENT, NOM, TYPE_EQUIPEMENT, MARQUE, NUMERO_SERIE, DATE_ACHAT, PRIX_ACHAT, ETAT, DATE_DERNIERE_MAINTENANCE, FREQUENCE_MAINTENANCE, ID_EMPLOYE, MODELE, PIECES)
VALUES (4, 'Brodeuse 6 aiguilles', 'Brodeuse', 'Brother', 'BR-PR680W-0031', TO_DATE('2024-04-02','YYYY-MM-DD'), 8900.000, 'En maintenance', TRUNC(SYSDATE) - 2, 120,
        2, 'Brother PR680W',
        'Aiguilles|14|O|' || TO_CHAR(TRUNC(SYSDATE) - 2, 'YYYY-MM-DD')
     || ';Cadre de broderie|365|N|' || TO_CHAR(TRUNC(SYSDATE) - 2, 'YYYY-MM-DD')
     || ';Canette|30|N|' || TO_CHAR(TRUNC(SYSDATE) - 2, 'YYYY-MM-DD')
     || ';Coupe-fil|180|N|' || TO_CHAR(TRUNC(SYSDATE) - 2, 'YYYY-MM-DD')
     || ';Crochet rotatif|365|N|' || TO_CHAR(TRUNC(SYSDATE) - 2, 'YYYY-MM-DD')
     || ';Moteur|730|N|' || TO_CHAR(TRUNC(SYSDATE) - 2, 'YYYY-MM-DD'));
INSERT INTO EQUIPEMENT (ID_EQUIPEMENT, NOM, TYPE_EQUIPEMENT, MARQUE, NUMERO_SERIE, DATE_ACHAT, PRIX_ACHAT, ETAT, DATE_DERNIERE_MAINTENANCE, FREQUENCE_MAINTENANCE, ID_EMPLOYE, MODELE, PIECES)
VALUES (5, 'Fer vapeur industriel', UNISTR('Fer \00E0 repasser'), 'Silter', 'ST-2005-8890', TO_DATE('2022-06-18','YYYY-MM-DD'), 320.000, 'Fonctionnel', TRUNC(SYSDATE) - 30, 180,
        4, 'Silter SPS 2005',
        UNISTR('Chaudi\00E8re (d\00E9tartrage)|30|O|') || TO_CHAR(TRUNC(SYSDATE) - 30, 'YYYY-MM-DD')
     || UNISTR(';Pompe \00E0 eau|365|N|') || TO_CHAR(TRUNC(SYSDATE) - 30, 'YYYY-MM-DD')
     || UNISTR(';R\00E9sistance|365|N|') || TO_CHAR(TRUNC(SYSDATE) - 30, 'YYYY-MM-DD')
     || ';Semelle|365|N|' || TO_CHAR(TRUNC(SYSDATE) - 30, 'YYYY-MM-DD')
     || ';Thermostat|365|N|' || TO_CHAR(TRUNC(SYSDATE) - 30, 'YYYY-MM-DD')
     || ';Tuyau vapeur|180|N|' || TO_CHAR(TRUNC(SYSDATE) - 30, 'YYYY-MM-DD')
     || UNISTR(';\00C9lectrovanne|365|N|') || TO_CHAR(TRUNC(SYSDATE) - 30, 'YYYY-MM-DD'));

-- ---------- COMMANDE (+ livraison) ----------
-- MONTANT = somme des (paquets x prix du paquet) ; prix du paquet = PRIX x 12 pieces
INSERT INTO COMMANDE (ID, ID_CLIENT, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, MONTANT,
                      NUM_LIVRAISON, ADRESSE, LIVREUR, DATE_LIVRAISON, STATUT_LIVRAISON)
VALUES ('CMD-001', 'CLI001', 'Amira Ben Salah', TO_DATE('2026-10-10','YYYY-MM-DD'), UNISTR('Livr\00E9e'), UNISTR('Pay\00E9'), 3708.000,
        'LIV-001', 'Ariana', 'Sami Ben Salah', TO_DATE('2026-10-12','YYYY-MM-DD'), UNISTR('Livr\00E9e'));

INSERT INTO COMMANDE (ID, ID_CLIENT, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, MONTANT,
                      NUM_LIVRAISON, ADRESSE, LIVREUR, DATE_LIVRAISON, STATUT_LIVRAISON)
VALUES ('CMD-002', 'CLI002', 'Youssef Trabelsi', TO_DATE('2026-10-13','YYYY-MM-DD'), 'En cours', UNISTR('Pay\00E9'), 2940.000,
        'LIV-002', 'Tunis Centre', 'Walid Trabelsi', TO_DATE('2026-10-18','YYYY-MM-DD'), 'En cours');

INSERT INTO COMMANDE (ID, ID_CLIENT, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, MONTANT,
                      NUM_LIVRAISON, ADRESSE, LIVREUR, DATE_LIVRAISON, STATUT_LIVRAISON)
VALUES ('CMD-003', 'CLI003', 'Salma Gharbi', TO_DATE('2026-10-16','YYYY-MM-DD'), UNISTR('Pr\00E9paration'), 'En attente', 1140.000,
        'LIV-003', 'Sousse', 'Walid Trabelsi', TO_DATE('2026-10-20','YYYY-MM-DD'), UNISTR('Planifi\00E9e'));

-- ---------- CONTENIR : produits (paquets) de chaque commande ----------
INSERT INTO CONTENIR (ID_COMMANDE, ID_PRODUIT, QUANTITE) VALUES ('CMD-001', 1, 1);   -- Robe brodée
INSERT INTO CONTENIR (ID_COMMANDE, ID_PRODUIT, QUANTITE) VALUES ('CMD-001', 4, 1);   -- Pull en laine
INSERT INTO CONTENIR (ID_COMMANDE, ID_PRODUIT, QUANTITE) VALUES ('CMD-002', 2, 1);   -- Kaftan
INSERT INTO CONTENIR (ID_COMMANDE, ID_PRODUIT, QUANTITE) VALUES ('CMD-003', 3, 1);   -- Jupe plissée

-- ---------- LIVRER : employé (livreur) de chaque commande ----------
INSERT INTO LIVRER VALUES ('CMD-001', 5);   -- Sami Ben Salah
INSERT INTO LIVRER VALUES ('CMD-002', 3);   -- Walid Trabelsi
INSERT INTO LIVRER VALUES ('CMD-003', 3);   -- Walid Trabelsi

-- ---------- Nouveaux métiers : commandes de démonstration (dates relatives à aujourd'hui) ----------
-- CMD-004 : Amira (niveau Argent à ce moment-là : remise 3 %), paquets PERSONNALISÉS
--           robe 1 paquet S:2;M:4;L:4;XL:2 (2 268 DT) + pull 3 paquets M:4;L:5;XL:3 (3 x 1 440 DT)
--           brut 6 588 DT - 3 % = 6 390,360 DT  ->  Amira passe au niveau Or
--           HISTORIQUE : une ligne par événement « date|action|détail » (CHR(10) = retour à la ligne)
INSERT INTO COMMANDE (ID, ID_CLIENT, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, MONTANT,
                      NUM_LIVRAISON, ADRESSE, LIVREUR, DATE_LIVRAISON, STATUT_LIVRAISON, REMISE, HISTORIQUE)
VALUES ('CMD-004', 'CLI001', 'Amira Ben Salah', TRUNC(SYSDATE) - 12, UNISTR('Livr\00E9e'), UNISTR('Pay\00E9'), 6390.360,
        'LIV-004', 'Ariana', 'Sami Ben Salah', TRUNC(SYSDATE) - 10, UNISTR('Livr\00E9e'), 3,
        TO_CHAR(TRUNC(SYSDATE) - 12, 'YYYY-MM-DD') || ' 10:00|' || UNISTR('Cr\00E9ation|Commande enregistr\00E9e \00B7 6390,360 DT (remise fid\00E9lit\00E9 3 %)') || CHR(10) ||
        TO_CHAR(TRUNC(SYSDATE) - 11, 'YYYY-MM-DD') || ' 09:00|Statut|' || UNISTR('Commande exp\00E9di\00E9e (en cours de livraison)') || CHR(10) ||
        TO_CHAR(TRUNC(SYSDATE) - 10, 'YYYY-MM-DD') || ' 15:00|Statut|' || UNISTR('Commande livr\00E9e au client') || CHR(10) ||
        TO_CHAR(TRUNC(SYSDATE) - 10, 'YYYY-MM-DD') || ' 15:30|Paiement|' || UNISTR('Paiement encaiss\00E9 : 6390,360 DT'));

-- CMD-005 : Leila paie À CRÉDIT (4 paquets de pulls = 5 760 DT) : CLIENTS.CREDIT = 5 760 sur un plafond de 8 000
--           -> avec CMD-004, 7 paquets de pulls vendus en 30 jours pour 3 en stock : rupture prévue dans ~12 jours
--           « En cours » : le client peut confirmer la réception depuis la page du QR code
INSERT INTO COMMANDE (ID, ID_CLIENT, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, MONTANT,
                      NUM_LIVRAISON, ADRESSE, LIVREUR, DATE_LIVRAISON, STATUT_LIVRAISON, REMISE, HISTORIQUE)
VALUES ('CMD-005', 'CLI004', 'Leila Mansour', TRUNC(SYSDATE) - 4, 'En cours', UNISTR('\00C0 cr\00E9dit'), 5760.000,
        'LIV-005', 'Tunis, Lac 2', 'Walid Trabelsi', TRUNC(SYSDATE) + 1, 'En cours', 0,
        TO_CHAR(TRUNC(SYSDATE) - 4, 'YYYY-MM-DD') || ' 11:00|' || UNISTR('Cr\00E9ation|Commande enregistr\00E9e \00B7 5760,000 DT \00B7 pay\00E9e \00E0 cr\00E9dit') || CHR(10) ||
        TO_CHAR(TRUNC(SYSDATE) - 2, 'YYYY-MM-DD') || ' 08:00|Statut|' || UNISTR('Commande exp\00E9di\00E9e (en cours de livraison)'));

INSERT INTO CONTENIR (ID_COMMANDE, ID_PRODUIT, QUANTITE, COMPOSITION) VALUES ('CMD-004', 1, 1, 'S:2;M:4;L:4;XL:2');
INSERT INTO CONTENIR (ID_COMMANDE, ID_PRODUIT, QUANTITE, COMPOSITION) VALUES ('CMD-004', 4, 3, 'M:4;L:5;XL:3');
INSERT INTO CONTENIR (ID_COMMANDE, ID_PRODUIT, QUANTITE) VALUES ('CMD-005', 4, 4);   -- Pull en laine
INSERT INTO LIVRER VALUES ('CMD-004', 5);   -- Sami Ben Salah
INSERT INTO LIVRER VALUES ('CMD-005', 3);   -- Walid Trabelsi


COMMIT;


-- =============================================================================
--  VERIFICATION
-- =============================================================================
SELECT 'EMPLOYE' AS TABLE_, COUNT(*) AS LIGNES FROM EMPLOYE
UNION ALL SELECT 'CLIENTS',     COUNT(*) FROM CLIENTS
UNION ALL SELECT 'FOURNISSEUR', COUNT(*) FROM FOURNISSEUR
UNION ALL SELECT 'PRODUIT',     COUNT(*) FROM PRODUIT
UNION ALL SELECT 'EQUIPEMENT',  COUNT(*) FROM EQUIPEMENT
UNION ALL SELECT 'COMMANDE',    COUNT(*) FROM COMMANDE
UNION ALL SELECT 'CONTENIR',    COUNT(*) FROM CONTENIR
UNION ALL SELECT 'LIVRER',      COUNT(*) FROM LIVRER;

-- Presences : dans les colonnes de EMPLOYE (plus de table PRESENCE)
SELECT ID_EMPLOYE, NOM, PRENOM, DATE_PRESENCE, STATUT_PRESENCE, HEURE_ARRIVEE, HEURE_DEPART
FROM EMPLOYE ORDER BY ID_EMPLOYE;

-- Module Equipements : metiers dans les colonnes de EQUIPEMENT (aucune table en plus)
SELECT ID_EQUIPEMENT, NOM, MODELE, LENGTH(PIECES) AS TAILLE_PIECES,
       NVL2(CADENAS_CODE, 'oui', 'non') AS CADENAS, DATE_ENTRETIEN_PREVU
FROM EQUIPEMENT ORDER BY ID_EQUIPEMENT;


-- =============================================================================
--  MISE A JOUR SANS PERTE DE DONNEES  (base deja installee)
--
--  Ajoute seulement ce qui manque, ne supprime RIEN, ne modifie aucune ligne existante :
--    PRODUIT  : TYPE_TISSU, SAISON, COULEURS_DISPO              (module Produits)
--               PRIX_ACHAT                                       (Accueil : chiffre d'achats, taux de benefice)
--    COMMANDE : REMISE, HISTORIQUE + paiement « À crédit »       (module Commande, nouveaux metiers)
--    CONTENIR : COMPOSITION                                      (paquet personnalise)
--  Aucune nouvelle table.
--
--  A executer dans SQL Developer (F5), connecte avec l'utilisateur projet2a.
--  Relancable sans risque : ce qui existe deja est simplement ignore.
--
--  NE PAS relancer darsan3a_base_commune.sql si vous voulez garder vos donnees :
--  ce script-la SUPPRIME puis recree toutes les tables.
-- =============================================================================

SET SERVEROUTPUT ON;
SET DEFINE OFF;

DECLARE
  -- ajoute une colonne seulement si elle n'existe pas encore
  PROCEDURE ajouter(p_table VARCHAR2, p_colonne VARCHAR2, p_definition VARCHAR2) IS
    nb NUMBER;
  BEGIN
    SELECT COUNT(*) INTO nb FROM user_tab_columns
    WHERE table_name = p_table AND column_name = p_colonne;
    IF nb = 0 THEN
      EXECUTE IMMEDIATE 'ALTER TABLE ' || p_table || ' ADD (' || p_colonne || ' ' || p_definition || ')';
      DBMS_OUTPUT.PUT_LINE('+ ' || p_table || '.' || p_colonne || ' ajoutee');
    ELSE
      DBMS_OUTPUT.PUT_LINE('  ' || p_table || '.' || p_colonne || ' deja presente');
    END IF;
  END;
BEGIN
  -- ---- module Produits ----
  ajouter('PRODUIT',  'TYPE_TISSU',     'VARCHAR2(50)');
  ajouter('PRODUIT',  'SAISON',         'VARCHAR2(20)');
  ajouter('PRODUIT',  'COULEURS_DISPO', 'VARCHAR2(250)');
  ajouter('PRODUIT',  'STOCK_COULEURS', 'VARCHAR2(1000)');   -- stock de chaque couleur (QUANTITE = total)
  ajouter('PRODUIT',  'PRIX_ACHAT',     'NUMBER(10,3)');     -- prix d'achat d'une piece (chiffre d'achats, benefice)

  -- ---- module Commande ----
  ajouter('CONTENIR', 'COMPOSITION',    'VARCHAR2(100)');
  ajouter('COMMANDE', 'REMISE',         'NUMBER(5,2) DEFAULT 0 NOT NULL');
  ajouter('COMMANDE', 'HISTORIQUE',     'VARCHAR2(4000)');
END;
/

-- ---- paiement « À crédit » : la contrainte est recreee avec la nouvelle valeur ----
--      (les commandes existantes sont toutes valides : 'En attente', 'Payé', 'Remboursé' restent acceptes)
--      La contrainte a jour s'appelle CK_COMMANDE_PAIEMENT_CR (meme nom que dans l'application).
DECLARE
  nb NUMBER;
BEGIN
  SELECT COUNT(*) INTO nb FROM user_constraints
  WHERE table_name = 'COMMANDE' AND constraint_name = 'CK_COMMANDE_PAIEMENT_CR';
  IF nb > 0 THEN
    DBMS_OUTPUT.PUT_LINE('  paiement « A credit » deja autorise');
  ELSE
    SELECT COUNT(*) INTO nb FROM user_constraints
    WHERE table_name = 'COMMANDE' AND constraint_name = 'CK_COMMANDE_PAIEMENT';
    IF nb > 0 THEN
      EXECUTE IMMEDIATE 'ALTER TABLE COMMANDE DROP CONSTRAINT CK_COMMANDE_PAIEMENT';
    END IF;
    EXECUTE IMMEDIATE 'ALTER TABLE COMMANDE ADD CONSTRAINT CK_COMMANDE_PAIEMENT_CR CHECK (PAIEMENT IN ' ||
                      '(''En attente'', UNISTR(''Pay\00E9''), UNISTR(''Rembours\00E9''), UNISTR(''\00C0 cr\00E9dit'')))';
    DBMS_OUTPUT.PUT_LINE('+ paiement « A credit » autorise (CK_COMMANDE_PAIEMENT_CR)');
  END IF;
END;
/

COMMIT;

-- ---- verification : vos donnees sont toujours la ----
SELECT 'CLIENTS' AS TABLE_, COUNT(*) AS LIGNES FROM CLIENTS
UNION ALL SELECT 'PRODUIT',  COUNT(*) FROM PRODUIT
UNION ALL SELECT 'COMMANDE', COUNT(*) FROM COMMANDE
UNION ALL SELECT 'CONTENIR', COUNT(*) FROM CONTENIR
UNION ALL SELECT 'EMPLOYE',  COUNT(*) FROM EMPLOYE;


-- =============================================================================
--  MODULES STOCK ET ATELIER : mise a jour SANS PERTE DE DONNEES
--
--  Cree seulement ce qui manque (aucune table supprimee, aucune ligne modifiee) :
--    ARTICLE_STOCK       articles achetes chez les fournisseurs (tissu, fil, bouton...)
--    ACHAT               commandes au fournisseur : En attente -> Acceptee / Refusee -> Recue
--    (le stock des produits par couleur est dans PRODUIT.STOCK_COULEURS : pas de table STOCK_COULEUR)
--    DEMANDE_PRODUCTION  demandes de production (page Produits) : En attente -> En cours -> Prete,
--                        vue, date a livrer, priorite, stock verifie / achat envoye au fournisseur
--    PRODUIT             + MESURES (2000), TISSU_PAR_TAILLE, ID_TISSU (fiche de mesures de chaque produit)
--  + quelques articles de demonstration si ARTICLE_STOCK est vide.
--
--  A executer dans SQL Developer (F5), connecte avec l'utilisateur projet2a.
--  Relancable sans risque. (L'application cree aussi ces tables toute seule au demarrage.)
-- =============================================================================

SET SERVEROUTPUT ON;
SET DEFINE OFF;

DECLARE
  nb NUMBER;
  PROCEDURE creer(p_table VARCHAR2, p_sql VARCHAR2) IS
  BEGIN
    SELECT COUNT(*) INTO nb FROM user_tables WHERE table_name = p_table;
    IF nb = 0 THEN
      EXECUTE IMMEDIATE p_sql;
      DBMS_OUTPUT.PUT_LINE('+ table ' || p_table || ' creee');
    ELSE
      DBMS_OUTPUT.PUT_LINE('  table ' || p_table || ' deja presente');
    END IF;
  END;
  PROCEDURE colonne(p_table VARCHAR2, p_colonne VARCHAR2, p_definition VARCHAR2) IS
  BEGIN
    SELECT COUNT(*) INTO nb FROM user_tab_columns WHERE table_name = p_table AND column_name = p_colonne;
    IF nb = 0 THEN
      EXECUTE IMMEDIATE 'ALTER TABLE ' || p_table || ' ADD (' || p_colonne || ' ' || p_definition || ')';
      DBMS_OUTPUT.PUT_LINE('+ ' || p_table || '.' || p_colonne || ' ajoutee');
    ELSE
      DBMS_OUTPUT.PUT_LINE('  ' || p_table || '.' || p_colonne || ' deja presente');
    END IF;
  END;
BEGIN
  creer('ARTICLE_STOCK',
    'CREATE TABLE ARTICLE_STOCK (' ||
    ' ID_ARTICLE     NUMBER(10)    CONSTRAINT PK_ARTICLE_STOCK PRIMARY KEY,' ||
    ' NOM            VARCHAR2(100) NOT NULL,' ||
    ' TYPE_ARTICLE   VARCHAR2(30)  NOT NULL,' ||
    ' COULEUR        VARCHAR2(40),' ||
    ' UNITE          VARCHAR2(15)  NOT NULL,' ||
    ' QUANTITE       NUMBER(12,2)  DEFAULT 0 NOT NULL,' ||
    ' SEUIL          NUMBER(12,2)  DEFAULT 0 NOT NULL,' ||
    ' PRIX_UNITAIRE  NUMBER(10,3)  DEFAULT 0 NOT NULL,' ||
    ' ID_FOURNISSEUR NUMBER(10),' ||
    ' CONSTRAINT FK_ARTICLE_FOURNISSEUR FOREIGN KEY (ID_FOURNISSEUR)' ||
    '   REFERENCES FOURNISSEUR (ID_FOURNISSEUR) ON DELETE SET NULL,' ||
    ' CONSTRAINT CK_ARTICLE_QUANTITE CHECK (QUANTITE >= 0),' ||
    ' CONSTRAINT CK_ARTICLE_SEUIL CHECK (SEUIL >= 0),' ||
    ' CONSTRAINT CK_ARTICLE_PRIX CHECK (PRIX_UNITAIRE >= 0))');

  creer('ACHAT',
    'CREATE TABLE ACHAT (' ||
    ' ID_ACHAT       NUMBER(10)    CONSTRAINT PK_ACHAT PRIMARY KEY,' ||
    ' ID_ARTICLE     NUMBER(10)    NOT NULL,' ||
    ' ID_FOURNISSEUR NUMBER(10),' ||
    ' QUANTITE       NUMBER(12,2)  NOT NULL,' ||
    ' PRIX_UNITAIRE  NUMBER(10,3)  DEFAULT 0 NOT NULL,' ||
    ' DATE_ACHAT     DATE          DEFAULT SYSDATE NOT NULL,' ||
    ' DATE_RECEPTION DATE,' ||
    ' STATUT         VARCHAR2(20)  NOT NULL,' ||
    ' ORIGINE        VARCHAR2(100),' ||
    ' CONSTRAINT FK_ACHAT_ARTICLE FOREIGN KEY (ID_ARTICLE)' ||
    '   REFERENCES ARTICLE_STOCK (ID_ARTICLE) ON DELETE CASCADE,' ||
    ' CONSTRAINT FK_ACHAT_FOURNISSEUR FOREIGN KEY (ID_FOURNISSEUR)' ||
    '   REFERENCES FOURNISSEUR (ID_FOURNISSEUR) ON DELETE SET NULL,' ||
    ' CONSTRAINT CK_ACHAT_QUANTITE CHECK (QUANTITE > 0),' ||
    ' CONSTRAINT CK_ACHAT_STATUT CHECK (STATUT IN (''En attente'', UNISTR(''Accept\00E9e''),' ||
    '   UNISTR(''Refus\00E9e''), UNISTR(''Re\00E7ue''))))');

  -- fiche atelier de chaque produit (attributs de PRODUIT)
  colonne('PRODUIT', 'MESURES', 'VARCHAR2(1000)');
  colonne('PRODUIT', 'TISSU_PAR_TAILLE', 'VARCHAR2(200)');
  colonne('PRODUIT', 'ID_TISSU', 'NUMBER(10) CONSTRAINT FK_PRODUIT_TISSU REFERENCES ARTICLE_STOCK (ID_ARTICLE) ON DELETE SET NULL');

  creer('DEMANDE_PRODUCTION',
    'CREATE TABLE DEMANDE_PRODUCTION (' ||
    ' ID_DEMANDE    NUMBER(10)    CONSTRAINT PK_DEMANDE_PRODUCTION PRIMARY KEY,' ||
    ' ID_PRODUIT    NUMBER(10)    NOT NULL,' ||
    ' COULEUR       VARCHAR2(40)  NOT NULL,' ||
    ' PIECES        VARCHAR2(100) NOT NULL,' ||
    ' STATUT        VARCHAR2(20)  NOT NULL,' ||
    ' DATE_DEMANDE  DATE          DEFAULT SYSDATE NOT NULL,' ||
    ' DATE_PRETE    DATE,' ||
    ' ID_EMPLOYE    NUMBER(10),' ||
    ' ID_TISSU      NUMBER(10),' ||
    ' TISSU_UTILISE NUMBER(12,2)  DEFAULT 0 NOT NULL,' ||
    ' CONSTRAINT FK_DEMANDE_PRODUIT FOREIGN KEY (ID_PRODUIT)' ||
    '   REFERENCES PRODUIT (ID_PRODUIT) ON DELETE CASCADE,' ||
    ' CONSTRAINT FK_DEMANDE_EMPLOYE FOREIGN KEY (ID_EMPLOYE)' ||
    '   REFERENCES EMPLOYE (ID_EMPLOYE) ON DELETE SET NULL,' ||
    ' CONSTRAINT FK_DEMANDE_TISSU FOREIGN KEY (ID_TISSU)' ||
    '   REFERENCES ARTICLE_STOCK (ID_ARTICLE) ON DELETE SET NULL,' ||
    ' CONSTRAINT CK_DEMANDE_STATUT CHECK (STATUT IN (UNISTR(''Accept\00E9e''), ''En cours'',' ||
    '   UNISTR(''Pr\00EAte''))))');
END;
/

-- ---- cycle de production (version Atelier 2) : demandes venant de la page Produits ----
--   NUMERO, PAQUETS, COMPOSITION, DATE_SOUHAITEE (a livrer le), PRIORITE (Urgente...), NOTE,
--   VUE (case cochee par l'atelier), ETAT_STOCK (Verifie / Non verifie), RESERVE (matieres reservees),
--   ACHATS (demandes d'achat envoyees au fournisseur), ID_CLIENT (pour quel client),
--   ID_COMMANDE (commande creee quand la demande est prete) ; statuts : En attente -> En cours -> Prete
DECLARE
  nb NUMBER;
  PROCEDURE colonne(p_table VARCHAR2, p_colonne VARCHAR2, p_definition VARCHAR2) IS
  BEGIN
    SELECT COUNT(*) INTO nb FROM user_tab_columns WHERE table_name = p_table AND column_name = p_colonne;
    IF nb = 0 THEN
      EXECUTE IMMEDIATE 'ALTER TABLE ' || p_table || ' ADD (' || p_colonne || ' ' || p_definition || ')';
      DBMS_OUTPUT.PUT_LINE('+ ' || p_table || '.' || p_colonne || ' ajoutee');
    END IF;
  END;
BEGIN
  colonne('DEMANDE_PRODUCTION', 'NUMERO',         'VARCHAR2(30)');
  colonne('DEMANDE_PRODUCTION', 'PAQUETS',        'NUMBER(6) DEFAULT 0');
  colonne('DEMANDE_PRODUCTION', 'COMPOSITION',    'VARCHAR2(100)');
  colonne('DEMANDE_PRODUCTION', 'DATE_SOUHAITEE', 'DATE');
  colonne('DEMANDE_PRODUCTION', 'PRIORITE',       'VARCHAR2(15) DEFAULT ''Normale''');
  colonne('DEMANDE_PRODUCTION', 'NOTE',           'VARCHAR2(400)');
  colonne('DEMANDE_PRODUCTION', 'VUE',            'NUMBER(1) DEFAULT 0');
  colonne('DEMANDE_PRODUCTION', 'ETAT_STOCK',     'VARCHAR2(20)');
  colonne('DEMANDE_PRODUCTION', 'RESERVE',        'VARCHAR2(400)');
  colonne('DEMANDE_PRODUCTION', 'ACHATS',         'VARCHAR2(200)');
  colonne('DEMANDE_PRODUCTION', 'ID_CLIENT',      'VARCHAR2(10) CONSTRAINT FK_DEMANDE_CLIENT REFERENCES CLIENTS (ID) ON DELETE SET NULL');
  colonne('DEMANDE_PRODUCTION', 'ID_COMMANDE',    'VARCHAR2(10)');
  -- doublon : le stock par couleur est deja dans PRODUIT.STOCK_COULEURS (module Produits)
  SELECT COUNT(*) INTO nb FROM user_tables WHERE table_name = 'STOCK_COULEUR';
  IF nb > 0 THEN
    EXECUTE IMMEDIATE 'DROP TABLE STOCK_COULEUR CASCADE CONSTRAINTS PURGE';
    DBMS_OUTPUT.PUT_LINE('- table STOCK_COULEUR supprimee (doublon de PRODUIT.STOCK_COULEURS)');
  END IF;
  -- MESURES : plusieurs dimensions par taille -> 2000 caracteres
  SELECT data_length INTO nb FROM user_tab_columns WHERE table_name = 'PRODUIT' AND column_name = 'MESURES';
  IF nb < 2000 THEN
    EXECUTE IMMEDIATE 'ALTER TABLE PRODUIT MODIFY (MESURES VARCHAR2(2000))';
    DBMS_OUTPUT.PUT_LINE('+ PRODUIT.MESURES agrandie (2000)');
  END IF;
  -- nouveau statut « En attente »
  SELECT COUNT(*) INTO nb FROM user_constraints WHERE constraint_name = 'CK_DEMANDE_STATUT2';
  IF nb = 0 THEN
    BEGIN
      EXECUTE IMMEDIATE 'ALTER TABLE DEMANDE_PRODUCTION DROP CONSTRAINT CK_DEMANDE_STATUT';
    EXCEPTION WHEN OTHERS THEN NULL;
    END;
    EXECUTE IMMEDIATE 'ALTER TABLE DEMANDE_PRODUCTION ADD CONSTRAINT CK_DEMANDE_STATUT2 CHECK (STATUT IN '
      || '(''En attente'', UNISTR(''Accept\00E9e''), ''En cours'', UNISTR(''Pr\00EAte'')))';
    DBMS_OUTPUT.PUT_LINE('+ statut En attente autorise');
  END IF;
  -- anciennes demandes « Acceptee » : tissu deja reserve -> En attente, stock verifie
  --   (EXECUTE IMMEDIATE : ces colonnes viennent d'etre ajoutees dans ce meme bloc)
  EXECUTE IMMEDIATE 'UPDATE DEMANDE_PRODUCTION SET STATUT = ''En attente'', ETAT_STOCK = UNISTR(''V\00E9rifi\00E9''), VUE = 1, '
    || 'RESERVE = CASE WHEN ID_TISSU IS NOT NULL AND TISSU_UTILISE > 0 '
    || 'THEN ID_TISSU || '':'' || TO_CHAR(TISSU_UTILISE, ''FM99999990.00'') END '
    || 'WHERE STATUT = UNISTR(''Accept\00E9e'')';
  EXECUTE IMMEDIATE 'UPDATE DEMANDE_PRODUCTION SET ETAT_STOCK = UNISTR(''V\00E9rifi\00E9''), VUE = NVL(VUE, 1) WHERE ETAT_STOCK IS NULL';
END;
/

-- ---- articles de demonstration (seulement si le stock est vide) ----
DECLARE
  nb NUMBER;
  f1 NUMBER;
  f2 NUMBER;
BEGIN
  SELECT COUNT(*) INTO nb FROM ARTICLE_STOCK;
  IF nb = 0 THEN
    SELECT MIN(ID_FOURNISSEUR) INTO f1 FROM FOURNISSEUR;
    SELECT MAX(ID_FOURNISSEUR) INTO f2 FROM FOURNISSEUR;
    INSERT INTO ARTICLE_STOCK VALUES (1, UNISTR('Lin lav\00E9'),       'Tissu',     'Blanc #F4F4F4',  'm',      120, 30, 18.500, f1);
    INSERT INTO ARTICLE_STOCK VALUES (2, 'Soie sauvage',                'Tissu',     'Rose #F4A6C1',   'm',       12, 20, 42.000, f2);
    INSERT INTO ARTICLE_STOCK VALUES (3, 'Laine merinos',               'Tissu',     'Gris #8A9599',   'm',       60, 25, 27.000, f1);
    INSERT INTO ARTICLE_STOCK VALUES (4, 'Fil polyester',               'Fil',       'Noir #222222',   'bobine',  40, 15,  3.200, f1);
    INSERT INTO ARTICLE_STOCK VALUES (5, 'Bouton nacre 12 mm',          'Bouton',    'Blanc #F4F4F4',  UNISTR('pi\00E8ce'),  500, 200, 0.350, f2);
    INSERT INTO ARTICLE_STOCK VALUES (6, UNISTR('Fermeture \00E9clair 20 cm'), 'Fermeture', 'Noir #222222', UNISTR('pi\00E8ce'), 80, 50, 1.200, f2);
    DBMS_OUTPUT.PUT_LINE('+ 6 articles de demonstration ajoutes');
  END IF;
END;
/

COMMIT;

SELECT 'ARTICLE_STOCK' AS TABLE_, COUNT(*) AS LIGNES FROM ARTICLE_STOCK
UNION ALL SELECT 'ACHAT', COUNT(*) FROM ACHAT
UNION ALL SELECT 'DEMANDE_PRODUCTION', COUNT(*) FROM DEMANDE_PRODUCTION;


-- =============================================================================
--  MODULE PRODUITS : DEVIS (remplace la facture pro forma) - mise a jour SANS PERTE DE DONNEES
--
--  Cree seulement ce qui manque (aucune table supprimee, aucune ligne modifiee) :
--    DEVIS                 devis envoyes aux clients : Brouillon -> Envoye -> Confirme / Refuse
--                          LIGNES = "idProduit|#CODE|couleur|paquets|prix piece|XS:2,S:2;..."
--                          REMISE + REMISE_TYPE ('%' ou 'DT'), TOTAL, CANAL de la reponse
--                          (Lien, E-mail, Telephone), ID_COMMANDE = commande creee a la confirmation
--    COMMANDE.A_FABRIQUER  ce qui manquait dans le stock a la confirmation du devis :
--                          "idProduit|#CODE|couleur|paquets|XS:2,S:2|etat|idDemande;..."
--                          etat : A = a fabriquer (bouton Fabriquer), F = ordre a l'atelier, P = fabrique
--  (les ordres de fabrication sont dans DEMANDE_PRODUCTION : NUMERO = 'OF-CMD-006', ID_COMMANDE rempli)
--
--  A executer dans SQL Developer (F5). Relancable sans risque.
--  L'application cree aussi la table et la colonne toute seule au demarrage (Devis::preparerBase).
-- =============================================================================

SET SERVEROUTPUT ON;
SET DEFINE OFF;

DECLARE
  nb NUMBER;
BEGIN
  SELECT COUNT(*) INTO nb FROM user_tables WHERE table_name = 'DEVIS';
  IF nb = 0 THEN
    EXECUTE IMMEDIATE
      'CREATE TABLE DEVIS (' ||
      ' NUMERO         VARCHAR2(20)  CONSTRAINT PK_DEVIS PRIMARY KEY,' ||
      ' ID_CLIENT      VARCHAR2(10)  CONSTRAINT FK_DEVIS_CLIENT REFERENCES CLIENTS (ID) ON DELETE SET NULL,' ||
      ' CLIENT         VARCHAR2(150) NOT NULL,' ||
      ' EMAIL          VARCHAR2(100),' ||
      ' TEL            VARCHAR2(20),' ||
      ' ADRESSE        VARCHAR2(250),' ||
      ' DATE_DEVIS     DATE          DEFAULT SYSDATE NOT NULL,' ||
      ' VALIDITE       DATE,' ||
      ' DATE_LIVRAISON DATE,' ||
      ' LIGNES         VARCHAR2(4000) NOT NULL,' ||
      ' REMISE         NUMBER(12,3)  DEFAULT 0 NOT NULL,' ||
      ' REMISE_TYPE    VARCHAR2(2)   DEFAULT ''%'' NOT NULL,' ||
      ' TOTAL          NUMBER(12,3)  DEFAULT 0 NOT NULL,' ||
      ' NOTE           VARCHAR2(400),' ||
      ' STATUT         VARCHAR2(20)  DEFAULT ''Brouillon'' NOT NULL,' ||
      ' CANAL          VARCHAR2(20),' ||
      ' DATE_REPONSE   DATE,' ||
      ' ID_COMMANDE    VARCHAR2(30),' ||
      ' CONSTRAINT CK_DEVIS_REMISE CHECK (REMISE >= 0),' ||
      ' CONSTRAINT CK_DEVIS_TYPE CHECK (REMISE_TYPE IN (''%'', ''DT'')),' ||
      ' CONSTRAINT CK_DEVIS_STATUT CHECK (STATUT IN (''Brouillon'', UNISTR(''Envoy\00E9''),' ||
      '   UNISTR(''Confirm\00E9''), UNISTR(''Refus\00E9''))))';
    DBMS_OUTPUT.PUT_LINE('+ table DEVIS creee');
  ELSE
    DBMS_OUTPUT.PUT_LINE('  table DEVIS deja presente');
  END IF;

  SELECT COUNT(*) INTO nb FROM user_tab_columns WHERE table_name = 'COMMANDE' AND column_name = 'A_FABRIQUER';
  IF nb = 0 THEN
    EXECUTE IMMEDIATE 'ALTER TABLE COMMANDE ADD (A_FABRIQUER VARCHAR2(1000))';
    DBMS_OUTPUT.PUT_LINE('+ COMMANDE.A_FABRIQUER ajoutee');
  ELSE
    DBMS_OUTPUT.PUT_LINE('  COMMANDE.A_FABRIQUER deja presente');
  END IF;
END;
/

COMMIT;

SELECT 'DEVIS' AS TABLE_, COUNT(*) AS LIGNES FROM DEVIS
UNION ALL SELECT 'COMMANDE (a fabriquer)', COUNT(*) FROM COMMANDE WHERE A_FABRIQUER IS NOT NULL;


-- =============================================================================
--  MODULE FOURNISSEURS : ACHATS (même parcours que les ventes) - mise a jour SANS PERTE DE DONNEES
--    DEMANDE_ACHAT          demandes d'achat : Brouillon -> Envoyee -> Acceptee / Refusee -> Recue (+ PAYEE)
--                           LIGNES (brouillon) = "idArticle|quantite|prix unitaire;..."
--    ACHAT.NUMERO_DEMANDE   chaque ligne envoyee au fournisseur est un ACHAT du module Stock
--  Les achats deja crees (Atelier, page Stock) recoivent leur demande d'achat a l'ouverture de l'onglet Achats.
--  A executer dans SQL Developer (F5). Relancable sans risque. L'application le fait aussi toute seule.
-- =============================================================================
SET SERVEROUTPUT ON;
SET DEFINE OFF;

DECLARE
  nb NUMBER;
BEGIN
  SELECT COUNT(*) INTO nb FROM user_tables WHERE table_name = 'DEMANDE_ACHAT';
  IF nb = 0 THEN
    EXECUTE IMMEDIATE
      'CREATE TABLE DEMANDE_ACHAT (' ||
      ' NUMERO         VARCHAR2(20)  CONSTRAINT PK_DEMANDE_ACHAT PRIMARY KEY,' ||
      ' ID_FOURNISSEUR NUMBER(10)    CONSTRAINT FK_DEMANDE_ACHAT_FOURN REFERENCES FOURNISSEUR (ID_FOURNISSEUR) ON DELETE SET NULL,' ||
      ' FOURNISSEUR    VARCHAR2(100) NOT NULL,' ||
      ' EMAIL          VARCHAR2(100),' ||
      ' DATE_DEMANDE   DATE          DEFAULT SYSDATE NOT NULL,' ||
      ' DATE_LIVRAISON DATE,' ||
      ' LIGNES         VARCHAR2(2000),' ||
      ' REMISE         NUMBER(12,3)  DEFAULT 0 NOT NULL,' ||
      ' REMISE_TYPE    VARCHAR2(2)   DEFAULT ''%'' NOT NULL,' ||
      ' TOTAL          NUMBER(12,3)  DEFAULT 0 NOT NULL,' ||
      ' NOTE           VARCHAR2(400),' ||
      ' STATUT         VARCHAR2(20)  DEFAULT ''Brouillon'' NOT NULL,' ||
      ' CANAL          VARCHAR2(20),' ||
      ' DATE_REPONSE   DATE,' ||
      ' DATE_RECEPTION DATE,' ||
      ' PAYEE          NUMBER(1)     DEFAULT 0 NOT NULL,' ||
      ' DATE_PAIEMENT  DATE,' ||
      ' ORIGINE        VARCHAR2(100),' ||
      ' CONSTRAINT CK_DEMANDE_ACHAT_REMISE CHECK (REMISE >= 0),' ||
      ' CONSTRAINT CK_DEMANDE_ACHAT_TYPE CHECK (REMISE_TYPE IN (''%'', ''DT'')),' ||
      ' CONSTRAINT CK_DEMANDE_ACHAT_STATUT CHECK (STATUT IN (''Brouillon'', UNISTR(''Envoy\00E9e''),' ||
      '   UNISTR(''Accept\00E9e''), UNISTR(''Refus\00E9e''), UNISTR(''Re\00E7ue''))))';
    DBMS_OUTPUT.PUT_LINE('+ table DEMANDE_ACHAT creee');
  END IF;
  SELECT COUNT(*) INTO nb FROM user_tab_columns WHERE table_name = 'ACHAT' AND column_name = 'NUMERO_DEMANDE';
  IF nb = 0 THEN
    EXECUTE IMMEDIATE 'ALTER TABLE ACHAT ADD (NUMERO_DEMANDE VARCHAR2(20))';
    DBMS_OUTPUT.PUT_LINE('+ ACHAT.NUMERO_DEMANDE ajoutee');
  END IF;
END;
/
COMMIT;
SELECT 'DEMANDE_ACHAT' AS TABLE_, COUNT(*) AS LIGNES FROM DEMANDE_ACHAT;


-- =============================================================================
--  (ajoute) sql/maj_employes_molka.sql
-- =============================================================================
-- =============================================================================
-- Module Employés (version Molka) : colonnes utilisées par la classe Employe
-- A exécuter UNE FOIS dans SQL Developer avec le compte projet2a.
-- Sans risque : n'ajoute une colonne que si elle manque. Aucune table supprimée,
-- aucune donnée effacée, aucune autre table touchée.
-- =============================================================================
DECLARE
  PROCEDURE ajouter(p_col VARCHAR2, p_type VARCHAR2) IS
    n NUMBER;
  BEGIN
    SELECT COUNT(*) INTO n FROM USER_TAB_COLUMNS
     WHERE TABLE_NAME = 'EMPLOYE' AND COLUMN_NAME = p_col;
    IF n = 0 THEN
      EXECUTE IMMEDIATE 'ALTER TABLE EMPLOYE ADD (' || p_col || ' ' || p_type || ')';
    END IF;
  END;
BEGIN
  ajouter('ADRESSE',         'VARCHAR2(150)');
  ajouter('CATEGORIE',       'VARCHAR2(50)');
  ajouter('PRIME',           'NUMBER(10,3) DEFAULT 0');
  ajouter('DATE_PRESENCE',   'DATE');
  ajouter('STATUT_PRESENCE', 'VARCHAR2(10)');
  ajouter('HEURE_ARRIVEE',   'VARCHAR2(5)');
  ajouter('HEURE_DEPART',    'VARCHAR2(5)');
END;
/
UPDATE EMPLOYE SET CATEGORIE = 'Plein temps' WHERE CATEGORIE IS NULL;
UPDATE EMPLOYE SET PRIME = 0 WHERE PRIME IS NULL;
COMMIT;

-- Vérification
SELECT COLUMN_NAME, DATA_TYPE FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'EMPLOYE' ORDER BY COLUMN_ID;


-- =============================================================================
--  (ajoute) sql/maj_genre_produit.sql
-- =============================================================================
-- =============================================================================
--  MISE A JOUR SANS PERTE : colonne GENRE de PRODUIT (module Produits, v20)
--
--  Sert au filtre « Genre » de la page Produits et a l'essayage IA (corps Femme / Homme).
--  Ajoute seulement la colonne GENRE, ne supprime RIEN, ne touche a aucune autre table.
--  Les articles deja enregistres recoivent un genre deduit de leur categorie
--  (Robe, Jupe, Kaftan... -> Femme ; Costume, Jebba... -> Homme ; sinon Mixte),
--  modifiable ensuite dans le formulaire « Modifier ».
--
--  A executer dans SQL Developer (F5), connecte avec l'utilisateur projet2a.
--  Relancable sans risque.
-- =============================================================================

SET SERVEROUTPUT ON;
SET DEFINE OFF;

DECLARE
  nb NUMBER;
BEGIN
  SELECT COUNT(*) INTO nb FROM user_tab_columns WHERE table_name = 'PRODUIT' AND column_name = 'GENRE';
  IF nb = 0 THEN
    EXECUTE IMMEDIATE 'ALTER TABLE PRODUIT ADD (GENRE VARCHAR2(10))';
    DBMS_OUTPUT.PUT_LINE('Colonne PRODUIT.GENRE ajoutee.');
  ELSE
    DBMS_OUTPUT.PUT_LINE('Colonne PRODUIT.GENRE deja presente.');
  END IF;

  SELECT COUNT(*) INTO nb FROM user_constraints WHERE table_name = 'PRODUIT' AND constraint_name = 'CK_PRODUIT_GENRE';
  IF nb = 0 THEN
    EXECUTE IMMEDIATE 'ALTER TABLE PRODUIT ADD CONSTRAINT CK_PRODUIT_GENRE '
                   || 'CHECK (GENRE IS NULL OR GENRE IN (''Femme'', ''Homme'', ''Mixte'', ''Enfant''))';
    DBMS_OUTPUT.PUT_LINE('Contrainte CK_PRODUIT_GENRE ajoutee.');
  END IF;
END;
/

-- Genre des articles existants (seulement ceux qui n'en ont pas encore)
UPDATE PRODUIT SET GENRE = CASE
    WHEN LOWER(CATEGORIE || ' ' || NOM) LIKE '%enfant%' OR LOWER(CATEGORIE || ' ' || NOM) LIKE '%b_b_%' THEN 'Enfant'
    WHEN REGEXP_LIKE(LOWER(CATEGORIE || ' ' || NOM), 'homme|costume|cravate|jebba|kachabia|chechia') THEN 'Homme'
    WHEN REGEXP_LIKE(LOWER(CATEGORIE || ' ' || NOM), 'femme|robe|jupe|kaftan|caftan|blouse|abaya|tunique|fouta|legging') THEN 'Femme'
    ELSE 'Mixte'
  END
WHERE GENRE IS NULL;

COMMIT;

SELECT ID_PRODUIT, NOM, CATEGORIE, GENRE FROM PRODUIT ORDER BY ID_PRODUIT;


-- =============================================================================
--  (ajoute) sql/maj_produit_couleurs.sql
-- =============================================================================
-- =============================================================================
--  MISE A JOUR : colonne PRODUIT.COULEURS_DISPO (autres couleurs de l'article)
--  Metier "IA de recoloration" du module Produits : une seule photo est enregistree,
--  l'IA la montre dans chaque autre couleur ; ces couleurs sont gardees ici,
--  ex : 'Gris #7C8087;Jaune #F2C94C'.
--  Pour une base deja creee : AUCUNE donnee n'est perdue. Relancable sans risque.
--  A executer dans SQL Developer (F5), connecte avec l'utilisateur projet2a.
-- =============================================================================

SET SERVEROUTPUT ON;

DECLARE
  nb NUMBER;
BEGIN
  SELECT COUNT(*) INTO nb FROM user_tab_columns
  WHERE table_name = 'PRODUIT' AND column_name = 'COULEURS_DISPO';
  IF nb = 0 THEN
    EXECUTE IMMEDIATE 'ALTER TABLE PRODUIT ADD (COULEURS_DISPO VARCHAR2(250))';
    DBMS_OUTPUT.PUT_LINE('Colonne PRODUIT.COULEURS_DISPO ajoutee.');
  ELSE
    DBMS_OUTPUT.PUT_LINE('Colonne PRODUIT.COULEURS_DISPO deja presente.');
  END IF;
END;
/

-- Verification
SELECT column_name, data_type, data_length FROM user_tab_columns
WHERE table_name = 'PRODUIT' AND column_name IN ('TYPE_TISSU', 'SAISON', 'COULEURS_DISPO');


-- =============================================================================
--  (ajoute) sql/maj_livraisons_carte.sql
-- =============================================================================
-- =============================================================================
--  MISE A JOUR SANS PERTE (v43) : Livraisons, carte, paiement, facture, client
--    COMMANDE.GPS_LIVRAISON      "lat,lon" : adresse de livraison choisie sur la carte
--    COMMANDE.MODE_PAIEMENT      Especes / Cheque n° ... / Virement ... / Traite ...
--    COMMANDE.NUM_FACTURE        FA-AAAA-NNNN : numero chronologique (unique, jamais reutilise)
--    COMMANDE.DATE_FACTURE
--    CLIENTS.ADRESSE, LATITUDE, LONGITUDE : adresse du client choisie sur la carte (page Clients)
--    CLIENT_INFOS                matricule fiscal du client professionnel + accord SMS commerciaux
--  A executer avec la connexion projet2a (F5). Aucune donnee supprimee, relancable.
--  (l'application ajoute aussi tout cela toute seule au demarrage)
-- =============================================================================
DECLARE
  n NUMBER;
  PROCEDURE colonne(p_table VARCHAR2, p_colonne VARCHAR2, p_definition VARCHAR2) IS
  BEGIN
    SELECT COUNT(*) INTO n FROM user_tab_columns WHERE table_name = p_table AND column_name = p_colonne;
    IF n = 0 THEN
      EXECUTE IMMEDIATE 'ALTER TABLE ' || p_table || ' ADD (' || p_colonne || ' ' || p_definition || ')';
    END IF;
  END;
BEGIN
  colonne('COMMANDE', 'GPS_LIVRAISON', 'VARCHAR2(40)');
  colonne('COMMANDE', 'MODE_PAIEMENT', 'VARCHAR2(200)');
  colonne('COMMANDE', 'NUM_FACTURE',   'VARCHAR2(20)');
  colonne('COMMANDE', 'DATE_FACTURE',  'DATE');
  colonne('CLIENTS',  'ADRESSE',       'VARCHAR2(250)');
  colonne('CLIENTS',  'LATITUDE',      'NUMBER(10,6)');
  colonne('CLIENTS',  'LONGITUDE',     'NUMBER(10,6)');
  SELECT COUNT(*) INTO n FROM user_constraints WHERE constraint_name = 'UQ_COMMANDE_FACTURE';
  IF n = 0 THEN
    EXECUTE IMMEDIATE 'ALTER TABLE COMMANDE ADD CONSTRAINT UQ_COMMANDE_FACTURE UNIQUE (NUM_FACTURE)';
  END IF;
  SELECT COUNT(*) INTO n FROM user_tables WHERE table_name = 'CLIENT_INFOS';
  IF n = 0 THEN
    EXECUTE IMMEDIATE 'CREATE TABLE CLIENT_INFOS ('
      || ' ID_CLIENT VARCHAR2(10) CONSTRAINT PK_CLIENT_INFOS PRIMARY KEY'
      || '   CONSTRAINT FK_CLIENT_INFOS_CLIENT REFERENCES CLIENTS (ID) ON DELETE CASCADE,'
      || ' MATRICULE_FISCAL VARCHAR2(30),'
      || ' ACCORD_MARKETING NUMBER(1) DEFAULT 0 NOT NULL)';
  END IF;
END;
/
COMMENT ON COLUMN COMMANDE.GPS_LIVRAISON IS 'lat,lon : adresse de livraison choisie sur la carte (onglet Livraisons)';


-- =============================================================================
--  (ajoute) sql/maj_avoirs.sql
-- =============================================================================
-- =============================================================================
--  MISE A JOUR SANS PERTE : factures d'avoir (AV-AAAA-NNNN)
--  Une facture emise ne se modifie pas : un avoir l'annule en tout ou en partie.
--  A executer avec la connexion projet2a (F5). Relancable. (l'application la cree aussi au besoin)
-- =============================================================================
DECLARE
  n NUMBER;
BEGIN
  SELECT COUNT(*) INTO n FROM user_tables WHERE table_name = 'AVOIR';
  IF n = 0 THEN
    EXECUTE IMMEDIATE 'CREATE TABLE AVOIR ('
      || ' NUM_AVOIR VARCHAR2(20) CONSTRAINT PK_AVOIR PRIMARY KEY,'
      || ' ID_COMMANDE VARCHAR2(30) NOT NULL CONSTRAINT FK_AVOIR_COMMANDE REFERENCES COMMANDE (ID),'
      || ' NUM_FACTURE VARCHAR2(20) NOT NULL,'
      || ' DATE_AVOIR DATE DEFAULT TRUNC(SYSDATE) NOT NULL,'
      || ' MONTANT_HT NUMBER(12,3) NOT NULL CONSTRAINT CK_AVOIR_MONTANT CHECK (MONTANT_HT > 0),'
      || ' MONTANT_TVA NUMBER(12,3) NOT NULL,'
      || ' MONTANT_TTC NUMBER(12,3) NOT NULL,'
      || ' MOTIF VARCHAR2(400) NOT NULL)';
  END IF;
  SELECT COUNT(*) INTO n FROM user_tab_columns WHERE table_name = 'AVOIR' AND column_name = 'REMBOURSEMENT';
  IF n = 0 THEN EXECUTE IMMEDIATE 'ALTER TABLE AVOIR ADD (REMBOURSEMENT VARCHAR2(200))'; END IF;
  SELECT COUNT(*) INTO n FROM user_tab_columns WHERE table_name = 'AVOIR' AND column_name = 'REMIS_EN_STOCK';
  IF n = 0 THEN EXECUTE IMMEDIATE 'ALTER TABLE AVOIR ADD (REMIS_EN_STOCK NUMBER(1) DEFAULT 0 NOT NULL)'; END IF;
  -- paquets rendus par le client (retour de marchandise), par produit
  SELECT COUNT(*) INTO n FROM user_tables WHERE table_name = 'AVOIR_LIGNE';
  IF n = 0 THEN
    EXECUTE IMMEDIATE 'CREATE TABLE AVOIR_LIGNE ('
      || ' NUM_AVOIR VARCHAR2(20) NOT NULL CONSTRAINT FK_AVOIR_LIGNE_AVOIR REFERENCES AVOIR (NUM_AVOIR) ON DELETE CASCADE,'
      || ' ID_PRODUIT NUMBER NOT NULL,'
      || ' PAQUETS NUMBER(6) NOT NULL CONSTRAINT CK_AVOIR_LIGNE_PAQUETS CHECK (PAQUETS > 0),'
      || ' CONSTRAINT PK_AVOIR_LIGNE PRIMARY KEY (NUM_AVOIR, ID_PRODUIT))';
  END IF;
END;
/
