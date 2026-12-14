// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	Loose BIOS files (next to M88.exe) into bios: which folder each one belongs in
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------

#pragma once

#include "romdb.h"
#include <string>
#include <vector>

namespace RomMove
{
	enum Why
	{
		go,				// it moves
		same,			// the same file is there already
		different,		// another file has that name there
		hidden,			// a PC88.rom there is read instead, or this PC88.rom would hide the files there
		unused,			// a PC-88VA ROM, which M88 doesn't read
		failed,			// couldn't be read, or moved
	};

	const int toaddons = -2;	// the addons folder

	struct Item
	{
		std::string file;		// its name in the folder it's in
		std::string dir;		// that folder
		std::string name;		// its name where it goes
		int model;				// where it goes (or would): an index into models, -1 for the shared folder, or toaddons
		Why why;
	};

	struct Result
	{
		std::vector<Item> items;
		int setmodel;			// the model whose BASIC is among the files, -1 for none
		bool sharedbasic;		// the shared folder has a BASIC ROM once they're moved
		int Moves() const;
	};

	// Where each *.rom in from goes, by its contents (romdb):
	// - a dump of one model goes into that model's folder, under the name M88 reads it as
	// - a dump several models share goes with the BASIC ROM it's with; without one, into the folder of the
	//   only such model that has ROMs and lacks it, else the shared folder
	// - E1.rom to E8.rom, which belong to add-ons, go into addons (one under another name, as -E8.rom, too)
	// - anything else goes into the shared folder, under its own name
	// - nothing is overwritten
	// prefer: the running preset's id, when two models fit equally well. Folders of models in from that move
	// as a whole (bios has none with files) count as there already.
	// Files loose in bios itself that aren't a PC-8801's own go too: E1.rom to E8.rom, and the pseudo BIOS into
	// its folder (PBIOS, one of models). from may be "": only those
	Result Plan(const std::string& from, const std::string& bios, const std::string& addons, const std::vector<std::string>& models, const std::string& prefer);

	// Moves the items that go; one that fails becomes failed. Returns how many moved
	int Move(const std::string& bios, const std::string& addons, const std::vector<std::string>& models, Result* plan);
}
