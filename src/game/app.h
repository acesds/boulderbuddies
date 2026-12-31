/*
 * app.h - The whole game: owns the subsystems and moves between screens.
 *
 * Screens so far:
 *   Main menu ─► Character select (1P) ─► Level select ─► Playing
 *             ─► Level select (2P)     ─►
 *             ─► Editor level list ─► Editor ─► Playing (trying the level out)
 *             ─► Highscores (of all levels)
 *             ─► Options
 *             ─► Help
 * Esc goes one screen back; while playing it opens the pause menu (resume, give
 * up a life, restart the level, back to the level select). A finished level's highscores come before the level select.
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
#include "audio.h"
#include "cracktro.h"
#include "editor.h"
#include "helpscreen.h"
#include "highscores.h"
#include "highscorescreen.h"
#include "inputmanager.h"
#include "levellist.h"
#include "menu.h"
#include "menustage.h"
#include "palette.h"
#include "playscreen.h"
#include "settings.h"
#include "sounds.h"
#include "tileset.h"
#include "video.h"

class App {
 public:
    // Starts SDL and every subsystem. Returns false if the game can't run at all
    // (no window); a missing audio device only means silence. With showCracktro, the
    // fake cracktro comes before the main menu. levelFolder is where the level packs
    // are, for editing them too; without it, it's assets/levels, only for playing.
    bool init(bool showCracktro, const char* levelFolder = nullptr);
    void shutdown();

    // Handles one SDL event. Returns false when the game should quit.
    bool handleEvent(const SDL_Event& event);

    // Runs one frame: input, the current screen's update, rendering. Returns false
    // when the game should quit.
    bool frame();

 private:
    enum class Screen {
        MainMenu,
        CharacterSelect,
        PackSelect,
        LevelSelect,
        Options,
        Help,
        EditorPacks,  // only when the level packs can be edited too
        EditorSelect,
        Editor,
        Playing,
        Paused,
        HighScores,  // a level's table: after finishing it, from the level select, or of all levels
        Cracktro,  // the fake cracktro at start-up (unless --nocracktro), until any key or button
    };

    // What a pause menu item does.
    enum class PauseAction { Resume, Hint, Help, Restart, LevelSelect };
    struct PauseItem {
        PauseAction action;
        std::string label;
    };

    void openMainMenu(int cursor);
    void openCharacterSelect();
    void openPackSelect();
    void backFromPackSelect();
    void openLevelSelect(int cursor);
    void openOptions();
    void openHelp();
    void openEditorPacks();
    void openEditorSelect(int cursor);
    void startLevel(int index);
    // Plays the level in the editor as it is now; leaveLevel() goes back there.
    void startPlaytest(int playerCount);
    // From a level back to where it was started: the level list, the cursor on the
    // given level, or the editor.
    void leaveLevel(int cursor);
    // The table of a level: after a win over its cave, with the new run's name to enter if
    // it made it; or from the level select.
    void openHighScores(int level, bool afterWin);
    // The tables of all levels to browse through, from the main menu.
    void openAllHighScores();
    void showScorePage();
    void openPause();
    void resumePlaying();
    void playMenuSound(Screen before, int cursorBefore, const MenuInput& input);

    bool updateMainMenu(const MenuInput& input);
    void updateCharacterSelect(const MenuInput& input);
    void updatePackSelect(const MenuInput& input);
    void updateLevelSelect(const MenuInput& input);
    void updateOptions(const MenuInput& input);
    void updateHelp(const MenuInput& input);
    void updateEditorPacks(const MenuInput& input);
    void updateEditorSelect(const MenuInput& input);
    bool updateEditor(const MenuInput& input);
    void updatePlaying(const MenuInput& input);
    void updatePaused(const MenuInput& input);
    void updateHighScores(const MenuInput& input, const MenuInput& joystick);
    void browseHighScores(const MenuInput& input);

    void renderMenuBackdrop(Str help = Str::MenuHelp, bool behindBox = false) const;
    void renderMainMenu() const;
    void renderCharacterSelect() const;
    void renderPackSelect() const;
    void renderLevelSelect() const;
    void renderOptions() const;
    void renderHelp() const;
    void renderEditorSelect() const;
    void renderPlaying() const;
    void renderPaused() const;
    void renderHint() const;
    void renderHighScores() const;

    void setFullscreen(bool fullscreen);

    // A frame of the cracktro: its tune once it's due, or the main menu once any key
    // or button was pressed.
    void cracktroFrame();

    // Saves the run that just finished the current level to recordings/ next to the
    // exe, as a solution file that can be copied next to the level.
    void saveRecording() const;

    // Enters the win just now in highscores.dat, before the player has entered a name, so it
    // isn't lost if the game is closed before that.
    void saveHighScore();
    void writeHighScores() const;

    // The first level of the list without a highscore, so not finished yet, or the first
    // if all have one.
    int firstUnfinished() const;

    Video m_video;
    Audio m_audio;
    Sounds m_sounds;
    InputManager m_input;
    Settings m_settings;
    HighScores m_highScores;
    bool m_highScoresReadable = true;  // the same
    Tileset m_tileset;
    Tileset m_playerSheet;
    Tileset m_enemySheet;
    Tileset m_animSheet;
    SDL_Texture* m_titleLogo = nullptr;  // the title lettering; without it, the title in text

    Screen m_screen = Screen::MainMenu;
    Menu m_menu;
    HelpScreen m_help;
    MenuStage m_stage;         // the buddies on the floor under the menus
    bool m_stageOn = false;    // a menu showed last frame: the stage carries on

    // The choices made on the way to a level.
    int m_playerCount = 1;
    Character m_character = kFranka;
    std::vector<PackEntry> m_packs;
    int m_packIndex = 0;
    std::vector<LevelEntry> m_levels;  // the chosen pack's
    int m_levelIndex = 0;
    std::string m_lastPack;  // the folder of the pack played last: its list opens where it was
    std::string m_message;  // shown on the level select, e.g. why a level didn't load

    std::string m_levelFolder;  // where the packs are
    bool m_editPacks = false;   // the editor can change them, not only the player's own levels
    PackEntry m_editorPack;     // the one the editor works on
    Editor m_editor;
    bool m_playtest = false;  // the level being played is the one in the editor

    PlayScreen m_play;
    std::vector<PauseItem> m_pauseItems;
    bool m_hintOpen = false;  // the hint box is showing
    bool m_starting = false;  // it's the start of the level, not the pause menu: closing the box begins play
    bool m_helpOpen = false;  // the help is showing over the pause menu

    HighScoreScreen m_highScoreScreen;
    int m_newPlace = -1;            // the last win's place in its level's table, or -1
    struct ScorePage {
        std::string packFolder;
        std::string packName;
        std::string file;
        std::string title;  // "3/10  Level"
    };
    std::vector<ScorePage> m_scorePages;  // while browsing through all levels, else empty
    int m_scorePage = 0;
    bool m_scoresAfterWin = false;  // the table shows over the cave, not over the menu

    Cracktro m_cracktro;
    bool m_cracktroMusic = false;  // its tune has started
    bool m_cracktroSkipped = false;  // a key or button went down while it showed

    // Fixed-timestep state for Playing (performance-counter units).
    Uint64 m_previousCounter = 0;
    Uint64 m_accumulator = 0;
};
