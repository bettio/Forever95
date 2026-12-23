; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; D3EXC's faults and their handlers. x_try runs one piece of code; a handler
; sends it on to x_came by changing the frame the host gave, as DPMI has a
; handler do, and x_try answers whether one ran.
        .386p
        .387
        name    d3exca

DGROUP  group   _DATA
_DATA   segment word public use16 'DATA'
        public  x_sel_, x_value_, x_sp_, x_watched_
x_sel_  dw      0
x_value_ dd     0
x_sp_   dd      0
x_watched_ dd   0
x_bounds dw     1, 2
x_cw    dw      037Bh
_DATA   ends

_TEXT   segment word public use16 'CODE'
        assume  cs:_TEXT, ds:DGROUP

        extrn   pm_record_:near
        extrn   pm_ds_:word

; One entry a vector, five bytes each: its number pushed, then a near jump.
STUBS   macro   common
number  =       0
        rept    32
        db      6Ah, number
        db      0E9h
        dw      common - ($ + 2)
number  =       number + 1
        endm
        endm

        public  x16_stubs_, x32_stubs_, i16_stubs_, i32_stubs_
x16_stubs_:
        STUBS   x16
x32_stubs_:
        STUBS   x32
i16_stubs_:
        STUBS   i16
i32_stubs_:
        STUBS   i32

; An exception handler, 16-bit: return IP CS, error, IP CS flags SP SS.
x16:
        call    pm_record_
        lea     esp, [esp+2]
        push    ebp
        movzx   ebp, sp
        mov     word ptr [ebp+0Ah], offset x_came
        and     byte ptr [ebp+0Fh], 0FEh
        pop     ebp
        retf

; 32-bit: the same eight, each a doubleword.
x32:
        call    pm_record_
        lea     esp, [esp+2]
        push    ebp
        mov     ebp, esp
        mov     dword ptr [ebp+10h], offset x_came
        and     byte ptr [ebp+19h], 0FEh
        pop     ebp
        db      66h
        retf

; An interrupt handler, for a fault that comes as INT 0 to 7: IP CS flags.
i16:
        call    pm_record_
        lea     esp, [esp+2]
        push    ebp
        movzx   ebp, sp
        mov     word ptr [ebp+4], offset x_came
        and     byte ptr [ebp+9], 0FEh
        pop     ebp
        iret
i32:
        call    pm_record_
        lea     esp, [esp+2]
        push    ebp
        mov     ebp, esp
        mov     dword ptr [ebp+4], offset x_came
        and     byte ptr [ebp+0Dh], 0FEh
        pop     ebp
        iretd

        public  x_table_
x_table_ dw     p_divide, p_step, p_int3, p_into, p_bound, p_ud2, p_absent, p_stack
        dw      p_limit, p_null, p_selector, p_code, p_page, p_hlt, p_in, p_cr0
        dw      p_cr0_write, p_cr3, p_dr7, p_clts, p_wbinvd, p_x87, p_watch

        public  x_try_
; WORD x_try(WORD piece /* AX */): 1 when a handler sent it on, 0 when it went through
x_try_  proc    near
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    bp
        push    ds
        push    es
        push    fs
        push    gs
        mov     x_sp_, esp
        mov     bx, ax
        add     bx, bx
        jmp     word ptr cs:x_table_[bx]

p_divide:
        mov     ax, 1
        xor     dx, dx
        xor     cx, cx
        div     cx
        jmp     x_through
p_step:
        pushf
        pop     ax
        or      ah, 1
        push    ax
        popf
        nop
        nop
        pushf
        pop     ax
        and     ah, 0FEh
        push    ax
        popf
        jmp     x_through
p_int3:
        db      0CCh
        jmp     x_through
p_into:
        mov     al, 7Fh
        add     al, 1
        into
        jmp     x_through
p_bound:
        mov     ax, 9
        bound   ax, x_bounds
        jmp     x_through
p_ud2:
        db      0Fh, 0Bh
        jmp     x_through
p_absent:
        mov     es, x_sel_
        jmp     x_through
p_stack:
        mov     bp, 0FFFFh
        mov     ax, [bp]
        jmp     x_through
p_limit:
        mov     es, x_sel_
        mov     ax, es:[1000h]
        jmp     x_through
p_null:
        xor     ax, ax
        mov     es, ax
        mov     al, es:[0]
        jmp     x_through
p_selector:
        mov     ax, 0FFF7h
        mov     es, ax
        jmp     x_through
p_code:
        mov     word ptr cs:x_table_, offset p_divide
        jmp     x_through
p_page:
        mov     es, x_sel_
        mov     al, es:[0]
        jmp     x_through
p_hlt:
        hlt
        jmp     x_through
p_in:
        in      al, 21h
        mov     byte ptr x_value_, al
        jmp     x_through
p_cr0:
        mov     eax, cr0
        mov     x_value_, eax
        jmp     x_through
p_cr0_write:
        mov     eax, x_value_
        mov     cr0, eax
        jmp     x_through
p_cr3:
        mov     eax, cr3
        mov     x_value_, eax
        jmp     x_through
p_dr7:
        mov     eax, dr7
        mov     x_value_, eax
        jmp     x_through
p_clts:
        clts
        jmp     x_through
p_wbinvd:
        db      0Fh, 09h
        jmp     x_through
p_x87:
        fninit
        fldcw   x_cw
        fld1
        fldz
        fdivp   st(1), st
        fwait
        jmp     x_through
p_watch:
        mov     x_watched_, 5
        nop
        nop
        jmp     x_through

x_through:
        xor     ax, ax
        jmp     short x_out
x_came:
        mov     ax, 1
x_out:
        mov     ds, cs:pm_ds_
        mov     esp, x_sp_
        pop     gs
        pop     fs
        pop     es
        pop     ds
        pop     bp
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        ret
x_try_  endp

        public  x_fninit_
x_fninit_ proc  near
        fninit
        ret
x_fninit_ endp

_TEXT   ends
        end
