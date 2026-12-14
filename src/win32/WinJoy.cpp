// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator
//	Copyright (C) cisc 1998, 1999.
// ---------------------------------------------------------------------------
//	$Id: WinJoy.cpp,v 1.6 2003/04/22 13:16:35 cisc Exp $

// #define	DIRECTINPUT_VERSION		0x0300

#include "headers.h"
#include "WinJoy.h"
#include "pc88/config.h"
#include "status.h"
#include "lang.h"

using namespace PC8801;

// m88-custom: rewritten. The pad is an XInput controller or a Windows (winmm) joystick, chosen by the INI
// keys XInput and Joystick (WinJoy.h). One search serves both a fixed number and "the first one found".

// What GetState needs of XINPUT_STATE, so xinput.h isn't needed. The DLL is loaded the first time
// a controller is looked for
struct XInputState
{
	DWORD packet;
	WORD buttons;			// D-pad up 1, down 2, left 4, right 8; A 0x1000, B 0x2000, X 0x4000, Y 0x8000
	BYTE lefttrigger, righttrigger;
	SHORT thumblx, thumbly, thumbrx, thumbry;
};

enum { padup = 1, paddown = 2, padleft = 4, padright = 8 };		// PadState::direction

// A stick's position from its centre (right and up positive) as directions, from `reach` outward
static uint StickDirection(int x, int y, int reach)
{
	uint dir = 0;
	if (x >= reach)			dir |= padright;
	else if (x <= -reach)	dir |= padleft;
	if (y >= reach)			dir |= padup;
	else if (y <= -reach)	dir |= paddown;
	return dir;
}

// A POV hat's angle (1/100 degrees clockwise from up, 65535 when let go) as the nearest of 8 directions
static uint HatDirection(DWORD angle)
{
	static const uint8 eighth[8] =
	{
		padup, padup | padright, padright, paddown | padright, paddown, paddown | padleft, padleft, padup | padleft
	};
	return angle < 36000 ? eighth[(angle + 2250) / 4500 % 8] : 0;
}

// ---------------------------------------------------------------------------
//	構築/消滅
//
WinPadIF::WinPadIF()
: controller(-1), joystick(-1), hashat(false), setcontroller(unset), setjoystick(unset),
  xinputdll(0), xinputgetstate(0)
{
}

WinPadIF::~WinPadIF()
{
	controller = -1;
	if (xinputdll)
		FreeLibrary(xinputdll);
}

// ---------------------------------------------------------------------------
//	初期化
//
bool WinPadIF::Init(int wantjoystick, int wantcontroller)
{
	if (wantjoystick != setjoystick || wantcontroller != setcontroller)
	{
		setjoystick = wantjoystick;
		setcontroller = wantcontroller;

		controller = FindController(wantcontroller);
		joystick = controller < 0 ? FindJoystick(wantjoystick) : -1;

		if (controller >= 0)
			statusdisplay.Show(90, 4000, (char*) Lang::T("Controller %d is ready"), controller + 1);
		else if (joystick >= 0)
			statusdisplay.Show(90, 4000, (char*) Lang::T("Joystick %d is ready"), joystick + 1);
		else if (wantjoystick >= 0 || wantcontroller >= 0)		// (nothing to say with both switched off)
			statusdisplay.Show(90, 4000, (char*) Lang::T("No controller or joystick found"));
	}
	return controller >= 0 || joystick >= 0;
}

// The XInput controller to use: number want, or the first connected one for `first`. -1: none
int WinPadIF::FindController(int want)
{
	if (want < 0)
		return -1;
	if (!xinputdll && (xinputdll = LoadLibraryA("xinput9_1_0.dll")) != 0)
		xinputgetstate = (XInputGetStateFn) GetProcAddress(xinputdll, "XInputGetState");

	XInputState state;
	int last = want == first ? 3 : want;
	for (int i = want == first ? 0 : want; i <= last; i++)
	{
		if (ReadController(i, &state))
			return i;
	}
	return -1;
}

bool WinPadIF::ReadController(int i, XInputState* state)
{
	memset(state, 0, sizeof(*state));
	return xinputgetstate && xinputgetstate(i, state) == ERROR_SUCCESS;
}

// The same for the winmm joysticks; also notes whether it has a POV hat
int WinPadIF::FindJoystick(int want)
{
	if (want < 0)
		return -1;
	int last = want == first ? int(joyGetNumDevs()) - 1 : want;
	for (int i = want == first ? 0 : want; i <= last; i++)
	{
		JOYCAPSA caps;
		if (joyGetDevCapsA(i, &caps, sizeof(caps)) == JOYERR_NOERROR)
		{
			hashat = (caps.wCaps & JOYCAPS_HASPOV) != 0;
			return i;
		}
	}
	return -1;
}

// ---------------------------------------------------------------------------
//	ジョイスティックの状態を更新
//	The PC-8801 has two buttons and M88 can use four: A, B, X and Y, or the joystick's first four
//
void IFCALL WinPadIF::GetState(PadState* d)
{
	uint direction = 0, button = 0;
	if (controller >= 0)
	{
		XInputState state;
		if (ReadController(controller, &state))
		{
			const int deadzone = 7849;		// the left stick's, from the XInput documentation
			direction = (state.buttons & 15) | StickDirection(state.thumblx, state.thumbly, deadzone);
			button = state.buttons >> 12;
		}
	}
	else if (joystick >= 0)
	{
		JOYINFOEX ji = { sizeof(ji), JOY_RETURNX | JOY_RETURNY | JOY_RETURNPOV | JOY_RETURNBUTTONS };
		if (joyGetPosEx(joystick, &ji) == JOYERR_NOERROR)
		{
			// the axes go from 0 to 65535 (down positive); halfway out counts
			direction = StickDirection(int(ji.dwXpos) - 32768, 32768 - int(ji.dwYpos), 16384);
			if (hashat)
				direction |= HatDirection(ji.dwPOV);
			button = ji.dwButtons & 15;
		}
	}
	d->direction = uint8(direction);
	d->button = uint8(button);
}
