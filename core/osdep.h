/*
 * osdep.h - capa de sistema del núcleo de la ppc.library PowerUP
 *
 * El núcleo (cargador ELF + API PowerUP) no sabe en qué sistema corre.
 * Implementaciones:
 *   linux/osdep_linux.c  -> pruebas con qemu-ppc (pthreads)
 *   os4/osdep_os4.c      -> librería nativa de AmigaOS 4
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

/* Flags de memoria de exec (los que nos interesan) */
#define OS_MEMF_PUBLIC  (1UL<<0)
#define OS_MEMF_CHIP    (1UL<<1)
#define OS_MEMF_FAST    (1UL<<2)
#define OS_MEMF_CLEAR   (1UL<<16)
/* Bits de caché propios de PowerUP (ppclib/memory.h): en OS4 la caché es
 * coherente y no significan nada; se quitan antes de llamar a exec. */
#define PU_MEMF_PPCBITS ((1UL<<22)|(1UL<<23)|(1UL<<24)|(1UL<<25))

/* Memoria normal (respeta los flags de exec que pida el programa) */
void *os_alloc(u32 size, u32 flags);
void  os_free(void *mem, u32 size);
void *os_allocvec(u32 size, u32 flags);
void  os_freevec(void *mem);

/* Memoria ejecutable (para el código PPC cargado) */
void *os_alloc_exec(u32 size);
void  os_free_exec(void *mem);

/* Pools de memoria */
void *os_pool_create(u32 flags, u32 puddle, u32 thresh);
void  os_pool_delete(void *pool);
void *os_pool_alloc(void *pool, u32 size);
void  os_pool_free(void *pool, void *mem, u32 size);

/* Lee un fichero entero; devuelve buffer (os_freevec) y longitud */
void *os_readfile(const char *name, u32 *len);
/* Lee el resto de un fichero ya abierto (PPCELFLOADTAG_FILE) */
void *os_readfh(void *fh, u32 *len);

/* Sincronización: cerrojo + espera/aviso */
typedef struct os_sync os_sync;
os_sync *os_sync_new(void);
void     os_sync_free(os_sync *s);
void     os_sync_lock(os_sync *s);
void     os_sync_unlock(os_sync *s);
/* Llamar con el cerrojo cogido: lo suelta, espera aviso y lo vuelve a coger */
void     os_sync_wait(os_sync *s);
/* Igual, pero vuelve tras 'ms' milisegundos como mucho; 1 si hubo aviso */
int      os_sync_wait_ms(os_sync *s, u32 ms);
/* Llamar con el cerrojo cogido: despierta a todos los que esperan */
void     os_sync_wake(os_sync *s);

/* Tareas del sistema (en OS4, un struct Task/Process) */
typedef void *os_task;
os_task os_self(void);

struct os_thread_opts {
    const char *name;
    u32  stacksize;
    s32  priority;
    void *input, *output, *error;   /* NULL = los de quien la crea */
};
/* Arranca fn(arg) en una tarea nueva; devuelve la tarea o NULL */
os_task os_thread_start(const struct os_thread_opts *o, void (*fn)(void *), void *arg);
void    os_set_priority(os_task t, s32 pri);
/* Ejecuta fn(arg) en la tarea actual con una pila de 'stacksize' bytes */
int     os_run_sync(u32 stacksize, void (*fn)(void *), void *arg);
/* Ceder la CPU un momento (un tick): para los bucles de espera activa de
 * los programas, que en una tarjeta PowerUP no frenaban al otro procesador */
void    os_yield(void);
/* Reloj en microsegundos (para los temporizadores) */
u64     os_micros(void);

/* Señales (las de exec de la tarea) */
void os_signal(os_task t, u32 sigs);
u32  os_wait(u32 sigs);
u32  os_setsignal(u32 newsigs, u32 mask);
s32  os_allocsignal(s32 n);
void os_freesignal(s32 n);
u32  os_sigalloc_mask(void);       /* señales reservadas de la tarea actual */
#define OS_SIGBREAKF_CTRL_C (1UL<<12)

/* Cachés */
void  os_cache_flush(void *addr, u32 len);   /* tras escribir código */
void  os_cache_flush_all(void);
void  os_cache_invalid(void *addr, u32 len);

/* Llamadas al 68k. regs: d0..d7, a0..a6 (15 valores).
 * os_call68k: función de librería, base = a6, lvo negativo.
 * os_call68k_func: dirección absoluta de código 68k. */
u32   os_call68k(s32 lvo, u32 *regs);
u32   os_call68k_func(void *func, u32 *regs);

/* Llama a un gancho (struct Hook, 68k o nativo) con objeto y mensaje */
u32   os_call_hook(void *hook, void *obj, void *msg);

/* DOS (BPTR en OS4; FILE* en Linux) */
void *os_input(void);
void *os_output(void);
void *os_open(const char *name, s32 mode);
s32   os_close(void *fh);
s32   os_read(void *fh, void *buf, s32 len);
s32   os_write(void *fh, const void *buf, s32 len);
s32   os_seek(void *fh, s32 pos, s32 mode);

/* Salida de depuración (registro de depuración en OS4) */
void  os_kputc(char c);

/* Depuración (puede no hacer nada) */
#ifdef __amigaos4__
#include <proto/exec.h>
extern int pup_debug;
#define os_debug(...) do { if (pup_debug) IExec->DebugPrintF(__VA_ARGS__); } while (0)
#else
void  os_debug(const char *fmt, ...);
#endif

/* Opciones de prueba (variable de entorno pup_flags / t3dppc_flags):
 *  1 = rellenar con ceros los márgenes de los bloques grandes
 *  2 = rellenar con ceros toda la memoria que pide el módulo PPC
 *  4 = rellenar con ceros la pila de la tarea PPC antes de arrancarla
 *  8 = FPSCR con NI=1 (modo no IEEE: denormales a cero) */
extern u32 t3dppc_flags;

/* Info del procesador para PPCGetAttrs */
u32   os_cpu_mhz(void);
u32   os_cpu_count(void);

#endif
