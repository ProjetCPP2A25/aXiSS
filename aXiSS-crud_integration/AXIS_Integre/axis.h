
#pragma once
#include <QMainWindow>
#include <QDateTime>
#include <QSet>
#include <QVector>
#include "employe.h"
#include "intervention.h"
#include "materiel.h"
#include "garde.h"

QT_BEGIN_NAMESPACE
namespace Ui { class AXIS; }
QT_END_NAMESPACE

class SidebarFrame;
class QLabel;
class QLineEdit;
class QComboBox;
class QTimer;
class BarChartWidget;
class QNetworkAccessManager;
class Vehicule;

// Fenêtre principale unique : gestion de la caserne.
class AXIS : public QMainWindow
{
    Q_OBJECT

public:
    explicit AXIS(QWidget *parent = nullptr);
    ~AXIS() override;

    void definirUtilisateur(const SessionEmploye &session);

private:
    // ==========================================
    // MODULE EMPLOYES
    // ==========================================

    void rafraichirListe();
    void viderFormulaire();
    void enregistrerEmploye();
    void modifierEmploye(const QString &id);
    void afficherEmploye(const QString &id);
    void supprimerEmploye(const QString &id);

    QString editingId_;
    SidebarFrame *sidebarEmpl_ = nullptr;

    // Métiers des employés
    void initialiserMetiersEmployes();
    void rafraichirStatsEmployes();
    void exporterAttestationEmploye(const QString &id);

    // Menu principal
    void initialiserMenuPrincipal();
    void majBandeauMenu();
    void rafraichirJournalMenu();
    void journaliserActivite(const QString &action);

    QLabel *lblHorlogeMenu_ = nullptr;
    QLabel *lblJournalMenu_ = nullptr;

    QLineEdit *leRechercheEmpl_ = nullptr;
    QComboBox *cmbTriEmpl_ = nullptr;
    QLabel *donutDispoEmpl_ = nullptr;
    QLabel *legendDispoEmpl_ = nullptr;
    BarChartWidget *barresGradeEmpl_ = nullptr;

    // ==========================================
    // MODULE INTERVENTIONS
    // ==========================================

    void initialiserModuleInterventions();

    // Opérations CRUD
    void enregistrerIntervention();
    void afficherIntervention(int id);
    void modifierIntervention(int id);
    void supprimerIntervention(int id);

    // Gestion du formulaire et du tableau
    void viderFormulaireIntervention();
    void rafraichirListeInterventions();
    void majEtatFormulaireIntervention();
    void majDureeIntervention();

    bool lireFormulaireIntervention(
        Intervention &it, QString &erreurs) const;

    int interventionEnEdition_ = 0;

    // Fonctionnalités avancées
    // Tri, recherche GPS, pagination, export Excel,
    // statistiques et carte interactive.

    void initialiserFonctionsAvanceesInterventions();
    void appliquerFiltreInterventions();

    void remplirTableauInterventions(
        const QVector<Intervention> &page);

    void exporterInterventionsExcel();
    void majStatistiquesInterventions();
    void majCarteInterventions();
    void selectionnerInterventionSurCarte(int id);

    QVector<Intervention> interventions_;
    QVector<Intervention> interventionsFiltrees_;

    int pageIntervention_ = 0;

    CarteWidget *carte_ = nullptr;
    bool carteCadree_ = false;

    // AXIS AI Assistant : affichage seulement (la logique est dans AssistantAxis, intervention.h/.cpp)
    void initialiserAssistantIA();              // connexions et message d'accueil
    void envoyerQuestionAssistant();            // envoie le texte saisi
    void nouvelleConversationAssistant();       // vide la discussion et l'historique
    void majEtatAssistant(bool occupe);         // bloque la saisie pendant la réponse
    void ajouterMessageAssistant(const QString &auteur, const QString &texte,
                                 bool erreur = false);

    AssistantAxis *assistant_ = nullptr;

    // ==========================================
    // MODULE VEHICULES
    // ==========================================

    void initialiserModuleVehicules();

    QNetworkAccessManager *smsNetwork_ = nullptr;
    QString vehiculeEnEdition_;

    void rafraichirListeVehicules();
    void remplirTableauVehicules(
        const QVector<Vehicule> &liste);

    void afficherAlerteVehicules();
    void rafraichirStatsVehicules();
    void enregistrerVehicule();
    void viderFormulaireVehicule();
    void afficherVehicule(const QString &id);
    void modifierVehicule(const QString &id);
    void supprimerVehicule(const QString &id);
    void exporterVehiculesExcel();
    void envoyerAlerteSmsVehicules();

    // ==========================================
    // MODULE MATERIELS
    // ==========================================

    void initialiserModuleMateriels();

    SidebarFrame *sidebarMat_ = nullptr;
    int materielEnEdition_ = 0;

    void rafraichirListeMateriels();
    void rafraichirStatsMateriels();
    void enregistrerMateriel();
    void viderFormulaireMateriel();
    void chargerMateriel(int id);
    void afficherMateriel(int id);
    void supprimerMateriel(int id);
    void exporterMateriels();
    void envoyerAlerteStock(
        const QList<Materiel> &critiques);

    QSet<int> materielsCritiques_;

    // ==========================================
    // MODULE GARDES
    // ==========================================

    void initialiserModuleGardes();

    SidebarFrame *sidebarGrd_ = nullptr;
    QString gardeEnEdition_;

    void rafraichirListeGardes();
    void rafraichirStatsGardes();
    void enregistrerGarde();
    void viderFormulaireGarde();
    void chargerGarde(const QString &id);
    void afficherGarde(const QString &id);
    void supprimerGarde(const QString &id);
    void exporterGardesPdf();

    // ==========================================
    // SLOTS GENERAUX
    // ==========================================

    void allerAuModule(int module);
    void allerAuMenu();
    void chargerLogo(QLabel *label, int largeur);

    SessionEmploye session_;

    Ui::AXIS *ui;
};
