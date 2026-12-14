; ---------------------------------------------------------------------------
;  Page V: FDC seeks on two drives, on track 9 after page U
;  The part from vssrc on runs in the disk unit at 5000h (as page R's does) and drives the FDC by polling:
;    1 Recalibrate drives 1 and 2 one after the other, then Sense Interrupt Status three times: one result for
;      each drive (ST0 20h/21h, cylinder 0) and then 80h (nothing to report). The two are shown in drive order.
;    2 Seek drive 1 to 5 and drive 2 to 30 one after the other: the status register's busy bits right after
;      (03h), then the same three Sense Interrupt Status: 20 05, 21 1E, 80
;    3 Seek drive 1 to 5 again, where it is: 20 05, then 80
;    4 Seek drive 3 (no drive): Sense Interrupt Status twice (information)
;    5 Seek drive 1 from 0 to 10 with DISK.ROM's step rate (Specify SRT Dh: 3 units) and with SRT 0 (16 units),
;      counted in polling loops; the second over the first, x 10: 45-56 (16/3 = 5.3 a step, less with the
;      fixed part of a seek)
;    6 Waits for the FDC that ran out (00)
;    E800h-E81Ah the results; +3Eh runs, +3Fh AAh at the end. The drives end recalibrated, DISK.ROM's Specify
;    put back.
; ---------------------------------------------------------------------------

FSRES    equ 0E800h
VSUB    equ 5000h               ; in the disk unit: the program, its results
VSR     equ 4100h
VLEN    equ 1Ah

vspage: di
        ld sp,0C000h
        ld hl,FSRES+3Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,FSRES
        ld b,3Eh
fvsclr:  ld (hl),0FFh
        inc hl
        djnz fvsclr
        call cls
        ld hl,m_vstitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(FSRES+3Eh)
        call hex2
        ld hl,m_kfwait
        ld de,TV+ROW*2+2
        call print

        ld a,0Ch                ; load memory: address, length, the bytes
        call sendcmd
        ld a,VSUB/256
        call sendbyte
        ld a,VSUB&255
        call sendbyte
        ld a,(vssubend-VSUB)/256
        call sendbyte
        ld a,(vssubend-VSUB)&255
        call sendbyte
        ld hl,vssrc
        ld bc,vssubend-VSUB
vs1:    ld a,(hl)
        call sendbyte
        inc hl
        dec bc
        ld a,b
        or c
        jr nz,vs1
        ld a,0Dh                ; execute
        call sendcmd
        ld a,VSUB/256
        call sendbyte
        ld a,VSUB&255
        call sendbyte
        ld a,0Bh                ; send memory (waits until the program is back in DISK.ROM)
        call sendcmd
        ld a,VSR/256
        call sendbyte
        ld a,VSR&255
        call sendbyte
        xor a
        call sendbyte
        ld a,VLEN
        call sendbyte
        ld hl,FSRES
        ld b,VLEN
vs2:    call recvbyte
        ld (hl),a
        inc hl
        djnz vs2
        ld hl,FSRES+00h          ; checks 1 and 2: the two drives' results in drive order
        call vsort
        ld hl,FSRES+07h
        call vsort

        ld de,TV+ROW*2+2
        call clrfield
        ld hl,vx1                ; 1
        ld (vsexp),hl
        ld a,2
        ld hl,m_vs1
        call vslab
        ld hl,FSRES+00h
        ld b,6
        call vschk
        ld hl,vx2                ; 2
        ld (vsexp),hl
        ld a,3
        ld hl,m_vs2
        call vslab
        ld hl,FSRES+06h
        ld b,7
        call vschk
        ld hl,vx3                ; 3
        ld (vsexp),hl
        ld a,4
        ld hl,m_vs3
        call vslab
        ld hl,FSRES+0Dh
        ld b,4
        call vschk
        ld a,5                  ; 4
        ld hl,m_vs4
        call vslab
        ld hl,FSRES+11h
        ld b,4
        call qhex
        ld hl,m_tcinfo
        call print
        ld a,6                  ; 5
        ld hl,m_vs5
        call vslab
        ld hl,(FSRES+15h)
        call decw
        ld a,' '
        ld (de),a
        inc de
        ld hl,(FSRES+17h)
        call decw
        ld hl,m_vsrat
        call print
        ld hl,(FSRES+15h)       ; the ratio x 10: B over A/10, by subtraction
        ld de,10
        call fvdiv
        ld a,b
        or c
        jr z,fvr2
        ld d,b
        ld e,c
        ld hl,(FSRES+17h)
        call fvdiv
        ld a,b
        or a
        jr z,fvr1
        ld c,0FFh
fvr1:    ld a,c
        jr fvr3
fvr2:    ld a,0FFh
fvr3:    ld (FSRES+1Ah),a
        ld a,6
        ld b,42
        call rowcol
        ld a,(FSRES+1Ah)
        call tcdec
        ld a,(FSRES+1Ah)
        sub 45
        cp 12
        ld a,0
        jr c,fvr4
        inc a
fvr4:    or a
        ld a,6
        call qok
        ld hl,vx6                ; timeouts
        ld (vsexp),hl
        ld a,7
        ld hl,m_vs6
        call vslab
        ld hl,FSRES+19h
        ld b,1
        call vschk

        ld a,0AAh
        ld (FSRES+3Fh),a
        ld hl,m_kfend
        ld de,TV+ROW*14+2
        call print
fvskey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,vspage
        jr fvskey

; --- the label at HL on row A at column 2; DE = column 26 of the row
vslab:  push af
        ld b,2
        call rowcol
        call print
        pop af
        ld b,26
        jp rowcol

; --- the B bytes at HL shown at DE, then those at VSEXP in brackets; OK or WRONG on row A
vschk:  ld (vsrow),a
        ld a,b
        ld (vsn),a
        push hl
        call qhex
        ld a,'('
        ld (de),a
        inc de
        ld hl,(vsexp)
        ld a,(vsn)
        ld b,a
        call qhex
        dec de
        ld a,')'
        ld (de),a
        pop hl
        ld de,(vsexp)
        ld a,(vsn)
        ld b,a
        call qcmp
        ld a,(vsrow)
        jp qok

; --- BC = HL / DE (DE not 0), by subtraction
fvdiv:   ld bc,0
fvdv1:   or a
        sbc hl,de
        ret c
        inc bc
        jr fvdv1

; --- the two Sense Interrupt Status results at HL (ST0, cylinder each) put in order of ST0
vsort:  ld a,(hl)
        inc hl
        inc hl
        cp (hl)
        ret c
        ret z
        ld b,(hl)               ; swap the pairs
        ld (hl),a
        dec hl
        dec hl
        ld (hl),b
        inc hl
        ld a,(hl)
        inc hl
        inc hl
        ld b,(hl)
        ld (hl),a
        dec hl
        dec hl
        ld (hl),b
        ret

vsrow:  db 0
vsn:    db 0
vsexp:  dw 0

; the expected bytes
vx1:    db 20h, 00h, 21h, 00h, 80h, 0FFh
vx2:    db 03h, 20h, 05h, 21h, 1Eh, 80h, 0FFh
vx3:    db 20h, 05h, 80h, 0FFh
vx6:    db 00h

m_vstitle: db "M88-Custom test disk - FDC seeks on two drives", 0
m_vs1:  db "1 Recal 1+2: SIS x3", 0
m_vs2:  db "2 Seek 5+30: MSR SIS", 0
m_vs3:  db "3 Seek 5 again: SIS x2", 0
m_vs4:  db "4 Seek drive 3: SIS x2", 0
m_vs5:  db "5 Seek 10: SRT D, 0", 0
m_vsrat: db " x10:", 0
m_vs6:  db "6 Waits that timed out", 0

; ---------------------------------------------------------------------------
;  Runs in the disk unit at VSUB
vssrc:
        phase VSUB
        di
        xor a
        ld (VSR+19h),a          ; timeouts
        ld hl,VSR
        call vdrain
        ld a,07h                ; 1: Recalibrate drives 1 and 2
        call vout
        xor a
        call vout
        ld a,07h
        call vout
        ld a,01h
        call vout
        call vidle
        call vsis
        call vsis
        call vsis
        ld de,vcs2              ; 2: Seek drive 1 to 5, drive 2 to 30
        call vcmd3
        ld de,vcs3
        call vcmd3
        in a,(0FAh)
        and 0Fh
        ld (hl),a
        inc hl
        call vidle
        call vsis
        call vsis
        call vsis
        ld de,vcs2              ; 3: drive 1 to 5 again
        call vcmd3
        call vidle
        call vsis
        call vsis
        ld de,vcs4              ; 4: drive 3
        call vcmd3
        call vidle
        call vsis
        call vsis
        ld de,vcrec             ; 5: drive 1 to 0, then to 30 timed, with SRT Dh
        call vcmd2
        call vidle
        call vdrain
        ld de,vcs5
        call vcmd3
        call vcount
        ld (hl),e
        inc hl
        ld (hl),d
        inc hl
        call vdrain
        ld de,vcsp0             ; SRT 0
        call vcmd3
        ld de,vcrec
        call vcmd2
        call vidle
        call vdrain
        ld de,vcs5
        call vcmd3
        call vcount
        ld (hl),e
        inc hl
        ld (hl),d
        call vdrain
        ld de,vcspd             ; DISK.ROM's Specify back; both drives to 0
        call vcmd3
        ld de,vcrec
        call vcmd2
        ld de,vcrec2
        call vcmd2
        call vidle
        call vdrain
        ld a,0FFh               ; DISK.ROM's track in its buffer: none
        ld (7F18h),a
        jp 00C1h

; --- Sense Interrupt Status: two bytes at HL (the second FFh when there is only one)
vsis:   ld a,0FFh
        ld (VSR+20h),a
        ld (VSR+21h),a
        push hl
        ld a,08h
        call vout
        ld hl,VSR+20h
        call vfres
        pop hl
        ld a,(VSR+20h)
        ld (hl),a
        inc hl
        ld a,(VSR+21h)
        ld (hl),a
        inc hl
        ret

; --- 2 or 3 command bytes at DE
vcmd3:  ld a,(de)
        inc de
        call vout
vcmd2:  ld a,(de)
        inc de
        call vout
        ld a,(de)
        jp vout

; --- until no drive seeks (MSR bits 0-3): DE = polling loops (FFFFh past that); about 3 s at most (then a timeout)
vcount: push hl
        ld hl,0
        ld c,0
vc1:    in a,(0FAh)
        and 0Fh
        jr z,vc3
        inc hl
        ld a,h
        or l
        jr nz,vc1
        inc c
        ld a,c
        cp 4
        jr nz,vc1
        call vto
vc3:    ex de,hl
        ld a,c
        or a
        jr z,vc4
        ld de,0FFFFh
vc4:    pop hl
        ret
vidle:  push de
        call vcount
        pop de
        ret
vto:    ld a,(VSR+19h)
        inc a
        ld (VSR+19h),a
        ret

; --- Sense Interrupt Status until it has nothing to report (8 at most)
vdrain: ld b,8
vd1:    push hl
        push bc
        ld a,08h
        call vout
        ld hl,VSR+20h
        call vfres
        pop bc
        pop hl
        ld a,(VSR+20h)
        cp 80h
        ret z
        djnz vd1
        ret

; --- A to the FDC when it asks for a byte
vout:   push af
vo1:    in a,(0FAh)
        and 0C0h
        cp 80h
        jr nz,vo1
        pop af
        out (0FBh),a
        ret

; --- the result bytes to HL, until the FDC wants a command again
vfres:   in a,(0FAh)
        bit 7,a
        jr z,vfres
        bit 6,a
        ret z
        in a,(0FBh)
        ld (hl),a
        inc hl
        jr vfres

vcs2:   db 0Fh, 00h, 05h        ; Seek drive 1 to 5
vcs3:   db 0Fh, 01h, 1Eh        ; drive 2 to 30
vcs4:   db 0Fh, 02h, 05h        ; drive 3 to 5
vcs5:   db 0Fh, 00h, 0Ah        ; drive 1 to 10
vcrec:  db 07h, 00h             ; Recalibrate drive 1
vcrec2: db 07h, 01h             ; drive 2
vcsp0:  db 03h, 0Ah, 19h        ; Specify SRT 0, HUT Ah, HLT 0Ch, non-DMA
vcspd:  db 03h, 0DAh, 19h       ; DISK.ROM's
vssubend:
        dephase
