// ---------------------------------------------------------------------------
//	M88-Custom: machine presets (Control -> Machine). See docs/machine-presets.md
//	A preset sets the hardware options of one PC-8801 model and reads the ROMs from that
//	model's folder (bios\<folder>\) first. "Custom" is the user's own set, kept in the INI.
// ---------------------------------------------------------------------------

#pragma once

#include "pc88/config.h"
#include <string>

namespace Machine
{
	enum { custom = -1 };
	enum OPN44 { opnnone, opn, opna };

	struct Model
	{
		const char* id;			// INI value and ROM folder name (bios\<id>\)
		const char* name;		// menu text
		bool can8mhz;
		uint modes;				// allowed BASIC modes (ModeBit)
		PC8801::Config::BASICMode defmode;
		OPN44 opn44;
		bool digitalpalette;
		int erambanks;
		bool kanji2, jisyo, cdbios;		// the ROMs this model needs beyond N88 BASIC and kanji level 1
	};

	int Count();						// the PC-8801 models
	int Total();						// and after them the pseudo BIOS (bios\PBIOS), not a model
	const Model& Get(int i);
	int Find(const char* id);			// custom when the id isn't a model

	uint ModeBit(PC8801::Config::BASICMode m);

	// what a model owns: true when cfg already matches the model (clock and mode only need to be allowed)
	bool Matches(const Model& m, const PC8801::Config& cfg);
	// sets the model's values: palette, sound at 44h, ERAM; clock and BASIC mode to the model's
	// defaults when the current ones don't exist on it (or always, with defaults)
	void Apply(const Model& m, PC8801::Config* cfg, bool defaults);

	// the user's Custom set: the fields a preset sets, plus the ROM folder it was using
	struct CustomSet
	{
		bool valid;
		int basicmode;
		int clock;
		uint flags;				// enableopna | digitalpalette
		uint flag2;				// disableopn44
		int erambanks;
		char romfolder[32];		// a model id, or "" for the shared bios folder
	};
	void Take(CustomSet* set, const PC8801::Config& cfg, const char* romfolder);
	void Restore(const CustomSet& set, PC8801::Config* cfg);
	void LoadCustom(CustomSet* set, const char* ini);
	void SaveCustom(const CustomSet& set, const char* ini);

	// the model's ROM folder (biosroot\<id>) if it exists and has a .rom file, else ""
	void ModelDir(const char* biosroot, const char* id, char* dir, int size);
	// the ROMs a model lacks, looked up in its folder, then in the shared one ("" when complete)
	void MissingROMs(const Model& m, const char* modeldir, const char* shareddir, char* list, int size);
	// N88_1-3 (or PC88.rom) are there: the SR and later have them, the PC-8801 and mkII only N88_0,
	// and their BASIC has no V1H or V2
	bool HasV2ROMs(const char* modeldir, const char* shareddir);
	const uint preSR = 3;		// the modes the PC-8801 and mkII have: N, V1S

	// the shared ROM folder (WinUI::ChooseBiosDir), and the ROM folder Custom uses ("" shared), for
	// the checks below
	void SetBiosRoot(const char* dir);
	void SetCustomROMFolder(const char* id);
	const char* CustomROMFolder();

	// What a ROM source gives, as M88 reads it (the folder bios\<romid>\ file by file, then the shared
	// folder). m: the model it's judged as, or 0 (Custom)
	struct ROMStatus
	{
		bool canstart;			// N88-BASIC and a text font: M88 powers on (BiosDialog::CheckRequired)
		bool ownbasic;			// N88.rom is a dump the table lists for m (true without m, or without N88)
		char missing[128];		// the ROMs m lacks (MissingROMs)
		char basicof[64];		// the models N88.rom's dump is listed for; "?" not a known dump; "" none
		char source[32];		// romid when its folder has ROMs, else "" (the shared folder)
	};
	void GetROMStatus(const char* romid, const Model* m, ROMStatus* st);
	// the menu's note on it, "" when there's nothing to say: "(no ROMs)", "(BASIC of FH, MH; missing:
	// JISYO)"; for Custom (m 0) "(ROMs: FH)", "(ROMs: shared)"
	std::wstring ROMNote(const ROMStatus& st, const Model* m);
}
