# ppc.library.Os4

**Kikems ppc.library 2026** - a native PowerUP `ppc.library` for AmigaOS 4.1.

Old PowerUP programs (PPC software for the Phase5 CyberStorm PPC / Blizzard PPC
cards) load their PPC code through `ppc.library`. On AmigaOS 4 WarpOS programs
already run thanks to ReWarp, but there was no working PowerUP layer: the old
`ppc.library` emulation (46.x) does not work on AmigaOS 4.

This library runs PowerUP programs natively on the AmigaOS 4 PPC CPU. The 68k
part of a program runs under the AmigaOS 4 68k emulation, and its PPC ELF
objects are loaded and run as native code. The PowerUP API (tasks, messages,
ports, port lists, semaphores, signals, memory, timers, DOS calls, calls
between 68k and PPC, object attributes) is implemented on top of AmigaOS 4.

Binary releases: OS4Depot and Aminet (`PowerUP_OS4.lha`).

## Status (version 0.1, library 47.2)

Tested on an AmigaOne X5000 (AmigaOS 4.1 Final Edition) with:

- Tornado3D (PPC rendering, output identical to the reference)
- ImageFX 4.5 with the PowerStation PPC modules (JPEG, PNG, GaussianBlur,
  Fire, FXForge, PageCurler, Bubble, Liquid, Clouds, Lightning). ImageFX also
  needs the unofficial patch ImageFX45_OS4.
- The ppclibemu examples (hello_world, threadtest, timerobj, msgtest,
  portlists, objattr_demo)

Not supported yet: `PPCLoadObjectTagList` with a load hook.

## Building

### On AmigaOS 4 (native, with the SDK gcc)

```
Execute SDK:S/sdk-startup
Stack 4000000
make -f Makefile.os4
```

This builds `ppc.library` (about 86 KB). Copy it to `LIBS:` and reboot if
another `ppc.library` was already loaded.

Build sources from `RAM:`: when a file has just been changed on a network
share, AmigaOS 4 sometimes still reads the old version.

### Cross compiling

The same Makefile works with an AmigaOS 4 cross compiler (adtools, or the
`walkero/amigagccondocker` Docker image):

```
make -f Makefile.os4 CC=ppc-amigaos-gcc STRIP=ppc-amigaos-strip
```

### Build options

| Option | Use |
|---|---|
| `LIBNAME=pu2.library` | Build under another name, to test a new build while the installed `ppc.library` is still in memory (`OpenLibrary` with a path returns the library that is already loaded with the same name). Patch the library name in the test programs accordingly. |
| `LIBNAME=Tornado3Dppc.library` | Private build for Tornado3D that does not replace `ppc.library`. |
| `EXTRA=-DLIBPRI=1` | Give the library a higher priority in the library list. |

Compiler flags that matter: `-msdata=none -G0` (no small data), `-mstrict-align`,
`-fno-builtin`, and linking with `-nostartfiles -nostdlib` (the library uses its
own `os4/minilibc.c`).

## Source layout

| Path | Contents |
|---|---|
| `core/` | Platform independent core: ELF loader (`elfload.c`), PowerUP API (`ppcapi.c`, `ppcmisc.c`, `ppcobj.c`), table of PPC side imports (`imports.c`), PowerUP definitions (`powerup.h`). |
| `os4/` | AmigaOS 4 part: library base and interfaces (`lib_os4.c`), OS layer (`osdep_os4.c`), 68k jump table (`vec68k.h`), small libc (`minilibc.c`). |
| `tools/genvec.py` | Generates `os4/vec68k.h` (the 68k jump table: every LVO is an EmuTrap into native code) from `tools/ppc_lib.fd`. Run `python3 tools/genvec.py` after changing the 68k entry points. |
| `tools/PupRun.c` | Test launcher: loads a PowerUP ELF object through the 68k jump table (`PupRun [LIB=<path>] <object.elf> [args]`). Build on AmigaOS 4 with `gcc -O2 -o PupRun tools/PupRun.c -lauto`. |
| `tools/os4check.sh` | Type check of the OS4 sources with a generic PPC gcc and the AmigaOS 4 SDK includes (set `SDK=` in the script). |
| `linux/`, `Makefile.linux` | Test harness that runs the core on Linux PPC under `qemu-ppc` (fake 68k side). It expects the ppclibemu tests and the ppc-dev includes in `../../ext/` (see the Makefile). |

## Testing on Linux (optional)

```
apt install gcc-powerpc-linux-gnu qemu-user
make -f Makefile.linux test
```

## Thanks

- Frank Wille, for ppclibemu and its examples, used as reference and tests.
- Javier Rivas (Jabirulo) for testing and help.

Support: https://ko-fi.com/kikems
