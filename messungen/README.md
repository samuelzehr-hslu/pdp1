# Messungen (Aufzeichnungen aus den Stufen-GUIs)

Hier landen die Aufzeichnungen, die ihr in den Stufen-GUIs mit **«● Aufzeichnung starten»** macht.
Die Dateien kommen mit Commit + Push auf GitHub, damit das ganze Team sie auswerten kann.

| Ordner | Kommt aus |
|---|---|
| `imu/` | `tools/gui_imu_stufen/imu_stufen_live.html` (IMU-Konzept auf dem Feather) |
| `flex/` | `tools/gui_flex/jointsense_flex_live.html` (Flex-Sensor, Stufen-Test und kompletter Code) |

Andere Messdaten, Logs und Experimente gehören weiterhin nach `scratch/` (nicht auf GitHub).

## So nehmt ihr auf

1. GUI öffnen und verbinden.
2. **Testname** eintragen (Pflicht, z. B. «IMU2 kippen»), wenn ihr wollt auch eine **Notiz** (z. B. «linker Arm, x-Achse entlang Arm»).
3. **«● Aufzeichnung starten»** drücken. Daneben läuft die Zeit mit.
4. Testen, Stufen wechseln, Referenz setzen … Alles wird mitgeschrieben.
5. **«■ Stoppen und speichern»** drücken.
   Beim ersten Mal fragt der Browser nach einem Ordner: **diesen Ordner `messungen/`** wählen und «Änderungen zulassen».
   Das GUI legt die Datei selbst in `imu/` bzw. `flex/` ab. Bis ihr die Seite neu ladet, fragt es nicht mehr nach.
6. Auf GitHub hochladen: Commit + Push (in GitHub Desktop, mit `git`, oder Claude ausdrücklich darum bitten).

Nach **30 Minuten** stoppt und speichert das GUI von selbst (sonst wird die Datei zu gross).
Klappt das Speichern im Ordner nicht (anderer Browser, abgebrochen), wird die Datei **heruntergeladen**.
Sie heisst dann z. B. `imu_2026-11-27_14-55_stufe2_IMU2-kippen.csv`: In den passenden Unterordner verschieben und `imu_` vorne weglöschen.

## Dateiname

`2026-11-27_14-55_stufe2_IMU2-kippen.csv` = Datum, Uhrzeit beim Start, Stufe der ersten Messung, Testname.

- Umlaute und Sonderzeichen im Testnamen werden ersetzt (ü → ue, Leerzeichen → `-`).
- Gibt es den Namen schon, hängt das GUI `_2`, `_3` usw. an. Es wird nie etwas überschrieben.
- `ohne-stufe` heisst: In der Aufzeichnung ist keine einzige Messung (z. B. nicht verbunden).

## Inhalt

CSV-Datei mit `;` zwischen den Spalten und `.` als Dezimalpunkt. Eine Zeile pro Messung (50 pro Sekunde).
Dazwischen stehen **Aktionen**: Zeilen, in denen nur `pc_ms`, `stufe` und `ereignis` gefüllt sind, z. B.:

- `Testname: …` und `Notiz: …` (die ersten Zeilen)
- `Feather: …`: Ereignis vom Feather, z. B. «Feather: IMU 1 (Oberarm) gefunden - WHO_AM_I 0x68»
- `Feather meldet Stufe 3`: Stufenwechsel
- `GUI: …`: Knopf im GUI gedrückt, z. B. «GUI: Referenz setzen gedrückt»
- `Aufzeichnung gestoppt`

Gemeinsame Spalten:

| Spalte | Bedeutung |
|---|---|
| `pc_ms` | Millisekunden seit Start der Aufzeichnung (Uhr vom PC) |
| `feather_ms` | Zeit vom Feather (`millis()`), leer bei Aktionen |
| `stufe` | IMU: Stufe 1–8. Flex: 1–4, 5 = kompletter Code. Leer = noch unbekannt |
| `zustand` | Nummer, Text siehe GUI-README (IMU: 0 Keine Referenz, 1 Bereit, 2 Referenz läuft, 3 IMU-Fehler, 4–6 Einmessen, 7 Lage wird gesucht) |
| `ereignis` | Text der Aktion, leer bei Messungen |

Nur `imu/`:

| Spalte | Bedeutung |
|---|---|
| `imu1_ok`, `imu2_ok` | 1 = IMU hat geantwortet, 0 = nicht (dann sind ihre Werte leer) |
| `imuN_ax_g`, `_ay_g`, `_az_g` | Beschleunigung in g (still liegend ist der Betrag etwa 1.00) |
| `imuN_gx_dps`, `_gy_dps`, `_gz_dps` | Drehgeschwindigkeit (Gyro) in Grad pro Sekunde |
| `imuN_neigung_grad` | Neigung in Grad (−180 bis +180) |
| `winkel_grad` | Neigung Unterarm − Neigung Oberarm (ab Stufe 3) |
| `abweichung_grad` | Abweichung von der Referenz, positiv = Richtung Überstreckung (ab Stufe 3) |
| `abweichung_einfach_grad` | Nur ab Stufe 6: Abweichung nur aus der Beschleunigung, zum Vergleich mit `abweichung_grad` |
| `zu_weit` | 1 = Alarm (LED ab Stufe 4, Motor ab Stufe 5) |

Nur `flex/`:

| Spalte | Bedeutung |
|---|---|
| `adc` | ADC-Rohwert 0–4095 |
| `widerstand_ohm` | Widerstand des Flex-Sensors (0 = ungültiger Messwert) |
| `abweichung_prozent` | Abweichung von der Referenz in %, positiv = Richtung Überstreckung |
| `zu_weit_motor` | Stufen-Test: 1 = Alarm «zu weit». Kompletter Code (Stufe 5): 1 = Motor an |

## Auswerten

**Excel:** Daten → Aus Text/CSV → Datei wählen → Trennzeichen «Semikolon». Umlaute stimmen (die Datei ist UTF-8).

**Python** (z. B. Winkel über die Zeit zeichnen):

```python
import pandas as pd
import matplotlib.pyplot as plt

daten = pd.read_csv("messungen/imu/2026-11-27_14-55_stufe2_IMU2-kippen.csv", sep=";")
messungen = daten[daten["ereignis"].isna()]      # nur Messzeilen, ohne Aktionen
aktionen = daten[daten["ereignis"].notna()]      # nur Aktionen

plt.plot(messungen["pc_ms"] / 1000, messungen["imu1_neigung_grad"], label="IMU 1")
plt.plot(messungen["pc_ms"] / 1000, messungen["imu2_neigung_grad"], label="IMU 2")
plt.xlabel("Zeit (s)"); plt.ylabel("Neigung (Grad)"); plt.legend(); plt.show()
print(aktionen[["pc_ms", "ereignis"]])
```

Grösse: etwa 0,3 MB pro Minute (IMU) bzw. 0,1 MB pro Minute (Flex), 30 Minuten also höchstens etwa 10 MB.
GitHub erlaubt bis 100 MB pro Datei.
