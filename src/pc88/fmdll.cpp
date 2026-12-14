// ---------------------------------------------------------------------------
//	m88-custom: external FM sound DLLs (INI FMGenDll), see fmdll.h.
//	2-clause BSD, see CHANGES-CUSTOM.md.
// ---------------------------------------------------------------------------

#include "headers.h"
#include "fmdll.h"

using namespace PC8801;

FMDLL FMDLL::instance;
bool FMDLL::loaded = false;

// The DLL stays loaded until the program ends: the OPN units release their handles
// when the machine is destroyed, before static objects are.
FMDLL::~FMDLL()
{
	if (loaded && module)
		FreeLibrary((HMODULE) module);
}

bool FMDLL::Load(const char* file)
{
	if (loaded || !file || !*file)
		return false;
	FMDLL& d = instance;
	strncpy_s(d.path, sizeof(d.path), file, _TRUNCATE);
	HMODULE m = LoadLibraryA(file);
	if (!m)
		return false;
	d.module = m;
#define GETPROC(name) *(FARPROC*) &d.name = GetProcAddress(m, "fm_" #name)
	GETPROC(create);
	GETPROC(release);
	GETPROC(reset);
	GETPROC(setrate);
	GETPROC(setreg);
	GETPROC(getpcm);
	GETPROC(setvolfm);
	GETPROC(setvolpsg);
	GETPROC(setvolrhythmtotal);
	GETPROC(setvolrhythm);
	GETPROC(setvoladpcm);
	GETPROC(setchannelmask);
	GETPROC(updatetimer);
	GETPROC(getadpcmbuf);
	GETPROC(setadpcmbuf);
	GETPROC(getcaps);
	GETPROC(getdllver);
#undef GETPROC
	// Without these it isn't one of these DLLs, or is of no use
	if (!d.getdllver || !d.create || !d.getcaps || !d.setreg || !d.getpcm || !d.setrate)
	{
		FreeLibrary(m);
		d.module = 0;
		return false;
	}
	loaded = true;
	return true;
}
