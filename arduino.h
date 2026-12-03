#pragma once
#include <QObject>
#include <QSerialPort>
#include <QString>

// Liaison Qt -> Arduino (communication série USB, 9600 bauds).
// Qt envoie un seul caractère : 'R' (stock critique : LED rouge + buzzer)
//                               'V' (stock suffisant : LED verte)
class ArduinoStock : public QObject
{
public:
    explicit ArduinoStock(QObject *parent = nullptr);

    static QString detecterPort();                              // premier port qui ressemble à un Arduino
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
