// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator
//	Copyright (C) cisc 1998, 1999.
// ---------------------------------------------------------------------------
//	$Id: winmouse.h,v 1.5 2002/04/07 05:40:11 cisc Exp $
//	m88-custom: rewritten to count raw input (WM_INPUT) instead of moving the
//	Windows cursor back to the window's centre with acceleration turned off

#pragma once

#include "Device.h"
#include "if/ifui.h"

class WinUI;

class WinMouseUI : public IMouseUI
{
public:
	WinMouseUI();
	~WinMouseUI();

	bool Init(WinUI* ui);

	long IFCALL QueryInterface(REFIID, void**);
	ulong IFCALL AddRef();
	ulong IFCALL Release();

	// Enable: count the mouse's movement (raw input to the main window) or stop
	bool IFCALL Enable(bool en);
	bool IFCALL GetMovement(POINT*);
	uint IFCALL GetButton();

	void SetScale(int s);					// 1-512: steps per 256 counts (INI MouseSensibility2, 128 = half)
	void RawInput(HRAWINPUT h);				// WM_INPUT: adds the movement while enabled
	void Inject(int dx, int dy);			// API: movement in mouse counts (right and down are positive)
	void SetApiButtons(uint b) { apibuttons = b; }
	uint GetApiButtons() { return apibuttons; }
	bool IsEnabled() { return enable; }

private:
	void Add(int dx, int dy);

	WinUI* ui;
	CRITICAL_SECTION cs;
	int accx, accy;							// movement not yet read, in 1/256 steps (scale applied)
	int scale;
	bool enable;
	bool absvalid;							// MOUSE_MOVE_ABSOLUTE devices (remote desktop, tablets)
	int lastabsx, lastabsy;
	volatile uint apibuttons;
	ulong refcount;
};
