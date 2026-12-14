// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	Tools -> Screenshot: the picture as a PNG file
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------
//	The PC-8801's own 640x400 picture in its own colours: no shader, brightness or window scale. It goes to
//	Screenshots\M88 <date> <time>.png next to M88.exe, or (with "Name screenshot files automatically" off) where
//	the save dialog says. Afterwards the yellow notice says what was saved, or why nothing was: it's a window of
//	its own, so it's never in a picture

#include "headers.h"
#include "resource.h"
#include "ui.h"
#include "file.h"
#include "lang.h"
#include "apipng.h"
#include "winvars.h"
#include "winexapi.h"
#include <shellapi.h>
#include <mmsystem.h>
#include <math.h>

using namespace PC8801;

extern char m88dir[MAX_PATH];

static std::wstring Wide(const std::string& s)
{
	std::vector<wchar_t> buf(s.size() + 1);
	MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, &buf[0], int(buf.size()));
	return &buf[0];
}

static std::string ShotFolder()
{
	return std::string(m88dir) + "Screenshots";
}

// The new file, made here and left open; a file that's there is never written over. INVALID_HANDLE_VALUE: can't be made
static HANDLE CreateShotFile(std::string* path)
{
	CreateDirectoryA(ShotFolder().c_str(), 0);
	SYSTEMTIME t;
	GetLocalTime(&t);
	char name[64];
	wsprintf(name, "\\M88 %.4d-%.2d-%.2d %.2d-%.2d-%.2d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
	for (int i = 1; i < 100; i++)
	{
		char more[16] = "";
		if (i > 1)
			wsprintf(more, " (%d)", i);		// another one in the same second
		*path = ShotFolder() + name + more + ".png";
		HANDLE h = CreateFileA(path->c_str(), GENERIC_WRITE, 0, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, 0);
		if (h != INVALID_HANDLE_VALUE || GetLastError() != ERROR_FILE_EXISTS)
			return h;
	}
	return INVALID_HANDLE_VALUE;
}

// ---------------------------------------------------------------------------
//	The shutter: two short clicks of fading noise, made here. Windows plays it, so it isn't in a recording
//
static void PlayShutter(int db)
{
	enum { rate = 22050, length = rate * 14 / 100 };
	struct Wav						// 16 bit mono
	{
		char riff[4]; uint32 riffsize; char wavefmt[8]; uint32 fmtsize;
		uint16 format, channels; uint32 persec, bytespersec; uint16 align, bits;
		char data[4]; uint32 datasize;
		short s[length];
	};
	static Wav wav =
	{
		{ 'R', 'I', 'F', 'F' }, sizeof(Wav) - 8, { 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ' }, 16,
		WAVE_FORMAT_PCM, 1, rate, rate * 2, 2, 16, { 'd', 'a', 't', 'a' }, sizeof(wav.s),
	};
	PlaySoundA(0, 0, 0);			// the last one may still be playing from wav

	static const struct { double at, fade, level; } clicks[] = { { 0, 0.005, 1 }, { 0.065, 0.011, 0.75 } };	// seconds
	double gain = 9000 * pow(10.0, db / 20.0), low = 0;
	uint32 noise = 0x88018801;
	for (int i = 0; i < length; i++)
	{
		double level = 0, t = double(i) / rate;
		for (int c = 0; c < 2; c++)
		{
			if (t >= clicks[c].at)
				level += clicks[c].level * exp(-(t - clicks[c].at) / clicks[c].fade);
		}
		noise ^= noise << 13, noise ^= noise >> 17, noise ^= noise << 5;
		low += (int(noise) / 2147483648.0 - low) * 0.5;			// a little softer than plain noise
		wav.s[i] = short(low * level * gain);
	}
	PlaySoundA((LPCSTR) &wav, 0, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

void WinUI::ShutterSound()
{
	if ((config.flag2 & Config::noshuttersound) || core.GetSound()->IsMuted() || config.volmaster <= -40)
		return;
	PlayShutter(Min(config.volmaster, 0));
}

// ---------------------------------------------------------------------------
//	Alt+F2
//
void WinUI::CaptureScreen()
{
	if (core.IsPoweredOff())
	{
		ShowOverlay(Lang::TW(L"The power is off, so there's no picture to save."), 2500, true);
		return;
	}
	std::vector<uint8> bgr(640 * 400 * 3);
	std::string png;
	core.Lock();
	bool ok = draw.GetScreenBGR(&bgr[0]);
	core.Unlock();
	if (!ok || !EncodePng(&bgr[0], 640, 400, &png))
	{
		ShowOverlay(Lang::TW(L"The screenshot couldn't be taken."), 5000, true);
		return;
	}

	std::string path;
	HANDLE h;
	if (config.flag2 & Config::genscrnshotname)
		h = CreateShotFile(&path);
	else
	{
		char filename[MAX_PATH] = "";
		std::string title = Lang::T("Save screenshot"), dir = ShotFolder();
		CreateDirectoryA(dir.c_str(), 0);
		OFNV5 ofn;
		memset(&ofn, 0, sizeof(ofn));
		ofn.lStructSize = WINVAR(OFNSIZE);
		ofn.hwndOwner = hwnd;
		ofn.lpstrFilter = "PNG (*.png)\0*.png\0";
		ofn.lpstrFile = filename;
		ofn.nMaxFile = MAX_PATH;
		ofn.lpstrInitialDir = dir.c_str();
		ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOREADONLYRETURN | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
		ofn.lpstrDefExt = "png";
		ofn.lpstrTitle = title.c_str();

		SetGUIFlag(true);
		(*EnableIME)(hwnd, true);
		ok = !!GetSaveFileName(&ofn);
		(*EnableIME)(hwnd, false);
		SetGUIFlag(false);
		if (!ok)
			return;
		path = filename;
		h = CreateFileA(filename, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
	}

	ok = false;
	if (h != INVALID_HANDLE_VALUE)
	{
		DWORD written = 0;
		ok = WriteFile(h, png.data(), DWORD(png.size()), &written, 0) && written == png.size();
		ok = CloseHandle(h) && ok;
		if (!ok)
			DeleteFileA(path.c_str());		// (a full disk: no half a picture)
	}
	if (!ok)
	{
		ShowOverlay(Lang::TF(L"The screenshot couldn't be saved. Is the disk full, or the folder read-only?\n%1", Wide(path)), 6000, true);
		return;
	}
	ShutterSound();
	// its folder too when it's ours: short, and it says where to look
	std::wstring shown = Wide(path), folder = Wide(ShotFolder());
	size_t name = shown.rfind(L'\\');
	if (shown.compare(0, name, folder) == 0)
		name = folder.rfind(L'\\');
	ShowOverlay(Lang::TF(L"Screenshot saved\n%1", shown.substr(name + 1)), 2500, true);
}

void WinUI::ScreenshotCommand(UINT wid)
{
	if (wid == IDM_SHOT_SOUND)
	{
		config.flag2 ^= Config::noshuttersound;
		ShutterSound();				// switched on: heard at once
	}
	else if (wid == IDM_SHOT_FOLDER)
	{
		CreateDirectoryA(ShotFolder().c_str(), 0);
		ShellExecute(hwnd, "explore", ShotFolder().c_str(), 0, 0, SW_SHOWNORMAL);
	}
}
