"""Compare out/tcpdmaic.DLL with ref/tcpdmaic.DLL: differing bytes per section, then differing instructions.

    python3 -I tools/pediff.py [lines]
"""
import difflib
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILT, REF = ROOT / 'out/tcpdmaic.DLL', ROOT / 'ref/tcpdmaic.DLL'


def sections(data):
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    yield 'headers', data[:0x400]
    for i in range(struct.unpack_from('<H', data, pe + 6)[0]):
        at = pe + 0xf8 + 40 * i
        size, start = struct.unpack_from('<2I', data, at + 16)
        yield data[at:at + 8].rstrip(b'\0').decode(), data[start:start + size]


def instructions(path):
    text = subprocess.run(['objdump', '-d', '-M', 'intel', '--no-show-raw-insn', '-j', 'CODE', str(path)],
                          capture_output=True, text=True).stdout
    rows = [m.groups() for line in text.splitlines() if (m := re.match(r'\s*([0-9a-f]+):\t(.*?)\s*$', line))]
    # addresses move when a function changes size, so leave them out of the comparison
    return [a for a, _ in rows], [re.sub(r'0x40[0-9a-f]{4}', 'ADDR', t) for _, t in rows], [t for _, t in rows]


def main():
    limit = int(sys.argv[1]) if len(sys.argv) > 1 else 80
    for (name, a), (_, b) in zip(sections(BUILT.read_bytes()), sections(REF.read_bytes())):
        print(f'{name:8} {len(a):6} {len(b):6}  differing bytes {sum(x != y for x, y in zip(a, b))}')
    (_, a, ours), (at, b, theirs) = instructions(BUILT), instructions(REF)
    shown = 0
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
        if tag == 'equal':
            continue
        print(f'-- ref {at[min(j1, len(at) - 1)]}')
        print('\n'.join([f'  ours {t}' for t in ours[i1:i2]] + [f'  REF  {t}' for t in theirs[j1:j2]]))
        shown += i2 - i1 + j2 - j1
        if shown > limit:
            break


if __name__ == '__main__':
    main()
