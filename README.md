# Boulder Buddies

A charming retro cave exploration and puzzle game inspired by the golden age of Amiga gaming.

Dig through underground caves, collect gems, dodge rolling boulders and find your way to the exit, alone or with a buddy on the same screen.

<p>
  <img src="docs/images/menu.png" width="49%" alt="The main menu">
  <img src="docs/images/powder-keg.png" width="49%" alt="A buddy next to a vault of diamonds on a bed of bombs">
  <img src="docs/images/mountain-king.png" width="49%" alt="Dwarfs guarding their chest under the crown jewels">
  <img src="docs/images/editor.png" width="49%" alt="The level editor">
</p>

- 40 caves in four packs, all open from the start: *First Steps*, *Down Below*, *Tough Nuts* and *The Dwarf Kingdom*
- One or two players on one screen, with keyboard or joysticks
- A level editor that can also fill a cave for you
- Highscores for every cave
- English and German

## Controls

| | Player 1 | Player 2 |
|---|---|---|
| Move | `W` `A` `S` `D` | Arrow keys |
| Action | Left `Shift` | Right `Shift` |

- **Action + direction** reaches into the next tile without stepping into it: dig, grab or push from where you stand.
- **Action alone** drops a stick of dynamite, if you carry one.
- **`Esc`** pauses the game, **`F11`** or `Alt+Enter` toggles fullscreen.

Joysticks with one button are all you need. They go to Player 1 and Player 2 in the order they're plugged in. If you play alone, you can use either set of keys or either joystick.

*Help* in the menu explains all the tiles and monsters.

## Level editor

*Level editor* in the main menu builds new caves. Choose a tile from the strip along the top and paint with it, using the mouse, the keyboard or a joystick.

| | Joystick / keys | Mouse |
|---|---|---|
| Place a tile | Fire (hold and move to paint) | Left button |
| Choose a tile | Hold fire without moving, or `Tab` | Click it in the strip |
| Clear a cell | `Del` | Right button |
| Pick up a tile from the cave | `E` | Middle button |
| Undo, redo, save | `Ctrl+Z`, `Ctrl+Y`, `Ctrl+S` | |
| Try it out with one or two players | `F5`, `F6` | |
| Menu | `Esc` | Click *Menu* |

*Fill the cave* in the menu gets you started: it fills the level with a random cave. You choose the style and how much of everything goes in. `F7` makes another one, and undo brings back what was there before.

Your caves show up as the pack *My Levels*. `run.bat --edit` opens the game's own levels instead.

## Your files

They're next to the exe; keep them when you move to a new version:

- `mylevels/`: caves from the editor
- `highscores.dat`: the ten best runs of every level
- `settings.ini`: the options

## Play

`package.bat` packs the game into a zip in `dist\`. Unzip it anywhere on a Windows PC and start `BoulderBuddies.exe`; there's nothing to install.

## Build

You'll need Windows x64, Visual Studio 2022 with the "Desktop development with C++" workload, CMake 3.26 or newer, and [LLVM](https://releases.llvm.org) in `C:\Program Files\LLVM`. The SDL3 libraries are downloaded during the first build.

```
build.bat          builds the game
run.bat            builds if needed, then starts the game
test.bat           runs the tests and checks every level
package.bat        packs the portable game into dist\
```

`build.bat debug` and `run.bat debug` use the Debug version, and `run.bat --nocracktro` skips the intro. Without LLVM, use the MSVC preset: `cmake --preset msvc -S .`, then `cmake --build build-msvc --config Release`.

## How it was made

The game is written in C++20 with [SDL3](https://libsdl.org). The graphics and most of the sound effects were generated at home, with [ComfyUI](https://github.com/comfyanonymous/ComfyUI) on an NVIDIA RTX 3090, and tidied up with the scripts in `tools/`. The voices come from Qwen3-TTS on the same card, and the music is AI-generated, too.

## More

- [Game design](docs/project-description.md): all the rules, and how the game is built
- [Level format](docs/level-format.md): the level files, recorded solutions, and what makes a good level
- [Sound effects](docs/sound-effects.md): what there is, and how it's made

## Licence

MIT, see [LICENSE](LICENSE), except for the music in `assets/music/`, which is for non-commercial use only. The fonts and libraries have licences of their own, see [THIRD-PARTY.txt](THIRD-PARTY.txt).
