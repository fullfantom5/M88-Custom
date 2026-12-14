// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Disk drives
// ---------------------------------------------------------------------------
//	A card for each drive: its number and lamp, the file in it (the zip, for a zip's disk), which of the
//	set's disks it is and WP when it's write-protected, and buttons for what the drive's menu does:
//	Open... (the file dialog, also a click on the file's name), No disk, Eject, and History, the one
//	menu left: the drive's file history, and Clear file history.
//	Under the cards, the disks of the set in the drives (an image's, or all of a zip's), each with a 1
//	and a 2: lit in the drive's colour while that drive holds it, and a click puts it in that drive. A
//	click on the row puts it in the drive the set is in. When the drives hold different sets, each has
//	its own list. The list scrolls with the wheel.
//	A file dropped on a drive's card goes in that drive, without a reset (as Shift / Ctrl + drop on the
//	main window); dropped elsewhere in the window, it's a plain drop.
//
//	The cards are one above the other with the list under them, or in a column beside the list in a wide
//	window, Drive 1 first (Drive 2 first with the INI-only SwapDriveMenu). Everything is sized by the window's font, so Ctrl+wheel
//	sizes it. A monitor window like Quick buttons: it stays open, docks and snaps, and a click doesn't
//	take the focus from the main window. Drawn with GDI+ in the Sound meter's colours.

#include "headers.h"
#include "resource.h"
#include "diskdrives.h"
#include "misc.h"
#include "lang.h"			// m88-custom: the pane is drawn in the UI language

#include <shellapi.h>
#include "gdipdraw.h"

using namespace PC8801;
using namespace Gdiplus;

namespace
{
	using GdipDraw::C;
	using GdipDraw::Mix;
	using GdipDraw::FillRound;
	using GdipDraw::DrawRound;

	// the Sound meter's colours
	const COLORREF bgtop = RGB(0x15, 0x17, 0x2c), bgbottom = RGB(0x08, 0x09, 0x15);
	const COLORREF cardtop = RGB(0x1c, 0x1f, 0x3a), cardbottom = RGB(0x13, 0x15, 0x2a), cardline = RGB(0x2a, 0x2e, 0x4c);
	const COLORREF textoff = RGB(0x5c, 0x62, 0x83), texton = RGB(0xe8, 0xea, 0xf6), textmid = RGB(0xb4, 0xba, 0xd8);
	const COLORREF boxtop = RGB(0x2c, 0x31, 0x55), boxbottom = RGB(0x1f, 0x23, 0x40), boxline = RGB(0x4c, 0x54, 0x88);
	const COLORREF shadow = RGB(0x0a, 0x0b, 0x18);
	const COLORREF white = RGB(0xff, 0xff, 0xff);

	const COLORREF accents[2] =
	{
		RGB(0x3d, 0xd6, 0xb5),		// drive 1: teal
		RGB(0xa9, 0x8e, 0xf7),		// drive 2: violet
	};
	const COLORREF lampon = RGB(0xff, 0x5a, 0x4e);		// the access lamp: red, as on the machine
	const COLORREF wpcolour = RGB(0xf4, 0xb3, 0x6b);	// WP: apricot

	RECT R(const RectF& r)
	{
		RECT x = { LONG(r.X), LONG(r.Y), LONG(r.X + r.Width + 0.5f), LONG(r.Y + r.Height + 0.5f) };
		return x;
	}
}

// the fonts at the window's font height (pixels), in a Japanese UI font: file names and disk names are often
// Japanese (GDI+ doesn't fall back to another font for characters the font lacks)
struct DiskDrives::Fonts
{
	int fh;
	FontFamily family;
	Font name, sub, number, button, tag, list;
	Fonts(int h, const WCHAR* face)
	: fh(h), family(face),
	  name(&family, h * 1.1f, FontStyleBold, UnitPixel),
	  sub(&family, (std::max)(h * 0.9f, 8.0f), FontStyleRegular, UnitPixel),
	  number(&family, h * 1.9f, FontStyleBold, UnitPixel),
	  button(&family, (std::max)(h * 0.85f, 8.0f), FontStyleBold, UnitPixel),
	  tag(&family, (std::max)(h * 0.72f, 7.0f), FontStyleBold, UnitPixel),
	  list(&family, (std::max)(h * 0.95f, 8.0f), FontStyleRegular, UnitPixel)
	{
	}
};

DiskDrives::DiskDrives()
: source(0), action(0), ctx(0), nspots(0), tracking(false), scroll(0), scrollmax(0), gdiplus(0), fonts(0)
{
	memset(&state, 0, sizeof(state));
	Hit none = { p_none, 0, 0 };
	hover = pressed = open = none;
}

DiskDrives::~DiskDrives()
{
	delete fonts;
	if (gdiplus)
		GdiplusShutdown(gdiplus);
}

bool DiskDrives::Init(Source s, Action a, void* c)
{
	source = s, action = a, ctx = c;
	GdiplusStartupInput in;
	if (GdiplusStartup(&gdiplus, &in, 0) != Ok)
		gdiplus = 0;
	if (!WinMonitor::Init(MAKEINTRESOURCE(IDD_DISKDRIVES), "MonitorDiskDrives", 40, 8))
		return false;
	SetUpdateTimer(100);		// (the lamps, and disks changed from the menus, the keys and drops)
	return true;
}

void DiskDrives::Start()
{
	SetUpdateTimer(100);
}

void DiskDrives::AddSpot(const RECT& r, Part part, int drive, int index)
{
	if (nspots < maxspots)
	{
		Spot& s = spots[nspots++];
		s.r = r;
		s.hit.part = part, s.hit.drive = drive, s.hit.index = index;
	}
}

DiskDrives::Hit DiskDrives::HitTest(LPARAM lp)
{
	POINT pt = { short(LOWORD(lp)), short(HIWORD(lp)) };
	for (int i = nspots - 1; i >= 0; i--)
		if (spots[i].hit.part != p_card && PtInRect(&spots[i].r, pt))
			return spots[i].hit;
	Hit none = { p_none, 0, 0 };
	return none;
}

// can it be clicked now
bool DiskDrives::Enabled(const Hit& h)
{
	if (h.drive < 0 || h.drive > 1)
		return false;
	const Drive& dr = state.drive[h.drive];
	const Group* g = 0;
	for (int i = 0; i < 2; i++)
		if (state.group[i].used && state.group[i].drive == h.drive)
			g = &state.group[i];
	switch (h.part)
	{
	case p_name:
	case p_open:
		return true;
	case p_nodisk:
		return dr.in;
	case p_eject:
		return dr.open;
	case p_wp:
		return dr.open && dr.in;
	case p_history:
		return dr.history;
	case p_row:
		return g && g->in[g->drive] != h.index;
	case p_chip1:
	case p_chip2:
		return g && g->in[h.part == p_chip2] != h.index;
	}
	return false;
}

void DiskDrives::Track(HWND hdlg)
{
	if (tracking)
		return;
	TRACKMOUSEEVENT t = { sizeof(t), TME_LEAVE, hdlg, 0 };
	tracking = TrackMouseEvent(&t) != FALSE;
}

void DiskDrives::Do(HWND hdlg, const Hit& h)
{
	if (!action || !Enabled(h))
		return;
	switch (h.part)
	{
	case p_name:
	case p_open:
		action(ctx, a_open, h.drive, h.drive, 0, 0, 0);
		break;
	case p_nodisk:
		action(ctx, a_nodisk, h.drive, h.drive, 0, 0, 0);
		break;
	case p_eject:
		action(ctx, a_eject, h.drive, h.drive, 0, 0, 0);
		break;
	case p_wp:
		action(ctx, a_wp, h.drive, h.drive, 0, 0, 0);
		break;
	case p_row:
		action(ctx, a_disk, h.drive, h.drive, h.index, 0, 0);
		break;
	case p_chip1:
	case p_chip2:
		action(ctx, a_disk, h.part == p_chip2, h.drive, h.index, 0, 0);
		break;
	case p_history:
		{
			// the menu under the button (the call returns when it has closed)
			RECT r = { 0, 0, 0, 0 };
			for (int i = 0; i < nspots; i++)
				if (spots[i].hit == h)
					r = spots[i].r;
			MapWindowPoints(hdlg, 0, (POINT*) &r, 2);
			open = h;
			Update();
			UpdateWindow(hdlg);
			action(ctx, a_history, h.drive, h.drive, 0, &r, 0);
			Hit none = { p_none, 0, 0 };
			open = none;
			// the mouse may have left while the menu was open
			POINT pt;
			GetCursorPos(&pt);
			ScreenToClient(hdlg, &pt);
			hover = HitTest(MAKELPARAM(pt.x, pt.y));
			Update();
		}
		break;
	}
}

BOOL DiskDrives::DlgProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
	Hit none = { p_none, 0, 0 };
	switch (msg)
	{
	case WM_INITDIALOG:
		{
			hover = pressed = open = none;
			tracking = false;
			scroll = 0;
			BOOL r = WinMonitor::DlgProc(hdlg, msg, wp, lp);
			ShowScrollBar(hdlg, SB_VERT, FALSE);
			DragAcceptFiles(hdlg, TRUE);
			Lang::TranslateWindow(hdlg);		// m88-custom: the title
			Lang::Listen(hdlg);
			return r;
		}

	case WM_M88_LANGCHANGED:			// m88-custom: drawn again in the other language
		Update();
		return TRUE;

	case WM_TIMER:
		// redrawn only when something changed (WinMonitor would redraw every time)
		if (source)
		{
			State s;
			memset(&s, 0, sizeof(s));
			source(ctx, &s);
			if (s != state)
				Update();
		}
		return TRUE;

	case WM_MOUSEACTIVATE:
		// a click on a floating window leaves the main window active, so the keys go on working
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
			if (Enabled(HitTest(MAKELPARAM(pt.x, pt.y))))
			{
				SetCursor(LoadCursor(0, IDC_HAND));
				SetWindowLongPtr(hdlg, DWLP_MSGRESULT, TRUE);
				return TRUE;
			}
		}
		break;

	case WM_MOUSEMOVE:
		{
			Hit h = HitTest(lp);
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
		if (hover.part != p_none)
		{
			hover = none;
			Update();
		}
		return TRUE;

	case WM_MOUSEWHEEL:
		// the wheel scrolls the disk list (Ctrl+wheel: the font's size, as in every such window)
		if (!(GET_KEYSTATE_WPARAM(wp) & MK_CONTROL))
		{
			int step = Max(1, GetFontHeightPx()) * 2;
			int s = Limit(scroll - GET_WHEEL_DELTA_WPARAM(wp) * step / WHEEL_DELTA, scrollmax, 0);
			if (s != scroll)
			{
				scroll = s;
				Update();
			}
			return TRUE;
		}
		break;

	case WM_LBUTTONDOWN:
	case WM_LBUTTONDBLCLK:
		{
			Hit h = HitTest(lp);
			if (!Enabled(h))
				return TRUE;
			if (h.part == p_history)
				Do(hdlg, h);			// on the press, as a drop-down list opens
			else
			{
				pressed = hover = h;
				SetCapture(hdlg);
				Update();
			}
		}
		return TRUE;

	case WM_LBUTTONUP:
		if (pressed.part != p_none)
		{
			Hit p = pressed;
			pressed = none;				// (before ReleaseCapture, whose WM_CAPTURECHANGED would cancel it)
			ReleaseCapture();
			if (HitTest(lp) == p)
				Do(hdlg, p);			// let go over the same thing
			Update();
		}
		return TRUE;

	case WM_CAPTURECHANGED:
		if (pressed.part != p_none)
		{
			pressed = none;
			Update();
		}
		break;

	case WM_DROPFILES:
		{
			HDROP drop = (HDROP) wp;
			char path[MAX_PATH];
			POINT pt;
			if (DragQueryFile(drop, 0, path, MAX_PATH) && action)
			{
				DragQueryPoint(drop, &pt);
				int drive = -1;
				for (int i = 0; i < nspots; i++)
					if (spots[i].hit.part == p_card && PtInRect(&spots[i].r, pt))
						drive = spots[i].hit.drive;
				action(ctx, a_drop, drive, drive, 0, 0, path);
			}
			DragFinish(drop);
		}
		return TRUE;
	}
	return WinMonitor::DlgProc(hdlg, msg, wp, lp);
}

// ---------------------------------------------------------------------------
//	Laid out and drawn every time, into the picture WinMonitor keeps
//
void DiskDrives::DrawMain(HDC dc, bool)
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
	{
		memset(&state, 0, sizeof(state));
		source(ctx, &state);
	}
	nspots = 0;

	Graphics g(dc);
	g.SetSmoothingMode(SmoothingModeAntiAlias);
	g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
	g.SetPixelOffsetMode(PixelOffsetModeHalf);
	REAL cw = REAL(cr.right), ch = REAL(cr.bottom);
	{
		LinearGradientBrush bg(PointF(0, -1), PointF(0, (std::max)(ch, 1.0f) + 1), C(bgtop), C(bgbottom));
		g.FillRectangle(&bg, RectF(0, 0, cw, ch));
	}
	if (!fonts || fonts->fh != fh)
	{
		delete fonts;
		FontFamily j(L"Meiryo UI");
		fonts = new Fonts(fh, j.IsAvailable() ? L"Meiryo UI" : L"Segoe UI");
	}
	StringFormat left;
	left.SetAlignment(StringAlignmentNear);
	left.SetLineAlignment(StringAlignmentCenter);
	left.SetFormatFlags(StringFormatFlagsNoWrap);
	left.SetTrimming(StringTrimmingEllipsisCharacter);
	StringFormat center;
	center.SetAlignment(StringAlignmentCenter);
	center.SetLineAlignment(StringAlignmentCenter);
	center.SetFormatFlags(StringFormatFlagsNoWrap);

	// the sizes, from the font
	const REAL F = REAL(fh);
	const REAL pad = (std::max)(6.0f, F * 0.5f), gap = (std::max)(4.0f, F * 0.5f);
	const REAL inner = (std::max)(4.0f, F * 0.45f);
	const REAL line1 = fonts->name.GetSize() * 1.35f, line2 = fonts->sub.GetSize() * 1.35f;
	const REAL btnh = F * 1.65f, btngap = (std::max)(3.0f, F * 0.35f);
	const REAL badgew = F * 2.3f;
	const REAL cardh = inner + line1 + line2 + inner * 0.8f + btnh + inner;
	const REAL rowh = F * 1.75f, headh = F * 1.6f;
	const REAL rad = F * 0.5f;

	// the cards one above the other and the list under them, or in a column beside the list when it's wide
	REAL w = (std::max)(cw - pad * 2, 1.0f), h = (std::max)(ch - pad * 2, 1.0f);
	bool wide = w >= F * 44 && w > h * 1.25f;
	REAL cardw = wide ? (std::min)(F * 30, (w - gap) / 2) : w;
	RectF list = wide ? RectF(pad + cardw + gap, pad, w - cardw - gap, h)
					  : RectF(pad, pad + (cardh + gap) * 2, w, (std::max)(h - (cardh + gap) * 2, 0.0f));

	// a button: face, label, dimmed while it can't be used
	auto button = [&](const RectF& r, const WCHAR* text, Part part, int d, bool arrow)
	{
		AddSpot(R(r), part, d);
		Hit me = { part, d, 0 };
		bool en = Enabled(me);
		bool hot = en && (hover == me || open == me) && (pressed.part == p_none || pressed == me);
		bool down = (pressed == me && hover == me) || open == me;
		COLORREF accent = accents[d];
		COLORREF top = Mix(boxtop, accent, down ? 40 : 0), bottom = Mix(boxbottom, accent, down ? 22 : 0);
		if (hot)
			top = Mix(top, white, down ? 6 : 18), bottom = Mix(bottom, white, down ? 0 : 8);
		int alpha = en ? 255 : 110;
		LinearGradientBrush b(PointF(0, r.Y - 1), PointF(0, r.Y + r.Height + 1), C(top, alpha), C(bottom, alpha));
		REAL br = (std::min)(rad * 0.8f, r.Height * 0.3f);
		FillRound(g, r, br, b);
		DrawRound(g, r, br, C(Mix(boxline, accent, down ? 190 : hot ? 110 : 0), alpha));
		SolidBrush tb(C(en ? (hot ? texton : textmid) : textoff));
		if (!arrow)
			g.DrawString(text, -1, &fonts->button, r, &center, &tb);
		else
		{
			RectF need;
			g.MeasureString(text, -1, &fonts->button, PointF(0, 0), &need);
			REAL as = fonts->button.GetSize() * 0.28f;
			REAL tw = (std::min)(need.Width + as * 3, r.Width);
			REAL tx = r.X + (r.Width - tw) / 2;
			// (the measured width, with room to spare: a layout box just that wide cuts off the last letter)
			g.DrawString(text, -1, &fonts->button, RectF(tx - as, r.Y, need.Width + as * 2, r.Height), &center, &tb);
			REAL ax = tx + tw - as * 1.2f, ay = r.Y + r.Height / 2;
			PointF pts[3] = { PointF(ax - as, ay - as * 0.5f), PointF(ax + as, ay - as * 0.5f), PointF(ax, ay + as * 0.6f) };
			g.FillPolygon(&tb, pts, 3);
		}
	};

	// --- the drive cards
	for (int k = 0; k < 2; k++)
	{
		int d = state.swap ? 1 - k : k;
		const Drive& dr = state.drive[d];
		COLORREF accent = accents[d];
		RectF card(pad, pad + k * (cardh + gap), cardw, cardh);
		if (card.Y + card.Height > ch && k)
			card.Height = (std::max)(ch - card.Y, 0.0f);
		AddSpot(R(card), p_card, d);
		{
			LinearGradientBrush cb(PointF(0, card.Y - 1), PointF(0, card.Y + card.Height + 1), C(cardtop), C(cardbottom));
			FillRound(g, card, rad, cb);
			DrawRound(g, card, rad, C(cardline));
		}

		// the badge: the drive's number, and its lamp at the top left
		RectF badge(card.X + inner, card.Y + inner, badgew, line1 + line2);
		{
			WCHAR num[2] = { WCHAR('1' + d), 0 };
			SolidBrush nb(C(dr.in ? accent : Mix(textoff, accent, 60)));
			g.DrawString(num, -1, &fonts->number, RectF(badge.X, badge.Y + F * 0.15f, badge.Width, badge.Height), &center, &nb);
			REAL lr = (std::max)(2.5f, F * 0.22f);
			REAL lx = badge.X + lr + 1, ly = badge.Y + lr + 1;
			if (dr.busy)
			{
				SolidBrush glow(C(lampon, 60));
				g.FillEllipse(&glow, lx - lr * 2.2f, ly - lr * 2.2f, lr * 4.4f, lr * 4.4f);
				SolidBrush led(C(Mix(lampon, white, 40)));
				g.FillEllipse(&led, lx - lr, ly - lr, lr * 2, lr * 2);
			}
			else
			{
				SolidBrush led(C(shadow));
				g.FillEllipse(&led, lx - lr, ly - lr, lr * 2, lr * 2);
				Pen rim(C(cardline), 1);
				g.DrawEllipse(&rim, lx - lr, ly - lr, lr * 2, lr * 2);
			}
		}

		// the file's name and the disk: a click opens the file dialog
		RectF box(badge.X + badge.Width + inner * 0.5f, card.Y + inner, (std::max)(card.X + card.Width - inner - (badge.X + badge.Width + inner * 0.5f), 1.0f), line1 + line2);
		{
			AddSpot(R(box), p_name, d);
			Hit me = { p_name, d, 0 };
			bool hot = hover == me && (pressed.part == p_none || pressed == me);
			if (hot)
			{
				SolidBrush hb(C(white, 14));
				FillRound(g, box, rad * 0.7f, hb);
			}
			REAL tx = box.X + inner * 0.6f, tr = box.X + box.Width - inner * 0.6f;
			// m88-custom: the WP tag, a switch for the disk's write-protect tab: lit while it's protected,
			// faint while it isn't (shown only for a disk in the drive)
			if (dr.open && dr.in)
			{
				RectF need;
				g.MeasureString(L"WP", -1, &fonts->tag, PointF(0, 0), &need);
				REAL pw = need.Width + F * 0.5f, ph = need.Height + 2;
				RectF pill(tr - pw, box.Y + line1 / 2 - ph / 2, pw, ph);
				if (pill.X > tx + F * 3)
				{
					AddSpot(R(pill), p_wp, d);
					Hit wpme = { p_wp, d, 0 };
					bool wphot = hover == wpme && (pressed.part == p_none || pressed == wpme);
					if (dr.wp)
					{
						SolidBrush pb(C(wpcolour, wphot ? 80 : 40));
						FillRound(g, pill, ph / 2, pb);
						DrawRound(g, pill, ph / 2, C(wpcolour, wphot ? 255 : 200));
						SolidBrush wb(C(wphot ? Mix(wpcolour, white, 60) : wpcolour));
						g.DrawString(L"WP", -1, &fonts->tag, pill, &center, &wb);
					}
					else
					{
						if (wphot)
						{
							SolidBrush pb(C(wpcolour, 24));
							FillRound(g, pill, ph / 2, pb);
						}
						DrawRound(g, pill, ph / 2, C(wphot ? wpcolour : textoff, wphot ? 160 : 90));
						SolidBrush wb(C(wphot ? wpcolour : textoff, wphot ? 255 : 150));
						g.DrawString(L"WP", -1, &fonts->tag, pill, &center, &wb);
					}
					tr = pill.X - F * 0.3f;
				}
			}
			if (dr.open)
			{
				SolidBrush tb(C(hot ? white : texton));
				g.DrawString(dr.name, -1, &fonts->name, RectF(tx, box.Y, (std::max)(tr - tx, 1.0f), line1), &left, &tb);
				WCHAR sub[titlelen + 32];
				if (!dr.in || dr.disk < 0)
					swprintf_s(sub, L"%s", Lang::TW(L"No disk").c_str());
				else if (dr.ndisks > 1)
					swprintf_s(sub, L"%d/%d  %s", dr.disk + 1, dr.ndisks, dr.title);
				else
					swprintf_s(sub, L"%s", dr.title);
				SolidBrush sb(C(dr.in ? Mix(textmid, accent, 40) : textoff));
				g.DrawString(sub, -1, &fonts->sub, RectF(tx, box.Y + line1, (std::max)(box.X + box.Width - tx, 1.0f), line2), &left, &sb);
			}
			else
			{
				SolidBrush tb(C(hot ? textmid : textoff));
				g.DrawString(Lang::TW(L"Empty").c_str(), -1, &fonts->name, RectF(tx, box.Y, (std::max)(tr - tx, 1.0f), line1), &left, &tb);
				g.DrawString(Lang::TW(L"Click to open a disk image").c_str(), -1, &fonts->sub, RectF(tx, box.Y + line1, (std::max)(box.X + box.Width - tx, 1.0f), line2), &left, &tb);
			}
		}

		// the buttons
		{
			REAL by = box.Y + box.Height + inner * 0.8f;
			REAL bx = card.X + inner, bw = card.Width - inner * 2;
			const REAL weights[4] = { 1.0f, 1.0f, 1.0f, 1.25f };
			REAL total = 4.25f, room = (std::max)(bw - btngap * 3, 4.0f);
			const std::wstring texts[4] = { Lang::TW(L"Open..."), Lang::TC(L"button", L"No disk"), Lang::TW(L"Eject"), Lang::TW(L"History") };
			const Part parts[4] = { p_open, p_nodisk, p_eject, p_history };
			REAL x = bx;
			for (int i = 0; i < 4; i++)
			{
				REAL bwi = room * weights[i] / total;
				button(RectF(x, by, bwi, btnh), texts[i].c_str(), parts[i], d, i == 3);
				x += bwi + btngap;
			}
		}
	}

	// --- the disks of the sets in the drives
	if (list.Height >= rowh)
	{
		int ngroups = 0;
		for (int i = 0; i < 2; i++)
			if (state.group[i].used)
				ngroups++;
		Region clip(list);
		g.SetClip(&clip);
		if (!ngroups)
		{
			SolidBrush tb(C(textoff));
			g.DrawString(Lang::TW(L"The disks of the image in the drives show here").c_str(), -1, &fonts->sub,
						 RectF(list.X, list.Y, list.Width, (std::min)(list.Height, rowh * 2)), &center, &tb);
			scrollmax = scroll = 0;
		}
		else
		{
			REAL total = 0;
			for (int i = 0; i < 2; i++)
				if (state.group[i].used)
					total += headh + rowh * state.group[i].ndisks + (i ? gap : 0);
			scrollmax = Max(0, int(total - list.Height + 0.5f));
			scroll = Limit(scroll, scrollmax, 0);
			REAL y = list.Y - scroll;
			for (int gi = 0; gi < 2; gi++)
			{
				const Group& grp = state.group[gi];
				if (!grp.used)
					continue;
				if (gi && state.group[0].used)
					y += gap;
				// the set's heading: its name, in the colour of its drive
				{
					SolidBrush hb(C(Mix(textmid, accents[grp.drive], 90)));
					WCHAR head[namelen + 16];
					swprintf_s(head, L"%s", grp.name);
					g.DrawString(head, -1, &fonts->button, RectF(list.X + inner * 0.5f, y, list.Width - inner, headh), &left, &hb);
					Pen ln(C(cardline), 1);
					g.DrawLine(&ln, list.X, y + headh - 1, list.X + list.Width, y + headh - 1);
				}
				y += headh;
				for (int i = 0; i < grp.ndisks; i++, y += rowh)
				{
					if (y + rowh < list.Y || y > list.Y + list.Height)
						continue;
					RectF row(list.X, y + 1, list.Width, rowh - 2);
					bool in1 = grp.in[0] == i, in2 = grp.in[1] == i;
					Hit me = { p_row, grp.drive, i };
					RECT rr = R(row);
					rr.top = Max(rr.top, LONG(list.Y)), rr.bottom = Min(rr.bottom, LONG(list.Y + list.Height));
					AddSpot(rr, p_row, grp.drive, i);
					bool hot = (hover.part == p_row || hover.part == p_chip1 || hover.part == p_chip2)
							   && hover.drive == grp.drive && hover.index == i;
					// in a drive: tinted with its colour (both: drive 1's)
					if (in1 || in2)
					{
						SolidBrush ib(C(accents[in1 ? 0 : 1], hot ? 46 : 30));
						FillRound(g, row, rad * 0.6f, ib);
					}
					else if (hot)
					{
						SolidBrush ib(C(white, (pressed == me) ? 8 : 16));
						FillRound(g, row, rad * 0.6f, ib);
					}
					// 1 and 2 at the right
					REAL cs = (std::min)(rowh * 0.72f, F * 1.4f);
					REAL cy = row.Y + (row.Height - cs) / 2;
					REAL cx2 = row.X + row.Width - inner * 0.5f - cs, cx1 = cx2 - cs - btngap;
					for (int t = 0; t < 2; t++)
					{
						RectF chip(t ? cx2 : cx1, cy, cs, cs);
						Part cp = t ? p_chip2 : p_chip1;
						RECT crc = R(chip);
						if (crc.top >= LONG(list.Y) && crc.bottom <= LONG(list.Y + list.Height))
							AddSpot(crc, cp, grp.drive, i);
						Hit chit = { cp, grp.drive, i };
						bool lit = t ? in2 : in1;
						bool chot = hover == chit && !lit;
						WCHAR num[2] = { WCHAR('1' + t), 0 };
						if (lit)
						{
							SolidBrush fb(C(accents[t]));
							FillRound(g, chip, cs * 0.28f, fb);
							SolidBrush nb(C(shadow));
							g.DrawString(num, -1, &fonts->button, chip, &center, &nb);
						}
						else
						{
							SolidBrush fb(C(chot ? Mix(boxtop, accents[t], 60) : shadow, chot ? 255 : 160));
							FillRound(g, chip, cs * 0.28f, fb);
							DrawRound(g, chip, cs * 0.28f, C(Mix(cardline, accents[t], chot ? 200 : 70)));
							SolidBrush nb(C(chot ? texton : Mix(textoff, accents[t], 50)));
							g.DrawString(num, -1, &fonts->button, chip, &center, &nb);
						}
					}
					// the disk's number and name, and WP
					REAL nx = row.X + inner * 0.5f, nw = F * 1.6f;
					WCHAR idx[8];
					swprintf_s(idx, L"%d", i + 1);
					SolidBrush ib(C(in1 || in2 ? textmid : textoff));
					g.DrawString(idx, -1, &fonts->list, RectF(nx, row.Y, nw, row.Height), &center, &ib);
					REAL lx = nx + nw + inner * 0.3f, lr = cx1 - btngap;
					if (grp.disk[i].wp)
					{
						RectF need;
						g.MeasureString(L"WP", -1, &fonts->tag, PointF(0, 0), &need);
						REAL pw = need.Width + F * 0.4f, ph = need.Height;
						RectF pill(lr - pw, row.Y + row.Height / 2 - ph / 2, pw, ph);
						if (pill.X > lx + F * 3)
						{
							DrawRound(g, pill, ph / 2, C(wpcolour, 150));
							SolidBrush wb(C(wpcolour, 220));
							g.DrawString(L"WP", -1, &fonts->tag, pill, &center, &wb);
							lr = pill.X - F * 0.3f;
						}
					}
					SolidBrush lb(C(in1 || in2 || hot ? texton : textmid));
					g.DrawString(grp.disk[i].label, -1, &fonts->list, RectF(lx, row.Y, (std::max)(lr - lx, 1.0f), row.Height), &left, &lb);
				}
			}
			// a hint that there's more above / below
			if (scrollmax > 0)
			{
				REAL fade = F * 1.2f;
				if (scroll > 0)
				{
					LinearGradientBrush fb(PointF(0, list.Y - 1), PointF(0, list.Y + fade), C(bgtop, 230), C(bgtop, 0));
					g.FillRectangle(&fb, RectF(list.X, list.Y, list.Width, fade));
				}
				if (scroll < scrollmax)
				{
					REAL b = list.Y + list.Height;
					LinearGradientBrush fb(PointF(0, b - fade - 1), PointF(0, b + 1), C(bgbottom, 0), C(bgbottom, 230));
					g.FillRectangle(&fb, RectF(list.X, b - fade, list.Width, fade));
				}
			}
		}
		g.ResetClip();
	}
	else
		scrollmax = scroll = 0;
}
