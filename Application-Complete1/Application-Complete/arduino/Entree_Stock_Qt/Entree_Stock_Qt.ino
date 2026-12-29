// =====================================================
// Entree en stock + application Qt (modules Produits et Commandes)
// SMART BOX : on pose l'article dans la boite, c'est tout.
//   1. le poids monte -> la couleur de l'etiquette et le poids sont lus EN MEME TEMPS
//   2. poids stable (3 mesures, 0,3 s) + couleur vue 2 fois -> envoi a Qt :  ART:VERT;P:248
//   3. reponse de Qt :
//        OK;Nom;3/12   -> bip court + "Produit ajoute avec succes"
//        PACK;Nom;7    -> 2 bips + "Pack complet ajoute au stock"
//        ERR;ART / ERR;POIDS -> gros bip grave + "Erreur"
//   Sans reponse de Qt (application fermee) : verification locale (ROUGE 500 g, autres 250 g, +/- 25 %)
// Au demarrage : bip + "Bonjour. Le systeme est pret."
//
// Reglage depuis l'application (fenetre Balance), garde dans l'EEPROM (reste apres une coupure) :
//   APPRENDRE:ROUGE (BLEU, VERT, JAUNE) -> APPRIS:ROUGE;R;G;B;C   ou  ECHEC:ROUGE;raison
//   APPRENDRE:BOITE  : couleur de la boite, a IGNORER (ce n'est pas une etiquette)
//   CALIBRER:500     : zero, puis POSER:500, puis CALIBRE:500;facteur  ou  ECHEC:POIDS;raison
//   PESER:1 / PESER:0 : pesee en direct (PESEE:248 toutes les 0,5 s), rien n'est compte en stock
//   OUBLIER:VERT     : efface une seule couleur (puis redemarrer la carte)
//   OUBLIER          : efface tous ces reglages (puis redemarrer la carte)
//   LISTE            -> ETIQUETTES:ROUGE,VERT,BOITE,POIDS (ce qui est deja regle)
// =====================================================
#include <Wire.h>
#include <EEPROM.h>
#include <avr/wdt.h>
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

// ---------------- Reglages appris (EEPROM) ----------------
const int BOITE = NB_ETIQUETTES;         // derniere case : la boite, jamais une etiquette
// ok = 2 : r, g, b = lumiere ajoutee par l'etiquette (mesure - boite vide) ; ok = 1 : ancienne capture (teinte + c)
struct Appris { byte ok; float r, g, b; uint16_t c; };
struct Reglages { uint16_t marque; Appris couleurs[BOITE + 1]; float facteur; } reglages;
const uint16_t MARQUE = 0xD5A3;
const uint16_t MARQUE_COURTE = 0xD5A2;   // captures faites avec l'ancien reglage du capteur (5 cm)
const int ADRESSE = 800;                 // loin du debut : ne touche pas aux donnees d'un autre programme
// ---------------- Verification locale (si Qt ne repond pas) ----------------
// le poids de chaque piece est dans etiquettes[] (ROUGE 500 g, BLEU 250 g...)
const float TOLERANCE   = 0.25;
const unsigned long ATTENTE_QT = 2500;   // ms

// ---------------- Balance ----------------
HX711 balance;
const float FACTEUR_CALIBRATION = -412.7;   // mesure avec la bobine de 250 g
const float SEUIL_AJOUT = 10.0;             // +10 g = un article a ete pose ; en dessous = derive du zero

// ---------------- Capteur couleur ----------------
// 101 ms et gain 16 : 8 fois plus sensible qu'avant, pour lire une etiquette a 9 cm
Adafruit_TCS34725 capteurCouleur(TCS34725_INTEGRATIONTIME_101MS, TCS34725_GAIN_16X);
struct Fond { bool ok; float r, g, b, c; } fond = {false, 0, 0, 0, 0};   // la boite vide (valeurs brutes)
float brR, brG, brB, brC;                // derniere mesure brute
float bruit = 40;                        // de combien la lumiere de la piece bouge toute seule, boite vide
bool capteurEbloui = false, capteurOK = false;
bool depotEnCours = false;
float poidsRef = 0;
int derniereCouleur = -1;                // -1 = rien vu, -2 = inconnue, 0.. = etiquette
unsigned long momentCouleur = 0;
const unsigned long DUREE_MEMOIRE = 3000;   // etiquette vue juste avant que l'article touche le fond
int couleurDepot = -1, lecturesDepot = 0;   // vu depuis que l'article est pose
int candidat = -1, nbStable = 0;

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
  lecteur.playFolder(DOSSIER, fichier);   // envoye meme si le module n'a pas repondu au demarrage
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
  bip(300, 150);
  bip(200, 350);                                       // court : l'article suivant n'attend pas
  jouer(SON_ERREUR);
}

const char* nomCouleur(int i) {
  if (i == -1) return "AUCUNE";
  if (i == -2) return "INCONNUE";
  if (i == BOITE) return "BOITE";
  return etiquettes[i].nom;
}

// attendre = false : prend la derniere mesure du capteur sans bloquer la balance
void lireBrut(bool attendre) {
  if (attendre) { delay(105); wdt_reset(); }
  brC = capteurCouleur.read16(TCS34725_CDATAL);
  brR = capteurCouleur.read16(TCS34725_RDATAL);
  brG = capteurCouleur.read16(TCS34725_GDATAL);
  brB = capteurCouleur.read16(TCS34725_BDATAL);
  capteurEbloui = brC >= 42000;
}

// Lumiere ajoutee par l'etiquette i quand elle est devant le capteur
void lumiereApprise(int i, float &x, float &y, float &z) {
  const Appris &a = reglages.couleurs[i];
  float k = a.ok == 2 ? 1 : a.c / 255.0;
  x = a.r * k; y = a.g * k; z = a.b * k;
  if (a.ok != 2) { x -= fond.r; y -= fond.g; z -= fond.b; }
}

// Ressemblance entre deux changements de lumiere : 1 = meme couleur, que ce soit de pres ou de loin
float ressemblance(float x, float y, float z, int i) {
  float a, b, c;
  lumiereApprise(i, a, b, c);
  float n = sqrt(sq(x) + sq(y) + sq(z)) * sqrt(sq(a) + sq(b) + sq(c));
  return n > 0 ? (x * a + y * b + z * c) / n : 0;
}

// Ce qui a change depuis la boite vide. part = changement minimal (fraction de la lumiere de la boite vide)
// -1 = rien de nouveau, -2 = couleur inconnue, sinon l'etiquette
int classer(float part, float certitude = 1.2) {
  if (!fond.ok) return -1;
  float x = brR - fond.r, y = brG - fond.g, z = brB - fond.b;
  float n = sqrt(sq(x) + sq(y) + sq(z));
  if (n < max(1.5 * bruit, max(25.0, part * fond.c))) return -1;
  float premier = -1, second = -1; int idx = -2;
  for (int i = 0; i < NB_ETIQUETTES; i++) {
    if (!reglages.couleurs[i].ok) continue;
    float v = ressemblance(x, y, z, i);
    if (v > premier) { second = premier; premier = v; idx = i; }
    else if (v > second) second = v;
  }
  // l'ecart entre les deux meilleures couleurs doit depasser l'erreur due a la lumiere de la piece
  if (premier < 0.90) return -2;
  float ecart = acos(constrain(second, -1.0, 1.0)) - acos(constrain(premier, -1.0, 1.0));
  return ecart >= max(0.08, certitude * bruit / n) ? idx : -2;
}

// Si l'Arduino a redemarre au milieu d'une lecture, le capteur garde la ligne : 9 coups d'horloge la liberent
bool demarrerCapteur() {
  Wire.end();
  pinMode(A4, INPUT_PULLUP);
  for (int i = 0; i < 9; i++) {
    pinMode(A5, OUTPUT); digitalWrite(A5, LOW); delayMicroseconds(10);
    pinMode(A5, INPUT_PULLUP); delayMicroseconds(10);
  }
  for (int essai = 0; essai < 3 && !capteurOK; essai++) {
    capteurOK = capteurCouleur.begin();
    if (!capteurOK) delay(50);
  }
  Wire.setWireTimeout(25000, true);          // un fil debranche ne bloque pas la balance
  if (capteurOK) delay(120);                 // premiere mesure complete
  return capteurOK;
}

// Boite vide : sa lumiere sert de reference (mesuree en meme temps que le zero du poids)
void mesurerFond() {
  if (!capteurOK) return;
  float sr = 0, sg = 0, sb = 0, sc = 0;
  lireBrut(true);
  for (int k = 0; k < 3; k++) { lireBrut(true); sr += brR; sg += brG; sb += brB; sc += brC; }
  fond.r = sr / 3; fond.g = sg / 3; fond.b = sb / 3; fond.c = sc / 3; fond.ok = true;
}

// La lumiere de la piece change : la reference suit, tant que la boite est vide et que rien ne bouge devant
void suivreFond() {
  static float pr, pg, pb, pc;             // mesure d'il y a 1 s : la reference a toujours un peu de retard
  static unsigned long quand = 0;
  static int calme = 0;
  if (depotEnCours || fabs(poidsRef) >= SEUIL_AJOUT) { calme = 0; return; }
  float n = sqrt(sq(brR - fond.r) + sq(brG - fond.g) + sq(brB - fond.b));
  if (n < 3 * bruit) bruit = constrain(0.95 * bruit + 0.05 * n, 15.0, 60.0);
  if (millis() - quand < 1000) return;
  quand = millis();
  if (fabs(brC - pc) < pc * 0.08 + 10) calme++; else calme = 0;
  // simple variation de la piece : 2 s ; plus grand (lampe allumee... ou article tenu devant avant la pose) : 20 s
  float ecart = sqrt(sq(pr - fond.r) + sq(pg - fond.g) + sq(pb - fond.b));
  if (calme >= (ecart < 1.5 * bruit ? 2 : 20)) { fond.r = pr; fond.g = pg; fond.b = pb; fond.c = pc; }
  pr = brR; pg = brG; pb = brB; pc = brC;
}

void surveillerCouleur() {
  if (!capteurOK) {                        // nouvel essai toutes les 3 s
    static unsigned long essai = 0;
    if (depotEnCours || millis() - essai < 3000) return;
    essai = millis();
    if (!demarrerCapteur()) return;
    Serial.println(F("Capteur couleur retrouve"));
    if (fabs(poidsRef) < SEUIL_AJOUT) mesurerFond();
  }
  lireBrut(false);
  suivreFond();
  if (depotEnCours) {                      // article pose : moyenne de plus en plus precise, le moindre changement compte
    static float sr, sg, sb, sc;
    static int nb;
    if (++lecturesDepot < 2) { nb = 0; return; }                         // la main sort de la boite
    if (nb && fabs(brC - sc / nb) > sc / nb * 0.15) nb = 0;              // ca bouge encore : on recommence
    if (!nb) sr = sg = sb = sc = 0;
    sr += brR; sg += brG; sb += brB; sc += brC; nb++;
    brR = sr / nb; brG = sg / nb; brB = sb / nb; brC = sc / nb;
    couleurDepot = nb >= 2 ? classer(0.05, nb >= 7 ? 0.7 : 1.2) : -1;   // la moyenne de 7 lectures est plus sure
    return;
  }
  int c = classer(0.4);                    // boite vide : seulement une etiquette bien visible qui passe
  if (c == candidat) nbStable++; else { candidat = c; nbStable = 1; }
  if (c == -1) return;
  if (c < 0) return;                       // couleur inconnue (main, tissu) : n'efface pas l'etiquette vue avant
  if (nbStable == 2) {
    derniereCouleur = c;
    momentCouleur = millis();
    Serial.print("Etiquette vue : "); Serial.print(nomCouleur(c));
    Serial.print(F("  (lumiere ")); Serial.print(brC, 0); Serial.print(F(", boite vide ")); Serial.print(fond.c, 0);
    Serial.println(")");
  } else if (nbStable > 2) {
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

// Le HX711 donne une mesure toutes les 0,1 s : on la prend des qu'elle est prete, sans jamais attendre
const int NB_MESURES = 3;
float mesures[NB_MESURES];
int nbMesures = 0;
bool balanceMuette = false;
unsigned long derniereMesure = 0;
unsigned long debutDepot = 0;
const unsigned long ATTENTE_COULEUR = 1200;    // poids stable mais aucune couleur : on cherche encore
const unsigned long DEPOT_MAX = 4000;

unsigned long debutCalme = 0;
void oublierMesures() { nbMesures = 0; depotEnCours = false; derniereMesure = debutCalme = millis(); }

// Le plateau vide ne revient jamais exactement au meme point : on refait le zero sans tarer a la main
void corrigerZero(float reste) {
  if (fabs(reste) < 0.5) return;
  balance.set_offset(balance.get_offset() + (long)(reste * balance.get_scale()));
  for (int i = 0; i < nbMesures; i++) mesures[i] -= reste;
}

bool nouvelleMesure() {
  long brut = balance.is_ready() ? balance.read() : -1;
  if (brut == -1) {          // pas encore prete, ou HX711 debranche (il renvoie -1)
    if (millis() - derniereMesure > 1000 && !balanceMuette) {
      Serial.println(F("[ERR] balance muette : verifier les fils du HX711 (SCK D2, DT D3)"));
      balanceMuette = true;
      nbMesures = 0; depotEnCours = false;
    }
    return false;
  }
  derniereMesure = millis();
  if (balanceMuette) { Serial.println(F("Balance revenue")); balanceMuette = false; }
  for (int i = NB_MESURES - 1; i > 0; i--) mesures[i] = mesures[i - 1];
  mesures[0] = (brut - balance.get_offset()) / balance.get_scale();
  if (nbMesures < NB_MESURES) nbMesures++;
  return true;
}
float moyenne() {
  float t = 0;
  for (int i = 0; i < nbMesures; i++) t += mesures[i];
  return nbMesures ? t / nbMesures : 0;
}
bool poidsStable() {
  if (nbMesures < NB_MESURES) return false;
  float mini = mesures[0], maxi = mesures[0];
  for (int i = 1; i < NB_MESURES; i++) { mini = min(mini, mesures[i]); maxi = max(maxi, mesures[i]); }
  return maxi - mini <= 3;
}

void envoyerDepot(int couleur, float poids) {
  float ajoute = poids - poidsRef;
  unsigned long duree = millis() - debutDepot;
  while (Serial.available()) Serial.read();        // vide les vieilles reponses
  Serial.print("ART:"); Serial.print(nomCouleur(couleur));
  Serial.print(";P:"); Serial.println(ajoute, 0);  // -> application Qt
  char rep = attendreQt();
  Serial.print(F("Etiquette vue : ")); Serial.print(nomCouleur(couleur));
  Serial.print(F("  (lumiere ")); Serial.print(brC, 0); Serial.print(F(", boite vide ")); Serial.print(fond.c, 0);
  Serial.print(F(", bruit ")); Serial.print(bruit, 0); Serial.println(")");
  Serial.print(F("Lu en ")); Serial.print(duree); Serial.println(F(" ms"));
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
  derniereCouleur = -1; momentCouleur = 0;
  candidat = -1; nbStable = 0;
  oublierMesures();
}

void verifierDepot() {
  if (!nouvelleMesure()) return;
  float ecart = mesures[0] - poidsRef;

  if (ecart < -SEUIL_AJOUT) {                      // article retire
    depotEnCours = false;
    if (!poidsStable()) return;
    poidsRef = moyenne();
    derniereCouleur = -1;
    Serial.println("Panier vide, pret.");
    return;
  }
  if (ecart <= SEUIL_AJOUT) {                      // rien de nouveau
    depotEnCours = false;
    if (!poidsStable()) { debutCalme = millis(); return; }
    if (millis() - debutCalme < 1500) return;
    if (fabs(poidsRef) < SEUIL_AJOUT) { corrigerZero(moyenne()); poidsRef = 0; }   // boite vide
    else poidsRef = moyenne();                     // articles restes dans la boite
    return;
  }

  if (!depotEnCours) {                             // l'article vient de toucher le fond
    depotEnCours = true;
    debutDepot = debutCalme = millis();
    nbMesures = 1;
    couleurDepot = -1; lecturesDepot = 0;
    candidat = -1; nbStable = 0;
    return;
  }
  unsigned long duree = millis() - debutDepot;
  if (!poidsStable() && duree < DEPOT_MAX) return;
  if (ecart < 30 && duree < 800) return;           // tres leger : verifier que ce n'est pas un simple choc

  int couleur = couleurDepot;                      // vue dans la boite, article pose
  if (couleur < 0 && lecturesDepot >= 3 && derniereCouleur >= 0 && momentCouleur + DUREE_MEMOIRE > debutDepot)
    couleur = derniereCouleur;                     // vue pendant que l'article descendait
  if (couleur < 0 && duree < ATTENTE_COULEUR) return;
  envoyerDepot(couleur, moyenne());
}

// ================= Reglages appris =================
void appliquerReglages() {
  balance.set_scale(reglages.facteur != 0 ? reglages.facteur : FACTEUR_CALIBRATION);
}

void chargerReglages() {
  EEPROM.get(ADRESSE, reglages);
  if (reglages.marque != MARQUE) {
    float facteur = reglages.marque == MARQUE_COURTE ? reglages.facteur : 0;   // le poids calibre reste bon
    memset(&reglages, 0, sizeof(reglages));
    reglages.marque = MARQUE;
    reglages.facteur = facteur;
    if (facteur != 0) EEPROM.put(ADRESSE, reglages);
  }
  appliquerReglages();
}

void echec(const char* quoi, const __FlashStringHelper* raison) {
  Serial.print(F("ECHEC:")); Serial.print(quoi); Serial.print(';'); Serial.println(raison);
  bip(300, 400);
}

// Capture : l'article est pose (ou l'etiquette tenue) comme a l'usage ; 8 lectures sans bouger, 14 s au maximum
void apprendre(const String &nom) {
  if (nom == "BOITE") {                    // la boite vide : simple nouvelle reference
    mesurerFond();
    Serial.println(F("APPRIS:BOITE"));
    bip(2000, 120);
    return;
  }
  int i = 0;
  while (i < NB_ETIQUETTES && nom != nomCouleur(i)) i++;
  if (i >= NB_ETIQUETTES) { echec(nom.c_str(), F("couleur inconnue du programme")); return; }
  if (!fond.ok) { echec(nom.c_str(), F("videz la boite et cliquez Zero d'abord")); return; }
  bip(1500, 60);
  unsigned long debut = millis();
  bool rien = true;
  while (millis() - debut < 14000) {
    float sr = 0, sg = 0, sb = 0, sc = 0, mini = 1e9, maxi = 0;
    for (int k = 0; k < 8; k++) {
      lireBrut(true);
      sr += brR; sg += brG; sb += brB; sc += brC;
      mini = min(mini, brC); maxi = max(maxi, brC);
    }
    float x = sr / 8 - fond.r, y = sg / 8 - fond.g, z = sb / 8 - fond.b;
    rien = sqrt(sq(x) + sq(y) + sq(z)) < max(60.0, 0.12 * fond.c);
    if (rien) continue;
    if (capteurEbloui) { echec(nom.c_str(), F("trop pres du capteur, reculer")); return; }
    if (maxi - mini > maxi * 0.06) continue;                 // ca bouge
    for (int j = 0; j < NB_ETIQUETTES; j++)
      if (j != i && reglages.couleurs[j].ok && ressemblance(x, y, z, j) > 0.98) {
        Serial.print(F("ECHEC:")); Serial.print(nom); Serial.print(F(";trop proche de "));
        Serial.println(nomCouleur(j));
        bip(300, 400);
        return;
      }
    Appris &a = reglages.couleurs[i];
    a.ok = 2; a.r = x; a.g = y; a.b = z; a.c = (uint16_t)(sc / 8);
    EEPROM.put(ADRESSE, reglages);
    derniereCouleur = -1; candidat = -1; nbStable = 0;       // la capture n'est pas un passage
    Serial.print(F("APPRIS:")); Serial.print(nom);
    Serial.print(';'); Serial.print(x, 0); Serial.print(';'); Serial.print(y, 0);
    Serial.print(';'); Serial.print(z, 0); Serial.print(';'); Serial.println(sc / 8, 0);
    bip(2000, 120);
    return;
  }
  echec(nom.c_str(), rien ? F("rien devant le capteur, ou trop loin") : F("la couleur bouge, tenir sans bouger"));
}

// L'article pose pour la capture est encore dans la boite : ce n'est pas un depot
void ignorerPoidsPresent() {
  if (!balance.wait_ready_timeout(500)) return;
  poidsRef = balance.get_units(4);
  if (fabs(poidsRef) < SEUIL_AJOUT) poidsRef = 0;
}

// Calibration : plateau vide au depart, puis un objet de poids connu
void calibrer(float grammes) {
  if (grammes < 20) { echec("POIDS", F("poids connu trop petit")); return; }
  if (!balance.wait_ready_timeout(500) || balance.read() == -1) { echec("POIDS", F("balance muette")); return; }
  balance.tare(15);
  Serial.print(F("POSER:")); Serial.println(grammes, 0);
  bip(1500, 60);
  unsigned long debut = millis();
  while (millis() - debut < 25000) {
    wdt_reset();
    if (!balance.wait_ready_timeout(500)) { echec("POIDS", F("balance muette")); return; }
    float v1 = balance.get_value(5);
    delay(500);
    float v2 = balance.get_value(5);
    if (fabs(v2) < grammes * 50 || fabs(v2 - v1) > fabs(v2) * 0.01) continue;   // rien pose, ou ca bouge
    float f = balance.get_value(15) / grammes;
    if (fabs(f) > 3000) { echec("POIDS", F("valeur impossible, verifier le poids tape")); return; }
    reglages.facteur = f;
    EEPROM.put(ADRESSE, reglages);
    appliquerReglages();
    poidsRef = balance.get_units(10);                  // l'objet est encore pose : ce n'est pas un depot
    if (poidsRef < SEUIL_AJOUT) poidsRef = 0;          // objet leger : son retrait ne serait pas vu
    derniereCouleur = -1;
    Serial.print(F("CALIBRE:")); Serial.print(grammes, 0); Serial.print(';'); Serial.println(f, 2);
    bip(2000, 120);
    return;
  }
  echec("POIDS", F("aucun poids stable en 25 s"));
}

// Pesee en direct demandee par l'application
bool pesee = false;
unsigned long debutPesee = 0, dernierAffichage = 0;
void changerPesee(bool active) {
  if (pesee && !active) {
    poidsRef = balance.get_units(10);
    if (poidsRef < SEUIL_AJOUT) poidsRef = 0;
    derniereCouleur = -1;
    Serial.println(F("PESEE:FIN"));
  }
  if (!pesee && active && poidsStable() && fabs(moyenne()) < SEUIL_AJOUT) corrigerZero(moyenne());   // partir de 0
  oublierMesures();
  pesee = active;
  debutPesee = millis();
}
void direPoids() {
  if (millis() - debutPesee > 180000UL) { changerPesee(false); return; }
  if (nouvelleMesure()) {
    if (millis() - dernierAffichage < 200) return;
    dernierAffichage = millis();
    Serial.print(F("PESEE:"));
    // l'objet vient d'etre pose : la derniere mesure ; ensuite la moyenne, plus precise
    Serial.println(poidsStable() ? moyenne() : mesures[0], 0);
  } else if (balanceMuette && millis() - dernierAffichage > 1000) {
    dernierAffichage = millis();
    Serial.println(F("PESEE:MUETTE"));
  }
}

void listerReglages() {
  Serial.print(F("ETIQUETTES:"));
  for (int i = 0; i <= BOITE; i++)
    if (reglages.couleurs[i].ok) { Serial.print(nomCouleur(i)); Serial.print(','); }
  if (reglages.facteur != 0) Serial.print(F("POIDS"));
  Serial.println();
  for (int i = 0; i <= BOITE; i++) {               // valeurs apprises, pour comprendre une confusion
    const Appris &a = reglages.couleurs[i];
    if (!a.ok) continue;
    Serial.print(F("REGLAGE:")); Serial.print(nomCouleur(i)); Serial.print(';'); Serial.print(a.r, 0);
    Serial.print(';'); Serial.print(a.g, 0); Serial.print(';'); Serial.print(a.b, 0); Serial.print(';'); Serial.println(a.c);
  }
  Serial.print(F("FOND:")); Serial.print(fond.r, 0); Serial.print(';'); Serial.print(fond.g, 0);
  Serial.print(';'); Serial.print(fond.b, 0); Serial.print(';'); Serial.println(fond.c, 0);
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
  chargerReglages();                               // couleurs et poids appris
  balance.tare(10);                                // panier vide au demarrage !
  poidsRef = 0;

  if (demarrerCapteur()) mesurerFond();
  else Serial.println("[ERR] capteur couleur non trouve");

  lienMp3.begin(9600);
  lecteurOK = lecteur.begin(lienMp3) || lecteur.begin(lienMp3);   // il rate parfois le 1er appel
  // sans accuse de reception : la bibliotheque attendrait sinon une reponse perdue sans jamais s'arreter
  lecteur.begin(lienMp3, false, false);
  if (lecteurOK) {
    lecteur.volume(VOLUME);
    bip(2000, 80);
    jouer(SON_PRET);
    Serial.println("Pret : pose l'article dans la boite.");
  } else {
    Serial.println(F("[ERR] lecteur MP3 muet : verifier VCC 5V, GND, D10 (TX), D11 (RX)"));
    lecteur.volume(VOLUME);
    bip(300, 1000);
  }
  wdt_enable(WDTO_8S);                             // carte bloquee 8 s : elle redemarre toute seule
  oublierMesures();                                // le demarrage ne compte pas comme un silence
}

// ================= Loop =================
unsigned long dernierCouleur = 0;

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
          mesurerFond();
        }
      }
      else if (commande.startsWith("APPRENDRE:")) { apprendre(commande.substring(10)); ignorerPoidsPresent(); }
      else if (commande.startsWith("CALIBRER:"))  calibrer(commande.substring(9).toFloat());
      else if (commande.startsWith("PESER:"))     changerPesee(commande.endsWith("1"));
      else if (commande == "LISTE")               listerReglages();
      else if (commande.startsWith("OUBLIER:")) {         // efface une seule couleur
        for (int i = 0; i <= BOITE; i++)
          if (commande.substring(8) == nomCouleur(i)) { reglages.couleurs[i].ok = 0; EEPROM.put(ADRESSE, reglages); }
        listerReglages();
      }
      else if (commande == "OUBLIER") {                  // efface les couleurs et le poids appris
        memset(&reglages, 0, sizeof(reglages));
        reglages.marque = MARQUE;
        EEPROM.put(ADRESSE, reglages);
        listerReglages();                                 // valeurs d'origine au prochain demarrage
      }
      if (commande.length()) oublierMesures();
      commande = "";
    } else if (commande.length() < 20) {
      commande += ch;
    }
  }
}

void loop() {
  wdt_reset();
  lireCommandes();
  eteindreLedsSiFini();
  if (millis() - dernierCouleur >= 105) { dernierCouleur = millis(); surveillerCouleur(); }
  if (pesee) direPoids(); else verifierDepot();
}
