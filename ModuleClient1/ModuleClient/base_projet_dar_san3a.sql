-- =============================================================================
--  DAR EL SAN3AA : BASE DE DONNEES DU PROJET COMPLET (Oracle)
--  Une table par module de l'application :
--    EMPLOYE | CLIENT | FOURNISSEUR | PRODUIT | EQUIPEMENT | COMMANDE
--
--  A executer dans SQL Developer, connecte avec RANYME, avec F5 (Run Script).
--  Avant : Tools > Preferences > Environment > Encoding = UTF-8 (pour les accents).
-- =============================================================================

SET DEFINE OFF;

-- -----------------------------------------------------------------------------
--  (Optionnel) Pour tout recreer depuis zero, decommentez ces lignes.
--  ATTENTION : cela supprime aussi les donnees deja saisies.
-- -----------------------------------------------------------------------------
-- DROP TABLE COMMANDE    CASCADE CONSTRAINTS;
-- DROP TABLE EQUIPEMENT  CASCADE CONSTRAINTS;
-- DROP TABLE PRODUIT     CASCADE CONSTRAINTS;
-- DROP TABLE FOURNISSEUR CASCADE CONSTRAINTS;
-- DROP TABLE CLIENT      CASCADE CONSTRAINTS;
-- DROP TABLE EMPLOYE     CASCADE CONSTRAINTS;


-- =============================================================================
--  1) EMPLOYE  (module Employés + authentification)
-- =============================================================================
CREATE TABLE EMPLOYE (
    ID_EMPLOYE     NUMBER(10)     CONSTRAINT PK_EMPLOYE PRIMARY KEY,
    CIN            VARCHAR2(8)    NOT NULL CONSTRAINT UQ_EMPLOYE_CIN UNIQUE,
    NOM            VARCHAR2(50)   NOT NULL,
    PRENOM         VARCHAR2(50)   NOT NULL,
    POSTE          VARCHAR2(50)   NOT NULL,      -- Administrateur / Couturier / Vendeur / Livreur / Magasinier
    TELEPHONE      VARCHAR2(8)    NOT NULL,
    EMAIL          VARCHAR2(100)  CONSTRAINT UQ_EMPLOYE_EMAIL UNIQUE,
    SALAIRE        NUMBER(10,3)   NOT NULL,
    DATE_EMBAUCHE  DATE           DEFAULT SYSDATE NOT NULL,
    LOGIN          VARCHAR2(30)   NOT NULL CONSTRAINT UQ_EMPLOYE_LOGIN UNIQUE,
    MOT_DE_PASSE   VARCHAR2(64)   NOT NULL,
    CONSTRAINT CK_EMPLOYE_CIN     CHECK (LENGTH(CIN) = 8),
    CONSTRAINT CK_EMPLOYE_TEL     CHECK (LENGTH(TELEPHONE) = 8),
    CONSTRAINT CK_EMPLOYE_SALAIRE CHECK (SALAIRE > 0),
    CONSTRAINT CK_EMPLOYE_EMAIL   CHECK (EMAIL IS NULL OR EMAIL LIKE '%_@_%._%')
);


-- =============================================================================
--  2) CLIENT  (module Clients)
-- =============================================================================
CREATE TABLE CLIENTS (
    ID          VARCHAR2(10)   CONSTRAINT pk_clients PRIMARY KEY,   -- ex: CLI001
    NOM         VARCHAR2(100)  NOT NULL,
    EMAIL       VARCHAR2(100)  CONSTRAINT uq_clients_email UNIQUE,
    TEL         VARCHAR2(20),
    VILLE       VARCHAR2(50),
    STATUT      VARCHAR2(10)   DEFAULT 'Actif' NOT NULL
                CONSTRAINT ck_clients_statut CHECK (STATUT IN ('Actif','Inactif')),
    DATE_NAISS  DATE,
    PLAFOND     NUMBER(10,2)   DEFAULT 0 NOT NULL CONSTRAINT ck_clients_plafond CHECK (PLAFOND >= 0),
    CREDIT      NUMBER(10,2)   DEFAULT 0 NOT NULL CONSTRAINT ck_clients_credit  CHECK (CREDIT  >= 0),
    DATE_AJOUT  DATE           DEFAULT SYSDATE NOT NULL
);


-- =============================================================================
--  3) FOURNISSEUR  (module Fournisseurs)
-- =============================================================================
CREATE TABLE FOURNISSEUR (
    ID_FOURNISSEUR  NUMBER(10)     CONSTRAINT PK_FOURNISSEUR PRIMARY KEY,
    NOM_SOCIETE     VARCHAR2(100)  NOT NULL,
    CONTACT         VARCHAR2(100),
    TELEPHONE       VARCHAR2(8)    NOT NULL,
    EMAIL           VARCHAR2(100),
    ADRESSE         VARCHAR2(250),
    TYPE_MATIERE    VARCHAR2(50)   NOT NULL,     -- Tissus / Fils & accessoires / Emballage ...
    CONSTRAINT CK_FOURNISSEUR_TEL   CHECK (LENGTH(TELEPHONE) = 8),
    CONSTRAINT CK_FOURNISSEUR_EMAIL CHECK (EMAIL IS NULL OR EMAIL LIKE '%_@_%._%')
);


-- =============================================================================
--  4) PRODUIT  (module Produits : le catalogue des articles fabriques)
-- =============================================================================
CREATE TABLE PRODUIT (
    ID_PRODUIT      NUMBER(10)     CONSTRAINT PK_PRODUIT PRIMARY KEY,
    NOM             VARCHAR2(100)  NOT NULL,
    CATEGORIE       VARCHAR2(50)   NOT NULL,     -- Robe / Kaftan / Jupe / Pull / Pantalon ...
    MATIERE         VARCHAR2(50),
    COULEUR         VARCHAR2(30),
    TAILLE          VARCHAR2(5),
    PRIX            NUMBER(10,3)   NOT NULL,
    QUANTITE        NUMBER(10)     DEFAULT 0 NOT NULL,
    IMAGE           VARCHAR2(250),
    ID_FOURNISSEUR  NUMBER(10),
    CONSTRAINT FK_PRODUIT_FOURNISSEUR FOREIGN KEY (ID_FOURNISSEUR)
        REFERENCES FOURNISSEUR (ID_FOURNISSEUR) ON DELETE SET NULL,
    CONSTRAINT CK_PRODUIT_PRIX     CHECK (PRIX > 0),
    CONSTRAINT CK_PRODUIT_QUANTITE CHECK (QUANTITE >= 0),
    CONSTRAINT CK_PRODUIT_TAILLE   CHECK (TAILLE IS NULL OR TAILLE IN ('XS', 'S', 'M', 'L', 'XL', 'XXL'))
);


-- =============================================================================
--  5) EQUIPEMENT  (module Équipements : machines de l'atelier)
-- =============================================================================
CREATE TABLE EQUIPEMENT (
    ID_EQUIPEMENT  NUMBER(10)     CONSTRAINT PK_EQUIPEMENT PRIMARY KEY,
    NOM            VARCHAR2(100)  NOT NULL,
    TYPE           VARCHAR2(50)   NOT NULL,      -- Machine a coudre / Surjeteuse / Brodeuse / Fer ...
    MARQUE         VARCHAR2(50),
    DATE_ACHAT     DATE,
    PRIX_ACHAT     NUMBER(10,3),
    ETAT           VARCHAR2(20)   DEFAULT 'Fonctionnel' NOT NULL,
    ID_EMPLOYE     NUMBER(10),                   -- employe responsable de la machine
    CONSTRAINT FK_EQUIPEMENT_EMPLOYE FOREIGN KEY (ID_EMPLOYE)
        REFERENCES EMPLOYE (ID_EMPLOYE) ON DELETE SET NULL,
    CONSTRAINT CK_EQUIPEMENT_PRIX CHECK (PRIX_ACHAT IS NULL OR PRIX_ACHAT >= 0),
    CONSTRAINT CK_EQUIPEMENT_ETAT CHECK (ETAT IN ('Fonctionnel', 'En panne', 'En maintenance', 'Hors service'))
);


-- =============================================================================
--  6) COMMANDE  (module Commandes : commandes + stock + livraison)
--     Table utilisee par l'application Qt : NE PAS changer les noms de colonnes.
--     TYPE = 'COMMANDE' : une commande (+ sa livraison dans les colonnes livraison)
--     TYPE = 'ARTICLE'  : un article du stock
-- =============================================================================
CREATE TABLE COMMANDE (
    ID                VARCHAR2(30)   CONSTRAINT PK_COMMANDE PRIMARY KEY,   -- CMD-001 / ART-001
    TYPE              VARCHAR2(10)   NOT NULL,

    -- ---- commande ----
    CLIENT            VARCHAR2(150),
    DATE_COMMANDE     DATE,
    STATUT            VARCHAR2(30),      -- Préparation / En cours / Livrée / Annulée
    PAIEMENT          VARCHAR2(30),      -- En attente / Payé / Remboursé
    MONTANT           NUMBER(12,3),
    PRODUITS          VARCHAR2(4000),    -- ref|nom|quantite|prix;ref|nom|quantite|prix;...

    -- ---- livraison de la commande (vide tant qu'elle n'est pas affectee) ----
    NUM_LIVRAISON     VARCHAR2(30)   CONSTRAINT UQ_COMMANDE_LIVRAISON UNIQUE,
    ADRESSE           VARCHAR2(250),
    LIVREUR           VARCHAR2(150),
    DATE_LIVRAISON    DATE,
    STATUT_LIVRAISON  VARCHAR2(30),      -- Planifiée / En cours / Livrée / Retardée

    -- ---- article du stock ----
    NOM               VARCHAR2(200),
    CATEGORIE         VARCHAR2(120),
    QUANTITE          NUMBER(10),
    SEUIL             NUMBER(10),
    PRIX              NUMBER(12,3),

    CONSTRAINT CK_COMMANDE_TYPE CHECK (TYPE IN ('COMMANDE', 'ARTICLE')),
    CONSTRAINT CK_COMMANDE_ID CHECK (
        (TYPE = 'COMMANDE' AND ID LIKE 'CMD-%') OR (TYPE = 'ARTICLE' AND ID LIKE 'ART-%')),
    CONSTRAINT CK_COMMANDE_CHAMPS CHECK (
        TYPE <> 'COMMANDE' OR (CLIENT IS NOT NULL AND DATE_COMMANDE IS NOT NULL
                               AND STATUT IS NOT NULL AND PAIEMENT IS NOT NULL AND MONTANT >= 0)),
    CONSTRAINT CK_ARTICLE_CHAMPS CHECK (
        TYPE <> 'ARTICLE' OR (NOM IS NOT NULL AND QUANTITE >= 0 AND SEUIL >= 0 AND PRIX >= 0)),
    CONSTRAINT CK_LIVRAISON_CHAMPS CHECK (
        NUM_LIVRAISON IS NULL OR (TYPE = 'COMMANDE' AND ADRESSE IS NOT NULL AND LIVREUR IS NOT NULL
                                  AND DATE_LIVRAISON IS NOT NULL AND STATUT_LIVRAISON IS NOT NULL))
);


-- =============================================================================
--  DONNEES DE DEPART
-- =============================================================================

-- ---------- EMPLOYE ----------
INSERT INTO EMPLOYE VALUES (1, '09876543', 'Ben Salah', 'Ranym',  'Administrateur', '22123456', 'ranym@darsan3a.tn', 1800.000, TO_DATE('2024-09-01','YYYY-MM-DD'), 'admin',  'admin123');
INSERT INTO EMPLOYE VALUES (2, '08765432', 'Gharbi',    'Salma',  'Couturier',      '23234567', 'salma@darsan3a.tn', 1100.000, TO_DATE('2025-01-15','YYYY-MM-DD'), 'salma',  'salma123');
INSERT INTO EMPLOYE VALUES (3, '07654321', 'Trabelsi',  'Walid',  'Livreur',        '24345678', 'walid@darsan3a.tn',  950.000, TO_DATE('2025-03-10','YYYY-MM-DD'), 'walid',  'walid123');
INSERT INTO EMPLOYE VALUES (4, '06543210', 'Khelifi',   'Nour',   'Vendeur',        '25456789', 'nour@darsan3a.tn',   980.000, TO_DATE('2025-06-01','YYYY-MM-DD'), 'nour',   'nour123');
INSERT INTO EMPLOYE VALUES (5, '05432109', 'Ben Salah', 'Sami',   'Livreur',        '26567890', NULL,                 950.000, TO_DATE('2025-07-20','YYYY-MM-DD'), 'sami',   'sami123');

-- ---------- CLIENT ----------
INSERT INTO CLIENT VALUES (1, 'Ben Salah', 'Amira',  '50111222', 'amira@gmail.com',  'Rue de Marseille',  'Ariana',  TO_DATE('2025-02-10','YYYY-MM-DD'), 30);
INSERT INTO CLIENT VALUES (2, 'Trabelsi',  'Youssef','50222333', 'youssef@gmail.com','Avenue Bourguiba',  'Tunis',   TO_DATE('2025-05-03','YYYY-MM-DD'), 24);
INSERT INTO CLIENT VALUES (3, 'Gharbi',    'Salma',  '50333444', NULL,               'Rue Ibn Khaldoun',  'Sousse',  TO_DATE('2025-08-21','YYYY-MM-DD'), 19);
INSERT INTO CLIENT VALUES (4, 'Mansour',   'Leila',  '50444555', 'leila@yahoo.fr',   'Cite El Khadra',    'Tunis',   TO_DATE('2026-01-12','YYYY-MM-DD'), 0);

-- ---------- FOURNISSEUR ----------
INSERT INTO FOURNISSEUR VALUES (1, 'Textiles du Sahel',  'Mohamed Jaziri', '73111222', 'contact@textsahel.tn', 'Zone industrielle', 'Tissus');
INSERT INTO FOURNISSEUR VALUES (2, 'Soie Carthage',      'Ines Ferchichi', '71222333', 'ventes@soiecarthage.tn', 'La Marsa',        'Tissus');
INSERT INTO FOURNISSEUR VALUES (3, 'Merceries Medina',   'Hedi Bouzid',    '71333444', NULL,                     'Medina de Tunis', 'Fils & accessoires');
INSERT INTO FOURNISSEUR VALUES (4, 'Emballages Plus',    'Karim Lahmar',   '74444555', 'info@emballplus.tn',     'Sfax',            'Emballage');

-- ---------- PRODUIT ----------
INSERT INTO PRODUIT VALUES (1, 'Robe brodée',     'Robe',     'Lin',    'Blanc',     'M', 189.000, 13, 'tile_robe.png',     1);
INSERT INTO PRODUIT VALUES (2, 'Kaftan',          'Kaftan',   'Lin',    'Turquoise', 'M', 245.000,  5, 'tile_kaftan.png',   2);
INSERT INTO PRODUIT VALUES (3, 'Jupe plissée',    'Jupe',     'Soie',   'Orange',    'S',  95.000,  1, 'tile_jupe.png',     2);
INSERT INTO PRODUIT VALUES (4, 'Pull en laine',   'Pull',     'Laine',  'Gris',      'L', 120.000, 21, 'tile_pull.png',     1);
INSERT INTO PRODUIT VALUES (5, 'Pantalon en lin', 'Pantalon', 'Coton',  'Vert',      'M', 110.000,  0, 'tile_pantalon.png', 1);

-- ---------- EQUIPEMENT ----------
INSERT INTO EQUIPEMENT VALUES (1, 'Machine à coudre 1', 'Machine a coudre', 'Singer',  TO_DATE('2024-09-15','YYYY-MM-DD'), 1250.000, 'Fonctionnel',    2);
INSERT INTO EQUIPEMENT VALUES (2, 'Surjeteuse',         'Surjeteuse',       'Brother', TO_DATE('2024-10-02','YYYY-MM-DD'),  980.000, 'Fonctionnel',    2);
INSERT INTO EQUIPEMENT VALUES (3, 'Brodeuse numérique', 'Brodeuse',         'Janome',  TO_DATE('2025-02-20','YYYY-MM-DD'), 3400.000, 'En maintenance', 2);
INSERT INTO EQUIPEMENT VALUES (4, 'Fer à repasser pro', 'Fer',              'Philips', TO_DATE('2025-04-11','YYYY-MM-DD'),  320.000, 'Fonctionnel',    4);

-- ---------- COMMANDE : articles du stock ----------
INSERT INTO COMMANDE (ID, TYPE, NOM, CATEGORIE, QUANTITE, SEUIL, PRIX) VALUES ('ART-001', 'ARTICLE', 'Tissu coton blanc (m)',  'Tissus',             120, 30,  12.5);
INSERT INTO COMMANDE (ID, TYPE, NOM, CATEGORIE, QUANTITE, SEUIL, PRIX) VALUES ('ART-002', 'ARTICLE', 'Soie naturelle (m)',     'Tissus',              45, 20,  38.0);
INSERT INTO COMMANDE (ID, TYPE, NOM, CATEGORIE, QUANTITE, SEUIL, PRIX) VALUES ('ART-003', 'ARTICLE', 'Fil à coudre (bobines)', 'Fils & accessoires',  18, 25,   2.5);
INSERT INTO COMMANDE (ID, TYPE, NOM, CATEGORIE, QUANTITE, SEUIL, PRIX) VALUES ('ART-004', 'ARTICLE', 'Boutons nacre',          'Fils & accessoires',   0, 50,   0.8);
INSERT INTO COMMANDE (ID, TYPE, NOM, CATEGORIE, QUANTITE, SEUIL, PRIX) VALUES ('ART-005', 'ARTICLE', 'Robe brodée',            'Produits finis',      13,  5, 189.0);
INSERT INTO COMMANDE (ID, TYPE, NOM, CATEGORIE, QUANTITE, SEUIL, PRIX) VALUES ('ART-006', 'ARTICLE', 'Kaftan',                 'Produits finis',       5,  5, 245.0);
INSERT INTO COMMANDE (ID, TYPE, NOM, CATEGORIE, QUANTITE, SEUIL, PRIX) VALUES ('ART-007', 'ARTICLE', 'Jupe plissée',           'Produits finis',       1,  5,  95.0);
INSERT INTO COMMANDE (ID, TYPE, NOM, CATEGORIE, QUANTITE, SEUIL, PRIX) VALUES ('ART-008', 'ARTICLE', 'Pull en laine',          'Produits finis',      21,  8, 120.0);
INSERT INTO COMMANDE (ID, TYPE, NOM, CATEGORIE, QUANTITE, SEUIL, PRIX) VALUES ('ART-009', 'ARTICLE', 'Pantalon en lin',        'Produits finis',       0,  6, 110.0);
INSERT INTO COMMANDE (ID, TYPE, NOM, CATEGORIE, QUANTITE, SEUIL, PRIX) VALUES ('ART-010', 'ARTICLE', 'Sachets d''emballage',   'Emballage',          300, 100,  0.4);

-- ---------- COMMANDE : commandes (+ livraisons) ----------
INSERT INTO COMMANDE (ID, TYPE, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, MONTANT, PRODUITS,
                      NUM_LIVRAISON, ADRESSE, LIVREUR, DATE_LIVRAISON, STATUT_LIVRAISON)
VALUES ('CMD-001', 'COMMANDE', 'Amira Ben Salah', TO_DATE('2026-10-10','YYYY-MM-DD'), 'Livrée', 'Payé', 309.000,
        'ART-005|Robe · Lin|1|189.000;ART-008|Pull · Laine|1|120.000',
        'LIV-001', 'Ariana', 'Sami Ben Salah', TO_DATE('2026-10-12','YYYY-MM-DD'), 'Livrée');

INSERT INTO COMMANDE (ID, TYPE, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, MONTANT, PRODUITS,
                      NUM_LIVRAISON, ADRESSE, LIVREUR, DATE_LIVRAISON, STATUT_LIVRAISON)
VALUES ('CMD-002', 'COMMANDE', 'Youssef Trabelsi', TO_DATE('2026-10-13','YYYY-MM-DD'), 'En cours', 'Payé', 245.000,
        'ART-006|Kaftan · Lin|1|245.000',
        'LIV-002', 'Tunis Centre', 'Walid Trabelsi', TO_DATE('2026-10-18','YYYY-MM-DD'), 'En cours');

INSERT INTO COMMANDE (ID, TYPE, CLIENT, DATE_COMMANDE, STATUT, PAIEMENT, MONTANT, PRODUITS)
VALUES ('CMD-003', 'COMMANDE', 'Salma Gharbi', TO_DATE('2026-10-16','YYYY-MM-DD'), 'Préparation', 'En attente', 190.000,
        'ART-007|Jupe · Soie|2|95.000');

COMMIT;


-- =============================================================================
--  VERIFICATION
-- =============================================================================
SELECT table_name FROM user_tables
 WHERE table_name IN ('EMPLOYE', 'CLIENT', 'FOURNISSEUR', 'PRODUIT', 'EQUIPEMENT', 'COMMANDE')
 ORDER BY table_name;

SELECT 'EMPLOYE' AS TABLE_, COUNT(*) AS LIGNES FROM EMPLOYE
UNION ALL SELECT 'CLIENT', COUNT(*) FROM CLIENT
UNION ALL SELECT 'FOURNISSEUR', COUNT(*) FROM FOURNISSEUR
UNION ALL SELECT 'PRODUIT', COUNT(*) FROM PRODUIT
UNION ALL SELECT 'EQUIPEMENT', COUNT(*) FROM EQUIPEMENT
UNION ALL SELECT 'COMMANDE', COUNT(*) FROM COMMANDE;
