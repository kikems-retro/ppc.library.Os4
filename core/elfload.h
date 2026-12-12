#ifndef PUP_ELFLOAD_H
#define PUP_ELFLOAD_H

#include "osdep.h"

/* Símbolo externo que el cargador puede resolver (funciones PowerUP) */
struct elf_import {
    const char *name;
    void       *addr;
};

struct elf_object {
    u8    *mem;          /* bloque ejecutable: secciones de código y rampas */
    u32    memsize;
    u8    *dmem;         /* bloque NO ejecutable: datos, bss y COMMON. Los
                            módulos guardan ahí rutinas 68k que llaman con
                            PPCCallM68k; en memoria ejecutable OS4 las
                            tomaría por código PPC */
    u32    dmemsize;
    u8    *text;         /* inicio de .text */
    u32    textsize;
    void  *entry;        /* punto de entrada de la tarea */
    /* para buscar símbolos después (PPCGetLibSymbol, pruebas) */
    u8    *file;         /* copia del fichero (tabla de símbolos) */
    u32    filesize;
    u32   *secbase;      /* dirección de carga de cada sección */
    u8    *common;       /* bloque de símbolos COMMON */
    u32    nsec;
    char   name[64];
};

/* Carga y reubica un ELF PowerUP (relocatable, big endian).
 * imports: tabla terminada en {NULL,NULL}.
 * Devuelve NULL si falla (y escribe el motivo con os_debug). */
struct elf_object *elf_load(const char *filename, const struct elf_import *imports);
struct elf_object *elf_load_mem(const u8 *buf, u32 len, const char *name,
                                const struct elf_import *imports);
void   elf_unload(struct elf_object *obj);

int elf_scan(struct elf_object *o,
             int (*cb)(void *ctx, const char *name, u32 addr, u32 size, u32 type, u32 bind),
             void *ctx);

/* Dirección de un símbolo global (o NULL) */
void  *elf_symbol(struct elf_object *obj, const char *name);

#endif
