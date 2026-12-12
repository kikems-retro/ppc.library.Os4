/*
 * lib_os4.c - ppc.library (PowerUP) nativa para AmigaOS 4
 *
 * Librería nativa (PPC) con tabla de saltos 68k (CLT_Vector68K): los
 * programas 68k la abren como la ppc.library de PowerUP y la llaman con
 * jsr LVO(a6); cada entrada es una trampa (EmuTrap) que pasa a PPC nativo
 * con los registros 68k en un array. La tabla sale de ppc_lib.fd
 * (tools/genvec.py -> vec68k.h).
 *
 * El código PPC de los objetos ELF corre directamente en el procesador del
 * sistema: no hay emulación de por medio.
 */
#include <exec/exec.h>
#include <exec/emulation.h>
#include <exec/interfaces.h>
#include <exec/resident.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/utility.h>
#include <proto/timer.h>
#include "../core/ppcapi.h"

#ifndef LIBNAME
#define LIBNAME "ppc.library"
#endif
/* Prioridad en la lista de librerías: para pruebas, con -DLIBPRI=1 queda
 * por delante de otra ppc.library ya cargada con el mismo nombre */
#ifndef LIBPRI
#define LIBPRI 0
#endif
#define LIBVERSION  PUP_VERSION
#define LIBREVISION PUP_REVISION
#define LIBVSTRING  LIBNAME " 47.2 (12.12.2026) Kikems ppc.library 2026 v0.1, native PowerUP for AmigaOS 4"

struct ExecIFace    *IExec;
struct DOSIFace     *IDOS;
struct UtilityIFace *IUtility;
struct TimerIFace   *ITimer;
struct Library      *DOSBase, *UtilityBase;
extern int pup_debug;

struct PupBase {
    struct Library lib;
    BPTR seglist;
};

/* No se puede ejecutar como programa */
int32 _start(void) { return RETURN_FAIL; }

/* ------------------------------------------------------------------ */
/* interfaz "__library" (gestor) */

static uint32 mgr_Obtain(struct LibraryManagerInterface *Self) { return ++Self->Data.RefCount; }
static uint32 mgr_Release(struct LibraryManagerInterface *Self) { return --Self->Data.RefCount; }

static struct Library *mgr_Open(struct LibraryManagerInterface *Self, uint32 version)
{
    struct PupBase *base = (struct PupBase *)Self->Data.LibBase;
    char buf[8];
    (void)version;
    base->lib.lib_OpenCnt++;
    base->lib.lib_Flags &= ~LIBF_DELEXP;
    pup_debug = IDOS->GetVar("pup_debug", buf, sizeof(buf), 0) > 0
             || IDOS->GetVar("t3dppc_debug", buf, sizeof(buf), 0) > 0;
    t3dppc_flags = 0;
    if (IDOS->GetVar("pup_flags", buf, sizeof(buf), 0) > 0
        || IDOS->GetVar("t3dppc_flags", buf, sizeof(buf), 0) > 0) {
        char *c = buf;
        while (*c >= '0' && *c <= '9') t3dppc_flags = t3dppc_flags * 10 + (u32)(*c++ - '0');
    }
    return &base->lib;
}

static BPTR mgr_Expunge(struct LibraryManagerInterface *Self);

static BPTR mgr_Close(struct LibraryManagerInterface *Self)
{
    struct PupBase *base = (struct PupBase *)Self->Data.LibBase;
    base->lib.lib_OpenCnt--;
    if (base->lib.lib_OpenCnt == 0 && (base->lib.lib_Flags & LIBF_DELEXP))
        return mgr_Expunge(Self);
    return ZERO;
}

static BPTR mgr_Expunge(struct LibraryManagerInterface *Self)
{
    struct PupBase *base = (struct PupBase *)Self->Data.LibBase;
    BPTR seg;
    if (base->lib.lib_OpenCnt || pu_busy()) {
        base->lib.lib_Flags |= LIBF_DELEXP;
        return ZERO;
    }
    seg = base->seglist;
    IExec->Remove(&base->lib.lib_Node);
    pu_misc_cleanup();
    pu_cleanup();
    if (ITimer) IExec->DropInterface((struct Interface *)ITimer);
    IExec->DropInterface((struct Interface *)IUtility);
    IExec->CloseLibrary(UtilityBase);
    IExec->DropInterface((struct Interface *)IDOS);
    IExec->CloseLibrary(DOSBase);
    IExec->DeleteLibrary(&base->lib);
    return seg;
}

static const APTR mgr_vectors[] = {
    (APTR)mgr_Obtain, (APTR)mgr_Release, NULL, NULL,
    (APTR)mgr_Open, (APTR)mgr_Close, (APTR)mgr_Expunge, NULL,
    (APTR)-1
};

static const struct TagItem mgr_tags[] = {
    { MIT_Name,        (Tag)"__library" },
    { MIT_VectorTable, (Tag)mgr_vectors },
    { MIT_Version,     1 },
    { TAG_END,         0 }
};

static const uint32 lib_interfaces[] = { (uint32)mgr_tags, 0 };

/* ------------------------------------------------------------------ */
/* tabla 68k */

#define R(n) regs[(n)]
#define D0 R(0)
#define D1 R(1)
#define D2 R(2)
#define A0 R(8)
#define A1 R(9)
#define A2 R(10)
#define A6 R(14)

static struct LibraryManagerInterface *mgr_of(uint32 *regs)
{
    struct Library *b = (struct Library *)A6;
    struct ExtendedLibrary *x = (struct ExtendedLibrary *)((uint8 *)b + b->lib_PosSize);
    return (struct LibraryManagerInterface *)x->ILibrary;
}

static uint32 s68_Open(uint32 *regs)     { return (uint32)mgr_Open(mgr_of(regs), D0); }
static uint32 s68_Close(uint32 *regs)    { return (uint32)mgr_Close(mgr_of(regs)); }
static uint32 s68_Expunge(uint32 *regs)  { return (uint32)mgr_Expunge(mgr_of(regs)); }
static uint32 s68_Reserved(uint32 *regs) { (void)regs; return 0; }

static void unimpl(const char *name, int lvo)
{
    IExec->DebugPrintF(LIBNAME ": %s (LVO %ld) no implementado\n", name, (long)lvo);
}

#define TRAP(fn) static struct EmuTrap t_##fn = { TRAPINST, TRAPTYPE, (uint32 (*)(uint32 *))s68_##fn }
TRAP(Open); TRAP(Close); TRAP(Expunge); TRAP(Reserved);

#include "vec68k.h"

/* ------------------------------------------------------------------ */
/* inicialización */

static struct Library *lib_init(struct Library *lib, BPTR seglist, struct Interface *exec)
{
    struct PupBase *base = (struct PupBase *)lib;
    IExec = (struct ExecIFace *)exec;
    IExec->Obtain();
    base->lib.lib_Node.ln_Type = NT_LIBRARY;
    base->lib.lib_Node.ln_Pri  = LIBPRI;
    base->lib.lib_Node.ln_Name = (char *)LIBNAME;
    base->lib.lib_Flags        = LIBF_SUMUSED | LIBF_CHANGED;
    base->lib.lib_Version      = LIBVERSION;
    base->lib.lib_Revision     = LIBREVISION;
    base->lib.lib_IdString     = (char *)LIBVSTRING;
    base->seglist = seglist;
    DOSBase = IExec->OpenLibrary("dos.library", 50);
    if (!DOSBase) return NULL;
    IDOS = (struct DOSIFace *)IExec->GetInterface(DOSBase, "main", 1, NULL);
    if (!IDOS) { IExec->CloseLibrary(DOSBase); return NULL; }
    UtilityBase = IExec->OpenLibrary("utility.library", 50);
    IUtility = UtilityBase ? (struct UtilityIFace *)IExec->GetInterface(UtilityBase, "main", 1, NULL) : NULL;
    if (!IUtility) goto fail;
    {
        /* timer.device ya está abierto por el sistema: basta su interfaz */
        struct Library *tb;
        IExec->Forbid();
        tb = (struct Library *)IExec->FindName(&((struct ExecBase *)IExec->Data.LibBase)->DeviceList, "timer.device");
        IExec->Permit();
        ITimer = tb ? (struct TimerIFace *)IExec->GetInterface(tb, "main", 1, NULL) : NULL;
    }
    if (!pu_init() || !pu_misc_init()) goto fail;
    return lib;
fail:
    if (IUtility) IExec->DropInterface((struct Interface *)IUtility);
    if (UtilityBase) IExec->CloseLibrary(UtilityBase);
    IExec->DropInterface((struct Interface *)IDOS);
    IExec->CloseLibrary(DOSBase);
    return NULL;
}

static const struct TagItem lib_create_tags[] = {
    { CLT_DataSize,   sizeof(struct PupBase) },
    { CLT_InitFunc,   (Tag)lib_init },
    { CLT_Interfaces, (Tag)lib_interfaces },
    { CLT_Vector68K,  (Tag)vec68k },
    { TAG_END,        0 }
};

static const char vstring[] = "$VER: " LIBVSTRING;

const struct Resident lib_res __attribute__((used)) = {
    RTC_MATCHWORD,
    (struct Resident *)&lib_res,
    (APTR)(&lib_res + 1),
    RTF_NATIVE | RTF_AUTOINIT,
    LIBVERSION,
    NT_LIBRARY,
    0,
    (char *)LIBNAME,
    (char *)LIBVSTRING,
    (APTR)lib_create_tags
};
