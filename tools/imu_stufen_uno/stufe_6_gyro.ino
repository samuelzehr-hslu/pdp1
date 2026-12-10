// stufe_6_gyro.ino - Stufe 6: Winkel aus Beschleunigung UND Gyro
// Die Drehachse stellt ihr hier noch von Hand ein (SCHARNIER_ACHSE).
// Diese Datei ist in der Feather- und in der Uno-Version GENAU GLEICH.
//
// Ab Stufe 6 kommt vor jeder D-Zeile eine Vergleichs-Zeile "V,<x10>": die Abweichung,
// wie sie die einfache Rechnung (nur Beschleunigung) sehen würde. Das GUI zeichnet beide.

// ---------- Vergleich: einfache Rechnung gegen die bessere ----------

void vergleichSenden(float abweichungEinfach) {
  char zeile[24];
  snprintf_P(zeile, sizeof(zeile), PSTR("V,%ld\n"), runden(abweichungEinfach * 10.0f));
  zeileSenden(zeile);
}

// ---------- Stufe 6: Gyro dazu ----------

const float GYRO_ANTEIL = 0.98f;   // so stark zählt der Gyro (Rest: Beschleunigung). 0.98 bei 50 Hz = etwa 1 s

float gyroNeigung[2] = {0.0f, 0.0f};  // Neigung jeder IMU, mit Gyro gerechnet
float gyroFehler[2] = {0.0f, 0.0f};   // Gyro-Fehler in Grad/s (wird beim Referenz setzen gemessen)
float gyroFehlerSumme[2] = {0.0f, 0.0f};
int gyroFehlerAnzahl = 0;
bool gyroLaeuft = false;              // gibt es schon einen Startwert?
uint32_t gyroZeitUs = 0;

// Drehgeschwindigkeit der IMU i um die Scharnier-Achse, in Grad pro Sekunde.
float gyroRate(int i) {
  return drehRate(imu[i].gx / GYRO_PRO_GRAD, imu[i].gy / GYRO_PRO_GRAD, imu[i].gz / GYRO_PRO_GRAD,
                  SCHARNIER_ACHSE[i]);
}

void gyroNeuStarten() {
  gyroLaeuft = false;
}

// Ein Messzyklus: gibt den Ellbogenwinkel aus Beschleunigung UND Gyro zurück.
float gyroWinkelRechnen(bool alleOk) {
  uint32_t us = micros();
  float dt = (us - gyroZeitUs) * 0.000001f;
  gyroZeitUs = us;
  if (!alleOk) {
    gyroLaeuft = false;     // IMU weg: beim nächsten Mal neu mit der Beschleunigung anfangen
    return 0.0f;
  }
  for (int i = 0; i < 2; i++) {
    if (!gyroLaeuft || dt > 0.5f) {
      gyroNeigung[i] = imu[i].neigung;
    } else {
      gyroNeigung[i] = mitGyro(gyroNeigung[i], imu[i].neigung, gyroRate(i) - gyroFehler[i], dt, GYRO_ANTEIL);
    }
  }
  gyroLaeuft = true;
  return winkelEinfach(gyroNeigung[0], gyroNeigung[1]);
}

// Während der Referenz-Messung liegt der Arm still: Was der Gyro dann anzeigt, ist sein Fehler.
void gyroFehlerSammeln() {
  if (referenzZaehler == 0) {
    gyroFehlerSumme[0] = 0.0f;
    gyroFehlerSumme[1] = 0.0f;
    gyroFehlerAnzahl = 0;
  }
  gyroFehlerSumme[0] += gyroRate(0);
  gyroFehlerSumme[1] += gyroRate(1);
  gyroFehlerAnzahl++;
}

void gyroFehlerUebernehmen() {
  if (gyroFehlerAnzahl == 0) {
    return;
  }
  gyroFehler[0] = gyroFehlerSumme[0] / gyroFehlerAnzahl;
  gyroFehler[1] = gyroFehlerSumme[1] / gyroFehlerAnzahl;
  gyroNeuStarten();
}
