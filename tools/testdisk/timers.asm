; ---------------------------------------------------------------------------
;  Page J: sound chip timers
;  The OPN/OPNA's timers A and B (registers 24h-27h) and the prescaler (2Dh-2Fh). Timer A's period is
;  72 x (1024 - NA) clocks, timer B's 1152 x (256 - NB) (at /6, the prescaler after a reset). Register 27h:
;  bits 0-1 load (run) A and B, bits 2-3 let them set their flags (port 44h bits 0-1), bits 4-5 reset the
;  flags. The counts are taken with both timers started by one write, polling the flags.
;    1 timer A's overflows in 4 periods of timer B (NB = 0), NA = 0, 512, 768, 896 (16 32 64 128)
;    2 timer B's overflows in 16 periods of timer A (NA = 0), NB = 0, 128, 192, 240 (4 8 16 64)
;    3 timer B loaded without its flag enabled (27h = 02h), 9 frames: the flag (0)
;    4 timer B stopped (load bit cleared) after its first overflow, 9 frames: the flag (0)
;    5 timer A (NA = 0) overflows in 60 frames with the prescaler at /6 (2Dh), /3 (2Dh, 2Eh) and /2 (2Fh):
;      18.46 ms, 9.23 ms and 6.15 ms in BASIC's 1.063 s (57 115 172, within 1)
;    RES2+20h-27h counts 1 and 2; +28h-29h flags 3 and 4; +2Ah-2Ch counts 5; +3Eh runs; +3Fh AAh at the end
; ---------------------------------------------------------------------------

JRES2   equ RES2+20h

tjpage: di
        ld sp,0C000h
        ld hl,JRES2+1Eh         ; runs (main zeroes it)
        inc (hl)
        ld hl,JRES2
        ld b,30
tjclr:  ld (hl),0FFh
        inc hl
        djnz tjclr
        call cls
        ld hl,m_tjtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(JRES2+1Eh)
        call hex2
        in a,(OPA)
        cp 0FFh
        jr nz,tj0
        ld hl,w_none
        ld de,TV+ROW*2+2
        call print
        jp tjdone
tj0:    ld bc,2D00h             ; the prescaler as after a reset: /6
        call opnw

        ; 1: timer A in 4 periods of timer B
        ld a,2
        ld (adrow),a
        ld hl,m_tj1
        call qlabel
        push de
        ld hl,tjna
        ld de,JRES2
        ld b,4
tj1a:   push bc
        push de
        ld c,(hl)               ; NA's top 8 bits (the low 2 bits stay 0)
        inc hl
        push hl
        ld b,24h
        call opnw
        ld bc,2500h
        call opnw
        ld bc,2600h
        call opnw
        ld de,0102h             ; count A (1) in periods of B (2)
        ld a,4
        call tjcount
        pop hl
        pop de
        ld (de),a
        inc de
        pop bc
        djnz tj1a
        pop de
        ld hl,JRES2
        ld bc,tjx1
        call tjshow4

        ; 2: timer B in 16 periods of timer A
        ld a,3
        ld (adrow),a
        ld hl,m_tj2
        call qlabel
        push de
        ld bc,2400h
        call opnw
        ld bc,2500h
        call opnw
        ld hl,tjnb
        ld de,JRES2+4
        ld b,4
tj2a:   push bc
        push de
        ld c,(hl)
        inc hl
        push hl
        ld b,26h
        call opnw
        ld de,0201h             ; count B in periods of A
        ld a,16
        call tjcount
        pop hl
        pop de
        ld (de),a
        inc de
        pop bc
        djnz tj2a
        pop de
        ld hl,JRES2+4
        ld bc,tjx2
        call tjshow4

        ; 3: loaded, flag not enabled
        ld a,4
        ld (adrow),a
        ld hl,m_tj3
        call qlabel
        push de
        ld bc,2600h
        call opnw
        ld bc,2732h             ; reset the flags, load B, no enable
        call opnw
        ld b,9
        call waitfr
        in a,(OPA)
        and 2
        rrca
        ld (JRES2+8),a
        ld bc,2730h
        call opnw
        pop de
        ld a,(JRES2+8)
        call adzero

        ; 4: the load bit cleared stops the timer
        ld a,5
        ld (adrow),a
        ld hl,m_tj4
        call qlabel
        push de
        ld bc,273Ah             ; reset, load B, enable B
        call opnw
tj4a:   in a,(OPA)
        and 2
        jr z,tj4a               ; the first overflow
        ld bc,2728h             ; reset B, enable B, load off
        call opnw
        ld b,9
        call waitfr
        in a,(OPA)
        and 2
        rrca
        ld (JRES2+9),a
        ld bc,2730h
        call opnw
        pop de
        ld a,(JRES2+9)
        call adzero

        ; 5: the prescaler
        ld a,6
        ld (adrow),a
        ld hl,m_tj5
        call qlabel
        push de
        ld bc,2400h
        call opnw
        ld bc,2500h
        call opnw
        ld bc,2D00h             ; /6
        call opnw
        call tjframes
        ld (JRES2+0Ah),a
        ld bc,2D00h             ; /3: 2Dh, then 2Eh
        call opnw
        ld bc,2E00h
        call opnw
        call tjframes
        ld (JRES2+0Bh),a
        ld bc,2F00h             ; /2
        call opnw
        call tjframes
        ld (JRES2+0Ch),a
        ld bc,2D00h             ; back to /6
        call opnw
        pop de
        ld hl,JRES2+0Ah
        ld b,3
        ld c,0                  ; how many are off by more than 1
        push hl
        ld hl,tjx5
        ld (tjexp),hl
        pop hl
tj5a:   ld a,(hl)
        push hl
        push bc
        ld l,a
        ld h,0
        call decw
        inc de
        pop bc
        pop hl
        ld a,(hl)               ; the count again (DECW used A)
        push hl
        ld hl,(tjexp)
        sub (hl)                ; measured - expected
        inc hl
        ld (tjexp),hl
        pop hl
        inc a                   ; -1..+1 -> 0..2
        cp 3
        jr c,tj5b
        inc c
tj5b:   inc hl
        djnz tj5a
        ld hl,m_tjx5
        call print
        ld a,c
        or a
        ld a,(adrow)
        call qok

tjdone: ld bc,2730h
        call opnw
        ld a,0AAh
        ld (JRES2+1Fh),a
        ld hl,m_tjend
        ld de,TV+ROW*8+2
        call print
tjkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,tjpage
        jr tjkey

; --- both timers started together; A = overflows of the timer in E (1: A, 2: B) to wait for, D = the
;     timer to count. A = its count
tjcount: ld (tjn),a
        push de
        ld bc,273Fh             ; reset both flags, load and enable both
        call opnw
        pop de
        ld h,0
tjc1:   in a,(OPA)
        ld l,a
        and d
        jr z,tjc2
        inc h
        ld a,d
        call tjres
tjc2:   ld a,l
        and e
        jr z,tjc1
        ld a,e
        call tjres
        ld a,(tjn)
        dec a
        ld (tjn),a
        jr nz,tjc1
        ld bc,2730h             ; both stopped
        call opnw
        ld a,h
        ret
; --- reset flag A (1) or B (2), both still loaded and enabled
tjres:  add a,a
        add a,a
        add a,a
        add a,a                 ; 10h / 20h
        or 0Fh
        ld c,a
        ld b,27h
        jp opnw

; --- timer A's overflows in 60 frames, from a VRTC rising edge
tjframes: ld b,1
        call waitfr
        ld bc,2715h             ; reset A, load A, enable A
        call opnw
        ld h,0
        ld e,60
        ld d,20h
tjf1:   in a,(OPA)
        and 1
        jr z,tjf2
        inc h
        ld bc,2715h
        call opnw
tjf2:   in a,(40h)
        and 20h
        cp d
        jr z,tjf1
        ld d,a
        or a
        jr z,tjf1               ; VRTC fell
        dec e
        jr nz,tjf1
        ld bc,2730h
        call opnw
        ld a,h
        ret

; --- at DE: the 4 bytes at HL in decimal, " (expect", those at BC; OK on row ADROW when all within 1
tjshow4: ld (tjexp),bc
        ld b,4
        ld c,0
tjs1:   ld a,(hl)
        push hl
        push bc
        ld l,a
        ld h,0
        call decw
        inc de
        pop bc
        pop hl
        ld a,(hl)               ; the count again (DECW used A)
        push hl
        ld hl,(tjexp)
        sub (hl)
        inc hl
        ld (tjexp),hl
        pop hl
        inc a
        cp 3
        jr c,tjs2
        inc c
tjs2:   inc hl
        djnz tjs1
        push bc
        ld hl,m_vtexp
        call print
        ld hl,(tjexp)
        ld bc,-4
        add hl,bc
        ld b,4
tjs3:   ld a,(hl)
        push hl
        push bc
        ld l,a
        ld h,0
        call decw
        ld a,' '
        ld (de),a
        inc de
        pop bc
        pop hl
        inc hl
        djnz tjs3
        dec de
        ld a,')'
        ld (de),a
        pop bc
        ld a,c
        or a
        ld a,(adrow)
        jp qok

tjn:    db 0
tjexp:  dw 0
tjna:   db 00h, 80h, 0C0h, 0E0h ; NA = 0, 512, 768, 896
tjnb:   db 0, 128, 192, 240
tjx1:   db 16, 32, 64, 128
tjx2:   db 4, 8, 16, 64
tjx5:   db 57, 115, 172

m_tjtitle: db "M88-Custom test disk - sound chip timers", 0
m_tj1:  db "1 A in 4 of B, NA 0-896", 0
m_tj2:  db "2 B in 16 of A, NB 0-240", 0
m_tj3:  db "3 B loaded, flag off: flag", 0
m_tj4:  db "4 B load bit cleared: flag", 0
m_tj5:  db "5 A in 60 frames, /6 /3 /2", 0
m_tjx5: db "(expect 57 115 172)", 0
m_tjend: db "SPACE: run again   ESC: menu", 0
