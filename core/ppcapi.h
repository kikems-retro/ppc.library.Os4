/*
 * ppcapi.h - API PowerUP (ppc.library)
 *
 * Las funciones pu_* son el núcleo. La envoltura de cada sistema las expone:
 *  - al código 68k (tabla de saltos de la librería, registros d0..a6),
 *  - al código PPC cargado (tabla de imports del cargador ELF, imports.c).
 */
#ifndef PUP_PPCAPI_H
#define PUP_PPCAPI_H

#include <stdarg.h>
#include "osdep.h"
#include "elfload.h"
#include "powerup.h"

#define PUP_VERSION  47
#define PUP_REVISION 2

struct pu_tagitem { u32 tag; u32 data; };
struct pu_portlist;
struct pu_task;

int  pu_init(void);
void pu_cleanup(void);
int  pu_busy(void);
int  pu_misc_init(void);
void pu_misc_cleanup(void);

/* etiquetas */
const struct pu_tagitem *pu_next_tag(const struct pu_tagitem **tp);
const struct pu_tagitem *pu_find_tag(u32 tag, const struct pu_tagitem *tags);
u32   pu_get_tag(const struct pu_tagitem *tags, u32 tag, u32 def);

/* objetos */
void *pu_LoadObject(const char *name);
void *pu_LoadObjectTagList(const struct pu_tagitem *tags);
void  pu_UnLoadObject(void *obj);
u32   pu_GetObjectAttrs(void *obj, void *info, const struct pu_tagitem *tags);

/* memoria */
void *pu_AllocMem(u32 size, u32 flags);
void  pu_FreeMem(void *mem, u32 size);
void *pu_AllocVec(u32 size, u32 flags);
void  pu_FreeVec(void *mem);
void *pu_CreatePool(u32 flags, u32 puddle, u32 thresh);
int   pu_DeletePool(void *pool);
void *pu_AllocPooled(void *pool, u32 size);
void  pu_FreePooled(void *pool, void *mem, u32 size);
void *pu_AllocVecPooled(void *pool, u32 size);
void  pu_FreeVecPooled(void *pool, void *mem);

/* puertos y mensajes */
void *pu_CreatePort(const struct pu_tagitem *tags);
int   pu_DeletePort(void *port);
void *pu_ObtainPort(const struct pu_tagitem *tags);
int   pu_ReleasePort(void *port);
void *pu_CreateMessage(void *replyport, u32 length);
void  pu_DeleteMessage(void *msg);
u32   pu_GetMessageAttr(void *msg, u32 tag);
void *pu_GetMessage(void *port);
int   pu_ReplyMessage(void *msg);
int   pu_SendMessage(void *port, void *msg, void *data, u32 length, u32 id);
void *pu_WaitPort(void *port);
int   pu_port_pending(void *port);
int   pu_port_setlist(void *port, struct pu_portlist *pl);
void  pu_portlist_notify(struct pu_portlist *pl);

/* listas de puertos */
void *pu_CreatePortList(void **ports, u32 extsigs);
void  pu_DeletePortList(void *pl);
s32   pu_AddPortList(void *pl, void *port);
void  pu_RemPortList(void *pl, void *port);
void *pu_WaitPortList(void *pl);
int   pu_is_portlist(void *pl);
os_sync *pu_glock(void);
u32   pu_GetPortListAttr(void *pl, u32 attr);
void  pu_SetPortListAttr(void *pl, u32 attr, u32 val);

/* tareas */
struct pu_task *pu_current(void);
void *pu_CreateTask(void *obj, const struct pu_tagitem *tags);
void *pu_CreateTaskPPC(void *obj, void *pc, const struct pu_tagitem *tags);
u32   pu_RunObject(void *obj, void *arg);
int   pu_DeleteTask(void *task);
void *pu_FindTask(const char *name);
void *pu_FindTaskObject(void *task);
void  pu_SignalTask(void *task, u32 sigs);
u32   pu_GetTaskAttrs(void *task, const struct pu_tagitem *tags);
u32   pu_SetTaskAttrs(void *task, const struct pu_tagitem *tags);
u32   pu_GetTaskAttr(u32 tag);
void  pu_SetTaskAttr(u32 tag, u32 val);
void  pu_FinishTask(u32 result);
u32   pu_GetAttrs(const struct pu_tagitem *tags);
u32   pu_GetAttr(u32 tag);
u32   pu_SetAttrs(const struct pu_tagitem *tags);

/* señales */
s32   pu_AllocSignal(s32 n);
void  pu_FreeSignal(s32 n);
u32   pu_SetSignal(u32 newsigs, u32 mask);
u32   pu_Wait(u32 sigs);
u32   pu_Signal(void *task, u32 sigs);

/* cachés, 68k, E/S, acceso a memoria */
void  pu_CacheFlushAll(void);
void  pu_CacheFlush(void *a, u32 l);
void  pu_CacheInvalid(void *a, u32 l);
void  pu_CacheClearE(void *a, u32 l, u32 c);
void  pu_CacheInvalidE(void *a, u32 l, u32 c);
u32   pu_CallOS(void *caos);
u32   pu_CallM68k(void *caos);
void *pu_Input(void);
void *pu_Output(void);
void *pu_Open(const char *name, s32 mode);
s32   pu_Close(void *fh);
s32   pu_Read(void *fh, void *buf, s32 len);
s32   pu_Write(void *fh, const void *buf, s32 len);
s32   pu_Seek(void *fh, s32 pos, s32 mode);
u32   pu_ReadByte(u8 *a);
u32   pu_ReadWord(u16 *a);
u32   pu_ReadLong(u32 *a);
void  pu_WriteByte(u8 *a, u32 v);
void  pu_WriteWord(u16 *a, u32 v);
void  pu_WriteLong(u32 *a, u32 v);
void  pu_WriteLongFlush(u32 *a, u32 v);
u32   pu_Version(void);
u32   pu_Revision(void);

/* formato */
void *pu_RawDoFmt(const char *fmt, void *data, void (*proc)(u32, void *), void *pdata);
int   pu_vsprintf(char *buf, const char *fmt, va_list ap);

/* Tabla de imports para el cargador ELF (imports.c) */
extern const struct elf_import pu_imports[];

#endif
