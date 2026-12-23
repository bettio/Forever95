; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; D3INFO's far call of an entry point that 0A00h or 2Fh 168Ah names: a 16:16
; address for a 16-bit client, 16:32 for a 32-bit one.
        .386
        name    d3infoa

DGROUP  group   _DATA
_DATA   segment word public use16 'DATA'
        public  info_where_
info_where_ dw  0, 0, 0
_DATA   ends

_TEXT   segment word public use16 'CODE'
        assume  cs:_TEXT, ds:DGROUP

        public  info_call_
; WORD info_call(WORD ax /* AX */, WORD wide /* DX */, WORD *carry /* BX */)
info_call_ proc near
        push    bp
        push    bx
        push    cx
        push    si
        push    di
        push    es
        push    ds
        movzx   eax, ax
        or      dx, dx
        jz      narrow
        call    fword ptr info_where_
        jmp     short back
narrow: call    dword ptr info_where_
back:   sbb     dx, dx
        neg     dx
        pop     ds
        pop     es
        pop     di
        pop     si
        pop     cx
        pop     bx
        mov     [bx], dx
        pop     bp
        ret
info_call_ endp

_TEXT   ends
        end
