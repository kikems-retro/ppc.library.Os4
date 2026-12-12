#ifndef PUP_ELFLOAD_H
#define PUP_ELFLOAD_H

#include "osdep.h"

/* External symbol the loader can resolve (PowerUP functions) */
struct elf_import {
    const char *name;
    void       *addr;
};

struct elf_object {
    u8    *mem;          /* executable block: code sections and stubs */
    u32    memsize;
    u8    *dmem;         /* NON-executable block: data, bss and COMMON. The
                            modules keep 68k routines there and call them
                            with PPCCallM68k; in executable memory OS4
                            would treat them as PPC code */
    u32    dmemsize;
    u8    *text;         /* start of .text */
    u32    textsize;
    void  *entry;        /* task entry point */
    /* to look up symbols later (PPCGetLibSymbol, tests) */
    u8    *file;         /* copy of the file (symbol table) */
    u32    filesize;
    u32   *secbase;      /* load address of each section */
    u8    *common;       /* block for COMMON symbols */
    u32    nsec;
    char   name[64];
};

/* Loads and relocates a PowerUP ELF (relocatable, big endian).
 * imports: table terminated by {NULL,NULL}.
 * Returns NULL on failure (and logs the reason with os_debug). */
struct elf_object *elf_load(const char *filename, const struct elf_import *imports);
struct elf_object *elf_load_mem(const u8 *buf, u32 len, const char *name,
                                const struct elf_import *imports);
void   elf_unload(struct elf_object *obj);

int elf_scan(struct elf_object *o,
             int (*cb)(void *ctx, const char *name, u32 addr, u32 size, u32 type, u32 bind),
             void *ctx);

/* Address of a global symbol (or NULL) */
void  *elf_symbol(struct elf_object *obj, const char *name);

#endif
