-- =============================================================================
--  MISE A JOUR SANS PERTE DE DONNEES  (base deja installee)
--
--  Ajoute seulement ce qui manque, ne supprime RIEN, ne modifie aucune ligne existante :
--    PRODUIT  : TYPE_TISSU, SAISON, COULEURS_DISPO              (module Produits)
--               STOCK_COULEURS                                   (stock, prix et composition de chaque couleur)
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
  ajouter('PRODUIT',  'PRIX_ACHAT',     'NUMBER(10,3)');     -- prix d'achat d'une piece (chiffre d'achats, benefice)
  ajouter('PRODUIT',  'STOCK_COULEURS', 'VARCHAR2(1000)');   -- stock de chaque couleur (QUANTITE = total)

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
