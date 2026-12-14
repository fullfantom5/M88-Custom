// ---------------------------------------------------------------------------
//	M88gn - PC-8801 emulator
//	テーマ: 本体の窓の枠まわりの色
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------

#include "headers.h"
#include "uitheme.h"
#include "88config.h"
#include "dpi.h"

using namespace PC8801;

namespace Theme
{
	bool stripdrawing = false;
	static int current = system;
	static Colors colors;

	static const char* const inisection = "M88p2 for Windows";

	int Get()
	{
		return current;
	}

	bool IsDark(int t)
	{
		return t == dark || t == ocean || t == violet || t == forest || t == crimson;
	}

	void Set(int t)
	{
		if (t < 0 || t >= count)
			t = system;
		current = t;
		char buf[8];
		wsprintf(buf, "%d", t);
		WritePrivateProfileString(inisection, "Theme", buf, GetM88IniPath());
	}

	void Load()
	{
		int t = GetPrivateProfileInt(inisection, "Theme", system, GetM88IniPath());
		current = (t >= 0 && t < count) ? t : system;
	}

	void ApplyScrollBars(HWND hwnd)
	{
		typedef HRESULT (WINAPI* SetWindowThemeFn)(HWND, LPCWSTR, LPCWSTR);
		static HMODULE uxtheme = LoadLibrary("uxtheme.dll");
		static SetWindowThemeFn setwt = uxtheme ? (SetWindowThemeFn) GetProcAddress(uxtheme, "SetWindowTheme") : 0;
		if (!setwt || !hwnd || !IsWindow(hwnd))
			return;
		setwt(hwnd, IsDark(current) ? L"DarkMode_Explorer" : 0, 0);
		ApplyCaption(hwnd);				// m88-custom
		// 枠 (スクロールバー) を描き直す
		SetWindowPos(hwnd, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
	}

	COLORREF Mix(COLORREF a, COLORREF b, int t)
	{
		return RGB(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t / 256,
				   GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t / 256,
				   GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t / 256);
	}

	const Colors& C()
	{
		Colors& c = colors;
		switch (current)
		{
		case dark:		// VS Code の Dark Modern に近い色
			c.titlebg = RGB(0x1f, 0x1f, 0x1f), c.titlefg = RGB(0xcc, 0xcc, 0xcc);
			c.titleibg = RGB(0x1f, 0x1f, 0x1f), c.titleifg = RGB(0x80, 0x80, 0x80);
			c.panebg = RGB(0x18, 0x18, 0x18);
			c.tabfg = RGB(0x9d, 0x9d, 0x9d);
			c.tabselbg = RGB(0x26, 0x26, 0x26), c.tabselfg = RGB(0xff, 0xff, 0xff);
			c.tabaccent = RGB(0x00, 0x78, 0xd4);
			c.tabsep = RGB(0x3c, 0x3c, 0x3c);
			c.stripfg = RGB(0xcc, 0xcc, 0xcc), c.stripgray = RGB(0x6e, 0x6e, 0x6e);
			c.splitter = RGB(0x2b, 0x2b, 0x2b);
			c.emptybg = RGB(0x18, 0x18, 0x18);
			c.statusbg = RGB(0x18, 0x18, 0x18), c.statusfg = RGB(0xcc, 0xcc, 0xcc);
			c.statussep = RGB(0x3c, 0x3c, 0x3c);
			break;

		case beige:		// PC-8801 本体のようなアイボリー・ベージュに、こげ茶の字
			c.titlebg = RGB(0xcd, 0xbe, 0x9c), c.titlefg = RGB(0x3a, 0x2a, 0x18);
			c.titleibg = RGB(0xdd, 0xd2, 0xb8), c.titleifg = RGB(0x8a, 0x7a, 0x60);
			c.panebg = RGB(0xd8, 0xcc, 0xb0);
			c.tabfg = RGB(0x6a, 0x56, 0x3c);
			c.tabselbg = RGB(0xef, 0xe7, 0xd4), c.tabselfg = RGB(0x2e, 0x1f, 0x0e);
			c.tabaccent = RGB(0x9a, 0x5b, 0x2a);
			c.tabsep = RGB(0xb0, 0x9e, 0x78);
			c.stripfg = RGB(0x3a, 0x2a, 0x18), c.stripgray = RGB(0xa0, 0x90, 0x70);
			c.splitter = RGB(0xc4, 0xb4, 0x8e);
			c.emptybg = RGB(0xcf, 0xc2, 0xa4);
			c.statusbg = RGB(0xcd, 0xbe, 0x9c), c.statusfg = RGB(0x3a, 0x2a, 0x18);
			c.statussep = RGB(0xb0, 0x9e, 0x78);
			break;

		// m88-custom: four more, in muted colours that go with the extra windows (Sound meter, Volume mixer,
		// Game info...): Ocean a deep sea blue, Violet a dusky violet, Forest a deep green, Crimson a warm
		// wine red, each with a soft accent of its own colour
		case ocean:
			c.titlebg = RGB(0x1f, 0x2d, 0x52), c.titlefg = RGB(0xd3, 0xde, 0xf5);
			c.titleibg = RGB(0x1a, 0x26, 0x45), c.titleifg = RGB(0x6c, 0x7c, 0xa3);
			c.panebg = RGB(0x1a, 0x26, 0x45);
			c.tabfg = RGB(0x92, 0xa3, 0xc9);
			c.tabselbg = RGB(0x25, 0x35, 0x63), c.tabselfg = RGB(0xf0, 0xf5, 0xff);
			c.tabaccent = RGB(0x6f, 0x9b, 0xe0);
			c.tabsep = RGB(0x2f, 0x41, 0x70);
			c.stripfg = RGB(0xd3, 0xde, 0xf5), c.stripgray = RGB(0x6c, 0x7c, 0xa3);
			c.splitter = RGB(0x26, 0x36, 0x5f);
			c.emptybg = RGB(0x13, 0x1c, 0x33);
			c.statusbg = RGB(0x1a, 0x26, 0x45), c.statusfg = RGB(0xbc, 0xcb, 0xea);
			c.statussep = RGB(0x2f, 0x41, 0x70);
			break;

		case violet:
			c.titlebg = RGB(0x2a, 0x23, 0x40), c.titlefg = RGB(0xdd, 0xd3, 0xf0);
			c.titleibg = RGB(0x22, 0x1c, 0x33), c.titleifg = RGB(0x75, 0x69, 0x8f);
			c.panebg = RGB(0x1e, 0x19, 0x2d);
			c.tabfg = RGB(0x9b, 0x8f, 0xb8);
			c.tabselbg = RGB(0x2e, 0x26, 0x45), c.tabselfg = RGB(0xf1, 0xec, 0xfa);
			c.tabaccent = RGB(0xa9, 0x8f, 0xd6);
			c.tabsep = RGB(0x3b, 0x32, 0x54);
			c.stripfg = RGB(0xdd, 0xd3, 0xf0), c.stripgray = RGB(0x75, 0x69, 0x8f);
			c.splitter = RGB(0x30, 0x28, 0x4a);
			c.emptybg = RGB(0x17, 0x13, 0x1f);
			c.statusbg = RGB(0x22, 0x1c, 0x33), c.statusfg = RGB(0xc8, 0xbd, 0xe0);
			c.statussep = RGB(0x3b, 0x32, 0x54);
			break;

		case forest:
			c.titlebg = RGB(0x23, 0x3a, 0x30), c.titlefg = RGB(0xd2, 0xe5, 0xda);
			c.titleibg = RGB(0x1d, 0x30, 0x28), c.titleifg = RGB(0x6a, 0x8a, 0x7b);
			c.panebg = RGB(0x1b, 0x2b, 0x24);
			c.tabfg = RGB(0x8f, 0xb0, 0xa0);
			c.tabselbg = RGB(0x29, 0x45, 0x3a), c.tabselfg = RGB(0xee, 0xf6, 0xf1);
			c.tabaccent = RGB(0x7c, 0xbf, 0x9a);
			c.tabsep = RGB(0x33, 0x50, 0x3f);
			c.stripfg = RGB(0xd2, 0xe5, 0xda), c.stripgray = RGB(0x6a, 0x8a, 0x7b);
			c.splitter = RGB(0x2a, 0x43, 0x37);
			c.emptybg = RGB(0x14, 0x21, 0x1b);
			c.statusbg = RGB(0x1d, 0x30, 0x28), c.statusfg = RGB(0xbc, 0xd6, 0xc8);
			c.statussep = RGB(0x33, 0x50, 0x3f);
			break;

		case crimson:
			c.titlebg = RGB(0x4a, 0x1f, 0x2a), c.titlefg = RGB(0xf0, 0xd7, 0xdc);
			c.titleibg = RGB(0x3a, 0x1a, 0x22), c.titleifg = RGB(0x94, 0x66, 0x70);
			c.panebg = RGB(0x33, 0x17, 0x1e);
			c.tabfg = RGB(0xc7, 0x9a, 0xa4);
			c.tabselbg = RGB(0x5a, 0x25, 0x33), c.tabselfg = RGB(0xfb, 0xee, 0xf0);
			c.tabaccent = RGB(0xe0, 0x7a, 0x8a);
			c.tabsep = RGB(0x5e, 0x2a, 0x36);
			c.stripfg = RGB(0xf0, 0xd7, 0xdc), c.stripgray = RGB(0x94, 0x66, 0x70);
			c.splitter = RGB(0x4f, 0x22, 0x30);
			c.emptybg = RGB(0x24, 0x11, 0x1a);
			c.statusbg = RGB(0x3a, 0x1a, 0x22), c.statusfg = RGB(0xe3, 0xc4, 0xca);
			c.statussep = RGB(0x5e, 0x2a, 0x36);
			break;

		default:		// Windows の色
			c.titlebg = c.titleibg = GetSysColor(COLOR_3DFACE);		// タイトルの段は uititle.cpp が Windows の設定から決める
			c.titlefg = c.titleifg = GetSysColor(COLOR_BTNTEXT);
			c.panebg = GetSysColor(COLOR_3DFACE);
			c.tabfg = Mix(GetSysColor(COLOR_BTNTEXT), c.panebg, 100);
			c.tabselbg = GetSysColor(COLOR_WINDOW), c.tabselfg = GetSysColor(COLOR_WINDOWTEXT);
			c.tabaccent = GetSysColor(COLOR_HIGHLIGHT);
			c.tabsep = GetSysColor(COLOR_3DSHADOW);
			c.stripfg = GetSysColor(COLOR_MENUTEXT), c.stripgray = GetSysColor(COLOR_GRAYTEXT);
			c.splitter = GetSysColor(COLOR_3DFACE);
			c.emptybg = GetSysColor(COLOR_APPWORKSPACE);
			c.statusbg = GetSysColor(COLOR_3DFACE), c.statusfg = GetSysColor(COLOR_BTNTEXT);
			c.statussep = GetSysColor(COLOR_3DSHADOW);
			break;
		}
		return c;
	}
}

// ---------------------------------------------------------------------------
//	m88-custom: floating windows' title bar and menu bar in the theme's colours
//
namespace Theme
{
	static void SubclassMenuBar(HWND hwnd);

	void ApplyCaption(HWND hwnd)
	{
		if (!hwnd || !IsWindow(hwnd) || (GetWindowLong(hwnd, GWL_STYLE) & WS_CHILD))
			return;
		typedef HRESULT (WINAPI* SetAttrFn)(HWND, DWORD, LPCVOID, DWORD);
		static HMODULE dwm = LoadLibrary("dwmapi.dll");
		static SetAttrFn set = dwm ? (SetAttrFn) GetProcAddress(dwm, "DwmSetWindowAttribute") : 0;
		if (!set)
			return;
		BOOL darkmode = IsDark(current);
		if (FAILED(set(hwnd, 20, &darkmode, sizeof(darkmode))))		// DWMWA_USE_IMMERSIVE_DARK_MODE (Windows 10 20H1 on)
			set(hwnd, 19, &darkmode, sizeof(darkmode));				// its number before that
		COLORREF caption = 0xffffffff, text = 0xffffffff;			// DWMWA_COLOR_DEFAULT
		if (current != system)
			caption = C().titlebg, text = C().titlefg;
		set(hwnd, 35, &caption, sizeof(caption));					// DWMWA_CAPTION_COLOR (Windows 11)
		set(hwnd, 36, &text, sizeof(text));							// DWMWA_TEXT_COLOR (Windows 11)
		DWORD corner = 2;											// DWMWCP_ROUND: tool windows too (Windows 11)
		set(hwnd, 33, &corner, sizeof(corner));					// DWMWA_WINDOW_CORNER_PREFERENCE
		SubclassMenuBar(hwnd);
	}

	// m88-custom: the floating windows, marked with a window property (removed when the window goes)
	static const char floatprop[] = "M88CustomFloating";

	static LRESULT CALLBACK FloatingSubclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR)
	{
		if (msg == WM_NCDESTROY)
		{
			RemoveProp(hwnd, floatprop);
			RemoveWindowSubclass(hwnd, FloatingSubclass, 3);
		}
		return DefSubclassProc(hwnd, msg, wp, lp);
	}

	void AddFloating(HWND hwnd)
	{
		if (!hwnd)
			return;
		if (!GetProp(hwnd, floatprop))
		{
			SetProp(hwnd, floatprop, (HANDLE) 1);
			SetWindowSubclass(hwnd, FloatingSubclass, 3, 0);
		}
		ApplyCaption(hwnd);
	}

	static BOOL CALLBACK ApplyFloatingProc(HWND hwnd, LPARAM)
	{
		if (GetProp(hwnd, floatprop))
		{
			ApplyCaption(hwnd);
			RedrawWindow(hwnd, 0, 0, RDW_FRAME | RDW_INVALIDATE);
		}
		return TRUE;
	}

	void ApplyFloatingAll()
	{
		EnumThreadWindows(GetCurrentThreadId(), ApplyFloatingProc, 0);
	}

	bool ThemedMenuBar()
	{
		return current != system;
	}

	// A floating window's menu bar in the theme's colours. Windows draws a menu bar with owner-drawn items
	// (the debug buttons, the address) the classic way, in the system's colours and without the theme
	// hooks (WM_UAHDRAWMENU), so with a theme on its text items are made owner-drawn too and drawn here,
	// and the bar's empty part is painted after Windows draws the frame. The pane's strip (docked) draws
	// the items itself: they go back to plain text items before the window is docked
	namespace
	{
		// an item made owner-drawn here: its position in the bar, under this mark
		const ULONG_PTR mark = 0x4d380000, markmask = 0xffff0000;

		HFONT BarFont(HWND hwnd)
		{
			static HFONT font = 0;
			static UINT fontdpi = 0;
			UINT dpi = Dpi::GetForWindow(hwnd);
			if (font && fontdpi == dpi)
				return font;
			if (font)
				DeleteObject(font);
			NONCLIENTMETRICSW ncm;
			Dpi::GetNonClientMetrics(&ncm, dpi);
			font = CreateFontIndirectW(&ncm.lfMenuFont);
			fontdpi = dpi;
			return font;
		}

		void Fill(HDC dc, const RECT& r, COLORREF c)
		{
			HBRUSH b = CreateSolidBrush(c);
			FillRect(dc, &r, b);
			DeleteObject(b);
		}

		// The item's text, from the position kept in its data
		bool ItemText(HMENU m, ULONG_PTR data, wchar_t* text, int len)
		{
			text[0] = 0;
			MENUITEMINFOW mii;
			memset(&mii, 0, sizeof(mii));
			mii.cbSize = sizeof(mii);
			mii.fMask = MIIM_STRING;
			mii.dwTypeData = text;
			mii.cch = len - 1;
			return GetMenuItemInfoW(m, int(data & ~markmask), TRUE, &mii) != 0;
		}

		// Each text item of the bar as an owner-drawn item (on), or back as a text item (off). Changing an
		// item's type alone keeps the size Windows measured before, so each is taken out and put back
		void SetOwnerDraw(HWND hwnd, HMENU m, bool on)
		{
			bool changed = false;
			int n = GetMenuItemCount(m);
			for (int i = 0; i < n; i++)
			{
				wchar_t text[256] = L"";
				MENUITEMINFOW mii;
				memset(&mii, 0, sizeof(mii));
				mii.cbSize = sizeof(mii);
				mii.fMask = MIIM_FTYPE | MIIM_ID | MIIM_STATE | MIIM_SUBMENU | MIIM_DATA | MIIM_STRING | MIIM_BITMAP;
				mii.dwTypeData = text;
				mii.cch = 255;
				if (!GetMenuItemInfoW(m, i, TRUE, &mii))
					continue;
				bool ours = (mii.fType & MFT_OWNERDRAW) && (mii.dwItemData & markmask) == mark;
				if (on ? ((mii.fType & (MFT_OWNERDRAW | MFT_SEPARATOR)) || mii.hbmpItem || !text[0] || mii.dwItemData) : !ours)
					continue;
				mii.fMask = MIIM_FTYPE | MIIM_ID | MIIM_STATE | MIIM_SUBMENU | MIIM_DATA | MIIM_STRING;
				mii.fType = on ? (mii.fType | MFT_OWNERDRAW) : (mii.fType & ~MFT_OWNERDRAW);
				mii.dwItemData = on ? (mark | ULONG_PTR(i)) : 0;
				mii.dwTypeData = text;
				RemoveMenu(m, i, MF_BYPOSITION);			// keeps the submenu
				InsertMenuItemW(m, i, TRUE, &mii);
				changed = true;
			}
			if (changed && hwnd && GetMenu(hwnd) == m)
				DrawMenuBar(hwnd);
		}

		void Measure(HWND hwnd, MEASUREITEMSTRUCT* mis)
		{
			wchar_t text[256];
			HMENU m = GetMenu(hwnd);
			if (!m || !ItemText(m, mis->itemData, text, 256))
				return;
			HDC dc = GetDC(hwnd);
			HGDIOBJ old = SelectObject(dc, BarFont(hwnd));
			RECT r = { 0, 0, 0, 0 };
			DrawTextW(dc, text, -1, &r, DT_CALCRECT | DT_SINGLELINE);
			SelectObject(dc, old);
			ReleaseDC(hwnd, dc);
			mis->itemWidth = r.right - r.left;		// Windows adds the space either side
			mis->itemHeight = r.bottom - r.top;
		}

		void Draw(HWND hwnd, const DRAWITEMSTRUCT* dis)
		{
			const Colors& c = C();
			wchar_t text[256];
			ItemText((HMENU) dis->hwndItem, dis->itemData, text, 256);
			UINT st = dis->itemState;
			bool gray = (st & (ODS_GRAYED | ODS_DISABLED)) != 0;
			bool pushed = !gray && (st & ODS_SELECTED), hot = !gray && (st & ODS_HOTLIGHT);
			bool inactive = (st & ODS_INACTIVE) != 0;
			Fill(dis->hDC, dis->rcItem, pushed ? Mix(c.tabselbg, c.stripfg, 60) : hot ? Mix(c.tabselbg, c.stripfg, 30) : c.tabselbg);
			HGDIOBJ old = SelectObject(dis->hDC, BarFont(hwnd));
			SetBkMode(dis->hDC, TRANSPARENT);
			SetTextColor(dis->hDC, gray || inactive ? c.stripgray : c.stripfg);
			RECT r = dis->rcItem;
			DrawTextW(dis->hDC, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | ((st & ODS_NOACCEL) ? DT_HIDEPREFIX : 0));
			SelectObject(dis->hDC, old);
		}

		// The bar's part no item covers, and the line Windows draws under it, in the theme's colour
		void PaintBarSpace(HWND hwnd)
		{
			HMENU m = GetMenu(hwnd);
			MENUBARINFO mbi;
			memset(&mbi, 0, sizeof(mbi));
			mbi.cbSize = sizeof(mbi);
			if (!m || !GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi))
				return;
			RECT wr, cr;
			GetWindowRect(hwnd, &wr);
			GetClientRect(hwnd, &cr);
			MapWindowPoints(hwnd, 0, (POINT*) &cr, 2);
			RECT bar = mbi.rcBar;
			if (bar.bottom < cr.top)
				bar.bottom = cr.top;			// to the client area, over the line under the bar
			OffsetRect(&bar, -wr.left, -wr.top);
			HDC dc = GetWindowDC(hwnd);
			int n = GetMenuItemCount(m);
			for (int i = 0; i < n; i++)
			{
				RECT ir;
				if (GetMenuItemRect(hwnd, m, i, &ir))
				{
					OffsetRect(&ir, -wr.left, -wr.top);
					ExcludeClipRect(dc, ir.left, ir.top, ir.right, ir.bottom);
				}
			}
			Fill(dc, bar, C().tabselbg);
			ReleaseDC(hwnd, dc);
		}
	}

	static bool MenuBarMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, LRESULT* result)
	{
		switch (msg)
		{
		case WM_MEASUREITEM:
			{
				MEASUREITEMSTRUCT* mis = (MEASUREITEMSTRUCT*) lp;
				if (mis->CtlType != ODT_MENU || (mis->itemData & markmask) != mark)
					return false;
				Measure(hwnd, mis);
				*result = TRUE;
				return true;
			}
		case WM_DRAWITEM:
			{
				const DRAWITEMSTRUCT* dis = (const DRAWITEMSTRUCT*) lp;
				if (dis->CtlType != ODT_MENU || (dis->itemData & markmask) != mark)
					return false;
				Draw(hwnd, dis);
				*result = TRUE;
				return true;
			}
		case WM_NCPAINT:
		case WM_NCACTIVATE:
			if (!ThemedMenuBar() || !GetMenu(hwnd))
				return false;
			*result = DefSubclassProc(hwnd, msg, wp, lp);
			PaintBarSpace(hwnd);
			return true;
		}
		return false;
	}

	void PlainMenuBar(HWND hwnd)
	{
		HMENU m = hwnd ? GetMenu(hwnd) : 0;
		if (m)
			SetOwnerDraw(hwnd, m, false);
	}

	static LRESULT CALLBACK MenuBarSubclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR)
	{
		LRESULT r;
		if (MenuBarMessage(hwnd, msg, wp, lp, &r))
			return r;
		if (msg == WM_NCDESTROY)
			RemoveWindowSubclass(hwnd, MenuBarSubclass, 1);
		return DefSubclassProc(hwnd, msg, wp, lp);
	}

	// Floating windows are dialogs (WinMonitor); the main window's menu stays as Windows draws it
	static void SubclassMenuBar(HWND hwnd)
	{
		char cls[16];
		if (!GetClassName(hwnd, cls, sizeof(cls)) || lstrcmp(cls, "#32770"))
			return;
		SetWindowSubclass(hwnd, MenuBarSubclass, 1, 0);
		HMENU m = GetMenu(hwnd);
		if (m)
			SetOwnerDraw(hwnd, m, ThemedMenuBar());
	}
}
