#!/usr/bin/env python3
"""Compares the C of game/ with the original: plays the start of each level, its bosses, the menus, and
made-up scenes, comparing each routine's result. Then plays the same (but the scenes) with the whole game in
C beside the original, comparing all of memory each frame, and the picture.

    python3 tools/compare.py [SCENES]     scenes for each of four runs, 20000 if not given

Needs gamefiles/ps11.gbc and the test rig (rig/build.sh). About three minutes on four cores; "routines" or "whole" after SCENES runs only that half.
"""
import concurrent.futures
import os
import subprocess
import sys

import codemap
import levels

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


def script_lines(rom, level):
    """The lines of a level's script: address, and its items."""
    bank, at = levels.level_record(rom, level)["script"]
    lines, last = [], None
    for time, item in levels.script(rom, level):
        if time != last:
            lines.append([])
            last = time
        lines[-1].append(item)
    size = {"object": 9, "rows left": 3, "palette": 10}
    result = []
    for items in lines:
        result.append((at, items))
        at += 2 + sum(size.get(i[0], 1) for i in items)
    return result


def bosses_script(level, lines):
    """To the mini boss, then to the boss and on into the next level."""
    def goto(kind, value):
        at = next(a for a, items in lines for i in items if i[0] == kind and i[1] == value)
        return ["poke c1ce %02x" % (at & 255), "poke c1cf %02x" % (at >> 8), "poke c1d0 01"]

    def fight(frames, step):
        moves = ["%d BL" % step, "%d BR" % step, "%d BR" % step, "%d BL" % step, "4 S", "%d BU" % step, "6 S", "%d BD" % step]
        return moves * (frames // (6 * step + 10))

    mini = next(i[1] for _, items in lines for i in items if i[0] == "mini boss")
    start = ["900 -", "10 S", "hold c1d4 %02x" % level, "300 -"] + ["10 S", "60 -"] * 5 + ["10 S", "500 -"]
    start += ["hold c1da 03", "hold c1db 90", "hold c1d9 44"]
    return "\n".join(start + goto("mini boss", mini) + fight(1800, 45) + goto("event", 0) + ["1000 B"]
                     + fight(3600, 37) + ["1200 -"]) + "\n"


def menu_scripts():
    """The screens around the game."""
    def press(*keys):
        return [line for k in keys for line in ("3 " + k, "9 -")]
    title = ["900 -"]
    options = title + press("D", "D", "D", "U", "U", "U", "D", "D", "A")
    options += press(*"LRRRRRRRRRRRRLLL", "A") + ["120 -"] + press(*"RRRRRRRRRRR", *"LLLLLLLLLLLLLLLLLLL", "A")
    options += press("U", "D", "R", "R", "L", "L", "L", "S", "D", "D", "s", "A") + ["30 -"] + press("D", "D", "A", "D", "U", "D", "B", "S")
    password = title + press("D", "A", "S", "L", "U", "R", "D", "D", "U", "R", "R", "R", "R", "A", "B", "A")
    # level 3's: up as often as each digit says
    code = codemap.read_rom()[0x15b9 + 4:0x15b9 + 6]
    for digit in (code[1] >> 4, code[1] & 15, code[0] >> 4, code[0] & 15):
        password += press(*"U" * digit, "R")
    password += press("A") + press("U", "S") + ["500 -", "200 BL"]
    lost = ["poke c1da 00", "poke c1db 00", "400 -"]
    again = title + ["10 S", "300 -"] + ["10 S", "60 -"] * 5 + ["10 S", "500 -"] + lost + press("R", "L", "B")
    again += ["500 -", "100 B"] + lost + press("R", "R", "A") + ["900 -", "3 S", "200 -", "4 ABSs", "900 -"]
    story = title + press("S") + ["2300 -"]
    credits = title + press(*"sssBBS") + ["400 -", "10 A", "5700 -"]
    # Lewap Forest's story, a page at a time
    forest = ["900 -", "10 S", "hold c1d4 03", "300 -"] + ["10 A", "120 -"] * 8
    # what the original can do but never does: odd numbers of extra tiles, tiles that move in no level, a level given up
    never = ["patch 01:4d85 03", "patch 01:4dc8 0d"] + title + ["10 S", "300 -"] + ["10 S", "60 -"] * 5 + ["10 S", "500 -"]
    never += ["poke c1a8 bc", "poke c1a9 52", "200 BL", "poke c1a0 69", "poke c1a1 5b", "600 -"]
    return {"forest": forest, "never": never, "options": options, "password": password, "continue": again, "story": story, "credits": credits}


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
        path = os.path.join(OUT, "bosses%d.txt" % (level + 1))
        with open(path, "w") as f:
            f.write(bosses_script(level, script_lines(codemap.read_rom(), level)))
        jobs.append(("bosses%d" % (level + 1), ["play", path]))
    lost = os.path.join(OUT, "lost.txt")
    with open(lost, "w") as f:  # each ship, until the game is over
        f.write("\n".join(["900 -", "10 S", "300 -"] + ["10 S", "60 -"] * 5 + ["10 S", "500 -", "poke c1da 02"]
                          + ["poke c1db 00", "150 BL"] * 3 + ["400 -"]) + "\n")
    jobs.append(("lost", ["play", lost]))
    for name, lines in menu_scripts().items():
        path = os.path.join(OUT, name + ".txt")
        with open(path, "w") as f:
            f.write("\n".join(lines) + "\n")
        jobs.append((name, ["play", path]))
    whole = [("whole " + name, ["whole"] + args[1:]) for name, args in jobs]
    intro = os.path.join(OUT, "intro.txt")
    with open(intro, "w") as f:
        f.write("900 -\n")
    jobs += [("scenes%d" % s, ["fuzz", intro, scenes, str(s)]) for s in range(1, 5)]

    half = sys.argv[2] if len(sys.argv) > 2 else ""
    jobs = whole if half == "whole" else jobs if half == "routines" else jobs + whole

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
