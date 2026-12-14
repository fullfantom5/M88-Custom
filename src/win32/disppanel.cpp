// ---------------------------------------------------------------------------
//	M88-Custom: Screen -> Display panel
// ---------------------------------------------------------------------------
//	The picture's settings as rows of buttons: Monitor, Display, Shader, then the CRT filters (Scanlines,
//	Mask, Mask pitch, Sharpness, Brightness, Glow, Breathing, Vignette, Corner blur), Plasma levels and
//	Rotation. They were submenus of Screen; Screen settings... still has most of them, with a preview. A button sends the
//	command its menu item sent, so it does exactly what the menu did, and the panel shows the settings
//	as they are however they were changed (the dialog, Alt+F9). A row that does nothing for the display
//	chosen is dimmed and can't be clicked, as the menu greyed it: the CRT rows only for a CRT, Mask and
//	Mask pitch only for a colour CRT, Glow for anything but Direct, Plasma levels only for Plasma, and
//	everything but Monitor without Direct3D 11 (Monitor's 24 kHz buttons in N80 mode).
//
//	A click doesn't take the focus from the main window (as Quick buttons). It's a monitor window: it
//	docks and snaps, Ctrl+wheel sizes its text, and the wheel scrolls it when it's taller than the
//	window. The buttons flow into as many lines as the width needs; with room, the names stand to the
//	left of their row. Drawn with GDI+ in the Sound meter's colours.

#include "headers.h"
#include "resource.h"
#include "disppanel.h"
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
	const COLORREF accent = RGB(0x3d, 0xd6, 0xb5);		// teal
	const COLORREF white = RGB(0xff, 0xff, 0xff);

	// ---------------------------------------------------------------------------
	//	The rows: each button is the command its old Screen menu item sent, and the value it sets
	//
	struct Opt
	{
		const WCHAR* text;
		UINT command;
		int value;
	};

	// when a row does something (the menu's rules)
	enum { e_any, e_crt, e_colour, e_glow, e_plasma, e_always };	// (e_always: also without Direct3D 11)

	struct Row
	{
		const WCHAR* label;
		int DisplayPanel::State::* field;		// the value its buttons choose (0 for Shader: its own)
		const Opt* opts;
		int nopts;
		int enable;
		const WCHAR* toggle;					// an on/off button after the others (0: none)
		UINT togglecommand;
		int DisplayPanel::State::* togglefield;
	};

	// Config::screendisplay: disp_crt 0, disp_direct 1, disp_plasma 2, disp_green 3, disp_white 4,
	// disp_amber 5, disp_digital 6
	const Opt dispopts[] =
	{
		{ L"Direct", IDM_CRTDIRECT, 1 }, { L"Analogue RGB", IDM_DISP_CRT, 0 }, { L"Digital RGB", IDM_DISP_DIGITAL, 6 },
		{ L"Green", IDM_DISP_GREEN, 3 }, { L"Amber", IDM_DISP_AMBER, 5 }, { L"White", IDM_DISP_WHITE, 4 },
		{ L"Plasma", IDM_DISP_PLASMA, 2 },
	};
	const Opt scanopts[] = { { L"Off", IDM_CRTSCAN_0, 0 }, { L"Weak", IDM_CRTSCAN_1, 1 }, { L"Medium", IDM_CRTSCAN_2, 2 }, { L"Strong", IDM_CRTSCAN_3, 3 } };
	const Opt maskopts[] =
	{
		{ L"None", IDM_CRTMASK_0, 0 }, { L"Aperture grille", IDM_CRTMASK_1, 1 }, { L"Aperture (FD, flat)", IDM_CRTMASK_4, 4 },
		{ L"Shadow mask", IDM_CRTMASK_2, 2 }, { L"Slot mask", IDM_CRTMASK_3, 3 },
	};
	const Opt pitchopts[] = { { L"Pixel", IDM_CRTPITCH_0, 0 }, { L"0.25 mm", IDM_CRTPITCH_1, 1 }, { L"0.31 mm", IDM_CRTPITCH_2, 2 }, { L"0.39 mm", IDM_CRTPITCH_3, 3 } };
	const Opt sharpopts[] = { { L"Sharp", IDM_CRTSHARP_0, 0 }, { L"Normal", IDM_CRTSHARP_1, 1 }, { L"Soft", IDM_CRTSHARP_2, 2 } };
	const Opt brightopts[] = { { L"Low", IDM_CRTBRIGHT_0, 0 }, { L"Normal", IDM_CRTBRIGHT_1, 1 }, { L"High", IDM_CRTBRIGHT_2, 2 } };
	const Opt glowopts[] = { { L"Off", IDM_CRTGLOW_0, 0 }, { L"Weak", IDM_CRTGLOW_1, 1 }, { L"Normal", IDM_CRTGLOW_2, 2 }, { L"Strong", IDM_CRTGLOW_3, 3 } };
	const Opt breathopts[] = { { L"Off", IDM_CRTBREATH_0, 0 }, { L"Weak", IDM_CRTBREATH_1, 1 }, { L"Normal", IDM_CRTBREATH_2, 2 }, { L"Strong", IDM_CRTBREATH_3, 3 } };
	const Opt vigopts[] = { { L"Off", IDM_CRTVIGNETTE_0, 0 }, { L"Weak", IDM_CRTVIGNETTE_1, 1 }, { L"Normal", IDM_CRTVIGNETTE_2, 2 }, { L"Strong", IDM_CRTVIGNETTE_3, 3 } };
	const Opt cbluropts[] = { { L"Off", IDM_CRTCBLUR_0, 0 }, { L"Weak", IDM_CRTCBLUR_1, 1 }, { L"Normal", IDM_CRTCBLUR_2, 2 }, { L"Strong", IDM_CRTCBLUR_3, 3 } };
	const Opt plasmaopts[] = { { L"2", IDM_PLASMALV_0, 0 }, { L"4", IDM_PLASMALV_1, 1 }, { L"8", IDM_PLASMALV_2, 2 }, { L"16", IDM_PLASMALV_3, 3 } };
	// State::monitor (values 2 and 3 are 24 kHz)
	const Opt monitoropts[] =
	{
		{ L"15 kHz", IDM_MONITOR_15K, 0 }, { L"15 kHz, no even lines", IDM_MONITOR_15K_NOEVEN, 1 },
		{ L"24 kHz", IDM_MONITOR_24K, 2 }, { L"24 kHz, even lines", IDM_MONITOR_24K_EVEN, 3 },
	};
	const Opt rotateopts[] = { { L"0\x00b0", IDM_ROTATE_0, 0 }, { L"90\x00b0", IDM_ROTATE_90, 1 }, { L"180\x00b0", IDM_ROTATE_180, 2 }, { L"270\x00b0", IDM_ROTATE_270, 3 } };

#define OPTS(a) a, int(sizeof(a) / sizeof(a[0]))
	typedef DisplayPanel::State S;
	const Row rows[] =
	{
		{ L"Monitor", &S::monitor, OPTS(monitoropts), e_always, 0, 0, 0 },
		{ L"Display", &S::disp, OPTS(dispopts), e_any, 0, 0, 0 },
		{ L"Shader", 0, 0, 0, e_any, 0, 0, 0 },
		{ L"Scanlines", &S::scan, OPTS(scanopts), e_crt, 0, 0, 0 },
		{ L"Mask", &S::mask, OPTS(maskopts), e_colour, 0, 0, 0 },
		{ L"Mask pitch", &S::pitch, OPTS(pitchopts), e_colour, 0, 0, 0 },
		{ L"Sharpness", &S::sharp, OPTS(sharpopts), e_crt, 0, 0, 0 },
		{ L"Brightness", &S::bright, OPTS(brightopts), e_crt, 0, 0, 0 },
		{ L"Glow", &S::glow, OPTS(glowopts), e_glow, 0, 0, 0 },
		{ L"Breathing", &S::breath, OPTS(breathopts), e_crt, L"Expand when bright", IDM_CRTBREATH_EXPAND, &S::breathexp },
		{ L"Vignette", &S::vignette, OPTS(vigopts), e_crt, 0, 0, 0 },
		{ L"Corner blur", &S::cblur, OPTS(cbluropts), e_crt, 0, 0, 0 },
		{ L"Plasma levels", &S::plasmalv, OPTS(plasmaopts), e_plasma, L"Dim lit background", IDM_PLASMABG, &S::plasmabg },
		{ L"Rotation", &S::rotate, OPTS(rotateopts), e_any, 0, 0, 0 },
	};
#undef OPTS
	const int nrows = int(sizeof(rows) / sizeof(rows[0]));

	bool RowEnabled(int e, const DisplayPanel::State& s)
	{
		if (e == e_always)
			return true;
		if (!s.canfilter)
			return false;
		bool iscrt = s.disp == 0 || s.disp == 3 || s.disp == 4 || s.disp == 5 || s.disp == 6;
		switch (e)
		{
		case e_crt:		return iscrt;
		case e_colour:	return s.disp == 0 || s.disp == 6;
		case e_glow:	return s.disp != 1;
		case e_plasma:	return s.disp == 2;
		}
		return true;
	}
}

// the fonts at the windows' text size (pixels)
struct DisplayPanel::Fonts
{
	int fh;
	FontFamily family;
	Font label, chip;
	Fonts(int h)
	: fh(h), family(L"Segoe UI"),
	  label(&family, (std::max)(h * 0.80f, 9.0f), FontStyleBold, UnitPixel),
	  chip(&family, (std::max)(h * 0.86f, 9.0f), FontStyleRegular, UnitPixel)
	{
	}
};

DisplayPanel::DisplayPanel()
: source(0), action(0), ctx(0), hover(-1), pressed(-1), tracking(false), scroll(0), contenth(0), gdiplus(0), fonts(0)
{
	memset(&state, 0, sizeof(state));
}

DisplayPanel::~DisplayPanel()
{
	delete fonts;
	if (gdiplus)
		GdiplusShutdown(gdiplus);
}

bool DisplayPanel::Init(Source s, Action a, void* c)
{
	source = s, action = a, ctx = c;
	GdiplusStartupInput in;
	if (GdiplusStartup(&gdiplus, &in, 0) != Ok)
		gdiplus = 0;
	if (!WinMonitor::Init(MAKEINTRESOURCE(IDD_DISPPANEL), "MonitorDisplayPanel", 72, 36))
		return false;
	SetUpdateTimer(250);		// (the settings also change from Screen settings... and Alt+F9)
	return true;
}

void DisplayPanel::Start()
{
	SetUpdateTimer(250);
}

int DisplayPanel::HitTest(LPARAM lp)
{
	POINT pt = { short(LOWORD(lp)), short(HIWORD(lp)) };
	for (size_t i = 0; i < chips.size(); i++)
		if (chips[i].enabled && PtInRect(&chips[i].rect, pt))
			return int(i);
	return -1;
}

void DisplayPanel::Track(HWND hdlg)
{
	if (tracking)
		return;
	TRACKMOUSEEVENT t = { sizeof(t), TME_LEAVE, hdlg, 0 };
	tracking = TrackMouseEvent(&t) != FALSE;
}

void DisplayPanel::ScrollBy(int dy)
{
	RECT cr;
	if (!GetClientRect(GetHWnd(), &cr))
		return;
	int s = Limit(scroll + dy, Max(0, contenth - int(cr.bottom)), 0);
	if (s != scroll)
	{
		scroll = s;
		hover = -1;
		Update();
	}
}

BOOL DisplayPanel::DlgProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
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
		// redrawn only when a setting changed (WinMonitor would redraw every time)
		if (source)
		{
			State s;
			memset(&s, 0, sizeof(s));
			source(ctx, &s);
			if (s != state)
				Update();
		}
		return TRUE;

	case WM_MOUSEWHEEL:
		// the wheel scrolls; Ctrl+wheel sizes the text, as in every monitor window
		if (!(GET_KEYSTATE_WPARAM(wp) & MK_CONTROL))
		{
			int fh = Max(8, GetFontHeightPx());
			ScrollBy(-GET_WHEEL_DELTA_WPARAM(wp) * fh * 3 / WHEEL_DELTA);
			return TRUE;
		}
		break;

	case WM_MOUSEACTIVATE:
		// a click on a floating panel leaves the main window active, so the keys go on working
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
			if (HitTest(MAKELPARAM(pt.x, pt.y)) >= 0)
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
			if (h >= 0)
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
				action(ctx, chips[p].command);	// let go over the same button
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
void DisplayPanel::DrawMain(HDC dc, bool)
{
	HWND hwnd = GetHWnd();
	RECT cr;
	int fh = GetFontHeightPx();
	if (!gdiplus || !hwnd || !GetClientRect(hwnd, &cr) || fh <= 0)
	{
		WinMonitor::DrawMain(dc, true);
		return;
	}
	memset(&state, 0, sizeof(state));
	if (source)
		source(ctx, &state);
	if (!fonts || fonts->fh != fh)
	{
		delete fonts;
		fonts = new Fonts(fh);
	}

	Graphics g(dc);
	g.SetSmoothingMode(SmoothingModeAntiAlias);
	g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
	g.SetPixelOffsetMode(PixelOffsetModeHalf);
	REAL cw = REAL(cr.right), ch = REAL(cr.bottom);
	{
		LinearGradientBrush bg(PointF(0, -1), PointF(0, (std::max)(ch, 1.0f) + 1), C(bgtop), C(bgbottom));
		g.FillRectangle(&bg, RectF(0, 0, cw, ch));
	}

	StringFormat left, center;
	left.SetLineAlignment(StringAlignmentCenter);
	left.SetFormatFlags(StringFormatFlagsNoWrap);
	left.SetTrimming(StringTrimmingEllipsisCharacter);
	center.SetAlignment(StringAlignmentCenter);
	center.SetLineAlignment(StringAlignmentCenter);
	center.SetFormatFlags(StringFormatFlagsNoWrap);

	const REAL pad = REAL(Max(8, fh * 3 / 4)), chiph = fh * 1.55f, chipgap = (std::max)(3.0f, fh * 0.32f);
	const REAL chippad = fh * 0.62f, rowgap = fh * 0.62f, rad = chiph * 0.28f;
	const REAL boxw = fh * 0.62f;		// the tick box on an on/off button

	// the names to the left of their row when there's room for them and a few buttons
	REAL labelw = 0;
	for (int r = 0; r < nrows; r++)
	{
		RectF box;
		g.MeasureString(rows[r].label, -1, &fonts->label, PointF(0, 0), &box);
		labelw = (std::max)(labelw, box.Width);
	}
	labelw += fh * 0.8f;
	bool side = cw - pad * 2 - labelw >= fh * 15;
	REAL right = cw - pad;

	// the buttons of every row, laid out then drawn
	chips.clear();
	REAL y = pad - scroll;
	for (int r = 0; r < nrows; r++)
	{
		const Row& row = rows[r];
		bool en = RowEnabled(row.enable, state);

		// this row's buttons: text, command, whether it's the one chosen, whether it's an on/off one
		struct B { const WCHAR* text; UINT command; bool on, tick, enabled; };
		B bs[maxshaders + 4];
		int nb = 0;
		if (!row.field)
		{
			// Shader: Off, the presets in the list, and the list itself (Options -> Shader)
			bs[nb++] = { L"Off", UINT(IDM_SHADER_OFF), state.shadersel == 0, false, en };
			for (int k = 0; k < state.nshaders && nb < maxshaders + 1; k++)
				bs[nb++] = { state.shadername[k], UINT(IDM_SHADER_1 + state.shaderk[k]), state.shadersel == state.shaderk[k] + 1, false, en };
			bs[nb++] = { L"Edit list\x2026", UINT(IDM_SHADER_LIST), false, false, true };
		}
		else
		{
			for (int i = 0; i < row.nopts; i++)
			{
				// (24 kHz greyed in N80 mode, as in the menu)
				bool off24 = row.field == &S::monitor && row.opts[i].value >= 2 && state.no24k;
				bs[nb++] = { row.opts[i].text, row.opts[i].command, state.*row.field == row.opts[i].value, false, en && !off24 };
			}
			if (row.toggle)
				bs[nb++] = { row.toggle, row.togglecommand, state.*row.togglefield != 0, true, en };
		}

		// the name: beside the first line, or on its own line above
		REAL x0 = pad;
		SolidBrush lb(C(en ? textmid : textoff));
		if (side)
		{
			g.DrawString(row.label, -1, &fonts->label, RectF(pad, y, labelw, chiph), &left, &lb);
			x0 = pad + labelw;
		}
		else
		{
			g.DrawString(row.label, -1, &fonts->label, RectF(pad, y, right - pad, fh * 1.25f), &left, &lb);
			y += fh * 1.3f;
		}

		REAL x = x0;
		for (int i = 0; i < nb; i++)
		{
			const B& b = bs[i];
			RectF tb;
			g.MeasureString(b.text, -1, &fonts->chip, PointF(0, 0), &tb);
			REAL w = tb.Width + chippad * 2 + (b.tick ? boxw + fh * 0.35f : 0);
			w = (std::min)(w, (std::max)(right - x0, fh * 3.0f));		// (a long preset name is cut short)
			if (x > x0 && x + w > right)
				x = x0, y += chiph + chipgap;		// onto the next line
			RectF face(x, y, w, chiph);

			Chip c;
			c.rect.left = LONG(x), c.rect.top = LONG(y);
			c.rect.right = LONG(x + w + 0.5f), c.rect.bottom = LONG(y + chiph + 0.5f);
			c.command = b.command;
			c.enabled = b.enabled;
			int idx = int(chips.size());
			chips.push_back(c);

			if (face.Y + face.Height >= 0 && face.Y <= ch)
			{
				bool hot = b.enabled && hover == idx && (pressed < 0 || pressed == idx);
				bool down = b.enabled && pressed == idx && hover == idx;
				bool sel = b.on && !b.tick;
				int alpha = b.enabled ? 255 : 120;
				COLORREF top = sel ? Mix(keytop, accent, 70) : keytop, bottom = sel ? Mix(keybottom, accent, 45) : keybottom;
				if (hot)
					top = Mix(top, white, down ? 6 : 24), bottom = Mix(bottom, white, down ? 0 : 12);
				LinearGradientBrush fb(PointF(0, face.Y - 1), PointF(0, face.Y + face.Height + 1), C(top, alpha), C(bottom, alpha));
				FillRound(g, face, rad, fb);
				DrawRound(g, face, rad, C(sel ? accent : Mix(keyline, accent, hot ? 90 : 0), alpha), sel ? 1.5f : 1.0f);

				RectF text = face;
				if (b.tick)
				{
					// a tick box, filled while it's on
					RectF box(face.X + chippad * 0.8f, face.Y + (chiph - boxw) / 2, boxw, boxw);
					if (b.on)
					{
						SolidBrush on(C(accent, alpha));
						FillRound(g, box, boxw * 0.22f, on);
						Pen tick(C(bgbottom, alpha), (std::max)(1.5f, fh * 0.11f));
						PointF pts[3] = { PointF(box.X + boxw * 0.22f, box.Y + boxw * 0.52f), PointF(box.X + boxw * 0.43f, box.Y + boxw * 0.73f),
										  PointF(box.X + boxw * 0.80f, box.Y + boxw * 0.28f) };
						g.DrawLines(&tick, pts, 3);
					}
					else
						DrawRound(g, box, boxw * 0.22f, C(keyline, alpha), 1.2f);
					REAL tx = box.X + boxw + fh * 0.35f;
					text = RectF(tx, face.Y, face.X + face.Width - tx - chippad * 0.6f, face.Height);
				}
				else
					text = RectF(face.X + chippad * 0.5f, face.Y, face.Width - chippad, face.Height);
				SolidBrush tbr(C(!b.enabled ? textoff : sel ? Mix(accent, white, 170) : hot ? texton : textmid));
				g.DrawString(b.text, -1, &fonts->chip, text, b.tick ? &left : &center, &tbr);
			}
			x += w + chipgap;
		}
		y += chiph + rowgap;

		// a faint line between the rows
		if (r + 1 < nrows)
		{
			Pen line(C(cardline, 160), 1);
			g.DrawLine(&line, pad, y - rowgap / 2, right, y - rowgap / 2);
		}
	}
	contenth = int(y + scroll - rowgap + pad);

	// scrolled too far for this size (it grew, or the text got smaller): come back and draw again
	int maxscroll = Max(0, contenth - int(cr.bottom));
	if (scroll > maxscroll)
	{
		scroll = maxscroll;
		DrawMain(dc, true);
		return;
	}
	// where it's scrolled to, when not all of it fits
	if (contenth > cr.bottom)
	{
		REAL th = (std::max)(fh * 1.5f, ch * ch / contenth);
		REAL ty = (ch - th) * scroll / maxscroll;
		SolidBrush thumb(C(keyline, 200));
		FillRound(g, RectF(cw - 5, ty + 2, 3, th - 4), 1.5f, thumb);
	}
}
