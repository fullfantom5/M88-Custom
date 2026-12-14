// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	Add-on modules (see addons.h)
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------
//	The switches are in M88.ini, [Addons]: file name=1 or 0. They take effect at the next start, as M88
//	loads modules once. A module's own settings stay where it keeps them.

#include "headers.h"
#include "addons.h"
#include "romdb.h"
#include "pc88/romdir.h"

namespace
{
	std::string exedir, folder, inifile;
	std::vector<Addons::Item> running;
	bool eromused[9];						// what ERomPath gave last
	std::map<std::string, bool> romson;		// the extension ROMs' switches when M88 started

	bool Exists(const std::string& path)
	{
		DWORD a = GetFileAttributes(path.c_str());
		return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
	}

	bool Same(const std::string& a, const char* b)
	{
		return !_stricmp(a.c_str(), b);
	}

	// the *.m88 of a folder ("*.m88" also finds longer extensions, by their short names)
	void Scan(const std::string& dir, bool beside, std::vector<Addons::Item>* items)
	{
		WIN32_FIND_DATA fd;
		HANDLE h = FindFirstFile((dir + "*.m88").c_str(), &fd);
		if (h == INVALID_HANDLE_VALUE)
			return;
		do
		{
			std::string n = fd.cFileName;
			if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n.size() < 5 || !Same(n.substr(n.size() - 4), ".m88"))
				continue;
			bool twice = false;
			for (auto& i : *items)
				twice |= Same(i.file, n.c_str());
			if (twice)
				continue;
			Addons::Item it;
			it.file = n, it.dir = dir, it.beside = beside;
			it.on = Addons::IsOn(n, beside);
			items->push_back(it);
		} while (FindNextFile(h, &fd));
		FindClose(h);
	}

	// Modules for the same hardware, of which only one can be on. The first is the recommended one
	const char* const samehw[][2] = { { "jastsnd.m88", "JS.m88" } };

	std::string ERomName(int n)
	{
		return std::string("E") + char('0' + n) + ".rom";
	}
}

void Addons::Init(const char* m88dir, const char* ini)
{
	exedir = m88dir;
	inifile = ini;
	folder = exedir + "addons\\";
	CreateDirectory(folder.c_str(), 0);		// does nothing if it's already there
	running.clear();
	for (auto& i : List())
		if (i.on)
			running.push_back(i);
	for (int n = 1; n <= 8; n++)
	{
		romson["a" + ERomName(n)] = IsOn(ERomName(n), false);
		romson["b" + ERomName(n)] = IsOn(ERomName(n), true);
	}
	ROMDir::SetERomFinder(ERomPath);
}

const std::string& Addons::Folder()
{
	return folder;
}

const std::vector<Addons::Item>& Addons::Running()
{
	return running;
}

std::vector<Addons::Item> Addons::List()
{
	std::vector<Item> items;
	Scan(exedir, true, &items);
	Scan(folder, false, &items);
	std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return _stricmp(a.file.c_str(), b.file.c_str()) < 0; });
	for (auto& hw : samehw)
	{
		Item* a = 0, * b = 0;
		for (auto& i : items)
			if (Same(i.file, hw[0]))
				a = &i;
			else if (Same(i.file, hw[1]))
				b = &i;
		if (!a || !b)
			continue;
		if (a->on)
			b->on = false, b->instead = a->file;
		else if (b->on)
			a->instead = b->file;
	}
	return items;

}

bool Addons::IsOn(const std::string& file, bool byitself)
{
	return GetPrivateProfileInt("Addons", file.c_str(), byitself ? 1 : 0, inifile.c_str()) != 0;
}

void Addons::Set(const std::string& file, bool on)
{
	WritePrivateProfileString("Addons", file.c_str(), on ? "1" : "0", inifile.c_str());
	// the other one for the same hardware was off in effect: so it stays, even if its switch was set
	for (auto& hw : samehw)
		for (int i = 0; i < 2; i++)
			if (Same(file, hw[i]) && IsOn(hw[1 - i], Exists(exedir + hw[1 - i])))
				WritePrivateProfileString("Addons", hw[1 - i], "0", inifile.c_str());
}

const char* Addons::About(const std::string& file)
{
	static const struct { const char* file; const char* about; } known[] =
	{
		{ "Addcom.m88",		"Addcom sound unit" },
		{ "Cdif.m88",		"CD-ROM drive (PC-8801MC)" },
		{ "Diskdrv.m88",	"PC files from BASIC (CMD LOAD, CMD SAVE)" },
		{ "diskdrv80.m88",	"DISKDRV for N-BASIC" },
		{ "jastsnd.m88",	"JAST SOUND (Recommended)" },
		{ "JS.m88",			"JAST SOUND (old)" },
		{ "kanji.m88",		"Kanji ROM drawn with a Windows font" },
		{ "Lpt_sample.m88",	"Printer output to M88LPT.TXT" },
		{ "PcgSound.m88",	"HAL sound boards (PCG-8100, GSX-8800...)" },
		{ "SeekSnd.m88",	"Drive sounds (built in: not needed)" },
		{ "sample3.m88",	"Drive sounds (built in: not needed)" },
	};
	for (auto& k : known)
		if (Same(file, k.file))
			return k.about;
	return "";
}

bool Addons::NeedDEPOff(const std::vector<Item>& items, char* out, int len)
{
	out[0] = 0;
	for (auto& i : items)
		if (i.on && Same(i.file, "PcgSound.m88"))		// its HAL page crashes with DEP on
		{
			strncpy_s(out, len, i.file.c_str(), _TRUNCATE);
			return true;
		}
	return false;
}

std::string Addons::StartDir(const Item& item)
{
	if ((Same(item.file, "SeekSnd.m88") || Same(item.file, "sample3.m88")) && !Exists(item.dir + "seek.wav")
		&& Exists(exedir + "fddsound\\seek.wav"))
		return exedir + "fddsound\\";
	return item.dir;
}

bool Addons::IsERomName(const std::string& name)
{
	return name.size() == 6 && (name[0] == 'E' || name[0] == 'e') && name[1] >= '1' && name[1] <= '8' && Same(name.substr(2), ".rom");
}

static bool IsDiskDrvROM(const std::string& path)
{
	std::vector<RomDB::Part> parts;
	return RomDB::IdentifyFile(path.c_str(), &parts) && !parts.empty() && parts[0].known && Addons::IsERomName(parts[0].known->file);
}

Addons::ERom Addons::FindERom(int n, const std::string& bios)
{
	ERom r;
	r.n = n, r.diskdrv = false, r.inaddons = true;
	r.path = folder + ERomName(n);
	if (!Exists(r.path))
	{
		r.inaddons = false;
		r.path = bios + ERomName(n);
		if (!Exists(r.path))
			r.path.clear();
	}
	if (!r.path.empty())
		r.diskdrv = IsDiskDrvROM(r.path);
	return r;
}

bool Addons::HasDiskDrv(const std::vector<Item>& items)
{
	for (auto& i : items)
		if (i.on && (Same(i.file, "Diskdrv.m88") || Same(i.file, "diskdrv80.m88")))
			return true;
	return false;
}

bool Addons::ERomPath(int n, char* path, int size)
{
	path[0] = 0;
	eromused[n] = false;
	// in addons, else as the other ROMs: the preset's folder, then the shared one (the current folder)
	std::string name = ERomName(n), p = folder + name;
	bool inaddons = Exists(p);
	if (!inaddons)
		p = ROMDir::Path(name.c_str());
	if (!Exists(p))
		return false;
	bool on = IsDiskDrvROM(p) ? HasDiskDrv(running) : romson[(inaddons ? "a" : "b") + name];
	if (!on)
		return false;
	strncpy_s(path, size, p.c_str(), _TRUNCATE);
	return eromused[n] = true;
}

bool Addons::ERomUsed(int n)
{
	return eromused[n];
}
