"""Builds the original ROM back from assembly and checks it is the same, byte for byte.

  python tools/build.py [ROM]

Needs RGBDS 0.9 or newer (rgbasm and rgblink in PATH, or RGBDS_DIR set to their folder).
"""
import hashlib
import os
import subprocess
import sys

import codemap
import gen_asm


def tool(name):
    d = os.environ.get('RGBDS_DIR')
    return os.path.join(d, name) if d else name


def main():
    rom = codemap.read_rom(sys.argv[1] if len(sys.argv) > 1 else None)
    gen_asm.main()
    build = os.path.join(codemap.ROOT, 'build')
    os.makedirs(build, exist_ok=True)
    obj, out = os.path.join(build, 'ps11.o'), os.path.join(build, 'ps11.gbc')
    try:
        subprocess.run([tool('rgbasm'), '-I', os.path.dirname(gen_asm.OUT), '-o', obj, gen_asm.OUT], check=True)
        subprocess.run([tool('rgblink'), '-o', out, '-m', os.path.join(build, 'ps11.map'),
                        '-n', os.path.join(build, 'ps11.sym'), obj], check=True)
    except FileNotFoundError as e:
        sys.exit(f'{e.filename} not found: install RGBDS (https://rgbds.gbdev.io) or set RGBDS_DIR')
    except subprocess.CalledProcessError as e:
        sys.exit(e.returncode)
    with open(out, 'rb') as f:
        new = f.read()
    sha = hashlib.sha1(new).hexdigest()
    if new != rom:
        bad = [i for i, (a, b) in enumerate(zip(new, rom)) if a != b]
        print(f'DIFFERENT: {len(bad)} bytes, sizes {len(new)} and {len(rom)}; first at',
              ' '.join('%02x:%04x' % codemap.loc(i) for i in bad[:10]))
        sys.exit(1)
    print(f'{os.path.relpath(out)}: the same as the original (SHA-1 {sha})')


if __name__ == '__main__':
    main()
