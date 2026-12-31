/*
 * text.h - Text, arrows and dialog boxes for the menus and the HUD.
 *
 * Drawn in Lilita One, a chunky rounded TrueType font (through SDL_ttf), outlined
 * in the sprites' ink colour. Without it, text falls back to SDL's built-in 8x8
 * pixel font.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <SDL3/SDL.h>
#include <string>
#include <vector>
#include "palette.h"

// Menus and the HUD were laid out on a 320 x 240 grid; everything in them is that
// times kUiScale. A line of text is kGlyphSize high (8 grid pixels): x and y below
// give the top of that line, and capitals are centred in it.
constexpr int kUiScale = 3;
constexpr int kFontPixels = 8;
constexpr int kGlyphSize = kFontPixels * kUiScale;

enum class Align { Left, Center, Right };

// Loads the font. Without it (or SDL_ttf), text falls back to the 8x8 font.
bool initText(SDL_Renderer* renderer);
void shutdownText();

// How wide text is drawn, in logical pixels.
float textWidth(const char* text, int scale = 1);

// Draws text with the top of its line at y. x is the left edge, centre or right
// edge, depending on align. scale enlarges the text beyond the normal size.
void drawText(SDL_Renderer* renderer, float x, float y, const char* text, Color color, int scale = 1,
              Align align = Align::Left);

// Breaks text into lines no wider than maxWidth, at spaces (a word too long for a
// line gets one to itself).
std::vector<std::string> wrapText(const char* text, float maxWidth, int scale = 1);

// The same, with a dark shadow below right, for text on busy backgrounds and for
// titles.
void drawTextShadowed(SDL_Renderer* renderer, float x, float y, const char* text, Color color, int scale = 1,
                      Align align = Align::Left);

// A small triangle, outlined and shadowed like the text. (x, y) is the middle of it.
// It's kArrowDepth from base to tip, and twice that wide across the base.
enum class ArrowDirection { Left, Right, Up, Down };
constexpr int kArrowDepth = 10;
void drawArrow(SDL_Renderer* renderer, float x, float y, ArrowDirection direction, Color color);

// The box behind a dialog: the background colour, slightly see-through, in a stone
// frame with round corners, a dark outline and a shadow under it. Its border is 3 grid pixels (3 * kUiScale) wide.
void drawPanel(SDL_Renderer* renderer, float x, float y, float w, float h);
