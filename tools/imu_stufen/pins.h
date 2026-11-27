// pins.h - IMU-Stufen-Test auf dem Adafruit Feather RP2040
//
// Taste, LED und DRV2605L: KOPIE von jointsense_flex/pins.h (README «Verdrahtung Prototyp 2 (Flex)»).
// Arduino kann keine Dateien aus einem anderen Sketch-Ordner einbinden, darum die Kopie.
// Ändert sich ein Kabel: README -> jointsense_flex/pins.h -> diese Datei (alle drei zusammen).
//
// NEU und noch NICHT in der README: die beiden IMUs. Sie hängen am gleichen I2C-Bus wie der DRV2605L
// (die Adressen 0x68, 0x69 und 0x5A stören sich nicht). Bewährt sich das, bitte in die README eintragen.
//
// Hinweis: Beim Feather RP2040 sind die Pin-Nummern im Code die GPIO-Nummern des Chips.
// Darum steht hier z. B. 7 für den Anschluss "D5".

#ifndef PINS_H
#define PINS_H

// I2C (IMUs und DRV2605L): SDA = GPIO 2, SCL = GPIO 3 (auch am STEMMA-QT-Stecker)
#define PIN_SDA 2
#define PIN_SCL 3

// IMUs: VCC an 3V3, GND an GND, SDA/SCL wie oben
#define IMU1_ADRESSE 0x68   // Oberarm, AD0 an GND
#define IMU2_ADRESSE 0x69   // Unterarm, AD0 an 3V3

// Taste zum Einmessen: D5 = GPIO 7, andere Seite an GND (interner Pullup)
#define PIN_TASTE 7

// Status-LED: rote LED direkt auf dem Feather-Board, D13 = GPIO 13
#define PIN_STATUS_LED 13

// I2C-Adresse des Haptik-Treibers DRV2605L (Vibrationsmotor)
#define I2C_ADRESSE_DRV2605L 0x5A

#endif
