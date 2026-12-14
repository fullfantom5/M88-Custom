// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Sound meter
// ---------------------------------------------------------------------------
//	A meter for every channel of the OPN / OPNA at 44h and of the second chip at A8h (Sound Board II
//	or PC-8801-11) when one is set: FM 1-6 with the note each plays, SSG A-C (note, N for noise,
//	lavender while it's on the envelope, whose level isn't known), ADPCM with its rate and the six
//	rhythm sounds; then BEEP and the add-ons' own sound sources (PcgSound.m88...); and under them a
//	spectrum of what M88 plays (the drive sounds left out), 40 Hz to 16 kHz, 0 to -60 dB.
//
//	The meters come from the chips' state (OPNIF::GetMeter: the carriers' envelope and total level,
//	the SSG's volume registers, where each rhythm sample is playing), the others from the level of
//	each source's output (Sound::GetSources), the spectrum from an FFT of the last 2048 samples of the
//	mix (Sound::GetScope). Nothing in the sound changes: the window only reads. Bars fall back
//	slowly and keep a peak mark, which fades as it falls, so a short sound is still seen.
//
//	It's a monitor window like Overview: it stays open, docks and snaps, and Ctrl+wheel sizes it.
//	The meters flow into as many columns as the width holds (laid out in characters); the spectrum
//	takes the rows left. It draws itself with GDI+ (part of Windows) into the picture WinMonitor
//	keeps: a dark gradient, rounded bars that run from the group's colour (FM periwinkle, SSG and
//	ADPCM teal, rhythm apricot, others orchid) through sand to coral near the top, with a soft glow;
//	the notes on small badges; the spectrum as gradient columns (teal to pink) over a faint grid.
//	All the code is our own, with no outside library (the FFT is the textbook radix-2 one).
//	(Debug -> Windows -> Show OPN Register, cisc's OPNMonitor in soundmon.cpp, is a different window: registers.)

#include "headers.h"
#include "resource.h"
#include "sndmeter.h"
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
	using GdipDraw::Wide;

	const int notew = 5;				// the note column of a meter ("C#4 N")
	const int minbar = 12;				// a column of meters is at least this wide ...
	const int labelw = 6;				// ... after its label

	const double flow = 40, ftop = 16000;	// the spectrum's range (Hz)
	const double floordb = -60;				// its bottom (dB of full scale)

	const double pi = 3.14159265358979323846;

	// the colours: no pure primaries, soft tints on a dark navy
	const COLORREF bgtop = RGB(0x15, 0x17, 0x2c), bgbottom = RGB(0x08, 0x09, 0x15);
	const COLORREF track = RGB(0x1c, 0x20, 0x38), trackline = RGB(0x2a, 0x2e, 0x4c);
	const COLORREF headtext = RGB(0xc9, 0xd1, 0xf0), headline = RGB(0x7a, 0x8c, 0xc8);
	const COLORREF textoff = RGB(0x5c, 0x62, 0x83), texton = RGB(0xe8, 0xea, 0xf6), dotoff = RGB(0x36, 0x3b, 0x58);
	const COLORREF peakcol = RGB(0xee, 0xe8, 0xff);
	const COLORREF sand = RGB(0xf2, 0xc4, 0x6d), coral = RGB(0xf2, 0x77, 0x7a);
	const COLORREF lavender = RGB(0xa9, 0x9c, 0xff);		// SSG on its envelope
	const COLORREF fmcol = RGB(0x7a, 0xa8, 0xff), ssgcol = RGB(0x4f, 0xd6, 0xc0);
	const COLORREF rhythmcol = RGB(0xf4, 0xb3, 0x6b), othercol = RGB(0xd0, 0x9c, 0xff);
	const COLORREF white = RGB(0xff, 0xff, 0xff);
	// the spectrum's columns, bottom to top
	const COLORREF spec0 = RGB(0x3d, 0xd6, 0xb5), spec1 = RGB(0x7a, 0xa8, 0xff), spec2 = RGB(0xb3, 0x8b, 0xff), spec3 = RGB(0xff, 0x8f, 0xb1);

	// The note nearest to f (Hz), "A4", or "" outside what's heard
	void NoteName(double f, char* s)
	{
		*s = 0;
		if (f < 16 || f > 20000)
			return;
		static const char* const names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
		int n = int(floor(69 + 12 * log(f / 440) / log(2.0) + 0.5));
		wsprintf(s, "%s%d", names[n % 12], n / 12 - 1);
	}

	double DMax(double a, double b)		// (misc.h's Max is for int too)
	{
		return a > b ? a : b;
	}

	double Clamp01(double v)			// (misc.h's Limit is for int)
	{
		return v < 0 ? 0 : v > 1 ? 1 : v;
	}

	double Db(double ratio)
	{
		return ratio > 0 ? 20 * log10(ratio) : -200;
	}
}

// the fonts at a character height (Segoe UI, in pixels)
struct SoundMeter::Fonts
{
	int fh;
	FontFamily family;
	Font font, semi, fsmall, tiny;
	Fonts(int h)
	: fh(h), family(L"Segoe UI"),
	  font(&family, h * 0.62f, FontStyleRegular, UnitPixel), semi(&family, h * 0.62f, FontStyleBold, UnitPixel),
	  fsmall(&family, h * 0.62f * 0.85f, FontStyleBold, UnitPixel), tiny(&family, h * 0.62f * 0.8f, FontStyleRegular, UnitPixel)
	{
	}
};

SoundMeter::SoundMeter()
: source(0), ctx(0), data(0), spectop(0), specrows(0), nbands(0), specfmax(ftop), gdiplus(0), fonts(0),
  specx(0), specy(0), specw(0), spech(0), specpitch(4), specgap(1)
{
	layer.bmp = strip.bmp = 0, layer.bits = strip.bits = 0;
	layer.w = layer.h = strip.w = strip.h = 0;
	for (int i = 0; i < maxmeters; i++)
		shown[i] = peak[i] = 0, peakhold[i] = 0;
	for (int i = 0; i < maxbands; i++)
		band[i] = bandpeak[i] = 0, bandhold[i] = 0;
	for (int i = 0; i < Data::fftsize; i++)
		window[i] = 0.5 - 0.5 * cos(2 * pi * i / Data::fftsize);		// Hann
}

SoundMeter::~SoundMeter()
{
	delete data;
	delete fonts;
	Free(layer);
	Free(strip);
	if (gdiplus)
		GdiplusShutdown(gdiplus);
}

bool SoundMeter::Init(Source s, void* c)
{
	source = s, ctx = c;
	data = new Data;
	memset(data, 0, sizeof(*data));
	GdiplusStartupInput in;
	if (GdiplusStartup(&gdiplus, &in, 0) != Ok)
		gdiplus = 0;
	if (!WinMonitor::Init(MAKEINTRESOURCE(IDD_SNDMETER), "MonitorSoundMeter", 64, 30))
		return false;
	SetUpdateTimer(33);
	return true;
}

void SoundMeter::Start()
{
	SetUpdateTimer(33);
}

// ---------------------------------------------------------------------------
//	The layout (in characters): labels, notes, headings, and where the bars go
//
void SoundMeter::AddText(int x, int y, int w, const char* s, TextKind kind, COLORREF accent, int dx)
{
	Text t;
	t.x = x, t.y = y, t.w = w, t.dx = dx, t.kind = kind, t.accent = accent;
	lstrcpyn(t.s, s, sizeof(t.s));
	texts.push_back(t);
}

void SoundMeter::Section(const char* title, int* row)
{
	AddText(0, *row, Cols(), title, heading);
	(*row)++;
}

// n meters, column by column (as many columns as the width holds); slot is the first one's place
// in shown[] / peak[], the same each frame
void SoundMeter::Flow(const char* const* labels, const double* levels, const char* const* notes, const bool* dims,
					  int n, int lw, int* row, int slot, COLORREF accent)
{
	int width = Cols();
	int ncol = Max(1, width / (1 + lw + minbar + 1 + notew));
	ncol = Min(ncol, n);
	int cellw = width / ncol;
	int rows = (n + ncol - 1) / ncol;
	// the columns spread over the window in whole pixels: the first at the left margin, the last note
	// badge (a character before the last cell's end) ending at the right one. They used to be centred,
	// whole characters wide, which put the first column a pixel or two further in or out with each
	// change of width: its labels wobbled while a pane splitter was dragged
	int iw, ih, fw = Max(1, GetFontWidth());
	Inner(&iw, &ih);
	int span = Max(ncol * cellw * fw, iw + fw / 2);	// (from the first cell's start to the last one's end)
	for (int i = 0; i < n; i++)
	{
		int c = i / rows;
		int x = c * cellw, y = *row + i % rows;
		int dx = Max(0, MulDiv(c, span, ncol) - c * cellw * fw);
		int s = slot + i;
		// the bar falls back slowly; the peak mark holds, then falls
		double lv = Clamp01(levels[i]);
		shown[s] = DMax(lv, shown[s] - 0.05);
		if (shown[s] >= peak[s])
			peak[s] = shown[s], peakhold[s] = 20;
		else if (peakhold[s] > 0)
			peakhold[s]--;
		else
			peak[s] = DMax(0, peak[s] - 0.02);

		char l[32];
		lstrcpyn(l, labels[i], Min(lw, int(sizeof(l)) - 1) + 1);
		AddText(x + 1, y, lw, l, lv > 0 ? labelon : label, accent, dx);
		if (notes && notes[i][0])
			AddText(x + cellw - notew - 1, y, notew, notes[i], note, accent, dx);
		Meter m;
		m.x = x + 1 + lw, m.y = y, m.w = cellw - 1 - lw - notew - 2;
		m.level = shown[s], m.peak = peak[s], m.holding = peakhold[s] > 0;
		m.dim = dims && dims[i];
		m.accent = accent;
		m.dx = dx;
		if (m.w > 0)
			meters.push_back(m);
	}
	*row += rows;
}

void SoundMeter::UpdateText()
{
	if (!source)
		return;
	source(ctx, data);
	const Data& d = *data;

	ClearText();
	meters.clear();
	texts.clear();

	int row = 0;
	for (int c = 0; c < 2; c++)
	{
		const Data::Chip& chip = d.chip[c];
		if (!chip.present)
			continue;
		const OPNIF::Meter& m = chip.m;
		Section(chip.name, &row);
		int slot = c * 20;

		// FM
		const char* labels[8];
		double levels[8];
		char notes[8][16];
		const char* np[8];
		bool dims[8];
		int nfm = m.opna ? 6 : 3;
		static const char* const fmnames[6] = { "FM1", "FM2", "FM3", "FM4", "FM5", "FM6" };
		for (int i = 0; i < nfm; i++)
		{
			const OPNIF::Meter::FM& f = m.fm[i];
			labels[i] = fmnames[i];
			levels[i] = f.on ? FromDb(-f.att * 0.09375) : 0;
			notes[i][0] = 0;
			if (levels[i] > 0 && f.fnum)
				NoteName(f.fnum * (7987200.0 / 144) / pow(2.0, 21.0 - f.block), notes[i]);
			np[i] = notes[i];
		}
		Flow(labels, levels, np, 0, nfm, labelw, &row, slot, fmcol);

		// SSG, and ADPCM with them
		static const char* const ssgnames[3] = { "SSG A", "SSG B", "SSG C" };
		int n = 0;
		for (int i = 0; i < 3; i++, n++)
		{
			const OPNIF::Meter::SSG& s = m.ssg[i];
			labels[n] = ssgnames[i];
			bool sounds = (s.tone || s.noise) && (s.env || s.vol > 0);
			levels[n] = !sounds ? 0 : s.env ? 1 : FromDb(-(15 - int(s.vol)) * 3.0);
			dims[n] = sounds && s.env;
			notes[n][0] = 0;
			if (sounds && s.tone)
				NoteName(124800.0 / Max(1u, s.period), notes[n]);
			if (sounds && s.noise)
				lstrcat(notes[n], notes[n][0] ? " N" : "noise");
			np[n] = notes[n];
		}
		if (m.opna)
		{
			labels[n] = "ADPCM";
			levels[n] = m.adpcm ? FromDb(Db(m.adpcmlevel / 255.0)) : 0;
			dims[n] = false;
			notes[n][0] = 0;
			if (m.adpcm)
			{
				int hz = int(m.deltan * 55466.67 / 65536);
				if (hz >= 10000)
					wsprintf(notes[n], "%dk", (hz + 500) / 1000);
				else
					wsprintf(notes[n], "%d.%dk", hz / 1000, hz / 100 % 10);
			}
			np[n] = notes[n];
			n++;
		}
		Flow(labels, levels, np, dims, n, labelw, &row, slot + 6, ssgcol);

		// rhythm
		if (m.opna)
		{
			static const char* const rnames[6] = { "BD", "SD", "TOP", "HH", "TOM", "RIM" };
			for (int i = 0; i < 6; i++)
			{
				const OPNIF::Meter::Rhythm& r = m.rhythm[i];
				labels[i] = rnames[i];
				levels[i] = r.on && r.amp > 0 ? FromDb(Db(r.amp / 32768.0) - r.att * 0.75) : 0;
			}
			Flow(labels, levels, 0, 0, 6, labelw, &row, slot + 10, rhythmcol);
		}
	}

	// BEEP and the add-ons
	if (d.nother)
	{
		Section("Other", &row);
		const char* labels[8];
		double levels[8];
		int lw = labelw;
		int n = Min(d.nother, 8);
		for (int i = 0; i < n; i++)
		{
			labels[i] = d.other[i].name;
			levels[i] = d.other[i].peak >= 8 ? FromDb(Db(d.other[i].peak / 32768.0)) : 0;
			lw = Max(lw, lstrlen(labels[i]) + 1);
		}
		Flow(labels, levels, 0, 0, n, Min(lw, 16), &row, 40, othercol);
	}

	// the spectrum in the rows left (with one for its scale)
	int rows = Rows() - row - 1;
	if (rows >= 3)
	{
		Section("Spectrum", &row);
		Spectrum(row, rows);
	}
	else
		specrows = 0;
}

// ---------------------------------------------------------------------------
//	The spectrum
//
// re / im, in place (radix 2, decimation in time)
void SoundMeter::FFT()
{
	const int n = Data::fftsize;
	for (int i = 1, j = 0; i < n; i++)
	{
		int bit = n >> 1;
		for (; j & bit; bit >>= 1)
			j ^= bit;
		j ^= bit;
		if (i < j)
		{
			double t = re[i]; re[i] = re[j]; re[j] = t;
			t = im[i]; im[i] = im[j]; im[j] = t;
		}
	}
	for (int len = 2; len <= n; len <<= 1)
	{
		double a = -2 * pi / len;
		double wr = cos(a), wi = sin(a);
		for (int i = 0; i < n; i += len)
		{
			double cr = 1, ci = 0;
			for (int k = 0; k < len / 2; k++)
			{
				int p = i + k, q = p + len / 2;
				double tr = re[q] * cr - im[q] * ci;
				double ti = re[q] * ci + im[q] * cr;
				re[q] = re[p] - tr, im[q] = im[p] - ti;
				re[p] += tr, im[p] += ti;
				double t = cr * wr - ci * wi;
				ci = cr * wi + ci * wr, cr = t;
			}
		}
	}
}

// The margin round it all: half a character height, at least 6 pixels
int SoundMeter::Pad()
{
	return Max(6, GetFontHeightPx() / 2);
}

void SoundMeter::Inner(int* w, int* h)
{
	RECT cr = { 0, 0, 0, 0 };
	if (GetHWnd())
		GetClientRect(GetHWnd(), &cr);
	*w = Max(0, int(cr.right) - Pad() * 2), *h = Max(0, int(cr.bottom) - Pad() * 2);
}

// whole characters only, so nothing is cut off at the right or the bottom
int SoundMeter::Cols()
{
	int w, h;
	Inner(&w, &h);
	return w / Max(1, GetFontWidth());
}

int SoundMeter::Rows()
{
	int w, h;
	Inner(&w, &h);
	return h / Max(1, GetFontHeightPx());
}

// The spectrum's panel and columns in whole pixels: every column the same width (about 3/4 of a
// character) with the same gap, as many as fit, the few pixels left over shared at both ends. (With
// a fractional width each column would round differently and the gaps would look uneven, changing
// as the window is resized.) It sets nbands, for the FFT's bands, too
void SoundMeter::SpecArea()
{
	int iw, ih;
	Inner(&iw, &ih);
	int fw = Max(1, GetFontWidth()), fh = Max(1, GetFontHeightPx());
	// the panel ends a scale line above the window's bottom (its rows are counted rounded up, so the last
	// one may be partly outside the window: the scale would be cut off there)
	int top = spectop * fh, bottom = Min((spectop + specrows) * fh, ih - fh);
	specpanel[0] = fw / 2, specpanel[1] = top + fh * 15 / 100;
	specpanel[2] = Max(0, iw - fw), specpanel[3] = Max(0, bottom - specpanel[1]);
	int inset = Max(4, fh * 35 / 100);
	int w = Max(0, specpanel[2] - inset * 2);
	specy = specpanel[1] + inset, spech = Max(0, specpanel[3] - inset * 2);
	specpitch = Max(4, (fw * 3 + 2) / 4);
	specgap = Max(1, specpitch / 4);
	nbands = Min(int(maxbands), Max(1, w / specpitch));
	specw = nbands * specpitch - specgap;			// from the first column's left to the last one's right
	specx = specpanel[0] + inset + Max(0, w - specw) / 2;
}

void SoundMeter::Spectrum(int top, int rows)
{
	const Data& d = *data;
	const int n = Data::fftsize;
	spectop = top, specrows = rows;
	// a column every 3/4 character or so (at least 5 pixels)
	SpecArea();
	double fmax = d.rate && d.rate * 0.45 < ftop ? d.rate * 0.45 : ftop;
	specfmax = fmax;

	double level[maxbands];
	for (int b = 0; b < nbands; b++)
		level[b] = 0;
	if (d.rate > 0)
	{
		for (int i = 0; i < n; i++)
			re[i] = d.scope[i] / 32768.0 * window[i], im[i] = 0;
		FFT();
		double df = double(d.rate) / n;
		for (int b = 0; b < nbands; b++)
		{
			// the band's edges, spaced evenly in pitch; its level is its loudest bin
			double lo = flow * pow(fmax / flow, double(b) / nbands);
			double hi = flow * pow(fmax / flow, double(b + 1) / nbands);
			int k0 = int(ceil(lo / df)), k1 = int(floor(hi / df));
			if (k1 < k0)
				k0 = k1 = int(sqrt(lo * hi) / df + 0.5);
			double mag = 0;
			for (int k = Max(k0, 1); k <= k1 && k < n / 2; k++)
				mag = DMax(mag, re[k] * re[k] + im[k] * im[k]);
			// a full-scale sine reads 0 dB: the Hann window halves it, and half is in the mirrored bin
			double amp = sqrt(mag) * 4 / n;
			level[b] = Clamp01((Db(amp) - floordb) / -floordb);
		}
	}
	for (int b = 0; b < nbands; b++)
	{
		band[b] = DMax(level[b], band[b] - 0.04);
		if (band[b] >= bandpeak[b])
			bandpeak[b] = band[b], bandhold[b] = 15;
		else if (bandhold[b] > 0)
			bandhold[b]--;
		else
			bandpeak[b] = DMax(0, bandpeak[b] - 0.015);
	}
}

// ---------------------------------------------------------------------------
//	Drawn every frame into the picture WinMonitor keeps, so it never flickers. What stays the same
//	(the layer) and the spectrum's bars (from the strip) are copied in; what moves is drawn over them
//
bool SoundMeter::Make(Bitmap32& b, int w, int h)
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

void SoundMeter::Free(Bitmap32& b)
{
	if (b.bmp)
		DeleteObject(b.bmp);
	b.bmp = 0, b.bits = 0, b.w = b.h = 0;
}

// everything the layer and the strip depend on: when any of it changes they're drawn again
std::vector<int> SoundMeter::LayerKey(int w, int h)
{
	std::vector<int> k;
	k.push_back(w), k.push_back(h), k.push_back(GetFontWidth()), k.push_back(GetFontHeightPx()), k.push_back(Pad());
	for (size_t i = 0; i < texts.size(); i++)
	{
		const Text& t = texts[i];
		if (t.kind != heading)
			continue;
		k.push_back(t.x), k.push_back(t.y), k.push_back(t.w), k.push_back(t.dx);
		for (const char* c = t.s; *c; c++)
			k.push_back(*c);
		k.push_back(0);
	}
	for (size_t i = 0; i < meters.size(); i++)
	{
		const Meter& m = meters[i];
		k.push_back(m.x), k.push_back(m.y), k.push_back(m.w), k.push_back(m.dx);
	}
	bool spectrum = specrows > 0 && nbands > 0;
	k.push_back(spectrum);
	if (spectrum)
	{
		for (int i = 0; i < 4; i++)
			k.push_back(specpanel[i]);
		k.push_back(specx), k.push_back(specy), k.push_back(specw), k.push_back(spech);
		k.push_back(specpitch), k.push_back(specgap), k.push_back(nbands), k.push_back(int(specfmax));
	}
	return k;
}

// The layer: the background darker towards the bottom, the headings centred with lines fading out
// each side, the meters' rounded tracks, and the spectrum's panel, grid and scale with every column's
// dim ghost of the gradient (a bar is opaque, so it covers its column's ghost where it reaches).
// The strip: one bright column, teal at the bottom to pink at the top
void SoundMeter::DrawLayer(int cwi, int chi)
{
	Free(strip);
	if (!Make(layer, cwi, chi))
		return;
	int fw = GetFontWidth(), fh = GetFontHeightPx();
	HDC mem = CreateCompatibleDC(0);
	HGDIOBJ oldbmp = SelectObject(mem, layer.bmp);
	{
		REAL cw = REAL(cwi), ch = REAL(chi);
		Graphics g(mem);
		g.SetSmoothingMode(SmoothingModeAntiAlias);
		g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
		g.SetPixelOffsetMode(PixelOffsetModeHalf);
		{
			LinearGradientBrush bg(PointF(0, -1), PointF(0, (std::max)(ch, 1.0f) + 1), C(bgtop), C(bgbottom));
			g.FillRectangle(&bg, RectF(0, 0, cw, ch));
		}
		int pad = Pad();
		g.TranslateTransform(REAL(pad), REAL(pad));
		cw = (std::max)(cw - pad * 2, 0.0f), ch = (std::max)(ch - pad * 2, 0.0f);
		Font& semi = fonts->semi;
		Font& tiny = fonts->tiny;
		StringFormat center;
		center.SetAlignment(StringAlignmentCenter);
		center.SetLineAlignment(StringAlignmentCenter);
		center.SetFormatFlags(StringFormatFlagsNoWrap);
		WCHAR w[64];

		for (size_t i = 0; i < texts.size(); i++)
		{
			const Text& t = texts[i];
			if (t.kind != heading)
				continue;
			Wide(t.s, w, 64);
			REAL y = REAL(t.y * fh);
			RectF tb;
			g.MeasureString(w, -1, &semi, PointF(0, 0), &tb);
			REAL tx = (cw - tb.Width) / 2, ly = y + fh * 0.55f;
			SolidBrush b(C(headtext));
			g.DrawString(w, -1, &semi, RectF(0, y, cw, REAL(fh)), &center, &b);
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

		for (size_t i = 0; i < meters.size(); i++)
		{
			const Meter& m = meters[i];
			REAL x0 = REAL(m.x * fw + m.dx), w0 = REAL(m.w * fw), h = fh * 0.42f;
			REAL y0 = m.y * fh + (fh - h) / 2;
			RectF tr(x0, y0, w0, h);
			SolidBrush tb(C(track));
			FillRound(g, tr, h / 2, tb);
			DrawRound(g, tr, h / 2, C(trackline));
		}

		if (specrows > 0 && nbands > 0)
		{
			REAL bottom = REAL(specpanel[1] + specpanel[3]);		// the scale goes under the panel
			RectF panel = RectF(REAL(specpanel[0]), REAL(specpanel[1]), REAL(specpanel[2]), REAL(specpanel[3]));
			SolidBrush pbk(C(RGB(0x0c, 0x0e, 0x1f), 220));
			FillRound(g, panel, fh * 0.5f, pbk);
			DrawRound(g, panel, fh * 0.5f, C(trackline));
			// (whole pixels from here: no smoothing, so the columns and lines are crisp)
			g.SetSmoothingMode(SmoothingModeNone);
			g.SetPixelOffsetMode(PixelOffsetModeNone);

			// the grid: every 12 dB, and the frequencies the scale names
			static const struct { double f; const WCHAR* s; } marks[] =
			{
				{ 50, L"50" }, { 100, L"100" }, { 200, L"200" }, { 500, L"500" },
				{ 1000, L"1k" }, { 2000, L"2k" }, { 5000, L"5k" }, { 10000, L"10k" },
			};
			SolidBrush grid(C(headline, 26));
			for (int db = 12; db < -floordb; db += 12)
				g.FillRectangle(&grid, specx, specy + int(spech * db / -floordb + 0.5), specw, 1);
			SolidBrush scalebr(C(textoff));
			REAL end = -1e9f;
			for (int i = 0; i < int(sizeof(marks) / sizeof(marks[0])); i++)
			{
				if (marks[i].f > specfmax)
					break;
				int mx = specx + int(specw * log(marks[i].f / flow) / log(specfmax / flow) + 0.5);
				g.FillRectangle(&grid, mx, specy, 1, spech);
				RectF tb;
				g.MeasureString(marks[i].s, -1, &tiny, PointF(0, 0), &tb);
				if (mx - tb.Width / 2 <= end || mx + tb.Width / 2 > cw)
					continue;
				g.DrawString(marks[i].s, -1, &tiny, RectF(mx - tb.Width, bottom, tb.Width * 2, REAL(fh)), &center, &scalebr);
				end = mx + tb.Width / 2 + fw * 0.5f;
			}

			int bw = specpitch - specgap;
			GraphicsPath ghosts;
			for (int b = 0; b < nbands; b++)
				ghosts.AddRectangle(Rect(specx + b * specpitch, specy, bw, spech));
			Color gs[4] = { C(spec0, 20), C(spec1, 20), C(spec2, 20), C(spec3, 20) };
			REAL ps[4] = { 0, 0.4f, 0.75f, 1 };
			LinearGradientBrush gb(PointF(0, REAL(specy + spech + 1)), PointF(0, REAL(specy - 1)), C(spec0), C(spec3));
			gb.SetInterpolationColors(gs, ps, 4);
			g.FillPath(&gb, &ghosts);
		}
	}
	SelectObject(mem, oldbmp);

	if (specrows > 0 && nbands > 0 && Make(strip, specpitch - specgap, spech))
	{
		SelectObject(mem, strip.bmp);
		{
			Graphics g(mem);
			g.SetSmoothingMode(SmoothingModeNone);
			g.SetPixelOffsetMode(PixelOffsetModeNone);
			g.TranslateTransform(0, REAL(-specy));		// (the gradient where the columns are)
			GraphicsPath bar;
			bar.AddRectangle(Rect(0, specy, strip.w, spech));
			Color cs[4] = { C(spec0), C(spec1), C(spec2), C(spec3) };
			REAL ps[4] = { 0, 0.4f, 0.75f, 1 };
			LinearGradientBrush lb(PointF(0, REAL(specy + spech + 1)), PointF(0, REAL(specy - 1)), C(spec0), C(spec3));
			lb.SetInterpolationColors(cs, ps, 4);
			g.FillPath(&lb, &bar);
		}
		SelectObject(mem, oldbmp);
	}
	DeleteDC(mem);
}

// A frame: the layer, each band's bar (the strip's lower part, as tall as the band), then the labels,
// the notes on their badges, the meters' levels and peak marks, and the spectrum's peak caps
void SoundMeter::DrawFrame(HDC dc, int cwi, int chi)
{
	int fw = GetFontWidth(), fh = GetFontHeightPx();
	int pad = Pad();
	HDC mem = CreateCompatibleDC(dc);
	HGDIOBJ oldbmp = SelectObject(mem, layer.bmp);
	BitBlt(dc, 0, 0, cwi, chi, mem, 0, 0, SRCCOPY);
	bool spectrum = specrows > 0 && nbands > 0 && strip.bmp;
	if (spectrum)
	{
		SelectObject(mem, strip.bmp);
		for (int b = 0; b < nbands; b++)
		{
			int hgt = Min(spech, int(band[b] * spech + 0.5));
			if (hgt > 0)
				BitBlt(dc, pad + specx + b * specpitch, pad + specy + spech - hgt, strip.w, hgt, mem, 0, spech - hgt, SRCCOPY);
		}
	}
	SelectObject(mem, oldbmp);
	DeleteDC(mem);

	Graphics g(dc);
	g.SetSmoothingMode(SmoothingModeAntiAlias);
	g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
	g.SetPixelOffsetMode(PixelOffsetModeHalf);
	g.TranslateTransform(REAL(pad), REAL(pad));

	Font& font = fonts->font;
	Font& semi = fonts->semi;
	Font& fsmall = fonts->fsmall;
	StringFormat left, center;
	left.SetLineAlignment(StringAlignmentCenter);
	left.SetFormatFlags(StringFormatFlagsNoWrap);
	center.SetAlignment(StringAlignmentCenter);
	center.SetLineAlignment(StringAlignmentCenter);
	center.SetFormatFlags(StringFormatFlagsNoWrap);
	WCHAR w[64];

	// the labels with a dot (lit, and with a glow, while the channel sounds), the notes on badges
	for (size_t i = 0; i < texts.size(); i++)
	{
		const Text& t = texts[i];
		REAL x = REAL(t.x * fw + t.dx), y = REAL(t.y * fh);
		switch (t.kind)
		{
		case label:
		case labelon:
			{
				Wide(t.s, w, 64);
				bool on = t.kind == labelon;
				REAL r = fh * 0.13f, dx = x - fw * 0.35f, dy = y + fh * 0.5f;
				if (on)
				{
					SolidBrush glow(C(t.accent, 60));
					g.FillEllipse(&glow, dx - r * 2, dy - r * 2, r * 4, r * 4);
				}
				SolidBrush dot(C(on ? Mix(t.accent, white, 70) : dotoff));
				g.FillEllipse(&dot, dx - r, dy - r, r * 2, r * 2);
				SolidBrush b(C(on ? texton : textoff));
				g.DrawString(w, -1, on ? &semi : &font, RectF(x + fw * 0.2f, y, REAL(t.w * fw + fw), REAL(fh)), &left, &b);
			}
			break;
		case note:
			{
				Wide(t.s, w, 64);
				RectF r(x, y + fh * 0.14f, REAL(t.w * fw), fh * 0.72f);
				SolidBrush fill(C(t.accent, 34));
				FillRound(g, r, r.Height / 2, fill);
				DrawRound(g, r, r.Height / 2, C(t.accent, 80));
				SolidBrush b(C(Mix(t.accent, white, 150)));
				g.DrawString(w, -1, &fsmall, r, &center, &b);
			}
			break;
		default:
			break;
		}
	}

	// the meters' levels: a gradient from the group's colour through sand to coral, with a glow and a
	// little gloss, and the peak mark (bright while it holds, fading as it falls)
	for (size_t i = 0; i < meters.size(); i++)
	{
		const Meter& m = meters[i];
		REAL x0 = REAL(m.x * fw + m.dx), w0 = REAL(m.w * fw), h = fh * 0.42f;
		REAL y0 = m.y * fh + (fh - h) / 2;
		REAL lw = REAL(m.level * w0);
		if (m.level > 0.004)
		{
			lw = (std::max)(lw, h);
			RectF lr(x0, y0, lw, h);
			COLORREF a = m.dim ? lavender : m.accent;
			SolidBrush glow(C(a, 30));
			FillRound(g, RectF(lr.X - h * 0.3f, lr.Y - h * 0.3f, lr.Width + h * 0.6f, lr.Height + h * 0.6f), h, glow);
			LinearGradientBrush lb(PointF(x0 - 1, 0), PointF(x0 + w0 + 1, 0), C(a), C(coral));
			if (m.dim)
			{
				Color cs[2] = { C(Mix(a, track, 120)), C(a) };
				REAL ps[2] = { 0, 1 };
				lb.SetInterpolationColors(cs, ps, 2);
			}
			else
			{
				Color cs[4] = { C(Mix(a, track, 110)), C(a), C(sand), C(coral) };
				REAL ps[4] = { 0, 0.55f, 0.82f, 1 };
				lb.SetInterpolationColors(cs, ps, 4);
			}
			FillRound(g, lr, h / 2, lb);
			SolidBrush gloss(C(white, 34));
			FillRound(g, RectF(lr.X + h * 0.25f, lr.Y + h * 0.12f, (std::max)(lr.Width - h * 0.5f, 0.0f), h * 0.32f), h * 0.16f, gloss);
		}
		if (m.peak > 0.01)
		{
			REAL pxm = x0 + REAL(m.peak * w0);
			pxm = (std::min)((std::max)(pxm, x0 + 2), x0 + w0 - 2);
			SolidBrush pb(C(peakcol, m.holding ? 235 : 110));
			FillRound(g, RectF(pxm - 1.5f, y0 - h * 0.18f, 3, h * 1.36f), 1.5f, pb);
		}
	}

	// the spectrum's peak caps
	if (spectrum)
	{
		g.SetSmoothingMode(SmoothingModeNone);
		g.SetPixelOffsetMode(PixelOffsetModeNone);
		int bw = specpitch - specgap;
		for (int b = 0; b < nbands; b++)
		{
			if (bandpeak[b] <= 0.08)		// (not the noise floor's)
				continue;
			int y = specy + spech - int(bandpeak[b] * spech + 0.5);
			SolidBrush cap(C(peakcol, bandhold[b] > 0 ? 220 : 100));
			g.FillRectangle(&cap, specx + b * specpitch, Max(specy, y - 2), bw, 2);
		}
	}
}

void SoundMeter::DrawMain(HDC dc, bool)
{
	HWND hwnd = GetHWnd();
	RECT cr;
	int fw = GetFontWidth(), fh = GetFontHeightPx();
	if (!gdiplus || !hwnd || !GetClientRect(hwnd, &cr) || fw <= 0 || fh <= 0)
	{
		WinMonitor::DrawMain(dc, true);
		return;
	}
	UpdateText();				// (WinMonitor::DrawMain would call it: the levels, layout and spectrum for this frame)
	if (!fonts || fonts->fh != fh)
	{
		delete fonts;
		fonts = new Fonts(fh);
	}
	std::vector<int> key = LayerKey(cr.right, cr.bottom);
	if (!layer.bmp || key != layerkey)
	{
		DrawLayer(cr.right, cr.bottom);
		layerkey = key;
	}
	if (!layer.bmp)
		return;
	DrawFrame(dc, cr.right, cr.bottom);
}
