// imu_stufen.ino - Stufen-Test für Prototyp 1 (2 IMUs, Arduino Uno/Nano)
//
// Wozu? Schritt für Schritt prüfen, ob die Hardware geht. Jede Stufe bringt EIN neues Teil dazu:
//   Stufe 1  IMU 1       : nur IMU 1 (Oberarm, 0x68) lesen: Beschleunigung, Gyro, Neigung
//   Stufe 2  IMU 2       : + IMU 2 (Unterarm, 0x69)
//   Stufe 3  Grenzwert   : + Winkel, Referenz setzen, Abweichung in Grad, Grenzwert mit Hysterese
//   Stufe 4  Taste + LED : + Taste D2 setzt die Referenz, LED "L" auf dem Board = "zu weit"
//   Stufe 5  Motor       : + Vibrationsmotor an D9, vibriert bei "zu weit"
//   Stufe 6  Komplett    : das ist NICHT dieser Sketch, sondern jointsense/jointsense.ino
//
// Nur EINMAL hochladen. Die Stufe wechselt man im GUI (tools/gui_imu_stufen/imu_stufen_live.html)
// oder im Seriellen Monitor (115200 Baud) mit den Zeichen 1 bis 5.
// Enter = Referenz setzen (ab Stufe 3). Nach dem Einschalten läuft Stufe 1.
// Achtung: Der Uno startet neu, sobald der PC den Port öffnet. Dann ist wieder Stufe 1.
//
// Absichtlich NICHT drin (das kommt erst in Stufe 6): Sensorfusion mit Gyro und Scharnier-Achse,
// Einmessen in 2 Schritten, Fehlermuster am Motor. Fehler werden hier nur EINMAL gemeldet.
//
// Zeilen an den PC:
//   S,<stufe>                                     welche Stufe läuft (beim Start und beim Wechsel)
//   G,<grenzwert x10>,<hysterese x10>,<motorstärke>
//   D,<zeit ms>,<IMU 1: ok,ax,ay,az,gx,gy,gz,neigung>,<IMU 2: gleich>,<winkel>,<abweichung>,<zu weit>,<zustand>
//       ok = 0/1, ax/ay/az in tausendstel g (1000 = 1 g), gx/gy/gz in Grad/s,
//       neigung, winkel, abweichung in Zehntelgrad (123 = 12.3 Grad). 50 Mal pro Sekunde.
//   E,<text>                                      Ereignis
//
// Aufbau dieser Datei:
//   1. Einstellungen und Variablen
//   2. setup() und loop()
//   3. STUFE wechseln
//   4. MESSEN und REFERENZ
//   5. IMU (MPU6050 über I2C)
//   6. TASTE und SERIAL
//   7. MELDUNGEN an den PC
//
// Hinweis: F("Text") speichert den Text im Flash statt im knappen RAM (der Uno hat nur 2 KB RAM).

#include <Wire.h>
#include <math.h>
#include "pins.h"
#include "stufen_logik.h"

// ---------- 1. Einstellungen (hier dürft ihr Werte ändern) ----------

const float GRENZWERT_GRAD = 3.0f;      // ab so viel Abweichung ist es "zu weit" (wie jointsense.ino)
const float HYSTERESE_GRAD = 2.0f;      // "zu weit" endet erst unter Grenzwert - Hysterese
const unsigned long ENTPRELL_MS = 80;   // so lange muss die Abweichung über dem Grenzwert sein
const int MOTOR_STAERKE = 200;          // PWM-Wert 0 (aus) bis 255 (volle Kraft)

// Feste Werte
const unsigned long SERIAL_BAUD = 115200;
const unsigned long MESS_INTERVALL_MS = 20;   // 50 Messungen pro Sekunde
const int REFERENZ_ANZAHL = 50;               // Referenz = Mittelwert aus 50 Messungen (1 Sekunde)
const unsigned long TASTE_ENTPRELL_MS = 50;   // Taste muss 50 ms ruhig sein
const unsigned long I2C_ZEITLIMIT_US = 25000; // höchstens 25 ms pro I2C-Befehl, dann Bus zurücksetzen
const int SERIAL_MAX_PRO_LOOP = 64;           // höchstens so viele Zeichen pro loop() lesen
const int LETZTE_STUFE = 5;                   // Stufe 6 ist der richtige Code

// Zustandsnummern für die D-Zeile
const uint8_t ZUSTAND_KEINE_REFERENZ = 0;
const uint8_t ZUSTAND_BEREIT = 1;
const uint8_t ZUSTAND_REFERENZ_LAEUFT = 2;
const uint8_t ZUSTAND_IMU_FEHLER = 3;   // eine IMU, die in dieser Stufe gebraucht wird, antwortet nicht

// Register der IMU MPU6050 (aus dem Datenblatt)
const uint8_t MPU_REG_GYRO_CONFIG = 0x1B;  // Messbereich Gyro
const uint8_t MPU_REG_DATEN = 0x3B;        // hier beginnen die 14 Messwert-Bytes
const uint8_t MPU_REG_POWER = 0x6B;        // 0 = aufwachen
const uint8_t MPU_REG_WHO_AM_I = 0x75;     // "Wer bin ich?": sagt, welcher Chip es ist
const uint8_t MPU_GYRO_500 = 0x08;         // Gyro +-500 Grad/s (gleich wie jointsense.ino)
const long ACC_PRO_G = 16384;              // Rohwerte pro g bei +-2 g (Standard)
const float GYRO_PRO_GRAD = 65.5f;         // Rohwerte pro Grad/s bei +-500 Grad/s

// ---------- Variablen ----------
int stufe = 1;                     // welche Stufe gerade läuft (1 bis 5)

// Messwerte einer IMU
struct ImuDaten {
  bool ok = false;                 // hat die IMU bei der letzten Messung geantwortet?
  int16_t ax = 0, ay = 0, az = 0;  // Beschleunigung, Rohwerte
  int16_t gx = 0, gy = 0, gz = 0;  // Drehgeschwindigkeit (Gyro), Rohwerte
  float neigung = 0.0f;            // Neigung in Grad
};
ImuDaten imu[2];                   // imu[0] = IMU 1 (Oberarm), imu[1] = IMU 2 (Unterarm)
const int IMU_ADRESSE[2] = {IMU1_ADRESSE, IMU2_ADRESSE};

float referenzGrad = 0.0f;         // Winkel beim Referenz setzen
bool referenzDa = false;           // wurde schon eine Referenz gesetzt?
bool referenzLaeuft = false;       // werden gerade Messungen für die Referenz gesammelt?
int referenzZaehler = 0;
float referenzSumme = 0.0f;

GrenzwertZustand grenzwertZustand; // aus stufen_logik.h
bool zuWeit = false;               // Ergebnis der Grenzwert-Prüfung
float winkel = 0.0f;               // Ellbogenwinkel (ab Stufe 3)
float abweichung = 0.0f;           // Abweichung von der Referenz (ab Stufe 3)

bool tasteStabil = false;          // entprellter Zustand der Taste (true = gedrückt)
bool tasteLetzterWert = false;     // roher Wert beim letzten Lesen
unsigned long tasteWechselMs = 0;  // wann hat sich der rohe Wert zuletzt geändert?

unsigned long letzteMessungMs = 0;

// ---------- 2. setup() und loop() ----------

void setup() {
  // Sicherheit zuerst: Motor aus, LED aus
  pinMode(PIN_MOTOR_PWM, OUTPUT);
  pinMode(PIN_MOTOR_IN2, OUTPUT);
  digitalWrite(PIN_MOTOR_IN2, LOW);   // IN2 bleibt immer LOW
  analogWrite(PIN_MOTOR_PWM, 0);
  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, LOW);
  pinMode(PIN_TASTER, INPUT_PULLUP);  // Taste gegen GND, nicht gedrückt = HIGH

  Serial.begin(SERIAL_BAUD);
  Wire.begin();                       // I2C starten (SDA = A4, SCL = A5)
  Wire.setClock(400000);              // schneller Bus (400 kHz)
  Wire.setWireTimeout(I2C_ZEITLIMIT_US, true);  // true = Bus nach Zeitüberschreitung zurücksetzen

  stufeWechseln(1);                   // meldet Stufe 1 und sucht IMU 1
  letzteMessungMs = millis();
}

void loop() {
  unsigned long jetzt = millis();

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
}

// ---------- 3. STUFE wechseln ----------

// Schreibt den Namen der Stufe (für die Meldungen).
void stufenNameSchreiben(int s) {
  if (s == 1) Serial.print(F("IMU 1 Oberarm"));
  else if (s == 2) Serial.print(F("IMU 2 Unterarm"));
  else if (s == 3) Serial.print(F("Grenzwert"));
  else if (s == 4) Serial.print(F("Taste + LED"));
  else if (s == 5) Serial.print(F("Motor"));
  else Serial.print('?');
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

  // Aufräumen: Motor aus, LED aus, Alarm zurücksetzen
  analogWrite(PIN_MOTOR_PWM, 0);
  digitalWrite(PIN_STATUS_LED, LOW);
  grenzwertZustand = GrenzwertZustand{};
  zuWeit = false;
  referenzLaeuft = false;   // eine halbe Referenz-Messung wird verworfen
  // Die Referenz selbst bleibt erhalten, damit man nicht bei jeder Stufe neu messen muss.

  stufe = neueStufe;
  stufeSenden();

  Serial.print(F("E,Stufe "));
  Serial.print(stufe);
  Serial.print(F(" - "));
  stufenNameSchreiben(stufe);
  Serial.println();

  // Die IMUs dieser Stufe suchen, aufwecken und melden, welcher Chip es ist.
  imu[0].ok = false;
  imu[1].ok = false;
  for (int i = 0; i < anzahlImus(); i++) {
    imuSuchen(i);
  }
}

// ---------- 4. MESSEN und REFERENZ ----------

// Ein Messzyklus (alle 20 ms). Was passiert, hängt von der Stufe ab.
void messZyklus(unsigned long jetzt) {
  // --- Stufe 1 und 2: IMUs lesen ---
  for (int i = 0; i < anzahlImus(); i++) {
    imuMessen(i);
  }
  bool alleOk = imu[0].ok && (anzahlImus() < 2 || imu[1].ok);

  // --- ab Stufe 3: Winkel, Referenz und Grenzwert ---
  winkel = 0.0f;
  abweichung = 0.0f;
  zuWeit = false;
  if (stufe >= 3) {
    if (alleOk) {
      winkel = ellbogenWinkel(imu[0].neigung, imu[1].neigung);
    }
    if (referenzLaeuft) {
      referenzWeiter(alleOk);
    }
    if (alleOk && referenzDa && !referenzLaeuft) {
      abweichung = abweichungGrad(winkel, referenzGrad);
      zuWeit = grenzwertPruefen(grenzwertZustand, abweichung, jetzt,
                                GRENZWERT_GRAD, HYSTERESE_GRAD, ENTPRELL_MS);
    } else {
      grenzwertZustand = GrenzwertZustand{};  // ohne gültige Messung kein Alarm
    }
  }

  // --- ab Stufe 4: LED "L" auf dem Board zeigt "zu weit" ---
  if (stufe >= 4) {
    digitalWrite(PIN_STATUS_LED, zuWeit ? HIGH : LOW);
  }

  // --- ab Stufe 5: Motor vibriert bei "zu weit" ---
  if (stufe >= 5) {
    analogWrite(PIN_MOTOR_PWM, zuWeit ? MOTOR_STAERKE : 0);
  }

  datenzeileSenden(jetzt);
}

// Startet die Referenz-Messung (ab Stufe 3): 1 Sekunde lang Winkel sammeln.
void referenzStarten() {
  if (stufe < 3 || referenzLaeuft) {
    return;
  }
  referenzLaeuft = true;
  referenzZaehler = 0;
  referenzSumme = 0.0f;
  grenzwertZustand = GrenzwertZustand{};
  Serial.println(F("E,Referenz wird gemessen - Arm 1 s gestreckt und ruhig halten"));
}

// Sammelt einen Winkel für die Referenz. Nach 50 Werten ist die Referenz fertig.
void referenzWeiter(bool alleOk) {
  if (!alleOk) {
    referenzLaeuft = false;
    Serial.println(F("E,Referenz abgebrochen - IMU antwortet nicht"));
    return;
  }
  referenzSumme += winkel;
  referenzZaehler++;
  if (referenzZaehler >= REFERENZ_ANZAHL) {
    referenzGrad = referenzSumme / REFERENZ_ANZAHL;
    referenzDa = true;
    referenzLaeuft = false;
    Serial.print(F("E,Referenz gesetzt - Winkel "));
    Serial.print(referenzGrad, 1);    // 1 Stelle nach dem Komma
    Serial.println(F(" Grad"));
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

// ---------- 5. IMU (MPU6050 über I2C) ----------

// Schreibt den Namen der IMU, z. B. "IMU 1 (Oberarm)".
void imuNameSchreiben(int i) {
  if (i == 0) Serial.print(F("IMU 1 (Oberarm)"));
  else Serial.print(F("IMU 2 (Unterarm)"));
}

// Schreibt einen Wert in ein Register der IMU. true = hat geklappt.
bool imuRegisterSchreiben(int adresse, uint8_t reg, uint8_t wert) {
  Wire.beginTransmission(adresse);
  Wire.write(reg);
  Wire.write(wert);
  return Wire.endTransmission() == 0;
}

// Liest ein Register der IMU. true = hat geklappt, der Wert steht dann in "wert".
bool imuRegisterLesen(int adresse, uint8_t reg, uint8_t &wert) {
  Wire.beginTransmission(adresse);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom((uint8_t)adresse, (uint8_t)1) != 1) {
    return false;
  }
  wert = (uint8_t)Wire.read();
  return true;
}

// Weckt die IMU auf und stellt den Gyro-Bereich ein. true = sie hat geantwortet.
bool imuStarten(int adresse) {
  if (!imuRegisterSchreiben(adresse, MPU_REG_POWER, 0x00)) {
    return false;
  }
  return imuRegisterSchreiben(adresse, MPU_REG_GYRO_CONFIG, MPU_GYRO_500);
}

// Sucht IMU i beim Stufenwechsel und meldet das Ergebnis EINMAL.
// WHO_AM_I sagt, welcher Chip es ist: 0x68 = MPU6050, 0x70 = MPU6500, 0x71 = MPU9250.
void imuSuchen(int i) {
  int adresse = IMU_ADRESSE[i];
  uint8_t chip = 0;
  bool gefunden = imuStarten(adresse) && imuRegisterLesen(adresse, MPU_REG_WHO_AM_I, chip);

  Serial.print(F("E,"));
  imuNameSchreiben(i);
  if (gefunden) {
    Serial.print(F(" gefunden - WHO_AM_I 0x"));
    Serial.println(chip, HEX);
  } else {
    if (i == 0) {
      Serial.println(F(" fehlt - SDA A4 SCL A5 VCC 3V3 GND und AD0 an GND pruefen"));
    } else {
      Serial.println(F(" fehlt - SDA A4 SCL A5 VCC 3V3 GND und AD0 an 3V3 pruefen"));
    }
  }
  imu[i].ok = gefunden;
}

// Misst IMU i. Ändert sich "antwortet / antwortet nicht", kommt EINE Meldung.
void imuMessen(int i) {
  bool warOk = imu[i].ok;
  if (!warOk) {
    imuStarten(IMU_ADRESSE[i]);   // war weg: zuerst aufwecken (nach Wackelkontakt schläft sie)
  }
  bool ok = imuLesen(IMU_ADRESSE[i], imu[i]);

  if (ok != warOk) {
    Serial.print(F("E,"));
    imuNameSchreiben(i);
    if (ok) {
      Serial.println(F(" antwortet wieder"));
    } else {
      Serial.println(F(" antwortet nicht mehr - Kabel pruefen"));
    }
  }
  imu[i].ok = ok;
}

// Liest 2 Bytes vom I2C-Bus und macht daraus eine Zahl (High-Byte zuerst).
int16_t bytesZuZahl() {
  uint8_t hoch = Wire.read();
  uint8_t tief = Wire.read();
  return (int16_t)(((uint16_t)hoch << 8) | tief);
}

// Liest Beschleunigung und Gyro einer IMU (14 Bytes ab Register 0x3B).
// true = hat geklappt, die Werte stehen dann in "daten".
bool imuLesen(int adresse, ImuDaten &daten) {
  Wire.beginTransmission(adresse);
  Wire.write(MPU_REG_DATEN);
  if (Wire.endTransmission(false) != 0) {
    return false;                     // IMU hat nicht geantwortet
  }
  uint8_t anzahl = Wire.requestFrom((uint8_t)adresse, (uint8_t)14);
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

  daten.neigung = neigungGrad((float)daten.ax, (float)daten.ay, (float)daten.az);
  // (Die Neigung braucht keine Umrechnung in g: Es zählt nur das Verhältnis von x, y, z.)
  return true;
}

// ---------- 6. TASTE und SERIAL ----------

// Liest die Taste (gedrückt = LOW wegen Pullup). Ein neuer Druck startet die Referenz.
void tasteLesen(unsigned long jetzt) {
  bool gedrueckt = digitalRead(PIN_TASTER) == LOW;
  if (gedrueckt != tasteLetzterWert) {
    tasteLetzterWert = gedrueckt;   // Wert hat sich geändert: Stoppuhr neu starten
    tasteWechselMs = jetzt;
    return;
  }
  // Wert ist gleich geblieben. Lange genug ruhig und anders als vorher? Dann zählt er.
  if (jetzt - tasteWechselMs >= TASTE_ENTPRELL_MS && gedrueckt != tasteStabil) {
    tasteStabil = gedrueckt;
    if (tasteStabil) {
      Serial.println(F("E,Taste gedrueckt"));
      referenzStarten();
    }
  }
}

// Liest Zeichen vom PC: '1' bis '5' = Stufe wechseln, Enter = Referenz setzen.
void serialLesen() {
  int gelesen = 0;
  while (gelesen < SERIAL_MAX_PRO_LOOP && Serial.available() > 0) {
    int zeichen = Serial.read();
    gelesen++;
    if (zeichen >= '1' && zeichen <= '0' + LETZTE_STUFE) {
      stufeWechseln(zeichen - '0');   // '3' - '0' = 3
    } else if (zeichen == '\n') {
      referenzStarten();
    }
    // alle anderen Zeichen (auch '\r') werden ignoriert
  }
}

// ---------- 7. MELDUNGEN an den PC ----------

// Schreibt ein Komma und danach die Zahl (ein Feld der D-Zeile).
void feldSchreiben(long wert) {
  Serial.print(',');
  Serial.print(wert);
}

// Rundet auf eine ganze Zahl (z. B. für Zehntelgrad: 12.34 Grad x 10 = 123).
long runden(float wert) {
  if (isnan(wert)) return 0;
  return lround(wert);
}

// Schreibt die 8 Felder einer IMU: ok, ax, ay, az (tausendstel g), gx, gy, gz (Grad/s), neigung x10.
// Hat die IMU nicht geantwortet: ok = 0 und überall 0.
void imuFelderSchreiben(const ImuDaten &d) {
  if (!d.ok) {
    Serial.print(F(",0,0,0,0,0,0,0,0"));
    return;
  }
  feldSchreiben(1);
  feldSchreiben((long)d.ax * 1000 / ACC_PRO_G);
  feldSchreiben((long)d.ay * 1000 / ACC_PRO_G);
  feldSchreiben((long)d.az * 1000 / ACC_PRO_G);
  feldSchreiben(runden(d.gx / GYRO_PRO_GRAD));
  feldSchreiben(runden(d.gy / GYRO_PRO_GRAD));
  feldSchreiben(runden(d.gz / GYRO_PRO_GRAD));
  feldSchreiben(runden(d.neigung * 10.0f));
}

// D-Zeile: eine pro Messzyklus. Das Feld "zu weit" zeigt den Alarm (in Stufe 5 = Motor an).
void datenzeileSenden(unsigned long jetzt) {
  Serial.print('D');
  Serial.print(',');
  Serial.print(jetzt);          // millis() ohne Vorzeichen
  imuFelderSchreiben(imu[0]);
  imuFelderSchreiben(imu[1]);
  feldSchreiben(runden(winkel * 10.0f));
  feldSchreiben(runden(abweichung * 10.0f));
  feldSchreiben(zuWeit ? 1 : 0);
  feldSchreiben(zustandBestimmen());
  Serial.print('\n');
}

// S-Zeile: welche Stufe läuft. G-Zeile: Grenzwert, Hysterese, Motorstärke.
void stufeSenden() {
  Serial.print(F("S,"));
  Serial.println(stufe);
  Serial.print(F("G,"));
  Serial.print(runden(GRENZWERT_GRAD * 10.0f));
  feldSchreiben(runden(HYSTERESE_GRAD * 10.0f));
  feldSchreiben(MOTOR_STAERKE);
  Serial.println();
}
