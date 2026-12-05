#pragma once
#include <QDate>
#include <QDateTime>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

// Une ligne de la table UTILISATION_MATERIEL (qui a pris / rendu quel matériel, quand, en quelle quantité)
struct Utilisation
{
    QDateTime date;
    QString type;        // "SORTIE" (le matériel quitte le stock) ou "ENTREE" (retour / réapprovisionnement)
    int quantite = 0;
    QString motif;
    QString employe;     // "Prenom Nom"
    QString reference;   // référence du matériel (historique global)
    QString designation; // désignation du matériel (historique global)
};

// Entité MATERIEL (table Oracle MATERIEL) + les 4 CRUD : ajouter / modifier / supprimer / afficher
class Materiel
{
public:
    int id = 0;                 // ID_MATERIEL
    QString reference;          // REFERENCE
    QString designation;        // DESIGNATION
    QString categorie;          // CATEGORIE
    int quantite = 0;           // QUANTITE_STOCK
    int seuil = 0;              // SEUIL_MINIMAL_STOCK
    QString etat;               // ETAT
    QString disponibilite;      // DISPONIBILITE
    QDate dateAcquisition;      // DATE_ACQUISITION
    QString emplacement;        // EMPLACEMENT_STOCKAGE

    Materiel() = default;

    bool critique() const { return quantite < seuil; }

    // --- CRUD ---
    bool ajouter(QString *error = nullptr);                 // INSERT (l'id est généré)
    bool modifier(QString *error = nullptr) const;          // UPDATE
    static bool supprimer(int id, QString *error = nullptr);// DELETE
    static QList<Materiel> afficher(const QString &search, const QString &orderColumn); // SELECT

    // --- Utilitaires ---
    static Materiel trouver(int id);
    static bool referenceExiste(const QString &reference, int ignoreId);

    // --- Utilisation du matériel (table UTILISATION_MATERIEL, script sql/utilisation_materiel.sql) ---
    // Vérifie que la table a bien été étendue (colonnes ID_UTILISATION, TYPE_UTILISATION, ...)
    static bool utilisationPrete(QString *error = nullptr);
    // Une seule transaction : mise à jour du stock + ligne dans UTILISATION_MATERIEL, ou rien du tout
    static bool enregistrerUtilisation(int idMateriel, int idEmploye, const QString &type,
                                       int quantite, const QString &motif, QString *error = nullptr);
    static QList<Utilisation> historique(int idMateriel);
    // Historique de TOUS les matériels : type = "TOUS" | "ENTREE" | "SORTIE", recherche libre
    static QList<Utilisation> historiqueGlobal(const QString &type, const QString &search);
    static QList<QPair<int, QString>> employes(QString *error = nullptr);   // liste déroulante
};

// Boîtes de dialogue (construites en code, aucun fichier .ui ajouté)
class QWidget;
bool dialogueUtilisation(QWidget *parent, const Materiel &m, int idEmployeParDefaut = 0); // true si enregistrée
void dialogueHistorique(QWidget *parent, const Materiel &m);   // historique d'un matériel
void dialogueHistoriqueGlobal(QWidget *parent);                // historique de tous les matériels
