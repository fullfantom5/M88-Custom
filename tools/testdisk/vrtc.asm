; ---------------------------------------------------------------------------
;  Page F: CRTC retrace timing
;  How long the VRTC flag (port 40h bit 5) is high in each frame, and where the VRTC interrupt comes.
;  A frame is (rows + retrace rows) character rows, and VRTC is high for the retrace rows: BASIC's
;  80x20 screen has 20 + 2 (2/22 = 909 in 10000), 80x25 25 + 3 (3/28 = 1071). Both are measured with two
;  polling loops of the same length (40 T), one counting while VRTC is high and one while it's low, over
;  8 frames from a rising edge, so the share doesn't depend on the CPU clock or memory waits.
;    1 80x20 (BASIC's screen): the share of VRTC high, in 10000ths
;    2 80x25, set up as BASIC's WIDTH does it (the screen modes page's MDSET): the same
;    3 the VRTC interrupt (level 1, E6h = 02h): the handler reads port 40h first thing; VRTC should be
;      high already in each of 8 frames (after one retrace, so a request BASIC left waiting is out of
;      the way). Then it counts with the same loop until VRTC falls, which
;      should come to check 1's count less the time taken to reach the handler (0-40 turns over 8).
;    IRES+A0h  1: turns high, low, share (2 bytes each); +A6h 2: the same; +ACh 3: frames with VRTC
;    high at the interrupt; +ADh interrupts; +AEh-AFh turns high in the handler; +BEh runs; +BFh AAh
; ---------------------------------------------------------------------------

FRES    equ IRES+0A0h

vtpage: di
        ld sp,0C000h
        ld hl,FRES+1Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,FRES
        ld b,30
vtclr:  ld (hl),0FFh
        inc hl
        djnz vtclr
        call cls
        ld hl,m_vttitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(FRES+1Eh)
        call hex2

        ; 1: 80x20
        ld a,2
        ld hl,m_vt1
        call qlabel
        push de
        xor a
        call mdset              ; BASIC's 80x20, as BASIC sets it
        call vtmeas
        ld (FRES),hl
        ld (FRES+2),de
        call vtshare
        ld (FRES+4),hl
        pop de
        ld bc,909
        ld a,2
        call vtres

        ; 2: 80x25
        ld a,3
        ld hl,m_vt2
        call qlabel
        push de
        ld a,1
        call mdset
        call vtmeas
        ld (FRES+6),hl
        ld (FRES+8),de
        xor a
        call mdset              ; back to 80x20
        ld hl,(FRES+6)
        ld de,(FRES+8)
        call vtshare
        ld (FRES+0Ah),hl
        pop de
        ld bc,1071
        ld a,3
        call vtres

        ; 3: the VRTC interrupt
        ld hl,vtisr
        ld (IVEC+2),hl          ; level 1
        ld a,IVEC/256
        ld i,a
        im 2
        ld a,1
        ld (vtskip),a           ; a request left waiting (BASIC enables the VRTC level) is taken
        ld a,2                  ; at once: skip interrupts until one whole retrace has gone by
        out (0E6h),a            ; the VRTC only
        out (0E4h),a            ; levels 0-1
        ei
vt3a:   in a,(40h)
        and 20h
        jr z,vt3a
vt3c:   in a,(40h)
        and 20h
        jr nz,vt3c
        di
        xor a
        ld (vtskip),a
        ld (vtn),a
        ld (vthi),a
        ld hl,0
        ld (vtisum),hl
        ei
vt3w:   ld a,(vtn)
        cp 8
        jr c,vt3w
        di
        xor a
        out (0E6h),a
        ld a,(vthi)
        ld (FRES+0Ch),a
        ld a,(vtn)
        ld (FRES+0Dh),a
        ld hl,(vtisum)
        ld (FRES+0Eh),hl
        ld a,4
        ld hl,m_vt3
        call qlabel
        ld a,(vthi)
        ld l,a
        ld h,0
        call decw
        ld hl,m_vtof8
        call print
        ld a,(vthi)
        cp 8
        ld a,4
        call qok
        ld a,5
        ld hl,m_vt4
        call qlabel
        ld hl,(vtisum)
        call decw
        ld hl,m_vtvs
        call print
        ld hl,(FRES)
        call decw
        ld a,')'
        ld (de),a
        ld hl,(FRES)            ; check 1's count less the handler's: 0-40
        ld bc,(vtisum)
        or a
        sbc hl,bc
        ld a,1                  ; NZ: wrong
        jr c,vt3b
        ld bc,41
        sbc hl,bc
        ld a,1
        jr nc,vt3b
        xor a
vt3b:   or a
        ld a,5
        call qok

        ld a,0AAh
        ld (FRES+1Fh),a
        ld hl,m_vtend
        ld de,TV+ROW*7+2
        call print
vtkey:  call getkey
        cp 1Bh
        jp z,menu
        cp ' '
        jp z,vtpage
        jr vtkey

; --- 8 frames from a VRTC rising edge: HL = turns with VRTC high, DE = turns with it low
vtmeas: ld hl,0
        ld de,0
        ld b,20h
        ld c,8
vm0:    in a,(40h)
        and b
        jr nz,vm0
vm1:    in a,(40h)
        and b
        jr z,vm1
vmhi:   in a,(40h)              ; 40 T a turn
        and b
        jr z,vmlo
        inc hl
        jr vmhi
vmlo:   in a,(40h)              ; 40 T a turn
        and b
        jr nz,vmup
        inc de
        jr vmlo
vmup:   dec c
        jr nz,vmhi
        ret

; --- HL = high x 10000 / (high + low), from HL = high, DE = low
vtshare: push hl
        add hl,de
        ld (vtsum),hl
        pop de
        ld bc,10000
        call vmul
        ld bc,(vtsum)
        jp vdiv

; --- DEHL = DE x BC
vmul:   ld hl,0
        ld a,16
vmu1:   add hl,hl
        rl e
        rl d
        jr nc,vmu2
        add hl,bc
        jr nc,vmu2
        inc de
vmu2:   dec a
        jr nz,vmu1
        ret

; --- DEHL = DEHL / BC (BC below 8000h)
vdiv:   ld a,32
        ld (vdcnt),a
        push hl
        ld hl,0
        ex (sp),hl              ; HL = the dividend's low half, the remainder on the stack
vdv1:   add hl,hl
        rl e
        rl d
        ex (sp),hl
        adc hl,hl
        or a
        sbc hl,bc
        jr nc,vdv2
        add hl,bc
        ex (sp),hl
        jr vdv3
vdv2:   ex (sp),hl
        inc l
vdv3:   ld a,(vdcnt)
        dec a
        ld (vdcnt),a
        jr nz,vdv1
        pop bc
        ret

; --- at DE: HL, then " (expect BC)"; OK on row A when within 10
vtres:  push af
        push bc
        push hl
        call decw
        ld hl,m_vtexp
        call print
        pop hl
        pop bc
        push hl
        push bc
        ld h,b
        ld l,c
        call decw
        ld a,')'
        ld (de),a
        pop bc
        pop hl
        or a
        sbc hl,bc
        jr nc,vtr1
        ld a,l
        cpl
        ld l,a
        ld a,h
        cpl
        ld h,a
        inc hl
vtr1:   ld bc,11
        or a
        sbc hl,bc               ; C when within 10
        sbc a,a
        inc a                   ; 0 when within 10
        ld c,a
        pop af
        ld b,a
        ld a,c
        or a
        ld a,b
        jp qok

; --- level 1: the VRTC
vtisr:  push af
        push bc
        push hl
        in a,(40h)              ; first thing
        ld b,a
        ld a,(vtskip)
        or a
        jr nz,vti4
        ld a,b
        and 20h
        jr z,vti1
        ld hl,vthi
        inc (hl)
vti1:   ld hl,(vtisum)
        ld b,20h
vti2:   in a,(40h)              ; the same 40-T loop
        and b
        jr z,vti3
        inc hl
        jr vti2
vti3:   ld (vtisum),hl
        ld hl,vtn
        inc (hl)
vti4:   ld a,2
        out (0E4h),a
        pop hl
        pop bc
        pop af
        ei
        reti

vtn:    db 0
vtskip: db 0
vthi:   db 0
vtisum: dw 0
vtsum:  dw 0
vdcnt:  db 0

m_vttitle: db "M88-Custom test disk - CRTC retrace timing", 0
m_vt1:  db "1 80x20: VRTC high, in 10000", 0
m_vt2:  db "2 80x25: VRTC high, in 10000", 0
m_vt3:  db "3 VRTC interrupt: VRTC high", 0
m_vt4:  db "  then high for (turns)", 0
m_vtexp: db " (expect ", 0
m_vtof8: db " of 8 frames", 0
m_vtvs: db " (check 1: ", 0
m_vtend: db "SPACE: run again   ESC: menu", 0
