; ---------------------------------------------------------------------------
;  Page 5: screen
;  The graphics memory: its three planes behind ports 5Ch-5Fh, and the V2 ALU (ports 32h, 34h, 35h).
;  Then colour bars in the eight colours of the palette, on graphics lines 100-149.
;  Both bank switching and the ALU map the graphics memory over C000h-FFFFh, where the program, the
;  results and the text screen are, so that code is copied to B000h and runs there (GV: below).
;    RES+80h  port 5Ch read after OUT 5Ch/5Dh/5Eh/5Fh (4 bytes; F9 FA FC F8)
;    RES+84h  C000h in planes B R G after writing 55h AAh 0Fh, then in main RAM (4; 55 AA 0F F3)
;    RES+88h  ALU compare reads of C000h for colours 1 2 5 6 (4; 0C C0 30 03)
;    RES+8Ch  C000h-C003h, planes B R G of each (12 bytes). C000h starts B 00, R FF, G 0F and gets
;             an ALU write of 3Ch with B set, R reset, G invert (3C C3 33); then, with C000h read
;             into the ALU latch, write mode 1 copies it to C001h (3C C3 33), mode 2 its R to the
;             B plane of C002h (C3 00 00), mode 3 its B to the R plane of C003h (00 3C 00)
;    RES+98h  port 32h as BASIC left it (information)
;    RES+9Fh  AAh when the run has finished
; ---------------------------------------------------------------------------

GV      equ 0B000h              ; where the graphics memory code runs
GR      equ 0B800h              ; its results, copied to RES+80h afterwards
NSCR    equ 25

scrpage: di
        ld sp,0C000h
        ld hl,RES+7
        inc (hl)
        ld hl,RES+80h
        ld b,32
vsclr:   ld (hl),0FFh
        inc hl
        djnz vsclr
        call cls
        ld hl,m_vtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RES+7)
        call hex2

        ld hl,gvsrc
        ld de,GV
        ld bc,gvend-GV
        ldir
        call gvtest
        ld hl,GR
        ld de,RES+80h
        ld bc,NSCR
        ldir

        ; the checks
        ld hl,stab
sc1:    ld a,(hl)
        cp 0FFh
        jr z,sc5
        ld (srow),a
        ld b,2
        call rowcol
        inc hl
        ld c,(hl)
        inc hl
        ld b,(hl)
        inc hl
        push hl
        ld h,b
        ld l,c
        call print
        pop hl
        ld a,(hl)               ; offset from RES+80h
        inc hl
        ld b,(hl)               ; bytes
        inc hl
        push hl
        ld (soff),a
        ld a,b
        ld (scnt),a
        ld a,(srow)
        ld b,32
        call rowcol
        ld hl,RES+80h
        ld a,(soff)
        ld c,a
        ld b,0
        add hl,bc
        ld a,(scnt)
        ld b,a
sc2:    ld a,(hl)
        call hex2
        inc de
        inc hl
        djnz sc2
        ld hl,sexp              ; compare
        ld a,(soff)
        ld c,a
        ld b,0
        add hl,bc
        push hl
        ld hl,RES+80h
        add hl,bc
        pop bc                  ; BC = expected, HL = found
        ld a,(scnt)
        ld (stmp),a
sc3:    ld a,(bc)
        cp (hl)
        jr nz,sc4
        inc bc
        inc hl
        ld a,(stmp)
        dec a
        ld (stmp),a
        jr nz,sc3
sc4:    push af                 ; Z: all matched
        ld a,(srow)
        ld b,70
        call rowcol
        pop af
        ld hl,w_ok
        jr z,sc4b
        ld hl,w_wrong
sc4b:   call print
        pop hl
        jr sc1

sc5:    ld hl,m_s32
        ld de,TV+ROW*7+2
        call print
        ld de,TV+ROW*7+32
        ld a,(RES+98h)
        call hex2

        ; colour bars
        ld hl,m_sbars
        ld de,TV+ROW*9+2
        call print
        ld a,19h                ; colour, graphics shown, 200 lines
        out (31h),a
        xor a
        out (53h),a             ; every plane shown
        call spal
        call gvbars
        ld hl,m_scols
        ld de,TV+ROW*15
        call print

        ld a,0AAh
        ld (RES+9Fh),a
        ld hl,m_vend
        ld de,TV+ROW*17+2
        call print
vskey:   call getkey
        cp ' '
        jp z,scrpage
        cp 1Bh
        jr nz,vskey
        call gvclr
        jp menu

; --- DE = the text screen at row A, column B (HL kept)
rowcol: push hl
        ld l,a
        ld h,0
        add hl,hl
        add hl,hl
        add hl,hl               ; x8
        ld d,h
        ld e,l
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl               ; x128
        or a
        sbc hl,de               ; x120
        ld e,b
        ld d,0
        add hl,de
        ld de,TV
        add hl,de
        ex de,hl
        pop hl
        ret

; --- the palette: colour n is n (B bit 0, R bit 1, G bit 2), digital or analog as port 32h says
spal:   ld a,(RES+98h)
        and 20h
        ld e,a
        ld c,54h
        ld b,0
sp1:    ld a,e
        or a
        jr nz,sp2
        out (c),b
        jr sp3
sp2:    ld d,0
        bit 0,b
        jr z,sp2a
        ld d,07h
sp2a:   bit 1,b
        jr z,sp2b
        ld a,d
        or 38h
        ld d,a
sp2b:   out (c),d
        ld d,40h
        bit 2,b
        jr z,sp2c
        ld d,47h
sp2c:   out (c),d
sp3:    inc c
        inc b
        ld a,b
        cp 8
        jr nz,sp1
        ret

srow:   db 0
soff:   db 0
scnt:   db 0
stmp:   db 0

stab:   db 2
        dw m_v1
        db 00h, 4
        db 3
        dw m_v2
        db 04h, 4
        db 4
        dw m_v3
        db 0Ch, 3
        db 5
        dw m_v4
        db 08h, 4
        db 6
        dw m_v5
        db 0Fh, 9
        db 0FFh

sexp:   db 0F9h, 0FAh, 0FCh, 0F8h
        db 55h, 0AAh, 0Fh, 0F3h
        db 0Ch, 0C0h, 30h, 03h
        db 3Ch, 0C3h, 33h
        db 3Ch, 0C3h, 33h
        db 0C3h, 00h, 00h
        db 00h, 3Ch, 00h

m_vtitle: db "M88-Custom test disk - screen", 0
m_v1:   db "1 Port 5Ch after OUT 5C-5F", 0
m_v2:   db "2 Planes B R G, then main RAM", 0
m_v3:   db "3 ALU set / reset / invert", 0
m_v4:   db "4 ALU compare (1 2 5 6)", 0
m_v5:   db "5 ALU latch: copy, R>B, B>R", 0
m_s32:  db "  Port 32h as BASIC left it", 0
m_sbars: db "Colour bars, graphics lines 100-149 (palette 0-7):", 0
m_scols: db " black     blue      red       magenta   green     cyan      yellow    white", 0
m_vend: db "Done. Results at E080h.   SPACE: run again   ESC: menu", 0

; ---------------------------------------------------------------------------
;  GV: runs at B000h, with C000h-FFFFh switched to the graphics memory. Interrupts are off and the
;  stack is below C000h; every routine switches main RAM back in before it returns.
gvsrc:
        phase GV

gvtest: in a,(32h)
        ld (GR+18h),a
        and 0BFh                ; start with the ALU off
        ld (p32),a
        out (32h),a
        xor a
        out (35h),a
        ld hl,GR
        out (5Ch),a             ; 1: which bank port 5Ch reports
        in a,(5Ch)
        ld (hl),a
        inc hl
        out (5Dh),a
        in a,(5Ch)
        ld (hl),a
        inc hl
        out (5Eh),a
        in a,(5Ch)
        ld (hl),a
        inc hl
        out (5Fh),a
        in a,(5Ch)
        ld (hl),a
        inc hl

        out (5Ch),a             ; 2: each plane keeps its own byte; main RAM is left alone
        ld a,55h
        ld (0C000h),a
        out (5Dh),a
        ld a,0AAh
        ld (0C000h),a
        out (5Eh),a
        ld a,0Fh
        ld (0C000h),a
        out (5Ch),a
        ld a,(0C000h)
        ld (hl),a
        inc hl
        out (5Dh),a
        ld a,(0C000h)
        ld (hl),a
        inc hl
        out (5Eh),a
        ld a,(0C000h)
        ld (hl),a
        inc hl
        out (5Fh),a
        ld a,(0C000h)
        ld (hl),a
        inc hl

        out (5Ch),a             ; 3: C000h B 00, R FF, G 0F; C001h-C003h 0
        xor a
        call gset
        out (5Dh),a
        ld a,0FFh
        call gset
        out (5Eh),a
        ld a,0Fh
        call gset
        ld a,(p32)
        or 40h                  ; the ALU on
        out (32h),a
        ld a,41h                ; B set, R reset, G invert
        out (34h),a
        ld a,80h                ; write mode 0, compare colour 0
        out (35h),a
        ld a,3Ch
        ld (0C000h),a
        ld a,81h                ; compare colours 1 2 5 6
        call gcmp
        ld a,82h
        call gcmp
        ld a,85h
        call gcmp
        ld a,86h
        call gcmp
        ld a,90h                ; mode 1: the latch to all three planes
        out (35h),a
        ld a,(0C000h)
        ld (0C001h),a
        ld a,0A0h               ; mode 2: the latch's R to the B plane
        out (35h),a
        ld a,(0C000h)
        ld (0C002h),a
        ld a,0B0h               ; mode 3: the latch's B to the R plane
        out (35h),a
        ld a,(0C000h)
        ld (0C003h),a
        xor a
        out (35h),a
        ld a,(p32)
        out (32h),a
        ld de,0C000h            ; read C000h-C003h back plane by plane
        ld c,4
gt1:    out (5Ch),a
        ld a,(de)
        ld (hl),a
        inc hl
        out (5Dh),a
        ld a,(de)
        ld (hl),a
        inc hl
        out (5Eh),a
        ld a,(de)
        ld (hl),a
        inc hl
        inc de
        dec c
        jr nz,gt1
        out (5Fh),a
        ret

gset:   ld (0C000h),a
        xor a
        ld (0C001h),a
        ld (0C002h),a
        ld (0C003h),a
        ret

gcmp:   out (35h),a
        ld a,(0C000h)
        ld (hl),a
        inc hl
        ret

; --- all three planes cleared, then the bars: colour n at bytes 10n-10n+9 of lines 100-149
gvbars: call gvclr
        ld hl,bartab
gb1:    ld a,(hl)               ; the plane's port, 0 at the end
        or a
        jr z,gb6
        ld c,a
        out (c),a
        inc hl
        ld e,(hl)               ; its bit of the colour
        inc hl
        push hl
        ld hl,0C000h + 100*80
        ld d,50
gb2:    ld c,0
gb3:    ld a,c
        and e
        jr z,gb4
        ld a,0FFh
gb4:    ld b,10
gb5:    ld (hl),a
        inc hl
        djnz gb5
        inc c
        ld a,c
        cp 8
        jr nz,gb3
        dec d
        jr nz,gb2
        pop hl
        jr gb1
gb6:    out (5Fh),a
        ret

gvclr:  ld c,5Ch
gc1:    out (c),a
        push bc
        ld hl,0C000h
        ld de,0C001h
        ld bc,3FFFh
        ld (hl),0
        ldir
        pop bc
        inc c
        ld a,c
        cp 5Fh
        jr nz,gc1
        out (5Fh),a
        ret

bartab: db 5Ch, 1, 5Dh, 2, 5Eh, 4, 0
p32:    db 0

gvend:
        dephase
