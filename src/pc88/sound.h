// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator
//	Copyright (C) cisc 1997, 2001.
// ---------------------------------------------------------------------------
//	$Id: sound.h,v 1.28 2003/05/12 22:26:35 cisc Exp $

#pragma once

#include "device.h"
#include "sndbuf2.h"
#include "srcbuf.h"
#include "lpf.h"

// ---------------------------------------------------------------------------

class PC88;
class Scheduler;

namespace PC8801
{
class Sound;
class Config;

class Sound 
: public Device, public ISoundControl, protected SoundSourceL
{
public:
	Sound();
	~Sound();
	
	bool Init(PC88* pc, uint rate, int bufsize);
	void Cleanup();	
	
	void ApplyConfig(const Config* config);
	// m88-custom: mute, kept apart from the master volume (which stays as set): while it's on, nothing is heard
	void SetMute(bool on) { muted = on; UpdateGain(); }
	bool IsMuted() const { return muted; }
	void SetMasterVolume(int db);			// 全体の音量 (dB。-40 以下で消音)
	void SetNoMaster(ISoundSource* src);	// この音源には全体の音量を掛けない (つないだ後に呼ぶ)
	bool SetRate(uint rate, int bufsize);
	// 合成した音を受け取る関数 (M88gn。録画。エミュレーションのスレッドから、合成のレートの 32bit ステレオ)
	void SetCapture(void (*cb)(void* ctx, const int32* s, int samples, int rate), void* ctx) { capturecb = cb; capturectx = ctx; }

	void IOCALL UpdateCounter(uint);
	
	bool IFCALL Connect(ISoundSource* src);
	bool IFCALL Disconnect(ISoundSource* src);
	bool IFCALL Update(ISoundSource* src=0);
	int  IFCALL GetSubsampleTime(ISoundSource* src);

	// m88-custom: the sound sources, for the Overview window: the add-on module a source's code is in
	// ("" for M88's own), and how long ago its output last changed (~0u if it never has)
	struct SourceInfo { ISoundSource* ss; char module[32]; uint idlems; int peak; };	// peak: its output's recent peak (0-32767ish, falls away to a tenth in about 1/3 s)
	int GetSources(SourceInfo* info, int max);
	// m88-custom: the latest n (up to scopesize) samples of the mix, mono, before the drive sounds are added
	// (for Extra -> Sound meter's spectrum). Returns the mixing rate. pos, if given, gets how many samples
	// have been mixed so far (it wraps), so a reader can tell new samples from ones it has seen
	enum { scopesize = 4096 };
	int GetScope(int16* dest, int n, uint* pos = 0);

	void FillWhenEmpty(bool f) { soundbuf.FillWhenEmpty(f); }

	SoundSource* GetSoundSource() { return &soundbuf; }

	int		Get(Sample* dest, int size);
	int		Get(SampleL* dest, int size);
	ulong	GetRate() { return mixrate; }
	int		GetChannels() { return 2; }
	
	int		GetAvail() { return INT_MAX; }


protected:
	uint mixrate;
	uint samplingrate;		// サンプリングレート
	uint rate50;			// samplingrate / 50

private:
	struct SSNode
	{
		ISoundSource* ss;
		SSNode* next;
		bool nomaster;		// 全体の音量を掛けない
		uint32 lastactive;		// m88-custom: GetTickCount when its output last changed, 0 never
		char module[32];		// m88-custom: the add-on module its code is in, "" for M88's own
		int32 peak;			// m88-custom: the recent peak of its output
	};

//	SoundBuffer2 soundbuf;
	SamplingRateConverter soundbuf;

	PC88* pc;
	
	int32* mixingbuf;
	int buffersize;
	
	uint32 prevtime;
	uint32 cfgflg;
	int tdiff;
	uint mixthreshold;
	void MixAll(int32* dest, int nsamples);
	void MixSource(SSNode* s, int32* dest, int nsamples);	// m88-custom: one source, noting whether it made sound
	int32* before;					// m88-custom: the mix before a source adds to it
	int beforesize;
	int16 scope[scopesize];		// m88-custom: GetScope's ring
	uint scopepos;
	static void SourceModule(ISoundSource* ss, char* name, int len);
	int masterdb;						// m88-custom: the master volume as set (dB), and mute
	bool muted;
	void UpdateGain();
	int mastergain;						// 全体の音量 (4096 = 0dB)
	double gainnow;						// m88-custom: the gain applied now (1.0 = 0 dB); it glides to mastergain, so a change doesn't click
	void (*capturecb)(void* ctx, const int32* s, int samples, int rate);
	void* capturectx;

	bool enabled;
	
	SSNode* sslist;
	CriticalSection cs_ss;
};

}

