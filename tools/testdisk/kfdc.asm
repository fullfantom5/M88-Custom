; ---------------------------------------------------------------------------
;  Page K: the disk unit's FDC (uPD765)
;  The part of this page from ksub to ksubend is sent to the disk unit's RAM at the same address with
;  DISK.ROM's command 0Ch (load memory), run there with 0Dh (execute) and its results fetched with 0Bh
;  (send memory). It drives the FDC directly, polling its status register (FAh, data FBh), drive 1 only:
;    1 the status register when idle, an invalid command (00h) and Sense Interrupt Status with nothing to
;      report: 80h each
;    2 Recalibrate, then Sense Interrupt Status (ST0 20h seek end, cylinder 0) and Sense Drive Status
;      (ST3 38h: ready, track 0, two-sided)
;    3 Seek to cylinder 3: the status register while it seeks (81h: drive 1 busy), Sense Interrupt Status
;      (20h, 3), Sense Drive Status for side 0 and side 1 (28h, 2Ch: ST3 bit 2 is the side asked for)
;    4-5 Read ID on side 0 and side 1: ST0 ST1 ST2 C H N (the sector under the head, R, is left out)
;    6 Read Data of sector 30h, which isn't there: ST0 40h, ST1 04h (no data)
;    7 Read Data of cylinder 5 on cylinder 3: ST1 04h, ST2 10h (wrong cylinder)
;    8 Read Data of sector 1 to EOT 1 without TC: ST0 40h, ST1 80h (end of cylinder), C+1 and R 1
;    9 the same ended with TC (IN F8h) after the last byte: ST0 00h, C+1 and R 1
;   10 the status register in the command phase (90h), with a data byte (F0h) and in the result phase (D0h)
;   11 the bytes of test 8 against this page in memory (track 6 sector 1 is 5000h-50FFh)
;    ST3's write-protect bit (40h) is left out. RES2+40h-75h the results, +76h the mismatches of 11,
;    +7Eh runs, +7Fh AAh at the end
; ---------------------------------------------------------------------------

KRES    equ RES2+40h
KSD     equ 4000h               ; in the disk unit: test 8's sector, then the results; test 9's sector
KSR     equ 4100h
KSD2    equ 4200h
KSCR    equ 4180h
KLEN    equ 136h                ; KSD to the end of the results

kfpage: di
        ld sp,0C000h
        ld hl,KRES+3Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,KRES
        ld b,62
kfclr:  ld (hl),0FFh
        inc hl
        djnz kfclr
        call cls
        ld hl,m_kftitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(KRES+3Eh)
        call hex2
        ld hl,m_kfwait
        ld de,TV+ROW*2+2
        call print

        ld a,0Ch                ; load memory: address, length, the bytes
        call sendcmd
        ld a,ksub/256
        call sendbyte
        ld a,ksub&255
        call sendbyte
        ld a,(ksubend-ksub)/256
        call sendbyte
        ld a,(ksubend-ksub)&255
        call sendbyte
        ld hl,ksub
        ld bc,ksubend-ksub
kf1:    ld a,(hl)
        call sendbyte
        inc hl
        dec bc
        ld a,b
        or c
        jr nz,kf1
        ld a,0Dh                ; execute
        call sendcmd
        ld a,ksub/256
        call sendbyte
        ld a,ksub&255
        call sendbyte
        ld a,0Bh                ; send memory (waits until the program is back in DISK.ROM)
        call sendcmd
        ld a,KSD/256
        call sendbyte
        ld a,KSD&255
        call sendbyte
        ld a,KLEN/256
        call sendbyte
        ld a,KLEN&255
        call sendbyte
        ld hl,BUF1
        ld bc,KLEN
kf2:    call recvbyte
        ld (hl),a
        inc hl
        dec bc
        ld a,b
        or c
        jr nz,kf2
        ld hl,BUF1+100h
        ld de,KRES
        ld bc,36h
        ldir
        ld hl,BUF1              ; 11: the sector against 5000h
        ld de,5000h
        ld bc,0
kf3:    ld a,(de)
        cp (hl)
        jr z,kf4
        inc c
kf4:    inc hl
        inc de
        djnz kf3
        ld a,c
        ld (KRES+36h),a

        ld de,TV+ROW*2+2
        call clrfield
        ld hl,kftab
kf5:    ld a,(hl)
        or a
        jr z,kf6
        ld (kfrow),a
        inc hl
        ld e,(hl)               ; the label
        inc hl
        ld d,(hl)
        inc hl
        ld a,(hl)               ; the results' offset
        ld (kfoff),a
        inc hl
        ld a,(hl)
        ld (kfcnt),a
        inc hl
        ld c,(hl)               ; the expected bytes
        inc hl
        ld b,(hl)
        inc hl
        push hl
        push bc
        ex de,hl
        ld a,(kfrow)
        ld b,2
        call rowcol
        call print
        ld a,(kfrow)
        ld b,24
        call rowcol
        call kfmeas
        ld a,(kfcnt)
        ld b,a
        call qhex
        ld a,(kfrow)
        ld b,46
        call rowcol
        ld a,'('
        ld (de),a
        inc de
        pop hl                  ; the expected bytes
        push hl
        ld a,(kfcnt)
        ld b,a
        call qhex
        dec de
        ld a,')'
        ld (de),a
        pop de
        call kfmeas
        ld a,(kfcnt)
        ld b,a
        call qcmp
        ld a,(kfrow)
        call qok
        pop hl
        jr kf5

kf6:    ld hl,m_kf11
        ld a,12
        ld b,2
        call rowcol
        call print
        ld a,12
        ld b,24
        call rowcol
        ld a,(KRES+36h)
        ld l,a
        ld h,0
        call decw
        ld hl,m_vtexp
        call print
        ld a,'0'
        ld (de),a
        inc de
        ld a,')'
        ld (de),a
        ld a,(KRES+36h)
        or a
        ld a,12
        call qok
        ld a,0AAh
        ld (KRES+3Fh),a
        ld hl,m_kfend
        ld de,TV+ROW*14+2
        call print
kfkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,kfpage
        jr kfkey

; --- HL = KRES + KOFF
kfmeas:  ld a,(kfoff)
        ld hl,KRES
        add a,l
        ld l,a
        ret nc
        inc h
        ret

kfrow:   db 0
kfoff:   db 0
kfcnt:   db 0

; row, label, offset in the results, bytes, the expected bytes
kftab:   db 2
        dw m_kf1
        db 00h, 3
        dw kx1
        db 3
        dw m_kf2
        db 03h, 3
        dw kx2
        db 4
        dw m_kf3
        db 06h, 5
        dw kx3
        db 5
        dw m_kf4
        db 0Bh, 6
        dw kx4
        db 6
        dw m_kf5
        db 11h, 6
        dw kx5
        db 7
        dw m_kf6
        db 17h, 7
        dw kx6
        db 8
        dw m_kf7
        db 1Eh, 7
        dw kx7
        db 9
        dw m_kf8
        db 25h, 7
        dw kx8
        db 10
        dw m_kf9
        db 2Ch, 7
        dw kx9
        db 11
        dw m_kf10
        db 33h, 3
        dw kx10
        db 0

kx1:    db 80h, 80h, 80h
kx2:    db 20h, 00h, 38h
kx3:    db 81h, 20h, 03h, 28h, 2Ch
kx4:    db 00h, 00h, 00h, 03h, 00h, 01h
kx5:    db 04h, 00h, 00h, 03h, 01h, 01h
kx6:    db 40h, 04h, 00h, 03h, 00h, 30h, 01h
kx7:    db 40h, 04h, 10h, 05h, 00h, 01h, 01h
kx8:    db 40h, 80h, 00h, 04h, 00h, 01h, 01h
kx9:    db 00h, 00h, 00h, 04h, 00h, 01h, 01h
kx10:   db 90h, 0F0h, 0D0h

m_kftitle: db "M88-Custom test disk - disk unit FDC", 0
m_kfwait: db "Running in the disk unit...", 0
m_kf1:  db "1 Idle, invalid, SIS", 0
m_kf2:  db "2 Recal: SIS, ST3", 0
m_kf3:  db "3 Seek 3: MSR SIS ST3", 0
m_kf4:  db "4 Read ID side 0", 0
m_kf5:  db "5 Read ID side 1", 0
m_kf6:  db "6 Read R=30h (none)", 0
m_kf7:  db "7 Read C=5 (wrong)", 0
m_kf8:  db "8 Read to EOT, no TC", 0
m_kf9:  db "9 Read to EOT, TC", 0
m_kf10: db "10 MSR cmd, data, res", 0
m_kf11: db "11 Bytes of 8 vs page", 0
m_kfend: db "SPACE: run again   ESC: menu", 0

; ---------------------------------------------------------------------------
;  Runs in the disk unit (its RAM is 4000h-7FFFh; DISK.ROM keeps 7F00h-7FFFh)
ksub:   di
        ld hl,KSR
        call kfdrain             ; 1
        in a,(0FAh)
        ld (hl),a
        inc hl
        xor a                   ; invalid
        call kfout
        call kfres
        ld a,08h                ; Sense Interrupt Status
        call kfout
        call kfres

        ld a,07h                ; 2: Recalibrate drive 1
        call kfout
        xor a
        call kfout
        call kfwait
        ld a,08h
        call kfout
        call kfres
        xor a
        call kfsds

        ld a,0Fh                ; 3: Seek drive 1 to cylinder 3
        call kfout
        xor a
        call kfout
        ld a,3
        call kfout
        call kfwrq
        in a,(0FAh)
        ld (hl),a
        inc hl
        call kfwait
        ld a,08h
        call kfout
        call kfres
        xor a
        call kfsds
        ld a,04h
        call kfsds

        xor a                   ; 4: Read ID side 0
        call kfrid
        ld a,04h                ; 5: side 1
        call kfrid

        ld de,kfc6               ; 6
        call kfread
        ld de,kfc7               ; 7
        call kfread
        ld de,kfc8               ; 8
        call kfread
        ld de,KSD2              ; 9, with TC
        ld (kfbuf),de
        ld a,1
        ld (kftc),a
        ld de,kfc8
        call kfread
        ld de,kfmsr              ; 10
        ex de,hl
        ld bc,3
        ldir

        ld a,0FFh               ; DISK.ROM's track in its buffer: none
        ld (7F18h),a
        jp 00C1h

; --- Sense Drive Status, drive 1, side select A (0 or 04h): ST3 at HL, the write-protect bit cleared
kfsds:   push af
        ld a,04h
        call kfout
        pop af
        call kfout
        call kfres
        dec hl
        ld a,(hl)
        and 0BFh
        ld (hl),a
        inc hl
        ret

; --- Read ID, head/drive byte A: ST0 ST1 ST2 C H N at HL
kfrid:   push af
        ld a,4Ah
        call kfout
        pop af
        call kfout
        call kfres
        dec hl
        ld a,(hl)               ; N over R
        dec hl
        ld (hl),a
        inc hl
        ret

; --- the command and 8 parameters at DE, polled; the data to (KBUF), TC after 256 bytes when KTC isn't 0;
;     the result at HL; KMSR: the status register after the command byte, with data, in the result phase
kfread:  ld a,(de)
        inc de
        call kfout
        call kfwrq
        in a,(0FAh)
        ld (kfmsr),a
        ld b,8
kfr1:    ld a,(de)
        inc de
        call kfout
        djnz kfr1
        push hl
        ld hl,(kfbuf)
        ld bc,0
kfr2:    in a,(0FAh)
        bit 7,a
        jr z,kfr2
        bit 5,a
        jr z,kfr4                ; the result phase
        ld (kfmsr+1),a
        in a,(0FBh)
        ld (hl),a
        inc hl
        inc bc
        ld a,c
        or a
        jr nz,kfr2
        ld a,(kftc)
        or a
        jr z,kfr2
        in a,(0F8h)             ; TC
        jr kfr2
kfr4:    ld (kfmsr+2),a
        pop hl
        jr kfres

; --- Sense Interrupt Status until it has nothing to report (8 at most)
kfdrain: ld b,8
kfd1:    push hl
        push bc
        ld a,08h
        call kfout
        ld hl,KSCR
        call kfres
        pop bc
        pop hl
        ld a,(KSCR)
        cp 80h
        ret z
        djnz kfd1
        ret

; --- A to the FDC when it asks for a byte
kfout:   push af
ko1:    in a,(0FAh)
        and 0C0h
        cp 80h
        jr nz,ko1
        pop af
        out (0FBh),a
        ret

; --- the result bytes to HL, until the FDC wants a command again
kfres:   in a,(0FAh)
        bit 7,a
        jr z,kfres
        bit 6,a
        ret z
        in a,(0FBh)
        ld (hl),a
        inc hl
        jr kfres

; --- until the FDC is ready (RQM)
kfwrq:   in a,(0FAh)
        rlca
        jr nc,kfwrq
        ret

; --- until drive 1 has stopped seeking
kfwait:  call kfwrq
kfw1:    in a,(0FAh)
        rrca
        jr c,kfw1
        ret

kfbuf:   dw KSD
kftc:    db 0
kfmsr:   db 0, 0, 0
; Read Data (MFM): drive, C, H, R, N, EOT, GPL, DTL
kfc6:    db 46h, 00h, 3, 0, 30h, 1, 30h, 0Eh, 0FFh
kfc7:    db 46h, 00h, 5, 0, 1, 1, 1, 0Eh, 0FFh
kfc8:    db 46h, 00h, 3, 0, 1, 1, 1, 0Eh, 0FFh
ksubend:
