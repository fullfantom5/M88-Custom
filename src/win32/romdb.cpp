// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	Known ROM dumps (rom/romdb.txt): what a ROM file is, and which models it belongs to
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------

#include "headers.h"
#include "romdb.h"
#include "gamedb.h"
#include "resource.h"
#include "zlib/zlib.h"
#include <map>

namespace RomDB
{
	namespace
	{
		std::vector<Entry> entries;
		std::map<std::string, size_t> bysha1;
		bool loaded = false;

		uint32 Crc(const uint8* p, size_t n)
		{
			return uint32(crc32(crc32(0, 0, 0), p, uInt(n)));
		}

		std::string Lower(std::string s)
		{
			for (auto& c : s)
				if (c >= 'A' && c <= 'Z')
					c = char(c - 'A' + 'a');
			return s;
		}

		std::string Trim(const std::string& s)
		{
			size_t a = 0, b = s.size();
			while (a < b && (s[a] == ' ' || s[a] == '\t'))
				a++;
			while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r'))
				b--;
			return s.substr(a, b - a);
		}

		// size, CRC32, SHA-1, file, models, note: tab-separated, '#' starts a comment line
		void Parse(const char* p, size_t n, bool external)
		{
			if (n >= 3 && (uint8) p[0] == 0xef && (uint8) p[1] == 0xbb && (uint8) p[2] == 0xbf)
				p += 3, n -= 3;
			size_t i = 0;
			while (i < n)
			{
				size_t e = i;
				while (e < n && p[e] != '\n')
					e++;
				std::string line(p + i, e - i);
				i = e + 1;
				if (!line.empty() && line.back() == '\r')
					line.pop_back();
				if (line.empty() || line[0] == '#')
					continue;
				std::vector<std::string> f;
				size_t s = 0;
				for (;;)
				{
					size_t t = line.find('\t', s);
					f.push_back(Trim(line.substr(s, t == std::string::npos ? std::string::npos : t - s)));
					if (t == std::string::npos)
						break;
					s = t + 1;
				}
				if (f.size() < 4 || f[2].size() != 40)
					continue;
				Entry en;
				en.size = strtoul(f[0].c_str(), 0, 10);
				en.crc = strtoul(f[1].c_str(), 0, 16);
				en.sha1 = Lower(f[2]);
				en.file = f[3];
				if (f.size() > 4)
				{
					const std::string& m = f[4];
					size_t a = 0;
					while (a < m.size())
					{
						size_t b = m.find(',', a);
						if (b == std::string::npos)
							b = m.size();
						std::string id = Trim(m.substr(a, b - a));
						if (!id.empty())
							en.models.push_back(id);
						a = b + 1;
					}
				}
				if (f.size() > 5)
					en.note = f[5];
				en.external = external;
				auto it = bysha1.find(en.sha1);
				if (it != bysha1.end())
					entries[it->second] = en;
				else
				{
					bysha1[en.sha1] = entries.size();
					entries.push_back(en);
				}
			}
		}

		bool ReadWhole(const char* path, std::vector<uint8>* data)
		{
			HANDLE f = CreateFile(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
			if (f == INVALID_HANDLE_VALUE)
				return false;
			DWORD size = GetFileSize(f, 0), got = 0;
			bool ok = size != INVALID_FILE_SIZE && size <= 64 * 1024 * 1024;
			if (ok)
			{
				data->resize(size);
				ok = !size || (ReadFile(f, &(*data)[0], size, &got, 0) && got == size);
			}
			CloseHandle(f);
			return ok;
		}

		Part MakePart(const char* role, const uint8* p, uint32 offset, uint32 size)
		{
			Part r;
			r.offset = offset, r.size = size;
			r.crc = Crc(p + offset, size);
			r.sha1 = GameDB::Sha1(p + offset, size);
			r.known = Find(r.sha1);
			r.role = r.known ? r.known->file : role;
			return r;
		}

		bool AllFF(const uint8* p, size_t n)
		{
			for (size_t i = 0; i < n; i++)
				if (p[i] != 0xff)
					return false;
			return true;
		}
	}

	bool Entry::ForModel(const char* id) const
	{
		for (auto& m : models)
			if (!_stricmp(m.c_str(), id))
				return true;
		return false;
	}

	void Load()
	{
		if (loaded)
			return;
		loaded = true;
		HINSTANCE hinst = GetModuleHandle(0);
		HRSRC r = FindResource(hinst, MAKEINTRESOURCE(IDR_ROMDB), RT_RCDATA);
		if (r)
		{
			HGLOBAL g = LoadResource(hinst, r);
			if (g)
				Parse((const char*) LockResource(g), SizeofResource(hinst, r), false);
		}
		char path[MAX_PATH + 16];
		DWORD n = GetModuleFileName(0, path, MAX_PATH);
		char* slash = n && n < MAX_PATH ? strrchr(path, '\\') : 0;
		if (slash)
		{
			strcpy(slash + 1, "romdb.txt");
			std::vector<uint8> data;
			if (ReadWhole(path, &data) && !data.empty())
				Parse((const char*) &data[0], data.size(), true);
		}
	}

	const std::vector<Entry>& All()
	{
		Load();
		return entries;
	}

	const Entry* Find(const std::string& sha1)
	{
		Load();
		auto it = bysha1.find(Lower(sha1));
		return it == bysha1.end() ? 0 : &entries[it->second];
	}

	bool SplitPC88(const uint8* p, size_t n, const char* role, std::vector<uint8>* out)
	{
		if (n != 0x1c000)
			return false;
		struct Piece { const char* role; uint32 off, size; };
		static const Piece pieces[] =
		{
			{ "N88.rom", 0x0000, 0x8000 },
			{ "N88_0.rom", 0xc000, 0x2000 }, { "N88_1.rom", 0xe000, 0x2000 },
			{ "N88_2.rom", 0x10000, 0x2000 }, { "N88_3.rom", 0x12000, 0x2000 },
			{ "DISK.rom", 0x14000, 0x2000 },
		};
		if (!_stricmp(role, "N80.rom"))
		{
			out->assign(p + 0x16000, p + 0x1c000);			// 0000-5FFF
			out->insert(out->end(), p + 0x8000, p + 0xa000);	// 6000-7FFF
			return true;
		}
		for (auto& pc : pieces)
			if (!_stricmp(role, pc.role))
			{
				out->assign(p + pc.off, p + pc.off + pc.size);
				return true;
			}
		return false;
	}

	std::vector<Part> Identify(const uint8* p, size_t n)
	{
		Load();
		std::vector<Part> parts;
		parts.push_back(MakePart("", p, 0, uint32(n)));
		Part& whole = parts[0];

		// an all-in-one PC88.rom, known or not: its parts one by one
		if (n == 0x1c000)
		{
			if (!whole.known)
				whole.role = "PC88.rom";
			static const char* roles[] = { "N88.rom", "N80.rom", "N88_0.rom", "N88_1.rom", "N88_2.rom", "N88_3.rom" };
			for (auto role : roles)
			{
				std::vector<uint8> b;
				SplitPC88(p, n, role, &b);
				Part pt = MakePart(role, &b[0], 0, uint32(b.size()));
				if (!_stricmp(role, "N80.rom"))
					pt.offset = 0x16000;			// the first piece; the last 8 KB is at 8000h
				else
					pt.offset = !_stricmp(role, "N88.rom") ? 0 : 0xc000 + 0x2000 * (role[4] - '0');
				parts.push_back(pt);
			}
			// DISK: 8 KB, or a known 2 KB one
			Part disk = MakePart("DISK.rom", p, 0x14000, 0x2000);
			if (!disk.known)
			{
				Part d2 = MakePart("DISK.rom", p, 0x14000, 0x800);
				if (d2.known)
					disk = d2;
			}
			parts.push_back(disk);
			return parts;
		}

		// a known ROM followed by FFh (an 8 KB DISK.rom that holds a 2 KB one, and so on)
		if (!whole.known)
		{
			static const uint32 sizes[] = { 0x800, 0x1800, 0x2000, 0x8000, 0x20000 };
			for (uint32 s : sizes)
				if (s < n && AllFF(p + s, n - s))
				{
					Part pt = MakePart("", p, 0, s);
					if (pt.known)
					{
						pt.padded = true;
						parts.push_back(pt);
						break;
					}
				}
		}
		return parts;
	}

	bool IdentifyFile(const char* path, std::vector<Part>* parts)
	{
		std::vector<uint8> data;
		if (!ReadWhole(path, &data))
			return false;
		static const uint8 none = 0;
		*parts = Identify(data.empty() ? &none : &data[0], data.size());
		return true;
	}
}
