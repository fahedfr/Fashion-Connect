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
