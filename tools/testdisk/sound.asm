; ---------------------------------------------------------------------------
;  Page 2: sound
;  Checks the sound chip at 44h (YM2203 OPN, or YM2608 OPNA) from inside the machine, measuring time
;  with the chip's own timers so the results don't depend on the CPU clock or the monitor:
;    RES+20h  the chip: 00h OPN, 01h OPNA (register FFh), FFh none
;    RES+21h  SSG registers 0-0Dh that didn't read back as written (expect 0)
;    RES+22h  timer A overflows during 4 of timer B (A = 16 units, B = 16 units: expect 64; 63 when A's
;             last overflow, at the same moment as B's 4th, is seen after it)
;    RES+23h  frames (VRTC) during 32 periods of timer B (2 bytes; about 2.36 s: information)
;    RES+25h  ADPCM: timer B periods until the end of an 8 KB sample at delta-N 2082h (expect 31)
;    RES+26h  ADPCM: BRDY missing while writing the RAM (00h fine)
;    RES+27h  Sound Board II at A8h: register FFh (01h OPNA, FFh none)
;    RES+3Fh  AAh when the run has finished
;  Then keys play each sound for listening: F FM, S SSG, R rhythm, A ADPCM, B beep.
; ---------------------------------------------------------------------------

OPA     equ 44h                 ; address (write) / status (read)
OPD     equ 45h                 ; data
OPA2    equ 46h                 ; OPNA second half: address / status (ADPCM flags)
OPD2    equ 47h
TB_REG  equ 2Ah                 ; register 27h: load B, flag B on, reset flag B

soundpage: di
        ld sp,0C000h
        ld hl,RES+5
        inc (hl)
        ld hl,RES+20h
        ld b,32
sclr:   ld (hl),0FFh
        inc hl
        djnz sclr
        xor a
        ld (isopna),a
        ld (adpok),a
        call cls
        ld hl,m_stitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RES+5)
        call hex2

        ; 1: which chip answers at 44h
        ld hl,m_s1
        ld de,TV+ROW*2+2
        call print
        ld de,TV+ROW*2+42
        in a,(OPA)
        cp 0FFh
        jr nz,s1chip
        ld hl,w_none
        call print
        jp sdone
s1chip: ld b,0FFh
        call opnr
        ld (RES+20h),a
        ld hl,w_opn
        cp 1
        jr nz,s1show
        ld (isopna),a
        ld hl,w_opna
s1show: call print

        ; 2: Sound Board II at A8h
        ld hl,m_s2
        ld de,TV+ROW*3+2
        call print
        ld de,TV+ROW*3+42
        ld hl,w_none
        in a,(0A8h)
        cp 0FFh
        jr z,s2show
        ld a,0FFh
        out (0A8h),a
        in a,(0A9h)
        ld (RES+27h),a
        ld hl,w_opna
        cp 1
        jr z,s2show
        ld hl,w_opn
s2show: call print

        ; 3: SSG registers read back
        ld hl,m_s3
        ld de,TV+ROW*4+2
        call print
        ld hl,ssgval
        ld b,0
        ld e,0
ssg1:   ld c,(hl)
        push bc
        call opnw
        pop bc
        call opnr
        cp c
        jr z,ssg2
        inc e
ssg2:   inc hl
        inc b
        ld a,b
        cp 14
        jr nz,ssg1
        ld a,e
        ld (RES+21h),a
        call ssgquiet
        ld de,TV+ROW*4+42
        ld a,(RES+21h)
        or a
        ld hl,w_ok
        jr z,s3show
        call hex2
        inc de
        ld hl,w_wrong
s3show: call print

        ; 4: timer A against timer B
        ld hl,m_s4
        ld de,TV+ROW*5+2
        call print
        ld bc,24FCh             ; NA = 1008 (24h = NA >> 2, 25h = NA & 3)
        call opnw
        ld bc,2500h
        call opnw
        ld bc,26F0h             ; NB = 240
        call opnw
        ld bc,273Fh             ; reset both flags, flags on, start both
        call opnw
        ld d,0                  ; A overflows
        ld e,0                  ; B overflows
        ld hl,0                 ; time-out
tr1:    dec hl
        ld a,h
        or l
        jr z,trfail
        in a,(OPA)
        bit 0,a
        jr z,tr2
        inc d
        push af
        ld bc,271Fh             ; reset flag A (B keeps running)
        call opnw
        pop af
tr2:    bit 1,a
        jr z,tr1
        ld bc,272Fh             ; reset flag B
        call opnw
        inc e
        ld a,e
        cp 4
        jr nz,tr1
        ld a,d
        ld (RES+22h),a
trfail: ld bc,2730h             ; stop both
        call opnw
        ld de,TV+ROW*5+42
        ld a,(RES+22h)
        ld l,a
        ld h,0
        call decw
        ld hl,w_of64
        call print
        ld a,(RES+22h)
        sub 63                  ; A's 64th overflow falls on B's 4th: seen before or after it
        cp 2
        ld hl,w_ok
        jr c,s4show
        ld hl,w_wrong
s4show: inc de
        call print

        ; 5: frames during 32 periods of timer B
        ld hl,m_s5
        ld de,TV+ROW*6+2
        call print
        ld a,(RES+22h)
        cp 0FFh
        jp z,s6                 ; the timers don't run
        ld bc,2600h             ; NB = 0: 2304 * 256 clocks of the OPNA (73.86 ms)
        call opnw
        ld bc,2700h + TB_REG
        call opnw
        ld hl,0                 ; frames
        ld e,0                  ; periods of B
        ld d,0                  ; VRTC last seen
tb1:    in a,(40h)
        and 20h
        cp d
        jr z,tb2
        ld d,a
        or a
        jr z,tb2
        inc hl                  ; VRTC went on: a frame
tb2:    in a,(OPA)
        bit 1,a
        jr z,tb1
        push hl
        ld bc,2700h + TB_REG
        call opnw
        pop hl
        inc e
        ld a,e
        cp 32
        jr nz,tb1
        ld (RES+23h),hl
        ld bc,2730h
        call opnw
        ld de,TV+ROW*6+42
        call decw
        ld hl,w_frames
        call print

        ; 6: ADPCM (OPNA only): an 8 KB sample timed with timer B
s6:     ld hl,m_s6
        ld de,TV+ROW*7+2
        call print
        ld de,TV+ROW*7+42
        ld a,(isopna)
        or a
        jr nz,s6go
        ld hl,w_noopna
        call print
        jp sdone
s6go:   call adpload
        ld a,b
        ld (RES+26h),a
        ld a,(RES+22h)
        cp 0FFh
        jp z,sdone
        call adpstart
        ld bc,2600h
        call opnw
        ld bc,2700h + TB_REG
        call opnw
        ld e,0
ap1:    in a,(OPA2)
        bit 2,a                 ; EOS
        jr nz,ap2
        in a,(OPA)
        bit 1,a
        jr z,ap1
        ld bc,2700h + TB_REG
        call opnw
        inc e
        ld a,e
        cp 100
        jr nz,ap1
ap2:    ld a,e
        ld (RES+25h),a
        call adpstop
        ld bc,2730h
        call opnw
        ld de,TV+ROW*7+42
        ld a,(RES+25h)
        ld l,a
        ld h,0
        call decw
        ld hl,w_of31
        call print
        ld a,(RES+25h)
        cp 31
        ld hl,w_ok
        jr z,s6show
        ld hl,w_wrong
s6show: inc de
        call print
        ld a,(RES+26h)
        or a
        jr z,sdone
        ld hl,w_nobrdy
        call print

sdone:  ld a,0AAh
        ld (RES+3Fh),a
        ld hl,m_send
        ld de,TV+ROW*10+2
        call print
        ld hl,m_skeys
        ld de,TV+ROW*11+2
        call print

skey:   call getkey
        cp ' '
        jp z,soundpage
        cp 1Bh
        jp z,menu
        ld hl,skey
        push hl                 ; the players return to the key loop
        cp 'B'
        jp z,playbeep
        ld b,a
        ld a,(RES+20h)
        cp 0FFh
        ret z                   ; no chip: only the beep
        ld a,b
        cp 'F'
        jp z,playfm
        cp 'S'
        jp z,playssg
        ld a,(isopna)
        or a
        ret z
        ld a,b
        cp 'R'
        jp z,playrhy
        cp 'A'
        jp z,playadp
        ret

; --- OPN register B = C; waits while the chip is busy
opnw:   in a,(OPA)
        rlca
        jr c,opnw
        ld a,b
        out (OPA),a
        ld a,c
        out (OPD),a
        ret

; --- A = OPN register B (the SSG's 0-0Fh, and FFh: the chip's ID on the OPNA)
opnr:   ld a,b
        out (OPA),a
        in a,(OPD)
        ret

; --- OPNA second half: register B = C
op2w:   in a,(OPA)
        rlca
        jr c,op2w
        ld a,b
        out (OPA2),a
        ld a,c
        out (OPD2),a
        ret

; --- write register/value pairs at HL to the first half, until FFh
opntab: ld a,(hl)
        cp 0FFh
        ret z
        ld b,a
        inc hl
        ld c,(hl)
        inc hl
        call opnw
        jr opntab

; --- the same for the second half
op2tab: ld a,(hl)
        cp 0FFh
        ret z
        ld b,a
        inc hl
        ld c,(hl)
        inc hl
        call op2w
        jr op2tab

; --- SSG silent: volumes 0, tones and noise off (port A in, port B out, as BASIC leaves them)
ssgquiet: ld bc,0800h
        call opnw
        ld bc,0900h
        call opnw
        ld bc,0A00h
        call opnw
        ld bc,07BFh
        jp opnw

; --- ADPCM RAM: 8 KB of a triangle-like wave (16 bytes of 77h up, 16 of FFh down) at 0.
;     B = 0 when BRDY came every time, 1 when it didn't
adpload: ld hl,adpset
        call op2tab
        ld hl,8192
        ld e,0
        ld d,0                  ; BRDY missed
ad1:    ld a,e
        and 10h
        ld c,77h
        jr z,ad2
        ld c,0FFh
ad2:    ld b,08h
        push de
        call op2w
        pop de
        ld b,0
adw:    in a,(OPA2)
        bit 3,a                 ; BRDY
        jr nz,ad3
        djnz adw
        ld d,1
ad3:    inc e
        dec hl
        ld a,h
        or l
        jr nz,ad1
        ld hl,adpend
        call op2tab
        ld a,1
        ld (adpok),a
        ld b,d
        ret

adpstart: ld hl,adpplay
        jp op2tab

adpstop: ld bc,0001h
        call op2w
        ld bc,0000h
        jp op2w

; --- B frames (VRTC)
waitfr: in a,(40h)
        and 20h
        jr nz,waitfr
wf2:    in a,(40h)
        and 20h
        jr z,wf2
        djnz waitfr
        ret

; --- the sounds, for listening
playfm: ld hl,fmtone
        call opntab
        ld b,55
        call waitfr
        ld bc,2800h             ; key off
        jp opnw

playssg: ld bc,008Eh            ; 440 Hz: 3993600 / (64 * 142)
        call opnw
        ld bc,0100h
        call opnw
        ld bc,07BEh             ; tone A on
        call opnw
        ld bc,080Fh
        call opnw
        ld b,55
        call waitfr
        jp ssgquiet

playrhy: ld bc,113Fh            ; rhythm total level
        call opnw
        ld b,18h
rhy1:   ld c,0DFh               ; left + right, level 1Fh
        push bc
        call opnw
        pop bc
        inc b
        ld a,b
        cp 1Eh
        jr nz,rhy1
        ld c,1                  ; bass drum, snare, top cymbal, hi-hat, tom, rim shot
rhy2:   ld b,10h
        push bc
        call opnw
        ld b,20
        call waitfr
        pop bc
        sla c
        ld a,c
        cp 40h
        jr nz,rhy2
        ret

playadp: ld a,(adpok)
        or a
        call z,adpload
        call adpstart
        ld b,0                  ; up to 255 frames
pa1:    in a,(OPA2)
        bit 2,a
        jr nz,pa2
        push bc
        ld b,1
        call waitfr
        pop bc
        djnz pa1
pa2:    jp adpstop

playbeep: ld a,20h
        out (40h),a
        ld b,30
        call waitfr
        xor a
        out (40h),a
        ret

; --- tables
ssgval: db 5Ah, 0Ah, 0A5h, 05h, 3Ch, 0Ch, 15h, 0BFh, 0Ah, 05h, 1Ah, 34h, 12h, 09h

fmtone: db 28h, 00h
        db 30h, 01h, 34h, 01h, 38h, 01h, 3Ch, 01h       ; DT 0, MUL 1
        db 40h, 7Fh, 44h, 7Fh, 48h, 7Fh, 4Ch, 00h       ; only operator 4 sounds
        db 50h, 1Fh, 54h, 1Fh, 58h, 1Fh, 5Ch, 1Fh       ; AR
        db 60h, 00h, 64h, 00h, 68h, 00h, 6Ch, 00h       ; DR
        db 70h, 00h, 74h, 00h, 78h, 00h, 7Ch, 00h       ; SR
        db 80h, 0Fh, 84h, 0Fh, 88h, 0Fh, 8Ch, 0Fh       ; SL 0, RR 15
        db 0B0h, 07h                                    ; algorithm 7
        db 0B4h, 0C0h                                   ; left + right (OPNA)
        db 0A4h, 24h, 0A0h, 10h                         ; block 4, F-number 410h: 440 Hz
        db 28h, 0F0h                                    ; key on
        db 0FFh

adpset: db 00h, 01h             ; reset
        db 10h, 80h             ; flags cleared
        db 10h, 00h             ; no flag masked (bits 0-4 hide EOS, BRDY... from the status too)
        db 01h, 0C2h            ; left + right, 8-bit RAM
        db 02h, 00h, 03h, 00h   ; start 0
        db 04h, 0FFh, 05h, 00h  ; stop: 256 units of 32 bytes = 8 KB
        db 0Ch, 0FFh, 0Dh, 0FFh ; limit
        db 00h, 60h             ; memory write
        db 0FFh
adpend: db 00h, 01h, 00h, 00h, 0FFh
adpplay: db 00h, 01h
        db 10h, 80h
        db 10h, 00h
        db 09h, 82h, 0Ah, 20h   ; delta-N 2082h: 6.9 kHz, 2.33 s = 31.5 periods of timer B
        db 0Bh, 0C0h            ; level
        db 00h, 0A0h            ; start, from the RAM
        db 0FFh

isopna: db 0
adpok:  db 0

m_stitle: db "M88-Custom test disk - sound", 0
m_s1:   db "1 Sound chip at 44h", 0
m_s2:   db "2 Sound Board II at A8h", 0
m_s3:   db "3 SSG registers read back", 0
m_s4:   db "4 Timer A overflows in 4 of timer B", 0
m_s5:   db "5 Frames in 32 periods of timer B", 0
m_s6:   db "6 ADPCM 8 KB, in periods of timer B", 0
m_send: db "Done. Results at E020h.   SPACE: run again   ESC: menu", 0
m_skeys: db "Listen: F FM   S SSG   R rhythm   A ADPCM   B beep", 0
w_none: db "none", 0
w_opn:  db "YM2203 (OPN)", 0
w_opna: db "YM2608 (OPNA)", 0
w_wrong: db "WRONG", 0
w_of64: db " (expect 63-64)", 0
w_of31: db " (expect 31)", 0
w_frames: db " frames (2.36 s)", 0
w_noopna: db "no OPNA", 0
w_nobrdy: db "  BRDY missing", 0
