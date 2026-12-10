; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; The procedure W16PROC makes an instance of: it answers AX as its caller
; left it, which through a procedure instance is the program's DGROUP.
        .286
        name    procax

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT
        public  W16AXOF

W16AXOF proc far
        retf
W16AXOF endp

_TEXT   ends
        end
