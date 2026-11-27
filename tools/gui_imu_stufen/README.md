# GUI für den IMU-Stufen-Test (Prototyp 1)

Mit `imu_stufen_live.html` siehst du im Browser live, was die beiden IMUs messen, und kannst die Stufe wechseln.
Das GUI ist **eine einzige Datei** und braucht **kein Internet**. Es gehört zum Sketch `tools/imu_stufen/imu_stufen.ino`.

Für den kompletten Code (`jointsense/jointsense.ino`) gibt es das GUI `tools/gui/jointsense_live.html`.

## Was du brauchst

- **Chrome** oder **Edge** (nur diese Browser können «Web Serial», also mit einem USB-Gerät reden).
- Den Arduino mit `tools/imu_stufen/imu_stufen.ino` (hochladen macht ein Mensch).
- Ein USB-Kabel, das Daten überträgt.

## So geht's

1. Arduino per USB anstecken. **Seriellen Monitor der Arduino IDE schliessen.**
2. `imu_stufen_live.html` doppelklicken (falls ein anderer Browser aufgeht: Rechtsklick → «Öffnen mit» → Chrome oder Edge).
3. **«Verbinden»** drücken und den Arduino auswählen (oft «USB-SERIAL CH340» oder «Arduino Uno»).
4. Der Arduino startet neu, nach etwa 2 s steht oben **«Aktuelle Stufe: 1 – IMU 1 Oberarm»**.
5. Mit den Knöpfen **Stufe 1 bis 5** wechseln. Die Anleitung zu den Stufen steht in `tools/imu_stufen/README.md`.

## Was du siehst

| Anzeige | Bedeutung |
|---|---|
| IMU-Karte | Status (OK / antwortet nicht), Beschleunigung x, y, z in g, Gyro x, y, z in Grad/s, Betrag, Neigung |
| Betrag | Gesamte Beschleunigung. Liegt die IMU still, ist das etwa **1.00 g** (die Erdanziehung) |
| Neigung | Kippwinkel der IMU, −90° bis +90° |
| Winkel (ab Stufe 3) | Neigung Unterarm − Neigung Oberarm |
| Abweichung (ab Stufe 3) | Winkel minus Referenz. **Positiv = Richtung Überstreckung** |
| Zu weit / LED / Motor | Alarm. Im Stufen-Test sind diese drei immer gleich (LED ab Stufe 4, Motor ab Stufe 5) |
| Diagramm | Stufe 1–2: Neigung der IMUs (blau = Oberarm, orange = Unterarm). Ab Stufe 3: Abweichung mit Grenzwert-Linie |

## Technik (für Neugierige)

Der Arduino schickt Textzeilen mit 115200 Baud:

- `S,<stufe 1-5>`: welche Stufe läuft
- `G,<grenzwert x10>,<hysterese x10>,<motorstärke 0-255>`
- `D,<zeit ms>,<IMU 1: ok,ax,ay,az,gx,gy,gz,neigung>,<IMU 2: gleich>,<winkel>,<abweichung>,<zu weit>,<zustand>`:
  50 Mal pro Sekunde. ax/ay/az in tausendstel g, gx/gy/gz in Grad/s, Winkel in Zehntelgrad.
- `E,<text>`: Ereignisse

Das GUI schickt `1` bis `5` (Stufe wechseln) und Enter (Referenz setzen), aber nur, wenn es vorher eine `S`-Zeile gesehen hat.
Kommen viele unbekannte Zeilen und keine `S`-Zeile, läuft wohl der komplette Code: Dann zeigt das GUI «Stufe 6 – Komplett».
