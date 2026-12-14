; ---------------------------------------------------------------------------
;  Page B: joystick and mouse, live
;  Both sit on the joystick connector, read through the sound chip's I/O ports:
;    register 0Eh (port A) bits 0-3: up, down, left, right; register 0Fh (port B) bits 0-1: button A, B
;    (0 while pressed). The PC-8872 mouse answers on the same bits: each change of port 40h bit 6 moves it to
;    the next nibble of its movement since the last read: X high, X low, Y high, Y low (8 bits each, left
;    and up positive); its buttons are 0Fh bits 0 (left) and 1 (right).
;  Every frame the page reads 0Eh and 0Fh as they are, then the mouse with the strobe.
;    IRES+20h-21h  0Eh, 0Fh as last read
;    IRES+22h-25h  the mouse's last four nibbles; +26h X, +27h Y (left and up positive)
;    IRES+28h-29h  the X total, +2Ah-2Bh the Y total, right and down positive (SPACE sets them to 0);
;                  nibbles FFFF (nothing on the port) are left out
;    IRES+2Ch-2Dh  frames shown; +3Fh AAh once the first frame is on the screen
; ---------------------------------------------------------------------------

JRES    equ IRES+20h

jypage: di
        ld sp,0C000h
        ld hl,RES+0Eh
        inc (hl)
        ld hl,JRES
        ld b,32
jyclr:  ld (hl),0FFh
        inc hl
        djnz jyclr
        ld hl,0
        ld (JRES+8),hl
        ld (JRES+0Ah),hl
        ld (JRES+0Ch),hl
        xor a
        out (40h),a             ; the strobe low
        call cls
        ld hl,m_jytitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RES+0Eh)
        call hex2
        ld hl,m_jjoy
        ld de,TV+ROW*2+2
        call print
        ld hl,m_jmouse
        ld de,TV+ROW*6+2
        call print
        ld hl,m_jnib
        ld de,TV+ROW*7+4
        call print
        ld hl,m_jtot
        ld de,TV+ROW*8+4
        call print
        ld hl,m_jhelp1
        ld de,TV+ROW*11+2
        call print
        ld hl,m_jhelp2
        ld de,TV+ROW*12+2
        call print
        ld hl,m_jhelp3
        ld de,TV+ROW*14+2
        call print

jyloop: ld b,1
        call waitfr
        ld hl,(JRES+0Ch)
        inc hl
        ld (JRES+0Ch),hl

        ; the ports as they are
        ld b,0Eh
        call opnr
        ld (JRES),a
        ld b,0Fh
        call opnr
        ld (JRES+1),a

        ; the mouse: four nibbles, the strobe changed before each
        ld hl,JRES+2
        ld c,40h                ; strobe high
        call jnib
        ld c,0                  ; low
        call jnib
        ld c,40h
        call jnib
        ld c,0
        call jnib
        ld a,(JRES+2)
        add a,a
        add a,a
        add a,a
        add a,a
        ld b,a
        ld a,(JRES+3)
        and 0Fh
        or b
        ld (JRES+6),a
        ld a,(JRES+4)
        add a,a
        add a,a
        add a,a
        add a,a
        ld b,a
        ld a,(JRES+5)
        and 0Fh
        or b
        ld (JRES+7),a
        ; totals, right and down positive: subtract the (left-positive) movement. FFFF is left out:
        ; it's what the port reads with nothing on it (a mouse would mean -1, -1)
        ld hl,JRES+2
        ld a,(hl)
        inc hl
        and (hl)
        inc hl
        and (hl)
        inc hl
        and (hl)
        and 0Fh
        cp 0Fh
        jr z,jnot
        ld a,(JRES+6)
        ld hl,(JRES+8)
        call jsub
        ld (JRES+8),hl
        ld a,(JRES+7)
        ld hl,(JRES+0Ah)
        call jsub
        ld (JRES+0Ah),hl
jnot:
        ; show it
        ld a,2
        ld b,22
        call rowcol
        ld a,(JRES)
        call hex2
        inc de
        ld a,(JRES+1)
        call hex2
        ld a,3
        ld b,4
        call rowcol
        ld hl,jynames
        ld a,(JRES+1)
        cpl
        and 3
        ld c,a
        ld a,(JRES)
        cpl
        and 0Fh
        rlc c
        rlc c
        rlc c
        rlc c
        or c                    ; bits 0-3 directions, 4-5 buttons
        ld b,6
        call jflags

        ld a,7
        ld b,22
        call rowcol
        ld hl,JRES+2
        ld b,4
jsn:    ld a,(hl)
        and 0Fh
        call hex1
        inc hl
        djnz jsn
        ld a,7
        ld b,36
        call rowcol
        ld a,(JRES+6)
        call jsdec8
        ld a,7
        ld b,48
        call rowcol
        ld a,(JRES+7)
        call jsdec8
        ld a,8
        ld b,36
        call rowcol
        ld hl,(JRES+8)
        call jsdec
        ld a,8
        ld b,48
        call rowcol
        ld hl,(JRES+0Ah)
        call jsdec
        ld a,9
        ld b,4
        call rowcol
        ld hl,jmnames
        ld a,(JRES+1)
        cpl
        and 3
        ld b,2
        call jflags

        ld a,0AAh
        ld (JRES+1Fh),a
        in a,(09h)
        bit 7,a
        jr z,jyesc
        bit 6,a
        jp nz,jyloop
        ld hl,0                 ; SPACE: the totals to 0
        ld (JRES+8),hl
        ld (JRES+0Ah),hl
        jp jyloop
jyesc:  in a,(09h)              ; wait for ESC to come up
        bit 7,a
        jr z,jyesc
        jp menu

; --- port 40h = C, then the nibble from register 0Eh to (HL)+
jnib:   ld a,c
        out (40h),a
        ld b,10                 ; about 30 us for the mouse to answer
jn1:    djnz jn1
        ld b,0Eh
        call opnr
        ld (hl),a
        inc hl
        ret

; --- HL -= A (signed)
jsub:   ld e,a
        ld d,0
        bit 7,a
        jr z,jsb1
        dec d
jsb1:   or a
        sbc hl,de
        ret

; --- A (signed) in decimal at DE, then spaces over what was there
jsdec8: ld l,a
        ld h,0
        bit 7,a
        jr z,jsdec
        dec h
; --- HL (signed) in decimal at DE, 7 characters
jsdec:  push de
        ld b,7
jsd0:   ld a,' '
        ld (de),a
        inc de
        djnz jsd0
        pop de
        bit 7,h
        jr z,jsd1
        ld a,'-'
        ld (de),a
        inc de
        xor a
        sub l
        ld l,a
        sbc a,a
        sub h
        ld h,a
jsd1:   jp decw

; --- B names of 6 characters at HL to DE, each after a '*' while its bit in A is 1, else a space
jflags: ld c,a
jf1:    ld a,' '
        rr c
        jr nc,jf2
        ld a,'*'
jf2:    ld (de),a
        inc de
        push bc
        ld bc,6
        ldir
        pop bc
        inc de
        djnz jf1
        ret

jynames: db "UP    DOWN  LEFT  RIGHT A     B     "
jmnames: db "LEFT  RIGHT "

m_jytitle: db "M88-Custom test disk - joystick and mouse", 0
m_jjoy: db "Joystick: 0Eh 0Fh", 0
m_jmouse: db "Mouse (PC-8872): the strobe on port 40h bit 6", 0
m_jnib: db "Nibbles from 0Eh              X           Y", 0
m_jtot: db "Totals, right and down        X           Y", 0
m_jhelp1: db "A joystick, or M88's mouse in joystick mode, shows on rows 2-3.", 0
m_jhelp2: db "The mouse shows below; the middle button turns M88's mouse on.", 0
m_jhelp3: db "SPACE: totals to 0   ESC: menu", 0
