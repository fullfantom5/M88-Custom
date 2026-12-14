// ---------------------------------------------------------------------------
//	M88-Custom: the game database as M88 reads it, for Extra -> Game info.
//	Lookup reads gamedb.json from M88's folder: d88scanner's export (File -> Export for M88...; its
//	docs/m88-gamedb.md has the format), read again whenever the file changes. A disk is found by the
//	CRC32 and size of its own bytes (its slice of a D88 that holds several), checked with SHA-1, and
//	failing that by its content hash, which leaves the D88 header out. A game that saves changes both:
//	such a disk is found by gamedb-saved.json, M88's own notes next to gamedb.json of what a disk it knew has
//	become (Remember), or, from a zip or 7z, by the disk as it still is in there. The Game info window's title bar
//	menu can still put sample records in its place, to try the window out without a database.
// ---------------------------------------------------------------------------

#pragma once

#include "types.h"
#include <string>
#include <vector>

namespace GameDB
{
	// how a disk was found
	enum Match
	{
		m_none,			// not in the database
		m_exact,		// the same bytes as the database's disk
		m_header,		// the same tracks and sectors, but a different D88 header (its name or write-protect flag)
		m_saved,		// a copy of the database's disk that a game has saved into
	};

	// what the lookup knows of a disk: its hashes and where it came from
	struct Key
	{
		uint32 crc32;			// of this disk's own bytes (its slice of a D88 that holds several)
		uint32 size;
		std::string sha1;		// of the same bytes, lowercase hex ("": not known)
		std::string content;	// its content hash (ContentHash; "": not a D88)
		int index;				// which disk of its image file (0..)
		int ndisks;				// how many the image file holds
		// the same disk as it is in its archive, when the working copy has changed (osize 0: not known)
		uint32 ocrc32, osize;
		std::string osha1, ocontent;
		std::string d88name;	// the name in its D88 header
		std::string file;		// the image file's name (no folder)
		Key() : crc32(0), size(0), index(0), ndisks(0), ocrc32(0), osize(0) {}
	};

	// the BASIC modes a game runs in, as bits of Record::modes
	// (N80 and N80SR are the PC-8001mkII's and mkII SR's: no PC-8801 has them, M88 runs them with N80_2.rom, N80_3.rom)
	enum { mode_n = 1, mode_v1s = 2, mode_v1h = 4, mode_v2 = 8, mode_n80 = 16, mode_n80sr = 32,
		   mode_pc8801 = 15, mode_pc8001 = mode_n80 | mode_n80sr };
	int ModeBit(int basicmode);		// the bit for a Config::BASICMode

	struct Record
	{
		std::wstring title;			// Japanese title, as on the box
		std::wstring reading;		// romanized
		std::wstring publisher, developer, year, genre;
		std::wstring price;			// e.g. 7,800 yen, with the yen sign
		int diskno, disks;			// this disk is diskno of disks (1..)
		std::vector<std::wstring> setlabels;	// every disk of the set, by number ("A: Program")
		std::wstring platform;		// the machines it runs on: minimum model, or later, except, also
		std::wstring hardware;		// what else it needs or can use
		int modes;					// the BASIC modes it runs in (mode_ bits); 0: any
		int basicmode;				// the Config::BASICMode Apply sets: the newest of modes; -1: any
		int clock;					// the clock it needs (Config::clock: 40 = 4 MHz, 80 = 8 MHz); 0: any
		std::wstring save;			// how it saves
		std::wstring launch;		// how to start it
		std::wstring notes;			// other notes for the player
		std::wstring protection;	// copy protection notes
		std::wstring dump;			// dump status
		std::wstring savedof;		// m_saved: what it's a saved copy of
		bool tape;					// a release on tape
		std::wstring tapefiles;		// the programs on the tape, a line each
		Record() : diskno(0), disks(0), modes(0), basicmode(-1), clock(0), tape(false) {}
	};

	// the samples, chosen in the window's title bar menu
	enum
	{
		mock_off,			// no samples: the real lookup in gamedb.json
		mock_exact,			// a three-disk adventure, matched exactly
		mock_header,		// the same, its D88 header changed
		mock_saved,			// the same, a copy it saved into
		mock_unknown,		// not in the database
		mock_settings,		// a game that needs V1S mode and 4 MHz
		mock_count
	};
	extern const char* const mocknames[mock_count];		// the menu's names
	void SetMock(int m);
	int GetMock();

	// looks a disk up; empty is true for a drive with no disk (only the samples fill it)
	Match Lookup(const Key& k, bool empty, Record* r);

	// the disk is in the database, whatever samples are chosen
	bool Known(const Key& k);

	// A game saved into the disk before, and it's now after: noted in gamedb-saved.json when before is known
	// (after.file names it there). The last few states of each disk are kept, so a backup of a save is found too
	enum Noted { n_no, n_done, n_failed };		// nothing to note; noted; the file can't be read or written
	Noted Remember(const Key& before, const Key& after);

	// gamedb.json as last read: how many releases (-1: not there or unreadable), and a line saying so
	int Releases();
	std::wstring Status();

	// hashes of one disk's bytes, as gamedb.json gives them: SHA-1, and the content hash (for a D88
	// disk; "" otherwise): SHA-1 over every track's number and its sectors' C, H, R, N, data length and
	// data, so a new name or write-protect flag in the header doesn't change it
	std::string Sha1(const uint8* p, size_t n);
	std::string ContentHash(const uint8* p, size_t n);
	// a tape's content hash: SHA-1 of the bytes it holds (a .cmt is them; a T88's DATA tags hold them);
	// "" for a file that is neither (cmt: the file is a .cmt)
	std::string TapeContentHash(const uint8* p, size_t n, bool cmt);
}
