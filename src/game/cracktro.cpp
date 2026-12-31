/*
 * cracktro.cpp - A fake Amiga cracktro (see cracktro.h).
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "cracktro.h"

#include <SDL3_ttf/SDL_ttf.h>
#include <algorithm>
#include "layout.h"
#include "menucave.h"
#include "scrolltext.h"
#include "texture.h"
#include "tileanim.h"
#include "video.h"

namespace {
    // The screen it's drawn on: the canvas's own size, copied onto it as it is.
    constexpr int kWidth = kLogicalWidth;
    constexpr int kHeight = kLogicalHeight;
    constexpr float kScale = static_cast<float>(kLogicalWidth) / kWidth;
    constexpr float kScreenX = 0;
    constexpr float kScreenY = 0;

    constexpr int kFirstChar = 32;
    constexpr int kLastChar = 126;

    // The fonts, under the exe's folder: the logo's is the game's own, the scroller's
    // a squarer, heavier one, as in demos. Both drawn without smoothing so they're all
    // whole pixels; the logo is then outlined and bevelled.
    constexpr const char* kLogoFont = "assets/fonts/LilitaOne-Regular.ttf";
    constexpr const char* kScrollFont = "assets/fonts/RussoOne-Regular.ttf";
    constexpr const char* kLogoImage = "assets/graphics/crew_logo.png";  // the group's logo, drawn 1:1
    constexpr const char* kLogoText = "SMASH DESIGNS";  // in stone, if the logo image is missing
    constexpr float kLogoCaps = 88;  // how high its capitals are, at most
    constexpr float kLogoMaxWidth = 1000;
    constexpr float kLogoY = 14;
    constexpr float kLogoGlow = 16;  // the picture's margin round the letters, for their glow

    // The logo swings from side to side all the time, and every so often flips:
    // squashed to a line and opened out again upside down, held, then flipped back
    // the same way.
    constexpr float kLogoSwing = 110;        // how far it swings to each side, pixels
    constexpr float kLogoSwingSpeed = 2.8f;  // radians a second
    constexpr float kLogoUpright = 5.0f;     // seconds it stays upright between flips
    constexpr float kLogoFlip = 0.36f;       // seconds to turn over
    constexpr float kLogoUpsideDown = 1.2f;  // seconds it stays upside down

    struct LogoPose {
        float x;      // how far it has swung right, pixels
        float scale;  // its height, 1 upright, -1 upside down
    };

    LogoPose logoPose(float seconds) {
        const float x = SDL_roundf(kLogoSwing * SDL_sinf(seconds * kLogoSwingSpeed));
        constexpr float kCycle = kLogoUpright + 2 * kLogoFlip + kLogoUpsideDown;
        const float t = seconds - SDL_floorf(seconds / kCycle) * kCycle;
        if (t < kLogoUpright) {
            return {x, 1};
        }
        const float flip = t - kLogoUpright;
        if (flip < kLogoFlip) {
            return {x, SDL_cosf(flip / kLogoFlip * SDL_PI_F)};
        }
        if (flip < kLogoFlip + kLogoUpsideDown) {
            return {x, -1};
        }
        return {x, -SDL_cosf((flip - kLogoFlip - kLogoUpsideDown) / kLogoFlip * SDL_PI_F)};
    }

    // Where a row y of the logo is, squashed or flipped by scale about the middle of
    // its letters (letterTop, letterHeight).
    float logoRow(float y, float scale, float letterTop, float letterHeight) {
        const float middle = letterTop + letterHeight / 2;
        return middle + (y - middle) * scale;
    }
    constexpr float kScrollCaps = 35;
    constexpr int kLetterGap = 4;  // extra pixels between the scroller's letters
    constexpr int kShadowOffset = 4;  // the scroller's shadow: this far up and to the right
    constexpr SDL_FColor kShadowGrey = {0.45f, 0.45f, 0.5f, 1.0f};

    // The lines above and below the starfield (the lower one where the water starts),
    // and the group's tag on the lower one, at its right end.
    constexpr float kTopLine = 148;
    constexpr const char* kTagText = "ACE";
    constexpr float kTagCaps = 16;
    constexpr float kTagRight = 1212;  // where its right star ends

    // How it runs, in ms from the start: first decrunching, then a white flash into
    // the intro.
    constexpr uint64_t kDecrunchMs = 2500;
    constexpr uint64_t kFlashMs = 400;

    // A 50 Hz PAL frame, for the things that change every frame.
    constexpr uint64_t kFrameMs = 20;

    // The scroller.
    constexpr float kWater = 636;       // where the water starts
    constexpr float kSpeed = 420;       // pixels a second
    constexpr float kWaveHeight = 60;   // from the curve's middle to its top
    constexpr float kWaveLength = 1200;  // pixels
    constexpr float kWaveSpeed = 1.3f;  // how fast the curve itself moves, radians a second

    // '@' stops it for three seconds with the message before it in the middle of the screen (see
    // scrolltext.h). About 38 letters fit on it, and
    // 20 spaces on either side keep it alone there.
    constexpr const char* kScrollText =
        "      SMASH DESIGNS PROUDLY PRESENTS ANOTHER LIGHTSPEED RELEASE!      BOULDER BUDDIES BETA!      "
        "      MORE BOULDERS! MORE DIAMONDS! MORE CAVES! LESS EXCUSES!      "
        "      CODE, GRAPHICS AND SOUND BY ACE OF SMASH DESIGNS.      BUILT FROM SCRATCH, ONE BYTE AT A TIME.      "
        "      GREETINGS TO ALL OUR FRIENDS, FELLOW DEMOSCENERS, CODERS, MUSICIANS AND EVERYONE STILL ENJOYING "
        "THE SCENE!      "
        "      RESPECT TO ALL THOSE WHO KEEP THE OLD MACHINES RUNNING AND THE CREATIVE SPIRIT ALIVE.      "
        "      THIS RELEASE FEATURES ADVANCED BOULDER PHYSICS, HIGHLY OPTIMIZED DIAMOND COLLECTION ROUTINES AND "
        "STATE-OF-THE-ART CAVE EXPLORATION TECHNOLOGY.      WELL... SOMETHING LIKE THAT.      "
        "      NO DRM. NO MICROTRANSACTIONS. NO DAY-ONE PATCHES. JUST A GAME AND A JOYSTICK.      "
        "      SPECIAL GREETINGS TO EVERYONE WHO EVER LOST THEIR LAST LIFE BECAUSE OF A BADLY TIMED BOULDER. "
        "WE FEEL YOUR PAIN.      "
        "      A QUICK REMINDER: BACK UP YOUR DISKS, KEEP YOUR HARDWARE COOL AND NEVER TRUST A BOULDER THAT "
        "LOOKS STATIONARY.      "
        "      [ INSERT COIN... JUST KIDDING. THIS ONE IS FREE. ]      "
        "      IF YOU MADE IT THIS FAR, YOU DESERVE A BONUS LIFE. UNFORTUNATELY, WE SPENT THEM ALL DURING "
        "TESTING.      "
        "      KEEP THE SCENE ALIVE. KEEP CODING. KEEP CREATING. AND MOST IMPORTANTLY, KEEP PLAYING!      "
        "      THAT'S IT FOR NOW. ENOUGH TALKING. THERE ARE DIAMONDS WAITING TO BE COLLECTED!      "
        "                    PRESS ANY KEY TO PLAY!@                    LET'S WRAP!";

    uint32_t hash(uint32_t x) {
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        x ^= x >> 16;
        return x;
    }

    // 0..1 from a hash.
    float unit(uint32_t x) {
        return static_cast<float>(hash(x) & 0xffffu) / 65535.0f;
    }

    // Smooth noise, 0..1, varying over about a unit.
    float valueNoise(float x, float y, uint32_t seed) {
        const float fx = SDL_floorf(x);
        const float fy = SDL_floorf(y);
        const auto corner = [&](float cx, float cy) {
            return unit(static_cast<uint32_t>(static_cast<int>(cx) * 73856093) ^
                        static_cast<uint32_t>(static_cast<int>(cy) * 19349663) ^ seed);
        };
        float u = x - fx;
        float v = y - fy;
        u = u * u * (3 - 2 * u);
        v = v * v * (3 - 2 * v);
        const float top = corner(fx, fy) + (corner(fx + 1, fy) - corner(fx, fy)) * u;
        const float bottom = corner(fx, fy + 1) + (corner(fx + 1, fy + 1) - corner(fx, fy + 1)) * u;
        return top + (bottom - top) * v;
    }

    SDL_FColor rgb(float r, float g, float b, float a = 1.0f) {
        return {r, g, b, a};
    }

    // A colour from the Amiga's 4096: 4 bits each of red, green and blue.
    SDL_FColor amigaColor(uint32_t bits) {
        return rgb(static_cast<float>((bits >> 8) & 15) / 15.0f, static_cast<float>((bits >> 4) & 15) / 15.0f,
                   static_cast<float>(bits & 15) / 15.0f);
    }

    // Round the colour wheel, t in 0..1, bright and saturated.
    SDL_FColor rainbow(float t) {
        t -= SDL_floorf(t);
        const float r = 0.5f + 0.5f * SDL_cosf(2 * SDL_PI_F * (t + 0.0f));
        const float g = 0.5f + 0.5f * SDL_cosf(2 * SDL_PI_F * (t + 0.67f));
        const float b = 0.5f + 0.5f * SDL_cosf(2 * SDL_PI_F * (t + 0.33f));
        return rgb(r, g, b);
    }

    SDL_FColor scaled(SDL_FColor c, float f) {
        return rgb(SDL_clamp(c.r * f, 0.0f, 1.0f), SDL_clamp(c.g * f, 0.0f, 1.0f), SDL_clamp(c.b * f, 0.0f, 1.0f),
                   c.a);
    }

    void fill(SDL_Renderer* renderer, SDL_FColor c, float x, float y, float w, float h) {
        SDL_SetRenderDrawColorFloat(renderer, c.r, c.g, c.b, c.a);
        const SDL_FRect rect = {x, y, w, h};
        SDL_RenderFillRect(renderer, &rect);
    }

    // Stone: warm greys, mottled at a few sizes, with darker and lighter grains, and
    // lighter towards the top (t = 0) where the light comes from.
    SDL_FColor stone(int x, int y, float t) {
        const float fx = static_cast<float>(x);
        const float fy = static_cast<float>(y);
        const float mottle = 0.5f * valueNoise(fx / 28, fy / 28, 1) + 0.28f * valueNoise(fx / 12, fy / 12, 2) +
                             0.22f * valueNoise(fx / 5, fy / 5, 3);
        float bright = (0.62f + 0.7f * mottle) * (1.18f - 0.32f * t);
        const float grain = unit(static_cast<uint32_t>((y / 2) * 4099 + x / 2) * 2654435761u);  // 2x2 grains
        if (grain < 0.06f) {
            bright *= 0.7f;
        } else if (grain > 0.975f) {
            bright *= 1.2f;
        }
        return scaled(rgb(0.66f, 0.61f, 0.56f), bright);
    }

    // Text as pixels that are on or off: the font drawn without smoothing.
    struct Mask {
        int w = 0;
        int h = 0;
        std::vector<uint8_t> on;

        bool at(int x, int y) const {
            return x >= 0 && y >= 0 && x < w && y < h && on[static_cast<size_t>(y * w + x)];
        }
    };

    Mask maskOf(TTF_Font* font, const char* text) {
        Mask mask;
        SDL_Surface* solid = TTF_RenderText_Solid(font, text, 0, SDL_Color{255, 255, 255, 255});
        if (!solid) {
            return mask;
        }
        SDL_Surface* rgba = SDL_ConvertSurface(solid, SDL_PIXELFORMAT_RGBA32);
        SDL_DestroySurface(solid);
        if (!rgba) {
            return mask;
        }
        mask.w = rgba->w;
        mask.h = rgba->h;
        mask.on.assign(static_cast<size_t>(mask.w * mask.h), 0);
        for (int y = 0; y < mask.h; y++) {
            const auto* row = static_cast<const uint8_t*>(rgba->pixels) + y * rgba->pitch;
            for (int x = 0; x < mask.w; x++) {
                // The letters are white, whatever their background came out as.
                mask.on[static_cast<size_t>(y * mask.w + x)] = row[x * 4] > 127 && row[x * 4 + 3] > 127;
            }
        }
        SDL_DestroySurface(rgba);
        return mask;
    }

    // The rows of the mask with anything on, first and last; {h, -1} if none.
    std::pair<int, int> usedRows(const Mask& mask) {
        int first = mask.h;
        int last = -1;
        for (int y = 0; y < mask.h; y++) {
            for (int x = 0; x < mask.w; x++) {
                if (mask.at(x, y)) {
                    first = SDL_min(first, y);
                    last = SDL_max(last, y);
                    break;
                }
            }
        }
        return {first, last};
    }

    Mask rows(const Mask& mask, int first, int last) {
        Mask cut;
        cut.w = mask.w;
        cut.h = SDL_max(0, last - first + 1);
        cut.on.assign(static_cast<size_t>(cut.w * cut.h), 0);
        for (int y = 0; y < cut.h; y++) {
            for (int x = 0; x < cut.w; x++) {
                cut.on[static_cast<size_t>(y * cut.w + x)] = mask.at(x, first + y);
            }
        }
        return cut;
    }

    // Shading in greys for letters coloured as they're drawn: brightest at the top,
    // a little darker towards the bottom (t = 1).
    SDL_FColor sheen(float t) {
        const float bright = 1.0f - 0.35f * t;
        return rgb(bright, bright, bright);
    }

    // How a letter picture is made from a mask.
    struct Style {
        int bevel;    // how deep the lit and shaded edges are
        int outline;  // black, all round
        int shadow;   // soft black, down to the right
    };

    // The mask as the cracktro's letters look: lit from the top left, so the edges
    // facing the light are lighter and the ones facing away darker; color(x, y, t)
    // colouring each pixel (t going from 0 at the top to 1 at the bottom); in a black
    // outline, over a soft black shadow. Grows by the outline all round, and by the
    // shadow more to the right and below.
    template <typename Color>
    SDL_Surface* styled(const Mask& mask, const Style& style, Color color) {
        const int w = mask.w + 2 * style.outline + style.shadow;
        const int h = mask.h + 2 * style.outline + style.shadow;
        SDL_Surface* surface = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
        if (!surface) {
            return nullptr;
        }
        SDL_FillSurfaceRect(surface, nullptr, 0);
        const auto touches = [&](int x, int y) {
            for (int dy = -style.outline; dy <= style.outline; dy++) {
                for (int dx = -style.outline; dx <= style.outline; dx++) {
                    if (dx * dx + dy * dy <= style.outline * style.outline + 1 && mask.at(x + dx, y + dy)) {
                        return true;
                    }
                }
            }
            return false;
        };
        for (int y = 0; y < h; y++) {
            auto* row = static_cast<uint8_t*>(surface->pixels) + y * surface->pitch;
            for (int x = 0; x < w; x++) {
                const int mx = x - style.outline;
                const int my = y - style.outline;
                SDL_FColor c = rgb(0, 0, 0, 0);
                if (mask.at(mx, my)) {
                    bool lit = false;
                    bool dark = false;
                    for (int d = 1; d <= style.bevel; d++) {
                        lit = lit || !mask.at(mx - d, my) || !mask.at(mx, my - d);
                        dark = dark || !mask.at(mx + d, my) || !mask.at(mx, my + d);
                    }
                    const float shade = lit && !dark ? 1.25f : dark && !lit ? 0.55f : 1.0f;
                    const float t = static_cast<float>(my) / static_cast<float>(SDL_max(1, mask.h - 1));
                    c = scaled(color(mx, my, t), shade);
                    c.a = 1;
                } else if (touches(mx, my)) {
                    c = rgb(0, 0, 0, 1);
                } else if (touches(mx - style.shadow, my - style.shadow)) {
                    c = rgb(0, 0, 0, 0.55f);
                }
                row[x * 4 + 0] = static_cast<uint8_t>(c.r * 255);
                row[x * 4 + 1] = static_cast<uint8_t>(c.g * 255);
                row[x * 4 + 2] = static_cast<uint8_t>(c.b * 255);
                row[x * 4 + 3] = static_cast<uint8_t>(c.a * 255);
            }
        }
        return surface;
    }

    // Sizes the font so its capitals are caps pixels high.
    void sizeForCaps(TTF_Font* font, float caps) {
        constexpr float kProbe = 100;
        TTF_SetFontSize(font, kProbe);
        int minX = 0, maxX = 0, minY = 0, maxY = 0, advance = 0;
        TTF_GetGlyphMetrics(font, 'H', &minX, &maxX, &minY, &maxY, &advance);
        TTF_SetFontSize(font, kProbe * caps / static_cast<float>(SDL_max(1, maxY - minY)));
    }

    SDL_Texture* textureOf(SDL_Renderer* renderer, SDL_Surface* surface) {
        SDL_Texture* texture = surface ? SDL_CreateTextureFromSurface(renderer, surface) : nullptr;
        if (texture) {
            SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        }
        return texture;
    }

    SDL_Texture* target(SDL_Renderer* renderer, int w, int h) {
        SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, w, h);
        if (texture) {
            SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        }
        return texture;
    }
}

bool Cracktro::init(SDL_Renderer* renderer, uint64_t ms) {
    m_startMs = ms;
    m_screen = target(renderer, kWidth, kHeight);
    if (!m_screen || !initLetters(renderer)) {
        SDL_Log("Cannot make the cracktro's textures: %s", SDL_GetError());
        destroy();
        return false;
    }

    initGem();
    return true;
}

// The diamond, brilliant cut: an octagonal table on top, the crown's facets
// zigzagging down to the girdle, its widest part (turned half a step), then the
// pavilion narrowing to the culet, a point.
void Cracktro::initGem() {
    constexpr int kSides = 8;
    constexpr float kStep = 2 * SDL_PI_F / kSides;
    m_points.clear();
    for (int k = 0; k < kSides; k++) {
        const float angle = static_cast<float>(k) * kStep;
        m_points.push_back({0.5f * SDL_cosf(angle), -0.62f, 0.5f * SDL_sinf(angle)});  // the table
    }
    for (int k = 0; k < kSides; k++) {
        const float angle = (static_cast<float>(k) + 0.5f) * kStep;
        m_points.push_back({SDL_cosf(angle), -0.26f, SDL_sinf(angle)});  // the girdle
    }
    m_points.push_back({0, 0.94f, 0});  // the culet
    m_edges.clear();
    for (int k = 0; k < kSides; k++) {
        const int next = (k + 1) % kSides;
        const int girdle = kSides + k;
        m_edges.push_back({k, next});                // round the table
        m_edges.push_back({girdle, kSides + next});  // round the girdle
        m_edges.push_back({k, girdle});              // the crown's zigzag...
        m_edges.push_back({next, girdle});           // ...
        m_edges.push_back({girdle, 2 * kSides});     // down to the culet
    }
}

// The logo, the scroller's letters and the strips the scroller is written into.
bool Cracktro::initLetters(SDL_Renderer* renderer) {
    const auto open = [](const char* file) {
        char path[1024];
        SDL_snprintf(path, sizeof(path), "%s%s", SDL_GetBasePath(), file);
        TTF_Font* font = TTF_OpenFont(path, 20);
        if (font) {
            TTF_SetFontHinting(font, TTF_HINTING_MONO);
        } else {
            SDL_Log("Cannot open font %s: %s", path, SDL_GetError());
        }
        return font;
    };
    TTF_Font* font = open(kLogoFont);
    if (!font) {
        return false;
    }

    // The group's logo, a painted picture; failing that, its name carved from stone, as
    // big as fits.
    m_logo = loadTexture(renderer, kLogoImage);
    if (m_logo) {
        float w = 0;
        float h = 0;
        SDL_GetTextureSize(m_logo, &w, &h);
        m_logoLetters = {kLogoGlow, kLogoGlow, w - 2 * kLogoGlow, h - 2 * kLogoGlow};
    } else {
        float caps = kLogoCaps;
        sizeForCaps(font, caps);
        int width = 0;
        int height = 0;
        while (TTF_GetStringSize(font, kLogoText, 0, &width, &height) && width > kLogoMaxWidth && caps > 20) {
            caps -= 1;
            sizeForCaps(font, caps);
        }
        Mask logo = maskOf(font, kLogoText);
        const auto [logoTop, logoBottom] = usedRows(logo);
        logo = rows(logo, logoTop, logoBottom);
        constexpr Style kLogoStyle = {6, 4, 0};
        SDL_Surface* logoSurface = styled(logo, kLogoStyle, stone);
        m_logo = textureOf(renderer, logoSurface);
        SDL_DestroySurface(logoSurface);
        m_logoLetters = {static_cast<float>(kLogoStyle.outline), static_cast<float>(kLogoStyle.outline),
                         static_cast<float>(logo.w), static_cast<float>(logo.h)};
    }

    TTF_CloseFont(font);
    if (!m_logo) {
        return false;
    }

    // The scroller's letters, all cut to the same rows so they stand on one line, in
    // a row in one texture: greys, coloured as they're drawn. Plain, without outline
    // or bevel; the shadow is drawn from them too.
    font = open(kScrollFont);
    if (!font) {
        return false;
    }
    sizeForCaps(font, kScrollCaps);
    std::vector<Mask> masks;
    int top = 1 << 30;
    int bottom = -1;
    for (int c = kFirstChar; c <= kLastChar; c++) {
        const char text[2] = {static_cast<char>(c), 0};
        masks.push_back(c == ' ' ? Mask{} : maskOf(font, text));
        const auto [first, last] = usedRows(masks.back());
        if (last >= 0) {
            top = SDL_min(top, first);
            bottom = SDL_max(bottom, last);
        }
    }
    int minX = 0, maxX = 0, minY = 0, maxY = 0, spaceAdvance = 0;
    TTF_GetGlyphMetrics(font, ' ', &minX, &maxX, &minY, &maxY, &spaceAdvance);
    const int ascent = TTF_GetFontAscent(font);

    // The tag: small, gold to orange, outlined so it reads over anything.
    sizeForCaps(font, kTagCaps);
    Mask tag = maskOf(font, kTagText);
    const auto [tagTop, tagBottom] = usedRows(tag);
    tag = rows(tag, tagTop, tagBottom);
    SDL_Surface* tagSurface = styled(tag, Style{0, 2, 0}, [](int, int, float t) {
        return rgb(1.0f, 0.85f - 0.4f * t, 0.3f - 0.25f * t);
    });
    m_tag = textureOf(renderer, tagSurface);
    SDL_DestroySurface(tagSurface);
    TTF_CloseFont(font);
    if (bottom < 0) {
        return false;
    }

    // The letters stand on the baseline: what's below it (the tails of commas and
    // the like) may dip into the water. The shading goes by the part above it.
    const int baseline = ascent - top;
    const auto shading = [baseline](int, int y, float) {
        return sheen(SDL_min(1.0f, static_cast<float>(y) / static_cast<float>(SDL_max(1, baseline - 1))));
    };
    constexpr Style kScrollStyle = {0, 0, 0};  // just the letters
    std::vector<SDL_Surface*> glyphs;
    int atlasWidth = 0;
    for (int c = kFirstChar; c <= kLastChar; c++) {
        const Mask& mask = masks[static_cast<size_t>(c - kFirstChar)];
        Glyph& glyph = m_glyphs[static_cast<size_t>(c - kFirstChar)];
        glyph = {{0, 0, 0, 0}, static_cast<float>(spaceAdvance)};
        SDL_Surface* surface = mask.w > 0 ? styled(rows(mask, top, bottom), kScrollStyle, shading) : nullptr;
        if (surface) {
            glyph = {{static_cast<float>(atlasWidth), 0, static_cast<float>(surface->w), static_cast<float>(surface->h)},
                     static_cast<float>(mask.w + kLetterGap)};
            atlasWidth += surface->w;
            glyphs.push_back(surface);
        }
    }
    // In the strips the letters stand kShadowOffset down, to leave room for their
    // shadow above.
    const int lettersHeight = bottom - top + 1;
    m_stripHeight = lettersHeight + kShadowOffset;
    m_lettersBottom = static_cast<float>(SDL_min(lettersHeight, baseline) + kShadowOffset);
    SDL_Surface* atlas = SDL_CreateSurface(SDL_max(1, atlasWidth), lettersHeight, SDL_PIXELFORMAT_RGBA32);
    if (atlas) {
        SDL_FillSurfaceRect(atlas, nullptr, 0);
        int x = 0;
        for (SDL_Surface* surface : glyphs) {
            SDL_SetSurfaceBlendMode(surface, SDL_BLENDMODE_NONE);
            SDL_Rect dst = {x, 0, surface->w, surface->h};
            SDL_BlitSurface(surface, nullptr, atlas, &dst);
            x += surface->w;
        }
        m_letters = textureOf(renderer, atlas);
        SDL_DestroySurface(atlas);
    }
    for (SDL_Surface* surface : glyphs) {
        SDL_DestroySurface(surface);
    }

    // Where each letter of the scroll text starts, the whole text's length, and where it stops:
    // with each message's middle in the middle of the screen.
    const ScrollText scroll = parseScrollText(kScrollText);
    m_text = scroll.text;
    m_textX.clear();
    float x = 0;
    for (const char c : m_text) {
        m_textX.push_back(x);
        x += glyphOf(c).advance;
    }
    m_textLength = x;
    m_stops.clear();
    for (const ScrollText::Message& message : scroll.stops) {
        const float right = m_textX[message.end - 1] + glyphOf(m_text[message.end - 1]).src.w;
        m_stops.push_back(SDL_roundf((m_textX[message.begin] + right - kWidth) / 2));
    }

    m_strip = target(renderer, kWidth, m_stripHeight);
    m_coloured = target(renderer, kWidth, m_stripHeight);
    return m_letters && m_strip && m_coloured && m_tag && m_textLength > 0;
}

const Cracktro::Glyph& Cracktro::glyphOf(char c) const {
    if (c < kFirstChar || c > kLastChar) {
        c = ' ';
    }
    return m_glyphs[static_cast<size_t>(c - kFirstChar)];
}

void Cracktro::destroy() {
    for (SDL_Texture** texture : {&m_screen, &m_logo, &m_letters, &m_strip, &m_coloured, &m_tag}) {
        if (*texture) {
            SDL_DestroyTexture(*texture);
            *texture = nullptr;
        }
    }
}

bool Cracktro::musicDue(uint64_t ms) const {
    return ms - m_startMs >= kDecrunchMs;
}

void Cracktro::render(SDL_Renderer* renderer, uint64_t ms, const Tileset& anims) const {
    const uint64_t elapsed = ms - m_startMs;
    if (elapsed < kDecrunchMs) {
        renderDecrunching(renderer, elapsed);
        return;
    }
    const float seconds = static_cast<float>(elapsed - kDecrunchMs) / 1000.0f;
    SDL_Texture* canvas = SDL_GetRenderTarget(renderer);
    SDL_SetRenderTarget(renderer, m_screen);
    renderIntro(renderer, seconds, anims);
    SDL_SetRenderTarget(renderer, canvas);
    const SDL_FRect dest = {kScreenX, kScreenY, kWidth * kScale, kHeight * kScale};
    SDL_RenderTexture(renderer, m_screen, nullptr, &dest);

    // Glints round the logo, swinging with it, as round the title in the menu (on
    // the canvas, so they're the same size there).
    float w = 0;
    float h = 0;
    SDL_GetTextureSize(m_logo, &w, &h);
    const LogoPose pose = logoPose(seconds);
    const float logoX = SDL_floorf((kWidth - w) / 2) + pose.x + m_logoLetters.x;
    const float top = kLogoY + m_logoLetters.y;
    const float a = logoRow(top, pose.scale, top, m_logoLetters.h);
    const float b = logoRow(top + m_logoLetters.h, pose.scale, top, m_logoLetters.h);
    const SDL_FRect title = {kScreenX + logoX * kScale, kScreenY + SDL_min(a, b) * kScale,
                             m_logoLetters.w * kScale, SDL_fabsf(b - a) * kScale};
    drawTitleSparkles(renderer, anims, title, ms);

    // Out of the flash: white over everything, fading.
    if (elapsed < kDecrunchMs + kFlashMs) {
        SDL_BlendMode mode = SDL_BLENDMODE_NONE;
        SDL_GetRenderDrawBlendMode(renderer, &mode);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        const float left = 1.0f - static_cast<float>(elapsed - kDecrunchMs) / kFlashMs;
        fill(renderer, rgb(1, 1, 1, left), 0, 0, kLogicalWidth, kLogicalHeight);
        SDL_SetRenderDrawBlendMode(renderer, mode);
    }
}

// The program decrunching itself: the whole screen, border and all, flickering with
// stripes of colour, a new pattern every frame.
void Cracktro::renderDecrunching(SDL_Renderer* renderer, uint64_t elapsed) const {
    constexpr float kLine = 3;  // a low-res line on the canvas
    const uint32_t frame = static_cast<uint32_t>(elapsed / kFrameMs);
    float y = 0;
    for (uint32_t stripe = 0; y < kLogicalHeight; stripe++) {
        const uint32_t h = hash(frame * 977u + stripe);
        const float height = static_cast<float>(1 + (h >> 12) % 4) * kLine;
        fill(renderer, amigaColor(h & 0xfff), 0, y, kLogicalWidth, height);
        y += height;
    }
}

void Cracktro::renderIntro(SDL_Renderer* renderer, float seconds, const Tileset& anims) const {
    fill(renderer, rgb(0, 0, 0), 0, 0, kWidth, kHeight);

    // Stars between the lines, flying left in layers, the nearer the bigger, faster
    // and brighter: the furthest plain dots, the others the game's glint at its two
    // plain sizes (frames of the twinkle, held still).
    struct Layer {
        int frame;  // of the twinkle; -1 for a dot
        uint32_t count;
        float speed;  // pixels a second
        float bright;
    };
    constexpr Layer kLayers[] = {{-1, 110, 40, 0.45f}, {3, 60, 90, 0.65f}, {0, 34, 180, 0.9f}};
    for (uint32_t layer = 0; layer < std::size(kLayers); layer++) {
        const Layer& l = kLayers[layer];
        for (uint32_t i = 0; i < l.count; i++) {
            const uint32_t seed = layer * 1000u + i;
            const float x0 = unit(seed * 3u + 1u) * kWidth;
            const float y = SDL_floorf(kTopLine + 12 + unit(seed * 3u + 2u) * (kWater - kTopLine - 24));
            float x = x0 - seconds * l.speed;
            x -= SDL_floorf(x / kWidth) * kWidth;
            if (l.frame < 0 || !anims.loaded()) {
                fill(renderer, rgb(l.bright, l.bright, l.bright * 1.1f), SDL_floorf(x), y, 2, 2);
                continue;
            }
            anims.drawCell(renderer, l.frame, static_cast<int>(TileAnim::Twinkle), SDL_floorf(x) - kTileSize / 2.0f,
                           y - kTileSize / 2.0f, false, 0.0, l.bright);
        }
    }

    renderLines(renderer, seconds);
    renderGem(renderer, seconds);

    // The logo, swinging or flipping (see logoPose).
    float w = 0;
    float h = 0;
    SDL_GetTextureSize(m_logo, &w, &h);
    const LogoPose pose = logoPose(seconds);
    const float letterTop = kLogoY + m_logoLetters.y;
    const float a = SDL_roundf(logoRow(kLogoY, pose.scale, letterTop, m_logoLetters.h));
    const float b = SDL_roundf(logoRow(kLogoY + h, pose.scale, letterTop, m_logoLetters.h));
    if (b - a >= 1 || a - b >= 1) {  // not edge on
        const SDL_FRect logo = {SDL_floorf((kWidth - w) / 2) + pose.x, SDL_min(a, b), w, SDL_fabsf(b - a)};
        SDL_RenderTextureRotated(renderer, m_logo, nullptr, &logo, 0, nullptr,
                                 pose.scale < 0 ? SDL_FLIP_VERTICAL : SDL_FLIP_NONE);
    }

    renderScroller(renderer, seconds);
}

// The lines above and below the starfield: a pixel thin, a rainbow running along
// each (the two opposite ways), fading out towards their ends; and the tag on the
// lower one.
void Cracktro::renderLines(SDL_Renderer* renderer, float seconds) const {
    constexpr int kSegments = 64;
    constexpr float kFade = 0.22f;  // of the width, at each end
    std::vector<SDL_Vertex> vertices;
    for (int line = 0; line < 2; line++) {
        const float y = line == 0 ? kTopLine : kWater - 2;
        const float way = line == 0 ? 1.0f : -1.0f;
        const auto at = [&](int k) {
            const float u = static_cast<float>(k) / kSegments;
            const float fade = SDL_min(1.0f, SDL_min(u, 1 - u) / kFade);
            const SDL_FColor c = rainbow(u * 1.5f - way * seconds * 0.35f);
            return SDL_Vertex{{u * kWidth, 0}, {c.r, c.g, c.b, fade * fade * (3 - 2 * fade)}, {0, 0}};
        };
        for (int k = 0; k < kSegments; k++) {
            SDL_Vertex a = at(k);
            SDL_Vertex b = at(k + 1);
            SDL_Vertex c = a;
            SDL_Vertex d = b;
            a.position.y = b.position.y = y;
            c.position.y = d.position.y = y + 2;
            vertices.insert(vertices.end(), {a, b, c, b, d, c});
        }
    }
    SDL_RenderGeometry(renderer, nullptr, vertices.data(), static_cast<int>(vertices.size()), nullptr, 0);

    // The tag, between two little stars, standing on the lower line.
    float w = 0;
    float h = 0;
    SDL_GetTextureSize(m_tag, &w, &h);
    constexpr float kStar = 10.0f;  // a star's outer radius
    const float textX = kTagRight - 2 * kStar - 6 - w;
    const float textY = kWater - 8 - h;
    const SDL_FRect text = {textX, textY, w, h};
    SDL_RenderTexture(renderer, m_tag, nullptr, &text);
    const float starY = textY + h / 2;
    for (float starX : {textX - 6 - kStar, kTagRight - kStar}) {
        std::vector<SDL_Vertex> star;
        const SDL_FColor gold = rgb(1.0f, 0.75f, 0.25f);
        for (int k = 0; k < 10; k++) {
            // A five-pointed star as a fan of triangles from the middle.
            const auto point = [&](int n) {
                const float angle = -SDL_PI_F / 2 + static_cast<float>(n) * SDL_PI_F / 5;
                const float r = n % 2 == 0 ? kStar : kStar * 0.45f;
                return SDL_FPoint{starX + r * SDL_cosf(angle), starY + r * SDL_sinf(angle)};
            };
            star.push_back({{starX, starY}, gold, {0, 0}});
            star.push_back({point(k), gold, {0, 0}});
            star.push_back({point(k + 1), gold, {0, 0}});
        }
        SDL_RenderGeometry(renderer, nullptr, star.data(), static_cast<int>(star.size()), nullptr, 0);
    }
}

// The diamond in the middle as a line vector: just its edges, a pixel thin,
// spinning and tipping to and fro, the lines further back darker.
void Cracktro::renderGem(SDL_Renderer* renderer, float seconds) const {
    constexpr float kRadius = 136;
    constexpr float kEye = 4.0f;  // how far the eye is from the middle, in radii
    const float cx = kWidth / 2.0f;
    const float cy = 304 + SDL_sinf(seconds * 1.3f) * 12;
    const float ay = seconds * 1.1f;
    const float ax = 0.3f + 0.4f * SDL_sinf(seconds * 0.63f);  // mostly tipped towards the eye
    const float az = 0.2f * SDL_sinf(seconds * 0.41f);
    struct Projected {
        float x, y, z;
    };
    std::vector<Projected> projected(m_points.size());
    for (size_t i = 0; i < m_points.size(); i++) {
        const Vec3& v = m_points[i];
        const float x1 = v.x * SDL_cosf(ay) + v.z * SDL_sinf(ay);
        const float z1 = -v.x * SDL_sinf(ay) + v.z * SDL_cosf(ay);
        const float y2 = v.y * SDL_cosf(ax) - z1 * SDL_sinf(ax);
        const float z2 = v.y * SDL_sinf(ax) + z1 * SDL_cosf(ax);
        const float x3 = x1 * SDL_cosf(az) - y2 * SDL_sinf(az);
        const float y3 = x1 * SDL_sinf(az) + y2 * SDL_cosf(az);
        const float perspective = kEye / (kEye + z2);
        projected[i] = {cx + x3 * kRadius * perspective, cy + y3 * kRadius * perspective, z2};
    }
    // Back to front, so the near lines are drawn over the far ones.
    std::vector<Edge> edges = m_edges;
    const auto depth = [&](const Edge& e) {
        return projected[static_cast<size_t>(e.a)].z + projected[static_cast<size_t>(e.b)].z;
    };
    std::sort(edges.begin(), edges.end(), [&](const Edge& p, const Edge& q) { return depth(p) > depth(q); });
    for (const Edge& e : edges) {
        const Projected& a = projected[static_cast<size_t>(e.a)];
        const Projected& b = projected[static_cast<size_t>(e.b)];
        const float near = SDL_clamp(0.5f - (a.z + b.z) / 4, 0.0f, 1.0f);  // 0 at the back, 1 at the front
        const float light = 0.3f + 0.7f * near;
        SDL_SetRenderDrawColorFloat(renderer, 0.35f * light, 0.75f * light, 1.0f * light, 1.0f);
        SDL_RenderLine(renderer, SDL_floorf(a.x), SDL_floorf(a.y), SDL_floorf(b.x), SDL_floorf(b.y));
    }
}

// The scroller: the text running right to left along a sine curve that moves too,
// over water that reflects it, the colours cycling down through the letters. It's
// written into a strip first, coloured row by row into another, then drawn a pixel
// column at a time, each at the curve's height there, so the letters bend with it.
void Cracktro::renderScroller(SDL_Renderer* renderer, float seconds) const {
    // The water: dark blue, deeper further down; alpha over what's there already.
    const auto water = [&](float alpha) {
        for (int row = static_cast<int>(kWater); row < kHeight; row++) {
            const float t = (static_cast<float>(row) - kWater) / (kHeight - kWater);
            fill(renderer, rgb(0.02f, 0.06f + 0.06f * (1 - t), 0.2f + 0.16f * (1 - t), alpha), 0,
                 static_cast<float>(row), kWidth, 1);
        }
    };
    water(1);

    // The text that's on screen, at (dx, dy) in the current target, tinted c.
    float scroll = scrollAt(seconds, m_stops, m_textLength, kSpeed);
    size_t first = 0;
    if (scroll > 0) {  // else it's still coming in from the right
        scroll -= SDL_floorf(scroll / m_textLength) * m_textLength;
        first = static_cast<size_t>(std::upper_bound(m_textX.begin(), m_textX.end(), scroll) - m_textX.begin()) - 1;
    }
    const auto writeText = [&](float dx, float dy, SDL_FColor c) {
        SDL_SetTextureColorModFloat(m_letters, c.r, c.g, c.b);
        size_t i = first;
        for (float x = m_textX[i] - scroll; x < kWidth; i = (i + 1) % m_textX.size()) {
            const Glyph& glyph = glyphOf(m_text[i]);
            if (glyph.src.w > 0) {
                const SDL_FRect dst = {SDL_floorf(x) + dx, dy, glyph.src.w, glyph.src.h};
                SDL_RenderTexture(renderer, m_letters, &glyph.src, &dst);
            }
            x += glyph.advance;
        }
        SDL_SetTextureColorModFloat(m_letters, 1, 1, 1);
    };
    SDL_Texture* screen = SDL_GetRenderTarget(renderer);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_SetRenderTarget(renderer, m_strip);
    SDL_RenderClear(renderer);
    writeText(0, kShadowOffset, rgb(1, 1, 1));

    // Then coloured: the shadow first, flat grey, up and to the right, then the
    // letters over it a row at a time, the colours moving down through them.
    const float h = static_cast<float>(m_stripHeight);
    SDL_SetRenderTarget(renderer, m_coloured);
    SDL_RenderClear(renderer);
    writeText(kShadowOffset, 0, kShadowGrey);
    for (int row = kShadowOffset; row < m_stripHeight; row++) {
        const float r = static_cast<float>(row);
        const SDL_FColor hue = rainbow((r - kShadowOffset) / m_lettersBottom * 0.6f - seconds * 0.45f);
        const SDL_FColor c = rgb(0.3f + 0.7f * hue.r, 0.3f + 0.7f * hue.g, 0.3f + 0.7f * hue.b);  // a little soft
        SDL_SetTextureColorModFloat(m_strip, c.r, c.g, c.b);
        const SDL_FRect line = {0, r, kWidth, 1};
        SDL_RenderTexture(renderer, m_strip, &line, &line);
    }
    SDL_SetTextureColorModFloat(m_strip, 1, 1, 1);
    SDL_SetRenderTarget(renderer, screen);

    // Column by column along the curve: the letters' bottoms come down to just above
    // the water at most.
    const float middle = kWater - 8 - kWaveHeight - m_lettersBottom;
    float ys[kWidth];
    for (int column = 0; column < kWidth; column++) {
        const float x = static_cast<float>(column);
        ys[column] = SDL_roundf(middle + kWaveHeight * SDL_sinf(x * (2 * SDL_PI_F / kWaveLength) - seconds * kWaveSpeed));
        const SDL_FRect src = {x, 0, 1, h};
        const SDL_FRect dst = {x, ys[column], 1, h};
        SDL_RenderTexture(renderer, m_coloured, &src, &dst);
    }

    // The reflection: upside down, squashed, rippling, and under the water, so it's
    // dim and blue; further down the higher the letters are above the water.
    SDL_SetTextureColorModFloat(m_coloured, 0.6f, 0.75f, 1.0f);
    for (int column = 0; column < kWidth; column++) {
        const float x = static_cast<float>(column);
        const float above = kWater - (ys[column] + m_lettersBottom);
        const float ripple = SDL_roundf(SDL_sinf(seconds * 6 + x * 0.0375f) * 4);
        const SDL_FRect src = {x, 0, 1, h};
        const SDL_FRect dst = {x, kWater + 4 + SDL_roundf(above * 0.4f) + ripple, 1, SDL_roundf(h * 0.5f)};
        SDL_RenderTextureRotated(renderer, m_coloured, &src, &dst, 0, nullptr, SDL_FLIP_VERTICAL);
    }
    SDL_SetTextureColorModFloat(m_coloured, 1, 1, 1);
    SDL_BlendMode mode = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &mode);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    water(0.6f);
    SDL_SetRenderDrawBlendMode(renderer, mode);
}
