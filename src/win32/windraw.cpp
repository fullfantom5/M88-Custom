// ---------------------------------------------------------------------------
//  M88 - PC88 emulator
//  Copyright (C) cisc 1998, 2000.
// ---------------------------------------------------------------------------
//	画面関係 for Windows
// ---------------------------------------------------------------------------
//	$Id: windraw.cpp,v 1.34 2003/04/22 13:16:36 cisc Exp $

#include "headers.h"
#include "misc.h"
#include "windraw.h"
#include "drawgdi.h"
#include "drawdds.h"
#include "drawddw.h"
#include "drawd2d.h"
#include "drawd3d11.h"
#include "messages.h"
#include "error.h"
#include "status.h"
#include "loadmon.h"
#include "winexapi.h"
#include "dpi.h"
#include "uitheme.h"		// m88-custom: the power-off panel's colours

#define LOGNAME "windraw"
#include "diag.h"
//#define DRAW_THREAD

// ---------------------------------------------------------------------------
// 構築/消滅
//
WinDraw::WinDraw()
{
	hasview = false;
	SetRectEmpty(&viewrect);
	fitstep = 0;
	poweroff = false;		// m88-custom
	hwndoff = 0;
	draw = 0;
	idthread = 0;
	hthread = 0;
	hevredraw = 0;
	drawcount = 0;
	guicount = 0;
	shouldterminate = false;
	drawall = false;
	drawing = false;
	refresh = false;
	locked = false;
	active = false;
	lines = 400;
	linegap = false;
	line200 = false;
	brightness = 100;
	interlace = 0;
	shader[0] = 0;		// m88-custom
	shaderraster = false;
	crtscan = crtmask = 0;
	crtsharp = crtbright = 1;
	crtglow = 0;
	crtbreath = 0;
	rotation = 0;
	crtpitch = 0;

}

WinDraw::~WinDraw()
{
	Cleanup();
}

// ---------------------------------------------------------------------------
//	初期化
//
bool WinDraw::Init0(HWND hwindow)
{
	hwnd = hwindow;
	draw = 0;
	drawtype = None;
	
	hthread = 0;
	hevredraw = CreateEvent(NULL, FALSE, FALSE, NULL);
	
	HDC hdc = GetDC(hwnd);
	haspalette = !!(GetDeviceCaps(hdc, RASTERCAPS) & RC_PALETTE);
	ReleaseDC(hwnd, hdc);

#ifdef DRAW_THREAD
	if (!hthread)
		hthread = HANDLE(_beginthreadex(NULL, 0, ThreadEntry, 
						   reinterpret_cast<void*> (this), 0, &idthread));
	if (!hthread)
	{
		Error::SetError(Error::ThreadInitFailed);
		return false;
	}
#endif

	palcngbegin = palrgnbegin = 0x100;
	palcngend = palrgnend = -1;

	nScale = 1;
	bFit = false;

	return true;
}

bool WinDraw::Init(uint w, uint h, uint /*bpp*/)
{
	width = w;
	height = h;
	shouldterminate = false;
	active = true;
	return true;
}

// ---------------------------------------------------------------------------
//	後片付
//
bool WinDraw::Cleanup()
{
	if (hthread)
	{
		SetThreadPriority(hthread, THREAD_PRIORITY_NORMAL);
		
		int i = 300;
		do
		{
			shouldterminate = true;
			SetEvent(hevredraw);
		} while (--i > 0 && WAIT_TIMEOUT == WaitForSingleObject(hthread, 10));
		
		if (!i)
			TerminateThread(hthread, 0);
		
		CloseHandle(hthread), hthread = 0;
	}
	if (hevredraw)
		CloseHandle(hevredraw), hevredraw = 0;
	
	delete draw;	draw = 0;
	return true;
}

// ---------------------------------------------------------------------------
//	画面描画用スレッド
//
uint WinDraw::ThreadMain()
{
	drawing = false;
	while (!shouldterminate)
	{
		PaintWindow();
		WaitForSingleObject(hevredraw, 1000);
	}
	return 0;
}

uint __stdcall WinDraw::ThreadEntry(LPVOID arg)
{
	Dpi::InitThread();		// 全画面で描く範囲を測るので、本体の窓と同じく DPI 対応にする
	if (arg)
		return reinterpret_cast<WinDraw*> (arg)->ThreadMain();
	else
		return 0;
}

// ---------------------------------------------------------------------------
//	スレッドの優先順位を下げる
//
void WinDraw::SetPriorityLow(bool low)
{
	if (hthread)
	{
		SetThreadPriority(hthread, 
			low ? THREAD_PRIORITY_BELOW_NORMAL : THREAD_PRIORITY_NORMAL);
	}
}

// ---------------------------------------------------------------------------
//	パレット反映
//
void WinDraw::QueryNewPalette(bool /*bkgnd*/)
{
	CriticalSection::Lock lock(csdraw);
	if (draw)
		draw->QueryNewPalette();
}

// ---------------------------------------------------------------------------
//	ペイントさせる
//
void WinDraw::RequestPaint()
{
#ifdef DRAW_THREAD
	CriticalSection::Lock lock(csdraw);
	drawall = true;
	drawing = true;
	SetEvent(hevredraw);
#else
	drawall = true;
	drawing = true;
	PaintWindow();
#endif
//	LOG1("Request at %d\n", GetTickCount());
}

// ---------------------------------------------------------------------------
//	更新
//
void WinDraw::DrawScreen(const Region& region)
{
	if (!drawing)
	{
		LOG2("Draw %d to %d\n", region.top, region.bottom);
		drawing = true;
		drawarea.left = Max(0, region.left);
		drawarea.top = Max(0, region.top);
		drawarea.right = Min(width, region.right);
		drawarea.bottom = Min(height, region.bottom+1);
#ifdef DRAW_THREAD
		SetEvent(hevredraw);
#else
		PaintWindow();
#endif
	}
}

// ---------------------------------------------------------------------------
//	描画する
//
void WinDraw::PaintWindow()
{
	LOADBEGIN("WinDraw");
	CriticalSection::Lock lock(csdraw);
	if (drawing && draw && active && !poweroff)		// m88-custom: nothing while the power is off
	{
		RECT rect = drawarea;
		if (palcngbegin <= palcngend)
		{
			palrgnbegin = Min(palcngbegin, palrgnbegin);
			palrgnend   = Max(palcngend,   palrgnend);
			if (brightness < 100)		// m88-custom: Brightness (M88 kai scales the palette)
			{
				PALETTEENTRY dim[0x100];
				for (int i = palcngbegin; i <= palcngend; i++)
				{
					dim[i] = palette[i];
					dim[i].peRed   = BYTE(palette[i].peRed   * brightness / 100);
					dim[i].peGreen = BYTE(palette[i].peGreen * brightness / 100);
					dim[i].peBlue  = BYTE(palette[i].peBlue  * brightness / 100);
				}
				draw->SetPalette(dim + palcngbegin, palcngbegin, palcngend - palcngbegin + 1);
			}
			else
				draw->SetPalette(palette + palcngbegin, palcngbegin, palcngend - palcngbegin + 1);
			palcngbegin = 0x100;
			palcngend = -1;
		}
		draw->DrawScreen(rect, drawall);
		drawall = false;
		if (rect.left < rect.right && rect.top < rect.bottom)
		{
			drawcount++;
			LOG4("\t\t\t(%3d,%3d)-(%3d,%3d)\n", rect.left, rect.top, rect.right-1, rect.bottom-1);
//			statusdisplay.Show(100, 0, "(%.3d, %.3d)-(%.3d, %.3d)", rect.left, rect.top, rect.right-1, rect.bottom-1);
		}
		drawing = false;
	}
	LOADEND("WinDraw");
}

// ---------------------------------------------------------------------------
//	パレットをセット
//
void WinDraw::SetPalette(uint index, uint nents, const Palette* pal)
{
	assert(0 <= index && index <= 0xff);
	assert(index + nents <= 0x100);
	assert(pal);

	memcpy(palette+index, pal, nents * sizeof(Palette));
	palcngbegin = Min(palcngbegin, index);
	palcngend   = Max(palcngend,   index + nents - 1);
}

// ---------------------------------------------------------------------------
//	Lock
//
bool WinDraw::Lock(uint8** pimage, int* pbpl)
{
	assert(pimage && pbpl);

	if (!locked)
	{
		locked = true;
		csdraw.lock();
		if (draw && draw->Lock(pimage, pbpl))
		{
			// Lock に失敗することがある？
			assert (**pimage >= 0);
			return true;
		}
		csdraw.unlock();
		locked = false;
	}
	return false;
}

// ---------------------------------------------------------------------------
//	unlock
//
bool WinDraw::Unlock()
{
	bool result = false;
	if (locked)
	{
		if (draw)
			result = draw->Unlock();
		csdraw.unlock();
		locked = false;
		if (refresh == 1)
			refresh = 0;
	}
	return result;
}

// ---------------------------------------------------------------------------
//	画面サイズを変える
//
// ドックモード: 画面を置く四角 (M88gn)。今のドライバにも、これから作るドライバにも渡す
// m88-custom: FullWindow (M88 kai). WinUI gives the mode in full screen and 0 in a window
void WinDraw::SetFitStep(int mode)
{
	fitstep = mode;
	if (draw)
	{
		csdraw.lock();
		draw->SetFitStep(fitstep);
		csdraw.unlock();
	}
}

void WinDraw::SetViewRect(const RECT* r)
{
	hasview = r != 0;
	if (r)
		viewrect = *r;
	if (draw)
	{
		csdraw.lock();
		draw->SetViewRect(hasview ? &viewrect : 0);
		csdraw.unlock();
	}
	PlacePowerOff();		// m88-custom
}

// ---------------------------------------------------------------------------
//	m88-custom: Control -> Power OFF. A child window over the picture, in the theme's colours, with the
//	name in the middle (a placeholder until there's a logo). Mouse and dropped files go through it to
//	the main window
//
void WinDraw::SetPowerOff(bool off)
{
	if (poweroff == off)
		return;
	{
		CriticalSection::Lock lock(csdraw);
		poweroff = off;
		if (draw)
			draw->SetHidden(off);		// (Direct3D's and Direct2D's own windows would cover the panel)
	}
	if (off)
	{
		static bool registered = false;
		HINSTANCE hinst = (HINSTANCE) GetWindowLongPtr(hwnd, GWLP_HINSTANCE);
		if (!registered)
		{
			WNDCLASS wc;
			memset(&wc, 0, sizeof(wc));
			wc.lpfnWndProc = PowerOffProc;
			wc.hInstance = hinst;
			wc.hCursor = LoadCursor(0, IDC_ARROW);
			wc.lpszClassName = "M88 PowerOff";
			registered = !!RegisterClass(&wc);
		}
		hwndoff = CreateWindowEx(0, "M88 PowerOff", "", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 1, 1, hwnd, 0, hinst, 0);
		PlacePowerOff();
	}
	else
	{
		if (hwndoff)
			DestroyWindow(hwndoff);
		hwndoff = 0;
		drawall = true, refresh = 1;		// the picture back at once
	}
}

void WinDraw::PlacePowerOff()
{
	if (!poweroff || !hwndoff)
		return;
	RECT r;
	if (hasview)
		r = viewrect;
	else
	{
		GetClientRect(hwnd, &r);
		HWND sb = FindWindowEx(hwnd, 0, "msctls_statusbar32", 0);		// (not over the status bar)
		if (sb && IsWindowVisible(sb))
		{
			RECT s;
			GetWindowRect(sb, &s);
			r.bottom = Max(r.top, r.bottom - int(s.bottom - s.top));
		}
	}
	SetWindowPos(hwndoff, HWND_TOP, r.left, r.top, Max(1, int(r.right - r.left)), Max(1, int(r.bottom - r.top)),
				 SWP_NOACTIVATE | SWP_SHOWWINDOW);
	InvalidateRect(hwndoff, 0, FALSE);
}

// m88-custom: the note on the power-off panel (one panel at a time)
namespace
{
	std::wstring offnote, offlink;
	UINT offcmd = 0;
	RECT offlinkrect = {};
}

void WinDraw::SetPowerOffNote(const std::wstring& note, const std::wstring& link, UINT cmd)
{
	offnote = note, offlink = link, offcmd = cmd;
	SetRectEmpty(&offlinkrect);
	if (hwndoff)
		InvalidateRect(hwndoff, 0, FALSE);
}

LRESULT CALLBACK WinDraw::PowerOffProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_NCHITTEST:
		// clicks go to the window under it, but the line to click
		{
			POINT p = { (short)LOWORD(lp), (short)HIWORD(lp) };
			ScreenToClient(hwnd, &p);
			return offcmd && PtInRect(&offlinkrect, p) ? HTCLIENT : HTTRANSPARENT;
		}
	case WM_SETCURSOR:
		SetCursor(LoadCursor(0, IDC_HAND));
		return TRUE;
	case WM_LBUTTONUP:
		if (offcmd)
			PostMessage(GetAncestor(hwnd, GA_ROOT), WM_COMMAND, offcmd, 0);
		return 0;
	case WM_ERASEBKGND:
		return 1;
	case WM_PAINT:
		{
			PAINTSTRUCT ps;
			HDC dc = BeginPaint(hwnd, &ps);
			RECT rc;
			GetClientRect(hwnd, &rc);
			int w = rc.right, h = rc.bottom;
			HDC mdc = CreateCompatibleDC(dc);
			HBITMAP bmp = CreateCompatibleBitmap(dc, Max(w, 1), Max(h, 1));
			HGDIOBJ oldbmp = SelectObject(mdc, bmp);

			const Theme::Colors& c = Theme::C();
			HBRUSH bg = CreateSolidBrush(c.emptybg);
			FillRect(mdc, &rc, bg);
			DeleteObject(bg);

			// the power symbol, the name, POWER OFF and how to start again, together in the middle
			int big = Limit(Min(h / 9, w / 11), 96, 12);
			int sm = Max(big * 2 / 5, 9);
			int ring = big * 6 / 5;
			int gap = big / 2;
			int total = ring + gap + big + gap / 2 + sm + gap + sm;
			// the note and the line to click wrap within the panel: measured first, for the centring
			HFONT notefont[2] = {};
			RECT noterect[2] = {};
			int margin = Max(w / 14, 8);
			if (!offnote.empty())
			{
				int ns = Max(sm * 4 / 5, 9);
				total += gap;
				for (int i = 0; i < 2; i++)
				{
					notefont[i] = CreateFontW(-ns, 0, 0, 0, i ? FW_SEMIBOLD : FW_NORMAL, 0, i && offcmd, 0, DEFAULT_CHARSET, 0, 0,
											  CLEARTYPE_QUALITY, 0, L"Segoe UI");
					HGDIOBJ oldfont = SelectObject(mdc, notefont[i]);
					noterect[i] = { margin, 0, Max(w - margin, margin + 1), 0 };
					DrawTextW(mdc, (i ? offlink : offnote).c_str(), -1, &noterect[i], DT_CENTER | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
					SelectObject(mdc, oldfont);
					total += noterect[i].bottom + (i ? 0 : gap / 3);
				}
			}
			int y = (h - total) / 2;
			int cx = w / 2;

			COLORREF strong = Theme::Mix(c.emptybg, c.stripfg, 200);
			COLORREF mid = Theme::Mix(c.emptybg, c.stripfg, 130);
			COLORREF faint = Theme::Mix(c.emptybg, c.stripfg, 90);

			int pw = Max(2, ring / 12);
			LOGBRUSH lb = { BS_SOLID, mid, 0 };
			HPEN pen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND, pw, &lb, 0, 0);
			HGDIOBJ oldpen = SelectObject(mdc, pen);
			HGDIOBJ oldbrush = SelectObject(mdc, GetStockObject(NULL_BRUSH));
			int rr = ring / 2 - pw;
			int ry = y + ring / 2;
			// the ring, open at the top, and the line through the opening
			Arc(mdc, cx - rr, ry - rr, cx + rr, ry + rr, cx - rr / 2, ry - rr, cx + rr / 2, ry - rr);	// (counterclockwise: down and round)
			MoveToEx(mdc, cx, ry - rr - pw / 2, 0);
			LineTo(mdc, cx, ry);
			SelectObject(mdc, oldbrush);
			SelectObject(mdc, oldpen);
			DeleteObject(pen);
			y += ring + gap;

			SetBkMode(mdc, TRANSPARENT);
			struct Line { const char* text; int size; int weight; COLORREF col; int after; };
			const Line rows[3] =
			{
				{ "M88-Custom", big, FW_LIGHT, strong, gap / 2 },
				{ "POWER OFF", sm, FW_SEMIBOLD, mid, gap },
				{ "Reset to turn it on", sm, FW_NORMAL, faint, 0 },
			};
			for (int i = 0; i < 3; i++)
			{
				HFONT f = CreateFont(-rows[i].size, 0, 0, 0, rows[i].weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
									 CLEARTYPE_QUALITY, 0, "Segoe UI");
				HGDIOBJ oldfont = SelectObject(mdc, f);
				SetTextColor(mdc, rows[i].col);
				if (i == 1)
					SetTextCharacterExtra(mdc, Max(1, sm / 5));
				RECT t = { 0, y, w, y + rows[i].size * 3 / 2 };
				DrawText(mdc, rows[i].text, -1, &t, DT_CENTER | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
				SetTextCharacterExtra(mdc, 0);
				SelectObject(mdc, oldfont);
				DeleteObject(f);
				y += rows[i].size + rows[i].after;
			}

			// the note, and the line to click, underlined
			SetRectEmpty(&offlinkrect);
			if (!offnote.empty())
			{
				y += gap;
				for (int i = 0; i < 2; i++)
				{
					HGDIOBJ oldfont = SelectObject(mdc, notefont[i]);
					SetTextColor(mdc, i ? strong : mid);
					// centred in the panel: the measured width is the widest line's
					int tw = noterect[i].right - noterect[i].left, th = noterect[i].bottom;
					RECT t = { cx - tw / 2, y, cx - tw / 2 + tw, y + th };
					DrawTextW(mdc, (i ? offlink : offnote).c_str(), -1, &t, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
					if (i)
						offlinkrect = { t.left - 4, t.top - 2, t.right + 4, t.bottom + 2 };
					SelectObject(mdc, oldfont);
					DeleteObject(notefont[i]);
					y += th + gap / 3;
				}
			}

			BitBlt(dc, 0, 0, w, h, mdc, 0, 0, SRCCOPY);
			SelectObject(mdc, oldbmp);
			DeleteObject(bmp);
			DeleteDC(mdc);
			EndPaint(hwnd, &ps);
		}
		return 0;
	}
	return DefWindowProc(hwnd, msg, wp, lp);
}

void WinDraw::Resize(uint w, uint h)
{
//	statusdisplay.Show(50, 2500, "Resize (%d, %d)", width, height);
	width = w;
	height = h;
	if (draw) {
		csdraw.lock();
		draw->Resize(width, height);
		csdraw.unlock();
	}
	PlacePowerOff();		// m88-custom
}

// ---------------------------------------------------------------------------
//	走査線の数 (エミュレータが Lock の間に呼ぶ)
//
void WinDraw::SetLines(int l)
{
	lines = l;
	if (draw)
		draw->SetLines(l);
}

// m88-custom: called like SetLines, while the emulator holds Lock
void WinDraw::SetLineGap(bool gap, bool l200)
{
	linegap = gap;
	line200 = l200;
	if (draw)
		draw->SetInterlace(linegap, interlace, line200);
}

// m88-custom: Brightness (0-100%, the palette) and InterlaceBrightness (0-255), from M88 kai
void WinDraw::SetBrightness(int percent, int il)
{
	CriticalSection::Lock lock(csdraw);
	percent = Limit(percent, 100, 0);
	if (percent != brightness)
	{
		brightness = percent;
		palcngbegin = 0, palcngend = 0xff;		// send the whole palette again
	}
	interlace = Limit(il, 255, 0);
	if (draw)
		draw->SetInterlace(linegap, interlace, line200);
	drawall = true;
	drawing = true;
	PaintWindow();
}

// ---------------------------------------------------------------------------
//	CRT 風のフィルター (D3D11 で描くときだけ効く)
//
void WinDraw::SetRotation(int rot)
{
	CriticalSection::Lock lock(csdraw);
	rotation = rot;
	if (draw)
		draw->SetRotation(rot);
	drawall = true;
	drawing = true;
	PaintWindow();
}

// m88-custom: librashader preset ("" = none). The Direct3D 11 drawer builds the chain on the drawing thread
void WinDraw::SetShader(const char* preset, bool raster)
{
	CriticalSection::Lock lock(csdraw);
	strncpy(shader, preset ? preset : "", MAX_PATH - 1);
	shader[MAX_PATH - 1] = 0;
	shaderraster = raster;
	if (draw)
		draw->SetShader(shader, raster);
	drawall = true;
	drawing = true;
	PaintWindow();
}

void WinDraw::SetCrtFilter(int scan, int mask, int sharp, int bright, int glow, int pitch, int breath)
{
	CriticalSection::Lock lock(csdraw);
	crtscan = scan, crtmask = mask, crtsharp = sharp, crtbright = bright, crtglow = glow, crtpitch = pitch, crtbreath = breath;
	if (draw)
		draw->SetCrtFilter(scan, mask, sharp, bright, glow, pitch, breath);
	drawall = true;
	drawing = true;
	PaintWindow();
}

// ---------------------------------------------------------------------------
//	画面位置を変える
//
void WinDraw::WindowMoved(int x, int y)
{
	if (draw)
		draw->WindowMoved(x, y);
}

// ---------------------------------------------------------------------------
//	画面描画ドライバの変更
//
bool WinDraw::ChangeDisplayMode(bool fullscreen, bool force480, int scale)
{
	DisplayType type = D3D11;		// 使えなければ D2D、それもだめなら GDI

	// 現在窓(M88)が所属するモニタの GUID を取得
	memset(&gmonitor, 0, sizeof(gmonitor));

	hmonitor = (*MonitorFromWin)(hwnd, MONITOR_DEFAULTTOPRIMARY);
	(*DDEnumerateEx)(DDEnumCallback, reinterpret_cast<LPVOID>(this), DDENUM_ATTACHEDSECONDARYDEVICES);

	// 倍率・全画面が変わったらドライバを作り直す
	if (type != drawtype || nScale != scale || bFit != fullscreen)
	{
		// 今までのドライバを廃棄
		if (draw)
			draw->SetGUIMode(true);
		{
			CriticalSection::Lock lock(csdraw);
			delete draw; draw = 0;
		}

		// 新しいドライバの用意
		WinDrawSub* newdraw;
		switch (type)
		{
		case GDI: default:
			newdraw = new WinDrawGDI();
			break;
		case DDWin:
			newdraw = new WinDrawDDW();
			break;
		case DDFull:
			newdraw = new WinDrawDDS(force480);
			break;
		case D2D:
			newdraw = new WinDrawD2D();
			break;
		case D3D11:
			newdraw = new WinDrawD3D11();
			break;
		}
		
		bool result = true;
		
		// Direct3D 11 が使えなければ D2D にする
		if (type == D3D11 && (!newdraw || !newdraw->Init(hwnd, width, height, &gmonitor, fullscreen ? 0 : scale)))
		{
			delete newdraw;
			statusdisplay.Show(120, 3000, "Direct3D 11 を使えないので、Direct2D で描きます");
			newdraw = new WinDrawD2D(), type = D2D;
			if (newdraw && !newdraw->Init(hwnd, width, height, &gmonitor, fullscreen ? 0 : scale))
			{
				delete newdraw;
				newdraw = 0;
			}
		}
		else if (type != D3D11 && newdraw && !newdraw->Init(hwnd, width, height, &gmonitor, fullscreen ? 0 : scale))
		{
			delete newdraw;
			newdraw = 0;
		}

		if (!newdraw)
		{
			// 初期化に失敗した場合 GDI ドライバで再挑戦
			delete newdraw;
			
			if (fullscreen)
				statusdisplay.Show(50, 2500, "画面切り替えに失敗しました");
			else
				statusdisplay.Show(120, 3000, "GDI ドライバを使用します");

			newdraw = new WinDrawGDI(), type = GDI;
			result = false;

			if (!newdraw || !newdraw->Init(hwnd, width, height, 0, scale))
				newdraw = 0, drawtype = None;
		}
		
		if (newdraw)
		{
			newdraw->SetFlipMode(flipmode);
			newdraw->SetGUIMode(false);
			newdraw->SetLines(lines);
			newdraw->SetInterlace(linegap, interlace, line200);		// m88-custom
			newdraw->SetCrtFilter(crtscan, crtmask, crtsharp, crtbright, crtglow, crtpitch, crtbreath);
			newdraw->SetRotation(rotation);
			newdraw->SetShader(shader, shaderraster);		// m88-custom
			newdraw->SetViewRect(hasview ? &viewrect : 0);
			newdraw->SetFitStep(fitstep);		// m88-custom
			newdraw->SetHidden(poweroff);		// m88-custom
		}
		
		// 新しいドライバを使用可能にする
		{
			CriticalSection::Lock lock(csdraw);
			guicount = 0;
			draw = newdraw;
		}

		drawall = true, refresh = true;
		palrgnbegin = Min(palcngbegin, palrgnbegin);
		palrgnend   = Max(palcngend,   palrgnend);
//		if (draw)
//			draw->Resize(width, height);
		
		if (type == DDFull)		ShowCursor(false);
		if (drawtype == DDFull)	ShowCursor(true);
		drawtype = type;
		nScale = scale;
		bFit = fullscreen && (type == D2D || type == D3D11);	// 全画面用に作った (戻すときに作り直す)
		PlacePowerOff();		// m88-custom: over the new driver's window

		refresh = 2;
		
		return result;
	}
	return draw != 0;		// 作り直さなくてよい (ペインを出していて既に全画面と同じ形のときなど。M88gn)
}

// ---------------------------------------------------------------------------
//	現在の状態を得る
//
uint WinDraw::GetStatus()
{
	if (draw)
	{
		if (refresh) refresh = 1; 
		return (!drawing && active ? readytodraw : 0)
			| (refresh ? shouldrefresh : 0)
			| draw->GetStatus();
	}
	return 0;
}

// ---------------------------------------------------------------------------
//	flip モードの設定
//
bool WinDraw::SetFlipMode(bool f)
{
	flipmode = f;
	if (draw)
		return draw->SetFlipMode(flipmode);
	return false;
}

// ---------------------------------------------------------------------------
//	flip する
//
void WinDraw::Flip()
{
	if (draw)
		draw->Flip();
}

// ---------------------------------------------------------------------------
//	GUI 使用フラグ設定
//
void WinDraw::SetGUIFlag(bool usegui)
{
	CriticalSection::Lock lock(csdraw);
	if (usegui)
	{
		if (!guicount++ && draw)
		{
			draw->SetGUIMode(true);
			ShowCursor(true);
		}
	}
	else
	{
		if (!--guicount && draw)
		{
			draw->SetGUIMode(false);
			ShowCursor(false);
		} 
	}
}

// ---------------------------------------------------------------------------
//	API のスクリーンショット (M88gn): 描画の部品が持つ 640x400 のパレット番号の絵を、パレットで色にする
//
bool WinDraw::GetScreenBGR(uint8* dest)
{
	csdraw.lock();
	bool ok = false;
	uint8* s;
	int bpl;
	if (draw && draw->Lock(&s, &bpl))
	{
		for (int y = 0; y < 400; y++, s += bpl)
			for (int x = 0; x < 640; x++)
			{
				const PALETTEENTRY& p = palette[s[x]];
				*dest++ = p.peBlue, *dest++ = p.peGreen, *dest++ = p.peRed;
			}
		draw->Unlock();
		refresh = 1;		// 部品の Unlock が書き直しの印を落とすことがあるので、次は全体を描き直す
		ok = true;
	}
	csdraw.unlock();
	return ok;
}

BOOL WINAPI WinDraw::DDEnumCallback
(GUID FAR* guid, LPSTR desc, LPSTR name, LPVOID context, HMONITOR hm)
{
	WinDraw* draw = reinterpret_cast<WinDraw*>(context);
	if (hm == draw->hmonitor)
	{
		draw->gmonitor = *guid;
		return 0;
	}
	return 1;
}

