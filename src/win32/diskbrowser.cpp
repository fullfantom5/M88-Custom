// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Disk browser
// ---------------------------------------------------------------------------
//	The disk images (.d88, .fdx, .zip, .7z) of one folder, chosen once and kept in M88.ini, in a list that
//	scrolls. A double click or Enter puts the selected one in the drives, as a drop on the main window
//	does; the right click offers the other ways. No going up or down folders: one folder only.
//
//	Putting a disk in while a game runs is where things go wrong: the running game doesn't know its
//	disk changed and may write its data (a save) onto the new disk, straight into a .d88 file or into
//	a zip's working copy in Saves\. So, unless both drives are empty, a double click asks first:
//	"Insert and reset" (the default: drive 1, the set's next disk in drive 2 as a drop does, then a
//	reset, so the old game stops before anything is written), or drive 1 or 2 only without a reset,
//	for a game that asks for another of its own disks. Putting a disk that doesn't look like the same
//	game's (another file, a name not like the one in drive 1) in without a reset warns again. Nothing
//	is put in while a drive's lamp is on (the game may be saving). "Don't ask again" makes the double
//	click insert and reset at once; the right click menu turns asking back on.
//
//	Large folders: the folder is read on a thread (a network folder can be slow) and only file names,
//	sizes and dates are read, nothing inside the files; only the rows in view are drawn. A thread
//	watches the folder and the list follows when files come and go. Typing filters the list (Japanese
//	input works: the IME composes in the box, kanji included; every
//	word must appear; upper/lower case, full/half width and hiragana/katakana are the same), Esc
//	clears it. Names are shown as Windows has them; a file whose name M88 can't be given (characters
//	outside the Japanese code page, with no short name to use instead) is shown dimmed.
//
//	A monitor window like Overview: it stays open, docks and snaps, Ctrl+wheel sizes it, and it is
//	drawn with GDI+ in the same colours. It isn't a debug window, so Hide debug windows leaves it.

#include "headers.h"
#include "resource.h"
#include "diskbrowser.h"
#include "88config.h"
#include "misc.h"
#include "lang.h"			// m88-custom: the pane is drawn in the UI language
#include "winexapi.h"
#include <shlobj.h>
#include <shellapi.h>
#include <imm.h>
#include <algorithm>
#include "gdipdraw.h"
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "imm32.lib")

extern "C" __declspec(dllimport) int WINAPI StrCmpLogicalW(LPCWSTR, LPCWSTR);

using namespace PC8801;
using namespace Gdiplus;

namespace
{
	using GdipDraw::C;
	using GdipDraw::RoundRect;
	using GdipDraw::FillRound;
	using GdipDraw::DrawRound;

	const char section[] = "MonitorDiskBrowser";
	enum { WM_LISTED = WM_APP + 0x341, WM_CHANGED = WM_APP + 0x342 };
	enum { timer_relist = 2 };

	// the colours: Sound meter's
	const COLORREF bgtop = RGB(0x15, 0x17, 0x2c), bgbottom = RGB(0x08, 0x09, 0x15);
	const COLORREF track = RGB(0x1c, 0x20, 0x38), trackline = RGB(0x2a, 0x2e, 0x4c);
	const COLORREF headtext = RGB(0xc9, 0xd1, 0xf0), headline = RGB(0x7a, 0x8c, 0xc8);
	const COLORREF textoff = RGB(0x5c, 0x62, 0x83), textmid = RGB(0x9a, 0xa2, 0xc6), texton = RGB(0xe8, 0xea, 0xf6);
	const COLORREF sand = RGB(0xf2, 0xc4, 0x6d), coral = RGB(0xf2, 0x77, 0x7a);
	const COLORREF teal = RGB(0x4f, 0xd6, 0xc0), periwinkle = RGB(0x7a, 0xa8, 0xff), lavender = RGB(0xa9, 0x9c, 0xff);
	const COLORREF white = RGB(0xff, 0xff, 0xff);

	RECT R(const RectF& r)
	{
		RECT x = { LONG(r.X), LONG(r.Y), LONG(r.X + r.Width), LONG(r.Y + r.Height) };
		return x;
	}

	bool In(const RECT& r, int x, int y)
	{
		return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
	}

	std::wstring Wide(const char* s, UINT cp = CP_ACP)
	{
		int n = MultiByteToWideChar(cp, 0, s, -1, 0, 0);
		if (n <= 1)
			return std::wstring();
		std::wstring w(n - 1, 0);
		MultiByteToWideChar(cp, 0, s, -1, &w[0], n);
		return w;
	}

	// s in the code page M88 uses for paths; false when a character can't be put in it
	bool Narrow(const std::wstring& s, std::string& out)
	{
		BOOL lossy = FALSE;
		int n = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, s.c_str(), -1, 0, 0, 0, &lossy);
		if (n <= 0 || lossy)
			return false;
		out.assign(n - 1, 0);
		WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, s.c_str(), -1, &out[0], n, 0, 0);
		return true;
	}

	// What the filter compares: katakana for hiragana, half width, lower case
	std::wstring Fold(const std::wstring& s)
	{
		if (s.empty())
			return s;
		const LCID ja = MAKELCID(MAKELANGID(LANG_JAPANESE, SUBLANG_DEFAULT), SORT_DEFAULT);
		std::wstring a = s;
		DWORD steps[2] = { LCMAP_KATAKANA | LCMAP_HALFWIDTH, LCMAP_LOWERCASE };
		for (int i = 0; i < 2; i++)
		{
			int n = LCMapStringW(ja, steps[i], a.c_str(), int(a.size()), 0, 0);
			if (n <= 0)
				continue;
			std::wstring b(n, 0);
			LCMapStringW(ja, steps[i], a.c_str(), int(a.size()), &b[0], n);
			a = b;
		}
		return a;
	}

	std::wstring BaseName(const std::wstring& path)
	{
		size_t s = path.find_last_of(L"\\/");
		std::wstring n = s == std::wstring::npos ? path : path.substr(s + 1);
		size_t d = n.find_last_of(L'.');
		return d == std::wstring::npos ? n : n.substr(0, d);
	}

	// Two names that look like disks of one game: "Ys2_A" and "Ys2_B", "JESUS (Disk 1)" and "JESUS (Disk 2)"
	bool LikeSameSet(const std::wstring& a, const std::wstring& b)
	{
		std::wstring x = Fold(BaseName(a)), y = Fold(BaseName(b));
		size_t n = 0, m = (std::min)(x.size(), y.size());
		while (n < m && x[n] == y[n])
			n++;
		return n >= 4 && n * 10 >= m * 6;
	}

	void SizeText(ULONGLONG n, WCHAR* s)
	{
		if (n < 1024 * 1024)
			wsprintfW(s, L"%d KB", int((n + 1023) / 1024));
		else
			wsprintfW(s, L"%d.%d MB", int(n / (1024 * 1024)), int(n % (1024 * 1024) * 10 / (1024 * 1024)));
	}

	void DateText(ULONGLONG t, WCHAR* s)
	{
		FILETIME ft, lt;
		SYSTEMTIME st;
		ft.dwLowDateTime = DWORD(t), ft.dwHighDateTime = DWORD(t >> 32);
		if (!FileTimeToLocalFileTime(&ft, &lt) || !FileTimeToSystemTime(&lt, &st))
		{
			*s = 0;
			return;
		}
		wsprintfW(s, L"%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
	}

	// the names in the drives, for the dialog
	std::wstring DriveName(const std::wstring& path)
	{
		if (path.empty())
			return Lang::TW(L"(empty)");
		size_t s = path.find_last_of(L"\\/");
		return s == std::wstring::npos ? path : path.substr(s + 1);
	}
}

// the fonts at a character height: a UI font with Japanese in it, as file names often are
struct DiskBrowser::Fonts
{
	int fh;
	FontFamily* family;
	Font* font;
	Font* semi;
	Font* smallf;
	Font* tiny;
	Fonts(int h) : fh(h), family(0)
	{
		static const WCHAR* const names[] = { L"Yu Gothic UI", L"Meiryo UI", L"MS UI Gothic", L"Segoe UI" };
		for (int i = 0; i < 4 && !family; i++)
		{
			family = new FontFamily(names[i]);
			if (family->GetLastStatus() != Ok)
				delete family, family = 0;
		}
		if (!family)
			family = FontFamily::GenericSansSerif()->Clone();
		font = new Font(family, h * 0.62f, FontStyleRegular, UnitPixel);
		semi = new Font(family, h * 0.62f, FontStyleBold, UnitPixel);
		smallf = new Font(family, h * 0.62f * 0.85f, FontStyleBold, UnitPixel);
		tiny = new Font(family, h * 0.62f * 0.82f, FontStyleRegular, UnitPixel);
	}
	~Fonts()
	{
		delete font, delete semi, delete smallf, delete tiny, delete family;
	}
};

struct DiskBrowser::Listing
{
	HWND hwnd;
	int generation;
	std::wstring folder;
	bool bydate;
	bool ok;
	std::vector<Entry> entries;
};

namespace
{
	struct WatchJob
	{
		HWND hwnd;
		std::wstring folder;
		HANDLE stop;
	};
}

DiskBrowser::DiskBrowser()
: folderok(false), listing(false), bydate(false), ask(true), sel(-1), hoverrow(-1), top(0), generation(0),
  listx(0), listy(0), listw(0), listh(0), rowh(1), rows(0), dragging(false), dragoffset(0),
  lastclick(0), lastclickrow(-1), caretx(0), caretsince(0), caretdrawn(false), leadbyte(0), watchthread(0), watchstop(0), gdiplus(0), fonts(0)
{
	host.ctx = 0, host.drives = 0, host.insert = 0, host.gui = 0;
	mountedA[0][0] = mountedA[1][0] = 0;
	busy[0] = busy[1] = false;
	SetRectEmpty(&rfolder), SetRectEmpty(&rchange), SetRectEmpty(&rsort), SetRectEmpty(&rfilter);
	SetRectEmpty(&rthumb), SetRectEmpty(&rtrack);
	lastclickpt.x = lastclickpt.y = 0;
}

DiskBrowser::~DiskBrowser()
{
	Watch(false);
	delete fonts;
	if (gdiplus)
		GdiplusShutdown(gdiplus);
}

bool DiskBrowser::Init(const Host& h)
{
	host = h;
	GdiplusStartupInput in;
	if (GdiplusStartup(&gdiplus, &in, 0) != Ok)
		gdiplus = 0;
	LoadSettings();
	if (!WinMonitor::Init(MAKEINTRESOURCE(IDD_DISKBROWSER), section, 70, 32))
		return false;
	SetUpdateTimer(250);
	return true;
}

// ---------------------------------------------------------------------------
//	M88.ini [MonitorDiskBrowser]: Folder, SortByDate, Ask
//	(the folder in the code page M88.ini is written in; a name that doesn't fit is kept as its short name)
//
void DiskBrowser::LoadSettings()
{
	const char* ini = GetM88IniPath();
	char buf[MAX_PATH * 2];
	GetPrivateProfileString(section, "Folder", "", buf, sizeof(buf), ini);
	folder = Wide(buf);
	if (!folder.empty())
	{
		WCHAR longer[MAX_PATH * 2];
		DWORD n = GetLongPathNameW(folder.c_str(), longer, MAX_PATH * 2);
		if (n > 0 && n < MAX_PATH * 2)
			folder = longer;
	}
	bydate = GetPrivateProfileInt(section, "SortByDate", 0, ini) != 0;
	ask = GetPrivateProfileInt(section, "Ask", 1, ini) != 0;
}

void DiskBrowser::SaveSettings()
{
	const char* ini = GetM88IniPath();
	std::string f;
	if (!Narrow(folder, f))
	{
		WCHAR shorter[MAX_PATH * 2];
		DWORD n = GetShortPathNameW(folder.c_str(), shorter, MAX_PATH * 2);
		if (!(n > 0 && n < MAX_PATH * 2 && Narrow(shorter, f)))
			f.clear();
	}
	WritePrivateProfileString(section, "Folder", f.c_str(), ini);
	WritePrivateProfileString(section, "SortByDate", bydate ? "1" : "0", ini);
	WritePrivateProfileString(section, "Ask", ask ? "1" : "0", ini);
}

// ---------------------------------------------------------------------------
//	Opened and closed
//
void DiskBrowser::Start()
{
	SetUpdateTimer(250);
	Relist();
	Watch(true);
}

void DiskBrowser::Stop()
{
	Watch(false);
	generation++;				// (a listing still on its way is dropped)
	listing = false;
	dragging = false;
}

// ---------------------------------------------------------------------------
//	Reading the folder, on a thread. Only names, sizes and dates: nothing inside the files
//
void DiskBrowser::Relist()
{
	HWND hwnd = GetHWnd();
	if (!hwnd)
		return;
	generation++;
	if (folder.empty())
	{
		entries.clear();
		folderok = false;
		listing = false;
		Refilter();
		Update();
		return;
	}
	Listing* l = new Listing;
	l->hwnd = hwnd;
	l->generation = generation;
	l->folder = folder;
	l->bydate = bydate;
	l->ok = false;
	listing = true;
	HANDLE t = CreateThread(0, 0, ListThread, l, 0, 0);
	if (t)
		CloseHandle(t);
	else
	{
		delete l;
		listing = false;
	}
	Update();
}

static bool NameLess(const std::wstring& a, const std::wstring& b)
{
	int c = StrCmpLogicalW(a.c_str(), b.c_str());
	return c < 0;
}

DWORD WINAPI DiskBrowser::ListThread(void* p)
{
	Listing* l = (Listing*) p;
	std::wstring pattern = l->folder;
	if (!pattern.empty() && pattern[pattern.size() - 1] != L'\\')
		pattern += L'\\';
	pattern += L'*';
	WIN32_FIND_DATAW fd;
	// FindExInfoBasic (no short names) and FIND_FIRST_EX_LARGE_FETCH: quicker on big and network folders (Windows 7)
	HANDLE h = FindFirstFileExW(pattern.c_str(), FINDEX_INFO_LEVELS(1), &fd, FindExSearchNameMatch, 0, 2);
	if (h == INVALID_HANDLE_VALUE)
		h = FindFirstFileExW(pattern.c_str(), FindExInfoStandard, &fd, FindExSearchNameMatch, 0, 0);
	if (h != INVALID_HANDLE_VALUE)
	{
		l->ok = true;
		do
		{
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
				continue;
			const WCHAR* ext = wcsrchr(fd.cFileName, L'.');
			if (!ext)
				continue;
			int type = !_wcsicmp(ext, L".d88") ? t_d88 : !_wcsicmp(ext, L".fdx") ? t_fdx : !_wcsicmp(ext, L".zip") ? t_zip : !_wcsicmp(ext, L".7z") ? t_7z : -1;
			if (type < 0)
				continue;
			Entry e;
			e.name = fd.cFileName;
			e.folded = Fold(e.name);
			e.size = (ULONGLONG(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
			e.time = (ULONGLONG(fd.ftLastWriteTime.dwHighDateTime) << 32) | fd.ftLastWriteTime.dwLowDateTime;
			e.type = type;
			l->entries.push_back(e);
		} while (FindNextFileW(h, &fd));
		FindClose(h);
	}
	else
		l->ok = GetLastError() == ERROR_FILE_NOT_FOUND;		// (a folder with nothing in it)

	bool bydate = l->bydate;
	std::sort(l->entries.begin(), l->entries.end(), [bydate](const Entry& a, const Entry& b)
	{
		if (bydate && a.time != b.time)
			return a.time > b.time;
		return NameLess(a.name, b.name);
	});
	if (!PostMessage(l->hwnd, WM_LISTED, 0, (LPARAM) l))
		delete l;				// (the window has gone)
	return 0;
}

void DiskBrowser::TakeListing(Listing* l)
{
	if (l->generation != generation || l->folder != folder)
	{
		delete l;
		return;
	}
	std::wstring selname = sel >= 0 && sel < int(shown.size()) ? entries[shown[sel]].name : std::wstring();
	entries.swap(l->entries);
	folderok = l->ok;
	listing = false;
	if (l->bydate != bydate)
		Sort();
	delete l;
	Refilter();
	sel = -1;
	for (size_t i = 0; i < shown.size() && !selname.empty(); i++)
		if (entries[shown[i]].name == selname)
		{
			sel = int(i);
			break;
		}
	ScrollTo(top);
	Update();
}

void DiskBrowser::Sort()
{
	bool d = bydate;
	std::sort(entries.begin(), entries.end(), [d](const Entry& a, const Entry& b)
	{
		if (d && a.time != b.time)
			return a.time > b.time;
		return NameLess(a.name, b.name);
	});
}

// ---------------------------------------------------------------------------
//	Watching the folder: a change re-reads it (once things have been quiet for 0.4 s)
//
void DiskBrowser::Watch(bool on)
{
	if (watchthread)
	{
		SetEvent(watchstop);
		WaitForSingleObject(watchthread, 3000);
		CloseHandle(watchthread);
		CloseHandle(watchstop);
		watchthread = watchstop = 0;
	}
	if (!on || folder.empty() || !GetHWnd())
		return;
	WatchJob* j = new WatchJob;
	j->hwnd = GetHWnd();
	j->folder = folder;
	j->stop = watchstop = CreateEvent(0, TRUE, FALSE, 0);
	watchthread = CreateThread(0, 0, WatchThread, j, 0, 0);
	if (!watchthread)
	{
		CloseHandle(watchstop);
		watchstop = 0;
		delete j;
	}
}

DWORD WINAPI DiskBrowser::WatchThread(void* p)
{
	WatchJob* j = (WatchJob*) p;
	HANDLE ch = FindFirstChangeNotificationW(j->folder.c_str(), FALSE,
		FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE);
	if (ch == INVALID_HANDLE_VALUE)
		WaitForSingleObject(j->stop, INFINITE);
	else
	{
		HANDLE hs[2] = { j->stop, ch };
		while (WaitForMultipleObjects(2, hs, FALSE, INFINITE) == WAIT_OBJECT_0 + 1)
		{
			PostMessage(j->hwnd, WM_CHANGED, 0, 0);
			if (!FindNextChangeNotification(ch))
				break;
		}
		FindCloseChangeNotification(ch);
	}
	delete j;
	return 0;
}

// ---------------------------------------------------------------------------
//	The filter: every word of it in the name
//
void DiskBrowser::Refilter()
{
	std::vector<std::wstring> words;
	std::wstring f = Fold(filter);
	for (size_t i = 0; i < f.size(); )
	{
		size_t j = f.find(L' ', i);
		if (j == std::wstring::npos)
			j = f.size();
		if (j > i)
			words.push_back(f.substr(i, j - i));
		i = j + 1;
	}
	shown.clear();
	shown.reserve(entries.size());
	for (size_t i = 0; i < entries.size(); i++)
	{
		bool ok = true;
		for (size_t w = 0; w < words.size() && ok; w++)
			ok = entries[i].folded.find(words[w]) != std::wstring::npos;
		if (ok)
			shown.push_back(int(i));
	}
	if (sel >= int(shown.size()))
		sel = shown.empty() ? -1 : int(shown.size()) - 1;
	ScrollTo(top);
}

void DiskBrowser::ScrollTo(int t)
{
	top = Limit(t, Max(0, int(shown.size()) - Max(1, rows)), 0);
}

void DiskBrowser::Select(int row, bool show)
{
	if (shown.empty())
	{
		sel = -1;
		Update();				// (nothing matches: what was typed still has to show)
		return;
	}
	sel = Limit(row, int(shown.size()) - 1, 0);
	if (show && rows > 0)
	{
		if (sel < top)
			ScrollTo(sel);
		else if (sel >= top + rows)
			ScrollTo(sel - rows + 1);
	}
	Update();
}

// ---------------------------------------------------------------------------
//	Paths
//
std::wstring DiskBrowser::FullPath(const Entry& e)
{
	std::wstring p = folder;
	if (!p.empty() && p[p.size() - 1] != L'\\')
		p += L'\\';
	return p + e.name;
}

// The path for M88, which opens files by names in the Japanese code page: the name as it is, or its
// short name (8.3) when it has characters the code page hasn't; "" when neither will do
std::string DiskBrowser::AnsiPath(const Entry& e)
{
	std::wstring full = FullPath(e);
	std::string a;
	if (Narrow(full, a) && a.size() < MAX_PATH)
		return a;
	WCHAR shorter[MAX_PATH * 2];
	DWORD n = GetShortPathNameW(full.c_str(), shorter, MAX_PATH * 2);
	if (n > 0 && n < MAX_PATH * 2 && Narrow(shorter, a) && a.size() < MAX_PATH)
		return a;
	return std::string();
}

// what is in the drives, as full long paths to compare with the list's
void DiskBrowser::Mounted()
{
	char p[2][MAX_PATH];
	bool b[2] = { false, false };
	p[0][0] = p[1][0] = 0;
	if (host.drives)
		host.drives(host.ctx, p, b);
	for (int d = 0; d < 2; d++)
	{
		busy[d] = b[d];
		if (!strcmp(p[d], mountedA[d]))
			continue;
		strcpy_s(mountedA[d], MAX_PATH, p[d]);
		mounted[d].clear();
		if (!p[d][0])
			continue;
		std::wstring w = Wide(p[d]);
		WCHAR full[MAX_PATH * 2], longer[MAX_PATH * 2];
		if (GetFullPathNameW(w.c_str(), MAX_PATH * 2, full, 0))
			w = full;
		DWORD n = GetLongPathNameW(w.c_str(), longer, MAX_PATH * 2);
		if (n > 0 && n < MAX_PATH * 2)
			w = longer;
		mounted[d] = w;
	}
}

void DiskBrowser::UpdateText()
{
	Mounted();
}

// ---------------------------------------------------------------------------
//	Putting a disk in
//
namespace
{
	struct AskData
	{
		std::wstring text;
		int how;
		bool noask;
	};

	INT_PTR CALLBACK AskProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
	{
		AskData* a = (AskData*) GetWindowLongPtr(hdlg, DWLP_USER);
		switch (msg)
		{
		case WM_INITDIALOG:
			SetWindowLongPtr(hdlg, DWLP_USER, lp);
			a = (AskData*) lp;
			Lang::TranslateWindow(hdlg);		// m88-custom: the buttons
			SetDlgItemTextW(hdlg, IDC_DBA_TEXT, a->text.c_str());
			{
				// over the owner's middle
				RECT o, r;
				HWND owner = GetWindow(hdlg, GW_OWNER);
				if (owner && GetWindowRect(owner, &o) && GetWindowRect(hdlg, &r))
				{
					int x = (o.left + o.right - (r.right - r.left)) / 2, y = (o.top + o.bottom - (r.bottom - r.top)) / 2;
					SetWindowPos(hdlg, 0, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
				}
			}
			SetFocus(GetDlgItem(hdlg, IDC_DBA_RESET));
			return FALSE;
		case WM_COMMAND:
			switch (LOWORD(wp))
			{
			case IDC_DBA_RESET:
			case IDC_DBA_D1:
			case IDC_DBA_D2:
				a->how = LOWORD(wp) == IDC_DBA_RESET ? DiskBrowser::insertreset : LOWORD(wp) == IDC_DBA_D1 ? DiskBrowser::drive1 : DiskBrowser::drive2;
				a->noask = IsDlgButtonChecked(hdlg, IDC_DBA_NOASK) == BST_CHECKED;
				EndDialog(hdlg, IDOK);
				return TRUE;
			case IDC_DBA_NOASK:
				// "always insert and reset": the other two would contradict it
				{
					BOOL on = IsDlgButtonChecked(hdlg, IDC_DBA_NOASK) != BST_CHECKED;
					EnableWindow(GetDlgItem(hdlg, IDC_DBA_D1), on);
					EnableWindow(GetDlgItem(hdlg, IDC_DBA_D2), on);
				}
				return TRUE;
			case IDCANCEL:
				EndDialog(hdlg, IDCANCEL);
				return TRUE;
			}
			break;
		}
		return FALSE;
	}
}

// The question before a disk goes in (double click / Enter). how: what was chosen
bool DiskBrowser::Confirm(const Entry& e, int* how)
{
	Mounted();
	if (!ask || (mounted[0].empty() && mounted[1].empty()))
	{
		*how = insertreset;
		return true;
	}
	AskData a;
	a.text = Lang::TF(L"Put \x201c%1\x201d in the drives?\n\nDrive 1:  %2\nDrive 2:  %3\n\n"
		L"A reset stops the running game, so it can't write its data onto the new disk.", e.name, DriveName(mounted[0]), DriveName(mounted[1]));
	a.how = insertreset;
	a.noask = false;
	if (host.gui)
		host.gui(host.ctx, true);
	INT_PTR r = DialogBoxParam(GetHInst(), MAKEINTRESOURCE(IDD_DISKBROWSER_ASK), GetHWnd(), AskProc, (LPARAM) &a);
	if (host.gui)
		host.gui(host.ctx, false);
	if (r != IDOK)
		return false;
	if (a.noask)
	{
		ask = false;
		SaveSettings();
	}
	*how = a.how;
	return true;
}

// A disk going into drive (0, 1) without a reset: fine when it looks like the running game's own
// (the same file or zip as a drive holds, or a name like drive 1's); otherwise asks again
bool DiskBrowser::MayGoInto(const Entry& e, int drive)
{
	Mounted();
	std::wstring full = FullPath(e);
	if (mounted[0].empty())
		return true;
	for (int d = 0; d < 2; d++)
		if (!mounted[d].empty() && !_wcsicmp(mounted[d].c_str(), full.c_str()))
			return true;
	if (LikeSameSet(e.name, mounted[0]))
		return true;
	std::wstring t = Lang::TF(L"\x201c%1\x201d doesn't look like a disk of the game in drive 1 (\x201c%2\x201d).\n\n"
		L"The running game may write its data (a save) onto it: into the file itself, or for a zip into its "
		L"working copy in Saves, which would then be used the next time that zip is opened.\n\n"
		L"Put it in drive %3 without a reset anyway?", e.name, DriveName(mounted[0]), drive ? L"2" : L"1");
	if (host.gui)
		host.gui(host.ctx, true);
	int r = Lang::MessageBox(GetHWnd(), t, L"Disk browser", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING);
	if (host.gui)
		host.gui(host.ctx, false);
	return r == IDYES;
}

void DiskBrowser::Open(int row, bool menu)
{
	HWND hwnd = GetHWnd();
	if (!hwnd)
		return;
	const Entry* e = row >= 0 && row < int(shown.size()) ? &entries[shown[row]] : 0;
	int how = -1;
	if (menu)
	{
		// the right click: the ways to put it in, and the folder's things
		enum { m_reset = 1, m_d1, m_d2, m_explorer, m_folder, m_refresh, m_name, m_date, m_ask };
		HMENU hm = CreatePopupMenu();
		UINT on = e ? MF_ENABLED : MF_GRAYED;
		AppendMenuW(hm, MF_STRING | on, m_reset, L"Insert and &reset");
		AppendMenuW(hm, MF_STRING | on, m_d1, L"Insert in drive &1 (no reset)");
		AppendMenuW(hm, MF_STRING | on, m_d2, L"Insert in drive &2 (no reset)");
		AppendMenuW(hm, MF_SEPARATOR, 0, 0);
		AppendMenuW(hm, MF_STRING | (e ? MF_ENABLED : (folder.empty() ? MF_GRAYED : MF_ENABLED)), m_explorer, L"Show in &Explorer");
		AppendMenuW(hm, MF_STRING, m_folder, L"Change &folder...");
		AppendMenuW(hm, MF_STRING | (folder.empty() ? MF_GRAYED : MF_ENABLED), m_refresh, L"Re&fresh");
		AppendMenuW(hm, MF_SEPARATOR, 0, 0);
		AppendMenuW(hm, MF_STRING | (bydate ? 0 : MF_CHECKED), m_name, L"Sort by &name");
		AppendMenuW(hm, MF_STRING | (bydate ? MF_CHECKED : 0), m_date, L"Sort by &date (newest first)");
		AppendMenuW(hm, MF_SEPARATOR, 0, 0);
		AppendMenuW(hm, MF_STRING | (ask ? MF_CHECKED : 0), m_ask, L"&Ask before inserting");
		POINT pt;
		GetCursorPos(&pt);
		if (GetKeyState(VK_APPS) < 0 || (pt.x == -1 && pt.y == -1) || !WindowFromPoint(pt) || GetAncestor(WindowFromPoint(pt), GA_ROOT) != hwnd)
		{
			// from the keyboard: at the selected row
			pt.x = listx + rowh, pt.y = listy + (Max(0, row - top) + 1) * rowh;
			ClientToScreen(hwnd, &pt);
		}
		if (host.gui)
			host.gui(host.ctx, true);
		int id = TrackPopupMenu(hm, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, 0);
		if (host.gui)
			host.gui(host.ctx, false);
		DestroyMenu(hm);
		switch (id)
		{
		case m_reset: how = insertreset; break;
		case m_d1: how = drive1; break;
		case m_d2: how = drive2; break;
		case m_explorer:
			{
				std::wstring arg = e ? L"/select,\"" + FullPath(*e) + L"\"" : L"\"" + folder + L"\"";
				ShellExecuteW(hwnd, 0, L"explorer.exe", arg.c_str(), 0, SW_SHOWNORMAL);
			}
			return;
		case m_folder:
			ChooseFolder();
			return;
		case m_refresh:
			Relist();
			return;
		case m_name:
		case m_date:
			if (bydate != (id == m_date))
			{
				bydate = id == m_date;
				SaveSettings();
				Sort();
				Refilter();
				Select(0);
			}
			return;
		case m_ask:
			ask = !ask;
			SaveSettings();
			return;
		default:
			return;
		}
		if (!e)
			return;
	}
	if (!e)
		return;

	std::string path = AnsiPath(*e);
	if (path.empty())
	{
		std::wstring t = Lang::TF(L"M88 can't open \x201c%1\x201d: its name (or its folder's) has characters M88 can't use "
			L"for a file name here, and there is no short name to use instead. Rename it to open it.", e->name);
		if (host.gui)
			host.gui(host.ctx, true);
		Lang::MessageBox(hwnd, t, L"Disk browser", MB_OK | MB_ICONINFORMATION);
		if (host.gui)
			host.gui(host.ctx, false);
		return;
	}
	if (!menu && !Confirm(*e, &how))
		return;
	if ((how == drive1 || how == drive2) && !MayGoInto(*e, how == drive2))
		return;
	Mounted();
	if (busy[0] || busy[1])
	{
		if (host.gui)
			host.gui(host.ctx, true);
		Lang::MessageBox(hwnd, Lang::TW(L"A drive is working (its lamp is on): the game may be saving.\n\nTry again when the lamp goes off."),
			L"Disk browser", MB_OK | MB_ICONINFORMATION);
		if (host.gui)
			host.gui(host.ctx, false);
		return;
	}
	if (host.insert)
		host.insert(host.ctx, path.c_str(), how);
	Update();
	OwnerFocus();
}

// back to the main window, so the keys go to the PC-8801 again
void DiskBrowser::OwnerFocus()
{
	HWND owner = GetWindow(GetHWnd(), GW_OWNER);
	if (owner)
		SetForegroundWindow(owner);
}

// ---------------------------------------------------------------------------
//	Choosing the folder (the shell's folder picker, starting at the one now)
//
static int CALLBACK BrowseProc(HWND hwnd, UINT msg, LPARAM, LPARAM data)
{
	if (msg == BFFM_INITIALIZED && data)
		SendMessageW(hwnd, BFFM_SETSELECTIONW, TRUE, data);
	return 0;
}

void DiskBrowser::ChooseFolder()
{
	HRESULT hr = CoInitializeEx(0, COINIT_APARTMENTTHREADED);
	BROWSEINFOW bi;
	memset(&bi, 0, sizeof(bi));
	WCHAR name[MAX_PATH];
	bi.hwndOwner = GetHWnd();
	bi.pszDisplayName = name;
	std::wstring title = Lang::TW(L"The folder of disk images (.d88, .fdx, .zip, .7z) to list");
	bi.lpszTitle = title.c_str();
	bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
	bi.lpfn = BrowseProc;
	bi.lParam = folder.empty() ? 0 : LPARAM(folder.c_str());
	if (host.gui)
		host.gui(host.ctx, true);
	LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
	if (host.gui)
		host.gui(host.ctx, false);
	if (pidl)
	{
		WCHAR path[MAX_PATH * 2];
		if (SHGetPathFromIDListW(pidl, path) && path[0])
		{
			folder = path;
			filter.clear();
			sel = -1, top = 0;
			entries.clear();
			shown.clear();
			SaveSettings();
			Relist();
			Watch(true);
		}
		CoTaskMemFree(pidl);
	}
	if (SUCCEEDED(hr))
		CoUninitialize();
}

// ---------------------------------------------------------------------------
//	The keys: moving, Enter, typing into the filter. Text comes as WM_CHAR, or from the IME (Japanese
//	input: kana, kanji) as WM_IME_COMPOSITION; the main loop translates this window's keys for it
//	(TakesText). What the IME is composing is drawn in the filter box, underlined, and only goes into
//	the filter when it's confirmed; the IME's candidates open under the box
//
void DiskBrowser::AddText(const std::wstring& s)
{
	bool added = false;
	for (size_t i = 0; i < s.size(); i++)
		if (s[i] >= 0x20 && s[i] != 0x7f)
			filter += s[i], added = true;
	if (!added)
		return;
	caretsince = GetTickCount();
	Refilter();
	Select(0);
}

void DiskBrowser::PlaceIme()
{
	HWND hwnd = GetHWnd();
	HIMC imc = hwnd ? ImmGetContext(hwnd) : 0;
	if (!imc)
		return;
	COMPOSITIONFORM cf;
	cf.dwStyle = CFS_POINT;
	cf.ptCurrentPos.x = caretx, cf.ptCurrentPos.y = rfilter.top;
	ImmSetCompositionWindow(imc, &cf);
	CANDIDATEFORM cand;
	cand.dwIndex = 0;
	cand.dwStyle = CFS_EXCLUDE;
	cand.ptCurrentPos.x = caretx, cand.ptCurrentPos.y = rfilter.bottom;
	cand.rcArea = rfilter;
	ImmSetCandidateWindow(imc, &cand);
	ImmReleaseContext(hwnd, imc);
}

// The filter's caret: while the window has the keys, half a second on and half off from the last letter,
// and steady while the IME composes
bool DiskBrowser::CaretOn()
{
	HWND hwnd = GetHWnd();
	return hwnd && GetFocus() == hwnd && (!comp.empty() || (GetTickCount() - caretsince) / 500 % 2 == 0);
}

int DiskBrowser::Pad()
{
	return Max(6, GetFontHeightPx() / 2);
}

int DiskBrowser::RowAt(int x, int y)
{
	if (x < listx || x >= listx + listw || y < listy || y >= listy + listh || rowh <= 0)
		return -1;
	int r = top + (y - listy) / rowh;
	return r < int(shown.size()) ? r : -1;
}

BOOL DiskBrowser::DlgProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_INITDIALOG:
		{
			BOOL r = WinMonitor::DlgProc(hdlg, msg, wp, lp);
			ShowScrollBar(hdlg, SB_VERT, FALSE);
			Lang::TranslateWindow(hdlg);		// m88-custom: the title
			Lang::Listen(hdlg);
			return r;
		}

	case WM_M88_LANGCHANGED:			// m88-custom: drawn again in the other language
		Update();
		return TRUE;

	case WM_LISTED:
		TakeListing((Listing*) lp);
		return TRUE;

	case WM_CHANGED:
		SetTimer(hdlg, timer_relist, 400, 0);
		return TRUE;

	case WM_TIMER:
		if (wp == timer_relist)
		{
			KillTimer(hdlg, timer_relist);
			Relist();
			return TRUE;
		}
		if (wp == 1)
		{
			// redrawn only when a disk went in or out, or a lamp went on or off (WinMonitor would
			// redraw every time)
			char p[2][MAX_PATH];
			bool b[2] = { false, false };
			p[0][0] = p[1][0] = 0;
			if (host.drives)
				host.drives(host.ctx, p, b);
			if (strcmp(p[0], mountedA[0]) || strcmp(p[1], mountedA[1]) || b[0] != busy[0] || b[1] != busy[1]
				|| CaretOn() != caretdrawn)		// (the caret blinks while the window has the keys)
				Update();
			return TRUE;
		}
		break;

	case WM_MOUSEWHEEL:
		if (!(GET_KEYSTATE_WPARAM(wp) & MK_CONTROL))
		{
			ScrollTo(top - GET_WHEEL_DELTA_WPARAM(wp) * 3 / WHEEL_DELTA);
			Update();
			return TRUE;
		}
		break;

	case WM_KEYDOWN:
		if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0)
			break;				// (Ctrl+C, Ctrl++ and the others: WinMonitor's)
		switch (wp)
		{
		case VK_UP:		Select(sel - 1); return TRUE;
		case VK_DOWN:	Select(sel + 1); return TRUE;
		case VK_PRIOR:	Select(sel - Max(1, rows - 1)); return TRUE;
		case VK_NEXT:	Select(sel + Max(1, rows - 1)); return TRUE;
		case VK_HOME:	Select(0); return TRUE;
		case VK_END:	Select(int(shown.size()) - 1); return TRUE;
		case VK_RETURN:	Open(sel, false); return TRUE;
		case VK_APPS:	Open(sel, true); return TRUE;
		case VK_ESCAPE:
			if (!filter.empty())
			{
				filter.clear();
				Refilter();
				Select(0);
			}
			return TRUE;
		case VK_BACK:
			if (!filter.empty())
			{
				filter.erase(filter.size() - 1);
				Refilter();
				Select(0);
			}
			return TRUE;
		case VK_F5:	case VK_F10: case VK_F11:
			break;				// (the debugger's keys: WinMonitor's)
		default:
			if (wp >= VK_F1 && wp <= VK_F24)
				break;
			return TRUE;		// (its text comes as WM_CHAR; VK_PROCESSKEY: the IME has it)
		}
		break;

	case WM_CHAR:
		{
			// the window is ANSI: a double-byte character comes in two WM_CHARs
			BYTE c = BYTE(wp);
			char mb[2];
			int n = 0;
			if (IsWindowUnicode(hdlg))
			{
				AddText(std::wstring(1, WCHAR(wp)));
				return TRUE;
			}
			if (leadbyte)
				mb[0] = char(leadbyte), mb[1] = char(c), n = 2, leadbyte = 0;
			else if (IsDBCSLeadByte(c))
				leadbyte = c;
			else
				mb[0] = char(c), n = 1;
			if (n)
			{
				WCHAR w[2];
				int k = MultiByteToWideChar(CP_ACP, 0, mb, n, w, 2);
				if (k > 0)
					AddText(std::wstring(w, k));
			}
		}
		return TRUE;

	// M88 turns the IME off at startup (WINNLSEnableIME, ui.cpp), for the PC-8801's keys; it's back on
	// only while this window has the focus, as M88's other dialogs with text do, so the IME's keys
	// (Hankaku/Zenkaku, Ctrl+Space, Caps) work in the filter and nowhere else
	case WM_SETFOCUS:
		(*EnableIME)(hdlg, TRUE);
		caretsince = GetTickCount();
		InvalidateRect(hdlg, 0, FALSE);		// the caret shows at once
		break;

	case WM_KILLFOCUS:
		(*EnableIME)(hdlg, FALSE);
		InvalidateRect(hdlg, 0, FALSE);
		break;

	case WM_ACTIVATE:
		(*EnableIME)(hdlg, LOWORD(wp) != WA_INACTIVE);
		break;

	case WM_IME_SETCONTEXT:
		{
			// we draw the composition ourselves (in the filter box): the IME shows only its candidates
			LRESULT r = DefWindowProc(hdlg, msg, wp, lp & ~ISC_SHOWUICOMPOSITIONWINDOW);
			SetWindowLongPtr(hdlg, DWLP_MSGRESULT, r);
		}
		return TRUE;

	case WM_IME_STARTCOMPOSITION:
		comp.clear();
		PlaceIme();
		return TRUE;

	case WM_IME_COMPOSITION:
		{
			HIMC imc = ImmGetContext(hdlg);
			if (imc)
			{
				std::wstring result;
				if (lp & GCS_RESULTSTR)
				{
					LONG bytes = ImmGetCompositionStringW(imc, GCS_RESULTSTR, 0, 0);
					if (bytes > 0)
					{
						result.assign(bytes / sizeof(WCHAR), 0);
						ImmGetCompositionStringW(imc, GCS_RESULTSTR, &result[0], bytes);
					}
				}
				if (lp & GCS_COMPSTR)
				{
					LONG bytes = ImmGetCompositionStringW(imc, GCS_COMPSTR, 0, 0);
					comp.assign(bytes > 0 ? bytes / sizeof(WCHAR) : 0, 0);
					if (bytes > 0)
						ImmGetCompositionStringW(imc, GCS_COMPSTR, &comp[0], bytes);
				}
				else if (lp & GCS_RESULTSTR)
					comp.clear();
				ImmReleaseContext(hdlg, imc);
				if (!result.empty())
					AddText(result);
			}
			Update();
			PlaceIme();
		}
		return TRUE;

	case WM_IME_ENDCOMPOSITION:
		comp.clear();
		Update();
		return TRUE;

	case WM_LBUTTONDOWN:
	case WM_LBUTTONDBLCLK:		// the dialog class has CS_DBLCLKS: a quick second press comes as this one
		{
			int x = (short) LOWORD(lp), y = (short) HIWORD(lp);
			SetFocus(hdlg);
			if (In(rchange, x, y) || In(rfolder, x, y))
			{
				ChooseFolder();
				return TRUE;
			}
			if (In(rsort, x, y))
			{
				bydate = !bydate;
				SaveSettings();
				Sort();
				Refilter();
				Select(0);
				return TRUE;
			}
			if (!IsRectEmpty(&rthumb) && In(rtrack, x, y))
			{
				if (In(rthumb, x, y))
				{
					dragging = true;
					dragoffset = y - rthumb.top;
					SetCapture(hdlg);
				}
				else
				{
					ScrollTo(top + (y < rthumb.top ? -1 : 1) * Max(1, rows - 1));
					Update();
				}
				return TRUE;
			}
			int row = RowAt(x, y);
			if (row < 0)
			{
				if (folder.empty() && y >= listy)
					ChooseFolder();
				return TRUE;
			}
			// a double click, told here and not by the message (the press before may have been on another
			// row, or the folder line): the same row again, soon, near
			DWORD now = GetTickCount();
			bool dbl = row == lastclickrow && now - lastclick <= GetDoubleClickTime()
				&& abs(x - lastclickpt.x) <= GetSystemMetrics(SM_CXDOUBLECLK)
				&& abs(y - lastclickpt.y) <= GetSystemMetrics(SM_CYDOUBLECLK);
			Select(row, false);
			if (dbl)
			{
				lastclickrow = -1;
				Open(row, false);
			}
			else
			{
				lastclick = now, lastclickrow = row;
				lastclickpt.x = x, lastclickpt.y = y;
			}
			return TRUE;
		}

	case WM_MOUSEMOVE:
		{
			int x = (short) LOWORD(lp), y = (short) HIWORD(lp);
			TrackGuideLeave(hdlg);
			if (dragging)
			{
				int span = (rtrack.bottom - rtrack.top) - (rthumb.bottom - rthumb.top);
				int range = int(shown.size()) - rows;
				if (span > 0 && range > 0)
				{
					ScrollTo(int(double(y - dragoffset - rtrack.top) * range / span + 0.5));
					Update();
				}
				return TRUE;
			}
			int row = RowAt(x, y);
			if (row != hoverrow)
			{
				hoverrow = row;
				Update();
			}
		}
		break;

	case WM_LBUTTONUP:
		if (dragging)
		{
			dragging = false;
			ReleaseCapture();
			return TRUE;
		}
		break;

	case WM_CAPTURECHANGED:
		dragging = false;
		break;

	case WM_MOUSELEAVE:
		guidetracking = false;
		if (hoverrow >= 0)
		{
			hoverrow = -1;
			Update();
		}
		break;

	case WM_RBUTTONUP:
		{
			int row = RowAt((short) LOWORD(lp), (short) HIWORD(lp));
			if (row >= 0)
				Select(row, false);
			Open(row, true);
		}
		return TRUE;
	}
	return WinMonitor::DlgProc(hdlg, msg, wp, lp);
}

// ---------------------------------------------------------------------------
//	All of it is drawn every time, into the picture WinMonitor keeps
//
void DiskBrowser::DrawMain(HDC dc, bool)
{
	HWND hwnd = GetHWnd();
	RECT cr;
	int fw = GetFontWidth(), fh = GetFontHeightPx();
	if (!gdiplus || !hwnd || !GetClientRect(hwnd, &cr) || fw <= 0 || fh <= 0)
	{
		WinMonitor::DrawMain(dc, true);
		return;
	}
	UpdateText();
	REAL cw = REAL(cr.right), ch = REAL(cr.bottom);

	Graphics g(dc);
	g.SetSmoothingMode(SmoothingModeAntiAlias);
	g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
	g.SetPixelOffsetMode(PixelOffsetModeHalf);
	{
		LinearGradientBrush bg(PointF(0, -1), PointF(0, (std::max)(ch, 1.0f) + 1), C(bgtop), C(bgbottom));
		g.FillRectangle(&bg, RectF(0, 0, cw, ch));
	}
	REAL pad = REAL(Pad());
	if (!fonts || fonts->fh != fh)
	{
		delete fonts;
		fonts = new Fonts(fh);
	}
	Font& font = *fonts->font;
	Font& semi = *fonts->semi;
	Font& smallf = *fonts->smallf;
	Font& tiny = *fonts->tiny;
	StringFormat left, right, center;
	left.SetLineAlignment(StringAlignmentCenter);
	left.SetFormatFlags(StringFormatFlagsNoWrap);
	left.SetTrimming(StringTrimmingEllipsisCharacter);
	right.SetAlignment(StringAlignmentFar);
	right.SetLineAlignment(StringAlignmentCenter);
	right.SetFormatFlags(StringFormatFlagsNoWrap);
	center.SetAlignment(StringAlignmentCenter);
	center.SetLineAlignment(StringAlignmentCenter);
	center.SetFormatFlags(StringFormatFlagsNoWrap);
	SolidBrush bon(C(texton)), bmid(C(textmid)), boff(C(textoff)), bhead(C(headtext));
	REAL x0 = pad, x1 = cw - pad, y = pad;
	REAL bh = fh * 1.3f;		// a button's height

	// the folder, and the button to change it
	{
		RectF tb;
		std::wstring change = Lang::TW(L"Change\x2026");
		g.MeasureString(change.c_str(), -1, &semi, PointF(0, 0), &tb);
		RectF rb(x1 - tb.Width - fw * 2, y, tb.Width + fw * 2, bh);
		SolidBrush bb(C(periwinkle, 46));
		FillRound(g, rb, bh / 2, bb);
		DrawRound(g, rb, bh / 2, C(periwinkle, 120));
		g.DrawString(change.c_str(), -1, &semi, rb, &center, &bon);
		rchange = R(rb);
		RectF rf(x0, y, rb.X - fw - x0, bh);
		SolidBrush fbk(C(track));
		FillRound(g, rf, fh * 0.35f, fbk);
		DrawRound(g, rf, fh * 0.35f, C(trackline));
		// a folder: a tab and a body
		REAL ix = rf.X + fw * 0.7f, iy = rf.Y + bh * 0.3f, iw = fh * 0.62f, ih = bh * 0.42f;
		SolidBrush ib(C(sand, 200));
		FillRound(g, RectF(ix, iy - ih * 0.18f, iw * 0.45f, ih * 0.4f), 1.5f, ib);
		FillRound(g, RectF(ix, iy, iw, ih), 2, ib);
		RectF rt(ix + iw + fw * 0.6f, rf.Y, rf.Width - (ix + iw + fw * 0.6f - rf.X) - fw * 0.5f, bh);
		if (folder.empty())
			g.DrawString(Lang::TW(L"No folder chosen: click to choose one").c_str(), -1, &font, rt, &left, &bmid);
		else
		{
			// the folders with a chevron between them (Japanese fonts draw a backslash as a yen sign); the
			// first ones left out, after an ellipsis, when it's too long
			std::vector<std::wstring> parts;
			for (size_t i = 0; i <= folder.size(); )
			{
				size_t j = folder.find(L'\\', i);
				if (j == std::wstring::npos)
					j = folder.size();
				if (j > i)
					parts.push_back(folder.substr(i, j - i));
				i = j + 1;
			}
			std::wstring t;
			for (size_t from = 0; from < parts.size(); from++)
			{
				t = from ? L"\x2026" : L"";
				for (size_t i = from; i < parts.size(); i++)
					t += (t.empty() ? L"" : L"  \x203a  ") + parts[i];
				RectF m;
				g.MeasureString(t.c_str(), -1, &font, PointF(0, 0), &m);
				if (m.Width <= rt.Width || from + 1 == parts.size())
					break;
			}
			g.DrawString(t.c_str(), -1, &font, rt, &left, folderok || listing ? (Brush*) &bon : (Brush*) &bmid);
		}
		rfolder = R(rf);
		y += bh + fh * 0.35f;
	}

	// the filter, and the order
	{
		std::wstring sorttext = Lang::TW(bydate ? L"Newest first" : L"By name");
		const WCHAR* st = sorttext.c_str();
		RectF tb;
		g.MeasureString(st, -1, &smallf, PointF(0, 0), &tb);
		RectF rs(x1 - tb.Width - fw * 2, y, tb.Width + fw * 2, bh);
		SolidBrush sb(C(lavender, 34));
		FillRound(g, rs, bh / 2, sb);
		DrawRound(g, rs, bh / 2, C(lavender, 100));
		g.DrawString(st, -1, &smallf, rs, &center, &bon);
		rsort = R(rs);
		RectF rf(x0, y, rs.X - fw - x0, bh);
		SolidBrush fbk(C(RGB(0x0c, 0x0e, 0x1f), 230));
		FillRound(g, rf, bh / 2, fbk);
		DrawRound(g, rf, bh / 2, C(filter.empty() ? trackline : teal, filter.empty() ? 255 : 160));
		// a magnifier
		REAL mx = rf.X + bh * 0.5f, my = rf.Y + bh * 0.46f, mr = bh * 0.17f;
		Pen mp(C(filter.empty() ? textoff : teal), 1.6f);
		g.DrawEllipse(&mp, mx - mr, my - mr, mr * 2, mr * 2);
		g.DrawLine(&mp, mx + mr * 0.7f, my + mr * 0.7f, mx + mr * 1.7f, my + mr * 1.7f);
		RectF rt(rf.X + bh * 0.95f, rf.Y, rf.Width - bh * 1.3f, bh);
		caretx = int(rt.X);
		if (filter.empty() && comp.empty())
			g.DrawString(Lang::TW(L"Type to filter (Japanese input works too)").c_str(), -1, &font, rt, &left, &boff);
		else
		{
			// the filter, then what the IME is composing, underlined, in teal; the caret after them
			StringFormat measure(StringFormat::GenericTypographic());
			measure.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces);
			measure.SetLineAlignment(StringAlignmentCenter);		// (drawn with it too, so the pieces join)
			RectF mf, mc;
			if (!filter.empty())
				g.MeasureString(filter.c_str(), -1, &font, PointF(0, 0), &measure, &mf);
			if (!comp.empty())
				g.MeasureString(comp.c_str(), -1, &font, PointF(0, 0), &measure, &mc);
			REAL tx = rt.X;
			if (!filter.empty())
				g.DrawString(filter.c_str(), -1, &font, RectF(tx, rt.Y, rt.Width, rt.Height), &measure, &bon);
			tx += mf.Width;
			if (!comp.empty())
			{
				SolidBrush cb(C(teal));
				g.DrawString(comp.c_str(), -1, &font, RectF(tx, rt.Y, (std::max)(rt.X + rt.Width - tx, 0.0f), rt.Height), &measure, &cb);
				Pen ul(C(teal, 200), 1.2f);
				ul.SetDashStyle(DashStyleDot);
				REAL uy = rt.Y + bh * 0.8f;
				g.DrawLine(&ul, tx, uy, (std::min)(tx + mc.Width, rt.X + rt.Width), uy);
				tx += mc.Width;
			}
			caretx = int((std::min)(tx, rt.X + rt.Width));
		}
		caretdrawn = CaretOn();
		if (caretdrawn)
		{
			SolidBrush caret(C(teal));
			g.FillRectangle(&caret, RectF(REAL(caretx), rt.Y + bh * 0.22f, 1.5f, bh * 0.56f));
		}
		rfilter = R(rf);
		y += bh + fh * 0.35f;
	}

	// how many
	{
		WCHAR s[160];
		if (folder.empty())
			s[0] = 0;
		else if (listing && entries.empty())
			lstrcpynW(s, Lang::TW(L"Reading the folder\x2026").c_str(), 160);
		else if (!folderok && !listing)
			lstrcpynW(s, Lang::TW(L"The folder can't be read (moved, or a drive that isn't there?)").c_str(), 160);
		else if (filter.empty())
			lstrcpynW(s, Lang::TF(entries.size() == 1 ? L"%1 disk image" : L"%1 disk images", std::to_wstring(entries.size())).c_str(), 160);
		else
			lstrcpynW(s, Lang::TF(L"%1 of %2 disk images", std::to_wstring(shown.size()), std::to_wstring(entries.size())).c_str(), 160);
		g.DrawString(s, -1, &tiny, RectF(x0 + fw * 0.3f, y, x1 - x0, REAL(fh)), &left, &bmid);
		y += fh;
	}

	// the list, down to a line for the hint
	// (a pane too short for the list: the hint goes under the count, not over it)
	REAL footer = fh * 1.2f;
	REAL hinty = (std::max)(ch - pad - footer, y);
	RectF panel(x0, y, x1 - x0, hinty - y);
	if (panel.Height >= fh)
	{
		SolidBrush pb(C(RGB(0x0c, 0x0e, 0x1f), 220));
		FillRound(g, panel, fh * 0.45f, pb);
		DrawRound(g, panel, fh * 0.45f, C(trackline));
	}
	rowh = Max(1, int(fh * 1.4f));
	REAL inset = REAL(Max(3, fh / 5));
	listx = int(panel.X + inset), listy = int(panel.Y + inset);
	listw = int(panel.Width - inset * 2), listh = Max(0, int(panel.Height - inset * 2));
	rows = listh / rowh;
	bool bar = rows > 0 && int(shown.size()) > rows;
	REAL barw = bar ? REAL(Max(6, fw * 3 / 4)) : 0;
	ScrollTo(top);

	if (folder.empty())
	{
		g.DrawString(Lang::TW(L"Choose the folder with your disk images (.d88, .fdx, .zip, .7z)").c_str(), -1, &font,
			RectF(panel.X, panel.Y, panel.Width, panel.Height), &center, &bmid);
	}
	else if (shown.empty() && !listing && folderok)
	{
		g.DrawString(Lang::TW(entries.empty() ? L"No disk images in this folder" : L"No names match the filter").c_str(), -1, &font,
			RectF(panel.X, panel.Y, panel.Width, panel.Height), &center, &bmid);
	}

	Region clip(panel);
	g.SetClip(&clip);
	REAL rw = listw - barw - (bar ? inset : 0);
	REAL colsize = fw * 8.0f, coldate = fw * 10.5f, badgew = fw * 4.2f;
	bool narrow = rw < fw * 40;
	for (int i = 0; i < rows + 1 && top + i < int(shown.size()); i++)
	{
		int row = top + i;
		const Entry& e = entries[shown[row]];
		REAL ry = REAL(listy + i * rowh), rx = REAL(listx);
		RectF rr(rx, ry + 1, rw, REAL(rowh - 2));
		int drive = -1;
		std::wstring full = FullPath(e);
		for (int d = 0; d < 2 && drive < 0; d++)
			if (!mounted[d].empty() && !_wcsicmp(mounted[d].c_str(), full.c_str()))
				drive = d;
		if (row == sel)
		{
			SolidBrush sb(C(periwinkle, GetFocus() == hwnd ? 64 : 40));
			FillRound(g, rr, fh * 0.3f, sb);
			DrawRound(g, rr, fh * 0.3f, C(periwinkle, 110));
		}
		else if (row == hoverrow)
		{
			SolidBrush hb(C(white, 14));
			FillRound(g, rr, fh * 0.3f, hb);
		}
		if (drive >= 0)
		{
			SolidBrush mark(C(sand));
			FillRound(g, RectF(rx + 1, ry + rowh * 0.22f, 3, rowh * 0.56f), 1.5f, mark);
		}
		// the type, on a badge
		static const WCHAR* const types[4] = { L"D88", L"FDX", L"ZIP", L"7Z" };
		COLORREF tc = e.type == t_zip || e.type == t_7z ? lavender : e.type == t_fdx ? teal : periwinkle;
		RectF rb(rx + fw * 0.6f, ry + rowh * 0.2f, badgew, rowh * 0.6f);
		SolidBrush tbk(C(tc, 36));
		FillRound(g, rb, rb.Height / 2, tbk);
		DrawRound(g, rb, rb.Height / 2, C(tc, 110));
		SolidBrush tbr(C(tc));
		g.DrawString(types[e.type], -1, &smallf, rb, &center, &tbr);
		// the drive it's in
		REAL nameend = rx + rw - (narrow ? fw * 0.5f : colsize + coldate + fw);
		if (drive >= 0)
		{
			WCHAR d[16];
			wsprintfW(d, L"FDD%d", drive + 1);
			RectF rd(nameend - fw * 5.2f, ry + rowh * 0.2f, fw * 4.8f, rowh * 0.6f);
			SolidBrush dbk(C(sand, 40));
			FillRound(g, rd, rd.Height / 2, dbk);
			DrawRound(g, rd, rd.Height / 2, C(sand, 140));
			SolidBrush dbr(C(sand));
			g.DrawString(d, -1, &smallf, rd, &center, &dbr);
			nameend = rd.X - fw * 0.4f;
		}
		// the name (dim when M88 can't be given it); its size and date
		REAL nx = rb.X + rb.Width + fw * 0.8f;
		bool usable = true;
		{
			std::string a;
			if (!Narrow(full, a))
				usable = !AnsiPath(e).empty();
		}
		g.DrawString(e.name.c_str(), -1, drive >= 0 ? &semi : &font, RectF(nx, ry, (std::max)(nameend - nx, 0.0f), REAL(rowh)), &left,
			usable ? (Brush*) &bon : (Brush*) &boff);
		if (!narrow)
		{
			WCHAR s[32];
			SizeText(e.size, s);
			g.DrawString(s, -1, &tiny, RectF(rx + rw - coldate - colsize, ry, colsize - fw, REAL(rowh)), &right, &bmid);
			DateText(e.time, s);
			g.DrawString(s, -1, &tiny, RectF(rx + rw - coldate, ry, coldate - fw * 0.6f, REAL(rowh)), &right, &bmid);
		}
	}
	g.ResetClip();

	// the scroll bar
	SetRectEmpty(&rthumb), SetRectEmpty(&rtrack);
	if (bar)
	{
		RectF tr(REAL(listx + listw) - barw, REAL(listy), barw, REAL(listh));
		SolidBrush tb(C(track));
		FillRound(g, tr, barw / 2, tb);
		int n = int(shown.size());
		REAL th = (std::max)(tr.Height * rows / n, REAL(fh));
		REAL ty = tr.Y + (tr.Height - th) * top / Max(1, n - rows);
		RectF thumb(tr.X, ty, barw, th);
		SolidBrush thb(C(headline, dragging ? 200 : 130));
		FillRound(g, thumb, barw / 2, thb);
		rtrack = R(tr), rthumb = R(thumb);
	}

	// the hint
	{
		const WCHAR* h = ask ? L"Double-click or Enter: insert (asks first)   \x00b7   Right click: more   \x00b7   Type to filter, Esc clears"
							 : L"Double-click or Enter: insert and reset   \x00b7   Right click: more   \x00b7   Type to filter, Esc clears";
		if (busy[0] || busy[1])
			h = L"A drive is working: nothing goes in until its lamp is off";
		std::wstring hint = Lang::TW(h);
		g.DrawString(hint.c_str(), -1, &tiny, RectF(x0 + fw * 0.3f, hinty + fh * 0.1f, x1 - x0, footer), &left, busy[0] || busy[1] ? (Brush*) &bhead : (Brush*) &boff);
	}
}
