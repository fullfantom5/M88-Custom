; ---------------------------------------------------------------------------
;  Page Q: memory 2
;    1 Port 32h bit 4 (TMODE): F000h-FFFFh is the high-speed RAM (0) or main RAM (1). 5Ah written to F010h
;      with TMODE 1, A5h with TMODE 0; then F010h read with TMODE 0 and 1 (A5 5A)
;    2 Port E2h's separate enables of the extended RAM (bank 0, E3h = 0): bit 4 writes it, bit 0 reads it.
;      C3h in main RAM at 1000h; 3Ch written with E2h = 10h; 1000h read with E2h = 10h, 01h, 00h (C3 3C C3).
;      No extended RAM (SR, FA): the three the same, shown as none. Runs from B000h (E2h switches 0000h-7FFFh).
;    3 The dictionary ROM (MA and later; JISYO.ROM): port F1h bit 0 = 0 puts it at C000h-FFFFh, F0h picks
;      one of 32 banks of 16 KB. Sums of C000h-C0FFh in banks 0 and 1 (information); a write to C000h with
;      the ROM in leaves the byte read as it was (00); the RAM at C000h-C0FFh the same after F1h = 1 (00).
;      Without the ROM the sums are the RAM's: shown as none. The RAM is compared before the write test
;      (where a write with the ROM in goes is not checked).
;    RES3+C0h-CAh the results; +FEh runs, +FFh AAh at the end
; ---------------------------------------------------------------------------

MQRES   equ RES3+0C0h
MQX     equ 0B000h              ; where check 2 runs

mqpage: di
        ld sp,0C000h
        ld hl,MQRES+3Eh         ; runs (main zeroes it)
        inc (hl)
        ld hl,MQRES
        ld b,62
mqclr:  ld (hl),0FFh
        inc hl
        djnz mqclr
        call cls
        ld hl,m_mqtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(MQRES+3Eh)
        call hex2

        ; 1: TMODE
        in a,(32h)
        ld (mq32),a
        or 10h                  ; main RAM
        out (32h),a
        ld a,(0F010h)
        ld (mqsv),a
        ld a,5Ah
        ld (0F010h),a
        ld a,(mq32)
        and 0EFh                ; high-speed RAM
        out (32h),a
        ld a,(0F010h)
        ld (mqsv+1),a
        ld a,0A5h
        ld (0F010h),a
        ld a,(0F010h)
        ld (MQRES),a
        ld a,(mqsv+1)
        ld (0F010h),a
        ld a,(mq32)
        or 10h
        out (32h),a
        ld a,(0F010h)
        ld (MQRES+1),a
        ld a,(mqsv)
        ld (0F010h),a
        ld a,(mq32)
        out (32h),a
        ld a,2
        ld hl,m_mq1
        call qlabel
        ld hl,MQRES
        ld bc,mqe1
        ld a,2
        call o2chk2

        ; 2: extended RAM, read and write apart
        ld hl,mqxsrc
        ld de,MQX
        ld bc,mqxend-MQX
        ldir
        call MQX
        ld a,3
        ld hl,m_mq2
        call qlabel
        ld a,(MQRES+2)          ; all three the same: no extended RAM
        ld hl,MQRES+3
        cp (hl)
        jr nz,mq2a
        inc hl
        cp (hl)
        jr nz,mq2a
        ld hl,m_mqnone
        call print
        jr mq3
mq2a:   ld hl,MQRES+2
        ld bc,mqe2
        ld a,3
        call o2chk

        ; 3: the dictionary ROM
mq3:    ld hl,0C000h            ; the RAM's sum and a copy of C000h-C0FFh
        ld de,MQCOPY
        ld bc,256
        ldir
        call mqsum
        ld (mqram),hl
        xor a
        out (0F0h),a
        out (0F1h),a            ; the ROM in, bank 0
        call mqsum
        ld (MQRES+5),hl
        ld a,1
        out (0F0h),a
        call mqsum
        ld (MQRES+7),hl
        xor a
        out (0F0h),a
        ld a,1
        out (0F1h),a            ; the ROM out
        ld hl,MQCOPY            ; the RAM as it was?
        ld de,0C000h
        ld b,0
        ld c,0
mq3c:   ld a,(de)
        cp (hl)
        jr z,mq3d
        inc c
mq3d:   inc hl
        inc de
        djnz mq3c
        ld a,c
        ld (MQRES+0Ah),a
        ld hl,(MQRES+5)         ; a ROM there?
        ld de,(mqram)
        or a
        sbc hl,de
        ld a,0FFh
        jr z,mq3n
        xor a
        out (0F1h),a            ; the ROM in again, bank 0
        ld a,(0C000h)           ; a write with the ROM in
        ld b,a
        cpl
        ld (0C000h),a
        ld a,(0C000h)
        xor b
        push af
        ld a,1
        out (0F1h),a
        pop af
mq3n:   ld (MQRES+9),a          ; 00: unchanged (FFh: no ROM, not tried)
        ld hl,MQCOPY            ; the RAM put back in any case (where the write went isn't checked)
        ld de,0C000h
        ld bc,256
        ldir
        ld a,4
        ld hl,m_mq3
        call qlabel
        ld a,(MQRES+9)
        inc a
        jr nz,mq3e
        ld hl,m_mqnone
        call print
        jr mq3f
mq3e:   ld a,(MQRES+6)
        call hex2
        ld a,(MQRES+5)
        call hex2
        inc de
        ld a,(MQRES+8)
        call hex2
        ld a,(MQRES+7)
        call hex2
        ld hl,m_mqinfo
        call print
mq3f:   ld a,5
        ld hl,m_mq4
        call qlabel
        ld hl,MQRES+9
        ld bc,mqe4
        ld a,(MQRES+9)
        inc a
        jr nz,mq3g
        inc hl                  ; no ROM: only the RAM's check
        inc bc
        ld a,5
        call o2chk1
        jr mqdone
mq3g:   ld a,5
        call o2chk2

mqdone: ld a,0AAh
        ld (MQRES+3Fh),a
        ld hl,m_mqend
        ld de,TV+ROW*8+2
        call print
mqkey:  call getkey
        cp ' '
        jp z,mqpage
        cp 1Bh
        jp z,tmexit
        jr mqkey

; --- HL = the sum of C000h-C0FFh
mqsum:  ld hl,0
        ld de,0C000h
        ld b,0
mqs1:   ld a,(de)
        add a,l
        ld l,a
        jr nc,mqs2
        inc h
mqs2:   inc de
        djnz mqs1
        ret

mq32:   db 0
mqsv:   db 0, 0
mqram:  dw 0
mqe1:   db 0A5h, 5Ah
mqe2:   db 0C3h, 3Ch, 0C3h
mqe4:   db 00h, 00h
MQCOPY  equ 0B100h

; --- check 2, run at B000h: 0000h-7FFFh change under it
mqxsrc:
        phase MQX
        in a,(0E3h)             ; as it was (both read back inverted)
        cpl
        ld (mqxe3),a
        in a,(0E2h)
        cpl
        and 11h
        ld (mqxe2),a
        xor a
        out (0E2h),a
        out (0E3h),a            ; bank 0
        ld a,(1000h)
        ld (mqxsv),a
        ld a,0C3h               ; main RAM
        ld (1000h),a
        ld a,10h                ; write the extended RAM, read main RAM
        out (0E2h),a
        ld a,(1000h)
        ld (mqxsv+1),a          ; what was there in the extended RAM can't be read yet: 3Ch goes over it
        ld a,3Ch
        ld (1000h),a
        ld a,(1000h)
        ld (MQRES+2),a
        ld a,01h                ; read the extended RAM
        out (0E2h),a
        ld a,(1000h)
        ld (MQRES+3),a
        xor a
        out (0E2h),a
        ld a,(1000h)
        ld (MQRES+4),a
        ld a,(mqxsv)
        ld (1000h),a
        ld a,(mqxe3)
        out (0E3h),a
        ld a,(mqxe2)
        out (0E2h),a
        ret
mqxsv:  db 0, 0
mqxe2:  db 0
mqxe3:  db 0
mqxend:
        dephase

m_mqtitle: db "M88-Custom test disk - memory 2", 0
m_mq1:  db "1 TMODE (32h bit 4): 0, 1", 0
m_mq2:  db "2 E2h = 10h, 01h, 00h", 0
m_mq3:  db "3 Dictionary ROM sums: 0, 1", 0
m_mq4:  db "4 ROM written; RAM after it", 0
m_mqnone: db "none (information)", 0
m_mqinfo: db " (information)", 0
m_mqend: db "Done. Results at E5C0h.   SPACE: run again   ESC: menu", 0
