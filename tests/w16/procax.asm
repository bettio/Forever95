; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; The procedures W16PROC calls: each answers AX as its caller left it,
; which through a procedure instance (W16AXOF) or CallWindowProc (W16AXWP,
; shaped as a window procedure) is the program's DGROUP.
        .286
        name    procax

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT
        public  W16AXOF
        public  W16AXWP

W16AXOF proc far
        retf
W16AXOF endp

; A window procedure's shape, its four arguments' ten bytes popped.
W16AXWP proc far
        retf    10
W16AXWP endp

_TEXT   ends
        end
