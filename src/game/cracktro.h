/*
 * cracktro.h - A fake Amiga cracktro shown at start-up, unless the game
 * is started with --nocracktro.
 *
 * First the program "decrunches": the whole screen flickers with stripes of
 * colour while the disk drive rattles (App plays assets/sfx/disk_drive.wav), then a
 * white flash. Then the intro proper, to its own tune (assets/music/cracktro.ogg):
 * a starfield between two thin lines in running colours, the logo carved in stone
 * with glints round it as in the menu, a cut diamond spinning as a line vector,
 * and a scroller in cycling colours running along a sine curve over water that
 * reflects it. Everything is drawn in code at the canvas's full resolution; the logo is in
 * the game's font and the scroller in Russo One, both drawn without smoothing. Any
 * key or button ends it at once (see App).
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <SDL3/SDL.h>
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "tileset.h"

class Cracktro {
 public:
    // Makes its textures and starts it at ms. Returns false if it can't be shown.
    bool init(SDL_Renderer* renderer, uint64_t ms);
    void destroy();

    // Whether the intro proper, and with it the tune, has started by ms.
    bool musicDue(uint64_t ms) const;

    // Draws it as it is at ms over the whole canvas (the current render target);
    // anims for the glints.
    void render(SDL_Renderer* renderer, uint64_t ms, const Tileset& anims) const;

 private:
    struct Vec3 {
        float x, y, z;
    };
    struct Glyph {
        SDL_FRect src;  // in m_letters; empty for a space
        float advance;  // to the next letter
    };
    struct Edge {
        int a, b;  // indices into m_points
    };

    bool initLetters(SDL_Renderer* renderer);
    void initGem();
    const Glyph& glyphOf(char c) const;

    void renderDecrunching(SDL_Renderer* renderer, uint64_t elapsed) const;
    void renderIntro(SDL_Renderer* renderer, float seconds, const Tileset& anims) const;
    void renderLines(SDL_Renderer* renderer, float seconds) const;
    void renderGem(SDL_Renderer* renderer, float seconds) const;
    void renderScroller(SDL_Renderer* renderer, float seconds) const;

    SDL_Texture* m_screen = nullptr;    // what it's drawn on, the canvas's size
    SDL_Texture* m_logo = nullptr;
    SDL_FRect m_logoLetters = {};       // where in m_logo the letters are, without outline and shadow
    SDL_Texture* m_letters = nullptr;   // the scroller's, white and greys, all in a row
    SDL_Texture* m_strip = nullptr;     // the scroller's text on screen, white...
    SDL_Texture* m_coloured = nullptr;  // ...then coloured, before it's bent along the curve
    SDL_Texture* m_tag = nullptr;       // the group's tag, by the lower line
    std::array<Glyph, 95> m_glyphs = {};  // ' ' to '~'
    int m_stripHeight = 0;
    float m_lettersBottom = 0;  // in the strips
    std::string m_text;          // the scroll text as shown
    std::vector<float> m_stops;  // how far it has run where it stops
    std::vector<float> m_textX;  // where each letter of the scroll text starts
    float m_textLength = 0;
    uint64_t m_startMs = 0;
    std::vector<Vec3> m_points;  // the gem's corners, about the origin, radius 1
    std::vector<Edge> m_edges;
};
