// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Shortcuts, a window listing M88's shortcut keys, mouse actions and drops,
//	as they work with the current settings
// ---------------------------------------------------------------------------

#pragma once

#include "winmon.h"
#include <vector>

namespace PC8801
{

class ShortcutsWindow : public WinMonitor
{
public:
	enum Group { g_window, g_keys, g_snapshot, g_mouse, g_drop, g_debugger, g_debugwin, g_floating, ngroups };
	struct Item
	{
		int group;
		char keys[48];			// "Alt+Enter": the parts drawn as keycaps, "+" between them; " / " for alternatives
		char what[96];			// what it does
		bool off;				// it does nothing with the current settings (drawn dim)
	};
	// What WinUI tells the window, each time it's drawn (WinUI::ShortcutsSource)
	struct Data
	{
		enum { maxitems = 64 };
		Item item[maxitems];
		int n;
		bool appkey;			// Configure's "Apps key for shortcuts": the Alt shortcuts are Apps+ ones
		void Add(int group, const char* keys, const char* what, bool off = false);
	};
	typedef void (*Source)(void* ctx, Data* d);

	ShortcutsWindow();
	~ShortcutsWindow();

	bool Init(Source src, void* ctx);

private:
	void UpdateText();
	void Start();
	void DrawMain(HDC, bool);
	BOOL DlgProc(HWND, UINT, WPARAM, LPARAM);
	int Pad();

	Source source;
	void* ctx;
	Data* data;
	Data* seen;				// what the last tick read: redrawn only when it changes
	Data* probe;			// (read into this, to compare)
	ULONG_PTR gdiplus;		// GDI+ (part of Windows), for the drawing
	struct Fonts;
	Fonts* fonts;			// its fonts, kept while the size stays
	int scroll;				// how far the wheel has scrolled it (pixels)
	int contenth;			// how tall it all was when last drawn (pixels)
};

}
