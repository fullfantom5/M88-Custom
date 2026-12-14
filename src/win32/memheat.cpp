// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Memory & CPU
// ---------------------------------------------------------------------------
//	A heat map of the main CPU's 64 KB address space: one cell a byte, 256 to a row (a row is a page,
//	0000 at the top). A byte glows teal when it's read, coral when it's written, sand when both, and
//	fades back over about a second; under the glow it stays a little lighter once it has been read,
//	and lighter again once written, so what a program has used shows after the glow has gone.
//	Opcode fetches are reads too, so running code glows teal.
//
//	Above the map: how much of the main RAM (the 64 KB of RAM, whatever bank is seen at the time) and
//	of the graphics VRAM (3 planes of 16 KB) has been written since the window was opened or cleared
//	(right click), how many bytes were read and written in the last second, and how busy the CPU is:
//	an estimate, the share of its time not spent in wait loops (see Slice), as a bar over the last half
//	second and a graph of the last 15 seconds. Beside the map the bank
//	each part of the address space reads from now (ROM, RAM, GVRAM, TVRAM, ERAM...). The mouse over
//	the map shows the address, its bank, and when it was last read and written.
//
//	It hooks every read and write of the main CPU (IMemoryManager, as Debug -> Windows -> Show Memory does) only while
//	the window is open, so emulation is a little slower then and not at all otherwise. Nothing in the
//	machine changes: the hooks pass every access on.
//
//	A monitor window like Sound meter: it stays open, docks and snaps, Ctrl+wheel sizes it, and it
//	draws itself with GDI+ (part of Windows) in the same colours.

#include "headers.h"
#include "resource.h"
#include "memheat.h"
#include "wincore.h"
#include "pc88/memory.h"
#include "if/ifguid.h"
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

	const uint32 fade = 1000;			// ms a byte glows after it's used

	// the colours: Sound meter's
	const COLORREF bgtop = RGB(0x15, 0x17, 0x2c), bgbottom = RGB(0x08, 0x09, 0x15);
	const COLORREF track = RGB(0x1c, 0x20, 0x38), trackline = RGB(0x2a, 0x2e, 0x4c);
	const COLORREF headtext = RGB(0xc9, 0xd1, 0xf0), headline = RGB(0x7a, 0x8c, 0xc8);
	const COLORREF textoff = RGB(0x5c, 0x62, 0x83), texton = RGB(0xe8, 0xea, 0xf6);
	const COLORREF sand = RGB(0xf2, 0xc4, 0x6d), coral = RGB(0xf2, 0x77, 0x7a);
	const COLORREF teal = RGB(0x4f, 0xd6, 0xc0), periwinkle = RGB(0x7a, 0xa8, 0xff), lavender = RGB(0xa9, 0x9c, 0xff);
	const COLORREF white = RGB(0xff, 0xff, 0xff);
	// the map's cells before they glow
	const COLORREF cellnone = RGB(0x10, 0x12, 0x24);	// not used since opened
	const COLORREF cellread = RGB(0x24, 0x31, 0x4c);	// read
	const COLORREF cellwrite = RGB(0x3a, 0x34, 0x55);	// written

	// a bank's name (Memory::MemID)
	const char* BankName(uint b)
	{
		static const char* const names[] =
		{
			"RAM", "TVRAM",
			"N88 ROM", "N ROM", "N80 ROM", "N80SR ROM", "N80SR ROM", "N88 4th ROM 0", "N88 4th ROM 1", "N88 4th ROM 2", "N88 4th ROM 3",
			"GVRAM B", "GVRAM R", "GVRAM G", "GVRAM ALU", "CD-ROM BIOS", "CD-ROM BIOS", "Dictionary",
			"Ext ROM 1", "Ext ROM 2", "Ext ROM 3", "Ext ROM 4", "Ext ROM 5", "Ext ROM 6", "Ext ROM 7",
		};
		static char eram[16];
		if (b < sizeof(names) / sizeof(names[0]))
			return names[b];
		wsprintf(eram, "ERAM %d", b - Memory::mERAM);
		return eram;
	}

	// "512 B", "3.5 KB"
	void Bytes(int n, char* s)
	{
		if (n < 1024)
			wsprintf(s, "%d B", n);
		else
			wsprintf(s, "%d.%d KB", n / 1024, (n % 1024) * 10 / 1024);
	}

	// "0.3 s ago", "12 s ago", "-"
	void Age(uint32 now, uint32 t, char* s)
	{
		if (!t)
		{
			lstrcpy(s, "-");
			return;
		}
		uint32 ms = now - t;
		if (ms < 10000)
			wsprintf(s, "%d.%d s ago", ms / 1000, ms / 100 % 10);
		else if (ms < 600000)
			wsprintf(s, "%d s ago", ms / 1000);
		else
			wsprintf(s, "%d min ago", ms / 60000);
	}
}

// the fonts at a character height (Segoe UI, in pixels)
struct MemHeat::Fonts
{
	int fh;
	FontFamily family;
	Font font, semi, tiny, mono;
	Fonts(int h)
	: fh(h), family(L"Segoe UI"),
	  font(&family, h * 0.62f, FontStyleRegular, UnitPixel), semi(&family, h * 0.62f, FontStyleBold, UnitPixel),
	  tiny(&family, h * 0.62f * 0.8f, FontStyleRegular, UnitPixel), mono(L"Consolas", h * 0.62f * 0.85f, FontStyleRegular, UnitPixel)
	{
	}
};

MemHeat::MemHeat()
: core(0), mm(0), gmb(0), mid(-1), now(1), nram(0), ngv(0), recentr(0), recentw(0),
  mapx(0), mapy(0), mapscale(0), mapsy(0), hover(-1), gdiplus(0), fonts(0)
{
	layer.bmp = 0, layer.bits = 0, layer.w = layer.h = 0;
	memset(&geo, 0, sizeof(geo));
	memset(heat, 0, sizeof(heat));
	Clear();
	ResetBusy();
}

MemHeat::~MemHeat()
{
	Free(layer);
	delete fonts;
	if (gdiplus)
		GdiplusShutdown(gdiplus);
}

bool MemHeat::Init(WinCore* c)
{
	core = c;
	GdiplusStartupInput in;
	if (GdiplusStartup(&gdiplus, &in, 0) != Ok)
		gdiplus = 0;
	if (!WinMonitor::Init(MAKEINTRESOURCE(IDD_MEMHEAT), "MonitorMemHeat", 60, 40))
		return false;
	SetUpdateTimer(33);
	return true;
}

void MemHeat::Clear()
{
	memset(lastr, 0, sizeof(lastr));
	memset(lastw, 0, sizeof(lastw));
	memset(flags, 0, sizeof(flags));
	memset(gvw, 0, sizeof(gvw));
}

void MemHeat::ResetBusy()
{
	memset(stamp, 0, sizeof(stamp));
	sliceid = 1, sliceacc = slicedistinct = 0;
	busyacc = idleacc = prevbusy = previdle = 0;
	for (int i = 0; i < histlen; i++)
		hist[i] = 0;
	histpos = histn = 0;
	histbusy = histidle = 0, histtime = GetTickCount();
	busy = -1;
	for (int i = 0; i < 16; i++)
		recentbusy[i] = recentidle[i] = 0;
	recentpos = 0;
}

// ---------------------------------------------------------------------------
//	The hooks: while the window is open, every access of the main CPU comes here first
//
void MemHeat::Start()
{
	if (mm && mid >= 0)
		Stop();			// still hooked: never on top of its own hooks
	Clear();
	ResetBusy();
	now = Max(1u, uint32(GetTickCount()));
	SetUpdateTimer(33);
	if (!core)
		return;
	core->Lock();
	mm = (IMemoryManager*) core->QueryIF(M88IID_MemoryManager1);
	gmb = (IGetMemoryBank*) core->QueryIF(M88IID_GetMemoryBank);
	if (mm && gmb)
	{
		mid = mm->Connect(this, true);
		if (mid >= 0)
		{
			mm->AllocR(mid, 0, 0x10000, Rd);
			mm->AllocW(mid, 0, 0x10000, Wr);
		}
	}
	core->Unlock();
}

void MemHeat::Stop()
{
	if (!core)
		return;
	core->Lock();
	if (mm && mid >= 0)
	{
		mm->ReleaseR(mid, 0, 0x10000);
		mm->ReleaseW(mid, 0, 0x10000);
		mm->Disconnect(mid);
	}
	mm = 0;
	mid = -1;
	core->Unlock();
}

uint MEMCALL MemHeat::Rd(void* p, uint a)
{
	MemHeat* m = reinterpret_cast<MemHeat*>(p);
	m->lastr[a] = m->now;
	m->flags[a] |= fread;
	m->Slice(a);
	return m->mm->Read8P(m->mid, a);
}

void MEMCALL MemHeat::Wr(void* p, uint a, uint d)
{
	MemHeat* m = reinterpret_cast<MemHeat*>(p);
	m->lastw[a] = m->now;
	uint8 f = fwrite;
	uint b = m->gmb->GetWrBank(a);
	if (b == Memory::mRAM)
		f |= fram;
	else if (a >= 0xc000)
	{
		if (b >= Memory::mG0 && b <= Memory::mG2)
			m->gvw[b - Memory::mG0][a - 0xc000] = 1;
		else if (b == Memory::mALU)		// (the ALU writes the planes its mode picks: counted as all three)
			m->gvw[0][a - 0xc000] = m->gvw[1][a - 0xc000] = m->gvw[2][a - 0xc000] = 1;
	}
	m->flags[a] |= f;
	m->Slice(a);
	m->mm->Write8P(m->mid, a, d);
}

// A wait loop (polling a port or a flag in memory, counting down a delay, calling a small key routine)
// runs the same few bytes over and over; work (drawing, copying, decoding, game logic) moves through
// memory. So a slice of 1024 accesses that touched no more than 48 distinct addresses is counted idle.
// (A long calculation in registers only would count as idle too; it's rare.) Accesses stand for time:
// the CPU makes about the same number per cycle in either kind of code
//
void MemHeat::Slice(uint a)
{
	if (stamp[a] != sliceid)
		stamp[a] = sliceid, slicedistinct++;
	if (++sliceacc < slicelen)
		return;
	if (slicedistinct <= idlemax)
		idleacc += slicelen;
	else
		busyacc += slicelen;
	sliceacc = slicedistinct = 0;
	if (++sliceid == 0)
	{
		memset(stamp, 0, sizeof(stamp));
		sliceid = 1;
	}
}

// ---------------------------------------------------------------------------
//	Each frame: the time the hooks stamp, the counts, and the map's picture
//
void MemHeat::UpdateText()
{
	uint32 t = Max(1u, uint32(GetTickCount()));
	now = t;
	nram = ngv = recentr = recentw = 0;
	for (int p = 0; p < 3; p++)
		for (int a = 0; a < 0x4000; a++)
			ngv += gvw[p][a];

	// CPU busy: this frame's slices, the bar over the last 16 frames (about half a second), and a
	// sample for the graph every 100 ms (none while the CPU doesn't run: the graph stops)
	uint32 b = busyacc, i = idleacc;
	uint32 db = b - prevbusy, di = i - previdle;
	prevbusy = b, previdle = i;
	recentbusy[recentpos] = db, recentidle[recentpos] = di;
	recentpos = (recentpos + 1) % 16;
	uint32 sb = 0, si = 0;
	for (int k = 0; k < 16; k++)
		sb += recentbusy[k], si += recentidle[k];
	busy = sb + si ? float(sb) / float(sb + si) : -1;
	histbusy += db, histidle += di;
	if (t - histtime >= histms)
	{
		histtime = t - histtime < 2 * histms ? histtime + histms : t;
		if (histbusy + histidle)
		{
			hist[histpos] = float(histbusy) / float(histbusy + histidle);
			histpos = (histpos + 1) % histlen;
			histn = Min(histn + 1, int(histlen));
		}
		histbusy = histidle = 0;
	}

	// the map's colours, and the counts, in one pass over the 64 KB
	for (int a = 0; a < 0x10000; a++)
	{
		uint8 f = flags[a];
		nram += (f & fram) != 0;
		COLORREF c = f & fwrite ? cellwrite : f & fread ? cellread : cellnone;
		uint32 ar = lastr[a] ? t - lastr[a] : fade, aw = lastw[a] ? t - lastw[a] : fade;
		recentr += ar < fade;
		recentw += aw < fade;
		int hr = ar < fade ? int((fade - ar) * 256 / fade) : 0;
		int hw = aw < fade ? int((fade - aw) * 256 / fade) : 0;
		if (hr || hw)
		{
			// the glow: teal read, coral written, sand both; strongest just after, fading out
			int h = Max(hr, hw);
			COLORREF g = hr && hw ? sand : hw ? coral : teal;
			c = Mix(c, g, 40 + h * 216 / 256);
		}
		heat[a] = (GetRValue(c) << 16) | (GetGValue(c) << 8) | GetBValue(c);
	}
}

// The margin round it all: half a character height, at least 6 pixels
int MemHeat::Pad()
{
	return Max(6, GetFontHeightPx() / 2);
}

// the address under the mouse (client coordinates), or -1
int MemHeat::HoverAddr(int x, int y)
{
	if (mapscale <= 0)
		return -1;
	float fx = (x - Pad() - mapx) / mapscale, fy = (y - Pad() - mapy) / mapsy;
	if (fx < 0 || fy < 0 || fx >= 256 || fy >= 256)
		return -1;
	return int(fy) * 256 + int(fx);
}

// ---------------------------------------------------------------------------
//	Drawn every frame into the picture WinMonitor keeps, so it never flickers. What only changes with
//	the window's size and font (the layer) is drawn once and copied; the map is written straight into
//	the picture, a cell a byte; the bars, figures, graph and banks are drawn over them
//
bool MemHeat::Make(Bitmap32& b, int w, int h)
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

void MemHeat::Free(Bitmap32& b)
{
	if (b.bmp)
		DeleteObject(b.bmp);
	b.bmp = 0, b.bits = 0, b.w = b.h = 0;
}

// Where everything goes, inside the margin: the bars under the heading, the graph under them, and the
// map filling the space left (a byte's cell as wide as the width gives and as tall as the height
// gives, so the window has no empty band whatever its shape)
void MemHeat::Layout(int cwi, int chi)
{
	int fw = GetFontWidth(), fh = GetFontHeightPx(), pad = Pad();
	Geo& o = geo;
	o.cw = (std::max)(REAL(cwi) - pad * 2, 0.0f), o.ch = (std::max)(REAL(chi) - pad * 2, 0.0f);
	o.labw = fw * 14.0f, o.figw = fw * 15.0f;
	o.barx = o.labw, o.barw = (std::max)(o.cw - o.labw - o.figw - fw, REAL(fw));
	o.bary = REAL(fh);				// (after the heading)
	o.gh = fh * 3.0f, o.gy = o.bary + fh * 4 + fh * 0.2f;
	REAL y = o.gy + o.gh + fh * 0.5f;
	o.leftw = fw * 4.5f, o.rightw = fw * 11.0f;
	REAL bottom = fh * 2.4f;
	o.mw = o.cw - o.leftw - o.rightw, o.mh = o.ch - y - bottom;
	o.map = o.mw >= 64 && o.mh >= 64;
	mapx = o.leftw, mapy = y;
	mapscale = o.map ? o.mw / 256 : 0, mapsy = o.mh / 256;
}

// The layer: the background darker towards the bottom, the heading centred with lines fading out each
// side, the bars' labels and tracks, the graph's panel, grid and scale, the map's frame, its addresses
// at the left and the legend under it
void MemHeat::DrawLayer(int cwi, int chi)
{
	if (!Make(layer, cwi, chi))
		return;
	int fw = GetFontWidth(), fh = GetFontHeightPx();
	const Geo& o = geo;
	HDC mem = CreateCompatibleDC(0);
	HGDIOBJ oldbmp = SelectObject(mem, layer.bmp);
	{
		Graphics g(mem);
		g.SetSmoothingMode(SmoothingModeAntiAlias);
		g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
		g.SetPixelOffsetMode(PixelOffsetModeHalf);
		{
			REAL ch = REAL(chi);
			LinearGradientBrush bg(PointF(0, -1), PointF(0, (std::max)(ch, 1.0f) + 1), C(bgtop), C(bgbottom));
			g.FillRectangle(&bg, RectF(0, 0, REAL(cwi), ch));
		}
		int pad = Pad();
		g.TranslateTransform(REAL(pad), REAL(pad));
		REAL cw = o.cw;
		Font& font = fonts->font;
		Font& semi = fonts->semi;
		Font& tiny = fonts->tiny;
		Font& mono = fonts->mono;
		StringFormat left, right, center;
		left.SetLineAlignment(StringAlignmentCenter);
		left.SetFormatFlags(StringFormatFlagsNoWrap);
		right.SetAlignment(StringAlignmentFar);
		right.SetLineAlignment(StringAlignmentCenter);
		right.SetFormatFlags(StringFormatFlagsNoWrap);
		center.SetAlignment(StringAlignmentCenter);
		center.SetLineAlignment(StringAlignmentCenter);
		center.SetFormatFlags(StringFormatFlagsNoWrap);
		WCHAR w[128];
		char s[128];
		SolidBrush bon(C(texton)), boff(C(textoff)), bhead(C(headtext));

		{
			Wide("Memory & CPU", w, 128);
			RectF tb;
			g.MeasureString(w, -1, &semi, PointF(0, 0), &tb);
			REAL tx = (cw - tb.Width) / 2, ly = fh * 0.55f;
			g.DrawString(w, -1, &semi, RectF(0, 0, cw, REAL(fh)), &center, &bhead);
			REAL l0 = fw * 0.5f, l1 = tx - fw, r0 = tx + tb.Width + fw, r1 = cw - fw * 0.5f;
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
		}

		static const char* const labels[4] = { "Main RAM written", "GVRAM written", "Used in the last second", "CPU busy (estimate)" };
		for (int i = 0; i < 4; i++)
		{
			REAL y = o.bary + i * fh;
			Wide(labels[i], w, 128);
			g.DrawString(w, -1, &font, RectF(0, y, o.labw, REAL(fh)), &left, &bon);
			REAL h = fh * 0.42f, y0 = y + (fh - h) / 2;
			RectF tr(o.barx, y0, o.barw, h);
			SolidBrush tb(C(track));
			FillRound(g, tr, h / 2, tb);
			DrawRound(g, tr, h / 2, C(trackline));
		}

		{
			REAL gy = o.gy, gh = o.gh, barx = o.barx, barw = o.barw;
			Wide("last 15 s", w, 128);
			g.DrawString(w, -1, &tiny, RectF(0, gy, o.labw - fw, REAL(fh)), &left, &boff);
			RectF panel(barx, gy, barw, gh);
			SolidBrush pb(C(RGB(0x0c, 0x0e, 0x1f), 230));
			FillRound(g, panel, 4, pb);
			DrawRound(g, panel, 4, C(trackline));
			SolidBrush grid(C(headline, 30));
			for (int k = 1; k < 4; k++)
				g.FillRectangle(&grid, RectF(barx + 2, gy + gh * k / 4, barw - 4, 1));
			g.DrawString(L"100%", -1, &tiny, RectF(barx + barw + fw * 0.3f, gy - fh / 2.0f + 1, o.figw, REAL(fh)), &left, &boff);
			g.DrawString(L"0%", -1, &tiny, RectF(barx + barw + fw * 0.3f, gy + gh - fh / 2.0f, o.figw, REAL(fh)), &left, &boff);
		}

		if (o.map)
		{
			RectF frame(mapx - 3, mapy - 3, o.mw + 6, o.mh + 6);
			SolidBrush fb(C(RGB(0x0c, 0x0e, 0x1f), 230));
			FillRound(g, frame, 4, fb);
			DrawRound(g, frame, 4, C(trackline));
			// its address every 4 KB at the left (fewer when the rows are close)
			int step = 16;
			while (step < 256 && step * mapsy < fh * 0.95f)
				step *= 2;
			for (int row = 0; row < 256; row += step)
			{
				wsprintf(s, "%.4X", row * 256);
				Wide(s, w, 128);
				g.DrawString(w, -1, &mono, RectF(0, mapy + row * mapsy - fh / 2.0f + 1, mapx - fw * 0.6f, REAL(fh)), &right, &boff);
			}
			// the legend
			static const struct { COLORREF c; const char* s; } items[] =
			{
				{ teal, "read" }, { coral, "written" }, { sand, "both" }, { cellread, "was read" }, { cellwrite, "was written" },
			};
			REAL x = mapx, ly = mapy + o.mh + fh * 0.45f;
			for (int i = 0; i < 5; i++)
			{
				REAL r = fh * 0.28f;
				SolidBrush sw(C(items[i].c));
				FillRound(g, RectF(x, ly + fh / 2.0f - r, r * 2, r * 2), r * 0.4f, sw);
				if (i >= 3)
					DrawRound(g, RectF(x, ly + fh / 2.0f - r, r * 2, r * 2), r * 0.4f, C(headline, 90));
				Wide(items[i].s, w, 128);
				RectF tb;
				g.MeasureString(w, -1, &tiny, PointF(0, 0), &tb);
				g.DrawString(w, -1, &tiny, RectF(x + r * 2 + fw * 0.4f, ly, tb.Width + 2, REAL(fh)), &left, &boff);
				x += r * 2 + fw * 0.4f + tb.Width + fw * 1.2f;
			}
		}
	}
	SelectObject(mem, oldbmp);
	DeleteDC(mem);
}

// The map into the picture itself, a byte's colour in every pixel whose centre is in its cell (as GDI+
// draws an image with nearest-neighbour scaling, but without making a scaled copy first)
void MemHeat::DrawMap(HDC dc)
{
	const Geo& o = geo;
	int pad = Pad();
	REAL x0f = pad + mapx, y0f = pad + mapy;
	HBITMAP hb = (HBITMAP) GetCurrentObject(dc, OBJ_BITMAP);
	DIBSECTION ds;
	if (!hb || GetObject(hb, sizeof(ds), &ds) != sizeof(ds) || !ds.dsBm.bmBits || ds.dsBm.bmBitsPixel != 32)
	{
		// (not a DIB section: GDI scales it, cells a pixel off at most)
		BITMAPINFO bi;
		memset(&bi, 0, sizeof(bi));
		bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
		bi.bmiHeader.biWidth = 256, bi.bmiHeader.biHeight = -256;
		bi.bmiHeader.biPlanes = 1, bi.bmiHeader.biBitCount = 32, bi.bmiHeader.biCompression = BI_RGB;
		StretchDIBits(dc, int(x0f + 0.5f), int(y0f + 0.5f), int(o.mw + 0.5f), int(o.mh + 0.5f), 0, 0, 256, 256,
					  heat, &bi, DIB_RGB_COLORS, SRCCOPY);
		return;
	}
	GdiFlush();
	int W = ds.dsBm.bmWidth, H = ds.dsBm.bmHeight;
	uint8* bits = (uint8*) ds.dsBm.bmBits;
	int stride = ds.dsBm.bmWidthBytes;
	// which way up its rows are (GetObject gives the height as positive either way): a pixel set at the
	// top, and where it lands; once a picture
	static HBITMAP seenbmp = 0;
	static bool topdown = true;
	if (hb != seenbmp && W > 0 && H > 1)
	{
		uint32* first = (uint32*) bits;
		uint32 keep = *first;
		*first = 0;
		SetPixelV(dc, 0, 0, RGB(1, 2, 3));
		GdiFlush();
		topdown = (*first & 0xffffff) == 0x010203;
		*first = keep;
		if (!topdown)
			SetPixelV(dc, 0, 0, RGB((keep >> 16) & 255, (keep >> 8) & 255, keep & 255));
		GdiFlush();
		seenbmp = hb;
	}
	int xa = Max(0, int(ceil(x0f - 0.5f))), xb = Min(W, int(ceil(x0f + o.mw - 0.5f)));
	int ya = Max(0, int(ceil(y0f - 0.5f))), yb = Min(H, int(ceil(y0f + o.mh - 0.5f)));
	if (xa >= xb || ya >= yb)
		return;
	std::vector<int> sx(xb - xa);
	for (int x = xa; x < xb; x++)
		sx[x - xa] = Min(255, int((x + 0.5 - x0f) * 256 / o.mw));
	for (int y = ya; y < yb; y++)
	{
		int sy = Min(255, int((y + 0.5 - y0f) * 256 / o.mh));
		const uint32* src = heat + sy * 256;
		uint32* row = (uint32*) (bits + (topdown ? y : H - 1 - y) * stride);
		for (int x = xa; x < xb; x++)
			row[x] = src[sx[x - xa]];
	}
}

// A frame: the layer, the map, then the bars' levels and figures, the graph, the 4 KB lines over the
// map, the bank each part reads from now, and the address under the mouse
void MemHeat::DrawFrame(HDC dc, int cwi, int chi)
{
	int fw = GetFontWidth(), fh = GetFontHeightPx();
	const Geo& o = geo;
	{
		HDC mem = CreateCompatibleDC(dc);
		HGDIOBJ oldbmp = SelectObject(mem, layer.bmp);
		BitBlt(dc, 0, 0, cwi, chi, mem, 0, 0, SRCCOPY);
		SelectObject(mem, oldbmp);
		DeleteDC(mem);
	}
	if (o.map)
		DrawMap(dc);

	Graphics g(dc);
	g.SetSmoothingMode(SmoothingModeAntiAlias);
	g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
	g.SetPixelOffsetMode(PixelOffsetModeHalf);
	int pad = Pad();
	g.TranslateTransform(REAL(pad), REAL(pad));
	REAL cw = o.cw;
	Font& font = fonts->font;
	Font& tiny = fonts->tiny;
	StringFormat left, right;
	left.SetLineAlignment(StringAlignmentCenter);
	left.SetFormatFlags(StringFormatFlagsNoWrap);
	right.SetAlignment(StringAlignmentFar);
	right.SetLineAlignment(StringAlignmentCenter);
	right.SetFormatFlags(StringFormatFlagsNoWrap);
	WCHAR w[128];
	char s[128];
	SolidBrush bon(C(texton)), boff(C(textoff));

	// the bars' levels, and their figures
	struct Bar { int n, total; COLORREF col; };
	Bar bars[4] =
	{
		{ nram, 0x10000, periwinkle },
		{ ngv, 0xc000, lavender },
		{ recentr + recentw, 0x20000, teal },
		{ 0, 1, sand },
	};
	REAL barx = o.barx, barw = o.barw;
	for (int i = 0; i < 4; i++)
	{
		const Bar& b = bars[i];
		REAL y = o.bary + i * fh;
		REAL h = fh * 0.42f, y0 = y + (fh - h) / 2;
		if (i < 2)
		{
			REAL lw = barw * b.n / b.total;
			if (b.n > 0)
			{
				lw = (std::max)(lw, h);
				LinearGradientBrush lb(PointF(barx - 1, 0), PointF(barx + barw + 1, 0), C(b.col), C(coral));
				Color cs[3] = { C(Mix(b.col, track, 110)), C(b.col), C(Mix(b.col, white, 60)) };
				REAL ps[3] = { 0, 0.6f, 1 };
				lb.SetInterpolationColors(cs, ps, 3);
				FillRound(g, RectF(barx, y0, lw, h), h / 2, lb);
			}
			// the size written, and the per cent
			char ns[16];
			Bytes(b.n, ns);
			wsprintf(s, "%s / %d KB  %d%%", ns, b.total / 1024, (b.n * 100 + b.total / 2) / b.total);
		}
		else if (i == 3)
		{
			// teal when it mostly waits, through sand, to coral when it never does
			if (busy > 0)
			{
				REAL lw = (std::max)(REAL(barw * busy), h);
				LinearGradientBrush lb(PointF(barx - 1, 0), PointF(barx + barw + 1, 0), C(teal), C(coral));
				Color cs[3] = { C(teal), C(sand), C(coral) };
				REAL ps[3] = { 0, 0.6f, 1 };
				lb.SetInterpolationColors(cs, ps, 3);
				FillRound(g, RectF(barx, y0, lw, h), h / 2, lb);
			}
			if (busy < 0)
				lstrcpy(s, "stopped");
			else
				wsprintf(s, "%d%%", int(busy * 100 + 0.5f));
		}
		else
		{
			// reads teal, then writes coral, on one bar of the 64 KB (each part out of 64 KB)
			REAL rw = barw * recentr / 0x10000 / 2, ww = barw * recentw / 0x10000 / 2;
			if (recentr > 0)
			{
				SolidBrush rb(C(teal));
				FillRound(g, RectF(barx, y0, (std::max)(rw, h), h), h / 2, rb);
			}
			if (recentw > 0)
			{
				SolidBrush wb(C(coral));
				FillRound(g, RectF(barx + barw / 2, y0, (std::max)(ww, h), h), h / 2, wb);
			}
			char rs[16], ws[16];
			Bytes(recentr, rs);
			Bytes(recentw, ws);
			wsprintf(s, "R %s  W %s", rs, ws);
		}
		Wide(s, w, 128);
		g.DrawString(w, -1, &font, RectF(cw - o.figw, y, o.figw, REAL(fh)), &right, &bon);
	}

	// the CPU busy graph: the last 15 seconds, the newest at the right
	if (histn >= 2)
	{
		REAL gy = o.gy, gh = o.gh;
		REAL step = barw / (histlen - 1), base = gy + gh - 1;
		PointF pts[histlen + 2];
		int n = 0;
		for (int k = histlen - histn; k < histlen; k++)
		{
			float v = hist[(histpos + k) % histlen];
			pts[n++] = PointF(barx + k * step, base - (gh - 2) * v);
		}
		GraphicsPath area;
		area.AddLines(pts, n);
		area.AddLine(pts[n - 1], PointF(pts[n - 1].X, base));
		area.AddLine(PointF(pts[n - 1].X, base), PointF(pts[0].X, base));
		area.CloseFigure();
		LinearGradientBrush ab(PointF(0, base + 1), PointF(0, gy - 1), C(teal, 40), C(coral, 150));
		Color cs[3] = { C(teal, 40), C(sand, 110), C(coral, 160) };
		REAL ps[3] = { 0, 0.6f, 1 };
		ab.SetInterpolationColors(cs, ps, 3);
		g.FillPath(&ab, &area);
		Pen line(C(sand), 1.5f);
		line.SetLineJoin(LineJoinRound);
		g.DrawLines(&line, pts, n);
	}

	if (!o.map)
		return;
	REAL mw = o.mw, mh = o.mh;
	// a faint line every 4 KB over the map
	{
		SolidBrush grid(C(headline, 30));
		g.SetSmoothingMode(SmoothingModeNone);
		for (int row = 16; row < 256; row += 16)
			g.FillRectangle(&grid, RectF(mapx, mapy + row * mapsy, mw, 1));
		g.SetSmoothingMode(SmoothingModeAntiAlias);
	}
	// the bank each part reads from now
	if (gmb)
	{
		static const int seg[] = { 0x0000, 0x6000, 0x8000, 0xc000, 0xf000, 0x10000 };
		REAL bx = mapx + mw + fw * 0.8f;
		for (int i = 0; i < 5; i++)
		{
			REAL y0 = mapy + (seg[i] >> 8) * mapsy, y1 = mapy + (seg[i + 1] >> 8) * mapsy;
			SolidBrush mark(C(headline, 90));
			g.FillRectangle(&mark, RectF(bx - fw * 0.4f, y0 + 2, 2, (std::max)(y1 - y0 - 4, 1.0f)));
			uint rb = gmb->GetRdBank(seg[i]), wb = gmb->GetWrBank(seg[i]);
			Wide(BankName(rb), w, 128);
			REAL ym = (y0 + y1) / 2;
			// the write bank goes under the read bank's name only where the part is tall enough for
			// both lines (a short part, with a big font, would run into the next part's name)
			bool two = rb != wb && y1 - y0 >= fh * 2.2f;
			g.DrawString(w, -1, &tiny, RectF(bx, two ? ym - fh : ym - fh / 2.0f, o.rightw, REAL(fh)), &left, &bon);
			if (two)
			{
				wsprintf(s, "write: %s", BankName(wb));
				Wide(s, w, 128);
				g.DrawString(w, -1, &tiny, RectF(bx, ym, o.rightw, REAL(fh)), &left, &boff);
			}
		}
	}
	// the address under the mouse, or a hint
	REAL ly = mapy + mh + fh * 0.45f + fh;
	if (hover >= 0)
	{
		char rs[32], ws[32];
		Age(now, lastr[hover], rs);
		Age(now, lastw[hover], ws);
		const char* bank = gmb ? BankName(gmb->GetRdBank(hover)) : "";
		wsprintf(s, "%.4X  %s   read %s   written %s", hover, bank, rs, ws);
		Wide(s, w, 128);
		g.DrawString(w, -1, &font, RectF(mapx, ly, cw - mapx, REAL(fh)), &left, &bon);
	}
	else
	{
		Wide("Since the window opened. Right click: clear", w, 128);
		g.DrawString(w, -1, &tiny, RectF(mapx, ly, cw - mapx, REAL(fh)), &left, &boff);
	}
}

void MemHeat::DrawMain(HDC dc, bool)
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
	if (!fonts || fonts->fh != fh)
	{
		delete fonts;
		fonts = new Fonts(fh);
	}
	Layout(cr.right, cr.bottom);
	int key[4] = { int(cr.right), int(cr.bottom), fw, fh };
	if (!layer.bmp || memcmp(key, layerkey, sizeof(key)))
	{
		DrawLayer(cr.right, cr.bottom);
		memcpy(layerkey, key, sizeof(key));
	}
	if (!layer.bmp)
		return;
	DrawFrame(dc, cr.right, cr.bottom);
}

BOOL MemHeat::DlgProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_MOUSEMOVE:
		TrackGuideLeave(hdlg);
		hover = HoverAddr((short) LOWORD(lp), (short) HIWORD(lp));
		break;

	case WM_MOUSELEAVE:
		guidetracking = false;
		hover = -1;
		break;

	case WM_RBUTTONUP:
		Clear();
		return TRUE;
	}
	return WinMonitor::DlgProc(hdlg, msg, wp, lp);
}
