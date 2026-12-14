//	$Id: srcbuf.h,v 1.2 2003/05/12 22:26:34 cisc Exp $

#pragma once

#include "critsect.h"
#include "soundsrc.h"



// ---------------------------------------------------------------------------
//	SamplingRateConverter
//
class SamplingRateConverter : public SoundSource
{
public:
	SamplingRateConverter();
	~SamplingRateConverter();

	bool	Init(SoundSourceL* source, int bufsize, ulong outrate);	// bufsize はサンプル単位
	void	Cleanup();

	int		Get(Sample* dest, int size);
	ulong	GetRate();
	int		GetChannels();
	int		GetAvail();

	// m88-custom: keep the chips' sound time with the CPU's. Fill (emulated time) always synthesizes
	// every sample, dropping the oldest unplayed ones when the ring is full; samples Get synthesizes
	// early on an underrun are counted (at most maxahead) and repaid by the next Fills. legacy = M88's
	// behaviour: free running ahead on underruns, Fills cut to the free space
	void	SetLegacy(bool f);
	void	SetMaxAhead(int samples);
	enum { ringscale = 3 };			// m88-custom: the ring Init is given is this many times M88's (legacy uses M88's size)

	int		Fill(int samples);			// バッファに最大 sample 分データを追加
	bool	IsEmpty();
	void	FillWhenEmpty(bool f);		// バッファが空になったら補充するか

private:
	enum
	{
		osmax = 500,
		osmin = 100,
		M = 30,		// M
	};

	int		FillMain(int samples);
	int		FillLegacy(int samples);
	void	Synth(int samples, bool silence);
	void	Pull(int samples);
	void	MakeFilter(ulong outrate);
	int		Avail();
	
	SoundSourceL* source;
	SampleL* buffer;
	float* h2;

	int buffersize;						// バッファのサイズ (in samples)
	int read;							// 読込位置 (in samples)
	int write;							// 書き込み位置 (in samples)
	int ch;								// チャネル数(1sample = ch*Sample)
	bool fillwhenempty;

	int n;
	int nch;
	int oo;
	int ic;
	int oc;

	int outputrate;

	bool legacy;						// m88-custom
	int ahead;							// m88-custom: samples synthesized ahead of emulated time
	int maxahead;						// m88-custom: the most ahead may grow to
	int legacysize;						// m88-custom: M88's ring size, all the legacy setting uses
	// m88-custom: the CPU's time follows the PC's clock and the output the sound card's, which differ a
	// little: the input taken per output sample is trimmed (by at most 0.5 %) to keep the ring at a level
	// (level: its running average, target: what it's kept at; frac: the part of a phase step owed)
	double level;
	int target;
	double trim;
	double frac;

	CriticalSection cs;
};

// ---------------------------------------------------------------------------

inline void SamplingRateConverter::FillWhenEmpty(bool f)
{
	fillwhenempty = f;
}

inline ulong SamplingRateConverter::GetRate()
{
	return source ? outputrate : 0;
}

inline int SamplingRateConverter::GetChannels()
{
	return source ? ch : 0;
}

// ---------------------------------------------------------------------------
//	バッファが空か，空に近い状態か?
//
inline int SamplingRateConverter::Avail()
{
	if (write >= read)
		return write - read;
	else
		return buffersize + write - read;
}

inline int SamplingRateConverter::GetAvail()
{
	CriticalSection::Lock lock(cs);
	return Avail();
}

inline bool SamplingRateConverter::IsEmpty()
{
	return GetAvail() == 0;
}

