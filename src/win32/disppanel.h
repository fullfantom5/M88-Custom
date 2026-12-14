// ---------------------------------------------------------------------------
//	M88-Custom: Screen -> Display panel, the picture's settings (Display, Shader and the CRT and plasma
//	filters) as rows of buttons in a window that docks, in place of their Screen submenus
// ---------------------------------------------------------------------------

#pragma once

#include "winmon.h"
#include <vector>

namespace PC8801
{

class DisplayPanel : public WinMonitor
{
public:
	enum { maxshaders = 16, namelen = 48 };
	// What WinUI tells the panel: the settings as they are now (Config's values) and what can be set
	struct State
	{
		int canfilter;			// the screen is drawn with Direct3D 11 (the filters and shaders need it)
		int disp;				// Config::screendisplay
		int shadersel;			// 0: off, 1..: the preset in shaderlist[shadersel - 1]
		int scan, mask, pitch, sharp, bright, glow, breath, breathexp, vignette, cblur, plasmalv, plasmabg;
		int monitor;			// 0: 15 kHz, 1: 15 kHz without the even lines, 2: 24 kHz, 3: 24 kHz with them
		int no24k;				// 24 kHz can't be chosen (N80 mode is 15 kHz only)
		int rotate;				// Config::screenrotate: 0..3, 90 degrees clockwise each
		int nshaders;
		int shaderk[maxshaders];				// the presets in the list: their place in shaderlist
		WCHAR shadername[maxshaders][namelen];	// and their names
		bool operator!=(const State& s) const { return memcmp(this, &s, sizeof(s)) != 0; }
	};
	typedef void (*Source)(void* ctx, State* s);		// fills all of State (zeroed first)
	typedef void (*Action)(void* ctx, UINT command);	// the command its old Screen menu item sent (IDM_...)

	DisplayPanel();
	~DisplayPanel();

	bool Init(Source src, Action act, void* ctx);
	bool DockIsDebug() { return false; }		// not one of the debug windows Alt+D hides

private:
	struct Chip
	{
		RECT rect;			// client pixels, as last drawn
		UINT command;
		bool enabled;
	};

	void Start();
	void DrawMain(HDC, bool);
	BOOL DlgProc(HWND, UINT, WPARAM, LPARAM);
	int HitTest(LPARAM lp);
	void Track(HWND hdlg);
	void ScrollBy(int dy);

	Source source;
	Action action;
	void* ctx;
	State state;			// as last drawn
	std::vector<Chip> chips;
	int hover;				// the chip under the mouse (-1: none)
	int pressed;			// the chip the mouse went down on, while it's held (-1: none)
	bool tracking;			// TrackMouseEvent is on, for WM_MOUSELEAVE
	int scroll;				// pixels scrolled down
	int contenth;			// the height of all the rows, as last drawn
	ULONG_PTR gdiplus;		// GDI+ (part of Windows), for the drawing
	struct Fonts;
	Fonts* fonts;			// its fonts, kept while the size stays
};

}
