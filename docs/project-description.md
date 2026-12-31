# Boulder Buddies — Game Design Document

## 1. Overview

### Pitch

Boulder Buddies is a charming retro-style cave exploration and puzzle game inspired by classic Amiga titles like Emerald Mine II.
Dig through underground caves, collect precious gems, dodge rolling boulders, avoid dangerous creatures, and find your way to the exit.
Every level is a little puzzle of timing, strategy, and exploration.

Classic gameplay, pixel-art aesthetics, and a touch of nostalgic arcade magic — made for a new generation of adventurers.

### Design pillars

1. **Gravity is the puzzle.** Every dig changes what can fall. The core question is always: *if I take this, what moves next?*
2. **Better together.** Two buddies on one screen, in one shared world. They help each other through the environment (and occasionally drop a boulder on each other).
3. **Friendly, not easy.** Made for families and kids: no hard game over, quick retries, gentle early levels. Later levels still challenge experienced players.
4. **Deterministic and readable.** The same inputs always give the same result. Every rule can be seen on screen, and nothing happens off-grid.

### Inspiration and originality

The genre (digging, falling boulders, gem quotas, enemies that follow walls) goes back to Boulder Dash and Emerald Mine. Boulder Buddies uses those genre mechanics but is its own game: its own characters, names, art, sound and levels. We don't copy assets, level layouts or names from existing games.

### Target audience

- Primary: families, kids playing with a parent or sibling on the couch.
- Secondary: retro fans who want a tight, fair puzzle game.
- Platform: Windows PC, ideally with two classic digital joysticks (Competition Pro USB).

## 2. Characters

### Player 1: Franka
The fearless adventurer. Always ready to explore another cave.

### Player 2: Tilda
The clever explorer. Always has another trick up her sleeve.

Both main characters look different, but neither is stronger than the other. They have identical gameplay abilities, with their own colours, animations and personalities (idle animations, victory poses, little sounds). A single player can choose to play as either character.

## 3. Game structure

### Modes

| Mode | Description |
|---|---|
| 1 Player | Play as Franka or Tilda. |
| 2 Players | Franka and Tilda together on one shared screen (local co-op). |
| Level editor | Build, playtest and save your own levels (see [Level editor](#10-level-editor)). |

There is one set of levels for both modes. **Every level must be solvable by one player**; with two players it gets easier, faster and more fun, and teamwork opens up shortcuts and alternative solutions.

### Level packs and progression

- Levels are grouped into **packs** of ten levels, slowly getting harder: *First Steps* introduces the basic elements, *Down Below* mixes them in big caves to explore, *Tough Nuts* has one trick per cave, and *The Dwarf Kingdom* brings the dwarfs, their chests, star opals and hard nuts. More packs can follow.
- Nothing is locked: every level of every pack can be played from the start, in any order, and replayed.
- A level counts as finished once it has an entry in its highscores (see [Highscores](#highscores)); the lists don't mark it. A pack's list opens at the first level still to be finished.
- Custom levels from the editor go into a separate "My Levels" pack.

### Game flow

```
Cracktro ─► Main menu (1P: Franka or Tilda / 2P) ─► Pack select ─► Level select ─► Level
                                                                                    │
                                    ◄── retry / next level ◄── Level complete / failed
```

When a level with a hint starts (a line or two, such as how a new thing works), a box with its name and the hint shows over the cave, which stands still until the box is closed with fire, Enter or Esc. Without a hint, the name shows over the cave for a moment while play goes on. Trying again after a death (or Restart level) and playtests from the editor skip the box and show only the name.

Esc during a level opens the pause menu: Resume, Hint (if the level has one), Help, Restart level, Back to level select. Hint shows the level's hint in the menu's place, until a button is pressed.

*Help* in the main menu and the pause menu is a small picture book of five pages: treasure and tools, ground and walls, the strange and dangerous things, the monsters, and the Dwarf Kingdom, each with its picture, its name and a line or two on what it does. Left and right turn the pages.

Everything the player reads is in English or German. The first start picks the system's language (English if it's neither), and the options menu switches it at any time; the choice is kept with the settings. Level names and hints are translated in the level files (`name_de`, `hint_de`). Only the messages about what's wrong with a broken level are always in English: they're for level designers, the same as levelcheck's. The cracktro's scroller stays in English too, as on the Amiga. An `@` in its text (`kScrollText` in `cracktro.cpp`) is never shown: it stops the scroller for three seconds with the message before it in the middle of the screen.

## 4. Controls

The game is designed around a classic one-button digital joystick: four directions plus one action button.

| Input | Effect |
|---|---|
| Direction | Move one tile: walk, dig, collect or push. |
| Action + direction | **Reach:** dig, collect or push the neighbouring tile *without* stepping into it. This is the key safety move ("grab the gem under the boulder and stay put"). |
| Action alone | Place dynamite on your current tile (if you carry some). It is placed when you let go of the button, so a press that turns into a reach never drops dynamite by accident. |
| Pause | Keyboard `Esc` (the joystick only has one button). |

Keyboard layout (fixed; if you play alone, both sets of keys work):

| | Player 1 | Player 2 |
|---|---|---|
| Move | `W` `A` `S` `D` | Arrow keys |
| Action | Left `Shift` | Right `Shift` |

Input is latched between simulation ticks, so a short tap is never lost, even if it happens between two ticks.

## 5. Core rules

### Grid and ticks

- The world is a grid of tiles. Every object occupies exactly one cell at a time.
- The simulation advances in discrete **ticks** (6 per second, `kTicksPerSecond`).
- A moving object moves at most one cell per tick. On screen it slides smoothly from cell to cell (render interpolation), but logically it is always in exactly one cell.

### Moving, digging and collecting

- Walking into **empty** space moves the player.
- Walking into **dirt** digs it away and moves the player.
- Walking into a **collectible** (gem, key, dynamite) collects it and moves the player.
- Walking into a door with the matching key takes the player through it, onto the cell beyond, in one step. The cell beyond must be empty cave; the door stays.
- Walking into **goo** or a **moss drop** is deadly.
- Walls, doors (without the key, or with something beyond), quicksand, enemies and the other player block movement.

### Pushing

- A player can push a **boulder**, **bomb**, **nut** or **hard nut** one cell sideways if the cell behind it is empty and the object is not falling.
- Pushing happens immediately (no push delay), because we want it to feel friendly.
- Objects can't be pushed up or down.

### Gravity and rolling

- **Heavy objects:** boulders, emeralds, diamonds, star opals, bombs, nuts, hard nuts.
- If the cell below a heavy object is empty, it starts falling and moves down one cell per tick.
- A heavy object resting on a **rounded** surface (another heavy object, a brick or crumble wall, or a dwarf's helmet) rolls off sideways if both the side cell and the cell below it are free. It tries left first, then right.
- A rolling object counts as falling, so it crushes whatever it then drops onto.
- Dirt, bedrock, players and enemies are **flat**: nothing rolls off them.
- A player can stand under a *resting* boulder safely. The danger comes from an object that is *already falling* when it reaches you.

### Crushing

- A falling object that lands on a player or enemy kills it.
- A boulder (or nut or bomb) **pushed out over an enemy** tips onto it: it lands a tick later and crushes it, if the enemy is still there (if it got away, the boulder drops in after it). That tick is the pusher's moment to step back from the bang.
- A falling boulder that lands on a **nut** cracks it open, and the nut becomes an emerald. A **hard nut** it only cracks; the second knock opens it, and it becomes a star opal.
- A falling boulder that lands on a **diamond** smashes it to dust and falls on into its place. Emeralds are tougher: a boulder just lands on them.
- A falling **bomb** explodes when it lands on anything. A bomb hit by a falling object also explodes.
- Exceptions: anything that falls into **goo** is swallowed, and anything that falls onto **quicksand** sinks into it (bombs too, without exploding).

### Explosions

- An explosion covers the 3×3 area around its centre.
- It destroys everything in that area, keys too, except bedrock, exits, doors (only players and calm dwarfs go through doors, so nothing may open a way past one), star opals and chests. A hard nut takes it as a knock. Players, enemies and dwarfs in it die.
- Bombs, dynamite, enemies and dwarfs caught in an explosion explode one tick later, so chain reactions spread visibly, step by step.
- An explosion leaves a cloud for a moment (3 ticks) that blocks movement and falling, then clears.
- Some explosions leave something behind (for example enemies that burst into gems, see [Enemies](#enemies)).

### Update order (determinism)

Getting the update order right is where much of the game's character comes from, so it is part of the design and not left to chance:

1. Read the latched input for every player.
2. Move the players, Player 1 first, then Player 2.
3. Scan the grid **bottom to top, left to right** and update every object, enemy and dwarf once. Each object has a "handled this tick" flag, so nothing moves twice in a tick, and no two objects ever claim the same cell. Then the glowmoss grows and drips.
4. Resolve explosions triggered this tick, and queue chain reactions for the next tick.
5. Update timers (level clock, prism walls, dynamite fuses) and check win/lose conditions.

All randomness (crumbling walls, moss growth, Nibbler turns, dwarfs' naps and walks) comes from a seeded PRNG stored in the level state. Same level, same seed, same input → same result, every time.

## 6. World elements

Names are working titles. The goal is a consistent, friendly cave world of our own.

### Terrain

| Element | Behaviour |
|---|---|
| **Dirt** | Basic terrain. Players dig through it by walking into it. Supports falling objects (flat). |
| **Bedrock** | Indestructible wall, flat. Every level border is bedrock. |
| **Brick wall** | Destructible by explosions. Rounded, so objects roll off it. |
| **Crumble wall** | Like brick, but now and then (on average every 8 seconds, from the level's seeded random numbers; a level can change that with `crumble_time`) drops a boulder into the empty cell below it. |
| **Ghost wall** | Solid but invisible, until a player bumps into it. After that it stays visible. |
| **Quicksand** | Easily mistaken for dirt at a glance: the same browns, but rippled in zigzags where dirt has stones, and with straight edges towards open cave where dirt is ragged. The level editor shows it paler. Players can't dig through it. Heavy objects that land on it sink slowly through it (half a second per cell) and drop out below if there is space; through deeper quicksand they sink on to the next cell. If the way out is blocked, they stay stuck inside until it clears. Each quicksand cell holds one object at a time. Whatever sinks in shows less and less of its top as it goes under, then can't be seen at all, so you can't tell where something lies buried. A heavy object placed on quicksand in the level starts out sunk in it, and a level can also hide a boulder in any quicksand cell (`O`): it drops as soon as the cell below is free, so digging along under loaded sand brings the ceiling down behind you. |
| **Glowmoss** | A spongy green mass full of holes, like a mouldy green cheese. Grows slowly into neighbouring empty and dirt cells, in all four directions (each moss cell on average every 12 seconds, seeded random; a level can change that with `moss_time`, down to 0 for a flood that surges on at about two cells a second and washes over gems). Before it takes a cell, moss visibly (and audibly) swells in it from the middle for 5 ticks (under a second; 2 in a flood), and it gives up if something else fills the cell first. A player still standing in its way then is smothered, so the moss can never trap anyone, but a quick player can get away. Where moss borders dirt, its edge is as ragged as where it borders open cave. Dirt, quicksand and moss share the same ragged edge shapes (picked by position), so a cell keeps its outline when moss takes it. A moss cell with at least two cells of empty cave below it (room for a drop to fall) also drips now and then (on average every 6 seconds; a level can change that, or stop it, with `drip_time`): a **moss drop** appears in the cell below, hangs there for a moment and falls. When no moss cell has empty cave, dirt or a drop next to it any more, all of it hardens into emeralds. If it grows past a size set per level, all of it turns into boulders. Left alone, it can take over the level. Dripping moss (`;` in a level) only ever drips, whatever the level's moss does: a ceiling of it rains drops onto the cave below without growing down into it (the drops that land become ordinary moss). A level can instead let every patch of moss (cells joined side by side) go its own way (`moss_harden = each`): a patch that's shut in hardens as soon as it can't grow, while others still grow, and only a patch that has grown too big turns into boulders. A level can set its moss to only drip (`moss_grow = drip`): then it never grows into the cells next to it, only drops spread it, and it hardens once it has no room left to drip. Or to grow only into dirt (`moss_grow = dirt`): then it creeps through dirt but never out into the open cave, so moss on a ceiling only drips while moss inside a lump of dirt slowly eats it up. |
| **Prism wall** | Dormant until something heavy falls onto it. It then shimmers for a set time (per level; all prism walls in a level share it), and objects falling onto it pass through and come out two cells lower, transformed: boulder → emerald → diamond → boulder (anything else unchanged). If the cell below the wall is blocked, the object is destroyed. Objects resting on it don't wake it. Once its time is up it is an ordinary wall. |

### Collectibles and movable objects

| Element | Behaviour |
|---|---|
| **Boulder** | Heavy, rounded. Falls, rolls, can be pushed sideways, crushes. |
| **Emerald** | The main collectible, worth **1** towards the gem quota. Heavy and rounded, so it falls and rolls too. |
| **Diamond** | Worth **3**. Heavy and rounded, but brittle: a falling boulder smashes it. |
| **Nut** | A stone nut with a knobbly brown crust. Heavy and rounded, can be pushed sideways, but can't be collected. Drop a boulder on it to crack it open into an emerald; a dwarf does it with one blow of his pickaxe. |
| **Star opal** | Worth **5**. Heavy and rounded; boulders, explosions and Nibblers can't harm it. Its colours drift through one another in an endless loop. |
| **Hard nut** | An iron-clad nut. Behaves like a nut, but takes two knocks: from boulders, explosions or a dwarf's pickaxe, in any mix. The first cracks it, the second opens it into a star opal. |
| **Bomb** | Heavy, rounded, pushable. Explodes when it lands on something, when something falls on it, or when an explosion reaches it. |
| **Dynamite** | Collectible. Placed with the action button where you stand, explodes after a short fuse (about 3 seconds). Burning dynamite can't be picked up again. |

### Special objects

| Element | Behaviour |
|---|---|
| **Keys and doors** | Four colours: red, yellow, green, blue. Keys go into the **shared inventory**: whoever picks one up, both players can use it. Keys are not used up. A player with the matching key walks through a door onto the empty cave beyond it, the door swinging open as they pass; it stays a wall for everything else, enemies and falling things included. |
| **Moss drop** | A drop of glowmoss slime, dripped by moss or placed in the level. It falls at half the speed of other falling things (one cell every two ticks) and burns whatever it falls onto: a player dies, an enemy explodes. When something else stops it, it splashes and becomes glowmoss right there. Touching it is deadly (reaching towards it is safe); goo swallows it. |
| **Lantern** | An old oil lantern, out at first. A player who walks into it or reaches for it lights it, and it burns for a while (10 seconds, or the level's `lantern_time`). Meanwhile every Termite, Flutter and Glimmerbug within its range (8 tiles, or the level's `lantern_range`; it isn't shown) heads straight for it, as blindly as a Termite chases: walls still stop them, and they crowd round it. Nibblers don't care. Its flame splutters for its last three seconds, hardest in the last one, so nobody's caught out; once it's out, Termites chase the players again, and Flutters and Glimmerbugs go straight on to the next wall, which may put them on a new round. Then it can be lit again. An explosion destroys it. |
| **Dwarf** | Greedy, slow and cute. He goes for the gem or nut that's quickest to reach, digging through dirt (a step takes him a tick and a half, digging as long again). A nut he cracks first, half a second for each blow, and then looks at the gem for half a second before he takes it: a player's chance to snatch it. Five gems fill his sack; then he takes them home to his chest (the one nearest to him when the level starts, for good). After every delivery he goes a few steps aside and has a nap on his pickaxe, 3 to 8 seconds, nobody knows how long; for the last second he stirs and stops snoring. One time in six he has a beer instead (7 seconds, wide awake), but only if no other dwarf is within 8 tiles: he looks left and right first. Then not again for a minute. Monsters and he only block each other: he waits up to two seconds for one to get out of his way, then goes round. A monster beside him, to the left or right, he pats on the head for a second and a half; it holds still for that and grabs nobody, but walking into it is as deadly as ever. Then he leaves them alone for 8 seconds. He harms no player and nobody walks through him. **Furious** he gets only when he sees a player rob a chest; the death of another dwarf doesn't bother him. He sees all that's on the player's screen (27 × 14 tiles), walls or not; dwarfs farther away notice nothing, nor does one who's taking a nap: he sleeps on, and never finds out. Noise wakes any sleeping dwarf: a boulder or nut landing or an explosion within 8 tiles, walls or not. With `dwarfs = asleep` they sleep from the start of the level, and do nothing else, until a noise wakes them; a player bumping into them does, too, and so does a flood close by. Digging, collecting and falling gems are quiet. Woken up, he's puzzled for a second and a half (*?!*), then behaves like any other dwarf. He stamps for a second, then runs after them, as fast as they do (only digging slows him down), and next to them he strikes them dead with his pickaxe. He gives up 20 seconds after what he saw last (or the level's `dwarf_anger`; 0: never). Only walls, doors, monsters in his way and what falls on him stop him. Calm dwarfs have keys and go through doors of any colour, like the players onto the empty cell beyond; a furious one can't be bothered with keys. While there's no way to the thief he works on, and sets off as soon as there is one. Blocking his way only makes him grumble. Shut in by rocks, with no more than 8 cells to himself, he stamps his foot for three seconds, then pushes a boulder (or a bomb) out of his way and follows it, like the players; but only while he's calm, into an empty cell, and if it can't hit him, a player, another dwarf or a monster. If none can be pushed he waits to be freed. With nothing to collect he goes to a place away from the chest and the other dwarfs, so he isn't in the way there, looks round for two seconds, and then wanders about, every other time to see to the chest, with a nap now and then, or that rare beer. Before a step he pictures what it would set falling or rolling (6 ticks ahead) and leaves it if that would hit him or another dwarf, and he keeps out from under crumble walls, however high above him; furious he doesn't care. Falling objects, explosions and moss drops set him off like a monster (3×3), and the gems he carried are left where he burst; with none on him nothing is. From a flood of glowmoss (`moss_time = 0`) he runs, away from it as far as he can get; when it has him cornered, he bursts. If it gets to his chest, he moves to the nearest one still dry. |
| **Dwarf king** | A dwarf with a crown, otherwise like all the others. |
| **Dwarf's chest** | The dwarfs' gems go in here. A player who walks into it or reaches for it empties it. A level can have gems in all its chests from the start (`chest_gems`). Nothing destroys it. Only a flood of glowmoss takes what's in it, once it's all round it. |
| **Goo pool** (looks like lava) | A pool of molten rock: a fine, slowly churning grain of orange (a pattern of 4 × 4 cells), low waves along the top, and now and then a bubble bursting or a drop hopping out. Lava never spreads. A pool is set in bedrock, the same rock as the border of the level, so nothing can break its sides. Destroys anything that falls or walks into it: players, enemies, boulders, gems. |
| **Exit** | An archway, dark until the gem quota is reached; then it opens, full of light and glitter. A player who walks into the open exit leaves the level and is safe. |

### Enemies

The four enemies behave very differently, and that difference is what makes the puzzles. Enemies only move through empty cells (they can't dig), and they move like objects do, in the bottom-to-top scan. A player who touches an enemy dies, whether the player walks into it or the enemy walks into the player (reaching towards an enemy is not touching it). Players move first, so a player who walks into an enemy only touches it if it's still there once the enemies have moved: one that runs off just then gets away, and the player bumps into the cell it left. A buddy struck walking into an enemy is drawn lunging half into its cell. An enemy dies when it is crushed or caught in an explosion. Crushed means something falling lands on it: an enemy whose cell has a falling object right above it is hit before it can move away (as in the classic games, where the scan runs top to bottom and the falling object goes first), but one that just lies on its head does nothing until it drops. Termites chase blindly, even into goo, which swallows them; the other enemies treat goo as a wall. Wall followers and Nibblers start out facing left.

Glimmerbugs burst into gems when they touch glowmoss. Nibblers don't mind it, as in the original (where the Yam Yam can safely touch the amoeba). An enemy shut in on all sides scrabbles at the walls: you hear it, but it stands still (enemies only walk or scuttle while they actually move). Once it has a way out again (say, a player digs through to it), it stays put for half a second before it moves, so the player who freed it has a moment to step back. Each enemy keeps its own point in its animation (wiggle, scuttle, flap, chomp) wherever it goes, so a crowd of the same kind doesn't move in step. Termites, which step only every other tick, each keep their own beat too: half of them step on one tick, half on the next.

| Enemy | Movement | When it dies |
|---|---|---|
| **Termite**, a little green termite with a big round head and curly antennae | **Chases** the nearest living player: each step it moves along the axis with the larger distance (horizontal on a tie; with the level's `termites = sideways`, always left or right first), and tries the other axis if that is blocked. Slower than players (moves every second tick; it's drawn walking over both ticks, so it doesn't stop and go). Never steps into a cell with a heavy object right above it: that hole is about to be filled, so a Termite waiting under a dirt cap with a boulder on it is crushed when the cap is dug away, whichever tick it happens on. Shut in on all sides, it scrabbles at the walls. | Explodes (3×3, empty). |
| **Flutter**, an eerie cave moth with feathery antennae and glowing red eyes, seen from above | **Wall follower, left hand:** always keeps a wall on its left. Each tick it turns left round the corner where its wall ends, else goes straight on; if it can't, it turns right on the spot and tries again next tick (so turning back takes two quarter turns). With no wall on its left and no corner to go round, it flies straight on until it meets a wall, instead of circling on the spot. A player right next to it, on any side, it grabs, so nobody gets past one; but it doesn't chase: a player who keeps running stays out of its reach, and it's back to its wall. Shut in on all sides, it scrabbles at the walls and turns right on the spot every half second. Predictable loops that you can plan around. | Explodes (3×3, empty). |
| **Glimmerbug**, a shiny purple weevil with a long snout and glowing spots, seen from above | **Wall follower, right hand:** always keeps a wall on its right (turns right round the corner where its wall ends, else goes straight on, else turns left on the spot; with no wall there, it runs straight on; it grabs a player next to it like the Flutter does; shut in, it scrabbles and turns left on the spot every half second). | Bursts into gems: 8 emeralds around a diamond in the centre. Worth hunting. |
| **Nibbler**, a small gnawing critter that eats gems | Moves in straight lines and **eats gems** in its way, so it competes with the players for the quota. Runs in a straight line until something blocks it, then pauses for a random time (a third of a second to two seconds) and picks one of the four directions at random (both seeded random). That may be a blocked one again, even the same one: then it only stops a moment (a sixth to half a second) and picks again. So you can't time it exactly. It chomps all the time, running or standing. Shut in on all sides, it scrabbles at the walls. | Leaves behind a **surprise**: a 3×3 pattern set per level (gems, boulders, bombs, anything). |

## 7. Level flow

### Objective

1. Collect enough gems to reach the **gem quota**. The quota is shared, and every gem either player collects counts towards it. It is the same in 1P and 2P.
2. The exit opens.
3. Every player walks into the exit. When the last one is in, the level is complete.

### Time limit

- Each level can have a time limit. It is optional, and generous in early packs.
- When the time runs out, the level is failed and you can retry it straight away. That holds in 2P even if one buddy is already through the exit.

### Death

It works like the originals: a death puts the buddy out of the level, and there are no lives, no checkpoints and no undo.

- In 1P, a death ends the level. In 2P the other buddy plays on alone, and the level ends once both are out: won if one of them got through the exit, lost if both died.
- The cave plays on for a moment (the boulder lands, the explosion clears), then a box says **"Oops!"**. The action button tries the level again from the start; Esc goes back to the level select.
- There is **no game over**, and *Restart level* in the pause menu always costs nothing. That's also the way out for a buddy who has trapped themselves, or for a puzzle that can't be solved any more.

Why no lives, and no rewinding: respawning drops a buddy into a world that has moved on (boulders fallen, enemies wandered, the puzzle perhaps ruined), and was often deadly at once. Rewinding a few seconds was tried and felt artificial. Starting the level over is simple and fair, as in the original games; levels are kept short enough for that.

### Highscores

There are no points. For each level the game stores its **highscores**: its ten best runs with name, gems and time. The most gems come first; of the same number, the faster run. (With time first, gems would hardly ever count, as two runs almost never take the same time.)

The table comes up after every win. A run that made it is saved straight away, and the player enters a name for it in the table, starting from an A: up to 8 letters, with the joystick (up/down: letter, left/right: move, fire: OK) or typed. Two players share one entry. From the level list, right opens the selected level's table. *Highscores* in the main menu shows the tables of all levels: left and right turn to the next level, up and down to the next pack. Tryouts from the editor don't count. `highscores.dat` is scrambled with a simple XOR, so nobody can type themselves to the top.

## 8. Two-player co-op

The original genre already supported two players at once. Boulder Buddies is built around it:

- Both players on the same screen, in one shared world.
- Independent movement and collision. Players block each other, and can't push each other or walk through each other.
- A shared gem quota and a shared inventory (keys, dynamite).
- Cooperative puzzle solving.

### Shared camera and leash

- One camera follows the midpoint between both players. It is clamped to the level bounds and scrolls smoothly.
- **Leash:** both players must always fit on screen with a one-tile margin (24×12 tiles). A move that would pull them further apart is simply blocked, and the character does a small "can't go further" bump.
- In 1P the camera follows the player with a small dead zone.

### Interaction through the environment

Players should be able to help (and hinder) each other through the world, for example:

- Franka pushes a boulder to open a passage, and Tilda collects the emerald behind it.
- Franka picks up the red key, and Tilda goes through the red door on the other side.
- One player accidentally drops a boulder on the other.

That last one is practically mandatory :D

### Level design guideline for co-op

Since every level must be solvable alone, co-op shows up as **easier routes**, not as hard requirements: two players can work two areas at the same time, cover each other, and pull off things that would take one player a long and risky detour.

## 9. Levels

### Size and layout

- Levels range from 20×14 tiles (narrower than the screen, so shown centred) up to 256×256 tiles.
- The outer border is always bedrock.
- Every level has exactly one start position per player. 1P uses the Player 1 start.

### Level file format

Levels are plain text, so they are easy to read, diff and edit by hand. One file per level: a small header plus one character per tile. The size comes from the map itself.

```
name     = First Steps
quota    = 6
time     = 120          # seconds, 0 = no limit
seed     = 1
moss_max = 40           # glowmoss size limit before it turns to boulders
moss_grow = spread      # glowmoss grows and drips (spread), grows only into dirt and drips (dirt) or only drips (drip)
moss_time = 12          # each moss cell grows on average once in this many seconds
drip_time = 6           # each moss cell with room below drips on average once in this many seconds
crumble_time = 8        # each crumble wall with room below drops a boulder on average once in this many seconds
prism    = 15           # prism wall active time in seconds
surprise = *.*/.d./*.*  # nibbler surprise pattern, 3 rows

map:
####################
#1.....o.....*.....#
#......o...........#
#2..*..............#
...
####################
```

The full format, including the tile legend, is in [`docs/level-format.md`](level-format.md).

### Validation and solutions

The simulation is deterministic and independent of SDL, so we get a lot of tooling almost for free:

- **Validator:** a command-line tool checks every level for structural rules (bedrock border, start positions, enough gems for the quota, an exit is present).
- **Recorded solutions:** each shipped level comes with a recorded 1P input sequence that solves it. An automated test replays every solution and checks that the level is completed. This proves the "solvable alone" rule and catches rule changes that would break existing levels.
  - A solution lives next to its level, with the extension `.solution` (`00-01-dig-in.txt` → `00-01-dig-in.solution`).
  - It is plain text, one character per tick: `.` nothing, `u d l r` step, `U D L R` reach, `*` action alone. A number after a character repeats it (`r4`). Whitespace is ignored and `#` starts a comment.
  - The game records every solo run, and when the level is completed it saves the run to `recordings/` next to the exe, ready to be copied next to the level.
  - `levelcheck --show` prints the cave as a solution leaves it, which helps when writing one by hand.
- **Replays:** the same recording format can replay any attempt, which helps with debugging.

## 10. Level editor

The level editor is part of the game, so players can build their own levels.

- Choose a tile from a strip along the top and paint on the grid with joystick, keyboard or mouse. Everything but typing a name or a hint works with a one-button joystick: tap the button to place a tile, hold it and move to paint, hold it still to get to the strip.
- Set the level properties: name, hint, size, quota, time limit, Nibbler surprise, and the settings for moss, crumble walls, prism walls, lanterns and dwarfs.
- **Playtest instantly** in 1P or 2P, then go straight back into the editor.
- The border and the two starts are always there: the border can't be painted, and placing a start moves it. So every level can be tried out at any time.
- **Fill the cave:** fills the level with a random cave, as a start to build on (`src/sim/levelfill`). There are two styles, *dirt and hollows* and *big caverns*, and gems, boulders, nuts, bombs, walls, each monster, moss, lava and dwarfs each come in the amount *none*, *few*, *some* or *many*. It fills the whole level, or only what's still dirt and not right beside something, so what's been built stays. The starts stay where they are, shut in by dirt; nothing falls before anyone moves, no monster starts within 8 cells of them, and there's a way to the exit. The quota becomes about three quarters of the gems in reach. It doesn't promise that the cave can be won. `F7` replaces the last random cave with another one, as long as nothing has been changed since.
- Undo and redo.
- Save to the "My Levels" pack, which is the folder `mylevels/` next to the exe (not in `assets/`, which a new version replaces). The editor runs the validator and shows the problems it finds, but saves the level anyway, so nobody loses unfinished work; the level list shows it as broken until it's finished.
- `run.bat --edit` opens the game's own levels in this repository. It replays a level's solution after saving, says if that no longer finishes it, and offers to save a finished solo run as the new one.

## 11. Presentation

### Art direction

- 48×48 pixel tiles on a 1280×720 screen: retro arcade, but with plenty of detail and colour. Cartoon style: thick dark outlines, cel shading, expressive faces (eyes on enemies, a smiling look for the buddies), saturated colours.
- No colour limit. Each material uses a ramp of tones whose hue shifts towards blue-violet in the shadows and warm yellow in the highlights.
- Terrain stays calm (it's the backdrop) and comes in a few variants per type, so large areas don't look tiled; objects, enemies and players pop with outlines and stronger contrast.
- Warm, friendly cave palette. Hazards (goo, bombs, enemies) must stand out at a glance from safe tiles.
- Franka and Tilda have contrasting silhouettes and signature colours, so you can always tell them apart even when they're small. Franka is the taller one, with a high blonde ponytail, a red blouse, blue overalls and red sneakers. Tilda is shorter, with two blonde side ponytails, a purple shirt, a green skirt and purple sneakers. Both have the determined, self-assured look of pint-sized action heroines.
- Animations: walk cycles in four directions, dig, push, idle fidgets, death, victory pose; gems glint, moss pulses, the prism wall shimmers, the exit opens.

### HUD

The top 48 px row is the HUD, so the visible playfield is 26⅔×14 tiles. It shows:

- Gems: collected / quota.
- In levels where dwarfs have a chest: what's in it, lit up as soon as that and the collected gems are enough for the quota.
- Time left (if the level has a limit).
- The shared inventory (keys, dynamite).

### Audio

- Music: one tune for the cracktro, one for the menus and one for each pack (its level list and its caves).
- Sound effects: dig, step, push, boulder land, gem collect (separate sounds for emerald and diamond), explosion, door open, exit open, enemy sounds, player death, voices for the buddies and the dwarfs. All of them are listed in [`sound-effects.md`](sound-effects.md).

## 12. Technical design

### Tech stack

- Language: C++20
- Platform: Windows x64
- Framework: SDL3
- Graphics: SDL_Renderer
- Image loading: SDL's built-in PNG loader (SDL 3.4+), so no SDL3_image
- Audio: SDL3_mixer
- Text: SDL3_ttf (with its own FreeType; no HarfBuzz)
- Input: SDL3 Joystick API (plus keyboard)
- Build: CMake with presets (clang-cl through standalone LLVM by default, MSVC as fallback, the same setup as fenris)
- IDE: Visual Studio 2022
- Rendering: 1280×720 logical resolution
- Simulation: fixed timestep, discrete ticks
- Multiplayer: local 2-player co-op
- Networking: none

### Architecture

The simulation knows nothing about SDL, rendering, audio or wall-clock time. It takes inputs per tick and returns the new world state, plus a list of events (things like "a boulder landed at x,y" or "a gem was collected") that the presentation layer turns into sound and animation.

```
src/
├── sim/        Pure C++ game logic, no SDL: grid, tiles, objects, enemies,
│               rules, update order, PRNG, level parsing, replays
├── game/       App and screens: cracktro, menus, level select, play state,
│               highscores
├── platform/   SDL3: window, renderer, input, audio, asset loading
├── editor/     The integrated level editor
└── tools/      Command-line level validator / solution replayer

tests/          Simulation rule tests and solution replays (no SDL)
assets/         graphics/, sfx/, music/, fonts/, levels/
tools/          Python scripts that make the graphics and sounds
```

Logically:

```
Game
 ├── Sim (World)
 │    ├── Grid / TileMap
 │    ├── Objects & Enemies   (explicit per-cell state)
 │    ├── Rules               (movement, gravity, collision, explosions, growth)
 │    └── Events              (output for the presentation layer)
 ├── InputManager
 ├── Renderer
 ├── Audio
 └── LevelManager
```

The world is a tile simulation with explicit object states rather than independent sprites with their own physics:

The types are in `src/sim/tiles.h`, grouped as terrain, objects and enemies.

Static terrain, movable objects, enemies and players are kept apart logically (each cell has a type plus per-object state, such as falling, direction, colour or timer), even though they share one grid.

### Game loop

- The simulation runs at a fixed tick rate (6 Hz). Rendering runs at the display refresh rate.
- An accumulator runs as many sim ticks as are due. The renderer interpolates object positions between the previous and the current tick for smooth motion.
- Input is sampled every frame and latched into the next tick.

### Input and joystick support

SDL3 offers two input APIs:

- Gamepad API: standardized Xbox-style controls (A/B/X/Y, D-pad, triggers).
- Joystick API: raw axes, buttons and hat switches.

The two Competition Pro USB joysticks are classic digital joysticks, and SDL's lower-level Joystick API supports them directly.

`InputManager` (`src/platform/inputmanager.h`):

- Finds the connected joysticks and handles hot-plugging.
- Assigns one joystick to each player, in the order they are plugged in.
- Reads buttons and directions (axes and hats).
- Reads the keyboard as well, at the same time.

`PlayerInput` is the only thing the simulation sees from input, so tests and replays can feed it directly.

### Rendering

- Logical resolution: 1280 × 720 (16:9). Everything is drawn onto a canvas texture of that size, so sprites are always drawn 1:1, and the canvas is then scaled to the window with letterboxing. That's exactly 1.5× on 1080p, 2× on 1440p, 3× on 4K; SDL's "pixel art" scale mode keeps it sharp at in-between scales.
- Tile size: 48 × 48 px.
- Playfield viewport: 26⅔ × 14 tiles below a 48 px HUD. Caves narrower than that are drawn centred.
- Menus and HUD are laid out on a 320 × 240 grid scaled by 3; text is Lilita One (SIL Open Font License, licence in `assets/fonts/`), drawn through SDL_ttf with an ink outline and a drop shadow, capitals sized to the 8-pixel line of that grid; SDL's 8 × 8 debug font stands in if it can't be loaded.
- The fake Amiga cracktro (shown at start-up unless the game is started with `--nocracktro`) also uses Russo One for its scroller (SIL Open Font License, licence in `assets/fonts/`).
- Fullscreen and windowed modes.

### Build and deployment

A portable folder:

```
BoulderBuddies/
├── BoulderBuddies.exe
├── SDL3.dll
├── SDL3_mixer.dll
├── SDL3_ttf.dll
├── settings.ini       (created on first run)
├── highscores.dat     (created on the first win)
├── mylevels/          (caves from the level editor)
├── recordings/        (finished solo runs)
├── LICENSE
└── assets/
    ├── graphics/
    ├── sfx/
    ├── music/
    ├── fonts/
    └── levels/
```

No installer, no internet connection, no external services. SDL supports desktop Windows, including quite old versions, and integrates with CMake. The SDL3 libraries are fetched at pinned versions during the CMake configure step, so a fresh clone builds with `build.bat`.

### Testing

- `tests/` builds a separate executable that links only `sim/`.
- Rule tests: small hand-made grids that check each rule (a boulder rolls off a gem, a bomb explodes on landing, a chain reaction spreads one tick at a time, …).
- Solution replays for every shipped level (see [Validation and solutions](#validation-and-solutions)).

### Code style

Follows the fenris repository:

- A header comment in every file (file name, one-line purpose, more explanation where useful, copyright/licence block).
- `#pragma once`; types in `PascalCase`, functions and variables in `camelCase`, constants as `kName`.
- Four-space indentation, braces on the same line, file-local helpers in an anonymous namespace.
- `/W4` warnings, a `format` CMake target that runs clang-format with the repo's `.clang-format`.
- Comments explain *why*, not *what*.
- No C++ exceptions (`/EHs-c-`, as in fenris). SDL is a C API anyway: errors are return values, and running out of memory just terminates the game.

### Licence

The code is under the MIT licence, the same as fenris, with the same header block in every file.
