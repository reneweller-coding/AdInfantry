<h1 align="center"><img src="docs/logo.png" width="720" alt="AD INFANTRY" /></h1>

<p align="center">
<a href="https://reneweller-coding.itch.io/ad-infantry"><b>itch.io</b></a> ·
<a href="https://github.com/reneweller-coding/AdInfantry/releases/latest"><b>Download</b></a> ·
<a href="https://youtu.be/uF02A2GSaug"><b>Trailer</b></a> ·
<a href="https://youtu.be/Agf3U5mN_cQ">Gameplay video</a> ·
<a href="LICENSE">MIT</a>
</p>

You've seen the ad: a handful of little soldiers, blue gates with numbers on them, and a red crowd that fills the whole street. Then
you installed the thing, and it was about building a castle.

**This is the game from the ad.** You run left and right, the squad shoots by itself, and thousands of reds come down the canyon.
Gates on the left bring comrades one after the other, big ones wait behind a barrier on the right, the crowd comes down the middle,
and you can only be in one place.

**Windows, Linux, the Steam Deck and Android**, free and open source under the MIT License. No ads, no purchases, no account, no
waiting. It does not even use the internet.

![The red flood](docs/shots/flood.jpg)

## Download

| | |
|---|---|
| **[Windows 10 and 11](https://github.com/reneweller-coding/AdInfantry/releases/download/v1.0.0/AdInfantry-1.0.0-windows-x64.zip)** | unpack the folder anywhere and start `AdInfantry.exe` |
| **[Linux and Steam Deck](https://github.com/reneweller-coding/AdInfantry/releases/download/v1.0.0/AdInfantry-1.0.0-linux-x86_64.tar.gz)** | unpack and start `AdInfantry`; x86-64 with glibc 2.35 or newer. On the Deck add it to Steam as a non-Steam game |
| **[Android 8 or newer](https://github.com/reneweller-coding/AdInfantry/releases/download/v1.0.0/AdInfantry-1.0.0-android.apk)** | open the APK on the phone and allow the installation from this source; it is in no app store |

The same packages are on **[itch.io](https://reneweller-coding.itch.io/ad-infantry)**. They need OpenGL 3.3 (Android: OpenGL ES 3.0). The
Windows program is not code-signed, so SmartScreen may warn once ("More info", "Run anyway"). The game speaks English and German, as your system does; the options change it.

## Videos

| | |
|:---:|:---:|
| [![Trailer](https://img.youtube.com/vi/uF02A2GSaug/maxresdefault.jpg)](https://youtu.be/uF02A2GSaug) | [![Gameplay video](https://img.youtube.com/vi/Agf3U5mN_cQ/maxresdefault.jpg)](https://youtu.be/Agf3U5mN_cQ) |
| The trailer (one minute) | Gameplay (seven minutes, the computer plays) |

## The game

- **Campaign:** 20 levels in four worlds (canyon, desert, glacier, embers) against 4,000 to 40,000 reds, three stars each: for the
  victory, for few fallen and for a task.
- **The march:** five stages in a row with the same squad. Whoever falls is missing in the next one; in between you choose one of
  three ways, and nearly each has a catch.
- **Endless:** wave after wave, and after each one you choose one of three cards.
- **Daily run:** another course every day with two special rules, the same for everybody; your result can be copied as a short text.
- **Two players** on one device: one collects gates, the other holds the middle. A beaten squad returns when the other one collects
  gates for it. Works with one keyboard, one or two gamepads, or both halves of a phone.
- **Four giants:** the stone one throws rocks, the sand one dives, the ice one freezes your gates, and the fire one lays a burning trail
  the reds burn in as well.
- **Choices at a run:** double gates of which only one counts, sharpshooters, flamethrowers and medics, powder barrels in the thick
  of the crowd, shield bearers, runners in the side channels, an air strike for when it gets tight.
- **Three grades**, one or two players: every level was measured with computer players, so each can be won, and "hard" means it.
- Equipment for the stars you win, 24 achievements, statistics.

Keyboard, gamepad, mouse or a finger. No button-mashing: moving is all there is.

## Pictures

| | |
|:---:|:---:|
| ![The stone giant](docs/shots/stone.jpg) | ![The ice giant](docs/shots/ice.jpg) |
| The stone giant: the red circle shows where the rock will land | The ice giant freezes the gates |
| ![The fire giant](docs/shots/fire.jpg) | ![Two players](docs/shots/two.jpg) |
| The fire giant | Two squads, one crowd |
| ![Three ways](docs/shots/route.jpg) | ![Three cards](docs/shots/cards.jpg) |
| The march: three ways to the next stage | Endless: one of three cards |
| ![On a phone](docs/shots/phone.jpg) | ![The reds](docs/shots/crowd.jpg) |
| On a phone: one finger leads the squad | Up close |

## How it is made

C++20 on [raylib](https://www.raylib.com). Every figure, every wall and every sound is computed when the program starts; the crowd is drawn
as instances in three levels of detail, so tens of thousands walk at once. Only the typeface and the music are files. How to build and
change it, and how the difficulty is measured: **[DEVELOPMENT.md](DEVELOPMENT.md)**.

The music was generated locally with ACE-Step 1.5; the icon and the title pictures were painted locally with FLUX.2 [dev]. The typeface is
Barlow (SIL Open Font License). All licences: **[CREDITS](package/CREDITS.txt)**. The game has nothing to do with the games and the companies
whose advertisements gave the idea.
