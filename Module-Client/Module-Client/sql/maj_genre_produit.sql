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
