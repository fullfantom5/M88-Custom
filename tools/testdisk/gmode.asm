; ---------------------------------------------------------------------------
;  Page E: graphics display modes
;  Each plane gets its own pattern, so a screenshot shows which planes are shown and where:
;    blue (plane 0)   a solid block, bytes 4-23 of every line
;    red (plane 1)    a block of stripes, bytes 30-49 of every other line
;    green (plane 2)  a checked block, bytes 56-75 of every line
;  and every plane has a white frame at lines 0 and 199, so the edges of each plane can be seen.
;  The keys pick the mode with port 31h:
;    1 640x200 colour (19h)   2 640x200 b/w (09h)   3 640x400 b/w (08h)
;    4 each press sets the next value on port 53h (bits 1-3 hide planes 0-2 in b/w)
;  In 640x400 the blue plane is the top 200 lines and the red plane the bottom 200; green isn't shown.
;    IRES+80h  the last key; +81h port 31h; +82h port 53h; +9Eh runs; +9Fh AAh once the planes are drawn
; ---------------------------------------------------------------------------

GRES    equ IRES+80h

gmpage: di
        ld sp,0C000h
        ld hl,GRES+1Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,GRES
        ld b,30
gmclr:  ld (hl),0FFh
        inc hl
        djnz gmclr
        xor a
        ld (gm53),a
        call cls
        ld hl,m_gmtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(GRES+1Eh)
        call hex2
        ld hl,m_gmkeys
        ld de,TV+ROW*1+2
        call print
        ld hl,m_gmend
        ld de,TV+ROW*18+2
        call print

        xor a
        call jgclr
        ; blue: bytes 4-23 of lines 0-199
        out (5Ch),a
        ld hl,0C000h+4
        ld bc,0FFFFh            ; B = 0FFh pattern, C = 0FFh pattern
        call gmblk
        ; red: bytes 30-49 of the even lines
        out (5Dh),a
        ld hl,0C000h+30
        ld bc,0FF00h            ; even lines FFh, odd lines 00h
        call gmblk
        ; green: bytes 56-75, checked
        out (5Eh),a
        ld hl,0C000h+56
        ld bc,0AA55h
        call gmblk
        ; the frame: lines 0 and 199 in every plane
        ld c,5Ch
gmf1:   out (c),a
        ld hl,0C000h
        call gmline
        ld hl,0C000h+199*80
        call gmline
        inc c
        ld a,c
        cp 5Fh
        jr nz,gmf1
        out (5Fh),a
        ld a,0AAh
        ld (GRES+1Fh),a
        ld a,'1'
        jp gmset

; --- a block 20 bytes wide from HL down 200 lines: B on even lines, C on odd ones
gmblk:  ld e,100
gmb1:   push hl
        ld a,b
        call gmrow
        pop hl
        push de
        ld de,80
        add hl,de
        push hl
        ld a,c
        call gmrow
        pop hl
        add hl,de
        pop de
        dec e
        jr nz,gmb1
        ret
gmrow:  ld d,20
gmr1:   ld (hl),a
        inc hl
        dec d
        jr nz,gmr1
        ret
; --- a white line of 80 bytes at HL
gmline: ld b,80
gml1:   ld (hl),0FFh
        inc hl
        djnz gml1
        ret

gmkey:  call getkey
        cp 1Bh
        jp z,gmesc
        cp ' '
        jp z,gmpage
        cp '1'
        jr c,gmkey
        cp '5'
        jr nc,gmkey
gmset:  ld (GRES),a
        push af
        ld de,TV+ROW*17+2
        call clrfield
        ld de,TV+ROW*17+40
        call clrfield
        pop af
        cp '4'
        jr z,gmlay
        sub '1'
        ld e,a
        ld d,0
        ld hl,gm31tab
        add hl,de
        ld a,(hl)
        out (31h),a
        ld (GRES+1),a
        ld a,e
        add a,a
        ld e,a
        ld hl,gmmtab
        add hl,de
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        ld de,TV+ROW*17+2
        call print
        ld a,(GRES+1)
        call hex2
        jp gmkey

gmlay:  ld a,(gm53)
        ld e,a
        ld d,0
        ld hl,gm53tab
        add hl,de
        ld a,(hl)
        out (53h),a
        ld (GRES+2),a
        push af
        ld a,e
        inc a
        cp 8
        jr c,gml2
        xor a
gml2:   ld (gm53),a
        ld de,TV+ROW*17+2
        ld hl,m_gmlay
        call print
        pop af
        call hex2
        jp gmkey

; --- ESC: BASIC's screen back
gmesc:  xor a
        out (53h),a
        call jgclr
        ld a,(B31)
        out (31h),a
        jp menu

gm53:   db 0
gm31tab: db 19h, 09h, 08h
gmmtab: dw m_gmc200, m_gmb200, m_gmb400
gm53tab: db 00h, 02h, 04h, 08h, 06h, 0Ah, 0Ch, 0Eh

m_gmtitle: db "M88-Custom test disk - graphics display modes", 0
m_gmkeys: db "1 640x200 colour  2 640x200 b/w  3 640x400 b/w  4 next 53h", 0
m_gmc200: db "640x200 colour, 31h = ", 0
m_gmb200: db "640x200 b/w, 31h = ", 0
m_gmb400: db "640x400 b/w (blue plane on top, red below), 31h = ", 0
m_gmlay: db "53h = ", 0
m_gmend: db "SPACE: draw again   ESC: menu", 0
