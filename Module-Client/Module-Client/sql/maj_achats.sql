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
