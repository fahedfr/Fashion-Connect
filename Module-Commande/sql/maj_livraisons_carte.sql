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
