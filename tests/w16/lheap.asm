; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; LocalAlloc in another segment's heap: the local heap calls work on DS.
        .286
        name    lheap

        extrn   LOCALALLOC:far

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT
        public  lmem_local_in_

; WORD lmem_local_in(WORD segment /* AX */, WORD flags /* DX */, WORD size /* BX */)
lmem_local_in_ proc near
        push    ds
        mov     ds, ax
        push    dx
        push    bx
        call    LOCALALLOC
        pop     ds
        ret
lmem_local_in_ endp

_TEXT   ends
        end
