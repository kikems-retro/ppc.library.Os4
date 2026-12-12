/*
 * imports.c - símbolos del kernel PowerUP que puede importar un objeto ELF
 *
 * Lista sacada de ppclibemu (kernelsyms.c, todos los símbolos de la
 * ppc.library 46.19 salvo los _KERNEL_xxx).
 */
#include "elfload.h"
/* declaraciones mínimas: aquí solo hace falta la dirección */
#define F(n) extern char n[];

F(pu_Add64) F(pu_Add64p) F(pu_AddHead) F(pu_AddHeadSync) F(pu_AddPortList) F(pu_AddTail)
F(pu_AddTailSync) F(pu_AllocMem) F(pu_AllocPooled) F(pu_AllocSignal) F(pu_AllocVec)
F(pu_AllocVecPooled) F(pu_And64) F(pu_And64p) F(pu_Asl64) F(pu_Asl64p) F(pu_Asr64) F(pu_Asr64p)
F(pu_AttemptSemaphore) F(pu_AttemptSemaphoreByName) F(pu_AttemptSemaphoreShared) F(pu_CacheFlush)
F(pu_CacheFlushAll) F(pu_CacheInvalid) F(pu_CallM68k) F(pu_CallOS) F(pu_Close) F(pu_CloseLibrary)
F(pu_Cmp64) F(pu_Cmp64p) F(pu_CoerceMethodA) F(pu_CreateMessage) F(pu_CreatePool) F(pu_CreatePort)
F(pu_CreatePortList) F(pu_CreateSemaphore) F(pu_CreateTaskPPC) F(pu_CreateTimerObject)
F(pu_DeleteMessage) F(pu_DeletePool) F(pu_DeletePort) F(pu_DeletePortList) F(pu_DeleteSemaphore)
F(pu_DeleteTimerObject) F(pu_DivRem64) F(pu_DivRem64p) F(pu_Divs64) F(pu_Divs64p) F(pu_Divu64)
F(pu_Divu64p) F(pu_DoMethodA) F(pu_DoSuperMethodA) F(pu_Enqueue) F(pu_EnqueueSync) F(pu_FindName)
F(pu_FindNameSync) F(pu_FindTagItem) F(pu_FindTask) F(pu_FinishTask) F(pu_FreeMem) F(pu_FreePooled)
F(pu_FreeSignal) F(pu_FreeVec) F(pu_FreeVecPooled) F(pu_GetAttr) F(pu_GetLibSymbol) F(pu_GetMessage)
F(pu_GetMessageAttr) F(pu_GetObjectAttrs) F(pu_GetPortListAttr) F(pu_GetTagData) F(pu_GetTaskAttr)
F(pu_GetTimerObject) F(pu_Input) F(pu_Insert) F(pu_InsertSync) F(pu_LoadObject)
F(pu_LoadObjectTagList) F(pu_LockBus) F(pu_Lsl64) F(pu_Lsl64p) F(pu_Lsr64) F(pu_Lsr64p) F(pu_Mods64)
F(pu_Mods64p) F(pu_Modu64) F(pu_Modu64p) F(pu_Muls64) F(pu_Muls64p) F(pu_Mulu64) F(pu_Mulu64p)
F(pu_Neg64) F(pu_Neg64p) F(pu_NewList) F(pu_NextTagItem) F(pu_ObtainPort) F(pu_ObtainSemaphore)
F(pu_ObtainSemaphoreByName) F(pu_ObtainSemaphoreShared) F(pu_Open) F(pu_OpenLibrary) F(pu_Or64)
F(pu_Or64p) F(pu_Output) F(pu_RawDoFmt) F(pu_Read) F(pu_ReadByte) F(pu_ReadLong) F(pu_ReadWord)
F(pu_ReleasePort) F(pu_ReleaseSemaphore) F(pu_RemHead) F(pu_RemHeadSync) F(pu_RemPortList)
F(pu_RemTail) F(pu_RemTailSync) F(pu_Remove) F(pu_RemoveSync) F(pu_ReplyMessage) F(pu_Revision)
F(pu_Seek) F(pu_SendMessage) F(pu_SetPortListAttr) F(pu_SetSignal) F(pu_SetTaskAttr)
F(pu_SetTimerObject) F(pu_Signal) F(pu_Sub64) F(pu_Sub64p) F(pu_UnLoadObject) F(pu_UnLockBus)
F(pu_Version) F(pu_Wait) F(pu_WaitPort) F(pu_WaitPortList) F(pu_Write) F(pu_WriteByte)
F(pu_WriteLong) F(pu_WriteWord) F(pu_Xor64) F(pu_Xor64p) F(pu_adddi3) F(pu_anddi3) F(pu_ashldi3)
F(pu_ashrdi3) F(pu_cmpdi2) F(pu_divdi3) F(pu_fixdfdi) F(pu_fixsfdi) F(pu_fixunsdfdi)
F(pu_fixunssfdi) F(pu_floatdidf) F(pu_floatdisf) F(pu_floatunsdidf) F(pu_fprintf) F(pu_iordi3)
F(pu_kprintf) F(pu_lshrdi3) F(pu_memcpy) F(pu_moddi3) F(pu_muldi3) F(pu_negdi2) F(pu_nop)
F(pu_printf) F(pu_qdivrem) F(pu_sprintf) F(pu_strcmp) F(pu_strcpy) F(pu_strlen) F(pu_subdi3)
F(pu_ucmpdi2) F(pu_udivdi3) F(pu_umoddi3) F(pu_vfprintf) F(pu_vkprintf) F(pu_vprintf) F(pu_vsprintf)
F(pu_xordi3)
#undef F

const struct elf_import pu_imports[] = {
    { "PPCAdd64", (void *)pu_Add64 },
    { "PPCAdd64p", (void *)pu_Add64p },
    { "PPCAddHead", (void *)pu_AddHead },
    { "PPCAddHeadSync", (void *)pu_AddHeadSync },
    { "PPCAddPortList", (void *)pu_AddPortList },
    { "PPCAddTail", (void *)pu_AddTail },
    { "PPCAddTailSync", (void *)pu_AddTailSync },
    { "PPCAllocMem", (void *)pu_AllocMem },
    { "PPCAllocPooled", (void *)pu_AllocPooled },
    { "PPCAllocSignal", (void *)pu_AllocSignal },
    { "PPCAllocVec", (void *)pu_AllocVec },
    { "PPCAllocVecPooled", (void *)pu_AllocVecPooled },
    { "PPCAnd64", (void *)pu_And64 },
    { "PPCAnd64p", (void *)pu_And64p },
    { "PPCAsl64", (void *)pu_Asl64 },
    { "PPCAsl64p", (void *)pu_Asl64p },
    { "PPCAsr64", (void *)pu_Asr64 },
    { "PPCAsr64p", (void *)pu_Asr64p },
    { "PPCAttemptSemaphore", (void *)pu_AttemptSemaphore },
    { "PPCAttemptSemaphoreByName", (void *)pu_AttemptSemaphoreByName },
    { "PPCAttemptSemaphoreShared", (void *)pu_AttemptSemaphoreShared },
    { "PPCCacheFlush", (void *)pu_CacheFlush },
    { "PPCCacheFlushAll", (void *)pu_CacheFlushAll },
    { "PPCCacheInvalid", (void *)pu_CacheInvalid },
    { "PPCCallM68k", (void *)pu_CallM68k },
    { "PPCCallOS", (void *)pu_CallOS },
    { "PPCClose", (void *)pu_Close },
    { "PPCCloseLibrary", (void *)pu_CloseLibrary },
    { "PPCCmp64", (void *)pu_Cmp64 },
    { "PPCCmp64p", (void *)pu_Cmp64p },
    { "PPCCoerceMethodA", (void *)pu_CoerceMethodA },
    { "PPCCreateMessage", (void *)pu_CreateMessage },
    { "PPCCreatePool", (void *)pu_CreatePool },
    { "PPCCreatePort", (void *)pu_CreatePort },
    { "PPCCreatePortList", (void *)pu_CreatePortList },
    { "PPCCreateSemaphore", (void *)pu_CreateSemaphore },
    { "PPCCreateTask", (void *)pu_CreateTaskPPC },
    { "PPCCreateTimerObject", (void *)pu_CreateTimerObject },
    { "PPCDeleteMessage", (void *)pu_DeleteMessage },
    { "PPCDeletePool", (void *)pu_DeletePool },
    { "PPCDeletePort", (void *)pu_DeletePort },
    { "PPCDeletePortList", (void *)pu_DeletePortList },
    { "PPCDeleteSemaphore", (void *)pu_DeleteSemaphore },
    { "PPCDeleteTimerObject", (void *)pu_DeleteTimerObject },
    { "PPCDivRem64", (void *)pu_DivRem64 },
    { "PPCDivRem64p", (void *)pu_DivRem64p },
    { "PPCDivs64", (void *)pu_Divs64 },
    { "PPCDivs64p", (void *)pu_Divs64p },
    { "PPCDivu64", (void *)pu_Divu64 },
    { "PPCDivu64p", (void *)pu_Divu64p },
    { "PPCDoMethodA", (void *)pu_DoMethodA },
    { "PPCDoSuperMethodA", (void *)pu_DoSuperMethodA },
    { "PPCEnqueue", (void *)pu_Enqueue },
    { "PPCEnqueueSync", (void *)pu_EnqueueSync },
    { "PPCFindName", (void *)pu_FindName },
    { "PPCFindNameSync", (void *)pu_FindNameSync },
    { "PPCFindTagItem", (void *)pu_FindTagItem },
    { "PPCFindTask", (void *)pu_FindTask },
    { "PPCFinishTask", (void *)pu_FinishTask },
    { "PPCfprintf", (void *)pu_fprintf },
    { "PPCFreeMem", (void *)pu_FreeMem },
    { "PPCFreePooled", (void *)pu_FreePooled },
    { "PPCFreeSignal", (void *)pu_FreeSignal },
    { "PPCFreeVec", (void *)pu_FreeVec },
    { "PPCFreeVecPooled", (void *)pu_FreeVecPooled },
    { "PPCGetAttr", (void *)pu_GetAttr },
    { "PPCGetLibSymbol", (void *)pu_GetLibSymbol },
    { "PPCGetMessage", (void *)pu_GetMessage },
    { "PPCGetMessageAttr", (void *)pu_GetMessageAttr },
    { "PPCGetObjectAttrs", (void *)pu_GetObjectAttrs },
    { "PPCGetPortListAttr", (void *)pu_GetPortListAttr },
    { "PPCGetTagData", (void *)pu_GetTagData },
    { "PPCGetTaskAttr", (void *)pu_GetTaskAttr },
    { "PPCGetTimerObject", (void *)pu_GetTimerObject },
    { "PPCHandleTimerJobs", (void *)pu_nop },
    { "PPCInput", (void *)pu_Input },
    { "PPCInsert", (void *)pu_Insert },
    { "PPCInsertSync", (void *)pu_InsertSync },
    { "PPCkprintf", (void *)pu_kprintf },
    { "PPCLoadObject", (void *)pu_LoadObject },
    { "PPCLoadObjectTagList", (void *)pu_LoadObjectTagList },
    { "PPCLockBus", (void *)pu_LockBus },
    { "PPCLsl64", (void *)pu_Lsl64 },
    { "PPCLsl64p", (void *)pu_Lsl64p },
    { "PPCLsr64", (void *)pu_Lsr64 },
    { "PPCLsr64p", (void *)pu_Lsr64p },
    { "PPCMods64", (void *)pu_Mods64 },
    { "PPCMods64p", (void *)pu_Mods64p },
    { "PPCModu64", (void *)pu_Modu64 },
    { "PPCModu64p", (void *)pu_Modu64p },
    { "PPCMuls64", (void *)pu_Muls64 },
    { "PPCMuls64p", (void *)pu_Muls64p },
    { "PPCMulu64", (void *)pu_Mulu64 },
    { "PPCMulu64p", (void *)pu_Mulu64p },
    { "PPCNeg64", (void *)pu_Neg64 },
    { "PPCNeg64p", (void *)pu_Neg64p },
    { "PPCNewList", (void *)pu_NewList },
    { "PPCNextTagItem", (void *)pu_NextTagItem },
    { "PPCObtainPort", (void *)pu_ObtainPort },
    { "PPCObtainSemaphore", (void *)pu_ObtainSemaphore },
    { "PPCObtainSemaphoreByName", (void *)pu_ObtainSemaphoreByName },
    { "PPCObtainSemaphoreShared", (void *)pu_ObtainSemaphoreShared },
    { "PPCOpen", (void *)pu_Open },
    { "PPCOpenLibrary", (void *)pu_OpenLibrary },
    { "PPCOr64", (void *)pu_Or64 },
    { "PPCOr64p", (void *)pu_Or64p },
    { "PPCOutput", (void *)pu_Output },
    { "PPCprintf", (void *)pu_printf },
    { "PPCRawDoFmt", (void *)pu_RawDoFmt },
    { "PPCRead", (void *)pu_Read },
    { "PPCReadByte", (void *)pu_ReadByte },
    { "PPCReadLong", (void *)pu_ReadLong },
    { "PPCReadWord", (void *)pu_ReadWord },
    { "PPCReleasePort", (void *)pu_ReleasePort },
    { "PPCReleaseSemaphore", (void *)pu_ReleaseSemaphore },
    { "PPCRemHead", (void *)pu_RemHead },
    { "PPCRemHeadSync", (void *)pu_RemHeadSync },
    { "PPCRemove", (void *)pu_Remove },
    { "PPCRemoveSync", (void *)pu_RemoveSync },
    { "PPCRemPortList", (void *)pu_RemPortList },
    { "PPCRemTail", (void *)pu_RemTail },
    { "PPCRemTailSync", (void *)pu_RemTailSync },
    { "PPCReplyMessage", (void *)pu_ReplyMessage },
    { "PPCRevision", (void *)pu_Revision },
    { "PPCSeek", (void *)pu_Seek },
    { "PPCSendMessage", (void *)pu_SendMessage },
    { "PPCSetPortListAttr", (void *)pu_SetPortListAttr },
    { "PPCSetSignal", (void *)pu_SetSignal },
    { "PPCSetTaskAttr", (void *)pu_SetTaskAttr },
    { "PPCSetTimerObject", (void *)pu_SetTimerObject },
    { "PPCSignal", (void *)pu_Signal },
    { "PPCsprintf", (void *)pu_sprintf },
    { "PPCSub64", (void *)pu_Sub64 },
    { "PPCSub64p", (void *)pu_Sub64p },
    { "PPCUnLoadObject", (void *)pu_UnLoadObject },
    { "PPCUnLockBus", (void *)pu_UnLockBus },
    { "PPCVersion", (void *)pu_Version },
    { "PPCvfprintf", (void *)pu_vfprintf },
    { "PPCvkprintf", (void *)pu_vkprintf },
    { "PPCvprintf", (void *)pu_vprintf },
    { "PPCvsprintf", (void *)pu_vsprintf },
    { "PPCWait", (void *)pu_Wait },
    { "PPCWaitPort", (void *)pu_WaitPort },
    { "PPCWaitPortList", (void *)pu_WaitPortList },
    { "PPCWrite", (void *)pu_Write },
    { "PPCWriteByte", (void *)pu_WriteByte },
    { "PPCWriteLong", (void *)pu_WriteLong },
    { "PPCWriteWord", (void *)pu_WriteWord },
    { "PPCXor64", (void *)pu_Xor64 },
    { "PPCXor64p", (void *)pu_Xor64p },
    { "memcpy", (void *)pu_memcpy },
    { "strcmp", (void *)pu_strcmp },
    { "strcpy", (void *)pu_strcpy },
    { "strlen", (void *)pu_strlen },
    { "__adddi3", (void *)pu_adddi3 },
    { "__anddi3", (void *)pu_anddi3 },
    { "__ashldi3", (void *)pu_ashldi3 },
    { "__ashrdi3", (void *)pu_ashrdi3 },
    { "__cmpdi2", (void *)pu_cmpdi2 },
    { "__divdi3", (void *)pu_divdi3 },
    { "__fixdfdi", (void *)pu_fixdfdi },
    { "__fixsfdi", (void *)pu_fixsfdi },
    { "__fixunsdfdi", (void *)pu_fixunsdfdi },
    { "__fixunssfdi", (void *)pu_fixunssfdi },
    { "__floatdidf", (void *)pu_floatdidf },
    { "__floatdisf", (void *)pu_floatdisf },
    { "__floatunsdidf", (void *)pu_floatunsdidf },
    { "__iordi3", (void *)pu_iordi3 },
    { "__lmulq", (void *)pu_Mulu64 },
    { "__lshldi3", (void *)pu_ashldi3 },
    { "__lshrdi3", (void *)pu_lshrdi3 },
    { "__moddi3", (void *)pu_moddi3 },
    { "__muldi3", (void *)pu_muldi3 },
    { "__negdi2", (void *)pu_negdi2 },
    { "__qdivrem", (void *)pu_qdivrem },
    { "__subdi3", (void *)pu_subdi3 },
    { "__ucmpdi2", (void *)pu_ucmpdi2 },
    { "__udivdi3", (void *)pu_udivdi3 },
    { "__umoddi3", (void *)pu_umoddi3 },
    { "__xordi3", (void *)pu_xordi3 },
    { NULL, NULL }
};
