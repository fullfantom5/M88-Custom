; ---------------------------------------------------------------------------
;  Page 2F (menu page 2, key F): the disk unit's FDC 5: overrun, on track 11 after page 2E
;  In non-DMA mode the CPU must take (or give) each byte before the next one passes under the head (32 us a byte in
;  2D MFM). If it doesn't, the uPD765 ends the command with OR, ST1 bit 4 (the data sheet: "If the FDC is not serviced
;  by the main-system during data transfers, within a certain time interval, this flag is set"). Pages 2D's and 2E's
;  disk unit programs go to 5000h and 5300h first; this page's own, at 5600h, calls their routines. Drive 2,
;  cylinder 39 side 0 (track 78 of the disk in drive 2) is formatted again on each run: 4 sectors of 256 bytes, 66h.
;    1 Recalibrate, Sense Interrupt Status; Seek 39, the same: 21 00 21 27
;    2 Format side 0: 01 00 00
;    3 Read Data R 1, EOT 4, TC after 256 bytes, no stall: 01 00 00, 256 bytes, C H R+1 N; then the polls that found
;      no byte ready between the first byte and the last (information: the byte rate)
;    4 Read Data R 1 with a 2 ms stall when the first byte is due: 41 10 00 (OR); the bytes taken are information
;    5 Read Data R 1 with a 2 ms stall after 16 bytes: 41 10 00 (OR)
;    6 Write Data R 2 with a 2 ms stall when the first byte is due, TC after 256: 41 10 00 (OR)
;    7 Read Data R 2 back, TC after 256: what the stalled write left (information)
;    Reads show ST0 ST1 ST2, the bytes (high, low), C H R N, the polls (high, low).
;    EC00h+00h-3Dh what the disk unit found; +FEh runs, +FFh AAh at the end
; ---------------------------------------------------------------------------

F5RES   equ 0EC00h
F5SUB   equ 5600h               ; in the disk unit: this page's program (2D's at 5000h, 2E's at 5300h)
F5LEN   equ 3Eh

f5page: di
        ld sp,0C000h
        ld hl,F5RES+0FEh        ; runs (main zeroes it)
        inc (hl)
        ld hl,F5RES
        ld b,0FEh
f5clr:  ld (hl),0FFh
        inc hl
        djnz f5clr
        call cls
        ld hl,m_f5title
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(F5RES+0FEh)
        call hex2
        ld hl,m_kfwait
        ld de,TV+ROW*2+2
        call print

        call f3load             ; pages 2D's and 2E's routines
        ld hl,f4src
        ld de,F4SUB
        ld bc,f4subend-F4SUB
        call f3send
        ld hl,f5src
        ld de,F5SUB
        ld bc,f5subend-F5SUB
        call f3send
        ld hl,F5SUB
        ld de,F5RES
        ld b,F5LEN
        call f3exec

        ld a,F5RES/256
        ld (f3bas),a
        ld hl,f5tab
        call f3show

        ld a,0AAh
        ld (F5RES+0FFh),a
        ld hl,m_kfend
        ld de,TV+ROW*19+2
        call print
f5key:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,f5page
        jr f5key

; row, label, offset in the results, bytes shown, the expected bytes, the masks (0: information)
f5tab:  db 2
        dw m_f51
        db 00h, 4
        dw f5x1, f3mall
        db 3
        dw m_f52
        db 04h, 3
        dw f5x2, f3mall
        db 4
        dw m_f53
        db 07h, 11
        dw f5x3, f5m3
        db 5
        dw m_f54
        db 12h, 11
        dw f5x4, f5m4
        db 6
        dw m_f55
        db 1Dh, 11
        dw f5x4, f5m4
        db 7
        dw m_f56
        db 28h, 11
        dw f5x4, f5m4
        db 8
        dw m_f57
        db 33h, 11
        dw 0, 0
        db 0

f5x1:   db 21h, 00h, 21h, 27h
f5x2:   db 01h, 00h, 00h
f5x3:   db 01h, 00h, 00h, 01h, 00h, 27h, 00h, 02h, 01h, 00h, 00h
f5m3:   db 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0, 0
f5x4:   db 41h, 10h, 00h, 00h, 00h, 00h, 00h, 00h, 00h, 00h, 00h
f5m4:   db 0FFh, 0FFh, 0FFh, 0, 0, 0, 0, 0, 0, 0, 0

m_f5title: db "M88-Custom test disk - FDC 5: overrun (drive 2)", 0
m_f51:  db "1 Recal, seek 39", 0
m_f52:  db "2 Format 4x256", 0
m_f53:  db "3 Read R1, no stall", 0
m_f54:  db "4 Read, stall first", 0
m_f55:  db "5 Read, stall at 16", 0
m_f56:  db "6 Write, stall first", 0
m_f57:  db "7 Read R2 back", 0

; ---------------------------------------------------------------------------
;  Runs in the disk unit at F5SUB, with pages 2D's and 2E's programs at 5000h and 5300h for their routines
f5src:
        phase F5SUB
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
        ld a,27h                ; Seek 39
        call f4seek

        ld de,f5fmt0            ; 2: Format side 0: the command,
        ld b,6
f5f1:   ld a,(de)
        inc de
        call f3out
        djnz f5f1
        ld b,16                 ; then the IDs while the FDC asks for them
f5f2:   in a,(0FAh)
        bit 7,a
        jr z,f5f2
        bit 6,a
        jr nz,f5f3
        ld a,(de)
        inc de
        out (0FBh),a
        djnz f5f2
f5f3:   call f4r3

        ld de,f5c3              ; 3-7
        call f5xfer
        ld de,f5c4
        call f5xfer
        ld de,f5c5
        call f5xfer
        ld de,f5c6
        call f5xfer
        ld de,f5c7
        call f5xfer

        ld a,0FFh               ; DISK.ROM's track in its buffer: none
        ld (7F18h),a
        jp 00C1h

; --- a read or write: at DE the command (9 bytes), then 0 read / 1 write, the stall before the first byte, the
;     bytes of part 1, the stall after it, the bytes of part 2 (0: none), the byte written; TC after part 2 (words;
;     a stall is in 26-cycle loops). The byte loop takes 79 cycles (20 us at 4 MHz), well inside 32 us. To HL: ST0
;     ST1 ST2, the bytes (high, low), C H R N, the polls that found no byte ready after the first (high, low)
f5xfer: push hl
        ex de,hl
        push hl
        ld de,9
        add hl,de
        ld de,f5dir
        ld bc,10
        ldir                    ; f5dir, f5s1, f5n1, f5s2, f5n2 (words), f5val: before the command, as the first
        pop de                  ; byte can come soon after its last byte
        xor a
        ld (f5end),a
        ld h,a                  ; HL the bytes
        ld l,a
        call f3cmd9
        ld bc,(f5s1)
        ld a,b
        or c
        jr z,f5w1
f5w0:   in a,(0FAh)             ; a stall starts when the first byte (or the result) is due, as the sector
        rlca                    ; may be most of a turn away
        jr nc,f5w0
        call f5dly
f5w1:   ld bc,0                 ; BC the polls
        ld de,(f5n1)
        call f5seg
        ld a,(f5end)
        or a
        jr nz,f5w9
        push bc
        ld bc,(f5s2)
        call f5dly
        pop bc
        ld de,(f5n2)
        ld a,d
        or e
        jr z,f5w8
        call f5seg
        ld a,(f5end)
        or a
        jr nz,f5w9
f5w8:   in a,(0F8h)             ; TC
f5w9:   ld (f5cnt),hl
        ld (f5pol),bc
        ld hl,f5tmp
        call f3rslt
        pop hl
        ld de,f5tmp
        ex de,hl
        ldi
        ldi
        ldi
        ex de,hl
        ld a,(f5cnt+1)
        ld (hl),a
        inc hl
        ld a,(f5cnt)
        ld (hl),a
        inc hl
        ex de,hl
        ldi
        ldi
        ldi
        ldi
        ex de,hl
        ld a,(f5pol+1)
        ld (hl),a
        inc hl
        ld a,(f5pol)
        ld (hl),a
        inc hl
        ret

; --- DE bytes in (or out); HL counts them, BC the polls with no byte ready; f5end = 1 when the result phase came
f5seg:  ld a,(f5dir)
        or a
        jr nz,f5sw0
f5sr0:  in a,(0FAh)             ; the first byte (or the result), not counted as a poll; then straight to it,
        rlca                    ; as the byte must be taken within 32 us
        jr nc,f5sr0
        jr f5sr3
f5sr1:  in a,(0FAh)             ; 11
        rlca                    ; 4: RQM to carry, NDM to bit 6
        jr nc,f5sr2             ; 7
f5sr3:  and 40h                 ; 7
        jr z,f5send             ; 7: the result phase
        in a,(0FBh)             ; 11
        inc hl                  ; 6
        dec de                  ; 6
        ld a,d                  ; 4
        or e                    ; 4
        jr nz,f5sr1             ; 12
        ret
f5sr2:  inc bc
        jr f5sr1
f5sw0:  in a,(0FAh)
        rlca
        jr nc,f5sw0
        jr f5sw3
f5sw1:  in a,(0FAh)
        rlca
        jr nc,f5sw2
f5sw3:  and 40h
        jr z,f5send
        ld a,(f5val)            ; 13: the write loop takes 2 cycles more
        out (0FBh),a
        inc hl
        dec de
        ld a,d
        or e
        jr nz,f5sw1
        ret
f5sw2:  inc bc
        jr f5sw1
f5send: ld a,1
        ld (f5end),a
        ret

; --- BC loops of 26 cycles
f5dly:  ld a,b
        or c
        ret z
f5dl1:  dec bc
        ld a,b
        or c
        jr nz,f5dl1
        ret

f5dir:  db 0
f5s1:   dw 0
f5n1:   dw 0
f5s2:   dw 0
f5n2:   dw 0
f5val:  db 0
f5end:  db 0
f5cnt:  dw 0
f5pol:  dw 0
f5tmp:  ds 8
; Format a Track (MFM): drive/head, N, SC, GPL, D; then C H R N of each sector
f5fmt0: db 4Dh, 01h, 01h, 04h, 32h, 66h
        db 27h, 00h, 01h, 01h
        db 27h, 00h, 02h, 01h
        db 27h, 00h, 03h, 01h
        db 27h, 00h, 04h, 01h
; command (9 bytes), read 0 / write 1, stall first, part 1, stall, part 2, the byte (TC after part 2)
f5c3:   db 46h, 01h, 27h, 00h, 01h, 01h, 04h, 0Eh, 0FFh
        db 0
        dw 0, 256, 0, 0
        db 0
f5c4:   db 46h, 01h, 27h, 00h, 01h, 01h, 04h, 0Eh, 0FFh
        db 0
        dw 330, 256, 0, 0
        db 0
f5c5:   db 46h, 01h, 27h, 00h, 01h, 01h, 04h, 0Eh, 0FFh
        db 0
        dw 0, 16, 330, 240
        db 0
f5c6:   db 45h, 01h, 27h, 00h, 02h, 01h, 04h, 0Eh, 0FFh
        db 1
        dw 330, 256, 0, 0
        db 77h
f5c7:   db 46h, 01h, 27h, 00h, 02h, 01h, 04h, 0Eh, 0FFh
        db 0
        dw 0, 256, 0, 0
        db 0
f5subend:
        dephase
