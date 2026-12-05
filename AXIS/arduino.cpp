#include "arduino.h"

#include <QDebug>
#include <QRegularExpression>
#include <QSerialPortInfo>
#include <QSettings>
#include <QTimer>

namespace {

const int kVitesse = 9600;          // doit être identique à Serial.begin() dans AXIS_badge.ino
const int kLargeurLcd = 16;

// Retire les accents et tout caractère que l'écran LCD ne sait pas afficher ; le « ; » est le séparateur du protocole
QString sansAccents(const QString &texte)
{
    const QString d = texte.normalized(QString::NormalizationForm_D);
    QString r;
    for (const QChar c : d) {
        if (c.category() == QChar::Mark_NonSpacing) continue;      // accent isolé
        const ushort u = c.unicode();
        if (c == QChar(';') || u < 32) r += ' ';
        else if (u < 127)              r += c;
        else if (u == 0x2019)          r += '\'';                   // apostrophe typographique
        else                           r += '?';
    }
    return r.simplified();
}

// Un champ du protocole : sans accents, 16 caractères maximum, jamais vide (l'Arduino saute les champs vides)
QString champ(const QString &texte)
{
    const QString t = sansAccents(texte).left(kLargeurLcd);
    return t.isEmpty() ? QStringLiteral(" ") : t;
}

// Code d'une disponibilité : D = Disponible, I = En intervention, M = En maintenance
QString codeDisponibilite(const QString &dispo)
{
    const QString s = sansAccents(dispo).toLower();
    if (s.startsWith("dispo")) return "D";
    if (s.contains("interv"))  return "I";
    if (s.contains("maint"))   return "M";
    return "?";
}

// Fabricants usuels des cartes Arduino Uno (officielle, clone CH340, FTDI, CP210x)
bool ressembleAArduino(const QSerialPortInfo &info)
{
    static const QList<quint16> fabricants = { 0x2341, 0x2A03, 0x1A86, 0x0403, 0x10C4 };
    if (info.hasVendorIdentifier() && fabricants.contains(info.vendorIdentifier()))
        return true;
    const QString d = info.description() + " " + info.manufacturer();
    return d.contains("Arduino", Qt::CaseInsensitive) || d.contains("CH340", Qt::CaseInsensitive);
}

} // namespace

Arduino::Arduino(QObject *parent)
    : QObject(parent)
    , port_(new QSerialPort(this))
    , minuteur_(new QTimer(this))
{
    connect(port_, &QSerialPort::readyRead, this, &Arduino::lireDonnees);
    connect(port_, &QSerialPort::errorOccurred, this, &Arduino::erreurPort);

    // Toutes les 3 secondes : si l'Arduino n'est pas connecté, on réessaie (sans aucun message d'erreur)
    connect(minuteur_, &QTimer::timeout, this, &Arduino::tenterConnexion);
    minuteur_->start(3000);
}

Arduino::~Arduino()
{
    fermer();
}

bool Arduino::uidValide(const QString &uid)
{
    static const QRegularExpression re("^[0-9A-F]{8,20}$");
    return re.match(uid).hasMatch();
}

QString Arduino::choisirPort(QString *erreur) const
{
    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    static QString dernierePresence;                       // diagnostic : n'écrit que si la liste des ports change
    QString presence;
    for (const QSerialPortInfo &p : ports)
        presence += QString("%1 (%2 / vendeur %3)  ").arg(p.portName(), p.description()).arg(p.vendorIdentifier(), 0, 16);
    if (presence != dernierePresence) {
        dernierePresence = presence;
        qDebug() << "[Arduino] ports serie detectes :" << (presence.isEmpty() ? QString("aucun") : presence);
    }

    // 1) port imposé dans les paramètres (QSettings, clé « arduino/port », ex. COM5)
    const QString voulu = QSettings().value("arduino/port").toString();
    if (!voulu.isEmpty()) {
        for (const QSerialPortInfo &p : ports)
            if (p.portName().compare(voulu, Qt::CaseInsensitive) == 0) return p.portName();
    }
    // 2) un port qui ressemble à un Arduino
    for (const QSerialPortInfo &p : ports)
        if (ressembleAArduino(p)) return p.portName();
    // 3) un seul port série sur le PC
    if (ports.size() == 1) return ports.first().portName();

    if (erreur) {
        if (ports.isEmpty()) {
            *erreur = "aucun port série détecté : branchez l'Arduino en USB.";
        } else {
            QStringList noms;
            for (const QSerialPortInfo &p : ports) noms << p.portName();
            *erreur = "plusieurs ports série (" + noms.join(", ") + ") : Arduino non reconnu.";
        }
    }
    return QString();
}

bool Arduino::ouvrir(QString *erreur)
{
    if (port_->isOpen()) return true;

    const QString nom = choisirPort(erreur);
    if (nom.isEmpty()) return false;

    port_->setPortName(nom);
    port_->setBaudRate(kVitesse);
    port_->setDataBits(QSerialPort::Data8);
    port_->setParity(QSerialPort::NoParity);
    port_->setStopBits(QSerialPort::OneStop);
    port_->setFlowControl(QSerialPort::NoFlowControl);

    if (!port_->open(QIODevice::ReadWrite)) {
        if (erreur)
            *erreur = QString("impossible d'ouvrir %1 (%2). Le Moniteur Série d'Arduino IDE est-il encore ouvert ?")
                          .arg(nom, port_->errorString());
        return false;
    }
    tampon_.clear();
    qDebug() << "[Arduino] port ouvert :" << nom;
    emit connecte(nom);
    return true;
}

void Arduino::fermer()
{
    if (!port_->isOpen()) return;
    port_->close();
    emit deconnecte();
}

bool Arduino::estOuvert() const { return port_->isOpen(); }
QString Arduino::nomPort() const { return port_->portName(); }

void Arduino::tenterConnexion()
{
    if (port_->isOpen()) return;
    QString erreur;
    if (!ouvrir(&erreur)) {
        static QString derniere;                           // diagnostic : un message identique n'est écrit qu'une fois
        if (erreur != derniere) {
            derniere = erreur;
            qDebug() << "[Arduino] connexion impossible :" << erreur;
        }
    }
}

void Arduino::erreurPort(QSerialPort::SerialPortError erreur)
{
    // Câble USB arraché : on ferme proprement ; le minuteur se chargera de reconnecter
    if (erreur == QSerialPort::ResourceError || erreur == QSerialPort::DeviceNotFoundError)
        fermer();
}

// ---------------------------------------------------------------- réception (Arduino -> Qt)
void Arduino::lireDonnees()
{
    tampon_.append(port_->readAll());

    int fin;
    while ((fin = tampon_.indexOf('\n')) >= 0) {
        const QString ligne = QString::fromLatin1(tampon_.left(fin)).trimmed();
        tampon_.remove(0, fin + 1);
        if (!ligne.isEmpty()) traiterLigne(ligne);
    }
    if (tampon_.size() > 512) tampon_.clear();     // données incohérentes : on repart de zéro
}

void Arduino::traiterLigne(const QString &ligne)
{
    qDebug() << "[Arduino] recu :" << ligne;
    if (!ligne.startsWith("UID:")) return;         // « PRET » et autres textes de démarrage sont ignorés
    const QString uid = ligne.mid(4).trimmed().toUpper();
    if (uidValide(uid)) emit uidRecu(uid);         // contrôle de saisie : UID mal formé = ignoré
}

// ---------------------------------------------------------------- envoi (Qt -> Arduino)
bool Arduino::ecrire(const QString &ligne)
{
    if (!port_->isOpen()) return false;
    qDebug() << "[Arduino] envoye :" << ligne;
    const QByteArray donnees = ligne.toLatin1() + '\n';
    return port_->write(donnees) == donnees.size();
}

bool Arduino::envoyerMessage(const QString &l1, const QString &l2, const QString &l3, const QString &l4)
{
    QString trame = "MSG;" + champ(l1) + ";" + champ(l2);
    if (!l3.isEmpty() || !l4.isEmpty())
        trame += ";" + champ(l3) + ";" + champ(l4);
    return ecrire(trame);
}

bool Arduino::envoyerListeVehicules(const QString &prenom, const QVector<QPair<QString, QString>> &vehicules)
{
    const int n = qMin<int>(vehicules.size(), kMaxVehicules);
    if (n == 0) return envoyerMessage("Bienvenue", prenom, "Aucun vehicule", "enregistre");

    bool ok = ecrire(QString("LST;%1;%2").arg(champ(prenom)).arg(n));
    for (int i = 0; i < n && ok; ++i)
        ok = ecrire("V;" + champ(vehicules[i].first) + ";" + codeDisponibilite(vehicules[i].second));
    return ok;
}

bool Arduino::effacerEcran()
{
    return ecrire("CLR");
}
