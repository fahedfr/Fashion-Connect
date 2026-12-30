// =====================================================
// Pointage des employes par badge RFID + application Qt (module Employes)
//   IN  : l'employe passe son badge devant le RC522  -> envoi a Qt :  UID:A34F129B
//   OUT : reponse de Qt, affichee sur l'ecran LCD 16x2 :
//        OK;Prenom Nom    -> "Bienvenue"      (arrivee enregistree)
//        BYE;Prenom Nom   -> "Au revoir"      (depart enregistre)
//        DEJA;Prenom Nom  -> "Deja pointe"
//        NO               -> "Badge inconnu"  (+ LED allumee)
//        ERR              -> "Erreur base"    (+ LED allumee)
//   Au demarrage (et quand Qt envoie QUI) : RFID:PRET  (Qt reconnait ainsi le lecteur)
//   Sans reponse de Qt en 3 s : "Application fermee"
//
// Bibliotheques : MFRC522 (GithubCommunity), LiquidCrystal (deja dans l'IDE)
// =====================================================
#include <SPI.h>
#include <MFRC522.h>
#include <LiquidCrystal.h>

// ---------------- Branchements ----------------
// RC522 : SDA -> 10, SCK -> 13, MOSI -> 11, MISO -> 12, RST -> 9, 3.3V -> 3.3V, GND -> GND
const int RFID_SS  = 10;
const int RFID_RST = 9;
// LCD 16x2 : RS -> 7, E -> 6, D4 -> 3, D5 -> 2, D6 -> 5, D7 -> 4, RW + V0 -> GND
LiquidCrystal lcd(7, 6, 3, 2, 5, 4);   // RS, E, D4, D5, D6, D7
// LED : D8 -> 220 Ohm -> LED -> GND
const int LED_PIN = 8;

const unsigned long DUREE_MESSAGE = 3000;   // message affiche 3 s, puis retour a l'accueil
const unsigned long ATTENTE_QT    = 3000;   // pas de reponse de Qt apres 3 s : application fermee

MFRC522 rfid(RFID_SS, RFID_RST);
String recu = "";                    // ligne en cours de reception (depuis Qt)
unsigned long finMessage = 0;        // 0 = ecran d'accueil affiche
unsigned long attenteReponse = 0;    // 0 = aucune reponse attendue

void afficher(const String &ligne1, const String &ligne2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(ligne1.substring(0, 16));
  lcd.setCursor(0, 1);
  lcd.print(ligne2.substring(0, 16));
}

void accueil() {
  digitalWrite(LED_PIN, LOW);
  afficher("Dar el San3aa", "Passez le badge");
  finMessage = 0;
}

void message(const String &ligne1, const String &ligne2, bool led) {
  afficher(ligne1, ligne2);
  digitalWrite(LED_PIN, led ? HIGH : LOW);
  finMessage = millis();
}

// ---------------- OUT : reponse de Qt ----------------
void traiterReponse(const String &m) {
  attenteReponse = 0;
  String nom = "";
  int pv = m.indexOf(';');
  if (pv >= 0) nom = m.substring(pv + 1);

  if (m == "QUI")                 Serial.println("RFID:PRET");
  else if (m.startsWith("OK;"))   message("Bienvenue", nom, false);
  else if (m.startsWith("BYE;"))  message("Au revoir", nom, false);
  else if (m.startsWith("DEJA;")) message("Deja pointe", nom, false);
  else if (m == "NO")             message("Badge inconnu", "Acces refuse", true);
  else if (m == "ERR")            message("Erreur base", "Reessayez", true);
}

void setup() {
  Serial.begin(9600);
  SPI.begin();
  rfid.PCD_Init();
  lcd.begin(16, 2);
  pinMode(LED_PIN, OUTPUT);
  accueil();
  // Test du lecteur : un RC522 bien branche repond 0x91 ou 0x92 (0x00 ou 0xFF = fils SPI / 3.3V a verifier)
  byte v = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  Serial.print("RC522 version 0x");
  Serial.println(v, HEX);
  if (v == 0x00 || v == 0xFF) {
    Serial.println("RC522 ABSENT : verifier SDA 10, SCK 13, MOSI 11, MISO 12, RST 9, 3.3V, GND");
    message("Lecteur RFID", "absent: fils ?", true);
    finMessage = 0;                       // le message reste affiche
  }
  Serial.println("RFID:PRET");
}

void loop() {
  // ---------------- IN : lecture du badge ----------------
  if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
    Serial.print("UID:");
    for (byte i = 0; i < rfid.uid.size; i++) {
      if (rfid.uid.uidByte[i] < 0x10) Serial.print("0");
      Serial.print(rfid.uid.uidByte[i], HEX);
    }
    Serial.println();
    rfid.PICC_HaltA();
    message("Lecture...", "", false);
    attenteReponse = millis();
    delay(1000);   // evite de lire le meme badge plusieurs fois
  }

  // ---------------- OUT : lignes envoyees par Qt ----------------
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      recu.trim();
      if (recu.length() > 0) traiterReponse(recu);
      recu = "";
    } else if (c != '\r' && recu.length() < 40) {
      recu += c;
    }
  }

  if (attenteReponse != 0 && millis() - attenteReponse > ATTENTE_QT) {
    attenteReponse = 0;
    message("Application", "fermee", true);
  }
  if (finMessage != 0 && millis() - finMessage > DUREE_MESSAGE)
    accueil();
}
