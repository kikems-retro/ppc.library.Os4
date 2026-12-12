/*
 * osdep.h - system layer of the PowerUP ppc.library core
 *
 * The core (ELF loader + PowerUP API) does not know which system it runs on.
 * Implementations:
 *   linux/osdep_linux.c  -> tests with qemu-ppc (pthreads)
 *   os4/osdep_os4.c      -> native AmigaOS 4 library
 */
#ifndef PUP_OSDEP_H
#define PUP_OSDEP_H

#include <stdint.h>
#include <stddef.h>

typedef uint32_t u32;
typedef int32_t  s32;
typedef uint16_t u16;
typedef int16_t  s16;
typedef int8_t   s8;
typedef uint8_t  u8;
typedef int64_t  s64;
typedef uint64_t u64;

/* exec memory flags (the ones we care about) */
#define OS_MEMF_PUBLIC  (1UL<<0)
#define OS_MEMF_CHIP    (1UL<<1)
#define OS_MEMF_FAST    (1UL<<2)
#define OS_MEMF_CLEAR   (1UL<<16)
/* PowerUP's own cache bits (ppclib/memory.h): on OS4 the cache is
 * coherent and they mean nothing; they are removed before calling exec. */
#define PU_MEMF_PPCBITS ((1UL<<22)|(1UL<<23)|(1UL<<24)|(1UL<<25))

/* Normal memory (honours the exec flags the program asks for) */
void *os_alloc(u32 size, u32 flags);
void  os_free(void *mem, u32 size);
void *os_allocvec(u32 size, u32 flags);
void  os_freevec(void *mem);

/* Executable memory (for the loaded PPC code) */
void *os_alloc_exec(u32 size);
void  os_free_exec(void *mem);

/* Memory pools */
void *os_pool_create(u32 flags, u32 puddle, u32 thresh);
void  os_pool_delete(void *pool);
void *os_pool_alloc(void *pool, u32 size);
void  os_pool_free(void *pool, void *mem, u32 size);

/* Reads a whole file; returns the buffer (os_freevec) and length */
void *os_readfile(const char *name, u32 *len);
/* Reads the rest of an already open file (PPCELFLOADTAG_FILE) */
void *os_readfh(void *fh, u32 *len);

/* Synchronisation: lock + wait/notify */
typedef struct os_sync os_sync;
os_sync *os_sync_new(void);
void     os_sync_free(os_sync *s);
void     os_sync_lock(os_sync *s);
void     os_sync_unlock(os_sync *s);
/* Call with the lock held: releases it, waits for a notify and takes it again */
void     os_sync_wait(os_sync *s);
/* Same, but returns after 'ms' milliseconds at most; 1 if notified */
int      os_sync_wait_ms(os_sync *s, u32 ms);
/* Call with the lock held: wakes up all waiters */
void     os_sync_wake(os_sync *s);

/* System tasks (on OS4, a struct Task/Process) */
typedef void *os_task;
os_task os_self(void);

struct os_thread_opts {
    const char *name;
    u32  stacksize;
    s32  priority;
    void *input, *output, *error;   /* NULL = those of the creator */
};
/* Starts fn(arg) in a new task; returns the task or NULL */
os_task os_thread_start(const struct os_thread_opts *o, void (*fn)(void *), void *arg);
void    os_set_priority(os_task t, s32 pri);
/* Runs fn(arg) in the current task with a stack of 'stacksize' bytes */
int     os_run_sync(u32 stacksize, void (*fn)(void *), void *arg);
/* Yield the CPU for a moment (one tick): for the busy-wait loops of
 * programs, which on a PowerUP card did not slow down the other CPU */
void    os_yield(void);
/* Clock in microseconds (for the timers) */
u64     os_micros(void);

/* Signals (the exec signals of the task) */
void os_signal(os_task t, u32 sigs);
u32  os_wait(u32 sigs);
u32  os_setsignal(u32 newsigs, u32 mask);
s32  os_allocsignal(s32 n);
void os_freesignal(s32 n);
u32  os_sigalloc_mask(void);       /* reserved signals of the current task */
#define OS_SIGBREAKF_CTRL_C (1UL<<12)

/* Caches */
void  os_cache_flush(void *addr, u32 len);   /* after writing code */
void  os_cache_flush_all(void);
void  os_cache_invalid(void *addr, u32 len);

/* Calls to the 68k. regs: d0..d7, a0..a6 (15 values).
 * os_call68k: library function, base = a6, negative lvo.
 * os_call68k_func: absolute address of 68k code. */
u32   os_call68k(s32 lvo, u32 *regs);
u32   os_call68k_func(void *func, u32 *regs);

/* Calls a hook (struct Hook, 68k or native) with object and message */
u32   os_call_hook(void *hook, void *obj, void *msg);

/* DOS (BPTR on OS4; FILE* on Linux) */
void *os_input(void);
void *os_output(void);
void *os_open(const char *name, s32 mode);
s32   os_close(void *fh);
s32   os_read(void *fh, void *buf, s32 len);
s32   os_write(void *fh, const void *buf, s32 len);
s32   os_seek(void *fh, s32 pos, s32 mode);

/* Debug output (debug log on OS4) */
void  os_kputc(char c);

/* Debugging (may do nothing) */
#ifdef __amigaos4__
#include <proto/exec.h>
extern int pup_debug;
#define os_debug(...) do { if (pup_debug) IExec->DebugPrintF(__VA_ARGS__); } while (0)
#else
void  os_debug(const char *fmt, ...);
#endif

/* Test options (environment variable pup_flags / t3dppc_flags):
 *  1 = zero-fill the guard margins of large blocks
 *  2 = zero-fill all memory the PPC module allocates
 *  4 = zero-fill the PPC task stack before starting it
 *  8 = FPSCR with NI=1 (non-IEEE mode: denormals to zero) */
extern u32 t3dppc_flags;

/* Processor info for PPCGetAttrs */
u32   os_cpu_mhz(void);
u32   os_cpu_count(void);

#endif
