; ---------------------------------------------------------------------------
;  Page P: the OPNA's flags and interrupt (YM2608)
;  The flags: timer A 01h, timer B 02h, EOS 04h, BRDY 08h, ZERO 10h. Port 44h reads timer A and B only;
;  port 46h reads them all (and 20h, PCM busy). Register 29h bits 0-4 let each flag drive the interrupt
;  (bit 7: FM channels 4-6). Register 10h of the second half, flag control: bits 0-4 hide a flag from
;  port 46h and from the interrupt (the flag itself still sets, and port 44h still shows it); bit 7 clears
;  all the flags. A write to 29h or 10h takes effect on the interrupt at once (as in ymfm).
;  The interrupt is level 4 (IM 2); the handler counts and leaves E4h alone, so one is taken at most.
;  Timer A runs at NA = 1023 (36 us) to set its flag and is stopped again, the flag kept.
;    1 the flag of timer A on port 44h and 46h (01 01)
;    2 the same with 10h = 01h (masked) (01 00)
;    3 10h = 80h: the flag on port 44h after it (00)
;    4 interrupts with 29h = 80h, then 81h (0 1)
;    5 29h = 82h, the flag waiting; then 29h = 83h (0 1)
;    6 29h = 81h, 10h = 01h; then 10h = 00h (0 1)
;    7 ADPCM to EOS with 29h = 84h, 10h = 00h; again with 10h = 04h (1 0)
;    RES3+80h-8Ch the results; +BEh runs, +BFh AAh at the end
; ---------------------------------------------------------------------------

PQRES    equ RES3+80h

pqpage: di
        ld sp,0C000h
        ld hl,PQRES+3Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,PQRES
        ld b,62
pqclr:  ld (hl),0FFh
        inc hl
        djnz pqclr
        call cls
        ld hl,m_pqtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(PQRES+3Eh)
        call hex2
        ld b,0FFh               ; the chip's ID: 01h is the OPNA
        call opnr
        cp 1
        jr z,pq0
        ld hl,m_adnone
        ld de,TV+ROW*2+2
        call print
        jp pqdone
pq0:    xor a
        out (0E6h),a            ; no clock, no VRTC
        in a,(32h)
        ld (pq32),a
        ld hl,ivtab             ; page A's handlers, level 4 this page's
        ld de,IVEC
        ld bc,16
        ldir
        ld hl,pqiv
        ld (IVEC+8),hl
        ld a,IVEC/256
        ld i,a
        im 2
        ld a,(pq32)             ; the sound chip's interrupt unmasked (32h bit 7)
        and 7Fh
        out (32h),a
        ld bc,2D00h             ; the prescaler as after a reset
        call opnw
        ld bc,1000h             ; no flag hidden
        call op2w

        ; 1: the flag on both ports
        ld bc,2980h
        call opnw
        call pqta
        in a,(OPA)
        and 03h
        ld (PQRES),a
        in a,(OPA2)
        and 07h
        ld (PQRES+1),a
        ld a,2
        ld hl,m_pq1
        call qlabel
        ld hl,PQRES
        ld bc,pqe1
        ld a,2
        call o2chk2

        ; 2: hidden by 10h = 01h
        ld bc,1001h
        call op2w
        call pqta
        in a,(OPA)
        and 03h
        ld (PQRES+2),a
        in a,(OPA2)
        and 07h
        ld (PQRES+3),a
        ld a,3
        ld hl,m_pq2
        call qlabel
        ld hl,PQRES+2
        ld bc,pqe2
        ld a,3
        call o2chk2

        ; 3: 10h = 80h clears it
        ld bc,1000h
        call op2w
        call pqta
        ld bc,1080h
        call op2w
        in a,(OPA)
        and 03h
        ld (PQRES+4),a
        ld a,4
        ld hl,m_pq3
        call qlabel
        ld hl,PQRES+4
        ld bc,pqe3
        ld a,4
        call o2chk1

        ; 4: 29h = 80h, then 81h
        ld c,80h
        call pqirq
        ld (PQRES+5),a
        ld c,81h
        call pqirq
        ld (PQRES+6),a
        ld a,5
        ld hl,m_pq4
        call qlabel
        ld hl,PQRES+5
        ld bc,pqe4
        ld a,5
        call o2chk2

        ; 5: 29h = 82h with the flag waiting, then 83h
        ld c,82h
        call pqirq
        ld (PQRES+7),a
        ei
        ld bc,2983h
        call opnw
        call pqwt
        di
        ld a,(pqcnt)
        ld (PQRES+8),a
        ld a,6
        ld hl,m_pq5
        call qlabel
        ld hl,PQRES+7
        ld bc,pqe4
        ld a,6
        call o2chk2

        ; 6: 29h = 81h, 10h = 01h; then 10h = 00h
        ld bc,1001h
        call op2w
        ld c,81h
        call pqirq
        ld (PQRES+9),a
        ei
        ld bc,1000h
        call op2w
        call pqwt
        di
        ld a,(pqcnt)
        ld (PQRES+0Ah),a
        ld a,7
        ld hl,m_pq6
        call qlabel
        ld hl,PQRES+9
        ld bc,pqe4
        ld a,7
        call o2chk2

        ; 7: EOS
        ld c,00h
        call pqeos
        ld (PQRES+0Bh),a
        ld c,04h
        call pqeos
        ld (PQRES+0Ch),a
        ld a,8
        ld hl,m_pq7
        call qlabel
        ld hl,PQRES+0Bh
        ld bc,pqe7
        ld a,8
        call o2chk2

        ld bc,2730h             ; put things back: timers stopped, flags cleared, 29h = 83h
        call opnw
        ld bc,1080h
        call op2w
        ld bc,1000h
        call op2w
        ld bc,2983h
        call opnw
        ld a,(pq32)
        out (32h),a
pqdone: ld a,0AAh
        ld (PQRES+3Fh),a
        ld hl,m_pqend
        ld de,TV+ROW*10+2
        call print
pqkey:  call getkey
        cp ' '
        jp z,pqpage
        cp 1Bh
        jp z,tmexit
        jr pqkey

; --- timer A's flag set (NA = 1023, its flag enabled), then the timer stopped: the flag stays
pqta:   ld bc,2730h
        call opnw
        ld bc,24FFh
        call opnw
        ld bc,2503h
        call opnw
        ld bc,2715h
        call opnw
        call pqwt
        ld bc,2704h
        jp opnw

; --- 29h = C, timer A's flag set with DI, then EI for a while: A = interrupts taken (left at DI, E4h
;     blocking if one was taken)
pqirq:  di
        ld b,29h
        call opnw
        xor a
        ld (pqcnt),a
        ld a,8
        out (0E4h),a
        call pqta
        ei
        call pqwt
        di
        ld a,(pqcnt)
        ret

; --- ADPCM unit 0 played from memory to EOS (delta-N 8000h, 2.3 ms) with 29h = 84h and 10h = C:
;     A = interrupts taken
pqeos:  push bc
        ld bc,2730h
        call opnw
        ld a,02h                ; 8-bit RAM, both outputs off (page M's set-up: flags cleared, 10h = 00h)
        call mpset
        pop bc
        ld b,10h
        call op2w
        ld bc,0400h             ; stop: unit 0
        call op2w
        ld bc,0500h
        call op2w
        ld hl,8000h
        call mpdn
        ld bc,2984h
        call opnw
        xor a
        ld (pqcnt),a
        ld a,8
        out (0E4h),a
        ei
        ld bc,00A0h             ; start, from memory
        call op2w
        ld c,8
pqe1l:  call pqwt
        dec c
        jr nz,pqe1l
        di
        call adend
        ld bc,1080h
        call op2w
        ld a,(pqcnt)
        ret

; --- about 2.5 ms at 4 MHz
pqwt:   push bc
        ld b,3
pqw1:   push bc
        ld b,0
pqw2:   djnz pqw2
        pop bc
        djnz pqw1
        pop bc
        ret

; --- level 4: count, and leave E4h alone (nothing more is taken until it is written)
pqiv:   push af
        ld a,(pqcnt)
        inc a
        ld (pqcnt),a
        pop af
        ei
        reti

pqcnt:  db 0
pq32:   db 0
pqe1:   db 01h, 01h
pqe2:   db 01h, 00h
pqe3:   db 00h
pqe4:   db 0, 1
pqe7:   db 1, 0

m_pqtitle: db "M88-Custom test disk - OPNA flags and interrupt", 0
m_pq1:  db "1 Timer A flag: 44h, 46h", 0
m_pq2:  db "2 Hidden by 10h = 01h", 0
m_pq3:  db "3 After 10h = 80h: 44h", 0
m_pq4:  db "4 Taken: 29h = 80h, 81h", 0
m_pq5:  db "5 29h = 82h, then 83h", 0
m_pq6:  db "6 10h = 01h, then 00h", 0
m_pq7:  db "7 EOS taken: 10h = 00h, 04h", 0
m_pqend: db "Done. Results at E580h.   SPACE: run again   ESC: menu", 0
