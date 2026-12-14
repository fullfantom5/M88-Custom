// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator
//	Copyright (C) cisc 1997, 1999.
// ---------------------------------------------------------------------------
//	$Id: opnif.h,v 1.19 2003/09/28 14:35:35 cisc Exp $

#pragma once

#include "device.h"
#include "opna.h"
#include "fmdll.h"
#include "schedule.h"

// ---------------------------------------------------------------------------

class PC88;
class Scheduler;
class Piccolo;
class PiccoloChip;

//#define USE_OPN

namespace PC8801
{
class Config;
// ---------------------------------------------------------------------------
//	88 用の OPN Unit
//
class OPNIF : public Device, public ISoundSource
{
public:
	enum IDFunc
	{
		reset=0, setindex0, setindex1, writedata0, writedata1, setintrmask, sync,
		readstatus=0, readstatusex, readdata0, readdata1,
	};
	enum
	{
#ifdef USE_OPN
		baseclock = 3993600,
#else
		baseclock = 7987200,
#endif
	};

public:
	OPNIF(const ID& id);
	~OPNIF();
	
	bool Init(IOBus* bus, int intrport, int io, Scheduler* s);
	void SetIMask(uint port, uint bit);
	// m88-custom: the folder (ending in \) the 2608_*.wav rhythm samples are read from; "" = the current folder
	static void SetRhythmDir(const char* dir);
	
	bool IFCALL Connect(ISoundControl* c);
	bool IFCALL SetRate(uint rate);
	void IFCALL Mix(int32* buffer, int nsamples);
	
	void SetVolume(const Config* config);
	void ClearADPCMRAM();			// 電源の入れ直し (M88gn): ADPCM の RAM を起動時の値 (0) に
	void SetFMMixMode(bool);
	
	uint IFCALL GetStatusSize();
	bool IFCALL SaveStatus(uint8* status);
	bool IFCALL LoadStatus(const uint8* status);
	
	void Enable(bool en) { enable = en; }
	void SetOPNMode(bool _opna) { opnamode = _opna; }
	const uint8* GetRegs() { return regs; }
	void SetChannelMask(uint ch);	// m88-custom: also tells the FM DLL (opnif.cpp)

	// m88-custom: the chip as Extra -> Sound meter shows it, read from the UI thread while it plays (a
	// snapshot of plain values, good enough to draw)
	struct Meter
	{
		bool opna;			// the OPNA's channels 4-6, rhythm and ADPCM are in use (else an OPN: FM 1-3 and SSG)
		struct FM { bool on; int att; uint fnum, block; } fm[6];	// att: the loudest carrier's EG + TL (0 loudest - 1023 silent, 0.09375 dB a step)
		struct SSG { bool tone, noise, env; uint vol, period; } ssg[3];	// vol 0-15; period in 1/124800 s
		struct Rhythm { bool on; int amp; int att; } rhythm[6];	// amp: the sample's peak around where it plays (0-32767); att 0.75 dB a step
		bool adpcm; uint adpcmlevel, deltan;	// ADPCM playing, its level (0-255) and delta-N (65536 = 55.5 kHz)
	};
	void GetMeter(Meter* m);
	
	void IOCALL SetIntrMask(uint, uint intrmask);
	void IOCALL Reset		(uint=0, uint=0);
	void IOCALL SetIndex0	(uint, uint data);
	void IOCALL SetIndex1	(uint, uint data);
	void IOCALL WriteData0	(uint, uint data);
	void IOCALL WriteData1	(uint, uint data);
	uint IOCALL ReadData0	(uint);
	uint IOCALL ReadData1	(uint);
	uint IOCALL ReadStatus	(uint);
	uint IOCALL ReadStatusEx(uint);
	void IOCALL Sync		(uint, uint);
	
	const Descriptor* IFCALL GetDesc() const { return &descriptor; }

private:
	class OPNUnit : 
#ifndef USE_OPN
	public FM::OPNA
#else
	public FM::OPN
#endif
	{
	public:
		OPNUnit() : bus(0) {}
		~OPNUnit() {}
		void Intr(bool f);
		void SetIntr(IOBus* b, int p) { bus = b, pintr = p; }
		void SetIntrMask(bool e);
		uint IntrStat() { return (intrenabled ? 1 : 0) | (intrpending ? 2 : 0); }
		void GetMeter(Meter* m);	// m88-custom

	private:
		IOBus* bus;
		int pintr;
		bool intrenabled;
		bool intrpending;

		friend class OPNIF;
	};

	enum
	{
		ssrev = 3,
	};
	struct Status
	{
		uint8 rev;
		uint8 i0, i1, d0, d1;
		uint8 is;
		uint8 regs[0x200];
	};

private:
	void UpdateTimer();
	void IOCALL TimeEvent(uint);
	// m88-custom: fmgen sets the ADPCM's EOS and "playing" flags while it synthesizes, so the
	// synthesis is brought up to now before the extended status is read, and every adpcmtick
	// while ADPCM plays (for the EOS interrupt). M88 kai's ENHANCED bit 7 did this always
	enum { adpcmtick = 50 };		// 0.5 ms
	void CheckADPCMEvent();
	void IOCALL ADPCMTick(uint);
	Scheduler::Event* adpcmevent;

	// m88-custom: external FM DLL (FMGenDll, fmdll.h)
	void CreateDLL();
	void SetDLLVolume(const Config* config);
	void DllSetReg(uint addr, uint data) { if (dllh) dll->setreg(dllh, addr, data); }
	FMDLL* dll;
	void* dllh;
	uint dllplays;					// the channels the DLL plays, as a SetChannelMask mask
	uint ChipTime();
#if 0
	bool ROMEOInit();
	bool ROMEOEnabled() { return romeo_user == this; }
#endif 
	OPNUnit opn;
	Piccolo* piccolo;
	PiccoloChip* chip;
	ISoundControl* soundcontrol;
	IOBus* bus;
	Scheduler* scheduler;
	int32 nextcount;
	uint imaskport;
	int imaskbit;
	int prevtime;
	int portio;
	uint currentrate;
	bool fmmixmode;

	uint32 basetime;
	uint32 basetick;
	uint clock;

	bool opnamode;
	bool enable;
	
	uint index0;
	uint index1;
	uint data1;

	int delay;
	
	uint8 regs[0x200];

	static int prescaler;
	static char rhythmdir[260];		// m88-custom (SetRhythmDir)

//	static OPNIF* romeo_user;

	static const Descriptor descriptor;
	static const InFuncPtr  indef[];
	static const OutFuncPtr outdef[];
};



}

