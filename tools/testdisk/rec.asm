; ---------------------------------------------------------------------------
;  Page 2H (menu page 2, key H): tape record and play back, on track 12 after page 2G
;  R records four sections through the uPD8251 (port 20h/21h) with the motor on and the carrier out (port 30h bit 2 =
;  0, a MARK on the tape), 20 frames of carrier before and between them; M88 writes them to the T88 tape when the motor
;  stops. Mount blank.t88 (mkdisk makes it) and turn Tape -> Record on first. Then rewind the tape (or mount it again)
;  and P plays it back with the same modes, checking each section:
;    A 1200 baud, CEh (8 bits, 2 stop): 32 bytes 01h-20h      B 1200 baud, 4Eh (8 bits, 1 stop): 32 bytes 21h-40h
;    C 1200 baud, BAh (7 bits, even parity, 1.5 stop): 32 bytes 41h-60h      D 600 baud, CEh: 16 bytes 61h-70h
;  Each section: the bytes received, out of order, errors (status bits 3-5), the frames from the first byte to the
;  last, 00 if those are within 2 of the bytes' time on the tape (A 16, B 15, C 15, D 16 frames at 56.5 a second).
;    EE00h sections recorded (04), +08h-1Bh the sections' 5 bytes, +1Ch time-outs; +FDh AAh once recorded,
;    +FEh play-back runs, +FFh AAh once played back
; ---------------------------------------------------------------------------

THRES   equ 0EE00h

thpage: di
        ld sp,0C000h
        ld hl,THRES
        ld b,0FEh
thclr:  ld (hl),0FFh
        inc hl
        djnz thclr
        call thtitle
        ld hl,m_thhelp
        ld de,TV+ROW*2+2
        call print
        ld hl,m_thhelp2
        ld de,TV+ROW*3+2
        call print
thkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp 'R'
        jr z,threc
        cp 'P'
        jp z,thplay
        jr thkey

thtitle: call cls
        ld hl,m_thtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(THRES+0FEh)
        jp hex2

; --- R: record
threc:  ld hl,m_threc
        ld de,TV+ROW*5+2
        call print
        xor a
        out (0E6h),a
        call ulreset
        ld a,0CEh
        out (21h),a
        ld a,01h                ; TxEN
        out (21h),a
        ld a,18h                ; 1200 baud, the motor, the carrier out
        call thp30
        ld b,20
        call waitfr
        ld hl,thsec
        ld c,0
thr0:   ld a,(hl)
        cp 0FFh
        jr z,thr9
        push bc
        push hl
        call ulreset
        inc hl
        ld a,(hl)               ; the mode
        out (21h),a
        ld a,01h
        out (21h),a
        dec hl
        ld a,(hl)
        or 08h
        call thp30
        inc hl
        inc hl
        ld e,(hl)               ; the first byte
        inc hl
        ld b,(hl)               ; the bytes
thr1:   call ulrdy
        ld a,e
        out (20h),a
        inc e
        djnz thr1
thr2:   in a,(21h)              ; until sent
        and 04h
        jr z,thr2
        ld b,20
        call waitfr
        pop hl
        pop bc
        inc c
        ld de,6
        add hl,de
        jr thr0
thr9:   ld a,c
        ld (THRES),a
        ld a,(B30)              ; the motor off: M88 writes the tape
        out (30h),a
        call ulreset
        ld a,0CEh
        out (21h),a
        xor a
        out (21h),a
        ld a,0AAh
        ld (THRES+0FDh),a
        ld hl,m_threcd
        ld de,TV+ROW*6+2
        call print
        jp thkey

; --- P: play back
thplay: ld hl,THRES+0FEh
        inc (hl)
        call thtitle
        ld hl,m_thplay
        ld de,TV+ROW*2+2
        call print
        xor a
        ld (tgto),a
        out (0E6h),a
        ld a,18h
        call thp30
        call tgedge
        ld hl,thsec
        ld (thptr),hl
        ld hl,THRES+8
        ld (thrp),hl
thp0:   ld hl,(thptr)
        ld a,(hl)
        cp 0FFh
        jr z,thp9
        call ulreset
        inc hl
        ld a,(hl)
        out (21h),a
        ld a,14h                ; RxE, error reset
        out (21h),a
        dec hl
        ld a,(hl)
        or 08h
        call thp30
        inc hl
        inc hl
        ld a,(hl)
        ld (tgexp),a
        xor a
        ld (tgmis),a
        ld (tgerr),a
        ld (thfr),a
        ld (thn),a
        ld e,0                  ; the first byte: 256 frames
        call tgrx
        jr c,thp5
        call thbyte
        ld hl,(thptr)
        inc hl
        inc hl
        inc hl
        ld b,(hl)
        dec b
        call thrd
thp5:   ld de,(thrp)
        ld a,(thn)
        ld (de),a
        inc de
        ld a,(tgmis)
        ld (de),a
        inc de
        ld a,(tgerr)
        ld (de),a
        inc de
        ld a,(thfr)
        ld (de),a
        inc de
        ld hl,(thptr)
        ld bc,4
        add hl,bc
        sub (hl)                ; within 2 of the expected frames
        add a,2
        cp 5
        ld a,0
        jr c,thp6
        inc a
thp6:   ld (de),a
        inc de
        ld (thrp),de
        inc hl
        inc hl
        ld (thptr),hl
        jr thp0
thp9:   ld a,(tgto)
        ld (THRES+1Ch),a
        ld a,(B30)
        out (30h),a
        call ulreset
        ld a,0CEh
        out (21h),a
        xor a
        out (21h),a

        ld a,THRES/256
        ld (f3bas),a
        ld hl,thtab
        call f3show
        ld a,0AAh
        ld (THRES+0FFh),a
        ld hl,m_thend
        ld de,TV+ROW*19+2
        call print
        jp thkey

; --- B more bytes of the section, each within 10 frames; the frames counted in thfr
thrd:   ld c,0
thd1:   in a,(21h)
        bit 1,a
        jr nz,thd2
        call tgedge
        jr nc,thd1
        ld hl,thfr
        inc (hl)
        inc c
        ld a,c
        cp 10
        jr c,thd1
        ld hl,tgto
        inc (hl)
        ret
thd2:   ld d,a
        in a,(20h)
        call thbyte
        ld c,0
        djnz thd1
        ret

; --- A the byte, D the status before it: counted, checked
thbyte: call tgerrs
        call tgchk
        ld hl,thn
        inc (hl)
        ret

; --- port 30h: BASIC's value with bits 2-5 from A (bit 2: 0 = the carrier out)
thp30:  push bc
        ld b,a
        ld a,(B30)
        and 0C3h
        or b
        out (30h),a
        pop bc
        ret

thfr:   db 0
thptr:  dw 0
thrp:   dw 0
thn:    db 0

; port 30h speed bit, mode, the first byte, the bytes, the frames expected, spare
thsec:  db 10h, 0CEh, 01h, 32, 16, 0
        db 10h, 4Eh, 21h, 32, 15, 0
        db 10h, 0BAh, 41h, 32, 15, 0
        db 00h, 0CEh, 61h, 16, 16, 0
        db 0FFh

; row, label, offset in the results, bytes shown, the expected bytes, the masks (0: information)
thtab:  db 4
        dw m_th1
        db 00h, 1
        dw thx1, f3mall
        db 5
        dw m_th2
        db 08h, 5
        dw thx2, thm2
        db 6
        dw m_th3
        db 0Dh, 5
        dw thx2, thm2
        db 7
        dw m_th4
        db 12h, 5
        dw thx2, thm2
        db 8
        dw m_th5
        db 17h, 5
        dw thx5, thm2
        db 9
        dw m_th6
        db 1Ch, 1
        dw tgx3, f3mall
        db 0

thx1:   db 04h
thx2:   db 20h, 00h, 00h, 00h, 00h
thx5:   db 10h, 00h, 00h, 00h, 00h
thm2:   db 0FFh, 0FFh, 0FFh, 0, 0FFh

m_thtitle: db "M88-Custom test disk - Tape record and play back (blank.t88)", 0
m_thhelp: db "Mount blank.t88, turn Tape -> Record on, press R to record (about 8 s).", 0
m_thhelp2: db "Then rewind the tape (or mount it again) and press P to play it back.  ESC: menu", 0
m_threc: db "Recording...", 0
m_threcd: db "Recorded. Rewind the tape, then press P.", 0
m_thplay: db "Playing back...", 0
m_thend: db "R: record again   P: play back again   ESC: menu", 0
m_th1:  db "Sections recorded", 0
m_th2:  db "A 1200 CEh 01-20", 0
m_th3:  db "B 1200 4Eh 21-40", 0
m_th4:  db "C 1200 BAh 41-60", 0
m_th5:  db "D 600 CEh 61-70", 0
m_th6:  db "Read time-outs", 0
