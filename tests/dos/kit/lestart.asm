; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; The start of a 32-bit DOS program with no C runtime, for a DOS extender that
; loads LE images: the registers as the extender gives them, then le_main.
; With it, INT n from a register block, what the processor says of a selector,
; and a timer handler that counts and goes on to the one before it.
        .386p
        name    lestart
        .model  flat

        extrn   le_main_:near

        .data
        public  le_entry_, le_count_, le_old_
; eax ebx ecx edx esi edi ebp esp eflags, then cs ds es fs gs ss.
le_entry_ dd    9 dup (0)
        dw      6 dup (0)
le_count_ dd    0
le_old_ dd      0
        dw      0
        dw      0
le_block dd     0
le_stub dd      0

        .stack  4096

        .code
        public  _cstart_
; The word is where the compiler's own start has it. Without it DOS/4GW ends with its error 1012,
; "is not a WATCOM program"; DOS/32A starts the program all the same.
_cstart_:
        jmp     short le_begin
        db      'WATCOM', 0
le_begin:
        mov     le_entry_, eax
        mov     le_entry_+4, ebx
        mov     le_entry_+8, ecx
        mov     le_entry_+12, edx
        mov     le_entry_+16, esi
        mov     le_entry_+20, edi
        mov     le_entry_+24, ebp
        mov     le_entry_+28, esp
        pushfd
        pop     le_entry_+32
        mov     word ptr le_entry_+36, cs
        mov     word ptr le_entry_+38, ds
        mov     word ptr le_entry_+40, es
        mov     word ptr le_entry_+42, fs
        mov     word ptr le_entry_+44, gs
        mov     word ptr le_entry_+46, ss
        mov     word ptr ds:le_ds, ds
        push    ds
        pop     es
        cld
        call    le_main_
        mov     ah, 4Ch
        int     21h

; In the code, where an interrupt handler finds it whatever DS holds. The start writes it through
; DS, which covers the same memory: a code segment is never writable in protected mode.
        public  le_ds
le_ds   dw      0

n       =       0
stubs   label   byte
        rept    256
        db      0CDh, n, 0C3h
n       =       n + 1
        endm

        public  le_int_
; void le_int(int vector /* EAX */, LeRegs *regs /* EDX */)
; eax ebx ecx edx esi edi ebp, then ds es, then the flags coming back.
le_int_ proc    near
        pushad
        push    ds
        push    es
        mov     le_block, edx
        movzx   eax, al
        lea     eax, [eax+eax*2]
        add     eax, offset stubs
        mov     le_stub, eax
        mov     ecx, [edx+8]
        mov     esi, [edx+16]
        mov     edi, [edx+20]
        mov     ebp, [edx+24]
        mov     es, word ptr [edx+30]
        mov     eax, [edx]
        mov     ebx, [edx+4]
        push    dword ptr [edx+12]
        mov     ds, word ptr [edx+28]
        pop     edx
        call    dword ptr ss:le_stub
        pushfd
        push    ds
        push    ebx
        mov     ebx, ss:le_block
        push    ss
        pop     ds
        mov     [ebx], eax
        pop     dword ptr [ebx+4]
        mov     [ebx+8], ecx
        mov     [ebx+12], edx
        mov     [ebx+16], esi
        mov     [ebx+20], edi
        mov     [ebx+24], ebp
        pop     eax
        mov     [ebx+28], ax
        mov     [ebx+30], es
        pop     dword ptr [ebx+32]
        pop     es
        pop     ds
        popad
        ret
le_int_ endp

        public  le_lar_, le_lsl_, le_peek_
; DWORD le_lar(DWORD selector /* EAX */): FFFFFFFFh when the processor refuses it
le_lar_ proc    near
        lar     eax, eax
        je      short lar_good
        mov     eax, 0FFFFFFFFh
lar_good:
        ret
le_lar_ endp
le_lsl_ proc    near
        lsl     eax, eax
        je      short lsl_good
        mov     eax, 0FFFFFFFFh
lsl_good:
        ret
le_lsl_ endp

; BYTE le_peek(DWORD selector /* EAX */, DWORD offset /* EDX */)
le_peek_ proc   near
        push    es
        mov     es, ax
        mov     al, es:[edx]
        pop     es
        ret
le_peek_ endp

        public  le_tick_
le_tick_:
        push    ds
        mov     ds, cs:le_ds
        inc     le_count_
        pop     ds
        jmp     fword ptr cs:le_old_

        end     _cstart_
