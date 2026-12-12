#!/usr/bin/env python3
"""Genera os4/vec68k.h (tabla de saltos 68k de ppc.library) a partir de ppc_lib.fd.

Cada LVO del .fd tiene una línea en IMPL con la llamada al núcleo, usando
los registros 68k tal como los define el .fd (D0..D7, A0..A6).
Lo que no está en IMPL (privadas, depurador) devuelve 0 y avisa.
"""
import re, sys

IMPL = {
 'PPCLoadObject':        'return (uint32)pu_LoadObject((const char *)A0);',
 'PPCUnLoadObject':      'pu_UnLoadObject((void *)A0); return 0;',
 'PPCRunObject':         'return pu_RunObject((void *)A0, (void *)A1);',
 'PPCAllocMem':          'return (uint32)pu_AllocMem(D0, D1);',
 'PPCFreeMem':           'pu_FreeMem((void *)A1, D0); return 0;',
 'PPCAllocVec':          'return (uint32)pu_AllocVec(D0, D1);',
 'PPCFreeVec':           'pu_FreeVec((void *)A1); return 0;',
 'PPCCreateTask':        'return (uint32)pu_CreateTask((void *)A0, (const struct pu_tagitem *)A1);',
 'PPCDeleteTask':        'return (uint32)pu_DeleteTask((void *)A0);',
 'PPCSignalTask':        'pu_SignalTask((void *)A0, D0); return 0;',
 'PPCFindTask':          'return (uint32)pu_FindTask((const char *)A0);',
 'PPCGetTaskAttrs':      'return pu_GetTaskAttrs((void *)A0, (const struct pu_tagitem *)A1);',
 'PPCGetAttrs':          'return pu_GetAttrs((const struct pu_tagitem *)A0);',
 'PPCFindTaskObject':    'return (uint32)pu_FindTaskObject((void *)A0);',
 'PPCReadLong':          'return pu_ReadLong((u32 *)A0);',
 'PPCWriteLong':         'pu_WriteLong((u32 *)A0, D0); return 0;',
 'PPCSetTaskAttrs':      'return pu_SetTaskAttrs((void *)A0, (const struct pu_tagitem *)A1);',
 'PPCGetObjectAttrs':    'return pu_GetObjectAttrs((void *)A0, (void *)A1, (const struct pu_tagitem *)A2);',
 'PPCWriteLongFlush':    'pu_WriteLongFlush((u32 *)A0, D0); return 0;',
 'PPCReadWord':          'return pu_ReadWord((u16 *)A0);',
 'PPCWriteWord':         'pu_WriteWord((u16 *)A0, D0); return 0;',
 'PPCReadByte':          'return pu_ReadByte((u8 *)A0);',
 'PPCWriteByte':         'pu_WriteByte((u8 *)A0, D0); return 0;',
 'PPCCreatePool':        'return (uint32)pu_CreatePool(D0, D1, D2);',
 'PPCDeletePool':        'return (uint32)pu_DeletePool((void *)A0);',
 'PPCAllocPooled':       'return (uint32)pu_AllocPooled((void *)A0, D0);',
 'PPCFreePooled':        'pu_FreePooled((void *)A0, (void *)A1, D0); return 0;',
 'PPCAllocVecPooled':    'return (uint32)pu_AllocVecPooled((void *)A0, D0);',
 'PPCFreeVecPooled':     'pu_FreeVecPooled((void *)A0, (void *)A1); return 0;',
 'PPCCreatePort':        'return (uint32)pu_CreatePort((const struct pu_tagitem *)A0);',
 'PPCDeletePort':        'return (uint32)pu_DeletePort((void *)A0);',
 'PPCObtainPort':        'return (uint32)pu_ObtainPort((const struct pu_tagitem *)A0);',
 'PPCReleasePort':       'return (uint32)pu_ReleasePort((void *)A0);',
 'PPCCreateMessage':     'return (uint32)pu_CreateMessage((void *)A0, D0);',
 'PPCDeleteMessage':     'pu_DeleteMessage((void *)A0); return 0;',
 'PPCGetMessageAttr':    'return pu_GetMessageAttr((void *)A0, D0);',
 'PPCGetMessage':        'return (uint32)pu_GetMessage((void *)A0);',
 'PPCReplyMessage':      'return (uint32)pu_ReplyMessage((void *)A0);',
 'PPCSendMessage':       'return (uint32)pu_SendMessage((void *)A0, (void *)A1, (void *)A2, D0, D1);',
 'PPCWaitPort':          'return (uint32)pu_WaitPort((void *)A0);',
 'PPCCacheClearE':       'pu_CacheClearE((void *)A0, D0, D1); return 0;',
 'PPCCacheInvalidE':     'pu_CacheInvalidE((void *)A0, D0, D1); return 0;',
 'PPCCacheTrashE':       'pu_CacheInvalidE((void *)A0, D0, D1); return 0;',
 'PPCCreatePortList':    'return (uint32)pu_CreatePortList((void **)A0, D0);',
 'PPCDeletePortList':    'pu_DeletePortList((void *)A0); return 0;',
 'PPCAddPortList':       'return (uint32)pu_AddPortList((void *)A0, (void *)A1);',
 'PPCRemPortList':       'pu_RemPortList((void *)A0, (void *)A1); return 0;',
 'PPCWaitPortList':      'return (uint32)pu_WaitPortList(pu_is_portlist((void *)A0) ? (void *)A0 : (void *)A1);',
 'PPCGetPortListAttr':   'return pu_GetPortListAttr((void *)A0, D0);',
 'PPCSetPortListAttr':   'pu_SetPortListAttr((void *)A0, D0, D1); return 0;',
 'PPCLoadObjectTagList': 'return (uint32)pu_LoadObjectTagList((const struct pu_tagitem *)A0);',
 'PPCSetAttrs':          'return pu_SetAttrs((const struct pu_tagitem *)A0);',
}

funcs = []
lvo = -30
for line in open(sys.argv[1]):
    line = line.strip()
    if not line or line.startswith('*') or line.startswith('##'):
        continue
    m = re.match(r'(\w+)\((.*?)\)\((.*?)\)', line)
    if m:
        funcs.append((lvo, m.group(1), m.group(3)))
        lvo -= 6

out = ['/* Generado por tools/genvec.py a partir de ppc_lib.fd: no editar a mano */', '']
for lvo, name, regs in funcs:
    body = IMPL.get(name)
    if body:
        out.append(f'/* LVO {lvo} ({regs}) */ static uint32 s68_{name}(uint32 *regs) {{ {body} }}')
    else:
        out.append(f'/* LVO {lvo} */ static uint32 s68_{name}(uint32 *regs) {{ (void)regs; unimpl("{name}", {lvo}); return 0; }}')
out.append('')
for lvo, name, regs in funcs:
    out.append(f'TRAP({name});')
out.append('')
out.append('static const uint32 vec68k[] = {')
out.append('    (uint32)&t_Open, (uint32)&t_Close, (uint32)&t_Expunge, (uint32)&t_Reserved,')
for lvo, name, regs in funcs:
    out.append(f'    (uint32)&t_{name},  /* {lvo} */')
out.append('    (uint32)-1')
out.append('};')
open(sys.argv[2], 'w').write('\n'.join(out) + '\n')
print(f'{len(funcs)} funciones, {sum(1 for f in funcs if f[1] in IMPL)} implementadas, última LVO {funcs[-1][0]}')
