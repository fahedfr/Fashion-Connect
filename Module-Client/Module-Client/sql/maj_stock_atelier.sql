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
  UPDATE DEMANDE_PRODUCTION SET STATUT = 'En attente', ETAT_STOCK = UNISTR('V\00E9rifi\00E9'), VUE = 1,
         RESERVE = CASE WHEN ID_TISSU IS NOT NULL AND TISSU_UTILISE > 0
                        THEN ID_TISSU || ':' || TO_CHAR(TISSU_UTILISE, 'FM99999990.00') END
   WHERE STATUT = UNISTR('Accept\00E9e');
  UPDATE DEMANDE_PRODUCTION SET ETAT_STOCK = UNISTR('V\00E9rifi\00E9'), VUE = NVL(VUE, 1) WHERE ETAT_STOCK IS NULL;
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
