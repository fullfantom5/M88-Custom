// ---------------------------------------------------------------------------
//	M88 - PC88 emulator
//	Copyright (c) cisc 1998, 1999.
// ---------------------------------------------------------------------------
//	PC88 Keyboard Interface Emulation for Win32/106 key (Rev. 3)
// ---------------------------------------------------------------------------
//	$Id: WinKeyIF.h,v 1.3 1999/10/10 01:47:20 cisc Exp $

#pragma once

#include "device.h"
#include "CritSect.h"
#include "romaji.h"
#include <vector>

// ---------------------------------------------------------------------------
namespace PC8801
{

class Config;

class WinKeyIF : public Device
{
public:
	enum
	{
		reset = 0, vsync,
		in = 0,
	};

public:
	WinKeyIF();
	~WinKeyIF();
	bool Init(HWND);
	void ApplyConfig(const Config* config);

	uint IOCALL In(uint port);
	void IOCALL VSync(uint, uint data);
	void IOCALL Reset(uint=0, uint=0);
	
	void Activate(bool);
	void Disable(bool);
	void KeyDown(uint, uint32);
	void KeyUp(uint, uint32);
	// m88-custom: XRollKey 0 swaps the extended (dedicated) Page Up and Page Down, as M88 kai does
	// m88-custom: ChangeKey (M88 kai) sends the key code through keycode.cfg first, before anything else looks at it
	uint MapKey(uint vkcode) const { return changekey && keymaploaded ? keymap[vkcode & 0xff] : vkcode; }
	uint RollKey(uint keyindex) const
	{
		if (swaproll && (keyindex == (VK_PRIOR | 0x100) || keyindex == (VK_NEXT | 0x100)))
			return keyindex ^ (VK_PRIOR ^ VK_NEXT);
		return keyindex;
	}
	// m88-custom: F12 as CapsLock (M88 kai F12Type 4) flips the PC-8801's CAPS against the PC's Caps Lock
	bool ToggleCaps() { capsflip = !capsflip; return capsflip; }
	// m88-custom: Input -> Caps lock / Kana lock (M88 kai) hold CAPS / KANA locked whatever the PC's lock keys say
	bool CapsOn() const { return (((keyboard[VK_CAPITAL] & 1) != 0) != capsflip) || capslock; }
	bool KanaOn() const { return (((keyboard[VK_SCROLL] & 1) != 0) != kanaflip) || kanalock; }
	bool ToggleCapsLock() { capslock = !capslock; return capslock; }
	bool ToggleKanaLock() { kanalock = !kanalock; return kanalock; }
	// m88-custom: Extra -> Quick buttons: CAPS / KANA the other way from how the machine sees them now.
	// It lets go of Input's lock, then, if that isn't enough, flips them against the PC's lock key (as F12
	// as CapsLock does)
	void FlipCaps() { bool want = !CapsOn(); capslock = false; if (CapsOn() != want) capsflip = !capsflip; }
	void FlipKana() { bool want = !KanaOn(); kanalock = false; if (KanaOn() != want) kanaflip = !kanaflip; }
	// m88-custom: GRPH held by a click, shared by the Software keyboard and Extra -> Quick buttons.
	// Once: until the Software keyboard's next key; locked: until it's clicked again
	enum { grph_off = 0, grph_once, grph_lock };
	int GrphHeld() const { return grphheld; }
	void HoldGrph(int h) { grphheld = h; }
	// m88-custom: the locks and the held GRPH as the machine reads them (a port's bits, 1 = down). They count while
	// M88's window isn't the active one too, as the Software keyboard's keys do
	uint8 LockBits(uint port) const
	{
		if (port == 8)
			return uint8((KanaOn() || romajion ? 0x20 : 0) | (grphheld ? 0x10 : 0));
		return port == 10 && CapsOn() ? 0x80 : 0;
	}
	bool CapsLocked() const { return capslock; }
	bool KanaLocked() const { return kanalock; }
	// m88-custom: keycode.cfg (M88 kai ChangeKey) was found in M88's folder and read
	bool HasKeyMap() const { return keymaploaded; }
	// m88-custom: Romaji input (M88 kai). Letters typed become the PC-8801 keys of the same kana, one key
	// every delay + 2 frames, and KANA reads as locked. Called from the UI thread
	void SetRomaji(bool on, int delay);
	bool RomajiOn() const { return romajion; }

	// ソフトウェアキーボード
	void SetSoftKeys(const uint8* keys);	// 押しているキー (ポート 0～15 のビット。1 = 押している)
	void GetMatrix(uint8* keys);
	// API (M88gn): キーの注入。並べた順に VSync ごとに進める (tap は frames の間押して離し、1 フレーム空ける)
	struct ApiKeyEvent
	{
		enum { down = 0, up = 1, tap = 2, wait = 3 };
		int type;
		uint8 bits[16];
		int frames;
	};
	void ApiQueue(const std::vector<ApiKeyEvent>& ev);
	void ApiClear();						// 全部離し、まだ進めていないものも捨てる
	bool ApiBusy();							// まだ進めていないものがある			// PC-8801 に見えているキー (ポート 0～15。1 = 押している)

	const Descriptor* IFCALL GetDesc() const { return &descriptor; }

private:
	enum KeyState
	{
		locked = 1,
		down   = 2,
		downex = 4,
	};
	enum KeyFlags
	{
		none = 0, lock, nex, ext, arrowten, keyb, noarrowten, noarrowtenex, 
		pc80sft, pc80key,
	};
	struct Key
	{
		uint8 k, f;
	};

	uint GetKey(const Key* key);
	void LoadKeyMap();						// m88-custom: keycode.cfg
	uint ReadPort(uint port);				// パソコンのキーボードから求めたポートの値 (0 = 押している)
	void UpdateBurstCut();					// Burst mode・全力駆動: 長く押したキーを離したことにする (M88gn)

	static const Key KeyTable98[16 * 8][8];
	static const Key KeyTable106[16 * 8][8];
	static const Key KeyTable101[16 * 8][8];

	const Key* keytable;
	int keyboardtype;
	bool active;
	bool disable;
	bool usearrow;
	bool changekey;			// m88-custom: ChangeKey is on (M88 kai)
	bool keymaploaded;		// m88-custom: keymap holds keycode.cfg
	uint8 keymap[256];		// m88-custom: keycode.cfg: byte n is the key code that key code n becomes
	bool swaproll;			// m88-custom: XRollKey 0 swaps the PC's Page Up and Page Down (not keypad 9 / 3)
	bool pc80mode;
	HWND hwnd;
	HANDLE hevent;
	uint basicmode;
	int keyport[16];
	uint8 keyboard[256];
	uint8 keystate[512];
	LONG shiftuptime;					// 最後に Shift が離されたときのメッセージの時刻
	bool shiftupvalid;
	volatile uint8 softkey[16];
	volatile bool capslock, kanalock;	// m88-custom: Caps lock / Kana lock from the menu (M88 kai), not kept in M88.ini
	volatile bool capsflip;				// m88-custom: CAPS is the opposite of the PC's Caps Lock
	volatile bool kanaflip;				// m88-custom: KANA is the opposite of the PC's Scroll Lock (Quick buttons)
	volatile int grphheld;				// m88-custom: GRPH held by a click (grph_*)
	// API (M88gn)
	void ApiStep();
	CriticalSection apics;
	std::vector<ApiKeyEvent> apiqueue;
	uint8 apihold[16], apitap[16];
	volatile uint8 apikey[16];			// API で押しているキー (apihold | apitap)
	bool apitapstarted;
	int apilead;				// down・up の後、次の tap を押し始めるまでのフレーム数 (M88gn)
	int apiremain;			// ソフトウェアキーボードで押しているキー (1 = 押している)

	// Burst mode・全力駆動 (M88gn)。エミュレーターの中の時間が実時間より速く進むので、
	// キーを普通に押しただけでも PC-8801 からは長く押したように見え、キーリピートで同じ文字が大量に入る。
	// 押してから burstholdframes フレーム (エミュレーターの中の時間) たったキーは、指を離すまで離したことにする
	enum { burstholdframes = 6 };
	volatile bool burst;
	uint8 heldframes[16][8];			// 押し続けているフレームの数
	volatile uint8 burstcut[16];		// 離したことにしているキー (1 = 離したことにする)

	// m88-custom: Romaji input (M88 kai). KeyDown (UI thread) queues keys and VSync (emulation thread) types them.
	// A queue entry is a PC-8801 key (romajikana + matrix position, Romaji::keyshift for SHIFT with it) or a key
	// typed on the PC (its keystate index) that waits for the kana before it
	enum { romajikana = 0x1000 };
	bool RomajiKeyDown(uint keyindex, uint32 keydata);
	void RomajiStep();
	void RomajiClear();
	Romaji romaji;
	CriticalSection romajics;
	volatile bool romajion;
	int romajidelay;					// frames a key is held past the first (RomajiOutputDelayTime, 1-10)
	enum { romajiqsize = 256 };
	int romajiq[romajiqsize];			// a ring: romajiqcount entries from romajiqhead (a key typed past a full one is lost)
	int romajiqhead, romajiqcount;
	void RomajiPush(int e) { if (romajiqcount < romajiqsize) romajiq[(romajiqhead + romajiqcount++) % romajiqsize] = e; }
	bool romajipressed;					// the queue's first key is down
	bool romajiup;						// its key went up this frame: a key typed now waits a frame, so the PC-8801 sees all keys up between
	int romajileft;						// frames before it goes up
	int romajicur;						// that key
	volatile uint8 romajikey[16];		// PC-8801 keys down for Romaji input (1 = down)
	bool physdown[512];					// keys down on the PC while Romaji input is on (keystate index)

private:
	static const Descriptor descriptor;
	static const InFuncPtr  indef[];
	static const OutFuncPtr outdef[];
};

}

