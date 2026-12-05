// =====================================================================
// A.X.I.S - RedFlame Protection : lecteur de badge + ecran LCD (Arduino Uno)
//
// Materiel : RFID RC522, LCD 16x2 I2C, joystick (VRy + bouton).
// Bibliotheques (Sketch > Include Library > Manage Libraries) :
//   - "MFRC522"            de GithubCommunity
//   - "LiquidCrystal I2C"  de Frank de Brabander
//
// Dialogue avec l'application Qt (port serie, 9600 bauds, une commande par ligne) :
//   Arduino -> Qt :  UID:A34F9C12            (badge lu)
//   Qt -> Arduino :  MSG;ligne1;ligne2[;ligne3;ligne4]   texte (2 lignes = 1 page, 4 lignes = 2 pages)
//                    LST;Prenom;N            annonce N vehicules (N <= MAX_VEH), suivis de N lignes :
//                    V;immatriculation;D     D = Disponible, I = En intervention, M = En maintenance
//                    CLR                     retour a l'ecran d'attente
//
// Test sans Qt : Serial Monitor, « Nouvelle ligne » (Newline) en bas a droite, puis taper par exemple
//   MSG;Bonjour;Test        ou        LST;Karim;2   puis   V;123 TUN 4567;D   puis   V;45 TUN 890;M
// =====================================================================
#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ---------------------------- branchements et reglages ----------------------------
const byte PIN_SS     = 10;     // RC522 : SDA
const byte PIN_RST    = 9;      // RC522 : RST
const byte PIN_JOY_Y  = A1;     // joystick : VRy
const byte PIN_JOY_SW = A2;     // joystick : bouton SW
const byte ADRESSE_LCD = 0x27;  // si l'ecran reste vide, essayer 0x3F
const bool INVERSER_JOYSTICK = false;   // true si « haut » et « bas » sont inverses
const byte MAX_VEH = 16;        // meme valeur que Arduino::kMaxVehicules dans arduino.h

MFRC522 lecteur(PIN_SS, PIN_RST);
LiquidCrystal_I2C lcd(ADRESSE_LCD, 16, 2);

enum Etat : byte { ATTENTE_BADGE, ATTENTE_REPONSE, MESSAGE, RECEPTION_LISTE, ACCUEIL, LISTE };
Etat etat = ATTENTE_BADGE;
unsigned long tEtat = 0;        // moment du dernier changement d'etat (ou de la derniere action)
unsigned long tJoystick = 0;

// ligne recue par le port serie
char ligneRecue[48];
byte nbCar = 0;
bool ignorerLigne = false;

// message (1 ou 2 pages de 2 lignes)
char msg[4][17];
byte nbPages = 1;
byte pageCourante = 0;

// liste des vehicules
char prenom[17];
char plaques[MAX_VEH][17];
char codes[MAX_VEH];
byte nbAttendus = 0, nbVeh = 0, indexVeh = 0;

// ---------------------------- ecran ----------------------------
void ecrireLigne(byte n, const char *t) {
  lcd.setCursor(0, n);
  byte i = 0;
  while (i < 16 && t[i] != '\0') { lcd.write(t[i]); i++; }
  while (i < 16) { lcd.write(' '); i++; }     // efface la fin de la ligne
}

void afficher(const char *l1, const char *l2) {
  ecrireLigne(0, l1);
  ecrireLigne(1, l2);
}

void changerEtat(Etat e) {
  etat = e;
  tEtat = millis();
}

void afficherAttente() {
  afficher("AXIS RedFlame", "Passez le badge");
  changerEtat(ATTENTE_BADGE);
}

// Message d'une page, genere par l'Arduino lui-meme (delais, erreurs)
void afficherMessage(const char *l1, const char *l2) {
  strncpy(msg[0], l1, 16); msg[0][16] = '\0';
  strncpy(msg[1], l2, 16); msg[1][16] = '\0';
  msg[2][0] = '\0'; msg[3][0] = '\0';
  nbPages = 1;
  pageCourante = 0;
  afficher(msg[0], msg[1]);
  changerEtat(MESSAGE);
}

const char *texteEtat(char code) {
  switch (code) {
    case 'D': return "Disponible";
    case 'M': return "En maintenance";
    case 'I': return "En intervention";
    default:  return "Etat inconnu";
  }
}

void afficherVehicule() {
  afficher(plaques[indexVeh], texteEtat(codes[indexVeh]));
}

void copier(char *dest, const char *src) {
  strncpy(dest, src ? src : "", 16);
  dest[16] = '\0';
}

// ---------------------------- commandes recues de Qt ----------------------------
void traiterLigne(char *l) {
  char *cmd = strtok(l, ";");
  if (cmd == NULL) return;

  if (strcmp(cmd, "MSG") == 0) {
    byte n = 0;
    char *p;
    while (n < 4 && (p = strtok(NULL, ";")) != NULL) { copier(msg[n], p); n++; }
    for (byte i = n; i < 4; i++) msg[i][0] = '\0';
    nbPages = (n + 1) / 2;
    if (nbPages == 0) nbPages = 1;
    pageCourante = 0;
    afficher(msg[0], msg[1]);
    changerEtat(MESSAGE);
  }
  else if (strcmp(cmd, "LST") == 0) {
    copier(prenom, strtok(NULL, ";"));
    char *p = strtok(NULL, ";");
    int n = p ? atoi(p) : 0;
    if (n <= 0) { afficherMessage("Aucun vehicule", "enregistre"); return; }
    nbAttendus = (n > MAX_VEH) ? MAX_VEH : n;
    nbVeh = 0;
    changerEtat(RECEPTION_LISTE);
  }
  else if (strcmp(cmd, "V") == 0 && etat == RECEPTION_LISTE) {
    char *pl = strtok(NULL, ";");
    char *co = strtok(NULL, ";");
    copier(plaques[nbVeh], pl);
    codes[nbVeh] = co ? co[0] : '?';
    nbVeh++;
    tEtat = millis();
    if (nbVeh >= nbAttendus) {        // toute la liste est arrivee : accueil puis defilement
      afficher("Bienvenue", prenom);
      indexVeh = 0;
      changerEtat(ACCUEIL);
    }
  }
  else if (strcmp(cmd, "CLR") == 0) {
    afficherAttente();
  }
}

void lireSerie() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (!ignorerLigne && nbCar > 0) {
        ligneRecue[nbCar] = '\0';
        traiterLigne(ligneRecue);
      }
      nbCar = 0;
      ignorerLigne = false;
    } else if (nbCar < sizeof(ligneRecue) - 1) {
      ligneRecue[nbCar++] = c;
    } else {
      ignorerLigne = true;            // ligne trop longue : ignoree jusqu'au prochain retour a la ligne
    }
  }
}

// ---------------------------- badge ----------------------------
void lireBadge() {
  if (etat == ATTENTE_REPONSE || etat == RECEPTION_LISTE) return;   // on attend la reponse de Qt
  if (!lecteur.PICC_IsNewCardPresent()) return;
  if (!lecteur.PICC_ReadCardSerial()) return;

  Serial.print(F("UID:"));
  for (byte i = 0; i < lecteur.uid.size; i++) {
    if (lecteur.uid.uidByte[i] < 0x10) Serial.print('0');
    Serial.print(lecteur.uid.uidByte[i], HEX);
  }
  Serial.println();

  lecteur.PICC_HaltA();
  lecteur.PCD_StopCrypto1();

  afficher("Verification...", "Patientez");
  changerEtat(ATTENTE_REPONSE);
}

// ---------------------------- joystick (defilement de la liste) ----------------------------
// UN mouvement du joystick = UN vehicule. Pour passer au suivant, il faut ramener le joystick au centre.
bool joyArme = true;            // vrai quand le joystick est revenu au centre (pret pour un nouveau mouvement)

void gererJoystick() {
  unsigned long maintenant = millis();

  if (digitalRead(PIN_JOY_SW) == LOW) {           // clic : retour a l'attente
    if (maintenant - tJoystick > 300) {
      tJoystick = maintenant;
      afficherAttente();
    }
    return;
  }

  int y = analogRead(PIN_JOY_Y);
  if (y > 420 && y < 600) { joyArme = true; return; }   // revenu au centre : pret pour le mouvement suivant
  if (!joyArme) return;                                  // encore incline apres un mouvement : on attend le centre

  bool suivant = (y > 750);
  bool precedent = (y < 270);
  if (INVERSER_JOYSTICK) { bool t = suivant; suivant = precedent; precedent = t; }

  if (suivant)        indexVeh = (indexVeh + 1) % nbVeh;
  else if (precedent) indexVeh = (indexVeh + nbVeh - 1) % nbVeh;
  else return;                                           // incline trop peu : on ignore

  joyArme = false;                                       // un seul vehicule par mouvement
  tEtat = maintenant;                                    // une action repousse le retour automatique a l'attente
  afficherVehicule();
}

// ---------------------------- delais ----------------------------
void gererDelais() {
  unsigned long dt = millis() - tEtat;
  switch (etat) {
    case ATTENTE_REPONSE:
      if (dt > 5000) afficherMessage("Pas de reponse", "Appli AXIS ?");
      break;
    case MESSAGE:
      if (nbPages == 2 && pageCourante == 0 && dt >= 3000) {
        pageCourante = 1;
        afficher(msg[2], msg[3]);
      } else if (dt >= (unsigned long)nbPages * 3000UL) {
        afficherAttente();
      }
      break;
    case RECEPTION_LISTE:
      if (dt > 3000) afficherMessage("Erreur liste", "Reessayez");
      break;
    case ACCUEIL:
      if (dt > 2000) { afficherVehicule(); changerEtat(LISTE); joyArme = true; }
      break;
    case LISTE:
      if (dt > 20000) afficherAttente();          // 20 s sans action : retour a l'attente
      break;
    default:
      break;
  }
}

// ---------------------------- programme ----------------------------
void setup() {
  Serial.begin(9600);
  SPI.begin();
  lecteur.PCD_Init();
  lcd.init();
  lcd.backlight();
  pinMode(PIN_JOY_SW, INPUT_PULLUP);

  afficher("AXIS RedFlame", "Demarrage...");
  delay(1000);
  Serial.println(F("PRET"));
  afficherAttente();
}

void loop() {
  lireSerie();
  lireBadge();
  if (etat == LISTE) gererJoystick();
  gererDelais();
}
