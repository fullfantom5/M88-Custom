; ---------------------------------------------------------------------------
;  Page 2D, the part that runs in the disk unit: on track 11, which main loads to 0100h-0FFFh with track 10
;  (page 2D sends it to the disk unit; nothing runs it at 0100h)
;  First the main side's table and strings, then the disk unit's program
; --- page 2D's program to the disk unit (pages 2E on use its routines too)
f3load: ld hl,f3src
        ld de,F3SUB
        ld bc,f3subend-F3SUB
; --- BC bytes at HL to DE in the disk unit (DISK.ROM's 0Ch: load memory)
f3send: ld a,0Ch
        call sendcmd
        ld a,d
        call sendbyte
        ld a,e
        call sendbyte
        ld a,b
        call sendbyte
        ld a,c
        call sendbyte
f3sb1:  ld a,(hl)
        call sendbyte
        inc hl
        dec bc
        ld a,b
        or c
        jr nz,f3sb1
        ret

; --- run the disk unit's program at HL (0Dh), then fetch B bytes from F3SR to DE (0Bh: send memory, which waits
;     until the program is back in DISK.ROM)
f3exec: push de
        push bc
        ld a,0Dh
        call sendcmd
        ld a,h
        call sendbyte
        ld a,l
        call sendbyte
        ld a,0Bh
        call sendcmd
        ld a,F3SR/256
        call sendbyte
        ld a,F3SR&255
        call sendbyte
        xor a
        call sendbyte
        pop bc
        ld a,b
        call sendbyte
        pop hl
f3e1:   call recvbyte
        ld (hl),a
        inc hl
        djnz f3e1
        ret

; row, label, offset in the results, bytes shown, the expected bytes, the masks
f3tab:  db 2
        dw m_dd1
        db 00h, 4
        dw f3x1, f3m4
        db 3
        dw m_dd2
        db 04h, 6
        dw f3x2, f3mall
        db 4
        dw m_dd3
        db 0Ah, 11
        dw f3x3, f3mall
        db 5
        dw m_dd4
        db 15h, 11
        dw f3x4, f3mall
        db 6
        dw m_dd5
        db 20h, 11
        dw f3x5, f3mall
        db 7
        dw m_dd6
        db 2Bh, 3
        dw f3x6, f3m6
        db 8
        dw m_dd7
        db 2Eh, 3
        dw f3x7, f3mall
        db 9
        dw m_dd8
        db 31h, 7
        dw f3x8, f3mall
        db 10
        dw m_dd9
        db 38h, 7
        dw f3x9, f3mall
        db 11
        dw m_dd10
        db 3Fh, 7
        dw f3x10, f3mall
        db 12
        dw m_dd11
        db 46h, 7
        dw f3x11, f3m11
        db 13
        dw m_dd12
        db 4Dh, 1
        dw f3x12, f3mall
        db 0

; reads: ST0 ST1 ST2, bytes (high, low), bytes not as expected (high, low), C H R N
f3x1:   db 21h, 00h, 21h, 25h
f3x2:   db 01h, 00h, 00h, 05h, 00h, 00h
f3x3:   db 45h, 80h, 00h, 08h, 00h, 02h, 00h, 26h, 00h, 01h, 02h
f3x4:   db 05h, 00h, 00h, 04h, 00h, 02h, 00h, 25h, 01h, 02h, 02h
f3x5:   db 41h, 80h, 00h, 02h, 00h, 00h, 00h, 26h, 00h, 01h, 02h
f3x6:   db 41h, 01h, 00h
f3x7:   db 41h, 04h, 00h
f3x8:   db 01h, 00h, 00h, 02h, 00h, 00h, 00h
f3x9:   db 01h, 04h, 00h, 02h, 00h, 00h, 00h
f3x10:  db 05h, 00h, 08h, 25h, 01h, 02h, 02h
f3x11:  db 45h, 80h, 04h, 00h, 00h, 00h, 00h
f3x12:  db 80h
f3m4:   db 0FFh, 0FFh, 0FFh, 0FFh
f3m6:   db 0FFh, 01h, 0FFh
f3m11:  db 0FFh, 0FFh, 0FFh, 0, 0, 0, 0
f3mall: db 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh

m_ddtitle: db "M88-Custom test disk - FDC 3: multi-track, Scan (drive 2)", 0
m_dd1:  db "1 Recal, seek 37", 0
m_dd2:  db "2 Format side 0, 1", 0
m_dd3:  db "3 Read MT 0R3-1R3", 0
m_dd4:  db "4 Read MT, TC at 1K", 0
m_dd5:  db "5 Read 0R3, no MT", 0
m_dd6:  db "6 Read in FM (MA)", 0
m_dd7:  db "7 Read R1 with N 1", 0
m_dd8:  db "8 Read Track, TC", 0
m_dd9:  db "9 Read Track R5", 0
m_dd10: db "10 Scan Equal, hit", 0
m_dd11: db "11 Scan Equal, miss", 0
m_dd12: db "12 Version (10h)", 0

; ---------------------------------------------------------------------------
;  Runs in the disk unit at F3SUB (its RAM is 4000h-7FFFh; DISK.ROM keeps 7F00h-7FFFh)
f3src:
        phase F3SUB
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
        ld a,0Fh                ; Seek drive 2 to cylinder 37
        call f3out
        ld a,01h
        call f3out
        ld a,25h
        call f3out
        call f3wait
        ld a,08h
        call f3out
        call f3rslt

        ld de,f3fmt0            ; 2: Format side 0, then side 1
        call f3fmt
        ld de,f3fmt1
        call f3fmt

        ld de,f3c3              ; 3-9
        call f3read
        ld de,f3c4
        call f3read
        ld de,f3c5
        call f3read
        ld de,f3c6
        call f3short
        ld de,f3c7
        call f3short
        ld de,f3c8
        call f3rd7
        ld de,f3c9
        call f3rd7
        ld de,f3c10             ; 10-11
        call f3scan
        ld de,f3c11
        call f3scan
        ld a,10h                ; 12: Version
        call f3out
        call f3rslt

        ld a,0FFh               ; DISK.ROM's track in its buffer: none
        ld (7F18h),a
        jp 00C1h

; --- Format a Track: the 6 bytes and 3 IDs at DE; ST0 ST1 ST2 to HL
f3fmt:  ld b,6+12
f3f1:   ld a,(de)
        inc de
        call f3out
        djnz f3f1
        push hl
        ld hl,f3tmp7
        call f3rslt
        pop hl
        ld de,f3tmp7
        ex de,hl
        ldi
        ldi
        ldi
        ex de,hl
        ret

; --- a read with only ST0 ST1 ST2 kept
f3short: push hl
        ld hl,f3tmp11
        call f3read
        pop hl
        ld de,f3tmp11
        ex de,hl
        ldi
        ldi
        ldi
        ex de,hl
        ret

; --- a read with ST0 ST1 ST2, the counts, C H R N not kept (7 bytes)
f3rd7:  push hl
        ld hl,f3tmp11
        call f3read
        pop hl
        ld de,f3tmp11
        ex de,hl
        ld bc,7
        ldir
        ex de,hl
        ret

; --- the command at DE (9 bytes), then the byte count for TC (0: none) and the byte expected: the data
;     to F3BUF; at HL ST0 ST1 ST2, the bytes (high, low), those not as expected (high, low), C H R N
f3read: call f3cmd9
        ld a,(de)
        ld (f3tcl),a
        inc de
        ld a,(de)
        ld (f3tcl+1),a
        inc de
        ld a,(de)
        ld (f3exb),a
        push hl
        ld hl,F3BUF
        ld bc,0
f3r1:   in a,(0FAh)
        bit 7,a
        jr z,f3r1
        bit 5,a
        jr z,f3r3               ; the result phase
        in a,(0FBh)
        ld (hl),a
        inc hl
        inc bc
        ld a,(f3tcl)
        cp c
        jr nz,f3r1
        ld a,(f3tcl+1)
        cp b
        jr nz,f3r1
        in a,(0F8h)             ; TC
        jr f3r1
f3r3:   ld (f3cnt),bc
        ld hl,f3rtmp
        call f3rslt
        ld hl,F3BUF
        ld de,(f3cnt)
        ld bc,0
f3r4:   ld a,d
        or e
        jr z,f3r6
        ld a,(f3exb)
        cp (hl)
        jr z,f3r5
        inc bc
f3r5:   inc hl
        dec de
        jr f3r4
f3r6:   pop hl
        push bc
        ld de,f3rtmp
        ex de,hl
        ldi
        ldi
        ldi
        ex de,hl
        ld a,(f3cnt+1)
        ld (hl),a
        inc hl
        ld a,(f3cnt)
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

; --- Scan: the command at DE (9 bytes), then the byte the CPU gives each time the FDC asks; the result (7) at HL
f3scan: call f3cmd9
        ld a,(de)
        ld (f3exb),a
f3s1:   in a,(0FAh)
        bit 7,a
        jr z,f3s1
        bit 6,a
        jr nz,f3rslt             ; the result phase
        ld a,(f3exb)
        out (0FBh),a
        jr f3s1

; --- 9 bytes at DE to the FDC
f3cmd9: ld b,9
f3k1:   ld a,(de)
        inc de
        call f3out
        djnz f3k1
        ret

; --- Sense Interrupt Status until it has nothing to report (8 at most)
f3drain: ld b,8
f3n1:   push hl
        push bc
        ld a,08h
        call f3out
        ld hl,F3SCR
        call f3rslt
        pop bc
        pop hl
        ld a,(F3SCR)
        cp 80h
        ret z
        djnz f3n1
        ret

; --- A to the FDC when it asks for a byte
f3out:  push af
f3o1:   in a,(0FAh)
        and 0C0h
        cp 80h
        jr nz,f3o1
        pop af
        out (0FBh),a
        ret

; --- the result bytes to HL, until the FDC wants a command again
f3rslt:  in a,(0FAh)
        bit 7,a
        jr z,f3rslt
        bit 6,a
        ret z
        in a,(0FBh)
        ld (hl),a
        inc hl
        jr f3rslt

; --- until the FDC is ready (RQM), then until no drive is seeking
f3wait: in a,(0FAh)
        rlca
        jr nc,f3wait
f3w1:   in a,(0FAh)
        and 0Fh
        jr nz,f3w1
        ret

f3tcl:  dw 0
f3exb:  db 0
f3cnt:  dw 0
f3rtmp:  db 0, 0, 0, 0, 0, 0, 0, 0
f3tmp7: db 0, 0, 0, 0, 0, 0, 0, 0
f3tmp11: ds 11
; Format a Track (MFM): drive/head, N, SC, GPL, D; then C H R N of each sector
f3fmt0: db 4Dh, 01h, 02h, 03h, 54h, 11h
        db 25h, 00h, 01h, 02h
        db 25h, 00h, 02h, 02h
        db 25h, 00h, 03h, 02h
f3fmt1: db 4Dh, 05h, 02h, 03h, 54h, 22h
        db 25h, 01h, 01h, 02h
        db 25h, 01h, 02h, 02h
        db 25h, 01h, 03h, 02h
; Read (MFM): command, drive/head, C, H, R, N, EOT, GPL, DTL; then TC after (0: none), the byte
f3c3:   db 0C6h, 01h, 25h, 00h, 03h, 02h, 03h, 1Bh, 0FFh
        dw 0
        db 22h
f3c4:   db 0C6h, 01h, 25h, 00h, 03h, 02h, 03h, 1Bh, 0FFh
        dw 0400h
        db 22h
f3c5:   db 46h, 01h, 25h, 00h, 03h, 02h, 03h, 1Bh, 0FFh
        dw 0
        db 11h
f3c6:   db 06h, 01h, 25h, 00h, 01h, 02h, 01h, 1Bh, 0FFh
        dw 0
        db 11h
f3c7:   db 46h, 01h, 25h, 00h, 01h, 01h, 01h, 1Bh, 0FFh
        dw 0
        db 11h
f3c8:   db 42h, 01h, 25h, 00h, 01h, 02h, 03h, 1Bh, 0FFh
        dw 0200h
        db 11h
f3c9:   db 42h, 01h, 25h, 00h, 05h, 02h, 03h, 1Bh, 0FFh
        dw 0200h
        db 11h
; Scan Equal (MFM): command, drive/head, C, H, R, N, EOT, GPL, STP; then the CPU's byte
f3c10:  db 51h, 05h, 25h, 01h, 01h, 02h, 03h, 1Bh, 01h
        db 22h
f3c11:  db 51h, 05h, 25h, 01h, 01h, 02h, 03h, 1Bh, 01h
        db 33h
f3subend:
        dephase
