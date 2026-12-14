; ---------------------------------------------------------------------------
;  Page N: disk unit timing
;  The page sends page K's disk-unit part and its own (ksub to dtsubend) to the disk unit (command 0Ch) and
;  runs two programs there (0Dh):
;    1 dtspd: 2,000,000 cycles of a loop, timed from the main CPU with timer A at NA = 960 (72 x 64 clocks
;      of 3.9936 MHz, 1.1538 ms): 0.5 s at 4 MHz (433 periods, within 2)
;    then dtsub, polling the FDC (page K's helpers) and counting its own loops:
;    2 Read ID 17 times on cylinder 3, side 0: the sectors come in order (16 steps of +1, 16 after 1)
;    3 the 16 Read IDs after the first: one turn of the disk, 200 ms at 300 rpm (within 3 %)
;    4 a seek from cylinder 0 to 39: its time (information: it follows the step rate BASIC's DISK.ROM sets)
;    The disk unit runs at 4 MHz: its loops are 37 cycles (Read ID) and 33 (seek).
;    RES3+00h-01h periods of 1, +02h-03h seek loops, +04h-05h Read ID loops, +06h-16h the 17 sectors,
;    +17h steps in order, +3Eh runs, +3Fh AAh at the end
; ---------------------------------------------------------------------------

RES3    equ 0E500h
NRES    equ RES3
NSR     equ 4400h               ; the results in the disk unit: seek loops, Read ID loops, 17 sectors
NLEN    equ 21

dtpage: di
        ld sp,0C000h
        ld hl,NRES+3Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,NRES
        ld b,62
dtclr:  ld (hl),0FFh
        inc hl
        djnz dtclr
        call cls
        ld hl,m_dttitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(NRES+3Eh)
        call hex2
        ld hl,m_kfwait
        ld de,TV+ROW*2+2
        call print

        ld a,0Ch                ; load memory: page K's part and this page's
        call sendcmd
        ld a,ksub/256
        call sendbyte
        ld a,ksub&255
        call sendbyte
        ld a,(dtsubend-ksub)/256
        call sendbyte
        ld a,(dtsubend-ksub)&255
        call sendbyte
        ld hl,ksub
        ld bc,dtsubend-ksub
dt1:    ld a,(hl)
        call sendbyte
        inc hl
        dec bc
        ld a,b
        or c
        jr nz,dt1

        ; 1: the disk unit's speed
        ld a,0Dh
        call sendcmd
        ld a,dtspd/256
        call sendbyte
        ld a,dtspd&255
        call sendbyte
        ld bc,2D00h             ; the prescaler as after a reset
        call opnw
        ld bc,24F0h             ; timer A at NA = 960
        call opnw
        ld bc,2500h
        call opnw
        ld bc,2715h
        call opnw
        ld a,0Fh                ; ATN: the next command, taken when the program is back in DISK.ROM
        out (0FFh),a
        ld hl,0
dt2:    in a,(OPA)
        and 1
        jr z,dt3
        inc hl
        ld bc,2715h
        call opnw
dt3:    in a,(0FEh)
        bit 1,a                 ; RFD
        jr z,dt2
        ld (NRES),hl
        ld bc,2730h
        call opnw
        ld a,0Eh                ; ATN off, then the command byte, as SENDCMD does
        out (0FFh),a
        ld a,0Dh                ; execute dtsub
        call sendb2
        ld a,dtsub/256
        call sendbyte
        ld a,dtsub&255
        call sendbyte
        ld a,0Bh                ; send memory
        call sendcmd
        ld a,NSR/256
        call sendbyte
        ld a,NSR&255
        call sendbyte
        xor a
        call sendbyte
        ld a,NLEN
        call sendbyte
        ld hl,NRES+2
        ld b,NLEN
dt4:    call recvbyte
        ld (hl),a
        inc hl
        djnz dt4

        ld hl,NRES+6            ; 2: steps in order
        ld b,16
        ld c,0
dt5:    ld a,(hl)
        and 0Fh                 ; 16 -> 0
        inc a
        inc hl
        cp (hl)
        jr nz,dt6
        inc c
dt6:    djnz dt5
        ld a,c
        ld (NRES+17h),a

        ld de,TV+ROW*2+2
        call clrfield
        ; 1
        ld a,2
        ld hl,m_dt1
        call qlabel
        ld hl,(NRES)
        push hl
        call decw
        ld hl,m_dtx1
        call print
        pop hl
        ld bc,-431              ; 431-435
        add hl,bc
        ld a,h
        or a
        jr nz,dt7
        ld a,l
        cp 5
dt7:    ccf
        sbc a,a
        or a
        ld a,2
        call qok
        ; 2
        ld a,3
        ld hl,m_dt2
        call qlabel
        ld a,(NRES+17h)
        ld l,a
        ld h,0
        call decw
        ld hl,m_dtx2
        call print
        ld a,(NRES+17h)
        cp 16
        ld a,3
        call qok
        ld a,4
        ld b,4
        call rowcol
        ld hl,m_dtr
        call print
        ld hl,NRES+6
        ld b,17
        call qhex
        ; 3
        ld a,5
        ld hl,m_dt3
        call qlabel
        ld hl,(NRES+4)
        ld bc,37
        call dtms
        push hl
        ld hl,m_dtx3
        call print
        pop hl
        ld bc,-1940             ; 194.0-206.0 ms
        add hl,bc
        ld bc,121
        or a
        sbc hl,bc
        ccf
        sbc a,a
        or a
        ld a,5
        call qok
        ; 4
        ld a,6
        ld hl,m_dt4
        call qlabel
        ld hl,(NRES+2)
        ld bc,33
        call dtms
        ld hl,m_dtx4
        call print

        ld a,0AAh
        ld (NRES+3Fh),a
        ld hl,m_kfend
        ld de,TV+ROW*8+2
        call print
dtkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,dtpage
        jr dtkey

; --- HL loops of BC cycles at 4 MHz, as milliseconds with one decimal at DE; HL = the tenths
dtms:   push de
        ex de,hl
        call vmul               ; DEHL = loops x cycles
        ld bc,400               ; tenths of a ms: cycles / 400
        call vdiv
        ld (dtten),hl
        ld de,0
        ld bc,10
        call vdiv               ; HL = whole ms, BC = the tenth
        ld a,c
        ld (dtfrac),a
        pop de
        call decw
        ld a,'.'
        ld (de),a
        inc de
        ld a,(dtfrac)
        add a,'0'
        ld (de),a
        inc de
        ld hl,(dtten)
        ret

dtten:  dw 0
dtfrac: db 0

m_dttitle: db "M88-Custom test disk - disk unit timing", 0
m_dt1:  db "1 Disk CPU: 2M cycles", 0
m_dtx1: db " periods (expect 433)", 0
m_dt2:  db "2 17 Read IDs: steps of +1", 0
m_dtx2: db " (expect 16)", 0
m_dtr:  db "R: ", 0
m_dt3:  db "3 16 Read IDs (one turn)", 0
m_dtx3: db " ms (expect 200)", 0
m_dt4:  db "4 Seek 0 to 39", 0
m_dtx4: db " ms (information)", 0

; ---------------------------------------------------------------------------
;  Runs in the disk unit, with page K's helpers (kfout, kfres, kfwrq, kfwait, kfdrain)
dtspd:  ld e,2                  ; 2 x 38461 x 26 cycles
dts1:   ld bc,38461
dts2:   dec bc
        ld a,b
        or c
        jr nz,dts2
        dec e
        jr nz,dts1
        jp 00C1h

dtsub:  di
        call kfdrain
        ld a,07h                ; Recalibrate drive 1
        call kfout
        xor a
        call kfout
        call kfwait
        call dtsis
        ld a,0Fh                ; Seek to 39, timed
        call kfout
        xor a
        call kfout
        ld a,39
        call kfout
        call kfwrq
        ld de,0
dts3:   inc de                  ; 33 cycles
        in a,(0FAh)
        rrca
        jr c,dts3
        ld (NSR),de
        call dtsis
        ld a,0Fh                ; Seek to 3
        call kfout
        xor a
        call kfout
        ld a,3
        call kfout
        call kfwait
        call dtsis
        call dtrid              ; Read ID: the first one
        ld hl,NSR+4
        ld (hl),a
        inc hl
        ld de,0
        ld b,16
dts4:   push bc
        call dtrid
        ld (hl),a
        inc hl
        pop bc
        djnz dts4
        ld (NSR+2),de
        ld a,0FFh               ; DISK.ROM's track in its buffer: none
        ld (7F18h),a
        jp 00C1h

; --- Sense Interrupt Status, the result thrown away
dtsis:  ld a,08h
        call kfout
        push hl
        ld hl,KSCR
        call kfres
        pop hl
        ret

; --- Read ID on drive 1 side 0: A = R; DE counts the loops (37 cycles) until the result
dtrid:  ld a,4Ah
        call kfout
        xor a
        call kfout
dtr1:   inc de
        in a,(0FAh)
        bit 6,a
        jr z,dtr1
        push hl
        ld hl,KSCR
        call kfres
        pop hl
        ld a,(KSCR+5)
        ret
dtsubend:
