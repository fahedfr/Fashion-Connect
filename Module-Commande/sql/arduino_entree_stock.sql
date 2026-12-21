-- =============================================================================
--  Entrée en stock (Arduino) : 3 colonnes en plus dans PRODUIT (toujours 8 tables)
--  L'application les ajoute toute seule au démarrage si elles manquent ;
--  ce script sert seulement si on veut les créer à la main.
-- =============================================================================
ALTER TABLE PRODUIT ADD (ETIQUETTE VARCHAR2(10));               -- ROUGE, BLEU, VERT, JAUNE (une par produit)
ALTER TABLE PRODUIT ADD (POIDS_PIECE NUMBER(7,1) DEFAULT 250);  -- poids d'une pièce en grammes
ALTER TABLE PRODUIT ADD (PIECES_RECUES NUMBER(5) DEFAULT 0);    -- pièces pesées pour le paquet en cours

-- Exemple : lier les 4 étiquettes à 4 produits (à adapter avec les vrais ID_PRODUIT)
-- UPDATE PRODUIT SET ETIQUETTE = 'ROUGE', POIDS_PIECE = 250 WHERE ID_PRODUIT = 1;
-- UPDATE PRODUIT SET ETIQUETTE = 'BLEU',  POIDS_PIECE = 250 WHERE ID_PRODUIT = 2;
-- UPDATE PRODUIT SET ETIQUETTE = 'VERT',  POIDS_PIECE = 250 WHERE ID_PRODUIT = 3;
-- UPDATE PRODUIT SET ETIQUETTE = 'JAUNE', POIDS_PIECE = 250 WHERE ID_PRODUIT = 4;
COMMIT;
