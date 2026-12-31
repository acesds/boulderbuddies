/*
 * replay.h - Recorded solutions: one player's inputs, tick by tick, as text.
 *
 * A level's solution lives next to it, with the same name and the extension
 * .solution (00-01-dig-in.txt -> 00-01-dig-in.solution). levelcheck replays it
 * and fails if it doesn't finish the level, so a rule change that breaks a level
 * shows up straight away. The game records solo runs and saves them to
 * recordings/ next to the exe when the level is completed.
 *
 * The format is one character per tick, Player 1 only:
 *   .        nothing
 *   u d l r  step up / down / left / right
 *   U D L R  reach up / down / left / right (action + direction)
 *   *        action alone (dynamite is dropped when it's let go)
 * A number after a character repeats it: "r4" is "rrrr". Whitespace is ignored, and
 * '#' starts a comment that runs to the end of the line.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <string>
#include <string_view>
#include <vector>
#include "level.h"
#include "playerinput.h"
#include "world.h"

// Reads a solution. On failure, error says what's wrong and where (line number).
bool parseSolution(std::string_view text, std::vector<PlayerInput>& ticks, std::string& error);
bool loadSolutionFile(const char* path, std::vector<PlayerInput>& ticks, std::string& error);

// Writes a solution, with runs folded into repeat counts. An input with several
// directions keeps only the one the game would use (vertical before horizontal).
std::string formatSolution(const std::vector<PlayerInput>& ticks);

// The solution file name for a level file: the extension swapped for .solution.
std::string solutionPathFor(const std::string& levelPath);

// Plays the solution in a fresh 1P world, then idles until the level is decided or
// kSolutionGraceTicks pass. Returns the result; world holds the final state.
constexpr int kSolutionGraceTicks = 4 * kTicksPerSecond;
LevelResult runSolution(const Level& level, const std::vector<PlayerInput>& ticks, World& world);
