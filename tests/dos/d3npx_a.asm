; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; D3NPX's division by zero, and the handlers of the interrupts that tell of it:
; INT 75h, the controller's for the coprocessor, and INT 2, which the BIOS's
; INT 75h goes on to. Each comes for real mode, for a 16-bit client and for a
; 32-bit one.
        .386
        .387
        name    d3npxa

CLEARS          equ 0004h
ON_TO_2         equ 0008h
WAITS           equ 0010h
TWICE           equ 0020h
WITH_CLI        equ 0040h
SHUT            equ 0080h
JUMPS           equ 0100h

COPROCESSOR     equ 0F0h
MASTER          equ 20h
SLAVE           equ 0A0h
SLAVE_MASK      equ 0A1h
LINE_13         equ 20h
END_IT          equ 20h

DGROUP  group   _DATA
_DATA   segment word public use16 'DATA'
        public  n_count_, n_during_, n_order_, n_found_, n_waited_, n_last_
n_how   dw      0
n_times dw      0
n_mask  db      0, 0
n_esp   dd      0
n_ss    dw      0
; All masked but the division by zero.
n_word  dw      037Bh
; How many came, and how many of them before the interrupts were let in again.
n_count_ dw     0
n_during_ dw    0
; '7' and '2', in the order they came.
n_order_ db     16 dup (0)
; The status that each found the first time: INT 75h's, INT 2's.
n_found_ dw     2 dup (0)
; What an instruction that waits read of it in INT 75h's, once the coprocessor was told to go on.
n_waited_ dw    0
; What the program is left with.
n_last_ dw      0
_DATA   ends

_TEXT   segment word public use16 'CODE'
        assume  cs:_TEXT, ds:DGROUP

        extrn   pm_ds_:word
        extrn   rm_ds_:word

; AL its letter, BX its place among those found.
came    proc    near
        push    si
        mov     si, n_count_
        cmp     si, 15
        jae     short came_enough
        mov     n_order_[si], al
        inc     n_count_
came_enough:
        cmp     n_found_[bx], 0FFFFh
        jne     short came_again
        fnstsw  n_found_[bx]
came_again:
        pop     si
        ret
came    endp

HANDLERS macro  mode, data, back
        local   no_wait, no_2, not_clear, not_jump, not_clear_2
        public  n_75_&mode&_
n_75_&mode&_:
        push    ds
        push    ax
        push    bx
        mov     ds, cs:data
        mov     al, '7'
        xor     bx, bx
        call    came
        xor     al, al
        out     COPROCESSOR, al
        mov     al, END_IT
        out     SLAVE, al
        out     MASTER, al
        test    n_how, WAITS
        jz      short no_wait
        fstsw   n_waited_
no_wait:
        test    n_how, ON_TO_2
        jz      short no_2
        int     2
no_2:
        test    n_how, CLEARS
        jz      short not_clear
        fnclex
not_clear:
        test    n_how, JUMPS
        jz      short not_jump
        lss     esp, fword ptr n_esp
        sti
        jmp     n_jumped
not_jump:
        pop     bx
        pop     ax
        pop     ds
        back
        public  n_02_&mode&_
n_02_&mode&_:
        push    ds
        push    ax
        push    bx
        mov     ds, cs:data
        mov     al, '2'
        mov     bx, 2
        call    came
        test    n_how, ON_TO_2
        jnz     short not_clear_2
        test    n_how, CLEARS
        jz      short not_clear_2
        fnclex
not_clear_2:
        pop     bx
        pop     ax
        pop     ds
        back
        endm

        HANDLERS real, rm_ds_, iret
        HANDLERS 16, pm_ds_, iret
        HANDLERS 32, pm_ds_, iretd

        public  n_try_
; void n_try(WORD how /* AX */)
n_try_  proc    near
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    bp
        mov     n_how, ax
        mov     n_ss, ss
        mov     n_esp, esp
        mov     n_times, 1
        test    ax, TWICE
        jz      short n_once
        inc     n_times
n_once:
        in      al, SLAVE_MASK
        mov     n_mask, al
        test    n_how, SHUT
        jz      short n_open
        or      al, LINE_13
        out     SLAVE_MASK, al
n_open:
        fninit
        fldcw   n_word
        test    n_how, WITH_CLI
        jz      short n_again
        cli
n_again:
        fld1
        fldz
        fdivp   st(1), st
        fwait
        nop
n_jumped:
        dec     n_times
        jnz     short n_again
        mov     ax, n_count_
        mov     n_during_, ax
        sti
        mov     al, n_mask
        out     SLAVE_MASK, al
        mov     cx, 1000
n_late:
        nop
        loop    n_late
        fnstsw  n_last_
        fninit
        pop     bp
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        ret
n_try_  endp

_TEXT   ends
        end
