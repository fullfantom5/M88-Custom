; ---------------------------------------------------------------------------
;  Page Z: the R register, on track 10 after page Y
;  R counts opcode fetches (M1 cycles) in its low 7 bits; bit 7 is only what LD R,A put there. Each case is put
;  between two LD A,R and the count less the 3 fetches of the frame (LD (nn),A and the second LD A,R) is shown:
;    1 NOP x10: 10 (0A)
;    2 RLC B x4 (CB prefix): 8
;    3 NEG x4 (ED prefix): 8
;    4 LD IX,nn x4 (DD prefix): 8
;    5 RLC (IX+0) x4 (DD CB d op: the displacement and the last byte are not fetches): 8
;    6 DD DD DD NOP x2 (each prefix a fetch): 8
;    7 LDIR moving 5 bytes (ED B0 fetched again each time round): 10 (0A)
;    8 LD R,A with FEh, NOP x2, then LD A,R: bit 7 kept, the low 7 bits wrap: 82
;    9 EI; NOP with an interrupt waiting (IM 2, the handler only RET): EI, NOP, the acceptance, RET: 4
;    E900h-E908h the results, +3Eh runs, +3Fh AAh at the end
; ---------------------------------------------------------------------------

ZRES    equ 0E900h

zrpage: di
        ld sp,0C000h
        ld hl,ZRES+3Eh          ; runs (main zeroes it)
        inc (hl)
        call cls
        ld hl,m_zrtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(ZRES+3Eh)
        call hex2

        db 0EDh, 5Fh            ; 1
        ld (zr0),a
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        call zrd
        ld (ZRES+0),a
        db 0EDh, 5Fh            ; 2
        ld (zr0),a
        rlc b
        rlc b
        rlc b
        rlc b
        call zrd
        ld (ZRES+1),a
        db 0EDh, 5Fh            ; 3
        ld (zr0),a
        neg
        neg
        neg
        neg
        call zrd
        ld (ZRES+2),a
        db 0EDh, 5Fh            ; 4
        ld (zr0),a
        db 0DDh, 21h
        dw zr1
        db 0DDh, 21h
        dw zr1
        db 0DDh, 21h
        dw zr1
        db 0DDh, 21h
        dw zr1                  ; IX = zr1 for case 5
        call zrd
        ld (ZRES+3),a
        db 0EDh, 5Fh            ; 5
        ld (zr0),a
        db 0DDh, 0CBh, 00h, 06h ; RLC (IX+0)
        db 0DDh, 0CBh, 00h, 06h
        db 0DDh, 0CBh, 00h, 06h
        db 0DDh, 0CBh, 00h, 06h
        call zrd
        ld (ZRES+4),a
        db 0EDh, 5Fh            ; 6
        ld (zr0),a
        db 0DDh, 0DDh, 0DDh
        nop
        db 0DDh, 0DDh, 0DDh
        nop
        call zrd
        ld (ZRES+5),a
        ld hl,0B000h            ; 7
        ld de,0B100h
        ld bc,5
        db 0EDh, 5Fh
        ld (zr0),a
        ldir
        call zrd
        ld (ZRES+6),a
        ld a,0FEh               ; 8
        db 0EDh, 4Fh            ; LD R,A
        nop
        nop
        db 0EDh, 5Fh
        ld (ZRES+7),a

        xor a                   ; 9: an interrupt waiting, as on page Y
        out (0E6h),a
        in a,(32h)
        ld (zr32),a
        ld hl,ivtab
        ld de,IVEC
        ld bc,16
        ldir
        ld hl,zrint
        ld (IVEC+8),hl
        ld a,IVEC/256
        ld i,a
        im 2
        ld a,(zr32)
        and 7Fh
        out (32h),a
        ld bc,2D00h
        call opnw
        ld bc,1000h
        call op2w
        ld bc,2981h
        call opnw
        call yarm
        db 0EDh, 5Fh
        ld (zr0),a
        ei
        nop
        call zrd
        ld (ZRES+8),a
        call yend
        ld bc,2980h
        call opnw
        ld a,(zr32)
        out (32h),a

        ld hl,zrx               ; the rows
        ld de,ZRES
        ld bc,zrlab
        ld a,2
zr2:    ld (zrrow),a
        ld (zrp),hl
        ld (zrq),de
        ld (zrl),bc
        ld a,1
        ld (ganum),a
        ld h,b
        ld l,c
        ld c,(hl)
        inc hl
        ld b,(hl)               ; BC = the label
        ld hl,(zrp)
        ld de,(zrq)
        ld a,(zrrow)
        call garown
        ld hl,(zrp)
        inc hl
        ld de,(zrq)
        inc de
        ld bc,(zrl)
        inc bc
        inc bc
        ld a,(zrrow)
        inc a
        cp 11
        jr nz,zr2

        ld a,0AAh
        ld (ZRES+3Fh),a
        ld hl,m_kfend
        ld de,TV+ROW*14+2
        call print
zrkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,zrpage
        jr zrkey

; --- A = the fetches since ZR0 was taken, less the frame's 3 (the CALL here adds none: R is read first)
zrd:    db 0EDh, 5Fh
        ld hl,zr0
        sub (hl)
        sub 3+1                 ; and the CALL to here
        and 7Fh
        ret

; --- the interrupt: back at once, interrupts left off
zrint:  ret

zr0:    db 0
zr1:    db 0
zr32:   db 0
zrrow:  db 0
zrp:    dw 0
zrq:    dw 0
zrl:    dw 0

zrx:    db 0Ah, 08h, 08h, 08h, 08h, 08h, 0Ah, 82h, 04h
zrlab:  dw m_zr1, m_zr2, m_zr3, m_zr4, m_zr5, m_zr6, m_zr7, m_zr8, m_zr9

m_zrtitle: db "M88-Custom test disk - R register", 0
m_zr1:  db "1 NOP x10", 0
m_zr2:  db "2 RLC B x4 (CB)", 0
m_zr3:  db "3 NEG x4 (ED)", 0
m_zr4:  db "4 LD IX,nn x4 (DD)", 0
m_zr5:  db "5 RLC (IX+0) x4", 0
m_zr6:  db "6 DD DD DD NOP x2", 0
m_zr7:  db "7 LDIR, 5 bytes", 0
m_zr8:  db "8 LD R,A FEh; NOP x2", 0
m_zr9:  db "9 EI; NOP; interrupt", 0
