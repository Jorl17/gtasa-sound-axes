# Sound Axes

Mods that share the sound library BASS play their 3D sounds in the right place.

An add-on for GTA San Andreas. It is part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game. That repository lists all the parts.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). Other versions have other addresses, and Steam and Rockstar copies must be downgraded first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- Any two of [CLEO](https://github.com/cleolibrary/CLEO4) 4.4.4, [MoonLoader](https://www.blast.hk/moonloader/) 026 and [Live Traffic Radio](https://www.patreon.com/cw/peter_99) 2.0.
- Optional: [Busy Pedestrians](https://libertycity.net/files/gta-san-andreas/199982-busy-pedestrians-peds-events-project.html) of 26 September 2026.

## Install

1. Install everything under "What you need".
2. Build the add-on, see "Build". There are no ready builds here yet.
3. Close the game and put the `.asi` file into a new folder in `modloader`, for example `modloader/Sound Axes/`.
4. Start the game. The `.log` file next to the add-on says whether it works. To remove the add-on, delete the file again.

I install my own setup with [App Recipes](https://github.com/Jorl17/app-recipes), my personal tool that puts a whole modded game together from a recipe. You do not need it for this add-on.

## How it works

AppRecipes.SoundAxes.asi 1.2.0: lets the mods of GTA San Andreas that play 3D sound through bass.dll work together.

All mods in the game share one BASS listener. CLEO, MoonLoader and Live Traffic Radio each set it every frame, and
each one writes the axes of the game in a different order. A sound of one mod is then heard from the listener of
another, at a wrong place and distance.

We put our own functions in place of BASS_Set3DPosition and BASS_ChannelSet3DPosition in the import table of every
loaded module that uses them. When a module sets the listener, we compare the position with the position of the game
camera to find the axis order of that module. We then write every position in one order: x, z, y.

The script GangsWithMusic of Busy Pedestrians plays the songs of a gang in one car at a time. We remove the radio of
Live Traffic Radio from that car while the script uses it, so that only one song plays there.

These mods do not know when a cutscene plays, so a radio nearby was heard in it. During a cutscene, Live Traffic Radio pauses
as it does in the menu, and we move the 3D sounds of scripts, for example the songs of a gang, too far away to be heard.

AppRecipes.SoundAxes.log, next to the .asi, contains the modules and the axis order of each one.

## Addresses

What we read, call or change in `gta_sa.exe` 1.0 US, with the names from the source:

| Address | Name | |
|---|---|---|
| `0xA8B42C` | `ACTIVE_SCRIPTS` | CTheScripts::pActiveScripts |
| `0xB5F84C` | `CUTSCENE_STATE` | int, 0: no cutscene is loaded or loading |
| `0xB5F851` | `CUTSCENE_RUNNING` | bool |
| `0xB6F028` | `CAMERA` | CCamera TheCamera in the 1.0 US executable |
| `0xB74494` | `VEHICLE_POOL` | CPools::ms_pVehiclePool |
| `0xB7CB48` | `GAME_PAUSED` | bool: CTimer::m_CodePause |
| `0xBC3F0C` | `CUTSCENE_NAME` |  |

## Build

`sh build.sh`, with the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (i686) in `PATH`.

Tests: `test_sound_axes.c`. The comment at the top of each one says how to run it.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods to their authors. This project has no connection to them.
