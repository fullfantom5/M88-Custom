// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	UI language: English or Japanese, switched live
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------
//
//	The translations are "English = 日本語" lines in lang\ja.txt (UTF-8). The copy built into M88.exe is
//	used, and a lang\ja.txt next to M88.exe adds to it or overrides it, so the wording can be changed
//	without a rebuild. Text with no entry stays as it is.
//
//	Lookups go both ways: in Japanese, English text that has an entry becomes Japanese; in English,
//	Japanese text that has an entry becomes English. So the resources can keep either language (M88's
//	own dialogs are Japanese, ours English), and switching back and forth works on text already shown.
//
//	Where it's used: menus (every popup as it opens, through a message hook), the windows and dialogs
//	that call TranslateWindow, and code that wraps its strings in T() / TW(). The developer panes call
//	none of these, so they stay English.

#pragma once

#include <windows.h>
#include <string>

namespace Lang
{
	enum Mode { automatic = 0, english = 1, japanese = 2 };

	void Init(int mode);				// at startup: loads the table, sets the mode, installs the menu hook
	void Set(int mode);					// live: retranslates the menu bar and every registered window
	int GetMode();						// the setting (automatic / english / japanese)
	bool Japanese();					// the language in effect

	// The text for the current language. T is in the ANSI code page for the -A functions: when that code
	// page can't hold the Japanese (a Windows without Japanese as its code page), the English comes back.
	// TW is for the -W functions and always gives the Japanese. Both return the input when there's no entry.
	// T's pointer stays valid for the program's life (the table is loaded once).
	const char* T(const char* text);
	std::wstring TW(const char* text);
	std::wstring TW(const wchar_t* text);	// either language in, the current one out

	// The same text where space is short or the meaning differs: the table's "context|English" line if it has one,
	// else as TW. E.g. TC(L"button", L"No disk") for a narrow button
	std::wstring TC(const wchar_t* context, const wchar_t* text);

	// A sentence with parts filled in: the table has the template, with %1, %2, %3 where the parts go
	std::wstring TF(const wchar_t* text, const std::wstring& a1, const std::wstring& a2 = std::wstring(),
					const std::wstring& a3 = std::wstring());

	// Whole UI objects. TranslateMenu changes each item's label (the part before a tab; the shortcut after it is
	// kept); deep also does the submenus. TranslateWindow does a window's title and every child's text, and
	// remembers the window so Set() translates it again
	void TranslateMenu(HMENU menu, bool deep);
	// context (a literal): its "context|English" lines come first, both ways, for a window whose short words (None,
	// Auto...) mean something else in other places. The Configure sheet is "settings"
	void TranslateWindow(HWND hwnd, const wchar_t* context = 0);

	// A window that draws its own text (a pane in Japanese) asks to be told: it gets WM_M88_LANGCHANGED
	void Listen(HWND hwnd);
	void Unlisten(HWND hwnd);

	// MessageBox with the text, caption and buttons in the current language
	int MessageBox(HWND hwnd, const char* text, const char* caption, UINT type);
	// the same for text the caller has already translated (TW/TF); the caption is translated here
	int MessageBox(HWND hwnd, const std::wstring& text, const wchar_t* caption, UINT type);
}

#define WM_M88_LANGCHANGED (WM_APP + 0x3A1)
