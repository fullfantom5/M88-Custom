// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator
//	フロッピーのドライブの音 (シークの 1 ステップごとの音)
// ---------------------------------------------------------------------------

#include "headers.h"
#include "fddsound.h"
#include "misc.h"
#include <math.h>
#include "fddclick.h"
#include "fddmech.h"
#include "file.h"

using namespace PC8801;

FDDSound::FDDSound()
{
	soundcontrol = 0;
	rate = 0;
	amp = maxamp;
	clicks = 0;
	clicklen = 0;
	mech[0] = mech[1] = 0;
	mechlen[0] = mechlen[1] = 0;
	mechend = 0;
	stepsamples = 0;
	nvoice = 0;
	pending = -1;
	rnd = 0x12345678;
	lastwave = -1;
	memset(wave, 0, sizeof(wave));
	type = 0;
	waves = false;
	fadelen = 1;
	heard = 0;
	headloaded = false;
}

FDDSound::~FDDSound()
{
	// つなぎは外さない (FDC を消すのは PC88 の後始末で、そのときには WinCore の音はもう無い)
	delete[] clicks;
	delete[] mech[0];
	delete[] mech[1];
	for (int k = 0; k < numwaves; k++)
	{
		delete[] wave[k].src;
		delete[] wave[k].buf;
	}
}

bool IFCALL FDDSound::Connect(ISoundControl* sc)
{
	if (soundcontrol) soundcontrol->Disconnect(this);
	soundcontrol = sc;
	if (soundcontrol) soundcontrol->Connect(this);
	return true;
}

// ---------------------------------------------------------------------------
//	合成のレートに合わせて、録音した音 (44100Hz) を直線で補間して変換する
//
bool IFCALL FDDSound::SetRate(uint r)
{
	CriticalSection::Lock lock(cs);
	nvoice = 0;
	pending = -1;
	mechend = 0;
	delete[] clicks;
	clicks = 0;
	clicklen = 0;
	for (int k = 0; k < 2; k++)
	{
		delete[] mech[k];
		mech[k] = 0;
		mechlen[k] = 0;
	}
	rate = r;
	ConvertWaves();
	if (!rate)
		return true;
	clicklen = int(double(fddclicklen - 1) * rate / fddclickrate);
	clicks = new int16[clicklen * fddclicknum];
	for (int n = 0; n < fddclicknum; n++)
	{
		for (int i = 0; i < clicklen; i++)
		{
			double p = double(i) * fddclickrate / rate;
			int k = int(p);
			double f = p - k;
			clicks[n * clicklen + i] = int16(fddclick[n][k] * (1 - f) + fddclick[n][k + 1] * f);
		}
	}
	stepsamples = Max(1, int(rate * stepms / 1000));
	mech[0] = Convert(fddinsert, sizeof(fddinsert) / sizeof(int16), fddmechrate, rate, &mechlen[0]);
	mech[1] = Convert(fddeject, sizeof(fddeject) / sizeof(int16), fddmechrate, rate, &mechlen[1]);
	return true;
}

// ---------------------------------------------------------------------------
//	録音した音を合成のレートに直線で補間して変換する
//
int16* FDDSound::Convert(const int16* src, int srclen, int srcrate, uint rate, int* len)
{
	int n = int(double(srclen - 1) * rate / srcrate);
	int16* dst = new int16[n];
	for (int i = 0; i < n; i++)
	{
		double p = double(i) * srcrate / rate;
		int k = int(p);
		double f = p - k;
		dst[i] = int16(src[k] * (1 - f) + src[k + 1] * f);
	}
	*len = n;
	return dst;
}

// ---------------------------------------------------------------------------
//	ディスクを入れた / 取り出した。前の出し入れの音が鳴っていれば、終わって mechgap 後に鳴らす
//
void FDDSound::Mech(bool insert)
{
	CriticalSection::Lock lock(cs);
	int k = insert ? 0 : 1;
	if (!mech[k] || nvoice >= maxvoice)
		return;
	int at = mechend > 0 ? mechend + int(rate * mechgap / 1000) : 0;
	voice[nvoice].src = mech[k];
	voice[nvoice].len = mechlen[k];
	voice[nvoice].pos = -at;
	nvoice++;
	mechend = at + mechlen[k];
}

// ---------------------------------------------------------------------------
//	音量 (テープの再生音と同じく、体感に合わせる。25% = -20dB、50% = -10dB)
//
void FDDSound::SetVolume(int percent)
{
	percent = Limit(percent, 100, 0);
	amp = percent ? int(maxamp * pow(percent / 100.0, log(10.0) / log(2.0) / 2)) : 0;
}

// ---------------------------------------------------------------------------
//	8 つの音から 1 つ選ぶ (続けて同じ音にはしない)
//
int FDDSound::NextWave()
{
	int w;
	do
	{
		rnd = rnd * 1103515245 + 12345;
		w = (rnd >> 16) % fddclicknum;
	} while (w == lastwave && fddclicknum > 1);
	lastwave = w;
	return w;
}

// ---------------------------------------------------------------------------
//	シーク: 今の位置から stepms ごとに音を並べる。前のシークの音がまだ残っていれば、その後に続ける
//
void FDDSound::Step(int steps)
{
	if (!clicks || steps <= 0 || UseWaves())
		return;
	if (soundcontrol)
		soundcontrol->Update(this);			// 今までの分を合成してから並べる
	CriticalSection::Lock lock(cs);
	int start = pending >= 0 ? pending + stepsamples : 0;
	for (int i = 0; i < steps && nvoice < maxvoice; i++)
	{
		int at = start + i * stepsamples;
		if (at > maxpending * stepsamples)
			break;
		voice[nvoice].src = clicks + NextWave() * clicklen;
		voice[nvoice].len = clicklen;
		voice[nvoice].pos = -at;
		nvoice++;
		pending = at;
	}
}

// ---------------------------------------------------------------------------
//	合成
//
void IFCALL FDDSound::Mix(int32* dest, int nsamples)
{
	CriticalSection::Lock lock(cs);
	MixWaves(dest, nsamples);
	if (!nvoice || !clicks)
	{
		pending = -1;
		mechend = 0;
		return;
	}
	int a = amp;
	for (int v = 0; v < nvoice; )
	{
		Voice& vc = voice[v];
		const int16* src = vc.src;
		int len = vc.len;
		int i = 0;
		if (vc.pos < 0)
			i = Min(-vc.pos, nsamples);			// まだ鳴らさない分
		int p = vc.pos + i;
		int32* d = dest + i * 2;
		for (; i < nsamples && p < len; i++, p++, d += 2)
		{
			int s = (src[p] * a) >> 10;
			d[0] += s;
			d[1] += s;
		}
		vc.pos += nsamples;
		if (vc.pos >= len)
			voice[v] = voice[--nvoice];			// 鳴り終わった
		else
			v++;
	}
	if (pending >= 0)
	{
		pending -= nsamples;
		if (pending < 0)
			pending = -1;
	}
	mechend = Max(0, mechend - nsamples);
}

// ---------------------------------------------------------------------------
//	m88-custom: M88 kai's drive sound (the SeekSnd.m88 plugin), reimplemented.
//
//	The plugin listens to the FDC's status port (fdstat) and plays three WAVs:
//	  bits 0-1 (drive lamp) rise : cancel a pending head-up; if the head is up, headdown.wav
//	  bits 0-1 fall              : 200 ms later, headup.wav
//	  bit 4 (seek) rises         : seek.wav from the start
//	  bit 4 falls                : seek.wav stops
//	The FDC sets bit 4 only for seeks it waits for (FDD wait on), and clears it only for
//	seeks over 10 ms, as in M88. The WAVs are the user's own files, loaded from the
//	folder of M88.exe; if any of them is missing, the step clicks play instead.
//
void FDDSound::SetType(int t)
{
	CriticalSection::Lock lock(cs);
	if (t == type)
		return;
	type = t;
	for (int k = 0; k < numwaves; k++)
		wave[k].on = false, wave[k].tailleft = 0;
	headloaded = false;
}

// 16-bit mono PCM only, like the plugin
bool FDDSound::ReadWave(const char* path, int16** data, int* len, int* srate)
{
	FileIO file;
	if (!file.Open(path, FileIO::readonly))
		return false;
	uint8 h[12];
	if (file.Read(h, 12) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4))
		return false;
	bool fmtok = false;
	int r = 0;
	for (;;)
	{
		uint8 ch[8];
		if (file.Read(ch, 8) != 8)
			return false;
		uint32 n = ch[4] | ch[5] << 8 | ch[6] << 16 | uint32(ch[7]) << 24;
		if (!memcmp(ch, "fmt ", 4) && n >= 16)
		{
			uint8 f[16];
			if (file.Read(f, 16) != 16)
				return false;
			r = f[4] | f[5] << 8 | f[6] << 16 | f[7] << 24;
			fmtok = (f[0] | f[1] << 8) == 1 && (f[2] | f[3] << 8) == 1 && (f[14] | f[15] << 8) == 16 && r > 0;
			file.Seek(int32(n - 16 + (n & 1)), FileIO::current);
		}
		else if (!memcmp(ch, "data", 4))
		{
			if (!fmtok || n < 4 || n >= 0x200000)
				return false;
			int count = n / 2;
			int16* d = new int16[count];
			if (file.Read(d, count * 2) != count * 2)
			{
				delete[] d;
				return false;
			}
			*data = d, *len = count, *srate = r;
			return true;
		}
		else if (!file.Seek(int32(n + (n & 1)), FileIO::current))
			return false;
	}
}

void FDDSound::LoadWaves(const char* dir)
{
	static const char* const names[numwaves] = { "headup.wav", "headdown.wav", "seek.wav" };
	CriticalSection::Lock lock(cs);
	waves = true;
	for (int k = 0; k < numwaves; k++)
	{
		Wave& w = wave[k];
		delete[] w.src;
		w.src = 0;
		char path[MAX_PATH];
		strncpy_s(path, MAX_PATH, dir, _TRUNCATE);
		strncat_s(path, MAX_PATH, names[k], _TRUNCATE);
		if (!ReadWave(path, &w.src, &w.srclen, &w.srcrate))
			waves = false;
	}
	ConvertWaves();
}

// The plugin steps through the WAV at the mixing rate without interpolating;
// here it's converted once, with the same interpolation as the other drive sounds.
void FDDSound::ConvertWaves()
{
	fadelen = Max(1, int(rate * fadems / 1000));
	for (int k = 0; k < numwaves; k++)
	{
		Wave& w = wave[k];
		delete[] w.buf;
		w.buf = 0;
		w.len = 0;
		w.on = false;
		w.tailleft = 0;
		if (!rate || !w.src || w.srclen < 2)
			continue;
		w.buf = Convert(w.src, w.srclen, w.srcrate, rate, &w.len);
		// take out the DC offset (the WAVs sit a few percent off zero) and fade the ends in and out
		double sum = 0;
		for (int i = 0; i < w.len; i++)
			sum += w.buf[i];
		int dc = w.len ? int(sum / w.len) : 0;
		int f = Min(fadelen, w.len / 2);
		for (int i = 0; i < w.len; i++)
		{
			int v = w.buf[i] - dc;
			if (i < f)
				v = v * i / f;
			else if (w.len - 1 - i < f)
				v = v * (w.len - 1 - i) / f;
			w.buf[i] = int16(Limit(v, 32767, -32768));
		}
	}
	headloaded = false;
}

// Reacts to changes in the FDC status and runs the head-up timer
void FDDSound::Status(uint s)
{
	uint chg = s ^ heard;
	if (!chg)
		return;
	if (!UseWaves())
	{
		heard = s;
		return;
	}
	if (soundcontrol)
		soundcontrol->Update(this);			// mix up to now first
	CriticalSection::Lock lock(cs);
	heard = s;
	if (chg & s & 0x10)
	{
		CutWave(wave[wav_seek], 0);			// restarted: what was playing fades out under the new start
		wave[wav_seek].pos = 0;
		wave[wav_seek].on = true;
	}
	if (chg & ~s & 0x10)
		CutWave(wave[wav_seek], 0);
	if (chg & s & 3)
	{
		if (wave[wav_headup].on && wave[wav_headup].pos < 0)
			wave[wav_headup].on = false;		// cancel the pending head-up
		if (!headloaded)
		{
			headloaded = true;
			CutWave(wave[wav_headdown], 0);
			wave[wav_headdown].pos = 0;
			wave[wav_headdown].on = true;
			CutWave(wave[wav_headup], 0);
		}
	}
	if (chg & ~s & 3)
	{
		CutWave(wave[wav_headup], 0);
		wave[wav_headup].pos = -Max(1, int(rate * headupms / 1000));
		wave[wav_headup].on = true;
	}
}

void FDDSound::MixWaves(int32* dest, int nsamples)
{
	if (!UseWaves())
		return;
	// at unit gain for 100%: amp is maxamp there
	int a = amp * 1024 / maxamp;
	Wave& up = wave[wav_headup];
	int upstart = (up.on && up.pos < 0) ? -up.pos : -1;	// head-up starts inside this block?
	if (upstart >= nsamples)
		upstart = -1;
	for (int k = 0; k < numwaves; k++)
	{
		Wave& w = wave[k];
		if (w.tailleft && w.buf)
			MixTail(w, dest, 0, nsamples, a);
		if (!w.on || !w.buf)
			continue;
		int end = nsamples;
		if (k == wav_headdown && upstart >= 0)
			end = upstart;						// the head-up stops it
		int i = 0;
		if (w.pos < 0)
			i = Min(-w.pos, nsamples);
		int p = w.pos + i;
		int32* d = dest + i * 2;
		for (; i < end && p < w.len; i++, p++, d += 2)
		{
			int v = (w.buf[p] * a) >> 10;
			d[0] += v;
			d[1] += v;
		}
		if (end < nsamples && w.pos + end >= 0 && w.pos + end < w.len)
		{
			// cut inside this block: fade out from there
			w.tailpos = w.pos + end;
			w.tailleft = fadelen;
			MixTail(w, dest, end, nsamples, a);
			w.on = false;
			continue;
		}
		w.pos += nsamples;
		if (w.pos >= w.len)
			w.on = false;
	}
	if (upstart >= 0)
	{
		headloaded = false;
		wave[wav_headdown].on = false;
	}
}

// Stops a sound at sample at of the next block, letting it fade out over fadelen
void FDDSound::CutWave(Wave& w, int at)
{
	if (w.on && w.buf && w.pos >= 0 && w.pos < w.len)
	{
		w.tailpos = w.pos + at;
		w.tailleft = fadelen;
	}
	w.on = false;
}

void FDDSound::MixTail(Wave& w, int32* dest, int from, int nsamples, int a)
{
	int32* d = dest + from * 2;
	for (int i = from; i < nsamples && w.tailleft > 0 && w.tailpos < w.len; i++, d += 2)
	{
		int v = (w.buf[w.tailpos++] * a / 1024) * w.tailleft / fadelen;
		d[0] += v;
		d[1] += v;
		w.tailleft--;
	}
	if (w.tailpos >= w.len)
		w.tailleft = 0;
}
