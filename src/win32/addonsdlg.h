// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Add-ons, the add-on modules (*.m88), next to M88.exe or in addons, with a switch
//	for each, what it is and whether M88 loaded it; and the extension ROMs, which belong to add-ons
// ---------------------------------------------------------------------------

#pragma once

#include "types.h"
#include "wincore.h"
#include "addons.h"

class AddonsDialog
{
public:
	AddonsDialog() : addons(0), filling(false) {}
	~AddonsDialog() {}

	// biosdir: the shared ROM folder; addons: what WinCore noted about the ones it loaded
	void Show(HINSTANCE hinst, HWND hwndparent, const char* biosdir, const vector<WinCore::AddonInfo>* addons);

private:
	struct Row { std::string file; bool hascheck; bool greyed; };		// greyed: its switch can't be turned on now

	INT_PTR DlgProc(HWND, UINT, WPARAM, LPARAM);
	static INT_PTR CALLBACK DlgProcGate(HWND, UINT, WPARAM, LPARAM);
	void Fill(HWND hdlg);
	LRESULT CustomDraw(NMLVCUSTOMDRAW* cd);
	std::wstring State(const Addons::Item& item);
	// the DLLs the add-on imports that Windows can't find, as "MSVCR71.dll, X.dll"; returns how many
	static int MissingDlls(const char* path, char* out, int len);

	std::string bios;					// with the trailing backslash
	const vector<WinCore::AddonInfo>* addons;
	std::vector<Row> rows;
	bool filling;
};
