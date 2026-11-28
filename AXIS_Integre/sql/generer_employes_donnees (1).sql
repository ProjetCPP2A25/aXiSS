-- =====================================================================
-- A EXECUTER SUR TON PC (la base qui contient les bons employes), PAS chez tes camarades.
-- Il genere le fichier employes_donnees.sql : tous les employes avec leurs identifiants,
-- postes (droits d'acces), mots de passe (empreintes), questions et reponses secretes.
-- Les mots de passe sont stockes sous forme d'empreinte liee a l'ID de l'employe : l'ID est donc
-- conserve tel quel, et chaque employe retrouve exactement le meme mot de passe.
--
-- 1. Remplace le chemin du SPOOL ci-dessous par un dossier existant de ton PC.
-- 2. Dans SQL Developer : ouvre ce fichier et clique sur "Executer le script" (F5).
-- 3. Envoie le fichier genere employes_donnees.sql a tes camarades avec 1_schema_employes.sql.
-- =====================================================================
SET ECHO OFF
SET HEADING OFF
SET FEEDBACK OFF
SET PAGESIZE 0
SET LINESIZE 4000
SET LONG 4000
SET TRIMSPOOL ON
SET DEFINE OFF
SET VERIFY OFF

SPOOL C:\temp\employes_donnees.sql

SELECT 'SET DEFINE OFF' FROM DUAL;

SELECT 'INSERT INTO EMPLOYE (ID_EMPLOYE,NOM,PRENOM,TELEPHONE,EMAIL,GRADE,AGE,HEURES_TRAVAIL_SEMAINE,JOURS_CONGE_RESTANTS,DISPONIBILITE,MOT_DE_PASSE,POSTE,QUESTION_SECRETE,REPONSE_SECRETE) VALUES ('
    || ID_EMPLOYE || ','
    || NVL2(NOM,             '''' || REPLACE(NOM,             '''', '''''') || '''', 'NULL') || ','
    || NVL2(PRENOM,          '''' || REPLACE(PRENOM,          '''', '''''') || '''', 'NULL') || ','
    || NVL2(TELEPHONE,       '''' || REPLACE(TELEPHONE,       '''', '''''') || '''', 'NULL') || ','
    || NVL2(EMAIL,           '''' || REPLACE(EMAIL,           '''', '''''') || '''', 'NULL') || ','
    || NVL2(GRADE,           '''' || REPLACE(GRADE,           '''', '''''') || '''', 'NULL') || ','
    || NVL(REPLACE(TO_CHAR(AGE), ',', '.'), 'NULL') || ','
    || NVL(REPLACE(TO_CHAR(HEURES_TRAVAIL_SEMAINE), ',', '.'), 'NULL') || ','
    || NVL(REPLACE(TO_CHAR(JOURS_CONGE_RESTANTS), ',', '.'), 'NULL') || ','
    || NVL2(DISPONIBILITE,   '''' || REPLACE(DISPONIBILITE,   '''', '''''') || '''', 'NULL') || ','
    || NVL2(MOT_DE_PASSE,    '''' || REPLACE(MOT_DE_PASSE,    '''', '''''') || '''', 'NULL') || ','
    || NVL2(POSTE,           '''' || REPLACE(POSTE,           '''', '''''') || '''', 'NULL') || ','
    || NVL2(QUESTION_SECRETE,'''' || REPLACE(QUESTION_SECRETE,'''', '''''') || '''', 'NULL') || ','
    || NVL2(REPONSE_SECRETE, '''' || REPLACE(REPONSE_SECRETE, '''', '''''') || '''', 'NULL')
    || ');'
  FROM EMPLOYE
 ORDER BY ID_EMPLOYE;

SELECT 'COMMIT;' FROM DUAL;

-- Recale la sequence SEQ_EMPLOYE apres le dernier ID importe (un nouvel employe ne reprend pas un ID existant)
SELECT q'[DECLARE v NUMBER; BEGIN SELECT NVL(MAX(ID_EMPLOYE),0)+1 INTO v FROM EMPLOYE; BEGIN EXECUTE IMMEDIATE 'DROP SEQUENCE SEQ_EMPLOYE'; EXCEPTION WHEN OTHERS THEN NULL; END; EXECUTE IMMEDIATE 'CREATE SEQUENCE SEQ_EMPLOYE START WITH ' || v || ' INCREMENT BY 1 NOCACHE'; END;]' FROM DUAL;
SELECT '/' FROM DUAL;

SPOOL OFF
SET HEADING ON
SET FEEDBACK ON
