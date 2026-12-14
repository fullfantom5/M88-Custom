; ---------------------------------------------------------------------------
;  Page G: instruction timing
;  The T-states of 34 instructions (or short groups), measured inside the machine against the sound
;  chip's timer B and compared with Zilog's figures. Each is copied twice into a loop at 7000h:
;      2 x the instruction, INC IY, EX AF,AF', IN A,(44h), AND 2, JP NZ,out, EX AF,AF', JP loop
;  (56 T besides the instructions), which runs for one period of timer B (73.9 ms). The NOPs' loop
;  (4 T each) gives the length of the period in T, so the results don't depend on the CPU clock.
;  The loop sees the flag only once a turn, so the last turn is counted as half:
;      T = ((2 x NOP turns - 1) x (2 x 4 + 56) / (2 x turns - 1) - 56) / 2
;  Short turns keep that to a few hundredths of a T.
;  At 8 MHz (port 6Eh bit 7 = 0) memory waits make the NOPs longer than 4 T and the instructions differ
;  in how many accesses they make, so the figures there are only information (no OK or OFF).
;  The page runs from RAM under the BASIC ROM (track 5 at 6000h, port 31h bit 1 on), entered and left
;  through TMSTUB and TMEXIT in the main program. Registers on entry to each loop: HL = 7E00h,
;  DE = 7E40h, BC = 005Fh, IX = 7E00h, A = 0; 7E00h-7EFFh is cleared before each.
;    IRES+C0h  each one's measured T less Zilog's, in tenths (signed, clamped); +E2h how many are off by
;              more than 0.2 T; +EEh runs; +EFh AAh when the run has finished
; ---------------------------------------------------------------------------

GRES2   equ IRES+0C0h
TLOOP   equ 7000h
TSCR    equ 7E00h
TK      equ 2
TP      equ 56

tmpage: di
        ld sp,0C000h
        ld hl,GRES2+2Eh         ; runs (main zeroes it)
        inc (hl)
        ld hl,GRES2
        ld b,46
tmclr:  ld (hl),0FFh
        inc hl
        djnz tmclr
        call cls
        ld hl,m_tmtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(GRES2+2Eh)
        call hex2
        in a,(6Eh)              ; bit 7 = 0: 8 MHz (the SR has no port 6Eh: FFh)
        and 80h
        ld (tm4m),a
        ld hl,m_tmhead
        jr nz,tm0
        ld hl,m_tm8m
tm0:    ld de,TV+ROW*1+2
        call print
        in a,(OPA)
        cp 0FFh
        jr nz,tm1
        ld hl,w_none
        ld de,TV+ROW*2+2
        call print
        jp tmdone
tm1:    ld bc,2600h             ; timer B: NB = 0, 73.86 ms
        call opnw
        ld bc,2700h + TB_REG
        call opnw
        xor a
        ld (tmbad),a
        ld (tmn),a
        ld hl,tmtab
tm2:    ld (tmptr),hl
        ld a,(hl)
        or a
        jp z,tmend
        call tmmeas             ; HL = turns
        add hl,hl               ; the last turn ends somewhere in the period: count it as half,
        dec hl                  ; in halves: 2 x turns - 1
        ld a,(tmn)
        or a
        jr nz,tm3
        ld (tmref),hl           ; the NOPs: the period (in half turns)
tm3:    ld b,h
        ld c,l
        ld de,(tmref)
        push bc
        ld bc,(TK*4+TP)*10
        call vmul               ; DEHL = NOP half turns x the NOP loop's T x 10
        pop bc
        call vdiv               ; HL = the loop's T x 10 (half turns over half turns)
        ld bc,-TP*10
        add hl,bc
        ld bc,TK/2
        add hl,bc               ; rounded
        ld b,1                  ; / 2
tm4:    srl h
        rr l
        djnz tm4
        ld (tmt),hl             ; T x 10
        ; the entry: length, code, Zilog's T, the name
        ld hl,(tmptr)
        ld c,(hl)
        ld b,0
        inc hl
        add hl,bc
        ld a,(hl)
        ld (tmexp),a
        inc hl
        ld (tmname),hl
tm6:    ld a,(hl)
        inc hl
        or a
        jr nz,tm6
        ld (tmnext),hl
        ; where: rows 2-18, the left half then the right
        ld a,(tmn)
        ld b,2
        cp 17
        jr c,tm5
        sub 17
        ld b,42
tm5:    add a,2
        ld (tmrow),a
        ld a,b
        ld (tmcol),a
        ld c,0
        call tmat
        ld hl,(tmname)
        call print
        ld c,16                 ; the measured T, to a tenth
        call tmat
        push de
        ld hl,(tmt)
        ld de,0
        ld bc,10
        call vdiv               ; HL = whole T, BC = tenths
        pop de
        push bc
        call decw
        ld a,'.'
        ld (de),a
        inc de
        pop bc
        ld a,c
        add a,'0'
        ld (de),a
        ld c,23                 ; Zilog's
        call tmat
        ld a,(tmexp)
        ld l,a
        ld h,0
        call decw
        ; measured - Zilog's, in tenths, clamped to a signed byte
        ld a,(tmexp)
        ld l,a
        ld h,0
        add hl,hl
        ld b,h
        ld c,l
        add hl,hl
        add hl,hl
        add hl,bc               ; x 10
        ex de,hl
        ld hl,(tmt)
        or a
        sbc hl,de
        ld a,h
        or a
        jr z,tmcp
        inc a
        jr z,tmcn
        bit 7,h
        ld a,7Fh
        jr z,tmcs
        ld a,80h
        jr tmcs
tmcp:   ld a,l
        cp 80h
        jr c,tmcs
        ld a,7Fh
        jr tmcs
tmcn:   ld a,l
        cp 80h
        jr nc,tmcs
        ld a,80h
tmcs:   ld e,a
        ld a,(tmn)
        ld c,a
        ld b,0
        ld hl,GRES2
        add hl,bc
        ld (hl),e
        ld a,e
        ld (tmdif),a
        ld a,(tm4m)
        or a
        jr z,tm10               ; 8 MHz: information only
        ld c,28                 ; within 0.2 T?
        call tmat
        ld a,(tmdif)
        add a,2
        cp 5
        ld hl,w_ok
        jr c,tm9
        ld hl,tmbad
        inc (hl)
        ld hl,m_tmoff
tm9:    call print
tm10:   ld hl,tmn
        inc (hl)
        ld hl,(tmnext)
        jp tm2

tmend:  ld bc,2730h             ; timer B off, flags reset
        call opnw
        ld a,(tmbad)
        ld (GRES2+22h),a
tmdone: ld a,0AAh
        ld (GRES2+2Fh),a
tmkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,tmpage
        jr tmkey

; --- the entry at TMPTR (len, code) measured: HL = turns in one period of timer B
tmmeas: ld hl,TSCR              ; the scratch cleared
        ld de,TSCR+1
        ld bc,255
        ld (hl),0
        ldir
        ld hl,(tmptr)
        ld a,(hl)
        inc hl
        ld (tmcode),hl
        ld de,TLOOP
        ld b,TK
tmm1:   push bc
        ld hl,(tmcode)
        ld c,a
        ld b,0
        push af
        ldir
        pop af
        pop bc
        djnz tmm1
        ld hl,tmtail
        ld bc,tmtend-tmtail
        ldir
        ld (tmsp),sp
        call tbwait             ; from an overflow
        db 0FDh, 21h, 0, 0      ; LD IY,0
        db 0DDh, 21h            ; LD IX,TSCR
        dw TSCR
        ld hl,TSCR
        ld de,TSCR+40h
        ld bc,005Fh
        xor a
        jp TLOOP
tmout:  ld sp,(tmsp)
        db 0FDh, 0E5h           ; PUSH IY
        pop hl
        push hl
        ld bc,2700h + TB_REG    ; flag reset
        call opnw
        pop hl
        ret

; the end of the loop (copied after the instructions)
tmtail: db 0FDh, 23h            ; INC IY        10
        ex af,af'               ;               4
        in a,(OPA)              ;               11
        and 2                   ;               7
        jp nz,tmout             ;               10
        ex af,af'               ;               4
        jp TLOOP                ;               10
tmtend:

tmret:  ret                     ; for CALL nn

; --- DE = the screen at row TMROW, column TMCOL + C
tmat:   push hl
        ld a,(tmcol)
        add a,c
        ld b,a
        ld a,(tmrow)
        call rowcol
        pop hl
        ret

tmn:    db 0
tm4m:   db 0
tmdif:  db 0
tmbad:  db 0
tmexp:  db 0
tmptr:  dw 0
tmnext: dw 0
tmcode: dw 0
tmref:  dw 0
tmt:    dw 0
tmname: dw 0
tmrow:  db 0
tmcol:  db 0
tmsp:   dw 0

; each: the code's length, the code, Zilog's T, the name
tmtab:  db 1, 00h, 4, "NOP", 0
        db 2, 06h, 00h, 7, "LD B,n", 0
        db 1, 7Eh, 7, "LD A,(HL)", 0
        db 1, 77h, 7, "LD (HL),A", 0
        db 3, 3Ah, 10h, 7Eh, 13, "LD A,(nn)", 0
        db 1, 23h, 6, "INC HL", 0
        db 1, 09h, 11, "ADD HL,BC", 0
        db 2, 0C5h, 0C1h, 21, "PUSH/POP BC", 0
        db 1, 0E3h, 19, "EX (SP),HL", 0
        db 2, 18h, 00h, 12, "JR e", 0
        db 4, 06h, 02h, 10h, 0FEh, 28, "LD B,2/DJNZ", 0
        db 3, 0CDh
        dw tmret
        db 27, "CALL/RET", 0
        db 2, 0DBh, 40h, 11, "IN A,(n)", 0
        db 2, 0D3h, 5Fh, 11, "OUT (n),A", 0
        db 2, 0EDh, 78h, 12, "IN A,(C)", 0
        db 1, 0D9h, 4, "EXX", 0
        db 2, 0CBh, 46h, 12, "BIT 0,(HL)", 0
        db 2, 0CBh, 0C6h, 15, "SET 0,(HL)", 0
        db 2, 0EDh, 6Fh, 18, "RLD", 0
        db 2, 0EDh, 44h, 8, "NEG", 0
        db 2, 0EDh, 4Ah, 15, "ADC HL,BC", 0
        db 4, 0EDh, 43h, 10h, 7Eh, 20, "LD (nn),BC", 0
        db 4, 0EDh, 0A0h, 2Bh, 1Bh, 28, "LDI/DEC/DEC", 0
        db 3, 0DDh, 7Eh, 00h, 19, "LD A,(IX+d)", 0
        db 3, 0DDh, 77h, 00h, 19, "LD (IX+d),A", 0
        db 4, 0DDh, 36h, 00h, 00h, 19, "LD (IX+d),n", 0
        db 3, 0DDh, 34h, 00h, 23, "INC (IX+d)", 0
        db 4, 0DDh, 0CBh, 00h, 0C6h, 23, "SET 0,(IX+d)", 0
        db 3, 0DDh, 26h, 7Eh, 11, "LD IXH,n", 0
        db 4, 0DDh, 0E5h, 0DDh, 0E1h, 29, "PUSH/POP IX", 0
        db 11, 21h, 20h, 7Eh, 11h, 30h, 7Eh, 01h, 04h, 00h, 0EDh, 0B0h, 109, "LDIR x4", 0
        db 10, 3Eh, 0FFh, 21h, 20h, 7Eh, 01h, 04h, 00h, 0EDh, 0B1h, 106, "CPIR x4", 0
        db 7, 21h, 20h, 7Eh, 06h, 04h, 0EDh, 0B3h, 96, "OTIR x4", 0
        db 7, 21h, 20h, 7Eh, 06h, 04h, 0EDh, 0B2h, 96, "INIR x4", 0
        db 0

m_tmtitle: db "M88-Custom test disk - instruction timing", 0
m_tmhead: db "T measured, Zilog's (a group: all of it)     SPACE: again   ESC: menu", 0
m_tm8m: db "8 MHz: memory waits count, information only  SPACE: again   ESC: menu", 0
m_tmoff: db "OFF", 0
