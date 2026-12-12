/*
 * osdep_linux.c - capa de sistema para probar el núcleo en Linux PPC
 * (powerpc-linux-gnu + qemu-ppc). Solo para pruebas en el PC.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>
#include <time.h>
#include <sys/time.h>
#include "../core/osdep.h"
u32 t3dppc_flags = 0;

void *os_alloc(u32 size, u32 flags)
{
    void *p = malloc(size);
    if (p && (flags & OS_MEMF_CLEAR)) memset(p, 0, size);
    return p;
}
void os_free(void *mem, u32 size) { (void)size; free(mem); }
void *os_allocvec(u32 size, u32 flags) { return os_alloc(size, flags); }
void os_freevec(void *mem) { free(mem); }

void *os_alloc_exec(u32 size)
{
    /* bloque con su tamaño delante para poder liberarlo con munmap */
    u32 total = size + 16;
    u8 *p = mmap(NULL, total, PROT_READ | PROT_WRITE | PROT_EXEC,
                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return NULL;
    *(u32 *)p = total;
    return p + 16;
}
void os_free_exec(void *mem)
{
    u8 *p = (u8 *)mem - 16;
    munmap(p, *(u32 *)p);
}

/* pools: una lista simple de bloques (suficiente para pruebas) */
struct lpool { u32 flags; };
void *os_pool_create(u32 flags, u32 puddle, u32 thresh)
{
    struct lpool *p = malloc(sizeof(*p));
    (void)puddle; (void)thresh;
    if (p) p->flags = flags;
    return p;
}
void os_pool_delete(void *pool) { free(pool); }
void *os_pool_alloc(void *pool, u32 size) { return os_alloc(size, ((struct lpool *)pool)->flags); }
void os_pool_free(void *pool, void *mem, u32 size) { (void)pool; (void)size; free(mem); }

void *os_readfh(void *fh, u32 *len)
{
    FILE *f = fh;
    long cur, n;
    void *b;
    cur = ftell(f); fseek(f, 0, SEEK_END); n = ftell(f) - cur; fseek(f, cur, SEEK_SET);
    b = malloc(n ? n : 1);
    if (b && fread(b, 1, n, f) != (size_t)n) { free(b); b = NULL; }
    if (b) *len = (u32)n;
    return b;
}

void *os_readfile(const char *name, u32 *len)
{
    if (!strncmp(name, "PROGDIR:", 8)) name += 8;
    FILE *f = fopen(name, "rb");
    long n;
    void *b;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(n);
    if (b && fread(b, 1, n, f) != (size_t)n) { free(b); b = NULL; }
    fclose(f);
    if (b) *len = (u32)n;
    return b;
}

struct os_sync { pthread_mutex_t m; pthread_cond_t c; };
os_sync *os_sync_new(void)
{
    os_sync *s = malloc(sizeof(*s));
    if (!s) return NULL;
    pthread_mutex_init(&s->m, NULL);
    pthread_cond_init(&s->c, NULL);
    return s;
}
void os_sync_free(os_sync *s) { pthread_mutex_destroy(&s->m); pthread_cond_destroy(&s->c); free(s); }
void os_sync_lock(os_sync *s) { pthread_mutex_lock(&s->m); }
void os_sync_unlock(os_sync *s) { pthread_mutex_unlock(&s->m); }
void os_sync_wait(os_sync *s) { pthread_cond_wait(&s->c, &s->m); }
void os_sync_wake(os_sync *s) { pthread_cond_broadcast(&s->c); }
int os_sync_wait_ms(os_sync *s, u32 ms)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += ms / 1000;
    ts.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (ts.tv_nsec >= 1000000000L) { ts.tv_sec++; ts.tv_nsec -= 1000000000L; }
    return pthread_cond_timedwait(&s->c, &s->m, &ts) == 0;
}


/* ---------------- tareas y señales ----------------
 * Cada hilo tiene su "tarea" con 32 señales, como exec. */
struct ltask {
    pthread_mutex_t m;
    pthread_cond_t c;
    u32 recvd, alloc;
};
static __thread struct ltask *self_task;

static struct ltask *new_ltask(void)
{
    struct ltask *t = calloc(1, sizeof(*t));
    pthread_mutex_init(&t->m, NULL);
    pthread_cond_init(&t->c, NULL);
    t->alloc = 0xffff;          /* las 16 de abajo, del sistema */
    return t;
}

os_task os_self(void)
{
    if (!self_task) self_task = new_ltask();
    return self_task;
}

struct thr { void (*fn)(void *); void *arg; struct ltask *t; };
static void *thr_main(void *a)
{
    struct thr t = *(struct thr *)a;
    free(a);
    self_task = t.t;
    t.fn(t.arg);
    return NULL;   /* la ltask se queda (la tarea PowerUP puede mirarla aún) */
}

os_task os_thread_start(const struct os_thread_opts *o, void (*fn)(void *), void *arg)
{
    pthread_t th;
    pthread_attr_t at;
    struct thr *t = malloc(sizeof(*t));
    if (!t) return NULL;
    t->fn = fn; t->arg = arg; t->t = new_ltask();
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, o->stacksize < 65536 ? 65536 : o->stacksize);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&th, &at, thr_main, t)) { free(t); return NULL; }
    return t->t;
}

void os_set_priority(os_task t, s32 pri) { (void)t; (void)pri; }

int os_run_sync(u32 stacksize, void (*fn)(void *), void *arg)
{
    (void)stacksize;
    fn(arg);
    return 1;
}

void os_yield(void) { usleep(20000); }

u64 os_micros(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (u64)tv.tv_sec * 1000000ULL + tv.tv_usec;
}

void os_signal(os_task tt, u32 sigs)
{
    struct ltask *t = tt;
    pthread_mutex_lock(&t->m);
    t->recvd |= sigs;
    pthread_cond_broadcast(&t->c);
    pthread_mutex_unlock(&t->m);
}

u32 os_wait(u32 sigs)
{
    struct ltask *t = os_self();
    u32 r;
    pthread_mutex_lock(&t->m);
    while (!(t->recvd & sigs)) pthread_cond_wait(&t->c, &t->m);
    r = t->recvd & sigs;
    t->recvd &= ~r;
    pthread_mutex_unlock(&t->m);
    return r;
}

u32 os_setsignal(u32 newsigs, u32 mask)
{
    struct ltask *t = os_self();
    u32 old;
    pthread_mutex_lock(&t->m);
    old = t->recvd;
    t->recvd = (old & ~mask) | (newsigs & mask);
    pthread_mutex_unlock(&t->m);
    return old;
}

s32 os_allocsignal(s32 n)
{
    struct ltask *t = os_self();
    if (n < 0) {
        for (n = 31; n >= 0; n--) if (!(t->alloc & (1UL << n))) break;
        if (n < 0) return -1;
    } else if (n > 31 || (t->alloc & (1UL << n)))
        return -1;
    t->alloc |= 1UL << n;
    t->recvd &= ~(1UL << n);
    return n;
}
void os_freesignal(s32 n) { if (n >= 0 && n < 32) ((struct ltask *)os_self())->alloc &= ~(1UL << n); }
u32 os_sigalloc_mask(void) { return ((struct ltask *)os_self())->alloc; }

/* ---------------- cachés ---------------- */
void os_cache_flush(void *addr, u32 len)
{
    __builtin___clear_cache((char *)addr, (char *)addr + len);
}
void os_cache_flush_all(void) { }
void os_cache_invalid(void *addr, u32 len) { (void)addr; (void)len; }

/* ---------------- 68k ----------------
 * No hay 68k: se registra la llamada. La prueba puede poner un
 * "emulador" de mentira en os_fake68k. */
u32 (*os_fake68k)(s32 lvo, void *func, u32 *regs);

u32 os_call68k(s32 lvo, u32 *regs)
{
    if (os_fake68k) return os_fake68k(lvo, NULL, regs);
    os_debug("pup: PPCCallOS LVO %ld (d0=%lu a6=%08lx) - no hay 68k en Linux\n",
             (long)lvo, (unsigned long)regs[0], (unsigned long)regs[14]);
    return 0;
}
u32 os_call68k_func(void *func, u32 *regs)
{
    if (os_fake68k) return os_fake68k(0, func, regs);
    os_debug("pup: PPCCallM68k %p - no hay 68k en Linux\n", func);
    return 0;
}

/* Gancho nativo: h_Entry (offset 8) se llama como entry(hook, obj, msg) */
u32 os_call_hook(void *hook, void *obj, void *msg)
{
    u32 (*e)(void *, void *, void *) = *(u32 (**)(void *, void *, void *))((u8 *)hook + 8);
    return e(hook, obj, msg);
}

/* ---------------- DOS ---------------- */
void *os_input(void)  { return stdin; }
void *os_output(void) { return stdout; }
void *os_open(const char *name, s32 mode)
{
    if (!strncmp(name, "CON:", 4) || !strncmp(name, "RAW:", 4)) return stdout;
    if (!strcmp(name, "*") || !strcmp(name, "CONSOLE:"))
        return mode == 1006 ? stdout : stdin;
    return fopen(name, mode == 1005 ? "rb" : mode == 1006 ? "wb" : "r+b");
}
s32 os_close(void *fh)
{
    if (fh == stdin || fh == stdout || fh == stderr) return 1;
    return fclose(fh) == 0;
}
s32 os_read(void *fh, void *buf, s32 len) { return (s32)fread(buf, 1, len, fh); }
s32 os_write(void *fh, const void *buf, s32 len)
{
    s32 n = (s32)fwrite(buf, 1, len, fh ? (FILE *)fh : stdout);
    fflush(fh ? (FILE *)fh : stdout);
    return n;
}
s32 os_seek(void *fh, s32 pos, s32 mode)
{
    long old = ftell(fh);
    if (fseek(fh, pos, mode == -1 ? SEEK_SET : mode == 0 ? SEEK_CUR : SEEK_END)) return -1;
    return (s32)old;
}
void os_kputc(char c) { fputc(c, stderr); }

void os_debug(const char *fmt, ...)
{
    va_list ap;
    if (!getenv("PUP_DEBUG")) return;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
}

u32 os_cpu_mhz(void) { return 2000; }
u32 os_cpu_count(void) { return 1; }
