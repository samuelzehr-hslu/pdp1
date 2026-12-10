// pins.h - IMU-Stufen-Test auf dem Arduino Uno / Nano
//
// Quelle: README.md, Abschnitt "Verdrahtung (Schaltplan Rev. B)" (gleich wie jointsense/pins.h).
// Arduino kann keine Dateien aus einem anderen Sketch-Ordner einbinden, darum die Kopie.
// Ändert sich ein Kabel: README -> jointsense/pins.h -> diese Datei.
//
// I2C: SDA = A4, SCL = A5. Die Pins nutzt Wire beim Uno automatisch.

#ifndef PINS_H
#define PINS_H

// IMUs (gemeinsamer I2C-Bus): VCC an 3V3, GND an GND
#define IMU1_ADRESSE 0x68   // Oberarm, AD0 an GND
#define IMU2_ADRESSE 0x69   // Unterarm, AD0 an 3V3

// Taste zum Einmessen: D2 -> Taste -> GND (interner Pullup). VORLÄUFIG laut README.
#define PIN_TASTE 2

// Status-LED: die eingebaute LED "L" auf dem Uno (D13). Kein Kabel nötig.
// (Der richtige LED-Pin ist im Team noch offen.)
#define PIN_STATUS_LED 13

// Motor Variante A (README Rev. B): Treiber an D9 (PWM) und D8 (dauerhaft LOW)
#define PIN_MOTOR_PWM 9
#define PIN_MOTOR_IN2 8

// Motor Variante B: Haptik-Treiber DRV2605L am I2C-Bus (A4/A5), falls angeschlossen
#define I2C_ADRESSE_DRV2605L 0x5A

#endif
