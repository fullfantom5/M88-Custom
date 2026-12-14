// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	Loose BIOS files into bios (see rommove.h)
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------

#include "headers.h"
#include "rommove.h"
#include "addons.h"

namespace
{
	// the ROMs a PC88.rom stands in for (Memory::LoadROM, SubSystem::LoadROM)
	const char* const basicset[] = { "N88.rom", "N80.rom", "N88_0.rom", "N88_1.rom", "N88_2.rom", "N88_3.rom", "DISK.rom" };

	bool Same(const std::string& a, const char* b)
	{
		return !_stricmp(a.c_str(), b);
	}

	bool InBasicSet(const std::string& name)
	{
		for (auto b : basicset)
			if (Same(name, b))
				return true;
		return false;
	}

	struct File
	{
		std::string dir, name, sha1;
		std::string role;			// the name M88 reads its contents as; "" when not known
		std::vector<int> fits;		// the models it's a dump of
		bool va, read;
	};

	// the .rom files of a folder ("*.rom" also finds longer extensions, by their short names)
	std::vector<std::string> List(const std::string& dir)
	{
		std::vector<std::string> names;
		WIN32_FIND_DATA fd;
		HANDLE h = FindFirstFile((dir + "\\*.rom").c_str(), &fd);
		if (h == INVALID_HANDLE_VALUE)
			return names;
		do
		{
			std::string n = fd.cFileName;
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && n.size() > 4 && Same(n.substr(n.size() - 4), ".rom"))
				names.push_back(n);
		} while (FindNextFile(h, &fd));
		FindClose(h);
		std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return _stricmp(a.c_str(), b.c_str()) < 0; });
		return names;
	}

	File Read(const std::string& dir, const std::string& name, const std::vector<std::string>& models)
	{
		File f;
		f.dir = dir;
		f.name = name;
		f.va = false;
		std::vector<RomDB::Part> parts;
		f.read = RomDB::IdentifyFile((dir + "\\" + name).c_str(), &parts) && !parts.empty();
		if (!f.read)
			return f;
		f.sha1 = parts[0].sha1;
		const RomDB::Entry* e = parts[0].known;
		if (!e && parts.size() > 1 && parts[1].padded)
			e = parts[1].known;
		if (!e)
			return f;
		f.role = e->file;
		for (size_t m = 0; m < models.size(); m++)
			if (e->ForModel(models[m].c_str()))
				f.fits.push_back(int(m));
		f.va = e->IsVA() || (f.fits.empty() && e->ForModel("VA"));
		return f;
	}

	bool Has(const std::vector<int>& v, int x)
	{
		return std::find(v.begin(), v.end(), x) != v.end();
	}
}

int RomMove::Result::Moves() const
{
	int n = 0;
	for (auto& i : items)
		n += i.why == go;
	return n;
}

RomMove::Result RomMove::Plan(const std::string& from, const std::string& bios, const std::string& addons, const std::vector<std::string>& models, const std::string& prefer)
{
	Result r;
	r.setmodel = -1;
	const int nmodels = int(models.size());

	// the folders as they are, and as each planned file would leave them: [0] shared, [m + 1] a model's, then addons
	std::vector<std::vector<File>> there(nmodels + 2);
	for (int d = 0; d <= nmodels; d++)
	{
		std::string dir = d ? bios + "\\" + models[d - 1] : bios;
		std::vector<std::string> names = List(dir);
		if (d && names.empty() && !from.empty())
		{
			dir = from + "\\" + models[d - 1];
			names = List(dir);
		}
		for (auto& n : names)
			there[d].push_back(Read(dir, n, models));
	}
	for (auto& n : List(addons))
		there[nmodels + 1].push_back(Read(addons, n, models));
	auto folder = [&](int m) { return m == toaddons ? nmodels + 1 : m + 1; };
	auto at = [&](int m, const std::string& name) -> const File*
	{
		for (auto& f : there[folder(m)])
			if (Same(f.name, name.c_str()))
				return &f;
		return 0;
	};

	auto erom = [](const File& f) { return Addons::IsERomName(f.role.empty() ? f.name : f.role); };
	int pbios = -1;
	for (int m = 0; m < nmodels; m++)
		if (Same(models[m], "PBIOS"))
			pbios = m;
	std::vector<File> files;
	if (!from.empty())
		for (auto& n : List(from))
			files.push_back(Read(from, n, models));
	// what doesn't belong loose in bios
	for (size_t i = 0; i < there[0].size(); )
		if (erom(there[0][i]) || (pbios >= 0 && Has(there[0][i].fits, pbios)))
		{
			files.push_back(there[0][i]);
			there[0].erase(there[0].begin() + i);
		}
		else
			i++;
	// a file M88 would read under its name first, a copy of it under another name after it; PC88.rom last:
	// it gives way to separate files
	auto order = [](const File& f) { return Same(f.role.empty() ? f.name : f.role, "PC88.rom") ? 2 : f.role.empty() || Same(f.name, f.role.c_str()) ? 0 : 1; };
	std::stable_sort(files.begin(), files.end(), [&](const File& a, const File& b) { return order(a) < order(b); });

	// The BASIC ROM they're with: N88.rom, else the only dump of one under another name, else PC88.rom
	const File* basic = 0;
	for (auto& f : files)
		if (!basic && Same(f.name, "N88.rom"))
			basic = &f;
	bool strange = basic && (!Same(basic->role, "N88.rom") || basic->fits.empty());		// not a known one
	for (auto role : { "N88.rom", "PC88.rom" })
		if (!basic)
		{
			int n = 0;
			const File* one = 0;
			for (auto& f : files)
				if (Same(f.role, role) && !f.fits.empty())
					one = &f, n++;
			if (n == 1)
				basic = one;
			if (n)
				break;
		}
	// Its model: the one most of the files fit, then one whose folder lacks them, then the running preset
	if (basic && !strange)
	{
		int best = -1;
		for (int m : basic->fits)
		{
			int fit = 0, lack = 0;
			for (auto& f : files)
				if (Has(f.fits, m))
				{
					fit++;
					if (!at(m, f.role))
						lack++;
				}
			int score = fit * 10000 + lack * 10 + (Same(prefer, models[m].c_str()) ? 1 : 0);
			if (score > best)
				best = score, r.setmodel = m;
		}
	}

	for (auto& f : files)
	{
		Item it;
		it.file = it.name = f.name;
		it.dir = f.dir;
		it.model = -1;
		it.why = go;
		if (!f.read || f.va)
		{
			it.why = f.read ? unused : failed;
			r.items.push_back(it);
			continue;
		}
		// the parts of a set whose BASIC isn't known stay with it
		bool withstrange = strange && InBasicSet(f.role);
		if (erom(f))
			it.model = toaddons;
		else if (!f.fits.empty() && !withstrange)
		{
			if (Has(f.fits, r.setmodel))
				it.model = r.setmodel;
			else if (f.fits.size() == 1)
				it.model = f.fits[0];
			else
			{
				int lacks = 0, has = -1, lacking = -1;
				for (int m : f.fits)
				{
					const File* t = at(m, f.role);
					if (t && t->sha1 == f.sha1)
						has = m;
					if (!t && !there[m + 1].empty())
						lacks++, lacking = m;
				}
				if (lacks == 1)
					it.model = lacking;
				else if (!lacks && has >= 0)
					it.model = has;
			}
		}
		if (it.model != -1 && !f.role.empty() && !Same(f.name, f.role.c_str()))
			it.name = f.role;

		if (const File* t = at(it.model, it.name))
			it.why = t->sha1 == f.sha1 ? same : different;
		else if (Same(it.name, "PC88.rom"))
		{
			for (auto b : basicset)
				if (at(it.model, b))
					it.why = hidden;
		}
		else if (InBasicSet(it.name) && at(it.model, "PC88.rom"))
			it.why = hidden;
		if (it.why == go)
		{
			File t = f;
			t.name = it.name;
			there[folder(it.model)].push_back(t);
		}
		else if (f.dir == bios)
			there[0].push_back(f);		// it stays there
		r.items.push_back(it);
	}
	r.sharedbasic = at(-1, "N88.rom") || at(-1, "PC88.rom");
	return r;
}

int RomMove::Move(const std::string& bios, const std::string& addons, const std::vector<std::string>& models, Result* plan)
{
	int moved = 0;
	CreateDirectory(bios.c_str(), 0);
	for (auto& i : plan->items)
	{
		if (i.why != go)
			continue;
		std::string dir = bios;
		if (i.model >= 0)
		{
			dir += "\\" + models[i.model];
			CreateDirectory(dir.c_str(), 0);
		}
		else if (i.model == toaddons)
			dir = addons;
		// never over a file there
		if (MoveFile((i.dir + "\\" + i.file).c_str(), (dir + "\\" + i.name).c_str()))
			moved++;
		else
			i.why = failed;
	}
	return moved;
}
