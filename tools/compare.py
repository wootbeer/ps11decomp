#!/usr/bin/env python3
"""Compares the C of game/ with the original: plays the start of each level and runs made-up scenes.

    python3 tools/compare.py [SCENES]     scenes for each of four runs, 20000 if not given

Needs gamefiles/ps11.gbc and the test rig (rig/build.sh). About a minute on four cores.
"""
import concurrent.futures
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RIG = os.path.join(ROOT, "build", "rig", "rig")
BOOT = os.path.join(ROOT, "build", "rig", "cgb_boot.bin")
ROM = os.path.join(ROOT, "gamefiles", "ps11.gbc")
OUT = os.path.join(ROOT, "build", "compare")


def level_script(level):
    """Into the level, then around the screen: firing, a bomb now and then, each weapon in turn."""
    lines = ["900 -", "10 S", "hold c1d4 %02x" % level, "300 -"]
    lines += ["10 S", "60 -"] * 5 + ["10 S", "400 -", "hold c1da 03"]
    for turn in range(7):
        lines += ["poke c1d9 %x%x" % (turn % 5, 4 - turn % 5), "poke c1d8 02"]
        if turn % 3 != 2:  # else the ship may get lost
            lines.append("poke c1db 90")
        lines += ["250 BL", "250 BR", "2 A", "98 BU", "100 BD"]
    return "\n".join(lines) + "\n"


def run(job):
    name, args = job
    covered = os.path.join(OUT, name + ".cov")
    if os.path.exists(covered):
        os.remove(covered)
    p = subprocess.run([RIG, args[0], ROM, BOOT] + args[1:] + ["-c", covered], capture_output=True, text=True)
    return name, covered, p.returncode, p.stdout + p.stderr


def main():
    scenes = sys.argv[1] if len(sys.argv) > 1 else "20000"
    os.makedirs(OUT, exist_ok=True)
    jobs = []
    for level in range(8):
        path = os.path.join(OUT, "level%d.txt" % (level + 1))
        with open(path, "w") as f:
            f.write(level_script(level))
        jobs.append(("level%d" % (level + 1), ["play", path]))
    intro = os.path.join(OUT, "intro.txt")
    with open(intro, "w") as f:
        f.write("900 -\n")
    jobs += [("scenes%d" % s, ["fuzz", intro, scenes, str(s)]) for s in range(1, 5)]

    ok, files = True, []
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        for name, covered, code, text in pool.map(run, jobs):
            print("%s: %s" % (name, text.strip().splitlines()[-1] if text.strip() else "no output"), flush=True)
            if code:
                ok = False
                print(text)
            files.append(covered)
    subprocess.run([sys.executable, os.path.join(ROOT, "tools", "coverage.py")] + files, check=True)
    print("ALL THE SAME" if ok else "DIFFERENT")
    sys.exit(not ok)


if __name__ == "__main__":
    main()
