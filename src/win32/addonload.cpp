// ---------------------------------------------------------------------------
//	M88-Custom: loading add-on modules (*.m88), with stand-ins for missing runtime DLLs
// ---------------------------------------------------------------------------
//	Old add-ons were built against runtime DLLs Windows no longer has, such as PcgSound.m88 against
//	MSVCR71.dll (Visual C++ 2003). The functions they use are also in msvcrt.dll, which every Windows
//	has. When LoadLibrary fails for that reason, the add-on is mapped with DONT_RESOLVE_DLL_REFERENCES
//	(a proper image: relocated, with its resources, known to GetModuleFileName and to exception
//	dispatch), its import table is filled here with the stand-in for each missing DLL, and its entry
//	point (DllMain) is run, which Windows doesn't do for such a module. AddonFree runs it again for
//	DLL_PROCESS_DETACH. A stand-in is used only when the original DLL isn't found.

#include "headers.h"
#include "addonload.h"

namespace
{
	struct StandIn { const char* dll; const char* standin; };
	const StandIn standins[] =
	{
		{ "msvcr71.dll", "msvcrt.dll" },		// Visual C++ 2003 runtime
		{ 0, 0 },
	};

	const char* StandInFor(const char* dll)
	{
		for (const StandIn* s = standins; s->dll; s++)
			if (!_stricmp(dll, s->dll))
				return s->standin;
		return 0;
	}

	bool Found(const char* dll)
	{
		char path[MAX_PATH];
		return SearchPath(0, dll, 0, MAX_PATH, path, 0) != 0;
	}

	// The add-ons loaded with stand-ins: what to undo when they're freed
	struct Manual
	{
		HMODULE h;
		vector<HMODULE> deps;		// the DLLs loaded for its imports
		char note[128];				// "MSVCR71.dll -> msvcrt.dll"
	};
	vector<Manual*> manuals;

	Manual* FindManual(HMODULE h)
	{
		for (size_t i = 0; i < manuals.size(); i++)
			if (manuals[i]->h == h)
				return manuals[i];
		return 0;
	}

	typedef BOOL (WINAPI* DllEntry)(HINSTANCE, DWORD, LPVOID);

	DllEntry EntryOf(HMODULE h)
	{
		const uint8* base = (const uint8*) h;
		const IMAGE_NT_HEADERS32* nt = (const IMAGE_NT_HEADERS32*) (base + ((const IMAGE_DOS_HEADER*) base)->e_lfanew);
		DWORD ep = nt->OptionalHeader.AddressOfEntryPoint;
		return ep ? (DllEntry) (base + ep) : 0;
	}

	void Release(Manual* m)
	{
		for (size_t i = 0; i < m->deps.size(); i++)
			FreeLibrary(m->deps[i]);
		FreeLibrary(m->h);
		delete m;
	}

	// The add-on's imports, each missing DLL with a stand-in replaced by it. 0 if it can't be done
	HMODULE LoadWithStandIns(const char* path)
	{
		// only when every DLL that's missing has a stand-in that's there
		HMODULE h = LoadLibraryEx(path, 0, DONT_RESOLVE_DLL_REFERENCES);
		if (!h)
			return 0;
		uint8* base = (uint8*) h;
		const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*) base;
		const IMAGE_NT_HEADERS32* nt = (const IMAGE_NT_HEADERS32*) (base + dos->e_lfanew);
		if (dos->e_magic != IMAGE_DOS_SIGNATURE || nt->Signature != IMAGE_NT_SIGNATURE
			|| nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC
			|| nt->OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_TLS
			|| nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS].Size)	// TLS callbacks: not handled
		{
			FreeLibrary(h);
			return 0;
		}

		Manual* m = new Manual;
		m->h = h;
		m->note[0] = 0;
		bool usedstandin = false;
		const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
		for (IMAGE_IMPORT_DESCRIPTOR* d = (IMAGE_IMPORT_DESCRIPTOR*) (base + dir.VirtualAddress);
			 dir.VirtualAddress && d->Name; d++)
		{
			const char* dll = (const char*) (base + d->Name);
			const char* load = dll;
			if (!Found(dll))
			{
				const char* s = StandInFor(dll);
				if (!s || !Found(s))
				{
					Release(m);
					return 0;
				}
				load = s;
				usedstandin = true;
				int n = lstrlen(m->note);
				if (n + lstrlen(dll) + lstrlen(s) + 8 < sizeof(m->note))
					wsprintf(m->note + n, "%s%s -> %s", n ? ", " : "", dll, s);
			}
			HMODULE dep = LoadLibrary(load);
			if (!dep)
			{
				Release(m);
				return 0;
			}
			m->deps.push_back(dep);

			// by name or by ordinal, from the lookup table (or the address table if there is none)
			IMAGE_THUNK_DATA32* lookup = (IMAGE_THUNK_DATA32*) (base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
			IMAGE_THUNK_DATA32* iat = (IMAGE_THUNK_DATA32*) (base + d->FirstThunk);
			for (; lookup->u1.AddressOfData; lookup++, iat++)
			{
				FARPROC fn;
				if (IMAGE_SNAP_BY_ORDINAL32(lookup->u1.Ordinal))
					fn = GetProcAddress(dep, (LPCSTR) (UINT_PTR) IMAGE_ORDINAL32(lookup->u1.Ordinal));
				else
					fn = GetProcAddress(dep, (LPCSTR) ((IMAGE_IMPORT_BY_NAME*) (base + lookup->u1.AddressOfData))->Name);
				if (!fn)
				{
					Release(m);
					return 0;
				}
				DWORD old;
				if (!VirtualProtect(&iat->u1.Function, sizeof(DWORD), PAGE_READWRITE, &old))
				{
					Release(m);
					return 0;
				}
				iat->u1.Function = (DWORD) (UINT_PTR) fn;
				VirtualProtect(&iat->u1.Function, sizeof(DWORD), old, &old);
			}
		}
		if (!usedstandin)			// it failed for some other reason
		{
			Release(m);
			return 0;
		}
		FlushInstructionCache(GetCurrentProcess(), base, nt->OptionalHeader.SizeOfImage);

		// what Windows would do next: DllMain (the C runtime's startup, then the add-on's own)
		DllEntry entry = EntryOf(h);
		if (entry && !entry((HINSTANCE) h, DLL_PROCESS_ATTACH, 0))
		{
			Release(m);
			return 0;
		}
		manuals.push_back(m);
		return h;
	}
}

HMODULE AddonLoad(const char* path)
{
	// with a folder given, the DLLs it needs are looked for there too
	HMODULE h = strchr(path, '\\') ? LoadLibraryEx(path, 0, LOAD_WITH_ALTERED_SEARCH_PATH) : LoadLibrary(path);
	if (h)
		return h;
	DWORD err = GetLastError();
	if (err == ERROR_MOD_NOT_FOUND)
	{
		h = LoadWithStandIns(path);
		if (h)
			return h;
	}
	SetLastError(err);
	return 0;
}

void AddonFree(HMODULE h)
{
	if (!h)
		return;
	Manual* m = FindManual(h);
	if (!m)
	{
		FreeLibrary(h);
		return;
	}
	manuals.erase(find(manuals.begin(), manuals.end(), m));
	DllEntry entry = EntryOf(h);
	if (entry)
		entry((HINSTANCE) h, DLL_PROCESS_DETACH, 0);
	Release(m);
}

bool AddonStandIns(HMODULE h, char* out, int len)
{
	Manual* m = FindManual(h);
	if (!m)
		return false;
	lstrcpyn(out, m->note, len);
	return true;
}
