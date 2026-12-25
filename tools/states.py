#!/usr/bin/env python3
"""Checks saved games and rewind in the port: plays three scripts, once straight through, once saved, wiped and
loaded half-way, once rewound. The pictures, and with a saved game the sound too, must be the same.

    python3 tools/states.py [PROGRAM]     build/port/ProjectS11 if not given

Needs gamefiles/ps11.gbc and the scripts tools/compare.py leaves in build/compare. Under a minute.
"""
import concurrent.futures
import glob
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PROGRAM = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "port", "ProjectS11")
ROM = os.path.join(ROOT, "gamefiles", "ps11.gbc")
FRAMES = 6000
# script, frame to save and to go back from, frames to go back (less than the level has played by then)
PLAYS = [("level1", 3000, 400), ("level5", 4500, 900), ("level8", 5900, 1500)]


def keys(script):
    """The buttons of each frame, a byte each. The script's cheats on memory are left out."""
    out = bytearray()
    for line in open(os.path.join(ROOT, "build", "compare", script + ".txt")):
        words = line.split()
        if len(words) > 1 and words[0].isdigit():
            out += bytes([sum(1 << "RLUDABsS".index(k) for k in words[1] if k != "-")]) * int(words[0])
    return bytes(out)


def play(folder, name, options):
    home = os.path.join(folder, name)
    os.mkdir(home)
    env = dict(os.environ, HOME=home, XDG_DATA_HOME=home, SDL_VIDEODRIVER="offscreen", SDL_RENDER_DRIVER="software")
    subprocess.run([PROGRAM, "--test-frames", str(FRAMES), "--test-keys", os.path.join(folder, "keys"),
                    "--test-pictures", os.path.join(home, "p"), "--test-sound", os.path.join(home, "sound"),
                    *options, ROM], env=env, check=True)
    pictures = [open(p, "rb").read() for p in sorted(glob.glob(os.path.join(home, "p*.bmp")))]
    return pictures, open(os.path.join(home, "sound"), "rb").read()


def check(script, at, back):
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "keys"), "wb") as f:
            f.write(keys(script))
        straight, sound = play(folder, "straight", [])
        loaded, loaded_sound = play(folder, "loaded", ["--test-state", str(at)])
        rewound, _ = play(folder, "rewound", ["--test-state", str(at), "--test-rewind", str(back)])
    return {"loaded": loaded == straight, "its sound": loaded_sound == sound, "rewound": rewound == straight}


bad = False
with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
    for play_of, result in zip(PLAYS, pool.map(lambda p: check(*p), PLAYS)):
        print(play_of[0] + ":", ", ".join("%s %s" % (k, "the same" if v else "DIFFERENT") for k, v in result.items()))
        bad |= not all(result.values())
sys.exit(bad)
