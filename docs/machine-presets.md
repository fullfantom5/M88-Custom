# Machine presets: spec table and design note

Status: implemented 2026-12-07 (Control -> Machine; see section 7 for where the implementation
differs from this note). Spec table verified.

The idea: a **Machine** dropdown that picks a PC-8801 model and sets M88's options to match it, so the
emulator gets closer to the machine the user wants. A **Custom** entry keeps the user's own settings
and is never lost by picking a model. The BIOS window lets each model have its own ROM set.

M88's core is one late PC-8801 (FA/MA generation, with options). A preset can switch features off
or on and load a model's ROMs; it can't add hardware quirks M88 doesn't model. The UI says
"closer to", not "exact".

## 1. Spec table

Verified 2026-12-07, primary sources first:
- NEC manuals and catalogues on archive.org: the mkIIMR User's Guide (1986), the mkIIMR/FR sales
  guide, the FH User's Guide, the FA/MA Programmer's Guide and the PC-8800 application catalogue
  (1991).
- Secondary: ohta's mode and BASIC tables (kiwi-us.com/~ohta/pc88), AKIBA PC Hotline's
  "歴代PC-8801" columns, MAME's `pc8801.cpp` and Japanese Wikipedia "PC-8800シリーズ".

| Model | Year | CPU clock | BASIC modes | Ext. RAM | Built-in sound | Drives | Kanji ROM | Dict. ROM | Palette | Notes |
|---|---|---|---|---|---|---|---|---|---|---|
| PC-8801 | 1981 | 4 MHz | N, V1 | none (board option) | beep | external | option (level 1) | no | digital 8 colours | cassette |
| mkII | 1983 | 4 MHz | N, V1 | none | beep (CMD SING) | 0-2 × 2D | level 1 | no | digital | |
| mkII SR / TR | 1985 | 4 MHz | N, V1S, V1H, V2 (N/N88, V1/V2 and S/H switches) | none | OPN (YM2203) | 0-2 × 2D | level 1 | no | analog 512 | TR = SR + 300 bps modem |
| mkII FR | 1985 | 4 MHz | V1S, V1H, V2; N only by `NEW ON 1` from V1S | none | OPN | 0-2 × 2D | level 1 | no | analog | N switch removed |
| mkII MR | 1985 | 4 MHz | V1S, V1H, V2; N only by `NEW ON 1` from V1S | 128 KB | OPN | 2 × 2HD | level 1+2 | no | analog | no cassette |
| FH | 1986 | 8 / 4 MHz | V1S, V1H, V2; N by N80+reset from V1S | none | OPN; SB II slot | 0-2 × 2D | level 1+2 | no | analog | |
| MH | 1986 | 8 / 4 MHz | as FH | 128 KB | OPN; SB II slot | 2 × 2HD | level 1+2 | no | analog | no cassette |
| FA | 1987 | 8 / 4 MHz | as FH | none | **OPNA** (YM2608, SB II equivalent) | 2 × 2D | level 1+2 | no | analog | memory wait OFF (setup) |
| MA | 1987 | 8 / 4 MHz | as FH | 128 KB | **OPNA** | 2 × 2HD | level 1+2 | **512 KB** | analog | memory wait OFF (setup) |
| FE | 1988 | 8 / 4 MHz | as FH | none | OPN; internal slot for SB II only | 2 × 2D | level 1+2 | no | analog | budget FH, TV out, no other slots, no mode switch |
| MA2 | 1988 | 8 / 4 MHz | as FH | 128 KB | **OPNA** | 2 × 2HD | level 1+2 | yes (70,000 words) | analog | no mode switch |
| FE2 | 1989-11 | 8 / 4 MHz, **8 MHz H** | V1S, V1H, V2; N by N80+reset from any mode | none | OPN; internal slot for SB II | 2 × 2D | level 1+2 | no | analog | announced with MC on 1989-10-13 |
| MC | 1989-11 | 8 / 4 MHz, **8 MHz H** | as FE2 | 128 KB | **OPNA** | 2 × 2HD | level 1+2 | yes | analog | CD-ROM standard on model 2, optional on model 1 (PC-8801-30) |

- **V1H** exists on every model that has V2.
- **N mode.** For M88 it's simply `BASICMode` N80, so every model gets it. The table only notes
  how the real machine reached it.
- **8 MHz H** (no memory wait) is standard only on the FE2 and MC. The FA/MA setup option
  "memory wait OFF" removes the same one-cycle wait on memory reads, very likely the same mechanism
  (medium confidence).
- **No PC-8801 has the PC-8001 modes** (N80 V2, N80SR). M88's N80/N80V2 modes emulate the
  PC-8001mkII/mkIISR, so no preset uses them.
- **Still unresolved** (none of them changes a preset value):
  - whether the FE and MA2 keep the FA/MA wait-off setup option;
  - the part number of the FE/FE2's Sound Board II;
  - whether FA/MA wait-off and 8 MHz H have the same timing.
- All models after the original support a 15 kHz or 24 kHz monitor. That stays the user's choice,
  since it follows the monitor, not the model.

## 2. What a preset sets

Each preset is a set of existing M88 settings plus a ROM folder:

| M88 setting | Values a preset uses |
|---|---|
| `BASICMode` | N80 (00h), N88V1 (20h), N88V1H (21h), N88V2 (31h), N88V2CD (71h, MC) |
| `CPUClock` | 4 MHz for models up to MR; 8 MHz for FH and later (the user can still switch with Shift+wheel) |
| `CPUWait` | not set by a preset (8 MHz H, standard on FE2/MC and optional on FA/MA, stays the user's choice) |
| `OpnType44h` | None (PC-8801, mkII), OPN (SR to FH/MH, FE), OPNA (FA/MA and later) |
| `OpnTypeA8h` | not set by a preset: a Sound Board II is an add-on board, so it stays the user's choice |
| `ERAMBanks` | 0, or 4 (128 KB) for the M models |
| `PaletteMode` | digital for the PC-8801 and mkII, analogue from the SR |
| `DipSwitch` | not set by a preset (M88 takes the mode and clock from `BASICMode` and `CPUClock`) |
| ROM folder | `bios\<model>\` (section 4) |

The settings a preset leaves alone: display (15/24 kHz, scaling, shader), sound output, volumes,
keys, joypad, drive sound and all of M88-Custom's own options. Picking a model never touches them.

The SR and TR differ only in the TR's modem, which M88 doesn't model, but they have their own
entries because their ROMs differ: the TR has the FR's BASIC (N 1.5, V1 1.5, V2 2.1; ohta's table),
the SR the older one. The list:
PC-8801, mkII, mkII SR, mkII TR, mkII FR, mkII MR, FH, MH, FA, MA, FE, MA2, FE2, MC, then Custom.

## 3. Custom, and not losing it

- **Custom is its own saved set.** The INI keeps a `[Custom]` section with every setting a preset
  touches, plus its ROM folder. Picking a model never writes to it.
- **Switching back.** Picking Custom restores that set, so a model picked by accident costs nothing.
- **Changing a setting while a model is selected.** The selection becomes Custom, starting from the
  model's values plus the change. The earlier Custom set would be replaced, so M88 asks first:
  "Replace your Custom settings with these?" Yes makes it Custom. No keeps the old Custom and leaves
  the change out.
- **First run.** The current settings become Custom, so nobody's setup changes when the feature
  arrives.
- The title or status bar can show the selected machine, for example "PC-8801MA" or "Custom".

## 4. The BIOS window and per-model ROMs

- **ROM folders:** `bios\MA\`, `bios\FH\` and so on, one per model, named in the INI as
  `ModelBios_<id>` if the user keeps them elsewhere. A model with no folder of its own uses the
  shared `bios\` folder (today's behaviour).
- **The BIOS window gets a model selector.** It shows the ROM list for the selected model, as it
  does now: OK, Missing, or Too small, plus "from shared bios" where a file comes from the fallback.
  It also gets a short list of all models with a status each: complete, incomplete, or uses the
  shared ROMs.
- **The models that need something special:**
  - MA, MA2 and MC: `JISYO.ROM`.
  - MR, and FH and every model after it: `KANJI2.ROM`.
  - MC: `CDBIOS.ROM`.
  - The original PC-8801 and mkII: their own N88 V1 BASIC.
- **The dropdown marks incomplete models,** for example "FA/MA (missing: JISYO, KANJI2)". Picking
  one still works; M88 warns which ROMs are missing, as it does at startup today.

## 5. Switching models while M88 runs

M88 opens the ROMs by name from the current folder, only at startup (`Memory::LoadROM`,
`SubSystem::LoadROM`, `CRTC::LoadFontFile`, the kanji ROMs in `PC88::Init`). Picking a model needs
either:

1. **Reload and reset (preferred).** Switch to the model's folder, run those four loaders again,
   apply the settings, then reset the machine. The disks stay in their drives.
2. **Restart.** If a loader turns out not to be safe to run twice, save the selection and restart
   M88 with the same disks.

The first step of the implementation is to check which one works. A model change always means a
reset, and M88 says so before it applies.

## 6. Open questions

1. **Where the dropdown goes.** The proposal: **Control -> Machine** (a submenu with the models,
   ticked), plus the same list at the top of Tools -> Configure's CPU page.
2. **Remembering a model per disk image**, once the software database exists (later).

## 7. As implemented (2026-12-07)

- **Menu:** Control -> Machine, the 13 models, a separator, then Custom. The selection is ticked;
  a model whose ROMs aren't all there shows them, for example "PC-8801MA (missing: JISYO)".
  Picking one asks (the machine is power-cycled), then switches.
- **Configure dialog:** the CPU page has the same list (機種) at the bottom. A model picked there
  is switched to on OK or Apply, after the same question; the dialog's other changes apply as
  well, under the model's settings. Cancelled, the other changes still apply.
- **What a preset sets:** `BASICMode` and `CPUClock` (the model's defaults when it is picked),
  the sound chip at 44h, the palette and `ERAMBank` (section 2). `CPUWait`, `DipSwitch` and the
  board at A8h stay the user's.
- **Staying on a model:** a BASIC mode or clock the model has (V1S, V1H, V2 and N on the SR and
  later, 4 MHz on an FH) doesn't leave it. Anything else asks "Replace your Custom settings with
  these, and switch to Custom?" Yes keeps the model's ROM folder for Custom; No undoes the change
  (`WinUI::MachineGuard`, called from `ApplyConfig`, `Reset` and `PowerCycle`).
- **INI:** `Machine=<id>` or `custom` in `[M88p2 for Windows]`; the Custom set in `[Custom]`
  (`BASICMode`, `CPUClock`, `OPN44` 0 none / 1 OPN / 2 OPNA, `DigitalPalette`, `ERAMBank`,
  `ROMFolder`). The first start writes `[Custom]` from the current settings and selects Custom.
- **ROM folders:** `<shared bios folder>\<id>\`, used once it holds a `.rom` file. Each file
  falls back to the shared folder on its own (`ROMDir`). A model folder with its own `N88.rom`,
  `DISK.ROM` or `KANJI1.ROM` uses it over a shared `PC88.ROM` or `FONT.ROM`. There's no
  `ModelBios_<id>` INI override. The first start creates an empty folder for every model
  (`MachineFolders=1` in M88.ini, so a folder the user deletes isn't made again); an empty folder
  changes nothing.
- **Switching** reloads the ROMs in place and power-cycles (`PC88::ReloadROMs`, section 5,
  option 1); no restart is needed.
- **BIOS window:** a "Machines" list under the ROM list: each model's folder (its own or shared)
  and the ROMs it still lacks. The window has no model selector.
- **API:** `GET/POST /machine` (docs/api.md).
- **Marked by their ROMs (2026-12-11).** Each entry is judged by what M88 would read for it (its folder,
  file by file, then the shared folder; `Machine::GetROMStatus`): greyed with "(no ROMs)" when M88 can't
  power on with them (no N88-BASIC or no text font, as `BiosDialog::CheckRequired`); "(BASIC of TR, FR)"
  when N88.rom is another model's dump by the ROM table (an empty folder borrowing the shared ROMs),
  "(unknown BASIC)" when the table doesn't know it; then "missing: ..." as before. Custom names the ROMs it
  uses: "(ROMs: FH)" or "(ROMs: shared; BASIC of ...)", greyed the same way. The Configure dialog's list
  shows the same notes and won't take a preset that can't start. **Find BIOS Files...** is at the bottom of
  the menu. Hashes are cached by file size and time.
- **Status bar:** the selected machine's name (or "Custom") in its own part, left of the
  fps and MHz part. In full screen, the status at the right of the menu bar and the overlay in
  the bottom-right corner show the machine and the fps and MHz too, then CAPS and KANA, left of the
  lamps.
