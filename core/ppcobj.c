/*
 * ppcobj.c - PPCGetObjectAttrs: información de símbolos de un objeto ELF
 */
#include <string.h>
#include "ppcapi.h"

struct PPCObjectInfo {
    u32 Address;
    char *Name;
    u32 Type, SubType, Binding, Size;
};
#define PPCELFINFOTYPE_SYMBOL    1
#define PPCELFINFOTYPE_COMSYMBOL 2

struct scan_ctx {
    struct PPCObjectInfo *info;
    void *hook;
    void *obj;
    int byname;
    u32 best;          /* búsqueda por dirección: el símbolo más cercano */
};

static void fill(struct PPCObjectInfo *in, const char *name, u32 addr, u32 size, u32 type, u32 bind)
{
    in->Address = addr;
    in->Name = (char *)name;
    in->Type = PPCELFINFOTYPE_SYMBOL;
    in->SubType = type;
    in->Binding = bind;
    in->Size = size;
}

static int cb_hook(void *v, const char *name, u32 addr, u32 size, u32 type, u32 bind)
{
    struct scan_ctx *c = v;
    fill(c->info, name, addr, size, type, bind);
    os_call_hook(c->hook, c->obj, c->info);
    return 0;
}

static int cb_name(void *v, const char *name, u32 addr, u32 size, u32 type, u32 bind)
{
    struct scan_ctx *c = v;
    if (strcmp(name, c->info->Name)) return 0;
    fill(c->info, name, addr, size, type, bind);
    return 1;
}

static int cb_addr(void *v, const char *name, u32 addr, u32 size, u32 type, u32 bind)
{
    struct scan_ctx *c = v;
    u32 want = c->best;
    if (addr > want) return 0;
    if (size ? want < addr + size : want == addr) {
        fill(c->info, name, addr, size, type, bind);
        c->byname = 2;      /* encontrado */
        return 1;
    }
    return 0;
}

u32 pu_GetObjectAttrs(void *obj, void *infop, const struct pu_tagitem *tags)
{
    struct elf_object *o = obj;
    struct PPCObjectInfo *info = infop;
    const struct pu_tagitem *t;
    struct scan_ctx c;

    if (!o) return 0;
    if ((t = pu_find_tag(PPCELFINFOTAG_NAME, tags)) != NULL && t->data)
        *(const char **)(size_t)t->data = o->name;
    if (!info) return 1;
    memset(&c, 0, sizeof(c));
    c.info = info;
    c.obj = o;
    if ((t = pu_find_tag(PPCELFINFOTAG_SCANSYMBOLHOOK, tags)) != NULL && t->data) {
        c.hook = (void *)(size_t)t->data;
        elf_scan(o, cb_hook, &c);
        return 1;
    }
    if (pu_find_tag(PPCELFINFOTAG_RELOC, tags))
        os_debug("pup: PPCGetObjectAttrs: RELOC sin implementar\n");
    if (info->Name)
        return (u32)elf_scan(o, cb_name, &c);
    c.best = info->Address;
    return (u32)elf_scan(o, cb_addr, &c);
}
