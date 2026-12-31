"""Build TCPDMAIC.DLL (Vircom DMA Client for ICO 1.02, Worldgroup DOS) from ../src.

    python3 -I tools/build.py       clean rebuild and comparison with ref/TCPDMAIC.DLL

Borland C++ 4.52 (BCC, TLINK 7.00) under headless DOSBox Staging.  The kits are mounted read-only.
Exit 0 only if every tool succeeded and the DLL is byte-identical.
"""
import hashlib
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC, OBJ, OUT = ROOT.parent / 'src', ROOT / 'obj', ROOT / 'out'
sys.path.insert(0, str(ROOT.parent / 'tools'))
from common import check_source, compare, message_numbers     # noqa: E402

DEDOS = Path(os.environ.get('RETRO_WORKSPACE', '.'))
ICO = DEDOS / 'research/dos-ico'
WG200 = DEDOS / 'research/wg200-patches'
MOUNTS = {
    'b': ICO / 'toolchain/BC45',        # Borland C++ 4.52
    'p': ICO / 'toolchain/PHAR312',     # Phar Lap 286|DOS-Extender SDK 3.12
    'i': ICO / 'ico200/inc',            # ICO 2.00 headers
    's': WG200 / 'work/base200/src',    # Worldgroup 2.00 SDK headers
    'l': WG200 / 'toolchain/WG20DLIB',  # Worldgroup 2.00 SDK import libraries
    'm': ICO / 'build/implib',          # import libraries of the ICO 2.00 DLLs
}
TOOLS = {
    ('b', 'BIN/BCC.EXE'): 'd9ac724e30c19492ed71ee8edb99cbfc9ecfed934b8d13df0da4fbc89fc163a7',
    ('b', 'BIN/TLINK.EXE'): '9e6a56c81c8fd8b25dca93802f9cdb170c415b7379ba022beb666b47259eeddb',
    ('p', 'BC4/LIB/C0PHDLL.OBJ'): 'dcfbc031cab0ca55e1e23fb7725d46e6f80b897b213ed2c2578924d64b7d21b2',
    ('p', 'BC4/LIB/PHAPI.LIB'): '9a3858381611d55bbdcafa8e3fdb797a759badfca3e0e367dc41cfa618c0ff1c',
    ('l', 'GALIMP.LIB'): 'ca6ef38bf659f1ded02dc8be45d378a2cd426003a7dc60408b9d408dc16c0375',
    ('l', 'GSBLIMP.LIB'): 'dfaffac657aa31836d763fa40a0204298d56767037f955be2a6267eb1e705fe8',
    ('m', 'GALTCPIP.LIB'): '907cf0d371ff4422161dab8f4c20a6766b20bc75cdc38624666b364017487195',
    ('m', 'GALHPAC.LIB'): 'bc10a41e8b86f0d51dca8647fd6b312d64bd3493e637188a262d003f3f22bdac',
}
REF = ROOT / 'ref/TCPDMAIC.DLL'
REFSHA = 'f6b413aee00622fe4e527b0560f85059133abf3fbc1e78d592e8c1aebfea4c95'
# the SDK's MAKDLL.CFG, without its output directory and warning switches
FLAGS = ('-2 -P-c -d -mh! -h -Tt -DTSC_C -DPHARLAP -K -c -Ob -Oe -Os -k- -Ol -Op -g0 -w- -v '
         '-DPACSOFT -DGCDOS -DGCDOSP')
CONF = ('[sdl]\noutput=surface\n[dosbox]\nmemsize=32\n[cpu]\ncore=normal\ncpu_cycles=max\n'
        '[mixer]\nnosound=true\n')


def crlf(path, lines):
    path.write_bytes(('\r\n'.join(lines) + '\r\n').encode('ascii'))


def dosbox(batch, timeout=300):
    """Run a batch file in obj/ (drive C:); no window, no sound."""
    home = OBJ / 'home'
    home.mkdir()
    (home / 'dosbox.conf').write_text(CONF)
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    env.pop('DISPLAY', None)
    env.pop('WAYLAND_DISPLAY', None)
    for kind in ('CONFIG', 'STATE', 'CACHE', 'DATA'):
        env[f'XDG_{kind}_HOME'] = str(home / kind.lower())
        (home / kind.lower()).mkdir()
    command = ['timeout', str(timeout), 'dosbox-staging', '-conf', str(home / 'dosbox.conf'), '-noprimaryconf']
    for drive, path in MOUNTS.items():
        command += ['-c', f'mount {drive} "{path}" -ro']
    command += ['-c', f'mount c "{OBJ}"', '-c', 'c:', '-c', batch, '-c', 'exit']
    with (OBJ / 'DOSBOX.LOG').open('w') as log:
        return subprocess.run(command, env=env, stdin=subprocess.DEVNULL, stdout=log,
                              stderr=subprocess.STDOUT).returncode


def build(flags=FLAGS):
    for folder in (OBJ, OUT):
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir()
    message_numbers(ROOT / 'ref/TCPDMAIC.MSG', OBJ / 'DMAMSG.H')
    for name in ('TCPDMAIC.C', 'TCPDMAIC.H'):
        crlf(OBJ / name, (SRC / name).read_text('ascii').splitlines())
    crlf(OBJ / 'BUILD.CFG', [flags, r'-IC:\;I:\;S:\;B:\INCLUDE;P:\INC'])
    crlf(OBJ / 'BUILD.LNK', [r'P:\BC4\LIB\C0PHDLL +', 'TCPDMAIC', 'TCPDMAIC', 'TCPDMAIC /m',
                             r'P:\BC4\LIB\PHAPI M:\GALTCPIP M:\GALHPAC L:\GALIMP L:\GSBLIMP /Twd /s /n',
                             'TCPDMAIC'])
    crlf(OBJ / 'TURBOC.CFG', [''])
    crlf(OBJ / 'TLINK.CFG', [''])
    crlf(OBJ / 'TCPDMAIC.DEF', ['PROTMODE'])
    crlf(OBJ / 'RUN.BAT', ['@echo off', r'set PATH=B:\BIN',
                           'BCC @BUILD.CFG TCPDMAIC.C > BCC.LOG', 'if errorlevel 1 goto end',
                           'TLINK @BUILD.LNK > TLINK.LOG', 'if errorlevel 1 goto end',
                           'echo ok > DONE', ':end'])
    code = dosbox('call RUN.BAT')
    for name in ('BCC.LOG', 'TLINK.LOG'):
        if (OBJ / name).exists():
            print('\n'.join(line for line in (OBJ / name).read_text('cp437').splitlines()
                            if re.match(r'(Error|Fatal|Warning|Undefined)', line)))
    if code or not (OBJ / 'DONE').exists():
        raise SystemExit(f'build failed (dosbox exit {code}); see {OBJ}')
    shutil.move(OBJ / 'TCPDMAIC.DLL', OUT / 'TCPDMAIC.DLL')


if __name__ == '__main__':
    for (drive, name), digest in TOOLS.items():
        assert hashlib.sha256((MOUNTS[drive] / name).read_bytes()).hexdigest() == digest, name
    check_source(SRC)
    build()
    sys.exit(compare(OUT / 'TCPDMAIC.DLL', REF, REFSHA))
