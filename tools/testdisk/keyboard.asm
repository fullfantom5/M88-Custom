; ---------------------------------------------------------------------------
;  Page 4: keyboard
;  The whole key matrix, ports 00h-0Eh, with each key's name. A key that reads as pressed gets a "*":
;  press keys on the PC's keyboard to see where M88 puts them. Shows SHIFT+key combinations too.
;    RES+60h-6Eh  the ports as last read, 1 = pressed (the PC-8801 reads 0 for pressed)
;    RES+70h      frames shown so far (counts up while the page runs)
;    RES+7Fh      AAh once the first scan is on the screen
;  Hold ESC for 2 seconds to go back to the menu.
; ---------------------------------------------------------------------------

KBROWS  equ 15

kbpage: di
        ld sp,0C000h
        ld hl,RES+60h
        ld b,32
kclr:   ld (hl),0FFh
        inc hl
        djnz kclr
        call cls
        ld hl,m_ktitle
        ld de,TV+2
        call print
        ; the names, a row of the matrix on each screen row from row 2
        ld hl,kbnames
        ld de,TV+ROW*2
        ld c,0                  ; port
kn1:    push de
        ld a,c
        call hex2
        ld a,'h'
        ld (de),a
        inc de
        inc de                  ; DE = column 4: the first cell's mark
        ld b,8
kn2:    inc de                  ; the mark's place
        push bc
        ld b,6
kn3:    ld a,(hl)
        ld (de),a
        inc hl
        inc de
        djnz kn3
        pop bc
        inc de
        inc de                  ; 9 columns a cell
        djnz kn2
        pop de
        ex de,hl
        ld a,c
        ld bc,ROW
        add hl,bc
        ld c,a
        ex de,hl
        inc c
        ld a,c
        cp KBROWS
        jr nz,kn1
        ld hl,m_khelp
        ld de,TV+ROW*17+2
        call print
        xor a
        ld (kbesc),a
        ld hl,0
        ld (RES+70h),hl

kloop:  ld b,1
        call waitfr
        ld hl,(RES+70h)
        inc hl
        ld (RES+70h),hl
        ld hl,RES+60h
        ld de,TV+ROW*2+4        ; the first cell's mark
        ld c,0
kl1:    in a,(c)
        cpl
        ld (hl),a
        inc hl
        push de
        ld b,8
kl2:    rrca
        push af
        ld a,' '
        jr nc,kl3
        ld a,'*'
kl3:    ld (de),a
        pop af
        inc de
        inc de
        inc de
        inc de
        inc de
        inc de
        inc de
        inc de
        inc de
        djnz kl2
        pop de
        ex de,hl
        ld a,c
        ld bc,ROW
        add hl,bc
        ld c,a
        ex de,hl
        inc c
        ld a,c
        cp KBROWS
        jr nz,kl1
        ld a,0AAh
        ld (RES+7Fh),a
        ; ESC held for 110 frames (2 s): back to the menu
        ld a,(RES+69h)
        bit 7,a
        ld a,0
        jr z,kl4
        ld a,(kbesc)
        inc a
        cp 110
        jp z,kbexit
kl4:    ld (kbesc),a
        jr kloop

kbexit: in a,(09h)              ; wait for ESC to come up
        bit 7,a
        jr z,kbexit
        jp menu

kbesc:  db 0

m_ktitle: db "M88-Custom test disk - keyboard: port, then its bits 0-7 (* = pressed)", 0
m_khelp: db "Press keys to see where they land.   Hold ESC 2 s for the menu.", 0

; 6 characters a key, bits 0-7 of each port
kbnames:
        db "num0  num1  num2  num3  num4  num5  num6  num7  "      ; 00h
        db "num8  num9  num*  num+  num=  num,  num.  RETURN"      ; 01h
        db "@     A     B     C     D     E     F     G     "      ; 02h
        db "H     I     J     K     L     M     N     O     "      ; 03h
        db "P     Q     R     S     T     U     V     W     "      ; 04h
        db "X     Y     Z     [     YEN   ]     ^     -     "      ; 05h
        db "0     1     2     3     4     5     6     7     "      ; 06h
        db "8     9     :     ;     ,     .     /     _     "      ; 07h
        db "CLR   UP    RIGHT INSDELGRPH  KANA  SHIFT CTRL  "      ; 08h
        db "STOP  F1    F2    F3    F4    F5    SPACE ESC   "      ; 09h
        db "TAB   DOWN  LEFT  HELP  COPY  num-  num/  CAPS  "      ; 0Ah
        db "ROLLUPROLLDN-     -     -     -     -     -     "      ; 0Bh
        db "F6    F7    F8    F9    F10   BS    INS   DEL   "      ; 0Ch
        db "HENKANKETTEIPC    ZENKAK-     -     -     -     "      ; 0Dh
        db "RET   numRETLSHIFTRSHIFT-     -     -     -     "      ; 0Eh
