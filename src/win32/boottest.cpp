// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	Boot test (see boottest.h)
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------
//	The core alone: no window, no sound, no add-ons, no INI (the settings are M88's defaults with
//	the preset's applied). The ROMs are read from one folder, as a preset folder with nothing in
//	the shared one. With no disk, N88-BASIC asks "How many files(0-15)?"; the test passes when that
//	text is in main RAM or text VRAM.

#include "headers.h"
#include "boottest.h"
#include "pc88/pc88.h"
#include "pc88/config.h"
#include "pc88/diskmgr.h"
#include "pc88/tapemgr.h"
#include "pc88/memory.h"
#include "pc88/romdir.h"
#include "pc88/opnif.h"
#include "pc88/beep.h"
#include "88config.h"
#include "machine.h"
#include "draw.h"
#include <shellapi.h>
#include <string>
#include <vector>

namespace
{
	// a screen nobody looks at
	class NullDraw : public Draw
	{
	public:
		bool Init(uint w, uint h, uint) { image.assign(size_t(w) * h + 640, 0); width = w; return true; }
		bool Cleanup() { return true; }
		bool Lock(uint8** p, int* bpl) { *p = &image[0]; *bpl = int(width); return true; }
		bool Unlock() { return true; }
		uint GetStatus() { return 0; }
		void Resize(uint w, uint h) { Init(w, h, 8); }
		void DrawScreen(const Region&) {}
		void SetPalette(uint, uint, const Palette*) {}
		bool SetFlipMode(bool) { return false; }
	private:
		std::vector<uint8> image;
		uint width = 640;
	};

	bool Has(const uint8* p, size_t n, const char* text)
	{
		size_t l = strlen(text);
		for (size_t i = 0; p && i + l <= n; i++)
			if (!memcmp(p + i, text, l))
				return true;
		return false;
	}

	// what's on the text screen, for the report: the printable runs of text VRAM / RAM F000-FFFF
	std::string Printable(const uint8* p, size_t n)
	{
		std::string s;
		size_t run = 0;
		for (size_t i = 0; p && i < n && s.size() < 400; i++)
		{
			if (p[i] == 0x20 && (s.empty() || s.back() == ' '))
				continue;
			if (p[i] >= 0x20 && p[i] < 0x7f)
			{
				s += char(p[i]);
				run++;
			}
			else if (run)
			{
				if (run < 3)
					s.resize(s.size() - run);
				else
					s += ' ';
				run = 0;
			}
		}
		return s;
	}

	std::string Ansi(const wchar_t* w)
	{
		char buf[MAX_PATH * 2];
		BOOL lossy = FALSE;
		if (WideCharToMultiByte(CP_ACP, 0, w, -1, buf, sizeof(buf), 0, &lossy) > 0 && !lossy)
			return buf;
		wchar_t s[MAX_PATH];
		if (GetShortPathNameW(w, s, MAX_PATH) && WideCharToMultiByte(CP_ACP, 0, s, -1, buf, sizeof(buf), 0, &lossy) > 0 && !lossy)
			return buf;
		return std::string();
	}
}

static wchar_t crashout[MAX_PATH * 2];

// a crash in the test is a failed test: the report says where, and the exit code is error
static LONG WINAPI Crashed(EXCEPTION_POINTERS* e)
{
	if (crashout[0])
	{
		char msg[128];
		int n = _snprintf_s(msg, sizeof(msg), _TRUNCATE, "the core stopped: exception %08X at M88.exe+%X\r\n",
			e->ExceptionRecord->ExceptionCode, uint(uintptr_t(e->ExceptionRecord->ExceptionAddress) - uintptr_t(GetModuleHandle(0))));
		std::string s(msg, n > 0 ? n : 0);
		// the return addresses on the stack, for finding where it was
		uintptr_t base = uintptr_t(GetModuleHandle(0));
		const uintptr_t* sp = (const uintptr_t*) e->ContextRecord->Esp;
		for (int i = 0; i < 256 && !IsBadReadPtr(sp + i, sizeof(uintptr_t)); i++)
			if (sp[i] > base + 0x1000 && sp[i] < base + 0x400000)
			{
				_snprintf_s(msg, sizeof(msg), _TRUNCATE, " %X", uint(sp[i] - base));
				s += msg;
			}
		HANDLE h = CreateFileW(crashout, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
		if (h != INVALID_HANDLE_VALUE)
		{
			DWORD put;
			WriteFile(h, s.data(), DWORD(s.size()), &put, 0);
			CloseHandle(h);
		}
	}
	ExitProcess(BootTest::error);
	return EXCEPTION_EXECUTE_HANDLER;
}

bool BootTest::IsCommand(const char* cmdline)
{
	while (cmdline && *cmdline == ' ')
		cmdline++;
	return cmdline && !_strnicmp(cmdline, "/boottest", 9) && (cmdline[9] == ' ' || !cmdline[9]);
}

int BootTest::Run()
{
	int argc = 0;
	wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
	if (!argv || argc < 4)
		return error;
	std::string dir = Ansi(argv[2]), id = Ansi(argv[3]);
	std::wstring out = argc > 4 ? argv[4] : L"";
	LocalFree(argv);
	wcsncpy_s(crashout, out.c_str(), _TRUNCATE);
	SetUnhandledExceptionFilter(Crashed);
	int m = Machine::Find(id.c_str());
	if (dir.empty() || m == Machine::custom)
		return error;

	SetCurrentDirectory(dir.c_str());
	ROMDir::SetModelDir(dir.c_str());

	PC8801::Config cfg;
	char ini[MAX_PATH * 2];
	_snprintf_s(ini, sizeof(ini), _TRUNCATE, "%s\\none.ini", dir.c_str());		// not there: the defaults
	PC8801::LoadConfig(&cfg, ini, true);
	Machine::Apply(Machine::Get(m), &cfg, true);

	int result = fail;
	std::string report;
	{
		NullDraw draw;
		DiskManager* disk = new DiskManager;
		TapeManager* tape = new TapeManager;
		PC88* pc = new PC88;
		if (!disk->Init(pc) || !pc->Init(&draw, disk, tape))
			result = error, report = "the core couldn't start";
		else
		{
			// the sound units get their rate from the sound output, which there isn't here (timers divide by it)
			pc->GetOPN1()->SetRate(44100);
			pc->GetOPN2()->SetRate(44100);
			pc->GetBEEP()->SetRate(44100);
			pc->ApplyConfig(&cfg);
			pc->Reset();
			PC8801::Memory* mem = pc->GetMem1();
			const char* prompt = "How many files";
			int ms = 0;
			for (; ms < limitms; ms += 10)
			{
				pc->Proceed(1000, cfg.clock, cfg.clock);		// 10 ms
				if (ms % 100 == 90 && (Has(mem->GetRAM(), 0x10000, prompt) || Has(mem->GetTVRAM(), 0x1000, prompt)))
				{
					result = ok;
					break;
				}
			}
			char head[64];
			_snprintf_s(head, sizeof(head), _TRUNCATE, result == ok ? "BASIC after %d ms\r\n" : "no BASIC prompt in %d ms\r\n", ms + 10);
			report = head;
			std::string text = Printable(mem->GetTVRAM(), 0x1000);
			if (text.size() < 8)
				text = Printable(mem->GetRAM() + 0xf000, 0x1000);
			report += text;
			pc->DeInit();
		}
		delete tape;			// its timer is the machine's: before the machine
		delete disk;
		delete pc;
	}
	if (!out.empty())
	{
		HANDLE h = CreateFileW(out.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
		if (h != INVALID_HANDLE_VALUE)
		{
			DWORD put;
			WriteFile(h, report.data(), DWORD(report.size()), &put, 0);
			CloseHandle(h);
		}
	}
	return result;
}

int BootTest::Start(const char* dir, const char* id, std::string* report, int timeoutms)
{
	char exe[MAX_PATH], out[MAX_PATH + 32], tmp[MAX_PATH];
	if (!GetModuleFileName(0, exe, MAX_PATH) || !GetTempPath(MAX_PATH, tmp))
		return error;
	_snprintf_s(out, sizeof(out), _TRUNCATE, "%sm88boot%u.txt", tmp, GetCurrentProcessId() ^ GetTickCount());
	std::string cmd = std::string("\"") + exe + "\" /boottest \"" + dir + "\" " + id + " \"" + out + "\"";
	STARTUPINFO si = { sizeof(si) };
	PROCESS_INFORMATION pi;
	std::vector<char> line(cmd.begin(), cmd.end());
	line.push_back(0);
	if (!CreateProcess(exe, &line[0], 0, 0, FALSE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, 0, dir, &si, &pi))
		return error;
	DWORD code = error;
	if (WaitForSingleObject(pi.hProcess, timeoutms) == WAIT_OBJECT_0)
		GetExitCodeProcess(pi.hProcess, &code);
	else
	{
		TerminateProcess(pi.hProcess, error);
		code = fail;
		if (report)
			*report = "no answer in time";
	}
	CloseHandle(pi.hThread);
	CloseHandle(pi.hProcess);
	if (report && report->empty())
	{
		HANDLE h = CreateFile(out, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
		if (h != INVALID_HANDLE_VALUE)
		{
			char buf[1024];
			DWORD got = 0;
			ReadFile(h, buf, sizeof(buf) - 1, &got, 0);
			report->assign(buf, got);
			CloseHandle(h);
		}
	}
	DeleteFile(out);
	return int(code);
}
