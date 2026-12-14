// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	The welcome window (see welcome.h)
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------
//	It takes the place of two message boxes: the missing-ROM one (a red error on a first start, with a
//	flat list of names and "put them in bios", the layout other M88 versions use) and the notice on
//	compatibility with other M88 versions. What it says about the ROMs comes from Machine::GetROMStatus,
//	as Control -> Machine shows them.

#include "headers.h"
#include "resource.h"
#include "welcome.h"
#include "machine.h"
#include "lang.h"
#include <shellapi.h>

namespace
{
	int Hi(int a, int b) { return a > b ? a : b; }
	int Lo(int a, int b) { return a < b ? a : b; }

	std::wstring Wide(const char* s)
	{
		int n = MultiByteToWideChar(CP_ACP, 0, s, -1, 0, 0);
		std::wstring w(n > 0 ? n - 1 : 0, 0);
		if (n > 1)
			MultiByteToWideChar(CP_ACP, 0, s, -1, &w[0], n);
		return w;
	}

	void Append(std::wstring* list, const char* id)
	{
		*list += (list->empty() ? L"" : L", ") + Wide(id);
	}

	bool HasROMs(const char* dir)
	{
		char pattern[MAX_PATH];
		_snprintf_s(pattern, sizeof(pattern), _TRUNCATE, "%s\\*.rom", dir);
		WIN32_FIND_DATA fd;
		HANDLE h = FindFirstFile(pattern, &fd);
		if (h == INVALID_HANDLE_VALUE)
			return false;
		FindClose(h);
		return true;
	}
}

WelcomeDialog::Result WelcomeDialog::Show(HINSTANCE hinst, HWND parent, const char* bios, const char* m88)
{
	biosdir = bios ? bios : "";
	m88dir = m88 ? m88 : "";
	INT_PTR r = DialogBoxParamW(hinst, MAKEINTRESOURCEW(IDD_WELCOME), parent, DLGPROC((void*) DlgProcGate), (LPARAM) this);
	if (fixed)
		DeleteObject(fixed);
	fixed = 0;
	return r == IDC_WEL_FIND ? find : closed;
}

void WelcomeDialog::Init(HWND h)
{
	hdlg = h;
	Lang::TranslateWindow(hdlg);
	auto set = [&](int id, const std::wstring& s) { SetDlgItemTextW(hdlg, id, s.c_str()); };

	set(IDC_WEL_INTRO, Lang::TW("M88-Custom needs the ROMs (BIOS) of a PC-8801. Unlike other M88 versions, it keeps them per machine preset, in folders under bios next to M88.exe:"));

	// the folders, in a fixed font so the notes line up
	LOGFONTW lf = {};
	HFONT dlgfont = (HFONT) SendMessage(hdlg, WM_GETFONT, 0, 0);
	GetObjectW(dlgfont, sizeof(lf), &lf);
	wcscpy_s(lf.lfFaceName, Lang::Japanese() ? L"MS Gothic" : L"Consolas");
	lf.lfPitchAndFamily = FIXED_PITCH | FF_MODERN;
	if (!Lang::Japanese())
		lf.lfCharSet = ANSI_CHARSET;		// (the dialog's Japanese charset draws \ as a yen sign)
	fixed = CreateFontIndirectW(&lf);
	SendDlgItemMessage(hdlg, IDC_WEL_TREE, WM_SETFONT, (WPARAM) fixed, 0);
	set(IDC_WEL_TREE,
		L"  bios\\         " + Lang::TW("shared: every preset falls back to it") + L"\r\n" +
		L"  bios\\FH\\      " + Lang::TW("the FH's own ROMs") + L"\r\n" +
		L"  bios\\MA\\ ...  " + Lang::TW("a folder for each of the 14 presets"));

	// what's there now, preset by preset
	std::wstring ready, partial, none;
	bool anymodel = false;
	for (int i = 0; i < Machine::Count(); i++)
	{
		const Machine::Model& m = Machine::Get(i);
		Machine::ROMStatus st;
		Machine::GetROMStatus(m.id, &m, &st);
		if (st.source[0])
			anymodel = true;
		if (!st.canstart)
			Append(&none, m.id);
		else if (st.ownbasic && !st.missing[0])
			Append(&ready, m.id);
		else
			Append(&partial, m.id);
	}
	// ROMs only in the shared folder (or next to M88.exe), as other M88 versions keep them: every preset
	// borrows that one set
	oldlayout = !anymodel && HasROMs(biosdir.c_str()) && (!ready.empty() || !partial.empty());
	std::wstring status;
	if (ready.empty() && partial.empty())
		status = Lang::TW("No ROMs found yet. M88-Custom starts with the power off until they're in place.");
	else
	{
		if (!ready.empty())
			status += Lang::TF(L"Ready: %1", ready) + L"\r\n";
		// (an old layout: the presets that borrow the set are all the others, as the note below says)
		if (!partial.empty() && !oldlayout)
			status += Lang::TF(L"Start, but another model's BASIC or ROMs missing: %1", partial) + L"\r\n";
		if (!none.empty() && !oldlayout)
			status += Lang::TF(L"No ROMs: %1", none) + L"\r\n";
	}
	if (oldlayout)
	{
		Machine::ROMStatus st;
		Machine::GetROMStatus("", 0, &st);
		std::wstring whose = st.basicof[0] && st.basicof[0] != '?' ? Wide(st.basicof) : Lang::TW("one model");
		// next to M88.exe (no bios folder with ROMs: ChooseBiosDir reads them there), as other M88
		// versions keep them; or loose in bios itself
		std::string a = biosdir, b = m88dir;
		while (!a.empty() && a.back() == '\\')
			a.pop_back();
		while (!b.empty() && b.back() == '\\')
			b.pop_back();
		bool besideexe = !_stricmp(a.c_str(), b.c_str());
		status += Lang::TF(besideexe
			? L"Your ROMs are next to M88.exe (%1), where other M88 versions keep them, so every preset runs the BASIC of %2. Find my BIOS files sorts them into a folder for each preset."
			: L"Your ROMs are all in the shared bios folder (%1), so every preset runs the BASIC of %2. Find my BIOS files sorts them into the presets' folders.",
			Wide(biosdir.c_str()), whose);
	}
	while (!status.empty() && (status.back() == L'\n' || status.back() == L'\r'))
		status.pop_back();
	set(IDC_WEL_STATUS, status);

	set(IDC_WEL_FINDTEXT, Lang::TW("Looks through your folders, zip and 7z files, knows the ROMs by their contents, and copies each into the right preset's folder. Nothing is moved."));
	set(IDC_WEL_OPENTEXT, Lang::TW("To put them in by hand: a model's own ROMs in its folder, a set for every model in bios itself."));
	set(IDC_WEL_OPTIONAL, Lang::TW("Optional, in folders next to M88.exe: the Sound Board II rhythm samples (2608_*.wav) in SBIIwav, the drive sounds (headup.wav, headdown.wav, seek.wav) in fddsound."));
	set(IDC_WEL_NOTE, Lang::TW("M88-Custom is a custom version of M88: don't share its folder, M88.ini or snapshots with other M88 versions (M88, M88 kai, M88gn...), and keep backups of your disk images and saves. Extra -> Welcome shows this again."));
	Fit();
	SetFocus(GetDlgItem(hdlg, IDC_WEL_FIND));
}

// Each text gets the height its wording needs (the translations differ in length, and the user words
// them), the rows below move down, and the window takes the height of the whole, centred on M88's
void WelcomeDialog::Fit()
{
	RECT u = { 6, 10, 0, 0 };				// the gaps, in dialog units
	MapDialogRect(hdlg, &u);
	int gap = u.left, margin = u.top;
	auto item = [&](int id) { return GetDlgItem(hdlg, id); };
	auto rectof = [&](int id) {
		RECT r;
		GetWindowRect(item(id), &r);
		MapWindowPoints(0, hdlg, (POINT*) &r, 2);
		return r;
	};
	auto textheight = [&](int id, int w) {
		HWND c = item(id);
		int n = GetWindowTextLengthW(c);
		std::wstring s(n + 1, 0);
		GetWindowTextW(c, &s[0], n + 1);
		s.resize(n);
		HDC dc = GetDC(c);
		HGDIOBJ old = SelectObject(dc, (HFONT) SendMessage(c, WM_GETFONT, 0, 0));
		RECT r = { 0, 0, w, 0 };
		DrawTextW(dc, s.empty() ? L" " : s.c_str(), -1, &r, DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX | DT_CALCRECT);
		SelectObject(dc, old);
		ReleaseDC(c, dc);
		return int(r.bottom);
	};
	// a text at y, its width kept; returns its height
	auto place = [&](int id, int y) {
		RECT r = rectof(id);
		int w = r.right - r.left, h = textheight(id, w);
		SetWindowPos(item(id), 0, r.left, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
		return h;
	};
	auto moveto = [&](int id, int y) {
		RECT r = rectof(id);
		SetWindowPos(item(id), 0, r.left, y, 0, 0, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE);
		return int(r.bottom - r.top);
	};

	int y = rectof(IDC_WEL_INTRO).top;
	y += place(IDC_WEL_INTRO, y) + gap / 2;
	y += place(IDC_WEL_TREE, y) + gap;
	y += place(IDC_WEL_STATUS, y) + gap * 3 / 2;
	// a button with its text beside it
	const int rows[2][2] = { { IDC_WEL_FIND, IDC_WEL_FINDTEXT }, { IDC_WEL_OPEN, IDC_WEL_OPENTEXT } };
	for (auto& row : rows)
	{
		int bh = moveto(row[0], y);
		int th = place(row[1], y);
		y += Hi(bh, th) + gap;
	}
	y += place(IDC_WEL_OPTIONAL, y) + gap;
	y += moveto(IDC_WEL_SEP, y) + gap;
	y += place(IDC_WEL_NOTE, y) + gap * 3 / 2;
	y += moveto(IDOK, y) + margin * 2 / 3;

	// the window around that client height, centred on its owner and kept on its screen
	RECT wr, cr;
	GetWindowRect(hdlg, &wr);
	GetClientRect(hdlg, &cr);
	int w = wr.right - wr.left, h = (wr.bottom - wr.top) - cr.bottom + y;
	RECT owner = wr;
	if (HWND o = GetWindow(hdlg, GW_OWNER))
		GetWindowRect(o, &owner);
	MONITORINFO mi = { sizeof(mi) };
	GetMonitorInfo(MonitorFromRect(&owner, MONITOR_DEFAULTTONEAREST), &mi);
	int x = (owner.left + owner.right - w) / 2, top = (owner.top + owner.bottom - h) / 2;
	x = Hi(int(mi.rcWork.left), Lo(x, int(mi.rcWork.right) - w));
	top = Hi(int(mi.rcWork.top), Lo(top, int(mi.rcWork.bottom) - h));
	SetWindowPos(hdlg, 0, x, top, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}

INT_PTR WelcomeDialog::DlgProc(HWND h, UINT msg, WPARAM wp, LPARAM)
{
	switch (msg)
	{
	case WM_INITDIALOG:
		Init(h);
		return false;

	case WM_COMMAND:
		switch (LOWORD(wp))
		{
		case IDC_WEL_FIND:
			scan.clear();
			if (oldlayout)
				scan.push_back(Wide(biosdir.c_str()));
			EndDialog(h, IDC_WEL_FIND);
			return true;
		case IDC_WEL_OPEN:
			ShellExecute(h, "explore", biosdir.c_str(), 0, 0, SW_SHOWNORMAL);
			return true;
		case IDOK:
		case IDCANCEL:
			EndDialog(h, IDOK);
			return true;
		}
		return false;
	}
	return false;
}

INT_PTR CALLBACK WelcomeDialog::DlgProcGate(HWND hwnd, UINT m, WPARAM w, LPARAM l)
{
	WelcomeDialog* dlg;
	if (m == WM_INITDIALOG)
	{
		dlg = reinterpret_cast<WelcomeDialog*>(l);
		SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR) dlg);
	}
	else
		dlg = (WelcomeDialog*) GetWindowLongPtr(hwnd, GWLP_USERDATA);
	return dlg ? dlg->DlgProc(hwnd, m, w, l) : FALSE;
}
