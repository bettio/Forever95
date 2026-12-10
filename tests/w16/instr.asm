; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; W16IOPL's instructions: the interrupt flag as PUSHF shows it, ports, HLT,
; INT 3, and handlers of the program's own set with INT 21h's 25h, one that
; counts and returns, one that counts and chains to the vector it replaced.
        .286
        name    iopl

_DATA   segment word public 'DATA'
calls60 dw      0
calls21 dw      0
old21   dd      0
_DATA   ends

DGROUP  group   _DATA

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT, ds:DGROUP

        public  iopl_flags_, iopl_in61_, iopl_in21_, iopl_out80_, iopl_hlt_, iopl_int3_
        public  iopl_hook_, iopl_vector_, iopl_int60_, iopl_count60_, iopl_count21_

; void iopl_flags(WORD near *out /* AX */): the flags at the start, after STI,
; and after a POPF that clears IF. After CLI Windows 95 shows IF clear; ours
; shows the processor's (G3c), so that one is not read here.
iopl_flags_ proc near
        push    bx
        mov     bx, ax
        pushf
        pop     word ptr [bx]
        sti
        pushf
        pop     word ptr [bx+2]
        pushf
        pop     ax
        and     ax, 0FDFFh
        push    ax
        popf
        pushf
        pop     word ptr [bx+4]
        sti
        pop     bx
        ret
iopl_flags_ endp

iopl_in61_ proc near
        in      al, 61h
        xor     ah, ah
        ret
iopl_in61_ endp

iopl_in21_ proc near
        in      al, 21h
        xor     ah, ah
        ret
iopl_in21_ endp

iopl_out80_ proc near
        mov     al, 55h
        out     80h, al
        ret
iopl_out80_ endp

iopl_hlt_ proc near
        hlt
        ret
iopl_hlt_ endp

iopl_int3_ proc near
        int     3
        ret
iopl_int3_ endp

; DWORD iopl_vector(int vector /* AX */): INT 21h's 35h, ES:BX as DX:AX.
iopl_vector_ proc near
        push    bx
        push    es
        mov     ah, 35h
        int     21h
        mov     dx, es
        mov     ax, bx
        pop     es
        pop     bx
        ret
iopl_vector_ endp

; void iopl_hook(int which /* AX */): 0 sets INT 60h to count60, 1 sets
; INT 21h to count21 after keeping what it was, 2 puts INT 21h back.
iopl_hook_ proc near
        push    ds
        push    dx
        cmp     ax, 1
        je      hook21
        ja      unhook21
        mov     ax, cs
        mov     ds, ax
        mov     dx, offset count60
        mov     ax, 2560h
        int     21h
        jmp     short hooked
hook21:
        mov     ax, 3521h
        push    es
        push    bx
        int     21h
        mov     word ptr old21, bx
        mov     word ptr old21+2, es
        pop     bx
        pop     es
        mov     ax, cs
        mov     ds, ax
        mov     dx, offset count21
        mov     ax, 2521h
        int     21h
        jmp     short hooked
unhook21:
        mov     dx, word ptr old21
        mov     ax, word ptr old21+2
        mov     ds, ax
        mov     ax, 2521h
        int     21h
hooked:
        pop     dx
        pop     ds
        ret
iopl_hook_ endp

; The handlers reach DGROUP through SS, the program's own stack: DS is the
; caller's, and INT 21h's 25h is called with DS the handler's segment.
count60 proc far
        inc     word ptr ss:calls60
        iret
count60 endp

count21 proc far
        inc     word ptr ss:calls21
        jmp     dword ptr ss:old21
count21 endp

iopl_int60_ proc near
        int     60h
        ret
iopl_int60_ endp

iopl_count60_ proc near
        mov     ax, calls60
        ret
iopl_count60_ endp

iopl_count21_ proc near
        mov     ax, calls21
        ret
iopl_count21_ endp

_TEXT   ends
        end
