; ---------------------------------------------------------------------------
;  Page H: ADPCM memory (OPNA)
;  The OPNA's ADPCM RAM as the CPU reads and writes it through register 08h (the second half, ports
;  46h/47h), in the order the YM2608 manual gives: 00h = 01h (reset), 00h = 60h (memory write) or 20h
;  (memory read), 01h = the RAM type (bit 1: 8-bit; 0: 1-bit), start, stop and limit; a read starts with
;  two dummy reads. The start, stop and limit addresses count 32-byte units in 8-bit mode and 4-byte
;  units in 1-bit mode.
;    1 256 bytes written at unit 10h in 8-bit mode and read back: mismatches (0)
;    2 the same in 1-bit mode at unit 40h (0)
;    3 stop = start = 0: writes until the EOS flag (port 46h bit 2), 8-bit mode (32)
;    4 the same in 1-bit mode (4)
;    5 limit = 1 (64 bytes in 8-bit mode): 96 bytes 00h-5Fh written from 0 wrap round; unit 0 then holds
;      40h, unit 1 20h (40 20)
;    6 32 bytes of AAh at unit 0, then 32 of 55h at unit 2000h (256 KB on): unit 0 reads 55h when the RAM
;      is 256 KB (information: 55)
;    7 bytes for which BRDY (port 46h bit 3) didn't come (0)
;    RES2+00h-07h the results 1-7; +0Eh runs; +0Fh AAh when the run has finished
; ---------------------------------------------------------------------------

RES2    equ 0E400h

adpage: di
        ld sp,0C000h
        ld hl,RES2+0Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,RES2
        ld b,14
adclr:  ld (hl),0FFh
        inc hl
        djnz adclr
        call cls
        ld hl,m_adtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RES2+0Eh)
        call hex2
        ld b,0FFh               ; the chip's ID: 01h is the OPNA
        call opnr
        cp 1
        jr z,ad0
        ld hl,m_adnone
        ld de,TV+ROW*2+2
        call print
        jp addone
ad0:    xor a
        ld (adbrdy),a

        ; 1: 8-bit mode, 256 bytes at unit 10h
        ld a,2
        ld (adrow),a
        ld hl,m_ad1
        call qlabel
        push de
        ld a,02h
        ld hl,10h
        call adrw256
        ld (RES2),a
        pop de
        call adzero

        ; 2: 1-bit mode, at unit 40h
        ld a,3
        ld (adrow),a
        ld hl,m_ad2
        call qlabel
        push de
        ld a,00h
        ld hl,40h
        call adrw256
        ld (RES2+1),a
        pop de
        call adzero

        ; 3, 4: writes until EOS
        ld a,4
        ld (adrow),a
        ld hl,m_ad3
        call qlabel
        push de
        ld a,02h
        call adeos
        ld (RES2+2),a
        pop de
        ld c,32
        call adis
        ld a,5
        ld (adrow),a
        ld hl,m_ad4
        call qlabel
        push de
        ld a,00h
        call adeos
        ld (RES2+3),a
        pop de
        ld c,4
        call adis

        ; 5: limit 1 (64 bytes): 96 bytes wrap round
        ld a,6
        ld hl,m_ad5
        call qlabel
        push de
        ld hl,1
        ld (adlim),hl
        ld a,02h
        ld hl,0
        call adwmode
        ld hl,96
        ld e,0
        ld d,1
        call adwrite
        call adend
        ld hl,0FFFFh
        ld (adlim),hl
        ld hl,0
        call adfirst
        ld (RES2+4),a
        ld hl,1
        call adfirst
        ld (RES2+5),a
        pop de
        ld a,(RES2+4)
        call hex2
        inc de
        ld a,(RES2+5)
        call hex2
        ld hl,m_ad5x
        call print
        ld a,(RES2+4)
        cp 40h
        jr nz,ad5a
        ld a,(RES2+5)
        cp 20h
ad5a:   ld a,6
        call qok

        ; 6: the size: a mark at unit 2000h (256 KB)
        ld a,7
        ld hl,m_ad6
        call qlabel
        push de
        ld a,02h
        ld hl,0
        call adwmode
        ld hl,32
        ld e,0AAh
        ld d,0
        call adwrite
        call adend
        ld a,02h
        ld hl,2000h
        call adwmode
        ld hl,32
        ld e,55h
        ld d,0
        call adwrite
        call adend
        ld hl,0
        call adfirst
        ld (RES2+6),a
        pop de
        call hex2
        ld hl,m_ad6x
        call print

        ; 7: BRDY
        ld a,8
        ld hl,m_ad7
        call qlabel
        ld a,(adbrdy)
        ld (RES2+7),a
        push af
        ld l,a
        ld h,0
        call decw
        pop af
        or a
        ld a,8
        call qok

addone: ld a,0AAh
        ld (RES2+0Fh),a
        ld hl,m_adend
        ld de,TV+ROW*10+2
        call print
adkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,adpage
        jr adkey

; --- at DE: A as a number; OK on row ADROW when A = 0
adzero: push af
        ld l,a
        ld h,0
        call decw
        pop af
        or a
        ld a,(adrow)
        jp qok

; --- at DE: A, then " (expect C)"; OK on row ADROW when A = C
adis:   push bc
        push af
        ld l,a
        ld h,0
        call decw
        ld hl,m_vtexp
        call print
        pop af
        pop bc
        push af
        ld l,c
        ld h,0
        push bc
        call decw
        pop bc
        ld a,')'
        ld (de),a
        pop af
        cp c
        ld a,(adrow)
        jp qok

; --- 256 bytes (i x 7 + 3) written at unit HL in RAM type A, read back: A = mismatches (to 255)
adrw256: ld (adtype),a
        ld (adst),hl
        ld hl,0FFFFh
        ld (adlim),hl
        ld a,(adtype)
        ld hl,(adst)
        call adwmode
        ld hl,256
        ld e,3
        ld d,7
        call adwrite
        call adend
        ld a,(adtype)
        ld hl,(adst)
        call adrmode
        ld hl,256
        ld e,3
        ld d,7
        ld c,0                  ; mismatches
adrw1:  push hl
        push de
        push bc
        call adrd
        pop bc
        pop de
        cp e
        jr z,adrw2
        inc c
        jr nz,adrw2
        dec c                   ; stays at 255
adrw2:  ld a,e
        add a,d
        ld e,a
        pop hl
        dec hl
        ld a,h
        or l
        jr nz,adrw1
        call adend
        ld a,c
        ret

; --- RAM type A, start = stop = 0: bytes written until EOS (to 64)
adeos:  push af
        ld hl,0FFFFh
        ld (adlim),hl
        pop af
        ld hl,0
        ld (adstop),hl
        call adwm2
        ld bc,1080h             ; flags cleared
        call op2w
        ld c,0
adeo1:  push bc
        ld bc,0811h
        call op2w
        call adbw
        pop bc
        inc c
        in a,(OPA2)
        bit 2,a                 ; EOS
        jr nz,adeo2
        ld a,c
        cp 64
        jr c,adeo1
adeo2:  push bc
        call adend
        pop bc
        ld a,c
        ret

; --- unit HL's first byte, 8-bit mode
adfirst: ld a,02h
        call adrmode
        call adrd
        push af
        call adend
        pop af
        ret

; --- memory write from unit HL, RAM type A (stop FFFFh, limit ADLIM)
adwmode: push hl
        ld hl,0FFFFh
        ld (adstop),hl
        pop hl
adwm2:  ld (adst),hl
        ld (adtype),a
        ld c,60h
        jr admode
; --- memory read from unit HL, RAM type A: two dummy reads
adrmode: push hl
        ld hl,0FFFFh
        ld (adstop),hl
        pop hl
        ld (adst),hl
        ld (adtype),a
        ld c,20h
        call admode
        call adrd0              ; the two dummy reads (no BRDY yet: the flags were just cleared)
        jp adrd0
admode: push bc
        ld bc,0001h             ; reset
        call op2w
        ld bc,1080h
        call op2w
        ld bc,1000h
        call op2w
        pop bc
        ld b,00h
        call op2w               ; 60h write / 20h read
        ld a,(adtype)
        or 0C0h                 ; left + right
        ld c,a
        ld b,01h
        call op2w
        ld hl,(adst)
        ld b,02h
        ld c,l
        call op2w
        ld b,03h
        ld c,h
        call op2w
        ld hl,(adstop)
        ld b,04h
        ld c,l
        call op2w
        ld b,05h
        ld c,h
        call op2w
        ld hl,(adlim)
        ld b,0Ch
        ld c,l
        call op2w
        ld b,0Dh
        ld c,h
        jp op2w
adend:  ld bc,0001h
        call op2w
        ld bc,0000h
        jp op2w

; --- HL bytes written: E, then E + D each
adwrite: push hl
        push de
        ld b,08h
        ld c,e
        call op2w
        call adbw
        pop de
        pop hl
        ld a,e
        add a,d
        ld e,a
        dec hl
        ld a,h
        or l
        jr nz,adwrite
        ret

; --- wait for BRDY (counting it when it doesn't come)
adbw:   ld b,0
adbw1:  in a,(OPA2)
        bit 3,a
        ret nz
        djnz adbw1
        ld hl,adbrdy
        inc (hl)
        ret

; --- A = the next byte read
adrd:   call adbw
adrd0:  in a,(OPA)              ; the chip not busy
        rlca
        jr c,adrd
        ld a,08h
        out (OPA2),a
        in a,(OPD2)
        ret

adrow:  db 0
adtype: db 0
adbrdy: db 0
adst:   dw 0
adstop: dw 0
adlim:  dw 0FFFFh

m_adtitle: db "M88-Custom test disk - ADPCM memory", 0
m_adnone: db "No OPNA (the ADPCM is on the YM2608 only)", 0
m_ad1:  db "1 8-bit: read-back errors", 0
m_ad2:  db "2 1-bit: read-back errors", 0
m_ad3:  db "3 8-bit: bytes to EOS", 0
m_ad4:  db "4 1-bit: bytes to EOS", 0
m_ad5:  db "5 Limit 1: units 0 and 1", 0
m_ad5x: db " (expect 40 20)", 0
m_ad6:  db "6 Unit 0 after unit 2000h", 0
m_ad6x: db " (55: 256 KB)", 0
m_ad7:  db "7 Bytes without BRDY", 0
m_adend: db "SPACE: run again   ESC: menu", 0
