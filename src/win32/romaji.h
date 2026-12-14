// ---------------------------------------------------------------------------
//	M88-Custom: romaji to kana keys (after M88 kai's Romaji input)
// ---------------------------------------------------------------------------
//	Turns romaji typed on the PC's keyboard into the PC-8801 keys that type the same kana
//	in kana mode (the JIS kana layout). The keys are PC-8801 key matrix positions,
//	port * 8 + bit, with keyshift added when SHIFT goes with the key (small kana and wo).

#pragma once

#include "types.h"

class Romaji
{
public:
	enum
	{
		keyshift = 0x80,		// added to a key: hold SHIFT with it
		maxout = 8,				// the most keys one call can give
	};

	Romaji() { Reset(); }

	// A..Z, and '-' (VK_OEM_MINUS) for the long vowel mark
	static bool IsLetter(uint vk) { return (vk >= 'A' && vk <= 'Z') || vk == 0xbd; }

	// A letter typed. Returns how many keys were written to out (0 while a sequence is still open),
	// or -1 when the letter starts no sequence and should reach the PC-8801 as it is
	int Key(uint vk, uint8* out);
	// A key that isn't a letter ends the open sequence: a lone N gives the kana N, anything else is dropped.
	// Returns the keys written to out
	int Flush(uint8* out);
	void Reset() { len = 0; buf[0] = 0; }

private:
	struct Rule
	{
		const char* in;
		uint8 out[4];
	};
	static const Rule rules[];

	// a rule that is exactly s, or 0; and whether a longer rule starts with s
	static const Rule* Find(const char* s, bool* longer);

	char buf[8];			// the letters of the open sequence
	int len;
};
