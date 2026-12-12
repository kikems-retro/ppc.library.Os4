/*
 * fake68k.c - "68k" de mentira para las pruebas en Linux: SysBase en la
 * dirección 4 y las pocas llamadas de exec que usan los arranques de vbcc
 * y las pruebas de ppclibemu (OpenLibrary, CloseLibrary, Signal...).
 */
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
#include "../core/ppcapi.h"

extern u32 (*os_fake68k)(s32 lvo, void *func, u32 *regs);
int fake68k_verbose = 1;

static u32 fake68k(s32 lvo, void *func, u32 *regs)
{
    if (func) { fprintf(stderr, "[68k] CallM68k %p\n", func); return 0; }
    if (regs[14] == 0x800) {        /* exec */
        switch (lvo) {
        case -552:
            if (fake68k_verbose)
                fprintf(stderr, "[68k] OpenLibrary(\"%s\", %lu)\n", (char *)(size_t)regs[9], (unsigned long)regs[0]);
            return 0x00000900;
        case -414: return 0;                                     /* CloseLibrary */
        case -324: os_signal((os_task)(size_t)regs[9], regs[0]); return 0;   /* Signal */
        case -294: return (u32)(size_t)os_self();                /* FindTask */
        }
    }
    if (regs[14] == 0x900 && lvo == -216) return 1;              /* dos IsInteractive */
    if (regs[14] == 0x900 && lvo == -198) { usleep(regs[1] * 20000); return 0; }  /* dos Delay */
    fprintf(stderr, "[68k] LVO %ld a6=%08lx d0=%08lx d1=%08lx a0=%08lx a1=%08lx\n", (long)lvo,
            (unsigned long)regs[14], (unsigned long)regs[0], (unsigned long)regs[1],
            (unsigned long)regs[8], (unsigned long)regs[9]);
    return 0;
}

__attribute__((constructor)) static void fake68k_init(void)
{
    u8 *zp = mmap((void *)0, 4096, PROT_READ | PROT_WRITE,
                  MAP_FIXED | MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (zp == (void *)0) *(u32 *)4 = 0x00000800;
    else fprintf(stderr, "fake68k: no se pudo mapear la página 0 (usa qemu-ppc -B 0x100000000)\n");
    setvbuf(stdout, NULL, _IONBF, 0);
    os_fake68k = fake68k;
    pu_init();
    pu_misc_init();
}
