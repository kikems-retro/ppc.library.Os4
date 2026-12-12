/* Generado por tools/genvec.py a partir de ppc_lib.fd: no editar a mano */

/* LVO -30 (a0) */ static uint32 s68_PPCLoadObject(uint32 *regs) { return (uint32)pu_LoadObject((const char *)A0); }
/* LVO -36 (a0) */ static uint32 s68_PPCUnLoadObject(uint32 *regs) { pu_UnLoadObject((void *)A0); return 0; }
/* LVO -42 (a0/a1) */ static uint32 s68_PPCRunObject(uint32 *regs) { return pu_RunObject((void *)A0, (void *)A1); }
/* LVO -48 (d0/d1) */ static uint32 s68_PPCAllocMem(uint32 *regs) { return (uint32)pu_AllocMem(D0, D1); }
/* LVO -54 (a1,d0) */ static uint32 s68_PPCFreeMem(uint32 *regs) { pu_FreeMem((void *)A1, D0); return 0; }
/* LVO -60 (d0/d1) */ static uint32 s68_PPCAllocVec(uint32 *regs) { return (uint32)pu_AllocVec(D0, D1); }
/* LVO -66 (a1) */ static uint32 s68_PPCFreeVec(uint32 *regs) { pu_FreeVec((void *)A1); return 0; }
/* LVO -72 */ static uint32 s68_PPCPrivate0(uint32 *regs) { (void)regs; unimpl("PPCPrivate0", -72); return 0; }
/* LVO -78 */ static uint32 s68_PPCPrivate0a(uint32 *regs) { (void)regs; unimpl("PPCPrivate0a", -78); return 0; }
/* LVO -84 (a0/a1) */ static uint32 s68_PPCCreateTask(uint32 *regs) { return (uint32)pu_CreateTask((void *)A0, (const struct pu_tagitem *)A1); }
/* LVO -90 (a0) */ static uint32 s68_PPCDeleteTask(uint32 *regs) { return (uint32)pu_DeleteTask((void *)A0); }
/* LVO -96 (a0,d0) */ static uint32 s68_PPCSignalTask(uint32 *regs) { pu_SignalTask((void *)A0, D0); return 0; }
/* LVO -102 (a0) */ static uint32 s68_PPCFindTask(uint32 *regs) { return (uint32)pu_FindTask((const char *)A0); }
/* LVO -108 */ static uint32 s68_PPCPrivate1(uint32 *regs) { (void)regs; unimpl("PPCPrivate1", -108); return 0; }
/* LVO -114 */ static uint32 s68_PPCRunKernelObject(uint32 *regs) { (void)regs; unimpl("PPCRunKernelObject", -114); return 0; }
/* LVO -120 */ static uint32 s68_PPCPrivate2(uint32 *regs) { (void)regs; unimpl("PPCPrivate2", -120); return 0; }
/* LVO -126 */ static uint32 s68_PPCPrivate3(uint32 *regs) { (void)regs; unimpl("PPCPrivate3", -126); return 0; }
/* LVO -132 (a0/a1) */ static uint32 s68_PPCGetTaskAttrs(uint32 *regs) { return pu_GetTaskAttrs((void *)A0, (const struct pu_tagitem *)A1); }
/* LVO -138 (a0) */ static uint32 s68_PPCGetAttrs(uint32 *regs) { return pu_GetAttrs((const struct pu_tagitem *)A0); }
/* LVO -144 (a0) */ static uint32 s68_PPCFindTaskObject(uint32 *regs) { return (uint32)pu_FindTaskObject((void *)A0); }
/* LVO -150 */ static uint32 s68_PPCRunKernelObjectFPU(uint32 *regs) { (void)regs; unimpl("PPCRunKernelObjectFPU", -150); return 0; }
/* LVO -156 (a0) */ static uint32 s68_PPCReadLong(uint32 *regs) { return pu_ReadLong((u32 *)A0); }
/* LVO -162 (a0,d0) */ static uint32 s68_PPCWriteLong(uint32 *regs) { pu_WriteLong((u32 *)A0, D0); return 0; }
/* LVO -168 */ static uint32 s68_PPCPrivate4(uint32 *regs) { (void)regs; unimpl("PPCPrivate4", -168); return 0; }
/* LVO -174 */ static uint32 s68_PPCPrivate5(uint32 *regs) { (void)regs; unimpl("PPCPrivate5", -174); return 0; }
/* LVO -180 */ static uint32 s68_PPCStartTask(uint32 *regs) { (void)regs; unimpl("PPCStartTask", -180); return 0; }
/* LVO -186 */ static uint32 s68_PPCStopTask(uint32 *regs) { (void)regs; unimpl("PPCStopTask", -186); return 0; }
/* LVO -192 (a0/a1) */ static uint32 s68_PPCSetTaskAttrs(uint32 *regs) { return pu_SetTaskAttrs((void *)A0, (const struct pu_tagitem *)A1); }
/* LVO -198 (a0/a1/a2) */ static uint32 s68_PPCGetObjectAttrs(uint32 *regs) { return pu_GetObjectAttrs((void *)A0, (void *)A1, (const struct pu_tagitem *)A2); }
/* LVO -204 (a0,d0) */ static uint32 s68_PPCWriteLongFlush(uint32 *regs) { pu_WriteLongFlush((u32 *)A0, D0); return 0; }
/* LVO -210 (a0) */ static uint32 s68_PPCReadWord(uint32 *regs) { return pu_ReadWord((u16 *)A0); }
/* LVO -216 (a0,d0) */ static uint32 s68_PPCWriteWord(uint32 *regs) { pu_WriteWord((u16 *)A0, D0); return 0; }
/* LVO -222 (a0) */ static uint32 s68_PPCReadByte(uint32 *regs) { return pu_ReadByte((u8 *)A0); }
/* LVO -228 (a0,d0) */ static uint32 s68_PPCWriteByte(uint32 *regs) { pu_WriteByte((u8 *)A0, D0); return 0; }
/* LVO -234 (d0/d1/d2) */ static uint32 s68_PPCCreatePool(uint32 *regs) { return (uint32)pu_CreatePool(D0, D1, D2); }
/* LVO -240 (a0) */ static uint32 s68_PPCDeletePool(uint32 *regs) { return (uint32)pu_DeletePool((void *)A0); }
/* LVO -246 (a0,d0) */ static uint32 s68_PPCAllocPooled(uint32 *regs) { return (uint32)pu_AllocPooled((void *)A0, D0); }
/* LVO -252 (a0/a1,d0) */ static uint32 s68_PPCFreePooled(uint32 *regs) { pu_FreePooled((void *)A0, (void *)A1, D0); return 0; }
/* LVO -258 (a0,d0) */ static uint32 s68_PPCAllocVecPooled(uint32 *regs) { return (uint32)pu_AllocVecPooled((void *)A0, D0); }
/* LVO -264 (a0/a1) */ static uint32 s68_PPCFreeVecPooled(uint32 *regs) { pu_FreeVecPooled((void *)A0, (void *)A1); return 0; }
/* LVO -270 (a0) */ static uint32 s68_PPCCreatePort(uint32 *regs) { return (uint32)pu_CreatePort((const struct pu_tagitem *)A0); }
/* LVO -276 (a0) */ static uint32 s68_PPCDeletePort(uint32 *regs) { return (uint32)pu_DeletePort((void *)A0); }
/* LVO -282 (a0) */ static uint32 s68_PPCObtainPort(uint32 *regs) { return (uint32)pu_ObtainPort((const struct pu_tagitem *)A0); }
/* LVO -288 (a0) */ static uint32 s68_PPCReleasePort(uint32 *regs) { return (uint32)pu_ReleasePort((void *)A0); }
/* LVO -294 (a0,d0) */ static uint32 s68_PPCCreateMessage(uint32 *regs) { return (uint32)pu_CreateMessage((void *)A0, D0); }
/* LVO -300 (a0) */ static uint32 s68_PPCDeleteMessage(uint32 *regs) { pu_DeleteMessage((void *)A0); return 0; }
/* LVO -306 (a0,d0) */ static uint32 s68_PPCGetMessageAttr(uint32 *regs) { return pu_GetMessageAttr((void *)A0, D0); }
/* LVO -312 (a0) */ static uint32 s68_PPCGetMessage(uint32 *regs) { return (uint32)pu_GetMessage((void *)A0); }
/* LVO -318 */ static uint32 s68_PPCPrivate6(uint32 *regs) { (void)regs; unimpl("PPCPrivate6", -318); return 0; }
/* LVO -324 (a0) */ static uint32 s68_PPCReplyMessage(uint32 *regs) { return (uint32)pu_ReplyMessage((void *)A0); }
/* LVO -330 (a0/a1/a2,d0/d1) */ static uint32 s68_PPCSendMessage(uint32 *regs) { return (uint32)pu_SendMessage((void *)A0, (void *)A1, (void *)A2, D0, D1); }
/* LVO -336 (a0) */ static uint32 s68_PPCWaitPort(uint32 *regs) { return (uint32)pu_WaitPort((void *)A0); }
/* LVO -342 (a0,d0/d1) */ static uint32 s68_PPCCacheClearE(uint32 *regs) { pu_CacheClearE((void *)A0, D0, D1); return 0; }
/* LVO -348 (a0,d0/d1) */ static uint32 s68_PPCCacheInvalidE(uint32 *regs) { pu_CacheInvalidE((void *)A0, D0, D1); return 0; }
/* LVO -354 */ static uint32 s68_PPCPrivate7(uint32 *regs) { (void)regs; unimpl("PPCPrivate7", -354); return 0; }
/* LVO -360 */ static uint32 s68_PPCPrivate8(uint32 *regs) { (void)regs; unimpl("PPCPrivate8", -360); return 0; }
/* LVO -366 (a0,d0) */ static uint32 s68_PPCCreatePortList(uint32 *regs) { return (uint32)pu_CreatePortList((void **)A0, D0); }
/* LVO -372 (a0) */ static uint32 s68_PPCDeletePortList(uint32 *regs) { pu_DeletePortList((void *)A0); return 0; }
/* LVO -378 (a0/a1) */ static uint32 s68_PPCAddPortList(uint32 *regs) { return (uint32)pu_AddPortList((void *)A0, (void *)A1); }
/* LVO -384 (a0/a1) */ static uint32 s68_PPCRemPortList(uint32 *regs) { pu_RemPortList((void *)A0, (void *)A1); return 0; }
/* LVO -390 (a1) */ static uint32 s68_PPCWaitPortList(uint32 *regs) { return (uint32)pu_WaitPortList(pu_is_portlist((void *)A0) ? (void *)A0 : (void *)A1); }
/* LVO -396 (a0,d0) */ static uint32 s68_PPCGetPortListAttr(uint32 *regs) { return pu_GetPortListAttr((void *)A0, D0); }
/* LVO -402 (a0,d0) */ static uint32 s68_PPCSetPortListAttr(uint32 *regs) { pu_SetPortListAttr((void *)A0, D0, D1); return 0; }
/* LVO -408 (a0) */ static uint32 s68_PPCLoadObjectTagList(uint32 *regs) { return (uint32)pu_LoadObjectTagList((const struct pu_tagitem *)A0); }
/* LVO -414 (a0) */ static uint32 s68_PPCSetAttrs(uint32 *regs) { return pu_SetAttrs((const struct pu_tagitem *)A0); }
/* LVO -420 */ static uint32 s68_PPCPrivate9(uint32 *regs) { (void)regs; unimpl("PPCPrivate9", -420); return 0; }
/* LVO -426 */ static uint32 s68_PPCPrivate10(uint32 *regs) { (void)regs; unimpl("PPCPrivate10", -426); return 0; }
/* LVO -432 (a0,d0/d1) */ static uint32 s68_PPCCacheTrashE(uint32 *regs) { pu_CacheInvalidE((void *)A0, D0, D1); return 0; }
/* LVO -438 */ static uint32 s68_PPCPrivate11(uint32 *regs) { (void)regs; unimpl("PPCPrivate11", -438); return 0; }
/* LVO -444 */ static uint32 s68_PPCPrivate12(uint32 *regs) { (void)regs; unimpl("PPCPrivate12", -444); return 0; }
/* LVO -450 */ static uint32 s68_PPCPrivate13(uint32 *regs) { (void)regs; unimpl("PPCPrivate13", -450); return 0; }
/* LVO -456 */ static uint32 s68_PPCPrivate14(uint32 *regs) { (void)regs; unimpl("PPCPrivate14", -456); return 0; }

TRAP(PPCLoadObject);
TRAP(PPCUnLoadObject);
TRAP(PPCRunObject);
TRAP(PPCAllocMem);
TRAP(PPCFreeMem);
TRAP(PPCAllocVec);
TRAP(PPCFreeVec);
TRAP(PPCPrivate0);
TRAP(PPCPrivate0a);
TRAP(PPCCreateTask);
TRAP(PPCDeleteTask);
TRAP(PPCSignalTask);
TRAP(PPCFindTask);
TRAP(PPCPrivate1);
TRAP(PPCRunKernelObject);
TRAP(PPCPrivate2);
TRAP(PPCPrivate3);
TRAP(PPCGetTaskAttrs);
TRAP(PPCGetAttrs);
TRAP(PPCFindTaskObject);
TRAP(PPCRunKernelObjectFPU);
TRAP(PPCReadLong);
TRAP(PPCWriteLong);
TRAP(PPCPrivate4);
TRAP(PPCPrivate5);
TRAP(PPCStartTask);
TRAP(PPCStopTask);
TRAP(PPCSetTaskAttrs);
TRAP(PPCGetObjectAttrs);
TRAP(PPCWriteLongFlush);
TRAP(PPCReadWord);
TRAP(PPCWriteWord);
TRAP(PPCReadByte);
TRAP(PPCWriteByte);
TRAP(PPCCreatePool);
TRAP(PPCDeletePool);
TRAP(PPCAllocPooled);
TRAP(PPCFreePooled);
TRAP(PPCAllocVecPooled);
TRAP(PPCFreeVecPooled);
TRAP(PPCCreatePort);
TRAP(PPCDeletePort);
TRAP(PPCObtainPort);
TRAP(PPCReleasePort);
TRAP(PPCCreateMessage);
TRAP(PPCDeleteMessage);
TRAP(PPCGetMessageAttr);
TRAP(PPCGetMessage);
TRAP(PPCPrivate6);
TRAP(PPCReplyMessage);
TRAP(PPCSendMessage);
TRAP(PPCWaitPort);
TRAP(PPCCacheClearE);
TRAP(PPCCacheInvalidE);
TRAP(PPCPrivate7);
TRAP(PPCPrivate8);
TRAP(PPCCreatePortList);
TRAP(PPCDeletePortList);
TRAP(PPCAddPortList);
TRAP(PPCRemPortList);
TRAP(PPCWaitPortList);
TRAP(PPCGetPortListAttr);
TRAP(PPCSetPortListAttr);
TRAP(PPCLoadObjectTagList);
TRAP(PPCSetAttrs);
TRAP(PPCPrivate9);
TRAP(PPCPrivate10);
TRAP(PPCCacheTrashE);
TRAP(PPCPrivate11);
TRAP(PPCPrivate12);
TRAP(PPCPrivate13);
TRAP(PPCPrivate14);

static const uint32 vec68k[] = {
    (uint32)&t_Open, (uint32)&t_Close, (uint32)&t_Expunge, (uint32)&t_Reserved,
    (uint32)&t_PPCLoadObject,  /* -30 */
    (uint32)&t_PPCUnLoadObject,  /* -36 */
    (uint32)&t_PPCRunObject,  /* -42 */
    (uint32)&t_PPCAllocMem,  /* -48 */
    (uint32)&t_PPCFreeMem,  /* -54 */
    (uint32)&t_PPCAllocVec,  /* -60 */
    (uint32)&t_PPCFreeVec,  /* -66 */
    (uint32)&t_PPCPrivate0,  /* -72 */
    (uint32)&t_PPCPrivate0a,  /* -78 */
    (uint32)&t_PPCCreateTask,  /* -84 */
    (uint32)&t_PPCDeleteTask,  /* -90 */
    (uint32)&t_PPCSignalTask,  /* -96 */
    (uint32)&t_PPCFindTask,  /* -102 */
    (uint32)&t_PPCPrivate1,  /* -108 */
    (uint32)&t_PPCRunKernelObject,  /* -114 */
    (uint32)&t_PPCPrivate2,  /* -120 */
    (uint32)&t_PPCPrivate3,  /* -126 */
    (uint32)&t_PPCGetTaskAttrs,  /* -132 */
    (uint32)&t_PPCGetAttrs,  /* -138 */
    (uint32)&t_PPCFindTaskObject,  /* -144 */
    (uint32)&t_PPCRunKernelObjectFPU,  /* -150 */
    (uint32)&t_PPCReadLong,  /* -156 */
    (uint32)&t_PPCWriteLong,  /* -162 */
    (uint32)&t_PPCPrivate4,  /* -168 */
    (uint32)&t_PPCPrivate5,  /* -174 */
    (uint32)&t_PPCStartTask,  /* -180 */
    (uint32)&t_PPCStopTask,  /* -186 */
    (uint32)&t_PPCSetTaskAttrs,  /* -192 */
    (uint32)&t_PPCGetObjectAttrs,  /* -198 */
    (uint32)&t_PPCWriteLongFlush,  /* -204 */
    (uint32)&t_PPCReadWord,  /* -210 */
    (uint32)&t_PPCWriteWord,  /* -216 */
    (uint32)&t_PPCReadByte,  /* -222 */
    (uint32)&t_PPCWriteByte,  /* -228 */
    (uint32)&t_PPCCreatePool,  /* -234 */
    (uint32)&t_PPCDeletePool,  /* -240 */
    (uint32)&t_PPCAllocPooled,  /* -246 */
    (uint32)&t_PPCFreePooled,  /* -252 */
    (uint32)&t_PPCAllocVecPooled,  /* -258 */
    (uint32)&t_PPCFreeVecPooled,  /* -264 */
    (uint32)&t_PPCCreatePort,  /* -270 */
    (uint32)&t_PPCDeletePort,  /* -276 */
    (uint32)&t_PPCObtainPort,  /* -282 */
    (uint32)&t_PPCReleasePort,  /* -288 */
    (uint32)&t_PPCCreateMessage,  /* -294 */
    (uint32)&t_PPCDeleteMessage,  /* -300 */
    (uint32)&t_PPCGetMessageAttr,  /* -306 */
    (uint32)&t_PPCGetMessage,  /* -312 */
    (uint32)&t_PPCPrivate6,  /* -318 */
    (uint32)&t_PPCReplyMessage,  /* -324 */
    (uint32)&t_PPCSendMessage,  /* -330 */
    (uint32)&t_PPCWaitPort,  /* -336 */
    (uint32)&t_PPCCacheClearE,  /* -342 */
    (uint32)&t_PPCCacheInvalidE,  /* -348 */
    (uint32)&t_PPCPrivate7,  /* -354 */
    (uint32)&t_PPCPrivate8,  /* -360 */
    (uint32)&t_PPCCreatePortList,  /* -366 */
    (uint32)&t_PPCDeletePortList,  /* -372 */
    (uint32)&t_PPCAddPortList,  /* -378 */
    (uint32)&t_PPCRemPortList,  /* -384 */
    (uint32)&t_PPCWaitPortList,  /* -390 */
    (uint32)&t_PPCGetPortListAttr,  /* -396 */
    (uint32)&t_PPCSetPortListAttr,  /* -402 */
    (uint32)&t_PPCLoadObjectTagList,  /* -408 */
    (uint32)&t_PPCSetAttrs,  /* -414 */
    (uint32)&t_PPCPrivate9,  /* -420 */
    (uint32)&t_PPCPrivate10,  /* -426 */
    (uint32)&t_PPCCacheTrashE,  /* -432 */
    (uint32)&t_PPCPrivate11,  /* -438 */
    (uint32)&t_PPCPrivate12,  /* -444 */
    (uint32)&t_PPCPrivate13,  /* -450 */
    (uint32)&t_PPCPrivate14,  /* -456 */
    (uint32)-1
};
