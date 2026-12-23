; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; D3XMS's far call of the XMS driver with 32-bit registers: XMS 3.00's calls
; above 64 MB take and answer whole ones. Real mode alone.
        .386
        name    d3xmsa

DGROUP  group   _DATA
_DATA   segment word public use16 'DATA'
        public  xms_where_
xms_where_ dd   0
_DATA   ends

_TEXT   segment word public use16 'CODE'
        assume  cs:_TEXT, ds:DGROUP

        public  xms_all_
; void xms_all(XmsRegs *regs /* AX */): eax, ebx, ecx, edx, esi, in and out
xms_all_ proc   near
        push    bp
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    es
        push    ds
        push    ax
        mov     di, ax
        mov     eax, [di]
        mov     ebx, [di+4]
        mov     ecx, [di+8]
        mov     edx, [di+12]
        mov     esi, [di+16]
        call    dword ptr xms_where_
        pop     di
        pop     ds
        mov     [di], eax
        mov     [di+4], ebx
        mov     [di+8], ecx
        mov     [di+12], edx
        mov     [di+16], esi
        pop     es
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     bp
        ret
xms_all_ endp

_TEXT   ends
        end
