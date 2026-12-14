// ---------------------------------------------------------------------------
//  M88 - PC-8801 emulator
//	Copyright (C) cisc 1998, 1999.
// ---------------------------------------------------------------------------
//	User Interface for Win32
// ---------------------------------------------------------------------------
//	$Id: ui.cpp,v 1.62 2003/09/28 14:35:35 cisc Exp $

#include "headers.h"
#include <shellapi.h>
#include <mbstring.h>
#include "resource.h"
#include "ui.h"
#include "dbgbuttons.h"
#include "uitheme.h"
#include "screencfg.h"
#include "videorec.h"
#include "rashader.h"		// m88-custom
#include "dpi.h"
#include "lang.h"			// m88-custom: UI language

#ifndef WM_DPICHANGED
#define WM_DPICHANGED	0x02e0
#endif
#ifndef WM_GETDPISCALEDSIZE
#define WM_GETDPISCALEDSIZE	0x02e4
#endif
#include "about.h"
#include "biosdlg.h"
#include "romident.h"
#include "rommove.h"
#include "addons.h"
#include "welcome.h"
#include "pc88/romdir.h"		// m88-custom: the preset's ROM folder, for the ROM check		// m88-custom: Extra -> Find BIOS Files
#include "addonsdlg.h"		// m88-custom
#include "zipdisk.h"		// m88-custom
#include "zlib/zlib.h"		// m88-custom: crc32 for the snapshot key
#include "gamedb.h"			// m88-custom: the disk hashes Game info looks up
#include "misc.h"
#include "file.h"
#include "messages.h"
#include "error.h"
#include "88config.h"
#include "status.h"
#include "pc88/opnif.h"
#include "pc88/beep.h"
#include "winsnap.h"
#include "pc88/diskmgr.h"
#include "pc88/tapemgr.h"
#include "filetest.h"
#include "winvars.h"
#include "winexapi.h"

#define LOGNAME "ui"
#include "diag.h"

// m88-custom: a theme's item in Extra -> Theme (the four added ones have ids of their own, after the first three)
static UINT ThemeMenuId(int t)
{
	static const UINT ids[Theme::count] = { IDM_THEME_SYSTEM, IDM_THEME_DARK, IDM_THEME_BEIGE,
		IDM_THEME_OCEAN, IDM_THEME_VIOLET, IDM_THEME_FOREST, IDM_THEME_CRIMSON };
	return t >= 0 && t < Theme::count ? ids[t] : IDM_THEME_SYSTEM;
}

extern char m88dir[MAX_PATH];
extern char m88ini[MAX_PATH];

using namespace PC8801;


// ---------------------------------------------------------------------------
//	WinUI 
//	生成・破棄
//
WinUI::WinUI(HINSTANCE hinstance)
: hinst(hinstance), hwnd(0), diskmgr(0), tapemgr(0),
  fullscreen(false), hwndrecov(0), recstart(0)
{
	timerid = 0;
	point.x = point.y = 0;
//	resizewindow = 0;
	displaychanging = false;	// m88-custom
	biosdir[0] = 0;
	machine = Machine::custom;	// m88-custom: machine presets
	memset(&customset, 0, sizeof(customset));
	machinerom[0] = 0;
	machineready = false;
	inguard = false;
	errorshown = false;
	report = true;

	diskinfo[0].hmenu = 0;
	diskinfo[0].filename[0] = 0;
	diskinfo[0].source[0] = 0;
	diskinfo[0].idchgdisk = IDM_CHANGEDISK_1;
	diskinfo[1].hmenu = 0;
	diskinfo[1].filename[0] = 0;
	diskinfo[1].source[0] = 0;
	diskinfo[1].idchgdisk = IDM_CHANGEDISK_2;
	capturemouse = true;
	hmenumain = 0;
	resetwindowsize = 0;
	titlehot = titlepressed = -1;
	titlepressedwas = false;
	titlemenuopen = titlenext = -1;
	titlenextkey = false;
	titlemenusel = 0;
	titlemenuselflags = 0;
	titleactive = true;
	titlemenuend = titlebuttonsleft = 0;
	titlefont = titleglyph = titlebold = 0;
	titlefontdpi = 0;
	hmenuss[0] = 0;
	hmenuss[1] = 0;
	currentsnapshot = 0;
	snapshotchanged = true;
	historylen = 0;
	historyoff = false;
	memset(history, 0, sizeof(history));

	clipmode = 0;
	hoverlay = 0;
	overlayfont = 0;
	overlaydpi = 0;
	overlaybrush = 0;
	background = false;
	mousebutton = 0;
	mousecaptured = false;		// m88-custom: the PC-8801 mouse
	mousealtfree = false;
	guiactive = false;
	sizemoving = false;
	mousepadwas = false;
}

WinUI::~WinUI()
{
	if (overlayfont)
		DeleteObject(overlayfont);
	if (overlaybrush)
		DeleteObject(overlaybrush);
	delete diskmgr;
	delete tapemgr;
}

// ---------------------------------------------------------------------------
//	WinUI::InitM88
//	M88 の初期化
//
bool WinUI::InitM88(const char* cmdline)
{
	active = false;
	tapetitle[0] = 0;
	appliedrot = 0;
	dpimoved = false;
	
	//	設定読み込み
	LOG1("%d\tLoadConfig\n", timeGetTime());
	PC8801::LoadConfig(&config, m88ini, true);
	Lang::Init(config.language);		// m88-custom: UI language (Extra -> Language)
	LoadHistory();		// m88-custom: file history
	LoadCDHistory();
	// 表示の倍率が決まっていなければ、画面の DPI から決める (表示スケール 150% → 2 倍)
	if (config.screenscale <= 0)
		config.screenscale = Limit(int(Dpi::GetForWindow(hwnd) + 48) / 96, 4, 1);
	scalefree = GetPrivateProfileInt("M88p2 for Windows", "ScreenScaleFree", 0, PC8801::GetM88IniPath()) != 0;
	SetScaleFlag();

	// ステータスバー初期化
	statusdisplay.Init(hwnd);

	// Window位置復元
	ResizeWindow(640, 400);
	LoadWindowPosition();
	{
		RECT rect;
		GetWindowRect(hwnd, &rect);
		point.x = rect.left; point.y = rect.top;
	}

	// 画面初期化
	M88ChangeDisplay(hwnd, 0, 0);

	//	現在の path 保存
	char path[MAX_PATH];
	GetCurrentDirectory(MAX_PATH, path);

	//	デバイスの初期化
	PC8801::LoadConfigDirectory(&config, m88ini, "BIOSPath", true);
	if (!UseCustomFolders())		// m88-custom: bios / SBIIwav / fddsound, and the missing ROMs
		return false;
	InitMachine();					// m88-custom: machine presets (the model's settings and ROM folder)
	StartROMCheck();			// m88-custom: the missing ROMs
	
	LOG1("%d\tdiskmanager\n", timeGetTime());
	if (!diskmgr)
		diskmgr = new DiskManager;
	if (!diskmgr || !diskmgr->Init(&core))
		return false;
	if (!tapemgr)
		tapemgr = new TapeManager;
	if (!tapemgr)
		return false;

	LOG1("%d\tkeyboard if\n", timeGetTime());
	if (!keyif.Init(hwnd))
		return false;
	softkbd.Init(hinst, hwnd, &keyif);
	LOG1("%d\tcore\n", timeGetTime());
	if (!core.Init(this, hwnd, &draw, diskmgr, &keyif, &winconfig, tapemgr))
		return false;
	tapemgr->SetNotify(TapeNotify, this);
	diskmgr->SetNotify(DiskRefusedNotify, this);		// m88-custom
	diskmgr->SetSavedNotify(DiskSavedNotify, this);		// m88-custom
	tapewin.Init(hinst, hwnd, &core);
	recwin.Init(hinst, hwnd, this);		// 録音・録画の窓 (M88gn)
	tapewin.SetTape(tapemgr);

	
	//	debug 用クラス初期化
	LOG1("%d\tmonitors\n", timeGetTime());
	opnmon.Init(core.GetOPN1(), core.GetSound());
	memmon.Init(&core);
	codemon.Init(&core);
	basmon.Init(&core);
	regmon.Init(&core);
	loadmon.Init();
	iomon.Init(&core);
	bpmon.Init(&core);
	iobpmon.Init(&core, true);
	watchmon.Init(&core);
	tracemon.Init(&core);
	mnemmon.Init();
	statmon.Init(&core);
	statmon.SetApiServer(&apiserver, &apienabled);	// API の待ち受けの状態 (M88gn)
	infomon.Init(InfoSource, this);					// m88-custom: Extra -> Overview
	sndmeter.Init(SoundMeterSource, this);			// m88-custom: Extra -> Sound meter
	memheat.Init(&core);						// m88-custom: Extra -> Memory & CPU
	{
		PC8801::DiskBrowser::Host h = { this, BrowserDrives, BrowserInsert, BrowserGui };
		diskbrowser.Init(h);					// m88-custom: Extra -> Disk browser
	}
	shortcuts.Init(ShortcutsSource, this);			// m88-custom: Extra -> Shortcuts
	quickbtn.Init(QuickButtonsSource, QuickButtonsAction, this);	// m88-custom: Extra -> Quick buttons
	volmixer.Init(VolumeMixerSource, VolumeMixerAction, this);	// m88-custom: Extra -> Volume mixer
	disppanel.Init(DisplayPanelSource, DisplayPanelAction, this);	// m88-custom: Screen -> Display panel
	diskdrives.Init(DiskDrivesSource, DiskDrivesAction, this);	// m88-custom: Extra -> Disk drives
	memset(gameinfodisk, 0, sizeof(gameinfodisk));
	gameinfosaved = false, gameinfomode = 0, gameinfoclock = 0;
	gameinfoauto = false, gameinfoautomode = 0, gameinfoautoclock = 0, gameinfoloaded[0] = 0;
	gameinfoswapfrom = gameinfonone, gameinfoswapto = 0, gameinforeload = false;
	n80active = false, n80file[0] = 0, n80frame = 0, n80ready = false;		// m88-custom: memory images
	memset(&gameinfotape, 0, sizeof(gameinfotape));
	gameinfotapeserial = 0;
	gameinfo.Init(GameInfoSource, GameInfoAction, this);			// m88-custom: Extra -> Game info
	dbgpanel.Init(PanelState, PanelCommand, this);		// m88-custom: Debug -> Debug Windows Panel
	lapmon.Init(&core);
	lblmon.Init(&core);
	PC8801::SetLabelCore(&core);		// ラベルを窓のあちこちで使う (M88gn)
	lblmon.SetMonitors(&codemon, &memmon);
	bpmon.SetMonitors(&codemon, &memmon);	// 右クリックで番地へ (M88gn)
	watchmon.SetMonitors(&codemon, &memmon);
	sublogmon.Init(&core);
	videomon.Init(&core, &memmon);
	stoptick = 0;
	stoptickvalid = false;
	laptext[0] = 0;
	codemon.SetMnemonicMonitor(&mnemmon);
	codemon.SetMemoryMonitor(&memmon);
	memmon.SetCodeMonitor(&codemon);
	regmon.SetMonitors(&codemon, &memmon);	// 右クリックで番地へ (M88gn)
	debugnodiskwarned = false;
	debugkey[0] = 0;
	tapefile[0] = 0;
	core.GetSound()->SetSoundMonitor(&opnmon);
	core.GetSound()->SetCapture(VideoAudioCb, 0);		// 録画に音を渡す (M88gn)

	//	実行ファイル改変チェック
	LOG1("%d\tself test\n", timeGetTime());
	if (!SanityCheck())
		return false;

	//	エミュレーション開始
	LOG1("%d\temulation begin\n", timeGetTime());
	core.Wait(false);
	active = true;
	fullscreen = false;
	exec = true;

	//	設定反映
	LOG1("%d\tapply cmdline\n", timeGetTime());
	SetCurrentDirectory(path);
	ApplyCommandLine(cmdline);
	SetCurrentDirectory(m88dir);		// m88-custom: from here on the current folder is M88.exe's, wherever M88 was
	GameInfoAutoApply();				// m88-custom: the image from the command line, before the first reset
									// started from (add-ons such as DISKDRV write files there; the file dialogs leave it)
	LOG1("%d\tapply config\n", timeGetTime());
	ApplyConfig();
	// 1.1.0 までの M88.ini の値は、DPI 非対応の窓の値 (96 DPI 換算)。今の画面の DPI に直す
	if (config.softkbdw > 0 && config.softkbddpi == 0 && Dpi::IsAware())
	{
		int d = Dpi::GetForWindow(hwnd);
		config.softkbdx = MulDiv(config.softkbdx, d, 96);
		config.softkbdy = MulDiv(config.softkbdy, d, 96);
		config.softkbdw = MulDiv(config.softkbdw, d, 96);
	}
	softkbd.SetPlacement(config.softkbdx, config.softkbdy, config.softkbdw);
	if (config.softkbdshow)
		softkbd.Show(true);
	tapewin.SetPlacement(config.tapewinx, config.tapewiny, config.tapewinw, config.tapewinh);
	if (config.tapewinshow)
		tapewin.Show(true);
	if (GetPrivateProfileInt("RecordWindow", "Show", 0, PC8801::GetM88IniPath()))
		recwin.Show(true);
	if (GetPrivateProfileInt("MonitorDebugPanel", "Open", 0, PC8801::GetM88IniPath()) && !dbgpanel.IsOpen())
		dbgpanel.Show(hinst, hwnd, true);		// m88-custom: open at exit, open again
	
	//	リセット
	LOG1("%d\treset\n", timeGetTime());
	if (gameinforeload)
		MachineReload();			// m88-custom: Game info swapped the ROMs for the image on the command line
	else
		core.Reset();

	// m88-custom: carry on where the last session ended (M88 kai Resume), unless the command line opened an image
	if (config.resume && !romsmissing && !diskinfo[0].filename[0] && !diskinfo[1].filename[0])
		LoadResume();
	// m88-custom: an empty drive still gets its menu, for the file history
	for (uint i = 0; i < 2; i++)
		if (!diskinfo[i].filename[0])
			CreateDiskMenu(i);

	// あとごちゃごちゃしたもの
	LOG1("%d\tetc\n", timeGetTime());
	// m88-custom: "Remember folder" (going back to the folder of the last session) is gone: the current
	// folder stays M88.exe's, for add-ons that open files by name (DISKDRV). The file dialogs don't
	// need it: they leave the current folder alone, and Windows opens them where M88 last used one
	
	if (romsmissing)				// m88-custom: a required ROM is missing: off until it's there
		PowerOff();
	LOG1("%d\tend initm88\n", timeGetTime());
	machineready = true;			// m88-custom
	return true;
}

// ---------------------------------------------------------------------------
//	WinUI::CleanupM88
//	M88 の後片付け
//
void WinUI::CleanupM88()
{
	if (mousecaptured)
		CaptureMouse(false);		// m88-custom: give the cursor back
	KillTimer(hwnd, mousetimer);
	// 今のイメージ (ドライブ 1 のディスクかテープ) のデバッガの設定を保存する (Save Settings per Disk/Tape のとき)
	SyncDebugSettings(debugkey, "");

	softkbd.GetPlacement(&config.softkbdx, &config.softkbdy, &config.softkbdw);
	config.softkbddpi = Dpi::IsAware() ? Dpi::GetForWindow(hwnd) : 0;	// 値は物理ピクセル
	config.softkbdshow = softkbd.IsShown();
	tapewin.GetPlacement(&config.tapewinx, &config.tapewiny, &config.tapewinw, &config.tapewinh);
	config.tapewinshow = tapewin.IsShown();
	WritePrivateProfileString("RecordWindow", "Show", recwin.IsShown() ? "1" : "0", PC8801::GetM88IniPath());
	WritePrivateProfileString("MonitorDebugPanel", "Open", dbgpanel.IsOpen() ? "1" : "0", PC8801::GetM88IniPath());	// m88-custom
	if (config.resume)
		SaveResume();		// m88-custom: M88.sav for the next start
	// m88-custom: a mode and clock Game info set for a game are not kept as M88's own: the INI (and a
	// custom machine) get the user's, unless they were changed by hand since. Resume keeps the game's
	// So does a machine it swapped to for the ROMs (a resumed game gets it again: LoadResume)
	bool gameinfomine = gameinfosaved && config.basicmode == gameinfoautomode && config.clock == gameinfoautoclock;
	if (gameinfomine || !gameinfosaved)
		GameInfoRestoreROMs();
	if (gameinfomine)
		config.basicmode = PC8801::Config::BASICMode(gameinfomode), config.clock = gameinfoclock;
	SaveMachine();					// m88-custom: machine presets
	PC8801::Config cfg = config;
	PC8801::SaveConfig(&cfg, m88ini, true);
	core.Cleanup();
	delete diskmgr; diskmgr = 0;		// writes the disks back and closes them
	delete tapemgr; tapemgr = 0;
	// m88-custom: working folders of zips whose copies are unchanged are removed (zipdisk.h):
	// the drives' and the tape's
	for (int d = 0; d < 3; d++)
	{
		char* file = d < 2 ? diskinfo[d].filename : tapefile;
		std::string folder = ZipDisk::FolderOf(file);
		file[0] = 0;
		if (!folder.empty())
			ZipDisk::Release(folder);
	}
}

// ---------------------------------------------------------------------------
//	ドックモード (M88gn)
//
WinUI* WinUI::dockui = 0;

// 画面を置く四角が変わった (r が 0 なら窓いっぱい)
void WinUI::DockViewCb(void* ctx, const RECT* r)
{
	WinUI* ui = (WinUI*) ctx;
	if (!ui->dockactive && !ui->fullscreen)
		return;
	// ペインを出している間は、画面を枠の分だけ内側に置き、周りに枠を描く (M88gn)
	bool had = ui->viewframe;
	ui->viewframe = false;
	RECT in;
	if (r && !ui->fullscreen && ui->dock.VisibleBits())
	{
		int b = Max(2, int(Dpi::GetForWindow(ui->hwnd)) * 4 / 96);
		in = *r;
		InflateRect(&in, -b, -b);
		if (in.right > in.left && in.bottom > in.top)
		{
			ui->viewframe = true;
			ui->viewframerect = *r;
			ui->viewframewidth = b;
			r = &in;
		}
	}
	ui->draw.SetViewRect(r);
	if (ui->viewframe)
		ui->PaintViewFrame(GetFocus() == ui->hwnd);
	else if (had)
		InvalidateRect(ui->hwnd, 0, FALSE);
	if (r || ui->fullscreen)
		ui->draw.Resize(640, 400);
	ui->UpdateScaleFree();		// 窓の大きさ・ペイン・仕切りを動かした (M88gn)
}

// 窓のタイトルバーのメニューの「ドック」
void WinUI::DockHook(DockClient* mon, int side)
{
	if (dockui && dockui->docktoworkspace)		// m88-custom: into the Workspace window (also while full screen)
	{
		dockui->DockWorkspace().Dock(mon, side >= 4 ? side - 4 : side, side >= 4 ? DockHost::newgroup : DockHost::lastgroup);
		return;
	}
	if (!dockui || dockui->fullscreen)
		return;
	if (side >= 4)
		dockui->dock.Dock(mon, side - 4, DockHost::newgroup);	// 新しい区画に
	else
		dockui->dock.Dock(mon, side);
}

// m88-custom: a floating window is dragged by its title bar (Snap's hook; phase 1: let go). Over the panes
// under the mouse (the Workspace window's or the main window's, whichever is on top), the place it would
// take is shown as for a dragged tab, and it docks there when it's let go. Shift: just move it (no snapping
// either). Only windows that can dock (DockClient with a section), not while full screen for the main window.
// While it's dragged it stays in front, a little see-through, so the place under it shows; the place's
// mark goes under it (DockHost::DragOver)
void WinUI::FloatDragCb(HWND h, int phase)
{
	static HWND faded = 0;		// the window made see-through for this drag (WS_EX_LAYERED added here)
	if (faded && (phase == 1 || faded != h))
	{
		// opaque again before it may dock: a docked window keeps the extended style it had
		if (IsWindow(faded))
		{
			SetWindowLongPtr(faded, GWL_EXSTYLE, GetWindowLongPtr(faded, GWL_EXSTYLE) & ~WS_EX_LAYERED);
			RedrawWindow(faded, 0, 0, RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN);
		}
		faded = 0;
	}
	if (!dockui)
		return;
	DockClient* c = DockClient::FindByWindow(h);
	bool dockable = c && c->DockSection() && !c->IsDocked();
	bool can = dockable && GetKeyState(VK_SHIFT) >= 0;
	if (phase == 0 && dockable && !faded && !(GetWindowLongPtr(h, GWL_EXSTYLE) & WS_EX_LAYERED))
	{
		SetWindowLongPtr(h, GWL_EXSTYLE, GetWindowLongPtr(h, GWL_EXSTYLE) | WS_EX_LAYERED);
		SetLayeredWindowAttributes(h, 0, 200, LWA_ALPHA);
		SetWindowPos(h, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
		faded = h;
	}
	// the panes under the mouse: the Workspace window's or the main window's, whichever window is on top
	// there (DockHost::HostAt; not the main window's while full screen). Extra -> Dock panes -> Dock into
	// still says where the menu commands put a window. The mark of the one it left goes
	static DockHost* lasthost = 0;
	POINT pt;
	GetCursorPos(&pt);
	DockHost* host = DockHost::HostAt(pt);
	if (lasthost && lasthost != host)
		lasthost->DragOver(0, pt);
	lasthost = phase == 0 ? host : 0;
	if (!host)
		return;
	if (phase == 0)
		host->DragOver(can ? h : 0, pt);
	else if (can)
		host->DragDrop(h, pt);
	else
		host->DragOver(0, pt);
}

// 窓を開いた: 前にペインにあったなら、そのペインへ
void WinUI::DockShowHook(DockClient* mon)
{
	if (DockHost* l = DockHost::LoadingHost())	// m88-custom: a host bringing back its layout takes the windows it opens
	{
		l->OnShown(mon);
		return;
	}
	if (dockui && dockui->docktoworkspace)
	{
		// m88-custom: back into the Workspace window it was in (only one remembers it: DockHost::Dock;
		// IsDocked can't tell, it's still set for one closed while docked)
		for (int i = 0; i < nworkspaces; i++)
			dockui->workspace[i].OnShown(mon);
	}
	else if (dockui)
		dockui->dock.OnShown(mon);
}

// 開いているペインの組が変わった (M88gn)。窓の大きさは変えず、画面が残りの所に合わせて広がる・縮む
void WinUI::DockChangeCb(void* ctx, int oldbits, int newbits)
{
	((WinUI*) ctx)->DockChanged(oldbits, newbits);
}

void WinUI::DockChanged(int, int)
{
	if (fullscreen || !hwnd)
		return;
	if (!dockactive)
		EnterLayoutMode();
}

// 窓の大きさを自由に変えられる形にする (起動してペインを作った後。M88gn)
void WinUI::EnterLayoutMode()
{
	if (dockactive || fullscreen || !hwnd)
		return;
	layoutguard++;
	dockactive = true;
	// 今の形を読み直す (wstyle には WS_VISIBLE が無いので、そのまま書くと窓が見えなくなる)
	wstyle = (DWORD) GetWindowLongPtr(hwnd, GWL_STYLE) | WS_THICKFRAME | WS_MAXIMIZEBOX;
	SetWindowLongPtr(hwnd, GWL_STYLE, wstyle);
	draw.ChangeDisplayMode(true, (config.flags & PC8801::Config::force480) != 0, Limit(config.screenscale, 4, 1));
	SetWindowPos(hwnd, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
	dock.Layout();
	layoutguard--;
}

// 画面が表示の倍率どおりの大きさでなくなっていたら (窓の大きさを変えた・ペインを開閉した・仕切りを動かした)、Free にする
void WinUI::UpdateScaleFree()
{
	if (scalefree || layoutguard || !dockactive || fullscreen || !hwnd || IsZoomed(hwnd) || IsIconic(hwnd))
		return;
	uint w, h;
	GetClientSize(w, h);
	RECT v;
	dock.GetView(&v);
	if (v.right - v.left != int(w) || v.bottom - v.top != int(h))
		scalefree = true;
}

// ---------------------------------------------------------------------------
//	メニューバーの右の端のペインの開閉ボタン (M88gn)。ドックモードで、全画面でない間だけ出す。
//	並びは左・上・下・右。ペインの開閉・窓の有無が変わったら描き直す
//
void WinUI::UpdateDockButtons()
{
	int state = 0;
	for (int s = 0; s < 4; s++)
		state |= ((dock.IsPaneShown(s) ? 1 : 0) | (dock.HasWindows(s) ? 2 : 0)) << (s * 2);
	for (int i = 0; i < nworkspaces; i++)
		if (workspace[i].IsOpen())
			state |= 1 << (8 + i);		// m88-custom: the Workspace buttons
	if (state == dockbtnstate)
		return;
	dockbtnstate = state;
	InvalidateTitle();
}

// 子の窓のクリック: ドックモードで PC-8801 の画面の上なら、キー入力を本体の窓に戻す
LRESULT WinUI::WmParentNotify(HWND hwnd, WPARAM wp, LPARAM lp)
{
	UINT ev = LOWORD(wp);
	if (dockactive && (ev == WM_LBUTTONDOWN || ev == WM_RBUTTONDOWN || ev == WM_MBUTTONDOWN))
	{
		POINT pt = { (short) LOWORD(lp), (short) HIWORD(lp) };
		if (dock.InView(pt))
			SetFocus(hwnd);
		else
		{
			// ペインに入れた窓の上なら、その窓にキー入力を移す (M88gn)。テープの窓は入力を取らない作りなので除く
			POINT sp = pt;
			ClientToScreen(hwnd, &sp);
			for (HWND w = WindowFromPoint(sp); w && w != hwnd; w = GetParent(w))
			{
				DockClient* c = DockClient::FindByWindow(w);
				if (c)
				{
					const char* sec = c->DockSection();
					if (c->IsDocked() && !(sec && !lstrcmp(sec, "TapeWindow")) && GetFocus() != w && !IsChild(w, GetFocus()))
						SetFocus(w);
					break;
				}
			}
		}
	}
	return DefWindowProc(hwnd, WM_PARENTNOTIFY, wp, lp);
}

// ---------------------------------------------------------------------------
//	WinUI::InitWindow
//	M88 の窓作成
//
bool WinUI::InitWindow(int nwinmode)
{
	WNDCLASS wcl;
	static const char* szwinname = "M88p2 WinUI";
 
	wcl.hInstance = hinst;
	wcl.lpszClassName = szwinname;
	wcl.lpfnWndProc = WNDPROC((void*)(WinProcGate));
	wcl.style = 0;
	wcl.hIcon = LoadIcon(hinst, MAKEINTRESOURCE(IDI_ICON_M88));
	wcl.hCursor = LoadCursor(NULL, IDC_ARROW);
	wcl.cbClsExtra = 0;
	wcl.cbWndExtra = 0;
//	wcl.hbrBackground = (HBRUSH) GetStockObject(BLACK_BRUSH);
	wcl.hbrBackground = (HBRUSH) GetStockObject(NULL_BRUSH);
	wcl.lpszMenuName = MAKEINTRESOURCE(IDR_MENU_M88);

	accel = LoadAccelerators(hinst, MAKEINTRESOURCE(IDR_ACC_M88UI));
	accelnoalt = LoadAccelerators(hinst, MAKEINTRESOURCE(IDR_ACC_M88UI_NOALT));
	appswallow = 0;
	appsalone = false;
	debugswallow = 0;

	if (!RegisterClass(&wcl)) 
		return false;

	wstyle = WS_CAPTION | WS_OVERLAPPED | WS_SYSMENU | WS_MINIMIZEBOX;

	hwnd = CreateWindowEx(
		WS_EX_ACCEPTFILES,// | WS_EX_LAYERED,
		szwinname,
		"M88-Custom",
		wstyle,
		CW_USEDEFAULT,		// x
		CW_USEDEFAULT,		// y
		640,				// w
		400,				// h
		NULL,
		NULL,
		hinst,
		(LPVOID)this
		);
	hmenumain = hwnd ? GetMenu(hwnd) : 0;
	if (hwnd)
		SetProp(hwnd, "M88gnMainMenu", (HANDLE) hmenumain);	// デバッグの窓が本体のメニューの字を読むため (M88gn)
	if (hwnd)
	{
		Lang::TranslateMenu(hmenumain, true);		// m88-custom: the menu in the UI language
		Lang::Listen(hwnd);
	}
	Snap::SetMain(hwnd);			// m88-custom: a snap target, and the windows snapped to it can follow
	Snap::SetDragHook(FloatDragCb);	// m88-custom: drag a floating window onto the panes' tabs to dock it
	if (hwnd)
	{
		// タイトルの段 (M88gn): メニューバーは使わず、Windows のタイトルバーを無くす
		SetMenu(hwnd, 0);
		SetWindowPos(hwnd, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
	}
	// ドックモード (M88gn)
	dockui = this;
	SetRectEmpty(&dockrect);
	dockbtnstate = -1;
	Theme::Load();		// テーマ (M88gn)
	dock.Init(hwnd, hinst);
	dock.SetViewCallback(DockViewCb, this);
	dock.SetChangeCallback(DockChangeCb, this);
	for (int i = 0; i < nworkspaces; i++)	// m88-custom: Extra -> Workspace window (and 2); the Dock items go there unless [Workspace] DockInto=1
		workspace[i].Init(hwnd, hinst, i + 1);
	PC8801::Workspace::LoadLastUsed(workspace, nworkspaces);
	docktoworkspace = GetPrivateProfileInt("Workspace", "DockInto", 0, PC8801::GetM88IniPath()) == 0;
	dockactive = false;
	viewframe = false;
	viewframewidth = 0;
	layoutguard = 0;
	scalefree = false;
	DockClient::dockhook = DockHook;
	DockClient::showhook = DockShowHook;

//	SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 0xc0, LWA_ALPHA);
	
	if (!draw.Init0(hwnd))
		return false;

	clipmode = 0;
	guimodebymouse = false;
	cursorhidden = false;
	cursorpos.x = cursorpos.y = -1;
	wheelacc = 0;

	return true;
}

// ---------------------------------------------------------------------------
// ウインドウ位置の保存/復帰
//
void WinUI::SaveWindowPosition()
{
	WINDOWPLACEMENT wp; 
	wp.length = sizeof(WINDOWPLACEMENT);
	::GetWindowPlacement( hwnd, &wp );
	config.winposx = wp.rcNormalPosition.left;
	config.winposy = wp.rcNormalPosition.top;
	// m88-custom: in full screen the window covers the monitor, so keep the place it had before
	// (dockrect is in screen coordinates, rcNormalPosition in work-area coordinates)
	if (fullscreen && dockrect.right > dockrect.left)
	{
		MONITORINFO mi = { sizeof(mi) };
		int dx = 0, dy = 0;
		if (GetMonitorInfo(MonitorFromRect(&dockrect, MONITOR_DEFAULTTONEAREST), &mi))
			dx = mi.rcWork.left - mi.rcMonitor.left, dy = mi.rcWork.top - mi.rcMonitor.top;
		config.winposx = dockrect.left - dx;
		config.winposy = dockrect.top - dy;
	}
	// Window scale の Free と、そのときの窓の大きさ (M88gn。全画面の間は全画面の前の大きさ)
	const char* ini = PC8801::GetM88IniPath();
	WritePrivateProfileString("M88p2 for Windows", "ScreenScaleFree", scalefree ? "1" : "0", ini);
	RECT nr = wp.rcNormalPosition;
	if (fullscreen && dockrect.right > dockrect.left)
		nr = dockrect;
	if (nr.right > nr.left && nr.bottom > nr.top)
	{
		char buf[16];
		wsprintf(buf, "%d", int(nr.right - nr.left));	WritePrivateProfileString("M88p2 for Windows", "WindowWidth", buf, ini);
		wsprintf(buf, "%d", int(nr.bottom - nr.top));	WritePrivateProfileString("M88p2 for Windows", "WindowHeight", buf, ini);
	}
}

void WinUI::LoadWindowPosition()
{
	if (config.flag2 & Config::saveposition) {
		WINDOWPLACEMENT wp;
	    wp.length = sizeof(WINDOWPLACEMENT);
		::GetWindowPlacement( hwnd, &wp );

		LONG winw, winh;
		winw = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
		winh = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;

		wp.rcNormalPosition.top = config.winposy;
		wp.rcNormalPosition.bottom = config.winposy + winh;
		wp.rcNormalPosition.left = config.winposx;
		wp.rcNormalPosition.right = config.winposx + winw;
		// m88-custom: the window isn't shown yet. Keep it hidden, so the ShowWindow(SW_SHOWDEFAULT)
		// that follows shows it the way the launcher asked (SW_SHOWNOACTIVATE leaves the focus alone)
		if (!IsWindowVisible(hwnd))
			wp.showCmd = SW_HIDE;
		SetWindowPlacement( hwnd, &wp );
	}
}

// ---------------------------------------------------------------------------
//	WinUI::Main
//	メッセージループ
//
int WinUI::Main(const char* cmdline)
{
	hmenudbg = 0;
	hmenudebugbar = 0;		// m88-custom: DebugMenu
	debugbarpos = 0;
	debugbartext[0] = 0;
	if (InitM88(cmdline))
	{
		timerid = ::SetTimer(hwnd, 1, 1000, 0);
		::SetTimer(hwnd, 2, 100, 0);
		n80ready = true;
		if (!n80cmdline.empty())
			LoadMemoryImage(n80cmdline.c_str());		// m88-custom: from the command line, after the start-up reset
		if (!snapcmdline.empty())
			DropSnapshot(snapcmdline.c_str());		// m88-custom: the same for a snapshot

		// m88-custom: show the window the way the launcher asked. SW_SHOWDEFAULT alone isn't enough:
		// the drawing child's ShowWindow has used up the launcher's show mode by now, so a launch
		// with SW_SHOWNOACTIVATE still took the focus
		{
			STARTUPINFOA si;
			si.cb = sizeof(si);
			GetStartupInfoA(&si);
			int show = (si.dwFlags & STARTF_USESHOWWINDOW) && si.wShowWindow != SW_HIDE ? si.wShowWindow : SW_SHOWDEFAULT;
			ShowWindow(hwnd, show);
		}
		UpdateWindow(hwnd);
		::SetTimer(hwnd, 13, 200, 0);		// ドックモードのタブ・メニューの帯 (M88gn)
		layoutguard++;
		dock.SetEnabled(true);			// ペイン (M88gn)。前にペインにあった窓を開いて入れる
		EnterLayoutMode();
		dock.LoadLayout();
		// 窓の大きさ: Free なら前の大きさ、そうでなければ画面が倍率どおりになる大きさ (ペインの分も足す)
		{
			const char* ini = PC8801::GetM88IniPath();
			int ww = GetPrivateProfileInt("M88p2 for Windows", "WindowWidth", 0, ini);
			int wh = GetPrivateProfileInt("M88p2 for Windows", "WindowHeight", 0, ini);
			if (scalefree && ww > 0 && wh > 0)
				SetWindowPos(hwnd, 0, 0, 0, ww, wh, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
			else
				ResizeWindow(640, 400);
		}
		layoutguard--;
		UpdateDockButtons();
		for (int i = 0; i < nworkspaces; i++)
			workspace[i].Startup();		// m88-custom: open at exit, open again (with its windows)
		// API (M88gn): 設定でオンなら待ち受ける
		apimanualpause = false;
		apistopvalid = false;
		apievents = false;
		apieventcap = 1024;
		apieventseq = 0;
		apisteprest = 0;
		apistepcpu = PC8801::Debugger::cpu_main;
		apistepdeadline = 0;
		apistepskipset = apistepskipold = false;
		ApiLoadSettings();
		ApiApply();
		ShowWelcome(true);				// m88-custom: once, on the first start with this M88.ini
//		core.ActivateMouse(true);
	}
	else
	{
		ReportError();
		PostQuitMessage(1);
	}

	MSG msg;
	while (GetMessage(&msg, NULL, 0, 0))
	{
		if (winconfig.ProcMsg(msg))
		{
			if (!winconfig.IsOpen())
				SetGUIFlag(false);
			continue;
		}

		// m88-custom: Alt+Enter in a window M88's main window owns (a Workspace window, a floating window)
		// switches full screen too. The accelerator below only works for the main window and its children,
		// so with a Workspace window active it did nothing
		if (msg.message == WM_SYSKEYDOWN && msg.wParam == VK_RETURN && (msg.lParam & 0x40000000)
			&& !(config.flag2 & Config::appshortcut))
			continue;		// a held Alt+Enter switches once (its repeats would switch back and forth)
		if (msg.message == WM_SYSKEYDOWN && msg.wParam == VK_F2 && (msg.lParam & 0x40000000)
			&& !(config.flag2 & Config::appshortcut))
			continue;		// and a held Alt+F2 takes one screenshot
		if (msg.message == WM_SYSKEYDOWN && msg.wParam == VK_RETURN && (msg.lParam & 0x20000000) && msg.hwnd
			&& !(config.flag2 & Config::appshortcut))
		{
			HWND root = GetAncestor(msg.hwnd, GA_ROOT);
			// (a window in one of the main window's panes is a child of it: the accelerator sent the command
			// to that window, which dropped it. The main window takes the same path, so every window switches alike)
			if (root && (root == hwnd || GetWindow(root, GW_OWNER) == hwnd))
			{
				if (!(msg.lParam & 0x40000000))		// (not again while it repeats)
					SendMessage(hwnd, WM_COMMAND, IDM_TOGGLEDISPLAY, 0);
				continue;
			}
		}

		// ショートカット: Alt (Windows のアクセラレーター) か、アプリケーションキー (AppShortcut)
		if (faq.ProcMsg(msg))		// m88-custom: its own keys (Tab, Esc, the search box with the IME)
			continue;
		if (AppShortcut(msg) || DebugKey(msg) || DebugWindowsKey(msg))
			continue;
		if (!TranslateAccelerator(msg.hwnd, (config.flag2 & Config::appshortcut) ? accelnoalt : accel, &msg))
		{
			if ((msg.message == WM_SYSKEYDOWN || msg.message == WM_SYSKEYUP)
				&& !(config.flags & Config::suppressmenu))
				TranslateMessage(&msg);
			else if (diskbrowser.TakesText(msg.hwnd))
				TranslateMessage(&msg);		// m88-custom: the disk browser's filter gets WM_CHAR and the IME (Japanese input)
		}
		DispatchMessage(&msg);
	}

	OPNIF* opn = core.GetOPN1();
	if (opn)
		opn->Reset();
	CleanupM88();
	statusdisplay.Cleanup();
	return (int)msg.wParam;
}

// ---------------------------------------------------------------------------
//	WinUI::WinProc
//	メッセージハンドラ
//
#define PROC_MSG(msg, func)		case (msg): ret = (func)(hwnd, wp, lp); break

LRESULT WinUI::WinProc(HWND hwnd, UINT umsg, WPARAM wp, LPARAM lp)
{
	LRESULT ret;
	if (TitleMessage(hwnd, umsg, wp, lp, &ret))		// タイトルの段 (M88gn)
		return ret;
	keyif.Disable(true);

	switch (umsg)
	{
	PROC_MSG(WM_COMMAND,			WmCommand);
	PROC_MSG(WM_PAINT,				WmPaint);
	PROC_MSG(WM_CREATE,				WmCreate);
	PROC_MSG(WM_DESTROY,			WmDestroy);
	PROC_MSG(WM_CLOSE,				WmClose);
	PROC_MSG(WM_TIMER,				WmTimer);
	PROC_MSG(WM_ACTIVATE,			WmActivate);
	PROC_MSG(WM_PALETTECHANGED,		WmPaletteChanged);
	PROC_MSG(WM_QUERYNEWPALETTE,	WmQueryNewPalette);
	PROC_MSG(WM_INITMENU,			WmInitMenu);
	PROC_MSG(WM_M88_LANGCHANGED,	WmLangChanged);		// m88-custom
	PROC_MSG(WM_KEYUP,				WmKeyUp);
	PROC_MSG(WM_KEYDOWN,			WmKeyDown);
	PROC_MSG(WM_SYSKEYUP,			WmSysKeyUp);
	PROC_MSG(WM_SYSKEYDOWN,			WmSysKeyDown);
	PROC_MSG(WM_SIZE,				WmSize);
	PROC_MSG(WM_DPICHANGED,			WmDpiChanged);
	PROC_MSG(WM_GETDPISCALEDSIZE,	WmGetDpiScaledSize);
	PROC_MSG(WM_MOVE,				WmMove);
	PROC_MSG(WM_DRAWITEM,			WmDrawItem);
	PROC_MSG(WM_MEASUREITEM,		WmMeasureItem);
	PROC_MSG(WM_ENTERMENULOOP,		WmEnterMenuLoop);
	PROC_MSG(WM_EXITMENULOOP,		WmExitMenuLoop);
	PROC_MSG(WM_SYSCOMMAND,			WmSysCommand);	// m88-custom
	PROC_MSG(WM_DISPLAYCHANGE,		WmDisplayChange);
	PROC_MSG(WM_DROPFILES,			WmDropFiles);
	PROC_MSG(WM_LBUTTONDOWN,		WmLButtonDown);
	PROC_MSG(WM_LBUTTONUP,			WmLButtonUp);
	PROC_MSG(WM_RBUTTONDOWN,		WmRButtonDown);
	PROC_MSG(WM_RBUTTONUP,			WmRButtonUp);
	PROC_MSG(WM_MBUTTONDOWN,		WmMButtonDown);		// m88-custom
	PROC_MSG(WM_INPUT,				WmInput);			// m88-custom
	PROC_MSG(WM_CONTEXTMENU,		WmContextMenu);
	PROC_MSG(WM_ENTERSIZEMOVE,		WmEnterSizeMove);
	PROC_MSG(WM_EXITSIZEMOVE,		WmExitSizeMove);
	PROC_MSG(WM_M88_SENDKEYSTATE,	M88SendKeyState);
	PROC_MSG(WM_M88_APPLYCONFIG,	M88ApplyConfig);
	PROC_MSG(WM_M88_CHANGEDISPLAY,	M88ChangeDisplay);
	PROC_MSG(WM_M88_CHANGEVOLUME,	M88ChangeVolume);
	PROC_MSG(WM_M88_CLIPCURSOR,		M88ClipCursor);
	PROC_MSG(WM_M88_TAPERECORD,		M88TapeNotify);
	PROC_MSG(WM_M88_DISKREFUSED,	M88DiskRefused);		// m88-custom
	case WM_M88_TAPEEDIT:			// テープの窓の一覧の右クリック (M88gn)
		TapeEdit(int(wp), int(lp));
		ret = 0;
		break;
	PROC_MSG(WM_M88_DEBUGBREAK,		M88DebugBreak);
	PROC_MSG(WM_M88_API,			M88Api);
	PROC_MSG(WM_M88_STATUSMENU,		M88StatusMenu);
	case WM_CTLCOLORSTATIC:
		// 知らせの色 (黄色の地に黒い字)
		if (hoverlay && (HWND) lp == hoverlay)
		{
			SetTextColor((HDC) wp, RGB(0, 0, 0));
			SetBkColor((HDC) wp, RGB(255, 236, 140));
			ret = (LRESULT) overlaybrush;
		}
		else
			ret = DefWindowProc(hwnd, umsg, wp, lp);
		break;
	PROC_MSG(WM_MOUSEMOVE,			WmMouseMove);
	PROC_MSG(WM_MOUSEWHEEL,			WmMouseWheel);
	PROC_MSG(WM_SETCURSOR,			WmSetCursor);
	PROC_MSG(WM_PARENTNOTIFY,		WmParentNotify);
	PROC_MSG(WM_SETFOCUS,			WmSetFocus);
	PROC_MSG(WM_KILLFOCUS,			WmKillFocus);
	
	default:
		ret = DefWindowProc(hwnd, umsg, wp, lp);
	}
	keyif.Disable(false);
	return ret;
}

LRESULT CALLBACK WinUI::WinProcGate(HWND hwnd, UINT umsg, WPARAM wparam, LPARAM lparam)
{
	WinUI *ui;

	if( umsg == WM_CREATE ) {
		ui = (WinUI*)((LPCREATESTRUCT)lparam)->lpCreateParams;
		if (ui) {
			::SetWindowLongPtr( hwnd, GWLP_USERDATA, (LONG_PTR)ui );
		}
	} else {
		ui = (WinUI*)::GetWindowLongPtr( hwnd, GWLP_USERDATA );
	}

	if (ui) {
		return ui->WinProc(hwnd, umsg, wparam, lparam);
	}

	// m88-custom: the drawers' child windows over the picture (D3D11, D2D) share this class but have no
	// WinUI, so their clicks were lost: the PC-8801 mouse's buttons, the middle-button toggle and the
	// left click that takes the mouse back. Hand the buttons to the WinUI window they sit on
	if (umsg >= WM_LBUTTONDOWN && umsg <= WM_MBUTTONDBLCLK)
	{
		for (HWND w = ::GetParent(hwnd); w; w = ::GetParent(w))
		{
			WinUI* owner = (WinUI*) ::GetWindowLongPtr(w, GWLP_USERDATA);
			char cls[32];
			if (owner && ::GetClassNameA(w, cls, sizeof(cls)) && !lstrcmpA(cls, "M88p2 WinUI"))
			{
				POINT pt = { (short) LOWORD(lparam), (short) HIWORD(lparam) };
				::MapWindowPoints(hwnd, w, &pt, 1);
				return owner->WinProc(w, umsg, wparam, MAKELPARAM(pt.x, pt.y));
			}
		}
	}
	return ::DefWindowProc( hwnd, umsg, wparam, lparam );
}

// ---------------------------------------------------------------------------
//	WinUI::M88SendKeyState
//
inline LRESULT WinUI::M88SendKeyState(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	uint8* dest = reinterpret_cast<uint8*>(wparam);
	GetKeyboardState(dest);
	SetEvent((HANDLE) lparam);
	return 0;
}

//	m88-custom: F12 is Reset, or with "F12 を Reset とする" off the key F12Type names (M88 kai: 3 keypad =,
//	6 keypad ',', 2 mouse and 4 CapsLock on the key's release, others COPY). F11 is STOP, or with F11Type 2-4 an action taken when the key is released
static uint F12Key(const PC8801::Config& config)
{
	return config.f12type == 3 ? 0x92 : config.f12type == 6 ? VK_SEPARATOR : VK_F12;
}

inline LRESULT WinUI::WmKeyDown(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	uint vk = (uint) wparam;
	if (!(lparam & 0x40000000) && vk != VK_CONTROL)
		appsalone = vk == VK_APPS;		// m88-custom: Ctrl+Apps, see WmKeyUp
	if (vk == VK_F12)
	{
		if (!(config.flags & Config::disablef12reset))
			return 0;
		if (config.f12type == 2 || config.f12type == 4)
			return 0;				// m88-custom: Mouse and CapsLock, on the key's release
		vk = F12Key(config);
	}
	if (vk == VK_F11 && config.f11type >= 2)
		return 0;
	keyif.KeyDown(vk, (uint32) lparam);
	return 0;
}

inline LRESULT WinUI::WmKeyUp(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	uint vk = (uint) wparam;
	// m88-custom: the Apps key on its own, when it goes up with no other key since it went down (M88 kai).
	// Ctrl+Apps switches Romaji input; Apps does what APPType says (1 4/8 MHz, 2 100%/400% speed) and
	// Shift+Apps the other one (with APPType 0, Shift+Apps switches the clock, as in M88 kai)
	if (vk == VK_APPS && appsalone)
	{
		appsalone = false;
		keyif.KeyUp(vk, (uint32) lparam);
		if (GetKeyState(VK_CONTROL) < 0)
			ToggleRomaji();
		else
			AppsKey(GetKeyState(VK_SHIFT) < 0 ? (config.apptype == 1 ? 2 : 1) : config.apptype);
		return 0;
	}
	if (vk == VK_F12)
	{
		if (!(config.flags & Config::disablef12reset))
		{
			Reset();
			return 0;
		}
		if (config.f12type == 2)
		{
			ToggleMouse(GetKeyState(VK_SHIFT) < 0);		// m88-custom: Shift+F12 turns it on as a joystick
			return 0;
		}
		if (config.f12type == 4)
		{
			// m88-custom: CapsLock (M88 kai F12Type 4): flip the PC-8801's CAPS
			keyif.ToggleCaps();
			statusdisplay.Show(80, 2000, keyif.CapsOn() ? "CAPS ON" : "CAPS OFF");
			return 0;
		}
		vk = F12Key(config);
	}
	if (vk == VK_F11 && config.f11type >= 2)
	{
		F11Action();
		return 0;
	}
	keyif.KeyUp(vk, (uint32) lparam);
	return 0;
}

inline LRESULT WinUI::WmSysKeyDown(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	// m88-custom: MouseOperationType 1: Alt frees the cursor, for the menus and other windows
	if (wparam == VK_MENU && mousecaptured && config.mouseoptype == 1 && !(lparam & 0x40000000))
	{
		mousealtfree = true;
		UpdateMouse(true);
	}
	if (config.flags & Config::suppressmenu)
	{
		keyif.KeyDown((uint) wparam, (uint32) lparam);
		return 0;
	}
	return DefWindowProc(hwnd, WM_SYSKEYDOWN, wparam, lparam);
}


inline LRESULT WinUI::WmSysKeyUp(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	if (config.flags & Config::suppressmenu)
	{
		keyif.KeyUp((uint) wparam, (uint32) lparam);
		return 0;
	}
	return DefWindowProc(hwnd, WM_SYSKEYUP, wparam, lparam);
}

// ---------------------------------------------------------------------------
//	WinUI::WmActivate
//	WM_ACTIVATE ハンドラ
//
LRESULT WinUI::WmActivate(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	bool prevbg = background;
	background = LOWORD(wparam) == WA_INACTIVE;
	
	if (!HIWORD(wparam))
	{
		draw.RequestPaint();
	}
	
	keyif.Activate(!background);
	draw.QueryNewPalette(background);
	if (prevbg != background)
	{
		M88ClipCursor(hwnd, background ? CLIPCURSOR_RELEASE : -CLIPCURSOR_RELEASE, 0);
		draw.SetGUIFlag(background);
		if (background)
			mousealtfree = false;
		UpdateMouse(false);		// m88-custom: the PC-8801 mouse lets go when the window does, and comes back a moment after
	}
	snapshotchanged = true;
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::WmQueryNewPalette
//	WM_QUERYNEWPALETTE ハンドラ
//
LRESULT WinUI::WmQueryNewPalette(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	draw.QueryNewPalette(background);
	return 1;
}

// ---------------------------------------------------------------------------
//	WinUI::WmPaletteChanged
//	WM_PALETTECHANGED ハンドラ
//
LRESULT WinUI::WmPaletteChanged(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	if ((HWND) wparam != hwnd)
	{
		draw.QueryNewPalette(background);
		return 1;
	}
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::WmCommand
//	WM_COMMAND ハンドラ
//
LRESULT WinUI::WmCommand(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	uint wid = LOWORD(wparam);
	// m88-custom: Control -> Machine
	if (wid >= IDM_MACHINE_FIRST && int(wid) < IDM_MACHINE_FIRST + Machine::Total())
	{
		SelectMachine(wid - IDM_MACHINE_FIRST);
		return 0;
	}
	if (wid == IDM_MACHINE_CUSTOM)
	{
		SelectMachine(Machine::custom);
		return 0;
	}
	if (wid >= IDM_LAYOUT_PLAY && wid <= IDM_LAYOUT_LAST)		// m88-custom: Extra -> Layouts
	{
		LayoutCommand(wid);
		return 0;
	}
	if (wid >= IDM_SHADER_1 && wid < IDM_SHADER_1 + Config::shadermax)
	{
		// m88-custom: a shader preset (the Display panel's Shader row)
		if (config.shaderlist[wid - IDM_SHADER_1][0])
		{
			config.shadersel = wid - IDM_SHADER_1 + 1;
			SetCrtFilter();
		}
		return 0;
	}
	switch (wid)
	{
	case IDM_SHADER_OFF:		// m88-custom
		config.shadersel = 0;
		SetCrtFilter();
		break;

	case IDM_SHADER_NEXT:		// m88-custom: the next preset in the list, then none
		{
			int s = config.shadersel;
			do
				s = (s + 1) % (Config::shadermax + 1);
			while (s > 0 && !config.shaderlist[s - 1][0]);
			config.shadersel = s;
			SetCrtFilter();
			char name[Config::shaderpathlen];
			RAShader::DisplayName(config.ShaderPreset(), name, sizeof(name));
			statusdisplay.Show(100, 2500, "Shader: %s", s ? name : "off");
		}
		break;

	case IDM_SHADER_LIST:		// m88-custom: Options -> Shader
		winconfig.SelectShaderPage();
		SetGUIFlag(true);
		PublishMachineROMs();		// m88-custom: the machine list marks presets by their ROMs
		winconfig.Show(hinst, hwnd, &config);
		break;

	case IDM_EXIT:
		PostMessage(hwnd, WM_CLOSE, 0, 0);
		break;

	case IDM_RESET:
		Reset();
		break;

	case IDM_WP_1:					// m88-custom: Drive N -> Write-protect
	case IDM_WP_2:
		ToggleWriteProtect(wid == IDM_WP_2 ? 1 : 0);
		break;

	case IDM_EJECT_1:				// m88-custom
	case IDM_EJECT_2:
		{
			int dr = wid == IDM_EJECT_2 ? 1 : 0;
			if (EjectDisk(dr))
				statusdisplay.Show(50, 2000, "Drive %d: ejected", dr + 1);
		}
		break;

	case IDM_EJECT_ALL:				// m88-custom
		{
			bool e1 = EjectDisk(0), e2 = EjectDisk(1);
			if (e1 || e2)
				statusdisplay.Show(50, 2000, e1 && e2 ? "Drives 1 and 2: ejected" : "Drive %d: ejected", e1 ? 1 : 2);
		}
		break;

	case IDM_POWEROFF:			// m88-custom
		PowerOff();
		break;

	case IDM_POWERCYCLE:		// 電源の入れ直し (M88gn)
		PowerCycle(true);
		break;

	// m88-custom: Control -> Speed picks one of normal, Burst (fast-forward) and full speed (no wait)
	case IDM_SPEED_NORMAL:
	case IDM_SPEED_BURST:
	case IDM_SPEED_FULL:
		config.flags &= ~(Config::cpuburst | Config::fullspeed);
		if (wid == IDM_SPEED_BURST)
			config.flags |= Config::cpuburst;
		else if (wid == IDM_SPEED_FULL)
			config.flags |= Config::fullspeed;
		ApplyConfig();
		break;

	// m88-custom: what F11 and F12 do (M88 kai F11Type / F12Type)
	case IDM_F11_STOP:		config.f11type = 0;	break;
	case IDM_F11_PAUSE:		config.f11type = 2;	break;
	case IDM_F11_NOWAIT:	config.f11type = 3;	break;
	case IDM_F11_BURST:		config.f11type = 4;	break;

	case IDM_F12_RESET:
		config.flags &= ~Config::disablef12reset;
		ApplyConfig();
		break;

	case IDM_F12_COPY:
	case IDM_F12_EQUAL:
	case IDM_F12_COMMA:
	case IDM_F12_MOUSE:
	case IDM_F12_CAPS:
		config.flags |= Config::disablef12reset;
		config.f12type = wid == IDM_F12_EQUAL ? 3 : wid == IDM_F12_COMMA ? 6 : wid == IDM_F12_MOUSE ? 2
			: wid == IDM_F12_CAPS ? 4 : 0;
		ApplyConfig();
		break;

	// m88-custom: the PC-8801 mouse
	case IDM_MOUSE_ENABLE:
		ToggleMouse((config.flags & Config::mousejoymode) != 0);
		break;

	case IDM_MOUSE_JOY:
		config.flags ^= Config::mousejoymode;
		ApplyConfig();
		break;

	case IDM_MOUSE_FREE:
		config.mousefree = !config.mousefree;
		if (mousecaptured)
			CaptureMouse(false);		// again in the new way
		ApplyConfig();
		break;

	case IDM_MOUSE_ALTFREE:
		config.mouseoptype = !config.mouseoptype;
		break;

	// m88-custom: how far the mouse moves before a direction counts, as a joystick (was the slider in Configure)
	case IDM_MOUSE_SENSE_1: case IDM_MOUSE_SENSE_2: case IDM_MOUSE_SENSE_3: case IDM_MOUSE_SENSE_4: case IDM_MOUSE_SENSE_5:
	case IDM_MOUSE_SENSE_6: case IDM_MOUSE_SENSE_7: case IDM_MOUSE_SENSE_8: case IDM_MOUSE_SENSE_9: case IDM_MOUSE_SENSE_10:
		config.mousesensibility = wid - IDM_MOUSE_SENSE_1 + 1;
		ApplyConfig();
		break;

	case IDM_4MHZ:
		this->config.clock = 40;
		Reset();
		break;

	case IDM_8MHZ:
		this->config.clock = 80;
		Reset();
		break;

	case IDM_N88V1:
		SelectBASICMode(Config::N88V1);
		Reset();
		break;

	case IDM_N88V1H:
		SelectBASICMode(Config::N88V1H);
		Reset();
		break;

	case IDM_N88V2:
		SelectBASICMode(Config::N88V2);
		Reset();
		break;

	case IDM_N88V2CD:
		SelectBASICMode(Config::N88V2CD);
		Reset();
		break;

	case IDM_NMODE:
		SelectBASICMode(Config::N80);
		Reset();
		break;

	case IDM_N80MODE:
		SelectBASICMode(Config::N802);
		Reset();
		break;

	case IDM_N80V2MODE:
		SelectBASICMode(Config::N80V2);
		Reset();
		break;

	case IDM_DRIVE_1:
	case IDM_CHANGEIMAGE_1:
		ChangeDiskImage(hwnd, 0);
		break;

	case IDM_DRIVE_2:
	case IDM_CHANGEIMAGE_2:
		ChangeDiskImage(hwnd, 1);
		break;

	case IDM_NEWDISK_1:
		NewDiskImage(0);
		break;

	case IDM_NEWDISK_2:
		NewDiskImage(1);
		break;

	case IDM_NEWDISK_NONE:
		NewDiskImage(-1);
		break;

	case IDM_TAPE_NEW:
		NewTapeImage();
		break;

	case IDM_BOTHDRIVE:
		if (DiskMounted(1))
			core.FDDMechSound(false);
		diskmgr->Unmount(1);
		OpenDiskImage(1, 0, 0, 0, false);
		ChangeDiskImage(hwnd, 0);
		break;

	case IDM_ABOUTM88:
		SetGUIFlag(true);
		M88About().Show(hinst, hwnd);
		SetGUIFlag(false);
		break;

	case IDM_ROMIDENT:				// m88-custom: Extra -> Find BIOS Files
		SetGUIFlag(true);
		{
			if (OfferMoveROMs())	// it reads them where they are now, in bios
			{
				int n = MultiByteToWideChar(CP_ACP, 0, biosdir, -1, 0, 0);
				std::wstring w(n > 0 ? n - 1 : 0, 0);
				if (n > 1)
					MultiByteToWideChar(CP_ACP, 0, biosdir, -1, &w[0], n);
				romidentstart.assign(1, w);
			}
			RomIdentDialog ri;
			ri.startpaths.swap(romidentstart);
			ri.Show(hinst, hwnd, biosdir);
			SetGUIFlag(false);
			ROMsInstalled(ri.touched);
		}
		break;

	case IDM_FAQ:					// m88-custom: Extra -> FAQ
		faq.Show(hinst, hwnd);
		break;

	case IDM_WELCOME:				// m88-custom: Extra -> Welcome
		ShowWelcome(false);
		break;

	case IDM_ADDONS:				// m88-custom: Extra -> Add-ons
		SetGUIFlag(true);
		AddonsDialog().Show(hinst, hwnd, biosdir, &core.GetAddons());
		SetGUIFlag(false);
		break;

	case IDM_CONFIG:
		SetGUIFlag(true);
		PublishMachineROMs();		// m88-custom: the machine list marks presets by their ROMs
		winconfig.Show(hinst, hwnd, &config);
		break;

	case IDM_TOGGLEDISPLAY:
		ToggleDisplayMode();
		break;

	case IDM_SHOWMENU:
		// キーボードでメニューを出す (メニューバーを隠していると、ほかにはマウスの右クリックしかない)。
		// 窓の中の左上 1/3 の所に出す (サブメニューが右下に開けるように)。項目は ↓ や下線の字で選ぶ
		if (TitleActive() && !HideMenuBar())
		{
			int first = TitleMenuByMnemonic('c');
			PostMessage(hwnd, WM_M88_TITLEMENU, first >= 0 ? first : 0, 1);
		}
		else
		{
			RECT r;
			GetClientRect(hwnd, &r);
			POINT pt = { r.right / 3, r.bottom / 3 };
			ClientToScreen(hwnd, &pt);
			ShowFullScreenMenu(pt.x, pt.y);
		}
		break;

	case IDM_FULLHIDEMENU:
		config.fullhidemenu = !config.fullhidemenu;
		if (fullscreen)
			ApplyFullScreenMenu();
		break;

	case IDM_WINDOW_TOPMOST:		// m88-custom: M88 kai's WindowForeground
		config.topmost = !config.topmost;
		ApplyTopmost();
		break;

	case IDM_CHANGEKEY:				// m88-custom: M88 kai's ChangeKey
		if (keyif.HasKeyMap())
		{
			config.changekey = !config.changekey;
			keyif.ApplyConfig(&config);
		}
		break;

	case IDM_ROMAJI:				// m88-custom: M88 kai's Romaji input
		ToggleRomaji();
		break;

	case IDM_CAPSLOCK:				// m88-custom: M88 kai's Caps lock / Kana lock
		keyif.ToggleCapsLock();
		break;

	case IDM_KANALOCK:
		keyif.ToggleKanaLock();
		break;

	case IDM_APP_CLOCK:				// m88-custom: M88 kai's APPType: each item switches its own action on or off
		config.apptype = config.apptype == 1 ? 0 : 1;
		break;

	case IDM_APP_SPEED:
		config.apptype = config.apptype == 2 ? 0 : 2;
		break;

	case IDM_WINDOW_MAXFULL:		// m88-custom: M88 kai's MaximizeButton
		config.maximizefull = !config.maximizefull;
		break;

	case IDM_WINDOW_SNAP:			// m88-custom: floating windows snap while dragged
		config.snapwindows = !config.snapwindows;
		Snap::SetOptions(config.snapwindows != 0, config.snapfollow != 0, config.snapgap);
		break;

	case IDM_WINDOW_SNAPFOLLOW:		// m88-custom: the windows snapped to M88 move with it
		config.snapfollow = !config.snapfollow;
		Snap::SetOptions(config.snapwindows != 0, config.snapfollow != 0, config.snapgap);
		break;

	case IDM_FULLFIT_FIT:			// m88-custom: M88 kai's FullWindow
	case IDM_FULLFIT_HALF:
	case IDM_FULLFIT_WHOLE:
		config.fullwindow = wid == IDM_FULLFIT_HALF ? 2 : wid == IDM_FULLFIT_WHOLE ? 3 : 0;
		draw.SetFitStep(fullscreen ? config.fullwindow : 0);
		break;

	case IDM_LOADN80:				// m88-custom: Control -> Load memory image (.n80)
		{
			char file[MAX_PATH] = "";
			OPENFILENAME ofn;
			memset(&ofn, 0, sizeof(ofn));
			ofn.lStructSize = sizeof(ofn);
			ofn.hwndOwner = hwnd;
			ofn.lpstrFilter = "Memory images (*.n80, *.zip, *.7z)\0*.n80;*.zip;*.7z\0All files (*.*)\0*.*\0";
			ofn.lpstrFile = file;
			ofn.nMaxFile = MAX_PATH;
			ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
			ofn.lpstrTitle = "Load memory image";
			SetGUIFlag(true);
			bool ok = !!GetOpenFileName(&ofn);
			SetGUIFlag(false);
			if (ok)
				LoadMemoryImage(file);
		}
		break;

	case IDM_CLEARHISTORY:			// m88-custom: Disk -> Clear file history (both drives; only the list)
		memset(history, 0, sizeof(history));
		SaveHistory();
		for (int d = 0; d < 2; d++)
			CreateDiskMenu(d);
		statusdisplay.Show(50, 3000, "File history cleared");
		break;

	case IDM_LANG_AUTO:				// m88-custom: Extra -> Language
	case IDM_LANG_EN:
	case IDM_LANG_JA:
		config.language = wid - IDM_LANG_AUTO;
		Lang::Set(config.language);
		UpdateROMNote();
		break;

	case IDM_TAKEDISK:				// m88-custom: Disk -> Take a disk from the other drive
		config.takedisk = !config.takedisk;
		break;

	case IDM_WINDOW_NOSCREENSAVER:	// m88-custom: M88 kai's DisableScreenSaver
		config.noscreensaver = !config.noscreensaver;
		ApplyScreenSaver();
		break;

	case IDM_WINHIDEMENU:
		config.winhidemenu = !config.winhidemenu;
		if (!fullscreen)
			ShowStatusWindow();			// メニューバーを出す・隠して、窓の大きさを直す
		break;

	case IDM_SCALE_1:
	case IDM_SCALE_2:
	case IDM_SCALE_3:
	case IDM_SCALE_4:
		config.screenscale = (wid == IDM_SCALE_4) ? 4 : wid - IDM_SCALE_1 + 1;	// x4 は番号が続いていない
		scalefree = false;
		SetScaleFlag();
		if (!fullscreen)
		{
			if (dockactive)
			{
				if (IsZoomed(hwnd))
					ShowWindow(hwnd, SW_RESTORE);
				ResizeWindow(640, 400);		// 画面が倍率どおりになる大きさに (ペインの分も足す。M88gn)
			}
			else
				ChangeDisplayType(true);	// 全画面のときは、ウィンドウに戻ったときに効く
		}
		break;

	case IDM_SCALE_FREE:		// 窓の大きさを自由に (M88gn)。今の大きさのまま
		scalefree = true;
		break;

	case IDM_SCALE_LOCK:		// m88-custom: the window's edges stop resizing it (the menu's scales still do)
		config.locksize = !config.locksize;
		break;

	case IDM_ROTATE_0:
	case IDM_ROTATE_90:
	case IDM_ROTATE_180:
	case IDM_ROTATE_270:
		config.screenrotate = wid - IDM_ROTATE_0;
		SetCrtFilter();
		break;

	case IDM_CRTSCAN_0:
	case IDM_CRTSCAN_1:
	case IDM_CRTSCAN_2:
	case IDM_CRTSCAN_3:
		config.crtscan = wid - IDM_CRTSCAN_0;
		SetCrtFilter();
		break;

	case IDM_CRTSHARP_0:
	case IDM_CRTSHARP_1:
	case IDM_CRTSHARP_2:
		config.crtsharp = wid - IDM_CRTSHARP_0;
		SetCrtFilter();
		break;

	case IDM_CRTBREATH_0:
	case IDM_CRTBREATH_1:
	case IDM_CRTBREATH_2:
	case IDM_CRTBREATH_3:
		config.crtbreath = wid - IDM_CRTBREATH_0;
		SetCrtFilter();
		break;

	case IDM_CRTBREATH_EXPAND:
		config.crtbreathexp = !config.crtbreathexp;
		SetCrtFilter();
		break;

	case IDM_CRTVIGNETTE_0:
	case IDM_CRTVIGNETTE_1:
	case IDM_CRTVIGNETTE_2:
	case IDM_CRTVIGNETTE_3:
		config.crtvignette = wid - IDM_CRTVIGNETTE_0;
		SetCrtFilter();
		break;

	case IDM_CRTCBLUR_0:
	case IDM_CRTCBLUR_1:
	case IDM_CRTCBLUR_2:
	case IDM_CRTCBLUR_3:
		config.crtcornerblur = wid - IDM_CRTCBLUR_0;
		SetCrtFilter();
		break;

	case IDM_CRTGLOW_0:
	case IDM_CRTGLOW_1:
	case IDM_CRTGLOW_2:
	case IDM_CRTGLOW_3:
		config.crtglow = wid - IDM_CRTGLOW_0;
		SetCrtFilter();
		break;

	case IDM_CRTBRIGHT_0:
	case IDM_CRTBRIGHT_1:
	case IDM_CRTBRIGHT_2:
		config.crtbright = wid - IDM_CRTBRIGHT_0;
		SetCrtFilter();
		break;

	case IDM_CRTMASK_0:
	case IDM_CRTMASK_1:
	case IDM_CRTMASK_2:
	case IDM_CRTMASK_3:
	case IDM_CRTMASK_4:
		config.crtmask = (wid == IDM_CRTMASK_4) ? 4 : wid - IDM_CRTMASK_0;
		SetCrtFilter();
		break;

	case IDM_CRTDIRECT:
	case IDM_DISP_CRT:
	case IDM_DISP_PLASMA:
	case IDM_DISP_GREEN:
	case IDM_DISP_WHITE:
	case IDM_DISP_AMBER:
	case IDM_DISP_DIGITAL:
		// 表示の型 (m88-custom: Display panel の Display)。CrtDirect は前の版のために合わせて書く
		config.screendisplay = (wid == IDM_CRTDIRECT) ? Config::disp_direct : (wid == IDM_DISP_PLASMA) ? Config::disp_plasma
							 : (wid == IDM_DISP_GREEN) ? Config::disp_green : (wid == IDM_DISP_WHITE) ? Config::disp_white
							 : (wid == IDM_DISP_AMBER) ? Config::disp_amber : (wid == IDM_DISP_DIGITAL) ? Config::disp_digital
							 : Config::disp_crt;
		config.crtdirect = config.screendisplay == Config::disp_direct;
		SetCrtFilter();
		break;

	case IDM_MONITOR_15K:
	case IDM_MONITOR_15K_NOEVEN:
	case IDM_MONITOR_24K:
	case IDM_MONITOR_24K_EVEN:
		// モニター (15kHz / 24kHz) と偶数ラインの表示 (M88gn。前は Configure の画面のページ)
		config.flags &= ~(Config::fv15k | Config::fullline);
		if (wid == IDM_MONITOR_15K || wid == IDM_MONITOR_15K_NOEVEN)
			config.flags |= Config::fv15k;
		if (wid == IDM_MONITOR_15K || wid == IDM_MONITOR_24K_EVEN)
			config.flags |= Config::fullline;
		ApplyConfig();
		break;

	case IDM_SCREENCFG:
		// 画面の設定の窓 (サンプルの画面で確かめてから OK で反映)
		if (draw.CanCrtFilter())
		{
			Config c = config;
			SetGUIFlag(true);
			bool ok = ShowScreenSettings(hinst, hwnd, c, draw.GetScale());	// (m88-custom: the preview at the window's scale)
			SetGUIFlag(false);
			if (ok)
			{
				bool mon = ((c.flags ^ config.flags) & (Config::fv15k | Config::fullline)) != 0;
				config = c;
				if (mon)
					ApplyConfig();
				else
					SetCrtFilter();
			}
		}
		break;

	case IDM_PLASMALV_0:
	case IDM_PLASMALV_1:
	case IDM_PLASMALV_2:
	case IDM_PLASMALV_3:
		config.plasmalevels = wid - IDM_PLASMALV_0;
		SetCrtFilter();
		break;

	case IDM_PLASMABG:
		config.plasmabg = !config.plasmabg;
		SetCrtFilter();
		break;

	case IDM_CRTPITCH_0:
	case IDM_CRTPITCH_1:
	case IDM_CRTPITCH_2:
	case IDM_CRTPITCH_3:
		config.crtpitch = wid - IDM_CRTPITCH_0;
		SetCrtFilter();
		break;

	case IDM_CAPTURE:
		CaptureScreen();		// m88-custom: uiscreenshot.cpp
		break;

	case IDM_SHOT_SOUND:		// m88-custom
	case IDM_SHOT_FOLDER:
		ScreenshotCommand(wid);
		break;

	
	case IDM_DEBUG_TEXT:
		config.flags ^= PC8801::Config::specialpalette;
		ApplyConfig();
		break;

	case IDM_DEBUG_GVRAM0:
		config.flag2 ^= PC8801::Config::mask0;
		ApplyConfig();
		break;

	case IDM_DEBUG_GVRAM1:
		config.flag2 ^= PC8801::Config::mask1;
		ApplyConfig();
		break;

	case IDM_DEBUG_GVRAM2:
		config.flag2 ^= PC8801::Config::mask2;
		ApplyConfig();
		break;
		
	case IDM_STATUSBAR:
		config.flags ^= PC8801::Config::showstatusbar;
		ShowStatusWindow();
		break;

	case IDM_THEME_SYSTEM:		// テーマ (M88gn)
	case IDM_THEME_DARK:
	case IDM_THEME_BEIGE:
	case IDM_THEME_OCEAN:		// m88-custom: and four more
	case IDM_THEME_VIOLET:
	case IDM_THEME_FOREST:
	case IDM_THEME_CRIMSON:
		{
			int t = Theme::system;
			for (int i = 0; i < Theme::count; i++)
				if (wid == ThemeMenuId(i))
					t = i;
			Theme::Set(t);
		}
		InvalidateTitle();
		dock.Repaint();
		for (int i = 0; i < nworkspaces; i++)
			workspace[i].Repaint();	// m88-custom
		if (statusdisplay.GetHWnd())
			InvalidateRect(statusdisplay.GetHWnd(), 0, FALSE);
		if (tapewin.DockWindow())		// テープの窓もテーマの色
			InvalidateRect(tapewin.DockWindow(), 0, FALSE);
		DockClient::ApplyThemeAll();	// テープ・デバッグの窓のスクロールバー
		Theme::ApplyFloatingAll();		// m88-custom: and every floating window's title bar
		draw.PlacePowerOff();			// m88-custom: the Power OFF panel's colours
		break;

	case IDM_SOFTKBD:
		softkbd.Show(!softkbd.IsShown());
		break;

	case IDM_APISERVER:			// API の設定と状態 (M88gn)
		ApiSettingsDialog();
		break;

	case IDM_RECORDWIN:			// 録音・録画の窓 (M88gn)
		recwin.Show(!recwin.IsShown());
		break;

	case IDM_TAPEWIN:
		tapewin.Show(!tapewin.IsShown());
		break;

	case IDM_FDC_STATUS:
		config.flags ^= PC8801::Config::showfdcstatus;
		ApplyConfig();
		break;

	case IDM_SOUNDMON:
		opnmon.Show(hinst, hwnd, !opnmon.IsOpen());
		break;

	case IDM_MEMMON:
		memmon.Show(hinst, hwnd, !memmon.IsOpen());
		break;

	case IDM_CODEMON:
		{
			bool open = !codemon.IsOpen();
			codemon.Show(hinst, hwnd, open);
			// 止まっている間に開いたら、止まっている所に合わせる
			if (open && core.IsStopped())
			{
				codemon.ShowCpu(GetStepTarget());
				codemon.FollowPC();
			}
		}
		break;

	case IDM_BPMON:
		bpmon.Show(hinst, hwnd, !bpmon.IsOpen());
		break;

	case IDM_IOBPMON:
		iobpmon.Show(hinst, hwnd, !iobpmon.IsOpen());
		break;

	case IDM_WATCHMON:
		watchmon.Show(hinst, hwnd, !watchmon.IsOpen());
		break;

	case IDM_TRACEMON:
		tracemon.Show(hinst, hwnd, !tracemon.IsOpen());
		break;

	case IDM_DOCKPANE_LEFT:
	case IDM_DOCKPANE_RIGHT:
	case IDM_DOCKPANE_TOP:
	case IDM_DOCKPANE_BOTTOM:
	case IDM_DOCKBTN_LEFT:		// メニューバーの右のボタン
	case IDM_DOCKBTN_RIGHT:
	case IDM_DOCKBTN_TOP:
	case IDM_DOCKBTN_BOTTOM:
		{
			int side = (wid == IDM_DOCKPANE_LEFT || wid == IDM_DOCKBTN_LEFT) ? 0
					 : (wid == IDM_DOCKPANE_RIGHT || wid == IDM_DOCKBTN_RIGHT) ? 1
					 : (wid == IDM_DOCKPANE_TOP || wid == IDM_DOCKBTN_TOP) ? 2 : 3;
			dock.ShowPane(side, !dock.IsPaneShown(side));
			UpdateDockButtons();
		}
		break;

	case IDM_LABELMON:
		lblmon.Show(hinst, hwnd, !lblmon.IsOpen());
		break;

	case IDM_LAPMON:
		lapmon.Show(hinst, hwnd, !lapmon.IsOpen());
		break;

	case IDM_INFOMON:				// m88-custom: Extra -> Overview
		infomon.Show(hinst, hwnd, !infomon.IsOpen());
		break;

	case IDM_SNDMETER:				// m88-custom: Extra -> Sound meter
		sndmeter.Show(hinst, hwnd, !sndmeter.IsOpen());
		break;

	case IDM_MEMHEAT:				// m88-custom: Extra -> Memory & CPU
		memheat.Show(hinst, hwnd, !memheat.IsOpen());
		break;

	case IDM_DISKBROWSER:			// m88-custom: Extra -> Disk browser
		diskbrowser.Show(hinst, hwnd, !diskbrowser.IsOpen());
		break;

	case IDM_SHORTCUTS:				// m88-custom: Extra -> Shortcuts
		shortcuts.Show(hinst, hwnd, !shortcuts.IsOpen());
		break;

	case IDM_QUICKBTN:				// m88-custom: Extra -> Quick buttons
		quickbtn.Show(hinst, hwnd, !quickbtn.IsOpen());
		break;

	case IDM_VOLMIXER:				// m88-custom: Extra -> Volume mixer
		volmixer.Show(hinst, hwnd, !volmixer.IsOpen());
		break;

	case IDM_SOUNDMUTE:				// m88-custom: Control -> Mute sound
		ToggleMute();
		break;

	case IDM_DISKDRIVES:			// m88-custom: Extra -> Disk drives
		diskdrives.Show(hinst, hwnd, !diskdrives.IsOpen());
		break;

	case IDM_DISPPANEL:				// m88-custom: Screen -> Display panel
		disppanel.Show(hinst, hwnd, !disppanel.IsOpen());
		break;

	case IDM_GAMEINFOAUTO:			// m88-custom: Disk -> Game settings on load
		config.gameautoapply = !config.gameautoapply;
		statusdisplay.Show(50, 3000, config.gameautoapply ? "Game settings on load: on" : "Game settings on load: off");
		break;

	case IDM_GAMEINFO:				// m88-custom: Extra -> Game info
		gameinfo.Show(hinst, hwnd, !gameinfo.IsOpen());
		break;
	case IDM_STATMON:
		statmon.Show(hinst, hwnd, !statmon.IsOpen());
		break;

	case IDM_MNEMMON:
		mnemmon.Show(hinst, hwnd, !mnemmon.IsOpen());
		break;

	case IDM_SUBLOGMON:
		sublogmon.Show(hinst, hwnd, !sublogmon.IsOpen());
		break;

	case IDM_VIDEOMON:
		videomon.Show(hinst, hwnd, !videomon.IsOpen());
		break;

	case IDM_DBG_TRACE:
		core.Lock();
		core.GetDebugger()->SetTraceEnabled(!core.GetDebugger()->IsTraceEnabled());
		core.Unlock();
		break;

	case IDM_DBG_TRACECLEAR:
		core.Lock();
		core.GetDebugger()->ClearTrace();
		core.Unlock();
		tracemon.Refresh();
		break;

	// ラベルの書き出し・読み込み (M88gn)
	case IDM_LABEL_EXPORT:
		{
			int n = PC8801::ExportLabels(hwnd, core.GetDebugger());
			if (n >= 0)
				statusdisplay.Show(80, 3000, "ラベルを %d 個書き出しました.", n);
		}
		break;

	case IDM_LABEL_IMPORT:
		{
			int skipped;
			int n = PC8801::ImportLabels(hwnd, core.GetDebugger(), &skipped);
			if (n >= 0)
			{
				if (skipped)
					statusdisplay.Show(80, 4000, "ラベルを %d 個読み込みました (読めない行 %d).", n, skipped);
				else
					statusdisplay.Show(80, 3000, "ラベルを %d 個読み込みました.", n);
				codemon.Update();
				memmon.Update();
				lblmon.Update();
			}
		}
		break;

	case IDM_DBG_SAVESETTINGS:
		config.flag2 ^= PC8801::Config::savedebugperdisk;
		break;

	case IDM_MON_FONT:
		WinMonitor::ChooseMonitorFont(hwnd);
		break;

	case IDM_MONFONTSIZE_10: case IDM_MONFONTSIZE_12: case IDM_MONFONTSIZE_14: case IDM_MONFONTSIZE_16:
	case IDM_MONFONTSIZE_18: case IDM_MONFONTSIZE_20: case IDM_MONFONTSIZE_24: case IDM_MONFONTSIZE_32:
		{							// m88-custom: Extra -> Pane font size and the debug panel's - and +, for every pane
			static const int sizes[] = { 10, 12, 14, 16, 18, 20, 24, 32 };
			WinMonitor::SetFontSizeAll(sizes[wid - IDM_MONFONTSIZE_10]);
		}
		break;

	case IDM_DEBUGWINDOWS:			// m88-custom
		ToggleDebugWindows();
		break;

	case IDM_DBGPANEL:				// m88-custom
		dbgpanel.Show(hinst, hwnd, !dbgpanel.IsOpen());
		break;

	case IDM_WORKSPACE:				// m88-custom
	case IDM_WORKSPACE2:
		{
			PC8801::Workspace& ws = workspace[wid == IDM_WORKSPACE2 ? 1 : 0];
			if (ws.IsOpen())
				ws.Close();
			else
				ws.Open();
		}
		UpdateDockButtons();		// its button in the title row
		break;

	case IDM_DOCKINTO_WORKSPACE:	// m88-custom
	case IDM_DOCKINTO_MAIN:
		docktoworkspace = wid == IDM_DOCKINTO_WORKSPACE;
		WritePrivateProfileString("Workspace", "DockInto", docktoworkspace ? "0" : "1", PC8801::GetM88IniPath());
		InvalidateTitle();		// the pane buttons: here, or in the Workspace window's title row
		break;

	case IDM_BASMON:
		basmon.Show(hinst, hwnd, !basmon.IsOpen());
		break;

	case IDM_LOADMON:
		loadmon.Show(hinst, hwnd, !loadmon.IsOpen());
		break;

	case IDM_IOMON:
		iomon.Show(hinst, hwnd, !iomon.IsOpen());
		break;

	case IDM_WATCHREGISTER:
		config.flags &= ~PC8801::Config::watchregister;
		regmon.Show(hinst, hwnd, !regmon.IsOpen());
		break;

	case IDM_TAPE:
		ChangeTapeImage();
		break;

	case IDM_CD_OPEN:				// m88-custom: the CD-ROM menu
		ChangeCDImage();
		break;

	case IDM_CD_EJECT:
		OpenCDImage(0);
		break;

	case IDM_CD_CLEARHISTORY:
		memset(cdhistory, 0, sizeof(cdhistory));
		SaveCDHistory();
		break;

	case IDM_CD_WAIT:				// the CD-ROM drive's 1x time, kept as [CDIF] Wait
		{
			core.Lock();
			ICDImage* cd = core.GetCDImage();
			bool w = cd && !cd->GetWait();
			if (cd)
				cd->SetWait(w);
			core.Unlock();
			if (cd)
			{
				WritePrivateProfileString("CDIF", "Wait", w ? "1" : "0", PC8801::GetM88IniPath());
				statusdisplay.Show(80, 3000, w ? "CD-ROM: drive wait on (1x speed)" : "CD-ROM: drive wait off");
			}
		}
		break;

	case IDM_TAPE_SAVE:				// テープの編集 (M88gn)
		TapeEdit(tapeedit_save, 0);
		break;
	case IDM_TAPE_SAVEAS:
		TapeEdit(tapeedit_saveas, 0);
		break;
	case IDM_TAPE_UNDO:
		TapeEdit(tapeedit_undo, 0);
		break;

	case IDM_TAPE_REWIND:
		core.Lock();
		tapemgr->Rewind();
		core.Unlock();
		statusdisplay.Show(20, 2000, "Tape: rewound");
		break;

	case IDM_TAPE_NEXT:
	case IDM_TAPE_PREV:
		{
			core.Lock();
			bool ok = tapemgr->Cue(wid == IDM_TAPE_NEXT ? 1 : -1);
			uint t = tapemgr->GetPos() / 4800;
			core.Unlock();
			if (ok)
				statusdisplay.Show(20, 3000, "Tape: %d:%.2d", t / 60, t % 60);
			else
				statusdisplay.Show(20, 3000, "Tape: no next gap");
			// メニューから選んだときは、続けて選べるように Tape メニューを開き直す
			// (Windows のメニューは選ぶと閉じる。マウスは同じ所にあるので、もう一度クリックすれば続けて動く)
			if (HIWORD(wparam) == 0 && lparam == 0)
			{
				int tm = TitleActive() ? TitleMenuByMnemonic('p') : -1;
				if (tm >= 0)
					PostMessage(hwnd, WM_M88_TITLEMENU, tm, 1);
				else
					PostMessage(hwnd, WM_SYSCOMMAND, SC_KEYMENU, 'p');
			}
		}
		break;

	case IDM_TAPE_RECORD:
		{
			core.Lock();
			bool on = !tapemgr->IsRecord();
			bool ask = on && tapemgr->NeedAppendConfirm();
			core.Unlock();
			if (ask)
			{
				// 既にデータのあるテープに初めて追記する (一度許可したら、開き直すまで聞かない)
				char msg[MAX_PATH + 256];
				wsprintf(msg, Lang::T(
					"テープにはデータがあります。\n\n%s\n\n"
					"セーブを、テープの最後に追記しますか？\n"
					"(はい を選ぶと、このテープを開き直すまでは確認しません)"),
					tapemgr->GetFileName());
				if (Lang::MessageBox(hwnd, msg, "M88 - Record", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
					break;
			}
			core.Lock();
			if (ask)
				tapemgr->AllowAppend();
			tapemgr->SetRecord(on);
			core.Unlock();
		}
		break;

	case IDM_TAPESPEED_1:	config.tapespeed = 1; ApplyConfig(); break;
	case IDM_TAPESPEED_2:	config.tapespeed = 2; ApplyConfig(); break;
	case IDM_TAPESPEED_4:	config.tapespeed = 4; ApplyConfig(); break;
	case IDM_TAPESPEED_8:	config.tapespeed = 8; ApplyConfig(); break;

	case IDM_TAPEVOL_0:
	case IDM_TAPEVOL_25:
	case IDM_TAPEVOL_50:
	case IDM_TAPEVOL_75:
	case IDM_TAPEVOL_100:
		config.tapevolume = (wid - IDM_TAPEVOL_0) * 25;
		ApplyConfig();
		break;

	case IDM_DISKVOL_0:
	case IDM_DISKVOL_25:
	case IDM_DISKVOL_50:
	case IDM_DISKVOL_75:
	case IDM_DISKVOL_100:
		config.fddvolume = (wid - IDM_DISKVOL_0) * 25;
		ApplyConfig();
		break;

	case IDM_RECORDPCM:
		if (!core.GetSound()->IsDumping())
		{
			char buf[16];
			SYSTEMTIME t;

			GetLocalTime(&t);
			wsprintf(buf, "%.2d%.2d%.2d%.2d.wav", t.wDay, t.wHour, t.wMinute, t.wSecond);
			core.GetSound()->DumpBegin(buf);
		}
		else
		{
			core.GetSound()->DumpEnd();
		}
		break;

	case IDM_VIDEO_RECORD:		// 録画 (M88gn)
		ToggleVideoRecord();
		break;

	case IDM_VIDEO_FPS60:		// 録画のフレームレート (M88gn)
	case IDM_VIDEO_FPS30:
	case IDM_VIDEO_FPS20:
	case IDM_VIDEO_FPS15:
		WritePrivateProfileString("M88p2 for Windows", "VideoFps",
			wid == IDM_VIDEO_FPS30 ? "30" : wid == IDM_VIDEO_FPS20 ? "20" : wid == IDM_VIDEO_FPS15 ? "15" : "60", PC8801::GetM88IniPath());
		break;

	case IDM_VIDEO_FILTERED:
	case IDM_VIDEO_RAW:
		WritePrivateProfileString("M88p2 for Windows", "VideoMode", wid == IDM_VIDEO_RAW ? "1" : "0", PC8801::GetM88IniPath());
		break;

	case IDM_SNAPSHOT_SAVE:
		SaveSnapshot(currentsnapshot);
		break;
	case IDM_SNAPSHOT_SAVE_0:	case IDM_SNAPSHOT_SAVE_1:	case IDM_SNAPSHOT_SAVE_2:
	case IDM_SNAPSHOT_SAVE_3:	case IDM_SNAPSHOT_SAVE_4:	case IDM_SNAPSHOT_SAVE_5:
	case IDM_SNAPSHOT_SAVE_6:	case IDM_SNAPSHOT_SAVE_7:	case IDM_SNAPSHOT_SAVE_8:
	case IDM_SNAPSHOT_SAVE_9:
		SaveSnapshot(wid - IDM_SNAPSHOT_SAVE_0);
		break;
		
	case IDM_SNAPSHOT_LOAD:
		LoadSnapshot(currentsnapshot);
		break;
	case IDM_SNAPSHOT_LOAD_0:	case IDM_SNAPSHOT_LOAD_1:	case IDM_SNAPSHOT_LOAD_2:
	case IDM_SNAPSHOT_LOAD_3:	case IDM_SNAPSHOT_LOAD_4:	case IDM_SNAPSHOT_LOAD_5:
	case IDM_SNAPSHOT_LOAD_6:	case IDM_SNAPSHOT_LOAD_7:	case IDM_SNAPSHOT_LOAD_8:
	case IDM_SNAPSHOT_LOAD_9:
		LoadSnapshot(wid - IDM_SNAPSHOT_LOAD_0);
		break;

	// デバッガ (M88am から)
	case IDM_DBG_PAUSE:
		core.Pause(true);
		statusdisplay.SetStopped(true);
		ShowPauseStatus();
		codemon.ShowCpu(GetStepTarget());
		codemon.FollowPC();
		videomon.Refresh();
		tracemon.Refresh();			// トレースの窓はブレークのときしか書き直さないので、Pause でも書き直す (M88gn)
		break;

	case IDM_DBG_PLAY:
		if (core.IsStopped())
		{
			core.Pause(false);				// 止まっている: 実行に戻す
			ApiEvent("run", "");			// API のイベント (M88gn)
		}
		else if (core.IsStepping())
			core.CancelStep();				// 戻ってこないステップオーバーを打ち切って、そのまま走らせる
		statusdisplay.SetStopped(false);
		statusdisplay.Update();
		break;

	case IDM_DBG_STEPIN:
	case IDM_DBG_STEPOVER:
	case IDM_DBG_STEPOUT:
		// ステップが終わった後の表示は WM_M88_DEBUGBREAK (M88DebugBreak) で直す
		{
			PC8801::Debugger::CpuTarget t = GetStepTarget();
			if (t == PC8801::Debugger::cpu_sub && !core.IsSubCPUActive())
			{
				// サブCPU は駆動を制御する設定のとき、FDC などが動いていないと 1 命令も実行しないので、
				// ステップが終わらずに走り続けてしまう
				statusdisplay.Show(70, 3000, "サブCPUは停止中です.");
				break;
			}
			if (wid == IDM_DBG_STEPIN)
				core.StepIn(t);
			else if (wid == IDM_DBG_STEPOVER)
				core.StepOver(t);
			else if (!core.StepOut(t))
				statusdisplay.Show(70, 3000, "呼び出し元を特定できません.");
		}
		break;

	case IDM_DBG_SKIPINT:
		config.flag2 ^= PC8801::Config::disableintskip;
		ApplyConfig();
		break;

	default:
		if (IDM_CHANGEDISK_1 <= wid && wid < IDM_CHANGEDISK_1 + 64)
		{
			SelectDisk(0, wid - IDM_CHANGEDISK_1, false);
			break;
		}
		if (IDM_CHANGEDISK_2 <= wid && wid < IDM_CHANGEDISK_2 + 64)
		{
			SelectDisk(1, wid - IDM_CHANGEDISK_2, false);
			break;
		}
		if (IDM_HISTORY_1 <= wid && wid < IDM_HISTORY_1 + historymax)		// m88-custom: file history
		{
			OpenHistory(0, wid - IDM_HISTORY_1);
			break;
		}
		if (IDM_HISTORY_2 <= wid && wid < IDM_HISTORY_2 + historymax)
		{
			OpenHistory(1, wid - IDM_HISTORY_2);
			break;
		}
		if (IDM_CD_HISTORY <= wid && wid < IDM_CD_HISTORY + cdhistorymax)		// m88-custom: a recent CD image
		{
			char path[MAX_PATH];
			lstrcpyn(path, cdhistory[wid - IDM_CD_HISTORY], MAX_PATH);	// (OpenCDImage reorders the list)
			if (path[0])
				OpenCDImage(path);
			break;
		}
		break;
	}
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::WmPaint
//	WM_PAINT ハンドラ
//
// ---------------------------------------------------------------------------
//	m88-custom: Shift + mouse wheel switches the CPU clock, as in M88 kai: down 4 MHz, up
//	8 MHz. Unlike the menu items it doesn't reset, so the speed changes during a game.
//	Over the picture, the wheel changes the master volume (1 dB a step) and Ctrl + wheel
//	InterlaceBrightness (1 a step), also as in M88 kai: a step for each line Windows scrolls
//	per notch (at most 10). Both are kept in M88.ini like the settings in the dialogs.
//
LRESULT WinUI::WmMouseWheel(HWND hwnd, WPARAM wp, LPARAM lp)
{
	if (GET_KEYSTATE_WPARAM(wp) & MK_SHIFT)
	{
		int clock = GET_WHEEL_DELTA_WPARAM(wp) < 0 ? 40 : 80;
		if (config.clock != clock)
		{
			config.clock = clock;
			ApplyConfig();
		}
		return 0;
	}
	if (CursorOnPicture())
	{
		UINT lines = 3;
		SystemParametersInfo(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
		if (lines == 0)
			return 0;
		int unit = WHEEL_DELTA / (int) Min(lines, 10U);
		wheelacc += GET_WHEEL_DELTA_WPARAM(wp);
		int steps = 0;
		for (; wheelacc >= unit; wheelacc -= unit)
			steps++;
		for (; wheelacc <= -unit; wheelacc += unit)
			steps--;
		if (!steps)
			return 0;
		if (GET_KEYSTATE_WPARAM(wp) & MK_CONTROL)
		{
			config.interlacebright = Limit(config.interlacebright + steps, 255, 0);
			draw.SetBrightness(config.brightness, config.interlacebright);
			statusdisplay.Show(50, 1000, "InterlaceBrightness = %d", config.interlacebright);
		}
		else
		{
			config.volmaster = Limit(config.volmaster + steps, 20, -40);
			core.GetSound()->SetMute(false);		// m88-custom: changing the volume takes mute off
			core.GetSound()->SetMasterVolume(config.volmaster);
			if (config.volmaster <= -40)
				statusdisplay.Show(50, 1000, "Volume: mute");
			else
				statusdisplay.Show(50, 1000, "Volume: %+d dB", config.volmaster);
		}
		return 0;
	}
	return DefWindowProc(hwnd, WM_MOUSEWHEEL, wp, lp);
}

LRESULT WinUI::WmPaint(HWND hwnd, WPARAM wp, LPARAM lp)
{
	draw.RequestPaint();
	PaintViewFrame(GetFocus() == hwnd);		// ペインの間の画面の枠 (M88gn)
	return DefWindowProc(hwnd, WM_PAINT, wp, lp);
}

// ---------------------------------------------------------------------------
//	ペインを出している間の、PC-8801 の画面の周りの枠 (M88gn)
//	キー入力が PC-8801 に行く (本体の窓にフォーカスがある) ときだけ強調の色で描く
//
void WinUI::PaintViewFrame(bool focused)
{
	if (!viewframe || fullscreen || !hwnd)
		return;
	// フォーカスがあれば青 (テーマによらず同じ色)、無ければペインの仕切りと同じ色 (目立たない)
	HDC dc = GetDC(hwnd);
	int b = viewframewidth;
	int edge = 0;
	HBRUSH outer = 0;
	HBRUSH inner = CreateSolidBrush(focused ? RGB(0x00, 0x78, 0xd4) : Theme::C().splitter);
	for (int k = 0; k < 2; k++)
	{
		RECT o = viewframerect;
		int w = k == 0 ? b : b - edge;
		if (k == 0 && !edge)
			continue;
		if (k == 1)
			InflateRect(&o, -edge, -edge);
		RECT s4[4] =
		{
			{ o.left, o.top, o.right, o.top + w },
			{ o.left, o.bottom - w, o.right, o.bottom },
			{ o.left, o.top + w, o.left + w, o.bottom - w },
			{ o.right - w, o.top + w, o.right, o.bottom - w },
		};
		for (int i = 0; i < 4; i++)
			FillRect(dc, &s4[i], k == 0 ? outer : inner);
	}
	DeleteObject(inner);
	ReleaseDC(hwnd, dc);
}

LRESULT WinUI::WmSetFocus(HWND hwnd, WPARAM wp, LPARAM lp)
{
	PaintViewFrame(true);
	return DefWindowProc(hwnd, WM_SETFOCUS, wp, lp);
}

LRESULT WinUI::WmKillFocus(HWND hwnd, WPARAM wp, LPARAM lp)
{
	PaintViewFrame(false);
	return DefWindowProc(hwnd, WM_KILLFOCUS, wp, lp);
}

// ---------------------------------------------------------------------------
//	WinUI::WmCreate
//	WM_CREATE ハンドラ
//
LRESULT WinUI::WmCreate(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	CREATESTRUCT* cs = (CREATESTRUCT*) wparam;

	RECT rect;
	rect.left = 0;	rect.right =  640;
	rect.top  = 0;  rect.bottom = 400;
	
	Dpi::AdjustWindowRect(&rect, wstyle, true, 0, hwnd);
	SetWindowPos(hwnd, 0, 0, 0, rect.right-rect.left, rect.bottom-rect.top,
				 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);	// m88-custom: no focus before it's shown
	
	(*EnableIME)(hwnd, false);
//	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

	GetWindowRect(hwnd, &rect);
	point.x = rect.left; point.y = rect.top;

	LOG0("WmCreate\n");
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::WmDestroy
//	WM_DESTROY ハンドラ
//
LRESULT WinUI::WmDestroy(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	apiserver.Stop();			// API (M88gn): 待ち受けをやめ、アップロードで入れたイメージ (一時ファイル) を片付ける
	for (int dr = 0; dr < 2; dr++)
		if (apidisk[dr].upload)
			ApiEjectDisk(dr);
	if (apitape.upload)
		ApiEjectTape();
	SaveWindowPosition();
	statusdisplay.DisableOverlay();
	// 全画面でメニューバーを隠していると、窓と一緒には消えないので消す
	if (hmenumain && GetMenu(hwnd) != hmenumain)
		DestroyMenu(hmenumain);
	if (hmenudebugbar)		// m88-custom: the Debug menu, if it is off the menu bar
		DestroyMenu(hmenudebugbar), hmenudebugbar = 0;
	hmenumain = 0;
	PostQuitMessage(0);
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::WmClose
//	WM_CLOSE ハンドラ
//
LRESULT WinUI::WmClose(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	// 確認
	if (config.flags & Config::askbeforereset)
	{
		SetGUIFlag(true);
		int res = Lang::MessageBox(hwnd, "Quit M88?", "M88", MB_ICONEXCLAMATION | MB_OKCANCEL | MB_DEFBUTTON2);
		SetGUIFlag(false);
		if (res != IDOK)
			return 0;
	}
	if (!ConfirmTapeSave())			// テープの編集を保存するか (M88gn)
		return 0;
	
	if (core.IsStopped())
		core.Pause(false);			// デバッガで止めていたら動かしてから終わる
	UnhideFloatingAtExit();			// m88-custom: hidden for full screen: still open for the next start
	// ペインの並びを保存する (M88gn。窓が壊れる前に)
	dock.SaveLayout();
	for (int i = 0; i < nworkspaces; i++)
		workspace[i].Save();			// m88-custom
	if (videorecorder.IsActive())		// 録画を書き終える (M88gn)
	{
		core.Lock();
		videorecorder.Stop();
		core.Unlock();
	}

	// タイマー破棄
	KillTimer(hwnd, timerid);
	timerid = 0;

	// 拡張メニューを破壊する
	MENUITEMINFO mii;
	memset(&mii, 0, sizeof(mii));
	mii.cbSize = WINVAR(MIISIZE);
	mii.fMask = MIIM_SUBMENU;
	mii.hSubMenu = 0;
	
	SetMenuItemInfo(hmenumain, IDM_DRIVE_1, false, &mii);
	SetMenuItemInfo(hmenumain, IDM_DRIVE_2, false, &mii);
	SetMenuItemInfo(hmenumain, IDM_SNAPSHOT_LOAD, false, &mii);
	SetMenuItemInfo(hmenumain, IDM_SNAPSHOT_SAVE, false, &mii);
	
	int i;
	for (i=0; i<2; i++)
	{
		if (IsMenu(diskinfo[i].hmenu))
			DestroyMenu(diskinfo[i].hmenu), diskinfo[i].hmenu = 0;
	}
	for (i=0; i<2; i++)
	{
		if (IsMenu(hmenuss[i]))
			DestroyMenu(hmenuss[i]), hmenuss[i] = 0;
	}

	// 窓を閉じる
	DestroyWindow(hwnd);
	active = false;
	
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::WmTimer
//	WM_TIMER ハンドラ
//
LRESULT WinUI::WmTimer(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	LOG2("WmTimer:%d(%d)\n", wparam, timerid);
	if (wparam == mousetimer)
	{
		// m88-custom: take the PC-8801 mouse back, unless a menu is still open (between the title's menus)
		KillTimer(hwnd, mousetimer);
		GUITHREADINFO gi;
		memset(&gi, 0, sizeof(gi));
		gi.cbSize = sizeof(gi);
		if (GetGUIThreadInfo(GetCurrentThreadId(), &gi) && (gi.flags & (GUI_INMENUMODE | GUI_INMOVESIZE)))
			::SetTimer(hwnd, mousetimer, mouserecapturems, 0);
		else if (MouseWanted() && !mousecaptured)
			CaptureMouse(true);
		return 0;
	}
	if (wparam == n80timer)
	{
		ApplyMemoryImage();			// m88-custom: once N-BASIC has booted
		return 0;
	}
	if (wparam == 13)
	{
		dock.Tick();
		for (int i = 0; i < nworkspaces; i++)
			workspace[i].Tick();	// m88-custom
		statusdisplay.SetLocks(keyif.CapsOn(), keyif.KanaOn());	// m88-custom: CAPS / KANA in the status bar
		UpdateDockButtons();	// ドックモード (M88gn)
		UpdateRecordOverlay();	// 録っている間の知らせ (M88gn)
		return 0;
	}
	if (wparam == timerid)
	{
		// 実効周波数,表示フレーム数を取得
		int	fcount = draw.GetDrawCount();
		int	icount = core.GetExecCount();

		// デバッガ: 止まっている間は PC を出し続け、ステータスバーの色を今の状態に合わせる
		if (core.IsPaused())
			ShowPauseStatus();
		statusdisplay.SetStopped(core.IsStopped());
		
		// レポートする場合はタイトルバーを更新
		if (report)
		{
			// fps と動作周波数はステータスバー (とステータスの窓) に出す (M88gn)
			char buf[64];
			uint freq = icount / 10000;
			if (config.clockdetail)		// m88-custom: to the Hz, as M88 kai's ENHANCED bit 5
				wsprintf(buf, "%d fps  %d.%.6d MHz", fcount, icount / 1000000, icount % 1000000);
			else
				wsprintf(buf, "%d fps  %d.%.2d MHz", fcount, freq / 100, freq % 100);
			statusdisplay.SetPerf(buf);
		}

		if (resetwindowsize > 0)
		{
			resetwindowsize--;
			ResizeWindow(640, 400);
		}
		return 0;
	}
	if (wparam == 2)
	{
		KillTimer(hwnd, 2);
		InvalidateRect(hwnd, 0, false);
		return 0;
	}
	if (wparam == 9)
	{
		KillTimer(hwnd, 9);
		if (hoverlay)
			ShowWindow(hoverlay, SW_HIDE);
		return 0;
	}
	if (wparam == cursortimer)
	{
		// 全画面でマウスが止まっていたらカーソルを消す (画面の上にあるときだけ。メニューを開いている間は消さない)
		KillTimer(hwnd, cursortimer);
		GUITHREADINFO gi;
		memset(&gi, 0, sizeof(gi));
		gi.cbSize = sizeof(gi);
		bool inmenu = GetGUIThreadInfo(GetCurrentThreadId(), &gi) && (gi.flags & GUI_INMENUMODE);
		if (CursorAutoHide() && !inmenu && (fullscreen ? CursorOnScreen() : CursorOnPicture()))	// m88-custom: HideCursorWindow
		{
			cursorhidden = true;
			SetCursor(0);
		}
		return 0;
	}
	if (wparam == statusdisplay.GetTimerID())
	{
		statusdisplay.Update();
		return 0;
	}
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::WmInitMenu
//	WM_INITMENU ハンドラ
//
LRESULT WinUI::WmLangChanged(HWND hwnd, WPARAM wp, LPARAM lp)
{
	// m88-custom: the UI language changed (Extra -> Language): the menu, and the title row that shows it
	Lang::TranslateMenu(hmenumain, true);
	TitleLayout();
	InvalidateTitle();
	return 0;
}

LRESULT WinUI::WmInitMenu(HWND hwnd, WPARAM wp, LPARAM lp)
{
	HMENU hmenu = (HMENU) wp;
	SetShortcutLabels(hmenu);
	UpdateMachineMenu(hmenu);		// m88-custom
	UpdateLayoutMenu(hmenu);
	UpdateCDMenu(hmenu);
	CheckMenuItem(hmenu, IDM_SHOT_SOUND, (config.flag2 & Config::noshuttersound) ? MF_UNCHECKED : MF_CHECKED);	// m88-custom
#ifndef DEBUG_MONITOR
	EnableMenuItem(hmenu, IDM_LOGSTART, MF_GRAYED);
	EnableMenuItem(hmenu, IDM_LOGEND, MF_GRAYED);
#endif
	CheckMenuRadioItem(hmenu, IDM_LANG_AUTO, IDM_LANG_JA, IDM_LANG_AUTO + config.language, MF_BYCOMMAND);	// m88-custom
	CheckMenuItem(hmenu, IDM_4MHZ, (config.clock == 40) ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_8MHZ, (config.clock == 80) ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_N88V1, (config.basicmode == Config::N88V1) ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_N88V1H,(config.basicmode == Config::N88V1H)? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_N88V2, (config.basicmode == Config::N88V2) ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_NMODE, (config.basicmode == Config::N80)   ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_N80MODE, (config.basicmode == Config::N802)? MF_CHECKED : MF_UNCHECKED);
	EnableMenuItem(hmenu, IDM_N80MODE, core.IsN80Supported() ? MF_ENABLED : MF_GRAYED);
	CheckMenuItem(hmenu, IDM_N80V2MODE, (config.basicmode == Config::N80V2)? MF_CHECKED : MF_UNCHECKED);
	EnableMenuItem(hmenu, IDM_N80V2MODE, core.IsN80V2Supported() ? MF_ENABLED : MF_GRAYED);
	
	CheckMenuItem(hmenu, IDM_N88V2CD, (config.basicmode == Config::N88V2CD) ? MF_CHECKED : MF_UNCHECKED);
	EnableMenuItem(hmenu, IDM_N88V2CD, core.IsCDSupported() ? MF_ENABLED : MF_GRAYED);

	EnableMenuItem(hmenu, IDM_EJECT_ALL, (diskinfo[0].filename[0] || diskinfo[1].filename[0] || DiskMounted(0) || DiskMounted(1))
		? MF_ENABLED : MF_GRAYED);	// m88-custom: Disk -> Eject all
	CheckMenuRadioItem(hmenu, IDM_SPEED_NORMAL, IDM_SPEED_FULL,
		(config.flags & Config::fullspeed) ? IDM_SPEED_FULL :
		(config.flags & Config::cpuburst) ? IDM_SPEED_BURST : IDM_SPEED_NORMAL, MF_BYCOMMAND);
	// m88-custom: F11 / F12 key
	CheckMenuItem(hmenu, IDM_MOUSE_ENABLE, (config.flags & Config::enablemouse) ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_MOUSE_JOY, (config.flags & Config::mousejoymode) ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_MOUSE_FREE, config.mousefree ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_MOUSE_ALTFREE, config.mouseoptype ? MF_CHECKED : MF_UNCHECKED);
	for (int i = 0; i < 10; i++)
	{
		CheckMenuItem(hmenu, IDM_MOUSE_SENSE_1 + i, config.mousesensibility == uint(i + 1) ? MF_CHECKED : MF_UNCHECKED);
		EnableMenuItem(hmenu, IDM_MOUSE_SENSE_1 + i, (config.flags & Config::mousejoymode) ? MF_ENABLED : MF_GRAYED);
	}
	CheckMenuItem(hmenu, IDM_F11_STOP, config.f11type < 2 ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_F11_PAUSE, config.f11type == 2 ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_F11_NOWAIT, config.f11type == 3 ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_F11_BURST, config.f11type == 4 ? MF_CHECKED : MF_UNCHECKED);
	{
		bool f12reset = !(config.flags & Config::disablef12reset);
		UINT f12 = F12Key(config);
		CheckMenuItem(hmenu, IDM_F12_RESET, f12reset ? MF_CHECKED : MF_UNCHECKED);
		CheckMenuItem(hmenu, IDM_F12_COPY, !f12reset && f12 == VK_F12 && config.f12type != 2 && config.f12type != 4 ? MF_CHECKED : MF_UNCHECKED);
		CheckMenuItem(hmenu, IDM_F12_CAPS, !f12reset && config.f12type == 4 ? MF_CHECKED : MF_UNCHECKED);
		CheckMenuItem(hmenu, IDM_F12_MOUSE, !f12reset && config.f12type == 2 ? MF_CHECKED : MF_UNCHECKED);
		CheckMenuItem(hmenu, IDM_F12_EQUAL, !f12reset && f12 == 0x92 ? MF_CHECKED : MF_UNCHECKED);
		CheckMenuItem(hmenu, IDM_F12_COMMA, !f12reset && f12 == VK_SEPARATOR ? MF_CHECKED : MF_UNCHECKED);
	}
	CheckMenuItem(hmenu, IDM_TOGGLEDISPLAY, fullscreen ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_FULLHIDEMENU, config.fullhidemenu ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_WINHIDEMENU, config.winhidemenu ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_WINDOW_TOPMOST, config.topmost ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_WINDOW_NOSCREENSAVER, config.noscreensaver ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_WINDOW_MAXFULL, config.maximizefull ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_WINDOW_SNAP, config.snapwindows ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_WINDOW_SNAPFOLLOW, config.snapfollow ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_TAKEDISK, config.takedisk ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	for (int d = 0; d < 2; d++)		// m88-custom: Drive N -> Write-protect
	{
		CheckMenuItem(hmenu, d ? IDM_WP_2 : IDM_WP_1, diskmgr->IsWriteProtected(d) ? MF_CHECKED : MF_UNCHECKED);
		EnableMenuItem(hmenu, d ? IDM_WP_2 : IDM_WP_1, DiskMounted(d) ? MF_ENABLED : MF_GRAYED);
	}
	EnableMenuItem(hmenu, IDM_CLEARHISTORY, history[0][0][0] || history[1][0][0] ? MF_ENABLED : MF_GRAYED);	// m88-custom
	EnableMenuItem(hmenu, IDM_LOADN80, core.IsN80Supported() ? MF_ENABLED : MF_GRAYED);	// m88-custom
	EnableMenuItem(hmenu, IDM_POWEROFF, poweroff ? MF_GRAYED : MF_ENABLED);				// m88-custom
	CheckMenuRadioItem(hmenu, IDM_FULLFIT_FIT, IDM_FULLFIT_WHOLE,
		config.fullwindow == 2 ? IDM_FULLFIT_HALF : config.fullwindow == 3 ? IDM_FULLFIT_WHOLE : IDM_FULLFIT_FIT, MF_BYCOMMAND);
	// m88-custom: ChangeKey, greyed out without a keycode.cfg as in M88 kai
	EnableMenuItem(hmenu, IDM_CHANGEKEY, keyif.HasKeyMap() ? MF_ENABLED : MF_GRAYED);
	CheckMenuItem(hmenu, IDM_CHANGEKEY, config.changekey && keyif.HasKeyMap() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_ROMAJI, config.romaji ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_CAPSLOCK, keyif.CapsLocked() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_KANALOCK, keyif.KanaLocked() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_APP_CLOCK, config.apptype == 1 ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_APP_SPEED, config.apptype == 2 ? MF_CHECKED : MF_UNCHECKED);
	static const UINT scaleid[4] = { IDM_SCALE_1, IDM_SCALE_2, IDM_SCALE_3, IDM_SCALE_4 };
	for (int s = 0; s < 4; s++)
		CheckMenuItem(hmenu, scaleid[s], (!scalefree && config.screenscale == s + 1) ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_SCALE_FREE, scalefree ? MF_CHECKED : MF_UNCHECKED);
	EnableMenuItem(hmenu, IDM_SCALE_FREE, dockactive ? MF_ENABLED : MF_GRAYED);
	CheckMenuItem(hmenu, IDM_SCALE_LOCK, config.locksize ? MF_CHECKED : MF_UNCHECKED);
	EnableMenuItem(hmenu, IDM_SCALE_LOCK, dockactive ? MF_ENABLED : MF_GRAYED);		// (the window can be resized only then)
	// m88-custom: Screen settings... needs Direct3D 11. (The picture's settings are in the Display panel and in
	// Screen settings; their old Screen submenus, which were checked and greyed here, are gone)
	EnableMenuItem(hmenu, IDM_SCREENCFG, draw.CanCrtFilter() ? MF_ENABLED : MF_GRAYED);
	CheckMenuItem(hmenu, IDM_TAPESPEED_1, (config.tapespeed == 1) ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_TAPESPEED_2, (config.tapespeed == 2) ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_TAPESPEED_4, (config.tapespeed == 4) ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_TAPESPEED_8, (config.tapespeed == 8) ? MF_CHECKED : MF_UNCHECKED);
	EnableMenuItem(hmenu, IDM_TAPE_REWIND, tapemgr->IsOpen() ? MF_ENABLED : MF_GRAYED);
	EnableMenuItem(hmenu, IDM_TAPE_NEXT, tapemgr->CanCue() ? MF_ENABLED : MF_GRAYED);
	EnableMenuItem(hmenu, IDM_TAPE_PREV, tapemgr->CanCue() ? MF_ENABLED : MF_GRAYED);
	CheckMenuItem(hmenu, IDM_TAPE_RECORD, tapemgr->IsRecord() ? MF_CHECKED : MF_UNCHECKED);
	EnableMenuItem(hmenu, IDM_TAPE_RECORD, (tapemgr->IsOpen() && !tapemgr->IsWriteProtected() && !tapemgr->IsModified()) ? MF_ENABLED : MF_GRAYED);
	EnableMenuItem(hmenu, IDM_TAPE_SAVE, tapemgr->IsModified() ? MF_ENABLED : MF_GRAYED);		// テープの編集 (M88gn)
	EnableMenuItem(hmenu, IDM_TAPE_SAVEAS, (tapemgr->IsOpen() && !tapemgr->IsWave()) ? MF_ENABLED : MF_GRAYED);
	EnableMenuItem(hmenu, IDM_TAPE_UNDO, tapemgr->CanUndo() ? MF_ENABLED : MF_GRAYED);
	for (int v = 0; v <= 4; v++)
		CheckMenuItem(hmenu, IDM_TAPEVOL_0 + v, (config.tapevolume == v * 25) ? MF_CHECKED : MF_UNCHECKED);
	for (int v = 0; v <= 4; v++)
		CheckMenuItem(hmenu, IDM_DISKVOL_0 + v, (config.fddvolume == v * 25) ? MF_CHECKED : MF_UNCHECKED);

	CheckMenuItem(hmenu, IDM_WATCHREGISTER, (config.dipsw != 1 && regmon.IsOpen()) ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_STATUSBAR, (config.flags & Config::showstatusbar) ? MF_CHECKED : MF_UNCHECKED);
	// デバッガ
	EnableMenuItem(hmenu, IDM_DBG_PAUSE, !core.IsStopped() ? MF_ENABLED : MF_GRAYED);
	EnableMenuItem(hmenu, IDM_DBG_PLAY, (core.IsStopped() || core.IsStepping()) ? MF_ENABLED : MF_GRAYED);
	EnableMenuItem(hmenu, IDM_DBG_STEPIN, core.IsStopped() ? MF_ENABLED : MF_GRAYED);
	EnableMenuItem(hmenu, IDM_DBG_STEPOVER, core.IsStopped() ? MF_ENABLED : MF_GRAYED);
	EnableMenuItem(hmenu, IDM_DBG_STEPOUT, core.IsStopped() ? MF_ENABLED : MF_GRAYED);
	CheckMenuItem(hmenu, IDM_DBG_SKIPINT, (config.flag2 & PC8801::Config::disableintskip) ? MF_UNCHECKED : MF_CHECKED);
	CheckMenuItem(hmenu, IDM_SOFTKBD, softkbd.IsShown() ? MF_CHECKED : MF_UNCHECKED);
	for (int i = 0; i < Theme::count; i++)		// m88-custom: the themes' items are in two blocks of ids
		if (i == Theme::Get())
			CheckMenuRadioItem(hmenu, ThemeMenuId(i), ThemeMenuId(i), ThemeMenuId(i), MF_BYCOMMAND);
		else
			CheckMenuItem(hmenu, ThemeMenuId(i), MF_BYCOMMAND | MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_TAPEWIN, tapewin.IsShown() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_RECORDWIN, recwin.IsShown() ? MF_CHECKED : MF_UNCHECKED);
	EnableMenuItem(hmenu, IDM_STATUSBAR, MF_ENABLED);		// 全画面でも切り替えられる (メニューバーの右の端か、画面の右下に出す。M88gn)
	CheckMenuItem(hmenu, IDM_FDC_STATUS, (config.flags & Config::showfdcstatus) ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_SOUNDMON, opnmon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_MEMMON, memmon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_CODEMON, codemon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_BPMON, bpmon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_IOBPMON, iobpmon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_WATCHMON, watchmon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_TRACEMON, tracemon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_MNEMMON, mnemmon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_STATMON, statmon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_INFOMON, infomon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_SNDMETER, sndmeter.IsOpen() ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_MEMHEAT, memheat.IsOpen() ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_DISKBROWSER, diskbrowser.IsOpen() ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_DISKDRIVES, diskdrives.IsOpen() ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_SHORTCUTS, shortcuts.IsOpen() ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_QUICKBTN, quickbtn.IsOpen() ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_VOLMIXER, volmixer.IsOpen() ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_SOUNDMUTE, core.GetSound()->IsMuted() ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_DISPPANEL, disppanel.IsOpen() ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_GAMEINFO, gameinfo.IsOpen() ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_GAMEINFOAUTO, config.gameautoapply ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_DBGPANEL, dbgpanel.IsOpen() ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_WORKSPACE, workspace[0].IsOpen() ? MF_CHECKED : MF_UNCHECKED);	// m88-custom
	CheckMenuItem(hmenu, IDM_WORKSPACE2, workspace[1].IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuRadioItem(hmenu, IDM_DOCKINTO_WORKSPACE, IDM_DOCKINTO_MAIN, docktoworkspace ? IDM_DOCKINTO_WORKSPACE : IDM_DOCKINTO_MAIN, MF_BYCOMMAND);
	{								// m88-custom: Extra -> Pane font size
		int fs = WinMonitor::GetFontSizeAll();
		static const int sizes[] = { 10, 12, 14, 16, 18, 20, 24, 32 };
		for (int i = 0; i < 8; i++)
			CheckMenuItem(hmenu, IDM_MONFONTSIZE_10 + i, sizes[i] == fs ? MF_CHECKED : MF_UNCHECKED);
	}
	{								// m88-custom: Hide debug windows
		bool any = AnyDebugWindowOpen();
		char set[1024];
		GetPrivateProfileString("DebugWindows", "Hidden", "", set, sizeof(set), PC8801::GetM88IniPath());
		ModifyMenu(hmenu, IDM_DEBUGWINDOWS, MF_BYCOMMAND | MF_STRING | (any || set[0] ? 0 : MF_GRAYED), IDM_DEBUGWINDOWS,
				   any ? ((config.flag2 & Config::appshortcut) ? "&Hide Debug Windows\tApp+D" : "&Hide Debug Windows\tAlt+D")
					   : ((config.flag2 & Config::appshortcut) ? "Show &Debug Windows Again\tApp+D" : "Show &Debug Windows Again\tAlt+D"));
	}
	CheckMenuItem(hmenu, IDM_LAPMON, lapmon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_LABELMON, lblmon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	{
		static const UINT ids[4] = { IDM_DOCKPANE_LEFT, IDM_DOCKPANE_RIGHT, IDM_DOCKPANE_TOP, IDM_DOCKPANE_BOTTOM };
		for (int i = 0; i < 4; i++)
		{
			CheckMenuItem(hmenu, ids[i], dock.IsPaneShown(i) ? MF_CHECKED : MF_UNCHECKED);
			EnableMenuItem(hmenu, ids[i], fullscreen ? MF_GRAYED : MF_ENABLED);
		}
	}
	CheckMenuItem(hmenu, IDM_SUBLOGMON, sublogmon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_VIDEOMON, videomon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_DBG_TRACE, core.GetDebugger()->IsTraceEnabled() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_DBG_SAVESETTINGS, (config.flag2 & PC8801::Config::savedebugperdisk) ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_BASMON, basmon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_LOADMON, loadmon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_IOMON, iomon.IsOpen() ? MF_CHECKED : MF_UNCHECKED);
	CheckMenuItem(hmenu, IDM_RECORDPCM, core.GetSound()->IsDumping() ? MF_CHECKED : MF_UNCHECKED);
	// 録画 (M88gn): Direct3D 11 で描いているときだけ。録っている間はチェック、形式は変えられない
	CheckMenuItem(hmenu, IDM_VIDEO_RECORD, videorecorder.IsActive() ? MF_CHECKED : MF_UNCHECKED);
	EnableMenuItem(hmenu, IDM_VIDEO_RECORD, (draw.CanCrtFilter() || videorecorder.IsActive()) ? MF_ENABLED : MF_GRAYED);
	{
		int vm = GetPrivateProfileInt("M88p2 for Windows", "VideoMode", 0, PC8801::GetM88IniPath());
		CheckMenuRadioItem(hmenu, IDM_VIDEO_FILTERED, IDM_VIDEO_RAW, vm ? IDM_VIDEO_RAW : IDM_VIDEO_FILTERED, MF_BYCOMMAND);
		EnableMenuItem(hmenu, IDM_VIDEO_FILTERED, videorecorder.IsActive() ? MF_GRAYED : MF_ENABLED);
		EnableMenuItem(hmenu, IDM_VIDEO_RAW, videorecorder.IsActive() ? MF_GRAYED : MF_ENABLED);
		int fps = GetPrivateProfileInt("M88p2 for Windows", "VideoFps", 60, PC8801::GetM88IniPath());
		CheckMenuRadioItem(hmenu, IDM_VIDEO_FPS60, IDM_VIDEO_FPS15,
			fps == 30 ? IDM_VIDEO_FPS30 : fps == 20 ? IDM_VIDEO_FPS20 : fps == 15 ? IDM_VIDEO_FPS15 : IDM_VIDEO_FPS60, MF_BYCOMMAND);
		for (UINT id = IDM_VIDEO_FPS60; id <= IDM_VIDEO_FPS15; id++)
			EnableMenuItem(hmenu, id, videorecorder.IsActive() ? MF_GRAYED : MF_ENABLED);
	}
	
	EnableMenuItem(hmenu, IDM_DUMPCPU1, core.GetCPU1()->GetDumpState() == -1 ? MF_GRAYED : MF_ENABLED);
	CheckMenuItem(hmenu, IDM_DUMPCPU1, core.GetCPU1()->GetDumpState() == 1 ? MF_CHECKED : MF_UNCHECKED);
	EnableMenuItem(hmenu, IDM_DUMPCPU2, core.GetCPU2()->GetDumpState() == -1 ? MF_GRAYED : MF_ENABLED);
	CheckMenuItem(hmenu, IDM_DUMPCPU2, core.GetCPU2()->GetDumpState() == 1 ? MF_CHECKED : MF_UNCHECKED);
	
	if (hmenudbg)
	{
		CheckMenuItem(hmenudbg, IDM_DEBUG_TEXT, (config.flags & Config::specialpalette) ? MF_CHECKED : MF_UNCHECKED);
		int mask = (config.flag2 / Config::mask0) & 7;
		CheckMenuItem(hmenudbg, IDM_DEBUG_GVRAM0, (mask & 1) ? MF_CHECKED : MF_UNCHECKED);
		CheckMenuItem(hmenudbg, IDM_DEBUG_GVRAM1, (mask & 2) ? MF_CHECKED : MF_UNCHECKED);
		CheckMenuItem(hmenudbg, IDM_DEBUG_GVRAM2, (mask & 4) ? MF_CHECKED : MF_UNCHECKED);
	}

	MakeSnapshotMenu();
	return 0;
}


// ---------------------------------------------------------------------------
//	WinUI::WmSize
//	WM_SIZE
//
LRESULT WinUI::WmSize(HWND hwnd, WPARAM wp, LPARAM lp)
{
	if (sizemoving)
		Snap::MainChanged();		// m88-custom: the windows snapped to it move along
	if (wp != SIZE_MINIMIZED)
		statusdisplay.Layout();
	dock.SetTopInset(TitleHeight());		// タイトルの段 (M88gn)
	InvalidateTitle();
	active = wp != SIZE_MINIMIZED;
	draw.Activate(active);
	draw.PlacePowerOff();			// m88-custom: the Power OFF panel follows the window
	if (fullscreen && active)
		draw.Resize(640, 400);		// 全画面: 描く範囲をウィンドウいっぱいに合わせ直す
	else if (dockactive && active)
		dock.Layout();				// ドックモード: ペインと画面を並べ直す (M88gn)
	if (mousecaptured)
	{
		if (wp == SIZE_MINIMIZED)
			UpdateMouse(true);
		else if (!config.mousefree)
			M88ClipCursor(hwnd, CLIPCURSOR_MOUSE, 0);		// m88-custom: the picture moved
	}
	return DefWindowProc(hwnd, WM_SIZE, wp, lp);
}

// ---------------------------------------------------------------------------
//	WinUI::ReportError
//	エラー表示
//
// ---------------------------------------------------------------------------
//	m88-custom: the folders next to M88.exe for the files M88 doesn't ship with
//	  bios      the ROMs (*.rom)
//	  SBIIwav   the YM2608 rhythm samples of the Sound Board II (2608_*.wav)
//	  fddsound  the drive sounds (headup.wav, headdown.wav, seek.wav; WinCore::Init picks the folder)
//	They are made at startup if they aren't there. Each one is used once it holds its files, so a
//	setup with everything still next to M88.exe keeps working. BIOSPath in the INI overrides bios.
//	Called while M88 starts, with the current folder still the starting folder (or BIOSPath).
//	Says which required ROMs are missing and where to put them; false when M88 can't start
//
static bool FolderHas(const char* dir, const char* pattern)
{
	char path[MAX_PATH];
	_snprintf_s(path, MAX_PATH, _TRUNCATE, "%s\\%s", dir, pattern);
	WIN32_FIND_DATA fd;
	HANDLE h = FindFirstFile(path, &fd);
	if (h == INVALID_HANDLE_VALUE)
		return false;
	FindClose(h);
	return true;
}

bool WinUI::UseCustomFolders()
{
	char bios[MAX_PATH], sbii[MAX_PATH], fdd[MAX_PATH], start[MAX_PATH];
	_snprintf_s(bios, MAX_PATH, _TRUNCATE, "%sbios", m88dir);
	_snprintf_s(sbii, MAX_PATH, _TRUNCATE, "%sSBIIwav", m88dir);
	_snprintf_s(fdd, MAX_PATH, _TRUNCATE, "%sfddsound", m88dir);
	CreateDirectory(bios, 0);		// does nothing if it's already there
	CreateDirectory(sbii, 0);
	CreateDirectory(fdd, 0);

	GetCurrentDirectory(MAX_PATH, start);
	ChooseBiosDir(start);

	// the rhythm samples: SBIIwav once it has one, else the ROM folder as before
	if (FolderHas(sbii, "2608_*.wav"))
	{
		char dir[MAX_PATH];
		_snprintf_s(dir, MAX_PATH, _TRUNCATE, "%s\\", sbii);
		PC8801::OPNIF::SetRhythmDir(dir);
	}
	else
		PC8801::OPNIF::SetRhythmDir("");

	// the ROMs are checked once the machine preset (and its ROM folder) is known: StartROMCheck
	return true;
}

// A required ROM missing (looked for as M88 reads them: the preset's folder, then the ROM folder): M88
// starts anyway, with the power off, so the ROMs can be put in place (Extra -> Find BIOS Files);
// turning it on looks for them again (ROMsReady)
void WinUI::StartROMCheck()
{
	char list[512];
	bool fatal;
	if (!BiosDialog::CheckRequired(biosdir, list, sizeof(list), &fatal, ROMDir::GetModelDir()))
		return;
	romsmissinglist = list;
	romsmissing = fatal;
	UpdateROMNote();				// off: the power-off panel says what's missing, and opens Find BIOS Files
}

// m88-custom: under POWER OFF, while M88 waits for ROMs: which, and a line that opens Find BIOS Files
void WinUI::UpdateROMNote()
{
	std::wstring names;				// the list is one name a line: on the panel, one line that wraps
	for (const char* p = romsmissinglist.c_str(); *p; )
	{
		while (*p && isspace((uchar) *p))
			p++;
		const char* e = p;
		while (*e && !isspace((uchar) *e))
			e++;
		if (e > p)
			names += (names.empty() ? L"" : L", ") + std::wstring(p, e);
		p = e;
	}
	if (romsmissing)
		draw.SetPowerOffNote(Lang::TF(L"ROMs missing: %1", names),
			Lang::TW(L"Click here to find them in your files (Extra -> Find BIOS Files)"), IDM_ROMIDENT);
	else
		draw.SetPowerOffNote(std::wstring(), std::wstring(), 0);
}

// The ROM folder (biosdir), made the current folder: BIOSPath if set (LoadConfigDirectory has gone
// there), else bios once it has a ROM, or when fallback (the starting folder, as M88 always read
// the ROMs from) has none either: a new setup gets the model folders in bios, not next to M88.exe
void WinUI::ChooseBiosDir(const char* fallback)
{
	char bios[MAX_PATH], set[MAX_PATH];
	_snprintf_s(bios, MAX_PATH, _TRUNCATE, "%sbios", m88dir);
	GetPrivateProfileString("M88p2 for Windows", "BIOSPath", ";", set, MAX_PATH, m88ini);
	if (set[0] == ';')
	{
		if (FolderHas(bios, "*.rom") || !FolderHas(fallback, "*.rom"))
			SetCurrentDirectory(bios);
		else
			SetCurrentDirectory(fallback);
	}
	else if (biosdir[0])
		SetCurrentDirectory(biosdir);
	GetCurrentDirectory(MAX_PATH, biosdir);		// the ROMs are read from here (Find BIOS Files)
}

// m88-custom: BIOS files outside the bios folder, with no BIOSPath: read from there (next to M88.exe, as
// other M88 versions keep them, or in the folder M88 started from), or not read at all (next to M88.exe
// while bios has some too, put there by mistake). Before Find BIOS Files, offers to move them into bios,
// each into the folder its contents belong in (RomMove), and shows where each goes. Preset folders made
// beside them (Find BIOS Files installs into <ROM folder>\<preset>) move too. Nothing is overwritten.
// True when something moved. Files in bios itself that aren't a PC-8801's own (E1.rom to E8.rom, the pseudo
// BIOS) are offered a place of their own the same way
bool WinUI::OfferMoveROMs()
{
	char bios[MAX_PATH], set[MAX_PATH];
	_snprintf_s(bios, MAX_PATH, _TRUNCATE, "%sbios", m88dir);
	GetPrivateProfileString("M88p2 for Windows", "BIOSPath", ";", set, MAX_PATH, m88ini);
	if (set[0] != ';')
		return false;
	bool unread = false, loose = true;
	const char* dir = biosdir;
	if (!_stricmp(biosdir, bios) || !FolderHas(biosdir, "*.rom"))
	{
		std::string e = m88dir;
		while (!e.empty() && e.back() == '\\')
			e.pop_back();
		loose = FolderHas(e.c_str(), "*.rom");
		unread = true;
		dir = m88dir;
	}
	auto Wide = [](const char* s) {
		int n = MultiByteToWideChar(CP_ACP, 0, s, -1, 0, 0);
		std::wstring w(n > 0 ? n - 1 : 0, 0);
		if (n > 1)
			MultiByteToWideChar(CP_ACP, 0, s, -1, &w[0], n);
		return w;
	};
	std::string from = dir, exe = m88dir;
	while (!from.empty() && from.back() == '\\')
		from.pop_back();
	while (!exe.empty() && exe.back() == '\\')
		exe.pop_back();
	std::vector<std::string> models;
	for (int i = 0; i < Machine::Count(); i++)
		models.push_back(Machine::Get(i).id);
	models.push_back(Machine::Get(Machine::Count()).id);		// PBIOS
	std::string addons = Addons::Folder();
	addons.pop_back();
	HCURSOR cursor = SetCursor(LoadCursor(0, IDC_WAIT));
	RomMove::Result plan = RomMove::Plan(loose ? from : std::string(), bios, addons, models, machinerom);
	SetCursor(cursor);
	// only files in bios itself: asked once a run, as they can stay there
	static bool askedbios = false;
	if (!loose)
	{
		if (askedbios || !plan.Moves())
			return false;
		askedbios = true;
	}

	// the folders, each with its files: "bios\SR: N88.rom, old.rom (as N80.rom)"
	auto folders = [&](RomMove::Why why) {
		std::wstring list;
		for (int m = RomMove::toaddons; m < int(models.size()); m++)
		{
			std::wstring line;
			for (auto& i : plan.items)
				if (i.why == why && i.model == m)
				{
					line += (line.empty() ? L"" : L", ") + Wide(i.file.c_str());
					if (_stricmp(i.file.c_str(), i.name.c_str()))
						line += L" " + Lang::TF(L"(as %1)", Wide(i.name.c_str()));
				}
			if (!line.empty())
				list += L"\n    " + (m == RomMove::toaddons ? std::wstring(L"addons") : m < 0 ? Lang::TW(L"bios (shared)") : L"bios\\" + Wide(models[m].c_str())) + L": " + line;
		}
		return list;
	};
	auto names = [&](RomMove::Why why) {
		std::wstring line;
		for (auto& i : plan.items)
			if (i.why == why)
				line += (line.empty() ? L"" : L", ") + Wide(i.file.c_str());
		return line.empty() ? line : L"\n    " + line;
	};
	auto staying = [&]() {
		std::wstring s, l;
		if (!(l = folders(RomMove::same)).empty())
			s += L"\n\n" + Lang::TW(L"These stay: the same file is there already.") + l;
		if (!(l = folders(RomMove::different)).empty())
			s += L"\n\n" + Lang::TW(L"These stay: a different file of that name is there.") + l;
		if (!(l = folders(RomMove::hidden)).empty())
			s += L"\n\n" + Lang::TW(L"These stay: PC88.rom and separate files don't go together in one folder (M88 would read only PC88.rom).") + l;
		if (!(l = names(RomMove::unused)).empty())
			s += L"\n\n" + Lang::TW(L"These stay: PC-88VA files, which M88 doesn't use.") + l;
		if (!(l = names(RomMove::failed)).empty())
			s += L"\n\n" + Lang::TW(L"These stay: they couldn't be read or moved (in use?).") + l;
		return s;
	};

	// preset folders made beside the files
	std::vector<int> whole;
	std::wstring wholelist;
	for (int i = 0; i < Machine::Count(); i++)
	{
		char src[MAX_PATH], dst[MAX_PATH];
		Machine::ModelDir(from.c_str(), models[i].c_str(), src, MAX_PATH);		// only a folder with ROMs in it
		Machine::ModelDir(bios, models[i].c_str(), dst, MAX_PATH);
		if (loose && src[0] && !dst[0])
		{
			whole.push_back(i);
			wholelist += (wholelist.empty() ? L"\n    " : L", ") + Wide(models[i].c_str()) + L"\\";
		}
	}

	std::wstring q = Lang::TF(
		!loose ? L"Some files in the bios folder (%1) aren't a PC-8801's own BIOS. M88-Custom keeps them apart: add-on files in addons, the pseudo BIOS in bios\\PBIOS."
		: !_stricmp(from.c_str(), exe.c_str())
		? L"There are BIOS files next to M88.exe (%1). M88-Custom keeps them in the bios folder, each preset's own in a folder of its own."
		: L"There are BIOS files in %1, outside the bios folder. M88-Custom keeps them in the bios folder, each preset's own in a folder of its own.",
		Wide(loose ? from.c_str() : bios));
	if (!plan.Moves() && whole.empty())
	{
		// nothing to move: said once for the same files, not each time
		static std::wstring told;
		std::wstring s = staying();
		if (!s.empty() && s != told)
		{
			told = s;
			Lang::MessageBox(hwnd, q + s, L"M88-Custom", MB_ICONINFORMATION | MB_OK);
		}
		return false;
	}
	if (plan.Moves())
		q += L"\n\n" + Lang::TW(L"They would move here:") + folders(RomMove::go);
	if (!wholelist.empty())
		q += L"\n\n" + Lang::TW(L"These preset folders would move into bios:") + wholelist;
	q += staying();
	bool erom = false;
	for (auto& i : plan.items)
		erom |= i.why == RomMove::go && i.model == RomMove::toaddons;
	if (erom)
		q += L"\n\n" + Lang::TW(L"Files in addons are used only with their add-on switched on (Extra -> Add-ons).");
	if (!unread && !plan.sharedbasic)
		q += L"\n\n" + Lang::TW(L"Every preset borrows these files now. After the move, a preset with no BIOS files of its own won't start until it gets some (Find BIOS Files shows which).");
	q += L"\n\n" + Lang::TW(L"Nothing is overwritten. Move them now?");
	if (Lang::MessageBox(hwnd, q, L"M88-Custom", MB_ICONQUESTION | MB_YESNO) != IDYES)
		return false;

	CreateDirectory(bios, 0);
	int moved = 0;
	std::wstring kept;
	for (int i = 0; i < Machine::Count(); i++)
	{
		std::string src = from + "\\" + models[i], dst = std::string(bios) + "\\" + models[i];
		if (std::find(whole.begin(), whole.end(), i) == whole.end())
		{
			RemoveDirectory(src.c_str());	// the empty one M88 made at startup: in bios instead
			CreateDirectory(dst.c_str(), 0);
			continue;
		}
		RemoveDirectory(dst.c_str());		// an empty one is replaced; one with files stays
		if (MoveFile(src.c_str(), dst.c_str()))
			moved++;
		else
			kept += L"\n    " + Wide(models[i].c_str()) + L"\\";
	}
	moved += RomMove::Move(bios, addons, models, &plan);
	// an extension ROM of the user's own that M88 was reading stays in use
	for (auto& i : plan.items)
		if (i.why == RomMove::go && i.model == RomMove::toaddons && (!unread || i.dir == bios) && Addons::IsERomName(i.file)
			&& !Addons::FindERom(i.name[1] - '0', std::string(bios) + "\\").diskdrv)
			Addons::Set(i.name, true);
	for (int i = 0; i < int(models.size()); i++)
		for (auto& it : plan.items)
			if (it.why == RomMove::go && it.model == i)
			{
				RomIdentDialog::WriteCRCList(std::string(bios) + "\\" + models[i], std::vector<std::pair<std::string, std::string>>());
				break;
			}
	kept += names(RomMove::failed);
	ChooseBiosDir(from.c_str());			// bios, once it has a ROM
	SetMachineROMDir(machinerom);
	// Custom reads the shared folder. With no BASIC left there, it reads the folder its files went into
	if (machine == Machine::custom && !machinerom[0] && plan.setmodel >= 0 && !plan.sharedbasic)
	{
		SetMachineROMDir(models[plan.setmodel].c_str());
		Machine::Take(&customset, config, machinerom);
		Machine::SaveCustom(customset, m88ini);
	}
	if (!kept.empty())
		Lang::MessageBox(hwnd, Lang::TF(L"These couldn't be moved (in use?) and stay where they were:%1", kept),
			L"M88-Custom", MB_ICONWARNING | MB_OK);
	return moved > 0;
}

void WinUI::MissingROMsMessage(const char* list)
{
	auto Wide = [](const char* s) {
		int n = MultiByteToWideChar(CP_ACP, 0, s, -1, 0, 0);
		std::wstring w(n > 0 ? n - 1 : 0, 0);
		if (n > 1)
			MultiByteToWideChar(CP_ACP, 0, s, -1, &w[0], n);
		return w;
	};
	// the preset's own folder, and the shared one every preset falls back to
	std::wstring folder = Wide(biosdir), own = folder;
	if (machinerom[0])
		own += L"\\" + Wide(machinerom);
	std::wstring msg = Lang::TF(machinerom[0]
		? L"These ROM files are still missing:\n\n    %1\n\nPut them in this preset's folder:\n    %2\nor, for every preset, in:\n    %3\n\nThe power stays off until they're in place. Look for them in your files now (Extra -> Find BIOS Files)?"
		: L"These ROM files are still missing:\n\n    %1\n\nPut them in:\n    %3\n\nThe power stays off until they're in place. Look for them in your files now (Extra -> Find BIOS Files)?",
		Wide(list), own, folder);
	if (Lang::MessageBox(hwnd, msg, L"M88-Custom", MB_ICONWARNING | MB_YESNO) == IDYES)
		PostMessage(hwnd, WM_COMMAND, IDM_ROMIDENT, 0);
}

// m88-custom: Find BIOS Files copied ROMs into these presets' folders. Off for missing ROMs: on, when they're
// all there now. The running preset's folder got some: read them now if the user wants (a power cycle)
void WinUI::ROMsInstalled(const std::vector<std::string>& ids)
{
	if (ids.empty())
		return;
	if (romsmissing)
	{
		char cwd[MAX_PATH], list[512];
		GetCurrentDirectory(MAX_PATH, cwd);
		SetMachineROMDir(machinerom);
		bool fatal = false;
		bool ready = !(BiosDialog::CheckRequired(biosdir, list, sizeof(list), &fatal, ROMDir::GetModelDir()) && fatal);
		SetCurrentDirectory(cwd);
		if (ready)
			PowerCycle(false);			// PowerOn -> ROMsReady reads them
		else
		{
			romsmissinglist = list;
			UpdateROMNote();
		}
		return;
	}
	bool mine = false;
	for (auto& id : ids)
		if (machinerom[0] && !_stricmp(id.c_str(), machinerom))
			mine = true;
	if (!mine)
		return;
	SetMachineROMDir(machinerom);		// the folder may have had no .rom before
	SetGUIFlag(true);
	int r = Lang::MessageBox(hwnd, Lang::T("New ROMs are in the running preset's folder. Read them now? The machine is power-cycled (memory is cleared)."),
		"M88-Custom", MB_ICONQUESTION | MB_YESNO);
	SetGUIFlag(false);
	if (r == IDYES)
		MachineReload();
}

// Before the power goes on, after M88 started without a required ROM: looks again. Still missing:
// says so, and the power stays off (false). There now: reads every ROM, as a power cycle with them
bool WinUI::ROMsReady()
{
	if (!romsmissing)
		return true;
	char cwd[MAX_PATH], list[512];
	GetCurrentDirectory(MAX_PATH, cwd);
	ChooseBiosDir(biosdir);
	SetMachineROMDir(machinerom);		// a model folder that has its ROMs now
	bool fatal = false;
	if (BiosDialog::CheckRequired(biosdir, list, sizeof(list), &fatal, ROMDir::GetModelDir()) && fatal)
	{
		SetCurrentDirectory(cwd);
		SetGUIFlag(true);
		romsmissinglist = list;
		UpdateROMNote();
		MissingROMsMessage(list);
		SetGUIFlag(false);
		return false;
	}
	romsmissing = false;
	UpdateROMNote();
	core.PowerCycle(true);				// the ROMs are opened by name from biosdir, the current folder
	SetCurrentDirectory(cwd);
	return true;
}
void WinUI::ReportError()
{
	if (errorshown)
		return;
	const char* errtext = Error::GetErrorText();
	if (errtext)
	{
		::MessageBox(hwnd, errtext, "M88", MB_ICONERROR | MB_OK);
	}
}

// ---------------------------------------------------------------------------
//	WinUI::ReportError
//
LRESULT WinUI::M88ApplyConfig(HWND, WPARAM newconfig, LPARAM)
{
	if (newconfig)
	{
		// 乱暴ですな。
		if (memcmp(&config, (PC8801::Config*)newconfig, sizeof(PC8801::Config)))
		{
			// ウィンドウモードの二倍拡大が変更された時だけ
			// ディスプレイモードの変更を呼びたい
			// 「画面2倍」は表示の倍率 (Control → Window scale) の 1 / 2 と同じ。変えなければ今の倍率のまま
			bool stretchchanged = ((config.flag2 ^ ((PC8801::Config*)newconfig)->flag2) & PC8801::Config::stretchx2) != 0;
			bool changedisplay = stretchchanged && !fullscreen;
			int scale = config.screenscale;

			config = *((PC8801::Config*)newconfig);
			config.screenscale = stretchchanged ? ((config.flag2 & PC8801::Config::stretchx2) ? 2 : 1) : scale;
			// m88-custom: another machine picked on the CPU page. SelectMachine asks, then sets the
			// model's settings over the others and power-cycles; cancelled, the rest still applies
			int want = config.machine;
			config.machine = machine;
			if (want == machine || !SelectMachine(want))
				ApplyConfig();


			// ディスプレイモード変更要求
			if (changedisplay) ChangeDisplayType(false);
		}
	}
	return 0;
}

// ---------------------------------------------------------------------------
//	CRT 風のフィルターの設定を描画に渡す
//
void WinUI::SetCrtFilter()
{
	// 画面の回転。窓の大きさに使った向きと変われば、窓の大きさを直す (全画面なら描く範囲だけ)
	draw.SetRotation(Limit(config.screenrotate, 3, 0));
	int rot = draw.CanCrtFilter() ? Limit(config.screenrotate, 3, 0) : 0;
	if ((rot & 1) != (appliedrot & 1))
	{
		if (fullscreen)
			appliedrot = rot;
		else
			ResizeWindow(640, 400);
	}
	int a[7];
	MakeCrtFilterArgs(config, a);		// 決め方は screencfg.cpp (画面の設定の窓のサンプルと共通)
	draw.SetCrtFilter(a[0], a[1], a[2], a[3], a[4], a[5], a[6]);
	draw.SetBrightness(config.brightness, config.interlacebright);	// m88-custom
	draw.SetShader(config.ShaderPreset(), config.shaderraster != 0);	// m88-custom: librashader (only the Direct3D 11 drawer uses it)
}

// ---------------------------------------------------------------------------
//	WinUI::ApplyConfig
//
void WinUI::ApplyConfig()
{
	MachineGuard();		// m88-custom: a setting that leaves the selected model makes it Custom, or is undone
	statusdisplay.SetMachine(machine == Machine::custom ? "Custom" : Machine::Get(machine).name);


	Snap::SetOptions(config.snapwindows != 0, config.snapfollow != 0, config.snapgap);	// m88-custom
	config.mainsubratio = 
		(config.clock >= 60 || (config.flags & Config::fullspeed)) ? 2 : 1;
	if (config.dipsw != 1)
	{
		config.flags &= ~Config::specialpalette;
		config.flag2 &= ~(Config::mask0 | Config::mask1 | Config::mask2);
	}
		
	core.ApplyConfig(&config);
	keyif.ApplyConfig(&config);
	draw.SetPriorityLow((config.flags & Config::drawprioritylow) != 0);
	SetCrtFilter();
	core.GetDebugger()->SetIntSkipEnabled(!(config.flag2 & PC8801::Config::disableintskip));

	MENUITEMINFO mii;
	memset(&mii, 0, sizeof(mii));
	mii.cbSize = WINVAR(MIISIZE);
	mii.fMask = MIIM_TYPE;
	mii.fType = MFT_STRING;
	mii.dwTypeData = (config.flags & Config::disablef12reset) ? "&Reset" : "&Reset\tF12";
	SetMenuItemInfo(hmenumain, IDM_RESET, false, &mii);
	ShowStatusWindow();

	if (config.dipsw == 1)
	{
		if (!hmenudbg)
		{
			hmenudbg = LoadMenu(hinst, MAKEINTRESOURCE(IDR_MENU_DEBUG));

			mii.fMask = MIIM_TYPE | MIIM_SUBMENU;
			mii.fType = MFT_STRING;
			mii.dwTypeData = "Control &Plane";
			mii.hSubMenu = hmenudbg;
			SetMenuItemInfo(hmenudebugbar ? hmenudebugbar : hmenumain, IDM_WATCHREGISTER, false, &mii);
		}
	}
	else
	{
		mii.fMask = MIIM_TYPE | MIIM_SUBMENU;
		mii.fType = MFT_STRING;
		mii.dwTypeData = "Show &Register";
		mii.hSubMenu = 0;
		SetMenuItemInfo(hmenudebugbar ? hmenudebugbar : hmenumain, IDM_WATCHREGISTER, false, &mii);
		hmenudbg = 0;
	}
	ApplyDebugMenu();		// m88-custom: DebugMenu
	UpdateMouse(false);		// m88-custom: the PC-8801 mouse may have been turned on or off
	RestartCursorTimer();	// m88-custom: HideCursorDelayTime / HideCursorWindow
	ApplyTopmost();			// m88-custom: WindowForeground
	ApplyScreenSaver();		// m88-custom: DisableScreenSaver
	ApplyDriveMenuOrder();	// m88-custom: SwapDriveMenu
}

// m88-custom: DebugMenu (Configure -> その他 -> デバッガーを使用). Off, the Debug menu is taken off the
// menu bar (the title row, the right-click menu and the full-screen menu all list hmenumain), so the
// others close up. The menu itself is kept, with its place and name, and put back when it is turned
// on. Its commands and keys keep working either way; only the menu is hidden
void WinUI::ApplyDebugMenu()
{
	if (!hmenumain)
		return;
	bool show = config.debugmenu != 0;
	bool changed = false;
	if (!show && !hmenudebugbar)
	{
		int n = GetMenuItemCount(hmenumain);
		for (int i = 0; i < n; i++)
		{
			HMENU sub = GetSubMenu(hmenumain, i);
			if (!sub || GetMenuState(sub, IDM_DBG_PAUSE, MF_BYCOMMAND) == (UINT) -1)
				continue;
			if (!GetMenuString(hmenumain, i, debugbartext, sizeof(debugbartext), MF_BYPOSITION))
				lstrcpy(debugbartext, "D&ebug");
			if (RemoveMenu(hmenumain, i, MF_BYPOSITION))
			{
				hmenudebugbar = sub;
				debugbarpos = i;
				changed = true;
			}
			break;
		}
	}
	else if (show && hmenudebugbar)
	{
		if (InsertMenu(hmenumain, debugbarpos, MF_BYPOSITION | MF_POPUP | MF_STRING, (UINT_PTR) hmenudebugbar, debugbartext))
		{
			hmenudebugbar = 0;
			changed = true;
		}
	}
	if (changed)
	{
		if (GetMenu(hwnd) == hmenumain)
			DrawMenuBar(hwnd);
		InvalidateTitle();
	}
}

// m88-custom: SwapDriveMenu (M88 kai), an INI-only setting (the Disk menu item was removed 2026-12-12).
// M88 kai swaps its Drive 1 and Drive 2 menus on the menu bar;
// here they're the first two items of the Disk menu, so Drive 2 moves above Drive 1. Everything
// else finds them by command ID, so their order doesn't matter to it
void WinUI::ApplyDriveMenuOrder()
{
	for (int i = GetMenuItemCount(hmenumain) - 1; i >= 0; i--)
	{
		HMENU m = GetSubMenu(hmenumain, i);
		if (!m)
			continue;
		// by GetMenuItemInfo: GetMenuItemID gives -1 for an item with a submenu (a drive's disks or history)
		int p1 = -1, p2 = -1;
		for (int j = GetMenuItemCount(m) - 1; j >= 0; j--)
		{
			MENUITEMINFO mii;
			memset(&mii, 0, sizeof(mii));
			mii.cbSize = WINVAR(MIISIZE);
			mii.fMask = MIIM_ID;
			if (GetMenuItemInfo(m, j, true, &mii))
			{
				if (mii.wID == IDM_DRIVE_1)
					p1 = j;
				else if (mii.wID == IDM_DRIVE_2)
					p2 = j;
			}
		}
		if (p1 < 0 || p2 < 0)
			continue;
		if ((p2 < p1) == (config.swapdrivemenu != 0))
			return;
		// move the lower of the two above the other
		int from = Max(p1, p2), to = Min(p1, p2);
		char text[MAX_PATH];
		MENUITEMINFO mii;
		memset(&mii, 0, sizeof(mii));
		mii.cbSize = WINVAR(MIISIZE);
		mii.fMask = MIIM_ID | MIIM_STATE | MIIM_SUBMENU | MIIM_TYPE;
		mii.dwTypeData = text;
		mii.cch = sizeof(text);
		if (!GetMenuItemInfo(m, from, true, &mii))
			return;
		RemoveMenu(m, from, MF_BYPOSITION);		// keeps the submenu
		InsertMenuItem(m, to, true, &mii);
		return;
	}
}

// ---------------------------------------------------------------------------
//	WinUI::Reset
//
void WinUI::Reset(bool ask)
{
	if (poweroff)			// m88-custom: Power OFF: turning it on is a power cycle, without asking
	{
		PowerCycle(false);
		return;
	}
	if (ask && (config.flags & Config::askbeforereset))
	{
		SetGUIFlag(true);
		int res = Lang::MessageBox(hwnd, "リセットしますか？", "M88", MB_ICONQUESTION | MB_OKCANCEL | MB_DEFBUTTON2);
		SetGUIFlag(false);
		if (res != IDOK)
			return;
	}
	ApiKeysClear();			// API で押したままのキーはリセットで離す (M88gn)
	GameInfoAutoApply();	// m88-custom: a new disk in drive 1: the settings gamedb.json gives
	MachineGuard();			// m88-custom: a clock or BASIC mode the selected model doesn't have
	if (gameinforeload)
	{
		MachineReload();	// m88-custom: Game info swapped the ROMs: a power cycle with them
		return;
	}
	keyif.ApplyConfig(&config);
	core.ApplyConfig(&config);
	core.Reset();
	ApiOnReset(false);
}


// ---------------------------------------------------------------------------
//	電源の入れ直し (M88gn): メモリ (メイン RAM・GVRAM・テキスト VRAM・拡張 RAM・サブシステムの RAM) を
//	起動時の値にしてからリセットする。ふつうのリセット (Reset) はメモリを残す (実機のリセットスイッチと同じ)
//
void WinUI::PowerCycle(bool ask)
{
	if (ask && (config.flags & Config::askbeforereset))
	{
		SetGUIFlag(true);
		int res = Lang::MessageBox(hwnd, "電源を入れ直しますか？ (メモリの中身は消えます)", "M88", MB_ICONQUESTION | MB_OKCANCEL | MB_DEFBUTTON2);
		SetGUIFlag(false);
		if (res != IDOK)
			return;
	}
	ApiKeysClear();
	PowerOn();				// m88-custom: Power OFF
	if (poweroff)			// m88-custom: a required ROM is still missing
		return;
	GameInfoAutoApply();	// m88-custom
	MachineGuard();			// m88-custom
	if (gameinforeload)
	{
		MachineReload();	// m88-custom
		return;
	}
	keyif.ApplyConfig(&config);
	core.ApplyConfig(&config);
	core.PowerCycle();

	ApiOnReset(true);
}

// ---------------------------------------------------------------------------
//	ChangeDiskImage
//	ディスク入れ替え
//
// m88-custom: Drive N -> Write-protect (also the WP tag in Extra -> Disk drives): moves the tab of the disk in the
// drive. Many disk images carry the flag by mistake, so a game can't save. It's written into the image's header
// (DiskManager::SetWriteProtect): for a disk from a zip or 7z that's its working copy in Saves, never the archive;
// a disk image opened directly is changed itself, which is said once (the user may want to keep a copy).
void WinUI::ToggleWriteProtect(int drive)
{
	if (drive < 0 || drive > 1 || !DiskMounted(drive))
		return;
	bool on = !diskmgr->IsWriteProtected(drive);
	const char* ini = PC8801::GetM88IniPath();
	if (!diskinfo[drive].source[0] && !diskmgr->IsReadOnlyFile(drive) && !GetPrivateProfileInt("M88-Custom", "WriteProtectNoticeShown", 0, ini))
	{
		const char* name = diskinfo[drive].filename;		// the file's name, without its folder
		for (const char* p = name; *p; p++)
		{
			if (IsDBCSLeadByte((BYTE) *p) && p[1])
				p++;
			else if (*p == '\\' || *p == '/')
				name = p + 1;
		}
		std::wstring wname(MAX_PATH, 0);
		wname.resize(MultiByteToWideChar(CP_ACP, 0, name, -1, &wname[0], MAX_PATH) - 1);
		if (Lang::MessageBox(hwnd, Lang::TF(L"This changes the write-protect flag in the disk image file itself (%1).\n\n"
				L"A disk image opened directly is used as the real disk: games save into it too. If you want the original "
				L"unchanged, keep a copy of it, or open it from a zip or 7z file (M88-Custom then works on a copy).\n\n"
				L"Change it? (This message is shown once.)", wname), L"M88", MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
			return;
		WritePrivateProfileString("M88-Custom", "WriteProtectNoticeShown", "1", ini);
	}
	switch (diskmgr->SetWriteProtect(drive, on))
	{
	case DiskManager::wp_done:
		statusdisplay.Show(50, 3000, on ? "Drive %d: write-protected" : "Drive %d: write-protect off", drive + 1);
		for (int d = 0; d < 2; d++)		// the WP marks of the disks in both drive menus
			CreateDiskMenu(d);
		break;
	case DiskManager::wp_readonlyfile:
		Lang::MessageBox(hwnd, "The disk image file is read-only (in Windows, or it was opened read-only), so its write-protect "
			"flag can't be changed.\n\nTo change it, clear the file's read-only setting in Windows (its Properties), "
			"then put the disk in again.", "M88", MB_OK | MB_ICONINFORMATION);
		break;
	default:
		statusdisplay.Show(50, 3000, "Drive %d: the write-protect flag couldn't be written", drive + 1);
		break;
	}
}

// m88-custom: Drive N -> Eject and Disk -> Eject all. Empties the drive and closes its image, so the
// drive menu goes back to Open... and the history, and the file is free again (an image in a drive
// is open without sharing). Drive N -> No disk is different: it takes the disk out but keeps the
// image open, so a disk of it can go back in at once (software that waits for the next disk).
// The same as the API's eject, with the sound of taking a disk out. false: nothing was in the drive
bool WinUI::EjectDisk(int drive)
{
	bool was = DiskMounted(drive);
	if (!was && !diskinfo[drive].filename[0])
		return false;
	ApiEjectDisk(drive);
	if (was)
		core.FDDMechSound(false);		// taken out
	snapshotchanged = true;
	return true;
}

void WinUI::ChangeDiskImage(HWND hwnd, int drive)
{
	HANDLE hthread = GetCurrentThread();
	int prev = GetThreadPriority(hthread);
	SetThreadPriority(hthread, THREAD_PRIORITY_ABOVE_NORMAL);
	
	SetGUIFlag(true);
	
	bool was = DiskMounted(drive);
	bool was1 = DiskMounted(1);
	if (!diskmgr->Unmount(drive))
	{
		Lang::MessageBox(hwnd,
			"DiskManger::Unmount failed\nディスクの取り外しに失敗しました.",
			"M88",
			MB_ICONERROR | MB_OK);
	}
	if (was)
		core.FDDMechSound(false);			// 取り出す音

	OFNV5 ofn;
	memset(&ofn, 0, sizeof(ofn));
	ofn.lStructSize = WINVAR(OFNSIZE);
	ofn.FlagsEx = 0;		// 位置バーを消す指定 (OFN_EX_NOPLACESBAR) を付けると、Windows が古い形のダイアログを出す (DPI 対応の窓ではツールバーのアイコンが小さい)

	char filename[MAX_PATH];
	filename[0] = 0;
	
	ofn.hwndOwner = hwnd;
	ofn.lpstrFilter = "Support disk image (*.d88;*.fdx;*.zip;*.7z)\0*.d88;*.fdx;*.zip;*.7z\0"	// m88-custom: zip, 7z
					  "All Files (*.*)\0*.*\0";
	ofn.lpstrFile = filename;
	ofn.nMaxFile = MAX_PATH;
	ofn.Flags = OFN_CREATEPROMPT | OFN_SHAREAWARE | OFN_NOCHANGEDIR;
	ofn.lpstrDefExt = "d88";
	ofn.lpstrTitle = "Open disk image";
	
	(*EnableIME)(hwnd, true);
	bool isopen = !!GetOpenFileName(&ofn);
	(*EnableIME)(hwnd, false);
	if (isopen && OpenArchiveTape(filename))
		isopen = false;		// m88-custom: an archive of tapes only went to the tape recorder; the drive stays empty

	if (isopen)
	{
		// 指定されたファイルは存在するか？
		bool createnew = false;
		if (!diskmgr->IsImageOpen(filename))
		{
			FileIO file;
			if (!file.Open(filename, FileIO::readonly))
			{
				if (file.GetError() == FileIO::file_not_found)
				{
					// 拡張子の制限
					char ext[_MAX_EXT];
					_splitpath(filename, NULL, NULL, NULL, ext);
					if (stricmp(ext, ".d88") != 0 && stricmp(ext, ".fdx") != 0) {
						Lang::MessageBox(hwnd, "拡張子はd88またはfdxを指定してして下さい", "M88", MB_ICONERROR | MB_OK);
						return;
					}

					// ファイルが存在しない
					createnew = true;
					if (!newdisk.Show(hinst, hwnd))
						return;
				}
				else
				{
					// 何らかの理由でアクセスできない
					return;
				}
			}
		}

		OpenDiskImage(drive, filename, ofn.Flags & OFN_READONLY, 0, createnew);

		if (createnew && diskmgr->GetNumDisks(drive) == 0)
		{
			diskmgr->AddDisk(drive, newdisk.GetTitle(), newdisk.GetType());
			OpenDiskImage(drive, filename, 0, 0, false);
			if (newdisk.DoFormat())
				diskmgr->FormatDisk(drive);
		}
		if (DiskMounted(drive))
			core.FDDMechSound(true);		// 入れる音
		const char* next;
		int nextid;
		if (drive == 0 && !diskinfo[1].filename[0] && NextDisk(0, next, nextid))	// m88-custom: also from a zip
		{
			OpenDiskImage(1, next, ofn.Flags & OFN_READONLY, nextid, false);
			if (!was1 && DiskMounted(1))
				core.FDDMechSound(true);	// 2 枚目を入れる音
		}
	}
	else
		OpenDiskImage(drive, 0, 0, 0, false);
	
	SetGUIFlag(false);
	SetThreadPriority(hthread, prev);
	snapshotchanged = true;
}

// ---------------------------------------------------------------------------
//	適当にディスクイメージを開く
//
void WinUI::OpenDiskImage(const char* path)
{
	if (OpenArchiveTape(path))		// m88-custom: an archive of tapes only
		return;
	// ディスクイメージをマウントする
	OpenDiskImage(0, path, 0, 0, false);
	const char* next;
	int id;
	if (NextDisk(0, next, id))		// m88-custom: also the next disk of a zip
	{
		OpenDiskImage(1, next, 0, id, false);
	}
	else
	{
		diskmgr->Unmount(1);
		OpenDiskImage(1, 0, 0, 0, false);
	}
}

// ---------------------------------------------------------------------------
//	m88-custom: disk images in zip files (zipdisk.h). A drive whose disk came from a zip keeps the
//	zip in source and the working copy in filename; its disks are numbered across all the copies
//
int WinUI::CurrentDiskId(int drive)
{
	int image = diskmgr->GetCurrentDisk(drive);
	const DiskInfo& dinfo = diskinfo[drive];
	if (!dinfo.source[0] || image < 0)
		return image;
	std::vector<ZipDisk::Disk> disks = ZipDisk::Disks(ZipDisk::FolderOf(dinfo.filename));
	for (size_t i = 0; i < disks.size(); i++)
		if (!_stricmp(disks[i].file.c_str(), dinfo.filename) && disks[i].image == image)
			return int(i);
	return -1;
}

// The disk after the one in the drive: the next image of the same file, or the next disk of the zip.
// path and id are what OpenDiskImage takes for it
bool WinUI::NextDisk(int drive, const char*& path, int& id)
{
	const DiskInfo& dinfo = diskinfo[drive];
	if (!dinfo.filename[0])
		return false;
	if (dinfo.source[0])
	{
		int cur = CurrentDiskId(drive);
		if (cur < 0 || cur + 1 >= int(ZipDisk::Disks(ZipDisk::FolderOf(dinfo.filename)).size()))
			return false;
		path = dinfo.source, id = cur + 1;
		return true;
	}
	if (diskmgr->GetNumDisks(drive) <= 1)
		return false;
	path = dinfo.filename, id = 1;
	return true;
}

bool WinUI::SameImage(int drive, const char* path)
{
	const DiskInfo& dinfo = diskinfo[drive];
	char full[MAX_PATH];
	if (!GetFullPathName(path, MAX_PATH, full, 0))
		return false;
	if (dinfo.source[0])
		return !_stricmp(dinfo.source, full) || ZipDisk::FolderOf(full) == ZipDisk::FolderOf(dinfo.filename);
	char mine[MAX_PATH];
	return dinfo.filename[0] && GetFullPathName(dinfo.filename, MAX_PATH, mine, 0) && !_stricmp(mine, full);
}

void WinUI::ReleaseZipFolder(const std::string& folder)
{
	for (int d = 0; d < 2; d++)
		if (!_stricmp(ZipDisk::FolderOf(diskinfo[d].filename).c_str(), folder.c_str()))
			return;			// still in use
	if (!_stricmp(ZipDisk::FolderOf(tapefile).c_str(), folder.c_str()))
		return;				// the tape's
	ZipDisk::Release(folder);
}

// An archive with tape images but no disk images, opened where a disk is expected (the disk dialog, a
// drop, the disk browser, the command line), goes into the tape recorder. True when it was such an archive
static void GetFileNameTitle(char* title, size_t tlen, const char* name);

// m88-custom: a memory image, X88000's .n80: the PC-8801's RAM 8000h-FF3Fh as a program left it in
// N-BASIC mode, with no header (7F40h bytes). As X88000 loads it: N mode at 4 MHz, RAM 8000h-FF3Fh from the
// file and FF40h-FFFFh cleared, the CRTC set to 40x20 text, interrupt mode 2, HL from EA63h, SP from
// FF3Eh, and PC at FF3Dh, where the file has a RET: the program goes on at the address on its stack.
// Unlike X88000, N-BASIC boots first (about a second), so the machine is set up as N-BASIC leaves it (the
// DMA for the text, the interrupt vector, the ports) before the image goes in. The drives are emptied,
// or N-BASIC would boot their disk. N mode and 4 MHz are for this run only, as Game settings on load:
// yours come back with the next reset or disk, and M88.ini keeps them
//
// ---------------------------------------------------------------------------
//	m88-custom: Control -> Power OFF. The machine stops and is silent, and a panel in the theme's colours
//	covers the picture. There's no Power ON: Reset (F12), Power cycle, a disk opened with a reset, a
//	snapshot or a memory image turns it on, as a power cycle (Reset does one while it's off)
//
void WinUI::PowerOff()
{
	if (poweroff)
		return;
	poweroff = true;
	ApiKeysClear();
	core.PowerOff(true);
	draw.SetPowerOff(true);
	statusdisplay.Show(50, 3000, "Power off");
}

bool WinUI::PowerOn()
{
	if (!poweroff)
		return false;
	if (!ROMsReady())		// started without a required ROM, and it's still missing
		return false;
	poweroff = false;
	draw.SetPowerOff(false);
	core.PowerOff(false);
	return true;
}

// ---------------------------------------------------------------------------
//	m88-custom: while full screen, the floating windows (Workspace windows aside: Workspace::HideForFullScreen)
//	are out of the way. They're owned by the main window, so they stayed above it. Those shown when it went
//	full screen are hidden, and shown again where they were, without the focus, when it goes back. One opened
//	while full screen stays
//
void WinUI::HideFloatingForFullScreen(bool hide)
{
	if (hide)
	{
		struct Find
		{
			static BOOL CALLBACK Proc(HWND w, LPARAM lp)
			{
				WinUI* ui = (WinUI*) lp;
				if (w == ui->hwnd || !IsWindowVisible(w) || GetWindow(w, GW_OWNER) != ui->hwnd)
					return TRUE;
				if ((GetWindowLongPtr(w, GWL_STYLE) & WS_CAPTION) != WS_CAPTION)
					return TRUE;		// (tooltips, the status overlay: not windows of their own)
				for (int i = 0; i < nworkspaces; i++)
					if (w == ui->workspace[i].GetHWnd())
						return TRUE;
				ui->fsfloating.push_back(w);
				return TRUE;
			}
		};
		fsfloating.clear();
		EnumThreadWindows(GetCurrentThreadId(), Find::Proc, (LPARAM) this);
		for (size_t i = 0; i < fsfloating.size(); i++)
			ShowWindow(fsfloating[i], SW_HIDE);
	}
	else
	{
		for (size_t i = 0; i < fsfloating.size(); i++)
			if (IsWindow(fsfloating[i]) && !IsWindowVisible(fsfloating[i]))
				ShowWindow(fsfloating[i], SW_SHOWNOACTIVATE);
		fsfloating.clear();
	}
}

// Quitting while full screen: the hidden ones shown again, out of sight (cloaked: they go with M88 in a
// moment), so they're saved as open, as they would be had M88 not been full screen
void WinUI::UnhideFloatingAtExit()
{
	typedef HRESULT (WINAPI* SetAttrFn)(HWND, DWORD, LPCVOID, DWORD);
	static HMODULE dwm = LoadLibrary("dwmapi.dll");
	static SetAttrFn set = dwm ? (SetAttrFn) GetProcAddress(dwm, "DwmSetWindowAttribute") : 0;
	for (size_t i = 0; i < fsfloating.size(); i++)
	{
		HWND w = fsfloating[i];
		if (!IsWindow(w) || IsWindowVisible(w))
			continue;
		BOOL v = TRUE;
		if (set)
			set(w, 13 /* DWMWA_CLOAK */, &v, sizeof(v));
		ShowWindow(w, SW_SHOWNOACTIVATE);
	}
	fsfloating.clear();
}

bool WinUI::LoadMemoryImage(const char* path)
{
	if (!n80ready)
	{
		n80cmdline = path;		// the command line: start-up resets the machine after it, so later (Main)
		return true;
	}
	std::vector<uint8> data;
	std::string name, error;
	if (ZipDisk::IsArchive(path))
	{
		if (!ZipDisk::ReadMemoryImage(path, data, name, error))
		{
			statusdisplay.Show(50, 5000, "%s", error.c_str());
			return false;
		}
	}
	else
	{
		FILE* fp = 0;
		if (fopen_s(&fp, path, "rb") || !fp)
		{
			statusdisplay.Show(50, 5000, "Cannot open the memory image");
			return false;
		}
		data.resize(0x7f41);
		data.resize(fread(&data[0], 1, data.size(), fp));
		fclose(fp);
	}
	if (data.size() != 0x7f40)
	{
		statusdisplay.Show(50, 5000, "Not a memory image: a .n80 file is 32,576 bytes");
		return false;
	}
	if (!core.IsN80Supported())
	{
		statusdisplay.Show(50, 5000, "A memory image needs N mode, and this machine has no N-BASIC ROM");
		return false;
	}
	for (int d = 0; d < 2; d++)
		EjectDisk(d);
	if (!gameinfosaved)
		gameinfosaved = true, gameinfomode = config.basicmode, gameinfoclock = config.clock;
	config.basicmode = PC8801::Config::N80;
	config.clock = 40;
	gameinfoauto = true, gameinfoautomode = config.basicmode, gameinfoautoclock = config.clock;
	if (!GetFullPathName(path, MAX_PATH, n80file, 0))
		strcpy_s(n80file, MAX_PATH, path);
	n80active = true;
	_snprintf_s(gameinfoloaded, sizeof(gameinfoloaded), _TRUNCATE, "n80|%s", n80file);	// the next reset is a change
	n80data.swap(data);
	PowerOn();				// m88-custom: Power OFF
	if (poweroff)			// a required ROM is still missing
		return false;
	keyif.ApplyConfig(&config);
	core.ApplyConfig(&config);
	core.Reset();
	ApiOnReset(false);
	n80frame = core.GetFrameCount() + 90;		// about 1.5 s: N-BASIC is at its prompt by then
	::SetTimer(hwnd, n80timer, 50, 0);
	snapshotchanged = true;
	statusdisplay.Show(80, 3000, "Memory image: N-BASIC is starting (N mode, 4 MHz)");
	return true;
}

void WinUI::ApplyMemoryImage()
{
	if (n80data.size() != 0x7f40 || !n80active)
	{
		KillTimer(hwnd, n80timer);
		n80data.clear();
		return;
	}
	if (core.GetFrameCount() < n80frame)
		return;				// (stopped or paused: it waits)
	KillTimer(hwnd, n80timer);
	const uint8* m = &n80data[0];
	core.Lock();
	IMemoryAccess* mem = core.GetMemoryAccess1();
	for (uint a = 0x8000; a < 0x10000; a++)
		mem->Write8(a, a < 0xff40 ? m[a - 0x8000] : 0);
	IOBus* bus = core.GetBus1();
	bus->Out(0x30, 0x00);					// 40 columns, colour
	static const uint8 params[5] = { 0xce, 0x93, 0x73, 0x38, 0x13 };
	bus->Out(0x51, 0x00);					// CRTC reset: 80 characters (40 wide), 20 lines
	for (int i = 0; i < 5; i++)
		bus->Out(0x50, params[i]);
	bus->Out(0x51, 0x43);					// interrupt mask
	bus->Out(0x51, 0x20);					// display on
	uint hl = m[0xea63 - 0x8000] | (m[0xea64 - 0x8000] << 8);
	uint sp = m[0xff3e - 0x8000] | (m[0xff3f - 0x8000] << 8);
	{
		// (as the debugger edits them, with the machine stopped)
		Z80Reg& r = core.GetCPU1()->GetRegRef();
		r.r.w.hl = hl, r.r.w.sp = sp;
		r.intmode = 2;
		r.iff1 = r.iff2 = false;
		core.GetCPU1()->SetPC(0xff3d);
	}
	core.Unlock();
	n80data.clear();
	char title[MAX_PATH];
	GetFileNameTitle(title, sizeof(title), n80file);
	statusdisplay.Show(80, 4000, "Memory image: %s", title);
}

// ---------------------------------------------------------------------------
bool WinUI::OpenArchiveTape(const char* path)
{
	if (!path || !ZipDisk::IsArchive(path))
		return false;
	int disks = 0, tapes = 0, memories = 0;
	std::string error;
	if (!ZipDisk::Peek(path, disks, tapes, memories, error) || disks)
		return false;		// opened as disks, which says what is wrong
	if (!tapes && memories)
	{
		LoadMemoryImage(path);		// m88-custom: a zip of a memory image (.n80)
		return true;
	}
	if (!tapes)
		return false;
	if (ConfirmTapeSave())
		OpenTapeImage(path);
	return true;
}

// The working copy of the tape to open from an archive: its only tape, or the one picked from a menu
// when it has several. "" when it has none or the menu was closed
std::string WinUI::ArchiveTape(const char* path)
{
	std::string folder, error;
	std::vector<std::string> files;
	if (!ZipDisk::Open(path, folder, files, error))
	{
		statusdisplay.Show(50, 5000, "%s", error.c_str());
		return "";
	}
	std::vector<std::string> tapes = ZipDisk::Tapes(folder);
	int pick = tapes.empty() ? -1 : 0;
	if (tapes.empty())
		statusdisplay.Show(50, 5000, "No tape images (.t88, .cmt) in this archive");
	else if (tapes.size() > 1)
	{
		HMENU menu = CreatePopupMenu();
		AppendMenu(menu, MF_STRING | MF_GRAYED, 0, "Open which tape?");
		AppendMenu(menu, MF_SEPARATOR, 0, 0);
		for (size_t i = 0; i < tapes.size() && i < 200; i++)
		{
			std::string name = tapes[i].substr(tapes[i].rfind('\\') + 1), text;
			for (size_t c = 0; c < name.size(); c++)
			{
				text += name[c];
				if (IsDBCSLeadByte(BYTE(name[c])) && c + 1 < name.size())
					text += name[++c];
				else if (name[c] == '&')
					text += '&';		// not a shortcut letter
			}
			AppendMenu(menu, MF_STRING, i + 1, text.c_str());
		}
		POINT pt;
		GetCursorPos(&pt);
		SetForegroundWindow(hwnd);
		pick = int(TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, 0)) - 1;
		DestroyMenu(menu);
	}
	if (pick < 0)
	{
		ReleaseZipFolder(folder);
		return "";
	}
	return tapes[pick];
}

// ---------------------------------------------------------------------------
//	ドライブにディスクが入っているか
//
bool WinUI::DiskMounted(int drive)
{
	PC8801::FDU* fdu = diskmgr->GetFDU(drive);
	return fdu && fdu->HasDisk();		// m88-custom: a drive hidden by the FDC delay still has its disk
}

// ---------------------------------------------------------------------------
//	ファイルネームの部分を取り出す
//
static void GetFileNameTitle(char* title, size_t tlen, const char* name)
{
	if (name)
	{
		uchar* ptr;
		ptr = _mbsrchr((uchar*) name, '\\');
		_mbscpy_s((uchar*) title, tlen, ptr ? ptr+1 : (uchar*)(name));
		ptr = _mbschr((uchar*) title, '.');
		if (ptr)
			*ptr = 0;
	}
}

// ---------------------------------------------------------------------------
//	m88-custom: the write-protect flag in the header of image index of a disk image file
//	(D88 byte 1Ah, FDX writeprotect), read without mounting it: for the disks of a zip in the drive menu
//
static bool ImageHeaderProtected(const char* path, int index)
{
	FileIO f;
	if (!f.Open(path, FileIO::readonly))
		return false;
	uint8 h[0x2b0];
	int32 pos = 0;
	for (int i = 0; ; i++)
	{
		f.Seek(pos, FileIO::begin);
		if (f.Read(h, sizeof(h)) < 0x20)
			return false;
		if (!memcmp(h, "FDX", 3) && h[3] == 3)
			return i == index && ((FDX::fdxheader_t*) h)->writeprotect != 0;
		if (i == index)
			return h[0x1a] != 0;
		int32 size = h[0x1c] | (h[0x1d] << 8) | (h[0x1e] << 16) | (h[0x1f] << 24);
		if (size < 0x20)
			return false;
		pos += size;
	}
}

// ---------------------------------------------------------------------------
//	OpenDiskImage
//	ディスクイメージを開く
//
bool WinUI::OpenDiskImage
(int drive, const char* name, bool readonly, int id, bool create)
{
	DiskInfo& dinfo = diskinfo[drive];
	std::string oldfolder = ZipDisk::FolderOf(dinfo.filename);

	// m88-custom: a zip, or a working copy of one, goes in as a disk of the zip's working folder:
	// for a zip, id counts the disks of all its copies; for a copy, the images in that copy
	char source[MAX_PATH] = "";
	char file[MAX_PATH] = "";
	if (name)
	{
		strncpy_s(file, MAX_PATH, name, _TRUNCATE);
		std::string folder;
		if (ZipDisk::IsArchive(name))
		{
			std::vector<std::string> files;
			std::string error;
			if (!ZipDisk::Open(name, folder, files, error))
			{
				statusdisplay.Show(50, 5000, "%s", error.c_str());
				name = 0;
			}
			else if (!GetFullPathName(name, MAX_PATH, source, 0))
				strcpy_s(source, MAX_PATH, name);
		}
		else
		{
			folder = ZipDisk::FolderOf(name);
			if (!folder.empty())
			{
				strcpy_s(source, MAX_PATH, ZipDisk::SourceOf(folder).c_str());
				if (!source[0])
					folder.clear();		// a copy whose zip is not known: a plain image
			}
		}
		if (name && !folder.empty())
		{
			std::vector<ZipDisk::Disk> disks = ZipDisk::Disks(folder);
			if (!ZipDisk::IsArchive(name))
			{
				// the image of this copy: its place among the zip's disks
				char full[MAX_PATH];
				GetFullPathName(name, MAX_PATH, full, 0);
				int flat = -1;
				for (size_t i = 0; i < disks.size() && flat < 0; i++)
					if (!_stricmp(disks[i].file.c_str(), full) && disks[i].image == id)
						flat = int(i);
				id = flat;
			}
			if (id >= 0 && id < int(disks.size()))
			{
				strcpy_s(file, MAX_PATH, disks[id].file.c_str());
				id = disks[id].image;
			}
			else
			{
				if (disks.empty())
					statusdisplay.Show(50, 5000, "No disk images (.d88, .fdx) in this archive");
				name = 0;
				ReleaseZipFolder(folder);		// made for nothing (an archive of tapes only), unless in use
			}
		}
	}

	bool result = false;
	if (name)
	{
		// m88-custom: FDC delay. A disk replaced directly (no empty drive between) reads as
		// "not ready" for 500 ms, so software that waits for the change can see it
		if (config.fdcdelay && DiskMounted(drive))
			core.SetDiskNotReady(drive);
		bool took = TakeFromOtherDrive(drive, file, id);		// m88-custom
		strncpy_s(dinfo.filename, sizeof(dinfo.filename), file, _TRUNCATE);
		result = diskmgr->Mount(drive, dinfo.filename, readonly, id, create);
		dinfo.readonly = readonly;
		dinfo.currentdisk = diskmgr->GetCurrentDisk(0);
		if (result && took)		// m88-custom
			statusdisplay.Show(80, 3000, "Drive %d: disk taken from drive %d%s", drive + 1, 2 - drive,
							   diskmgr->IsWriteProtected(drive) ? " (write-protected)" : "");
		else if (result && diskmgr->IsWriteProtected(drive))		// m88-custom
			statusdisplay.Show(80, 3000, "Drive %d: write-protected disk", drive + 1);
	}
	else if (DiskMounted(drive))
		diskmgr->Unmount(drive);		// a zip that could not be opened: the drive is emptied as for a bad image
	if (!result)
		dinfo.filename[0] = 0;
	strcpy_s(dinfo.source, MAX_PATH, result ? source : "");
	if (result)
		AddHistory(drive, dinfo.source[0] ? dinfo.source : dinfo.filename);		// m88-custom: file history
	if (!oldfolder.empty())
		ReleaseZipFolder(oldfolder);

	// デバッガの設定: ドライブ 1 にディスクを入れたらそのディスク、取り出したらテープ (開いていれば) に切り替える
	if (drive == 0)
		SetDebugKey(dinfo.filename[0] ? dinfo.filename : tapefile);

	GameInfoUpdate(drive);		// m88-custom: hashed as it goes in, for Game info
	CreateDiskMenu(drive);
	// API のイベント (M88gn)
	{
		char ex[32];
		wsprintf(ex, ",\"drive\":%d", drive);
		ApiEvent(dinfo.filename[0] ? "drive_mount" : "drive_eject", ex);
	}
	return true;
}

// ---------------------------------------------------------------------------
//	WinUI::SetDebugKey
//	デバッガの設定を保存・読み込みするイメージを切り替える。最後に入れた (開いた) ほう (ドライブ 1 のディスクか
//	テープ) に合わせ、取り出したら残っているほうに戻す
//
void WinUI::SetDebugKey(const char* newkey)
{
	SyncDebugSettings(debugkey, newkey);
	strncpy_s(debugkey, sizeof(debugkey), newkey, _TRUNCATE);
}

// ---------------------------------------------------------------------------
//	WinUI::SyncDebugSettings
//	イメージ (ドライブ 1 のディスクかテープ) が入れ替わったときに、ブレークポイント・ウォッチを
//	「イメージの名前.m88dbg」へ保存・読み込みする (Save Settings per Disk/Tape がオンのときだけ。
//	オフなら今のリストに触らない。M88am から。テープは M88gn で足した)
//
void WinUI::SyncDebugSettings(const char* oldkey, const char* newkey)
{
	if (oldkey[0] && !strcmp(oldkey, newkey))
		return;		// 同じイメージを入れ直しただけ
	if (!(config.flag2 & PC8801::Config::savedebugperdisk))
		return;

	core.Lock();
	PC8801::Debugger* dbg = core.GetDebugger();
	if (oldkey[0])
	{
		if (!PC8801::SaveDebugSettings(dbg, oldkey))
			statusdisplay.Show(90, 3000, "デバッグ設定を保存できません: %s", oldkey);
	}
	else if (!debugnodiskwarned && (dbg->GetBreakPointCount() || dbg->GetWatchCount() || dbg->GetLabelCount()))
	{
		statusdisplay.Show(90, 4000, "ディスク・テープが無いため保存されません.");
		debugnodiskwarned = true;
	}
	dbg->DeleteAllBreakPoints();
	dbg->DeleteAllWatches();
	dbg->DeleteAllLabels();
	if (newkey[0])
	{
		int renamed = 0;
		PC8801::LoadDebugSettings(dbg, newkey, &renamed);
		if (renamed)
			statusdisplay.Show(90, 6000, "デバッグ設定のラベル %d 個の名前を変えました (名前の重複・使えない字).", renamed);
	}
	core.Unlock();
	ApiEvent("breakpoints_replaced", "");	// API (M88gn): ブレークポイントの一覧が入れ替わった (ID も変わる)
}

// ---------------------------------------------------------------------------
//	SelectDisk
//	ディスクセット
//
bool WinUI::SelectDisk(uint drive, int id, bool menuonly)
{
	DiskInfo& dinfo = diskinfo[drive];
	if (drive >= 2 || id >= 64)
		return false;

	CheckMenuItem(dinfo.hmenu,
		dinfo.idchgdisk+(dinfo.currentdisk < 0 ? 63 : dinfo.currentdisk),
		MF_BYCOMMAND | MF_UNCHECKED);
	
	bool result = true;
	if (!menuonly)
	{
		// ディスクを替える: 取り出す音と入れる音
		if (DiskMounted(drive))
			core.FDDMechSound(false);
		if (config.fdcdelay && DiskMounted(drive))		// m88-custom: FDC delay
			core.SetDiskNotReady(drive);
		// m88-custom: from a zip, id is a disk of the zip, which may be in another of its copies
		bool other = false;
		int image = id;
		if (dinfo.source[0])
		{
			std::vector<ZipDisk::Disk> disks = ZipDisk::Disks(ZipDisk::FolderOf(dinfo.filename));
			if (id >= 0 && id < int(disks.size()))
			{
				other = !!_stricmp(disks[id].file.c_str(), dinfo.filename);
				if (other)
					strcpy_s(dinfo.filename, MAX_PATH, disks[id].file.c_str());
				image = disks[id].image;
			}
		}
		bool took = TakeFromOtherDrive(drive, dinfo.filename, image);		// m88-custom
		result = diskmgr->Mount(drive, dinfo.filename, dinfo.readonly, image, false);
		GameInfoUpdate(drive);		// m88-custom: another disk of the image, hashed for Game info
		if (result && took)		// m88-custom
			statusdisplay.Show(80, 3000, "Drive %d: disk taken from drive %d%s", drive + 1, 2 - drive,
							   diskmgr->IsWriteProtected(drive) ? " (write-protected)" : "");
		else if (result && diskmgr->IsWriteProtected(drive))		// m88-custom
			statusdisplay.Show(80, 3000, "Drive %d: write-protected disk", drive + 1);
		if (DiskMounted(drive))
			core.FDDMechSound(true);
		if (other)
		{
			snapshotchanged = true;
			CreateDiskMenu(drive);		// the drive's title follows the file
			return true;
		}
	}

	int current = result ? CurrentDiskId(drive) : -1;
	
	CheckMenuItem(dinfo.hmenu,
				  dinfo.idchgdisk+(current < 0 ? 63 : current),
				  MF_BYCOMMAND | MF_CHECKED);
	dinfo.currentdisk = current;
	return true;
}

// ---------------------------------------------------------------------------
//	m88-custom: Disk -> Take a disk from the other drive. When the disk about to go in drive (image of
//	file) is in the other drive, the other drive is emptied first, as by its No disk: the disk's writes
//	are saved to the file before this drive reads it, and the other drive's menu, sound, FDC delay and
//	Game info follow. Off, Mount finds the disk in use and leaves this drive empty (M88's way).
//	true: it was taken
//
bool WinUI::TakeFromOtherDrive(int drive, const char* file, int image)
{
	int other = drive ^ 1;
	if (!config.takedisk || image < 0 || !file || !file[0] || !DiskMounted(other) || !diskinfo[other].filename[0])
		return false;
	char a[MAX_PATH], b[MAX_PATH];
	if (!GetFullPathName(file, MAX_PATH, a, 0) || !GetFullPathName(diskinfo[other].filename, MAX_PATH, b, 0))
		return false;
	if (_stricmp(a, b) || diskmgr->GetCurrentDisk(other) != image)
		return false;
	SelectDisk(other, -1, false);
	return true;
}

// ---------------------------------------------------------------------------
//	CreateDiskMenu
//	マルチディスクイメージ用メニューの作成
//
bool WinUI::CreateDiskMenu(uint drive)
{
	char buf[MAX_PATH + 16];
	
	DiskInfo& dinfo = diskinfo[drive];
	HMENU hmenuprev = dinfo.hmenu;
	dinfo.currentdisk = -1;

	// m88-custom: from a zip, the menu lists the disks of all its copies
	std::vector<ZipDisk::Disk> zipdisks;
	if (dinfo.source[0] && dinfo.filename[0])
		zipdisks = ZipDisk::Disks(ZipDisk::FolderOf(dinfo.filename));
	int ndisks = Min(dinfo.source[0] && dinfo.filename[0] ? int(zipdisks.size()) : diskmgr->GetNumDisks(drive), 60);
	// m88-custom: the file history follows the disks; with no disk the menu has only "Open..." and the history
	int nhist = 0;
	while (nhist < historylen && history[drive][nhist][0])
		nhist++;
	dinfo.hmenu = 0;
	if (ndisks || nhist)
	{
		dinfo.hmenu = CreatePopupMenu();
		if (!dinfo.hmenu)
			return false;
	}
	if (!ndisks && nhist)
	{
		AppendMenu(dinfo.hmenu, MF_STRING, dinfo.idchgdisk + 64, "&0 Open...");
		SetMenuDefaultItem(dinfo.hmenu, dinfo.idchgdisk + 64, FALSE);
	}
	if (ndisks)
	{
		for (int i=0; i<ndisks; i++)
		{
			if (!zipdisks.empty())
			{
				// m88-custom: "&1 name : title", with & doubled
				std::string label;
				for (char c : zipdisks[i].label)
					label += c == '&' ? "&&" : std::string(1, c);
				wsprintf(buf, i < 9 ? "&%d %s" : "%d %s", i+1, label.c_str());
				// m88-custom: write-protected in the image. A copy in a drive is open without sharing,
				// so its flags come from the drive; any other copy is read from its file
				int in = -1;
				for (int d = 0; d < 2 && in < 0; d++)
					if (diskinfo[d].filename[0] && !_stricmp(diskinfo[d].filename, zipdisks[i].file.c_str()))
						in = d;
				if (in >= 0 ? diskmgr->IsImageProtected(in, zipdisks[i].image)
							: ImageHeaderProtected(zipdisks[i].file.c_str(), zipdisks[i].image))
					lstrcat(buf, "\tWP");
			}
			else
			{
			const char* title = diskmgr->GetImageTitle(drive, i);

			if (!title) break;
			if (!title[0]) title = "(untitled)";

			wsprintf(buf, i < 9 ? "&%d %.16s" : "%d %.16s", i+1, title);
			if (diskmgr->IsImageProtected(drive, i))
				lstrcat(buf, "\tWP");		// m88-custom: write-protected in the image
			}
			AppendMenu(	dinfo.hmenu,
						MF_STRING | (i && !(i % 20) ? MF_MENUBARBREAK : 0),
						dinfo.idchgdisk + i,
						buf );
		}

		AppendMenu(dinfo.hmenu, MF_SEPARATOR, 0, 0);
		AppendMenu(dinfo.hmenu, MF_STRING, dinfo.idchgdisk + 63, "&N No disk");
		AppendMenu(dinfo.hmenu, MF_STRING, drive ? IDM_EJECT_2 : IDM_EJECT_1, "&X Eject");	// m88-custom: also closes the image
		AppendMenu(dinfo.hmenu, MF_STRING | (diskmgr->IsWriteProtected(drive) ? MF_CHECKED : 0)
				   | (DiskMounted(drive) ? 0 : MF_GRAYED), drive ? IDM_WP_2 : IDM_WP_1, "&W Write-protect");	// m88-custom
		AppendMenu(dinfo.hmenu, MF_STRING, dinfo.idchgdisk + 64, "&0 Change disk");
		SetMenuDefaultItem(dinfo.hmenu, dinfo.idchgdisk + 64, FALSE );
	}
	if (nhist)
	{
		AppendMenu(dinfo.hmenu, MF_SEPARATOR, 0, 0);
		for (int i = 0; i < nhist; i++)
		{
			// "&A name.d88": the file name only, with & doubled
			const char* name = history[drive][i];
			for (const char* p = name; *p; p++)
			{
				if (IsDBCSLeadByte((BYTE) *p) && p[1])
					p++;
				else if (*p == '\\' || *p == '/')
					name = p + 1;
			}
			char* q = buf;
			*q++ = '&', *q++ = char('A' + i), *q++ = ' ';
			for (const char* p = name; *p && q < buf + sizeof(buf) - 3; p++)
			{
				if (*p == '&')
					*q++ = '&';
				*q++ = *p;
			}
			*q = 0;
			AppendMenu(dinfo.hmenu, MF_STRING, (drive ? IDM_HISTORY_2 : IDM_HISTORY_1) + i, buf);
		}
	}

	MENUITEMINFO mii;
	memset(&mii, 0, sizeof(mii));
	mii.cbSize = WINVAR(MIISIZE);
	mii.fType = MFT_STRING;
	mii.fMask = MIIM_TYPE | MIIM_SUBMENU;
	mii.dwTypeData = buf;

	if (!ndisks)
	{
		wsprintf(buf, "Drive &%d...", drive+1);
		mii.hSubMenu = dinfo.hmenu;		// m88-custom: 0 unless there is a history
	}
	else
	{
		char title[MAX_PATH] = "";
		// m88-custom: a disk from a zip goes by the zip's name
		GetFileNameTitle(title, sizeof(title), diskinfo[drive].source[0] ? diskinfo[drive].source : diskinfo[drive].filename);
	
		// m88-custom: & doubled, so "T&E SOFT" shows as it is
		std::string shown;
		for (const char* p = title; *p; p++)
		{
			if (IsDBCSLeadByte((BYTE) *p) && p[1])
				shown += *p++;
			else if (*p == '&')
				shown += '&';
			shown += *p;
		}
		_snprintf_s(buf, sizeof(buf), _TRUNCATE, "Drive &%d - %s", drive+1, shown.c_str());
		mii.hSubMenu = dinfo.hmenu;
	}
	SetMenuItemInfo(hmenumain, drive ? IDM_DRIVE_2 : IDM_DRIVE_1, false, &mii);	// メニューバーは使っていない (タイトルの段。M88gn)
	if (hmenuprev)
		DestroyMenu(hmenuprev);
	
	if (ndisks)
		SelectDisk(drive, dinfo.currentdisk, true);

	return true;
}


// ---------------------------------------------------------------------------
//	m88-custom: file history (M88 kai). M88.ini keeps History=N (0-20, 0 turns it off) and the
//	images last opened in each drive as FD<drive>NAME<i>, newest first
//
void WinUI::LoadHistory()
{
	const char* ini = PC8801::GetM88IniPath();
	historylen = Limit(int(GetPrivateProfileInt("M88p2 for Windows", "History", 10, ini)), int(historymax), 0);
	memset(history, 0, sizeof(history));
	for (int d = 0; d < 2; d++)
	{
		int n = 0;
		for (int i = 0; i < historylen; i++)
		{
			char key[32];
			wsprintf(key, "FD%dNAME%d", d + 1, i);
			GetPrivateProfileString("M88p2 for Windows", key, "", history[d][n], MAX_PATH, ini);
			if (history[d][n][0])
				n++;
		}
	}
}

void WinUI::SaveHistory()
{
	const char* ini = PC8801::GetM88IniPath();
	char val[16];
	wsprintf(val, "%d", historylen);
	WritePrivateProfileString("M88p2 for Windows", "History", val, ini);
	for (int d = 0; d < 2; d++)
	{
		for (int i = 0; i < historymax; i++)
		{
			char key[32];
			wsprintf(key, "FD%dNAME%d", d + 1, i);
			bool keep = i < historylen && history[d][i][0];
			WritePrivateProfileString("M88p2 for Windows", key, keep ? history[d][i] : 0, ini);
		}
	}
}

void WinUI::AddHistory(int drive, const char* path)
{
	if (historylen <= 0 || historyoff || !path || !path[0])
		return;
	char full[MAX_PATH];
	if (!GetFullPathName(path, MAX_PATH, full, 0))
		return;
	if (!_stricmp(history[drive][0], full))
		return;
	int i;
	for (i = 0; i < historylen - 1; i++)
	{
		if (!_stricmp(history[drive][i], full))
			break;
	}
	// entry i (the same file, or the oldest) drops out, the newer ones move down
	memmove(history[drive][1], history[drive][0], i * MAX_PATH);
	strcpy_s(history[drive][0], MAX_PATH, full);
	SaveHistory();
}

void WinUI::OpenHistory(int drive, int i)
{
	if (i >= historylen || !history[drive][i][0])
		return;
	char path[MAX_PATH];
	strcpy_s(path, MAX_PATH, history[drive][i]);
	if (GetFileAttributes(path) == INVALID_FILE_ATTRIBUTES)
	{
		memmove(history[drive][i], history[drive][i + 1], (historymax - 1 - i) * MAX_PATH);
		history[drive][historymax - 1][0] = 0;
		SaveHistory();
		CreateDiskMenu(drive);
		statusdisplay.Show(50, 3000, "ファイルがありません: %s", path);
		return;
	}
	bool was = DiskMounted(drive);
	bool was1 = DiskMounted(1);
	if (was)
		core.FDDMechSound(false);
	OpenDiskImage(drive, path, false, 0, false);
	if (DiskMounted(drive))
		core.FDDMechSound(true);
	const char* next;
	int nextid;
	if (drive == 0 && !diskinfo[1].filename[0] && NextDisk(0, next, nextid))
	{
		OpenDiskImage(1, next, false, nextid, false);		// the second disk of the set into an empty drive 2
		if (!was1 && DiskMounted(1))
			core.FDDMechSound(true);
	}
	snapshotchanged = true;
}

// ---------------------------------------------------------------------------
//	m88-custom: a disk image dropped on the window (M88 kai). Shift puts it in drive 1 and Ctrl in
//	drive 2, without a reset; Shift+Ctrl fills both drives, also without a reset. With neither, both
//	drives are filled as before and the machine resets if AutoReset is on
//
void WinUI::DropDiskImage(const char* path, int how)
{
	if (OpenArchiveTape(path))		// m88-custom: an archive of tapes only
	{
		snapshotchanged = true;
		return;
	}
	// m88-custom: how (Extra -> Disk browser, which has asked already): insertreset as a plain drop but
	// always with a reset; drive1 / drive2 as Shift / Ctrl
	bool shift = how < 0 ? GetAsyncKeyState(VK_SHIFT) < 0 : how == PC8801::DiskBrowser::drive1;
	bool ctrl = how < 0 ? GetAsyncKeyState(VK_CONTROL) < 0 : how == PC8801::DiskBrowser::drive2;
	bool touch[2] = { !ctrl || shift, ctrl || !shift };
	bool was[2] = { DiskMounted(0), DiskMounted(1) };
	if (shift && !ctrl)
		OpenDiskImage(0, path, false, 0, false);
	else if (ctrl && !shift)
	{
		// the second disk when drive 1 holds the first disk of the same set
		const char* next = path;
		int id = 0;
		if (!SameImage(0, path) || !NextDisk(0, next, id))		// m88-custom: also a zip
			next = path, id = 0;
		OpenDiskImage(1, next, false, id, false);
	}
	else
		OpenDiskImage(path);
	for (int i = 0; i < 2; i++)
		if (touch[i] && was[i])
			core.FDDMechSound(false);		// 入っていたディスクを取り出す音
	for (int i = 0; i < 2; i++)
		if (touch[i] && DiskMounted(i))
			core.FDDMechSound(true);		// 入れた音
	snapshotchanged = true;

	if (shift || ctrl)
	{
		int d = ctrl && !shift ? 1 : 0;
		if (shift && ctrl)
			statusdisplay.Show(50, 3000, "ドライブ 1・2 に入れました");
		else
			statusdisplay.Show(50, 3000, DiskMounted(d) ? "ドライブ %d に入れました" : "ドライブ %d に入れられません", d + 1);
	}
	else if (how == PC8801::DiskBrowser::insertreset && diskinfo[0].filename[0])
		Reset(false);		// m88-custom: the disk browser asked already
	else if (config.autoreset && diskinfo[0].filename[0])
		Reset();		// 正常にマウントできたらリセット
}

// ---------------------------------------------------------------------------
//	m88-custom: a snapshot dropped on the window.
//	"<title> [<key>]_<n>.s88" (from Snapshots\) goes with the image of that key: the one in drive 1 (or
//	the tape that's open), else one from the file history, which is put in the drives first. When
//	neither has it, nothing is loaded and the status bar says so.
//	"<title>_<n>.s88" (a zip game's working folder) goes with <title>.d88 (or .fdx) in the same folder,
//	which is put in the drives first. Without one, the disks stay as they are
//
void WinUI::DropSnapshot(const char* path)
{
	char drv[_MAX_DRIVE], dir[_MAX_DIR], fname[_MAX_FNAME], ext[_MAX_EXT];
	_splitpath(path, drv, dir, fname, ext);
	uchar* us = _mbsrchr((uchar*) fname, '_');
	if (us && us[1] >= '0' && us[1] <= '9' && !us[2])
		*us = 0;

	char disk[MAX_PATH] = "";
	char key[16];
	if (SplitSnapshotKey(fname, key))
	{
		char cur[16];
		const char* image = DiskMounted(0) ? diskinfo[0].filename : tapemgr->IsOpen() ? tapefile : 0;
		if (!image || !image[0] || (SnapshotKey(image, cur), strcmp(cur, key)))
		{
			for (int d = 0; d < 2 && !disk[0]; d++)
				for (int i = 0; i < historymax && !disk[0]; i++)
				{
					const char* h = history[d][i];
					if (h[0] && (SnapshotKey(h, cur), !strcmp(cur, key)) && GetFileAttributes(h) != INVALID_FILE_ATTRIBUTES)
						strcpy_s(disk, MAX_PATH, h);		// a copy: opening it reorders the history
				}
			if (!disk[0])
			{
				statusdisplay.Show(80, 3000, "%s のイメージが見つかりません (ドライブ 1 にも履歴にもありません)", fname);
				return;
			}
		}
	}
	else
	{
		static const char* const exts[] = { ".d88", ".fdx" };
		for (int i = 0; i < 2 && !disk[0]; i++)
		{
			char cand[MAX_PATH];
			_makepath(cand, drv, dir, fname, exts[i]);
			if (GetFileAttributes(cand) != INVALID_FILE_ATTRIBUTES)
				strcpy_s(disk, MAX_PATH, cand);
		}
	}
	if (disk[0])
	{
		bool was[2] = { DiskMounted(0), DiskMounted(1) };
		OpenDiskImage(disk);
		for (int i = 0; i < 2; i++)
			if (was[i])
				core.FDDMechSound(false);
		for (int i = 0; i < 2; i++)
			if (DiskMounted(i))
				core.FDDMechSound(true);
	}
	RestoreSnapshot(path);
}

// ---------------------------------------------------------------------------
//	m88-custom: the key in a snapshot's name, "<title> [<key>]_<n>.s88": the CRC32 of the image's full
//	path, case ignored. Images with the same name in different folders keep their own snapshots; an
//	image that's moved or renamed leaves its snapshots behind
//
void WinUI::SnapshotKey(const char* image, char* key)
{
	char full[MAX_PATH];
	if (!GetFullPathName(image, MAX_PATH, full, 0))
		strcpy_s(full, MAX_PATH, image);
	_mbslwr_s((uchar*) full, MAX_PATH);
	wsprintf(key, "%08X", (uint32) crc32(0, (const Bytef*) full, (uInt) strlen(full)));
}

// "<title> [<key>]" -> "<title>" and key; false (title kept) when it has no key
bool WinUI::SplitSnapshotKey(char* title, char* key)
{
	size_t len = strlen(title);
	if (len < 11 || title[len - 11] != ' ' || title[len - 10] != '[' || title[len - 1] != ']')
		return false;
	for (size_t i = len - 9; i < len - 1; i++)
		if (!isxdigit((uchar) title[i]))
			return false;
	memcpy(key, title + len - 9, 8);
	key[8] = 0;
	_strupr_s(key, 16);
	title[len - 11] = 0;
	return true;
}

// ---------------------------------------------------------------------------
//	m88-custom: resume (M88 kai). On exit the machine goes to M88.sav next to M88.exe and the disks
//	in the drives to [Resume] in M88.ini; the next start puts the disks back and loads M88.sav
//
void WinUI::SaveResume()
{
	char name[MAX_PATH];
	_snprintf_s(name, MAX_PATH, _TRUNCATE, "%sM88.sav", m88dir);
	const char* ini = PC8801::GetM88IniPath();
	bool ok = core.SaveShapshot(name);
	for (int d = 0; d < 2; d++)
	{
		char key[32], val[16], full[MAX_PATH];
		// a disk from a zip is kept as the zip and the disk's number in it (zipdisk.h)
		bool m = ok && DiskMounted(d) && diskinfo[d].filename[0]
			&& GetFullPathName(diskinfo[d].source[0] ? diskinfo[d].source : diskinfo[d].filename, MAX_PATH, full, 0);
		wsprintf(key, "FD%d", d + 1);
		WritePrivateProfileString("Resume", key, m ? full : 0, ini);
		wsprintf(key, "FD%dDisk", d + 1);
		wsprintf(val, "%d", Max(CurrentDiskId(d), 0));
		WritePrivateProfileString("Resume", key, m ? val : 0, ini);
		wsprintf(key, "FD%dReadOnly", d + 1);
		WritePrivateProfileString("Resume", key, m ? (diskinfo[d].readonly ? "1" : "0") : 0, ini);
	}
}

// ---------------------------------------------------------------------------
//	m88-custom: the welcome window. On the first start with this M88.ini ([M88-Custom] NoticeShown=1
//	afterwards, so an M88.ini brought from another version shows it too) and from Extra -> Welcome. It
//	explains the ROM folders, says what's there, and offers Find BIOS Files. Later starts with ROMs still
//	missing show no window: the power-off panel says so (UpdateROMNote)
//
void WinUI::ShowWelcome(bool first)
{
	const char* ini = PC8801::GetM88IniPath();
	if (first && GetPrivateProfileInt("M88-Custom", "NoticeShown", 0, ini))
	{
		if (!romsmissing && !romsmissinglist.empty())		// it starts, but without some ROMs
			statusdisplay.Show(100, 8000, (char*) Lang::T("Some ROMs are missing: %s (Extra -> Find BIOS Files)"), romsmissinglist.c_str());
		return;
	}
	PublishMachineROMs();
	SetGUIFlag(true);
	WelcomeDialog w;
	WelcomeDialog::Result r = w.Show(hinst, hwnd, biosdir, m88dir);
	SetGUIFlag(false);
	if (first)
		WritePrivateProfileString("M88-Custom", "NoticeShown", "1", ini);
	if (r == WelcomeDialog::find)
	{
		romidentstart = w.scan;
		PostMessage(hwnd, WM_COMMAND, IDM_ROMIDENT, 0);
	}
}

bool WinUI::LoadResume()
{
	char name[MAX_PATH];
	_snprintf_s(name, MAX_PATH, _TRUNCATE, "%sM88.sav", m88dir);
	if (GetFileAttributes(name) == INVALID_FILE_ATTRIBUTES)
		return false;
	const char* ini = PC8801::GetM88IniPath();
	for (int d = 0; d < 2; d++)
	{
		char key[32], path[MAX_PATH];
		wsprintf(key, "FD%d", d + 1);
		GetPrivateProfileString("Resume", key, "", path, MAX_PATH, ini);
		if (!path[0] || GetFileAttributes(path) == INVALID_FILE_ATTRIBUTES)
			continue;
		wsprintf(key, "FD%dDisk", d + 1);
		int id = Limit(int(GetPrivateProfileInt("Resume", key, 0, ini)), 63, 0);
		wsprintf(key, "FD%dReadOnly", d + 1);
		bool ro = GetPrivateProfileInt("Resume", key, 0, ini) != 0;
		OpenDiskImage(d, path, ro, id, false);
	}
	bool r = core.LoadShapshot(name, 0);
	// m88-custom: a game Game info had moved to the SR's ROMs is resumed on them again
	if (r && GameInfoFitROMs(core.GetBasicMode(), config.clock))
	{
		MachineReload();
		r = core.LoadShapshot(name, 0);
	}
	if (r)
		statusdisplay.Show(80, 2500, "前回の終了時の状態から再開しました");
	else
		statusdisplay.Show(80, 2500, "M88.sav から再開できません");
	for (uint i = 0; i < 2; i++)
		CreateDiskMenu(i);
	snapshotchanged = true;
	return r;
}

// ---------------------------------------------------------------------------
//	m88-custom: F11 released with F11Type 2-4 (M88 kai): 2 pause / run, 3 full speed (no wait) on / off,
//	4 CPU burst on / off
//
void WinUI::F11Action()
{
	switch (config.f11type)
	{
	case 2:
		SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(core.IsStopped() ? IDM_DBG_PLAY : IDM_DBG_PAUSE, 1), 0);
		break;

	case 3:
		config.flags ^= Config::fullspeed;
		if (config.flags & Config::fullspeed)
			config.flags &= ~Config::cpuburst;
		ApplyConfig();
		statusdisplay.Show(80, 2000, (config.flags & Config::fullspeed) ? "Full speed: on" : "Full speed: off");
		break;

	case 4:
		config.flags ^= Config::cpuburst;
		if (config.flags & Config::cpuburst)
			config.flags &= ~Config::fullspeed;
		ApplyConfig();
		statusdisplay.Show(80, 2000, (config.flags & Config::cpuburst) ? "Burst mode: on" : "Burst mode: off");
		break;
	}
}

// ---------------------------------------------------------------------------
//	m88-custom: the PC-8801 mouse (PC-8872 on the joystick port). It's "captured" while it's on, the
//	window is active and no menu, dialog or window move is under way: then raw input moves it, the clicks
//	go to it, and the cursor is hidden and clipped to the picture (or left free with MouseFreeCursor, when
//	only movement over the picture counts). Letting go is immediate; taking it back waits a moment, so a
//	run of menus or a click that activates the window doesn't grab the cursor or reach the PC-8801
//
bool WinUI::MouseWanted()
{
	return hwnd && (config.flags & Config::enablemouse) && !background && !guiactive && !sizemoving
		&& !mousealtfree && !IsIconic(hwnd);
}

void WinUI::UpdateMouse(bool now)
{
	if (!hwnd)
		return;
	if (!MouseWanted())
	{
		KillTimer(hwnd, mousetimer);
		if (mousecaptured)
			CaptureMouse(false);
		return;
	}
	if (mousecaptured)
		return;
	if (now)
	{
		KillTimer(hwnd, mousetimer);
		CaptureMouse(true);
	}
	else
		::SetTimer(hwnd, mousetimer, mouserecapturems, 0);
}

void WinUI::CaptureMouse(bool on)
{
	mousecaptured = on;
	mousebutton = 0;
	core.GetMouseUI()->Enable(on);
	bool hide = on && !config.mousefree;
	if (hide)
	{
		// onto the picture first, so the clip doesn't drag the cursor along an edge of the window
		RECT r;
		POINT pt;
		if (GetPictureRect(&r) && GetCursorPos(&pt) && !PtInRect(&r, pt))
			SetCursorPos((r.left + r.right) / 2, (r.top + r.bottom) / 2);
		M88ClipCursor(hwnd, CLIPCURSOR_MOUSE, 0);
		if (CursorOnPicture())
			SetCursor(0);
	}
	else
	{
		M88ClipCursor(hwnd, -CLIPCURSOR_MOUSE, 0);
		if (!on && CursorOnScreen())
			SetCursor(LoadCursor(0, IDC_ARROW));
	}
}

// the PC-8801 picture in screen coordinates: under the title and above the status bar, or the dock's view
bool WinUI::GetPictureRect(RECT* r)
{
	if (dockactive && !fullscreen)
		dock.GetView(r);
	else
	{
		GetClientRect(hwnd, r);
		r->top += TitleHeight();
		HWND hs = statusdisplay.GetHWnd();
		if (!fullscreen && hs && IsWindowVisible(hs) && GetParent(hs) == hwnd)
		{
			RECT sr;
			GetWindowRect(hs, &sr);
			r->bottom -= sr.bottom - sr.top;
		}
	}
	MapWindowPoints(hwnd, 0, (POINT*) r, 2);
	return r->right > r->left && r->bottom > r->top;
}

bool WinUI::CursorOnPicture()
{
	POINT pt;
	RECT r;
	if (!GetCursorPos(&pt) || !GetPictureRect(&r) || !PtInRect(&r, pt))
		return false;
	HWND hw = WindowFromPoint(pt);
	return hw == hwnd || GetParent(hw) == hwnd;
}

bool WinUI::MouseTakesClicks()
{
	return mousecaptured && (!config.mousefree || CursorOnPicture());
}

// the middle button, F12 (F12Type 2) and Input -> PC-8801 mouse: on (as a joystick if joy) or off. Turning it on
// turns off the joypad, which shares the port, and "Alt as GRPH", since Alt is how the cursor gets free
void WinUI::ToggleMouse(bool joy)
{
	bool on = !(config.flags & Config::enablemouse);
	if (on)
	{
		mousepadwas = (config.flags & Config::enablepad) != 0;
		config.flags &= ~(Config::enablepad | Config::suppressmenu | Config::mousejoymode);
		config.flags |= Config::enablemouse | (joy ? Config::mousejoymode : 0);
	}
	else
	{
		config.flags &= ~Config::enablemouse;
		if (mousepadwas)
			config.flags |= Config::enablepad;
		mousepadwas = false;
	}
	mousealtfree = false;
	ApplyConfig();
	if (on)
		statusdisplay.Show(80, 4000, (config.flags & Config::mousejoymode)
			? "PC-8801 mouse: on, as a joystick (middle button: off)" : "PC-8801 mouse: on (middle button: off)");
	else
		statusdisplay.Show(80, 3000, "PC-8801 mouse: off");
}

// ---------------------------------------------------------------------------
//	ChangeTapeImage
//	ディスク入れ替え
//
void WinUI::ChangeTapeImage()
{
	if (!ConfirmTapeSave())		// 編集を保存するか (M88gn)
		return;
	HANDLE hthread = GetCurrentThread();
	int prev = GetThreadPriority(hthread);
	SetThreadPriority(hthread, THREAD_PRIORITY_ABOVE_NORMAL);
	
	SetGUIFlag(true);
	
	core.Lock();
	tapemgr->Close();
	core.Unlock();

	OFNV5 ofn;
	memset(&ofn, 0, sizeof(ofn));
	ofn.lStructSize = WINVAR(OFNSIZE);
	ofn.FlagsEx = 0;		// 位置バーを消す指定 (OFN_EX_NOPLACESBAR) を付けると、Windows が古い形のダイアログを出す (DPI 対応の窓ではツールバーのアイコンが小さい)

	char filename[MAX_PATH];
	filename[0] = 0;
	
	ofn.hwndOwner = hwnd;
	ofn.lpstrFilter = "Tape image (*.t88;*.cmt;*.raw;*.zip;*.7z)\0*.t88;*.cmt;*.raw;*.zip;*.7z\0"	// m88-custom: zip, 7z
					  "T88 tape image (*.t88)\0*.t88\0"
					  "CMT tape image (*.cmt)\0*.cmt\0"
					  "PicoCmt RAW (*.raw)\0*.raw\0"
					  "All Files (*.*)\0*.*\0";
	ofn.lpstrFile = filename;
	ofn.nMaxFile = MAX_PATH;
	ofn.Flags = OFN_CREATEPROMPT | OFN_SHAREAWARE | OFN_NOCHANGEDIR;
	ofn.lpstrDefExt = "t88";
	ofn.lpstrTitle = "Open tape image";
	
	(*EnableIME)(hwnd, true);
	bool isopen = !!GetOpenFileName(&ofn);
	(*EnableIME)(hwnd, false);

	if (isopen)
	{
		// 無い名前なら (作るか聞かれて はい なら) 空の T88 を作る
		bool ok = true;
		if (GetFileAttributes(filename) == INVALID_FILE_ATTRIBUTES)
		{
			size_t len = strlen(filename);
			if ((len >= 4 && (!_stricmp(filename + len - 4, ".raw") || !_stricmp(filename + len - 4, ".cmt")))
				|| ZipDisk::IsArchive(filename))		// m88-custom: nor an archive
				ok = false;		// RAW・CMT は作れない (T88 だけ)
			else
				ok = TapeManager::CreateNew(filename);
			if (!ok)
				Lang::MessageBox(hwnd, "ファイルを作れませんでした。", "M88", MB_OK | MB_ICONERROR);
		}
		if (ok)
			OpenTapeImage(filename, !!(ofn.Flags & OFN_READONLY));
	}
	else
		OpenTapeImage("", false);		// 開かなかった (前のテープは閉じている)

	SetGUIFlag(false);
	SetThreadPriority(hthread, prev);
	snapshotchanged = true;
}

// ---------------------------------------------------------------------------
//	m88-custom: the CD-ROM menu. cdif.m88 reads disc images (.cue with its BIN files, CloneCD .ccd
//	with its .img, or .iso); the drive is changed through its ICDImage, with the core locked
//
void WinUI::LoadCDHistory()
{
	const char* ini = PC8801::GetM88IniPath();
	memset(cdhistory, 0, sizeof(cdhistory));
	int n = 0;
	for (int i = 0; i < cdhistorymax; i++)
	{
		char key[16];
		wsprintf(key, "History%d", i);
		GetPrivateProfileString("CDIF", key, "", cdhistory[n], MAX_PATH, ini);
		if (cdhistory[n][0])
			n++;
	}
	// the image in the drive (set by hand in the ini, say) is in the list too
	char now[MAX_PATH];
	GetPrivateProfileString("CDIF", "Image", "", now, MAX_PATH, ini);
	if (now[0])
	{
		for (int i = 0; i < n; i++)
			if (!_stricmp(cdhistory[i], now))
				return;
		memmove(cdhistory[1], cdhistory[0], Min(n, cdhistorymax - 1) * sizeof(cdhistory[0]));
		lstrcpy(cdhistory[0], now);
	}
}

void WinUI::SaveCDHistory()
{
	const char* ini = PC8801::GetM88IniPath();
	for (int i = 0; i < cdhistorymax; i++)
	{
		char key[16];
		wsprintf(key, "History%d", i);
		WritePrivateProfileString("CDIF", key, cdhistory[i][0] ? cdhistory[i] : 0, ini);
	}
}

// a file that opens a CD image: .cue, .ccd or .iso, or a .bin or .img with a .cue or .ccd of the same
// name next to it (sheet gets that one)
bool WinUI::IsCDImageName(const char* path, char* sheet)
{
	const char* ext = strrchr(path, '.');
	if (!ext || strchr(ext, '\\') || strchr(ext, '/'))
		return false;
	if (!_stricmp(ext, ".cue") || !_stricmp(ext, ".ccd") || !_stricmp(ext, ".iso"))
	{
		lstrcpyn(sheet, path, MAX_PATH);
		return true;
	}
	static const char* const sheets[] = { ".cue", ".ccd" };
	if (!_stricmp(ext, ".bin") || !_stricmp(ext, ".img"))
	{
		for (int i = 0; i < 2; i++)
		{
			int stem = int(ext - path);
			if (stem + 5 > MAX_PATH)
				return false;
			memcpy(sheet, path, stem);
			lstrcpy(sheet + stem, sheets[i]);
			DWORD a = GetFileAttributes(sheet);
			if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY))
				return true;
		}
	}
	return false;
}

void WinUI::OpenCDImage(const char* path)
{
	bool eject = !path || !path[0];
	core.Lock();
	ICDImage* cd = core.GetCDImage();
	bool ok = cd && cd->Mount(eject ? "" : path);
	int tracks = ok ? cd->GetNumTracks() : 0;
	core.Unlock();
	if (!cd)
	{
		statusdisplay.Show(80, 4000, "CD-ROM: no image drive (cdif.m88 isn't loaded, or it uses a real drive)");
		return;
	}
	// kept for the next start (cdif.m88 reads it); an image that can't be read isn't
	WritePrivateProfileString("CDIF", "Image", ok ? path : "", PC8801::GetM88IniPath());
	if (eject)
	{
		statusdisplay.Show(80, 3000, "CD-ROM: ejected");
		return;
	}
	if (!ok)
	{
		char msg[MAX_PATH + 64];
		_snprintf_s(msg, sizeof(msg), _TRUNCATE, Lang::T("This CD-ROM image can't be read:\n%s"), path);
		Lang::MessageBox(hwnd, msg, "M88", MB_OK | MB_ICONERROR);
		return;
	}
	// the newest first, once
	char p[MAX_PATH];
	lstrcpyn(p, path, MAX_PATH);
	int at = cdhistorymax - 1;
	for (int i = 0; i < cdhistorymax; i++)
		if (!_stricmp(cdhistory[i], p))
		{
			at = i;
			break;
		}
	memmove(cdhistory[1], cdhistory[0], at * sizeof(cdhistory[0]));
	lstrcpy(cdhistory[0], p);
	SaveCDHistory();

	char title[MAX_PATH];
	GetFileNameTitle(title, sizeof(title), path);
	statusdisplay.Show(80, 4000, "CD-ROM: %s (%d track%s)", title, tracks, tracks == 1 ? "" : "s");
}

void WinUI::ChangeCDImage()
{
	HANDLE hthread = GetCurrentThread();
	int prev = GetThreadPriority(hthread);
	SetThreadPriority(hthread, THREAD_PRIORITY_ABOVE_NORMAL);
	SetGUIFlag(true);

	OFNV5 ofn;
	memset(&ofn, 0, sizeof(ofn));
	ofn.lStructSize = WINVAR(OFNSIZE);
	char filename[MAX_PATH];
	filename[0] = 0;
	ofn.hwndOwner = hwnd;
	ofn.lpstrFilter = "CD-ROM image (*.cue;*.ccd;*.iso)\0*.cue;*.ccd;*.iso\0"
					  "CUE sheet (*.cue)\0*.cue\0"
					  "CloneCD (*.ccd)\0*.ccd\0"
					  "ISO image (*.iso)\0*.iso\0"
					  "All Files (*.*)\0*.*\0";
	ofn.lpstrFile = filename;
	ofn.nMaxFile = MAX_PATH;
	ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_SHAREAWARE | OFN_NOCHANGEDIR;
	ofn.lpstrTitle = "Open CD-ROM image";

	(*EnableIME)(hwnd, true);
	bool isopen = !!GetOpenFileName(&ofn);
	(*EnableIME)(hwnd, false);

	SetGUIFlag(false);
	SetThreadPriority(hthread, prev);

	char sheet[MAX_PATH];
	if (isopen)
		OpenCDImage(IsCDImageName(filename, sheet) ? sheet : filename);
}

void WinUI::UpdateCDMenu(HMENU hmenu)
{
	HMENU m = 0;
	for (int i = GetMenuItemCount(hmenu) - 1; i >= 0 && !m; i--)
	{
		HMENU s = GetSubMenu(hmenu, i);
		if (s && GetMenuState(s, IDM_CD_OPEN, MF_BYCOMMAND) != (UINT) -1)
			m = s;
	}
	if (!m)
		return;

	core.Lock();
	ICDImage* cd = core.GetCDImage();
	char now[MAX_PATH] = "";
	bool wait = false;
	if (cd)
		lstrcpyn(now, cd->GetPath(), MAX_PATH), wait = cd->GetWait();
	core.Unlock();

	EnableMenuItem(m, IDM_CD_OPEN, cd ? MF_ENABLED : MF_GRAYED);
	EnableMenuItem(m, IDM_CD_EJECT, now[0] ? MF_ENABLED : MF_GRAYED);
	EnableMenuItem(m, IDM_CD_CLEARHISTORY, cdhistory[0][0] ? MF_ENABLED : MF_GRAYED);
	EnableMenuItem(m, IDM_CD_WAIT, cd ? MF_ENABLED : MF_GRAYED);
	CheckMenuItem(m, IDM_CD_WAIT, cd && wait ? MF_CHECKED : MF_UNCHECKED);

	// the recent images, after Open and Eject and their separator: "&1 name.cue", the one in the drive checked
	DeleteMenu(m, IDM_CD_NOHISTORY, MF_BYCOMMAND);
	for (int i = 0; i < cdhistorymax; i++)
		DeleteMenu(m, IDM_CD_HISTORY + i, MF_BYCOMMAND);
	int pos = 3, n = 0;
	for (int i = 0; i < cdhistorymax && cdhistory[i][0]; i++, n++)
	{
		const char* name = cdhistory[i];
		for (const char* p = name; *p; p++)
		{
			if (IsDBCSLeadByte((BYTE) *p) && p[1])
				p++;
			else if (*p == '\\' || *p == '/')
				name = p + 1;
		}
		char buf[MAX_PATH + 8];
		char* q = buf;
		*q++ = '&', *q++ = char('0' + (i + 1) % 10), *q++ = ' ';
		for (const char* p = name; *p && q < buf + sizeof(buf) - 3; p++)
		{
			if (*p == '&')
				*q++ = '&';
			*q++ = *p;
		}
		*q = 0;
		UINT f = MF_BYPOSITION | MF_STRING | (cd ? 0 : MF_GRAYED) | (!_stricmp(cdhistory[i], now) ? MF_CHECKED : 0);
		InsertMenu(m, pos++, f, IDM_CD_HISTORY + i, buf);
	}
	if (!n)
		InsertMenu(m, pos, MF_BYPOSITION | MF_STRING | MF_GRAYED, IDM_CD_NOHISTORY, "(No recent images)");
}

// ---------------------------------------------------------------------------
//	WinUI::AskNewImageName
//	新しく作るイメージの名前を、保存の窓で聞く (M88gn)。既にある名前なら置き換えるか聞く (OFN_OVERWRITEPROMPT)
//
bool WinUI::AskNewImageName(char* filename, const char* filter, const char* defext, const char* title)
{
	OFNV5 ofn;
	memset(&ofn, 0, sizeof(ofn));
	ofn.lStructSize = WINVAR(OFNSIZE);
	ofn.FlagsEx = 0;

	filename[0] = 0;
	ofn.hwndOwner = hwnd;
	ofn.lpstrFilter = filter;
	ofn.lpstrFile = filename;
	ofn.nMaxFile = MAX_PATH;
	ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOREADONLYRETURN | OFN_NOCHANGEDIR;
	ofn.lpstrDefExt = defext;
	ofn.lpstrTitle = title;

	(*EnableIME)(hwnd, true);
	bool r = !!GetSaveFileName(&ofn);
	(*EnableIME)(hwnd, false);
	return r;
}

// ---------------------------------------------------------------------------
//	WinUI::NewDiskImage
//	新しいディスクイメージを作る (M88gn)。drive に入れる (-1 なら入れない)。
//	既にある名前は、置き換えてよいと答えたら消してから作る (ドライブに入っているイメージは置き換えない)
//
void WinUI::NewDiskImage(int drive)
{
	HANDLE hthread = GetCurrentThread();
	int prev = GetThreadPriority(hthread);
	SetThreadPriority(hthread, THREAD_PRIORITY_ABOVE_NORMAL);
	SetGUIFlag(true);

	char filename[MAX_PATH];
	if (AskNewImageName(filename, "D88 disk image (*.d88)\0*.d88\0"
								  "FDX disk image (*.fdx)\0*.fdx\0",
						"d88", "New disk image"))
	{
		char ext[_MAX_EXT];
		_splitpath(filename, NULL, NULL, NULL, ext);
		bool fdx = !_stricmp(ext, ".fdx");
		if (_stricmp(ext, ".d88") && !fdx)
			Lang::MessageBox(hwnd, "拡張子はd88またはfdxを指定して下さい", "M88", MB_ICONERROR | MB_OK);
		else if (diskmgr->IsImageOpen(filename))
			Lang::MessageBox(hwnd, "このディスクイメージはドライブに入っているため、置き換えられません。", "M88", MB_ICONERROR | MB_OK);
		else if (newdisk.Show(hinst, hwnd))
		{
			bool ok = true;
			if (GetFileAttributes(filename) != INVALID_FILE_ATTRIBUTES && !DeleteFile(filename))
				ok = false;
			if (ok)
				ok = diskmgr->CreateImage(filename, newdisk.GetTitle(), newdisk.GetType(),
										  newdisk.DoFormat() && !fdx);
			if (!ok)
				Lang::MessageBox(hwnd, "ディスクイメージを作れませんでした。", "M88", MB_ICONERROR | MB_OK);
			else if (drive >= 0)
			{
				bool was = DiskMounted(drive);
				if (!diskmgr->Unmount(drive))
					Lang::MessageBox(hwnd, "DiskManger::Unmount failed\nディスクの取り外しに失敗しました.", "M88", MB_ICONERROR | MB_OK);
				if (was)
					core.FDDMechSound(false);		// 取り出す音
				OpenDiskImage(drive, filename, false, 0, false);
				if (DiskMounted(drive))
					core.FDDMechSound(true);		// 入れる音
				snapshotchanged = true;
			}
			else
				statusdisplay.Show(70, 3000, "ディスクイメージを作りました.");
			if (ok && fdx && newdisk.DoFormat())
				statusdisplay.Show(70, 5000, "FDXのディスクはフォーマットしていません.");
		}
	}

	SetGUIFlag(false);
	SetThreadPriority(hthread, prev);
}

// ---------------------------------------------------------------------------
//	WinUI::NewTapeImage
//	空の T88 を作って開く (M88gn)。前のテープは閉じる。既にある名前は、置き換えてよいと答えたら作り直す
//
void WinUI::NewTapeImage()
{
	if (!ConfirmTapeSave())		// 編集を保存するか (M88gn)
		return;
	HANDLE hthread = GetCurrentThread();
	int prev = GetThreadPriority(hthread);
	SetThreadPriority(hthread, THREAD_PRIORITY_ABOVE_NORMAL);
	SetGUIFlag(true);

	char filename[MAX_PATH];
	if (AskNewImageName(filename, "T88 tape image (*.t88)\0*.t88\0", "t88", "New tape image"))
	{
		char ext[_MAX_EXT];
		_splitpath(filename, NULL, NULL, NULL, ext);
		if (_stricmp(ext, ".t88"))
			Lang::MessageBox(hwnd, "拡張子はt88を指定して下さい", "M88", MB_ICONERROR | MB_OK);
		else
		{
			core.Lock();
			tapemgr->Close();			// 開いているテープを置き換えることもあるので、先に閉じる
			core.Unlock();
			if (TapeManager::CreateNew(filename))
				OpenTapeImage(filename, false);
			else
			{
				OpenTapeImage("", false);
				Lang::MessageBox(hwnd, "ファイルを作れませんでした。", "M88", MB_OK | MB_ICONERROR);
			}
			snapshotchanged = true;
		}
	}

	SetGUIFlag(false);
	SetThreadPriority(hthread, prev);
}

void WinUI::OpenTapeImage(const char* filename, bool readonly)
{
	// m88-custom: from a zip or 7z, a tape of its working folder (zipdisk.h)
	std::string oldfolder = ZipDisk::FolderOf(tapefile);
	std::string copy;
	if (*filename && ZipDisk::IsArchive(filename))
	{
		copy = ArchiveTape(filename);
		if (copy.empty() && tapemgr->IsOpen())
			return;			// none taken (the menu closed, or no tape): the tape in stays in
		filename = copy.c_str();
	}

	core.Lock();
	bool r = *filename && tapemgr->Open(filename, readonly);
	core.Unlock();

	// デバッガの設定: テープを開いたらそのテープ、閉じたら (開けなかったら) ドライブ 1 のディスクに切り替える
	strncpy_s(tapefile, sizeof(tapefile), r ? filename : "", _TRUNCATE);
	SetDebugKey(r ? filename : diskinfo[0].filename);
	if (r)
		GetFileNameTitle(tapetitle, sizeof(tapetitle), filename);
	GameInfoUpdateTape();		// m88-custom: hashed as it goes in, for Game info
	UpdateTapeMenuText();		// 名前・変更の印 (M88gn)
	if (!oldfolder.empty())
		ReleaseZipFolder(oldfolder);		// m88-custom
	ApiEvent(r ? "tape_mount" : "tape_eject", "");		// API のイベント (M88gn)
}

// ---------------------------------------------------------------------------
//	WinUI::TapeNotify
//	テープからの知らせ (エミュレーションのスレッドから呼ばれる)
//
void WinUI::TapeNotify(void* ctx, int code)
{
	WinUI* ui = reinterpret_cast<WinUI*>(ctx);
	PostMessage(ui->hwnd, WM_M88_TAPERECORD, code, 0);
}

// m88-custom: a write to a write-protected disk was refused (from the emulation thread)
void WinUI::DiskRefusedNotify(void* ctx, int drive)
{
	WinUI* ui = reinterpret_cast<WinUI*>(ctx);
	PostMessage(ui->hwnd, WM_M88_DISKREFUSED, drive, 0);
}

// ---------------------------------------------------------------------------
//	WinUI::M88DebugBreak
//	デバッガがブレークポイントやステップで止めたときに Sequencer から届く。
//	VM のスレッドから UI を触らないよう、ここでまとめて直す (M88am から)
//
LRESULT WinUI::M88DebugBreak(HWND, WPARAM, LPARAM)
{
	// 知らせが届くまでの間に次のステップが始まっていたら捨てる (走り出したステップを止めないため)
	if (!core.GetDebugger()->IsBroken())
		return 0;
	if (!core.IsPaused())
		core.Pause(true);
	statusdisplay.SetStopped(true);
	ShowPauseStatus();
	codemon.ShowCpu(core.GetDebugger()->GetBreakCpu());
	codemon.FollowPC();
	// パターンのブレーク (M88gn): メモリの窓で揃った所を見せる
	if (core.GetDebugger()->GetBreakReason() == Debugger::brk_pattern)
		memmon.ShowMatch(core.GetDebugger()->GetBreakAddr(), core.GetDebugger()->GetBreakLength());
	tracemon.Refresh();
	videomon.Refresh();
	return 0;
}

void WinUI::ShowPauseStatus()
{
	// M88gn: 止まった理由 (どのブレークポイントか・読み書きした番地と値・その命令の番地) と、
	// 前に止まってからのメインの CPU のクロック数・時間 (ストップウォッチ)。同じものをステータスの窓にも出す
	// 止めたときは知らせが 2 回来ることがあるので、クロック数が変わっていなければ前の差をそのまま出す
	uint32 tick = core.GetCPUTick();
	bool newstop = !stoptickvalid || tick != stoptick;
	if (newstop)
	{
		laptext[0] = 0;
		if (stoptickvalid)
		{
			uint32 d = tick - stoptick;
			uint clock = core.GetCPUSpeed() ? core.GetCPUSpeed() : 1;	// 100kHz 単位 (40 = 4MHz)
			uint us = uint((unsigned __int64)(d) * 10 / clock);
			wsprintf(laptext, "+%u clk (%u.%.3u ms)", d, us / 1000, us % 1000);
		}
		stoptick = tick;
		stoptickvalid = true;
	}
	char why[160];
	statmon.CaptureStop(why, sizeof(why), laptext);
	// ラップタイムの窓: 止まった CPU とその PC (ブレークでなければメイン)
	if (newstop)
	{
		Debugger* dbg = core.GetDebugger();
		int cpu = dbg->IsBroken() ? int(dbg->GetBreakCpu()) : 0;
		lapmon.Record(tick, cpu, cpu ? core.GetCPU2()->GetPC() : core.GetCPU1()->GetPC(), why);
	}
	statusdisplay.Show(20, 0, "PAUSED  %s  PC:%.4x/%.4x  %s", why, core.GetCPU1()->GetPC(), core.GetCPU2()->GetPC(), laptext);
	statusdisplay.Update();
	ApiOnStop();			// API (M88gn): 止まったときの情報とイベント
}

// ---------------------------------------------------------------------------
//	ステップの対象の CPU: ブレークしていれば、ブレークした CPU。そうでなければメイン
//
PC8801::Debugger::CpuTarget WinUI::GetStepTarget()
{
	if (!core.IsStopped())
		return PC8801::Debugger::cpu_main;
	PC8801::Debugger* dbg = core.GetDebugger();
	if (dbg->IsBroken())
		return dbg->GetBreakCpu();
	if (codemon.IsOpen() && codemon.GetShownCpu() == PC8801::Debugger::cpu_sub && core.IsSubCPUActive())
		return PC8801::Debugger::cpu_sub;
	return PC8801::Debugger::cpu_main;
}

// ---------------------------------------------------------------------------
//	WinUI::DebugKey
//	デバッガのキー: 止まっている間 (ステップ中を含む) だけ F5 = Play、F11 = Step In、F10 = Step Over、
//	Shift+F11 = Step Out。動いている間は PC-8801 のキーとして渡す。押したキーは離したのも渡さない
//
bool WinUI::DebugKey(const MSG& msg)
{
	if (msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP)
	{
		if (debugswallow && msg.wParam == debugswallow)
		{
			debugswallow = 0;
			return true;
		}
		return false;
	}
	if (msg.message != WM_KEYDOWN && msg.message != WM_SYSKEYDOWN)
		return false;
	uint vk = (uint) msg.wParam;
	if (vk != VK_F5 && vk != VK_F10 && vk != VK_F11)
		return false;
	if (vk == VK_F11 && config.f11type == 2 && GetKeyState(VK_SHIFT) >= 0)
		return false;						// m88-custom: F11 is Pause, so its release resumes (F11Action)
	if (GetKeyState(VK_MENU) < 0)
		return false;						// Alt+F10 などはほかのショートカット
	// IsStopped は VM のスレッドでブレークした瞬間から立つ (知らせを UI が処理するまでの隙間も含める)
	if (!core.IsStopped() && !core.IsStepping())
		return false;
	uint id = vk == VK_F5 ? IDM_DBG_PLAY : vk == VK_F10 ? IDM_DBG_STEPOVER
			: GetKeyState(VK_SHIFT) < 0 ? IDM_DBG_STEPOUT : IDM_DBG_STEPIN;
	SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(id, 1), 0);
	debugswallow = vk;
	return true;
}

// ---------------------------------------------------------------------------
//	WinUI::M88TapeNotify
//	テープからの知らせを処理する
//
LRESULT WinUI::M88TapeNotify(HWND hwnd, WPARAM code, LPARAM)
{
	switch (code)
	{
	case TapeManager::notify_norecord:
		ShowOverlay("Tape: Record がオフなので、このセーブはテープに記録されません");
		break;

	case TapeManager::notify_notape:
		ShowOverlay("Tape: テープを開いていないので、このセーブは記録されません");
		break;
	}
	return 0;
}

// ---------------------------------------------------------------------------
//	m88-custom: WinUI::M88DiskRefused
//	A write to a write-protected disk was refused: the yellow notice says the save isn't written and where
//	the switch is (many disk images are protected by mistake)
//
LRESULT WinUI::M88DiskRefused(HWND hwnd, WPARAM drive, LPARAM)
{
	wchar_t d[4] = { wchar_t(L'1' + (drive & 1)), 0 };
	ShowOverlay(Lang::TF(L"Drive %1: the disk is write-protected, so this save isn't written.\n"
		L"To save, turn off Disk -> Drive %1 -> Write-protect.", d), 6000);
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::ShowOverlay
//	M88 の画面の中央に、知らせを数秒出す (フォーカスは移さない)
//
void WinUI::ShowOverlay(const char* msg)
{
	int n = MultiByteToWideChar(CP_ACP, 0, msg, -1, 0, 0);
	std::wstring w(n > 0 ? n : 1, 0);
	if (n > 0)
		MultiByteToWideChar(CP_ACP, 0, msg, -1, &w[0], n);
	w.resize(lstrlenW(w.c_str()));
	ShowOverlay(w);
}

// m88-custom: the notice in Unicode, one or more lines (\n), shown for ms; drawn in WmDrawItem
// (low: near the bottom of the picture, out of the way of the game)
void WinUI::ShowOverlay(const std::wstring& msg, int ms, bool low)
{
	if (!hoverlay)
	{
		hoverlay = CreateWindowEx(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
			"STATIC", "", WS_POPUP | WS_BORDER | SS_OWNERDRAW,
			0, 0, 0, 0, hwnd, 0, hinst, 0);
		if (!hoverlay)
			return;
		overlaybrush = CreateSolidBrush(RGB(255, 236, 140));
	}
	// The text size follows the screen's DPI (made again on a screen with another DPI)
	UINT dpi = Dpi::GetForWindow(hwnd);
	if (!overlayfont || overlaydpi != dpi)
	{
		HFONT font = CreateFont(-MulDiv(16, dpi, 96), 0, 0, 0, FW_BOLD, 0, 0, 0, SHIFTJIS_CHARSET,
			OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, "MS UI Gothic");
		if (font)
		{
			if (overlayfont)
				DeleteObject(overlayfont);
			overlayfont = font;
			overlaydpi = dpi;
		}
	}
	overlaytext = msg;

	// The window's size from the text's
	RECT tr = { 0, 0, 0, 0 };
	HDC hdc = GetDC(hoverlay);
	HGDIOBJ old = SelectObject(hdc, overlayfont ? (HGDIOBJ) overlayfont : GetStockObject(DEFAULT_GUI_FONT));
	DrawTextW(hdc, msg.c_str(), -1, &tr, DT_CALCRECT | DT_NOPREFIX);
	SelectObject(hdc, old);
	ReleaseDC(hoverlay, hdc);
	int w = tr.right - tr.left + MulDiv(40, dpi, 96);
	int h = tr.bottom - tr.top + MulDiv(24, dpi, 96);

	RECT cr;
	GetClientRect(hwnd, &cr);
	if (low && dockactive && !fullscreen)
		dock.GetView(&cr);
	POINT c = { (cr.left + cr.right) / 2, low ? cr.bottom - h / 2 - MulDiv(24, dpi, 96) : (cr.top + cr.bottom) / 2 };
	ClientToScreen(hwnd, &c);

	// The stacking order isn't changed (it is always above its owner, the main window. Raising it again with
	// HWND_TOPMOST raises the main window too and hides an open menu; as for StatusDisplay's corner display)
	SetWindowPos(hoverlay, 0, c.x - w / 2, c.y - h / 2, w, h, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
	InvalidateRect(hoverlay, 0, TRUE);
	::SetTimer(hwnd, 9, ms, 0);
}

// m88-custom: draws the notice: black on yellow, each line centred, the block centred
void WinUI::DrawOverlay(DRAWITEMSTRUCT* dis)
{
	RECT r = dis->rcItem;
	FillRect(dis->hDC, &r, overlaybrush);
	HGDIOBJ old = SelectObject(dis->hDC, overlayfont ? (HGDIOBJ) overlayfont : GetStockObject(DEFAULT_GUI_FONT));
	SetBkMode(dis->hDC, TRANSPARENT);
	SetTextColor(dis->hDC, RGB(0, 0, 0));
	RECT tr = r;
	DrawTextW(dis->hDC, overlaytext.c_str(), -1, &tr, DT_CALCRECT | DT_NOPREFIX);
	int th = tr.bottom - tr.top;
	tr = r;
	tr.top = (r.top + r.bottom - th) / 2;
	tr.bottom = tr.top + th;
	DrawTextW(dis->hDC, overlaytext.c_str(), -1, &tr, DT_CENTER | DT_NOPREFIX);
	SelectObject(dis->hDC, old);
}

// ---------------------------------------------------------------------------
//	m88-custom: WinUI::DebugWindowsKey
//	Alt+D (with "Apps key for shortcuts", Apps+D) hides the debug windows or shows them again
//	(Debug -> Windows -> Hide Debug Windows). It works whichever of M88's windows has the focus: the
//	main window, a debug window, the Workspace. The D key, down and up, doesn't reach the PC-8801
//
bool WinUI::DebugWindowsKey(const MSG& msg)
{
	static bool swallow = false;		// D was used for it: its release is dropped too
	if (msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP)
	{
		if (swallow && msg.wParam == 'D')
		{
			swallow = false;
			return true;
		}
		return false;
	}
	if ((msg.message != WM_KEYDOWN && msg.message != WM_SYSKEYDOWN) || msg.wParam != 'D')
		return false;
	if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_SHIFT) < 0)
		return false;						// (Ctrl+Alt is AltGr on some keyboards)
	if ((config.flag2 & Config::appshortcut) ? GetKeyState(VK_APPS) >= 0 : GetKeyState(VK_MENU) >= 0)
		return false;
	if (!(msg.lParam & 0x40000000))		// not again while it repeats
		SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(IDM_DEBUGWINDOWS, 1), 0);
	swallow = true;
	appsalone = false;					// Apps wasn't pressed alone
	return true;
}

// ---------------------------------------------------------------------------
//	WinUI::AppShortcut
//	ショートカットにアプリケーションキーを使う設定のとき、アプリケーションキー + キーを M88 の操作にする。
//	そのキーは、押したのも離したのも PC-8801 に渡さない (Alt はいつも GRPH として渡せる)
//	使ったら true
//
static const struct { uint vk; uint id; const char* name; } appshortcuts[] =
{
	{ VK_RETURN,	IDM_TOGGLEDISPLAY,	"Enter" },
	{ VK_F1,		IDM_SNAPSHOT_LOAD,	"F1" },
	{ VK_F2,		IDM_CAPTURE,		"F2" },
	{ VK_F9,		IDM_SHADER_NEXT,	"F9" },			// m88-custom: next shader preset
	{ VK_F10,		IDM_SNAPSHOT_SAVE,	"F10" },
	{ VK_F5,		IDM_DBG_PAUSE,		"F5" },			// デバッガ: 止める
	{ 'M',			IDM_SHOWMENU,		"M" },			// メニューを出す (メニューバーを隠しているとき。M88gn)
};

bool WinUI::AppShortcut(const MSG& msg)
{
	if (msg.hwnd != hwnd && !IsChild(hwnd, msg.hwnd))
		return false;
	if (msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP)
	{
		// ショートカットに使ったキーを離した (F12 を離すとリセットになるので、ここで止める)
		if (appswallow && msg.wParam == appswallow)
		{
			appswallow = 0;
			return true;
		}
		return false;
	}
	if (msg.message != WM_KEYDOWN && msg.message != WM_SYSKEYDOWN)
		return false;
	if (!(config.flag2 & Config::appshortcut) || GetKeyState(VK_APPS) >= 0)
		return false;
	for (int i = 0; i < sizeof(appshortcuts) / sizeof(appshortcuts[0]); i++)
	{
		if (msg.wParam == appshortcuts[i].vk)
		{
			if (!(msg.lParam & 0x40000000))		// キーリピートでは繰り返さない
				SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(appshortcuts[i].id, 1), 0);
			appswallow = appshortcuts[i].vk;
			appsalone = false;
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------
//	WinUI::SetShortcutLabels
//	メニューのショートカットの表示を、設定 (Alt / アプリケーションキー) に合わせる
//
void WinUI::SetShortcutLabels(HMENU hmenu)
{
	bool app = (config.flag2 & Config::appshortcut) != 0;
	for (int i = 0; i < sizeof(appshortcuts) / sizeof(appshortcuts[0]); i++)
	{
		char buf[128];
		if (!GetMenuString(hmenu, appshortcuts[i].id, buf, sizeof(buf) - 16, MF_BYCOMMAND))
			continue;
		char* tab = strchr(buf, '\t');
		if (!tab)
			continue;				// ショートカットを書いていない項目 (Debug の Step など)
		wsprintf(tab, "\t%s+%s", app ? "App" : "Alt", appshortcuts[i].name);
		MENUITEMINFO mii;
		memset(&mii, 0, sizeof(mii));
		mii.cbSize = sizeof(mii);
		mii.fMask = MIIM_STRING;		// 文字だけ変える (スナップショットの項目のサブメニューは残す)
		mii.dwTypeData = buf;
		SetMenuItemInfo(hmenu, appshortcuts[i].id, false, &mii);
	}
}

// ---------------------------------------------------------------------------
//	WinUI::SetScaleFlag
//	設定のダイアログの「画面2倍」を、表示の倍率に合わせる (2 倍以上なら入れる)
//
void WinUI::SetScaleFlag()
{
	if (config.screenscale >= 2)
		config.flag2 |= Config::stretchx2;
	else
		config.flag2 &= ~Config::stretchx2;
}

// ---------------------------------------------------------------------------
//	WinUI::WmDpiChanged
//	DPI の違う画面に移った: 位置は Windows の勧めに従い、大きさは表示の倍率どおりに作り直す
//	(枠・メニューの大きさが DPI で変わるため)
//
LRESULT WinUI::WmDpiChanged(HWND hwnd, WPARAM, LPARAM lp)
{
	if (!fullscreen)
	{
		layoutguard++;		// 移る途中の大きさで Free にしない (M88gn)
		// 勧めの大きさは WM_GETDPISCALEDSIZE で返した大きさ
		const RECT* r = (const RECT*) lp;
		SetWindowPos(hwnd, 0, r->left, r->top, r->right - r->left, r->bottom - r->top,
					 SWP_NOZORDER | SWP_NOACTIVATE);
		// ステータスバーの字と高さは作ったときの DPI のままなので、作り直す
		statusdisplay.Disable();
		ShowStatusWindow();			// ステータスバーを作り直し、窓の大きさも直す
		statusdisplay.Update();		// 作り直したステータスバーに知らせを出し直す
		dpimoved = true;
		layoutguard--;
	}
	else
	{
		// 全画面: メニューバーの右の端か右下に重ねた知らせとランプの字を、新しい DPI で作り直す (M88gn)
		ApplyFullScreenMenu();
		statusdisplay.Update();
	}
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::WmGetDpiScaledSize
//	DPI の違う画面に移る前に、移った後の窓の大きさを Windows に知らせる。
//	答えないと Windows は DPI の比で縮めた大きさにし、窓をドラッグしている間は
//	WM_DPICHANGED で直した大きさもその大きさで上書きされる
//
LRESULT WinUI::WmGetDpiScaledSize(HWND hwnd, WPARAM wp, LPARAM lp)
{
	UINT newdpi = (UINT) wp;
	UINT olddpi = Dpi::GetForWindow(hwnd);
	if (fullscreen || !newdpi || !olddpi || scalefree || IsZoomed(hwnd))	// Free なら Windows の勧めの大きさ (M88gn)
		return FALSE;

	uint width, height;
	GetClientSize(width, height);
	RECT rect;
	rect.left = 0;	rect.right = width;
	rect.top  = 0;	rect.bottom = height + MulDiv(statusdisplay.GetHeight(), newdpi, olddpi);
	if (TitleActive())
		rect.bottom += MulDiv(32, newdpi, 96);		// タイトルの段 (uititle.cpp の title_h)
	if (dockactive)		// 開いているペインの分 (M88gn)
	{
		int bits = dock.VisibleBits();
		for (int s = 0; s < DockHost::nsides; s++)
			if (bits & (1 << s))
				(s < DockHost::top ? rect.right : rect.bottom) += MulDiv(dock.DesiredExtent(s), newdpi, olddpi);
	}
	AdjustMainRect(&rect, newdpi);

	SIZE* size = (SIZE*) lp;
	size->cx = rect.right - rect.left;
	size->cy = rect.bottom - rect.top;
	return TRUE;
}

// ---------------------------------------------------------------------------
//	WinUI::GetClientSize
//	画面の部分の大きさ (表示の倍率・回転を入れる。ステータスバーは含まない)
//
void WinUI::GetClientSize(uint& width, uint& height)
{
	width = 640, height = 400;
	if (draw.CanCrtFilter() && (Limit(config.screenrotate, 3, 0) & 1))
		width = 400, height = 640;
	int scale = Limit(config.screenscale, 4, 1);
	width *= scale;
	height *= scale;
}

// ---------------------------------------------------------------------------
//	WinUI::ResizeWindow
//	ウィンドウの大きさを変える
//
void WinUI::ResizeWindow(uint width, uint height)
{
	appliedrot = draw.CanCrtFilter() ? Limit(config.screenrotate, 3, 0) : 0;
	if (appliedrot & 1)
	{
		uint t = width;
		width = height, height = t;
	}
	// ペインを出している間 (M88gn): 画面が表示の倍率の大きさになるように、ペインの分を足した窓にする
	if (dockactive && !fullscreen)
	{
		layoutguard++;
		if (!IsZoomed(hwnd) && !scalefree)		// Free なら窓の大きさは変えない (M88gn)
		{
			int sc = Limit(config.screenscale, 4, 1);
			int bits = dock.VisibleBits();
			RECT rect = { 0, 0, int(width) * sc, int(height) * sc + statusdisplay.GetHeight() };
			for (int s = 0; s < DockHost::nsides; s++)
				if (bits & (1 << s))
					(s < DockHost::top ? rect.right : rect.bottom) += dock.DesiredExtent(s);
			rect.bottom += TitleHeight();
			AdjustMainRect(&rect);
			SetWindowPos(hwnd, 0, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
						 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
		}
		dock.Layout();
		layoutguard--;
		return;
	}
	int scale = Limit(config.screenscale, 4, 1);
	width *= scale;
	height *= scale;

	RECT rect;
	rect.left = 0;	rect.right = width;
	rect.top  = 0;  rect.bottom = height + statusdisplay.GetHeight();

	int th = TitleHeight();		// タイトルの段 (M88gn)
	rect.bottom += th;
	AdjustMainRect(&rect);		// メニューバーは隠していることがある
	SetWindowPos(hwnd, 0, 0, 0, rect.right-rect.left, rect.bottom-rect.top,
				 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
	PostMessage(hwnd, WM_SIZE, SIZE_RESTORED, MAKELONG(width, height));
	RECT v = { 0, th, int(width), th + int(height) };
	draw.SetViewRect(th ? &v : 0);	// 画面はタイトルの段の下
	draw.Resize( width, height );
}

// ---------------------------------------------------------------------------
//	ステータスバー表示切り替え
//
void WinUI::ShowStatusWindow()
{
	if (!fullscreen)
	{
		layoutguard++;		// M88gn
		if (config.flags & PC8801::Config::showstatusbar)
			statusdisplay.Enable((config.flags & PC8801::Config::showfdcstatus) != 0);
		else
			statusdisplay.Disable();
		SetMenuBar(!HideMenuBar());
		ResizeWindow(640, 400);
		layoutguard--;
	}
	else
		ApplyFullScreenMenu();		// PC-8801 のマウスの設定が変わったときなど
}

// ---------------------------------------------------------------------------
//	WinUI::WmDrawItem
//	WM_DRAWITEM ハンドラ
//
LRESULT WinUI::WmDrawItem(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*) lparam;
	if (hoverlay && dis->hwndItem == hoverlay)		// m88-custom: the yellow notice
		DrawOverlay(dis);
	else if (dis->CtlType == ODT_MENU && dis->itemID == IDM_STATUS_MENU)
		statusdisplay.DrawMenuItem(dis);
	else if ((UINT) wparam == 1)
		statusdisplay.DrawItem(dis);
	return TRUE;
}

// ---------------------------------------------------------------------------
//	WinUI::WmMeasureItem
//	全画面のメニューバーの知らせ・ランプの項目の大きさ
//
LRESULT WinUI::WmMeasureItem(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	MEASUREITEMSTRUCT* mis = (MEASUREITEMSTRUCT*) lparam;
	if (mis->CtlType == ODT_MENU && mis->itemID == IDM_STATUS_MENU)
	{
		statusdisplay.MeasureMenuItem(mis);
		return TRUE;
	}
	return DefWindowProc(hwnd, WM_MEASUREITEM, wparam, lparam);
}

LRESULT WinUI::M88StatusMenu(HWND, WPARAM, LPARAM)
{
	statusdisplay.RedrawMenu();
	statusdisplay.RedrawOverlay();
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::ToggleDisplayMode
//	全画面・ウィンドウ表示切替  (ALT+ENTER)
//
void WinUI::ToggleDisplayMode()
{
	// m88-custom: was "not within 1 s of the last switch", which dropped a quick second Alt+Enter, so it
	// seemed to need pressing twice. Now only while the last switch is still to be done (it's posted:
	// M88ChangeDisplay); a held Alt+Enter's repeats are dropped in the message loop
	if (displaychanging)
		return;
	displaychanging = true;
	if (!fullscreen && dockactive)
		GetWindowRect(hwnd, &dockrect);		// ドックモード: 戻すときの位置・大きさ (M88gn)
	fullscreen = !fullscreen;

	if (fullscreen)
		statusdisplay.Disable();
	ChangeDisplayType(fullscreen);
}

// ---------------------------------------------------------------------------
//	WinUI::ChangeDisplayType
//	表示メソッド変更
//
void WinUI::ChangeDisplayType(bool savepos)
{
	if (winconfig.IsOpen())
	{
		winconfig.Close();
		SetGUIFlag(false);
	}
	if (savepos)
	{
		RECT rect;
		GetWindowRect(hwnd, &rect);
		point.x = rect.left; point.y = rect.top;
	}
	PostMessage(hwnd, WM_M88_CHANGEDISPLAY, 0, 0);
}

// ---------------------------------------------------------------------------
//	WinUI::M88ChangeDisplay
//	表示メソッドの変更
//
LRESULT WinUI::M88ChangeDisplay(HWND hwnd, WPARAM, LPARAM)
{
	// 画面ドライバの切替え
	// ドライバが false を返した場合 GDI ドライバが使用されることになる
	// ドックモードは窓でも縦横比を保って拡大する描き方 (M88gn)。全画面の間はペインを隠す
	layoutguard++;		// 全画面の行き来で Free にしない (M88gn)
	dock.SetSuspended(fullscreen);
	dock.SetTopInset(TitleHeight());
	if (fullscreen)
		draw.SetViewRect(0);		// 全画面は窓いっぱい (窓の表示はタイトルの段の下。M88gn)
	UpdateDockButtons();
	draw.SetFitStep(fullscreen ? config.fullwindow : 0);	// m88-custom: FullWindow, full screen only as in M88 kai
	if (!draw.ChangeDisplayMode
				(fullscreen || dockactive,
				(config.flags & PC8801::Config::force480) != 0,
				Limit(config.screenscale, 4, 1)))
		fullscreen = false;

	// 全画面: マウスが止まってしばらくしたらカーソルを消す。ウィンドウに戻ったら出す
	if (cursorhidden && !fullscreen)
		SetCursor(LoadCursor(0, IDC_ARROW));
	cursorhidden = false;
	RestartCursorTimer();

	// ウィンドウスタイル関係の変更
	wstyle = (DWORD)GetWindowLongPtr(hwnd, GWL_STYLE);
	LONG_PTR exstyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);

	if (!fullscreen)
	{
		wstyle = (wstyle & ~WS_POPUP) | (WS_CAPTION | WS_OVERLAPPED | WS_SYSMENU);
		if (dockactive)
			wstyle |= WS_THICKFRAME | WS_MAXIMIZEBOX;	// ドックモード (M88gn)
		exstyle &= ~WS_EX_TOPMOST;
		
//		SetCapture(hwnd);
		SetWindowLongPtr(hwnd, GWL_STYLE, wstyle);
		SetWindowLongPtr(hwnd, GWL_EXSTYLE, exstyle);
		statusdisplay.DisableOverlay();
		statusdisplay.DisableMenu();
		SetMenuBar(!HideMenuBar());		// ウィンドウ表示の設定に合わせる
		ResizeWindow(640, 400);
		if (dockactive && dockrect.right > dockrect.left)	// ドックモード: 全画面の前の位置・大きさに (M88gn)
			SetWindowPos(hwnd, config.topmost ? HWND_TOPMOST : HWND_NOTOPMOST, dockrect.left, dockrect.top, dockrect.right - dockrect.left,
						 dockrect.bottom - dockrect.top, SWP_FRAMECHANGED | SWP_NOACTIVATE);
		else
			SetWindowPos(hwnd, config.topmost ? HWND_TOPMOST : HWND_NOTOPMOST, point.x, point.y, 0, 0, SWP_NOSIZE | SWP_FRAMECHANGED | SWP_NOACTIVATE);
		// m88-custom: SWP_NOACTIVATE. At startup the window is still hidden, and activating it here
		// took the focus from whatever the user was doing even when M88 was launched not to
		ShowStatusWindow();
		for (int i = 0; i < nworkspaces; i++)
			workspace[i].HideForFullScreen(false);		// m88-custom: back, where they were
		HideFloatingForFullScreen(false);				// m88-custom: the floating windows too
		report = true;
		guimodebymouse = false;
	}
	else
	{
		if (guimodebymouse)
			SetGUIFlag(false);
			
//	ReleaseCapture();
		wstyle = (wstyle & ~(WS_CAPTION | WS_OVERLAPPED | WS_SYSMENU | WS_THICKFRAME | WS_MAXIMIZEBOX)) | WS_POPUP;	// ペインの間の枠も外す (M88gn)
		exstyle |= WS_EX_TOPMOST;
		SetWindowLongPtr(hwnd, GWL_STYLE, wstyle);
		SetWindowLongPtr(hwnd, GWL_EXSTYLE, exstyle);
		SetWindowText(hwnd, "M88-Custom");

		// 解像度は変えず、M88 のあるモニターいっぱいにする (メニューバーは上に出したまま)
		MONITORINFO mi;
		memset(&mi, 0, sizeof(mi));
		mi.cbSize = sizeof(mi);
		GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
		RECT& mr = mi.rcMonitor;
		SetWindowPos(hwnd, HWND_TOPMOST, mr.left, mr.top, mr.right - mr.left, mr.bottom - mr.top,
					 SWP_FRAMECHANGED | SWP_SHOWWINDOW);
		draw.Resize(640, 400);
		// m88-custom: the Workspace windows out of the way while full screen. If one of M88's windows had
		// the focus (the Workspace window Alt+Enter was pressed in), the full screen gets it
		HWND fg = GetForegroundWindow();
		DWORD fgpid = 0;
		if (fg)
			GetWindowThreadProcessId(fg, &fgpid);
		for (int i = 0; i < nworkspaces; i++)
			workspace[i].HideForFullScreen(true);
		HideFloatingForFullScreen(true);				// m88-custom: the floating windows too
		if (fgpid == GetCurrentProcessId() && fg != hwnd)
			SetForegroundWindow(hwnd);
		if (GetFocus() != hwnd && (!GetFocus() || IsChild(hwnd, GetFocus())))
			SetFocus(hwnd);		// (a window in a pane had it: the panes are hidden while full screen)
		// メニューバーを隠すか。ステータスバーの代わりに、知らせとランプをメニューバーの右の端
		// (隠しているなら画面の右下に重ねて) 出す
		ApplyFullScreenMenu();

		report = false;
	}
	SetGUIFlag(true);
	SetGUIFlag(false);
	SetGUIFlag(true);
	SetGUIFlag(false);
	layoutguard--;
	displaychanging = false;		// m88-custom: ToggleDisplayMode can switch again
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::WmEnterMenuLoop
//	WM_ENTERMENULOOP ハンドラ
//
LRESULT WinUI::WmEnterMenuLoop(HWND, WPARAM wp, LPARAM)
{
	if (!wp)
	{
		keyif.Activate(false);
		SetGUIFlag(true);
	}
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::WmExitMenuLoop
//	WM_EXITMENULOOP ハンドラ
//
LRESULT WinUI::WmExitMenuLoop(HWND, WPARAM wp, LPARAM)
{
	if (!wp)
	{
		keyif.Activate(true);
		SetGUIFlag(false);
	}
	return 0;
}

// ---------------------------------------------------------------------------
//	ボリューム変更
//
LRESULT WinUI::M88ChangeVolume(HWND, WPARAM c, LPARAM)
{
	if (c)
	{
		core.SetVolume((PC8801::Config*) c);
		core.GetSound()->SetMasterVolume(((PC8801::Config*) c)->volmaster);
		if (ICDImage* cd = core.GetCDImage())
			cd->SetVolume(((PC8801::Config*) c)->volcd);		// m88-custom: CD audio, heard at once too
	}
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::WmDisplayChange
//	WM_DISPLAYCHANGE ハンドラ
//
LRESULT WinUI::WmDisplayChange(HWND hwnd, WPARAM wp, LPARAM lp)
{
	resetwindowsize = fullscreen ? 0 : 5;
	return 0;
}

// ---------------------------------------------------------------------------
//	WinUI::DropFiles
//	WM_DROPFILES ハンドラ
//	午後Ｔ氏の実装をもとに作成しました．
//
LRESULT WinUI::WmDropFiles(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	HDROP hdrop = (HDROP) wparam;

	// 受け取ったファイルの数を確認
	int nfiles = DragQueryFile(hdrop, ~0, 0, 0);
	if (nfiles != 1)
	{
		statusdisplay.Show(50, 3000, "ドロップできるのはファイル１つだけです.");
		DragFinish(hdrop);
		return 0;
	}

	// ファイルネームを取得
	char path[MAX_PATH];
	DragQueryFile(hdrop, 0, path, 512);
	DragFinish(hdrop);
	DropFile(path);
	return 0;
}

// ---------------------------------------------------------------------------
//	m88-custom: a dropped file, by its kind (the main window, and Extra -> Disk drives off its drives)
//
void WinUI::DropFile(const char* path)
{
	char sheet[MAX_PATH];
	char ext[_MAX_EXT];
	{
		char drive[_MAX_DRIVE];
		char dir[_MAX_DIR];
		char fname[_MAX_FNAME];
		_splitpath(path, drive, dir, fname, ext);
	}

	if (strcmpi(ext, ".d88") == 0 || strcmpi(ext, ".fdx") == 0 || strcmpi(ext, ".zip") == 0
		|| strcmpi(ext, ".7z") == 0) {	// m88-custom: also a zip or 7z (of tapes only: the tape recorder)
		DropDiskImage(path);		// m88-custom: Shift/Ctrl pick the drive (M88 kai)
	} else if (strcmpi(ext, ".n80") == 0) {
		LoadMemoryImage(path);		// m88-custom: a memory image (X88000)
	} else if (strcmpi(ext, ".s88") == 0) {
		DropSnapshot(path);			// m88-custom: a snapshot, with its disk image from the same folder
	} else if (IsCDImageName(path, sheet)) {
		OpenCDImage(sheet);			// m88-custom: a CD image (a .bin or .img by its .cue or .ccd)
	} else if (strcmpi(ext, ".t88") == 0 || strcmpi(ext, ".cmt") == 0 || strcmpi(ext, ".raw") == 0) {
		if (ConfirmTapeSave())		// 編集を保存するか (M88gn)
			OpenTapeImage(path);
	} else {
		statusdisplay.Show(50, 3000, "非対応のファイルです.");
	}
}

// ---------------------------------------------------------------------------
//	マウス状態の取得
//
// m88-custom: the buttons go to the PC-8801 only while its mouse is captured (MouseTakesClicks).
// A left click on the picture while the mouse is on but let go takes it back, and isn't passed on
LRESULT WinUI::WmLButtonDown(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	if (MouseTakesClicks())
	{
		mousebutton |= 1;
		return 0;
	}
	if ((config.flags & Config::enablemouse) && !mousecaptured && !background && CursorOnPicture())
	{
		mousealtfree = false;
		UpdateMouse(true);
	}
	return 0;
}

LRESULT WinUI::WmLButtonUp(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	mousebutton &= ~1;
	return 0;
}

LRESULT WinUI::WmRButtonDown(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	if (MouseTakesClicks())
		mousebutton |= 2;
	return 0;
}

LRESULT WinUI::WmRButtonUp(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	if (mousebutton & 2)
	{
		mousebutton &= ~2;		// the PC-8801's right button
		return 0;
	}

	// 右クリックで本体のメニューを出す (PC-8801 のマウスが右ボタンを取っているときは出さない)。
	// 描画の子の窓の上で離したときは、子の窓の WM_CONTEXTMENU が届く (WmContextMenu)
	if (!MouseTakesClicks() && (short) HIWORD(lparam) >= TitleHeight())
	{
		POINT pt;
		GetCursorPos(&pt);
		ShowFullScreenMenu(pt.x, pt.y);
		return 0;
	}
	return 0;
}

// m88-custom: the middle button turns the PC-8801 mouse on and off (M88 kai); with Shift, on as a joystick
LRESULT WinUI::WmMButtonDown(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	ToggleMouse((wparam & MK_SHIFT) != 0);
	return 0;
}

LRESULT WinUI::WmInput(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	if (mousecaptured && (!config.mousefree || CursorOnPicture()))
		core.GetMouseUI()->RawInput((HRAWINPUT) lparam);
	return DefWindowProc(hwnd, WM_INPUT, wparam, lparam);
}

// ---------------------------------------------------------------------------
//	WinUI::WmContextMenu
//	描画の子の窓 (D3D11・D2D) の上で右ボタンを離すと、子の窓の DefWindowProc が親に送ってくる
//
LRESULT WinUI::WmContextMenu(HWND hwnd, WPARAM wparam, LPARAM lparam)
{
	// キーボード (Shift+F10・アプリケーションキー) からのものは使わない (アプリケーションキーはショートカットに使うため)。
	// タイトルバー・メニューバーの上 (窓の中でない所) は Windows に任せる (タイトルバーならシステムメニュー)
	if (!MouseTakesClicks() && lparam != (LPARAM) -1
		&& SendMessage(hwnd, WM_NCHITTEST, 0, lparam) == HTCLIENT)
	{
		POINT pt = { (short) LOWORD(lparam), (short) HIWORD(lparam) };
		ScreenToClient(hwnd, &pt);
		if (pt.y >= TitleHeight())		// タイトルの段の上では出さない
			ShowFullScreenMenu((short) LOWORD(lparam), (short) HIWORD(lparam));
		return 0;
	}
	return DefWindowProc(hwnd, WM_CONTEXTMENU, wparam, lparam);
}

// ---------------------------------------------------------------------------
//	WinUI::ShowFullScreenMenu
//	右クリック: 本体のメニューバーと同じ中身 (Control・Disk・…) をポップアップで出す (M88gn)
//
void WinUI::ShowFullScreenMenu(int x, int y)
{
	if (!hmenumain)
		return;
	HMENU hpopup = CreatePopupMenu();
	if (!hpopup)
		return;

	// メニューバーの各項目のサブメニューを、そのまま借りて並べる (知らせ・ランプの項目は飛ばす)
	int n = GetMenuItemCount(hmenumain);
	int added = 0;
	for (int i=0; i<n; i++)
	{
		HMENU sub = GetSubMenu(hmenumain, i);
		char text[64];
		if (!sub || !GetMenuString(hmenumain, i, text, sizeof(text), MF_BYPOSITION))
			continue;
		if (AppendMenu(hpopup, MF_POPUP | MF_STRING, (UINT_PTR) sub, text))
			added++;
	}

	// メニューの間は PC-8801 にキーを渡さず、エミュレーションを止める (メニューバーのときと同じ)
	keyif.Activate(false);
	SetGUIFlag(true);
	if (cursorhidden)
		SetCursor(LoadCursor(0, IDC_ARROW));

	// オーナーがフォアグラウンドでないと、出た直後に消えることがある (TrackPopupMenu の決まりごと)
	SetForegroundWindow(hwnd);
	// 選んだ項目はメニューが WM_COMMAND で送る (TPM_RETURNCMD は使わない。設定 (IDM_CONFIG) の ID は 0 で、
	// 返り値では「何も選ばなかった」と区別できないため)
	TrackPopupMenu(hpopup, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON, x, y, 0, hwnd, 0);
	PostMessage(hwnd, WM_NULL, 0, 0);

	// 借りたサブメニューは外してから消す (DestroyMenu はサブメニューも消すため)
	while (added-- > 0)
		RemoveMenu(hpopup, 0, MF_BYPOSITION);
	DestroyMenu(hpopup);

	SetGUIFlag(false);
	keyif.Activate(true);
	RestartCursorTimer();
}

// ---------------------------------------------------------------------------
//	WinUI::ApplyFullScreenMenu
//	全画面: 設定に合わせてメニューバーを隠す・出す。知らせとランプは、メニューバーを出しているなら
//	その右の端に、隠しているなら画面の右下に重ねて出す (M88gn)
//
void WinUI::ApplyFullScreenMenu()
{
	if (!fullscreen || !hmenumain)
		return;
	bool show = (config.flags & PC8801::Config::showstatusbar) != 0;
	bool showfd = (config.flags & PC8801::Config::showfdcstatus) != 0;
	if (HideMenuBar())
	{
		statusdisplay.DisableMenu();
		SetMenuBar(false);
		if (show)
			statusdisplay.EnableOverlay(showfd);
		else
			statusdisplay.DisableOverlay();
	}
	else
	{
		statusdisplay.DisableOverlay();
		SetMenuBar(true);
		if (show)
			statusdisplay.EnableMenu(showfd);
		else
			statusdisplay.DisableMenu();
	}
}

// ---------------------------------------------------------------------------
//	WinUI::HideMenuBar
//	今の表示 (全画面・ウィンドウ) でメニューバーを隠すか (M88gn)。
//	PC-8801 のマウスを使う設定では、右クリックでメニューを出せないので隠さない
//
bool WinUI::HideMenuBar()
{
	if (config.flags & Config::enablemouse)
		return false;
	return (fullscreen ? config.fullhidemenu : config.winhidemenu) != 0;
}

bool WinUI::SetMenuBar(bool show)
{
	if (!hmenumain)
		return false;
	HMENU want = (show && !TitleActive()) ? hmenumain : 0;	// 窓の表示はタイトルの段 (M88gn)
	InvalidateTitle();
	if (GetMenu(hwnd) == want)
		return false;
	SetMenu(hwnd, want);
	return true;
}

// ---------------------------------------------------------------------------
//	ウィンドウ移動モードに入る・出る
//
LRESULT WinUI::WmEnterSizeMove(HWND hwnd, WPARAM, LPARAM)
{
	sizemoving = true;		// m88-custom: let the PC-8801 mouse go while the window moves
	UpdateMouse(true);
	Snap::MainBegin(fullscreen);	// m88-custom: note the windows snapped to this one
	return 0;
}

LRESULT WinUI::WmExitSizeMove(HWND hwnd, WPARAM, LPARAM)
{
	sizemoving = false;
	Snap::MainEnd();
	mousealtfree = false;
	UpdateMouse(false);
	// ドラッグの間に DPI が変わったら、動かし終えたところで大きさを確かめ直す
	if (dpimoved)
	{
		dpimoved = false;
		if (!fullscreen)
			ResizeWindow(640, 400);
	}
	return 0;
}

// ---------------------------------------------------------------------------
//	WM_MOVE
//
LRESULT WinUI::WmMove(HWND hwnd, WPARAM, LPARAM)
{
	POINT srcpoint;
	srcpoint.x = 0, srcpoint.y = 0;
	ClientToScreen(hwnd, &srcpoint);

	draw.WindowMoved(srcpoint.x, srcpoint.y);
	if (sizemoving)
		Snap::MainChanged();		// m88-custom: the windows snapped to it move along
	return 0;
}

// ---------------------------------------------------------------------------
//	WM_M88_CLIPCURSOR
//
LRESULT WinUI::M88ClipCursor(HWND hwnd, WPARAM op, LPARAM)
{
	if (int(op) > 0)
		clipmode |= op;
	else
		clipmode &= ~(-(int)op);

	if (clipmode && !(clipmode & CLIPCURSOR_RELEASE))
	{
		RECT rect;
		POINT center;
		GetWindowRect(hwnd, &rect);

		if (clipmode & CLIPCURSOR_MOUSE)
		{
			// m88-custom: the picture, so the hidden cursor can't reach the title, menus or panes
			if (!GetPictureRect(&rect))
			{
				center.x = (rect.left + rect.right) / 2;
				center.y = (rect.top + rect.bottom) / 2;
				rect.left   = center.x - 180;
				rect.right  = center.x + 180;
				rect.top    = center.y - 180;
				rect.bottom = center.y + 180;
			}
		}				
		LOG4("rect: %d %d %d %d\n", rect.left, rect.top, rect.right, rect.bottom);
		ClipCursor(&rect);
	}
	else
	{
		ClipCursor(0);
	}
	return 1;
}

LRESULT WinUI::WmMouseMove(HWND hwnd, WPARAM wp, LPARAM lp)
{
/*	if (fullscreen)
	{
		POINTS p;
		p = MAKEPOINTS(lp);
		uint menu = p.y < 8;
		if (!guimodebymouse)
		{
			if (menu)
			{
				guimodebymouse = true;
				SetGUIFlag(true);
			}
		}
		else
		{
			if (!menu)
			{
				guimodebymouse = false;
				SetGUIFlag(false);
			}
		}
	}
*/	return 0;

}

// ---------------------------------------------------------------------------
//	全画面でカーソルを消すまでの時間を数え直す
//
void WinUI::RestartCursorTimer()
{
	// m88-custom: HideCursorDelayTime (0 hides at once, in WmSetCursor; -1 never) and HideCursorWindow
	if (CursorAutoHide() && config.hidecursorms > 0)
		::SetTimer(hwnd, cursortimer, config.hidecursorms, 0);
	else
		KillTimer(hwnd, cursortimer);
}

// m88-custom: DisableScreenSaver (M88 kai). The UI thread asks Windows to keep the display on
// (ES_DISPLAY_REQUIRED), which also holds off display sleep and system sleep; WmSysCommand turns
// down the screen saver and monitor power-off while M88 is the active window. M88 kai instead
// injects a zero mouse move every so often, which we avoid
// m88-custom: the Apps key's action (M88 kai APPType). 1 switches between 4 and 8 MHz without a reset, as
// Shift + wheel does; 2 switches the speed between 100% and 400% (not kept in M88.ini, like the speed itself)
void WinUI::AppsKey(int type)
{
	if (type == 1)
	{
		config.clock = config.clock == 40 ? 80 : 40;
		ApplyConfig();
		statusdisplay.Show(120, 1000, config.clock == 80 ? "CPU : 8MHz" : "CPU : 4MHz");
	}
	else if (type == 2)
	{
		config.speed = config.speed == 1000 ? 4000 : 1000;
		ApplyConfig();
		statusdisplay.Show(120, 1000, config.speed == 4000 ? "Speed : 400%" : "Speed : 100%");
	}
}

// m88-custom: Romaji input (M88 kai) on or off, from the menu or Ctrl+Apps. KANA reads as locked while it's on
// m88-custom: Control -> Mute sound (and the Volume mixer's MUTE): nothing is heard, the master volume stays as set.
// Not kept in M88.ini: M88 always starts with sound
void WinUI::ToggleMute()
{
	PC8801::Sound* s = core.GetSound();
	s->SetMute(!s->IsMuted());
	statusdisplay.Show(80, 2000, s->IsMuted() ? "Sound: muted" : "Sound: on");
}

void WinUI::ToggleRomaji()
{
	config.romaji = !config.romaji;
	keyif.SetRomaji(config.romaji != 0, config.romajidelay);
	statusdisplay.Show(80, 2000, config.romaji ? "ROMAJI ON" : "ROMAJI OFF");
}

void WinUI::ApplyScreenSaver()
{
	::SetThreadExecutionState(ES_CONTINUOUS | (config.noscreensaver ? ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED : 0));
}

LRESULT WinUI::WmSysCommand(HWND hwnd, WPARAM wp, LPARAM lp)
{
	// Alt+letter: the title row draws the menus itself and the window has no Windows menu bar, so
	// Windows' own Alt+letter (SC_KEYMENU with the letter) found no menu and beeped. Open the
	// title row's menu with that mnemonic instead; a letter no menu has still beeps
	if ((wp & 0xfff0) == SC_KEYMENU && lp > ' ' && TitleActive() && !HideMenuBar())
	{
		int i = TitleMenuByMnemonic((char) lp);
		if (i >= 0)
		{
			PostMessage(hwnd, WM_M88_TITLEMENU, i, 1);
			return 0;
		}
	}
	if (config.noscreensaver && ((wp & 0xfff0) == SC_SCREENSAVE || (wp & 0xfff0) == SC_MONITORPOWER))
		return 0;
	// Lock size: no Size from the window menu (Alt+Space) or the status bar's grip
	if (config.locksize && (wp & 0xfff0) == SC_SIZE && !fullscreen)
		return 0;
	// MaximizeButton (M88 kai): maximizing goes to full screen instead. The title strip's button,
	// a double-click on it and Win+Up all come here as SC_MAXIMIZE
	if (config.maximizefull && (wp & 0xfff0) == SC_MAXIMIZE && !fullscreen)
	{
		if (IsZoomed(hwnd))
			ShowWindow(hwnd, SW_RESTORE);
		ToggleDisplayMode();
		return 0;
	}
	return ::DefWindowProc(hwnd, WM_SYSCOMMAND, wp, lp);
}

// m88-custom: WindowForeground. In full screen the window is always on top
void WinUI::ApplyTopmost()
{
	if (hwnd && !fullscreen)
		SetWindowPos(hwnd, config.topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
					 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

// ---------------------------------------------------------------------------
//	カーソルが画面 (本体の窓のクライアント領域。メニューバーは除く) の上にあるか
//
bool WinUI::CursorOnScreen()
{
	POINT pt;
	if (!GetCursorPos(&pt))
		return false;
	HWND hw = WindowFromPoint(pt);
	if (hw != hwnd && GetParent(hw) != hwnd)
		return false;
	RECT rc;
	GetClientRect(hwnd, &rc);
	ScreenToClient(hwnd, &pt);
	return PtInRect(&rc, pt) != 0;
}

LRESULT WinUI::WmSetCursor(HWND hwnd, WPARAM wp, LPARAM lp)
{
	// m88-custom: no cursor while the PC-8801 mouse has it (unless MouseFreeCursor)
	if (mousecaptured && !config.mousefree && LOWORD(lp) == HTCLIENT)
	{
		SetCursor(0);
		return TRUE;
	}
	// 全画面: マウスが動いたらカーソルを出し、止まってしばらくしたら消す
	// m88-custom: in a window too with HideCursorWindow, over the picture only
	if (CursorAutoHide() && LOWORD(lp) == HTCLIENT && (fullscreen || ((HWND) wp == hwnd && CursorOnPicture())))
	{
		if (config.hidecursorms == 0)
		{
			SetCursor(0);
			return TRUE;
		}
		POINT pt;
		GetCursorPos(&pt);
		if (pt.x != cursorpos.x || pt.y != cursorpos.y)
		{
			cursorpos = pt;
			cursorhidden = false;
			RestartCursorTimer();
		}
		if (cursorhidden)
		{
			SetCursor(0);
			return TRUE;
		}
	}
	else if (cursorhidden)
	{
		cursorhidden = false;
		RestartCursorTimer();
	}

	if (fullscreen)
	{
		uint menu = LOWORD(lp) == HTMENU;
		if (!guimodebymouse)
		{
			if (menu)
			{
				guimodebymouse = true;
				SetGUIFlag(true);
			}
		}
		else
		{
			if (!menu)
			{
				guimodebymouse = false;
				SetGUIFlag(false);
			}
		}
	}
//	statusdisplay.Show(0, 0, "%d", LOWORD(lp));
	return DefWindowProc(hwnd, WM_SETCURSOR, wp, lp);
}

// ---------------------------------------------------------------------------
//	GUI 操作モードに入る
//
void WinUI::SetGUIFlag(bool gui)
{
	// m88-custom: menus and dialogs free the PC-8801 mouse's cursor; it's taken back a moment after they close
	guiactive = gui;
	if (!gui)
		mousealtfree = false;
	UpdateMouse(gui);
	if (gui && !background)
	{
		if (!background)
			::DrawMenuBar(hwnd);
	}
//	core.SetGUIFlag(gui);
	draw.SetGUIFlag(gui);
	core.HoldForGUI(gui && config.menupause);	// m88-custom (M88 kai ENHANCED bit 11)
}

// ---------------------------------------------------------------------------
//	スナップショットの名前を作る
//
void WinUI::GetSnapshotName(char* name, int n)
{
	char buf[MAX_PATH];
	char* title;

	if (n80active)
	{
		GetFileNameTitle(buf, sizeof(buf), n80file);		// m88-custom: a memory image (or its zip)
		title = buf;
	}
	else if (diskmgr->GetNumDisks(0))
	{
		GetFileNameTitle(buf, sizeof(buf), diskinfo[0].filename);
		title = buf;
	}
	else if (tapemgr->IsOpen())
	{
		title = tapetitle;
	}
	else
	{
		title = "snapshot";
	}
	
	// m88-custom: a game from a zip keeps its snapshots in its working folder, with its saves. Any
	// other goes to Snapshots\ next to M88.exe, with its image's key in the name (SnapshotKey)
	char dir[MAX_PATH] = "";
	const char* image = 0;
	std::string folder;
	if (n80active)
		image = n80file;		// m88-custom: a memory image: Snapshots\, by its file (or zip)
	else if (diskmgr->GetNumDisks(0))
	{
		image = diskinfo[0].filename;
		if (diskinfo[0].source[0])
			folder = ZipDisk::FolderOf(diskinfo[0].filename);
	}
	else if (tapemgr->IsOpen())
	{
		image = tapefile;
		folder = ZipDisk::FolderOf(tapefile);		// a tape game from a zip
	}
	char key[16] = "";
	if (!folder.empty())
		_snprintf_s(dir, MAX_PATH, _TRUNCATE, "%s\\", folder.c_str());
	else
	{
		_snprintf_s(dir, MAX_PATH, _TRUNCATE, "%sSnapshots\\", m88dir);
		if (image && image[0])
		{
			char k[16];
			SnapshotKey(image, k);
			wsprintf(key, " [%s]", k);
		}
	}
	if (n >= 0)
		_snprintf_s(name, MAX_PATH, _TRUNCATE, "%s%s%s_%d.s88", dir, title, key, n);
	else
		_snprintf_s(name, MAX_PATH, _TRUNCATE, "%s%s%s_?.s88", dir, title, key);
}

// ---------------------------------------------------------------------------
//	スナップショットの書込み
//
void WinUI::SaveSnapshot(int n)
{
	char name[MAX_PATH];
	GetSnapshotName(name, n);
	{
		// m88-custom: its folder (Snapshots\) is made with the first snapshot that goes there
		char folder[MAX_PATH];
		strcpy_s(folder, MAX_PATH, name);
		uchar* sep = _mbsrchr((uchar*) folder, '\\');
		if (sep)
		{
			*sep = 0;
			CreateDirectory(folder, 0);
		}
	}
	if (config.checkoverwritess && GetFileAttributes(name) != INVALID_FILE_ATTRIBUTES)
	{
		// m88-custom: CheckOverwriteSnapshot (M88 kai)
		char msg[MAX_PATH + 64];
		wsprintf(msg, Lang::T("%s に上書きしますか？"), name);
		SetGUIFlag(true);
		int res = Lang::MessageBox(hwnd, msg, "M88", MB_ICONQUESTION | MB_OKCANCEL | MB_DEFBUTTON2);
		SetGUIFlag(false);
		if (res != IDOK)
			return;
	}
	if (core.SaveShapshot(name))
		statusdisplay.Show(80, 3000, "%s に保存しました", name);
	else
		statusdisplay.Show(80, 3000, "%s に保存できません", name);
	currentsnapshot = n;
	snapshotchanged = true;
}

// ---------------------------------------------------------------------------
//	スナップショットの読み込み
//
void WinUI::LoadSnapshot(int n)
{
	char name[MAX_PATH];
	GetSnapshotName(name, n);
	if (config.checkloadss)
	{
		// m88-custom: CheckBeforeLoadSnapshot (M88 kai)
		char msg[MAX_PATH + 64];
		wsprintf(msg, Lang::T("%s から復元しますか？"), name);
		SetGUIFlag(true);
		int res = Lang::MessageBox(hwnd, msg, "M88", MB_ICONQUESTION | MB_OKCANCEL | MB_DEFBUTTON2);
		SetGUIFlag(false);
		if (res != IDOK)
			return;
	}
	RestoreSnapshot(name);
	currentsnapshot = n;
}

// m88-custom: the part of LoadSnapshot that loads a named file (also for a dropped snapshot)
bool WinUI::RestoreSnapshot(const char* name)
{
	bool r;
	if (diskinfo[0].filename && diskmgr->GetNumDisks(0) >= 2)
	{
		OpenDiskImage(1, diskinfo[0].filename, diskinfo[0].readonly, 1, false);
		r = core.LoadShapshot(name, diskinfo[0].filename);
	}
	else
	{
		r = core.LoadShapshot(name, 0);
	}

	if (r)
		PowerOn();			// m88-custom: Power OFF
	if (r)
		statusdisplay.Show(80, 2500, "%s から復元しました", name);
	else
		statusdisplay.Show(80, 2500, "%s から復元できません", name);
	for (uint i=0; i<2; i++)
		CreateDiskMenu(i);
	snapshotchanged = true;
	return r;
}	

// ---------------------------------------------------------------------------
//	スナップショット用のメニューを作成
//
bool WinUI::MakeSnapshotMenu()
{
	if (snapshotchanged)
	{
		int i;
		snapshotchanged = false;

		// メニューを元に戻す
		MENUITEMINFO mii;
		memset(&mii, 0, sizeof(mii));
		mii.cbSize = WINVAR(MIISIZE);
		mii.fMask = MIIM_SUBMENU;
		mii.hSubMenu = 0;
		SetMenuItemInfo(hmenumain, IDM_SNAPSHOT_LOAD, false, &mii);
		SetMenuItemInfo(hmenumain, IDM_SNAPSHOT_SAVE, false, &mii);
		
		// メニュー作成
		for (i=0; i<2; i++)
		{
			if (IsMenu(hmenuss[i]))
				DestroyMenu(hmenuss[i]);
			hmenuss[i] = CreatePopupMenu();
			if (!hmenuss[i])
				return false;
		}
		
		// スナップショットを検索
		int entries = 0;
		FileFinder ff;
		char buf[MAX_PATH];

		GetSnapshotName(buf, -1);
		size_t p = strlen(buf) - 5;
		// m88-custom: the name may have a folder in front (a game from a zip); FindNext gives the name only
		const uchar* sep = _mbsrchr((const uchar*) buf, '\\');
		if (sep)
			p -= (const char*) sep + 1 - buf;
		ff.FindFile(buf);
		while (ff.FindNext())
		{
			int n = ff.GetFileName()[p] - '0';
			if (0 <= n && n <= 9)
				entries |= 1 << n;
		}

		// メニュー作成
		for (i=0; i<10; i++)
		{
			wsprintf(buf, "&%d", i);
			AppendMenu(hmenuss[0], MF_STRING, IDM_SNAPSHOT_SAVE_0 + i, buf);
			
			if (entries & (1 << i))
			{
				CheckMenuItem(hmenuss[0], IDM_SNAPSHOT_SAVE_0 + i, MF_BYCOMMAND | MF_CHECKED);
				AppendMenu(hmenuss[1], MF_STRING, IDM_SNAPSHOT_LOAD_0 + i, buf);
				if (i == currentsnapshot)
					SetMenuDefaultItem(hmenuss[1], IDM_SNAPSHOT_LOAD_0 + i, FALSE );
			}
		}
		SetMenuDefaultItem(hmenuss[0], IDM_SNAPSHOT_SAVE_0 + currentsnapshot, FALSE );
		
		mii.hSubMenu = hmenuss[0];
		SetMenuItemInfo(hmenumain, IDM_SNAPSHOT_SAVE, false, &mii);
		if (entries)
		{
			mii.hSubMenu = hmenuss[1];
			SetMenuItemInfo(hmenumain, IDM_SNAPSHOT_LOAD, false, &mii);
		}
	}
	return true;
}

// ---------------------------------------------------------------------------
//	コマンドライン走査
//
//	書式:
//	M88 [-flags] diskimagepath
//
//	-bN		basic mode (hex)
//	-fA,B	flags (16進)	(A=flagsの中身, B=反映させるビット)
//	-gA,B	flag2 (16進)	(A=flag2の中身, B=反映させるビット)
//	-cCLK	clock (MHz) (10進)
//	-F		フルスクリーン起動
//
//	N, A, B の値は src/pc88/config.h を参照．
//	
//	現バージョンでは設定ダイアログでは設定できない組み合わせも
//	受け付けてしまうので要注意
//	例えばマウスを使用しながらキーによるメニュー抑制なんかはヤバイかも．
//
//	例:	M88 -b31 -c8 -f10,10 popfulmail.d88
//		V2 モード，8MHz，OPNA モードで popfulmail.d88 を起動する
//	
//	説明が分かりづらいのは百も承知です(^^;
//	詳しくは下を参照するか，開発室にでも質問してください．
//
//	他のパラメータも変更できるようにしたい場合も，一言頂ければ対応します．
//
void WinUI::ApplyCommandLine(const char* cmdline)
{
	bool change = false;
	while (*cmdline)
	{
		while (*cmdline == ' ')
			cmdline++;

		if (*cmdline == '-')
		{
			cmdline += 2;
			switch (cmdline[-1])
			{
				char* endptr;
				int32 newflags, activate;

			// BASIC モードを設定  -bモード番号
			case 'b':
				config.basicmode =
					Config::BASICMode(strtoul(cmdline, &endptr, 16));
				cmdline = endptr;
				change = true;
				break;

			// clock を設定  -cクロック
			case 'c':
				config.clock = Limit(strtoul(cmdline, &endptr, 10), 100, 1) * 10;
				cmdline = endptr;
				change = true;
				break;

			// フルスクリーン起動
			case 'F':
				fullscreen = true;
				break;

			// flags の値を設定  -g値,有効ビット
			case 'f':
				newflags = strtoul(cmdline, &endptr, 16);
				activate = ~0;
				if (*endptr == ',')
				{
					activate = strtoul(endptr+1, &endptr, 16);
				}
				cmdline = endptr;
				config.flags = (config.flags & ~activate) | (newflags & activate);
				change = true;
				break;

			// flag2 の値を設定  -g値,有効ビット
			case 'g':
				newflags = strtoul(cmdline, &endptr, 16);
				activate = ~0;
				if (*endptr == ',')
				{
					activate = strtoul(endptr+1, &endptr, 16);
				}
				cmdline = endptr;
				config.flag2 = (config.flag2 & ~activate) | (newflags & activate);
				change = true;
				break;
			}

			while (*cmdline && *cmdline != ' ')
				cmdline++;
			continue;
		}

		// 残りは多分ファイル名
		// m88-custom: a path in quotes (Explorer quotes one with spaces) without them
		std::string path = cmdline;
		while (!path.empty() && (path.back() == ' ' || path.back() == '\r' || path.back() == '\n'))
			path.pop_back();
		if (path.size() >= 2 && path.front() == '"')
			path = path.substr(1, path.find('"', 1) == std::string::npos ? std::string::npos : path.find('"', 1) - 1);
		if (path.size() > 4 && !_stricmp(path.c_str() + path.size() - 4, ".n80"))
			LoadMemoryImage(path.c_str());		// m88-custom: a memory image (loaded once M88 has started)
		else if (path.size() > 4 && !_stricmp(path.c_str() + path.size() - 4, ".s88"))
			snapcmdline = path;					// m88-custom: a snapshot, with its disk image, as when dropped (once M88 has started)
		else
		OpenDiskImage(path.c_str());
		break;
	}
}

// ---------------------------------------------------------------------------
//	録画 (M88gn): 始める・止める。保存先は始めるときに選ぶ
//
void WinUI::VideoAudioCb(void*, const int32* s, int samples, int rate)
{
	videorecorder.AddAudio((const int*) s, samples, rate);
}

void WinUI::ToggleVideoRecord()
{
	if (videorecorder.IsActive())
	{
		core.Lock();			// エミュレーションを止めてから (絵と音を渡している最中に終えないように)
		videorecorder.Stop();
		core.Unlock();
		return;
	}
	if (!draw.CanCrtFilter())
	{
		statusdisplay.Show(100, 4000, "録画は Direct3D 11 で描いているときだけ使えます");
		return;
	}
	char filename[MAX_PATH];
	SYSTEMTIME t;
	GetLocalTime(&t);
	wsprintf(filename, "M88_%.4d%.2d%.2d_%.2d%.2d%.2d.mp4", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
	OPENFILENAME ofn;
	memset(&ofn, 0, sizeof(ofn));
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = hwnd;
	ofn.lpstrFilter = "MP4 video (*.mp4)\0*.mp4\0";
	ofn.lpstrFile = filename;
	ofn.nMaxFile = sizeof(filename);
	ofn.lpstrDefExt = "mp4";
	ofn.lpstrTitle = "Record Video";
	ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
	SetGUIFlag(true);
	bool ok = GetSaveFileName(&ofn) != 0;
	SetGUIFlag(false);
	if (!ok)
		return;
	int mode = GetPrivateProfileInt("M88p2 for Windows", "VideoMode", 0, PC8801::GetM88IniPath()) ? VideoRecorder::raw : VideoRecorder::filtered;
	core.Lock();
	int fps = GetPrivateProfileInt("M88p2 for Windows", "VideoFps", 60, PC8801::GetM88IniPath());
	bool r = videorecorder.Prepare(filename, mode, fps);
	core.Unlock();
	if (!r)
		statusdisplay.Show(100, 5000, "録画を始められません: %s", videorecorder.GetError());
}

// ---------------------------------------------------------------------------
//	m88-custom: what Extra -> Shortcuts lists, as the keys work with the settings now
//
void WinUI::ShortcutsSource(void* ctx, PC8801::ShortcutsWindow::Data* d)
{
	typedef PC8801::ShortcutsWindow W;
	WinUI* ui = (WinUI*) ctx;
	const Config& c = ui->config;
	bool app = (c.flag2 & Config::appshortcut) != 0;
	d->appkey = app;
	const char* m = app ? "App" : "Alt";		// the modifier of M88's own shortcuts
	char k[48];

	wsprintf(k, "%s+Enter", m);		d->Add(W::g_window, k, "Full screen on/off");
	wsprintf(k, "%s+M", m);			d->Add(W::g_window, k, "Show the menu (also with the menu bar hidden)");
	d->Add(W::g_window, "Right-click", "The menu, over the picture (not while the PC-8801 mouse takes the clicks)");
	wsprintf(k, "%s+F9", m);		d->Add(W::g_window, k, "Next shader preset");
	wsprintf(k, "%s+F2", m);		d->Add(W::g_window, k, "Take a screenshot");
	wsprintf(k, "%s+D", m);			d->Add(W::g_window, k, "Hide the debug windows / show them again");

	// F12 and F11 as Input -> F12 key / F11 key set them
	const char* f12;
	if (!(c.flags & Config::disablef12reset))
		f12 = "Reset the PC-8801";
	else switch (c.f12type)
	{
	case 2:		f12 = "The PC-8801 mouse on/off (Shift+F12: as a joystick)"; break;
	case 3:		f12 = "The keypad's = key"; break;
	case 4:		f12 = "CAPS on/off"; break;
	case 6:		f12 = "The keypad's , key"; break;
	default:	f12 = "The COPY key"; break;
	}
	d->Add(W::g_keys, "F12", f12);
	d->Add(W::g_keys, "F11", c.f11type == 2 ? "Pause / run (when it's let go)" : c.f11type == 3 ? "Full speed on/off (when it's let go)"
		   : c.f11type == 4 ? "Burst mode on/off (when it's let go)" : "The STOP key");
	// the Apps key on its own: what Input -> Apps key sets; with Shift the other one
	d->Add(W::g_keys, "Apps", c.apptype == 1 ? "4 MHz / 8 MHz" : c.apptype == 2 ? "Speed 100% / 400%"
		   : "Nothing (Input -> Apps key sets it)", c.apptype != 1 && c.apptype != 2);
	d->Add(W::g_keys, "Shift+Apps", c.apptype == 1 ? "Speed 100% / 400%" : "4 MHz / 8 MHz");
	d->Add(W::g_keys, "Ctrl+Apps", "Romaji input on/off");
	// Alt is GRPH only with "no menus by key" (Configure -> その他; the PC-8801 mouse turns it off): else it opens the menus
	d->Add(W::g_keys, "Alt", "The PC-8801's GRPH key", !(c.flags & Config::suppressmenu));

	wsprintf(k, "%s+F10", m);		d->Add(W::g_snapshot, k, "Save a snapshot");
	wsprintf(k, "%s+F1", m);		d->Add(W::g_snapshot, k, "Load a snapshot");

	d->Add(W::g_mouse, "Middle button", "The PC-8801 mouse on/off");
	d->Add(W::g_mouse, "Shift+Middle button", "The PC-8801 mouse on, as a joystick");
	d->Add(W::g_mouse, "Wheel", "Volume, over the picture");
	d->Add(W::g_mouse, "Ctrl+Wheel", "Brightness of the empty lines, over the picture");
	d->Add(W::g_mouse, "Shift+Wheel", "4 MHz (down) / 8 MHz (up), without a reset");
	d->Add(W::g_mouse, "Alt", c.mouseoptype == 1 ? "Frees the cursor from the PC-8801 mouse until a click on the picture"
		   : "Frees the cursor: off (Input -> PC-8801 mouse -> Alt frees the cursor)", c.mouseoptype != 1);

	d->Add(W::g_drop, "Drop", c.autoreset ? "Into both drives, then reset" : "Into both drives");
	d->Add(W::g_drop, "Shift+Drop", "Into drive 1, no reset");
	d->Add(W::g_drop, "Ctrl+Drop", "Into drive 2, no reset");
	d->Add(W::g_drop, "Shift+Ctrl+Drop", "Into both drives, no reset");

	wsprintf(k, "%s+F5", m);		d->Add(W::g_debugger, k, "Pause");
	d->Add(W::g_debugger, "F5", "Run (while stopped)");
	d->Add(W::g_debugger, "F10", "Step over (while stopped)");
	d->Add(W::g_debugger, "F11", c.f11type == 2 ? "Step in: off while F11 is Pause (Shift+F11 still steps out)" : "Step in (while stopped)", c.f11type == 2);
	d->Add(W::g_debugger, "Shift+F11", "Step out (while stopped)");

	d->Add(W::g_debugwin, "Ctrl+G", "Go to an address (memory, code)");
	d->Add(W::g_debugwin, "Ctrl+F", "Find (memory)");
	d->Add(W::g_debugwin, "F3 / Shift+F3", "Find the next / the previous");
	d->Add(W::g_debugwin, "Ctrl+C", "Copy what it shows");
	d->Add(W::g_debugwin, "Wheel", "Scroll");
	d->Add(W::g_debugwin, "Ctrl+Wheel", "Text size");
	d->Add(W::g_debugwin, "Ctrl++ / Ctrl+-", "Text larger / smaller");
	d->Add(W::g_debugwin, "Ctrl+0", "Text size back to the default");
	d->Add(W::g_debugwin, "Insert / Enter / Delete", "Labels: add / edit / remove");
	d->Add(W::g_debugwin, "A", "Overview: every setting / only the changed ones");

	d->Add(W::g_floating, "Drag", "By the title bar onto a Workspace window (or the panes): docks it there");
	d->Add(W::g_floating, "Shift+Drag", "Just moves it: no snapping, no docking");
	d->Add(W::g_floating, "Right-click", "On the title bar: its menu, with the Dock items");
}

// ---------------------------------------------------------------------------
//	m88-custom: what Extra -> Overview shows (InfoMonitor), from the UI thread
//
void WinUI::InfoSource(void* ctx, PC8801::InfoMonitor::Data* d)
{
	WinUI* ui = (WinUI*) ctx;
	d->cfg = ui->config;
	d->stopped = ui->core.IsStopped();
	for (int i = 0; i < 2; i++)
	{
		PC8801::InfoMonitor::Drive& dr = d->drive[i];
		const DiskInfo& di = ui->diskinfo[i];
		dr.mounted = di.filename[0] != 0;
		lstrcpyn(dr.file, di.filename, MAX_PATH);
		dr.readonly = dr.mounted && ui->diskmgr->IsWriteProtected(i);		// m88-custom: header, file or "open read-only"
		dr.disk = dr.mounted ? ui->diskmgr->GetCurrentDisk(i) : 0;
		dr.ndisks = dr.mounted ? ui->diskmgr->GetNumDisks(i) : 0;
		const char* t = dr.mounted && dr.disk >= 0 ? ui->diskmgr->GetImageTitle(i, dr.disk) : 0;
		lstrcpyn(dr.title, t ? t : "", sizeof(dr.title));
	}
	d->tape = ui->tapefile[0] != 0;
	lstrcpyn(d->tapefile, ui->tapefile, MAX_PATH);
	d->tapepos = d->tape ? ui->tapemgr->GetTimeMs() : 0;
	d->tapelen = d->tape ? ui->tapemgr->GetLengthMs() : 0;
	d->tapeplay = d->tape && ui->tapemgr->IsMotor() && !ui->tapemgr->IsRecording();
	d->taperec = d->tape && ui->tapemgr->IsRecording();
	d->caps = ui->keyif.CapsOn();
	d->kana = ui->keyif.KanaOn();
	d->addons[0] = 0;
	const vector<WinCore::AddonInfo>& a = ui->core.GetAddons();
	for (size_t i = 0; i < a.size(); i++)
	{
		int n = lstrlen(d->addons);
		if (a[i].loaded && n + lstrlen(a[i].name) + 3 < int(sizeof(d->addons)))
			wsprintf(d->addons + n, "%s%s", n ? ", " : "", a[i].name);
	}
	typedef BOOL (WINAPI* GetDEP)(HANDLE, LPDWORD, PBOOL);
	static GetDEP getdep = (GetDEP) GetProcAddress(GetModuleHandle("kernel32.dll"), "GetProcessDEPPolicy");
	DWORD flags = 0;
	BOOL permanent = FALSE;
	d->depoff = getdep && getdep(GetCurrentProcess(), &flags, &permanent) && !(flags & 1);

	// the sound sources: M88's FM chips and BEEP, and every add-on's own (named by its module). The tape and
	// disk noises and the OPN monitor's tap aren't shown
	d->nsound = 0;
	PC8801::Sound::SourceInfo src[24];
	int n = ui->core.GetSound()->GetSources(src, 24);
	const PC8801::Config& c = ui->config;
	for (int i = 0; i < n && d->nsound < 12; i++)
	{
		const char* name = 0;
		bool addon = src[i].module[0] != 0;
		if (addon)
			name = src[i].module;
		else if (src[i].ss == static_cast<ISoundSource*>(ui->core.GetOPN1()))
			name = (c.flags & PC8801::Config::enableopna) ? "OPNA (44h)" : "OPN (44h)";
		else if (src[i].ss == static_cast<ISoundSource*>(ui->core.GetOPN2()))
			name = (c.flags & PC8801::Config::opnaona8) ? "Sound Board II (A8h)" : (c.flags & PC8801::Config::opnona8) ? "PC-8801-11 (A8h)" : 0;
		else if (src[i].ss == static_cast<ISoundSource*>(ui->core.GetBEEP()))
			name = "BEEP";
		if (!name)
			continue;
		PC8801::InfoMonitor::Data::SoundSrc& s = d->sound[d->nsound++];
		lstrcpyn(s.name, name, sizeof(s.name));
		s.addon = addon;
		s.playing = src[i].idlems < 1000;
	}
}

// ---------------------------------------------------------------------------
//	m88-custom: what Extra -> Sound meter shows (SoundMeter), from the UI thread: the FM chips'
//	channels, BEEP and the add-ons' own sources by their output, and the latest samples of the mix
//
// ---------------------------------------------------------------------------
//	m88-custom: Extra -> Disk browser (diskbrowser.cpp). The file in each drive (the zip for a zip's
//	disk) and its lamp; putting a disk in as a drop does; our dialogs open
//
void WinUI::BrowserDrives(void* ctx, char path[2][MAX_PATH], bool busy[2])
{
	WinUI* ui = (WinUI*) ctx;
	int lamps[3];
	statusdisplay.GetLamps(lamps);
	for (int d = 0; d < 2; d++)
	{
		const DiskInfo& di = ui->diskinfo[d];
		strcpy_s(path[d], MAX_PATH, !ui->DiskMounted(d) ? "" : di.source[0] ? di.source : di.filename);
		busy[d] = (lamps[d] & 1) != 0;
	}
}

void WinUI::BrowserInsert(void* ctx, const char* path, int how)
{
	((WinUI*) ctx)->DropDiskImage(path, how);
}

void WinUI::BrowserGui(void* ctx, bool on)
{
	((WinUI*) ctx)->SetGUIFlag(on);
}

void WinUI::SoundMeterSource(void* ctx, PC8801::SoundMeter::Data* d)
{
	WinUI* ui = (WinUI*) ctx;
	const PC8801::Config& c = ui->config;

	PC8801::SoundMeter::Data::Chip& c1 = d->chip[0];
	c1.present = ui->core.GetOPN1() != 0;
	if (c1.present)
	{
		lstrcpy(c1.name, (c.flags & PC8801::Config::enableopna) ? "OPNA (44h)" : "OPN (44h)");
		ui->core.GetOPN1()->GetMeter(&c1.m);
	}
	PC8801::SoundMeter::Data::Chip& c2 = d->chip[1];
	const char* name2 = (c.flags & PC8801::Config::opnaona8) ? "Sound Board II (A8h)" : (c.flags & PC8801::Config::opnona8) ? "PC-8801-11 (A8h)" : 0;
	c2.present = name2 && ui->core.GetOPN2();
	if (c2.present)
	{
		lstrcpy(c2.name, name2);
		ui->core.GetOPN2()->GetMeter(&c2.m);
	}

	d->nother = 0;
	PC8801::Sound::SourceInfo src[24];
	int n = ui->core.GetSound()->GetSources(src, 24);
	for (int i = 0; i < n && d->nother < 8; i++)
	{
		PC8801::SoundMeter::Data::Other& o = d->other[d->nother];
		if (src[i].module[0])
		{
			lstrcpyn(o.name, src[i].module, sizeof(o.name));
			char* dot = strrchr(o.name, '.');
			if (dot && !lstrcmpi(dot, ".m88"))
				*dot = 0;
		}
		else if (src[i].ss == static_cast<ISoundSource*>(ui->core.GetBEEP()))
			lstrcpy(o.name, "BEEP");
		else
			continue;
		o.peak = src[i].peak;
		d->nother++;
	}
	d->rate = ui->core.GetSound()->GetScope(d->scope, PC8801::SoundMeter::Data::fftsize);
}

// ---------------------------------------------------------------------------
//	m88-custom: Extra -> Quick buttons. The machine's CAPS and KANA as it sees them (Romaji input holds
//	KANA on), and what the buttons do: RESET is Control -> Reset (so "ask before reset" asks), CAPS and
//	KANA turn them the other way, GRPH is held until clicked again, ROMAJI is Input -> Romaji input
//
void WinUI::QuickButtonsSource(void* ctx, PC8801::QuickButtons::State* s)
{
	WinUI* ui = (WinUI*) ctx;
	s->romaji = ui->keyif.RomajiOn();
	s->caps = ui->keyif.CapsOn();
	s->kana = ui->keyif.KanaOn() || s->romaji;
	uint8 m[16];
	ui->keyif.GetMatrix(m);
	s->grph = (m[8] & 0x10) != 0;
}

// ---------------------------------------------------------------------------
//	m88-custom: Extra -> Disk drives. Each drive's file and disk as its Disk menu shows them, its lamp,
//	write protection and history, and the disks of the sets in the drives (the drive menus' disks). What
//	the buttons do goes to the window as the drive menus' commands (WM_COMMAND), so it works as from them
//

// the disk's name as the drive's menu shows it ("&1 name\tWP"), its && single again; true: WP
static bool DiskMenuLabel(HMENU m, UINT id, char* out, int len)
{
	char text[MAX_PATH];
	out[0] = 0;
	if (GetMenuString(m, id, text, sizeof(text), MF_BYCOMMAND) <= 0)
		return false;
	char* p = strchr(text, ' ');
	p = p ? p + 1 : text;
	char* tab = strchr(p, '\t');
	bool wp = tab && !strcmp(tab, "\tWP");
	if (tab)
		*tab = 0;
	char* q = out;
	for (; *p && q < out + len - 2; p++)
	{
		if (IsDBCSLeadByte((BYTE) *p) && p[1])
			*q++ = *p++;
		else if (*p == '&' && p[1] == '&')
			p++;
		*q++ = *p;
	}
	*q = 0;
	return wp;
}

// the two drives hold disks of the same set (one image, or one zip)
bool WinUI::SameDiskSet(int a, int b)
{
	const DiskInfo& x = diskinfo[a];
	const DiskInfo& y = diskinfo[b];
	if (!x.filename[0] || !y.filename[0])
		return false;
	return !_stricmp(x.source[0] ? x.source : x.filename, y.source[0] ? y.source : y.filename);
}

void WinUI::DiskDrivesSource(void* ctx, PC8801::DiskDrives::State* s)
{
	typedef PC8801::DiskDrives DD;
	WinUI* ui = (WinUI*) ctx;
	int lamps[3];
	statusdisplay.GetLamps(lamps);
	s->swap = ui->config.swapdrivemenu != 0;
	char buf[MAX_PATH];
	for (int d = 0; d < 2; d++)
	{
		const DiskInfo& di = ui->diskinfo[d];
		DD::Drive& dr = s->drive[d];
		dr.busy = (lamps[d] & 1) != 0;
		dr.history = ui->history[d][0][0] != 0;
		dr.open = di.filename[0] != 0;		// (an image open at No disk: its name, and "No disk")
		dr.disk = -1;
		if (!dr.open)
			continue;
		dr.in = ui->DiskMounted(d);
		dr.wp = dr.in && ui->diskmgr->IsWriteProtected(d);
		GetFileNameTitle(buf, sizeof(buf), di.source[0] ? di.source : di.filename);	// (a zip's disk: the zip)
		MultiByteToWideChar(CP_ACP, 0, buf, -1, dr.name, DD::namelen);
		dr.name[DD::namelen - 1] = 0;
		if (di.hmenu)
		{
			for (int i = GetMenuItemCount(di.hmenu) - 1; i >= 0; i--)
			{
				UINT id = GetMenuItemID(di.hmenu, i);
				if (id >= UINT(di.idchgdisk) && id < UINT(di.idchgdisk + 60))
					dr.ndisks++;
			}
			if (dr.in && di.currentdisk >= 0)
			{
				DiskMenuLabel(di.hmenu, di.idchgdisk + di.currentdisk, buf, sizeof(buf));
				MultiByteToWideChar(CP_ACP, 0, buf, -1, dr.title, DD::titlelen);
				dr.title[DD::titlelen - 1] = 0;
				dr.disk = di.currentdisk;
			}
		}
	}

	// the sets: the first drive's (in the menu's order), and the other's when it's another
	int n = 0;
	for (int k = 0; k < 2; k++)
	{
		int d = s->swap ? 1 - k : k;
		const DiskInfo& di = ui->diskinfo[d];
		if (!di.filename[0] || !di.hmenu || (n && ui->SameDiskSet(d, s->group[0].drive)))
			continue;
		DD::Group& grp = s->group[n++];
		grp.used = true;
		grp.drive = d;
		wcscpy_s(grp.name, s->drive[d].name);
		for (int i = 0; i < DD::maxdisks; i++)
		{
			if (GetMenuState(di.hmenu, di.idchgdisk + i, MF_BYCOMMAND) == UINT(-1))
				break;
			grp.disk[i].wp = DiskMenuLabel(di.hmenu, di.idchgdisk + i, buf, sizeof(buf));
			MultiByteToWideChar(CP_ACP, 0, buf, -1, grp.disk[i].label, DD::labellen);
			grp.disk[i].label[DD::labellen - 1] = 0;
			grp.ndisks = i + 1;
		}
		for (int t = 0; t < 2; t++)
			grp.in[t] = (t == d || ui->SameDiskSet(t, d)) && ui->DiskMounted(t) ? ui->diskinfo[t].currentdisk : -1;
	}
}

void WinUI::DiskDrivesAction(void* ctx, PC8801::DiskDrives::What what, int drive, int from, int index, const RECT* rect, const char* path)
{
	typedef PC8801::DiskDrives DD;
	WinUI* ui = (WinUI*) ctx;
	if (what == DD::a_drop)
	{
		// on a drive, a disk image goes in that drive; anything else, or off the drives, as a drop on the window
		char ext[_MAX_EXT];
		_splitpath(path, 0, 0, 0, ext);
		if (drive >= 0 && (!_stricmp(ext, ".d88") || !_stricmp(ext, ".fdx") || !_stricmp(ext, ".zip") || !_stricmp(ext, ".7z")))
			ui->DropDiskImage(path, drive ? PC8801::DiskBrowser::drive2 : PC8801::DiskBrowser::drive1);
		else
			ui->DropFile(path);
		return;
	}
	if (drive < 0 || drive > 1)
		return;
	HWND hwnd = ui->hwnd;
	switch (what)
	{
	case DD::a_open:
		PostMessage(hwnd, WM_COMMAND, drive ? IDM_CHANGEIMAGE_2 : IDM_CHANGEIMAGE_1, 0);
		return;
	case DD::a_nodisk:
		PostMessage(hwnd, WM_COMMAND, (drive ? IDM_CHANGEDISK_2 : IDM_CHANGEDISK_1) + 63, 0);
		return;
	case DD::a_eject:
		PostMessage(hwnd, WM_COMMAND, drive ? IDM_EJECT_2 : IDM_EJECT_1, 0);
		return;
	case DD::a_wp:			// m88-custom: the WP tag
		PostMessage(hwnd, WM_COMMAND, drive ? IDM_WP_2 : IDM_WP_1, 0);
		return;
	case DD::a_disk:
		if (from < 0 || from > 1 || index < 0)
			return;
		if (drive == from || ui->SameDiskSet(drive, from))
			PostMessage(hwnd, WM_COMMAND, (drive ? IDM_CHANGEDISK_2 : IDM_CHANGEDISK_1) + index, 0);
		else
		{
			// a disk of the other drive's set: that image (for a zip, the copy that holds the disk) in this drive
			const DiskInfo& f = ui->diskinfo[from];
			std::string file = f.filename;
			int image = index;
			if (f.source[0])
			{
				std::vector<ZipDisk::Disk> disks = ZipDisk::Disks(ZipDisk::FolderOf(f.filename));
				if (index >= int(disks.size()))
					return;
				file = disks[index].file, image = disks[index].image;
			}
			bool was = ui->DiskMounted(drive);
			ui->OpenDiskImage(drive, file.c_str(), false, image, false);
			if (was)
				ui->core.FDDMechSound(false);
			if (ui->DiskMounted(drive))
				ui->core.FDDMechSound(true);
			ui->snapshotchanged = true;
		}
		return;
	case DD::a_history:
		break;
	default:
		return;
	}

	// the drive's file history, and Clear file history, as a menu under the button (its items as from
	// the drive's menu)
	if (!rect)
		return;
	const DiskInfo& di = ui->diskinfo[drive];
	HMENU m = CreatePopupMenu();
	if (!m)
		return;
	int n = 0;
	UINT first = drive ? IDM_HISTORY_2 : IDM_HISTORY_1;
	if (di.hmenu)
	{
		for (int i = 0; i < GetMenuItemCount(di.hmenu); i++)
		{
			UINT id = GetMenuItemID(di.hmenu, i);
			char text[MAX_PATH];
			if (id >= first && id < first + historymax && GetMenuString(di.hmenu, i, text, sizeof(text), MF_BYPOSITION) > 0)
				AppendMenu(m, MF_STRING, id, text), n++;
		}
	}
	if (n)
	{
		AppendMenu(m, MF_SEPARATOR, 0, 0);
		AppendMenu(m, MF_STRING, IDM_CLEARHISTORY, "&Clear file history");
	}
	else
		AppendMenu(m, MF_STRING | MF_GRAYED, 0, "(no history)");
	// as the title row's menus: no keys to the PC-8801 and the emulation paused while it's open
	ui->keyif.Activate(false);
	ui->SetGUIFlag(true);
	if (ui->cursorhidden)
		SetCursor(LoadCursor(0, IDC_ARROW));
	SetForegroundWindow(hwnd);		// (a menu whose owner isn't in the foreground may not close)
	TPMPARAMS tpm;
	tpm.cbSize = sizeof(tpm);
	tpm.rcExclude = *rect;
	TrackPopupMenuEx(m, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_LEFTBUTTON | TPM_VERTICAL, rect->left, rect->bottom, hwnd, &tpm);
	PostMessage(hwnd, WM_NULL, 0, 0);
	DestroyMenu(m);
	ui->SetGUIFlag(false);
	ui->keyif.Activate(true);
	ui->RestartCursorTimer();
}

// ---------------------------------------------------------------------------
//	m88-custom: Screen -> Display panel. The picture's settings as they are now, and the commands of the
//	Screen submenus it replaced (sent, so the panel shows the change at once; Edit list... posted, as
//	it opens Options)
//
void WinUI::DisplayPanelSource(void* ctx, PC8801::DisplayPanel::State* s)
{
	WinUI* ui = (WinUI*) ctx;
	const Config& c = ui->config;
	s->canfilter = ui->draw.CanCrtFilter();
	s->disp = Limit(c.screendisplay, int(Config::disp_max), 0);
	s->shadersel = c.shadersel;
	s->scan = c.crtscan, s->mask = c.crtmask, s->pitch = c.crtpitch, s->sharp = c.crtsharp, s->bright = c.crtbright;
	s->glow = c.crtglow, s->breath = c.crtbreath, s->breathexp = c.crtbreathexp, s->vignette = c.crtvignette;
	s->cblur = c.crtcornerblur, s->plasmalv = c.plasmalevels, s->plasmabg = c.plasmabg;
	bool k15 = (c.flags & Config::fv15k) != 0, full = (c.flags & Config::fullline) != 0;
	s->monitor = k15 ? (full ? 0 : 1) : (full ? 3 : 2);
	s->no24k = (c.basicmode & 2) != 0;
	s->rotate = c.screenrotate & 3;
	int n = 0;
	for (int k = 0; k < Config::shadermax && n < PC8801::DisplayPanel::maxshaders; k++)
	{
		if (!c.shaderlist[k][0])
			continue;
		char name[Config::shaderpathlen];
		RAShader::DisplayName(c.shaderlist[k], name, sizeof(name));
		MultiByteToWideChar(CP_ACP, 0, name, -1, s->shadername[n], PC8801::DisplayPanel::namelen);
		s->shadername[n][PC8801::DisplayPanel::namelen - 1] = 0;
		s->shaderk[n++] = k;
	}
	s->nshaders = n;
}

void WinUI::DisplayPanelAction(void* ctx, UINT command)
{
	WinUI* ui = (WinUI*) ctx;
	if (command == IDM_SHADER_LIST)
		PostMessage(ui->hwnd, WM_COMMAND, command, 0);
	else
		SendMessage(ui->hwnd, WM_COMMAND, command, 0);
}

// ---------------------------------------------------------------------------
//	m88-custom: Extra -> Volume mixer. The volumes as Config has them, mute, and what each part plays now:
//	the chips' state as the Sound meter reads it (both chips), in dB, after the part's fader (and for the
//	rhythm sounds the RHYTHM fader too), as 0-1 over 48 dB; the master's is the output (Sound's scope)
//
namespace
{
	double MixerMax(double a, double b)
	{
		return a > b ? a : b;
	}

	double MixerLevel(double db)
	{
		return db >= 0 ? 1 : db <= -48 ? 0 : 1 + db / 48;
	}
}

void WinUI::VolumeMixerSource(void* ctx, PC8801::VolumeMixer::State* s)
{
	typedef PC8801::VolumeMixer VM;
	WinUI* ui = (WinUI*) ctx;
	const PC8801::Config& c = ui->config;
	memset(s, 0, sizeof(*s));
	int* v = s->vol;
	v[VM::f_fm] = c.volfm, v[VM::f_ssg] = c.volssg, v[VM::f_adpcm] = c.voladpcm, v[VM::f_rhythm] = c.volrhythm;
	v[VM::f_beep] = c.volbeep;
	v[VM::f_cd] = c.volcd;
	v[VM::f_bd] = c.volbd, v[VM::f_sd] = c.volsd, v[VM::f_top] = c.voltop, v[VM::f_hh] = c.volhh;
	v[VM::f_tom] = c.voltom, v[VM::f_rim] = c.volrim, v[VM::f_master] = c.volmaster;
	s->muted = ui->core.GetSound()->IsMuted();
	s->opna = (c.flags & (PC8801::Config::enableopna | PC8801::Config::opnaona8)) != 0;	// (an OPNA at 44h, or the Sound Board II's at A8h)
	ICDImage* cd = ui->core.GetCDImage();
	s->cd = cd != 0;

	const double none = -1000;
	double db[VM::nfaders];
	for (int i = 0; i < VM::nfaders; i++)
		db[i] = none;
	PC8801::OPNIF* chips[2] = { ui->core.GetOPN1(), (c.flags & (PC8801::Config::opnaona8 | PC8801::Config::opnona8)) ? ui->core.GetOPN2() : 0 };
	for (int k = 0; k < 2; k++)
	{
		if (!chips[k])
			continue;
		PC8801::OPNIF::Meter m;
		chips[k]->GetMeter(&m);
		for (int i = 0; i < (m.opna ? 6 : 3); i++)
			if (m.fm[i].on)
				db[VM::f_fm] = MixerMax(db[VM::f_fm], -m.fm[i].att * 0.09375);
		for (int i = 0; i < 3; i++)
		{
			const PC8801::OPNIF::Meter::SSG& g = m.ssg[i];
			if ((g.tone || g.noise) && (g.env || g.vol > 0))
				db[VM::f_ssg] = MixerMax(db[VM::f_ssg], g.env ? 0.0 : -(15 - int(g.vol)) * 3.0);
		}
		if (m.opna && m.adpcm && m.adpcmlevel > 0)
			db[VM::f_adpcm] = MixerMax(db[VM::f_adpcm], 20 * log10(m.adpcmlevel / 255.0));
		for (int i = 0; m.opna && i < 6; i++)
			if (m.rhythm[i].on && m.rhythm[i].amp > 0)
				db[VM::f_bd + i] = MixerMax(db[VM::f_bd + i], 20 * log10(m.rhythm[i].amp / 32768.0) - m.rhythm[i].att * 0.75);
	}
	for (int i = 0; i < VM::f_master; i++)
	{
		if (i == VM::f_rhythm || i == VM::f_beep || i == VM::f_cd)
			continue;
		bool drum = i >= VM::f_bd && i <= VM::f_rim;
		if (db[i] <= none || v[i] <= VM::volmin || (drum && v[VM::f_rhythm] <= VM::volmin))
			continue;
		double d = db[i] + v[i] + (drum ? v[VM::f_rhythm] : 0);
		s->level[i] = MixerLevel(d);
		if (drum)
			s->level[VM::f_rhythm] = MixerMax(s->level[VM::f_rhythm], s->level[i]);
	}

	// the beep: what it made since the last look, after its fader (it's 8192 at 0 dB, a quarter of full scale)
	if (PC8801::Beep* beep = ui->core.GetBEEP())
	{
		int pk = beep->GetPeak();
		if (pk > 0 && v[VM::f_beep] > VM::volmin)
			s->level[VM::f_beep] = MixerLevel(20 * log10(pk / 8192.0));
	}

	// the CD audio: what it mixed since the last look, after its fader (full scale at 0 dB)
	if (cd)
	{
		int pk = cd->GetPeak();
		if (pk > 0 && v[VM::f_cd] > VM::volmin)
			s->level[VM::f_cd] = MixerLevel(20 * log10(pk / 32768.0));
	}

	// the master: only what was mixed since the last look. While nothing is mixed (paused, a menu open)
	// the ring keeps its last samples, and reading them again held the light up
	static uint lastpos = 0;
	int16 scope[1024];
	uint pos;
	if (ui->core.GetSound()->GetScope(scope, 1024, &pos))
	{
		int fresh = int(Min(pos - lastpos, 1024U));
		lastpos = pos;
		int pk = 0;
		for (int i = 1024 - fresh; i < 1024; i++)
			pk = Max(pk, scope[i] < 0 ? -scope[i] : int(scope[i]));
		if (pk > 0)
			s->level[VM::f_master] = MixerLevel(20 * log10(pk / 32768.0));
	}
}

void WinUI::VolumeMixerAction(void* ctx, int fader, int value)
{
	typedef PC8801::VolumeMixer VM;
	WinUI* ui = (WinUI*) ctx;
	if (fader == VM::a_mute)
	{
		ui->ToggleMute();
		return;
	}
	PC8801::Config& c = ui->config;
	int* const vols[VM::nfaders] =
	{
		&c.volfm, &c.volssg, &c.voladpcm, &c.volrhythm, &c.volbeep, &c.volcd, &c.volbd, &c.volsd, &c.voltop, &c.volhh, &c.voltom, &c.volrim, &c.volmaster,
	};
	if (fader < 0 || fader >= VM::nfaders)
		return;
	*vols[fader] = Limit(value, int(VM::volmax), int(VM::volmin));
	ui->core.SetVolume(&c);								// as Options' page, heard at once
	ui->core.GetSound()->SetMasterVolume(c.volmaster);
	if (ICDImage* cd = ui->core.GetCDImage())
		cd->SetVolume(c.volcd);
}

void WinUI::QuickButtonsAction(void* ctx, int button)
{
	WinUI* ui = (WinUI*) ctx;
	switch (button)
	{
	case PC8801::QuickButtons::b_reset:
		SendMessage(ui->hwnd, WM_COMMAND, IDM_RESET, 0);
		break;
	case PC8801::QuickButtons::b_caps:
		ui->keyif.FlipCaps();
		break;
	case PC8801::QuickButtons::b_kana:
		if (!ui->keyif.RomajiOn())
			ui->keyif.FlipKana();
		break;
	case PC8801::QuickButtons::b_grph:					// held until clicked again, shared with the Software keyboard
		ui->keyif.HoldGrph(ui->keyif.GrphHeld() ? PC8801::WinKeyIF::grph_off : PC8801::WinKeyIF::grph_lock);
		break;
	case PC8801::QuickButtons::closed:					// no light left to show it: let go
		if (!ui->softkbd.IsShown())
			ui->keyif.HoldGrph(PC8801::WinKeyIF::grph_off);
		break;
	case PC8801::QuickButtons::b_romaji:
		SendMessage(ui->hwnd, WM_COMMAND, IDM_ROMAJI, 0);	// as Input -> Romaji input
		break;
	}
}

// ---------------------------------------------------------------------------
//	m88-custom: Debug -> Windows -> Hide Debug Windows / Show debug windows again. With any debug window open (the
//	monitors and Video, docked or floating), it closes them all and keeps which were open in M88.ini
//	([DebugWindows] Hidden, their sections); with none open, it opens those again (a docked one goes back
//	to its pane)
//
bool WinUI::AnyDebugWindowOpen()
{
	DockClient* list[64];
	int n = DockClient::List(list, 64);
	for (int i = 0; i < n; i++)
		if (list[i]->DockIsDebug() && list[i]->DockIsOpen())
			return true;
	return false;
}

void WinUI::ToggleDebugWindows()
{
	const char* ini = PC8801::GetM88IniPath();
	DockClient* list[64];
	int n = DockClient::List(list, 64);
	if (AnyDebugWindowOpen())
	{
		char set[1024] = "";
		for (int i = 0; i < n; i++)
		{
			DockClient* c = list[i];
			if (!c->DockIsDebug() || !c->DockIsOpen())
				continue;
			const char* s = c->DockSection();
			if (s && lstrlen(set) + lstrlen(s) + 2 < int(sizeof(set)))
				wsprintf(set + lstrlen(set), "%s%s", set[0] ? "," : "", s);
			c->DockClose();
		}
		WritePrivateProfileString("DebugWindows", "Hidden", set, ini);
	}
	else
	{
		char set[1024];
		GetPrivateProfileString("DebugWindows", "Hidden", "", set, sizeof(set), ini);
		for (char* p = set; *p; )
		{
			char* e = p;
			while (*e && *e != ',')
				e++;
			char end = *e;
			*e = 0;
			DockClient* c = DockClient::FindBySection(p);
			if (c && c->DockIsDebug() && !c->DockIsOpen())
				c->DockOpen(hinst, hwnd);
			p = end ? e + 1 : e;
		}
	}
	SetFocus(hwnd);
}

// ---------------------------------------------------------------------------
//	m88-custom: Debug -> Debug Windows Panel (DebugPanel): which debug window is open (a button is lit),
//	and a button does its menu command. IDM_DEBUGWINDOWS: whether any is open (Hide all / Show again)
//
bool WinUI::PanelState(void* ctx, int id)
{
	WinUI* ui = (WinUI*) ctx;
	switch (id)
	{
	case IDM_CODEMON:		return ui->codemon.IsOpen();
	case IDM_WATCHREGISTER:	return ui->regmon.IsOpen();
	case IDM_MEMMON:		return ui->memmon.IsOpen();
	case IDM_MNEMMON:		return ui->mnemmon.IsOpen();
	case IDM_LABELMON:		return ui->lblmon.IsOpen();
	case IDM_BPMON:			return ui->bpmon.IsOpen();
	case IDM_IOBPMON:		return ui->iobpmon.IsOpen();
	case IDM_WATCHMON:		return ui->watchmon.IsOpen();
	case IDM_TRACEMON:		return ui->tracemon.IsOpen();
	case IDM_STATMON:		return ui->statmon.IsOpen();
	case IDM_SUBLOGMON:		return ui->sublogmon.IsOpen();
	case IDM_IOMON:			return ui->iomon.IsOpen();
	case IDM_LOADMON:		return ui->loadmon.IsOpen();
	case IDM_VIDEOMON:		return ui->videomon.IsOpen();
	case IDM_BASMON:		return ui->basmon.IsOpen();
	case IDM_LAPMON:		return ui->lapmon.IsOpen();
	case IDM_SOUNDMON:		return ui->opnmon.IsOpen();
	case IDM_DEBUGWINDOWS:	return ui->AnyDebugWindowOpen();
	}
	return false;
}

void WinUI::PanelCommand(void* ctx, int id)
{
	WinUI* ui = (WinUI*) ctx;
	SendMessage(ui->hwnd, WM_COMMAND, id, 0);
}

// ---------------------------------------------------------------------------
//	m88-custom: Extra -> Game info. The disk in each drive is hashed once, when it goes in (its file or its
//	place in the file changed): the CRC32 of its own bytes, its slice of the image file as the file is
//	then. The window looks it up in the game database
//
// The hashes of disk index of an image file's data. The D88's disks one after another, each header giving its
// size; not a D88 (FDX, a raw image): the whole file
static bool HashDisk(const uint8* p, size_t n, int index, GameDB::Key* k)
{
	size_t pos = 0;
	for (int i = 0; pos + 0x2b0 <= n; i++)
	{
		uint32 size = p[pos + 0x1c] | (p[pos + 0x1d] << 8) | (p[pos + 0x1e] << 16) | (uint32(p[pos + 0x1f]) << 24);
		if (size < 0x2b0 || size > n - pos)
			break;
		if (i == index)
		{
			k->crc32 = uint32(crc32(crc32(0, 0, 0), p + pos, uInt(size)));
			k->size = size;
			k->sha1 = GameDB::Sha1(p + pos, size);
			k->content = GameDB::ContentHash(p + pos, size);
			return true;
		}
		pos += size;
	}
	if (pos || index || !n)
		return false;
	k->crc32 = uint32(crc32(crc32(0, 0, 0), p, uInt(n)));
	k->size = uint32(n);
	k->sha1 = GameDB::Sha1(p, n);
	k->content.clear();
	return true;
}

GameDB::Key WinUI::GameInfoKey(const GameInfoDisk& h)
{
	GameDB::Key k;
	k.crc32 = h.crc32, k.size = h.size, k.sha1 = h.sha1, k.content = h.content;
	k.ocrc32 = h.ocrc32, k.osize = h.osize, k.osha1 = h.osha1, k.ocontent = h.ocontent;
	k.index = h.index, k.ndisks = h.ndisks, k.d88name = h.d88name, k.file = h.file;
	return k;
}

// A disk that was written comes out of drive d (data: its image file now). When Game info knew it as it went
// in, what it has become is noted (GameDB::Remember), so it's known next time. With more than half of its
// tracks written it's not that disk any more: formatted, or another copied over it
void WinUI::DiskSavedNotify(void* ctx, int d, int index, const std::string& data, int written, int tracks)
{
	WinUI* ui = (WinUI*) ctx;
	GameInfoDisk h = ui->gameinfodisk[d];
	ui->gameinfodisk[d].file[0] = 0;		// its hashes are the old ones: read again when it comes back
	if (!h.file[0] || !h.hashed || h.index != index || written * 2 > tracks)
		return;
	GameDB::Key now;
	if (!HashDisk((const uint8*) data.data(), data.size(), index, &now))
		return;
	const uint8* name = _mbsrchr((const uint8*) h.file, '\\');
	now.file = name ? (const char*) name + 1 : h.file;
	if (GameDB::Remember(GameInfoKey(h), now) == GameDB::n_failed)
		statusdisplay.Show(80, 5000, "gamedb-saved.json can't be written: Game info won't know this disk next time");
}

void WinUI::GameInfoHash(int d)
{
	GameInfoDisk& h = gameinfodisk[d];
	h.hashed = false, h.crc32 = h.size = 0, h.sha1[0] = h.content[0] = 0;
	h.ocrc32 = h.osize = 0, h.osha1[0] = h.ocontent[0] = 0;
	h.ndisks = diskmgr->GetNumDisks(d);
	const char* title = diskmgr->GetImageTitle(d, h.index);
	lstrcpyn(h.d88name, title ? title : "", sizeof(h.d88name));
	std::string data;
	if (!diskmgr->ReadImageFile(d, &data) || data.empty())
		return;
	GameDB::Key k;
	if (!HashDisk((const uint8*) data.data(), data.size(), h.index, &k))
		return;
	h.crc32 = k.crc32, h.size = k.size;
	lstrcpyn(h.sha1, k.sha1.c_str(), sizeof(h.sha1));
	lstrcpyn(h.content, k.content.c_str(), sizeof(h.content));
	h.hashed = true;
	// an unknown disk from a zip or 7z whose working copy has changed: as it is in the archive
	std::vector<uint8> original;
	GameDB::Key o;
	if (diskinfo[d].source[0] && !GameDB::Known(k) && ZipDisk::Original(h.file, data, original) && !original.empty()
		&& HashDisk(&original[0], original.size(), h.index, &o))
	{
		h.ocrc32 = o.crc32, h.osize = o.size;
		lstrcpyn(h.osha1, o.sha1.c_str(), sizeof(h.osha1));
		lstrcpyn(h.ocontent, o.content.c_str(), sizeof(h.ocontent));
	}
}

// the disk in drive d, hashed when another has gone in (at mount time, and checked again by the window)
void WinUI::GameInfoUpdate(int d)
{
	GameInfoDisk& h = gameinfodisk[d];
	const DiskInfo& di = diskinfo[d];
	int index = diskmgr && di.filename[0] ? diskmgr->GetCurrentDisk(d) : -1;
	if (index < 0)
	{
		h.file[0] = 0;
		return;
	}
	if (strcmp(h.file, di.filename) || h.index != index)
	{
		lstrcpyn(h.file, di.filename, MAX_PATH);
		h.index = index;
		GameInfoHash(d);
	}
}

// the open tape, hashed when another is opened or it was written (TapeManager::GetSerial): CRC32 and
// SHA-1 of the file, and its content hash, the bytes it holds (a .cmt is them; a T88's DATA tags hold them)
void WinUI::GameInfoUpdateTape()
{
	GameInfoDisk& h = gameinfotape;
	if (!tapemgr || !tapefile[0] || !tapemgr->IsOpen())
	{
		h.file[0] = 0;
		return;
	}
	uint serial = tapemgr->GetSerial();
	if (!strcmp(h.file, tapefile) && serial == gameinfotapeserial)
		return;
	lstrcpyn(h.file, tapefile, MAX_PATH);
	gameinfotapeserial = serial;
	h.hashed = false, h.crc32 = h.size = 0, h.sha1[0] = h.content[0] = 0, h.d88name[0] = 0;
	h.index = 0, h.ndisks = 1;
	std::string data;
	HANDLE f = CreateFile(tapefile, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
	if (f == INVALID_HANDLE_VALUE)
		return;
	DWORD hi = 0, size = GetFileSize(f, &hi), got = 0;
	if (!hi && size && size <= 64 * 1024 * 1024)
	{
		data.resize(size);
		if (!ReadFile(f, &data[0], size, &got, 0) || got != size)
			data.clear();
	}
	CloseHandle(f);
	if (data.empty())
		return;
	const uint8* p = (const uint8*) data.data();
	const char* ext = strrchr(tapefile, '.');
	h.crc32 = uint32(crc32(crc32(0, 0, 0), p, uInt(data.size())));
	h.size = uint32(data.size());
	lstrcpyn(h.sha1, GameDB::Sha1(p, data.size()).c_str(), sizeof(h.sha1));
	lstrcpyn(h.content, GameDB::TapeContentHash(p, data.size(), ext && !_stricmp(ext, ".cmt")).c_str(), sizeof(h.content));
	h.hashed = true;
}

// Disk -> Game settings on load. At a reset (and at startup) with a disk in drive 1 that wasn't there
// at the last reset, the BASIC mode and clock gamedb.json gives for it are set, once: a reset with the
// same disk keeps what was chosen since, and a disk changed without a reset (a game asking for its next
// disk) changes nothing. Game info's Restore my settings puts back what was there; so does loading a
// disk the database doesn't know, unless the settings were changed by hand in between. Not with the
// window's samples on: they are made up
void WinUI::GameInfoAutoApply()
{
	// the disk in drive 1; with none, the tape (a tape game boots from BASIC)
	GameInfoUpdate(0);
	GameInfoUpdateTape();
	const GameInfoDisk& h = gameinfodisk[0].file[0] ? gameinfodisk[0] : gameinfotape;
	char key[sizeof(gameinfoloaded)];
	if (h.file[0])
		_snprintf_s(key, sizeof(key), _TRUNCATE, "%s|%d|%08x|%s", h.file, h.index, h.crc32, &h == &gameinfotape ? "tape" : "disk");
	else
		key[0] = 0;
	if (!strcmp(key, gameinfoloaded))
		return;
	strcpy_s(gameinfoloaded, sizeof(gameinfoloaded), key);
	if (n80active)
	{
		// m88-custom: a reset or a disk after a memory image: N mode and 4 MHz were only for it
		n80active = false, n80file[0] = 0;
		if (gameinfosaved && gameinfoauto && config.basicmode == gameinfoautomode && config.clock == gameinfoautoclock)
		{
			GameInfoRestoreROMs();
			config.basicmode = PC8801::Config::BASICMode(gameinfomode);
			config.clock = gameinfoclock;
			gameinfosaved = gameinfoauto = false;
			statusdisplay.Show(80, 4000, "Back to your settings (the memory image used N mode, 4 MHz)");
		}
	}
	if (!config.gameautoapply || GameDB::GetMock() != GameDB::mock_off || !h.file[0])
		return;

	GameDB::Record r;
	GameDB::Match m = GameDB::m_none;
	if (h.hashed)
	{
		m = GameDB::Lookup(GameInfoKey(h), false, &r);
	}
	if (m == GameDB::m_none)
	{
		if (gameinfosaved && gameinfoauto && config.basicmode == gameinfoautomode && config.clock == gameinfoautoclock)
		{
			GameInfoRestoreROMs();
			config.basicmode = PC8801::Config::BASICMode(gameinfomode);
			config.clock = gameinfoclock;
			gameinfosaved = gameinfoauto = false;
			statusdisplay.Show(80, 4000, "Game settings: back to yours (the disk is not in gamedb.json)");
		}
		return;
	}
	bool modeok = r.modes == 0 || (r.modes & GameDB::ModeBit(config.basicmode)) != 0;
	bool clockok = r.clock == 0 || r.clock == config.clock;
	int nmode = modeok ? config.basicmode : r.basicmode, nclock = clockok ? config.clock : r.clock;
	if (modeok && clockok && GameInfoSwapTarget(nmode, nclock) == Machine::custom)
		return;
	if (!modeok && !r.clock && Is8001Mode(nmode))
		nclock = 40;			// (as SelectBASICMode)
	if ((GameDB::ModeBit(nmode) & GameDB::mode_pc8001) && !(GameInfoROMs8001() & GameDB::ModeBit(nmode)))
	{
		bool sr = GameDB::ModeBit(nmode) == GameDB::mode_n80sr;
		statusdisplay.Show(80, 5000, "This game needs %s mode: put %s in the bios folder", sr ? "N80SR" : "N80", sr ? "N80_3.rom" : "N80_2.rom");
		return;
	}
	if (!gameinfosaved)
		gameinfosaved = true, gameinfomode = config.basicmode, gameinfoclock = config.clock;
	config.basicmode = PC8801::Config::BASICMode(nmode);
	config.clock = nclock;
	bool swapped = GameInfoFitROMs(nmode, nclock);
	gameinfoauto = true, gameinfoautomode = config.basicmode, gameinfoautoclock = config.clock;
	int b = GameDB::ModeBit(config.basicmode);
	const char* mode = b == GameDB::mode_v2 ? "V2" : b == GameDB::mode_v1h ? "V1H" : b == GameDB::mode_v1s ? "V1S" :
		b == GameDB::mode_n80sr ? "N80SR" : b == GameDB::mode_n80 ? "N80" : "N";
	statusdisplay.Show(80, 5000, "Game settings from gamedb.json: %s, %d MHz%s%s (Extra -> Game info to restore yours)", mode, config.clock / 10,
		swapped ? ", ROMs of the " : "", swapped ? Machine::Get(machine).name : "");
}

void WinUI::GameInfoSource(void* ctx, PC8801::GameInfo::State* s)
{
	WinUI* ui = (WinUI*) ctx;
	for (int d = 0; d < 2; d++)
	{
		PC8801::GameInfo::Drive& dv = s->drive[d];
		const DiskInfo& di = ui->diskinfo[d];
		GameInfoDisk& h = ui->gameinfodisk[d];
		ui->GameInfoUpdate(d);
		if (!h.file[0])
			continue;
		int index = h.index;
		const char* name = (const char*) _mbsrchr((const uint8*) di.filename, '\\');
		const char* src = (const char*) _mbsrchr((const uint8*) di.source, '\\');
		dv.present = 1;
		dv.hashed = h.hashed;
		lstrcpyn(dv.file, name ? name + 1 : di.filename, MAX_PATH);
		lstrcpyn(dv.source, src ? src + 1 : di.source, MAX_PATH);
		lstrcpyn(dv.d88name, h.d88name, sizeof(dv.d88name));
		dv.index = index;
		dv.ndisks = h.ndisks;
		dv.crc32 = h.crc32;
		dv.size = h.size;
		dv.ocrc32 = h.ocrc32, dv.osize = h.osize;
		lstrcpyn(dv.osha1, h.osha1, sizeof(dv.osha1));
		lstrcpyn(dv.ocontent, h.ocontent, sizeof(dv.ocontent));
		lstrcpyn(dv.sha1, h.sha1, sizeof(dv.sha1));
		lstrcpyn(dv.content, h.content, sizeof(dv.content));
	}
	ui->GameInfoUpdateTape();
	const GameInfoDisk& t = ui->gameinfotape;
	if (t.file[0])
	{
		PC8801::GameInfo::Drive& dv = s->tape;
		const char* name = (const char*) _mbsrchr((const uint8*) t.file, '\\');
		std::string src = ZipDisk::FolderOf(t.file).empty() ? std::string() : ZipDisk::SourceOf(ZipDisk::FolderOf(t.file));
		const char* srcname = (const char*) _mbsrchr((const uint8*) src.c_str(), '\\');
		dv.present = 1;
		dv.hashed = t.hashed;
		lstrcpyn(dv.file, name ? name + 1 : t.file, MAX_PATH);
		lstrcpyn(dv.source, srcname ? srcname + 1 : src.c_str(), MAX_PATH);
		dv.index = 0, dv.ndisks = 1;
		dv.crc32 = t.crc32, dv.size = t.size;
		lstrcpyn(dv.sha1, t.sha1, sizeof(dv.sha1));
		lstrcpyn(dv.content, t.content, sizeof(dv.content));
	}
	s->basicmode = ui->config.basicmode;
	s->clock = ui->config.clock;
	s->canrestore = ui->gameinfosaved || ui->gameinfoswapfrom != gameinfonone;
	const char* romsname;
	s->romsmodes = ui->GameInfoROMModes(&romsname) & 15;		// N, V1S, V1H, V2: the same bits as GameDB's
	s->roms8001 = ui->GameInfoROMs8001();
	MultiByteToWideChar(CP_ACP, 0, romsname, -1, s->romsname, 40);
	if (s->romsmodes == Machine::preSR)
		s->romsswap = (ui->GameInfoSwapModel(40) != Machine::custom ? 1 : 0) | (ui->GameInfoSwapModel(80) != Machine::custom ? 2 : 0);
}

// Apply: the BASIC mode and clock the database gives, keeping what they were for Restore my settings;
// either resets, as the menu's mode and clock commands do
void WinUI::GameInfoAction(void* ctx, int action, int basicmode, int clock)
{
	WinUI* ui = (WinUI*) ctx;
	if (action == PC8801::GameInfo::a_apply)
	{
		if (!ui->gameinfosaved)
			ui->gameinfosaved = true, ui->gameinfomode = ui->config.basicmode, ui->gameinfoclock = ui->config.clock;
		ui->gameinfoauto = false;
		if (!clock && Is8001Mode(basicmode) && !Is8001Mode(ui->config.basicmode))
			clock = 40;			// (as SelectBASICMode)
		ui->config.basicmode = Config::BASICMode(basicmode);
		if (clock)
			ui->config.clock = clock;
		ui->GameInfoFitROMs(ui->config.basicmode, ui->config.clock);
		ui->gameinfoautomode = ui->config.basicmode, ui->gameinfoautoclock = ui->config.clock;
	}
	else if (action == PC8801::GameInfo::a_restore && (ui->gameinfosaved || ui->gameinfoswapfrom != gameinfonone))
	{
		ui->GameInfoRestoreROMs();
		if (ui->gameinfosaved)
		{
			ui->config.basicmode = Config::BASICMode(ui->gameinfomode);
			ui->config.clock = ui->gameinfoclock;
		}
		ui->gameinfosaved = false, ui->gameinfoauto = false;
	}
	else
		return;
	ui->Reset();
}
