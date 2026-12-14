; ---------------------------------------------------------------------------
;  Page 2G (menu page 2, key G): the tape receiver, on track 11 after page 2F
;  The uPD8251 on ports 20h/21h receives from the tape (port 30h bits 4-5 = 01: 1200 baud, bit 3 the motor). The tape
;  is testtape.cmt (mkdisk makes it): an A5h marker, then 01h-FFh three times, 8 bits and 2 stop bits a byte (11 bit
;  times of 1/1200 s). Mount it at its start; rewind it before running again. Status (21h): bit 1 RxRDY, bit 3 PE,
;  bit 4 OE, bit 5 FE. Port 40h bit 2: the tape's carrier.
;    1 carrier before the motor, then seen, and the frames until it came (information): 00 04
;    2 the 00h bytes before the data (information), the marker, the next 16 bytes out of order, errors: A5 00 00
;    3 bytes read in 60 frames (116 within 1: 00 in range), out of order, errors: 00 00 00
;    4 a 4-frame stall: the status (RxRDY + OE: 12h), bytes passed (information), the status after the data is
;      read (OE stays: 10h), the next byte not the one after the byte read (00)
;    5 the errors after an error reset (command 14h): 00
;    6 RxE off for 3 frames: RxRDY (00); RxE on again: a byte within 3 frames (00; FF none)
;    7 mode 7Eh (8 bits, even parity): the tape's first stop bit is the parity bit, so PE comes with an even number
;      of ones; 8 bytes: PE seen (information, a bit a byte), PE not as expected, out of order, FE: 00 00 00
;    8 the RXRDY interrupt (level 0, E6h bit 2), the handler reads the byte: interrupts in 60 frames, in range, out of
;      order: 00 00
;    9 waits for a byte that timed out: 00
;    ED00h+00h-1Dh the results; +FEh runs, +FFh AAh at the end
; ---------------------------------------------------------------------------

TGRES   equ 0ED00h

tgpage: di
        ld sp,0C000h
        ld hl,TGRES+0FEh        ; runs (main zeroes it)
        inc (hl)
        ld hl,TGRES
        ld b,0FEh
tgclr:  ld (hl),0FFh
        inc hl
        djnz tgclr
        xor a
        ld (tgto),a
        out (0E6h),a
        call cls
        ld hl,m_tgtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(TGRES+0FEh)
        call hex2
        ld hl,m_tgwait
        ld de,TV+ROW*2+2
        call print

        call ulreset            ; 8 bits, 1 stop, x16; RxE, error reset
        ld a,4Eh
        out (21h),a
        ld a,14h
        out (21h),a

        ; 1: the carrier
        in a,(40h)
        and 04h
        ld (TGRES),a
        ld a,18h                ; the motor, 1200 baud
        call ul30
        call tgedge
        ld hl,0
tg1:    in a,(40h)
        and 04h
        jr nz,tg1e
        call tgedge
        jr nc,tg1
        inc hl
        ld a,h
        cp 3                    ; about 14 s
        jr c,tg1
        ld a,(tgto)
        inc a
        ld (tgto),a
tg1e:   in a,(40h)
        and 04h
        ld (TGRES+1),a
        ld a,h
        ld (TGRES+2),a
        ld a,l
        ld (TGRES+3),a

        ; 2: the first data
        ld c,0
tg2a:   ld e,0                  ; 256 frames
        call tgrx
        jr c,tg2b
        or a
        jr nz,tg2b
        inc c
        jr tg2a
tg2b:   ld (TGRES+5),a
        ld a,c
        ld (TGRES+4),a
        in a,(40h)
        and 04h
        ld (TGRES+8),a
        ld a,1
        ld (tgexp),a
        call tgzero
        ld b,16
tg2c:   ld e,10
        call tgrx
        jr c,tg2d
        call tgerrs
        call tgchk
        djnz tg2c
tg2d:   ld a,(tgmis)
        ld (TGRES+6),a
        ld a,(tgerr)
        ld (TGRES+7),a

        ; 3: bytes in 60 frames
        ld b,1
        call tgfr
        call tgzero
        ld b,60
        call tgfr
        ld hl,TGRES+9
        call tgcnts
        ld a,(tgerr)
        ld (hl),a

        ; 4: overrun
        ld e,10
        call tgrx
        ld (tgd0),a
        ld b,4
        call waitfr
        in a,(21h)
        and 3Ah
        ld (TGRES+0Eh),a
        in a,(20h)
        ld c,a
        in a,(21h)
        and 38h
        ld (TGRES+10h),a
        ld a,(tgd0)
        ld b,a
        ld a,c
        sub b
        ld (TGRES+0Fh),a
        ld a,c
        ld (tgexp),a
        call tgchk
        xor a
        ld (tgmis),a
        ld e,10
        call tgrx
        call tgchk
        ld a,(tgmis)
        ld (TGRES+11h),a

        ; 5: error reset
        ld a,14h
        out (21h),a
        in a,(21h)
        and 38h
        ld (TGRES+12h),a

        ; 6: RxE off
        ld e,10
        call tgrx
        ld a,10h
        out (21h),a
        in a,(20h)
        ld b,3
        call waitfr
        in a,(21h)
        and 02h
        ld (TGRES+13h),a
        ld a,14h
        out (21h),a
        ld e,3
        call tgrx
        sbc a,a
        ld (TGRES+14h),a

        ; 7: even parity
        call ulreset
        ld a,7Eh
        out (21h),a
        ld a,14h
        out (21h),a
        ld e,10
        call tgrx               ; the reset may have cut it: only the order
        ld (tgexp),a
        call tgchk
        call tgzero
        ld (tgpm),a
        ld c,a
        ld b,8
tg7a:   ld e,10
        call tgrx
        jr c,tg7c
        ld l,a
        ld a,d
        and 20h                 ; FE
        ld h,a
        ld a,(tgerr)
        or h
        ld (tgerr),a
        ld a,d
        and 08h                 ; PE
        ld h,a
        sla c
        or a
        jr z,tg7b
        inc c
tg7b:   ld a,l
        or a                    ; parity even: an even number of ones
        ld a,h
        jp po,tg7o
        xor 08h                 ; PE expected
tg7o:   or a
        jr z,tg7m
        ld a,(tgpm)
        inc a
        ld (tgpm),a
tg7m:   ld a,l
        call tgchk
        ld a,14h                ; error reset
        out (21h),a
        djnz tg7a
tg7c:   ld a,c
        ld (TGRES+15h),a
        ld a,(tgpm)
        ld (TGRES+16h),a
        ld a,(tgmis)
        ld (TGRES+17h),a
        ld a,(tgerr)
        ld (TGRES+18h),a

        ; 8: the RXRDY interrupt
        call ulreset
        ld a,4Eh
        out (21h),a
        ld a,14h
        out (21h),a
        ld hl,tgint
        ld (IVEC),hl
        ld a,IVEC/256
        ld i,a
        im 2
        in a,(20h)
        call tgzero
        ld (tgsy),a
        ld a,8
        out (0E4h),a
        ld a,04h
        out (0E6h),a
        ei
        ld b,1
        call tgfe
        di
        ld hl,0
        ld (tgcnt),hl
        ei
        ld b,60
        call tgfe
        di
        xor a
        out (0E6h),a
        ld hl,TGRES+19h
        call tgcnts

        ; 9
        ld a,(tgto)
        ld (TGRES+1Dh),a

        call ulreset            ; quiet again, as BASIC's port 30h (the motor off)
        ld a,0CEh
        out (21h),a
        xor a
        out (21h),a
        ld a,(B30)
        out (30h),a

        ld a,TGRES/256
        ld (f3bas),a
        ld hl,tgtab
        call f3show
        ld hl,m_tgnote
        ld de,TV+ROW*12+2
        call print

        ld a,0AAh
        ld (TGRES+0FFh),a
        ld hl,m_kfend
        ld de,TV+ROW*19+2
        call print
tgkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,tgpage
        jr tgkey

; --- the RXRDY interrupt: read the byte, count it, check its order
tgint:  push af
        push hl
        in a,(20h)
        ld hl,tgsy
        bit 0,(hl)
        jr nz,tgi1
        inc (hl)
        ld (tgexp),a
tgi1:   call tgchk
        ld hl,(tgcnt)
        inc hl
        ld (tgcnt),hl
        ld a,8
        out (0E4h),a
        pop hl
        pop af
        ei
        reti

; --- A = 0 in the counters
tgzero: xor a
        ld (tgmis),a
        ld (tgerr),a
        ld hl,0
        ld (tgcnt),hl
        ret

; --- to HL: the count (high, low), 00 if it is 115-117 (else 01), the bytes out of order; HL moves on
tgcnts: ex de,hl
        ld hl,(tgcnt)
        ld a,h
        ld (de),a
        inc de
        ld a,l
        ld (de),a
        inc de
        ld bc,115
        or a
        sbc hl,bc
        ld a,h
        or a
        jr nz,tgcn1
        ld a,l
        cp 3
        ld a,0
        jr c,tgcn2
tgcn1:  ld a,1
tgcn2:  ld (de),a
        inc de
        ld a,(tgmis)
        ld (de),a
        inc de
        ex de,hl
        ret

; --- D's errors into tgerr
tgerrs: push af
        ld a,d
        and 38h
        push hl
        ld hl,tgerr
        or (hl)
        ld (hl),a
        pop hl
        pop af
        ret

; --- A is the byte: count it in tgmis if it isn't the one expected; the next is expected (01h-FFh, then 01h)
tgchk:  push hl
        ld hl,tgexp
        cp (hl)
        jr z,tgc1
        push af
        ld a,(tgmis)
        inc a
        ld (tgmis),a
        pop af
tgc1:   inc a
        jr nz,tgc2
        inc a
tgc2:   ld (hl),a
        pop hl
        ret

; --- C when the VRTC has risen since the last call (A)
tgedge: in a,(40h)
        and 20h
        push hl
        ld hl,tgvl
        cp (hl)
        ld (hl),a
        pop hl
        ret z
        cp 20h
        ccf
        ret

; --- B frames, reading every byte as it comes (tgcnt, tgmis, tgerr)
tgfr:   in a,(21h)
        bit 1,a
        jr z,tgf1
        ld d,a
        call tgerrs
        in a,(20h)
        call tgchk
        push hl
        ld hl,(tgcnt)
        inc hl
        ld (tgcnt),hl
        pop hl
tgf1:   call tgedge
        jr nc,tgfr
        djnz tgfr
        ret

; --- B frames, for the interrupt
tgfe:   call tgedge
        jr nc,tgfe
        djnz tgfe
        ret

; --- a byte within E frames: NC, A the byte, D the status before it; C on a time-out (counted)
tgrx:   in a,(21h)
        bit 1,a
        jr nz,tgrx2
        call tgedge
        jr nc,tgrx
        dec e
        jr nz,tgrx
        ld a,(tgto)
        inc a
        ld (tgto),a
        scf
        ret
tgrx2:  ld d,a
        in a,(20h)
        or a
        ret

tgvl:   db 0
tgexp:  db 0
tgmis:  db 0
tgerr:  db 0
tgto:   db 0
tgpm:   db 0
tgsy:   db 0
tgd0:   db 0
tgcnt:  dw 0

; row, label, offset in the results, bytes shown, the expected bytes, the masks (0: information)
tgtab:  db 2
        dw m_tg1
        db 00h, 4
        dw tgx1, tgm1
        db 3
        dw m_tg2
        db 04h, 5
        dw tgx2, tgm2
        db 4
        dw m_tg3
        db 09h, 5
        dw tgx3, tgm3
        db 5
        dw m_tg4
        db 0Eh, 4
        dw tgx4, tgm4
        db 6
        dw m_tg5
        db 12h, 1
        dw tgx3, f3mall
        db 7
        dw m_tg6
        db 13h, 2
        dw tgx3, f3mall
        db 8
        dw m_tg7
        db 15h, 4
        dw tgx3, tgm7
        db 9
        dw m_tg8
        db 19h, 4
        dw tgx3, tgm8
        db 10
        dw m_tg9
        db 1Dh, 1
        dw tgx3, f3mall
        db 0

tgx1:   db 00h, 04h, 00h, 00h
tgm1:   db 0FFh, 0FFh, 0, 0
tgx2:   db 00h, 0A5h, 00h, 00h, 00h
tgm2:   db 0, 0FFh, 0FFh, 0FFh, 0
tgx3:   db 00h, 00h, 00h, 00h, 00h
tgm3:   db 0, 0, 0FFh, 0FFh, 0FFh
tgx4:   db 12h, 00h, 10h, 00h
tgm4:   db 0FFh, 0, 0FFh, 0FFh
tgm7:   db 0, 0FFh, 0FFh, 0FFh
tgm8:   db 0, 0, 0FFh, 0FFh

m_tgtitle: db "M88-Custom test disk - Tape receive (testtape.cmt)", 0
m_tgwait: db "Reading the tape (about 15 s)...", 0
m_tgnote: db "Rewind the tape (or mount it again) before running again.", 0
m_tg1:  db "1 Carrier off/on, fr", 0
m_tg2:  db "2 Data: 00s, A5, 16", 0
m_tg3:  db "3 60 frames: n, ok", 0
m_tg4:  db "4 Stall 4 frames: OE", 0
m_tg5:  db "5 Error reset", 0
m_tg6:  db "6 RxE off, on again", 0
m_tg7:  db "7 8 bits even parity", 0
m_tg8:  db "8 RXRDY interrupts", 0
m_tg9:  db "9 Read time-outs", 0
