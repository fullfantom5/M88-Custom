// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	Boot test: does a set of ROMs start N88-BASIC on a machine preset? M88.exe runs itself with
//	"/boottest <folder> <preset id> [<report file>]": the core alone, without a window, sound, add-ons
//	or the INI, for a few emulated seconds with no disk, and exits with ok when BASIC asked
//	"How many files". The core has state of its own per process (the Z80 core, the debugger), so
//	the test can't run beside the machine in the same process.
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------

#pragma once

#include <string>

namespace BootTest
{
	enum Result { ok = 0, fail = 1, error = 2 };
	const int limitms = 8000;			// emulated time BASIC has to ask

	// true when M88.exe was started for a boot test (WinMain)
	bool IsCommand(const char* cmdline);
	// the test itself, in the process started for it: returns a Result (the exit code)
	int Run();

	// runs a boot test of the ROMs in dir (every one there, as a preset's folder with nothing
	// shared) on preset id; report gets what BASIC printed or why it failed
	int Start(const char* dir, const char* id, std::string* report, int timeoutms = 20000);
}
