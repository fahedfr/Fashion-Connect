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
