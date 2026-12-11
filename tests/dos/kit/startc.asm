; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; The startup of the DOS test programs built as .COM files: one group from
; offset 100h, CS = DS = ES = SS = the PSP as DOS starts a .COM. It keeps the
; registers DOS passed and the word at SS:SP (DOS's zero, the way back to
; INT 20h), moves the stack below its own end, gives back the memory past it
; with 4Ah, clears BSS, and then runs as the MZ startup does.
        .8086
        name    startc

        extrn   dos_main_:near
        extrn   dos_kit_start_:near
        extrn   dos_unhook_all_:near
        extrn   _edata:byte
        extrn   _end:byte

_TEXT   segment word public 'CODE'
_TEXT   ends
_DATA   segment word public 'DATA'
        public  dos_entry_, dos_entry_high_, dos_entry_top_, dos_shrink_
dos_entry_      dw  13 dup (0)
dos_entry_high_ dw  8 dup (0)
dos_entry_top_  dw  0
dos_shrink_     dw  3 dup (0)
_DATA   ends
CONST   segment word public 'DATA'
CONST   ends
CONST2  segment word public 'DATA'
CONST2  ends
_BSS    segment word public 'BSS'
_BSS    ends
STACK   segment word public 'BSS'
        db      4096 dup (?)
stack_top label word
STACK   ends

DGROUP  group   _TEXT, _DATA, CONST, CONST2, _BSS, STACK

_TEXT   segment word public 'CODE'
        assume  cs:DGROUP, ds:DGROUP, ss:DGROUP
        org     100h
start:
        mov     word ptr cs:dos_entry_+0, ax
        mov     word ptr cs:dos_entry_+2, bx
        mov     word ptr cs:dos_entry_+4, cx
        mov     word ptr cs:dos_entry_+6, dx
        mov     word ptr cs:dos_entry_+8, si
        mov     word ptr cs:dos_entry_+10, di
        mov     word ptr cs:dos_entry_+12, bp
        mov     word ptr cs:dos_entry_+14, sp
        mov     word ptr cs:dos_entry_+16, ds
        mov     word ptr cs:dos_entry_+18, es
        mov     word ptr cs:dos_entry_+20, ss
        mov     word ptr cs:dos_entry_+22, cs
        mov     bp, sp
        mov     ax, word ptr [bp]
        mov     word ptr cs:dos_entry_top_, ax
        ; The flags before any instruction that changes them.
        pushf
        pop     ax
        mov     word ptr cs:dos_entry_+24, ax
        .386
        ror     eax, 16
        mov     word ptr cs:dos_entry_high_+0, ax
        ror     ebx, 16
        mov     word ptr cs:dos_entry_high_+2, bx
        ror     ecx, 16
        mov     word ptr cs:dos_entry_high_+4, cx
        ror     edx, 16
        mov     word ptr cs:dos_entry_high_+6, dx
        ror     esi, 16
        mov     word ptr cs:dos_entry_high_+8, si
        ror     edi, 16
        mov     word ptr cs:dos_entry_high_+10, di
        ror     ebp, 16
        mov     word ptr cs:dos_entry_high_+12, bp
        mov     eax, esp
        shr     eax, 16
        mov     word ptr cs:dos_entry_high_+14, ax
        .8086
        mov     ax, cs
        mov     ds, ax
        mov     es, ax
        mov     ss, ax
        mov     sp, offset DGROUP:stack_top
        ; The block from the PSP to the stack's top: the rest goes back to DOS.
        mov     bx, offset DGROUP:stack_top
        add     bx, 15
        mov     cl, 4
        shr     bx, cl
        mov     ah, 4Ah
        clc
        int     21h
        mov     word ptr dos_shrink_+0, ax
        mov     word ptr dos_shrink_+2, bx
        sbb     ax, ax
        neg     ax
        mov     word ptr dos_shrink_+4, ax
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
