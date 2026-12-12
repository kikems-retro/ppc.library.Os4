/*
 * test_legolas.c - core test with the real legolas.elf (qemu-ppc)
 *
 * 1. Loads and relocates legolas.elf with the PowerUP loader.
 * 2. Calls math functions of the module (checks .rodata/.data and the
 *    HA/LO relocations).
 * 3. Calls the module's malloc/free (PPCCreatePool/AllocVecPooled/...).
 * 4. Reproduces the Tornado3D protocol: creates the task with the same
 *    tags, sends a message id=2 (replied, keeps going) and one id=3
 *    (quits), and waits for the startup message as Tornado does on exit.
 */
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <math.h>
#include "../core/ppcapi.h"

static int fails = 0;
#define CHECK(c, ...) do { if (c) printf("  ok    " __VA_ARGS__); \
    else { printf("  FAIL  " __VA_ARGS__); fails++; } printf("\n"); } while (0)

typedef double (*fd1)(double);
typedef void *(*fmalloc)(u32);
typedef void (*ffree)(void *);

int main(int argc, char **argv)
{
    const char *file = argc > 1 ? argv[1] : "legolas.elf";
    struct elf_object *o;
    void *ret, *taskport, *task, *m;
    u32 *startdata, *rdata;
    void *rport, *xport, *smsg, *rmsg;

    printf("== loading %s\n", file);
    pu_init(); pu_misc_init();
    o = pu_LoadObject(file);
    CHECK(o != NULL, "PPCLoadObject");
    if (!o) return 1;
    CHECK(o->entry == o->text + 4, "entry = .text+4 (Start), skips the traceback word");
    CHECK(elf_symbol(o, "Start") == o->entry, "symbol Start matches the entry");

    printf("== module math (data relocations)\n");
    {
        fd1 f_floor = (fd1)elf_symbol(o, "floor");
        fd1 f_ceil  = (fd1)elf_symbol(o, "ceil");
        fd1 f_sqrt  = (fd1)elf_symbol(o, "sqrt");
        fd1 f_log   = (fd1)elf_symbol(o, "log");
        fd1 f_exp   = (fd1)elf_symbol(o, "exp");
        fd1 f_sin   = (fd1)elf_symbol(o, "sin");
        fd1 f_cos   = (fd1)elf_symbol(o, "cos");
        fd1 f_tan   = (fd1)elf_symbol(o, "tan");
        fd1 f_atan  = (fd1)elf_symbol(o, "atan");
        double v;
        if (f_floor) { v = f_floor(2.75);  CHECK(v == 2.0, "floor(2.75) = %g", v); }
        if (f_ceil)  { v = f_ceil(2.25);   CHECK(v == 3.0, "ceil(2.25) = %g", v); }
        if (f_sqrt)  { v = f_sqrt(2.0);    CHECK(fabs(v - 1.41421356237) < 1e-9, "sqrt(2) = %.12f", v); }
        if (f_log)   { v = f_log(10.0);    CHECK(fabs(v - 2.302585093) < 1e-8, "log(10) = %.10f", v); }
        if (f_exp)   { v = f_exp(1.0);     CHECK(fabs(v - 2.718281828) < 1e-8, "exp(1) = %.10f", v); }
        if (f_sin)   { v = f_sin(0.5);     CHECK(fabs(v - 0.4794255386) < 1e-9, "sin(0.5) = %.10f", v); }
        if (f_cos)   { v = f_cos(0.5);     CHECK(fabs(v - 0.8775825619) < 1e-9, "cos(0.5) = %.10f", v); }
        if (f_tan)   { v = f_tan(0.5);     CHECK(fabs(v - 0.5463024898) < 1e-9, "tan(0.5) = %.10f", v); }
        if (f_atan)  { v = f_atan(1.0);    CHECK(fabs(v - 0.7853981634) < 1e-9, "atan(1) = %.10f", v); }
        printf("  (functions found: floor %p ceil %p sqrt %p log %p exp %p sin %p cos %p tan %p atan %p)\n",
               (void*)f_floor,(void*)f_ceil,(void*)f_sqrt,(void*)f_log,(void*)f_exp,(void*)f_sin,(void*)f_cos,(void*)f_tan,(void*)f_atan);
    }

    printf("== module malloc/free (PowerUP pools)\n");
    {
        fmalloc f_malloc = (fmalloc)elf_symbol(o, "malloc");
        ffree f_free = (ffree)elf_symbol(o, "free");
        u8 *p = f_malloc ? f_malloc(1000) : NULL;
        CHECK(p != NULL, "malloc(1000) = %p", (void *)p);
        if (p) { memset(p, 0xaa, 1000); f_free(p); CHECK(1, "free"); }
    }

    printf("== Tornado3D protocol\n");
    /* like 0xa8a10.. in the 68k executable */
    {
        struct pu_tagitem none[] = { { PU_TAG_DONE, 0 } };
        rport = pu_CreatePort(none);         /* $6b60: replies */
        xport = pu_CreatePort(none);         /* $6b5c */
        smsg  = pu_CreateMessage(rport, 4);  /* $6b64: startup */
        startdata = pu_AllocVec(4, 0);       /* $6b74 */
        *startdata = (u32)(size_t)xport;
        {
            struct pu_tagitem tags[] = {
                { PPCTASKTAG_STARTUP_MSG, (u32)(size_t)smsg },
                { PPCTASKTAG_STARTUP_MSGDATA, (u32)(size_t)startdata },
                { PPCTASKTAG_STARTUP_MSGLENGTH, 4 },
                { PPCTASKTAG_STARTUP_MSGID, 0 },
                { PPCTASKTAG_MSGPORT, 1 },
                { PPCTASKTAG_STACKSIZE, 0xb71b0 },
                { PPCTASKTAG_NAME, (u32)(size_t)"PPC render blazer" },
                { PPCTASKTAG_CACHEFLUSH, 0 },
                { PU_TAG_DONE, 0 } };
            task = pu_CreateTask(o, tags);
        }
        CHECK(task != NULL, "PPCCreateTask");
        {
            struct pu_tagitem q[] = { { PPCTASKINFOTAG_MSGPORT, 0 }, { PU_TAG_DONE, 0 } };
            taskport = (void *)(size_t)pu_GetTaskAttrs(task, q);
        }
        CHECK(taskport != NULL, "PPCGetTaskAttrs(MSGPORT) = %p", taskport);
        rmsg = pu_CreateMessage(rport, 0x14);   /* $6b6c */
        rdata = pu_AllocVec(0x14, 1);           /* $6b78 */
        memset(rdata, 0, 0x14);

        /* non-render message: legolas replies and keeps going */
        pu_SendMessage(taskport, rmsg, rdata, 0x14, 2);
        pu_WaitPort(rport);
        m = pu_GetMessage(rport);
        CHECK(m == rmsg, "message id=2 replied");

        /* id=3: quit (like 0xa8b78 on exit) */
        pu_SendMessage(taskport, rmsg, rdata, 0x14, 3);
        {
            int got_reply = 0, got_startup = 0;
            while (!(got_reply && got_startup)) {
                pu_WaitPort(rport);
                while ((m = pu_GetMessage(rport)) != NULL) {
                    if (m == rmsg) got_reply = 1;
                    if (m == smsg) got_startup = 1;
                }
            }
            CHECK(got_reply, "message id=3 replied");
            CHECK(got_startup, "startup message returned when the task ends");
        }
        /* A finished task frees itself (as in ppclibemu): PPCDeleteTask
         * may come first (it frees it) or later (returns FALSE). */
        pu_DeleteTask(task);
        pu_DeleteMessage(rmsg);
        pu_FreeVec(rdata);
        pu_FreeVec(startdata);
        pu_DeleteMessage(smsg);
        CHECK(pu_DeletePort(xport) && pu_DeletePort(rport), "PPCDeletePort");
        {
            int i;
            for (i = 0; i < 100 && pu_busy(); i++) usleep(10000);
            CHECK(!pu_busy(), "no tasks or ports left alive");
        }
    }
    pu_UnLoadObject(o);
    printf("== %s\n", fails ? "THERE ARE FAILURES" : "all OK");
    (void)ret;
    return fails ? 1 : 0;
}
