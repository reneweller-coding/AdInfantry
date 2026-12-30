# Headcount

Ein Gate-Shooter für Windows und das Steam Deck: Ein Trupp blauer Spielzeugsoldaten steht am Ende einer Schlucht, aus der
Tausende Rote anrücken. Links laufen Tore mit neuen Kameraden vorbei, rechts steht eine Sperre mit Lebenspunkten vor den
großen Toren, in der Mitte kommt die Masse. Geschossen wird von allein; entschieden wird, wo man wann steht.

![Level 2: Rote Flut](docs/rote-flut.jpg)
![Der Riese wirft einen Felsen](docs/riese.jpg)
![Zu zweit an einem Gerät](docs/zu-zweit.jpg)
![Kartenwahl im Endlosmodus](docs/karten.jpg)

C++20 auf raylib 5.5 und OpenGL 3.3. Figuren, Mauern und Geräusche werden im Programm berechnet; außer der Schrift und der
Musik gibt es keine Dateien. „Headcount“ ist ein Arbeitstitel.

- 20 Level in vier Welten (Schlucht, Wüste, Gletscher, Glut) mit 4.000 bis 40.000 Gegnern, je drei Sterne für Sieg, wenige Gefallene und eine Aufgabe
- Endlosmodus mit Kartenwahl nach jeder Welle, Tageslauf mit wechselnden Sonderregeln, zu zweit an einem Gerät
- drei Schwierigkeitsgrade mit eigenen Sternen und Bestwerten
- Schildträger, Ausbrecher in den Seitenkanälen, Pulverfässer, felswerfende Riesen, Stahltüren
- Doppeltore, Scharfschützen, Flammenwerfer, Sanitäter, Schnellfeuer, Luftschlag, Ausrüstung für gewonnene Sterne
- Grafikstufe von Hand oder automatisch nach der Bildrate
- Tastatur, Gamepad und Maus; Deutsch und Englisch

## Bauen

| Was | Befehl |
| --- | --- |
| einrichten (einmal) | `cmake --preset msvc` |
| Windows | `bash tools/build.sh` oder `cmake --build --preset msvc`; das Spiel liegt dann in `bin/msvc` |
| Linux / Steam Deck | `MSYS_NO_PATHCONV=1 wsl -d Ubuntu-22.04 -- bash /mnt/g/Tools/Games/Headcount/tools/build_linux.sh` |
| Pakete nach `dist/` | `python tools/pack.py` |
| Icon | `python tools/make_icon.py` |
| Musik | `tools/make_music.py` (ACE-Step über den AudioGenerator, siehe Kopf der Datei) |

## Prüfen

| Was | Befehl |
| --- | --- |
| Regeln, Masse, Bildraten, alle Level in allen Graden | `ctest --preset msvc -j 10` |
| Menüs und Steuerung mit echten Tasten, verstecktes Fenster | `python tools/drive.py` |
| Bildzeiten | `python tools/bench.py` |
| Bilder | `python tools/shots.py ORDNER name="--level 6 --demo --skip 25 --shot-at 1"` |

Alles, was die Grafikkarte braucht, läuft über `python ../gpu_card.py run --label "..." -- ...`. Testläufe zeigen kein
Fenster und fassen den Spielstand nicht an.

## Schwierigkeit

Kein Wert ist geraten: `tools/tune.sh` sucht für jedes Level die Stärke der Kolonne, bei der ein mittelmäßiger und ein guter
Computerspieler gerade noch gewinnen. Daraus folgen die Grade: Leicht liegt bei der Hälfte der Grenze des
mittelmäßigen, Normal bei 82 %, Schwer bei 88 % der Grenze des guten; zu zweit kommt der gemessene Faktor für zwei Spieler
dazu. `tools/par.sh` misst danach Gefallene und Aufgaben; daraus werden die Bedingungen für den zweiten und dritten Stern.
`tools/put_limits.py` trägt beides in `src/Level.cpp` ein. Wer an den Regeln in `src/World.cpp` dreht, misst neu.

## Aufbau

| Datei | Inhalt |
| --- | --- |
| `src/World` | die Regeln: Trupp, Kugeln, Masse, Tore, Riesen; ohne Fenster lauffähig |
| `src/Level` | die Level, die Grade, der endlose Modus, der Tageslauf |
| `src/Texts` | Namen und Bilder der Karten, Aufgaben, Sonderregeln |
| `src/Governor` | die automatische Grafikstufe |
| `src/Bot`, `src/Sim` | Computerspieler, Prüfungen und Messungen |
| `src/Renderer`, `src/Shaders.h`, `src/Mesh`, `src/Stones` | Bild: Instanzen in drei Detailstufen, Schatten, berechnetes Mauerwerk |
| `src/Effects`, `src/Audio`, `src/Rumble` | Partikel, Töne, Rütteln |
| `src/Game`, `src/Ui`, `src/Settings` | Seiten, Eingabe, Anzeige, Spielstand |

Schrift: Barlow (SIL Open Font License, `assets/fonts/Barlow-OFL.txt`).
