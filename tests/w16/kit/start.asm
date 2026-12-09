; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; The startup of the 16-bit test programs, which link no C runtime. It keeps
; the registers the loader passed and InitTask's answers for the program to
; print, runs WaitEvent(0) and InitApp(hInstance) as a Windows program's
; startup does, then w16_main, and ends with its answer through DOS3CALL's
; function 4Ch, as Microsoft C's runtime ends a program.
        .286
        name    start

        extrn   INITTASK:far
        extrn   WAITEVENT:far
        extrn   INITAPP:far
        extrn   DOS3CALL:far
        extrn   w16_main_:near

BEGDATA segment para public 'BEGDATA'
        dw      8 dup (0)               ; the instance data Windows keeps at DGROUP:0
BEGDATA ends
_DATA   segment word public 'DATA'
        public  w16_entry_, w16_init_, w16_wait_, w16_app_
w16_entry_  dw  13 dup (0)              ; ax bx cx dx si di bp sp ds es ss cs flags
w16_init_   dw  8 dup (0)               ; ax bx cx dx si di es ds after INITTASK
w16_wait_   dw  0
w16_app_    dw  0
_DATA   ends
CONST   segment word public 'DATA'
CONST   ends
CONST2  segment word public 'DATA'
CONST2  ends
_BSS    segment word public 'BSS'
_BSS    ends
STACK   segment para stack 'STACK'
STACK   ends

DGROUP  group   BEGDATA, _DATA, CONST, CONST2, _BSS, STACK

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT, ds:DGROUP, ss:DGROUP
        public  w16start
w16start proc   far
        mov     word ptr ss:w16_entry_+0, ax
        mov     word ptr ss:w16_entry_+2, bx
        mov     word ptr ss:w16_entry_+4, cx
        mov     word ptr ss:w16_entry_+6, dx
        mov     word ptr ss:w16_entry_+8, si
        mov     word ptr ss:w16_entry_+10, di
        mov     word ptr ss:w16_entry_+12, bp
        mov     word ptr ss:w16_entry_+14, sp
        mov     word ptr ss:w16_entry_+16, ds
        mov     word ptr ss:w16_entry_+18, es
        mov     word ptr ss:w16_entry_+20, ss
        mov     word ptr ss:w16_entry_+22, cs
        pushf
        pop     ax
        mov     word ptr ss:w16_entry_+24, ax
        mov     ax, word ptr ss:w16_entry_+0
        xor     bp, bp                  ; the end of the frame chain
        push    bp
        call    INITTASK
        mov     word ptr ss:w16_init_+0, ax
        mov     word ptr ss:w16_init_+2, bx
        mov     word ptr ss:w16_init_+4, cx
        mov     word ptr ss:w16_init_+6, dx
        mov     word ptr ss:w16_init_+8, si
        mov     word ptr ss:w16_init_+10, di
        mov     word ptr ss:w16_init_+12, es
        mov     word ptr ss:w16_init_+14, ds
        or      ax, ax
        jz      failed
        mov     ax, ss
        mov     ds, ax
        xor     ax, ax
        push    ax
        call    WAITEVENT
        mov     w16_wait_, ax
        push    word ptr w16_init_+10   ; hInstance
        call    INITAPP
        mov     w16_app_, ax
        call    w16_main_
        mov     ah, 4Ch
        call    DOS3CALL
failed:
        mov     ax, 4CFFh
        call    DOS3CALL
w16start endp
_TEXT   ends
        end     w16start
