// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Game info
// ---------------------------------------------------------------------------
//	A card for each drive: what the game database knows of the disk in it. The disk is hashed when it
//	goes in (WinUI, from the image file: CRC32, size, SHA-1 and content hash of this disk's own bytes),
//	and looked up in gamedb.json (GameDB::Lookup). A card shows how it was found (in the database, the
//	same disk with another D88 header, a copy the game saved into, or not at all), the title (Japanese
//	first, then romanized), publisher, date, genre and price, the disk's place in its set, the machine
//	and hardware it runs on, and the modes and clock it needs against the machine's settings now: when
//	they differ, Apply sets them (and resets), and Restore my settings puts back what Apply changed.
//	Nothing is set by itself: the database may be wrong. Then how it saves and starts, other notes,
//	protection and dump notes, and the image's file, D88 name and CRC32 (Copy puts the CRC32 on the
//	clipboard).
//
//	The title bar menu can put samples in the database's place, to try the window out without one.
//	It's a monitor window: it docks and snaps, Ctrl+wheel sizes its text, the wheel
//	scrolls it, and a click doesn't take the focus from the main window. Drawn with GDI+ in the Sound
//	meter's colours.

#include "headers.h"
#include "resource.h"
#include "gameinfo.h"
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
	using GdipDraw::Wide;

	// the Sound meter's colours
	const COLORREF bgtop = RGB(0x15, 0x17, 0x2c), bgbottom = RGB(0x08, 0x09, 0x15);
	const COLORREF card = RGB(0x19, 0x1c, 0x31), cardline = RGB(0x2c, 0x30, 0x50);
	const COLORREF textoff = RGB(0x5c, 0x62, 0x83), texton = RGB(0xe8, 0xea, 0xf6), textmid = RGB(0xb4, 0xba, 0xd8);
	const COLORREF textdim = RGB(0x8c, 0x93, 0xb8);
	const COLORREF keytop = RGB(0x2c, 0x31, 0x55), keybottom = RGB(0x1f, 0x23, 0x40), keyline = RGB(0x4c, 0x54, 0x88);
	const COLORREF teal = RGB(0x3d, 0xd6, 0xb5), sand = RGB(0xf2, 0xc4, 0x6d), lavender = RGB(0xa9, 0x9c, 0xff);
	const COLORREF coral = RGB(0xf2, 0x77, 0x7a), apricot = RGB(0xf4, 0xb3, 0x6b);
	const COLORREF white = RGB(0xff, 0xff, 0xff);

	// how a disk was found: its colour and words
	COLORREF MatchColour(GameDB::Match m)
	{
		switch (m)
		{
		case GameDB::m_exact:	return teal;
		case GameDB::m_header:	return sand;
		case GameDB::m_saved:	return lavender;
		}
		return textdim;
	}

	const WCHAR* MatchText(GameDB::Match m, bool tape)
	{
		switch (m)
		{
		case GameDB::m_exact:	return L"In the database";
		case GameDB::m_header:	return tape ? L"Same tape, other file" : L"Same disk, other header";
		case GameDB::m_saved:	return L"Saved copy";
		}
		return L"Not in the database";
	}

	const WCHAR* ModeName(int m)
	{
		switch (m)
		{
		case 0x00:	return L"N";
		case 0x02:	return L"N80";
		case 0x12:	return L"N80SR";
		case 0x20:	return L"V1S";
		case 0x21:	return L"V1H";
		case 0x31:	return L"V2";
		case 0x71:	return L"V2 + CD";
		}
		return L"?";
	}

	std::wstring ClockName(int clock)
	{
		WCHAR s[32];
		if (clock % 10)
			swprintf(s, 32, L"%d.%d MHz", clock / 10, clock % 10);
		else
			swprintf(s, 32, L"%d MHz", clock / 10);
		return s;
	}

	std::wstring W(const char* s)
	{
		WCHAR w[MAX_PATH];
		Wide(s, w, MAX_PATH);
		return w;
	}
}

// the fonts at the windows' text size (pixels): a Japanese UI font, as titles and names are Japanese
// (GDI+ doesn't fall back to another font for characters the font lacks)
struct GameInfo::Fonts
{
	int fh;
	FontFamily* family;
	Font* title;
	Font* text;
	Font* bold;
	Font* smallf;
	Font* label;
	Fonts(int h) : fh(h), family(0)
	{
		static const WCHAR* const names[] = { L"Yu Gothic UI", L"Meiryo UI", L"MS UI Gothic", L"Segoe UI" };
		for (int i = 0; i < 4 && !family; i++)
		{
			family = new FontFamily(names[i]);
			if (family->GetLastStatus() != Ok)
				delete family, family = 0;
		}
		if (!family)
			family = FontFamily::GenericSansSerif()->Clone();
		title = new Font(family, (std::max)(h * 1.25f, 12.0f), FontStyleBold, UnitPixel);
		text = new Font(family, (std::max)(h * 0.86f, 9.0f), FontStyleRegular, UnitPixel);
		bold = new Font(family, (std::max)(h * 0.86f, 9.0f), FontStyleBold, UnitPixel);
		smallf = new Font(family, (std::max)(h * 0.76f, 8.0f), FontStyleRegular, UnitPixel);
		label = new Font(family, (std::max)(h * 0.70f, 8.0f), FontStyleBold, UnitPixel);
	}
	~Fonts()
	{
		delete title, delete text, delete bold, delete smallf, delete label, delete family;
	}
};

GameInfo::GameInfo()
: source(0), action(0), ctx(0), hover(-1), pressed(-1), tracking(false), scroll(0), contenth(0), copied(0),
  gdiplus(0), fonts(0)
{
	memset(&state, 0, sizeof(state));
}

GameInfo::~GameInfo()
{
	delete fonts;
	if (gdiplus)
		GdiplusShutdown(gdiplus);
}

bool GameInfo::Init(Source s, Action a, void* c)
{
	source = s, action = a, ctx = c;
	GdiplusStartupInput in;
	if (GdiplusStartup(&gdiplus, &in, 0) != Ok)
		gdiplus = 0;
	if (!WinMonitor::Init(MAKEINTRESOURCE(IDD_GAMEINFO), "MonitorGameInfo", 60, 46))
		return false;
	SetUpdateTimer(250);		// (disks go in and out, and settings change, from everywhere)
	return true;
}

void GameInfo::Start()
{
	SetUpdateTimer(250);
}

int GameInfo::HitTest(LPARAM lp)
{
	POINT pt = { short(LOWORD(lp)), short(HIWORD(lp)) };
	for (size_t i = 0; i < chips.size(); i++)
		if (chips[i].enabled && PtInRect(&chips[i].rect, pt))
			return int(i);
	return -1;
}

void GameInfo::Track(HWND hdlg)
{
	if (tracking)
		return;
	TRACKMOUSEEVENT t = { sizeof(t), TME_LEAVE, hdlg, 0 };
	tracking = TrackMouseEvent(&t) != FALSE;
}

void GameInfo::ScrollBy(int dy)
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

void GameInfo::CheckMock()
{
	HMENU hsys = GetSystemMenu(GetHWnd(), FALSE);
	for (int i = 0; hsys && i < GameDB::mock_count; i++)
		CheckMenuItem(hsys, sc_mock + 16 * i, MF_BYCOMMAND | (GameDB::GetMock() == i ? MF_CHECKED : MF_UNCHECKED));
}

void GameInfo::Click(HWND hdlg, const Chip& c)
{
	switch (c.kind)
	{
	case c_apply:
		if (action)
			action(ctx, a_apply, c.basicmode, c.clock);
		break;
	case c_restore:
		if (action)
			action(ctx, a_restore, 0, 0);
		break;
	case c_copy:
		{
			// the CRC32 as text, as d88scanner and the DAT files write it
			const Drive& d = state.drive[c.drive];
			char s[16];
			wsprintf(s, "%08X", d.crc32);
			if (OpenClipboard(hdlg))
			{
				EmptyClipboard();
				HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, strlen(s) + 1);
				if (hg)
				{
					memcpy(GlobalLock(hg), s, strlen(s) + 1);
					GlobalUnlock(hg);
					if (!SetClipboardData(CF_TEXT, hg))
						GlobalFree(hg);
				}
				CloseClipboard();
				copied = d.crc32;
			}
		}
		break;
	}
	Update();
}

BOOL GameInfo::DlgProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_INITDIALOG:
		{
			hover = pressed = -1;
			tracking = false;
			BOOL r = WinMonitor::DlgProc(hdlg, msg, wp, lp);
			HMENU hsys = GetSystemMenu(hdlg, FALSE);
			if (hsys)
			{
				AppendMenu(hsys, MF_SEPARATOR, 0, 0);
				for (int i = 0; i < GameDB::mock_count; i++)
					AppendMenu(hsys, MF_STRING | (GameDB::GetMock() == i ? MF_CHECKED : 0), sc_mock + 16 * i, GameDB::mocknames[i]);
			}
			ShowScrollBar(hdlg, SB_VERT, FALSE);
			return r;
		}

	case WM_SYSCOMMAND:
		{
			int id = int(wp & 0xfff0);
			if (id >= sc_mock && id < sc_mock + 16 * GameDB::mock_count)
			{
				GameDB::SetMock((id - sc_mock) / 16);
				CheckMock();
				Update();
				return TRUE;
			}
		}
		break;

	case WM_TIMER:
		// redrawn only when a disk or a setting changed (WinMonitor would redraw every time)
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
			if (HitTest(lp) == p)
			{
				Chip c = chips[p];
				Click(hdlg, c);			// let go over the same button
			}
			else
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
//	Laid out and drawn every time, into the picture WinMonitor keeps. Each card is laid out twice: once
//	to measure it (for its background), then drawn
//
void GameInfo::DrawMain(HDC dc, bool)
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

	StringFormat left, center, wrap;
	left.SetLineAlignment(StringAlignmentCenter);
	left.SetFormatFlags(StringFormatFlagsNoWrap);
	left.SetTrimming(StringTrimmingEllipsisCharacter);
	center.SetAlignment(StringAlignmentCenter);
	center.SetLineAlignment(StringAlignmentCenter);
	center.SetFormatFlags(StringFormatFlagsNoWrap);
	wrap.SetTrimming(StringTrimmingWord);

	const REAL pad = REAL(Max(8, fh * 3 / 4)), ip = fh * 0.9f;		// around the cards, inside them
	const REAL chiph = fh * 1.45f, chipgap = (std::max)(3.0f, fh * 0.32f), chippad = fh * 0.6f;
	const REAL pillh = fh * 1.2f, line = fh * 1.3f;
	const REAL cardx = pad, cardw = (std::max)(cw - pad * 2, fh * 10.0f);
	const REAL x0 = cardx + ip, iw = cardw - ip * 2;
	const REAL lw = (std::min)(fh * 6.5f, iw * 0.3f);		// the field names' column
	const int mock = GameDB::GetMock();

	chips.clear();

	// a word in a rounded outline (the set's disks, what a game needs); returns its width
	auto pill = [&](bool draw, REAL x, REAL y, const std::wstring& text, COLORREF col, bool filled) -> REAL
	{
		RectF tb;
		g.MeasureString(text.c_str(), -1, fonts->smallf, PointF(0, 0), &tb);
		REAL w = tb.Width + fh * 0.9f;
		if (draw)
		{
			RectF face(x, y, w, pillh);
			SolidBrush fill(C(col, filled ? 60 : 18));
			FillRound(g, face, pillh / 2, fill);
			DrawRound(g, face, pillh / 2, C(col, filled ? 230 : 150), 1.0f);
			SolidBrush tbr(C(filled ? Mix(col, white, 150) : Mix(col, textmid, 110)));
			g.DrawString(text.c_str(), -1, fonts->smallf, face, &center, &tbr);
		}
		return w;
	};

	// a button; returns its width
	auto button = [&](bool draw, REAL x, REAL y, const WCHAR* text, COLORREF accent, const Chip& proto) -> REAL
	{
		RectF tb;
		g.MeasureString(text, -1, fonts->text, PointF(0, 0), &tb);
		REAL w = tb.Width + chippad * 2;
		if (draw)
		{
			Chip c = proto;
			c.rect.left = LONG(x), c.rect.top = LONG(y);
			c.rect.right = LONG(x + w + 0.5f), c.rect.bottom = LONG(y + chiph + 0.5f);
			int idx = int(chips.size());
			chips.push_back(c);
			bool hot = c.enabled && hover == idx && (pressed < 0 || pressed == idx);
			bool down = c.enabled && pressed == idx && hover == idx;
			RectF face(x, y, w, chiph);
			COLORREF top = Mix(keytop, accent, 40), bottom = Mix(keybottom, accent, 20);
			if (hot)
				top = Mix(top, white, down ? 6 : 24), bottom = Mix(bottom, white, down ? 0 : 12);
			LinearGradientBrush fb(PointF(0, face.Y - 1), PointF(0, face.Y + face.Height + 1), C(top), C(bottom));
			FillRound(g, face, chiph * 0.28f, fb);
			DrawRound(g, face, chiph * 0.28f, C(Mix(keyline, accent, hot ? 200 : 140)), 1.0f);
			SolidBrush tbr(C(hot ? texton : Mix(accent, white, 120)));
			g.DrawString(text, -1, fonts->text, face, &center, &tbr);
		}
		return w;
	};

	// a field: its name in the left column, the text wrapped beside it; returns its height
	auto field = [&](bool draw, REAL y, const WCHAR* name, const std::wstring& text, COLORREF col, Font* f) -> REAL
	{
		if (text.empty())
			return 0;
		RectF box;
		g.MeasureString(text.c_str(), -1, f, RectF(0, 0, iw - lw, 10000), &wrap, &box);
		REAL h = (std::max)(box.Height, fh * 1.1f);
		if (draw)
		{
			SolidBrush lb(C(textoff));
			g.DrawString(name, -1, fonts->label, RectF(x0, y, lw, fh * 1.1f), &left, &lb);
			SolidBrush tb(C(col));
			g.DrawString(text.c_str(), -1, f, RectF(x0 + lw, y, iw - lw, h + 2), &wrap, &tb);
		}
		return h + fh * 0.28f;
	};

	// one drive's card, from y; returns its height. d == ndrives: the tape's
	auto drivecard = [&](bool draw, int d, REAL y0) -> REAL
	{
		const bool tape = d >= ndrives;
		const Drive& dv = tape ? state.tape : state.drive[d];
		GameDB::Key k;
		k.crc32 = dv.crc32, k.size = dv.size, k.index = dv.present ? dv.index : d, k.ndisks = dv.ndisks;
		k.sha1 = dv.sha1, k.content = dv.content;
		k.ocrc32 = dv.ocrc32, k.osize = dv.osize, k.osha1 = dv.osha1, k.ocontent = dv.ocontent;
		k.d88name = dv.d88name, k.file = dv.file;
		GameDB::Record r;
		// the samples are disks: a tape is looked up only in gamedb.json
		GameDB::Match m = tape ? (dv.present && mock == GameDB::mock_off ? GameDB::Lookup(k, false, &r) : GameDB::m_none)
							   : (dv.present || mock != GameDB::mock_off) ? GameDB::Lookup(k, !dv.present, &r) : GameDB::m_none;
		bool rec = m != GameDB::m_none;
		bool empty = !dv.present && !rec;
		COLORREF accent = empty ? textoff : MatchColour(m);

		REAL y = y0 + ip * 0.8f;
		// the drive, and how its disk was found
		{
			WCHAR name[16];
			if (tape)
				wcscpy_s(name, 16, L"TAPE");
			else
				swprintf(name, 16, L"DRIVE %d", d + 1);
			if (draw)
			{
				SolidBrush db(C(empty ? textoff : textmid));
				g.DrawString(name, -1, fonts->label, RectF(x0, y, iw / 2, pillh), &left, &db);
			}
			std::wstring st = empty ? L"Empty" : MatchText(m, tape);
			RectF tb;
			g.MeasureString(st.c_str(), -1, fonts->smallf, PointF(0, 0), &tb);
			pill(draw, x0 + iw - (tb.Width + fh * 0.9f), y, st, accent, rec);
			y += pillh + fh * 0.35f;
		}
		if (empty)
		{
			if (draw)
			{
				SolidBrush tb(C(textoff));
				g.DrawString(L"No disk", -1, fonts->text, RectF(x0, y, iw, line), &left, &tb);
			}
			return y + line + ip * 0.6f - y0;
		}

		// the title: the database's, or for a disk it doesn't know, the D88 name or the file's
		{
			std::wstring t = rec ? r.title : dv.d88name[0] ? W(dv.d88name) : W(dv.file);
			if (draw)
			{
				SolidBrush tb(C(texton));
				g.DrawString(t.c_str(), -1, fonts->title, RectF(x0, y, iw, fh * 1.7f), &left, &tb);
			}
			y += fh * 1.7f;
		}
		if (rec)
		{
			if (!r.reading.empty())
			{
				if (draw)
				{
					SolidBrush tb(C(textdim));
					g.DrawString(r.reading.c_str(), -1, fonts->smallf, RectF(x0, y, iw, fh * 1.1f), &left, &tb);
				}
				y += fh * 1.15f;
			}
			std::wstring meta;
			const std::wstring* parts[] = { &r.publisher, &r.developer, &r.year, &r.genre, &r.price };
			for (int i = 0; i < 5; i++)
				if (!parts[i]->empty())
					meta += (meta.empty() ? L"" : L"  \x00b7  ") + *parts[i];
			if (!meta.empty())
			{
				if (draw)
				{
					SolidBrush tb(C(textmid));
					g.DrawString(meta.c_str(), -1, fonts->text, RectF(x0, y, iw, line), &left, &tb);
				}
				y += line;
			}
			y += fh * 0.45f;

			// the disk, and the set it belongs to
			if (r.disks > 0 && !tape)
			{
				WCHAR s[64];
				swprintf(s, 64, L"%d of %d", r.diskno, r.disks);
				std::wstring t = s;
				if (r.diskno >= 1 && r.diskno <= int(r.setlabels.size()))
					t += L"  \x2014  " + r.setlabels[r.diskno - 1];
				y += field(draw, y, L"DISK", t, texton, fonts->text);
			}
			if (r.setlabels.size() > 1)
			{
				if (draw)
				{
					SolidBrush lb(C(textoff));
					g.DrawString(L"SET", -1, fonts->label, RectF(x0, y, lw, pillh), &left, &lb);
				}
				REAL x = x0 + lw;
				for (size_t i = 0; i < r.setlabels.size(); i++)
				{
					RectF tb;
					g.MeasureString(r.setlabels[i].c_str(), -1, fonts->smallf, PointF(0, 0), &tb);
					REAL w = tb.Width + fh * 0.9f;
					if (x > x0 + lw && x + w > x0 + iw)
						x = x0 + lw, y += pillh + chipgap;
					x += pill(draw, x, y, r.setlabels[i], int(i) + 1 == r.diskno ? accent : textdim, int(i) + 1 == r.diskno) + chipgap;
				}
				y += pillh + fh * 0.4f;
			}
			y += field(draw, y, L"RUNS ON", r.platform, textmid, fonts->text);
			y += field(draw, y, L"HARDWARE", r.hardware, textmid, fonts->text);

			// what it needs, against the settings now: any of its modes will do
			{
				bool modeok = r.modes == 0 || (r.modes & GameDB::ModeBit(state.basicmode)) != 0;
				bool clockok = r.clock == 0 || r.clock == state.clock;
				// the ROMs in use must have that BASIC too: the PC-8801's and mkII's have no V1H or V2
				int nmode = modeok ? state.basicmode : r.basicmode, nclock = clockok ? state.clock : r.clock;
				int nbit = GameDB::ModeBit(nmode);
				// a PC-8001mkII's or SR's mode has a ROM of its own, whatever the PC-8801's are
				bool pc8001 = (nbit & GameDB::mode_pc8001) != 0;
				bool romsok = pc8001 ? (state.roms8001 & nbit) != 0 : !state.romsmodes || (state.romsmodes & nbit) != 0;
				bool canswap = !pc8001 && (state.romsswap & (nclock > 40 ? 2 : 1)) != 0;
				bool apply = (!modeok || !clockok || (!romsok && canswap)) && (romsok || !pc8001);
				if (draw)
				{
					SolidBrush lb(C(textoff));
					g.DrawString(L"NEEDS", -1, fonts->label, RectF(x0, y, lw, chiph), &left, &lb);
				}
				REAL x = x0 + lw, py = y + (chiph - pillh) / 2;
				if (r.modes == 0 && r.clock == 0)
					x += pill(draw, x, py, L"Any mode and clock", teal, false) + chipgap;
				if (r.modes)
				{
					static const int modes[6] = { 0x00, 0x02, 0x12, 0x20, 0x21, 0x31 };
					std::wstring t;
					for (int i = 0; i < 6; i++)
						if (r.modes & GameDB::ModeBit(modes[i]))
							t += (t.empty() ? L"" : L" or ") + std::wstring(ModeName(modes[i]));
					bool ok = modeok && romsok;
					x += pill(draw, x, py, t + (ok ? L"  \x2713" : L"  \x2717"), ok ? teal : coral, !ok) + chipgap;
				}
				if (r.clock)
					x += pill(draw, x, py, ClockName(r.clock) + (clockok ? L"  \x2713" : L"  \x2717"), clockok ? teal : coral, !clockok) + chipgap;
				y += chiph + chipgap;
				if (apply || !romsok || state.canrestore)
				{
					REAL bx = x0 + lw;
					if (apply)
					{
						Chip c = { { 0 }, c_apply, d, modeok ? state.basicmode : r.basicmode, clockok ? 0 : r.clock, true };
						bx += button(draw, bx, y, L"Apply and reset", coral, c) + chipgap;
					}
					if (state.canrestore)
					{
						Chip c = { { 0 }, c_restore, d, 0, 0, true };
						bx += button(draw, bx, y, L"Restore my settings", teal, c) + chipgap;
					}
					if (apply || state.canrestore)
						y += chiph + chipgap;
					if (!romsok && pc8001)
						y += field(draw, y, L"", nbit == GameDB::mode_n80sr ?
							L"N80SR mode needs the PC-8001mkII SR's ROM: put N80_3.rom in the bios folder." :
							L"N80 mode needs the PC-8001mkII's ROM: put N80_2.rom in the bios folder.", sand, fonts->smallf);
					else if (!romsok)
					{
						std::wstring t = L"The " + std::wstring(state.romsname) + L"'s ROMs have no " + ModeName(nmode) + L" BASIC. " +
							(canswap ? L"Apply also switches to the " + std::wstring(nclock > 40 ? L"PC-8801FH" : L"PC-8801mkII SR") + L" and its ROMs."
									 : L"There are no " + std::wstring(nclock > 40 ? L"FH" : L"SR") + L" ROMs to switch to: put them, N88_1-3 included, in bios\\" +
									   std::wstring(nclock > 40 ? L"FH" : L"SR") + L".");
						y += field(draw, y, L"", t, sand, fonts->smallf);
					}
					if (apply)
					{
						std::wstring now = L"Now " + std::wstring(ModeName(state.basicmode)) + L", " + ClockName(state.clock) +
										   L". Apply sets what the database says; it may be wrong.";
						y += field(draw, y, L"", now, textdim, fonts->smallf);
					}
				}
				y += fh * 0.2f;
			}

			if (m == GameDB::m_header && tape)
				y += field(draw, y, L"NOTE", L"The same data as the database's tape, in another file (a T88 with other gaps, or a CMT).", sand, fonts->smallf);
			else if (m == GameDB::m_header)
				y += field(draw, y, L"NOTE", L"The same tracks and sectors as the database's disk, but its D88 header (name or write-protect flag) differs.", sand, fonts->smallf);
			if (m == GameDB::m_saved)
				y += field(draw, y, L"SAVED FROM", r.savedof, lavender, fonts->text);
			y += field(draw, y, L"SAVES", r.save, textmid, fonts->text);
			y += field(draw, y, L"START", r.launch, textmid, fonts->text);
			y += field(draw, y, L"PROGRAMS", r.tapefiles, textmid, fonts->text);
			y += field(draw, y, L"NOTES", r.notes, textmid, fonts->text);
			y += field(draw, y, L"PROTECTION", r.protection, textmid, fonts->text);
			y += field(draw, y, L"DUMP", r.dump, textmid, fonts->text);
		}
		else
		{
			y += fh * 0.3f;
			y += field(draw, y, L"", L"Its CRC32 below finds it in d88scanner, to add it.", textdim, fonts->smallf);
		}

		// the image: file, D88 name, CRC32
		y += fh * 0.3f;
		if (draw)
		{
			Pen sep(C(cardline), 1);
			g.DrawLine(&sep, x0, y, x0 + iw, y);
		}
		y += fh * 0.5f;
		if (!dv.present)
			y += field(draw, y, L"FILE", L"No disk in the drive (sample data)", textoff, fonts->smallf);
		else
		{
			std::wstring f = W(dv.file);
			if (dv.source[0])
				f += L"   (in " + W(dv.source) + L")";
			y += field(draw, y, L"FILE", f, textdim, fonts->smallf);
			std::wstring n = tape ? std::wstring() : dv.d88name[0] ? L"\x201c" + W(dv.d88name) + L"\x201d" : L"(none)";
			if (dv.ndisks > 1)
			{
				WCHAR s[48];
				swprintf(s, 48, L"   disk %d of %d in the file", dv.index + 1, dv.ndisks);
				n += s;
			}
			if (!tape)
				y += field(draw, y, L"D88 NAME", n, textdim, fonts->smallf);
			if (dv.hashed)
			{
				WCHAR s[64];
				swprintf(s, 64, L"%08X   %u bytes", dv.crc32, dv.size);
				if (draw)
				{
					SolidBrush lb(C(textoff)), tb(C(textmid));
					g.DrawString(L"CRC32", -1, fonts->label, RectF(x0, y, lw, chiph), &left, &lb);
					g.DrawString(s, -1, fonts->smallf, RectF(x0 + lw, y, iw - lw, chiph), &left, &tb);
				}
				RectF tb;
				g.MeasureString(s, -1, fonts->smallf, PointF(0, 0), &tb);
				Chip c = { { 0 }, c_copy, d, 0, 0, true };
				button(draw, x0 + lw + tb.Width + fh * 0.8f, y, copied == dv.crc32 && dv.crc32 ? L"Copied" : L"Copy", textdim, c);
				y += chiph + chipgap;
			}
			else
				y += field(draw, y, L"CRC32", L"(not read)", textoff, fonts->smallf);
		}
		return y + ip * 0.6f - y0;
	};

	REAL y = pad - REAL(scroll);
	// while the samples are on, say so; without them, what was read from gamedb.json
	{
		bool loaded = mock == GameDB::mock_off && GameDB::Releases() >= 0;
		std::wstring t = mock != GameDB::mock_off ? L"SAMPLE DATA  \x2014  the title bar menu picks a sample, or turns them off"
												  : GameDB::Status();
		RectF tr(cardx + ip * 0.6f, y, cardw - ip * 1.2f, 10000);
		RectF box;
		g.MeasureString(t.c_str(), -1, fonts->smallf, tr, &wrap, &box);
		RectF band(cardx, y, cardw, (std::max)(fh * 1.6f, box.Height + fh * 0.6f));
		if (!loaded)
		{
			SolidBrush fill(C(apricot, 28));
			FillRound(g, band, fh * 0.4f, fill);
			DrawRound(g, band, fh * 0.4f, C(apricot, 140), 1.0f);
		}
		SolidBrush tb(C(loaded ? textdim : Mix(apricot, white, 90)));
		tr.Y = band.Y + (band.Height - box.Height) / 2, tr.Height = box.Height + 2;
		g.DrawString(t.c_str(), -1, fonts->smallf, tr, &wrap, &tb);
		y += band.Height + fh * 0.6f;
	}
	for (int d = 0; d <= ndrives; d++)
	{
		if (d == ndrives && !state.tape.present)
			break;			// the tape's card only while a tape is in
		REAL h = drivecard(false, d, y);
		RectF face(cardx, y, cardw, h);
		if (face.Y + face.Height >= 0 && face.Y <= ch)
		{
			SolidBrush cb(C(card));
			FillRound(g, face, fh * 0.6f, cb);
			DrawRound(g, face, fh * 0.6f, C(cardline), 1.0f);
		}
		drivecard(true, d, y);
		y += h + fh * 0.7f;
	}
	contenth = int(y + scroll - fh * 0.7f + pad);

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
