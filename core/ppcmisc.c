/*
 * ppcmisc.c - funciones del kernel PowerUP sin estado de tareas:
 *   listas de exec, etiquetas, semáforos, formato (RawDoFmt/printf),
 *   aritmética de 64 bits, cadenas, temporizadores y listas de puertos.
 *
 * Todo esto se llama desde código PPC (convención SysV), así que basta con
 * escribirlo en C normal.
 */
#include <stdarg.h>
#include <string.h>
#include "ppcapi.h"

/* ------------------------------------------------------------------ */
/* listas de exec (mismo formato de memoria que exec/lists.h) */

struct pu_node {
    struct pu_node *succ, *pred;
    u8 type;
    s8 pri;
    char *name;
};
struct pu_list {
    struct pu_node *head, *tail, *tailpred;
    u8 type, pad;
};

void pu_NewList(struct pu_list *l)
{
    l->head = (struct pu_node *)&l->tail;
    l->tail = NULL;
    l->tailpred = (struct pu_node *)&l->head;
}

void pu_Insert(struct pu_list *l, struct pu_node *n, struct pu_node *pred)
{
    struct pu_node *succ;
    if (!pred) pred = (struct pu_node *)&l->head;
    else if (!pred->succ) pred = l->tailpred;      /* pred es la cola */
    succ = pred->succ;
    n->succ = succ;
    n->pred = pred;
    succ->pred = n;
    pred->succ = n;
}

void pu_AddHead(struct pu_list *l, struct pu_node *n)
{
    n->succ = l->head;
    n->pred = (struct pu_node *)&l->head;
    l->head->pred = n;
    l->head = n;
}

void pu_AddTail(struct pu_list *l, struct pu_node *n)
{
    n->succ = (struct pu_node *)&l->tail;
    n->pred = l->tailpred;
    l->tailpred->succ = n;
    l->tailpred = n;
}

void pu_Remove(struct pu_node *n)
{
    n->pred->succ = n->succ;
    n->succ->pred = n->pred;
}

struct pu_node *pu_RemHead(struct pu_list *l)
{
    struct pu_node *n = l->head;
    if (!n->succ) return NULL;
    pu_Remove(n);
    return n;
}

struct pu_node *pu_RemTail(struct pu_list *l)
{
    struct pu_node *n = l->tailpred;
    if (!n->pred) return NULL;
    pu_Remove(n);
    return n;
}

void pu_Enqueue(struct pu_list *l, struct pu_node *n)
{
    struct pu_node *s;
    for (s = l->head; s->succ; s = s->succ)
        if (s->pri < n->pri) break;
    /* insertar delante de s */
    n->succ = s;
    n->pred = s->pred;
    s->pred->succ = n;
    s->pred = n;
}

struct pu_node *pu_FindName(struct pu_list *l, const char *name)
{
    struct pu_node *n;
    /* Como exec: l puede ser también un nodo (seguir buscando desde él) */
    for (n = l->head; n && n->succ; n = n->succ)
        if (n->name && !strcmp(n->name, name)) return n;
    return NULL;
}

/* Versiones *Sync: con un cerrojo global (PowerUP usa uno por lista) */
static os_sync *g_listlock;
int pu_misc_init(void)
{
    if (!g_listlock) g_listlock = os_sync_new();
    return g_listlock != NULL;
}
void pu_misc_cleanup(void)
{
    if (g_listlock) { os_sync_free(g_listlock); g_listlock = NULL; }
}
#define LL os_sync_lock(g_listlock)
#define LU os_sync_unlock(g_listlock)

void pu_InsertSync(struct pu_list *l, struct pu_node *n, struct pu_node *p) { LL; pu_Insert(l, n, p); LU; }
void pu_AddHeadSync(struct pu_list *l, struct pu_node *n) { LL; pu_AddHead(l, n); LU; }
void pu_AddTailSync(struct pu_list *l, struct pu_node *n) { LL; pu_AddTail(l, n); LU; }
void pu_RemoveSync(struct pu_node *n)                     { LL; pu_Remove(n); LU; }
struct pu_node *pu_RemHeadSync(struct pu_list *l) { struct pu_node *n; LL; n = pu_RemHead(l); LU; return n; }
struct pu_node *pu_RemTailSync(struct pu_list *l) { struct pu_node *n; LL; n = pu_RemTail(l); LU; return n; }
void pu_EnqueueSync(struct pu_list *l, struct pu_node *n) { LL; pu_Enqueue(l, n); LU; }
struct pu_node *pu_FindNameSync(struct pu_list *l, const char *s) { struct pu_node *n; LL; n = pu_FindName(l, s); LU; return n; }

/* ------------------------------------------------------------------ */
/* etiquetas (API de utility.library) */

struct pu_tagitem *pu_NextTagItem(struct pu_tagitem **tp)
{
    return (struct pu_tagitem *)pu_next_tag((const struct pu_tagitem **)tp);
}

struct pu_tagitem *pu_FindTagItem(u32 tag, struct pu_tagitem *tags)
{
    return (struct pu_tagitem *)pu_find_tag(tag, tags);
}

u32 pu_GetTagData(u32 tag, u32 def, struct pu_tagitem *tags)
{
    return pu_get_tag(tags, tag, def);
}

/* ------------------------------------------------------------------ */
/* semáforos (exclusivos recursivos y compartidos) */

#define MAGIC_SEMA 0x50555345   /* "PUSE" */
#define PPCSEMAPHORETAG_NAME   (PU_TAG_USER + 0x25000)
#define PPCSEMAPHORETAG_ERROR  (PU_TAG_USER + 0x25001)
#define PPCSEMAPHOREERROR_OK            0
#define PPCSEMAPHOREERROR_MEMORY        1
#define PPCSEMAPHOREERROR_ALREDYEXISTS  2
#define PPCSEMAPHOREERROR_NOTFOUND      3

struct pu_sema {
    u32 magic;
    struct pu_sema *next;
    os_sync *s;
    os_task owner;
    s32 nest;          /* veces cogido en exclusiva por owner */
    s32 shared;        /* veces cogido compartido */
    char *name;
};
static struct pu_sema *g_semas;

static void sema_err(struct pu_tagitem *tags, u32 e)
{
    u32 *p = (u32 *)(size_t)pu_get_tag(tags, PPCSEMAPHORETAG_ERROR, 0);
    if (p) *p = e;
}

void *pu_CreateSemaphore(struct pu_tagitem *tags)
{
    const char *name = (const char *)(size_t)pu_get_tag(tags, PPCSEMAPHORETAG_NAME, 0);
    struct pu_sema *s;
    if (name) {
        LL;
        for (s = g_semas; s; s = s->next)
            if (s->name && !strcmp(s->name, name)) break;
        LU;
        if (s) { sema_err(tags, PPCSEMAPHOREERROR_ALREDYEXISTS); return NULL; }
    }
    s = os_allocvec(sizeof(*s), OS_MEMF_CLEAR | OS_MEMF_PUBLIC);
    if (!s || !(s->s = os_sync_new())) {
        if (s) os_freevec(s);
        sema_err(tags, PPCSEMAPHOREERROR_MEMORY);
        return NULL;
    }
    s->magic = MAGIC_SEMA;
    if (name) {
        s->name = os_allocvec(strlen(name) + 1, 0);
        if (s->name) strcpy(s->name, name);
    }
    LL; s->next = g_semas; g_semas = s; LU;
    sema_err(tags, PPCSEMAPHOREERROR_OK);
    return s;
}

void pu_DeleteSemaphore(void *sem)
{
    struct pu_sema *s = sem, **pp;
    if (!s || s->magic != MAGIC_SEMA) return;
    LL;
    for (pp = &g_semas; *pp; pp = &(*pp)->next)
        if (*pp == s) { *pp = s->next; break; }
    LU;
    s->magic = 0;
    os_sync_free(s->s);
    if (s->name) os_freevec(s->name);
    os_freevec(s);
}

static int sema_try(struct pu_sema *s, int shared)
{
    os_task me = os_self();
    if (shared) {
        if (s->nest && s->owner != me) return 0;
        if (s->nest) s->nest++;       /* el dueño exclusivo puede anidar compartido */
        else s->shared++;
        return 1;
    }
    if (s->nest && s->owner == me) { s->nest++; return 1; }
    if (s->nest || s->shared) return 0;
    s->owner = me;
    s->nest = 1;
    return 1;
}

static void sema_obtain(struct pu_sema *s, int shared)
{
    if (!s || s->magic != MAGIC_SEMA) return;
    os_sync_lock(s->s);
    while (!sema_try(s, shared))
        os_sync_wait(s->s);
    os_sync_unlock(s->s);
}

static int sema_attempt(struct pu_sema *s, int shared)
{
    int r;
    if (!s || s->magic != MAGIC_SEMA) return 0;
    os_sync_lock(s->s);
    r = sema_try(s, shared);
    os_sync_unlock(s->s);
    return r;
}

void pu_ObtainSemaphore(void *s)          { sema_obtain(s, 0); }
void pu_ObtainSemaphoreShared(void *s)    { sema_obtain(s, 1); }
s32  pu_AttemptSemaphore(void *s)         { return sema_attempt(s, 0); }
s32  pu_AttemptSemaphoreShared(void *s)   { return sema_attempt(s, 1); }

void pu_ReleaseSemaphore(void *sem)
{
    struct pu_sema *s = sem;
    if (!s || s->magic != MAGIC_SEMA) return;
    os_sync_lock(s->s);
    if (s->nest && s->owner == os_self()) {
        if (--s->nest == 0) s->owner = NULL;
    } else if (s->shared)
        s->shared--;
    os_sync_wake(s->s);
    os_sync_unlock(s->s);
}

static struct pu_sema *sema_byname(const char *name)
{
    struct pu_sema *s;
    LL;
    for (s = g_semas; s; s = s->next)
        if (s->name && name && !strcmp(s->name, name)) break;
    LU;
    return s;
}

void *pu_ObtainSemaphoreByName(const char *name)
{
    struct pu_sema *s = sema_byname(name);
    if (s) sema_obtain(s, 0);
    return s;
}

/* Devuelve el semáforo si lo consigue; si existe pero está ocupado, NULL y
 * *result = PPCSEMAPHOREERROR_OBTAINED (4); si no existe, NOTFOUND. */
void *pu_AttemptSemaphoreByName(const char *name, u32 *result)
{
    struct pu_sema *s = sema_byname(name);
    if (!s) { if (result) *result = PPCSEMAPHOREERROR_NOTFOUND; return NULL; }
    if (sema_attempt(s, 0)) { if (result) *result = PPCSEMAPHOREERROR_OK; return s; }
    if (result) *result = 4;
    return NULL;
}

/* ------------------------------------------------------------------ */
/* formato */

typedef void (*putfn)(char c, void *ctx);

struct argsrc {
    int words;          /* 1 = flujo RawDoFmt (WORD por defecto), 0 = varargs */
    u8 *stream;
    va_list *ap;
};

static u32 arg_get(struct argsrc *a, int islong)
{
    if (!a->words) return va_arg(*a->ap, u32);
    if (islong) {
        u32 v = ((u32)a->stream[0] << 24) | ((u32)a->stream[1] << 16) |
                ((u32)a->stream[2] << 8) | a->stream[3];
        a->stream += 4;
        return v;
    } else {
        u16 v = (u16)((a->stream[0] << 8) | a->stream[1]);
        a->stream += 2;
        return v;
    }
}

static void put_rep(putfn put, void *ctx, char c, s32 n) { while (n-- > 0) put(c, ctx); }

static void format(putfn put, void *ctx, const char *f, struct argsrc *a)
{
    char buf[40];
    while (*f) {
        int left = 0, zero = 0, islong = 0, sgn = 0;
        s32 width = 0, limit = -1, len;
        const char *s;
        u32 v;
        if (*f != '%') { put(*f++, ctx); continue; }
        f++;
        if (*f == '%') { put('%', ctx); f++; continue; }
        while (*f == '-' || *f == '0' || *f == '+' || *f == ' ' || *f == '#') {
            if (*f == '-') left = 1;
            if (*f == '0') zero = 1;
            f++;
        }
        while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
        if (*f == '.') {
            f++;
            limit = 0;
            while (*f >= '0' && *f <= '9') limit = limit * 10 + (*f++ - '0');
        }
        while (*f == 'l' || *f == 'h') { if (*f == 'l') islong = 1; f++; }
        s = buf;
        switch (*f) {
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'p': {
            int base = (*f == 'x' || *f == 'X' || *f == 'p') ? 16 : 10;
            const char *dig = *f == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
            char *q = buf + sizeof(buf);
            v = arg_get(a, islong || *f == 'p');
            if ((*f == 'd' || *f == 'i')) {
                if (a->words && !islong) v = (u32)(s32)(s16)v;
                if ((s32)v < 0) { sgn = 1; v = (u32)(-(s32)v); }
            }
            *--q = 0;
            do { *--q = dig[v % base]; v /= base; } while (v);
            if (sgn) {
                if (zero) { put('-', ctx); width--; }
                else *--q = '-';
            }
            s = q;
            break; }
        case 'c':
            v = arg_get(a, islong);
            buf[0] = (char)v; buf[1] = 0;
            break;
        case 's':
            s = (const char *)(size_t)arg_get(a, 1);
            if (!s) s = "";
            break;
        case 'b': {   /* BSTR: BPTR a un byte de longitud + texto */
            u32 bp = arg_get(a, 1);
            if (!bp) s = "";
            else {
                const u8 *b = (const u8 *)(size_t)(bp << 2);
                len = b[0];
                if (len > (s32)sizeof(buf) - 1) len = sizeof(buf) - 1;
                memcpy(buf, b + 1, len);
                buf[len] = 0;
            }
            break; }
        case 0:
            return;
        default:
            put(*f, ctx);
            f++;
            continue;
        }
        f++;
        len = strlen(s);
        if (limit >= 0 && len > limit) len = limit;
        if (!left) put_rep(put, ctx, zero ? '0' : ' ', width - len);
        { s32 i; for (i = 0; i < len; i++) put(s[i], ctx); }
        if (left) put_rep(put, ctx, ' ', width - len);
    }
}

/* RawDoFmt: PutChProc 0 = al buffer de PutChData, 1 = al puerto serie
 * (registro de depuración), otro = función PPC proc(c, data) */
struct rdf_ctx { void (*proc)(u32, void *); char *buf; void *data; int mode; };

static void rdf_put(char c, void *v)
{
    struct rdf_ctx *x = v;
    switch (x->mode) {
    case 0: *x->buf++ = c; break;
    case 1: if (c) os_kputc(c); break;
    default: x->proc((u32)(u8)c, x->data);
    }
}

void *pu_RawDoFmt(const char *fmt, void *data, void (*proc)(u32, void *), void *pdata)
{
    struct rdf_ctx x;
    struct argsrc a;
    x.mode = (size_t)proc == 0 ? 0 : (size_t)proc == 1 ? 1 : 2;
    x.proc = proc;
    x.buf = pdata;
    x.data = pdata;
    a.words = 1;
    a.stream = data;
    a.ap = NULL;
    format(rdf_put, &x, fmt, &a);
    rdf_put(0, &x);
    return a.stream;
}

/* printf y compañía: los argumentos llegan como varargs de SysV (32 bits) */
struct str_ctx { char *p; u32 n; };
static void str_put(char c, void *v) { struct str_ctx *x = v; *x->p++ = c; x->n++; }

int pu_vsprintf(char *buf, const char *fmt, va_list ap)
{
    struct str_ctx x;
    struct argsrc a;
    va_list cp;
    va_copy(cp, ap);
    x.p = buf; x.n = 0;
    a.words = 0; a.stream = NULL; a.ap = &cp;
    format(str_put, &x, fmt, &a);
    *x.p = 0;
    va_end(cp);
    return (int)x.n;
}

int pu_sprintf(char *buf, const char *fmt, ...)
{
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = pu_vsprintf(buf, fmt, ap);
    va_end(ap);
    return n;
}

/* A un fichero: por trozos de 256 bytes */
struct fh_ctx { void *fh; char b[256]; u32 n, total; int kprint; };
static void fh_flush(struct fh_ctx *x)
{
    if (!x->n) return;
    if (x->kprint) { u32 i; for (i = 0; i < x->n; i++) os_kputc(x->b[i]); }
    else os_write(x->fh, x->b, (s32)x->n);
    x->n = 0;
}
static void fh_put(char c, void *v)
{
    struct fh_ctx *x = v;
    x->b[x->n++] = c;
    x->total++;
    if (x->n == sizeof(x->b)) fh_flush(x);
}

static int vout(void *fh, int kprint, const char *fmt, va_list ap)
{
    struct fh_ctx x;
    struct argsrc a;
    va_list cp;
    va_copy(cp, ap);
    x.fh = fh; x.n = 0; x.total = 0; x.kprint = kprint;
    a.words = 0; a.stream = NULL; a.ap = &cp;
    format(fh_put, &x, fmt, &a);
    fh_flush(&x);
    va_end(cp);
    return (int)x.total;
}

int  pu_vfprintf(void *fh, const char *fmt, va_list ap) { return vout(fh, 0, fmt, ap); }
int  pu_vprintf(const char *fmt, va_list ap)            { return vout(pu_Output(), 0, fmt, ap); }
void pu_vkprintf(const char *fmt, va_list ap)           { vout(NULL, 1, fmt, ap); }

int pu_fprintf(void *fh, const char *fmt, ...)
{ va_list ap; int n; va_start(ap, fmt); n = vout(fh, 0, fmt, ap); va_end(ap); return n; }
int pu_printf(const char *fmt, ...)
{ va_list ap; int n; va_start(ap, fmt); n = vout(pu_Output(), 0, fmt, ap); va_end(ap); return n; }
void pu_kprintf(const char *fmt, ...)
{ va_list ap; va_start(ap, fmt); vout(NULL, 1, fmt, ap); va_end(ap); }

/* ------------------------------------------------------------------ */
/* cadenas exportadas por el kernel */

char *pu_strcpy(char *d, const char *s) { return strcpy(d, s); }
int   pu_strcmp(const char *a, const char *b) { return strcmp(a, b); }
int   pu_strlen(const char *s) { return (int)strlen(s); }
void *pu_memcpy(void *d, const void *s, u32 n) { return memmove(d, s, n); }

/* ------------------------------------------------------------------ */
/* 64 bits: PPCxxx64(a, b) devuelve el resultado; PPCxxx64p(&a, &b) lo
 * deja en a. Los __xxxdi3 son los de libgcc antiguo (egcs). */

s64 pu_Add64(s64 a, s64 b) { return a + b; }
s64 pu_Sub64(s64 a, s64 b) { return a - b; }
s64 pu_Neg64(s64 a)        { return -a; }
s64 pu_And64(s64 a, s64 b) { return a & b; }
s64 pu_Or64(s64 a, s64 b)  { return a | b; }
s64 pu_Xor64(s64 a, s64 b) { return a ^ b; }
s64 pu_Lsl64(s64 a, u32 n) { return (s64)((u64)a << (n & 63)); }
s64 pu_Lsr64(s64 a, u32 n) { return (s64)((u64)a >> (n & 63)); }
s64 pu_Asr64(s64 a, u32 n) { return a >> (n & 63); }
u64 pu_Mulu64(u64 a, u64 b) { return a * b; }
s64 pu_Muls64(s64 a, s64 b) { return a * b; }
u64 pu_Divu64(u64 a, u64 b) { return b ? a / b : 0; }
s64 pu_Divs64(s64 a, s64 b) { return b ? a / b : 0; }
u64 pu_Modu64(u64 a, u64 b) { return b ? a % b : 0; }
s64 pu_Mods64(s64 a, s64 b) { return b ? a % b : 0; }
s32 pu_Cmp64(s64 a, s64 b)  { return a > b ? 1 : a < b ? -1 : 0; }
u64 pu_DivRem64(u64 a, u64 b, u64 *rem)
{
    if (!b) { if (rem) *rem = 0; return 0; }
    if (rem) *rem = a % b;
    return a / b;
}

void pu_Add64p(s64 *a, s64 *b) { *a += *b; }
void pu_Sub64p(s64 *a, s64 *b) { *a -= *b; }
void pu_Neg64p(s64 *a)         { *a = -*a; }
void pu_And64p(s64 *a, s64 *b) { *a &= *b; }
void pu_Or64p(s64 *a, s64 *b)  { *a |= *b; }
void pu_Xor64p(s64 *a, s64 *b) { *a ^= *b; }
void pu_Lsl64p(s64 *a, u32 n)  { *a = pu_Lsl64(*a, n); }
void pu_Lsr64p(s64 *a, u32 n)  { *a = pu_Lsr64(*a, n); }
void pu_Asr64p(s64 *a, u32 n)  { *a = pu_Asr64(*a, n); }
void pu_Mulu64p(u64 *a, u64 *b) { *a *= *b; }
void pu_Muls64p(s64 *a, s64 *b) { *a *= *b; }
void pu_Divu64p(u64 *a, u64 *b) { *a = pu_Divu64(*a, *b); }
void pu_Divs64p(s64 *a, s64 *b) { *a = pu_Divs64(*a, *b); }
void pu_Modu64p(u64 *a, u64 *b) { *a = pu_Modu64(*a, *b); }
void pu_Mods64p(s64 *a, s64 *b) { *a = pu_Mods64(*a, *b); }
s32  pu_Cmp64p(s64 *a, s64 *b)  { return pu_Cmp64(*a, *b); }
void pu_DivRem64p(u64 *a, u64 *b, u64 *rem) { *a = pu_DivRem64(*a, *b, rem); }

/* libgcc antiguo */
s64 pu_adddi3(s64 a, s64 b) { return a + b; }
s64 pu_subdi3(s64 a, s64 b) { return a - b; }
s64 pu_negdi2(s64 a)        { return -a; }
s64 pu_anddi3(s64 a, s64 b) { return a & b; }
s64 pu_iordi3(s64 a, s64 b) { return a | b; }
s64 pu_xordi3(s64 a, s64 b) { return a ^ b; }
s64 pu_ashldi3(s64 a, u32 n){ return pu_Lsl64(a, n); }
s64 pu_lshrdi3(s64 a, u32 n){ return pu_Lsr64(a, n); }
s64 pu_ashrdi3(s64 a, u32 n){ return pu_Asr64(a, n); }
s64 pu_muldi3(s64 a, s64 b) { return a * b; }
s64 pu_divdi3(s64 a, s64 b) { return pu_Divs64(a, b); }
s64 pu_moddi3(s64 a, s64 b) { return pu_Mods64(a, b); }
u64 pu_udivdi3(u64 a, u64 b){ return pu_Divu64(a, b); }
u64 pu_umoddi3(u64 a, u64 b){ return pu_Modu64(a, b); }
u64 pu_qdivrem(u64 a, u64 b, u64 *r) { return pu_DivRem64(a, b, r); }
s32 pu_cmpdi2(s64 a, s64 b)  { return a < b ? 0 : a > b ? 2 : 1; }
s32 pu_ucmpdi2(u64 a, u64 b) { return a < b ? 0 : a > b ? 2 : 1; }
s64 pu_fixdfdi(double d)     { return (s64)d; }
s64 pu_fixsfdi(float f)      { return (s64)f; }
u64 pu_fixunsdfdi(double d)  { return d <= 0 ? 0 : (u64)d; }
u64 pu_fixunssfdi(float f)   { return f <= 0 ? 0 : (u64)f; }
double pu_floatdidf(s64 a)   { return (double)a; }
float  pu_floatdisf(s64 a)   { return (float)a; }
double pu_floatunsdidf(u64 a){ return (double)a; }

/* ------------------------------------------------------------------ */
/* temporizadores */

#define PPCTIMERTAG_Dummy        (PU_TAG_USER + 0x24000)
#define PPCTIMERTAG_ERROR        (PPCTIMERTAG_Dummy + 0x0)
#define PPCTIMERTAG_CPU          (PPCTIMERTAG_Dummy + 0x1)
#define PPCTIMERTAG_50HZ         (PPCTIMERTAG_Dummy + 0x2)
#define PPCTIMERTAG_SIGNALMASK   (PPCTIMERTAG_Dummy + 0x3)
#define PPCTIMERTAG_AUTOREMOVE   (PPCTIMERTAG_Dummy + 0x4)
#define PPCTIMERTAG_START        (PPCTIMERTAG_Dummy + 0x11)
#define PPCTIMERTAG_STOP         (PPCTIMERTAG_Dummy + 0x12)
#define PPCTIMERTAG_TICKSPERSEC  (PPCTIMERTAG_Dummy + 0x13)
#define PPCTIMERTAG_CURRENTTICKS (PPCTIMERTAG_Dummy + 0x14)
#define PPCTIMERTAG_DIFFTICKS    (PPCTIMERTAG_Dummy + 0x15)
#define PPCTIMERTAG_DIFFMICRO    (PPCTIMERTAG_Dummy + 0x16)
#define PPCTIMERTAG_DIFFSECS     (PPCTIMERTAG_Dummy + 0x17)
#define PPCTIMERTAG_DIFFMINS     (PPCTIMERTAG_Dummy + 0x18)
#define PPCTIMERTAG_DIFFHOURS    (PPCTIMERTAG_Dummy + 0x19)
#define PPCTIMERTAG_DIFFDAYS     (PPCTIMERTAG_Dummy + 0x1a)

#define MAGIC_TIMER 0x50555449   /* "PUTI" */

struct pu_timer {
    u32 magic;
    int is50hz;
    u32 ticks50;          /* 50HZ: ticks de 1/50 s */
    u32 sigmask;
    int autoremove;
    os_task task;
    u64 start, stop;      /* CPU: en microsegundos */
    volatile int running; /* 50HZ: trabajo en marcha */
    os_sync *s;
};

void *pu_CreateTimerObject(struct pu_tagitem *tags)
{
    struct pu_timer *t = os_allocvec(sizeof(*t), OS_MEMF_CLEAR | OS_MEMF_PUBLIC);
    u32 *err = (u32 *)(size_t)pu_get_tag(tags, PPCTIMERTAG_ERROR, 0);
    if (!t) { if (err) *err = 1; return NULL; }
    t->magic = MAGIC_TIMER;
    if (pu_find_tag(PPCTIMERTAG_50HZ, tags)) {
        t->is50hz = 1;
        t->ticks50 = pu_get_tag(tags, PPCTIMERTAG_50HZ, 1);
        t->sigmask = pu_get_tag(tags, PPCTIMERTAG_SIGNALMASK, 0);
        t->autoremove = pu_get_tag(tags, PPCTIMERTAG_AUTOREMOVE, 0) != 0;
        t->task = os_self();
        t->s = os_sync_new();
        if (!t->s) { os_freevec(t); if (err) *err = 1; return NULL; }
    }
    if (err) *err = 0;
    return t;
}

/* Trabajo de 50 Hz: un hilo que manda la señal cada N ticks */
static void timer_job(void *arg)
{
    struct pu_timer *t = arg;
    os_sync_lock(t->s);
    while (t->running) {
        if (os_sync_wait_ms(t->s, t->ticks50 * 20)) continue;   /* aviso: parar */
        if (!t->running) break;
        os_signal(t->task, t->sigmask);
        if (t->autoremove) t->running = 0;
    }
    t->running = -1;                 /* hilo terminado */
    os_sync_wake(t->s);
    os_sync_unlock(t->s);
}

static void timer_stop(struct pu_timer *t)
{
    if (!t->s) return;
    os_sync_lock(t->s);
    if (t->running > 0) {
        t->running = 0;
        os_sync_wake(t->s);
        while (t->running != -1) os_sync_wait(t->s);
    }
    t->running = 0;
    os_sync_unlock(t->s);
}

void pu_DeleteTimerObject(void *timer)
{
    struct pu_timer *t = timer;
    if (!t || t->magic != MAGIC_TIMER) return;
    if (t->is50hz) timer_stop(t);
    t->magic = 0;
    if (t->s) os_sync_free(t->s);
    os_freevec(t);
}

void pu_SetTimerObject(void *timer, u32 cmd, u64 *val)
{
    struct pu_timer *t = timer;
    (void)val;
    if (!t || t->magic != MAGIC_TIMER) return;
    if (t->is50hz) {
        if (cmd == PPCTIMERTAG_START) {
            struct os_thread_opts o;
            timer_stop(t);
            o.name = "PowerUP timer"; o.stacksize = 16384; o.priority = 1;
            o.input = o.output = o.error = NULL;
            t->running = 1;
            if (!os_thread_start(&o, timer_job, t)) t->running = 0;
        } else if (cmd == PPCTIMERTAG_STOP)
            timer_stop(t);
        return;
    }
    if (cmd == PPCTIMERTAG_START) t->start = t->stop = os_micros();
    else if (cmd == PPCTIMERTAG_STOP) t->stop = os_micros();
}

void pu_GetTimerObject(void *timer, u32 cmd, u64 *val)
{
    struct pu_timer *t = timer;
    u64 d;
    if (!t || t->magic != MAGIC_TIMER || !val) return;
    d = t->stop - t->start;
    switch (cmd) {
    case PPCTIMERTAG_TICKSPERSEC:  *val = 1000000; break;
    case PPCTIMERTAG_CURRENTTICKS: *val = os_micros(); break;
    case PPCTIMERTAG_START:        *val = t->start; break;
    case PPCTIMERTAG_STOP:         *val = t->stop; break;
    case PPCTIMERTAG_DIFFTICKS:
    case PPCTIMERTAG_DIFFMICRO:    *val = d; break;
    case PPCTIMERTAG_DIFFSECS:     *val = d / 1000000; break;
    case PPCTIMERTAG_DIFFMINS:     *val = d / 60000000; break;
    case PPCTIMERTAG_DIFFHOURS:    *val = d / 3600000000ULL; break;
    case PPCTIMERTAG_DIFFDAYS:     *val = d / 86400000000ULL; break;
    default: *val = 0;
    }
}

/* ------------------------------------------------------------------ */
/* listas de puertos (PPCCreatePortList y compañía) */

#define MAGIC_PLIST 0x5055504c   /* "PUPL" */
#define PPCPORTLISTTAG_EXTENDEDSIGNALS (PU_TAG_USER + 0x26000)
#define PPCPORTLISTTAG_RECEIVEDSIGNALS (PU_TAG_USER + 0x26001)
#define PLIST_MAX 64

struct pu_portlist {
    u32 magic;
    struct pu_portlist *live;  /* cadena de listas vivas (pu_is_portlist) */
    os_sync *s;
    u32 extsigs, recvd;
    u32 n;
    void *ports[PLIST_MAX];
};

void pu_portlist_notify(struct pu_portlist *pl)
{
    os_sync_lock(pl->s);
    os_sync_wake(pl->s);
    os_sync_unlock(pl->s);
}

/* Listas vivas: PPCWaitPortList llega en a0 (pragmas SAS, ppclibemu) o en
 * a1 (.fd e inlines gcc); el vector 68k mira cuál de los dos es una lista
 * sin leer memoria de un puntero cualquiera. */
static struct pu_portlist *g_plists;

int pu_is_portlist(void *p)
{
    struct pu_portlist *l;
    if (!p) return 0;
    os_sync_lock(pu_glock());
    for (l = g_plists; l; l = l->live)
        if (l == p) break;
    os_sync_unlock(pu_glock());
    return l != NULL;
}

static void plist_unlink(struct pu_portlist *pl)
{
    struct pu_portlist **pp;
    os_sync_lock(pu_glock());
    for (pp = &g_plists; *pp; pp = &(*pp)->live)
        if (*pp == pl) { *pp = pl->live; break; }
    os_sync_unlock(pu_glock());
}

void *pu_CreatePortList(void **ports, u32 extsigs)
{
    struct pu_portlist *pl = os_allocvec(sizeof(*pl), OS_MEMF_CLEAR | OS_MEMF_PUBLIC);
    if (!pl) return NULL;
    pl->s = os_sync_new();
    if (!pl->s) { os_freevec(pl); return NULL; }
    pl->magic = MAGIC_PLIST;
    pl->extsigs = extsigs;
    while (ports && *ports && pl->n < PLIST_MAX) {
        pl->ports[pl->n] = *ports++;
        pu_port_setlist(pl->ports[pl->n], pl);
        pl->n++;
    }
    os_sync_lock(pu_glock());
    pl->live = g_plists;
    g_plists = pl;
    os_sync_unlock(pu_glock());
    return pl;
}

void pu_DeletePortList(void *plist)
{
    struct pu_portlist *pl = plist;
    u32 i;
    if (!pl || pl->magic != MAGIC_PLIST) return;
    plist_unlink(pl);
    for (i = 0; i < pl->n; i++) pu_port_setlist(pl->ports[i], NULL);
    pl->magic = 0;
    os_sync_free(pl->s);
    os_freevec(pl);
}

s32 pu_AddPortList(void *plist, void *port)
{
    struct pu_portlist *pl = plist;
    if (!pl || pl->magic != MAGIC_PLIST || pl->n >= PLIST_MAX) return 0;
    os_sync_lock(pl->s);
    pl->ports[pl->n++] = port;
    pu_port_setlist(port, pl);
    os_sync_unlock(pl->s);
    return 1;
}

void pu_RemPortList(void *plist, void *port)
{
    struct pu_portlist *pl = plist;
    u32 i;
    if (!pl || pl->magic != MAGIC_PLIST) return;
    os_sync_lock(pl->s);
    for (i = 0; i < pl->n; i++)
        if (pl->ports[i] == port) {
            pu_port_setlist(port, NULL);
            pl->ports[i] = pl->ports[--pl->n];
            break;
        }
    os_sync_unlock(pl->s);
}

/* Devuelve el primer puerto con mensajes, o NULL si ha llegado una de las
 * señales extendidas (que se pueden leer con RECEIVEDSIGNALS). */
void *pu_WaitPortList(void *plist)
{
    struct pu_portlist *pl = plist;
    u32 i;
    if (!pl || pl->magic != MAGIC_PLIST) return NULL;
    os_sync_lock(pl->s);
    for (;;) {
        for (i = 0; i < pl->n; i++)
            if (pu_port_pending(pl->ports[i])) {
                pl->recvd = 0;
                os_sync_unlock(pl->s);
                return pl->ports[i];
            }
        if (pl->extsigs) {
            u32 got = os_setsignal(0, 0) & pl->extsigs;
            if (got) {
                os_setsignal(0, got);
                pl->recvd = got;
                os_sync_unlock(pl->s);
                return NULL;
            }
            os_sync_wait_ms(pl->s, 10);      /* las señales no despiertan al cerrojo */
        } else
            os_sync_wait(pl->s);
    }
}

u32 pu_GetPortListAttr(void *plist, u32 attr)
{
    struct pu_portlist *pl = plist;
    if (!pl || pl->magic != MAGIC_PLIST) return 0;
    if (attr == PPCPORTLISTTAG_RECEIVEDSIGNALS) return pl->recvd;
    if (attr == PPCPORTLISTTAG_EXTENDEDSIGNALS) return pl->extsigs;
    return 0;
}

void pu_SetPortListAttr(void *plist, u32 attr, u32 val)
{
    struct pu_portlist *pl = plist;
    if (!pl || pl->magic != MAGIC_PLIST) return;
    if (attr == PPCPORTLISTTAG_EXTENDEDSIGNALS) pl->extsigs = val;
    else if (attr == PPCPORTLISTTAG_RECEIVEDSIGNALS) pl->recvd = val;
}

s64  pu_Asl64(s64 a, u32 n)   { return pu_Lsl64(a, n); }
void pu_Asl64p(s64 *a, u32 n) { *a = pu_Lsl64(*a, n); }
u32  pu_nop(void)             { return 0; }

/* ------------------------------------------------------------------ */
/* BOOPSI: el despachador de la clase es un gancho (struct Hook al
 * principio de struct IClass); la clase del objeto está en obj[-1] y la
 * superclase en IClass+24 (cl_Super). */

u32 pu_DoMethodA(void *obj, void *msg)
{
    void *cl;
    if (!obj) return 0;
    cl = ((void **)obj)[-1];
    return os_call_hook(cl, obj, msg);
}

u32 pu_CoerceMethodA(void *cl, void *obj, void *msg)
{
    if (!cl || !obj) return 0;
    return os_call_hook(cl, obj, msg);
}

u32 pu_DoSuperMethodA(void *cl, void *obj, void *msg)
{
    void *super;
    if (!cl || !obj) return 0;
    super = *(void **)((u8 *)cl + 24);
    return super ? os_call_hook(super, obj, msg) : 0;
}

/* ------------------------------------------------------------------ */
/* librerías ELF compartidas de PowerUP: pendiente (fase 2) */

void *pu_OpenLibrary(void *name, void *tags)
{
    (void)tags;
    os_debug("pup: PPCOpenLibrary(%s) sin implementar\n", name ? (char *)name : "(null)");
    return NULL;
}
void  pu_CloseLibrary(void *lib) { (void)lib; }
void *pu_GetLibSymbol(void *lib, char *name) { (void)lib; (void)name; return NULL; }
