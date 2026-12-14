; ---------------------------------------------------------------------------
;  Page Y: interrupt acceptance, on track 10 (1000h-1FFFh, loaded with tracks 8 and 9)
;  When the Z80 takes an interrupt that is already waiting, as the Z80 data sheet gives it: never right after EI
;  (the next instruction runs first), and an instruction runs whole, prefixes and all. The request is the OPN's
;  timer A flag (level 4, IM 2, 29h = 81h), set with DI; the handler notes its return address and BC, and returns
;  with interrupts off, so one is taken. Each case: the interrupts taken, the return address less the expected.
;    1 EI; LD A,1: after LD A,1 (01 00)
;    2 EI; EI; EI; NOP: after the NOP (01 00)
;    3 EI; DI; NOP: none (00)
;    4 EI; HALT: after the HALT (01 00)
;    5 EI; LDIR with BC = 16: at the LDIR, after one byte: BC = 15 (01 00 0F)
;    6 EI; LD IX,1234h: after the whole instruction (01 00)
;    7 EI; DD prefix on a NOP: after the NOP (01 00)
;    8 a call to EI; RET: after the CALL (01 00)
;    9 IM 1: through RST 38h (01 00)
;    E8C0h-E8D1h the results, +3Eh runs, +3Fh AAh at the end
; ---------------------------------------------------------------------------

YRES    equ 0E8C0h

ycpage: di
        ld sp,0C000h
        ld hl,YRES+3Eh          ; runs (main zeroes it)
        inc (hl)
        call cls
        ld hl,m_yctitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(YRES+3Eh)
        call hex2
        xor a
        out (0E6h),a            ; no clock, no VRTC
        in a,(32h)
        ld (yc32),a
        ld hl,ivtab             ; page A's handlers, level 4 this page's
        ld de,IVEC
        ld bc,16
        ldir
        ld hl,ycint
        ld (IVEC+8),hl
        ld a,IVEC/256
        ld i,a
        im 2
        ld a,(yc32)             ; the sound chip's interrupt unmasked (32h bit 7)
        and 7Fh
        out (32h),a
        ld bc,2D00h
        call opnw
        ld bc,1000h
        call op2w
        ld bc,2981h             ; timer A's flag drives the interrupt
        call opnw

        call yarm               ; 1
        ei
        ld a,1
y1e:    ld de,y1e
        ld hl,YRES+0
        call ysave
        call yarm               ; 2
        ei
        ei
        ei
        nop
y2e:    ld de,y2e
        ld hl,YRES+2
        call ysave
        call yarm               ; 3
        ei
        di
        nop
        ld a,(yccnt)
        ld (YRES+4),a
        call yend
        call yarm               ; 4
        ei
        halt
y4e:    ld de,y4e
        ld hl,YRES+5
        call ysave
        call yarm               ; 5
        ld hl,0B000h
        ld de,0B100h
        ld bc,16
        ei
y5l:    ldir
        ld de,y5l
        ld hl,YRES+7
        call ysave
        ld a,(ybc)
        ld (YRES+9),a
        call yarm               ; 6
        ei
        db 0DDh, 21h, 34h, 12h  ; LD IX,1234h
y6e:    ld de,y6e
        ld hl,YRES+0Ah
        call ysave
        call yarm               ; 7
        ei
        db 0DDh                 ; a prefix
        nop
y7e:    ld de,y7e
        ld hl,YRES+0Ch
        call ysave
        call yarm               ; 8
        call yeiret
y8e:    ld de,y8e
        ld hl,YRES+0Eh
        call ysave
        ld hl,0038h             ; 9: IM 1, RST 38h to the handler
        ld de,ysv38
        ld bc,3
        ldir
        ld a,0C3h
        ld (0038h),a
        ld hl,ycint
        ld (0039h),hl
        call yarm
        im 1
        ei
        nop
y9e:    ld de,y9e
        ld hl,YRES+10h
        call ysave
        im 2
        ld hl,ysv38
        ld de,0038h
        ld bc,3
        ldir

        ld bc,2980h             ; the chip as page P leaves it
        call opnw
        ld a,(yc32)
        out (32h),a

        ld hl,ycx1              ; the rows
        ld de,YRES+0
        ld a,2
        ld bc,m_yc1
        call ycr2
        ld hl,ycx1
        ld de,YRES+2
        ld a,3
        ld bc,m_yc2
        call ycr2
        ld hl,ycx3
        ld de,YRES+4
        ld a,1
        ld (ganum),a
        ld a,4
        ld bc,m_yc3
        call garown
        ld hl,ycx1
        ld de,YRES+5
        ld a,5
        ld bc,m_yc4
        call ycr2
        ld hl,ycx5
        ld de,YRES+7
        ld a,3
        ld (ganum),a
        ld a,6
        ld bc,m_yc5
        call garown
        ld hl,ycx1
        ld de,YRES+0Ah
        ld a,7
        ld bc,m_yc6
        call ycr2
        ld hl,ycx1
        ld de,YRES+0Ch
        ld a,8
        ld bc,m_yc7
        call ycr2
        ld hl,ycx1
        ld de,YRES+0Eh
        ld a,9
        ld bc,m_yc8
        call ycr2
        ld hl,ycx1
        ld de,YRES+10h
        ld a,10
        ld bc,m_yc9
        call ycr2

        ld a,0AAh
        ld (YRES+3Fh),a
        ld hl,m_kfend
        ld de,TV+ROW*14+2
        call print
yckey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,ycpage
        jr yckey

; --- a row of 2 bytes (page W's garown)
ycr2:   push af
        ld a,2
        ld (ganum),a
        pop af
        jp garown

; --- the request armed: timer A's flag set with interrupts off, the count cleared, E4h open
yarm:   di
        xor a
        ld (yccnt),a
        ld hl,0
        ld (yret),hl
        ld a,8
        out (0E4h),a
        jp pqta

; --- the count and the return address less DE to HL; then yend
ysave:  di
        ld a,(yccnt)
        ld (hl),a
        inc hl
        push hl
        ld hl,(yret)
        or a
        sbc hl,de
        ld a,l
        pop hl
        ld (hl),a
; --- the flag cleared; a request still waiting is taken now
yend:   di
        ld bc,2730h
        call opnw
        ld a,8
        out (0E4h),a
        ei
        nop
        nop
        di
        ret

yeiret: ei
        ret

; --- the handler: the return address and BC noted, counted; back with interrupts off
ycint:  ex (sp),hl
        ld (yret),hl
        ex (sp),hl
        ld (ybc),bc
        push af
        ld a,(yccnt)
        inc a
        ld (yccnt),a
        pop af
        ret

yc32:   db 0
yccnt:  db 0
yret:   dw 0
ybc:    dw 0
ysv38:  ds 3

ycx1:   db 01h, 00h
ycx3:   db 00h
ycx5:   db 01h, 00h, 0Fh

m_yctitle: db "M88-Custom test disk - interrupt acceptance", 0
m_yc1:  db "1 EI; LD A,1", 0
m_yc2:  db "2 EI; EI; EI; NOP", 0
m_yc3:  db "3 EI; DI; NOP", 0
m_yc4:  db "4 EI; HALT", 0
m_yc5:  db "5 EI; LDIR (16)", 0
m_yc6:  db "6 EI; LD IX,1234h", 0
m_yc7:  db "7 EI; DD prefix; NOP", 0
m_yc8:  db "8 CALL to EI; RET", 0
m_yc9:  db "9 IM 1, RST 38h", 0
