#pragma once

#include <QString>
#include <QVector>
#include <QSqlQueryModel>

// ============================================================================
// Classe Affecte : Gestion de la table d'association Oracle AFFECTE
// (ID_GARDE NUMBER, ID_EMPLOYE NUMBER).
// Clé étrangère vers GARDE(ID_GARDE) et EMPLOYE(ID_EMPLOYE).
// ============================================================================
class Affecte
{
public:
    int idGarde = 0;
    int idEmploye = 0;

    Affecte() = default;
    Affecte(int idG, int idE) : idGarde(idG), idEmploye(idE) {}

    // CRUD
    bool ajouter(QString *err = nullptr) const;
    bool supprimer(QString *err = nullptr) const;

    static bool supprimerParGarde(int idG, QString *err = nullptr);
    static bool supprimerParEmploye(int idE, QString *err = nullptr);

    // Consultation
    static QVector<int> employesPourGarde(int idG);
    static QVector<int> gardesPourEmploye(int idE);
    static bool estAffecte(int idG, int idE);
    static int nombreAffectes(int idG);

    // Modèle d'affichage pour interface
    static QSqlQueryModel* afficherParGarde(int idG, QString *err = nullptr);
};
