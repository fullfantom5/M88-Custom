// ---------------------------------------------------------------------------
//	M88-Custom: the game database as M88 reads it (see gamedb.h)
// ---------------------------------------------------------------------------
//	gamedb.json is d88scanner's export (its docs/m88-gamedb.md): each release with its disks' hashes.
//	It is read whole into a list, and read again when its date or size changes. The samples are made
//	up: no real game is described in them. They cover what the Game info window has to show: a set of
//	disks, the disk's place in it, the machine it needs, how it saves, and each way a disk can be
//	found. (Shift-JIS source, as the other files with Japanese text.)

#include "headers.h"
#include "gamedb.h"
#include "apijson.h"
#include <bcrypt.h>

#pragma comment(lib, "bcrypt.lib")

namespace GameDB
{

const char* const mocknames[mock_count] =
{
	"Sample data: off (gamedb.json)",
	"Sample: exact match",
	"Sample: same disk, header changed",
	"Sample: saved copy",
	"Sample: not in the database",
	"Sample: needs other settings",
};

static int mock = mock_off;

void SetMock(int m)
{
	mock = (m >= 0 && m < mock_count) ? m : mock_off;
}

int GetMock()
{
	return mock;
}

int ModeBit(int basicmode)
{
	if (!(basicmode & 0x20))
		return !(basicmode & 2) ? mode_n : (basicmode & 0x10) ? mode_n80sr : mode_n80;
	if (basicmode & 0x10)
		return mode_v2;
	return (basicmode & 1) ? mode_v1h : mode_v1s;
}

// ---------------------------------------------------------------------------
//	Hashes
//
namespace
{
	// SHA-1 with Windows' BCrypt, fed in pieces
	class Sha1Hash
	{
	public:
		Sha1Hash() : alg(0), h(0)
		{
			if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA1_ALGORITHM, 0, 0) != 0)
				alg = 0;
			else if (BCryptCreateHash(alg, &h, 0, 0, 0, 0, 0) != 0)
				h = 0;
		}
		~Sha1Hash()
		{
			if (h)
				BCryptDestroyHash(h);
			if (alg)
				BCryptCloseAlgorithmProvider(alg, 0);
		}
		void Add(const void* p, size_t n)
		{
			if (h && n)
				BCryptHashData(h, (PUCHAR) p, ULONG(n), 0);
		}
		std::string Hex()
		{
			UCHAR d[20];
			std::string out;
			if (!h || BCryptFinishHash(h, d, sizeof(d), 0) != 0)
				return out;
			static const char hx[] = "0123456789abcdef";
			for (int i = 0; i < 20; i++)
				out += hx[d[i] >> 4], out += hx[d[i] & 15];
			return out;
		}
	private:
		BCRYPT_ALG_HANDLE alg;
		BCRYPT_HASH_HANDLE h;
	};

	inline uint32 Rd32(const uint8* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32(p[3]) << 24); }
	inline uint32 Rd16(const uint8* p) { return p[0] | (p[1] << 8); }
}

std::string Sha1(const uint8* p, size_t n)
{
	Sha1Hash h;
	h.Add(p, n);
	return h.Hex();
}

// read as d88scanner's D88Reader reads a disk, so the two always agree
std::string ContentHash(const uint8* p, size_t n)
{
	const size_t headersize = 0x2b0;
	if (n < headersize)
		return std::string();
	uint32 size = Rd32(p + 0x1c);
	if (size < headersize || size > n)
		return std::string();
	Sha1Hash h;
	size_t tableend = headersize;		// a shorter track table ends where the first track starts
	for (int t = 0; t < 164; t++)
	{
		size_t at = 0x20 + t * 4;
		if (at + 4 > tableend)
			break;
		uint32 off = Rd32(p + at);
		if (!off)
			continue;
		if (off >= 0x20 && off < tableend)
			tableend = off;
		if (off < 0x20 + 4 * uint32(t + 1) || off >= size)
			continue;
		uint8 tn = uint8(t);
		h.Add(&tn, 1);
		size_t pos = off;
		int count = -1, sectors = 0;
		for (;;)
		{
			if (pos + 16 > size)
				break;
			const uint8* s = p + pos;
			if (count < 0)
				count = Rd16(s + 4);
			uint32 len = Rd16(s + 0x0e);
			if (pos + 16 + len > size)
				break;
			uint8 head[6] = { s[0], s[1], s[2], s[3], uint8(len), uint8(len >> 8) };
			h.Add(head, 6);
			h.Add(s + 16, len);
			pos += 16 + len;
			if (++sectors >= count)
				break;
		}
	}
	return h.Hex();
}

// read as d88scanner's TapeReader reads a tape
std::string TapeContentHash(const uint8* p, size_t n, bool cmt)
{
	if (cmt)
		return Sha1(p, n);
	static const char id[] = "PC-8801 Tape Image(T88)";		// and its 0: 24 bytes
	if (n < 24 || memcmp(p, id, 24))
		return std::string();
	Sha1Hash h;
	for (size_t o = 24; o + 4 <= n; )
	{
		uint32 tag = Rd16(p + o), len = Rd16(p + o + 2);
		o += 4;
		if (tag == 0 || o + len > n)
			break;
		if (tag == 0x101 && len >= 12)
			{ uint32 count = Rd16(p + o + 8); h.Add(p + o + 12, count < len - 12 ? count : len - 12); }
		o += len;
	}
	return h.Hex();
}

// ---------------------------------------------------------------------------
//	gamedb.json
//
namespace
{
	struct Disk
	{
		int index;					// 1..; for a saved disk, the release's disk it was saved from
		uint32 crc32, size;
		std::string sha1, content;
		int changed;				// a saved disk: how many sectors differ (0: not known)
		Disk() : index(0), crc32(0), size(0), changed(0) {}
	};
	struct Release
	{
		Record rec;					// diskno is filled at lookup
		std::vector<Disk> disks;
		std::vector<Disk> saved;	// savedDisks: copies of its disks a game has saved into
	};

	// the same bytes: CRC32 and size, and SHA-1 when both sides know it (a tape: SHA-1)
	bool SameBytes(const Disk& d, const Key& k)
	{
		bool same = d.size ? d.size == k.size && (d.sha1.empty() || k.sha1.empty() || d.sha1 == k.sha1)
						   : !d.sha1.empty() && d.sha1 == k.sha1;
		return d.crc32 == k.crc32 && same;
	}

	std::vector<Release> releases;
	int nreleases = -1;
	std::wstring status = L"gamedb.json not read yet";
	FILETIME filetime;
	uint32 filesize;
	bool filethere = false;
	bool loaded = false;			// read (or found missing) at least once
	DWORD lastcheck = 0;
	bool checked = false;

	std::wstring W(const std::string& utf8)
	{
		if (utf8.empty())
			return std::wstring();
		int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), int(utf8.size()), 0, 0);
		std::wstring w(n, L'\0');
		MultiByteToWideChar(CP_UTF8, 0, utf8.data(), int(utf8.size()), &w[0], n);
		return w;
	}

	std::string Str(const JsonValue* o, const char* key)
	{
		const JsonValue* v = o ? o->Find(key) : 0;
		return v && v->type == JsonValue::t_string ? v->str : std::string();
	}

	std::wstring WStr(const JsonValue* o, const char* key)
	{
		return W(Str(o, key));
	}

	double Num(const JsonValue* o, const char* key, double def)
	{
		const JsonValue* v = o ? o->Find(key) : 0;
		return v && v->type == JsonValue::t_number ? v->num : def;
	}

	bool Bool(const JsonValue* o, const char* key)
	{
		const JsonValue* v = o ? o->Find(key) : 0;
		return v && v->type == JsonValue::t_bool && v->b;
	}

	uint32 Hex32(const std::string& s)
	{
		return uint32(strtoul(s.c_str(), 0, 16));
	}

	std::string Lower(std::string s)
	{
		for (size_t i = 0; i < s.size(); i++)
			s[i] = char(tolower((unsigned char) s[i]));
		return s;
	}

	// one of a fixed list's values in words; "" for unknown
	std::wstring Word(const std::string& v, const char* const* keys, const wchar_t* const* words, int n)
	{
		for (int i = 0; i < n; i++)
			if (v == keys[i])
				return words[i];
		return W(v);
	}

	std::wstring Price(const JsonValue* p)
	{
		double amount = Num(p, "amount", -1);
		if (amount < 0)
			return std::wstring();
		wchar_t digits[32];
		swprintf(digits, 32, L"%.0f", amount);
		std::wstring s;
		int len = int(wcslen(digits));
		for (int i = 0; i < len; i++)
		{
			if (i && (len - i) % 3 == 0)
				s += L',';
			s += digits[i];
		}
		std::string cur = Str(p, "currency");
		if (cur.empty() || cur == "JPY")
			s = L"\x00a5" + s;
		else
			s += L" " + W(cur);
		const JsonValue* tax = p->Find("taxIncluded");
		if (tax && tax->type == JsonValue::t_bool)
			s += tax->b ? L" (tax included)" : L" (before tax)";
		return s;
	}

	void Fill(const JsonValue& o, Release* rel)
	{
		Record& r = rel->rec;
		r.title = WStr(&o, "title");
		r.reading = WStr(&o, "titleRomanized");
		r.publisher = WStr(&o, "publisher");
		r.developer = WStr(&o, "developer");
		r.year = WStr(&o, "releaseDate");
		r.genre = WStr(&o, "genre");
		if (const JsonValue* p = o.Find("price"))
			r.price = Price(p);
		if (!Str(&o, "edition").empty())
			r.title += L"  (" + WStr(&o, "edition") + L")";

		if (const JsonValue* p = o.Find("platform"))
		{
			// built from the models; an older export's boxText (the catalog's text, often one
			// text for several versions of a game) is left out
			r.platform = WStr(p, "minimum");
			if (!r.platform.empty() && Bool(p, "orLater"))
				r.platform += L" or later";
			const char* lists[2] = { "except", "also" };
			for (int l = 0; l < 2; l++)
				if (const JsonValue* a = p->Find(lists[l]))
				{
					std::wstring names;
					for (size_t i = 0; i < a->arr.size(); i++)
						if (a->arr[i].type == JsonValue::t_string)
							names += (names.empty() ? L"" : L", ") + W(a->arr[i].str);
					if (names.empty())
						continue;
					if (l == 0)
						r.platform += L", except " + names;
					else
						r.platform += (r.platform.empty() ? L"" : L"; also ") + names;
				}
		}
		if (const JsonValue* h = o.Find("hardware"))
			for (size_t i = 0; i < h->arr.size(); i++)
			{
				const JsonValue& e = h->arr[i];
				std::wstring t = WStr(&e, "name");
				if (Str(&e, "use") == "optional")
					t += L" (optional)";
				if (!Str(&e, "note").empty())
					t += L": " + WStr(&e, "note");
				r.hardware += (r.hardware.empty() ? L"" : L"\n") + t;
			}

		// the modes it runs in, and the newest of them for Apply
		static const char* const modes[6] = { "N", "N80", "N80SR", "V1S", "V1H", "V2" };
		static const int values[6] = { 0x00, 0x02, 0x12, 0x20, 0x21, 0x31 };
		if (const JsonValue* m = o.Find("basicMode"))
			for (size_t i = 0; i < m->arr.size(); i++)
				for (int j = 0; j < 6; j++)
					if (m->arr[i].str == modes[j])
						r.modes |= ModeBit(values[j]);
		if ((r.modes & mode_pc8801) == mode_pc8801)
			r.modes = 0;
		for (int j = 0; j < 6; j++)
			if (r.modes & ModeBit(values[j]))
				r.basicmode = values[j];
		std::string clock = Str(&o, "cpuClock");
		r.clock = clock == "4MHz" ? 40 : clock == "8MHz" ? 80 : 0;

		static const char* const savekeys[] = { "none", "gameDisk", "userDisk", "password", "tape", "unknown" };
		static const wchar_t* const savewords[] = { L"Doesn't save", L"On the game disk itself", L"On a user disk", L"By password", L"To tape", L"" };
		r.save = Word(Str(&o, "saveMethod"), savekeys, savewords, 6);
		static const char* const protkeys[] = { "none", "intact", "removed", "unknown" };
		static const wchar_t* const protwords[] = { L"None", L"Intact in this image", L"Removed in this image", L"" };
		r.protection = Word(Str(&o, "protection"), protkeys, protwords, 4);
		static const char* const dumpkeys[] = { "verified", "unverified", "bad" };
		static const wchar_t* const dumpwords[] = { L"Verified", L"Not verified", L"Bad dump" };
		r.dump = Word(Str(&o, "dumpStatus"), dumpkeys, dumpwords, 3);
		r.launch = WStr(&o, "launchNotes");
		r.notes = WStr(&o, "notes");
		r.tape = Str(&o, "media") == "tape";

		if (const JsonValue* ds = o.Find("disks"))
		{
			bool labels = false;
			for (size_t i = 0; i < ds->arr.size(); i++)
				labels |= !Str(&ds->arr[i], "label").empty();
			for (size_t i = 0; i < ds->arr.size(); i++)
			{
				const JsonValue& e = ds->arr[i];
				Disk d;
				d.index = int(Num(&e, "index", double(i + 1)));
				d.crc32 = Hex32(Str(&e, "crc32"));
				d.size = uint32(Num(&e, "size", 0));
				d.sha1 = Lower(Str(&e, "sha1"));
				d.content = Lower(Str(&e, "contentHash"));
				// a tape's programs, and how to load them
				if (const JsonValue* tf = e.Find("tapeFiles"))
					for (size_t j = 0; j < tf->arr.size(); j++)
					{
						const JsonValue& f = tf->arr[j];
						std::wstring name = WStr(&f, "name"), t;
						if (Str(&f, "kind") == "basic")
							t = name.empty() ? L"BASIC program  (CLOAD)" : L"BASIC \x201c" + name + L"\x201d  (CLOAD\"" + name + L"\")";
						else
						{
							t = L"Machine code" + (name.empty() ? std::wstring() : L" \x201c" + name + L"\x201d");
							double start = Num(&f, "start", -1);
							if (start >= 0)
							{
								wchar_t a[16];
								swprintf(a, 16, L" at %04Xh", unsigned(start));
								t += a;
							}
							t += L"  (MON, then L)";
						}
						r.tapefiles += (r.tapefiles.empty() ? L"" : L"\n") + t;
					}
				rel->disks.push_back(d);
				if (labels)
				{
					wchar_t n[16];
					swprintf(n, 16, L"%d", d.index);
					std::wstring l = WStr(&e, "label");
					r.setlabels.push_back(l.empty() ? std::wstring(L"Disk ") + n : l);
				}
			}
			r.disks = int(ds->arr.size());
		}
		// copies of its disks that a game has saved into: found like its disks, shown as saved copies
		if (const JsonValue* ss = o.Find("savedDisks"))
			for (size_t i = 0; i < ss->arr.size(); i++)
			{
				const JsonValue& e = ss->arr[i];
				Disk d;
				d.index = int(Num(&e, "of", 0));
				d.crc32 = Hex32(Str(&e, "crc32"));
				d.size = uint32(Num(&e, "size", 0));
				d.sha1 = Lower(Str(&e, "sha1"));
				d.content = Lower(Str(&e, "contentHash"));
				d.changed = int(Num(&e, "changedSectors", 0));
				if (d.index > 0 && (d.crc32 || !d.sha1.empty()))
					rel->saved.push_back(d);
			}
	}

	std::wstring Path(const wchar_t* name = L"gamedb.json")
	{
		wchar_t p[MAX_PATH];
		DWORD n = GetModuleFileNameW(0, p, MAX_PATH);
		if (!n || n >= MAX_PATH)
			return name;
		wchar_t* s = wcsrchr(p, L'\\');
		if (s)
			s[1] = 0;
		return std::wstring(p) + name;
	}

	void Read(const std::wstring& path)
	{
		releases.clear();
		nreleases = -1;
		std::string text;
		HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0);
		if (h == INVALID_HANDLE_VALUE)
		{
			status = L"No gamedb.json in M88's folder: export one from d88scanner (File \x2192 Export for M88...)";
			return;
		}
		DWORD hi = 0, size = GetFileSize(h, &hi);
		if (!hi && size <= 256 * 1024 * 1024)
		{
			text.resize(size);
			DWORD got = 0;
			if (size && (!ReadFile(h, &text[0], size, &got, 0) || got != size))
				text.clear();
		}
		CloseHandle(h);

		JsonValue root;
		std::string err;
		if (text.empty() || !JsonValue::Parse(text.data(), text.size(), &root, &err) || !root.IsObject())
		{
			status = L"gamedb.json can't be read" + (err.empty() ? std::wstring() : L" (" + W(err) + L")");
			return;
		}
		if (Str(&root, "format") != "m88-gamedb" || Num(&root, "version", 0) != 1)
		{
			status = L"gamedb.json is of another format or version: export it again from this d88scanner";
			return;
		}
		if (const JsonValue* list = root.Find("releases"))
			for (size_t i = 0; i < list->arr.size(); i++)
			{
				Release rel;
				Fill(list->arr[i], &rel);
				releases.push_back(rel);
			}
		nreleases = int(releases.size());
		wchar_t s[96];
		swprintf(s, 96, nreleases == 1 ? L"gamedb.json: 1 release" : L"gamedb.json: %d releases", nreleases);
		status = s;
	}

	// -----------------------------------------------------------------------
	//	gamedb-saved.json: the disks of gamedb.json that games have saved into, as they are now
	//
	struct SavedHash
	{
		std::string sha1, content;
		bool Is(const Key& k) const
		{
			return (!sha1.empty() && sha1 == k.sha1) || (!content.empty() && content == k.content);
		}
	};
	struct SavedDisk
	{
		std::string title, file;		// UTF-8, for a reader of the file (file also tells copies of a disk apart)
		Key origin;						// the disk of gamedb.json it was (its hashes)
		std::vector<SavedHash> hashes;	// what it has become, the last first
	};
	enum { maxhashes = 8 };
	std::vector<SavedDisk> saveddisks;
	bool savedbad = false;				// the file is there but can't be read: it isn't written over
	bool savedloaded = false, savedthere = false;
	FILETIME savedtime;
	uint32 savedsize = 0;
	DWORD savedcheck = 0;

	bool ReadText(const std::wstring& path, std::string* text)
	{
		HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0);
		if (h == INVALID_HANDLE_VALUE)
			return false;
		DWORD hi = 0, size = GetFileSize(h, &hi), got = 0;
		bool ok = !hi && size <= 64 * 1024 * 1024;
		if (ok)
		{
			text->resize(size);
			ok = !size || (ReadFile(h, &(*text)[0], size, &got, 0) && got == size);
		}
		CloseHandle(h);
		return ok;
	}

	void LoadSaved(bool now)
	{
		DWORD t = GetTickCount();
		if (!now && savedloaded && t - savedcheck < 1000)
			return;
		savedcheck = t;
		std::wstring path = Path(L"gamedb-saved.json");
		WIN32_FILE_ATTRIBUTE_DATA fa;
		bool there = GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fa) != 0;
		if (savedloaded && there == savedthere && (!there || (!CompareFileTime(&fa.ftLastWriteTime, &savedtime) && fa.nFileSizeLow == savedsize)))
			return;
		savedloaded = true, savedthere = there, savedbad = false;
		saveddisks.clear();
		if (!there)
			return;
		savedtime = fa.ftLastWriteTime, savedsize = fa.nFileSizeLow;
		std::string text, err;
		JsonValue root;
		if (!ReadText(path, &text) || !JsonValue::Parse(text.data(), text.size(), &root, &err) || !root.IsObject()
			|| Str(&root, "format") != "m88-gamedb-saved" || Num(&root, "version", 0) != 1)
		{
			savedbad = true;
			return;
		}
		if (const JsonValue* list = root.Find("disks"))
			for (const JsonValue& e : list->arr)
			{
				SavedDisk s;
				s.title = Str(&e, "title"), s.file = Str(&e, "file");
				const JsonValue* o = e.Find("original");
				s.origin.crc32 = Hex32(Str(o, "crc32")), s.origin.size = uint32(Num(o, "size", 0));
				s.origin.sha1 = Lower(Str(o, "sha1")), s.origin.content = Lower(Str(o, "contentHash"));
				if (const JsonValue* hs = e.Find("saved"))
					for (const JsonValue& h : hs->arr)
					{
						SavedHash x;
						x.sha1 = Lower(Str(&h, "sha1")), x.content = Lower(Str(&h, "contentHash"));
						s.hashes.push_back(x);
					}
				saveddisks.push_back(s);
			}
	}

	std::string Quote(const std::string& s)
	{
		std::string r = "\"";
		for (char c : s)
		{
			if (c == '"' || c == '\\')
				r += '\\', r += c;
			else if ((unsigned char) c < 0x20)
				r += ' ';
			else
				r += c;
		}
		return r + "\"";
	}

	std::string U8(const std::wstring& w)
	{
		if (w.empty())
			return std::string();
		int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), 0, 0, 0, 0);
		std::string s(n, '\0');
		WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], n, 0, 0);
		return s;
	}

	// written beside it first, then put in its place, so a failure leaves the old file whole
	bool WriteSaved()
	{
		std::string t = "{\r\n  \"format\": \"m88-gamedb-saved\",\r\n  \"version\": 1,\r\n"
			"  \"note\": \"Written by M88-Custom: disks of gamedb.json that games have saved into, so Game info still knows them. No game data is in here.\",\r\n"
			"  \"disks\": [";
		for (size_t i = 0; i < saveddisks.size(); i++)
		{
			const SavedDisk& s = saveddisks[i];
			char b[64];
			wsprintfA(b, "\"crc32\": \"%08x\", \"size\": %u", s.origin.crc32, s.origin.size);
			t += std::string(i ? "," : "") + "\r\n    {\r\n      \"title\": " + Quote(s.title) + ",\r\n      \"file\": " + Quote(s.file)
				+ ",\r\n      \"original\": { " + b + ", \"sha1\": " + Quote(s.origin.sha1) + ", \"contentHash\": " + Quote(s.origin.content)
				+ " },\r\n      \"saved\": [";
			for (size_t j = 0; j < s.hashes.size(); j++)
				t += std::string(j ? "," : "") + "\r\n        { \"sha1\": " + Quote(s.hashes[j].sha1) + ", \"contentHash\": " + Quote(s.hashes[j].content) + " }";
			t += "\r\n      ]\r\n    }";
		}
		t += "\r\n  ]\r\n}\r\n";
		std::wstring path = Path(L"gamedb-saved.json"), tmp = path + L".tmp";
		HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
		if (h == INVALID_HANDLE_VALUE)
			return false;
		DWORD put = 0;
		bool ok = WriteFile(h, t.data(), DWORD(t.size()), &put, 0) && put == t.size();
		CloseHandle(h);
		ok = ok && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
		if (!ok)
			DeleteFileW(tmp.c_str());
		return ok;
	}

	// reads gamedb.json when it has changed since (looked at once a second at most)
	void Load()
	{
		DWORD now = GetTickCount();
		if (checked && now - lastcheck < 1000)
			return;
		checked = true, lastcheck = now;
		std::wstring path = Path();
		WIN32_FILE_ATTRIBUTE_DATA fa;
		bool there = GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fa) != 0;
		if (loaded && there == filethere && (!there || (!CompareFileTime(&fa.ftLastWriteTime, &filetime) && fa.nFileSizeLow == filesize)))
			return;
		loaded = true, filethere = there;
		if (there)
			filetime = fa.ftLastWriteTime, filesize = fa.nFileSizeLow;
		Read(path);
	}
}

int Releases()
{
	Load();
	return nreleases;
}

std::wstring Status()
{
	Load();
	return status;
}

// ---------------------------------------------------------------------------
//	Samples
//
// the three-disk adventure: the disk in the drive is disk index + 1 of the set
static void Adventure(int index, Record* r)
{
	static const wchar_t* const labels[3] = { L"A: プログラム", L"B: シナリオ 1", L"C: シナリオ 2" };
	r->title = L"サンプル・アドベンチャー 星の記憶";
	r->reading = L"Sample Adventure: Hoshi no Kioku";
	r->publisher = L"サンプルソフト";
	r->developer = L"スタジオ見本";
	r->year = L"1986";
	r->genre = L"Adventure";
	r->price = L"\x00a5" L"7,800";
	r->disks = 3;
	r->diskno = index % 3 + 1;
	r->setlabels.assign(labels, labels + 3);
	r->platform = L"PC-8801mkII SR or later";
	r->hardware = L"OPN (YM2203)";
	r->modes = mode_v2;
	r->basicmode = 0x31;		// V2
	r->clock = 0;
	r->save = L"On the game disk itself";
	r->launch = L"Disk A in drive 1, disk B in drive 2, then reset. It asks for disk C later.";
	r->notes = L"The music test is on the title screen: press M.";
	r->protection = L"None";
	r->dump = L"Verified";
}

static void Shooter(Record* r)
{
	r->title = L"見本シューティング";
	r->reading = L"Mihon Shooting";
	r->publisher = L"サンプルソフト";
	r->year = L"1984";
	r->genre = L"Shooting";
	r->disks = 1;
	r->diskno = 1;
	r->platform = L"PC-8801 or later";
	r->modes = mode_v1s;
	r->basicmode = 0x20;		// V1S
	r->clock = 40;				// 4 MHz
	r->save = L"Doesn't save";
	r->launch = L"V1S mode at 4 MHz: in V2 it runs too fast to play.";
	r->protection = L"Intact in this image";
	r->dump = L"Verified";
}

// ---------------------------------------------------------------------------
//	Lookup
//
// a disk in gamedb.json itself
static Match FindListed(const Key& k, const Release** release, const Disk** which)
{
	if (!k.size)
		return m_none;
	Load();
	// the same bytes: CRC32 and size, and SHA-1 when both sides know it
	const Release* found = 0;
	const Disk* disk = 0;
	Match m = m_none;
	for (size_t i = 0; i < releases.size() && !found; i++)
		for (size_t j = 0; j < releases[i].disks.size(); j++)
		{
			const Disk& d = releases[i].disks[j];
			if (SameBytes(d, k))
			{
				found = &releases[i], disk = &d, m = m_exact;
				break;
			}
		}
	// the same contents under another header
	if (!found && !k.content.empty())
		for (size_t i = 0; i < releases.size() && !found; i++)
			for (size_t j = 0; j < releases[i].disks.size(); j++)
			{
				const Disk& d = releases[i].disks[j];
				if (d.content == k.content)
				{
					found = &releases[i], disk = &d, m = m_header;
					break;
				}
			}
	// a copy of a release's disk that a game has saved into: the same bytes, then the same contents
	for (int pass = 0; pass < 2 && !found; pass++)
		for (size_t i = 0; i < releases.size() && !found; i++)
			for (size_t j = 0; j < releases[i].saved.size(); j++)
			{
				const Disk& d = releases[i].saved[j];
				if (pass == 0 ? SameBytes(d, k) : !k.content.empty() && d.content == k.content)
				{
					found = &releases[i], disk = &d, m = m_saved;
					break;
				}
			}
	*release = found, *which = disk;
	return m;
}

// a disk in gamedb.json, or one that was before a game saved into it
static Match Find(const Key& k, const Release** release, const Disk** which)
{
	Match m = FindListed(k, release, which);
	if (m != m_none)
		return m;
	LoadSaved(false);
	for (const SavedDisk& s : saveddisks)
		for (const SavedHash& h : s.hashes)
			if (h.Is(k) && FindListed(s.origin, release, which) != m_none)
			{
				static Disk now;			// its count of changed sectors isn't known
				now = **which, now.changed = 0;
				*which = &now;
				return m_saved;
			}
	if (k.osize)
	{
		Key o;
		o.crc32 = k.ocrc32, o.size = k.osize, o.sha1 = k.osha1, o.content = k.ocontent;
		if (FindListed(o, release, which) != m_none)
		{
			static Disk now;
			now = **which, now.changed = 0;
			*which = &now;
			return m_saved;
		}
	}
	return m_none;
}

bool Known(const Key& k)
{
	const Release* r;
	const Disk* d;
	return Find(k, &r, &d) != m_none;
}

Noted Remember(const Key& before, const Key& after)
{
	const Release* rel;
	const Disk* disk;
	if (after.sha1.empty() || after.sha1 == before.sha1 || (!after.content.empty() && after.content == before.content))
		return n_no;
	if (Find(before, &rel, &disk) == m_none)
		return n_no;
	SavedDisk s;
	s.origin.crc32 = disk->crc32, s.origin.size = disk->size, s.origin.sha1 = disk->sha1, s.origin.content = disk->content;
	s.title = U8(rel->rec.title), s.file = SjisToUtf8(after.file.c_str());
	if (FindListed(after, &rel, &disk) != m_none)
		return n_no;							// gamedb.json has it as it is now (the save was undone, say)
	LoadSaved(true);							// as another M88 may have left it
	if (savedbad)
		return n_failed;
	// the same disk under the same file name is one entry
	SavedDisk* e = 0;
	for (SavedDisk& x : saveddisks)
		if (x.file == s.file && x.origin.sha1 == s.origin.sha1 && x.origin.crc32 == s.origin.crc32 && x.origin.size == s.origin.size)
			e = &x;
	if (!e)
		saveddisks.push_back(s), e = &saveddisks.back();
	e->title = s.title;
	for (size_t i = e->hashes.size(); i-- > 0; )
		if (e->hashes[i].Is(after))
			e->hashes.erase(e->hashes.begin() + i);
	SavedHash h;
	h.sha1 = after.sha1, h.content = after.content;
	e->hashes.insert(e->hashes.begin(), h);
	if (e->hashes.size() > maxhashes)
		e->hashes.resize(maxhashes);
	bool ok = WriteSaved();
	savedloaded = false;						// read again: what the file really holds
	return ok ? n_done : n_failed;
}

Match Lookup(const Key& k, bool empty, Record* r)
{
	*r = Record();
	switch (mock)
	{
	case mock_off:
		break;
	case mock_exact:
		Adventure(k.index, r);
		return m_exact;
	case mock_header:			// disk A (index 0) has another header; the rest are as the database has them
		Adventure(k.index, r);
		return k.index % 3 == 0 ? m_header : m_exact;
	case mock_saved:			// disk A has been saved into
		Adventure(k.index, r);
		if (k.index % 3)
			return m_exact;
		r->savedof = L"Disk A of this release: 12 sectors differ (the save data)";
		return m_saved;
	case mock_settings:			// one disk: only the first disk of an image is it
		if (empty || k.index > 0)
			return m_none;
		Shooter(r);
		return m_exact;
	default:
		return m_none;
	}

	if (empty || !k.size)
		return m_none;
	const Release* found = 0;
	const Disk* disk = 0;
	Match m = Find(k, &found, &disk);
	if (m == m_none)
		return m_none;
	*r = found->rec;
	r->diskno = disk->index;
	if (m == m_saved)
	{
		wchar_t n[16];
		swprintf(n, 16, L"%d", disk->index);
		size_t at = size_t(disk->index - 1);
		std::wstring which = at < r->setlabels.size() ? r->setlabels[at] : std::wstring(L"Disk ") + n;
		r->savedof = which + L" of this release";
		if (disk->changed > 0)
		{
			wchar_t c[48];
			swprintf(c, 48, disk->changed == 1 ? L": %d sector differs" : L": %d sectors differ", disk->changed);
			r->savedof += c;
		}
		r->savedof += L" (the save data)";
	}
	return m;
}

}
