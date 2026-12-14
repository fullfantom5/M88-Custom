// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Shortcuts
// ---------------------------------------------------------------------------
//	Every shortcut M88 has, grouped on cards: the window and screen, the keys that act on the machine
//	(F11, F12, the Apps key, whose actions follow their settings), snapshots, the mouse, dropping disk
//	images, the debugger, the debug windows and the floating windows. WinUI fills the list each time it's
//	drawn (WinUI::ShortcutsSource), so it shows what the keys do with the settings as they are now: with
//	"Apps key for shortcuts" the Alt ones read Apps+, F12 reads Reset or what F12Type makes it, and a
//	shortcut that does nothing now (the Apps key with APPType 0...) is dimmed.
//
//	It's a monitor window like Overview and Sound meter: it stays open, docks and snaps, Ctrl+wheel
//	sizes it and the wheel scrolls it when it's taller than the window. The cards flow into as many
//	columns as the width holds (each card into the shortest column). It draws itself with GDI+ (part of
//	Windows) in the Sound meter's colours: keys as small keycaps, "+" between them.

#include "headers.h"
#include "resource.h"
#include "shortcuts.h"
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
	const COLORREF cardbg = RGB(0x12, 0x15, 0x2a), cardline = RGB(0x2a, 0x2e, 0x4c);
	const COLORREF textoff = RGB(0x5c, 0x62, 0x83), texton = RGB(0xe8, 0xea, 0xf6), textmid = RGB(0xb4, 0xba, 0xd8);
	const COLORREF keytop = RGB(0x2c, 0x31, 0x55), keybottom = RGB(0x1f, 0x23, 0x40), keyline = RGB(0x4c, 0x54, 0x88);
	const COLORREF keyshadow = RGB(0x0a, 0x0b, 0x18);
	const COLORREF white = RGB(0xff, 0xff, 0xff);

	struct GroupInfo { const char* name; COLORREF accent; };
	const GroupInfo groups[ShortcutsWindow::ngroups] =
	{
		{ "Window & screen",			RGB(0x7a, 0xa8, 0xff) },	// periwinkle
		{ "Keys",						RGB(0x4f, 0xd6, 0xc0) },	// teal
		{ "Snapshots",					RGB(0xf4, 0xb3, 0x6b) },	// apricot
		{ "Mouse",						RGB(0xd0, 0x9c, 0xff) },	// orchid
		{ "Disk images: drop on the window", RGB(0xf2, 0xc4, 0x6d) },	// sand
		{ "Debugger",					RGB(0xf2, 0x77, 0x7a) },	// coral
		{ "Debug windows",				RGB(0xa9, 0x9c, 0xff) },	// lavender
		{ "Floating windows",			RGB(0x8f, 0xd6, 0x8a) },	// sage
	};

	// The parts of a keys string: keycaps, and the "+" and "/" between them
	struct Part { WCHAR s[24]; bool cap; };
	int Split(const char* keys, Part* parts, int max)
	{
		int n = 0;
		const char* p = keys;
		while (*p && n < max)
		{
			if (*p == ' ')
			{
				p++;
				continue;
			}
			// "+" joins two keys only right after a key ("Ctrl++": the second + is the key); "/" between alternatives
			bool afterkey = n > 0 && parts[n - 1].cap;
			if ((*p == '+' && afterkey) || (*p == '/' && afterkey))
			{
				parts[n].s[0] = WCHAR(*p), parts[n].s[1] = 0, parts[n].cap = false;
				n++, p++;
				continue;
			}
			// a keycap: up to the next " / ", or the next "+" that joins two keys ("Ctrl++": the second + is a key)
			char buf[24];
			int k = 0;
			buf[k++] = *p++;
			while (*p && k < 23 && !(*p == '+' && k > 0) && !(*p == ' ' && p[1] == '/'))
				buf[k++] = *p++;
			buf[k] = 0;
			Wide(buf, parts[n].s, 24);
			parts[n].cap = true;
			n++;
		}
		return n;
	}
}

void ShortcutsWindow::Data::Add(int g, const char* keys, const char* what, bool off)
{
	if (n >= maxitems)
		return;
	Item& it = item[n++];
	it.group = g;
	lstrcpyn(it.keys, keys, sizeof(it.keys));
	lstrcpyn(it.what, what, sizeof(it.what));
	it.off = off;
}

// the fonts at a character height (Segoe UI, in pixels)
struct ShortcutsWindow::Fonts
{
	int fh;
	FontFamily family;
	Font font, semi, key;
	Fonts(int h)
	: fh(h), family(L"Segoe UI"),
	  font(&family, h * 0.62f, FontStyleRegular, UnitPixel), semi(&family, h * 0.62f, FontStyleBold, UnitPixel),
	  key(&family, h * 0.54f, FontStyleBold, UnitPixel)
	{
	}
};

ShortcutsWindow::ShortcutsWindow()
: source(0), ctx(0), data(0), seen(0), probe(0), gdiplus(0), fonts(0), scroll(0), contenth(0)
{
}

ShortcutsWindow::~ShortcutsWindow()
{
	delete data;
	delete seen;
	delete probe;
	delete fonts;
	if (gdiplus)
		GdiplusShutdown(gdiplus);
}

bool ShortcutsWindow::Init(Source s, void* c)
{
	source = s, ctx = c;
	data = new Data;
	memset(data, 0, sizeof(*data));
	seen = new Data;
	probe = new Data;
	memset(seen, 0, sizeof(*seen));
	GdiplusStartupInput in;
	if (GdiplusStartup(&gdiplus, &in, 0) != Ok)
		gdiplus = 0;
	if (!WinMonitor::Init(MAKEINTRESOURCE(IDD_SHORTCUTS), "MonitorShortcuts", 120, 44))
		return false;
	SetUpdateTimer(500);		// (the settings it follows can change while it's open)
	return true;
}

void ShortcutsWindow::Start()
{
	SetUpdateTimer(500);
}

void ShortcutsWindow::UpdateText()
{
	ClearText();
	if (source)
	{
		data->n = 0;
		source(ctx, data);
	}
}

int ShortcutsWindow::Pad()
{
	return Max(6, GetFontHeightPx() / 2);
}

// the wheel scrolls (Ctrl+wheel still sizes the text, in WinMonitor)
BOOL ShortcutsWindow::DlgProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_INITDIALOG:
		{
			BOOL r = WinMonitor::DlgProc(hdlg, msg, wp, lp);
			ShowScrollBar(hdlg, SB_VERT, FALSE);
			return r;
		}
	case WM_TIMER:
		// redrawn only when a setting it follows changed (WinMonitor would redraw every time)
		if (wp == 1 && source)
		{
			memset(probe, 0, sizeof(*probe));
			source(ctx, probe);
			if (memcmp(probe, seen, sizeof(*seen)))
			{
				std::swap(probe, seen);
				Update();
			}
			return TRUE;
		}
		break;
	case WM_MOUSEWHEEL:
		if (!(GET_KEYSTATE_WPARAM(wp) & MK_CONTROL))
		{
			scroll -= GET_WHEEL_DELTA_WPARAM(wp) * GetFontHeightPx() * 3 / WHEEL_DELTA;
			Update();
			return TRUE;
		}
		break;
	}
	return WinMonitor::DlgProc(hdlg, msg, wp, lp);
}

// ---------------------------------------------------------------------------
//	Laid out and drawn every time, into the picture WinMonitor keeps
//
void ShortcutsWindow::DrawMain(HDC dc, bool)
{
	HWND hwnd = GetHWnd();
	RECT cr;
	int fw = GetFontWidth(), fh = GetFontHeightPx();
	if (!gdiplus || !hwnd || !GetClientRect(hwnd, &cr) || fw <= 0 || fh <= 0)
	{
		WinMonitor::DrawMain(dc, true);
		return;
	}
	UpdateText();
	const Data& d = *data;

	Graphics g(dc);
	g.SetSmoothingMode(SmoothingModeAntiAlias);
	g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
	g.SetPixelOffsetMode(PixelOffsetModeHalf);
	REAL cw = REAL(cr.right), ch = REAL(cr.bottom);
	{
		LinearGradientBrush bg(PointF(0, -1), PointF(0, (std::max)(ch, 1.0f) + 1), C(bgtop), C(bgbottom));
		g.FillRectangle(&bg, RectF(0, 0, cw, ch));
	}
	if (!fonts || fonts->fh != fh)
	{
		delete fonts;
		fonts = new Fonts(fh);
	}
	Font& font = fonts->font;
	Font& semi = fonts->semi;
	Font& keyfont = fonts->key;
	StringFormat left, center, wrap;
	left.SetLineAlignment(StringAlignmentCenter);
	left.SetFormatFlags(StringFormatFlagsNoWrap);
	center.SetAlignment(StringAlignmentCenter);
	center.SetLineAlignment(StringAlignmentCenter);
	center.SetFormatFlags(StringFormatFlagsNoWrap);
	wrap.SetLineAlignment(StringAlignmentNear);

	int pad = Pad();
	cw = (std::max)(cw - pad * 2, 0.0f), ch = (std::max)(ch - pad * 2, 0.0f);

	// sizes
	const REAL cappad = fh * 0.30f;			// a keycap's text from its sides
	const REAL caph = fh * 0.80f;
	const REAL rowh = fh * 1.30f;			// a row with one line of text
	const REAL cardpad = fh * 0.65f;		// inside a card
	const REAL headh = fh * 1.45f;
	const REAL gap = fh * 0.6f;				// between cards
	const REAL colgap = fh * 0.9f;			// between the keys and what they do

	// each item's keys, measured
	Part parts[Data::maxitems][12];
	int nparts[Data::maxitems];
	REAL keyw[Data::maxitems];
	REAL groupkeyw[ngroups] = { 0 }, maxkeyw = 0;
	for (int i = 0; i < d.n; i++)
	{
		nparts[i] = Split(d.item[i].keys, parts[i], 12);
		REAL w = 0;
		for (int k = 0; k < nparts[i]; k++)
		{
			RectF tb;
			g.MeasureString(parts[i][k].s, -1, &keyfont, PointF(0, 0), &tb);
			w += parts[i][k].cap ? (std::max)(tb.Width + cappad * 2, caph) : tb.Width + fh * 0.05f;
			if (k)
				w += fh * 0.08f;
		}
		keyw[i] = w;
		groupkeyw[d.item[i].group] = (std::max)(groupkeyw[d.item[i].group], w);
		maxkeyw = (std::max)(maxkeyw, w);
	}

	// as many columns as fit, cards at least the widest keys and 22 characters of text wide
	REAL mincard = maxkeyw + colgap + fw * 22 + cardpad * 2;
	int ncols = Limit(int((cw + gap) / (mincard + gap)), 3, 1);
	REAL cardw = (cw - gap * (ncols - 1)) / ncols;

	// the cards: their rows' heights (what they do may wrap), then each card into the shortest column
	struct Card { int group; REAL x, y, h; std::vector<int> items; std::vector<REAL> rows; };
	std::vector<Card> cards;
	REAL colh[3] = { 0, 0, 0 };
	for (int gi = 0; gi < ngroups; gi++)
	{
		Card c;
		c.group = gi;
		REAL textw = (std::max)(cardw - cardpad * 2 - groupkeyw[gi] - colgap, REAL(fw * 8));
		c.h = headh + cardpad * 0.6f;
		for (int i = 0; i < d.n; i++)
		{
			if (d.item[i].group != gi)
				continue;
			WCHAR w[128];
			Wide(d.item[i].what, w, 128);
			RectF tb;
			g.MeasureString(w, -1, &font, RectF(0, 0, textw, 10000), &wrap, &tb);
			REAL h = (std::max)(rowh, tb.Height + (rowh - fh * 0.62f * 1.2f));
			c.items.push_back(i);
			c.rows.push_back(h);
			c.h += h;
		}
		if (c.items.empty())
			continue;
		c.h += cardpad * 0.6f;
		int col = 0;
		for (int k = 1; k < ncols; k++)
			if (colh[k] < colh[col] - 1)
				col = k;
		c.x = col * (cardw + gap), c.y = colh[col];
		colh[col] += c.h + gap;
		cards.push_back(c);
	}
	REAL tallest = 0;
	for (int k = 0; k < ncols; k++)
		tallest = (std::max)(tallest, colh[k] - gap);
	contenth = int(tallest + 0.5f);
	int maxscroll = (std::max)(0, contenth - int(ch));
	scroll = (std::min)((std::max)(scroll, 0), maxscroll);
	g.TranslateTransform(REAL(pad), REAL(pad - scroll));

	for (size_t ci = 0; ci < cards.size(); ci++)
	{
		const Card& c = cards[ci];
		COLORREF accent = groups[c.group].accent;
		RectF box(c.x, c.y, cardw, c.h);
		SolidBrush bb(C(cardbg, 235));
		FillRound(g, box, fh * 0.5f, bb);
		DrawRound(g, box, fh * 0.5f, C(cardline));

		// the heading: a dot in the group's colour, its name, a line that fades out
		REAL hx = c.x + cardpad, hy = c.y + cardpad * 0.35f;
		REAL r = fh * 0.15f;
		{
			SolidBrush glow(C(accent, 60));
			g.FillEllipse(&glow, hx - r, hy + headh / 2 - r * 2, r * 4, r * 4);
			SolidBrush dot(C(Mix(accent, white, 70)));
			g.FillEllipse(&dot, hx + r * 0.0f, hy + headh / 2 - r, r * 2, r * 2);
		}
		WCHAR w[128];
		Wide(groups[c.group].name, w, 128);
		SolidBrush hb(C(Mix(accent, white, 110)));
		REAL tx = hx + r * 2 + fw * 0.6f;
		g.DrawString(w, -1, &semi, RectF(tx, hy, cardw - (tx - c.x) - cardpad, headh), &left, &hb);
		{
			REAL ly = hy + headh - 1, l0 = c.x + cardpad * 0.5f, l1 = c.x + cardw - cardpad * 0.5f;
			LinearGradientBrush lb(PointF(l0 - 1, 0), PointF(l1 + 1, 0), C(accent, 110), C(accent, 0));
			g.FillRectangle(&lb, RectF(l0, ly, l1 - l0, 1));
		}

		// the rows: keycaps, then what they do
		REAL y = c.y + headh + cardpad * 0.6f;
		REAL kx = c.x + cardpad, textx = kx + groupkeyw[c.group] + colgap;
		REAL textw = (std::max)(c.x + cardw - cardpad - textx, REAL(fw * 8));
		for (size_t k = 0; k < c.items.size(); k++)
		{
			const Item& it = d.item[c.items[k]];
			int alpha = it.off ? 110 : 255;
			REAL cy = y + rowh / 2;			// the first line's middle
			REAL x = kx;
			const Part* ps = parts[c.items[k]];
			for (int p = 0; p < nparts[c.items[k]]; p++)
			{
				RectF tb;
				g.MeasureString(ps[p].s, -1, &keyfont, PointF(0, 0), &tb);
				if (p)
					x += fh * 0.08f;
				if (ps[p].cap)
				{
					REAL kw = (std::max)(tb.Width + cappad * 2, caph);
					RectF kr(x, cy - caph / 2, kw, caph);
					// a keycap: a darker edge under it, a gradient face, a light rim
					SolidBrush sh(C(keyshadow, alpha * 200 / 255));
					FillRound(g, RectF(kr.X, kr.Y + fh * 0.07f, kr.Width, kr.Height), fh * 0.18f, sh);
					LinearGradientBrush face(PointF(0, kr.Y - 1), PointF(0, kr.Y + kr.Height + 1), C(keytop, alpha), C(keybottom, alpha));
					FillRound(g, kr, fh * 0.18f, face);
					DrawRound(g, kr, fh * 0.18f, C(it.off ? cardline : Mix(keyline, accent, 60), alpha));
					SolidBrush kb(C(it.off ? textoff : texton));
					g.DrawString(ps[p].s, -1, &keyfont, kr, &center, &kb);
					x += kw;
				}
				else
				{
					SolidBrush pb(C(textoff));
					g.DrawString(ps[p].s, -1, &keyfont, RectF(x, cy - caph / 2, tb.Width + fh * 0.05f, caph), &center, &pb);
					x += tb.Width + fh * 0.05f;
				}
			}
			Wide(it.what, w, 128);
			SolidBrush tb(C(it.off ? textoff : textmid));
			REAL ty = cy - fh * 0.62f * 0.62f;
			g.DrawString(w, -1, &font, RectF(textx, ty, textw, c.rows[k]), &wrap, &tb);
			// a faint line between rows
			if (k + 1 < c.items.size())
			{
				SolidBrush sep(C(cardline, 110));
				g.FillRectangle(&sep, RectF(kx, y + c.rows[k] - 0.5f, cardw - cardpad * 2, 1));
			}
			y += c.rows[k];
		}
	}
}
