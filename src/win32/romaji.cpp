// ---------------------------------------------------------------------------
//	M88-Custom: romaji to kana keys (after M88 kai's Romaji input)
// ---------------------------------------------------------------------------

#include "headers.h"
#include "romaji.h"

// PC-8801 keys of the JIS kana layout, as key matrix positions (port * 8 + bit)
#define PCKEY(port, bit)	((port) * 8 + (bit))
#define LETTER(c)			(PCKEY(2, 1) + ((c) - 'A'))		// A is port 2 bit 1, Z is port 5 bit 2
#define DIGIT(d)			((d) < 8 ? PCKEY(6, d) : PCKEY(7, (d) - 8))
#define SH					Romaji::keyshift

enum
{
	K_A = DIGIT(3),			K_I = LETTER('E'),		K_U = DIGIT(4),			K_E = DIGIT(5),			K_O = DIGIT(6),
	K_KA = LETTER('T'),		K_KI = LETTER('G'),		K_KU = LETTER('H'),		K_KE = PCKEY(7, 2),		K_KO = LETTER('B'),		// KE is ':'
	K_SA = LETTER('X'),		K_SI = LETTER('D'),		K_SU = LETTER('R'),		K_SE = LETTER('P'),		K_SO = LETTER('C'),
	K_TA = LETTER('Q'),		K_TI = LETTER('A'),		K_TU = LETTER('Z'),		K_TE = LETTER('W'),		K_TO = LETTER('S'),
	K_NA = LETTER('U'),		K_NI = LETTER('I'),		K_NU = DIGIT(1),		K_NE = PCKEY(7, 4),		K_NO = LETTER('K'),		// NE is ','
	K_HA = LETTER('F'),		K_HI = LETTER('V'),		K_HU = DIGIT(2),		K_HE = PCKEY(5, 6),		K_HO = PCKEY(5, 7),		// HE '^', HO '-'
	K_MA = LETTER('J'),		K_MI = LETTER('N'),		K_MU = PCKEY(5, 5),		K_ME = PCKEY(7, 6),		K_MO = LETTER('M'),		// MU ']', ME '/'
	K_YA = DIGIT(7),		K_YU = DIGIT(8),		K_YO = DIGIT(9),
	K_RA = LETTER('O'),		K_RI = LETTER('L'),		K_RU = PCKEY(7, 5),		K_RE = PCKEY(7, 3),		K_RO = PCKEY(7, 7),		// RU '.', RE ';', RO '_'
	K_WA = DIGIT(0),		K_WO = DIGIT(0) | SH,	K_N = LETTER('Y'),
	K_DAKU = PCKEY(2, 0),	K_HANDAKU = PCKEY(5, 3),	K_CHOON = PCKEY(5, 4),	// '@', '[', the yen key
	K_XA = K_A | SH,		K_XI = K_I | SH,		K_XU = K_U | SH,		K_XE = K_E | SH,		K_XO = K_O | SH,
	K_XYA = K_YA | SH,		K_XYU = K_YU | SH,		K_XYO = K_YO | SH,		K_XTU = K_TU | SH,
};

#define DK		K_DAKU
#define HD		K_HANDAKU

// Romaji and the keys they type. The set is M88 kai's. A doubled consonant other than NN types a small tu,
// and its second letter starts the next sequence
const Romaji::Rule Romaji::rules[] =
{
	{ "A", { K_A } }, { "I", { K_I } }, { "U", { K_U } }, { "E", { K_E } }, { "O", { K_O } },

	{ "XA", { K_XA } }, { "XI", { K_XI } }, { "XU", { K_XU } }, { "XE", { K_XE } }, { "XO", { K_XO } },
	{ "XYA", { K_XYA } }, { "XYI", { K_XI } }, { "XYU", { K_XYU } }, { "XYE", { K_XE } }, { "XYO", { K_XYO } },
	{ "XTU", { K_XTU } }, { "XTSU", { K_XTU } }, { "XX", { K_XTU } },
	{ "LA", { K_XA } }, { "LI", { K_XI } }, { "LU", { K_XU } }, { "LE", { K_XE } }, { "LO", { K_XO } },
	{ "LYA", { K_XYA } }, { "LYI", { K_XI } }, { "LYU", { K_XYU } }, { "LYE", { K_XE } }, { "LYO", { K_XYO } },
	{ "LTU", { K_XTU } }, { "LTSU", { K_XTU } }, { "LL", { K_XTU } },

	{ "KA", { K_KA } }, { "KI", { K_KI } }, { "KU", { K_KU } }, { "KE", { K_KE } }, { "KO", { K_KO } },
	{ "KYA", { K_KI, K_XYA } }, { "KYI", { K_KI, K_XI } }, { "KYU", { K_KI, K_XYU } }, { "KYE", { K_KI, K_XE } }, { "KYO", { K_KI, K_XYO } },
	{ "KK", { K_XTU } },
	{ "QWA", { K_KU, K_XA } }, { "QWI", { K_KU, K_XI } }, { "QWU", { K_KU, K_XU } }, { "QWE", { K_KU, K_XE } }, { "QWO", { K_KU, K_XO } },
	{ "QQ", { K_XTU } },

	{ "SA", { K_SA } }, { "SI", { K_SI } }, { "SU", { K_SU } }, { "SE", { K_SE } }, { "SO", { K_SO } },
	{ "SYA", { K_SI, K_XYA } }, { "SYI", { K_SI, K_XI } }, { "SYU", { K_SI, K_XYU } }, { "SYE", { K_SI, K_XE } }, { "SYO", { K_SI, K_XYO } },
	{ "SHA", { K_SI, K_XYA } }, { "SHI", { K_SI } }, { "SHU", { K_SI, K_XYU } }, { "SHE", { K_SI, K_XE } }, { "SHO", { K_SI, K_XYO } },
	{ "SS", { K_XTU } },

	{ "TA", { K_TA } }, { "TI", { K_TI } }, { "TU", { K_TU } }, { "TE", { K_TE } }, { "TO", { K_TO } },
	{ "TSU", { K_TU } },
	{ "THA", { K_TE, K_XYA } }, { "THI", { K_TE, K_XI } }, { "THU", { K_TE, K_XYU } }, { "THE", { K_TE, K_XE } }, { "THO", { K_TE, K_XYO } },
	{ "TYA", { K_TI, K_XYA } }, { "TYI", { K_TI, K_XI } }, { "TYU", { K_TI, K_XYU } }, { "TYE", { K_TI, K_XE } }, { "TYO", { K_TI, K_XYO } },
	{ "TT", { K_XTU } },
	{ "CA", { K_KA } }, { "CI", { K_SI } }, { "CU", { K_KU } }, { "CE", { K_SE } }, { "CO", { K_KO } },
	{ "CHA", { K_TI, K_XYA } }, { "CHI", { K_TI } }, { "CHU", { K_TI, K_XYU } }, { "CHE", { K_TI, K_XE } }, { "CHO", { K_TI, K_XYO } },
	{ "CYA", { K_TI, K_XYA } }, { "CYI", { K_TI, K_XI } }, { "CYU", { K_TI, K_XYU } }, { "CYE", { K_TI, K_XE } }, { "CYO", { K_TI, K_XYO } },
	{ "CC", { K_XTU } },

	{ "NA", { K_NA } }, { "NI", { K_NI } }, { "NU", { K_NU } }, { "NE", { K_NE } }, { "NO", { K_NO } },
	{ "NYA", { K_NI, K_XYA } }, { "NYI", { K_NI, K_XI } }, { "NYU", { K_NI, K_XYU } }, { "NYE", { K_NI, K_XE } }, { "NYO", { K_NI, K_XYO } },
	{ "NN", { K_N } },

	{ "HA", { K_HA } }, { "HI", { K_HI } }, { "HU", { K_HU } }, { "HE", { K_HE } }, { "HO", { K_HO } },
	{ "HYA", { K_HI, K_XYA } }, { "HYI", { K_HI, K_XI } }, { "HYU", { K_HI, K_XYU } }, { "HYE", { K_HI, K_XE } }, { "HYO", { K_HI, K_XYO } },
	{ "HH", { K_XTU } },
	{ "FA", { K_HU, K_XA } }, { "FI", { K_HU, K_XI } }, { "FU", { K_HU } }, { "FE", { K_HU, K_XE } }, { "FO", { K_HU, K_XO } },
	{ "FF", { K_XTU } },

	{ "MA", { K_MA } }, { "MI", { K_MI } }, { "MU", { K_MU } }, { "ME", { K_ME } }, { "MO", { K_MO } },
	{ "MYA", { K_MI, K_XYA } }, { "MYI", { K_MI, K_XI } }, { "MYU", { K_MI, K_XYU } }, { "MYE", { K_MI, K_XE } }, { "MYO", { K_MI, K_XYO } },
	{ "MM", { K_XTU } },

	{ "YA", { K_YA } }, { "YI", { K_I } }, { "YU", { K_YU } }, { "YE", { K_I, K_XE } }, { "YO", { K_YO } },
	{ "YY", { K_XTU } },

	{ "RA", { K_RA } }, { "RI", { K_RI } }, { "RU", { K_RU } }, { "RE", { K_RE } }, { "RO", { K_RO } },
	{ "RYA", { K_RI, K_XYA } }, { "RYI", { K_RI, K_XI } }, { "RYU", { K_RI, K_XYU } }, { "RYE", { K_RI, K_XE } }, { "RYO", { K_RI, K_XYO } },
	{ "RR", { K_XTU } },

	{ "WA", { K_WA } }, { "WI", { K_U, K_XI } }, { "WU", { K_U } }, { "WE", { K_U, K_XE } }, { "WO", { K_WO } },
	{ "WW", { K_XTU } },

	{ "GA", { K_KA, DK } }, { "GI", { K_KI, DK } }, { "GU", { K_KU, DK } }, { "GE", { K_KE, DK } }, { "GO", { K_KO, DK } },
	{ "GYA", { K_KI, DK, K_XYA } }, { "GYI", { K_KI, DK, K_XI } }, { "GYU", { K_KI, DK, K_XYU } }, { "GYE", { K_KI, DK, K_XE } }, { "GYO", { K_KI, DK, K_XYO } },
	{ "GG", { K_XTU } },

	{ "ZA", { K_SA, DK } }, { "ZI", { K_SI, DK } }, { "ZU", { K_SU, DK } }, { "ZE", { K_SE, DK } }, { "ZO", { K_SO, DK } },
	{ "ZYA", { K_SI, DK, K_XYA } }, { "ZYI", { K_SI, DK, K_XI } }, { "ZYU", { K_SI, DK, K_XYU } }, { "ZYE", { K_SI, DK, K_XE } }, { "ZYO", { K_SI, DK, K_XYO } },
	{ "ZZ", { K_XTU } },
	{ "JA", { K_SI, DK, K_XYA } }, { "JI", { K_SI, DK } }, { "JU", { K_SI, DK, K_XYU } }, { "JE", { K_SI, DK, K_XE } }, { "JO", { K_SI, DK, K_XYO } },
	{ "JYA", { K_SI, DK, K_XYA } }, { "JYI", { K_SI, DK, K_XI } }, { "JYU", { K_SI, DK, K_XYU } }, { "JYE", { K_SI, DK, K_XE } }, { "JYO", { K_SI, DK, K_XYO } },
	{ "JJ", { K_XTU } },

	{ "DA", { K_TA, DK } }, { "DI", { K_TI, DK } }, { "DU", { K_TU, DK } }, { "DE", { K_TE, DK } }, { "DO", { K_TO, DK } },
	{ "DYA", { K_TI, DK, K_XYA } }, { "DYI", { K_TI, DK, K_XI } }, { "DYU", { K_TI, DK, K_XYU } }, { "DYE", { K_TI, DK, K_XE } }, { "DYO", { K_TI, DK, K_XYO } },
	{ "DD", { K_XTU } },

	{ "BA", { K_HA, DK } }, { "BI", { K_HI, DK } }, { "BU", { K_HU, DK } }, { "BE", { K_HE, DK } }, { "BO", { K_HO, DK } },
	{ "BYA", { K_HI, DK, K_XYA } }, { "BYI", { K_HI, DK, K_XI } }, { "BYU", { K_HI, DK, K_XYU } }, { "BYE", { K_HI, DK, K_XE } }, { "BYO", { K_HI, DK, K_XYO } },
	{ "BB", { K_XTU } },

	{ "PA", { K_HA, HD } }, { "PI", { K_HI, HD } }, { "PU", { K_HU, HD } }, { "PE", { K_HE, HD } }, { "PO", { K_HO, HD } },
	{ "PYA", { K_HI, HD, K_XYA } }, { "PYI", { K_HI, HD, K_XI } }, { "PYU", { K_HI, HD, K_XYU } }, { "PYE", { K_HI, HD, K_XE } }, { "PYO", { K_HI, HD, K_XYO } },
	{ "PP", { K_XTU } },

	{ "VA", { K_U, DK, K_XA } }, { "VI", { K_U, DK, K_XI } }, { "VU", { K_U, DK } }, { "VE", { K_U, DK, K_XE } }, { "VO", { K_U, DK, K_XO } },
	{ "VV", { K_XTU } },

	{ "-", { K_CHOON } },
	{ 0 }
};

const Romaji::Rule* Romaji::Find(const char* s, bool* longer)
{
	const Rule* exact = 0;
	size_t n = strlen(s);
	*longer = false;
	for (const Rule* r = rules; r->in; r++)
	{
		if (strncmp(r->in, s, n))
			continue;
		if (r->in[n])
			*longer = true;
		else
			exact = r;
	}
	return exact;
}

static int Put(const uint8* keys, uint8* out, int n)
{
	for (int i = 0; i < 4 && keys[i]; i++)
		out[n++] = keys[i];
	return n;
}

int Romaji::Key(uint vk, uint8* out)
{
	char c = vk == 0xbd ? '-' : char(vk);
	int n = 0;
	for (;;)
	{
		char s[8];
		memcpy(s, buf, len);
		s[len] = c, s[len + 1] = 0;

		bool longer;
		const Rule* r = Find(s, &longer);
		if (r)
		{
			// a whole sequence (no rule in the set goes on from a whole one, as in M88 kai, which types it at once)
			n = Put(r->out, out, n);
			Reset();
			if (len == 0 && s[2] == 0 && s[0] == s[1] && s[0] != 'N')
				buf[0] = c, buf[1] = 0, len = 1;		// KK: small tu, and this K starts the next sequence
			return n;
		}
		if (longer && len + 1 < 4)
		{
			buf[len++] = c, buf[len] = 0;
			return n;
		}
		if (len == 0)
			return n ? n : -1;		// starts nothing
		// the open sequence can't go on: a lone N is the kana N, anything else is dropped. Then this letter starts again
		n = Flush(out);
	}
}

int Romaji::Flush(uint8* out)
{
	int n = 0;
	if (len == 1 && buf[0] == 'N')
		out[n++] = K_N;
	Reset();
	return n;
}
