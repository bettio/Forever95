; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; D3TMR's INT 8 handlers: each counts, and ends the interrupt itself.
        .386
        name    d3tmra

DGROUP  group   _DATA
_DATA   segment word public use16 'DATA'
        public  t_count_, t_divisor_, t_passed_
t_count_ dd     0
t_divisor_ dw   0                       ; the timer's count, for t_pass_
t_passed_ dw    0                       ; the calls t_pass_ passed on
gathered dw     0
_DATA   ends

_TEXT   segment word public use16 'CODE'
        assume  cs:_TEXT, ds:DGROUP

        extrn   pm_ds_:word
        public  t_real_, t_16_, t_32_, t_pass_, t_seg_, t_old_
t_seg_  dw      0
t_old_  dd      0

COUNTS  macro   where
        push    ds
        push    ax
        mov     ds, cs:where
        inc     t_count_
        mov     al, 20h
        out     20h, al
        pop     ax
        pop     ds
        endm

t_real_:
        COUNTS  t_seg_
        iret
t_16_:
        COUNTS  pm_ds_
        iret
t_32_:
        COUNTS  pm_ds_
        iretd

; What programs with a fast timer do for the clock: the counts added up in 16 bits, and the
; handler before this one called, which ends the interrupt then, whenever they go past 65536.
t_pass_:
        push    ds
        push    ax
        mov     ds, cs:t_seg_
        inc     t_count_
        mov     ax, t_divisor_
        add     gathered, ax
        jc      passes
        mov     al, 20h
        out     20h, al
        pop     ax
        pop     ds
        iret
passes:
        inc     t_passed_
        pop     ax
        pop     ds
        jmp     dword ptr cs:t_old_

_TEXT   ends
        end
