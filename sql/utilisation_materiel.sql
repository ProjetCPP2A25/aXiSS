-- =====================================================================
-- Utilisation du materiel : on etend la table UTILISATION_MATERIEL existante
-- (pas de nouvelle table). Chaque ligne = une sortie ou une entree de stock.
-- A executer dans SQL Developer, bloc par bloc (F5), dans cet ordre.
-- =====================================================================

-- 1) Nouvelles colonnes
ALTER TABLE UTILISATION_MATERIEL ADD (
    ID_UTILISATION   NUMBER,
    TYPE_UTILISATION VARCHAR2(10),
    QUANTITE         NUMBER(8),
    DATE_UTILISATION DATE DEFAULT SYSDATE,
    MOTIF            VARCHAR2(200)
);

-- 2) Lignes deja presentes (affectations existantes) : on leur donne un id et des valeurs par defaut.
--    A lancer UNE SEULE FOIS (sinon les ids seraient renumerotes).
UPDATE UTILISATION_MATERIEL SET ID_UTILISATION = ROWNUM WHERE ID_UTILISATION IS NULL;
UPDATE UTILISATION_MATERIEL
   SET TYPE_UTILISATION = 'SORTIE', QUANTITE = 1, DATE_UTILISATION = SYSDATE, MOTIF = 'Utilisation initiale'
 WHERE TYPE_UTILISATION IS NULL;
COMMIT;

-- 3) Nouvelle cle primaire : l'ancienne (ID_EMPLOYE, ID_MATERIEL) interdisait qu'un employe
--    utilise deux fois le meme materiel.
ALTER TABLE UTILISATION_MATERIEL DROP CONSTRAINT PK_UTIL_MATERIEL DROP INDEX;
ALTER TABLE UTILISATION_MATERIEL ADD CONSTRAINT PK_UTILISATION PRIMARY KEY (ID_UTILISATION);

-- 4) Contraintes
ALTER TABLE UTILISATION_MATERIEL MODIFY (TYPE_UTILISATION NOT NULL, QUANTITE NOT NULL,
                                         DATE_UTILISATION NOT NULL, MOTIF NOT NULL);
ALTER TABLE UTILISATION_MATERIEL ADD CONSTRAINT CK_UTIL_TYPE CHECK (TYPE_UTILISATION IN ('ENTREE', 'SORTIE'));
ALTER TABLE UTILISATION_MATERIEL ADD CONSTRAINT CK_UTIL_QTE  CHECK (QUANTITE > 0);
CREATE INDEX IDX_UTIL_MATERIEL ON UTILISATION_MATERIEL(ID_MATERIEL, DATE_UTILISATION);

-- 5) Verification
SELECT COLUMN_NAME, DATA_TYPE, NULLABLE FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'UTILISATION_MATERIEL' ORDER BY COLUMN_ID;
