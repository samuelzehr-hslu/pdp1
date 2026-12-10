// I2C-Attrappe: spielt den Haptik-Treiber DRV2605L (merkt sich die Register).
#ifndef WIRE_ATTRAPPE_FLEX_H
#define WIRE_ATTRAPPE_FLEX_H

#include <stdint.h>

extern bool simTreiberDa;          // false = DRV2605L antwortet nicht
extern uint8_t simRegister[256];   // Register 0x02 = Stärke der Vibration (0 = Motor aus)

struct WireAttrappe {
  uint8_t puffer[4];
  int anzahl = 0;
  uint8_t zeiger = 0;
  void setSDA(int) {}
  void setSCL(int) {}
  void begin() {}
  void setTimeout(uint32_t, bool) {}
  void beginTransmission(uint8_t) { anzahl = 0; }
  void write(uint8_t b) { if (anzahl < 4) puffer[anzahl++] = b; }
  uint8_t endTransmission(bool = true) {
    if (!simTreiberDa) return 2;
    if (anzahl >= 1) zeiger = puffer[0];
    if (anzahl >= 2) simRegister[puffer[0]] = puffer[1];
    return 0;
  }
  uint8_t requestFrom(uint8_t, uint8_t n) { return simTreiberDa ? n : 0; }
  int read() { return simRegister[zeiger]; }
};
extern WireAttrappe Wire;

#endif
