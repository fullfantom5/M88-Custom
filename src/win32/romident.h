// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	Extra -> Find BIOS Files: which PC-8801 ROM dumps a folder or files hold (zip and 7z archives
//	included), by their hashes (romdb), and which machine presets they complete
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------

#pragma once

#include "romdb.h"
#include <string>
#include <vector>

class RomIdentDialog
{
public:
	RomIdentDialog();
	~RomIdentDialog();

	// biosdir: the shared ROM folder; the presets' own are its subfolders (bios\<id>\)
	void Show(HINSTANCE hinst, HWND parent, const char* biosdir);

	// the rows of the grid: the ROM names M88 reads
	static const int nroles = 12;
	static const char* const roles[nroles];
	// then the boot test (bootrow), and the PC-8001mkII SR's ROMs, which no preset needs, shown as M88 reads
	// them (nothing found is installed for them): a heading, FONT80SR.rom, N80_2.rom, N80_3.rom
	static const int nextras = 4;
	static const char* const extras[nextras];
	static const int bootrow = nroles, firstextra = nroles + 1, nrows = firstextra + nextras;

	// the preset ids whose folders got ROMs (Install), for the caller to read them again
	std::vector<std::string> touched;

	// read as soon as it opens (the welcome window: the shared folder of an old layout)
	std::vector<std::wstring> startpaths;

	// a ROM folder's CRC.txt. notes: "# <text>" lines about a ROM, kept while the file's SHA-1 is the same
	static bool WriteCRCList(const std::string& dir, const std::vector<std::pair<std::string, std::string>>& notes);

private:
	// a file that holds a known ROM, or looks like a ROM
	struct Found
	{
		std::wstring path;			// the file
		std::wstring inner;			// its name in the archive, when path is one
		uint32 size;
		std::vector<RomDB::Part> parts;
	};

	// what M88 reads for one ROM of one preset
	struct Installed
	{
		std::string path;			// "" when there's none
		RomDB::Part part;			// what it is (part.known: in the table)
	};

	// sstandin: another model's dump of a support ROM (DISK, KANJI1/2, JISYO, CDBIOS), installed, or found
	// to fill a gap; soptional: FONT.rom where KANJI1.rom has the font
	enum State { snone, smissing, soptional, sother, sstandin, sfound, sok };
	enum Boot { bnone, bok, bfail, bcant, bpartial };		// bcant: M88 keeps the power off; bpartial: boots, a ROM missing

	INT_PTR DlgProc(HWND, UINT, WPARAM, LPARAM);
	static INT_PTR CALLBACK DlgProcGate(HWND, UINT, WPARAM, LPARAM);
	void Init(HWND hdlg);
	void Layout();
	void ReadInstalled();
	void FillGrid();			// also fills the cache below: call it after anything that changes a cell
	std::vector<State> cells;	// CellState of every cell (role * models + model), as FillGrid last saw it
	bool caninstall = false;	// a found or stand-in cell has a file to install
	std::vector<std::wstring> celltext;	// the cells' texts (row * models + model; the last row: boot test), for GridDraw
	std::vector<int> colw;		// the grid's column widths, read at the start of each paint
	std::wstring statustext;	// the status line as last set (not set again when the same)
	void AddRows(size_t from);
	void ShowStatus();
	void ShowCell(int row, int col);
	// foundindex, sha1: for sfound, the file found and the dump in it
	State CellState(int role, int model, int* foundindex, std::string* sha1 = 0) const;
	LRESULT GridDraw(NMLVCUSTOMDRAW* cd);
	void AddFolder();
	void AddFiles();
	void Install();
	void BootTestAll();
	void UseFor(int row, POINT at);
	// the ROMs a preset would read after Install: the dumps found (stand-ins when on), else what it reads now
	// (withfound false: what it reads now)
	std::vector<std::vector<uint8>> CollectSet(int model, bool withfound = true);
	std::vector<int> SplitRoles(int model, const std::vector<int>& written, bool* retire);
	// the boot test of such a set
	Boot TestSet(int model, const std::vector<std::vector<uint8>>& set, std::string* report);
	// writes ROMs into a preset's folder: a file replaced is kept as .old; a PC88.rom that would hide
	// them is split into files first
	struct Note { int role; std::string text; };
	int WriteROMs(int model, const std::vector<std::pair<int, std::vector<uint8>>>& roms, const std::vector<Note>& notes, std::wstring* failed);
	static bool ReadDump(const Found& f, const std::string& sha1, std::vector<uint8>* out);
	void Queue(const std::wstring& path);
	void Stop();

	static unsigned __stdcall ThreadEntry(void* arg);
	void Scan();
	void ScanPath(const std::wstring& path);
	void ScanFile(const std::wstring& path, unsigned __int64 size);
	void Take(const std::wstring& path, const std::wstring& inner, const std::wstring& name, const uint8* p, size_t n);

	HWND hdlg;
	HWND grid, files;
	HFONT gridfont;
	std::string biosdir;
	std::vector<std::vector<Installed>> installed;	// [model][role]
	// [model][extra]: what M88 reads of the optional ROMs (the first is the heading's)
	struct Extra
	{
		int state = 0;				// 0 none, 1 a known dump of that ROM, 2 another file
		std::wstring paths;			// the files, for the line under the grid
	};
	std::vector<std::vector<Extra>> extra;
	std::vector<int> boot;			// [model]: Boot, empty when not tested (since the last change)
	std::vector<std::string> bootreport;
	size_t shown;					// found[] rows in the files list
	std::vector<std::pair<int, int>> rowmap;	// files list row: found[] index, part index (-1: no single ROM)
	bool standins;					// fill gaps with stand-ins

	// shared with the scanning thread, under cs
	CRITICAL_SECTION cs;
	HANDLE thread;
	bool running;					// the thread is taking from the queue
	volatile bool stop;
	std::vector<std::wstring> queue;
	std::vector<Found> found;
	std::wstring current;			// the file being read
	std::wstring lasterror;
	uint looked;					// files looked at
	int errors;
	int minw, minh;					// the dialog's smallest size
};
