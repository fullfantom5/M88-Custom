// ---------------------------------------------------------------------------
//  M88 - PC-8801 emulator
//	Copyright (C) cisc 1998, 1999.
// ---------------------------------------------------------------------------
//	User Interface for Win32
// ---------------------------------------------------------------------------
//	$Id: ui.h,v 1.33 2002/05/31 09:45:21 cisc Exp $

#pragma once

#include "types.h"
#include "wincore.h"
#include "WinDraw.h"
#include "WinKeyIF.h"
#include "88config.h"
#include "wincfg.h"
#include "newdisk.h"
#include "soundmon.h"
#include "memmon.h"
#include "codemon.h"
#include "basmon.h"
#include "regmon.h"
#include "loadmon.h"
#include "iomon.h"
#include "bpmon.h"
#include "watchmon.h"
#include "tracemon.h"
#include "mnemmon.h"
#include "statmon.h"
#include "infomon.h"
#include "sndmeter.h"
#include "memheat.h"
#include "diskbrowser.h"
#include "shortcuts.h"
#include "quickbtn.h"
#include "faqwin.h"
#include "volmixer.h"
#include "diskdrives.h"
#include "disppanel.h"
#include "gameinfo.h"
#include "dbgpanel.h"
#include "workspace.h"
#include "lapmon.h"
#include "labeledit.h"
#include "lblmon.h"
#include <vector>
#include "dockhost.h"
#include "sublogmon.h"
#include "videomon.h"
#include "dbgsettings.h"
#include "softkbd.h"
#include "tapewin.h"
#include "recwin.h"
#include "apiserver.h"
#include "machine.h"


class JsonWriter;

// ---------------------------------------------------------------------------

class WinUI
{
public:
	WinUI(HINSTANCE hinst);
	~WinUI();
	
	bool InitWindow(int nwinmode);
	int  Main(const char* cmdline);
	uint GetMouseButton() { return mousebutton; }
	HWND GetHWnd() { return hwnd; }

private:
	struct DiskInfo
	{
		HMENU hmenu;
		int currentdisk;
		int idchgdisk;
		bool readonly;
		char filename[MAX_PATH];
		char source[MAX_PATH];		// m88-custom: the zip the disk came from ("" for a plain image)
	};
	struct ExtNode
	{
		ExtNode* next;
		IWinUIExtention* ext;
	};

private:
	bool InitM88(const char* cmdline);
	void CleanupM88();
	LRESULT WinProc(HWND, UINT, WPARAM, LPARAM);
	static LRESULT CALLBACK WinProcGate(HWND, UINT, WPARAM, LPARAM);
	void ReportError();
	bool UseCustomFolders();		// m88-custom: bios / SBIIwav / fddsound
	// m88-custom: machine presets, Control -> Machine (uimachine.cpp)
	void InitMachine();
	bool SelectMachine(int idx, bool ask = true);

	// the BASIC mode menu: the PC-8001mkII's and SR's modes start at 4 MHz (uimachine.cpp)
	void SelectBASICMode(PC8801::Config::BASICMode mode);
	void RestoreClockAfter8001();
	static bool Is8001Mode(int mode) { return (mode & 0x22) == 0x02; }	// N80, N80SR
	bool MachineGuard();			// a setting left the selected model: ask to make it Custom
	void UpdateMachineMenu(HMENU hmenu);
	void PublishMachineROMs();
	void SaveMachine();
	void SetMachineROMDir(const char* id);
	void Reset(bool ask = true);		// m88-custom: ask = false skips "ask before reset" (a caller that asked already)

	void ApplyConfig();
	void SetCrtFilter();
	void ApplyCommandLine(const char* cmdline);

	void ToggleDisplayMode();
	void ChangeDisplayType(bool savepos);

	void ChangeDiskImage(HWND hwnd, int drive);
	bool EjectDisk(int drive);				// m88-custom: Drive N -> Eject, Disk -> Eject all
	void ToggleWriteProtect(int drive);		// m88-custom: Drive N -> Write-protect
	bool OpenDiskImage(int drive, const char* filename, bool readonly, int id, bool create);
	void OpenDiskImage(const char* filename);
	bool DiskMounted(int drive);
	bool SelectDisk(uint drive, int id, bool menuonly);
	bool CreateDiskMenu(uint drive);
	bool TakeFromOtherDrive(int drive, const char* file, int image);	// m88-custom: Disk -> Take a disk from the other drive
	// m88-custom: disk images in zip files (zipdisk.h)
	int CurrentDiskId(int drive);					// the disk in the drive: image in its file, or disk of its zip
	bool NextDisk(int drive, const char*& path, int& id);	// the disk after it, in the same file or zip
	bool SameImage(int drive, const char* path);		// path is the file or zip in the drive
	void ReleaseZipFolder(const std::string& folder);	// removes an unchanged working folder no drive uses
	// m88-custom: convenience features from M88 kai (file history, drop with Shift/Ctrl, resume, F11/F12)
	enum { historymax = 20 };
	char history[2][historymax][MAX_PATH];	// recently opened images per drive, [0] = newest (INI FD<d>NAME<i>)
	int historylen;							// how many are kept, 0-20 (INI History)
	bool historyoff;						// true while the API mounts an image (uploads are temporary files)
	void LoadHistory();
	void SaveHistory();
	void AddHistory(int drive, const char* path);
	void OpenHistory(int drive, int i);
	void DropDiskImage(const char* path, int how = -1);	// m88-custom: how, DiskBrowser::How (-1: from Shift / Ctrl)
	void DropSnapshot(const char* path);
	bool RestoreSnapshot(const char* name);
	void SaveResume();
	bool LoadResume();
	void F11Action();

	void ChangeTapeImage();
	void NewDiskImage(int drive);		// 新しいディスクイメージを作る (drive: 入れるドライブ、-1 なら入れない。M88gn)
	void NewTapeImage();				// 空の T88 を作って開く (M88gn)
	bool AskNewImageName(char* filename, const char* filter, const char* defext, const char* title);
	void OpenTapeImage(const char* filename, bool readonly = false);
	// m88-custom: the CD-ROM menu, for cdif.m88 reading disc images. The image in the drive is kept in
	// M88.ini as [CDIF] Image= (cdif.m88 puts it in at startup), the recent ones as History0-9
	enum { cdhistorymax = 10 };
	char cdhistory[cdhistorymax][MAX_PATH];
	void ChangeCDImage();						// Open image...
	void OpenCDImage(const char* path);			// put path in the drive (0 or "": eject)
	void UpdateCDMenu(HMENU hmenu);				// the recent images and what can be done (WmInitMenu)
	void LoadCDHistory();
	void SaveCDHistory();
	static bool IsCDImageName(const char* path, char* sheet);	// a CD image to drop: sheet gets the file to open
	// m88-custom: a memory image (X88000 .n80, or a zip holding one): N-BASIC boots, then the image
	// replaces the RAM and the CPU resumes it (ApplyMemoryImage, from the timer)
	bool LoadMemoryImage(const char* path);
	// m88-custom: Control -> Power OFF: the machine stopped, the picture covered by a panel. Reset, a
	// power cycle, a snapshot or a memory image turns it on again (PowerOn: true if it was off)
	void PowerOff();
	bool PowerOn();
	bool poweroff = false;
	bool romsmissing = false;		// m88-custom: a required ROM was missing: started with the power off
	bool ROMsReady();				// m88-custom: before turning it on: the ROMs again (false: still missing, it stays off)
	void ChooseBiosDir(const char* fallback); bool OfferMoveROMs();
	void MissingROMsMessage(const char* list); void StartROMCheck(); void ROMsInstalled(const std::vector<std::string>& ids);
	void ApplyMemoryImage();
	enum { n80timer = 15 };
	bool n80active;						// a memory image is running (until the next reset or disk)
	char n80file[MAX_PATH];				// it (the zip, for one from a zip): its snapshots go by it
	std::vector<uint8> n80data;			// waiting for N-BASIC to have booted
	// m88-custom: the floating windows (owned by the main window, so above it) hidden while full screen,
	// shown again afterwards; at exit while full screen, shown cloaked so they're saved as open
	std::vector<HWND> fsfloating;
	void HideFloatingForFullScreen(bool hide);
	void UnhideFloatingAtExit();
	unsigned __int64 n80frame;			// the frame from which it goes in
	std::string snapcmdline;			// m88-custom: a snapshot on the command line, restored once M88 has started
	std::string n80cmdline;				// one on the command line (or a zip of one), loaded once M88 has started
	bool n80ready;						// M88 has started: a memory image loads at once
	bool OpenArchiveTape(const char* path);		// m88-custom: a zip / 7z of tapes only
	std::string ArchiveTape(const char* path);	// m88-custom: the tape to open from a zip / 7z
	// テープの編集 (M88gn、uitape.cpp)
	bool AskTapeFileName(char* filename, bool save, const char* title, const char* initial, bool cmt);
	void UpdateTapeMenuText();
	bool SaveTapeImage(bool as);
	bool ConfirmTapeSave();				// 変更があれば保存するか聞く。続けてよければ true
	void TapeEdit(int op, int row);
	bool InsertTapeLoader(int row);		// ローダーを row 番目の前に差し込む (uiloader.cpp)
	static void TapeNotify(void* ctx, int code);
	static void DiskRefusedNotify(void* ctx, int drive);		// m88-custom
	void ShowOverlay(const char* msg);
	void ShowOverlay(const std::wstring& msg, int ms = 4000, bool low = false);	// m88-custom: lines split by \n
	void DrawOverlay(DRAWITEMSTRUCT* dis);						// m88-custom
	void ApplyFullScreenMenu();			// 全画面: メニューバーを隠す・出す、知らせとランプの置き場所 (M88gn)
	bool HideMenuBar();					// 今の表示 (全画面・ウィンドウ) でメニューバーを隠すか (M88gn)
	bool SetMenuBar(bool show);			// メニューバーを出す・隠す。変わったら true (M88gn)
	void ShowFullScreenMenu(int x, int y);	// 右クリックで本体のメニューを出す (全画面・ウィンドウとも。M88gn)

	void ShowStatusWindow();
	void ResizeWindow(uint width, uint height);
	void GetClientSize(uint& width, uint& height);
	void SetScaleFlag();
	void SetGUIFlag(bool);

	void SaveSnapshot(int n);
	void LoadSnapshot(int n);
	void GetSnapshotName(char*, int);
	void ShowWelcome(bool first);	// m88-custom: the welcome window (first: only on the first start with this M88.ini)
	void UpdateROMNote();			// m88-custom: the power-off panel's note on the missing ROMs
	std::string romsmissinglist;	// m88-custom: what was found missing
	std::vector<std::wstring> romidentstart;	// m88-custom: folders Find BIOS Files reads when it opens
	static void SnapshotKey(const char* image, char* key);		// m88-custom: Snapshots\ names
	static bool SplitSnapshotKey(char* title, char* key);
	bool MakeSnapshotMenu();

	void CaptureScreen();
	void ShutterSound();			// m88-custom (uiscreenshot.cpp)
	void ScreenshotCommand(UINT wid);

	void SaveWindowPosition();
	void LoadWindowPosition();

	int AllocControlID();
	void FreeControlID(int);

	// ウインドウ関係
	HWND hwnd;
	HINSTANCE hinst;
	HACCEL accel;
	HACCEL accelnoalt;			// ショートカットにアプリケーションキーを使うときの表
	uint appswallow;			// アプリケーションキーのショートカットに使ったキー (離したのも PC-8801 に渡さない)
	bool appsalone;			// m88-custom: Apps went down with no key after it (Ctrl+Apps switches Romaji input on its release)
	bool AppShortcut(const MSG& msg);
	bool DebugWindowsKey(const MSG& msg);	// m88-custom: Alt+D (Apps+D): hide the debug windows / show them again
	uint debugswallow;			// デバッガのキー (F5/F10/F11) に使ったキー (離したのも PC-8801 に渡さない)
	bool DebugKey(const MSG& msg);
	void ShowPauseStatus();
	PC8801::Debugger::CpuTarget GetStepTarget();
	void SetShortcutLabels(HMENU hmenu);
	HMENU hmenudbg;

	// 状態表示用
	UINT_PTR timerid;
	bool report;
	volatile bool active;

	// ウインドウの状態
	bool background;
	bool fullscreen;
	HMENU hmenumain;			// 本体のメニュー (全画面で隠している間は GetMenu(hwnd) が 0 を返すので、こちらを使う)
	bool displaychanging;		// m88-custom: a switch of ToggleDisplayMode posted and not done yet (was a 1 s lockout)
	bool errorshown;			// m88-custom: UseCustomFolders has already told why M88 can't start
	char biosdir[MAX_PATH];		// m88-custom: the folder the ROMs were read from at startup (Find BIOS Files)
	int machine;				// m88-custom: the selected model (Machine::Get), or Machine::custom
	Machine::CustomSet customset;	// m88-custom: the user's Custom settings
	char machinerom[32];		// m88-custom: the ROM folder in use (a model id, "" = the shared bios folder)
	bool machineready;			// m88-custom: InitM88 has finished (MachineGuard may ask)
	bool inguard;
	uint resetwindowsize;
	DWORD wstyle;
	POINT point;
	int clipmode;
	bool guimodebymouse;
	bool dpimoved;			// 窓を動かしている間に DPI が変わった (動かし終えたら大きさを直す)
	int appliedrot;			// 窓の大きさに使った画面の回転 (変わったら窓の大きさを直す)
	bool cursorhidden;		// 全画面でマウスが止まっていたので、カーソルを消している
	POINT cursorpos;		// カーソルが動いたかを見るための前の位置
	enum { cursortimer = 10 };
	void RestartCursorTimer();
	bool CursorOnScreen();
	// m88-custom: M88 kai's HideCursorDelayTime / HideCursorWindow / WindowForeground, and the mouse wheel
	bool CursorAutoHide() { return (fullscreen || config.hidecursorwin) && config.hidecursorms >= 0; }
	void ApplyTopmost();
	void AppsKey(int type);					// m88-custom: the Apps key alone (M88 kai APPType)
	void ToggleMute();						// m88-custom: Extra -> Mute sound
	void ToggleRomaji();					// m88-custom: Romaji input (M88 kai)
	void ApplyScreenSaver();				// m88-custom: DisableScreenSaver (M88 kai)
	void ApplyDriveMenuOrder();				// m88-custom: SwapDriveMenu (M88 kai)
	void ApplyDebugMenu();					// m88-custom: DebugMenu (Configure -> その他 -> デバッガーを使用)
	HMENU hmenudebugbar;					// m88-custom: the Debug menu while it is off the menu bar, else 0
	int debugbarpos;						// m88-custom: its place on the menu bar
	char debugbartext[32];					// m88-custom: its name on the menu bar
	int wheelacc;
	
	// disk
	DiskInfo diskinfo[2];
	char tapetitle[MAX_PATH];

	// 画面の上に数秒出す知らせ (テープのセーブが記録されないときなど)
	HWND hoverlay;
	HFONT overlayfont;
	UINT overlaydpi;			// overlayfont を作ったときの DPI
	HBRUSH overlaybrush;
	std::wstring overlaytext;	// m88-custom: the notice is drawn by us (WM_DRAWITEM), so it can have two lines
	
	// snapshot 関係
	HMENU hmenuss[2];
	int currentsnapshot;
	bool snapshotchanged;

	// PC88
	bool capturemouse;
	uint mousebutton;		// PC-8801 mouse buttons (bit 0 left, bit 1 right), only while mouse mode takes the clicks
	// m88-custom: the PC-8801 mouse. While "captured", raw input moves the PC-8801 mouse and the clicks go to
	// it; the cursor is hidden and kept on the picture, unless MouseFreeCursor leaves it free
	bool mousecaptured;
	bool mousealtfree;		// MouseOperationType 1: Alt freed the cursor until a click on the picture or a menu closes
	bool guiactive;			// a menu or dialog is open (SetGUIFlag)
	bool sizemoving;		// the window is being moved or sized
	bool mousepadwas;		// the joypad was on when ToggleMouse turned the mouse on (it comes back on when it goes off)
	enum { mousetimer = 14, mouserecapturems = 250 };
	bool MouseWanted();
	void UpdateMouse(bool now);
	void CaptureMouse(bool on);
	bool GetPictureRect(RECT* screen);
	bool CursorOnPicture();
	bool MouseTakesClicks();
	void ToggleMouse(bool joy);
	
	WinCore core;
	WinDraw draw;
	PC8801::WinKeyIF keyif;
	SoftKeyboard softkbd;
	RecordWindow recwin;			// 録音・録画の窓 (M88gn、recwin.cpp / uirecord.cpp)
	HWND hwndrecov;					// 録っている間の「● REC」の知らせ
	std::string recfile;			// 録っているファイル
	DWORD recstart;					// 録り始めた時刻 (GetTickCount)
	void UpdateRecordOverlay();
public:
	// Record の窓から (uirecord.cpp)
	int GetRecordKind();			// 0: 録音 (WAV) 1: 録画 (MP4)
	void SetRecordKind(int kind);
	bool CanRecordVideo();
	bool RecordActive();
	DWORD RecordSeconds();
	const char* RecordFileName();
	std::string RecordNextName();
	void RecordToggle();
	void RecordSettings(HWND parent);
private:
	TapeWindow tapewin;				// テープの窓 (M88gn)
	PC8801::Config config;
	PC8801::WinConfig winconfig;
	WinNewDisk newdisk;
	OPNMonitor opnmon;
	PC8801::MemoryMonitor memmon;
	PC8801::CodeMonitor codemon;
	PC8801::BasicMonitor basmon;
	PC8801::IOMonitor iomon;
	PC8801::BreakMonitor bpmon;
	PC8801::BreakMonitor iobpmon;		// I/O ポートのブレークポイント (M88gn)
	PC8801::WatchMonitor watchmon;
	PC8801::TraceMonitor tracemon;
	PC8801::MnemonicMonitor mnemmon;
	PC8801::LabelMonitor lblmon;		// ラベルの一覧 (M88gn)
	// ドックモード (M88gn): デバッグの窓を本体の窓の上下左右のペインに入れる
	PC8801::DockHost dock;
	RECT dockrect;						// 全画面にする前の窓の位置・大きさ (ドックモードのとき)
	bool dockactive;					// ペインを 1 つ以上出している (窓の枠で大きさを変えられ、画面は残りに拡大して描く)
	void DockChanged(int oldbits, int newbits);
	// 窓の大きさを自由に変えられる形にする (M88gn。起動してペインを作った後。全画面のとき以外ずっと)。
	// 画面は残りの所に縦横の比を保って拡大して描く
	void EnterLayoutMode();
	// Window scale の Free (M88gn): 窓の大きさ・ペインの開閉・仕切りで画面が倍率どおりでなくなったら Free。
	// ペインの開閉でも窓の大きさは変えない
	bool scalefree;
	void UpdateScaleFree();				// 画面が倍率どおりの大きさでなくなっていたら Free にする
	int layoutguard;					// M88 が自分で窓の大きさ・並びを変えている間 (Free にしない)
	static void DockChangeCb(void* ctx, int oldbits, int newbits);
	// タイトルの段 (M88gn。uititle.cpp): メニュー・ペインの開閉・最小化/最大化/閉じるを 1 段に
	enum { ti_icon, ti_menu, ti_pane, ti_min, ti_max, ti_close, ti_workspace };	// m88-custom: ti_workspace
	struct TitleItem { int kind; int index; RECT rect; };
	bool TitleMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, LRESULT* ret);
	bool TitleActive();
	int TitleHeight();
	int TitleScale(int v);
	void AdjustMainRect(RECT* r, UINT dpi = 0);
	void TitleColors(COLORREF* bg, COLORREF* fg, COLORREF* hot, COLORREF* pushed);
	void TitleLayout();
	const TitleItem* TitleItemAt(POINT pt);
	HFONT TitleMenuFont();
	void InvalidateTitle();
	void PaintTitle(HDC hdc);
	void SetTitleHot(int hot, int pressed);
	void TrackTitleMenu(int index, bool keyboard);
	int TitleMenuByMnemonic(char c);
	static LRESULT CALLBACK TitleHookProc(int code, WPARAM wp, LPARAM lp);
	static HHOOK titlehook;
	std::vector<TitleItem> titleitems;
	int titlehot;					// マウスが載っている項目 (titleitems の番号、-1: 無し)
	int titlepressed;				// 押している項目
	bool titlepressedwas;			// ペインのボタンを押していた (離すまで)
	int titlemenuopen;				// 開いているメニュー (hmenumain の位置、-1: 無し)
	int titlenext;					// 閉じた後に開くメニュー
	bool titlenextkey;
	POINT titleorigin;				// メニューを開いたときの窓の中の左上 (画面の座標)
	HMENU titlemenusel;				// WM_MENUSELECT で選ばれている項目のメニュー
	UINT titlemenuselflags;
	bool titleactive;				// 窓がアクティブ
	int titlemenuend;				// メニューの名前の右の端
	int titlebuttonsleft;			// ペインのボタンの左の端
	HFONT titlefont, titleglyph, titlebold;	// titlebold: 窓の題 (太字)
	UINT titlefontdpi;
	void ToggleVideoRecord();			// 録画 (M88gn)
	static void VideoAudioCb(void* ctx, const int32* s, int samples, int rate);
	void UpdateDockButtons();			// メニューバーの右のペインの開閉ボタンを出す・消す・描き直す (M88gn)
	int dockbtnstate;					// ボタンを描いたときの状態 (-1: 出していない)
	static WinUI* dockui;
	static void DockViewCb(void* ctx, const RECT* r);
	static void DockHook(DockClient* mon, int side);
	static void DockShowHook(DockClient* mon);
	LRESULT WmParentNotify(HWND, WPARAM, LPARAM);
	LRESULT WmSetFocus(HWND, WPARAM, LPARAM);
	LRESULT WmKillFocus(HWND, WPARAM, LPARAM);
	// ペインを出している間の、PC-8801 の画面の周りの枠 (M88gn)。本体の窓にフォーカスがあれば強調の色、無ければ黒
	void PaintViewFrame(bool focused);
	bool viewframe;						// 枠を描く (画面を枠の分だけ内側に置いている)
	RECT viewframerect;					// 枠の外側 (ペインの間の四角)
	int viewframewidth;
	PC8801::LapMonitor lapmon;			// ラップタイムの窓 (M88gn)
	PC8801::StatusMonitor statmon;		// ステータスの窓 (M88gn)
	PC8801::InfoMonitor infomon;		// m88-custom: Extra -> Overview
	static void InfoSource(void* ctx, PC8801::InfoMonitor::Data* d);	// m88-custom: what it shows
	PC8801::SoundMeter sndmeter;		// m88-custom: Extra -> Sound meter
	PC8801::MemHeat memheat;			// m88-custom: Extra -> Memory & CPU
	PC8801::DiskBrowser diskbrowser;	// m88-custom: Extra -> Disk browser
	static void BrowserDrives(void* ctx, char path[2][MAX_PATH], bool busy[2]);
	static void BrowserInsert(void* ctx, const char* path, int how);
	static void BrowserGui(void* ctx, bool on);
	static void SoundMeterSource(void* ctx, PC8801::SoundMeter::Data* d);
	PC8801::ShortcutsWindow shortcuts;	// m88-custom: Extra -> Shortcuts
	static void ShortcutsSource(void* ctx, PC8801::ShortcutsWindow::Data* d);
	FaqWindow faq;						// m88-custom: Extra -> FAQ
	PC8801::QuickButtons quickbtn;		// m88-custom: Extra -> Quick buttons
	static void QuickButtonsSource(void* ctx, PC8801::QuickButtons::State* s);
	static void QuickButtonsAction(void* ctx, int button);
	PC8801::VolumeMixer volmixer;		// m88-custom: Extra -> Volume mixer
	static void VolumeMixerSource(void* ctx, PC8801::VolumeMixer::State* s);
	static void VolumeMixerAction(void* ctx, int fader, int value);
	PC8801::DisplayPanel disppanel;		// m88-custom: Screen -> Display panel
	static void DisplayPanelSource(void* ctx, PC8801::DisplayPanel::State* s);
	static void DisplayPanelAction(void* ctx, UINT command);
	PC8801::DiskDrives diskdrives;		// m88-custom: Extra -> Disk drives
	static void DiskDrivesSource(void* ctx, PC8801::DiskDrives::State* s);
	static void DiskDrivesAction(void* ctx, PC8801::DiskDrives::What what, int drive, int from, int index, const RECT* rect, const char* path);
	bool SameDiskSet(int a, int b);		// m88-custom: the drives hold disks of one image (or one zip)
	PC8801::GameInfo gameinfo;			// m88-custom: Extra -> Game info
	static void GameInfoSource(void* ctx, PC8801::GameInfo::State* s);
	static void GameInfoAction(void* ctx, int action, int basicmode, int clock);
	void GameInfoHash(int drive);
	static void DiskSavedNotify(void* ctx, int drive, int index, const std::string& file, int written, int tracks);	// a written disk comes out
	struct GameInfoDisk
	{
		char file[MAX_PATH];		// the image file whose disk was hashed ("": none)
		int index;					// which disk of it
		int ndisks;
		bool hashed;
		uint32 crc32, size;			// of that disk's own bytes
		char sha1[41], content[41];	// its SHA-1 and content hash, hex (GameDB)
		uint32 ocrc32, osize;		// the disk as it is in its zip or 7z, when its working copy has changed (osize 0: not known)
		char osha1[41], ocontent[41];
		char d88name[20];
	};
	static GameDB::Key GameInfoKey(const GameInfoDisk& h);
	GameInfoDisk gameinfodisk[2];		// the disk last hashed in each drive, hashed again when another goes in
	bool gameinfosaved;					// Game info's Apply changed the settings; these were them before
	int gameinfomode, gameinfoclock;
	bool gameinfoauto;					// the change was made on load (GameInfoAutoApply), not by Apply
	int gameinfoautomode, gameinfoautoclock;	// what Game info set (on load or by Apply)
	char gameinfoloaded[MAX_PATH + 32];	// the disk in drive 1 at the last reset (file, disk, CRC32)
	void GameInfoUpdate(int d);			// hashes the disk in drive d when another has gone in
	GameInfoDisk gameinfotape;			// the tape last hashed
	uint gameinfotapeserial;			// TapeManager::GetSerial when it was
	void GameInfoUpdateTape();			// hashes the open tape when another is open, or it was written
	void GameInfoAutoApply();			// at a reset: the settings gamedb.json gives for a new disk in drive 1
	// Game info swaps the PC-8801's or mkII's ROMs (no V1H or V2 BASIC) for the SR's, or the FH's for
	// 8 MHz, when the mode it sets needs them (uimachine.cpp)
	enum { gameinfonone = -2 };
	int gameinfoswapfrom;				// the machine before the swap (a model, or Machine::custom); gameinfonone: no swap
	int gameinfoswapto;					// the model it swapped to
	bool gameinforeload;				// the next reset reads the ROMs again (a power cycle)
	int GameInfoROMModel();				// the model whose own ROMs are in use (bios/<id>), or Machine::custom (the shared bios folder)
	uint GameInfoROMModes(const char** name);	// the modes those ROMs have (Machine mode bits; 0: not known) and whose they are
	int GameInfoSwapModel(int clock);	// the SR, or the FH for 8 MHz, if ROMs with V2 BASIC are there for it; else Machine::custom
	int GameInfoSwapTarget(int basicmode, int clock);	// the model to swap to; Machine::custom: no swap
	bool GameInfoFitROMs(int basicmode, int clock);		// swaps when the ROMs have no BASIC for that mode
	int GameInfoROMs8001();				// the PC-8001 modes (GameDB::mode_n80, mode_n80sr) whose ROMs are loaded
	bool GameInfoRestoreROMs();			// puts back the machine it swapped from, unless another was chosen since
	void MachineReload();				// applies the settings and power-cycles, reading the ROMs again
	// m88-custom: Extra -> Layouts (uilayouts.cpp)
	bool CaptureLayout(const char* file);
	bool ApplyLayout(const char* file);
	void MakeBuiltinLayout(int id, const char* file);
	void UpdateLayoutMenu(HMENU hmenu);
	void LayoutCommand(UINT wid);
	std::vector<std::string> layoutnames;	// as in the menu
	std::string layoutname;				// the one used or saved last: Save layout offers it
	void ToggleDebugWindows();			// m88-custom: Debug -> Windows -> Hide Debug Windows / Show debug windows again
	bool AnyDebugWindowOpen();
	PC8801::DebugPanel dbgpanel;		// m88-custom: Debug -> Debug Windows Panel
	enum { nworkspaces = 2 };
	PC8801::Workspace workspace[nworkspaces];	// m88-custom: Extra -> Workspace window, Workspace window 2
	PC8801::Workspace& DockWorkspace()	// m88-custom: the one the Dock items go to: the last used
	{ return PC8801::Workspace::LastUsed() ? *PC8801::Workspace::LastUsed() : workspace[0]; }
	bool docktoworkspace;				// m88-custom: the title bar menu's Dock items dock in the Workspace window (else the main window's panes)
	static void FloatDragCb(HWND hwnd, int phase);	// m88-custom: a floating window dragged over the panes docks where it's let go
	static bool PanelState(void* ctx, int id);
	static void PanelCommand(void* ctx, int id);
	PC8801::SubLogMonitor sublogmon;
	PC8801::VideoMonitor videomon;
	uint32 stoptick;		// 前に止まったときのメインの CPU のクロック数 (ストップウォッチ、M88gn)
	bool stoptickvalid;
	char laptext[48];		// 前に出した差 (同じ時刻で 2 回呼ばれたときはこれを出す)
	bool debugnodiskwarned;		// ディスクが無いので保存できないことを一度知らせた
	void SyncDebugSettings(const char* oldkey, const char* newkey);
	char debugkey[MAX_PATH];	// デバッガの設定を保存・読み込みしている今のイメージ (ドライブ 1 のディスクかテープ。空: 無し)
	char tapefile[MAX_PATH];	// 開いているテープのファイル (空: 無し)
	void SetDebugKey(const char* newkey);
	Z80RegMonitor regmon;
	LoadMonitor loadmon;
	DiskManager* diskmgr;
	TapeManager* tapemgr;

	bool exec;

private:
	// メッセージ関数
	LRESULT M88ChangeDisplay(HWND, WPARAM, LPARAM);
	LRESULT M88ChangeVolume(HWND, WPARAM, LPARAM);
	LRESULT M88ApplyConfig(HWND, WPARAM, LPARAM);
	LRESULT M88SendKeyState(HWND, WPARAM, LPARAM);
	LRESULT M88ClipCursor(HWND, WPARAM, LPARAM);
	LRESULT M88TapeNotify(HWND, WPARAM, LPARAM);
	LRESULT M88DiskRefused(HWND, WPARAM, LPARAM);		// m88-custom
	LRESULT M88DebugBreak(HWND, WPARAM, LPARAM);
	LRESULT M88Api(HWND, WPARAM, LPARAM);

	// API (M88gn、uiapi.cpp)
	ApiServer apiserver;
	bool apienabled;				// M88.ini の [API] の Enabled
	int apiport;
	char apitoken[128];
	bool apimanualpause;			// /pause で止めた (止まった理由を manual にする)
	void PowerCycle(bool ask);		// 電源の入れ直し (Control → Power cycle、API の /reset {hard})
	void ApiLoadSettings();
	void ApiSaveSettings();
	void ApiApply();
	void ApiSettingsDialog();
	static INT_PTR CALLBACK ApiDlgProc(HWND, UINT, WPARAM, LPARAM);
	void ApiDispatch(ApiCall* call);
	void ApiControl(ApiCall* call);
	void ApiState(JsonWriter& w, int timedout = -1);
	void ApiDriveObject(JsonWriter& w, int dr);
	void ApiTapeObject(JsonWriter& w);
	const char* ApiReason();
	void ApiSpeed(ApiCall* call);
	void ApiMachine(ApiCall* call);		// m88-custom
	void ApiMouse(ApiCall* call);		// m88-custom: GET / POST /mouse
	void ApiRegisters(ApiCall* call);
	void ApiMemory(ApiCall* call);
	bool ApiReadSpace(int cpu, const char* sname, unsigned __int64 addr, unsigned __int64 len, std::vector<uint8>* out, const char** why, uint* plo = 0, uint* phi = 0, std::vector<uint8>* rommask = 0);
	bool ApiIsRom(int cpu, uint addr);
	static const char* const apiromwhy;
	// 段階 3 (uiapi5.cpp)
	void ApiEventStream(ApiCall* call);
	void ApiMemoryFind(ApiCall* call);
	void ApiSubLog(ApiCall* call);
	void ApiVideo(ApiCall* call);
	void ApiWatches(ApiCall* call);
	void ApiWatchJson(JsonWriter& w, const void* watch);
	void ApiDisasm(ApiCall* call);
	void ApiText(ApiCall* call);
	void ApiKeys(ApiCall* call);
	void ApiKeysClear();
	void ApiHeld(JsonWriter& w);
	void ApiKeyNames(JsonWriter& w);
	void ApiSpaceNames(JsonWriter& w);
	void ApiTextBuffer(std::vector<uint8>* buf, uint* w, uint* h, uint* attrs, uint* bytes, uint* mode, bool* wide);
	struct ApiHeldKey { std::string name; int row, bit; };	// API で押したままのキー (名前か行とビット)
	std::vector<ApiHeldKey> apiheld;
	void ApiScreenshot(ApiCall* call);
	void ApiDrives(ApiCall* call);
	void ApiTape(ApiCall* call);
	void ApiEjectDisk(int dr);
	void ApiEjectTape();
	// アップロードで入れたイメージ (一時ファイル。取り出すと消す)
	struct ApiImageSource { bool upload; std::string temp, name; ApiImageSource() : upload(false) {} };
	ApiImageSource apidisk[2], apitape;
	// 段階 2 (uiapi4.cpp)
	void ApiBreakpoints(ApiCall* call);
	void ApiBreakpointSpaces(JsonWriter& w);
	void ApiStep(ApiCall* call);
	void ApiEvents(ApiCall* call);
	void ApiMemoryWrite(ApiCall* call);
	void ApiRegistersWrite(ApiCall* call);
	void ApiLabels(ApiCall* call);
	void ApiTrace(ApiCall* call);
	void ApiOnStop();					// 止まったとき (ShowPauseStatus から)
	void ApiOnReset(bool hard);
	void ApiEvent(const char* type, const std::string& extra);	// extra は ",\"key\":値" の並び
	std::string apilastbreak;			// 直近の止まり (JSON。空なら無い)
	unsigned __int64 apistopcycle;		// そのときのクロック数
	bool apistopvalid;
	struct ApiEventEntry { unsigned __int64 seq; std::string json; };
	std::vector<ApiEventEntry> apieventlist;
	bool apievents;						// イベントを記録する (既定はオフ)
	int apieventcap;
	unsigned __int64 apieventseq;
	int apisteprest;					// /step の残りの回数
	PC8801::Debugger::CpuTarget apistepcpu;
	DWORD apistepdeadline;
	bool apistepskipset, apistepskipold;	// /step の skip_interrupts (終わったら戻す)
	LRESULT WmDropFiles(HWND, WPARAM, LPARAM);
	void DropFile(const char* path);		// m88-custom: a dropped file, by its kind (WmDropFiles)
	LRESULT WmDisplayChange(HWND, WPARAM, LPARAM);
	LRESULT WmKeyDown(HWND, WPARAM, LPARAM);
	LRESULT WmKeyUp(HWND, WPARAM, LPARAM);
	LRESULT WmSysKeyDown(HWND, WPARAM, LPARAM);
	LRESULT WmSysKeyUp(HWND, WPARAM, LPARAM);
	LRESULT WmInitMenu(HWND, WPARAM, LPARAM);
	LRESULT WmLangChanged(HWND, WPARAM, LPARAM);	// m88-custom
	LRESULT WmQueryNewPalette(HWND, WPARAM, LPARAM);
	LRESULT WmPaletteChanged(HWND, WPARAM, LPARAM);
	LRESULT WmActivate(HWND, WPARAM, LPARAM);
	LRESULT WmTimer(HWND, WPARAM, LPARAM);
	LRESULT WmClose(HWND, WPARAM, LPARAM);
	LRESULT WmCreate(HWND, WPARAM, LPARAM);
	LRESULT WmDestroy(HWND, WPARAM, LPARAM);
	LRESULT WmPaint(HWND, WPARAM, LPARAM);
	LRESULT WmCommand(HWND, WPARAM, LPARAM);
	LRESULT WmSize(HWND, WPARAM, LPARAM);
	LRESULT WmDpiChanged(HWND, WPARAM, LPARAM);
	LRESULT WmGetDpiScaledSize(HWND, WPARAM, LPARAM);
	LRESULT WmDrawItem(HWND, WPARAM, LPARAM);
	LRESULT WmMeasureItem(HWND, WPARAM, LPARAM);
	LRESULT M88StatusMenu(HWND, WPARAM, LPARAM);
	LRESULT WmEnterMenuLoop(HWND, WPARAM, LPARAM);
	LRESULT WmExitMenuLoop(HWND, WPARAM, LPARAM);
	LRESULT WmSysCommand(HWND, WPARAM, LPARAM);	// m88-custom
	LRESULT WmLButtonDown(HWND, WPARAM, LPARAM);
	LRESULT WmLButtonUp(HWND, WPARAM, LPARAM);
	LRESULT WmRButtonDown(HWND, WPARAM, LPARAM);
	LRESULT WmRButtonUp(HWND, WPARAM, LPARAM);
	LRESULT WmMButtonDown(HWND, WPARAM, LPARAM);		// m88-custom
	LRESULT WmInput(HWND, WPARAM, LPARAM);				// m88-custom
	LRESULT WmContextMenu(HWND, WPARAM, LPARAM);
	LRESULT WmEnterSizeMove(HWND, WPARAM, LPARAM);
	LRESULT WmExitSizeMove(HWND, WPARAM, LPARAM);
	LRESULT WmMove(HWND, WPARAM, LPARAM);
	LRESULT WmMouseMove(HWND, WPARAM, LPARAM);
	LRESULT WmMouseWheel(HWND, WPARAM, LPARAM);		// m88-custom
	LRESULT WmSetCursor(HWND, WPARAM, LPARAM);
};

