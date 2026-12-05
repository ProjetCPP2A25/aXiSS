#pragma once
#include <QString>

// Journal des passages de badge (table Oracle ACCES_LOG). Toutes les requêtes sont dans cette classe.
class AccesLog
{
public:
    // Enregistre un passage. idEmploye vide = badge inconnu (la colonne ID_EMPLOYE reste NULL).
    // accepte : true = ACCEPTE, false = REFUSE. En cas d'erreur SQL, *erreur est rempli.
    static bool enregistrer(const QString &idEmploye, const QString &uid, bool accepte, QString *erreur = nullptr);
};
