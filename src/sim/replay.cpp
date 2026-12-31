/*
 * replay.cpp - Reading, writing and running recorded solutions.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "replay.h"

#include <cstdio>

namespace {
    // A repeat count this big is surely a typo; it also keeps a broken file from
    // eating all memory.
    constexpr int kMaxRepeat = 100000;

    bool inputFor(char c, PlayerInput& input) {
        input = {};
        switch (c) {
            case '.':
                return true;
            case '*':
                input.action = true;
                return true;
            case 'u':
            case 'U':
                input.up = true;
                break;
            case 'd':
            case 'D':
                input.down = true;
                break;
            case 'l':
            case 'L':
                input.left = true;
                break;
            case 'r':
            case 'R':
                input.right = true;
                break;
            default:
                return false;
        }
        input.action = c >= 'A' && c <= 'Z';
        return true;
    }

    char charFor(const PlayerInput& input) {
        const bool reach = input.action;
        if (input.up) {
            return reach ? 'U' : 'u';
        }
        if (input.down) {
            return reach ? 'D' : 'd';
        }
        if (input.left) {
            return reach ? 'L' : 'l';
        }
        if (input.right) {
            return reach ? 'R' : 'r';
        }
        return input.action ? '*' : '.';
    }
}

bool parseSolution(std::string_view text, std::vector<PlayerInput>& ticks, std::string& error) {
    ticks.clear();
    int line = 1;
    size_t i = 0;
    while (i < text.size()) {
        const char c = text[i];
        if (c == '\n') {
            line++;
            i++;
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r') {
            i++;
            continue;
        }
        if (c == '#') {
            while (i < text.size() && text[i] != '\n') {
                i++;
            }
            continue;
        }

        PlayerInput input;
        if (!inputFor(c, input)) {
            error = "line " + std::to_string(line) + ": unknown input '" + std::string(1, c) + "'";
            return false;
        }
        i++;

        int repeat = 0;
        bool hasCount = false;
        while (i < text.size() && text[i] >= '0' && text[i] <= '9') {
            repeat = repeat * 10 + (text[i] - '0');
            hasCount = true;
            i++;
            if (repeat > kMaxRepeat) {
                error = "line " + std::to_string(line) + ": repeat count too big";
                return false;
            }
        }
        if (!hasCount) {
            repeat = 1;
        }
        ticks.insert(ticks.end(), static_cast<size_t>(repeat), input);
    }
    return true;
}

bool loadSolutionFile(const char* path, std::vector<PlayerInput>& ticks, std::string& error) {
    FILE* file = fopen(path, "rb");
    if (!file) {
        error = "cannot open file";
        return false;
    }
    std::string text;
    char buffer[4096];
    size_t count = 0;
    while ((count = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        text.append(buffer, count);
    }
    fclose(file);
    return parseSolution(text, ticks, error);
}

std::string formatSolution(const std::vector<PlayerInput>& ticks) {
    // A line per few seconds of play keeps it readable and easy to edit by hand.
    constexpr int kGroupsPerLine = 16;

    std::string text = "# Boulder Buddies solution: one character per tick, see src/sim/replay.h\n";
    int groups = 0;
    size_t i = 0;
    while (i < ticks.size()) {
        const char c = charFor(ticks[i]);
        size_t run = 1;
        while (i + run < ticks.size() && charFor(ticks[i + run]) == c) {
            run++;
        }
        text += c;
        if (run > 1) {
            text += std::to_string(run);
        }
        i += run;
        text += ++groups % kGroupsPerLine == 0 ? '\n' : ' ';
    }
    if (text.back() == ' ') {
        text.back() = '\n';
    }
    return text;
}

std::string solutionPathFor(const std::string& levelPath) {
    const size_t slash = levelPath.find_last_of("/\\");
    const size_t dot = levelPath.find_last_of('.');
    const bool hasExtension = dot != std::string::npos && (slash == std::string::npos || dot > slash);
    return (hasExtension ? levelPath.substr(0, dot) : levelPath) + ".solution";
}

LevelResult runSolution(const Level& level, const std::vector<PlayerInput>& ticks, World& world) {
    world.start(level, 1);
    for (const PlayerInput& input : ticks) {
        if (world.result() != LevelResult::Playing) {
            break;
        }
        const PlayerInput inputs[kMaxPlayers] = {input, {}};
        world.step(inputs);
    }
    for (int i = 0; i < kSolutionGraceTicks && world.result() == LevelResult::Playing; i++) {
        const PlayerInput idle[kMaxPlayers] = {};
        world.step(idle);
    }
    return world.result();
}
