// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Disk drives, a small window for the two drives: what's in each, buttons for
//	what the drive menus do, and the disks of the set that's in the drives, put in a drive with a click
// ---------------------------------------------------------------------------

#pragma once

#include "winmon.h"

namespace PC8801
{

class DiskDrives : public WinMonitor
{
public:
	enum { namelen = 128, titlelen = 96, labellen = 64, maxdisks = 60 };
	// What WinUI tells the window about each drive
	struct Drive
	{
		bool open;					// an image is open in the drive (it may be at No disk)
		bool in;					// a disk is in it
		bool wp;					// write-protected (header, file or "open read-only")
		bool busy;					// its lamp is on
		bool history;				// it has a file history
		int disk, ndisks;			// the disk in the drive among the set's disks, from 0 (-1: none)
		WCHAR name[namelen];		// the file (the zip, for a zip's disk), without its folder and extension
		WCHAR title[titlelen];		// the disk's name, as its menu shows it
	};
	// The disks of a set in the drives (an image, or all of a zip's): drive 1's, and drive 2's when it's another
	struct Group
	{
		bool used;
		int drive;					// the drive whose set it is
		int ndisks;
		int in[2];					// the disk in drive 1 / 2, from 0 (-1: none, or another set)
		WCHAR name[namelen];
		struct Disk
		{
			bool wp;
			WCHAR label[labellen];
		} disk[maxdisks];
	};
	struct State
	{
		Drive drive[2];
		Group group[2];
		bool swap;					// Drive 2 above Drive 1 (INI SwapDriveMenu)
		bool operator!=(const State& s) const { return memcmp(this, &s, sizeof(s)) != 0; }
	};
	typedef void (*Source)(void* ctx, State* s);			// (fills s from zero: State is compared byte by byte)
	enum What
	{
		a_open,			// the file dialog for drive
		a_nodisk,		// drive's No disk
		a_eject,		// drive's Eject
		a_history,		// drive's file history as a menu under rect (screen pixels)
		a_disk,			// put disk index of drive from's set in drive
		a_drop,			// put the file path in drive (-1: dropped off the drives)
		a_wp,			// drive's Write-protect (m88-custom)
	};
	typedef void (*Action)(void* ctx, What what, int drive, int from, int index, const RECT* rect, const char* path);

	DiskDrives();
	~DiskDrives();

	bool Init(Source src, Action act, void* ctx);
	bool DockIsDebug() { return false; }		// not one of the debug windows Alt+D hides

private:
	// What's under the mouse: a part of a drive card, or of a row of the disk list
	enum Part { p_none, p_name, p_open, p_nodisk, p_eject, p_history, p_row, p_chip1, p_chip2, p_card, p_wp };
	struct Hit
	{
		Part part;
		int drive;			// the card's drive, or the row's set's drive
		int index;			// the row's disk
		bool operator==(const Hit& h) const { return part == h.part && drive == h.drive && index == h.index; }
		bool operator!=(const Hit& h) const { return !(*this == h); }
	};
	struct Spot
	{
		RECT r;
		Hit hit;
	};
	enum { maxspots = 2 * 8 + 2 * maxdisks * 3 };

	void Start();
	void DrawMain(HDC, bool);
	BOOL DlgProc(HWND, UINT, WPARAM, LPARAM);
	Hit HitTest(LPARAM lp);
	bool Enabled(const Hit& h);
	void Track(HWND hdlg);
	void Do(HWND hdlg, const Hit& h);
	void AddSpot(const RECT& r, Part part, int drive, int index = 0);

	Source source;
	Action action;
	void* ctx;
	State state;			// as last drawn
	Spot spots[maxspots];	// what can be clicked, where it was last drawn (client pixels); later ones on top
	int nspots;
	Hit hover;				// under the mouse
	Hit pressed;			// the mouse went down on it, while it's held
	Hit open;				// its menu is open
	bool tracking;			// TrackMouseEvent is on, for WM_MOUSELEAVE
	int scroll;				// the disk list scrolled down by (pixels)
	int scrollmax;
	ULONG_PTR gdiplus;		// GDI+ (part of Windows), for the drawing
	struct Fonts;
	Fonts* fonts;			// its fonts, kept while the size stays
};

}
