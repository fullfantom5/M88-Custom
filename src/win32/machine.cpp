// ---------------------------------------------------------------------------
//	M88-Custom: machine presets (Control -> Machine). See machine.h and docs/machine-presets.md
// ---------------------------------------------------------------------------

#include "headers.h"
#include "machine.h"
#include "misc.h"
#include "romdb.h"
#include "biosdlg.h"
#include "lang.h"
#include <vector>

using namespace PC8801;

namespace
{
	const uint mN   = 1 << 0;		// N mode (N-BASIC)
	const uint mV1S = 1 << 1;
	const uint mV1H = 1 << 2;
	const uint mV2  = 1 << 3;
	const uint mV2CD = 1 << 4;
	const uint mNV1 = mN | mV1S;
	const uint mSR  = mN | mV1S | mV1H | mV2;

	const Config::BASICMode V1 = Config::N88V1, V2 = Config::N88V2;

	// docs/machine-presets.md, section 1. Models M88 can't tell apart still get their own entry when their ROMs differ (SR, TR)
	const Machine::Model models[] =
	{
		//  id      name                      8MHz   modes         default opn44           digital eram  kanji2 jisyo  cdbios
		{ "8801",  "PC-8801",                 false, mNV1,         V1, Machine::opnnone, true,   0,    false, false, false },
		{ "mkII",  "PC-8801mkII",             false, mNV1,         V1, Machine::opnnone, true,   0,    false, false, false },
		{ "SR",    "PC-8801mkII SR",          false, mSR,          V2, Machine::opn,     false,  0,    false, false, false },
		{ "TR",    "PC-8801mkII TR",          false, mSR,          V2, Machine::opn,     false,  0,    false, false, false },
		{ "FR",    "PC-8801mkII FR",          false, mSR,          V2, Machine::opn,     false,  0,    false, false, false },
		{ "MR",    "PC-8801mkII MR",          false, mSR,          V2, Machine::opn,     false,  4,    true,  false, false },
		{ "FH",    "PC-8801FH",               true,  mSR,          V2, Machine::opn,     false,  0,    true,  false, false },
		{ "MH",    "PC-8801MH",               true,  mSR,          V2, Machine::opn,     false,  4,    true,  false, false },
		{ "FA",    "PC-8801FA",               true,  mSR,          V2, Machine::opna,    false,  0,    true,  false, false },
		{ "MA",    "PC-8801MA",               true,  mSR,          V2, Machine::opna,    false,  4,    true,  true,  false },
		{ "FE",    "PC-8801FE",               true,  mSR,          V2, Machine::opn,     false,  0,    true,  false, false },
		{ "MA2",   "PC-8801MA2",              true,  mSR,          V2, Machine::opna,    false,  4,    true,  true,  false },
		{ "FE2",   "PC-8801FE2",              true,  mSR,          V2, Machine::opn,     false,  0,    true,  false, false },
		{ "MC",    "PC-8801MC",               true,  mSR | mV2CD,  V2, Machine::opna,    false,  4,    true,  true,  true  },
		// not a model: cisc's pseudo BIOS, a free stand-in that starts software without BASIC, on an FA's hardware
		{ "PBIOS", "Pseudo BIOS (cisc)",      true,  mSR,          V2, Machine::opna,    false,  0,    false, false, false },
	};
	const int nmodels = sizeof(models) / sizeof(models[0]);
	const int pbios = nmodels - 1;			// the last: the pseudo BIOS, not a model

	const char* customsection = "Custom";

	int FileSize(const char* dir, const char* name)
	{
		if (!dir || !dir[0])
			return -1;
		char path[MAX_PATH * 2];
		size_t n = strlen(dir);
		_snprintf_s(path, sizeof(path), _TRUNCATE, "%s%s%s", dir,
			(dir[n - 1] == '\\' || dir[n - 1] == '/') ? "" : "\\", name);
		WIN32_FILE_ATTRIBUTE_DATA fa;
		if (!GetFileAttributesEx(path, GetFileExInfoStandard, &fa) || (fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			return -1;
		return fa.nFileSizeHigh ? 0x7fffffff : int(fa.nFileSizeLow);
	}

	// a ROM is there when the model folder or else the shared folder has it, large enough
	bool Has(const char* mdir, const char* sdir, const char* name, int size)
	{
		int s = FileSize(mdir, name);
		if (s < 0)
			s = FileSize(sdir, name);
		return s >= size;
	}

	void Add(char* list, int size, const char* name)
	{
		size_t n = strlen(list);
		_snprintf_s(list + n, size - n, _TRUNCATE, "%s%s", n ? ", " : "", name);
	}
}

int Machine::Count()
{
	return pbios;
}

int Machine::Total()
{
	return nmodels;
}

const Machine::Model& Machine::Get(int i)
{
	return models[i];
}

int Machine::Find(const char* id)
{
	for (int i = 0; i < nmodels; i++)
		if (!_stricmp(models[i].id, id))
			return i;
	return custom;
}

uint Machine::ModeBit(Config::BASICMode m)
{
	switch (m)
	{
	case Config::N80:		return mN;
	case Config::N88V1:		return mV1S;
	case Config::N88V1H:	return mV1H;
	case Config::N88V2:		return mV2;
	case Config::N88V2CD:	return mV2CD;
	default:				return 0;		// the PC-8001 modes (N80, N80SR): no PC-8801 has them
	}
}

bool Machine::Matches(const Model& m, const Config& cfg)
{
	if (!(m.modes & ModeBit(cfg.basicmode)))
		return false;
	if (!m.can8mhz && cfg.clock > 40)
		return false;
	bool digital = (cfg.flags & Config::digitalpalette) != 0;
	if (digital != m.digitalpalette)
		return false;
	OPN44 o = (cfg.flag2 & Config::disableopn44) ? opnnone : (cfg.flags & Config::enableopna) ? opna : opn;
	if (o != m.opn44)
		return false;
	return cfg.erambanks == m.erambanks;
}

void Machine::Apply(const Model& m, Config* cfg, bool defaults)
{
	if (defaults || !(m.modes & ModeBit(cfg->basicmode)))
		cfg->basicmode = m.defmode;
	if (defaults || (!m.can8mhz && cfg->clock > 40))
		cfg->clock = m.can8mhz ? 80 : 40;

	if (m.digitalpalette)
		cfg->flags |= Config::digitalpalette;
	else
		cfg->flags &= ~Config::digitalpalette;

	cfg->flags &= ~Config::enableopna;
	cfg->flag2 &= ~Config::disableopn44;
	if (m.opn44 == opna)
		cfg->flags |= Config::enableopna;
	else if (m.opn44 == opnnone)
		cfg->flag2 |= Config::disableopn44;

	cfg->erambanks = m.erambanks;
}

void Machine::Take(CustomSet* set, const Config& cfg, const char* romfolder)
{
	set->valid = true;
	set->basicmode = cfg.basicmode;
	set->clock = cfg.clock;
	set->flags = cfg.flags & (Config::enableopna | Config::digitalpalette);
	set->flag2 = cfg.flag2 & Config::disableopn44;
	set->erambanks = cfg.erambanks;
	strncpy_s(set->romfolder, sizeof(set->romfolder), romfolder ? romfolder : "", _TRUNCATE);
}

void Machine::Restore(const CustomSet& set, Config* cfg)
{
	if (!set.valid)
		return;
	cfg->basicmode = Config::BASICMode(set.basicmode);
	cfg->clock = set.clock;
	cfg->flags = (cfg->flags & ~(Config::enableopna | Config::digitalpalette)) | set.flags;
	cfg->flag2 = (cfg->flag2 & ~Config::disableopn44) | set.flag2;
	cfg->erambanks = set.erambanks;
}

void Machine::LoadCustom(CustomSet* set, const char* ini)
{
	set->valid = GetPrivateProfileInt(customsection, "BASICMode", -1, ini) >= 0;
	if (!set->valid)
		return;
	set->basicmode = GetPrivateProfileInt(customsection, "BASICMode", Config::N88V2, ini);
	switch (set->basicmode)
	{
	case Config::N80: case Config::N802: case Config::N80V2: case Config::N88V1:
	case Config::N88V1H: case Config::N88V2: case Config::N88V2CD:
		break;
	default:
		set->basicmode = Config::N88V2;
	}
	set->clock = Limit(GetPrivateProfileInt(customsection, "CPUClock", 40, ini), 1000, 1);
	int opn44 = GetPrivateProfileInt(customsection, "OPN44", opn, ini);
	set->flags = opn44 == opna ? Config::enableopna : 0;
	set->flag2 = opn44 == opnnone ? Config::disableopn44 : 0;
	if (GetPrivateProfileInt(customsection, "DigitalPalette", 0, ini))
		set->flags |= Config::digitalpalette;
	set->erambanks = Limit(GetPrivateProfileInt(customsection, "ERAMBank", 4, ini), 256, 0);
	GetPrivateProfileString(customsection, "ROMFolder", "", set->romfolder, sizeof(set->romfolder), ini);
	if (set->romfolder[0] && Find(set->romfolder) == custom)
		set->romfolder[0] = 0;
}

void Machine::SaveCustom(const CustomSet& set, const char* ini)
{
	if (!set.valid)
		return;
	char buf[32];
	wsprintf(buf, "%d", set.basicmode);
	WritePrivateProfileString(customsection, "BASICMode", buf, ini);
	wsprintf(buf, "%d", set.clock);
	WritePrivateProfileString(customsection, "CPUClock", buf, ini);
	int opn44 = (set.flag2 & Config::disableopn44) ? opnnone : (set.flags & Config::enableopna) ? opna : opn;
	wsprintf(buf, "%d", opn44);
	WritePrivateProfileString(customsection, "OPN44", buf, ini);
	WritePrivateProfileString(customsection, "DigitalPalette", (set.flags & Config::digitalpalette) ? "1" : "0", ini);
	wsprintf(buf, "%d", set.erambanks);
	WritePrivateProfileString(customsection, "ERAMBank", buf, ini);
	WritePrivateProfileString(customsection, "ROMFolder", set.romfolder, ini);
}

void Machine::ModelDir(const char* biosroot, const char* id, char* dir, int size)
{
	dir[0] = 0;
	if (!id || !id[0] || !biosroot || !biosroot[0])
		return;
	char path[MAX_PATH], pattern[MAX_PATH];
	size_t n = strlen(biosroot);
	_snprintf_s(path, sizeof(path), _TRUNCATE, "%s%s%s", biosroot,
		(biosroot[n - 1] == '\\' || biosroot[n - 1] == '/') ? "" : "\\", id);
	_snprintf_s(pattern, sizeof(pattern), _TRUNCATE, "%s\\*.rom", path);
	WIN32_FIND_DATA fd;
	HANDLE h = FindFirstFile(pattern, &fd);
	if (h == INVALID_HANDLE_VALUE)
		return;
	FindClose(h);
	strncpy_s(dir, size, path, _TRUNCATE);
}

bool Machine::HasV2ROMs(const char* mdir, const char* sdir)
{
	return Has(mdir, sdir, "PC88.rom", 0x1c000)
		|| (Has(mdir, sdir, "N88_1.rom", 0x2000) && Has(mdir, sdir, "N88_2.rom", 0x2000) && Has(mdir, sdir, "N88_3.rom", 0x2000));
}

void Machine::MissingROMs(const Model& m, const char* mdir, const char* sdir, char* list, int size)
{
	list[0] = 0;
	if (&m == &models[pbios])		// N88.rom and DISK.rom are all it has
	{
		if (!Has(mdir, sdir, "KANJI1.rom", 0x20000))
			Add(list, size, "KANJI1");
		return;
	}
	// the BASIC set, as Memory::LoadROM and SubSystem::LoadROM read it: PC88.rom, or the separate files
	bool pc88 = Has(mdir, sdir, "PC88.rom", 0x1c000);
	if (!pc88)
	{
		if (!Has(mdir, sdir, "N88.rom", 0x8000))
			Add(list, size, "N88");
		if (!Has(mdir, sdir, "DISK.rom", 0x800))
			Add(list, size, "DISK");
		if (ModeBit(Config::N88V2) & m.modes)
		{
			if (!Has(mdir, sdir, "N88_0.rom", 0x2000) || !Has(mdir, sdir, "N88_1.rom", 0x2000)
				|| !Has(mdir, sdir, "N88_2.rom", 0x2000) || !Has(mdir, sdir, "N88_3.rom", 0x2000))
				Add(list, size, "N88_0-3");
		}
		if (!Has(mdir, sdir, "N80.rom", 0x8000))
			Add(list, size, "N80");
	}
	if (!Has(mdir, sdir, "KANJI1.rom", 0x20000))
		Add(list, size, "KANJI1");
	if (m.kanji2 && !Has(mdir, sdir, "KANJI2.rom", 0x20000))
		Add(list, size, "KANJI2");
	if (m.jisyo && !Has(mdir, sdir, "JISYO.rom", 0x80000))
		Add(list, size, "JISYO");
	if (m.cdbios && !Has(mdir, sdir, "CDBIOS.rom", 0x10000))
		Add(list, size, "CDBIOS");
}

// ---------------------------------------------------------------------------
//	the ROM status of a preset, for Control -> Machine and the Configure dialog's list

namespace
{
	char biosroot[MAX_PATH];
	char customrom[32];

	// a file's parts (RomDB::IdentifyFile), kept while its size and time stay the same: the menu asks
	// every time it opens
	const std::vector<RomDB::Part>* Identified(const std::string& path)
	{
		struct Entry { std::string path; DWORD size; FILETIME time; std::vector<RomDB::Part> parts; };
		static std::vector<Entry> cache;
		WIN32_FILE_ATTRIBUTE_DATA fa;
		if (!GetFileAttributesEx(path.c_str(), GetFileExInfoStandard, &fa) || (fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			return 0;
		for (auto& e : cache)
			if (!_stricmp(e.path.c_str(), path.c_str()))
			{
				if (e.size == fa.nFileSizeLow && !CompareFileTime(&e.time, &fa.ftLastWriteTime))
					return &e.parts;
				e.size = fa.nFileSizeLow, e.time = fa.ftLastWriteTime, e.parts.clear();
				RomDB::IdentifyFile(path.c_str(), &e.parts);
				return &e.parts;
			}
		cache.push_back(Entry{ path, fa.nFileSizeLow, fa.ftLastWriteTime });
		RomDB::IdentifyFile(path.c_str(), &cache.back().parts);
		return &cache.back().parts;
	}

	std::string In(const char* dir, const char* name)
	{
		size_t n = strlen(dir);
		return std::string(dir) + (n && (dir[n - 1] == '\\' || dir[n - 1] == '/') ? "" : "\\") + name;
	}

	bool FileIn(const char* dir, const char* name)
	{
		if (!dir || !dir[0])
			return false;
		DWORD a = GetFileAttributes(In(dir, name).c_str());
		return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
	}

	std::wstring Widen(const char* s)
	{
		std::wstring w;
		for (; *s; s++)
			w += wchar_t((unsigned char) *s);
		return w;
	}
}

void Machine::SetBiosRoot(const char* dir)
{
	strncpy_s(biosroot, sizeof(biosroot), dir ? dir : "", _TRUNCATE);
}

void Machine::SetCustomROMFolder(const char* id)
{
	strncpy_s(customrom, sizeof(customrom), id ? id : "", _TRUNCATE);
}

const char* Machine::CustomROMFolder()
{
	return customrom;
}

void Machine::GetROMStatus(const char* romid, const Model* m, ROMStatus* st)
{
	memset(st, 0, sizeof(*st));
	st->ownbasic = true;
	char mdir[MAX_PATH];
	ModelDir(biosroot, romid, mdir, sizeof(mdir));
	if (mdir[0])
		strncpy_s(st->source, sizeof(st->source), romid, _TRUNCATE);
	char list[512];
	bool fatal = true;
	BiosDialog::CheckRequired(biosroot, list, sizeof(list), &fatal, mdir);
	st->canstart = !fatal;
	if (m)
		MissingROMs(*m, mdir, biosroot, st->missing, sizeof(st->missing));

	// N88.rom, as Memory::LoadROM reads it: the model folder's own N88.rom without its own PC88.rom
	// means the separate files, else a PC88.rom (the model's, then the shared), else N88.rom
	bool modelsplit = FileIn(mdir, "N88.rom") && !FileIn(mdir, "PC88.rom");
	std::string pc88 = FileIn(mdir, "PC88.rom") ? In(mdir, "PC88.rom") : FileIn(biosroot, "PC88.rom") ? In(biosroot, "PC88.rom") : "";
	const RomDB::Part* n88 = 0;
	if (!modelsplit && !pc88.empty())
	{
		const std::vector<RomDB::Part>* parts = Identified(pc88);
		if (parts && parts->size() > 1)
			n88 = &(*parts)[1];
	}
	else
	{
		std::string path = FileIn(mdir, "N88.rom") ? In(mdir, "N88.rom") : FileIn(biosroot, "N88.rom") ? In(biosroot, "N88.rom") : "";
		const std::vector<RomDB::Part>* parts = path.empty() ? 0 : Identified(path);
		if (parts && !parts->empty())
		{
			n88 = &(*parts)[0];
			if (!n88->known && parts->size() > 1 && (*parts)[1].padded)
				n88 = &(*parts)[1];
		}
	}
	if (!n88)
	{
		if (m == &models[pbios])
			st->canstart = false;
		return;
	}
	if (!n88->known || _stricmp(n88->known->file.c_str(), "N88.rom"))
		strcpy_s(st->basicof, sizeof(st->basicof), "?");
	else
		for (auto& id : n88->known->models)
			Add(st->basicof, sizeof(st->basicof), id.c_str());
	if (m)
		st->ownbasic = n88->known && !_stricmp(n88->known->file.c_str(), "N88.rom") && n88->known->ForModel(m->id);
	if (m == &models[pbios] && !st->ownbasic)		// not there: the shared BASIC isn't it
		st->canstart = false;
}

std::wstring Machine::ROMNote(const ROMStatus& st, const Model* m)
{
	if (!st.canstart)
		return L"(" + Lang::TW("no ROMs") + L")";
	std::wstring s;
	auto add = [&](const std::wstring& t) { s += (s.empty() ? L"" : L"; ") + t; };
	if (!m)
	{
		add(Lang::TF(L"ROMs: %1", st.source[0] ? Widen(st.source) : Lang::TW("shared")));
		if (!st.source[0] && st.basicof[0])
			add(st.basicof[0] == '?' ? Lang::TW("unknown BASIC") : Lang::TF(L"BASIC of %1", Widen(st.basicof)));
	}
	else
	{
		if (!st.ownbasic)
			add(st.basicof[0] == '?' ? Lang::TW("unknown BASIC") : Lang::TF(L"BASIC of %1", Widen(st.basicof)));
		if (st.missing[0])
			add(Lang::TF(L"missing: %1", Widen(st.missing)));
	}
	return s.empty() ? s : L"(" + s + L")";
}