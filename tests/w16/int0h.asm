; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; W16INT0's divide and its handler for INT 0, set with INT 21h's 25h: the
; handler counts its entries, keeps the frame's IP and CS, and goes on past
; the DIV the frame names.
        .286
        name    int0h

_DATA   segment word public 'DATA'
entries dw      0
frameip dw      0
framecs dw      0
old0    dd      0
_DATA   ends

DGROUP  group   _DATA

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT, ds:DGROUP

        public  int0_hook_, int0_unhook_, int0_divide_, int0_at_
        public  int0_entries_, int0_frame_ip_, int0_frame_cs_

; void int0_hook(void): INT 0 set to on_divide, after keeping what it was.
int0_hook_ proc near
        push    ds
        push    es
        push    bx
        push    dx
        mov     ax, 3500h
        int     21h
        mov     word ptr old0, bx
        mov     word ptr old0+2, es
        mov     ax, cs
        mov     ds, ax
        mov     dx, offset on_divide
        mov     ax, 2500h
        int     21h
        pop     dx
        pop     bx
        pop     es
        pop     ds
        ret
int0_hook_ endp

; void int0_unhook(void): INT 0 back as it was.
int0_unhook_ proc near
        push    ds
        push    dx
        mov     dx, word ptr old0
        mov     ax, word ptr old0+2
        mov     ds, ax
        mov     ax, 2500h
        int     21h
        pop     dx
        pop     ds
        ret
int0_unhook_ endp

; WORD int0_divide(WORD dividend /* AX */, WORD divisor /* DX */): AX as
; the DIV leaves it, or as it was when the DIV is gone past.
int0_divide_ proc near
        push    bx
        push    dx
        mov     bx, dx
        xor     dx, dx
divide:
        div     bx
        pop     dx
        pop     bx
        ret
int0_divide_ endp

; WORD int0_at(void): the DIV's offset.
int0_at_ proc near
        mov     ax, offset divide
        ret
int0_at_ endp

int0_entries_ proc near
        mov     ax, entries
        ret
int0_entries_ endp

int0_frame_ip_ proc near
        mov     ax, frameip
        ret
int0_frame_ip_ endp

int0_frame_cs_ proc near
        mov     ax, framecs
        ret
int0_frame_cs_ endp

; The handler reaches DGROUP through SS, the program's own stack, as
; W16IOPL's do. Its frame is IP, CS and FLAGS; IP moves past the DIV, F7 F3.
on_divide proc far
        push    bp
        mov     bp, sp
        push    ax
        inc     word ptr ss:entries
        mov     ax, [bp+2]
        mov     ss:frameip, ax
        mov     ax, [bp+4]
        mov     ss:framecs, ax
        add     word ptr [bp+2], 2
        pop     ax
        pop     bp
        iret
on_divide endp

_TEXT   ends
        end
