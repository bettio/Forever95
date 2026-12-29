; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; POPF's functions (popf.c). Each turns the interrupts off right behind a
; PUSHF, and the flags leave the stack each in its own way.
        .386
        name    popfa

_TEXT   segment word public use16 'CODE'
        assume  cs:_TEXT

        public  plain_, popped_, put_back_, inner_, seen_, through_dos_, far_away_, count_, big_

plain_  proc    near
        pushf
        cli
        nop
        popf
        ret
plain_  endp

popped_ proc    near
        pushf
        cli
        pop     ax
        ret
popped_ endp

put_back_ proc  near
        pushf
        cli
        pop     ax
        push    ax
        popf
        ret
put_back_ endp

; AL: the virtual flag behind the POPF of a second pair inside the first.
inner_  proc    near
        pushf
        cli
        pushf
        cli
        popf
        mov     ax, 0902h
        int     31h
        popf
        ret
inner_  endp

; AX: the flags as a PUSHF inside shows them.
seen_   proc    near
        pushf
        cli
        pushf
        pop     ax
        popf
        ret
seen_   endp

through_dos_ proc near
        push    bx
        push    cx
        pushf
        cli
        mov     ax, 3000h
        int     21h
        popf
        pop     cx
        pop     bx
        ret
through_dos_ endp

far_away_ proc  near
        push    cx
        pushf
        cli
        mov     cx, 300
on_its_way:
        loop    on_its_way
        popf
        pop     cx
        ret
far_away_ endp

; AX: the timer's count, as programs for plain DOS read it.
count_  proc    near
        pushf
        cli
        mov     al, 0
        out     43h, al
        in      al, 40h
        mov     ah, al
        in      al, 40h
        xchg    al, ah
        popf
        ret
count_  endp

; The same bytes are 32-bit instructions where they run in a Big segment.
big_    proc    far
        pushf
        cli
        nop
        popf
        retf
big_    endp

        public  call_big_
; void call_big(const DWORD *address /* BX */): 16:32, the return address as wide.
call_big_ proc  near
        call    fword ptr [bx]
        ret
call_big_ endp

_TEXT   ends
        end
