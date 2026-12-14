// ---------------------------------------------------------------------------
//  M88 - PC-8801 emulator
//	Copyright (C) cisc 1998, 1999.
// ---------------------------------------------------------------------------
//	$Id: main.cpp,v 1.9 2001/02/21 11:58:55 cisc Exp $

#include "headers.h"
#include "ui.h"
#include "file.h"
#include "dpi.h"
#include "addonload.h"
#include "addons.h"
#include "boottest.h"		// m88-custom

// ---------------------------------------------------------------------------

char m88dir[MAX_PATH];
char m88ini[MAX_PATH];

// ---------------------------------------------------------------------------
//	InitPathInfo
//
static void InitPathInfo()
{
	char buf[MAX_PATH];
	char drive[_MAX_DRIVE];
	char dir[_MAX_DIR];
	char fname[_MAX_FNAME];
	char ext[_MAX_EXT];

	GetModuleFileName(0, buf, MAX_PATH);
	_splitpath(buf, drive, dir, fname, ext); 
	sprintf(m88ini, "%s%s%s.ini", drive, dir, fname);
	sprintf(m88dir, "%s%s", drive, dir);
}

// ---------------------------------------------------------------------------
//	m88-custom: DEP (Data Execution Prevention). M88.exe is linked without /NXCOMPAT, so that DEP can be
//	left off for old add-on modules that run code they build in data memory (PcgSound.m88 crashes when
//	its HAL page opens). It's turned on here unless such an add-on is switched on (Addons::NeedDEPOff).
//	A process can't turn it off again, so it's decided here, before the add-ons are loaded.
//
static void EnableDEP()
{
	char names[256];
	if (Addons::NeedDEPOff(Addons::Running(), names, sizeof(names)))
		return;
	typedef BOOL (WINAPI* SetDEP)(DWORD);
	SetDEP setdep = (SetDEP) GetProcAddress(GetModuleHandle("kernel32.dll"), "SetProcessDEPPolicy");
	if (setdep)
		setdep(1);		// PROCESS_DEP_ENABLE
}

// ---------------------------------------------------------------------------
//	WinMain
//
int WINAPI WinMain(HINSTANCE hinst, HINSTANCE, LPSTR cmdline, int nwinmode)
{
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);

	if (FAILED(CoInitialize(NULL)))
		return -1;

	InitPathInfo();
	// m88-custom: M88.exe started by Find BIOS Files to boot-test a set of ROMs (boottest.h): no window, no INI
	if (BootTest::IsCommand(cmdline))
	{
		int code = BootTest::Run();
		CoUninitialize();
		return code;
	}
	Addons::Init(m88dir, m88ini);		// m88-custom
	EnableDEP();
	Dpi::Init();				// –{‘Ì‚Ì‘‹‚ð DPI ‘Î‰ž‚É‚·‚é (‘‹‚ðì‚é‘O‚É)
	InitCommonControls();
		
	int r = -1;

	WinUI* ui = new WinUI(hinst);
	if (ui && ui->InitWindow(nwinmode))
	{
		r = ui->Main(cmdline);
	}
	delete ui;

	CoUninitialize();
	return r;
}

