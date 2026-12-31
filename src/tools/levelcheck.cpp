/*
 * levelcheck.cpp - Command-line level validator.
 *
 *   levelcheck [--show] <file or folder>...
 *
 * Checks each level file (folders: every *.txt inside) with the same parser and
 * validator the game uses, and prints every problem as "file(line): message", the
 * format Visual Studio and most editors turn into clickable links.
 *
 * If a level has a recorded solution next to it (see src/sim/replay.h), it is
 * replayed, and a solution that doesn't finish the level is a problem too. --show
 * prints the cave as the solution leaves it, to help when writing one by hand.
 *
 * Warnings (see levelWarnings) are printed as "file(line): warning: ..." but don't
 * count: a level with only warnings is fine.
 *
 * Exits with 1 if any level has a problem, so it can guard a build or a test run.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>
#include "level.h"
#include "replay.h"

namespace {
    constexpr int kExitOk = 0;
    constexpr int kExitProblems = 1;
    constexpr int kExitUsage = 2;

    // Expands folders into the level files inside them and their subfolders, the packs.
    // (The Windows shell doesn't expand wildcards, so "levelcheck assets/levels" is the
    // easy way to check them all.)
    std::vector<std::string> collectFiles(int argc, char** argv) {
        std::vector<std::string> files;
        for (int i = 1; i < argc; i++) {
            if (argv[i][0] == '-') {
                continue;  // an option
            }
            std::error_code ec;
            if (!std::filesystem::is_directory(argv[i], ec)) {
                files.push_back(argv[i]);
                continue;
            }

            std::vector<std::string> inFolder;
            for (const auto& entry : std::filesystem::recursive_directory_iterator(argv[i], ec)) {
                if (entry.path().extension() == ".txt") {
                    inFolder.push_back(entry.path().string());
                }
            }
            std::sort(inFolder.begin(), inFolder.end());
            files.insert(files.end(), inFolder.begin(), inFolder.end());
        }
        return files;
    }

    // The cave as text, in level-file characters, with the players on top.
    void printWorld(const World& world) {
        for (int y = 0; y < world.height(); y++) {
            std::string row;
            for (int x = 0; x < world.width(); x++) {
                Cell cell = world.at(x, y);
                if (cell.type != TileType::Key && cell.type != TileType::Door) {
                    cell.variant = 0;  // a lit checkpoint or seen ghost wall prints as itself
                }
                char c = charFromCell(cell);
                if (world.at(x, y).type == TileType::Explosion) {
                    c = '+';
                } else if (world.at(x, y).type == TileType::Quicksand &&
                           world.quicksandContent(x, y).type != TileType::Empty) {
                    c = '_';
                }
                for (int i = 0; i < world.playerCount(); i++) {
                    if (world.player(i).alive() && world.player(i).pos == GridPos{x, y}) {
                        c = static_cast<char>('1' + i);
                    }
                }
                row += c;
            }
            printf("    %s\n", row.c_str());
        }
    }

    // Replays the level's solution, if it has one. Returns the number of problems.
    int checkSolution(const std::string& path, const Level& level, bool show) {
        const std::string solutionPath = solutionPathFor(path);
        std::error_code ec;
        if (!std::filesystem::exists(solutionPath, ec)) {
            printf("%s: note: no solution recorded\n", path.c_str());
            return 0;
        }

        std::vector<PlayerInput> ticks;
        std::string error;
        if (!loadSolutionFile(solutionPath.c_str(), ticks, error)) {
            printf("%s: error: %s\n", solutionPath.c_str(), error.c_str());
            return 1;
        }

        World world;
        const LevelResult result = runSolution(level, ticks, world);
        if (show) {
            printWorld(world);
            const PlayerStatus status = world.player(0).status;
            printf("    gems %d/%d, tick %d, %s\n", world.gems(), world.quota(), static_cast<int>(world.tickCount()),
                   status == PlayerStatus::Dead ? "died" : status == PlayerStatus::Exited ? "exited" : "alive");
        }
        if (result != LevelResult::Complete) {
            printf("%s: error: the solution doesn't finish the level (%s after %d ticks)\n", solutionPath.c_str(),
                   result == LevelResult::Failed ? "failed" : "still playing", static_cast<int>(world.tickCount()));
            return 1;
        }
        printf("%s: solved in %d ticks\n", solutionPath.c_str(), static_cast<int>(world.tickCount()));
        return 0;
    }

    // Returns the number of problems found in one file.
    int checkFile(const std::string& path, bool show) {
        Level level;
        LevelError error;
        if (!loadLevelFile(path.c_str(), level, error)) {
            printf("%s(%d): error: %s\n", path.c_str(), error.line, error.message.c_str());
            return 1;
        }

        const std::vector<LevelProblem> problems = validateLevel(level);
        for (const LevelProblem& problem : problems) {
            if (problem.x >= 0) {
                printf("%s(%d): error: column %d: %s\n", path.c_str(), problem.line, problem.x + 1,
                       problem.message.c_str());
            } else {
                printf("%s(%d): error: %s\n", path.c_str(), problem.line, problem.message.c_str());
            }
        }

        // Warnings don't count as problems: the level plays fine, it just doesn't look
        // right.
        for (const LevelProblem& warning : levelWarnings(level)) {
            printf("%s(%d): warning: column %d: %s\n", path.c_str(), warning.line, warning.x + 1,
                   warning.message.c_str());
        }

        if (!problems.empty()) {
            return static_cast<int>(problems.size());
        }
        printf("%s: ok (\"%s\", %d x %d)\n", path.c_str(), level.name.c_str(), level.width, level.height);
        return checkSolution(path, level, show);
    }
}

int main(int argc, char** argv) {
    if (argc < 2) {
        printf("usage: levelcheck [--show] <level file or folder>...\n");
        return kExitUsage;
    }

    const std::vector<std::string> files = collectFiles(argc, argv);
    if (files.empty()) {
        printf("levelcheck: no level files found\n");
        return kExitUsage;
    }

    bool show = false;
    for (int i = 1; i < argc; i++) {
        if (std::string(argv[i]) == "--show") {
            show = true;
        } else if (argv[i][0] == '-') {
            printf("levelcheck: unknown option '%s'\n", argv[i]);
            return kExitUsage;
        }
    }

    int badFiles = 0;
    for (const std::string& file : files) {
        if (checkFile(file, show) > 0) {
            badFiles++;
        }
    }

    printf("\n%d level(s) checked, %d with problems\n", static_cast<int>(files.size()), badFiles);
    return badFiles > 0 ? kExitProblems : kExitOk;
}
