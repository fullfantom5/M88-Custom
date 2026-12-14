; ---------------------------------------------------------------------------
;  Page 10 (key 0): text screen modes
;  80 x 20, 80 x 25, 40 x 20 and 40 x 25, set up as N88-BASIC's WIDTH does it (caught from BASIC
;  through the API): port 30h bit 0 (1: 80 columns); the DMA, channel 2 from F3C8h, 120 bytes a row
;  (count 895Fh for 20 rows, 8BB7h for 25); the CRTC: CEh, then 93h 73h 38h for 20 rows of 20 lines
;  with 2 rows of vertical retrace, or 98h 6Fh 58h for 25 rows of 16 lines with 3, then 13h.
;  In 40 columns the CRTC still reads 80 bytes a row and shows the even ones, twice as wide.
;  Each mode is drawn (a ruler on row 0, the row number at both ends of every row) and held for
;  60 frames counted with the 1/600 s clock. At 24 kHz a frame is (rows + retrace) x lines a row:
;  20 rows 440 lines, 56.42 a second: 638 ticks; 25 rows 448 lines, 55.41 a second: 650 (649.6).
;    RES+D0h  ticks in 60 frames for 80x20, 80x25, 40x20, 40x25 (2 bytes each)
;    RES+DEh  AAh when the run has finished
;  Afterwards keys 1-4 show a mode again until any key is pressed.
; ---------------------------------------------------------------------------

MR      equ RES+0D0h
MSAVE   equ 0B000h              ; BASIC's attributes, 25 rows of 40 bytes, while the page runs

mdpage: di
        ld sp,0C000h
        ld hl,RES+0Ch
        inc (hl)
        ld hl,MR
        ld b,15
mdclr:  ld (hl),0FFh
        inc hl
        djnz mdclr
        ld hl,TV+80             ; keep BASIC's attributes (row 19 has the function keys' reverse)
        ld de,MSAVE
        ld c,25
mdsv1:  push bc
        ld bc,40
        ldir
        ld bc,80
        add hl,bc
        pop bc
        dec c
        jr nz,mdsv1
        xor a
        ld (mdnum),a
md1:    ld a,(mdnum)            ; each mode in turn
        call mdset
        call mddraw
        ld b,4
        call waitfr
        call rtcon
        ld b,1
        call waitfr             ; start on a frame
        ld hl,0
        ld (ticks),hl
        ld b,60
        call waitfr
        call rtcoff
        call mdres              ; HL = its result's place
        ld de,(ticks)
        ld (hl),e
        inc hl
        ld (hl),d
        ld a,(mdnum)            ; the count on the last row, in this mode
        call mdlast
        ld hl,(ticks)
        ld de,mdline
        call decw
        ld hl,m_mdtk
mdl1:   ld a,(hl)
        ld (de),a
        inc hl
        inc de
        or a
        jr nz,mdl1
        ld hl,mdline
        call mdtext
        ld b,60
        call waitfr
        ld hl,mdnum
        inc (hl)
        ld a,(hl)
        cp 4
        jr nz,md1

        ; the summary, in BASIC's 80 x 20
mdsumm: xor a
        call mdset
        call mdrest
        call cls
        ld hl,m_mdtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RES+0Ch)
        call hex2
        xor a
        ld (mdnum),a
md2:    ld a,(mdnum)
        add a,2
        ld b,2
        call rowcol
        ld a,(mdnum)            ; "1 80 x 20"
        add a,'1'
        ld (de),a
        inc de
        inc de
        push de
        ld a,(mdnum)
        call mdent
        pop de
        ld bc,9
        ldir
        ld a,(mdnum)
        add a,2
        ld b,16
        call rowcol
        call mdres
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        push hl
        call decw
        ld hl,m_mdtk
        call print
        ld a,(mdnum)
        call mdent
        ld bc,11
        add hl,bc
        ld a,(hl)
        cp 25
        ld hl,m_md20
        jr nz,md2a
        ld hl,m_md25
md2a:   call print
        ld a,(mdnum)
        call mdent
        ld bc,9
        add hl,bc
        ld c,(hl)               ; the lowest count expected, less 512
        pop hl
        ld a,h
        cp 2
        jr nz,md2b
        ld a,l
        sub c
        cp 5                    ; up to 4 above it
        jr nc,md2b
        xor a
        jr md2c
md2b:   ld a,1
md2c:   ld (mdtmp),a
        ld a,(mdnum)
        add a,2
        ld b,a
        ld a,(mdtmp)
        or a
        ld a,b
        call qok
        ld hl,mdnum
        inc (hl)
        ld a,(hl)
        cp 4
        jp nz,md2

        ld a,0AAh
        ld (RES+0DEh),a
        ld hl,m_mdkeys
        ld de,TV+ROW*8+2
        call print
        ld hl,m_mdend
        ld de,TV+ROW*10+2
        call print
mdkey:  call getkey
        cp ' '
        jp z,mdpage
        cp 1Bh
        jr z,mdesc
        sub '1'
        jr c,mdkey
        cp 4
        jr nc,mdkey
        ld (mdnum),a            ; show that mode until any key is pressed
        call mdset
        call mddraw
        ld a,(mdnum)
        call mdlast
        ld hl,m_mdany
        call mdtext
mdk2:   call anykey
        jr z,mdk2
mdk3:   call anykey             ; and let go of it
        jr nz,mdk3
        jp mdsumm
mdesc:  xor a
        call mdset
        call mdrest
        jp menu

; --- BASIC's attributes back
mdrest: ld hl,MSAVE
        ld de,TV+80
        ld c,25
mdr1:   push bc
        ld bc,40
        ldir
        ex de,hl
        ld bc,80
        add hl,bc
        ex de,hl
        pop bc
        dec c
        jr nz,mdr1
        ret

; --- NZ while any key is down (ports 00h-0Eh)
anykey: ld c,0
ak1:    in a,(c)
        inc a                   ; FFh: none in this row
        ret nz
        inc c
        ld a,c
        cp 0Fh
        jr nz,ak1
        xor a
        ret

; --- HL = the entry of mode A in MDTAB (12 bytes each)
mdent:  add a,a
        add a,a                 ; x4
        ld l,a
        add a,a                 ; x8
        add a,l                 ; x12
        ld l,a
        ld h,0
        ld bc,mdtab
        add hl,bc
        ret

; --- HL = MR + 2 x MDNUM
mdres:  ld a,(mdnum)
        add a,a
        ld c,a
        ld b,0
        ld hl,MR
        add hl,bc
        ret

; --- mode A: port 30h, the DMA and the CRTC as BASIC sets them, from a vertical retrace
mdset:  call mdent
        ld bc,10
        add hl,bc
        ld a,(hl)
        ld (mdtmp),a            ; port 30h bit 0
        inc hl
        ld a,(hl)               ; the row count: 20 or 25
        ld hl,mdp20
        cp 25
        jr nz,mds1
        ld hl,mdp25
mds1:   in a,(40h)
        and 20h
        jr nz,mds1
mds2:   in a,(40h)
        and 20h
        jr z,mds2
        ld a,(B30)
        and 0FEh
        ld c,a
        ld a,(mdtmp)
        or c
        out (30h),a
        xor a
        out (51h),a             ; RESET
        ld a,0A0h
        out (68h),a             ; the DMA: channels off
        ld a,0C8h
        out (64h),a             ; channel 2 from F3C8h
        ld a,0F3h
        out (64h),a
        ld a,(hl)
        out (65h),a             ; its count, low
        inc hl
        ld a,(hl)
        out (65h),a             ; and high (8000h: read)
        inc hl
        ld a,0CEh
        out (50h),a
        ld b,3
mds3:   ld a,(hl)               ; the CRTC's bytes 2-4
        out (50h),a
        inc hl
        djnz mds3
        ld a,13h
        out (50h),a
        ld a,43h
        out (51h),a
        ld a,0E4h
        out (68h),a             ; channel 2 on
        ld a,20h                ; START DISPLAY
        out (51h),a
        ret

; --- mode MDNUM drawn: a ruler on row 0, the row number at both ends of each row, the name on row 1
mddraw: call cls
        ld a,(mdnum)
        call mdent
        ld bc,10
        add hl,bc
        ld a,(hl)               ; 1: 80 columns, 1 byte a column; 0: 40, 2 bytes
        or a
        ld bc,80*256+1
        jr nz,mdd1
        ld bc,40*256+2
mdd1:   ld a,b
        ld (mdcols),a
        ld a,c
        ld (mdstep),a
        inc hl
        ld a,(hl)
        ld (mdrows),a
        ld de,TV+80             ; every row gets row 0's attributes (plain)
        ld c,25
mdd2:   push bc
        ld hl,MSAVE
        ld bc,40
        ldir
        ld hl,80
        add hl,de
        ex de,hl
        pop bc
        dec c
        jr nz,mdd2
mdd3:   ld hl,TV                ; the ruler: 1234567890 across
        ld a,(mdcols)
        ld b,a
        ld c,'1'
mdd4:   ld (hl),c
        ld a,(mdstep)
        add a,l
        ld l,a
        jr nc,mdd5
        inc h
mdd5:   inc c
        ld a,c
        cp '9'+1
        jr nz,mdd6
        ld c,'0'
mdd6:   djnz mdd4
        ld a,1                  ; rows 1 to the last: the number at both ends
        ld (mdr),a
mdd7:   ld a,(mdr)
        ld b,0
        call rowcol
        call mdnum2
        ld a,(mdr)
        ld b,0
        call rowcol
        ld a,(mdcols)           ; the last two columns
        sub 2
        ld l,a
        ld a,(mdstep)
        dec a
        jr z,mdd8
        sla l
mdd8:   ld h,0
        add hl,de
        ex de,hl
        call mdnum2
        ld hl,mdr
        inc (hl)
        ld a,(mdrows)
        cp (hl)
        jr nz,mdd7
        ld a,(mdnum)            ; the mode's name on row 1
        call mdent
        ld de,mdline
        ld bc,9
        ldir
        xor a
        ld (de),a
        ld a,1
        ld (mdr),a
        ld hl,mdline
        jp mdtext

; --- the row number MDR as two digits at DE, MDSTEP apart
mdnum2: ld a,(mdr)
        ld b,'0'-1
mdn1:   inc b
        sub 10
        jr nc,mdn1
        add a,'0'+10
        ld c,a
        ld a,b
        ld (de),a
        ld a,(mdstep)
        add a,e
        ld e,a
        jr nc,mdn2
        inc d
mdn2:   ld a,c
        ld (de),a
        ret

; --- MDR = the last row of mode A
mdlast: call mdent
        ld bc,11
        add hl,bc
        ld a,(hl)
        dec a
        ld (mdr),a
        ret

; --- the text at HL on row MDR from column 4 of the screen (every other byte in 40 columns)
mdtext: push hl
        ld a,(mdstep)
        add a,a
        add a,a
        ld b,a
        ld a,(mdr)
        call rowcol
        pop hl
        ld a,(mdstep)
        ld c,a
mdt1:   ld a,(hl)
        or a
        ret z
        ld (de),a
        inc hl
        ld a,c
        add a,e
        ld e,a
        jr nc,mdt1
        inc d
        jr mdt1

mdnum:  db 0
mdr:    db 0
mdrows: db 0
mdcols: db 0
mdstep: db 0
mdtmp:  db 0
mdline: ds 32

; the DMA count (low, high), then the CRTC's bytes 2, 3, 4
mdp20:  db 5Fh, 89h, 93h, 73h, 38h
mdp25:  db 0B7h, 8Bh, 98h, 6Fh, 58h

; per mode, 12 bytes: the name (9 characters), the lowest count expected less 512, port 30h bit 0, rows
mdtab:  db "80 x 20  ", 124, 1, 20
        db "80 x 25  ", 136, 1, 25
        db "40 x 20  ", 124, 0, 20
        db "40 x 25  ", 136, 0, 25

m_mdtitle: db "M88-Custom test disk - text screen modes", 0
m_mdtk: db " ticks in 60 frames", 0
m_md20: db " (expect 636-640)", 0
m_md25: db " (expect 648-652)", 0
m_mdany: db "  any key: back", 0
m_mdkeys: db "1-4: show that mode again (any key comes back)", 0
m_mdend: db "Done. Results at E0D0h.   SPACE: run again   ESC: menu", 0
