// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Workspace window
// ---------------------------------------------------------------------------
//	A window of its own for the docked windows (the debug windows, Video, Tape, Overview, Sound meter,
//	Debug Windows Panel...), so docking never changes the PC-8801 screen, and it can stay open on
//	another monitor while the PC-8801 runs full screen. Its panes are M88gn's (DockHost, in its
//	Workspace mode: no screen in the middle, a pane fills the window): tabs, sections, splitters,
//	the menu strip, dragging tabs, the title bar menu's Dock items. Whether those items dock here or
//	in the main window's panes is Extra -> Dock panes -> Dock into (WinUI, [Workspace] DockInto).
//
//	Closing it closes the windows in it; opening it again brings them back where they were (its
//	layout is saved first, in M88.ini's [WorkspaceDock]). It snaps and follows the theme like the
//	other floating windows, and reopens at startup when it was open at exit ([Workspace] Open, and
//	its place).
//
//	There are two (Extra -> Workspace window, Workspace window 2), so panes can sit on both sides of the
//	PC-8801 screen or on two monitors; the second keeps its place and layout in [Workspace2] and
//	[Workspace2Dock]. The title bar menu's Dock items go to the one used last ([Workspace] DockTarget).
//
//	Its title row is drawn here, as the main window's is: icon, title, the pane buttons (open or close each
//	pane; they're here instead of the main window's while the Dock items come here), maximize and close.

#include "headers.h"
#include "workspace.h"
#include "dockclient.h"
#include "uitheme.h"
#include "winsnap.h"
#include "dpi.h"
#include "88config.h"
#include "misc.h"
#include "dbgbuttons.h"
#include "resource.h"

#ifndef WM_DPICHANGED
#define WM_DPICHANGED	0x02e0
#endif
#ifndef WM_NCMOUSELEAVE
#define WM_NCMOUSELEAVE		0x02A2
#endif
#ifndef TME_NONCLIENT
#define TME_NONCLIENT		0x00000010
#endif
#ifndef SM_CXPADDEDBORDER
#define SM_CXPADDEDBORDER	92
#endif

using namespace PC8801;

Workspace* Workspace::lastused = 0;

namespace
{
	const char* const wsclass = "M88-Custom Workspace";
	// the title row, 96-DPI pixels (as the main window's)
	enum { title_h = 32, title_iconw = 36, title_panew = 30, title_captionw = 46, title_gap = 8 };
}

Workspace::Workspace()
: hwnd(0), owner(0), hinst(0), number(1), fshidden(false), usedcount(0), loaded(false), lastcount(-1),
  titlehot(-1), titlepressed(-1), titleactive(false), panestate(-1), titlefont(0), titleglyph(0), titlefontdpi(0)
{
}

Workspace::~Workspace()
{
	if (titlefont)
		DeleteObject(titlefont);
	if (titleglyph)
		DeleteObject(titleglyph);
}

bool Workspace::Init(HWND o, HINSTANCE hi, int n)
{
	owner = o, hinst = hi, number = n;
	char buf[32];
	wsprintf(buf, n > 1 ? "Workspace%d" : "Workspace", n);
	section = buf;
	docksection = section + "Dock";
	wsprintf(buf, n > 1 ? "Workspace %d" : "Workspace", n);
	title = buf;
	WNDCLASS wc;
	if (GetClassInfo(hinst, wsclass, &wc))
		return true;			// (the other one registered it)
	memset(&wc, 0, sizeof(wc));
	wc.lpfnWndProc = WndProc;
	wc.hInstance = hinst;
	wc.hCursor = LoadCursor(0, IDC_ARROW);
	wc.hIcon = LoadIcon(hinst, MAKEINTRESOURCE(IDI_ICON_M88));
	wc.lpszClassName = wsclass;
	RegisterClass(&wc);
	return true;
}

// The window, where it was last time (or to the right of the main window), on a screen
bool Workspace::Create()
{
	if (hwnd)
		return true;
	const char* ini = GetM88IniPath();
	RECT mr;
	GetWindowRect(owner, &mr);
	int dpi = Dpi::GetForWindow(owner);
	int w = GetPrivateProfileInt(section.c_str(), "Width", 0, ini);
	int h = GetPrivateProfileInt(section.c_str(), "Height", 0, ini);
	int x = GetPrivateProfileInt(section.c_str(), "Left", 0x7fffffff, ini);
	int y = GetPrivateProfileInt(section.c_str(), "Top", 0x7fffffff, ini);
	bool first = w < 200 || h < 150 || x == 0x7fffffff || y == 0x7fffffff;
	if (first)
	{
		// the first time: beside the main window, to the right (or the left, if that's where the room is);
		// the second one to the left (or the right)
		w = MulDiv(760, dpi, 96), h = Max(int(mr.bottom - mr.top), MulDiv(480, dpi, 96));
		int rx = mr.right + MulDiv(4, dpi, 96), lx = mr.left - MulDiv(4, dpi, 96) - w;
		x = number > 1 ? lx : rx, y = mr.top;
		MONITORINFO mm;
		mm.cbSize = sizeof(mm);
		if (GetMonitorInfo(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &mm))
		{
			int leftroom = mr.left - mm.rcWork.left, rightroom = mm.rcWork.right - mr.right;
			if (number > 1 ? lx < mm.rcWork.left && rightroom > leftroom : rx + w > mm.rcWork.right && leftroom > rightroom)
				x = number > 1 ? rx : lx;
		}
	}
	// on a screen: the first time all of it, else the nearest screen's work area if it's off every screen
	RECT r = { x, y, x + w, y + h };
	MONITORINFO mi;
	mi.cbSize = sizeof(mi);
	if (GetMonitorInfo(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi))
	{
		RECT wa = mi.rcWork, is;
		if (first || !IntersectRect(&is, &r, &wa) || is.right - is.left < 100 || is.bottom - is.top < 60)
		{
			w = Min(w, int(wa.right - wa.left)), h = Min(h, int(wa.bottom - wa.top));
			x = Limit(x, int(wa.right) - w, int(wa.left));
			y = Limit(y, int(wa.bottom) - h, int(wa.top));
		}
	}
	hwnd = CreateWindowEx(0, wsclass, title.c_str(),
						  WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MAXIMIZEBOX | WS_CLIPCHILDREN,
						  x, y, w, h, owner, 0, hinst, this);
	if (!hwnd)
		return false;
	SetWindowPos(hwnd, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);	// no Windows title bar
	Theme::AddFloating(hwnd);		// rounded corners and the theme's title bar
	Snap::Attach(hwnd);				// snaps while dragged
	dock.Init(hwnd, hinst);
	dock.SetWorkspace(owner, docksection.c_str());
	dock.SetTopInset(TitleHeight());	// the panes go under the title row
	dock.SetEnabled(true);
	return true;
}

void Workspace::Startup()
{
	if (GetPrivateProfileInt(section.c_str(), "Open", 0, GetM88IniPath()))
		Open(false);
}

// Hidden from the screen by DWM while it's still shown and drawn (DWMWA_CLOAK; Windows 8 and later.
// Without DWM it does nothing)
static void CloakWindow(HWND hwnd, bool cloak)
{
	typedef HRESULT (WINAPI* SetAttrFn)(HWND, DWORD, LPCVOID, DWORD);
	static HMODULE dwm = LoadLibrary("dwmapi.dll");
	static SetAttrFn set = dwm ? (SetAttrFn) GetProcAddress(dwm, "DwmSetWindowAttribute") : 0;
	if (set)
	{
		BOOL v = cloak;
		set(hwnd, 13 /* DWMWA_CLOAK */, &v, sizeof(v));
	}
}

void Workspace::Open(bool use)
{
	if (!Create())
		return;
	fshidden = false;		// m88-custom: opened while full screen: shown, and stays
	if (use)
		MarkUsed();
	// It's put together out of sight: cloaked while it's shown, laid out, gets its windows back and is
	// painted, all of it, then uncloaked in one go. Shown straight away, it showed a white title row
	// and a grey pane for a frame or two first
	bool appearing = !IsWindowVisible(hwnd);
	if (appearing)
	{
		CloakWindow(hwnd, true);
		ShowWindow(hwnd, SW_SHOWNOACTIVATE);
	}
	dock.Layout();
	if (!loaded)
	{
		loaded = true;
		dock.LoadLayout();			// the windows that were in it, back where they were
	}
	usedcount = dock.WindowCount();		// (its own windows coming back isn't a use)
	lastcount = -1;
	InvalidateRect(hwnd, 0, TRUE);
	if (appearing)
	{
		RedrawWindow(hwnd, 0, 0, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
		CloakWindow(hwnd, false);
	}
}

void Workspace::Close()
{
	if (!IsOpen())
		return;
	// Gone from the screen at once (cloaked), and its windows closed out of sight, rather than its panes
	// emptying one window at a time while it's still there and then fading out. Uncloaked once it's
	// hidden, for the next Open
	CloakWindow(hwnd, true);
	Save();							// where it is, and where its windows are (they open there again)
	dock.CloseAll();
	ShowWindow(hwnd, SW_HIDE);
	CloakWindow(hwnd, false);
	loaded = false;
	usedcount = 0;
	WritePrivateProfileString(section.c_str(), "Open", "0", GetM88IniPath());
}

// Gone altogether, its window too, so the next Open makes it from M88.ini as at startup
void Workspace::Unload()
{
	if (!hwnd)
		return;
	CloakWindow(hwnd, true);
	dock.Reset();
	dock.SetEnabled(false);
	DestroyWindow(hwnd);
	hwnd = 0;
	loaded = fshidden = false;
	usedcount = 0;
	lastcount = panestate = -1;
	titlehot = titlepressed = -1;
	titleitems.clear();
}

void Workspace::Save()
{
	const char* ini = GetM88IniPath();
	bool open = IsOpen() || fshidden;		// m88-custom: hidden for full screen still counts as open
	WritePrivateProfileString(section.c_str(), "Open", open ? "1" : "0", ini);
	if (!hwnd)
		return;
	WINDOWPLACEMENT wp;
	wp.length = sizeof(wp);
	if (GetWindowPlacement(hwnd, &wp))
	{
		// (where it is when not maximized, in screen coordinates: a tool-less popup has no work-area offset)
		RECT& r = wp.rcNormalPosition;
		char buf[16];
		wsprintf(buf, "%d", r.left);				WritePrivateProfileString(section.c_str(), "Left", buf, ini);
		wsprintf(buf, "%d", r.top);					WritePrivateProfileString(section.c_str(), "Top", buf, ini);
		wsprintf(buf, "%d", r.right - r.left);		WritePrivateProfileString(section.c_str(), "Width", buf, ini);
		wsprintf(buf, "%d", r.bottom - r.top);		WritePrivateProfileString(section.c_str(), "Height", buf, ini);
	}
	if (open)
		dock.SaveLayout();
}

// m88-custom: out of the way while the main window is full screen (it's owned by the main window, so it
// stayed above it), and back afterwards where it was, without taking the focus
void Workspace::HideForFullScreen(bool hide)
{
	if (hide)
	{
		if (IsOpen())
		{
			fshidden = true;
			ShowWindow(hwnd, SW_HIDE);
		}
	}
	else if (fshidden)
	{
		fshidden = false;
		if (hwnd && !IsWindowVisible(hwnd))
			ShowWindow(hwnd, SW_SHOWNOACTIVATE);
	}
}

void Workspace::Dock(DockClient* c, int side, int group)
{
	Open();
	if (hwnd)
		dock.Dock(c, side, group);
}

void Workspace::OnShown(DockClient* c)
{
	if (IsOpen())
		dock.OnShown(c);
}

void Workspace::Tick()
{
	if (!hwnd)
		return;
	dock.Tick();
	if (PaneState() != panestate)
		InvalidateTitle();		// a pane opened or closed, got its first window or lost its last
	int n = dock.WindowCount();
	if (n > usedcount && IsOpen())
		MarkUsed();				// a window was docked here (dragged, a Dock item, a tab from elsewhere)
	usedcount = n;
	if ((n == 0) != (lastcount == 0) || lastcount < 0)
	{
		lastcount = n;
		dock.Layout();
		InvalidateRect(hwnd, 0, TRUE);
	}
}

void Workspace::MarkUsed()
{
	if (lastused == this)
		return;
	lastused = this;
	char buf[8];
	wsprintf(buf, "%d", number);
	WritePrivateProfileString("Workspace", "DockTarget", buf, GetM88IniPath());
}

void Workspace::LoadLastUsed(Workspace* list, int n)
{
	int k = GetPrivateProfileInt("Workspace", "DockTarget", 1, GetM88IniPath());
	lastused = &list[(k >= 1 && k <= n) ? k - 1 : 0];
}

void Workspace::Repaint()
{
	if (!hwnd)
		return;
	dock.Repaint();
	InvalidateTitle();
	InvalidateRect(hwnd, 0, TRUE);
}

// ---------------------------------------------------------------------------
//	The window: the panes are its children (DockHost); with none, a hint
//
LRESULT CALLBACK Workspace::WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
	Workspace* ws = (Workspace*) GetWindowLongPtr(h, GWLP_USERDATA);
	if (msg == WM_NCCREATE)
	{
		ws = (Workspace*) ((CREATESTRUCT*) lp)->lpCreateParams;
		SetWindowLongPtr(h, GWLP_USERDATA, (LONG_PTR) ws);
		ws->hwnd = h;
	}
	return ws ? ws->Message(msg, wp, lp) : DefWindowProc(h, msg, wp, lp);
}

LRESULT Workspace::Message(UINT msg, WPARAM wp, LPARAM lp)
{
	LRESULT ret;
	if (TitleMessage(msg, wp, lp, &ret))
		return ret;
	switch (msg)
	{
	case WM_SIZE:
		titlehot = titlepressed = -1;
		titleitems.clear();
		dock.Layout();
		InvalidateRect(hwnd, 0, TRUE);
		break;
	case WM_PARENTNOTIFY:
		// a click on a docked window gives it the keys (Ctrl+/-, its own keys), as a click in the main
		// window's panes does (WinUI::WmParentNotify); the tape window takes no keys, so not it
		{
			UINT ev = LOWORD(wp);
			if (ev == WM_LBUTTONDOWN || ev == WM_RBUTTONDOWN || ev == WM_MBUTTONDOWN)
			{
				POINT sp = { (short) LOWORD(lp), (short) HIWORD(lp) };
				ClientToScreen(hwnd, &sp);
				for (HWND w = WindowFromPoint(sp); w && w != hwnd; w = GetParent(w))
				{
					DockClient* c = DockClient::FindByWindow(w);
					if (c)
					{
						const char* sec = c->DockSection();
						if (c->IsDocked() && !(sec && !lstrcmp(sec, "TapeWindow")) && GetFocus() != w && !IsChild(w, GetFocus()))
							SetFocus(w);
						break;
					}
				}
			}
		}
		break;
	case WM_ACTIVATE:
		if (LOWORD(wp) != WA_INACTIVE)
			MarkUsed();
		break;
	case WM_ERASEBKGND:
		return 1;
	case WM_PAINT:
		Paint();
		return 0;
	case WM_CLOSE:
		Close();
		return 0;
	case WM_GETMINMAXINFO:
		{
			int dpi = Dpi::GetForWindow(hwnd);
			((MINMAXINFO*) lp)->ptMinTrackSize.x = MulDiv(240, dpi, 96);
			((MINMAXINFO*) lp)->ptMinTrackSize.y = MulDiv(160, dpi, 96);
		}
		return 0;
	case WM_DPICHANGED:
		{
			const RECT* r = (const RECT*) lp;
			dock.SetTopInset(TitleHeight());
			titleitems.clear();
			SetWindowPos(hwnd, 0, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
			dock.Repaint();
			dock.Layout();
		}
		return 0;
	}
	return DefWindowProc(hwnd, msg, wp, lp);
}

void Workspace::Paint()
{
	PAINTSTRUCT ps;
	HDC dc = BeginPaint(hwnd, &ps);
	PaintTitle(dc);
	RECT c;
	GetClientRect(hwnd, &c);
	c.top = Min(int(c.bottom), TitleHeight());
	HBRUSH bg = CreateSolidBrush(Theme::C().emptybg);
	FillRect(dc, &c, bg);
	DeleteObject(bg);
	bool closed = dock.WindowCount() > 0 && dock.VisibleBits() == 0;	// windows in it, but their panes closed
	if (dock.WindowCount() == 0 || closed)
	{
		// nothing docked yet: how to put a window here (or, all closed: how to open them)
		int dpi = Dpi::GetForWindow(hwnd);
		HFONT f = CreateFont(-MulDiv(10, dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
		HFONT fb = CreateFont(-MulDiv(12, dpi, 72), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
		SetBkMode(dc, TRANSPARENT);
		HGDIOBJ old = SelectObject(dc, fb);
		SetTextColor(dc, Theme::C().stripfg);
		RECT r = c;
		r.bottom = (c.top + c.bottom) / 2 - MulDiv(4, dpi, 96);
		r.top = r.bottom - MulDiv(24, dpi, 96);
		DrawText(dc, title.c_str(), -1, &r, DT_CENTER | DT_BOTTOM | DT_SINGLELINE | DT_NOPREFIX);
		SelectObject(dc, f);
		SetTextColor(dc, Theme::C().stripgray);
		r = c;
		r.top = (c.top + c.bottom) / 2 + MulDiv(4, dpi, 96);
		InflateRect(&r, -MulDiv(16, dpi, 96), 0);
		DrawText(dc, closed ? "Its panes are closed.\nOpen one with the pane buttons on the title bar."
					 : "Windows docked here leave the PC-8801 screen as it is.\n"
					   "Drag a window here by its title bar, or right-click its title bar and choose one of its Dock items.",
				 -1, &r, DT_CENTER | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
		SelectObject(dc, old);
		DeleteObject(f);
		DeleteObject(fb);
	}
	EndPaint(hwnd, &ps);
}

// ---------------------------------------------------------------------------
//	The title row (as the main window's, uititle.cpp): Windows' title bar is taken away (WM_NCCALCSIZE puts the
//	client area's top at the window's), and the row is drawn and hit-tested here
//
int Workspace::Scale(int v)
{
	return MulDiv(v, hwnd ? Dpi::GetForWindow(hwnd) : 96, 96);
}

int Workspace::TitleHeight()
{
	return Scale(title_h);
}

// the pane buttons' state: for each side, shown and has windows
int Workspace::PaneState()
{
	int s = 0;
	for (int i = 0; i < DockHost::nsides; i++)
		s |= ((dock.IsPaneShown(i) ? 1 : 0) | (dock.HasWindows(i) ? 2 : 0)) << (i * 2);
	return s;
}

void Workspace::TitleFonts()
{
	UINT dpi = Dpi::GetForWindow(hwnd);
	if (titlefont && titlefontdpi == dpi)
		return;
	if (titlefont)
		DeleteObject(titlefont);
	if (titleglyph)
		DeleteObject(titleglyph);
	NONCLIENTMETRICSW ncm;
	Dpi::GetNonClientMetrics(&ncm, dpi);
	ncm.lfMenuFont.lfWeight = FW_BOLD;			// the title, bold as the main window's
	titlefont = CreateFontIndirectW(&ncm.lfMenuFont);
	// the caption buttons' glyphs: Segoe Fluent Icons (Windows 11), else Segoe MDL2 Assets (10)
	LOGFONTW lf;
	memset(&lf, 0, sizeof(lf));
	lf.lfHeight = -MulDiv(10, dpi, 96);
	lf.lfCharSet = DEFAULT_CHARSET;
	lf.lfQuality = CLEARTYPE_QUALITY;
	lstrcpyW(lf.lfFaceName, L"Segoe Fluent Icons");
	titleglyph = CreateFontIndirectW(&lf);
	HDC dc = GetDC(hwnd);
	HGDIOBJ old = SelectObject(dc, titleglyph);
	WCHAR face[LF_FACESIZE] = L"";
	GetTextFaceW(dc, LF_FACESIZE, face);
	SelectObject(dc, old);
	ReleaseDC(hwnd, dc);
	if (lstrcmpiW(face, L"Segoe Fluent Icons"))
	{
		DeleteObject(titleglyph);
		lstrcpyW(lf.lfFaceName, L"Segoe MDL2 Assets");
		titleglyph = CreateFontIndirectW(&lf);
	}
	titlefontdpi = dpi;
}

// icon on the left; from the right: close, maximize, a gap, the pane buttons (right, bottom, top, left)
void Workspace::TitleLayout()
{
	titleitems.clear();
	RECT c;
	GetClientRect(hwnd, &c);
	int h = TitleHeight();
	TitleItem it;
	it.kind = ti_icon, it.index = 0;
	SetRect(&it.rect, 0, 0, Scale(title_iconw), h);
	titleitems.push_back(it);
	int r = c.right, cw = Scale(title_captionw);
	it.kind = ti_close;
	SetRect(&it.rect, r - cw, 0, r, h), r -= cw;
	titleitems.push_back(it);
	it.kind = ti_max;
	SetRect(&it.rect, r - cw, 0, r, h), r -= cw;
	titleitems.push_back(it);
	r -= Scale(title_gap);
	static const int order[4] = { DockHost::right, DockHost::bottom, DockHost::top, DockHost::left };
	int pw = Scale(title_panew);
	for (int k = 0; k < 4; k++)
	{
		it.kind = ti_pane, it.index = order[k];
		SetRect(&it.rect, r - pw, 0, r, h), r -= pw;
		titleitems.push_back(it);
	}
}

const Workspace::TitleItem* Workspace::TitleItemAt(POINT pt)
{
	if (pt.y < 0 || pt.y >= TitleHeight())
		return 0;
	if (titleitems.empty())
		TitleLayout();
	for (size_t i = 0; i < titleitems.size(); i++)
		if (PtInRect(&titleitems[i].rect, pt))
			return &titleitems[i];
	return 0;
}

void Workspace::InvalidateTitle()
{
	if (!hwnd)
		return;
	titleitems.clear();
	RECT r;
	GetClientRect(hwnd, &r);
	r.bottom = TitleHeight();
	InvalidateRect(hwnd, &r, FALSE);
}

void Workspace::SetTitleHot(int hot, int pressed)
{
	if (hot == titlehot && pressed == titlepressed)
		return;
	titlehot = hot, titlepressed = pressed;
	RECT r;
	GetClientRect(hwnd, &r);
	r.bottom = TitleHeight();
	InvalidateRect(hwnd, &r, FALSE);
}

void Workspace::PaintTitle(HDC hdc)
{
	TitleLayout();
	TitleFonts();
	panestate = PaneState();
	RECT c;
	GetClientRect(hwnd, &c);
	int w = c.right, h = Min(TitleHeight(), int(c.bottom));
	if (w <= 0 || h <= 0)
		return;
	HDC dc = CreateCompatibleDC(hdc);
	HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
	HGDIOBJ oldbmp = SelectObject(dc, bmp);
	COLORREF bg, fg, hot, pushed;
	Theme::TitleColors(titleactive, &bg, &fg, &hot, &pushed);
	RECT all = { 0, 0, w, h };
	HBRUSH b = CreateSolidBrush(bg);
	FillRect(dc, &all, b);
	DeleteObject(b);
	SetBkMode(dc, TRANSPARENT);
	HGDIOBJ oldfont = SelectObject(dc, titlefont);
	int iconright = 0, buttonsleft = w;
	for (size_t i = 0; i < titleitems.size(); i++)
	{
		const TitleItem& it = titleitems[i];
		bool ishot = titlehot == int(i);
		bool isdown = titlepressed == int(i) && ishot;
		COLORREF back = isdown ? pushed : ishot ? hot : bg;
		if (it.kind == ti_close && (ishot || titlepressed == int(i)))
			back = isdown ? RGB(0x94, 0x1e, 0x13) : RGB(0xc4, 0x2b, 0x1c);
		if (back != bg)
		{
			HBRUSH hb = CreateSolidBrush(back);
			FillRect(dc, &it.rect, hb);
			DeleteObject(hb);
		}
		RECT r = it.rect;
		if (it.kind != ti_icon)
			buttonsleft = Min(buttonsleft, int(r.left));
		switch (it.kind)
		{
		case ti_icon:
			{
				iconright = r.right;
				int s = Scale(16);
				HICON ic = (HICON) GetClassLongPtr(hwnd, GCLP_HICON);
				if (ic)
					DrawIconEx(dc, (r.left + r.right - s) / 2, (r.top + r.bottom - s) / 2, ic, s, s, 0, 0, DI_NORMAL);
			}
			break;
		case ti_pane:
			{
				int s = Min(Scale(16), h);
				RECT ir = { (r.left + r.right - s) / 2, (r.top + r.bottom - s) / 2, 0, 0 };
				ir.right = ir.left + s, ir.bottom = ir.top + s;
				bool has = dock.HasWindows(it.index);
				DebugButtons::DrawPaneIcon(dc, ir, it.index, has && dock.IsPaneShown(it.index), has ? fg : Theme::Mix(fg, bg, 150));
			}
			break;
		case ti_max:
		case ti_close:
			{
				WCHAR g = it.kind == ti_close ? 0xE8BB : IsZoomed(hwnd) ? 0xE923 : 0xE922;
				HGDIOBJ of = SelectObject(dc, titleglyph);
				SetTextColor(dc, (it.kind == ti_close && (ishot || titlepressed == int(i))) ? RGB(255, 255, 255) : fg);
				DrawTextW(dc, &g, 1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
				SelectObject(dc, of);
			}
			break;
		}
	}
	// the title, after the icon (left out when there's no room)
	char text[128] = "";
	GetWindowText(hwnd, text, sizeof(text));
	RECT tr = { iconright, 0, buttonsleft - Scale(title_gap), h };
	if (text[0] && tr.right > tr.left)
	{
		SetTextColor(dc, fg);
		DrawText(dc, text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
	}
	SelectObject(dc, oldfont);
	BitBlt(hdc, 0, 0, w, h, dc, 0, 0, SRCCOPY);
	SelectObject(dc, oldbmp);
	DeleteObject(bmp);
	DeleteDC(dc);
}

// The title row's messages (WndProc calls it first): true if handled, with the result in *ret
bool Workspace::TitleMessage(UINT msg, WPARAM wp, LPARAM lp, LRESULT* ret)
{
	switch (msg)
	{
	case WM_NCCALCSIZE:
		if (wp)
		{
			// no title bar: the client area goes up to the window's top (maximized: less the frame off the screen)
			NCCALCSIZE_PARAMS* p = (NCCALCSIZE_PARAMS*) lp;
			int top = p->rgrc[0].top;
			*ret = DefWindowProc(hwnd, msg, wp, lp);
			p->rgrc[0].top = top;
			if (IsZoomed(hwnd))
			{
				UINT dpi = Dpi::GetForWindow(hwnd);
				p->rgrc[0].top += Dpi::GetSystemMetrics(SM_CYFRAME, dpi) + Dpi::GetSystemMetrics(SM_CXPADDEDBORDER, dpi);
			}
			return true;
		}
		break;

	case WM_NCHITTEST:
		{
			LRESULT h = DefWindowProc(hwnd, msg, wp, lp);
			if (h != HTCLIENT)
			{
				*ret = h;
				return true;
			}
			POINT pt = { (short) LOWORD(lp), (short) HIWORD(lp) };
			ScreenToClient(hwnd, &pt);
			if (pt.y >= TitleHeight())
			{
				*ret = HTCLIENT;
				return true;
			}
			if (!IsZoomed(hwnd))
			{
				// the top edge sizes it, as a frame would
				UINT dpi = Dpi::GetForWindow(hwnd);
				int fr = Dpi::GetSystemMetrics(SM_CYFRAME, dpi) + Dpi::GetSystemMetrics(SM_CXPADDEDBORDER, dpi);
				if (pt.y < fr)
				{
					RECT c;
					GetClientRect(hwnd, &c);
					*ret = pt.x < fr * 2 ? HTTOPLEFT : pt.x >= c.right - fr * 2 ? HTTOPRIGHT : HTTOP;
					return true;
				}
			}
			const TitleItem* it = TitleItemAt(pt);
			*ret = !it ? HTCAPTION : it->kind == ti_icon ? HTSYSMENU : it->kind == ti_max ? HTMAXBUTTON
				 : it->kind == ti_close ? HTCLOSE : HTCLIENT;
			return true;
		}

	case WM_NCACTIVATE:
		titleactive = wp != 0;
		titlehot = titlepressed = -1;
		*ret = DefWindowProc(hwnd, msg, wp, -1);		// Windows doesn't draw its old title bar
		InvalidateTitle();
		return true;

	case WM_SETTEXT:
		*ret = DefWindowProc(hwnd, msg, wp, lp);
		InvalidateTitle();
		return true;

	case WM_SETTINGCHANGE:
	case WM_SYSCOLORCHANGE:
	case 0x0320:		// WM_DWMCOLORIZATIONCOLORCHANGED
		InvalidateTitle();
		break;

	// maximize and close (non-client: Windows 11's snap layouts come from HTMAXBUTTON)
	case WM_NCMOUSEMOVE:
	case WM_NCLBUTTONDOWN:
	case WM_NCLBUTTONUP:
	case WM_NCLBUTTONDBLCLK:
		{
			POINT pt = { (short) LOWORD(lp), (short) HIWORD(lp) };
			ScreenToClient(hwnd, &pt);
			const TitleItem* it = TitleItemAt(pt);
			int idx = it ? int(it - &titleitems[0]) : -1;
			bool button = it && (it->kind == ti_max || it->kind == ti_close);
			if (msg == WM_NCMOUSEMOVE)
			{
				TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE | TME_NONCLIENT, hwnd, 0 };
				TrackMouseEvent(&tme);
				SetTitleHot(button ? idx : -1, titlepressed);
				break;
			}
			if (!button)
				break;
			if (msg == WM_NCLBUTTONDOWN || msg == WM_NCLBUTTONDBLCLK)
				SetTitleHot(idx, idx);
			else
			{
				bool hit = titlepressed == idx;
				SetTitleHot(idx, -1);
				if (hit)
					PostMessage(hwnd, WM_SYSCOMMAND, it->kind == ti_close ? SC_CLOSE : IsZoomed(hwnd) ? SC_RESTORE : SC_MAXIMIZE, 0);
			}
			*ret = 0;
			return true;
		}

	case WM_NCMOUSELEAVE:
		if (titlehot >= 0 && titlehot < int(titleitems.size()) && titleitems[titlehot].kind != ti_pane)
			SetTitleHot(-1, -1);
		break;

	// the pane buttons (client)
	case WM_MOUSEMOVE:
	case WM_LBUTTONDOWN:
	case WM_LBUTTONDBLCLK:
	case WM_LBUTTONUP:
		{
			POINT pt = { (short) LOWORD(lp), (short) HIWORD(lp) };
			if (msg == WM_LBUTTONUP && GetCapture() == hwnd)
				ReleaseCapture();
			const TitleItem* it = TitleItemAt(pt);
			bool pane = it && it->kind == ti_pane;
			int idx = pane ? int(it - &titleitems[0]) : -1;
			if (msg == WM_MOUSEMOVE)
			{
				TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
				TrackMouseEvent(&tme);
				SetTitleHot(idx, titlepressed);
			}
			else if (msg != WM_LBUTTONUP)
			{
				if (pane)
				{
					SetCapture(hwnd);
					SetTitleHot(idx, idx);
				}
			}
			else
			{
				bool hit = pane && titlepressed == idx;
				SetTitleHot(idx, -1);
				if (hit)
				{
					dock.ShowPane(it->index, !dock.IsPaneShown(it->index));
					InvalidateTitle();
					InvalidateRect(hwnd, 0, TRUE);
				}
			}
			*ret = 0;
			return true;
		}

	case WM_MOUSELEAVE:
		if (titlehot >= 0 && titlehot < int(titleitems.size()) && titleitems[titlehot].kind == ti_pane)
			SetTitleHot(-1, titlepressed);
		break;
	}
	return false;
}
