"""Steps shared by dos/tools/build.py and nt/tools/build.py."""
import hashlib
import re
import subprocess


def check_source(folder):
    """The source has no assembler and no data written as raw bytes."""
    for path in sorted(folder.iterdir()):
        text = path.read_text('ascii')
        assert not re.search(r'\b(asm|__asm|_asm|__emit__)\b', text), f'{path.name}: assembler'
        assert not re.search(r'(\\x[0-9a-fA-F]{2}){3}', text), f'{path.name}: raw bytes in a string'
        assert not re.search(r'\b(0x[0-9a-fA-F]+[uUlL]*\s*,\s*){2}0x', text), \
            f'{path.name}: raw bytes in a table'


def message_numbers(msg, header):
    """Write the message numbers: a message's number is its position in the .MSG file."""
    text = msg.read_bytes().decode('latin1')
    names, pos = [], 0
    while (start := text.find('{', pos)) >= 0:
        name = re.search(r'([A-Z][A-Z0-9]*) $', text[pos:start])
        assert name, text[pos:start]
        names.append(name[1])
        pos = text.index('}', start) + 1
    assert 'LANGUAGE' not in names and '~' not in text      # neither occurs in TCPDMAIC.MSG
    rows = [f'/* {header.name}: message numbers of {msg.name}, written by the build */', '']
    rows += [f'#define {name:<8} {n}' for n, name in enumerate(names) if not name.startswith('LEVEL')]
    header.write_bytes('\r\n'.join(rows + ['']).encode('ascii'))


def compare(built, ref, refsha):
    """Print size, SHA-256 and `cmp -s` status; return the status."""
    assert hashlib.sha256(ref.read_bytes()).hexdigest() == refsha
    data = built.read_bytes()
    print(f'{built.name}  size {len(data)}  sha256 {hashlib.sha256(data).hexdigest()}')
    status = subprocess.run(['cmp', '-s', str(built), str(ref)]).returncode
    print(f'cmp -s exit {status}')
    return status
