#include "affecte.h"
#include "connexion.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>

static QString s_erreurAffecte;

static bool lancerAffecte(QSqlQuery &q, QString *err = nullptr)
{
    if (q.exec()) return true;
    s_erreurAffecte = q.lastError().text();
    if (err) *err = s_erreurAffecte;
    return false;
}

bool Affecte::ajouter(QString *err) const
{
    if (idGarde <= 0 || idEmploye <= 0) {
        if (err) *err = QStringLiteral("Identifiant de garde ou d'employé invalide.");
        return false;
    }

    QSqlQuery q(Connexion::oracle());
    q.prepare("INSERT INTO AFFECTE (ID_GARDE, ID_EMPLOYE) VALUES (?, ?)");
    q.addBindValue(idGarde);
    q.addBindValue(idEmploye);
    return lancerAffecte(q, err);
}

bool Affecte::supprimer(QString *err) const
{
    QSqlQuery q(Connexion::oracle());
    q.prepare("DELETE FROM AFFECTE WHERE ID_GARDE = ? AND ID_EMPLOYE = ?");
    q.addBindValue(idGarde);
    q.addBindValue(idEmploye);
    return lancerAffecte(q, err);
}

bool Affecte::supprimerParGarde(int idG, QString *err)
{
    QSqlQuery q(Connexion::oracle());
    q.prepare("DELETE FROM AFFECTE WHERE ID_GARDE = ?");
    q.addBindValue(idG);
    return lancerAffecte(q, err);
}

bool Affecte::supprimerParEmploye(int idE, QString *err)
{
    QSqlQuery q(Connexion::oracle());
    q.prepare("DELETE FROM AFFECTE WHERE ID_EMPLOYE = ?");
    q.addBindValue(idE);
    return lancerAffecte(q, err);
}

QVector<int> Affecte::employesPourGarde(int idG)
{
    QVector<int> liste;
    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT ID_EMPLOYE FROM AFFECTE WHERE ID_GARDE = ? ORDER BY ID_EMPLOYE ASC");
    q.addBindValue(idG);
    if (q.exec()) {
        while (q.next()) {
            liste.append(q.value(0).toInt());
        }
    }
    return liste;
}

QVector<int> Affecte::gardesPourEmploye(int idE)
{
    QVector<int> liste;
    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT ID_GARDE FROM AFFECTE WHERE ID_EMPLOYE = ? ORDER BY ID_GARDE ASC");
    q.addBindValue(idE);
    if (q.exec()) {
        while (q.next()) {
            liste.append(q.value(0).toInt());
        }
    }
    return liste;
}

bool Affecte::estAffecte(int idG, int idE)
{
    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT COUNT(*) FROM AFFECTE WHERE ID_GARDE = ? AND ID_EMPLOYE = ?");
    q.addBindValue(idG);
    q.addBindValue(idE);
    return (q.exec() && q.next() && q.value(0).toInt() > 0);
}

int Affecte::nombreAffectes(int idG)
{
    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT COUNT(*) FROM AFFECTE WHERE ID_GARDE = ?");
    q.addBindValue(idG);
    if (q.exec() && q.next())
        return q.value(0).toInt();
    return 0;
}

QSqlQueryModel* Affecte::afficherParGarde(int idG, QString *err)
{
    auto *model = new QSqlQueryModel();
    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT a.ID_EMPLOYE, e.NOM, e.PRENOM, e.GRADE, e.POSTE, e.DISPONIBILITE "
              "FROM AFFECTE a "
              "JOIN EMPLOYE e ON a.ID_EMPLOYE = e.ID_EMPLOYE "
              "WHERE a.ID_GARDE = ? ORDER BY e.NOM, e.PRENOM");
    q.addBindValue(idG);
    if (!q.exec()) {
        if (err) *err = q.lastError().text();
        delete model;
        return nullptr;
    }
    model->setQuery(std::move(q));
    model->setHeaderData(0, Qt::Horizontal, "ID");
    model->setHeaderData(1, Qt::Horizontal, "Nom");
    model->setHeaderData(2, Qt::Horizontal, "Prénom");
    model->setHeaderData(3, Qt::Horizontal, "Grade");
    model->setHeaderData(4, Qt::Horizontal, "Poste");
    model->setHeaderData(5, Qt::Horizontal, "Disponibilité");
    return model;
}
