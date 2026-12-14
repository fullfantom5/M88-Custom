; ---------------------------------------------------------------------------
;  Page T: the calendar clock's data out pin (port 40h bit 4), on track 8 after page S
;  The uPD1990A/uPD4990A puts out a 1 Hz square wave (50% duty) on DATA OUT in register hold and, on the uPD4990A,
;  in time read (the uPD1990A gives 0.5 Hz there); in register shift and time set it shows the shift register's
;  lowest bit. Frames are counted by the VRTC (port 40h bit 5).
;    1 register hold: the changes of DATA OUT in 150 frames (2.7 s at 55.4 Hz, 2.4 s at 62.4 Hz): 4-6;
;      the frames from the first change to the last (information: about 28 or 31 for each change between)
;    2 time read: the same, 4-6 (uPD4990A)
;    3 register shift after a time read, no clock: no change in 30 frames (0)
;    4 the seconds read right after DATA OUT rises and right after it falls (information: equal if the second
;      moves on as it rises, one apart if as it falls)
;    E640h-E647h: changes (hold), frames (low, high), changes (time read), changes (shift), seconds after the
;    rise, after the fall, waits that timed out; +3Eh runs, +3Fh AAh at the end
; ---------------------------------------------------------------------------

TRES    equ 0E640h

tcpage: di
        ld sp,0C000h
        ld hl,TRES+3Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,TRES
        ld b,3Eh
tcclr:  ld (hl),0FFh
        inc hl
        djnz tcclr
        xor a
        ld (TRES+7),a
        call cls
        ld hl,m_tctitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(TRES+3Eh)
        call hex2
        ld hl,m_tcwait
        ld de,TV+ROW*2+2
        call print

        xor a                   ; 1: register hold
        call kcmd
        ld b,150
        call tcount
        ld (TRES+0),a
        ld (TRES+1),hl
        ld a,3                  ; 2: time read
        call kcmd
        ld b,150
        call tcount
        ld (TRES+3),a
        ld a,1                  ; 3: register shift, no clock
        call kcmd
        ld b,30
        call tcount
        ld (TRES+4),a
        xor a                   ; 4: back to register hold; the seconds as DATA OUT rises, then falls
        call kcmd
        ld c,10h
        call tqedge
        call kread
        ld a,(kbuf)
        ld (TRES+5),a
        ld c,00h
        call tqedge
        call kread
        ld a,(kbuf)
        ld (TRES+6),a

        ld de,TV+ROW*2+2
        call clrfield
        ld hl,m_tc1             ; 1
        ld a,2
        call tclab
        ld a,(TRES+0)
        call tcdec
        ld hl,m_tc46
        call print
        ld a,(TRES+0)
        call tc46
        ld a,2
        call qok
        ld hl,m_tc1b
        ld a,3
        call tclab
        ld hl,(TRES+1)
        call decw
        ld hl,m_tcinfo
        call print
        ld hl,m_tc2             ; 2
        ld a,4
        call tclab
        ld a,(TRES+3)
        call tcdec
        ld hl,m_tc46
        call print
        ld a,(TRES+3)
        call tc46
        ld a,4
        call qok
        ld hl,m_tc3             ; 3
        ld a,5
        call tclab
        ld a,(TRES+4)
        call tcdec
        ld hl,m_tc0
        call print
        ld a,(TRES+4)
        or a
        ld a,5
        call qok
        ld hl,m_tc4             ; 4
        ld a,6
        call tclab
        ld a,(TRES+5)
        call hex2
        inc de
        ld a,(TRES+6)
        call hex2
        inc de
        ld hl,m_tcnone
        ld a,(TRES+7)
        or a
        jr nz,tc5
        ld hl,m_tcrise
        ld a,(TRES+5)
        ld b,a
        ld a,(TRES+6)
        cp b
        jr z,tc5
        ld hl,m_tcfall
tc5:    call print

        ld a,0AAh
        ld (TRES+3Fh),a
        ld hl,m_kfend
        ld de,TV+ROW*14+2
        call print
tckey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,tcpage
        jr tckey

; --- the label at HL on row A, DE = column 34 of that row
tclab:  push af
        ld b,2
        call rowcol
        call print
        pop af
        ld b,34
        jp rowcol

; --- A in decimal at DE
tcdec:  ld l,a
        ld h,0
        jp decw

; --- Z when A is 4-6
tc46:   sub 4
        cp 3
        jr nc,tc46b
        xor a
        ret
tc46b:  or 1
        ret

; --- the changes of DATA OUT in B frames: A = how many; HL = the frames from the first change to the last
tcount: ld hl,0                 ; frames so far
        ld (tcfst),hl
        ld (tclst),hl
        ld c,0                  ; changes
        in a,(40h)
        and 30h
        ld d,a
tcn1:   in a,(40h)
        and 30h
        ld e,a
        xor d
        bit 4,a
        jr z,tcn2
        inc c                   ; a change: the frame of the first and the last
        ld (tclst),hl
        push af
        ld a,c
        dec a
        jr nz,tcn1b
        ld (tcfst),hl
tcn1b:  pop af
tcn2:   ld d,e
        and 20h                 ; VRTC changed
        jr z,tcn1
        bit 5,e
        jr z,tcn1               ; it fell
        inc hl
        dec b
        jr nz,tcn1
        ld hl,(tclst)
        ld de,(tcfst)
        or a
        sbc hl,de
        ld a,c
        ret

; --- until DATA OUT goes to C (10h: high, 00h: low) from the other level, 150 frames at most (then a timeout)
tqedge:  ld b,150
        in a,(40h)
        and 20h
        ld (tcv),a
tqe1:    call tqpoll              ; while it is at C
        jr c,tqto
        ld a,e
        and 10h
        cp c
        jr z,tqe1
tqe2:    call tqpoll              ; then until it is at C again
        jr c,tqto
        ld a,e
        and 10h
        cp c
        jr nz,tqe2
        ret
tqto:   ld hl,TRES+7
        inc (hl)
        ret

; --- E = port 40h; B counts the frames down (VRTC rising): carry when it reaches 0
tqpoll:  in a,(40h)
        ld e,a
        and 20h
        ld hl,tcv
        cp (hl)
        ld (hl),a
        jr z,tqp1
        or a
        jr z,tqp1
        dec b
        jr nz,tqp1
        scf
        ret
tqp1:    or a
        ret

tcfst:  dw 0
tclst:  dw 0
tcv:    db 0

m_tctitle: db "M88-Custom test disk - calendar clock data out", 0
m_tcwait: db "Counting for about 6 seconds...", 0
m_tc1:  db "1 Register hold: 1 Hz changes", 0
m_tc1b: db "  first to last change, frames", 0
m_tc2:  db "2 Time read: 1 Hz (uPD4990A)", 0
m_tc3:  db "3 Register shift: steady", 0
m_tc4:  db "4 Seconds after rise, fall", 0
m_tc46: db " (expect 4-6)", 0
m_tc0:  db " (expect 0)", 0
m_tcinfo: db " (information)", 0
m_tcrise: db "moves as it rises", 0
m_tcfall: db "moves as it falls", 0
m_tcnone: db "no edge (timeout)", 0
