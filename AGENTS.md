# Working on Boulder Buddies

A retro cave game in the spirit of Boulder Dash and Emerald Mine: C++20, SDL3, Windows. This file is for coding agents; what the game is and how to play it is in [README.md](README.md).

## Where to look

- [docs/project-description.md](docs/project-description.md): every rule of the game. Read the part you're about to change.
- [docs/level-format.md](docs/level-format.md): level files, all their settings, solutions, and lessons on designing levels.
- [docs/sound-effects.md](docs/sound-effects.md): every sound, when it plays and how it was made.

The code: `src/sim/` (the rules), `src/platform/` (SDL wrappers), `src/game/` (screens, drawing, sounds), `src/editor/`, `src/tools/` (`levelcheck`), `tests/`.

## Build and test

```
build.bat                                            build (Release)
test.bat                                             build and run all the tests
build\bin\Release\bb_tests.exe                       only the rule tests (under a second)
build\bin\Release\levelcheck.exe <level or folder>   check levels and replay their solutions
```

- Run everything after a change to `src/sim/` or a level: the rule tests take a moment, all the levels about half a minute.
- The game loads the copy of `assets/` in the build folder, so build after changing a level, picture or sound, too.
- The build has to stay free of warnings. New source files go into `CMakeLists.txt`.
- A passing test says nothing about looks, sound or fun. Say so, and let the user try it.

## Rules that must hold

- **The simulation is deterministic.** Same level and input, same result. No SDL, clock, floating-point surprises or outside random numbers in `src/sim/`; use `World::random()`. Even one more or one fewer call to it, or another update order, changes how every level plays out.
- **The simulation doesn't know about the presentation.** It reports events (`EventType` in `world.h`); `playscreen.cpp` turns them into sounds and effects. Randomness that's only for show uses `SDL_rand`.
- **Every shipped level has a `.solution` that finishes it.** If a rule change breaks one, find out why before recording a new one: it may be the rule that's wrong.
- **No rule for one level only.** Rules work the same everywhere; a level can only change settings.
- **Keep it simple and retro.** No lives, checkpoints, rewinding or easy mode: these were tried or discussed, and dropped. When in doubt, do as the originals did, but never copy their levels, names or assets.

## When you add something

- **A rule:** a test in `tests/`, and the design document.
- **A tile:** `tiles.h`, its character in `level.cpp`, the editor's palette, its name in `language.cpp`, its picture, the help screen if players need to know it, and the legend in `level-format.md`.
- **A level setting:** `level.h` and `level.cpp`, the editor's properties, and the table in `level-format.md`.
- **A sound:** the enum in `sounds.h` and the table in `sounds.cpp` (same order), the WAV in `assets/sfx/`, and `sound-effects.md`.
- **Text for the player:** always in English and German, in `language.cpp`, or as `name_de` and `hint_de` in a level. Use real umlauts, and check that it fits.

## Levels

- The user edits levels by hand. Read the file again before changing it, change only what's needed, and never overwrite it from a script or an old copy.
- After changing a level, replay its solution. After changing the quota, make sure there's a solution that reaches it.
- Bots play worse than people: a quota tuned to a bot's wins is too low.

## Graphics and sounds

- `tiles.png` is put together by `tools/make_placeholder_tiles.py` from the pictures in `tools/art/`: change those, not the sheet. Compare before and after, so only the intended cells change.
- `tools/make_sfx.py` (sounds) and `tools/make_voice_takes.py` (voices) need a local ComfyUI. Takes go to `sources/`, which isn't in git; copy the chosen one to `assets/sfx/`.

## Style

- Follow the code around you and `.clang-format`: four spaces, 120 columns, `camelCase` functions, `PascalCase` types, `kName` constants, `m_` members.
- Every file starts with the header comment: name, purpose, licence.
- Comments say why, in plain, friendly English. The docs do, too.
- No exceptions; errors are return values.
- Files mix LF and CRLF: keep what a file has.

## Git

- Commit and push only when asked. Work goes straight to `main`.
- The subject says what changed for the game in plain words, such as "Let dwarfs push rocks away when shut in".
- Leave changes in the working tree that aren't yours alone, and mention them.
