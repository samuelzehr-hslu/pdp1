# Stufen-Test für Prototyp 1 (2 IMUs)

Mit diesem Sketch prüft ihr die Hardware **Schritt für Schritt**. Jede Stufe bringt **ein** neues Teil dazu.
Klappt eine Stufe nicht, wisst ihr genau, welches Teil schuld ist. Gleiche Idee wie `tools/flex_stufen/`.

| Stufe | Was neu dazukommt | Was ihr prüft |
|---|---|---|
| 1 IMU 1 Oberarm | nur IMU 1 (`0x68`): Beschleunigung, Gyro, Neigung | Wird sie gefunden? Welcher Chip (WHO_AM_I)? Still = 1.00 g? Neigung stimmt beim Kippen? |
| 2 IMU 2 Unterarm | + IMU 2 (`0x69`) | Wird sie gefunden? Bewegt sich beim Kippen von IMU 2 nur ihre Linie (nicht vertauscht)? |
| 3 Grenzwert | Winkel = Neigung Unterarm − Neigung Oberarm, Referenz setzen, Grenzwert 3° mit Hysterese 2° | Wird «Zu weit» beim Überstrecken rot? Ist die Abweichung beim Überstrecken **positiv**? |
| 4 Taste + LED | Taste D2 setzt die Referenz, **LED «L» auf dem Arduino** leuchtet bei «zu weit» | Reagiert die Taste? Leuchtet die LED zur gleichen Zeit wie «Zu weit» im GUI? |
| 5 Motor | Vibrationsmotor an D9, vibriert bei «zu weit» | Vibriert der Motor? Hört er wieder auf? |
| 6 Komplett | der richtige Code `jointsense/jointsense.ino` mit dem GUI `tools/gui/` | Ganzer Ablauf mit Sensorfusion, Einmessen in 2 Schritten, Ausfall-Erkennung |

## So geht's

1. **Einmal hochladen** (macht ein Mensch, nicht Claude): Arduino IDE → `tools/imu_stufen/imu_stufen.ino` öffnen →
   Board «Arduino Uno» (oder Nano) → Hochladen.
2. Seriellen Monitor schliessen, dann `tools/gui_imu_stufen/imu_stufen_live.html` in Chrome oder Edge öffnen → **Verbinden**.
3. Der Arduino startet beim Verbinden neu (etwa 2 s). Dann steht oben **«Aktuelle Stufe: 1 – IMU 1 Oberarm»**.
4. Checkliste der Stufe abhaken. Ist alles ok → Knopf **«Stufe 2»** drücken. **Kein neues Hochladen nötig.**
5. Ab Stufe 3: Arm gestreckt halten → **«Referenz setzen»** (oder ab Stufe 4 die Taste) → 1 Sekunde ruhig halten.
   Die Referenz bleibt erhalten, wenn ihr die Stufe wechselt (aber nicht, wenn der Arduino neu startet).
6. Nach Stufe 5: `jointsense/jointsense.ino` hochladen = Stufe 6, dazu das GUI `tools/gui/jointsense_live.html`.

Ohne GUI geht es auch im Seriellen Monitor (115200 Baud): `1` bis `5` tippen = Stufe wechseln, Enter = Referenz setzen.

## Was ist anders als im richtigen Code?

Absichtlich **einfacher**, damit nichts stört:

- **Winkel nur aus der Beschleunigung** (Neigung Unterarm − Neigung Oberarm). Der richtige Code nutzt zusätzlich den Gyro
  und die Scharnier-Achse des Ellbogens. Darum stört hier z. B. das Drehen der Hand den Winkel. Für den Test reicht es.
- Referenz: einfacher Mittelwert über 1 Sekunde (der richtige Code hat ein Einmessen in 2 Schritten)
- kein Fehlermuster am Motor: jeder Fehler kommt **nur einmal** als Ereignis
- die LED ist die eingebaute LED «L» (D13), weil der Pin für die echte Status-LED noch offen ist

## Probleme

| Problem | Was tun |
|---|---|
| GUI zeigt «Stufe 6 – Komplett» | Auf dem Arduino ist noch der richtige Code. `imu_stufen.ino` hochladen. |
| «IMU 1 (Oberarm) fehlt» | SDA → A4, SCL → A5, VCC → 3V3, GND prüfen. AD0 von IMU 1 muss an GND. Dann **«Stufe 1»** nochmals drücken (sucht neu). |
| «IMU 2 (Unterarm) fehlt», IMU 1 geht | AD0 von IMU 2 muss an **3V3** (sonst haben beide die Adresse `0x68`). |
| Beide IMUs fehlen | Gemeinsame Kabel prüfen: SDA, SCL, 3V3, GND. |
| WHO_AM_I ist nicht `0x68` | Kein MPU6050. `0x70` = MPU6500, `0x71` = MPU9250. Wert dem Team melden (offener Punkt «IMU-Typ»). |
| Betrag nicht etwa 1.00 g, obwohl die IMU still liegt | Anderer IMU-Typ oder anderer Messbereich. Dem Team melden. |
| IMU liefert nur 0 | IMU schläft. Stufe nochmals drücken (weckt sie auf). |
| Beim Kippen von IMU 2 bewegt sich die blaue Linie | IMUs vertauscht: AD0-Kabel tauschen oder die IMUs umstecken. |
| Stufe 3: Abweichung wird beim Überstrecken **negativ** | Vorzeichen in `abweichungGrad()` in `stufen_logik.h` umdrehen (oder IMU andersherum montieren). |
| Stufe 5: Motor vibriert nicht | Treiber an 5V und GND? D9 → IN1, D8 → IN2? Motor an OUT A / OUT B? |

## Dateien

- `imu_stufen.ino`: Ablauf, Hardware, Stufen
- `stufen_logik.h`: reine Rechnungen (Neigung, Winkel, Abweichung, Grenzwert mit Hysterese), ohne Arduino-Befehle
- `pins.h`: **Kopie** von `jointsense/pins.h` plus Test-LED. Ändert sich ein Kabel: README → `jointsense/pins.h` → diese Kopie.

Das ist ein **Test-Werkzeug** und kein Produkt-Code. Es lief nicht durch die Pipeline (Anforderung, Tests, Abnahme).
