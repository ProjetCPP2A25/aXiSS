-- =====================================================================
-- A.X.I.S - RedFlame Protection : module EMPLOYES (schema Oracle)
-- ETAPE 1/2 : a executer UNE FOIS dans SQL Developer, connecte avec l'utilisateur de l'application.
-- Ouvrir ce fichier puis "Executer le script" (F5). Le script peut etre relance sans danger :
-- ce qui existe deja est ignore. Il cree / met a niveau :
--   - la sequence SEQ_EMPLOYE et la table EMPLOYE (toutes les colonnes utilisees par l'application)
--   - le mot de passe (empreinte), la question et la reponse secretes, le poste
--   - les contraintes (email unique, age, heures, conges, grade, disponibilite, poste)
-- Postes autorises : Pompier, Chef d'equipe, Chef de caserne, Operateur de dispatch, Administrateur, Technicien
-- (le poste Magasinier n'existe plus : ses employes passent en Pompier).
-- ETAPE 2/2 : executer ensuite le fichier employes_donnees.sql (les employes, avec leurs mots de passe).
-- =====================================================================
SET DEFINE OFF

DECLARE
  PROCEDURE ex(p_sql VARCHAR2) IS
  BEGIN
    EXECUTE IMMEDIATE p_sql;
  EXCEPTION WHEN OTHERS THEN
    -- objet deja present : 955 nom utilise, 1430 colonne existe, 2260 cle primaire existe,
    -- 2261 unique existe, 2264 contrainte existe, 2275 reference existe, 2443 contrainte absente, 1408 deja indexe
    IF SQLCODE NOT IN (-955, -1430, -2260, -2261, -2264, -2275, -2443, -1408) THEN RAISE; END IF;
  END;
BEGIN
  -- 1) Sequence des identifiants (recalee apres l'import des employes par employes_donnees.sql)
  ex('CREATE SEQUENCE SEQ_EMPLOYE START WITH 1 INCREMENT BY 1 NOCACHE');

  -- 2) Table EMPLOYE
  ex('CREATE TABLE EMPLOYE ('
     || 'ID_EMPLOYE NUMBER(10,0) NOT NULL, '
     || 'NOM VARCHAR2(50) NOT NULL, '
     || 'PRENOM VARCHAR2(50) NOT NULL, '
     || 'TELEPHONE VARCHAR2(20), '
     || 'EMAIL VARCHAR2(80), '
     || 'GRADE VARCHAR2(20), '
     || 'AGE NUMBER(3,0), '
     || 'HEURES_TRAVAIL_SEMAINE NUMBER(5,2), '
     || 'JOURS_CONGE_RESTANTS NUMBER(3,0), '
     || 'DISPONIBILITE VARCHAR2(20), '
     || 'MOT_DE_PASSE VARCHAR2(64), '
     || 'POSTE VARCHAR2(50), '
     || 'QUESTION_SECRETE VARCHAR2(200), '
     || 'REPONSE_SECRETE VARCHAR2(64), '
     || 'CONSTRAINT PK_EMPLOYE PRIMARY KEY (ID_EMPLOYE))');

  -- 3) Table deja existante : on ajoute les colonnes manquantes (sans effet si elles existent)
  ex('ALTER TABLE EMPLOYE ADD (POSTE VARCHAR2(50))');
  ex('ALTER TABLE EMPLOYE ADD (MOT_DE_PASSE VARCHAR2(64))');
  ex('ALTER TABLE EMPLOYE ADD (QUESTION_SECRETE VARCHAR2(200))');
  ex('ALTER TABLE EMPLOYE ADD (REPONSE_SECRETE VARCHAR2(64))');

  -- 4) Contraintes
  ex('ALTER TABLE EMPLOYE ADD CONSTRAINT UQ_EMPLOYE_EMAIL UNIQUE (EMAIL)');
  ex('ALTER TABLE EMPLOYE ADD CONSTRAINT CK_EMPLOYE_AGE    CHECK (AGE BETWEEN 18 AND 70)');
  ex('ALTER TABLE EMPLOYE ADD CONSTRAINT CK_EMPLOYE_HEURES CHECK (HEURES_TRAVAIL_SEMAINE BETWEEN 0 AND 100)');
  ex('ALTER TABLE EMPLOYE ADD CONSTRAINT CK_EMPLOYE_CONGES CHECK (JOURS_CONGE_RESTANTS >= 0)');
  ex(q'[ALTER TABLE EMPLOYE ADD CONSTRAINT CK_EMPLOYE_GRADE  CHECK (GRADE IN ('Caporal','Sergent','Lieutenant','Capitaine'))]');
  ex(q'[ALTER TABLE EMPLOYE ADD CONSTRAINT CK_EMPLOYE_DISPO  CHECK (DISPONIBILITE IN ('Disponible','En intervention','Indisponible'))]');

  -- 5) Postes : suppression definitive de "Magasinier" (ses employes deviennent Pompier)
  ex('ALTER TABLE EMPLOYE DROP CONSTRAINT CK_EMPLOYE_POSTE');
  ex(q'[UPDATE EMPLOYE SET POSTE = 'Pompier' WHERE POSTE = 'Magasinier']');
  ex(q'[ALTER TABLE EMPLOYE ADD CONSTRAINT CK_EMPLOYE_POSTE CHECK (POSTE IN ('Pompier','Chef d''équipe','Chef de caserne','Opérateur de dispatch','Administrateur','Technicien'))]');
  COMMIT;
END;
/

-- Verification : les colonnes de la table
SELECT column_name, data_type, data_length FROM user_tab_columns WHERE table_name = 'EMPLOYE' ORDER BY column_id;
