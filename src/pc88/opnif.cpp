// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator
//	Copyright (C) cisc 1997, 1999.
// ---------------------------------------------------------------------------
//	$Id: opnif.cpp,v 1.24 2003/09/28 14:35:35 cisc Exp $

#include "headers.h"
#include "pc88/opnif.h"
#include "pc88/config.h"
#include "pc88/fmdll.h"
#include "misc.h"
#include "schedule.h"
#include "status.h"

#include "romeo/piccolo.h"

//#include "romeo/juliet.h"

#define LOGNAME "opnif"
#include "diag.h"

using namespace PC8801;

//OPNIF* OPNIF::romeo_user = 0;

#define ROMEO_JULIET		0

// ---------------------------------------------------------------------------
//	プリスケーラの設定値
//	static にするのは，FMGen の制限により，複数の OPN を異なるクロックに
//	することが出来ないため．
//
int OPNIF::prescaler = 0x2d;
char OPNIF::rhythmdir[260] = "";

void OPNIF::SetRhythmDir(const char* dir)
{
	strncpy_s(rhythmdir, sizeof(rhythmdir), dir ? dir : "", _TRUNCATE);
}

// ---------------------------------------------------------------------------
//	生成・破棄
//
OPNIF::OPNIF(const ID& id)
: Device(id), chip(0),piccolo(0)
{
	Log("Hello\n");
	scheduler = 0;
	soundcontrol = 0;
	opnamode = false;
	nextcount = 0;
	adpcmevent = 0;
	fmmixmode = true;
	imaskport = 0;

	delay = 100000;
	dll = 0;
	dllh = 0;
	dllplays = 0;
}

OPNIF::~OPNIF()
{
	Piccolo::DeleteInstance();
	Connect(0);
	if (dllh && dll->release)
		dll->release(dllh);
	dllh = 0;
}

// ---------------------------------------------------------------------------
//	m88-custom: an external FM DLL (INI FMGenDll) next to fmgen
//	Both get every register write. What the DLL plays is muted in fmgen by the channel mask; fmgen
//	plays the rest, and the timers and the status always come from it. With a real chip
//	(ROMEO/GIMIC) there's no DLL
//
enum					// SetChannelMask's bits
{
	chfm123 = 0x0007, chfm456 = 0x0038, chssg = 0x01c0, chadpcm = 0x0200, chrhythm = 0xfc00
};

void OPNIF::CreateDLL()
{
	static const struct { uint caps, channels; } parts[] =
	{
		{ FMDLL::cap_fm123, chfm123 },	{ FMDLL::cap_fm456, chfm456 },	{ FMDLL::cap_psg, chssg },
		{ FMDLL::cap_adpcm, chadpcm },	{ FMDLL::cap_rhythm, chrhythm },
	};

	dll = FMDLL::Get();
	if (!dll || !dll->getcaps(0))		// (none, or one that can't play anything now)
		return;
	if (!dll->create(&dllh, clock, 55467) || !dllh)
	{
		dllh = 0;						// a DLL with a single chip serves only the first unit
		return;
	}
	uint caps = dll->getcaps(dllh);
	for (int i = 0; i < int(sizeof(parts) / sizeof(parts[0])); i++)
	{
		if ((caps & parts[i].caps) == parts[i].caps)
			dllplays |= parts[i].channels;
	}
	SetChannelMask(0);

	const char* name = strrchr(dll->GetPath(), '\\');
	statusdisplay.Show(100, 5000, "FM DLL: %s", name ? name + 1 : dll->GetPath());
}

void OPNIF::SetChannelMask(uint ch)
{
	if (dllh && dll->setchannelmask)
		dll->setchannelmask(dllh, ch);
	opn.SetChannelMask(ch | dllplays);
}

// ---------------------------------------------------------------------------
//	初期化
//
bool OPNIF::Init(IOBus* b, int intrport, int io, Scheduler* s)
{
	bus = b;
	scheduler = s;
	portio = io;
	opn.SetIntr(bus, intrport);
	clock = baseclock;

	if (!opn.Init(clock, 8000, 0, rhythmdir[0] ? rhythmdir : 0))	// m88-custom: SetRhythmDir
		return false;
	prevtime = scheduler->GetTime();
	TimeEvent(1);
	
	piccolo = Piccolo::GetInstance();
	if (piccolo)
	{
		Log("asking piccolo to obtain YMF288 instance\n");
		if (piccolo->GetChip(PICCOLO_YMF288, &chip) >= 0)
		{
			Log(" success.\n");
			switch ( piccolo->IsDriverBased() ) {
			  case 1:
				statusdisplay.Show(100, 10000, "ROMEO/GIMIC: YMF288 enabled");
				opn.SetChannelMask(0xfdff);
				break;
			  case 2:
				statusdisplay.Show(100, 10000, "GIMIC: YM2608 enabled");
				opn.SetChannelMask(0xffff);
				break;
			  default:
			  case 0:
				statusdisplay.Show(100, 10000, "ROMEO_JULIET: YMF288 enabled");
				break;
			}
#ifdef USE_OPN
			clock = 4000000;
#else
			clock = 8000000;
#endif
		//	opn.Init(clock, 8000, 0);
		}
	}
	if (!chip)
		CreateDLL();				// m88-custom

	return true;
}

void OPNIF::SetIMask(uint port, uint bit)
{
	imaskport = port;
	imaskbit = bit;
}

// ---------------------------------------------------------------------------
//
//
bool IFCALL OPNIF::Connect(ISoundControl* c)
{
	if (soundcontrol) soundcontrol->Disconnect(this);
	soundcontrol = c;
	if (soundcontrol) soundcontrol->Connect(this);
	return true;
}

// ---------------------------------------------------------------------------
//	合成・再生レート設定
//
bool IFCALL OPNIF::SetRate(uint rate)
{
	opn.SetReg(prescaler, 0);
	opn.SetRate(clock, rate, fmmixmode);
	if (dllh)
	{
		dll->setreg(dllh, prescaler, 0);
		dll->setrate(dllh, clock, rate);
	}
	currentrate = rate;
	return true;
}

// ---------------------------------------------------------------------------
//	FM 音源の合成モードを設定
//
void OPNIF::SetFMMixMode(bool mm)
{
	fmmixmode = mm;
	SetRate(currentrate);
}

// ---------------------------------------------------------------------------
//	合成
//
void IFCALL OPNIF::Mix(int32* dest, int nsamples)
{
	if (enable)
	{
		opn.Mix(dest, nsamples);
		if (dllh)
			dll->getpcm(dllh, dest, nsamples);
	}
}

// ---------------------------------------------------------------------------
//	音量設定
//
static inline int ConvertVolume(int volume)
{
	return volume > -40 ? volume : -200;
}

void OPNIF::SetVolume(const Config* config)
{
	opn.SetVolumeFM(ConvertVolume(config->volfm));
	opn.SetVolumePSG(ConvertVolume(config->volssg));
#ifndef USE_OPN
	opn.SetVolumeADPCM(ConvertVolume(config->voladpcm));
	opn.SetVolumeRhythmTotal(ConvertVolume(config->volrhythm));
	opn.SetVolumeRhythm(0, ConvertVolume(config->volbd));
	opn.SetVolumeRhythm(1, ConvertVolume(config->volsd));
	opn.SetVolumeRhythm(2, ConvertVolume(config->voltop));
	opn.SetVolumeRhythm(3, ConvertVolume(config->volhh));
	opn.SetVolumeRhythm(4, ConvertVolume(config->voltom));
	opn.SetVolumeRhythm(5, ConvertVolume(config->volrim));
#endif
	if (dllh)
		SetDLLVolume(config);		// m88-custom

	if (chip)
	{
		delay = config->romeolatency * 1000;
	}
}

//	m88-custom: the same for the DLL. Only what it plays: the rest of it isn't heard
//
void OPNIF::SetDLLVolume(const Config* config)
{
	if ((dllplays & (chfm123 | chfm456)) && dll->setvolfm)
		dll->setvolfm(dllh, ConvertVolume(config->volfm));
	if ((dllplays & chssg) && dll->setvolpsg)
		dll->setvolpsg(dllh, ConvertVolume(config->volssg));
	if ((dllplays & chadpcm) && dll->setvoladpcm)
		dll->setvoladpcm(dllh, ConvertVolume(config->voladpcm));
	if ((dllplays & chrhythm) && dll->setvolrhythmtotal)
		dll->setvolrhythmtotal(dllh, ConvertVolume(config->volrhythm));
	if ((dllplays & chrhythm) && dll->setvolrhythm)
	{
		// bass drum, snare, top cymbal, hi-hat, tom, rim shot: the order of the chip's rhythm registers
		const int drum[6] = { config->volbd, config->volsd, config->voltop, config->volhh, config->voltom, config->volrim };
		for (int i = 0; i < 6; i++)
			dll->setvolrhythm(dllh, i, ConvertVolume(drum[i]));
	}
}

// ---------------------------------------------------------------------------
//	Reset
//
// ---------------------------------------------------------------------------
//	電源の入れ直し (M88gn): ADPCM の RAM を起動時の値 (0) にする
//
void OPNIF::ClearADPCMRAM()
{
	uint8* buf = opn.GetADPCMBuffer();
	if (buf)
		memset(buf, 0, 0x40000);
	if (dllh && dll->getadpcmbuf)
	{
		buf = dll->getadpcmbuf(dllh);
		if (buf)
			memset(buf, 0, 0x40000);
	}
}

// ---------------------------------------------------------------------------
//	Reset
//
void IOCALL OPNIF::Reset(uint, uint)
{
	memset(regs, 0, sizeof(regs));
	
	regs[0x29] = 0x1f;
	regs[0x110] = 0x1c;
	for (int i=0; i<3; i++)
		regs[0xb4+i] = regs[0x1b4+i] = 0xc0;
	
	opn.Reset();
	opn.SetIntrMask(true);
	prescaler = 0x2d;
	if (dllh && dll->reset)
		dll->reset(dllh);

	if (chip)
		chip->Reset(opnamode);
}

// ---------------------------------------------------------------------------
//	割り込み
//
void OPNIF::OPNUnit::Intr(bool flag)
{
	bool prev = intrpending && intrenabled && bus;
	intrpending = flag;
	LOG3("OPN     :Interrupt %d %d %d\n", intrpending, intrenabled, !prev);
	if (intrpending && intrenabled && bus && !prev)
	{
		bus->Out(pintr, true);
	}
}

// ---------------------------------------------------------------------------
//	割り込み許可？
//
inline void OPNIF::OPNUnit::SetIntrMask(bool en)
{
	bool prev = intrpending && intrenabled && bus;
	intrenabled = en;
	if (intrpending && intrenabled && bus && !prev)
		bus->Out(pintr, true);
}

void OPNIF::SetIntrMask(uint port, uint intrmask)
{
//	LOG2("Intr enabled (%.2x)[%.2x]\n", a, intrmask);
	if (port == imaskport)
	{
		opn.SetIntrMask(!(imaskbit & intrmask));
	}
}

// ---------------------------------------------------------------------------
//	SetRegisterIndex
//
void IOCALL OPNIF::SetIndex0(uint a, uint data)
{
//	LOG2("Index0[%.2x] = %.2x\n", a, data);
	index0 = data;
	if (enable && (data & 0xfc) == 0x2c)
	{
		regs[0x2f] = 1;
		prescaler = data;
		opn.SetReg(data, 0);
		DllSetReg(data, 0);
	}
}

void IOCALL OPNIF::SetIndex1(uint a, uint data)
{
//	LOG2("Index1[%.2x] = %.2x\n", a, data);
	index1 = data1 = data;
}

// ---------------------------------------------------------------------------
//
//
inline uint OPNIF::ChipTime()
{
	return basetime + (scheduler->GetTime() - basetick) * 10 + delay;
}

// ---------------------------------------------------------------------------
//	WriteRegister
//
void IOCALL OPNIF::WriteData0(uint a, uint data)
{
//	LOG2("Write0[%.2x] = %.2x\n", a, data);
	if (enable)
	{
		LOG3("%.8x:OPN[0%.2x] = %.2x\n", scheduler->GetTime(), index0, data);
		TimeEvent(0);
		
		if (!opnamode)
		{
			if ((index0 & 0xf0) == 0x10) return;
			if (index0 == 0x22) data = 0;
			if (index0 == 0x28 && (data & 4)) return;
			if (index0 == 0x29) data = 3;
			if (index0 >= 0xb4) data = 0xc0;
		}
		regs[index0] = data;
		opn.SetReg(index0, data);
		DllSetReg(index0, data);
#if ROMEO_JULIET
		if (ROMEOEnabled())
			juliet_YMF288A(index0, data);
#endif
		if (chip && index0 != 0x20)
			chip->SetReg(ChipTime(), index0, data);
		
		if (index0 == 0x27)
		{
			UpdateTimer();
		}
	}
}

void IOCALL OPNIF::WriteData1(uint a, uint data)
{
//	LOG2("Write1[%.2x] = %.2x\n", a, data);
#ifndef USE_OPN
	if (enable && opnamode)
	{
		LOG3("%.8x:OPN[1%.2x] = %.2x\n", scheduler->GetTime(), index1, data);
		if (index1 != 0x08 && index1 != 0x10)
			TimeEvent(0);
		data1 = data;
		regs[0x100 | index1] = data;
		opn.SetReg(0x100 | index1, data);
		DllSetReg(0x100 | index1, data);
		if (index1 == 0x00)
			CheckADPCMEvent();		// m88-custom: START / RESET
		
		if (chip)
			chip->SetReg(ChipTime(), 0x100 | index1, data);
	}
#endif
}

// ---------------------------------------------------------------------------
//	ReadRegister
//
uint IOCALL OPNIF::ReadData0(uint a)
{
	uint ret;
	if (!enable)
		ret = 0xff;
	else if ((index0 & 0xfe) == 0x0e && !(opn.GetReg(7) & (0x40 << (index0 & 1))))
		ret = bus->In(portio + (index0 & 1));	// m88-custom: the pins only while the port is an input (7 bit 6/7);
												// an output reads back what was written, as the YM2203 and ymfm do
	else if (index0 == 0xff && !opnamode)
		ret = 0;
	else
		ret = opn.GetReg(index0);
//	LOG2("Read0 [%.2x] = %.2x\n", a, ret);
	return ret;
}

uint IOCALL OPNIF::ReadData1(uint a)
{
	uint ret = 0xff;
#ifndef USE_OPN
	if (enable && opnamode)
	{
		if (index1 == 0x08)
			ret = opn.GetReg(0x100 | index1);
		else
			ret = data1;
	}
//	LOG3("Read1 [%.2x] = %.2x  (d1:%.2x)\n", a, ret, data1);
#endif
	return ret;
}

// ---------------------------------------------------------------------------
//	ReadStatus
//
uint IOCALL OPNIF::ReadStatus(uint a)
{
	uint ret = enable ? opn.ReadStatus() : 0xff;
//	LOG2("status[%.2x] = %.2x\n", a, ret);
	return ret;
}

uint IOCALL OPNIF::ReadStatusEx(uint a)
{
	// m88-custom: EOS and the "playing" bit change as fmgen synthesizes; bring it up to now
	if (enable && opnamode && soundcontrol)
		soundcontrol->Update(this);
	uint ret = enable && opnamode ? opn.ReadStatusEx() : 0xff;
//	LOG2("statex[%.2x] = %.2x\n", a, ret);
	return ret;
}

// ---------------------------------------------------------------------------
//	タイマー更新
//
void OPNIF::UpdateTimer()
{
	scheduler->DelEvent(this);
	adpcmevent = 0;			// m88-custom: DelEvent(this) took it too
	nextcount = opn.GetNextEvent();
	if (nextcount)
	{
		nextcount = (nextcount+9) / 10;
		scheduler->AddEvent(nextcount, this, STATIC_CAST(TimeFunc, &OPNIF::TimeEvent), 1);
	}
	CheckADPCMEvent();
}

// ---------------------------------------------------------------------------
//	m88-custom: while ADPCM plays, synthesize every adpcmtick so EOS (and its interrupt)
//	comes on time even if the CPU doesn't touch the OPNA
//
void OPNIF::CheckADPCMEvent()
{
#ifndef USE_OPN
	bool want = enable && opnamode && soundcontrol && opn.IsADPCMPlaying();
#else
	bool want = false;
#endif
	if (want && !adpcmevent)
		adpcmevent = scheduler->AddEvent(adpcmtick, this, STATIC_CAST(TimeFunc, &OPNIF::ADPCMTick), 0, true);
	else if (!want && adpcmevent)
	{
		scheduler->DelEvent(adpcmevent);
		adpcmevent = 0;
	}
}

void IOCALL OPNIF::ADPCMTick(uint)
{
	if (soundcontrol)
		soundcontrol->Update(this);
	CheckADPCMEvent();		// stops when the playback has ended
}

// ---------------------------------------------------------------------------
//	タイマー
//
void IOCALL OPNIF::TimeEvent(uint e)
{
	int currenttime = scheduler->GetTime();
	int diff = currenttime - prevtime;
	prevtime = currenttime;

	if (enable)
	{
		LOG3("%.8x:TimeEvent(%d) : diff:%d\n", currenttime, e, diff);
		
		if (soundcontrol)
			soundcontrol->Update(this);
		if (dllh && dll->updatetimer)
			dll->updatetimer(dllh, diff * 10);
		if (opn.Count(diff * 10) || e)
			UpdateTimer();
	}
}

// ---------------------------------------------------------------------------
//	状態のサイズ
//
uint IFCALL OPNIF::GetStatusSize()
{
	if (enable)
		return sizeof(Status) + (opnamode ? 0x40000 : 0);
	else
		return 0;
}

// ---------------------------------------------------------------------------
//	状態保存
//
bool IFCALL OPNIF::SaveStatus(uint8* s)
{
	Status* st = (Status*) s;
	st->rev = ssrev;
	st->i0 = index0;
	st->i1 = index1;
	st->d0 = 0;
	st->d1 = data1;
	st->is = opn.IntrStat();
	memcpy(st->regs, regs, 0x200);
#ifndef USE_OPN
	if (opnamode)
		memcpy(s + sizeof(Status), opn.GetADPCMBuffer(), 0x40000);
#endif
	return true;
}

// ---------------------------------------------------------------------------
//	状態復帰
//
bool IFCALL OPNIF::LoadStatus(const uint8* s)
{
	const Status* st = (const Status*) s;
	if (st->rev != ssrev)
		return false;

	prevtime = scheduler->GetTime();
	
	int i;
	for (i=8; i<=0x0a; i++)
		opn.SetReg(i, 0), DllSetReg(i, 0);
	for (i=0x40; i<0x4f; i++)
	{
		opn.SetReg(i, 0x7f), opn.SetReg(i+0x100, 0x7f);
		DllSetReg(i, 0x7f), DllSetReg(i+0x100, 0x7f);
	}

	for (i=0; i<0x10; i++)
		SetIndex0(0, i), WriteData0(0, st->regs[i]);

	opn.SetReg(0x10, 0xdf);
	DllSetReg(0x10, 0xdf);
	
	for (i=11; i<0x28; i++)
		SetIndex0(0, i), WriteData0(0, st->regs[i]);

	SetIndex0(0, 0x29), WriteData0(0, st->regs[0x29]);
	
	for (i=0x30; i<0xa0; i++)
	{
		index0 = i, WriteData0(0, st->regs[i]);
		index1 = i, WriteData1(0, st->regs[i+0x100]);
	}
	for (i=0xb0; i<0xb7; i++)
	{
		index0 = i, WriteData0(0, st->regs[i]);
		index1 = i, WriteData1(0, st->regs[i+0x100]);
	}
	for (i=0; i<3; i++)
	{
		index0 = 0xa4 + i, WriteData0(0, st->regs[0xa4 + i]);
		index0 = 0xa0 + i, WriteData0(0, st->regs[0xa0 + i]);
		index0 = 0xac + i, WriteData0(0, st->regs[0xac + i]);
		index0 = 0xa8 + i, WriteData0(0, st->regs[0xa8 + i]);
		index1 = 0xa4 + i, WriteData1(0, st->regs[0x1a4 + i]);
		index1 = 0xa0 + i, WriteData1(0, st->regs[0x1a0 + i]);
		index1 = 0xac + i, WriteData1(0, st->regs[0x1ac + i]);
		index1 = 0xa8 + i, WriteData1(0, st->regs[0x1a8 + i]);
	}		
	for (index1=0x00; index1<0x08; index1++)
		WriteData1(0, st->regs[0x100 | index1]);
	for (index1=0x09; index1<0x0e; index1++)
		WriteData1(0, st->regs[0x100 | index1]);

	opn.SetIntrMask(!!(st->is & 1));
	opn.Intr(!!(st->is & 2));
	index0 = st->i0;
	index1 = st->i1;
	data1  = st->d1;

#ifndef USE_OPN
	if (opnamode)
	{
		memcpy(opn.GetADPCMBuffer(), s + sizeof(Status), 0x40000);
		if (dllh && dll->setadpcmbuf)
			dll->setadpcmbuf(dllh, opn.GetADPCMBuffer(), 0x40000);
		else if (dllh && dll->getadpcmbuf && dll->getadpcmbuf(dllh))
			memcpy(dll->getadpcmbuf(dllh), s + sizeof(Status), 0x40000);
	}
#endif
	UpdateTimer();
	return true;
}


// ---------------------------------------------------------------------------
//	カウンタを同期
//
void IOCALL OPNIF::Sync(uint, uint)
{
	if (chip)
	{
		basetime = piccolo->GetCurrentTime();
		basetick = scheduler->GetTime(); 
	}
}

// ---------------------------------------------------------------------------
//	device description
//
const Device::Descriptor OPNIF::descriptor = { indef, outdef };

const Device::OutFuncPtr OPNIF::outdef[] = 
{
	STATIC_CAST(Device::OutFuncPtr, &Reset),
	STATIC_CAST(Device::OutFuncPtr, &SetIndex0),
	STATIC_CAST(Device::OutFuncPtr, &SetIndex1),
	STATIC_CAST(Device::OutFuncPtr, &WriteData0),
	STATIC_CAST(Device::OutFuncPtr, &WriteData1),
	STATIC_CAST(Device::OutFuncPtr, &SetIntrMask),
	STATIC_CAST(Device::OutFuncPtr, &Sync),
};

const Device::InFuncPtr OPNIF::indef[] = 
{
	STATIC_CAST(Device::InFuncPtr, &ReadStatus),
	STATIC_CAST(Device::InFuncPtr, &ReadStatusEx),
	STATIC_CAST(Device::InFuncPtr, &ReadData0),
	STATIC_CAST(Device::InFuncPtr, &ReadData1),
};


// ---------------------------------------------------------------------------
//	m88-custom: the chip as Extra -> Sound meter shows it. Called from the UI thread while the
//	chip plays: it only reads plain values, and a value caught halfway through a change only
//	draws one frame of the meters wrong
//
void OPNIF::GetMeter(Meter* m)
{
	memset(m, 0, sizeof(*m));
	opn.GetMeter(m);
	m->opna = opnamode;
	// SSG, from the registers M88 keeps
	for (int i = 0; i < 3; i++)
	{
		Meter::SSG& s = m->ssg[i];
		s.tone = !(regs[7] & (1 << i));
		s.noise = !(regs[7] & (8 << i));
		s.env = (regs[8 + i] & 0x10) != 0;
		s.vol = regs[8 + i] & 15;
		s.period = regs[i * 2] | (regs[i * 2 + 1] & 15) << 8;
	}
	// the FM algorithm of each channel (which operators are carriers) is in B0h-B2h / 1B0h-1B2h
	for (int c = 0; c < 6; c++)
	{
		uint algo = regs[c < 3 ? 0xb0 + c : 0x1b0 + c - 3] & 7;
		static const uint8 carriers[8] = { 8, 8, 8, 8, 10, 14, 14, 15 };	// op[0]-op[3] are slots 1-4
		Meter::FM& f = m->fm[c];
		f.on = false, f.att = 1023;
		if (c >= 3 && !(opnamode && (regs[0x29] & 0x80)))
			continue;
		for (int o = 0; o < 4; o++)
		{
			if (carriers[algo] & (1 << o))
				f.att = Min(f.att, opn.ch[c].op[o].EGOut() >> 3);
		}
		f.on = f.att < 1023;
	}
}

void OPNIF::OPNUnit::GetMeter(Meter* m)
{
	for (int c = 0; c < 6; c++)
		m->fm[c].fnum = fnum[c] & 0x7ff, m->fm[c].block = (fnum[c] >> 11) & 7;
	for (int i = 0; i < 6; i++)
		m->rhythm[i].on = GetRhythmMeter(i, &m->rhythm[i].amp, &m->rhythm[i].att);
	m->adpcm = adpcmplay;
	m->adpcmlevel = adpcmlevel;
	m->deltan = deltan;
}
