; ---------------------------------------------------------------------------
;  Page 9: the kanji ROMs
;  Level 1 at ports E8h/E9h, level 2 at ECh/EDh. OUT E8h (ECh) sets bits 0-7 of a word address and
;  OUT E9h (EDh) bits 8-15; IN E9h (EDh) gives the left 8 dots of that line of a glyph, IN E8h (ECh)
;  the right 8. A glyph is 16 words: address = glyph x 16 + line. Reading doesn't move the address.
;  Glyph numbers from JIS (row r, column c, 21h-7Eh), as the ROMs are laid out:
;    rows 21h-2Fh (level 1) and 70h-73h (level 2): (c & 60h) x 8 + (r & 7) x 32 + (c & 1Fh)
;    kanji, rows 30h-4Fh (level 1) and 50h-6Fh (level 2): (c & 60h) x 32 + (r & 1Fh) x 32 + (c & 1Fh)
;    RES+C0h  level 1: the AND of all 128 KB (FFh: no ROM), then the byte sum (2 bytes, low first)
;    RES+C3h  level 2: the same
;    RES+C6h  the address latches: 00h, or bit 0 OUT E8h alone lost the high byte, bit 1 OUT E9h
;             alone lost the low byte, bit 2 level 2's address moved level 1's, bit 3 a read moved it
;    RES+C7h  line 0 of 漢 (3441h) as read: left, right (information)
;    RES+CFh  AAh when the run has finished
;  Then two strings are drawn on the graphics screen through the mapping above, so the screen shows
;  whether the glyphs are the right ones: 漢字ＲＯＭテスト 亜 腕 (level 1), 弌尸攫瀁燹縟諡陞陝鯆鵝龠 (level 2).
; ---------------------------------------------------------------------------

KJR     equ RES+0C0h
JSUM1   equ 0823h               ; the byte sums of the usual dumps (every machine in M88-Custom's
JSUM2   equ 0F85Ah              ; bios folder has the same KANJI1.ROM and KANJI2.ROM)

kjpage: di
        ld sp,0C000h
        ld hl,RES+0Bh
        inc (hl)
        ld hl,KJR
        ld b,16
jclr1:  ld (hl),0FFh
        inc hl
        djnz jclr1
        call cls
        call jgclr
        ld hl,m_jtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RES+0Bh)
        call hex2
        ld hl,m_jwait
        ld de,TV+ROW*7+2
        call print

        ; 1, 2: every byte of each ROM
        ld c,0E8h
        call jsum
        ld a,e
        ld (KJR),a
        ld (KJR+1),hl
        ld c,0ECh
        call jsum
        ld a,e
        ld (KJR+3),a
        ld (KJR+4),hl
        ld de,TV+ROW*7+2
        call clrfield
        ld a,2
        ld hl,m_j1
        ld de,KJR
        ld (jptr),de
        ld bc,JSUM1
        call jshow
        ld a,3
        ld hl,m_j2
        ld de,KJR+3
        ld (jptr),de
        ld bc,JSUM2
        call jshow

        ; 3: the address latches
        xor a
        ld (jflag),a
        ld c,0E8h
        ld hl,0A810h            ; 漢 (glyph A81h), line 0
        call jset
        call jrd
        ld (jv1),de
        ld a,d
        ld (KJR+7),a
        ld a,e
        ld (KJR+8),a
        call jrd                ; again: the same
        ld b,08h
        call jsame
        ld a,11h                ; OUT E8h alone (line 1), then back to line 0: the high byte stays
        out (0E8h),a
        call jrd
        ld a,10h
        out (0E8h),a
        call jrd
        ld b,01h
        call jsame
        xor a                   ; OUT E9h alone, then back: the low byte stays
        out (0E9h),a
        call jrd
        ld a,0A8h
        out (0E9h),a
        call jrd
        ld b,02h
        call jsame
        ld c,0ECh               ; level 2 elsewhere; level 1 still at 漢
        ld hl,4010h
        call jset
        call jrd
        ld c,0E8h
        call jrd
        ld b,04h
        call jsame
        ld a,(jflag)
        ld (KJR+6),a
        ld a,4
        ld hl,m_j3
        call qlabel
        ld a,(KJR+6)
        call hex2
        ld hl,m_j3b
        call print
        ld a,(KJR+7)
        call hex2
        ld a,(KJR+8)
        call hex2
        ld a,(KJR+6)
        or a
        ld a,4
        call qok

        ; the strings
        ld hl,m_jdrawn
        ld de,TV+ROW*10+2
        call print
        ld hl,m_jl1
        ld de,TV+ROW*12+2
        call print
        ld hl,m_jl2
        ld de,TV+ROW*15+2
        call print
        ld a,(0E6C2h)           ; graphics shown (BASIC's copy of port 31h)
        or 08h
        out (31h),a
        xor a
        out (53h),a             ; every plane shown
        in a,(32h)
        and 0BFh                ; the ALU off
        out (32h),a
        ld hl,jstr1
        ld de,0C000h + 120*80 + 14
        ld a,1
        ld c,0E8h
        call jdraw
        ld hl,jstr2
        ld de,0C000h + 150*80 + 14
        ld a,2
        ld c,0ECh
        call jdraw

        ld a,0AAh
        ld (RES+0CFh),a
        ld hl,m_jend
        ld de,TV+ROW*18+2
        call print
jkey:   call getkey
        cp ' '
        jp z,kjpage
        cp 1Bh
        jr nz,jkey
        call jgclr
        ld a,(0E6C2h)
        out (31h),a
        jp menu

; --- line 1 or 2: label HL on row A; JPTR = AND, sum; BC = the usual dump's sum
jshow:  push af
        push bc
        call qlabel
        pop bc
        ld hl,(jptr)
        ld a,(hl)
        inc a
        jr nz,jsh1
        ld hl,m_jnone           ; every byte FFh: no ROM
        call print
        pop af
        ld b,70
        call rowcol
        ld hl,m_jnone2
        jp print
jsh1:   push bc
        ld hl,m_jsum
        call print
        ld hl,(jptr)
        inc hl
        ld c,(hl)
        inc hl
        ld b,(hl)               ; BC = the sum
        ld a,b
        call hex2
        ld a,c
        call hex2
        ld a,'h'
        ld (de),a
        inc de
        pop hl                  ; HL = the usual sum
        or a
        sbc hl,bc
        jr nz,jsh2
        ld hl,m_jknown
        call print
jsh2:   pop af
        cp a                    ; Z: OK
        jp qok

; --- the ROM at port C: E = the AND of all its bytes, HL = their sum
jsum:   ld hl,0
        ld e,0FFh
        ld d,0
js1:    inc c
        out (c),d               ; address bits 8-15
        dec c
        ld b,0
js2:    out (c),b               ; address bits 0-7
        in a,(c)                ; right
        and e
        ld e,a
        in a,(c)
        add a,l
        ld l,a
        jr nc,js3
        inc h
js3:    inc c
        in a,(c)                ; left
        and e
        ld e,a
        in a,(c)
        add a,l
        ld l,a
        jr nc,js4
        inc h
js4:    dec c
        inc b
        jr nz,js2
        inc d
        jr nz,js1
        ret

; --- address HL to the ROM at port C
jset:   out (c),l
        inc c
        out (c),h
        dec c
        ret

; --- D = left, E = right, from the ROM at port C
jrd:    inc c
        in d,(c)
        dec c
        in e,(c)
        ret

; --- unless DE is JV1, bit B into JFLAG
jsame:  ld hl,(jv1)
        or a
        sbc hl,de
        ret z
        ld a,(jflag)
        or b
        ld (jflag),a
        ret

; --- HL = the word address of line 0 of JIS D (row) E (column) in level A (1 or 2)
jaddr:  ld b,a
        ld a,d
        cp 70h
        jr nc,ja2
        cp 30h
        jr c,ja2
        dec b                   ; kanji: (c & 60h) | (row & 1Fh), row from 50h in level 2
        jr z,ja1
        sub 50h
ja1:    and 1Fh
        ld h,a
        ld a,e
        and 60h
        or h
        jr ja3
ja2:    ld a,e                  ; the other rows: (c & 60h) / 4 | (row & 7)
        and 60h
        rrca
        rrca
        ld h,a
        ld a,d
        and 07h
        or h
ja3:    add a,a                 ; glyph = A x 32 + (c & 1Fh); address = glyph x 16
        ld h,a
        ld a,e
        and 10h
        jr z,ja4
        inc h
ja4:    ld a,e
        add a,a
        add a,a
        add a,a
        add a,a
        ld l,a
        ret

; --- draw the JIS string at HL (row, column; 0 ends) from the ROM at port C, level A, into all
;     three graphics planes (white), 16 lines from graphics address DE
jdraw:  ld (jlev),a
        ld a,c
        ld (jport),a
        ld (jscr),de
jdr1:   ld a,(hl)
        or a
        ret z
        ld d,a
        inc hl
        ld e,(hl)
        inc hl
        push hl
        ld a,(jlev)
        call jaddr
        ld a,(jport)
        ld c,a
        ld de,(jscr)
        ld b,16
jdr2:   call jset
        call jrd16
        push hl
        ld hl,80
        add hl,de
        ex de,hl
        pop hl
        inc l
        djnz jdr2
        ld hl,(jscr)
        inc hl
        inc hl
        ld (jscr),hl
        pop hl
        jr jdr1

; --- one line of a glyph from port C to (DE) and (DE+1) in planes B R G
jrd16:  push bc
        push de
        call jrd
        ld b,d
        ld (jright),de
        pop de
        ld c,5Ch
jw1:    out (c),a
        ld a,b
        ld (de),a
        inc de
        ld a,(jright)
        ld (de),a
        dec de
        inc c
        ld a,c
        cp 5Fh
        jr nz,jw1
        out (5Fh),a             ; main RAM back
        pop bc
        ret

; --- the three graphics planes cleared
jgclr:  ld c,5Ch
jg1:    out (c),a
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
        jr nz,jg1
        out (5Fh),a
        ret

jflag:  db 0
jptr:   dw 0
jv1:    dw 0
jlev:   db 0
jport:  db 0
jscr:   dw 0
jright: dw 0

;  漢字ＲＯＭテスト　亜　腕
jstr1:  db 34h,41h, 3Bh,7Ah, 23h,52h, 23h,4Fh, 23h,4Dh, 25h,46h, 25h,39h, 25h,48h
        db 21h,21h, 30h,21h, 21h,21h, 4Fh,53h, 0
;  弌尸攫瀁燹縟諡陞陝鯆鵝龠: the first of level 2, one from each part, the last
jstr2:  db 50h,21h, 55h,79h, 5Ah,3Ch, 5Fh,47h, 60h,21h, 65h,55h, 6Bh,6Bh, 6Fh,7Eh
        db 70h,21h, 72h,44h, 73h,21h, 73h,7Eh, 0

m_jtitle: db "M88-Custom test disk - kanji ROM", 0
m_jwait: db "Reading both ROMs (2 x 128 KB)...", 0
m_j1:   db "1 Level 1 (ports E8h E9h)", 0
m_j2:   db "2 Level 2 (ports ECh EDh)", 0
m_j3:   db "3 Address latches", 0
m_j3b:  db "   line 0 of 3441h: ", 0
m_jsum: db "sum ", 0
m_jknown: db ", the usual dump", 0
m_jnone: db "every byte FFh: no ROM", 0
m_jnone2: db "NONE", 0
m_jdrawn: db "Drawn from the ROMs through the JIS mapping:", 0
m_jl1:  db "Level 1", 0
m_jl2:  db "Level 2", 0
m_jend: db "Done. Results at E0C0h.   SPACE: run again   ESC: menu", 0
