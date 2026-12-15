; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; The fault demo's word in its code segment, written and read through CS.
        .286
        name    fdcs

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT

        public  fd_cs_write_, fd_cs_read_

scratch dw      0

; void fd_cs_write(WORD value /* AX */): the word written through CS.
fd_cs_write_ proc near
        mov     word ptr cs:scratch, ax
        ret
fd_cs_write_ endp

; WORD fd_cs_read(void): the word read through CS.
fd_cs_read_ proc near
        mov     ax, word ptr cs:scratch
        ret
fd_cs_read_ endp

_TEXT   ends
        end
