// =====================================================
// Entree en stock + application Qt (modules Produits et Commandes)
//   1. l'etiquette passe devant le capteur  -> couleur retenue 15 s
//   2. la piece est posee sur la balance    -> envoi a Qt :  ART:VERT;P:248
//   3. reponse de Qt :
//        OK;Nom;3/12   -> bip court + "Produit ajoute avec succes"
//        PACK;Nom;7    -> 2 bips + "Pack complet ajoute au stock"
//        ERR;ART / ERR;POIDS -> gros bip grave + "Erreur"
//   Sans reponse de Qt (application fermee) : verification locale (ROUGE 500 g, autres 250 g, +/- 25 %)
// Au demarrage : bip + "Bonjour. Le systeme est pret."
// =====================================================
#include <Wire.h>
#include <Adafruit_TCS34725.h>
#include <HX711.h>
#include <SoftwareSerial.h>
#include <DFRobotDFPlayerMini.h>

// ---------------- Branchements ----------------
const int HX_DT      = 3;
const int HX_SCK     = 2;     // D2 (D4 est occupe)
const int PIN_BUZZER = 9;
const int LED_VERTE  = 6;     // D6 -> 220 Ohm -> LED verte -> GND
const int LED_ROUGE  = 7;     // D7 -> 220 Ohm -> LED rouge -> GND
const unsigned long DUREE_LED = 3000;
SoftwareSerial lienMp3(10, 11);   // D10 <- TX module, D11 -> RX module (1 kOhm)

// ---------------- Etiquettes (R, G, B normalises) ----------------
struct Etiquette { const char* nom; float r, g, b; float poids; };   // poids d'une piece (g)
Etiquette etiquettes[] = {
  //  nom      R    G    B   poids      (nouvelles etiquettes mates, mesurees le 05/12 a 18:15)
  {"ROUGE",  135,  69,  53, 500},   // C 1100..1300
  {"BLEU",    48, 100, 106, 250},   // C 3500..5000 (bord : 32/108/104)
  {"VERT",    63, 112,  75, 250},   // C 1500..4300
  {"JAUNE",   90, 102,  57, 250},   // C 1400..4400 (bord : 73/108/60)
};
const int NB_ETIQUETTES = sizeof(etiquettes) / sizeof(etiquettes[0]);
const float DISTANCE_MAX = 400;          // au-dela : couleur inconnue (ecart mesure <= 330)
const uint16_t SEUIL_PRESENCE = 600;     // vide = C 287 (ombre : moins) ; etiquettes : C >= 1100
const bool DEBUG_COULEUR = false;       // ecrit chaque lecture non vide (reglage des etiquettes)

// ---------------- Verification locale (si Qt ne repond pas) ----------------
// le poids de chaque piece est dans etiquettes[] (ROUGE 500 g, BLEU 250 g...)
const float TOLERANCE   = 0.25;
const unsigned long ATTENTE_QT = 2500;   // ms

// ---------------- Balance ----------------
HX711 balance;
const float FACTEUR_CALIBRATION = -412.7;   // mesure avec la bobine de 250 g
const float SEUIL_AJOUT = 100.0;            // +100 g = quelque chose a ete pose
float poidsRef = 0;

// ---------------- Capteur couleur ----------------
Adafruit_TCS34725 capteurCouleur(TCS34725_INTEGRATIONTIME_50MS, TCS34725_GAIN_4X);
int derniereCouleur = -1;                // -1 = rien vu, -2 = inconnue, 0.. = etiquette
unsigned long momentCouleur = 0;
const unsigned long DUREE_MEMOIRE = 15000;
int candidat = -1, nbStable = 0;
float mesR, mesG, mesB; uint16_t mesC;   // derniere mesure (pour calibrer ROUGE / NOIR)

// ---------------- Lecteur MP3 ----------------
DFRobotDFPlayerMini lecteur;
const int VOLUME = 22;
const int DOSSIER = 1;
const int SON_PRET = 1, SON_ERREUR = 2, SON_PRODUIT = 3, SON_PACK = 4;
bool lecteurOK = false;

// ================= Fonctions =================
void bip(int frequence, int duree) {
  tone(PIN_BUZZER, frequence, duree);
  delay(duree + 40);
}

void jouer(int fichier) {
  if (lecteurOK) lecteur.playFolder(DOSSIER, fichier);
}

// LED : verte = bon article, rouge = erreur ; elle reste allumee 3 s
unsigned long finLed = 0;
void allumer(int pin) {
  digitalWrite(LED_VERTE, pin == LED_VERTE ? HIGH : LOW);
  digitalWrite(LED_ROUGE, pin == LED_ROUGE ? HIGH : LOW);
  finLed = millis() + DUREE_LED;
}
void eteindreLedsSiFini() {
  if (finLed && (long)(millis() - finLed) >= 0) {
    digitalWrite(LED_VERTE, LOW);
    digitalWrite(LED_ROUGE, LOW);
    finLed = 0;
  }
}

void annoncerOK()   { allumer(LED_VERTE); bip(2000, 120); jouer(SON_PRODUIT); }
void annoncerPack() { allumer(LED_VERTE); bip(2000, 120); bip(2500, 160); jouer(SON_PACK); }
void annoncerErreur() {
  allumer(LED_ROUGE);
  for (int i = 0; i < 3; i++) bip(300, 250);
  bip(200, 700);
  jouer(SON_ERREUR);
}

const char* nomCouleur(int i) {
  if (i == -1) return "AUCUNE";
  if (i == -2) return "INCONNUE";
  return etiquettes[i].nom;
}

int lireCouleur() {
  uint16_t r, g, b, c;
  capteurCouleur.getRawData(&r, &g, &b, &c);
  float rn = c ? (float)r / c * 255 : 0, gn = c ? (float)g / c * 255 : 0, bn = c ? (float)b / c * 255 : 0;
  mesR = rn; mesG = gn; mesB = bn; mesC = c;
  if (c < SEUIL_PRESENCE) return -1;                   // rien devant (ou ombre de la main)
  // etiquette : la couleur enregistree la plus proche
  float meilleure = 1e9; int idx = -1;
  for (int i = 0; i < NB_ETIQUETTES; i++) {
    float d = sq(rn - etiquettes[i].r) + sq(gn - etiquettes[i].g) + sq(bn - etiquettes[i].b);
    if (d < meilleure) { meilleure = d; idx = i; }
  }
  if (meilleure > DISTANCE_MAX) return -2;             // teinte trop loin : couleur inconnue
  return idx;
}

void surveillerCouleur() {
  int c = lireCouleur();
  if (DEBUG_COULEUR && (c != -1 || mesC < 200)) {
    Serial.print("  lu "); Serial.print(nomCouleur(c));
    Serial.print(" R "); Serial.print(mesR, 0); Serial.print(" G "); Serial.print(mesG, 0);
    Serial.print(" B "); Serial.print(mesB, 0); Serial.print(" C "); Serial.println(mesC);
  }
  if (c == -1) { candidat = -1; nbStable = 0; return; }
  if (c == candidat) nbStable++; else { candidat = c; nbStable = 1; }
  if (nbStable == 3) {
    derniereCouleur = c;
    momentCouleur = millis();
    Serial.print("Etiquette vue : "); Serial.print(nomCouleur(c));
    Serial.print("  (R "); Serial.print(mesR, 0); Serial.print(" G "); Serial.print(mesG, 0);
    Serial.print(" B "); Serial.print(mesB, 0); Serial.print(" C "); Serial.print(mesC);
    Serial.println(")");
  } else if (nbStable > 3 && c == derniereCouleur) {
    momentCouleur = millis();
  }
}

// Attend la reponse de Qt : 'O' (OK), 'P' (PACK), 'E' (ERR) ou 0 (pas de reponse)
char attendreQt() {
  unsigned long debut = millis();
  String ligne = "";
  while (millis() - debut < ATTENTE_QT) {
    while (Serial.available()) {
      char ch = Serial.read();
      if (ch == '\n' || ch == '\r') {
        ligne.trim();
        if (ligne.startsWith("OK;"))   return 'O';
        if (ligne.startsWith("PACK;")) return 'P';
        if (ligne.startsWith("ERR;"))  return 'E';
        ligne = "";
      } else {
        ligne += ch;
      }
    }
  }
  return 0;
}

bool balanceMuette = false;
void verifierDepot() {
  // HX711 debranche (fil SCK / DT) : il renvoie -1 et ferait croire a un depot de ~2000 g
  if (!balance.wait_ready_timeout(200) || balance.read() == -1) {
    if (!balanceMuette) Serial.println("[ERR] balance muette : verifier les fils du HX711 (SCK D2, DT D3)");
    balanceMuette = true;
    return;
  }
  if (balanceMuette) { Serial.println("Balance revenue"); balanceMuette = false; }
  float poids = balance.get_units(5);
  if (poids - poidsRef > SEUIL_AJOUT) {
    // attendre que le poids ne bouge plus (2 mesures a moins de 15 g, max 4 s)
    unsigned long debut = millis();
    float p1 = balance.get_units(10);
    delay(400);
    poids = balance.get_units(10);
    while (fabs(poids - p1) > 15 && millis() - debut < 4000) {
      p1 = poids;
      delay(400);
      poids = balance.get_units(10);
    }
    float ajoute = poids - poidsRef;
    if (ajoute > SEUIL_AJOUT) {
      int couleur = -1;
      if (derniereCouleur != -1 && millis() - momentCouleur < DUREE_MEMOIRE) couleur = derniereCouleur;

      while (Serial.available()) Serial.read();        // vide les vieilles reponses
      Serial.print("ART:"); Serial.print(nomCouleur(couleur));
      Serial.print(";P:"); Serial.println(ajoute, 0);  // -> application Qt

      char rep = attendreQt();
      if (rep == 'O')      { Serial.println(">>> Qt : OK");   annoncerOK(); }
      else if (rep == 'P') { Serial.println(">>> Qt : PACK"); annoncerPack(); }
      else if (rep == 'E') { Serial.println(">>> Qt : ERREUR"); annoncerErreur(); }
      else {
        // pas de Qt : verification locale
        bool ok = couleur >= 0 && fabs(ajoute - etiquettes[couleur].poids) <= etiquettes[couleur].poids * TOLERANCE;
        Serial.println(ok ? ">>> (sans Qt) OK" : ">>> (sans Qt) ERREUR");
        if (ok) annoncerOK(); else annoncerErreur();
      }
      poidsRef = poids;
      derniereCouleur = -1;
      momentCouleur = 0;
    }
  } else if (poidsRef - poids > SEUIL_AJOUT) {
    poidsRef = poids;
    Serial.println("Panier vide, pret.");
  }
}

// ================= Setup =================
void setup() {
  Serial.begin(9600);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(LED_VERTE, OUTPUT);
  pinMode(LED_ROUGE, OUTPUT);
  digitalWrite(LED_VERTE, HIGH); digitalWrite(LED_ROUGE, HIGH);   // test des 2 LED au demarrage
  delay(400);
  digitalWrite(LED_VERTE, LOW);  digitalWrite(LED_ROUGE, LOW);
  Serial.println();
  Serial.println("===== ENTREE EN STOCK (Qt) =====");

  balance.begin(HX_DT, HX_SCK);
  balance.set_scale(FACTEUR_CALIBRATION);
  balance.tare(10);                                // panier vide au demarrage !
  poidsRef = 0;

  if (!capteurCouleur.begin()) Serial.println("[ERR] capteur couleur non trouve");

  lienMp3.begin(9600);
  lecteurOK = lecteur.begin(lienMp3);
  if (lecteurOK) {
    lecteur.volume(VOLUME);
    bip(2000, 80);
    jouer(SON_PRET);
    Serial.println("Pret : passe l'etiquette puis pose l'article.");
  } else {
    Serial.println("[ERR] lecteur MP3 non trouve");
    bip(300, 1000);
  }
}

// ================= Loop =================
unsigned long dernierCouleur = 0, dernierPoids = 0;

// Ordres envoyes par Qt : "TARE" = zero de la balance (plateau vide), a la connexion
String commande = "";
void lireCommandes() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      commande.trim();
      if (commande == "TARE") {
        balance.tare(10);
        poidsRef = 0;
        derniereCouleur = -1;
        if (!balance.wait_ready_timeout(300) || balance.read() == -1) {
          balanceMuette = true;
          Serial.println("[ERR] balance muette : verifier les fils du HX711 (SCK D2, DT D3)");
        } else {
          Serial.println("Tare faite (plateau vide)");
        }
      }
      commande = "";
    } else if (commande.length() < 20) {
      commande += ch;
    }
  }
}

void loop() {
  lireCommandes();
  eteindreLedsSiFini();
  if (millis() - dernierCouleur > 150) { surveillerCouleur(); dernierCouleur = millis(); }
  if (millis() - dernierPoids  > 300) { verifierDepot();     dernierPoids  = millis(); }
}
