# flex_ino_pruefen.py  (REQ-009, nur Tests)
# Übersetzt den echten Sketch jointsense_flex/jointsense_flex.ino mit der Attrappe in diesem Ordner
# und startet ino_lauf_flex.cpp. Es wird nichts aufs Board geladen.
# Aufruf aus dem Hauptordner:  python docs/tests/flex_ino_host/flex_ino_pruefen.py   (Mac/Linux: python3)
# Exit-Code 0 = ok, 1 = Fehler, 2 = nicht geprüft (kein Compiler).
import glob
import os
import re
import shutil
import subprocess
import sys

HIER = os.path.dirname(os.path.abspath(__file__))
HAUPT = os.path.dirname(os.path.dirname(os.path.dirname(HIER)))
FLEX = os.path.join(HAUPT, "jointsense_flex")
AUSGABE = os.path.join(HAUPT, "scratch", "flex_ino")


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8")
    except Exception:
        pass
    compiler = next((n for n in ("g++", "clang++", "c++") if shutil.which(n)), None)
    if compiler is None:
        print("nicht geprüft: kein C++-Compiler (siehe /einrichten)")
        sys.exit(2)
    os.makedirs(AUSGABE, exist_ok=True)

    with open(os.path.join(FLEX, "jointsense_flex.ino"), encoding="utf-8") as f:
        ino = f.read()
    # Die Arduino IDE ergänzt selbst eine Liste aller Funktionen. Das machen wir hier nach.
    muster = re.compile(r"^((?:void|bool|int|long|float|uint8_t|uint32_t)\s+\w+\([^;{}]*\))\s*\{", re.M)
    liste = "".join(m.group(1) + ";\n" for m in muster.finditer(ino))
    erste = muster.search(ino).start()
    zeile = ino[:erste].count("\n") + 1
    sketch = '#include "Arduino.h"\n#line 1 "jointsense_flex.ino"\n' + ino[:erste] + liste
    sketch += '#line %d "jointsense_flex.ino"\n' % zeile + ino[erste:]
    with open(os.path.join(AUSGABE, "sketch.inc"), "w", encoding="utf-8") as f:
        f.write(sketch)

    programm = os.path.join(AUSGABE, "ino_lauf_flex" + (".exe" if os.name == "nt" else ""))
    befehl = [compiler, "-std=c++11", "-Wall", "-Wextra",
              "-I", HIER, "-I", AUSGABE, "-I", FLEX, "-I", os.path.join(HAUPT, "docs", "tests", "logik_flex"),
              os.path.join(HIER, "ino_lauf_flex.cpp")] + glob.glob(os.path.join(FLEX, "*.cpp")) + ["-o", programm]
    if subprocess.run(befehl).returncode != 0:
        print("  FEHLER  Übersetzen fehlgeschlagen")
        sys.exit(1)
    sys.exit(subprocess.run([programm], timeout=60).returncode)


main()
