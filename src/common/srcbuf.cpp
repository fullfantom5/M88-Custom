//	$Id: srcbuf.cpp,v 1.2 2003/05/12 22:26:34 cisc Exp $

#include "headers.h"
#include "srcbuf.h"
#include "misc.h"
#include <math.h>


#ifndef PI
#define PI			3.14159265358979323846
#endif

// ---------------------------------------------------------------------------
//	Sound Buffer
//
SamplingRateConverter::SamplingRateConverter()
: source(0), buffer(0), buffersize(0), h2(0), outputrate(0)
{
	fillwhenempty = true;
	legacy = false;
	ahead = 0;
	maxahead = 0;
	legacysize = 0;
	level = 0;
	target = 0;
	trim = 0;
	frac = 0;
}

// m88-custom
void SamplingRateConverter::SetLegacy(bool f)
{
	CriticalSection::Lock lock(cs);
	legacy = f;
	ahead = 0;
}

void SamplingRateConverter::SetMaxAhead(int samples)
{
	CriticalSection::Lock lock(cs);
	maxahead = Max(samples, 0);
	ahead = Min(ahead, maxahead);
}

SamplingRateConverter::~SamplingRateConverter()
{
	Cleanup();
}

bool SamplingRateConverter::Init(SoundSourceL* _source, int _buffersize, ulong outrate)
{
	CriticalSection::Lock lock(cs);
	
	delete[] buffer; buffer = 0;
	
	source = 0;
	if (!_source)
		return true;

	buffersize = _buffersize;
	assert(buffersize > (2 * M + 1));

	ch = _source->GetChannels();
	read = 0; write = 0;

	if (!ch || buffersize <= 0)
		return false;
	
	buffer = new SampleL[ch * buffersize];
	if (!buffer)
		return false;

	memset(buffer, 0, ch * buffersize * sizeof(SampleL));
	source = _source;

	outputrate = outrate;

	MakeFilter(outrate);
	// m88-custom: only the filter's length of silence to start with (M88 put the read position just
	// behind the write position, a ring full of silence, which the trim below would take a long time to
	// play away)
	legacysize = Max(buffersize / ringscale, 2 * M + 2);
	if (!legacy)
		read = 0, write = 2 * M + 1;
	else
		read = 0, write = legacysize - (2 * M + 1);	// zero fill, as M88 (its whole ring but the filter's length)
	ahead = 0;
	target = Max(buffersize / 6, 4 * M);
	level = target;
	trim = 0;
	frac = 0;
	return true;
}

void SamplingRateConverter::Cleanup()
{
	CriticalSection::Lock lock(cs);
	
	delete[] buffer; buffer = 0;
	delete[] h2; h2 = 0;
}

// ---------------------------------------------------------------------------
//	バッファに音を追加
//
int SamplingRateConverter::Fill(int samples)
{
	CriticalSection::Lock lock(cs);
	if (source)
		return FillMain(samples);
	return 0;
}

// m88-custom: samples for emulated time. The ones Get already synthesized ahead of it are repaid
// first; every other sample is synthesized, so the chips' time stays with the CPU's
int SamplingRateConverter::FillMain(int samples)
{
	if (legacy)
		return FillLegacy(samples);
	if (samples <= 0)
		return 0;
	int repay = Min(ahead, samples);
	ahead -= repay;
	Synth(samples - repay, false);
	return samples;
}

// m88-custom: writes samples from the source (or silence) into the ring, all of them: when they
// don't fit, the oldest unplayed samples are dropped. More than the ring holds goes in pieces
void SamplingRateConverter::Synth(int samples, bool silence)
{
	while (samples > 0)
	{
		int n = Min(samples, buffersize - 1);
		int free = buffersize - Avail();
		if (n > free - 1)
		{
			read += n - (free - 1);
			if (read >= buffersize)
				read -= buffersize;
		}
		int first = Min(n, buffersize - write);
		if (silence)
		{
			memset(buffer + write * ch, 0, first * ch * sizeof(SampleL));
			if (n > first)
				memset(buffer, 0, (n - first) * ch * sizeof(SampleL));
		}
		else
		{
			source->Get(buffer + write * ch, first);
			if (n > first)
				source->Get(buffer, n - first);
		}
		write += n;
		if (write >= buffersize)
			write -= buffersize;
		samples -= n;
	}
}

// m88-custom: the output ran dry before emulated time caught up. Synthesize ahead up to maxahead
// and fill whatever is still missing with silence, which doesn't move the chips
void SamplingRateConverter::Pull(int samples)
{
	int n = Min(samples, maxahead - ahead);
	if (n > 0)
	{
		Synth(n, false);
		ahead += n;
	}
	else
		n = 0;
	if (Avail() < 2 * M + 1)
		Synth(Max(samples - n, 2 * M + 1 - Avail()), true);
}

// M88's FillMain (m88-custom: the legacy setting)
int SamplingRateConverter::FillLegacy(int samples)
{
	// リングバッファの空きを計算
	int free = legacysize - Avail();	// m88-custom: M88's ring size (the ring is larger)
	
	if (!fillwhenempty && (samples > free-1))
	{
		int skip = Min(samples-free+1, buffersize-free);
		free += skip;
		read += skip;
		if (read > buffersize)
			read -= buffersize;
	}
	
	// 書きこむべきデータ量を計算
	samples = Min(samples, free-1);
	if (samples > 0)
	{
		// 書きこむ
		if (buffersize - write >= samples)
		{
			// 一度で書ける場合
			source->Get(buffer + write * ch, samples);
		}
		else
		{
			// ２度に分けて書く場合
			source->Get(buffer + write * ch, buffersize - write);
			source->Get(buffer, samples - (buffersize - write));
		}
		write += samples;
		if (write >= buffersize)
			write -= buffersize;
	}
	return samples;
}



// ---------------------------------------------------------------------------
//	フィルタを構築
//
void SamplingRateConverter::MakeFilter(ulong out)
{
	ulong in = source->GetRate();

	// 変換前、変換後レートの比を求める
	// ソースを ic 倍アップサンプリングして LPF を掛けた後
	// oc 分の 1 にダウンサンプリングする

	if (in == 55467)		// FM 音源対策(w
	{
		in = 166400;
		out *= 3;
	}
	int32 g = gcd(in, out);
	ic = out / g;
	oc = in / g;

	// あまり次元を高くしすぎると、係数テーブルが巨大になってしまうのでてけとうに精度を落とす
	while (ic > osmax && oc >= osmin)
	{
		ic = (ic + 1) / 2;
		oc = (oc + 1) / 2;
	}

	double r = ic * in;			// r = lpf かける時のレート

	// カットオフ 周波数
	double c = .95 * PI / Max(ic, oc);	// c = カットオフ
	double fc = c * r / (2 * PI);

	// フィルタを作ってみる
	// FIR LPF (窓関数はカイザー窓)
	n = (M+1) * ic;						// n = フィルタの次数
	
	delete[] h2;
	h2 = new float[(ic+1)*(M+1)];
	
	double gain = 2 * ic * fc / r;
	double a = 10.;					// a = 阻止域での減衰量を決める
	double d = bessel0(a);

	int j=0;
	for (int i=0; i<=ic; i++)
	{
		int ii=i;
		for (int o=0; o<=M; o++)
		{
			if (ii > 0)
			{
				double x = (double)ii/(double)(n);
				double x2 = x * x;
				double w = bessel0(sqrt(1.0-x2) * a) / d;
				double g = c * (double)ii;
				double z = sin(g) / g * w;
				h2[j] = gain * z;
			}
			else
			{
				h2[j] = gain;
			}
			j++;
			ii += ic;
		}
	}
	oo=0;
}

// ---------------------------------------------------------------------------
//	バッファから音を貰う
//
int SamplingRateConverter::Get(Sample* dest, int samples)
{
	CriticalSection::Lock lock(cs);
	if (!buffer)
		return 0;

	// m88-custom: the ring's level (what emulated time put in it, the samples made ahead left out),
	// averaged over a few seconds as the output takes it in bursts; above the target a little more
	// input is taken per output sample, below it a little less
	if (!legacy)
	{
		// (after a stall, when the output stopped and emulated time went on, the ring is nearly full:
		// back to the target at once, rather than a long delay)
		if (Avail() - ahead > buffersize * 3 / 4)
		{
			int skip = Avail() - ahead - target;
			read += skip;
			if (read >= buffersize)
				read -= buffersize;
			level = target;
		}
		level += (double(Avail() - ahead) - level) * 0.02;
		trim = (level - target) / target * 0.004;
		trim = trim > 0.005 ? 0.005 : trim < -0.005 ? -0.005 : trim;
	}
	else
		trim = 0;
	int count;
	int ss = samples;
	for (count=samples; count>0; count--)
	{
		int p = read;

		int i;
		float* h;

		float z0=0.f, z1=0.f;

		h = &h2[(ic-oo) * (M+1) + (M)];
		for (i=-M; i<=0; i++)
		{
			z0 += *h * buffer[p*2];
			z1 += *h * buffer[p*2+1];
			h--;
			p++;
			if (p == buffersize)
				p = 0;
		}

		h = &h2[oo * (M+1)];
		for (; i<=M; i++)
		{
			z0 += *h * buffer[p*2];
			z1 += *h * buffer[p*2+1];
			h++;
			p++;
			if (p == buffersize)
				p = 0;
		}
		*dest++ = Limit(z0, 32767, -32768);
		*dest++ = Limit(z1, 32767, -32768);

		frac += oc * trim;
		int step = int(floor(frac));
		frac -= step;
		oo -= oc + step;
		while (oo < 0)
		{
			read++;
			if (read == buffersize)
				read = 0;
			if (Avail() < 2*M+1)
			{
				if (legacy)
					FillLegacy(Max(ss, count));
				else
					Pull(Max(ss, count));
			}
			ss = 0;
			oo += ic;
		}
	}
	return samples;
}