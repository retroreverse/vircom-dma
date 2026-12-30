# Vircom DMA Client for ICO 1.02: Worldgroup DOS and NT

C reconstructions of Vircom's `TCPDMAIC.DLL`. Both builds are byte-identical to the vendor file
(`cmp -s` exit 0). Two clean rebuilds of each in a row gave these results on 2026-12-23.

| | `dos/` | `nt/` |
|---|---|---|
| Built file | `dos/out/TCPDMAIC.DLL` | `nt/out/tcpdmaic.DLL` |
| Format | 16-bit NE, Phar Lap 286 DOS-Extender | 32-bit PE |
| Size | 22,165 | 20,480 |
| SHA-256 (built = reference) | `f6b413aee00622fe4e527b0560f85059133abf3fbc1e78d592e8c1aebfea4c95` | `8e63915ccd7a368f8d89033d30c558645d84c926213268cf356880244f8aa1dc` |
| `cmp -s` | exit 0 | exit 0 |

Both are built from one source, `src/TCPDMAIC.C` and `src/TCPDMAIC.H`. `#ifdef GCWINNT` covers SDK naming
differences, one error number and an extra branch of the activation check that only the NT file has.

**DMA** is Vircom's "Distributed MajorBBS Architecture". The client passes a user of the main BBS on to a
module page of a second system and relays the session.

## Build

    python3 -I dos/tools/build.py
    python3 -I nt/tools/build.py

Each run empties `obj/` and `out/`, builds, prints size, SHA-256 and `cmp -s` status, and exits 0 only on an
exact match. The scripts first check the SHA-256 of the compiler, linker and libraries. Nothing changes a DLL
after the linker has written it.

`DMAMSG.H` (message numbers) is written by the builds from `ref/TCPDMAIC.MSG`.
`dos/tools/nediff.py` and `nt/tools/pediff.py` list differing instructions if a change breaks the match.
The NT build makes its own Wine prefix (`nt/wineprefix`, about 750 MB). It was deleted after the last run.

The kits are used in place from elsewhere in this workspace (paths at the top of each `build.py`), so the
builds do not run without the workspace.

## Archives

All under `MAJORBBS-WORLDGROUP/2 Modules/Internet & Networking/`. They were only read; `_Cracks/` was not opened.

| Archive in `ICO DMA Client/` | `TCPDMAIC.DLL` inside | Size | SHA-256 | |
|---|---|---|---|---|
| `ICO DMA Client 1.00 DOS.zip` | 1996-03-11 | 21,141 | `d3be39b5…` | not built |
| `ICO DMA Client 1.02 DOS.zip` | 1997-05-22 | 22,165 | `f6b413ae…` | **built** |
| `ICO DMA Client unknown (1996-11-05) NT.zip` | 1996-12-12 | 20,480 | `94560004…` | not built |
| `ICO DMA Client unknown (1996-11-06) NT.zip` | 1997-05-30 | 20,480 | `8e63915c…` | **built** |

- The dates in the NT archive names are misleading. The `1996-11-06` one is the newer: its DLL was linked on
  1997-05-30 09:35:06, its `WG.INI` says version 1.02, and its release notes run to May 22, 1997 (ASCII/binary mode switching), as DOS 1.02's do.
- The two NT DLLs have the same size but are different files.
- DOS: `ICODMA.ZIP` inside the archive. NT: `TCPDMAIC.Z` (InstallShield 3). The NT documentation is
  `tcpdmaic.doc` (Word) in the same archive; it was not copied to `ref/`.

### Is there a DMA Server?

**No separate DMA Server archive was found, but the server itself is there.** It is a mode of Vircom's
MajorTCP/IP, switched on with its own activation code (option `DMACODE`, "Activation Code for DMA Server", in
`TCPLIBM.MSG`). The code is in `TCPLIB.DLL`; that of 2.22-0 has the text `DMA Server`, `DMA Login from %s` and the
client's `RLID` and `RUID` fields. Vircom's announcement (`DMA21.rel`) says DMA ships with MajorTCP/IP.

Archives with both the `DMACODE` option and the server's activation format in `TCPLIB.DLL`, in
`Vircom Major TCP-IP/`:

- `TCPLIB 1.5 DOS` (all five: `1513b4`, `72e3bb`, `8c909f`, `d3ca47`, `e556a5`)
- `TCPLIB 1.78-3`, `2.00-0`, `2.00-8`, `2.10-6`, `2.22-0`
- `Vircom Major TCP-IP 1.5 DOS [TCPMISC]` (its `TCPLIB.DLL` is the same file as in `d3ca47`)

Also `TCPLIB/TCPLIB 2.0 DOS Upgrade.zip`, whose `TCPLIB.DLL` is the same file as in `72e3bb`. `TCPLIB 1.76-6`
has the older DMA protocol but no `DMACODE`; `1.52-1` has neither.

All of these are for DOS. No NT server was found. The other archives in the folder were searched by file name
(including nested zips, not installer payloads), not by content. None of the server files was reconstructed.

## Toolchains

**DOS**, under headless DOSBox Staging, with the kits mounted read-only:

- Borland C++ 4.52 `BCC`, TLINK 7.00.
- Flags: `-2 -P-c -d -mh! -h -Tt -DTSC_C -DPHARLAP -K -c -Ob -Oe -Os -k- -Ol -Op -g0 -w- -v`
  `-DPACSOFT -DGCDOS -DGCDOSP`. `-v` matters: without it more function endings are merged than in the reference.
- Link: `C0PHDLL`, `PHAPI`, then `GALTCPIP` and `GALHPAC` (ICO 2.00), `GALIMP` and `GSBLIMP` (Worldgroup 2.00
  SDK); options `/m /Twd /s /n`. The .DEF file is the one word `PROTMODE`.
- Headers: Worldgroup 2.00 SDK and ICO 2.00.

**NT**, under Wine with `WINEPREFIX=nt/wineprefix` and `WINEDLLOVERRIDES=winemenubuilder.exe=d`:

- Borland C++ 5.0 of February 1996: `BCC32`, TLINK32 1.6.71, `c0d32.obj`, `cw32mti.lib`, `import32.lib`.
  The later kit's `BCC32` does not match.
- Flags: `-c -w- -3 -a4 -WM -D_RTLDLL -d -K -k- -DGCWINNT -DIPSWITCH -Ot`; link `-Tpd -ap -c -m -V3.10`
- Library order: `cw32mti`, `import32`, `GALTCPIP`, `wgserver`, `galgsbl`. It decides the order of the import
  tables. In a trial of all 120 orders, no other gave the reference's order.
- `GALTCPIP.LIB` is made by IMPLIB from the Worldgroup 3.00 SDK's `galtcpip.def`, copied as `GALTCPIP.DEF`. That
  file names no library, so IMPLIB takes the file name, and the capitals end up in the DLL.
- TLINK32 runs under libfaketime at 1997-05-30 09:35:06, the time in the reference's PE header. This version
  writes it in packed DOS format (0x4c6322be), which tools such as `objdump` show as a date in 2010.
- Headers: Worldgroup 3.00 server. That Borland kit's `INCLUDE` lacks `sys/`, so the run-time headers come
  from a later BC5 kit.

## Checks

- `cmp -s` exit 0 and equal SHA-256 for both, twice, each from a clean rebuild (NT with a new Wine prefix).
- No inline assembler and no runs of three or more raw hex bytes in `src/`; both builds enforce it. The CRC-32
  table is computed by macros from its eight single-bit entries.
- **Not done:** neither DLL has been loaded in a Worldgroup server or connected to a DMA Server.

## Notes on the source

The module follows Galacticomm's ICO Rlogin client (`RLOGIN.C`). The entry point, message and text variable
names are the original ones; other names are descriptive. Identical bytes do not prove identical source.

Forms that the exact match depends on:

- `lport` and `lastport` are `UINT`.
- `sendlogon`: `rc=dmasnd(dmaptr); rc=(rc >= 0);` as two statements.
- `nextport`: the copy in `port`.
- `chkact`: `crc=crc%1000000L`, and `nusers=min(...)` in the NT-only branch but not at the end.

Vendor faults, kept because the bytes require them:

- `sendlogon`: `CRDT=%u` in the format has no matching argument, so the server gets whatever is on the stack.
- `dmasts`: new input is stored after what is already in the buffer, but `dmasbf` is then given the start of
  the buffer. With unsent data waiting, old bytes are sent again in place of the new ones.
- `dmacall` (NT): a failed bind is compared with 47, which is not Winsock's `WSAEADDRINUSE`, so the retry on
  another port does not start for that error.
- `nextport` is never called.

## Before sharing

`ref/` holds vendor files, and `chkact` is the vendor's activation check, needed for the match. No activation
code is included. Keep this folder out of the clean-room repositories.
