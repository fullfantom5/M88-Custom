// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> FAQ, the questions and answers of lang\faq-en.txt / faq-ja.txt, by topic, with
//	a search box. It can stay open beside the main window
// ---------------------------------------------------------------------------

#pragma once

#include <windows.h>
#include <string>
#include <vector>

class FaqWindow
{
public:
	FaqWindow();
	~FaqWindow();

	void Show(HINSTANCE hinst, HWND owner);		// opens it, or brings it to the front
	bool ProcMsg(MSG& msg);						// from the message loop: its Tab, Esc, arrows; true: the message is done

private:
	struct Item { std::wstring q; std::vector<std::wstring> a; };
	struct Topic { std::wstring name; std::vector<Item> items; };
	enum Style { s_head, s_question, s_text, s_bullet, s_link, s_gap };
	struct Run { int start, len; Style style; int target; COLORREF accent; };		// target: s_link's question (its run); accent: its topic's colour

	static INT_PTR CALLBACK DlgProcGate(HWND, UINT, WPARAM, LPARAM);
	INT_PTR DlgProc(HWND, UINT, WPARAM, LPARAM);
	void Load();								// the file in the UI language
	void Parse(const std::wstring& text);
	void Fonts();
	void Layout();
	void FillTopics(int select);
	void ShowPage();							// the chosen topic, or what matches the search box
	void Add(const std::wstring& s, Style style, int target = -1);
	void AddItem(const Item& item);
	void DarkControls();						// dark scrollbars and backgrounds, whatever the theme
	void PaintBack(HDC dc);						// the background and the cards behind the controls
	void DrawTopic(const DRAWITEMSTRUCT& d);
	void Render();
	void GoTo(int cp);

	HWND hdlg;
	HFONT font;
	HBRUSH cardbrush;
	ULONG_PTR gdiplus;
	COLORREF accent;							// the colour of the topic being added to the page
	RECT cards[3];								// the search box's, the topics' and the text's card
	int topic;									// the topic shown, or shown again when the search box is cleared
	HMODULE richedit;
	std::vector<std::wstring> preface;
	std::vector<Topic> topics;
	std::wstring page;							// the text shown, and how each part looks
	std::vector<Run> runs;
	RECT place;									// where it was when it was closed (this run only)
};
