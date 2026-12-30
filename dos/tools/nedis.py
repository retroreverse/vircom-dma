"""Annotated listing of a 16-bit NE image, with relocation targets written beside the operands.

    python3 -I tools/nedis.py FILE [segment]
"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from ne import NE     # noqa: E402


def listing(image, segment):
    s = image.segs[segment - 1]
    rels = {r['off']: r for r in image.rels if r['seg'] == segment}
    with tempfile.NamedTemporaryFile(suffix='.bin') as f:
        f.write(s['data'])
        f.flush()
        text = subprocess.run(['objdump', '-D', '-b', 'binary', '-m', 'i8086', '-M', 'intel', f.name],
                              capture_output=True, text=True).stdout
    for line in text.splitlines():
        m = re.match(r'\s*([0-9a-f]+):\t([0-9a-f ]+)\t?(.*)', line)
        if not m:
            continue
        at, size = int(m[1], 16), len(m[2].split())
        notes = [f"{r['target']}" + (f"/t{r['type']}") for k in range(at, at + size) if (r := rels.get(k))]
        yield at, re.sub(r'\s+', ' ', m[3]).strip(), notes


if __name__ == '__main__':
    image = NE(sys.argv[1])
    print('modules', image.mods, 'names', image.names, 'entries', image.entries)
    for s in image.segs:
        print({k: v for k, v in s.items() if k != 'data'})
    for n in ([int(sys.argv[2])] if len(sys.argv) > 2 else [s['n'] for s in image.segs if s['code']]):
        print(f'--- segment {n}')
        for at, text, notes in listing(image, n):
            print(f'{at:04x} {text}', *notes)
