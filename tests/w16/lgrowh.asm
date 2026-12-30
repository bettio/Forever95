; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; The local heap's calls on another segment's heap: they work on DS.
        .286
        name    lgrowh

        extrn   LOCALALLOC:far, LOCALREALLOC:far, LOCALFREE:far, LOCALCOMPACT:far
        extrn   LOCALLOCK:far, LOCALSIZE:far

; The registers a near C function keeps, and DS the heap's, whose segment is in AX.
on_heap macro
        push    bx
        push    cx
        push    dx
        push    es
        push    ds
        mov     ds, ax
        endm

off_heap macro
        pop     ds
        pop     es
        pop     dx
        pop     cx
        pop     bx
        ret
        endm

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT
        public  heap_alloc_, heap_realloc_, heap_free_, heap_compact_, heap_lock_, heap_size_

; WORD heap_alloc(WORD segment /* AX */, WORD flags /* DX */, WORD size /* BX */)
heap_alloc_ proc near
        on_heap
        push    dx
        push    bx
        call    LOCALALLOC
        off_heap
heap_alloc_ endp

; WORD heap_realloc(WORD segment /* AX */, WORD handle /* DX */, WORD size /* BX */, WORD flags /* CX */)
heap_realloc_ proc near
        on_heap
        push    dx
        push    bx
        push    cx
        call    LOCALREALLOC
        off_heap
heap_realloc_ endp

; WORD heap_free(WORD segment /* AX */, WORD handle /* DX */)
heap_free_ proc near
        on_heap
        push    dx
        call    LOCALFREE
        off_heap
heap_free_ endp

; WORD heap_compact(WORD segment /* AX */, WORD wanted /* DX */)
heap_compact_ proc near
        on_heap
        push    dx
        call    LOCALCOMPACT
        off_heap
heap_compact_ endp

; WORD heap_lock(WORD segment /* AX */, WORD handle /* DX */)
heap_lock_ proc near
        on_heap
        push    dx
        call    LOCALLOCK
        off_heap
heap_lock_ endp

; WORD heap_size(WORD segment /* AX */, WORD handle /* DX */)
heap_size_ proc near
        on_heap
        push    dx
        call    LOCALSIZE
        off_heap
heap_size_ endp

_TEXT   ends
        end
