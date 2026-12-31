# Level file format

Levels are plain text files in a pack's folder in `assets/levels/` (such as `assets/levels/01-down-below/`), one level per file, with the extension `.txt`. Each pack folder also holds a `pack.ini` with the pack's name (`name = Down Below`, and `name_de = Tief unten` for German); the game lists the packs and the levels in each by folder and file name. A pack's music is `assets/music/world-NN.ogg`, NN being its folder's number plus one. They're meant to be readable and editable in any text editor. The level editor writes the same format, to `mylevels/` next to the exe; saving a level there changes only the settings that changed and the map, and keeps the comments.

Check a level with the validator:

```
build\bin\Release\levelcheck.exe assets\levels
```

## Example

```
# A gentle first cave.
name  = First Steps
quota = 10
time  = 120

map:
####################
#1.....o....*.....X#
#2...o.o...........#
#......*...ooo.....#
#..===.....*d*.....#
#..=*=.............#
#..===...o.o.o.....#
#........*.*.*.....#
#....  .........o..#
#....  ........o*o.#
#..d...............#
#.......*.....===..#
#.............=c=..#
####################
```

## Header

The header is a list of `key = value` lines, followed by a line `map:`. In the header, `#` starts a comment, so names can't contain `#`. Blank lines are ignored.

| Key | Required | Default | Meaning |
|---|---|---|---|
| `name` | yes | | The level's name, up to 32 characters. |
| `name_de` | no | | The name in German, up to 32 characters. Without it, `name` shows in German too. |
| `hint` | no | | A line or two for the player, up to 160 characters, on one line in the file. It shows under the level name when the level starts (not when it's tried again), and from the pause menu's Hint item. The `#` comments above the header are for level designers and are never shown. |
| `hint_de` | no | | The hint in German, up to 160 characters. Without it, `hint` shows in German too. Save the file as UTF-8, for the umlauts. |
| `quota` | yes | | Gems needed to open the exit (emerald 1, diamond 3, star opal 5). `0` opens it straight away. |
| `time` | no | `0` | Time limit in seconds; `0` means no limit. |
| `seed` | no | `1` | Seed for the simulation's random numbers (crumbling walls, moss growth, Nibbler turns, dwarfs' naps). |
| `moss_max` | no | `0` | Glowmoss turns to boulders when it grows past this many cells; `0` means no limit. |
| `moss_grow` | no | `spread` | How glowmoss spreads: `spread` grows into the empty cave and dirt next to it and also drips; `dirt` grows only into the dirt next to it (never into the open cave) and also drips; `drip` only lets drops fall (which become moss where they land). Moss that can't spread any more (with `drip` and `dirt`: also no room below to drip anywhere) hardens into emeralds. |
| `moss_harden` | no | `all` | When glowmoss hardens: `all` hardens all of it together, once none of it can spread any more (one patch still growing anywhere holds back the rest); `each` lets every patch (moss cells joined side by side) harden on its own as soon as it's shut in, and `moss_max` then counts each patch on its own too, so only a patch that has grown too big turns into boulders. |
| `moss_time` | no | `12` | How slowly glowmoss grows: each moss cell grows on average once in this many seconds (1 to 999); `0` is a flood: the moss surges on at about two cells a second, and washes over emeralds and diamonds too, so only rocks and walls stop it (unless it only grows into dirt). Dripping isn't affected. |
| `flood_ticks` | no | `2` | In a flood (`moss_time = 0`), how many ticks (6 a second) the moss takes to creep into the next cell (1 to 60). A little time goes by before each, so 2 is about two cells a second, 5 about one. |
| `drip_time` | no | `6` | How often glowmoss drips: each moss cell with room below lets a drop fall on average once in this many seconds (1 to 999); `0` means it never drips, so a trench is always enough to shut in moss that only grows into dirt. |
| `crumble_time` | no | `8` | How often crumble walls crumble: each one with room below drops a boulder on average once in this many seconds (1 to 999). |
| `prism` | no | `10` | How many seconds a prism wall stays active once something falls on it. |
| `lantern_time` | no | `10` | How many seconds a lantern burns once it's lit (1 to 999). |
| `lantern_range` | no | `8` | How far away a burning lantern lures Termites, Flutters and Glimmerbugs, in tiles (1 to 99). |
| `dwarf_anger` | no | `20` | How many seconds a furious dwarf chases the player before he gives up (0 to 999; 0: he never does). |
| `dwarfs` | no | `awake` | `asleep`: the dwarfs sleep from the start, until a noise wakes them. (Noise wakes sleeping dwarfs in every level: a boulder or nut landing or an explosion within 8 tiles, walls or not.) |
| `chest_gems` | no | `0` | How many gems are in every chest from the start (0 to 999). |
| `termites` | no | `direct` | How Termites chase: `direct` goes the way that's farther first (up or down, or left or right); `sideways` always goes left or right first, until they're straight above or below the player, so they're easier to hit. |
| `surprise` | no | all empty | What a crushed Nibbler leaves behind: three rows of three map characters, separated by `/`, e.g. `*.*/.d./*.*`. Spaces count as empty cells. |

Unknown keys and keys set twice are errors, so typos don't go unnoticed.

## Map

Every line after `map:` is one row of the level, one character per tile. All rows must have the same width. Blank lines at the end are ignored.

- Size: from 20 × 14 up to 256 × 256 tiles. The screen shows 26⅔ × 14 tiles; a smaller cave is drawn centred.
- The outer border must be bedrock (`#`). Because the border always ends in `#`, editors that strip trailing spaces can't break a row.
- Exactly one `1` and one `2`: the players' start positions. Every level needs both, since every level can be played in 2P. In 1P, `2` is just empty cave.
- At least one exit (`X`).
- The level must be able to produce at least `quota` gems. Gems are counted from emeralds, diamonds, star opals, nuts, hard nuts (5), what's in the chests from the start, Glimmerbugs (8 emeralds + 1 diamond each) and Nibblers (their surprise pattern). In a level with a prism wall, every boulder, nut and emerald counts as a diamond, since the prism can turn it into one. A level with both a prism wall and a crumble wall always passes, since crumble walls drop boulders without end. A level with glowmoss (or a moss drop, which becomes moss) always passes this check, because moss can turn into any number of emeralds.

`levelcheck` also prints **warnings**: things that play fine but don't look right. They never stop a level from being played or the level test from passing.

- Lava (`~`) with something other than bedrock or more lava beside or under it. A pool needs a solid rim of bedrock.

## Tile legend

| Char | Tile | | Char | Tile |
|---|---|---|---|---|
| ` ` (space) | Empty cave | | `o` | Boulder |
| `.` | Dirt | | `*` | Emerald |
| `#` | Bedrock | | `d` | Diamond |
| `=` | Brick wall | | `n` | Nut |
| `%` | Crumble wall | | `@` | Bomb |
| `?` | Ghost wall | | `!` | Dynamite |
| `:` | Quicksand (looks a lot like dirt) | | `i` | Lantern |
| `O` | Quicksand with a boulder hidden in it: looks just like `:`, drops its boulder once there's room below | | | |
| `m` | Glowmoss | | | |
| `;` | Dripping moss: glowmoss that only drips, never grows | | | |
| `$` | Prism wall | | `r` `y` `g` `b` | Key: red, yellow, green, blue |
| `~` | Goo pool (lava) | | `R` `Y` `G` `B` | Door: red, yellow, green, blue |
| `X` | Exit | | `T` | Termite |
| `1` `2` | Player 1 / Player 2 start | | `F` | Flutter |
| `,` | Moss drop | | `L` | Glimmerbug |
| `u` | Star opal (5 gems) | | `N` | Nibbler |
| `h` | Hard nut: takes two knocks, has a star opal inside | | `D` | Dwarf: collects gems, cracks nuts, chases thieves |
| `C` | Chest: where the nearest dwarfs take their gems | | `K` | The dwarf king: a dwarf with a crown, otherwise like the others |

Line endings can be LF or CRLF.

## Solutions

A level can have a recorded solution next to it, with the same name and the extension `.solution` (`00-01-dig-in.txt` → `00-01-dig-in.solution`). `levelcheck` and the tests replay it as Player 1 alone and fail if it doesn't finish the level. It is plain text, one character per tick:

| Char | Input | | Char | Input |
|---|---|---|---|---|
| `.` | nothing | | `U` `D` `L` `R` | reach up / down / left / right (action + direction) |
| `u` `d` `l` `r` | step up / down / left / right | | `*` | action alone (dynamite drops when it's let go) |

A number after a character repeats it: `r4` is `rrrr`. Whitespace is ignored and `#` starts a comment that runs to the end of the line. The game saves every finished solo run in this format to `recordings/` next to the exe; `levelcheck --show` prints the cave as a solution leaves it.

## Designing levels

What has worked so far, mostly learned from playtesting:

- **One idea per level:** a trick, a timing, a gem factory. No filler caves, and our own layouts, never those of other games.
- **Every level can be won alone**, and has a recorded solution. A second player makes it easier, but is never needed.
- **No waiting.** Busy caves and chases are fun; standing about for something to happen isn't. Doing nothing must not win gems either.
- **Give first-timers time:** a calm start, room to look around, and a hint that names the trick.
- **General rules only.** A level can change a setting, but no rule is made for one level.
- **Nobody gets shut in for good.** Look for a rock or a Termite outside the only way out; two ways out, or a stone roof over the door, prevent it.
- **Every door has a key,** and an empty cell on both sides.
- **The quota:** at first, about three quarters of the gems that can really be had. People collect a lot more than you'd think.
- **Dwarfs:** one chest for all of them is best. Keep them busy with plenty of nuts, and dynamite scarce, or blowing them up is the easiest way. A stick of dynamite in a narrow way in keeps them out until a buddy takes it.
- **Use the space:** side passages with something to find make a big cave worth exploring.
