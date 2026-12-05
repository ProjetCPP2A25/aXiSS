-- =====================================================================
-- A.X.I.S - RedFlame Protection : ATELIER ARDUINO (badge RFID)
-- A executer UNE FOIS dans SQL Developer, connecte avec l'utilisateur « axis ».
-- Ouvrir ce fichier puis « Executer le script » (F5, pas le simple triangle).
-- Le script peut etre relance sans danger : ce qui existe deja est ignore.
-- Il ajoute :
--   - la colonne EMPLOYE.BADGE_UID (UID du badge, unique, 8 a 20 caracteres hexadecimaux en MAJUSCULES)
--   - la table ACCES_LOG (journal de chaque passage de badge) avec sequence + trigger (Oracle 11g)
-- =====================================================================
SET DEFINE OFF

DECLARE
  PROCEDURE ex(p_sql VARCHAR2) IS
  BEGIN
    EXECUTE IMMEDIATE p_sql;
  EXCEPTION WHEN OTHERS THEN
    -- 955 nom utilise, 1430 colonne existe, 2261 unique existe, 2264 contrainte existe
    IF SQLCODE NOT IN (-955, -1430, -2261, -2264) THEN RAISE; END IF;
  END;
BEGIN
  -- 1) Badge de l'employe
  ex('ALTER TABLE EMPLOYE ADD (BADGE_UID VARCHAR2(20))');
  ex('ALTER TABLE EMPLOYE ADD CONSTRAINT UQ_EMPLOYE_BADGE UNIQUE (BADGE_UID)');
  ex(q'[ALTER TABLE EMPLOYE ADD CONSTRAINT CK_EMPLOYE_BADGE CHECK (BADGE_UID IS NULL OR REGEXP_LIKE(BADGE_UID, '^[0-9A-F]{8,20}$'))]');

  -- 2) Journal des acces
  ex('CREATE SEQUENCE SEQ_ACCES_LOG START WITH 1 INCREMENT BY 1 NOCACHE');
  ex('CREATE TABLE ACCES_LOG ('
     || 'ID_ACCES NUMBER(10) NOT NULL, '
     || 'ID_EMPLOYE NUMBER(10), '
     || 'BADGE_UID VARCHAR2(20) NOT NULL, '
     || 'DATE_HEURE DATE DEFAULT SYSDATE NOT NULL, '
     || 'RESULTAT VARCHAR2(10) NOT NULL, '
     || 'CONSTRAINT PK_ACCES_LOG PRIMARY KEY (ID_ACCES), '
     || 'CONSTRAINT FK_ACCES_EMPLOYE FOREIGN KEY (ID_EMPLOYE) REFERENCES EMPLOYE(ID_EMPLOYE) ON DELETE SET NULL, '
     || q'[CONSTRAINT CK_ACCES_RESULTAT CHECK (RESULTAT IN ('ACCEPTE','REFUSE')))]');
END;
/

CREATE OR REPLACE TRIGGER TRG_ACCES_LOG_ID
BEFORE INSERT ON ACCES_LOG
FOR EACH ROW
BEGIN
  IF :NEW.ID_ACCES IS NULL THEN
    SELECT SEQ_ACCES_LOG.NEXTVAL INTO :NEW.ID_ACCES FROM DUAL;
  END IF;
END;
/

-- 3) Associer un badge a un employe (EXEMPLES : remplacer l'UID par celui affiche par l'application,
--    puis executer UNE commande a la fois). Le plus simple sera le bouton « Scanner un badge » (etape suivante).
-- UPDATE EMPLOYE SET BADGE_UID = 'A34F9C12' WHERE ID_EMPLOYE = 1;
-- COMMIT;
