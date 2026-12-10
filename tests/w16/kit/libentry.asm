; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; A 16-bit DLL's entry, as the Windows 3.1 SDK documents it: KERNEL enters it
; with DI the instance, DS the DLL's data segment, CX its local heap's size and
; ES:SI the command line; it makes the heap with LocalInit, then calls the
; library's w16_lib_main(hInstance), whose answer, 0 to refuse, is AX.
        .286
        name    libentry

        extrn   LOCALINIT:far
        extrn   w16_lib_main_:near

BEGDATA segment para public 'BEGDATA'
        dw      8 dup (0)               ; the instance data Windows keeps at DGROUP:0
BEGDATA ends
_DATA   segment word public 'DATA'
_DATA   ends
CONST   segment word public 'DATA'
CONST   ends
CONST2  segment word public 'DATA'
CONST2  ends
_BSS    segment word public 'BSS'
_BSS    ends

DGROUP  group   BEGDATA, _DATA, CONST, CONST2, _BSS

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT, ds:DGROUP
        public  w16libentry
w16libentry proc far
        push    di
        jcxz    made
        push    ds
        xor     ax, ax
        push    ax
        push    cx
        call    LOCALINIT
        test    ax, ax
        jz      refused
made:
        pop     ax
        call    w16_lib_main_
        ret
refused:
        pop     di
        xor     ax, ax
        ret
w16libentry endp
_TEXT   ends
        end     w16libentry
