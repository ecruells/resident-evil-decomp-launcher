# Resident Evil Decomp Launcher

Installs the [Resident Evil PC decompilation](https://github.com/ecruells/resident-evil-pc-decomp)
and the data it runs on, starts it, and edits its settings. No game data is
included: everything is imported from releases you own.

## Install

Take the latest release from this repository's releases page:

- **Windows**: `...-windows-x64-setup.exe` installs for your user account, no
  administrator rights needed. `...-windows-x64-portable.zip` is unpacked
  anywhere and keeps its settings, ffmpeg and the game in its own folder.
- **Linux**: `...-linux-x86_64.AppImage`. For a portable copy, put an empty
  `portable.txt` beside it.

The launcher updates itself and the game from Settings > Launcher.

## Setup

Only the first two steps are needed to play; the others can be added at any
time. Nothing is written until **Install** in the last one.

| Step | What it takes | What it adds |
|---|---|---|
| General | a folder; ffmpeg, found or downloaded | the game's latest build |
| Base game | the PC release: a GOG / Steam folder or the original disc, any region | `BIO/`, movies as MP4 |
| Director's Cut | a PlayStation Director's Cut disc, either version | `DC/`; optionally 44.1 kHz sounds, voices and music, and the disc's movies |
| Dual Shock | the Dual Shock Ver. disc | its soundtrack, room vibration, movies and warning screen |
| Saturn | a Saturn disc, any region | `SATURN/`: the Saturn mode and the Battle Game; its soundtrack |
| Deadly Silence | - | not supported yet |
| HD packs | a Classic REbirth pack, zipped or as folders | `HD/` |

Disc images can be `.chd`, `.cue`/`.bin`, `.iso` or `.img`. PlayStation discs
should have raw sectors (`.chd` or `.bin`): a 2048-byte image has lost the
voices and the movies' sound.

**Languages.** Every import adds the language of its release: English,
Japanese, French or German. Settings > Language adds one from any other release
without installing anything else; doing it again completes a language an older
launcher installed and keeps your edits. The Russian PC release only has a Russian
installer: its game is the English one.

**Formats.** With WebP, room backgrounds and full-screen pictures are stored
losslessly in it, and each is checked against the original before that is
removed. Textures with a palette (models, room masks, menus, fonts) stay in the
original format, because the game recolours them by switching palettes. Sounds
become Ogg Vorbis.

**Icon.** The last step shows the icons it found in the releases you chose: the GOG
version's own, else the one inside the PC game's executable, else the picture a
PlayStation disc gives its memory card saves. The chosen one becomes `icon.ico`
in the installation, which the game uses for its window and taskbar button. An
installed icon stays until you choose another.

**Outfits.** Every import puts its release's player models in
`BIO/Enemy/outfits/<chris|jill|rebecca>/`, one folder each with an `outfit.json`
that names it; the original ones are "Classic". The Outfits page shows them as the
game draws them, picks what each character wears in every mode, and adds or
removes your own: any PC, PlayStation or Saturn character `.EMD`. "Default"
leaves the choice to the game. The releases' outfits cannot be removed, and those
a release makes you earn stay locked until you do; your own can be worn at any
time.

**Controllers.** Settings > Input shows the connected controller and the buttons of
each kind (Xbox, DualShock 3 and 4, DualSense, Switch Pro, Steam Controller, Steam
Deck, others). Open a button's list and choose, or press the button on the
controller. They are kept in the game's `controller.ini`, which the game's own
options menu edits too.

**Prologue subtitles** come with the Japanese, French and German PlayStation
discs and are shown when the game runs in that language.

## Build

Windows: Visual Studio with C++, Qt 6.5 or newer (MSVC 64-bit).

    powershell -ExecutionPolicy Bypass -File build.ps1            # build and self-test
    powershell -ExecutionPolicy Bypass -File build.ps1 -Package   # + installer and zip in dist/

Linux: `cmake -S . -B build -DCMAKE_PREFIX_PATH=<Qt> && cmake --build build`.
`-DBUILD_LAUNCHER_GUI=OFF` builds the importers alone, without Qt.

### Layout

- `src/core`: the importers, plain C++17. `Import.h` has one function per setup
  step; `Identify.h` tells releases apart.
- `src/app`: the Qt Quick application.
- `src/cli`: `relauncher_cli`, the same importers for scripts and tests. Its
  usage is at the top of `src/cli/main.cpp`.
- `src/shared`: copies of game sources both sides must agree on, kept current by
  `tools/sync_shared.py`.
- `third_party/libchdr`: CHD images; its miniz also reads `.zip`.

The tables in `src/core` marked as generated come from the `tools/gen_*.py`
scripts. `tools/bss_to_pak.py`, `saturn_bss_to_pak.py`, `str_to_video.py` and
`saturn_wardrobe_rdt.py` are the Python references of the C++ converters. Most of
these scripts read the source tables, `assets/` and format decoders of the game's
repository, which is looked for beside this one (`RE1_GAME_DIR` overrides).

`relauncher --start --set base=<path> [--set dc=<path>] ...` runs the setup
unattended (keys: `base`, `dc`, `ds`, `saturn`, `zip`, `language`, `build`,
`ffmpeg=download`; `--icon N` takes the Nth icon found instead of the first).

### The game has to match

The launcher writes the asset layout of the game version that introduced
`BIO/`, `Sound/alt/`, the single `SATURN/` folder and `Enemy/outfits/`. It checks the installed
build for it and says so when the build is older.

## Licence

MIT, see `LICENSE`. Third-party code and fonts: `THIRD_PARTY_NOTICES.txt`.
