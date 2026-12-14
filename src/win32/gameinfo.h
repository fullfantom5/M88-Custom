// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Game info, what the game database knows of the disks in the drives
// ---------------------------------------------------------------------------

#pragma once

#include "winmon.h"
#include "gamedb.h"
#include <vector>

namespace PC8801
{

class GameInfo : public WinMonitor
{
public:
	enum { ndrives = 2 };
	// What WinUI tells the window: the disks in the drives (hashed when they went in) and the machine's
	// settings, to compare with what a game needs
	struct Drive
	{
		int present;			// a disk is in the drive
		int hashed;				// crc32 and size are known
		char file[MAX_PATH];	// the image file's name (no folder)
		char source[MAX_PATH];	// the archive it came from, no folder ("" for a plain image)
		char d88name[20];		// the name in its D88 header
		int index, ndisks;		// which disk of the image file, of how many
		uint32 crc32, size;		// of this disk's own bytes
		char sha1[41];			// their SHA-1, hex
		char content[41];		// the disk's content hash (GameDB::ContentHash), hex; "": not a D88
		uint32 ocrc32, osize;	// the disk as it is in its archive, when its working copy has changed (osize 0: not known)
		char osha1[41], ocontent[41];
	};
	struct State
	{
		Drive drive[ndrives];
		Drive tape;				// the tape in the tape recorder (index 0 of 1, no D88 name)
		int basicmode;			// Config::basicmode
		int clock;				// Config::clock (40 = 4 MHz, 80 = 8 MHz)
		int canrestore;			// Restore my settings can put back what Apply changed
		int romsmodes;			// the BASIC modes (GameDB::mode_ bits) the ROMs in use have; 0: not known (the shared bios folder)
		int roms8001;			// the PC-8001 modes (GameDB::mode_n80, mode_n80sr) whose ROMs are there
		int romsswap;			// they are a PC-8801's or mkII's, and Apply can swap them: 1 for the SR's, 2 for the FH's (8 MHz)
		wchar_t romsname[40];	// the model they are from
		bool operator!=(const State& s) const { return memcmp(this, &s, sizeof(s)) != 0; }
	};
	typedef void (*Source)(void* ctx, State* s);		// fills all of State (zeroed first)
	enum { a_apply, a_restore };
	typedef void (*Action)(void* ctx, int action, int basicmode, int clock);	// clock 0: leave it

	GameInfo();
	~GameInfo();

	bool Init(Source src, Action act, void* ctx);
	bool DockIsDebug() { return false; }		// not one of the debug windows Alt+D hides

private:
	enum { sc_mock = 0x1200 };		// the title bar menu's samples (sc_mock + 16 * GameDB::mock_...)
	enum { c_apply, c_restore, c_copy };
	struct Chip
	{
		RECT rect;			// client pixels, as last drawn
		int kind;			// c_...
		int drive;
		int basicmode, clock;	// c_apply: what to set
		bool enabled;
	};

	void Start();
	void DrawMain(HDC, bool);
	BOOL DlgProc(HWND, UINT, WPARAM, LPARAM);
	int HitTest(LPARAM lp);
	void Track(HWND hdlg);
	void ScrollBy(int dy);
	void Click(HWND hdlg, const Chip& c);
	void CheckMock();

	Source source;
	Action action;
	void* ctx;
	State state;			// as last drawn
	std::vector<Chip> chips;
	int hover;				// the chip under the mouse (-1: none)
	int pressed;			// the chip the mouse went down on, while it's held (-1: none)
	bool tracking;			// TrackMouseEvent is on, for WM_MOUSELEAVE
	int scroll;				// pixels scrolled down
	int contenth;			// the height of all the cards, as last drawn
	uint32 copied;			// the CRC32 last copied, shown as "Copied" on its button
	ULONG_PTR gdiplus;		// GDI+ (part of Windows), for the drawing
	struct Fonts;
	Fonts* fonts;			// its fonts, kept while the size stays
};

}
