// test_REQ-009_rattern.cpp  (Prototyp 2 Flex)
// Prüft REQ-009 "Kein Rattern an der Auslösegrenze": AK-1 bis AK-5, die Physik-Annahmen der REQ und Fuzz.
// Bedrohungen: B-9 (Motor vibriert weiter), B-2 (falsche Sensordaten).
// AK-6 (Konstanten, G-Zeile, README) prüfen flex_statisch.py und flex_ino_host/.

#include "test_hilfe.h"
#include "logik.h"
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <vector>

static const float GRENZ = 5.0f;          // Vorgabe (REQ-008 AK-7)
static const float HYST = 2.0f;           // AK-2
static const uint32_t ENTPRELL = 80;      // AK-1
static const uint32_t MINDEST_AN = 500;   // AK-3
static const uint32_t AUS_ENTPRELL = 200; // AK-4

typedef std::function<float(uint32_t)> AbwFkt;   // Abweichung in Prozent zur Zeit "ms seit Start"

static bool pruefen(GrenzwertZustand& z, float abw, uint32_t t) {
  return grenzwertPruefen(z, abw, t, GRENZ, HYST, ENTPRELL, MINDEST_AN, AUS_ENTPRELL);
}

// Spielt alle 20 ms von 0 bis dauerMs und merkt sich, wann der Motor an- und ausging.
struct Lauf {
  std::vector<int> an;    // Zeiten (ms), zu denen der Motor anging
  std::vector<int> aus;   // Zeiten (ms), zu denen er ausging
};

static Lauf spielen(const AbwFkt& f, uint32_t dauerMs, uint32_t mindestAn = MINDEST_AN,
                    uint32_t ausEntprell = AUS_ENTPRELL, uint32_t t0 = 100000) {
  GrenzwertZustand z{};
  Lauf l;
  bool vorher = false;
  for (uint32_t ms = 0; ms <= dauerMs; ms += 20) {
    bool jetzt = grenzwertPruefen(z, f(ms), t0 + ms, GRENZ, HYST, ENTPRELL, mindestAn, ausEntprell);
    if (jetzt && !vorher) l.an.push_back(static_cast<int>(ms));
    if (!jetzt && vorher) l.aus.push_back(static_cast<int>(ms));
    vorher = jetzt;
  }
  return l;
}

// true = Motor ging genau einmal an (bei anMs) und genau einmal aus (bei ausMs).
static bool einmal(const Lauf& l, int anMs, int ausMs) {
  bool ok = l.an.size() == 1 && l.aus.size() == 1 && l.an[0] == anMs && l.aus[0] == ausMs;
  if (!ok) {
    std::printf("          erwartet: an %d, aus %d | gesehen: %d x an (erstes %d), %d x aus (erstes %d)\n", anMs, ausMs,
                static_cast<int>(l.an.size()), l.an.empty() ? -1 : l.an[0],
                static_cast<int>(l.aus.size()), l.aus.empty() ? -1 : l.aus[0]);
  }
  return ok;
}

// true = Motor ging genau einmal an (bei anMs) und blieb bis zum Schluss an.
static bool bleibtAn(const Lauf& l, int anMs) {
  return l.an.size() == 1 && l.an[0] == anMs && l.aus.empty();
}

// Geschlossener Kreis nach den Physik-Annahmen: Läuft der Motor, misst der Sensor "abfall" Punkte zu wenig.
static Lauf mitVibration(const AbwFkt& wahr, const AbwFkt& abfall, uint32_t dauerMs) {
  GrenzwertZustand z{};
  Lauf l;
  bool motor = false;
  for (uint32_t ms = 0; ms <= dauerMs; ms += 20) {
    float gemessen = wahr(ms) - (motor ? abfall(ms) : 0.0f);
    bool jetzt = pruefen(z, gemessen, 5000 + ms);
    if (jetzt && !motor) l.an.push_back(static_cast<int>(ms));
    if (!jetzt && motor) l.aus.push_back(static_cast<int>(ms));
    motor = jetzt;
  }
  return l;
}

int main() {
  std::srand(42);

  // ---------------------------------------------------------------- AK-1
  std::printf("AK-1: Einschalten wie bisher (80 ms, Latenz höchstens 100 ms)\n");
  {
    Lauf l = spielen([](uint32_t ms) { return ms < 400 ? 0.0f : 10.0f; }, 2000);
    pruefe(bleibtAn(l, 480), "AK-1: Sprung auf 10 % bei 400 ms: Motor an genau 80 ms später");
    Lauf kurz = spielen([](uint32_t ms) { return ms <= 40 ? 10.0f : 0.0f; }, 2000);
    pruefe(kurz.an.empty(), "AK-1: 60 ms über dem Grenzwert: Motor bleibt aus (keine Mindestdauer ohne Einschalten)");
    Lauf gleich = spielen([](uint32_t) { return 5.0f; }, 2000);
    pruefe(gleich.an.empty(), "AK-1: genau 5,0 % löst nicht aus (über = echt grösser)");
    Lauf gross = spielen([](uint32_t) { return 10.0f; }, 1000, 100000, 100000);
    pruefe(bleibtAn(gross, 80), "AK-1: Mindestdauer und Aus-Entprellung verzögern das Einschalten nicht");
  }

  // ---------------------------------------------------------------- AK-2
  std::printf("AK-2: Hysterese 2 Prozentpunkte, Ausschalten erst unter 3,0 %%\n");
  {
    const float bleibt[] = {5.0f, 4.0f, 3.9f, 3.5f, 3.01f, 3.0f};
    bool alle = true;
    for (unsigned i = 0; i < sizeof(bleibt) / sizeof(bleibt[0]); i++) {
      float w = bleibt[i];
      Lauf l = spielen([w](uint32_t ms) { return ms < 1000 ? 10.0f : w; }, 6000);
      if (!bleibtAn(l, 80)) { alle = false; std::printf("          Motor ging aus bei %f %%\n", w); }
    }
    pruefe(alle, "AK-2: bei 5,0 / 4,0 / 3,9 / 3,5 / 3,01 / genau 3,0 % bleibt der Motor 5 s lang an");
    Lauf l = spielen([](uint32_t ms) { return ms < 1000 ? 10.0f : 2.99f; }, 3000);
    pruefe(einmal(l, 80, 1200), "AK-2: bei 2,99 % (echt kleiner als 3) geht er aus");
  }

  // ---------------------------------------------------------------- AK-3
  std::printf("AK-3: Mindest-Vibrationsdauer 500 ms\n");
  {
    Lauf l = spielen([](uint32_t ms) { return ms <= 80 ? 10.0f : 0.0f; }, 2000);
    pruefe(einmal(l, 80, 580), "AK-3: Abweichung sofort wieder weg: Motor läuft trotzdem 500 ms (80 bis 580)");
    Lauf neg = spielen([](uint32_t ms) { return ms <= 80 ? 10.0f : -50.0f; }, 2000);
    pruefe(einmal(neg, 80, 580), "AK-3: auch bei stark gebeugtem Arm (-50 %) erst nach 500 ms aus");
    Lauf lang = spielen([](uint32_t ms) { return ms <= 80 ? 10.0f : 0.0f; }, 3000, 1000, AUS_ENTPRELL);
    pruefe(einmal(lang, 80, 1080), "AK-3: übergebene Mindestdauer 1000 ms wird benutzt (aus bei 1080)");
    Lauf zwei = spielen([](uint32_t ms) { return (ms <= 80 || (ms >= 2000 && ms <= 2080)) ? 10.0f : 0.0f; }, 4000);
    pruefe(zwei.an.size() == 2 && zwei.aus.size() == 2 && zwei.an[1] == 2080 && zwei.aus[1] == 2580,
           "AK-3: auch die zweite Warnung läuft wieder volle 500 ms (2080 bis 2580)");
  }

  // ---------------------------------------------------------------- AK-4
  std::printf("AK-4: Aus-Entprellung 200 ms\n");
  {
    Lauf l = spielen([](uint32_t ms) { return ms < 2000 ? 10.0f : 0.0f; }, 3000);
    pruefe(einmal(l, 80, 2200), "AK-4: nach langer Warnung: aus genau 200 ms nach der ersten Messung darunter");
    Lauf a = spielen([](uint32_t ms) { return ms < 480 ? 10.0f : 0.0f; }, 2000);
    pruefe(einmal(a, 80, 680), "AK-4: darunter ab 480: Mindestdauer wäre bei 580 um, aus aber erst bei 680");
    Lauf b = spielen([](uint32_t ms) { return ms < 200 ? 10.0f : 0.0f; }, 2000);
    pruefe(einmal(b, 80, 580), "AK-4: darunter ab 200: 200 ms wären bei 400 um, aus aber erst bei 580 (beide Bedingungen)");
    Lauf r = spielen([](uint32_t ms) -> float {
      if (ms < 2000) return 10.0f;
      if (ms == 2180) return 3.0f;
      return 0.0f;
    }, 3000);
    pruefe(einmal(r, 80, 2400), "AK-4: eine Messung genau bei 3,0 % nach 180 ms setzt die 200 ms zurück (aus erst bei 2400)");
    Lauf r2 = spielen([](uint32_t ms) -> float {
      if (ms < 2000) return 10.0f;
      if (ms == 2180) return 8.0f;
      return 0.0f;
    }, 3000);
    pruefe(einmal(r2, 80, 2400), "AK-4: eine Messung über dem Grenzwert setzt die 200 ms auch zurück");
    Lauf z = spielen([](uint32_t ms) -> float { return ms < 600 ? 10.0f : (ms % 200 == 0 ? 3.0f : 0.0f); }, 10000);
    pruefe(bleibtAn(z, 80), "AK-4: immer nur 180 ms darunter: Motor bleibt an, die Zeiten zählen nicht zusammen");
    Lauf p = spielen([](uint32_t ms) { return ms < 2000 ? 10.0f : 0.0f; }, 4000, MINDEST_AN, 600);
    pruefe(einmal(p, 80, 2600), "AK-4: übergebene Aus-Entprellung 600 ms wird benutzt (aus bei 2600)");
  }
  {
    // ungleichmässige Messzeiten: es zählt die Zeit, nicht die Anzahl Messungen
    GrenzwertZustand z{};
    pruefen(z, 10.0f, 1000);
    pruefe(pruefen(z, 10.0f, 1080), "AK-1: Motor an");
    pruefen(z, 0.0f, 3000);
    bool a = pruefen(z, 0.0f, 3150);
    bool b = pruefen(z, 0.0f, 3199);
    bool c = pruefen(z, 0.0f, 3200);
    pruefe(a && b && !c, "AK-4: bei 199 ms noch an, bei genau 200 ms aus (>= 200)");
  }
  {
    Lauf l = spielen([](uint32_t ms) -> float {
      if (ms < 1000) return 10.0f;
      if (ms < 2000) return 0.0f;
      if (ms < 3000) return 4.0f;
      return 10.0f;
    }, 3500);
    pruefe(l.an.size() == 2 && l.aus.size() == 1 && l.aus[0] == 1200 && l.an[1] == 3080,
           "AK-1/AK-4: nach dem Ausschalten startet 4 % nichts, erst > 5 % mit neuer 80-ms-Entprellung");
  }

  // ---------------------------------------------------------------- AK-5
  std::printf("AK-5: Sicherheit geht vor, kein Warten auf 500 ms oder 200 ms (B-9)\n");
  {
    const float kaputt[] = {NAN, INFINITY, -INFINITY};
    bool sofort = true;
    bool vonVorne = true;
    for (int i = 0; i < 3; i++) {
      GrenzwertZustand z{};
      pruefen(z, 10.0f, 1000);
      if (!pruefen(z, 10.0f, 1080)) sofort = false;
      if (pruefen(z, kaputt[i], 1100)) sofort = false;           // 20 ms nach dem Start der Vibration
      if (pruefen(z, 4.0f, 1120)) vonVorne = false;              // Hysterese-Zone: nichts gemerkt
      if (pruefen(z, 10.0f, 1140) || pruefen(z, 10.0f, 1200)) vonVorne = false;  // erneut 80 ms nötig
      if (!pruefen(z, 10.0f, 1220)) vonVorne = false;
      if (!pruefen(z, 0.0f, 1240) || !pruefen(z, 0.0f, 1700)) vonVorne = false;  // neue 500 ms ab 1220
      if (pruefen(z, 0.0f, 1720)) vonVorne = false;
    }
    pruefe(sofort, "AK-5: NaN / unendlich schaltet 20 ms nach dem Einschalten in derselben Messung aus");
    pruefe(vonVorne, "AK-5: danach beginnt alles von vorne (80 ms Entprellung, neue 500 ms)");
  }
  {
    // Zurücksetzen (Einmessen, Sensor-Ausfall, Motor-Ausfall) mitten in der Aus-Entprellung
    GrenzwertZustand z{};
    pruefen(z, 10.0f, 1000);
    pruefen(z, 10.0f, 1080);
    pruefen(z, 0.0f, 1100);
    z = GrenzwertZustand{};
    bool nichts = !pruefen(z, 4.0f, 1120);
    bool entprellt = !pruefen(z, 10.0f, 1140) && pruefen(z, 10.0f, 1220);
    bool neu = pruefen(z, 0.0f, 1320) && pruefen(z, 0.0f, 1700) && !pruefen(z, 0.0f, 1720);
    pruefe(nichts, "AK-5: nach GrenzwertZustand{} ist der Motor aus und bleibt bei 4 % aus");
    pruefe(entprellt, "AK-5: nach dem Zurücksetzen braucht es wieder 80 ms");
    pruefe(neu, "AK-5: alte Zeiten wirken nicht nach (volle 500 ms ab dem neuen Start)");
  }
  pruefe(!motorSollAn(true, true, false, true), "AK-5: Sensor-Ausfall: Motor aus, auch wenn die Warnung noch läuft");
  pruefe(!motorSollAn(false, true, true, true), "AK-5: Einmessen: Motor aus, auch wenn die Warnung noch läuft");

  // ---------------------------------------------------------------- Physik-Annahmen der REQ
  std::printf("Physik (REQ-009): laufender Motor senkt den Messwert um 2,9 (Median) bis 6,4 (Maximum) Punkte\n");
  {
    Lauf ohne = mitVibration([](uint32_t ms) { return ms < 3000 ? 8.0f : 0.0f; }, [](uint32_t) { return 0.0f; }, 5000);
    pruefe(einmal(ohne, 80, 3200), "Physik (S02, kein Abfall): eine Vibration, 200 ms nach dem Zurückgehen aus");
    const float wahr[] = {6.0f, 7.0f, 8.0f, 12.0f};
    bool eine = true;
    for (int i = 0; i < 4; i++) {
      float w = wahr[i];
      Lauf l = mitVibration([w](uint32_t ms) { return ms < 3000 ? w : 0.0f; }, [](uint32_t) { return 2.9f; }, 5000);
      if (!einmal(l, 80, 3200)) eine = false;
    }
    pruefe(eine, "Physik: Abfall 2,9, wahrer Wert 6 / 7 / 8 / 12 %: genau EINE Vibration, kein Rattern");
    Lauf max = mitVibration([](uint32_t ms) { return ms < 3000 ? 10.0f : 0.0f; }, [](uint32_t) { return 6.4f; }, 5000);
    pruefe(einmal(max, 80, 3200), "Physik: grösster Abfall 6,4 bei wahrem Wert 10 %: genau eine Vibration");
    Lauf spitzen = mitVibration([](uint32_t ms) { return ms < 3000 ? 8.0f : 0.0f; },
                                [](uint32_t ms) { return (ms % 400) < 180 ? 6.4f : 2.9f; }, 5000);
    pruefe(spitzen.an.size() == 1 && spitzen.aus.size() == 1,
           "Physik: kurze Spitzen (180 ms) mit Abfall 6,4 werden überbrückt: genau eine Vibration");
  }
  {
    // Zusatz: knapp über der Grenze (steht so nicht in den Kriterien)
    const float wahr[] = {5.2f, 5.5f, 5.8f};
    for (int i = 0; i < 3; i++) {
      float w = wahr[i];
      Lauf l = mitVibration([w](uint32_t) { return w; }, [](uint32_t) { return 2.9f; }, 10000);
      char text[160];
      std::snprintf(text, sizeof(text), "knapp über der Grenze (wahr %.1f %%, Abfall 2,9): %d Motorstarts in 10 s (1 = kein Rattern)",
                    static_cast<double>(w), static_cast<int>(l.an.size()));
      zusatz(l.an.size() == 1, text);
    }
  }

  // ---------------------------------------------------------------- Fuzz
  std::printf("Fuzz: Regeln gelten auch bei zufälligen Werten und Zeiten\n");
  {
    GrenzwertZustand z{};
    bool motor = false, ueber = false, unter = false;
    uint32_t t = 0, ueberSeit = 0, unterSeit = 0, anSeit = 0;
    int regelFehler = 0, starts = 0;
    float wert = 0.0f;
    for (int i = 0; i < 500000; i++) {
      t += static_cast<uint32_t>(zufallInt(1, 60));
      if (zufallInt(0, 9) == 0) wert = static_cast<float>(zufall(-5.0, 12.0));
      float v = wert + static_cast<float>(zufall(-0.3, 0.3));
      if (zufallInt(0, 499) == 0) v = NAN;
      if (zufallInt(0, 499) == 0) v = INFINITY;
      bool soll;
      if (!std::isfinite(v)) {
        soll = false; ueber = false; unter = false;
      } else if (!motor) {
        if (v > GRENZ) { if (!ueber) { ueber = true; ueberSeit = t; } } else ueber = false;
        soll = ueber && t - ueberSeit >= ENTPRELL;
        if (soll) { anSeit = t; unter = false; starts++; }
      } else {
        if (v < GRENZ - HYST) { if (!unter) { unter = true; unterSeit = t; } } else unter = false;
        soll = !(unter && t - unterSeit >= AUS_ENTPRELL && t - anSeit >= MINDEST_AN);
        if (!soll) { ueber = false; unter = false; }
      }
      bool ist = pruefen(z, v, t);
      if (ist != soll) regelFehler++;
      motor = ist;
    }
    std::printf("          %d Motorstarts im Zufallslauf\n", starts);
    pruefe(regelFehler == 0 && starts > 100, "Fuzz: 500000 Messungen: Ein- und Ausschalten passt immer zu AK-1 bis AK-5");
  }
  {
    const float werte[] = {NAN, INFINITY, -INFINITY, 1e30f, -1e30f, 0.0f, 3.0f, 5.0f, 10.0f};
    const uint32_t zeiten[] = {0u, 1u, 80u, 200u, 500u, 4294967295u};
    GrenzwertZustand z{};
    uint32_t t = 4294960000u;
    bool kaputtImmerAus = true;
    for (int i = 0; i < 200000; i++) {
      float v = werte[std::rand() % 9];
      t += static_cast<uint32_t>(zufallInt(0, 100));
      bool an = grenzwertPruefen(z, v, t, werte[std::rand() % 9], werte[std::rand() % 9],
                                 zeiten[std::rand() % 6], zeiten[std::rand() % 6], zeiten[std::rand() % 6]);
      if (!std::isfinite(v) && an) kaputtImmerAus = false;
    }
    pruefe(kaputtImmerAus, "Fuzz (B-2): unsinnige Parameter (auch Zeiten 0 und 2^32-1): kein Absturz, kaputter Messwert = Motor aus");
  }

  // ---------------------------------------------------------------- Zusatz
  {
    Lauf l = spielen([](uint32_t ms) { return ms <= 80 ? 10.0f : 0.0f; }, 2000, MINDEST_AN, AUS_ENTPRELL, 4294967000u);
    zusatz(einmal(l, 80, 580), "Zeitüberlauf (millis nach 49 Tagen): Mindestdauer stimmt auch über den Überlauf");
  }

  return testErgebnis();
}
