// ---------------------------------------------------------------------------
//	M88-Custom - PC-8801 emulator
//	UI language: English or Japanese, switched live
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------

#include "headers.h"
#include "lang.h"
#include "resource.h"
#include <commctrl.h>
#pragma push_macro("min")		// headers.h maps min/max to old names that <list> lacks
#pragma push_macro("max")
#undef min
#undef max
#include <unordered_map>
#include <unordered_set>
#pragma pop_macro("max")
#pragma pop_macro("min")
#include <vector>

namespace Lang
{
	namespace
	{
		struct Entry
		{
			std::wstring ja;			// the Japanese
			std::string jaa;			// in the ANSI code page, or empty when it can't hold it
			std::wstring en;			// the English
			std::string ena;			// the English in the ANSI code page (for T() in English)
		};

		// Keys: the English in UTF-8 (en2ja), the Japanese (ja2en). Elements of unordered_map don't move when
		// it grows, so pointers into them stay valid
		std::unordered_map<std::string, Entry> en2ja;
		std::unordered_map<std::wstring, Entry*> ja2en;		// also "context|Japanese" for a "context|English" entry
		int mode = automatic;
		bool isja = false;				// the language in effect
		HHOOK hook = 0;
		struct Window { HWND hwnd; const wchar_t* context; };
		std::vector<Window> windows;				// translated by TranslateWindow (again on Set)
		std::unordered_set<HWND> listeners;

		std::wstring Widen(const char* s, UINT cp, int len = -1)
		{
			int n = MultiByteToWideChar(cp, 0, s, len, 0, 0);
			std::wstring w(n > 0 ? n : 0, L'\0');
			if (n > 0)
				MultiByteToWideChar(cp, 0, s, len, &w[0], n);
			if (len < 0 && !w.empty())
				w.resize(w.size() - 1);				// the terminating null
			return w;
		}

		// In the code page cp, or empty when it can't hold every character
		std::string Narrow(const std::wstring& w, UINT cp)
		{
			if (w.empty())
				return std::string();
			BOOL lost = FALSE;
			BOOL* plost = (cp == CP_UTF8) ? 0 : &lost;
			int n = WideCharToMultiByte(cp, 0, w.c_str(), int(w.size()), 0, 0, 0, plost);
			std::string s(n > 0 ? n : 0, '\0');
			if (n > 0)
				WideCharToMultiByte(cp, 0, w.c_str(), int(w.size()), &s[0], n, 0, plost);
			return lost ? std::string() : s;
		}

		bool Ascii(const char* s)
		{
			for (; *s; s++)
				if (*s & 0x80)
					return false;
			return true;
		}

		std::wstring Unescape(const std::wstring& s)
		{
			std::wstring r;
			for (size_t i = 0; i < s.size(); i++)
			{
				if (s[i] == L'\\' && i + 1 < s.size())
				{
					wchar_t c = s[++i];
					r += c == L't' ? L'\t' : c == L'n' ? L'\n' : c == L'r' ? L'\r' : c;
				}
				else
					r += s[i];
			}
			return r;
		}

		std::wstring Trim(const std::wstring& s)
		{
			size_t a = s.find_first_not_of(L" \t"), b = s.find_last_not_of(L" \t");
			return a == std::wstring::npos ? std::wstring() : s.substr(a, b - a + 1);
		}

		// "context|" at the start of an entry's English, or nothing: a short name before the bar ("ROM cell", "button")
		std::wstring Context(const std::wstring& en)
		{
			size_t bar = en.find(L'|');
			if (bar == std::wstring::npos || !bar || bar > 24 || en.find_first_of(L".:;,!?()") < bar)
				return std::wstring();
			return en.substr(0, bar + 1);
		}

		// "English = 日本語" lines; # starts a comment line. \t \n \r are escapes. A later line for the same English replaces the earlier
		void Parse(const char* text, size_t size)
		{
			if (size >= 3 && (BYTE) text[0] == 0xEF && (BYTE) text[1] == 0xBB && (BYTE) text[2] == 0xBF)
				text += 3, size -= 3;
			std::wstring all = Widen(text, CP_UTF8, int(size));
			size_t pos = 0;
			while (pos < all.size())
			{
				size_t end = all.find(L'\n', pos);
				if (end == std::wstring::npos)
					end = all.size();
				std::wstring line = all.substr(pos, end - pos);
				pos = end + 1;
				if (!line.empty() && line.back() == L'\r')
					line.pop_back();
				std::wstring t = Trim(line);
				if (t.empty() || t[0] == L'#')
					continue;
				size_t eq = line.rfind(L" = ");		// the last: English may hold " = ", the Japanese must not
				if (eq == std::wstring::npos)
					continue;
				std::wstring en = Unescape(Trim(line.substr(0, eq)));
				std::wstring ja = Unescape(Trim(line.substr(eq + 3)));
				if (en.empty() || ja.empty())
					continue;
				std::wstring ctx = Context(en);
				Entry& e = en2ja[Narrow(en, CP_UTF8)];
				if (!e.ja.empty())
				{
					auto old = ja2en.find(e.ja);
					if (old != ja2en.end() && old->second == &e)
						ja2en.erase(old);
					ja2en.erase(ctx + e.ja);
				}
				e.en = en, e.ja = ja;
				e.ena = Narrow(en, CP_ACP);
				e.jaa = Narrow(ja, CP_ACP);
				// an entry for one place only answers for the bare Japanese when no other does
				if (!ctx.empty())
					ja2en[ctx + ja] = &e;
				auto bare = ja2en.find(ja);
				if (ctx.empty() || bare == ja2en.end())
					ja2en[ja] = &e;
			}
		}

		void Load()
		{
			HINSTANCE hinst = GetModuleHandle(0);
			HRSRC r = FindResource(hinst, MAKEINTRESOURCE(IDR_LANG_JA), RT_RCDATA);
			if (r)
			{
				HGLOBAL g = LoadResource(hinst, r);
				if (g)
					Parse((const char*) LockResource(g), SizeofResource(hinst, r));
			}
			// lang\ja.txt next to M88.exe adds to the built-in table
			wchar_t path[MAX_PATH + 32];
			DWORD n = GetModuleFileNameW(0, path, MAX_PATH);
			if (!n || n >= MAX_PATH)
				return;
			wchar_t* slash = wcsrchr(path, L'\\');
			if (!slash)
				return;
			wcscpy(slash + 1, L"lang\\ja.txt");
			HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
			if (f == INVALID_HANDLE_VALUE)
				return;
			DWORD size = GetFileSize(f, 0), got = 0;
			if (size != INVALID_FILE_SIZE && size < 16 * 1024 * 1024)
			{
				std::vector<char> buf(size + 1);
				if (ReadFile(f, &buf[0], size, &got, 0) && got == size)
					Parse(&buf[0], size);
			}
			CloseHandle(f);
		}

		const Entry* FindEnglish(const std::wstring& en)
		{
			auto i = en2ja.find(Narrow(en, CP_UTF8));
			return i == en2ja.end() ? 0 : &i->second;
		}

		const Entry* FindJapanese(const std::wstring& ja)
		{
			auto i = ja2en.find(ja);
			return i == ja2en.end() ? 0 : i->second;
		}

		// An entry's English as shown: a "context|English" entry (TC) without its context. Back from
		// Japanese, a text can land on one of those, e.g. "OK" on "ROM cell|OK = OK"
		std::wstring English(const Entry& e)
		{
			return e.en.substr(Context(e.en).size());
		}

		// A label in the current language. The part from a tab on (a shortcut) is kept
		std::wstring Label(const std::wstring& text, const wchar_t* context = 0)
		{
			if (text.empty())
				return text;
			if (context)
			{
				std::wstring t = std::wstring(context) + L"|" + text;
				const Entry* c = isja ? FindEnglish(t) : FindJapanese(t);
				if (c)
					return isja ? c->ja : English(*c);
			}
			size_t tab = text.find(L'\t');
			std::wstring label = text.substr(0, tab), tail = tab == std::wstring::npos ? std::wstring() : text.substr(tab);
			const Entry* e = isja ? FindEnglish(label) : FindJapanese(label);
			if (!e)
			{
				// the whole text, tab and all, may have its own entry
				e = isja ? FindEnglish(text) : FindJapanese(text);
				if (!e)
				{
					// "Drive &1 - <file>": a label with a name after " - " (a drive's item with the image in it).
					// The part before it is translated, the name kept
					size_t dash = label.find(L" - ");
					if (dash == std::wstring::npos || !dash)
						return text;
					std::wstring head = label.substr(0, dash);
					const Entry* h = isja ? FindEnglish(head) : FindJapanese(head);
					if (!h)
						return text;
					return (isja ? h->ja : English(*h)) + label.substr(dash) + tail;
				}
				return isja ? e->ja : English(*e);
			}
			return (isja ? e->ja : English(*e)) + tail;
		}

		LRESULT CALLBACK CallWndProc(int code, WPARAM wp, LPARAM lp)
		{
			if (code == HC_ACTION)
			{
				// after the window's own handler, which may rewrite item texts (recent files, disk names)
			const CWPRETSTRUCT* m = (const CWPRETSTRUCT*) lp;
				if (m->message == WM_INITMENUPOPUP)
					TranslateMenu((HMENU) m->wParam, false);
			}
			return CallNextHookEx(hook, code, wp, lp);
		}

		void SetText(HWND hwnd, const wchar_t* context)
		{
			int len = GetWindowTextLengthW(hwnd);
			if (len <= 0 || len > 4096)
				return;
			std::wstring text(len + 1, L'\0');
			text.resize(GetWindowTextW(hwnd, &text[0], len + 1));
			std::wstring t = Label(text, context);
			if (t != text)
				SetWindowTextW(hwnd, t.c_str());
		}

		void TranslateTabs(HWND tab, const wchar_t* context)
		{
			int n = TabCtrl_GetItemCount(tab);
			for (int i = 0; i < n; i++)
			{
				wchar_t buf[256] = L"";
				TCITEMW item = {};
				item.mask = TCIF_TEXT;
				item.pszText = buf;
				item.cchTextMax = 255;
				if (!SendMessageW(tab, TCM_GETITEMW, i, (LPARAM) &item))
					continue;
				std::wstring t = Label(buf, context);
				if (t != buf)
				{
					item.pszText = &t[0];
					SendMessageW(tab, TCM_SETITEMW, i, (LPARAM) &item);
				}
			}
		}

		BOOL CALLBACK ChildProc(HWND child, LPARAM lp)
		{
			const wchar_t* context = (const wchar_t*) lp;
			char cls[32] = "";
			GetClassNameA(child, cls, sizeof(cls));
			if (!_stricmp(cls, "Button") || !_stricmp(cls, "Static"))
				SetText(child, context);
			else if (!_stricmp(cls, WC_TABCONTROLA))
				TranslateTabs(child, context);
			return TRUE;
		}

		void Retranslate()
		{
			std::vector<Window> live;
			for (const Window& w : windows)
				if (IsWindow(w.hwnd))
					live.push_back(w);
			windows.swap(live);
			for (const Window& w : std::vector<Window>(windows))
			{
				SetText(w.hwnd, w.context);
				EnumChildWindows(w.hwnd, ChildProc, (LPARAM) w.context);
			}
			for (HWND w : std::unordered_set<HWND>(listeners))
				if (IsWindow(w))
					SendMessage(w, WM_M88_LANGCHANGED, isja, 0);
				else
					listeners.erase(w);
		}

		bool Effective(int m)
		{
			if (m == japanese)
				return true;
			if (m == english)
				return false;
			return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_JAPANESE;
		}
	}

	void Init(int m)
	{
		Load();
		mode = (m == english || m == japanese) ? m : automatic;
		isja = Effective(mode);
		if (!hook)
			hook = SetWindowsHookEx(WH_CALLWNDPROCRET, CallWndProc, 0, GetCurrentThreadId());
		Retranslate();		// windows made before Init (the main window) were translated with no table
	}

	void Set(int m)
	{
		mode = (m == english || m == japanese) ? m : automatic;
		bool j = Effective(mode);
		if (j == isja)
			return;
		isja = j;
		Retranslate();
	}

	int GetMode() { return mode; }
	bool Japanese() { return isja; }

	const char* T(const char* text)
	{
		if (!text || !*text)
			return text;
		if (isja)
		{
			const Entry* e = Ascii(text) ? [&]() -> const Entry* { auto i = en2ja.find(text); return i == en2ja.end() ? 0 : &i->second; }()
										: FindEnglish(Widen(text, CP_ACP));
			return e && !e->jaa.empty() ? e->jaa.c_str() : text;
		}
		if (Ascii(text))
			return text;
		const Entry* e = FindJapanese(Widen(text, CP_ACP));
		return e && !e->ena.empty() ? e->ena.c_str() : text;
	}

	std::wstring TW(const char* text)
	{
		if (!text || !*text)
			return std::wstring();
		return Label(Widen(text, CP_ACP));
	}

	std::wstring TW(const wchar_t* text)
	{
		return text ? Label(text) : std::wstring();
	}

	std::wstring TC(const wchar_t* context, const wchar_t* text)
	{
		if (isja && context && text)
		{
			const Entry* e = FindEnglish(std::wstring(context) + L"|" + text);
			if (e)
				return e->ja;
		}
		return TW(text);
	}

	std::wstring TF(const wchar_t* text, const std::wstring& a1, const std::wstring& a2, const std::wstring& a3)
	{
		std::wstring t = TW(text), r;
		const std::wstring* args[3] = { &a1, &a2, &a3 };
		for (size_t i = 0; i < t.size(); i++)
		{
			if (t[i] == L'%' && i + 1 < t.size() && t[i + 1] >= L'1' && t[i + 1] <= L'3')
				r += *args[t[++i] - L'1'];
			else
				r += t[i];
		}
		return r;
	}

	void TranslateMenu(HMENU menu, bool deep)
	{
		if (!menu || en2ja.empty())
			return;
		int n = GetMenuItemCount(menu);
		for (int i = 0; i < n; i++)
		{
			wchar_t text[512] = L"";
			MENUITEMINFOW mii = {};
			mii.cbSize = sizeof(mii);
			mii.fMask = MIIM_FTYPE | MIIM_STRING | MIIM_SUBMENU;
			mii.dwTypeData = text;
			mii.cch = 511;
			if (!GetMenuItemInfoW(menu, i, TRUE, &mii))
				continue;
			if (!(mii.fType & MFT_SEPARATOR) && text[0])
			{
				std::wstring t = Label(text);
				if (t != text)
				{
					MENUITEMINFOW set = {};
					set.cbSize = sizeof(set);
					set.fMask = MIIM_STRING;
					set.dwTypeData = &t[0];
					SetMenuItemInfoW(menu, i, TRUE, &set);
				}
			}
			if (deep && mii.hSubMenu)
				TranslateMenu(mii.hSubMenu, true);
		}
	}

	void TranslateWindow(HWND hwnd, const wchar_t* context)
	{
		if (!hwnd)
			return;
		bool known = false;
		for (Window& w : windows)
			if (w.hwnd == hwnd)
				known = true, w.context = context;		// (a handle may have been used again)
		if (!known)
			windows.push_back(Window{ hwnd, context });
		SetText(hwnd, context);
		EnumChildWindows(hwnd, ChildProc, (LPARAM) context);
	}

	void Listen(HWND hwnd) { listeners.insert(hwnd); }
	void Unlisten(HWND hwnd) { listeners.erase(hwnd); }

	int MessageBox(HWND hwnd, const char* text, const char* caption, UINT type)
	{
		std::wstring t = TW(text), c = TW(caption);
		WORD lang = isja ? MAKELANGID(LANG_JAPANESE, SUBLANG_DEFAULT) : MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US);
		int r = MessageBoxExW(hwnd, t.c_str(), c.c_str(), type, lang);
		if (!r)		// that language's button texts aren't installed
			r = MessageBoxW(hwnd, t.c_str(), c.c_str(), type);
		return r;
	}

	int MessageBox(HWND hwnd, const std::wstring& text, const wchar_t* caption, UINT type)
	{
		std::wstring c = TW(caption);
		WORD lang = isja ? MAKELANGID(LANG_JAPANESE, SUBLANG_DEFAULT) : MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US);
		int r = MessageBoxExW(hwnd, text.c_str(), c.c_str(), type, lang);
		if (!r)
			r = MessageBoxW(hwnd, text.c_str(), c.c_str(), type);
		return r;
	}
}