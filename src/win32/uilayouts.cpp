// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	Extra -> Layouts: the arrangement of M88's windows, kept under a name
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------
//	A layout is a small INI file, Layouts\<name>.ini next to M88.exe, so one can be copied to another PC:
//		[Layout]		Version
//		[Main]			the main window's place (and size, with Window scale -> Free)
//		[Dock] [Workspace] [WorkspaceDock] [Workspace2] [Workspace2Dock]	as in M88.ini
//		[Keyboard]		the software keyboard
//		[Floating]		the windows open on their own: W<n>=section,left,top,width,height
//	To use one, every window is closed, the sections are put into M88.ini and the windows are opened from
//	them as at startup. A [Workspace...] section a layout doesn't have stays as it is, with that Workspace
//	closed. The built-in layouts are made the same way, for the screen M88 is on.
//	What was open before goes to Layouts\_previous.ini, which Back to the previous one swaps with.

#include "headers.h"
#include "resource.h"
#include "ui.h"
#include "dpi.h"
#include "lang.h"
#include "dockclient.h"
#include <shellapi.h>
#include <mbstring.h>
#include <algorithm>

using namespace PC8801;

extern char m88dir[MAX_PATH];

static const char* const docksections[] = { "Dock", "Workspace", "WorkspaceDock", "Workspace2", "Workspace2Dock" };
enum { layoutversion = 1, namelen = 60 };

static void PutInt(const char* file, const char* section, const char* key, int v)
{
	char buf[16];
	wsprintf(buf, "%d", v);
	WritePrivateProfileString(section, key, buf, file);
}

// The whole section in from, in place of the one in to. false: from has none
static bool CopySection(const char* from, const char* to, const char* section)
{
	std::vector<char> buf(32767);
	if (!GetPrivateProfileSection(section, &buf[0], DWORD(buf.size()), from))
		return false;
	WritePrivateProfileString(section, 0, 0, to);
	WritePrivateProfileSection(section, &buf[0], to);
	return true;
}

static std::string LayoutFile(const std::string& name)
{
	return std::string(m88dir) + "Layouts\\" + name + ".ini";
}

static std::vector<std::string> LayoutNames()
{
	std::vector<std::string> names;
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA(LayoutFile("*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE)
		return names;
	do
	{
		std::string n = fd.cFileName;
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && n.size() > 4 && n[0] != '_' && n[0] != '.')
			names.push_back(n.substr(0, n.size() - 4));
	} while (FindNextFileA(h, &fd));
	FindClose(h);
	std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return lstrcmpiA(a.c_str(), b.c_str()) < 0; });
	return names;
}

// r moved (and made smaller if it must be) into the nearest screen's work area
static void FitToScreen(RECT* r)
{
	MONITORINFO mi = { sizeof(mi) };
	if (!GetMonitorInfo(MonitorFromRect(r, MONITOR_DEFAULTTONEAREST), &mi))
		return;
	const RECT& wa = mi.rcWork;
	int w = Min(int(r->right - r->left), int(wa.right - wa.left)), h = Min(int(r->bottom - r->top), int(wa.bottom - wa.top));
	int x = Limit(int(r->left), int(wa.right) - w, int(wa.left)), y = Limit(int(r->top), int(wa.bottom) - h, int(wa.top));
	SetRect(r, x, y, x + w, y + h);
}

// Mostly on some screen: left where it is, so a window partly off the edge stays as it was saved
static bool OnScreen(const RECT& r)
{
	POINT c = { (r.left + r.right) / 2, r.top + 8 };
	return MonitorFromPoint(c, MONITOR_DEFAULTTONULL) != 0;
}

// ---------------------------------------------------------------------------
//	The windows as they are now, into file
//
bool WinUI::CaptureLayout(const char* file)
{
	CreateDirectoryA((std::string(m88dir) + "Layouts").c_str(), 0);
	DeleteFileA(file);
	if (!WritePrivateProfileString("Layout", "Version", "1", file))
		return false;
	const char* ini = GetM88IniPath();
	dock.SaveLayout();
	for (int i = 0; i < nworkspaces; i++)
		workspace[i].Save();
	for (int i = 0; i < int(sizeof(docksections) / sizeof(docksections[0])); i++)
		CopySection(ini, file, docksections[i]);

	if (!IsZoomed(hwnd) && !IsIconic(hwnd))
	{
		RECT r;
		GetWindowRect(hwnd, &r);
		PutInt(file, "Main", "Left", r.left);
		PutInt(file, "Main", "Top", r.top);
		PutInt(file, "Main", "Width", r.right - r.left);
		PutInt(file, "Main", "Height", r.bottom - r.top);
		PutInt(file, "Main", "Free", scalefree);
		PutInt(file, "Main", "Dpi", Dpi::GetForWindow(hwnd));
	}

	int kx, ky, kw;
	softkbd.GetPlacement(&kx, &ky, &kw);
	PutInt(file, "Keyboard", "Show", softkbd.IsShown());
	PutInt(file, "Keyboard", "Left", kx);
	PutInt(file, "Keyboard", "Top", ky);
	PutInt(file, "Keyboard", "Width", kw);

	DockClient* list[64];
	int n = DockClient::List(list, 64), count = 0;
	for (int i = 0; i < n; i++)
	{
		HWND h = list[i]->DockIsOpen() ? list[i]->DockWindow() : 0;
		if (!h || !list[i]->DockSection() || DockHost::HostOf(h))
			continue;
		RECT r;
		GetWindowRect(h, &r);
		char key[16], val[160];
		wsprintf(key, "W%d", count++);
		wsprintf(val, "%s,%d,%d,%d,%d", list[i]->DockSection(), r.left, r.top, r.right - r.left, r.bottom - r.top);
		WritePrivateProfileString("Floating", key, val, file);
	}
	PutInt(file, "Floating", "Count", count);
	return true;
}

// ---------------------------------------------------------------------------
//	The windows as file has them. What was there goes to _previous.ini (file may be that one)
//
bool WinUI::ApplyLayout(const char* file)
{
	if (fullscreen || GetPrivateProfileInt("Layout", "Version", 0, file) != layoutversion)
		return false;
	// from a copy: file may be the _previous.ini that is about to be replaced
	std::string now = LayoutFile("_now"), next = LayoutFile("_next"), previous = LayoutFile("_previous");
	CaptureLayout(now.c_str());
	if (!CopyFileA(file, next.c_str(), FALSE))
		return false;
	SetFileAttributesA(next.c_str(), FILE_ATTRIBUTE_NORMAL);
	MoveFileExA(now.c_str(), previous.c_str(), MOVEFILE_REPLACE_EXISTING);
	const char* from = next.c_str();
	const char* ini = GetM88IniPath();

	layoutguard++;
	// Everything closed and forgotten: which pane a window was in is the layout's to say
	for (int i = 0; i < nworkspaces; i++)
		workspace[i].Unload();
	dock.Reset();
	DockClient* list[64];
	int n = DockClient::List(list, 64);
	for (int i = 0; i < n; i++)
	{
		if (!list[i]->DockSection())
			continue;
		if (list[i]->DockIsOpen() && list[i]->DockWindow())
			SendMessage(list[i]->DockWindow(), WM_CLOSE, 0, 0);
		if (!list[i]->DockIsOpen())
			list[i]->SetDocked(false);		// (stays set for one closed in a pane, and then its place isn't saved)
	}

	WritePrivateProfileString("Workspace", "Open", "0", ini);
	WritePrivateProfileString("Workspace2", "Open", "0", ini);
	for (int i = 0; i < int(sizeof(docksections) / sizeof(docksections[0])); i++)
		CopySection(from, ini, docksections[i]);
	docktoworkspace = GetPrivateProfileInt("Workspace", "DockInto", 0, ini) == 0;
	Workspace::LoadLastUsed(workspace, nworkspaces);

	dock.LoadLayout();
	int w = GetPrivateProfileInt("Main", "Width", 0, from), h = GetPrivateProfileInt("Main", "Height", 0, from);
	if (w > 0 && h > 0 && !IsZoomed(hwnd))
	{
		RECT r, c;
		GetWindowRect(hwnd, &c);
		r.left = GetPrivateProfileInt("Main", "Left", 0, from);
		r.top = GetPrivateProfileInt("Main", "Top", 0, from);
		r.right = r.left + w, r.bottom = r.top + h;
		bool moved = !OnScreen(r);
		if (moved)
			FitToScreen(&r);
		SetWindowPos(hwnd, 0, r.left, r.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
		if (GetPrivateProfileInt("Main", "Free", 0, from))
		{
			int from96 = GetPrivateProfileInt("Main", "Dpi", 96, from), dpi = Dpi::GetForWindow(hwnd);
			if (from96 > 0 && from96 != dpi)
				w = MulDiv(w, dpi, from96), h = MulDiv(h, dpi, from96);
			SetWindowPos(hwnd, 0, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
			scalefree = true;
		}
		else if (!scalefree)
			ResizeWindow(640, 400);
	}
	layoutguard--;

	// the software keyboard, when the layout says (Play, Sound and Debug leave it as it is)
	int show = GetPrivateProfileInt("Keyboard", "Show", -1, from), kw = GetPrivateProfileInt("Keyboard", "Width", 0, from);
	if (kw > 0)
	{
		RECT r = { int(GetPrivateProfileInt("Keyboard", "Left", 0, from)), int(GetPrivateProfileInt("Keyboard", "Top", 0, from)), 0, 0 };
		r.right = r.left + kw, r.bottom = r.top + kw / 3;
		if (!OnScreen(r))
			FitToScreen(&r);
		softkbd.SetPlacement(r.left, r.top, r.right - r.left);
	}
	if (show >= 0 && softkbd.IsShown() != (show != 0))
		softkbd.Show(show != 0);

	int count = Min(int(GetPrivateProfileInt("Floating", "Count", 0, from)), 64);
	for (int i = 0; i < count; i++)
	{
		char key[16], val[160];
		wsprintf(key, "W%d", i);
		GetPrivateProfileString("Floating", key, "", val, sizeof(val), from);
		char* comma = strchr(val, ',');
		int x, y, fw, fh;
		if (!comma || sscanf(comma + 1, "%d,%d,%d,%d", &x, &y, &fw, &fh) != 4 || fw <= 0 || fh <= 0)
			continue;
		*comma = 0;
		DockClient* c = DockClient::FindBySection(val);
		if (!c || c->DockIsOpen())
			continue;
		c->DockOpen(hinst, hwnd);
		HWND fwnd = c->DockWindow();
		if (!fwnd || DockHost::HostOf(fwnd))
			continue;
		RECT r = { x, y, x + fw, y + fh };
		if (!OnScreen(r))
			FitToScreen(&r);
		SetWindowPos(fwnd, 0, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
	}
	for (int i = 0; i < nworkspaces; i++)
		workspace[i].Startup();
	DeleteFileA(from);
	UpdateDockButtons();
	InvalidateTitle();
	if (GetActiveWindow())			// M88 is in front: the keys go to the PC-8801
		SetFocus(hwnd);
	return true;
}

// ---------------------------------------------------------------------------
//	The built-in layouts: Workspace 1 beside the main window (which moves over if that makes the room),
//	its left pane filling it, or that and the right pane. The last window of a section is the tab in front
//
namespace
{
	struct Place { const char* section; int side, group; };
	struct Builtin { int width, right, weights[2][4]; Place places[12]; };	// 96 DPI units
	const Builtin builtins[] =
	{
		{ 520, 0, { { 390, 300, 210 } },			// Play
		  { { "MonitorGameInfo", 0, 0 }, { "MonitorDiskBrowser", 0, 1 }, { "MonitorDiskDrives", 0, 1 },
			{ "MonitorQuickButtons", 0, 2 }, { "MonitorVolumeMixer", 0, 2 } } },
		{ 620, 0, { { 420, 210, 270 } },			// Sound
		  { { "MonitorSoundMeter", 0, 0 }, { "MonitorVolumeMixer", 0, 1 }, { "MonitorSound", 0, 2 } } },
		{ 980, 560, { { 520, 260 }, { 170, 330, 250 } },		// Debug
		  { { "MonitorCode", 0, 0 }, { "MonitorMnemonic", 0, 1 }, { "MonitorLabel", 0, 1 },
			{ "MonitorStatus", 1, 0 }, { "MonitorRegister", 1, 0 }, { "MonitorMemory", 1, 1 },
			{ "MonitorWatch", 1, 2 }, { "MonitorBP", 1, 2 } } },
	};
}

void WinUI::MakeBuiltinLayout(int id, const char* file)
{
	CreateDirectoryA((std::string(m88dir) + "Layouts").c_str(), 0);
	DeleteFileA(file);
	WritePrivateProfileString("Layout", "Version", "1", file);
	PutInt(file, "Dock", "Count", 0);			// nothing in the main window's panes
	int k = id - IDM_LAYOUT_PLAY;
	if (k < 0 || k >= int(sizeof(builtins) / sizeof(builtins[0])))
	{
		PutInt(file, "Keyboard", "Show", 0);	// Screen only
		return;
	}
	const Builtin& b = builtins[k];

	// where: right of the main window, else left of it, else the main window goes to the left edge
	RECT mr;
	GetWindowRect(hwnd, &mr);
	MONITORINFO mi = { sizeof(mi) };
	GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
	const RECT& wa = mi.rcWork;
	int dpi = Dpi::GetForWindow(hwnd), gap = MulDiv(4, dpi, 96);
	int w = MulDiv(b.width, dpi, 96), least = MulDiv(Min(b.width, 420), dpi, 96);
	int mw = mr.right - mr.left, h = Min(Max(int(mr.bottom - mr.top), MulDiv(900, dpi, 96)), int(wa.bottom - wa.top));
	int x;
	if (mr.right + gap + w <= wa.right || IsZoomed(hwnd))
		x = mr.right + gap;
	else if (mr.left - gap - w >= wa.left)
		x = mr.left - gap - w;
	else
	{
		w = Max(least, Min(w, int(wa.right - wa.left) - mw - gap));
		int left = Max(int(wa.left), Min(int(mr.left), int(wa.right) - w - gap - mw));
		PutInt(file, "Main", "Left", left);
		PutInt(file, "Main", "Top", mr.top);
		PutInt(file, "Main", "Width", mw);
		PutInt(file, "Main", "Height", mr.bottom - mr.top);
		PutInt(file, "Main", "Free", scalefree);
		PutInt(file, "Main", "Dpi", dpi);
		x = left + mw + gap;
	}
	RECT r = { x, mr.top, x + w, mr.top + h };
	FitToScreen(&r);
	PutInt(file, "Workspace", "Open", 1);
	PutInt(file, "Workspace", "DockTarget", 1);
	PutInt(file, "Workspace", "Left", r.left);
	PutInt(file, "Workspace", "Top", r.top);
	PutInt(file, "Workspace", "Width", r.right - r.left);
	PutInt(file, "Workspace", "Height", r.bottom - r.top);

	char key[24], val[96];
	if (b.right)			// (as wide as it would be in a Workspace of the full width)
		PutInt(file, "WorkspaceDock", "Size1", MulDiv(b.right, MulDiv(r.right - r.left, 96, dpi), b.width));
	for (int s = 0; s < 2; s++)
	{
		int g = 0;
		for (; g < 4 && b.weights[s][g]; g++)
		{
			wsprintf(key, "Group%d_%d", s, g);
			PutInt(file, "WorkspaceDock", key, b.weights[s][g]);
		}
		wsprintf(key, "Groups%d", s);
		PutInt(file, "WorkspaceDock", key, g);
	}
	int n = 0;
	for (; n < int(sizeof(b.places) / sizeof(b.places[0])) && b.places[n].section; n++)
	{
		wsprintf(key, "W%d", n);
		wsprintf(val, "%s,%d,1,%d", b.places[n].section, b.places[n].side, b.places[n].group);
		WritePrivateProfileString("WorkspaceDock", key, val, file);
	}
	PutInt(file, "WorkspaceDock", "Count", n);
}

// ---------------------------------------------------------------------------
//	Save layout: the name
//
static INT_PTR CALLBACK LayoutNameProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_INITDIALOG:
		{
			SetWindowLongPtr(hdlg, DWLP_USER, lp);
			Lang::TranslateWindow(hdlg);
			std::vector<std::string> names = LayoutNames();
			for (size_t i = 0; i < names.size(); i++)
				SendDlgItemMessage(hdlg, IDC_LAYOUT_NAME, CB_ADDSTRING, 0, (LPARAM) names[i].c_str());
			SendDlgItemMessage(hdlg, IDC_LAYOUT_NAME, CB_LIMITTEXT, namelen, 0);
			SetDlgItemText(hdlg, IDC_LAYOUT_NAME, ((std::string*) lp)->c_str());
			EnableWindow(GetDlgItem(hdlg, IDOK), !((std::string*) lp)->empty());
		}
		return TRUE;
	case WM_COMMAND:
		if (LOWORD(wp) == IDC_LAYOUT_NAME && (HIWORD(wp) == CBN_EDITCHANGE || HIWORD(wp) == CBN_SELCHANGE))
		{
			EnableWindow(GetDlgItem(hdlg, IDOK), HIWORD(wp) == CBN_SELCHANGE || GetWindowTextLength(GetDlgItem(hdlg, IDC_LAYOUT_NAME)) > 0);
			return TRUE;
		}
		if (LOWORD(wp) == IDOK)
		{
			char buf[namelen * 2 + 8];
			GetDlgItemText(hdlg, IDC_LAYOUT_NAME, buf, sizeof(buf));
			std::string name = buf;
			name.erase(0, name.find_first_not_of(' '));
			while (!name.empty() && (name.back() == ' ' || name.back() == '.'))
				name.pop_back();
			if (name.empty() || name[0] == '_' || name[0] == '.' || _mbspbrk((const uchar*) name.c_str(), (const uchar*) "\\/:*?\"<>|"))
			{
				Lang::MessageBox(hdlg, "That name can't be used. It can't have \\ / : * ? \" < > | in it, or start with _ or a dot.", "Save layout", MB_ICONEXCLAMATION | MB_OK);
				return TRUE;
			}
			if (GetFileAttributesA(LayoutFile(name).c_str()) != INVALID_FILE_ATTRIBUTES
				&& Lang::MessageBox(hdlg, "There's a layout with that name. Replace it?", "Save layout", MB_ICONQUESTION | MB_OKCANCEL) != IDOK)
				return TRUE;
			*(std::string*) GetWindowLongPtr(hdlg, DWLP_USER) = name;
			EndDialog(hdlg, IDOK);
			return TRUE;
		}
		if (LOWORD(wp) == IDCANCEL)
		{
			EndDialog(hdlg, IDCANCEL);
			return TRUE;
		}
		break;
	}
	return FALSE;
}

// ---------------------------------------------------------------------------
//	The menu. The user's layouts are put in, and the commands after them, each time it's about to open
//
static HMENU FindMenuWith(HMENU menu, UINT id)
{
	int n = GetMenuItemCount(menu);
	for (int i = 0; i < n; i++)
	{
		if (GetMenuItemID(menu, i) == id)
			return menu;
		HMENU sub = GetSubMenu(menu, i);
		HMENU found = sub ? FindMenuWith(sub, id) : 0;
		if (found)
			return found;
	}
	return 0;
}

void WinUI::UpdateLayoutMenu(HMENU hmenu)
{
	HMENU menu = FindMenuWith(hmenu, IDM_LAYOUT_PLAY);
	if (!menu)
		return;
	while (GetMenuItemCount(menu) > 4)			// after the built-in ones
		DeleteMenu(menu, 4, MF_BYPOSITION);
	UINT can = fullscreen ? MF_GRAYED : MF_ENABLED;
	for (int i = 0; i < 4; i++)
		EnableMenuItem(menu, i, MF_BYPOSITION | can);
	layoutnames = LayoutNames();
	if (layoutnames.size() > IDM_LAYOUT_USERMAX)
		layoutnames.resize(IDM_LAYOUT_USERMAX);
	HMENU del = CreatePopupMenu();
	if (!layoutnames.empty())
		AppendMenu(menu, MF_SEPARATOR, 0, 0);
	for (size_t i = 0; i < layoutnames.size(); i++)
	{
		// numbered, so a name is never taken for one of M88's own words and translated
		char num[16];
		wsprintf(num, i < 9 ? "&%d  " : "%d  ", int(i) + 1);
		std::string label = num;
		for (const uchar* p = (const uchar*) layoutnames[i].c_str(); *p; p++)
		{
			if (_ismbblead(*p) && p[1])
				label += char(*p++);
			else if (*p == '&')
				label += '&';
			label += char(*p);
		}
		AppendMenu(menu, MF_STRING | can, IDM_LAYOUT_USER + i, label.c_str());
		AppendMenu(del, MF_STRING, IDM_LAYOUT_DELETE + i, label.c_str());
	}
	AppendMenu(menu, MF_SEPARATOR, 0, 0);
	bool prev = GetFileAttributesA(LayoutFile("_previous").c_str()) != INVALID_FILE_ATTRIBUTES;
	AppendMenu(menu, MF_STRING | (prev ? can : MF_GRAYED), IDM_LAYOUT_PREVIOUS, "&Back to the previous one");
	AppendMenu(menu, MF_SEPARATOR, 0, 0);
	AppendMenu(menu, MF_STRING | can, IDM_LAYOUT_SAVE, "&Save layout...");
	AppendMenu(menu, MF_POPUP | (layoutnames.empty() ? MF_GRAYED : 0), (UINT_PTR) del, "D&elete layout");
	AppendMenu(menu, MF_STRING, IDM_LAYOUT_FOLDER, "Open the layouts &folder");
}

void WinUI::LayoutCommand(UINT wid)
{
	std::string name;
	bool ok = true;
	if (wid == IDM_LAYOUT_FOLDER)
	{
		std::string dir = std::string(m88dir) + "Layouts";
		CreateDirectoryA(dir.c_str(), 0);
		ShellExecute(hwnd, "explore", dir.c_str(), 0, 0, SW_SHOWNORMAL);
		return;
	}
	if (wid >= IDM_LAYOUT_DELETE && wid < IDM_LAYOUT_DELETE + IDM_LAYOUT_USERMAX)
	{
		if (wid - IDM_LAYOUT_DELETE >= layoutnames.size())
			return;
		name = layoutnames[wid - IDM_LAYOUT_DELETE];
		std::string msg = std::string(Lang::T("Delete this layout? It goes to the Recycle Bin.")) + "\n\n" + name;
		SetGUIFlag(true);
		if (Lang::MessageBox(hwnd, msg.c_str(), "Delete layout", MB_ICONQUESTION | MB_OKCANCEL | MB_DEFBUTTON2) == IDOK)
		{
			std::string files = LayoutFile(name) + '\0';
			SHFILEOPSTRUCTA op = { hwnd, FO_DELETE, files.c_str(), 0, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT };
			SHFileOperationA(&op);
			if (layoutname == name)
				layoutname.clear();
		}
		SetGUIFlag(false);
		return;
	}
	if (fullscreen)
		return;
	if (wid == IDM_LAYOUT_SAVE)
	{
		name = layoutname;
		SetGUIFlag(true);
		bool save = DialogBoxParam(hinst, MAKEINTRESOURCE(IDD_LAYOUTNAME), hwnd, LayoutNameProc, (LPARAM) &name) == IDOK;
		if (save && !CaptureLayout(LayoutFile(name).c_str()))
			Lang::MessageBox(hwnd, "The layout couldn't be saved.", "Save layout", MB_ICONEXCLAMATION | MB_OK);
		else if (save)
			layoutname = name;
		SetGUIFlag(false);
		return;
	}
	if (wid == IDM_LAYOUT_PREVIOUS)
	{
		ok = ApplyLayout(LayoutFile("_previous").c_str());
		layoutname.clear();
	}
	else if (wid >= IDM_LAYOUT_USER && wid < IDM_LAYOUT_USER + IDM_LAYOUT_USERMAX)
	{
		if (wid - IDM_LAYOUT_USER >= layoutnames.size())
			return;
		name = layoutnames[wid - IDM_LAYOUT_USER];
		ok = ApplyLayout(LayoutFile(name).c_str());
		if (ok)
			layoutname = name;			// Save layout offers it
	}
	else
	{
		std::string file = LayoutFile("_builtin");
		MakeBuiltinLayout(wid, file.c_str());
		ok = ApplyLayout(file.c_str());
		DeleteFileA(file.c_str());
		layoutname.clear();
	}
	if (!ok)
	{
		SetGUIFlag(true);
		Lang::MessageBox(hwnd, "This layout couldn't be read.", "Layouts", MB_ICONEXCLAMATION | MB_OK);
		SetGUIFlag(false);
	}
}
