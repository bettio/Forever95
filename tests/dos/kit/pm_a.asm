; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; The kit's protected mode, for a DOS test program that becomes a DPMI client:
; the call that switches, with every register before and after it kept; a real
; INT n from a block of 32-bit registers; what the processor says of a
; selector; memory by selector and 32-bit offset; and the recorders a handler
; calls first, which keep what it was called with. The program stays 16-bit
; code whatever width of client it is.
        .386p
        name    pm

SNAPSHOT_SIZE   equ     48              ; eax ebx ecx edx esi edi ebp esp eflags cs ds es fs gs ss
FRAME_SIZE      equ     128             ; PmFrame in pm.h
FRAME_SHIFT     equ     7
FRAMES          equ     16              ; a power of two
FRAME_PUSHED    equ     44              ; what a recorder pushes: eflags, gs fs es ds, pushad's eight
FRAME_STACK     equ     64              ; the most of the handler's stack kept
STACK_BIG       equ     00400000h       ; LAR's bit for a segment addressed by ESP

        extrn   dos_stubs_:near

_TEXT   segment word public use16 'CODE'
_TEXT   ends
_DATA   segment word public use16 'DATA'
        public  pm_before_, pm_after_, pm_entry_, pm_host_, pm_failed_, pm_frame_next_
pm_before_      db      SNAPSHOT_SIZE dup (0)
pm_after_       db      SNAPSHOT_SIZE dup (0)
pm_entry_       dd      0               ; the switch's entry point, from 2Fh 1687h
pm_host_        dw      0               ; the segment of the host's data area
pm_failed_      dw      0               ; the carry the switch came back with
pm_frame_next_  dw      0               ; handlers recorded so far; the ring keeps the last FRAMES
pm_target       dw      0               ; pm_int's: the stub called, and the caller's block
pm_block        dw      0
pm_flags        dw      0
_DATA   ends
_BSS    segment word public use16 'BSS'
        public  pm_frames_
pm_frames_      db      FRAME_SIZE * FRAMES dup (?)
_BSS    ends
DGROUP  group   _DATA, _BSS

_TEXT   segment word public use16 'CODE'
        assume  cs:_TEXT, ds:DGROUP, ss:DGROUP

; In the code segment, which a handler can read whatever its DS: the program's
; data as real mode and as protected mode address it, the BIOS's data likewise,
; and whether the client is 32-bit. pm.c writes them, in protected mode through
; an alias of this segment.
        public  rm_ds_, pm_ds_, pm_bios_, pm_wide_
rm_ds_          dw      0
pm_ds_          dw      0
pm_bios_        dw      0
pm_wide_        dw      0

        public  pm_switch_
; void pm_switch(WORD flags /* AX */)
; The entry point called with AX = flags, ES the host's area, and a value to
; look for afterwards in every other register. When the carry comes back clear
; the program is in protected mode, and CS, SS and DS are the selectors of the
; segments they were.
pm_switch_ proc near
        push    bp
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        mov     word ptr pm_flags, ax
        mov     ax, 40h
        mov     fs, ax
        mov     gs, ax
        mov     es, word ptr pm_host_
        mov     ebx, 0B0B1B2B3h
        mov     ecx, 0C0C1C2C3h
        mov     edx, 0D0D1D2D3h
        mov     esi, 51525354h
        mov     edi, 61626364h
        mov     ebp, 71727374h
        mov     eax, 0A0A10000h
        mov     ax, word ptr pm_flags
        mov     dword ptr pm_before_+0, eax
        mov     dword ptr pm_before_+4, ebx
        mov     dword ptr pm_before_+8, ecx
        mov     dword ptr pm_before_+12, edx
        mov     dword ptr pm_before_+16, esi
        mov     dword ptr pm_before_+20, edi
        mov     dword ptr pm_before_+24, ebp
        mov     dword ptr pm_before_+28, esp
        pushfd
        pop     dword ptr pm_before_+32
        mov     word ptr pm_before_+36, cs
        mov     word ptr pm_before_+38, ds
        mov     word ptr pm_before_+40, es
        mov     word ptr pm_before_+42, fs
        mov     word ptr pm_before_+44, gs
        mov     word ptr pm_before_+46, ss
        call    dword ptr pm_entry_
        mov     dword ptr pm_after_+0, eax
        mov     dword ptr pm_after_+4, ebx
        mov     dword ptr pm_after_+8, ecx
        mov     dword ptr pm_after_+12, edx
        mov     dword ptr pm_after_+16, esi
        mov     dword ptr pm_after_+20, edi
        mov     dword ptr pm_after_+24, ebp
        mov     dword ptr pm_after_+28, esp
        pushfd
        pop     dword ptr pm_after_+32
        mov     word ptr pm_after_+36, cs
        mov     word ptr pm_after_+38, ds
        mov     word ptr pm_after_+40, es
        mov     word ptr pm_after_+42, fs
        mov     word ptr pm_after_+44, gs
        mov     word ptr pm_after_+46, ss
        sbb     ax, ax                  ; the carry is the entry's still: nothing above changes it
        neg     ax
        mov     word ptr pm_failed_, ax
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     bp
        ret
pm_switch_ endp

        public  pm_int_
; void pm_int(BYTE vector /* AL */, PmRegs near *regs /* DX */)
; The registers go in and come back as in dos_int, 32 bits wide and FS and GS too.
pm_int_ proc    near
        push    bp
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    ds
        push    es
        push    fs
        push    gs
        mov     bx, dx
        mov     word ptr pm_block, dx
        xor     ah, ah
        mov     si, ax
        shl     si, 1
        add     si, ax
        add     si, offset dos_stubs_
        mov     word ptr pm_target, si
        mov     ax, word ptr [bx+36]    ; flags_in
        shr     ax, 1                   ; CF is its carry, which MOV and POP keep
        mov     gs, word ptr [bx+34]
        mov     fs, word ptr [bx+32]
        mov     es, word ptr [bx+30]
        mov     ebp, dword ptr [bx+24]
        mov     edi, dword ptr [bx+20]
        mov     esi, dword ptr [bx+16]
        mov     edx, dword ptr [bx+12]
        mov     ecx, dword ptr [bx+8]
        mov     eax, dword ptr [bx+0]
        push    word ptr [bx+28]
        mov     ebx, dword ptr [bx+4]
        pop     ds
        call    word ptr ss:pm_target
        pushf
        push    ds
        push    ebx
        push    ss
        pop     ds
        mov     bx, word ptr pm_block
        mov     dword ptr [bx+0], eax
        pop     dword ptr [bx+4]
        mov     dword ptr [bx+8], ecx
        mov     dword ptr [bx+12], edx
        mov     dword ptr [bx+16], esi
        mov     dword ptr [bx+20], edi
        mov     dword ptr [bx+24], ebp
        pop     word ptr [bx+28]
        mov     word ptr [bx+30], es
        mov     word ptr [bx+32], fs
        mov     word ptr [bx+34], gs
        pop     word ptr [bx+38]
        pop     gs
        pop     fs
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     bp
        ret
pm_int_ endp

        public  pm_lar_, pm_lsl_, pm_verr_, pm_verw_
; DWORD pm_lar(WORD selector /* AX */) /* DX:AX */: FFFFFFFFh when LAR refuses it.
pm_lar_ proc    near
        movzx   eax, ax
        lar     edx, eax
        jz      short lar_answer
        mov     edx, 0FFFFFFFFh
lar_answer:
        mov     ax, dx
        shr     edx, 16
        ret
pm_lar_ endp

; DWORD pm_lsl(WORD selector /* AX */) /* DX:AX */: the limit in bytes, FFFFFFFFh also when
; LSL refuses it (pm_lar tells the two apart).
pm_lsl_ proc    near
        movzx   eax, ax
        lsl     edx, eax
        jz      short lsl_answer
        mov     edx, 0FFFFFFFFh
lsl_answer:
        mov     ax, dx
        shr     edx, 16
        ret
pm_lsl_ endp

; WORD pm_verr(WORD selector /* AX */), pm_verw likewise: 1 when it can be read, or written.
pm_verr_ proc   near
        verr    ax
        mov     ax, 1
        jz      short verr_answer
        xor     ax, ax
verr_answer:
        ret
pm_verr_ endp

pm_verw_ proc   near
        verw    ax
        mov     ax, 1
        jz      short verw_answer
        xor     ax, ax
verw_answer:
        ret
pm_verw_ endp

        public  pm_es_, pm_fs_, pm_gs_, pm_ss_, pm_set_fs_, pm_set_gs_
; WORD pm_es(void) and its like, and void pm_set_fs(WORD selector /* AX */).
pm_es_  proc    near
        mov     ax, es
        ret
pm_es_  endp
pm_fs_  proc    near
        mov     ax, fs
        ret
pm_fs_  endp
pm_gs_  proc    near
        mov     ax, gs
        ret
pm_gs_  endp
pm_ss_  proc    near
        mov     ax, ss
        ret
pm_ss_  endp
pm_set_fs_ proc near
        mov     fs, ax
        ret
pm_set_fs_ endp
pm_set_gs_ proc near
        mov     gs, ax
        ret
pm_set_gs_ endp

        public  pm_eflags_, pm_esp_, pm_msw_
; DWORD pm_eflags(void), DWORD pm_esp(void), WORD pm_msw(void) /* CR0's low word, by SMSW */
pm_eflags_ proc near
        pushfd
        pop     ax
        pop     dx
        ret
pm_eflags_ endp
pm_esp_ proc    near
        mov     edx, esp
        mov     ax, dx
        shr     edx, 16
        ret
pm_esp_ endp
pm_msw_ proc    near
        smsw    ax
        ret
pm_msw_ endp

        public  pm_tables_
; void pm_tables(BYTE near *into /* AX */): SGDT's six bytes, SIDT's six, SLDT's word, STR's word.
pm_tables_ proc near
        push    bx
        mov     bx, ax
        sgdt    fword ptr [bx]
        sidt    fword ptr [bx+6]
        sldt    word ptr [bx+12]
        str     word ptr [bx+14]
        pop     bx
        ret
pm_tables_ endp

        public  pm_peek_, pm_peekd_, pm_poke_, pm_poked_
; BYTE pm_peek(WORD selector /* AX */, DWORD offset /* CX:BX */)
pm_peek_ proc   near
        push    es
        push    ebx
        mov     es, ax
        push    cx
        push    bx
        pop     ebx
        mov     al, byte ptr es:[ebx]
        xor     ah, ah
        pop     ebx
        pop     es
        ret
pm_peek_ endp

; DWORD pm_peekd(WORD selector /* AX */, DWORD offset /* CX:BX */) /* DX:AX */
pm_peekd_ proc  near
        push    es
        push    ebx
        mov     es, ax
        push    cx
        push    bx
        pop     ebx
        mov     edx, dword ptr es:[ebx]
        mov     ax, dx
        shr     edx, 16
        pop     ebx
        pop     es
        ret
pm_peekd_ endp

; void pm_poke(WORD selector /* AX */, DWORD offset /* CX:BX */, BYTE value /* DL */)
pm_poke_ proc   near
        push    es
        push    ebx
        mov     es, ax
        push    cx
        push    bx
        pop     ebx
        mov     byte ptr es:[ebx], dl
        pop     ebx
        pop     es
        ret
pm_poke_ endp

; void pm_poked(WORD selector /* AX */, DWORD offset /* CX:BX */, DWORD value /* DI:SI */)
pm_poked_ proc  near
        push    es
        push    ebx
        push    eax
        mov     es, ax
        push    cx
        push    bx
        pop     ebx
        push    di
        push    si
        pop     eax
        mov     dword ptr es:[ebx], eax
        pop     eax
        pop     ebx
        pop     es
        ret
pm_poked_ endp

        public  pm_record_, rm_record_
; What a handler calls first, after pushing its own number: into the ring's next frame go
; every register, the stack the handler was entered on and, in protected mode, the virtual
; interrupt flag as 0902h gives it. Registers and flags come back as they were.
pm_record_ proc near
        pushad
        push    ds
        push    es
        push    fs
        push    gs
        pushfd
        cld
        mov     ds, word ptr cs:pm_ds_
        mov     es, word ptr cs:pm_bios_
        xor     eax, eax
        mov     ax, ss
        lsl     edx, eax
        lar     eax, eax
        mov     ebp, esp
        test    eax, STACK_BIG
        jnz     short pm_record_big
        movzx   ebp, sp
pm_record_big:
        call    keep_frame
        mov     ax, 0902h
        int     31h
        xor     ah, ah
        mov     word ptr [si+52], ax    ; the virtual interrupt flag
        popfd
        pop     gs
        pop     fs
        pop     es
        pop     ds
        popad
        ret
pm_record_ endp

rm_record_ proc near
        pushad
        push    ds
        push    es
        push    fs
        push    gs
        pushfd
        cld
        mov     ds, word ptr cs:rm_ds_
        mov     ax, 40h
        mov     es, ax
        mov     edx, 0FFFFh
        movzx   ebp, sp
        call    keep_frame
        mov     word ptr [si+52], 0FFFFh
        popfd
        pop     gs
        pop     fs
        pop     es
        pop     ds
        popad
        ret
rm_record_ endp

; SS:EBP a recorder's pushes, EDX the stack segment's limit, DS = DGROUP, ES the BIOS's data.
; SI: the frame taken.
keep_frame proc near
        mov     si, word ptr pm_frame_next_
        inc     word ptr pm_frame_next_
        and     si, FRAMES - 1
        shl     si, FRAME_SHIFT
        add     si, offset DGROUP:pm_frames_
        mov     di, si
        mov     cx, FRAME_PUSHED / 4
record_pushed:
        mov     eax, dword ptr [ebp]
        mov     dword ptr [di], eax
        add     ebp, 4
        add     di, 4
        loop    record_pushed
        ; Above the pushes: the recorder's return address, the handler's number, its own stack.
        mov     ax, word ptr [ebp+2]
        mov     word ptr [si+44], ax
        add     ebp, 4
        mov     word ptr [si+46], ss
        mov     dword ptr [si+48], ebp
        mov     word ptr [si+120], cs
        mov     ax, word ptr es:[6Ch]
        mov     word ptr [si+122], ax
        xor     ecx, ecx
        cmp     ebp, edx
        ja      short record_counted
        mov     ecx, edx
        sub     ecx, ebp
        inc     ecx
        cmp     ecx, FRAME_STACK
        jbe     short record_counted
        mov     ecx, FRAME_STACK
record_counted:
        mov     word ptr [si+54], cx
        lea     di, [si+56]
        jcxz    short record_copied
record_stack:
        mov     al, byte ptr [ebp]
        mov     byte ptr [di], al
        inc     ebp
        inc     di
        loop    record_stack
record_copied:
        ret
keep_frame endp

        public  pm_h_iret_, pm_h_id_
; A protected-mode interrupt handler that records and returns: its number is the word at
; pm_h_id_, in the code segment, written through the alias before it is installed.
pm_h_id_        dw      0
pm_h_iret_ proc far
        push    word ptr cs:pm_h_id_
        call    pm_record_
        lea     esp, [esp+2]
        test    byte ptr cs:pm_wide_, 1
        jz      short h_iret_16
        iretd
h_iret_16:
        iret
pm_h_iret_ endp

_TEXT   ends
        end
