// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Sound meter, meters for every channel of the PC-8801's sound chips and
//	a spectrum of what M88 plays
// ---------------------------------------------------------------------------

#pragma once

#include "winmon.h"
#include "pc88/opnif.h"
#include <vector>

namespace PC8801
{

class SoundMeter : public WinMonitor
{
public:
	// What WinUI tells the window, each time it's drawn (WinUI::SoundMeterSource)
	struct Data
	{
		struct Chip { bool present; char name[40]; OPNIF::Meter m; };
		Chip chip[2];				// the OPN(A) at 44h, the second one at A8h
		struct Other { char name[40]; int peak; };	// BEEP and the add-ons' own sources (peak 0-32767)
		Other other[8];
		int nother;
		enum { fftsize = 2048 };
		int16 scope[fftsize];		// the latest samples of the mix, mono
		int rate;					// their rate (0: none)
	};
	typedef void (*Source)(void* ctx, Data* d);

	SoundMeter();
	~SoundMeter();

	bool Init(Source src, void* ctx);

private:
	void UpdateText();
	void Start();
	void DrawMain(HDC, bool);

	// a meter: where its bar is (in characters), how full (0-1), and its own falling bar and peak
	struct Meter
	{
		int x, y, w;
		int dx;					// pixels more to the right (its column's place in whole pixels, Flow)
		double level;
		bool dim;					// SSG on its envelope: the level isn't known
		double peak;				// its peak mark (0: none)
		bool holding;				// the peak mark still holds (it fades as it falls)
		COLORREF accent;			// its group's colour
	};
	// the text, drawn over the background in DrawMain (x, y in characters)
	enum TextKind { heading, label, labelon, note, scale };
	struct Text { int x, y, w, dx; char s[40]; TextKind kind; COLORREF accent; };
	void AddText(int x, int y, int w, const char* s, TextKind kind, COLORREF accent = 0, int dx = 0);
	enum { maxmeters = 64, maxbands = 256 };
	void Section(const char* title, int* row);
	void Flow(const char* const* labels, const double* levels, const char* const* notes, const bool* dims, int n,
			  int labelw, int* row, int slot, COLORREF accent);
	void Spectrum(int top, int rows);
	void FFT();
	static double FromDb(double db) { return db >= 0 ? 1 : db <= -48 ? 0 : 1 + db / 48; }

	Source source;
	void* ctx;
	Data* data;
	std::vector<Meter> meters;		// this frame's meters, drawn over the text
	std::vector<Text> texts;		// this frame's text
	double shown[maxmeters], peak[maxmeters];	// per meter slot: the bar as drawn (falling) and its peak mark
	int peakhold[maxmeters];

	// the spectrum: its place, and the bands as drawn
	int spectop, specrows, nbands;
	double specfmax;				// its top (Hz)
	// where its columns go, in whole pixels so every column and gap is the same width (SpecArea)
	int specx, specy, specw, spech, specpitch, specgap, specpanel[4];
	void SpecArea();
	// a margin all round (pixels), and the area inside it: in pixels, and in whole characters
	int Pad();
	void Inner(int* w, int* h);
	int Cols();
	int Rows();
	double band[maxbands], bandpeak[maxbands];
	int bandhold[maxbands];
	double re[Data::fftsize], im[Data::fftsize], window[Data::fftsize];
	ULONG_PTR gdiplus;				// GDI+ (part of Windows), for the smooth bars
	struct Fonts;
	Fonts* fonts;					// its fonts, kept while the size stays

	// What stays the same from frame to frame is drawn once and copied: the background, headings,
	// meter tracks and the spectrum's panel, grid, scale and dim columns (the layer), and one bright
	// spectrum column (the strip), whose lower part is each band's bar. Both are drawn again when the
	// layout changes (layerkey: the sizes and places they were drawn for)
	struct Bitmap32 { HBITMAP bmp; void* bits; int w, h; };
	Bitmap32 layer, strip;
	std::vector<int> layerkey;
	std::vector<int> LayerKey(int w, int h);
	void DrawLayer(int w, int h);
	void DrawFrame(HDC dc, int w, int h);
	static bool Make(Bitmap32& b, int w, int h);
	static void Free(Bitmap32& b);
};

}
