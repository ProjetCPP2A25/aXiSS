#pragma once
#include <QObject>
#include <QByteArray>
#include <QPair>
#include <QString>
#include <QVector>
#include <QSerialPort>

class QTimer;

// Communication avec l'Arduino Uno par le port série (USB), 9600 bauds.
// Cette classe ne connaît NI la base de données NI l'interface : elle sait seulement
//   - recevoir l'UID d'un badge  (Arduino -> Qt : « UID:A34F9C12 »)
//   - envoyer un texte ou une liste de véhicules à afficher sur l'écran LCD (Qt -> Arduino).
// La vérification dans Oracle est faite par les classes Employe, Vehicule et AccesLog
// (appelées par AXIS::traiterBadge).
class Arduino : public QObject
{
    Q_OBJECT
public:
    // Nombre maximal de véhicules envoyés à l'écran (même valeur que MAX_VEH dans AXIS_badge.ino)
    static constexpr int kMaxVehicules = 16;

    explicit Arduino(QObject *parent = nullptr);
    ~Arduino() override;

    bool ouvrir(QString *erreur = nullptr);   // cherche l'Arduino et ouvre le port (déjà ouvert : true)
    void fermer();
    bool estOuvert() const;
    QString nomPort() const;

    // Écran LCD 16x2 : de 1 à 4 lignes de 16 caractères maximum (2 lignes = 1 page ; 3 ou 4 lignes = 2 pages
    // affichées l'une après l'autre). Les accents sont retirés automatiquement (le LCD ne les gère pas).
    bool envoyerMessage(const QString &ligne1, const QString &ligne2 = QString(),
                        const QString &ligne3 = QString(), const QString &ligne4 = QString());

    // Liste des véhicules : chaque élément = (immatriculation, disponibilité).
    // Disponibilités reconnues : « Disponible », « En intervention », « En maintenance ».
    bool envoyerListeVehicules(const QString &prenom, const QVector<QPair<QString, QString>> &vehicules);

    bool effacerEcran();                      // l'Arduino revient à « Passez le badge »

    // Valide la forme d'un UID : 8 à 20 caractères hexadécimaux en majuscules
    static bool uidValide(const QString &uid);

signals:
    void uidRecu(const QString &uid);         // un badge valide vient d'être lu
    void connecte(const QString &port);
    void deconnecte();

private slots:
    void lireDonnees();
    void erreurPort(QSerialPort::SerialPortError erreur);
    void tenterConnexion();                   // reconnexion automatique (câble débranché puis rebranché)

private:
    QString choisirPort(QString *erreur) const;
    void traiterLigne(const QString &ligne);
    bool ecrire(const QString &ligne);

    QSerialPort *port_ = nullptr;
    QTimer *minuteur_ = nullptr;
    QByteArray tampon_;
};
