// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator.
//	Copyright (C) cisc 1997, 2001.
// ---------------------------------------------------------------------------
//	$Id: wincore.h,v 1.34 2003/05/15 13:15:36 cisc Exp $

#pragma once

// ---------------------------------------------------------------------------

#include "types.h"
#include "critsect.h"
#include "pc88/pc88.h"
#include "pc88/config.h"
#include "winsound.h"
#include "sequence.h"
#include "winjoy.h"
#include "winmouse.h"

namespace PC8801
{
	class WinKeyIF;
	class ExternalDevice;
	class ExtendModule;
}


class WinUI;

// ---------------------------------------------------------------------------

class WinCore : public PC88, public ISystem, public ILockCore
{
public:
	WinCore();
	~WinCore();
	bool Init(WinUI* ui, HWND hwnd, Draw* draw, DiskManager* diskmgr, 
			  PC8801::WinKeyIF* keyb, IConfigPropBase* cpb, TapeManager* tapemgr); 
	bool Cleanup();

	void Reset();
	void PowerCycle(bool reloadroms = false);	// 電源の入れ直し (メモリを起動時の値にしてリセット。M88gn) m88-custom: reloadroms also reads the ROMs again (machine presets)
	void ApplyConfig(PC8801::Config* config);
	int GetBasicMode() { return config.basicmode; }	// M88gn (テープの中身の BASIC の表を選ぶ)
	
	
	bool SaveShapshot(const char* filename);
	bool LoadShapshot(const char* filename, const char* diskname = 0);

	PC8801::WinSound* GetSound() { return &sound; }
	WinMouseUI* GetMouseUI() { return &mouseui; }		// m88-custom: the PC-8801 mouse

	// m88-custom: every *.m88 found next to M88.exe at startup, and whether it loaded (Extra -> Add-ons)
	struct AddonInfo
	{
		char name[MAX_PATH];
		char path[MAX_PATH];
		bool loaded;
		DWORD error;		// when it didn't load: the Windows error of loading it, 0 if it loaded but didn't start
		char standins[128];	// when it loaded with stand-ins for missing DLLs: "MSVCR71.dll -> msvcrt.dll"
	};
	const vector<AddonInfo>& GetAddons() { return addons; }
	// m88-custom: the CD-ROM drive's image (cdif.m88), 0 without it or with a real drive. Ask each time:
	// add-ons can be loaded again. Use it with the core locked
	ICDImage* GetCDImage();

	long GetExecCount() { return seq.GetExecCount(); }
	void Wait(bool dowait) { seq.Activate(!dowait); }
	void ExecOne() { seq.ExecOne(); }
	void* IFCALL QueryIF(REFIID iid);
	void IFCALL Lock() { seq.Lock(); }
	void IFCALL Unlock() { seq.Unlock(); }

	// デバッガの実行の制御 (M88am から)
	void Pause(bool pause);
	// m88-custom: stop while a menu or dialog is open (MenuPause, M88 kai ENHANCED bit 11). The debugger's
	// Pause owns the state while it's on
	void HoldForGUI(bool hold);
	// m88-custom: Control -> Power OFF. The machine stays stopped and silent until it's turned off again
	// (false); the debugger's Pause and HoldForGUI don't start it meanwhile
	void PowerOff(bool off);
	bool IsPoweredOff() const { return poweroff; }
	bool IsPaused() const { return paused; }
	// UI から見た「止まっている」状態。paused は WM_M88_DEBUGBREAK を UI のスレッドが処理して初めて立つので、
	// VM のスレッドですぐに立つデバッガの broken と OR を取る
	bool IsStopped() { return paused || GetDebugger()->IsBroken(); }
	// ステップイン/ステップオーバーの実行中か (戻ってこないステップオーバーの間だけ true)
	bool IsStepping() { return GetDebugger()->IsStepping(); }
	void CancelStep() { GetDebugger()->CancelStep(); }
	// 止めている間だけ。1 命令だけ実行してまた止める
	void StepIn(PC8801::Debugger::CpuTarget cpu);
	// CALL/RST/ブロック転送の命令なら戻り番地まで、それ以外は StepIn と同じ
	void StepOver(PC8801::Debugger::CpuTarget cpu);
	// 呼び出し元に戻ったところで止める。[SP] が戻り番地に見えなければ何もせず false
	bool StepOut(PC8801::Debugger::CpuTarget cpu);
	void RunTo(PC8801::Debugger::CpuTarget cpu, uint addr);	// その番地に着くまで動かす (API。M88gn)

private:
	void ResumeForStep();
public:

private:
//	Snapshot ヘッダー
	enum
	{
		ssmajor = 1, ssminor = 1,
	};

	struct SnapshotHeader
	{
		char id[16];
		uint8 major, minor;

		int8 disk[2];
		int datasize;
		PC8801::Config::BASICMode basicmode;
		int16 clock;
		uint16 erambanks;
		uint16 cpumode;
		uint16 mainsubratio;
		uint flags;
		uint flag2;
	};

	class LockObj
	{
		WinCore* b;
	public:
		LockObj(WinCore* _b) : b(_b) { b->Lock(); }
		~LockObj() { b->Unlock(); }
	};

private:
	bool ConnectDevices(PC8801::WinKeyIF* keyb);
	bool ConnectExternalDevices();

	WinUI* ui;
	IConfigPropBase* cfgprop;

	Sequencer seq;
	WinPadIF padif;
	WinMouseUI mouseui;		// m88-custom
	bool paused;
	bool guihold;				// m88-custom
	bool poweroff;				// m88-custom: Control -> Power OFF

	typedef vector<PC8801::ExtendModule*> ExtendModules;
	ExtendModules extmodules;

	PC8801::WinSound sound;
	PC8801::Config config;

	typedef vector<PC8801::ExternalDevice*> ExternalDevices;
	ExternalDevices extdevices;
	vector<AddonInfo> addons;		// m88-custom

};

