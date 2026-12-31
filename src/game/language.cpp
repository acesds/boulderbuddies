/*
 * language.cpp - The game's texts in every language it speaks.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "language.h"

#include <SDL3/SDL.h>
#include <iterator>

namespace {
    constexpr const char* kCodes[kNumLanguages] = {"en", "de"};

    struct Entry {
        Str id;
        const char* text[kNumLanguages];  // by Language
    };

    // In the order of Str. In the ...Format texts, the % fields must be the same in
    // every language.
    constexpr Entry kTexts[] = {
        {Str::Subtitle, {"a cave adventure for one or two", "ein Höhlenabenteuer, allein oder zu zweit"}},
        {Str::MenuHelp, {"Shift/Enter/Fire: OK   Esc: back", "Shift/Enter/Feuer: OK   Esc: zurück"}},
        {Str::OnePlayer, {"1 PLAYER", "1 SPIELER"}},
        {Str::TwoPlayers, {"2 PLAYERS", "2 SPIELER"}},
        {Str::LevelEditor, {"LEVEL EDITOR", "LEVEL-EDITOR"}},
        {Str::Options, {"OPTIONS", "OPTIONEN"}},
        {Str::Help, {"HELP", "HILFE"}},
        {Str::Quit, {"QUIT", "BEENDEN"}},
        {Str::Back, {"BACK", "ZURÜCK"}},
        {Str::WhoGoes, {"WHO GOES EXPLORING?", "WER GEHT AUF ENTDECKUNGSTOUR?"}},
        {Str::ChoosePack, {"CHOOSE A PACK", "WÄHLE EINE WELT"}},
        {Str::NoPacks, {"NO PACKS FOUND - BACK", "KEINE WELTEN GEFUNDEN - ZURÜCK"}},
        {Str::NoLevels, {"NO LEVELS FOUND - BACK", "KEINE LEVEL GEFUNDEN - ZURÜCK"}},
        {Str::Broken, {"(BROKEN)", "(KAPUTT)"}},
        {Str::Fullscreen, {"FULLSCREEN", "VOLLBILD"}},
        {Str::On, {"ON", "AN"}},
        {Str::Off, {"OFF", "AUS"}},
        {Str::Music, {"MUSIC", "MUSIK"}},
        {Str::Sound, {"SOUND", "SOUNDEFFEKTE"}},
        {Str::Language, {"LANGUAGE", "SPRACHE"}},
        {Str::LanguageName, {"ENGLISH", "DEUTSCH"}},
        {Str::Paused, {"PAUSED", "PAUSE"}},
        {Str::Resume, {"RESUME", "WEITERSPIELEN"}},
        {Str::Hint, {"HINT", "TIPP"}},
        {Str::Restart, {"RESTART LEVEL", "LEVEL NEU STARTEN"}},
        {Str::ToLevelSelect, {"BACK TO LEVEL SELECT", "ZURÜCK ZUR LEVELAUSWAHL"}},
        {Str::WellDone, {"WELL DONE!", "GUT GEMACHT!"}},
        {Str::TimeUp, {"TIME'S UP!", "DIE ZEIT IST UM!"}},
        {Str::Oops, {"OOPS!", "HOPPLA!"}},
        {Str::ResultFormat, {"Gems %d   Time %d:%02d", "Edelsteine %d   Zeit %d:%02d"}},
        {Str::BrowseScoresHelp,
         {"Left/right: level   Up/down: pack   Esc: back",
          "Links/rechts: Level   Auf/ab: Welt   Esc"}},
        {Str::StartHelp, {"Shift/Fire: start", "Shift/Feuer: los geht's"}},
        {Str::ContinueHelp, {"Shift/Fire: continue   Esc: back", "Shift/Feuer: weiter   Esc: zurück"}},
        {Str::TryAgainHelp, {"Shift/Fire: try again   Esc: back", "Shift/Feuer: noch mal   Esc: zurück"}},
        {Str::HighScores, {"HIGHSCORES", "HIGHSCORES"}},
        {Str::ScoreName, {"Name", "Name"}},
        {Str::ScoreGems, {"Gems", "Edelsteine"}},
        {Str::ScoreTime, {"Time", "Zeit"}},
        {Str::LevelListHelp,
         {"Shift/Enter/Fire: OK   Right: highscores   Esc: back",
          "Shift/Enter/Feuer: OK   Rechts: Highscores   Esc: zurück"}},
        {Str::NameHelp, {"Type or use the joystick   Enter/Fire: OK", "Tippen oder Joystick   Enter/Feuer: OK"}},
        {Str::HelpFooter,
         {"Left/right: turn the page   Fire: next   Esc: back",
          "Links/rechts: blättern   Feuer: weiter   Esc: zurück"}},
        {Str::HelpTreasure, {"TREASURE AND TOOLS", "SCHÄTZE UND WERKZEUG"}},
        {Str::HelpGround, {"GROUND AND WALLS", "BODEN UND WÄNDE"}},
        {Str::HelpDangers, {"STRANGE AND DANGEROUS", "SELTSAM UND GEFÄHRLICH"}},
        {Str::HelpMonsters, {"MONSTERS", "MONSTER"}},
        {Str::HelpDwarfs, {"THE DWARF KINGDOM", "DAS ZWERGENREICH"}},
        {Str::HelpEmerald,
         {"Collect these! Once you have enough, the exit opens.",
          "Sammle sie ein! Hast du genug, geht der Ausgang auf."}},
        {Str::HelpDiamond,
         {"Worth three emeralds, but a falling boulder smashes it.",
          "So viel wert wie drei Smaragde, aber ein fallender Felsbrocken zerschlägt ihn."}},
        {Str::HelpNut,
         {"Drop a boulder on it to crack it: there's an emerald inside.",
          "Lass einen Felsbrocken darauf fallen, um sie zu knacken: Darin steckt ein Smaragd."}},
        {Str::HelpDynamite,
         {"Tap Fire without a direction to light it where you stand. Then run!",
          "Tippe Feuer ohne Richtung, um es dort anzuzünden, wo du stehst. Dann lauf!"}},
        {Str::HelpKeysName, {"Keys and doors", "Schlüssel und Türen"}},
        {Str::HelpKeys,
         {"A key opens every door of its colour, as often as you like. Monsters can't get through doors.",
          "Ein Schlüssel öffnet alle Türen seiner Farbe, so oft du willst. Monster kommen nicht durch Türen."}},
        {Str::HelpExit,
         {"Closed until you have enough gems. Then it lights up: off you go!",
          "Er ist zu, bis du genug Edelsteine hast. Dann leuchtet er: nichts wie raus!"}},
        {Str::HelpDirt,
         {"Just walk to dig through it. It holds up whatever lies on top.",
          "Geh einfach hindurch, um zu graben. Sie hält fest, was darauf liegt."}},
        {Str::HelpBoulder,
         {"Falls when nothing holds it up, and rolls off round things. You can push it sideways. Don't stand below!",
          "Fällt, wenn ihn nichts hält, und rollt von runden Dingen herunter. Du kannst ihn zur Seite schieben. Bleib nicht darunter stehen!"}},
        {Str::HelpBedrock,
         {"Nothing gets through it, not even dynamite.",
          "Da kommt nichts durch, nicht einmal Dynamit."}},
        {Str::HelpBrickWall,
         {"You can't dig through it, but you can blow it up.",
          "Graben kannst du hier nicht, aber sprengen."}},
        {Str::HelpCrumbleWall,
         {"Now and then a boulder drops out of it. You can blow it up.",
          "Ab und zu fällt ein Felsbrocken heraus. Du kannst sie sprengen."}},
        {Str::HelpGhostWall,
         {"Invisible until you bump into it. You can blow it up.",
          "Unsichtbar, bis du dagegenläufst. Du kannst sie sprengen."}},
        {Str::HelpBomb,
         {"Explodes when it falls on something, or something falls on it. You can push it.",
          "Explodiert, wenn sie auf etwas fällt oder etwas auf sie. Du kannst sie schieben."}},
        {Str::HelpLava,
         {"Swallows everything that falls or walks into it: gems, monsters and you.",
          "Verschluckt alles, was hineinfällt oder hineinläuft: Edelsteine, Monster und dich."}},
        {Str::HelpQuicksand,
         {"Looks a bit like dirt, but you can't dig here. Boulders sink through it slowly, and some hide inside.",
          "Sieht fast aus wie Erde, aber graben kannst du hier nicht. Felsbrocken sinken langsam hindurch, und manche stecken schon darin."}},
        {Str::HelpPrismWall,
         {"Wakes up when something falls on it. For a while it turns boulders into emeralds, and emeralds into diamonds.",
          "Erwacht, wenn etwas darauf fällt. Eine Weile macht sie aus Felsbrocken Smaragde und aus Smaragden Diamanten."}},
        {Str::HelpMoss,
         {"It grows and grows. Shut it in and it turns into emeralds, but if it gets too big, it can turn into boulders.",
          "Es wächst und wächst. Schließ es ein, dann wird es zu Smaragden. Wird es zu groß, können Felsbrocken daraus werden."}},
        {Str::HelpDrop,
         {"Drips from the moss. Don't touch it! Where it lands, new moss grows.",
          "Tropft vom Moos. Nicht berühren! Wo er landet, wächst neues Moos."}},
        {Str::HelpTermite,
         {"Runs straight towards you, but slower than you. Lead it under a boulder or into lava. It explodes when it's hit.",
          "Läuft direkt auf dich zu, ist aber langsamer als du. Lock sie unter einen Felsbrocken oder in Lava. Wird sie getroffen, explodiert sie."}},
        {Str::HelpFlutter,
         {"Follows the walls, always with the wall on its left, and grabs you if you get too close. It explodes when it's hit.",
          "Fliegt an den Wänden entlang, immer mit der Wand links, und schnappt dich, wenn du zu nah kommst. Wird er getroffen, explodiert er."}},
        {Str::HelpGlimmerbug,
         {"Follows the walls too, but with the wall on its right. Drop a boulder on it, and it bursts into lots of gems!",
          "Läuft auch an den Wänden entlang, aber mit der Wand rechts. Triffst du ihn mit einem Felsbrocken, zerspringt er in viele Edelsteine!"}},
        {Str::HelpNibbler,
         {"Runs back and forth and eats your gems. Drop a boulder on it, and it leaves a surprise.",
          "Rennt hin und her und frisst dir die Edelsteine weg. Triffst du ihn mit einem Felsbrocken, hinterlässt er eine Überraschung."}},
        {Str::HelpLantern,
         {"Touch it to light it: termites, moths and beetles near it fly to the light, until it goes out.",
          "Berühre sie, und sie brennt eine Weile: Termiten, Falter und Käfer in der Nähe zieht es zum Licht."}},
        {Str::HelpStarOpal,
         {"Worth five emeralds, and nothing can smash it.",
          "So viel wert wie fünf Smaragde, und nichts kann ihn zerschlagen."}},
        {Str::HelpHardNut,
         {"It takes two knocks: from boulders, a blast or a dwarf's pickaxe. There's a star opal inside.",
          "Braucht zwei Schläge: von Felsbrocken, einer Explosion oder der Spitzhacke eines Zwergs. Darin steckt ein Sternopal."}},
        {Str::HelpDwarf,
         {"Wants every gem and cracks nuts for them. He won't hurt you as long as you don't rob his chest. If he's killed, he bursts, and his gems fly out.",
          "Will jeden Edelstein und knackt dafür Nüsse. Er tut dir nichts, solange du seine Truhe in Ruhe lässt. Kommt er um, platzt er, und seine Steine fliegen heraus."}},
        {Str::HelpChest,
         {"Here he hides all his gems. Touch it, and they're yours. But any dwarf on the screen will see you, unless he's asleep!",
          "Hier versteckt er seine Edelsteine. Berühre sie, und sie gehören dir. Aber jeder Zwerg im Bild sieht dich dabei, außer er schläft!"}},
        {Str::HelpAngryDwarfName, {"Angry dwarf", "Wütender Zwerg"}},
        {Str::HelpAngryDwarf,
         {"He saw you rob the chest! For a while he's as fast as you, and his pickaxe is deadly. Doors stop him, and monsters get in his way.",
          "Er hat gesehen, wie du die Truhe plünderst! Eine Weile ist er so schnell wie du und seine Spitzhacke tödlich. Türen halten ihn auf."}},
        {Str::HelpDwarfKing,
         {"Only one dwarf wears the crown. He digs, naps and gets angry like all the others. Shhh, don't wake His Majesty!",
          "Nur ein Zwerg trägt die Krone. Er gräbt, schläft und tobt wie alle anderen. Pssst, weck Seine Majestät nicht auf!"}},
        {Str::EditorNew, {"NEW LEVEL", "NEUES LEVEL"}},
        {Str::MyLevels, {"My Levels", "Meine Level"}},
        {Str::NewLevelFormat, {"My Level %d", "Mein Level %d"}},
        {Str::EditorResume, {"KEEP BUILDING", "WEITERBAUEN"}},
        {Str::EditorPlay1, {"TRY IT: 1 PLAYER", "AUSPROBIEREN: 1 SPIELER"}},
        {Str::EditorPlay2, {"TRY IT: 2 PLAYERS", "AUSPROBIEREN: 2 SPIELER"}},
        {Str::EditorSave, {"SAVE", "SPEICHERN"}},
        {Str::EditorProperties, {"LEVEL SETTINGS", "LEVEL-EINSTELLUNGEN"}},
        {Str::EditorFill, {"FILL THE CAVE", "HÖHLE FÜLLEN"}},
        {Str::EditorUndo, {"UNDO", "RÜCKGÄNGIG"}},
        {Str::EditorDelete, {"DELETE LEVEL", "LEVEL LÖSCHEN"}},
        {Str::EditorLeave, {"LEAVE THE EDITOR", "EDITOR VERLASSEN"}},
        {Str::BackToEditor, {"BACK TO THE EDITOR", "ZURÜCK ZUM EDITOR"}},
        {Str::EditorMenuButton, {"MENU", "MENÜ"}},
        {Str::AskSave, {"SAVE YOUR CHANGES?", "ÄNDERUNGEN SPEICHERN?"}},
        {Str::DontSave, {"DON'T SAVE", "NICHT SPEICHERN"}},
        {Str::AskDelete, {"REALLY DELETE THIS LEVEL?", "DIESES LEVEL WIRKLICH LÖSCHEN?"}},
        {Str::Yes, {"YES", "JA"}},
        {Str::No, {"NO", "NEIN"}},
        {Str::Saved, {"Saved!", "Gespeichert!"}},
        {Str::SaveFailed, {"The level couldn't be saved.", "Das Level konnte nicht gespeichert werden."}},
        {Str::NotPlayableYet, {"SAVED, BUT NOT FINISHED YET", "GESPEICHERT, ABER NOCH NICHT FERTIG"}},
        {Str::ProblemNoExit, {"There's no exit yet.", "Es gibt noch keinen Ausgang."}},
        {Str::ProblemQuotaFormat, {"The exit needs %d gems, but the cave has only %d.", "Der Ausgang braucht %d Edelsteine, aber in der Höhle gibt es nur %d."}},
        {Str::ProblemNoChest, {"The dwarf has no chest. Give him one, or he stops collecting once his sack is full.", "Der Zwerg hat keine Truhe. Ohne sie hört er auf zu sammeln, sobald sein Sack voll ist."}},
        {Str::SolutionBroken, {"The recorded solution doesn't finish the level any more.", "Die aufgezeichnete Lösung schafft das Level nicht mehr."}},
        {Str::AskSolution, {"SAVE WITH THIS RUN AS THE SOLUTION?", "MIT DIESEM LAUF ALS LÖSUNG SPEICHERN?"}},
        {Str::OkHelp, {"Shift/Fire: OK", "Shift/Feuer: OK"}},
        {Str::EditorHelp, {"Fire: place   Hold: tiles   Esc: menu", "Feuer: setzen   Halten: Auswahl   Esc: Menü"}},
        {Str::PaletteHelp, {"Left/right: choose   Fire: OK", "Links/rechts: wählen   Feuer: OK"}},
        {Str::TypeHelp, {"Type on the keyboard   Enter: OK   Esc: cancel", "Tippe auf der Tastatur   Enter: OK   Esc: abbrechen"}},
        {Str::SurpriseHelp, {"Fire: next tile   Esc: back", "Feuer: nächstes Teil   Esc: zurück"}},
        {Str::FillNow, {"FILL THE CAVE NOW", "HÖHLE JETZT FÜLLEN"}},
        {Str::FillStyleName, {"STYLE", "STIL"}},
        {Str::FillStyleClassic, {"DIRT AND HOLLOWS", "ERDE MIT HOHLRÄUMEN"}},
        {Str::FillStyleCaverns, {"BIG CAVERNS", "GROSSE HÖHLEN"}},
        {Str::FillWhere, {"FILL", "FÜLLEN"}},
        {Str::FillEverywhere, {"THE WHOLE LEVEL", "DAS GANZE LEVEL"}},
        {Str::FillOnlyDirt, {"ONLY THE DIRT", "NUR DIE ERDE"}},
        {Str::FillGems, {"GEMS", "EDELSTEINE"}},
        {Str::FillBoulders, {"BOULDERS", "FELSBROCKEN"}},
        {Str::FillNuts, {"NUTS", "NÜSSE"}},
        {Str::FillBombs, {"BOMBS AND DYNAMITE", "BOMBEN UND DYNAMIT"}},
        {Str::FillWalls, {"BRICK WALLS", "MAUERN"}},
        {Str::FillTermites, {"TERMITES", "TERMITEN"}},
        {Str::FillFlutters, {"FLUTTERS", "FALTER"}},
        {Str::FillGlimmerbugs, {"GLIMMERBUGS", "GLIMMERKÄFER"}},
        {Str::FillNibblers, {"NIBBLERS", "NIBBLER"}},
        {Str::FillMoss, {"GLOWMOSS", "LEUCHTMOOS"}},
        {Str::FillLava, {"LAVA", "LAVA"}},
        {Str::FillDwarfs, {"DWARFS", "ZWERGE"}},
        {Str::AmountNone, {"NONE", "OHNE"}},
        {Str::AmountFew, {"FEW", "WENIG"}},
        {Str::AmountSome, {"SOME", "MITTEL"}},
        {Str::AmountMany, {"MANY", "VIEL"}},
        {Str::FillHelp, {"Left/right: change   Fire: fill the cave now   Esc: back", "Links/rechts: ändern   Feuer: Höhle jetzt füllen   Esc: zurück"}},
        {Str::Filled, {"Filled!   F7: another one   Ctrl+Z: undo", "Gefüllt!   F7: nochmal neu   Strg+Z: zurück"}},
        {Str::FillNoWay, {"The cave is filled, but there's no open way to an exit. Look for walls or rocks around the start or the exit.",
                          "Die Höhle ist gefüllt, aber es gibt keinen freien Weg zu einem Ausgang. Vielleicht versperren ihn Mauern oder Felsen."}},
        {Str::PropName, {"NAME", "NAME"}},
        {Str::PropHint, {"HINT", "TIPP"}},
        {Str::PropWidth, {"WIDTH", "BREITE"}},
        {Str::PropHeight, {"HEIGHT", "HÖHE"}},
        {Str::PropQuota, {"GEMS FOR THE EXIT", "EDELSTEINE FÜR DEN AUSGANG"}},
        {Str::PropTime, {"TIME LIMIT IN SECONDS", "ZEITLIMIT IN SEKUNDEN"}},
        {Str::PropSurprise, {"NIBBLER SURPRISE", "NIBBLER-ÜBERRASCHUNG"}},
        {Str::PropMossGrow, {"MOSS GROWS", "MOOS WÄCHST"}},
        {Str::PropMossGrowSpread, {"EVERYWHERE", "ÜBERALL"}},
        {Str::PropMossGrowDirt, {"IN DIRT", "IN ERDE"}},
        {Str::PropMossGrowDrip, {"ONLY DRIPS", "TROPFT NUR"}},
        {Str::PropMossHarden, {"MOSS HARDENS", "MOOS WIRD HART"}},
        {Str::PropMossHardenAll, {"ALL TOGETHER", "ALLES ZUSAMMEN"}},
        {Str::PropMossHardenEach, {"EACH PATCH", "JEDER FLECK"}},
        {Str::PropMossMax, {"MOSS TURNS TO BOULDERS AT", "MOOS WIRD ZU BROCKEN AB"}},
        {Str::PropMossTime, {"SECONDS UNTIL MOSS GROWS", "SEKUNDEN BIS MOOS WÄCHST"}},
        {Str::PropFloodTicks, {"FLOOD: TICKS PER CELL", "FLUT: TICKS PRO FELD"}},
        {Str::Flood, {"FLOOD", "FLUT"}},
        {Str::PropDripTime, {"SECONDS UNTIL MOSS DRIPS", "SEKUNDEN BIS MOOS TROPFT"}},
        {Str::Never, {"NEVER", "NIE"}},
        {Str::PropCrumbleTime, {"SECONDS UNTIL WALLS CRUMBLE", "SEKUNDEN BIS WÄNDE BRÖCKELN"}},
        {Str::PropPrismTime, {"PRISM WALL SECONDS", "PRISMENWAND-SEKUNDEN"}},
        {Str::PropLanternTime, {"LANTERN SECONDS", "LATERNEN-SEKUNDEN"}},
        {Str::PropLanternRange, {"LANTERN RANGE", "LATERNEN-REICHWEITE"}},
        {Str::PropDwarfAnger, {"DWARF ANGER SECONDS", "ZWERGENWUT-SEKUNDEN"}},
        {Str::PropDwarfs, {"DWARFS AT THE START", "ZWERGE AM ANFANG"}},
        {Str::PropDwarfsAwake, {"AWAKE", "WACH"}},
        {Str::PropDwarfsAsleep, {"ASLEEP", "SCHLAFEN"}},
        {Str::PropChestGems, {"GEMS IN EVERY CHEST", "STEINE IN JEDER TRUHE"}},
        {Str::PropTermites, {"TERMITES GO", "TERMITEN LAUFEN"}},
        {Str::PropTermitesDirect, {"STRAIGHT AT YOU", "DIREKT AUF DICH ZU"}},
        {Str::PropTermitesSideways, {"SIDEWAYS FIRST", "ERST SEITWÄRTS"}},
        {Str::PropSeed, {"LUCKY NUMBER", "GLÜCKSZAHL"}},
        {Str::PropOfFormat, {"%s: %d (OF %d)", "%s: %d (VON %d)"}},
        {Str::RangeFormat, {"From %d to %d", "Von %d bis %d"}},
        {Str::RangeOrNoneFormat, {"From %d to %d (0 = none)", "Von %d bis %d (0 = ohne)"}},
        {Str::MaxLengthFormat, {"Up to %d letters", "Höchstens %d Zeichen"}},
        {Str::NoLimit, {"NO LIMIT", "OHNE LIMIT"}},
        {Str::TileEmpty, {"Empty cave", "Leere Höhle"}},
        {Str::TileDirt, {"Dirt", "Erde"}},
        {Str::TileBedrock, {"Bedrock", "Fels"}},
        {Str::TileBrickWall, {"Brick wall", "Mauer"}},
        {Str::TileCrumbleWall, {"Crumble wall", "Bröckelwand"}},
        {Str::TileGhostWall, {"Ghost wall", "Geisterwand"}},
        {Str::TileQuicksand, {"Quicksand", "Treibsand"}},
        {Str::TileLoadedSand, {"Quicksand with a boulder", "Treibsand mit Felsbrocken"}},
        {Str::TilePrismWall, {"Prism wall", "Prismenwand"}},
        {Str::TileLava, {"Lava", "Lava"}},
        {Str::TileMoss, {"Glowmoss", "Leuchtmoos"}},
        {Str::TileDrippingMoss, {"Dripping moss", "Tropfendes Moos"}},
        {Str::TileDrop, {"Moss drop", "Moostropfen"}},
        {Str::TileBoulder, {"Boulder", "Felsbrocken"}},
        {Str::TileEmerald, {"Emerald (1)", "Smaragd (1)"}},
        {Str::TileDiamond, {"Diamond (3)", "Diamant (3)"}},
        {Str::TileNut, {"Nut", "Nuss"}},
        {Str::TileBomb, {"Bomb", "Bombe"}},
        {Str::TileDynamite, {"Dynamite", "Dynamit"}},
        {Str::TileKeyRed, {"Red key", "Roter Schlüssel"}},
        {Str::TileKeyYellow, {"Yellow key", "Gelber Schlüssel"}},
        {Str::TileKeyGreen, {"Green key", "Grüner Schlüssel"}},
        {Str::TileKeyBlue, {"Blue key", "Blauer Schlüssel"}},
        {Str::TileDoorRed, {"Red door", "Rote Tür"}},
        {Str::TileDoorYellow, {"Yellow door", "Gelbe Tür"}},
        {Str::TileDoorGreen, {"Green door", "Grüne Tür"}},
        {Str::TileDoorBlue, {"Blue door", "Blaue Tür"}},
        {Str::TileTermite, {"Termite", "Termite"}},
        {Str::TileFlutter, {"Flutter", "Falter"}},
        {Str::TileGlimmerbug, {"Glimmerbug", "Glimmerkäfer"}},
        {Str::TileNibbler, {"Nibbler", "Nibbler"}},
        {Str::TileLantern, {"Lantern", "Laterne"}},
        {Str::TileStarOpal, {"Star opal", "Sternopal"}},
        {Str::TileHardNut, {"Hard nut", "Harte Nuss"}},
        {Str::TileDwarf, {"Dwarf", "Zwerg"}},
        {Str::TileDwarfKing, {"Dwarf king", "Zwergenkönig"}},
        {Str::TileChest, {"Dwarf's chest", "Zwergentruhe"}},
        {Str::TileExit, {"Exit", "Ausgang"}},
        {Str::TileStart1, {"Start: player 1", "Start: Spieler 1"}},
        {Str::TileStart2, {"Start: player 2", "Start: Spieler 2"}},
    };

    constexpr bool inOrder() {
        for (size_t i = 0; i < std::size(kTexts); i++) {
            if (kTexts[i].id != static_cast<Str>(i)) {
                return false;
            }
        }
        return std::size(kTexts) == static_cast<size_t>(Str::Count);
    }
    static_assert(inOrder(), "kTexts needs every Str, in order");

    Language g_language = Language::English;
}

Language language() {
    return g_language;
}

void setLanguage(Language language) {
    g_language = language;
}

Language nextLanguage(Language language) {
    return static_cast<Language>((static_cast<int>(language) + 1) % kNumLanguages);
}

Language systemLanguage() {
    Language found = Language::English;
    int count = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&count);
    for (int i = 0; locales && i < count; i++) {
        if (languageFromCode(locales[i]->language, found)) {
            break;
        }
    }
    SDL_free(locales);
    return found;
}

const char* languageCode(Language language) {
    return kCodes[static_cast<int>(language)];
}

bool languageFromCode(const char* code, Language& out) {
    for (int i = 0; i < kNumLanguages; i++) {
        if (SDL_strcasecmp(code, kCodes[i]) == 0) {
            out = static_cast<Language>(i);
            return true;
        }
    }
    return false;
}

const char* tr(Str text) {
    return kTexts[static_cast<int>(text)].text[static_cast<int>(g_language)];
}

const std::string& levelName(const Level& level) {
    return g_language == Language::German && !level.nameDe.empty() ? level.nameDe : level.name;
}

const std::string& levelHint(const Level& level) {
    return g_language == Language::German && !level.hintDe.empty() ? level.hintDe : level.hint;
}
