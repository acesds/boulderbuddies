/*
 * app.cpp - Screen flow, menus and the fixed-timestep game loop.
 *
 * The Playing screen runs the simulation at a fixed tick rate (kTicksPerSecond) and
 * renders as often as the display allows. An accumulator decides how many ticks are
 * due each frame; whatever is left over becomes the interpolation factor, so movement
 * looks smooth even though the simulation only steps 8 times a second.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "app.h"

#include <cstdio>
#include "language.h"
#include "layout.h"
#include "level.h"
#include "menucave.h"
#include "palette.h"
#include "replay.h"
#include "simconstants.h"
#include "text.h"
#include "texture.h"

namespace {
    constexpr const char* kMenuMusic = "assets/music/menu.ogg";
    // Each level pack has its own music, on its level list and in its caves:
    // world-01.ogg for pack 00-*, world-02.ogg for pack 01-* and so on. A pack without
    // one plays the first.
    constexpr const char* kLevelMusic = "assets/music/world-01.ogg";

    std::string packMusic(const std::string& folderName) {
        int pack = 0;
        if (folderName.size() >= 2 && SDL_isdigit(folderName[0]) && SDL_isdigit(folderName[1])) {
            pack = (folderName[0] - '0') * 10 + (folderName[1] - '0');
        }
        char path[64];
        SDL_snprintf(path, sizeof(path), "assets/music/world-%02d.ogg", pack + 1);
        const std::string full = std::string(SDL_GetBasePath()) + path;
        return SDL_GetPathInfo(full.c_str(), nullptr) ? path : kLevelMusic;
    }
    constexpr const char* kCracktroMusic = "assets/music/cracktro.ogg";
    constexpr const char* kDiskDriveSound = "assets/sfx/disk_drive.wav";  // as long as the decrunching
    constexpr int kDiskDriveSlot = 0;  // a loop slot, so a key can stop it at once
    // Switching tracks fades the new one in, so the cut isn't so abrupt.
    constexpr int kMusicFadeInMs = 800;
    constexpr const char* kTilesetImage = "assets/graphics/tiles.png";
    constexpr const char* kPlayerSheetImage = "assets/graphics/players.png";
    constexpr const char* kEnemySheetImage = "assets/graphics/enemies.png";
    constexpr const char* kAnimSheetImage = "assets/graphics/animations.png";
    constexpr const char* kTitleImage = "assets/graphics/title.png";  // drawn at half its size
    constexpr const char* kLevelFolder = "assets/levels";
    constexpr const char* kRecordingFolder = "recordings";
    constexpr const char* kHighScoreFile = "highscores.dat";
    constexpr const char* kFirstName = "A";  // what entering a name starts with
    constexpr int kVolumeStep = 10;

    // After a stall (window dragged, debugger break) skip ahead instead of running a
    // burst of catch-up ticks.
    constexpr Uint64 kMaxFrameMs = 250;

    enum MainMenuItem {
        kMainOnePlayer,
        kMainTwoPlayers,
        kMainHighScores,
        kMainEditor,
        kMainOptions,
        kMainHelp,
        kMainQuit,
        kNumMainItems
    };
    enum CharacterItem { kCharFranka, kCharTilda, kCharBack, kNumCharItems };
    enum OptionsItem { kOptFullscreen, kOptMusic, kOptSound, kOptLanguage, kOptBack, kNumOptItems };

    // Menu layout (logical pixels).
    constexpr float kTitleY = 32 * kUiScale;
    constexpr float kSubtitleY = 56 * kUiScale;
    constexpr float kTitleLogoMiddleY = 2 * kTileSize + kTileSize / 2.0f - 4.0f;  // the lanterns' flames
    constexpr float kHeadingY = 80 * kUiScale;
    constexpr float kMenuTop = 100 * kUiScale;
    constexpr float kMainMenuTop = 83 * kUiScale;  // it has no heading, and more items
    constexpr float kHintY = 186 * kUiScale;
    constexpr float kMessageY = 176 * kUiScale;
    constexpr int kTitleScale = 2;
    constexpr int kLevelLinesVisible = 5;

    // The pause menu's box: room beside the widest item for the cursor arrows, and
    // above the heading and below the last item.
    constexpr float kPausePadding = 56 * kUiScale;
    constexpr float kPauseAbove = 12 * kUiScale;
    constexpr float kPauseBelow = 8 * kUiScale;
    // How dark the cave gets behind the menu. Behind the hint at the start it stays
    // clearer: a first look at it.
    constexpr Uint8 kPauseDim = 190;
    constexpr Uint8 kStartDim = 90;
    // The level's hint, when it starts or from the pause menu.
    constexpr float kPauseHintWidth = 240 * kUiScale;
    constexpr float kPauseHintLineHeight = 12 * kUiScale;
    constexpr float kStartHintUp = 48 * kUiScale;  // at the start it's higher up, to leave the buddies in view

    void fillRect(SDL_Renderer* renderer, float x, float y, float w, float h) {
        const SDL_FRect rect = {x, y, w, h};
        SDL_RenderFillRect(renderer, &rect);
    }

    int stepVolume(int volume, const MenuInput& input) {
        if (input.left) {
            volume -= kVolumeStep;
        }
        if (input.right) {
            volume += kVolumeStep;
        }
        return SDL_clamp(volume, 0, 100);
    }
}

bool App::init(bool showCracktro, const char* levelFolder) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK)) {
        SDL_Log("Cannot initialize SDL: %s", SDL_GetError());
        return false;
    }

    m_editPacks = levelFolder != nullptr;
    m_levelFolder = levelFolder ? levelFolder : std::string(SDL_GetBasePath()) + kLevelFolder;
    m_settings = loadSettings();
    setLanguage(m_settings.language);
    m_highScoresReadable = m_highScores.load(std::string(SDL_GetBasePath()) + kHighScoreFile);
    if (!m_highScoresReadable) {
        SDL_Log("Cannot read '%s'; highscores will not be kept", kHighScoreFile);
    }

    if (!m_video.init("Boulder Buddies", m_settings.fullscreen)) {
        return false;
    }

    m_input.init();
    m_tileset.load(m_video.renderer(), kTilesetImage);
    m_playerSheet.load(m_video.renderer(), kPlayerSheetImage);
    m_enemySheet.load(m_video.renderer(), kEnemySheetImage);
    m_animSheet.load(m_video.renderer(), kAnimSheetImage);
    m_titleLogo = loadTexture(m_video.renderer(), kTitleImage);
    if (m_titleLogo) {
        SDL_SetTextureScaleMode(m_titleLogo, SDL_SCALEMODE_LINEAR);  // painted, not pixel art
    }
    initText(m_video.renderer());

    m_audio.init();
    m_audio.setMusicVolume(m_settings.musicVolume);
    m_audio.setSoundVolume(m_settings.soundVolume);
    m_sounds.load(m_audio);
    m_play.setSounds(&m_sounds);
    m_editor.init(&m_video, &m_sounds);

    if (showCracktro && m_cracktro.init(m_video.renderer(), SDL_GetTicks())) {
        m_screen = Screen::Cracktro;
        m_audio.playLoop(kDiskDriveSlot, m_audio.loadSound(kDiskDriveSound));
        return true;
    }
    openMainMenu(kMainOnePlayer);
    return true;
}

void App::shutdown() {
    // Only save once the window was up, i.e. after loadSettings(): a failed start
    // must not overwrite the player's settings with defaults.
    if (m_video.renderer()) {
        saveSettings(m_settings);
    }
    m_audio.shutdown();
    m_tileset.destroy();
    m_playerSheet.destroy();
    m_enemySheet.destroy();
    m_animSheet.destroy();
    if (m_titleLogo) {
        SDL_DestroyTexture(m_titleLogo);
        m_titleLogo = nullptr;
    }
    m_cracktro.destroy();
    shutdownText();
    m_input.shutdown();
    m_video.shutdown();
    SDL_Quit();
}

bool App::handleEvent(const SDL_Event& event) {
    m_input.handleEvent(event);

    // Any key or button ends the cracktro, once it has decrunched: the flickering
    // unpacking can't be cut short.
    if (m_screen == Screen::Cracktro && m_cracktro.musicDue(SDL_GetTicks())) {
        const bool key = event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat;
        if (key || event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || event.type == SDL_EVENT_JOYSTICK_BUTTON_DOWN ||
            event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            m_cracktroSkipped = true;
        }
    }

    switch (event.type) {
        case SDL_EVENT_QUIT: {
            // Closing the window with an unsaved level in the editor asks first; closing
            // it again quits.
            const bool editing = m_screen == Screen::Editor ||
                                 (m_playtest && (m_screen == Screen::Playing || m_screen == Screen::Paused));
            if (editing && m_editor.askToQuit()) {
                m_play.stopSounds();
                m_screen = Screen::Editor;
                return true;
            }
            return false;
        }

        case SDL_EVENT_KEY_DOWN:
            if (!event.key.repeat && (event.key.scancode == SDL_SCANCODE_F11 ||
                                      (event.key.scancode == SDL_SCANCODE_RETURN && (event.key.mod & SDL_KMOD_ALT)))) {
                setFullscreen(!m_video.isFullscreen());
            }
            break;

        // Fullscreen can also change from outside (e.g. the OS), so the setting
        // follows the window rather than the other way round.
        case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
            m_settings.fullscreen = true;
            break;

        case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
            m_settings.fullscreen = false;
            break;


        default:
            break;
    }

    if (m_screen == Screen::Editor) {
        m_editor.handleEvent(event);
    } else if (m_screen == Screen::HighScores && event.type == SDL_EVENT_KEY_DOWN) {
        m_highScoreScreen.handleKey(event.key);
    }

    return true;
}

bool App::frame() {
    m_input.update();
    MenuInput menuInput = m_input.takeMenuInput();
    const MenuInput joystickInput = m_input.takeJoystickMenuInput();
    if (m_screen == Screen::Cracktro) {
        cracktroFrame();
        return true;  // the key that ended it is used up: it doesn't also pick a menu item
    }
    if (m_screen == Screen::HighScores && m_highScoreScreen.entering()) {
        menuInput = {};  // the keyboard types
    }
    const Screen screenBefore = m_screen;
    const int cursorBefore = m_menu.cursor();
    const int helpPageBefore = m_help.page();

    bool running = true;
    switch (m_screen) {
        case Screen::MainMenu:
            running = updateMainMenu(menuInput);
            break;
        case Screen::CharacterSelect:
            updateCharacterSelect(menuInput);
            break;
        case Screen::PackSelect:
            updatePackSelect(menuInput);
            break;
        case Screen::LevelSelect:
            updateLevelSelect(menuInput);
            break;
        case Screen::Options:
            updateOptions(menuInput);
            break;
        case Screen::Help:
            updateHelp(menuInput);
            break;
        case Screen::EditorPacks:
            updateEditorPacks(menuInput);
            break;
        case Screen::EditorSelect:
            updateEditorSelect(menuInput);
            break;
        case Screen::Editor:
            running = updateEditor(menuInput);
            break;
        case Screen::Playing:
            updatePlaying(menuInput);
            break;
        case Screen::Paused:
            updatePaused(menuInput);
            break;
        case Screen::HighScores:
            updateHighScores(menuInput, joystickInput);
            break;
        case Screen::Cracktro:
            break;  // handled above
    }
    playMenuSound(screenBefore, cursorBefore, menuInput);
    if (!menuInput.back && !menuInput.select && m_help.page() != helpPageBefore) {
        m_sounds.play(Sound::MenuMove);
    }

    // The buddies under the menus carry on from one menu to the next, and start over
    // (at home) after a game.
    const bool onMenu = m_screen == Screen::MainMenu || m_screen == Screen::CharacterSelect ||
                        m_screen == Screen::PackSelect || m_screen == Screen::LevelSelect ||
                        m_screen == Screen::Options || m_screen == Screen::Help ||
                        m_screen == Screen::EditorSelect || m_screen == Screen::EditorPacks ||
                        (m_screen == Screen::HighScores && !m_scoresAfterWin);
    if (onMenu && !m_stageOn) {
        m_stage.reset(SDL_GetTicks());
    }
    if (onMenu) {
        m_stage.update(SDL_GetTicks());
    }
    m_stageOn = onMenu;

    m_video.beginFrame();

    switch (m_screen) {
        case Screen::MainMenu:
            renderMainMenu();
            break;
        case Screen::CharacterSelect:
            renderCharacterSelect();
            break;
        case Screen::PackSelect:
        case Screen::EditorPacks:
            renderPackSelect();
            break;
        case Screen::LevelSelect:
            renderLevelSelect();
            break;
        case Screen::Options:
            renderOptions();
            break;
        case Screen::Help:
            renderHelp();
            break;
        case Screen::EditorSelect:
            renderEditorSelect();
            break;
        case Screen::Editor:
            m_editor.render(m_video.renderer(), m_tileset, m_animSheet);
            break;
        case Screen::Playing: {
            const Uint64 tickLength = SDL_GetPerformanceFrequency() / kTicksPerSecond;
            m_play.updateCamera(SDL_min(1.0f, static_cast<float>(m_accumulator) / static_cast<float>(tickLength)));
            renderPlaying();
            break;
        }
        case Screen::Paused:
            renderPaused();
            break;
        case Screen::HighScores:
            renderHighScores();
            break;
        case Screen::Cracktro:
            break;  // drawn by cracktroFrame
    }

    m_video.endFrame();
    return running;
}

void App::cracktroFrame() {
    SDL_Renderer* renderer = m_video.renderer();
    m_video.beginFrame();
    if (m_cracktroSkipped) {
        m_audio.stopLoop(kDiskDriveSlot);
        m_cracktro.destroy();
        openMainMenu(kMainOnePlayer);  // its music takes over from the tune at once
    } else {
        const uint64_t ms = SDL_GetTicks();
        if (!m_cracktroMusic && m_cracktro.musicDue(ms)) {
            m_audio.stopLoop(kDiskDriveSlot);
            m_audio.playMusic(kCracktroMusic);
            m_cracktroMusic = true;
        }
        m_cracktro.render(renderer, ms, m_animSheet);
    }
    m_video.endFrame();
}

// ---------------------------------------------------------------------------
// Screen changes
// ---------------------------------------------------------------------------

void App::openMainMenu(int cursor) {
    m_screen = Screen::MainMenu;
    m_menu.open(kNumMainItems, cursor);
    m_audio.playMusic(kMenuMusic);
}

void App::openCharacterSelect() {
    m_screen = Screen::CharacterSelect;
    m_menu.open(kNumCharItems, m_character == kTilda ? kCharTilda : kCharFranka);
}

// The packs plus a BACK item at the end, the cursor on the pack played last. Packs
// without a level are greyed out.
void App::openPackSelect() {
    m_screen = Screen::PackSelect;
    m_play.stopSounds();
    m_packs = findPacks(m_levelFolder.c_str());
    if (const PackEntry mine = myLevelsPack(); mine.levelCount > 0) {
        m_packs.push_back(mine);
    }

    const int count = SDL_min(static_cast<int>(m_packs.size()), Menu::kMaxItems - 1);
    m_menu.open(count + 1, SDL_min(m_packIndex, count));
    for (int i = 0; i < count; i++) {
        m_menu.setEnabled(i, m_packs[i].levelCount > 0);
    }
    m_audio.playMusic(kMenuMusic, kMusicFadeInMs);
}

// Back where the players were chosen.
void App::backFromPackSelect() {
    if (m_playerCount == 1) {
        openCharacterSelect();
    } else {
        openMainMenu(kMainTwoPlayers);
    }
}

// The chosen pack's level list plus a BACK item at the end, to its own music. Levels
// that don't load are greyed out.
void App::openLevelSelect(int cursor) {
    if (m_packIndex >= static_cast<int>(m_packs.size())) {
        openPackSelect();  // the pack is gone
        return;
    }
    m_screen = Screen::LevelSelect;
    m_play.stopSounds();
    m_levels = findLevels(m_packs[m_packIndex].folder.c_str());

    const int count = SDL_min(static_cast<int>(m_levels.size()), Menu::kMaxItems - 1);
    m_menu.open(count + 1, SDL_min(cursor, count));
    for (int i = 0; i < count; i++) {
        m_menu.setEnabled(i, m_levels[i].playable);
    }
    m_audio.playMusic(packMusic(m_packs[m_packIndex].folderName).c_str(), kMusicFadeInMs);
}

void App::openOptions() {
    m_screen = Screen::Options;
    m_menu.open(kNumOptItems, kOptFullscreen);
    m_menu.setAdjustable(kOptFullscreen, true);
    m_menu.setAdjustable(kOptMusic, true);
    m_menu.setAdjustable(kOptSound, true);
    m_menu.setAdjustable(kOptLanguage, true);
}

void App::openHelp() {
    m_screen = Screen::Help;
    m_help.open();
}

// Which pack to edit: the game's, or the player's own levels.
void App::openEditorPacks() {
    m_screen = Screen::EditorPacks;
    m_packs = findPacks(m_levelFolder.c_str());
    m_packs.resize(SDL_min(m_packs.size(), static_cast<size_t>(Menu::kMaxItems - 2)));
    m_packs.push_back(myLevelsPack());
    int cursor = 0;
    for (int i = 0; i < static_cast<int>(m_packs.size()); i++) {
        if (m_packs[i].folder == m_editorPack.folder) {
            cursor = i;
        }
    }
    m_menu.open(static_cast<int>(m_packs.size()) + 1, cursor);
    m_audio.playMusic(kMenuMusic, kMusicFadeInMs);
}

// The pack's levels, under a NEW LEVEL item and above BACK. Unfinished ones can be
// opened too, just not those that can't be read.
void App::openEditorSelect(int cursor) {
    m_screen = Screen::EditorSelect;
    SDL_CreateDirectory(m_editorPack.folder.c_str());
    m_levels = findLevels(m_editorPack.folder.c_str());

    const int count = SDL_min(static_cast<int>(m_levels.size()), Menu::kMaxItems - 2);
    m_levels.resize(count);
    m_menu.open(count + 2, SDL_min(cursor, count + 1));
    for (int i = 0; i < count; i++) {
        m_menu.setEnabled(i + 1, m_levels[i].readable);
    }
    m_audio.playMusic(kMenuMusic, kMusicFadeInMs);
}

void App::startPlaytest(int playerCount) {
    m_playtest = true;
    m_playerCount = playerCount;
    m_play.start(m_editor.level(), playerCount, m_character);
    m_accumulator = 0;
    resumePlaying();
}

void App::leaveLevel(int cursor) {
    if (!m_playtest) {
        openLevelSelect(cursor);
        return;
    }
    m_play.stopSounds();
    m_screen = Screen::Editor;
    m_editor.resume();
}

void App::startLevel(int index) {
    // Load the file again rather than trusting the list: it may have been edited since.
    const LevelEntry& entry = m_levels[index];
    Level level;
    LevelError error;
    if (!loadLevelFile(entry.path.c_str(), level, error)) {
        m_message = entry.fileName + ": " + error.message;
        return;
    }
    const std::vector<LevelProblem> problems = validateLevel(level);
    if (!problems.empty()) {
        m_message = entry.fileName + ": " + problems[0].message;
        return;
    }

    m_message.clear();
    m_levelIndex = index;
    m_playtest = false;
    m_play.start(level, m_playerCount, m_character);
    m_audio.playMusic(packMusic(m_packs[m_packIndex].folderName).c_str(), kMusicFadeInMs);
    m_accumulator = 0;
    if (m_play.hint().empty()) {
        resumePlaying();
    } else {
        // The cave waits until the hint is read.
        openPause();
        m_hintOpen = true;
        m_starting = true;
        m_play.hideName();
    }
}

void App::openHighScores(int level, bool afterWin) {
    m_screen = Screen::HighScores;
    m_play.stopSounds();
    m_scoresAfterWin = afterWin;
    if (afterWin) {
        m_play.closeEndBox();
    }
    m_scorePages.clear();
    m_levelIndex = level;
    m_highScoreScreen.open(m_levels[level].label,
                           m_highScores.find(m_packs[m_packIndex].folderName, m_levels[level].fileName),
                           afterWin ? m_newPlace : -1);
}

// A page for every level that can be played, pack by pack. It opens at the level played
// last, or else at the first one with a score.
void App::openAllHighScores() {
    std::vector<PackEntry> packs = findPacks(m_levelFolder.c_str());
    if (const PackEntry mine = myLevelsPack(); mine.levelCount > 0) {
        packs.push_back(mine);
    }
    m_scorePages.clear();
    int last = -1;
    int scored = -1;
    for (const PackEntry& pack : packs) {
        const std::vector<LevelEntry> levels = findLevels(pack.folder.c_str());
        for (int i = 0; i < static_cast<int>(levels.size()); i++) {
            const int page = static_cast<int>(m_scorePages.size());
            if (!levels[i].playable) {
                continue;
            }
            if (pack.folder == m_lastPack && i == m_levelIndex) {
                last = page;
            }
            if (scored < 0 && !m_highScores.find(pack.folderName, levels[i].fileName).empty()) {
                scored = page;
            }
            m_scorePages.push_back({pack.folderName, pack.name, levels[i].fileName,
                                    std::to_string(i + 1) + "/" + std::to_string(levels.size()) + "  " +
                                        levels[i].label});
        }
    }
    if (m_scorePages.empty()) {
        return;
    }
    m_screen = Screen::HighScores;
    m_scoresAfterWin = false;
    m_scorePage = last >= 0 ? last : SDL_max(scored, 0);
    showScorePage();
}

void App::showScorePage() {
    const ScorePage& page = m_scorePages[m_scorePage];
    m_highScoreScreen.openPage(page.packName, page.title, m_highScores.find(page.packFolder, page.file));
}

// Left and right turn the pages, up and down go to the first level of the pack before or
// after; both go round and round.
void App::browseHighScores(const MenuInput& input) {
    if (input.back || input.select) {
        m_scorePages.clear();
        openMainMenu(kMainHighScores);
        return;
    }
    const int count = static_cast<int>(m_scorePages.size());
    const auto packAt = [&](int page) -> const std::string& { return m_scorePages[(page + count) % count].packFolder; };
    const int before = m_scorePage;
    int page = m_scorePage;
    if (input.left || input.right) {
        page += input.right ? 1 : -1;
    } else if (input.down) {
        while (page < count && packAt(page) == packAt(before)) {
            page++;
        }
    } else if (input.up) {
        while (page > 0 && packAt(page - 1) == packAt(before)) {
            page--;  // to its own first level
        }
        page = (page - 1 + count) % count;
        while (page > 0 && packAt(page - 1) == packAt(page)) {
            page--;
        }
    }
    m_scorePage = (page + count) % count;
    if (m_scorePage != before) {
        showScorePage();
        m_sounds.play(Sound::MenuMove);
    }
}

// The pause menu, over the level standing still. Restarting gets a trapped buddy out.
void App::openPause() {
    m_screen = Screen::Paused;
    m_play.stopSounds();
    m_pauseItems.clear();
    m_pauseItems.push_back({PauseAction::Resume, tr(Str::Resume)});
    if (!m_play.hint().empty()) {
        m_pauseItems.push_back({PauseAction::Hint, tr(Str::Hint)});
    }
    m_pauseItems.push_back({PauseAction::Help, tr(Str::Help)});
    m_pauseItems.push_back({PauseAction::Restart, tr(Str::Restart)});
    m_pauseItems.push_back({PauseAction::LevelSelect, tr(m_playtest ? Str::BackToEditor : Str::ToLevelSelect)});

    const bool canResume = !m_play.decided();
    m_menu.open(static_cast<int>(m_pauseItems.size()), canResume ? 0 : 1);
    m_menu.setEnabled(0, canResume);
    m_hintOpen = false;
    m_starting = false;
    m_helpOpen = false;
}

void App::resumePlaying() {
    m_screen = Screen::Playing;

    // Presses from menu navigation are still queued for the next tick; without this
    // the buddies would take a step on their own as soon as the level starts.
    for (int player = 0; player < kMaxPlayers; player++) {
        m_input.takeTickInput(player);
    }

    // Time spent in the menus doesn't count, so it doesn't turn into a burst of ticks.
    // What's left of the current tick carries on, so nothing jumps after a pause.
    m_previousCounter = SDL_GetPerformanceCounter();
}

// The menus' clicks and chimes, from what the input did: pausing and resuming
// whoosh, going back and choosing chime, moving (or changing a setting) clicks.
void App::playMenuSound(Screen before, int cursorBefore, const MenuInput& input) {
    const int cursor = m_menu.cursor();
    const bool resumed = before == Screen::Paused && m_screen == Screen::Playing &&
                         (input.back || (cursor >= 0 && cursor < static_cast<int>(m_pauseItems.size()) &&
                                         m_pauseItems[cursor].action == PauseAction::Resume));
    const bool pausing = (before == Screen::Playing && m_screen == Screen::Paused) || resumed;
    if (pausing) {
        m_sounds.play(Sound::Pause);
    } else if (before == Screen::Playing || before == Screen::Editor) {
        // In a level the buttons belong to the buddies; the editor has its own sounds.
    } else if (input.back) {
        m_sounds.play(Sound::MenuBack);
    } else if (input.select) {
        m_sounds.play(Sound::MenuSelect);
    } else if (m_screen == before && cursor != cursorBefore) {
        m_sounds.play(Sound::MenuMove);
    } else if (before == Screen::Options && (input.left || input.right) && cursor != kOptBack) {
        m_sounds.play(Sound::MenuMove);
    }
}

// ---------------------------------------------------------------------------
// Per-screen updates
// ---------------------------------------------------------------------------

bool App::updateMainMenu(const MenuInput& input) {
    m_menu.navigate(input);

    // Back on the main menu first moves to Quit, so a stray Esc can't end the game.
    if (input.back) {
        if (m_menu.cursor() == kMainQuit) {
            return false;
        }
        m_menu.setCursor(kMainQuit);
        return true;
    }

    if (!input.select) {
        return true;
    }

    switch (m_menu.cursor()) {
        case kMainOnePlayer:
            openCharacterSelect();
            break;
        case kMainTwoPlayers:
            m_playerCount = 2;
            openPackSelect();
            break;
        case kMainHighScores:
            openAllHighScores();
            break;
        case kMainEditor:
            m_message.clear();
            m_packIndex = 0;  // the list of packs may differ from the one for playing
            if (m_editPacks) {
                openEditorPacks();
            } else {
                m_editorPack = myLevelsPack();
                openEditorSelect(0);
            }
            break;
        case kMainOptions:
            openOptions();
            break;
        case kMainHelp:
            openHelp();
            break;
        case kMainQuit:
            return false;
        default:
            break;
    }
    return true;
}

void App::updateCharacterSelect(const MenuInput& input) {
    m_menu.navigate(input);

    if (input.back || (input.select && m_menu.cursor() == kCharBack)) {
        openMainMenu(kMainOnePlayer);
    } else if (input.select) {
        m_playerCount = 1;
        m_character = m_menu.cursor() == kCharTilda ? kTilda : kFranka;
        openPackSelect();
    }
}

void App::updatePackSelect(const MenuInput& input) {
    m_menu.navigate(input);

    const bool onBack = m_menu.cursor() == static_cast<int>(m_packs.size());
    if (input.back || (input.select && onBack)) {
        backFromPackSelect();
    } else if (input.select) {
        m_packIndex = m_menu.cursor();
        m_message.clear();
        openLevelSelect(m_levelIndex);
        const std::string folder = m_packs[m_packIndex].folder;
        if (m_screen == Screen::LevelSelect && folder != m_lastPack) {
            // Another pack: go to the first cave that's still to be finished.
            m_lastPack = folder;
            m_levelIndex = firstUnfinished();
            m_menu.setCursor(m_levelIndex);
        }
    }
}

void App::updateLevelSelect(const MenuInput& input) {
    m_menu.navigate(input);

    const bool onBack = m_menu.cursor() == static_cast<int>(m_levels.size());
    if (input.back || (input.select && onBack)) {
        m_message.clear();
        openPackSelect();
    } else if (input.select) {
        startLevel(m_menu.cursor());
    } else if (input.right && !onBack) {
        openHighScores(m_menu.cursor(), false);
        m_sounds.play(Sound::MenuSelect);
    }
}

void App::updateOptions(const MenuInput& input) {
    m_menu.navigate(input);

    if (input.back || (input.select && m_menu.cursor() == kOptBack)) {
        saveSettings(m_settings);
        openMainMenu(kMainOptions);
        return;
    }

    switch (m_menu.cursor()) {
        case kOptFullscreen:
            if (input.select || input.left || input.right) {
                setFullscreen(!m_video.isFullscreen());
            }
            break;
        case kOptMusic:
            m_settings.musicVolume = stepVolume(m_settings.musicVolume, input);
            m_audio.setMusicVolume(m_settings.musicVolume);
            break;
        case kOptSound:
            m_settings.soundVolume = stepVolume(m_settings.soundVolume, input);
            m_audio.setSoundVolume(m_settings.soundVolume);
            break;
        case kOptLanguage:
            if (input.select || input.left || input.right) {
                m_settings.language = nextLanguage(m_settings.language);
                setLanguage(m_settings.language);
            }
            break;
        default:
            break;
    }
}

void App::updateHelp(const MenuInput& input) {
    if (!m_help.update(input)) {
        openMainMenu(kMainHelp);
    }
}

void App::updateEditorPacks(const MenuInput& input) {
    m_menu.navigate(input);
    const int pack = m_menu.cursor();
    if (input.back || (input.select && pack == static_cast<int>(m_packs.size()))) {
        openMainMenu(kMainEditor);
    } else if (input.select) {
        m_editorPack = m_packs[pack];
        openEditorSelect(0);
    }
}

void App::updateEditorSelect(const MenuInput& input) {
    m_menu.navigate(input);

    const int level = m_menu.cursor() - 1;  // after NEW LEVEL
    const bool onBack = level == static_cast<int>(m_levels.size());
    if (input.back || (input.select && onBack)) {
        m_message.clear();
        if (m_editPacks) {
            openEditorPacks();
        } else {
            openMainMenu(kMainEditor);
        }
    } else if (input.select) {
        m_message.clear();
        if (level < 0) {
            m_editor.create(m_editorPack.folder);
        } else if (!m_editor.open(m_levels[level].path, m_message)) {
            return;
        }
        m_screen = Screen::Editor;
        m_audio.playMusic(packMusic(m_editorPack.folderName).c_str(), kMusicFadeInMs);
    }
}

// False when the game should quit.
bool App::updateEditor(const MenuInput& input) {
    switch (m_editor.update(input, m_input.menuHeld())) {
        case Editor::Request::None:
            break;
        case Editor::Request::PlayOne:
            startPlaytest(1);
            break;
        case Editor::Request::PlayTwo:
            startPlaytest(2);
            break;
        case Editor::Request::Leave:
            openEditorSelect(0);
            for (int i = 0; i < static_cast<int>(m_levels.size()); i++) {
                if (m_levels[i].path == m_editor.path()) {
                    m_menu.setCursor(i + 1);
                }
            }
            break;
        case Editor::Request::Quit:
            return false;
    }
    return true;
}

void App::updatePaused(const MenuInput& input) {
    if (m_hintOpen) {
        if (input.back || input.select) {
            m_hintOpen = false;
            if (m_starting) {
                resumePlaying();
            }  // or else back to the pause menu
        }
        return;
    }
    if (m_helpOpen) {
        m_helpOpen = m_help.update(input);
        return;
    }
    m_menu.navigate(input);
    if (input.back) {
        resumePlaying();
        return;
    }
    if (!input.select) {
        return;
    }
    const PauseItem item = m_pauseItems[m_menu.cursor()];
    switch (item.action) {
        case PauseAction::Resume:
            resumePlaying();
            break;
        case PauseAction::Hint:
            m_hintOpen = true;
            break;
        case PauseAction::Help:
            m_help.open();
            m_helpOpen = true;
            break;
        case PauseAction::Restart:
            m_play.restart();
            m_accumulator = 0;
            resumePlaying();
            break;
        case PauseAction::LevelSelect:
            leaveLevel(m_levelIndex);
            break;
    }
}

void App::updatePlaying(const MenuInput& input) {
    // Once the level is decided there's nothing to pause: from the box that says
    // so, Esc goes back to the caves (to the next one after a win).
    if (input.back && !m_play.decided()) {
        openPause();
        return;
    }
    if (input.back && m_play.endBoxShown()) {
        if (m_play.won() && !m_playtest) {
            openHighScores(m_levelIndex, true);
        } else {
            leaveLevel(m_levelIndex);
        }
        return;
    }

    const Uint64 frequency = SDL_GetPerformanceFrequency();
    const Uint64 tickLength = frequency / kTicksPerSecond;
    const Uint64 now = SDL_GetPerformanceCounter();
    m_accumulator += SDL_min(now - m_previousCounter, frequency * kMaxFrameMs / 1000);
    m_previousCounter = now;

    while (m_accumulator >= tickLength) {
        PlayerInput tickInputs[kMaxPlayers];
        for (int player = 0; player < kMaxPlayers; player++) {
            tickInputs[player] = m_input.takeTickInput(player);
        }

        // A solo player can use either keyboard layout or either joystick.
        if (m_playerCount == 1) {
            tickInputs[0] |= tickInputs[1];
        }
        const PlayScreen::Outcome outcome = m_play.tick(tickInputs);
        m_accumulator -= tickLength;
        if (outcome == PlayScreen::Outcome::Completed) {
            if (m_playtest && m_editPacks) {
                m_editor.offerSolution(m_play.recording());
            }
            saveRecording();
            saveHighScore();
        } else if (outcome == PlayScreen::Outcome::Continue) {
            if (m_playtest) {
                leaveLevel(m_levelIndex);
            } else {
                openHighScores(m_levelIndex, true);
            }
            return;
        }
    }
}

void App::saveRecording() const {
    const std::vector<PlayerInput> ticks = m_play.recording();
    if (ticks.empty() || m_playtest) {
        return;
    }

    char folder[512];
    snprintf(folder, sizeof(folder), "%s%s", SDL_GetBasePath(), kRecordingFolder);
    if (!SDL_CreateDirectory(folder)) {
        SDL_Log("Cannot create '%s': %s", folder, SDL_GetError());
        return;
    }

    const std::string path = std::string(folder) + "/" + solutionPathFor(m_levels[m_levelIndex].fileName);
    FILE* file = fopen(path.c_str(), "wb");
    if (!file) {
        SDL_Log("Cannot write '%s'", path.c_str());
        return;
    }
    const std::string text = formatSolution(ticks);
    fwrite(text.data(), 1, text.size(), file);
    fclose(file);
    SDL_Log("Saved the solution to '%s'", path.c_str());
}

void App::saveHighScore() {
    m_newPlace = -1;
    if (m_playtest) {
        return;
    }
    m_newPlace = m_highScores.add(m_packs[m_packIndex].folderName, m_levels[m_levelIndex].fileName,
                                  {m_play.gems(), m_play.endTick(), kFirstName});
    if (m_newPlace >= 0) {
        writeHighScores();
    }
}

void App::writeHighScores() const {
    if (m_highScoresReadable && !m_highScores.save(std::string(SDL_GetBasePath()) + kHighScoreFile)) {
        SDL_Log("Cannot write '%s'; highscores will not be kept", kHighScoreFile);
    }
}

void App::updateHighScores(const MenuInput& input, const MenuInput& joystick) {
    if (!m_scorePages.empty()) {
        browseHighScores(input);
        return;
    }
    switch (m_highScoreScreen.update(input, joystick)) {
        case HighScoreScreen::Result::Nothing:
            break;
        case HighScoreScreen::Result::Changed:
            m_sounds.play(Sound::MenuMove);
            break;
        case HighScoreScreen::Result::Named:
            m_sounds.play(Sound::MenuSelect);
            m_highScores.rename(m_packs[m_packIndex].folderName, m_levels[m_levelIndex].fileName, m_newPlace,
                                m_highScoreScreen.name());
            writeHighScores();
            break;
        case HighScoreScreen::Result::Closed:
            // After a win, the cursor goes on to the next level.
            openLevelSelect(m_scoresAfterWin ? m_levelIndex + 1 : m_levelIndex);
            break;
    }
}

int App::firstUnfinished() const {
    for (int i = 0; i < static_cast<int>(m_levels.size()); i++) {
        if (m_menu.isEnabled(i) && m_highScores.find(m_packs[m_packIndex].folderName, m_levels[i].fileName).empty()) {
            return i;
        }
    }
    return m_menu.isEnabled(0) ? 0 : m_menu.cursor();
}

void App::setFullscreen(bool fullscreen) {
    m_video.setFullscreen(fullscreen);
    m_settings.fullscreen = fullscreen;
}

// ---------------------------------------------------------------------------
// Menu rendering
// ---------------------------------------------------------------------------

// Shared by all menu screens: title, the cave chamber (see menucave.h) with both
// buddies on its floor (see menustage.h), and a controls hint.
void App::renderMenuBackdrop(Str help, bool behindBox) const {
    SDL_Renderer* renderer = m_video.renderer();

    setDrawColor(renderer, kUiBackground);
    fillRect(renderer, 0, 0, kLogicalWidth, kLogicalHeight);
    drawMenuCave(renderer, m_tileset, m_animSheet, SDL_GetTicks());

    const float floorY = kLogicalHeight - kTileSize;

    m_stage.draw(renderer, m_tileset, m_playerSheet, m_enemySheet, m_animSheet, floorY);

    SDL_FRect title;
    if (m_titleLogo) {
        // The lettering, between the lanterns, centred on their flames' height.
        float w = 0.0f;
        float h = 0.0f;
        SDL_GetTextureSize(m_titleLogo, &w, &h);
        w /= 2.0f;
        h /= 2.0f;
        title = {(kLogicalWidth - w) / 2.0f, kTitleLogoMiddleY - h / 2.0f, w, h};
        SDL_RenderTexture(renderer, m_titleLogo, nullptr, &title);
        // The sparkles glint on the letters' edges, inside the picture's margin.
        title = {title.x + w * 0.02f, title.y + h * 0.18f, w * 0.96f, h * 0.66f};
    } else {
        drawTextShadowed(renderer, kLogicalWidth / 2.0f, kTitleY, "BOULDER BUDDIES", kUiHighlight, kTitleScale,
                         Align::Center);
        // The capitals fill about the middle three quarters of the line.
        const float titleWidth = textWidth("BOULDER BUDDIES", kTitleScale);
        const float lineHeight = static_cast<float>(kGlyphSize * kTitleScale);
        title = {(kLogicalWidth - titleWidth) / 2.0f, kTitleY + lineHeight * 0.1f, titleWidth, lineHeight * 0.78f};
    }
    drawTitleSparkles(renderer, m_animSheet, title, SDL_GetTicks());
    if (behindBox) {
        return;  // small text would only show through it
    }
    drawText(renderer, kLogicalWidth / 2.0f, kSubtitleY, tr(Str::Subtitle), kUiDim, 1, Align::Center);
    drawText(renderer, kLogicalWidth / 2.0f, kHintY, tr(help), kUiDim, 1, Align::Center);
}

void App::renderMainMenu() const {
    renderMenuBackdrop();

    const char* const labels[kNumMainItems] = {
        tr(Str::OnePlayer), tr(Str::TwoPlayers), tr(Str::HighScores), tr(Str::LevelEditor),
        tr(Str::Options),   tr(Str::Help),       tr(Str::Quit)};
    m_menu.draw(m_video.renderer(), labels, kMainMenuTop);
}

void App::renderCharacterSelect() const {
    renderMenuBackdrop();
    SDL_Renderer* renderer = m_video.renderer();

    drawTextShadowed(renderer, kLogicalWidth / 2.0f, kHeadingY, tr(Str::WhoGoes), kUiText, 1, Align::Center);

    const char* const labels[kNumCharItems] = {"FRANKA", "TILDA", tr(Str::Back)};
    m_menu.draw(renderer, labels, kMenuTop);
}

void App::renderPackSelect() const {
    renderMenuBackdrop();
    SDL_Renderer* renderer = m_video.renderer();

    drawTextShadowed(renderer, kLogicalWidth / 2.0f, kHeadingY, tr(Str::ChoosePack), kUiText, 1, Align::Center);

    std::vector<const char*> labels;
    for (const PackEntry& pack : m_packs) {
        labels.push_back(pack.name.c_str());
    }
    labels.push_back(tr(m_packs.empty() ? Str::NoPacks : Str::Back));
    m_menu.draw(renderer, labels.data(), kMenuTop, kLevelLinesVisible);
}

void App::renderLevelSelect() const {
    const bool onLevel = m_menu.cursor() < static_cast<int>(m_levels.size());
    renderMenuBackdrop(onLevel ? Str::LevelListHelp : Str::MenuHelp);
    SDL_Renderer* renderer = m_video.renderer();

    // The pack's name as the heading: the cursor came from there.
    drawTextShadowed(renderer, kLogicalWidth / 2.0f, kHeadingY, m_packs[m_packIndex].name.c_str(), kUiText, 1,
                     Align::Center);

    std::vector<const char*> labels;
    for (const LevelEntry& entry : m_levels) {
        labels.push_back(entry.label.c_str());
    }
    labels.push_back(tr(m_levels.empty() ? Str::NoLevels : Str::Back));
    m_menu.draw(renderer, labels.data(), kMenuTop, kLevelLinesVisible);

    if (!m_message.empty()) {
        // Long messages are cut at the screen edge; the full text is in levelcheck's output.
        char line[kLogicalWidth / kGlyphSize + 1];
        snprintf(line, sizeof(line), "%s", m_message.c_str());
        drawText(renderer, kLogicalWidth / 2.0f, kMessageY, line, kUiError, 1, Align::Center);
    }
}

void App::renderEditorSelect() const {
    renderMenuBackdrop();
    SDL_Renderer* renderer = m_video.renderer();

    drawTextShadowed(renderer, kLogicalWidth / 2.0f, kHeadingY,
                     m_editPacks ? m_editorPack.name.c_str() : tr(Str::LevelEditor), kUiText, 1, Align::Center);

    std::vector<const char*> labels;
    labels.push_back(tr(Str::EditorNew));
    for (const LevelEntry& entry : m_levels) {
        labels.push_back(entry.label.c_str());
    }
    labels.push_back(tr(Str::Back));
    m_menu.draw(renderer, labels.data(), kMenuTop, kLevelLinesVisible);

    if (!m_message.empty()) {
        drawText(renderer, kLogicalWidth / 2.0f, kMessageY, m_message.c_str(), kUiError, 1, Align::Center);
    }
}

void App::renderPlaying() const {
    const Uint64 tickLength = SDL_GetPerformanceFrequency() / kTicksPerSecond;
    const float alpha = SDL_min(1.0f, static_cast<float>(m_accumulator) / static_cast<float>(tickLength));
    m_play.render(m_video.renderer(), m_tileset, m_playerSheet, m_enemySheet, m_animSheet, alpha);
}

void App::renderPaused() const {
    renderPlaying();  // standing still: the clock doesn't run while paused
    SDL_Renderer* renderer = m_video.renderer();

    SDL_BlendMode blend = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &blend);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, kUiBackground.r, kUiBackground.g, kUiBackground.b, m_starting ? kStartDim : kPauseDim);
    const SDL_FRect all = {0, 0, kLogicalWidth, kLogicalHeight};
    SDL_RenderFillRect(renderer, &all);
    SDL_SetRenderDrawBlendMode(renderer, blend);

    if (m_helpOpen) {
        m_help.render(renderer, m_tileset, m_enemySheet, m_animSheet);
        return;
    }

    if (m_hintOpen) {
        renderHint();
        return;
    }

    std::vector<const char*> labels;
    float widest = textWidth(tr(Str::Paused));
    for (const PauseItem& item : m_pauseItems) {
        labels.push_back(item.label.c_str());
        widest = SDL_max(widest, textWidth(item.label.c_str()));
    }
    const float width = widest + kPausePadding;
    const float top = kHeadingY - kPauseAbove;
    const float bottom = kMenuTop + static_cast<float>(labels.size()) * Menu::kLineHeight + kPauseBelow;
    drawPanel(renderer, (kLogicalWidth - width) / 2.0f, top, width, bottom - top);

    drawTextShadowed(renderer, kLogicalWidth / 2.0f, kHeadingY, tr(Str::Paused), kUiText, 1, Align::Center);
    m_menu.draw(renderer, labels.data(), kMenuTop);
}

// The level's hint in a box, under the level's name when it's about to start.
void App::renderHint() const {
    SDL_Renderer* renderer = m_video.renderer();
    const std::vector<std::string> hint = wrapText(m_play.hint().c_str(), kPauseHintWidth);
    const float width = kPauseHintWidth + kPausePadding;
    const float up = m_starting ? kStartHintUp : 0;
    const float top = kHeadingY - kPauseAbove - up;
    const float textBottom = kMenuTop - up + static_cast<float>(hint.size()) * kPauseHintLineHeight;
    const float helpY = textBottom + kPauseHintLineHeight / 2;
    const float bottom = (m_starting ? helpY + kPauseHintLineHeight : textBottom) + kPauseBelow;
    drawPanel(renderer, (kLogicalWidth - width) / 2.0f, top, width, bottom - top);
    drawTextShadowed(renderer, kLogicalWidth / 2.0f, kHeadingY - up, m_starting ? m_play.name().c_str() : tr(Str::Hint),
                     m_starting ? kUiHighlight : kUiText, 1, Align::Center);
    float y = kMenuTop - up;
    for (const std::string& line : hint) {
        drawText(renderer, kLogicalWidth / 2.0f, y, line.c_str(), kUiText, 1, Align::Center);
        y += kPauseHintLineHeight;
    }
    if (m_starting) {
        drawText(renderer, kLogicalWidth / 2.0f, helpY, tr(Str::StartHelp), kUiDim, 1, Align::Center);
    }
}

void App::renderHighScores() const {
    if (m_scoresAfterWin) {
        renderPlaying();  // standing still
    } else {
        renderMenuBackdrop(Str::MenuHelp, true);
    }
    m_highScoreScreen.render(m_video.renderer());
}

void App::renderOptions() const {
    renderMenuBackdrop();
    SDL_Renderer* renderer = m_video.renderer();

    drawTextShadowed(renderer, kLogicalWidth / 2.0f, kHeadingY, tr(Str::Options), kUiText, 1, Align::Center);

    char fullscreen[32];
    char music[32];
    char sound[32];
    char languageLabel[32];
    snprintf(fullscreen, sizeof(fullscreen), "%s: %s", tr(Str::Fullscreen),
             tr(m_video.isFullscreen() ? Str::On : Str::Off));
    snprintf(music, sizeof(music), "%s: %d%%", tr(Str::Music), m_settings.musicVolume);
    snprintf(sound, sizeof(sound), "%s: %d%%", tr(Str::Sound), m_settings.soundVolume);
    snprintf(languageLabel, sizeof(languageLabel), "%s: %s", tr(Str::Language), tr(Str::LanguageName));

    const char* const labels[kNumOptItems] = {fullscreen, music, sound, languageLabel, tr(Str::Back)};
    m_menu.draw(renderer, labels, kMenuTop);
}

void App::renderHelp() const {
    renderMenuBackdrop(Str::MenuHelp, true);
    m_help.render(m_video.renderer(), m_tileset, m_enemySheet, m_animSheet);
}
