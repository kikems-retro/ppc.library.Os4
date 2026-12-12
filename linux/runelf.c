/*
 * runelf.c - runs a PowerUP ELF object on Linux (qemu-ppc) with the
 * core ppc.library: load, PPCRunObject and exit code.
 *
 * Page 0 is mapped with a fake SysBase at address 4, because the vbcc
 * startup code reads it from there (on OS4 it can be read). qemu must be
 * started with -B so that address 0 can be mapped:
 *   qemu-ppc -B 0x100000000 ./runelf object.elf [arguments]
 */
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "../core/ppcapi.h"

int main(int argc, char **argv)
{

    void *o;
    u32 r;
    char args[256] = "";
    int i;

    if (argc < 2) { fprintf(stderr, "usage: runelf object.elf [args]\n"); return 20; }
    o = pu_LoadObject(argv[1]);
    if (!o) { fprintf(stderr, "runelf: cannot load %s\n", argv[1]); return 20; }
    for (i = 2; i < argc; i++) { strcat(args, argv[i]); strcat(args, i + 1 < argc ? " " : ""); }
    strcat(args, "\n");
    r = pu_RunObject(o, argc > 2 ? args : NULL);
    fflush(stdout);
    fprintf(stderr, "runelf: %s returns %lu\n", argv[1], (unsigned long)r);
    pu_UnLoadObject(o);
    return (int)r;
}
