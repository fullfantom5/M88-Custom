; ---------------------------------------------------------------------------
;  Page O: CPU instructions 2
;  What page C leaves out, with page C's runner (grun: every value of A, the F and B lists, a CRC-16 of
;  A F B H L after each case) and the same reference: a Z80 core that passes zexall (cpu2exp.asm).
;  The I/O instructions use port 70h (the text window), which reads back what was written to it.
;    1 IN r,(C), IN F,(C)            5 DD CB with a register (the result also goes to it)
;    2 INI IND INIR INDR             6 undocumented ED codes, NEG mirrors, DD/FD on other instructions
;    3 OUTI OUTD OTIR OTDR, OUT (C),0 7 R with prefixed instructions
;    4 BIT n,(IX+d)/(IY+d): bits 3 and 5 (the address's high byte)
;    8 BIT n,(HL): bits 3 and 5 come from MEMPTR, the address the CPU worked out last (information)
;  Then interrupts (IM 2, the VRTC on level 1, waiting with DI before each):
;    9 EI DI / EI NOP DI / EI EI DI: taken 0, 1, 0 (none right after EI)
;   10 EI HALT: taken once, and the code after HALT runs
;   11 P/V of LD A,I: DI 0; right after EI 1 (EI sets IFF2 at once); EI NOP 1
;   12 LDIR of 7936 bytes with the VRTC on: taken at least once, the copy and BC DE HL right
;   13 IM 1: the interrupt goes to 0038h (RAM here)
;    RES3+40h-4Fh  the 8 CRCs; +50h-52h 9; +53h-54h 10; +55h-57h 11; +58h taken, +59h bytes wrong,
;    +5Ah registers wrong (0) in 12; +5Bh 13; +7Eh runs, +7Fh AAh at the end
; ---------------------------------------------------------------------------

ORES    equ RES3+40h
ONGRP   equ 8               ; the last is information
OSRC    equ 0100h               ; 11: 0100h-1FFFh copied to 2100h-3FFFh (RAM here)
OLEN    equ 1F00h

o2page: di
        ld sp,0C000h
        ld hl,ORES+3Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,ORES
        ld b,62
o2clr:  ld (hl),0FFh
        inc hl
        djnz o2clr
        xor a
        out (0E6h),a
        ld hl,ivtab             ; page A's handlers
        ld de,IVEC
        ld bc,16
        ldir
        ld a,IVEC/256
        ld i,a
        im 2
        call cls
        ld hl,m_o2title
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(ORES+3Eh)
        call hex2
        ld hl,o2grp             ; the groups' names
        ld c,2
o2n1:   ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld a,d
        or e
        jr z,o2n2
        push hl
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        ld a,c
        push bc
        ld b,2
        call rowcol
        call print
        pop bc
        pop hl
        inc hl
        inc hl
        inc c
        jr o2n1
o2n2:   ld hl,m_cpwait
        ld de,TV+ROW*17+2
        call print

        call o2run

        ld de,TV+ROW*17+2
        call clrfield
        ld hl,ORES              ; each CRC against the expected one
        ld (crp),hl
        ld hl,o2exp
        ld (cep),hl
        ld c,2
o2s1:   ld a,c
        ld b,32
        call rowcol
        ld hl,(crp)
        call o2w
        push hl
        ld hl,m_cpexp
        inc de
        call print
        ld hl,(cep)
        call o2w
        pop de                  ; found
        or a
        sbc hl,de
        push af
        ld hl,(crp)
        inc hl
        inc hl
        ld (crp),hl
        ld hl,(cep)
        inc hl
        inc hl
        ld (cep),hl
        pop af                  ; Z: as expected
        push af
        ld a,c
        cp ONGRP+1              ; the last row: information
        jr z,o2s2
        pop af
        push bc
        ld a,c
        call qok
        pop bc
        jr o2s3
o2s2:   push bc
        ld b,70
        call rowcol
        pop bc
        pop af
        ld hl,m_o2as
        jr z,o2s2b
        ld hl,m_o2not
o2s2b:  call print
o2s3:   inc c
        ld a,c
        cp ONGRP+2
        jr nz,o2s1

        ; 9: none taken right after EI
        ld a,11
        ld hl,m_o8
        call qlabel
        push de
        call o2pend
        ei
        di
        ld a,(ilogn)
        ld (ORES+10h),a
        call o2pend
        ei
        nop
        di
        ld a,(ilogn)
        ld (ORES+11h),a
        call o2pend
        ei
        ei
        di
        ld a,(ilogn)
        ld (ORES+12h),a
        call ioff
        pop de
        ld hl,ORES+10h
        ld bc,o2e8
        ld a,11
        call o2chk

        ; 10: EI HALT
        ld a,12
        ld hl,m_o9
        call qlabel
        push de
        call o2pend
        xor a
        ld (o2hm),a
        ei
        halt
        ld a,1
        ld (o2hm),a
        di
        ld a,(ilogn)
        ld (ORES+13h),a
        ld a,(o2hm)
        ld (ORES+14h),a
        call ioff
        pop de
        ld hl,ORES+13h
        ld bc,o2e9
        ld a,12
        call o2chk2

        ; 11: P/V of LD A,I
        ld a,13
        ld hl,m_o10
        call qlabel
        push de
        di
        db 0EDh, 57h            ; LD A,I
        call o2pv
        ld (ORES+15h),a
        ei
        db 0EDh, 57h            ; LD A,I
        di
        call o2pv
        ld (ORES+16h),a
        ei
        nop
        db 0EDh, 57h            ; LD A,I
        di
        call o2pv
        ld (ORES+17h),a
        pop de
        ld hl,ORES+15h
        ld bc,o2e10
        ld a,13
        call o2chk

        ; 12: LDIR with interrupts
        ld a,14
        ld hl,m_o11
        call qlabel
        push de
        ld hl,OSRC              ; the source: a pattern, the destination cleared
        ld bc,OLEN
o11a:   ld a,l
        xor h
        add a,c
        ld (hl),a
        ld de,OLEN+0100h
        add hl,de
        ld (hl),0
        sbc hl,de
        inc hl
        dec bc
        ld a,b
        or c
        jr nz,o11a
        call izero
        ld a,2
        ld b,8
        call ion
        ld hl,OSRC
        ld de,OSRC+OLEN+0100h
        ld bc,OLEN
        ei
        ldir
        di
        ld (o2hl),hl
        ld (o2de),de
        ld (o2bc),bc
        call ioff
        ld a,(icnt+2)
        ld (ORES+18h),a
        ld hl,(o2bc)            ; BC 0, HL 2000h, DE 4000h
        ld a,h
        or l
        jr nz,o11r
        ld hl,(o2hl)
        ld de,OSRC+OLEN
        or a
        sbc hl,de
        jr nz,o11r
        ld hl,(o2de)
        ld de,OSRC+OLEN+OLEN+0100h
        or a
        sbc hl,de
o11r:   ld a,0
        jr z,o11s
        dec a
o11s:   ld (ORES+1Ah),a
        ld hl,OSRC              ; compare the copy
        ld de,OSRC+OLEN+0100h
        ld bc,OLEN
        xor a
        ld (o2wr),a
        ld (o2wr+1),a
o11b:   ld a,(de)
        cp (hl)
        jr z,o11c
        push hl
        ld hl,(o2wr)
        inc hl
        ld (o2wr),hl
        pop hl
o11c:   inc hl
        inc de
        dec bc
        ld a,b
        or c
        jr nz,o11b
        ld hl,(o2wr)
        ld a,h
        or a
        ld a,l
        jr z,o11d
        ld a,0FFh
o11d:   ld (ORES+19h),a
        pop de
        ld a,(ORES+18h)
        call idec
        ld hl,m_o11t
        call print
        ld a,(ORES+19h)
        call idec
        ld hl,m_o11w
        call print
        ld a,(ORES+1Ah)
        call hex2
        ld a,(ORES+18h)
        or a
        jr z,o11f               ; none taken: wrong
        ld a,(ORES+19h)
        ld hl,ORES+1Ah
        or (hl)                 ; Z: the copy and the registers right
        jr o11g
o11f:   or 1
o11g:   ld a,14
        call qok

        ; 13: IM 1
        ld a,15
        ld hl,m_o12
        call qlabel
        push de
        ld a,0C3h               ; JP iv1 at 0038h
        ld (0038h),a
        ld hl,iv1
        ld (0039h),hl
        call o2pend
        im 1
        ei
        nop
        di
        im 2
        ld a,(ilogn)
        ld (ORES+1Bh),a
        call ioff
        pop de
        ld hl,ORES+1Bh
        ld bc,o2e12
        ld a,15
        call o2chk1

        ld a,0AAh
        ld (ORES+3Fh),a
        ld hl,m_o2end
        ld de,TV+ROW*17+2
        call print
o2key:  call getkey
        cp ' '
        jp z,o2page
        cp 1Bh
        jp z,tmexit
        jr o2key

; --- the word at HL as 4 hex digits at DE; HL = the word
o2w:    ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        ld a,h
        call hex2
        ld a,l
        jp hex2

; --- A = P/V of the flags (04h or 00h)
o2pv:   push af
        pop hl
        ld a,l
        and 04h
        ret

; --- the 3 (o2chk), 2 (o2chk2) or 1 (o2chk1) bytes at HL shown at DE against those at BC; OK or WRONG on row A
o2chk:  push af
        ld a,3
        jr o2c0
o2chk2: push af
        ld a,2
        jr o2c0
o2chk1: push af
        ld a,1
o2c0:   ld (o2n),a
        ld (o2ep),bc
        push hl
        ld b,a
        call qhex
        ld hl,m_o2ex
        call print
        ld hl,(o2ep)
        ld a,(o2n)
        ld b,a
        call qhex
        dec de
        ld a,')'
        ld (de),a
        pop hl
        ld de,(o2ep)
        ld a,(o2n)
        ld b,a
        call qcmp               ; Z: as expected
        pop bc                  ; B = the row
        ld a,b
        jp qok

; --- wait for a VRTC request with DI: the VRTC on, E4h = 8, the counts cleared
o2pend: call izero
        di
        ld a,2
        ld b,8
        call ion
o2p1:   in a,(40h)
        and 20h
        jr nz,o2p1
o2p2:   in a,(40h)
        and 20h
        jr z,o2p2
        ld b,0
o2p3:   djnz o2p3               ; 0.8 ms into the retrace: the request is there
        ret

; --- every group, the CRCs to ORES; a '>' marks the group running (also run by the reference harness)
o2run:  call mkcrc
        in a,(70h)
        ld (o2p70),a
        ld hl,0BA00h            ; BA00h-BBFFh: a pattern for the OUT group
        ld bc,0200h
o2f:    ld a,l
        xor 5Ah
        add a,h
        ld (hl),a
        inc hl
        dec bc
        ld a,b
        or c
        jr nz,o2f
        ld hl,o2grp
        ld (cgp),hl
        ld hl,ORES
        ld (crp),hl
        ld a,2
        ld (crow),a
o2r1:   ld hl,(cgp)
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        inc hl
        inc hl
        ld (cgp),hl
        ld a,d
        or e
        jr z,o2r2
        push de
        ld a,(crow)
        ld b,0
        call rowcol
        ld a,'>'
        ld (de),a
        pop hl
        db 0DDh, 21h, 80h, 0BAh  ; LD IX,BA80h
        db 0FDh, 21h, 00h, 40h   ; LD IY,4000h
        call grun
        ld a,(crow)
        ld b,0
        call rowcol
        ld a,' '
        ld (de),a
        ld hl,crow
        inc (hl)
        ld de,(crc)
        ld hl,(crp)
        ld (hl),e
        inc hl
        ld (hl),d
        inc hl
        ld (crp),hl
        jr o2r1
o2r2:   ld a,(o2p70)
        out (70h),a
        ret

o2p70:  db 0
o2hm:   db 0
o2n:    db 0
o2ep:   dw 0
o2bc:   dw 0
o2de:   dw 0
o2hl:   dw 0
o2wr:   dw 0
o2e8:   db 0, 1, 0
o2e9:   db 1, 1
o2e10:  db 0, 4, 4
o2e12:  db 1

o2grp:  dw og1, m_og1, og2, m_og2, og3, m_og3, og4, m_og4, og5, m_og5, og6, m_og6, og7, m_og7, og8, m_og8, 0

; Before each case: A = a, F = f, B = b, C = NOT a, H = a, L = b; IX = BA80h, IY = 4000h (set per group; IY is only
; read through: it points at this page)
og1:    db 6, 0Eh, 70h, 0EDh, 61h, 0EDh, 78h        ; LD C,70h; OUT (C),H; IN A,(C)
        dw fl2, bl1
        db 6, 0Eh, 70h, 0EDh, 61h, 0EDh, 70h        ; ... IN F,(C)
        dw fl2, bl1
        db 6, 0Eh, 70h, 0EDh, 61h, 0EDh, 68h        ; ... IN L,(C)
        dw fl2, bl1
        db 0FFh
og2:    db 9, 0Eh, 70h, 0EDh, 61h, 21h, 00h, 0BAh, 0EDh, 0A2h     ; LD C,70h; OUT (C),H; LD HL,BA00h; INI
        dw fl1, bl8
        db 9, 0Eh, 70h, 0EDh, 61h, 21h, 00h, 0BAh, 0EDh, 0AAh     ; ... IND
        dw fl1, bl8
        db 9, 0Eh, 70h, 0EDh, 61h, 21h, 00h, 0BAh, 0EDh, 0B2h     ; ... INIR
        dw fl1, bl8
        db 9, 0Eh, 70h, 0EDh, 61h, 21h, 0FFh, 0BAh, 0EDh, 0BAh    ; LD HL,BAFFh; INDR
        dw fl1, bl8
        db 0FFh
og3:    db 9, 26h, 0BAh, 77h, 0Eh, 70h, 0EDh, 0A3h, 0DBh, 70h     ; LD H,BAh; LD (HL),A; LD C,70h; OUTI; IN A,(70h)
        dw fl1, bl8
        db 9, 26h, 0BAh, 77h, 0Eh, 70h, 0EDh, 0ABh, 0DBh, 70h     ; ... OUTD
        dw fl1, bl8
        db 9, 26h, 0BAh, 77h, 0Eh, 70h, 0EDh, 0B3h, 0DBh, 70h     ; ... OTIR
        dw fl1, bl8
        db 9, 26h, 0BAh, 77h, 0Eh, 70h, 0EDh, 0BBh, 0DBh, 70h     ; ... OTDR
        dw fl1, bl8
        db 6, 0Eh, 70h, 0EDh, 71h, 0DBh, 70h                      ; LD C,70h; OUT (C),0; IN A,(70h)
        dw fl2, bl1
        db 0FFh
og4:    db 7, 0DDh, 77h, 05h, 0DDh, 0CBh, 05h, 46h  ; LD (IX+5),A; BIT 0,(IX+5)
        dw fl2, bl1
        db 7, 0DDh, 77h, 80h, 0DDh, 0CBh, 80h, 7Eh  ; LD (IX-128),A; BIT 7,(IX-128)
        dw fl2, bl1
        db 4, 0FDh, 0CBh, 20h, 5Eh                  ; BIT 3,(IY+32): a byte of this page
        dw fl2, bl1
        db 0FFh
og8:    db 7, 09h, 21h, 80h, 0BAh, 77h, 0CBh, 5Eh   ; ADD HL,BC; LD HL,BA80h; LD (HL),A; BIT 3,(HL)
        dw fl2, bl8
        db 7, 09h, 21h, 80h, 0BAh, 77h, 0CBh, 6Eh   ; ... BIT 5,(HL)
        dw fl2, bl8
        db 0FFh
og5:    db 10, 0DDh, 77h, 05h, 0DDh, 0CBh, 05h, 00h, 0DDh, 6Eh, 05h   ; LD (IX+5),A; RLC (IX+5),B; LD L,(IX+5)
        dw fl1, bl1
        db 10, 0DDh, 77h, 05h, 0DDh, 0CBh, 05h, 0Fh, 0DDh, 6Eh, 05h   ; ... RRC (IX+5),A
        dw fl1, bl1
        db 10, 0DDh, 77h, 05h, 0DDh, 0CBh, 05h, 10h, 0DDh, 6Eh, 05h   ; ... RL (IX+5),B
        dw fl2, bl1
        db 10, 0DDh, 77h, 05h, 0DDh, 0CBh, 05h, 18h, 0DDh, 6Eh, 05h   ; ... RR (IX+5),B
        dw fl2, bl1
        db 10, 0DDh, 77h, 05h, 0DDh, 0CBh, 05h, 24h, 0DDh, 6Eh, 05h   ; ... SLA (IX+5),H
        dw fl1, bl1
        db 10, 0DDh, 77h, 05h, 0DDh, 0CBh, 05h, 2Fh, 0DDh, 6Eh, 05h   ; ... SRA (IX+5),A
        dw fl1, bl1
        db 10, 0DDh, 77h, 05h, 0DDh, 0CBh, 05h, 37h, 0DDh, 6Eh, 05h   ; ... SLL (IX+5),A
        dw fl1, bl1
        db 10, 0DDh, 77h, 05h, 0DDh, 0CBh, 05h, 38h, 0DDh, 6Eh, 05h   ; ... SRL (IX+5),B
        dw fl1, bl1
        db 10, 0DDh, 77h, 05h, 0DDh, 0CBh, 05h, 87h, 0DDh, 6Eh, 05h   ; ... RES 0,(IX+5),A
        dw fl1, bl1
        db 10, 0DDh, 77h, 05h, 0DDh, 0CBh, 05h, 0F8h, 0DDh, 6Eh, 05h  ; ... SET 7,(IX+5),B
        dw fl1, bl1
        db 10, 0DDh, 77h, 7Fh, 0DDh, 0CBh, 7Fh, 44h, 0DDh, 6Eh, 7Fh   ; LD (IX+127),A; BIT 0,(IX+127) (as 46h)
        dw fl2, bl1
        db 0FFh
og6:    db 2, 0EDh, 4Ch         ; NEG mirrors
        dw fl2, bl1
        db 2, 0EDh, 54h
        dw fl2, bl1
        db 2, 0EDh, 5Ch
        dw fl2, bl1
        db 2, 0EDh, 64h
        dw fl2, bl1
        db 2, 0EDh, 6Ch
        dw fl2, bl1
        db 2, 0EDh, 74h
        dw fl2, bl1
        db 2, 0EDh, 7Ch
        dw fl2, bl1
        db 4, 0EDh, 00h, 0EDh, 77h      ; ED codes that do nothing
        dw fl2, bl1
        db 4, 0EDh, 7Fh, 0EDh, 0A4h
        dw fl2, bl1
        db 4, 0EDh, 0BFh, 0EDh, 0FFh
        dw fl2, bl1
        db 2, 0DDh, 04h         ; DD INC B
        dw fl2, bl8
        db 2, 0FDh, 0A8h        ; FD XOR B
        dw fl1, bl8
        db 3, 0DDh, 0FDh, 7Ch   ; DD FD LD A,IYH: the last prefix counts
        dw fl1, bl1
        db 0FFh
og7:    db 10, 0EDh, 4Fh, 0FDh, 23h, 0CBh, 00h, 0EDh, 00h, 0EDh, 5Fh  ; LD R,A; INC IY; RLC B; ED 00; LD A,R
        dw fl2, bl1
        db 8, 0EDh, 4Fh, 0DDh, 0CBh, 05h, 06h, 0EDh, 5Fh              ; LD R,A; RLC (IX+5); LD A,R
        dw fl2, bl1
        db 8, 0EDh, 4Fh, 0DDh, 0DDh, 0FDh, 23h, 0EDh, 5Fh              ; LD R,A; DD DD FD INC IY; LD A,R
        dw fl2, bl1
        db 0FFh

m_og1:  db "1 IN r,(C)  IN F,(C)", 0
m_og2:  db "2 INI IND INIR INDR", 0
m_og3:  db "3 OUTI..OTDR, OUT (C),0", 0
m_og4:  db "4 BIT (IX+d) (IY+d): bits 3 5", 0
m_og5:  db "5 DD CB with a register", 0
m_og6:  db "6 ED codes, NEG, DD/FD alone", 0
m_og7:  db "7 R with prefixes", 0
m_og8:  db "8 BIT (HL): bits 3 5 (MEMPTR)", 0
m_o8:   db "9 EI DI, EI NOP DI, EI EI DI", 0
m_o9:   db "10 EI HALT: taken, went on", 0
m_o10:  db "11 LD A,I P/V: DI, EI, EI NOP", 0
m_o11:  db "12 LDIR with interrupts", 0
m_o12:  db "13 IM 1 (0038h)", 0
m_o11t: db " taken, ", 0
m_o11w: db " wrong, regs ", 0
m_o2ex: db "(expect ", 0
m_o2as: db "as Z80", 0
m_o2not: db "differs", 0
m_o2title: db "M88-Custom test disk - CPU instructions 2", 0
m_o2end: db "Done. Results at E540h.   SPACE: run again   ESC: menu", 0

        include "cpu2exp.asm"
