; ---------------------------------------------------------------------------
;  Page U: Sound Board II (PC-8801-23, a second YM2608 at A8h-ADh), on track 8 after page T
;  Ports A8h/A9h the first half (address/status, data), ACh/ADh the second (address/status, data); AAh bit 7 masks
;  its interrupt, which shares level 4 with the built-in chip (masked by port 32h bit 7). M88: Options -> sound,
;  "FM (A8h)" = OPNA.
;    1 register FFh at A8h (01h: the OPNA); port AAh as read (information)
;    2 timer A's flag set on the board: A8h, ACh, and the built-in chip's 44h (01 01 00)
;    3 interrupts from that flag (29h = 81h), built-in masked: AAh = 00h, 80h, then 00h with the flag still set (1 0 1)
;    4 32h bit 7 = 0 with AAh = 80h: none from the board; then the built-in chip's timer A flag: 1 (0 1)
;    5 the ADPCM RAMs are separate: unit 0 of the built-in chip AAh, the board's 55h, read back (AA 55; the board
;      alone without a built-in OPNA: shown as none)
;    E680h-E68Ah the results; +3Eh runs, +3Fh AAh at the end
; ---------------------------------------------------------------------------

SBRES    equ 0E680h

uspage: di
        ld sp,0C000h
        ld hl,SBRES+3Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,SBRES
        ld b,62
usclr:  ld (hl),0FFh
        inc hl
        djnz usclr
        call cls
        ld hl,m_ustitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(SBRES+3Eh)
        call hex2
        ld b,0FFh               ; 1: the board's ID
        call sbr1
        ld (SBRES+0),a
        in a,(0AAh)
        ld (SBRES+1),a
        ld a,2
        ld hl,m_us1
        call qlabel
        ld hl,SBRES
        ld b,2
        call qhex
        ld a,(SBRES+0)
        cp 1
        jr z,us0
        ld hl,m_usnone
        call print
        jp usdone
us0:    ld hl,m_usinfo
        call print
        ld a,(SBRES+0)
        cp 1
        ld a,2
        call qok

        xor a
        out (0E6h),a            ; no clock, no VRTC
        in a,(32h)
        ld (us32),a
        or 80h                  ; the built-in chip's interrupt masked
        out (32h),a
        ld hl,ivtab             ; page A's handlers, level 4 this page's
        ld de,IVEC
        ld bc,16
        ldir
        ld hl,pqiv              ; page P's: counts in PQCNT
        ld (IVEC+8),hl
        ld a,IVEC/256
        ld i,a
        im 2
        ld bc,2730h             ; the built-in chip's timers stopped, flags cleared
        call opnw
        ld bc,2D00h             ; the board: prescaler as after a reset, no flag hidden, 29h = 80h
        call s2sbw1
        ld bc,1000h
        call s2sbw2
        ld bc,2980h
        call s2sbw1
        xor a
        out (0AAh),a

        call sbta               ; 2: the flag
        in a,(0A8h)
        and 03h
        ld (SBRES+2),a
        in a,(0ACh)
        and 07h
        ld (SBRES+3),a
        in a,(44h)
        and 03h
        ld (SBRES+4),a
        ld a,3
        ld hl,m_us2
        call qlabel
        ld hl,SBRES+2
        ld bc,ux2
        ld a,3
        call o2chk

        ld bc,2981h             ; 3: AAh = 00h, 80h, 00h
        call s2sbw1
        xor a
        call usirq
        ld (SBRES+5),a
        ld a,80h
        call usirq
        ld (SBRES+6),a
        xor a                   ; unmasked with the flag still set
        out (0AAh),a
        call uswt
        ld (SBRES+7),a
        ld a,4
        ld hl,m_us3
        call qlabel
        ld hl,SBRES+5
        ld bc,ux3
        ld a,4
        call o2chk

        ld a,(us32)             ; 4: 32h bit 7 = 0, AAh = 80h
        and 7Fh
        out (32h),a
        ld a,80h
        call usirq
        ld (SBRES+8),a
        ld bc,2983h             ; the built-in chip's flag (29h for an OPNA; an OPN ignores it)
        call opnw
        xor a
        ld (pqcnt),a
        ld a,8
        out (0E4h),a
        call pqta
        call uswt
        ld (SBRES+9),a
        ld bc,2730h
        call opnw
        ld a,5
        ld hl,m_us4
        call qlabel
        ld hl,SBRES+8
        ld bc,ux4
        ld a,5
        call o2chk2

        ld a,6                  ; 5: the ADPCM RAMs
        ld hl,m_us5
        call qlabel
        ld b,0FFh
        call opnr
        cp 1
        jr z,us5
        ld hl,m_usnone2
        call print
        jr us6
us5:    push de
        xor a
        ld (ucp),a
        ld a,0AAh
        call uadw
        ld a,1
        ld (ucp),a
        ld a,55h
        call uadw
        xor a
        ld (ucp),a
        call uadr
        ld (SBRES+0Ah),a
        ld a,1
        ld (ucp),a
        call uadr
        ld (SBRES+0Bh),a
        pop de
        ld hl,SBRES+0Ah
        ld bc,ux5
        ld a,6
        call o2chk2

us6:    ld bc,2730h             ; put things back: the board's timers stopped, flags cleared, 29h = 80h
        call s2sbw1
        ld bc,1080h
        call s2sbw2
        ld bc,1000h
        call s2sbw2
        ld bc,2980h
        call s2sbw1
        xor a
        out (0AAh),a
        ld a,(us32)
        out (32h),a
usdone: ld a,0AAh
        ld (SBRES+3Fh),a
        ld hl,m_pqend
        ld de,TV+ROW*10+2
        call print
uskey:  call getkey
        cp ' '
        jp z,uspage
        cp 1Bh
        jp z,tmexit
        jr uskey

; --- AAh = A, the board's timer A flag set with DI, then EI for a while: A = interrupts taken
usirq:  di
        out (0AAh),a
        ld bc,2730h
        call s2sbw1
        xor a
        ld (pqcnt),a
        ld a,8
        out (0E4h),a
        call sbta
; --- EI for a while, then DI: A = interrupts taken since PQCNT was cleared
uswt:   ei
        call pqwt
        call pqwt
        di
        ld a,(pqcnt)
        ret

; --- the board's timer A flag set (NA = 1023, its flag enabled), then the timer stopped: the flag stays
sbta:   ld bc,2730h
        call s2sbw1
        ld bc,24FFh
        call s2sbw1
        ld bc,2503h
        call s2sbw1
        ld bc,2715h
        call s2sbw1
        call pqwt
        ld bc,2704h
        jr s2sbw1

; --- the board's first half: register B = C
s2sbw1:   in a,(0A8h)
        rlca
        jr c,s2sbw1
        ld a,b
        out (0A8h),a
        ld a,c
        out (0A9h),a
        ret

; --- the board's second half: register B = C
s2sbw2:   in a,(0A8h)
        rlca
        jr c,s2sbw2
        ld a,b
        out (0ACh),a
        ld a,c
        out (0ADh),a
        ret

; --- A = the board's register B (first half)
sbr1:   ld a,b
        out (0A8h),a
        in a,(0A9h)
        ret

; --- second half of the chip UCP picks (0 built-in, 1 the board): write B = C; read B; status
uw2:    ld a,(ucp)
        or a
        jp z,op2w
        jr s2sbw2
ur2:    ld a,(ucp)
        or a
        ld a,b
        jr nz,ur2b
        out (46h),a
        in a,(47h)
        ret
ur2b:   out (0ACh),a
        in a,(0ADh)
        ret
ust2:   ld a,(ucp)
        or a
        jr nz,ust2b
        in a,(46h)
        ret
ust2b:  in a,(0ACh)
        ret

; --- 32 bytes of A to ADPCM unit 0 (8-bit RAM) of the chip UCP picks, waiting for BRDY
uadw:   ld (ubyte),a
        ld bc,0001h
        call uw2
        ld bc,0060h             ; memory write
        call uw2
        call uaddr
        ld e,32
uaw1:   ld a,(ubyte)
        ld c,a
        ld b,08h
        call uw2
        call ubrdy
        dec e
        jr nz,uaw1
uaend:  ld bc,0001h
        call uw2
        ld bc,0000h
        jp uw2

; --- A = the first byte of ADPCM unit 0 of the chip UCP picks (after the two dummy reads)
uadr:   ld bc,0001h
        call uw2
        ld bc,0020h             ; memory read
        call uw2
        call uaddr
        ld b,08h
        call ur2
        call ubrdy
        ld b,08h
        call ur2
        call ubrdy
        ld b,08h
        call ur2
        push af
        call uaend
        pop af
        ret

; --- 8-bit RAM, start and stop unit 0, limit FFFFh
uaddr:  ld hl,uatab
ua1:    ld b,(hl)
        inc hl
        ld c,(hl)
        inc hl
        call uw2
        ld a,b
        cp 0Dh
        jr nz,ua1
        ret
uatab:  db 01h, 02h, 02h, 00h, 03h, 00h, 04h, 00h, 05h, 00h, 0Ch, 0FFh, 0Dh, 0FFh

; --- until BRDY (status bit 3), 256 tries at most
ubrdy:  ld d,0
ub1:    call ust2
        and 08h
        ret nz
        dec d
        jr nz,ub1
        ret

ucp:    db 0
ubyte:  db 0
us32:   db 0
ux2:    db 01h, 01h, 00h
ux3:    db 1, 0, 1
ux4:    db 0, 1
ux5:    db 0AAh, 55h

m_ustitle: db "M88-Custom test disk - Sound Board II (OPNA at A8h)", 0
m_us1:  db "1 ID (A8h reg FFh), port AAh", 0
m_usinfo: db "(01, info) ", 0
m_usnone: db "no Sound Board II", 0
m_us2:  db "2 Timer A flag: A8h ACh 44h", 0
m_us3:  db "3 IRQ with AAh = 00, 80, 00", 0
m_us4:  db "4 32h = 0: board, built-in", 0
m_us5:  db "5 ADPCM RAMs: built-in, board", 0
m_usnone2: db "none (no built-in OPNA)", 0
