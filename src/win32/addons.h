// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	Add-on modules (*.m88): where they are and which ones are switched on
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------

#pragma once

#include <string>
#include <vector>

namespace Addons
{
	struct Item
	{
		std::string file;		// "PcgSound.m88"
		std::string dir;		// its folder, with the trailing backslash
		bool beside;			// next to M88.exe; else in addons
		bool on;
		std::string instead;	// off because this one, which does the same, is on; else ""
	};

	// At startup, before anything is loaded: makes the addons folder, and fixes what is on for this run
	void Init(const char* m88dir, const char* ini);
	const std::string& Folder();			// <M88.exe's folder>\addons\, with the trailing backslash
	const std::vector<Item>& Running();		// the modules switched on when M88 started

	// The modules there now, with the switches as they are now (for the next start). One next to M88.exe is
	// on unless switched off (as M88 always loaded them); one in addons is off until switched on. Of two
	// with the same name, the one next to M88.exe counts
	// Two that are the same hardware (jastsnd.m88 and JS.m88) are never on together: M88 would give both every
	// byte, and the sound would play twice. If both switches are set, the recommended one counts
	std::vector<Item> List();
	bool IsOn(const std::string& file, bool byitself);	// byitself: what it is with no switch set
	void Set(const std::string& file, bool on);

	const char* About(const std::string& file);	// what a known module is (English, a Lang key), else ""

	// The modules that are on and need DEP off (they run code they build in data memory), as "A.m88, B.m88"
	bool NeedDEPOff(const std::vector<Item>& items, char* out, int len);

	// The folder a module starts in, where it looks for files of its own: JS.m88 reads js.ini, and SeekSnd.m88
	// its WAVs, from the current folder
	std::string StartDir(const Item& item);

	// The extension ROMs, E1.rom to E8.rom. They aren't a PC-8801's own: the known ones belong to the DISKDRV
	// module and are read only with it. Others have a switch of their own (in addons off, in bios on)
	struct ERom
	{
		int n;
		std::string path;		// "" when there's none
		bool diskdrv;			// DISKDRV's
		bool inaddons;
	};
	bool IsERomName(const std::string& name);	// E1.rom to E8.rom
	ERom FindERom(int n, const std::string& bios);	// addons first, then bios (with the trailing backslash)
	bool HasDiskDrv(const std::vector<Item>& items);
	// for ROMDir: the file to read as En.rom in this run, "" for none
	bool ERomPath(int n, char* path, int size);
	bool ERomUsed(int n);						// M88 reads one in slot n now
}
