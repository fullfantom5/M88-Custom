// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Volume mixer, the volumes of Options' volume page as faders on a small mixing
//	console, each lit by what its part plays, with a mute for everything
// ---------------------------------------------------------------------------

#pragma once

#include "winmon.h"

namespace Gdiplus { class Graphics; }

namespace PC8801
{

class VolumeMixer : public WinMonitor
{
public:
	// the faders, in the order they're laid out: the sources, the rhythm sounds, then the master
	enum Fader { f_fm, f_ssg, f_adpcm, f_rhythm, f_beep, f_cd, f_bd, f_sd, f_top, f_hh, f_tom, f_rim, f_master, nfaders };
	enum { volmin = -40, volmax = 20 };		// dB, as Options: volmin is off
	enum { a_mute = nfaders };				// Action's fader for the MUTE button (value unused)
	struct FRect { float X, Y, Width, Height; };	// (a rectangle as GDI+'s RectF, without GDI+ here)

	// What WinUI tells the window, each time it's drawn
	struct State
	{
		int vol[nfaders];		// Config's volumes (dB)
		bool muted;				// Sound's mute
		bool opna;				// an OPNA (at 44h or A8h): ADPCM and the rhythm sounds exist (else they're dimmed)
		bool cd;				// a CD-ROM drive reading images (cdif.m88): CD audio exists (else it's dimmed)
		double level[nfaders];	// what each part plays now, after its fader (0-1, 48 dB); the master's is the output
	};
	typedef void (*Source)(void* ctx, State* s);
	typedef void (*Action)(void* ctx, int fader, int value);	// set a fader to value (dB), or a_mute: mute on/off

	VolumeMixer();
	~VolumeMixer();

	bool Init(Source src, Action act, void* ctx);
	bool DockIsDebug() { return false; }		// not one of the debug windows Alt+D hides

	static int Default(int fader) { return fader == f_ssg ? -3 : 0; }	// Options' Reset Source / Reset Rhythm

private:
	void Start();
	void DrawMain(HDC, bool);
	BOOL DlgProc(HWND, UINT, WPARAM, LPARAM);
	int HitFader(POINT pt);
	int HitButton(POINT pt);
	void Press(int button);
	int ValueAt(int fader, int y);
	void Set(int fader, int value);
	void Track(HWND hdlg);

	Source source;
	Action action;
	void* ctx;
	State state;			// as last drawn
	double shown[nfaders];	// the lights as drawn (they fall back slowly)
	double peak[nfaders];	// and their peak marks
	int peakhold[nfaders];

	// where things were last drawn (client pixels)
	struct Strip
	{
		RECT area;			// the whole strip: wheel and double-click anywhere on it
		RECT slot;			// the track's travel: volmax at top, volmin at bottom
		RECT knob;
	};
	Strip strip[nfaders];
	enum { b_mute, b_resetsources, b_resetdrums, nbuttons };	// MUTE, and RESET on the SOURCES and DRUMS cards
	RECT button[nbuttons];

	int hover;				// the fader under the mouse (-1: none)
	int hoverbutton;		// the button under it (-1: none)
	int drag;				// the fader being dragged (-1: none)
	int grab;				// where on the knob it was taken (pixels from its centre), so it doesn't jump
	int pressbutton;		// the button the mouse went down on and is held (-1: none)
	bool tracking;			// TrackMouseEvent is on, for WM_MOUSELEAVE
	ULONG_PTR gdiplus;		// GDI+ (part of Windows), for the drawing
	struct Fonts;
	Fonts* fonts;			// its fonts, kept while the size stays

	// the drawing: where everything goes, and two cached pictures (DrawMain)
	struct StripGeo
	{
		float x, swk, top, bottom, slottop, slotbottom, kh, kw, xc, tw, tt, tb;
		FRect tr;				// the track
	};
	struct Geo
	{
		float cw, ch, pad, gap, cpad, headh, valueh, labelh, sw;
		int fh;
		FRect card[3];
		StripGeo strip[nfaders];
	};
	struct Key				// what the cached pictures show
	{
		int w, h, fh;
		int vol[nfaders];
		int muted, opna, cd;
		int hover, hoverbutton, drag, pressbutton;
	};
	struct Bitmap32 { HBITMAP bmp; void* bits; int w, h; };
	Geo geo;
	Key cachekey;
	Bitmap32 base, idle;
	void Layout(HDC dc, int w, int h, int fh);
	void DrawBase(Gdiplus::Graphics& g);
	void DrawStrip(Gdiplus::Graphics& g, int f, double lv, double pk);
	bool Lit(int f, double& lv, double& pk);
	RECT StripRect(int f);
	static bool Make(Bitmap32& b, int w, int h);
	static void Free(Bitmap32& b);
};

}
