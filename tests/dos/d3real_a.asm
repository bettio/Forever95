; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; D3REAL's code on both sides of the mode switch: the real-mode procedures its
; calls reach, the protected-mode one a callback reaches, words copied from
; one stack to the other, and a trip through the raw switch.
        .386
        name    d3reala

DGROUP  group   _DATA
_DATA   segment word public use16 'DATA'
        extrn   _pm_real_cs:word
        extrn   _pm_real_ds:word
        extrn   _pm_bits:word
        public  raw_out_, raw_in_, raw_seen_, raw_after_, raw_sp_, state_at_
; The raw switch's two entries: to real mode (16:16 or 16:32), and back (16:16).
raw_out_ dw     0, 0, 0
raw_in_ dw      0, 0
; In real mode: EFLAGS, EBP, ESP, FS, GS, SS and DOS's version.
raw_seen_ dd    0, 0, 0
        dw      0, 0, 0, 0
; Back in protected mode: EFLAGS, EBP, ESP, FS, GS.
raw_after_ dd   0, 0, 0
        dw      0, 0
raw_sp_ dd      0
raw_ss  dw      0
raw_ds  dw      0
raw_cs  dw      0
state_at_ dw    0, 0, 0
_DATA   ends

_TEXT   segment word public use16 'CODE'
        assume  cs:_TEXT, ds:DGROUP

        extrn   pm_record_:near
        extrn   rm_record_:near

        public  rm_id_, cb_at_
rm_id_  dw      0
cb_at_  dw      0, 0

CHANGE  macro
        mov     eax, 0E1E2E3E4h
        mov     ebx, 0F1F2F3F4h
        mov     ecx, 0C5C6C7C8h
        mov     edx, 0D5D6D7D8h
        mov     esi, 055565758h
        mov     edi, 065666768h
        mov     ebp, 01111h
        mov     ds, bp
        mov     bp, 2222h
        mov     es, bp
        mov     bp, 3333h
        mov     fs, bp
        mov     bp, 4444h
        mov     gs, bp
        mov     ebp, 075767778h
        endm

; Real mode, ended by IRET, for 0300h and 0302h: every register changed, the carry set.
        public  r_iret_
r_iret_:
        push    cs:rm_id_
        call    rm_record_
        lea     sp, [esp+2]
        movzx   esp, sp
        or      byte ptr ss:[esp+4], 1
        CHANGE
        iret

; The same ended by a far return, for 0301h.
        public  r_far_
r_far_:
        push    cs:rm_id_
        call    rm_record_
        lea     sp, [esp+2]
        CHANGE
        stc
        retf

; Real mode that calls the callback as any far procedure, then records what it answered.
        public  r_callback_
r_callback_:
        mov     eax, 0A5A6A7A8h
        mov     ebx, 0B5B6B7B8h
        mov     ecx, 0C5C6C7C8h
        mov     edx, 0D5D6D7D8h
        mov     esi, 055565758h
        mov     edi, 065666768h
        mov     ebp, 075767778h
        push    0BBB1h
        push    0BBB2h
        call    dword ptr cs:cb_at_
        push    304h
        call    rm_record_
        lea     sp, [esp+2]
        lea     sp, [esp+4]
        retf

; What the callback reaches: DS:(E)SI is the real-mode stack, ES:(E)DI the
; registers. It does the caller's far return, and answers in EAX.
        public  cb_16_
cb_16_:
        push    303h
        call    pm_record_
        lea     esp, [esp+2]
        push    ax
        cld
        lodsw
        mov     es:[di+2Ah], ax
        lodsw
        mov     es:[di+2Ch], ax
        add     word ptr es:[di+2Eh], 4
        mov     dword ptr es:[di+1Ch], 0CB01CB02h
        pop     ax
        iret

        public  cb_32_
cb_32_:
        push    303h
        call    pm_record_
        lea     esp, [esp+2]
        push    ax
        mov     ax, [esi]
        mov     es:[edi+2Ah], ax
        mov     ax, [esi+2]
        mov     es:[edi+2Ch], ax
        add     word ptr es:[edi+2Eh], 4
        mov     dword ptr es:[edi+1Ch], 0CB01CB02h
        pop     ax
        iretd

        public  real_words_
; void real_words(PmReal *regs /* AX */, WORD function /* DX */, WORD vector /* BX */,
;                 WORD *answers /* CX */)
; INT 31h with four words on the stack to be copied: answers AX, then the carry.
real_words_ proc near
        push    bp
        push    si
        push    di
        push    es
        push    ds
        pop     es
        movzx   edi, ax
        mov     ax, dx
        mov     si, cx
        movzx   ebx, bx
        push    0AAA1h
        push    0AAA2h
        push    0AAA3h
        push    0AAA4h
        mov     ecx, 4
        int     31h
        mov     [si], ax
        sbb     ax, ax
        neg     ax
        mov     [si+2], ax
        lea     sp, [esp+8]
        pop     es
        pop     di
        pop     si
        pop     bp
        ret
real_words_ endp

        public  state_call_
; void state_call(WORD al /* AX */, BYTE *buffer /* DX */): 0305h's protected-mode routine
state_call_ proc near
        pushad
        push    es
        push    ds
        pop     es
        movzx   edi, dx
        cmp     _pm_bits, 32
        je      short state_wide
        call    dword ptr state_at_
        jmp     short state_done
state_wide:
        call    fword ptr state_at_
state_done:
        pop     es
        popad
        ret
state_call_ endp

        public  raw_trip_
; void raw_trip(void): to real mode by the raw switch, one DOS call there, and back.
; The stack is the same memory in both modes, so SP goes along.
raw_trip_ proc  near
        pushad
        push    ds
        push    es
        push    fs
        push    gs
        mov     raw_ss, ss
        mov     raw_ds, ds
        mov     raw_cs, cs
        mov     raw_sp_, esp
        mov     ax, _pm_real_ds
        mov     cx, ax
        mov     dx, ax
        movzx   ebx, sp
        mov     si, _pm_real_cs
        mov     edi, offset raw_real
        mov     ebp, 71727374h
        cmp     _pm_bits, 32
        je      short raw_wide
        jmp     dword ptr raw_out_
raw_wide:
        jmp     fword ptr raw_out_
raw_real:
        pushfd
        pop     dword ptr raw_seen_
        mov     dword ptr raw_seen_+4, ebp
        mov     dword ptr raw_seen_+8, esp
        mov     word ptr raw_seen_+12, fs
        mov     word ptr raw_seen_+14, gs
        mov     word ptr raw_seen_+16, ss
        mov     ax, 3000h
        int     21h
        mov     word ptr raw_seen_+18, ax
        mov     ax, raw_ds
        mov     cx, ax
        mov     dx, raw_ss
        mov     ebx, raw_sp_
        mov     si, raw_cs
        mov     edi, offset raw_back
        mov     ebp, 81828384h
        jmp     dword ptr raw_in_
raw_back:
        pushfd
        pop     dword ptr raw_after_
        mov     dword ptr raw_after_+4, ebp
        mov     dword ptr raw_after_+8, esp
        mov     word ptr raw_after_+12, fs
        mov     word ptr raw_after_+14, gs
        pop     gs
        pop     fs
        pop     es
        pop     ds
        popad
        ret
raw_trip_ endp

_TEXT   ends
        end
