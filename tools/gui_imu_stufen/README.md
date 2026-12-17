# GUI für den IMU-Stufen-Test (Arduino Uno oder Feather RP2040)

Mit `imu_stufen_live.html` siehst du im Browser live, was die beiden IMUs messen, und kannst die Stufe wechseln.
Das GUI ist **eine einzige Datei** und braucht **kein Internet**. Es gehört zum Sketch `tools/imu_stufen/imu_stufen.ino` (Feather) und passt auch zur Uno-Version `tools/imu_stufen_uno/imu_stufen_uno.ino`.

Für den alten Uno-Code (`jointsense/jointsense.ino`) gibt es das GUI `tools/gui/jointsense_live.html`.

## Was du brauchst

- **Chrome** oder **Edge** (nur diese Browser können «Web Serial», also mit einem USB-Gerät reden).
- Eines der beiden Boards mit dem passenden Sketch (hochladen macht ein Mensch):
  - Arduino Uno: `tools/imu_stufen_uno/imu_stufen_uno.ino`
  - Feather RP2040: `tools/imu_stufen/imu_stufen.ino`
- Ein USB-Kabel, das Daten überträgt.

## So geht's

1. Board per USB anstecken. **Seriellen Monitor der Arduino IDE schliessen.**
2. `imu_stufen_live.html` doppelklicken (falls ein anderer Browser aufgeht: Rechtsklick → «Öffnen mit» → Chrome oder Edge).
3. Oben bei **«Ich teste auf»** das Board wählen: **Arduino Uno** oder **Feather RP2040**. Der Browser merkt sich die Wahl.
   Danach passen die Pin-Namen, die Checklisten und die Anzahl Stufen zum Board.
4. **«Verbinden»** drücken und das Board auswählen (Uno: «Arduino Uno», Feather: oft «USB Serial Device»).
5. Darunter steht die Stufe, die gerade läuft, z. B. **«Aktuelle Stufe: 1 – IMU 1 Oberarm»**. Der Uno startet beim Verbinden neu, der Feather nicht.
6. Mit den Knöpfen die Stufe wechseln (Uno: 1 bis 6, Feather: 1 bis 8). Die Anleitung zu den Stufen steht in `tools/imu_stufen/README.md`.

## Was du siehst

| Anzeige | Bedeutung |
|---|---|
| IMU-Karte | Status (OK / antwortet nicht), Beschleunigung x, y, z in g, Gyro x, y, z in Grad/s, Betrag, Neigung |
| Betrag | Gesamte Beschleunigung. Liegt die IMU still, ist das etwa **1.00 g** (die Erdanziehung) |
| Neigung | Kippwinkel der IMU, −180° bis +180° (nach «null setzen»: Abweichung von der genullten Lage) |
| «IMU 1/2 null setzen» | IMU 1 s still halten. Danach zeigt sie in dieser Lage Neigung 0 und Gyro 0. Löscht die Referenz |
| Winkel (ab Stufe 3) | Neigung Unterarm − Neigung Oberarm |
| Abweichung (ab Stufe 3) | Winkel minus Referenz. **Positiv = Richtung Überstreckung** |
| Grenzwert (ab Stufe 3) | Grenzwert und ab wann der Alarm wieder ausgeht (Grenzwert − Hysterese), so wie es im laufenden Code steht. «–» = Board hat noch keine Einstellungen geschickt |
| Zu weit / LED / Motor | Alarm (LED = rote LED auf dem Feather, ab Stufe 4, Motor ab Stufe 5). Stufe 8 bei IMU-Ausfall: «Fehlermuster» |
| Diagramm | Stufe 1–2: Neigung der IMUs (blau = Oberarm, orange = Unterarm). Ab Stufe 3: Abweichung mit Grenzwert-Linie. Ab Stufe 6 zusätzlich orange = nur Beschleunigung (zum Vergleich) |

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

- `S,<stufe 1-8>`: welche Stufe läuft
- `G,<grenzwert x10>,<hysterese x10>,<motorstärke 0-127>`
  Grenzwert, Hysterese und die Zahlen in der Checkliste kommen **nur** aus dieser Zeile. Fehlt sie (z. B. alter Code auf dem Board), zeigt das GUI «–» und keine rote Linie.
- `D,<zeit ms>,<IMU 1: ok,ax,ay,az,gx,gy,gz,neigung>,<IMU 2: gleich>,<winkel>,<abweichung>,<zu weit>,<zustand>`:
  50 Mal pro Sekunde. ax/ay/az in tausendstel g, gx/gy/gz in Grad/s, Winkel in Zehntelgrad.
- `V,<abweichung x10>`: ab Stufe 6 vor jeder D-Zeile, die Abweichung nur aus der Beschleunigung
- `E,<text>`: Ereignisse

Zustand in der D-Zeile: 0 Keine Referenz, 1 Bereit, 2 Referenz läuft, 3 IMU-Fehler, 4 Einmessen still halten,
5 Einmessen Knopf drücken, 6 Einmessen frei bewegen, 7 Lage wird gesucht.

Das GUI schickt `1` bis `8` (Stufe wechseln), Enter (Referenz setzen bzw. Einmessen), `a`/`b` (IMU 1/2 null setzen), aber nur, wenn es vorher eine `S`-Zeile gesehen hat.
Kommen viele unbekannte Zeilen und keine `S`-Zeile, läuft ein anderer Sketch: Dann zeigt das GUI «anderer Code».
