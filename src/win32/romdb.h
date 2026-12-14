// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	Known ROM dumps (rom/romdb.txt): what a ROM file is, and which models it belongs to
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------

#pragma once

#include <string>
#include <vector>

namespace RomDB
{
	struct Entry
	{
		uint32 size = 0, crc = 0;
		std::string sha1;			// lowercase hex
		std::string file;			// the name M88 reads it as (N88.rom ...); "VA:..." for a PC-88VA ROM
		std::vector<std::string> models;	// machine preset ids (8801, mkII, SR ... MC); VA = PC-88VA
		std::string note;
		bool external = false;		// from romdb.txt next to M88.exe
		bool ForModel(const char* id) const;
		bool IsVA() const { return file.compare(0, 3, "VA:") == 0; }
	};

	// One ROM found in a file: the whole file, or a part of an all-in-one PC88.rom, or a ROM padded
	// with FFh to a larger size
	struct Part
	{
		std::string role;			// the name M88 reads it as: from the table, or the place in PC88.rom
		uint32 offset = 0, size = 0, crc = 0;
		std::string sha1;
		const Entry* known = 0;		// 0: not in the table
		bool padded = false;		// the file is this ROM followed by FFh
	};

	// The table: built in (rom/romdb.txt as RCDATA), then romdb.txt next to M88.exe, whose lines add to
	// it or replace those with the same SHA-1. Loaded once, on first use
	void Load();
	const std::vector<Entry>& All();
	const Entry* Find(const std::string& sha1);

	// What a file holds. The first part is always the whole file; an all-in-one PC88.rom (114688
	// bytes) adds N88, N80, N88_0-3 and DISK; a known ROM followed by FFh adds that ROM
	std::vector<Part> Identify(const uint8* p, size_t n);
	bool IdentifyFile(const char* path, std::vector<Part>* parts);

	// The parts of an all-in-one PC88.rom, as M88 places them (memory.cpp). n80 is built from two pieces
	bool SplitPC88(const uint8* p, size_t n, const char* role, std::vector<uint8>* out);
}
