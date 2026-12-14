// ---------------------------------------------------------------------------
//  M88 - PC-8801 emulator
//	Copyright (C) cisc 1998, 2001.
// ---------------------------------------------------------------------------
//	Mouse Interface for Win32
// ---------------------------------------------------------------------------
//	$Id: winmouse.cpp,v 1.9 2002/04/07 05:40:11 cisc Exp $
//
//	m88-custom: rewritten. The movement comes from raw input (WM_INPUT), so the system's
//	pointer settings are never changed and the cursor isn't moved. WinUI decides when to
//	count (mouse mode on, window active, no menu open) and hides and clips the cursor.

#include "headers.h"
#include "winmouse.h"
#include "ui.h"
#include "if/ifguid.h"
#include "misc.h"

WinMouseUI::WinMouseUI()
: ui(0), accx(0), accy(0), scale(128), enable(false), absvalid(false),
  lastabsx(0), lastabsy(0), apibuttons(0), refcount(0)
{
	InitializeCriticalSection(&cs);
}

WinMouseUI::~WinMouseUI()
{
	Enable(false);
	DeleteCriticalSection(&cs);
}

bool WinMouseUI::Init(WinUI* _ui)
{
	ui = _ui;
	return true;
}

// ---------------------------------------------------------------------------
//	COM IUnk. The object is part of WinCore, so it's never deleted here
//
long IFCALL WinMouseUI::QueryInterface(REFIID id, void** ppi)
{
	if (id == IID_IUnknown)				*ppi = this;
	else if (id == ChIID_MouseUI)		*ppi = this;
	else							  { *ppi = 0; return E_NOINTERFACE; }
	AddRef();
	return S_OK;
}

ulong IFCALL WinMouseUI::AddRef()
{
	return ++refcount;
}

ulong IFCALL WinMouseUI::Release()
{
	return refcount ? --refcount : 0;
}

// ---------------------------------------------------------------------------
//	Counting on / off. Raw input is registered for the main window only while counting
//
bool WinMouseUI::Enable(bool en)
{
	if (enable == en)
		return true;
	enable = en;
	RAWINPUTDEVICE rid;
	rid.usUsagePage = 1;		// generic desktop
	rid.usUsage = 2;			// mouse
	rid.dwFlags = en ? 0 : RIDEV_REMOVE;
	rid.hwndTarget = en && ui ? ui->GetHWnd() : 0;
	RegisterRawInputDevices(&rid, 1, sizeof(rid));
	EnterCriticalSection(&cs);
	accx = accy = 0;
	absvalid = false;
	LeaveCriticalSection(&cs);
	return true;
}

void WinMouseUI::SetScale(int s)
{
	scale = Limit(s, 512, 1);
}

void WinMouseUI::Add(int dx, int dy)
{
	EnterCriticalSection(&cs);
	// at most a few frames' worth is kept, so a burst doesn't run on after the mouse stops
	accx = Limit(accx + dx * scale, 0x40000, -0x40000);
	accy = Limit(accy + dy * scale, 0x40000, -0x40000);
	LeaveCriticalSection(&cs);
}

void WinMouseUI::RawInput(HRAWINPUT h)
{
	RAWINPUT ri;
	UINT size = sizeof(ri);
	if (GetRawInputData(h, RID_INPUT, &ri, &size, sizeof(RAWINPUTHEADER)) == (UINT) -1)
		return;
	if (ri.header.dwType != RIM_TYPEMOUSE || !enable)
		return;
	const RAWMOUSE& m = ri.data.mouse;
	if (m.usFlags & MOUSE_MOVE_ABSOLUTE)
	{
		// 0-65535 over the (virtual) desktop: turn into pixels and take the difference
		bool virt = (m.usFlags & MOUSE_VIRTUAL_DESKTOP) != 0;
		int w = GetSystemMetrics(virt ? SM_CXVIRTUALSCREEN : SM_CXSCREEN);
		int ht = GetSystemMetrics(virt ? SM_CYVIRTUALSCREEN : SM_CYSCREEN);
		int x = MulDiv(m.lLastX, w, 65535), y = MulDiv(m.lLastY, ht, 65535);
		if (absvalid)
			Add(x - lastabsx, y - lastabsy);
		lastabsx = x, lastabsy = y, absvalid = true;
	}
	else
	{
		Add(m.lLastX, m.lLastY);
	}
}

void WinMouseUI::Inject(int dx, int dy)
{
	Add(dx, dy);
}

uint WinMouseUI::GetButton()
{
	return (ui ? ui->GetMouseButton() : 0) | apibuttons;
}

// ---------------------------------------------------------------------------
//	The movement since the last call, in the PC-8872's direction (left and up are
//	positive), -127 to 127. Called on the emulation thread
//
bool WinMouseUI::GetMovement(POINT* move)
{
	EnterCriticalSection(&cs);
	int x = accx / 256, y = accy / 256;		// toward zero; the rest waits for the next call
	accx -= x * 256, accy -= y * 256;
	LeaveCriticalSection(&cs);
	move->x = Limit(-x, 127, -127);
	move->y = Limit(-y, 127, -127);
	return true;
}
