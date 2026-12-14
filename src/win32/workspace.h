// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Workspace window, a window of its own for the docked windows, so docking never
//	changes the PC-8801 screen
// ---------------------------------------------------------------------------

#pragma once

#include "dockhost.h"

class DockClient;

namespace PC8801
{

class Workspace
{
public:
	Workspace();
	~Workspace();

	bool Init(HWND owner, HINSTANCE hinst, int number);	// number: 1 or 2 (Extra -> Workspace window 2)
	void Startup();						// at startup: open it again (with its windows) when it was open at exit
	void Open(bool use = true);			// create or show it; the windows that were in it come back (use: it's the last used)
	void Close();						// close it and the windows in it (they come back with it)
	void Unload();						// close it and forget it, for another layout in M88.ini (Extra -> Layouts)
	bool IsOpen() const { return hwnd && IsWindowVisible(hwnd); }
	// m88-custom: hidden while the main window is full screen (true), and back when it isn't (false).
	// Only one that was open is hidden; it still counts as open for M88.ini. Open shows it again at once
	void HideForFullScreen(bool hide);
	HWND GetHWnd() const { return hwnd; }

	void Dock(DockClient* c, int side, int group);	// put a window in a pane (opens the Workspace)
	void OnShown(DockClient* c);		// a window opened: back into its pane, if it was in one here
	void Tick();
	void Repaint();						// the theme changed
	DockHost* Host() { return IsOpen() ? &dock : 0; }	// its panes, while it's open
	void Save();						// at exit
	int Number() const { return number; }

	// The last used of the Workspace windows (activated, opened, or a window came into it): the title bar
	// menu's Dock items go there. Kept in [Workspace] DockTarget
	static Workspace* LastUsed() { return lastused; }
	static void LoadLastUsed(Workspace* list, int n);
	void MarkUsed();

private:
	static Workspace* lastused;

	static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
	LRESULT Message(UINT, WPARAM, LPARAM);
	void Paint();
	bool Create();

	// Its title row, drawn here as the main window's is: icon, title, the pane buttons, maximize and close
	enum { ti_icon, ti_pane, ti_max, ti_close };
	struct TitleItem { int kind, index; RECT rect; };
	bool TitleMessage(UINT msg, WPARAM wp, LPARAM lp, LRESULT* ret);
	int Scale(int v);
	int TitleHeight();
	void TitleLayout();
	const TitleItem* TitleItemAt(POINT clientpt);
	void PaintTitle(HDC dc);
	void InvalidateTitle();
	void SetTitleHot(int hot, int pressed);
	void TitleFonts();
	int PaneState();

	HWND hwnd;
	HWND owner;
	HINSTANCE hinst;
	int number;				// 1 or 2
	bool fshidden;			// m88-custom: hidden by HideForFullScreen
	std::string section;		// its M88.ini sections: [Workspace] [WorkspaceDock], [Workspace2] [Workspace2Dock]
	std::string docksection;
	std::string title;		// "Workspace", "Workspace 2"
	int usedcount;			// windows in it when last looked (one more: it was used)
	DockHost dock;
	bool loaded;			// its layout read (LoadLayout) since it was last opened
	int lastcount;		// windows in it when last drawn (the hint shows while there are none)
	std::vector<TitleItem> titleitems;
	int titlehot, titlepressed;	// the item under the mouse, the one pressed (-1: none)
	bool titleactive;
	int panestate;			// the pane buttons as last drawn (shown, has windows: 2 bits per side)
	HFONT titlefont, titleglyph;
	UINT titlefontdpi;
};

}
