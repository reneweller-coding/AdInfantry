#!/usr/bin/env python3
"""Films the game for its trailer and its gameplay video, and cuts them. After Evergreen Open's tools/make_video.py.

    python tools/make_video.py record [TAKE ...]     needs the graphics card for some minutes
    python tools/make_video.py sheet [TAKE ...]      a contact sheet per take (a picture every one or two seconds, with its time)
    python tools/make_video.py trailer | gameplay    cut, with sound, into dist/trailer

The game films itself (`--film`, src/Film.h): a hidden window, 60 pictures a second, the computer plays. Its sound comes from the
game's own mixer without the music; the music is laid under the cut, so that it does not jump at every cut. Everything else goes to
work/video (not in the repository). Needs ffmpeg, numpy, Pillow.

@author Rene Weller
"""
import json
import os
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image, ImageDraw, ImageFont

import art

ROOT = art.ROOT
OUT = os.path.join(ROOT, "work", "video")
EXE = os.environ.get("ADINFANTRY_EXE", os.path.join(ROOT, "bin", "msvc", "AdInfantry.exe"))
W, H, FPS, RATE = 1920, 1080, 60, 44100
AT_ONCE = 3

# name: (seconds, arguments). The cuts take from them.
TAKES = {
    "title":    (12, "--page title"),
    "flood":    (60, "--level 2 --demo --skip 3"),
    "shields":  (70, "--level 4 --demo --skip 3"),
    "stone":    (90, "--level 5 --demo --skip 3"),
    "desert":   (70, "--level 7 --demo --skip 3"),
    "sand":     (100, "--level 10 --demo --skip 3"),
    "glacier":  (70, "--level 12 --demo --skip 3"),
    "ice":      (110, "--level 15 --demo --skip 3"),
    "embers":   (70, "--level 17 --demo --skip 3"),
    "fire":     (120, "--level 20 --demo --skip 3"),
    "hard":     (70, "--level 9 --grade 2 --demo --skip 3"),
    "two":      (80, "--level 8 --players 2 --demo --skip 3"),
    "endless":  (150, "--endless --demo --skip 3"),
    "march":    (90, "--stage 3 --demo"),
    "route":    (8, "--stage 3 --page route"),
    "deeds":    (6, "--page deeds"),
    "levels":   (6, "--page levels"),
    # Close-ups, without the display.
    "c_lone":   (9, "--level 1 --demo --view 7"),
    "c_front":  (9, "--level 3 --demo --skip 14 --view 2"),
    "c_back":   (9, "--level 3 --demo --skip 18 --view 7"),
    "c_crowd":  (12, "--level 2 --demo --skip 9 --view 3"),
    "c_side":   (12, "--level 8 --demo --skip 12 --view 5"),
    "c_stone":  (9, "--level 5 --demo --skip 5 --giant 0 --view 11"),
    "c_sand":   (9, "--level 10 --demo --skip 5 --giant 1 --view 11"),
    "c_ice":    (9, "--level 15 --demo --skip 5 --giant 2 --view 11"),
    "c_fire":   (9, "--level 20 --demo --skip 5 --giant 3 --view 11"),
}


def run(args, **kw):
    kw.setdefault("check", True)
    return subprocess.run([str(a) for a in args], **kw)


def path(*p):
    q = os.path.join(OUT, *p)
    os.makedirs(os.path.dirname(q), exist_ok=True)
    return q


# --- filming ------------------------------------------------------------------------------------------------------------

def film(name):
    seconds, args = TAKES[name]
    home = path("set", name, "settings.ini")
    encode = subprocess.Popen(["ffmpeg", "-y", "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-",
                               "-c:v", "libx264", "-preset", "veryfast", "-crf", "13", "-g", "30", "-pix_fmt", "yuv420p", path("rec", name + ".mp4")],
                              stdin=subprocess.PIPE)
    started = time.time()
    with open(path("log", name + ".txt"), "w") as log:
        code = subprocess.run([EXE, *args.split(), "--lang", "en", "--graphics", "2", "--size", f"{W}x{H}", "--film", path("rec", name + ".f32"),
                               "--settings-dir", os.path.dirname(home), "--quit-after", str(seconds)],
                              stdout=encode.stdin, stderr=log, timeout=seconds * 4 + 60).returncode
    encode.stdin.close()
    encode.wait()
    print(f"{name}: exit {code}, {length(name):.1f} s in {time.time() - started:.0f} s", flush=True)


def length(name):
    return os.path.getsize(path("rec", name + ".f32")) / (8 * RATE)


def sheet(name):
    step = 2 if length(name) > 40 else 1
    n = int(length(name) / step)
    run(["ffmpeg", "-y", "-v", "error", "-i", path("rec", name + ".mp4"), "-vf",
         f"fps=1/{step}:start_time=0:round=down,scale=384:-1,tile=6x{(n + 6) // 6}", "-frames:v", "1", path("sheet", name + ".png")])
    im = Image.open(path("sheet", name + ".png")).convert("RGB")
    d, f = ImageDraw.Draw(im), art.font(26)
    for k in range(n + 1):
        d.text(((k % 6) * 384 + 8, (k // 6) * 216 + 180), f"{(k + 1) * step}", font=f, fill="yellow", stroke_width=2, stroke_fill="black")
    im.save(path("sheet", name + ".jpg"), quality=82)
    os.remove(path("sheet", name + ".png"))


# --- cutting ------------------------------------------------------------------------------------------------------------

BAR = 60.0 / 133 * 4             # a bar of battle_a (measured), the trailer's measure
MUSIC = {"title": "menu", "flood": "battle_a", "shields": "battle_a", "stone": "boss", "desert": "battle_b", "sand": "boss", "glacier": "battle_a", "ice": "boss",
         "embers": "battle_b", "fire": "boss", "hard": "battle_b", "two": "battle_a", "endless": "battle_b", "march": "battle_a", "route": "menu", "deeds": "menu", "levels": "menu", "c_side": "menu", "c_fire": "menu"}
LINKS = ["reneweller-coding.itch.io/ad-infantry", "github.com/reneweller-coding/AdInfantry"]

# The trailer: take, start (s), length (bars), words. The gameplay video: take, start, seconds, title, line below.
TRAILER = [
    ("c_lone", 0.6, 1.5, "You've seen this ad."),
    ("flood", 5.4, 1.5, "Blue gates. Yellow gates."),
    ("c_crowd", 1.0, 2, "And far too many of them."),
    ("title", 0.0, 1.2, "!Then you installed it."),
    ("title", 0.0, 1.5, "!And it was about building a castle."),
    ("c_side", 1.0, 3, "=This is the game from the ad."),
    ("flood", 16.8, 3, ""),
    ("glacier", 37.5, 3, "Gates to the left, gates to the right"),
    ("fire", 29.5, 3, "up to 40,000 of them in the middle"),
    ("c_stone", 1.0, 1, "Four giants: stone,"),
    ("c_sand", 1.9, 1, "sand,"),
    ("c_ice", 1.0, 1, "ice"),
    ("c_fire", 1.0, 1, "and fire"),
    ("march", 58.5, 2.5, ""),
    ("route", 0.8, 1.5, "A march where every loss counts"),
    ("two", 34.5, 3, "Two players, one crowd"),
    ("endless", 92.0, 3, "Endless waves, a new daily run"),
    ("embers", 56.5, 2.5, "Moving is all there is. No button-mashing."),
    ("c_fire", 3.0, 4, "end"),
]
GAMEPLAY = [
    ("c_side", 1.0, 8, "Ad Infantry", "You've seen the ad. This is the game."),
    ("flood", 0.0, 36, "The red flood", "Comrades left and right, seven thousand reds in the middle"),
    ("shields", 10.0, 25, "Steel doors", "They steer the crowd and stop your bullets"),
    ("stone", 44.0, 30, "The stone giant", "Where the red circle is, a rock comes down"),
    ("desert", 24.0, 28, "Desert: double gates", "Only one of the two counts, and red ones take comrades away"),
    ("sand", 40.0, 20, "The sand giant", "He dives, and nothing hits him below"),
    ("glacier", 4.0, 50, "Glacier: charge gates", "Shoot them and their value climbs"),
    ("ice", 49.0, 28, "The ice giant", "He freezes the gates: shoot the ice off"),
    ("embers", 27.0, 36, "Embers", "Twenty-seven thousand reds, and a squad of seven thousand"),
    ("fire", 22.0, 48, "The last gate", "Forty thousand reds and three giants"),
    ("two", 8.0, 32, "Two players", "One collects gates, the other holds the middle"),
    ("march", 38.0, 34, "The march", "Whoever falls is missing in the next stage"),
    ("endless", 12.0, 44, "Endless", "A card after every wave"),
    ("deeds", 0.5, 5, "Achievements", "Twenty-four of them"),
    ("c_fire", 0.5, 8, "Get it", ""),
]


def words(d, xy, text, size, fill=art.PAPER, anchor="mm"):
    art.say(d, xy, text, size, fill + (255,), anchor, 0.1)


def badge(im, text="Actual gameplay. Really."):
    """What advertisements write small in a corner, the other way round."""
    d = ImageDraw.Draw(im)
    f = art.font(30)
    w = d.textlength(text, font=f)
    d.rounded_rectangle((W - w - 72, H - 78, W - 28, H - 28), 14, fill=art.INK + (190,))
    d.text((W - 50, H - 53), text, font=f, fill=art.PAPER + (230,), anchor="rm")


def card_words(text, out, play=False):
    """The trailer's words."""
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    if text.startswith("!"):   # black, for the joke
        d.rectangle((0, 0, W, H), fill=(8, 10, 18, 255))
        lines = text[1:].split("|")
        for k, l in enumerate(lines):
            words(d, (W / 2, H / 2 + (k - (len(lines) - 1) / 2) * 110), l, 76)
    else:
        size = 92
        while d.textlength(text, font=art.font(size)) > W - 200:
            size -= 2
        # In play above the crowd, in the close-ups and on pages below everything.
        words(d, (W / 2, 205 if play else 985), text, size)
        if play:   # only on pictures as the player sees them
            badge(im)
    im.save(out)


def card_place(title, line, out):
    """The gameplay video's caption: what it is and a line about it, on the left above the middle."""
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    w = max(d.textlength(title, font=art.font(56)), d.textlength(line, font=art.font(34))) + 84
    d.rounded_rectangle((44, 400, 44 + w, 546), 22, fill=art.INK + (215,))
    d.text((84, 412), title, font=art.font(56), fill=art.PAPER + (255,))
    d.text((84, 486), line, font=art.font(34), fill=art.YELLOW + (255,))
    im.save(out)


def card_logo(line, out):
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    lg = art.logo(1300)
    im.alpha_composite(lg, ((W - lg.width) // 2, 290))
    if line:
        words(ImageDraw.Draw(im), (W / 2, 610), line, 66)
    im.save(out)


def card_end(out):
    im = Image.new("RGBA", (W, H), art.INK + (120,))
    lg = art.logo(1200)
    im.alpha_composite(lg, ((W - lg.width) // 2, 150))
    d = ImageDraw.Draw(im)
    words(d, (W / 2, 470), "Free. No ads. No purchases. No castle.", 66)
    words(d, (W / 2, 600), "Windows  \u00b7  Linux  \u00b7  Steam Deck  \u00b7  Android", 46, (190, 214, 255))
    for k, l in enumerate(LINKS):
        words(d, (W / 2, 730 + 80 * k), l, 50, art.YELLOW)
    im.save(out)


def piece(k, take, start, seconds, card, out, blur=False, fade=(0.0, 0.0), card_for=None, black=False):
    """One shot of the cut: its pictures with the card over them. Every shot is a whole number of pictures long."""
    n = round(seconds * FPS)
    look = "gblur=sigma=14," if blur else ""
    graph = f"[0:v]{look}setpts=PTS-STARTPTS"
    if fade[0]:
        graph += f",fade=t=in:st=0:d={fade[0]}"
    if fade[1]:
        graph += f",fade=t=out:st={n / FPS - fade[1]:.3f}:d={fade[1]}"
    cmd = ["ffmpeg", "-y", "-v", "error", "-ss", f"{start:.3f}", "-i", path("rec", take + ".mp4")]
    if card:
        until = min(card_for or n / FPS, n / FPS)
        soft = "" if black else f",fade=t=in:st=0.15:d=0.3:alpha=1,fade=t=out:st={until - 0.4:.3f}:d=0.3:alpha=1"
        cmd += ["-loop", "1", "-framerate", FPS, "-i", card]
        graph += f"[v];[1:v]format=rgba{soft}[c];[v][c]overlay=0:0:shortest=0"
    run(cmd + ["-filter_complex", graph + ",format=yuv420p[o]", "-map", "[o]", "-an", "-frames:v", n, "-r", FPS, "-c:v", "libx264", "-preset", "medium",
               "-crf", "17", "-threads", "6", out])
    return n


def sound_of(take, start, n):
    """The game's own sound of a shot, with soft edges."""
    a = np.memmap(path("rec", take + ".f32"), dtype=np.float32, mode="r").reshape(-1, 2)
    i, m = int(start * RATE), n * RATE // FPS
    s = np.zeros((m, 2), np.float32)
    part = a[i:i + m]
    s[:len(part)] = part
    e = RATE // 25
    s[:e] *= np.linspace(0, 1, e)[:, None]
    s[-e:] *= np.linspace(1, 0, e)[:, None]
    return s


def music_of(name):
    raw = run(["ffmpeg", "-v", "error", "-i", os.path.join(ROOT, "assets", "music", name + ".ogg"), "-f", "f32le", "-ac", "2", "-ar", RATE, "-"],
              capture_output=True).stdout
    a = np.frombuffer(raw, np.float32).reshape(-1, 2).copy()
    return a / np.sqrt(np.mean(a ** 2)) * 0.1   # all pieces equally loud


def finish(parts, mix, out):
    """The shots in a row, the sound at -14 LUFS (measured first, then set, so that nothing pumps)."""
    listing = path("cut", "parts.txt")
    with open(listing, "w") as f:
        f.writelines(f"file '{p}'\n" for p in parts)
    wav = path("cut", "mix.f32")
    mix.astype(np.float32).tofile(wav)
    raw = ["-f", "f32le", "-ar", RATE, "-ac", "2", "-i", wav]
    said = run(["ffmpeg", "-hide_banner", *raw, "-af", "loudnorm=I=-14:TP=-1.5:LRA=11:print_format=json", "-f", "null", "-"], capture_output=True).stderr.decode()
    m = json.loads(said[said.rindex("{"):said.rindex("}") + 1])
    norm = (f"loudnorm=I=-14:TP=-1.5:LRA=11:linear=true:measured_I={m['input_i']}:measured_TP={m['input_tp']}:measured_LRA={m['input_lra']}:"
            f"measured_thresh={m['input_thresh']}:offset={m['target_offset']}")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    run(["ffmpeg", "-y", "-v", "error", "-f", "concat", "-safe", "0", "-i", listing, *raw, "-map", "0:v", "-map", "1:a", "-c:v", "copy", "-af", norm,
         "-c:a", "aac", "-b:a", "256k", "-ar", "48000", "-shortest", "-movflags", "+faststart", out])
    print(f"{os.path.relpath(out, ROOT)}: {len(mix) / RATE:.1f} s, {os.path.getsize(out) / 1e6:.0f} MB")


def make(jobs):
    """Cuts all shots, some at a time; each job is the arguments of piece()."""
    with ThreadPoolExecutor(4) as pool:
        return list(pool.map(lambda j: piece(*j[0], **j[1]), jobs))


def trailer():
    jobs, parts = [], []
    for k, (take, start, bars, text) in enumerate(TRAILER):
        out, card = path("cut", f"t{k:02d}.mp4"), path("cut", f"t{k:02d}.png")
        last = k == len(TRAILER) - 1
        if text.startswith("="):   # the name
            card_logo(text[1:], card)
        elif last:
            card_end(card)
        elif text:
            card_words(text, card, not take.startswith("c_") and take != "route")
        jobs.append(((k, take, start, bars * BAR, card if text or last else None, out), {"blur": last, "fade": (0.5 if k == 0 else 0.0, 1.2 if last else 0.0),
                                                                                         "card_for": 99 if last else None, "black": text.startswith("!")}))
        parts.append(out)
    ns = make(jobs)
    own = np.concatenate([sound_of(j[0][1], j[0][2], n) for j, n in zip(jobs, ns)])
    tune = music_of("battle_a")[:len(own)]
    # The music waits for the name; until then only the game is heard, and on black nothing at all.
    at, start = 0, 0
    for j, n, row in zip(jobs, ns, TRAILER):
        m = n * RATE // FPS
        if row[3].startswith("!"):
            own[at:at + m] = 0
        if row[3].startswith("="):
            start = at
        at += m
    mix = own * 0.5
    part = tune[:len(mix) - start]
    mix[start:start + len(part)] += part
    e = int(RATE * 2.2)
    mix[-e:] *= np.linspace(1, 0, e)[:, None] ** 1.5
    finish(parts, mix, os.path.join(ROOT, "dist", "trailer", "ad-infantry_trailer.mp4"))


def gameplay():
    jobs, parts, marks, at = [], [], [], 0.0
    for k, (take, start, seconds, title, line) in enumerate(GAMEPLAY):
        out, card = path("cut", f"g{k:02d}.mp4"), path("cut", f"g{k:02d}.png")
        first, last = k == 0, k == len(GAMEPLAY) - 1
        card_logo(line, card) if first else card_end(card) if last else card_place(title, line, card)
        jobs.append(((k, take, start, seconds, card, out), {"blur": last, "fade": (0.4, 1.2 if last else 0.4), "card_for": 99 if last or first else 6.5}))
        parts.append(out)
        if seconds >= 10:   # YouTube takes no shorter chapters, and the first one begins at 0:00
            marks.append((int(at) if marks else 0, title))
        at += round(seconds * FPS) / FPS
    ns = make(jobs)
    total = sum(ns) * RATE // FPS
    mix, i = np.zeros((total + RATE * 2, 2), np.float32), 0
    for (j, _), n in zip(jobs, ns):
        m = n * RATE // FPS
        mix[i:i + m] += sound_of(j[1], j[2], n) * 0.8
        tune = music_of(MUSIC[j[1]])
        tune = np.concatenate([tune] * (1 + (m + RATE) // len(tune)))[:m + RATE]   # a second longer: the pieces overlap
        e = int(RATE * 1.0)
        tune[:e] *= np.linspace(0, 1, e)[:, None]
        tune[-e:] *= np.linspace(1, 0, e)[:, None]
        mix[i:i + m + RATE] += tune * 0.7
        i += m
    mix = mix[:total]
    e = int(RATE * 2.5)
    mix[-e:] *= np.linspace(1, 0, e)[:, None]
    finish(parts, mix, os.path.join(ROOT, "dist", "trailer", "ad-infantry_gameplay.mp4"))
    texts(marks)


# --- texts --------------------------------------------------------------------------------------------------------------

ABOUT = """You've seen the ad: a handful of little soldiers, blue gates with numbers on them, and a red crowd that fills the whole street. Then you installed the thing, and it was about building a castle.

This is the game from the ad. You run left and right, the squad shoots by itself, and up to 40,000 reds come down the canyon. A campaign of 20 levels in four worlds, a march with the same squad, an endless mode, a daily run, four giants with their own tricks, and two players on one device.

No ads, no purchases, no account, no internet. In English and German."""
WHERE = """Download it free on itch.io: https://reneweller-coding.itch.io/ad-infantry
Source code on GitHub: https://github.com/reneweller-coding/AdInfantry

Free and open source under the MIT License, for Windows, Linux, the Steam Deck and Android (as an APK, in no app store). In this video the computer plays. The music (ACE-Step 1.5) and the title pictures (FLUX.2 [dev]) come from AI models run on my own computer; the code was written together with Claude. The game has nothing to do with the games and companies whose advertisements gave the idea."""
TAGS = ["Ad Infantry", "gate shooter", "crowd shooter", "mobile game ad", "fake mobile game ads", "game from the ad", "arcade game", "casual game",
        "local multiplayer", "indie game", "free game", "open source game", "open source", "raylib", "Windows", "Linux", "Steam Deck", "Android"]


def texts(marks=None):
    """dist/trailer/youtube.json, as the upload script reads it; the chapters come with the gameplay video's cut."""
    p = os.path.join(ROOT, "dist", "trailer", "youtube.json")
    j = json.load(open(p, encoding="utf-8")) if os.path.exists(p) else {"game": "Ad Infantry", "videos": {}}
    old = j["videos"].get("gameplay", {}).get("chapters", "")
    chapters = "\n".join(f"{t // 60}:{t % 60:02d} {name}" for t, name in marks) if marks else old
    j["videos"]["trailer"] = {**j["videos"].get("trailer", {}), "file": "ad-infantry_trailer.mp4", "thumbnail": "ad-infantry_trailer.jpg",
                              "title": "Ad Infantry \u2013 Trailer | You've seen the ad. This is the game. Free and open source",
                              "description": ABOUT + "\n\n" + WHERE, "tags": TAGS, "category": "Gaming", "language": "en", "notify_subscribers": True}
    j["videos"]["gameplay"] = {**j["videos"].get("gameplay", {}), "file": "ad-infantry_gameplay.mp4", "thumbnail": "ad-infantry_gameplay.jpg",
                               "title": "Ad Infantry \u2013 Gameplay | the game from the ad: campaign, giants, two players, endless",
                               "description": ABOUT + "\n\n" + chapters + "\n\n" + WHERE,
                               "chapters": chapters, "tags": TAGS + ["gameplay"], "category": "Gaming", "language": "en", "notify_subscribers": False}
    for v in j["videos"].values():
        assert len(v["title"]) <= 100 and len(v["description"]) <= 5000 and len(",".join(v["tags"])) <= 480, v["title"]
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, "w", encoding="utf-8", newline="\n") as f:
        json.dump(j, f, indent=1, ensure_ascii=False)


if __name__ == "__main__":
    what, names = (sys.argv[1] if len(sys.argv) > 1 else ""), sys.argv[2:]
    if what == "record":
        with ThreadPoolExecutor(AT_ONCE) as pool:
            list(pool.map(film, names or TAKES))
    elif what == "sheet":
        with ThreadPoolExecutor(6) as pool:
            list(pool.map(sheet, names or [t for t in TAKES if os.path.exists(path("rec", t + ".f32"))]))
    elif what in ("trailer", "gameplay"):
        {"trailer": trailer, "gameplay": gameplay}[what]()
    elif what == "texts":
        texts()
    else:
        sys.exit(__doc__)
