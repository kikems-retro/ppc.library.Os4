/*
 * PupRun - lanza un objeto ELF PowerUP con la ppc.library (pruebas)
 *
 *   PupRun [LIB=<ruta de ppc.library>] <objeto.elf> [argumentos...]
 *
 * Llama a la librería por su tabla 68k (PPCLoadObject, PPCCreateTask con
 * WAITFINISH), igual que lo haría un programa 68k, así que prueba también
 * las trampas. Hasta que esté el parche de LoadSeg (fase 3) es la forma de
 * arrancar los ELF desde el Shell.
 *
 * Con LIB= se abre la librería por su ruta: queda cargada en memoria con el
 * nombre "ppc.library" mientras PupRun la tenga abierta, sin tocar LIBS:.
 *
 * Compilar en la X5000: gcc -O2 -o PupRun PupRun.c
 */
#include <exec/exec.h>
#include <exec/emulation.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <string.h>
#include <stdio.h>

#define TAG_U 0x80000000UL
#define PPCTASKTAG_ARG1       (TAG_U + 0x20000 + 0x03)
#define PPCTASKTAG_ARG2       (TAG_U + 0x20000 + 0x04)
#define PPCTASKTAG_STACKSIZE  (TAG_U + 0x20000 + 0x0d)
#define PPCTASKTAG_BREAKSIGNAL (TAG_U + 0x20000 + 0x19)
#define PPCTASKTAG_WAITFINISH (TAG_U + 0x20000 + 0x31)

static const char ver[] = "$VER: PupRun 0.1 (11.12.2026) Kikems";

static uint32 lvo(struct Library *b, int off, uint32 a0, uint32 a1)
{
    return IExec->EmulateTags((uint8 *)b + off,
                              ET_RegisterA0, a0,
                              ET_RegisterA1, a1,
                              ET_RegisterA6, (uint32)b,
                              TAG_END);
}

int main(int argc, char **argv)
{
    const char *libpath = "ppc.library";
    struct Library *ppc;
    uint32 obj, res;
    char args[512];
    uint32 tags[11];
    int a = 1, i;

    if (a < argc && !strncasecmp(argv[a], "LIB=", 4)) libpath = argv[a++] + 4;
    if (a >= argc) {
        printf("Uso: PupRun [LIB=ruta/ppc.library] objeto.elf [argumentos]\n");
        return RETURN_WARN;
    }
    ppc = IExec->OpenLibrary(libpath, 46);
    if (!ppc) { printf("PupRun: no se puede abrir %s\n", libpath); return RETURN_FAIL; }
    printf("PupRun: %s %ld.%ld\n", ppc->lib_Node.ln_Name, (long)ppc->lib_Version, (long)ppc->lib_Revision);

    obj = lvo(ppc, -30, (uint32)argv[a], 0);            /* PPCLoadObject */
    if (!obj) {
        printf("PupRun: no se puede cargar %s\n", argv[a]);
        IExec->CloseLibrary(ppc);
        return RETURN_FAIL;
    }
    args[0] = 0;
    for (i = a + 1; i < argc; i++) {
        strncat(args, argv[i], sizeof(args) - strlen(args) - 3);
        if (i + 1 < argc) strcat(args, " ");
    }
    strcat(args, "\n");
    tags[0] = PPCTASKTAG_WAITFINISH;  tags[1] = 1;
    tags[2] = PPCTASKTAG_ARG1;        tags[3] = (uint32)args;
    tags[4] = PPCTASKTAG_ARG2;        tags[5] = 0;
    tags[6] = PPCTASKTAG_STACKSIZE;   tags[7] = 256 * 1024;
    tags[8] = PPCTASKTAG_BREAKSIGNAL; tags[9] = SIGBREAKF_CTRL_C;
    tags[10] = TAG_END;
    res = lvo(ppc, -84, obj, (uint32)tags);              /* PPCCreateTask */
    printf("PupRun: %s devuelve %lu\n", argv[a], (unsigned long)res);
    lvo(ppc, -36, obj, 0);                               /* PPCUnLoadObject */
    IExec->CloseLibrary(ppc);
    return res > 255 ? RETURN_FAIL : (int)res;
}
