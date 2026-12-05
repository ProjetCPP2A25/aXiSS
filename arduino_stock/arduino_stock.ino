// Scénario Arduino (Qt -> Arduino) : état du stock envoyé par l'application Qt.
//   'R' = au moins un matériel sous le seuil : LED rouge + 3 bips
//   'V' = stock suffisant                    : LED verte
const int LED_VERTE = 8;
const int LED_ROUGE = 9;
const int BUZZER    = 10;

void etatOk() {
  digitalWrite(LED_VERTE, HIGH);
  digitalWrite(LED_ROUGE, LOW);
  digitalWrite(BUZZER, LOW);
}

void etatCritique() {
  digitalWrite(LED_VERTE, LOW);
  digitalWrite(LED_ROUGE, HIGH);
  for (int i = 0; i < 7; i++) {   // 7 bips
    digitalWrite(BUZZER, HIGH); delay(200);
    digitalWrite(BUZZER, LOW);  delay(150);
  }

}

void setup() {
  pinMode(LED_VERTE, OUTPUT);
  pinMode(LED_ROUGE, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  Serial.begin(9600);
  etatOk();
}

void loop() {
  if (Serial.available() > 0) {
    char c = Serial.read();
    if (c == 'R') etatCritique();
    else if (c == 'V') etatOk();
  }
}
