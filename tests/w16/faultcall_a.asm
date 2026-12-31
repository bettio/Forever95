; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; The routine faultcall.c gives TOOLHELP: it notes the fourteen words it finds
; on the stack, DS and SS, then goes back to the program past the instruction
; that faulted, or leaves by faultcall.c's Throw.
        .286
        name    faultca

        extrn   GO_AWAY:far

DGROUP  group   _DATA
_DATA   segment word public 'DATA'
        extrn   _found:word
        extrn   _found_ds:word
        extrn   _found_ss:word
        extrn   _skip:word
        extrn   _calls:word
_DATA   ends

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT, ds:DGROUP
        public  W16FAULTROUTINE

W16FAULTROUTINE proc far
        push    bp
        mov     bp, sp
        pusha
        push    ds
        push    es
        mov     ax, ds
        mov     dx, ax
        mov     ax, DGROUP
        mov     ds, ax
        mov     _found_ds, dx
        mov     _found_ss, ss
        inc     _calls
        push    ds
        pop     es
        mov     di, offset DGROUP:_found
        lea     si, [bp+2]
        mov     cx, 14
        cld
        ; REP MOVSW out of SS.
        db      0F3h, 36h, 0A5h
        mov     ax, _skip
        or      ax, ax
        jz      gone
        ; The words from the return address on: IP, CS, AX, the number, a
        ; handle, then the fault's own IP, CS and FLAGS.
        add     word ptr [bp+12], ax
        pop     es
        pop     ds
        popa
        pop     bp
        add     sp, 4
        pop     ax
        add     sp, 4
        iret
gone:   call    GO_AWAY
W16FAULTROUTINE endp
_TEXT   ends
        end
