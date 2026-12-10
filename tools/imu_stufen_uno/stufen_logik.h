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
// ACHTUNG: Das ist absichtlich einfacher als im richtigen Code (der kommt ab Stufe 7).
inline float winkelEinfach(float neigungOberarm, float neigungUnterarm) {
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

// ---------- Ab Stufe 6: Gyro dazu ----------

// Drehgeschwindigkeit um die Scharnier-Achse (Grad/s), mit dem gleichen Vorzeichen wie neigungGrad.
// Bei der Y-Achse zählt der Gyro andersherum als die Neigung, darum das Minus.
inline float drehRate(float gx, float gy, float gz, int scharnierAchse) {
  if (scharnierAchse == ACHSE_X) return gx;
  if (scharnierAchse == ACHSE_Z) return gz;
  return -gy;
}

// Mischt Gyro und Beschleunigung ("Komplementärfilter"):
//   Der Gyro sagt, wie weit sich die IMU seit der letzten Messung gedreht hat. Rucke stören ihn nicht,
//   aber über längere Zeit läuft er langsam weg.
//   Die Beschleunigung weiss, wo unten ist, zappelt aber bei jedem Ruck.
//   Darum: zu 98 % dem Gyro glauben und nur zu 2 % in Richtung Beschleunigung ziehen.
inline float mitGyro(float neigungAlt, float neigungBeschleunigung, float rate, float dtSekunden,
                     float gyroAnteil) {
  float vorhersage = neigungAlt + rate * dtSekunden;
  float unterschied = winkelNormieren(neigungBeschleunigung - vorhersage);
  return winkelNormieren(vorhersage + (1.0f - gyroAnteil) * unterschied);
}

// Grenzwert, Entprellung und Hysterese kommen aus logik.h / logik.cpp (Kopie der Firmware).

#endif
