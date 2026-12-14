// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator.
//	Copyright (C) cisc 1998, 2001.
// ---------------------------------------------------------------------------
//	$Id: wincore.cpp,v 1.42 2003/05/15 13:15:35 cisc Exp $

#include "headers.h"
#include "wincore.h"
#include "addonload.h"
#include "addons.h"
#include "pc88/fmdll.h"
#include "WinKeyIF.h"
#include "misc.h"
#include "pc88/config.h"
#include "status.h"
#include "device.h"
#include "version.h"
#include "file.h"
#include "pc88/diskmgr.h"
#include "pc88/tapemgr.h"
#include "pc88/opnif.h"
#include "pc88/beep.h"
#include "extdev.h"
#include "if/ifpc88.h"
#include "if/ifguid.h"
#include "pc88/pd8257.h"
#include "pc88/joypad.h"
#include "pc88/mouse.h"
#include "module.h"
#include "ui.h"
#include "zlib/zlib.h"

#define LOGNAME "wincore"
#include "diag.h"

using namespace PC8801;

//					 0123456789abcdef
#define SNAPSHOT_ID	"M88 SnapshotData"

// ---------------------------------------------------------------------------
//	構築/消滅
//
WinCore::WinCore()
: paused(false), guihold(false), poweroff(false)
{
}

WinCore::~WinCore()
{
	PC88::DeInit();
	Cleanup();
}

// ---------------------------------------------------------------------------
//	初期化
//
bool WinCore::Init
(WinUI* _ui, HWND hwnd, Draw* draw, DiskManager* disk, WinKeyIF* keyb, 
 IConfigPropBase* cp, TapeManager* tape)
{
	ui = _ui;
	cfgprop = cp;

	// m88-custom: external FM DLL (INI FMGenDll, as in M88 kai), loaded before the OPN units
	// are made. A name without a folder is looked for next to M88.exe only.
	{
		extern char m88ini[MAX_PATH];
		extern char m88dir[MAX_PATH];
		char name[MAX_PATH], path[MAX_PATH];
		GetPrivateProfileString("M88p2 for Windows", "FMGenDll", "", name, MAX_PATH, m88ini);
		if (name[0])
		{
			if (strchr(name, '\\') || strchr(name, '/') || strchr(name, ':'))
				strncpy_s(path, MAX_PATH, name, _TRUNCATE);
			else
				_snprintf_s(path, MAX_PATH, _TRUNCATE, "%s%s", m88dir, name);
			PC8801::FMDLL::Load(path);
		}
	}

	if (!PC88::Init(draw, disk, tape))
		return false;

	if (!sound.Init(this, hwnd, 0, 0))
		return false;

	// m88-custom: the pad is set up by ApplyConfig, which has the Joystick and XInput settings
	mouseui.Init(ui);		// m88-custom

	if (!ConnectDevices(keyb))
		return false;

	if (!ConnectExternalDevices())
		return false;

	seq.SetClock(40);	// 4MHz
	seq.SetSpeed(100);	// 100%

	if (!seq.Init(this))
		return false;
	seq.SetDebugBreakNotify(hwnd);
	
	return true;
}

// ---------------------------------------------------------------------------
//	後始末
//
ICDImage* WinCore::GetCDImage()
{
	for (ExtendModules::iterator i = extmodules.begin(); i != extmodules.end(); ++i)
		if (ICDImage* cd = (ICDImage*) (*i)->QueryIF(M88IID_CDImage))
			return cd;
	return 0;
}

bool WinCore::Cleanup()
{
	seq.Cleanup();
	if (mouse)
		mouse->Connect(0);		// m88-custom: let go of mouseui before it's destroyed
	mouseui.Enable(false);
	
	for (ExtendModules::iterator i = extmodules.begin(); i != extmodules.end(); ++i)
		delete *i;
	extmodules.clear();

	for (ExternalDevices::iterator j = extdevices.begin(); j != extdevices.end(); ++j)
		delete *j;
	extdevices.clear();

	return true;
}

// ---------------------------------------------------------------------------
//	リセット
//
void WinCore::Reset()
{
	LockObj lock(this);
	// リセットで PC/SP が別物になるので、一時的なステップの条件とブレークの状態は捨てる
	// (ブレークポイントは残す)
	GetDebugger()->CancelStep();
	GetDebugger()->ClearBreak();
	PC88::Reset();
}

void WinCore::PowerCycle(bool reloadroms)
{
	LockObj lock(this);
	GetDebugger()->CancelStep();
	GetDebugger()->ClearBreak();
	if (reloadroms)
		PC88::ReloadROMs();

	PC88::PowerOnMemory();
	PC88::Reset();
}

// ---------------------------------------------------------------------------
//	デバッガ: 一時停止/再開 (M88am から)
//
void WinCore::Pause(bool pause)
{
	// ブレークした直後は paused == false のまま止まっているので、その状態からの再開は取りこぼさない
	if (paused == pause && !(!pause && GetDebugger()->IsBroken()))
		return;
	paused = pause;

	// 止めるとき・再開するときとも、進行中のステップの条件は捨てる
	GetDebugger()->CancelStep();
	if (!pause && GetDebugger()->IsBroken())
	{
		// ブレークポイントの番地に乗ったまま再開すると、すぐに同じブレークポイントで止まるので、
		// 先に 1 命令だけ進める (ExecOne がブレークの解除もする)
		seq.ExecOne();
	}

	seq.Activate(!pause && !poweroff);		// m88-custom: not while the power is off
	sound.Mute(pause || poweroff);
}

// ---------------------------------------------------------------------------
//	m88-custom: Control -> Power OFF (off), and back on (the UI resets the machine then)
//
void WinCore::PowerOff(bool off)
{
	if (poweroff == off)
		return;
	poweroff = off;
	bool run = !off && !paused && !guihold;
	seq.Activate(run);
	sound.Mute(!run);
}

// ---------------------------------------------------------------------------
//	m88-custom: stop while a menu or dialog is open (MenuPause, M88 kai ENHANCED bit 11).
//	Not counted: the UI's GUI flag is on or off, and so is this. While the debugger has paused
//	the machine, its Pause decides, so this changes nothing then
//
void WinCore::HoldForGUI(bool hold)
{
	if (guihold == hold)
		return;
	guihold = hold;
	if (paused || poweroff)
		return;
	seq.Activate(!hold);
	sound.Mute(hold);
}

// ---------------------------------------------------------------------------
//	ステップのために少しだけ実行を再開する (条件に当たると Sequencer::CheckDebugBreak がまた止める)
//
void WinCore::ResumeForStep()
{
	// ブレーク中は PC88::Execute が CPU を進めないので、前のブレークを先に解く
	GetDebugger()->ClearBreak();
	// 対象でない CPU がブレークポイントの番地に居座っていると、再開した瞬間に踏み直してステップごと
	// 取り消されるので、1 回だけ見逃す
	if (poweroff)		// m88-custom: nothing to step while the power is off
	{
		GetDebugger()->CancelStep();
		return;
	}
	GetDebugger()->ArmResumeSkip();
	paused = false;
	seq.Activate(true);
	sound.Mute(false);
}

void WinCore::StepIn(PC8801::Debugger::CpuTarget cpu)
{
	if (!IsStopped())
		return;
	GetDebugger()->RequestStepIn(cpu);
	ResumeForStep();
}

void WinCore::StepOver(PC8801::Debugger::CpuTarget cpu)
{
	if (!IsStopped())
		return;
	PC88::Z80* z = (cpu == PC8801::Debugger::cpu_main) ? GetCPU1() : GetCPU2();
	uint pc = z->GetPC();
	uint retaddr;
	if (GetDebugger()->IsStepOverInstruction(cpu, pc, &retaddr))
		GetDebugger()->RequestStepOver(cpu, retaddr, z->GetReg().r.w.sp & 0xffff);
	else
		GetDebugger()->RequestStepIn(cpu);
	ResumeForStep();
}

bool WinCore::StepOut(PC8801::Debugger::CpuTarget cpu)
{
	if (!IsStopped())
		return false;
	PC88::Z80* z = (cpu == PC8801::Debugger::cpu_main) ? GetCPU1() : GetCPU2();
	uint sp = z->GetReg().r.w.sp & 0xffff;
	IMemoryAccess* mem = (cpu == PC8801::Debugger::cpu_main) ? GetMemoryAccess1() : GetMemoryAccess2();
	uint retaddr = (mem->Read8(sp) | (mem->Read8((sp + 1) & 0xffff) << 8)) & 0xffff;
	if (!GetDebugger()->LooksLikeReturnAddress(cpu, retaddr))
		return false;
	GetDebugger()->RequestStepOver(cpu, retaddr, (sp + 2) & 0xffff);
	ResumeForStep();
	return true;
}

// その番地に着くまで動かす (M88gn。API の /run-to)。Step Over と同じ仕組み (着いたら brk_step で止まる)。
// SP の条件は付けない (どの深さでも、その番地に着いたら止める)。動いている間でも使える
void WinCore::RunTo(PC8801::Debugger::CpuTarget cpu, uint addr)
{
	{
		LockObj lock(this);
		GetDebugger()->RequestStepOver(cpu, addr & 0xffff, 0);
	}
	if (IsStopped())
		ResumeForStep();
}

// ---------------------------------------------------------------------------
//	設定を反映する
//
void WinCore::ApplyConfig(PC8801::Config* cfg)
{
	config = *cfg;

	int c = cfg->clock;
	if (cfg->flags & PC8801::Config::fullspeed)
		c = 0;
	if (cfg->flags & PC8801::Config::cpuburst)
		c = -c;
	seq.SetClock(c);
	seq.SetSpeed(cfg->speed / 10);
	seq.SetRefreshTiming(cfg->refreshtiming);
	seq.SetSleep(!!cfg->burstsleep, !!cfg->fullspeedsleep);	// m88-custom

	padif.Init(cfg->joystick, cfg->xinput);		// m88-custom: runs again only when they change
	if (joypad)
		joypad->Connect(&padif);
	if (mouse)
		mouse->Connect(&mouseui);		// m88-custom
	mouseui.SetScale(cfg->mousescale);

	PC88::ApplyConfig(cfg);
	sound.ApplyConfig(cfg);
	if (ICDImage* cd = GetCDImage())
		cd->SetVolume(cfg->volcd);		// m88-custom: CD audio (cdif.m88)
	draw->SetFlipMode(false);
}


// ---------------------------------------------------------------------------
//	Windows 用のデバイスを接続
//
bool WinCore::ConnectDevices(WinKeyIF* keyb)
{
	static const IOBus::Connector c_keyb[] = 
	{
		{ PC88::pres, IOBus::portout, WinKeyIF::reset },
		{ PC88::vrtc, IOBus::portout, WinKeyIF::vsync },
		{ 0x00, IOBus::portin, WinKeyIF::in },
		{ 0x01, IOBus::portin, WinKeyIF::in },
		{ 0x02, IOBus::portin, WinKeyIF::in },
		{ 0x03, IOBus::portin, WinKeyIF::in },
		{ 0x04, IOBus::portin, WinKeyIF::in },
		{ 0x05, IOBus::portin, WinKeyIF::in },
		{ 0x06, IOBus::portin, WinKeyIF::in },
		{ 0x07, IOBus::portin, WinKeyIF::in },
		{ 0x08, IOBus::portin, WinKeyIF::in },
		{ 0x09, IOBus::portin, WinKeyIF::in },
		{ 0x0a, IOBus::portin, WinKeyIF::in },
		{ 0x0b, IOBus::portin, WinKeyIF::in },
		{ 0x0c, IOBus::portin, WinKeyIF::in },
		{ 0x0d, IOBus::portin, WinKeyIF::in },
		{ 0x0e, IOBus::portin, WinKeyIF::in },
		{ 0x0f, IOBus::portin, WinKeyIF::in },
		{ 0, 0, 0 }
	};
	if (!bus1.Connect(keyb, c_keyb)) return false;

	if (FAILED(GetOPN1()->Connect(&sound))) return false;
	if (FAILED(GetOPN2()->Connect(&sound))) return false;
	if (FAILED(GetBEEP()->Connect(&sound))) return false;
	if (FAILED(GetTapeManager()->Connect(&sound))) return false;
	sound.SetNoMaster(GetTapeManager());		// テープの音は全体の音量 (Master) の外
	{
		// m88-custom: headup/headdown/seek.wav from the "fddsound" folder next to M88.exe when it
		// holds any of them, otherwise from next to M88.exe as before
		extern char m88dir[MAX_PATH];
		char dir[MAX_PATH];
		_snprintf_s(dir, MAX_PATH, _TRUNCATE, "%sfddsound\\", m88dir);
		static const char* const names[] = { "headup.wav", "headdown.wav", "seek.wav" };
		bool found = false;
		for (int i = 0; i < 3 && !found; i++)
		{
			char path[MAX_PATH];
			_snprintf_s(path, MAX_PATH, _TRUNCATE, "%s%s", dir, names[i]);
			found = GetFileAttributes(path) != INVALID_FILE_ATTRIBUTES;
		}
		LoadFDDWaves(found ? dir : m88dir);
	}
	if (FAILED(GetFDDSound()->Connect(&sound))) return false;
	sound.SetNoMaster(GetFDDSound());			// ディスクの音は全体の音量 (Master) の外

	return true;
}

// ---------------------------------------------------------------------------
//	スナップショット保存
//
bool WinCore::SaveShapshot(const char* filename)
{
	LockObj lock(this);

	bool docomp = !!(config.flag2 & Config::compresssnapshot);

	uint size = devlist.GetStatusSize();
	uint8* buf = new uint8[docomp ? size * 129 / 64 + 20 : size];
	if (!buf)
		return false;
	memset(buf, 0, size);

	if (devlist.SaveStatus(buf))
	{
		ulong esize = size * 129 / 64 + 20-4;
		if (docomp)
		{
			if (Z_OK != compress(buf+size+4, &esize, buf, size))
			{
				delete[] buf;
				return false;
			}
			*(int32*) (buf+size) = -(long)esize;
			esize += 4;
		}

		SnapshotHeader ssh;
		memcpy(ssh.id, SNAPSHOT_ID, 16);

		ssh.major = ssmajor;
		ssh.minor = ssminor;
		ssh.datasize = size;
		ssh.basicmode = config.basicmode;
		ssh.clock = int16(config.clock);
		ssh.erambanks = uint16(config.erambanks);
		ssh.cpumode = int16(config.cpumode);
		ssh.mainsubratio = int16(config.mainsubratio);
		ssh.flags = config.flags | (esize < size ? 0x80000000 : 0);
		ssh.flag2 = config.flag2;
		for (uint i=0; i<2; i++)
			ssh.disk[i] = (int8) diskmgr->GetCurrentDisk(i);

		FileIO file;
		if (file.Open(filename, FileIO::create))
		{
			file.Write(&ssh, sizeof(ssh));
			if (esize < size)
				file.Write(buf+size, esize);
			else
				file.Write(buf, size);
		}
	}
	delete[] buf;
	return true;
}

// ---------------------------------------------------------------------------
//	スナップショット復元
//
bool WinCore::LoadShapshot(const char* filename, const char* diskname)
{
	LockObj lock(this);

	FileIO file;
	if (!file.Open(filename, FileIO::readonly))
		return false;

	SnapshotHeader ssh;
	if (file.Read(&ssh, sizeof(ssh)) != sizeof(ssh))
		return false;
	if (memcmp(ssh.id, SNAPSHOT_ID, 16))
		return false;
	if (ssh.major != ssmajor || ssh.minor > ssminor)
		return false;

	// applyconfig
	const uint fl1a = Config::subcpucontrol | Config::fullspeed 
					| Config::enableopna	| Config::enablepcg
					| Config::fv15k 		| Config::cpuburst 
					| Config::cpuclockmode	| Config::digitalpalette
					| Config::opnona8		| Config::opnaona8
					| Config::enablewait;
	const uint fl2a = Config::disableopn44;

	config.flags = (config.flags & ~fl1a) | (ssh.flags & fl1a);
	config.flag2 = (config.flag2 & ~fl2a) | (ssh.flag2 & fl2a);
	config.basicmode = ssh.basicmode;
	config.clock = ssh.clock;
	config.erambanks = ssh.erambanks;
	config.cpumode = ssh.cpumode;
	config.mainsubratio = ssh.mainsubratio;
	ApplyConfig(&config);

	// Reset
	// スナップショットで PC/SP が別物になるので、一時的なステップの条件とブレークの状態は捨てる
	GetDebugger()->CancelStep();
	GetDebugger()->ClearBreak();
	PC88::Reset();

	// 読み込み

	uint8* buf = new uint8[ssh.datasize];
	bool r = false;

	if (buf)
	{
		bool read = false;
		if (ssh.flags & 0x80000000)
		{
			int32 csize;
			
			file.Read(&csize, 4);
			if (csize < 0)
			{
				csize = -csize;
				uint8* cbuf = new uint8[csize];
				
				if (cbuf)
				{
					ulong bufsize = ssh.datasize;
					file.Read(cbuf, csize);
					read = uncompress(buf, &bufsize, cbuf, csize) == Z_OK; 

					delete[] cbuf;
				}
			}
		}
		else
			read = file.Read(buf, ssh.datasize) == ssh.datasize;

		if (read)
		{
			r = devlist.LoadStatus(buf);
			if (r && diskname)
			{
				for (uint i=0; i<2; i++)
				{
					diskmgr->Unmount(i);
					diskmgr->Mount(i, diskname, false, ssh.disk[i], false);
				}
			}
			if (!r)
			{
				statusdisplay.Show(70, 3000, "バージョンが異なります");
				PC88::Reset();
			}
		}
		delete[] buf;
	}
	return r;
}

// ---------------------------------------------------------------------------
//	外部もじゅーるのためにインターフェースを提供する
//
void* WinCore::QueryIF(REFIID id)
{
	if (id == M88IID_IOBus1)			return static_cast<IIOBus*>(&bus1);
	if (id == M88IID_IOBus2)			return static_cast<IIOBus*>(&bus2);
	if (id == M88IID_IOAccess1)			return static_cast<IIOAccess*> (&bus1);
	if (id == M88IID_IOAccess2)			return static_cast<IIOAccess*> (&bus2);
	if (id == M88IID_MemoryManager1)	return static_cast<IMemoryManager*> (&mm1);
	if (id == M88IID_MemoryManager2)	return static_cast<IMemoryManager*> (&mm2);
	if (id == M88IID_MemoryAccess1)		return static_cast<IMemoryAccess*> (&mm1);
	if (id == M88IID_MemoryAccess2)		return static_cast<IMemoryAccess*> (&mm2);
	if (id == M88IID_SoundControl)		return static_cast<ISoundControl*> (&sound);
	if (id == M88IID_Scheduler)			return static_cast<IScheduler*> (this);
	if (id == M88IID_Time)				return static_cast<ITime*> (this);
	if (id == M88IID_CPUTime)			return static_cast<ICPUTime*> (this);
	if (id == M88IID_DMA)				return static_cast<IDMAAccess*> (GetDMAC());
	if (id == M88IID_ConfigPropBase)	return cfgprop;
	if (id == M88IID_LockCore)			return static_cast<ILockCore*> (this);
	if (id == M88IID_GetMemoryBank)		return static_cast<IGetMemoryBank*> (GetMem1());
	
	return 0;
}


bool WinCore::ConnectExternalDevices()
{
	// m88-custom: the modules that are switched on (Extra -> Add-ons), next to M88.exe or in addons
	// don't let Windows show an error box for one that doesn't load
	UINT olderrmode = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
	char cwd[MAX_PATH];
	GetCurrentDirectory(MAX_PATH, cwd);
	for (auto& item : Addons::Running())
	{
		std::string path = item.dir + item.file;
		// some read files of their own from the current folder as they start (JS.m88: js.ini)
		SetCurrentDirectory(Addons::StartDir(item).c_str());
		bool loaded = false;
		ExtendModule* em = ExtendModule::Create(path.c_str(), this);
		if (em)
		{
			extmodules.push_back(em);
			loaded = true;
		}
		else
		{
			ExternalDevice* extdevice = new ExternalDevice();
			if (extdevice)
			{
				if (extdevice->Init(path.c_str(), this, &bus1, GetDMAC(), &sound, &mm1))
				{
					devlist.Add(extdevice);
					extdevices.push_back(extdevice);
					loaded = true;
				}
				else
				{
					delete extdevice;
				}
			}
		}

		// a note for Extra -> Add-ons. For one that didn't load, the Windows error of loading it
		// (0: Windows loaded it, but it isn't an M88 add-on or didn't start)
		AddonInfo info;
		strncpy_s(info.name, MAX_PATH, item.file.c_str(), _TRUNCATE);
		strncpy_s(info.path, MAX_PATH, path.c_str(), _TRUNCATE);
		info.loaded = loaded;
		info.error = 0;
		info.standins[0] = 0;
		if (loaded)
		{
			HMODULE h = GetModuleHandle(path.c_str());
			if (h)
				AddonStandIns(h, info.standins, sizeof(info.standins));
		}
		else
		{
			HMODULE h = LoadLibraryEx(path.c_str(), 0, LOAD_WITH_ALTERED_SEARCH_PATH);
			if (h)
				FreeLibrary(h);
			else
				info.error = GetLastError();
		}
		addons.push_back(info);
	}
	SetCurrentDirectory(cwd);
	SetErrorMode(olderrmode);
return true;
}
