// stufen_logik.h - reine Rechnungen für den IMU-Stufen-Test (OHNE Arduino-Befehle).
// Darum kann man diese Datei auch auf dem PC mit g++ testen.
// Die Zeit (millis) wird als Zahl übergeben und nicht hier abgefragt.
//
// "inline" vor einer Funktion heisst nur: Die Funktion darf direkt hier in der .h-Datei stehen.
// So braucht der Sketch keine zusätzliche .cpp-Datei.

#ifndef STUFEN_LOGIK_H
#define STUFEN_LOGIK_H

#include <stdint.h>
#include <math.h>

const float RAD_ZU_GRAD = 57.29578f;   // 180 / Pi: rechnet Bogenmass in Grad um

// Bringt einen Winkel in den Bereich -180 bis +180 Grad.
// Beispiel: 190 Grad -> -170 Grad (das ist dieselbe Richtung, einmal anders herum gezählt).
// Wichtig, wenn man Winkel abzieht: -170 minus +175 wäre sonst -345 statt +15.
inline float winkelNormieren(float grad) {
  float w = fmodf(grad + 180.0f, 360.0f);   // fmodf = Rest beim Teilen
  if (w < 0.0f) {
    w += 360.0f;
  }
  return w - 180.0f;
}

// Welche Achse der IMU zeigt in Richtung der Scharnier-Achse des Ellbogens?
// (Um diese Achse dreht sich die IMU beim Beugen und Strecken.)
// So findet ihr sie: Arm beugen und im GUI schauen, welcher Wert (ax, ay, az) fast GLEICH bleibt.
const int ACHSE_X = 0;
const int ACHSE_Y = 1;
const int ACHSE_Z = 2;

// Neigung einer IMU in Grad aus den drei Beschleunigungswerten, im vollen Kreis: -180 bis +180 Grad.
// Die Erdanziehung zeigt immer nach unten. Dreht sich die IMU um die Scharnier-Achse,
// wandert die Erdanziehung zwischen den ANDEREN zwei Achsen hin und her. atan2 aus genau
// diesen zwei Achsen gibt den Drehwinkel, auch über die Senkrechte hinaus (kein toter Punkt).
// Früher: atan2(x, sqrt(y*y + z*z)). Das gab nur -90 bis +90 Grad: Hing der Arm senkrecht
// und wurde weiter nach hinten gedreht, sah das gleich aus wie nach vorne.
inline float neigungGrad(float x, float y, float z, int scharnierAchse) {
  if (scharnierAchse == ACHSE_X) {
    return atan2f(y, z) * RAD_ZU_GRAD;
  }
  if (scharnierAchse == ACHSE_Z) {
    return atan2f(x, y) * RAD_ZU_GRAD;
  }
  return atan2f(x, z) * RAD_ZU_GRAD;   // ACHSE_Y (Standard)
}

// Betrag der Beschleunigung in g. Liegt die IMU still, ist das etwa 1.00 (nur die Erdanziehung).
inline float betragG(float x, float y, float z) {
  return sqrt(x * x + y * y + z * z);
}

// Ellbogenwinkel (einfach): Neigung Unterarm minus Neigung Oberarm.
// ACHTUNG: Das ist absichtlich einfacher als im richtigen Code (dort mit Gyro und Scharnier-Achse).
// Es reicht, um Grenzwert, Taste, LED und Motor zu testen.
inline float ellbogenWinkel(float neigungOberarm, float neigungUnterarm) {
  return winkelNormieren(neigungUnterarm - neigungOberarm);
}

// Richtung der Überstreckung. Hängt davon ab, wie die IMUs am Arm montiert sind.
//    1.0 = beim Überstrecken wird der Winkel GRÖSSER
//   -1.0 = beim Überstrecken wird der Winkel KLEINER
// Test: Referenz setzen, dann Arm beugen. Geht dabei der Alarm an, hier das Vorzeichen umdrehen.
const float RICHTUNG = 1.0f;

// Abweichung von der Referenz in Grad. Positiv = Richtung Überstreckung.
// Beispiel: Referenz 10 Grad, jetzt 14 Grad, RICHTUNG 1.0 -> Abweichung +4 Grad.
inline float abweichungGrad(float winkel, float referenz) {
  return winkelNormieren(winkel - referenz) * RICHTUNG;
}

// ---------- Grenzwert mit Entprellung und Hysterese (gleich wie im Flex-Stufen-Test) ----------
//
// Entprellung: Die Abweichung muss eine Weile (z. B. 80 ms) am Stück über dem Grenzwert sein,
//              sonst löst ein einzelner Ausreisser keinen Alarm aus.
// Hysterese:   Ist der Alarm an, geht er erst aus, wenn die Abweichung klar zurück ist
//              (unter Grenzwert minus Hysterese, z. B. unter 3 - 2 = 1 Grad).
//              Sonst würde der Alarm an der Grenze dauernd an/aus flackern.
//
//   Abweichung Grad
//     4 |      ****
//     3 |-----*----*------  Grenzwert: hier AN (nach 80 ms)
//     1 |....*......*.....  Grenzwert - Hysterese: erst hier AUS
//       +--------------------> Zeit

// Was sich die Prüfung zwischen zwei Messungen merken muss.
struct GrenzwertZustand {
  bool zuWeit = false;          // ist der Alarm gerade an?
  bool ueberGrenze = false;     // war die letzte Messung über dem Grenzwert?
  uint32_t ueberSeitMs = 0;     // seit wann ist die Abweichung über dem Grenzwert?
};

// Prüft eine neue Messung. Gibt true zurück, solange der Alarm ("zu weit") an ist.
inline bool grenzwertPruefen(GrenzwertZustand &z, float abweichung, uint32_t jetztMs,
                             float grenzwert, float hysterese, uint32_t entprellMs) {
  // Unsinnige Zahl (NaN: "keine Zahl")? Dann sicherheitshalber alles aus.
  // Trick: NaN ist mit sich selbst nie gleich.
  if (abweichung != abweichung) {
    z = GrenzwertZustand{};
    return false;
  }

  if (z.zuWeit) {
    // Alarm ist an: erst aus, wenn klar unter Grenzwert minus Hysterese.
    if (abweichung < grenzwert - hysterese) {
      z.zuWeit = false;
      z.ueberGrenze = false;
    }
    return z.zuWeit;
  }

  // Alarm ist aus: Ist die Abweichung über dem Grenzwert?
  if (abweichung > grenzwert) {
    if (!z.ueberGrenze) {
      z.ueberGrenze = true;     // erste Messung über dem Grenzwert: Zeit merken
      z.ueberSeitMs = jetztMs;
    }
    if (jetztMs - z.ueberSeitMs >= entprellMs) {
      z.zuWeit = true;          // lange genug drüber: Alarm an
    }
  } else {
    z.ueberGrenze = false;      // wieder drunter: Entprellung beginnt von vorne
  }
  return z.zuWeit;
}

#endif
