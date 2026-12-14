// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Overview
// ---------------------------------------------------------------------------
//	The machine at a glance: mode and clock, speed, the drives and the tape, CAPS / KANA, the
//	mouse, the sound sources, the add-ons, then the options of Tools -> Configure that aren't at
//	M88's default (all of them with A or the title bar menu), page by page, under the labels
//	Configure gives them (in English when the monitor font can't show Japanese), three to a line.
//	It's a monitor window like Debug -> Windows -> Show Status: it stays open, docks, and Extra -> Overview
//	closes it. WinUI fills in the Data (WinUI::InfoSource) each time it's drawn.
//
//	It draws itself with GDI+ (part of Windows) in the Sound meter's style: a dark gradient, the
//	machine on a rounded card with a label column, values in white, fsmall tags for details, pill
//	toggles with a dot that glows while on (CAPS, KANA, the mouse, the sound sources while they
//	play), the drive lamps, a bar for the tape's position; the Configure pages under centred
//	headings, ticks as rounded boxes. Yu Gothic UI (Meiryo UI, Segoe UI if it's missing) at the
//	monitor font's size. The wheel scrolls it when it's taller than the window.
//	To add a line: put it in Data if it comes from WinUI, and draw it in Top or Configure.

#include "headers.h"
#include "resource.h"
#include "infomon.h"
#include "status.h"
#include "misc.h"
#include "88config.h"

#include "gdipdraw.h"
#include <mbstring.h>

using namespace PC8801;
using namespace Gdiplus;

namespace
{
	using GdipDraw::C;
	using GdipDraw::Mix;
	using GdipDraw::RoundRect;

	enum { sc_showall = 0x1100 };			// the title bar menu's "show all settings"

	// the colours, as in the Sound meter: no pure primaries, soft tints on a dark navy
	const COLORREF bgtop = RGB(0x15, 0x17, 0x2c), bgbottom = RGB(0x08, 0x09, 0x15);
	const COLORREF card = RGB(0x19, 0x1c, 0x31), cardline = RGB(0x2c, 0x30, 0x50);
	const COLORREF pill = RGB(0x24, 0x28, 0x42);
	const COLORREF texton = RGB(0xe8, 0xea, 0xf6), textdim = RGB(0x8c, 0x93, 0xb8), textoff = RGB(0x5c, 0x62, 0x83);
	const COLORREF headtext = RGB(0xc9, 0xd1, 0xf0), headline = RGB(0x7a, 0x8c, 0xc8);
	const COLORREF teal = RGB(0x3d, 0xd6, 0xb5), coral = RGB(0xf2, 0x77, 0x7a), apricot = RGB(0xf4, 0xb3, 0x6b);
	const COLORREF periwinkle = RGB(0x7a, 0xa8, 0xff), orchid = RGB(0xd0, 0x9c, 0xff);
	const COLORREF white = RGB(0xff, 0xff, 0xff);

	void FillRound(Graphics& g, const RectF& r, REAL rad, COLORREF fill, int alpha = 255)
	{
		GraphicsPath p;
		RoundRect(&p, r, rad);
		SolidBrush b(C(fill, alpha));
		g.FillPath(&b, &p);
	}

	void DrawRound(Graphics& g, const RectF& r, REAL rad, COLORREF line, int alpha = 255)
	{
		GraphicsPath p;
		RoundRect(&p, r, rad);
		Pen pen(C(line, alpha), 1);
		g.DrawPath(&pen, &p);
	}

	// text as Windows-1252 / Shift-JIS bytes (cp) to UTF-16
	void Wide(const char* s, WCHAR* w, int n, UINT cp = CP_ACP)
	{
		if (!MultiByteToWideChar(cp, 0, s, -1, w, n))
			w[0] = 0;
		w[n - 1] = 0;
	}

	const char* FileName(const char* path)
	{
		const char* p = (const char*) _mbsrchr((const uint8*) path, '\\');
		return p ? p + 1 : path;
	}

	// ---------------------------------------------------------------------------
	//	A line of pieces that flows on to the next line when the width is used up. With draw off it
	//	only measures (for the card's height before the card is drawn)
	//
	struct Flow
	{
		Graphics& g;
		const StringFormat& sf;		// typographic, centred vertically, no wrapping
		Font& font;
		Font& semi;
		Font& fsmall;
		bool draw;
		REAL px;					// the text's size
		REAL x0, x1;				// where a line starts and ends
		REAL x, y, lh;				// where the next piece goes; a line's height
		REAL gap;

		Flow(Graphics& g_, const StringFormat& sf_, Font& f, Font& s, Font& sm, REAL px_)
		: g(g_), sf(sf_), font(f), semi(s), fsmall(sm), draw(true), px(px_), x0(0), x1(0), x(0), y(0)
		{
			lh = px * 2.0f;
			gap = px * 0.45f;
		}

		REAL Width(const WCHAR* s, Font& f)
		{
			RectF r;
			g.MeasureString(s, -1, &f, PointF(0, 0), &sf, &r);
			return r.Width;
		}
		void Need(REAL w)
		{
			if (x > x0 && x + w > x1)
				x = x0, y += lh;
		}
		void Text(const WCHAR* s, Font& f, COLORREF c, REAL after = -1)
		{
			REAL w = Width(s, f);
			Need(w);
			if (draw)
			{
				SolidBrush b(C(c));
				g.DrawString(s, -1, &f, RectF(x, y, w + px, lh), &sf, &b);
			}
			x += w + (after < 0 ? gap * 1.6f : after);
		}
		void Text(const char* s, Font& f, COLORREF c, UINT cp = CP_ACP)
		{
			WCHAR w[MAX_PATH + 64];
			Wide(s, w, MAX_PATH + 64, cp);
			Text(w, f, c);
		}
		// a fsmall tag in a colour: details such as "8 MHz" or "disk 1/2"
		void Tag(const WCHAR* s, COLORREF accent)
		{
			REAL tw = Width(s, fsmall), h = lh * 0.68f, w = tw + px * 1.1f;
			Need(w);
			if (draw)
			{
				RectF r(x, y + (lh - h) / 2, w, h);
				FillRound(g, r, h / 2, accent, 28);
				DrawRound(g, r, h / 2, accent, 70);
				SolidBrush b(C(Mix(accent, white, 140)));
				StringFormat c(&sf);
				c.SetAlignment(StringAlignmentCenter);
				g.DrawString(s, -1, &fsmall, r, &c, &b);
			}
			x += w + gap;
		}
		void Tag(const char* s, COLORREF accent, UINT cp = CP_ACP)
		{
			WCHAR w[MAX_PATH + 64];
			Wide(s, w, MAX_PATH + 64, cp);
			Tag(w, accent);
		}
		// a dot, glowing in the colour while lit
		void Dot(REAL cx, REAL cy, REAL r, bool lit, COLORREF accent)
		{
			if (!draw)
				return;
			if (lit)
			{
				SolidBrush glow1(C(accent, 45)), glow2(C(accent, 90));
				g.FillEllipse(&glow1, cx - r * 2.2f, cy - r * 2.2f, r * 4.4f, r * 4.4f);
				g.FillEllipse(&glow2, cx - r * 1.5f, cy - r * 1.5f, r * 3, r * 3);
			}
			SolidBrush b(C(lit ? Mix(accent, white, 90) : RGB(0x46, 0x4a, 0x68)));
			g.FillEllipse(&b, cx - r, cy - r, r * 2, r * 2);
		}
		// a pill with a dot: lit in the colour, or dim
		void Toggle(const WCHAR* s, bool lit, COLORREF accent)
		{
			Font& f = lit ? semi : font;
			REAL tw = Width(s, f), h = lh * 0.78f, r = px * 0.22f;
			REAL w = tw + px * 2.15f;
			Need(w);
			if (draw)
			{
				RectF pr(x, y + (lh - h) / 2, w, h);
				if (lit)
				{
					for (int k = 2; k >= 1; k--)
					{
						REAL e = px * 0.12f * k;
						FillRound(g, RectF(pr.X - e, pr.Y - e, pr.Width + e * 2, pr.Height + e * 2), h / 2 + e, accent, 14);
					}
				}
				FillRound(g, pr, h / 2, lit ? Mix(pill, accent, 80) : pill);
				DrawRound(g, pr, h / 2, lit ? accent : cardline, lit ? 210 : 255);
				Dot(pr.X + px * 0.72f, pr.Y + h / 2, r, lit, accent);
				SolidBrush b(C(lit ? white : textdim));
				g.DrawString(s, -1, &f, RectF(pr.X + px * 1.4f, y, tw + px, lh), &sf, &b);
			}
			x += w + gap;
		}
		void Toggle(const char* s, bool lit, COLORREF accent, UINT cp = CP_ACP)
		{
			WCHAR w[128];
			Wide(s, w, 128, cp);
			Toggle(w, lit, accent);
		}
		// a thin bar, frac of it filled
		void Bar(REAL w, double frac, COLORREF accent)
		{
			REAL h = px * 0.3f;
			Need(w);
			if (draw)
			{
				RectF r(x, y + (lh - h) / 2, w, h);
				FillRound(g, r, h / 2, pill);
				if (frac > 0)
				{
					RectF f(r.X, r.Y, (std::max)(h, REAL(r.Width * (frac > 1 ? 1 : frac))), h);
					LinearGradientBrush lb(PointF(r.X - 1, 0), PointF(r.X + r.Width + 1, 0), C(Mix(accent, pill, 110)), C(accent));
					GraphicsPath p;
					RoundRect(&p, f, h / 2);
					g.FillPath(&lb, &p);
				}
			}
			x += w + gap;
		}
		void NewLine()
		{
			x = x0, y += lh;
		}
	};
}

// the fonts at a character height, for the language
struct InfoMonitor::Fonts
{
	int fh;
	bool jp;
	FontFamily* family;
	Font* font;
	Font* semi;
	Font* fsmall;
	Fonts(int h, bool japanese)
	: fh(h), jp(japanese)
	{
		static const WCHAR* const names[] = { L"Yu Gothic UI", L"Meiryo UI", L"Segoe UI" };
		family = 0;
		for (int i = japanese ? 0 : 2; i < 3 && !family; i++)
		{
			family = new FontFamily(names[i]);
			if (family->GetLastStatus() != Ok)
				delete family, family = 0;
		}
		if (!family)
			family = FontFamily::GenericSansSerif()->Clone();
		REAL px = h * 0.62f;
		font = new Font(family, px, FontStyleRegular, UnitPixel);
		semi = new Font(family, px, FontStyleBold, UnitPixel);
		fsmall = new Font(family, px * 0.85f, FontStyleBold, UnitPixel);
	}
	~Fonts()
	{
		delete font;
		delete semi;
		delete fsmall;
		delete family;
	}
};

InfoMonitor::InfoMonitor()
: source(0), ctx(0), data(0), seen(0), probe(0), defcfg(0), japanese(true), showall(false), shown(0), gdiplus(0), fonts(0),
  scroll(0), contenth(0)
{
}

InfoMonitor::~InfoMonitor()
{
	delete data;
	delete seen;
	delete probe;
	delete defcfg;
	delete fonts;
	if (gdiplus)
		GdiplusShutdown(gdiplus);
}

bool InfoMonitor::Init(Source s, void* c)
{
	source = s, ctx = c;
	data = new Data;
	seen = new Data;
	probe = new Data;
	memset(seen, 0, sizeof(*seen));
	GdiplusStartupInput in;
	if (GdiplusStartup(&gdiplus, &in, 0) != Ok)
		gdiplus = 0;
	if (!WinMonitor::Init(MAKEINTRESOURCE(IDD_INFOMON), "MonitorOverview", 80, 49))
		return false;
	SetUpdateTimer(250);
	return true;
}

void InfoMonitor::Start()
{
	SetUpdateTimer(250);
}

void InfoMonitor::LoadMonitorConfig()
{
	WinMonitor::LoadMonitorConfig();
	showall = GetPrivateProfileInt("MonitorOverview", "ShowAll", 0, GetM88IniPath()) != 0;
}

void InfoMonitor::SaveMonitorConfig()
{
	WinMonitor::SaveMonitorConfig();
	WritePrivateProfileString("MonitorOverview", "ShowAll", showall ? "1" : "0", GetM88IniPath());
}

void InfoMonitor::SetShowAll(bool all)
{
	showall = all;
	if (GetHWnd())
		CheckMenuItem(GetSystemMenu(GetHWnd(), FALSE), sc_showall, MF_BYCOMMAND | (showall ? MF_CHECKED : MF_UNCHECKED));
	Update();
}

// The title bar menu's "show all settings", and A (also while docked, where there's no title bar);
// the wheel scrolls (Ctrl+wheel still sizes the text, in WinMonitor)
BOOL InfoMonitor::DlgProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_INITDIALOG:
		{
			BOOL r = WinMonitor::DlgProc(hdlg, msg, wp, lp);
			HMENU hsys = GetSystemMenu(hdlg, FALSE);
			if (hsys)
			{
				AppendMenu(hsys, MF_SEPARATOR, 0, 0);
				AppendMenu(hsys, MF_STRING | (showall ? MF_CHECKED : 0), sc_showall, "すべての設定を表示(&A)\tA");
			}
			ShowScrollBar(hdlg, SB_VERT, FALSE);
			return r;
		}
	case WM_SYSCOMMAND:
		if ((wp & 0xfff0) == sc_showall)
		{
			SetShowAll(!showall);
			return TRUE;
		}
		break;
	case WM_KEYDOWN:
		if (wp == 'A' && GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_MENU) >= 0)
		{
			SetShowAll(!showall);
			return TRUE;
		}
		break;
	case WM_TIMER:
		// redrawn only when the state or a setting changed (WinMonitor would redraw every time)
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
//	The Configure list
//
void InfoMonitor::Head(const char* jp, const char* en)
{
	Setting s;
	s.kind = Setting::head;
	lstrcpyn(s.label, L(jp, en), sizeof(s.label));
	s.value[0] = 0, s.on = false;
	settings.push_back(s);
}

// a tick; left out at its default unless showall
void InfoMonitor::Check(const char* jp, const char* en, bool set, bool defon)
{
	if (!showall && set == defon)
		return;
	Setting s;
	s.kind = Setting::check;
	lstrcpyn(s.label, L(jp, en), sizeof(s.label));
	s.value[0] = 0, s.on = set;
	settings.push_back(s);
	shown++;
}

// "name  value"; left out at its default unless showall
void InfoMonitor::Choice(const char* jp, const char* en, const char* value, bool isdefault)
{
	if (!showall && isdefault)
		return;
	Setting s;
	s.kind = Setting::choice;
	lstrcpyn(s.label, L(jp, en), sizeof(s.label));
	lstrcpyn(s.value, value, sizeof(s.value));
	s.on = false;
	settings.push_back(s);
	shown++;
}

// ---------------------------------------------------------------------------
//	What's shown: the Data from WinUI, and the Configure list made from it
//
void InfoMonitor::UpdateText()
{
	ClearText();
	if (!source)
		return;
	source(ctx, data);
	const Config& c = data->cfg;
	japanese = GetFontCharset() == SHIFTJIS_CHARSET;

	// M88's defaults, once: the loader's values for every setting, read from an INI that can't exist
	// (a name Windows refuses); a setting it doesn't read keeps the current value, so counts as default
	if (!defcfg)
	{
		defcfg = new Config(c);
		char none[MAX_PATH + 16];
		wsprintf(none, "%s<none>", GetM88IniPath());
		LoadConfig(defcfg, none, true);
	}
	settings.clear();
	shown = 0;
	Configure(c, *defcfg);
}

// ---------------------------------------------------------------------------
//	Drawing
//
void InfoMonitor::DrawMain(HDC dc, bool)
{
	HWND hwnd = GetHWnd();
	RECT cr;
	int fh = GetFontHeightPx();
	if (!gdiplus || !hwnd || !GetClientRect(hwnd, &cr) || fh <= 0)
	{
		WinMonitor::DrawMain(dc, true);
		return;
	}
	UpdateText();				// (WinMonitor::DrawMain would call it)
	const Data& d = *data;
	const Config& c = d.cfg;
	const UINT sj = japanese ? 932 : CP_ACP;		// the labels' code page
	REAL cw = REAL(cr.right), ch = REAL(cr.bottom);

	Graphics g(dc);
	g.SetSmoothingMode(SmoothingModeAntiAlias);
	g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
	g.SetPixelOffsetMode(PixelOffsetModeHalf);
	{
		LinearGradientBrush bg(PointF(0, -1), PointF(0, (std::max)(ch, 1.0f) + 1), C(bgtop), C(bgbottom));
		g.FillRectangle(&bg, RectF(0, 0, cw, ch));
	}
	if (!fonts || fonts->fh != fh || fonts->jp != japanese)
	{
		delete fonts;
		fonts = new Fonts(fh, japanese);
	}
	Font& font = *fonts->font;
	Font& semi = *fonts->semi;
	Font& fsmall = *fonts->fsmall;
	REAL px = fh * 0.62f;

	StringFormat sf(StringFormat::GenericTypographic());
	sf.SetLineAlignment(StringAlignmentCenter);
	sf.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces);
	StringFormat center(&sf);
	center.SetAlignment(StringAlignmentCenter);

	// the margin, and the scroll (kept within what there is to see)
	REAL pad = (std::max)(6.0f, fh * 0.5f);
	int maxscroll = (std::max)(0, contenth - int(ch));
	scroll = (std::min)((std::max)(scroll, 0), maxscroll);
	g.TranslateTransform(pad, pad - scroll);
	REAL w = (std::max)(cw - pad * 2, 0.0f);

	// --- the machine, on a card: measured first (draw off), then drawn
	static const char* const labels[][2] =
	{
		{ "モード", "Mode" }, { "速さ", "Speed" }, { "ドライブ 1", "Drive 1" }, { "ドライブ 2", "Drive 2" },
		{ "テープ", "Tape" }, { "キーボード", "Keyboard" }, { "マウス", "Mouse" }, { "音源", "Sound" },
		{ "拡張モジュール", "Add-ons" },
	};
	const int nlabels = sizeof(labels) / sizeof(labels[0]);
	Flow f(g, sf, font, semi, fsmall, px);
	REAL labw = 0;
	WCHAR wl[64];
	for (int i = 0; i < nlabels; i++)
	{
		Wide(L(labels[i][0], labels[i][1]), wl, 64, sj);
		labw = (std::max)(labw, f.Width(wl, font));
	}
	REAL inner = px * 1.1f;							// the card's padding
	REAL top = 0, cardh = 0;
	char buf[MAX_PATH + 64];
	int lamps[3];
	statusdisplay.GetLamps(lamps);
	for (int pass = 0; pass < 2; pass++)
	{
		f.draw = pass == 1;
		if (f.draw)
		{
			RectF r(0, top, w, cardh);
			FillRound(g, r, px * 0.9f, card);
			DrawRound(g, r, px * 0.9f, cardline);
		}
		f.x0 = inner + labw + px * 1.5f, f.x1 = w - inner;
		f.y = top + inner * 0.6f;
		for (int row = 0; row < nlabels; row++)
		{
			if (row)
				f.y += f.lh;
			f.x = f.x0;
			if (f.draw)
			{
				Wide(L(labels[row][0], labels[row][1]), wl, 64, sj);
				SolidBrush lb(C(textdim));
				g.DrawString(wl, -1, &font, RectF(inner, f.y, labw + px, f.lh), &sf, &lb);
			}
			switch (row)
			{
			case 0:		// mode, clock, monitor, running
				{
					const char* mode = "?";
					switch (c.basicmode)
					{
					case Config::N88V1:		mode = "N88-V1(S)"; break;
					case Config::N88V1H:	mode = "N88-V1(H)"; break;
					case Config::N88V2:		mode = "N88-V2"; break;
					case Config::N88V2CD:	mode = "N88-V2(CD)"; break;
					case Config::N80:		mode = "N"; break;
					case Config::N802:		mode = "N80"; break;
					case Config::N80V2:		mode = "N80SR"; break;
					}
					f.Text(mode, semi, texton);
					wsprintf(buf, "%d MHz", c.clock / 10);
					f.Tag(buf, periwinkle);
					f.Tag(c.IsFV15k() ? "15 kHz" : "24 kHz", periwinkle);
					f.Toggle(d.stopped ? L"PAUSED" : L"RUNNING", true, d.stopped ? coral : teal);
				}
				break;
			case 1:		// speed
				{
					char perf[64];
					statusdisplay.GetPerf(perf, sizeof(perf));
					f.Text(perf[0] ? perf : "-", semi, texton);
					if (c.flags & Config::fullspeed)
						f.Tag("full speed", apricot);
					else if (c.flags & Config::cpuburst)
						f.Tag("burst", apricot);
					else
					{
						wsprintf(buf, "%d%%", c.speed / 10);
						f.Tag(buf, periwinkle);
					}
				}
				break;
			case 2:		// the drives: the lamp, the file, the disk, its name
			case 3:
				{
					int i = row - 2;
					const Drive& dr = d.drive[i];
					REAL r = px * 0.25f;
					f.Need(r * 4);
					f.Dot(f.x + r, f.y + f.lh / 2, r, (lamps[i] & 1) != 0, apricot);
					f.x += r * 2 + f.gap * 1.6f;
					if (!dr.mounted)
					{
						f.Text(L("なし", "empty"), font, textoff, sj);
						break;
					}
					f.Text(FileName(dr.file), semi, texton);
					if (dr.ndisks > 1)
					{
						wsprintf(buf, "disk %d/%d", dr.disk + 1, dr.ndisks);
						f.Tag(buf, periwinkle);
					}
					if (dr.title[0])
						f.Tag(dr.title, orchid, 932);
					if (dr.readonly)
						f.Tag(L("書き込み禁止", "write-protected"), coral, sj);
				}
				break;
			case 4:		// the tape, and where it is
				if (!d.tape)
					f.Text(L("なし", "empty"), font, textoff, sj);
				else
				{
					f.Text(FileName(d.tapefile), semi, texton);
					f.Bar(px * 8, d.tapelen ? double(d.tapepos) / d.tapelen : 0, teal);
					wsprintf(buf, "%u:%02u / %u:%02u", d.tapepos / 60000, d.tapepos / 1000 % 60, d.tapelen / 60000, d.tapelen / 1000 % 60);
					f.Text(buf, font, textdim);
					if (d.taperec || d.tapeplay)
						f.Toggle(d.taperec ? L"REC" : L"PLAY", true, d.taperec ? coral : teal);
				}
				break;
			case 5:		// keyboard
				f.Toggle(L"CAPS", d.caps, teal);
				f.Toggle(L"KANA", d.kana, teal);
				f.Toggle(L("ローマ字入力", "Romaji input"), c.romaji != 0, teal, sj);
				f.Tag(c.keytype == Config::PC98 ? L("PC-9801 キーボード", "PC-9801 keyboard")
					: c.keytype == Config::AT101 ? L("英語 101 キーボード", "English 101 keyboard")
					: L("日本語 106 キーボード", "Japanese 106 keyboard"), periwinkle, sj);
				break;
			case 6:		// the PC-8801 mouse (Input -> PC-8801 mouse)
				f.Toggle(L("使う", "On"), (c.flags & Config::enablemouse) != 0, teal, sj);
				wsprintf(buf, L("ジョイスティック (感度 %d)", "Joystick (sensitivity %d)"), c.mousesensibility);
				f.Toggle(buf, (c.flags & Config::mousejoymode) != 0, teal, sj);
				f.Toggle(L("カーソル自由", "Free cursor"), c.mousefree != 0, teal, sj);
				f.Toggle(L("Alt で解放", "Alt frees"), c.mouseoptype != 0, teal, sj);
				break;
			case 7:		// sound sources, lit while they play; the add-ons' own (PcgSound, jastsnd...) in orchid
				if (!d.nsound)
					f.Text(L("なし", "none"), font, textoff, sj);
				for (int i = 0; i < d.nsound; i++)
					f.Toggle(d.sound[i].name, d.sound[i].playing, d.sound[i].addon ? orchid : teal);
				break;
			case 8:		// add-ons
				if (d.addons[0])
					f.Text(d.addons, semi, texton);
				else
					f.Text(L("なし", "none"), font, textoff, sj);
				f.Tag(d.depoff ? "DEP off" : "DEP on", d.depoff ? apricot : periwinkle);
				break;
			}
		}
		cardh = f.y + f.lh + inner * 0.6f - top;
	}
	REAL y = top + cardh + px * 1.2f;

	// --- Configure, page by page: a centred heading with lines fading out each side, the settings
	// three to a line (a long one takes more places)
	REAL colw = w / 3, lh = px * 1.9f, bs = px * 0.95f;
	int col = 0;
	bool any = false;
	for (size_t i = 0; i < settings.size(); i++)
	{
		const Setting& s = settings[i];
		if (s.kind == Setting::head)
		{
			if (i + 1 >= settings.size() || settings[i + 1].kind == Setting::head)
				continue;				// a page with nothing to show
			if (col)
				y += lh, col = 0;
			if (any)
				y += px * 0.5f;
			any = true;
			Wide(s.label, wl, 64, sj);
			RectF tb;
			g.MeasureString(wl, -1, &semi, PointF(0, 0), &sf, &tb);
			REAL tx = (w - tb.Width) / 2, ly = y + lh * 0.5f;
			SolidBrush hb(C(headtext));
			g.DrawString(wl, -1, &semi, RectF(0, y, w, lh), &center, &hb);
			REAL l0 = px * 0.5f, l1 = tx - px, r0 = tx + tb.Width + px, r1 = w - px * 0.5f;
			if (l1 > l0)
			{
				LinearGradientBrush lb(PointF(l0 - 1, 0), PointF(l1 + 1, 0), C(headline, 0), C(headline, 120));
				g.FillRectangle(&lb, RectF(l0, ly, l1 - l0, 1));
			}
			if (r1 > r0)
			{
				LinearGradientBrush rb(PointF(r0 - 1, 0), PointF(r1 + 1, 0), C(headline, 120), C(headline, 0));
				g.FillRectangle(&rb, RectF(r0, ly, r1 - r0, 1));
			}
			y += lh;
			continue;
		}
		WCHAR wv[128];
		Wide(s.label, wl, 64, sj);
		Wide(s.value, wv, 128, sj);
		REAL lw = f.Width(wl, s.kind == Setting::check ? (s.on ? semi : font) : font);
		REAL iw = s.kind == Setting::check ? bs + px * 0.5f + lw : lw + px * 0.6f + f.Width(wv, semi);
		int span = (std::min)(3, int((iw + px) / colw) + 1);
		if (col && col + span > 3)
			y += lh, col = 0;
		REAL x = col * colw + px * 0.5f;
		if (s.kind == Setting::check)
		{
			RectF br(x, y + (lh - bs) / 2, bs, bs);
			if (s.on)
			{
				FillRound(g, br, bs * 0.28f, teal);
				Pen tick(C(RGB(0x0c, 0x24, 0x22)), (std::max)(1.5f, bs * 0.14f));
				tick.SetLineJoin(LineJoinRound);
				tick.SetStartCap(LineCapRound);
				tick.SetEndCap(LineCapRound);
				PointF pts[3] = { PointF(br.X + bs * 0.24f, br.Y + bs * 0.52f), PointF(br.X + bs * 0.43f, br.Y + bs * 0.71f),
								  PointF(br.X + bs * 0.77f, br.Y + bs * 0.31f) };
				g.DrawLines(&tick, pts, 3);
			}
			else
			{
				FillRound(g, br, bs * 0.28f, pill);
				DrawRound(g, br, bs * 0.28f, textoff);
			}
			SolidBrush tb(C(s.on ? texton : textoff));
			g.DrawString(wl, -1, s.on ? &semi : &font, RectF(x + bs + px * 0.5f, y, lw + px, lh), &sf, &tb);
		}
		else
		{
			SolidBrush lb(C(textdim)), vb(C(texton));
			g.DrawString(wl, -1, &font, RectF(x, y, lw + px, lh), &sf, &lb);
			g.DrawString(wv, -1, &semi, RectF(x + lw + px * 0.6f, y, colw * span, lh), &sf, &vb);
		}
		col += span;
		if (col >= 3)
			y += lh, col = 0;
	}
	if (col)
		y += lh;

	// under it all: what's left out
	if (!showall)
	{
		y += px * 0.4f;
		SolidBrush nb(C(textoff));
		if (!shown)
		{
			Wide(L("[設定] すべて既定値", "[Configure] all at the defaults"), wl, 64, sj);
			g.DrawString(wl, -1, &font, RectF(0, y, w, lh), &center, &nb);
			y += lh;
		}
		WCHAR wn[96];
		Wide(L("既定値の設定は省略 (A: すべて表示)", "Settings at the default are left out (A: show all)"), wn, 96, sj);
		g.DrawString(wn, -1, &font, RectF(0, y, w, lh), &center, &nb);
		y += lh;
	}
	contenth = int(y + pad * 2 + 0.5f);
}

// ---------------------------------------------------------------------------
//	Tools -> Configure, page by page. Each setting is compared with def, M88's default
//
// a tick, its state now and by default from the same expression of x
#define CHECK(jp, en, expr) \
	do { bool now_, def_; { const Config& x = c; now_ = (expr); } { const Config& x = def; def_ = (expr); } \
		 Check(jp, en, now_, def_); } while (0)

void InfoMonitor::Configure(const Config& c, const Config& def)
{
	char buf[128];

	Head("CPU", "CPU");
	wsprintf(buf, "%d MHz", c.clock / 10);
	Choice("動作周波数", "Clock", buf, c.clock == def.clock);
	wsprintf(buf, "%d%%", c.speed / 10);
	Choice("倍率", "Speed", buf, c.speed == def.speed);
	static const char* const ratio[] = { "1:1", "2:1", "自動", "自動" };
	static const char* const ratioen[] = { "1:1", "2:1", "auto", "auto" };
	int r = c.cpumode & 3, rd = def.cpumode & 3;
	Choice("主副 CPU 速度比", "Main:sub CPU", L(ratio[r], ratioen[r]), (r == rd) || (r >= 2 && rd >= 2));
	wsprintf(buf, "%d x 32 KB", c.erambanks);
	Choice("拡張メモリ", "Extended RAM", buf, c.erambanks == def.erambanks);
	CHECK("全力駆動", "Full speed", (x.flags & Config::fullspeed) != 0);
	CHECK("速度調整省略", "Burst", (x.flags & Config::cpuburst) != 0);
	CHECK("Sub CPU を常に駆動", "Sub CPU always runs", !(x.flags & Config::subcpucontrol));
	CHECK("ウェイト", "Wait", (x.flags & Config::enablewait) != 0);
	CHECK("M88 互換ウェイト", "M88 waits", (x.flag2 & Config::m88waits) != 0);	// m88-custom
	CHECK("FDD ウェイト", "FDD wait", !(x.flag2 & Config::fddnowait));
	CHECK("回転待ち (D88)", "D88 rotation", (x.flag2 & Config::fddrotation) != 0);	// m88-custom
	CHECK("FDC オーバーラン", "FDC overrun", !(x.flag2 & Config::fdcnooverrun));	// m88-custom
	CHECK("ディスク交換待ち", "Disk swap wait", x.fdcdelay);	// m88-custom

	Head("画面", "Screen");
	static const char* const refresh[] = { "1:1(60Hz)", "1:2(30Hz)", "1:3(20Hz)", "1:4(15Hz)" };
	Choice("画面更新頻度", "Refresh", refresh[(c.refreshtiming - 1) & 3], c.refreshtiming == def.refreshtiming);
	CHECK("PCG を使用", "PCG", (x.flags & Config::enablepcg) != 0);
	CHECK("ディジタルパレット", "Digital palette", (x.flags & Config::digitalpalette) != 0);
	CHECK("描画の優先度を下げる", "Low draw priority", (x.flags & Config::drawprioritylow) != 0);

	Head("音", "Sound");
	if (c.sound)
		wsprintf(buf, "%d Hz, %u ms", c.sound, c.soundbuffer);
	else
		lstrcpy(buf, "Silent");
	Choice("再生周波数", "Sample rate", buf, c.sound == def.sound && c.soundbuffer == def.soundbuffer);
	const uint opn44 = Config::enableopna, opn44off = Config::disableopn44, a8 = Config::opnaona8 | Config::opnona8;
	Choice("FM 音源 (44h)", "FM (44h)", (c.flag2 & Config::disableopn44) ? L("なし(V2時OPN)", "none (OPN in V2)")
		: (c.flags & Config::enableopna) ? L("OPNA 相当", "OPNA") : L("OPN 相当", "OPN"),
		(c.flags & opn44) == (def.flags & opn44) && (c.flag2 & opn44off) == (def.flag2 & opn44off));
	Choice("FM 音源 (A8h)", "FM (A8h)", (c.flags & Config::opnaona8) ? "OPNA (PC-8801-23)"
		: (c.flags & Config::opnona8) ? "OPN (PC-8801-11)" : L("なし", "none"), (c.flags & a8) == (def.flags & a8));
	CHECK("CMD SING を使う", "CMD SING", !(x.flags & Config::disablesing));
	CHECK("音の合成を優先", "Mix sound always", (x.flags & Config::mixsoundalways) != 0);
	CHECK("高精度合成", "Precise mixing", (x.flags & Config::precisemixing) != 0);
	CHECK("WaveOut API で再生", "WaveOut API", (x.flag2 & Config::usewaveoutdrv) != 0);
	CHECK("DirectSoundNotify", "DirectSoundNotify", (x.flag2 & Config::usedsnotify) != 0);
	CHECK("音のずれを補正しない", "Legacy sound buffer", (x.flag2 & Config::soundlegacy) != 0);

	Head("音量", "Volume");
	wsprintf(buf, "Master %d  FM %d  SSG %d  ADPCM %d  Rhythm %d (dB)", c.volmaster, c.volfm, c.volssg, c.voladpcm, c.volrhythm);
	Choice("音量", "Volume", buf, c.volmaster == def.volmaster && c.volfm == def.volfm && c.volssg == def.volssg
		&& c.voladpcm == def.voladpcm && c.volrhythm == def.volrhythm);

	Head("DIP-SW", "DIP-SW");
	// bit i set = the L (lower) choice, as on the page
	static const char* const sw[][3] =
	{
		{ "起動時のモード", "ターミナル", "BASIC" },
		{ "1行の文字数", "80 文字", "40 文字" },
		{ "1画面の行数", "25 行", "20 行" },
		{ "S パラメータ", "有効", "無効" },
		{ "DEL コード", "処理する", "無視する" },
		{ "パリティチェック", "あり", "無し" },
		{ "パリティ", "偶数", "奇数" },
		{ "データビット", "8 ビット", "7 ビット" },
		{ "ストップビット", "2 ビット", "1 ビット" },
		{ "X パラメータ", "有効", "無効" },
		{ "通信方式", "半二重", "全二重" },
		{ "FDD より起動", "自動", "しない" },
	};
	static const char* const swen[][3] =
	{
		{ "Boot mode", "terminal", "BASIC" },
		{ "Columns", "80", "40" },
		{ "Lines", "25", "20" },
		{ "S parameter", "on", "off" },
		{ "DEL code", "process", "ignore" },
		{ "Parity check", "yes", "no" },
		{ "Parity", "even", "odd" },
		{ "Data bits", "8", "7" },
		{ "Stop bits", "2", "1" },
		{ "X parameter", "on", "off" },
		{ "Duplex", "half", "full" },
		{ "Boot from FDD", "auto", "no" },
	};
	for (int i = 0; i < 12; i++)
	{
		int l = (c.dipsw >> i) & 1, ld = (def.dipsw >> i) & 1;
		Choice(L(sw[i][0], swen[i][0]), L(sw[i][0], swen[i][0]), L(sw[i][1 + l], swen[i][1 + l]), l == ld);
	}

	Head("その他", "Other");
	CHECK("終了時の位置を記憶", "Remember position", (x.flag2 & Config::saveposition) != 0);
	CHECK("リセット・終了の確認", "Ask before reset", (x.flags & Config::askbeforereset) != 0);
	CHECK("キーでメニューを抑制", "No menu by key", (x.flags & Config::suppressmenu) != 0);
	CHECK("方向キーをテンキーに", "Arrows as keypad", (x.flags & Config::usearrowfor10) != 0);
	CHECK("ジョイパッドを使う", "Joypad", (x.flags & Config::enablepad) != 0);
	CHECK("パッドのボタン入替", "Swap pad buttons", (x.flags & Config::swappadbuttons) != 0);
	CHECK("F12 を Reset とする", "F12 is Reset", !(x.flags & Config::disablef12reset));
	CHECK("SS 名を自動生成", "Auto shot names", (x.flag2 & Config::genscrnshotname) != 0);
	CHECK("スナップショット圧縮", "Compress snapshots", (x.flag2 & Config::compresssnapshot) != 0);
	CHECK("ショートカットにアプリ", "Apps key shortcuts", (x.flag2 & Config::appshortcut) != 0);
	CHECK("ドロップでリセット", "Reset on drop", x.autoreset != 0);
	CHECK("スナップショット復元", "Resume", x.resume != 0);
	CHECK("外部ディスク音を使用", "External disk sound", x.fddsoundtype == 1);
	CHECK("デバッガーを使用", "Debugger menu", x.debugmenu != 0);

	Head("シェーダー", "Shader");
	const char* p = c.ShaderPreset();
	const char* pn = FileName(p);
	Choice("プリセット", "Preset", *pn ? pn : L("なし", "none"), !*pn);
	CHECK("200 ラインを 640x400 で", "200 lines as 640x400", x.shaderraster != 0);

	Head("ROMEO", "ROMEO");
	wsprintf(buf, "%d ms", c.romeolatency);
	Choice("発音遅延", "Latency", buf, c.romeolatency == def.romeolatency);
}

#undef CHECK
