/*
 * editor.cpp - The level editor: a screen of the game to build, try out and save levels.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "editor.h"

#include <cstdio>
#include <iterator>
#include "layout.h"
#include "leveledit.h"
#include "levellist.h"
#include "palette.h"
#include "replay.h"
#include "text.h"
#include "tileanim.h"

namespace {
    struct PaletteTile {
        char c;  // as in the level file
        Str name;
    };
    constexpr PaletteTile kPalette[] = {
        {' ', Str::TileEmpty},      {'.', Str::TileDirt},        {'#', Str::TileBedrock},
        {'=', Str::TileBrickWall},  {'%', Str::TileCrumbleWall}, {'?', Str::TileGhostWall},
        {'$', Str::TilePrismWall},  {':', Str::TileQuicksand},   {'O', Str::TileLoadedSand},
        {'~', Str::TileLava},       {'m', Str::TileMoss},        {';', Str::TileDrippingMoss},
        {',', Str::TileDrop},       {'o', Str::TileBoulder},     {'*', Str::TileEmerald},
        {'d', Str::TileDiamond},    {'n', Str::TileNut},         {'@', Str::TileBomb},
        {'!', Str::TileDynamite},   {'r', Str::TileKeyRed},      {'y', Str::TileKeyYellow},
        {'g', Str::TileKeyGreen},   {'b', Str::TileKeyBlue},     {'R', Str::TileDoorRed},
        {'Y', Str::TileDoorYellow}, {'G', Str::TileDoorGreen},   {'B', Str::TileDoorBlue},
        {'T', Str::TileTermite},    {'F', Str::TileFlutter},     {'L', Str::TileGlimmerbug},
        {'N', Str::TileNibbler},    {'i', Str::TileLantern},     {'u', Str::TileStarOpal},
        {'h', Str::TileHardNut},    {'D', Str::TileDwarf},       {'C', Str::TileChest},
        {'K', Str::TileDwarfKing},
        {'X', Str::TileExit},       {'1', Str::TileStart1},      {'2', Str::TileStart2},
    };
    constexpr int kNumTiles = static_cast<int>(std::size(kPalette));
    constexpr int kMenuChoice = kNumTiles;  // the strip's last item
    constexpr int kFirstTile = 0;           // a new level is full of dirt, so start by clearing some

    // What can go into a Nibbler's surprise, in the order the action goes through it.
    constexpr char kSurpriseTiles[] = " *duonh@!.rygbTFLNi";

    enum MenuItem {
        kMenuResume,
        kMenuPlayOne,
        kMenuPlayTwo,
        kMenuSave,
        kMenuProperties,
        kMenuFill,
        kMenuUndo,
        kMenuDelete,
        kMenuLeave,
        kNumMenuItems
    };
    enum AskSaveItem { kAskSave, kAskDontSave, kAskKeepBuilding, kNumAskSaveItems };
    // The settings for filling the cave: the tiles' amounts are in the order of FillTiles.
    enum FillItem {
        kFillNow,
        kFillStyle,
        kFillWhere,
        kFillFirstTiles,
        kFillBack = kFillFirstTiles + kNumFillTiles,
        kNumFillItems
    };
    enum YesNoItem { kAskNo, kAskYes, kNumYesNoItems };

    // The screen: the strip of tiles, the view of the cave, the status line.
    constexpr int kViewTop = kTileSize;
    constexpr int kViewWidth = kLogicalWidth;
    constexpr int kViewHeight = kLogicalHeight - 2 * kTileSize;
    constexpr float kStatusTop = kViewTop + kViewHeight;
    constexpr float kStatusTextY = kStatusTop + (kTileSize - kGlyphSize) / 2.0f;
    constexpr int kChoiceWidth = 29;  // of a tile in the strip, leaving room for its Menu
    constexpr int kChoiceLeft = 4;
    constexpr Color kSandTint = {255, 226, 140};  // over quicksand, to tell it from dirt
    constexpr float kChoiceSize = 28;
    constexpr float kMargin = 12;

    // The boxes for menus and texts.
    constexpr float kBoxHeadingY = 90;
    constexpr float kBoxTop = 150;
    constexpr int kBoxLines = 12;
    constexpr int kSettingsLines = 11;  // with a line under them for the limits
    constexpr float kSettingsWidth = 960;
    constexpr float kBoxPadding = 56 * kUiScale;
    constexpr float kLinesWidth = 960;
    constexpr float kLinesHeight = 36;

    constexpr Uint64 kMoveDelayMs = 220;
    constexpr Uint64 kMoveIntervalMs = 45;
    constexpr Uint64 kHoldMs = 450;  // how long the action is held for the strip
    constexpr Uint64 kStatusMs = 2000;
    constexpr Uint64 kFilledStatusMs = 5000;  // there's more to read
    constexpr Uint64 kStepRunMs = 200;  // steps closer together than this are one run
    constexpr int kViewMargin = 2;      // cells kept in view around the cursor
    constexpr size_t kMaxUndo = 100;
    constexpr int kHintLabelLength = 28;

    bool isContinuation(char c) {
        return (static_cast<unsigned char>(c) & 0xc0) == 0x80;
    }

    int textLength(const std::string& text) {
        int length = 0;
        for (const char c : text) {
            length += !isContinuation(c);
        }
        return length;
    }

    // At most maxLength characters of a UTF-8 text.
    std::string cutText(const std::string& text, int maxLength) {
        size_t end = 0;
        int length = 0;
        while (end < text.size()) {
            if (!isContinuation(text[end]) && ++length > maxLength) {
                break;
            }
            end++;
        }
        return text.substr(0, end);
    }

    std::string trimmed(const std::string& text) {
        const size_t first = text.find_first_not_of(' ');
        return first == std::string::npos ? std::string() : text.substr(first, text.find_last_not_of(' ') - first + 1);
    }

    std::string withNumbers(Str format, int a, int b = 0) {
        char text[160];
        snprintf(text, sizeof(text), tr(format), a, b);
        return text;
    }

    // The start of the file name of a new level in the folder, one number after the
    // highest there is, so they're listed in the order they were made: "00-11-" in a
    // pack like 00-first-steps, else "011-". Deleted ones count too.
    std::string nextFilePrefix(const std::string& folder, int& number) {
        const std::string name = folder.substr(folder.find_last_of("/\\") + 1);
        const bool numbered = name.size() > 2 && SDL_isdigit(name[0]) && SDL_isdigit(name[1]) && name[2] == '-';
        const std::string pack = numbered ? name.substr(0, 3) : "";

        int highest = 0;
        int count = 0;
        char** names = SDL_GlobDirectory(folder.c_str(), (pack + "*").c_str(), 0, &count);
        for (int i = 0; names && i < count; i++) {
            highest = SDL_max(highest, SDL_atoi(names[i] + pack.size()));
        }
        SDL_free(names);
        number = highest + 1;
        char text[16];
        snprintf(text, sizeof(text), numbered ? "%02d-" : "%03d-", number);
        return pack + text;
    }

    bool saveFile(const std::string& path, const std::string& text) {
        // Through a temporary file, so a full disk can't cost the last saved version.
        const std::string temporary = path + ".tmp";
        if (!SDL_SaveFile(temporary.c_str(), text.data(), text.size()) ||
            !SDL_RenamePath(temporary.c_str(), path.c_str())) {
            SDL_Log("Cannot save '%s': %s", path.c_str(), SDL_GetError());
            return false;
        }
        return true;
    }

    // "Tiefe Höhle!" -> "tiefe-hoehle", for the file name.
    std::string slug(std::string name) {
        constexpr const char* kUmlauts[][2] = {{"ä", "ae"}, {"ö", "oe"}, {"ü", "ue"}, {"Ä", "ae"},
                                               {"Ö", "oe"}, {"Ü", "ue"}, {"ß", "ss"}};
        for (const auto& [umlaut, letters] : kUmlauts) {
            for (size_t at = name.find(umlaut); at != std::string::npos; at = name.find(umlaut)) {
                name.replace(at, 2, letters);
            }
        }
        std::string result;
        for (const char c : name) {
            if (static_cast<unsigned char>(c) < 0x80 && SDL_isalnum(c)) {
                result += static_cast<char>(SDL_tolower(c));
            } else if (!result.empty() && result.back() != '-') {
                result += '-';
            }
        }
        while (!result.empty() && result.back() == '-') {
            result.pop_back();
        }
        return result.empty() ? "level" : result;
    }

    void blendRect(SDL_Renderer* renderer, const SDL_FRect& rect, Color color, Uint8 alpha) {
        SDL_BlendMode blend = SDL_BLENDMODE_NONE;
        SDL_GetRenderDrawBlendMode(renderer, &blend);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, alpha);
        SDL_RenderFillRect(renderer, &rect);
        SDL_SetRenderDrawBlendMode(renderer, blend);
    }

    // A frame around the rectangle, in color with a dark line on either side.
    void drawFrame(SDL_Renderer* renderer, SDL_FRect rect, Color color) {
        for (int i = 0; i < 5; i++) {
            const bool dark = i == 0 || i == 4;
            const Color line = dark ? kUiShadow : color;
            setDrawColor(renderer, line);
            SDL_RenderRect(renderer, &rect);
            rect = {rect.x + 1, rect.y + 1, rect.w - 2, rect.h - 2};
        }
    }

    // A tile by its map character, telling apart what the game shows alike: ghost walls
    // show, moss that only drips has a drop on it, quicksand is paler than dirt, and a
    // boulder hidden in it shows.
    void drawTile(SDL_Renderer* renderer, const Tileset& tileset, char c, float x, float y) {
        if (c == '1' || c == '2') {
            tileset.draw(renderer, Sprite::Empty, x, y);
            tileset.draw(renderer, c == '1' ? Sprite::Franka : Sprite::Tilda, x, y);
            return;
        }
        Cell cell;
        cellFromChar(c, cell);
        const bool onCave = isObject(cell.type) || isEnemy(cell.type) || cell.type == TileType::Door ||
                            cell.type == TileType::Lift || cell.type == TileType::GhostWall;
        if (onCave) {
            tileset.draw(renderer, Sprite::Empty, x, y);
        }
        if (cell.type == TileType::GhostWall) {
            tileset.draw(renderer, Sprite::GhostWall, x, y, 0.0, 0.7f);
        } else {
            tileset.draw(renderer, spriteForCell(cell, false), x, y);
        }
        if (cell.type == TileType::Glowmoss && cell.variant == kDrippingMoss) {
            tileset.draw(renderer, Sprite::Drop, x, y);
        }
        if (cell.type == TileType::Quicksand) {
            blendRect(renderer, {x, y, kTileSize, kTileSize}, kSandTint, 90);
            if (cell.variant == kLoadedSand) {
                tileset.draw(renderer, Sprite::Boulder, x, y, 0.0, 0.7f);
            }
        }
    }

    // The same, scaled to size.
    void drawTileScaled(SDL_Renderer* renderer, const Tileset& tileset, char c, float x, float y, float size) {
        const float scale = size / kTileSize;
        SDL_SetRenderScale(renderer, scale, scale);
        tileset.setSmooth(true);
        drawTile(renderer, tileset, c, x / scale, y / scale);
        tileset.setSmooth(false);
        SDL_SetRenderScale(renderer, 1.0f, 1.0f);
    }
}

// ---------------------------------------------------------------------------
// Opening, saving, modes
// ---------------------------------------------------------------------------

void Editor::init(const Video* video, const Sounds* sounds) {
    m_video = video;
    m_sounds = sounds;
}

void Editor::create(const std::string& folder) {
    int number = 0;
    nextFilePrefix(folder, number);
    m_level = newLevel();
    m_level.name = withNumbers(Str::NewLevelFormat, number);
    m_folder = folder;
    m_path.clear();
    m_fileText.clear();
    start();
}

bool Editor::open(const std::string& path, std::string& message) {
    Level level;
    LevelError error;
    size_t size = 0;
    char* data = static_cast<char*>(SDL_LoadFile(path.c_str(), &size));
    if (!data) {
        message = SDL_GetError();
        return false;
    }
    const std::string text(data, size);
    SDL_free(data);
    if (!parseLevel(text, level, error)) {
        message = error.message;
        return false;
    }
    if (level.width < kMinLevelWidth || level.width > kMaxLevelWidth || level.height < kMinLevelHeight ||
        level.height > kMaxLevelHeight) {
        message = validateLevel(level)[0].message;
        return false;
    }
    repairLevel(level);
    m_level = level;
    m_path = path;
    m_fileText = text;
    start();
    return true;
}

void Editor::start() {
    m_dirty = false;
    m_quitting = false;
    m_run.clear();
    m_solutionBroken = false;
    m_chestMissing = false;
    m_beforeFill = m_filled = {};
    m_request = Request::None;
    m_undo.clear();
    m_redo.clear();
    m_drag = Drag::None;
    m_painting = false;
    m_tile = kFirstTile;
    m_statusUntil = 0;
    m_x = m_level.starts[0].x;
    m_y = m_level.starts[0].y;
    m_viewX = m_x * kTileSize - kViewWidth / 2;
    m_viewY = m_y * kTileSize - kViewHeight / 2;
    clampView();
    setMode(Mode::Map);
}

void Editor::resume() {
    m_drag = Drag::None;
    if (m_run.empty()) {
        setMode(Mode::Map);
    } else {
        setMode(Mode::AskSolution);
        m_menu.open(kNumYesNoItems, kAskYes);
    }
}

void Editor::offerSolution(std::vector<PlayerInput> run) {
    m_run.clear();
    if (!m_path.empty() && !solutionWorks(false)) {
        m_run = std::move(run);
    }
}

bool Editor::solutionWorks(bool ifMissing) const {
    const std::string path = m_path.empty() ? "" : solutionPathFor(m_path);
    if (path.empty() || !SDL_GetPathInfo(path.c_str(), nullptr)) {
        return ifMissing;
    }
    std::vector<PlayerInput> ticks;
    std::string error;
    World world;
    return loadSolutionFile(path.c_str(), ticks, error) && runSolution(m_level, ticks, world) == LevelResult::Complete;
}

// Every change of mode goes through here, so nothing half done is left behind.
void Editor::setMode(Mode mode) {
    endDrag();
    if (m_painting) {
        endStroke();
        m_painting = false;
    }
    if (m_mode == Mode::Text && mode != Mode::Text) {
        SDL_StopTextInput(m_video->window());
    }
    m_mode = mode;
    m_ignoreAction = true;
    m_clicked = false;
    m_rightClicked = false;
    m_wheel = 0;
}

void Editor::openMenu(int cursor) {
    setMode(Mode::Menu);
    m_menu.open(kNumMenuItems, cursor);
    m_menu.setEnabled(kMenuUndo, !m_undo.empty());
}

void Editor::openProperties() {
    m_before = m_level;
    m_propertiesChanged = false;
    setMode(Mode::Properties);
    m_menu.open(kNumProperties, kPropName);
    for (int i = 0; i < kNumProperties; i++) {
        m_menu.setAdjustable(i, isNumber(i) || i == kPropMossGrow || i == kPropMossHarden ||
                                     i == kPropTermites || i == kPropDwarfs);
    }
}

void Editor::openFill() {
    setMode(Mode::Fill);
    m_menu.open(kNumFillItems, kFillNow);
    for (int i = kFillStyle; i < kFillBack; i++) {
        m_menu.setAdjustable(i, true);
    }
}

void Editor::openAskSave(bool quitting) {
    m_quitting = quitting;
    setMode(Mode::AskSave);
    m_menu.open(kNumAskSaveItems, kAskSave);
}

void Editor::showNotice(Str heading, std::vector<std::string> lines, Mode after) {
    m_noticeHeading = heading;
    m_notice = std::move(lines);
    m_afterNotice = after;
    setMode(Mode::Notice);
}

bool Editor::askToQuit() {
    if (!m_dirty || (m_mode == Mode::AskSave && m_quitting)) {
        return false;
    }
    openAskSave(true);
    return true;
}

bool Editor::save() {
    std::string path = m_path;
    if (path.empty()) {
        int number = 0;
        path = m_folder + "/" + nextFilePrefix(m_folder, number) + slug(m_level.name) + ".txt";
        SDL_CreateDirectory(m_folder.c_str());
    }
    const std::string text = formatLevel(m_level, m_fileText);
    if (!saveFile(path, text)) {
        return false;
    }
    m_path = path;
    m_fileText = text;
    m_dirty = false;
    return true;
}

void Editor::saveAndTell() {
    if (!save()) {
        showNotice(Str::EditorSave, {tr(Str::SaveFailed)}, Mode::Map);
        return;
    }
    std::vector<std::string> lines;
    for (const LevelProblem& problem : validateLevel(m_level)) {
        switch (problem.kind) {
            case LevelProblem::Kind::NoExit:
                lines.push_back(tr(Str::ProblemNoExit));
                break;
            case LevelProblem::Kind::QuotaTooHigh:
                lines.push_back(withNumbers(Str::ProblemQuotaFormat, m_level.quota, possibleGems(m_level)));
                break;
            case LevelProblem::Kind::NoChest:
            case LevelProblem::Kind::Other:
                lines.push_back(problem.message);
                break;
        }
    }
    // Said once, when it stops working, not on every save from then on.
    const bool brokenBefore = m_solutionBroken;
    m_solutionBroken = !solutionWorks(true);
    const bool missingBefore = m_chestMissing;
    m_chestMissing = false;
    for (const LevelProblem& warning : levelWarnings(m_level)) {
        m_chestMissing = m_chestMissing || warning.kind == LevelProblem::Kind::NoChest;
    }
    std::vector<std::string> news;
    if (m_solutionBroken && !brokenBefore) {
        news.push_back(tr(Str::SolutionBroken));
    }
    if (m_chestMissing && !missingBefore) {
        news.push_back(tr(Str::ProblemNoChest));
    }
    if (lines.empty() && !news.empty()) {
        showNotice(Str::Saved, std::move(news), Mode::Map);
    } else if (lines.empty()) {
        setMode(Mode::Map);
        say(Str::Saved);
    } else {
        lines.insert(lines.end(), news.begin(), news.end());
        showNotice(Str::NotPlayableYet, std::move(lines), Mode::Map);
    }
}

void Editor::say(Str text) {
    m_status = text;
    m_statusUntil = SDL_GetTicks() + kStatusMs;
}

// ---------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------

void Editor::beginStroke() {
    m_stroke = m_level;
    m_strokeChanged = false;
}

void Editor::paint(int x, int y, char tile) {
    if (tile == '1' || tile == '2') {
        // Dragging a start along must not leave a trail of cleared cells.
        const Level now = m_level;
        m_level = m_stroke;
        if (!paintCell(m_level, x, y, tile)) {
            m_level = now;
            return;
        }
    } else if (!paintCell(m_level, x, y, tile)) {
        return;
    }
    m_strokeChanged = true;
    m_paintSound = true;
}

// Every cell from one to another, so a quick mouse leaves no gaps.
void Editor::paintLine(int fromX, int fromY, int toX, int toY, char tile) {
    if (tile == '1' || tile == '2') {
        paint(toX, toY, tile);
        return;
    }
    const int steps = SDL_max(SDL_abs(toX - fromX), SDL_abs(toY - fromY));
    for (int i = 0; i <= steps; i++) {
        const float t = steps > 0 ? static_cast<float>(i) / static_cast<float>(steps) : 0.0f;
        paint(fromX + static_cast<int>(SDL_lroundf(static_cast<float>(toX - fromX) * t)),
              fromY + static_cast<int>(SDL_lroundf(static_cast<float>(toY - fromY) * t)), tile);
    }
}

void Editor::endStroke() {
    if (m_strokeChanged) {
        pushUndo(m_stroke);
        m_strokeChanged = false;
    }
}

void Editor::endDrag() {
    if (m_drag == Drag::Rect) {
        beginStroke();
        const bool start = m_dragTile == '1' || m_dragTile == '2';
        for (int y = SDL_min(m_dragY, m_y); y <= SDL_max(m_dragY, m_y) && !start; y++) {
            for (int x = SDL_min(m_dragX, m_x); x <= SDL_max(m_dragX, m_x); x++) {
                paint(x, y, m_dragTile);
            }
        }
        if (start) {
            paint(m_x, m_y, m_dragTile);
        }
    }
    if (m_drag == Drag::Rect || m_drag == Drag::Paint) {
        endStroke();
    }
    m_drag = Drag::None;
}

void Editor::clearCell() {
    beginStroke();
    paint(m_x, m_y, ' ');
    endStroke();
}

void Editor::pickTile() {
    const char c = charAt(m_level, m_x, m_y);
    for (int i = 0; i < kNumTiles; i++) {
        if (kPalette[i].c == c) {
            m_tile = i;
        }
    }
    m_sounds->play(Sound::MenuSelect);
}

void Editor::pushUndo(const Level& before) {
    if (m_undo.size() >= kMaxUndo) {
        m_undo.erase(m_undo.begin());
    }
    m_undo.push_back(before);
    m_redo.clear();
    m_dirty = true;
}

void Editor::undo() {
    if (m_undo.empty()) {
        return;
    }
    m_redo.push_back(m_level);
    m_level = m_undo.back();
    m_undo.pop_back();
    levelReplaced();
}

void Editor::redo() {
    if (m_redo.empty()) {
        return;
    }
    m_undo.push_back(m_level);
    m_level = m_redo.back();
    m_redo.pop_back();
    levelReplaced();
}

void Editor::levelReplaced() {
    m_dirty = true;
    m_x = SDL_clamp(m_x, 1, m_level.width - 2);
    m_y = SDL_clamp(m_y, 1, m_level.height - 2);
    clampView();
}

// ---------------------------------------------------------------------------
// The view
// ---------------------------------------------------------------------------

void Editor::clampView() {
    const int width = m_level.width * kTileSize;
    const int height = m_level.height * kTileSize;
    m_viewX = width < kViewWidth ? (width - kViewWidth) / 2 : SDL_clamp(m_viewX, 0, width - kViewWidth);
    m_viewY = height < kViewHeight ? (height - kViewHeight) / 2 : SDL_clamp(m_viewY, 0, height - kViewHeight);
}

void Editor::followCursor() {
    constexpr int margin = kViewMargin * kTileSize;
    const int left = m_x * kTileSize;
    const int top = m_y * kTileSize;
    m_viewX = SDL_clamp(m_viewX, left + kTileSize + margin - kViewWidth, left - margin);
    m_viewY = SDL_clamp(m_viewY, top + kTileSize + margin - kViewHeight, top - margin);
    clampView();
}

bool Editor::cellAtMouse(int& x, int& y) const {
    const float levelX = m_mouseX + static_cast<float>(m_viewX);
    const float levelY = m_mouseY - kViewTop + static_cast<float>(m_viewY);
    x = SDL_clamp(static_cast<int>(SDL_floorf(levelX / kTileSize)), 1, m_level.width - 2);
    y = SDL_clamp(static_cast<int>(SDL_floorf(levelY / kTileSize)), 1, m_level.height - 2);
    return m_mouseX >= 0 && m_mouseX < kViewWidth && m_mouseY >= kViewTop && m_mouseY < kStatusTop;
}

int Editor::paletteIndexAt(float x) {
    return SDL_clamp(static_cast<int>((x - kChoiceLeft) / kChoiceWidth), 0, kMenuChoice);
}

Color Editor::cursorColor() const {
    return flashColor(SDL_GetTicks() - m_flashStart);
}

// ---------------------------------------------------------------------------
// Events
// ---------------------------------------------------------------------------

void Editor::handleEvent(const SDL_Event& event) {
    switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
            handleKey(event.key);
            break;

        case SDL_EVENT_TEXT_INPUT:
            if (m_mode == Mode::Text) {
                for (const char* c = event.text.text; *c; c++) {
                    // '#' would start a comment in the level file.
                    const bool allowed = isNumber(m_textProperty) ? SDL_isdigit(static_cast<unsigned char>(*c)) != 0
                                                                  : static_cast<unsigned char>(*c) >= 32 && *c != '#';
                    if (allowed) {
                        m_text += *c;
                    }
                }
                const int most = isNumber(m_textProperty)      ? 5
                                 : m_textProperty == kPropName ? kMaxLevelNameLength
                                                               : kMaxLevelHintLength;
                m_text = cutText(m_text, most);
            }
            break;

        case SDL_EVENT_MOUSE_MOTION:
            handleMotion(event.motion.x, event.motion.y);
            break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            handleMotion(event.button.x, event.button.y);
            handleButton(event.button);
            break;

        case SDL_EVENT_MOUSE_BUTTON_UP:
            handleMotion(event.button.x, event.button.y);
            if (m_drag == Drag::Pan && !m_panMoved) {
                pickTile();
            }
            endDrag();
            break;

        case SDL_EVENT_MOUSE_WHEEL: {
            const int notches = static_cast<int>(event.wheel.y);
            if (m_mode != Mode::Map) {
                m_wheel += notches;
                break;
            }
            if (SDL_GetModState() & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL)) {
                m_viewX -= notches * 2 * kTileSize;
            } else {
                m_viewY -= notches * 2 * kTileSize;
                m_viewX += static_cast<int>(event.wheel.x) * 2 * kTileSize;
            }
            clampView();
            break;
        }

        default:
            break;
    }
}

void Editor::handleKey(const SDL_KeyboardEvent& key) {
    if (m_mode == Mode::Text) {
        if (key.key == SDLK_BACKSPACE) {
            while (!m_text.empty() && isContinuation(m_text.back())) {
                m_text.pop_back();
            }
            if (!m_text.empty()) {
                m_text.pop_back();
            }
        } else if ((key.key == SDLK_RETURN || key.key == SDLK_KP_ENTER) && !key.repeat && !(key.mod & SDL_KMOD_ALT)) {
            m_textDone = true;
        } else if (key.key == SDLK_ESCAPE && !key.repeat) {
            m_textCancelled = true;
        }
        return;
    }
    if (m_mode == Mode::Palette && key.key == SDLK_TAB && !key.repeat) {
        setMode(Mode::Map);
        return;
    }
    // While something is being painted, the level is the stroke's.
    if (m_mode != Mode::Map || m_drag != Drag::None || m_painting) {
        return;
    }

    if (key.mod & SDL_KMOD_CTRL) {
        // By letter, not by place: Y and Z are swapped on German keyboards.
        if (key.key == SDLK_Z) {
            undo();
        } else if (key.key == SDLK_Y) {
            redo();
        } else if (key.key == SDLK_S && !key.repeat) {
            saveAndTell();
        }
        return;
    }
    if (key.key == SDLK_DELETE) {
        clearCell();
    } else if (key.repeat) {
        return;
    } else if (key.key == SDLK_TAB) {
        m_choice = m_tile;
        setMode(Mode::Palette);
    } else if (key.key == SDLK_E) {
        pickTile();
    } else if (key.key == SDLK_F5) {
        m_request = Request::PlayOne;
    } else if (key.key == SDLK_F6) {
        m_request = Request::PlayTwo;
    } else if (key.key == SDLK_F7) {
        // Only straight away when it replaces the last random cave: never what somebody has built.
        m_sounds->play(Sound::MenuSelect);
        if (justFilled()) {
            fill();
        } else {
            openFill();
        }
    }
}

void Editor::handleButton(const SDL_MouseButtonEvent& button) {
    m_clicked = m_clicked || button.button == SDL_BUTTON_LEFT;
    m_rightClicked = m_rightClicked || button.button == SDL_BUTTON_RIGHT;
    if ((m_mode != Mode::Map && m_mode != Mode::Palette) || m_drag != Drag::None || m_painting) {
        return;
    }

    if (button.button == SDL_BUTTON_LEFT && m_mouseY >= 0 && m_mouseY < kViewTop) {
        const int choice = paletteIndexAt(m_mouseX);
        m_sounds->play(Sound::MenuSelect);
        if (choice == kMenuChoice) {
            openMenu(kMenuResume);
        } else {
            m_tile = choice;
            setMode(Mode::Map);
        }
        return;
    }

    int x = 0;
    int y = 0;
    if (!cellAtMouse(x, y)) {
        return;
    }
    if (m_mode == Mode::Palette) {
        setMode(Mode::Map);
    }
    m_x = m_dragX = x;
    m_y = m_dragY = y;
    if (button.button == SDL_BUTTON_LEFT || button.button == SDL_BUTTON_RIGHT) {
        m_dragTile = button.button == SDL_BUTTON_LEFT ? kPalette[m_tile].c : ' ';
        if (SDL_GetModState() & SDL_KMOD_CTRL) {
            m_drag = Drag::Rect;
        } else {
            m_drag = Drag::Paint;
            beginStroke();
            paint(x, y, m_dragTile);
        }
    } else if (button.button == SDL_BUTTON_MIDDLE) {
        m_drag = Drag::Pan;
        m_panX = m_mouseX;
        m_panY = m_mouseY;
        m_panViewX = m_viewX;
        m_panViewY = m_viewY;
        m_panMoved = false;
    }
}

void Editor::handleMotion(float windowX, float windowY) {
    m_video->windowToCanvas(windowX, windowY, m_mouseX, m_mouseY);
    if (m_mode != Mode::Map || m_painting) {
        return;
    }
    if (m_drag == Drag::Pan) {
        const float dx = m_mouseX - m_panX;
        const float dy = m_mouseY - m_panY;
        m_panMoved = m_panMoved || SDL_fabsf(dx) + SDL_fabsf(dy) > 6.0f;
        if (m_panMoved) {
            m_viewX = m_panViewX - static_cast<int>(dx);
            m_viewY = m_panViewY - static_cast<int>(dy);
            clampView();
        }
        return;
    }
    int x = 0;
    int y = 0;
    if (!cellAtMouse(x, y) && m_drag == Drag::None) {
        return;
    }
    m_x = x;
    m_y = y;
    if (m_drag == Drag::Paint && (x != m_dragX || y != m_dragY)) {
        paintLine(m_dragX, m_dragY, x, y, m_dragTile);
        m_dragX = x;
        m_dragY = y;
    }
}

// ---------------------------------------------------------------------------
// Updates
// ---------------------------------------------------------------------------

Editor::Request Editor::update(MenuInput input, PlayerInput held) {
    const Mode before = m_mode;
    const int cursorBefore = m_menu.cursor();

    // The mouse in menus: a click picks the item under it, the wheel moves the cursor,
    // and the right button goes back.
    const bool menuMode = m_mode == Mode::Menu || m_mode == Mode::Properties || m_mode == Mode::Fill ||
                          m_mode == Mode::AskSave ||
                          m_mode == Mode::AskDelete || m_mode == Mode::AskSolution;
    if (menuMode && m_clicked) {
        const bool settings = m_mode == Mode::Properties || m_mode == Mode::Fill;
        const int item = m_menu.itemAt(m_mouseY, kBoxTop, settings ? kSettingsLines : kBoxLines);
        if (item >= 0 && m_menu.isEnabled(item)) {
            m_menu.setCursor(item);
            input.select = true;
        }
    }
    if (m_mode == Mode::Notice && m_clicked) {
        input.select = true;
    }
    if (m_mode != Mode::Map && m_mode != Mode::Text) {
        input.back = input.back || m_rightClicked;
        input.up = input.up || m_wheel > 0;
        input.down = input.down || m_wheel < 0;
    }

    Request request = Request::None;
    switch (m_mode) {
        case Mode::Map:
            request = updateMap(input, held);
            break;
        case Mode::Palette:
            updatePalette(input);
            break;
        case Mode::Menu:
            request = updateMenu(input);
            break;
        case Mode::Properties:
            updateProperties(input);
            break;
        case Mode::Fill:
            updateFill(input);
            break;
        case Mode::Text:
            updateText();
            break;
        case Mode::Surprise:
            updateSurprise(input);
            break;
        case Mode::Notice:
            if (input.select || input.back) {
                setMode(m_afterNotice);
            }
            break;
        case Mode::AskSave:
            request = updateAskSave(input);
            break;
        case Mode::AskDelete:
            request = updateAskDelete(input);
            break;
        case Mode::AskSolution:
            updateAskSolution(input);
            break;
    }
    m_clicked = false;
    m_rightClicked = false;
    m_wheel = 0;

    // A cursor that has moved starts out bright.
    const std::array<int, 5> at = {static_cast<int>(m_mode), m_x, m_y, m_choice, m_surpriseCell};
    if (at != m_flashAt) {
        m_flashAt = at;
        m_flashStart = SDL_GetTicks();
    }

    if (m_paintSound) {
        m_sounds->play(Sound::MenuMove);
        m_paintSound = false;
    } else if (before != Mode::Map && before != Mode::Text) {
        if (input.back) {
            m_sounds->play(Sound::MenuBack);
        } else if (input.select) {
            m_sounds->play(Sound::MenuSelect);
        } else if (m_menu.cursor() != cursorBefore || input.left || input.right) {
            m_sounds->play(Sound::MenuMove);
        }
    }
    return request;
}

Editor::Request Editor::updateMap(const MenuInput& input, const PlayerInput& held) {
    if (m_request != Request::None) {
        const Request request = m_request;
        m_request = Request::None;
        return request;
    }
    if (input.back) {
        m_sounds->play(Sound::MenuSelect);
        openMenu(kMenuResume);
        return Request::None;
    }

    const bool shortcut = (SDL_GetModState() & SDL_KMOD_CTRL) != 0;  // Ctrl+S isn't a step down
    if (m_drag != Drag::None || shortcut) {
        m_ignoreAction = true;  // the mouse is painting
        if (m_painting) {
            endStroke();
            m_painting = false;
        }
        return Request::None;
    }

    const Uint64 now = SDL_GetTicks();
    const bool directions[4] = {held.up, held.right, held.down, held.left};
    constexpr int kDx[4] = {0, 1, 0, -1};
    constexpr int kDy[4] = {-1, 0, 1, 0};
    int dx = 0;
    int dy = 0;
    for (int i = 0; i < 4; i++) {
        if (!directions[i]) {
            m_moveAt[i] = 0;
        } else if (now >= m_moveAt[i]) {
            m_moveAt[i] = now + (m_moveAt[i] == 0 ? kMoveDelayMs : kMoveIntervalMs);
            dx += kDx[i];
            dy += kDy[i];
        }
    }

    m_ignoreAction = m_ignoreAction && held.action;
    const bool action = held.action && !m_ignoreAction;
    const char tile = kPalette[m_tile].c;
    if (action && !m_actionHeld) {
        m_actionSince = now;
    }
    if (!action && m_actionHeld && !m_ignoreAction) {
        if (!m_painting) {  // a tap: just this cell
            beginStroke();
            paint(m_x, m_y, tile);
        }
        endStroke();
        m_painting = false;
    }
    m_actionHeld = action;

    if (dx != 0 || dy != 0) {
        const int x = SDL_clamp(m_x + dx, 1, m_level.width - 2);
        const int y = SDL_clamp(m_y + dy, 1, m_level.height - 2);
        if (action && !m_painting) {
            beginStroke();
            m_painting = true;
            paint(m_x, m_y, tile);
        }
        m_x = x;
        m_y = y;
        if (action) {
            paint(x, y, tile);
        }
        followCursor();
    } else if (action && !m_painting && now - m_actionSince >= kHoldMs) {
        m_sounds->play(Sound::MenuSelect);
        m_choice = m_tile;
        setMode(Mode::Palette);
        m_actionHeld = false;
    }
    return Request::None;
}

void Editor::updatePalette(const MenuInput& input) {
    const int count = kMenuChoice + 1;
    if (input.left || input.up) {
        m_choice = (m_choice + count - 1) % count;
    } else if (input.right || input.down) {
        m_choice = (m_choice + 1) % count;
    }
    if (input.back) {
        setMode(Mode::Map);
    } else if (input.select && m_choice == kMenuChoice) {
        openMenu(kMenuResume);
    } else if (input.select) {
        m_tile = m_choice;
        setMode(Mode::Map);
    }
}

Editor::Request Editor::updateMenu(const MenuInput& input) {
    m_menu.navigate(input);
    if (input.back) {
        setMode(Mode::Map);
        return Request::None;
    }
    if (!input.select) {
        return Request::None;
    }
    switch (m_menu.cursor()) {
        case kMenuResume:
            setMode(Mode::Map);
            break;
        case kMenuPlayOne:
            return Request::PlayOne;
        case kMenuPlayTwo:
            return Request::PlayTwo;
        case kMenuSave:
            saveAndTell();
            break;
        case kMenuProperties:
            openProperties();
            break;
        case kMenuFill:
            openFill();
            break;
        case kMenuUndo:
            undo();
            setMode(Mode::Map);
            break;
        case kMenuDelete:
            setMode(Mode::AskDelete);
            m_menu.open(kNumYesNoItems, kAskNo);
            break;
        case kMenuLeave:
            if (!m_dirty) {
                return Request::Leave;
            }
            openAskSave(false);
            break;
        default:
            break;
    }
    return Request::None;
}

Editor::Request Editor::updateAskSave(const MenuInput& input) {
    m_menu.navigate(input);
    const Request leave = m_quitting ? Request::Quit : Request::Leave;
    if (input.back || (input.select && m_menu.cursor() == kAskKeepBuilding)) {
        m_quitting = false;
        setMode(Mode::Map);
    } else if (input.select && m_menu.cursor() == kAskDontSave) {
        return leave;
    } else if (input.select) {
        if (save()) {
            return leave;
        }
        m_quitting = false;
        showNotice(Str::EditorSave, {tr(Str::SaveFailed)}, Mode::Map);
    }
    return Request::None;
}

Editor::Request Editor::updateAskDelete(const MenuInput& input) {
    m_menu.navigate(input);
    if (input.back || (input.select && m_menu.cursor() == kAskNo)) {
        openMenu(kMenuDelete);
    } else if (input.select) {
        // Only out of sight, so a level deleted by mistake can still be rescued.
        if (!m_path.empty() && !SDL_RenamePath(m_path.c_str(), (m_path + ".deleted").c_str())) {
            SDL_Log("Cannot delete '%s': %s", m_path.c_str(), SDL_GetError());
        }
        const std::string solution = m_path.empty() ? "" : solutionPathFor(m_path);
        if (!solution.empty() && SDL_GetPathInfo(solution.c_str(), nullptr)) {
            SDL_RenamePath(solution.c_str(), (solution + ".deleted").c_str());
        }
        m_dirty = false;
        return Request::Leave;
    }
    return Request::None;
}

void Editor::updateAskSolution(const MenuInput& input) {
    m_menu.navigate(input);
    if (!input.back && !input.select) {
        return;
    }
    const std::vector<PlayerInput> run = std::move(m_run);
    m_run.clear();
    if (input.back || m_menu.cursor() == kAskNo) {
        setMode(Mode::Map);
        return;
    }
    // The level too: the run is for the level as it was played.
    if (!saveFile(solutionPathFor(m_path), formatSolution(run))) {
        showNotice(Str::EditorSave, {tr(Str::SaveFailed)}, Mode::Map);
        return;
    }
    saveAndTell();
}

// ---------------------------------------------------------------------------
// The level's settings
// ---------------------------------------------------------------------------

bool Editor::isNumber(int property) {
    switch (property) {
        case kPropWidth:
        case kPropHeight:
        case kPropQuota:
        case kPropTime:
        case kPropMossMax:
        case kPropMossTime:
        case kPropFloodTicks:
        case kPropDripTime:
        case kPropCrumbleTime:
        case kPropPrismTime:
        case kPropLanternTime:
        case kPropLanternRange:
        case kPropDwarfAnger:
        case kPropChestGems:
        case kPropSeed:
            return true;
        default:
            return false;
    }
}

int Editor::number(int property, const Level& level) {
    switch (property) {
        case kPropWidth:
            return level.width;
        case kPropHeight:
            return level.height;
        case kPropQuota:
            return level.quota;
        case kPropTime:
            return level.timeLimit;
        case kPropMossMax:
            return level.mossMax;
        case kPropMossTime:
            return level.mossGrowSeconds;
        case kPropFloodTicks:
            return level.floodTicks;
        case kPropDripTime:
            return level.dripSeconds;
        case kPropCrumbleTime:
            return level.crumbleSeconds;
        case kPropPrismTime:
            return level.prismSeconds;
        case kPropLanternTime:
            return level.lanternSeconds;
        case kPropLanternRange:
            return level.lanternRange;
        case kPropDwarfAnger:
            return level.dwarfAngerSeconds;
        case kPropChestGems:
            return level.chestGems;
        case kPropSeed:
            return static_cast<int>(level.seed);
        default:
            return 0;
    }
}

Editor::Range Editor::range(int property) const {
    Range range;
    switch (property) {
        case kPropWidth:
            range = {kMinLevelWidth, 160};
            break;
        case kPropHeight:
            range = {kMinLevelHeight, 160};
            break;
        case kPropQuota:
            range = {0, 500};
            break;
        case kPropTime:
            range = {10, 900, 10, true};
            break;
        case kPropMossMax:
            range = {5, 200, 1, true};
            break;
        case kPropMossTime:
            range = {1, 120, 1, true};
            break;
        case kPropFloodTicks:
            range = {1, 60};
            break;
        case kPropDripTime:
            range = {1, 60, 1, true};
            break;
        case kPropCrumbleTime:
            range = {1, 60};
            break;
        case kPropPrismTime:
            range = {1, 120};
            break;
        case kPropChestGems:
            range = {0, 500, 5};
            break;
        case kPropLanternTime:
            range = {1, 120};
            break;
        case kPropLanternRange:
            range = {1, 40};
            break;
        case kPropDwarfAnger:
            range = {0, 999};
            break;
        case kPropSeed:
            range = {1, 99};
            break;
        default:
            break;
    }
    const int before = number(property, m_before);
    if (!range.orZero || before != 0) {
        range.min = SDL_min(range.min, before);
        range.max = SDL_max(range.max, before);
    }
    return range;
}

std::string Editor::limitsText(int property) const {
    if (isNumber(property)) {
        const Range limits = range(property);
        return withNumbers(limits.orZero ? Str::RangeOrNoneFormat : Str::RangeFormat, limits.min, limits.max);
    }
    if (property == kPropName || property == kPropHint) {
        return withNumbers(Str::MaxLengthFormat, property == kPropName ? kMaxLevelNameLength : kMaxLevelHintLength);
    }
    return "";
}

// Values out of range become the nearest one in it.
void Editor::setNumber(int property, int value) {
    const Range limits = range(property);
    value = limits.orZero && value <= 0 ? 0 : SDL_clamp(value, limits.min, limits.max);
    if (value == number(property)) {
        return;
    }
    changingProperties();
    switch (property) {
        case kPropWidth:
        case kPropHeight: {
            // From the level as it was when the settings were opened, so what a smaller
            // size cuts off comes back when it's made larger again.
            const Level resized = resizedLevel(m_before, property == kPropWidth ? value : m_level.width,
                                               property == kPropHeight ? value : m_level.height);
            m_level.width = resized.width;
            m_level.height = resized.height;
            m_level.cells = resized.cells;
            for (int player = 0; player < kMaxPlayers; player++) {
                m_level.starts[player] = resized.starts[player];
            }
            levelReplaced();
            break;
        }
        case kPropQuota:
            m_level.quota = value;
            break;
        case kPropTime:
            m_level.timeLimit = value;
            break;
        case kPropMossMax:
            m_level.mossMax = value;
            break;
        case kPropMossTime:
            m_level.mossGrowSeconds = value;
            break;
        case kPropFloodTicks:
            m_level.floodTicks = value;
            break;
        case kPropDripTime:
            m_level.dripSeconds = value;
            break;
        case kPropCrumbleTime:
            m_level.crumbleSeconds = value;
            break;
        case kPropPrismTime:
            m_level.prismSeconds = value;
            break;
        case kPropLanternTime:
            m_level.lanternSeconds = value;
            break;
        case kPropLanternRange:
            m_level.lanternRange = value;
            break;
        case kPropDwarfAnger:
            m_level.dwarfAngerSeconds = value;
            break;
        case kPropChestGems:
            m_level.chestGems = value;
            break;
        case kPropSeed:
            m_level.seed = static_cast<uint32_t>(value);
            break;
        default:
            break;
    }
}

void Editor::changingProperties() {
    if (!m_propertiesChanged) {
        pushUndo(m_before);
        m_propertiesChanged = true;
    }
    m_dirty = true;
}

// The text that shows in the current language: the German one if there is one.
const std::string& Editor::textField(int property) const {
    return property == kPropName ? levelName(m_level) : levelHint(m_level);
}

std::string& Editor::textField(int property) {
    return const_cast<std::string&>(static_cast<const Editor*>(this)->textField(property));
}

std::string Editor::propertyLabel(int property) const {
    const auto with = [](Str name, const std::string& value) { return std::string(tr(name)) + ": " + value; };
    const auto limit = [this](int p) {
        return number(p) == 0 ? std::string(tr(Str::NoLimit)) : std::to_string(number(p));
    };
    const std::string value = std::to_string(number(property));
    switch (property) {
        case kPropName:
            return with(Str::PropName, textField(kPropName));
        case kPropHint: {
            const std::string& hint = textField(kPropHint);
            const bool cut = textLength(hint) > kHintLabelLength;
            return with(Str::PropHint, hint.empty() ? "-" : cutText(hint, kHintLabelLength) + (cut ? "..." : ""));
        }
        case kPropWidth:
            return with(Str::PropWidth, value);
        case kPropHeight:
            return with(Str::PropHeight, value);
        case kPropQuota: {
            const int gems = possibleGems(m_level);
            if (gems < 0) {
                return with(Str::PropQuota, value);
            }
            char text[128];
            snprintf(text, sizeof(text), tr(Str::PropOfFormat), tr(Str::PropQuota), m_level.quota, gems);
            return text;
        }
        case kPropTime:
            return with(Str::PropTime, limit(kPropTime));
        case kPropSurprise:
            return tr(Str::PropSurprise);
        case kPropMossGrow:
            return with(Str::PropMossGrow, tr(m_level.mossDripsOnly  ? Str::PropMossGrowDrip
                                              : m_level.mossDirtOnly ? Str::PropMossGrowDirt
                                                                     : Str::PropMossGrowSpread));
        case kPropMossHarden:
            return with(Str::PropMossHarden,
                        tr(m_level.mossEachPatch ? Str::PropMossHardenEach : Str::PropMossHardenAll));
        case kPropMossMax:
            return with(Str::PropMossMax, limit(kPropMossMax));
        case kPropMossTime:
            return with(Str::PropMossTime, m_level.mossGrowSeconds == 0 ? tr(Str::Flood) : value);
        case kPropFloodTicks:
            return with(Str::PropFloodTicks, value);
        case kPropDripTime:
            return with(Str::PropDripTime, m_level.dripSeconds == 0 ? tr(Str::Never) : value);
        case kPropCrumbleTime:
            return with(Str::PropCrumbleTime, value);
        case kPropPrismTime:
            return with(Str::PropPrismTime, value);
        case kPropLanternTime:
            return with(Str::PropLanternTime, value);
        case kPropLanternRange:
            return with(Str::PropLanternRange, value);
        case kPropDwarfAnger:
            return with(Str::PropDwarfAnger, value);
        case kPropDwarfs:
            return with(Str::PropDwarfs, tr(m_level.dwarfsAsleep ? Str::PropDwarfsAsleep : Str::PropDwarfsAwake));
        case kPropChestGems:
            return with(Str::PropChestGems, value);
        case kPropTermites:
            return with(Str::PropTermites,
                        tr(m_level.termitesSideways ? Str::PropTermitesSideways : Str::PropTermitesDirect));
        case kPropSeed:
            return with(Str::PropSeed, value);
        default:
            return tr(Str::Back);
    }
}

void Editor::updateProperties(const MenuInput& input) {
    m_menu.navigate(input);
    const int property = m_menu.cursor();
    if (input.back || (input.select && property == kPropBack)) {
        openMenu(kMenuProperties);
        return;
    }

    if (isNumber(property) && (input.left || input.right)) {
        // Held down, it goes faster and faster, up to a point that suits the range.
        const Uint64 now = SDL_GetTicks();
        m_stepRun = now - m_lastStep < kStepRunMs ? m_stepRun + 1 : 0;
        m_lastStep = now;
        const Range limits = range(property);
        const int fast = limits.max / limits.step > 200 ? 25 : 5;
        const int step = limits.step * (m_stepRun < 10 ? 1 : (m_stepRun < 25 ? 5 : fast));
        setNumber(property, number(property) + (input.right ? step : -step));
        return;
    }
    if (property == kPropMossHarden && (input.select || input.left || input.right)) {
        changingProperties();
        m_level.mossEachPatch = !m_level.mossEachPatch;
        return;
    }
    if (property == kPropDwarfs && (input.select || input.left || input.right)) {
        changingProperties();
        m_level.dwarfsAsleep = !m_level.dwarfsAsleep;
        return;
    }
    if (property == kPropTermites && (input.select || input.left || input.right)) {
        changingProperties();
        m_level.termitesSideways = !m_level.termitesSideways;
        return;
    }
    if (property == kPropMossGrow && (input.select || input.left || input.right)) {
        changingProperties();
        const int now = m_level.mossDripsOnly ? 2 : (m_level.mossDirtOnly ? 1 : 0);  // spread, dirt, drip
        const int next = (now + (input.left ? 2 : 1)) % 3;
        m_level.mossDirtOnly = next == 1;
        m_level.mossDripsOnly = next == 2;
        return;
    }
    if (input.select && property == kPropSurprise) {
        m_surpriseCell = 0;
        setMode(Mode::Surprise);
    } else if (input.select) {
        openText(property);
    }
}

// ---------------------------------------------------------------------------
// Filling the cave
// ---------------------------------------------------------------------------

bool Editor::justFilled() const {
    return m_filled.width == m_level.width && m_filled.height == m_level.height && m_filled.cells == m_level.cells &&
           m_filled.starts[0] == m_level.starts[0] && m_filled.starts[1] == m_level.starts[1];
}

void Editor::fill() {
    const Level now = m_level;
    if (justFilled()) {
        m_level.cells = m_beforeFill.cells;
    }
    m_beforeFill = m_level;
    m_fill.seed = SDL_rand_bits();  // the cave is random; from here on it's a level like any other
    m_level = filledLevel(m_level, m_fill);
    m_filled = m_level;
    pushUndo(now);
    if (exitInReach(m_level)) {
        setMode(Mode::Map);
        say(Str::Filled);
        m_statusUntil += kFilledStatusMs - kStatusMs;
    } else {
        showNotice(Str::EditorFill, {tr(Str::FillNoWay)}, Mode::Map);
    }
}

void Editor::updateFill(const MenuInput& input) {
    m_menu.navigate(input);
    const int item = m_menu.cursor();
    if (input.back || (input.select && item == kFillBack)) {
        openMenu(kMenuFill);
    } else if (input.select && (item == kFillNow || !m_clicked)) {
        fill();  // from any line, so nobody has to go back up; but a click on a setting changes it
    } else if (input.select || input.left || input.right) {
        if (item == kFillStyle) {
            m_fill.style = m_fill.style == FillStyle::Classic ? FillStyle::Caverns : FillStyle::Classic;
        } else if (item == kFillWhere) {
            m_fill.onlyDirt = !m_fill.onlyDirt;
        } else if (item != kFillNow && item != kFillBack) {
            FillAmount& amount = m_fill.amounts[item - kFillFirstTiles];
            const int step = input.left ? kNumFillAmounts - 1 : 1;
            amount = static_cast<FillAmount>((static_cast<int>(amount) + step) % kNumFillAmounts);
        }
    }
}

std::string Editor::fillLabel(int item) const {
    constexpr Str kTiles[] = {Str::FillGems,     Str::FillBoulders, Str::FillNuts,        Str::FillBombs,
                              Str::FillWalls,    Str::FillTermites, Str::FillFlutters,    Str::FillGlimmerbugs,
                              Str::FillNibblers, Str::FillMoss,     Str::FillLava,        Str::FillDwarfs};
    static_assert(std::size(kTiles) == kNumFillTiles);
    constexpr Str kAmounts[] = {Str::AmountNone, Str::AmountFew, Str::AmountSome, Str::AmountMany};
    static_assert(std::size(kAmounts) == kNumFillAmounts);

    const auto with = [](Str name, Str value) { return std::string(tr(name)) + ": " + tr(value); };
    switch (item) {
        case kFillNow:
            return tr(Str::FillNow);
        case kFillStyle:
            return with(Str::FillStyleName,
                        m_fill.style == FillStyle::Classic ? Str::FillStyleClassic : Str::FillStyleCaverns);
        case kFillWhere:
            return with(Str::FillWhere, m_fill.onlyDirt ? Str::FillOnlyDirt : Str::FillEverywhere);
        case kFillBack:
            return tr(Str::Back);
        default: {
            const int tiles = item - kFillFirstTiles;
            return with(kTiles[tiles], kAmounts[static_cast<int>(m_fill.amounts[tiles])]);
        }
    }
}

void Editor::openText(int property) {
    m_textProperty = property;
    m_text = isNumber(property) ? "" : textField(property);
    m_textDone = false;
    m_textCancelled = false;
    setMode(Mode::Text);
    SDL_StartTextInput(m_video->window());
}

void Editor::updateText() {
    if (!m_textDone && !m_textCancelled) {
        return;
    }
    if (m_textDone && isNumber(m_textProperty)) {
        if (!m_text.empty()) {
            setNumber(m_textProperty, SDL_atoi(m_text.c_str()));
        }
    } else if (m_textDone) {
        const std::string text = trimmed(m_text);
        // A level needs a name; a hint can be cleared.
        if (text != textField(m_textProperty) && (!text.empty() || m_textProperty == kPropHint)) {
            changingProperties();
            textField(m_textProperty) = text;
        }
    }
    m_sounds->play(m_textDone ? Sound::MenuSelect : Sound::MenuBack);
    setMode(Mode::Properties);  // m_menu is still on the setting
}

void Editor::updateSurprise(const MenuInput& input) {
    constexpr int kBackCell = kSurpriseSize * kSurpriseSize;
    constexpr float kLeft = (kLogicalWidth - kSurpriseSize * kTileSize) / 2.0f;
    bool select = input.select;
    bool clear = false;
    if (m_clicked || m_rightClicked) {
        const int column = static_cast<int>(SDL_floorf((m_mouseX - kLeft) / kTileSize));
        const int row = static_cast<int>(SDL_floorf((m_mouseY - kBoxTop) / kTileSize));
        if (column >= 0 && row >= 0 && column < kSurpriseSize && row < kSurpriseSize) {
            m_surpriseCell = row * kSurpriseSize + column;
            select = m_clicked;
            clear = m_rightClicked;
        } else if (m_clicked && row >= kSurpriseSize) {
            m_surpriseCell = kBackCell;
            select = true;
        }
    }
    if ((input.back && !clear) || (select && m_surpriseCell == kBackCell)) {
        setMode(Mode::Properties);
        return;
    }

    if (select || clear) {
        Cell& cell = m_level.surprise[m_surpriseCell / kSurpriseSize][m_surpriseCell % kSurpriseSize];
        const char* now = SDL_strchr(kSurpriseTiles, charFromCell(cell));
        const char next = clear || !now || !now[1] ? kSurpriseTiles[0] : now[1];
        changingProperties();
        cellFromChar(next, cell);
        return;
    }
    if (m_surpriseCell == kBackCell) {
        m_surpriseCell = input.up ? kBackCell - 2 : (input.down ? 1 : kBackCell);
        return;
    }
    int column = m_surpriseCell % kSurpriseSize;
    int row = m_surpriseCell / kSurpriseSize;
    column = SDL_clamp(column + input.right - input.left, 0, kSurpriseSize - 1);
    row = SDL_max(row + input.down - input.up, 0);
    m_surpriseCell = row >= kSurpriseSize ? kBackCell : row * kSurpriseSize + column;
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------

void Editor::render(SDL_Renderer* renderer, const Tileset& tileset, const Tileset& anims) const {
    renderMap(renderer, tileset, anims);
    renderPalette(renderer, tileset);
    renderStatus(renderer, tileset);

    if (m_mode == Mode::Map || m_mode == Mode::Palette) {
        return;
    }
    blendRect(renderer, {0, 0, kLogicalWidth, kLogicalHeight}, kUiBackground, 190);

    std::vector<std::string> labels;
    switch (m_mode) {
        case Mode::Menu:
            for (const Str item : {Str::EditorResume, Str::EditorPlay1, Str::EditorPlay2, Str::EditorSave,
                                   Str::EditorProperties, Str::EditorFill, Str::EditorUndo, Str::EditorDelete,
                                   Str::EditorLeave}) {
                labels.push_back(tr(item));
            }
            renderMenuBox(renderer, levelName(m_level).c_str(), labels);
            break;
        case Mode::Properties:
            for (int i = 0; i < kNumProperties; i++) {
                labels.push_back(propertyLabel(i));
            }
            renderMenuBox(renderer, tr(Str::EditorProperties), labels, limitsText(m_menu.cursor()).c_str());
            break;
        case Mode::Fill:
            for (int i = 0; i < kNumFillItems; i++) {
                labels.push_back(fillLabel(i));
            }
            renderMenuBox(renderer, tr(Str::EditorFill), labels, tr(Str::FillHelp));
            break;
        case Mode::AskSave:
            renderMenuBox(renderer, tr(Str::AskSave), {tr(Str::EditorSave), tr(Str::DontSave), tr(Str::EditorResume)});
            break;
        case Mode::AskDelete:
            renderMenuBox(renderer, tr(Str::AskDelete), {tr(Str::No), tr(Str::Yes)});
            break;
        case Mode::AskSolution:
            renderMenuBox(renderer, tr(Str::AskSolution), {tr(Str::No), tr(Str::Yes)});
            break;
        case Mode::Text: {
            std::string heading = propertyLabel(m_textProperty);
            if (!isNumber(m_textProperty)) {
                heading = tr(m_textProperty == kPropName ? Str::PropName : Str::PropHint);
            }
            const bool blink = SDL_GetTicks() / 400 % 2 == 0;
            renderLines(renderer, heading.c_str(), wrapText((m_text + (blink ? "_" : " ")).c_str(), kLinesWidth),
                        (limitsText(m_textProperty) + "   " + tr(Str::TypeHelp)).c_str());
            break;
        }
        case Mode::Surprise:
            renderSurprise(renderer, tileset);
            break;
        case Mode::Notice: {
            std::vector<std::string> lines;
            for (const std::string& text : m_notice) {
                for (const std::string& line : wrapText(text.c_str(), kLinesWidth)) {
                    lines.push_back(line);
                }
            }
            renderLines(renderer, tr(m_noticeHeading), lines, tr(Str::OkHelp));
            break;
        }
        default:
            break;
    }
}

void Editor::renderMap(SDL_Renderer* renderer, const Tileset& tileset, const Tileset& anims) const {
    const SDL_Rect view = {0, kViewTop, kViewWidth, kViewHeight};
    SDL_SetRenderClipRect(renderer, &view);

    const int firstX = SDL_max(0, m_viewX / kTileSize);
    const int firstY = SDL_max(0, m_viewY / kTileSize);
    const int lastX = SDL_min(m_level.width - 1, (m_viewX + kViewWidth - 1) / kTileSize);
    const int lastY = SDL_min(m_level.height - 1, (m_viewY + kViewHeight - 1) / kTileSize);
    const auto screenX = [this](int x) { return static_cast<float>(x * kTileSize - m_viewX); };
    const auto screenY = [this](int y) { return static_cast<float>(kViewTop + y * kTileSize - m_viewY); };

    // What's at (x, y), as the ragged edges of the terrain next to it see it; the same
    // as in the game (see PlayScreen::render).
    const auto surround = [this](int x, int y) {
        Surround around;
        if (x >= 0 && y >= 0 && x < m_level.width && y < m_level.height) {
            const TileType type = m_level.at(x, y).type;
            around.type = type;
            around.open = type == TileType::Empty || type == TileType::Door || type == TileType::Lift ||
                          type == TileType::GhostWall || isObject(type) || isEnemy(type);
        }
        return around;
    };

    for (int y = firstY; y <= lastY; y++) {
        for (int x = firstX; x <= lastX; x++) {
            const float sx = screenX(x);
            const float sy = screenY(y);
            const char c = charAt(m_level, x, y);
            const Cell& cell = m_level.at(x, y);

            if (cell.type == TileType::Dirt || cell.type == TileType::Bedrock || c == ' ') {
                tileset.draw(renderer, terrainVariant(spriteForCell(cell, false), x, y), sx, sy);
            } else if (cell.type == TileType::GooPool && anims.loaded()) {
                anims.drawCell(renderer, 0, lavaPoolRow(x, y), sx, sy);
            } else {
                drawTile(renderer, tileset, c, sx, sy);
            }

            const TileType soft = cell.type;
            if (soft != TileType::Dirt && soft != TileType::Glowmoss) {
                continue;
            }
            const bool moss = soft == TileType::Glowmoss;
            constexpr int kSideDx[] = {0, 1, 0, -1};  // top, right, bottom, left
            constexpr int kSideDy[] = {-1, 0, 1, 0};
            for (int pass = moss ? 0 : 1; pass < 2; pass++) {  // the moss's rims, then the bites
                for (int side = 0; side < 4; side++) {
                    const Sprite edge = edgeToward(soft, surround(x + kSideDx[side], y + kSideDy[side]));
                    if (edge != Sprite::Empty) {
                        tileset.draw(renderer, raggedEdge(pass == 0 ? Sprite::MossRimTop : edge, side, x, y), sx, sy);
                    }
                }
            }
            Surround around[3][3];
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    around[dy + 1][dx + 1] = surround(x + dx, y + dy);
                }
            }
            for (int corner = 0; corner < 4; corner++) {
                const EdgeCorner round = edgeCorner(around, corner);
                if (round.set == Sprite::Empty) {
                    continue;
                }
                if (moss) {
                    tileset.draw(renderer, cornerPiece(Sprite::MossRimTop, round.inner, corner), sx, sy);
                }
                tileset.draw(renderer, cornerPiece(round.set, round.inner, corner), sx, sy);
            }
        }
    }

    // A faint grid, to count cells by.
    const float left = screenX(firstX);
    const float top = screenY(firstY);
    const float width = screenX(lastX + 1) - left;
    const float height = screenY(lastY + 1) - top;
    for (int x = firstX; x <= lastX; x++) {
        blendRect(renderer, {screenX(x), top, 1, height}, kUiText, 26);
    }
    for (int y = firstY; y <= lastY; y++) {
        blendRect(renderer, {left, screenY(y), width, 1}, kUiText, 26);
    }

    int x0 = m_x;
    int y0 = m_y;
    int x1 = m_x;
    int y1 = m_y;
    if (m_drag == Drag::Rect) {
        x0 = SDL_min(m_x, m_dragX);
        y0 = SDL_min(m_y, m_dragY);
        x1 = SDL_max(m_x, m_dragX);
        y1 = SDL_max(m_y, m_dragY);
    }
    drawFrame(renderer,
              {screenX(x0) - 2, screenY(y0) - 2, static_cast<float>((x1 - x0 + 1) * kTileSize + 4),
               static_cast<float>((y1 - y0 + 1) * kTileSize + 4)},
              m_mode == Mode::Palette ? kUiDim : (m_mode == Mode::Map ? cursorColor() : kUiHighlight));

    SDL_SetRenderClipRect(renderer, nullptr);
}

void Editor::renderPalette(SDL_Renderer* renderer, const Tileset& tileset) const {
    setDrawColor(renderer, kUiBackground);
    const SDL_FRect strip = {0, 0, kLogicalWidth, kViewTop};
    SDL_RenderFillRect(renderer, &strip);

    const int marked = m_mode == Mode::Palette ? m_choice : m_tile;
    const Color frame = m_mode == Mode::Map || m_mode == Mode::Palette ? cursorColor() : kUiHighlight;
    constexpr float kInset = (kViewTop - kChoiceSize) / 2.0f;
    for (int i = 0; i < kNumTiles; i++) {
        const float x = static_cast<float>(kChoiceLeft + i * kChoiceWidth);
        drawTileScaled(renderer, tileset, kPalette[i].c, x + (kChoiceWidth - kChoiceSize) / 2.0f, kInset, kChoiceSize);
    }
    if (marked < kNumTiles) {  // after all the tiles, as it reaches over its neighbours
        const float x = static_cast<float>(kChoiceLeft + marked * kChoiceWidth);
        drawFrame(renderer, {x - 3, kInset - 5, kChoiceWidth + 6, kChoiceSize + 10}, frame);
    }
    constexpr float kMenuLeft = kChoiceLeft + kNumTiles * kChoiceWidth;
    drawText(renderer, (kMenuLeft + kLogicalWidth) / 2.0f, (kViewTop - kGlyphSize) / 2.0f, tr(Str::EditorMenuButton),
             marked == kMenuChoice ? frame : kUiText, 1, Align::Center);
}

void Editor::renderStatus(SDL_Renderer* renderer, const Tileset& tileset) const {
    setDrawColor(renderer, kUiBackground);
    const SDL_FRect bar = {0, kStatusTop, kLogicalWidth, kTileSize};
    SDL_RenderFillRect(renderer, &bar);

    // The tile, and its name.
    const int shown = m_mode == Mode::Palette ? m_choice : m_tile;
    if (shown < kNumTiles) {
        drawTileScaled(renderer, tileset, kPalette[shown].c, kMargin, kStatusTop + (kTileSize - kChoiceSize) / 2.0f,
                       kChoiceSize);
        drawText(renderer, kMargin * 2 + kChoiceSize, kStatusTextY, tr(kPalette[shown].name), kUiHighlight);
    }

    const bool saying = SDL_GetTicks() < m_statusUntil;
    const Str help = saying ? m_status : (m_mode == Mode::Palette ? Str::PaletteHelp : Str::EditorHelp);
    drawText(renderer, kLogicalWidth / 2.0f + 50, kStatusTextY, tr(help), saying ? kUiHighlight : kUiDim, 1,
             Align::Center);

    // Where the cursor is, or how large the rectangle.
    char place[32];
    if (m_drag == Drag::Rect) {
        snprintf(place, sizeof(place), "%d x %d", SDL_abs(m_x - m_dragX) + 1, SDL_abs(m_y - m_dragY) + 1);
    } else {
        snprintf(place, sizeof(place), "%d, %d", m_x, m_y);
    }
    drawText(renderer, kLogicalWidth - kMargin, kStatusTextY, place, kUiText, 1, Align::Right);
}

void Editor::renderMenuBox(SDL_Renderer* renderer, const char* heading, const std::vector<std::string>& labels,
                           const char* help) const {
    std::vector<const char*> texts;
    float widest = textWidth(heading);
    for (const std::string& label : labels) {
        texts.push_back(label.c_str());
        widest = SDL_max(widest, textWidth(label.c_str()));
    }
    const float width =
        help ? kSettingsWidth : SDL_min(widest + kBoxPadding, static_cast<float>(kLogicalWidth) - 2 * kMargin);
    const int visible = help ? kSettingsLines : kBoxLines;
    const int lines = SDL_min(static_cast<int>(labels.size()), visible);
    const float top = kBoxHeadingY - 36;
    const float bottom = kBoxTop + static_cast<float>(lines) * Menu::kLineHeight + (help ? 60 : 24);
    drawPanel(renderer, (kLogicalWidth - width) / 2.0f, top, width, bottom - top);
    drawTextShadowed(renderer, kLogicalWidth / 2.0f, kBoxHeadingY, heading, kUiText, 1, Align::Center);
    m_menu.draw(renderer, texts.data(), kBoxTop, visible);
    if (help) {
        drawText(renderer, kLogicalWidth / 2.0f, bottom - 42, help, kUiDim, 1, Align::Center);
    }
}

void Editor::renderSurprise(SDL_Renderer* renderer, const Tileset& tileset) const {
    constexpr float kWidth = 760;
    constexpr float kLeft = (kLogicalWidth - kSurpriseSize * kTileSize) / 2.0f;
    constexpr float kBackY = kBoxTop + kSurpriseSize * kTileSize + 24;
    const float top = kBoxHeadingY - 36;
    drawPanel(renderer, (kLogicalWidth - kWidth) / 2.0f, top, kWidth, kBackY + 110 - top);
    drawTextShadowed(renderer, kLogicalWidth / 2.0f, kBoxHeadingY, tr(Str::PropSurprise), kUiText, 1, Align::Center);
    for (int i = 0; i < kSurpriseSize * kSurpriseSize; i++) {
        drawTile(renderer, tileset, charFromCell(m_level.surprise[i / kSurpriseSize][i % kSurpriseSize]),
                 kLeft + static_cast<float>(i % kSurpriseSize * kTileSize),
                 kBoxTop + static_cast<float>(i / kSurpriseSize * kTileSize));
    }
    const bool onBack = m_surpriseCell == kSurpriseSize * kSurpriseSize;
    if (!onBack) {
        drawFrame(renderer,
                  {kLeft + static_cast<float>(m_surpriseCell % kSurpriseSize * kTileSize) - 2,
                   kBoxTop + static_cast<float>(m_surpriseCell / kSurpriseSize * kTileSize) - 2, kTileSize + 4,
                   kTileSize + 4},
                  cursorColor());
    }
    drawTextShadowed(renderer, kLogicalWidth / 2.0f, kBackY, tr(Str::Back), onBack ? cursorColor() : kUiText, 1,
                     Align::Center);
    drawText(renderer, kLogicalWidth / 2.0f, kBackY + 48, tr(Str::SurpriseHelp), kUiDim, 1, Align::Center);
}

void Editor::renderLines(SDL_Renderer* renderer, const char* heading, const std::vector<std::string>& lines,
                         const char* help) const {
    const float width = kLinesWidth + 2 * kTileSize;
    const float top = kBoxHeadingY - 36;
    const float helpY = kBoxTop + static_cast<float>(SDL_max(lines.size(), size_t{1})) * kLinesHeight + 24;
    drawPanel(renderer, (kLogicalWidth - width) / 2.0f, top, width, helpY + 48 - top);
    drawTextShadowed(renderer, kLogicalWidth / 2.0f, kBoxHeadingY, heading, kUiText, 1, Align::Center);
    float y = kBoxTop;
    for (const std::string& line : lines) {
        drawText(renderer, kLogicalWidth / 2.0f, y, line.c_str(), kUiHighlight, 1, Align::Center);
        y += kLinesHeight;
    }
    drawText(renderer, kLogicalWidth / 2.0f, helpY, help, kUiDim, 1, Align::Center);
}
