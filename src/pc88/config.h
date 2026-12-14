// ---------------------------------------------------------------------------
//  M88 - PC-8801 emulator
//	Copyright (C) cisc 1998, 1999.
// ---------------------------------------------------------------------------
//	$Id: config.h,v 1.23 2003/09/28 14:35:35 cisc Exp $

#pragma once

#include "types.h"

// ---------------------------------------------------------------------------

namespace PC8801
{

class Config
{
public:
	enum BASICMode
	{
		// bit0 H/L
		// bit1 N/N80 (bit5=0)
		// bit4 V1/V2
		// bit5 N/N88
		// bit6 CDROM 有効
		N80 = 0x00, N802 = 0x02, N80V2 = 0x12,
		N88V1 = 0x20, N88V1H = 0x21, N88V2 = 0x31, 
		N88V2CD = 0x71,
	};
	enum KeyType
	{
		AT106=0, PC98=1, AT101=2
	};
	enum CPUType
	{
		ms11 = 0, ms21, msauto,
	};

	enum Flags
	{
		subcpucontrol	= 1 <<  0,	// Sub CPU の駆動を制御する
		savedirectory	= 1 <<  1,	// 起動時に前回終了時のディレクトリに移動 (m88-custom: unused, the option is gone)
		fullspeed		= 1 <<  2,	// 全力動作
		enablepad		= 1 <<  3,	// パッド有効
		enableopna		= 1 <<  4,	// OPNA モード (44h)
		watchregister	= 1 <<  5,	// レジスタ表示
		askbeforereset	= 1 <<  6,	// 終了・リセット時に確認
		enablepcg		= 1 <<  7,	// PCG 系のフォント書き換えを有効
		fv15k			= 1 <<  8,	// 15KHz モニターモード
		cpuburst        = 1 <<  9,	// ノーウェイト
		suppressmenu	= 1 << 10,	// ALT を GRPH に
		cpuclockmode	= 1 << 11,	// クロック単位で切り替え
		usearrowfor10	= 1 << 12,	// 方向キーをテンキーに
		swappadbuttons	= 1 << 13,	// パッドのボタンを入れ替え
		disablesing		= 1 << 14,	// CMD SING 無効
		digitalpalette	= 1 << 15,	// ディジタルパレットモード
		useqpc			= 1 << 16,	// QueryPerformanceCounter つかう (m88-custom: unused; the bit stays reserved)
		force480		= 1 << 17,	// 全画面を常に 640x480 で
		opnona8			= 1 << 18,	// OPN (a8h)
		opnaona8		= 1 << 19,	// OPNA (a8h)
		drawprioritylow	= 1 << 20,	// 描画の優先度を落とす
		disablef12reset = 1 << 21,  // F12 を RESET として使用しない(COPY キーになる)
		fullline		= 1 << 22,  // 偶数ライン表示
		showstatusbar	= 1 << 23,	// ステータスバー表示
		showfdcstatus	= 1 << 24,	// FDC のステータスを表示
		enablewait		= 1 << 25,	// Wait をつける
		enablemouse		= 1 << 26,	// Mouse を使用
		mousejoymode	= 1 << 27,	// Mouse をジョイスティックモードで使用
		specialpalette	= 1 << 28,	// デバックパレットモード
		mixsoundalways	= 1 << 29,	// 処理が重い時も音の合成を続ける
		precisemixing	= 1 << 30,	// 高精度な合成を行う
	};
	enum Flag2
	{
		disableopn44	= 1 <<  0,	// OPN(44h) を無効化 (V2 モード時は OPN)
		usewaveoutdrv	= 1 <<	1,	// PCM の再生に waveOut を使用する
		mask0			= 1 <<  2,	// 選択表示モード
		mask1			= 1 <<  3,
		mask2			= 1 <<  4,
		genscrnshotname = 1 <<  5,	// スクリーンショットファイル名を自動生成
		usefmclock		= 1 <<  6,	// FM 音源の合成に本来のクロックを使用
		compresssnapshot= 1 <<  7,  // スナップショットを圧縮する
		synctovsync		= 1 <<  8,	// 全画面モード時 vsync と同期する (m88-custom: unused; the bit stays reserved)
		showplacesbar	= 1 <<  9,	// ファイルダイアログで PLACESBAR を表示する (m88-custom: unused; the bit stays reserved)
		lpfenable		= 1 << 10,	// LPF を使ってみる (m88-custom: unused, nothing filtered with it; the bit stays reserved)
		fddnowait		= 1 << 11,	// FDD ノーウェイト
		usedsnotify		= 1 << 12,
		saveposition	= 1 << 13,	// 起動時に前回終了時のウインドウ位置を復元
		stretchx2		= 1 << 14,	// 画面2倍拡大
		appshortcut		= 1 << 15,
		disableintskip	= 1 << 16,
		savedebugperdisk = 1 << 17,	// デバッガ: ブレークポイント・ウォッチをディスクイメージごとに保存する (M88am から)	// デバッガ: ステップ実行中に割り込みを飛ばさない (M88am から)	// M88 のショートカット (全画面など) に Alt でなくアプリケーションキーを使う
		m88waits		= 1 << 20,	// m88-custom: M88's (and M88 kai's) memory wait table in V2 mode, not the FH measurements (INI Flag2)
		fddrotation		= 1 << 19,	// m88-custom: D88 sectors come round as the disk turns (with FDD wait; INI Flag2)
		fdcnooverrun	= 1 << 21,	// m88-custom: no FDC overrun (OR) when the CPU misses a byte (INI Flag2)
		noshuttersound	= 1 << 22,	// m88-custom: no sound for a screenshot (Tools -> Screenshot; INI Flag2)
		soundlegacy		= 1 << 18,	// m88-custom: M88's sound buffering, where the chips may drift from the CPU (INI Flag2)
	};

	int flags;
	int flag2;
	int clock;
	int cpu4hz, cpu8hz;		// m88-custom: exact Hz for the 4 / 8 MHz clock (INI CPU4MHz / CPU8MHz, as in M88 kai)
	int fddwaitratio;		// m88-custom: disk speed in percent, 1-1000 (INI FDDWait, M88 kai)
	int fdcdelay;			// m88-custom: drive "not ready" for 500 ms after a disk swap (INI FDCDelay, M88 kai ENHANCED bit 3)
	int menupause;			// m88-custom: 1 = emulation stops while a menu or dialog is open (INI MenuPause, M88 kai ENHANCED bit 11)
	int burstsleep;			// m88-custom: 1 = in Burst mode, sleep 10 ms after each 10 ms pass (INI BurstSleep, M88 kai ENHANCED bit 1)
	int fullspeedsleep;		// m88-custom: 1 = in full speed, sleep 1 ms after each 5 ms slice (INI FullSpeedSleep, M88 kai ENHANCED bit 2)
	int clockdetail;		// m88-custom: 1 = show the effective clock to the Hz, "%.6f MHz" (INI ClockDetail, M88 kai ENHANCED bit 5)
	int debugmenu;			// m88-custom: 1 = the Debug menu is on the menu bar (INI DebugMenu, Configure -> その他)
	int fddsoundtype;		// m88-custom: drive sound, 0 = M88gn step clicks, 1 = M88 kai WAVs (INI DiskSoundType)
	int brightness;			// m88-custom: screen brightness, 0-100% (INI Brightness, M88 kai)
	int interlacebright;	// m88-custom: brightness of the empty lines of the 200-line picture, 0-255 (INI InterlaceBrightness, M88 kai)
	// m88-custom: convenience settings from M88 kai
	int f11type;			// F11: 0/1 STOP, 2 pause, 3 full speed, 4 CPU burst (INI F11Type)
	int f12type;			// F12 when it isn't Reset (disablef12reset): 2 mouse, 3 keypad =, 4 CapsLock, 6 keypad ',', others COPY (INI F12Type)
	int autoreset;			// 1: reset after a disk image is dropped on the window without Shift/Ctrl (INI AutoReset)
	int resume;				// 1: save the machine to M88.sav on exit and restore it at the next start (INI Resume)
	int checkoverwritess;	// 1: ask before a snapshot overwrites an existing file (INI CheckOverwriteSnapshot)
	int checkloadss;		// 1: ask before loading a snapshot from the menu (INI CheckBeforeLoadSnapshot)
	int volbeep;			// beep volume (dB, -40 or below is silent; INI VolumeBEEP, 100 = 0 dB)
	int volcd;				// m88-custom: CD audio volume, cdif.m88 (dB, -40 or below is silent; INI VolumeCD, 100 = 0 dB)
	int beeptype;			// 1: a plain square-wave beep without smoothing (INI BeepType)
	int hidecursorms;		// ms before a still cursor is hidden over the picture; -1 never, 0 always (INI HideCursorDelayTime)
	int hidecursorwin;		// 1: hide it in a window too, not only in full screen (INI HideCursorWindow)
	int topmost;			// 1: the window stays on top of other windows (INI WindowForeground)
	int noscreensaver;		// 1: no screen saver or display sleep while M88 runs (INI DisableScreenSaver, M88 kai)
	int xrollkey;			// 0: the PC's Page Up / Page Down are swapped on their way to ROLL UP / ROLL DOWN; 1: as M88 (INI XRollKey, M88 kai)
	int joystick;			// the winmm joystick for the joypad: -1 none, 0-15, 16 the first one found (INI Joystick, M88 kai)
	int apptype;			// the Apps key alone: 0 nothing, 1 switches 4/8 MHz, 2 switches 100%/400% speed; Shift+Apps the other (INI APPType, M88 kai)
	int maximizefull;		// 1: the window's maximize button (and Win+Up, a title double-click) goes to full screen (INI MaximizeButton, M88 kai)
	int gameautoapply;		// m88-custom: 1: at a reset with a new disk in drive 1, the BASIC mode and clock gamedb.json gives are set (Extra -> Game settings on load, INI GameInfoAutoApply)
	int locksize;			// m88-custom: 1: the window's size is locked; its edges don't resize it (Screen -> Window scale -> Lock size, INI WindowSizeLock)
	int snapwindows;		// m88-custom: floating windows snap to each other, the main window and the screen's edges (INI SnapWindows)
	int snapfollow;		// m88-custom: the windows snapped to the main window move with it (INI SnapFollow)
	int snapgap;		// m88-custom: the space between windows snapped side by side, 96-DPI pixels (INI SnapGap, 0-32)
	int swapdrivemenu;		// 1: Drive 2 comes before Drive 1 in the Disk menu (INI SwapDriveMenu only, M88 kai)
	int language;			// m88-custom: UI language, 0 auto (Windows), 1 English, 2 Japanese (INI Language)
	int takedisk;			// m88-custom: 1: a disk put in one drive is taken out of the other drive if it's there (INI TakeFromOtherDrive)
	int fullwindow;			// full screen scaling: 0/1 as large as fits, 2 in 0.5x steps, 3 in whole steps (INI FullWindow, M88 kai)
	int romaji;				// 1: Romaji input, letters typed as romaji become kana keys (INI Romaji, M88 kai)
	int romajidelay;		// frames each of its keys is held past the first, 1-10 (INI RomajiOutputDelayTime, read only)
	int changekey;			// 1: keys go through keycode.cfg, when M88's folder has one (INI ChangeKey, M88 kai)
	int xinput;				// the XInput controller, tried first: -1 none, 0-3, 16 the first one found (INI XInput, M88 kai)
	// m88-custom: the PC-8801 mouse (M88 kai)
	int mouseoptype;		// 0: Alt doesn't free the cursor, 1: Alt frees it until a click on the picture (INI MouseOperationType)
	int mousescale;			// movement per 256 mouse counts, 1-512 (INI MouseSensibility2, default 128)
	int mousefree;			// 1: the Windows cursor stays free; its movement over the picture moves the PC-8801 mouse (INI MouseFreeCursor, M88 kai ENHANCED bit 6)
	// m88-custom: librashader presets (RetroArch .slangp, Direct3D 11 only). shaderlist holds up to shadermax
	// paths (unused entries are all zero); shadersel is 0 for none or 1..shadermax (INI ShaderSelect, ShaderPreset1..16)
	enum { shadermax = 16, shaderpathlen = 260 };
	int shadersel;
	int shaderraster;		// 1: give a 200-line picture to the shader as the 640x400 raster, with its empty lines (INI ShaderRaster400)
	char shaderlist[shadermax][shaderpathlen];
	const char* ShaderPreset() const { return (shadersel > 0 && shadersel <= shadermax) ? shaderlist[shadersel - 1] : ""; }
	int speed;
	int refreshtiming;
	int mainsubratio;
	int sound;
	int erambanks;
	int keytype;
	int volmaster;			// 全体の音量 (dB。-40 以下で消音)
	int volfm, volssg, voladpcm, volrhythm;
	int volbd, volsd, voltop, volhh, voltom, volrim;
	int dipsw;
	uint soundbuffer;
	uint mousesensibility;
	int cpumode;
	int romeolatency;
	int winposx;
	int winposy;
	int tapevolume;			// テープの再生音の音量 (0～100%)
	int softkbdx, softkbdy, softkbdw;	// ソフトウェアキーボードの窓の位置と幅 (幅 0 なら既定)
	int softkbdshow;		// ソフトウェアキーボードを表示する
	int softkbddpi;			// softkbdx/y/w を書いたときの画面の DPI (0: 1.1.0 までの値 = 96 DPI 換算)
	int tapewinx, tapewiny, tapewinw, tapewinh;	// テープの窓の位置と大きさ (物理ピクセル。幅 0 なら既定。M88gn)
	int tapewinshow;		// テープの窓を表示する (M88gn)
	int fddvolume;			// フロッピーのドライブの音 (シーク) の音量 (0～100%)
	int tapespeed;			// テープのロードの速さ (1: 実機どおり、2/4/8: 倍率)
	int screenrotate;		// 画面の回転 (0: なし 1: 右に 90° 2: 180° 3: 右に 270°。Direct3D 11 で描くときだけ)
	int screenscale;		// ウィンドウの表示の倍率 (1～4。0: 決めていない (画面の DPI から決める))
	int crtscan;			// CRT 風のフィルター: 走査線 (0: なし 1: 弱 2: 中 3: 強)
	int crtmask;			// CRT 風のフィルター: マスク (0: なし 1: アパーチャグリル 2: シャドウマスク 3: スロットマスク)
	int crtsharp;			// CRT 風のフィルター: 横のシャープさ (0: Sharp 1: Normal 2: Soft)
	int crtbright;			// CRT 風のフィルター: 明るさの補正 (0: Low 1: Normal 2: High)
	int crtdirect;			// CRT 風のフィルターを掛けずに出す (1: Direct。ほかの CRT の設定は残す)
	int fullhidemenu;		// 全画面でメニューバーを隠す (1: 隠す。メニューは右クリックで出す。M88gn)
	int winhidemenu;		// ウィンドウ表示でメニューバーを隠す (1: 隠す。M88gn)
	int crtpitch;			// CRT 風のフィルター: マスクの間隔 (0: Pixel 1: 0.25mm 2: 0.31mm 3: 0.39mm)
	int crtbreathexp;		// CRT 風のフィルター: 伸び縮みの基準 (0: 真っ白で本来の大きさ、暗いと縮む 1: 中間の明るさで本来の大きさ、暗いと縮み明るいと膨らむ)
	int crtbreath;			// CRT 風のフィルター: 画面全体の明るさで絵が伸び縮みする (0: Off 1: Weak 2: Normal 3: Strong)
	enum { disp_crt = 0, disp_direct = 1, disp_plasma = 2, disp_green = 3, disp_white = 4, disp_amber = 5, disp_digital = 6, disp_max = 6 };	// screendisplay の値
	int screendisplay;		// 画面の表示の型 (0: Analogue RGB CRT 1: Direct (フィルター無し) 2: Plasma (橙色の白黒のプラズマディスプレイ) 3: Green 4: White 5: Amber (白黒のブラウン管、蛍光体の色) 6: Digital RGB (8 色のブラウン管))
	int plasmalevels;		// プラズマディスプレイの階調 (0～3: 2・4・8・16)
	int crtvignette;		// CRT 風のフィルター: 周辺減光 (0: Off 1: Weak 2: Normal 3: Strong。四隅で 10%・25%・40% 暗い)
	int crtcornerblur;		// CRT 風のフィルター: 周辺のぼけ (0: Off 1: Weak 2: Normal 3: Strong。四隅でビームの点が 1.3・1.6・2 倍)
	int plasmabg;			// プラズマディスプレイの背景 (0: 黒 1: 黒も弱く光らせる。黒をいちばん弱い階調に当てるソフトの設定のつもり)
	int crtglow;			// CRT 風のフィルター: 明るい所の周りの丸いぼけ (0: Off 1: Weak 2: Normal 3: Strong)

	BASICMode basicmode;
	int machine;			// m88-custom: machine preset: a Machine::Get index, or -1 = Custom (WinUI sets it; the Configure dialog changes it)

	// 15kHz モードの判定を行う．
	// (条件: option 又は N80/SR モード時)
	bool IsFV15k() const { return (basicmode & 2) || (flags & fv15k); }
};

}

