# IMU-Stufen-Test auf dem Arduino Uno / Nano

Gleicher Test wie `tools/imu_stufen/` (Feather RP2040), aber für den **Uno**: **Stufe 1 bis 6**, gleiche Befehle,
gleiches GUI: `tools/gui_imu_stufen/imu_stufen_live.html` (dort steht zwar «Feather», es funktioniert trotzdem).
Alles Weitere (Stufen, Checklisten, Probleme) steht in `tools/imu_stufen/README.md`.
**Vor dem Messen am Arm** dort den Abschnitt «Vor dem Messen am Arm einstellen» lesen.

## Stufe 7 und 8 auf dem Uno

Die passen nicht in den kleinen Speicher des Uno. Dafür ladet ihr nach Stufe 6 direkt die **richtige Firmware**
`jointsense/jointsense.ino` hoch (sie hat Einmessen und Sicherheit schon drin) und öffnet das GUI
`tools/gui/jointsense_live.html`. Achtung: Dieses GUI kann **nicht aufzeichnen**.

## Verdrahtung (README «Verdrahtung (Schaltplan Rev. B)»)

| Uno | IMU 1 (Oberarm) | IMU 2 (Unterarm) | Sonst |
|---|---|---|---|
| 3V3 | VCC | VCC und **AD0** (→ `0x69`) | |
| GND | GND und **AD0** (→ `0x68`) | GND | Taste, Treiber GND |
| A4 (SDA) | SDA | SDA | DRV2605L SDA (falls benutzt) |
| A5 (SCL) | SCL | SCL | DRV2605L SCL (falls benutzt) |
| D2 | | | Taste, andere Seite an GND |
| D9 / D8 | | | Motortreiber IN1 / IN2 (Stufe 5) |
| D13 | | | eingebaute LED «L», kein Kabel nötig |

**Motor in Stufe 5:** D9 schaltet immer (Treiber aus README Rev. B). Ist zusätzlich ein DRV2605L am I²C-Bus,
wird er auch angesteuert. Ein Teil reicht.

## Unterschiede zur Feather-Version

- Der Uno **startet neu**, wenn das GUI verbindet. Er beginnt dann immer in Stufe 1, und die Nullpunkte sind weg.
- Feste Texte liegen im Flash (`F()`, `PSTR()`), weil der Uno nur 2 KB Arbeitsspeicher hat.

## Hochladen (macht ein Mensch)

Arduino IDE → `tools/imu_stufen_uno/imu_stufen_uno.ino` öffnen → Board «Arduino Uno» → Port wählen → Hochladen.

Das ist ein **Test-Werkzeug**, kein Produkt-Code. Es lief nicht durch die Pipeline.
