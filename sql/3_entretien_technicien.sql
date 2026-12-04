-- =====================================================================
-- A.X.I.S - Entretiens : poste "Technicien" + technicien responsable de chaque entretien
-- A executer UNE FOIS dans SQL Developer (connexion "axis"), puis F5 (Executer le script).
-- Peut etre relance sans danger.
-- Prerequis : tables EMPLOYE, VEHICULE et ENTRETIEN_VEHICULE deja creees.
-- =====================================================================
SET DEFINE OFF

DECLARE
  PROCEDURE ex(p_sql VARCHAR2) IS
  BEGIN
    EXECUTE IMMEDIATE p_sql;
  EXCEPTION WHEN OTHERS THEN
    -- 1430 colonne existe deja, 2275 / 2264 contrainte existe deja, 2443 contrainte absente
    IF SQLCODE NOT IN (-1430, -2275, -2264, -2443) THEN RAISE; END IF;
  END;
BEGIN
  -- 1) Nouveau poste "Technicien" autorise dans la table EMPLOYE
  ex('ALTER TABLE EMPLOYE DROP CONSTRAINT CK_EMPLOYE_POSTE');
  ex(q'[ALTER TABLE EMPLOYE ADD CONSTRAINT CK_EMPLOYE_POSTE CHECK (POSTE IN ('Pompier','Chef d''équipe','Chef de caserne','Opérateur de dispatch','Administrateur','Technicien'))]');

  -- 2) Technicien responsable de chaque entretien
  ex('ALTER TABLE ENTRETIEN_VEHICULE ADD (ID_TECHNICIEN NUMBER(10))');
  ex('ALTER TABLE ENTRETIEN_VEHICULE ADD CONSTRAINT FK_ENT_TECHNICIEN FOREIGN KEY (ID_TECHNICIEN) REFERENCES EMPLOYE (ID_EMPLOYE) ON DELETE SET NULL');
  ex('CREATE INDEX IDX_ENTRETIEN_TECHNICIEN ON ENTRETIEN_VEHICULE (ID_TECHNICIEN)');
  COMMIT;
END;
/

-- 3) Creer des techniciens : le plus simple est de passer par l'application
--    (module Employes -> Ajouter -> Poste = Technicien), car le mot de passe est hache avec l'ID.
--    Ou bien transformer des employes existants (remplacer les ID) :
-- UPDATE EMPLOYE SET POSTE = 'Technicien' WHERE ID_EMPLOYE IN (1, 2);
-- COMMIT;

-- Verification
SELECT ID_EMPLOYE, NOM, PRENOM, POSTE FROM EMPLOYE WHERE POSTE = 'Technicien';
SELECT COLUMN_NAME FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'ENTRETIEN_VEHICULE' AND COLUMN_NAME = 'ID_TECHNICIEN';
