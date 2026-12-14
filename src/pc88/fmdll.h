// ---------------------------------------------------------------------------
//	m88-custom: external FM sound DLLs with the fm_* functions (INI FMGenDll), such as the ones made for M88 kai.
//	2-clause BSD, see CHANGES-CUSTOM.md.
//
//	The DLL emulates some parts of the OPNA, as its fm_getcaps reports; the built-in
//	fmgen still runs every register write and keeps the timers and status, and plays
//	the parts the DLL doesn't. All functions are cdecl and take the handle first.
// ---------------------------------------------------------------------------

#pragma once

#include "types.h"

namespace PC8801
{

class FMDLL
{
public:
	enum Caps
	{
		cap_fm		= 0x003f,		// FM channels 1-6 (bit per channel)
		cap_fm123	= 0x0007,
		cap_fm456	= 0x0038,
		cap_psg		= 0x0700,
		cap_rhythm	= 0x1000,
		cap_adpcm	= 0x4000,
	};

	typedef void* Handle;
	int   (*create)(Handle* h, uint clock, uint rate);
	void  (*release)(Handle h);
	void  (*reset)(Handle h);
	void  (*setrate)(Handle h, uint clock, uint rate);
	void  (*setreg)(Handle h, uint addr, uint data);
	void  (*getpcm)(Handle h, int32* dest, int nsamples);	// adds to dest (stereo int32)
	void  (*setvolfm)(Handle h, int db);
	void  (*setvolpsg)(Handle h, int db);
	void  (*setvolrhythmtotal)(Handle h, int db);
	void  (*setvolrhythm)(Handle h, int index, int db);
	void  (*setvoladpcm)(Handle h, int db);
	void  (*setchannelmask)(Handle h, uint mask);
	void  (*updatetimer)(Handle h, int us);
	uint8* (*getadpcmbuf)(Handle h);
	void  (*setadpcmbuf)(Handle h, const uint8* buf, int size);
	uint  (*getcaps)(Handle h);
	uint  (*getdllver)();

	static FMDLL* Get() { return loaded ? &instance : 0; }	// 0 if none is loaded
	static bool Load(const char* path);
	const char* GetPath() { return path; }

private:
	FMDLL() {}
	~FMDLL();
	static FMDLL instance;
	static bool loaded;
	void* module;
	char path[260];
};

}
