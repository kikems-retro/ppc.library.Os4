/* pupshim.h - para compilar la parte "68k" de las pruebas de ppclibemu como
 * C nativo contra el núcleo (las llamadas PPCxxx van directas a pu_xxx). */
#ifndef PUPSHIM_H
#define PUPSHIM_H
#include <stdio.h>
#include <stdlib.h>
#include "../../core/ppcapi.h"
typedef unsigned long ULONG; typedef long LONG; typedef unsigned char UBYTE;
typedef signed char BYTE; typedef unsigned short UWORD; typedef short WORD;
typedef void *APTR; typedef double DOUBLE; typedef float FLOAT; typedef unsigned short USHORT; typedef int BOOL; typedef char *STRPTR;
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
typedef u32 Tag;
struct TagItem { u32 ti_Tag; u32 ti_Data; };
#define TAG_DONE 0
#define TAG_END 0
#define TAG_USER 0x80000000UL
#define MEMF_PUBLIC 1
#define MEMF_ANY 0
#define MEMF_CLEAR (1<<16)
struct Library { int dummy; };
struct Task { int dummy; };
static struct Library pupshim_lib;
#define OpenLibrary(n, v) (&pupshim_lib)
#define CloseLibrary(b) ((void)(b))
#define AllocSignal(n) os_allocsignal(n)
#define FreeSignal(n) os_freesignal(n)
#define FindTask(n) ((struct Task *)os_self())
#define Wait(s) os_wait(s)
#define SetSignal(a, b) os_setsignal(a, b)
#define Delay(n) usleep((n) * 20000)
#include <unistd.h>

#define PPCLoadObject(n)            pu_LoadObject(n)
#define PPCUnLoadObject(o)          pu_UnLoadObject(o)
#define PPCCreatePort(t)            pu_CreatePort((void *)(t))
#define PPCDeletePort(p)            pu_DeletePort(p)
#define PPCObtainPort(t)            pu_ObtainPort((void *)(t))
#define PPCReleasePort(p)           pu_ReleasePort(p)
#define PPCCreateMessage(p, l)      pu_CreateMessage(p, l)
#define PPCDeleteMessage(m)         pu_DeleteMessage(m)
#define PPCGetMessage(p)            pu_GetMessage(p)
#define PPCGetMessageAttr(m, a)     pu_GetMessageAttr(m, a)
#define PPCReplyMessage(m)          pu_ReplyMessage(m)
#define PPCSendMessage(p, m, d, l, i) pu_SendMessage(p, m, d, l, i)
#define PPCWaitPort(p)              pu_WaitPort(p)
#define PPCCreateTask(o, t)         pu_CreateTask(o, (void *)(t))
#define PPCDeleteTask(t)            pu_DeleteTask(t)
#define PPCFindTask(n)              pu_FindTask(n)
#define PPCFindTaskObject(t)        pu_FindTaskObject(t)
#define PPCAllocVec(s, f)           pu_AllocVec(s, f)
#define PPCFreeVec(m)               pu_FreeVec(m)
#define PPCCreatePortList(a, s)     pu_CreatePortList((void **)(a), s)
#define PPCDeletePortList(l)        pu_DeletePortList(l)
#define PPCWaitPortList(l)          pu_WaitPortList(l)
#define PPCGetPortListAttr(l, a)    pu_GetPortListAttr(l, a)
#define PPCSignalTask(t, s)         pu_SignalTask(t, s)
#define PPCGetTaskAttrs(t, g)       pu_GetTaskAttrs(t, (void *)(g))
void pupshim_init(void);
#endif
