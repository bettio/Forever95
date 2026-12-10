; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; A selector's access rights and limit, as LAR and LSL read them; FFFFh when
; the selector cannot be read.
        .286
        name    rights

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT
        public  sel_rights_, sel_limit_, sel_code_

; WORD sel_rights(WORD selector /* AX */): the access byte.
sel_rights_ proc near
        push    bx
        mov     bx, 0FFFFh
        lar     bx, ax
        jnz     bad_rights
        mov     al, bh
        xor     ah, ah
        pop     bx
        ret
bad_rights:
        mov     ax, 0FFFFh
        pop     bx
        ret
sel_rights_ endp

; WORD sel_limit(WORD selector /* AX */).
sel_limit_ proc near
        push    bx
        mov     bx, 0FFFFh
        lsl     bx, ax
        mov     ax, bx
        pop     bx
        ret
sel_limit_ endp

; WORD sel_code(void): CS.
sel_code_ proc near
        mov     ax, cs
        ret
sel_code_ endp

_TEXT   ends
        end
