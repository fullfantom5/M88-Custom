; ---------------------------------------------------------------------------
;  Page W: graphics ALU 2, on track 9 after page V
;  What page 5 leaves out of the V2 ALU (ports 32h bit 6 GVAM, 34h, 35h) and how it switches with ports 5Ch-5Fh.
;  All its bytes are at FF80h-FF87h of the graphics memory (offset 3F80h, below the 200 lines shown).
;    1 Every plane operation of port 34h: bits n and n+4 for plane n, 00 reset, 01 set, 10 invert, 11 none.
;      Four writes of 3Ch, each over planes of 0Fh, with the operations turned round the planes:
;      34h = 42h, 65h, 32h, 15h. Read back B R G: 03 3F 33 / 3F 33 0F / 33 0F 03 / 0F 03 3F
;    2 Compare reads of a byte with B AAh, R CCh, G F0h (each of the 8 colours once): colours 0-7 give
;      01 02 04 08 10 20 40 80; then 35h = 8Fh (bit 3 is not a colour bit) gives 80 again
;    3 The latch: a read loads it, a write in mode 0 (34h = 07h, all set) doesn't; a mode 1 write after that
;      puts the read byte's B R G: AA CC F0
;    4 Port 32h bit 6 = 0 (planes by 5Ch-5Fh): OUT 5Ch, IN 5Ch; then OUT 35h,80h, IN 5Ch and FF80h: the plane
;      stays (F9 F9 11), as in X88 and ePC-8801MA
;    5 Port 32h bit 6 = 1: OUT 5Dh is ignored (IN 5Ch F8); FF80h through the ALU, compare colour 0 (88);
;      35h bit 7 = 0: main RAM (FF80h against the main RAM byte read first: 00); 32h bit 6 back to 0: main RAM (F8)
;    E840h-E85Eh the results (E85Fh the main RAM byte at FF80h), +3Eh runs, +3Fh AAh at the end.
;  The page runs from 3000h with interrupts off and the stack below C000h: C000h-FFFFh is graphics memory
;  for most of it, so the bytes are kept in gabuf until main RAM is back.
; ---------------------------------------------------------------------------

GARES   equ 0E840h
GAN     equ 20h                 ; result bytes

gapage: di
        ld sp,0C000h
        ld hl,GARES+3Eh         ; runs (main zeroes it)
        inc (hl)
        call gatest
        ld hl,gabuf
        ld de,GARES
        ld bc,GAN
        ldir
        call cls
        ld hl,m_gatitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(GARES+3Eh)
        call hex2

        ld hl,gax1              ; 1
        ld de,GARES+00h
        ld a,2
        ld bc,m_ga1
        call garow
        ld hl,gax1+6
        ld de,GARES+06h
        ld a,3
        ld bc,m_ga1b
        call garow
        ld hl,gax2              ; 2
        ld de,GARES+0Ch
        ld a,4
        ld bc,m_ga2
        ld (ganum),a
        ld a,4
        call garown
        ld hl,gax2+4
        ld de,GARES+10h
        ld a,5
        ld (ganum),a
        ld a,5
        ld bc,m_ga2b
        call garown
        ld hl,gax3              ; 3
        ld de,GARES+15h
        ld a,3
        ld (ganum),a
        ld a,6
        ld bc,m_ga3
        call garown
        ld hl,gax4              ; 4
        ld de,GARES+18h
        ld a,3
        ld (ganum),a
        ld a,7
        ld bc,m_ga4
        call garown
        ld hl,gax5              ; 5
        ld de,GARES+1Bh
        ld a,4
        ld (ganum),a
        ld a,8
        ld bc,m_ga5
        call garown

        ld a,0AAh
        ld (GARES+3Fh),a
        ld hl,m_kfend
        ld de,TV+ROW*14+2
        call print
gakey:  call getkey
        cp 1Bh
        jp z,tmexit
        cp ' '
        jp z,gapage
        jr gakey

; --- a row of 6 bytes: HL expected, DE found, A row, BC label
garow:  push af
        ld a,6
        ld (ganum),a
        pop af
; --- the same with (GANUM) bytes
garown: push hl
        push de
        push af
        ld h,b
        ld l,c
        call vslab              ; page V's: label at column 2, DE = column 26
        pop af
        pop hl                  ; found
        pop bc                  ; expected
        ld (vsexp),bc
        push af
        ld a,(ganum)
        ld b,a
        pop af
        jp vschk

; ---------------------------------------------------------------------------
;  The test, with C000h-FFFFh switched about. Nothing here calls main's code.
gatest: in a,(32h)
        ld (ga32),a
        and 0BFh
        ld (ga32o),a
        out (32h),a             ; planes by 5Ch-5Fh
        xor a
        out (35h),a
        out (5Fh),a
        ld a,(0FF80h)           ; main RAM's byte
        ld (gabuf+1Fh),a
        out (5Ch),a             ; the planes' bytes at FF80h-FF87h
        ld hl,gapb
        call gafill
        out (5Dh),a
        ld hl,gapr
        call gafill
        out (5Eh),a
        ld hl,gapg
        call gafill
        out (5Fh),a

        ld a,(ga32o)            ; the ALU, write mode 0
        or 40h
        out (32h),a
        ld a,80h
        out (35h),a
        ld hl,0FF82h            ; 1: the four operation sets
        ld de,gaops
        ld b,4
ga1:    ld a,(de)
        out (34h),a
        ld (hl),3Ch
        inc de
        inc hl
        djnz ga1

        ld hl,gabuf+0Ch         ; 2: compare reads of FF81h
        ld b,80h
ga2:    ld a,b
        out (35h),a
        ld a,(0FF81h)
        ld (hl),a
        inc hl
        inc b
        ld a,b
        cp 88h
        jr nz,ga2
        ld a,8Fh
        out (35h),a
        ld a,(0FF81h)
        ld (hl),a

        ld a,80h                ; 3: the latch from FF81h, then a mode 0 write to FF87h
        out (35h),a
        ld a,(0FF81h)
        ld a,07h
        out (34h),a
        ld a,0FFh
        ld (0FF87h),a
        ld a,90h                ; mode 1 to FF86h
        out (35h),a
        ld (0FF86h),a

        xor a                   ; 4: back to planes by 5Ch-5Fh
        out (35h),a
        ld a,(ga32o)
        out (32h),a
        out (5Ch),a
        in a,(5Ch)
        ld (gabuf+18h),a
        ld a,80h
        out (35h),a
        in a,(5Ch)
        ld (gabuf+19h),a
        ld a,(0FF80h)
        ld (gabuf+1Ah),a
        xor a
        out (35h),a
        out (5Fh),a

        ld a,(ga32o)            ; 5: 32h bit 6 = 1
        or 40h
        out (32h),a
        ld a,80h
        out (35h),a
        out (5Dh),a
        in a,(5Ch)
        ld (gabuf+1Bh),a
        ld a,(0FF80h)
        ld (gabuf+1Ch),a
        xor a
        out (35h),a
        ld a,(0FF80h)
        ld hl,gabuf+1Fh
        xor (hl)
        ld (gabuf+1Dh),a
        ld a,(ga32o)
        out (32h),a
        in a,(5Ch)
        ld (gabuf+1Eh),a

        ld de,0FF82h            ; FF82h-FF86h read back B R G
        ld hl,gabuf
        ld b,5
ga3:    out (5Ch),a
        ld a,(de)
        ld (hl),a
        inc hl
        out (5Dh),a
        ld a,(de)
        ld (hl),a
        inc hl
        out (5Eh),a
        ld a,(de)
        ld (hl),a
        inc hl
        inc de
        ld a,b                  ; FF86h's three bytes go after check 2's
        cp 2
        jr nz,ga4
        ld hl,gabuf+15h
ga4:    djnz ga3
        out (5Fh),a
        xor a
        out (34h),a
        out (35h),a
        ld a,(ga32)
        out (32h),a
        ret

; --- the 8 bytes at HL to FF80h-FF87h
gafill: ld de,0FF80h
        ld bc,8
        ldir
        ret

ga32:   db 0
ga32o:  db 0
ganum:  db 0
gaops:  db 42h, 65h, 32h, 15h
gapb:   db 11h, 0AAh, 0Fh, 0Fh, 0Fh, 0Fh, 00h, 00h
gapr:   db 22h, 0CCh, 0Fh, 0Fh, 0Fh, 0Fh, 00h, 00h
gapg:   db 44h, 0F0h, 0Fh, 0Fh, 0Fh, 0Fh, 00h, 00h
gabuf:  ds GAN

; the expected bytes
gax1:   db 03h, 3Fh, 33h, 3Fh, 33h, 0Fh, 33h, 0Fh, 03h, 0Fh, 03h, 3Fh
gax2:   db 01h, 02h, 04h, 08h, 10h, 20h, 40h, 80h, 80h
gax3:   db 0AAh, 0CCh, 0F0h
gax4:   db 0F9h, 0F9h, 11h
gax5:   db 0F8h, 88h, 00h, 0F8h

m_gatitle: db "M88-Custom test disk - graphics ALU 2", 0
m_ga1:  db "1 34h ops 42h 65h", 0
m_ga1b: db "  34h ops 32h 15h", 0
m_ga2:  db "2 Compare 0-3", 0
m_ga2b: db "  Compare 4-7, 8Fh", 0
m_ga3:  db "3 Latch: read, write", 0
m_ga4:  db "4 35h b7 w/o 32h b6", 0
m_ga5:  db "5 32h b6 on, then off", 0
