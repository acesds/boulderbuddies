/*
 * tileset.cpp - Sprite sheet loading and drawing.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "tileset.h"

#include "layout.h"
#include "texture.h"

namespace {
    Sprite offset(Sprite first, uint8_t index) {
        return static_cast<Sprite>(static_cast<int>(first) + index);
    }
}

bool Tileset::load(SDL_Renderer* renderer, const char* path) {
    m_texture = loadTexture(renderer, path);
    if (!m_texture) {
        return false;
    }

    float width = 0;
    float height = 0;
    SDL_GetTextureSize(m_texture, &width, &height);
    m_columns = SDL_max(1, static_cast<int>(width) / kTileSize);
    return true;
}

void Tileset::destroy() {
    if (m_texture) {
        SDL_DestroyTexture(m_texture);
        m_texture = nullptr;
    }
}

void Tileset::setSmooth(bool smooth) const {
    if (m_texture) {
        SDL_SetTextureScaleMode(m_texture, smooth ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    }
}

void Tileset::draw(SDL_Renderer* renderer, Sprite sprite, float x, float y, double angle, float opacity) const {
    const SDL_FRect dest = {x, y, kTileSize, kTileSize};

    if (!m_texture) {
        SDL_SetRenderDrawColor(renderer, 255, 0, 255, SDL_ALPHA_OPAQUE);
        SDL_RenderFillRect(renderer, &dest);
        return;
    }

    const int index = static_cast<int>(sprite);
    const SDL_FRect source = {static_cast<float>((index % m_columns) * kTileSize),
                              static_cast<float>((index / m_columns) * kTileSize), kTileSize, kTileSize};
    if (opacity < 1.0f) {
        SDL_SetTextureAlphaModFloat(m_texture, opacity);
    }
    if (angle == 0.0) {
        SDL_RenderTexture(renderer, m_texture, &source, &dest);
    } else {
        SDL_RenderTextureRotated(renderer, m_texture, &source, &dest, angle, nullptr, SDL_FLIP_NONE);
    }
    if (opacity < 1.0f) {
        SDL_SetTextureAlphaModFloat(m_texture, 1.0f);
    }
}

void Tileset::drawFlipped(SDL_Renderer* renderer, Sprite sprite, float x, float y, bool flip) const {
    const int index = static_cast<int>(sprite);
    drawCell(renderer, index % m_columns, index / m_columns, x, y, flip);
}

void Tileset::drawDimmed(SDL_Renderer* renderer, Sprite sprite, float x, float y, float brightness) const {
    if (m_texture) {
        SDL_SetTextureColorModFloat(m_texture, brightness, brightness, brightness);
    }
    draw(renderer, sprite, x, y);
    if (m_texture) {
        SDL_SetTextureColorModFloat(m_texture, 1.0f, 1.0f, 1.0f);
    }
}

void Tileset::drawSunk(SDL_Renderer* renderer, Sprite sprite, float x, float y, int rows) const {
    rows = SDL_clamp(rows, 0, kTileSize);
    const SDL_FRect dest = {x, y + static_cast<float>(kTileSize - rows), kTileSize, static_cast<float>(rows)};
    if (!m_texture) {
        SDL_SetRenderDrawColor(renderer, 255, 0, 255, SDL_ALPHA_OPAQUE);
        SDL_RenderFillRect(renderer, &dest);
        return;
    }
    const int index = static_cast<int>(sprite);
    const SDL_FRect source = {static_cast<float>((index % m_columns) * kTileSize),
                              static_cast<float>((index / m_columns) * kTileSize), kTileSize, static_cast<float>(rows)};
    SDL_RenderTexture(renderer, m_texture, &source, &dest);
}

void Tileset::drawPart(SDL_Renderer* renderer, Sprite sprite, float x, float y, const SDL_Rect& part,
                       float brightness) const {
    const SDL_FRect dest = {x + static_cast<float>(part.x), y + static_cast<float>(part.y),
                            static_cast<float>(part.w), static_cast<float>(part.h)};
    if (!m_texture) {
        SDL_SetRenderDrawColor(renderer, 255, 0, 255, SDL_ALPHA_OPAQUE);
        SDL_RenderFillRect(renderer, &dest);
        return;
    }
    const int index = static_cast<int>(sprite);
    const SDL_FRect source = {static_cast<float>((index % m_columns) * kTileSize + part.x),
                              static_cast<float>((index / m_columns) * kTileSize + part.y),
                              static_cast<float>(part.w), static_cast<float>(part.h)};
    if (brightness < 1.0f) {
        SDL_SetTextureColorModFloat(m_texture, brightness, brightness, brightness);
    }
    SDL_RenderTexture(renderer, m_texture, &source, &dest);
    if (brightness < 1.0f) {
        SDL_SetTextureColorModFloat(m_texture, 1.0f, 1.0f, 1.0f);
    }
}

void Tileset::drawCell(SDL_Renderer* renderer, int column, int row, float x, float y, bool flip, double angle,
                       float opacity, float brightness) const {
    const SDL_FRect dest = {x, y, kTileSize, kTileSize};
    if (!m_texture) {
        SDL_SetRenderDrawColor(renderer, 255, 0, 255, SDL_ALPHA_OPAQUE);
        SDL_RenderFillRect(renderer, &dest);
        return;
    }
    const SDL_FRect source = {static_cast<float>(column * kTileSize), static_cast<float>(row * kTileSize), kTileSize,
                              kTileSize};
    if (opacity < 1.0f) {
        SDL_SetTextureAlphaModFloat(m_texture, opacity);
    }
    if (brightness < 1.0f) {
        SDL_SetTextureColorModFloat(m_texture, brightness, brightness, brightness);
    }
    SDL_RenderTextureRotated(renderer, m_texture, &source, &dest, angle, nullptr,
                             flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    if (opacity < 1.0f) {
        SDL_SetTextureAlphaModFloat(m_texture, 1.0f);
    }
    if (brightness < 1.0f) {
        SDL_SetTextureColorModFloat(m_texture, 1.0f, 1.0f, 1.0f);
    }
}

Sprite spriteForCell(const Cell& cell, bool liftOpen, bool prismActive) {
    switch (cell.type) {
        case TileType::Empty:
            return Sprite::Empty;
        case TileType::Dirt:
            return Sprite::Dirt;
        case TileType::Bedrock:
            return Sprite::Bedrock;
        case TileType::BrickWall:
            return Sprite::BrickWall;
        case TileType::CrumbleWall:
            return Sprite::CrumbleWall;
        case TileType::GhostWall:
            // variant 1 = revealed (set by the simulation once a player bumps into it)
            return cell.variant ? Sprite::GhostWall : Sprite::Empty;
        case TileType::Quicksand:
            return Sprite::Quicksand;
        case TileType::Glowmoss:
            return Sprite::Glowmoss;
        case TileType::PrismWall:
            return prismActive ? Sprite::PrismWallActive : Sprite::PrismWall;
        case TileType::GooPool:
            return Sprite::GooPool;
        case TileType::Door:
            return offset(Sprite::DoorRed, cell.variant);
        case TileType::Lift:
            return liftOpen ? Sprite::LiftOpen : Sprite::LiftClosed;
        case TileType::Explosion:
            return Sprite::Empty;  // the cloud itself is drawn over everything else
        case TileType::Boulder:
            return Sprite::Boulder;
        case TileType::Emerald:
            return Sprite::Emerald;
        case TileType::Diamond:
            return Sprite::Diamond;
        case TileType::Nut:
            return Sprite::Nut;
        case TileType::Bomb:
            return Sprite::Bomb;
        case TileType::Drop:
            return Sprite::Drop;
        case TileType::Dynamite:
            return Sprite::Dynamite;
        case TileType::Key:
            return offset(Sprite::KeyRed, cell.variant);
        case TileType::Lantern:
            return cell.variant ? Sprite::LanternLit : Sprite::Lantern;
        case TileType::StarOpal:
            return Sprite::StarOpal;
        case TileType::HardNut:
            return cell.variant ? Sprite::HardNutCracked : Sprite::HardNut;
        case TileType::Chest:
            return cell.variant ? Sprite::ChestFull : Sprite::Chest;
        case TileType::Dwarf:
            return cell.variant == kDwarfKing ? kingSprite(Sprite::DwarfStand) : Sprite::DwarfStand;
        case TileType::Termite:
            return Sprite::Termite;
        case TileType::Flutter:
            return Sprite::Flutter;
        case TileType::Glimmerbug:
            return Sprite::Glimmerbug;
        case TileType::Nibbler:
            return Sprite::Nibbler;
    }
    return Sprite::Empty;
}

Sprite terrainVariant(Sprite sprite, int x, int y) {
    // A cheap hash of the position; the two primes spread neighbours apart.
    const uint32_t hash = static_cast<uint32_t>(x) * 73856093u ^ static_cast<uint32_t>(y) * 19349663u;
    switch (sprite) {
        case Sprite::Empty: {
            constexpr Sprite kEmpty[] = {Sprite::Empty, Sprite::EmptyB, Sprite::EmptyC};
            return kEmpty[(hash >> 4) % 3];
        }
        case Sprite::Dirt: {
            // Mostly the three plain looks; now and then (one in eight) a root, a stone
            // or clay.
            const uint32_t pick = (hash >> 4) % 24;
            constexpr Sprite kRare[] = {Sprite::DirtD, Sprite::DirtE, Sprite::DirtF};
            constexpr Sprite kPlain[] = {Sprite::Dirt, Sprite::DirtB, Sprite::DirtC};
            return pick >= 21 ? kRare[pick - 21] : kPlain[pick % 3];
        }
        case Sprite::Bedrock: {
            constexpr Sprite kBedrock[] = {Sprite::Bedrock, Sprite::BedrockB, Sprite::BedrockC};
            return kBedrock[(hash >> 4) % 3];
        }
        default:
            return sprite;
    }
}

Sprite raggedEdge(Sprite first, int side, int x, int y) {
    // Along a horizontal edge the look changes with x, along a vertical one with y,
    // so a long straight edge doesn't repeat every tile.
    const uint32_t along = static_cast<uint32_t>(side % 2 == 0 ? x : y);
    const uint32_t across = static_cast<uint32_t>(side % 2 == 0 ? y : x);
    const uint32_t look = (along * 2654435761u ^ across * 40503u) >> 7;
    return static_cast<Sprite>(static_cast<int>(first) + static_cast<int>(look % 3) * 4 + side);
}

namespace {
    constexpr int kSideDx[] = {0, 1, 0, -1};  // top, right, bottom, left
    constexpr int kSideDy[] = {-1, 0, 1, 0};
    constexpr int kCornerDx[] = {-1, 1, 1, -1};  // top left, top right, bottom right, bottom left
    constexpr int kCornerDy[] = {-1, -1, 1, 1};
}

Sprite edgeToward(TileType self, Surround other) {
    Sprite cave = Sprite::Empty;
    switch (self) {
        case TileType::Dirt:
            cave = Sprite::DirtEdgeTop;
            break;
        case TileType::Glowmoss:
            cave = Sprite::MossEdgeTop;
            break;
        default:
            return Sprite::Empty;
    }
    if (other.open) {
        return cave;
    }
    const bool earth = other.type == TileType::Dirt || other.type == TileType::Quicksand;
    return self == TileType::Glowmoss && earth ? Sprite::MossDirtEdgeTop : Sprite::Empty;
}

EdgeCorner edgeCorner(const Surround around[3][3], int corner) {
    // The sides either side of the corner, the neighbours across them, and the one
    // diagonally across the corner.
    const int sideA = corner;
    const int sideB = (corner + 3) % 4;
    const Surround& self = around[1][1];
    const Surround& a = around[1 + kSideDy[sideA]][1 + kSideDx[sideA]];
    const Surround& b = around[1 + kSideDy[sideB]][1 + kSideDx[sideB]];
    const Surround& across = around[1 + kCornerDy[corner]][1 + kCornerDx[corner]];
    const Sprite towardA = edgeToward(self.type, a);
    const Sprite towardB = edgeToward(self.type, b);
    // Outer: the tile bites into both, the same way.
    if (towardA != Sprite::Empty && towardA == towardB) {
        return {towardA, false};
    }
    // Inner: the tile joins up with both, and they both bite into what's across.
    if (towardA != Sprite::Empty || towardB != Sprite::Empty || a.open || b.open) {
        return {};
    }
    if (edgeToward(a.type, self) != Sprite::Empty || edgeToward(b.type, self) != Sprite::Empty) {
        return {};
    }
    const Sprite aAcross = edgeToward(a.type, across);  // a's side towards it is sideB
    const Sprite bAcross = edgeToward(b.type, across);
    if (aAcross == Sprite::Empty || bAcross == Sprite::Empty) {
        return {};
    }
    const Sprite own = edgeToward(self.type, across);
    if (own == Sprite::Empty) {
        return {};
    }
    return {own, true};
}

Sprite cornerPiece(Sprite set, bool inner, int corner) {
    Sprite first = Sprite::Empty;
    switch (set) {
        case Sprite::DirtEdgeTop:
            first = Sprite::DirtCorners;
            break;
        case Sprite::MossEdgeTop:
            first = Sprite::MossCorners;
            break;
        case Sprite::MossRimTop:
            first = Sprite::MossRimCorners;
            break;
        case Sprite::MossDirtEdgeTop:
            first = Sprite::MossDirtCorners;
            break;
        default:
            return Sprite::Empty;
    }
    return static_cast<Sprite>(static_cast<int>(first) + (inner ? 4 : 0) + corner);
}

Sprite spriteForCharacter(Character character) {
    return character == kTilda ? Sprite::Tilda : Sprite::Franka;
}
