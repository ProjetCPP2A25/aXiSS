#include "acceslog.h"
#include "connexion.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>

bool AccesLog::enregistrer(const QString &idEmploye, const QString &uid, bool accepte, QString *erreur)
{
    const QString resultat = accepte ? "ACCEPTE" : "REFUSE";

    QSqlQuery q(Connexion::oracle());
    // Deux requêtes distinctes : on évite de lier une valeur NULL (une chaîne vide devient NULL en Oracle)
    if (idEmploye.isEmpty()) {
        q.prepare("INSERT INTO ACCES_LOG(BADGE_UID, RESULTAT) VALUES(?, ?)");
        q.addBindValue(uid);
        q.addBindValue(resultat);
    } else {
        q.prepare("INSERT INTO ACCES_LOG(ID_EMPLOYE, BADGE_UID, RESULTAT) VALUES(?, ?, ?)");
        q.addBindValue(idEmploye.toInt());
        q.addBindValue(uid);
        q.addBindValue(resultat);
    }
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}
