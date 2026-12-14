; ---------------------------------------------------------------------------
;  Page 2D (menu page 2, key D): the disk unit's FDC 3: multi-track, FM on MFM, N, Read Track, Scan, Version
;  On track 10 after page 2C. Like page R, the part from f3src on runs in the disk unit at 5000h (sent with DISK.ROM's
;  0Ch, run with 0Dh, its results fetched with 0Bh). It works on drive 2, cylinder 37 (tracks 74 and 75 of the disk in
;  drive 2), which it formats again on each run: 3 sectors of 512 bytes a side, filler 11h on side 0, 22h on side 1.
;  The uPD765 data sheet first, MAME's upd765.cpp where the data sheet doesn't say:
;    1 Recalibrate, Sense Interrupt Status; Seek 37, the same: 21 00 21 25
;    2 Format side 0 and side 1: ST0 ST1 ST2 of each: 01 00 00 05 00 00
;    3 Read Data MT from side 0 R 3, EOT 3, no TC: side 0 R 3, then side 1 R 1-3 (2048 bytes, 512 not 22h), end of
;      cylinder: 45 80 00, C+1, H 0, R 1 (the data sheet's table; MAME leaves C)
;    4 Read Data MT from side 0 R 3, TC after 1024 bytes: 05 00 00, 1024 bytes, 512 not 22h, C H 1 R 2 N
;    5 Read Data (no MT) from side 0 R 3, EOT 3, no TC: 41 80 00, 512 bytes of 11h, C+1 H 0 R 1 N
;    6 Read Data in FM (MF 0) on the MFM track: ST0 41h, ST1 missing address mark (01h; MAME also ND)
;    7 Read Data of R 1 with N 1 (the ID has N 2): the ID doesn't match, no data: 41 04 00
;    8 Read Track (MFM) from the index, R 1, EOT 3, TC after 512 bytes: 01 00 00, 512 bytes of 11h
;    9 Read Track with R 5, which isn't on the track: read all the same, ST1 no data: 01 04 00, 512 bytes of 11h
;   10 Scan Equal side 1, R 1, EOT 3, STP 1, the CPU gives 22h: a hit on sector 1, which ends the command:
;      05 00 08 (SH), C H R+1 N
;   11 Scan Equal with 33h: no sector matches, to EOT: ST2 SN (04h), ST0 45h, ST1 EN (C H R N not checked)
;   12 Version (10h): the uPD765A doesn't know it: 80h, like any invalid command
;    One row a test; the expected bytes of a WRONG row are shown under them (-- not checked).
;    EA00h+00h-4Dh what the disk unit found; +FEh runs, +FFh AAh at the end
; ---------------------------------------------------------------------------

F3RES   equ 0EA00h
F3SUB   equ 5000h               ; in the disk unit: the program,
F3BUF   equ 4000h               ; the data read (up to 2048 bytes),
F3SR    equ 4C00h               ; the results
F3SCR   equ 4BF0h
F3LEN   equ 4Eh

f3page: di
        ld sp,0C000h
        ld hl,F3RES+0FEh        ; runs (main zeroes it)
        inc (hl)
        ld hl,F3RES
        ld b,0FEh
f3clr:  ld (hl),0FFh
        inc hl
        djnz f3clr
        call cls
        ld hl,m_ddtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(F3RES+0FEh)
        call hex2
        ld hl,m_kfwait
        ld de,TV+ROW*2+2
        call print

        call f3load             ; the disk unit's program to F3SUB
        ld hl,F3SUB             ; run it, fetch F3LEN bytes of results to F3RES
        ld de,F3RES
        ld b,F3LEN
        call f3exec
        ld a,F3RES/256
        ld (f3bas),a
        ld hl,f3tab
        call f3show
        jp f39

; --- the rows of the table at HL: each shows the results and OK or WRONG (or information when it has no masks);
;     the expected bytes of WRONG rows go under them, rows 15-18
f3show: push hl
        ld de,TV+ROW*2+2
        call clrfield
        ld a,15
        ld (f3wr),a
        pop hl
f35:    ld a,(hl)
        or a
        ret z
        ld (f3row),a
        inc hl
        ld e,(hl)               ; the label
        inc hl
        ld d,(hl)
        inc hl
        ld (f3lab),de
        ld a,(hl)               ; the results' offset
        ld (f3off),a
        inc hl
        ld a,(hl)               ; bytes shown
        ld (f3n),a
        inc hl
        ld c,(hl)               ; the expected bytes
        inc hl
        ld b,(hl)
        inc hl
        ld (f3exp),bc
        ld c,(hl)               ; the bytes checked: a mask a byte (0 = not checked)
        inc hl
        ld b,(hl)
        inc hl
        ld (f3msk),bc
        push hl
        ex de,hl
        ld a,(f3row)
        ld b,2
        call rowcol
        call print
        ld a,(f3row)
        ld b,23
        call rowcol
        call f3meas
        ld a,(f3n)
        ld b,a
        call qhex
        ld hl,(f3msk)
        ld a,h
        or l
        jr nz,f34
        ld hl,m_tcinfo
        call print
        jr f38
f34:    call f3cmp
        push af
        ld a,(f3row)
        call qok
        pop af
        jr z,f38
        ld a,(f3wr)             ; WRONG: what was expected, rows 15-18
        cp 19
        jr nc,f38
        cp 15
        jr nz,f37
        ld a,14
        ld b,2
        call rowcol
        ld hl,m_rfexph
        call print
        ld a,15
f37:    inc a
        ld (f3wr),a
        dec a
        push af
        ld b,2
        call rowcol
        ld hl,(f3lab)
        call print
        pop af
        ld b,23
        call rowcol
        ld hl,(f3exp)
        ld bc,(f3msk)
        ld a,(f3n)
f36:    push af
        ld a,(bc)
        or a
        ld a,(hl)
        jr nz,f36a
        ld a,'-'
        ld (de),a
        inc de
        ld (de),a
        inc de
        jr f36b
f36a:   push bc
        call hex2
        pop bc
f36b:   inc de
        inc hl
        inc bc
        pop af
        dec a
        jr nz,f36
f38:    pop hl
        jp f35

f39:    ld a,0AAh
        ld (F3RES+0FFh),a
        ld hl,m_kfend
        ld de,TV+ROW*19+2
        call print
f3key:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,f3page
        jr f3key

; --- HL = F3RES + the offset
f3meas: ld a,(f3off)
        ld l,a
        ld a,(f3bas)
        ld h,a
        ret

; --- the shown bytes against the expected ones, each through its mask; Z when they agree
f3cmp:  call f3meas
        ld de,(f3exp)
        ld bc,(f3msk)
        ld a,(f3n)
        ld (f3tmp),a
f3c1:   ld a,(bc)
        push bc
        ld c,a
        ld a,(hl)
        and c
        ld b,a                  ; found, through the mask
        ld a,(de)
        and c                   ; expected, through the mask
        cp b
        pop bc
        ret nz                  ; NZ: they differ
        inc hl
        inc de
        inc bc
        ld a,(f3tmp)
        dec a
        ld (f3tmp),a
        jr nz,f3c1
        ret                     ; Z

f3row:  db 0
f3off:  db 0
f3n:    db 0
f3exp:  dw 0
f3msk:  dw 0
f3lab:  dw 0
f3wr:   db 0
f3tmp:  db 0
f3bas:  db 0
