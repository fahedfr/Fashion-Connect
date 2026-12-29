-- =====================================================
-- Module CLIENT - script Oracle
-- A executer dans SQL Developer (ou SQL*Plus) connecte avec VOTRE login
-- =====================================================

-- (optionnel) pour recommencer a zero :
-- DROP TABLE CLIENTS CASCADE CONSTRAINTS;

CREATE TABLE CLIENTS (
    ID          VARCHAR2(10)   CONSTRAINT pk_clients PRIMARY KEY,   -- ex: CLI001
    NOM         VARCHAR2(100)  NOT NULL,
    EMAIL       VARCHAR2(100)  CONSTRAINT uq_clients_email UNIQUE,
    TEL         VARCHAR2(20),
    VILLE       VARCHAR2(50),
    STATUT      VARCHAR2(10)   DEFAULT 'Actif' NOT NULL
                CONSTRAINT ck_clients_statut CHECK (STATUT IN ('Actif','Inactif')),
    DATE_NAISS  DATE,
    PLAFOND     NUMBER(10,2)   DEFAULT 0 NOT NULL CONSTRAINT ck_clients_plafond CHECK (PLAFOND >= 0),
    CREDIT      NUMBER(10,2)   DEFAULT 0 NOT NULL CONSTRAINT ck_clients_credit  CHECK (CREDIT  >= 0),
    DATE_AJOUT  DATE           DEFAULT SYSDATE NOT NULL
);

-- Donnees de test
INSERT INTO CLIENTS VALUES ('CLI001','Mariem Mejdoub','mariem@example.com','20 123 456','Tunis','Actif',  TO_DATE('1999-10-12','YYYY-MM-DD'),2000, 850,SYSDATE);
INSERT INTO CLIENTS VALUES ('CLI002','Ahmed Ben Ali','ahmed@example.com','22 345 678','Ariana','Actif',  TO_DATE('1999-10-25','YYYY-MM-DD'),1500,1720,SYSDATE);
INSERT INTO CLIENTS VALUES ('CLI003','Ines Trabelsi','ines@example.com','50 111 222','Sfax','Inactif',   TO_DATE('1999-03-08','YYYY-MM-DD'),1000,   0,SYSDATE-90);
INSERT INTO CLIENTS VALUES ('CLI004','Youssef Mansour','youssef@example.com','98 123 456','Tunis','Actif',TO_DATE('1999-10-30','YYYY-MM-DD'),3000,2760,SYSDATE);
INSERT INTO CLIENTS VALUES ('CLI005','Sara Gharbi','sara@example.com','55 456 789','Nabeul','Actif',    TO_DATE('1999-06-17','YYYY-MM-DD'),1200, 300,SYSDATE);
COMMIT;

SELECT * FROM CLIENTS;
