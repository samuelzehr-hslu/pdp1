// ino_lauf_flex.cpp  (REQ-009, nur Tests)
// Lässt den ECHTEN Sketch jointsense_flex.ino auf dem PC laufen (Attrappe statt Board) und schaut,
// was der Motor tut. Prüft AK-1 bis AK-6 im Zusammenspiel, vor allem AK-5 (steckt in der .ino).
// "Motor an" = der Treiber hat eine Stärke > 0 bekommen. Start: python docs/tests/flex_ino_host/flex_ino_pruefen.py

#include "sketch.inc"          // wird vom Python-Skript aus der .ino erzeugt (nur Funktionsliste ergänzt)
#include "test_hilfe.h"
#include <vector>

uint32_t simMs = 0;
int simAdc = 2048;
bool simTaste = false;
std::string simEingabe;
std::string simAusgabe;
bool simTreiberDa = true;
uint8_t simRegister[256];
SerialAttrappe Serial;
Rp2040Attrappe rp2040;
WireAttrappe Wire;

int digitalRead(int pin) { return (pin == PIN_TASTE && simTaste) ? LOW : HIGH; }

static bool motorLaeuft() { return simRegister[0x02] > 0; }

static void laufen(uint32_t ms) {
  for (uint32_t i = 0; i < ms; i++) { simMs++; loop(); }
}

// Läuft, bis der Motor den gewünschten Zustand hat. Rückgabe: vergangene ms, -1 = nie (innerhalb maxMs).
static int bisMotor(bool an, uint32_t maxMs) {
  for (uint32_t i = 1; i <= maxMs; i++) {
    laufen(1);
    if (motorLaeuft() == an) return static_cast<int>(i);
  }
  return -1;
}

// true, wenn der Motor die ganze Zeit im Zustand "an" bleibt.
static bool bleibt(bool an, uint32_t ms) {
  bool ok = true;
  for (uint32_t i = 0; i < ms; i++) { laufen(1); if (motorLaeuft() != an) ok = false; }
  return ok;
}

static float referenzFuerTest = 0.0f;
// Stellt den Sensor auf "prozent" Abweichung von der Referenz (positiv = Überstreckung).
static void abweichungSetzen(double prozent) {
  simAdc = adcAusOhm(referenzFuerTest * (1.0 - prozent / 100.0));
}

// Frischer Zustand: Arm gerade, Motor aus.
static void ruhe() {
  simTreiberDa = true;
  abweichungSetzen(0.0);
  laufen(2000);
}

// Überstreckung starten und warten, bis der Motor läuft.
static bool warnungStarten() {
  abweichungSetzen(10.0);
  return bisMotor(true, 200) >= 0;
}

// Motor-Feld der letzten D-Zeile (D,zeit,adc,widerstand,abweichung,motor,zustand), -1 = keine D-Zeile.
static int letztesMotorFeld() {
  size_t p = simAusgabe.rfind("\nD,");
  if (p == std::string::npos) return -1;
  size_t ende = simAusgabe.find('\n', p + 1);
  std::string z = simAusgabe.substr(p + 1, ende - p - 1);
  size_t letztes = z.rfind(',');
  return letztes == std::string::npos || letztes < 1 ? -1 : z[letztes - 1] - '0';
}

int main() {
  setup();
  laufen(100);
  std::printf("AK-6: G-Zeile\n");
  pruefe(simAusgabe.find("G,50,20,") != std::string::npos, "AK-6: die G-Zeile meldet Grenzwert 5,0 %% und Hysterese 2,0 (G,50,20,...)");

  // Einmessen bei ADC 2048
  simEingabe = "\n";
  laufen(3000);
  referenzFuerTest = flexWiderstandOhm(2048);
  pruefe(simAusgabe.find("Einmessen fertig") != std::string::npos && !motorLaeuft(), "Vorbereitung: Einmessen fertig, Motor aus");

  std::printf("AK-1: Einschalten\n");
  ruhe();
  abweichungSetzen(10.0);
  int latenz = bisMotor(true, 500);
  std::printf("          Latenz: %d ms\n", latenz);
  pruefe(latenz >= 80 && latenz <= 100, "AK-1: Motor an 80 bis 100 ms nach Beginn der Überstreckung");

  std::printf("AK-3: Mindestdauer\n");
  ruhe();
  warnungStarten();
  laufen(20);
  abweichungSetzen(0.0);
  int dauer = bisMotor(false, 2000);
  std::printf("          Vibration gesamt: %d ms\n", dauer + 20);
  pruefe(dauer + 20 >= 500 && dauer + 20 <= 520, "AK-3: kurze Überstreckung: der Motor vibriert 500 ms");

  std::printf("AK-4: Aus-Entprellung\n");
  ruhe();
  warnungStarten();
  laufen(2000);
  abweichungSetzen(0.0);
  int aus = bisMotor(false, 2000);
  std::printf("          Aus nach: %d ms\n", aus);
  pruefe(aus >= 200 && aus <= 220, "AK-4: nach langer Warnung geht der Motor 200 bis 220 ms nach dem Zurückgehen aus");

  std::printf("AK-2: Hysterese\n");
  ruhe();
  warnungStarten();
  abweichungSetzen(3.5);
  pruefe(bleibt(true, 3000), "AK-2: bei 3,5 %% (über 5 - 2) bleibt der Motor an");
  abweichungSetzen(2.5);
  pruefe(bisMotor(false, 400) >= 0, "AK-2: bei 2,5 %% geht er aus");

  std::printf("AK-5: Sicherheit geht vor\n");
  {
    ruhe();
    bool vorher = warnungStarten();
    laufen(40);
    simAdc = 0;                       // Kabel ab
    int t = bisMotor(false, 600);
    pruefe(vorher && t >= 0 && t <= 100, "AK-5: Sensor-Ausfall 40 ms nach dem Start: Motor in höchstens 100 ms aus");
    pruefe(bleibt(false, 1000), "AK-5: solange der Sensor fehlt, bleibt er aus");
    abweichungSetzen(4.0);            // Sensor wieder da, Wert in der Hysterese-Zone
    pruefe(bleibt(false, 1000), "AK-5: Sensor wieder da bei 4 %%: Motor bleibt aus (alles von vorne)");
  }
  {
    ruhe();
    bool vorher = warnungStarten();
    laufen(40);
    simAdc = 4095;                    // ein einzelner ungültiger Messwert
    int t = bisMotor(false, 100);
    abweichungSetzen(4.0);
    pruefe(vorher && t >= 0 && t <= 100, "AK-5: ein ungültiger Messwert: Motor in höchstens 100 ms aus");
    pruefe(bleibt(false, 1000), "AK-5: danach bei 4 %% bleibt er aus (alles von vorne)");
  }
  {
    ruhe();
    bool vorher = warnungStarten();
    laufen(40);
    simEingabe = "\n";                // Einmessen per Serial
    int t = bisMotor(false, 600);
    pruefe(vorher && t >= 0 && t <= 100, "AK-5: Einmessen per Enter während der Vibration: Motor in höchstens 100 ms aus");
    pruefe(bleibt(false, 1500), "AK-5: während des Einmessens bleibt er aus");
    laufen(2000);                     // Einmessen fertig (neue Referenz = überstreckter Wert) und Stoss vorbei
    simAdc = 2048;
    simEingabe = "\n";                // wieder richtig einmessen
    laufen(3000);
  }
  {
    ruhe();
    bool vorher = warnungStarten();
    laufen(40);
    simTaste = true;                  // Einmessen per Taste
    int t = bisMotor(false, 600);
    simTaste = false;
    pruefe(vorher && t >= 0 && t <= 100, "AK-5: Taste während der Vibration: Motor in höchstens 100 ms aus");
    laufen(3000);
    simAdc = 2048;
    simEingabe = "\n";
    laufen(3000);
  }
  {
    ruhe();
    bool vorher = warnungStarten();
    laufen(40);
    simTreiberDa = false;             // Treiber antwortet nicht mehr
    laufen(100);
    pruefe(vorher && letztesMotorFeld() >= 0 && simAusgabe.find("Motor-Ausfall") != std::string::npos,
           "AK-5: Motor-Ausfall wird erkannt");
    size_t p = simAusgabe.rfind("\nD,");
    std::string z = simAusgabe.substr(p + 1, simAusgabe.find('\n', p + 1) - p - 1);
    pruefe(z.size() > 3 && z.substr(z.size() - 3) == "0,4", "AK-5: nach 100 ms meldet die D-Zeile Motor 0 (Zustand Motor-Ausfall)");
    abweichungSetzen(4.0);
    simTreiberDa = true;              // Treiber wieder da
    laufen(1500);
    pruefe(!motorLaeuft() && bleibt(false, 1000), "AK-5: Treiber wieder da bei 4 %%: Motor ist aus und bleibt aus (alles von vorne)");
  }

  return testErgebnis();
}
