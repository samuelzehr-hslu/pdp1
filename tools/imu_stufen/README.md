# Stufen-Test für das IMU-Konzept (Feather RP2040)

Mit diesem Sketch prüft ihr **Schritt für Schritt** zuerst die Hardware (Stufe 1–5) und dann die Logik (Stufe 6–8).
Jede Stufe bringt **ein** neues Teil dazu. Klappt eine Stufe nicht, wisst ihr genau, was schuld ist. Gleiche Idee wie `tools/flex_stufen/`,
gleiches Board (Adafruit Feather RP2040), gleiche Taste, LED und gleicher Motor-Treiber (DRV2605L).
Denselben Test gibt es auch für den **Arduino Uno / Nano**: `tools/imu_stufen_uno/`.

| Stufe | Was neu dazukommt | Was ihr prüft |
|---|---|---|
| 1 IMU 1 Oberarm | nur IMU 1 (`0x68`): Beschleunigung, Gyro, Neigung | Wird sie gefunden? Welcher Chip (WHO_AM_I)? Still = 1.00 g? Neigung stimmt beim Kippen? |
| 2 IMU 2 Unterarm | + IMU 2 (`0x69`) | Wird sie gefunden? Bewegt sich beim Kippen von IMU 2 nur ihre Linie (nicht vertauscht)? |
| 3 Grenzwert | Winkel = Neigung Unterarm − Neigung Oberarm, Referenz setzen, Grenzwert 1° mit Hysterese 2° (aus erst unter −1°, also leicht beugen) | Wird «Zu weit» beim Überstrecken rot? Ist die Abweichung beim Überstrecken **positiv**? |
| 4 Taste + LED | Taste D5 setzt die Referenz, **rote LED auf dem Feather** leuchtet bei «zu weit» | Reagiert die Taste? Leuchtet die LED zur gleichen Zeit wie «Zu weit» im GUI? |
| 5 Motor | DRV2605L, Motor vibriert bei «zu weit» | Wird der DRV2605L gefunden? Vibriert der Motor? Hört er wieder auf? |
| 6 Gyro | Winkel aus Beschleunigung **und** Gyro | Bleibt der Winkel bei Rucken ruhiger? Läuft er nach 1 Minute weg? |
| 7 Einmessen *(nur Feather)* | Einmessen in 2 Schritten und Winkel mit der **echten Logik der Firmware** | Klappt das Einmessen? Stimmt der Winkel auch, wenn ihr die Hand dreht? Fehlalarme? |
| 8 Sicherheit *(nur Feather)* | + Fehlervibration, wenn eine IMU ausfällt | Kabel ziehen: Merkt es das Gerät? Warnt es nach dem Einstecken wieder? |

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

Ohne GUI geht es auch im Seriellen Monitor (115200 Baud): `1` bis `8` tippen = Stufe wechseln, Enter = Referenz setzen (ab Stufe 7: Einmessen), `a` = IMU 1 null setzen, `b` = IMU 2 null setzen.

## Ab Stufe 7: Einmessen

Die Taste (oder der Knopf **«Einmessen starten / weiter»**) führt durch zwei Schritte:

1. Drücken, Arm **hängen lassen und still halten**, bis es kurz vibriert («Schritt 1 fertig»).
2. Nochmals drücken, dann den Arm **beugen**, den **Oberarm bewegen** und die **Hand drehen**, in beliebiger Reihenfolge.
   Bei «Letztes Ereignis» steht der Fortschritt. Bei «Referenz gesetzt» ist es fertig.

Im Diagramm sind ab Stufe 6 **zwei Linien**: blau = die bessere Rechnung, orange = nur Beschleunigung.
So seht ihr direkt, was die Logik bringt. Die Aufzeichnung speichert beide.

## Vor dem Messen am Arm einstellen

Punkt 1 und 2 braucht es für Stufe 3–6 (und für die orange Linie). Ab Stufe 7 findet das Gerät beides selbst.

1. **Scharnier-Achse finden** (die Achse, um die sich der Ellbogen dreht): Arm beugen und strecken und im GUI schauen,
   welcher Wert (ax, ay, az) bei jeder IMU fast **gleich bleibt**. Diese Achse oben in der `.ino` bei
   `SCHARNIER_ACHSE` eintragen (Standard: Y bei beiden) und neu hochladen.
2. **Richtung prüfen** (Stufe 3): Beim Überstrecken muss die Abweichung **positiv** sein. Sonst `RICHTUNG`
   in `stufen_logik.h` auf `-1.0f` setzen und neu hochladen.
3. **Richtig bewegen:** Unterarm nach oben und unten bewegen, so dass die Scharnier-Achse etwa **waagrecht** liegt.
   Bewegt sich der Arm flach wie beim Tischwischen, kann dieser Test den Winkel nicht messen.
4. **Langsam bewegen und zum Ablesen still halten.** Schon ein kleiner Ruck (0.05 g) verfälscht den Winkel um etwa 3°,
   also so viel wie der Grenzwert.
5. Für Messungen **«Aufzeichnung starten»** drücken und die Datei in `messungen/imu/` ablegen.

## Was ist anders als im richtigen Code?

| Stufe | Winkel | Vergleich zur Firmware `jointsense/` |
|---|---|---|
| 1–5 | nur Beschleunigung | Stark vereinfacht: Rucke und Handdrehen verfälschen den Winkel |
| 6 | Beschleunigung + Gyro, Drehachse von Hand | Zwischenschritt: Rucke stören weniger, Handdrehen stört noch |
| 7 | **gleicher Code** (`logik.cpp`) | Winkel, Einmessen und Warnregel wie die Firmware |
| 8 | **gleicher Code** | dazu die Fehlervibration bei IMU-Ausfall |

Auch in Stufe 8 anders: Der Motor läuft über den DRV2605L (Firmware: Pin mit PWM), die Meldungen ans GUI sind andere,
und es läuft auf dem Feather. Besteht Stufe 8, funktioniert also die **Logik**. Die Firmware selbst ist damit noch nicht getestet.

## Probleme

| Problem | Was tun |
|---|---|
| GUI zeigt «anderer Code» | Auf dem Feather ist noch ein anderer Sketch (z. B. `jointsense_flex`). `imu_stufen.ino` hochladen. |
| Einmessen bricht ab | Die Meldung nennt den Grund (z. B. «Hand zu wenig gedreht»). Nochmals drücken und diese Bewegung grösser machen. |
| «IMU 1 (Oberarm) fehlt» | SDA (GPIO 2), SCL (GPIO 3), 3V3, GND prüfen. AD0 von IMU 1 muss an GND. Dann **«Stufe 1»** nochmals drücken (sucht neu). |
| «IMU 2 (Unterarm) fehlt», IMU 1 geht | AD0 von IMU 2 muss an **3V3** (sonst haben beide die Adresse `0x68`). |
| Beide IMUs fehlen | Gemeinsame Kabel prüfen: SDA, SCL, 3V3, GND. |
| WHO_AM_I ist nicht `0x68` | Kein MPU6050. `0x70` = MPU6500, `0x71` = MPU9250. Wir verwenden die MPU6050, also Wert dem Team melden. |
| Betrag nicht etwa 1.00 g, obwohl die IMU still liegt | Anderer IMU-Typ oder anderer Messbereich. Dem Team melden. |
| IMU liefert nur 0 | IMU schläft. Der Code erkennt das selbst und weckt sie (Ereignis «… war im Schlafmodus - aufgeweckt (n. Mal)»). Kommt das oft: Wackelkontakt an VCC/GND, die IMU startet dabei neu. Kabel prüfen. |
| Beim Kippen von IMU 2 bewegt sich die blaue Linie | IMUs vertauscht: AD0-Kabel tauschen oder die IMUs umstecken. |
| Stufe 3: Abweichung wird beim Überstrecken **negativ** | `RICHTUNG` in `stufen_logik.h` auf `-1.0f` setzen (oder IMU andersherum montieren). |
| Stufe 5: «DRV2605L nicht gefunden» | SDA, SCL, VIN, GND zum DRV2605L prüfen, dann nochmals **«Stufe 5»** drücken (sucht neu). |

## Dateien

- `imu_stufen.ino`: Ablauf, Hardware, Stufe 1–5
- `stufe_6_gyro.ino`, `stufen_7_8.ino`: die Stufen 6 bis 8
- `logik.h`, `logik.cpp`: **unveränderte Kopie** aus `jointsense/`. Ändert sich dort die Logik, neu kopieren.
- `stufen_logik.h`: einfache Rechnungen für Stufe 1–6 (Neigung, Winkel, Gyro dazu), ohne Arduino-Befehle
- `pins.h`: Taste, LED, DRV2605L als **Kopie** von `jointsense_flex/pins.h`, dazu die IMU-Adressen.
  Ändert sich ein Kabel: README → `jointsense_flex/pins.h` → diese Kopie.

Das ist ein **Test-Werkzeug** und kein Produkt-Code. Es lief nicht durch die Pipeline (Anforderung, Tests, Abnahme).
