// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> FAQ (see faqwin.h)
// ---------------------------------------------------------------------------
//	The text is lang\faq-en.txt or lang\faq-ja.txt (UTF-8), built into M88.exe; a copy in a lang folder next
//	to M88.exe is used instead. It's read each time the window opens, so wording can be tried at once.
//	The format is described at the top of the files.
//
//	Topics on the left, the topic's questions and answers on the right, its questions first as links. Text in
//	the search box shows the questions and answers, of every topic, that have all its words. The window
//	isn't modal: the steps of an answer can be followed with it open.
//
//	It has the colours of Shortcuts and Overview, with any theme: a dark background, a card behind each part,
//	and a colour for each topic.

#include "headers.h"
#include "resource.h"
#include "faqwin.h"
#include "lang.h"
#include "misc.h"
#include "dpi.h"
#include "uitheme.h"
#include <commctrl.h>
#include <richedit.h>
#include <windowsx.h>
#include <uxtheme.h>
#pragma comment(lib, "uxtheme.lib")
#include "gdipdraw.h"

namespace
{
	// Shortcuts' colours
	const COLORREF bgtop = RGB(0x15, 0x17, 0x2c), bgbottom = RGB(0x08, 0x09, 0x15);
	const COLORREF cardbg = RGB(0x12, 0x15, 0x2a), cardline = RGB(0x2a, 0x2e, 0x4c);
	const COLORREF texton = RGB(0xe8, 0xea, 0xf6), textmid = RGB(0xb4, 0xba, 0xd8);
	const COLORREF pill = RGB(0x24, 0x28, 0x42), white = RGB(0xff, 0xff, 0xff);
	const COLORREF accents[] =
	{
		RGB(0x7a, 0xa8, 0xff),		// periwinkle
		RGB(0x4f, 0xd6, 0xc0),		// teal
		RGB(0xf4, 0xb3, 0x6b),		// apricot
		RGB(0xd0, 0x9c, 0xff),		// orchid
		RGB(0xf2, 0xc4, 0x6d),		// sand
		RGB(0xf2, 0x77, 0x7a),		// coral
		RGB(0xa9, 0x9c, 0xff),		// lavender
		RGB(0x8f, 0xd6, 0x8a),		// sage
	};
	COLORREF Accent(int topic) { return accents[topic % (sizeof(accents) / sizeof(accents[0]))]; }	// (0: About this FAQ)
}

FaqWindow::FaqWindow() : hdlg(0), font(0), cardbrush(0), gdiplus(0), accent(accents[0]), topic(0), richedit(0)
{
	SetRectEmpty(&place);
	memset(cards, 0, sizeof(cards));
}

FaqWindow::~FaqWindow()
{
	if (font)
		DeleteObject(font);
	if (cardbrush)
		DeleteObject(cardbrush);
	if (gdiplus)
		Gdiplus::GdiplusShutdown(gdiplus);
}

void FaqWindow::Show(HINSTANCE hinst, HWND owner)
{
	if (hdlg)
	{
		if (IsIconic(hdlg))
			ShowWindow(hdlg, SW_RESTORE);
		SetForegroundWindow(hdlg);
		return;
	}
	if (!richedit)
		richedit = LoadLibrary("msftedit.dll");		// the RICHEDIT50W class (part of Windows)
	if (!richedit)
		return;
	if (!gdiplus)
	{
		Gdiplus::GdiplusStartupInput in;
		if (Gdiplus::GdiplusStartup(&gdiplus, &in, 0) != Gdiplus::Ok)
			gdiplus = 0;
	}
	if (!cardbrush)
		cardbrush = CreateSolidBrush(cardbg);
	HWND h = CreateDialogParamW(hinst, MAKEINTRESOURCEW(IDD_FAQ), owner, DLGPROC((void*) DlgProcGate), (LPARAM) this);
	if (!h)
		return;

	// where it was, or over the middle of M88, on its screen
	RECT r, o;
	GetWindowRect(h, &r);
	int w = r.right - r.left, t = r.bottom - r.top;
	if (!IsRectEmpty(&place) && MonitorFromRect(&place, MONITOR_DEFAULTTONULL))
		r = place, w = r.right - r.left, t = r.bottom - r.top;
	else
	{
		GetWindowRect(owner, &o);
		r.left = (o.left + o.right - w) / 2, r.top = (o.top + o.bottom - t) / 2;
		r.right = r.left + w, r.bottom = r.top + t;
	}
	MONITORINFO mi = { sizeof(mi) };
	if (GetMonitorInfo(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi))
	{
		const RECT& a = mi.rcWork;
		w = Min(w, int(a.right - a.left)), t = Min(t, int(a.bottom - a.top));
		r.left = Max(int(a.left), Min(int(r.left), int(a.right) - w));
		r.top = Max(int(a.top), Min(int(r.top), int(a.bottom) - t));
	}
	SetWindowPos(h, 0, r.left, r.top, w, t, SWP_NOZORDER | SWP_NOACTIVATE);
	Theme::AddFloating(h);
	ShowWindow(h, SW_SHOW);
}

bool FaqWindow::ProcMsg(MSG& msg)
{
	return hdlg && (msg.hwnd == hdlg || IsChild(hdlg, msg.hwnd)) && IsDialogMessageW(hdlg, &msg);
}

// ---------------------------------------------------------------------------
//	The text

void FaqWindow::Load()
{
	for (int pass = 0; pass < 2; pass++)			// (English if the Japanese one can't be read)
	{
		bool ja = Lang::Japanese() && pass == 0;
		std::vector<char> buf;
		wchar_t path[MAX_PATH + 32];
		DWORD n = GetModuleFileNameW(0, path, MAX_PATH);
		wchar_t* slash = n && n < MAX_PATH ? wcsrchr(path, L'\\') : 0;
		if (slash)
		{
			wcscpy(slash + 1, ja ? L"lang\\faq-ja.txt" : L"lang\\faq-en.txt");
			HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
			if (f != INVALID_HANDLE_VALUE)
			{
				DWORD size = GetFileSize(f, 0), got = 0;
				if (size && size != INVALID_FILE_SIZE && size < 4 * 1024 * 1024)
				{
					buf.resize(size);
					if (!ReadFile(f, &buf[0], size, &got, 0) || got != size)
						buf.clear();
				}
				CloseHandle(f);
			}
		}
		if (buf.empty())
		{
			HINSTANCE hinst = GetModuleHandle(0);
			HRSRC r = FindResource(hinst, MAKEINTRESOURCE(ja ? IDR_FAQ_JA : IDR_FAQ_EN), RT_RCDATA);
			HGLOBAL g = r ? LoadResource(hinst, r) : 0;
			const char* p = g ? (const char*) LockResource(g) : 0;
			if (p)
				buf.assign(p, p + SizeofResource(hinst, r));
		}
		const char* p = buf.empty() ? "" : &buf[0];
		int len = int(buf.size());
		if (len >= 3 && !memcmp(p, "\xEF\xBB\xBF", 3))
			p += 3, len -= 3;
		int wn = len ? MultiByteToWideChar(CP_UTF8, 0, p, len, 0, 0) : 0;
		std::wstring text(wn, 0);
		if (wn)
			MultiByteToWideChar(CP_UTF8, 0, p, len, &text[0], wn);
		Parse(text);
		if (!topics.empty())
			return;
	}
}

void FaqWindow::Parse(const std::wstring& text)
{
	preface.clear();
	topics.clear();
	bool answer = false, blank = false;			// blank: an empty line inside an answer, a gap if more of the answer follows
	for (size_t pos = 0; pos < text.size(); )
	{
		size_t end = text.find(L'\n', pos);
		if (end == std::wstring::npos)
			end = text.size();
		std::wstring line = text.substr(pos, end - pos);
		pos = end + 1;
		while (!line.empty() && (line.back() == L'\r' || line.back() == L' '))
			line.pop_back();
		if (line.empty())
			blank = true;
		else if (!line.compare(0, 3, L"## "))
			topics.push_back(Topic{ line.substr(3) }), answer = false;
		else if (line[0] == L'#')
			continue;
		else if (topics.empty())
			preface.push_back(line);
		else if (!line.compare(0, 3, L"Q: "))
			topics.back().items.push_back(Item{ line.substr(3) }), answer = false;
		else if (topics.back().items.empty())
			continue;
		else if (!line.compare(0, 2, L"A:"))
		{
			size_t s = line.find_first_not_of(L' ', 2);
			if (s != std::wstring::npos)
				topics.back().items.back().a.push_back(line.substr(s));
			answer = true, blank = false;
		}
		else if (answer)
		{
			std::vector<std::wstring>& a = topics.back().items.back().a;
			if (blank && !a.empty())
				a.push_back(L"");
			a.push_back(line);
			blank = false;
		}
	}
}

// ---------------------------------------------------------------------------
//	The page: its text and runs are made first, then given to the rich edit at once

void FaqWindow::Add(const std::wstring& s, Style style, int target)
{
	runs.push_back(Run{ int(page.size()), int(s.size()), style, target, accent });
	page += s;
	page += L'\r';
}

void FaqWindow::AddItem(const Item& item)
{
	Add(item.q, s_question);
	for (const std::wstring& l : item.a)
	{
		if (!l.compare(0, 2, L"- "))
			Add(L"\x2022\t" + l.substr(2), s_bullet);
		else if (l.empty())
			Add(l, s_gap);
		else
			Add(l, s_text);
	}
}

// for the search: full-width letters as half-width, katakana as hiragana, no case
static std::wstring Fold(const std::wstring& s)
{
	if (s.empty())
		return s;
	const DWORD flags = LCMAP_HALFWIDTH | LCMAP_LOWERCASE;
	LCID ja = MAKELCID(MAKELANGID(LANG_JAPANESE, SUBLANG_DEFAULT), SORT_DEFAULT);
	std::wstring t = s;
	for (DWORD f : { flags, DWORD(LCMAP_FULLWIDTH | LCMAP_HIRAGANA), flags })
	{
		int n = LCMapStringW(ja, f, t.c_str(), int(t.size()), 0, 0);
		std::wstring r(n > 0 ? n : 0, 0);
		if (n <= 0 || !LCMapStringW(ja, f, t.c_str(), int(t.size()), &r[0], n))
			return s;
		t.swap(r);
	}
	return t;
}

void FaqWindow::ShowPage()
{
	page.clear();
	runs.clear();

	wchar_t buf[128] = { 0 };
	GetDlgItemTextW(hdlg, IDC_FAQ_FIND, buf, 128);
	std::vector<std::wstring> words;
	std::wstring find = Fold(buf);
	for (size_t p = 0; p < find.size(); )
	{
		size_t a = find.find_first_not_of(L" \x3000", p);
		if (a == std::wstring::npos)
			break;
		size_t b = find.find_first_of(L" \x3000", a);
		p = b == std::wstring::npos ? find.size() : b;
		words.push_back(find.substr(a, p - a));
	}

	// no topic is marked while searching; the last one is again when the box is cleared
	HWND list = GetDlgItem(hdlg, IDC_FAQ_TOPICS);
	int sel = int(SendMessage(list, LB_GETCURSEL, 0, 0));
	if (sel >= 0)
		topic = sel;
	sel = topic;
	SendMessage(list, LB_SETCURSEL, words.empty() ? topic : -1, 0);
	if (!words.empty())
	{
		int found = 0;
		for (const Topic& t : topics)
		{
			bool head = false;
			accent = Accent(int(&t - &topics[0]) + 1);
			for (const Item& i : t.items)
			{
				std::wstring all = i.q;
				for (const std::wstring& l : i.a)
					all += L'\n' + l;
				all = Fold(all);
				bool match = true;
				for (const std::wstring& w : words)
					match &= all.find(w) != std::wstring::npos;
				if (!match)
					continue;
				if (!head)
					Add(t.name, s_head), head = true;
				AddItem(i);
				found++;
			}
		}
		if (!found)
			Add(Lang::TW(L"Nothing found. Try another word, or clear the box to see the topics."), s_text);
	}
	else if (sel <= 0 || sel > int(topics.size()))
	{
		accent = Accent(0);
		Add(L"M88-Custom", s_head);
		for (const std::wstring& l : preface)
			Add(l, s_text);
	}
	else
	{
		const Topic& t = topics[sel - 1];
		accent = Accent(sel);
		Add(t.name, s_head);
		// its questions as links first
		size_t links = runs.size();
		if (t.items.size() > 2)
		{
			for (const Item& i : t.items)
				Add(i.q, s_link);
			Add(L"", s_gap);
		}
		size_t n = 0;
		for (const Item& i : t.items)
		{
			int at = int(page.size());
			if (t.items.size() > 2)
				runs[links + n++].target = at;
			AddItem(i);
		}
	}
	Render();
}

void FaqWindow::Render()
{
	HWND ed = GetDlgItem(hdlg, IDC_FAQ_TEXT);
	SendMessage(ed, WM_SETREDRAW, FALSE, 0);
	SendMessageW(ed, EM_SETREADONLY, FALSE, 0);
	SetWindowTextW(ed, L"");
	if (!page.empty() && page.back() == L'\r')
		page.pop_back();

	CHARFORMAT2W cf = {};
	cf.cbSize = sizeof(cf);
	cf.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR | CFM_BOLD | CFM_LINK | CFM_CHARSET;
	wcscpy(cf.szFaceName, Lang::Japanese() ? L"Meiryo UI" : L"Segoe UI");
	cf.bCharSet = DEFAULT_CHARSET;
	cf.yHeight = 200;
	cf.crTextColor = Theme::Mix(textmid, texton, 128);
	SendMessageW(ed, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM) &cf);
	SendMessageW(ed, EM_REPLACESEL, FALSE, (LPARAM) page.c_str());

	for (const Run& r : runs)
	{
		CHARRANGE cr = { r.start, r.start + r.len };
		SendMessage(ed, EM_EXSETSEL, 0, (LPARAM) &cr);
		CHARFORMAT2W c = cf;
		PARAFORMAT2 p = {};
		p.cbSize = sizeof(p);
		p.dwMask = PFM_SPACEBEFORE | PFM_SPACEAFTER | PFM_STARTINDENT | PFM_OFFSET | PFM_TABSTOPS | PFM_LINESPACING;
		p.bLineSpacingRule = 5, p.dyLineSpacing = Lang::Japanese() ? 20 : 23;	// (Meiryo UI's lines are tall already)
		p.dySpaceAfter = 60;
		switch (r.style)
		{
		case s_head:
			c.yHeight = 300, c.dwEffects = CFE_BOLD, c.crTextColor = Theme::Mix(r.accent, white, 110);
			p.dySpaceAfter = 120;
			break;
		case s_question:
			c.yHeight = 220, c.dwEffects = CFE_BOLD, c.crTextColor = Theme::Mix(r.accent, white, 60);
			p.dySpaceBefore = 260, p.dySpaceAfter = 80;
			break;
		case s_bullet:
			p.dxStartIndent = 120, p.dxOffset = 200;			// the text after the bullet, and its next lines, line up
			p.cTabCount = 1, p.rgxTabs[0] = 320;
			break;
		case s_link:
			c.dwEffects = CFE_LINK, c.crTextColor = Theme::Mix(accents[0], white, 60);
			p.dxStartIndent = 120, p.dySpaceAfter = 30;
			break;
		case s_gap:
			c.yHeight = 80;
			p.dySpaceAfter = 0;
			break;
		}
		SendMessageW(ed, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM) &c);
		SendMessageW(ed, EM_SETPARAFORMAT, 0, (LPARAM) &p);
	}
	CHARRANGE top = { 0, 0 };
	SendMessage(ed, EM_EXSETSEL, 0, (LPARAM) &top);
	SendMessageW(ed, EM_SETREADONLY, TRUE, 0);
	SendMessage(ed, WM_SETREDRAW, TRUE, 0);
	POINT zero = { 0, 0 };
	SendMessage(ed, EM_SETSCROLLPOS, 0, (LPARAM) &zero);
	InvalidateRect(ed, 0, TRUE);
}

// the question at character cp to the top
void FaqWindow::GoTo(int cp)
{
	HWND ed = GetDlgItem(hdlg, IDC_FAQ_TEXT);
	POINTL at = { 0, 0 };
	POINT pos = { 0, 0 };
	SendMessage(ed, EM_POSFROMCHAR, (WPARAM) &at, cp);
	SendMessage(ed, EM_GETSCROLLPOS, 0, (LPARAM) &pos);
	pos.y = Max(0, int(pos.y + at.y) - 8);
	CHARRANGE cr = { cp, cp };
	SendMessage(ed, EM_EXSETSEL, 0, (LPARAM) &cr);
	SendMessage(ed, EM_SETSCROLLPOS, 0, (LPARAM) &pos);
}

// ---------------------------------------------------------------------------
//	The window

void FaqWindow::Fonts()
{
	HFONT old = font;
	font = CreateFontW(-MulDiv(10, Dpi::GetForWindow(hdlg), 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, Lang::Japanese() ? L"Meiryo UI" : L"Segoe UI");
	SendDlgItemMessage(hdlg, IDC_FAQ_TOPICS, WM_SETFONT, (WPARAM) font, TRUE);
	SendDlgItemMessage(hdlg, IDC_FAQ_FIND, WM_SETFONT, (WPARAM) font, TRUE);
	SendDlgItemMessage(hdlg, IDC_FAQ_TOPICS, LB_SETITEMHEIGHT, 0, MulDiv(28, Dpi::GetForWindow(hdlg), 96));
	if (old)
		DeleteObject(old);
}

void FaqWindow::Layout()
{
	RECT c;
	GetClientRect(hdlg, &c);
	int dpi = Dpi::GetForWindow(hdlg);
	int m = MulDiv(10, dpi, 96), left = MulDiv(200, dpi, 96), fh = MulDiv(30, dpi, 96), in = MulDiv(6, dpi, 96);
	int right = Max(m + left + m, int(c.right) - m), bottom = Max(m + fh + m, int(c.bottom) - m);
	SetRect(&cards[0], m, m, m + left, m + fh);
	SetRect(&cards[1], m, m + fh + m, m + left, bottom);
	SetRect(&cards[2], m + left + m, m, right, bottom);

	// the controls inside their cards, clear of the round corners
	HDC dc = GetDC(hdlg);
	HGDIOBJ old = SelectObject(dc, font);
	TEXTMETRIC tm;
	GetTextMetrics(dc, &tm);
	SelectObject(dc, old);
	ReleaseDC(hdlg, dc);
	int eh = Min(int(tm.tmHeight), fh - 4);
	const RECT& f = cards[0];
	MoveWindow(GetDlgItem(hdlg, IDC_FAQ_FIND), f.left + in + in / 2, f.top + (fh - eh) / 2, left - 3 * in, eh, TRUE);
	const int ids[] = { IDC_FAQ_TOPICS, IDC_FAQ_TEXT };
	for (int k = 0; k < 2; k++)
	{
		RECT r = cards[k + 1];
		InflateRect(&r, -in, -in);
		MoveWindow(GetDlgItem(hdlg, ids[k]), r.left, r.top, Max(0, int(r.right - r.left)), Max(0, int(r.bottom - r.top)), TRUE);
	}
	// a margin around the text
	HWND ed = GetDlgItem(hdlg, IDC_FAQ_TEXT);
	RECT r;
	GetClientRect(ed, &r);
	InflateRect(&r, -MulDiv(10, dpi, 96), -MulDiv(4, dpi, 96));
	SendMessage(ed, EM_SETRECT, 0, (LPARAM) &r);
	InvalidateRect(hdlg, 0, TRUE);
}

void FaqWindow::DarkControls()
{
	for (int id : { IDC_FAQ_TOPICS, IDC_FAQ_TEXT })
		SetWindowTheme(GetDlgItem(hdlg, id), L"DarkMode_Explorer", 0);
	SendDlgItemMessage(hdlg, IDC_FAQ_TEXT, EM_SETBKGNDCOLOR, 0, cardbg);
}

void FaqWindow::PaintBack(HDC dc)
{
	using namespace Gdiplus;
	using GdipDraw::C;
	RECT c;
	GetClientRect(hdlg, &c);
	if (!gdiplus)
	{
		FillRect(dc, &c, cardbrush);
		return;
	}
	Graphics g(dc);
	g.SetSmoothingMode(SmoothingModeAntiAlias);
	g.SetPixelOffsetMode(PixelOffsetModeHalf);
	REAL h = REAL(Max(1, int(c.bottom)));
	LinearGradientBrush bg(PointF(0, -1), PointF(0, h + 1), C(bgtop), C(bgbottom));
	g.FillRectangle(&bg, RectF(0, 0, REAL(c.right), h));
	SolidBrush card(C(cardbg));
	REAL rad = REAL(MulDiv(8, Dpi::GetForWindow(hdlg), 96));
	for (const RECT& r : cards)
	{
		RectF box(r.left + 0.5f, r.top + 0.5f, REAL(r.right - r.left) - 1, REAL(r.bottom - r.top) - 1);
		GdipDraw::FillRound(g, box, rad, card);
		GdipDraw::DrawRound(g, box, rad, C(cardline));
	}
}

// a topic: a dot in its colour and its name, on a pill when it's the one shown
void FaqWindow::DrawTopic(const DRAWITEMSTRUCT& d)
{
	using namespace Gdiplus;
	using GdipDraw::C;
	FillRect(d.hDC, &d.rcItem, cardbrush);
	if (int(d.itemID) < 0)
		return;
	bool on = (d.itemState & ODS_SELECTED) != 0;
	COLORREF a = Accent(int(d.itemID));
	int dpi = Dpi::GetForWindow(hdlg);
	int w = d.rcItem.right - d.rcItem.left, h = d.rcItem.bottom - d.rcItem.top;
	if (gdiplus)
	{
		Graphics g(d.hDC);
		g.SetSmoothingMode(SmoothingModeAntiAlias);
		g.SetPixelOffsetMode(PixelOffsetModeHalf);
		REAL x = REAL(d.rcItem.left), y = REAL(d.rcItem.top), r = dpi / 96.0f * 3;
		if (on)
		{
			RectF box(x + 0.5f, y + 1.5f, REAL(w) - 1, REAL(h) - 3);
			SolidBrush b(C(pill));
			GdipDraw::FillRound(g, box, r * 2, b);
			if (d.itemState & ODS_FOCUS)
				GdipDraw::DrawRound(g, box, r * 2, C(Theme::Mix(pill, a, 110)));
		}
		SolidBrush dot(C(a, on ? 255 : 170));
		g.FillEllipse(&dot, x + r * 3, y + h / 2.0f - r, r * 2, r * 2);
	}
	int n = int(SendMessageW(d.hwndItem, LB_GETTEXTLEN, d.itemID, 0));
	if (n <= 0)
		return;
	std::vector<wchar_t> s(n + 1);
	SendMessageW(d.hwndItem, LB_GETTEXT, d.itemID, (LPARAM) &s[0]);
	RECT t = d.rcItem;
	t.left += MulDiv(22, dpi, 96), t.right -= MulDiv(4, dpi, 96);
	SetBkMode(d.hDC, TRANSPARENT);
	SetTextColor(d.hDC, on ? texton : textmid);
	DrawTextW(d.hDC, &s[0], n, &t, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
}

void FaqWindow::FillTopics(int select)
{
	HWND list = GetDlgItem(hdlg, IDC_FAQ_TOPICS);
	SendMessage(list, LB_RESETCONTENT, 0, 0);
	SendMessageW(list, LB_ADDSTRING, 0, (LPARAM) Lang::TW(L"About this FAQ").c_str());
	for (const Topic& t : topics)
		SendMessageW(list, LB_ADDSTRING, 0, (LPARAM) t.name.c_str());
	SendMessage(list, LB_SETCURSEL, select > int(topics.size()) ? 0 : select, 0);
	SendDlgItemMessageW(hdlg, IDC_FAQ_FIND, EM_SETCUEBANNER, TRUE, (LPARAM) Lang::TW(L"Search").c_str());
}

INT_PTR FaqWindow::DlgProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_INITDIALOG:
		hdlg = hw;
		Lang::Listen(hdlg);
		SendDlgItemMessage(hdlg, IDC_FAQ_TEXT, EM_SETEVENTMASK, 0, ENM_LINK);
		SendDlgItemMessage(hdlg, IDC_FAQ_TEXT, EM_SETTYPOGRAPHYOPTIONS, TO_ADVANCEDTYPOGRAPHY, TO_ADVANCEDTYPOGRAPHY);	// (no line break after an opening bracket)
		DarkControls();
		Load();
		Fonts();
		FillTopics(0);
		Layout();
		ShowPage();
		SetFocus(GetDlgItem(hdlg, IDC_FAQ_TOPICS));
		return FALSE;

	case WM_M88_LANGCHANGED:			// the same topic in the other language
		{
			Load();
			Fonts();
			FillTopics(topic);
			Layout();				// (the search box is as tall as the font)
			ShowPage();
		}
		return TRUE;

	case WM_ERASEBKGND:
		PaintBack((HDC) wp);
		SetWindowLongPtr(hw, DWLP_MSGRESULT, 1);
		return TRUE;

	case WM_DRAWITEM:
		DrawTopic(*(const DRAWITEMSTRUCT*) lp);
		return TRUE;

	case WM_CTLCOLOREDIT:
	case WM_CTLCOLORLISTBOX:
		SetTextColor((HDC) wp, texton);
		SetBkColor((HDC) wp, cardbg);
		return (INT_PTR) cardbrush;

	case WM_SIZE:
		if (wp != SIZE_MINIMIZED)
			Layout();
		return TRUE;

	case 0x02e0:						// WM_DPICHANGED (Windows sizes the dialog itself)
		Fonts();
		Layout();
		return FALSE;

	case WM_GETMINMAXINFO:
		((MINMAXINFO*) lp)->ptMinTrackSize.x = MulDiv(480, Dpi::GetForWindow(hw), 96);
		((MINMAXINFO*) lp)->ptMinTrackSize.y = MulDiv(260, Dpi::GetForWindow(hw), 96);
		return TRUE;

	case WM_NOTIFY:
		{
			const NMHDR* nh = (const NMHDR*) lp;
			if (nh->idFrom == IDC_FAQ_TEXT && nh->code == EN_LINK && ((const ENLINK*) lp)->msg == WM_LBUTTONUP)
			{
				int cp = ((const ENLINK*) lp)->chrg.cpMin;
				for (const Run& r : runs)
					if (r.style == s_link && cp >= r.start && cp <= r.start + r.len)
					{
						PostMessage(hdlg, WM_APP, r.target, 0);		// (after the rich edit is done with the click)
						break;
					}
			}
		}
		return FALSE;

	case WM_APP:
		GoTo(int(wp));
		return TRUE;

	case WM_COMMAND:
		switch (LOWORD(wp))
		{
		case IDC_FAQ_TOPICS:
			if (HIWORD(wp) == LBN_SELCHANGE)
			{
				if (GetWindowTextLengthW(GetDlgItem(hdlg, IDC_FAQ_FIND)))
					SetDlgItemTextW(hdlg, IDC_FAQ_FIND, L"");		// a topic was picked: the search is over (EN_CHANGE shows it)
				else
					ShowPage();
			}
			return TRUE;
		case IDC_FAQ_FIND:
			if (HIWORD(wp) == EN_CHANGE)
				ShowPage();
			return TRUE;
		case IDCANCEL:					// Esc: the search first, then the window
			if (GetFocus() == GetDlgItem(hdlg, IDC_FAQ_FIND) && GetWindowTextLengthW(GetFocus()))
				SetDlgItemTextW(hdlg, IDC_FAQ_FIND, L"");
			else
				DestroyWindow(hdlg);
			return TRUE;
		}
		return FALSE;

	case WM_CLOSE:
		DestroyWindow(hdlg);
		return TRUE;

	case WM_DESTROY:
		if (!IsIconic(hdlg))
			GetWindowRect(hdlg, &place);
		Lang::Unlisten(hdlg);
		hdlg = 0;
		return FALSE;
	}
	return FALSE;
}

INT_PTR CALLBACK FaqWindow::DlgProcGate(HWND hw, UINT m, WPARAM w, LPARAM l)
{
	if (m == WM_INITDIALOG)
		SetWindowLongPtr(hw, GWLP_USERDATA, (LONG_PTR) l);
	FaqWindow* f = (FaqWindow*) GetWindowLongPtr(hw, GWLP_USERDATA);
	return f ? f->DlgProc(hw, m, w, l) : FALSE;
}
