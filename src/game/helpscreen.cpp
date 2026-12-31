/*
 * helpscreen.cpp - The help's pages and how they're laid out.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "helpscreen.h"

#include <iterator>
#include <string>
#include "enemyanim.h"
#include "language.h"
#include "layout.h"
#include "level.h"
#include "text.h"
#include "tileanim.h"

namespace {
    constexpr int kMaxEntries = 6;
    constexpr uint64_t kPictureMs = 250;  // each, where there are two
    constexpr uint64_t kSnoreMs = 1150;   // breathing in, or out: as slowly as in a cave

    struct HelpEntry {
        char tile;  // its map character (docs/level-format.md); 0 where a page has fewer
        Str name;
        Str text;
        Sprite pictures[2] = {Sprite::Empty, Sprite::Empty};  // instead of the tile's own, by turns
        uint64_t pictureMs = kPictureMs;
    };

    struct HelpPage {
        Str title;
        HelpEntry entries[kMaxEntries];
    };

    constexpr HelpPage kPages[] = {
        {Str::HelpTreasure,
         {{'*', Str::TileEmerald, Str::HelpEmerald},
          {'d', Str::TileDiamond, Str::HelpDiamond},
          {'n', Str::TileNut, Str::HelpNut},
          {'!', Str::TileDynamite, Str::HelpDynamite},
          {'r', Str::HelpKeysName, Str::HelpKeys},
          {'X', Str::TileExit, Str::HelpExit}}},
        {Str::HelpGround,
         {{'.', Str::TileDirt, Str::HelpDirt},
          {'o', Str::TileBoulder, Str::HelpBoulder},
          {'#', Str::TileBedrock, Str::HelpBedrock},
          {'=', Str::TileBrickWall, Str::HelpBrickWall},
          {'%', Str::TileCrumbleWall, Str::HelpCrumbleWall},
          {'?', Str::TileGhostWall, Str::HelpGhostWall}}},
        {Str::HelpDangers,
         {{'@', Str::TileBomb, Str::HelpBomb},
          {'~', Str::TileLava, Str::HelpLava},
          {':', Str::TileQuicksand, Str::HelpQuicksand},
          {'$', Str::TilePrismWall, Str::HelpPrismWall},
          {'m', Str::TileMoss, Str::HelpMoss},
          {',', Str::TileDrop, Str::HelpDrop}}},
        {Str::HelpMonsters,
         {{'T', Str::TileTermite, Str::HelpTermite},
          {'F', Str::TileFlutter, Str::HelpFlutter},
          {'L', Str::TileGlimmerbug, Str::HelpGlimmerbug},
          {'N', Str::TileNibbler, Str::HelpNibbler},
          {'i', Str::TileLantern, Str::HelpLantern}}},
        {Str::HelpDwarfs,
         {{'u', Str::TileStarOpal, Str::HelpStarOpal},
          {'h', Str::TileHardNut, Str::HelpHardNut},
          {'D', Str::TileDwarf, Str::HelpDwarf},
          {'C', Str::TileChest, Str::HelpChest, {Sprite::ChestFull, Sprite::ChestFull}},
          {'D', Str::HelpAngryDwarfName, Str::HelpAngryDwarf, {Sprite::DwarfFuryStamp, Sprite::DwarfFuryStampB}},
          {'K', Str::TileDwarfKing, Str::HelpDwarfKing,
           {kingSprite(Sprite::DwarfNap), kingSprite(Sprite::DwarfNapB)}, kSnoreMs}}},
    };
    constexpr int kNumPages = static_cast<int>(std::size(kPages));

    // Layout (logical pixels).
    constexpr float kPanelX = 48.0f;
    constexpr float kPanelY = 20.0f;
    constexpr float kPanelW = kLogicalWidth - 2 * kPanelX;
    constexpr float kPanelH = kLogicalHeight - 2 * kPanelY;
    constexpr float kTitleY = 44.0f;
    constexpr float kFooterY = 658.0f;
    constexpr float kEntriesTop = 90.0f;
    constexpr float kEntriesHeight = kFooterY - kEntriesTop - 8.0f;
    constexpr float kPictureX = kPanelX + 40.0f;
    constexpr float kTextX = kPictureX + kTileSize + 28.0f;
    constexpr float kTextWidth = kPanelX + kPanelW - 32.0f - kTextX;
    constexpr float kLineHeight = 28.0f;
    constexpr float kArrowGap = 28.0f;

    // The tile as it looks in a cave, on a piece of empty cave. Monsters move, and
    // the star opal shimmers.
    void drawPicture(SDL_Renderer* renderer, const Tileset& tiles, const Tileset& enemies, const Tileset& anims,
                     const HelpEntry& entry, float x, float y) {
        Cell cell;
        cellFromChar(entry.tile, cell);
        tiles.draw(renderer, Sprite::Empty, x, y);
        if (entry.pictures[0] != Sprite::Empty) {
            tiles.draw(renderer, entry.pictures[SDL_GetTicks() / entry.pictureMs % 2], x, y);
        } else if (isEnemy(cell.type)) {
            const SheetCell frame = enemyFrame(cell.type, true, Direction::Up, SDL_GetTicks());
            enemies.drawCell(renderer, frame.column, frame.row, x, y, frame.flip, frame.angle);
        } else if (cell.type == TileType::StarOpal && anims.loaded()) {
            drawStarOpal(renderer, anims, 0, 0, SDL_GetTicks(), x, y);
        } else if (cell.type == TileType::GhostWall) {
            tiles.draw(renderer, Sprite::GhostWall, x, y, 0.0, 0.7f);  // as once it's found
        } else {
            tiles.draw(renderer, spriteForCell(cell, true), x, y);
        }
    }
}

void HelpScreen::open() {
    m_page = 0;
}

bool HelpScreen::update(const MenuInput& input) {
    if (input.back || (input.select && m_page == kNumPages - 1)) {
        return false;
    }
    if (input.select || input.right || input.down) {
        m_page = (m_page + 1) % kNumPages;
    } else if (input.left || input.up) {
        m_page = (m_page + kNumPages - 1) % kNumPages;
    }
    return true;
}

void HelpScreen::render(SDL_Renderer* renderer, const Tileset& tiles, const Tileset& enemies,
                        const Tileset& anims) const {
    const HelpPage& page = kPages[m_page];
    const float centerX = kLogicalWidth / 2.0f;
    drawPanel(renderer, kPanelX, kPanelY, kPanelW, kPanelH);

    const std::string title =
        std::string(tr(page.title)) + "  " + std::to_string(m_page + 1) + "/" + std::to_string(kNumPages);
    drawTextShadowed(renderer, centerX, kTitleY, title.c_str(), kUiText, 1, Align::Center);
    const float arrowX = textWidth(title.c_str()) / 2.0f + kArrowGap;
    drawArrow(renderer, centerX - arrowX, kTitleY + kGlyphSize / 2.0f, ArrowDirection::Left, kUiHighlight);
    drawArrow(renderer, centerX + arrowX, kTitleY + kGlyphSize / 2.0f, ArrowDirection::Right, kUiHighlight);

    // The same height for every entry, so the pages look alike.
    constexpr float kEntryHeight = kEntriesHeight / kMaxEntries;
    float y = kEntriesTop;
    for (const HelpEntry& entry : page.entries) {
        if (entry.tile == 0) {
            break;
        }
        drawPicture(renderer, tiles, enemies, anims, entry, kPictureX, y + (kEntryHeight - kTileSize) / 2.0f);
        const std::vector<std::string> lines = wrapText(tr(entry.text), kTextWidth);
        float lineY = y + (kEntryHeight - (static_cast<float>(lines.size()) * kLineHeight + kGlyphSize)) / 2.0f;
        drawText(renderer, kTextX, lineY, tr(entry.name), kUiHighlight);
        for (const std::string& line : lines) {
            lineY += kLineHeight;
            drawText(renderer, kTextX, lineY, line.c_str(), kUiText);
        }
        y += kEntryHeight;
    }

    drawText(renderer, centerX, kFooterY, tr(Str::HelpFooter), kUiDim, 1, Align::Center);
}
