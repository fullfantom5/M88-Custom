; ---------------------------------------------------------------------------
;  Page 2C (menu page 2, key C): reading the OPN/OPNA registers back, on track 10 after page 2B
;  ymfm (MAME's YM2203/YM2608) as the reference: the SSG's registers read back all 8 bits as written (MAME: YM2149
;  no anomaly; only the AY-3-8910 masks unused bits); the FM registers can't be read (0); register FFh is the ID,
;  01h on the OPNA, 0 on the OPN. Port 47h and a shared address latch are where M88 (and ePC-8801MA) and ymfm differ,
;  so those rows are information.
;    1 SSG 00h-0Dh written FFh, read back      : the count of registers that differ, the first one and its value
;    2 SSG 00h-0Dh written 00h, read back      : the same
;    3 FM register 40h written 7Fh, read on 45h: 00
;    4 register FFh on 45h                     : 01 on the OPNA, 00 on the OPN
;    5 OPNA: 47h after 40h = 7Fh on 46h/47h    : information (ymfm 00; M88 the last byte written to 46h/47h)
;    6 OPNA: 47h after the address 41h alone    : information (the same)
;    7 OPNA: 45h with SSG 0Bh = 5Ah selected on 44h, after the address 40h on 46h: information (ymfm keeps one
;      address latch for both halves, so 00; M88 keeps two and reads 5A)
;  The SSG registers are saved first and put back. E9C0h-E9CAh the results, +3Eh runs, +3Fh AAh at the end.
; ---------------------------------------------------------------------------

RBRES   equ 0E9C0h

rbpage: di
        ld sp,0C000h
        ld hl,RBRES+3Eh         ; runs (main zeroes it)
        inc (hl)
        call cls
        ld hl,m_rbtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RBRES+3Eh)
        call hex2

        ld hl,rbsave            ; save the SSG's registers
        ld b,0
rbs1:   push bc
        call opnr
        pop bc
        ld (hl),a
        inc hl
        inc b
        ld a,b
        cp 0Eh
        jr nz,rbs1
        ld bc,073Fh             ; tones and noise off while the patterns go in
        call opnw

        ld a,0FFh               ; 1
        ld hl,RBRES+0
        call rbpat
        xor a                   ; 2
        ld hl,RBRES+3
        call rbpat

        ld hl,rbsave            ; put the SSG back: the volumes first, register 7 last
        ld b,0
rbs2:   ld a,b
        cp 7
        jr z,rbs3
        ld c,(hl)
        push bc
        push hl
        call opnw
        pop hl
        pop bc
rbs3:   inc hl
        inc b
        ld a,b
        cp 0Eh
        jr nz,rbs2
        ld a,(rbsave+7)
        ld c,a
        ld b,7
        call opnw

        ld bc,407Fh             ; 3: TL of channel 1, operator 1 (silent)
        call opnw
        ld b,40h
        call opnr
        ld (RBRES+6),a
        ld b,0FFh               ; 4
        call opnr
        ld (RBRES+7),a
        ld (rbid),a

        ld a,40h                ; 5: TL of channel 4, operator 1 = 7Fh (silent)
        out (OPA2),a
        call rbdly
        ld a,7Fh
        out (OPD2),a
        call rbdly
        in a,(OPD2)
        ld (RBRES+8),a
        ld a,41h                ; 6: the address alone
        out (OPA2),a
        call rbdly
        in a,(OPD2)
        ld (RBRES+9),a
        ld bc,0B5Ah             ; 7: SSG 0Bh = 5Ah selected on 44h, then an address on 46h
        call opnw
        call rbdly
        ld a,40h
        out (OPA2),a
        call rbdly
        in a,(OPD)
        ld (RBRES+0Ah),a
        ld a,(rbsave+0Bh)       ; envelope period back
        ld c,a
        ld b,0Bh
        call opnw

        ld a,2                  ; the rows
        ld bc,m_rb1
        ld hl,rbx1
        ld de,RBRES+0
        call rbrow3
        ld a,3
        ld bc,m_rb2
        ld hl,rbx1
        ld de,RBRES+3
        call rbrow3
        ld hl,rbx3
        ld de,RBRES+6
        ld a,1
        ld (ganum),a
        ld a,4
        ld bc,m_rb3
        call garown
        ld hl,rbx4a             ; the OPNA's ID
        ld a,(rbid)
        cp 1
        jr z,rbr1
        ld hl,rbx4b             ; the OPN: 0
rbr1:   ld de,RBRES+7
        ld a,1
        ld (ganum),a
        ld a,5
        ld bc,m_rb4
        call garown
        ld a,(rbid)
        cp 1
        jr z,rbr2
        ld a,6                  ; no OPNA: 5-7 can't be run
        ld hl,m_rb5
        call vslab
        ld hl,m_obno
        call print
        jr rbr3
rbr2:   ld a,6
        ld hl,m_rb5
        ld de,RBRES+8
        call rbinfo
        ld a,7
        ld hl,m_rb6
        ld de,RBRES+9
        call rbinfo
        ld a,8
        ld hl,m_rb7
        ld de,RBRES+0Ah
        call rbinfo
rbr3:   ld hl,m_rbref
        ld de,TV+ROW*10+2
        call print

        ld a,0AAh
        ld (RBRES+3Fh),a
        ld hl,m_kfend
        ld de,TV+ROW*14+2
        call print
rbkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,rbpage
        jr rbkey

; --- write A to SSG registers 00h-0Dh (not 07h) and read them back: HL+0 the count that differ, +1 the first one,
;     +2 its value (FFh FFh when none)
rbpat:  ld (rbval),a
        ld (hl),0
        inc hl
        ld (hl),0FFh
        inc hl
        ld (hl),0FFh
        dec hl
        dec hl
        ld b,0
rbp1:   ld a,b
        cp 7
        jr z,rbp3
        ld a,(rbval)
        ld c,a
        push hl
        push bc
        call opnw
        pop bc
        push bc
        call opnr
        pop bc
        pop hl
        ld c,a
        ld a,(rbval)
        cp c
        jr z,rbp3
        inc (hl)                ; differs
        inc hl
        ld a,(hl)
        inc a
        jr nz,rbp2              ; not the first
        ld (hl),b
        inc hl
        ld (hl),c
        dec hl
rbp2:   dec hl
rbp3:   inc b
        ld a,b
        cp 0Eh
        jr nz,rbp1
        ret

; --- a row of three bytes: A = row, BC = the label, HL = expected, DE = found
rbrow3: push af
        ld a,3
        ld (ganum),a
        pop af
        jp garown

; --- an information row: A = row, HL = the label, DE = the byte
rbinfo: push de
        call vslab
        pop hl
        ld a,(hl)
        call hex2
        ld hl,m_tcinfo
        jp print

rbdly:  ld b,15                 ; about 200 T-states
rbd1:   djnz rbd1
        ret

rbval:  db 0
rbid:   db 0
rbsave: ds 14
rbx1:   db 0, 0FFh, 0FFh        ; none differ
rbx3:   db 0
rbx4a:  db 1
rbx4b:  db 0

m_rbtitle: db "M88-Custom test disk - OPN register reads", 0
m_rb1:  db "1 SSG 0-D = FF: n r v", 0
m_rb2:  db "2 SSG 0-D = 00: n r v", 0
m_rb3:  db "3 FM 40h = 7Fh on 45h", 0
m_rb4:  db "4 FFh (ID) on 45h", 0
m_rb5:  db "5 47h after 40h = 7Fh", 0
m_rb6:  db "6 47h after addr 41h", 0
m_rb7:  db "7 45h, 0Bh, after 46h", 0
m_rbref: db "Reference: ymfm (MAME). 5-7: ymfm 00; M88 and ePC-8801MA: 7F, 41, 5A", 0
