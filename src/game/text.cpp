/*
 * text.cpp - Text drawing.
 *
 * Text is drawn a letter at a time from glyphs rendered once into white textures
 * and tinted, so small text can get a little extra space between its letters.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "text.h"

#include <SDL3_ttf/SDL_ttf.h>
#include <cstdio>
#include <cstring>
#include <unordered_map>

namespace {
    constexpr const char* kFontFile = "assets/fonts/LilitaOne-Regular.ttf";  // under the exe's folder
    constexpr int kMaxScale = 3;

    // Capitals are this much of a line high, and the outline (in the sprites' ink
    // colour) this many logical pixels wide; both times the scale.
    constexpr float kCapHeight = 0.75f * kGlyphSize;
    constexpr int kOutline = 2;
    constexpr Color kInk = {28, 18, 38};

    // Extra space between letters, in logical pixels, by scale: small text needs
    // it to stay readable, big text is spaced enough already.
    constexpr int kLetterSpacing[kMaxScale] = {2, 0, 0};

    struct Glyph {
        SDL_Texture* fill = nullptr;     // white, tinted when drawn; nullptr for blanks
        SDL_Texture* outline = nullptr;  // the same, outlined
        int advance = 0;
    };

    struct Sized {
        TTF_Font* fill = nullptr;
        TTF_Font* outline = nullptr;  // the same font, outlined
        float top = 0;                // from the top of the line to the top of the font's line
        std::unordered_map<Uint32, Glyph> glyphs;
    };

    SDL_Renderer* g_renderer = nullptr;
    Sized g_fonts[kMaxScale];
    bool g_failed = false;  // the font wouldn't load: the 8x8 font it is

    TTF_Font* openFont(const char* file, float size) {
        char path[1024];
        snprintf(path, sizeof(path), "%s%s", SDL_GetBasePath(), file);
        TTF_Font* font = TTF_OpenFont(path, size);
        if (!font) {
            SDL_Log("Cannot open font %s: %s", path, SDL_GetError());
        }
        return font;
    }

    // The font at this scale, or nullptr for the 8x8 font.
    Sized* sized(int scale) {
        if (!g_renderer || g_failed) {
            return nullptr;
        }
        scale = SDL_clamp(scale, 1, kMaxScale);
        Sized& s = g_fonts[scale - 1];
        if (!s.fill) {
            // Sized so its capitals are kCapHeight high, whatever the font's own
            // proportions.
            constexpr float kProbe = 100.0f;
            TTF_Font* probe = openFont(kFontFile, kProbe);
            if (!probe) {
                g_failed = true;
                return nullptr;
            }
            int minX = 0, maxX = 0, minY = 0, maxY = 0, advance = 0;
            TTF_GetGlyphMetrics(probe, 'H', &minX, &maxX, &minY, &maxY, &advance);
            TTF_CloseFont(probe);
            const float size = kProbe * kCapHeight * static_cast<float>(scale) / static_cast<float>(SDL_max(maxY, 1));
            s.fill = openFont(kFontFile, size);
            s.outline = openFont(kFontFile, size);
            if (!s.fill || !s.outline) {
                g_failed = true;
                return nullptr;
            }
            TTF_SetFontOutline(s.outline, kOutline * scale);
            TTF_GetGlyphMetrics(s.fill, 'H', &minX, &maxX, &minY, &maxY, &advance);
            const float line = static_cast<float>(kGlyphSize * scale);
            s.top = SDL_floorf(line / 2.0f + static_cast<float>(maxY) / 2.0f) - static_cast<float>(TTF_GetFontAscent(s.fill));
        }
        return &s;
    }

    SDL_Texture* renderGlyph(TTF_Font* font, Uint32 ch) {
        SDL_Surface* surface = TTF_RenderGlyph_Blended(font, ch, SDL_Color{255, 255, 255, SDL_ALPHA_OPAQUE});
        if (!surface) {
            return nullptr;
        }
        SDL_Texture* texture = SDL_CreateTextureFromSurface(g_renderer, surface);
        SDL_DestroySurface(surface);
        return texture;
    }

    const Glyph& glyph(Sized& s, Uint32 ch) {
        auto it = s.glyphs.find(ch);
        if (it == s.glyphs.end()) {
            Glyph g;
            TTF_GetGlyphMetrics(s.fill, ch, nullptr, nullptr, nullptr, nullptr, &g.advance);
            if (ch != ' ') {
                g.fill = renderGlyph(s.fill, ch);
                g.outline = renderGlyph(s.outline, ch);
            }
            it = s.glyphs.emplace(ch, g).first;
        }
        return it->second;
    }

    // Calls each(glyph, x) for every letter of text, x from 0, spaced out.
    template <typename Each>
    float layOut(Sized& s, int scale, const char* text, Each each) {
        const int spacing = kLetterSpacing[SDL_clamp(scale, 1, kMaxScale) - 1];
        float x = 0;
        Uint32 previous = 0;
        size_t left = strlen(text);
        while (left > 0) {
            const Uint32 ch = SDL_StepUTF8(&text, &left);
            if (ch == 0) {
                break;
            }
            if (previous) {
                int kerning = 0;
                TTF_GetGlyphKerning(s.fill, previous, ch, &kerning);
                x += static_cast<float>(kerning + spacing);
            }
            const Glyph& g = glyph(s, ch);
            each(g, x);
            x += static_cast<float>(g.advance);
            previous = ch;
        }
        return x;
    }

    void drawLayer(Sized& s, int scale, const char* text, float x, float y, Color color, bool outline) {
        layOut(s, scale, text, [&](const Glyph& g, float gx) {
            SDL_Texture* texture = outline ? g.outline : g.fill;
            if (!texture) {
                return;
            }
            SDL_SetTextureColorMod(texture, color.r, color.g, color.b);
            const SDL_FRect dst = {x + gx, y, static_cast<float>(texture->w), static_cast<float>(texture->h)};
            SDL_RenderTexture(g_renderer, texture, nullptr, &dst);
        });
    }

    void drawPixelText(SDL_Renderer* renderer, float x, float y, const char* text, Color color, int scale) {
        // The 8x8 font has a fixed size, so larger text goes through the render
        // scale. Positions are divided by it because they are scaled too.
        const float s = static_cast<float>(scale * kUiScale);
        setDrawColor(renderer, color);
        SDL_SetRenderScale(renderer, s, s);
        SDL_RenderDebugText(renderer, x / s, y / s, text);
        SDL_SetRenderScale(renderer, 1.0f, 1.0f);
    }

    void draw(SDL_Renderer* renderer, float x, float y, const char* text, Color color, int scale, Align align,
              bool shadow) {
        const float width = textWidth(text, scale);
        if (align == Align::Center) {
            x -= width / 2;
        } else if (align == Align::Right) {
            x -= width;
        }
        // Whole pixels, so centred text doesn't land between pixel-art pixels.
        x = SDL_floorf(x);
        y = SDL_floorf(y);
        const float offset = static_cast<float>(scale * kUiScale);

        Sized* s = sized(scale);
        if (!s) {
            if (shadow) {
                drawPixelText(renderer, x + offset, y + offset, text, kUiShadow, scale);
            }
            drawPixelText(renderer, x, y, text, color, scale);
            return;
        }

        // Outlined glyphs are bigger by the outline all round.
        const float o = static_cast<float>(kOutline * scale);
        const float top = y + s->top;
        if (shadow) {
            drawLayer(*s, scale, text, x - o + offset, top - o + offset, kUiShadow, true);
        }
        drawLayer(*s, scale, text, x - o, top - o, kInk, true);
        drawLayer(*s, scale, text, x, top, color, false);
    }

    // The plain triangle, a pixel-wide slice at a time from the base to the tip. Each
    // slice is two pixels shorter than the one before, for clean 45 degree edges.
    void fillTriangle(SDL_Renderer* renderer, float x, float y, ArrowDirection direction, Color color) {
        SDL_FRect slices[kArrowDepth];
        for (int i = 0; i < kArrowDepth; i++) {
            const bool forward = direction == ArrowDirection::Right || direction == ArrowDirection::Down;
            const float along = static_cast<float>((forward ? i : kArrowDepth - 1 - i) - kArrowDepth / 2);
            const float half = static_cast<float>(kArrowDepth - i);
            const bool sideways = direction == ArrowDirection::Left || direction == ArrowDirection::Right;
            slices[i] = sideways ? SDL_FRect{x + along, y - half, 1, 2 * half}
                                 : SDL_FRect{x - half, y + along, 2 * half, 1};
        }
        setDrawColor(renderer, color);
        SDL_RenderFillRects(renderer, slices, kArrowDepth);
    }

    // The triangle grown by the text's outline all round, with rounded corners.
    void fillTriangleOutline(SDL_Renderer* renderer, float x, float y, ArrowDirection direction, Color color) {
        for (int dy = -kOutline; dy <= kOutline; dy++) {
            for (int dx = -kOutline; dx <= kOutline; dx++) {
                if (dx * dx + dy * dy <= kOutline * kOutline + 1) {
                    fillTriangle(renderer, x + static_cast<float>(dx), y + static_cast<float>(dy), direction, color);
                }
            }
        }
    }
}

bool initText(SDL_Renderer* renderer) {
    if (!TTF_Init()) {
        SDL_Log("Cannot initialize SDL_ttf: %s", SDL_GetError());
        return false;
    }
    g_renderer = renderer;
    return sized(1) != nullptr;
}

void shutdownText() {
    for (Sized& s : g_fonts) {
        for (auto& [ch, g] : s.glyphs) {
            SDL_DestroyTexture(g.fill);
            SDL_DestroyTexture(g.outline);
        }
        if (s.fill) {
            TTF_CloseFont(s.fill);
        }
        if (s.outline) {
            TTF_CloseFont(s.outline);
        }
        s = {};
    }
    g_renderer = nullptr;
    TTF_Quit();
}

float textWidth(const char* text, int scale) {
    Sized* s = sized(scale);
    if (!s) {
        return static_cast<float>(SDL_utf8strlen(text) * kGlyphSize * scale);
    }
    return layOut(*s, scale, text, [](const Glyph&, float) {});
}

std::vector<std::string> wrapText(const char* text, float maxWidth, int scale) {
    std::vector<std::string> lines;
    std::string line;
    const char* p = text;
    while (*p) {
        while (*p == ' ') {
            p++;
        }
        const char* end = p;
        while (*end && *end != ' ') {
            end++;
        }
        if (end == p) {
            break;
        }
        const std::string word(p, end);
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && textWidth(longer.c_str(), scale) > maxWidth) {
            lines.push_back(line);
            line = word;
        } else {
            line = longer;
        }
        p = end;
    }
    if (!line.empty()) {
        lines.push_back(line);
    }
    return lines;
}

void drawText(SDL_Renderer* renderer, float x, float y, const char* text, Color color, int scale, Align align) {
    draw(renderer, x, y, text, color, scale, align, false);
}

void drawTextShadowed(SDL_Renderer* renderer, float x, float y, const char* text, Color color, int scale, Align align) {
    draw(renderer, x, y, text, color, scale, align, true);
}

void drawArrow(SDL_Renderer* renderer, float x, float y, ArrowDirection direction, Color color) {
    x = SDL_floorf(x);
    y = SDL_floorf(y);
    fillTriangleOutline(renderer, x + kUiScale, y + kUiScale, direction, kUiShadow);
    fillTriangleOutline(renderer, x, y, direction, kInk);
    fillTriangle(renderer, x, y, direction, color);
}

namespace {
    // The border of a panel, from the outside in: an ink line, the stone frame, a second
    // ink line. The corners are arcs round the same middle.
    constexpr int kPanelRadius = 16;
    constexpr float kPanelInk = 2.0f;
    constexpr float kPanelFrame = 5.0f;
    constexpr int kPanelBorder = 9;
    constexpr float kPanelAlpha = 212.0f;  // the background lets a little of the cave through
    constexpr int kPanelShadowDrop = 5;
    constexpr float kPanelShadowAlpha = 110.0f;

    struct Shade {
        float r, g, b, a;
    };

    Shade blend(const Shade& from, const Shade& to, float t) {
        return {from.r + (to.r - from.r) * t, from.g + (to.g - from.g) * t, from.b + (to.b - from.b) * t,
                from.a + (to.a - from.a) * t};
    }

    Shade shade(Color color, float alpha = 255.0f) {
        return {static_cast<float>(color.r), static_cast<float>(color.g), static_cast<float>(color.b), alpha};
    }

    void fillShade(SDL_Renderer* renderer, const Shade& s, float x, float y, float w) {
        SDL_SetRenderDrawColor(renderer, static_cast<Uint8>(s.r), static_cast<Uint8>(s.g), static_cast<Uint8>(s.b),
                               static_cast<Uint8>(s.a));
        const SDL_FRect run = {x, y, w, 1};
        SDL_RenderFillRect(renderer, &run);
    }

    // How far the middle of a pixel in a corner is inside the round edge. column and row
    // count from the edges.
    float cornerDepth(int column, int row) {
        const float dx = static_cast<float>(kPanelRadius - column) - 0.5f;
        const float dy = static_cast<float>(kPanelRadius - row) - 0.5f;
        return static_cast<float>(kPanelRadius) - SDL_sqrtf(dx * dx + dy * dy);
    }
}

void drawPanel(SDL_Renderer* renderer, float x, float y, float w, float h) {
    x = SDL_floorf(x);
    y = SDL_floorf(y);
    w = SDL_floorf(w);
    const int rows = static_cast<int>(h);
    const float inner = w - 2 * static_cast<float>(kPanelRadius);
    SDL_BlendMode before = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &before);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    // The shadow: only the strip along the bottom, or it would show through.
    for (int edge = 0; edge < kPanelBorder + kPanelShadowDrop; edge++) {
        const float rowY = y + static_cast<float>(rows + kPanelShadowDrop - 1 - edge);
        for (int column = 0; column < kPanelRadius; column++) {
            const float covered = SDL_clamp(cornerDepth(column, edge) + 0.5f, 0.0f, 1.0f);
            const Shade dark = shade(kUiShadow, kPanelShadowAlpha * covered);
            fillShade(renderer, dark, x + static_cast<float>(column), rowY, 1);
            fillShade(renderer, dark, x + w - 1 - static_cast<float>(column), rowY, 1);
        }
        fillShade(renderer, shade(kUiShadow, kPanelShadowAlpha), x + kPanelRadius, rowY, inner);
    }

    for (int row = 0; row < rows; row++) {
        const float rowY = y + static_cast<float>(row);
        const float down = static_cast<float>(row) / static_cast<float>(SDL_max(rows - 1, 1));
        const Shade frame = blend(shade(kUiFrameLight), shade(kUiFrameDark), down);  // lit from above
        const Shade back = blend(shade(kUiPanelTop, kPanelAlpha), shade(kUiBackground, kPanelAlpha), down);
        // The colour this deep inside the edge, smooth from one part to the next.
        const auto at = [&](float depth) {
            const auto past = [&](float line) { return SDL_clamp(depth - line + 0.5f, 0.0f, 1.0f); };
            Shade s = blend(shade(kInk), frame, past(kPanelInk));
            s = blend(s, shade(kInk), past(kPanelInk + kPanelFrame));
            s = blend(s, back, past(static_cast<float>(kPanelBorder)));
            s.a *= past(0.0f);
            return s;
        };
        const int edge = SDL_min(row, rows - 1 - row);
        const bool corner = edge < kPanelRadius;
        const int sides = corner ? kPanelRadius : kPanelBorder;
        for (int column = 0; column < sides; column++) {
            const Shade s = at(corner ? cornerDepth(column, edge) : static_cast<float>(column) + 0.5f);
            fillShade(renderer, s, x + static_cast<float>(column), rowY, 1);
            fillShade(renderer, s, x + w - 1 - static_cast<float>(column), rowY, 1);
        }
        fillShade(renderer, at(static_cast<float>(edge) + 0.5f), x + static_cast<float>(sides), rowY,
                  w - 2 * static_cast<float>(sides));
    }
    SDL_SetRenderDrawBlendMode(renderer, before);
}
