// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Add-ons (see addonsdlg.h)
// ---------------------------------------------------------------------------
//	WinCore::ConnectExternalDevices loads the modules that are on (Addons::Running) and keeps a note of each
//	(WinCore::AddonInfo). For one that didn't load, the reason comes from the Windows error of loading it: for
//	a missing DLL, the add-on's import table is read to name the DLLs Windows can't find.
//	Under the list, DEP when an add-on needs it off (WinMain leaves it off then).

#include "headers.h"
#include "resource.h"
#include "addonsdlg.h"
#include "addonload.h"
#include "lang.h"			// m88-custom
#include <commctrl.h>
#include <shellapi.h>
#include <uxtheme.h>
#include <vssym32.h>
#pragma comment(lib, "uxtheme.lib")

void AddonsDialog::Show(HINSTANCE hinst, HWND hwndparent, const char* biosdir, const vector<WinCore::AddonInfo>* a)
{
	bios = biosdir ? biosdir : "";
	if (!bios.empty() && bios.back() != '\\')
		bios += '\\';
	addons = a;
	DialogBoxParam(hinst, MAKEINTRESOURCE(IDD_ADDONS), hwndparent, DLGPROC((void*) DlgProcGate), (LPARAM) this);
}

// The import table of a 32-bit DLL: each imported DLL that SearchPath (the order Windows looks for
// DLLs in, M88.exe's folder first) doesn't find. API sets (api-ms-*, ext-ms-*) aren't files and are skipped
int AddonsDialog::MissingDlls(const char* path, char* out, int len)
{
	out[0] = 0;
	HANDLE f = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
	if (f == INVALID_HANDLE_VALUE)
		return 0;
	DWORD size = GetFileSize(f, 0);
	if (size == INVALID_FILE_SIZE || size < sizeof(IMAGE_DOS_HEADER) || size > 64 * 1024 * 1024)
	{
		CloseHandle(f);
		return 0;
	}
	vector<uint8> b(size);
	DWORD got = 0;
	bool ok = ReadFile(f, &b[0], size, &got, 0) && got == size;
	CloseHandle(f);
	if (!ok)
		return 0;

	const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*) &b[0];
	if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0
		|| uint(dos->e_lfanew) + sizeof(IMAGE_NT_HEADERS32) > size)
		return 0;
	const IMAGE_NT_HEADERS32* nt = (const IMAGE_NT_HEADERS32*) &b[dos->e_lfanew];
	if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC
		|| nt->OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_IMPORT)
		return 0;
	const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
	int nsec = nt->FileHeader.NumberOfSections;
	if ((const uint8*) (sec + nsec) > &b[0] + size)
		return 0;

	// a relative virtual address to a file offset, or -1
	struct { const IMAGE_SECTION_HEADER* sec; int n; uint size;
		int operator()(DWORD rva) const
		{
			for (int i = 0; i < n; i++)
			{
				DWORD span = sec[i].SizeOfRawData > sec[i].Misc.VirtualSize ? sec[i].SizeOfRawData : sec[i].Misc.VirtualSize;
				if (rva >= sec[i].VirtualAddress && rva < sec[i].VirtualAddress + span)
				{
					DWORD off = rva - sec[i].VirtualAddress + sec[i].PointerToRawData;
					return off < size ? int(off) : -1;
				}
			}
			return -1;
		}
	} offset = { sec, nsec, size };

	int imp = offset(nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
	if (imp < 0)
		return 0;
	int count = 0, n = 0;
	for (uint p = uint(imp); p + sizeof(IMAGE_IMPORT_DESCRIPTOR) <= size; p += sizeof(IMAGE_IMPORT_DESCRIPTOR))
	{
		const IMAGE_IMPORT_DESCRIPTOR* d = (const IMAGE_IMPORT_DESCRIPTOR*) &b[p];
		if (!d->Name)
			break;
		int no = offset(d->Name);
		if (no < 0)
			continue;
		char name[MAX_PATH];
		int k = 0;
		while (k < MAX_PATH - 1 && uint(no + k) < size && b[no + k])
			name[k] = b[no + k], k++;
		name[k] = 0;
		if (!k || !_strnicmp(name, "api-ms-", 7) || !_strnicmp(name, "ext-ms-", 7))
			continue;
		char found[MAX_PATH];
		if (SearchPath(0, name, 0, MAX_PATH, found, 0))
			continue;
		int need = lstrlen(name) + (count ? 2 : 0);
		if (n + need < len)
		{
			if (count)
				lstrcpy(out + n, ", "), n += 2;
			lstrcpy(out + n, name), n += lstrlen(name);
		}
		count++;
	}
	return count;
}

// ---------------------------------------------------------------------------
//	The list: a switch for each module, then the extension ROMs (E1.rom to E8.rom)

static std::wstring AWide(const std::string& s)
{
	int n = MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, 0, 0);
	std::wstring w(n > 0 ? n - 1 : 0, 0);
	if (n > 1)
		MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, &w[0], n);
	return w;
}

// what happened to a module at startup, and what its switch does at the next one
std::wstring AddonsDialog::State(const Addons::Item& item)
{
	const WinCore::AddonInfo* a = 0;
	for (size_t i = 0; addons && i < addons->size(); i++)
		if (!_stricmp((*addons)[i].name, item.file.c_str()))
			a = &(*addons)[i];
	if (!a)
	{
		if (!item.instead.empty())
			return Lang::TF(L"Off: %1 is on", AWide(item.instead));
		return Lang::TW(item.on ? L"On from the next start" : L"Off");
	}
	std::wstring s;
	if (a->loaded)
		s = a->standins[0] ? Lang::TF(L"Loaded (%1)", AWide(a->standins)) : Lang::TW(L"Loaded");
	else if (a->error == ERROR_MOD_NOT_FOUND)		// a DLL it needs isn't there
	{
		char missing[384];
		if (MissingDlls(a->path, missing, sizeof(missing)))
			s = Lang::TF(L"Not loaded: %1 missing", AWide(missing));
		else
			s = Lang::TW(L"Not loaded: a DLL it needs is missing");
	}
	else if (a->error == ERROR_BAD_EXE_FORMAT)
		s = Lang::TW(L"Not loaded: not a 32-bit DLL");
	else if (a->error == 0)							// Windows loaded it, but it isn't an M88 add-on or didn't start
		s = Lang::TW(L"Not loaded: not an M88 add-on");
	else
		s = Lang::TF(L"Not loaded (Windows error %1)", std::to_wstring(a->error));
	if (!item.on)
		s += L" / " + Lang::TW(L"off from the next start");
	return s;
}

void AddonsDialog::Fill(HWND hdlg)
{
	HWND list = GetDlgItem(hdlg, IDC_ADDONS_LIST);
	filling = true;
	ListView_DeleteAllItems(list);
	rows.clear();
	auto add = [&](const std::string& file, bool on, bool hascheck, const std::wstring& about, const std::wstring& where, const std::wstring& state, bool greyed = false)
	{
		int n = int(rows.size());
		rows.push_back(Row{ file, hascheck, greyed });
		std::wstring cols[4] = { AWide(file), about, where, state };
		for (int c = 0; c < 4; c++)
		{
			LVITEMW it = {};
			it.mask = LVIF_TEXT;
			it.iItem = n, it.iSubItem = c;
			it.pszText = (LPWSTR) cols[c].c_str();
			SendMessageW(list, c ? LVM_SETITEMTEXTW : LVM_INSERTITEMW, c ? n : 0, (LPARAM) &it);
		}
		ListView_SetItemState(list, n, hascheck ? INDEXTOSTATEIMAGEMASK(on ? 2 : 1) : 0, LVIS_STATEIMAGEMASK);
	};

	std::vector<Addons::Item> items = Addons::List();
	for (auto& i : items)
		add(i.file, i.on, true, Lang::TW(Addons::About(i.file)), i.beside ? Lang::TW(L"next to M88.exe") : L"addons", State(i), !i.instead.empty());
	for (int n = 1; n <= 8; n++)
	{
		Addons::ERom r = Addons::FindERom(n, bios);
		if (r.path.empty())
			continue;
		std::string name = std::string("E") + char('0' + n) + ".rom";
		bool used = Addons::ERomUsed(n);
		std::wstring where = r.inaddons ? L"addons" : L"bios";
		if (r.diskdrv)
		{
			bool next = Addons::HasDiskDrv(items);
			add(name, false, false, Lang::TW(n == 8 ? L"DISKDRV's ROM for PC-8001mkII mode" : L"DISKDRV's ROM for N88-BASIC"), where,
				Lang::TW(used ? L"In use, with Diskdrv.m88" : next ? L"On from the next start" : L"Off: goes with Diskdrv.m88"));
		}
		else
		{
			bool on = Addons::IsOn(name, !r.inaddons);
			add(name, on, true, Lang::TW(L"Extension ROM"), where,
				Lang::TW(used ? (on ? L"In use" : L"In use / off from the next start") : on ? L"On from the next start" : L"Off"));
		}
	}
	filling = false;

	std::wstring sum = rows.empty()
		? Lang::TW(L"No add-ons yet. Put *.m88 files in the addons folder, then switch them on here.")
		: Lang::TW(L"A change takes effect the next time M88 starts.");
	// DEP, which some old add-ons need off (decided at startup, EnableDEP in main.cpp)
	char names[256];
	bool was = Addons::NeedDEPOff(Addons::Running(), names, sizeof(names)), need = Addons::NeedDEPOff(items, names, sizeof(names));
	if (was && !need)
		sum += L"\n" + Lang::TW(L"DEP off now; on from the next start.");
	else if (need)
		sum += L"\n" + Lang::TF(was ? L"DEP off, for %1." : L"DEP on now; off from the next start, for %1.", AWide(names));
	SetDlgItemTextW(hdlg, IDC_ADDONS_SUMMARY, sum.c_str());
}

// a row whose switch can't be turned on: grey text and a disabled box
LRESULT AddonsDialog::CustomDraw(NMLVCUSTOMDRAW* cd)
{
	if (cd->nmcd.dwDrawStage == CDDS_PREPAINT)
		return CDRF_NOTIFYITEMDRAW;
	int n = int(cd->nmcd.dwItemSpec);
	if (n < 0 || n >= int(rows.size()) || !rows[n].greyed)
		return CDRF_DODEFAULT;
	if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT)
	{
		cd->clrText = GetSysColor(COLOR_GRAYTEXT);
		return CDRF_NOTIFYPOSTPAINT;
	}
	if (cd->nmcd.dwDrawStage == CDDS_ITEMPOSTPAINT)
	{
		HWND list = cd->nmcd.hdr.hwndFrom;
		RECT all, label;
		ListView_GetItemRect(list, n, &all, LVIR_BOUNDS);
		ListView_GetItemRect(list, n, &label, LVIR_LABEL);
		all.right = label.left;
		FillRect(cd->nmcd.hdc, &all, GetSysColorBrush(COLOR_WINDOW));
		HTHEME theme = OpenThemeData(list, L"Button");
		SIZE s = { 13, 13 };
		if (theme)
			GetThemePartSize(theme, cd->nmcd.hdc, BP_CHECKBOX, CBS_UNCHECKEDDISABLED, 0, TS_DRAW, &s);
		RECT box;
		box.left = all.left + (all.right - all.left - s.cx) / 2, box.top = all.top + (all.bottom - all.top - s.cy) / 2;
		box.right = box.left + s.cx, box.bottom = box.top + s.cy;
		if (theme)
		{
			DrawThemeBackground(theme, cd->nmcd.hdc, BP_CHECKBOX, CBS_UNCHECKEDDISABLED, &box, 0);
			CloseThemeData(theme);
		}
		else
			DrawFrameControl(cd->nmcd.hdc, &box, DFC_BUTTON, DFCS_BUTTONCHECK | DFCS_INACTIVE);
	}
	return CDRF_DODEFAULT;
}

INT_PTR AddonsDialog::DlgProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_INITDIALOG:
	{
		Lang::TranslateWindow(hdlg);		// m88-custom
		SetDlgItemText(hdlg, IDC_ADDONS_DIR, Addons::Folder().c_str());
		HWND list = GetDlgItem(hdlg, IDC_ADDONS_LIST);
		ListView_SetExtendedListViewStyle(list, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
		static const struct { const wchar_t* head; int percent; } cols[] = { { L"Add-on", 17 }, { L"What it is", 40 }, { L"Folder", 15 }, { L"State", 28 } };
		RECT rc;
		GetClientRect(list, &rc);
		int width = rc.right - GetSystemMetrics(SM_CXVSCROLL);
		for (int c = 0; c < 4; c++)
		{
			std::wstring t = Lang::TW(cols[c].head);
			LVCOLUMNW lc = {};
			lc.mask = LVCF_TEXT | LVCF_WIDTH;
			lc.pszText = (LPWSTR) t.c_str();
			lc.cx = width * cols[c].percent / 100;
			SendMessageW(list, LVM_INSERTCOLUMNW, c, (LPARAM) &lc);
		}
		Fill(hdlg);
		SetFocus(list);
		return false;
	}
	case WM_NOTIFY:
	{
		NMHDR* nh = (NMHDR*) lp;
		if (nh->idFrom == IDC_ADDONS_LIST && nh->code == NM_CUSTOMDRAW)
		{
			SetWindowLongPtr(hdlg, DWLP_MSGRESULT, CustomDraw((NMLVCUSTOMDRAW*) lp));
			return true;
		}
		if (nh->idFrom == IDC_ADDONS_LIST && nh->code == LVN_ITEMCHANGING && !filling)
		{
			NMLISTVIEW* nv = (NMLISTVIEW*) lp;
			bool box = (nv->uChanged & LVIF_STATE) && ((nv->uOldState ^ nv->uNewState) & LVIS_STATEIMAGEMASK);
			if (box && nv->iItem >= 0 && nv->iItem < int(rows.size()) && rows[nv->iItem].greyed)
			{
				SetWindowLongPtr(hdlg, DWLP_MSGRESULT, TRUE);		// the box stays as it is
				return true;
			}
			return false;
		}
		if (nh->idFrom == IDC_ADDONS_LIST && nh->code == LVN_ITEMCHANGED && !filling)
		{
			NMLISTVIEW* nv = (NMLISTVIEW*) lp;
			UINT was = (nv->uOldState & LVIS_STATEIMAGEMASK) >> 12, is = (nv->uNewState & LVIS_STATEIMAGEMASK) >> 12;
			if ((nv->uChanged & LVIF_STATE) && was != is && is && nv->iItem >= 0 && nv->iItem < int(rows.size()))
			{
				if (rows[nv->iItem].hascheck)
					Addons::Set(rows[nv->iItem].file, is == 2);
				PostMessage(hdlg, WM_APP, nv->iItem, 0);		// (not while the list is in the middle of its change)
			}
		}
		return false;
	}
	case WM_APP:
	{
		HWND list = GetDlgItem(hdlg, IDC_ADDONS_LIST);
		Fill(hdlg);
		ListView_SetItemState(list, int(wp), LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
		ListView_EnsureVisible(list, int(wp), false);
		return true;
	}
	case WM_ACTIVATE:
		if (LOWORD(wp) != WA_INACTIVE && !filling && !rows.empty())
			Fill(hdlg);			// files put in the folder meanwhile
		return false;

	case WM_COMMAND:
		switch (LOWORD(wp))
		{
		case IDC_ADDONS_OPEN:
			ShellExecute(hdlg, "open", Addons::Folder().c_str(), 0, 0, SW_SHOWNORMAL);
			return true;
		case IDOK:
		case IDCANCEL:
			EndDialog(hdlg, true);
			return true;
		}
		return false;

	case WM_CLOSE:
		EndDialog(hdlg, false);
		return true;
	}
	return false;
}

INT_PTR CALLBACK AddonsDialog::DlgProcGate(HWND hwnd, UINT m, WPARAM w, LPARAM l)
{
	AddonsDialog* dlg;
	if (m == WM_INITDIALOG)
	{
		dlg = reinterpret_cast<AddonsDialog*>(l);
		SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR) dlg);
	}
	else
		dlg = (AddonsDialog*) GetWindowLongPtr(hwnd, GWLP_USERDATA);
	return dlg ? dlg->DlgProc(hwnd, m, w, l) : FALSE;
}
