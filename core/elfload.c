/*
 * elfload.c - cargador de objetos ELF PowerUP (relocatable, PPC 32 bits, BE)
 *
 * Hace lo mismo que PPCLoadObject de ppc.library:
 *  - carga en un solo bloque ejecutable todas las secciones con SHF_ALLOC,
 *  - reserva los símbolos COMMON,
 *  - resuelve los símbolos indefinidos contra la tabla de "imports"
 *    (las funciones PPC de PowerUP que da esta librería), con una pequeña
 *    rampa de salto por función para los R_PPC_REL24 (bl a +-32 MB),
 *  - aplica las reubicaciones RELA,
 *  - calcula el punto de entrada: inicio de .text, saltando la "palabra de
 *    estado de traceback" de gcc si la hay (legolas.elf: 0x0000404c, así que
 *    la entrada es .text+4 = Start).
 */
#include <string.h>
#include "elfload.h"

#define SHT_PROGBITS 1
#define SHT_SYMTAB   2
#define SHT_STRTAB   3
#define SHT_RELA     4
#define SHT_NOBITS   8
#define SHF_ALLOC    2
#define SHF_EXECINSTR 4
#define SHN_UNDEF    0
#define SHN_ABS      0xfff1
#define SHN_COMMON   0xfff2

#define R_PPC_NONE      0
#define R_PPC_ADDR32    1
#define R_PPC_ADDR24    2
#define R_PPC_ADDR16    3
#define R_PPC_ADDR16_LO 4
#define R_PPC_ADDR16_HI 5
#define R_PPC_ADDR16_HA 6
#define R_PPC_REL24     10
#define R_PPC_REL14     11
#define R_PPC_REL32     26

#define STUB_SIZE 16

static u32 rd32(const u8 *p) { return ((u32)p[0]<<24)|((u32)p[1]<<16)|((u32)p[2]<<8)|p[3]; }
static u16 rd16(const u8 *p) { return (u16)((p[0]<<8)|p[1]); }
static void wr32(u8 *p, u32 v) { p[0]=v>>24; p[1]=v>>16; p[2]=v>>8; p[3]=v; }
static void wr16(u8 *p, u16 v) { p[0]=v>>8; p[1]=(u8)v; }

/* Cabecera de sección (Elf32_Shdr) leída del fichero */
struct shdr {
    u32 name, type, flags, addr, offset, size, link, info, align, entsize;
};

static void get_shdr(const u8 *f, u32 shoff, u32 shentsize, u32 i, struct shdr *s)
{
    const u8 *p = f + shoff + i * shentsize;
    s->name = rd32(p);      s->type = rd32(p+4);   s->flags = rd32(p+8);
    s->addr = rd32(p+12);   s->offset = rd32(p+16); s->size = rd32(p+20);
    s->link = rd32(p+24);   s->info = rd32(p+28);  s->align = rd32(p+32);
    s->entsize = rd32(p+36);
}

static u32 align_up(u32 v, u32 a) { if (a < 1) a = 1; return (v + a - 1) & ~(a - 1); }

static int find_import(const struct elf_import *imp, const char *name)
{
    int i;
    for (i = 0; imp && imp[i].name; i++)
        if (!strcmp(imp[i].name, name)) return i;
    return -1;
}

struct elf_object *elf_load(const char *filename, const struct elf_import *imports)
{
    u32 len;
    u8 *buf = os_readfile(filename, &len);
    struct elf_object *o;
    const char *base;
    if (!buf) { os_debug("t3dppc: no se puede leer %s\n", filename); return NULL; }
    /* PowerUP usa el nombre tal cual (PPCFindTask("PROGDIR:x.elf")) */
    (void)base;
    o = elf_load_mem(buf, len, filename, imports);
    os_freevec(buf);
    return o;
}

struct elf_object *elf_load_mem(const u8 *f, u32 flen, const char *name,
                                const struct elf_import *imports)
{
    struct elf_object *o = NULL;
    u32 shoff, shentsize, shnum, i, j;
    u32 symtab = 0, nsyms = 0, symstr = 0, symentsize = 16;
    u32 total, dtotal, commonoff = 0, commonsize = 0, stuboff = 0, nimports = 0;
    u32 *secoff = NULL;
    s32 *stubidx = NULL;          /* por import: índice de rampa o -1 */
    struct shdr sh, ss;

    if (flen < 52 || f[0] != 0x7f || f[1] != 'E' || f[2] != 'L' || f[3] != 'F'
        || f[4] != 1 /*32 bits*/ || f[5] != 2 /*BE*/) {
        os_debug("t3dppc: %s no es un ELF de 32 bits big endian\n", name);
        return NULL;
    }
    if (rd16(f+16) != 1 /*ET_REL*/ || rd16(f+18) != 20 /*EM_PPC*/) {
        os_debug("t3dppc: %s no es un objeto PPC reubicable\n", name);
        return NULL;
    }
    shoff = rd32(f+32); shentsize = rd16(f+46); shnum = rd16(f+48);
    if (shoff + shentsize * shnum > flen) return NULL;

    o = os_allocvec(sizeof(*o), OS_MEMF_CLEAR);
    if (!o) return NULL;
    strncpy(o->name, name, sizeof(o->name) - 1);
    o->nsec = shnum;
    o->secbase = os_allocvec(shnum * sizeof(u32), OS_MEMF_CLEAR);
    secoff = os_allocvec(shnum * sizeof(u32), OS_MEMF_CLEAR);
    for (nimports = 0; imports && imports[nimports].name; nimports++) ;
    stubidx = os_allocvec((nimports + 1) * sizeof(s32), OS_MEMF_CLEAR);
    if (!o->secbase || !secoff || !stubidx) goto fail;
    for (i = 0; i < nimports; i++) stubidx[i] = -1;

    /* 1) tabla de símbolos */
    for (i = 0; i < shnum; i++) {
        get_shdr(f, shoff, shentsize, i, &sh);
        if (sh.type == SHT_SYMTAB) {
            symtab = sh.offset; symentsize = sh.entsize ? sh.entsize : 16;
            nsyms = sh.size / symentsize;
            get_shdr(f, shoff, shentsize, sh.link, &ss);
            symstr = ss.offset;
        }
    }
    if (!symtab) { os_debug("t3dppc: %s sin tabla de símbolos\n", name); goto fail; }

    /* 2) colocar las secciones ALLOC: el código en un bloque ejecutable y
     *    el resto (datos, bss, COMMON) en otro que no lo es */
    total = 0;
    dtotal = 0;
    for (i = 0; i < shnum; i++) {
        get_shdr(f, shoff, shentsize, i, &sh);
        if (!(sh.flags & SHF_ALLOC) || !sh.size) continue;
        if (sh.flags & SHF_EXECINSTR) {
            total = align_up(total, sh.align < 4 ? 4 : sh.align);
            secoff[i] = total;
            total += sh.size;
        } else {
            dtotal = align_up(dtotal, sh.align < 4 ? 4 : sh.align);
            secoff[i] = dtotal;
            dtotal += sh.size;
        }
    }
    /* 3) símbolos COMMON (st_value = alineación) */
    dtotal = align_up(dtotal, 16);
    commonoff = dtotal;
    for (j = 1; j < nsyms; j++) {
        const u8 *s = f + symtab + j * symentsize;
        if (rd16(s+14) == SHN_COMMON) {
            commonsize = align_up(commonsize, rd32(s+4) ? rd32(s+4) : 4);
            commonsize += rd32(s+8);
        }
    }
    dtotal += align_up(commonsize, 16);
    if (!dtotal) dtotal = 16;
    /* 4) rampas para los imports que se llamen con bl */
    total = align_up(total, 16);
    stuboff = total;
    total += nimports * STUB_SIZE;
    if (!total) total = 16;

    o->memsize = total;
    o->mem = os_alloc_exec(total);
    o->dmemsize = dtotal;
    o->dmem = os_allocvec(dtotal, OS_MEMF_PUBLIC);
    if (!o->mem || !o->dmem) { os_debug("t3dppc: sin memoria (%lu+%lu bytes)\n",
                               (unsigned long)total, (unsigned long)dtotal); goto fail; }
    memset(o->mem, 0, total);
    memset(o->dmem, 0, dtotal);
    o->common = o->dmem + commonoff;

    for (i = 0; i < shnum; i++) {
        get_shdr(f, shoff, shentsize, i, &sh);
        if (!(sh.flags & SHF_ALLOC) || !sh.size) continue;
        {
            u8 *base = (sh.flags & SHF_EXECINSTR) ? o->mem : o->dmem;
            o->secbase[i] = (u32)(size_t)(base + secoff[i]);
            if (sh.type != SHT_NOBITS) {
                if (sh.offset + sh.size > flen) goto fail;
                memcpy(base + secoff[i], f + sh.offset, sh.size);
            }
        }
        get_shdr(f, shoff, shentsize, rd16(f+50), &ss);          /* .shstrtab */
        if (!strcmp((const char *)f + ss.offset + sh.name, ".text")) {
            o->text = (u8 *)(size_t)o->secbase[i];
            o->textsize = sh.size;
        }
    }

    /* 5) asignar direcciones a los COMMON: los guardamos en st_value de una
     *    copia del fichero, para que elf_symbol los encuentre luego */
    o->file = os_allocvec(flen, 0);
    if (!o->file) goto fail;
    memcpy(o->file, f, flen);
    o->filesize = flen;
    {
        u32 c = 0;
        for (j = 1; j < nsyms; j++) {
            u8 *s = o->file + symtab + j * symentsize;
            if (rd16(s+14) == SHN_COMMON) {
                c = align_up(c, rd32(s+4) ? rd32(s+4) : 4);
                wr32(s+4, (u32)(size_t)(o->common + c));   /* dirección absoluta */
                wr16(s+14, SHN_ABS);
                c += rd32(s+8);
            }
        }
    }

    /* 6) reubicaciones */
    for (i = 0; i < shnum; i++) {
        u32 tsec, n, k;
        get_shdr(f, shoff, shentsize, i, &sh);
        if (sh.type != SHT_RELA) continue;
        tsec = sh.info;
        if (tsec >= shnum || !o->secbase[tsec]) continue;   /* sección no cargada */
        n = sh.size / (sh.entsize ? sh.entsize : 12);
        for (k = 0; k < n; k++) {
            const u8 *r = f + sh.offset + k * 12;
            u32 roff = rd32(r), rinfo = rd32(r+4);
            s32 addend = (s32)rd32(r+8);
            u32 symi = rinfo >> 8, type = rinfo & 0xff;
            const u8 *s = o->file + symtab + symi * symentsize;
            u16 shndx = rd16(s+14);
            u32 S, P = o->secbase[tsec] + roff, V, ins;
            u8 *loc = (u8 *)(size_t)P;
            int imp = -1;

            if (shndx == SHN_UNDEF && symi) {
                const char *sn = (const char *)f + symstr + rd32(s);
                imp = find_import(imports, sn);
                if (imp < 0) {
                    os_debug("t3dppc: %s: símbolo sin resolver: %s\n", name, sn);
                    goto fail;
                }
                S = (u32)(size_t)imports[imp].addr;
                if (type == R_PPC_REL24) {
                    /* usar una rampa dentro del bloque (siempre a alcance) */
                    if (stubidx[imp] < 0) {
                        u8 *st = o->mem + stuboff + imp * STUB_SIZE;
                        u32 a = S;
                        wr32(st,      0x3d800000 | (a >> 16));          /* lis r12,a@h  */
                        wr32(st + 4,  0x618c0000 | (a & 0xffff));       /* ori r12,r12,a@l */
                        wr32(st + 8,  0x7d8903a6);                      /* mtctr r12 */
                        wr32(st + 12, 0x4e800420);                      /* bctr */
                        stubidx[imp] = imp;
                    }
                    S = (u32)(size_t)(o->mem + stuboff + imp * STUB_SIZE);
                }
            } else if (shndx == SHN_ABS) {
                S = rd32(s+4);
            } else if (shndx < shnum) {
                S = o->secbase[shndx] + rd32(s+4);
            } else {
                os_debug("t3dppc: %s: índice de sección raro %u\n", name, shndx);
                goto fail;
            }
            V = S + (u32)addend;

            switch (type) {
            case R_PPC_NONE: break;
            case R_PPC_ADDR32: wr32(loc, V); break;
            case R_PPC_ADDR16:
            case R_PPC_ADDR16_LO: wr16(loc, (u16)(V & 0xffff)); break;
            case R_PPC_ADDR16_HI: wr16(loc, (u16)(V >> 16)); break;
            case R_PPC_ADDR16_HA: wr16(loc, (u16)((V + 0x8000) >> 16)); break;
            case R_PPC_REL24: {
                s32 d = (s32)(V - P);
                if (d < -0x2000000 || d >= 0x2000000 || (d & 3)) {
                    os_debug("t3dppc: %s: salto fuera de alcance en %lx\n", name, (unsigned long)roff);
                    goto fail;
                }
                ins = rd32(loc);
                wr32(loc, (ins & 0xfc000003) | ((u32)d & 0x03fffffc));
                break; }
            case R_PPC_REL14: {
                s32 d = (s32)(V - P);
                ins = rd32(loc);
                wr32(loc, (ins & 0xffff0003) | ((u32)d & 0xfffc));
                break; }
            case R_PPC_REL32: wr32(loc, V - P); break;
            default:
                os_debug("t3dppc: %s: reubicación no soportada %lu\n", name, (unsigned long)type);
                goto fail;
            }
        }
    }

    /* 7) punto de entrada */
    if (!o->text) { os_debug("t3dppc: %s sin .text\n", name); goto fail; }
    {
        u32 w0 = rd32(o->text);
        if (w0 != 0 && (w0 >> 16) == 0)       /* palabra de traceback de gcc */
            o->entry = o->text + 4;
        else
            o->entry = o->text;
    }

    os_cache_flush(o->mem, o->memsize);
    os_cache_flush(o->dmem, o->dmemsize);
    os_freevec(secoff);
    os_freevec(stubidx);
    os_debug("t3dppc: %s cargado en %p (%lu bytes), entrada %p\n",
             name, o->mem, (unsigned long)o->memsize, o->entry);
    return o;

fail:
    if (secoff) os_freevec(secoff);
    if (stubidx) os_freevec(stubidx);
    elf_unload(o);
    return NULL;
}

void elf_unload(struct elf_object *o)
{
    if (!o) return;
    if (o->mem) os_free_exec(o->mem);
    if (o->dmem) os_freevec(o->dmem);
    if (o->file) os_freevec(o->file);
    if (o->secbase) os_freevec(o->secbase);
    os_freevec(o);
}

void *elf_symbol(struct elf_object *o, const char *name)
{
    const u8 *f = o->file;
    u32 shoff = rd32(f+32), shentsize = rd16(f+46), shnum = rd16(f+48), i, j;
    struct shdr sh, ss;
    for (i = 0; i < shnum; i++) {
        get_shdr(f, shoff, shentsize, i, &sh);
        if (sh.type != SHT_SYMTAB) continue;
        get_shdr(f, shoff, shentsize, sh.link, &ss);
        for (j = 1; j < sh.size / 16; j++) {
            const u8 *s = f + sh.offset + j * 16;
            u16 ndx = rd16(s+14);
            if (strcmp((const char *)f + ss.offset + rd32(s), name)) continue;
            if (ndx == SHN_ABS) return (void *)(size_t)rd32(s+4);
            if (ndx != SHN_UNDEF && ndx < o->nsec && o->secbase[ndx])
                return (void *)(size_t)(o->secbase[ndx] + rd32(s+4));
        }
    }
    return NULL;
}

/* Recorre los símbolos con nombre del objeto (para PPCGetObjectAttrs) */
int elf_scan(struct elf_object *o,
             int (*cb)(void *ctx, const char *name, u32 addr, u32 size, u32 type, u32 bind),
             void *ctx)
{
    const u8 *f = o->file;
    u32 shoff = rd32(f+32), shentsize = rd16(f+46), shnum = rd16(f+48), i, j;
    struct shdr sh, ss;
    for (i = 0; i < shnum; i++) {
        get_shdr(f, shoff, shentsize, i, &sh);
        if (sh.type != SHT_SYMTAB) continue;
        get_shdr(f, shoff, shentsize, sh.link, &ss);
        for (j = 1; j < sh.size / 16; j++) {
            const u8 *s = f + sh.offset + j * 16;
            u16 ndx = rd16(s+14);
            const char *nm = (const char *)f + ss.offset + rd32(s);
            u32 addr;
            if (!*nm || ndx == SHN_UNDEF) continue;
            if (ndx == SHN_ABS) addr = rd32(s+4);
            else if (ndx < o->nsec && o->secbase[ndx]) addr = o->secbase[ndx] + rd32(s+4);
            else continue;
            if (cb(ctx, nm, addr, rd32(s+8), s[12] & 15, s[12] >> 4)) return 1;
        }
    }
    return 0;
}
