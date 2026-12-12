/*
 * ppcapi.c - núcleo de la API PowerUP (ppc.library): memoria, puertos,
 *            mensajes, tareas, señales, objetos y E/S
 *
 * PowerUP: los puertos no pertenecen a ninguna tarea (cualquiera puede
 * esperar en ellos) y los mensajes llevan data/length/id. Aquí un puerto es
 * una cola protegida por un cerrojo con espera/aviso (os_sync).
 *
 * Una tarea PPC es una tarea del sistema (en OS4, un proceso). Sus señales
 * PowerUP son las señales del sistema de esa tarea.
 */
#include <string.h>
#include "ppcapi.h"

#define MAGIC_PORT 0x50555054   /* "PUPT" */
#define MAGIC_MSG  0x5055534d   /* "PUSM" */
#define MAGIC_TASK 0x5055544b   /* "PUTK" */

struct pu_msg;

/* Todas las colas de puertos van con un único cerrojo global (g_ports_sync)
 * que nunca se libera: así borrar un puerto no puede pillar a otra tarea a
 * medias dentro de su cerrojo (en una tarjeta PowerUP el 68k y el PPC eran
 * dos procesadores; aquí comparten CPU y los "while (!PPCDeletePort(p));"
 * de los programas se cruzan con el otro lado). */
struct pu_port {
    u32 magic;
    struct pu_msg *head, *tail;
    struct pu_port *next;      /* lista de puertos con nombre */
    char *name;
    u32 users;                 /* PPCObtainPort */
    struct pu_portlist *plist; /* lista de puertos que lo vigila (o NULL) */
};

struct pu_msg {
    u32 magic;
    struct pu_msg *next;
    struct pu_port *reply;
    void *data;
    u32 length;
    u32 id;
    u32 type;              /* 0 = libre, 1 = enviado, 2 = contestado */
    struct pu_port *in;    /* cola en la que está (o NULL) */
};
#define MSGTYPE_FREE  0
#define MSGTYPE_SENT  1
#define MSGTYPE_REPLY 2

struct pu_task {
    u32 magic;
    struct pu_task *next;      /* lista global de tareas */
    char name[64];
    struct elf_object *obj;
    void *entry;
    u32 args[8];
    struct pu_port *port;
    int own_port;
    struct pu_msg *startup;
    void *sdata;
    u32 slength, sid;
    u32 stacksize;
    s32 priority;
    u32 breaksig;
    u32 extuser;
    void *input, *output, *error;
    os_task ostask;
    u32 result;
    int sync;                  /* síncrona (WAITFINISH / RunObject) */
    int deleting;              /* PPCDeleteTask la está esperando */
    int autofree;              /* terminó y se libera sola */
    volatile u32 finished;
    void *jmpbuf[8];           /* para PPCFinishTask (__builtin_setjmp) */
    os_sync *done;
};

static os_sync *g_lock;            /* lista de tareas y puertos con nombre */
os_sync *pu_glock(void) { return g_lock; }
static os_sync *g_ports_sync;      /* colas de todos los puertos */
#define PS g_ports_sync
static struct pu_task *g_tasks;
static struct pu_port *g_ports;

int pu_init(void)
{
    if (!g_lock) g_lock = os_sync_new();
    if (!g_ports_sync) g_ports_sync = os_sync_new();
    return g_lock != NULL && g_ports_sync != NULL;
}

/* No se puede descargar la librería con tareas o puertos con nombre vivos */
int pu_busy(void)
{
    return g_tasks != NULL || g_ports != NULL;
}

void pu_cleanup(void)
{
    if (g_lock) { os_sync_free(g_lock); g_lock = NULL; }
    if (g_ports_sync) { os_sync_free(g_ports_sync); g_ports_sync = NULL; }
}

/* ------------------------------------------------------------------ */
/* etiquetas */

const struct pu_tagitem *pu_next_tag(const struct pu_tagitem **tp)
{
    const struct pu_tagitem *t = *tp;
    while (t) {
        switch (t->tag) {
        case PU_TAG_DONE:   *tp = NULL; return NULL;
        case PU_TAG_IGNORE: t++; break;
        case PU_TAG_MORE:   t = (const struct pu_tagitem *)(size_t)t->data; break;
        case PU_TAG_SKIP:   t += t->data + 1; break;
        default:            *tp = t + 1; return t;
        }
    }
    *tp = NULL;
    return NULL;
}

const struct pu_tagitem *pu_find_tag(u32 tag, const struct pu_tagitem *tags)
{
    const struct pu_tagitem *t;
    while ((t = pu_next_tag(&tags)) != NULL)
        if (t->tag == tag) return t;
    return NULL;
}

u32 pu_get_tag(const struct pu_tagitem *tags, u32 tag, u32 def)
{
    const struct pu_tagitem *t = pu_find_tag(tag, tags);
    return t ? t->data : def;
}

/* ------------------------------------------------------------------ */
/* objetos ELF */

void *pu_LoadObject(const char *name)
{
    return elf_load(name, pu_imports);
}

void *pu_LoadObjectTagList(const struct pu_tagitem *tags)
{
    const char *name = (const char *)(size_t)pu_get_tag(tags, PPCELFLOADTAG_ELFNAME, 0);
    const u8 *addr = (const u8 *)(size_t)pu_get_tag(tags, PPCELFLOADTAG_ELFADDRESS, 0);
    u32 len = pu_get_tag(tags, PPCELFLOADTAG_ELFLENGTH, 0);
    void *fh = (void *)(size_t)pu_get_tag(tags, PPCELFLOADTAG_FILE, 0);

    if (pu_find_tag(PPCELFLOADTAG_HOOK, tags))
        os_debug("pup: PPCLoadObjectTagList: HOOK sin implementar\n");
    if (addr)
        return elf_load_mem(addr, len ? len : 0x7fffffff, name ? name : "memoria", pu_imports);
    if (fh) {
        u32 flen;
        u8 *buf = os_readfh(fh, &flen);
        struct elf_object *o;
        if (!buf) return NULL;
        o = elf_load_mem(buf, flen, name ? name : "fichero", pu_imports);
        os_freevec(buf);
        return o;
    }
    if (name) return elf_load(name, pu_imports);
    return NULL;
}

void pu_UnLoadObject(void *obj)
{
    elf_unload((struct elf_object *)obj);
}

/* ------------------------------------------------------------------ */
/* memoria */

/* legolas.elf (Tornado3D) lee a veces una fila antes (y después) de sus
 * mapas de bits. En un Amiga clásico eso lee basura sin más; en OS4 la
 * página anterior puede no estar mapeada y la tarea revienta. Por eso los
 * bloques grandes llevan un margen delante y detrás. */
#define BIG_BLOCK  8192
#define BIG_PAD    32768

static u32 pad_for(u32 size) { return size >= BIG_BLOCK ? BIG_PAD : 0; }

static void zero(u8 *p, u32 n) { while (n--) *p++ = 0; }

static void prep_block(u8 *base, u32 pad, u32 inner)
{
    if (t3dppc_flags & 2) { zero(base, inner + 2 * pad); return; }
    if ((t3dppc_flags & 1) && pad) {
        zero(base, pad);
        zero(base + pad + inner, pad);
    }
}

static u32 memflags(u32 f) { return f & ~PU_MEMF_PPCBITS; }

void *pu_AllocMem(u32 size, u32 flags)
{
    u32 pad;
    u8 *p;
    if (!size) size = 1;
    pad = pad_for(size);
    p = os_alloc(size + 2 * pad, memflags(flags));
    if (p) prep_block(p, pad, size);
    return p ? p + pad : NULL;
}

void pu_FreeMem(void *mem, u32 size)
{
    u32 pad;
    if (!mem) return;
    if (!size) size = 1;
    pad = pad_for(size);
    os_free((u8 *)mem - pad, size + 2 * pad);
}

/* AllocVec: cabecera de 8 bytes con la dirección real del bloque */
void *pu_AllocVec(u32 size, u32 flags)
{
    u32 pad, *p;
    if (!size) size = 1;
    pad = pad_for(size);
    p = os_alloc(size + 8 + 2 * pad, memflags(flags));
    if (!p) return NULL;
    prep_block((u8 *)p, pad, size + 8);
    ((u32 *)((u8 *)p + pad))[0] = (u32)(size_t)p;
    ((u32 *)((u8 *)p + pad))[1] = size + 8 + 2 * pad;
    return (u8 *)p + pad + 8;
}

void pu_FreeVec(void *mem)
{
    u32 *h;
    if (!mem) return;
    h = (u32 *)((u8 *)mem - 8);
    os_free((void *)(size_t)h[0], h[1]);
}

void *pu_CreatePool(u32 flags, u32 puddle, u32 thresh)
{
    if (!puddle) puddle = 4096;
    if (thresh > puddle) thresh = puddle;
    return os_pool_create(memflags(flags), puddle, thresh);
}
int pu_DeletePool(void *pool)  { if (pool) os_pool_delete(pool); return 1; }

void *pu_AllocPooled(void *pool, u32 size)
{
    u32 pad;
    u8 *p;
    if (!pool) return NULL;
    if (!size) size = 1;
    pad = pad_for(size);
    p = os_pool_alloc(pool, size + 2 * pad);
    if (p) prep_block(p, pad, size);
    return p ? p + pad : NULL;
}

void pu_FreePooled(void *pool, void *mem, u32 size)
{
    u32 pad;
    if (!pool || !mem) return;
    if (!size) size = 1;
    pad = pad_for(size);
    os_pool_free(pool, (u8 *)mem - pad, size + 2 * pad);
}

void *pu_AllocVecPooled(void *pool, u32 size)
{
    u32 pad, total, *p;
    if (!pool) return NULL;
    if (!size) size = 1;
    pad = pad_for(size);
    total = size + 8 + 2 * pad;
    p = os_pool_alloc(pool, total);
    if (!p) return NULL;
    prep_block((u8 *)p, pad, size + 8);
    ((u32 *)((u8 *)p + pad))[0] = (u32)(size_t)p;
    ((u32 *)((u8 *)p + pad))[1] = total;
    return (u8 *)p + pad + 8;
}

void pu_FreeVecPooled(void *pool, void *mem)
{
    u32 *h;
    if (!pool || !mem) return;
    h = (u32 *)((u8 *)mem - 8);
    os_pool_free(pool, (void *)(size_t)h[0], h[1]);
}

/* ------------------------------------------------------------------ */
/* puertos y mensajes */

static int is_port(struct pu_port *p) { return p && p->magic == MAGIC_PORT; }
static int is_msg(struct pu_msg *m)   { return m && m->magic == MAGIC_MSG; }

static void set_error(const struct pu_tagitem *tags, u32 tag, u32 err)
{
    const struct pu_tagitem *t = pu_find_tag(tag, tags);
    if (t && t->data) *(u32 *)(size_t)t->data = err;
}

void *pu_CreatePort(const struct pu_tagitem *tags)
{
    const char *name = (const char *)(size_t)pu_get_tag(tags, PPCPORTTAG_NAME, 0);
    struct pu_port *p;

    if (name) {
        struct pu_port *q;
        os_sync_lock(g_lock);
        for (q = g_ports; q; q = q->next)
            if (!strcmp(q->name, name)) break;
        os_sync_unlock(g_lock);
        if (q) { set_error(tags, PPCPORTTAG_ERROR, PPCPORTERROR_PORTEXISTS); return NULL; }
    }
    p = os_allocvec(sizeof(*p), OS_MEMF_CLEAR | OS_MEMF_PUBLIC);
    if (!p) { set_error(tags, PPCPORTTAG_ERROR, PPCPORTERROR_MEMORY); return NULL; }
    p->magic = MAGIC_PORT;
    if (name) {
        p->name = os_allocvec(strlen(name) + 1, 0);
        if (!p->name) { os_freevec(p); return NULL; }
        strcpy(p->name, name);
        os_sync_lock(g_lock);
        p->next = g_ports;
        g_ports = p;
        os_sync_unlock(g_lock);
    }
    set_error(tags, PPCPORTTAG_ERROR, PPCPORTERROR_OK);
    return p;
}

int pu_DeletePort(void *port)
{
    struct pu_port *p = port;
    if (!is_port(p)) return 0;
    os_sync_lock(g_lock);
    os_sync_lock(PS);
    /* Como PowerUP/ppclibemu: solo falla si alguien lo tiene obtenido
     * (PPCObtainPort); los mensajes que queden en la cola se sueltan. */
    if (!is_port(p) || p->users) {
        os_sync_unlock(PS);
        os_sync_unlock(g_lock);
        os_yield();          /* los programas lo repiten en un bucle */
        return 0;
    }
    if (p->name) {
        struct pu_port **pp;
        for (pp = &g_ports; *pp; pp = &(*pp)->next)
            if (*pp == p) { *pp = p->next; break; }
    }
    p->magic = 0;
    while (p->head) { struct pu_msg *m = p->head; p->head = m->next; m->next = NULL; m->in = NULL; }
    p->tail = NULL;
    os_sync_wake(PS);        /* quien esperase en él ve que ya no existe */
    os_sync_unlock(PS);
    os_sync_unlock(g_lock);
    if (p->name) os_freevec(p->name);
    os_freevec(p);
    return 1;
}

void *pu_ObtainPort(const struct pu_tagitem *tags)
{
    const char *name = (const char *)(size_t)pu_get_tag(tags, PPCPORTTAG_NAME, 0);
    struct pu_port *q = NULL;
    if (name) {
        os_sync_lock(g_lock);
        for (q = g_ports; q; q = q->next)
            if (!strcmp(q->name, name)) { q->users++; break; }
        os_sync_unlock(g_lock);
    }
    set_error(tags, PPCPORTTAG_ERROR, q ? PPCPORTERROR_OK : PPCPORTERROR_NOTFOUND);
    if (!q) os_yield();      /* "while (!(p = PPCObtainPort(t)));" */
    return q;
}

int pu_ReleasePort(void *port)
{
    struct pu_port *p = port;
    if (!is_port(p)) return 0;
    os_sync_lock(g_lock);
    if (p->users) p->users--;
    os_sync_unlock(g_lock);
    return 1;
}

void *pu_CreateMessage(void *replyport, u32 length)
{
    struct pu_msg *m = os_allocvec(sizeof(*m), OS_MEMF_CLEAR | OS_MEMF_PUBLIC);
    if (!m) return NULL;
    m->magic = MAGIC_MSG;
    m->reply = replyport;
    m->length = length;
    return m;
}

/* Quita un mensaje de la cola en la que esté (se puede borrar un mensaje
 * que aún está en un puerto: msgtest de ppclibemu lo hace). */
static void unqueue(struct pu_msg *m)
{
    struct pu_port *p = m->in;
    struct pu_msg **pp, *prev = NULL;
    os_sync_lock(PS);
    if (!is_port(p)) { m->in = NULL; m->next = NULL; os_sync_unlock(PS); return; }
    for (pp = &p->head; *pp; prev = *pp, pp = &(*pp)->next)
        if (*pp == m) {
            *pp = m->next;
            if (p->tail == m) p->tail = prev;
            break;
        }
    m->in = NULL;
    m->next = NULL;
    os_sync_unlock(PS);
}

void pu_DeleteMessage(void *msg)
{
    struct pu_msg *m = msg;
    if (!is_msg(m)) return;
    if (m->in) unqueue(m);
    m->magic = 0;
    os_freevec(m);
}

u32 pu_GetMessageAttr(void *msg, u32 tag)
{
    struct pu_msg *m = msg;
    if (!is_msg(m)) return 0;
    switch (tag) {
    case PPCMSGTAG_DATA:       return (u32)(size_t)m->data;
    case PPCMSGTAG_DATALENGTH: return m->length;
    case PPCMSGTAG_MSGID:      return m->id;
    case PPCMSGTAG_MSGTYPE:    return m->type == MSGTYPE_REPLY ? 1 : 0;
    }
    return 0;
}

/* Con PS cogido: no se toca el puerto después de soltarlo */
static int enqueue(struct pu_port *p, struct pu_msg *m)
{
    if (m->in) unqueue(m);          /* reenviado sin sacarlo antes */
    os_sync_lock(PS);
    if (!is_port(p)) { os_sync_unlock(PS); return 0; }
    m->next = NULL;
    m->in = p;
    if (p->tail) p->tail->next = m; else p->head = m;
    p->tail = m;
    if (p->plist) pu_portlist_notify(p->plist);
    os_sync_wake(PS);
    os_sync_unlock(PS);
    return 1;
}

int pu_SendMessage(void *port, void *msg, void *data, u32 length, u32 id)
{
    struct pu_port *p = port;
    struct pu_msg *m = msg;
    if (!is_port(p) || !is_msg(m)) return 0;
    m->data = data;
    m->length = length;
    m->id = id;
    m->type = MSGTYPE_SENT;
    return enqueue(p, m);
}

int pu_ReplyMessage(void *msg)
{
    struct pu_msg *m = msg;
    if (!is_msg(m)) return 0;
    m->type = MSGTYPE_REPLY;
    if (!m->reply) return 1;
    enqueue(m->reply, m);
    return 1;
}

void *pu_GetMessage(void *port)
{
    struct pu_port *p = port;
    struct pu_msg *m;
    os_sync_lock(PS);
    if (!is_port(p)) { os_sync_unlock(PS); return NULL; }
    m = p->head;
    if (m) {
        p->head = m->next;
        if (!p->head) p->tail = NULL;
        m->next = NULL;
        m->in = NULL;
    }
    os_sync_unlock(PS);
    return m;
}

void *pu_WaitPort(void *port)
{
    struct pu_port *p = port;
    struct pu_msg *m;
    os_sync_lock(PS);
    while (is_port(p) && !p->head)
        os_sync_wait(PS);
    m = is_port(p) ? p->head : NULL;
    os_sync_unlock(PS);
    return m;
}

/* Para las listas de puertos (ppcportlist.c) */
int pu_port_pending(void *port)
{
    struct pu_port *p = port;
    return is_port(p) && p->head != NULL;
}
int pu_port_setlist(void *port, struct pu_portlist *pl)
{
    struct pu_port *p = port;
    if (!is_port(p)) return 0;
    p->plist = pl;
    return 1;
}

/* ------------------------------------------------------------------ */
/* tareas */

typedef u32 (*pu_entry_t)(u32, u32, u32, u32, u32, u32, u32, u32);

static void task_register(struct pu_task *t)
{
    os_sync_lock(g_lock);
    t->next = g_tasks;
    g_tasks = t;
    os_sync_unlock(g_lock);
}

static void task_unregister(struct pu_task *t)
{
    struct pu_task **pp;
    os_sync_lock(g_lock);
    for (pp = &g_tasks; *pp; pp = &(*pp)->next)
        if (*pp == t) { *pp = t->next; break; }
    os_sync_unlock(g_lock);
}

/* Tarea PowerUP de la tarea del sistema actual (o NULL) */
struct pu_task *pu_current(void)
{
    struct pu_task *t;
    os_task me = os_self();
    os_sync_lock(g_lock);
    for (t = g_tasks; t; t = t->next)
        if (t->ostask == me && !t->finished) break;
    os_sync_unlock(g_lock);
    return t;
}

static int is_task(struct pu_task *t)
{
    struct pu_task *q;
    if (!t) return 0;
    os_sync_lock(g_lock);
    for (q = g_tasks; q; q = q->next)
        if (q == t) break;
    os_sync_unlock(g_lock);
    return q && t->magic == MAGIC_TASK;
}

static void task_body(struct pu_task *t)
{
    t->ostask = os_self();
    os_cache_flush_all();
    if (__builtin_setjmp(t->jmpbuf) == 0) {
        t->result = ((pu_entry_t)t->entry)(t->args[0], t->args[1], t->args[2], t->args[3],
                                           t->args[4], t->args[5], t->args[6], t->args[7]);
    }
    os_debug("pup: tarea '%s' terminada (%lu)\n", t->name, (unsigned long)t->result);
}

static void task_finish(struct pu_task *t)
{
    /* En PowerUP, el mensaje de arranque se contesta al terminar la tarea */
    if (t->startup)
        pu_ReplyMessage(t->startup);
    os_sync_lock(t->done);
    t->finished = 1;
    os_sync_wake(t->done);
    os_sync_unlock(t->done);
}

static void free_task(struct pu_task *t);

/* Tarea asíncrona: al terminar se libera sola (como ppclibemu), salvo que
 * PPCDeleteTask la esté esperando, que entonces la libera él. ImageFX, por
 * ejemplo, lanza una tarea por filtro y nunca llama a PPCDeleteTask. */
static void task_main(void *arg)
{
    struct pu_task *t = arg;
    int del;
    task_body(t);
    task_finish(t);
    if (t->sync) return;            /* la libera create_task */
    os_sync_lock(t->done);
    del = t->deleting;
    if (!del) t->autofree = 1;
    os_sync_unlock(t->done);
    if (!del) free_task(t);
}

void pu_FinishTask(u32 result)
{
    struct pu_task *t = pu_current();
    if (!t) return;
    t->result = result;
    __builtin_longjmp(t->jmpbuf, 1);
}

static void free_task(struct pu_task *t)
{
    task_unregister(t);
    if (t->own_port && t->port) pu_DeletePort(t->port);
    if (t->done) os_sync_free(t->done);
    t->magic = 0;
    os_freevec(t);
}

/* Núcleo común de PPCCreateTask (68k y PPC).
 *   obj   = objeto ELF (o NULL si es un hilo del objeto actual)
 *   pc    = 0, o dirección de inicio de un hilo (solo desde PPC)
 * Con WAITFINISH devuelve el código de salida en *result y NULL. */
static struct pu_task *create_task(struct elf_object *o, void *pc,
                                   const struct pu_tagitem *tags, int *waited, u32 *result)
{
    struct pu_task *t, *parent = NULL;
    struct os_thread_opts opt;
    const char *name;
    u32 *errp;
    int i;

    *waited = 0;
    errp = (u32 *)(size_t)pu_get_tag(tags, PPCTASKTAG_ERROR, 0);
    if (errp) *errp = 0;
    if (pc) {
        parent = pu_current();
        if (!o && parent) o = parent->obj;
    }
    if (!o && !pc) { if (errp) *errp = 1; return NULL; }

    t = os_allocvec(sizeof(*t), OS_MEMF_CLEAR | OS_MEMF_PUBLIC);
    if (!t) { if (errp) *errp = 1; return NULL; }
    t->magic = MAGIC_TASK;
    t->obj = o;
    t->entry = pc ? pc : o->entry;
    name = (const char *)(size_t)pu_get_tag(tags, PPCTASKTAG_NAME, 0);
    if (!name) name = parent ? parent->name : (o ? o->name : "PPC thread");
    strncpy(t->name, name, sizeof(t->name) - 1);
    for (i = 0; i < 8; i++)
        t->args[i] = pu_get_tag(tags, PPCTASKTAG_ARG1 + i, 0);
    t->stacksize = pu_get_tag(tags, PPCTASKTAG_STACKSIZE, 65536);
    if (t->stacksize < 65536) t->stacksize = 65536;   /* el código nativo pide más pila */
    t->priority = (s32)pu_get_tag(tags, PPCTASKTAG_PRIORITY, 0);
    t->breaksig = pu_get_tag(tags, PPCTASKTAG_BREAKSIGNAL, 0);
    t->extuser  = pu_get_tag(tags, PPCTASKTAG_EXTUSERDATA, 0);
    /* Los programas pasan también etiquetas de DOS (ImageFX: NP_Output),
     * que ppclibemu admite como alternativa a las de PowerUP. */
    t->input  = (void *)(size_t)pu_get_tag(tags, PPCTASKTAG_INPUTHANDLE,
                                           pu_get_tag(tags, PU_NP_INPUT, 0));
    t->output = (void *)(size_t)pu_get_tag(tags, PPCTASKTAG_OUTPUTHANDLE,
                                           pu_get_tag(tags, PU_NP_OUTPUT, 0));
    t->error  = (void *)(size_t)pu_get_tag(tags, PPCTASKTAG_ERRORHANDLE,
                                           pu_get_tag(tags, PU_NP_ERROR, 0));
    t->startup = (struct pu_msg *)(size_t)pu_get_tag(tags, PPCTASKTAG_STARTUP_MSG, 0);
    t->sdata   = (void *)(size_t)pu_get_tag(tags, PPCTASKTAG_STARTUP_MSGDATA, 0);
    t->slength = pu_get_tag(tags, PPCTASKTAG_STARTUP_MSGLENGTH, 0);
    t->sid     = pu_get_tag(tags, PPCTASKTAG_STARTUP_MSGID, 0);
    if (is_msg(t->startup)) {
        t->startup->data = t->sdata;
        t->startup->length = t->slength;
        t->startup->id = t->sid;
        t->startup->type = MSGTYPE_SENT;
    } else
        t->startup = NULL;
    t->done = os_sync_new();
    if (!t->done) goto fail;
    /* el puerto tiene que existir antes de volver: Tornado lo pide enseguida */
    if (pu_get_tag(tags, PPCTASKTAG_MSGPORT, 0)) {
        t->port = pu_CreatePort(NULL);
        if (!t->port) goto fail;
        t->own_port = 1;
    }
    os_cache_flush_all();
    task_register(t);

    if (pu_get_tag(tags, PPCTASKTAG_WAITFINISH, 0)) {
        /* síncrona: en la tarea que llama, con pila propia */
        t->sync = 1;
        t->ostask = os_self();
        if (!os_run_sync(t->stacksize, task_main, t)) goto fail_reg;
        *waited = 1;
        *result = t->result;
        free_task(t);
        return NULL;
    }

    opt.name = t->name;
    opt.stacksize = t->stacksize;
    opt.priority = t->priority;
    opt.input = t->input;
    opt.output = t->output;
    opt.error = t->error;
    if (!os_thread_start(&opt, task_main, t)) goto fail_reg;
    return t;

fail_reg:
    task_unregister(t);
fail:
    if (errp) *errp = 1;
    if (t->port) pu_DeletePort(t->port);
    if (t->done) os_sync_free(t->done);
    os_freevec(t);
    return NULL;
}

/* PPCCreateTask desde 68k: con WAITFINISH devuelve el código de salida */
void *pu_CreateTask(void *obj, const struct pu_tagitem *tags)
{
    int waited;
    u32 res = 0;
    struct pu_task *t = create_task(obj, NULL, tags, &waited, &res);
    return waited ? (void *)(size_t)res : t;
}

/* PPCCreateTask desde PPC: (objeto, pc, tags) */
void *pu_CreateTaskPPC(void *obj, void *pc, const struct pu_tagitem *tags)
{
    int waited;
    u32 res = 0;
    struct pu_task *t = create_task(obj, pc, tags, &waited, &res);
    return waited ? (void *)(size_t)res : t;
}

u32 pu_RunObject(void *obj, void *arg)
{
    struct pu_tagitem ti[3];
    int waited;
    u32 res = 0;
    ti[0].tag = PPCTASKTAG_ARG1;      ti[0].data = (u32)(size_t)arg;
    ti[1].tag = PPCTASKTAG_WAITFINISH; ti[1].data = 1;
    ti[2].tag = PU_TAG_DONE;          ti[2].data = 0;
    create_task(obj, NULL, ti, &waited, &res);
    return res;
}

/* Solo se libera una tarea ya terminada: si sigue viva, se le manda
 * Ctrl-C y se espera (PowerUP no puede matar tareas a la fuerza). */
int pu_DeleteTask(void *task)
{
    struct pu_task *t = task, *q;
    os_sync_lock(g_lock);
    for (q = g_tasks; q; q = q->next)
        if (q == t) break;
    if (!q || t->magic != MAGIC_TASK || t->sync) {
        os_sync_unlock(g_lock);
        return 0;                   /* ya terminó y se liberó sola */
    }
    os_sync_lock(t->done);
    if (t->autofree) {
        os_sync_unlock(t->done);
        os_sync_unlock(g_lock);
        return 0;
    }
    t->deleting = 1;
    os_sync_unlock(g_lock);
    if (!t->finished) {
        os_signal(t->ostask, OS_SIGBREAKF_CTRL_C | t->breaksig);
        while (!t->finished) os_sync_wait(t->done);
    }
    os_sync_unlock(t->done);
    free_task(t);
    return 1;
}

void *pu_FindTask(const char *name)
{
    struct pu_task *t;
    if (!name) return pu_current();
    os_sync_lock(g_lock);
    for (t = g_tasks; t; t = t->next)
        if (!t->finished && !strcmp(t->name, name)) break;
    os_sync_unlock(g_lock);
    return t;
}

void *pu_FindTaskObject(void *task)
{
    return is_task(task) ? task : NULL;
}

void pu_SignalTask(void *task, u32 sigs)
{
    struct pu_task *t = task;
    if (!is_task(t) || t->finished || !t->ostask) return;
    os_signal(t->ostask, sigs);
}

static u32 task_attr(struct pu_task *t, u32 tag)
{
    if (!t) return 0;
    switch (tag) {
    case PPCTASKINFOTAG_MSGPORT:      case PPCTASKTAG_MSGPORT:      return (u32)(size_t)t->port;
    case PPCTASKINFOTAG_NAME:         case PPCTASKTAG_NAME:         return (u32)(size_t)t->name;
    case PPCTASKINFOTAG_PRIORITY:     case PPCTASKTAG_PRIORITY:     return (u32)t->priority;
    case PPCTASKINFOTAG_STACKSIZE:    case PPCTASKTAG_STACKSIZE:    return t->stacksize;
    case PPCTASKINFOTAG_ELFOBJECT:    case PPCTASKTAG_ELFOBJECT:    return (u32)(size_t)t->obj;
    case PPCTASKINFOTAG_TASK:                                       return (u32)(size_t)t;
    case PPCTASKINFOTAG_STATE:        return t->finished ? PPCTASKSTATE_FINISHED : PPCTASKSTATE_RUNNING;
    case PPCTASKINFOTAG_INPUTHANDLE:  case PPCTASKTAG_INPUTHANDLE:  return (u32)(size_t)(t->input ? t->input : os_input());
    case PPCTASKINFOTAG_OUTPUTHANDLE: case PPCTASKTAG_OUTPUTHANDLE: return (u32)(size_t)(t->output ? t->output : os_output());
    case PPCTASKINFOTAG_ERRORHANDLE:  case PPCTASKTAG_ERRORHANDLE:  return (u32)(size_t)(t->error ? t->error : os_output());
    case PPCTASKTAG_BREAKSIGNAL:      return t->breaksig;
    case PPCTASKTAG_EXTUSERDATA:      return t->extuser;
    case PPCTASKINFOTAG_SIGALLOC:     return os_self() == t->ostask ? os_sigalloc_mask() : 0;
    case PPCTASKINFOTAG_SIGRECVD:     return os_self() == t->ostask ? os_setsignal(0, 0) : 0;
    case PPCTASKINFOTAG_STARTUP_MSG:  case PPCTASKTAG_STARTUP_MSG:  return (u32)(size_t)t->startup;
    case PPCTASKINFOTAG_STARTUP_MSGDATA:   case PPCTASKTAG_STARTUP_MSGDATA:   return (u32)(size_t)t->sdata;
    case PPCTASKINFOTAG_STARTUP_MSGLENGTH: case PPCTASKTAG_STARTUP_MSGLENGTH: return t->slength;
    case PPCTASKINFOTAG_STARTUP_MSGID:     case PPCTASKTAG_STARTUP_MSGID:     return t->sid;
    }
    if (tag >= PPCTASKTAG_ARG1 && tag <= PPCTASKTAG_ARG8)
        return t->args[tag - PPCTASKTAG_ARG1];
    os_debug("pup: atributo de tarea desconocido %08lx\n", (unsigned long)tag);
    return 0;
}

u32 pu_GetTaskAttrs(void *task, const struct pu_tagitem *tags)
{
    const struct pu_tagitem *t = pu_next_tag(&tags);
    struct pu_task *tk = task ? task : pu_current();
    u32 v;
    if (!t) return 0;
    if (t->tag == PPCTASKINFOTAG_ALLTASK) return (u32)(size_t)g_tasks;
    v = task_attr(tk, t->tag);
    /* PPCTASKINFOTAG_VALUEPTR: guardar también el valor ahí */
    {
        const struct pu_tagitem *vp = pu_find_tag(PPCTASKINFOTAG_VALUEPTR, tags);
        if (vp && vp->data) *(u32 *)(size_t)vp->data = v;
    }
    return v;
}

static void set_task_attr(struct pu_task *t, u32 tag, u32 val)
{
    if (!t) return;
    switch (tag) {
    case PPCTASKINFOTAG_PRIORITY: case PPCTASKTAG_PRIORITY:
        t->priority = (s32)val;
        if (t->ostask && !t->finished) os_set_priority(t->ostask, (s32)val);
        break;
    case PPCTASKTAG_EXTUSERDATA:  t->extuser = val; break;
    case PPCTASKTAG_BREAKSIGNAL:  t->breaksig = val; break;
    case PPCTASKINFOTAG_NAME: case PPCTASKTAG_NAME:
        if (val) strncpy(t->name, (const char *)(size_t)val, sizeof(t->name) - 1);
        break;
    default:
        os_debug("pup: SetTaskAttr: tag %08lx sin implementar\n", (unsigned long)tag);
    }
}

u32 pu_SetTaskAttrs(void *task, const struct pu_tagitem *tags)
{
    const struct pu_tagitem *t;
    struct pu_task *tk = task ? task : pu_current();
    if (!is_task(tk)) return 0;
    while ((t = pu_next_tag(&tags)) != NULL)
        set_task_attr(tk, t->tag, t->data);
    return 1;
}

/* Lado PPC: atributo de la tarea actual */
u32  pu_GetTaskAttr(u32 tag)          { return task_attr(pu_current(), tag); }
void pu_SetTaskAttr(u32 tag, u32 val) { set_task_attr(pu_current(), tag, val); }

static u32 info_attr(u32 tag)
{
    switch (tag) {
    case PPCINFOTAG_CPU:      return CPU_604e;
    case PPCINFOTAG_CPUCOUNT: return 1;   /* PowerUP: tarjetas de 1 CPU */
    case PPCINFOTAG_CPUCLOCK: return os_cpu_mhz();
    case PPCINFOTAG_CPUREV:   return 0x0101;
    case PPCINFOTAG_CPUPLL:   return 0;
    }
    os_debug("pup: PPCGetAttrs tag desconocido %08lx\n", (unsigned long)tag);
    return 0;
}

u32 pu_GetAttrs(const struct pu_tagitem *tags)
{
    const struct pu_tagitem *t = pu_next_tag(&tags);
    return t ? info_attr(t->tag) : 0;
}
u32 pu_GetAttr(u32 tag) { return info_attr(tag); }

u32 pu_SetAttrs(const struct pu_tagitem *tags)
{
    const struct pu_tagitem *t;
    while ((t = pu_next_tag(&tags)) != NULL)
        os_debug("pup: PPCSetAttrs tag %08lx ignorado\n", (unsigned long)t->tag);
    return 1;
}

/* ------------------------------------------------------------------ */
/* señales (lado PPC) */

s32  pu_AllocSignal(s32 n)                 { return os_allocsignal(n); }
void pu_FreeSignal(s32 n)                  { os_freesignal(n); }
u32  pu_SetSignal(u32 newsigs, u32 mask)   { return os_setsignal(newsigs, mask); }
u32  pu_Wait(u32 sigs)                     { return os_wait(sigs); }
u32  pu_Signal(void *task, u32 sigs)       { pu_SignalTask(task, sigs); return 1; }

/* ------------------------------------------------------------------ */
/* varios */

void pu_CacheFlushAll(void)                 { os_cache_flush_all(); }
void pu_CacheFlush(void *a, u32 l)          { os_cache_flush(a, l); }
void pu_CacheInvalid(void *a, u32 l)        { os_cache_invalid(a, l); }
void pu_CacheClearE(void *a, u32 l, u32 c)  { (void)c; os_cache_flush(a, l); }
void pu_CacheInvalidE(void *a, u32 l, u32 c){ (void)c; os_cache_invalid(a, l); }

/* struct Caos de PowerUP:
 *  0 offset (LVO) o función, 4 M68kCacheMode, 8 M68kStart, 12 M68kLength,
 *  16 PPCCacheMode, 20 PPCStart, 24 PPCLength, 28 d0..d7, 60 a0..a6 */
u32 pu_CallOS(void *caos)
{
    u32 *c = caos;
    u32 r = os_call68k((s32)c[0], &c[7]);
    c[7] = r;            /* d0 vuelve también en la estructura */
    return r;
}

u32 pu_CallM68k(void *caos)
{
    u32 *c = caos;
    u32 r = os_call68k_func((void *)(size_t)c[0], &c[7]);
    c[7] = r;
    return r;
}

void *pu_Input(void)  { struct pu_task *t = pu_current(); return t && t->input  ? t->input  : os_input(); }
void *pu_Output(void) { struct pu_task *t = pu_current(); return t && t->output ? t->output : os_output(); }
void *pu_Open(const char *name, s32 mode)        { return os_open(name, mode); }
s32   pu_Close(void *fh)                         { return os_close(fh); }
s32   pu_Read(void *fh, void *buf, s32 len)      { return os_read(fh, buf, len); }
s32   pu_Write(void *fh, const void *buf, s32 len) { return os_write(fh, buf, len); }
s32   pu_Seek(void *fh, s32 pos, s32 mode)       { return os_seek(fh, pos, mode); }

u32  pu_ReadByte(u8 *a)            { return *(volatile u8 *)a; }
u32  pu_ReadWord(u16 *a)           { return *(volatile u16 *)a; }
u32  pu_ReadLong(u32 *a)           { return *(volatile u32 *)a; }
void pu_WriteByte(u8 *a, u32 v)    { *(volatile u8 *)a = (u8)v; }
void pu_WriteWord(u16 *a, u32 v)   { *(volatile u16 *)a = (u16)v; }
void pu_WriteLong(u32 *a, u32 v)   { *(volatile u32 *)a = v; }
void pu_WriteLongFlush(u32 *a, u32 v) { *(volatile u32 *)a = v; os_cache_flush(a, 4); }

u32 pu_Version(void)  { return PUP_VERSION; }
u32 pu_Revision(void) { return PUP_REVISION; }
void pu_LockBus(void)   { }
void pu_UnLockBus(void) { }
