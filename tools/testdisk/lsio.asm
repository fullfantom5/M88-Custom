; ---------------------------------------------------------------------------
;  Page S: the 8255s that link the main CPU and the disk unit (ports FCh-FFh on both sides)
;  On track 8 after page R, loaded to 2000h each time S is chosen. Main's port A reads the disk unit's port B and
;  main's port B goes to the disk unit's port A; port C's halves cross (main bit 4+n is the unit's bit n and the
;  unit's bit 4+n is main's bit n). DISK.ROM sets both sides to mode 91h (A in, B out, C high out, C low in).
;  The part from lssrc on runs in the disk unit at 5000h while main runs its side; the two keep step through
;  port C, waiting on levels, never on pulses, and no line is ever driven from both ends:
;    stage 1, both in 91h: main writes B = A5h and sets C bit 7; the unit has written its B = 5Ah, reads its A
;      (A5h) and sets its C bit 7; main reads A (5Ah) and its own B (A5h: an output port reads its latch)
;    stage 2: main goes to 93h (B in; the mode set clears its outputs); the unit sees C bit 3 go to 0 and goes
;      to 81h (A and B out), reads A (00: cleared by the mode set), writes A = 3Ch and B = C3h, reads both back
;      (3C C3) and sets C bits 7 and 6; main reads B (3Ch, the unit's A) and A (C3h), sets C bits 5 and 6 and
;      reads C (6Ch: its own bits 5-6 high, the unit's 6-7 low), then sets bit 7; the unit reads its C (CEh)
;    then the unit goes back to 91h and main does too once it sees that, and the unit returns to DISK.ROM
;    Each wait gives up after about a second and counts it (timeouts: 00). E600h-E617h the results;
;    +3Eh runs, +3Fh AAh at the end
; ---------------------------------------------------------------------------

LRES    equ 0E600h
LSUB    equ 5000h               ; in the disk unit: the program, its results
LSR     equ 4100h

lspage: di
        ld sp,0C000h
        ld hl,LRES+3Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,LRES
        ld b,3Eh
lsclr:  ld (hl),0FFh
        inc hl
        djnz lsclr
        xor a
        ld (LRES+17h),a         ; main's timeouts
        call cls
        ld hl,m_lstitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(LRES+3Eh)
        call hex2
        ld hl,m_kfwait
        ld de,TV+ROW*2+2
        call print

        ld a,0Ch                ; load memory: address, length, the bytes
        call sendcmd
        ld a,LSUB/256
        call sendbyte
        ld a,LSUB&255
        call sendbyte
        ld a,(lssubend-LSUB)/256
        call sendbyte
        ld a,(lssubend-LSUB)&255
        call sendbyte
        ld hl,lssrc
        ld bc,lssubend-LSUB
ls1:    ld a,(hl)
        call sendbyte
        inc hl
        dec bc
        ld a,b
        or c
        jr nz,ls1
        ld a,0Dh                ; execute
        call sendcmd
        ld a,LSUB/256
        call sendbyte
        ld a,LSUB&255
        call sendbyte

        ld a,5Ah                ; 1: a mode set clears the output ports
        out (0FDh),a
        ld a,91h
        out (0FFh),a
        in a,(0FDh)
        ld (LRES+00h),a
        ld a,0A5h               ; stage 1
        out (0FDh),a
        ld a,0Fh                ; C bit 7
        out (0FFh),a
        ld bc,0808h             ; the unit's C bit 7 (main's bit 3)
        call lswait
        in a,(0FCh)
        ld (LRES+01h),a
        in a,(0FDh)
        ld (LRES+02h),a
        ld a,93h                ; stage 2: B in
        out (0FFh),a
        in a,(0FEh)
        and 0F0h
        ld (LRES+03h),a
        ld bc,0404h             ; the unit's C bit 6: it has written A and B
        call lswait
        in a,(0FDh)
        ld (LRES+04h),a
        in a,(0FCh)
        ld (LRES+05h),a
        ld a,0Bh
        out (0FFh),a
        ld a,0Dh
        out (0FFh),a
        in a,(0FEh)
        ld (LRES+06h),a
        ld a,0Fh
        out (0FFh),a
        ld bc,0C00h             ; the unit back in 91h: its C bits 6-7 clear
        call lswait
        ld a,91h
        out (0FFh),a
        ld bc,3000              ; about 20 ms at 4 MHz for the unit to see C bit 7 clear
lsdly:  dec bc
        ld a,b
        or c
        jr nz,lsdly

        ld a,0Bh                ; send memory: the unit's results
        call sendcmd
        ld a,LSR/256
        call sendbyte
        ld a,LSR&255
        call sendbyte
        xor a
        call sendbyte
        ld a,7
        call sendbyte
        ld hl,LRES+10h
        ld b,7
ls2:    call recvbyte
        ld (hl),a
        inc hl
        djnz ls2

        ld de,TV+ROW*2+2
        call clrfield
        ld hl,lstab
ls5:    ld a,(hl)
        or a
        jp z,ls9
        ld (lsrow),a
        inc hl
        ld e,(hl)               ; the label
        inc hl
        ld d,(hl)
        inc hl
        ld a,(hl)               ; the results' offset
        ld (lsoff),a
        inc hl
        ld a,(hl)
        ld (lscnt),a
        inc hl
        ld c,(hl)               ; the expected bytes
        inc hl
        ld b,(hl)
        inc hl
        push hl
        push bc
        ex de,hl
        ld a,(lsrow)
        ld b,2
        call rowcol
        call print
        ld a,(lsrow)
        ld b,32
        call rowcol
        call lsmeas
        ld a,(lscnt)
        ld b,a
        call qhex
        ld a,(lsrow)
        ld b,46
        call rowcol
        ld a,'('
        ld (de),a
        inc de
        pop hl                  ; the expected bytes
        push hl
        ld a,(lscnt)
        ld b,a
        call qhex
        dec de
        ld a,')'
        ld (de),a
        pop de
        call lsmeas
        ld a,(lscnt)
        ld b,a
        call qcmp
        ld a,(lsrow)
        call qok
        pop hl
        jp ls5

ls9:    ld a,0AAh
        ld (LRES+3Fh),a
        ld hl,m_kfend
        ld de,TV+ROW*14+2
        call print
lskey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,lspage
        jr lskey

; --- until (port FEh AND B) = C, or about a second (then one more timeout)
lswait: ld de,0
lsw1:   in a,(0FEh)
        and b
        cp c
        ret z
        dec de
        ld a,d
        or e
        jr nz,lsw1
        ld hl,LRES+17h
        inc (hl)
        ret

; --- HL = LRES + the offset
lsmeas: ld a,(lsoff)
        ld l,a
        ld h,LRES/256
        ret

lsrow:  db 0
lsoff:  db 0
lscnt:  db 0

; row, label, offset in the results, bytes, the expected bytes
lstab:  db 2
        dw m_ls1
        db 00h, 1
        dw lx1
        db 3
        dw m_ls2
        db 01h, 2
        dw lx2
        db 4
        dw m_ls3
        db 03h, 1
        dw lx1
        db 5
        dw m_ls4
        db 04h, 2
        dw lx4
        db 6
        dw m_ls5
        db 06h, 1
        dw lx5
        db 7
        dw m_ls6
        db 10h, 2
        dw lx6
        db 8
        dw m_ls7
        db 12h, 1
        dw lx1
        db 9
        dw m_ls8
        db 13h, 2
        dw lx4
        db 10
        dw m_ls9
        db 15h, 1
        dw lx9
        db 11
        dw m_ls10
        db 16h, 2
        dw lx10
        db 0

lx1:    db 00h
lx2:    db 5Ah, 0A5h
lx4:    db 3Ch, 0C3h
lx5:    db 6Ch
lx6:    db 5Ah, 0A5h
lx9:    db 0CEh
lx10:   db 00h, 00h

m_lstitle: db "M88-Custom test disk - 8255 link to the disk unit", 0
m_ls1:  db "1 Main: B after a mode set", 0
m_ls2:  db "2 Main 91h: A in, B's latch", 0
m_ls3:  db "3 Main 93h: C high after it", 0
m_ls4:  db "4 Main 93h: B in, A in", 0
m_ls5:  db "5 Main C: own 5-6, unit 6-7", 0
m_ls6:  db "6 Unit 91h: B's latch, A in", 0
m_ls7:  db "7 Unit 81h: A after mode set", 0
m_ls8:  db "8 Unit 81h: A's, B's latches", 0
m_ls9:  db "9 Unit C: own 6-7, main 5-7", 0
m_ls10: db "10 Timeouts: unit, main", 0

; ---------------------------------------------------------------------------
;  Runs in the disk unit at LSUB
lssrc:
        phase LSUB
        di
        xor a
        ld (LSR+6),a            ; timeouts
        ld hl,LSR
        ld a,5Ah                ; stage 1, in 91h: B's latch
        out (0FDh),a
        in a,(0FDh)
        ld (hl),a
        inc hl
        ld bc,0808h             ; main's C bit 7 (bit 3 here)
        call sswait
        in a,(0FCh)             ; main's B
        ld (hl),a
        inc hl
        ld a,0Fh                ; C bit 7
        out (0FFh),a
        ld bc,0800h             ; main in 93h: its outputs cleared
        call sswait
        ld a,81h                ; stage 2: A and B out
        out (0FFh),a
        in a,(0FCh)
        ld (hl),a
        inc hl
        ld a,3Ch
        out (0FCh),a
        ld a,0C3h
        out (0FDh),a
        in a,(0FCh)
        ld (hl),a
        inc hl
        in a,(0FDh)
        ld (hl),a
        inc hl
        ld a,0Fh                ; C bit 7, then bit 6
        out (0FFh),a
        ld a,0Dh
        out (0FFh),a
        ld bc,0808h             ; main's bit 7: it has read
        call sswait
        in a,(0FEh)
        ld (hl),a
        ld a,91h                ; back as DISK.ROM had it
        out (0FFh),a
        ld bc,0800h             ; main back in 91h: its bit 7 clear
        call sswait
        ld a,0FFh               ; DISK.ROM's track in its buffer: none
        ld (7F18h),a
        jp 00C1h

; --- until (port FEh AND B) = C, or about a second (then one more timeout)
sswait: push hl
        ld hl,0
ssw1:   in a,(0FEh)
        and b
        cp c
        jr z,ssw2
        dec hl
        ld a,h
        or l
        jr nz,ssw1
        ld a,(LSR+6)
        inc a
        ld (LSR+6),a
ssw2:   pop hl
        ret
lssubend:
        dephase
