; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; FALSE with junk in DX, as a dialog procedure's BOOL leaves it: W16DLG's
; procedure answers through it, so taking DX:AX would read "handled".
        .286
        name    dlgjunk

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT
        public  W16JUNKFALSE

W16JUNKFALSE proc far
        mov     dx, 94C8h
        xor     ax, ax
        retf
W16JUNKFALSE endp

_TEXT   ends
        end
