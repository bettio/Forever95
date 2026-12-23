; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; D3INT's interrupt handlers. Each records what it was entered with (pm.asm)
; and goes on to the handler before it, whose address stands in the code
; segment beside it: 16:16 for a 16-bit client, 16:32 for a 32-bit one, so each
; comes in both shapes. A real-mode handler's number has 100h added.
        .386
        name    d3inta

DGROUP  group   _DATA
_DATA   segment word public use16 'DATA'
        public  nest_state_
nest_state_ dw  0
_DATA   ends

_TEXT   segment word public use16 'CODE'
        assume  cs:_TEXT, ds:DGROUP

        extrn   pm_record_:near
        extrn   rm_record_:near
        extrn   pm_ds_:word

; LEA takes the number off the stack and leaves the flags alone.
CHAINS  macro   who, number
        public  who&_old_
        public  who&_16_
        public  who&_32_
who&_old_ dw    0, 0, 0
who&_16_:
        push    number
        call    pm_record_
        lea     esp, [esp+2]
        jmp     dword ptr cs:who&_old_
who&_32_:
        push    number
        call    pm_record_
        lea     esp, [esp+2]
        jmp     fword ptr cs:who&_old_
        endm

RCHAIN  macro   who, number
        public  who&_old_
        public  who&_
who&_old_ dw    0, 0
who&_:
        push    number
        call    rm_record_
        lea     sp, [esp+2]
        jmp     dword ptr cs:who&_old_
        endm

        CHAINS  h08, 08h
        CHAINS  h1c, 1Ch
        RCHAIN  r08, 108h
        RCHAIN  r1c, 11Ch

; INT 8 that lets another in: a software interrupt from inside it, the old
; handler, then interrupts on until the next tick has come in over it.
        public  nest_16_
nest_16_:
        push    18h
        call    pm_record_
        lea     esp, [esp+2]
        push    ds
        push    ecx
        mov     ds, cs:pm_ds_
        inc     nest_state_
        cmp     nest_state_, 1
        jne     short inner_16
        int     60h
        pushf
        call    dword ptr cs:h08_old_
        sti
        mov     ecx, 60000000
wait_16:
        cmp     nest_state_, 1
        jne     short done_16
        dec     ecx
        jnz     short wait_16
done_16:
        pop     ecx
        pop     ds
        iret
inner_16:
        pop     ecx
        pop     ds
        jmp     dword ptr cs:h08_old_

        public  nest_32_
nest_32_:
        push    18h
        call    pm_record_
        lea     esp, [esp+2]
        push    ds
        push    ecx
        mov     ds, cs:pm_ds_
        inc     nest_state_
        cmp     nest_state_, 1
        jne     short inner_32
        int     60h
        pushfd
        call    fword ptr cs:h08_old_
        sti
        mov     ecx, 60000000
wait_32:
        cmp     nest_state_, 1
        jne     short done_32
        dec     ecx
        jnz     short wait_32
done_32:
        pop     ecx
        pop     ds
        iretd
inner_32:
        pop     ecx
        pop     ds
        jmp     fword ptr cs:h08_old_

; A real-mode handler that gives every register a value of its own and sets
; the carry in the flags it returns.
        public  r62_
r62_:
        push    162h
        call    rm_record_
        lea     sp, [esp+2]
        movzx   esp, sp
        or      byte ptr ss:[esp+4], 1
        mov     eax, 0E1E2E3E4h
        mov     ebx, 0F1F2F3F4h
        mov     ecx, 0C5C6C7C8h
        mov     edx, 0D5D6D7D8h
        mov     esi, 055565758h
        mov     edi, 065666768h
        mov     ebp, 075767778h
        iret

; A real-mode far procedure that waits CX ticks of the BIOS's clock.
        public  rwait_
rwait_  proc    far
        push    ds
        push    ax
        push    bx
        sti
        mov     ax, 40h
        mov     ds, ax
next_tick:
        mov     bx, ds:[6Ch]
same_tick:
        cmp     bx, ds:[6Ch]
        je      short same_tick
        loop    next_tick
        pop     bx
        pop     ax
        pop     ds
        ret
rwait_  endp

        public  if_iret_
; void if_iret(WORD flags /* AX */): the flags set by an IRET
if_iret_ proc   near
        push    ax
        push    cs
        push    offset if_back
        iret
if_back:
        ret
if_iret_ endp

_TEXT   ends
        end
