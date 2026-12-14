; ---------------------------------------------------------------------------
;  Page A: interrupts
;  The interrupt controller (uPD8214 behind ports E4h and E6h) with the three sources BASIC leaves
;  alone: level 1 the VRTC, level 2 the 1/600 s clock, level 4 the sound chip (timer B). IM 2, I = DFh.
;    E4h: levels below the value are taken (8 or more: all); taking one blocks all until E4h is written again
;    E6h: bit 0 the clock, bit 1 the VRTC, bit 2 the serial port's RXRDY
;    32h bit 7: 1 masks the sound chip's interrupt
;  Results at IRES (E300h; E000h-E0FFh is full):
;    +00h-01h  clock ticks while timer B runs 32 periods with all three on (expect 1418)
;    +02h      VRTC interrupts in that time (133 in BASIC's 80x20 screen); +03h sound interrupts (32)
;    +04h-06h  the order three waiting requests are taken in (01 02 04)
;    +07h-08h  E4h = 2: clock and VRTC interrupts in 30 frames (0, 30)
;    +09h      interrupts in 30 frames when the handler doesn't write E4h (1)
;    +0Ah-0Bh  a VRTC request while E4h = 0: taken before, after E4h = 8 (0, 1)
;    +0Ch      the same, with E6h written 0 and back in between: 1 kept, 0 dropped (information)
;    +0Dh-0Eh  sound interrupts while 32h bit 7 masks it, after it's cleared (0, 1)
;    +0Fh      interrupts on any other level (0)
;    +1Fh      AAh when the run has finished
; ---------------------------------------------------------------------------

IRES    equ 0E300h

itpage: di
        ld sp,0C000h
        ld hl,RES+0Dh
        inc (hl)
        ld hl,IRES
        ld b,32
iclr:   ld (hl),0FFh
        inc hl
        djnz iclr
        xor a
        out (0E6h),a
        ld (istray),a
        in a,(32h)
        ld (ip32),a
        ld hl,ivtab             ; a handler for every level
        ld de,IVEC
        ld bc,16
        ldir
        ld a,IVEC/256
        ld i,a
        im 2
        in a,(OPA)
        inc a
        ld (isnd),a             ; 0: no sound chip
        call cls
        ld hl,m_ititle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RES+0Dh)
        call hex2

        ; 1: E4h = 2 takes levels 0-1 only
        ld a,2
        ld hl,m_i1
        call qlabel
        call izero
        ld a,3                  ; the clock and the VRTC
        ld b,2
        call ion
        ei
        ld b,30
        call waitfr
        call ioff
        ld a,(icnt+4)
        ld (IRES+7),a
        ld a,(icnt+2)
        ld (IRES+8),a
        ld hl,m_iclk
        call print
        ld a,(IRES+7)
        call idec
        ld hl,m_ivrtc
        call print
        ld a,(IRES+8)
        call idec
        ld a,(IRES+7)
        or a
        jr nz,i1f
        ld a,(IRES+8)
        sub 29
        cp 3                    ; 29-31
        jr nc,i1f
        xor a
        jr i1x
i1f:    or 1
i1x:    ld a,2
        call qok

        ; 2: taking one blocks the rest until E4h is written
        ld a,3
        ld hl,m_i2
        call qlabel
        call izero
        ld a,3
        ld b,8
        call ion
        xor a
        ld (iarm),a             ; the handlers leave E4h alone
        ei
        ld b,30
        call waitfr
        call ioff
        ld a,(ilogn)
        ld (IRES+9),a
        call idec
        ld hl,m_itaken
        call print
        ld a,(IRES+9)
        cp 1
        ld a,3
        call qok

        ; 3: a request waits while E4h blocks it
        ld a,4
        ld hl,m_i3
        call qlabel
        call izero
        ld a,2                  ; the VRTC
        ld b,0                  ; E4h = 0: nothing taken
        call ion
        ei
        ld b,2
        call waitfr
        ld a,(ilogn)
        ld (IRES+0Ah),a
        ld a,8
        ld (ie4),a
        out (0E4h),a
        nop
        nop
        ld a,(ilogn)
        ld (IRES+0Bh),a
        call ioff
        ld hl,IRES+0Ah
        call ibefaft
        ld hl,(IRES+0Ah)
        ld de,0100h
        or a
        sbc hl,de
        ld a,4
        call qok

        ; 4: the same with E6h off and on again in between (information)
        ld a,5
        ld hl,m_i4
        call qlabel
        call izero
        ld a,2
        ld b,0
        call ion
        ei
        ld b,2
        call waitfr
i4a:    in a,(40h)              ; past the retrace, so only the latch can still hold it
        and 20h
        jr nz,i4a
        xor a
        out (0E6h),a
        ld a,2
        out (0E6h),a
        ld a,8
        ld (ie4),a
        out (0E4h),a
        nop
        nop
        ld a,(ilogn)
        ld (IRES+0Ch),a
        call ioff
        ld hl,m_ikept
        ld a,(IRES+0Ch)
        or a
        jr nz,i4b
        ld hl,m_idrop
i4b:    call print

        ld a,(isnd)
        or a
        jp nz,i5go
        ld a,6
        ld hl,m_i5
        call qlabel
        ld hl,m_inosnd
        call print
        jp istr

        ; 5: all three on while timer B runs 32 periods
i5go:   ld a,6
        ld hl,m_i5
        call qlabel
        push de
        call izero
        call sunmask
        ld a,3
        ld b,8
        call ion
        call tbstart
        ei
        ld b,0                  ; the VRTC bit last seen
        ld de,300               ; frames before giving up
i5l:    ld a,(icnt+8)
        cp 32
        jr nc,i5d
        in a,(40h)
        and 20h
        cp b
        jr z,i5l
        ld b,a
        or a
        jr z,i5l
        dec de
        ld a,d
        or e
        jr nz,i5l
i5d:    call ioff
        call tbstop
        call smask
        ld hl,(icnt+4)
        ld (IRES),hl
        ld a,(icnt+2)
        ld (IRES+2),a
        ld a,(icnt+8)
        ld (IRES+3),a
        pop de
        call decw
        ld hl,m_iticks
        call print
        ld a,(IRES+2)
        call idec
        ld hl,m_ivr
        call print
        ld a,(IRES+3)
        call idec
        ld hl,m_isnd
        call print
        ld a,(IRES+3)
        cp 32
        jr nz,i5f
        ld a,(IRES+2)
        sub 130
        cp 6                    ; 130-135 (133 at 80x20, 131 at 80x25)
        jr nc,i5f
        ld hl,(IRES)
        ld bc,-1416
        add hl,bc
        ld a,h
        or a
        jr nz,i5f
        ld a,l
        cp 5                    ; 1416-1420
        jr nc,i5f
        xor a
        jr i5x
i5f:    or 1
i5x:    ld a,6
        call qok

        ; 6: three requests waiting at once are taken lowest level first
        ld a,7
        ld hl,m_i6
        call qlabel
        push de
        call izero
        call sunmask
        ld a,3
        ld b,8
        call ion                ; still DI
        call tbstart
i6a:    in a,(40h)              ; a VRTC starts
        and 20h
        jr nz,i6a
i6b:    in a,(40h)
        and 20h
        jr z,i6b
i6c:    in a,(OPA)              ; then timer B overflows, 73.9 ms on: the clock has asked long before
        and 2
        jr z,i6c
        ei
        ld b,0
i6d:    djnz i6d                ; 0.8 ms
        call ioff
        call tbstop
        call smask
        ld hl,ilog
        ld de,IRES+4
        ld bc,3
        ldir
        pop de
        ld hl,IRES+4
        ld b,3
        call qhex
        ld hl,m_iexp6
        call print
        ld hl,IRES+4
        ld de,iord
        ld b,3
        call qcmp
        ld a,7
        call qok

        ; 7: the sound chip's mask, port 32h bit 7
        ld a,8
        ld hl,m_i7
        call qlabel
        call izero
        call smask
        xor a                   ; the clock and the VRTC off: only the sound chip
        ld b,8
        call ion
        call tbstart
        ei
i7a:    in a,(OPA)              ; timer B overflows while masked
        and 2
        jr z,i7a
        ld b,2
        call waitfr
        ld a,(ilogn)
        ld (IRES+0Dh),a
        call sunmask
        nop
        nop
        ld a,(ilogn)
        ld (IRES+0Eh),a
        call ioff
        call tbstop
        call smask
        ld hl,IRES+0Dh
        call ibefaft
        ld hl,(IRES+0Dh)
        ld de,0100h
        or a
        sbc hl,de
        ld a,8
        call qok

istr:   ld a,9
        ld hl,m_istr
        call qlabel
        ld a,(istray)
        ld (IRES+0Fh),a
        call idec
        ld a,(IRES+0Fh)
        or a
        ld a,9
        call qok

        ld a,(ip32)
        out (32h),a
        ld a,0AAh
        ld (IRES+1Fh),a
        ld hl,m_iend
        ld de,TV+ROW*11+2
        call print
ikey:   call getkey
        cp ' '
        jp z,itpage
        cp 1Bh
        jp z,menu
        jr ikey

; --- "before N, after M" from the two bytes at HL, at DE
ibefaft: push hl
        ld hl,m_ibef
        call print
        pop hl
        push hl
        ld a,(hl)
        call idec
        ld hl,m_iaft
        call print
        pop hl
        inc hl
        ld a,(hl)
        jp idec

; --- A in decimal at DE
idec:   ld l,a
        ld h,0
        jp decw

; --- count from nothing
izero:  ld hl,icnt
        ld b,25
iz1:    ld (hl),0
        inc hl
        djnz iz1
        ret

; --- E6h = A, E4h = B (also what the handlers write back); the handlers write E4h
ion:    out (0E6h),a
        ld a,b
        ld (ie4),a
        out (0E4h),a
        ld a,1
        ld (iarm),a
        ret

ioff:   di
        xor a
        out (0E6h),a
        ret

; --- timer B from the start, its flag and interrupt on (NB = 0: 73.86 ms)
tbstart: ld bc,2730h
        call opnw
        ld bc,2600h
        call opnw
        ld bc,2700h + TB_REG
        jp opnw

tbstop: ld bc,2730h
        jp opnw

smask:  ld a,(ip32)
        or 80h
        out (32h),a
        ret

sunmask: ld a,(ip32)
        and 7Fh
        out (32h),a
        ret

; --- the handlers: count each level, log the order, write E4h back
ivtab:  dw ivx, iv1, iv2, ivx, iv4, ivx, ivx, ivx

iv1:    push af
        ld a,1
        jr icom
iv2:    push af
        ld a,2
        jr icom
iv4:    push af
        push bc
        ld bc,2700h + TB_REG    ; clear timer B's flag, or the chip keeps asking
        call opnw
        pop bc
        ld a,4
        jr icom
ivx:    push af
        ld a,(istray)
        inc a
        ld (istray),a
        xor a
icom:   push hl
        push de
        ld e,a
        add a,a
        ld l,a
        ld h,0
        ld a,e
        ld de,icnt
        add hl,de
        inc (hl)
        jr nz,ic1
        inc hl
        inc (hl)
ic1:    ld e,a
        ld a,(ilogn)
        cp 8
        jr nc,ic2
        ld l,a
        inc a
        ld (ilogn),a
        ld h,0
        ld a,e
        ld de,ilog
        add hl,de
        ld (hl),a
ic2:    ld a,(iarm)
        or a
        jr z,ic3
        ld a,(ie4)
        out (0E4h),a
ic3:    pop de
        pop hl
        pop af
        ei
        reti

iarm:   db 0
ie4:    db 0
ip32:   db 0
isnd:   db 0
istray: db 0
icnt:   ds 16, 0                ; interrupts taken on each level (2 bytes each)
ilogn:  db 0
ilog:   ds 8, 0                 ; the levels, in the order taken
iord:   db 1, 2, 4

m_ititle: db "M88-Custom test disk - interrupts", 0
m_i1:   db "1 E4h = 2: levels 0-1 only", 0
m_i2:   db "2 Handler leaves E4h alone", 0
m_i3:   db "3 Request held while E4h = 0", 0
m_i4:   db "4 Same, E6h off/on between", 0
m_i5:   db "5 All on, 32 of timer B", 0
m_i6:   db "6 Three waiting: the order", 0
m_i7:   db "7 Sound masked by 32h bit 7", 0
m_istr: db "  Other levels", 0
m_iclk: db "clock ", 0
m_ivrtc: db ", VRTC ", 0
m_itaken: db " taken (expect 1)", 0
m_ibef: db "before ", 0
m_iaft: db ", after ", 0
m_ikept: db "kept (information)", 0
m_idrop: db "dropped (information)", 0
m_iticks: db " ticks, ", 0
m_ivr:  db " VRTC, ", 0
m_isnd: db " sound", 0
m_iexp6: db " (expect 01 02 04)", 0
m_inosnd: db "no sound chip", 0
m_iend: db "Done. Results at E300h.   SPACE: run again   ESC: menu", 0
