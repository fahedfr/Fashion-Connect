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
