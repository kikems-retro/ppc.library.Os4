/*
 * osdep_os4.c - capa de sistema del núcleo para AmigaOS 4 (nativo PPC)
 */
#include <exec/exec.h>
#include <exec/emulation.h>
#include <exec/exectags.h>
#include <dos/dos.h>
#include <dos/dostags.h>
#include <devices/timer.h>
#include <utility/hooks.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/utility.h>
#include <proto/timer.h>
#include <string.h>
#include "../core/osdep.h"

extern struct ExecIFace    *IExec;
extern struct DOSIFace     *IDOS;
extern struct UtilityIFace *IUtility;
extern struct TimerIFace   *ITimer;
int pup_debug = 0;
u32 t3dppc_flags = 0;

/* ---------------- memoria ---------------- */

void *os_alloc(u32 size, u32 flags)
{
    return IExec->AllocMem(size, flags);          /* respeta los flags 68k */
}
void os_free(void *mem, u32 size) { IExec->FreeMem(mem, size); }

void *os_allocvec(u32 size, u32 flags)
{
    (void)flags;
    return IExec->AllocVecTags(size, AVT_Type, MEMF_SHARED,
                               AVT_ClearWithValue, 0,
                               TAG_END);
}
void os_freevec(void *mem) { IExec->FreeVec(mem); }

void *os_alloc_exec(u32 size)
{
    return IExec->AllocVecTags(size, AVT_Type, MEMF_EXECUTABLE,
                               AVT_Alignment, 32,
                               AVT_ClearWithValue, 0,
                               TAG_END);
}
void os_free_exec(void *mem) { IExec->FreeVec(mem); }

void *os_pool_create(u32 flags, u32 puddle, u32 thresh)
{
    return IExec->CreatePool(flags, puddle, thresh);
}
void  os_pool_delete(void *pool) { IExec->DeletePool(pool); }
void *os_pool_alloc(void *pool, u32 size) { return IExec->AllocPooled(pool, size); }
void  os_pool_free(void *pool, void *mem, u32 size) { IExec->FreePooled(pool, mem, size); }

/* ---------------- ficheros ---------------- */

static void *read_rest(BPTR fh, u32 *len)
{
    int64 size = IDOS->GetFileSize(fh) - IDOS->GetFilePosition(fh);
    void *buf = NULL;
    if (size > 0 && size < 64 * 1024 * 1024) {
        buf = IExec->AllocVecTags((uint32)size, AVT_Type, MEMF_SHARED, TAG_END);
        if (buf && IDOS->Read(fh, buf, (int32)size) != (int32)size) {
            IExec->FreeVec(buf);
            buf = NULL;
        }
    }
    if (buf) *len = (u32)size;
    return buf;
}

void *os_readfile(const char *name, u32 *len)
{
    BPTR fh = IDOS->Open(name, MODE_OLDFILE);
    void *buf;
    if (!fh) return NULL;
    buf = read_rest(fh, len);
    IDOS->Close(fh);
    return buf;
}

void *os_readfh(void *fh, u32 *len) { return read_rest((BPTR)fh, len); }

/* ---------------- sincronización ----------------
 * Un mutex de exec y una lista de tareas esperando, cada una con su señal.
 * Se avisa con el mutex cogido, así que no se pierden avisos. */

struct waiter { struct MinNode node; struct Task *task; uint32 sigmask; };

struct os_sync {
    APTR mutex;
    struct MinList waiters;
};

os_sync *os_sync_new(void)
{
    os_sync *s = IExec->AllocVecTags(sizeof(*s), AVT_Type, MEMF_SHARED,
                                     AVT_ClearWithValue, 0, TAG_END);
    if (!s) return NULL;
    s->mutex = IExec->AllocSysObjectTags(ASOT_MUTEX, ASOMUTEX_Recursive, FALSE, TAG_END);
    if (!s->mutex) { IExec->FreeVec(s); return NULL; }
    IExec->NewMinList(&s->waiters);
    return s;
}

void os_sync_free(os_sync *s)
{
    IExec->FreeSysObject(ASOT_MUTEX, s->mutex);
    IExec->FreeVec(s);
}

void os_sync_lock(os_sync *s)   { IExec->MutexObtain(s->mutex); }
void os_sync_unlock(os_sync *s) { IExec->MutexRelease(s->mutex); }

/* ms = 0: sin límite. Devuelve 1 si hubo aviso. */
static int sync_wait(os_sync *s, u32 ms)
{
    struct waiter w;
    int8 bit = IExec->AllocSignal(-1);
    int woken = 0;
    if (bit < 0) {
        /* sin señales libres: espera activa suave */
        IExec->MutexRelease(s->mutex);
        IDOS->Delay(1);
        IExec->MutexObtain(s->mutex);
        return 0;
    }
    w.task = IExec->FindTask(NULL);
    w.sigmask = 1UL << bit;
    IExec->SetSignal(0, w.sigmask);
    IExec->AddTail((struct List *)&s->waiters, (struct Node *)&w.node);
    IExec->MutexRelease(s->mutex);
    if (!ms) {
        IExec->Wait(w.sigmask);
        woken = 1;
    } else {
        /* con límite: en pasos de 1/50 s */
        u32 left = (ms + 19) / 20;
        while (left--) {
            if (IExec->SetSignal(0, 0) & w.sigmask) { woken = 1; break; }
            IDOS->Delay(1);
        }
        if (!woken && (IExec->SetSignal(0, 0) & w.sigmask)) woken = 1;
    }
    IExec->MutexObtain(s->mutex);
    IExec->Remove((struct Node *)&w.node);
    IExec->SetSignal(0, w.sigmask);
    IExec->FreeSignal(bit);
    return woken;
}

void os_sync_wait(os_sync *s)            { sync_wait(s, 0); }
int  os_sync_wait_ms(os_sync *s, u32 ms) { return sync_wait(s, ms ? ms : 1); }

void os_sync_wake(os_sync *s)
{
    struct waiter *w;
    for (w = (struct waiter *)s->waiters.mlh_Head;
         w->node.mln_Succ;
         w = (struct waiter *)w->node.mln_Succ)
        IExec->Signal(w->task, w->sigmask);
}

/* ---------------- tareas ---------------- */

os_task os_self(void) { return IExec->FindTask(NULL); }

struct thr { void (*fn)(void *); void *arg; };

static int32 thr_entry(STRPTR args, int32 arglen, struct ExecBase *sysbase)
{
    struct thr *t = (struct thr *)IDOS->GetEntryData();
    void (*fn)(void *) = t->fn;
    void *arg = t->arg;
    (void)args; (void)arglen; (void)sysbase;
    IExec->FreeVec(t);
    if (t3dppc_flags & 4) {
        struct Task *me = IExec->FindTask(NULL);
        u8 *lo = (u8 *)me->tc_SPLower;
        u8 *sp = (u8 *)&me;           /* aproximación del puntero de pila */
        if (sp - 1024 > lo) {
            u8 *q;
            for (q = lo; q < sp - 1024; q++) *q = 0;
        }
    }
    if (t3dppc_flags & 8) {
        __asm__ volatile ("mtfsb1 29");
    }
    fn(arg);
    return 0;
}

/* La tarea nueva hereda la entrada/salida y el directorio actual de quien
 * la crea (como ppclibemu), salvo que se le den otros. */
os_task os_thread_start(const struct os_thread_opts *o, void (*fn)(void *), void *arg)
{
    struct thr *t = IExec->AllocVecTags(sizeof(*t), AVT_Type, MEMF_SHARED, TAG_END);
    struct Process *p;
    BPTR dir;
    if (!t) return NULL;
    t->fn = fn; t->arg = arg;
    dir = IDOS->DupLock(IDOS->GetCurrentDir());
    p = IDOS->CreateNewProcTags(
            NP_Entry,       (APTR)thr_entry,
            NP_EntryData,   t,
            NP_Name,        o->name,
            NP_StackSize,   o->stacksize,
            NP_Priority,    o->priority,
            NP_Child,       FALSE,
            NP_Input,       o->input  ? (BPTR)o->input  : IDOS->Input(),
            NP_Output,      o->output ? (BPTR)o->output : IDOS->Output(),
            NP_Error,       o->error  ? (BPTR)o->error  : IDOS->ErrorOutput(),
            NP_CloseInput,  FALSE,
            NP_CloseOutput, FALSE,
            NP_CloseError,  FALSE,
            NP_CurrentDir,  dir,
            TAG_END);
    if (!p) { IDOS->UnLock(dir); IExec->FreeVec(t); return NULL; }
    return (os_task)p;
}

void os_set_priority(os_task t, s32 pri) { IExec->SetTaskPri((struct Task *)t, pri); }

struct runsync { void (*fn)(void *); void *arg; };
static int32 runsync_entry(struct runsync *r) { r->fn(r->arg); return 0; }

int os_run_sync(u32 stacksize, void (*fn)(void *), void *arg)
{
    struct runsync r;
    r.fn = fn; r.arg = arg;
    IExec->NewStackRunTags((APTR)runsync_entry,
                           NSR_StackSize, stacksize,
                           NSR_Arg1, (uint32)&r,
                           TAG_END);
    return 1;
}

void os_yield(void) { IDOS->Delay(1); }

u64 os_micros(void)
{
    struct TimeVal tv;
    if (!ITimer) return 0;
    ITimer->GetUpTime(&tv);
    return (u64)tv.Seconds * 1000000ULL + tv.Microseconds;
}

/* ---------------- señales ---------------- */

void os_signal(os_task t, u32 sigs) { if (t) IExec->Signal((struct Task *)t, sigs); }
u32  os_wait(u32 sigs)               { return IExec->Wait(sigs); }
u32  os_setsignal(u32 n, u32 mask)   { return IExec->SetSignal(n, mask); }
s32  os_allocsignal(s32 n)           { return IExec->AllocSignal(n); }
void os_freesignal(s32 n)            { if (n >= 0) IExec->FreeSignal(n); }
u32  os_sigalloc_mask(void)          { return IExec->FindTask(NULL)->tc_SigAlloc; }

/* ---------------- cachés ---------------- */

void os_cache_flush(void *addr, u32 len)
{
    IExec->CacheClearE(addr, len, CACRF_ClearI | CACRF_ClearD);
}
void os_cache_flush_all(void) { IExec->CacheClearU(); }
void os_cache_invalid(void *addr, u32 len)
{
    IExec->CacheClearE(addr, len, CACRF_InvalidateD);
}

/* ---------------- 68k ----------------
 * regs = d0..d7, a0..a6. Se ejecuta el código 68k con el emulador; si es
 * una librería nativa, su trampa vuelve a PPC. */
static u32 emulate(void *pc, u32 *regs)
{
    return IExec->EmulateTags(pc,
        ET_RegisterD0, regs[0],  ET_RegisterD1, regs[1],
        ET_RegisterD2, regs[2],  ET_RegisterD3, regs[3],
        ET_RegisterD4, regs[4],  ET_RegisterD5, regs[5],
        ET_RegisterD6, regs[6],  ET_RegisterD7, regs[7],
        ET_RegisterA0, regs[8],  ET_RegisterA1, regs[9],
        ET_RegisterA2, regs[10], ET_RegisterA3, regs[11],
        ET_RegisterA4, regs[12], ET_RegisterA5, regs[13],
        ET_RegisterA6, regs[14],
        TAG_END);
}

u32 os_call68k(s32 lvo, u32 *regs)
{
    u8 *base = (u8 *)regs[14];
    if (!base) return 0;
    return emulate(base + lvo, regs);
}

u32 os_call68k_func(void *func, u32 *regs)
{
    if (!func) return 0;
    return emulate(func, regs);
}

u32 os_call_hook(void *hook, void *obj, void *msg)
{
    return IUtility->CallHookPkt((struct Hook *)hook, obj, msg);
}

/* ---------------- DOS ---------------- */

void *os_input(void)  { return (void *)IDOS->Input(); }
void *os_output(void) { return (void *)IDOS->Output(); }
void *os_open(const char *name, s32 mode) { return (void *)IDOS->Open(name, mode); }
s32   os_close(void *fh) { return fh ? IDOS->Close((BPTR)fh) : 0; }
s32   os_read(void *fh, void *buf, s32 len) { return IDOS->Read((BPTR)fh, buf, len); }
s32   os_write(void *fh, const void *buf, s32 len)
{
    if (fh) return IDOS->Write((BPTR)fh, buf, len);
    IExec->DebugPrintF("%.*s", (int)len, (const char *)buf);
    return len;
}
/* Seek de DOS: devuelve la posición anterior, o -1 */
s32   os_seek(void *fh, s32 pos, s32 mode)
{
    int64 old = IDOS->GetFilePosition((BPTR)fh);
    if (old < 0 || !IDOS->ChangeFilePosition((BPTR)fh, pos, mode)) return -1;
    return (s32)old;
}
void  os_kputc(char c) { char b[2]; b[0] = c; b[1] = 0; IExec->DebugPrintF("%s", b); }

/* ---------------- CPU ---------------- */

u32 os_cpu_mhz(void)
{
    uint64 hz = 0;
    IExec->GetCPUInfoTags(GCIT_ProcessorSpeed, &hz, TAG_END);
    return hz ? (u32)(hz / 1000000) : 2000;
}

u32 os_cpu_count(void)
{
    uint32 n = 1;
    IExec->GetCPUInfoTags(GCIT_NumberOfCPUs, &n, TAG_END);
    return n ? n : 1;
}
