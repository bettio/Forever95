; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; D3DOS's protected-mode handlers: the critical error's, which answers "fail",
; and the mouse's, which ends by a far return as wide as the client.
        .386
        name    d3dosa

_TEXT   segment word public use16 'CODE'
        assume  cs:_TEXT

        extrn   pm_record_:near

        public  c24_16_, c24_32_, mouse_16_, mouse_32_
c24_16_:
        push    24h
        call    pm_record_
        lea     esp, [esp+2]
        mov     al, 3
        iret
c24_32_:
        push    24h
        call    pm_record_
        lea     esp, [esp+2]
        mov     al, 3
        iretd
mouse_16_:
        push    33h
        call    pm_record_
        lea     esp, [esp+2]
        retf
mouse_32_:
        push    33h
        call    pm_record_
        lea     esp, [esp+2]
        db      66h
        retf

_TEXT   ends
        end
