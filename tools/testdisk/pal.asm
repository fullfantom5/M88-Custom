; ---------------------------------------------------------------------------
;  Page D: palette and layers
;  Eight bars of graphics colours 0-7 over lines 40-159, then the keys change how they're shown:
;    1 the digital palette (port 32h bit 5 = 0): 54h-5Bh = 0-7
;    2-5 the analog palette (32h bit 5 = 1): ramps of grey, red, green and blue, levels 0-7 for colours 0-7
;        (a write with bit 6 = 0 sets blue (bits 0-2) and red (bits 3-5), with bit 6 = 1 green)
;    6 b/w graphics (31h bit 4 = 0): each press sets the next background colour with port 52h (bits 4-6: B R G)
;    7 each press sets the next layer value on port 53h (bit 0 text off, bits 1-3 planes 0-2 off in b/w)
;  The API's /video shows the palette, the background and the ports. The code runs below C000h, so it can
;  draw while the graphics planes are switched in.
;    IRES+60h  the last key; +61h port 52h; +62h port 53h; +7Eh runs; +7Fh AAh once the bars are drawn
; ---------------------------------------------------------------------------

PRES    equ IRES+60h

plpage: di
        ld sp,0C000h
        ld hl,PRES+1Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,PRES
        ld b,30
plclr:  ld (hl),0FFh
        inc hl
        djnz plclr
        ld a,70h                ; the first press of 6 gives background 0
        ld (pl52),a
        xor a
        ld (pl53),a
        in a,(32h)              ; BASIC's (A9h: the analog palette), put back on ESC
        ld (pl32),a
        call cls
        ld hl,m_pltitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(PRES+1Eh)
        call hex2
        ld hl,m_plkeys
        ld de,TV+ROW*1+2
        call print
        ld hl,m_plnames
        ld de,TV+ROW*16
        call print
        ld hl,m_plend
        ld de,TV+ROW*18+2
        call print

        ; the bars: colour i over bytes i*10 to i*10+9 of lines 40-159, in each plane
        xor a
        call jgclr
        ld c,5Ch                ; B, R, G
        ld e,1                  ; this plane's bit of the colour
plb1:   out (c),a
        ld hl,0C000h + 40*80
        ld d,120
plb2:   ld b,0                  ; colour
plb3:   ld a,b
        and e
        jr z,plb4
        ld a,0FFh
plb4:   push bc
        ld b,10
plb5:   ld (hl),a
        inc hl
        djnz plb5
        pop bc
        inc b
        ld a,b
        cp 8
        jr nz,plb3
        dec d
        jr nz,plb2
        sla e
        inc c
        ld a,c
        cp 5Fh
        jr nz,plb1
        out (5Fh),a
        ld a,0AAh
        ld (PRES+1Fh),a
        ld a,'1'
        jp plset

plkey:  call getkey
        cp 1Bh
        jp z,plesc
        cp ' '
        jp z,plpage
        cp '1'
        jr c,plkey
        cp '8'
        jr nc,plkey
plset:  ld (PRES),a
        push af
        ld de,TV+ROW*17+2
        call clrfield
        pop af
        sub '1'
        jp z,pldig
        cp 5
        jp z,plbw
        cp 6
        jp z,pllay
        ; 2-5: an analog ramp; A = 1 grey, 2 red, 3 green, 4 blue
        ld (plramp),a
        ld a,19h                ; colour graphics, as BASIC left it
        out (31h),a
        call pl32a
        ld c,54h
        ld b,0                  ; level
plr1:   ld a,(plramp)
        ld d,0                  ; blue
        ld e,0                  ; red
        ld h,0                  ; green
        cp 1
        jr nz,plr2
        ld d,b
        ld e,b
        ld h,b
plr2:   cp 2
        jr nz,plr3
        ld e,b
plr3:   cp 3
        jr nz,plr4
        ld h,b
plr4:   cp 4
        jr nz,plr5
        ld d,b
plr5:   ld a,e
        add a,a
        add a,a
        add a,a
        or d
        out (c),a               ; blue and red
        ld a,h
        or 40h
        out (c),a               ; green
        inc c
        inc b
        ld a,b
        cp 8
        jr nz,plr1
        ld a,(plramp)
        dec a
        add a,a
        ld e,a
        ld d,0
        ld hl,plrtab
        add hl,de
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        jr plshow

pldig:  ld a,19h
        out (31h),a
        call pl32d
        ld hl,m_pldig
        jr plshow

plbw:   ld a,09h                ; b/w graphics, 200 lines
        out (31h),a
        call pl32d
        ld a,(pl52)
        add a,10h
        and 70h
        ld (pl52),a
        out (52h),a
        ld (PRES+1),a
        ld de,TV+ROW*17+2
        ld hl,m_plbw
        call print
        ld a,(pl52)
        call hex2
        jr plkey2

pllay:  ld a,(pl53)
        ld e,a
        ld d,0
        ld hl,pl53tab
        add hl,de
        ld a,(hl)
        out (53h),a
        ld (PRES+2),a
        push af
        ld a,e
        inc a
        cp 6
        jr c,pll1
        xor a
pll1:   ld (pl53),a
        ld de,TV+ROW*17+2
        ld hl,m_pllay
        call print
        pop af
        call hex2
        jr plkey2

plshow: ld de,TV+ROW*17+2
        call print
plkey2: jp plkey

; --- port 32h with bit 5 set (analog palette) / clear (digital), the other bits as found
pl32a:  in a,(32h)
        or 20h
        out (32h),a
        ret
pl32d:  in a,(32h)
        and 0DFh
        out (32h),a
        ld c,54h                ; the digital palette: colour i = i
        xor a
pld1:   out (c),a
        inc c
        inc a
        cp 8
        jr nz,pld1
        ret

; --- ESC: BASIC's screen back
plesc:  call pl32d
        ld a,(pl32)
        out (32h),a
        xor a
        out (52h),a
        out (53h),a
        call jgclr
        ld a,(B31)
        out (31h),a
        jp menu

pl52:   db 0
pl32:   db 0
pl53:   db 0
plramp: db 0
pl53tab: db 00h, 01h, 02h, 04h, 08h, 0Eh
plrtab: dw m_plgrey, m_plred, m_plgreen, m_plblue

m_pltitle: db "M88-Custom test disk - palette and layers", 0
m_plkeys: db "1 digital  2-5 analog grey/red/green/blue  6 b/w, next 52h  7 next 53h", 0
m_plnames: db "    0         1         2         3         4         5         6         7", 0
m_pldig: db "Digital palette: 54h-5Bh = 0-7", 0
m_plgrey: db "Analog: grey, levels 0-7", 0
m_plred: db "Analog: red, levels 0-7", 0
m_plgreen: db "Analog: green, levels 0-7", 0
m_plblue: db "Analog: blue, levels 0-7", 0
m_plbw: db "b/w graphics, 52h = ", 0
m_pllay: db "53h = ", 0
m_plend: db "SPACE: draw again   ESC: menu", 0
