/*
 * runelf.c - ejecuta un objeto ELF PowerUP en Linux (qemu-ppc) con la
 * ppc.library del núcleo: carga, PPCRunObject y código de salida.
 *
 * La página 0 se mapea con un SysBase de mentira en la dirección 4, porque
 * el arranque de vbcc lo lee de ahí (en OS4 se puede leer). Hay que
 * lanzar qemu con -B para que deje mapear la dirección 0:
 *   qemu-ppc -B 0x100000000 ./runelf objeto.elf [argumentos]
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

    if (argc < 2) { fprintf(stderr, "uso: runelf objeto.elf [args]\n"); return 20; }
    o = pu_LoadObject(argv[1]);
    if (!o) { fprintf(stderr, "runelf: no se puede cargar %s\n", argv[1]); return 20; }
    for (i = 2; i < argc; i++) { strcat(args, argv[i]); strcat(args, i + 1 < argc ? " " : ""); }
    strcat(args, "\n");
    r = pu_RunObject(o, argc > 2 ? args : NULL);
    fflush(stdout);
    fprintf(stderr, "runelf: %s devuelve %lu\n", argv[1], (unsigned long)r);
    pu_UnLoadObject(o);
    return (int)r;
}
