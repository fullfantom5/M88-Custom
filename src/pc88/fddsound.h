// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator
//	フロッピーのドライブの音 (シークの 1 ステップごとの音)
// ---------------------------------------------------------------------------
//	FDC がシークしたときに Step() を呼ぶ。1 ステップごとに、実機から録音した音
//	(fddclick.h の 8 つから選ぶ。毎回少しずつ違う音にする) を stepms ごとに並べて鳴らす。
//	長いシークは音が重なって続く。エミュレーションが待たない設定 (FDD のウェイト無し) でも、
//	音は実機の間隔で鳴らす。シークの無い読み書きは、実機 (PC-8801FH) でも聞こえる音が無いので鳴らさない

#pragma once

#include "types.h"
#include "if/ifcommon.h"
#include "critsect.h"

namespace PC8801
{

class FDDSound : public ISoundSource
{
public:
	FDDSound();
	~FDDSound();

	void Step(int steps);				// steps ステップ動かす (エミュレーションのスレッドから呼ぶ)
	void Mech(bool insert);				// ディスクを入れた / 取り出した (UI のスレッドから呼ぶ。前の出し入れの音が終わってから鳴らす)
	void SetVolume(int percent);		// 音量 (0～100%)

	void SetType(int type);				// m88-custom: 0 = M88gn step clicks, 1 = M88 kai SeekSnd WAVs
	void LoadWaves(const char* dir);	// m88-custom: headup.wav, headdown.wav, seek.wav from dir
	void Status(uint fdstat);			// m88-custom: the FDC's status port (emulation thread)

	// ISoundSource
	bool IFCALL Connect(ISoundControl* sc);
	bool IFCALL SetRate(uint rate);
	void IFCALL Mix(int32* dest, int nsamples);

private:
	enum
	{
		maxamp = 144,				// 音量 100% の大きさ (1024 = fddclick.h のまま。初めの 1024 では大きすぎ、その 25% (-20dB) の 102 にしていたが、少し大きくして +3dB)
		stepms = 4,					// 1 ステップの間隔 (ms。FDC のシークの待ちと同じ)
		maxvoice = 32,				// 同時に鳴らす音の数 (50ms の音を 4ms ごと = 13 前後)
		maxpending = 160,			// 鳴らす前のステップの数の上限 (0 → 79 の往復ぶん)
		mechgap = 300,				// 取り出してから入れるまでの間 (ms)
	};
	struct Voice
	{
		const int16* src;			// 鳴らす音
		int len;					// 音の長さ (サンプル)
		int pos;					// 音の中の位置 (負ならまだ鳴らしていない。サンプル単位)
	};

	ISoundControl* soundcontrol;
	uint rate;
	int amp;						// 音の大きさ (1024 = fddclick.h のまま)
	int16* clicks;					// 合成のレートに変換した音 (fddclicknum 個)
	int clicklen;					// 変換した音の長さ (サンプル)
	int16* mech[2];					// 入れる音・取り出す音 (合成のレートに変換したもの)
	int mechlen[2];
	int mechend;					// 鳴らしている出し入れの音が終わるまで (サンプル。0: 鳴らしていない)
	int stepsamples;				// 1 ステップの間隔 (サンプル)
	Voice voice[maxvoice];
	int nvoice;
	int pending;					// 最後に並べたステップの、今からの位置 (サンプル。-1: 鳴らし始めた / 無し)
	CriticalSection cs;				// voice (エミュレーションのスレッドの Step と、合成の Mix の間)
	uint32 rnd;
	int lastwave;

	// m88-custom: M88 kai SeekSnd mode. The three WAVs play at unit gain at 100% volume, as
	// the plugin mixes them. A pending head-up has a negative position (delay in samples).
	// A sound cut off or restarted fades out over fadems instead of stopping at once, and each WAV's
	// own start and end fade too: the WAVs don't begin or end at silence, so a cut was a click.
	enum { wav_headup, wav_headdown, wav_seek, numwaves, headupms = 200, fadems = 3 };
	struct Wave
	{
		int16* src; int srclen; int srcrate;	// as loaded
		int16* buf; int len;					// at the mixing rate
		int pos;								// < 0: starts in -pos samples
		bool on;
		int tailpos, tailleft;					// a fading tail of the sound cut off (tailleft samples to go)
	};
	Wave wave[numwaves];
	int type;
	bool waves;						// all three loaded
	uint heard;						// last status seen
	bool headloaded;
	bool UseWaves() { return type == 1 && waves; }
	void ConvertWaves();
	void MixWaves(int32* dest, int nsamples);
	void CutWave(Wave& w, int at);
	void MixTail(Wave& w, int32* dest, int from, int nsamples, int a);
	int fadelen;					// fadems in samples
	static bool ReadWave(const char* path, int16** data, int* len, int* rate);
	int NextWave();
	static int16* Convert(const int16* src, int srclen, int srcrate, uint rate, int* len);
};

}
