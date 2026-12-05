#pragma once
#include <QString>
#include <QVector>
#include <QFrame>
#include <QMap>
#include <QStringList>
#include <QDateTime>
#include <QDialog>

class QPushButton;
class QKeyEvent;
class QWidget;

class QLabel;
class QLineEdit;

// Utilisateur connecté (résultat de Employe::authentifier)
struct SessionEmploye
{
    bool sansQuestion = false;         // vrai : le compte n'a pas encore de question secrète (à choisir à la connexion)
    QString id, nomComplet, role;      // role = POSTE de l'employé : Administrateur, Chef de caserne, Opérateur de dispatch, Chef d'équipe, Pompier, Technicien
};

// Une ligne du mini-journal d'activité
struct EntreeJournal
{
    QDateTime date;
    QString utilisateur, action;
};

// Classe Employe : ses données et son CRUD (ajouter, modifier, supprimer, afficher / lister).
class Employe
{
public:
    QString id, nom, telephone, email, grade, poste, disponibilite;
    int age = 30, heures = 40, conges = 18;
    QString prenom;        // nom = nom de famille ; prenom = prénom (deux champs séparés)
    QString nomComplet() const { return (prenom + " " + nom).trimmed(); }

    bool ajouter();
    bool modifier() const;
    static bool supprimer(const QString &id);

    static Employe trouver(const QString &id);
    static QVector<Employe> lister();                       // tous les employés, triés par nom

    // Validations de saisie
    static bool emailValide(const QString &email);          // forme nom@domaine.ext
    static bool telephoneValide(const QString &telephone);  // chiffres uniquement, 8 à 15
    static bool nomValide(const QString &nom);              // lettres, espaces, tirets, apostrophes ; 2 à 40 caractères
    static bool emailExiste(const QString &email, const QString &sauf = QString());

    // ------------------------------------------------------------------
    // Métiers innovants (gestion des employés)
    // ------------------------------------------------------------------
    // 1) Recherche : employés dont le NOM contient le texte saisi (vide = tous)
    static QVector<Employe> rechercher(const QString &nom);

    // 2) Tri par grade (Caporal < Sergent < Lieutenant < Capitaine), avec filtre de recherche facultatif
    static QVector<Employe> trierParGrade(bool croissant = true, const QString &nom = QString());

    // 3) Export : attestation de présence de cet employé, au format Excel (.xlsx)
    bool exporterAttestationExcel(const QString &chemin) const;

    // 4) Statistiques : effectif par disponibilité et par grade (clé = libellé, valeur = nombre d'employés)
    static QMap<QString, int> statistiquesParDisponibilite();
    static QMap<QString, int> statistiquesParGrade();
    static QStringList disponibilites();                    // dans l'ordre d'affichage
    static QStringList grades();                            // du plus bas au plus élevé

    // ------------------------------------------------------------------
    // Authentification, mot de passe oublié et droits d'accès
    // ------------------------------------------------------------------
    static bool authentifier(const QString &email, const QString &motDePasse, SessionEmploye &session);
    // Raccourci développeur (Shift+A sur l'écran de connexion) : connecte directement sur le premier
    // compte « Chef de caserne » existant, sans mot de passe. Jamais affiché dans l'interface.
    static bool connexionDev(SessionEmploye &session);
    // « Mot de passe oublié » : l'utilisateur répond à sa question secrète (réponse enregistrée sous forme d'empreinte),
    // puis choisit un nouveau mot de passe
    static QStringList questionsSecretes();                                    // questions proposées à la création du compte
    static bool definirQuestionSecrete(const QString &id, const QString &question, const QString &reponse);
    static QString questionSecrete(const QString &email);                     // vide si l'email n'a pas de question
    static bool reinitialiserMotDePasse(const QString &email, const QString &reponse, const QString &nouveau);
    // Création de compte par un nouvel utilisateur (poste « Pompier » par défaut : un chef de caserne lui attribue ensuite son poste)
    static bool aucunEmploye();            // vrai si la table est vide : le premier compte créé devient Chef de caserne
    // Si l'email existe déjà SANS mot de passe (employé ajouté par le chef de caserne), le compte est activé :
    // email + téléphone doivent correspondre à la fiche, et le poste attribué par le chef est conservé.
    static bool creerCompte(Employe e, const QString &motDePasse, const QString &question, const QString &reponse,
                            bool *activation = nullptr);
    static bool changerMotDePasse(const QString &id, const QString &nouveau);
    // Droits d'accès du cahier de spécification, selon le poste (module : 0 Employés, 1 Interventions, 2 Véhicules, 3 Matériels, 4 Gardes)
    static bool moduleAutorise(const QString &poste, int module);
    static QStringList modulesAutorises(const QString &poste);   // noms des modules accessibles (pour l'affichage)

    // ------------------------------------------------------------------
    // Badge RFID (atelier Arduino) : colonne EMPLOYE.BADGE_UID (voir sql/5_badge_acces.sql)
    // ------------------------------------------------------------------
    static bool uidValide(const QString &uid);                                  // 8 à 20 caractères hexadécimaux (majuscules)
    // Cherche l'employé qui possède ce badge. Retourne true s'il existe.
    // Si la requête échoue (colonne absente, base fermée...), retourne false ET remplit *erreur.
    static bool trouverParBadge(const QString &uid, Employe &resultat, QString *erreur = nullptr);
    // Associe un badge à un employé (uid vide = retirer le badge). Refuse un UID déjà utilisé par un autre employé.
    static bool definirBadge(const QString &id, const QString &uid, QString *erreur = nullptr);

    // ------------------------------------------------------------------
    // Mini-journal d'activité (gardé dans les paramètres de l'application : aucune table Oracle)
    // ------------------------------------------------------------------
    static bool journaliser(const QString &utilisateur, const QString &action);   // ex. « Karim Majri », « a ajouté l'employé Rim Trabelsi »
    static QVector<EntreeJournal> dernieresActivites(int nombre = 8);             // du plus récent au plus ancien

    static QString prochainId();
    static QString derniereErreur();

};

// Applique aux boutons d'une barre latérale (ex. « Menu principal », « Quitter » du module Interventions)
// exactement la même animation que dans le module Employés (remplissage rouge, halo, teinte au clic).
void animerBoutonSidebar(QPushButton *bouton);

// Place une image en arrière-plan d'une page (ex. le menu principal), derrière tous ses widgets.
void installerFondPage(QWidget *page, const QString &ressource);

// Barre latérale du module Employés. Déclaration intégrée dans employe.h.
class SidebarFrame : public QFrame
{
    Q_OBJECT
public:
    explicit SidebarFrame(QWidget *parent = nullptr);
    void setInfo(const QString &text);
signals:
    void menuRequested();
    void logoutRequested();
private:
    QLabel *m_info = nullptr;
};

// ======================================================================
// ======================================================================
// Page de connexion : email + mot de passe (vérifiés dans Oracle), « Mot de passe oublié ? », Quitter.
class LoginDialog : public QDialog
{
    Q_OBJECT
public:
    explicit LoginDialog(QWidget *parent = nullptr);
    SessionEmploye session() const { return session_; }     // valable après exec() == Accepted

private:
    void seConnecter();
    void motDePasseOublie();
    void creerCompte();
    bool choisirQuestionSecrete(const QString &id);

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    QLineEdit *leEmail_ = nullptr;
    QLineEdit *leMdp_ = nullptr;
    SessionEmploye session_;
    int echecs_ = 0;
};
