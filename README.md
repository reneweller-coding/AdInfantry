# Headcount

Ein Gate-Shooter für Windows, das Steam Deck und Android: Ein Trupp blauer Spielzeugsoldaten steht am Ende einer Schlucht, aus der
Tausende Rote anrücken. Links laufen Tore mit neuen Kameraden vorbei, rechts steht eine Sperre mit Lebenspunkten vor den
großen Toren, in der Mitte kommt die Masse. Geschossen wird von allein; entschieden wird, wo man wann steht.

![Level 2: Rote Flut](docs/rote-flut.jpg)
![Der Riese wirft einen Felsen](docs/riese.jpg)
![Der Eisriese friert Tore ein](docs/eis.jpg)
![Der Feuerriese legt eine Feuerspur](docs/feuer.jpg)
![Durchmarsch: drei Wege zur nächsten Etappe](docs/weg.jpg)
![Zu zweit an einem Gerät](docs/zu-zweit.jpg)
![Kartenwahl im Endlosmodus](docs/karten.jpg)
![Auf dem Handy: Pause oben links, Luftschlag unten rechts](docs/handy.jpg)

C++20 auf raylib 5.5 und OpenGL 3.3 (Android: OpenGL ES 3.0). Figuren, Mauern und Geräusche werden im Programm berechnet; außer der Schrift und der
Musik gibt es keine Dateien. „Headcount“ ist ein Arbeitstitel.

- 20 Level in vier Welten (Schlucht, Wüste, Gletscher, Glut) mit 4.000 bis 40.000 Gegnern, je drei Sterne für Sieg, wenige Gefallene und eine Aufgabe
- Durchmarsch: fünf Etappen mit demselben Trupp, dazwischen einer von drei Wegen
- Endlosmodus mit Kartenwahl nach jeder Welle, Tageslauf mit wechselnden Sonderregeln und kopierbarem Ergebnis, zu zweit an einem Gerät
- drei Schwierigkeitsgrade mit eigenen Sternen und Bestwerten
- vier Riesen mit eigenen Regeln (Stein, Sand, Eis, Feuer), Schildträger, Ausbrecher in den Seitenkanälen, Pulverfässer, Stahltüren
- Doppeltore, Scharfschützen, Flammenwerfer, Sanitäter, Schnellfeuer, Luftschlag, Ausrüstung für gewonnene Sterne
- Grafikstufe von Hand oder automatisch nach der Bildrate
- 24 Erfolge und eine Statistik
- Tastatur, Gamepad, Maus und Finger; Deutsch und Englisch

## Bauen

| Was | Befehl |
| --- | --- |
| einrichten (einmal) | `cmake --preset msvc` |
| Windows | `bash tools/build.sh` oder `cmake --build --preset msvc`; das Spiel liegt dann in `bin/msvc` |
| Linux / Steam Deck | `MSYS_NO_PATHCONV=1 wsl -d Ubuntu-22.04 -- bash /mnt/g/Tools/Games/Headcount/tools/build_linux.sh` |
| Android | `tools\build_android.ps1` (PowerShell; ohne Gradle, Werkzeuge in `C:\Android-Buildtools`); das Paket liegt dann in `bin/android` |
| Pakete nach `dist/` | `python tools/pack.py` |
| Icon | `python tools/make_icon.py` |
| Musik | `tools/make_music.py` (ACE-Step über den AudioGenerator, siehe Kopf der Datei) |

## Prüfen

| Was | Befehl |
| --- | --- |
| Regeln, Masse, Bildraten, alle Level in allen Graden | `ctest --preset msvc -j 10` |
| Menüs und Steuerung mit echten Tasten, verstecktes Fenster | `python tools/drive.py` |
| Bildzeiten | `python tools/bench.py` |
| Handyseiten am Rechner, die Maus ist der Finger | `Headcount.exe --touch --inset 80 --size 1560x720` |
| Grafik der Android-Fassung ohne Handy (OpenGL ES unter Linux) | `tools/build_gles.sh`, siehe Kopf der Datei |
| Android-Fassung mit Startoptionen | `adb shell setprop debug.headcount "'--level 5 --skip 20'"`, danach die App neu starten |
| Bilder | `python tools/shots.py ORDNER name="--level 6 --demo --skip 25 --shot-at 1"` |

Alles, was die Grafikkarte braucht, läuft über `python ../gpu_card.py run --label "..." -- ...`. Testläufe zeigen kein
Fenster und fassen den Spielstand nicht an.

## Schwierigkeit

Kein Wert ist geraten: `tools/tune.sh` sucht für jedes Level die Stärke der Kolonne, bei der ein mittelmäßiger und ein guter
Computerspieler gerade noch gewinnen. Daraus folgen die Grade: Leicht liegt bei der Hälfte der Grenze des
mittelmäßigen, Normal bei 82 %, Schwer bei 88 % der Grenze des guten; zu zweit kommt der gemessene Faktor für zwei Spieler
dazu. `tools/par.sh` misst danach Gefallene und Aufgaben; daraus werden die Bedingungen für den zweiten und dritten Stern.
`tools/put_limits.py` trägt beides in `src/Level.cpp` ein.

Der Durchmarsch wird Etappe für Etappe gemessen: `Headcount --march-tune` sucht die Stärke, bei der neun von zehn
Computerspielern durchkommen, mit den Trupps, die dort wirklich ankommen; die Werte stehen in `src/March.cpp`.
`Headcount --march-par` spielt danach ganze Märsche und vergleicht die Wege. Wer an den Regeln in `src/World.cpp` dreht, misst neu.

## Aufbau

| Datei | Inhalt |
| --- | --- |
| `src/World` | die Regeln: Trupp, Kugeln, Masse, Tore, Riesen; ohne Fenster lauffähig |
| `src/Level` | die Level, die Grade, der endlose Modus, der Tageslauf |
| `src/March`, `src/GameMarch.cpp` | der Durchmarsch: Etappen, Wege, Seiten |
| `src/Deeds`, `src/GameDeeds.cpp` | Erfolge, Statistik, Text zum Tageslauf |
| `src/Platform`, `android/` | was auf dem Handy anders ist |
| `src/Texts` | Namen und Bilder der Karten, Aufgaben, Sonderregeln |
| `src/Governor` | die automatische Grafikstufe |
| `src/Bot`, `src/Sim` | Computerspieler, Prüfungen und Messungen |
| `src/Renderer`, `src/Shaders.h`, `src/Mesh`, `src/Stones` | Bild: Instanzen in drei Detailstufen, Schatten, berechnetes Mauerwerk |
| `src/Effects`, `src/Audio`, `src/Rumble` | Partikel, Töne, Rütteln |
| `src/Game`, `src/Ui`, `src/Settings` | Seiten, Eingabe, Anzeige, Spielstand |

`keys/` ist nicht im Repository: Dort liegt der Schlüssel, mit dem das Android-Paket signiert wird. Mit einem anderen Schlüssel
lässt sich eine neue Fassung nicht über die alte installieren; dann ist der Spielstand auf dem Handy weg.

Schrift: Barlow (SIL Open Font License, `assets/fonts/Barlow-OFL.txt`).
