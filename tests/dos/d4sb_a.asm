; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; D4SB's handlers for the card's interrupt, in real mode and for a DPMI client's two widths, and the
; wave they play. Each notes which half the mixer names, reads it away, does what the program asked
; for: the next block started, the half just played filled again, the card told that this is the
; last one; and ends the interrupt itself.
        .386
        name    d4sba

DGROUP  group   _DATA
_DATA   segment word public use16 'DATA'
        public  sb_count_, sb_halves_, sb_line_, sb_more_, sb_block_
        public  sb_refills_, sb_buffer_, sb_other_, sb_half_, sb_last_, sb_phase_, sb_step_
sb_count_ dw    0
sb_halves_ dw   0                       ; the mixer's register 82h, all of them together
sb_line_ dw     0                       ; the lines in service at the controller, the last time
sb_more_ dw     0                       ; how many blocks are still to be started
sb_block_ dw    0                       ; their samples less one
sb_refills_ dw  0                       ; how many halves are still to be filled again
sb_buffer_ dw   0                       ; the half that is next, and the other one
sb_other_ dw    0
sb_half_ dw     0                       ; a half's samples
sb_last_ dw     0                       ; the count at which the block under way is the last
sb_phase_ dd    0
sb_step_ dd     0
_DATA   ends

_TEXT   segment word public use16 'CODE'
        assume  cs:_TEXT, ds:DGROUP

        extrn   pm_ds_:word
        public  sb_real_, sb_16_, sb_32_, sb_seg_, sb_fill_
sb_seg_ dw      0

; CX of the wave's samples at DS:DI: tools/sound_check.py's triangle, as unsigned bytes.
sb_fill_:
        push    eax
        push    edx
        mov     eax, sb_phase_
sample: mov     edx, eax
        shr     edx, 16
        cmp     dx, 8000h
        jb      short rising
        not     dx
rising: sub     dx, 4000h
        sar     dx, 8
        add     dl, 80h
        mov     [di], dl
        inc     di
        add     eax, sb_step_
        dec     cx
        jnz     short sample
        mov     sb_phase_, eax
        pop     edx
        pop     eax
        ret

; One byte for the signal processor, once it takes it.
TELL    macro   value
        local   busy
        mov     dx, 22Ch
busy:   in      al, dx
        test    al, 80h
        jnz     short busy
        mov     al, value
        out     dx, al
        endm

SERVE   macro   where
        local   words, read, filled, started, told
        push    ds
        push    ax
        push    cx
        push    dx
        push    di
        mov     ds, cs:where
        inc     sb_count_
        mov     al, 0Bh
        out     20h, al
        in      al, 20h
        mov     byte ptr sb_line_, al
        mov     al, 0Ah
        out     20h, al
        mov     dx, 224h
        mov     al, 82h
        out     dx, al
        inc     dx
        in      al, dx
        and     al, 7
        or      byte ptr sb_halves_, al
        test    al, 2
        jnz     short words
        mov     dx, 22Eh
        jmp     short read
words:  mov     dx, 22Fh
read:   in      al, dx
        cmp     sb_refills_, 0
        je      short filled
        dec     sb_refills_
        mov     di, sb_buffer_
        xchg    di, sb_other_
        mov     sb_buffer_, di
        mov     di, sb_other_
        mov     cx, sb_half_
        call    sb_fill_
filled: cmp     sb_more_, 0
        je      short started
        dec     sb_more_
        TELL    14h
        TELL    <byte ptr sb_block_>
        TELL    <byte ptr sb_block_ + 1>
started:
        mov     ax, sb_count_
        cmp     ax, sb_last_
        jne     short told
        TELL    0DAh
told:   mov     al, 20h
        out     20h, al
        pop     di
        pop     dx
        pop     cx
        pop     ax
        pop     ds
        endm

sb_real_:
        SERVE   sb_seg_
        iret
sb_16_:
        SERVE   pm_ds_
        iret
sb_32_:
        SERVE   pm_ds_
        iretd

_TEXT   ends
        end
