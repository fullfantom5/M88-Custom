// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator
//	Copyright (C) cisc 1997, 2001.
// ---------------------------------------------------------------------------
//	$Id: sound.cpp,v 1.32 2003/05/19 01:10:32 cisc Exp $

#include "headers.h"
#include "types.h"
#include "misc.h"
#include <math.h>
#include "pc88/sound.h"
#include "pc88/pc88.h"
#include "pc88/config.h"

//#define LOGNAME "sound"
#include "diag.h"

using namespace PC8801;

// ---------------------------------------------------------------------------
//	生成・破棄
//
Sound::Sound()
: Device(0), sslist(0), mixingbuf(0), enabled(false), cfgflg(0), before(0), beforesize(0), scopepos(0)
{
	memset(scope, 0, sizeof(scope));
}

Sound::~Sound()
{
	Cleanup();
}

// ---------------------------------------------------------------------------
//	初期化とか
//
bool Sound::Init(PC88* pc88, uint rate, int bufsize)
{
	pc = pc88;
	prevtime = pc->GetCPUTick();
	enabled = false;
	mixthreshold = 16;
	mastergain = 4096;
	gainnow = 1.0;
	masterdb = 0, muted = false;	// m88-custom
	capturecb = 0;
	capturectx = 0;
	
	if (!SetRate(rate, bufsize))
		return false;
	
	// 時間カウンタが一周しないように定期的に更新する
	pc88->AddEvent(5000, this, STATIC_CAST(TimeFunc, &Sound::UpdateCounter), 0, true);
	return true;
}

// ---------------------------------------------------------------------------
//	レート設定
//	clock:		OPN に与えるクロック
//	bufsize:	バッファ長 (サンプル単位?)
//
bool Sound::SetRate(uint rate, int bufsize)
{
	mixrate = 55467;

	// 各音源のレート設定を変更
	for (SSNode* n = sslist; n; n = n->next)
		n->ss->SetRate(mixrate);
	
	enabled = false;
	
	// 古いバッファを削除
	soundbuf.Cleanup();
	delete[] mixingbuf;	mixingbuf = 0;

	// 新しいバッファを用意
	samplingrate = rate;
	buffersize = bufsize;
	if (bufsize > 0)
	{
//		if (!soundbuf.Init(this, bufsize))
//			return false;
		// m88-custom: a ring 3 times as long, so the output's bursts (DirectSound takes 40-50 ms at a time)
		// and a late one never fill it: its level is kept at a sixth (SamplingRateConverter), so the delay
		// stays as it was
		if (!soundbuf.Init(this, bufsize * SamplingRateConverter::ringscale, rate))
			return false;
		soundbuf.SetMaxAhead(bufsize / 2);	// m88-custom: how far the output may pull the chips ahead of the CPU

		mixingbuf = new int32[2 * bufsize];
		if (!mixingbuf)
			return false;

		rate50 = mixrate / 50;
		tdiff = 0;
		enabled = true;
	}
	return true;
}

// ---------------------------------------------------------------------------
//	後片付け
//
void Sound::Cleanup()
{
	// 各音源を切り離す。(音源自体の削除は行わない)
	for (SSNode* n = sslist; n; )
	{
		SSNode* next = n->next;
		delete[] n;
		n = next;
	}
	sslist = 0;

	// バッファを開放
	soundbuf.Cleanup();
	delete[] mixingbuf; mixingbuf = 0;
	delete[] before; before = 0; beforesize = 0;
}

// ---------------------------------------------------------------------------
//	音合成
//
int Sound::Get(Sample* dest, int nsamples)
{
	int mixsamples = Min(nsamples, buffersize);
	if (mixsamples > 0)
	{
		// 合成
		{
			memset(mixingbuf, 0, mixsamples * 2 * sizeof(int32));
			CriticalSection::Lock lock(cs_ss);
			MixAll(mixingbuf, mixsamples);
		}

		int32* src = mixingbuf;
		for (int n = mixsamples; n>0; n--)
		{
			*dest++ = Limit(*src++, 32767, -32768);
			*dest++ = Limit(*src++, 32767, -32768);
		}
	}
	return mixsamples;
}

// ---------------------------------------------------------------------------
//	音合成
//
int Sound::Get(SampleL* dest, int nsamples)
{
	// 合成
	memset(dest, 0, nsamples * 2 * sizeof(int32));
	CriticalSection::Lock lock(cs_ss);
	MixAll(dest, nsamples);
	if (capturecb)
		capturecb(capturectx, dest, nsamples, mixrate);	// 録画 (M88gn)
	return nsamples;
}

// ---------------------------------------------------------------------------
//	すべての音源を混ぜる: 全体の音量を掛ける音源を混ぜて音量を掛け、
//	掛けない音源 (ディスクの音) はその後に足す。cs_ss を取ってから呼ぶ
//
void Sound::MixAll(int32* dest, int nsamples)
{
	for (SSNode* s = sslist; s; s = s->next)
		if (!s->nomaster)
			MixSource(s, dest, nsamples);
	// m88-custom: the master volume glides to a new value (5 ms) rather than stepping at the start of
	// a block, which clicked (a zipper while the slider moved, plainest on held FM and SSG notes)
	double target = mastergain / 4096.0;
	if (gainnow != target)
	{
		const double k = mixrate ? 1.0 - exp(-1.0 / (0.005 * mixrate)) : 1.0;
		for (int n = 0; n < nsamples; n++)
		{
			gainnow += (target - gainnow) * k;
			if (fabs(target - gainnow) < 0.5 / 4096)
				gainnow = target;
			dest[n * 2] = int32(dest[n * 2] * gainnow);
			dest[n * 2 + 1] = int32(dest[n * 2 + 1] * gainnow);
		}
	}
	else if (mastergain != 4096)
	{
		for (int n = 0; n < nsamples * 2; n++)
			dest[n] = int32((__int64(dest[n]) * mastergain) >> 12);
	}
	for (int n = 0; n < nsamples; n++)		// m88-custom: for GetScope
		scope[scopepos++ & (scopesize - 1)] = int16(Limit((dest[n * 2] + dest[n * 2 + 1]) / 2, 32767, -32768));
	for (SSNode* s = sslist; s; s = s->next)
		if (s->nomaster)
			MixSource(s, dest, nsamples);
}

// ---------------------------------------------------------------------------
//	この音源には全体の音量を掛けない
//
void Sound::SetNoMaster(ISoundSource* ss)
{
	CriticalSection::Lock lock(cs_ss);
	for (SSNode* n = sslist; n; n = n->next)
		if (n->ss == ss)
			n->nomaster = true;
}


// ---------------------------------------------------------------------------
//	設定更新
//
void Sound::ApplyConfig(const Config* config)
{
	mixthreshold = (config->flags & Config::precisemixing) ? 100 : 2000;
	SetMasterVolume(config->volmaster);
	soundbuf.SetLegacy(!!(config->flag2 & Config::soundlegacy));	// m88-custom
}

// ---------------------------------------------------------------------------
//	全体の音量 (dB。-40 以下で消音)。最後に混ぜた音に掛ける
//
void Sound::SetMasterVolume(int db)
{
	masterdb = db;					// m88-custom: kept, so mute can go back to it
	UpdateGain();
}

// m88-custom: the gain from the master volume and mute
void Sound::UpdateGain()
{
	mastergain = muted || masterdb <= -40 ? 0 : int(4096 * pow(10.0, masterdb / 20.0) + 0.5);
}

// ---------------------------------------------------------------------------
//	音源を追加する
//	Sound が持つ音源リストに，ss で指定された音源を追加，
//	ss の SetRate を呼び出す．
//
//	arg:	ss		追加する音源 (ISoundSource)
//	ret:	S_OK, E_FAIL, E_OUTOFMEMORY
//
bool Sound::Connect(ISoundSource* ss)
{
	CriticalSection::Lock lock(cs_ss);

	// 音源は既に登録済みか？;
	SSNode** n;
	for (n = &sslist; *n; n=&((*n)->next))
	{
		if ((*n)->ss == ss)
			return false;
	}
	
	SSNode* nn = new SSNode;
	if (nn)
	{
		*n = nn;
		nn->next = 0;
		nn->nomaster = false;
		nn->lastactive = 0;
		nn->peak = 0;
		nn->module[0] = 0;
		SourceModule(ss, nn->module, sizeof(nn->module));
		nn->ss = ss;
		ss->SetRate(mixrate);
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------
//	音源リストから指定された音源を削除する
//
//	arg:	ss		削除する音源
//	ret:	S_OK, E_HANDLE
//
bool Sound::Disconnect(ISoundSource* ss)
{
	CriticalSection::Lock lock(cs_ss);
	
	for (SSNode** r = &sslist; *r; r=&((*r)->next))
	{
		if ((*r)->ss == ss)
		{
			SSNode* d = *r;
			*r = d->next;
			delete d;
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------
//	更新処理
//	(指定された)音源の Mix を呼び出し，現在の時間まで更新する	
//	音源の内部状態が変わり，音が変化する直前の段階で呼び出すと
//	精度の高い音再現が可能になる(かも)．
//
//	arg:	src		更新する音源を指定(今の実装では無視されます)
//
bool Sound::Update(ISoundSource* /*src*/)
{
	uint32 currenttime = pc->GetCPUTick();
	
	uint32 time = currenttime - prevtime;
	if (enabled && time > mixthreshold)
	{
		prevtime = currenttime;
		// nsamples = 経過時間(s) * サンプリングレート
		// sample = ticks * rate / clock / 100000
		// sample = ticks * (rate/50) / clock / 2000

		// MulDiv(a, b, c) = (int64) a * b / c 
		int a = (int)((__int64)time * rate50 * 100000 / pc->GetEffectiveHz()) + tdiff;
//		a = MulDiv(a, mixrate, samplingrate);
		int samples = a / 2000;
		tdiff = a % 2000;
		
		Log("Store = %5d samples\n", samples);
		soundbuf.Fill(samples);
	}
	return true;
}

// ---------------------------------------------------------------------------
//	合成した位置から今の時刻までを、1/2000 サンプル単位で求める
//	(Update が間隔が短いため合成しなかったときも、合成した位置からの今の時刻を返す。
//	 1/2000 サンプル単位なので、2000 以上にもなる)
//
int IFCALL Sound::GetSubsampleTime(ISoundSource* /*src*/)
{
	if (!enabled)
		return tdiff;
	uint32 time = pc->GetCPUTick() - prevtime;
	return (int)((__int64)time * rate50 * 100000 / pc->GetEffectiveHz()) + tdiff;
}

// ---------------------------------------------------------------------------
//	定期的に内部カウンタを更新
//
void IOCALL Sound::UpdateCounter(uint)
{
	if ((pc->GetCPUTick() - prevtime) > 40000)
	{
		Log("Update Counter\n");
		Update(0);
	}
}

// ---------------------------------------------------------------------------
//	m88-custom: which sources are making sound, for the Overview window
//
//	A source's output is what it adds to the mix: the mix is kept before it mixes and compared
//	after. It counts as sound when that changes over the block (on either channel), so a source
//	that only adds a constant (a DC offset, e.g. JS.m88 after stray writes) doesn't count
//
void Sound::MixSource(SSNode* s, int32* dest, int nsamples)
{
	int n = nsamples * 2;
	if (n > beforesize)
	{
		delete[] before;
		before = new int32[n];
		beforesize = before ? n : 0;
	}
	if (!before || n <= 0)
	{
		s->ss->Mix(dest, nsamples);
		return;
	}
	memcpy(before, dest, n * sizeof(int32));
	s->ss->Mix(dest, nsamples);
	int32 lo[2] = { INT_MAX, INT_MAX }, hi[2] = { INT_MIN, INT_MIN };
	for (int i = 0; i < n; i++)
	{
		int32 d = dest[i] - before[i];
		int c = i & 1;
		if (d < lo[c]) lo[c] = d;
		if (d > hi[c]) hi[c] = d;
	}
	// the peak falls away (by an eighth of itself every 1/64 s, so to about a tenth in 1/3 s), and goes up to what this block reached
	__int64 range = __int64(hi[0]) - lo[0], range1 = __int64(hi[1]) - lo[1];
	if (range1 > range)
		range = range1;
	int32 amp = range <= 0 ? 0 : range >= 0xfffffffe ? 0x7fffffff : int32(range / 2);
	int32 fall = mixrate ? int32(__int64(s->peak) * nsamples * 8 / mixrate) : s->peak;
	s->peak = Max(amp, Max(s->peak - fall, 0));
	const int32 threshold = 16;
	if (__int64(hi[0]) - lo[0] > threshold || __int64(hi[1]) - lo[1] > threshold)
	{
		uint32 t = GetTickCount();
		s->lastactive = t ? t : 1;
	}
}

// The add-on module (its file name) whose code a source is: the module its vtable is in.
// M88's own sources leave it empty
void Sound::SourceModule(ISoundSource* ss, char* name, int len)
{
	name[0] = 0;
	HMODULE m = 0;
	void* vtbl = ss ? *(void**) ss : 0;
	if (!vtbl || !GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
									  (LPCSTR) vtbl, &m) || !m || m == GetModuleHandle(0))
		return;
	char path[MAX_PATH];
	if (!GetModuleFileName(m, path, MAX_PATH))
		return;
	const char* file = strrchr(path, '\\');
	lstrcpyn(name, file ? file + 1 : path, len);
}

int Sound::GetSources(SourceInfo* info, int max)
{
	CriticalSection::Lock lock(cs_ss);
	uint32 now = GetTickCount();
	int n = 0;
	for (SSNode* s = sslist; s && n < max; s = s->next, n++)
	{
		info[n].ss = s->ss;
		lstrcpyn(info[n].module, s->module, sizeof(info[n].module));
		info[n].idlems = s->lastactive ? now - s->lastactive : ~0u;
		info[n].peak = s->peak;
	}
	return n;
}

// ---------------------------------------------------------------------------
//	m88-custom: the latest n samples of the mix (mono, before the drive sounds), oldest first,
//	for Extra -> Sound meter. Returns the mixing rate
//
int Sound::GetScope(int16* dest, int n, uint* pos)
{
	CriticalSection::Lock lock(cs_ss);
	if (pos)
		*pos = scopepos;
	n = Min(n, int(scopesize));
	uint p = scopepos - n;
	for (int i = 0; i < n; i++)
		dest[i] = scope[(p + i) & (scopesize - 1)];
	return mixrate;
}
