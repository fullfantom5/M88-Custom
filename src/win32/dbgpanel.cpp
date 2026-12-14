// ---------------------------------------------------------------------------
//	M88-Custom: Debug -> Debug Windows Panel
// ---------------------------------------------------------------------------
//	One button for each debug window, on a card for each group (CPU, breakpoints, machine, sound) with
//	the group's colour, lit while the window is open (docked or floating): a click opens or closes it,
//	as its Debug -> Windows menu item does. Under them: Hide all / Show again (Debug -> Windows -> Hide
//	Debug Windows) and the debug windows' character size (Extra -> Pane font), - and +.
//	Overview and Sound meter stay in Extra.
//
//	It's a monitor window (WinMonitor), so it docks, snaps and remembers its place like the others, but
//	it draws itself with GDI+ (part of Windows) into the picture WinMonitor keeps: rounded cards and
//	pill buttons with an LED dot, which glows in the group's colour while the window is open. The text
//	is Segoe UI at the debug windows' shared size. WinUI says which windows are open (StateFn) and does
//	the commands (CommandFn, the menu ids). It reopens at startup when it was open at exit (WinUI,
//	[MonitorDebugPanel] Open), and while it floats its window fits its buttons when the size changes.

#include "headers.h"
#include "resource.h"
#include "dbgpanel.h"
#include "dpi.h"
#include "misc.h"

#include "gdipdraw.h"

using namespace PC8801;
using namespace Gdiplus;

namespace
{
	using GdipDraw::C;
	using GdipDraw::Mix;
	using GdipDraw::RoundRect;
	using GdipDraw::Wide;

	struct Item { const char* label; int id; };
	struct Group { const char* name; COLORREF accent; Item items[10]; };
	const Group groups[] =
	{
		{ "CPU",     RGB(0x4f, 0xa3, 0xff), { { "Code", IDM_CODEMON }, { "Register", IDM_WATCHREGISTER }, { "Memory", IDM_MEMMON },
											  { "Mnemonic", IDM_MNEMMON }, { "Labels", IDM_LABELMON }, { 0, 0 } } },
		{ "BREAK",   RGB(0xff, 0x5f, 0x6d), { { "Breakpoints", IDM_BPMON }, { "I/O BP", IDM_IOBPMON }, { "Watch", IDM_WATCHMON },
											  { "Trace", IDM_TRACEMON }, { 0, 0 } } },
		{ "MACHINE", RGB(0xff, 0xb3, 0x47), { { "Status", IDM_STATMON }, { "Sub Log", IDM_SUBLOGMON }, { "Outport", IDM_IOMON },
											  { "Load", IDM_LOADMON }, { "Video", IDM_VIDEOMON }, { "Basic", IDM_BASMON },
											  { "Lap Times", IDM_LAPMON }, { 0, 0 } } },
		{ "SOUND",   RGB(0xb3, 0x7d, 0xff), { { "OPN Register", IDM_SOUNDMON }, { 0, 0 } } },
	};
	const int ngroups = sizeof(groups) / sizeof(groups[0]);
	const COLORREF teal = RGB(0x3d, 0xd6, 0xb5);		// the bottom row
	const int fontsizes[] = { 10, 12, 14, 16, 18, 20, 24, 32 };
	const int nfontsizes = sizeof(fontsizes) / sizeof(fontsizes[0]);

	const COLORREF bgtop = RGB(0x14, 0x16, 0x2a), bgbottom = RGB(0x09, 0x0a, 0x16);
	const COLORREF card = RGB(0x1a, 0x1d, 0x33), cardline = RGB(0x2c, 0x30, 0x50);
	const COLORREF btn = RGB(0x25, 0x29, 0x44), btntext = RGB(0xb4, 0xb8, 0xcc), ledoff = RGB(0x46, 0x4a, 0x68);
	const COLORREF white = RGB(0xff, 0xff, 0xff), black = RGB(0, 0, 0);

	void FillRound(Graphics& g, const RectF& r, REAL rad, COLORREF fill, COLORREF line, int linealpha = 255)
	{
		GraphicsPath p;
		RoundRect(&p, r, rad);
		SolidBrush b(C(fill));
		g.FillPath(&b, &p);
		if (linealpha)
		{
			Pen pen(C(line, linealpha), 1);
			g.DrawPath(&pen, &p);
		}
	}

	RECT ToRect(const RectF& r)
	{
		RECT rc = { LONG(r.X), LONG(r.Y), LONG(r.X + r.Width + 0.5f), LONG(r.Y + r.Height + 0.5f) };
		return rc;
	}
}

DebugPanel::DebugPanel()
: state(0), command(0), ctx(0), hot(-1), pressed(-1), needheight(0), fitsize(0), seen(~0ull), gdiplus(0)
{
}

DebugPanel::~DebugPanel()
{
	if (gdiplus)
		GdiplusShutdown(gdiplus);
}

bool DebugPanel::Init(StateFn s, CommandFn c, void* cx)
{
	state = s, command = c, ctx = cx;
	GdiplusStartupInput in;
	if (GdiplusStartup(&gdiplus, &in, 0) != Ok)
		gdiplus = 0;
	if (!WinMonitor::Init(MAKEINTRESOURCE(IDD_DBGPANEL), "MonitorDebugPanel", 56, 8))
		return false;
	SetUpdateTimer(250);
	return true;
}

void DebugPanel::Start()
{
	SetUpdateTimer(250);
}

// every button's on/off, one bit each (the last bit: any debug window open, for Hide all / Show again)
unsigned long long DebugPanel::States()
{
	unsigned long long s = 0;
	int bit = 0;
	for (int gi = 0; gi < ngroups; gi++)
		for (const Item* it = groups[gi].items; it->label; it++, bit++)
			if (state(ctx, it->id))
				s |= 1ull << bit;
	if (state(ctx, IDM_DEBUGWINDOWS))
		s |= 1ull << bit;
	return s;
}

// nothing as text: DrawMain draws it all
void DebugPanel::UpdateText()
{
	ClearText();
}

// ---------------------------------------------------------------------------
//	Drawing: the layout is made as it's drawn, and the buttons' places kept for the mouse
//
void DebugPanel::DrawMain(HDC dc, bool)
{
	HWND hwnd = GetHWnd();
	RECT cr;
	if (!hwnd || !gdiplus || !state || !GetClientRect(hwnd, &cr))
	{
		WinMonitor::DrawMain(dc, true);
		return;
	}
	int cw = cr.right, ch = cr.bottom;
	int fs = WinMonitor::GetFontSizeAll();
	REAL px = REAL(MulDiv(fs, Dpi::GetForWindow(hwnd), 96)) * 0.85f;	// the text's size, from the debug windows' size
	REAL u = px / 12;								// a unit for gaps and corners

	Graphics g(dc);
	g.SetSmoothingMode(SmoothingModeAntiAlias);
	g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
	g.SetPixelOffsetMode(PixelOffsetModeHalf);

	// the background, darker towards the bottom
	{
		LinearGradientBrush bg(Point(0, -1), Point(0, (std::max)(ch, 1) + 1), C(bgtop), C(bgbottom));
		g.FillRectangle(&bg, 0, 0, cw, ch);
	}

	FontFamily family(L"Segoe UI");
	Font font(&family, px, FontStyleRegular, UnitPixel);
	Font semi(&family, px, FontStyleBold, UnitPixel);
	Font title(&family, px * 0.8f, FontStyleBold, UnitPixel);
	Font big(&family, px * 1.15f, FontStyleBold, UnitPixel);
	StringFormat center;
	center.SetAlignment(StringAlignmentCenter);
	center.SetLineAlignment(StringAlignmentCenter);
	center.SetFormatFlags(StringFormatFlagsNoWrap);
	StringFormat left;
	left.SetLineAlignment(StringAlignmentCenter);
	left.SetFormatFlags(StringFormatFlagsNoWrap);

	REAL margin = u * 10, pad = u * 10, gap = u * 7;
	REAL bh = px * 2.0f;							// a button's height
	REAL titlew = px * 6.0f;						// the group titles' column
	REAL led = px * 0.5f;							// the LED dot
	REAL x0 = margin + pad + titlew, x1 = cw - margin - pad;
	REAL y = margin;

	buttons.clear();
	WCHAR w[64];
	for (int gi = 0; gi < ngroups; gi++)
	{
		const Group& gr = groups[gi];
		// lay the group's buttons out first, to know the card's height
		RectF places[10];
		const Item* items[10];
		int n = 0;
		REAL x = x0, yy = y + pad;
		int rows = 1;
		for (const Item* it = gr.items; it->label; it++, n++)
		{
			Wide(it->label, w, 64);
			RectF tb;
			g.MeasureString(w, -1, &font, PointF(0, 0), &tb);
			REAL bw = tb.Width + led + px * 1.9f;
			if (x > x0 && x + bw > x1)
				x = x0, yy += bh + gap, rows++;
			places[n] = RectF(x, yy, bw, bh);
			items[n] = it;
			x += bw + gap;
		}
		REAL cardh = pad * 2 + rows * bh + (rows - 1) * gap;
		RectF cardr(margin, y, cw - margin * 2, cardh);
		FillRound(g, cardr, u * 10, card, cardline);
		// the accent: a stripe at the left with a soft glow, and the title in its colour
		FillRound(g, RectF(margin + u * 4, y + u * 10, u * 4, cardh - u * 20), u * 2, gr.accent, 0, 0);
		Wide(gr.name, w, 64);
		SolidBrush tbrush(C(gr.accent));
		g.DrawString(w, -1, &title, RectF(margin + pad + u * 4, y + pad, titlew, bh), &left, &tbrush);

		for (int i = 0; i < n; i++)
		{
			const RectF& r = places[i];
			int index = int(buttons.size());
			bool on = state(ctx, items[i]->id);
			bool h = index == hot, p = index == pressed;
			COLORREF fill = on ? Mix(btn, gr.accent, 80) : btn;
			if (h)
				fill = Mix(fill, white, 30);
			if (p)
				fill = Mix(fill, black, 70);
			// lit: a soft halo round the pill first
			if (on)
			{
				for (int k = 3; k >= 1; k--)
				{
					REAL e = u * k * 1.2f;
					GraphicsPath hp;
					RoundRect(&hp, RectF(r.X - e, r.Y - e, r.Width + e * 2, r.Height + e * 2), bh / 2 + e);
					SolidBrush hb(C(gr.accent, 14));
					g.FillPath(&hb, &hp);
				}
			}
			FillRound(g, r, bh / 2, fill, on ? gr.accent : cardline, on ? 220 : 255);
			// the LED: a dim dot, or the accent with a glow
			REAL lx = r.X + px * 0.8f, ly = r.Y + (bh - led) / 2;
			if (on)
			{
				SolidBrush glow1(C(gr.accent, 45)), glow2(C(gr.accent, 90));
				g.FillEllipse(&glow1, lx - led * 0.7f, ly - led * 0.7f, led * 2.4f, led * 2.4f);
				g.FillEllipse(&glow2, lx - led * 0.35f, ly - led * 0.35f, led * 1.7f, led * 1.7f);
			}
			SolidBrush dot(C(on ? Mix(gr.accent, white, 90) : ledoff));
			g.FillEllipse(&dot, lx, ly, led, led);
			Wide(items[i]->label, w, 64);
			SolidBrush text(C(on || h ? white : btntext));
			g.DrawString(w, -1, on ? &semi : &font, RectF(lx + led + px * 0.45f, r.Y, r.Width, bh), &left, &text);
			Button b = { ToRect(r), items[i]->id };
			buttons.push_back(b);
		}
		y += cardh + gap;
	}

	// the bottom row: Hide all / Show again, and the size
	y += u * 3;
	{
		bool any = state(ctx, IDM_DEBUGWINDOWS);
		RectF tb;
		g.MeasureString(L"Show again", -1, &semi, PointF(0, 0), &tb);
		RectF r(margin, y, tb.Width + px * 2.6f, bh);
		int index = int(buttons.size());
		COLORREF fill = any ? Mix(btn, teal, 40) : Mix(btn, teal, 110);
		if (index == hot)
			fill = Mix(fill, white, 30);
		if (index == pressed)
			fill = Mix(fill, black, 70);
		FillRound(g, r, bh / 2, fill, teal, 170);
		SolidBrush text(C(white));
		g.DrawString(any ? L"Hide all" : L"Show again", -1, &semi, r, &center, &text);
		Button b = { ToRect(r), IDM_DEBUGWINDOWS };
		buttons.push_back(b);

		// - size +, a segmented control at the right with its label before it
		int i = 0;
		while (i < nfontsizes - 1 && fontsizes[i] < fs)
			i++;
		REAL sw = bh * 1.25f, vw = px * 3.0f;
		REAL sx = cw - margin - sw * 2 - vw;
		FillRound(g, RectF(sx, y, sw * 2 + vw, bh), bh / 2, card, cardline);
		RectF fl;
		g.MeasureString(L"FONT SIZE", -1, &title, PointF(0, 0), &fl);
		SolidBrush lab(C(btntext));
		g.DrawString(L"FONT SIZE", -1, &title, RectF(sx - fl.Width - px * 0.8f, y, fl.Width + px * 0.5f, bh), &left, &lab);
		WCHAR num[8];
		wsprintfW(num, L"%d", fs);
		SolidBrush wb(C(white));
		g.DrawString(num, -1, &big, RectF(sx + sw, y, vw, bh), &center, &wb);
		for (int s = 0; s < 2; s++)
		{
			int id = s == 0 ? (i > 0 ? IDM_MONFONTSIZE_10 + i - 1 : 0) : (i < nfontsizes - 1 ? IDM_MONFONTSIZE_10 + i + 1 : 0);
			RectF r2(s == 0 ? sx : sx + sw + vw, y, sw, bh);
			int index2 = int(buttons.size());
			if (id && (index2 == hot || index2 == pressed))
				FillRound(g, RectF(r2.X + u * 3, r2.Y + u * 3, r2.Width - u * 6, r2.Height - u * 6), bh / 2,
						  Mix(card, teal, index2 == pressed ? 130 : 75), 0, 0);
			SolidBrush sign(C(id ? teal : ledoff));
			g.DrawString(s == 0 ? L"\x2212" : L"+", -1, &big, r2, &center, &sign);
			Button b2 = { ToRect(r2), id };
			buttons.push_back(b2);
		}
	}
	y += bh + margin;

	// floating, the window fits all this when the size changed (or the first time)
	needheight = int(y + 0.5f);
	if (fitsize != fs)
		PostMessage(hwnd, WM_APP + 1, 0, 0);
}

// The window (while it floats) just tall enough for the cards at the character size now. Docked, the
// pane decides its size
void DebugPanel::Fit(HWND hdlg)
{
	int fs = WinMonitor::GetFontSizeAll();
	if (fitsize == fs || needheight <= 0)
		return;
	fitsize = fs;
	if (IsDocked() || (GetWindowLong(hdlg, GWL_STYLE) & WS_CHILD))
		return;
	RECT cr;
	GetClientRect(hdlg, &cr);
	int needwidth = MulDiv(fs, Dpi::GetForWindow(hdlg), 96) * 34;		// wide enough for CPU's buttons on one line
	if (cr.bottom == needheight && cr.right >= needwidth)
		return;
	RECT r = { 0, 0, (std::max)(int(cr.right), needwidth), needheight };
	AdjustWindowRectEx(&r, GetWindowLong(hdlg, GWL_STYLE), FALSE, GetWindowLong(hdlg, GWL_EXSTYLE));
	SetWindowPos(hdlg, 0, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
	if (cr.right < needwidth)
	{
		fitsize = 0;				// once more at the new width: the cards may wrap differently there
		Update();
	}
}

// the button under the mouse (lp of a mouse message), -1 for none
int DebugPanel::Hit(LPARAM lp)
{
	POINT pt = { short(LOWORD(lp)), short(HIWORD(lp)) };
	for (size_t i = 0; i < buttons.size(); i++)
		if (buttons[i].id && PtInRect(&buttons[i].r, pt))
			return int(i);
	return -1;
}

BOOL DebugPanel::DlgProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_APP + 1:
		Fit(hdlg);
		return TRUE;
	case WM_TIMER:
		// redrawn only when a debug window opened or closed (WinMonitor would redraw every time)
		if (wp == 1 && state)
		{
			unsigned long long s = States();
			if (s != seen)
				seen = s, Update();
			return TRUE;
		}
		break;
	case WM_MOUSEMOVE:
		{
			int h = Hit(lp);
			TrackGuideLeave(hdlg);
			if (h != hot)
				hot = h, Update();
		}
		break;
	case WM_MOUSELEAVE:
		if (hot >= 0 || pressed >= 0)
			hot = pressed = -1, Update();
		break;
	case WM_SETCURSOR:
		if (LOWORD(lp) == HTCLIENT && hot >= 0)
		{
			SetCursor(LoadCursor(0, IDC_HAND));
			SetWindowLongPtr(hdlg, DWLP_MSGRESULT, TRUE);
			return TRUE;
		}
		break;
	case WM_LBUTTONDOWN:
		pressed = Hit(lp);
		if (pressed >= 0)
		{
			Update();
			return TRUE;
		}
		break;
	case WM_LBUTTONUP:
		{
			int h = Hit(lp), p = pressed;
			pressed = -1;
			if (h >= 0 && (h == p || p < 0) && command)
			{
				command(ctx, buttons[h].id);
				Update();
				return TRUE;
			}
			if (p >= 0)
				Update();
		}
		break;
	}
	return WinMonitor::DlgProc(hdlg, msg, wp, lp);
}
