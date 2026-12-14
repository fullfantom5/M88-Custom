; ---------------------------------------------------------------------------
;  Page 2B (menu page 2, key B): the OPN/OPNA busy flag, on track 10 after page 2A
;  Status bit 7 (BUSY) is set while the chip takes in a write. Each case waits for the flag to clear, makes one
;  write, then reads the status port six times, 12 T-states apart (IN r,(C)), and keeps polling while it stays set.
;  There are no real-machine figures here yet, so every row is information:
;    1 address 40h on 44h, read 44h          5 second half: 40h = 7Fh on 46h/47h, read 46h
;    2 FM data 40h = 7Fh, read 44h           6 the same write, read 44h
;    3 SSG data 08h = 00h, read 44h          7 address 2Dh (prescaler 1/6, the default) on 44h, read 44h
;    4 FM data 40h = 7Fh, read 46h
;  Each row shows the six reads (B = busy, . = clear) and how many more polls stayed busy (255 = timeout).
;  E980h-E98Dh: a mask (bit 5 = the first read) and the poll count for each case, +3Eh runs, +3Fh AAh at the end.
; ---------------------------------------------------------------------------

OBRES   equ 0E980h

obpage: di
        ld sp,0C000h
        ld hl,OBRES+3Eh         ; runs (main zeroes it)
        inc (hl)
        call cls
        ld hl,m_obtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(OBRES+3Eh)
        call hex2
        ld b,0FFh               ; the chip's ID: 01h on the OPNA
        call opnr
        ld (obid),a

        ld hl,obcase            ; the cases: write port, value, status port; address first unless 0
        ld de,OBRES
        ld a,7
obc1:   push af
        push de
        ld a,(hl)               ; the address port, or 0 for none
        inc hl
        or a
        jr z,obc2
        ld c,a
        ld a,(hl)
        out (c),a
        call obdly              ; let an address write's own busy pass
obc2:   inc hl
        ld a,(hl)               ; the write
        ld (obwp),a
        inc hl
        ld a,(hl)
        ld (obwv),a
        inc hl
        ld a,(hl)               ; the status port to read
        ld (obsp),a
        inc hl
        push hl
        call obone
        pop hl
        pop de
        ld a,(obmask)
        ld (de),a
        inc de
        ld a,(obpoll)
        ld (de),a
        inc de
        pop af
        dec a
        jr nz,obc1

        ld hl,m_obhead          ; the rows
        ld de,TV+ROW*2+2
        call print
        ld hl,m_obhd2
        ld de,TV+ROW*3+2
        call print
        ld hl,obtxt
        ld de,OBRES
        ld a,4
obr1:   ld (obrow),a
        push de
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        push hl
        ex de,hl
        call vslab              ; the label, DE at column 26
        pop hl
        ex (sp),hl              ; HL = the results, the table on the stack
        ld a,(obrow)            ; rows 7-9 (cases 4-6) need the OPNA
        cp 7
        jr c,obr4
        cp 10
        jr nc,obr4
        ld a,(obid)
        cp 1
        jr z,obr4
        inc hl
        inc hl
        push hl
        ld hl,m_obno
        call print
        jr obr5
obr4:
        ld b,6
        ld c,(hl)
        sla c
        sla c
obr2:   sla c
        ld a,'B'
        jr c,obr3
        ld a,'.'
obr3:   ld (de),a
        inc de
        inc de
        djnz obr2
        inc hl
        ld a,(hl)
        inc hl
        push hl
        inc de
        call tcdec
        ld hl,m_tcinfo
        call print
obr5:   pop de                  ; DE = the next results
        pop hl                  ; HL = the next label
        ld a,(obrow)
        inc a
        cp 11
        jr nz,obr1

        ld hl,m_obref
        ld de,TV+ROW*12+2
        call print
        ld hl,m_obref2
        ld de,TV+ROW*13+2
        call print

        ld a,0AAh
        ld (OBRES+3Fh),a
        ld hl,m_kfend
        ld de,TV+ROW*15+2
        call print
obkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,obpage
        jr obkey

; --- one case: wait for the flag to clear, write (obwv) to port (obwp), then read port (obsp)
obone:  ld a,(obsp)
        ld c,a
        ld b,0
obo1:   in a,(c)                ; wait until not busy (or give up)
        rlca
        jr nc,obo2
        djnz obo1
obo2:   ld a,(obwp)
        ld c,a
        ld a,(obsp)
        ld l,a
        ld a,(obwv)
        out (c),a
        ld c,l
        in a,(c)                ; six reads 12 T-states apart
        in d,(c)
        in e,(c)
        in h,(c)
        in l,(c)
        in b,(c)
        push bc
        ld c,0                  ; the mask: bit 5 = the first read
        rlca
        rl c
        ld a,d
        rlca
        rl c
        ld a,e
        rlca
        rl c
        ld a,h
        rlca
        rl c
        ld a,l
        rlca
        rl c
        pop de                  ; D = the sixth read, E = the port
        ld a,d
        rlca
        rl c
        ld a,c
        ld (obmask),a
        ld c,e
        ld b,0                  ; the polls that stay busy after the six reads
obo3:   in a,(c)
        rlca
        jr nc,obo4
        inc b
        jr nz,obo3
        dec b
obo4:   ld a,b
        ld (obpoll),a
        ret

; --- about 200 T-states
obdly:  ld b,15
obd1:   djnz obd1
        ret

obwp:   db 0
obwv:   db 0
obsp:   db 0
obmask: db 0
obpoll: db 0
obrow:  db 0
obid:   db 0

;         address port, address, write port, value, status port
obcase: db 0,    0,   44h, 40h, 44h     ; 1 an address write
        db 44h, 40h, 45h, 7Fh, 44h      ; 2 FM data (TL of channel 1, operator 1: silent)
        db 44h, 08h, 45h, 00h, 44h      ; 3 SSG data (channel A volume 0)
        db 44h, 40h, 45h, 7Fh, 46h      ; 4 FM data, read on 46h
        db 46h, 40h, 47h, 7Fh, 46h      ; 5 second half data (channel 4)
        db 46h, 40h, 47h, 7Fh, 44h      ; 6 the same, read on 44h
        db 0,    0,   44h, 2Dh, 44h     ; 7 the prescaler address

obtxt:  dw m_ob1, m_ob2, m_ob3, m_ob4, m_ob5, m_ob6, m_ob7

m_obtitle: db "M88-Custom test disk - OPN busy flag", 0
m_obhead: db "Status bit 7 after one write: six reads 12 T apart (3.0 us at 4 MHz, 1.5 at 8)", 0
m_obhd2: db "B = busy, . = clear; then the polls that stayed busy (38 T each)", 0
m_ob1:  db "1 Address 40h, 44h", 0
m_ob2:  db "2 FM data, 44h", 0
m_ob3:  db "3 SSG data, 44h", 0
m_ob4:  db "4 FM data, read 46h", 0
m_ob5:  db "5 2nd half data, 46h", 0
m_ob6:  db "6 2nd half data, 44h", 0
m_ob7:  db "7 Address 2Dh, 44h", 0
m_obno: db "no OPNA (OPN only): 46h is not there", 0
m_obref: db "ePC-8801MA: busy for 2.13 us (OPN) or 4.25 us (OPNA) on 44h, 8 us on 46h,", 0
m_obref2: db "after data writes and the 2Dh-2Fh addresses (XM8's figures). M88: never busy.", 0
