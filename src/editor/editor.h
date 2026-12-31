/*
 * editor.h - The level editor: a screen of the game to build, try out and save levels.
 *
 * The tiles to choose from are in a strip along the top, the cave is below it, and a
 * status line is at the bottom. It all works with one joystick:
 *   move            moves the cursor
 *   action          puts the chosen tile down; held while moving, it paints
 *   action held     (without moving) goes up to the strip to choose another tile, or
 *                   the menu at its end: save, try the level out, its settings, ...
 * With the mouse, the left button paints, the right one clears, the middle one drags
 * the view (or, clicked, picks up the tile under it), Ctrl + left fills a rectangle and
 * the wheel scrolls. More keys: Tab for the strip, E picks up the tile under the
 * cursor, Del clears, Ctrl+Z / Ctrl+Y undo and redo, Ctrl+S saves, F5 / F6 try the
 * level with one or two players, F7 fills it with another random cave, Esc opens the menu.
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
#include <string>
#include <vector>
#include "inputmanager.h"
#include "language.h"
#include "level.h"
#include "levelfill.h"
#include "menu.h"
#include "playerinput.h"
#include "sounds.h"
#include "tileset.h"
#include "video.h"

class Editor {
 public:
    // What the app should do after an update.
    enum class Request {
        None,
        PlayOne,  // try the level out alone
        PlayTwo,  // or with two players
        Leave,    // back to the list of levels
        Quit,     // the window was closed, and the question whether to save is answered
    };

    void init(const Video* video, const Sounds* sounds);

    // Starts on a new level for the folder, or opens the one in the file. If that can't be edited,
    // open() says why in message and returns false.
    void create(const std::string& folder);
    bool open(const std::string& path, std::string& message);

    // Carries on after the level was tried out.
    void resume();

    // Takes a run that just finished the level, tried out alone. If the level has no
    // recorded solution that still works, resume() asks whether to save this one.
    void offerSolution(std::vector<PlayerInput> run);

    // Mouse, typing and shortcuts; pass every event through here while the editor shows.
    void handleEvent(const SDL_Event& event);

    // One frame. held is what's held down right now, for moving and painting.
    Request update(MenuInput input, PlayerInput held);
    void render(SDL_Renderer* renderer, const Tileset& tileset, const Tileset& anims) const;

    // If there are unsaved changes, asks whether to save them before quitting and
    // returns true. False if there's nothing to ask, or the question is already up.
    bool askToQuit();

    const Level& level() const {
        return m_level;
    }
    // The level's file, empty until it's first saved.
    const std::string& path() const {
        return m_path;
    }

 private:
    enum class Mode {
        Map,
        Palette,  // choosing a tile in the strip
        Menu,
        Properties,  // the level's settings
        Fill,        // with what to fill it at random
        Text,        // typing one of them
        Surprise,    // what a Nibbler leaves behind
        Notice,      // some lines to read, until any button
        AskSave,     // before leaving or quitting
        AskDelete,
        AskSolution,
    };
    enum class Drag { None, Paint, Rect, Pan };

    enum Property {
        kPropName,
        kPropHint,
        kPropWidth,
        kPropHeight,
        kPropQuota,
        kPropTime,
        kPropSurprise,
        kPropMossGrow,
        kPropMossHarden,
        kPropMossMax,
        kPropMossTime,
        kPropFloodTicks,
        kPropDripTime,
        kPropCrumbleTime,
        kPropPrismTime,
        kPropLanternTime,
        kPropLanternRange,
        kPropDwarfAnger,
        kPropDwarfs,
        kPropChestGems,
        kPropTermites,
        kPropSeed,
        kPropBack,
        kNumProperties
    };

    void start();  // the parts of create() and open() that are the same
    void setMode(Mode mode);
    void openMenu(int cursor);
    void openProperties();
    void openFill();
    void openAskSave(bool quitting);
    void showNotice(Str heading, std::vector<std::string> lines, Mode after);

    Request updateMap(const MenuInput& input, const PlayerInput& held);
    void updatePalette(const MenuInput& input);
    Request updateMenu(const MenuInput& input);
    void updateProperties(const MenuInput& input);
    void updateFill(const MenuInput& input);
    void updateText();
    void updateSurprise(const MenuInput& input);
    Request updateAskSave(const MenuInput& input);
    Request updateAskDelete(const MenuInput& input);
    void updateAskSolution(const MenuInput& input);
    void handleKey(const SDL_KeyboardEvent& key);
    void handleButton(const SDL_MouseButtonEvent& button);
    void handleMotion(float windowX, float windowY);

    // Everything painted between these is undone in one go.
    void beginStroke();
    void paint(int x, int y, char tile);
    void paintLine(int fromX, int fromY, int toX, int toY, char tile);
    void endStroke();
    void endDrag();
    void clearCell();
    void pickTile();
    void pushUndo(const Level& before);
    void undo();
    void redo();
    void levelReplaced();  // after undo, redo and resizing: cursor and view may be outside

    // Saves to the level's file, or a new one. Returns whether it worked.
    bool save();
    // Whether the solution recorded next to the level's file finishes the level as it is
    // now. Without one, returns ifMissing.
    bool solutionWorks(bool ifMissing) const;
    // The same as save() for the player: says that it's saved, and what the level still lacks.
    void saveAndTell();

    // What a number may be set to here: a sensible range, narrower than what a level
    // file allows. If the level came with a value outside it, the range reaches that far.
    struct Range {
        int min = 0;
        int max = 0;
        int step = 1;
        bool orZero = false;  // 0 is allowed too, and means no limit
    };
    Range range(int property) const;
    std::string limitsText(int property) const;  // for the player: the range, or how long a text can be

    static bool isNumber(int property);
    static int number(int property, const Level& level);
    int number(int property) const {
        return number(property, m_level);
    }
    void setNumber(int property, int value);
    std::string& textField(int property);
    const std::string& textField(int property) const;
    void changingProperties();  // call before a change: it can be undone, and needs saving
    std::string propertyLabel(int property) const;
    void openText(int property);

    // Fills the level with a random cave. Again right after that, the new one takes the
    // place of the last one, rather than going on top of it.
    void fill();
    bool justFilled() const;  // and nothing has been changed since
    std::string fillLabel(int item) const;

    void say(Str text);  // in the status line, for a moment

    void clampView();
    void followCursor();
    bool cellAtMouse(int& x, int& y) const;  // clamped to the cave; false outside the view
    static int paletteIndexAt(float x);
    Color cursorColor() const;  // flashes like the cursor in menus

    void renderMap(SDL_Renderer* renderer, const Tileset& tileset, const Tileset& anims) const;
    void renderPalette(SDL_Renderer* renderer, const Tileset& tileset) const;
    void renderStatus(SDL_Renderer* renderer, const Tileset& tileset) const;
    void renderMenuBox(SDL_Renderer* renderer, const char* heading, const std::vector<std::string>& labels,
                       const char* help = nullptr) const;
    void renderSurprise(SDL_Renderer* renderer, const Tileset& tileset) const;
    void renderLines(SDL_Renderer* renderer, const char* heading, const std::vector<std::string>& lines,
                     const char* help) const;

    const Video* m_video = nullptr;
    const Sounds* m_sounds = nullptr;

    Level m_level;
    std::string m_folder;  // where a new level is saved
    std::string m_path;
    std::string m_fileText;          // what the file holds, so saving keeps its comments and layout
    std::vector<PlayerInput> m_run;  // see offerSolution()
    bool m_solutionBroken = false;   // and the player has been told
    bool m_chestMissing = false;     // for a dwarf; the same
    bool m_dirty = false;            // changed since it was saved
    std::vector<Level> m_undo;
    std::vector<Level> m_redo;

    Mode m_mode = Mode::Map;
    Menu m_menu;
    Request m_request = Request::None;  // from a shortcut, for the next update
    bool m_quitting = false;            // AskSave leads to quitting rather than leaving

    int m_tile = 0;    // the chosen tile, in the strip
    int m_choice = 0;  // the strip's cursor: a tile, or one past them for the menu
    int m_x = 1;       // the cursor, in cells
    int m_y = 1;
    Uint64 m_flashStart = 0;         // when the cursor got to where it is, in ms
    std::array<int, 5> m_flashAt{};  // the mode and place it was for
    int m_viewX = 0;  // the top left corner of the view, in level pixels
    int m_viewY = 0;

    // Moving and painting with keys or a joystick.
    Uint64 m_moveAt[4] = {};  // when each held direction moves again; 0 = not held
    bool m_actionHeld = false;
    bool m_ignoreAction = false;  // until let go: it was pressed for something else
    bool m_painting = false;      // moving with the action held
    Uint64 m_actionSince = 0;

    Level m_stroke;  // the level before the stroke going on
    bool m_strokeChanged = false;
    bool m_paintSound = false;  // something was painted this frame

    Drag m_drag = Drag::None;
    char m_dragTile = ' ';
    float m_mouseX = 0;  // on the canvas
    float m_mouseY = 0;
    int m_dragX = 0;  // the cell the drag started in, or was last in when painting
    int m_dragY = 0;
    float m_panX = 0;  // the mouse, and the view, when dragging the view began
    float m_panY = 0;
    int m_panViewX = 0;
    int m_panViewY = 0;
    bool m_panMoved = false;
    bool m_clicked = false;  // the left button went down, for menus
    bool m_rightClicked = false;
    int m_wheel = 0;  // notches turned, for menus; up is positive

    Level m_before;  // the level when its settings were opened
    bool m_propertiesChanged = false;
    int m_stepRun = 0;  // steps in a row, to speed up a number held down
    Uint64 m_lastStep = 0;
    int m_textProperty = kPropName;
    std::string m_text;
    bool m_textDone = false;
    bool m_textCancelled = false;
    int m_surpriseCell = 0;  // 0 to 8 row by row, 9 for BACK

    FillSettings m_fill;  // as they were last, for the next level, too
    Level m_beforeFill;   // the level before it was last filled
    Level m_filled;       // and after

    Str m_noticeHeading = Str::Saved;
    std::vector<std::string> m_notice;
    Mode m_afterNotice = Mode::Map;

    Str m_status = Str::Saved;
    Uint64 m_statusUntil = 0;
};
