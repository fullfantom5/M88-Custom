// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Memory & CPU, a heat map of the main CPU's 64 KB address space and how much
//	of its RAM has been written
// ---------------------------------------------------------------------------

#pragma once

#include "winmon.h"
#include "if/ifcommon.h"

class WinCore;

namespace PC8801
{

class MemHeat : public WinMonitor
{
public:
	MemHeat();
	~MemHeat();

	bool Init(WinCore* core);

private:
	void Start();
	void Stop();
	void UpdateText();
	void DrawMain(HDC, bool);
	BOOL DlgProc(HWND, UINT, WPARAM, LPARAM);

	// the hooks on every read and write of the main CPU (IMemoryManager), while the window is open
	static uint MEMCALL Rd(void* p, uint a);
	static void MEMCALL Wr(void* p, uint a, uint d);

	void Clear();
	int Pad();
	int HoverAddr(int x, int y);

	WinCore* core;
	IMemoryManager* mm;
	IGetMemoryBank* gmb;
	int mid;

	volatile uint32 now;				// ms (GetTickCount, never 0), set at each redraw; the hooks stamp it
	uint32 lastr[0x10000];				// when each address was last read (0: not since the window opened)
	uint32 lastw[0x10000];				// ... and written
	enum { fread = 1, fwrite = 2, fram = 4 };
	uint8 flags[0x10000];				// read / written / written into main RAM, since opened or cleared
	uint8 gvw[3][0x4000];				// each graphics plane's bytes written

	// what UpdateText counted for this frame
	int nram, ngv, recentr, recentw;

	// CPU busy (an estimate): the accesses are cut into slices of 1024; a slice that touches only a
	// few distinct addresses is a wait loop (polling a port or a flag, a delay), any other is work
	void Slice(uint a);
	void ResetBusy();
	enum { slicelen = 1024, idlemax = 48 };
	uint32 stamp[0x10000];				// the slice that last touched each address
	uint32 sliceid;
	int sliceacc, slicedistinct;
	volatile uint32 busyacc, idleacc;	// accesses in busy / idle slices (the hooks count, the UI takes deltas)
	uint32 prevbusy, previdle;
	// the history: one sample every 100 ms, the last 15 seconds
	enum { histlen = 150, histms = 100 };
	float hist[histlen];
	int histpos, histn;
	uint32 histbusy, histidle, histtime;
	float busy;							// the bar: busy share of the last ~0.5 s (-1: the CPU didn't run)
	uint32 recentbusy[16], recentidle[16];	// the last frames' deltas, for the bar
	int recentpos;

	// the map as drawn: where, and how big a byte is (for the mouse)
	float mapx, mapy, mapscale, mapsy;	// (mapscale across, mapsy down: a byte's cell needn't be square)
	int hover;							// the address under the mouse (-1: none)

	ULONG_PTR gdiplus;
	uint32 heat[0x10000];				// the map, 0x00RRGGBB a byte (UpdateText)
	struct Fonts;
	Fonts* fonts;

	// the drawing: a cached layer of what only changes with the size and font, the rest each frame
	struct Bitmap32 { HBITMAP bmp; void* bits; int w, h; };
	struct Geo
	{
		float cw, ch, labw, figw, barx, barw, bary, gy, gh, leftw, rightw, mw, mh;
		bool map;					// (false: too small to show the map)
	};
	Bitmap32 layer;
	int layerkey[4];
	Geo geo;
	static bool Make(Bitmap32& b, int w, int h);
	static void Free(Bitmap32& b);
	void Layout(int w, int h);
	void DrawLayer(int w, int h);
	void DrawMap(HDC dc);
	void DrawFrame(HDC dc, int w, int h);
};

}
