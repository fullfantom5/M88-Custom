// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	Extra -> Find BIOS Files (see romident.h)
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------
//	Folders and files are read on a thread of their own (a collection can be large); the window
//	picks up what it found on a timer. A file is hashed when it may be a ROM (up to 1 MB, not a
//	disk image or a document by its extension), loose or in a zip or 7z. The grid has a row per
//	ROM and a column per machine preset: what M88 reads for that preset now (its folder bios\<id>\
//	first, then the shared folder, as ROMDir does, PC88.rom included), and whether a file found
//	holds the dump the preset needs (romdb).

#include "headers.h"
#include "resource.h"
#include "romident.h"
#include "machine.h"
#include "zipdisk.h"
#include "dpi.h"
#include "lang.h"
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <process.h>
#include "gamedb.h"
#include "boottest.h"

const char* const RomIdentDialog::roles[nroles] =
{
	"N88.rom", "N80.rom", "N88_0.rom", "N88_1.rom", "N88_2.rom", "N88_3.rom",
	"DISK.rom", "KANJI1.rom", "KANJI2.rom", "FONT.rom", "JISYO.rom", "CDBIOS.rom",
};

// read by M88 when there (Memory::LoadROM, CRTC), needed by no preset: the font and N-BASIC of the
// PC-8001mkII SR mode, N80 V2. The first is the group's heading
const char* const RomIdentDialog::extras[nextras] = { "8001mkII SR", "FONT80SR.rom", "N80_2.rom", "N80_3.rom" };

namespace
{
	enum { timerid = 1 };

	int Lo(int a, int b) { return a < b ? a : b; }
	int Hi(int a, int b) { return a > b ? a : b; }

	std::wstring Wide(const std::string& s, UINT cp = CP_ACP)
	{
		if (s.empty())
			return std::wstring();
		int n = MultiByteToWideChar(cp, 0, s.c_str(), int(s.size()), 0, 0);
		std::wstring w(n, 0);
		MultiByteToWideChar(cp, 0, s.c_str(), int(s.size()), &w[0], n);
		return w;
	}

	// a path for the ANSI functions (the archive readers): the short name when the ANSI code page
	// can't spell it
	std::string Ansi(const std::wstring& w)
	{
		BOOL lossy = FALSE;
		char buf[MAX_PATH * 2];
		int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, buf, sizeof(buf), 0, &lossy);
		if (n > 0 && !lossy)
			return buf;
		wchar_t s[MAX_PATH];
		if (GetShortPathNameW(w.c_str(), s, MAX_PATH))
		{
			n = WideCharToMultiByte(CP_ACP, 0, s, -1, buf, sizeof(buf), 0, &lossy);
			if (n > 0 && !lossy)
				return buf;
		}
		return std::string();
	}

	std::wstring Ext(const std::wstring& name)
	{
		size_t slash = name.find_last_of(L"\\/");
		size_t dot = name.rfind(L'.');
		if (dot == std::wstring::npos || (slash != std::wstring::npos && dot < slash))
			return std::wstring();
		std::wstring e = name.substr(dot);
		for (auto& c : e)
			c = towlower(c);
		return e;
	}

	bool IsArchive(const std::wstring& ext)
	{
		return ext == L".zip" || ext == L".7z";
	}

	// not a ROM by its extension: disk and tape images, documents, pictures, sound, programs
	bool NotROM(const std::wstring& ext)
	{
		static const wchar_t* const skip[] =
		{
			L".d88", L".d77", L".d68", L".88d", L".fdx", L".fdi", L".hdm", L".dsk", L".2d", L".t88", L".cmt",
			L".n80", L".txt", L".doc", L".docx", L".htm", L".html", L".xml", L".ini", L".cfg", L".jpg",
			L".jpeg", L".png", L".gif", L".bmp", L".ico", L".pdf", L".nfo", L".diz", L".url", L".lnk",
			L".exe", L".dll", L".m88", L".lzh", L".lha", L".rar", L".cab", L".wav", L".mp3", L".ogg",
			L".mid", L".bas", L".asm", L".c", L".h", L".cpp", L".sav", L".zip", L".7z", L".ttf", L".csv",
		};
		for (auto s : skip)
			if (ext == s)
				return true;
		return false;
	}

	bool Candidate(const std::wstring& name, unsigned __int64 size)
	{
		return size >= 256 && size <= 0x100000 && !NotROM(Ext(name));
	}

	// a size a PC-8801 ROM comes in, and what it may be
	const wchar_t* SizeGuess(uint32 size)
	{
		switch (size)
		{
		case 0x800:		return L"DISK.rom or FONT.rom (2 KB)";
		case 0x1800:	return L"FONT.rom (6 KB)";
		case 0x2000:	return L"N88_0-3.rom, DISK.rom or E1-E8.rom (8 KB)";
		case 0x8000:	return L"N88.rom or N80.rom (32 KB)";
		case 0xa000:	return L"N80_3.rom (40 KB)";
		case 0x10000:	return L"CDBIOS.rom (64 KB)";
		case 0x1c000:	return L"PC88.rom (112 KB)";
		case 0x20000:	return L"KANJI1.rom or KANJI2.rom (128 KB)";
		case 0x80000:	return L"JISYO.rom (512 KB)";
		}
		return 0;
	}

	std::wstring Models(const RomDB::Entry* e)
	{
		std::wstring s;
		if (e)
			for (auto& m : e->models)
				s += (s.empty() ? L"" : L", ") + Wide(m);
		return s;
	}

	std::wstring Hex(uint32 v, int digits)
	{
		wchar_t b[16];
		swprintf(b, 16, L"%0*X", digits, v);
		return b;
	}

	bool Exists(const std::string& path)
	{
		DWORD a = GetFileAttributes(path.c_str());
		return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
	}

	std::string Join(const std::string& dir, const char* name)
	{
		if (dir.empty())
			return std::string();
		return dir + (dir.back() == '\\' ? "" : "\\") + name;
	}

	// the cell colours (light, for black text)
	const COLORREF colok = RGB(0xc6, 0xef, 0xce), colfound = RGB(0xc5, 0xdc, 0xf5),
		colother = RGB(0xff, 0xe0, 0xb2), colmissing = RGB(0xf8, 0xc8, 0xc8),
		colstandin = RGB(0xe1, 0xd5, 0xf5), coloptional = RGB(0xe8, 0xe8, 0xe8);

	// the rows by name
	const int disk = 6, kanji1 = 7, kanji2 = 8, font = 9, jisyo = 10, cdbios = 11;

	// a ROM another model's dump can stand in for: not a BASIC ROM, which makes the model what it is
	bool IsSupport(int r)
	{
		return r == disk || r == kanji1 || r == kanji2 || r == jisyo || r == cdbios;
	}

	int ModelIndex(const char* id)
	{
		for (int m = 0; m < Machine::Count(); m++)
			if (!_stricmp(Machine::Get(m).id, id))
				return m;
		return -1;
	}

	// what to call the dump in a note: its file name and models
	std::string DumpName(const RomDB::Part& p)
	{
		if (!p.known)
			return "an unknown dump (SHA-1 " + p.sha1 + ")";
		std::string s = p.known->file + " of ";
		for (size_t i = 0; i < p.known->models.size(); i++)
			s += (i ? "," : "") + p.known->models[i];
		return s;
	}
}

RomIdentDialog::RomIdentDialog()
	: hdlg(0), grid(0), files(0), gridfont(0), shown(0), standins(false), thread(0), running(false), stop(false), looked(0), errors(0), minw(0), minh(0)
{
	InitializeCriticalSection(&cs);
}

RomIdentDialog::~RomIdentDialog()
{
	Stop();
	DeleteCriticalSection(&cs);
}

void RomIdentDialog::Show(HINSTANCE hinst, HWND parent, const char* dir)
{
	biosdir = dir ? dir : "";
	RomDB::Load();					// before the thread, which only reads the table
	DialogBoxParamW(hinst, MAKEINTRESOURCEW(IDD_ROMIDENT), parent, DLGPROC((void*) DlgProcGate), (LPARAM) this);
}

// ---------------------------------------------------------------------------
//	what M88 reads now, preset by preset (Memory::LoadROM, SubSystem::LoadROM, CRTC::LoadFontFile)

void RomIdentDialog::ReadInstalled()
{
	installed.assign(Machine::Count(), std::vector<Installed>(nroles));
	extra.assign(Machine::Count(), std::vector<Extra>(nextras));
	std::vector<std::pair<std::string, std::vector<RomDB::Part>>> cache;
	auto identify = [&](const std::string& path) -> const std::vector<RomDB::Part>&
	{
		for (auto& c : cache)
			if (!_stricmp(c.first.c_str(), path.c_str()))
				return c.second;
		cache.push_back(std::make_pair(path, std::vector<RomDB::Part>()));
		RomDB::IdentifyFile(path.c_str(), &cache.back().second);
		return cache.back().second;
	};
	// a whole file: the known ROM it holds (padded with FFh or not), else the file as it is
	auto whole = [&](const std::string& path, Installed* in)
	{
		in->path = path;
		const std::vector<RomDB::Part>& parts = identify(path);
		if (parts.empty())
			return;
		in->part = parts[0];
		if (!parts[0].known && parts.size() > 1 && parts[1].padded)
			in->part = parts[1];
	};
	for (int m = 0; m < Machine::Count(); m++)
	{
		char mdirbuf[MAX_PATH];
		Machine::ModelDir(biosdir.c_str(), Machine::Get(m).id, mdirbuf, MAX_PATH);
		std::string mdir = mdirbuf;
		auto inmodel = [&](const char* name) { return !mdir.empty() && Exists(Join(mdir, name)); };
		auto find = [&](const char* name) -> std::string
		{
			if (inmodel(name))
				return Join(mdir, name);
			std::string s = Join(biosdir, name);
			return Exists(s) ? s : std::string();
		};
		std::string pc88 = find("PC88.rom");
		bool modelsplit = inmodel("N88.rom") && !inmodel("PC88.rom");
		bool modeldisk = inmodel("DISK.rom") && !inmodel("PC88.rom");
		for (int r = 0; r < nroles; r++)
		{
			Installed& in = installed[m][r];
			const char* role = roles[r];
			int part = 0;			// the part of PC88.rom (RomDB::Identify's order)
			if (r <= 5 && !modelsplit && !pc88.empty())
				part = r == 0 ? 1 : r == 1 ? 2 : r + 1;
			else if (r == 6 && !modeldisk && !pc88.empty())
				part = 7;
			if (part)
			{
				const std::vector<RomDB::Part>& parts = identify(pc88);
				if (int(parts.size()) > part)
					in.path = pc88, in.part = parts[part];
				continue;
			}
			std::string path = find(role);
			if (!path.empty())
				whole(path, &in);
		}
		// the optional ROMs: there or not, a known dump of that ROM or another file
		for (int x = 0; x < nextras; x++)
		{
			Extra& e = extra[m][x];
			if (x)
			{
				std::string path = find(extras[x]);
				if (path.empty())
					continue;
				Installed in;
				whole(path, &in);
				e.state = in.part.known && !_stricmp(in.part.known->file.c_str(), extras[x]) ? 1 : 2;
				e.paths = Wide(path);
			}
		}
	}
}

// ---------------------------------------------------------------------------
//	the grid

RomIdentDialog::State RomIdentDialog::CellState(int r, int m, int* foundindex, std::string* sha1) const
{
	const char* id = Machine::Get(m).id;
	if (foundindex)
		*foundindex = -1;
	bool needed = false;
	for (auto& e : RomDB::All())
		if (!e.IsVA() && !_stricmp(e.file.c_str(), roles[r]) && e.ForModel(id))
			needed = true;
	if (!needed)
		return snone;
	const Installed& in = installed[m][r];
	auto fits = [&](const RomDB::Part& p) { return p.known && !_stricmp(p.known->file.c_str(), roles[r]) && p.known->ForModel(id); };
	auto samerole = [&](const RomDB::Part& p) { return p.known && !p.known->IsVA() && !_stricmp(p.known->file.c_str(), roles[r]); };
	if (!in.path.empty() && fits(in.part))
		return sok;
	for (size_t i = 0; i < found.size(); i++)
		for (auto& p : found[i].parts)
			if (fits(p))
			{
				if (foundindex)
					*foundindex = int(i);
				if (sha1)
					*sha1 = p.sha1;
				return sfound;
			}
	if (!in.path.empty())
		return IsSupport(r) && samerole(in.part) ? sstandin : sother;
	if (r == font && CellState(kanji1, m, 0) != smissing)
		return soptional;
	if (standins && IsSupport(r))
	{
		// the dump of the nearest model in the preset list
		int best = -1, bestdist = 1000;
		std::string bestsha1;
		for (size_t i = 0; i < found.size(); i++)
			for (auto& p : found[i].parts)
				if (samerole(p))
					for (auto& mid : p.known->models)
					{
						int at = ModelIndex(mid.c_str());
						int dist = at < 0 ? 999 : at > m ? at - m : m - at;
						if (dist < bestdist)
							best = int(i), bestdist = dist, bestsha1 = p.sha1;
					}
		if (best >= 0)
		{
			if (foundindex)
				*foundindex = best;
			if (sha1)
				*sha1 = bestsha1;
			return sstandin;
		}
	}
	return smissing;
}

void RomIdentDialog::FillGrid()
{
	EnterCriticalSection(&cs);
	// the cells' states, worked out once here: drawing and the status timer read them (CellState looks
	// through the ROM table and every file found, too slow to do for each cell at each paint)
	int nm = Machine::Count();
	cells.assign(nroles * nm, snone);
	celltext.assign(nrows * nm, std::wstring());
	for (int x = 0; x < nextras; x++)
		for (int m = 0; m < nm && m < int(extra.size()); m++)
		{
			const Extra& e = extra[m][x];
			std::wstring t = e.state == 1 ? Lang::TC(L"ROM cell", L"in use") : e.state == 2 ? Lang::TC(L"ROM cell", L"other") : std::wstring();
			celltext[(firstextra + x) * nm + m] = t;
			LVITEMW it = {};
			it.iSubItem = m + 1;
			it.pszText = (LPWSTR) t.c_str();
			SendMessageW(grid, LVM_SETITEMTEXTW, firstextra + x, (LPARAM) &it);
		}
	caninstall = false;
	for (int r = 0; r < nroles; r++)
		for (int m = 0; m < nm; m++)
		{
			int fi;
			State s = cells[r * nm + m] = CellState(r, m, &fi);
			if ((s == sfound || s == sstandin) && fi >= 0)
				caninstall = true;
		}
	for (int r = 0; r < nroles; r++)
		for (int m = 0; m < Machine::Count(); m++)
		{
			const wchar_t* text = L"";
			switch (cells[r * nm + m])
			{
			case sok:		text = L"OK"; break;
			case sfound:		text = L"found"; break;
			case sstandin:	text = L"stand-in"; break;
			case soptional:	text = L"optional"; break;
			case sother:		text = L"other"; break;
			case smissing:	text = L"missing"; break;
			default:		break;
			}
			std::wstring t = *text ? Lang::TC(L"ROM cell", text) : std::wstring();
			celltext[r * nm + m] = t;
			LVITEMW it = {};
			it.iSubItem = m + 1;
			it.pszText = (LPWSTR) t.c_str();
			SendMessageW(grid, LVM_SETITEMTEXTW, r, (LPARAM) &it);
		}
	LeaveCriticalSection(&cs);
	for (int m = 0; m < Machine::Count(); m++)
	{
		int b = m < int(boot.size()) ? boot[m] : bnone;
		std::wstring t = b == bok ? Lang::TC(L"ROM cell", L"boots") : b == bfail ? Lang::TC(L"ROM cell", L"fails")
			: b == bcant ? Lang::TC(L"ROM cell", L"no start") : b == bpartial ? Lang::TC(L"ROM cell", L"incomplete") : std::wstring();
		LVITEMW it = {};
		it.iSubItem = m + 1;
		it.pszText = (LPWSTR) t.c_str();
		SendMessageW(grid, LVM_SETITEMTEXTW, bootrow, (LPARAM) &it);
		celltext[bootrow * nm + m] = t;
	}
}

// A row of the grid drawn here in one go: each cell's colour and text, and the lines between them.
// (Per-cell custom draw, a notification and a new layout for each of some 200 cells, made every
// repaint take about 16 ms, and a resize, which repaints at each step, lag)
LRESULT RomIdentDialog::GridDraw(NMLVCUSTOMDRAW* cd)
{
	switch (cd->nmcd.dwDrawStage)
	{
	case CDDS_PREPAINT:
		// the columns' widths, once for the whole paint
		colw.resize(Machine::Count() + 1);
		for (size_t c = 0; c < colw.size(); c++)
			colw[c] = ListView_GetColumnWidth(grid, int(c));
		return CDRF_NOTIFYITEMDRAW;
	case CDDS_ITEMPREPAINT:
	{
		HDC dc = cd->nmcd.hdc;
		int r = int(cd->nmcd.dwItemSpec), nm = Machine::Count();
		RECT row;
		if (!ListView_GetItemRect(grid, r, &row, LVIR_BOUNDS))
			return CDRF_DODEFAULT;
		HPEN line = CreatePen(PS_SOLID, 1, RGB(0xf0, 0xf0, 0xf0));
		HGDIOBJ oldpen = SelectObject(dc, line);
		SetBkMode(dc, TRANSPARENT);
		int x = row.left;
		for (int c = 0; c <= nm; c++)
		{
			int w = c < int(colw.size()) ? colw[c] : 0;
			RECT cell = { x, row.top, x + w, row.bottom };
			x += w;
			COLORREF bk = GetSysColor(COLOR_WINDOW), fg = GetSysColor(COLOR_WINDOWTEXT);
			int m = c - 1;
			if (m >= 0 && r < nroles && size_t(r * nm + m) < cells.size())
			{
				switch (cells[r * nm + m])
				{
				case sok:		bk = colok, fg = RGB(0, 0, 0); break;
				case sfound:		bk = colfound, fg = RGB(0, 0, 0); break;
				case sstandin:	bk = colstandin, fg = RGB(0, 0, 0); break;
				case soptional:	bk = coloptional, fg = RGB(0x60, 0x60, 0x60); break;
				case sother:		bk = colother, fg = RGB(0, 0, 0); break;
				case smissing:	bk = colmissing, fg = RGB(0, 0, 0); break;
				default:		break;
				}
			}
			else if (r == firstextra)			// the heading
				bk = coloptional, fg = RGB(0x60, 0x60, 0x60);
			else if (m >= 0 && r > firstextra && m < int(extra.size()))
			{
				int st = extra[m][r - firstextra].state;
				if (st == 1)
					bk = colok, fg = RGB(0, 0, 0);
				else if (st == 2)
					bk = colother, fg = RGB(0, 0, 0);
			}
			else if (m >= 0 && m < int(boot.size()) && r == bootrow)
			{
				if (boot[m] == bok)
					bk = colok, fg = RGB(0, 0, 0);
				else if (boot[m] == bfail || boot[m] == bcant)
					bk = colmissing, fg = RGB(0, 0, 0);
				else if (boot[m] == bpartial)
					bk = colother, fg = RGB(0, 0, 0);
			}
			SetDCBrushColor(dc, bk);
			FillRect(dc, &cell, (HBRUSH) GetStockObject(DC_BRUSH));
			// the cell's text as FillGrid set it; the role names (column 0) from the control
			wchar_t text[64] = L"";
			if (m >= 0 && size_t(r * nm + m) < celltext.size())
				wcsncpy_s(text, celltext[r * nm + m].c_str(), _TRUNCATE);
			else if (c == 0)
			{
				LVITEMW it = {};
				it.iSubItem = 0, it.pszText = text, it.cchTextMax = 64;
				SendMessageW(grid, LVM_GETITEMTEXTW, r, (LPARAM) &it);
			}
			SetTextColor(dc, fg);
			RECT t = cell;
			InflateRect(&t, -4, 0);
			DrawTextW(dc, text, -1, &t, (c ? DT_CENTER : DT_LEFT) | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
			// the grid lines: right and bottom
			MoveToEx(dc, cell.right - 1, cell.top, 0);
			LineTo(dc, cell.right - 1, cell.bottom);
			MoveToEx(dc, cell.left, cell.bottom - 1, 0);
			LineTo(dc, cell.right, cell.bottom - 1);
		}
		SelectObject(dc, oldpen);
		DeleteObject(line);
		return CDRF_SKIPDEFAULT;
	}
	}
	return CDRF_DODEFAULT;
}
// what the clicked cell is made of, on the line under the grid
void RomIdentDialog::ShowCell(int r, int col)
{
	int m = col - 1;
	if (r == bootrow && m >= 0 && m < int(boot.size()) && boot[m] != bnone)
	{
		std::wstring s = Wide(Machine::Get(m).name) + L"  " + Lang::TW(L"Boot test") + L":  " + Wide(bootreport[m]);
		SetDlgItemTextW(hdlg, IDC_RI_DETAIL, s.c_str());
		return;
	}
	if (r > firstextra && r < nrows && m >= 0 && m < int(extra.size()))
	{
		const Extra& e = extra[m][r - firstextra];
		std::wstring s = Wide(Machine::Get(m).name) + L"  " + Wide(extras[r - firstextra]) + L":  "
			+ (e.paths.empty() ? Lang::TW(L"M88 has none (optional: no preset needs it).") : Lang::TF(L"M88 reads %1.", e.paths));
		if (e.state == 2)
			s += L"  " + Lang::TW(L"not a known dump");
		SetDlgItemTextW(hdlg, IDC_RI_DETAIL, s.c_str());
		return;
	}
	if (r < 0 || r >= nroles || m < 0 || m >= Machine::Count())
		return;
	const Installed& in = installed[m][r];
	std::wstring s = Wide(Machine::Get(m).name) + L"  " + Wide(roles[r]) + L":  ";
	if (in.path.empty())
		s += Lang::TW(L"M88 has none.");
	else
	{
		std::wstring what = in.part.known ? Wide(in.part.known->file) + L" " + Lang::TW(L"for") + L" " + Models(in.part.known)
			: Lang::TW(L"not a known dump");
		s += Lang::TF(L"M88 reads %1 (CRC %2, %3).", Wide(in.path), Hex(in.part.crc, 8), what);
	}
	int fi;
	std::string sha1;
	EnterCriticalSection(&cs);
	State st = CellState(r, m, &fi, &sha1);
	if ((st == sfound || st == sstandin) && fi >= 0)
	{
		const Found& f = found[fi];
		std::wstring where = f.path + (f.inner.empty() ? L"" : L" | " + f.inner);
		if (st == sfound)
			s += L"  " + Lang::TF(L"Found in %1.", where);
		else
			s += L"  " + Lang::TF(L"Stand-in: the %1 dump, found in %2.", Models(RomDB::Find(sha1)), where);
	}
	else if (st == sstandin)
		s += L"  " + Lang::TW(L"It's another model's dump of this ROM, standing in.");
	else if (st == soptional)
		s += L"  " + Lang::TW(L"Optional: KANJI1.rom has the text font.");
	LeaveCriticalSection(&cs);
	SetDlgItemTextW(hdlg, IDC_RI_DETAIL, s.c_str());
}

// ---------------------------------------------------------------------------
//	the files list

void RomIdentDialog::AddRows(size_t from)
{
	EnterCriticalSection(&cs);
	std::vector<Found> add(found.begin() + from, found.end());
	LeaveCriticalSection(&cs);
	SendMessage(files, WM_SETREDRAW, false, 0);
	for (size_t k = 0; k < add.size(); k++)
	{
		const Found& f = add[k];
		int fi = int(from + k);
		auto row = [&](const std::wstring& file, const RomDB::Part& p, const std::wstring& rom, const std::wstring& note, int part)
		{
			rowmap.push_back(std::make_pair(fi, part));
			LVITEMW it = {};
			it.mask = LVIF_TEXT;
			it.iItem = int(SendMessageW(files, LVM_GETITEMCOUNT, 0, 0));
			it.pszText = (LPWSTR) file.c_str();
			int i = int(SendMessageW(files, LVM_INSERTITEMW, 0, (LPARAM) &it));
			std::wstring cols[] = { std::to_wstring(p.size), Hex(p.crc, 8), rom, Models(p.known), note };
			for (int c = 0; c < 5; c++)
			{
				LVITEMW s = {};
				s.iSubItem = c + 1;
				s.pszText = (LPWSTR) cols[c].c_str();
				SendMessageW(files, LVM_SETITEMTEXTW, i, (LPARAM) &s);
			}
		};
		std::wstring name = f.path + (f.inner.empty() ? L"" : L" | " + f.inner);
		const RomDB::Part& w = f.parts[0];
		bool pc88 = f.size == 0x1c000;
		if (w.known)
			row(name, w, Wide(w.known->file), Wide(w.known->note), 0);
		else if (pc88)
			row(name, w, L"PC88.rom", Lang::TW(L"not a known dump; its parts:"), -1);
		else if (f.parts.size() > 1 && f.parts[1].padded)
		{
			const RomDB::Part& p = f.parts[1];
			row(name, w, Wide(p.known->file),
				Lang::TF(L"%1 followed by FFh to %2 bytes", Wide(p.known->file), std::to_wstring(f.size)) +
				(p.known->note.empty() ? L"" : L"; " + Wide(p.known->note)), 1);
		}
		else
		{
			const wchar_t* g = SizeGuess(f.size);
			row(name, w, L"?", g ? Lang::TF(L"not a known dump; by its size: %1", g) : Lang::TW(L"not a known dump"), 0);
		}
		if (pc88)
			for (size_t i = 1; i < f.parts.size(); i++)
			{
				const RomDB::Part& p = f.parts[i];
				std::wstring at = L"    " + Lang::TF(L"at %1", Hex(p.offset, 5)) + L"h";
				row(at, p, p.known ? Wide(p.known->file) : Wide(p.role),
					p.known ? Wide(p.known->note) : Lang::TW(L"not a known dump"), int(i));
			}
	}
	SendMessage(files, WM_SETREDRAW, true, 0);
}

void RomIdentDialog::ShowStatus()
{
	EnterCriticalSection(&cs);
	bool busy = running;
	std::wstring s;
	int known = 0;
	for (auto& f : found)
		for (auto& p : f.parts)
			if (p.known)
			{
				known++;
				break;
			}
	std::wstring counts = Lang::TF(L"%1 files looked at, %2 with known ROMs, %3 unknown.",
		std::to_wstring(looked), std::to_wstring(known), std::to_wstring(found.size() - known));
	if (busy)
		s = Lang::TW(L"Reading:") + L" " + current + L"\n" + counts;
	else if (!looked)
		s = Lang::TW(L"Add a folder or files to look for ROMs in (zip and 7z archives are read too), or drop them here.");
	else
		s = counts + (errors ? L"  " + Lang::TF(L"%1 couldn't be read (the last: %2).", std::to_wstring(errors), lasterror) : L"");
	size_t n = found.size();
	LeaveCriticalSection(&cs);
	// (every 150 ms from the timer: only what changed is set, so a still window costs nothing)
	if (s != statustext)
	{
		statustext = s;
		SetDlgItemTextW(hdlg, IDC_RI_STATUS, s.c_str());
	}
	if (n != shown)
	{
		boot.clear();
		AddRows(shown);
		shown = n;
		FillGrid();
	}
	auto enable = [&](int id, bool on) {
		HWND w = GetDlgItem(hdlg, id);
		if (!IsWindowEnabled(w) != !on)
			EnableWindow(w, on);
	};
	enable(IDC_RI_STOP, busy);
	enable(IDC_RI_INSTALL, caninstall && !busy);
	enable(IDC_RI_BOOTTEST, !busy);
}

// ---------------------------------------------------------------------------
//	scanning, on its own thread

void RomIdentDialog::Queue(const std::wstring& path)
{
	EnterCriticalSection(&cs);
	queue.push_back(path);
	bool start = !running;
	running = true;
	LeaveCriticalSection(&cs);
	if (start)
	{
		if (thread)
		{
			WaitForSingleObject(thread, INFINITE);		// it has left the queue: it's ending
			CloseHandle(thread);
		}
		stop = false;
		unsigned id;
		thread = (HANDLE) _beginthreadex(0, 0, ThreadEntry, this, 0, &id);
	}
	ShowStatus();
}

void RomIdentDialog::Stop()
{
	if (!thread)
		return;
	stop = true;
	WaitForSingleObject(thread, INFINITE);
	CloseHandle(thread);
	thread = 0;
	EnterCriticalSection(&cs);
	queue.clear();
	LeaveCriticalSection(&cs);
}

unsigned __stdcall RomIdentDialog::ThreadEntry(void* arg)
{
	((RomIdentDialog*) arg)->Scan();
	return 0;
}

void RomIdentDialog::Scan()
{
	for (;;)
	{
		EnterCriticalSection(&cs);
		if (queue.empty() || stop)
		{
			queue.clear();
			running = false;
			LeaveCriticalSection(&cs);
			return;
		}
		std::wstring path = queue.front();
		queue.erase(queue.begin());
		LeaveCriticalSection(&cs);
		ScanPath(path);
	}
}

void RomIdentDialog::ScanPath(const std::wstring& path)
{
	WIN32_FILE_ATTRIBUTE_DATA a;
	if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a))
		return;
	if (!(a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
	{
		ScanFile(path, (unsigned __int64(a.nFileSizeHigh) << 32) | a.nFileSizeLow);
		return;
	}
	std::vector<std::wstring> dirs(1, path);
	while (!dirs.empty() && !stop)
	{
		std::wstring dir = dirs.back();
		dirs.pop_back();
		WIN32_FIND_DATAW fd;
		HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
		if (h == INVALID_HANDLE_VALUE)
			continue;
		std::vector<std::wstring> sub;
		do
		{
			std::wstring name = fd.cFileName;
			if (name == L"." || name == L"..")
				continue;
			std::wstring full = dir + L"\\" + name;
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			{
				if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
					sub.push_back(full);
			}
			else
				ScanFile(full, (unsigned __int64(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow);
		} while (!stop && FindNextFileW(h, &fd));
		FindClose(h);
		dirs.insert(dirs.end(), sub.rbegin(), sub.rend());		// the first one next
	}
}

void RomIdentDialog::ScanFile(const std::wstring& path, unsigned __int64 size)
{
	if (stop)
		return;
	std::wstring ext = Ext(path);
	bool archive = IsArchive(ext);
	if (!archive && !Candidate(path, size))
	{
		InterlockedIncrement((volatile LONG*) &looked);
		return;
	}
	EnterCriticalSection(&cs);
	current = path;
	looked++;
	LeaveCriticalSection(&cs);
	if (archive)
	{
		std::string a = Ansi(path), error;
		bool ok = !a.empty() && ZipDisk::ReadFiles(a.c_str(),
			[&](const std::string& name, unsigned __int64 n) { return !stop && Candidate(Wide(name), n); },
			[&](const std::string& name, const std::vector<unsigned char>& data)
			{
				EnterCriticalSection(&cs);
				looked++;
				LeaveCriticalSection(&cs);
				std::wstring w = Wide(name);
				Take(path, w, w, data.empty() ? 0 : &data[0], data.size());
				return !stop;
			}, error);
		if (!ok)
		{
			EnterCriticalSection(&cs);
			errors++;
			lasterror = path + (error.empty() ? L"" : L": " + Wide(error));
			LeaveCriticalSection(&cs);
		}
		return;
	}
	HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
	std::vector<uint8> data = std::vector<uint8>(size_t(size));
	DWORD got = 0;
	bool ok = f != INVALID_HANDLE_VALUE && (!size || (ReadFile(f, &data[0], DWORD(size), &got, 0) && got == size));
	if (f != INVALID_HANDLE_VALUE)
		CloseHandle(f);
	if (!ok)
	{
		EnterCriticalSection(&cs);
		errors++;
		lasterror = path;
		LeaveCriticalSection(&cs);
		return;
	}
	Take(path, std::wstring(), path, data.empty() ? 0 : &data[0], data.size());
}

// keeps a file that holds a known ROM, or one that looks like a ROM (.rom, or a ROM's size)
void RomIdentDialog::Take(const std::wstring& path, const std::wstring& inner, const std::wstring& name, const uint8* p, size_t n)
{
	static const uint8 none = 0;
	Found f;
	f.path = path, f.inner = inner, f.size = uint32(n);
	f.parts = RomDB::Identify(p ? p : &none, n);
	bool keep = Ext(name) == L".rom" || SizeGuess(f.size);
	for (auto& pt : f.parts)
		if (pt.known)
			keep = true;
	if (!keep)
		return;
	EnterCriticalSection(&cs);
	found.push_back(f);
	LeaveCriticalSection(&cs);
}

std::vector<std::vector<uint8>> RomIdentDialog::CollectSet(int m, bool withfound)
{
	std::vector<std::vector<uint8>> set(nroles);
	for (int r = 0; r < nroles; r++)
	{
		std::vector<uint8>& data = set[r];
		int fi;
		std::string sha1;
		EnterCriticalSection(&cs);
		State s = CellState(r, m, &fi, &sha1);
		bool usefound = withfound && (s == sfound || s == sstandin) && fi >= 0;
		Found f;
		if (usefound)
			f = found[fi];
		LeaveCriticalSection(&cs);
		if (usefound)
		{
			ReadDump(f, sha1, &data);
			continue;
		}
		const Installed& in = installed[m][r];
		if (in.path.empty())
			continue;
		HANDLE h = CreateFile(in.path.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
		if (h == INVALID_HANDLE_VALUE)
			continue;
		DWORD size = GetFileSize(h, 0), n = 0;
		std::vector<uint8> file(size != INVALID_FILE_SIZE && size <= 0x100000 ? size : 0);
		if (!file.empty() && ReadFile(h, &file[0], size, &n, 0) && n == size)
		{
			if (file.size() == 0x1c000 && r <= disk)		// its part of a PC88.rom
				RomDB::SplitPC88(&file[0], file.size(), roles[r], &data);
			else
				data.swap(file);
		}
		CloseHandle(h);
	}
	return set;
}

RomIdentDialog::Boot RomIdentDialog::TestSet(int m, const std::vector<std::vector<uint8>>& set, std::string* report)
{
	char tmp[MAX_PATH];
	GetTempPath(MAX_PATH, tmp);
	std::string root = std::string(tmp) + "m88boot" + std::to_string(GetCurrentProcessId());
	CreateDirectory(root.c_str(), 0);
	std::string dir = Join(root, Machine::Get(m).id);
	CreateDirectory(dir.c_str(), 0);
	bool has[nroles] = {};
	for (int r = 0; r < nroles; r++)
	{
		if (set[r].empty())
			continue;
		HANDLE h = CreateFile(Join(dir, roles[r]).c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
		if (h != INVALID_HANDLE_VALUE)
		{
			DWORD put;
			WriteFile(h, &set[r][0], DWORD(set[r].size()), &put, 0);
			CloseHandle(h);
		}
		has[r] = true;
	}
	// as M88 sees the set: without N88-BASIC or a text font (KANJI1.rom, else FONT.rom) it keeps the power
	// off (BiosDialog::CheckRequired), so that's no start whatever BASIC would do; without another ROM
	// the model has (the BASIC set, DISK.rom, KANJI1.rom) it starts, but not as that model does
	std::string lacks;
	for (int r = 0; r <= kanji1; r++)
	{
		EnterCriticalSection(&cs);
		bool needed = CellState(r, m, 0) != snone;
		LeaveCriticalSection(&cs);
		if (!has[r] && needed)
			lacks += (lacks.empty() ? "" : ", ") + std::string(roles[r]);
	}
	Boot b;
	if (!has[0] || (!has[kanji1] && !has[font]))
	{
		b = bcant;
		*report = Lang::T("M88 doesn't start without N88-BASIC and a text font (KANJI1.rom or FONT.rom). Missing:")
			+ std::string(" ") + lacks;
	}
	else
	{
		std::string rep;
		int res = BootTest::Start(dir.c_str(), Machine::Get(m).id, &rep);
		b = res != BootTest::ok ? bfail : lacks.empty() ? bok : bpartial;
		*report = rep;
		if (b == bpartial)
			*report = Lang::T("BASIC starts, but these are missing:") + std::string(" ") + lacks + "  |  " + rep;
	}
	// the copies go again
	for (int r = 0; r < nroles; r++)
		DeleteFile(Join(dir, roles[r]).c_str());
	RemoveDirectory(dir.c_str());
	RemoveDirectory(root.c_str());
	return b;
}

// ---------------------------------------------------------------------------
//	boot test: each preset with what it would read after Install (the dumps found, else what it reads
//	now), in a folder of its own under %TEMP%, booted by M88.exe /boottest

void RomIdentDialog::BootTestAll()
{
	Stop();
	HCURSOR cursor = SetCursor(LoadCursor(0, IDC_WAIT));
	boot.assign(Machine::Count(), bnone);
	bootreport.assign(Machine::Count(), std::string());
	for (int m = 0; m < Machine::Count(); m++)
	{
		boot[m] = TestSet(m, CollectSet(m), &bootreport[m]);
		FillGrid();
		UpdateWindow(grid);
	}
	SetCursor(cursor);
	InvalidateRect(grid, 0, FALSE);
}

// ---------------------------------------------------------------------------
//	installing: every "found" cell copied into its preset's folder

// the dump with this SHA-1 in a file found, read again: the file, its part of a PC88.rom, or the ROM
// before its FFh padding
bool RomIdentDialog::ReadDump(const Found& f, const std::string& sha1, std::vector<uint8>* out)
{
	std::vector<uint8> data;
	bool got = false;
	if (f.inner.empty())
	{
		HANDLE h = CreateFileW(f.path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
		if (h == INVALID_HANDLE_VALUE)
			return false;
		DWORD size = GetFileSize(h, 0), n = 0;
		if (size != INVALID_FILE_SIZE && size <= 0x100000)
		{
			data.resize(size);
			got = !size || (ReadFile(h, &data[0], size, &n, 0) && n == size);
		}
		CloseHandle(h);
	}
	else
	{
		std::string a = Ansi(f.path), error;
		if (a.empty())
			return false;
		ZipDisk::ReadFiles(a.c_str(),
			[&](const std::string& name, unsigned __int64) { return !got && Wide(name) == f.inner; },
			[&](const std::string&, const std::vector<unsigned char>& d) { data = d; got = true; return false; }, error);
	}
	if (!got || data.empty())
		return false;
	for (const RomDB::Part& p : RomDB::Identify(&data[0], data.size()))
	{
		if (p.sha1 != sha1)
			continue;
		if (data.size() == 0x1c000 && p.size != data.size() && RomDB::SplitPC88(&data[0], data.size(), p.role.c_str(), out)
			&& GameDB::Sha1(&(*out)[0], out->size()) == sha1)
			return true;
		if (size_t(p.offset) + p.size <= data.size())
		{
			out->assign(data.begin() + p.offset, data.begin() + p.offset + p.size);
			return GameDB::Sha1(&(*out)[0], out->size()) == sha1;
		}
	}
	return false;
}

// CRC.txt of a ROM folder: its comment lines kept, then each .rom with its size, CRC32 and SHA-1. A note
// about a ROM ("# note: N.rom (sha1 ...): text") stays while that file is the same
bool RomIdentDialog::WriteCRCList(const std::string& dir, const std::vector<std::pair<std::string, std::string>>& notes)
{
	static const char prefix[] = "# note: ";
	std::string path = Join(dir, "CRC.txt"), head;
	std::vector<std::pair<std::string, std::string>> oldnotes;	// name, the whole line
	HANDLE h = CreateFile(path.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
	if (h != INVALID_HANDLE_VALUE)
	{
		DWORD size = GetFileSize(h, 0), n = 0;
		if (size != INVALID_FILE_SIZE && size < 0x100000)
		{
			std::string old(size, 0);
			if (size && ReadFile(h, &old[0], size, &n, 0) && n == size)
			{
				size_t i = 0;
				while (i < old.size())
				{
					size_t e = old.find('\n', i);
					std::string line = old.substr(i, e == std::string::npos ? std::string::npos : e - i);
					i = e == std::string::npos ? old.size() : e + 1;
					if (!line.empty() && line.back() == '\r')
						line.pop_back();
					if (line.empty() || line[0] != '#')
						continue;
					if (!line.compare(0, sizeof(prefix) - 1, prefix))
						oldnotes.push_back(std::make_pair(line.substr(sizeof(prefix) - 1, line.find(' ', sizeof(prefix) - 1) - (sizeof(prefix) - 1)), line));
					else
						head += line + "\r\n";
				}
			}
		}
		CloseHandle(h);
	}
	std::vector<std::string> names;
	WIN32_FIND_DATA fd;
	HANDLE fh = FindFirstFile(Join(dir, "*.rom").c_str(), &fd);
	if (fh != INVALID_HANDLE_VALUE)
	{
		do
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
				names.push_back(fd.cFileName);
		while (FindNextFile(fh, &fd));
		FindClose(fh);
	}
	std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return _stricmp(a.c_str(), b.c_str()) < 0; });
	int width = 12;
	for (auto& n : names)
		width = Hi(width, int(n.size()) + 1);
	std::string list, notelines;
	for (auto& n : names)
	{
		std::vector<RomDB::Part> parts;
		if (!RomDB::IdentifyFile(Join(dir, n.c_str()).c_str(), &parts) || parts.empty())
			continue;
		char line[160];
		_snprintf_s(line, sizeof(line), _TRUNCATE, "%-*s%7u  %08x  %s\r\n", width, n.c_str(), parts[0].size, parts[0].crc, parts[0].sha1.c_str());
		list += line;
		bool fresh = false;
		for (auto& nt : notes)
			if (!_stricmp(nt.first.c_str(), n.c_str()))
				notelines += prefix + n + " (sha1 " + parts[0].sha1 + "): " + nt.second + "\r\n", fresh = true;
		if (!fresh)
			for (auto& o : oldnotes)
				if (!_stricmp(o.first.c_str(), n.c_str()) && o.second.find("(sha1 " + parts[0].sha1 + ")") != std::string::npos)
					notelines += o.second + "\r\n";
	}
	std::string text = head + notelines + list;
	h = CreateFile(path.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
	if (h == INVALID_HANDLE_VALUE)
		return false;
	DWORD put = 0;
	bool ok = WriteFile(h, text.data(), DWORD(text.size()), &put, 0) && put == text.size();
	CloseHandle(h);
	return ok;
}

// The ROMs a PC88.rom gives a preset that writing these would take away, so they're written as files
// too: the preset's own PC88.rom goes (*retire) when a BASIC ROM or DISK.rom is written, and M88 reads
// the BASIC ROMs as files only when N88.rom is one (Memory::LoadROM)
std::vector<int> RomIdentDialog::SplitRoles(int m, const std::vector<int>& written, bool* retire)
{
	bool basic = false, any = false;
	for (int r : written)
		basic |= r < disk, any |= r <= disk;
	*retire = any && Exists(Join(Join(biosdir, Machine::Get(m).id), "PC88.rom"));
	std::vector<int> out;
	for (int r = 0; r <= disk; r++)
	{
		if (std::find(written.begin(), written.end(), r) != written.end())
			continue;
		const std::string& src = installed[m][r].path;
		bool frompc88 = src.size() >= 8 && !_stricmp(src.c_str() + src.size() - 8, "PC88.rom");
		if (frompc88 && (*retire || (r < disk && basic)))
			out.push_back(r);
	}
	return out;
}

int RomIdentDialog::WriteROMs(int m, const std::vector<std::pair<int, std::vector<uint8>>>& roms, const std::vector<Note>& notes, std::wstring* failed)
{
	std::string dir = Join(biosdir, Machine::Get(m).id);
	CreateDirectory(dir.c_str(), 0);
	auto keepold = [](const std::string& path)
	{
		std::string old = path + ".old";
		return MoveFileEx(path.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
	};
	std::vector<int> written;
	for (auto& rom : roms)
		written.push_back(rom.first);
	bool retire;
	std::vector<std::pair<int, std::vector<uint8>>> all = roms;
	for (int r : SplitRoles(m, written, &retire))
	{
		std::vector<std::vector<uint8>> now = CollectSet(m, false);
		if (!now[r].empty())
			all.push_back(std::make_pair(r, now[r]));
	}
	if (retire)
	{
		std::string p = Join(dir, "PC88.rom");
		if (!keepold(p))
		{
			*failed += L"\n    " + Wide(p);
			return 0;
		}
	}
	int done = 0;
	for (auto& rom : all)
	{
		std::string dest = Join(dir, roles[rom.first]);
		bool ok = !rom.second.empty() && (!Exists(dest) || keepold(dest));
		if (ok)
		{
			HANDLE h = CreateFile(dest.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
			DWORD put = 0;
			ok = h != INVALID_HANDLE_VALUE && WriteFile(h, &rom.second[0], DWORD(rom.second.size()), &put, 0) && put == rom.second.size();
			if (h != INVALID_HANDLE_VALUE)
				CloseHandle(h);
			if (!ok)
				DeleteFile(dest.c_str());
		}
		if (ok)
			done++;
		else
			*failed += L"\n    " + Wide(dest);
	}
	std::vector<std::pair<std::string, std::string>> crcnotes;
	for (auto& n : notes)
		crcnotes.push_back(std::make_pair(std::string(roles[n.role]), n.text));
	WriteCRCList(dir, crcnotes);
	if (done && std::find(touched.begin(), touched.end(), Machine::Get(m).id) == touched.end())
		touched.push_back(Machine::Get(m).id);
	return done;
}

void RomIdentDialog::Install()
{
	Stop();
	struct Copy
	{
		int model, role;
		Found from;
		std::string sha1, note;
		bool replace;			// the preset's folder has another file of that name
		bool standin;
	};
	std::vector<Copy> copies;
	EnterCriticalSection(&cs);
	for (int m = 0; m < Machine::Count(); m++)
		for (int r = 0; r < nroles; r++)
		{
			int fi;
			std::string sha1;
			State s = CellState(r, m, &fi, &sha1);
			if ((s != sfound && s != sstandin) || fi < 0)
				continue;
			Copy c;
			c.model = m, c.role = r, c.from = found[fi], c.sha1 = sha1, c.standin = s == sstandin;
			c.replace = Exists(Join(Join(biosdir, Machine::Get(m).id), roles[r]));
			if (c.standin)
				for (auto& p : c.from.parts)
					if (p.sha1 == sha1)
						c.note = "stand-in: " + DumpName(p) + " (Find BIOS Files)";
			copies.push_back(c);
		}
	LeaveCriticalSection(&cs);

	// stand-ins only for a preset that boots with them
	HCURSOR cursor = SetCursor(LoadCursor(0, IDC_WAIT));
	std::wstring leftout;
	for (int m = 0; m < Machine::Count(); m++)
	{
		bool any = false;
		for (auto& c : copies)
			any |= c.model == m && c.standin;
		if (!any)
			continue;
		std::string report;
		Boot b = TestSet(m, CollectSet(m), &report);
		if (b == bok)
			continue;
		// named when the stand-ins are what fails; a preset that lacks its own ROMs isn't news
		if (b == bfail)
			leftout += (leftout.empty() ? L"" : L", ") + Wide(Machine::Get(m).id);
		copies.erase(std::remove_if(copies.begin(), copies.end(), [&](const Copy& c) { return c.model == m && c.standin; }), copies.end());
	}
	SetCursor(cursor);
	std::wstring leftnote = leftout.empty() ? std::wstring()
		: Lang::TF(L"Stand-ins left out for %1: the boot test doesn't pass with them.", leftout);
	if (copies.empty())
	{
		Lang::MessageBox(hdlg, Lang::TW(L"No ROM found is missing from a preset's folder.") + (leftnote.empty() ? L"" : L"\n\n" + leftnote),
			L"M88-Custom", MB_ICONINFORMATION | MB_OK);
		return;
	}

	// what will happen, preset by preset
	std::wstring list;
	int replaced = 0;
	for (int m = 0; m < Machine::Count(); m++)
	{
		std::wstring line, rep;
		std::vector<int> written;
		for (auto& c : copies)
			if (c.model == m)
			{
				line += (line.empty() ? L"" : L", ") + Wide(roles[c.role]) + (c.standin ? L" (" + Lang::TC(L"ROM cell", L"stand-in") + L")" : L"");
				if (c.replace)
					rep += (rep.empty() ? L"" : L", ") + Wide(roles[c.role]), replaced++;
				written.push_back(c.role);
			}
		if (line.empty())
			continue;
		bool retire;
		std::wstring split;
		for (int r : SplitRoles(m, written, &retire))
			split += (split.empty() ? L"" : L", ") + Wide(roles[r]);
		if (retire)
			rep += (rep.empty() ? L"" : L", ") + std::wstring(L"PC88.rom"), replaced++;
		list += L"    " + Wide(Machine::Get(m).id) + L": " + line + L"\n";
		if (!rep.empty())
			list += L"        " + Lang::TF(L"replaces %1 (kept as .old)", rep) + L"\n";
		if (!split.empty())
			list += L"        " + Lang::TF(L"also %1, taken from PC88.rom, so that M88 reads the new files", split) + L"\n";
	}
	std::wstring q = Lang::TF(L"Copy these ROMs into the presets' folders in\n    %1\n\n", Wide(biosdir)) + list;
	if (replaced)
		q += L"\n" + Lang::TW(L"A file that is replaced is renamed to .old, not deleted.") + L"\n";
	if (!leftnote.empty())
		q += L"\n" + leftnote + L"\n";
	q += L"\n" + Lang::TW(L"The files found stay where they are: they are copied, not moved.");
	if (Lang::MessageBox(hdlg, q, L"M88-Custom", MB_ICONQUESTION | MB_OKCANCEL) != IDOK)
		return;

	cursor = SetCursor(LoadCursor(0, IDC_WAIT));
	int done = 0, dirs = 0;
	std::wstring failed;
	for (int m = 0; m < Machine::Count(); m++)
	{
		std::vector<std::pair<int, std::vector<uint8>>> roms;
		std::vector<Note> notes;
		for (auto& c : copies)
		{
			if (c.model != m)
				continue;
			std::vector<uint8> data;
			if (!ReadDump(c.from, c.sha1, &data) || data.empty())
			{
				failed += L"\n    " + Wide(Join(Join(biosdir, Machine::Get(m).id), roles[c.role]));
				continue;
			}
			roms.push_back(std::make_pair(c.role, data));
			if (!c.note.empty())
				notes.push_back(Note{ c.role, c.note });
		}
		if (roms.empty())
			continue;
		int n = WriteROMs(m, roms, notes, &failed);
		done += n;
		dirs += n > 0;
	}
	SetCursor(cursor);

	ReadInstalled();
	boot.clear();
	FillGrid();
	std::wstring msg = Lang::TF(L"ROM files copied: %1 (preset folders: %2).", std::to_wstring(done), std::to_wstring(dirs));
	if (!failed.empty())
		msg += L"\n\n" + Lang::TW(L"These couldn't be written:") + failed;
	Lang::MessageBox(hdlg, msg, L"M88-Custom", (failed.empty() ? MB_ICONINFORMATION : MB_ICONWARNING) | MB_OK);
}

// ---------------------------------------------------------------------------
//	a file found, used for a preset by hand (right-click): a dump the table doesn't know, or a known one
//	for a model it isn't listed for; boot-tested first, installed only when asked

void RomIdentDialog::UseFor(int row, POINT at)
{
	if (row < 0 || row >= int(rowmap.size()) || rowmap[row].second < 0)
		return;
	Stop();
	EnterCriticalSection(&cs);
	Found f = found[rowmap[row].first];
	LeaveCriticalSection(&cs);
	if (rowmap[row].second >= int(f.parts.size()))
		return;
	RomDB::Part p = f.parts[rowmap[row].second];

	// the ROMs it can be: its own when known, else those of its size
	std::vector<int> can;
	auto add = [&](const char* name)
	{
		for (int r = 0; r < nroles; r++)
			if (!_stricmp(roles[r], name) && std::find(can.begin(), can.end(), r) == can.end())
				can.push_back(r);
	};
	if (p.known && !p.known->IsVA())
		add(p.known->file.c_str());
	else if (!p.known && !p.role.empty() && f.size == 0x1c000 && rowmap[row].second > 0)
		add(p.role.c_str());
	if (can.empty())			// unknown, or a ROM M88 doesn't read by that name
		switch (p.size)
		{
		case 0x800:		add("DISK.rom"), add("FONT.rom"); break;
		case 0x1800:	add("FONT.rom"); break;
		case 0x2000:	add("N88_0.rom"), add("N88_1.rom"), add("N88_2.rom"), add("N88_3.rom"), add("DISK.rom"); break;
		case 0x8000:	add("N88.rom"), add("N80.rom"); break;
		case 0x10000:	add("CDBIOS.rom"); break;
		case 0x20000:	add("KANJI1.rom"), add("KANJI2.rom"); break;
		case 0x80000:	add("JISYO.rom"); break;
		}

	HMENU menu = CreatePopupMenu();
	std::wstring head = Lang::TW(L"Use for a preset");
	AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, head.c_str());
	AppendMenuW(menu, MF_SEPARATOR, 0, 0);
	for (int r : can)
	{
		HMENU sub = CreatePopupMenu();
		for (int m = 0; m < Machine::Count(); m++)
		{
			EnterCriticalSection(&cs);
			State s = CellState(r, m, 0);
			LeaveCriticalSection(&cs);
			if (s == snone)
				continue;
			std::wstring t = Wide(Machine::Get(m).id) + L"\t" + Wide(Machine::Get(m).name);
			AppendMenuW(sub, MF_STRING, 1 + r * 64 + m, t.c_str());
		}
		std::wstring t = Lang::TF(L"As %1", Wide(roles[r]));
		AppendMenuW(menu, MF_POPUP | (GetMenuItemCount(sub) ? 0 : MF_GRAYED), UINT_PTR(sub), t.c_str());
	}
	if (can.empty())
	{
		std::wstring t = Lang::TW(L"(not a size a PC-8801 ROM comes in)");
		AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, t.c_str());
	}
	int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, at.x, at.y, 0, hdlg, 0);
	DestroyMenu(menu);
	if (cmd <= 0)
		return;
	int r = (cmd - 1) / 64, m = (cmd - 1) % 64;

	std::vector<uint8> data;
	if (!ReadDump(f, p.sha1, &data) || data.empty())
	{
		Lang::MessageBox(hdlg, Lang::TF(L"%1 couldn't be read.", f.path), L"M88-Custom", MB_ICONWARNING | MB_OK);
		return;
	}
	// what the preset reads now, with this in place
	HCURSOR cursor = SetCursor(LoadCursor(0, IDC_WAIT));
	std::vector<std::vector<uint8>> set = CollectSet(m, false);
	set[r] = data;
	std::string report;
	Boot b = TestSet(m, set, &report);
	SetCursor(cursor);
	const wchar_t* verdict = b == bok ? L"boots" : b == bfail ? L"fails" : b == bcant ? L"no start" : L"incomplete";
	std::wstring name = f.path + (f.inner.empty() ? L"" : L" | " + f.inner);
	std::wstring q = Lang::TF(L"Boot test of %1 with this file as %2:", Wide(Machine::Get(m).name), Wide(roles[r]))
		+ L" " + Lang::TC(L"ROM cell", verdict) + L"\n    " + Wide(report) + L"\n\n" + name + L"\n\n";
	int ask;
	if (b == bok)
		ask = Lang::MessageBox(hdlg, q + Lang::TF(L"Copy it into %1 as %2? A file it replaces is kept as .old.",
			Wide(Join(biosdir, Machine::Get(m).id)), Wide(roles[r])), L"M88-Custom", MB_ICONQUESTION | MB_OKCANCEL);
	else
		ask = Lang::MessageBox(hdlg, q + Lang::TF(L"The preset may not work with it. Install it anyway, into %1 as %2? A file it replaces is kept as .old.",
			Wide(Join(biosdir, Machine::Get(m).id)), Wide(roles[r])), L"M88-Custom", MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2);
	if (ask != IDOK && ask != IDYES)
		return;

	std::vector<Note> notes(1, Note{ r, "chosen by hand, " + DumpName(p) + " (Find BIOS Files; boot test: " + std::string(b == bok ? "boots" : b == bfail ? "fails" : b == bcant ? "no start" : "incomplete") + ")" });
	std::wstring failed;
	WriteROMs(m, std::vector<std::pair<int, std::vector<uint8>>>(1, std::make_pair(r, data)), notes, &failed);
	ReadInstalled();
	boot.clear();
	FillGrid();
	ShowStatus();
	if (!failed.empty())
		Lang::MessageBox(hdlg, Lang::TW(L"These couldn't be written:") + failed, L"M88-Custom", MB_ICONWARNING | MB_OK);
}

// ---------------------------------------------------------------------------
//	adding folders and files

static int CALLBACK BrowseStart(HWND hwnd, UINT msg, LPARAM, LPARAM data)
{
	if (msg == BFFM_INITIALIZED && data)
		SendMessageW(hwnd, BFFM_SETSELECTIONW, TRUE, data);
	return 0;
}

void RomIdentDialog::AddFolder()
{
	static std::wstring last;
	HRESULT hr = CoInitializeEx(0, COINIT_APARTMENTTHREADED);
	BROWSEINFOW bi = {};
	wchar_t name[MAX_PATH];
	std::wstring title = Lang::TW(L"The folder to look for ROMs in (its subfolders, zip and 7z archives too)");
	bi.hwndOwner = hdlg;
	bi.pszDisplayName = name;
	bi.lpszTitle = title.c_str();
	bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;		// a path can be pasted
	bi.lpfn = BrowseStart;
	bi.lParam = last.empty() ? 0 : LPARAM(last.c_str());
	LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
	if (pidl)
	{
		wchar_t path[MAX_PATH * 2];
		if (SHGetPathFromIDListW(pidl, path) && path[0])
		{
			last = path;
			std::wstring p = path;
			if (p.size() > 3 && p.back() == L'\\')
				p.pop_back();
			Queue(p);
		}
		CoTaskMemFree(pidl);
	}
	if (SUCCEEDED(hr))
		CoUninitialize();
}

void RomIdentDialog::AddFiles()
{
	std::vector<wchar_t> buf(32768, 0);
	std::wstring filter = Lang::TW(L"ROMs and archives") + L" (*.rom; *.bin; *.zip; *.7z)";
	filter.push_back(0);
	filter += L"*.rom;*.bin;*.zip;*.7z";
	filter.push_back(0);
	filter += Lang::TW(L"All files") + L" (*.*)";
	filter.push_back(0);
	filter += L"*.*";
	filter.push_back(0);
	OPENFILENAMEW ofn = {};
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = hdlg;
	ofn.lpstrFilter = filter.c_str();
	ofn.lpstrFile = &buf[0];
	ofn.nMaxFile = DWORD(buf.size());
	ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
	if (!GetOpenFileNameW(&ofn))
		return;
	std::wstring first = &buf[0];
	const wchar_t* p = &buf[0] + first.size() + 1;
	if (!*p)
	{
		Queue(first);			// one file
		return;
	}
	for (; *p; p += wcslen(p) + 1)
		Queue(first + (first.back() == L'\\' ? L"" : L"\\") + p);
}

// ---------------------------------------------------------------------------
//	the window

void RomIdentDialog::Init(HWND h)
{
	hdlg = h;
	// its own background isn't drawn over the controls, then they over it (a resize flickered)
	SetWindowLongPtr(hdlg, GWL_STYLE, GetWindowLongPtr(hdlg, GWL_STYLE) | WS_CLIPCHILDREN);
	Lang::TranslateWindow(hdlg);
	grid = GetDlgItem(hdlg, IDC_RI_GRID);
	files = GetDlgItem(hdlg, IDC_RI_FILES);
	UINT dpi = Dpi::GetForWindow(hdlg);
	auto px = [&](int v) { return MulDiv(v, dpi, 96); };

	ListView_SetExtendedListViewStyle(grid, LVS_EX_DOUBLEBUFFER);		// (the grid lines: GridDraw)
	ListView_SetExtendedListViewStyle(files, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);

	LVCOLUMNW c = {};
	c.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
	std::wstring t = Lang::TW(L"ROM");
	c.pszText = (LPWSTR) t.c_str();
	c.cx = px(96);
	SendMessageW(grid, LVM_INSERTCOLUMNW, 0, (LPARAM) &c);
	c.fmt = LVCFMT_CENTER;
	for (int m = 0; m < Machine::Count(); m++)
	{
		std::wstring id = Wide(Machine::Get(m).id);
		c.pszText = (LPWSTR) id.c_str();
		c.cx = px(50);
		SendMessageW(grid, LVM_INSERTCOLUMNW, m + 1, (LPARAM) &c);
	}
	for (int r = 0; r < nroles; r++)
	{
		std::wstring name = Wide(roles[r]);
		LVITEMW it = {};
		it.mask = LVIF_TEXT;
		it.iItem = r;
		it.pszText = (LPWSTR) name.c_str();
		SendMessageW(grid, LVM_INSERTITEMW, 0, (LPARAM) &it);
	}
	{
		std::wstring name = Lang::TW(L"Boot test");
		LVITEMW it = {};
		it.mask = LVIF_TEXT;
		it.iItem = bootrow;
		it.pszText = (LPWSTR) name.c_str();
		SendMessageW(grid, LVM_INSERTITEMW, 0, (LPARAM) &it);
	}
	for (int x = 0; x < nextras; x++)
	{
		std::wstring name = Wide(extras[x]);
		LVITEMW it = {};
		it.mask = LVIF_TEXT;
		it.iItem = firstextra + x;
		it.pszText = (LPWSTR) name.c_str();
		SendMessageW(grid, LVM_INSERTITEMW, 0, (LPARAM) &it);
	}

	static const wchar_t* const heads[] = { L"File", L"Size", L"CRC32", L"ROM", L"Models", L"Note" };
	static const int widths[] = { 330, 60, 70, 84, 150, 300 };
	for (int i = 0; i < 6; i++)
	{
		LVCOLUMNW fc = {};
		fc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
		fc.fmt = i == 1 ? LVCFMT_RIGHT : LVCFMT_LEFT;
		std::wstring h = Lang::TW(heads[i]);
		fc.pszText = (LPWSTR) h.c_str();
		fc.cx = px(widths[i]);
		SendMessageW(files, LVM_INSERTCOLUMNW, i, (LPARAM) &fc);
	}

	ReadInstalled();
	FillGrid();

	RECT r;
	GetWindowRect(hdlg, &r);
	minw = r.right - r.left, minh = r.bottom - r.top;
	// as large as the grid needs, within the work area
	HMONITOR mon = MonitorFromWindow(hdlg, MONITOR_DEFAULTTONEAREST);
	MONITORINFO mi = { sizeof(mi) };
	GetMonitorInfo(mon, &mi);
	int gw = px(96) + px(56) * Machine::Count() + px(40);
	int w = Hi(minw, Lo(gw, int(mi.rcWork.right - mi.rcWork.left)));
	int hgt = Hi(minh, Lo(px(760), int(mi.rcWork.bottom - mi.rcWork.top)));
	int x = Hi(int(mi.rcWork.left), Lo(int(r.left), int(mi.rcWork.right) - w));
	int y = Hi(int(mi.rcWork.top), Lo(int(r.top), int(mi.rcWork.bottom) - hgt));
	SetWindowPos(hdlg, 0, x, y, w, hgt, SWP_NOZORDER | SWP_NOACTIVATE);
	Layout();

	DragAcceptFiles(hdlg, TRUE);
	SetTimer(hdlg, timerid, 150, 0);
	ShowStatus();
	for (auto& p : startpaths)
		Queue(p);
	SetDlgItemTextW(hdlg, IDC_RI_DETAIL, Lang::TW(L"Click a cell to see which file it is.").c_str());
	// (longer than a dialog template's text may be)
	SetDlgItemTextW(hdlg, IDC_RI_LEGEND, Lang::TW(L"OK: M88 reads the right dump.   found: a file found holds it.   stand-in: another model's dump of that ROM.   "
		L"other: M88 reads another dump.   missing: M88 has none.   optional: not needed with KANJI1.rom.   Blank: the model has no such ROM.   "
		L"Right-click a file found to use it for a preset.").c_str());
	// (a sentence of its own, so the line above keeps its translation)
	std::wstring legend(GetWindowTextLengthW(GetDlgItem(hdlg, IDC_RI_LEGEND)) + 1, 0);
	legend.resize(GetDlgItemTextW(hdlg, IDC_RI_LEGEND, &legend[0], int(legend.size())));
	legend += L"   " + Lang::TW(L"in use: an optional ROM M88 reads, for the PC-8001mkII SR's modes (no PC-8801 needs it).");
	SetDlgItemTextW(hdlg, IDC_RI_LEGEND, legend.c_str());
}

void RomIdentDialog::Layout()
{
	RECT cr;
	GetClientRect(hdlg, &cr);
	RECT du = { 7, 14, 4, 9 };				// margin, button height, gap, a line of text
	MapDialogRect(hdlg, &du);
	int m = du.left, bh = du.top, gap = du.right, line = du.bottom;
	int W = cr.right - 2 * m;
	// (each step of a resize: the lists don't draw until all is placed, the controls move together, and
	// the window is drawn once at the end; drawing after each change made a resize lag)
	SendMessage(grid, WM_SETREDRAW, false, 0);
	SendMessage(files, WM_SETREDRAW, false, 0);
	HDWP dwp = BeginDeferWindowPos(16);
	auto place = [&](int id, int x, int y, int w, int h)
	{
		HWND c = GetDlgItem(hdlg, id);
		if (id == IDC_RI_GRID)		// its size is read back below: placed now
			SetWindowPos(c, 0, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
		else if (dwp)
			dwp = DeferWindowPos(dwp, c, 0, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
		else
			SetWindowPos(c, 0, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
	};
	auto width = [&](int id)
	{
		RECT r;
		GetWindowRect(GetDlgItem(hdlg, id), &r);
		return int(r.right - r.left);
	};
	int x = m, y = m;
	for (int id : { IDC_RI_ADDFOLDER, IDC_RI_ADDFILES, IDC_RI_STOP, IDC_RI_CLEAR, IDC_RI_BOOTTEST, IDC_RI_INSTALL, IDC_RI_STANDINS })
	{
		int w = width(id);
		place(id, x, y, w, bh);
		x += w + gap;
	}
	y += bh + gap;
	place(IDC_RI_STATUS, m, y, W, line * 2);
	y += line * 2 + gap;

	// the grid: its header and every row, no scroll bar
	RECT ir = {}, hr = {};
	ListView_GetItemRect(grid, 0, &ir, LVIR_BOUNDS);
	GetWindowRect(ListView_GetHeader(grid), &hr);
	int gh = (hr.bottom - hr.top) + (ir.bottom - ir.top) * nrows + GetSystemMetrics(SM_CYEDGE) * 2 + 2;
	place(IDC_RI_GRID, m, y, W, gh);
	// the model columns share the width left by the first
	RECT gc;
	GetClientRect(grid, &gc);
	int first = ListView_GetColumnWidth(grid, 0);
	int each = Hi((gc.right - first) / Machine::Count(), MulDiv(36, Dpi::GetForWindow(hdlg), 96));
	for (int c = 1; c <= Machine::Count(); c++)
		ListView_SetColumnWidth(grid, c, each);
	y += gh + gap;
	place(IDC_RI_LEGEND, m, y, W, line * 3);
	y += line * 3 + gap / 2;
	place(IDC_RI_DETAIL, m, y, W, line * 2);
	y += line * 2 + gap;
	place(IDC_RI_FILESLABEL, m, y, W, line);
	y += line + gap / 2;
	int bottom = cr.bottom - m - bh - gap;
	place(IDC_RI_FILES, m, y, W, Hi(bottom - y, line * 3));
	int cw = width(IDOK);
	place(IDOK, cr.right - m - cw, cr.bottom - m - bh, cw, bh);
	place(IDC_RI_OPENBIOS, m, cr.bottom - m - bh, width(IDC_RI_OPENBIOS), bh);
	if (dwp)
		EndDeferWindowPos(dwp);
	SendMessage(grid, WM_SETREDRAW, true, 0);
	SendMessage(files, WM_SETREDRAW, true, 0);
	RedrawWindow(hdlg, 0, 0, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

INT_PTR RomIdentDialog::DlgProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_INITDIALOG:
		Init(h);
		SetFocus(GetDlgItem(h, IDC_RI_ADDFOLDER));
		return false;

	case WM_DESTROY:
		KillTimer(h, timerid);
		Stop();
		return false;

	case WM_TIMER:
		if (wp == timerid)
			ShowStatus();
		return true;

	case WM_SIZE:
		Layout();
		return true;

	case WM_GETMINMAXINFO:
		if (minw)
		{
			((MINMAXINFO*) lp)->ptMinTrackSize.x = minw;
			((MINMAXINFO*) lp)->ptMinTrackSize.y = minh;
		}
		return true;

	case WM_DROPFILES:
	{
		HDROP drop = (HDROP) wp;
		UINT n = DragQueryFileW(drop, 0xffffffff, 0, 0);
		for (UINT i = 0; i < n; i++)
		{
			wchar_t path[MAX_PATH * 2];
			if (DragQueryFileW(drop, i, path, MAX_PATH * 2))
				Queue(path);
		}
		DragFinish(drop);
		return true;
	}

	case WM_NOTIFY:
	{
		NMHDR* nm = (NMHDR*) lp;
		if (nm->hwndFrom == grid && nm->code == NM_CUSTOMDRAW)
		{
			SetWindowLongPtr(h, DWLP_MSGRESULT, GridDraw((NMLVCUSTOMDRAW*) lp));
			return true;
		}
		if (nm->hwndFrom == grid && nm->code == NM_CLICK)
		{
			NMITEMACTIVATE* a = (NMITEMACTIVATE*) lp;
			LVHITTESTINFO hit = {};
			hit.pt = a->ptAction;
			if (ListView_SubItemHitTest(grid, &hit) >= 0)
				ShowCell(hit.iItem, hit.iSubItem);
			return true;
		}
		if (nm->hwndFrom == files && nm->code == NM_RCLICK)
		{
			POINT pt;
			GetCursorPos(&pt);
			UseFor(((NMITEMACTIVATE*) lp)->iItem, pt);
			return true;
		}
		return false;
	}

	case WM_COMMAND:
		switch (LOWORD(wp))
		{
		case IDC_RI_ADDFOLDER:
			AddFolder();
			return true;
		case IDC_RI_ADDFILES:
			AddFiles();
			return true;
		case IDC_RI_BOOTTEST:
			BootTestAll();
			return true;
		case IDC_RI_STANDINS:
			standins = IsDlgButtonChecked(h, IDC_RI_STANDINS) == BST_CHECKED;
			boot.clear();
			FillGrid();
			ShowStatus();
			InvalidateRect(grid, 0, FALSE);
			return true;
		case IDC_RI_INSTALL:
			Install();
			ShowStatus();
			return true;
		case IDC_RI_OPENBIOS:		// (as Extra -> BIOS had: the folder M88 reads the ROMs from)
			ShellExecute(h, "explore", biosdir.c_str(), 0, 0, SW_SHOWNORMAL);
			return true;
		case IDC_RI_STOP:
			Stop();
			ShowStatus();
			return true;
		case IDC_RI_CLEAR:
			Stop();
			EnterCriticalSection(&cs);
			found.clear();
			looked = 0, errors = 0;
			lasterror.clear();
			LeaveCriticalSection(&cs);
			ListView_DeleteAllItems(files);
			rowmap.clear();
			shown = 0;
			boot.clear();
			ReadInstalled();
			FillGrid();
			ShowStatus();
			return true;
		case IDOK:
		case IDCANCEL:
			EndDialog(h, true);
			return true;
		}
		return false;

	case WM_CLOSE:
		EndDialog(h, false);
		return true;
	}
	return false;
}

INT_PTR CALLBACK RomIdentDialog::DlgProcGate(HWND hwnd, UINT m, WPARAM w, LPARAM l)
{
	RomIdentDialog* dlg;
	if (m == WM_INITDIALOG)
	{
		dlg = reinterpret_cast<RomIdentDialog*>(l);
		SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR) dlg);
	}
	else
		dlg = (RomIdentDialog*) GetWindowLongPtr(hwnd, GWLP_USERDATA);
	return dlg ? dlg->DlgProc(hwnd, m, w, l) : FALSE;
}
