// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	The welcome window, on the first start with an M88.ini: how M88-Custom keeps the ROMs (a folder
//	per machine preset, the shared bios folder as the fallback), what it finds now, and the way to
//	put them in place (Find BIOS Files); and that its files aren't meant for other M88 versions
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------

#pragma once

#include <string>
#include <vector>

class WelcomeDialog
{
public:
	enum Result { closed, find };

	// biosdir: the shared ROM folder; m88dir: M88.exe's folder (with the trailing \)
	Result Show(HINSTANCE hinst, HWND parent, const char* biosdir, const char* m88dir);

	// with find: the folders Find BIOS Files starts reading (the shared folder, when the ROMs are laid
	// out the way other M88 versions keep them)
	std::vector<std::wstring> scan;

private:
	INT_PTR DlgProc(HWND, UINT, WPARAM, LPARAM);
	static INT_PTR CALLBACK DlgProcGate(HWND, UINT, WPARAM, LPARAM);
	void Init(HWND hdlg);
	void Fit();		// the texts' heights to their wording, the window to them

	HWND hdlg = 0;
	HFONT fixed = 0;
	std::string biosdir, m88dir;
	bool oldlayout = false;
};
