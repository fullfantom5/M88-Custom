; ---------------------------------------------------------------------------
;  Page L: the USART (uPD8251) on the tape interface
;  Ports 20h (data) and 21h (mode, command / status). Port 30h bits 4-5 = 00 (tape 600 baud) or 01 (tape
;  1200 baud: BASIC's mode bytes CEh and 4Eh, x16, so the clock is 16 x the baud rate); bit 3, the motor, stays off.
;  Status: bit 0 TxRDY (the buffer is free), bit 1 RxRDY, bit 2 TxEMPTY (nothing left to send), bits 3-5 errors.
;    1 status after an internal reset, mode CEh, command 00h (05h)
;    2 transmitter off: status after a write, 2 frames later, then 3 frames after TxEN (00 00 05)
;    3 transmitter on: status once the first byte has left the buffer, right after a second write, 3 frames
;      later (01 00 05: the 8251 holds one byte while it sends another)
;    4 a write after an internal reset and a new mode, no command: status 2 frames later (00: the reset turns
;      the transmitter off)
;    5-9 bytes sent in 60 frames, the buffer kept full from before the first frame: 1200 baud CEh (8 bits, 2 stop), 4Eh (1 stop),
;      600 baud CEh, 1200 baud CFh (x64: a quarter of the rate), 1200 baud BAh (7 bits, even parity, 1.5 stop)
;    RES2+80h-87h the statuses, +88h-91h the counts (16 bits), +BEh runs, +BFh AAh at the end
; ---------------------------------------------------------------------------

URES    equ RES2+80h

ulpage: di
        ld sp,0C000h
        ld hl,URES+3Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,URES
        ld b,62
ulclr:  ld (hl),0FFh
        inc hl
        djnz ulclr
        call cls
        ld hl,m_ultitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(URES+3Eh)
        call hex2
        ld a,10h                ; tape, 1200 baud
        call ul30

        ; 1
        call ulreset
        ld a,0CEh
        out (21h),a
        xor a
        out (21h),a
        in a,(21h)
        and 3Fh
        ld (URES),a

        ; 2: transmitter off
        ld a,55h
        out (20h),a
        in a,(21h)
        and 07h
        ld (URES+1),a
        ld b,2
        call waitfr
        in a,(21h)
        and 07h
        ld (URES+2),a
        ld a,11h                ; TxEN, error reset
        out (21h),a
        ld b,3
        call waitfr
        in a,(21h)
        and 07h
        ld (URES+3),a

        ; 3: transmitter on
        ld a,55h
        out (20h),a
        call ulrdy
        in a,(21h)
        and 07h
        ld (URES+4),a
        ld a,55h
        out (20h),a
        in a,(21h)
        and 07h
        ld (URES+5),a
        ld b,3
        call waitfr
        in a,(21h)
        and 07h
        ld (URES+6),a

        ; 4: an internal reset turns the transmitter off
        ld a,11h
        out (21h),a
        call ulreset
        ld a,0CEh
        out (21h),a
        ld a,55h
        out (20h),a
        ld b,2
        call waitfr
        in a,(21h)
        and 07h
        ld (URES+7),a

        ; 5-9: bytes in 60 frames
        ld hl,ulcfg
        ld de,URES+8
ul5:    ld a,(hl)
        cp 0FFh
        jr z,ul6
        push de
        call ul30
        inc hl
        call ulreset
        ld a,(hl)
        out (21h),a
        inc hl
        ld a,11h
        out (21h),a
        push hl
        call ulcount
        ld b,h
        ld c,l
        pop hl
        pop de
        ex de,hl
        ld (hl),c
        inc hl
        ld (hl),b
        inc hl
        ex de,hl
        jr ul5

ul6:    call ulreset            ; quiet again, as BASIC's port 30h
        ld a,0CEh
        out (21h),a
        xor a
        out (21h),a
        ld a,(B30)
        out (30h),a

        ld hl,ultab             ; rows 2-5
ul7:    ld a,(hl)
        or a
        jr z,ul8
        ld (urow),a
        inc hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld a,(hl)
        ld (uoff),a
        inc hl
        ld a,(hl)
        ld (ucnt),a
        inc hl
        ld c,(hl)
        inc hl
        ld b,(hl)
        inc hl
        push hl
        push bc
        ex de,hl
        ld a,(urow)
        ld b,2
        call rowcol
        call print
        ld a,(urow)
        ld b,32
        call rowcol
        call ulmeas
        ld a,(ucnt)
        ld b,a
        call qhex
        dec de
        ld hl,m_vtexp
        call print
        pop hl
        push hl
        ld a,(ucnt)
        ld b,a
        call qhex
        dec de
        ld a,')'
        ld (de),a
        pop de
        call ulmeas
        ld a,(ucnt)
        ld b,a
        call qcmp
        ld a,(urow)
        call qok
        pop hl
        jr ul7

ul8:    ld a,6                  ; rows 6-10: the counts, within 1
        ld (urow),a
        ld hl,URES+8
        ld (uptr),hl
        ld hl,ulx5
        ld (uexp),hl
        ld hl,m_ul5
ul9:    ld a,(hl)
        or a
        jr z,ul11
        push hl
        ld a,(urow)
        ld b,2
        call rowcol
        pop hl
        call print
        inc hl                  ; the next label
        push hl
        ld a,(urow)
        ld b,32
        call rowcol
        ld hl,(uptr)
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        push hl
        call decw
        ld hl,m_vtexp
        call print
        ld hl,(uexp)
        ld a,(hl)
        ld l,a
        ld h,0
        call decw
        ld a,')'
        ld (de),a
        pop hl                  ; the count - expected + 1, in 0..2
        ld bc,(uexp)
        ld a,(bc)
        inc bc
        ld (uexp),bc
        ld c,a
        ld b,0
        or a
        sbc hl,bc
        inc hl
        ld a,h
        or a
        jr nz,ul10
        ld a,l
        cp 3
ul10:   ccf                     ; NC (OK) when H = 0 and L < 3
        sbc a,a                 ; 0 when OK
        or a
        ld a,(urow)
        call qok
        ld hl,(uptr)
        inc hl
        inc hl
        ld (uptr),hl
        ld hl,urow
        inc (hl)
        pop hl
        jr ul9

ul11:   ld a,0AAh
        ld (URES+3Fh),a
        ld hl,m_ulend
        ld de,TV+ROW*12+2
        call print
ulkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,ulpage
        jr ulkey

; --- port 30h: BASIC's value with bits 3-5 (motor, USART) from A
ul30:   push bc
        ld b,a
        ld a,(B30)
        and 0C7h
        or b
        out (30h),a
        pop bc
        ret

; --- the 8251's reset sequence (as BASIC's): three 00h, then 40h; the next byte is a mode
ulreset: xor a
        out (21h),a
        out (21h),a
        out (21h),a
        ld a,40h
        out (21h),a
        ret

; --- until TxRDY, or about 0.2 s
ulrdy:  push bc
        ld bc,0
ulr1:   in a,(21h)
        rrca
        jr c,ulr2
        dec bc
        ld a,b
        or c
        jr nz,ulr1
ulr2:   pop bc
        ret

; --- bytes written in 60 frames, each when TxRDY; the count starts at a VRTC rising edge, with the
;     transmitter already busy; HL = the count
ulcount: ld hl,0
        ld e,61
        in a,(40h)
        and 20h
        ld d,a
ulc1:   in a,(21h)
        rrca
        jr nc,ulc2
        ld a,55h
        out (20h),a
        inc hl
ulc2:   in a,(40h)
        and 20h
        cp d
        jr z,ulc1
        ld d,a
        or a
        jr z,ulc1               ; VRTC fell
        dec e
        ld a,e
        cp 60
        jr nz,ulc3
        ld hl,0                 ; the first edge: count from here
ulc3:   or a
        jr nz,ulc1
        ret

; --- HL = URES + UOFF
ulmeas: ld a,(uoff)
        ld hl,URES
        add a,l
        ld l,a
        ret nc
        inc h
        ret

urow:   db 0
uoff:   db 0
ucnt:   db 0
uptr:   dw 0
uexp:   dw 0

; port 30h bits, mode
ulcfg:  db 10h, 0CEh
        db 10h, 4Eh
        db 00h, 0CEh
        db 10h, 0CFh
        db 10h, 0BAh
        db 0FFh
; 60 frames are 1.062 s in BASIC's 20-row mode: 11, 10, 22, 44 and 10.5 bit times of 1/1200 s
ulx5:   db 116, 127, 58, 29, 121

; row, label, offset, bytes, expected
ultab:  db 2
        dw m_ul1
        db 0, 1
        dw ulx1
        db 3
        dw m_ul2
        db 1, 3
        dw ulx2
        db 4
        dw m_ul3
        db 4, 3
        dw ulx3
        db 5
        dw m_ul4
        db 7, 1
        dw ulx4
        db 0
ulx1:   db 05h
ulx2:   db 00h, 00h, 05h
ulx3:   db 01h, 00h, 05h
ulx4:   db 00h

m_ultitle: db "M88-Custom test disk - USART (tape)", 0
m_ul1:  db "1 Status after reset", 0
m_ul2:  db "2 TxEN off: write, 2 fr, on", 0
m_ul3:  db "3 TxEN on: sent, 2nd, end", 0
m_ul4:  db "4 Write after reset + mode", 0
m_ul5:  db "5 1200 CEh: bytes/60 fr", 0
        db "6 1200 4Eh (1 stop)", 0
        db "7 600 CEh", 0
        db "8 1200 CFh (x64)", 0
        db "9 1200 BAh (7E, 1.5 stop)", 0
        db 0
m_ulend: db "SPACE: run again   ESC: menu", 0
