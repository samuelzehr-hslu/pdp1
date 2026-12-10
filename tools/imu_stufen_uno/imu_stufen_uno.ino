// imu_stufen_uno.ino - Stufen-Test für das IMU-Konzept auf dem ARDUINO UNO / NANO
//
// Das ist eine Kopie von tools/imu_stufen/imu_stufen.ino (Feather RP2040), angepasst an den Uno:
//   - I2C an A4 (SDA) / A5 (SCL), Taste an D2, LED = eingebaute LED "L" (D13)
//   - Motor in Stufe 5: D9 PWM + D8 LOW (README Rev. B) UND, falls vorhanden, DRV2605L über I2C
//   - Der Uno startet neu, wenn das GUI verbindet. Darum beginnt er dann immer in Stufe 1.
// Gleiches Zeilenformat wie die Feather-Version: das GUI tools/gui_imu_stufen/ passt ohne Änderung.
//
// Wozu? Schritt für Schritt prüfen, ob die Hardware geht. Jede Stufe bringt EIN neues Teil dazu:
//   Stufe 1  IMU 1       : nur IMU 1 (Oberarm, 0x68) lesen: Beschleunigung, Gyro, Neigung
//   Stufe 2  IMU 2       : + IMU 2 (Unterarm, 0x69)
//   Stufe 3  Grenzwert   : + Winkel, Referenz setzen, Abweichung in Grad, Grenzwert mit Hysterese
//   Stufe 4  Taste + LED : + Taste D5 setzt die Referenz, rote LED auf dem Feather = "zu weit"
//   Stufe 5  Motor       : + DRV2605L, Motor vibriert bei "zu weit"
//   Stufe 6  Gyro        : Winkel aus Beschleunigung UND Gyro
// Stufe 6 steht in stufe_6_gyro.ino.
// Stufe 7 und 8 (Einmessen, Sicherheit) passen nicht in den Speicher des Uno.
// Dafür die richtige Firmware hochladen: jointsense/jointsense.ino
//
// Nur EINMAL hochladen. Die Stufe wechselt man im GUI (tools/gui_imu_stufen/imu_stufen_live.html)
// oder im Seriellen Monitor (115200 Baud) mit den Zeichen 1 bis 6.
// Enter = Referenz setzen (ab Stufe 3). Nach dem Einschalten läuft Stufe 1.
// 'a' = IMU 1 null setzen, 'b' = IMU 2 null setzen (ab Stufe 2): IMU 1 s still halten,
// danach zeigt sie in dieser Lage Neigung 0 und Gyro 0. Gilt bis zum Ausschalten.
//
// Stufe 1 bis 5 sind absichtlich einfach (Winkel nur aus der Beschleunigung).
// Fehler werden nur EINMAL gemeldet.
//
// Zeilen an den PC (gleiches Format wie die Uno-Version, darum passt das gleiche GUI):
//   S,<stufe>                                     welche Stufe läuft (beim Verbinden und beim Wechsel)
//   G,<grenzwert x10>,<hysterese x10>,<motorstärke>
//   D,<zeit ms>,<IMU 1: ok,ax,ay,az,gx,gy,gz,neigung>,<IMU 2: gleich>,<winkel>,<abweichung>,<zu weit>,<zustand>
//       ok = 0/1, ax/ay/az in tausendstel g (1000 = 1 g), gx/gy/gz in Grad/s,
//       neigung, winkel, abweichung in Zehntelgrad (123 = 12.3 Grad). 50 Mal pro Sekunde.
//       Neigung und Gyro sind schon mit dem Nullpunkt verrechnet (Neigung darum -180 bis +180).
//   E,<text>                                      Ereignis
//
// Aufbau dieser Datei:
//   1. Einstellungen und Variablen
//   2. setup() und loop()
//   3. STUFE wechseln
//   4. MESSEN und REFERENZ (4b. NULL SETZEN)
//   5. IMU (MPU6050 über I2C)
//   6. MOTOR (DRV2605L über I2C)
//   7. TASTE und SERIAL
//   8. MELDUNGEN an den PC

#include <Wire.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <avr/pgmspace.h>   // PSTR, F: Texte im Flash statt im RAM
#include "pins.h"
#include "stufen_logik.h"
#include "logik.h"        // echte Logik der Firmware (Kopie aus jointsense/)

// ---------- 1. Einstellungen (hier dürft ihr Werte ändern) ----------

const float GRENZWERT_GRAD = 3.0f;      // ab so viel Abweichung ist es "zu weit"
const float HYSTERESE_GRAD = 2.0f;      // "zu weit" endet erst unter Grenzwert - Hysterese
const uint32_t ENTPRELL_MS = 80;
// Scharnier-Achse jeder IMU (ACHSE_X, ACHSE_Y oder ACHSE_Z, siehe stufen_logik.h).
// So findet ihr sie: Arm beugen, im GUI schauen, welcher Wert (ax, ay, az) fast GLEICH bleibt.
const int SCHARNIER_ACHSE[2] = {ACHSE_Y, ACHSE_Y};   // {IMU 1 Oberarm, IMU 2 Unterarm}        // so lange muss die Abweichung über dem Grenzwert sein
const uint8_t MOTOR_STAERKE = 100;      // Stärke der Vibration 0 bis 127 (wie im Flex-Stufen-Test)
const uint8_t PWM_STAERKE = 200;        // Stärke am Pin D9 (0 bis 255), für den Treiber aus README Rev. B

// Feste Werte
const unsigned long SERIAL_BAUD = 115200;
const uint32_t MESS_INTERVALL_MS = 20;      // 50 Messungen pro Sekunde
const int REFERENZ_ANZAHL = 50;             // Referenz = Mittelwert aus 50 Messungen (1 Sekunde)
const int NULLPUNKT_ANZAHL = 50;            // Nullpunkt = Mittelwert aus 50 Messungen (1 Sekunde)
const uint32_t TASTE_ENTPRELL_MS = 30;      // Taste muss 30 ms ruhig sein
const uint32_t I2C_ZEITLIMIT_MS = 10;       // höchstens 10 ms pro I2C-Befehl
const int SERIAL_MAX_PRO_LOOP = 64;         // höchstens so viele Zeichen pro loop() lesen
const int LETZTE_STUFE = 6;
const uint32_t IMU_ANLAUF_MS = 150;         // so lange nach dem Einschalten warten, bis die IMU bereit ist
                                            // (Datenblatt MPU6050: bis 100 ms, plus Reserve)

static_assert(MOTOR_STAERKE <= 127, "MOTOR_STAERKE muss 0 bis 127 sein");

// Zustandsnummern für die D-Zeile
const uint8_t ZUSTAND_KEINE_REFERENZ = 0;
const uint8_t ZUSTAND_BEREIT = 1;
const uint8_t ZUSTAND_REFERENZ_LAEUFT = 2;
const uint8_t ZUSTAND_IMU_FEHLER = 3;   // eine IMU, die in dieser Stufe gebraucht wird, antwortet nicht

// Register der IMU MPU6050 (aus dem Datenblatt)
const uint8_t MPU_REG_GYRO_CONFIG = 0x1B;  // Messbereich Gyro
const uint8_t MPU_REG_DATEN = 0x3B;        // hier beginnen die 14 Messwert-Bytes
const uint8_t MPU_REG_POWER = 0x6B;        // 0 = aufwachen
const uint8_t MPU_BIT_SCHLAF = 0x40;       // Bit 6 im Register 0x6B: 1 = IMU schläft
const uint8_t MPU_REG_WHO_AM_I = 0x75;     // "Wer bin ich?": sagt, welcher Chip es ist
const uint8_t MPU_GYRO_500 = 0x08;         // Gyro +-500 Grad/s (gleich wie jointsense.ino)
const long ACC_PRO_G = 16384;              // Rohwerte pro g bei +-2 g (Standard)
const float GYRO_PRO_GRAD = 65.5f;         // Rohwerte pro Grad/s bei +-500 Grad/s

// Register des DRV2605L (aus dem Datenblatt von Texas Instruments, gleich wie flex_stufen)
const uint8_t DRV_REG_STATUS = 0x00;
const uint8_t DRV_REG_MODUS = 0x01;
const uint8_t DRV_REG_RTP = 0x02;        // Stärke im Echtzeit-Modus
const uint8_t DRV_REG_GO = 0x0C;
const uint8_t DRV_REG_FEEDBACK = 0x1A;   // Bit 7: 0 = ERM-Motor
const uint8_t DRV_REG_CONTROL3 = 0x1D;   // Bit 5: ERM ohne Regelung, Bit 3: Zahlenformat
const uint8_t DRV_MODUS_INTERN = 0x00;   // aktiv, spielt nichts
const uint8_t DRV_MODUS_RTP = 0x05;      // Echtzeit-Modus: Stärke = Register RTP
const uint8_t DRV_MODUS_STANDBY = 0x40;  // Standby: Motor sicher aus

// ---------- Variablen ----------
int stufe = 1;                     // welche Stufe gerade läuft (1 bis 6)

// Messwerte einer IMU
struct ImuDaten {
  bool ok = false;                 // hat die IMU geantwortet UND war wach? (nur dann gelten die Werte)
  bool antwortet = false;          // hat die IMU auf I2C geantwortet? (auch wenn sie schlief)
  unsigned long schlafZaehler = 0; // wie oft sie schon schlafend gefunden und geweckt wurde
  bool schliefVorher = false;      // schlief sie schon bei der letzten Messung?
  int16_t ax = 0, ay = 0, az = 0;  // Beschleunigung, Rohwerte
  int16_t gx = 0, gy = 0, gz = 0;  // Drehgeschwindigkeit (Gyro), Rohwerte
  float neigung = 0.0f;            // Neigung in Grad (schon mit Nullpunkt verrechnet)

  // Nullpunkt (Knopf «null setzen»): diese Werte werden von jeder Messung abgezogen.
  float neigungNull = 0.0f;        // Grad
  float gxNull = 0.0f, gyNull = 0.0f, gzNull = 0.0f;  // Grad/s
};
ImuDaten imu[2];                   // imu[0] = IMU 1 (Oberarm), imu[1] = IMU 2 (Unterarm)
const uint8_t IMU_ADRESSE[2] = {IMU1_ADRESSE, IMU2_ADRESSE};
const char *IMU_NAME[2] = {"IMU 1 (Oberarm)", "IMU 2 (Unterarm)"};

float referenzGrad = 0.0f;         // Winkel beim Referenz setzen
bool referenzDa = false;           // wurde schon eine Referenz gesetzt?
bool referenzLaeuft = false;       // werden gerade Messungen für die Referenz gesammelt?
int referenzZaehler = 0;
float referenzSumme = 0.0f;        // Summe der Abstände zum ersten Wert (siehe referenzWeiter)
float referenzErster = 0.0f;       // erster gemessener Winkel

int nullImu = -1;                  // welche IMU gerade genullt wird (0 oder 1), -1 = keine
int nullZaehler = 0;
float nullSummeNeigung = 0.0f;     // Summe der Abstände zur ersten Neigung
float nullErsteNeigung = 0.0f;     // Summen der ROHEN Werte (ohne alten Nullpunkt)
float nullSummeGx = 0.0f, nullSummeGy = 0.0f, nullSummeGz = 0.0f;

GrenzwertZustand grenzwertZustand; // aus logik.h
bool zuWeit = false;               // Ergebnis der Grenzwert-Prüfung
float winkel = 0.0f;               // Ellbogenwinkel (ab Stufe 3)
float abweichung = 0.0f;           // Abweichung von der Referenz (ab Stufe 3)

bool motorOk = false;              // hat der DRV2605L geantwortet? (nur Stufe 5)
bool motorAn = false;              // was wir dem Motor zuletzt befohlen haben
bool motorFehlerGemeldet = false;  // wurde ein Schreibfehler zum Motor schon gemeldet?

bool tasteStabil = false;          // entprellter Zustand der Taste (true = gedrückt)
bool tasteLetzterWert = false;     // roher Wert beim letzten Lesen
uint32_t tasteWechselMs = 0;       // wann hat sich der rohe Wert zuletzt geändert?

uint32_t letzteMessungMs = 0;

// ---------- 2. setup() und loop() ----------

void setup() {
  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, LOW);
  pinMode(PIN_TASTE, INPUT_PULLUP);
  pinMode(PIN_MOTOR_PWM, OUTPUT);
  pinMode(PIN_MOTOR_IN2, OUTPUT);
  analogWrite(PIN_MOTOR_PWM, 0);            // Motor am Pin D9 aus
  digitalWrite(PIN_MOTOR_IN2, LOW);         // IN2 bleibt immer LOW (README Rev. B)

  Wire.begin();                             // Uno: SDA = A4, SCL = A5 (automatisch)
  Wire.setClock(400000);                    // schneller Bus (400 kHz)
  // Zeitlimit in MIKROsekunden. true = Bus nach Zeitüberschreitung zurücksetzen (sonst hängt der Uno).
  Wire.setWireTimeout(I2C_ZEITLIMIT_MS * 1000UL, true);
  // Sicherheit: Falls der Motor von vorher noch vibriert, still ausschalten (keine Meldung).
  drvRegisterSchreiben(DRV_REG_RTP, 0);
  drvRegisterSchreiben(DRV_REG_MODUS, DRV_MODUS_STANDBY);

  Serial.begin(SERIAL_BAUD);   // nicht auf den PC warten

  // Die IMU braucht nach dem Einschalten etwas Zeit. Wird sie zu früh geweckt,
  // geht der Befehl verloren und sie schläft weiter.
  delay(IMU_ANLAUF_MS);

  stufeWechseln(1);           // sucht IMU 1 (die Meldungen sieht nur, wer schon verbunden ist)
  letzteMessungMs = millis();
}

void loop() {
  uint32_t jetzt = millis();

  serialLesen();
  if (stufe >= 4) {
    tasteLesen(jetzt);
  }

  if (jetzt - letzteMessungMs >= MESS_INTERVALL_MS) {
    if (jetzt - letzteMessungMs > 5 * MESS_INTERVALL_MS) {
      letzteMessungMs = jetzt;               // weit im Rückstand: nicht nachholen
    } else {
      letzteMessungMs += MESS_INTERVALL_MS;  // fester Takt: im Mittel genau 50 pro Sekunde
    }
    messZyklus(jetzt);
  }
  // Kein usbVerbindungPruefen() wie beim Feather: Der Uno startet beim Verbinden neu
  // und meldet in setup() sowieso alles.
}

// ---------- 3. STUFE wechseln ----------

// Name der Stufe für die Meldungen.
const char *stufenName(int s) {
  if (s == 1) return "IMU 1 Oberarm";
  if (s == 2) return "IMU 2 Unterarm";
  if (s == 3) return "Grenzwert";
  if (s == 4) return "Taste + LED";
  if (s == 5) return "Motor";
  if (s == 6) return "Gyro";
  return "?";
}

// Wie viele IMUs braucht diese Stufe? Stufe 1: nur IMU 1. Ab Stufe 2: beide.
int anzahlImus() {
  if (stufe == 1) {
    return 1;
  }
  return 2;
}

// Wechselt in eine neue Stufe. Alles, was die alte Stufe angeschaltet hat, wird ausgeschaltet.
void stufeWechseln(int neueStufe) {
  if (neueStufe < 1 || neueStufe > LETZTE_STUFE) {
    return;
  }

  // Aufräumen: Motor aus, LED aus, Alarm zurücksetzen.
  // Den Motor IMMER ausschalten (auch wenn motorOk false ist), damit er nach einem
  // I2C-Fehler nicht weiter vibriert. Klappt es nicht, ist der Chip eh nicht erreichbar.
  drvRegisterSchreiben(DRV_REG_RTP, 0);
  drvRegisterSchreiben(DRV_REG_MODUS, DRV_MODUS_STANDBY);
  analogWrite(PIN_MOTOR_PWM, 0);
  motorOk = false;
  motorFehlerGemeldet = false;
  motorAn = false;
  digitalWrite(PIN_STATUS_LED, LOW);
  grenzwertZustand = GrenzwertZustand{};
  zuWeit = false;
  referenzLaeuft = false;   // eine halbe Referenz-Messung wird verworfen
  nullImu = -1;             // ein halbes Null-Setzen auch
  // Referenz und Nullpunkte bleiben erhalten, damit man nicht bei jeder Stufe neu messen muss.

  stufe = neueStufe;
  stufeSenden();

  char text[64];
  snprintf_P(text, sizeof(text), PSTR("Stufe %d - %s"), stufe, stufenName(stufe));
  ereignisSenden(text);

  // Die IMUs dieser Stufe suchen, aufwecken und melden, welcher Chip es ist.
  imu[0].ok = false;
  imu[1].ok = false;
  imu[0].antwortet = false;
  imu[1].antwortet = false;
  for (int i = 0; i < anzahlImus(); i++) {
    imuSuchen(i);
  }

  // Erst ab Stufe 5 wird der Motor-Treiber gesucht.
  if (stufe >= 5) {
    // Pin D9 schaltet immer. Der DRV2605L ist nur ein Zusatz, falls er angeschlossen ist.
    motorOk = motorTreiberEinrichten();
    if (motorOk) {
      ereignisSenden(F("DRV2605L gefunden - Motor bereit (D9 PWM schaltet auch)"));
    } else {
      ereignisSenden(F("Kein DRV2605L - Motor nur ueber D9 PWM (Treiber IN1)"));
    }
  }

  if (stufe == 6) {
    gyroNeuStarten();
    ereignisSenden(F("Zuerst Referenz setzen - dabei misst der Gyro seinen Fehler"));
  }
}

// ---------- 4. MESSEN und REFERENZ ----------

// Ein Messzyklus (alle 20 ms). Was passiert, hängt von der Stufe ab.
void messZyklus(uint32_t jetzt) {
  // --- Stufe 1 und 2: IMUs lesen ---
  for (int i = 0; i < anzahlImus(); i++) {
    imuMessen(i);
  }
  bool alleOk = imu[0].ok && (anzahlImus() < 2 || imu[1].ok);

  winkel = 0.0f;
  abweichung = 0.0f;
  zuWeit = false;

  if (stufe >= 3) {
    stufenZyklus(jetzt, alleOk);     // Stufe 3 bis 6
  }

  datenzeileSenden(jetzt);
}

// Stufe 3 bis 6: Winkel, Referenz, Grenzwert, LED und Motor.
void stufenZyklus(uint32_t jetzt, bool alleOk) {
  if (alleOk) {
    winkel = winkelEinfach(imu[0].neigung, imu[1].neigung);
  }
  float winkelMitGyro = 0.0f;
  if (stufe == 6) {
    winkelMitGyro = gyroWinkelRechnen(alleOk);
  }
  if (referenzLaeuft) {
    if (stufe == 6 && alleOk) gyroFehlerSammeln();
    referenzWeiter(alleOk);
    if (stufe == 6 && !referenzLaeuft && alleOk) gyroFehlerUebernehmen();
  }

  // Ab Stufe 6 zählt der Winkel mit Gyro. Die einfache Rechnung geht als Vergleich ans GUI.
  float winkelEinfachJetzt = winkel;
  if (stufe == 6) {
    winkel = winkelMitGyro;
  }
  if (alleOk && referenzDa && !referenzLaeuft) {
    abweichung = abweichungGrad(winkel, referenzGrad);
    zuWeit = grenzwertPruefen(grenzwertZustand, abweichung, jetzt,
                              GRENZWERT_GRAD, HYSTERESE_GRAD, ENTPRELL_MS);
    if (stufe == 6) {
      vergleichSenden(abweichungGrad(winkelEinfachJetzt, referenzGrad));
    }
  } else {
    grenzwertZustand = GrenzwertZustand{};  // ohne gültige Messung kein Alarm
  }

  // ab Stufe 4: LED zeigt "zu weit". Ab Stufe 5: Motor vibriert.
  if (stufe >= 4) {
    digitalWrite(PIN_STATUS_LED, zuWeit ? HIGH : LOW);
  }
  if (stufe >= 5) {
    motorSetzen(zuWeit);
  }
}

// Startet die Referenz-Messung (ab Stufe 3): 1 Sekunde lang Winkel sammeln.
void referenzStarten() {
  if (stufe < 3 || referenzLaeuft) {
    return;
  }
  if (nullImu >= 0) {
    ereignisSenden(F("Zuerst warten bis Null setzen fertig ist"));
    return;
  }
  referenzLaeuft = true;
  referenzZaehler = 0;
  referenzSumme = 0.0f;
  grenzwertZustand = GrenzwertZustand{};
  ereignisSenden(F("Referenz wird gemessen - Arm 1 s gestreckt und ruhig halten"));
}

// Sammelt einen Winkel für die Referenz. Nach 50 Werten ist die Referenz fertig.
void referenzWeiter(bool alleOk) {
  if (!alleOk) {
    referenzLaeuft = false;
    ereignisSenden(F("Referenz abgebrochen - IMU antwortet nicht"));
    return;
  }
  // Mittelwert über den Sprung bei +-180 Grad hinweg: nicht die Winkel selbst addieren,
  // sondern ihren Abstand zum ersten Winkel (der ist immer klein).
  if (referenzZaehler == 0) {
    referenzErster = winkel;
  }
  referenzSumme += winkelNormieren(winkel - referenzErster);
  referenzZaehler++;
  if (referenzZaehler >= REFERENZ_ANZAHL) {
    referenzGrad = winkelNormieren(referenzErster + referenzSumme / REFERENZ_ANZAHL);
    referenzDa = true;
    referenzLaeuft = false;
    // Winkel in Zehntelgrad als ganze Zahl, dann mit Komma schreiben (z. B. -123 -> "-12.3")
    long zehntel = lroundf(referenzGrad * 10.0f);
    long betrag = zehntel < 0 ? -zehntel : zehntel;
    char text[64];
    snprintf_P(text, sizeof(text), PSTR("Referenz gesetzt - Winkel %s%ld.%ld Grad"),
             zehntel < 0 ? "-" : "", betrag / 10, betrag % 10);
    ereignisSenden(text);
  }
}

// Welcher Zustand gilt gerade? (Nummer für die D-Zeile)
uint8_t zustandBestimmen() {
  for (int i = 0; i < anzahlImus(); i++) {
    if (!imu[i].ok) return ZUSTAND_IMU_FEHLER;
  }
  if (referenzLaeuft) return ZUSTAND_REFERENZ_LAEUFT;
  if (!referenzDa) return ZUSTAND_KEINE_REFERENZ;
  return ZUSTAND_BEREIT;
}

// ---------- 4b. NULL SETZEN (eine IMU nach der anderen) ----------
//
// Wozu? Eine IMU zeigt in Ruhe nie genau 0: Der Gyro hat einen kleinen Versatz (z. B. 2 Grad/s),
// und die Neigung hängt davon ab, wie die IMU aufgeklebt ist. Beim Null setzen liegt die IMU
// 1 Sekunde still. Der Mittelwert wird gemerkt und danach von jeder Messung abgezogen.

// Startet das Null setzen für IMU i (0 = IMU 1, 1 = IMU 2).
void nullpunktStarten(int i) {
  if (i >= anzahlImus()) {
    ereignisSenden(F("IMU 2 null setzen geht erst ab Stufe 2"));
    return;
  }
  if (nullImu >= 0 || referenzLaeuft) {
    ereignisSenden(F("Es laeuft schon eine Messung - kurz warten"));
    return;
  }
  nullImu = i;
  nullZaehler = 0;
  nullSummeNeigung = 0.0f;
  nullSummeGx = 0.0f;
  nullSummeGy = 0.0f;
  nullSummeGz = 0.0f;
  char text[72];
  snprintf_P(text, sizeof(text), PSTR("%s null setzen - 1 s still halten"), IMU_NAME[i]);
  ereignisSenden(text);
}

// Wird bei jeder Messung von IMU i aufgerufen, BEVOR der alte Nullpunkt abgezogen wird.
// rohNeigung = Neigung ohne Nullpunkt. ok = hat die IMU geantwortet?
void nullpunktWeiter(int i, bool ok, float rohNeigung) {
  if (nullImu != i) {
    return;                        // diese IMU wird gerade nicht genullt
  }
  if (!ok) {
    nullImu = -1;
    ereignisSenden(F("Null setzen abgebrochen - IMU antwortet nicht"));
    return;
  }
  if (nullZaehler == 0) {
    nullErsteNeigung = rohNeigung;
  }
  nullSummeNeigung += winkelNormieren(rohNeigung - nullErsteNeigung);  // wie bei der Referenz
  nullSummeGx += imu[i].gx / GYRO_PRO_GRAD;
  nullSummeGy += imu[i].gy / GYRO_PRO_GRAD;
  nullSummeGz += imu[i].gz / GYRO_PRO_GRAD;
  nullZaehler++;
  if (nullZaehler < NULLPUNKT_ANZAHL) {
    return;                        // noch nicht genug Messungen
  }

  // Fertig: Mittelwerte als neuen Nullpunkt übernehmen.
  imu[i].neigungNull = winkelNormieren(nullErsteNeigung + nullSummeNeigung / NULLPUNKT_ANZAHL);
  imu[i].gxNull = nullSummeGx / NULLPUNKT_ANZAHL;
  imu[i].gyNull = nullSummeGy / NULLPUNKT_ANZAHL;
  imu[i].gzNull = nullSummeGz / NULLPUNKT_ANZAHL;
  nullImu = -1;

  long zehntel = lroundf(imu[i].neigungNull * 10.0f);
  long betrag = zehntel < 0 ? -zehntel : zehntel;
  char text[72];
  snprintf_P(text, sizeof(text), PSTR("%s genullt - Neigung war %s%ld.%ld Grad"),
           IMU_NAME[i], zehntel < 0 ? "-" : "", betrag / 10, betrag % 10);
  ereignisSenden(text);

  // Der Winkel hat sich dadurch verschoben: Eine alte Referenz passt nicht mehr.
  if (referenzDa) {
    referenzDa = false;
    grenzwertZustand = GrenzwertZustand{};
    ereignisSenden(F("Referenz geloescht - bitte neu setzen"));
  }
}

// ---------- 5. IMU (MPU6050 über I2C) ----------

// Schreibt einen Wert in ein Register eines I2C-Chips. true = hat geklappt.
bool registerSchreiben(uint8_t adresse, uint8_t reg, uint8_t wert) {
  Wire.beginTransmission(adresse);
  Wire.write(reg);
  Wire.write(wert);
  return Wire.endTransmission() == 0;
}

// Liest ein Register eines I2C-Chips. true = hat geklappt, der Wert steht dann in "wert".
bool registerLesen(uint8_t adresse, uint8_t reg, uint8_t &wert) {
  Wire.beginTransmission(adresse);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom(adresse, (uint8_t)1) != 1) {
    return false;
  }
  int gelesen = Wire.read();
  if (gelesen < 0 || gelesen > 255) {
    return false;
  }
  wert = (uint8_t)gelesen;
  return true;
}

// Weckt die IMU auf und stellt den Gyro-Bereich ein. true = sie hat geantwortet.
bool imuStarten(uint8_t adresse) {
  if (!registerSchreiben(adresse, MPU_REG_POWER, 0x00)) {
    return false;
  }
  return registerSchreiben(adresse, MPU_REG_GYRO_CONFIG, MPU_GYRO_500);
}

// Sucht IMU i beim Stufenwechsel und meldet das Ergebnis EINMAL.
// WHO_AM_I sagt, welcher Chip es ist: 0x68 = MPU6050, 0x70 = MPU6500, 0x71 = MPU9250.
void imuSuchen(int i) {
  uint8_t chip = 0;
  bool gefunden = imuStarten(IMU_ADRESSE[i]) && registerLesen(IMU_ADRESSE[i], MPU_REG_WHO_AM_I, chip);

  char text[72];
  if (gefunden) {
    snprintf_P(text, sizeof(text), PSTR("%s gefunden - WHO_AM_I 0x%02X"), IMU_NAME[i], chip);
  } else {
    snprintf_P(text, sizeof(text), PSTR("%s fehlt - SDA SCL 3V3 GND und AD0 an %s pruefen"),
             IMU_NAME[i], i == 0 ? "GND" : "3V3");
  }
  ereignisSenden(text);
  imu[i].ok = gefunden;
  imu[i].antwortet = gefunden;
}

// Schläft die IMU? Sie antwortet dann zwar auf I2C, misst aber nicht.
// Zwei Hinweise:
//   1. Alle 6 Werte sind genau 0. Das geht in echt nicht (die Schwerkraft ist immer da).
//      So sieht es aus, wenn die IMU neu gestartet ist (z. B. nach einem Wackler am Strom).
//   2. Im Register 0x6B ist das Schlaf-Bit gesetzt.
bool imuSchlaeft(uint8_t adresse, const ImuDaten &daten) {
  if (daten.ax == 0 && daten.ay == 0 && daten.az == 0 &&
      daten.gx == 0 && daten.gy == 0 && daten.gz == 0) {
    return true;
  }
  uint8_t power = 0;
  if (registerLesen(adresse, MPU_REG_POWER, power) && (power & MPU_BIT_SCHLAF) != 0) {
    return true;
  }
  return false;
}

// Misst IMU i. Ändert sich "antwortet / antwortet nicht", kommt EINE Meldung.
// Schläft die IMU, wird sie geweckt und es kommt jedes Mal eine Meldung mit Zähler.
void imuMessen(int i) {
  if (!imu[i].ok) {
    imuStarten(IMU_ADRESSE[i]);   // war weg oder schlief: zuerst aufwecken
  }
  bool antwortet = imuLesen(IMU_ADRESSE[i], imu[i], SCHARNIER_ACHSE[i]);

  // Antwortet sie, schläft aber? Dann aufwecken. Diese Messung ist ungültig.
  bool schlief = antwortet && imuSchlaeft(IMU_ADRESSE[i], imu[i]);
  if (schlief) {
    imuStarten(IMU_ADRESSE[i]);
  }
  // Melden nur beim ERSTEN Mal: Nach dem Wecken dauert es ein paar Millisekunden,
  // bis neue Werte kommen. Das soll nicht als zweites Einschlafen zählen.
  if (schlief && !imu[i].schliefVorher) {
    imu[i].schlafZaehler++;
    char text[80];
    snprintf_P(text, sizeof(text), PSTR("%s war im Schlafmodus - aufgeweckt (%lu. Mal)"),
             IMU_NAME[i], (unsigned long)imu[i].schlafZaehler);
    ereignisSenden(text);
  }
  imu[i].schliefVorher = schlief;
  bool ok = antwortet && !schlief;   // nur dann sind die Werte brauchbar

  // Null setzen braucht die ROHE Neigung. Danach den Nullpunkt abziehen.
  nullpunktWeiter(i, ok, imu[i].neigung);
  if (ok) {
    imu[i].neigung = winkelNormieren(imu[i].neigung - imu[i].neigungNull);
  }

  if (antwortet != imu[i].antwortet) {
    char text[72];
    snprintf_P(text, sizeof(text), PSTR("%s %s"), IMU_NAME[i],
             antwortet ? "antwortet wieder" : "antwortet nicht mehr - Kabel pruefen");
    ereignisSenden(text);
  }
  imu[i].antwortet = antwortet;
  imu[i].ok = ok;
}

// Liest 2 Bytes vom I2C-Bus und macht daraus eine Zahl (High-Byte zuerst).
int16_t bytesZuZahl() {
  uint8_t hoch = (uint8_t)Wire.read();
  uint8_t tief = (uint8_t)Wire.read();
  return (int16_t)(((uint16_t)hoch << 8) | tief);
}

// Liest Beschleunigung und Gyro einer IMU (14 Bytes ab Register 0x3B).
// true = hat geklappt, die Werte stehen dann in "daten".
bool imuLesen(uint8_t adresse, ImuDaten &daten, int scharnierAchse) {
  Wire.beginTransmission(adresse);
  Wire.write(MPU_REG_DATEN);
  if (Wire.endTransmission(false) != 0) {
    return false;                     // IMU hat nicht geantwortet
  }
  uint8_t anzahl = Wire.requestFrom(adresse, (uint8_t)14);
  if (anzahl < 14 || Wire.available() < 14) {
    while (Wire.available() > 0) {    // Reste wegwerfen, damit nichts hängen bleibt
      Wire.read();
    }
    return false;                     // zu wenig Daten
  }

  // Reihenfolge im Chip: Beschleunigung X,Y,Z, Temperatur, Gyro X,Y,Z
  daten.ax = bytesZuZahl();
  daten.ay = bytesZuZahl();
  daten.az = bytesZuZahl();
  bytesZuZahl();                      // Temperatur brauchen wir nicht
  daten.gx = bytesZuZahl();
  daten.gy = bytesZuZahl();
  daten.gz = bytesZuZahl();

  // Die Neigung braucht keine Umrechnung in g: Es zählt nur das Verhältnis von x, y, z.
  daten.neigung = neigungGrad((float)daten.ax, (float)daten.ay, (float)daten.az, scharnierAchse);
  return true;
}

// ---------- 6. MOTOR (DRV2605L über I2C, gleich wie flex_stufen) ----------

bool drvRegisterSchreiben(uint8_t reg, uint8_t wert) {
  return registerSchreiben(I2C_ADRESSE_DRV2605L, reg, wert);
}

bool drvRegisterLesen(uint8_t reg, uint8_t &wert) {
  return registerLesen(I2C_ADRESSE_DRV2605L, reg, wert);
}

// Sucht den DRV2605L und stellt ihn für einen ERM-Motor im Echtzeit-Modus ein.
// true = alles hat geklappt.
bool motorTreiberEinrichten() {
  bool ok = drvRegisterSchreiben(DRV_REG_RTP, 0);
  ok = drvRegisterSchreiben(DRV_REG_MODUS, DRV_MODUS_INTERN) && ok;
  ok = drvRegisterSchreiben(DRV_REG_GO, 0) && ok;

  uint8_t status = 0;
  if (!drvRegisterLesen(DRV_REG_STATUS, status)) {
    return false;  // Chip antwortet nicht
  }

  uint8_t feedback = 0;
  ok = drvRegisterLesen(DRV_REG_FEEDBACK, feedback) && ok;
  ok = drvRegisterSchreiben(DRV_REG_FEEDBACK, (uint8_t)(feedback & 0x7F)) && ok;  // ERM

  uint8_t control3 = 0;
  ok = drvRegisterLesen(DRV_REG_CONTROL3, control3) && ok;
  ok = drvRegisterSchreiben(DRV_REG_CONTROL3, (uint8_t)((control3 | 0x20) & ~0x08)) && ok;

  ok = drvRegisterSchreiben(DRV_REG_RTP, 0) && ok;
  ok = drvRegisterSchreiben(DRV_REG_MODUS, DRV_MODUS_RTP) && ok;
  return ok;
}

// Schaltet den Motor an oder aus. Schreibt nur, wenn sich etwas ändert (weniger I2C-Verkehr).
void motorSetzen(bool an) {
  if (an == motorAn) {
    return;
  }
  // Variante A (README Rev. B): Treiber an D9. Das klappt immer, kein Fehler möglich.
  analogWrite(PIN_MOTOR_PWM, an ? PWM_STAERKE : 0);
  if (!motorOk) {
    motorAn = an;   // kein DRV2605L: fertig
    return;
  }
  // Variante B: DRV2605L über I2C
  if (drvRegisterSchreiben(DRV_REG_RTP, an ? MOTOR_STAERKE : 0)) {
    motorAn = an;
    motorFehlerGemeldet = false;
  } else if (!motorFehlerGemeldet) {
    // Nicht aufgeben: motorAn bleibt beim alten Wert, darum versucht es der nächste
    // Messzyklus (20 ms später) nochmals. So geht der Motor nach einem Wackler sicher aus.
    // Gemeldet wird aber nur EINMAL.
    ereignisSenden(F("DRV2605L antwortet nicht - versuche weiter - Kabel pruefen"));
    motorFehlerGemeldet = true;
  }
}

// ---------- 7. TASTE und SERIAL ----------

// Liest die Taste (gedrückt = LOW wegen Pullup). Ein neuer Druck startet die Referenz.
void tasteLesen(uint32_t jetzt) {
  bool gedrueckt = digitalRead(PIN_TASTE) == LOW;
  if (gedrueckt != tasteLetzterWert) {
    tasteLetzterWert = gedrueckt;   // Wert hat sich geändert: Stoppuhr neu starten
    tasteWechselMs = jetzt;
    return;
  }
  // Wert ist gleich geblieben. Lange genug ruhig und anders als vorher? Dann zählt er.
  if (jetzt - tasteWechselMs >= TASTE_ENTPRELL_MS && gedrueckt != tasteStabil) {
    tasteStabil = gedrueckt;
    if (tasteStabil) {
      ereignisSenden(F("Taste gedrueckt"));
      referenzStarten();
    }
  }
}

// Liest Zeichen vom PC: '1' bis '6' = Stufe wechseln, Enter = Referenz setzen,
// 'a' = IMU 1 null setzen, 'b' = IMU 2 null setzen.
void serialLesen() {
  int gelesen = 0;
  while (gelesen < SERIAL_MAX_PRO_LOOP && Serial.available() > 0) {
    int zeichen = Serial.read();
    gelesen++;
    if (zeichen >= '1' && zeichen <= '0' + LETZTE_STUFE) {
      stufeWechseln(zeichen - '0');   // '3' - '0' = 3
    } else if (zeichen == '7' || zeichen == '8') {
      ereignisSenden(F("Stufe 7 und 8 nur auf Feather - Uno: jointsense hochladen"));
    } else if (zeichen == '\n') {
      referenzStarten();
    } else if (zeichen == 'a') {
      nullpunktStarten(0);
    } else if (zeichen == 'b') {
      nullpunktStarten(1);
    }
    // alle anderen Zeichen (auch '\r') werden ignoriert
  }
}

// ---------- 8. MELDUNGEN an den PC ----------

// Schickt eine Zeile. Beim Uno einfach schreiben: Der Sendepuffer hat nur 63 Zeichen, eine D-Zeile
// ist länger. Der USB-Chip auf dem Uno liest immer mit, darum hängt das Programm nicht
// (eine Zeile mit 100 Zeichen braucht bei 115200 Baud etwa 9 ms, passt in die 20 ms pro Messung).
void zeileSenden(const char *text) {
  Serial.write((const uint8_t *)text, strlen(text));
}

// Ereignis melden: "E,<text>". Text ohne Komma, höchstens 70 Zeichen.
void ereignisSenden(const char *text) {
  char zeile[80];
  snprintf_P(zeile, sizeof(zeile), PSTR("E,%.70s\n"), text);
  zeileSenden(zeile);
}

// Gleiche Funktion für feste Texte mit F("..."): Der Text liegt dann im Flash statt im
// knappen Arbeitsspeicher (der Uno hat nur 2 KB RAM). Er wird kurz in einen Puffer kopiert.
void ereignisSenden(const __FlashStringHelper *text) {
  char puffer[72];
  strncpy_P(puffer, (const char *)text, sizeof(puffer) - 1);
  puffer[sizeof(puffer) - 1] = '\0';
  ereignisSenden(puffer);
}

// Rundet auf eine ganze Zahl (z. B. für Zehntelgrad: 12.34 Grad x 10 = 123).
long runden(float wert) {
  if (isnan(wert)) return 0;
  if (wert > 999999.0f) return 999999L;
  if (wert < -999999.0f) return -999999L;
  return lroundf(wert);
}

// Hängt die 8 Felder einer IMU an "zeile" an: ok, ax, ay, az (tausendstel g), gx, gy, gz (Grad/s),
// neigung x10. Hat die IMU nicht geantwortet: ok = 0 und überall 0.
// Vom Gyro wird der Nullpunkt abgezogen (die Neigung hat ihn schon in imuMessen abgezogen bekommen).
void imuFelderAnhaengen(char *zeile, size_t groesse, const ImuDaten &d) {
  size_t laenge = strlen(zeile);
  if (!d.ok) {
    snprintf_P(zeile + laenge, groesse - laenge, PSTR(",0,0,0,0,0,0,0,0"));
    return;
  }
  snprintf_P(zeile + laenge, groesse - laenge, PSTR(",1,%ld,%ld,%ld,%ld,%ld,%ld,%ld"),
           (long)d.ax * 1000 / ACC_PRO_G, (long)d.ay * 1000 / ACC_PRO_G, (long)d.az * 1000 / ACC_PRO_G,
           runden(d.gx / GYRO_PRO_GRAD - d.gxNull), runden(d.gy / GYRO_PRO_GRAD - d.gyNull),
           runden(d.gz / GYRO_PRO_GRAD - d.gzNull),
           runden(d.neigung * 10.0f));
}

// D-Zeile: eine pro Messzyklus. Das Feld "zu weit" zeigt den Alarm (in Stufe 5 = Motor an).
// Die ganze Zeile wird zuerst gebaut und dann auf einmal geschickt (nie eine halbe Zeile).
void datenzeileSenden(uint32_t jetzt) {
  char zeile[180];
  snprintf_P(zeile, sizeof(zeile), PSTR("D,%lu"), (unsigned long)jetzt);
  imuFelderAnhaengen(zeile, sizeof(zeile), imu[0]);
  imuFelderAnhaengen(zeile, sizeof(zeile), imu[1]);
  size_t laenge = strlen(zeile);
  snprintf_P(zeile + laenge, sizeof(zeile) - laenge, PSTR(",%ld,%ld,%d,%u\n"),
           runden(winkel * 10.0f), runden(abweichung * 10.0f), zuWeit ? 1 : 0,
           (unsigned)zustandBestimmen());
  zeileSenden(zeile);
}

// S-Zeile: welche Stufe läuft. G-Zeile: Grenzwert, Hysterese, Motorstärke.
void stufeSenden() {
  char zeile[48];
  snprintf_P(zeile, sizeof(zeile), PSTR("S,%d\n"), stufe);
  zeileSenden(zeile);
  snprintf_P(zeile, sizeof(zeile), PSTR("G,%ld,%ld,%u\n"), runden(GRENZWERT_GRAD * 10.0f),
           runden(HYSTERESE_GRAD * 10.0f), (unsigned)MOTOR_STAERKE);
  zeileSenden(zeile);
}
