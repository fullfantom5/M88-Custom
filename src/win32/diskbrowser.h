// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Disk browser, the disk images (.d88, .fdx, .zip, .7z) of one folder, to put in the
//	drives with a double click
// ---------------------------------------------------------------------------

#pragma once

#include "winmon.h"
#include <vector>
#include <string>

namespace PC8801
{

class DiskBrowser : public WinMonitor
{
public:
	// What the window asks WinUI (ui.cpp)
	enum How { insertreset = 0, drive1 = 1, drive2 = 2 };
	struct Host
	{
		void* ctx;
		// the file in each drive (the zip for a zip's disk; "" when empty), and whether its lamp is on
		void (*drives)(void* ctx, char path[2][MAX_PATH], bool busy[2]);
		// put path in the drives: insertreset as a drop does (drive 1, and the set's next disk in an
		// empty drive 2) and reset; drive1 / drive2 into that drive only, without a reset
		void (*insert)(void* ctx, const char* path, int how);
		// a modal dialog of ours is open (WinUI::SetGUIFlag)
		void (*gui)(void* ctx, bool on);
	};

	DiskBrowser();
	~DiskBrowser();

	bool Init(const Host& host);

	// The main loop translates the keys of messages for this window (WM_CHAR, and the IME's
	// composing, for the filter); the PC-8801's keys elsewhere stay untranslated
	bool TakesText(HWND h) { return h && h == GetWindowHandle(); }

	// not a debug window: Debug -> Windows -> Hide Debug Windows leaves it
	bool DockIsDebug() { return false; }

private:
	struct Entry
	{
		std::wstring name;		// the file's name
		std::wstring folded;	// lower case, half-width, katakana: what the filter matches
		ULONGLONG size;
		ULONGLONG time;			// last written (FILETIME)
		int type;				// t_d88, t_fdx, t_zip, t_7z
	};
	enum { t_d88, t_fdx, t_zip, t_7z };
	struct Listing;				// what the thread that reads the folder hands back

	void Start();
	void Stop();
	void UpdateText();
	void DrawMain(HDC, bool);
	BOOL DlgProc(HWND, UINT, WPARAM, LPARAM);

	void LoadSettings();
	void SaveSettings();
	void ChooseFolder();
	void Relist();					// read the folder again, on a thread
	void TakeListing(Listing* l);
	static DWORD WINAPI ListThread(void* p);
	void Watch(bool on);			// a thread that tells us when the folder changes
	static DWORD WINAPI WatchThread(void* p);

	void Refilter();				// shown[] from entries[] and the filter
	void Sort();
	void Select(int row, bool show = true);
	void Open(int row, bool menu);	// double click / Enter (menu: the right-click menu)
	bool Confirm(const Entry& e, int* how);
	bool MayGoInto(const Entry& e, int drive);
	std::string AnsiPath(const Entry& e);	// the path M88 opens ("" when it can't be named)
	std::wstring FullPath(const Entry& e);
	void Mounted();					// which entries are in the drives
	void AddText(const std::wstring& s);
	void PlaceIme();
	bool CaretOn();
	int RowAt(int x, int y);
	int Pad();
	void ScrollTo(int top);
	void OwnerFocus();

	Host host;
	std::wstring folder;			// the folder ("" when none chosen)
	bool folderok;					// it could be read
	bool listing;					// a read is under way
	std::vector<Entry> entries;		// every disk image in it
	std::vector<int> shown;			// the ones the filter leaves, in order
	std::wstring filter;
	std::wstring comp;				// what the IME is composing (shown after the filter, not yet in it)
	int caretx;						// where the filter's text ends (client pixels), for the IME's candidates
	DWORD caretsince;				// when the caret's blinking started over (focus, typing)
	bool caretdrawn;				// it was on in the last drawing
	BYTE leadbyte;					// the first byte of a double-byte WM_CHAR (the window is ANSI)
	bool bydate;					// newest first, rather than by name
	bool ask;						// ask before putting a disk in
	int sel;						// the selected row of shown[] (-1: none)
	int hoverrow;
	int top;						// the first row shown
	int generation;					// of Relist, so an old listing that comes late is dropped
	std::wstring mounted[2];		// the files in the drives, as full paths
	char mountedA[2][MAX_PATH];
	bool busy[2];

	// the layout as drawn: the list's area (client pixels), a row's height, the buttons
	int listx, listy, listw, listh, rowh, rows;
	RECT rfolder, rchange, rsort, rfilter, rthumb, rtrack;
	bool dragging;
	int dragoffset;
	DWORD lastclick;
	int lastclickrow;
	POINT lastclickpt;

	HANDLE watchthread, watchstop;

	ULONG_PTR gdiplus;
	struct Fonts;
	Fonts* fonts;
};

}
