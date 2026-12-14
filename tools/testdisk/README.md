# Test disk

A bootable PC-8801 disk that checks the emulator from inside the machine. A menu picks a page: 1 the disk unit,
2 sound, 3 timing, 4 keyboard, 5 screen, 6 memory, 7 text, 8 calendar clock, 9 kanji ROM, 0 text screen modes, A interrupts, B joystick and mouse, C CPU instructions, D palette and layers, E graphics display modes, F CRTC retrace timing, G instruction timing, H ADPCM memory, I DMA controller and CRTC status, J sound chip timers, K disk unit FDC, L USART, M ADPCM playback timing, N disk unit timing, O CPU instructions 2, P OPNA flags and interrupt, Q memory 2, R FDC format and deleted data, S 8255 link to the disk unit, T calendar clock data out, U Sound Board II.

```
py -3 tools\testdisk\mkdisk.py tools\testdisk\out          # testdisk.d88, blank.d88, testtape.cmt, blank.t88
py -3 tools\testdisk\mkdisk.py tools\testdisk\out --wp     # testdisk.d88 write-protected
```

Put `testdisk.d88` in drive 1 and `blank.d88` in drive 2, then boot in N88-BASIC V2. The program needs no BASIC: the BASIC
ROM loads track 0 sector 1 (the IPL) to C000h, and the IPL loads the rest of tracks 0 and 1 to C100h-DEFFh through the
disk unit; the program then loads track 2 to A000h-AFFFh (the calendar, kanji and screen modes pages) and track 3 to
9000h-9FFFh (the interrupts, joystick and CPU pages) and track 4 sectors 1-12 to 8400h-8FFFh (the text, palette, graphics modes and retrace timing pages) and track 5 to 6000h-6FFFh, the RAM under the BASIC ROM (the instruction timing, ADPCM memory, DMA and sound timers pages) and track 6 to 5000h-5FFFh, also under the ROM (the FDC, USART, ADPCM playback and disk unit timing pages) and track 7 to 4000h-4FFFh, also under the ROM (the CPU instructions 2, OPNA flags and memory 2 pages). Pages R, S and T are on track 8 and page U on track 9, which the program loads to 2000h-3FFFh each time one of them is picked, because page O uses 0100h-3FFFh (`mkdisk.py` checks that tracks 0-1 stay
below DF00h, the interrupt table). On a page, SPACE runs the checks again and ESC goes back to the menu.

Results are kept at E000h: `M88T`, then the run counts (E004h disk, E005h sound, E006h timing, E007h screen, E008h memory, E009h text, E00Ah calendar, E00Bh kanji, E00Ch screen modes, E00Dh interrupts, E00Eh joystick, E00Fh CPU; the palette page's at E37Eh, the graphics modes page's at E39Eh, the retrace timing page's at E3BEh, the instruction timing page's at E3EEh, the ADPCM memory page's at E40Eh, the DMA page's at E41Eh, the sound timers page's at E43Eh, the FDC page's at E47Eh, the USART page's at E4BEh, the ADPCM playback page's at E4FEh, the disk unit timing page's at E53Eh, the CPU instructions 2 page's at E57Eh, the OPNA flags page's at E5BEh, the memory 2 page's at E5FEh, the FDC format page's at E7FEh, the 8255 link page's at E63Eh, the calendar data out page's at E67Eh, the Sound Board II page's at E6BEh), then each page's bytes (FFh: not run). E000h-E0FFh is full, so the
interrupts page keeps its bytes at E300h-E31Fh, the joystick page at E320h-E33Fh, the CPU page at E340h-E35Fh, the palette page at E360h-E37Fh, the graphics modes page at E380h-E39Fh, the retrace timing page at E3A0h-E3BFh, the instruction timing page at E3C0h-E3EFh. E300h-E3EFh is full too (E3F0h is the memory page's), so the ADPCM memory
page keeps its bytes at E400h-E40Fh the DMA page at E410h-E41Fh the sound timers page at E420h-E43Fh , the FDC page at E440h-E47Fh , the USART page at E480h-E4BFh, the ADPCM playback page at E4C0h-E4FFh and the disk unit timing page at E500h-E53Fh, the CPU instructions 2 page at E540h-E57Fh, the OPNA flags page at E580h-E5BFh, the memory 2 page at E5C0h-E5FFh, the 8255 link page at E600h-E63Fh, the calendar data out page at E640h-E67Fh, the Sound Board II page at E680h-E6BFh and the FDC format page at E700h-E7FFh (E6C0h and E6C2h are BASIC's copies of ports 30h and 31h), in BASIC's work area, which BASIC no longer uses once the disk has started.
The API reads them with `GET /v1/memory?space=ram&addr=0xE000&len=64&format=hex`.

## 1 Disk unit (`disk.asm`)

| # | Check | Result byte (E000h +) | Expected |
|---|---|---|---|
| 1 | Read drive 1, track 0 sector 1, and compare with the IPL in memory | 10h result, 11h compare | C0h, 00h |
| 2 | Drive status, command 07h | 12h | (shown) |
| 3 | Write drive 2, track 70 sector 1, a pattern that changes every run | 13h | 80h |
| 4 | Read it back and compare | 14h result, 15h compare | C0h, 00h |
| 5 | Write drive 1, track 79 sector 16 | 16h | 80h, or 81h when the test disk is write-protected |

1Fh is AAh when the run has finished. Track numbers are the disk unit's: track = cylinder × 2 + head. With no disk in a
drive the controller keeps retrying until one goes in, as on a real machine; the screen says so.

The program talks to the disk unit with DISK.ROM's own commands over the 8255 (ports FC–FF), one byte per handshake:
01h write (n, drive, track, sector, then the data), 02h read into the unit's buffer, 03h send it, 06h result
(80h write OK, C0h read OK, 81h error), 07h drive status.

## 2 Sound (`sound.asm`)

Time is measured with the sound chip's own timers, so the results don't depend on the CPU clock or the monitor.

| # | Check | Result byte (E000h +) | Expected |
|---|---|---|---|
| 1 | The chip at 44h: register FFh | 20h | 00h YM2203 (OPN), 01h YM2608 (OPNA), FFh none |
| 2 | Sound Board II at A8h: register FFh | 27h | 01h, or FFh none |
| 3 | SSG registers 0–0Dh read back as written | 21h (how many didn't) | 00h |
| 4 | Timer A overflows during 4 periods of timer B (both set to 16 units; a unit of B is 16 times one of A) | 22h | 64, or 63: A's 64th overflow comes at the same moment as B's 4th and may be seen after it |
| 5 | Frames (VRTC) during 32 periods of timer B, about 2.36 s | 23h–24h | information |
| 6 | ADPCM (OPNA): an 8 KB sample at delta-N 2082h, in periods of timer B until EOS | 25h; 26h BRDY missing | 31; 00h |

3Fh is AAh when the run has finished. Then keys play each sound for listening: F an FM tone (440 Hz, 1 s), S an SSG
tone (440 Hz), R the six rhythm sounds (OPNA), A the ADPCM sample (OPNA), B the beep.

Check 5 counts frames, so it depends on the screen mode; see the timing page.

## 3 Timing (`timing.asm`)

Three clocks of the machine against each other: the 1/600 s clock interrupt (its own crystal, taken with IM 2),
the screen's VRTC, and timer B of the sound chip; then the CPU against timer B.

| # | Check | Result (E000h +) | Expected |
|---|---|---|---|
| 1 | 1/600 s ticks in 60 frames | 40h–41h | 638 in BASIC's 80×20 screen (440 lines: 56.4 frames a second); 650 in 80×25 (448 lines: 55.4) |
| 2 | 1/600 s ticks in 32 periods of timer B (2.3631 s) | 42h–43h | 1418 |
| 3 | Turns of a 36-T loop in 2 periods of timer B (147.7 ms) | 44h–45h | 16407 at 4.000 MHz (16381 at 3.9936); 28816 at 8 MHz with M88's memory waits (41 T a turn) |

5Fh is AAh when the run has finished.

Found on M88-Custom (2026-12-12, SR and FA, 4 MHz): 1 = 638 and 2 = 1418, as they should be (the clock interrupt and
timer B agree; BASIC leaves the CRTC at 20 rows of 20 lines). 3 was 16471: the CPU ran about 0.4 % ahead of the
timers. The cause was in the Z80 core: whenever the disk unit's CPU was idle, each time slice ran one instruction
without charging its cycles (an M88 bug). Fixed the same day: 16407 on SR and FA, and 28816 at 8 MHz.

## 4 Keyboard (`keyboard.asm`)

The whole key matrix, ports 00h–0Eh, a row of the screen for each port with the names of its bits 0–7. A key that
reads as pressed gets a `*`, so pressing keys on the PC's keyboard shows where M88 puts them (and which matrix bits a
key sets together: F6 is SHIFT + F1 + its own bit on 0Ch, BS is INS/DEL + its own bit). Hold ESC for 2 seconds to go
back to the menu.

E060h–E06Eh hold the ports as last read, 1 = pressed; E070h–E071h count the frames shown; E07Fh is AAh once the first
scan is on the screen.

Checked through the API (2026-12-12, FA): 22 keys, from letters to ROLLUP, PC, RSHIFT and the keypad, each land on the
bit the API's table gives, and nothing else is set when idle.

## 5 Screen (`screen.asm`)

The graphics memory and the V2 ALU, then colour bars. Bank switching (ports 5Ch–5Fh) and the ALU both put the
graphics memory over C000h–FFFFh, where the program, the results and the text screen are, so that part of the code is
copied to B000h and runs from there (`phase` in the source).

| Check | Bytes | Expected |
|---|---|---|
| 1 Port 5Ch read after OUT 5Ch / 5Dh / 5Eh / 5Fh | E080h–E083h | F9 FA FC F8 |
| 2 C000h in planes B, R, G after writing 55h, AAh, 0Fh, then in main RAM (the IPL's `DI`) | E084h–E087h | 55 AA 0F F3 |
| 3 ALU write of 3Ch to B 00 / R FF / G 0F with B set, R reset, G invert (port 34h = 41h) | E08Ch–E08Eh | 3C C3 33 |
| 4 ALU compare reads of that byte for colours 1, 2, 5, 6 (port 35h = 81h…86h) | E088h–E08Bh | 0C C0 30 03 |
| 5 With the byte in the ALU latch: write mode 1 to C001h (all planes), mode 2 to C002h (R to B), mode 3 to C003h (B to R), as B R G each | E08Fh–E097h | 3C C3 33 C3 00 00 00 3C 00 |

E098h is port 32h as BASIC left it (A9h in M88), and E09Fh is AAh when the run has finished. Then the eight palette
colours fill graphics lines 100–149 as bars with their names below. ESC clears the graphics again.

Checked (2026-12-12, SR and FA): all pass, and the bars show in the right colours.

## 6 Memory (`memory.asm`)

The memory map's switches. The program and the stack are above 8400h, so none of them moves it. Port 31h can't be
read back (it reads the DIP switches), so the page takes BASIC's value from its copy at E6C2h.

| Check | Bytes | Expected |
|---|---|---|
| 1 0000h: the N88 ROM's byte; after writing 5Ah with the ROM in; with RAM in (31h bit 1); after writing A5h; with the ROM back | E0A0h–E0A4h | r, r, 5A, A5, r (a write with the ROM in goes to the RAM under it) |
| Sums of 0000h–00FFh with the N88 ROM and the N-BASIC ROM (31h bit 2) | E0BCh, E0A5h | different (information) |
| 2 Port 70h as BASIC left it; 8000h–8003h with the window at E000h; E3F0h after writing 77h to 83F0h through it; port 70h after OUT 78h; 8100h with the window at FF00h (wraps to 0000h) | E0A6h–E0ADh | (any) 4D 38 38 54 77 E1 A5 |
| 3 Port 71h as BASIC left it; sums of 6000h–60FFh: the N88 ROM (71h = FFh), extension ROM banks 0–3 (71h = FEh, 32h bits 0–1) | E0AEh–E0B3h | five different sums |
| 4 Extended RAM banks (E2h = 11h, E3h = bank): banks that keep a mark | E0B4h | 0 on SR/FA, 4 on MR/MH/MA (information) |
| 5 Ports 30h 31h 32h 40h 6Eh E2h E3h before anything changes; 6Eh bit 7 = 0 is 8 MHz | E0B5h–E0BBh | (information) |

E0BFh is AAh when the run has finished.

Checked (2026-12-12): all pass on SR, FA and MA; MA has 4 extended RAM banks, SR and FA none; FA at 8 MHz says so.

## 7 Text (`text.asm`)

The text attributes as the CRTC draws them, for the eye or a screenshot: the eight colours, the same reversed (a bar of
colours with the names on it), the decorations (normal, reverse, blink, secret, underline, overline, both),
semigraphics 00h–3Fh, and the whole font 00h–FFh.

Each row of BASIC's screen is 80 characters and 20 (column, attribute) pairs. In colour mode an attribute with bit 3
set is a colour (bits 5–7: B R G; bit 4: semigraphics), otherwise a decoration (bit 0 secret, 1 blink, 2 reverse,
4 overline, 5 underline). BASIC leaves the CRTC in b/w attribute mode and port 30h bit 1 on (all text white), so the
page sets colour mode with BASIC's own CRTC set-up, caught at boot: RESET, CEh 93h 73h 38h and the mode byte (13h b/w,
53h colour), 43h, START DISPLAY. Those parameters are for the 24 kHz 80×20 screen. ESC puts back the b/w mode, port 30h
(from BASIC's copy at E6C0h) and BASIC's attributes (kept at B000h). E0DFh is AAh once the page is drawn.

Checked (2026-12-12, SR and FA): every colour and decoration shows as it should.

## 8 Calendar clock (`calendar.asm`)

The µPD4990A behind port 10h (bits 0-2 command, bit 3 data in) and port 40h (bit 1 STB, bit 2 CLK out; bit 4 data in).
The 40 bits come LSB first: seconds, minutes, hours, day (BCD), then the month in the high nibble (1-12) and the
weekday in the low nibble.

| # | Check | Result bytes (E000h +) |
|---|---|---|
| 1 | Read the time; every field must be valid BCD in range | E0h-E4h |
| 2 | Read again 120 frames later; 1-3 s on | E5h-E9h, EFh the seconds between |
| 3 | Set 12-31 23:59:58 (weekday 0), wait 120 frames: 01-01 00:00:00 | EAh-EEh |
|   | Set the first time back, plus the seconds since; the same day, month and weekday as check 1 | F0h-F4h |

FFh is AAh when the run has finished. Past midnight the set-back time would be a day out. In M88 the clock follows the
PC's clock, and setting it keeps an offset from it.

Checked (2026-12-12, SR and FA): all pass after the fix below. **Found:** M88 set the month one too high whenever the
weekday nibble wasn't 0 (`calender.cpp` took `(reg[4]-1) >> 4`), so setting Sat 12-12 read back as 01-12 Tue. That bug
is in the original M88 and M88gn too.

## 9 Kanji ROM (`kanji.asm`)

Level 1 at ports E8h/E9h, level 2 at ECh/EDh. OUT E8h (ECh) sets bits 0-7 of a word address, OUT E9h (EDh) bits
8-15; IN E9h (EDh) gives the left 8 dots of that line of a glyph, IN E8h (ECh) the right 8. A glyph is 16 words, so
address = glyph × 16 + line. Glyph numbers from a JIS code (row r, column c), as the ROMs are laid out:

- rows 21h-2Fh (level 1) and 70h-73h (level 2): (c & 60h) × 8 + (r & 7) × 32 + (c & 1Fh)
- kanji rows 30h-4Fh (level 1) and 50h-6Fh (level 2, counted from 50h): (c & 60h) × 32 + (r & 1Fh) × 32 + (c & 1Fh)

| # | Check | Result bytes (E000h +) | Expected |
|---|---|---|---|
| 1 | Level 1: every byte read; the AND of all (FFh means no ROM), then the byte sum | C0h, C1h-C2h | sum 0823h for the usual dump |
| 2 | Level 2: the same | C3h, C4h-C5h | sum F85Ah for the usual dump |
| 3 | The address latches: OUT E8h alone keeps the high byte, OUT E9h alone the low byte, level 2's address doesn't move level 1's, a read doesn't move it | C6h (flags), C7h-C8h line 0 of 漢 | 00 |

NONE on line 1 or 2 means no ROM (M88 reads FFh everywhere), not a fault. Then two strings are drawn on the
graphics screen through the mapping: 漢字ＲＯＭテスト 亜 腕 from level 1, and 弌尸攫瀁燹縟諡陞陝鯆鵝龠 from level 2
(its first kanji, one from each part of the ROM, its last). With no ROM they come out as solid bars. ESC clears the
graphics and puts back port 31h. CFh is AAh when the run has finished.

Checked (2026-12-12): FA and MA (also at 8 MHz) find both ROMs with the usual sums, and the strings come out right;
SR shows level 2 as NONE, because M88-Custom's bios folder has no KANJI2.ROM for SR.

## 0 Text screen modes (`modes.asm`)

80 × 20, 80 × 25, 40 × 20 and 40 × 25, set up the way N88-BASIC's WIDTH does it (caught from BASIC through the API's
I/O breakpoints):

- Port 30h bit 0: 1 for 80 columns.
- The DMA, channel 2 from F3C8h, 120 bytes a row: count 895Fh for 20 rows, 8BB7h for 25.
- The CRTC: CEh, then 93h 73h 38h for 20 rows of 20 lines with 2 rows of vertical retrace, or 98h 6Fh 58h for 25 rows
  of 16 lines with 3, then 13h.

In 40 columns the CRTC still reads 80 bytes a row and shows the even ones, twice as wide. Each mode is drawn (a ruler
on row 0, the row number at both ends of every row, every row with plain attributes) and held while 60 frames are
counted with the 1/600 s clock. At 24 kHz a frame is (rows + retrace rows) × lines a row: 20 rows make 440 lines,
56.42 frames a second, 638 ticks; 25 rows make 448 lines, 55.41 a second, 650 ticks (649.6).

| # | Mode | Result bytes (E000h +) | Expected |
|---|---|---|---|
| 1 | 80 × 20 | D0h-D1h | 636-640 |
| 2 | 80 × 25 | D2h-D3h | 648-652 |
| 3 | 40 × 20 | D4h-D5h | 636-640 |
| 4 | 40 × 25 | D6h-D7h | 648-652 |

DEh is AAh when the run has finished. Afterwards keys 1-4 show a mode again until any key is pressed. BASIC's 80 × 20
and its attributes (the function keys' row) come back for the summary and on ESC.

Checked (2026-12-12): SR, FA and FA at 8 MHz all pass (638 and 649-650), and the API reports each mode's columns, rows
and lines a row as set.

## A Interrupts (`intr.asm`)

The interrupt controller behind ports E4h and E6h, with IM 2 and a handler on every level (I = DFh, the table at
DF00h). The sources: level 1 the VRTC, level 2 the 1/600 s clock, level 4 the sound chip (timer B, 73.86 ms).

- E4h: levels below the value written are taken (8 or more: all). Taking one blocks every level until E4h is written
  again, so the handlers write it back before EI and RETI.
- E6h: bit 0 the clock, bit 1 the VRTC, bit 2 the serial port's RXRDY.
- Port 32h bit 7: 1 masks the sound chip's interrupt (BASIC leaves it set). The page clears it only for checks 5-7
  and puts BASIC's value back.

| # | Check | Result bytes (E300h +) | Expected |
|---|---|---|---|
| 1 | E4h = 2, the clock and the VRTC on, 30 frames: interrupts from each | 07h clock, 08h VRTC | 0, 29-31 |
| 2 | E4h = 8, but the handlers don't write it back: interrupts in 30 frames | 09h | 1 |
| 3 | The VRTC on, E4h = 0 for 2 frames: taken before, then right after E4h = 8 | 0Ah, 0Bh | 0, 1 |
| 4 | The same, with E6h written 0 and back after the retrace has ended | 0Ch | 1 kept, 0 dropped (information) |
| 5 | All three on while timer B runs 32 periods: clock ticks, VRTC and sound interrupts | 00h-01h, 02h, 03h | 1416-1420, 130-135 (133 at 80x20), 32 |
| 6 | With interrupts off, wait for a VRTC and then timer B's overflow (the clock has asked by then); after EI, the order they are taken in | 04h-06h | 01 02 04 |
| 7 | Timer B overflows while 32h bit 7 masks it: taken before, then right after the bit is cleared | 0Dh, 0Eh | 0, 1 |
|   | Interrupts on any other level, over the whole run | 0Fh | 0 |

1Fh is AAh when the run has finished. With no sound chip (port 44h reads FFh), checks 5-7 are left out.

Checked (2026-12-12): SR, FA and FA at 8 MHz all pass. Check 4 says dropped: M88 throws away the waiting requests of
the levels E6h turns off. What a real machine does there isn't known yet, so it's shown as information.

## B Joystick and mouse (`joy.asm`)

Live, like the keyboard page. Both use the joystick connector, read through the sound chip's I/O ports: register 0Eh
bits 0-3 up, down, left, right; register 0Fh bits 0-1 the buttons (0 while pressed). The PC-8872 mouse answers on
the same bits: each change of port 40h bit 6 moves it to the next nibble of its movement since the last read, X high,
X low, Y high, Y low (8 bits each, left and up positive); its buttons are 0Fh bits 0 (left) and 1 (right).

Every frame the page reads 0Eh and 0Fh as they are (the joystick rows, with a `*` on each direction and button
held), then the mouse with four strobe changes: the nibbles, X and Y, and running totals with right and down
positive. FFFF is left out of the totals: it's what the port reads with nothing on it. SPACE sets the totals to 0,
ESC goes back to the menu. With M88's mouse on as a joystick, the port answers as a joystick, so the nibble rows show
nothing useful then.

| Bytes (E300h +) | |
|---|---|
| 20h-21h | 0Eh, 0Fh as last read |
| 22h-25h | the mouse's last four nibbles; 26h X, 27h Y |
| 28h-29h, 2Ah-2Bh | the X and Y totals, right and down positive |
| 2Ch-2Dh | frames shown; 3Fh is AAh once the first frame is on the screen |

Checked (2026-12-12, FA and SR) with the API's `/mouse`: 40 counts right and 20 up read as +20 and -10 (M88's default
mouse scale is a half), 10 left takes 5 off, the left and right buttons show on 0Fh, and in joystick mode moving right
and down shows as DOWN and RIGHT.

## C CPU instructions (`cpu.asm`, `cpuexp.asm`)

13 groups of instructions, each run over every value of A, eight operands in B (00 01 0F 10 7F 80 F0 FF) where the
instruction takes one, and the flags before it (00h and FFh where they matter, the eight C/N/H mixes for DAA). Before
each: A, F, B as given, C = NOT A, H = A, L = B; after each, A F B H L go into a CRC-16 (CCITT), the flags with their
undocumented bits 3 and 5. RLD/RRD and the block instructions work on fixed memory at BA00h (with the CRC table at B800h: scratch RAM the pages share). About 80 million T-states:
20 s at 4 MHz.

| # | Group | # | Group |
|---|---|---|---|
| 1 | ADD ADC SUB SBC CP A,B | 8 | ADD ADC SBC HL,BC |
| 2 | AND XOR OR B | 9 | RLD RRD |
| 3 | INC DEC A | 10 | LDI LDD CPI CPD |
| 4 | DAA, also after ADD and SUB | 11 | IXH IXL (undocumented) |
| 5 | CPL NEG RLCA RRCA RLA RRA | 12 | LD A,R after LD R,A; LD A,I |
| 6 | CB rotates and shifts on A, SLL too | 13 | SCF CCF (information) |
| 7 | BIT 0/3/5/7,A, SET, RES | | |

The expected CRCs (`cpuexp.asm`) come from running the page's own `cpurun` on a Z80 core that passes zexall, Zilog
behaviour throughout. Group 13 is information: bits 3 and 5 after SCF and CCF depend on the maker (and on the
instruction before), and what the PC-8801's NEC uPD780 does isn't settled. Bytes: E340h-E359h the CRCs, E35Fh AAh when
the run has finished.

**Found (2026-12-12):** M88's Z80 core (`Z80_x86.cpp`) differed in five groups, found by logging every case of one
instruction in M88 and in the reference and comparing them:

- DAA: H and C wrong in 838 of 2048 cases (A itself right). It used the x86 DAA/DAS, whose AF and CF rules differ: H
  stayed set when the low digit needed no change, and C was set by the low digit's correction (00h with N and H: FAh
  with C set; a Z80 leaves C clear). zexdoc checks these. Now a table of A and F for every A, C, N and H.
- BIT n,r: P/V wasn't set to Z, and bits 3 and 5 came from the tested bit only (they come from the whole register).
- ADD HL/IX/IY,rr: bits 3 and 5 weren't set from the result's high byte.
- LDI LDD (bits 3 and 5 from A + the byte) and CPI CPD (from A - the byte - H): left as they were.
- SCF CCF: bits 3 and 5 come from A alone (a Zilog Z80 also keeps them from the flags before, here); left as it is.

After the fixes groups 1-12 pass on SR, FA and FA at 8 MHz; the timing page's CPU count is unchanged (16407).

## D Palette and layers (`pal.asm`)

Eight bars of graphics colours 0-7 over lines 40-159, drawn from code below C000h (so it can run while the graphics
planes are switched in), then keys change how they are shown, for the eye and for the API's `/video`:

| Key | Sets | Expect |
|---|---|---|
| 1 | the digital palette (port 32h bit 5 = 0), 54h-5Bh = 0-7 | the eight colours |
| 2-5 | the analog palette (32h bit 5 = 1): ramps of grey, red, green, blue, levels 0-7 for colours 0-7 (a write with bit 6 = 0 sets blue in bits 0-2 and red in bits 3-5, with bit 6 = 1 green) | eight steps |
| 6 | b/w graphics (31h bit 4 = 0); each press the next background colour with port 52h, bits 4-6 = B R G | black, blue, red, magenta, green, cyan, yellow, white behind the bars |
| 7 | each press the next layer value on port 53h: 00 01 02 04 08 0E (bit 0 text off; bits 1-3 the planes, in b/w) | |

ESC puts back port 32h as found (BASIC leaves A9h: the analog palette), the palette, 31h, 52h and 53h, and clears the
graphics. Bytes: E360h the last key, E361h port 52h, E362h port 53h, E37Eh runs, E37Fh AAh once the bars are drawn.

**Found (2026-12-12):** M88 took port 52h's background from bits 3-5 at level 255 (`screen.cpp`), so 10h (blue) came
out red, 20h (red) green, 40h (green) black, and the 255 read past the 8 levels of the brightness table when the colour
was drawn. ePC-8801MA and X88 both take bits 4-6 at level 7; fixed so. Also, the API's `/video` showed port 32h only
as of its last bit 5 change (A8h instead of A9h at BASIC's prompt); it now keeps every bit. In colour mode M88 ignores
53h bits 1-3, as ePC-8801MA does.

Checked (2026-12-12, FA and SR): the ramps and colours as set, the eight background colours after the fix, and ESC
leaves 31h, 32h and 53h as BASIC had them.

## E Graphics display modes (`gmode.asm`)

Each graphics plane gets its own pattern, so a screenshot shows which planes are shown and where: blue (plane 0) a
solid block at bytes 4-23 of every line, red (plane 1) stripes at bytes 30-49 of the even lines, green (plane 2) a
checked block at bytes 56-75, and a full-width line at lines 0 and 199 in every plane. The keys:

| Key | Sets | Expect |
|---|---|---|
| 1 | 640x200 colour (31h = 19h) | blue, red and green blocks |
| 2 | 640x200 b/w (31h = 09h) | the three blocks in white |
| 3 | 640x400 b/w (31h = 08h) | the blue plane is the top 200 lines (the solid block), the red plane the bottom 200 (the stripes), green isn't shown; the `/video` line count is 400 |
| 4 | each press the next value on port 53h: 00 02 04 08 06 0A 0C 0E | in b/w, bit 1 hides plane 0, bit 2 plane 1, bit 3 plane 2; in 640x400, bit 1 the top half and bit 2 the bottom half |

ESC sets 53h to 0, clears the graphics and puts back BASIC's 31h. Bytes: E380h the last key, E381h port 31h, E382h
port 53h, E39Eh runs, E39Fh AAh once the planes are drawn. The page's text is on rows 0-1 and 17-18: BASIC leaves the
function-key labels in reverse on row 19.

**Found (2026-12-12):** in 640x400 M88 ignored port 53h (`screen.cpp` `UpdateScreen400b` made the masks and never
used them), so neither half could be hidden. ePC-8801MA hides the top half (plane 0) with bit 1 and the bottom half
(plane 1) with bit 2; fixed so.

Checked (2026-12-12, FA and SR): the three modes and the `/video` line counts (200, 200, 400), every 53h value in
640x400 and 640x200 b/w after the fix, and ESC leaves 31h = 19h and 53h = 00h.

## F CRTC retrace timing (`vrtc.asm`)

How long the VRTC flag (port 40h bit 5) is high, and where the VRTC interrupt comes. A frame is (rows + retrace rows)
character rows and VRTC is high for the retrace rows, so the share doesn't depend on the CPU clock. It's measured
with two polling loops of the same length (40 T), one counting while VRTC is high and one while it's low, over 8 frames
from a rising edge.

| # | Check | Bytes (E3A0h +) | Expected |
|---|---|---|---|
| 1 | 80x20, BASIC's screen (20 + 2 rows): VRTC high, in 10000ths | 00h-05h: turns high, low, the share | 909 (within 10) |
| 2 | 80x25, set up as BASIC's WIDTH does it (25 + 3 rows) | 06h-0Bh | 1071 (within 10) |
| 3 | The VRTC interrupt (level 1, E6h = 02h): the handler reads port 40h first thing; then counts with the same loop until VRTC falls | 0Ch frames with VRTC high, 0Dh interrupts, 0Eh-0Fh turns | 8 of 8; check 1's count less 0-40 (the time to reach the handler) |

E3BEh counts the runs, E3BFh is AAh when the run has finished. BASIC leaves the VRTC level enabled in E6h, so a request
waits while the menu runs with interrupts off and is taken as soon as interrupts are on, in the display time; the page
ignores interrupts until one whole retrace has gone by.

Checked (2026-12-12): SR 905 / 1067 / 8 of 8, FA 904 / 1065 / 8 of 8 (handler 1265 against 1280), FA at 8 MHz
905 / 1069 / 8 of 8 (2213 against 2231). The shares read 2-6 low from the loops' edges.

## G Instruction timing (`tinst.asm`)

The T-states of 34 instructions or short groups, measured inside the machine against timer B of the sound chip and
compared with Zilog's figures (the uPD780 has the same). Each is copied twice into a loop at 7000h that ends with
INC IY and a poll of the timer B flag (56 T); the loop runs for one period (73.9 ms). The NOPs' loop gives the period
in T, so the results don't depend on the CPU clock, and the last turn, which the flag ends part way, counts as half:
T = ((2 x NOP turns - 1) x 64 / (2 x turns - 1) - 56) / 2, to a few hundredths of a T. OK within 0.2 T. Groups:
PUSH/POP BC 21, LD B,2/DJNZ 28, CALL/RET 27, LDI/DEC/DEC 28, PUSH/POP IX 29, and LDIR, CPIR, OTIR and INIR over 4
bytes with the loads before them (109, 106, 96, 96).

The page runs from the RAM under the BASIC ROM (port 31h bit 1 on), entered and left through `tmstub` and `tmexit`
in the main program. At 8 MHz (port 6Eh bit 7 = 0) memory waits count, so the figures are shown as information only.
Bytes: E3C0h-E3E1h each one's measured T less Zilog's in tenths (signed), E3E2h how many are off, E3EEh runs, E3EFh
AAh when the run has finished.

**Found (2026-12-12):** M88's Z80 core (`Z80_x86.cpp`) took 23 T for LD (IX+d),r, LD (IX+d),n and the IY forms (its
table had 19, and the DD/FD prefix adds 4), and 20 T for each repeat of CPIR/CPDR, INIR/INDR and OTIR/OTDR (LDIR had
21). Fixed to 19 and 21. The first version of the page copied each instruction 32 times, which gave too few turns for
the long groups and read them up to 2 % low; twice, with the half turn, reads them exactly.

Checked (2026-12-12): all 34 OK on FA and SR at 4 MHz after the fix; the disk, timing (16407), interrupts and CPU
pages unchanged.

## H ADPCM memory (`adpmem.asm`)

The OPNA's ADPCM RAM as the CPU reads and writes it through register 08h of the second half (ports 46h/47h), set up
in the order of the YM2608 manual: 00h = 01h (reset), 00h = 60h (memory write) or 20h (memory read), 01h = the RAM
type (bit 1: 8-bit, 0: 1-bit), start, stop, limit; a read starts with two dummy reads. Start, stop and limit count
32-byte units in 8-bit mode and 4-byte units in 1-bit mode (as fmgen has them; the 1-bit unit is not checked on a
real machine). Without an OPNA (SR) the page says so.

| # | Check | Byte (E400h +) | Expected |
|---|---|---|---|
| 1 | 256 bytes written at unit 10h in 8-bit mode and read back: mismatches | 00h | 0 |
| 2 | The same in 1-bit mode at unit 40h | 01h | 0 |
| 3 | Stop = start = 0, 8-bit mode: bytes written until the EOS flag (port 46h bit 2) | 02h | 32 |
| 4 | The same in 1-bit mode | 03h | 4 |
| 5 | Limit 1 (64 bytes in 8-bit mode): 96 bytes 00h-5Fh from 0 wrap round; the first bytes of units 0 and 1 | 04h-05h | 40h 20h |
| 6 | 32 bytes of AAh at unit 0, then 32 of 55h at unit 2000h: unit 0's first byte | 06h | 55h when the RAM is 256 KB (information) |
| 7 | Bytes for which BRDY (port 46h bit 3) didn't come | 07h | 0 |

E40Eh counts the runs, E40Fh is AAh when the run has finished. The page runs from track 5 like page G, through
`ramgo` in the main program.

Checked (2026-12-12): all as expected on FA (256 KB); SR has no OPNA.

## I DMA controller and CRTC status (`dmac.asm`)

The uPD8257 (ports 60h-68h) that feeds the text screen to the CRTC on channel 2, and the CRTC's status (port 51h).
BASIC leaves channel 2 at F3C8h with count 895Fh (2400 bytes, read) and mode E4h (auto load, stop at TC, channel 2
on); channel 1 is unused and free to write.

| # | Check | Bytes (E410h +) | Expected |
|---|---|---|---|
| 1 | Channel 1's address and count written (1234h, 8ABCh) and read back, low byte first | 00h-03h | 34 12 BC 8A |
| 2 | A mode write resets the flip-flop: one address byte, the mode, then 22h 33h | 04h-05h | 22 33 |
| 3 | Channel 2 during VRTC: reloaded for the next frame | 06h-09h | C8 F3 5F 89 |
| 4 | The status (68h) after a frame, then again: channel 2's TC (bit 2) is set at the end of the block even with auto load, and reading the status clears it | 0Ah-0Bh | 04 00 |
| 5 | The CRTC's status during display | 0Ch | bit 4 (video enable) set: 10h |
| 6 | Channel 2 off for 2 frames: the CRTC's status; then BASIC's set-up again | 0Dh | bit 3 (DMA underrun) set; then 10h |

E41Eh counts the runs, E41Fh is AAh when the run has finished. In check 6 M88 also clears bit 4 on the underrun (08h);
ePC-8801MA keeps it (18h). That part is information.

**Found (2026-12-12):** M88 read the CRTC's status on port 50h and sent reads of port 51h through the command
decoder as a parameter write of 0, so the status read as FFh and a read could change the CRTC's set-up; ePC-8801MA and
X88 read the status on 51h (A0 = 1, as on the uPD3301) and the parameter on 50h. Fixed: 51h is the status, 50h reads
FFh (the light pen's parameters, the only ones to read, aren't emulated). M88's 8257 set channel 2's TC only without
auto load and never cleared the TC bits; the 8257 sets TC at the end of each block and clears the bits when the status
is read, as ePC-8801MA has it. Fixed, with a slip in the auto-load copy of channel 2's mode.

Checked (2026-12-12): all OK on FA and SR after the fixes; the text, screen modes and retrace timing pages unchanged.

## J Sound chip timers (`timers.asm`)

The OPN/OPNA's timers A and B (registers 24h-27h) and the prescaler (2Dh-2Fh). Timer A's period is 72 x (1024 - NA)
clocks, timer B's 1152 x (256 - NB), at /6 (the prescaler after a reset). Register 27h: bits 0-1 load (run) A and B,
bits 2-3 let them set their flags (port 44h bits 0-1), bits 4-5 reset the flags. Counts within 1 are OK.

| # | Check | Bytes (E420h +) | Expected |
|---|---|---|---|
| 1 | Timer A's overflows in 4 periods of timer B (NB = 0), both started by one write; NA = 0, 512, 768, 896 | 00h-03h | 16 32 64 128 |
| 2 | Timer B's overflows in 16 periods of timer A (NA = 0); NB = 0, 128, 192, 240 | 04h-07h | 4 8 16 64 |
| 3 | Timer B loaded without its flag enabled (27h = 02h), 9 frames: the flag | 08h | 0 |
| 4 | Timer B's load bit cleared after its first overflow, 9 frames: the flag | 09h | 0 |
| 5 | Timer A (NA = 0) overflows in 60 frames with the prescaler at /6 (2Dh), /3 (2Dh, 2Eh), /2 (2Fh) | 0Ah-0Ch | 57 115 172 |

E43Eh counts the runs, E43Fh is AAh when the run has finished. The page puts the prescaler back to /6.

**Found (2026-12-12):** in fmgen (`fmtimer.cpp`) a timer once started never stopped: register 27h's load bits were
looked at only when 1, so clearing one left the timer running (check 4 read 1). And the prescaler didn't change the
timers: their periods were worked out when NA and NB were written, with the step of that moment, and never again
(check 5 read 57 57 57). Fixed: a load bit going to 0 stops its timer, and a prescaler change works the periods out
again and carries a count in progress on at the new rate.

Checked (2026-12-12): all OK on FA and SR after the fix; the sound, timing and interrupts pages unchanged.

## K Disk unit FDC (`kfdc.asm`)

The disk unit's uPD765, driven directly. The page sends its last part (`ksub`-`ksubend`) to the disk unit's RAM at the
same address with DISK.ROM's command 0Ch (load memory: address, length, the bytes), runs it with 0Dh (execute: address)
and fetches the results with 0Bh (send memory: address, length); the program ends by jumping back to DISK.ROM's command
loop (00C1h). It polls the FDC's status register (FAh; data FBh) with interrupts off, on drive 1 only. The values
expected are the uPD765 data sheet's. ST3's write-protect bit is left out, so the `--wp` image gives the same results.

| # | Check | Bytes (E440h +) | Expected |
|---|---|---|---|
| 1 | The status register when idle; an invalid command (00h); Sense Interrupt Status with nothing to report | 00h-02h | 80 80 80 |
| 2 | Recalibrate, then Sense Interrupt Status (ST0, cylinder) and Sense Drive Status (ST3: ready, track 0, two-sided) | 03h-05h | 20 00 38 |
| 3 | Seek to cylinder 3: the status register while it seeks (drive 1 busy), Sense Interrupt Status, Sense Drive Status for side 0 and side 1 | 06h-0Ah | 81 20 03 28 2C |
| 4 | Read ID on side 0: ST0 ST1 ST2 C H N (R, the sector that comes under the head, is left out) | 0Bh-10h | 00 00 00 03 00 01 |
| 5 | Read ID on side 1 | 11h-16h | 04 00 00 03 01 01 |
| 6 | Read Data of sector 30h, which isn't on the track: ST1 no data | 17h-1Dh | 40 04 00 03 00 30 01 |
| 7 | Read Data of cylinder 5 with the head on cylinder 3: no data, ST2 wrong cylinder | 1Eh-24h | 40 04 10 05 00 01 01 |
| 8 | Read Data of sector 1 with EOT 1, no TC: end of cylinder, C+1 and R 1 | 25h-2Bh | 40 80 00 04 00 01 01 |
| 9 | The same with TC (IN F8h) after the last byte: a normal end | 2Ch-32h | 00 00 00 04 00 01 01 |
| 10 | The status register after the command byte, with a data byte and in the result phase | 33h-35h | 90 F0 D0 |
| 11 | The 256 bytes of check 8 against this page in memory (track 6 sector 1 is 5000h-50FFh): mismatches | 36h | 0 |

E47Eh counts the runs, E47Fh is AAh when the run has finished. The program sets DISK.ROM's buffered track (7F18h) to
none, as it uses the unit's RAM from 4000h (the sector of check 8 at 4000h, the results at 4100h, check 9's sector at
4200h).

**Found (2026-12-12):** M88's Sense Drive Status (`fdc.cpp`) gave ST3's side bit (bit 2) from the side last used, not
from the command's HD bit, so check 3 read 28 28. On the uPD765 the bit is the side select of the command (MAME does the
same). Fixed.

Checked (2026-12-12): all OK on FA and SR after the fix; the disk page works after this one, and SPACE runs it again.

## L USART on the tape interface (`usart.asm`)

The uPD8251 on ports 20h (data) and 21h (mode and command; status). Port 30h bits 4-5 select the tape at 600 baud (00)
or 1200 baud (01); BASIC's tape mode bytes are CEh (save) and 4Eh (load), both x16, so the 8251's clock is 16 times the
baud rate. The motor (bit 3) stays off. Status: bit 0 TxRDY (the transmit buffer is free), bit 1 RxRDY, bit 2 TxEMPTY
(nothing left to send), bits 3-5 the errors. As the data sheet says, the TxRDY status bit doesn't depend on TxEN (only the
TxRDY pin does). The page resets the 8251 as BASIC does (00h 00h 00h 40h) and puts BASIC's port 30h back at the end.

| # | Check | Bytes (E480h +) | Expected |
|---|---|---|---|
| 1 | Status after an internal reset, mode CEh, command 00h | 00h | 05 |
| 2 | Transmitter off: status after a write, 2 frames later, then 3 frames after TxEN | 01h-03h | 00 00 05 |
| 3 | Transmitter on: status once the first byte has left the buffer, right after a second write, 3 frames later | 04h-06h | 01 00 05 |
| 4 | A write after an internal reset and a new mode, with no command: status 2 frames later (the reset turns the transmitter off) | 07h | 00 |
| 5 | Bytes sent in 60 frames at 1200 baud, mode CEh (11 bits a byte), the buffer kept full | 08h-09h | 116 |
| 6 | The same with 4Eh (1 stop bit: 10 bits) | 0Ah-0Bh | 127 |
| 7 | 600 baud, CEh | 0Ch-0Dh | 58 |
| 8 | 1200 baud, CFh (x64: a quarter of the rate) | 0Eh-0Fh | 29 |
| 9 | 1200 baud, BAh (7 bits, even parity, 1.5 stop bits: 10.5 bits) | 10h-11h | 121 |

Counts within 1 are OK (60 frames are 1.062 s in BASIC's 20-row mode). The count starts at a VRTC edge with the
transmitter already busy. E4BEh counts the runs, E4BFh is AAh when the run has finished.

**Found (2026-12-12):** M88's 8251 (`sio.cpp`) had no transmit buffer: a byte written while TxEN was off was dropped,
and while a byte was being sent, TxRDY stayed 0 until the end (check 2 read 05 05 05, check 3 05 00 05). An internal
reset left the transmitter on (check 4 read 05). And the tape's byte time (`tapemgr.cpp`) ignored the mode's clock
factor, so x64 sent at the x16 rate (check 8 read 116). Fixed: one byte waits in the buffer in front of the one being
sent, TxEN starts a waiting byte, an internal reset turns the transmitter and receiver off, and the byte time follows
x1/x16/x64. A BASIC `LOAD "CAS:"` of a tape still loads, and a `SAVE "CAS:"` takes as long as before (9.5 s against 9.6 s).

Checked (2026-12-12): all OK on FA and SR after the fixes.

## M ADPCM playback timing (`adplay.asm`)

The OPNA's ADPCM plays fM/144 x delta-N/65536 samples a second, two a byte; timer A's period is 72 x (1024 - NA)
clocks of fM/2. The page times the playback with timer A at NA = 960 (9216 clocks of fM, 1.154 ms), so the counts don't
depend on the clock: periods = samples x 65536 / (delta-N x 64). It plays with the level at 0 and both outputs off,
so nothing is heard. Counts within 2 are OK. On a machine without the OPNA the page says so.

| # | Check | Bytes (E4C0h +) | Expected |
|---|---|---|---|
| 1 | Memory playback of units 0-63 (2048 bytes, 4096 samples) in 8-bit mode at delta-N 4000h: timer A periods to EOS | 00h-01h | 256 |
| 2 | The same at delta-N 8000h | 02h-03h | 128 |
| 3 | The same at delta-N 2000h | 04h-05h | 512 |
| 4 | Port 46h bit 5 (PCM busy) just after the start, and after EOS, in 1 | 06h-07h | 20 00 |
| 5 | Playback from the CPU (00h = 80h, no MEMDATA) at delta-N 1000h: bytes written to 08h at BRDY in 256 periods | 08h-09h | 512 |

E4FEh counts the runs, E4FFh is AAh when the run has finished.

**Found (2026-12-12):** fmgen (`opna.cpp`) had no playback from the CPU. With MEMDATA off it still played the ADPCM
RAM, and BRDY always read 1, so check 5 took 7655 bytes as fast as the loop could write them. Added: the chip takes the
byte in register 08h as it starts on it (high nibble first) and sets BRDY for the next; a write clears BRDY. BRDY
outside this mode still always reads 1, as before. Memory playback was already exact (256, 128, 512).

Checked (2026-12-12): all OK on FA and MA after the fix; the ADPCM memory, sound and sound timers pages unchanged.

## N Disk unit timing (`dtime.asm`)

The page sends page K's disk-unit part together with its own to the disk unit and runs two programs there. The disk
unit's CPU runs at 4 MHz.

| # | Check | Bytes (E500h +) | Expected |
|---|---|---|---|
| 1 | 2,000,000 cycles of a loop in the disk unit, timed by the main CPU with timer A at NA = 960 (1.1538 ms) | 00h-01h | 433 periods (within 2) |
| 2 | Read ID 17 times on cylinder 3 side 0: steps of +1 from one sector to the next (16 wraps to 1) | 17h; the sectors 06h-16h | 16 |
| 3 | The 16 Read IDs after the first: one turn of the disk, counted in 37-cycle loops | 04h-05h | 200 ms at 300 rpm (194-206) |
| 4 | A seek from cylinder 0 to 39, counted in 33-cycle loops | 02h-03h | information |

E53Eh counts the runs, E53Fh is AAh when the run has finished. The times leave out the few cycles between the loops
(about 1.5 %).

**Found (2026-12-12):** M88 models the disk's turn only for FDX images. With a D88, Read ID answers in about 30 us
and gives the next sector in the image, so check 3 read 6-9 ms. Added as an option, off by default because it makes
D88 loading slower: **Options -> CPU -> 回転待ち** (Flag2 bit 19), which works with FDD ウェイト on. The sectors of a D88
track are taken as evenly spaced round the 200 ms turn, in the image's order; Read ID and Read Data start from the
sector that comes under the head next and wait for it (its ID, then 44 bytes to the data). With it on, check 3 reads
196 ms. Seek times (check 4) follow M88's 4 ms a step plus 5 ms, counting double steps for 2D disks.

Checked (2026-12-12): checks 1, 2 and 4 the same on FA and SR; check 3 OK with 回転待ち on. With it on, pages 1 and K
are unchanged, and a BASIC game (Black Onyx, SR) still loads, in about 40-60 s instead of 10.

## O CPU instructions 2 (`cpu2.asm`, `cpu2exp.asm`)

What page C leaves out, run with page C's code (every value of A, the F and B lists, a CRC-16 of A F B H L after each
case) and checked against the same zexall-passing reference core (`cpu2exp.asm`, from a run of the page's `o2run` on
it). The I/O instructions use port 70h, the text window, which reads back what was written to it. Before each case IX
= BA80h (scratch RAM) and IY = 4000h (only read through: it points at the page). About 65 million T-states: 16 s at
4 MHz.

| # | Group | # | Group |
|---|---|---|---|
| 1 | IN A,(C), IN F,(C), IN L,(C) | 5 | DD CB with a register (RLC (IX+d),B ... SET 7,(IX+d),B; BIT as 44h) |
| 2 | INI IND INIR INDR | 6 | NEG mirrors (ED 4C ... 7C), ED codes that do nothing, DD/FD on other instructions, DD FD |
| 3 | OUTI OUTD OTIR OTDR, OUT (C),0 | 7 | R after LD R,A and prefixed instructions (CB, ED, DD CB, DD DD FD) |
| 4 | BIT n,(IX+d), BIT n,(IY+d): bits 3 and 5 | 8 | BIT n,(HL) after ADD HL,BC: bits 3 and 5 (information) |

Group 8's bits 3 and 5 come from MEMPTR, an internal register holding the address the CPU worked out last (here
HL+1 from ADD HL,BC). M88 doesn't keep it, so the row says "differs".

Then interrupts, IM 2 with the VRTC on level 1; before each the page waits for a VRTC with DI, so a request is
waiting:

| # | Check | Bytes (E540h +) | Expected |
|---|---|---|---|
| 9 | EI DI, EI NOP DI, EI EI DI: interrupts taken | 10h-12h | 00 01 00 (none right after EI) |
| 10 | EI HALT: taken; the code after HALT ran | 13h-14h | 01 01 |
| 11 | P/V of LD A,I: with DI; right after EI; after EI NOP | 15h-17h | 00 04 04 |
| 12 | LDIR of 7936 bytes (0100h-1FFFh to 2100h) with the VRTC on: taken, bytes wrong, BC/DE/HL wrong | 18h, 19h, 1Ah | 1 or more, 00, 00 |
| 13 | IM 1: taken through 0038h | 1Bh | 01 |

00h-0Fh hold the eight CRCs, 3Eh counts the runs, 3Fh is AAh when the run has finished.

**Found (2026-12-12):** M88's Z80 core (`Z80_x86.cpp`) differed in groups 2, 3, 4 and 5 and in check 11:

- INI, IND, OUTI, OUTD and their repeats gave DEC B's flags with N set. A Z80 takes S, Z, 5 and 3 from B, N from
  bit 7 of the byte moved, H and C from the carry of the byte plus C+1 or C-1 (INI/IND) or L after the step
  (OUTI/OUTD), and P/V from the parity of that sum's low 3 bits XOR B.
- BIT n,(IX+d)/(IY+d) took bits 3 and 5 from the byte read; they come from the address's high byte. (Group 5 failed only
  on its BIT case: the DD CB register copies were right.)
- LD A,I gave P/V from IFF1, and EI only set the flip-flops after running the next instruction, so LD A,I right after
  EI read 0. EI sets them at once; only taking an interrupt waits.

Fixed: all groups but 8 and all checks pass on SR, FA and FA at 8 MHz. Pages 1, 3, A, C, G, K and N give the same
results as before (the CPU count 16407, block I/O timing unchanged), and a BASIC game (Black Onyx) still boots.

## P OPNA flags and interrupt (`opnirq.asm`)

The YM2608's flags (timer A 01h, timer B 02h, EOS 04h, BRDY 08h, ZERO 10h) and its interrupt, level 4. Port 44h reads
timers A and B only; port 46h reads all the flags. Register 29h bits 0-4 let each flag drive the interrupt. Register
10h of the second half (flag control): bits 0-4 hide a flag from port 46h and from the interrupt, and bit 7 clears all
the flags. As ymfm has it, a hidden flag still sets inside the chip (port 44h shows it), and a write to 29h or 10h
changes the interrupt at once. Timer A runs at NA = 1023 just long enough to set its flag and is stopped, the flag
kept. The handler counts and leaves E4h alone, so at most one interrupt is taken each time. Without an OPNA (SR) the
page says so.

| # | Check | Bytes (E580h +) | Expected |
|---|---|---|---|
| 1 | Timer A's flag on ports 44h and 46h | 00h-01h | 01 01 |
| 2 | The same with 10h = 01h (hidden) | 02h-03h | 01 00 |
| 3 | Port 44h after 10h = 80h | 04h | 00 |
| 4 | Interrupts from the flag with 29h = 80h, then 81h | 05h-06h | 0 1 |
| 5 | 29h = 82h with the flag set; then 29h = 83h | 07h-08h | 0 1 |
| 6 | 29h = 81h, 10h = 01h with the flag set; then 10h = 00h | 09h-0Ah | 0 1 |
| 7 | ADPCM unit 0 played to EOS with 29h = 84h: 10h = 00h, then 10h = 04h | 0Bh-0Ch | 1 0 |

E5BEh counts the runs, E5BFh is AAh when the run has finished. The page leaves 29h = 83h, 10h = 00h.

**Found (2026-12-12):** fmgen (`opna.cpp`) didn't look at the interrupt again after a write to 29h or 10h (its code
had the call commented out with a question mark), so a flag already set when its interrupt was enabled or shown never
asked (checks 5 and 6). And a flag hidden by 10h never set at all, so port 44h didn't show it either (check 2). Fixed:
both writes update the interrupt at once, and the flags always set, with 10h hiding them from port 46h and the interrupt
only.

Checked (2026-12-12): all OK on FA and MA after the fix; pages 2, A, H, J and M unchanged. Page 2's check 4 was found
to read 63 now and then, before these changes too: it now takes 63 or 64.

## Q Memory 2 (`mem2.asm`)

The memory switches page 6 leaves out.

| # | Check | Bytes (E5C0h +) | Expected |
|---|---|---|---|
| 1 | Port 32h bit 4 (TMODE): F000h-FFFFh is the high-speed RAM (0) or main RAM (1). 5Ah written to F010h with TMODE 1, A5h with TMODE 0, then F010h read with TMODE 0 and 1 | 00h-01h | A5 5A |
| 2 | Port E2h's separate enables of the extended RAM, bank 0: C3h in main RAM at 1000h, 3Ch written with E2h = 10h (write only), then 1000h read with E2h = 10h, 01h (read only), 00h | 02h-04h | C3 3C C3; none (three the same) without extended RAM |
| 3 | The dictionary ROM (JISYO.ROM, MA and later): F1h bit 0 = 0 puts it at C000h-FFFFh, F0h picks one of its 32 banks of 16 KB. Sums of C000h-C0FFh in banks 0 and 1 | 05h-08h | information; none when they are the RAM's |
| 4 | A write to C000h with the ROM in: the byte read changes (00 = it doesn't); then, ROM out, C000h-C0FFh against the RAM before (bytes that differ) | 09h, 0Ah | 00 00 (00 alone without the ROM) |

E5FEh counts the runs, E5FFh is AAh when the run has finished. Check 2 runs from B000h (E2h switches 0000h-7FFFh under
the page); check 3 runs below C000h with the stack below it. The RAM is compared before the write test, and where a
write with the ROM in goes is not checked. The page puts C000h-C0FFh, F010h, 1000h and the ports back.

Checked (2026-12-12): all OK on MA (extended RAM and dictionary ROM), FA and SR (neither: none); nothing to fix.

## R FDC format and deleted data (`rfdc.asm`)

This page goes further with the disk unit's FDC than page K does. The disk unit runs it from 5000h in its own RAM. It works on
drive 2, cylinder 36 side 1, which is track 73 of `blank.d88`, and **formats that track again on every run**. All of it is
MFM, read and written by polling. The FDC's bytes are taken as the uPD765 data sheet gives them; where the data sheet
doesn't say, MAME's `upd765.cpp` was the guide. Each test takes one row. Under the rows, the page shows the expected bytes of
any row marked WRONG; `--` marks bytes that aren't checked. Reads show ST0 ST1 ST2, the bytes transferred (high, low),
the bytes that differ from what was written (high, low), then C H R N.

| # | Check | Bytes (E700h +) | Expected |
|---|---|---|---|
| 1 | Recalibrate, then Sense Interrupt Status; Seek 36, the same | 00h-03h | 21 00 21 24 |
| 2 | Format a Track: N 3 (1024 bytes), 5 sectors, gap 74h, filler E5h; IDs 24 01 01 03, 24 01 03 03, 24 01 05 03, 50 01 02 03, 24 01 04 03 | 04h-0Ah | 05 00 00; the C H R N mean nothing after a format (MAME gives 0 0 0 N) |
| 3 | Read ID five times: ST0 ST1 ST2 of the first, the Rs turned round to start at 1, and the C of sector 2 | 90h-98h (from 0Bh-2Dh) | 05 00 00 01 03 05 02 04 50 |
| 4 | Read Data of sector 1 (EOT 1), TC after 1024 bytes | 2Eh-38h | 05 00 00 04 00 00 00 25 01 01 03 |
| 5 | Read Data of C 50h R 2. The C in the ID counts, not the cylinder the head is on | 39h-43h | 05 00 00 04 00 00 00 51 01 01 03 |
| 6 | Read Data of C 24h R 2, which isn't on the track: no data (ST1 04h), and a C that differs (ST2 10h) | 44h-4Eh | 45 04 10 00 00 00 00 24 01 02 03 |
| 7 | Write Deleted Data to sector 4 (5Ah) and Write Data to sector 5 (A5h), TC after 1024 bytes each | 4Fh-5Ch | 05 00 00 25 01 01 03, twice |
| 8 | Read Data from sector 4 to EOT 5, SK = 0, no TC: the deleted sector is read, CM is set and the command ends there with a normal end | 5Dh-67h | 05 00 40 04 00 00 00 (C H R N not checked) |
| 9 | Read Deleted Data of sector 4, TC | 68h-72h | 05 00 00 04 00 00 00 25 01 01 03 |
| 10 | Read Deleted Data from sector 3, which has normal data, to EOT 5, SK = 0, no TC: CM, and the command ends after sector 3 | 73h-7Dh | 05 00 40 04 00 00 00 (C H R N not checked) |
| 11 | Read Data from sector 4 to EOT 5, SK = 1, TC after 1024 bytes: sector 4 is skipped, sector 5 (A5h) is read, and CM is set | 7Eh-88h | 05 00 40 04 00 00 00 25 01 01 03 |

E7FEh counts the runs. E7FFh is AAh when a run has finished. After a run, `blank.d88` holds track 73 as five 1024-byte
sectors, with sector 4 marked deleted (10h in its D88 header).

**Found (2026-12-12):**
- With SK = 0, M88 didn't stop at a sector whose data mark differed (CM). It went on to EOT, so tests 8 and 10 read 2048
  and 3072 bytes and ended with EN (45 80 00).
- With SK = 1, the CM of the skipped sector was lost from the result (test 11 gave ST2 00).

Fixed in `fdc.cpp`: the command now ends after such a sector, and CM stays in the result once it is set. Also with FDD
no-wait, the FDC ended a command at EOT after 10 us where it would wait 200 us for TC. The disk unit's polled TC came
later than that now and then, so test 9 sometimes read EN. That wait is now 200 us in both modes.

Checked (2026-12-12): all OK on FA and SR with FDD wait, with FDD no-wait (three runs) and with D88 rotation on. Pages 1, K and N are
unchanged.

## S 8255 link to the disk unit (`lsio.asm`)

The two 8255s that link the main CPU and the disk unit, ports FCh-FFh on each side. Main's port A reads the disk
unit's port B, and main's port B goes to the disk unit's port A. The halves of port C cross: main's bit 4+n is the
unit's bit n, and the unit's bit 4+n is main's bit n. DISK.ROM sets both sides to mode 91h: A in, B out, C high out,
C low in. The page sends a program to the disk unit (0Ch, 0Dh, as page K does). Main and the unit then work through
two stages together, keeping step through port C. Each side waits for a level, never a pulse, and no line is ever
driven from both ends, so the page is safe on a real machine:

- Stage 1, both sides in 91h: each side reads the other's port B and its own output latch.
- Stage 2: main goes to 93h (B in), and then the unit goes to 81h (A and B out).

The expected values follow the 8255 data sheet. An output port reads back its latch, and a mode set clears every
output.

| # | Check | Bytes (E600h +) | Expected |
|---|---|---|---|
| 1 | Main: port B, 5Ah written, read after a mode set (91h) | 00h | 00 |
| 2 | Main in 91h: port A (the unit's B = 5Ah), port B's own latch (A5h) | 01h-02h | 5A A5 |
| 3 | Main after the mode set 93h: port C's high half (its outputs) | 03h | 00 |
| 4 | Main in 93h: port B, now an input (the unit's A = 3Ch), port A (the unit's B = C3h) | 04h-05h | 3C C3 |
| 5 | Main's port C with its bits 5-6 set and the unit's bits 6-7 set | 06h | 6C |
| 6 | The unit in 91h: port B's own latch (5Ah), port A (main's B = A5h) | 10h-11h | 5A A5 |
| 7 | The unit after the mode set 81h: port A, now an output | 12h | 00 |
| 8 | The unit in 81h, 3Ch to A and C3h to B: both read back | 13h-14h | 3C C3 |
| 9 | The unit's port C with its bits 6-7 set and main's bits 5-7 set | 15h | CE |
| 10 | Waits that timed out (about a second each): the unit, main | 16h-17h | 00 00 |

E63Eh counts the runs. E63Fh is AAh when a run has finished. The unit's program goes back to 91h and returns to
DISK.ROM once main has seen it. Then main goes back to 91h and waits about 20 ms before fetching the unit's results.

**Found (2026-12-12):** when port A was an output, M88's 8255 read it back from port B's latch (check 8 read C3 C3).
Port A's output bits now read port A's own latch (`pio.h`). DISK.ROM and the games we know keep port A as an input,
so this mattered only to a program that sets port A as an output.

Checked (2026-12-12): all OK on FA, SR and FA at 8 MHz. Pages 1, K and R are unchanged, and Black Onyx loads.

## T Calendar clock data out (`tcal.asm`)

The calendar chip's DATA OUT pin (port 40h bit 4) outside the time transfers. In register hold, the uPD1990A and
uPD4990A put out a 1 Hz square wave with a 50% duty. In time read, the uPD4990A does the same, while the uPD1990A
gives 0.5 Hz. In register shift and time set, the pin shows the shift register's lowest bit. This is the data sheet's
behaviour, and MAME's `upd1990a.cpp` has it too. Frames are counted by the VRTC.

| # | Check | Bytes (E640h +) | Expected |
|---|---|---|---|
| 1 | Register hold: the changes of DATA OUT in 150 frames (2.7 s at 55.4 Hz, 2.4 s at 62.4 Hz); the frames from the first change to the last | 00h; 01h-02h | 4-6; about 28 a change at 55.4 Hz (information) |
| 2 | Time read: the same | 03h | 4-6 (uPD4990A) |
| 3 | Register shift after a time read, with no clock: changes in 30 frames | 04h | 0 |
| 4 | The seconds read right after DATA OUT rises and right after it falls | 05h-06h | information: equal if the second moves on as it rises; 07h counts edges that didn't come within 150 frames |

E67Eh counts the runs. E67Fh is AAh when a run has finished.

**Found (2026-12-12):** M88 gave 0 on DATA OUT in register hold and time read; the 1 Hz output wasn't emulated (the
code for it was commented out). It now puts out 1 Hz, taken from the PC's clock as the time is, so it is high for the
first half of each second, and the second moves on as it rises (`calender.cpp`). On a real chip that phase isn't
known, so check 4 is information.

Checked (2026-12-12): all OK on FA, SR and FA at 8 MHz; changes about 28 frames apart. Page 8 is unchanged.

## U Sound Board II (`sbii.asm`)

The PC-8801-23, a second YM2608 at A8h-ADh. A8h/A9h are the first half (address/status, data) and ACh/ADh the second.
Port AAh bit 7 masks its interrupt, which shares level 4 with the built-in chip (masked by port 32h bit 7). In M88 it
is set with Options -> sound, "FM (A8h)" = OPNA (Flags bit 19). The page uses page P's timer and interrupt routines
on the board's ports.

| # | Check | Bytes (E680h +) | Expected |
|---|---|---|---|
| 1 | Register FFh at A8h; port AAh as read | 00h, 01h | 01 (OPNA); AAh information (M88: FF) |
| 2 | Timer A's flag set on the board: ports A8h, ACh, and the built-in chip's 44h | 02h-04h | 01 01 00 |
| 3 | Interrupts from that flag (29h = 81h, the built-in chip masked) with AAh = 00h, 80h, then 00h with the flag still set | 05h-07h | 1 0 1 |
| 4 | 32h bit 7 = 0 with AAh = 80h: interrupts from the board; then from the built-in chip's timer A flag | 08h-09h | 0 1 |
| 5 | The ADPCM RAMs are separate: unit 0 of the built-in chip written with AAh, the board's with 55h, then read back | 0Ah-0Bh | AA 55; none without a built-in OPNA (SR) |

E6BEh counts the runs. E6BFh is AAh when a run has finished. Without the board, check 1 reads FF FF and says so.

Checked (2026-12-12): all OK on FA and SR (check 5 none) with the board; FA without it says so. Nothing to fix.

## V FDC seeks on two drives (`fseek.asm`)

The disk unit's FDC with two drives seeking at once, and its step rate. Like page R, the part that drives the FDC runs
in the disk unit at 5000h, by polling. It ends with DISK.ROM's Specify (`03 DA 19`) put back and both drives
recalibrated.

| # | Check | Bytes (E800h +) | Expected |
|---|---|---|---|
| 1 | Recalibrate drives 1 and 2, then Sense Interrupt Status x3 (shown in drive order) | 00h-05h | 20 00 21 00 80 FF |
| 2 | Seek drive 1 to 5 and drive 2 to 30: the status register's busy bits, then SIS x3 | 06h-0Ch | 03 20 05 21 1E 80 FF |
| 3 | Seek drive 1 to 5 again, where it already is: SIS x2 | 0Dh-10h | 20 05 80 FF |
| 4 | Seek drive 3, not connected: SIS x2 | 11h-14h | information (M88: 6A 00 80 FF) |
| 5 | Seek drive 1 from 0 to 10 with SRT Dh (DISK.ROM's) and with SRT 0, counted in polling loops; the second over the first, x 10 | 15h-18h, 1Ah | 45-56 (16/3 = 5.3 a step, less with the fixed part) |
| 6 | Waits for the FDC that ran out | 19h | 00 |

E83Eh counts the runs. E83Fh is AAh when a run has finished.

Found and fixed in M88 (`fdc.cpp`, `fdc.h`):
- Check 5 gave the same count for both step rates: the seek time ignored Specify's SRT. It's now
  400 x steps x (16 - SRT) / 3 + 500 ticks, the same as before for DISK.ROM's SRT Dh.
- Check 4 read `6A E4` on FA: only drives 0 and 1 were set up, so a seek to unit 2 used a drive that was never
  initialised. All four are now.

Checked (2026-12-12): all OK on FA and SR (ratio 50). Pages K, N, R and 1 are unchanged; Black Onyx boots.

The menu is now drawn from a table (`menu.asm`, loaded on track 2), which frees about 900 bytes in the main program.

## W Graphics ALU 2 (`galu.asm`)

What page 5 leaves out of the V2 ALU (port 32h bit 6, ports 34h and 35h) and how it switches with ports 5Ch-5Fh. All
its bytes are at FF80h-FF87h of the graphics memory, below the 200 lines shown.

| # | Check | Bytes (E840h +) | Expected |
|---|---|---|---|
| 1 | Every plane operation of port 34h (bits n and n+4: 00 reset, 01 set, 10 invert, 11 none): 3Ch written over planes of 0Fh with 34h = 42h, 65h, 32h, 15h, read back B R G | 00h-0Bh | 03 3F 33, 3F 33 0F, 33 0F 03, 0F 03 3F |
| 2 | Compare reads of a byte with B AAh, R CCh, G F0h (each colour once) for colours 0-7, then 35h = 8Fh (bit 3 isn't a colour bit) | 0Ch-14h | 01 02 04 08 10 20 40 80, 80 |
| 3 | The latch: a read loads it, a mode 0 write (all set) doesn't; a mode 1 write after that | 15h-17h | AA CC F0 |
| 4 | 32h bit 6 = 0: OUT 5Ch, IN 5Ch; OUT 35h,80h, IN 5Ch, then FF80h | 18h-1Ah | F9 F9 11 (the plane stays, as in X88 and ePC-8801MA) |
| 5 | 32h bit 6 = 1: OUT 5Dh ignored (IN 5Ch); FF80h through the ALU (compare colour 0); 35h bit 7 = 0: main RAM (FF80h XOR main RAM's byte); 32h bit 6 back to 0 (IN 5Ch) | 1Bh-1Eh | F8 88 00 F8 |

E85Fh is main RAM's byte at FF80h. E87Eh counts the runs. E87Fh is AAh when a run has finished.

Found and fixed in M88 (`memory.cpp`): check 4 read `F9 F8` and main RAM. Writing port 35h with bit 7 set always
switched C000h-FFFFh to main RAM, even with 32h bit 6 = 0, where the ALU is off and 5Ch-5Fh choose. Now 35h bit 7
only matters in ALU mode, as in X88 and ePC-8801MA.

Checked (2026-12-12): all OK on FA and SR. Pages 5, E, 6 and Q are unchanged.

The menu's prompt is now on row 1, which frees row 18 for W and X.

## X Memory wait states (`xwait.asm`)

How long reads from each kind of memory take, in vertical retrace and while the screen is drawn. A loop of 16
`LD A,(HL)` (146 T without waits, the port 40h VRTC bit tested each time round) is counted in each phase over 32
frames, and the reads' waits are worked out against main RAM's count: 10 x 146 x (main - this) / (16 x this) tenths.

| # | Reads from | Bytes (E880h + 6n) | FH measured, 4 MHz, 24 kHz (VRTC / display) |
|---|---|---|---|
| 1 | Main RAM at B000h (the reference) | 00h-05h | 0.0 / 0.0 |
| 2 | F100h, high-speed RAM (32h bit 4 = 0) | 06h-0Bh | 0.0 / 0.0 |
| 3 | F100h, main RAM (32h bit 4 = 1) | 0Ch-11h | 0.0 / 0.0 |
| 4 | Graphics memory at C100h, plane 0 by 5Ch | 12h-17h | 0.0 / 1.5 |
| 5 | Graphics memory at C100h through the ALU | 18h-1Dh | 0.0 / 1.5 |
| 6 | As 4 with the graphics display off (31h bit 3 = 0) | 1Eh-23h | 0.0 / 0.0 |

Each row: the retrace and display counts (words), then the waits in tenths (signed bytes). E8A4h is port 6Eh, E8A5h
port 40h. E8BEh counts the runs. E8BFh is AAh when a run has finished. At 4 MHz a row is OK within 0.2 of the FH
figures. At 8 MHz main RAM waits too, so the figures are relative to it (information). The FH figures are the
measurements behind the MiSTer PC88 core (PRs #91, #189, #225, #258).

Found and changed in M88 (`memory.cpp`, `crtc.cpp`; the user's choice): M88's wait table (the same in M88 kai) gave
0.0/1.0 for F000h-FFFFh whatever 32h bit 4 said, and 1.0/2.0 for the graphics memory, also with the graphics display
off. In V2 mode the waits now follow the FH measurements: at 4 MHz only the graphics memory waits, while the screen is
drawn, 1 and 2 on alternate character rows (the CRTC reports each row on a new bus port); at 8 MHz every access 1, the
graphics memory 1 more and 4 4 4 3 more while drawn. Options -> CPU "M88 互換" (Flag2 bit 20) puts M88's table back.

Checked (2026-12-12): all OK on FA and SR at 4 MHz; FA at 8 MHz 0.0/0.0 for all but the graphics memory, 0.0/3.0
relative (3.75 x 146/186); with "M88 互換" the old figures and WRONG. Pages 3, F and G are unchanged; Black Onyx boots.

## Y Interrupt acceptance (`yint.asm`, menu page 2)

When the Z80 takes an interrupt that is already waiting, per the Z80 data sheet: never right after EI (the next
instruction runs first), and an instruction runs whole, prefixes and all. The request is the OPN's timer A flag
(level 4, IM 2, 29h = 81h), set with interrupts off; the handler notes its return address and BC and returns with
interrupts off, so one is taken each time. Each row: the interrupts taken, then the return address less the expected.

| # | Case | Bytes (E8C0h +) | Expected |
|---|---|---|---|
| 1 | EI; LD A,1 | 00h-01h | 01 00 (after LD A,1) |
| 2 | EI; EI; EI; NOP | 02h-03h | 01 00 (after the NOP) |
| 3 | EI; DI; NOP | 04h | 00 |
| 4 | EI; HALT | 05h-06h | 01 00 (after the HALT) |
| 5 | EI; LDIR with BC = 16 | 07h-09h | 01 00 0F (at the LDIR, one byte moved) |
| 6 | EI; LD IX,1234h | 0Ah-0Bh | 01 00 (after the whole instruction) |
| 7 | EI; a DD prefix on a NOP | 0Ch-0Dh | 01 00 (after the NOP) |
| 8 | A CALL to EI; RET | 0Eh-0Fh | 01 00 (after the CALL) |
| 9 | IM 1: through RST 38h | 10h-11h | 01 00 |

E8FEh counts the runs. E8FFh is AAh when a run has finished. The page is on track 10 (1000h-1FFFh), which main loads
with tracks 8 and 9.

Checked (2026-12-12): all OK on FA, SR and FA at 8 MHz. Nothing to fix.

The menu has a second page now: SPACE on the menu switches between them, and each page has its own keys (Y is on page
2). ESC on a test page returns to the menu page it came from.

## Z R register (`zreg.asm`, menu page 2)

R counts opcode fetches (M1 cycles) in its low 7 bits; bit 7 is only what LD R,A put there. Each case runs between two
LD A,R, and the count less the frame's own fetches is shown.

| # | Case | Byte (E900h +) | Expected |
|---|---|---|---|
| 1 | NOP x10 | 00h | 0A |
| 2 | RLC B x4 (CB prefix) | 01h | 08 |
| 3 | NEG x4 (ED prefix) | 02h | 08 |
| 4 | LD IX,nn x4 (DD prefix) | 03h | 08 |
| 5 | RLC (IX+0) x4 (DD CB d op: the displacement and the last byte aren't fetches) | 04h | 08 |
| 6 | DD DD DD NOP x2 (each prefix a fetch) | 05h | 08 |
| 7 | LDIR moving 5 bytes (ED B0 fetched again each time round) | 06h | 0A |
| 8 | LD R,A with FEh, NOP x2, LD A,R: bit 7 kept, the low 7 bits wrap | 07h | 82 |
| 9 | EI; NOP with an interrupt waiting (IM 2, handler only RET): EI, NOP, the acceptance, RET | 08h | 04 |

E93Eh counts the runs. E93Fh is AAh when a run has finished. The page is on track 10 after page Y.

Checked (2026-12-12): all OK on FA, SR and FA at 8 MHz. Nothing to fix.

## 2A SSG I/O ports (`sio2.asm`, menu page 2, key A)

Pages on menu page 2 from here on are named by the page and key: 2A is menu page 2, key A. (Y and Z are on menu page
2 too and keep their letters.)

Register 7 bits 6 and 7 make the SSG's ports A (0Eh) and B (0Fh) outputs. As the YM2203 data sheet, ymfm (MAME) and
ePC-8801MA have it, a port set to output reads back what was written to it; set to input it reads the pins (on the
PC-8801 the joystick connector). After a reset all the registers are 0, so both are inputs.

| # | Check | Bytes (E940h +) | Expected |
|---|---|---|---|
| 1 | Both inputs (7 = 3Fh): 0Eh, 0Fh | 00h-01h | the pins (information) |
| 2 | Port A output (7 = 7Fh), 0Eh = 5Ah, read 0Eh | 02h | 5A |
| 3 | Port B output (7 = BFh), 0Fh = A5h, read 0Fh | 03h | A5 |
| 4 | Both inputs again: 0Eh, 0Fh | 04h-05h | as in 1 |
| 5 | The status register's busy bit after a data write: polls until it clears | 06h | information (M88: 0, no busy time) |

E97Eh counts the runs. E97Fh is AAh when a run has finished. The page puts register 7 back.

Found and fixed in M88 (`opnif.cpp`, `psg.cpp`): checks 2 and 3 read the pins (FF). Register 0Eh and 0Fh reads now
go to the pins only while the port is an input. fmgen's reset put FFh in register 7 (both ports outputs); BASIC never
writes register 7, so with the read fix the joystick and mouse would have read FF. The reset now clears it to 0, as
on the chip; the volumes are 0, so nothing sounds. A snapshot saved before this keeps its FFh until the software writes
register 7.

Checked (2026-12-12): all OK on FA and SR; page B's mouse still reads (35, -10); pages 2, J, P and U are unchanged.

The menu page 2 table moved from track 2 (full) into the main program.

## 2B OPN busy flag (`obusy.asm`, menu page 2, key B)

Status bit 7 (BUSY) is set while the chip takes in a write. Each case waits for the flag to clear, makes one write,
then reads the status port six times, 12 T-states apart (`IN r,(C)`: 3.0 us at 4 MHz, 1.5 us at 8 MHz), and then
counts the polls (38 T each) that still read busy (255 = timeout). There are no real-machine figures for this yet, so
every row is information. ePC-8801MA, from XM8's figures, keeps the flag set for 2.13 us (OPN) or 4.25 us (OPNA) on
44h and 8 us on 46h after a data write or an address write of 2Dh-2Fh; it also forces busy for the game ALPHA. M88 has
no busy time.

| # | Write | Read | Bytes (E980h +) |
|---|---|---|---|
| 1 | address 40h on 44h | 44h | 00h-01h |
| 2 | FM data 40h = 7Fh (channel 1 operator 1 TL: silent) | 44h | 02h-03h |
| 3 | SSG data 08h = 00h | 44h | 04h-05h |
| 4 | FM data 40h = 7Fh | 46h | 06h-07h |
| 5 | second half 40h = 7Fh on 46h/47h | 46h | 08h-09h |
| 6 | the same | 44h | 0Ah-0Bh |
| 7 | address 2Dh (prescaler 1/6, the default) on 44h | 44h | 0Ch-0Dh |

Each case keeps a mask (bit 5 = the first read, B on screen = busy) and the poll count. Without an OPNA (chip ID at
register FFh not 01h, as on the SR) rows 4-6 say so, because 46h reads FFh. E9BEh counts the runs. E9BFh is AAh when
a run has finished.

Checked (2026-12-12) on FA, SR and FA at 8 MHz: M88 never shows busy. Not changed in M88: what the real chips do
still needs measuring on a real machine.

## 2C OPN register reads (`rback.asm`, menu page 2, key C)

Reading the sound chip's registers back, with ymfm (MAME's YM2203/YM2608) as the reference:
- The SSG's registers read back all 8 bits as written. MAME masks unused bits only for the AY-3-8910/8914 ("YM2149:
  no anomaly").
- The FM registers can't be read and give 0.
- Register FFh is the ID: 01h on the OPNA, 0 on the OPN.

Port 47h and the address latch are where M88 (and ePC-8801MA, also fmgen) and ymfm differ, so those rows are information.

| # | Check | Bytes (E9C0h +) | Expected |
|---|---|---|---|
| 1 | SSG 00h-0Dh (not 07h) written FFh and read back: how many differ, the first one, its value | 00h-02h | 00 FF FF |
| 2 | The same with 00h | 03h-05h | 00 FF FF |
| 3 | FM register 40h written 7Fh, read on 45h | 06h | 00 |
| 4 | Register FFh on 45h | 07h | 01 (OPNA), 00 (OPN) |
| 5 | OPNA: 47h after 40h = 7Fh on 46h/47h | 08h | information (ymfm 00; M88 7F, the last byte written to 46h/47h) |
| 6 | OPNA: 47h after the address 41h alone | 09h | information (ymfm 00; M88 41) |
| 7 | OPNA: 45h with SSG 0Bh = 5Ah selected on 44h, after the address 40h on 46h | 0Ah | information (ymfm keeps one address latch for both halves: 00; M88 keeps two: 5A) |

The SSG registers are saved first and put back (the volumes first, register 7 last); tones and noise are off while
the patterns go in. Without an OPNA rows 5-7 are skipped. E9FEh counts the runs. E9FFh is AAh when a run has finished.

Checked (2026-12-12): all OK on FA and SR. Nothing to fix.

## 2D FDC 3: multi-track, Read Track, Scan (`fdc3.asm`, `fdc3d.asm`, menu page 2, key D)

Like page R, a program in the disk unit drives its uPD765 directly, at 5000h in the unit's RAM. It works on drive 2,
cylinder 37 (tracks 74 and 75 of `blank.d88`), and **formats both sides again on every run**: 3 sectors of 512 bytes a
side, filler 11h on side 0 and 22h on side 1. The expected bytes are the uPD765 data sheet's, and MAME's `upd765.cpp`
where the data sheet doesn't say. Reads show ST0 ST1 ST2, the bytes transferred (high, low), the bytes that differ from
the filler named (high, low), then C H R N.

| # | Check | Bytes (EA00h +) | Expected |
|---|---|---|---|
| 1 | Recalibrate, Sense Interrupt Status; Seek 37, the same | 00h-03h | 21 00 21 25 |
| 2 | Format side 0, then side 1: ST0 ST1 ST2 of each | 04h-09h | 01 00 00 05 00 00 |
| 3 | Read Data with MT from side 0 R 3, EOT 3, no TC: side 0 R 3, then side 1 R 1-3, end of cylinder (C+1, H 0, R 1; MAME leaves C) | 0Ah-14h | 45 80 00 08 00 02 00 26 00 01 02 (512 bytes not 22h) |
| 4 | The same with TC after 1024 bytes (side 0 R 3, side 1 R 1) | 15h-1Fh | 05 00 00 04 00 02 00 25 01 02 02 |
| 5 | Read Data without MT from side 0 R 3, EOT 3, no TC | 20h-2Ah | 41 80 00 02 00 00 00 26 00 01 02 (512 bytes of 11h) |
| 6 | Read Data in FM (MF 0) on the MFM track: missing address mark | 2Bh-2Dh | 41 01 00 (only ST1 bit 0 checked; MAME also sets ND) |
| 7 | Read Data of R 1 with N 1 (the ID has N 2): the ID doesn't match, no data | 2Eh-30h | 41 04 00 |
| 8 | Read Track from the index, R 1, EOT 3, TC after 512 bytes: ST0 ST1 ST2, the counts | 31h-37h | 01 00 00 02 00 00 00 |
| 9 | Read Track with R 5, which isn't on the track: read all the same, with ST1 no data | 38h-3Eh | 01 04 00 02 00 00 00 |
| 10 | Scan Equal on side 1, R 1, EOT 3, STP 1, the CPU giving 22h: a hit on sector 1 ends the command, SH | 3Fh-45h | 05 00 08 25 01 02 02 |
| 11 | Scan Equal with 33h: no sector matches, to EOT: an abnormal end, EN, SN | 46h-4Ch | 45 80 04 (C H R N not checked) |
| 12 | Version (10h): the uPD765A doesn't know it, so it answers like any invalid command | 4Dh | 80 |

EAFEh counts the runs. EAFFh is AAh when a run has finished. The page's code is on track 10; its tables, strings and
the disk unit's program are on a new track 11, which main loads to 0100h-0FFFh with track 10 (page O uses that RAM
too, but only as a work area). The assembler now stops when two parts are placed on the same address: track 10 had
run over into track 8's 2000h without a word.

**Found (2026-12-12):**
- Read Track (`fdu.cpp` `ReadDiag`) set ND for every sector but R 1, whatever the command asked for, so check 9 read
  01 00 00. It now compares the sector's whole ID (C H R N) with the command's, as the uPD765 and MAME do.
- Scan (`fdc.cpp`) didn't end on a sector that met the condition: it went on to EOT and ended with EN and SN, losing
  SH (check 10 read 05 80 04 26 01 01 02). SN was never set by a byte, only by the end at EOT, and that end had no
  abnormal-end bit in ST0 (check 11 read 05 80 04). Now a byte that differs clears SH, a byte that fails the condition
  sets SN, a sector without SN ends the command with a normal end, and the end at EOT is ST0 40h, EN, SN.

Checked (2026-12-12): all OK on FA and SR, and with FDD no-wait (two runs). Pages 1, K, R (with and without FDD
no-wait), N, O, V and 2A are unchanged (page N's row 3 is WRONG as in Release, with D88 rotation off).

## 2E FDC 4: errors and odd IDs (`fdc4.asm`, menu page 2, key E)

Page 2D's disk-unit program goes to 5000h first, and this page's own program, at 5300h, calls its routines. It works
on drive 2. On every run it **formats cylinder 38 side 0 again** (track 76 of the disk in drive 2): 4 sectors of 128
bytes (N 0), whose IDs say H 1, with filler 33h. Cylinder 40 is past the end of a 2D disk (cylinders 0-39), so nothing
is formatted there. The expected bytes are the uPD765 data sheet's, and MAME's `upd765.cpp` where the data sheet
doesn't say.

| # | Check | Bytes (EB00h +) | Expected |
|---|---|---|---|
| 1 | Recalibrate, Sense Interrupt Status; Seek 38, the same | 00h-03h | 21 00 21 26 |
| 2 | Format side 0: N 0, 4 sectors, H 1 in the IDs | 04h-06h | 01 00 00 |
| 3 | Read Data of H 1 R 1, N 0, DTL 40h, EOT 1, no TC: with N 0, DTL is the length (MAME sends all 128 bytes) | 07h-11h | 41 80 00 00 40 00 00 27 01 01 00 |
| 4 | Read Data of H 0 R 1 on the same side: the IDs say H 1, so no data | 12h-14h | 41 04 00 |
| 5 | Read ID on side 0 | 15h-1Bh | 01 00 00 26 01 -- 00 |
| 6 | Seek 40, Sense Interrupt Status, Read ID: no ID on the track | 1Ch-20h | 21 28 41 01 00 (only ST1's MA checked; MAME also sets ND) |
| 7 | Read Data on cylinder 40 | 21h-23h | 41 01 00 (MA) |
| 8 | Write Data on cylinder 40 | 24h-26h | 41 01 00 (MA) |
| 9 | Write Data of H 1 R 2 (N 0, DTL 40h), TC after 64 bytes | 2Ah-30h | 01 00 00 27 01 01 00 |
| 10 | Read Data of R 2, TC after 64 bytes: ST0 ST1 ST2, the counts (the bytes not 44h) | 31h-37h | 01 00 00 00 40 00 00 |
| 11 | Sense Drive Status of drive 2 | 29h | information (M88: 29h, 69h write-protected) |
| 12 | Drive 3, which the disk unit has no connector for: Recalibrate, Sense Interrupt Status, Sense Drive Status | 38h-3Ah | information (M88: 6A 00 82; MAME's uPD765 with no drive gives 6A 00 too) |

With a write-protected disk in drive 2 (ST3 bit 6), checks 2, 8 and 9 expect NW (41 02 00): the format and the writes
fail before anything else. Checks 3-5 and 10 read the track as it was, so they are information. EBFEh counts the
runs. EBFFh is AAh when a run has finished. All of the page is on track 11. Page 2D's display and its loading into the
disk unit are now routines (`f3show`, `f3load`, `f3send`, `f3exec`) that later FDC pages can use.

Checked (2026-12-12): all OK on FA and SR, on FA with FDD no-wait, and on FA with a write-protected blank disk.
Nothing to fix. Page 2D is unchanged.

## 2F FDC 5: overrun (`fdc5.asm`, menu page 2, key F)

In non-DMA mode, the CPU must take (or give) each byte before the next one has passed under the head: 32 us a byte in
2D MFM. If it doesn't, the uPD765 ends the command with OR (ST1 bit 4). The data sheet says: "If the FDC is not
serviced by the main-system during data transfers, within a certain time interval, this flag is set". Pages 2D's and 2E's
disk-unit programs go to 5000h and 5300h first, and this page's own, at 5600h, calls their routines. On every run it
**formats cylinder 39 side 0 again** (track 78 of the disk in drive 2): 4 sectors of 256 bytes, filler
66h. Its byte loop takes 79 cycles (about 20 us at 4 MHz), well inside a byte's time, and it goes straight from
the first byte's request to reading it. A stall starts once the first byte is due, as the sector can be most of a turn
away (with D88 rotation on, or on a real drive). Reads show ST0 ST1 ST2, the
bytes (high, low), C H R N, and the polls that found no byte ready after the first byte (high, low).

| # | Check | Bytes (EC00h +) | Expected |
|---|---|---|---|
| 1 | Recalibrate, Sense Interrupt Status; Seek 39, the same | 00h-03h | 21 00 21 27 |
| 2 | Format side 0 | 04h-06h | 01 00 00 |
| 3 | Read Data R 1, EOT 4, TC after 256 bytes, no stall; the polls are information (one byte every 32 us gives about one a byte) | 07h-11h | 01 00 00 01 00 27 00 02 01 |
| 4 | Read Data R 1, a 2 ms stall once the first byte is due | 12h-1Ch | 41 10 00 (OR; the rest is information) |
| 5 | Read Data R 1, a 2 ms stall after 16 bytes | 1Dh-27h | 41 10 00 (OR) |
| 6 | Write Data R 2, a 2 ms stall once the first byte is due | 28h-32h | 41 10 00 (OR) |
| 7 | Read Data R 2 back, TC after 256 | 33h-3Dh | information: what the stalled write left |

ECFEh counts the runs. ECFFh is AAh when a run has finished. All of the page is on track 11. The assembler now ends a
line at the first `;` outside a string or a character, so a quote in a comment is fine.

**Found (2026-12-12):** M88 had no overrun ("LOST ERROR" was a TODO in `fdc.cpp`): checks 4, 5 and 6 ended normally
(01 00 00). Its byte rate was right: check 3 counted 275 polls for 256 bytes, about one a byte.

**Fixed (`fdc.cpp`, on by default, with an option):** with FDD wait on, the data bytes of Read Data, Write
Data, Scan and Read Diagnostic come at a steady rate, the sector's transfer time over its bytes, kept in 1/16 ticks.
A byte the CPU hasn't taken (or given) when the next is due ends the command with OR (ST0 40h, ST1 10h). One late byte
is let through: M88 times bytes in whole 10 us ticks (3 or 4 for a 2D byte), and a halted disk CPU wakes only at the
next slice, so DISK.ROM's EI/HALT read loop is sometimes a tick late; with no allowance the test disk didn't boot. A
CPU that has really stopped still overruns within two bytes. With overrun on, a sector's data also comes no sooner than
44 byte times (gap 2, sync and the data mark: 1.4 ms in 2D) after its ID, as with D88 rotation: without rotation M88
gave the first byte 30 us after the command, and a CPU that sets up after the command (as this page's first version
did, and as a real machine allows) could overrun. Page 2F now copies its parameters before sending the command. The four copies of the byte timing became one routine,
`ByteTimer`. Options -> CPU -> "オーバーラン" (overrun) (`Flag2` bit 21 turns it off) gives M88's old way, where a byte waits for
the CPU. With FDD no-wait the bytes wait for the CPU as before, so there is never an overrun.

Checked (2026-12-12): all OK on FA and SR, with D88 rotation on and off. With FDD no-wait or overrun off, checks 4-6
are WRONG, as expected. Pages 1, K, R, N, V, 2A, 2D and 2E unchanged; Black Onyx, Hydlide, Wizardry, Ys and Xanadu
boot to their titles, with no overrun logged outside page 2F.

## 2G Tape receive (`tape.asm`, menu page 2, key G)

The uPD8251 receiving from the tape: ports 20h (data) and 21h (status: bit 1 RxRDY, bit 3 PE, bit 4 OE, bit 5 FE), port
30h bits 4-5 = 01 (1200 baud) and bit 3 (the motor), port 40h bit 2 (the carrier). Mount `testtape.cmt` (mkdisk makes it)
at its start: an A5h marker, then 01h-FFh three times. M88 plays a `.cmt` at its real speed (Tape speed x1): 2 s of
space, 3 s of carrier, eight 00h bytes, the data, 8 bits and 2 stop bits a byte. Rewind the tape (or mount it again)
before running again. The 8251 is set up for 8 bits, 1 stop bit, x16 (4Eh), then RxE with an error reset (14h).

| # | Check | Bytes (ED00h +) | Expected |
|---|---|---|---|
| 1 | The carrier before the motor, once seen, and the frames until it came (high, low) | 00h-03h | 00 04 (the frames are information) |
| 2 | The 00h bytes before the data (information), the marker, the next 16 bytes out of order, their errors, the carrier during the data (information) | 04h-08h | A5 00 00 |
| 3 | Bytes read in 60 frames (high, low), 00 if 115-117 (11 bit times a byte; 60 frames are 1.062 s), out of order, errors | 09h-0Dh | 00 00 00 |
| 4 | Not read for 4 frames: the status (RxRDY and OE), the bytes passed (information), the status after the byte is read (OE stays), the next byte not the one after it (the newest byte is kept) | 0Eh-11h | 12 10 00 |
| 5 | The errors after an error reset (command 14h) | 12h | 00 |
| 6 | RxE off for 3 frames: RxRDY; RxE on again: a byte within 3 frames (FFh: none) | 13h-14h | 00 00 |
| 7 | Mode 7Eh (8 bits, even parity): the tape's first stop bit is read as the parity bit, so PE comes with an even number of ones. 8 bytes: PE seen (information, a bit a byte), PE not as expected, out of order, FE | 15h-18h | 00 00 00 |
| 8 | The RXRDY interrupt (level 0, E6h bit 2), the handler reads the byte: interrupts in 60 frames (high, low), 00 if 115-117, out of order | 19h-1Ch | 00 00 |
| 9 | Waits for a byte that timed out | 1Dh | 00 |

EDFEh counts the runs. EDFFh is AAh when a run has finished. The page is on a new track 12, which the program loads to
7000h-7FFFh with tracks 10 and 11 (page G's loop area: page G only uses it while it runs). FE can't be checked with a
`.cmt`: M88 gives its bytes with all-ones stop bits, so only a tape of waveforms could put a 0 where a stop bit is read.

Checked (2026-12-13): all OK on FA, SR and FA at 8 MHz; no M88 change. The carrier reads 0 during the data in M88 (it
is on only in the tape's carrier sections); a real interface's carrier detector may differ, so that is information.

## 2H Tape record and play back (`rec.asm`, menu page 2, key H)

Mount `blank.t88` (mkdisk makes it: the T88 header, a version tag and END) and turn Tape -> Record on, then press R.
The page records four sections through the 8251 with the motor on and the carrier out (port 30h bit 2 = 0), with 20
frames of carrier before and between them; M88 writes them to the T88 file when the motor stops. Then rewind the tape
(or mount it again) and press P: the page plays it back with the same modes and checks each section.

| Section | Port 30h, mode | Bytes |
|---|---|---|
| A | 1200 baud, CEh (8 bits, 2 stop) | 32: 01h-20h |
| B | 1200 baud, 4Eh (8 bits, 1 stop) | 32: 21h-40h |
| C | 1200 baud, BAh (7 bits, even parity, 1.5 stop) | 32: 41h-60h |
| D | 600 baud, CEh | 16: 61h-70h |

| # | Check | Bytes (EE00h +) | Expected |
|---|---|---|---|
| | Sections recorded | 00h | 04 |
| A-D | The bytes received, out of order, errors (status bits 3-5), the frames from the first byte to the last (information), 00 if those are within 2 of the bytes' time on the tape (A 16, B 15, C 15, D 16 frames) | 08h-1Bh, 5 a section | 20 00 00 -- 00 (D: 10 00 00 -- 00) |
| | Waits for a byte that timed out | 1Ch | 00 |

EEFDh is AAh once recorded, EEFEh counts the play-backs, EEFFh is AAh once played back. The page is on track 12 after
page 2G and uses its routines.

Checked (2026-12-13): all OK on FA, SR and FA at 8 MHz; no M88 change. The T88 M88 wrote (read through the API's
`/tape/image`): MARK 0.35 s, DATA 32 bytes type 01CC, MARK, DATA type 014C, MARK, DATA type 01B8, MARK, DATA 16 bytes
type 00CC, MARK, then the 2 s SPACE M88 adds when recording stops. The 8251's x64 modes aren't in the page: a T88 has
only the 600 and 1200 baud rates, so a 300 baud section can't be written as one.

## Files

`testdisk.asm` (the IPL, the menu and the shared routines; it includes the pages), `disk.asm`, `sound.asm`,
`timing.asm`, `keyboard.asm`, `screen.asm`, `memory.asm`, `calendar.asm`, `kanji.asm`, `modes.asm` and `menu.asm` (loaded from track 2), `intr.asm`, `joy.asm`, `cpu.asm` with `cpuexp.asm` (track 3), `pal.asm`, `gmode.asm`, `text.asm` and `vrtc.asm` (track 4), `tinst.asm`, `adpmem.asm`, `dmac.asm` and `timers.asm` (track 5), `kfdc.asm`, `usart.asm`, `adplay.asm` and `dtime.asm` (track 6), `cpu2.asm` with `cpu2exp.asm`, `opnirq.asm` and `mem2.asm` (track 7), `rfdc.asm`, `lsio.asm` and `tcal.asm` (track 8), `sbii.asm`, `fseek.asm`, `galu.asm` and `xwait.asm` (track 9, nearly full), `yint.asm`, `zreg.asm`, `sio2.asm`, `obusy.asm`, `rback.asm` and `fdc3.asm` (track 10), `fdc3d.asm`, `fdc4.asm` and `fdc5.asm` (track 11), `tape.asm` and `rec.asm` (track 12, loaded to 7000h-7FFFh with tracks 10 and 11),
`z80asm.py` (a small two-pass Z80 assembler, with `include` and `phase`; a label defined twice is an error), `mkdisk.py` (assembles and builds the D88 images; N88
directory and FAT like M88's own format).
