// ---------------------------------------------------------------------------
//	M88-Custom: the check for the ROMs M88 can't do without (it was the Extra -> BIOS window, which
//	Find BIOS Files replaced)
// ---------------------------------------------------------------------------
//	It follows what M88 loads: Memory::LoadROM (BASIC ROMs, PC88.rom first), SubSystem::LoadROM (the
//	disk unit), CRTC::LoadFontFile (fonts) and the kanji ROMs. A machine preset's own folder
//	(bios\<id>\) comes first, file by file (ROMDir), then the shared one.

#include "headers.h"
#include "biosdlg.h"

enum { basicset = 1 };

const BiosDialog::Rom BiosDialog::required[] =
{
	{ "N88.rom",     0x8000,  basicset },	// N88-BASIC
	{ "N88_0.rom",   0x2000,  basicset },	// N88-BASIC V2 (the four extension banks)
	{ "N88_1.rom",   0x2000,  basicset },
	{ "N88_2.rom",   0x2000,  basicset },
	{ "N88_3.rom",   0x2000,  basicset },
	{ "N80.rom",     0x8000,  basicset },	// N-BASIC
	{ "DISK.rom",    0x800,   basicset },	// the disk unit's CPU: a 2 KB chip (8 KB dumps are FF past 2 KB)
	{ "KANJI1.rom",  0x20000, 0 },			// kanji level 1, and the text font without FONT.rom
	{ 0, 0, 0 },
};

int BiosDialog::FileSizeIn(const char* dir, const char* name)
{
	char path[MAX_PATH * 2];
	wsprintf(path, "%s\\%s", dir, name);
	WIN32_FILE_ATTRIBUTE_DATA fa;
	if (!GetFileAttributesEx(path, GetFileExInfoStandard, &fa) || (fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
		return -1;
	return fa.nFileSizeHigh ? 0x7fffffff : int(fa.nFileSizeLow);
}

int BiosDialog::CheckRequired(const char* dir, char* list, int len, bool* fatal, const char* mdir)
{
	// m88-custom: a preset's folder first, file by file, as ROMDir; its own N88.rom without its own
	// PC88.rom means the separate files (Memory::LoadROM)
	auto inmodel = [&](const char* name) { return mdir && mdir[0] && FileSizeIn(mdir, name) >= 0; };
	auto FileSizeIn = [&](const char*, const char* name) { return inmodel(name) ? BiosDialog::FileSizeIn(mdir, name) : BiosDialog::FileSizeIn(dir, name); };
	bool haspc88 = FileSizeIn(dir, "PC88.rom") >= 0 && !(inmodel("N88.rom") && !inmodel("PC88.rom"));
	int count = 0, n = 0;
	list[0] = 0;
	for (const Rom* r = required; r->name; r++)
	{
		if (r->group == basicset && haspc88)
			continue;
		int size = FileSizeIn(dir, r->name);
		if (size >= 0 && uint(size) >= r->size)
			continue;
		char item[64];					// one per line, indented like the first in WinUI::UseCustomFolders
		int k = wsprintf(item, "%s%s%s", count ? "\n    " : "", r->name, size >= 0 ? " (too small)" : "");
		if (n + k < len)
		{
			lstrcpy(list + n, item);
			n += k;
		}
		count++;
	}
	// what M88 itself refuses to start without: N88-BASIC (Memory::LoadROM), and a text font,
	// FONT.rom or else KANJI1.rom (CRTC::LoadFontFile)
	if (fatal)
		*fatal = (!haspc88 && FileSizeIn(dir, "N88.rom") < 0)
			  || (FileSizeIn(dir, "FONT.rom") < 0 && FileSizeIn(dir, "KANJI1.rom") < 0);
	return count;
}
