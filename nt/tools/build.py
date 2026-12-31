"""Build tcpdmaic.DLL (Vircom DMA Client for ICO 1.02, Worldgroup NT) from ../src.

    python3 -I tools/build.py            clean rebuild and comparison with ref/tcpdmaic.DLL
    python3 -I tools/build.py compile    compile and link again in the Wine prefix of the last build

Borland C++ 5.0 (BCC32, TLINK32, IMPLIB) under Wine, in a private prefix of this folder.
TLINK32 runs under libfaketime, for the date it writes in the PE header.
"""
import datetime
import hashlib
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC, OBJ, OUT = ROOT.parent / 'src', ROOT / 'obj', ROOT / 'out'
PREFIX = ROOT / 'wineprefix'
sys.path.insert(0, str(ROOT.parent / 'tools'))
from common import check_source, compare, message_numbers     # noqa: E402

DEDOS = Path(os.environ.get('RETRO_WORKSPACE', '.'))
BC = DEDOS / 'research/nt-gsbl/toolchain/BC50'
IMPLIB = DEDOS / 'research/nt-gsbl/toolchain/BC5/BIN/IMPLIB.EXE'
RTLINC = DEDOS / 'research/nt-gsbl/toolchain/BC5/INCLUDE'
HEADERS = DEDOS / 'research/wg310-nt/dlls/trees/wg-3.00/server/inc'
SDK = DEDOS / 'research/elwynor-rebuilds/ezeglobs/build/nt-sdk'
ICODEF = DEDOS / 'research/dos-ico/work/wg300/server/dlib/galtcpip.def'
FAKETIME = DEDOS / 'research/elwynor-rebuilds/ezedmpst/classic/EZEDMPST/libfaketime.so.1'
TOOLS = {
    BC / 'BIN/bcc32.exe': '30740914bef525244166b5920cb404f27b3f7ef875c091f1088d8b47ac491ee5',
    BC / 'BIN/tlink32.exe': '811f05efdf6e7c3b3a18f3783f1690dca56c6351b698491bac809fbbb354c616',
    IMPLIB: 'be83476ab78d9bff5026e52c8d74a82a7f728c23ac6f21e1fff08ef78108d277',
    BC / 'LIB/c0d32.obj': 'b9055fd26dfc135921efe41bd940021929911dfec914f203a7abb08722dc9088',
    BC / 'LIB/cw32mti.lib': 'f34b5be14c04cc865d92d8964e84998d339209fb07d242deabab9b31c849a90e',
    BC / 'LIB/import32.lib': 'fbea7a2ac0f8ed1542b6d328ee43877d1e3d9b36b426672fff65d9adb2ac1cbe',
    SDK / 'wgserver.lib': '8b69ca2630fc128733bb2b12ec979cd03e66fcb0b0c728e059708e546dd4de6a',
    SDK / 'galgsbl.lib': 'f66af0311b9b16c13344af49ef0e33b987a597082d7912ccc25f504bd5816996',
    ICODEF: '75dd9a2a7686dcc1e40b8116ae6b849364205dc909c7b7771115c8bae834467e',
    FAKETIME: '3d522c40cd5512310b3dac770d33ef8d2d27f766d79171d0799796ea8497dd13',
}
REF = ROOT / 'ref/tcpdmaic.DLL'
REFSHA = '8e63915ccd7a368f8d89033d30c558645d84c926213268cf356880244f8aa1dc'
LINKED = datetime.datetime(1997, 5, 30, 9, 35, 6)     # the time in the PE header of the reference

FLAGS = '-c -w- -3 -a4 -WM -D_RTLDLL -d -K -k- -DGCWINNT -DIPSWITCH -Ot'.split()


def win(path):
    return 'Z:' + str(path).replace('/', '\\')


def environment(**more):
    env = dict(os.environ, DISPLAY='', WINEDEBUG='-all', WINEPREFIX=str(PREFIX),
               WINEDLLOVERRIDES='winemenubuilder.exe=d', TZ='UTC')
    env.update(more)
    return env


def run(command, log, env=None):
    with log.open('wb') as out:     # a file: Wine's services would keep a pipe open for good
        done = subprocess.run([str(c) for c in command], cwd=OBJ, env=env or environment(),
                              stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT, timeout=300)
    text = log.read_bytes().decode('latin1')
    if done.returncode or re.search(r'^\s*(Error|Fatal)', text, re.M):
        raise SystemExit(f'{log.name}: exit {done.returncode}\n{text[-3000:]}')
    return text


def server(env, option):
    """wineserver of WINEPREFIX, which is this folder's: -p keeps it running, -k ends it."""
    assert env['WINEPREFIX'] == str(PREFIX)
    if option == '-k':
        subprocess.run(['wineserver', '-k'], env=env, stderr=subprocess.DEVNULL)
        subprocess.run(['wineserver', '-w'], env=env, stderr=subprocess.DEVNULL, timeout=60)
        return
    subprocess.Popen(['wineserver', option], env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                     stderr=subprocess.DEVNULL, start_new_session=True)
    time.sleep(1)


def compile_unit(flags=FLAGS, name='TCPDMAIC'):
    include = ['-I' + ';'.join(win(p) for p in (SRC, OBJ, HEADERS, RTLINC))]
    run(['wine', BC / 'BIN/bcc32.exe', *flags, *include, '-o' + win(OBJ / f'{name}.OBJ'),
         win(SRC / 'TCPDMAIC.C')], OBJ / f'{name}.LOG')


def link():
    # The LIBRARY line of the SDK's definition file has no name: IMPLIB takes that of the file, in capitals.
    lib, definition = OBJ / 'GALTCPIP.LIB', OBJ / 'GALTCPIP.DEF'
    shutil.copyfile(ICODEF, definition)
    run(['wine', IMPLIB, '-c', win(lib), win(definition)], OBJ / 'IMPLIB.LOG')
    objects = [BC / 'LIB/c0d32.obj', OBJ / 'TCPDMAIC.OBJ']
    # The order of the libraries decides the order of the imports.
    libraries = [BC / 'LIB/cw32mti.lib', BC / 'LIB/import32.lib', lib, SDK / 'wgserver.lib', SDK / 'galgsbl.lib']
    response = OBJ / 'LINK.RSP'
    response.write_text(' '.join(['-Tpd -ap -c -m -V3.10', *map(win, objects)])
                        + f",{win(OUT / 'tcpdmaic.DLL')},{win(OUT / 'TCPDMAIC.MAP')},"
                        + ' '.join(map(win, libraries)) + '\n')
    server(environment(), '-k')
    fake = environment(LD_PRELOAD=str(FAKETIME), FAKETIME=LINKED.strftime('%Y-%m-%d %H:%M:%S'),
                       FAKETIME_DONT_FAKE_MONOTONIC='1')
    server(fake, '-p')
    try:
        run(['wine', BC / 'BIN/tlink32.exe', '@' + win(response)], OBJ / 'LINK.LOG', fake)
    finally:
        server(fake, '-k')


def main():
    for path, digest in TOOLS.items():
        assert hashlib.sha256(path.read_bytes()).hexdigest() == digest, path
    check_source(SRC)
    again = sys.argv[1:2] == ['compile']
    server(environment(), '-k')
    for folder in (OBJ, OUT) if again else (OBJ, OUT, PREFIX):
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir()
    if not again:
        run(['wineboot', '-u'], OBJ / 'WINEBOOT.LOG')
    server(environment(), '-p')
    message_numbers(ROOT / 'ref/TCPDMAIC.MSG', OBJ / 'DMAMSG.H')
    compile_unit()
    link()
    return compare(OUT / 'tcpdmaic.DLL', REF, REFSHA)


if __name__ == '__main__':
    sys.exit(main())
