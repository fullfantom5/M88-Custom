// ---------------------------------------------------------------------------
//  M88 - PC-8801 emulator
//	Copyright (C) cisc 1998, 1999.
// ---------------------------------------------------------------------------
//	$Id: 88config.cpp,v 1.28 2003/09/28 14:35:35 cisc Exp $

#include "headers.h"
#include "88config.h"
#include "misc.h"
#include <limits.h>

static const char* AppName = "M88p2 for Windows";
extern char m88ini[MAX_PATH];		// main.cpp

namespace PC8801
{

// ---------------------------------------------------------------------------
//	LoadConfigEntry
//	
// ---------------------------------------------------------------------------
//	GetM88IniPath
//
const char* GetM88IniPath()
{
	return m88ini;
}

static bool LoadConfigEntry
(const char* inifile, const char* entry, int* value, int def, bool applydefault)
{
	// m88-custom: a missing key is INT_MIN, not -1, as in M88 kai, so -1 can be a value
	// (Joystick, XInput, HideCursorDelayTime)
	int n = GetPrivateProfileInt(AppName, entry, INT_MIN, inifile);

	if (n == INT_MIN && applydefault)
		n = def;
	if (n != INT_MIN)
	{
		*value = n;
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------
//	LoadConfigDirectory
//
void LoadConfigDirectory(Config* cfg, const char* inifile, const char* entry, bool readalways)
{
	if (readalways || (cfg->flags & Config::savedirectory))
	{
		char path[MAX_PATH];
		if (GetPrivateProfileString(AppName, entry, ";", path, MAX_PATH, inifile))
		{
			if (path[0] != ';')
				SetCurrentDirectory(path);
		}
	}
}

// ---------------------------------------------------------------------------
//	M88Config::LoadConfig
//
#define VOLUME_BIAS 100

#define LOADVOLUMEENTRY(key, def, vol) \
	if (LoadConfigEntry(inifile, key, &n, def, applydefault)) \
	vol = n - VOLUME_BIAS;

void LoadConfig(Config* cfg, const char* inifile, bool applydefault)
{
	int n;
	cfg->machine = -1;		// m88-custom: Custom until WinUI::InitMachine reads Machine=

	n = Config::subcpucontrol | Config::savedirectory | Config::force480 | Config::enablewait;
	LoadConfigEntry(inifile, "Flags", &cfg->flags, n, applydefault);
	cfg->flags &= ~Config::specialpalette;

	n = Config::genscrnshotname;
	LoadConfigEntry(inifile, "Flag2", &cfg->flag2, n, applydefault);
	cfg->flag2 &= ~(Config::mask0 | Config::mask1 | Config::mask2);
	
	if (LoadConfigEntry(inifile, "CPUClock", &n, 40, applydefault))
		cfg->clock = Limit(n, 1000, 1);

//	if (LoadConfigEntry(inifile, "Speed", &n, 1000, applydefault))
//		cfg->speed = Limit(n, 2000, 500);
	cfg->speed = 1000;

	if (LoadConfigEntry(inifile, "RefreshTiming", &n, 1, applydefault))
		cfg->refreshtiming = Limit(n, 4, 1);

	if (LoadConfigEntry(inifile, "BASICMode", &n, Config::N88V2, applydefault))
	{
		if (   n == Config::N80    || n == Config::N88V1 
			|| n == Config::N88V1H || n == Config::N88V2 
			|| n == Config::N802   || n == Config::N80V2
			|| n == Config::N88V2CD)
			cfg->basicmode = Config::BASICMode(n);
		else
			cfg->basicmode = Config::N88V2;
	}

	if (LoadConfigEntry(inifile, "Sound", &n, 55467, applydefault))
	{
		static const uint16 srate[] = { 0, 11025, 22050, 44100, 44100, 48000, 55467 };
		if (n < 7)
			cfg->sound = srate[n];
		else
			cfg->sound = Limit(n, 55467*2, 8000);
	}

	// m88-custom: the exact clocks behind 4 MHz and 8 MHz, in Hz (M88 kai: CPU4MHz=3993600, CPU8MHz=7987200)
	if (LoadConfigEntry(inifile, "CPU4MHz", &n, 4000000, applydefault))
		cfg->cpu4hz = Limit(n, 200000000, 1000000);
	if (LoadConfigEntry(inifile, "CPU8MHz", &n, 8000000, applydefault))
		cfg->cpu8hz = Limit(n, 200000000, 1000000);

	// m88-custom: how strong the FDD wait is for read-type commands, in percent (M88 kai)
	if (LoadConfigEntry(inifile, "FDDWait", &n, 100, applydefault))
		cfg->fddwaitratio = Limit(n, 1000, 1);
	// m88-custom: drive "not ready" for 500 ms after a disk swap (M88 kai ENHANCED bit 3)
	if (LoadConfigEntry(inifile, "FDCDelay", &n, 1, applydefault))
		cfg->fdcdelay = n ? 1 : 0;
	// m88-custom: give time back to Windows in Burst / full speed, and the detailed clock (M88 kai ENHANCED bits 1, 2, 5)
	if (LoadConfigEntry(inifile, "BurstSleep", &n, 0, applydefault))
		cfg->burstsleep = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "FullSpeedSleep", &n, 0, applydefault))
		cfg->fullspeedsleep = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "ClockDetail", &n, 0, applydefault))
		cfg->clockdetail = n ? 1 : 0;
	// m88-custom: stop while a menu or dialog is open (M88 kai ENHANCED bit 11)
	if (LoadConfigEntry(inifile, "MenuPause", &n, 0, applydefault))
		cfg->menupause = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "DebugMenu", &n, 0, applydefault))	// m88-custom: hidden unless asked for
		cfg->debugmenu = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "DiskSoundType", &n, 0, applydefault))
		cfg->fddsoundtype = n == 1 ? 1 : 0;
	if (LoadConfigEntry(inifile, "Brightness", &n, 100, applydefault))
		cfg->brightness = Limit(n, 100, 0);
	if (LoadConfigEntry(inifile, "InterlaceBrightness", &n, 0, applydefault))
		cfg->interlacebright = Limit(n, 255, 0);
	// m88-custom: convenience settings from M88 kai
	if (LoadConfigEntry(inifile, "F11Type", &n, 0, applydefault))
		cfg->f11type = Limit(n, 4, 0);
	if (LoadConfigEntry(inifile, "F12Type", &n, 0, applydefault))
		cfg->f12type = Limit(n, 6, 0);
	if (LoadConfigEntry(inifile, "AutoReset", &n, 1, applydefault))
		cfg->autoreset = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "Resume", &n, 0, applydefault))
		cfg->resume = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "CheckOverwriteSnapshot", &n, 0, applydefault))
		cfg->checkoverwritess = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "CheckBeforeLoadSnapshot", &n, 0, applydefault))
		cfg->checkloadss = n ? 1 : 0;
	LOADVOLUMEENTRY("VolumeBEEP", VOLUME_BIAS, cfg->volbeep);
	LOADVOLUMEENTRY("VolumeCD", VOLUME_BIAS, cfg->volcd);		// m88-custom
	if (LoadConfigEntry(inifile, "BeepType", &n, 0, applydefault))
		cfg->beeptype = Limit(n, 1, 0);
	if (LoadConfigEntry(inifile, "HideCursorDelayTime", &n, 3000, applydefault))
		cfg->hidecursorms = Limit(n, 60000, -1);
	if (LoadConfigEntry(inifile, "HideCursorWindow", &n, 0, applydefault))
		cfg->hidecursorwin = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "WindowForeground", &n, 0, applydefault))
		cfg->topmost = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "DisableScreenSaver", &n, 0, applydefault))
		cfg->noscreensaver = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "XRollKey", &n, 1, applydefault))
		cfg->xrollkey = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "MaximizeButton", &n, 0, applydefault))
		cfg->maximizefull = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "GameInfoAutoApply", &n, 1, applydefault))		// m88-custom
		cfg->gameautoapply = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "WindowSizeLock", &n, 0, applydefault))		// m88-custom
		cfg->locksize = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "SnapWindows", &n, 1, applydefault))
		cfg->snapwindows = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "SnapFollow", &n, 0, applydefault))
		cfg->snapfollow = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "SnapGap", &n, 4, applydefault))
		cfg->snapgap = Limit(n, 32, 0);
	if (LoadConfigEntry(inifile, "SwapDriveMenu", &n, 0, applydefault))
		cfg->swapdrivemenu = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "Language", &n, 0, applydefault))		// m88-custom
		cfg->language = Limit(n, 2, 0);
	if (LoadConfigEntry(inifile, "TakeFromOtherDrive", &n, 1, applydefault))
		cfg->takedisk = n ? 1 : 0;
	// M88 kai's 0 switches the display resolution, which M88gn doesn't do: 0 and 1 are both the plain fit
	if (LoadConfigEntry(inifile, "FullWindow", &n, 0, applydefault))
		cfg->fullwindow = Limit(n, 3, 0);
	// m88-custom: the joypad device (M88 kai). Values above 16 mean 16, below -1 mean -1
	if (LoadConfigEntry(inifile, "Joystick", &n, 16, applydefault))
		cfg->joystick = Limit(n, 16, -1);
	if (LoadConfigEntry(inifile, "XInput", &n, 16, applydefault))
		cfg->xinput = Limit(n, 16, -1);
	if (LoadConfigEntry(inifile, "ChangeKey", &n, 0, applydefault))
		cfg->changekey = n > 0 ? 1 : 0;
	// m88-custom: Romaji input (M88 kai). RomajiOutputDelayTime is only read, never written, as in M88 kai
	if (LoadConfigEntry(inifile, "Romaji", &n, 0, applydefault))
		cfg->romaji = n > 0 ? 1 : 0;
	if (LoadConfigEntry(inifile, "RomajiOutputDelayTime", &n, 5, applydefault))
		cfg->romajidelay = Limit(n, 10, 1);
	if (LoadConfigEntry(inifile, "APPType", &n, 1, applydefault))
		cfg->apptype = Limit(n, 2, 0);
	// m88-custom: the PC-8801 mouse (M88 kai)
	if (LoadConfigEntry(inifile, "MouseOperationType", &n, 0, applydefault))
		cfg->mouseoptype = Limit(n, 1, 0);
	if (LoadConfigEntry(inifile, "MouseSensibility2", &n, 128, applydefault))
		cfg->mousescale = Limit(n, 512, 1);
	if (LoadConfigEntry(inifile, "MouseFreeCursor", &n, 0, applydefault))
		cfg->mousefree = n ? 1 : 0;
	// m88-custom: librashader presets
	if (applydefault)
		memset(cfg->shaderlist, 0, sizeof(cfg->shaderlist));
	for (int i = 0; i < Config::shadermax; i++)
	{
		char key[32], path[Config::shaderpathlen];
		wsprintf(key, "ShaderPreset%d", i + 1);
		if (GetPrivateProfileString(AppName, key, ";", path, sizeof(path), inifile) && path[0] != ';')
		{
			memset(cfg->shaderlist[i], 0, Config::shaderpathlen);
			strncpy(cfg->shaderlist[i], path, Config::shaderpathlen - 1);
		}
	}
	if (LoadConfigEntry(inifile, "ShaderRaster400", &n, 0, applydefault))
		cfg->shaderraster = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "ShaderSelect", &n, 0, applydefault))
		cfg->shadersel = Limit(n, int(Config::shadermax), 0);
	if (cfg->shadersel > 0 && !cfg->shaderlist[cfg->shadersel - 1][0])
		cfg->shadersel = 0;

	if (LoadConfigEntry(inifile, "ERAMBank", &n, 4, applydefault))
		cfg->erambanks = Limit(n, 256, 0);

	if (LoadConfigEntry(inifile, "KeyboardType", &n, 0, applydefault))
		cfg->keytype = Config::KeyType(n);

	if (LoadConfigEntry(inifile, "Switches", &n, 1829, applydefault))
		cfg->dipsw = n;

	if (LoadConfigEntry(inifile, "SoundBuffer", &n, 200, applydefault))
		cfg->soundbuffer = Limit(n, 1000, 50);

	if (LoadConfigEntry(inifile, "MouseSensibility", &n, 4, applydefault))
		cfg->mousesensibility = Limit(n, 10, 1);
	
	if (LoadConfigEntry(inifile, "CPUMode", &n, Config::msauto, applydefault))
		cfg->cpumode = Limit(n, 2, 0);
	
	if (LoadConfigEntry(inifile, "ROMEOLatency", &n, 100, applydefault))
		cfg->romeolatency = Limit(n, 500, 0);
	
	LOADVOLUMEENTRY("VolumeMaster", VOLUME_BIAS, cfg->volmaster);
	LOADVOLUMEENTRY("VolumeFM", VOLUME_BIAS, cfg->volfm);
	LOADVOLUMEENTRY("VolumeSSG", 97, cfg->volssg);
	LOADVOLUMEENTRY("VolumeADPCM", VOLUME_BIAS, cfg->voladpcm);
	LOADVOLUMEENTRY("VolumeRhythm", VOLUME_BIAS, cfg->volrhythm);
	LOADVOLUMEENTRY("VolumeBD", VOLUME_BIAS, cfg->volbd);
	LOADVOLUMEENTRY("VolumeSD", VOLUME_BIAS, cfg->volsd);
	LOADVOLUMEENTRY("VolumeTOP", VOLUME_BIAS, cfg->voltop);
	LOADVOLUMEENTRY("VolumeHH", VOLUME_BIAS, cfg->volhh);
	LOADVOLUMEENTRY("VolumeTOM", VOLUME_BIAS, cfg->voltom);
	LOADVOLUMEENTRY("VolumeRIM", VOLUME_BIAS, cfg->volrim);

	LoadConfigEntry(inifile, "WinPosY", &cfg->winposy, 64, applydefault);
	LoadConfigEntry(inifile, "WinPosX", &cfg->winposx, 64, applydefault);

	if (LoadConfigEntry(inifile, "TapeVolume", &n, 100, applydefault))
		cfg->tapevolume = Limit(n, 100, 0);
	LoadConfigEntry(inifile, "SoftKbdX", &cfg->softkbdx, 0, applydefault);
	LoadConfigEntry(inifile, "SoftKbdY", &cfg->softkbdy, 0, applydefault);
	LoadConfigEntry(inifile, "SoftKbdW", &cfg->softkbdw, 0, applydefault);
	LoadConfigEntry(inifile, "SoftKbdShow", &cfg->softkbdshow, 0, applydefault);
	LoadConfigEntry(inifile, "SoftKbdDpi", &cfg->softkbddpi, 0, applydefault);
	LoadConfigEntry(inifile, "TapeWinX", &cfg->tapewinx, 0, applydefault);
	LoadConfigEntry(inifile, "TapeWinY", &cfg->tapewiny, 0, applydefault);
	LoadConfigEntry(inifile, "TapeWinW", &cfg->tapewinw, 0, applydefault);
	LoadConfigEntry(inifile, "TapeWinH", &cfg->tapewinh, 0, applydefault);
	LoadConfigEntry(inifile, "TapeWinShow", &cfg->tapewinshow, 0, applydefault);
	if (LoadConfigEntry(inifile, "DiskVolume", &n, 100, applydefault))
		cfg->fddvolume = Limit(n, 100, 0);
	if (LoadConfigEntry(inifile, "TapeSpeed", &n, 1, applydefault))
		cfg->tapespeed = (n == 2 || n == 4 || n == 8) ? n : 1;
	// 表示の倍率。無ければ、前の「画面2倍」の設定なら 2、そうでなければ 0 (画面の DPI から決める)
	if (LoadConfigEntry(inifile, "ScreenRotate", &n, 0, applydefault))
		cfg->screenrotate = Limit(n, 3, 0);
	if (LoadConfigEntry(inifile, "ScreenScale", &n, 0, false))
		cfg->screenscale = Limit(n, 4, 1);
	else if (applydefault)
		cfg->screenscale = (cfg->flag2 & Config::stretchx2) ? 2 : 0;
	if (LoadConfigEntry(inifile, "CrtScanline", &n, 0, applydefault))
		cfg->crtscan = Limit(n, 3, 0);
	if (LoadConfigEntry(inifile, "CrtMask", &n, 0, applydefault))
		cfg->crtmask = Limit(n, 4, 0);
	if (LoadConfigEntry(inifile, "CrtSharpness", &n, 1, applydefault))
		cfg->crtsharp = Limit(n, 2, 0);
	if (LoadConfigEntry(inifile, "CrtBrightness", &n, 1, applydefault))
		cfg->crtbright = Limit(n, 2, 0);
	if (LoadConfigEntry(inifile, "CrtDirect", &n, 0, applydefault))
		cfg->crtdirect = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "FullScreenHideMenu", &n, 0, applydefault))
		cfg->fullhidemenu = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "WindowHideMenu", &n, 0, applydefault))
		cfg->winhidemenu = n ? 1 : 0;
	if (LoadConfigEntry(inifile, "CrtMaskPitch", &n, 0, applydefault))
		cfg->crtpitch = Limit(n, 3, 0);
	if (LoadConfigEntry(inifile, "CrtGlow", &n, 0, applydefault))
		cfg->crtglow = Limit(n, 3, 0);
	if (LoadConfigEntry(inifile, "CrtBreathing", &n, 0, applydefault))
		cfg->crtbreath = Limit(n, 3, 0);
	if (LoadConfigEntry(inifile, "CrtBreathExpand", &n, 0, applydefault))
		cfg->crtbreathexp = Limit(n, 1, 0);
	if (LoadConfigEntry(inifile, "CrtVignette", &n, 0, applydefault))
		cfg->crtvignette = Limit(n, 3, 0);
	if (LoadConfigEntry(inifile, "CrtCornerBlur", &n, 0, applydefault))
		cfg->crtcornerblur = Limit(n, 3, 0);
	// 表示の型。無ければ前の版の CrtDirect から (CrtDirect は前の版のために書き続ける)
	if (LoadConfigEntry(inifile, "ScreenDisplay", &n, cfg->crtdirect ? 1 : 0, applydefault))
		cfg->screendisplay = Limit(n, int(Config::disp_max), 0);
	if (LoadConfigEntry(inifile, "PlasmaLevels", &n, 2, applydefault))
		cfg->plasmalevels = Limit(n, 3, 0);
	if (LoadConfigEntry(inifile, "PlasmaBackground", &n, 0, applydefault))
		cfg->plasmabg = n ? 1 : 0;
}

// ---------------------------------------------------------------------------
//	SaveEntry
//
static bool SaveEntry
(const char* inifile, const char* entry, int value, bool applydefault)
{
	char buf[MAX_PATH];
	if (applydefault || INT_MIN != (int) GetPrivateProfileInt(AppName, entry, INT_MIN, inifile))	// m88-custom: INT_MIN
	{
		wsprintf(buf, "%d", value);
		WritePrivateProfileString(AppName, entry, buf, inifile);
		return true;
	}
	return false;
}

static bool SaveEntry
(const char* inifile, const char* entry, const char* value, bool applydefault)
{
	bool apply = applydefault;
	if (!applydefault)
	{
		char buf[8];
		GetPrivateProfileString(AppName, entry, ";", buf, sizeof(buf), inifile);
		if (buf[0] != ';')
			apply = true;
	}
	if (apply)
		WritePrivateProfileString(AppName, entry, value, inifile);
	return apply;
}

// ---------------------------------------------------------------------------
//	SaveConfig
//
void SaveConfig(Config* cfg, const char* inifile, bool writedefault)
{
	// m88-custom: "Remember folder" is gone (the current folder stays M88.exe's), so is Directory=
	WritePrivateProfileString(AppName, "Directory", 0, inifile);

	SaveEntry(inifile, "Flags", cfg->flags, writedefault);
	SaveEntry(inifile, "Flag2", cfg->flag2, writedefault);
	SaveEntry(inifile, "CPUClock", cfg->clock, writedefault);
	SaveEntry(inifile, "CPU4MHz", cfg->cpu4hz, writedefault);
	SaveEntry(inifile, "CPU8MHz", cfg->cpu8hz, writedefault);
	SaveEntry(inifile, "FDDWait", cfg->fddwaitratio, writedefault);
	SaveEntry(inifile, "FDCDelay", cfg->fdcdelay, writedefault);
	SaveEntry(inifile, "BurstSleep", cfg->burstsleep, writedefault);
	SaveEntry(inifile, "FullSpeedSleep", cfg->fullspeedsleep, writedefault);
	SaveEntry(inifile, "ClockDetail", cfg->clockdetail, writedefault);
	SaveEntry(inifile, "MenuPause", cfg->menupause, writedefault);
	SaveEntry(inifile, "DiskSoundType", cfg->fddsoundtype, writedefault);
	SaveEntry(inifile, "DebugMenu", cfg->debugmenu, writedefault);
	SaveEntry(inifile, "Brightness", cfg->brightness, writedefault);
	SaveEntry(inifile, "InterlaceBrightness", cfg->interlacebright, writedefault);
	SaveEntry(inifile, "F11Type", cfg->f11type, writedefault);
	SaveEntry(inifile, "F12Type", cfg->f12type, writedefault);
	SaveEntry(inifile, "AutoReset", cfg->autoreset, writedefault);
	SaveEntry(inifile, "Resume", cfg->resume, writedefault);
	SaveEntry(inifile, "CheckOverwriteSnapshot", cfg->checkoverwritess, writedefault);
	SaveEntry(inifile, "CheckBeforeLoadSnapshot", cfg->checkloadss, writedefault);
	SaveEntry(inifile, "VolumeBEEP", cfg->volbeep + VOLUME_BIAS, writedefault);
	SaveEntry(inifile, "VolumeCD", cfg->volcd + VOLUME_BIAS, writedefault);		// m88-custom
	SaveEntry(inifile, "BeepType", cfg->beeptype, writedefault);
	SaveEntry(inifile, "HideCursorDelayTime", cfg->hidecursorms, writedefault);
	SaveEntry(inifile, "HideCursorWindow", cfg->hidecursorwin, writedefault);
	SaveEntry(inifile, "WindowForeground", cfg->topmost, writedefault);
	SaveEntry(inifile, "DisableScreenSaver", cfg->noscreensaver, writedefault);
	SaveEntry(inifile, "XRollKey", cfg->xrollkey, writedefault);
	SaveEntry(inifile, "MaximizeButton", cfg->maximizefull, writedefault);
	SaveEntry(inifile, "GameInfoAutoApply", cfg->gameautoapply, writedefault);
	SaveEntry(inifile, "WindowSizeLock", cfg->locksize, writedefault);
	SaveEntry(inifile, "SnapWindows", cfg->snapwindows, writedefault);
	SaveEntry(inifile, "SnapFollow", cfg->snapfollow, writedefault);
	SaveEntry(inifile, "SnapGap", cfg->snapgap, writedefault);
	// m88-custom: no menu item any more (2026-12-12), so the INI says so beside the value. The comment
	// doesn't disturb reading: GetPrivateProfileInt takes only the leading number
	if (writedefault || INT_MIN != (int) GetPrivateProfileInt(AppName, "SwapDriveMenu", INT_MIN, inifile))
	{
		char buf[32];
		wsprintf(buf, "%d ; hidden menu", cfg->swapdrivemenu);
		WritePrivateProfileString(AppName, "SwapDriveMenu", buf, inifile);
	}
	SaveEntry(inifile, "TakeFromOtherDrive", cfg->takedisk, writedefault);
	SaveEntry(inifile, "Language", cfg->language, writedefault);		// m88-custom
	SaveEntry(inifile, "FullWindow", cfg->fullwindow, writedefault);
	SaveEntry(inifile, "Joystick", cfg->joystick, writedefault);
	SaveEntry(inifile, "XInput", cfg->xinput, writedefault);
	SaveEntry(inifile, "ChangeKey", cfg->changekey, writedefault);
	SaveEntry(inifile, "Romaji", cfg->romaji, writedefault);
	SaveEntry(inifile, "APPType", cfg->apptype, writedefault);
	SaveEntry(inifile, "MouseOperationType", cfg->mouseoptype, writedefault);
	SaveEntry(inifile, "MouseSensibility2", cfg->mousescale, writedefault);
	SaveEntry(inifile, "MouseFreeCursor", cfg->mousefree, writedefault);
	// m88-custom: librashader presets. The list is always written; empty entries are removed
	SaveEntry(inifile, "ShaderSelect", cfg->shadersel, writedefault);
	SaveEntry(inifile, "ShaderRaster400", cfg->shaderraster, writedefault);
	for (int i = 0; i < Config::shadermax; i++)
	{
		char key[32];
		wsprintf(key, "ShaderPreset%d", i + 1);
		WritePrivateProfileString(AppName, key, cfg->shaderlist[i][0] ? cfg->shaderlist[i] : 0, inifile);
	}
//	SaveEntry(inifile, "Speed", cfg->speed, writedefault);
	SaveEntry(inifile, "RefreshTiming", cfg->refreshtiming, writedefault);
	SaveEntry(inifile, "BASICMode", cfg->basicmode, writedefault);
	SaveEntry(inifile, "Sound", cfg->sound, writedefault);
	SaveEntry(inifile, "Switches", cfg->dipsw, writedefault);
	SaveEntry(inifile, "SoundBuffer", cfg->soundbuffer, writedefault);
	SaveEntry(inifile, "MouseSensibility", cfg->mousesensibility, writedefault);
	SaveEntry(inifile, "CPUMode", cfg->cpumode, writedefault);
	SaveEntry(inifile, "KeyboardType", cfg->keytype, writedefault);
	SaveEntry(inifile, "ERAMBank", cfg->erambanks, writedefault);
	SaveEntry(inifile, "ROMEOLatency", cfg->romeolatency, writedefault);

	SaveEntry(inifile, "VolumeMaster", cfg->volmaster + VOLUME_BIAS, writedefault);
	SaveEntry(inifile, "VolumeFM", cfg->volfm + VOLUME_BIAS, writedefault);
	SaveEntry(inifile, "VolumeSSG", cfg->volssg + VOLUME_BIAS, writedefault);
	SaveEntry(inifile, "VolumeADPCM", cfg->voladpcm + VOLUME_BIAS, writedefault);
	SaveEntry(inifile, "VolumeRhythm", cfg->volrhythm + VOLUME_BIAS, writedefault);
	SaveEntry(inifile, "VolumeBD", cfg->volbd + VOLUME_BIAS, writedefault);
	SaveEntry(inifile, "VolumeSD", cfg->volsd + VOLUME_BIAS, writedefault);
	SaveEntry(inifile, "VolumeTOP", cfg->voltop + VOLUME_BIAS, writedefault);
	SaveEntry(inifile, "VolumeHH", cfg->volhh + VOLUME_BIAS, writedefault);
	SaveEntry(inifile, "VolumeTOM", cfg->voltom + VOLUME_BIAS, writedefault);
	SaveEntry(inifile, "VolumeRIM", cfg->volrim + VOLUME_BIAS, writedefault);

	SaveEntry(inifile, "WinPosY", cfg->winposy, writedefault);
	SaveEntry(inifile, "WinPosX", cfg->winposx, writedefault);
	SaveEntry(inifile, "TapeVolume", cfg->tapevolume, writedefault);
	SaveEntry(inifile, "TapeSpeed", cfg->tapespeed, writedefault);
	SaveEntry(inifile, "DiskVolume", cfg->fddvolume, writedefault);
	if (cfg->screenscale > 0)
		SaveEntry(inifile, "ScreenScale", cfg->screenscale, writedefault);
	SaveEntry(inifile, "ScreenRotate", cfg->screenrotate, writedefault);
	SaveEntry(inifile, "CrtScanline", cfg->crtscan, writedefault);
	SaveEntry(inifile, "CrtMask", cfg->crtmask, writedefault);
	SaveEntry(inifile, "CrtSharpness", cfg->crtsharp, writedefault);
	SaveEntry(inifile, "CrtBrightness", cfg->crtbright, writedefault);
	SaveEntry(inifile, "CrtGlow", cfg->crtglow, writedefault);
	SaveEntry(inifile, "CrtBreathing", cfg->crtbreath, writedefault);
	SaveEntry(inifile, "CrtBreathExpand", cfg->crtbreathexp, writedefault);
	SaveEntry(inifile, "CrtVignette", cfg->crtvignette, writedefault);
	SaveEntry(inifile, "CrtCornerBlur", cfg->crtcornerblur, writedefault);
	SaveEntry(inifile, "CrtMaskPitch", cfg->crtpitch, writedefault);
	SaveEntry(inifile, "CrtDirect", cfg->crtdirect, writedefault);
	SaveEntry(inifile, "ScreenDisplay", cfg->screendisplay, writedefault);
	SaveEntry(inifile, "PlasmaLevels", cfg->plasmalevels, writedefault);
	SaveEntry(inifile, "PlasmaBackground", cfg->plasmabg, writedefault);
	SaveEntry(inifile, "FullScreenHideMenu", cfg->fullhidemenu, writedefault);
	SaveEntry(inifile, "WindowHideMenu", cfg->winhidemenu, writedefault);
	SaveEntry(inifile, "SoftKbdX", cfg->softkbdx, writedefault);
	SaveEntry(inifile, "SoftKbdY", cfg->softkbdy, writedefault);
	SaveEntry(inifile, "SoftKbdW", cfg->softkbdw, writedefault);
	SaveEntry(inifile, "SoftKbdShow", cfg->softkbdshow, writedefault);
	SaveEntry(inifile, "SoftKbdDpi", cfg->softkbddpi, writedefault);
	SaveEntry(inifile, "TapeWinX", cfg->tapewinx, writedefault);
	SaveEntry(inifile, "TapeWinY", cfg->tapewiny, writedefault);
	SaveEntry(inifile, "TapeWinW", cfg->tapewinw, writedefault);
	SaveEntry(inifile, "TapeWinH", cfg->tapewinh, writedefault);
	SaveEntry(inifile, "TapeWinShow", cfg->tapewinshow, writedefault);
}

}
