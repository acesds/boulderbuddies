# Boulder Buddies — Sound effects

A worksheet for generating the sound effects: what each one is for, when the game
plays it, and a prompt for the AI sound generator. Generate, listen in context, and
fill in the **Status** column (e.g. `done`, `redo: too long`, `v2`).

## How to generate

**Style.** Add this to the end of every prompt (except the voices, see below), so
the sounds belong together:

> Cartoon retro arcade game sound effect, warm and friendly, clean and punchy, mono,
> no music, no voices, no background noise.

**Voices.** Add this to the end of every voice prompt:

> Cartoon video game character voice, a cheerful young girl, non-verbal (no real
> words), clean recording, mono, no music, no background noise.

**Keep it short.** The game runs at 6 ticks per second: a player can step, dig or
collect up to 6 times a second, so those sounds must be short (see the length column)
and start right away. Trim any silence at the start; a late sound feels laggy.

**Variants.** Sounds that repeat a lot (steps, digging, landing) get 2–3 variants
(`dig_1`, `dig_2`, `dig_3`); the game picks one at random so they don't sound
mechanical. Generate the same prompt several times and keep the best ones, or make
variants from one sound with `tools/trim_sfx.py --pitch` (a semitone or two up or
down is enough).

**Files.** WAV, put in `assets/sfx/` under the names below (`emerald_land.wav`).
Generators can't make really short sounds: they pad them with silence before and a
long quiet tail after. Tidy each one up with

    python tools/trim_sfx.py generated.wav assets/sfx/name.wav --length 0.3

which cuts the silence before the sound, ends it where it has faded out (or at
`--length` seconds, with a short fade), mixes it to mono and normalizes the peak to
−1 dBFS. Without the output file it only reports what it would cut.

**Locally.** `tools/make_sfx.py` generates candidates with Stable Audio 3 on the own GPU,
through ComfyUI: it trims them, matches their loudness to the current sound and makes a
page to compare them. Copy the picked ones to `assets/sfx/`. The takes behind the current
sounds aren't kept, so `make_placeholder_sfx.py` and `make_voices.py`, which overwrite some
of them, can only be undone with git.

**Voices.** `tools/make_voice_takes.py` does the same for the buddies' voices with Qwen3-TTS,
which can speak ("Hmpf!") in a voice described in words.

**Trigger** names the simulation event (`EventType` in `src/sim/world.h`) that plays
the sound. *No event yet* means the game has to notice it some other way, or the
event still has to be added.

## Players

| # | File | Plays when | Trigger | Length | Prompt | Status |
|---|---|---|---|---|---|---|
| 1 | `step_1..3` | A player walks into an empty cell | a player moved without digging, collecting or pushing | ≤ 0.12 s | A single soft footstep of a small sneaker on gritty cave floor, light and quick. | placeholder: `tools/make_placeholder_sfx.py` |
| 2 | `dig_1..4` | A player digs without moving (Fire + direction) | `Dug` (reach) | ≤ 0.2 s | A soft swish of loose earth scooped aside, like a wing beat, with a faint low thump. | done: `tools/make_sfx.py` (Stable Audio 3 medium 2, variants by pitch) |
| 2b | `dig_walk_1..6` | A player walks into dirt, digging on the way | `Dug` (moving) | ≤ 0.12 s | One soft, quick swish of loose earth brushed aside, airy and quiet, pleasant when repeated many times. | placeholder: `tools/make_placeholder_sfx.py` |
| 3 | `push` | A player pushes a boulder or bomb | `Pushed` | ≤ 0.3 s | A heavy round stone being shoved one step across a rocky floor, a short grinding scrape with a low thud. | done: `tools/make_sfx.py` (Stable Audio 3 medium 1) |
| 4 | `leash_bump` | A move is blocked by the leash | `LeashBlocked` | ≤ 0.25 s | A soft rubbery boing, like bumping into an invisible elastic band, gentle and a little comical. | placeholder: `tools/make_placeholder_sfx.py` |
| 5 | `dynamite_place` | A player sets down lit dynamite | `DynamitePlaced` | ≤ 0.4 s | A bundle of dynamite set down on stone with a light tap, then a match strike and a fuse catching with a crackling fizz. | placeholder: `tools/make_placeholder_sfx.py` |
| 6 | `fuse_loop` | While lit dynamite burns (loops) | lit dynamite on screen | 1–2 s, seamless loop | A burning fuse fizzing and sputtering with tiny crackling sparks, steady, seamless loop. | done: `tools/make_sfx.py` (Stable Audio 3 medium 2, looped with a crossfade) |
| 7 | `lantern_light` | A player lights a lantern | `LanternLit` | ≤ 0.8 s | An old oil lantern being lit: a small whoomph of a flame catching, then a warm, soft bell chime. | placeholder: `tools/make_placeholder_sfx.py` |
| 7b | `lantern_out` | A lantern goes out | `LanternOut` | ≤ 0.6 s | An old oil lantern going out: the flame splutters twice and dies in a soft puff. | placeholder: `tools/make_placeholder_sfx.py` |
| 8 | `death_poof` | A player is struck and vanishes | `PlayerDied` | ≤ 0.6 s | A cartoon poof: a startled boing and a soft puff of smoke, comical rather than violent, ending in a little descending whistle. | placeholder: `tools/make_placeholder_sfx.py` |
| 9 | `respawn` | Unused: rewinding was dropped | — | ≤ 0.8 s | Magical sparkles rising: a quick upward glissando of twinkling chimes ending in a bright ping. | placeholder: `tools/make_placeholder_sfx.py` |
| 10 | `exit_enter` | A player walks into the open exit | `PlayerExited` | ≤ 1 s | A shimmering magical whoosh, like stepping through a glowing doorway of light, with glittering chimes trailing off. | placeholder: `tools/make_placeholder_sfx.py` |

## Collecting

| # | File | Plays when | Trigger | Length | Prompt | Status |
|---|---|---|---|---|---|---|
| 11 | `collect_emerald` | A player picks up an emerald | `Collected` (Emerald) | ≤ 0.35 s | Picking up a green gemstone: a bright, glassy two-note chime going up, clear and satisfying. | placeholder: `tools/make_placeholder_sfx.py` |
| 12 | `collect_diamond` | A player picks up a diamond (worth 3) | `Collected` (Diamond) | ≤ 0.6 s | Picking up a precious diamond: a sparkling three-note arpeggio of crystal chimes going up, brighter and richer than a small gem, with a glittering shimmer at the end. | placeholder: `tools/make_placeholder_sfx.py` |
| 13 | `collect_key` | A player picks up a key | `Collected` (Key) | ≤ 0.4 s | Picking up an old iron key: a metallic jingle of a key on a ring, then a short happy chime. | placeholder: `tools/make_placeholder_sfx.py` |
| 14 | `collect_dynamite` | A player picks up dynamite | `Collected` (Dynamite) | ≤ 0.35 s | Picking up a bundle of dynamite sticks: a papery cardboard rustle and a soft wooden clack, with a short cheeky pluck. | placeholder: `tools/make_placeholder_sfx.py` |

## Falling things

| # | File | Plays when | Trigger | Length | Prompt | Status |
|---|---|---|---|---|---|---|
| 15 | `boulder_land_1..3` | A boulder lands | `Landed` (Boulder) | ≤ 0.4 s | A heavy round boulder dropping onto a stone cave floor: a deep, solid thud with a short rumble and a few pebbles. | done: `tools/make_sfx.py` (Stable Audio 3 medium 2, variants by pitch) |
| 16 | `emerald_land` | An emerald lands | `Landed` (Emerald) | ≤ 0.3 s | A gemstone dropping onto stone: a hard glassy clink with a small ringing tail. | done |
| 16b | `diamond_land` | A diamond lands | `Landed` (Diamond) | ≤ 0.3 s | Made from `emerald_land`: 5 semitones higher, with a quiet copy an octave above that for sparkle. | done |
| 17 | `nut_land` | A stone nut lands | `Landed` (Nut) | ≤ 0.3 s | A hard, knobbly stone nut dropping onto rock: a hollow, woody knock. | placeholder: `tools/make_placeholder_sfx.py` |
| 18 | `nut_crack` | A boulder or a dwarf cracks a nut into an emerald | `Cracked` | ≤ 0.5 s | A hard nut shell cracking open under a heavy stone: a sharp crack and crumble, then a small glassy chime as a gem is revealed. | done: `tools/make_sfx.py` (Stable Audio 3 medium, the synthesized one reworked) |
| 18b | `diamond_smash` | A falling boulder smashes a diamond | `Smashed` | ≤ 0.5 s | A diamond shattering under a heavy stone: a hard crack and a spray of tinkling glass shards. | done: `tools/make_sfx.py` (Stable Audio 3 medium, the synthesized one reworked) |

## Explosions

| # | File | Plays when | Trigger | Length | Prompt | Status |
|---|---|---|---|---|---|---|
| 19 | `explosion` | A bomb, dynamite or an enemy explodes | `Exploded` | 0.8–1.2 s | A cartoon explosion in a cave: a punchy boom with a crackle of fire and rocks rattling down afterwards, big but not harsh. | placeholder: `tools/make_placeholder_sfx.py` |
| 20 | `glimmerbug_burst` | A Glimmerbug bursts into gems | `Exploded` at a Glimmerbug | ≤ 1 s | A small pop followed by a shower of tinkling gemstones scattering, like a handful of crystals tossed onto stone, magical and rewarding. | done: `tools/make_sfx.py` (Stable Audio 3 small, reworked twice) |

Chain reactions can set off many explosions in one tick: the game should play the
sound once per tick, not once per explosion.

## Terrain

| # | File | Plays when | Trigger | Length | Prompt | Status |
|---|---|---|---|---|---|---|
| 21 | `crumble` | A crumble wall drops a boulder | `Crumbled` | ≤ 0.6 s | Old bricks crumbling: a dry crack and a trickle of grit and small stones falling out of a wall. | done: `tools/make_sfx.py` (Stable Audio 3 small 3) |
| 22 | `ghost_reveal` | A player bumps into a ghost wall and reveals it | `GhostRevealed` | ≤ 0.6 s | A hidden wall appearing out of thin air: a soft, spooky shimmer with a low hollow knock, more curious than scary. | placeholder: `tools/make_placeholder_sfx.py` |
| 23 | `sink` | Something sinks into quicksand | `Sank` | ≤ 0.6 s | Something heavy plopping into wet sand and slowly sinking: a soft sandy plop and a gloopy, sliding sigh. | placeholder: `tools/make_placeholder_sfx.py` |
| 24 | `goo_swallow` | Goo swallows something | `Swallowed` | ≤ 0.6 s | A bubbling pool of thick green slime gulping something down: a deep gloopy gulp and a couple of bubbles popping, gross but funny. | done: `tools/make_sfx.py` (Stable Audio 3 medium 4) |
| 25 | `prism_transform` | An object passes through a prism wall and changes | `Transformed` | ≤ 0.8 s | A magical crystal transformation: a rising shimmering sweep through a glass prism with a bright twinkling sparkle at the end. | done: `tools/make_sfx.py` (Stable Audio 3 medium, glass harp) |
| 26 | `moss_drip` | Glowmoss lets a drop go | `Dripped` | ≤ 0.3 s | A single thick drop of glowing slime pulling loose and falling: a soft, wet, stretchy plip. | placeholder: `tools/make_placeholder_sfx.py` |
| 27 | `moss_splash` | A moss drop lands and becomes moss | `Splashed` | ≤ 0.4 s | A thick blob of slime splatting onto stone: a short wet splat with a faint fizzy sizzle. | placeholder: `tools/make_placeholder_sfx.py` |
| 28 | `moss_harden_gems` | Enclosed glowmoss turns into emeralds | `MossHardened` (Emerald) | ≤ 1.2 s | Glowing moss crystallising into gemstones: a rising wave of crackling ice-like crystal forming, ending in a cluster of bright glassy chimes. | placeholder: `tools/make_placeholder_sfx.py` |
| 29 | `moss_harden_stone` | Glowmoss grew too big and turns into boulders | `MossHardened` (Boulder) | ≤ 1.2 s | Soft moss hardening into solid rock: a low grinding creak of stone setting, ending in a dull heavy thunk. | placeholder: `tools/make_placeholder_sfx.py` |
| 51 | `moss_creep` (3 variants) | Glowmoss starts creeping into the next cell, under a second before it takes it (at most every 2 seconds, always when it creeps into a buddy's cell) | `MossCreeping` | ≤ 0.5 s | Glowing slime starting to ooze into a new spot: a soft, wet, stretchy squelch swelling up, with a slow gloopy rise and a couple of tiny wet pops. Quiet and a little creepy; it plays often. | placeholder: `tools/make_placeholder_sfx.py` |

## Doors and the exit

| # | File | Plays when | Trigger | Length | Prompt | Status |
|---|---|---|---|---|---|---|
| 31 | `door_open` | A buddy goes through a key door | `WentThroughDoor` | ≤ 0.8 s | An old wooden door being unlocked: a heavy iron key turning in a lock with a clunk, then a short creak of old hinges. | done: `tools/make_sfx.py` (Stable Audio 3 medium 1) |
| 32 | `exit_open` | The gem quota is reached and the exit opens | `LiftOpened` | 1–1.5 s | A magical stone archway lighting up: a warm, swelling shimmer of golden light with a cascade of glittering chimes, triumphant but gentle. | placeholder: `tools/make_placeholder_sfx.py` |

## Enemies

Enemies die in explosions (see #19, #20). These give them a voice of their own.

| # | File | Plays when | Trigger | Length | Prompt | Status |
|---|---|---|---|---|---|---|
| 33 | `nibbler_eat` | A Nibbler eats a gem | `Eaten` | ≤ 0.4 s | A small cartoon critter crunching a gemstone: a quick greedy nom-nom with a glassy crunch. | done: `tools/make_sfx.py` (Stable Audio 3 medium, through the Amiga effect of `make_yamyam.py`) |
| 33b | `nibbler_yam_1..4` | Nibblers on screen move (one of them now and then: every 1–4 s, every 1–2 s in a crowd) | enemy moved | 0.46 s | "Yam, yam": a cute little monster with a childlike voice, very nasal and robotic, like a 1980s Amiga sample (8-bit, 11 kHz, A500 filter). | done: `tools/make_yamyam.py` (also writes a four-syllable loop, `yamyam.wav`) |
| 34 | `termite_walk_1..3` | A Termite on screen moves | enemy moved | ≤ 0.15 s | A little termite scurrying: its mandibles clicking "chk-chk" with a scratchy chitter. | placeholder: `tools/make_placeholder_sfx.py` |
| 35 | `flutter_flap_1..3` | A Flutter (moth) on screen moves (every third step) | enemy moved | ≤ 0.5 s | A small moth fluttering slowly: a few soft, papery wing beats, each a little "fff" of air. | placeholder: `tools/make_placeholder_sfx.py` |
| 36 | `glimmerbug_patter_1..3` | A Glimmerbug on screen moves | enemy moved | ≤ 0.17 s | A shiny beetle scuttling: the rapid pattering of many tiny, hard feet on stone, three at a time. | placeholder: `tools/make_placeholder_sfx.py` |

## The Dwarf Kingdom

The dwarf is cute: gruff, but neither a monster (too deep) nor Donald Duck (a fast flutter).
He only says what people really say ("Hmpf!", "Hey!"); a speech model reads anything else out
loud. The noises nobody would write down are synthesized.

| # | File | Plays when | Trigger | Length | Prompt | Status |
|---|---|---|---|---|---|---|
| 52 | `dwarf_grumble` | His way is blocked (at most every 2 s) | `DwarfGrumbled` | ≤ 0.5 s | "Hmpf!", annoyed and sulking. What rang on after it is turned down. | done: `tools/make_voice_takes.py` (Qwen3-TTS) |
| 53 | `dwarf_hey` | He has seen the chest robbed, and shakes his fists | `DwarfFurious` | ≤ 0.75 s | "Hey!", gruff and protesting. | done: `tools/make_voice_takes.py` (Qwen3-TTS), made darker and raspier by `tools/rasp_voice.py` |
| 53b | `dwarf_charge` | A second later he sets off after the player | `DwarfSetOff` | ≤ 0.8 s | "Huaaah!", a fierce, rough battle cry. | done: `tools/make_voice_takes.py` (Qwen3-TTS), made darker and raspier by `tools/rasp_voice.py` |
| 53c | `dwarf_robbed` | A gem is snatched from under his nose | `DwarfRobbed` | ≤ 0.75 s | "Mmh!", indignant, mumbled into his beard. | done: `tools/make_voice_takes.py` (Qwen3-TTS), made darker and raspier by `tools/rasp_voice.py` |
| 55 | `dwarf_ha` | A second and a half after he has struck a buddy down | `DwarfStruck` | ≤ 1.2 s | "Ha ha ha ha!", a triumphant laugh, without the breath before and between. | done: `tools/make_voice_takes.py` (Qwen3-TTS), made darker and raspier by `tools/rasp_voice.py` |
| 56 | `dwarf_ahh` | He puts his mug down (every other time round) | idle dwarf on screen | ≤ 0.9 s | "Hach…", a sigh of relief. | done: `tools/make_voice_takes.py` (Qwen3-TTS), made darker and raspier by `tools/rasp_voice.py` |
| 56b | `dwarf_gulp` | He drinks | idle dwarf on screen | ≤ 0.8 s | Two quick, big gulps, with beer pouring. | done: `tools/make_sfx.py` (Stable Audio 3, gulps and pouring mixed) |
| 57 | `dwarf_hiccup` | He hiccups after his beer | idle dwarf on screen | ≤ 0.3 s | A quick jump up in pitch, cut off with a pop. Quiet. | done: `tools/make_dwarf_voice.py`, reworked by Stable Audio 3 medium (strength 0.4) |
| 58 | `dwarf_strike` (2 variants) | His pickaxe strikes a buddy down | `DwarfStruck` | ≤ 0.5 s | A meaty cartoon thwack with a squish; the other is a wet splat. | done: `tools/make_sfx.py` (Stable Audio 3; the first is a deep blow and a squish mixed) |
| 58b | `dwarf_death` | A dwarf dies (`death_poof` follows) | `DwarfDied` | ≤ 0.8 s | "Oooh!", astonished, falling in pitch. | done: `tools/make_voice_takes.py` (Qwen3-TTS), made darker and raspier by `tools/rasp_voice.py` |
| 58c | `dwarf_snore` | He naps, once a breath | idle dwarf on screen | ≤ 1.2 s | A comical snore. Quiet. | done: `tools/make_sfx.py` (Stable Audio 3 medium) |
| 58d | `dwarf_pat` | He pats a monster on the head, each time his hand comes down | patting dwarf on screen | ≤ 0.15 s | One gentle, bouncy pat on a soft round head. Quiet. | done: `tools/make_sfx.py` (Stable Audio 3 medium, rubber 4) |
| 59 | `chest_fill` | He empties his sack into the chest | `ChestFilled` | ≤ 0.5 s | `emerald_land` at three pitches, plink, plonk, plink, on a wooden knock. | done: `tools/make_dwarf_voice.py` |
| 60 | `chest_empty` | A player empties the chest | `ChestEmptied` | ≤ 0.9 s | An old wooden chest creaks open and a heap of gems is scooped out. | done: `tools/make_sfx.py` (Stable Audio 3 medium 1) |
| 62 | `collect_opal` | A player picks up a star opal | `Collected` (StarOpal) | ≤ 1 s | A quick rising arpeggio of warm crystal bells with a long shimmering sparkle. | done: `tools/make_sfx.py` (Stable Audio 3 medium 3) |
| 63 | `nut_knock` | The first knock on a hard nut, which only cracks it | `Cracked` (HardNut) | ≤ 0.4 s | A hollow knock on stone. | done: `tools/make_sfx.py` (Stable Audio 3 medium 2) |
| 64 | `nut_open` | The second knock, which opens it | `Cracked` (StarOpal) | ≤ 0.5 s | The same knock with one sharp crack. | done: `tools/make_sfx.py` (Stable Audio 3, three takes mixed with `boulder_land_1`) |

## Franka and Tilda

Each buddy has her own little voice. Use the voice style line above, and give each
her own character: **Franka** is the fearless adventurer (bold, bright, a bit loud),
**Tilda** the clever explorer (quick, cheeky, a bit higher). Generate both from the
same prompt with the character added, e.g. "... Franka: bold and bright."

| # | File | Plays when | Trigger | Length | Prompt | Status |
|---|---|---|---|---|---|---|
| 37 | `franka_oops` / `tilda_oops` | She is struck (before the puff) | `PlayerDied` | ≤ 0.6 s | A short startled "whoa!" yelp of surprise, comical, not hurt. | done: `tools/make_voice_takes.py` (Qwen3-TTS) |
| 38 | `franka_tada` / `tilda_tada` | Unused: rewinding was dropped | — | ≤ 0.6 s | A happy little "ta-da!"-like sing-song sound, proud and cheerful. | placeholder: `tools/make_voices.py` (synthesized) |
| 39 | `franka_cheer` / `tilda_cheer` | She goes through the exit / the level is complete | `PlayerExited` | ≤ 1 s | A joyful short cheer of victory, like "yay!", excited and bouncy. | done: `tools/make_voice_takes.py` (Qwen3-TTS) |
| 40 | `franka_hmph` / `tilda_hmph` | She is held back by the leash | `LeashBlocked` | ≤ 0.4 s | A short impatient "hmph!" grunt, a little grumpy, playful. | done: `tools/make_voice_takes.py` (Qwen3-TTS) |
| 41 | `franka_effort` / `tilda_effort` | She pushes something heavy (now and then, not every push) | `Pushed` | ≤ 0.4 s | A short effort grunt, like "hnngh!", pushing something heavy. | done: `tools/make_voice_takes.py` (Qwen3-TTS) |

## Level and menus

| # | File | Plays when | Trigger | Length | Prompt | Status |
|---|---|---|---|---|---|---|
| 42 | `level_complete` | The "well done" box appears | level result: complete | 2–3 s | A short, happy victory jingle on bright chiptune-style bells and marimba, rising to a triumphant final chord. | done: `tools/make_sfx.py` (Stable Audio 3 medium 4) |
| 43 | `level_failed` | A buddy was struck, or the time ran out | level result: failed | 1.5–2.5 s | A short, gentle "oh no" jingle: a few descending, wobbly notes ending in a soft comical plonk, sad but friendly. | placeholder: `tools/make_placeholder_sfx.py` |
| 44 | `clock_tick` | Each second of the last 10 seconds | clock in the last 10 seconds | ≤ 0.15 s | A single crisp clock tick, like a small wooden clock, slightly urgent. | placeholder: `tools/make_placeholder_sfx.py` |
| 45 | `time_up` | The time runs out | `TimeUp` | ≤ 1.2 s | An alarm clock bell ringing briefly, then a deflating cartoon wah-wah. | placeholder: `tools/make_placeholder_sfx.py` |
| 46 | `menu_move` | Moving between menu items | menu | ≤ 0.1 s | A tiny soft click, like a pebble tapped on stone. | placeholder: `tools/make_placeholder_sfx.py` |
| 47 | `menu_select` | Choosing a menu item | menu | ≤ 0.3 s | A bright, short confirmation chime with a little sparkle. | placeholder: `tools/make_placeholder_sfx.py` |
| 48 | `menu_back` | Going back / cancelling | menu | ≤ 0.25 s | A soft, low two-note chime going down. | placeholder: `tools/make_placeholder_sfx.py` |
| 49 | `pause` | Pausing and resuming the game | menu | ≤ 0.3 s | A soft muffled whoosh with a gentle bell, like time being put on hold. | placeholder: `tools/make_placeholder_sfx.py` |
| 50 | `cave_ambience` | Quietly behind the music, now and then in a level (every 20–50 s) | always | 15–30 s, with a soft fade in and out | Quiet, calm cave ambience: distant water drips echoing in a large cavern, a faint low wind or air movement, a very soft deep rumble, the odd tiny pebble trickle far away. No music, no voices, no animals, nothing sudden or loud; mysterious but friendly, for a children's game. | dropped for now: a generated try didn't sound good in the game |
