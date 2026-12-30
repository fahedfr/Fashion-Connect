-- =============================================================================
--  v25 : localisation GPS et plusieurs numéros pour les fournisseurs
--  (l'application le fait aussi toute seule au premier affichage de la page Fournisseurs)
--  Aucune table ajoutée : la base commune reste à 8 tables.
-- =============================================================================

-- adresse écrite + position sur la carte
ALTER TABLE FOURNISSEUR ADD (ADRESSE VARCHAR2(250), LATITUDE NUMBER(10,6), LONGITUDE NUMBER(10,6));

-- plusieurs numéros dans CONTACT : « email / +216 12345678 (Mobile) / +216 71234567 (Fixe) »
ALTER TABLE FOURNISSEUR MODIFY (CONTACT VARCHAR2(400));

COMMIT;
