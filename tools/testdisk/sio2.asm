; ---------------------------------------------------------------------------
;  Page 2A (menu page 2, key A): the SSG's I/O ports, on track 10 after page Z
;  Register 7 bits 6 and 7 make ports A (0Eh) and B (0Fh) outputs. As the YM2203 data sheet and ymfm (MAME) have
;  it, a port set to output reads back what was written to it; set to input it reads the pins (on the PC-8801 the
;  joystick connector).
;    1 both inputs (7 = 3Fh): 0Eh, 0Fh as the pins give them (information)
;    2 port A output (7 = 7Fh), 0Eh = 5Ah: 0Eh reads 5A
;    3 port B output (7 = BFh), 0Fh = A5h: 0Fh reads A5
;    4 both inputs again: the pins as in 1, not what was written
;    5 the status register's busy bit (7) after a data write: polls until it clears (information)
;    E940h-E946h the results, +3Eh runs, +3Fh AAh at the end. Register 7 is put back.
; ---------------------------------------------------------------------------

SIRES   equ 0E940h

sipage: di
        ld sp,0C000h
        ld hl,SIRES+3Eh         ; runs (main zeroes it)
        inc (hl)
        call cls
        ld hl,m_sititle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(SIRES+3Eh)
        call hex2

        ld b,7
        call opnr
        ld (si7),a
        ld bc,073Fh             ; 1
        call opnw
        ld b,0Eh
        call opnr
        ld (SIRES+0),a
        ld b,0Fh
        call opnr
        ld (SIRES+1),a
        ld bc,077Fh             ; 2
        call opnw
        ld bc,0E5Ah
        call opnw
        ld b,0Eh
        call opnr
        ld (SIRES+2),a
        ld bc,07BFh             ; 3 (port A input again)
        call opnw
        ld bc,0FA5h
        call opnw
        ld b,0Fh
        call opnr
        ld (SIRES+3),a
        ld b,0Eh                ; 4
        call opnr
        ld (SIRES+4),a
        ld bc,073Fh
        call opnw
        ld b,0Fh
        call opnr
        ld (SIRES+5),a
        ld a,(si7)
        ld c,a
        ld b,7
        call opnw
        ld bc,407Fh             ; 5: TL of channel 1, operator 1 (silent)
        call opnw
        ld b,0
si1:    in a,(OPA)
        rlca
        jr nc,si2
        inc b
        jr nz,si1
        dec b
si2:    ld a,b
        ld (SIRES+6),a

        ld a,2                  ; the rows
        ld hl,m_si1
        call vslab
        ld hl,SIRES+0
        ld b,2
        call qhex
        ld hl,m_tcinfo
        call print
        ld hl,six2
        ld de,SIRES+2
        ld a,1
        ld (ganum),a
        ld a,3
        ld bc,m_si2
        call garown
        ld hl,six3
        ld de,SIRES+3
        ld a,1
        ld (ganum),a
        ld a,4
        ld bc,m_si3
        call garown
        ld hl,SIRES+0
        ld de,SIRES+4
        ld a,2
        ld (ganum),a
        ld a,5
        ld bc,m_si4
        call garown
        ld a,6
        ld hl,m_si5
        call vslab
        ld a,(SIRES+6)
        call tcdec
        ld hl,m_tcinfo
        call print

        ld a,0AAh
        ld (SIRES+3Fh),a
        ld hl,m_kfend
        ld de,TV+ROW*14+2
        call print
sikey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,sipage
        jr sikey

si7:    db 0
six2:   db 5Ah
six3:   db 0A5h

m_sititle: db "M88-Custom test disk - SSG I/O ports", 0
m_si1:  db "1 Inputs: 0Eh 0Fh", 0
m_si2:  db "2 A out, 0Eh = 5Ah", 0
m_si3:  db "3 B out, 0Fh = A5h", 0
m_si4:  db "4 Inputs again", 0
m_si5:  db "5 Busy after a write", 0
