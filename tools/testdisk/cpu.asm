; ---------------------------------------------------------------------------
;  Page C: the CPU's instructions
;  Groups of instructions run over every value of A, a spread of operands (B) and the flags before (F);
;  after each one A, F, B, H and L go into a CRC-16 (CCITT). Before each: A = a, F = f, B = b, C = NOT a,
;  H = a, L = b. Each group's CRC is compared with the one a Z80 core that passes zexall gives for the same
;  code (cpuexp.asm). The flags include the undocumented bits 3 and 5.
;  The last group, SCF and CCF, is information: bits 3 and 5 after them differ between makers (the PC-8801's
;  NEC uPD780 among them) and the expected value is a Zilog Z80's.
;    IRES+40h-59h  the 13 CRCs (2 bytes each); +5Fh AAh when the run has finished
; ---------------------------------------------------------------------------

CRES    equ IRES+40h
CRCT    equ 0B800h              ; the CRC table: high bytes at B800h, low bytes at B900h (scratch RAM, shared with other pages)
BLK     equ 0BA00h              ; memory for RLD/RRD and the block instructions (fixed, as H and L go in the CRC)
NGRP    equ 13

cppage: di
        ld sp,0C000h
        ld hl,RES+0Fh
        inc (hl)
        ld hl,CRES
        ld b,32
cpclr:  ld (hl),0FFh
        inc hl
        djnz cpclr
        call cls
        ld hl,m_cptitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RES+0Fh)
        call hex2
        ld hl,cgroups           ; the groups' names
        ld c,2
cpn1:   ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld a,d
        or e
        jr z,cpn2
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
        jr cpn1
cpn2:   ld hl,m_cpwait
        ld de,TV+ROW*16+2
        call print

        call cpurun

        ld de,TV+ROW*16+2
        call clrfield
        ld hl,CRES              ; show each CRC against the expected one
        ld (crp),hl
        ld hl,cpuexp
        ld (cep),hl
        ld c,2
cps1:   ld a,c
        ld b,32
        call rowcol
        ld hl,(crp)
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        push hl
        ld a,h
        call hex2
        ld a,l
        call hex2
        ld hl,m_cpexp
        inc de
        call print
        ld hl,(cep)
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        push hl
        ld a,h
        call hex2
        ld a,l
        call hex2
        pop de                  ; expected
        pop hl                  ; found
        or a
        sbc hl,de
        push af                 ; Z: as expected
        ld hl,(crp)
        inc hl
        inc hl
        ld (crp),hl
        ld hl,(cep)
        inc hl
        inc hl
        ld (cep),hl
        ld a,c
        cp NGRP+1               ; the last row: information
        jr z,cps2
        pop af
        push bc
        ld a,c
        call qok
        pop bc
        jr cps3
cps2:   push bc
        ld a,c
        ld b,70
        call rowcol
        pop bc
        pop af
        ld hl,m_cpzil
        jr z,cps2b
        ld hl,m_cpnot
cps2b:  call print
cps3:   inc c
        ld a,c
        cp NGRP+2
        jr nz,cps1

        ld a,0AAh
        ld (CRES+1Fh),a
        ld hl,m_cpend
        ld de,TV+ROW*16+2
        call print
cpkey:  call getkey
        cp ' '
        jp z,cppage
        cp 1Bh
        jp z,menu
        jr cpkey

; --- every group in turn, the CRCs to CRES; a '>' marks the group running (also run by the reference harness)
cpurun: call mkcrc
        ld hl,cgroups
        ld (cgp),hl
        ld hl,CRES
        ld (crp),hl
        ld a,2
        ld (crow),a
cr1:    ld hl,(cgp)
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        inc hl
        inc hl
        ld (cgp),hl
        ld a,d
        or e
        ret z
        push de
        ld a,(crow)
        ld b,0
        call rowcol
        ld a,'>'
        ld (de),a
        pop hl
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
        jr cr1

; --- the CRC-16 (CCITT, 1021h) table
mkcrc:  ld c,0
mk1:    ld h,c
        ld l,0
        ld b,8
mk2:    add hl,hl
        jr nc,mk3
        ld a,h
        xor 10h
        ld h,a
        ld a,l
        xor 21h
        ld l,a
mk3:    djnz mk2
        ld d,CRCT/256
        ld e,c
        ld a,h
        ld (de),a
        inc d
        ld a,l
        ld (de),a
        inc c
        jr nz,mk1
        ret

; --- A into the CRC
crcb:   ld hl,(crc)
        xor h
        ld e,a
        ld d,CRCT/256
        ld a,(de)
        xor l
        ld h,a
        inc d
        ld a,(de)
        ld l,a
        ld (crc),hl
        ret

; --- run the entries of the group at HL (until FFh): n, n bytes of code, the F list, the B list
grun:   ld (gptr),hl
        ld hl,0FFFFh
        ld (crc),hl
gr1:    ld hl,(gptr)
        ld a,(hl)
        cp 0FFh
        ret z
        ld c,a
        ld b,0
        inc hl
        ld de,tcode
        ld a,12
        sub c
        ldir                    ; (BC is 0 after it)
        ld b,a
        xor a
gr1p:   ld (de),a               ; NOPs after it
        inc de
        djnz gr1p
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld (flist),de
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld (blist),de
        ld (gptr),hl
        xor a
        ld (ta),a
gl1:    ld hl,(flist)
        ld a,(hl)
        ld (fcnt),a
        inc hl
        ld (fp),hl
gl2:    ld hl,(blist)
        ld a,(hl)
        ld (bcnt),a
        inc hl
        ld (bp),hl
gl3:    ld hl,(fp)
        ld e,(hl)               ; F
        ld hl,(bp)
        ld b,(hl)               ; B
        ld a,(ta)
        ld d,a                  ; A
        cpl
        ld c,a
        push de
        ld h,d
        ld l,b
        pop af
tcode:  ds 12, 0
        push af
        ld (rhl),hl
        ld a,b
        ld (rb),a
        pop hl
        ld (raf),hl             ; H = A, L = F
        ld a,(raf+1)
        call crcb
        ld a,(raf)
        call crcb
        ld a,(rb)
        call crcb
        ld a,(rhl+1)
        call crcb
        ld a,(rhl)
        call crcb
        ld hl,(bp)
        inc hl
        ld (bp),hl
        ld hl,bcnt
        dec (hl)
        jp nz,gl3
        ld hl,(fp)
        inc hl
        ld (fp),hl
        ld hl,fcnt
        dec (hl)
        jp nz,gl2
        ld hl,ta
        inc (hl)
        jp nz,gl1
        jp gr1

ta:     db 0
fcnt:   db 0
bcnt:   db 0
rb:     db 0
crow:   db 0
fp:     dw 0
bp:     dw 0
flist:  dw 0
blist:  dw 0
gptr:   dw 0
crc:    dw 0
rhl:    dw 0
raf:    dw 0
cgp:    dw 0
crp:    dw 0
cep:    dw 0

fl1:    db 1, 00h
fl2:    db 2, 00h, 0FFh
fl8:    db 8, 00h, 01h, 02h, 03h, 10h, 11h, 12h, 13h      ; C, N, H
bl1:    db 1, 00h
bl8:    db 8, 00h, 01h, 0Fh, 10h, 7Fh, 80h, 0F0h, 0FFh

cgroups: dw cg1, m_cg1, cg2, m_cg2, cg3, m_cg3, cg4, m_cg4, cg5, m_cg5, cg6, m_cg6, cg7, m_cg7
        dw cg8, m_cg8, cg9, m_cg9, cg10, m_cg10, cg11, m_cg11, cg12, m_cg12, cg13, m_cg13, 0

cg1:    db 1, 80h               ; ADD A,B
        dw fl1, bl8
        db 1, 88h               ; ADC A,B
        dw fl2, bl8
        db 1, 90h               ; SUB B
        dw fl1, bl8
        db 1, 98h               ; SBC A,B
        dw fl2, bl8
        db 1, 0B8h              ; CP B
        dw fl1, bl8
        db 0FFh
cg2:    db 1, 0A0h              ; AND B
        dw fl1, bl8
        db 1, 0A8h              ; XOR B
        dw fl1, bl8
        db 1, 0B0h              ; OR B
        dw fl1, bl8
        db 0FFh
cg3:    db 1, 3Ch               ; INC A
        dw fl2, bl1
        db 1, 3Dh               ; DEC A
        dw fl2, bl1
        db 0FFh
cg4:    db 1, 27h               ; DAA
        dw fl8, bl1
        db 2, 80h, 27h          ; ADD A,B; DAA
        dw fl1, bl8
        db 2, 90h, 27h          ; SUB B; DAA
        dw fl1, bl8
        db 0FFh
cg5:    db 1, 2Fh               ; CPL
        dw fl2, bl1
        db 2, 0EDh, 44h         ; NEG
        dw fl2, bl1
        db 1, 07h               ; RLCA
        dw fl2, bl1
        db 1, 0Fh               ; RRCA
        dw fl2, bl1
        db 1, 17h               ; RLA
        dw fl2, bl1
        db 1, 1Fh               ; RRA
        dw fl2, bl1
        db 0FFh
cg6:    db 2, 0CBh, 07h         ; RLC A
        dw fl1, bl1
        db 2, 0CBh, 0Fh         ; RRC A
        dw fl1, bl1
        db 2, 0CBh, 17h         ; RL A
        dw fl2, bl1
        db 2, 0CBh, 1Fh         ; RR A
        dw fl2, bl1
        db 2, 0CBh, 27h         ; SLA A
        dw fl1, bl1
        db 2, 0CBh, 2Fh         ; SRA A
        dw fl1, bl1
        db 2, 0CBh, 37h         ; SLL A (undocumented)
        dw fl1, bl1
        db 2, 0CBh, 3Fh         ; SRL A
        dw fl1, bl1
        db 0FFh
cg7:    db 2, 0CBh, 47h         ; BIT 0,A
        dw fl2, bl1
        db 2, 0CBh, 5Fh         ; BIT 3,A
        dw fl2, bl1
        db 2, 0CBh, 6Fh         ; BIT 5,A
        dw fl2, bl1
        db 2, 0CBh, 7Fh         ; BIT 7,A
        dw fl2, bl1
        db 2, 0CBh, 0C7h        ; SET 0,A
        dw fl1, bl1
        db 2, 0CBh, 0BFh        ; RES 7,A
        dw fl1, bl1
        db 0FFh
cg8:    db 1, 09h               ; ADD HL,BC
        dw fl2, bl8
        db 2, 0EDh, 4Ah         ; ADC HL,BC
        dw fl2, bl8
        db 2, 0EDh, 42h         ; SBC HL,BC
        dw fl2, bl8
        db 0FFh
cg9:    db 7, 21h, 00h, 0BAh, 70h, 0EDh, 6Fh, 46h          ; LD HL,BLK; LD (HL),B; RLD; LD B,(HL)
        dw fl2, bl8
        db 7, 21h, 00h, 0BAh, 70h, 0EDh, 67h, 46h          ; ... RRD
        dw fl2, bl8
        db 0FFh
cg10:   db 9, 21h, 00h, 0BAh, 70h, 11h, 10h, 0BAh, 0EDh, 0A0h       ; LD HL,BLK; LD (HL),B; LD DE,BLK+10h; LDI
        dw fl2, bl8
        db 9, 21h, 00h, 0BAh, 70h, 11h, 10h, 0BAh, 0EDh, 0A8h       ; ... LDD
        dw fl2, bl8
        db 6, 21h, 00h, 0BAh, 70h, 0EDh, 0A1h                ; LD HL,BLK; LD (HL),B; CPI
        dw fl2, bl8
        db 6, 21h, 00h, 0BAh, 70h, 0EDh, 0A9h                ; ... CPD
        dw fl2, bl8
        db 0FFh
cg11:   db 4, 0DDh, 60h, 0DDh, 84h                  ; LD IXH,B; ADD A,IXH (undocumented)
        dw fl1, bl8
        db 4, 0DDh, 68h, 0DDh, 9Dh                  ; LD IXL,B; SBC A,IXL
        dw fl2, bl8
        db 6, 0DDh, 60h, 0DDh, 24h, 0DDh, 7Ch       ; LD IXH,B; INC IXH; LD A,IXH
        dw fl2, bl8
        db 0FFh
cg12:   db 6, 0EDh, 4Fh, 00h, 00h, 0EDh, 5Fh        ; LD R,A; NOP; NOP; LD A,R
        dw fl2, bl1
        db 4, 0EDh, 47h, 0EDh, 57h                  ; LD I,A; LD A,I
        dw fl2, bl1
        db 0FFh
cg13:   db 1, 37h               ; SCF
        dw fl2, bl1
        db 1, 3Fh               ; CCF
        dw fl2, bl1
        db 2, 0A7h, 37h         ; AND A; SCF
        dw fl2, bl1
        db 2, 0A7h, 3Fh         ; AND A; CCF
        dw fl2, bl1
        db 0FFh

m_cg1:  db "1 ADD ADC SUB SBC CP", 0
m_cg2:  db "2 AND XOR OR", 0
m_cg3:  db "3 INC DEC", 0
m_cg4:  db "4 DAA", 0
m_cg5:  db "5 CPL NEG RLCA RRCA RLA RRA", 0
m_cg6:  db "6 CB rotates, shifts, SLL", 0
m_cg7:  db "7 BIT SET RES", 0
m_cg8:  db "8 ADD ADC SBC HL,BC", 0
m_cg9:  db "9 RLD RRD", 0
m_cg10: db "10 LDI LDD CPI CPD", 0
m_cg11: db "11 IXH IXL", 0
m_cg12: db "12 LD A,R  LD A,I", 0
m_cg13: db "13 SCF CCF bits 3, 5", 0
m_cptitle: db "M88-Custom test disk - CPU instructions", 0
m_cpwait: db "Running (about 20 s at 4 MHz)...", 0
m_cpexp: db "expect ", 0
m_cpzil: db "as Zilog", 0
m_cpnot: db "not Zilog", 0
m_cpend: db "Done. Results at E340h.   SPACE: run again   ESC: menu", 0

        include "cpuexp.asm"
