// stufen_7_8.ino - Stufe 7 und 8: die echte Logik der Firmware (nur Feather, der Uno hat zu wenig Speicher)
//
//   Stufe 7  Einmessen  : Einmessen und Winkel mit der ECHTEN Logik der Firmware (logik.cpp).
//                         Die Drehachse findet das Gerät selbst.
//   Stufe 8  Sicherheit : + Fehlervibration, wenn eine IMU ausfällt (wie die Firmware).
//
// logik.h und logik.cpp sind unveränderte Kopien aus jointsense/. Hier nie ändern:
// Findet ihr dort einen Fehler, wird er in jointsense/ behoben und neu kopiert.

// ---------- Stufe 7 und 8: die echte Logik der Firmware ----------

const unsigned long EINMESS_MAX_MS = 30000;      // jeder Schritt höchstens 30 s
const unsigned long STOSS_WARTEN_MS = 300;       // Vibration "Schritt 1 fertig"
const unsigned long STOSS_FERTIG_MS = 150;       // Vibration "Referenz gesetzt"
const uint8_t FEHLER_SCHWELLE = 3;               // so viele Fehlschläge in Folge = IMU ausgefallen

const uint8_t SCHRITT_AUS = 0;
const uint8_t SCHRITT_STILL = 1;
const uint8_t SCHRITT_WARTEN = 2;
const uint8_t SCHRITT_FREI = 3;

EllbogenZustand ellbogen;                // alles zur Winkelmessung (aus logik.h)
uint8_t einmessSchritt = SCHRITT_AUS;
bool eingemessen = false;                // wurde schon erfolgreich eingemessen?
unsigned long schrittStartMs = 0;
unsigned long naechsteMeldungMs = 0;
unsigned long ellbogenZeitUs = 0;
bool ellbogenZeitDa = false;
float referenzEinfach = 0.0f;            // Winkel der einfachen Rechnung, als der Arm still hing

ImuStatus imuStatus[2] = {{0, false}, {0, false}};
FehlerMusterZustand fehlerMuster = {false, 0};
bool ausfallVorher = false;

bool stossAktiv = false;                 // läuft gerade eine kurze Vibration?
unsigned long stossEndeMs = 0;

void stossStarten(unsigned long jetzt, unsigned long dauerMs) {
  stossAktiv = true;
  stossEndeMs = jetzt + dauerMs;
}

// Beim Wechsel in Stufe 7 oder 8. vonVorne = true: wir kommen aus Stufe 1 bis 6.
void produktBetreten(bool vonVorne) {
  if (vonVorne) {
    ellbogenZuruecksetzen(ellbogen);
    eingemessen = false;
  }
  einmessenAbbrechen(ellbogen, EINMESSEN_GRUND_KEINER);
  einmessSchritt = SCHRITT_AUS;
  stossAktiv = false;
  ellbogenZeitDa = false;
  imuStatus[0] = ImuStatus{0, false};
  imuStatus[1] = ImuStatus{0, false};
  ausfallVorher = false;
  if (!eingemessen) {
    ereignisSenden(F("Zum Einmessen: Taste druecken oder Knopf im GUI"));
  }
}

void einmessAbbruch(uint8_t grund) {
  einmessenAbbrechen(ellbogen, grund);
  einmessSchritt = SCHRITT_AUS;
  stossAktiv = false;
  if (grund == EINMESSEN_GRUND_BEUGUNG) ereignisSenden(F("Einmessen abgebrochen - Arm zu wenig gebeugt"));
  else if (grund == EINMESSEN_GRUND_RUHIG) ereignisSenden(F("Einmessen abgebrochen - Arm war nie 2 s ruhig"));
  else if (grund == EINMESSEN_GRUND_IMU) ereignisSenden(F("Einmessen abgebrochen - IMU antwortet nicht"));
  else if (grund == EINMESSEN_GRUND_OBERARM) ereignisSenden(F("Einmessen abgebrochen - Oberarm zu wenig bewegt"));
  else if (grund == EINMESSEN_GRUND_HAND) ereignisSenden(F("Einmessen abgebrochen - Hand zu wenig gedreht"));
  else ereignisSenden(F("Einmessen abgebrochen - nicht bestaetigt"));
}

// Taste oder Enter in Stufe 7 und 8: Einmessen starten oder weiter zu Schritt 2.
void produktBestaetigen(unsigned long jetzt) {
  if (einmessSchritt == SCHRITT_AUS) {
    einmessenStart(ellbogen);
    einmessSchritt = SCHRITT_STILL;
    schrittStartMs = jetzt;
    naechsteMeldungMs = jetzt + 1000;
    grenzwertZustand = GrenzwertZustand{};
    ereignisSenden(F("Schritt 1: Arm haengen lassen und still halten"));
  } else if (einmessSchritt == SCHRITT_WARTEN) {
    einmessenBewegungStart(ellbogen);
    einmessSchritt = SCHRITT_FREI;
    schrittStartMs = jetzt;
    naechsteMeldungMs = jetzt + 1000;
    ereignisSenden(F("Schritt 2: beugen - Oberarm bewegen - Hand drehen"));
  }
}

// Rohwerte der IMU i in g und Grad pro Sekunde (so will es die Logik der Firmware).
ImuMessung produktMessung(int i) {
  ImuMessung m;
  m.ax = imu[i].ax / (float)ACC_PRO_G;
  m.ay = imu[i].ay / (float)ACC_PRO_G;
  m.az = imu[i].az / (float)ACC_PRO_G;
  m.gx = imu[i].gx / GYRO_PRO_GRAD;
  m.gy = imu[i].gy / GYRO_PRO_GRAD;
  m.gz = imu[i].gz / GYRO_PRO_GRAD;
  return m;
}

// Gyro am Anschlag (sehr schnelles Drehen)? Dann stimmt der Wert nicht.
bool gyroAmAnschlag(int i) {
  return imu[i].gx == 32767 || imu[i].gx == -32768 || imu[i].gy == 32767 || imu[i].gy == -32768 ||
         imu[i].gz == 32767 || imu[i].gz == -32768;
}

// Schritt-für-Schritt-Ablauf des Einmessens (wie in jointsense.ino).
void einmessenWeiter(unsigned long jetzt, bool nachgefuehrt, float winkelJetzt) {
  if (einmessSchritt == SCHRITT_AUS) {
    return;
  }
  bool meldenFaellig = (long)(jetzt - naechsteMeldungMs) >= 0;

  if (einmessSchritt == SCHRITT_STILL) {
    if (nachgefuehrt && einmessenStillFertig(ellbogen)) {
      einmessSchritt = SCHRITT_WARTEN;
      schrittStartMs = jetzt;
      referenzEinfach = winkelJetzt;
      stossStarten(jetzt, STOSS_WARTEN_MS);
      ereignisSenden(F("Schritt 1 fertig - Taste druecken fuer Schritt 2"));
      return;
    }
    if (meldenFaellig) {
      naechsteMeldungMs += 1000;
      EinmessFortschritt f;
      einmessenFortschritt(ellbogen, f);
      int zehntel = (int)(f.ruhigSekunden * 10.0f);
      char text[48];
      snprintf_P(text, sizeof(text), PSTR("Ruhig %d.%d s von 2.0 s"), zehntel / 10, zehntel % 10);
      ereignisSenden(text);
    }
  } else if (einmessSchritt == SCHRITT_FREI && meldenFaellig && nachgefuehrt) {
    naechsteMeldungMs += 1000;
    if (einmessenAbschliessen(ellbogen)) {
      einmessSchritt = SCHRITT_AUS;
      eingemessen = true;
      grenzwertZustand = GrenzwertZustand{};
      stossStarten(jetzt, STOSS_FERTIG_MS);
      ereignisSenden(F("Referenz gesetzt - ab jetzt wird gewarnt"));
      return;
    }
    EinmessFortschritt f;
    einmessenFortschritt(ellbogen, f);
    char text[72];
    snprintf_P(text, sizeof(text), PSTR("Beugung %d/30  Oberarm %d/15  Hand %d/45  Achse %d%%"),
               (int)f.beugungGrad, (int)f.oberarmGrad, (int)f.handGrad, (int)f.achseProzent);
    ereignisSenden(text);
  }

  if (wartezeitAbgelaufen(schrittStartMs, jetzt, EINMESS_MAX_MS)) {
    uint8_t grund = EINMESSEN_GRUND_RUHIG;
    if (einmessSchritt == SCHRITT_WARTEN) grund = EINMESSEN_GRUND_BESTAETIGUNG;
    if (einmessSchritt == SCHRITT_FREI) grund = einmessenFehlenderGrund(ellbogen);
    einmessAbbruch(grund);
  }
}

// Stufe 8: Fällt eine IMU aus oder kommt sie zurück?
bool ausfallPruefen() {
  bool aus1 = imuStatusAktualisieren(imuStatus[0], imu[0].ok, FEHLER_SCHWELLE);
  bool aus2 = imuStatusAktualisieren(imuStatus[1], imu[1].ok, FEHLER_SCHWELLE);
  bool ausfall = aus1 || aus2;
  if (ausfall && !ausfallVorher) {
    stossAktiv = false;
    ereignisSenden(F("IMU AUSGEFALLEN - Fehlervibration - keine Warnung"));
  }
  if (!ausfall && ausfallVorher) {
    fehlerMusterMotorAn(fehlerMuster, false, millis());
    ellbogenLageVerwerfen(ellbogen);   // Lage unbekannt, bis das Gerät sie wiederfindet
    ereignisSenden(F("IMUs wieder da"));
  }
  ausfallVorher = ausfall;
  return ausfall;
}

// Ein Messzyklus in Stufe 7 und 8. Setzt winkel, abweichung, zuWeit, LED und Motor.
void produktZyklus(uint32_t jetzt) {
  bool beideOk = imu[0].ok && imu[1].ok;
  bool ausfall = stufe >= 8 && ausfallPruefen();
  if (einmessSchritt != SCHRITT_AUS && !beideOk) {
    einmessAbbruch(EINMESSEN_GRUND_IMU);
  }

  // Winkel nachführen (Beschleunigung + Gyro, aus logik.cpp)
  bool nachgefuehrt = false;
  if (beideOk && !ausfall && !gyroAmAnschlag(0) && !gyroAmAnschlag(1)) {
    uint32_t us = micros();
    if (ellbogenZeitDa) {
      nachgefuehrt = ellbogenAktualisieren(ellbogen, produktMessung(0), produktMessung(1),
                                           (us - ellbogenZeitUs) * 0.000001f);
    }
    ellbogenZeitUs = us;
    ellbogenZeitDa = true;
  }

  float winkelJetzt = beideOk ? winkelEinfach(imu[0].neigung, imu[1].neigung) : 0.0f;
  einmessenWeiter(jetzt, nachgefuehrt, winkelJetzt);

  // Warnen
  float abw = 0.0f;
  bool lageOk = beideOk && !ausfall && eingemessen && ellbogenAbweichung(ellbogen, abw);
  if (lageOk) {
    winkel = abw;
    abweichung = abw;
    vergleichSenden(abweichungGrad(winkelJetzt, referenzEinfach));
  }
  if (lageOk && einmessSchritt == SCHRITT_AUS) {
    zuWeit = grenzwertPruefen(grenzwertZustand, abw, jetzt, GRENZWERT_GRAD, HYSTERESE_GRAD, ENTPRELL_MS);
  } else if (stufe >= 8 && !beideOk && !ausfall) {
    zuWeit = grenzwertZustand.warnungAktiv;   // 1 oder 2 Messungen fehlen: Warnung bleibt, wie sie war
  } else {
    grenzwertZustand = GrenzwertZustand{};
  }

  if (stossAktiv && (long)(jetzt - stossEndeMs) >= 0) {
    stossAktiv = false;
  }
  digitalWrite(PIN_STATUS_LED, zuWeit ? HIGH : LOW);
  if (ausfall) {
    motorSetzen(motorSollAn(true, false, fehlerMusterMotorAn(fehlerMuster, true, jetzt)));
  } else {
    motorSetzen(stossAktiv || zuWeit);
  }
}

// Zustandsnummer für die D-Zeile in Stufe 7 und 8.
// 0 keine Referenz, 1 bereit, 3 IMU-Fehler, 4 still halten, 5 bestaetigen, 6 frei bewegen, 7 Lage wird gesucht
uint8_t produktZustand() {
  if (!imu[0].ok || !imu[1].ok) return 3;
  if (einmessSchritt == SCHRITT_STILL) return 4;
  if (einmessSchritt == SCHRITT_WARTEN) return 5;
  if (einmessSchritt == SCHRITT_FREI) return 6;
  if (!eingemessen) return 0;
  float abw = 0.0f;
  return ellbogenAbweichung(ellbogen, abw) ? 1 : 7;
}
