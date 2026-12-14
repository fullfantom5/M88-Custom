; ---------------------------------------------------------------------------
;  Page 1: the disk unit
;  Talks to the disk unit through the 8255 (ports FC-FF) with DISK.ROM's own commands.
;  Results at RES+10h..1Fh, RES+1Fh = AAh when the run has finished.
; ---------------------------------------------------------------------------

diskpage: di
        ld sp,0C000h
        ld hl,RES+4
        inc (hl)
        ld hl,RES+10h
        ld b,16
dclr:   ld (hl),0FFh
        inc hl
        djnz dclr
        call cls
        ld hl,m_dtitle
        ld de,TV+2
        call print
        ld de,TV+70
        ld hl,m_run
        call print
        ld a,(RES+4)
        call hex2

        ; 1: read drive 1, track 0 sector 1 (the IPL: compare it with C000h)
        ld hl,m_t1
        ld de,TV+ROW*2+2
        call print
        ld b,1
        ld c,0
        ld d,0
        ld e,1
        ld hl,BUF1
        call rdsec
        ld (RES+10h),a
        ld de,TV+ROW*2+42
        call showres
        ld hl,BUF1
        ld de,0C000h
        call cmp256
        ld (RES+11h),a
        ld de,TV+ROW*2+56
        call showcmp

        ; 2: drive status
        ld hl,m_t2
        ld de,TV+ROW*3+2
        call print
        ld a,C_DRV
        call sendcmd
        call recvbyte
        ld (RES+12h),a
        ld de,TV+ROW*3+42
        call hex2
        ld a,'h'
        ld (de),a

        ; 3: write drive 2, track 70 sector 1 (a pattern that changes every run)
        ld hl,BUF2
        ld a,(RES+4)
        ld c,a
        ld b,0
pat:    ld a,b
        xor c
        ld (hl),a
        inc hl
        inc b
        jr nz,pat
        ld hl,m_t3
        ld de,TV+ROW*4+2
        call print
        ld de,TV+ROW*4+42
        call waiting
        ld b,1
        ld c,1
        ld d,70
        ld e,1
        ld hl,BUF2
        call wrsec
        ld (RES+13h),a
        ld de,TV+ROW*4+42
        call showres

        ; 4: read it back
        ld hl,m_t4
        ld de,TV+ROW*5+2
        call print
        ld de,TV+ROW*5+42
        call waiting
        ld b,1
        ld c,1
        ld d,70
        ld e,1
        ld hl,BUF1
        call rdsec
        ld (RES+14h),a
        ld de,TV+ROW*5+42
        call showres
        ld hl,BUF1
        ld de,BUF2
        call cmp256
        ld (RES+15h),a
        ld de,TV+ROW*5+56
        call showcmp

        ; 5: write drive 1, track 79 sector 16 (refused when the test disk is write-protected)
        ld hl,m_t5
        ld de,TV+ROW*6+2
        call print
        ld b,1
        ld c,0
        ld d,79
        ld e,16
        ld hl,BUF2
        call wrsec
        ld (RES+16h),a
        ld de,TV+ROW*6+42
        call showres

        ld a,0AAh
        ld (RES+1Fh),a
        ld hl,m_dend
        ld de,TV+ROW*9+2
        call print

dkey:   call getkey
        cp ' '
        jp z,diskpage
        cp 1Bh
        jp z,menu
        jr dkey

; --- write B sectors from HL to drive C, track D, sector E; A = result (80h OK)
wrsec:  ld a,C_WRITE
        call sendcmd
        call params
        ld c,0
wrs1:   ld a,(hl)
        call sendbyte
        inc hl
        dec c
        jr nz,wrs1
        djnz wrs1
        jp getres

; --- A = 0 when the 256 bytes at HL and DE match, 1 when they don't
cmp256: ld b,0
cmp1:   ld a,(de)
        cp (hl)
        jr nz,cmpno
        inc hl
        inc de
        djnz cmp1
        xor a
        ret
cmpno:  ld a,1
        ret

; --- "(waiting for the drive: put a disk in)" at DE, until the result replaces it.
;     The controller retries a drive with no disk until one goes in, as on a real machine
waiting: push hl
        ld hl,w_wait
        call print
        pop hl
        ret

; --- a result byte at DE: "C0h OK" / "81h ERROR"
showres: call clrfield
        push af
        call hex2
        ld a,'h'
        ld (de),a
        inc de
        inc de
        pop af
        ld hl,w_ok
        cp 80h
        jp z,print
        cp 0C0h
        jp z,print
        ld hl,w_err
        jp print

showcmp: ld hl,w_same
        or a
        jp z,print
        ld hl,w_diff
        jp print

m_dtitle: db "M88-Custom test disk - disk unit", 0
m_t1:   db "1 Read  drive 1  track  0 sector  1", 0
m_t2:   db "2 Drive status (command 07h)", 0
m_t3:   db "3 Write drive 2  track 70 sector  1", 0
m_t4:   db "4 Read  drive 2  track 70 sector  1", 0
m_t5:   db "5 Write drive 1  track 79 sector 16", 0
m_dend: db "Done. Results at E010h.   SPACE: run again   ESC: menu", 0
w_ok:   db "OK", 0
w_err:  db "ERROR", 0
w_same: db "data matches", 0
w_diff: db "DATA DIFFERS", 0
w_wait: db "(waiting for the drive: put a disk in)", 0
