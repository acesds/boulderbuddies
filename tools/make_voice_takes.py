"""
make_voice_takes.py - Generates candidates for the buddies' and the dwarf's voices with Qwen3-TTS.

    <python with qwen-tts> tools/make_voice_takes.py MODEL_FOLDER [name ...]

Unlike the sound effect model behind make_sfx.py, this one can say something, in a voice
described in words. MODEL_FOLDER is a copy of
https://huggingface.co/Qwen/Qwen3-TTS-12Hz-1.7B-VoiceDesign; qwen-tts (pip install qwen-tts)
wants an environment of its own, with a CUDA build of torch.

Candidates go to sources/sfx/voices/ (not in git), with a page to listen to them, trimmed
and made as loud as the sounds they would replace.

Part of Boulder Buddies, a retro cave exploration and puzzle game.
Copyright (c) 2026 Alex Schumacher

Licensed under the MIT License; see the LICENSE file for details.
https://opensource.org/licenses/MIT
"""

import argparse
import html
import re

import numpy as np
import torch
from qwen_tts import Qwen3TTSModel

from make_sfx import RATE, REPO, SFX, current, decode, loudness, match_limited, trim, write_page
from trim_sfx import resample, write_wav

OUT = REPO / "sources/sfx/voices"
TAKES = 4
FRANKA = "A bold, bright young girl with a clear, high-pitched, natural child's voice, cartoon adventurer."
TILDA = "A tiny, cheeky little girl with a very high-pitched, small, natural toddler-like child's voice."

# Cute, neither a monster nor a duck. Only what people really say: anything else he reads out.
DWARF = "A small, stout, lovable old dwarf with a gruff, warm, husky low voice, funny character from a cartoon for children."
DEEPER = 2  # semitones he's played back slower by, like a tape (rasp_voice.py does the rest)

GERMAN = ("Ups!", "Hmpf!", "Uff!", "Juhu!", "Hurra!", "Hey!", "Mmh, mmh!", "HUAAAH!", "Hach...", "Haha!", "Iiieh!", "Uaaah!", "Oooh!", "Ohje!", "Chrrrr... püüü...", "Chrrr!")  # the rest is spoken as English

# name: (seconds in the game, voice, how she says it, [what she says, ...])
VOICES = {
    "franka_oops": (0.9, FRANKA, "Startled and surprised, quick, comical, not hurt. A single short exclamation.",
                    ["Oops!", "Ups!", "Uh-oh!", "Whoa!"]),
    "franka_hmph": (0.7, FRANKA, "Sulky and impatient, a short, huffy grunt through the nose with the mouth closed.",
                    ["Hmpf!", "Hmph!", "Hmm!", "Mmpf!"]),
    "tilda_hmph": (0.7, TILDA, "Sulky and grumpy, a short, huffy little grunt through the nose with the mouth closed.",
                   ["Hmpf!", "Hmph!", "Hmm!", "Mmpf!"]),
    "franka_cheer": (1.2, FRANKA, "Overjoyed, cheering loudly in triumph, bright and bouncy, clearly articulated.",
                     ["Yay!", "Yaaay!", "Yippee!", "Juhu!", "Hurra!"]),
    "tilda_cheer": (1.2, TILDA, "Overjoyed, squealing with delight, excited and bouncy, clearly articulated.",
                    ["Yay!", "Yaaay!", "Yippee!", "Juhu!", "Hurra!"]),
    "tilda_oops": (0.9, TILDA, "Startled and surprised, quick, comical, not hurt. A single short exclamation.",
                   ["Oops!", "Ups!", "Uh-oh!", "Whoa!"]),
    "franka_effort": (0.9, FRANKA, "Straining hard, pushing a heavy rock, a short strained groan with a pressed voice.",
                      ["Hnngh!", "Nngh!", "Uff!"]),
    "tilda_effort": (0.9, TILDA, "Straining hard, pushing a heavy rock, a short strained little groan with a pressed voice.",
                     ["Hnngh!", "Nngh!", "Uff!"]),
    "dwarf_grumble": (0.5, DWARF, "Annoyed and sulking, one short huff through the nose with his mouth closed.", ["Hmpf!"]),
    "dwarf_robbed": (0.75, DWARF, "Robbed, baffled and indignant, a short protesting mumble with his mouth almost closed.", ["Mmh, mmh!"]),
    "dwarf_hey": (0.75, DWARF, 'Robbed and indignant, a short protesting "Hey!" in his low, grumbling voice.', ["Hey!"]),
    "dwarf_charge": (1.05, DWARF, "Boiling with rage, he storms off to attack: yells a short, fierce war cry at the top of his lungs, low and rough, full of energy.",
                     ["HUAAAH!"]),
    "dwarf_ahh": (0.9, DWARF, "After a big gulp of beer he breathes out: one short, deep, breathy sigh of relief, content and relaxed, falling.",
                  ["Hach..."]),
    "dwarf_ha": (1.0, DWARF, "Triumphant and gleeful, he got his treasure back: a short, proud, hearty laugh from the belly.", ["Haha!"]),
    "dwarf_death": (1.0, DWARF, "A rock lands on his helmet: a short, comical, astonished cry of dismay, falling in pitch, funny, not in pain.",
                    ["Uaaah!", "Oooh!", "Ohje!", "Uff!"]),
    "dwarf_snore": (1.6, DWARF, "Fast asleep, snoring peacefully with a deep, rattling, comical snore, then he breathes out softly.",
                    ["Chrrrr... püüü...", "Chrrr!"]),
}


def main():
    parser = argparse.ArgumentParser(description="Generate voice candidates with Qwen3-TTS VoiceDesign.")
    parser.add_argument("model", help="folder of the Qwen3-TTS VoiceDesign model")
    parser.add_argument("names", nargs="*", metavar="name", help=f"which sounds (default all): {', '.join(VOICES)}")
    args = parser.parse_args()
    unknown = set(args.names) - set(VOICES)
    if unknown:
        parser.error(f"unknown sound: {', '.join(sorted(unknown))}")

    (OUT / "raw").mkdir(parents=True, exist_ok=True)
    model = Qwen3TTSModel.from_pretrained(args.model, device_map="cuda:0", dtype=torch.bfloat16,
                                          attn_implementation="sdpa")
    rows = []
    for name in args.names or VOICES:
        length, voice, manner, texts = VOICES[name]
        target = loudness(decode(SFX / current(name)))
        batch = [text for text in texts for _ in range(TAKES)]
        torch.manual_seed(1)
        # A short word takes a few dozen tokens (12 a second); the limit stops one that rambles.
        sounds, rate = model.generate_voice_design(text=batch, language=["German" if t in GERMAN else "English" for t in batch],
                                                   instruct=[f"{voice} {manner}"] * len(batch), max_new_tokens=48)
        cells = [f'<p><button data-f="../../../assets/sfx/{current(name)}">current</button></p>']
        for i, (text, x) in enumerate(zip(batch, sounds)):
            take = i % TAKES + 1
            file = f"{name}_{re.sub('[^a-z]', '', text.lower())}_{take}.wav"
            x = np.asarray(x, float)
            x = resample(x, round(len(x) * RATE / rate * (2 ** (DEEPER / 12) if voice == DWARF else 1)))
            write_wav(str(OUT / "raw" / file), x, RATE)
            whole = trim(x, 10)
            out = match_limited(trim(x, length), target)
            write_wav(str(OUT / file), out, RATE)
            print(f"{file:32} {len(whole) / RATE:.2f} s{' CUT to' if len(whole) > len(out) + 100 else ''} {len(out) / RATE:.2f} s")
            if take == 1:
                cells.append(f"<p><b>{html.escape(text)}</b>")
            cells.append(f'<button data-f="{file}">{take}</button>')
        rows.append(f"<h2>{name}</h2>{''.join(cells)}")
    write_page(OUT, rows)
    print(f"listen: {OUT / 'index.html'}")


if __name__ == "__main__":
    main()
