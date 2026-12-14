// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Quick buttons
// ---------------------------------------------------------------------------
//	Five large buttons: RESET (as Control -> Reset, so "ask before reset" still asks), CAPS, KANA, GRPH and ROMAJI.
//	CAPS and KANA show the machine's CAPS and KANA as it sees them, whichever way they were turned on
//	(the PC's Caps Lock / Scroll Lock, Input -> Caps lock / Kana lock, the Software keyboard, F12 as CapsLock), with a light
//	that's on while they are, and a click turns them the other way (WinKeyIF::FlipCaps / FlipKana).
//	GRPH holds the PC-8801's GRPH down until it's clicked again (the same hold as the Software keyboard's
//	GRPH locked), so GRPH with a key can be typed on the PC; closing the window lets it go.
//	While Romaji input is on it holds KANA on, and the KANA button is dimmed. ROMAJI is Input -> Romaji
//	input (so the menu's check and the status message follow), lit while it's on.
//
//	A click doesn't take the focus from the main window (WM_MOUSEACTIVATE, as the Software keyboard
//	does): the PC-8801 reads the keyboard only while the main window is active, so the keys go on
//	working. It's a monitor window like Shortcuts: it stays open, docks and snaps, and Ctrl+wheel sizes
//	it. The buttons sit in a row, a column, three by two or two by three, whichever makes them larger
//	(ROMAJI takes the cell left over), and fill the
//	window. Drawn with GDI+ (part of Windows) in the Sound meter's colours.

#include "headers.h"
#include "resource.h"
#include "quickbtn.h"
#include "misc.h"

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
	const COLORREF cardline = RGB(0x2a, 0x2e, 0x4c);
	const COLORREF textoff = RGB(0x5c, 0x62, 0x83), texton = RGB(0xe8, 0xea, 0xf6), textmid = RGB(0xb4, 0xba, 0xd8);
	const COLORREF keytop = RGB(0x2c, 0x31, 0x55), keybottom = RGB(0x1f, 0x23, 0x40), keyline = RGB(0x4c, 0x54, 0x88);
	const COLORREF keyshadow = RGB(0x0a, 0x0b, 0x18);
	const COLORREF white = RGB(0xff, 0xff, 0xff);

	const COLORREF accents[QuickButtons::nbuttons] =
	{
		RGB(0xf2, 0x77, 0x7a),		// RESET: coral
		RGB(0x3d, 0xd6, 0xb5),		// CAPS: teal
		RGB(0xf4, 0xb3, 0x6b),		// KANA: apricot
		RGB(0x6b, 0xb4, 0xf7),		// GRPH: sky blue
		RGB(0xa9, 0x8e, 0xf7),		// ROMAJI: violet
	};
}

// the fonts at a label height (pixels): the labels in Segoe UI, and KANA's kana label in a Japanese UI font
// (GDI+ doesn't fall back to another font for characters the font lacks)
struct QuickButtons::Fonts
{
	int lh;
	FontFamily family, jfamily;
	bool hasj;
	Font label, sub, jlabel;
	Fonts(int h)
	: lh(h), family(L"Segoe UI"), jfamily(L"Meiryo UI"), hasj(jfamily.IsAvailable() != FALSE),
	  label(&family, REAL(h), FontStyleBold, UnitPixel), sub(&family, (std::max)(h * 0.5f, 10.0f), FontStyleBold, UnitPixel),
	  jlabel(hasj ? &jfamily : &family, REAL(h), FontStyleBold, UnitPixel)
	{
	}
};

QuickButtons::QuickButtons()
: source(0), action(0), ctx(0), hover(-1), pressed(-1), tracking(false), gdiplus(0), fonts(0)
{
	memset(&state, 0, sizeof(state));
	memset(rect, 0, sizeof(rect));
}

QuickButtons::~QuickButtons()
{
	delete fonts;
	if (gdiplus)
		GdiplusShutdown(gdiplus);
}

bool QuickButtons::Init(Source s, Action a, void* c)
{
	source = s, action = a, ctx = c;
	GdiplusStartupInput in;
	if (GdiplusStartup(&gdiplus, &in, 0) != Ok)
		gdiplus = 0;
	if (!WinMonitor::Init(MAKEINTRESOURCE(IDD_QUICKBTN), "MonitorQuickButtons", 40, 8))
		return false;
	SetUpdateTimer(150);		// (CAPS and KANA also change from the keyboard and the menu)
	return true;
}

void QuickButtons::Start()
{
	SetUpdateTimer(150);
}

void QuickButtons::Stop()
{
	if (action)
		action(ctx, closed);		// lets go of GRPH
}

int QuickButtons::HitTest(LPARAM lp)
{
	POINT pt = { short(LOWORD(lp)), short(HIWORD(lp)) };
	for (int i = 0; i < nbuttons; i++)
		if (PtInRect(&rect[i], pt))
			return i;
	return -1;
}

void QuickButtons::Track(HWND hdlg)
{
	if (tracking)
		return;
	TRACKMOUSEEVENT t = { sizeof(t), TME_LEAVE, hdlg, 0 };
	tracking = TrackMouseEvent(&t) != FALSE;
}

BOOL QuickButtons::DlgProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_INITDIALOG:
		{
			hover = pressed = -1;
			tracking = false;
			BOOL r = WinMonitor::DlgProc(hdlg, msg, wp, lp);
			ShowScrollBar(hdlg, SB_VERT, FALSE);
			return r;
		}

	case WM_TIMER:
		// redrawn only when a light changed (WinMonitor would redraw every time)
		if (source)
		{
			State s;
			source(ctx, &s);
			if (s != state)
				Update();
		}
		return TRUE;

	case WM_MOUSEACTIVATE:
		// a click on a floating window's buttons leaves the main window active, so the keys go on working
		// (docked, it's the main window's child: the main window decides, as for any click on it)
		if (LOWORD(lp) == HTCLIENT && !(GetWindowLongPtr(hdlg, GWL_STYLE) & WS_CHILD))
		{
			SetWindowLongPtr(hdlg, DWLP_MSGRESULT, MA_NOACTIVATE);
			return TRUE;
		}
		break;

	case WM_SETCURSOR:
		if (LOWORD(lp) == HTCLIENT)
		{
			POINT pt;
			GetCursorPos(&pt);
			ScreenToClient(hdlg, &pt);
			int h = HitTest(MAKELPARAM(pt.x, pt.y));
			if (h >= 0 && !(h == b_kana && state.romaji))
			{
				SetCursor(LoadCursor(0, IDC_HAND));
				SetWindowLongPtr(hdlg, DWLP_MSGRESULT, TRUE);
				return TRUE;
			}
		}
		break;

	case WM_MOUSEMOVE:
		{
			int h = HitTest(lp);
			Track(hdlg);
			if (h != hover)
			{
				hover = h;
				Update();
			}
		}
		return TRUE;

	case WM_MOUSELEAVE:
		tracking = false;
		if (hover >= 0)
		{
			hover = -1;
			Update();
		}
		return TRUE;

	case WM_LBUTTONDOWN:
	case WM_LBUTTONDBLCLK:
		{
			int h = HitTest(lp);
			if (h >= 0 && !(h == b_kana && state.romaji))
			{
				pressed = hover = h;
				SetCapture(hdlg);
				Update();
			}
		}
		return TRUE;

	case WM_LBUTTONUP:
		if (pressed >= 0)
		{
			int p = pressed;
			pressed = -1;				// (before ReleaseCapture, whose WM_CAPTURECHANGED would cancel it)
			ReleaseCapture();
			if (HitTest(lp) == p && action)
				action(ctx, p);			// let go over the same button
			Update();
		}
		return TRUE;

	case WM_CAPTURECHANGED:
		if (pressed >= 0)
		{
			pressed = -1;
			Update();
		}
		break;
	}
	return WinMonitor::DlgProc(hdlg, msg, wp, lp);
}

// ---------------------------------------------------------------------------
//	Laid out and drawn every time, into the picture WinMonitor keeps
//
void QuickButtons::DrawMain(HDC dc, bool)
{
	HWND hwnd = GetHWnd();
	RECT cr;
	int fh = GetFontHeightPx();
	if (!gdiplus || !hwnd || !GetClientRect(hwnd, &cr) || fh <= 0)
	{
		WinMonitor::DrawMain(dc, true);
		return;
	}
	if (source)
		source(ctx, &state);

	Graphics g(dc);
	g.SetSmoothingMode(SmoothingModeAntiAlias);
	g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
	g.SetPixelOffsetMode(PixelOffsetModeHalf);
	REAL cw = REAL(cr.right), ch = REAL(cr.bottom);
	{
		LinearGradientBrush bg(PointF(0, -1), PointF(0, (std::max)(ch, 1.0f) + 1), C(bgtop), C(bgbottom));
		g.FillRectangle(&bg, RectF(0, 0, cw, ch));
	}

	// in a row, a column or a grid of two or three columns: whichever makes the buttons larger (about 3:2 is their shape)
	REAL pad = REAL(Max(6, fh / 2)), gap = (std::max)(4.0f, fh * 0.5f);
	REAL w = (std::max)(cw - pad * 2, 1.0f), h = (std::max)(ch - pad * 2, 1.0f);
	int cols = nbuttons;
	REAL best = -1;
	for (int c = nbuttons; c >= 1; c--)
	{
		int r = (nbuttons + c - 1) / c;
		if (r * c - nbuttons > 1)
			continue;				// (one cell left over at most: the last button takes it)
		REAL tw = (w - gap * (c - 1)) / c, th = (h - gap * (r - 1)) / r;
		REAL size = (std::min)(tw / 1.5f, th);
		if (size > best)
			best = size, cols = c;
	}
	int rows = (nbuttons + cols - 1) / cols;
	const REAL cellw = (std::max)((w - gap * (cols - 1)) / cols, 1.0f), bh = (std::max)((h - gap * (rows - 1)) / rows, 1.0f);

	// the label's height follows the buttons' size
	const REAL depth = (std::max)(2.0f, (std::min)(cellw, bh) * 0.06f);	// the edge under a button
	REAL faceh = bh - depth;
	int lh = Limit(int((std::min)(faceh * 0.30f, cellw * 0.17f)), 200, 6);
	if (!fonts || fonts->lh != lh)
	{
		delete fonts;
		fonts = new Fonts(lh);
	}
	StringFormat center;
	center.SetAlignment(StringAlignmentCenter);
	center.SetLineAlignment(StringAlignmentCenter);
	center.SetFormatFlags(StringFormatFlagsNoWrap);

	for (int i = 0; i < nbuttons; i++)
	{
		REAL bw = i == nbuttons - 1 ? w - (i % cols) * (cellw + gap) : cellw;	// (the last one to the right edge)
		REAL x = pad + (i % cols) * (cellw + gap), y = pad + (i / cols) * (bh + gap);
		rect[i].left = LONG(x), rect[i].top = LONG(y);
		rect[i].right = LONG(x + bw + 0.5f), rect[i].bottom = LONG(y + bh + 0.5f);

		COLORREF accent = accents[i];
		bool on = (i == b_caps && state.caps) || (i == b_kana && state.kana) || (i == b_grph && state.grph) || (i == b_romaji && state.romaji);
		bool off = i == b_kana && state.romaji;			// held on by Romaji input
		bool hot = hover == i && !off && (pressed < 0 || pressed == i);
		bool down = pressed == i && hover == i;
		int alpha = off ? 150 : 255;
		REAL rad = (std::min)(fh * 0.55f, (std::min)(bw, bh) * 0.18f);
		REAL sink = down ? depth * 0.7f : 0;

		// the edge under it, then the face, pushed down while it's held
		SolidBrush sh(C(keyshadow, 230));
		FillRound(g, RectF(x, y + depth, bw, faceh), rad, sh);
		RectF face(x, y + sink, bw, faceh);
		COLORREF top = Mix(keytop, accent, on ? 46 : 10), bottom = Mix(keybottom, accent, on ? 26 : 0);
		if (hot)
			top = Mix(top, white, down ? 4 : 22), bottom = Mix(bottom, white, down ? 0 : 10);
		LinearGradientBrush fb(PointF(0, face.Y - 1), PointF(0, face.Y + face.Height + 1), C(top, alpha), C(bottom, alpha));
		FillRound(g, face, rad, fb);
		DrawRound(g, face, rad, C(Mix(keyline, accent, on ? 190 : hot ? 110 : 60), alpha), on ? 1.5f : 1.0f);

		// the light, on all but RESET: lit in the button's colour while it's on
		REAL labely = face.Y, labelh = face.Height;
		if (i != b_reset)
		{
			REAL lr = (std::max)(3.0f, lh * 0.16f);
			REAL lx = face.X + face.Width / 2, ly = face.Y + face.Height * 0.20f;
			if (on)
			{
				SolidBrush glow(C(accent, 55));
				g.FillEllipse(&glow, lx - lr * 2.4f, ly - lr * 2.4f, lr * 4.8f, lr * 4.8f);
				SolidBrush led(C(Mix(accent, white, 60), alpha));
				g.FillEllipse(&led, lx - lr, ly - lr, lr * 2, lr * 2);
			}
			else
			{
				SolidBrush led(C(keyshadow));
				g.FillEllipse(&led, lx - lr, ly - lr, lr * 2, lr * 2);
				Pen rim(C(cardline), 1);
				g.DrawEllipse(&rim, lx - lr, ly - lr, lr * 2, lr * 2);
			}
			labely = ly + lr, labelh = face.Y + face.Height * 0.80f - labely;
		}

		// the label, and under CAPS and KANA what they are now
		const WCHAR* text = i == b_reset ? L"RESET" : i == b_caps ? L"CAPS" : i == b_grph ? L"GRPH" : i == b_romaji ? L"ROMAJI" : fonts->hasj ? L"\x30AB\x30CA" : L"KANA";
		Font* lf = i == b_kana ? &fonts->jlabel : &fonts->label;
		// a label wider than the face is drawn smaller (ROMAJI in a narrow button)
		Font* shrunk = 0;
		{
			RectF need;
			g.MeasureString(text, -1, lf, PointF(0, 0), &need);
			REAL room = face.Width * 0.86f;
			if (need.Width > room && need.Width > 0)
			{
				FontFamily fam;
				lf->GetFamily(&fam);
				shrunk = new Font(&fam, (std::max)(lf->GetSize() * room / need.Width, 6.0f), FontStyleBold, UnitPixel);
				lf = shrunk;
			}
		}
		SolidBrush tb(C(off ? textoff : on ? Mix(accent, white, 150) : texton));
		if (i == b_reset)
			g.DrawString(text, -1, lf, face, &center, &tb);
		else
		{
			g.DrawString(text, -1, lf, RectF(face.X, labely, face.Width, labelh), &center, &tb);
			const WCHAR* sub = off ? L"ROMAJI" : on ? L"ON" : L"OFF";
			SolidBrush sb(C(off ? textoff : on ? Mix(accent, white, 90) : textmid, alpha));
			g.DrawString(sub, -1, &fonts->sub, RectF(face.X, face.Y + face.Height * 0.74f, face.Width, face.Height * 0.20f), &center, &sb);
		}
		delete shrunk;
	}
}
