"""Compare out/TCPDMAIC.DLL with ref/TCPDMAIC.DLL: differing bytes per segment, then differing instructions.

    python3 -I tools/nediff.py [lines]
"""
import difflib
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from ne import NE               # noqa: E402
from nedis import listing       # noqa: E402


def main():
    limit = int(sys.argv[1]) if len(sys.argv) > 1 else 80
    built, ref = NE(ROOT / 'out/TCPDMAIC.DLL'), NE(ROOT / 'ref/TCPDMAIC.DLL')
    key = lambda r: (r['seg'], r['off'], r['type'], r['target'])     # noqa: E731
    for a, b in zip(built.segs, ref.segs):
        fixups = [sorted(key(r) for r in x.rels if r['seg'] == a['n']) for x in (built, ref)]
        print(f"segment {a['n']}  {a['size']:6} {b['size']:6}  differing bytes "
              f"{sum(x != y for x, y in zip(a['data'], b['data']))}  same relocations {fixups[0] == fixups[1]}")
    ours, theirs = list(listing(built, 2)), list(listing(ref, 2))
    # jump targets move when a function changes size, so leave them out of the comparison
    a, b = ([(re.sub(r'^(j\w+|call) 0x[0-9a-f]+', r'\1', t),
              [re.sub(r"\('int', 2, \d+\)", 'CODE', n) for n in notes].__str__()) for _, t, notes in rows]
            for rows in (ours, theirs))
    shown = 0
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
        if tag == 'equal':
            continue
        print(f'-- ref {theirs[min(j1, len(theirs) - 1)][0]:04x}')
        print('\n'.join([f'  ours {t} {" ".join(n)}' for _, t, n in ours[i1:i2]]
                        + [f'  REF  {t} {" ".join(n)}' for _, t, n in theirs[j1:j2]]))
        shown += i2 - i1 + j2 - j1
        if shown > limit:
            break


if __name__ == '__main__':
    main()
