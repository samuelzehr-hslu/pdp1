// Arduino-Attrappe für den Sketch von Prototyp 2 (nur Tests). Nur was jointsense_flex.ino wirklich braucht.
#ifndef ARDUINO_ATTRAPPE_FLEX_H
#define ARDUINO_ATTRAPPE_FLEX_H

#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>

#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT_PULLUP 2

// ---------- Was der Test einstellt ----------
extern uint32_t simMs;          // Uhr
extern int simAdc;              // Wert am Flex-Pin
extern bool simTaste;           // true = Taste gedrückt
extern std::string simEingabe;  // Zeichen, die der PC schickt
extern std::string simAusgabe;  // alles, was der Sketch über Serial sendet

inline uint32_t millis() { return simMs; }
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
int digitalRead(int pin);
inline int analogRead(int) { return simAdc; }
inline void analogReadResolution(int) {}

struct SerialAttrappe {
  void begin(unsigned long) {}
  int available() { return static_cast<int>(simEingabe.size()); }
  int read() {
    if (simEingabe.empty()) return -1;
    unsigned char c = static_cast<unsigned char>(simEingabe[0]);
    simEingabe.erase(0, 1);
    return c;
  }
  int availableForWrite() { return 1000; }
  size_t write(const uint8_t *daten, size_t n) {
    simAusgabe.append(reinterpret_cast<const char *>(daten), n);
    return n;
  }
  explicit operator bool() const { return true; }
};
extern SerialAttrappe Serial;

struct Rp2040Attrappe {
  void wdt_begin(uint32_t) {}
  void wdt_reset() {}
};
extern Rp2040Attrappe rp2040;

#endif
