; ---------------------------------------------------------------------------
;  Page 8: the calendar clock (uPD1990A / uPD4990A)
;  Port 10h bits 0-2: the command, bit 3: data in. Port 40h (out) bit 1: STB, bit 2: CLK (both act
;  on the rising edge); port 40h (in) bit 4: data out. 40 bits, LSB first: seconds, minutes, hours,
;  day (BCD), then the month (1-12, high nibble) and the weekday (0-6, low nibble).
;  Commands: 0 register hold, 1 register shift, 2 time set, 3 time read.
;    RES+E0h  the time read (5 bytes); RES+E5h the time read 120 frames later (2.1 s)
;    RES+EAh  after setting 12-31 23:59:58 and waiting 120 frames: 01-01 00:00:00 or :01
;    RES+EFh  seconds between the first two reads (2 or 3)
;    RES+F0h  the time after setting the clock back (the time before the test, plus the time it took)
;    RES+FFh  AAh when the run has finished
;  The clock is set back to within a second (checked: the same day, month and weekday as the first read);
;  past midnight the day would be a day out.
; ---------------------------------------------------------------------------

KR      equ RES+0E0h

calpage: di
        ld sp,0C000h
        ld hl,RES+0Ah
        inc (hl)
        ld hl,KR
        ld b,32
ckclr:   ld (hl),0FFh
        inc hl
        djnz ckclr
        call cls
        ld hl,cm_ktitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RES+0Ah)
        call hex2

        ; 1: the time
        call kread
        ld hl,kbuf
        ld de,KR
        ld bc,5
        ldir
        ld a,2
        ld hl,m_k1
        call qlabel
        ld hl,KR
        call kshow
        ld hl,KR
        call kvalid
        ld a,2
        call qok

        ; 2: 120 frames later
        ld b,120
        call waitfr
        call kread
        ld hl,kbuf
        ld de,KR+5
        ld bc,5
        ldir
        ld a,(KR+5)
        call kbin
        ld c,a
        ld a,(KR)
        call kbin
        ld b,a
        ld a,c
        sub b
        jr nc,k2a
        add a,60
k2a:    ld (KR+0Fh),a
        ld a,3
        ld hl,m_k2
        call qlabel
        ld hl,KR+5
        call kshow
        ld hl,m_kplus
        call print
        ld a,(KR+0Fh)
        call kdec2
        ld hl,m_ksec
        call print
        ld a,(KR+0Fh)
        cp 2
        jr z,k2b
        cp 3
k2b:    ld a,3
        call qok

        ; 3: set the last second of a year, then read it 2 s later
        call kread
        ld hl,kbuf
        ld de,ksave
        ld bc,5
        ldir
        ld hl,kset1
        call kwrite
        ld b,120
        call waitfr
        call kread
        ld hl,kbuf
        ld de,KR+0Ah
        ld bc,5
        ldir
        ld a,(KR+0Ah)           ; the clock back: before + 2 s + what it ran past the new year
        call kbin
        add a,2
        ld b,a
k3a:    call kinc
        djnz k3a
        ld hl,ksave
        call kwrite
        call kread
        ld hl,kbuf
        ld de,KR+10h
        ld bc,5
        ldir

        ld a,4
        ld hl,m_k3
        call qlabel
        ld hl,KR+0Ah
        call kshow
        ld a,(KR+0Ah)           ; 01-01 00:00:00 or :01
        cp 2
        jr nc,k3x
        ld hl,KR+0Bh
        ld a,(hl)
        inc hl
        or (hl)
        jr nz,k3b
        inc hl
        ld a,(hl)
        cp 1
        jr nz,k3b
        inc hl
        ld a,(hl)
        and 0F0h
        cp 10h
        jr k3b
k3x:    or 1                    ; NZ: wrong
k3b:    ld a,4
        call qok

        ld a,5
        ld hl,m_k4
        call qlabel
        ld hl,KR+10h
        call kshow
        ld a,(KR+13h)           ; the same day, month and weekday as the first read
        ld hl,KR+3
        cp (hl)
        jr nz,k4a
        ld a,(KR+14h)
        inc hl
        cp (hl)
k4a:    ld a,5
        call qok

        ld a,0AAh
        ld (RES+0FFh),a
        ld hl,m_kend
        ld de,TV+ROW*7+2
        call print
kkey:   call getkey
        cp ' '
        jp z,calpage
        cp 1Bh
        jp z,menu
        jr kkey

; --- a command to the clock: A to port 10h, then a rising edge of STB
kcmd:   out (10h),a
        xor a
        out (40h),a
        ld a,2
        out (40h),a
        xor a
        out (40h),a
        ret

; --- a rising edge of CLK: the shift register moves one bit
kclk:   ld a,4
        out (40h),a
        xor a
        out (40h),a
        ret

; --- the time into KBUF (5 bytes)
kread:  ld a,3                  ; time read
        call kcmd
        ld a,1                  ; register shift
        call kcmd
        ld hl,kbuf
        ld c,5
kr1:    ld b,8
        ld e,0
kr2:    in a,(40h)
        and 10h
        add a,0F0h              ; carry: the bit
        rr e
        call kclk
        djnz kr2
        ld (hl),e
        inc hl
        dec c
        jr nz,kr1
        xor a                   ; register hold
        jp kcmd

; --- set the time from the 5 bytes at HL
kwrite: push hl
        ld a,1                  ; register shift
        call kcmd
        pop hl
        ld c,5
kw1:    ld e,(hl)
        ld b,8
kw2:    ld a,e
        and 1
        rlca
        rlca
        rlca
        or 1                    ; the bit on data in (bit 3), the command still 1
        out (10h),a
        call kclk
        srl e
        djnz kw2
        inc hl
        dec c
        jr nz,kw1
        ld a,2                  ; time set
        call kcmd
        xor a
        jp kcmd

; --- KSAVE plus a second (seconds to minutes to hours; the day is left alone)
kinc:   ld hl,ksave
        ld c,60h
        call kincb
        ret nc
        inc hl
        call kincb
        ret nc
        inc hl
        ld c,24h
        jp kincb
kincb:  ld a,(hl)
        add a,1
        daa
        cp c
        jr nc,kib1
        ld (hl),a
        or a
        ret
kib1:   xor a
        ld (hl),a
        scf
        ret

; --- Z when the 5 bytes at HL are a valid time
kvalid: ld a,(hl)
        ld c,60h
        call kchk
        ret nz
        inc hl
        ld a,(hl)
        call kchk
        ret nz
        inc hl
        ld a,(hl)
        ld c,24h
        call kchk
        ret nz
        inc hl
        ld a,(hl)
        or a
        jr z,kbad
        ld c,32h
        call kchk
        ret nz
        inc hl
        ld a,(hl)
        and 0Fh
        cp 7
        jr nc,kbad
        ld a,(hl)
        and 0F0h
        jr z,kbad
        cp 0D0h
        jr nc,kbad
        xor a
        ret
kbad:   or 1
        ret
kchk:   cp c
        jr nc,kbad
        and 0Fh
        cp 10
        jr nc,kbad
        xor a
        ret

; --- BCD A to binary
kbin:   push bc
        ld b,a
        and 0F0h
        rrca
        ld c,a                  ; tens x 8
        rrca
        rrca
        add a,c                 ; tens x 10
        ld c,a
        ld a,b
        and 0Fh
        add a,c
        pop bc
        ret

; --- A (0-99) as two digits at DE
kdec2:  ld b,'0'
kd1:    cp 10
        jr c,kd2
        sub 10
        inc b
        jr kd1
kd2:    push af
        ld a,b
        ld (de),a
        inc de
        pop af
        add a,'0'
        ld (de),a
        inc de
        ret

; --- the time at HL as "mm-dd hh:mm:ss Www" at DE
kshow:  push hl
        ld bc,4
        add hl,bc
        ld a,(hl)
        rrca
        rrca
        rrca
        rrca
        and 0Fh
        call kdec2
        ld a,'-'
        call kput
        dec hl
        ld a,(hl)
        call hex2
        ld a,' '
        call kput
        dec hl
        ld a,(hl)
        call hex2
        ld a,':'
        call kput
        dec hl
        ld a,(hl)
        call hex2
        ld a,':'
        call kput
        dec hl
        ld a,(hl)
        call hex2
        ld a,' '
        call kput
        ld bc,4
        add hl,bc
        ld a,(hl)               ; the weekday's name
        and 07h
        ld c,a
        add a,a
        add a,c
        ld c,a
        ld b,0
        ld hl,kdays
        add hl,bc
        ld b,3
ks1:    ld a,(hl)
        call kput
        inc hl
        djnz ks1
        pop hl
        ret
kput:   ld (de),a
        inc de
        ret

kbuf:   ds 5
ksave:  ds 5
kset1:  db 58h, 59h, 23h, 31h, 0C0h     ; 12-31 23:59:58 (weekday 0; the clock works it out)
kdays:  db "SunMonTueWedThuFriSat???"

cm_ktitle: db "M88-Custom test disk - calendar clock", 0
m_k1:   db "1 The time (mm-dd hh:mm:ss)", 0
m_k2:   db "2 120 frames later", 0
m_kplus: db " +", 0
m_ksec: db " s", 0
m_k3:   db "3 Set 12-31 23:59:58, 2 s on", 0
m_k4:   db "  Set back to", 0
m_kend: db "Done. Results at E0E0h.   SPACE: run again   ESC: menu", 0
