"""
make_sfx.py - Generates sound effect candidates with Stable Audio 3, through ComfyUI.

    python tools/make_sfx.py [name ...]

Makes candidates and a page to compare them; copy the picked ones to assets/sfx/.

Needs a running ComfyUI (--url, by default http://127.0.0.1:8188) with these files from
https://huggingface.co/Comfy-Org/stable-audio-3 in its models folder:
    checkpoints/stable_audio_3_medium.safetensors, checkpoints/stable_audio_3_small_sfx.safetensors,
    text_encoders/t5gemma_b_b_ul2.safetensors

Candidates go to sources/sfx/candidates/ (not in git); listen to them on its index.html. Each
is trimmed to its length in the game and made as loud as the sound it would replace.
A recipe is either a prompt alone, or a prompt and a strength: then the model reworks the
current sound instead of starting from nothing (0 keeps it, 1 ignores it). Layers are
mixed from the takes afterwards.

Needs numpy, and ffmpeg on the PATH.

Part of Boulder Buddies, a retro cave exploration and puzzle game.
Copyright (c) 2026 Alex Schumacher

Licensed under the MIT License; see the LICENSE file for details.
https://opensource.org/licenses/MIT
"""

import argparse
import html
import json
import subprocess
import tempfile
import time
import urllib.parse
import urllib.request
import uuid
from pathlib import Path

import numpy as np

from trim_sfx import envelope_db, resample, write_wav

RATE = 44100
REPO = Path(__file__).resolve().parent.parent
SFX = REPO / "assets/sfx"
OUT = REPO / "sources/sfx/candidates"
MODELS = {"medium": "stable_audio_3_medium.safetensors", "small": "stable_audio_3_small_sfx.safetensors"}
TAKES = 4

# name: (seconds in the game, seconds to generate, {recipe: (model, prompt[, strength])})
SOUNDS = {
    "nut_crack": (0.5, 2, {
        "coconut": ("medium", "Hollow coconut shell cracked open with one hard knock, deep hollow woody pop, dry, close-up, isolated one-shot"),
        "block": ("medium", "Single low hollow wooden temple block hit with a splitting crack, resonant woody knock, dry, close-up"),
        "reworked lightly": ("medium", "Hollow wooden nut shell cracking open with a resonant woody knock", 0.3),
        "reworked": ("small", "Hollow wooden nut shell cracking open with a resonant woody knock", 0.45),
    }),
    "explosion": (1.2, 3, {
        "deep": ("medium", "Huge bomb detonation deep underground, massive low sub bass boom, dark heavy rumbling roar, muffled, cinematic"),
        "cannon": ("small", "Heavy bomb exploding in a cave, very deep booming low frequency blast with long rumbling tail and falling rocks"),
        "reworked lightly": ("medium", "Deep bomb explosion in a cave, heavy low boom and dark rumbling roar", 0.3),
        "reworked": ("medium", "Deep bomb explosion in a cave, heavy low boom and dark rumbling roar", 0.45),
    }),
}

# The Dwarf Kingdom.
SOUNDS.update({
    "dwarf_strike": (0.6, 2, {
        "thwack": ("medium", "Cartoon meaty thwack, one heavy blow into a fat rubbery monster, deep fleshy thud with a short squish, dry, close-up, one-shot"),
        "squish": ("small", "Short cartoon squish, soft slimy squelch, dry, close-up, one-shot"),
        "splat": ("medium", "Comical fleshy splat, a pickaxe chops into a big soft slimy creature once, juicy squelch, deep, dry, one-shot"),
    }),
    "chest_empty": (0.9, 2, {
        "grab": ("medium", "Old wooden treasure chest creaks open and a heap of gemstones is scooped out, bright glittering clinks, dry"),
        "scoop": ("small", "Scooping up a big handful of glass gems out of a wooden box, rich sparkling rattle, dry, close-up"),
    }),
    "collect_opal": (1.0, 2, {
        "richer": ("medium", "Magical precious gem picked up, rich shimmering crystal chimes rising up, warm bells, sparkling tail", 0.4),
        "chimes": ("medium", "Magical precious gem picked up in a video game, quick rising arpeggio of warm crystal bells with a long shimmering sparkle, dry"),
    }),
    "nut_knock": (0.4, 2, {
        "shell": ("medium", "A stone hammer knocks once on a hollow metal-covered stone ball, dull hollow clonk of stone and iron, dry, close-up, isolated one-shot"),
        "clonk": ("small", "One dull hollow metal clonk, a heavy rock on an iron pot, tiny crackle after it, dry, close-up"),
    }),
    "dwarf_gulp": (0.8, 2, {
        "glug": ("medium", "Cartoon giant chugging a huge mug of beer, two enormous deep gulps, GLUG GLUG, big throat, comical foley, dry, close-up"),
        "big": ("small", "Two huge loud comical gulps, chugging a big drink fast, deep throat glug glug, dry, close-up"),
        "slosh": ("small", "Beer pouring and gushing quickly, short liquid slosh, dry, close-up"),
    }),
    "dwarf_snore": (1.6, 2, {
        "cartoon": ("medium", "Cartoon old man snoring once, deep rattling snore in and a soft whistling breath out, comical, dry, close-up"),
        "gentle": ("small", "One single gentle comical snore, low rumbling inhale, then a soft puff of air, dry, close-up"),
    }),
    "dwarf_pat": (0.15, 2, {
        "fur": ("medium", "One gentle pat of a hand on a soft furry animal's head, soft muffled thump, warm, dry, close-up, isolated one-shot"),
        "plush": ("small", "A hand softly pats a plush toy once, soft low fluffy thump, dry, close-up, one-shot"),
        "rubber": ("medium", "Cute cartoon pat on a soft round rubbery head, one gentle bouncy boop, warm, dry, close-up, isolated one-shot"),
    }),
    "nut_open": (0.6, 2, {
        "crack": ("medium", "Thick stone shell cracks open with one hard hammer blow, loud satisfying sharp crack, metal clank, small pieces falling, dry, close-up, isolated one-shot"),
        "geode": ("medium", "Hammer breaks a geode, one crisp powerful stone crack with a short metallic ring, dry, close-up, isolated one-shot"),
    }),
})
# A sound that isn't in the game yet starts from this one, and becomes as loud as it.
LIKE = {"dwarf_strike": "nut_crack", "chest_empty": "collect_diamond", "collect_opal": "collect_diamond", "nut_knock": "nut_land", "nut_open": "nut_crack", "dwarf_gulp": "franka_hmph", "dwarf_snore": "franka_hmph", "dwarf_death": "franka_oops", "dwarf_pat": "dynamite_place"}


def current(name):
    """What the game plays now: the sound itself, or the one it is to be like."""
    for file in (name, f"{name}_1", LIKE.get(name, name)):
        if (SFX / f"{file}.wav").exists():
            return f"{file}.wav"
    raise SystemExit(f"{name}: no such sound yet; say in LIKE which one it resembles")


_NIBBLER = "small robot monster, mechanical, dry, close-up"
SOUNDS["nibbler_eat"] = (0.5, 2, {
    "bite": ("medium", f"One hard mechanical bite crunching a crystal, steel trap jaws snapping shut, {_NIBBLER}"),
    "grind": ("medium", f"Quick grinding crunch of gravel between metal gears, two bites, {_NIBBLER}"),
})

# The voices: the model makes the synthesized ones sound more alive, and as each starts from
# her own sound, Franka and Tilda stay apart.
VOICE = "cartoon voice of a young girl, dry, close-up"
for _girl in ("franka", "tilda"):
    for _sound, _length, _prompt in (("cheer", 0.8, "Young girl happily shouting yay"),
                                     ("oops", 0.6, "Young girl startled, a short surprised whoa"),
                                     ("hmph", 0.4, "Young girl, a short grumpy hmph"),
                                     ("effort", 0.4, "Young girl, a short grunt of effort, pushing something heavy")):
        if (_girl, _sound) != ("franka", "cheer"):  # picked already
            SOUNDS[f"{_girl}_{_sound}"] = (_length, 2, {
                "reworked lightly": ("medium", f"{_prompt}, {VOICE}", 0.35),
                "reworked": ("medium", f"{_prompt}, {VOICE}", 0.5),
            })


def decode(path):
    # An explicit half and half: ffmpeg's own downmix can go beyond full scale.
    probe = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=channels", "-of", "csv=p=0", str(path)],
                           capture_output=True, check=True, text=True)
    channels = int(probe.stdout.strip())
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ar", str(RATE), "-f", "f32le", "-"],
                         capture_output=True, check=True).stdout
    return np.frombuffer(raw, np.float32).astype(float).reshape(-1, channels).mean(axis=1)


def loudness(x):
    """RMS of the loudest 50 ms."""
    n = min(int(0.05 * RATE), len(x))
    total = np.cumsum(np.concatenate([[0.0], x ** 2]))
    return np.sqrt((total[n:] - total[:-n]).max() / n) + 1e-9


def match_limited(x, target):
    """Brings x to the target loudness. Rounds off peaks that are in the way, by up to 9 dB:
    short, sharp sounds would end up quieter than the others otherwise."""
    x = x / np.abs(x).max()
    low, high = 0.0, 2.8
    for _ in range(20):
        gain = (low + high) / 2
        low, high = (gain, high) if loudness(0.89 * np.tanh(gain * x)) < target else (low, gain)
    return 0.89 * np.tanh(low * x)


def trim(x, length):
    db, size = envelope_db(x, RATE)
    start = max(0, int(np.argmax(db >= db.max() - 30)) * size - int(0.005 * RATE))
    end = min((np.nonzero(db >= db.max() - 40)[0][-1] + 1) * size, start + int(length * RATE), len(x))
    out = x[start:end].copy()
    fade = min(int(0.06 * RATE), len(out))
    out[-fade:] *= np.linspace(1, 0, fade) ** 2
    out[:32] *= np.linspace(0, 1, 32)
    return out


def lowpass(x, hz):
    f = np.fft.rfftfreq(len(x), 1 / RATE)
    return np.fft.irfft(np.fft.rfft(x) / (1 + (f / hz) ** 4), len(x))


def mix(*layers):
    """Layers of (samples, start in seconds, gain), each brought to the same peak first."""
    out = np.zeros(max(len(x) + int(at * RATE) for x, at, _ in layers))
    for x, at, gain in layers:
        i = int(at * RATE)
        out[i:i + len(x)] += x / np.abs(x).max() * gain
    return out


def layered(name, takes):
    """More candidates, mixed from the takes: {recipe: [samples, ...]}."""
    if name == "nut_crack":
        # The stone nut's hollow knock under the crack, and the gem that comes out.
        knock, gem = decode(SFX / "nut_land.wav"), decode(SFX / "emerald_land.wav")
        return {f"{r} + knock + gem": [mix((trim(x, 0.35), 0, 0.8), (knock, 0, 0.9), (gem, 0.14, 0.35)) for x in takes[r]]
                for r in ("coconut", "block")}
    if name == "dwarf_strike":
        # Of the squish only its second half, where it's juiciest.
        return {"thwack and squish": [lowpass(mix((trim(x, 0.6), 0, 1), (trim(y[int(0.68 * RATE):], 0.35), 0.05, 0.45)), 6000)
                                      for x, y in zip(takes["thwack"], takes["squish"])]}
    if name == "nut_open":
        # The first knock again, under the crack.
        knock = decode(SFX / "nut_knock.wav")
        return {"one crack": [mix((knock, 0, 0.7), (trim(x, 0.6), 0, 1)) for x in takes["crack"]]}
    if name == "explosion":
        current = decode(SFX / "explosion.wav")
        # The boom of the current one, with the darker part of a generated roar over it.
        layers = {f"{r} + current": [np.tanh(1.5 * mix((current, 0, 1.0), (lowpass(trim(x, 1.2), 700), 0, 0.7)))
                                     for x in takes[r]] for r in ("deep", "cannon")}
        layers["deep, lower"] = [lowpass(resample(trim(x, 0.9), int(len(trim(x, 0.9)) * 1.35)), 1500) for x in takes["deep"]]
        return layers
    if name == "nibbler_eat":
        import make_yamyam  # needs scipy, which the rest doesn't

        return {f"{r}, Amiga": [make_yamyam.paula(trim(x, 0.5)) for x in takes[r]] for r in takes}
    return {}


class Comfy:
    def __init__(self, url):
        self.url = url.rstrip("/")

    def json(self, path, data=None, kind="application/json"):
        request = urllib.request.Request(self.url + path, data, {"Content-Type": kind} if data else {})
        with urllib.request.urlopen(request, timeout=30) as reply:
            return json.load(reply)

    def upload(self, x, seconds):
        padded = np.zeros(int(seconds * RATE))
        n = min(len(x), len(padded))
        padded[:n] = x[:n]
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "in.wav"
            write_wav(str(path), padded, RATE)
            stereo = Path(folder) / "stereo.wav"  # which is all the model takes
            subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ac", "2", str(stereo)], check=True)
            data = stereo.read_bytes()
        edge = uuid.uuid4().hex
        name = f"boulderbuddies-{edge[:12]}.wav"
        body = (f'--{edge}\r\nContent-Disposition: form-data; name="image"; filename="{name}"\r\n'
                f"Content-Type: audio/wav\r\n\r\n").encode() + data + f"\r\n--{edge}--\r\n".encode()
        return self.json("/upload/image", body, f"multipart/form-data; boundary={edge}")["name"]

    def queue(self, recipe, seconds, seed, source):
        model, prompt = recipe[:2]
        strength = recipe[2] if len(recipe) > 2 else 1.0

        def node(kind, **inputs):
            return {"class_type": kind, "inputs": inputs}

        graph = {
            "model": node("CheckpointLoaderSimple", ckpt_name=MODELS[model]),
            "clip": node("CLIPLoader", clip_name="t5gemma_b_b_ul2.safetensors", type="stable_audio", device="default"),
            "text": node("CLIPTextEncode", text=f"{prompt}. Length: {seconds} seconds", clip=["clip", 0]),
            "none": node("CLIPTextEncode", text="", clip=["clip", 0]),
            "sample": node("KSampler", model=["model", 0], positive=["text", 0], negative=["none", 0],
                           latent_image=["latent", 0], seed=seed, steps=8, cfg=1.0, sampler_name="lcm",
                           scheduler="simple", denoise=strength),
            "decode": node("VAEDecodeAudio", samples=["sample", 0], vae=["model", 2]),
            "save": node("SaveAudio", audio=["decode", 0], filename_prefix="boulderbuddies/sfx"),
        }
        if strength < 1:
            graph["load"] = node("LoadAudio", audio=self.upload(source, seconds))
            graph["encode"] = node("VAEEncodeAudio", audio=["load", 0], vae=["model", 2])
            graph["latent"] = node("RepeatLatentBatch", samples=["encode", 0], amount=TAKES)
        else:
            graph["latent"] = node("EmptyLatentAudio", seconds=float(seconds), batch_size=TAKES)
        return self.json("/prompt", json.dumps({"prompt": graph}).encode())["prompt_id"]

    def fetch(self, job, folder, stem):
        deadline = time.time() + 300
        while job not in (history := self.json(f"/history/{job}")):
            if time.time() > deadline:
                raise SystemExit(f"{stem}: no result after 5 minutes")
            time.sleep(0.3)
        if history[job]["status"]["status_str"] != "success":
            raise SystemExit(f"{stem}: {json.dumps(history[job]['status'])[-1500:]}")
        takes = []
        for i, item in enumerate(history[job]["outputs"]["save"]["audio"], 1):
            query = urllib.parse.urlencode({k: item[k] for k in ("filename", "subfolder", "type")})
            path = folder / f"{stem}_{i}.flac"
            with urllib.request.urlopen(f"{self.url}/view?{query}", timeout=30) as reply:
                path.write_bytes(reply.read())
            takes.append(decode(path))
        return takes


def write_page(folder, rows):
    """The page to listen to the candidates."""
    (folder / "index.html").write_text("""<!doctype html><meta charset="utf-8"><title>Sound candidates</title><style>
body{font:16px system-ui;background:#1c1a22;color:#eee;margin:2em}b{display:inline-block;width:12em;font-weight:400}
p{margin:.3em 0}button{font:inherit;padding:.4em .9em;margin:.1em;cursor:pointer}button.on{background:#fc6}
</style><h1>Sound candidates</h1>""" + "\n".join(rows) + """<script>let a;document.onclick=e=>{const f=e.target.dataset.f;
if(!f)return;if(a)a.pause();a=new Audio(f);a.play();e.target.className="on"}</script>""", encoding="utf-8")


def generate(names, url):
    comfy = Comfy(url)
    raw = OUT / "raw"
    raw.mkdir(parents=True, exist_ok=True)
    jobs = {}
    # By model, so ComfyUI doesn't have to swap them back and forth.
    for model in MODELS:
        for name in names:
            _, seconds, recipes = SOUNDS[name]
            for i, (label, recipe) in enumerate(recipes.items()):
                if recipe[0] == model:
                    source = decode(SFX / current(name)) if len(recipe) > 2 else None
                    jobs[name, label] = comfy.queue(recipe, seconds, 2000 + i, source)
    rows = []
    for name in names:
        length, _, recipes = SOUNDS[name]
        target = loudness(decode(SFX / current(name)))
        takes = {label: comfy.fetch(jobs[name, label], raw, f"{name}_{label.replace(' ', '-')}") for label in recipes}
        cells = [f'<p><button data-f="../../../assets/sfx/{current(name)}">current</button></p>']
        for label, sounds in {**layered(name, takes), **takes}.items():
            buttons = ""
            for i, x in enumerate(sounds, 1):
                file = f"{name}_{label.replace(' ', '-').replace(',', '').replace('+', 'with')}_{i}.wav"
                out = match_limited(trim(x, length), target)
                write_wav(str(OUT / file), out, RATE)
                print(f"{file:44} {len(out) / RATE:.2f} s, loudness {20 * np.log10(loudness(out) / target):+.1f} dB")
                buttons += f'<button data-f="{file}">{i}</button>'
            cells.append(f"<p><b>{html.escape(label)}</b> {buttons}</p>")
        rows.append(f"<h2>{name}</h2>{''.join(cells)}")
    write_page(OUT, rows)
    print(f"listen: {OUT / 'index.html'}")


def main():
    parser = argparse.ArgumentParser(description="Generate sound effects with Stable Audio 3 through ComfyUI.")
    parser.add_argument("names", nargs="*", metavar="name", help=f"which sounds (default all): {', '.join(SOUNDS)}")
    parser.add_argument("--url", default="http://127.0.0.1:8188", help="where ComfyUI runs")
    args = parser.parse_args()
    unknown = set(args.names) - set(SOUNDS)
    if unknown:
        parser.error(f"unknown sound: {', '.join(sorted(unknown))}")
    generate(args.names or list(SOUNDS), args.url)


if __name__ == "__main__":
    main()
