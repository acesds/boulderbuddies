/*
 * tileset.h - The sprite sheet (assets/graphics/tiles.png) and what is where on it.
 *
 * The sheet holds 48x48 sprites, 8 per row, in the order of the Sprite enum below.
 * The same class also loads the player sheet, which is a grid (see playeranim.h).
 * Replacing the art means replacing tiles.png and keeping that order; the placeholder
 * sheet comes from tools/make_placeholder_tiles.py.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <SDL3/SDL.h>
#include <cstdint>
#include "palette.h"
#include "tiles.h"

enum class Sprite : uint16_t {
    // Terrain (opaque, fills the cell)
    Empty,
    Dirt,
    Bedrock,
    BrickWall,
    CrumbleWall,
    GhostWall,
    Quicksand,
    Glowmoss,
    PrismWall,
    GooPool,
    LiftClosed,
    LiftOpen,
    DoorRed,
    DoorYellow,
    DoorGreen,
    DoorBlue,

    // Objects, enemies and players (transparent, drawn over Empty)
    Boulder,
    Emerald,
    Diamond,
    Nut,
    Bomb,
    Dynamite,
    KeyRed,
    KeyYellow,
    KeyGreen,
    KeyBlue,
    Lantern,
    Termite,
    Flutter,
    Glimmerbug,
    Nibbler,
    Franka,
    Tilda,

    // Effects (transparent)
    ExplosionFresh,
    ExplosionFading,

    // Variants of objects above
    LanternLit,
    DynamiteLit,
    PrismWallActive,

    // More looks for the most common terrain (see terrainVariant)
    EmptyB,
    EmptyC,
    DirtB,
    DirtC,
    BedrockB,
    BedrockC,

    // Added later (kept at the end so the sheet's order stays)
    Drop,
    DirtD,  // with a root
    DirtE,  // with a big stone
    DirtF,  // with a streak of clay and a snail shell
    // Ragged bites out of a tile's side where it borders open cave (see raggedEdge):
    // top, right, bottom, left, in three looks. Dirt's have their
    // rim drawn in; glowmoss's rim is separate, so it can pulse with the moss.
    DirtEdgeTop,
    DirtEdgeRight,
    DirtEdgeBottom,
    DirtEdgeLeft,
    DirtEdgeTopB,
    DirtEdgeRightB,
    DirtEdgeBottomB,
    DirtEdgeLeftB,
    DirtEdgeTopC,
    DirtEdgeRightC,
    DirtEdgeBottomC,
    DirtEdgeLeftC,
    MossEdgeTop,
    MossEdgeRight,
    MossEdgeBottom,
    MossEdgeLeft,
    MossEdgeTopB,
    MossEdgeRightB,
    MossEdgeBottomB,
    MossEdgeLeftB,
    MossEdgeTopC,
    MossEdgeRightC,
    MossEdgeBottomC,
    MossEdgeLeftC,
    MossRimTop,
    MossRimRight,
    MossRimBottom,
    MossRimLeft,
    MossRimTopB,
    MossRimRightB,
    MossRimBottomB,
    MossRimLeftB,
    MossRimTopC,
    MossRimRightC,
    MossRimBottomC,
    MossRimLeftC,
    // Glowmoss's bite where it borders dirt or quicksand: the earth next door showing in it.
    MossDirtEdgeTop,
    MossDirtEdgeRight,
    MossDirtEdgeBottom,
    MossDirtEdgeLeft,
    MossDirtEdgeTopB,
    MossDirtEdgeRightB,
    MossDirtEdgeBottomB,
    MossDirtEdgeLeftB,
    MossDirtEdgeTopC,
    MossDirtEdgeRightC,
    MossDirtEdgeBottomC,
    MossDirtEdgeLeftC,
    // A door swung open while a buddy goes through, one per key colour like DoorRed.
    DoorOpenRed,
    DoorOpenYellow,
    DoorOpenGreen,
    DoorOpenBlue,
    // Pieces that round off the corners of soft terrain's ragged edges (see
    // cornerPiece and edgeCorner): for each set of edges, the outer corners, then the
    // inner ones, each top left, top right, bottom right, bottom left.
    DirtCorners,
    MossCorners = DirtCorners + 8,
    MossRimCorners = MossCorners + 8,
    MossDirtCorners = MossRimCorners + 8,
    LastCorner = MossDirtCorners + 7,
    // The front of DoorOpenRed and the others, the opening see-through: the arch, the
    // door leaf and the step, drawn over a buddy going through so they pass behind.
    DoorFrontRed,
    DoorFrontYellow,
    DoorFrontGreen,
    DoorFrontBlue,
    StarOpal,
    HardNut,
    HardNutCracked,
    Chest,
    ChestFull,
    // The dwarf, from the side, heading right (what he drinks from the front).
    // More of all this further down.
    DwarfWalk,
    DwarfWalkB,
    DwarfDig,
    DwarfDigB,
    DwarfAngry,
    DwarfAngryB,
    DwarfSack,  // on his back, over the others
    DwarfBeer,
    DwarfDrink,
    DwarfFoam,
    // The same, furious.
    DwarfFuryRun,
    DwarfFuryRunB,
    DwarfFuryDig,
    DwarfFuryDigB,
    DwarfFuryStamp,
    DwarfFuryStampB,
    // The rest of the calm one's walk and of his stroke with the pickaxe.
    DwarfStand,
    DwarfWalkC,
    DwarfWalkD,
    DwarfDigC,
    DwarfDigD,
    // Coming down, seen from the front, and going up, from behind.
    DwarfFrontStand,
    DwarfFrontWalk,
    DwarfFrontWalkB,
    DwarfFrontDig,
    DwarfFrontDigB,
    DwarfFrontDigC,
    DwarfFrontDigD,
    DwarfBackStand,
    DwarfBackWalk,
    DwarfBackWalkB,
    DwarfBackDig,
    DwarfBackDigB,
    DwarfBackDigC,
    DwarfBackDigD,
    DwarfSackFront,  // under him: it peeps out behind his shoulder
    DwarfSackBack,
    // The rest of his fury, from all sides.
    DwarfFuryRunC,
    DwarfFuryRunD,
    DwarfFuryDigC,
    DwarfFuryDigD,
    DwarfFuryFrontRun,
    DwarfFuryFrontRunB,
    DwarfFuryFrontDig,
    DwarfFuryFrontDigB,
    DwarfFuryFrontDigC,
    DwarfFuryFrontDigD,
    DwarfFuryBackRun,
    DwarfFuryBackRunB,
    DwarfFuryBackDig,
    DwarfFuryBackDigB,
    DwarfFuryBackDigC,
    DwarfFuryBackDigD,
    DwarfFrontAngry,
    DwarfFrontAngryB,
    DwarfHiccup,
    DwarfNap,  // on his pickaxe
    DwarfNapB,
    DwarfGem,  // admiring one
    DwarfGemB,
    DwarfPat,  // from the side; his arm reaches into the next cell
    DwarfPatB,
    DwarfPatArm,
    DwarfPatArmB,
    Heart,
    KingFirst,  // the king: all of the dwarf's again, from DwarfWalk on, with a crown (see kingSprite())
};

// The king's picture for one of the dwarf's.
constexpr Sprite kingSprite(Sprite dwarf) {
    return static_cast<Sprite>(static_cast<int>(Sprite::KingFirst) + static_cast<int>(dwarf) -
                               static_cast<int>(Sprite::DwarfWalk));
}

// Where on a grid sheet (players, enemies) a frame is.
struct SheetCell {
    int column = 0;
    int row = 0;
    bool flip = false;   // mirrored left to right, e.g. the side view facing left
    double angle = 0.0;  // turned clockwise, in degrees, e.g. a beetle heading right
};

class Tileset {
 public:
    // Loads the sheet. If it can't be loaded, draw() falls back to magenta squares, so
    // a missing file is obvious but not fatal.
    bool load(SDL_Renderer* renderer, const char* path);
    void destroy();

    // Draws one sprite with its top-left corner at (x, y), in logical pixels, turned
    // clockwise by angle degrees around its centre.
    void draw(SDL_Renderer* renderer, Sprite sprite, float x, float y, double angle = 0.0, float opacity = 1.0f) const;

    // Draws one sprite mirrored left to right if flip.
    void drawFlipped(SDL_Renderer* renderer, Sprite sprite, float x, float y, bool flip) const;

    // Draws a sprite darkened to brightness (0..1), e.g. glowmoss pulsing.
    void drawDimmed(SDL_Renderer* renderer, Sprite sprite, float x, float y, float brightness) const;

    // Draws only the top `rows` pixel rows of a sprite, at the bottom of the cell at
    // (x, y): something sunk that far into quicksand.
    void drawSunk(SDL_Renderer* renderer, Sprite sprite, float x, float y, int rows) const;

    // Draws only the part of a sprite inside part (in pixels within the sprite), where
    // it would be if drawn whole at (x, y), darkened to brightness (0..1).
    void drawPart(SDL_Renderer* renderer, Sprite sprite, float x, float y, const SDL_Rect& part,
                  float brightness = 1.0f) const;

    // Draws the sprite at (column, row) of the sheet, mirrored left to right if flip.
    // For sheets laid out in a grid, like the player sheet (see playeranim.h).
    // Darkened to brightness (0..1), like drawDimmed, unless it's 1.
    void drawCell(SDL_Renderer* renderer, int column, int row, float x, float y, bool flip = false, double angle = 0.0,
                  float opacity = 1.0f, float brightness = 1.0f) const;

    // Blends neighbouring pixels while sprites are drawn smaller than they are, instead of
    // leaving some of them out. At full size it's to be off, so they stay crisp.
    void setSmooth(bool smooth) const;

    bool loaded() const {
        return m_texture != nullptr;
    }

 private:
    SDL_Texture* m_texture = nullptr;
    int m_columns = 1;
};

// The sprite for a cell. Ghost walls look like empty cave until revealed; the exit (the
// lift) is a dark archway until it opens; prism walls light up while active.
Sprite spriteForCell(const Cell& cell, bool liftOpen, bool prismActive = false);

Sprite spriteForCharacter(Character character);

// Empty cave and bedrock have three looks each, dirt six (three of them rarer, with a
// root, a stone or clay); this picks one by position, so
// big areas don't look stamped but a cell always looks the same. Other sprites are
// returned unchanged.
Sprite terrainVariant(Sprite sprite, int x, int y);

// The ragged bite out of side (0 top, 1 right, 2 bottom, 3 left) of the tile at
// (x, y), from the set starting at first (DirtEdgeTop, MossEdgeTop,
// MossDirtEdgeTop or MossRimTop), in one of its
// three looks, picked by position like terrainVariant.
Sprite raggedEdge(Sprite first, int side, int x, int y);

// What's next to a tile, as its edges see it: open is cave or what stands in it (an
// object, an enemy, a door, a hidden ghost wall); outside the cave, Empty and not
// open.
struct Surround {
    TileType type = TileType::Empty;
    bool open = false;
};

// The set of edges (the top one, see raggedEdge) along the side of a tile of type
// self that borders other, or Empty if it has none there. Only dirt and
// glowmoss have edges: ragged towards open cave, glowmoss
// also towards dirt and quicksand, with the earth showing in the bite; none towards a
// wall (which holds it in shape) or its own kind. Quicksand is straight all round, which
// tells it from dirt where it borders the cave.
Sprite edgeToward(TileType self, Surround other);

// How the corner (0 top left, 1 top right, 2 bottom right, 3 bottom left) of the
// tile in the middle of around ([row][column]) is rounded off: with which set of
// edges, and whether it's an inner corner; set is Empty if it's left as its sides
// make it (see cornerPiece).
struct EdgeCorner {
    Sprite set = Sprite::Empty;
    bool inner = false;
};
EdgeCorner edgeCorner(const Surround around[3][3], int corner);

// The piece drawn over the corner of a tile, after its edges, that rounds it off:
// for set (a ragged set from edgeToward, or MossRimTop), outer or inner.
Sprite cornerPiece(Sprite set, bool inner, int corner);

