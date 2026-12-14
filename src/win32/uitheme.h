// ---------------------------------------------------------------------------
//	M88gn - PC-8801 emulator
//	テーマ: 本体の窓の枠まわり (タイトルの段・ペインのタブと帯・仕切り・ステータスバー) の色
//	Copyright (C) 2026
//	2-clause BSD license
// ---------------------------------------------------------------------------

#pragma once

namespace Theme
{
	enum { system = 0, dark, beige, ocean, violet, forest, crimson, count };	// m88-custom: Ocean, Violet, Forest, Crimson		// Windows に合わせる・ダーク・ベージュ (PC-8801 本体の色)

	struct Colors
	{
		COLORREF titlebg, titlefg;			// タイトルの段 (アクティブ)
		COLORREF titleibg, titleifg;		// タイトルの段 (アクティブでない)
		COLORREF panebg;					// ペインの地 (タブの並びの地)
		COLORREF tabfg;						// 選んでいないタブの字
		COLORREF tabselbg, tabselfg;		// 選んでいるタブ (メニューの帯も同じ地)
		COLORREF tabaccent;					// 選んでいるタブの上の線
		COLORREF tabsep;					// タブの区切りの線
		COLORREF stripfg, stripgray;		// メニューの帯の字・押せない項目の字
		COLORREF splitter;					// 仕切り
		COLORREF emptybg;					// 窓の無い区画
		COLORREF statusbg, statusfg;		// ステータスバー
		COLORREF statussep;					// ステータスバーの欄の区切り
	};

	int Get();
	bool IsDark(int t);					// m88-custom: a dark theme (dark scrollbars and title bars)
	void Set(int t);					// M88.ini にも書く
	void Load();						// 起動時に M88.ini から
	const Colors& C();					// 今の色 (Windows に合わせるときは、呼ぶたびに Windows の色から作る)
	COLORREF Mix(COLORREF a, COLORREF b, int t);	// a に b を t/256 混ぜる

	// 窓のスクロールバーをテーマに合わせる (Dark なら暗いスクロールバー、ほかは Windows の既定)。
	// uxtheme の SetWindowTheme に "DarkMode_Explorer" を渡す (Windows 10 1809 から。無ければ既定のまま)
	void ApplyScrollBars(HWND hwnd);

	// m88-custom: a floating window's title bar in the theme's colours (DWM: dark mode, and on Windows 11 the
	// caption's own colours). ApplyScrollBars calls it, so the windows themed there get it too
	void ApplyCaption(HWND hwnd);
	// m88-custom: every floating window gets the same frame: rounded corners (Windows 11 gives tool windows,
	// such as Tape and Software keyboard, square ones by default) and the theme's title bar. AddFloating marks a
	// window (when it's created) and applies them; ApplyFloatingAll applies them again to every marked window
	// (the theme changed)
	void AddFloating(HWND hwnd);
	void ApplyFloatingAll();
	// m88-custom: a floating window's menu bar in the theme's colours (Dark and Beige; with System, Windows draws it).
	// ApplyCaption sets it up; PlainMenuBar turns its items back into plain text items, before the window is docked
	void PlainMenuBar(HWND hwnd);
	bool ThemedMenuBar();			// the theme draws floating windows' menu bars (not System)
	// m88-custom: the colours of a title row drawn by M88 (the main window's, the Workspace window's): the theme's,
	// or with System, Windows' (accent colour on title bars, dark mode)
	void TitleColors(bool active, COLORREF* bg, COLORREF* fg, COLORREF* hot, COLORREF* pushed);

	// ペインのメニューの帯を描いている間 (自分で描く項目 (ボタン・番地の欄) が帯の色で描くため)
	extern bool stripdrawing;
}
