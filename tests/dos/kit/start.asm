; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; The startup of the DOS test programs built as MZ files, which link no C
; runtime. It keeps the registers DOS passed, the 32-bit halves too, before
; anything changes them; moves to a stack in DGROUP, which the small model's
; C needs (SS = DS), since the loader set SS to the stack segment's own frame;
; gives back the memory past that stack with 4Ah, as a C runtime does,
; keeping the answer; clears BSS; records ^C and critical errors instead of
; ending; runs dos_main; puts back every vector the program hooked; and ends
; with dos_main's answer through 4Ch.
        .8086
        name    start

        extrn   dos_main_:near
        extrn   dos_kit_start_:near
        extrn   dos_unhook_all_:near
        extrn   _edata:byte
        extrn   _end:byte

_TEXT   segment word public 'CODE'
_TEXT   ends
_DATA   segment word public 'DATA'
        public  dos_entry_, dos_entry_high_, dos_entry_top_, dos_shrink_
dos_entry_      dw  13 dup (0)          ; ax bx cx dx si di bp sp ds es ss cs flags
dos_entry_high_ dw  8 dup (0)           ; the high words of eax..esp
dos_entry_top_  dw  0                   ; the word at SS:SP
dos_shrink_     dw  3 dup (0)           ; 4Ah's ax, bx, carry
_DATA   ends
CONST   segment word public 'DATA'
CONST   ends
CONST2  segment word public 'DATA'
CONST2  ends
_BSS    segment word public 'BSS'
_BSS    ends
STACK   segment para stack 'STACK'
        db      4096 dup (?)
stack_top label word
STACK   ends

DGROUP  group   _DATA, CONST, CONST2, _BSS, STACK

ENTRY_WORDS     equ     13 + 8 + 1

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT, ds:DGROUP

; The registers as DOS passed them, kept here until DGROUP is reachable:
; ax bx cx dx si di bp sp ds es ss cs flags, the eight high words, the word at SS:SP.
entry_save      dw      ENTRY_WORDS dup (0)

start:
        mov     word ptr cs:entry_save+0, ax
        mov     word ptr cs:entry_save+2, bx
        mov     word ptr cs:entry_save+4, cx
        mov     word ptr cs:entry_save+6, dx
        mov     word ptr cs:entry_save+8, si
        mov     word ptr cs:entry_save+10, di
        mov     word ptr cs:entry_save+12, bp
        mov     word ptr cs:entry_save+14, sp
        mov     word ptr cs:entry_save+16, ds
        mov     word ptr cs:entry_save+18, es
        mov     word ptr cs:entry_save+20, ss
        mov     word ptr cs:entry_save+22, cs
        mov     bp, sp
        mov     ax, word ptr [bp]       ; BP addresses SS: the word at SS:SP
        mov     word ptr cs:entry_save+42, ax
        ; The flags before any instruction that changes them.
        pushf
        pop     ax
        mov     word ptr cs:entry_save+24, ax
        .386
        ; Each high half by a rotation in place; ESP's through a copy, since
        ; SP rotated would be a wrong stack for an interrupt reflected
        ; between two instructions.
        ror     eax, 16
        mov     word ptr cs:entry_save+26, ax
        ror     ebx, 16
        mov     word ptr cs:entry_save+28, bx
        ror     ecx, 16
        mov     word ptr cs:entry_save+30, cx
        ror     edx, 16
        mov     word ptr cs:entry_save+32, dx
        ror     esi, 16
        mov     word ptr cs:entry_save+34, si
        ror     edi, 16
        mov     word ptr cs:entry_save+36, di
        ror     ebp, 16
        mov     word ptr cs:entry_save+38, bp
        mov     eax, esp
        shr     eax, 16
        mov     word ptr cs:entry_save+40, ax
        .8086
        ; DGROUP, its stack, and the kept registers into dos_entry_ and the rest.
        mov     ax, DGROUP
        mov     ss, ax                  ; the next instruction runs before any interrupt
        mov     sp, offset DGROUP:stack_top
        mov     ds, ax
        mov     es, ax
        mov     si, offset entry_save
        mov     di, offset DGROUP:dos_entry_
        mov     cx, ENTRY_WORDS
        push    ds
        push    cs
        pop     ds
        cld
        rep     movsw
        pop     ds
        ; The block from the PSP to the stack's top: the paragraphs past it go back to DOS.
        mov     bx, offset DGROUP:stack_top
        add     bx, 15
        mov     cl, 4
        shr     bx, cl
        add     bx, ax
        sub     bx, word ptr dos_entry_+18
        mov     es, word ptr dos_entry_+18
        mov     ah, 4Ah
        clc
        int     21h
        mov     word ptr dos_shrink_+0, ax
        mov     word ptr dos_shrink_+2, bx
        sbb     ax, ax
        neg     ax
        mov     word ptr dos_shrink_+4, ax
        ; BSS, which the file need not hold.
        push    ds
        pop     es
        mov     di, offset DGROUP:_edata
        mov     cx, offset DGROUP:_end
        sub     cx, di
        xor     al, al
        cld
        rep     stosb
        call    dos_kit_start_
        call    dos_main_
        push    ax
        call    dos_unhook_all_
        pop     ax
        mov     ah, 4Ch
        int     21h
_TEXT   ends
        end     start
