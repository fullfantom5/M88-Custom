; ---------------------------------------------------------------------------
;  Page 7: text
;  The text screen's attributes as the CRTC draws them, for the eye (and a screenshot):
;    the eight colours, the same reversed, the decorations (reverse, blink, secret, underline,
;    overline, both), semigraphics, and the whole font, 00h-FFh.
;  Each row of BASIC's screen is 80 characters and 20 (column, attribute) pairs. In colour mode an
;  attribute with bit 3 set is a colour (bits 5-7: B R G, bit 4: semigraphics); otherwise it is a
;  decoration (bit 0 secret, 1 blink, 2 reverse, 4 overline, 5 underline). The pairs must be in
;  column order, one to a column; pairs past column 79 are never used.
;  BASIC leaves the CRTC in b/w attribute mode (no colours; bit 7 is semigraphics), so the page sets it
;  to colour mode with BASIC's own CRTC set-up, caught from its boot: RESET (51h = 00h), then CEh 93h
;  73h 38h and the mode, 13h (b/w, 20 attributes a row) or 53h (colour), then 43h and START DISPLAY (20h).
;  Those are the parameters of the 24 kHz 80x20 screen. Port 30h bit 1 makes all text white (BASIC sets
;  it; its copy is at E6C0h), so the page clears it. ESC puts both back.
;  BASIC's attributes are kept at B000h while the page is up and put back by ESC.
;    RES+DFh  AAh when the page is drawn
; ---------------------------------------------------------------------------

B30     equ 0E6C0h              ; N88-BASIC's copy of what it wrote to port 30h
TSAVE   equ 0B000h              ; BASIC's attributes of rows 0-19 (20 x 40 bytes)

textpage: di
        ld sp,0C000h
        ld hl,RES+9
        inc (hl)
        ld a,(tsaved)
        or a
        jr nz,tp1
        ld hl,TV+80             ; keep BASIC's attributes
        ld de,TSAVE
        ld c,20
tsv1:   push bc
        ld bc,40
        ldir
        ld bc,80
        add hl,bc
        pop bc
        dec c
        jr nz,tsv1
        ld a,1
        ld (tsaved),a
tp1:    ld a,53h                ; colour attributes
        call tcrtc
        ld a,(B30)
        and 0FDh                ; text in colour
        out (30h),a
        call cls
        ld hl,m_ttl
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RES+9)
        call hex2

        ; the attribute rows
        ld hl,tattrs
ta1:    ld a,(hl)
        cp 0FFh
        jr z,ta4
        inc hl
        ld b,80
        call rowcol             ; DE = the row's attributes
        ld b,20
ta2:    ld a,(hl)
        cp 0FFh
        jr z,ta3
        ld (de),a
        inc hl
        inc de
        ld a,(hl)
        ld (de),a
        inc hl
        inc de
        dec b
        jr ta2
ta3:    inc hl                  ; the rest: column 80, unused
        ld a,b
        or a
        jr z,ta1
ta3b:   ld a,80
        ld (de),a
        inc de
        xor a
        ld (de),a
        inc de
        djnz ta3b
        jr ta1

        ; the words
ta4:    ld hl,twords
tw1:    ld a,(hl)
        cp 0FFh
        jr z,tw2
        inc hl
        ld b,(hl)
        inc hl
        call rowcol
        call print
        inc hl                  ; past the 0
        jr tw1

        ; semigraphics 00h-3Fh, then the font, 64 characters a row
tw2:    ld a,8
        ld b,16
        call rowcol
        xor a
        call tchars
        ld c,0
        ld a,10
tw3:    push af
        ld b,16
        call rowcol
        ld a,c
        call tchars
        ld a,c
        add a,64
        ld c,a
        pop af
        inc a
        cp 14
        jr nz,tw3

        ld a,0AAh
        ld (RES+0DFh),a
tkey2:  call getkey
        cp ' '
        jp z,textpage
        cp 1Bh
        jr nz,tkey2
        ld de,TV+80             ; BASIC's attributes back
        ld hl,TSAVE
        ld c,20
trs1:   push bc
        ld bc,40
        ldir
        ex de,hl
        ld bc,80
        add hl,bc
        ex de,hl
        pop bc
        dec c
        jr nz,trs1
        xor a
        ld (tsaved),a
        ld a,13h                ; b/w attributes, as BASIC had them
        call tcrtc
        ld a,(B30)
        out (30h),a
        jp menu

; --- the CRTC set up as BASIC does, with mode byte A, starting in the vertical retrace
tcrtc:  ld c,a
tcr1:   in a,(40h)              ; wait for the end of a retrace, then the start of the next
        and 20h
        jr nz,tcr1
tcr2:   in a,(40h)
        and 20h
        jr z,tcr2
        xor a
        out (51h),a             ; RESET
        ld a,0CEh
        out (50h),a
        ld a,93h
        out (50h),a
        ld a,73h
        out (50h),a
        ld a,38h
        out (50h),a
        ld a,c
        out (50h),a
        ld a,43h
        out (51h),a
        ld a,20h                ; START DISPLAY
        out (51h),a
        ret

; --- 64 characters from A on at DE (C kept)
tchars: ld b,64
tc1:    ld (de),a
        inc a
        inc de
        djnz tc1
        ret

tsaved: db 0

; rows: row, then (column, attribute) pairs, FFh; FFh at the end
tattrs: db 0, 0,00h, 1,0E8h, 0FFh
        db 2, 0,00h, 1,0E8h, 15,08h, 23,28h, 31,48h, 39,68h, 47,88h, 55,0A8h, 63,0C8h, 71,0E8h, 0FFh
        db 4, 0,00h, 1,0E8h, 15,08h, 16,04h, 23,28h, 31,48h, 39,68h, 47,88h, 55,0A8h, 63,0C8h, 71,0E8h, 79,00h, 0FFh
        db 6, 0,00h, 1,0E8h, 25,04h, 32,00h, 34,02h, 39,00h, 43,01h, 49,00h, 52,20h, 57,00h, 61,10h, 65,00h
        db    70,30h, 74,00h, 0FFh
        db 8, 0,00h, 1,0E8h, 16,0F8h, 0FFh
        db 10, 0,00h, 1,0E8h, 0FFh
        db 11, 0,00h, 1,0E8h, 0FFh
        db 12, 0,00h, 1,0E8h, 0FFh
        db 13, 0,00h, 1,0E8h, 0FFh
        db 15, 0,00h, 1,0E8h, 0FFh
        db 0FFh

; words: row, column, text, 0; FFh at the end
twords: db 2, 2, "1 Colours", 0
        db 2, 16, "black   blue    red     magenta green   cyan    yellow  white", 0
        db 4, 2, "2 Reversed", 0
        db 4, 16, "black   blue    red     magenta green   cyan    yellow  white", 0
        db 6, 2, "3 Decorations", 0
        db 6, 16, "normal   reverse  blink    secret   under    over     both", 0
        db 8, 2, "4 Semigraphics", 0
        db 10, 2, "5 Font 00-3F", 0
        db 11, 2, "       40-7F", 0
        db 12, 2, "       80-BF", 0
        db 13, 2, "       C0-FF", 0
        db 15, 2, "(black is black on black; secret hides its word)   SPACE: again   ESC: menu", 0
        db 0FFh

m_ttl:  db "M88-Custom test disk - text", 0
