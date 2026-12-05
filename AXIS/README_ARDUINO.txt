ATELIER ARDUINO - badge RFID + ecran LCD (A.X.I.S - RedFlame Protection)

FICHIERS
- AXIS_badge/AXIS_badge.ino : code a envoyer dans l'Arduino Uno (Arduino IDE).
- arduino.h / arduino.cpp   : classe Arduino (port serie, QSerialPort) cote Qt.
- acceslog.h / acceslog.cpp : classe AccesLog (journal des passages, table ACCES_LOG).
- employe.h / employe.cpp   : Employe::trouverParBadge, definirBadge, modulesAutorises, uidValide.
- axis.h / axis.cpp         : AXIS::initialiserArduino et AXIS::traiterBadge (section « ATELIER ARDUINO »).
- sql/5_badge_acces.sql     : colonne EMPLOYE.BADGE_UID + table ACCES_LOG (a executer UNE fois, F5).
- AXIS.pro                  : QT += serialport (module « Qt Serial Port » a installer avec Qt Maintenance Tool).

BRANCHEMENTS
- RC522 : 3.3V, GND, SCK=D13, MISO=D12, MOSI=D11, SDA(SS)=D10, RST=D9, IRQ non branche.
- LCD I2C : VCC=5V, GND, SDA=A4, SCL=A5 (adresse 0x27, sinon 0x3F).
- Joystick : +5V, GND, VRy=A1, SW=A2.

ORDRE DE MISE EN ROUTE
1. Oracle : executer sql/5_badge_acces.sql (F5) dans SQL Developer.
2. Arduino IDE : bibliotheques « MFRC522 » et « LiquidCrystal I2C », puis envoyer AXIS_badge.ino (carte Arduino Uno).
3. FERMER Arduino IDE / Moniteur Serie (un seul programme peut utiliser le port COM).
4. Qt : compiler (marteau), lancer, se connecter. La barre d'etat affiche « Arduino connecte sur COMx ».
5. Associer chaque badge : lire l'UID (onglet Application, filtre « UID »), puis dans SQL Developer :
     UPDATE EMPLOYE SET BADGE_UID = 'UID_EN_MAJUSCULES' WHERE LOWER(PRENOM) = 'prenom';
     COMMIT;

COMPORTEMENT
- Badge inconnu            : « Badge inconnu / Acces refuse » (passage REFUSE dans ACCES_LOG).
- Poste avec acces Vehicules (Chef de caserne, Administrateur, Technicien) : liste des vehicules et leur disponibilite,
  a faire defiler avec le joystick (un mouvement = un vehicule, clic = retour a l'attente).
- Autre poste              : « Bonjour Prenom », puis « Acces vehicules non autorise ».
- Application AXIS ouverte ET connectee (menu principal affiche) obligatoire.
