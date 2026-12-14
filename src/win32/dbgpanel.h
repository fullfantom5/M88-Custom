// ---------------------------------------------------------------------------
//	M88-Custom: Debug -> Debug Windows Panel, a button for each debug window, lit while it's open
// ---------------------------------------------------------------------------

#pragma once

#include "winmon.h"
#include <vector>

namespace PC8801
{

class DebugPanel : public WinMonitor
{
public:
	// WinUI answers which windows are open and does what a button does (the menu command id)
	typedef bool (*StateFn)(void* ctx, int id);
	typedef void (*CommandFn)(void* ctx, int id);

	DebugPanel();
	~DebugPanel();

	bool Init(StateFn state, CommandFn command, void* ctx);

	// it isn't one of the windows it opens: Hide Debug Windows leaves it open
	bool DockIsDebug() { return false; }

private:
	void UpdateText();
	void Start();
	void DrawMain(HDC, bool);
	BOOL DlgProc(HWND, UINT, WPARAM, LPARAM);

	// a button as last drawn, in client pixels; id 0 for one that does nothing now (- at the smallest size)
	struct Button { RECT r; int id; };
	int Hit(LPARAM lp);
	void Fit(HWND);

	StateFn state;
	CommandFn command;
	void* ctx;
	std::vector<Button> buttons;
	int hot;						// the button under the mouse (its index, -1 none)
	int pressed;					// the button held down (its index, -1 none)
	int needheight;					// the client height the last layout needed
	int fitsize;					// the character size the window was last fitted to (0: not yet)
	unsigned long long seen;		// the buttons' on/off as the last tick read: redrawn only when it changes
	unsigned long long States();
	ULONG_PTR gdiplus;				// GDI+ (part of Windows), for smooth shapes
};

}
