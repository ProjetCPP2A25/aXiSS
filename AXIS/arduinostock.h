#pragma once
#include <QObject>
#include <QSerialPort>
#include <QString>

// Scénario Arduino « stock » (sens Qt -> Arduino), port série USB 9600 bauds.
// Qt envoie un seul caractère : 'R' (stock critique : LED rouge + buzzer)
//                               'V' (stock suffisant : LED verte)
// Cette classe est distincte de la classe Arduino (badge RFID + LCD) du reste du projet.
class ArduinoStock : public QObject
{
public:
    explicit ArduinoStock(QObject *parent = nullptr);

    // Premier port qui ressemble à un Arduino, en ignorant le port « exclure » (déjà pris par l'Arduino badge)
    static QString detecterPort(const QString &exclure = QString());
    bool ouvrir(const QString &port, QString *erreur = nullptr);
    void fermer();
    bool estOuvert() const { return serie_.isOpen(); }
    QString nomPort() const { return serie_.portName(); }
    void envoyerEtat(bool critique);                            // true -> 'R', false -> 'V'

private:
    QSerialPort serie_;
    bool pret_ = false;            // l'Arduino redémarre à l'ouverture du port : on attend 2 s
    bool aEnvoyer_ = false;
    bool etatEnAttente_ = false;
};
