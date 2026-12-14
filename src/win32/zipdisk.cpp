// ---------------------------------------------------------------------------
//	m88-custom: disk and tape images in zip and 7z archives (see zipdisk.h)
// ---------------------------------------------------------------------------

#include "headers.h"
#include <mbstring.h>
#include <algorithm>
#include "zipdisk.h"
#include "sevenzip.h"
#include "zlib/zlib.h"

extern char m88dir[MAX_PATH];

namespace ZipDisk
{

#ifndef SORT_DIGITSASNUMBERS
#define SORT_DIGITSASNUMBERS 0x00000008
#endif

static const char manifestname[] = "m88zip.ini";

// ---------------------------------------------------------------------------
//	helpers

static uint32 Get16(const uint8* p) { return p[0] | (p[1] << 8); }
static uint32 Get32(const uint8* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32(p[3]) << 24); }

static bool HasExt(const std::string& name, const char* ext)
{
	size_t n = strlen(ext);
	return name.size() > n && !_stricmp(name.c_str() + name.size() - n, ext);
}

static bool Is7z(const char* path)
{
	return path && HasExt(path, ".7z");
}

bool IsArchive(const char* path)
{
	return path && (HasExt(path, ".zip") || HasExt(path, ".7z"));
}

static bool IsDiskName(const std::string& name)
{
	return HasExt(name, ".d88") || HasExt(name, ".fdx");
}

static bool IsTapeName(const std::string& name)
{
	return HasExt(name, ".t88") || HasExt(name, ".cmt");
}

// a memory image (X88000's .n80): read straight from the zip, never copied to the working folder
static bool IsMemoryName(const std::string& name)
{
	return HasExt(name, ".n80");
}

static bool FileExists(const std::string& path)
{
	DWORD a = GetFileAttributes(path.c_str());
	return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static bool ReadAll(const std::string& path, std::vector<uint8>& data, bool exclusive = false)
{
	HANDLE h = CreateFile(path.c_str(), GENERIC_READ, exclusive ? 0 : FILE_SHARE_READ | FILE_SHARE_WRITE,
		0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
	if (h == INVALID_HANDLE_VALUE)
		return false;
	LARGE_INTEGER size;
	bool ok = GetFileSizeEx(h, &size) && size.QuadPart < 0x10000000;
	if (ok)
	{
		data.resize(size_t(size.QuadPart));
		DWORD got = 0;
		ok = data.empty() || (ReadFile(h, &data[0], DWORD(data.size()), &got, 0) && got == data.size());
	}
	CloseHandle(h);
	return ok;
}

static bool WriteAll(const std::string& path, const uint8* data, size_t size)
{
	HANDLE h = CreateFile(path.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
	if (h == INVALID_HANDLE_VALUE)
		return false;
	DWORD put = 0;
	bool ok = !size || (WriteFile(h, data, DWORD(size), &put, 0) && put == size);
	CloseHandle(h);
	if (!ok)
		DeleteFile(path.c_str());
	return ok;
}

static uint32 Crc(const uint8* data, size_t size)
{
	return uint32(crc32(crc32(0, 0, 0), data, uInt(size)));
}

// A name made safe for a file name: the folder part dropped, characters Windows refuses replaced,
// and cut to at most max bytes without splitting a double-byte character
static std::string SafeName(const std::string& in, size_t max)
{
	std::string out;
	for (size_t i = 0; i < in.size(); i++)
	{
		uint8 c = uint8(in[i]);
		if (IsDBCSLeadByte(c) && i + 1 < in.size())
		{
			if (out.size() + 2 > max)
				break;
			out += in[i];
			out += in[++i];
			continue;
		}
		if (out.size() + 1 > max)
			break;
		out += (c < 0x20 || strchr("\\/:*?\"<>|", c)) ? '_' : char(c);
	}
	while (!out.empty() && (out[out.size() - 1] == ' ' || out[out.size() - 1] == '.'))
		out.erase(out.size() - 1);
	return out.empty() ? "disk" : out;
}

// The part after the last '/' of a name in an archive (lead bytes skipped, so a trail byte of 0x5c is safe)
static std::string BaseName(const std::string& in)
{
	size_t start = 0;
	for (size_t i = 0; i < in.size(); i++)
	{
		if (IsDBCSLeadByte(uint8(in[i])))
			i++;
		else if (in[i] == '/' || in[i] == '\\')
			start = i + 1;
	}
	return in.substr(start);
}

// Names in order with numbers compared as numbers (Disk 2 before Disk 10)
// (the names without their extensions, so "Game.d88" comes before "Game A.d88")
static bool NameLess(const std::string& x, const std::string& y)
{
	std::string a = x.substr(0, x.rfind('.')), b = y.substr(0, y.rfind('.'));
	int r = CompareString(LOCALE_USER_DEFAULT, NORM_IGNORECASE | SORT_DIGITSASNUMBERS, a.c_str(), -1, b.c_str(), -1);
	if (!r)
		r = CompareString(LOCALE_USER_DEFAULT, NORM_IGNORECASE, a.c_str(), -1, b.c_str(), -1);
	return r == CSTR_EQUAL ? _stricmp(x.c_str(), y.c_str()) < 0 : r == CSTR_LESS_THAN;
}

static std::string Saves()
{
	return std::string(m88dir) + "Saves";
}

// ---------------------------------------------------------------------------
//	reading the archive

struct Entry
{
	std::string name;		// the working copy's file name
	uint32 crc, usize;
	bool tape;
	bool memory;			// a memory image (.n80)
	// zip
	uint32 csize, offset;
	int method;
	// 7z
	SevenZip::Item item;
};

// An archive opened for reading: a zip is read whole into memory, a 7z through the SDK
struct Source
{
	bool sevenzip;
	std::vector<uint8> zip;
	SevenZip::Archive archive;
};

static const char* SevenZipError(SevenZip::Result r)
{
	switch (r)
	{
	case SevenZip::notarchive:	return "7z ファイルとして読めません";
	case SevenZip::unsupported:	return "この 7z の圧縮方式 (または暗号化) には対応していません";
	case SevenZip::toolarge:	return "7z の固めたブロックが大きすぎます (256 MB まで)。書庫を展開してから開いてください";
	case SevenZip::nomemory:	return "7z を展開するメモリーが足りません";
	case SevenZip::readerror:	return "7z を読めません";
	default:					return "7z の中身が壊れています";
	}
}

// Takes an entry if it is a disk or tape image; false if it is neither
static bool TakeName(const std::string& raw, Entry& e)
{
	e.name = BaseName(raw);
	if (e.name.empty() || !(IsDiskName(e.name) || IsTapeName(e.name) || IsMemoryName(e.name)))
		return false;
	e.tape = IsTapeName(e.name);
	e.memory = IsMemoryName(e.name);
	e.name = SafeName(e.name, 100);
	return true;
}

// any: every file, by its whole name in the zip, an encrypted one or one in a method we lack left out (ReadFiles)
static bool ReadZipDirectory(const std::vector<uint8>& z, std::vector<Entry>& list, std::string& error, bool any = false)
{
	size_t n = z.size();
	size_t eocd = 0;
	bool found = false;
	for (size_t i = n >= 22 ? n - 22 : 0; n >= 22 && i + 65557 >= n; i--)
	{
		if (Get32(&z[i]) == 0x06054b50)
		{
			eocd = i, found = true;
			break;
		}
		if (!i)
			break;
	}
	if (!found)
	{
		error = "zip ファイルとして読めません";
		return false;
	}
	uint32 count = Get16(&z[eocd + 10]);
	uint32 pos = Get32(&z[eocd + 16]);
	uint32 cdsize = Get32(&z[eocd + 12]);
	if (count == 0xffff || pos == 0xffffffff)
	{
		error = "zip64 形式の zip には対応していません";
		return false;
	}
	// m88-custom: data in front of the zip (a MacBinary header, a self-extractor's code) moves every
	// offset by its length; the directory ends where the end record starts, so the length is found
	// from there, as 7-Zip and Info-ZIP do
	uint32 shift = 0;
	if (size_t(pos) + cdsize < eocd)
		shift = uint32(eocd - cdsize - pos);
	pos += shift;
	for (uint32 k = 0; k < count; k++)
	{
		if (pos + 46 > n || Get32(&z[pos]) != 0x02014b50)
		{
			error = "zip の目次が壊れています";
			return false;
		}
		const uint8* c = &z[pos];
		uint32 flags = Get16(c + 8), nlen = Get16(c + 28), xlen = Get16(c + 30), clen = Get16(c + 32);
		if (pos + 46 + nlen > n)
		{
			error = "zip の目次が壊れています";
			return false;
		}
		std::string raw((const char*) c + 46, nlen);
		if (flags & 0x800)
		{
			// a UTF-8 name: to the ANSI code page (Shift-JIS)
			wchar_t w[MAX_PATH];
			char a[MAX_PATH * 2];
			int wl = MultiByteToWideChar(CP_UTF8, 0, raw.c_str(), int(raw.size()), w, MAX_PATH - 1);
			int al = WideCharToMultiByte(CP_ACP, 0, w, wl, a, sizeof(a) - 1, 0, 0);
			raw.assign(a, al);
		}
		Entry e;
		e.method = Get16(c + 10);
		e.crc = Get32(c + 16);
		e.csize = Get32(c + 20);
		e.usize = Get32(c + 24);
		e.offset = Get32(c + 42) + shift;
		pos += 46 + nlen + xlen + clen;
		if (any)
		{
			if (raw.empty() || raw.back() == '/' || (flags & 1) || (e.method != 0 && e.method != 8) || e.usize >= 0x10000000)
				continue;
			e.name = raw, e.tape = e.memory = false;
			list.push_back(e);
			continue;
		}
		if (!TakeName(raw, e))
			continue;
		if (flags & 1)
		{
			error = "暗号化された zip には対応していません";
			return false;
		}
		if (e.method != 0 && e.method != 8)
		{
			char buf[96];
			wsprintf(buf, "この zip の圧縮方式 (%d) には対応していません", e.method);
			error = buf;
			return false;
		}
		list.push_back(e);
	}
	return true;
}

static bool Read7zDirectory(SevenZip::Archive& a, std::vector<Entry>& list, std::string& error)
{
	const std::vector<SevenZip::Item>& items = a.Items();
	for (size_t i = 0; i < items.size(); i++)
	{
		Entry e;
		if (!TakeName(items[i].name, e))
			continue;
		if (items[i].size >= 0x10000000)
		{
			error = "7z の中のファイルが大きすぎます: " + e.name;
			return false;
		}
		e.item = items[i];
		e.usize = uint32(items[i].size);
		e.crc = items[i].crc;
		if (!items[i].hascrc)
		{
			// an archive made without CRCs: the CRC is needed for the key and the manifest
			std::vector<uint8> data;
			SevenZip::Result r = a.Extract(items[i], data);
			if (r != SevenZip::ok)
			{
				error = std::string(SevenZipError(r)) + ": " + e.name;
				return false;
			}
			e.crc = Crc(data.empty() ? 0 : &data[0], data.size());
		}
		list.push_back(e);
	}
	return true;
}

// Reads the list of disk and tape images; the same name twice (in two folders of the archive) gets a
// number, and the list is put in name order
static bool ReadDirectory(const char* path, Source& src, std::vector<Entry>& list, std::string& error)
{
	src.sevenzip = Is7z(path);
	if (src.sevenzip)
	{
		SevenZip::Result r = src.archive.Open(path);
		if (r == SevenZip::cantopen)
		{
			error = std::string("7z を開けません: ") + path;
			return false;
		}
		if (r != SevenZip::ok)
		{
			error = SevenZipError(r);
			return false;
		}
		if (!Read7zDirectory(src.archive, list, error))
			return false;
	}
	else
	{
		if (!ReadAll(path, src.zip))
		{
			error = std::string("zip を開けません: ") + path;
			return false;
		}
		if (!ReadZipDirectory(src.zip, list, error))
			return false;
	}
	if (list.empty())
	{
		error = std::string(src.sevenzip ? "7z" : "zip")
			+ " の中にディスクイメージ (.d88, .fdx) もテープイメージ (.t88, .cmt) もありません";
		return false;
	}
	for (size_t i = 1; i < list.size(); i++)
	{
		std::string base = list[i].name;
		for (int dup = 2; std::any_of(list.begin(), list.begin() + i,
			[&](const Entry& o) { return !_stricmp(o.name.c_str(), list[i].name.c_str()); }); dup++)
		{
			char num[16];
			wsprintf(num, " (%d)", dup);
			size_t dot = base.rfind('.');
			list[i].name = base.substr(0, dot) + num + base.substr(dot);
		}
	}
	std::sort(list.begin(), list.end(), [](const Entry& a, const Entry& b) { return NameLess(a.name, b.name); });
	return true;
}

static bool ExtractData(Source& src, const Entry& e, std::vector<uint8>& out, std::string& error)
{
	const char* kind = src.sevenzip ? "7z" : "zip";
	out.clear();
	if (src.sevenzip)
	{
		SevenZip::Result r = src.archive.Extract(e.item, out);
		if (r != SevenZip::ok)
		{
			error = std::string(SevenZipError(r)) + ": " + e.name;
			return false;
		}
		if (out.size() != e.usize)
		{
			error = std::string("7z から取り出せません: ") + e.name;
			return false;
		}
	}
	else
	{
		const std::vector<uint8>& z = src.zip;
		error = "zip から取り出せません: " + e.name;
		if (size_t(e.offset) + 30 > z.size() || Get32(&z[e.offset]) != 0x04034b50)
			return false;
		size_t data = size_t(e.offset) + 30 + Get16(&z[e.offset + 26]) + Get16(&z[e.offset + 28]);
		if (data + e.csize > z.size() || e.usize > 0x10000000)
			return false;
		out.resize(e.usize);
		if (e.method == 0)
		{
			if (e.csize != e.usize)
				return false;
			if (e.usize)
				memcpy(&out[0], &z[data], e.usize);
		}
		else
		{
			uint8 dummy;
			z_stream zs;
			memset(&zs, 0, sizeof(zs));
			if (inflateInit2(&zs, -MAX_WBITS) != Z_OK)
				return false;
			zs.next_in = const_cast<Bytef*>(&z[data]);
			zs.avail_in = e.csize;
			zs.next_out = e.usize ? &out[0] : &dummy;
			zs.avail_out = e.usize;
			int r = inflate(&zs, Z_FINISH);
			bool ok = r == Z_STREAM_END && zs.total_out == e.usize;
			inflateEnd(&zs);
			if (!ok)
				return false;
		}
	}
	if (Crc(out.empty() ? 0 : &out[0], out.size()) != e.crc)
	{
		error = std::string(kind) + " の中身が壊れています (CRC が合いません): " + e.name;
		return false;
	}
	return true;
}

static bool Extract(Source& src, const Entry& e, const std::string& path, std::string& error)
{
	std::vector<uint8> out;
	if (!ExtractData(src, e, out, error))
		return false;
	if (!WriteAll(path, out.empty() ? 0 : &out[0], out.size()))
	{
		error = "作業用のコピーを書き込めません: " + path;
		return false;
	}
	return true;
}

// ---------------------------------------------------------------------------
//	the working folder

static std::string Manifest(const std::string& folder)
{
	return folder + "\\" + manifestname;
}

static std::vector<std::pair<std::string, uint32> > ManifestFiles(const std::string& folder)
{
	std::vector<std::pair<std::string, uint32> > files;
	std::string ini = Manifest(folder);
	int count = GetPrivateProfileInt("Files", "Count", 0, ini.c_str());
	for (int i = 1; i <= count && i < 1000; i++)
	{
		char key[32], name[MAX_PATH], crc[32];
		wsprintf(key, "File%d", i);
		GetPrivateProfileString("Files", key, "", name, MAX_PATH, ini.c_str());
		wsprintf(key, "CRC%d", i);
		GetPrivateProfileString("Files", key, "", crc, sizeof(crc), ini.c_str());
		if (name[0])
			files.push_back(std::make_pair(std::string(name), uint32(strtoul(crc, 0, 16))));
	}
	return files;
}

// The titles of the images in a disk image file, one per image (a .d88 can hold several, one after
// another, each with its size at 1ch). Empty when the file cannot be read: M88 keeps a writable
// image open with no sharing, so this is done when the archive is opened and kept in m88zip.ini
static std::vector<std::string> ImageTitles(const std::string& file)
{
	std::vector<std::string> names;
	std::vector<uint8> data;
	if (!ReadAll(file, data))
		return names;
	if (HasExt(file, ".d88"))
	{
		for (size_t pos = 0; pos + 0x2b0 <= data.size() && names.size() < 64; )
		{
			uint32 size = Get32(&data[pos + 0x1c]);
			char name[18];
			memcpy(name, &data[pos], 17);
			name[17] = 0;
			names.push_back(name[0] ? SafeName(name, 17) : "");
			if (size < 0x2b0 || pos + size > data.size())
				break;
			pos += size;
		}
	}
	if (names.empty())
		names.push_back("");
	return names;
}

// The titles m88zip.ini keeps for its i-th file (from 1); empty when it has none
static std::vector<std::string> ManifestTitles(const std::string& ini, int i)
{
	std::vector<std::string> names;
	char key[32], title[64];
	wsprintf(key, "Images%d", i);
	int n = GetPrivateProfileInt("Files", key, 0, ini.c_str());
	for (int k = 0; k < n && k < 64; k++)
	{
		wsprintf(key, "Title%d_%d", i, k + 1);
		GetPrivateProfileString("Files", key, "", title, sizeof(title), ini.c_str());
		names.push_back(title);
	}
	return names;
}

// m88-custom: every file wanted, read into memory (zipdisk.h)
bool ReadFiles(const char* archive, const std::function<bool(const std::string&, unsigned __int64)>& want,
	const std::function<bool(const std::string&, const std::vector<unsigned char>&)>& got, std::string& error)
{
	Source src;
	src.sevenzip = Is7z(archive);
	std::vector<uint8> data;
	if (src.sevenzip)
	{
		SevenZip::Result r = src.archive.Open(archive);
		if (r != SevenZip::ok)
		{
			error = r == SevenZip::cantopen ? std::string("7z can't be opened") : std::string(SevenZipError(r));
			return false;
		}
		for (const SevenZip::Item& it : src.archive.Items())
		{
			if (it.size >= 0x10000000 || !want(it.name, it.size))
				continue;
			r = src.archive.Extract(it, data);
			if (r != SevenZip::ok)
			{
				error = std::string(SevenZipError(r)) + ": " + it.name;
				return false;
			}
			if (!got(it.name, data))
				return true;
		}
		return true;
	}
	if (!ReadAll(archive, src.zip))
	{
		error = "zip can't be opened";
		return false;
	}
	std::vector<Entry> list;
	if (!ReadZipDirectory(src.zip, list, error, true))
		return false;
	for (const Entry& e : list)
	{
		if (!want(e.name, e.usize))
			continue;
		if (!ExtractData(src, e, data, error))
			return false;
		if (!got(e.name, data))
			return true;
	}
	return true;
}

bool Peek(const char* archive, int& disks, int& tapes, std::string& error)
{
	int memories;
	return Peek(archive, disks, tapes, memories, error);
}

bool Peek(const char* archive, int& disks, int& tapes, int& memories, std::string& error)
{
	disks = tapes = memories = 0;
	Source src;
	std::vector<Entry> list;
	if (!ReadDirectory(archive, src, list, error))
		return false;
	for (size_t i = 0; i < list.size(); i++)
		(list[i].memory ? memories : list[i].tape ? tapes : disks)++;
	return true;
}

bool ReadMemoryImage(const char* archive, std::vector<unsigned char>& data, std::string& name, std::string& error)
{
	Source src;
	std::vector<Entry> list;
	if (!ReadDirectory(archive, src, list, error))
		return false;
	for (size_t i = 0; i < list.size(); i++)
	{
		if (!list[i].memory)
			continue;
		name = list[i].name;
		return ExtractData(src, list[i], data, error);
	}
	error = "No memory image (.n80) in this archive";
	return false;
}

bool Open(const char* zip, std::string& folder, std::vector<std::string>& files, std::string& error)
{
	char full[MAX_PATH];
	if (!GetFullPathName(zip, MAX_PATH, full, 0))
		strcpy_s(full, MAX_PATH, zip);
	Source src;
	std::vector<Entry> list;
	if (!ReadDirectory(full, src, list, error))
		return false;
	// memory images are read from the zip when they are loaded (ReadMemoryImage), never copied
	list.erase(std::remove_if(list.begin(), list.end(), [](const Entry& e) { return e.memory; }), list.end());
	if (list.empty())
	{
		error = "No disk images (.d88, .fdx) or tape images (.t88, .cmt) in this archive";
		return false;
	}

	// the key: the disk images' CRC32s and sizes, in order of CRC (the tape images' when there are no
	// disks, so the key of an archive with disks is the same as before tapes were taken too)
	bool hasdisk = std::any_of(list.begin(), list.end(), [](const Entry& e) { return !e.tape; });
	std::vector<std::pair<uint32, uint32> > pairs;
	for (size_t i = 0; i < list.size(); i++)
		if (list[i].tape != hasdisk)
			pairs.push_back(std::make_pair(list[i].crc, list[i].usize));
	std::sort(pairs.begin(), pairs.end());
	char key[16];
	wsprintf(key, "%08X", Crc((const uint8*) &pairs[0], pairs.size() * sizeof(pairs[0])));

	// the folder with that key, whatever the archive is called now; else a new one named after it
	std::string saves = Saves();
	CreateDirectory(saves.c_str(), 0);
	folder.clear();
	WIN32_FIND_DATA fd;
	HANDLE hf = FindFirstFile((saves + "\\* [" + key + "]").c_str(), &fd);
	if (hf != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			{
				folder = saves + "\\" + fd.cFileName;
				break;
			}
		} while (FindNextFile(hf, &fd));
		FindClose(hf);
	}
	bool made = false;
	if (folder.empty())
	{
		std::string title = BaseName(full);
		title = title.substr(0, title.rfind('.'));		// without .zip / .7z
		folder = saves + "\\" + SafeName(title, 120) + " [" + key + "]";
		if (!CreateDirectory(folder.c_str(), 0))
		{
			error = "作業用のフォルダーを作れません: " + folder;
			return false;
		}
		made = true;
	}

	// copy what is not there yet; a copy that is there may hold the game's saves and is kept
	files.clear();
	std::vector<std::string> added;
	for (size_t i = 0; i < list.size(); i++)
	{
		std::string path = folder + "\\" + list[i].name;
		if (!FileExists(path))
		{
			if (!Extract(src, list[i], path, error))
			{
				// the copies made just now are taken away again, and the folder if it was new
				for (size_t j = 0; j < added.size(); j++)
					DeleteFile(added[j].c_str());
				if (made)
					RemoveDirectory(folder.c_str());
				return false;
			}
			added.push_back(path);
		}
		files.push_back(path);
	}

	std::string ini = Manifest(folder);
	// the image titles: read from the copies, or kept from before for a copy that is in use
	std::vector<std::vector<std::string> > titles(list.size());
	std::vector<std::pair<std::string, uint32> > old = ManifestFiles(folder);
	for (size_t i = 0; i < list.size(); i++)
	{
		if (list[i].tape)
			continue;
		titles[i] = ImageTitles(files[i]);
		for (size_t j = 0; j < old.size() && titles[i].empty(); j++)
			if (!_stricmp(old[j].first.c_str(), list[i].name.c_str()))
				titles[i] = ManifestTitles(ini, int(j + 1));
	}
	WritePrivateProfileString("Zip", "Path", full, ini.c_str());
	WritePrivateProfileString("Zip", "Key", key, ini.c_str());
	WritePrivateProfileString("Files", 0, 0, ini.c_str());		// the list is written again
	char k[32], v[32];
	wsprintf(v, "%d", int(list.size()));
	WritePrivateProfileString("Files", "Count", v, ini.c_str());
	for (size_t i = 0; i < list.size(); i++)
	{
		wsprintf(k, "File%d", int(i + 1));
		WritePrivateProfileString("Files", k, list[i].name.c_str(), ini.c_str());
		wsprintf(k, "CRC%d", int(i + 1));
		wsprintf(v, "%08X", list[i].crc);
		WritePrivateProfileString("Files", k, v, ini.c_str());
		if (!titles[i].empty())
		{
			wsprintf(k, "Images%d", int(i + 1));
			wsprintf(v, "%d", int(titles[i].size()));
			WritePrivateProfileString("Files", k, v, ini.c_str());
			for (size_t t = 0; t < titles[i].size(); t++)
			{
				wsprintf(k, "Title%d_%d", int(i + 1), int(t + 1));
				WritePrivateProfileString("Files", k, titles[i][t].c_str(), ini.c_str());
			}
		}
	}
	return true;
}

std::string FolderOf(const char* file)
{
	if (!file || !file[0])
		return "";
	char full[MAX_PATH];
	char* namepart = 0;
	if (!GetFullPathName(file, MAX_PATH, full, &namepart) || !namepart || namepart == full)
		return "";
	namepart[-1] = 0;
	std::string folder = full;
	return FileExists(Manifest(folder)) ? folder : "";
}

std::string SourceOf(const std::string& folder)
{
	char path[MAX_PATH];
	GetPrivateProfileString("Zip", "Path", "", path, MAX_PATH, Manifest(folder).c_str());
	return path;
}

bool Original(const char* file, const std::string& current, std::vector<unsigned char>& data)
{
	std::string folder = FolderOf(file);
	if (folder.empty())
		return false;
	char full[MAX_PATH];
	char* name = 0;
	if (!GetFullPathName(file, MAX_PATH, full, &name) || !name)
		return false;
	std::vector<std::pair<std::string, uint32> > files = ManifestFiles(folder);
	auto f = std::find_if(files.begin(), files.end(),
		[&](const std::pair<std::string, uint32>& m) { return !_stricmp(m.first.c_str(), name); });
	if (f == files.end() || Crc((const uint8*) current.data(), current.size()) == f->second)
		return false;
	// the names in the folder may differ from the archive's: its file is the one with the CRC32
	std::string zip = SourceOf(folder), error;
	Source src;
	std::vector<Entry> list;
	if (zip.empty() || !ReadDirectory(zip.c_str(), src, list, error))
		return false;
	for (size_t i = 0; i < list.size(); i++)
		if (!list[i].memory && list[i].crc == f->second)
			return ExtractData(src, list[i], data, error);
	return false;
}

std::vector<Disk> Disks(const std::string& folder)
{
	std::vector<Disk> disks;
	std::vector<std::pair<std::string, uint32> > files = ManifestFiles(folder);
	for (size_t i = 0; i < files.size(); i++)
	{
		if (!IsDiskName(files[i].first))
			continue;
		Disk d;
		d.file = folder + "\\" + files[i].first;
		std::string title = files[i].first.substr(0, files[i].first.rfind('.'));
		std::vector<std::string> names = ManifestTitles(Manifest(folder), int(i + 1));
		if (names.empty())
			names = ImageTitles(d.file);		// an older m88zip.ini
		if (names.empty())
			names.push_back("");
		for (size_t k = 0; k < names.size(); k++)
		{
			d.image = int(k);
			// "file" or "file : image title" (the titles are made safe when they are read)
			d.label = SafeName(title, 44);
			if (names.size() > 1)
				d.label += " : " + (names[k][0] ? names[k] : std::string("(untitled)"));
			disks.push_back(d);
		}
	}
	return disks;
}

std::vector<std::string> Tapes(const std::string& folder)
{
	std::vector<std::string> tapes;
	std::vector<std::pair<std::string, uint32> > files = ManifestFiles(folder);
	for (size_t i = 0; i < files.size(); i++)
		if (IsTapeName(files[i].first))
			tapes.push_back(folder + "\\" + files[i].first);
	return tapes;
}

bool Release(const std::string& folder)
{
	if (folder.empty() || !FileExists(Manifest(folder)))
		return false;
	std::vector<std::pair<std::string, uint32> > files = ManifestFiles(folder);
	std::vector<std::string> remove;
	WIN32_FIND_DATA fd;
	HANDLE hf = FindFirstFile((folder + "\\*").c_str(), &fd);
	if (hf == INVALID_HANDLE_VALUE)
		return false;
	bool keep = false;
	do
	{
		std::string name = fd.cFileName;
		if (name == "." || name == "..")
			continue;
		if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
		{
			keep = true;			// something the user put there
			break;
		}
		if (!_stricmp(name.c_str(), manifestname))
			continue;
		auto it = std::find_if(files.begin(), files.end(),
			[&](const std::pair<std::string, uint32>& f) { return !_stricmp(f.first.c_str(), name.c_str()); });
		std::vector<uint8> data;
		// not one of the copies (a snapshot, say), in use (by another M88), or changed: kept
		if (it == files.end() || !ReadAll(folder + "\\" + name, data, true)
			|| Crc(data.empty() ? 0 : &data[0], data.size()) != it->second)
		{
			keep = true;
			break;
		}
		remove.push_back(folder + "\\" + name);
	} while (FindNextFile(hf, &fd));
	FindClose(hf);
	if (keep)
		return false;
	for (size_t i = 0; i < remove.size(); i++)
		DeleteFile(remove[i].c_str());
	DeleteFile(Manifest(folder).c_str());
	return !!RemoveDirectory(folder.c_str());
}

}	// namespace ZipDisk
