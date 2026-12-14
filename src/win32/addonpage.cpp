// ---------------------------------------------------------------------------
//	M88-Custom: Configure pages of add-on modules (*.m88)
// ---------------------------------------------------------------------------
//	Small layout adjustments to the pages of known add-ons, made after the add-on has created its
//	page. The add-on's file and its template are not changed. PcgSound.m88's HAL page: its L/R
//	check boxes sit 1 dialog unit above the rows of sliders they belong to, the two columns are
//	only 1 unit apart, and the R heading sits 1 unit further left over its box than L does.

#include "headers.h"
#include "addonpage.h"

namespace
{
	const char prop[] = "M88CustomAddonPage";

	// A control of an add-on's page, by id or (for an IDC_STATIC) by its text, moved by dx, dy dialog units
	struct Move
	{
		const char* addon;		// the add-on's file name
		int id;					// 0: find it by text
		const char* text;
		int dx, dy;
	};
	const Move moves[] =
	{
		{ "PcgSound.m88", 1015, 0, 0, 1 },		// L boxes (PSG 1-4), down to their rows
		{ "PcgSound.m88", 1016, 0, 0, 1 },
		{ "PcgSound.m88", 1017, 0, 0, 1 },
		{ "PcgSound.m88", 1018, 0, 0, 1 },
		{ "PcgSound.m88", 1019, 0, 2, 1 },		// R boxes: down, and 3 units clear of L instead of 1
		{ "PcgSound.m88", 1020, 0, 2, 1 },
		{ "PcgSound.m88", 1021, 0, 2, 1 },
		{ "PcgSound.m88", 1022, 0, 2, 1 },
		{ "PcgSound.m88", 0, "R", 3, 0 },		// R heading: 2 units into its box, as L is
		{ 0 },
	};

	// One per add-on page: the add-on's own procedure and lParam
	struct Wrap
	{
		DLGPROC proc;
		LPARAM lparam;
		char addon[MAX_PATH];		// its file name
		PROPSHEETPAGE page;			// the copy the add-on's WM_INITDIALOG gets, with its own lParam
	};
	vector<Wrap*> wraps;			// kept for M88's lifetime: one for each add-on page, reused

	// WM_SETFONT comes before WM_INITDIALOG, before the page is known: kept and passed on then
	HWND fonthwnd;
	WPARAM fontw;
	LPARAM fontl;

	HWND FindByText(HWND page, const char* text)
	{
		for (HWND c = GetWindow(page, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT))
		{
			char buf[64];
			if (GetDlgCtrlID(c) == 0xffff && GetWindowText(c, buf, sizeof(buf)) && !lstrcmp(buf, text))
				return c;
		}
		return 0;
	}

	void Adjust(HWND page, const char* addon)
	{
		for (const Move* m = moves; m->addon; m++)
		{
			if (lstrcmpi(m->addon, addon))
				continue;
			HWND c = m->id ? GetDlgItem(page, m->id) : FindByText(page, m->text);
			if (!c)
				continue;
			RECT d = { 0, 0, m->dx, m->dy };
			MapDialogRect(page, &d);
			RECT rc;
			GetWindowRect(c, &rc);
			MapWindowPoints(0, page, (POINT*) &rc, 2);
			SetWindowPos(c, 0, rc.left + d.right, rc.top + d.bottom, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
		}
	}

	INT_PTR CALLBACK Thunk(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
	{
		Wrap* w = (Wrap*) GetProp(hwnd, prop);
		if (!w)
		{
			if (msg == WM_SETFONT)
			{
				fonthwnd = hwnd, fontw = wp, fontl = lp;
				return FALSE;
			}
			if (msg != WM_INITDIALOG)
				return FALSE;
			w = (Wrap*) ((const PROPSHEETPAGE*) lp)->lParam;
			SetProp(hwnd, prop, (HANDLE) w);
			if (fonthwnd == hwnd)
				w->proc(hwnd, WM_SETFONT, fontw, fontl);
			fonthwnd = 0;
			memcpy(&w->page, (const void*) lp, sizeof(PROPSHEETPAGE));
			w->page.pfnDlgProc = w->proc;
			w->page.lParam = w->lparam;
			INT_PTR r = w->proc(hwnd, msg, wp, (LPARAM) &w->page);
			Adjust(hwnd, w->addon);
			return r;
		}
		if (msg == WM_NCDESTROY)
			RemoveProp(hwnd, prop);
		return w->proc(hwnd, msg, wp, lp);
	}
}

void AddonPageWrap(PROPSHEETPAGE* psp)
{
	if (!psp->pfnDlgProc)
		return;
	// only pages there's something to adjust on
	char path[MAX_PATH];
	if (!GetModuleFileName(psp->hInstance, path, MAX_PATH))
		return;
	const char* name = strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path;
	const Move* m = moves;
	while (m->addon && lstrcmpi(m->addon, name))
		m++;
	if (!m->addon)
		return;

	Wrap* w = 0;
	for (size_t i = 0; i < wraps.size(); i++)
		if (wraps[i]->proc == psp->pfnDlgProc && wraps[i]->lparam == psp->lParam)
			w = wraps[i];
	if (!w)
	{
		w = new Wrap;
		memset(w, 0, sizeof(*w));
		w->proc = psp->pfnDlgProc;
		w->lparam = psp->lParam;
		lstrcpyn(w->addon, name, MAX_PATH);
		wraps.push_back(w);
	}
	psp->pfnDlgProc = Thunk;
	psp->lParam = (LPARAM) w;
}
