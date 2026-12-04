# GUI für den IMU-Stufen-Test (Feather RP2040)

Mit `imu_stufen_live.html` siehst du im Browser live, was die beiden IMUs messen, und kannst die Stufe wechseln.
Das GUI ist **eine einzige Datei** und braucht **kein Internet**. Es gehört zum Sketch `tools/imu_stufen/imu_stufen.ino`.

Für den alten Uno-Code (`jointsense/jointsense.ino`) gibt es das GUI `tools/gui/jointsense_live.html`.

## Was du brauchst

- **Chrome** oder **Edge** (nur diese Browser können «Web Serial», also mit einem USB-Gerät reden).
- Den Feather RP2040 mit `tools/imu_stufen/imu_stufen.ino` (hochladen macht ein Mensch).
- Ein USB-Kabel, das Daten überträgt.

## So geht's

1. Feather per USB anstecken. **Seriellen Monitor der Arduino IDE schliessen.**
2. `imu_stufen_live.html` doppelklicken (falls ein anderer Browser aufgeht: Rechtsklick → «Öffnen mit» → Chrome oder Edge).
3. **«Verbinden»** drücken und den Feather auswählen (oft «USB Serial Device» oder «Feather RP2040»).
4. Oben steht die Stufe, die gerade läuft, z. B. **«Aktuelle Stufe: 1 – IMU 1 Oberarm»**. Der Feather startet beim Verbinden nicht neu.
5. Mit den Knöpfen **Stufe 1 bis 5** wechseln. Die Anleitung zu den Stufen steht in `tools/imu_stufen/README.md`.

## Was du siehst

| Anzeige | Bedeutung |
|---|---|
| IMU-Karte | Status (OK / antwortet nicht), Beschleunigung x, y, z in g, Gyro x, y, z in Grad/s, Betrag, Neigung |
| Betrag | Gesamte Beschleunigung. Liegt die IMU still, ist das etwa **1.00 g** (die Erdanziehung) |
| Neigung | Kippwinkel der IMU, −90° bis +90° (nach «null setzen»: Abweichung von der genullten Lage) |
| «IMU 1/2 null setzen» | IMU 1 s still halten. Danach zeigt sie in dieser Lage Neigung 0 und Gyro 0. Löscht die Referenz |
| Winkel (ab Stufe 3) | Neigung Unterarm − Neigung Oberarm |
| Abweichung (ab Stufe 3) | Winkel minus Referenz. **Positiv = Richtung Überstreckung** |
| Zu weit / LED / Motor | Alarm (LED = rote LED auf dem Feather). Im Stufen-Test sind diese drei immer gleich (LED ab Stufe 4, Motor ab Stufe 5) |
| Diagramm | Stufe 1–2: Neigung der IMUs (blau = Oberarm, orange = Unterarm). Ab Stufe 3: Abweichung mit Grenzwert-Linie |

## Aufzeichnen (Messverlauf als Datei)

1. **Testname** eintragen (Pflicht, z. B. «IMU2 kippen»), wenn ihr wollt auch eine **Notiz**.
2. **«● Aufzeichnung starten»** drücken. Daneben laufen Zeit und Anzahl Zeilen mit.
3. Testen. Alle Messungen, Ereignisse vom Feather, Stufenwechsel und Knopfdrücke werden mitgeschrieben.
4. **«■ Stoppen und speichern»** drücken. Beim ersten Mal den Ordner **`messungen/`** im Repo wählen.
   Die Datei landet dann in `messungen/imu/`, z. B. `2026-11-27_14-55_stufe2_IMU2-kippen.csv`.
5. Auf GitHub: Commit + Push.

Nach 30 Minuten stoppt und speichert das GUI von selbst. Klappt das Speichern im Ordner nicht, wird die Datei heruntergeladen.
Dateiformat, Spalten und Auswertung mit Excel oder Python: `messungen/README.md`.

## Technik (für Neugierige)

Der Feather schickt Textzeilen mit 115200 Baud:

- `S,<stufe 1-5>`: welche Stufe läuft
- `G,<grenzwert x10>,<hysterese x10>,<motorstärke 0-127>`
- `D,<zeit ms>,<IMU 1: ok,ax,ay,az,gx,gy,gz,neigung>,<IMU 2: gleich>,<winkel>,<abweichung>,<zu weit>,<zustand>`:
  50 Mal pro Sekunde. ax/ay/az in tausendstel g, gx/gy/gz in Grad/s, Winkel in Zehntelgrad.
- `E,<text>`: Ereignisse

Das GUI schickt `1` bis `5` (Stufe wechseln), Enter (Referenz setzen), `a`/`b` (IMU 1/2 null setzen), aber nur, wenn es vorher eine `S`-Zeile gesehen hat.
Kommen viele unbekannte Zeilen und keine `S`-Zeile, läuft ein anderer Sketch: Dann zeigt das GUI «Stufe 6 – anderer Code».
