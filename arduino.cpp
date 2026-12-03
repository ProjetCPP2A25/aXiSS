#include "arduino.h"
#include <QSerialPortInfo>
#include <QTimer>

ArduinoStock::ArduinoStock(QObject *parent) : QObject(parent) {}

QString ArduinoStock::detecterPort()
{
    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &p : ports) {
        const quint16 vid = p.vendorIdentifier();
        const bool connu = p.hasVendorIdentifier()
                           && (vid == 0x2341 || vid == 0x2A03    // Arduino officiel
                               || vid == 0x1A86                  // clone CH340
                               || vid == 0x0403);                // FTDI
        if (connu || p.description().contains("Arduino", Qt::CaseInsensitive))
            return p.portName();
    }
    if (ports.size() == 1) return ports.first().portName();   // un seul port série : c'est l'Arduino
    return QString();
}


bool ArduinoStock::ouvrir(const QString &port, QString *erreur)
{
    fermer();
    serie_.setPortName(port);
    serie_.setBaudRate(QSerialPort::Baud9600);
    serie_.setDataBits(QSerialPort::Data8);
    serie_.setParity(QSerialPort::NoParity);
    serie_.setStopBits(QSerialPort::OneStop);
    serie_.setFlowControl(QSerialPort::NoFlowControl);
    if (!serie_.open(QIODevice::WriteOnly)) {
        if (erreur) *erreur = serie_.errorString();
        return false;
    }
    // L'Arduino se réinitialise quand le port s'ouvre : on envoie l'état après 2 secondes
    QTimer::singleShot(2000, this, [this] {
        pret_ = true;
        if (aEnvoyer_) envoyerEtat(etatEnAttente_);
    });
    return true;
}

void ArduinoStock::fermer()
{
    if (serie_.isOpen()) serie_.close();
    pret_ = false;
}

void ArduinoStock::envoyerEtat(bool critique)
{
    etatEnAttente_ = critique;
    aEnvoyer_ = true;
    if (!serie_.isOpen() || !pret_) return;
    serie_.write(critique ? "R" : "V");
    serie_.flush();
}
