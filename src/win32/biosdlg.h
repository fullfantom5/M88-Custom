// ---------------------------------------------------------------------------
//	M88-Custom: the check for the ROMs M88 can't do without (startup, the Machine menu's marks)
// ---------------------------------------------------------------------------

#pragma once

#include "types.h"

class BiosDialog
{
public:
	// The required ROMs in dir that are missing or too small, written to list one per line
	// ("N88.rom\n    DISK.rom", the lines after the first indented by four spaces);
	// returns how many. fatal is set when M88 can't start without them (no N88-BASIC, or no text font)
	// mdir: the machine preset's own ROM folder, looked in first ("" or 0: none)
	static int CheckRequired(const char* dir, char* list, int len, bool* fatal, const char* mdir = 0);

private:
	struct Rom
	{
		const char* name;
		uint size;			// bytes M88 reads; a smaller file is reported
		int group;			// part of the BASIC/disk set that PC88.rom can stand in for
	};
	static const Rom required[];
	static int FileSizeIn(const char* dir, const char* name);
};