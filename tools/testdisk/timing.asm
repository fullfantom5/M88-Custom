; ---------------------------------------------------------------------------
;  Page 3: timing
;  Three clocks of the machine against each other, to see which one runs off:
;    the 1/600 s clock interrupt (its own crystal), the screen's VRTC, and the sound chip's timer B.
;  And the CPU against timer B.
;    RES+40h  1/600 s ticks in 60 frames (2 bytes). At 24 kHz a frame is (rows + retrace rows) x lines a row:
;             BASIC's 80x20 screen (20 rows of 20 lines + 2) is 440 lines, 56.4 a second: 638;
;             80x25 (25 of 16 + 3) is 448 lines, 55.4 a second: 650
;    RES+42h  1/600 s ticks in 32 periods of timer B (2 bytes; 2.3631 s: expect 1418)
;    RES+44h  CPU: turns of a 36-T loop in 2 periods of timer B (2 bytes; 147.7 ms:
;             16407 at 4.000 MHz, 16381 at 3.9936 MHz (the flag's clearing between the two periods
;             takes about 3 turns); 28816 at 8 MHz with M88's memory waits, 41 T a turn)
;    RES+5Fh  AAh when the run has finished
; ---------------------------------------------------------------------------

IVEC    equ 0DF00h              ; IM 2 table (I = DFh): level n at +2n
RTCLVL  equ 2                   ; the 1/600 s clock

timepage: di
        ld sp,0C000h
        ld hl,RES+6
        inc (hl)
        ld hl,RES+40h
        ld b,32
tclr:   ld (hl),0FFh
        inc hl
        djnz tclr
        call cls
        ld hl,m_ttitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RES+6)
        call hex2

        ; 1: clock ticks in 60 frames
        ld hl,m_t31
        ld de,TV+ROW*2+2
        call print
        call rtcon
        ld b,1
        call waitfr             ; start on a frame
        ld hl,0
        ld (ticks),hl
        ld b,60
        call waitfr
        ld hl,(ticks)
        ld (RES+40h),hl
        ld de,TV+ROW*2+42
        call decw
        ld hl,w_t31
        call print

        ; 2: clock ticks in 32 periods of timer B
        ld hl,m_t32
        ld de,TV+ROW*3+2
        call print
        in a,(OPA)
        cp 0FFh
        jr nz,t2go
        call rtcoff
        ld de,TV+ROW*3+42
        ld hl,w_none
        call print
        jp tdone
t2go:   ld bc,2600h             ; NB = 0: 73.86 ms
        call opnw
        ld bc,2700h + TB_REG
        call opnw
        call tbwait             ; start on an overflow
        ld hl,0
        ld (ticks),hl
        ld e,32
t2a:    call tbwait
        dec e
        jr nz,t2a
        ld hl,(ticks)
        ld (RES+42h),hl
        call rtcoff
        ld de,TV+ROW*3+42
        call decw
        ld hl,w_t32
        call print
        ld hl,(RES+42h)
        ld bc,-1416
        add hl,bc
        ld a,h
        or a
        jr nz,t2bad
        ld a,l
        cp 5                    ; 1416-1420
        jr nc,t2bad
        ld hl,w_ok
        jr t2show
t2bad:  ld hl,w_wrong
t2show: inc de
        call print

        ; 3: the CPU in 2 periods of timer B
        ld hl,m_t33
        ld de,TV+ROW*4+2
        call print
        call tbwait             ; start on an overflow
        ld de,0
cl1:    inc de                  ; 6
        in a,(OPA)              ; 11
        and 2                   ; 7
        jr z,cl1                ; 12: 36 T a turn
        ld bc,2700h + TB_REG
        call opnw
cl2:    inc de
        in a,(OPA)
        and 2
        jr z,cl2
        ld (RES+44h),de
        ld bc,2730h
        call opnw
        ex de,hl
        ld de,TV+ROW*4+42
        call decw
        ld hl,w_t33
        call print

tdone:  ld a,0AAh
        ld (RES+5Fh),a
        ld hl,m_tend
        ld de,TV+ROW*7+2
        call print
tkey:   call getkey
        cp ' '
        jp z,timepage
        cp 1Bh
        jp z,menu
        jr tkey

; --- the 1/600 s clock interrupt on (IM 2, only its level), counting into TICKS
rtcon:  ld hl,rtcint
        ld (IVEC + RTCLVL*2),hl
        ld a,IVEC/256
        ld i,a
        im 2
        ld a,1                  ; port E6h bit 0: the clock
        out (0E6h),a
        ld a,RTCLVL+1           ; port E4h: levels below 3 (armed again after each one)
        out (0E4h),a
        ei
        ret

rtcoff: di
        xor a
        out (0E6h),a
        ret

rtcint: push af
        push hl
        ld hl,(ticks)
        inc hl
        ld (ticks),hl
        ld a,RTCLVL+1
        out (0E4h),a
        pop hl
        pop af
        ei
        reti

; --- wait for timer B to overflow, then clear its flag
tbwait: in a,(OPA)
        and 2
        jr z,tbwait
        ld bc,2700h + TB_REG
        jp opnw

ticks:  dw 0

m_ttitle: db "M88-Custom test disk - timing", 0
m_t31:  db "1 1/600 s ticks in 60 frames", 0
m_t32:  db "2 1/600 s ticks in 32 of timer B", 0
m_t33:  db "3 CPU: 36-T loops in 2 of timer B", 0
m_tend: db "Done. Results at E040h.   SPACE: run again   ESC: menu", 0
w_t31:  db " (80x20: 638, 80x25: 650)", 0
w_t32:  db " (expect 1418)", 0
w_t33:  db " (4 MHz 16407, 8 MHz 28816)", 0
