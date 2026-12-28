# Sound Axes

Fixes mods whose sounds come from the wrong direction or distance when several of them are installed, such as [CLEO](https://github.com/cleolibrary/CLEO4) scripts with music and [Live Traffic Radio](https://www.patreon.com/cw/peter_99). These radios and songs are also silent during cutscenes.

This is one part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). If you have the Steam or the Rockstar version, downgrade it to 1.0 US first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- At least two of these mods: [CLEO](https://github.com/cleolibrary/CLEO4) 4.4.4, [MoonLoader](https://www.blast.hk/moonloader/) 026 and [Live Traffic Radio](https://www.patreon.com/cw/peter_99) 2.0. With only one of them, the sounds are already in the right place.
- Optional: [Busy Pedestrians](https://libertycity.net/files/gta-san-andreas/199982-busy-pedestrians-peds-events-project.html) of 26 September 2026.
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), to build the add-on. There is no finished file to download yet.

## Install

1. Install everything under "What you need".
2. Download this repository and build the add-on, see [Build and tests](#build-and-tests). You get the file `AppRecipes.SoundAxes.asi`.
3. Close the game. Make a new folder in `modloader`, for example `modloader/Sound Axes`, and copy `AppRecipes.SoundAxes.asi` into it.
4. Start the game. Then open `AppRecipes.SoundAxes.log`, which is in the same folder. A line that starts with `1.2.0 on` means that the add-on works. While you play, there is a line with the order of the axes for each mod.

To remove the add-on, delete that folder.

I normally install my whole game with [App Recipes](https://github.com/Jorl17/app-recipes), my personal installer. You do not need it here.

## How it works

**The problem.** [CLEO](https://github.com/cleolibrary/CLEO4), [MoonLoader](https://www.blast.hk/moonloader/) and [Live Traffic Radio](https://www.patreon.com/cw/peter_99) play their 3D sounds with the same library, `bass.dll`. This library has only one listener for all of them. Each of the three mods sets it in every frame, but each one writes the x, y and z axes of the game in a different order. So a sound of one mod is heard from the listener of another, at a wrong place.

**The fix.** In each module that uses them, we replace the functions `BASS_Set3DPosition` and `BASS_ChannelSet3DPosition`. When a module sets the listener, we compare the position with the camera of the game to find the order that this module uses. We then pass on every position in one order: x, z, y.

**Gang cars.** The script GangsWithMusic of [Busy Pedestrians](https://libertycity.net/files/gta-san-andreas/199982-busy-pedestrians-peds-events-project.html) plays the songs of a gang in one car at a time. We remove the radio of [Live Traffic Radio](https://www.patreon.com/cw/peter_99) from that car while the script uses it, so only one song plays there.

**Cutscenes.** These mods do not notice a cutscene. We make [Live Traffic Radio](https://www.patreon.com/cw/peter_99) pause as it does in the menu, and move the 3D sounds of scripts so far away that you cannot hear them. For [Live Traffic Radio](https://www.patreon.com/cw/peter_99) this works only in version 2.0.

### Addresses in gta_sa.exe 1.0 US

We read, call or change these addresses:

| Address | Name in the source | What it is |
|---|---|---|
| `0xA8B42C` | `ACTIVE_SCRIPTS` | CTheScripts::pActiveScripts |
| `0xB5F84C` | `CUTSCENE_STATE` | int, 0: no cutscene is loaded or loading |
| `0xB5F851` | `CUTSCENE_RUNNING` | bool |
| `0xB6F028` | `CAMERA` | CCamera TheCamera in the 1.0 US executable |
| `0xB74494` | `VEHICLE_POOL` | CPools::ms_pVehiclePool |
| `0xB7CB48` | `GAME_PAUSED` | bool: CTimer::m_CodePause |
| `0xBC3F0C` | `CUTSCENE_NAME` | the name of the cutscene, for the log |

### Offsets in LiveTrafficRadio.SA.asi 2.0

The offsets count from the start of the loaded file:

| Address | Name in the source | What it is |
|---|---|---|
| `0x2796B` | `RADIO_PAUSE_CHECK` | checks in each update whether the game is paused |

## Build and tests

Put the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) in `PATH` and run this in a shell such as [Git Bash](https://git-scm.com/downloads):

    sh build.sh

The test uses a stand-in for the camera and three callers with the axis orders of the three mods. No other files are necessary:

    test_sound_axes.exe

With the path of one of these mods, it also loads that plugin and checks our change in it. For this, `bass.dll` must be in the same folder, except with [Live Traffic Radio](https://www.patreon.com/cw/peter_99):

    test_sound_axes.exe <plugin>

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods belong to their authors. This project has no connection to them.
