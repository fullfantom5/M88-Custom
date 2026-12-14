; ---------------------------------------------------------------------------
;  M88-Custom test disk
;  Boots in N88-BASIC V2 (the BASIC ROM loads track 0 sector 1 to C000h and calls it); the IPL loads
;  the rest of track 0 and track 1 (C100h-DFFFh) through the disk unit. A menu picks a page:
;    1 the disk unit (disk.asm), 2 sound (sound.asm), 3 timing (timing.asm), 4 keyboard (keyboard.asm),
;    5 screen (screen.asm), 6 memory (memory.asm),
;    7 text (text.asm), 8 calendar clock, 9 kanji ROM, 0 text screen modes (on track 2 at A000h),
;    A interrupts, B joystick and mouse, C CPU instructions (intr.asm, joy.asm, cpu.asm, on track 3 at 9000h),
;    D palette and layers (pal.asm, on track 4 at 8400h)
;    E graphics display modes (gmode.asm, on track 4)
;    F CRTC retrace timing (vrtc.asm, on track 4)
;    G instruction timing (tinst.asm, on track 5 at 6000h, in the RAM under the BASIC ROM)
;    H ADPCM memory (adpmem.asm, on track 5)
;    I DMA controller and CRTC status (dmac.asm, on track 5)
;    J sound chip timers (timers.asm, on track 5)
;    (the text page, text.asm, is on track 4 too, for room in tracks 0-1)
;  Each page shows its results on the text screen and keeps them at RES (E000h) for the API.
; ---------------------------------------------------------------------------

TV      equ 0F3C8h              ; N88-BASIC text screen: 80 characters + 40 attribute bytes a row
ROW     equ 120
RES     equ 0E000h              ; results: "M88T", run counts (+4 disk, +5 sound, +6 timing, +7 screen, +8 memory, +9 text, +0Ah calendar, +0Bh kanji, +0Ch screen modes, +0Dh interrupts, +0Eh joystick, +0Fh CPU), then the pages' bytes
BUF1    equ 0E100h
BUF2    equ 0E200h
PROG    equ 0C100h
NSEC    equ 15                  ; sectors 2-16 of track 0, then all of track 1 (to D000h)

; disk unit commands (DISK.ROM)
C_WRITE equ 01h                 ; n, drive, track, sector, then n*256 bytes
C_READ  equ 02h                 ; n, drive, track, sector (into the unit's buffer)
C_SEND  equ 03h                 ; the unit sends what C_READ read
C_RES   equ 06h                 ; result: 80h write OK, C0h read OK, 81h error
C_DRV   equ 07h                 ; drive status byte

; ---------------------------------------------------------------------------
;  IPL: track 0 sector 1
        org 0C000h
ipl:    di
        ld sp,0C000h
        ld b,NSEC
        ld c,0
        ld d,0
        ld e,2
        ld hl,PROG
        call rdsec
        cp 0C0h
        jr nz,iplerr
        ld b,16
        ld c,0
        ld d,1
        ld e,1
        ld hl,0D000h
        call rdsec
        cp 0C0h
        jp z,main
iplerr: ld hl,m_iplerr
        ld de,TV
        call print
iplhalt: jr iplhalt

; --- send A as a command: ATN on, wait for RFD, ATN off, then the byte
sendcmd: push af
        ld a,0Fh
        out (0FFh),a
scw1:   in a,(0FEh)
        bit 1,a
        jr z,scw1
        ld a,0Eh
        out (0FFh),a
        pop af
        jr sendb2

; --- send A: wait for RFD, data, DAV on, wait for DAC, DAV off, wait for DAC off
sendbyte: push af
sbw1:   in a,(0FEh)
        bit 1,a
        jr z,sbw1
        pop af
sendb2: out (0FDh),a
        ld a,09h
        out (0FFh),a
sbw2:   in a,(0FEh)
        bit 2,a
        jr z,sbw2
        ld a,08h
        out (0FFh),a
sbw3:   in a,(0FEh)
        bit 2,a
        jr nz,sbw3
        ret

; --- receive into A: RFD on, wait for DAV, RFD off, data, DAC on, wait for DAV off, DAC off
recvbyte: ld a,0Bh
        out (0FFh),a
rbw1:   in a,(0FEh)
        bit 0,a
        jr z,rbw1
        ld a,0Ah
        out (0FFh),a
        in a,(0FCh)
        push af
        ld a,0Dh
        out (0FFh),a
rbw2:   in a,(0FEh)
        bit 0,a
        jr nz,rbw2
        ld a,0Ch
        out (0FFh),a
        pop af
        ret

; --- send the four parameters B (sectors), C (drive), D (track), E (sector)
params: ld a,b
        call sendbyte
        ld a,c
        call sendbyte
        ld a,d
        call sendbyte
        ld a,e
        jp sendbyte

; --- the result byte of the last command
getres: ld a,C_RES
        call sendcmd
        jp recvbyte

; --- read B sectors from drive C, track D, sector E to HL; A = result (C0h OK)
rdsec:  ld a,C_READ
        call sendcmd
        call params
        call getres
        cp 0C0h
        ret nz
        push af
        ld a,C_SEND
        call sendcmd
        ld c,0
rds1:   call recvbyte
        ld (hl),a
        inc hl
        dec c
        jr nz,rds1
        djnz rds1
        pop af
        ret

; --- text at HL (0 ends it) to the screen at DE
print:  ld a,(hl)
        or a
        ret z
        ld (de),a
        inc hl
        inc de
        jr print

m_iplerr: db "Test disk: could not load the program from tracks 0-2", 0

        ds 0C100h - $, 0

; ---------------------------------------------------------------------------
;  The program: C100h-DFFFh
        org PROG
main:   ld b,16                 ; track 2 to A000h: the pages that no longer fit C100h-DEFFh
        ld c,0
        ld d,2
        ld e,1
        ld hl,0A000h
        call rdsec
        cp 0C0h
        jp nz,iplerr
        ld b,16                 ; track 3 to 9000h: the interrupts page
        ld c,0
        ld d,3
        ld e,1
        ld hl,9000h
        call rdsec
        cp 0C0h
        jp nz,iplerr
        ld b,12                 ; track 4 sectors 1-12 to 8400h: the palette page
        ld c,0
        ld d,4
        ld e,1
        ld hl,8400h
        call rdsec
        cp 0C0h
        jp nz,iplerr
        ld b,16                 ; track 5 to 6000h, the RAM under the ROM: the instruction timing page
        ld c,0
        ld d,5
        ld e,1
        ld hl,6000h
        call rdsec
        cp 0C0h
        jp nz,iplerr
        ld b,16                 ; track 6 to 5000h, also under the ROM: the FDC page
        ld c,0
        ld d,6
        ld e,1
        ld hl,5000h
        call rdsec
        cp 0C0h
        jp nz,iplerr
        ld b,16                 ; track 7 to 4000h, also under the ROM: CPU instructions 2
        ld c,0
        ld d,7
        ld e,1
        ld hl,4000h
        call rdsec
        cp 0C0h
        jp nz,iplerr
        ld a,'M'
        ld (RES),a
        ld a,'8'
        ld (RES+1),a
        ld (RES+2),a
        ld a,'T'
        ld (RES+3),a
        ld hl,RES+4
        ld b,252                ; to RES+FFh
mclr:   ld (hl),0FFh
        inc hl
        djnz mclr
        xor a
        ld (RES+4),a
        ld (RES+5),a
        ld (RES+6),a
        ld (RES+7),a
        ld (RES+8),a
        ld (RES+9),a
        ld (RES+0Ah),a
        ld (RES+0Bh),a
        ld (RES+0Ch),a
        ld (RES+0Dh),a
        ld (RES+0Eh),a
        ld (RES+0Fh),a
        ld (IRES+7Eh),a         ; the palette page's runs
        ld (IRES+9Eh),a         ; the graphics modes page's runs
        ld (IRES+0BEh),a        ; the retrace timing page's runs
        ld (IRES+0EEh),a        ; the instruction timing page's runs
        ld (RES2+0Eh),a         ; the ADPCM memory page's runs
        ld (RES2+1Eh),a         ; the DMA page's runs
        ld (RES2+3Eh),a         ; the sound timers page's runs
        ld (RES2+7Eh),a         ; the FDC page's runs
        ld (RES2+0BEh),a        ; the USART page's runs
        ld (RES2+0FEh),a        ; the ADPCM playback page's runs
        ld (RES3+3Eh),a         ; the disk unit timing page's runs
        ld (RES3+7Eh),a         ; the CPU instructions 2 page's runs
        ld (RES3+0BEh),a        ; the OPNA flags page's runs
        ld (RES3+0FEh),a        ; the memory 2 page's runs
        ld (0E7FEh),a           ; the FDC format page's runs
        ld (0E63Eh),a           ; the 8255 link page's runs
        ld (0E67Eh),a           ; the calendar data out page's runs
        ld (0E6BEh),a           ; the Sound Board II page's runs
        ld (0E83Eh),a           ; the FDC seeks page's runs
        ld (0E87Eh),a           ; the graphics ALU 2 page's runs
        ld (0E8BEh),a           ; the memory waits page's runs
        ld (0E8FEh),a           ; the interrupt acceptance page's runs
        ld (0E93Eh),a           ; the R register page's runs
        ld (0E97Eh),a           ; the SSG I/O ports page's runs
        ld (0E9BEh),a           ; the OPN busy flag page's runs
        ld (0E9FEh),a           ; the OPN register reads page's runs
        ld (0EAFEh),a           ; the FDC 3 page's runs
        ld (0EBFEh),a           ; the FDC 4 page's runs
        ld (0ECFEh),a           ; the FDC 5 page's runs
        ld (0EDFEh),a           ; the tape page's runs
        ld (0EEFEh),a           ; the tape record page's runs

menu:   di
        ld sp,0C000h
        call cls
        ld hl,m_title
        ld de,TV+2
        call print
        ld a,(mpage)            ; menu page 1 or 2
        or a
        ld hl,mtab              ; the menu's lines (track 2): row, column, text
        jr z,mm1
        ld hl,mtab2
mm1:    ld a,(hl)
        or a
        jr z,mm2
        inc hl
        ld b,(hl)
        inc hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        push hl
        ex de,hl
        call rowcol
        call print
        pop hl
        jr mm1
mm2:
mkey:   call getkey
        cp ' '                  ; SPACE: the other menu page
        jr nz,mpg1
        ld a,(mpage)
        xor 1
        ld (mpage),a
        jp menu
mpg1:   ld c,a
        ld a,(mpage)
        or a
        ld a,c
        jr z,mpg2
        ld hl,ycpage            ; menu page 2
        cp 'Y'
        jp z,mtr10
        ld hl,zrpage
        cp 'Z'
        jp z,mtr10
        ld hl,sipage
        cp 'A'
        jp z,mtr10
        ld hl,obpage
        cp 'B'
        jp z,mtr10
        ld hl,rbpage
        cp 'C'
        jp z,mtr10
        ld hl,f3page
        cp 'D'
        jp z,mtr10
        ld hl,f4page
        cp 'E'
        jp z,mtr10
        ld hl,f5page
        cp 'F'
        jp z,mtr10
        ld hl,tgpage
        cp 'G'
        jp z,mtr10
        ld hl,thpage
        cp 'H'
        jp z,mtr10
        jp mkey
mpg2:
        cp '1'
        jp z,diskpage
        cp '2'
        jp z,soundpage
        cp '3'
        jp z,timepage
        cp '4'
        jp z,kbpage
        cp '5'
        jp z,scrpage
        cp '6'
        jp z,mempage
        cp '7'
        jp z,textpage
        cp '8'
        jp z,calpage
        cp '9'
        jp z,kjpage
        cp '0'
        jp z,mdpage
        cp 'A'
        jp z,itpage
        cp 'B'
        jp z,jypage
        cp 'C'
        jp z,cppage
        cp 'D'
        jp z,plpage
        cp 'E'
        jp z,gmpage
        cp 'F'
        jp z,vtpage
        ld hl,tmpage
        cp 'G'
        jp z,ramgo
        ld hl,adpage
        cp 'H'
        jp z,ramgo
        ld hl,dmpage
        cp 'I'
        jp z,ramgo
        ld hl,tjpage
        cp 'J'
        jp z,ramgo
        ld hl,kfpage
        cp 'K'
        jp z,ramgo
        ld hl,ulpage
        cp 'L'
        jp z,ramgo
        ld hl,mppage
        cp 'M'
        jp z,ramgo
        ld hl,dtpage
        cp 'N'
        jp z,ramgo
        ld hl,o2page
        cp 'O'
        jp z,ramgo
        ld hl,pqpage
        cp 'P'
        jp z,ramgo
        ld hl,mqpage
        cp 'Q'
        jp z,ramgo
        ld hl,rfpage
        cp 'R'
        jr z,mtr8
        ld hl,lspage
        cp 'S'
        jr z,mtr8
        ld hl,tcpage
        cp 'T'
        jr z,mtr8
        ld hl,uspage
        cp 'U'
        jr z,mtr8
        ld hl,vspage
        cp 'V'
        jr z,mtr8
        ld hl,gapage
        cp 'W'
        jr z,mtr8
        ld hl,xwpage
        cp 'X'
        jp nz,mkey
mtr10:  push hl                 ; track 10 to 1000h-1FFFh, track 11 to 0100h-0FFFh, track 12 to 7000h-7FFFh, then tracks 8-9
        ld bc,1000h
        ld de,0A01h
        ld hl,1000h
        call rdsec
        ld bc,0F00h
        ld de,0B02h
        ld hl,0100h
        call rdsec
        ld bc,1000h
        ld de,0C01h
        ld hl,7000h
        call rdsec
        pop hl
mtr8:   push hl                 ; tracks 8-9 to 2000h-3FFFh each time (page O uses 0100h-3FFFh)
        ld bc,1000h
        ld de,0801h
        ld hl,2000h
        push bc
        call rdsec
        pop bc
        ld de,0901h
        call rdsec
        pop hl
        jp ramgo

; --- the pages on track 5 run from the RAM under the ROM (31h bit 1): in to HL, out to the menu
ramgo:  ld a,(B31)
        or 02h
        out (31h),a
        jp (hl)
tmexit: ld a,(B31)
        out (31h),a
        jp menu

        include "disk.asm"
        include "sound.asm"
        include "timing.asm"
        include "keyboard.asm"
        include "screen.asm"
        include "memory.asm"

; ---------------------------------------------------------------------------
;  Shared routines

; --- wait for one of the keys in KEYS; A = its code, once the key is up again
getkey: ld hl,keys
gk1:    ld a,(hl)
        inc a
        jr z,getkey
        ld c,(hl)               ; the keyboard row's port
        inc hl
        in a,(c)
        cpl
        and (hl)                ; its bit (0 while held)
        inc hl
        jr nz,gk2
        inc hl
        jr gk1
gk2:    dec hl
        ld b,(hl)
        inc hl
        ld a,(hl)
        push af
gk3:    in a,(c)
        cpl
        and b
        jr nz,gk3
        pop af
        ret

keys:   db 06h, 02h, '1'        ; port, bit, code
        db 06h, 04h, '2'
        db 06h, 08h, '3'
        db 06h, 10h, '4'
        db 06h, 20h, '5'
        db 06h, 40h, '6'
        db 06h, 80h, '7'
        db 07h, 01h, '8'
        db 07h, 02h, '9'
        db 06h, 01h, '0'
        db 09h, 40h, ' '
        db 09h, 80h, 1Bh        ; ESC
        db 02h, 40h, 'F'
        db 04h, 08h, 'S'
        db 04h, 04h, 'R'
        db 02h, 02h, 'A'
        db 02h, 04h, 'B'
        db 02h, 08h, 'C'
        db 02h, 10h, 'D'
        db 02h, 20h, 'E'
        db 02h, 80h, 'G'
        db 03h, 01h, 'H'
        db 03h, 02h, 'I'
        db 03h, 04h, 'J'
        db 03h, 08h, 'K'
        db 03h, 10h, 'L'
        db 03h, 20h, 'M'
        db 03h, 40h, 'N'
        db 03h, 80h, 'O'
        db 04h, 01h, 'P'
        db 04h, 02h, 'Q'
        db 04h, 10h, 'T'
        db 04h, 20h, 'U'
        db 04h, 40h, 'V'
        db 04h, 80h, 'W'
        db 05h, 01h, 'X'
        db 05h, 02h, 'Y'
        db 05h, 04h, 'Z'
        db 0FFh

; --- clear the result field at DE (38 characters), registers kept
clrfield: push af
        push de
        push bc
        ld b,38
clrf1:  ld a,' '
        ld (de),a
        inc de
        djnz clrf1
        pop bc
        pop de
        pop af
        ret

; --- A as two hex digits at DE
hex2:   push af
        rrca
        rrca
        rrca
        rrca
        call hex1
        pop af
hex1:   and 0Fh
        add a,'0'
        cp '9'+1
        jr c,hex1b
        add a,7
hex1b:  ld (de),a
        inc de
        ret

; --- HL in decimal at DE, no leading zeros
decw:   xor a
        ld (decst),a
        ld bc,-10000
        call decd
        ld bc,-1000
        call decd
        ld bc,-100
        call decd
        ld bc,-10
        call decd
        ld a,l
        add a,'0'
        ld (de),a
        inc de
        ret
decd:   ld a,'0'-1
dd1:    inc a
        add hl,bc
        jr c,dd1
        sbc hl,bc
        cp '0'
        jr nz,dd2
        ld c,a
        ld a,(decst)
        or a
        ret z                   ; a leading zero
        ld a,c
dd2:    ld (de),a
        inc de
        ld a,1
        ld (decst),a
        ret
decst:  db 0

; --- blank the 25 rows (the attributes stay as BASIC left them)
cls:    ld hl,TV
        ld c,25
cls1:   ld b,80
cls2:   ld (hl),' '
        inc hl
        djnz cls2
        ld de,40
        add hl,de
        dec c
        jr nz,cls1
        ret

m_title: db "M88-Custom test disk", 0
mpage:  db 0                    ; the menu page shown: 0 or 1
; menu page 2 (in main: track 2 is full)
mtab2:  db 2, 4
        dw m_menuy
        db 3, 4
        dw m_menuz
        db 4, 4
        dw m_menu2a
        db 5, 4
        dw m_menu2b
        db 6, 4
        dw m_menu2c
        db 7, 4
        dw m_menu2d
        db 8, 4
        dw m_menu2e
        db 9, 4
        dw m_menu2f
        db 10, 4
        dw m_menu2g
        db 11, 4
        dw m_menu2h
        db 1, 2
        dw m_mpage2
        db 0
m_menuy: db "Y  Interrupt acceptance", 0
m_menuz: db "Z  R register", 0
m_menu2a: db "A  SSG I/O ports", 0
m_menu2b: db "B  OPN busy flag", 0
m_menu2c: db "C  OPN register reads", 0
m_menu2d: db "D  FDC 3: multi-track, Read Track, Scan (drive 2)", 0
m_menu2e: db "E  FDC 4: errors and odd IDs (drive 2)", 0
m_menu2f: db "F  FDC 5: overrun (drive 2)", 0
m_menu2g: db "G  Tape receive (testtape.cmt)", 0
m_menu2h: db "H  Tape record and play back (blank.t88)", 0
m_mpage2: db "Menu page 2: press Y, Z, A-H, SPACE for page 1.  (ESC on a page returns here)", 0
m_run:  db "run ", 0

; ---------------------------------------------------------------------------
;  Track 2: A000h-AFFFh, loaded by main
        org 0A000h
        include "calendar.asm"
        include "kanji.asm"
        include "modes.asm"
        include "menu.asm"

; ---------------------------------------------------------------------------
;  Track 3: 9000h-9FFFh, loaded by main
        org 9000h
        include "intr.asm"
        include "joy.asm"
        include "cpu.asm"

; ---------------------------------------------------------------------------
;  Track 4: 8400h-8FFFh (sectors 1-12), loaded by main
        org 8400h
        include "pal.asm"
        include "gmode.asm"
        include "text.asm"
        include "vrtc.asm"

; ---------------------------------------------------------------------------
;  Track 5: 6000h-6FFFh, loaded by main into the RAM under the BASIC ROM
        org 6000h
        include "tinst.asm"
        include "adpmem.asm"
        include "dmac.asm"
        include "timers.asm"

; ---------------------------------------------------------------------------
;  Track 6: 5000h-5FFFh, loaded by main into the RAM under the BASIC ROM
        org 5000h
        include "kfdc.asm"
        include "usart.asm"
        include "adplay.asm"
        include "dtime.asm"

; ---------------------------------------------------------------------------
;  Track 7: 4000h-4FFFh, loaded by main into the RAM under the BASIC ROM
        org 4000h
        include "cpu2.asm"
        include "opnirq.asm"
        include "mem2.asm"

; ---------------------------------------------------------------------------
;  Track 8: 2000h-2FFFh, loaded by main each time page R is chosen
        org 2000h
        include "rfdc.asm"
        include "lsio.asm"
        include "tcal.asm"

; ---------------------------------------------------------------------------
;  Track 9: 3000h-3FFFh, loaded with track 8
        org 3000h
        include "sbii.asm"
        include "fseek.asm"
        include "galu.asm"
        include "xwait.asm"

; ---------------------------------------------------------------------------
;  Track 10: 1000h-1FFFh, loaded with tracks 8 and 9 for the pages on menu page 2
        org 1000h
        include "yint.asm"
        include "zreg.asm"
        include "sio2.asm"
        include "obusy.asm"
        include "rback.asm"
        include "fdc3.asm"

; ---------------------------------------------------------------------------
;  Track 11: 0100h-0FFFh (sectors 2-16), loaded with track 10; page O uses this RAM too
        org 0100h
        include "fdc3d.asm"
        include "fdc4.asm"
        include "fdc5.asm"

; ---------------------------------------------------------------------------
;  Track 12: 7000h-7FFFh, loaded with tracks 10 and 11 (page G uses this RAM too)
        org 7000h
        include "tape.asm"
        include "rec.asm"
