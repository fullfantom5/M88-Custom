// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Quick buttons, a small window of large buttons for what's often wanted at
//	hand: RESET, CAPS, KANA, GRPH and Romaji input
// ---------------------------------------------------------------------------

#pragma once

#include "winmon.h"

namespace PC8801
{

class QuickButtons : public WinMonitor
{
public:
	enum Button { b_reset, b_caps, b_kana, b_grph, b_romaji, nbuttons, closed = nbuttons };	// (closed: the window closed, not a button)
	// What WinUI tells the window: the PC-8801's CAPS and KANA as the machine sees them
	struct State
	{
		bool caps;
		bool kana;
		bool grph;				// GRPH is down: held by a click here or on the Software keyboard, or on the PC
		bool romaji;			// Romaji input is on, which holds KANA on (the KANA button does nothing then)
		bool operator!=(const State& s) const { return caps != s.caps || kana != s.kana || grph != s.grph || romaji != s.romaji; }
	};
	typedef void (*Source)(void* ctx, State* s);
	typedef void (*Action)(void* ctx, int button);

	QuickButtons();
	~QuickButtons();

	bool Init(Source src, Action act, void* ctx);
	bool DockIsDebug() { return false; }		// not one of the debug windows Alt+D hides

private:
	void Start();
	void Stop();
	void DrawMain(HDC, bool);
	BOOL DlgProc(HWND, UINT, WPARAM, LPARAM);
	int HitTest(LPARAM lp);
	void Track(HWND hdlg);

	Source source;
	Action action;
	void* ctx;
	State state;			// as last drawn
	RECT rect[nbuttons];	// where each button was last drawn (client pixels)
	int hover;				// the button under the mouse (-1: none)
	int pressed;			// the button the mouse went down on, while it's held (-1: none)
	bool tracking;			// TrackMouseEvent is on, for WM_MOUSELEAVE
	ULONG_PTR gdiplus;		// GDI+ (part of Windows), for the drawing
	struct Fonts;
	Fonts* fonts;			// its fonts, kept while the size stays
};

}
