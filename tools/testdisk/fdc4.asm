; ---------------------------------------------------------------------------
;  Page 2E (menu page 2, key E): the disk unit's FDC 4: errors and odd IDs, on track 11 after page 2D's part
;  Page 2D's disk unit program goes to 5000h first, and this page's own program to 5300h calls its routines. Drive 2,
;  cylinder 38 side 0 (track 76 of the disk in drive 2) is formatted again on each run: 4 sectors of 128 bytes (N 0)
;  whose IDs say H 1, filler 33h. Cylinder 40 is past the end of a 2D disk (cylinders 0-39), so nothing is formatted
;  there. The uPD765 data sheet first, MAME's upd765.cpp where the data sheet doesn't say:
;    1 Recalibrate, Sense Interrupt Status; Seek 38, the same: 21 00 21 26
;    2 Format side 0 (N 0, 4 sectors, H 1 in the IDs): 01 00 00
;    3 Read Data of H 1 R 1, N 0, DTL 40h, EOT 1, no TC: 64 bytes (N 0: DTL is the length), end of cylinder:
;      41 80 00 00 40 00 00 27 01 01 00 (MAME sends all 128)
;    4 Read Data of H 0 R 1 on the same side: the IDs say H 1, so no data: 41 04 00
;    5 Read ID on side 0: 01 00 00 26 01 R 00 (R not checked)
;    6 Seek 40, Sense Interrupt Status, Read ID: no ID: 21 28 41 01 00 (only ST1's MA checked; MAME also sets ND)
;    7 Read Data there: 41 01 00 (MA)
;    8 Write Data there: 41 01 00 (MA)
;    9 Write Data of H 1 R 2 (N 0, DTL 40h), TC after 64 bytes: 01 00 00 27 01 01 00
;   10 Read Data of R 2, TC after 64 bytes: 01 00 00 00 40, and the bytes not 44h: 00 00
;    On a write-protected disk (ST3 bit 6), 2, 8 and 9 fail with NW (41 02 00), and 3-5 and 10 read the track as it was,
;    so they are information.
;   11 Sense Drive Status of drive 2 (information: 6Dh write-protected, 2Dh not)
;   12 Drive 3, which the disk unit has no connector for: Recalibrate, Sense Interrupt Status, Sense Drive Status
;      (information; MAME's uPD765 with no drive: 6A 00 and a not-ready ST3)
;    EB00h+00h-3Ah what the disk unit found; +FEh runs, +FFh AAh at the end
; ---------------------------------------------------------------------------

F4RES   equ 0EB00h
F4SUB   equ 5300h               ; in the disk unit: this page's program (page 2D's is at 5000h)
F4LEN   equ 3Bh

f4page: di
        ld sp,0C000h
        ld hl,F4RES+0FEh        ; runs (main zeroes it)
        inc (hl)
        ld hl,F4RES
        ld b,0FEh
f4clr:  ld (hl),0FFh
        inc hl
        djnz f4clr
        call cls
        ld hl,m_f4title
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(F4RES+0FEh)
        call hex2
        ld hl,m_kfwait
        ld de,TV+ROW*2+2
        call print

        call f3load             ; page 2D's routines
        ld hl,f4src
        ld de,F4SUB
        ld bc,f4subend-F4SUB
        call f3send
        ld hl,F4SUB
        ld de,F4RES
        ld b,F4LEN
        call f3exec

        ld hl,f4x2              ; what is expected depends on the write protection (ST3 bit 6)
        ld (f4t2),hl
        ld hl,f4x9
        ld (f4t9),hl
        ld hl,f4x7
        ld (f4t8),hl
        ld hl,f3m6
        ld (f4t8+2),hl
        ld hl,f3mall
        ld (f4t3+2),hl
        ld (f4t4+2),hl
        ld (f4t5+2),hl
        ld hl,f4m5
        ld (f4t5+2),hl
        ld hl,f3mall
        ld (f4t10+2),hl
        ld a,(F4RES+29h)
        bit 6,a
        jr z,f4p1
        ld hl,f4x2w             ; protected: the format and the write fail (NW); 3-5 and 10 read the track
        ld (f4t2),hl            ; as it was, so they are information
        ld hl,f4x9w
        ld (f4t9),hl
        ld hl,f4x2w             ; the write on cylinder 40 too: NW comes first
        ld (f4t8),hl
        ld hl,f3mall
        ld (f4t8+2),hl
        ld hl,0
        ld (f4t3+2),hl
        ld (f4t4+2),hl
        ld (f4t5+2),hl
        ld (f4t10+2),hl
f4p1:
        ld a,F4RES/256
        ld (f3bas),a
        ld hl,f4tab
        call f3show

        ld a,0AAh
        ld (F4RES+0FFh),a
        ld hl,m_kfend
        ld de,TV+ROW*19+2
        call print
f4key:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,f4page
        jr f4key

; row, label, offset in the results, bytes shown, the expected bytes, the masks (0: information)
f4tab:  db 2
        dw m_f41
        db 00h, 4
        dw f4x1, f3mall
        db 3
        dw m_f42
        db 04h, 3
f4t2:   dw f4x2, f3mall
        db 4
        dw m_f43
        db 07h, 11
f4t3:   dw f4x3, f3mall
        db 5
        dw m_f44
        db 12h, 3
f4t4:   dw f4x4, f3mall
        db 6
        dw m_f45
        db 15h, 7
f4t5:   dw f4x5, f4m5
        db 7
        dw m_f46
        db 1Ch, 5
        dw f4x6, f4m6
        db 8
        dw m_f47
        db 21h, 3
        dw f4x7, f3m6
        db 9
        dw m_f48
        db 24h, 3
f4t8:   dw f4x7, f3m6
        db 10
        dw m_f49
        db 2Ah, 7
f4t9:   dw f4x9, f3mall
        db 11
        dw m_f410
        db 31h, 7
f4t10:  dw f4x10, f3mall
        db 12
        dw m_f411
        db 29h, 1
        dw 0, 0
        db 13
        dw m_f412
        db 38h, 3
        dw 0, 0
        db 0

f4x1:   db 21h, 00h, 21h, 26h
f4x2:   db 01h, 00h, 00h
f4x2w:  db 41h, 02h, 00h
f4x3:   db 41h, 80h, 00h, 00h, 40h, 00h, 00h, 27h, 01h, 01h, 00h
f4x4:   db 41h, 04h, 00h
f4x5:   db 01h, 00h, 00h, 26h, 01h, 00h, 00h
f4x6:   db 21h, 28h, 41h, 01h, 00h
f4x7:   db 41h, 01h, 00h
f4x9:   db 01h, 00h, 00h, 27h, 01h, 01h, 00h
f4x9w:  db 41h, 02h, 00h, 26h, 01h, 02h, 00h
f4x10:  db 01h, 00h, 00h, 00h, 40h, 00h, 00h
f4m5:   db 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0, 0FFh
f4m6:   db 0FFh, 0FFh, 0FFh, 01h, 0FFh

m_f4title: db "M88-Custom test disk - FDC 4: errors and odd IDs (drive 2)", 0
m_f41:  db "1 Recal, seek 38", 0
m_f42:  db "2 Format N0, IDs H1", 0
m_f43:  db "3 Read N0, DTL 40h", 0
m_f44:  db "4 Read H0 (IDs H1)", 0
m_f45:  db "5 Read ID side 0", 0
m_f46:  db "6 Seek 40, Read ID", 0
m_f47:  db "7 Read Data, cyl 40", 0
m_f48:  db "8 Write Data, cyl 40", 0
m_f49:  db "9 Write R2, TC 64", 0
m_f410: db "10 Read R2 back", 0
m_f411: db "11 ST3 of drive 2", 0
m_f412: db "12 Drive 3: SIS, ST3", 0

; ---------------------------------------------------------------------------
;  Runs in the disk unit at F4SUB, with page 2D's program at 5000h for its routines
f4src:
        phase F4SUB
        di
        ld hl,F3SR
        call f3drain
        ld a,07h                ; 1: Recalibrate drive 2
        call f3out
        ld a,01h
        call f3out
        call f3wait
        ld a,08h
        call f3out
        call f3rslt
        ld a,26h                ; Seek 38
        call f4seek

        ld de,f4fmt0            ; 2: Format side 0: the command,
        ld b,6
f4f1:   ld a,(de)
        inc de
        call f3out
        djnz f4f1
        ld b,16                 ; then the IDs while the FDC asks for them (a write-protected disk ends it at once)
f4f2:   in a,(0FAh)
        bit 7,a
        jr z,f4f2
        bit 6,a
        jr nz,f4f3              ; the result phase
        ld a,(de)
        inc de
        out (0FBh),a
        djnz f4f2
f4f3:   call f4r3

        ld de,f4c3              ; 3
        call f3read
        ld de,f4c4              ; 4
        call f3short
        ld a,4Ah                ; 5: Read ID
        call f3out
        ld a,01h
        call f3out
        call f3rslt
        ld a,28h                ; 6: Seek 40, Read ID
        call f4seek
        ld a,4Ah
        call f3out
        ld a,01h
        call f3out
        call f4r3
        ld de,f4c7              ; 7
        call f3short
        ld de,f4c8              ; 8
        call f4write
        call f4keep3
        ld a,26h                ; back to 38 (not shown)
        call f4seek
        ld a,04h                ; Sense Drive Status, drive 2 side 0
        call f3out
        ld a,01h
        call f3out
        call f3rslt
        ld de,f4c9              ; 9
        call f4write
        call f4keep7
        ld de,f4c10             ; 10
        call f3rd7
        ld a,07h                ; 12: Recalibrate drive 3, Sense Interrupt Status, Sense Drive Status
        call f3out
        ld a,02h
        call f3out
        call f3wait
        ld a,08h
        call f3out
        call f4r2
        ld a,04h
        call f3out
        ld a,02h
        call f3out
        call f3rslt

        ld a,0FFh               ; DISK.ROM's track in its buffer: none
        ld (7F18h),a
        jp 00C1h

; --- Seek drive 2 to cylinder A, then Sense Interrupt Status (2 bytes to HL)
f4seek: push af
        ld a,0Fh
        call f3out
        ld a,01h
        call f3out
        pop af
        call f3out
        call f3wait
        ld a,08h
        call f3out
f4r2:   push hl                 ; a result of up to 8 bytes, the first 2 kept
        ld hl,f4tmp
        call f3rslt
        pop hl
        ld de,f4tmp
        ex de,hl
        ldi
        ldi
        ex de,hl
        ret

; --- a result of up to 8 bytes, the first 3 kept
f4r3:   push hl
        ld hl,f4tmp
        call f3rslt
        pop hl
f4keep3: ld de,f4tmp
        ex de,hl
        ldi
        ldi
        ldi
        ex de,hl
        ret

f4keep7: ld de,f4tmp
        ex de,hl
        ld bc,7
        ldir
        ex de,hl
        ret

; --- Write Data: the command at DE (9 bytes), the byte count for TC, the byte to write; the result to f4tmp
f4write: call f3cmd9
        ld a,(de)
        ld (f4tc),a
        inc de
        ld a,(de)
        ld (f4tc+1),a
        inc de
        ld a,(de)
        ld (f4byte),a
        push hl
        ld hl,f4tmp
        ld bc,0
f4w1:   in a,(0FAh)
        bit 7,a
        jr z,f4w1
        bit 6,a
        jr nz,f4w2              ; the result phase
        ld a,(f4byte)
        out (0FBh),a
        inc bc
        ld a,(f4tc)
        cp c
        jr nz,f4w1
        ld a,(f4tc+1)
        cp b
        jr nz,f4w1
        in a,(0F8h)             ; TC
        jr f4w1
f4w2:   call f3rslt
        pop hl
        ret

f4tc:   dw 0
f4byte: db 0
f4tmp:  ds 8
; Format a Track (MFM): drive/head, N, SC, GPL, D; then C H R N of each sector
f4fmt0: db 4Dh, 01h, 00h, 04h, 1Bh, 33h
        db 26h, 01h, 01h, 00h
        db 26h, 01h, 02h, 00h
        db 26h, 01h, 03h, 00h
        db 26h, 01h, 04h, 00h
; Read/Write (MFM): command, drive/head, C, H, R, N, EOT, GPL, DTL; then TC after (0: none), the byte
f4c3:   db 46h, 01h, 26h, 01h, 01h, 00h, 01h, 0Eh, 40h
        dw 0
        db 33h
f4c4:   db 46h, 01h, 26h, 00h, 01h, 00h, 01h, 0Eh, 40h
        dw 0
        db 33h
f4c7:   db 46h, 01h, 28h, 00h, 01h, 01h, 01h, 1Bh, 0FFh
        dw 0
        db 0
f4c8:   db 45h, 01h, 28h, 00h, 01h, 01h, 01h, 1Bh, 0FFh
        dw 0100h
        db 55h
f4c9:   db 45h, 01h, 26h, 01h, 02h, 00h, 02h, 0Eh, 40h
        dw 0040h
        db 44h
f4c10:  db 46h, 01h, 26h, 01h, 02h, 00h, 02h, 0Eh, 40h
        dw 0040h
        db 44h
f4subend:
        dephase
