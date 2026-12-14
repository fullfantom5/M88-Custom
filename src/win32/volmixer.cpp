// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Volume mixer
// ---------------------------------------------------------------------------
//	The volumes of Options' volume page as faders on a small mixing console: SOURCES (FM, SSG, ADPCM,
//	RHYTHM, BEEP and CD, the CD-ROM drive's audio from cdif.m88), DRUMS (the six rhythm sounds) and MASTER, with a MUTE button under the master. A fader
//	runs from -40 dB (off) to +20 dB like Options' slider, and changing it is heard at once and kept
//	(Config, saved in M88.ini as Options' are). Drag a knob or click on a track; the wheel over a strip
//	moves it 1 dB a notch (Shift: 5); a double-click puts it back to Options' default (SSG -3, the
//	others 0), and RESET on the SOURCES and DRUMS cards does that for the card, as Options' Reset Source
//	and Reset Rhythm. MUTE silences everything without moving the master (Sound::SetMute), and isn't kept.
//
//	Each strip is lit by what its part plays now (the chips' state, as the Sound meter reads it,
//	after the strip's own fader), the master by the output itself: a bar beside the track that falls
//	back slowly with a peak mark, and a soft glow round the track. With no OPNA (at 44h or A8h) ADPCM and the
//	rhythm sounds are dimmed, but they still move; so is CD without a CD-ROM drive reading images.
//
//	A click doesn't take the focus from the main window (as Quick buttons), so the keys go on working.
//	It's a monitor window like the others: it stays open, docks and snaps, and Ctrl+wheel sizes it.
//	The cards sit side by side in one row.
//	Drawn with GDI+ (part of Windows) in the Sound meter's colours.

#include "headers.h"
#include "resource.h"
#include "volmixer.h"
#include "misc.h"
#include <math.h>

#include "gdipdraw.h"

using namespace PC8801;
using namespace Gdiplus;

namespace
{
	using GdipDraw::C;
	using GdipDraw::Mix;
	using GdipDraw::RoundRect;
	using GdipDraw::FillRound;
	using GdipDraw::DrawRound;

	// the Sound meter's colours
	const COLORREF bgtop = RGB(0x15, 0x17, 0x2c), bgbottom = RGB(0x08, 0x09, 0x15);
	const COLORREF cardtop = RGB(0x1b, 0x1e, 0x37), cardbottom = RGB(0x10, 0x12, 0x24), cardline = RGB(0x2a, 0x2e, 0x4c);
	const COLORREF track = RGB(0x0c, 0x0d, 0x1b), trackline = RGB(0x2a, 0x2e, 0x4c);
	const COLORREF textoff = RGB(0x5c, 0x62, 0x83), texton = RGB(0xe8, 0xea, 0xf6), textmid = RGB(0xb4, 0xba, 0xd8);
	const COLORREF keytop = RGB(0x3a, 0x40, 0x6a), keybottom = RGB(0x22, 0x26, 0x45), keyline = RGB(0x5a, 0x63, 0x9c);
	const COLORREF keyshadow = RGB(0x05, 0x06, 0x10);
	const COLORREF sand = RGB(0xf2, 0xc4, 0x6d), coral = RGB(0xf2, 0x77, 0x7a), peakcol = RGB(0xee, 0xe8, 0xff);
	const COLORREF white = RGB(0xff, 0xff, 0xff);

	const COLORREF fmcol = RGB(0x7a, 0xa8, 0xff), ssgcol = RGB(0x4f, 0xd6, 0xc0), adpcmcol = RGB(0xd0, 0x9c, 0xff);
	const COLORREF beepcol = RGB(0xa6, 0xe0, 0x6e), cdcol = RGB(0xf0, 0x8c, 0xd0);
	const COLORREF rhythmcol = RGB(0xf4, 0xb3, 0x6b), mastercol = RGB(0xff, 0xd8, 0x8a), mutecol = coral;

	const COLORREF accents[VolumeMixer::nfaders] =
	{
		fmcol, ssgcol, adpcmcol, rhythmcol, beepcol, cdcol,
		rhythmcol, rhythmcol, rhythmcol, rhythmcol, rhythmcol, rhythmcol,
		mastercol,
	};
	const WCHAR* const names[VolumeMixer::nfaders] =
	{
		L"FM", L"SSG", L"ADPCM", L"RHYTHM", L"BEEP", L"CD", L"BD", L"SD", L"TOP", L"HH", L"TOM", L"RIM", L"MASTER",
	};

	// the parts that exist only on an OPNA
	bool OpnaOnly(int f)
	{
		return f == VolumeMixer::f_adpcm || f == VolumeMixer::f_rhythm || (f >= VolumeMixer::f_bd && f <= VolumeMixer::f_rim);
	}

	// a part the machine hasn't got: dimmed
	bool Dimmed(int f, const VolumeMixer::State& s)
	{
		return (OpnaOnly(f) && !s.opna) || (f == VolumeMixer::f_cd && !s.cd);
	}

	void ValueText(int v, WCHAR* s)
	{
		if (v <= VolumeMixer::volmin)
			lstrcpyW(s, L"OFF");
		else
			wsprintfW(s, v > 0 ? L"+%d" : L"%d", v);
	}

	// the cards, and the faders on each
	struct Card { const WCHAR* title; int first, n; COLORREF accent; };
	const Card cards[3] =
	{
		{ L"SOURCES", VolumeMixer::f_fm, 6, fmcol },
		{ L"DRUMS", VolumeMixer::f_bd, 6, rhythmcol },
		{ L"MASTER", VolumeMixer::f_master, 1, mastercol },
	};
	const REAL masterw = 1.75f;		// the master strip is this many strips wide

	// (misc.h's Limit is for int)
	template <class T> T Clamp(T v, T hi, T lo) { return v > hi ? hi : v < lo ? lo : v; }
}

struct VolumeMixer::Fonts
{
	int s, ls;
	float probe;			// (the strip width the labels' size was found for)
	FontFamily family;
	Font label, value, head, button;
	Fonts(int h, int l)
	: s(h), ls(l), probe(-1), family(L"Segoe UI"),
	  label(&family, REAL(l), FontStyleRegular, UnitPixel),
	  value(&family, (std::max)(h * 0.92f, 8.0f), FontStyleBold, UnitPixel),
	  head(&family, (std::max)(h * 0.72f, 8.0f), FontStyleBold, UnitPixel),
	  button(&family, (std::max)(h * 0.64f, 7.0f), FontStyleBold, UnitPixel)
	{
	}
};

VolumeMixer::VolumeMixer()
: source(0), action(0), ctx(0), hover(-1), hoverbutton(-1), drag(-1), grab(0), pressbutton(-1), tracking(false),
  gdiplus(0), fonts(0)
{
	memset(&state, 0, sizeof(state));
	memset(strip, 0, sizeof(strip));
	memset(button, 0, sizeof(button));
	memset(&geo, 0, sizeof(geo));
	memset(&cachekey, 0, sizeof(cachekey));
	base.bmp = idle.bmp = 0, base.bits = idle.bits = 0, base.w = base.h = idle.w = idle.h = 0;
	for (int i = 0; i < nfaders; i++)
		shown[i] = peak[i] = 0, peakhold[i] = 0;
}

VolumeMixer::~VolumeMixer()
{
	Free(base);
	Free(idle);
	delete fonts;
	if (gdiplus)
		GdiplusShutdown(gdiplus);
}

bool VolumeMixer::Init(Source s, Action a, void* c)
{
	source = s, action = a, ctx = c;
	GdiplusStartupInput in;
	if (GdiplusStartup(&gdiplus, &in, 0) != Ok)
		gdiplus = 0;
	if (!WinMonitor::Init(MAKEINTRESOURCE(IDD_VOLMIXER), "MonitorVolumeMixer", 70, 13))	// (70: room for the BEEP and CD strips; was 50)
		return false;
	SetUpdateTimer(50);
	return true;
}

void VolumeMixer::Start()
{
	SetUpdateTimer(50);
}

int VolumeMixer::HitFader(POINT pt)
{
	for (int i = 0; i < nfaders; i++)
		if (PtInRect(&strip[i].area, pt))
			return i;
	return -1;
}

int VolumeMixer::HitButton(POINT pt)
{
	for (int i = 0; i < nbuttons; i++)
		if (PtInRect(&button[i], pt))
			return i;
	return -1;
}

// MUTE, or a card's RESET: its faders back to Options' defaults, as its Reset Source / Reset Rhythm
void VolumeMixer::Press(int b)
{
	if (b == b_mute)
	{
		if (action)
			action(ctx, a_mute, 0);
		return;
	}
	int first = b == b_resetsources ? f_fm : f_bd, last = b == b_resetsources ? f_cd : f_rim;
	for (int f = first; f <= last; f++)
		Set(f, Default(f));
}

// the value whose knob centre is at y
int VolumeMixer::ValueAt(int f, int y)
{
	const Strip& s = strip[f];
	int kh = s.knob.bottom - s.knob.top;
	int top = s.slot.top + kh / 2, bottom = s.slot.bottom - kh / 2;
	if (bottom <= top)
		return state.vol[f];
	double t = double(y - top) / (bottom - top);
	return Limit(int(floor(volmax - t * (volmax - volmin) + 0.5)), int(volmax), int(volmin));
}

void VolumeMixer::Set(int f, int v)
{
	v = Limit(v, int(volmax), int(volmin));
	if (v == state.vol[f])
		return;
	state.vol[f] = v;
	if (action)
		action(ctx, f, v);
	Update();
}

void VolumeMixer::Track(HWND hdlg)
{
	if (tracking)
		return;
	TRACKMOUSEEVENT t = { sizeof(t), TME_LEAVE, hdlg, 0 };
	tracking = TrackMouseEvent(&t) != FALSE;
}

BOOL VolumeMixer::DlgProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
	POINT pt = { short(LOWORD(lp)), short(HIWORD(lp)) };
	switch (msg)
	{
	case WM_INITDIALOG:
		{
			hover = drag = hoverbutton = pressbutton = -1;
			tracking = false;
			BOOL r = WinMonitor::DlgProc(hdlg, msg, wp, lp);
			ShowScrollBar(hdlg, SB_VERT, FALSE);
			return r;
		}

	case WM_TIMER:
		// the lights fall back slowly and keep a peak mark; redrawn only when something moved
		if (source)
		{
			State s;
			source(ctx, &s);
			bool changed = memcmp(s.vol, state.vol, sizeof(s.vol)) || s.muted != state.muted || s.opna != state.opna || s.cd != state.cd;
			if (drag >= 0)
				s.vol[drag] = state.vol[drag];		// (the drag's value, until it's let go)
			state = s;
			for (int i = 0; i < nfaders; i++)
			{
				double l = Clamp(s.level[i], 1.0, 0.0);
				double n = l >= shown[i] ? l : (std::max)(l, shown[i] - 0.035);
				if (n >= peak[i])
					peak[i] = n, peakhold[i] = 24;
				else if (peakhold[i] > 0)
					peakhold[i]--;
				else
					peak[i] = (std::max)(0.0, peak[i] - 0.02);
				if (fabs(n - shown[i]) > 0.001 || peak[i] > 0)
					changed = true;
				shown[i] = n;
			}
			if (changed)
				Update();
		}
		return TRUE;

	case WM_MOUSEACTIVATE:
		// a click on a floating window leaves the main window active, so the keys go on working
		if (LOWORD(lp) == HTCLIENT && !(GetWindowLongPtr(hdlg, GWL_STYLE) & WS_CHILD))
		{
			SetWindowLongPtr(hdlg, DWLP_MSGRESULT, MA_NOACTIVATE);
			return TRUE;
		}
		break;

	case WM_SETCURSOR:
		if (LOWORD(lp) == HTCLIENT)
		{
			POINT p;
			GetCursorPos(&p);
			ScreenToClient(hdlg, &p);
			if (HitButton(p) >= 0 || HitFader(p) >= 0)
			{
				SetCursor(LoadCursor(0, IDC_HAND));
				SetWindowLongPtr(hdlg, DWLP_MSGRESULT, TRUE);
				return TRUE;
			}
		}
		break;

	case WM_MOUSEMOVE:
		Track(hdlg);
		if (drag >= 0)
		{
			Set(drag, ValueAt(drag, pt.y - grab));
			return TRUE;
		}
		{
			int h = HitFader(pt);
			int hb = HitButton(pt);
			if (h != hover || hb != hoverbutton)
			{
				hover = h, hoverbutton = hb;
				Update();
			}
		}
		return TRUE;

	case WM_MOUSELEAVE:
		tracking = false;
		if (hover >= 0 || hoverbutton >= 0)
		{
			hover = hoverbutton = -1;
			Update();
		}
		return TRUE;

	case WM_LBUTTONDOWN:
		if (HitButton(pt) >= 0)
		{
			pressbutton = hoverbutton = HitButton(pt);
			SetCapture(hdlg);
			Update();
			return TRUE;
		}
		{
			int f = HitFader(pt);
			if (f < 0)
				return TRUE;
			const RECT& k = strip[f].knob;
			RECT grabarea = { k.left - 4, k.top - 4, k.right + 4, k.bottom + 4 };
			if (PtInRect(&grabarea, pt))
				grab = pt.y - (k.top + k.bottom) / 2;		// taken by the knob: it moves with the mouse
			else if (pt.y >= strip[f].slot.top - 2 && pt.y <= strip[f].slot.bottom + 2)
			{
				grab = 0;
				Set(f, ValueAt(f, pt.y));					// on the track: it jumps there
			}
			else
				return TRUE;								// the value or the label
			drag = hover = f;
			SetCapture(hdlg);
			Update();
		}
		return TRUE;

	case WM_LBUTTONDBLCLK:
		if (HitButton(pt) >= 0)
		{
			pressbutton = hoverbutton = HitButton(pt);		// (the second click of a double click: a click)
			SetCapture(hdlg);
			Update();
			return TRUE;
		}
		{
			int f = HitFader(pt);
			if (f >= 0)
				Set(f, Default(f));
		}
		return TRUE;

	case WM_LBUTTONUP:
		if (pressbutton >= 0)
		{
			int b = pressbutton;
			pressbutton = -1;
			ReleaseCapture();
			if (HitButton(pt) == b)
				Press(b);
			Update();
		}
		else if (drag >= 0)
		{
			drag = -1;
			ReleaseCapture();
			Update();
		}
		return TRUE;

	case WM_CAPTURECHANGED:
		if (pressbutton >= 0 || drag >= 0)
		{
			pressbutton = drag = -1;
			Update();
		}
		break;

	case WM_MOUSEWHEEL:
		// over a strip: 1 dB a notch (Shift: 5). Ctrl+wheel sizes the window, as in the other windows
		if (!(GET_KEYSTATE_WPARAM(wp) & MK_CONTROL))
		{
			POINT p = pt;
			ScreenToClient(hdlg, &p);
			int f = HitFader(p);
			if (f >= 0)
			{
				int notches = GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA;
				if (!notches)
					notches = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1 : -1;
				int step = (GET_KEYSTATE_WPARAM(wp) & MK_SHIFT) ? 5 : 1;
				Set(f, state.vol[f] + notches * step);
			}
			return TRUE;
		}
		break;
	}
	return WinMonitor::DlgProc(hdlg, msg, wp, lp);
}

// ---------------------------------------------------------------------------
//	Laid out and drawn every time, into the picture WinMonitor keeps
//
namespace
{
	// a speaker, with sound waves or (muted) a cross, in the box r
	void Speaker(Graphics& g, const RectF& r, bool muted, const Color& c)
	{
		REAL s = (std::min)(r.Width, r.Height);
		REAL x = r.X + (r.Width - s) / 2, y = r.Y + (r.Height - s) / 2;
		PointF body[6] =
		{
			PointF(x + s * 0.08f, y + s * 0.36f), PointF(x + s * 0.30f, y + s * 0.36f), PointF(x + s * 0.54f, y + s * 0.12f),
			PointF(x + s * 0.54f, y + s * 0.88f), PointF(x + s * 0.30f, y + s * 0.64f), PointF(x + s * 0.08f, y + s * 0.64f),
		};
		SolidBrush b(c);
		g.FillPolygon(&b, body, 6);
		Pen p(c, (std::max)(1.2f, s * 0.08f));
		p.SetStartCap(LineCapRound);
		p.SetEndCap(LineCapRound);
		if (muted)
		{
			g.DrawLine(&p, x + s * 0.68f, y + s * 0.34f, x + s * 0.94f, y + s * 0.66f);
			g.DrawLine(&p, x + s * 0.94f, y + s * 0.34f, x + s * 0.68f, y + s * 0.66f);
		}
		else
		{
			g.DrawArc(&p, x + s * 0.40f, y + s * 0.30f, s * 0.36f, s * 0.40f, -50, 100);
			g.DrawArc(&p, x + s * 0.34f, y + s * 0.14f, s * 0.60f, s * 0.72f, -50, 100);
		}
	}

	// a circular arrow (reset), in the box r
	void ResetIcon(Graphics& g, const RectF& r, const Color& c)
	{
		REAL s = (std::min)(r.Width, r.Height);
		REAL cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2, rad = s * 0.34f;
		Pen p(c, (std::max)(1.2f, s * 0.1f));
		p.SetStartCap(LineCapRound);
		p.SetEndCap(LineCapRound);
		g.DrawArc(&p, cx - rad, cy - rad, rad * 2, rad * 2, -60, 290);
		// the head, at the arc's start (-60 degrees), pointing back against the arc
		const REAL a = -60 * 3.14159265f / 180;
		REAL hx = cx + rad * cosf(a), hy = cy + rad * sinf(a);
		REAL tx = sinf(a), ty = -cosf(a);			// along the arc, backwards
		REAL nx = cosf(a), ny = sinf(a);			// out from the centre
		REAL hs = s * 0.24f;
		PointF head[3] =
		{
			PointF(hx + tx * hs, hy + ty * hs),
			PointF(hx + nx * hs * 0.75f, hy + ny * hs * 0.75f),
			PointF(hx - nx * hs * 0.75f, hy - ny * hs * 0.75f),
		};
		SolidBrush b(c);
		g.FillPolygon(&b, head, 3);
	}

	// a pill button (MUTE, RESET): lit in col while on, lighter under the mouse, darker while pressed
	enum Icon { i_speaker, i_speakermuted, i_reset };
	void Pill(Graphics& g, const RectF& mb, Icon icon, const WCHAR* text, const Font& font, bool on, bool hot, bool down, COLORREF col)
	{
		REAL bh = mb.Height, mrad = bh / 2;
		if (on)
		{
			SolidBrush glow(C(col, 45));
			FillRound(g, RectF(mb.X - 3, mb.Y - 3, mb.Width + 6, mb.Height + 6), mrad + 3, glow);
		}
		COLORREF t = on ? Mix(keytop, col, 120) : Mix(keytop, white, hot ? 18 : 0);
		COLORREF b = on ? Mix(keybottom, col, 70) : keybottom;
		if (down)
			t = b;
		LinearGradientBrush kb(PointF(0, mb.Y - 1), PointF(0, mb.Y + mb.Height + 1), C(t), C(b));
		FillRound(g, mb, mrad, kb);
		DrawRound(g, mb, mrad, C(on ? Mix(col, white, 60) : Mix(keyline, white, hot ? 40 : 0)), on ? 1.5f : 1.0f);
		Color ic = C(on ? white : hot ? texton : textmid);
		// the icon, and the text beside it when there's room
		RectF need;
		g.MeasureString(text, -1, &font, PointF(0, 0), &need);
		REAL is = bh * (icon == i_reset ? 0.7f : 0.62f);
		REAL space = bh * 0.14f;
		auto draw = [&](REAL x)
		{
			RectF ir(x, mb.Y + (bh - is) / 2, is, is);
			if (icon == i_reset)
				ResetIcon(g, ir, ic);
			else
				Speaker(g, ir, icon == i_speakermuted, ic);
		};
		if (mb.Width >= is + space + need.Width + bh * 0.5f)
		{
			REAL total = is + space + need.Width;
			REAL ix = mb.X + (mb.Width - total) / 2;
			draw(ix);
			StringFormat left;
			left.SetAlignment(StringAlignmentNear);
			left.SetLineAlignment(StringAlignmentCenter);
			left.SetFormatFlags(StringFormatFlagsNoWrap);
			SolidBrush tb(ic);
			g.DrawString(text, -1, &font, RectF(ix + is + space, mb.Y, need.Width + 2, bh), &left, &tb);
		}
		else
			draw(mb.X + (mb.Width - is) / 2);
	}

	// how wide a pill of height bh is with its icon and text
	REAL PillWidth(Graphics& g, const WCHAR* text, const Font& font, REAL bh)
	{
		RectF need;
		g.MeasureString(text, -1, &font, PointF(0, 0), &need);
		return bh * 0.7f + bh * 0.14f + need.Width + bh * 0.75f;
	}
}

namespace
{
	VolumeMixer::FRect FR(const RectF& r)
	{
		VolumeMixer::FRect f = { r.X, r.Y, r.Width, r.Height };
		return f;
	}

	RectF RF(const VolumeMixer::FRect& f)
	{
		return RectF(f.X, f.Y, f.Width, f.Height);
	}
}

// Where everything goes, from the window's size and the font: the cards side by side, the strips as wide
// as the window allows, and the fonts (the labels smaller when the widest, RHYTHM, doesn't fit in one)
void VolumeMixer::Layout(HDC dc, int cwi, int chi, int fh)
{
	Geo& o = geo;
	o.cw = REAL(cwi), o.ch = REAL(chi), o.fh = fh;
	o.pad = (std::max)(5.0f, fh * 0.45f), o.gap = (std::max)(4.0f, fh * 0.45f), o.cpad = (std::max)(4.0f, fh * 0.4f);
	o.headh = fh * 1.15f;
	o.valueh = fh * 1.05f, o.labelh = fh * 1.45f;
	REAL w = (std::max)(o.cw - o.pad * 2, 1.0f), h = (std::max)(o.ch - o.pad * 2, 1.0f);
	o.sw = (std::max)((w - o.gap * 2 - o.cpad * 6) / (cards[0].n + cards[1].n + masterw), REAL(fh));
	REAL x = o.pad;
	for (int c = 0; c < 3; c++)
	{
		REAL n = c == 2 ? masterw : REAL(cards[c].n);
		o.card[c] = FR(RectF(x, o.pad, n * o.sw + o.cpad * 2, h));
		x += o.card[c].Width + o.gap;
		for (int k = 0; k < cards[c].n; k++)
		{
			StripGeo& sg = o.strip[cards[c].first + k];
			RectF r = RF(o.card[c]);
			sg.swk = c == 2 ? masterw * o.sw : o.sw;
			sg.x = r.X + o.cpad + k * o.sw, sg.top = r.Y + o.cpad + o.headh;
			sg.bottom = r.Y + r.Height - o.cpad;
			sg.slottop = sg.top + o.valueh, sg.slotbottom = sg.bottom - o.labelh;
			sg.kh = Clamp(fh * 0.68f, (std::max)((sg.slotbottom - sg.slottop) * 0.18f, 5.0f), 5.0f);
			sg.kw = (std::min)(o.sw * 0.56f, (std::max)(fh * 1.8f, o.sw * 0.4f));
			sg.xc = sg.x + sg.swk / 2;
			sg.tw = (std::max)(4.0f, fh * 0.26f);
			sg.tt = sg.slottop + sg.kh / 2, sg.tb = sg.slotbottom - sg.kh / 2;
			sg.tr = FR(RectF(sg.xc - sg.tw / 2, sg.slottop + sg.kh * 0.25f, sg.tw, (sg.slotbottom - sg.slottop) - sg.kh * 0.5f));
		}
	}
	int fs = Limit(int((std::min)(fh * 0.74f, o.sw * 0.42f)), 64, 7), ls = fs;
	if (!fonts || fonts->s != fs || fonts->probe != o.sw)
	{
		Graphics g(dc);
		g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
		FontFamily fam(L"Segoe UI");
		Font probe(&fam, REAL(fs), FontStyleRegular, UnitPixel);
		RectF need;
		g.MeasureString(L"RHYTHM", -1, &probe, PointF(0, 0), &need);
		if (need.Width > o.sw * 0.98f && need.Width > 0)
			ls = Limit(int(fs * o.sw * 0.98f / need.Width), 64, 7);
		if (!fonts || fonts->s != fs || fonts->ls != ls)
		{
			delete fonts;
			fonts = new Fonts(fs, ls);
		}
		fonts->probe = o.sw;
	}
}

namespace
{
	void Formats(StringFormat& center, StringFormat& left)
	{
		center.SetAlignment(StringAlignmentCenter);
		center.SetLineAlignment(StringAlignmentCenter);
		center.SetFormatFlags(StringFormatFlagsNoWrap);
		center.SetTrimming(StringTrimmingNone);
		left.SetAlignment(StringAlignmentNear);
		left.SetLineAlignment(StringAlignmentCenter);
		left.SetFormatFlags(StringFormatFlagsNoWrap);
	}

	void Setup(Graphics& g)
	{
		g.SetSmoothingMode(SmoothingModeAntiAlias);
		g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
		g.SetPixelOffsetMode(PixelOffsetModeHalf);
	}
}

// What's around the tracks: the background, the cards with their titles and RESET, each strip's value
// and label, and MUTE under the master
void VolumeMixer::DrawBase(Graphics& g)
{
	const Geo& o = geo;
	int fh = o.fh;
	{
		LinearGradientBrush bg(PointF(0, -1), PointF(0, (std::max)(o.ch, 1.0f) + 1), C(bgtop), C(bgbottom));
		g.FillRectangle(&bg, RectF(0, 0, o.cw, o.ch));
	}
	StringFormat center, left;
	Formats(center, left);
	memset(button, 0, sizeof(button));
	for (int c = 0; c < 3; c++)
	{
		const Card& cd = cards[c];
		RectF r = RF(o.card[c]);
		REAL rad = (std::min)(fh * 0.6f, r.Width * 0.12f);
		bool dimcard = c == 1 && !state.opna;
		{
			LinearGradientBrush cb(PointF(0, r.Y - 1), PointF(0, r.Y + r.Height + 1), C(cardtop), C(cardbottom));
			FillRound(g, r, rad, cb);
			DrawRound(g, r, rad, C(cardline));
		}
		// the title, after a small dot of the card's colour; SOURCES and DRUMS have RESET at the right
		{
			REAL dot = (std::max)(3.0f, fh * 0.22f);
			REAL hy = r.Y + o.cpad + o.headh / 2;
			SolidBrush db(C(cd.accent, dimcard ? 90 : 230));
			g.FillEllipse(&db, r.X + o.cpad + 2, hy - dot / 2, dot, dot);
			REAL tx = r.X + o.cpad + dot + 6, tright = r.X + r.Width - o.cpad;
			if (c < 2)
			{
				int b = c == 0 ? b_resetsources : b_resetdrums;
				REAL bh = (std::max)(o.headh * 0.8f, 10.0f);
				RectF need;
				g.MeasureString(cd.title, -1, &fonts->head, PointF(0, 0), &need);
				REAL room = tright - (tx + need.Width + o.gap);
				REAL bw = (std::min)(PillWidth(g, L"RESET", fonts->button, bh), room);
				bw = (std::max)(bw, bh * 1.5f);					// (at least the icon)
				RectF pr(tright - bw, hy - bh / 2, bw, bh);
				button[b].left = LONG(pr.X), button[b].top = LONG(pr.Y);
				button[b].right = LONG(pr.X + pr.Width + 0.5f), button[b].bottom = LONG(pr.Y + pr.Height + 0.5f);
				Pill(g, pr, i_reset, L"RESET", fonts->button, false, hoverbutton == b, pressbutton == b && hoverbutton == b, cd.accent);
				tright = pr.X - o.gap / 2;
			}
			SolidBrush tb(C(dimcard ? textoff : Mix(cd.accent, textmid, 150)));
			g.DrawString(cd.title, -1, &fonts->head, RectF(tx, r.Y + o.cpad, (std::max)(tright - tx, 1.0f), o.headh), &left, &tb);
		}

		for (int k = 0; k < cd.n; k++)
		{
			int f = cd.first + k;
			const StripGeo& sg = o.strip[f];
			COLORREF accent = accents[f];
		bool dim = Dimmed(f, state);
			bool masteroff = f == f_master && state.muted;
			int alpha = dim ? 110 : 255;
			int v = state.vol[f];
			bool hot = (hover == f && drag < 0) || drag == f;

			Strip& st = strip[f];
			st.area.left = LONG(sg.x), st.area.top = LONG(sg.top), st.area.right = LONG(sg.x + sg.swk), st.area.bottom = LONG(sg.bottom);
			st.slot.left = LONG(sg.x), st.slot.right = LONG(sg.x + sg.swk);
			st.slot.top = LONG(sg.slottop), st.slot.bottom = LONG(sg.slotbottom);

			// the value
			WCHAR vs[16];
			if (masteroff)
				lstrcpyW(vs, L"MUTE");
			else
				ValueText(v, vs);
			SolidBrush vb(C(masteroff ? mutecol : hot ? Mix(accent, white, 170) : v <= volmin ? textoff : textmid, alpha));
			g.DrawString(vs, -1, &fonts->value, RectF(sg.x, sg.top, sg.swk, o.valueh), &center, &vb);

			// the label, or under the master its MUTE button
			RectF lab(sg.x, sg.slotbottom, sg.swk, o.labelh);
			if (f != f_master)
			{
				SolidBrush lb(C(dim ? textoff : Mix(accent, texton, 120)));
				g.DrawString(names[f], -1, &fonts->label, lab, &center, &lb);
			}
			else
			{
				// as high as RESET, as wide as its icon and text need (at most the card's width), centred
				REAL bh = (std::max)(o.headh * 0.8f, 10.0f);
				REAL bw = (std::min)(PillWidth(g, L"MUTE", fonts->button, bh), r.Width - o.cpad * 1.2f);
				RectF mb(r.X + (r.Width - bw) / 2, lab.Y + (o.labelh - bh) / 2 + 1, bw, bh);
				button[b_mute].left = LONG(mb.X), button[b_mute].top = LONG(mb.Y);
				button[b_mute].right = LONG(mb.X + mb.Width + 0.5f), button[b_mute].bottom = LONG(mb.Y + mb.Height + 0.5f);
				bool hotm = hoverbutton == b_mute;
				Pill(g, mb, state.muted ? i_speakermuted : i_speaker, L"MUTE", fonts->button, state.muted, hotm, pressbutton == b_mute && hotm, mutecol);
			}
		}
	}
}

// Whether a strip's light shows anything now (a glow, a bar or a peak): otherwise it's as in the cache
bool VolumeMixer::Lit(int f, double& lv, double& pk)
{
	const StripGeo& sg = geo.strip[f];
	bool dim = Dimmed(f, state);
	bool masteroff = f == f_master && state.muted;
	lv = masteroff ? 0 : shown[f];
	pk = masteroff ? 0 : peak[f];
	if (dim)
		return false;
	return lv > 0.02 || REAL(sg.tr.Height * lv) > 0.5f || pk > 0.02;
}

// A strip's track: its glow (lv), the track and its marks, the fill up to the knob, the light (lv) with its
// peak (pk), and the knob
void VolumeMixer::DrawStrip(Graphics& g, int f, double lv, double pk)
{
	const Geo& o = geo;
	const StripGeo& sg = o.strip[f];
	int fh = o.fh;
	COLORREF accent = accents[f];
	bool dim = Dimmed(f, state);
	bool masteroff = f == f_master && state.muted;
	int alpha = dim ? 110 : 255;
	int v = state.vol[f];
	bool hot = (hover == f && drag < 0) || drag == f;
	REAL kh = sg.kh, kw = sg.kw, xc = sg.xc, tw = sg.tw, tt = sg.tt, tb = sg.tb;
	REAL ky = tb - (tb - tt) * REAL(v - volmin) / REAL(volmax - volmin);
	RectF tr = RF(sg.tr);

	// a soft glow round the track while the part plays
	if (lv > 0.02 && !dim)
	{
		for (int i = 3; i >= 1; i--)
		{
			REAL gw = tw + i * tw * 1.1f;
			SolidBrush gb(C(accent, int(lv * 22)));
			FillRound(g, RectF(xc - gw / 2, tr.Y, gw, tr.Height), gw / 2, gb);
		}
	}
	SolidBrush trb(C(track));
	FillRound(g, tr, tw / 2, trb);
	DrawRound(g, tr, tw / 2, C(trackline, alpha));

	// marks: 0 dB brighter, every 10 dB faint
	for (int d = volmin + 10; d < volmax; d += 10)
	{
		REAL my = tb - (tb - tt) * REAL(d - volmin) / REAL(volmax - volmin);
		REAL ml = d == 0 ? tw * 2.2f : tw * 1.3f;
		Pen mp(C(d == 0 ? textmid : trackline, d == 0 ? 170 : 255), 1);
		g.DrawLine(&mp, xc - tw / 2 - 2 - ml, my, xc - tw / 2 - 2, my);
	}

	// the fill, from the bottom up to the knob
	if (v > volmin)
	{
		RectF fr(tr.X, ky, tr.Width, tr.Y + tr.Height - ky);
		COLORREF fc = masteroff ? textoff : accent;
		LinearGradientBrush fb(PointF(0, fr.Y - 1), PointF(0, fr.Y + fr.Height + 1), C(Mix(fc, white, 40), alpha), C(Mix(fc, track, 150), alpha));
		FillRound(g, fr, tw / 2, fb);
	}

	// the light: a bar on the right of the track, the part's colour through sand to coral, with its peak
	{
		REAL lw = (std::max)(3.0f, tw * 0.75f);
		RectF lr(xc + tw / 2 + (std::max)(3.0f, tw * 0.6f), tr.Y, lw, tr.Height);
		SolidBrush lb(C(track, 200));
		FillRound(g, lr, lw / 2, lb);
		REAL lh = REAL(lr.Height * lv);
		if (lh > 0.5f && !dim)
		{
			LinearGradientBrush gb(PointF(0, lr.Y + lr.Height + 1), PointF(0, lr.Y - 1), C(accent), C(coral));
			Color cols[3] = { C(accent), C(sand), C(coral) };
			REAL pos[3] = { 0, 0.72f, 1 };
			gb.SetInterpolationColors(cols, pos, 3);
			FillRound(g, RectF(lr.X, lr.Y + lr.Height - lh, lr.Width, lh), lw / 2, gb);
		}
		if (pk > 0.02 && !dim)
		{
			REAL py = REAL(lr.Y + lr.Height * (1 - pk));
			SolidBrush pb(C(peakcol, int(Clamp(pk * 1.6, 1.0, 0.25) * (peakhold[f] > 0 ? 255 : 150))));
			g.FillRectangle(&pb, RectF(lr.X - 1, py - 1, lr.Width + 2, 2));
		}
	}

	// the knob: a shadow, a body in the strip's colour, a lit line across it
	{
		RectF kr(xc - kw / 2, ky - kh / 2, kw, kh);
		Strip& st = strip[f];
		st.knob.left = LONG(kr.X), st.knob.top = LONG(kr.Y);
		st.knob.right = LONG(kr.X + kr.Width + 0.5f), st.knob.bottom = LONG(kr.Y + kr.Height + 0.5f);
		REAL krad = (std::min)(kh * 0.4f, fh * 0.35f);
		if (hot && !dim)
		{
			SolidBrush hg(C(accent, drag == f ? 70 : 40));
			FillRound(g, RectF(kr.X - 3, kr.Y - 3, kr.Width + 6, kr.Height + 6), krad + 3, hg);
		}
		SolidBrush sh(C(keyshadow, 200));
		FillRound(g, RectF(kr.X, kr.Y + 2, kr.Width, kr.Height), krad, sh);
		COLORREF t = Mix(keytop, accent, hot ? 70 : 34), b = Mix(keybottom, accent, hot ? 30 : 12);
		LinearGradientBrush kb(PointF(0, kr.Y - 1), PointF(0, kr.Y + kr.Height + 1), C(t, alpha), C(b, alpha));
		FillRound(g, kr, krad, kb);
		DrawRound(g, kr, krad, C(Mix(keyline, accent, hot ? 160 : 80), alpha));
		Pen line(C(masteroff ? textoff : Mix(accent, white, 90), alpha), (std::max)(1.2f, kh * 0.16f));
		line.SetStartCap(LineCapRound);
		line.SetEndCap(LineCapRound);
		g.DrawLine(&line, kr.X + kw * 0.2f, ky, kr.X + kw * 0.8f, ky);
	}
}

// the pixels a strip's light is redrawn in: its track's travel, across the strip (rounded the same way at
// both sides, so the strips side by side share an edge and never a pixel: one drawn twice would be
// lighter where it's see-through)
RECT VolumeMixer::StripRect(int f)
{
	const StripGeo& sg = geo.strip[f];
	RECT r = { LONG(floor(sg.x + 0.5f)), LONG(floor(sg.slottop)), LONG(floor(sg.x + sg.swk + 0.5f)), LONG(ceil(sg.slotbottom)) };
	return r;
}

bool VolumeMixer::Make(Bitmap32& b, int w, int h)
{
	Free(b);
	if (w <= 0 || h <= 0)
		return false;
	BITMAPINFO bi;
	memset(&bi, 0, sizeof(bi));
	bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
	bi.bmiHeader.biWidth = w;
	bi.bmiHeader.biHeight = -h;
	bi.bmiHeader.biPlanes = 1;
	bi.bmiHeader.biBitCount = 32;
	bi.bmiHeader.biCompression = BI_RGB;
	b.bmp = CreateDIBSection(0, &bi, DIB_RGB_COLORS, &b.bits, 0, 0);
	if (!b.bmp)
		return false;
	b.w = w, b.h = h;
	return true;
}

void VolumeMixer::Free(Bitmap32& b)
{
	if (b.bmp)
		DeleteObject(b.bmp);
	b.bmp = 0, b.bits = 0, b.w = b.h = 0;
}

// ---------------------------------------------------------------------------
//	Drawn into the picture WinMonitor keeps. Two cached pictures: what's round the tracks (base), and
//	that with every strip drawn unlit (idle); both are made again only when the size, the font, a fader,
//	the mute, the mouse's place or the OPNA change. A frame is the idle picture with each strip that's lit
//	now drawn again over its own part of the base
//
void VolumeMixer::DrawMain(HDC dc, bool)
{
	HWND hwnd = GetHWnd();
	RECT cr;
	int fh = GetFontHeightPx();
	if (!gdiplus || !hwnd || !GetClientRect(hwnd, &cr) || fh <= 0)
	{
		WinMonitor::DrawMain(dc, true);
		return;
	}
	Layout(dc, cr.right, cr.bottom, fh);

	Key key;
	memset(&key, 0, sizeof(key));
	key.w = cr.right, key.h = cr.bottom, key.fh = fh;
	memcpy(key.vol, state.vol, sizeof(key.vol));
	key.muted = state.muted, key.opna = state.opna, key.cd = state.cd;
	key.hover = hover, key.hoverbutton = hoverbutton, key.drag = drag, key.pressbutton = pressbutton;
	HDC mem = CreateCompatibleDC(dc);
	if (!base.bmp || !idle.bmp || memcmp(&key, &cachekey, sizeof(key)))
	{
		if (!Make(base, cr.right, cr.bottom) || !Make(idle, cr.right, cr.bottom))
		{
			DeleteDC(mem);
			return;
		}
		HGDIOBJ old = SelectObject(mem, base.bmp);
		{
			Graphics g(mem);
			Setup(g);
			DrawBase(g);
		}
		GdiFlush();
		memcpy(idle.bits, base.bits, size_t(cr.right) * cr.bottom * 4);
		SelectObject(mem, idle.bmp);
		{
			Graphics g(mem);
			Setup(g);
			for (int f = 0; f < nfaders; f++)
				DrawStrip(g, f, 0, 0);
		}
		SelectObject(mem, old);
		cachekey = key;
	}

	HGDIOBJ old = SelectObject(mem, idle.bmp);
	BitBlt(dc, 0, 0, cr.right, cr.bottom, mem, 0, 0, SRCCOPY);
	SelectObject(mem, base.bmp);
	bool any = false;
	for (int f = 0; f < nfaders; f++)
	{
		double lv, pk;
		if (!Lit(f, lv, pk))
			continue;
		RECT r = StripRect(f);
		BitBlt(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, mem, r.left, r.top, SRCCOPY);
		any = true;
	}
	SelectObject(mem, old);
	DeleteDC(mem);
	if (!any)
		return;
	Graphics g(dc);
	Setup(g);
	for (int f = 0; f < nfaders; f++)
	{
		double lv, pk;
		if (!Lit(f, lv, pk))
			continue;
		// (with the strips each side, in order, as their marks can reach into this one's part)
		RECT r = StripRect(f);
		g.SetClip(Rect(r.left, r.top, r.right - r.left, r.bottom - r.top));
		for (int k = (std::max)(f - 1, 0); k <= (std::min)(f + 1, nfaders - 1); k++)
		{
			Lit(k, lv, pk);
			DrawStrip(g, k, lv, pk);
		}
	}
}
