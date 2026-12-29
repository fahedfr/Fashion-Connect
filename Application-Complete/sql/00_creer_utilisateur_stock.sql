-- =============================================================================
--  NOUVEAU COMPTE ORACLE pour la version « darsan3a stock atelier »
--
--  A executer UNE SEULE FOIS, avec la connexion system_xe (utilisateur SYSTEM), touche F5.
--      utilisateur : darsan3a_stock        mot de passe : 0000
--  (le compte projet2a de l'equipe n'est pas touche : chaque version a sa propre base)
--
--  Ensuite :
--    1) SQL Developer : nouvelle connexion « darsan3a_stock » (utilisateur darsan3a_stock,
--       mot de passe 0000, meme hote / port / SID que system_xe)
--    2) avec cette connexion, executer sql/01_base_complete.sql (F5) : toutes les tables + donnees
--    3) lancer l'application : connection.cpp utilise deja darsan3a_stock
-- =============================================================================
CREATE USER darsan3a_stock IDENTIFIED BY "0000";
GRANT CONNECT, RESOURCE, UNLIMITED TABLESPACE TO darsan3a_stock;
