# Stufen-Test für das IMU-Konzept (Feather RP2040)

Mit diesem Sketch prüft ihr die Hardware **Schritt für Schritt**. Jede Stufe bringt **ein** neues Teil dazu.
Klappt eine Stufe nicht, wisst ihr genau, welches Teil schuld ist. Gleiche Idee wie `tools/flex_stufen/`,
gleiches Board (Adafruit Feather RP2040), gleiche Taste, LED und gleicher Motor-Treiber (DRV2605L).

| Stufe | Was neu dazukommt | Was ihr prüft |
|---|---|---|
| 1 IMU 1 Oberarm | nur IMU 1 (`0x68`): Beschleunigung, Gyro, Neigung | Wird sie gefunden? Welcher Chip (WHO_AM_I)? Still = 1.00 g? Neigung stimmt beim Kippen? |
| 2 IMU 2 Unterarm | + IMU 2 (`0x69`) | Wird sie gefunden? Bewegt sich beim Kippen von IMU 2 nur ihre Linie (nicht vertauscht)? |
| 3 Grenzwert | Winkel = Neigung Unterarm − Neigung Oberarm, Referenz setzen, Grenzwert 3° mit Hysterese 2° | Wird «Zu weit» beim Überstrecken rot? Ist die Abweichung beim Überstrecken **positiv**? |
| 4 Taste + LED | Taste D5 setzt die Referenz, **rote LED auf dem Feather** leuchtet bei «zu weit» | Reagiert die Taste? Leuchtet die LED zur gleichen Zeit wie «Zu weit» im GUI? |
| 5 Motor | DRV2605L, Motor vibriert bei «zu weit» | Wird der DRV2605L gefunden? Vibriert der Motor? Hört er wieder auf? |
| (6) | Im GUI heisst «Stufe 6 – anderer Code»: Auf dem Feather läuft ein anderer Sketch. Einen kompletten IMU-Code für den Feather gibt es **noch nicht** (`jointsense/jointsense.ino` ist für den Uno). | – |

## Verdrahtung

Taste, LED und DRV2605L wie bei Prototyp 2 (README «Verdrahtung Prototyp 2 (Flex)»). **Neu** kommen die IMUs dazu,
am gleichen I²C-Bus wie der DRV2605L:

| Feather RP2040 | IMU 1 (Oberarm) | IMU 2 (Unterarm) |
|---|---|---|
| 3V3 | VCC | VCC und **AD0** (→ Adresse `0x69`) |
| GND | GND und **AD0** (→ Adresse `0x68`) | GND |
| SDA (GPIO 2) | SDA | SDA |
| SCL (GPIO 3) | SCL | SCL |

Diese IMU-Verdrahtung steht noch **nicht** in der README. Bewährt sie sich, bitte dort eintragen.

## So geht's

1. **Einmal hochladen** (macht ein Mensch, nicht Claude): Arduino IDE → `tools/imu_stufen/imu_stufen.ino` öffnen →
   Board «Adafruit Feather RP2040» → Hochladen.
2. Seriellen Monitor schliessen, dann `tools/gui_imu_stufen/imu_stufen_live.html` in Chrome oder Edge öffnen → **Verbinden**.
3. Oben steht **«Aktuelle Stufe: 1 – IMU 1 Oberarm»**. Nach dem Einschalten startet der Feather immer in Stufe 1.
   Beim Verbinden startet er **nicht** neu: Er bleibt in seiner Stufe und sucht die IMUs nochmals.
4. Checkliste der Stufe abhaken. Ist alles ok → Knopf **«Stufe 2»** drücken. **Kein neues Hochladen nötig.**
5. Ab Stufe 3: Arm gestreckt halten → **«Referenz setzen»** (oder ab Stufe 4 die Taste) → 1 Sekunde ruhig halten.
   Die Referenz bleibt erhalten, wenn ihr die Stufe wechselt.
6. **IMU null setzen** (Knopf in der IMU-Karte, IMU 2 ab Stufe 2): IMU 1 Sekunde still halten. Der Feather merkt sich
   Neigung und Gyro und zieht sie danach ab: In dieser Lage zeigt die IMU Neigung 0 und Gyro 0. Eine IMU nach der anderen.
   Das Ereignis zeigt, wie gross der Versatz war (notieren!). Gilt bis zum Ausschalten. Danach Referenz neu setzen
   (sie wird beim Null setzen gelöscht, weil sich der Winkel verschiebt).

Ohne GUI geht es auch im Seriellen Monitor (115200 Baud): `1` bis `5` tippen = Stufe wechseln, Enter = Referenz setzen, `a` = IMU 1 null setzen, `b` = IMU 2 null setzen.

## Was ist anders als im richtigen Code?

Absichtlich **einfacher**, damit nichts stört:

- **Winkel nur aus der Beschleunigung** (Neigung Unterarm − Neigung Oberarm). Der richtige Code nutzt zusätzlich den Gyro
  und die Scharnier-Achse des Ellbogens. Darum stört hier z. B. das Drehen der Hand den Winkel. Für den Test reicht es.
- Referenz: einfacher Mittelwert über 1 Sekunde (der richtige Code hat ein Einmessen in 2 Schritten)
- kein Watchdog, kein Fehlermuster am Motor: jeder Fehler kommt **nur einmal** als Ereignis
- der Motor-Treiber wird **erst in Stufe 5** gesucht

## Probleme

| Problem | Was tun |
|---|---|
| GUI zeigt «Stufe 6 – anderer Code» | Auf dem Feather ist noch ein anderer Sketch (z. B. `jointsense_flex`). `imu_stufen.ino` hochladen. |
| «IMU 1 (Oberarm) fehlt» | SDA (GPIO 2), SCL (GPIO 3), 3V3, GND prüfen. AD0 von IMU 1 muss an GND. Dann **«Stufe 1»** nochmals drücken (sucht neu). |
| «IMU 2 (Unterarm) fehlt», IMU 1 geht | AD0 von IMU 2 muss an **3V3** (sonst haben beide die Adresse `0x68`). |
| Beide IMUs fehlen | Gemeinsame Kabel prüfen: SDA, SCL, 3V3, GND. |
| WHO_AM_I ist nicht `0x68` | Kein MPU6050. `0x70` = MPU6500, `0x71` = MPU9250. Wert dem Team melden (offener Punkt «IMU-Typ»). |
| Betrag nicht etwa 1.00 g, obwohl die IMU still liegt | Anderer IMU-Typ oder anderer Messbereich. Dem Team melden. |
| IMU liefert nur 0 | IMU schläft. Der Code erkennt das selbst und weckt sie (Ereignis «… war im Schlafmodus - aufgeweckt (n. Mal)»). Kommt das oft: Wackelkontakt an VCC/GND, die IMU startet dabei neu. Kabel prüfen. |
| Beim Kippen von IMU 2 bewegt sich die blaue Linie | IMUs vertauscht: AD0-Kabel tauschen oder die IMUs umstecken. |
| Stufe 3: Abweichung wird beim Überstrecken **negativ** | Vorzeichen in `abweichungGrad()` in `stufen_logik.h` umdrehen (oder IMU andersherum montieren). |
| Stufe 5: «DRV2605L nicht gefunden» | SDA, SCL, VIN, GND zum DRV2605L prüfen, dann nochmals **«Stufe 5»** drücken (sucht neu). |

## Dateien

- `imu_stufen.ino`: Ablauf, Hardware, Stufen
- `stufen_logik.h`: reine Rechnungen (Neigung, Winkel, Abweichung, Grenzwert mit Hysterese), ohne Arduino-Befehle
- `pins.h`: Taste, LED, DRV2605L als **Kopie** von `jointsense_flex/pins.h`, dazu die IMU-Adressen.
  Ändert sich ein Kabel: README → `jointsense_flex/pins.h` → diese Kopie.

Das ist ein **Test-Werkzeug** und kein Produkt-Code. Es lief nicht durch die Pipeline (Anforderung, Tests, Abnahme).
