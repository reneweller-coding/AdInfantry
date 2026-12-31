# Building and changing Ad Infantry

C++20 on raylib 5.5 (in `third_party`, so a build needs no network) and OpenGL 3.3, on Android OpenGL ES 3.0. Figures, walls and
sounds are computed by the program; only the typeface and the music are files.

## Building

| What | How |
| --- | --- |
| Windows, once | `cmake --preset msvc` (Visual Studio 2026; with another one: `cmake -B build -G "Visual Studio 17 2022"`) |
| Windows | `cmake --build --preset msvc`; the game is then `bin/msvc/AdInfantry.exe` |
| Linux, Steam Deck | `cmake --preset linux && cmake --build build/linux`; needs GCC 11 or newer and the X11 and OpenGL headers (Debian, Ubuntu: `libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev`) |
| Android | `tools\build_android.ps1` (PowerShell, no Gradle; the head of the file says which tools it needs); the package is then in `bin/android` |
| Packages into `dist/` | `python tools/pack.py` |
| Icon | `python tools/make_icon.py` |

The game looks for `assets/music` beside the program and in the source folder; without it, it plays without music.

`keys/` is not in the repository: the key the Android package is signed with lies there, and the script makes one when there is none.
A package signed with another key cannot be installed over the old one; the saved game on the phone would be lost.

## Checking

| What | How |
| --- | --- |
| Rules, crowd, frame rates, every level in every grade | `ctest --preset msvc -j 10` (about two minutes) |
| Menus and controls with real keys and a finger, hidden window | `python tools/drive.py` |
| Frame times | `python tools/bench.py` |
| The phone's pages on a computer, the mouse is the finger | `AdInfantry --touch --inset 80 --size 1560x720` |
| The Android graphics without a phone (OpenGL ES on Linux) | `tools/build_gles.sh` |
| Android with launch options | `adb shell setprop debug.adinfantry "'--level 5 --skip 20'"`, then start the app anew |
| Pictures | `python tools/shots.py FOLDER name="--level 6 --demo --skip 25 --shot-at 1"` |
| Trailer and gameplay video | `python tools/make_video.py`, see the head of the file |

Test runs show no window and leave the player's saved game alone. `AdInfantry --help` lists all options.

## Difficulty

No number is guessed. `tools/tune.sh` looks for the strength of the column at which a mediocre and a good computer player only
just win a level. The grades follow from that: Easy is half of the mediocre player's limit, Normal 82 % of it, Hard 88 % of the
good one's; for two players a measured factor comes on top. `tools/par.sh` then measures the fallen and the tasks, which gives the
conditions for the second and third star. `tools/put_limits.py` writes both into `src/Level.cpp`.

The march is measured stage by stage: `AdInfantry --march-tune` looks for the strength at which nine of ten computer players get
through, with the squads that really arrive there; the values are in `src/March.cpp`. `AdInfantry --march-par` then plays whole
marches and compares the ways. Whoever changes the rules in `src/World.cpp` measures again.

## Where things are

| File | What |
| --- | --- |
| `src/World` | the rules: squad, bullets, crowd, gates, giants; runs without a window |
| `src/Level` | the levels, the grades, the endless mode, the daily run |
| `src/March`, `src/GameMarch.cpp` | the march: stages, ways, pages |
| `src/Deeds`, `src/GameDeeds.cpp` | achievements, statistics, the daily run's text |
| `src/Platform`, `android/` | what is different on a phone |
| `src/Texts` | names and pictures of the cards, tasks, special rules |
| `src/Governor` | the automatic graphics level |
| `src/Bot`, `src/Sim` | computer players, checks and measurements |
| `src/Renderer`, `src/Shaders.h`, `src/Mesh`, `src/Stones` | the picture: instances in three levels of detail, shadows, computed masonry |
| `src/Effects`, `src/Audio`, `src/Rumble` | particles, sounds, rumble |
| `src/Game`, `src/Ui`, `src/Settings` | pages, input, display, saved game |
| `src/Film` | the game films itself for its videos |
