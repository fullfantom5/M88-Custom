; ---------------------------------------------------------------------------
;  Page I: DMA controller and CRTC status
;  The uPD8257 (ports 60h-68h) that feeds the text screen to the CRTC on channel 2, and the CRTC's
;  status (port 51h). BASIC leaves channel 2 at F3C8h with count 895Fh (2400 bytes, read) and mode E4h
;  (auto load, stop at TC, channel 2 on); channel 1 is unused, so it can be written freely.
;    1 channel 1's address and count written (1234h, 8ABCh) and read back, low then high (34 12 BC 8A)
;    2 a mode write resets the flip-flop: one byte of channel 1's address, the mode, then 22h 33h:
;      the address reads 3322h (22 33)
;    3 channel 2 during VRTC: reloaded for the next frame (C8 F3 5F 89)
;    4 the status (68h) after a frame: channel 2's TC (bit 2) is set at the end of the block even with
;      auto load, and reading the status clears it: two reads in a row (04 00 in bits 0-3)
;    5 the CRTC's status during display: bit 4 (video enable) set (information: the whole byte)
;    6 channel 2 off for 2 frames: the CRTC's status bit 3 (DMA underrun) set (information: the byte),
;      then BASIC's set-up again: bit 3 clear and bit 4 set (10)
;    RES2+10h-1Dh the bytes above; +1Eh runs; +1Fh AAh when the run has finished
; ---------------------------------------------------------------------------

DRES    equ RES2+10h

dmpage: di
        ld sp,0C000h
        ld hl,DRES+0Eh          ; runs (main zeroes it)
        inc (hl)
        ld hl,DRES
        ld b,14
dmclr:  ld (hl),0FFh
        inc hl
        djnz dmclr
        call cls
        ld hl,m_dmtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(DRES+0Eh)
        call hex2

        ; 1: channel 1 written and read back
        ld a,2
        ld (adrow),a
        ld hl,m_dm1
        call qlabel
        push de
        ld a,0E4h               ; BASIC's mode: also clears the flip-flop
        out (68h),a
        ld a,34h
        out (62h),a
        ld a,12h
        out (62h),a
        ld a,0BCh
        out (63h),a
        ld a,8Ah
        out (63h),a
        ld hl,DRES
        in a,(62h)
        ld (hl),a
        inc hl
        in a,(62h)
        ld (hl),a
        inc hl
        in a,(63h)
        ld (hl),a
        inc hl
        in a,(63h)
        ld (hl),a
        pop de
        ld hl,DRES
        ld bc,dmx1
        ld a,4
        call dmshow

        ; 2: a mode write resets the flip-flop
        ld a,3
        ld (adrow),a
        ld hl,m_dm2
        call qlabel
        push de
        ld a,11h
        out (62h),a             ; the flip-flop now at the high byte
        ld a,0E4h
        out (68h),a             ; ... and back at the low byte
        ld a,22h
        out (62h),a
        ld a,33h
        out (62h),a
        in a,(62h)
        ld (DRES+4),a
        in a,(62h)
        ld (DRES+5),a
        pop de
        ld hl,DRES+4
        ld bc,dmx2
        ld a,2
        call dmshow

        ; 3: channel 2 during VRTC
        ld a,4
        ld (adrow),a
        ld hl,m_dm3
        call qlabel
        push de
        ld b,1
        call waitfr             ; just after VRTC rises
        ld a,0E4h
        out (68h),a             ; the flip-flop at the low byte (the mode as it is)
        in a,(64h)
        ld (DRES+6),a
        in a,(64h)
        ld (DRES+7),a
        in a,(65h)
        ld (DRES+8),a
        in a,(65h)
        ld (DRES+9),a
        pop de
        ld hl,DRES+6
        ld bc,dmx3
        ld a,4
        call dmshow

        ; 4: TC: set at the end of the block, cleared by reading
        ld a,5
        ld (adrow),a
        ld hl,m_dm4
        call qlabel
        push de
        in a,(68h)              ; whatever was there is read (and cleared)
        ld b,1
        call waitfr             ; a frame's block has ended
        in a,(68h)
        and 0Fh
        ld (DRES+0Ah),a
        in a,(68h)
        and 0Fh
        ld (DRES+0Bh),a
        pop de
        ld hl,DRES+0Ah
        ld bc,dmx4
        ld a,2
        call dmshow

        ; 5: the CRTC's status while displaying
        ld a,6
        ld hl,m_dm5
        call qlabel
        in a,(51h)
        ld (DRES+0Ch),a
        call hex2

        ; 6: DMA underrun
        ld a,7
        ld (adrow),a
        ld hl,m_dm6
        call qlabel
        push de
        ld a,0A0h               ; channel 2 off
        out (68h),a
        ld b,2
        call waitfr
        in a,(51h)
        ld (DRES+0Dh),a
        xor a
        call mdset              ; BASIC's 80x20 again
        ld b,2
        call waitfr
        in a,(51h)
        ld (dmtmp),a
        pop de
        ld a,(DRES+0Dh)
        call hex2
        ld hl,m_dmthen
        call print
        ld a,(dmtmp)
        call hex2
        ld hl,m_dm6x
        call print
        ld a,(dmtmp)
        and 18h
        cp 10h
        ld a,7
        call qok

        ld a,0AAh
        ld (DRES+0Fh),a
        ld hl,m_dmend
        ld de,TV+ROW*9+2
        call print
dmkey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,dmpage
        jr dmkey

; --- at DE: A bytes at HL in hex, then " (expect ...)" from BC (the same bytes); OK on row ADROW when equal
dmshow: push bc
        push hl
        push af
        ld b,a
        call qhex
        ld hl,m_vtexp
        call print
        pop af
        pop hl
        pop bc
        push hl
        push bc
        push af
        ld h,b
        ld l,c
        ld b,a
        call qhex
        dec de
        ld a,')'
        ld (de),a
        pop af
        pop de                  ; the expected bytes
        pop hl                  ; the bytes read
        ld b,a
        call qcmp
        ld a,(adrow)
        jp qok

dmtmp:  db 0
dmx1:   db 34h, 12h, 0BCh, 8Ah
dmx2:   db 22h, 33h
dmx3:   db 0C8h, 0F3h, 5Fh, 89h
dmx4:   db 04h, 00h

m_dmtitle: db "M88-Custom test disk - DMA controller and CRTC status", 0
m_dm1:  db "1 Channel 1 read back", 0
m_dm2:  db "2 Mode write resets flip-flop", 0
m_dm3:  db "3 Channel 2 in VRTC", 0
m_dm4:  db "4 Status: TC 2, read again", 0
m_dm5:  db "5 CRTC status (51h), display", 0
m_dm6:  db "6 DMA off: CRTC status", 0
m_dmthen: db ", set up again ", 0
m_dm6x: db " (bit 3 0, 4 1)", 0
m_dmend: db "SPACE: run again   ESC: menu", 0
