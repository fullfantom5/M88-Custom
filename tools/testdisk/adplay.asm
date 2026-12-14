; ---------------------------------------------------------------------------
;  Page M: ADPCM playback timing (OPNA)
;  The ADPCM plays at fM/144 x delta-N/65536 samples a second, two samples a byte; timer A's period is
;  72 x (1024 - NA) clocks of fM/2. Timed with timer A at NA = 960 (64 x 72 x 2 = 9216 clocks of fM,
;  1.154 ms), so the counts don't depend on the clock: periods = samples x 65536 / (delta-N x 64).
;  Played with the volume at 0 and both outputs off.
;    1-3 memory playback of units 0-63 (2048 bytes, 4096 samples) in 8-bit mode, delta-N 4000h, 8000h and
;        2000h: timer A periods to EOS (256, 128, 512)
;    4 status port 46h bit 5 (PCM busy) just after the start and after EOS in 1 (20 00)
;    5 playback from the CPU (00h = 80h), delta-N 1000h: bytes taken at BRDY in 256 periods (512)
;    Counts within 2 are OK. RES2+C0h-C9h the results (16-bit counts), +FEh runs, +FFh AAh at the end
; ---------------------------------------------------------------------------

MRES    equ RES2+0C0h

mppage: di
        ld sp,0C000h
        ld hl,MRES+3Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,MRES
        ld b,62
mpclr:  ld (hl),0FFh
        inc hl
        djnz mpclr
        call cls
        ld hl,m_mptitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(MRES+3Eh)
        call hex2
        ld b,0FFh               ; the chip's ID: 01h is the OPNA
        call opnr
        cp 1
        jr z,mp0
        ld hl,m_adnone
        ld de,TV+ROW*2+2
        call print
        jp mpdone
mp0:    ld hl,m_mpwait
        ld de,TV+ROW*2+2
        call print
        ld bc,2D00h             ; the prescaler as after a reset
        call opnw

        ld hl,4000h             ; 1-3
        call mpmem
        ld (MRES),hl
        ld a,(mpbsy)
        ld (MRES+6),a
        ld a,(mpbsy+1)
        ld (MRES+7),a
        ld hl,8000h
        call mpmem
        ld (MRES+2),hl
        ld hl,2000h
        call mpmem
        ld (MRES+4),hl
        call mpcpu              ; 5
        ld (MRES+8),hl

        ld de,TV+ROW*2+2
        call clrfield
        ld hl,mptab
        ld a,2
        ld (mprow),a
mp1:    ld e,(hl)               ; the label
        inc hl
        ld d,(hl)
        inc hl
        ld a,d
        or e
        jr z,mp3
        ld a,(hl)               ; the result's offset
        inc hl
        push hl
        ld l,a
        ld h,0
        ld bc,MRES
        add hl,bc
        ld c,(hl)
        inc hl
        ld b,(hl)
        pop hl
        ld a,(hl)               ; the expected count
        inc hl
        push hl
        ld h,(hl)
        ld l,a
        ld (mpexp),hl
        ld (mpgot),bc
        ex de,hl
        ld a,(mprow)
        ld b,2
        call rowcol
        call print
        ld a,(mprow)
        ld b,32
        call rowcol
        ld hl,(mpgot)
        call decw
        ld hl,m_vtexp
        call print
        ld hl,(mpexp)
        call decw
        ld a,')'
        ld (de),a
        ld hl,(mpgot)           ; within 2: got - expected + 2 in 0..4
        ld bc,(mpexp)
        or a
        sbc hl,bc
        inc hl
        inc hl
        ld a,h
        or a
        jr nz,mp2
        ld a,l
        cp 5
mp2:    ccf
        sbc a,a
        or a
        ld a,(mprow)
        call qok
        ld hl,mprow
        inc (hl)
        pop hl
        inc hl
        jr mp1

mp3:    ld a,(mprow)            ; 4: PCM busy
        ld b,2
        call rowcol
        ld hl,m_mp4
        call print
        ld a,(mprow)
        ld b,32
        call rowcol
        ld a,(MRES+6)
        call hex2
        inc de
        ld a,(MRES+7)
        call hex2
        ld hl,m_mp4x
        call print
        ld a,(MRES+6)
        cp 20h
        jr nz,mp4
        ld a,(MRES+7)
        or a
mp4:    ld a,(mprow)
        call qok

mpdone: ld a,0AAh
        ld (MRES+3Fh),a
        ld hl,m_mpend
        ld de,TV+ROW*9+2
        call print
mpkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,mppage
        jr mpkey

; --- memory playback of units 0-63, delta-N HL: timer A periods to EOS in HL; MPBSY: bit 5 of the
;     status just after the start and after EOS
mpmem:  push hl
        ld a,02h                ; 8-bit RAM, both outputs off
        call mpset
        ld bc,0400h+3Fh         ; stop: unit 63
        call op2w
        ld bc,0500h
        call op2w
        pop hl
        call mpdn
        call mptim
        ld bc,00A0h             ; start, from memory
        call op2w
        in a,(OPA2)
        and 20h
        ld (mpbsy),a
        ld hl,0
mpm1:   in a,(OPA)
        and 1
        jr z,mpm2
        inc hl
        ld bc,2715h             ; timer A's flag reset, A still loaded and enabled
        call opnw
mpm2:   in a,(OPA2)
        bit 2,a                 ; EOS
        jr nz,mpm3
        ld a,h
        cp 10h                  ; 4096 periods (1.8 s) at most
        jr c,mpm1
mpm3:   in a,(OPA2)
        and 20h
        ld (mpbsy+1),a
        jr mpstop

; --- playback from the CPU, delta-N 1000h: bytes written at BRDY in 256 periods of timer A, in HL
mpcpu:  xor a                   ; both outputs off
        call mpset
        ld hl,1000h
        call mpdn
        call mptim
        ld bc,0080h             ; start, from the CPU
        call op2w
        ld bc,0880h             ; the first byte
        call op2w
        ld hl,0
        ld d,0                  ; periods (256)
mpc1:   in a,(OPA2)
        bit 3,a                 ; BRDY
        jr z,mpc2
        inc hl
        ld bc,0880h
        call op2w
mpc2:   in a,(OPA)
        and 1
        jr z,mpc1
        ld bc,2715h
        call opnw
        dec d
        jr nz,mpc1
mpstop: ld bc,2730h             ; the timers stopped, their flags reset
        call opnw
        jp adend

; --- reset, flags cleared, control 2 = A, start 0, limit FFFFh, level 0
mpset:  push af
        ld bc,0001h
        call op2w
        ld bc,1080h
        call op2w
        ld bc,1000h
        call op2w
        pop af
        ld c,a
        ld b,01h
        call op2w
        ld bc,0200h
        call op2w
        ld bc,0300h
        call op2w
        ld bc,0B00h
        call op2w
        ld bc,0CFFh
        call op2w
        ld bc,0DFFh
        jp op2w

; --- delta-N = HL
mpdn:   ld b,09h
        ld c,l
        call op2w
        ld b,0Ah
        ld c,h
        jp op2w

; --- timer A at NA = 960 (24h = F0h, 25h = 0), started with its flag reset
mptim:  ld bc,24F0h
        call opnw
        ld bc,2500h
        call opnw
        ld bc,2715h
        jp opnw

mprow:  db 0
mpbsy:  db 0, 0
mpexp:  dw 0
mpgot:  dw 0

; label, offset of the count, expected
mptab:  dw m_mp1
        db 0
        dw 256
        dw m_mp2
        db 2
        dw 128
        dw m_mp3
        db 4
        dw 512
        dw m_mp5
        db 8
        dw 512
        dw 0

m_mptitle: db "M88-Custom test disk - ADPCM playback timing", 0
m_mpwait: db "Playing (silently)...", 0
m_mp1:  db "1 dN 4000h: periods to EOS", 0
m_mp2:  db "2 dN 8000h", 0
m_mp3:  db "3 dN 2000h", 0
m_mp5:  db "5 CPU-fed dN 1000h: bytes", 0
m_mp4:  db "4 PCM busy: playing, at EOS", 0
m_mp4x: db " (expect 20 00)", 0
m_mpend: db "SPACE: run again   ESC: menu", 0
