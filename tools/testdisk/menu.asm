; ---------------------------------------------------------------------------
;  The menu's lines (on track 2, A000h-AFFFh, always loaded): row, column, text; 0 ends
mtab:
        db 2, 4
        dw m_menu1
        db 3, 4
        dw m_menu2
        db 4, 4
        dw m_menu3
        db 5, 4
        dw m_menu4
        db 6, 4
        dw m_menu5
        db 7, 4
        dw m_menu6
        db 8, 4
        dw m_menu7
        db 9, 4
        dw m_menu8
        db 10, 4
        dw m_menu9
        db 11, 4
        dw m_menu0
        db 2, 40
        dw m_menua
        db 3, 40
        dw m_menub
        db 4, 40
        dw m_menuc
        db 5, 40
        dw m_menud
        db 6, 40
        dw m_menue
        db 7, 40
        dw m_menuf
        db 8, 40
        dw m_menug
        db 9, 40
        dw m_menuh
        db 10, 40
        dw m_menui
        db 11, 40
        dw m_menuj
        db 12, 40
        dw m_menuk
        db 13, 40
        dw m_menul
        db 14, 40
        dw m_menum
        db 12, 4
        dw m_menun
        db 13, 4
        dw m_menuo
        db 14, 4
        dw m_menup
        db 15, 4
        dw m_menuq
        db 16, 4
        dw m_menur
        db 17, 4
        dw m_menus
        db 15, 40
        dw m_menut
        db 16, 40
        dw m_menuu
        db 17, 40
        dw m_menuv
        db 18, 4
        dw m_menuw
        db 18, 40
        dw m_menux
        db 1, 2
        dw m_menu
        db 0
m_menu1: db "1  Disk unit", 0
m_menu2: db "2  Sound", 0
m_menu3: db "3  Timing", 0
m_menu4: db "4  Keyboard", 0
m_menu5: db "5  Screen", 0
m_menu6: db "6  Memory", 0
m_menu7: db "7  Text", 0
m_menu8: db "8  Calendar clock", 0
m_menu9: db "9  Kanji ROM", 0
m_menu0: db "0  Text screen modes", 0
m_menua: db "A  Interrupts", 0
m_menub: db "B  Joystick and mouse", 0
m_menuc: db "C  CPU instructions", 0
m_menud: db "D  Palette and layers", 0
m_menue: db "E  Graphics display modes", 0
m_menuf: db "F  CRTC retrace timing", 0
m_menug: db "G  Instruction timing", 0
m_menuh: db "H  ADPCM memory", 0
m_menui: db "I  DMA and CRTC status", 0
m_menuj: db "J  Sound chip timers", 0
m_menuk: db "K  Disk unit FDC", 0
m_menul: db "L  USART (tape)", 0
m_menum: db "M  ADPCM playback timing", 0
m_menun: db "N  Disk unit timing", 0
m_menuo: db "O  CPU instructions 2", 0
m_menup: db "P  OPNA flags and interrupt", 0
m_menuq: db "Q  Memory 2", 0
m_menur: db "R  FDC format and deleted data", 0
m_menus: db "S  8255 link to the disk unit", 0
m_menut: db "T  Calendar clock data out", 0
m_menuu: db "U  Sound Board II", 0
m_menuv: db "V  FDC seeks on two drives", 0
m_menuw: db "W  Graphics ALU 2", 0
m_menux: db "X  Memory wait states", 0
m_menu: db "Press 0-9 or A-X, SPACE for menu page 2.  (ESC on a page returns here)", 0
