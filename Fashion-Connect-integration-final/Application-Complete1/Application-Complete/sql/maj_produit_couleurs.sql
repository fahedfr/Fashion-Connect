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
