; ---------------------------------------------------------------------------
;  Page X: memory wait states, on track 9 after page W
;  A loop of 16 reads (LD A,(HL) x 16, INC DE, IN A,(40h), AND 20h, JP cc: 146 T without waits) is counted in
;  vertical retrace and in display (port 40h bit 5) over 32 frames, for each kind of memory. Against the count
;  for main RAM the reads' waits are worked out in tenths: 10 x 146 x (main - this) / (16 x this).
;    1 main RAM at B000h (the reference: 0.0)
;    2 F100h, high-speed RAM (32h bit 4 = 0)
;    3 F100h, main RAM (32h bit 4 = 1)
;    4 graphics memory at C100h, plane 0 by port 5Ch
;    5 graphics memory at C100h through the ALU (32h bit 6, 35h = 80h)
;    6 as 4 with the graphics display off (31h bit 3 = 0)
;  The code is fetched from main RAM, so at 4 MHz the loop is 146 T as it stands. At 8 MHz main RAM waits too
;  and the figures are relative to it (information). The FH measurements (MiSTer PC88 core, 4 MHz, 24 kHz) are
;  shown beside them: no waits but the graphics memory's while the screen is drawn, 1.5 a read on average.
;  At 4 MHz a row is OK within 0.2 of them.
;    E880h + 6n: the retrace count, the display count (words), the waits in tenths (signed): retrace, display
;    E8A4h port 6Eh, E8A5h port 40h, +3Eh runs, +3Fh AAh at the end
; ---------------------------------------------------------------------------

XWRES   equ 0E880h
XWF     equ 32                  ; frames counted

xwpage: di
        ld sp,0C000h
        ld hl,XWRES+3Eh         ; runs (main zeroes it)
        inc (hl)
        call cls
        ld hl,m_xwtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(XWRES+3Eh)
        call hex2
        ld hl,xwhtab            ; the headings
xh1:    ld a,(hl)
        or a
        jr z,xh2
        ld c,a
        inc hl
        ld b,(hl)
        inc hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        push hl
        ex de,hl
        ld a,c
        call rowcol
        call print
        pop hl
        jr xh1
xh2:    ld hl,m_xwrun
        ld de,TV+ROW*14+2
        call print
        ld a,(B31)
        ld (xw31),a
        in a,(32h)
        ld (xw32),a
        in a,(6Eh)
        ld (XWRES+24h),a
        in a,(40h)
        ld (XWRES+25h),a

        ld hl,xwbuf             ; the six kinds
        ld (xwout),hl
        ld hl,0B000h            ; 1 main RAM
        call xwmeas
        ld a,(xw32)             ; 2 high-speed RAM
        and 0EFh
        out (32h),a
        ld hl,0F100h
        call xwmeas
        ld a,(xw32)             ; 3 main RAM at F100h
        or 10h
        out (32h),a
        ld hl,0F100h
        call xwmeas
        ld a,(xw32)
        and 0BFh
        out (32h),a
        out (5Ch),a             ; 4 plane 0
        ld hl,0C100h
        call xwmeas
        out (5Fh),a
        ld a,(xw32)             ; 5 the ALU
        or 40h
        out (32h),a
        ld a,80h
        out (35h),a
        ld hl,0C100h
        call xwmeas
        xor a
        out (35h),a
        ld a,(xw32)
        and 0BFh
        out (32h),a
        ld a,(xw31)             ; 6 plane 0, graphics off
        or 02h
        and 0F7h
        out (31h),a
        out (5Ch),a
        ld hl,0C100h
        call xwmeas
        out (5Fh),a
        ld a,(xw31)
        or 02h
        out (31h),a
        ld a,(xw32)
        out (32h),a
        ld hl,xwbuf             ; main RAM is back
        ld de,XWRES
        ld bc,24h
        ldir

        ld hl,XWRES             ; the waits against row 1's counts
        ld b,6
xw1:    push bc
        push hl
        ld e,(hl)               ; retrace
        inc hl
        ld d,(hl)
        ld (xwx),de
        ld de,(XWRES+0)
        call xwwait
        pop hl
        push hl
        ld bc,4
        add hl,bc
        ld (hl),a
        pop hl
        push hl
        inc hl
        inc hl
        ld e,(hl)               ; display
        inc hl
        ld d,(hl)
        ld (xwx),de
        ld de,(XWRES+2)
        call xwwait
        pop hl
        push hl
        ld bc,5
        add hl,bc
        ld (hl),a
        pop hl
        ld bc,6
        add hl,bc
        pop bc
        djnz xw1

        ld de,TV+ROW*14+2       ; the rows
        call clrfield
        ld hl,XWRES
        ld bc,xwltab
        ld a,3
xw2:    push af
        push bc
        push hl
        ld (xwrow),a
        ld a,(bc)               ; the label
        ld l,a
        inc bc
        ld a,(bc)
        ld h,a
        ld a,(xwrow)
        ld b,2
        call rowcol
        call print
        pop hl
        push hl
        ld a,(xwrow)
        ld b,26
        call rowcol
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        call decw
        pop hl
        push hl
        ld a,(xwrow)
        ld b,33
        call rowcol
        inc hl
        inc hl
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        call decw
        pop hl
        push hl
        ld a,(xwrow)
        ld b,44
        call rowcol
        ld bc,4
        add hl,bc
        ld a,(hl)
        call xwprt
        pop hl
        push hl
        ld a,(xwrow)
        ld b,52
        call rowcol
        ld bc,5
        add hl,bc
        ld a,(hl)
        call xwprt
        pop hl
        pop bc
        push bc
        push hl
        inc bc
        inc bc
        ld a,(bc)               ; the FH figures
        ld l,a
        inc bc
        ld a,(bc)
        ld h,a
        ld a,(xwrow)
        ld b,60
        call rowcol
        call print
        pop hl
        ld a,(XWRES+24h)        ; at 4 MHz: OK within 0.2 of the FH figures
        rla
        jr nc,xw4
        push hl
        ld bc,4
        add hl,bc
        ld a,(xwrow)
        sub 3
        add a,a
        ld e,a
        ld d,0
        push hl
        ld hl,xwexp
        add hl,de
        ex de,hl
        pop hl
        ld a,(de)
        sub (hl)
        call xwtol
        jr nz,xw5
        inc de
        inc hl
        ld a,(de)
        sub (hl)
        call xwtol
xw5:    ld a,(xwrow)
        call qok
        pop hl
xw4:
        ld bc,6
        add hl,bc
        pop bc
        inc bc
        inc bc
        inc bc
        inc bc
        pop af
        inc a
        cp 9
        jp nz,xw2
        ld a,10                 ; the clock and port 40h
        ld b,2
        call rowcol
        ld hl,m_xwp
        call print
        ld hl,XWRES+24h
        ld b,2
        call qhex
        ld hl,m_xw8
        ld a,(XWRES+24h)
        rla
        jr nc,xw3
        ld hl,m_xw4
xw3:    call print

        ld a,0AAh
        ld (XWRES+3Fh),a
        ld hl,m_kfend
        ld de,TV+ROW*14+2
        call print
xwkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,xwpage
        jr xwkey

; --- the loops at HL counted over XWF frames: retrace and display words to (XWOUT), which moves on 6
xwmeas: ld de,0
        ld (xwcr),de
        ld (xwcd),de
        ld a,XWF
        ld (xwn),a
xm1:    in a,(40h)              ; to the start of a retrace
        and 20h
        jr nz,xm1
xm2:    in a,(40h)
        and 20h
        jr z,xm2
xm3:    ld de,0
xmr:    ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        inc de
        in a,(40h)
        and 20h
        jp nz,xmr
        push hl
        ld hl,(xwcr)
        add hl,de
        ld (xwcr),hl
        pop hl
        ld de,0
xmd:    ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        ld a,(hl)
        inc de
        in a,(40h)
        and 20h
        jp z,xmd
        push hl
        ld hl,(xwcd)
        add hl,de
        ld (xwcd),hl
        pop hl
        ld a,(xwn)
        dec a
        ld (xwn),a
        jr nz,xm3
        ld hl,(xwout)           ; to xwbuf: C000h-FFFFh may be switched
        ld de,(xwcr)
        ld (hl),e
        inc hl
        ld (hl),d
        inc hl
        ld de,(xwcd)
        ld (hl),e
        inc hl
        ld (hl),d
        inc hl
        inc hl
        inc hl
        ld (xwout),hl
        ret

; --- A = the waits a read in tenths, signed: 365 x (DE - (XWX)) / 4 / (XWX), rounded; 7Fh when (XWX) is 0
xwwait: ld hl,(xwx)
        ld a,h
        or l
        ld a,7Fh
        ret z
        ex de,hl                ; HL = the reference
        ld de,(xwx)
        or a
        sbc hl,de
        ld a,0
        jr nc,xww1
        ld a,h                  ; negative: the size, and a mark
        cpl
        ld h,a
        ld a,l
        cpl
        ld l,a
        inc hl
        ld a,1
xww1:   ld (xwneg),a
        ex de,hl                ; DE = the difference
        ld bc,365
        ld hl,0
        xor a
xww2:   add hl,de               ; A:HL = DE x 365
        adc a,0
        push af
        dec bc
        ld a,b
        or c
        jr z,xww3
        pop af
        jr xww2
xww3:   pop af
        srl a                   ; / 4
        rr h
        rr l
        srl a
        rr h
        rr l
        ld de,(xwx)             ; + half the divisor
        srl d
        rr e
        add hl,de
        adc a,0
        ld de,(xwx)
        ld c,0
xww4:   or a                    ; / (XWX)
        sbc hl,de
        sbc a,0
        jr c,xww5
        inc c
        bit 7,c
        jr z,xww4
        ld c,7Fh
xww5:   ld a,(xwneg)
        or a
        ld a,c
        ret z
        neg
        ret

; --- Z when A is -2..2
xwtol:  add a,2
        cp 5
        jr nc,xwt1
        xor a
        ret
xwt1:   or 1
        ret

; --- A (tenths, signed) at DE as -d.d
xwprt:  bit 7,a
        jr z,xwp1
        neg
        ld c,a
        ld a,'-'
        ld (de),a
        inc de
        ld a,c
xwp1:   ld c,0
xwp2:   cp 10
        jr c,xwp3
        sub 10
        inc c
        jr xwp2
xwp3:   push af
        ld a,c
        call tcdec
        ld a,'.'
        ld (de),a
        inc de
        pop af
        add a,'0'
        ld (de),a
        inc de
        ret

xw31:   db 0
xw32:   db 0
xwn:    db 0
xwrow:  db 0
xwneg:  db 0
xwcr:   dw 0
xwcd:   dw 0
xwx:    dw 0
xwout:  dw 0

xwbuf:  ds 24h

; headings: row, column, text; 0 ends
xwhtab: db 2, 2
        dw m_xwh1
        db 1, 26
        dw m_xwh2
        db 2, 26
        dw m_xwvr
        db 2, 33
        dw m_xwdi
        db 1, 44
        dw m_xwh3
        db 2, 44
        dw m_xwvr
        db 2, 52
        dw m_xwdi
        db 1, 60
        dw m_xwh4
        db 2, 60
        dw m_xwh5
        db 0
; rows: label, the FH figures
xwltab: dw m_xwl1, m_xwf0
        dw m_xwl2, m_xwf0
        dw m_xwl3, m_xwf0
        dw m_xwl4, m_xwf1
        dw m_xwl5, m_xwf1
        dw m_xwl6, m_xwf0

m_xwtitle: db "M88-Custom test disk - memory wait states", 0
m_xwh1: db "Reads from", 0
m_xwh2: db "Loops", 0
m_xwh3: db "Waits a read", 0
m_xwh4: db "FH, 4 MHz", 0
m_xwh5: db "VRTC  disp", 0
m_xwvr: db "VRTC", 0
m_xwdi: db "disp", 0
m_xwl1: db "1 Main RAM B000h", 0
m_xwl2: db "2 F100h high-speed RAM", 0
m_xwl3: db "3 F100h main RAM", 0
m_xwl4: db "4 GVRAM by 5Ch", 0
m_xwl5: db "5 GVRAM by the ALU", 0
m_xwl6: db "6 GVRAM, graphics off", 0
xwexp:  db 0, 0, 0, 0, 0, 0, 0, 15, 0, 15, 0, 0
m_xwf0: db "0.0   0.0", 0
m_xwf1: db "0.0   1.5", 0
m_xwp:  db "Ports 6Eh 40h: ", 0
m_xw4:  db "(4 MHz)", 0
m_xw8:  db "(8 MHz: information)", 0
m_xwrun: db "Counting, 32 frames each...", 0
