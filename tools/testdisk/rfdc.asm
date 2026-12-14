; ---------------------------------------------------------------------------
;  Page R: the disk unit's FDC: Format a Track and deleted data, on drive 2
;  Track 8 of the test disk, which main loads to 2000h each time R is chosen (page O uses 0100h-3FFFh).
;  The part from rfsrc on runs in the disk unit at 5000h (sent with DISK.ROM's 0Ch, run with 0Dh, its
;  results fetched with 0Bh). It drives the FDC directly, drive 2, cylinder 36 side 1 (track 73 of the
;  disk in drive 2, which this page formats again each run):
;    1 Recalibrate, Sense Interrupt Status (ST0 21h, cylinder 0); Seek 36, the same (21h, 24h)
;    2 Format a Track, MFM, N 3 (1024 bytes), 5 sectors, gap 74h, filler E5h, the IDs (C H R N)
;      24 01 01 03, 24 01 03 03, 24 01 05 03, 50 01 02 03, 24 01 04 03: ST0 05h ST1 00 ST2 00 (the C H R N
;      of the result mean nothing after a format, shown only)
;    3 Read ID 5 times: ST0 ST1 ST2 of the first, the 5 Rs turned round to start at 1 (they come in the
;      order written: 1 3 5 2 4) and the C of sector 2 (50h)
;    4 Read Data of sector 1 (EOT 1), TC after 1024 bytes: ST0 ST1 ST2, bytes (0400h), bytes not E5h (0),
;      C+1 H R=1 N
;    5 Read Data of C 50h R 2: the C in the ID is what counts, not the cylinder the head is on
;    6 Read Data of C 24h R 2, which isn't there: ST0 45h ST1 04h (no data) ST2 10h (a C that differs), none
;    7 Write Deleted Data to sector 4 (5Ah) and Write Data to sector 5 (A5h), TC after 1024 bytes
;    8 Read Data from sector 4 to EOT 5 with SK = 0, no TC: the FDC reads the deleted sector, sets CM (ST2
;      40h) and stops there, normal end: 1024 bytes of 5Ah. The C H R N are shown only
;    9 Read Deleted Data of sector 4, TC: no CM, 1024 bytes of 5Ah
;   10 Read Deleted Data from sector 3 (normal data) to EOT 5, SK = 0, no TC: CM, stops after sector 3
;   11 Read Data from sector 4 to EOT 5 with SK = 1, TC after 1024 bytes: sector 4 skipped, sector 5 read
;      (A5h), CM set
;    One row a test; the expected bytes of a WRONG row are shown under them (-- not checked).
;    E700h+00h-88h what the disk unit found, +90h-98h check 3; +FEh runs, +FFh AAh at the end
; ---------------------------------------------------------------------------

RRES    equ 0E700h
RSUB    equ 5000h               ; in the disk unit: the program,
RBUF    equ 4000h               ; the data read,
RSR     equ 4C00h               ; the results
RSCR    equ 4BF0h
RLEN    equ 89h

rfpage: di
        ld sp,0C000h
        ld hl,RRES+0FEh         ; runs (main zeroes it)
        inc (hl)
        ld hl,RRES
        ld b,0FEh
rfclr:  ld (hl),0FFh
        inc hl
        djnz rfclr
        call cls
        ld hl,m_rftitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RRES+0FEh)
        call hex2
        ld hl,m_kfwait
        ld de,TV+ROW*2+2
        call print

        ld a,0Ch                ; load memory: address, length, the bytes
        call sendcmd
        ld a,RSUB/256
        call sendbyte
        ld a,RSUB&255
        call sendbyte
        ld a,(rfsubend-RSUB)/256
        call sendbyte
        ld a,(rfsubend-RSUB)&255
        call sendbyte
        ld hl,rfsrc
        ld bc,rfsubend-RSUB
rf1:    ld a,(hl)
        call sendbyte
        inc hl
        dec bc
        ld a,b
        or c
        jr nz,rf1
        ld a,0Dh                ; execute
        call sendcmd
        ld a,RSUB/256
        call sendbyte
        ld a,RSUB&255
        call sendbyte
        ld a,0Bh                ; send memory (waits until the program is back in DISK.ROM)
        call sendcmd
        ld a,RSR/256
        call sendbyte
        ld a,RSR&255
        call sendbyte
        xor a
        call sendbyte
        ld a,RLEN
        call sendbyte
        ld hl,RRES
        ld b,RLEN
rf2:    call recvbyte
        ld (hl),a
        inc hl
        djnz rf2

        ; 3: ST0 ST1 ST2 of the first Read ID, the Rs from R = 1 on, the C of R = 2
        ld hl,RRES+0Bh
        ld de,RRES+90h
        ld bc,3
        ldir
        ld c,0                  ; the Read ID with R = 1 (0 when none)
        ld hl,RRES+10h
rfa1:   ld a,(hl)
        dec a
        jr z,rfa2
        ld a,l
        add a,7
        ld l,a
        inc c
        ld a,c
        cp 5
        jr nz,rfa1
        ld c,0
rfa2:   ld b,5
rfa3:   ld a,c
        add a,a
        add a,a
        add a,a
        sub c
        add a,10h
        ld l,a
        ld h,RRES/256
        ld a,(hl)
        ld (de),a
        inc de
        inc c
        ld a,c
        cp 5
        jr nz,rfa4
        ld c,0
rfa4:   djnz rfa3
        ld a,0FFh
        ld (de),a
        ld hl,RRES+10h
        ld b,5
rfa5:   ld a,(hl)
        cp 2
        jr nz,rfa6
        dec hl
        dec hl
        ld a,(hl)
        ld (de),a
        inc hl
        inc hl
rfa6:   ld a,l
        add a,7
        ld l,a
        djnz rfa5

        ld de,TV+ROW*2+2
        call clrfield
        ld a,14
        ld (rfwr),a
        ld hl,rftab
rf5:    ld a,(hl)
        or a
        jp z,rf9
        ld (rfrow),a
        inc hl
        ld e,(hl)               ; the label
        inc hl
        ld d,(hl)
        inc hl
        ld (rflab),de
        ld a,(hl)               ; the results' offset
        ld (rfoff),a
        inc hl
        ld a,(hl)               ; bytes shown
        ld (rfn),a
        inc hl
        ld a,(hl)               ; bytes checked
        ld (rfnc),a
        inc hl
        ld c,(hl)               ; the expected bytes
        inc hl
        ld b,(hl)
        inc hl
        push hl
        ld (rfexp),bc
        ex de,hl
        ld a,(rfrow)
        ld b,2
        call rowcol
        call print
        ld a,(rfrow)
        ld b,22
        call rowcol
        call rfmeas
        ld a,(rfn)
        ld b,a
        call qhex
        ld de,(rfexp)
        call rfmeas
        ld a,(rfnc)
        ld b,a
        call qcmp
        push af
        ld a,(rfrow)
        call qok
        pop af
        jr z,rf8
        ld a,(rfwr)             ; WRONG: what was expected, rows 14-18
        cp 19
        jr nc,rf8
        cp 14
        jr nz,rf7
        ld a,13
        ld b,2
        call rowcol
        ld hl,m_rfexph
        call print
        ld a,14
rf7:    inc a
        ld (rfwr),a
        dec a
        push af
        ld b,2
        call rowcol
        ld hl,(rflab)
        call print
        pop af
        push af
        ld b,22
        call rowcol
        ld hl,(rfexp)
        ld a,(rfnc)
        ld b,a
        call qhex
        ld a,(rfnc)
        ld b,a
        ld a,(rfn)
        sub b
        jr z,rf6b
        ld b,a
rf6:    ld a,'-'
        ld (de),a
        inc de
        ld (de),a
        inc de
        inc de
        djnz rf6
rf6b:   pop af
rf8:    pop hl
        jp rf5

rf9:    ld a,0AAh
        ld (RRES+0FFh),a
        ld hl,m_kfend
        ld de,TV+ROW*19+2
        call print
rfkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,rfpage
        jr rfkey

; --- HL = RRES + the offset
rfmeas: ld a,(rfoff)
        ld l,a
        ld h,RRES/256
        ret

rfrow:  db 0
rfoff:  db 0
rfn:    db 0
rfnc:   db 0
rfexp:  dw 0
rflab:  dw 0
rfwr:   db 0

; row, label, offset in the results, bytes shown, bytes checked, the expected bytes
rftab:  db 2
        dw m_rf1
        db 00h, 4, 4
        dw rx1
        db 3
        dw m_rf2
        db 04h, 7, 3
        dw rx2
        db 4
        dw m_rf3
        db 90h, 9, 9
        dw rx3
        db 5
        dw m_rf4
        db 2Eh, 11, 11
        dw rx4
        db 6
        dw m_rf5
        db 39h, 11, 11
        dw rx5
        db 7
        dw m_rf6
        db 44h, 11, 11
        dw rx6
        db 8
        dw m_rf7
        db 4Fh, 14, 14
        dw rx7
        db 9
        dw m_rf8
        db 5Dh, 11, 7
        dw rx8
        db 10
        dw m_rf9
        db 68h, 11, 11
        dw rx9
        db 11
        dw m_rf10
        db 73h, 11, 7
        dw rx10
        db 12
        dw m_rf11
        db 7Eh, 11, 11
        dw rx11
        db 0

; reads: ST0 ST1 ST2, bytes (high, low), bytes not as written (high, low), C H R N
rx1:    db 21h, 00h, 21h, 24h
rx2:    db 05h, 00h, 00h
rx3:    db 05h, 00h, 00h, 01h, 03h, 05h, 02h, 04h, 50h
rx4:    db 05h, 00h, 00h, 04h, 00h, 00h, 00h, 25h, 01h, 01h, 03h
rx5:    db 05h, 00h, 00h, 04h, 00h, 00h, 00h, 51h, 01h, 01h, 03h
rx6:    db 45h, 04h, 10h, 00h, 00h, 00h, 00h, 24h, 01h, 02h, 03h
rx7:    db 05h, 00h, 00h, 25h, 01h, 01h, 03h, 05h, 00h, 00h, 25h, 01h, 01h, 03h
rx8:    db 05h, 00h, 40h, 04h, 00h, 00h, 00h
rx9:    db 05h, 00h, 00h, 04h, 00h, 00h, 00h, 25h, 01h, 01h, 03h
rx10:   db 05h, 00h, 40h, 04h, 00h, 00h, 00h
rx11:   db 05h, 00h, 40h, 04h, 00h, 00h, 00h, 25h, 01h, 01h, 03h

m_rftitle: db "M88-Custom test disk - FDC format and deleted data (drive 2)", 0
m_rfexp: db "expected", 0
m_rfexph: db "Expected, for the rows marked WRONG:", 0
m_rf1:  db "1 Recal, seek 36", 0
m_rf2:  db "2 Format 5x1024", 0
m_rf3:  db "3 Read ID x5", 0
m_rf4:  db "4 Read R1, TC", 0
m_rf5:  db "5 Read C50 R2, TC", 0
m_rf6:  db "6 Read C24 R2 none", 0
m_rf7:  db "7 Write del R4, R5", 0
m_rf8:  db "8 Read R4 del SK=0", 0
m_rf9:  db "9 Read del R4, TC", 0
m_rf10: db "10 Rd del R3 SK=0", 0
m_rf11: db "11 Read R4-5 SK=1", 0

; ---------------------------------------------------------------------------
;  Runs in the disk unit at RSUB (its RAM is 4000h-7FFFh; DISK.ROM keeps 7F00h-7FFFh)
rfsrc:
        phase RSUB
        di
        ld hl,RSR
        call rfdrain
        ld a,07h                ; 1: Recalibrate drive 2
        call rfout
        ld a,01h
        call rfout
        call rfwait
        ld a,08h
        call rfout
        call rfres
        ld a,0Fh                ; Seek drive 2 to cylinder 36
        call rfout
        ld a,01h
        call rfout
        ld a,24h
        call rfout
        call rfwait
        ld a,08h
        call rfout
        call rfres

        ld de,rffmt             ; 2: Format a Track
        ld b,6+20
rs1:    ld a,(de)
        inc de
        call rfout
        djnz rs1
        call rfres

        ld b,5                  ; 3: Read ID x5
rs2:    push bc
        ld a,4Ah
        call rfout
        ld a,05h
        call rfout
        call rfres
        pop bc
        djnz rs2

        ld de,rfc4
        call rfread
        ld de,rfc5
        call rfread
        ld de,rfc6
        call rfread
        ld de,rfc7
        call rfwrite
        ld de,rfc7b
        call rfwrite
        ld de,rfc8
        call rfread
        ld de,rfc9
        call rfread
        ld de,rfc10
        call rfread
        ld de,rfc11
        call rfread

        ld a,0FFh               ; DISK.ROM's track in its buffer: none
        ld (7F18h),a
        jp 00C1h

; --- the command at DE (9 bytes), then the byte count for TC (0: none) and the byte expected: the data
;     to RBUF; at HL ST0 ST1 ST2, the bytes (high, low), those not as expected (high, low), C H R N
rfread: call rfcmd9
        ld a,(de)
        ld (rftcl),a
        inc de
        ld a,(de)
        ld (rftcl+1),a
        inc de
        ld a,(de)
        ld (rfexb),a
        push hl
        ld hl,RBUF
        ld bc,0
rr1:    in a,(0FAh)
        bit 7,a
        jr z,rr1
        bit 5,a
        jr z,rr3                ; the result phase
        in a,(0FBh)
        ld (hl),a
        inc hl
        inc bc
        ld a,(rftcl)
        cp c
        jr nz,rr1
        ld a,(rftcl+1)
        cp b
        jr nz,rr1
        in a,(0F8h)             ; TC
        jr rr1
rr3:    ld (rfcnt),bc
        ld hl,rftmp
        call rfres
        ld hl,RBUF
        ld de,(rfcnt)
        ld bc,0
rr4:    ld a,d
        or e
        jr z,rr6
        ld a,(rfexb)
        cp (hl)
        jr z,rr5
        inc bc
rr5:    inc hl
        dec de
        jr rr4
rr6:    pop hl
        push bc
        ld de,rftmp
        ex de,hl
        ldi
        ldi
        ldi
        ex de,hl
        ld a,(rfcnt+1)
        ld (hl),a
        inc hl
        ld a,(rfcnt)
        ld (hl),a
        inc hl
        pop bc
        ld (hl),b
        inc hl
        ld (hl),c
        inc hl
        ex de,hl
        ldi
        ldi
        ldi
        ldi
        ex de,hl
        ret

; --- the command at DE (9 bytes), then the byte to write: TC after 1024 bytes; the result at HL
rfwrite: call rfcmd9
        ld a,(de)
        ld (rfexb),a
        ld bc,0
rw1:    in a,(0FAh)
        bit 7,a
        jr z,rw1
        bit 6,a
        jr nz,rfres             ; the result phase
        ld a,(rfexb)
        out (0FBh),a
        inc bc
        ld a,b
        cp 4
        jr nz,rw1
        ld a,c
        or a
        jr nz,rw1
        in a,(0F8h)             ; TC
        jr rw1

; --- 9 bytes at DE to the FDC
rfcmd9: ld b,9
rc1:    ld a,(de)
        inc de
        call rfout
        djnz rc1
        ret

; --- Sense Interrupt Status until it has nothing to report (8 at most)
rfdrain: ld b,8
rd1:    push hl
        push bc
        ld a,08h
        call rfout
        ld hl,RSCR
        call rfres
        pop bc
        pop hl
        ld a,(RSCR)
        cp 80h
        ret z
        djnz rd1
        ret

; --- A to the FDC when it asks for a byte
rfout:  push af
ro1:    in a,(0FAh)
        and 0C0h
        cp 80h
        jr nz,ro1
        pop af
        out (0FBh),a
        ret

; --- the result bytes to HL, until the FDC wants a command again
rfres:  in a,(0FAh)
        bit 7,a
        jr z,rfres
        bit 6,a
        ret z
        in a,(0FBh)
        ld (hl),a
        inc hl
        jr rfres

; --- until the FDC is ready (RQM)
rfwrq:  in a,(0FAh)
        rlca
        jr nc,rfwrq
        ret

; --- until no drive is seeking
rfwait: call rfwrq
rfw1:   in a,(0FAh)
        and 0Fh
        jr nz,rfw1
        ret

rftcl:  dw 0
rfexb:  db 0
rfcnt:  dw 0
rftmp:  db 0, 0, 0, 0, 0, 0, 0, 0
; Format a Track (MFM): drive/head, N, SC, GPL, D; then C H R N of each sector
rffmt:  db 4Dh, 05h, 03h, 05h, 74h, 0E5h
        db 24h, 01h, 01h, 03h
        db 24h, 01h, 03h, 03h
        db 24h, 01h, 05h, 03h
        db 50h, 01h, 02h, 03h
        db 24h, 01h, 04h, 03h
; Read/Write (MFM): drive/head, C, H, R, N, EOT, GPL, DTL; reads: then TC after (0: none), the byte
rfc4:   db 46h, 05h, 24h, 01h, 01h, 03h, 01h, 35h, 0FFh
        dw 0400h
        db 0E5h
rfc5:   db 46h, 05h, 50h, 01h, 02h, 03h, 02h, 35h, 0FFh
        dw 0400h
        db 0E5h
rfc6:   db 46h, 05h, 24h, 01h, 02h, 03h, 02h, 35h, 0FFh
        dw 0400h
        db 0E5h
rfc7:   db 49h, 05h, 24h, 01h, 04h, 03h, 04h, 35h, 0FFh
        db 5Ah
rfc7b:  db 45h, 05h, 24h, 01h, 05h, 03h, 05h, 35h, 0FFh
        db 0A5h
rfc8:   db 46h, 05h, 24h, 01h, 04h, 03h, 05h, 35h, 0FFh
        dw 0
        db 5Ah
rfc9:   db 4Ch, 05h, 24h, 01h, 04h, 03h, 04h, 35h, 0FFh
        dw 0400h
        db 5Ah
rfc10:  db 4Ch, 05h, 24h, 01h, 03h, 03h, 05h, 35h, 0FFh
        dw 0
        db 0E5h
rfc11:  db 66h, 05h, 24h, 01h, 04h, 03h, 05h, 35h, 0FFh
        dw 0400h
        db 0A5h
rfsubend:
        dephase
