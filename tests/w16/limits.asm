; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; A selector's limit as LSL reads it into a 16-bit register, as W1's probe
; read it: a limit past FFFFh shows its low word.
        .286
        name    limits

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT
        public  gmem_limit_

; WORD gmem_limit(WORD selector /* AX */): its limit, FFFFh when LSL fails.
gmem_limit_ proc near
        push    bx
        mov     bx, 0FFFFh
        lsl     bx, ax
        mov     ax, bx
        pop     bx
        ret
gmem_limit_ endp

_TEXT   ends
        end
