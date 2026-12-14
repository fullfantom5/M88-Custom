// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator
//	Copyright (C) cisc 1998, 1999.
// ---------------------------------------------------------------------------
//	$Id: WinJoy.h,v 1.5 2003/04/22 13:16:35 cisc Exp $

#pragma once

#include "device.h"
#include "if/ifui.h"

struct XInputState;

class WinPadIF : public IPadInput
{
public:
	WinPadIF();
	~WinPadIF();

	// m88-custom: which pad to use, from the INI keys Joystick and XInput: -1 none, `first` the first one
	// found, else its number (joystick 0-15, controller 0-3). A controller goes before a joystick.
	// The search runs again only when either value changes
	enum { first = 16 };
	bool Init(int wantjoystick, int wantcontroller);

	void IFCALL GetState(PadState*);

private:
	typedef DWORD (WINAPI* XInputGetStateFn)(DWORD, void*);

	int FindController(int want);
	int FindJoystick(int want);
	bool ReadController(int i, XInputState* state);

	enum { unset = -2 };		// Init hasn't run yet
	int controller;				// the XInput controller in use, -1 none
	int joystick;				// the winmm joystick in use, -1 none
	bool hashat;				// the joystick has a POV hat, which also gives directions
	int setcontroller;			// the settings of the last Init
	int setjoystick;
	HMODULE xinputdll;
	XInputGetStateFn xinputgetstate;
};
