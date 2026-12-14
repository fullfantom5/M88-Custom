; ---------------------------------------------------------------------------
;  Page 6: memory
;  The memory map's switches: ROM or RAM at 0000h-7FFFh (port 31h), the text window at 8000h-83FFh
;  (ports 70h and 78h), the N88 extension ROM banks at 6000h-7FFFh (ports 71h and 32h), extended
;  RAM (ports E2h and E3h), and the system ports as BASIC left them. The program and the stack are
;  above 8400h, so none of this moves them.
;    RES+A0h  0000h: the N88 ROM's byte; after writing 5Ah with the ROM in (still the ROM's); with RAM
;             in (5Ah: writes go to the RAM under the ROM); after writing A5h with RAM in (A5h);
;             with the ROM back (the ROM's byte)
;    RES+A5h  the sum of 0000h-00FFh with the N-BASIC ROM in, and at RES+BCh with the N88 ROM in
;             (information: different when the N-BASIC ROM is there)
;    RES+A6h  port 70h as BASIC left it (information)
;    RES+A7h  8000h-8003h with the window at E000h ("M88T": 4D 38 38 54)
;    RES+ABh  E3F0h after writing 77h to 83F0h through that window (77)
;    RES+ACh  port 70h after OUT 78h (E1h)
;    RES+ADh  8100h with the window at FF00h: it wraps round to 0000h of the RAM (A5h)
;    RES+AEh  port 71h as BASIC left it (information)
;    RES+AFh  sums of 6000h-60FFh: the N88 ROM (71h = FFh), then extension ROM banks 0-3
;             (71h = FEh, port 32h bits 0-1); five different sums expected
;    RES+B4h  banks of extended RAM found (0-16; information)
;    RES+B5h  ports 30h 31h 32h 40h 6Eh E2h E3h, read before anything is changed (information)
;    RES+BFh  AAh when the run has finished
; ---------------------------------------------------------------------------

QR      equ RES+0A0h
B31     equ 0E6C2h              ; N88-BASIC's copy of what it wrote to port 31h

mempage: di
        ld sp,0C000h
        ld hl,RES+8
        inc (hl)
        ld hl,QR
        ld b,32
qclr:   ld (hl),0FFh
        inc hl
        djnz qclr
        call cls
        ld hl,m_qtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RES+8)
        call hex2

        ; the system ports, first
        ld de,qports
        ld hl,QR+15h
qp1:    ld a,(de)
        or a
        jr z,qp2
        ld c,a
        in a,(c)
        ld (hl),a
        inc hl
        inc de
        jr qp1
qp2:

        ; 1: ROM and RAM at 0000h
        ld a,(B31)
        and 0F9h
        ld (q31),a
        or 2                    ; RAM in
        out (31h),a
        ld a,(0)
        ld (qsave),a            ; the RAM's own byte, put back at the end
        ld a,(q31)
        out (31h),a             ; the N88 ROM in
        ld a,(0)
        ld (QR+0),a
        ld a,5Ah
        ld (0),a
        ld a,(0)
        ld (QR+1),a
        ld a,(q31)
        or 2
        out (31h),a
        ld a,(0)
        ld (QR+2),a
        ld a,0A5h
        ld (0),a
        ld a,(0)
        ld (QR+3),a
        ld a,(q31)
        out (31h),a
        ld a,(0)
        ld (QR+4),a
        ld hl,0                 ; sums of 0000h-00FFh, N88 then N-BASIC
        call qsum0
        ld (QR+1Ch),a
        ld a,(q31)
        or 4                    ; the N-BASIC ROM
        out (31h),a
        ld hl,0
        call qsum0
        ld (QR+5),a
        ld a,(q31)
        out (31h),a

        ; 2: the text window
        in a,(70h)
        ld (QR+6),a
        ld a,0E0h
        out (70h),a
        ld hl,8000h
        ld de,QR+7
        ld bc,4
        ldir
        ld a,77h
        ld (83F0h),a
        ld a,(0E3F0h)
        ld (QR+0Bh),a
        out (78h),a
        in a,(70h)
        ld (QR+0Ch),a
        ld a,0FFh
        out (70h),a
        ld a,(8100h)
        ld (QR+0Dh),a
        ld a,(QR+6)
        out (70h),a

        ; 3: the extension ROM banks
        in a,(71h)
        ld (QR+0Eh),a
        in a,(32h)
        ld (q32),a
        ld a,0FFh
        out (71h),a
        ld hl,QR+0Fh
        call qsum
        ld a,0FEh
        out (71h),a
        ld b,0
qe1:    ld a,(q32)
        and 0FCh
        or b
        out (32h),a
        call qsum
        inc b
        ld a,b
        cp 4
        jr nz,qe1
        ld a,(q32)
        out (32h),a
        ld a,(QR+0Eh)
        out (71h),a

        ; 4: extended RAM: mark 16 banks, then count how many keep their mark
        ld b,0
qx1:    ld a,b
        out (0E3h),a
        ld a,11h                ; read and write the extended RAM
        out (0E2h),a
        ld a,b
        add a,0C1h
        ld (0),a
        inc b
        ld a,b
        cp 16
        jr nz,qx1
        ld b,0
qx2:    ld a,b
        out (0E3h),a
        ld a,b
        add a,0C1h
        ld c,a
        ld a,(0)
        cp c
        jr nz,qx3
        inc b
        ld a,b
        cp 16
        jr nz,qx2
qx3:    ld a,b
        ld (QR+14h),a
        xor a
        out (0E2h),a
        out (0E3h),a
        ld a,(QR+1Bh)           ; port E3h as it was
        out (0E3h),a
        ld a,(QR+1Ah)           ; port E2h reads back inverted (bits 0 and 4)
        cpl
        and 11h
        out (0E2h),a
        ld a,(qsave)            ; the RAM's byte at 0000h (a write with the ROM in goes to the RAM)
        ld (0),a

        ; show
        ld a,2
        ld hl,m_q1
        call qlabel
        ld hl,QR+0
        ld b,5
        call qhex
        ld a,(QR+0)
        ld c,a
        ld a,(QR+1)
        cp c
        jr nz,qs1
        ld a,(QR+4)
        cp c
        jr nz,qs1
        ld a,(QR+2)
        cp 5Ah
        jr nz,qs1
        ld a,(QR+3)
        cp 0A5h
qs1:    ld a,2
        call qok

        ld a,3
        ld hl,m_q1n
        call qlabel
        ld hl,QR+1Ch
        ld b,1
        call qhex
        ld hl,QR+5
        ld b,1
        call qhex
        ld a,(QR+5)
        ld c,a
        ld a,(QR+1Ch)
        cp c
        ld hl,m_qnsame
        jr z,qs0
        ld hl,m_qndiff
qs0:    call print

        ld a,4
        ld hl,m_q2
        call qlabel
        ld hl,QR+6
        ld b,8
        call qhex
        ld hl,QR+7
        ld de,qwin
        ld b,7
        call qcmp
        ld a,4
        call qok

        ld a,5
        ld hl,m_q3
        call qlabel
        ld hl,QR+0Eh
        ld b,6
        call qhex
        ld hl,QR+0Fh            ; five different sums
        ld c,4
qd1:    push hl
        ld a,(hl)
        ld b,c
qd2:    inc hl
        cp (hl)
        jr z,qd3
        djnz qd2
        pop hl
        inc hl
        dec c
        jr nz,qd1
        xor a                   ; Z: all different
        jr qd4
qd3:    pop hl
        or 1                    ; NZ: two the same
qd4:    ld a,5
        call qok

        ld a,6
        ld hl,m_q4
        call qlabel
        ld a,(QR+14h)
        ld l,a
        ld h,0
        call decw

        ld a,7
        ld hl,m_q5
        call qlabel
        ld hl,QR+15h
        ld b,7
        call qhex
        ld a,(QR+19h)           ; port 6Eh bit 7: 0 = 8 MHz
        ld hl,m_q8m
        rlca
        jr nc,qs2
        ld hl,m_q4m
qs2:    inc de
        call print

        ld a,0AAh
        ld (RES+0BFh),a
        ld hl,m_qend
        ld de,TV+ROW*9+2
        call print
qkey:   call getkey
        cp ' '
        jp z,mempage
        cp 1Bh
        jp z,menu
        jr qkey

; --- the sum of 6000h-60FFh to (HL), HL + 1 (B kept)
qsum:   push hl
        ld hl,6000h
        call qsum0
        pop hl
        ld (hl),a
        inc hl
        ret

; --- A = the sum of the 256 bytes at HL (B kept)
qsum0:  push bc
        ld b,0
        xor a
qs3:    add a,(hl)
        inc hl
        djnz qs3
        pop bc
        ret

; --- the label at HL on row A, DE = column 32 of that row
qlabel: push af
        ld b,2
        call rowcol
        call print
        pop af
        ld b,32
        jp rowcol

; --- B bytes at HL as hex at DE
qhex:   ld a,(hl)
        call hex2
        inc de
        inc hl
        djnz qhex
        ret

; --- compare B bytes at HL with DE; Z when equal
qcmp:   ld a,(de)
        cp (hl)
        ret nz
        inc hl
        inc de
        djnz qcmp
        ret

; --- OK (Z) or WRONG at column 70 of row A
qok:    push af
        pop bc                  ; C = the flags, B = the row
        ld a,b
        push bc
        ld b,70
        call rowcol
        pop bc
        push bc
        pop af
        ld hl,w_ok
        jr z,qok1
        ld hl,w_wrong
qok1:   jp print

q31:    db 0
q32:    db 0
qsave:  db 0
qports: db 30h, 31h, 32h, 40h, 6Eh, 0E2h, 0E3h, 0
qwin:   db 4Dh, 38h, 38h, 54h, 77h, 0E1h, 0A5h

m_qtitle: db "M88-Custom test disk - memory", 0
m_q1:   db "1 ROM/RAM at 0000h (31h)", 0
m_q1n:  db "  Sums: N88 ROM, N-BASIC ROM", 0
m_q2:   db "2 Text window 70h/78h", 0
m_q3:   db "3 71h; ROM, EROM 0-3 sums", 0
m_q4:   db "4 Extended RAM banks", 0
m_q5:   db "5 Ports 30 31 32 40 6E E2 E3", 0
m_q8m:  db "(8 MHz)", 0
m_qnsame: db "(the same: no N-BASIC ROM?)", 0
m_qndiff: db "(different)", 0
m_q4m:  db "(4 MHz)", 0
m_qend: db "Done. Results at E0A0h.   SPACE: run again   ESC: menu", 0
